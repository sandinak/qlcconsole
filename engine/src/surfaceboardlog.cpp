/*
  Q Light Controller Plus - qlcconsole
  surfaceboardlog.cpp

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QCoreApplication>
#include <QDateTime>
#include <initializer_list>

#include <QSettings>
#include <QThread>
#include <QTimer>

#include "surfaceboardlog.h"
#include "steadyclock.h"
#include "boardlogfile.h"
#include "inputoutputmap.h"
#include "qlcinputchannel.h"
#include "qlcinputprofile.h"
#include "qlcioplugin.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "universe.h"
#include "doc.h"

namespace
{
// The MIDI plugin's channel numbering (plugins/midi/src/common/midiprotocol.h).
constexpr quint32 kNote = 128;
constexpr quint32 kNoteMax = 255;
constexpr quint32 kAftertouch = 256;
constexpr quint32 kAftertouchMax = 383;
constexpr quint32 kProgram = 384;
constexpr quint32 kProgramMax = 511;
constexpr quint32 kChannelPressure = 512;
constexpr quint32 kPitchBend = 513;

QString hexBytes(const QByteArray &b, int max = 24)
{
    QStringList out;
    for (int i = 0; i < b.size() && i < max; ++i)
        out << QStringLiteral("%1").arg(uchar(b.at(i)), 2, 16, QLatin1Char('0')).toUpper();
    if (b.size() > max)
        out << QStringLiteral("…");
    return out.join(QLatin1Char(' '));
}
}

SurfaceBoardLog::SurfaceBoardLog(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    connect(iom, &InputOutputMap::feedbackSent, this,
            [this](quint32 universe, quint32 channel, uchar value, const QVariant &params) {
                const int profileCh = params.isValid() ? params.toInt() : -1;
                const QByteArray b = midiBytes(channel, value, profileCh >= 0 ? profileCh : -1);
                QString t = b.isEmpty() ? tr("channel %1 = %2").arg(channel).arg(value) : decode(b);
                const QString name = controlName(universe, channel);
                if (!name.isEmpty())
                    t += QStringLiteral(" (%1)").arg(name);
                add(universe, Out, b, t);
            });
    connect(iom, &InputOutputMap::inputSysExReceived, this, [this](quint32 universe, const QByteArray &sysEx) {
        add(universe, In, sysEx, decode(sysEx));
    });
    connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 universe) {
        InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
        if (ip == nullptr || ip->plugin() == nullptr)
            return;
        watchPlugin(ip->plugin());
        note(universe, tr("Input: %1, profile %2").arg(ip->inputName(),
                         ip->profileName().isEmpty() ? tr("none") : ip->profileName()));
    });
    connect(iom, &InputOutputMap::profileChanged, this, [this](quint32 universe, const QString &profile) {
        note(universe, tr("Profile: %1").arg(profile.isEmpty() ? tr("none") : profile));
    });
    connect(iom, &InputOutputMap::inputDeviceConnected, this,
            [this](quint32 universe, const QString &, const QString &device) {
                if (isOtherPort(device))
                    return;     // a board's DIN port (X-Touch EXT): no board to listen for
                ++m_goneSerial[universe];     // back: its "Still gone" says nothing
                note(universe, tr("Found again: %1").arg(device));
                /* Bench R1.10: did the board say anything after it came back?
                   Every message it sends is an IN line; for 10 s they are
                   counted, and the count said, so "nothing" is written down too. */
                note(universe, tr("Listening for 10 s: every message %1 sends now is an IN line below").arg(device));
                const qint64 until = SteadyClock::ms() + m_listenMs;
                m_listenUntil.insert(universe, until);
                m_heardAfterReplug.insert(universe, 0);
                QTimer::singleShot(m_listenMs + 50, this, [this, universe, device, until]() {
                    // Gone, or gone and back, meanwhile: the last return's own wait says it.
                    if (m_listenUntil.value(universe) != until)
                        return;
                    const int n = m_heardAfterReplug.take(universe);
                    m_listenUntil.remove(universe);
                    note(universe, n > 0 ? tr("%n message(s) from %1 in the 10 s after it came back", "", n).arg(device)
                                         : tr("Nothing from %1 in the 10 s after it came back: no key, fader or "
                                              "SysEx of it reached this computer").arg(device));
                    if (n == 0)
                    {
                        m_silent.insert(universe);
                        emit silentAfterReturn(universe, device);
                    }
                });
            });
    connect(iom, &InputOutputMap::inputDeviceDisconnected, this,
            [this](quint32 universe, const QString &, const QString &device) {
                if (isOtherPort(device))
                    return;
                m_listenUntil.remove(universe);
                m_heardAfterReplug.remove(universe);
                note(universe, tr("Gone (unplugged or asleep): %1").arg(device));
                if (m_silent.remove(universe))
                    emit heardAgain(universe, true);
                /* XT-27 (dink, 2026-12-17): a board whose cable went out and
                   back may never come back by itself -- the X-Touch's own USB
                   hub does not reconnect, macOS sees nothing, until the board
                   is switched off and on. Said once, if it is still gone. */
                const quint64 serial = ++m_goneSerial[universe];
                QTimer::singleShot(m_stillGoneMs, this, [this, universe, device, serial]() {
                    if (m_goneSerial.value(universe) != serial)
                        return;     // found again, or gone again since
                    // Its patch still kept for it: not taken off the show, no other show opened.
                    bool waited = false;
                    if (Universe *uni = m_doc->inputOutputMap()->universe(universe))
                        for (const Universe::OfflinePatch &op : uni->offlinePatches())
                            waited = waited || op.tag == Universe::InputPatchTag;
                    if (!waited)
                        return;
                    note(universe, tr("Still gone after %n s: %1. Its cable is back in and it is still not here? "
                                      "Switch the board off and on at its power switch: some boards (the "
                                      "X-Touch) only come back to the computer after a power cycle, never "
                                      "after a cable replug.", "", m_stillGoneMs / 1000).arg(device));
                });
            });
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (InputPatch *ip = iom->inputPatch(u))
            if (ip->plugin() != nullptr)
                watchPlugin(ip->plugin());
}

SurfaceBoardLog::~SurfaceBoardLog()
{
    if (m_thread != nullptr)
    {
        // The writer flushes what it holds on its way out.
        m_thread->quit();
        m_thread->wait();
    }
}

bool SurfaceBoardLog::isOtherPort(const QString &device) const
{
    return !m_doc->inputOutputMap()->profileOfOtherPort(device).isEmpty();
}

QString SurfaceBoardLog::boardName(quint32 universe) const
{
    if (universe == kPorts)
        return QStringLiteral("ports");
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    if (ip != nullptr && !ip->profileName().isEmpty())
        return ip->profileName();
    /* Unplugged: the patch kept offline names it, so its "Gone" and
       "Still gone" land in the board's own file, not a "universe-N" one. */
    if (Universe *uni = m_doc->inputOutputMap()->universe(universe))
        for (const Universe::OfflinePatch &op : uni->offlinePatches())
            if (op.tag == Universe::InputPatchTag && !op.profile.isEmpty())
                return op.profile;
    return QStringLiteral("universe-%1").arg(universe + 1);
}

void SurfaceBoardLog::startFileLog(const QString &dir)
{
    if (m_writer != nullptr)
        return;
    m_keepOnDisk = QSettings().value(keepOnDiskSetting(), true).toBool();
    // The folder and its old files are the writer's, on its own thread.
    m_thread = new QThread(this);
    m_thread->setObjectName(QStringLiteral("boardLogFile"));
    m_writer = new BoardLogWriter(dir.isEmpty() ? BoardLogWriter::defaultDir() : dir);
    m_writer->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_writer, [w = m_writer]() { w->flush(); });
    connect(m_thread, &QThread::finished, m_writer, &QObject::deleteLater);
    connect(this, &SurfaceBoardLog::fileLine, m_writer, &BoardLogWriter::append, Qt::QueuedConnection);
    m_thread->start(QThread::LowPriority);
}

void SurfaceBoardLog::toFile(const QString &board, const Entry &e)
{
    if (m_writer == nullptr || !m_keepOnDisk)
        return;
    emit fileLine(board, e.msecs, entryText(e).mid(14));   // the writer's own date and time lead
}

void SurfaceBoardLog::watchPlugin(QLCIOPlugin *plugin)
{
    if (plugin == nullptr || !plugin->linesAreHardware())
        return;
    for (const QPointer<QLCIOPlugin> &p : std::as_const(m_watched))
        if (p == plugin)
            return;
    m_watched << plugin;
    /* From the plugin's own thread (CoreMIDI's): queued here, every value
       as it came, before the input patch gathers them into one per frame. */
    /* By name: every plugin DLL has its own QLCIOPlugin, so on Windows a
       pointer-to-member connection to it never fires (dllsignals_test). */
    connect(plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)),
            this, SLOT(slotPluginValue(quint32,quint32,quint32,uchar,QString)));
}

void SurfaceBoardLog::slotPluginValue(quint32, quint32 input, quint32 channel, uchar value, const QString &)
{
    if (QLCIOPlugin *plugin = qobject_cast<QLCIOPlugin *>(sender()))
        slotRawInput(plugin, input, channel, value);
}

void SurfaceBoardLog::slotRawInput(QLCIOPlugin *plugin, quint32 input, quint32 channel, uchar value)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() != plugin || ip->input() != input)
            continue;
        const QByteArray b = midiBytes(channel, value);
        QString t = b.isEmpty() ? tr("channel %1 = %2").arg(channel).arg(value) : decode(b);
        const QString name = controlName(u, channel);
        if (!name.isEmpty())
            t += QStringLiteral(" (%1)").arg(name);
        add(u, In, b, t);
    }
}

QString SurfaceBoardLog::controlName(quint32 universe, quint32 channel) const
{
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    QLCInputProfile *p = ip != nullptr ? ip->profile() : nullptr;
    if (p == nullptr)
        return QString();
    QLCInputChannel *ch = p->channel(channel);
    if (ch == nullptr && (channel >> 12) != 0)
        ch = p->channel(channel & 0x0FFF);
    return ch != nullptr ? ch->name() : QString();
}

void SurfaceBoardLog::add(quint32 universe, Direction dir, const QByteArray &bytes, const QString &text)
{
    if (dir == In)
    {
        auto until = m_listenUntil.constFind(universe);
        if (until != m_listenUntil.constEnd() && SteadyClock::ms() <= *until)
            m_heardAfterReplug[universe] += 1;
        if (m_silent.remove(universe))
            emit heardAgain(universe, false);
    }
    QList<Entry> &list = m_entries[universe];
    Entry e;
    e.msecs = QDateTime::currentMSecsSinceEpoch();     // wall clock: the log's own time
    e.dir = dir;
    e.bytes = bytes;
    e.text = text;
    list << e;
    toFile(boardName(universe), e);
    while (list.size() > kSize)
        list.removeFirst();
    emit logged(universe);
}

void SurfaceBoardLog::note(quint32 universe, const QString &text)
{
    add(universe, Note, QByteArray(), text);
}

void SurfaceBoardLog::logSysExOut(quint32 universe, const QByteArray &message, bool sent, const QString &why)
{
    QString t = decode(message);
    if (!sent)
        t += QStringLiteral(" -- ") + (why.isEmpty() ? tr("NOT SENT") : tr("NOT SENT: %1").arg(why));
    else if (!why.isEmpty())
        t += QStringLiteral(" -- ") + why;
    add(universe, Out, message, t);
}

void SurfaceBoardLog::notePort(const QString &text)
{
    Entry e;
    e.msecs = QDateTime::currentMSecsSinceEpoch();     // wall clock: the log's own time
    e.dir = Note;
    e.text = text;
    m_ports << e;
    toFile(boardName(kPorts), e);
    while (m_ports.size() > kPortsSize)
        m_ports.removeFirst();
    emit logged(kPorts);
}

void SurfaceBoardLog::logMessage(const QString &text, bool problem)
{
    if (m_writer == nullptr || !m_keepOnDisk)
        return;
    QString line = text;
    line.replace(QLatin1Char('\n'), QLatin1Char(' '));
    // wall clock: the file's own time
    emit fileLine(QStringLiteral("messages"), QDateTime::currentMSecsSinceEpoch(),
                  (problem ? QStringLiteral("PROBLEM  ") : QStringLiteral("--       ")) + line);
}

void SurfaceBoardLog::clear(quint32 universe)
{
    // The window's view goes; the file keeps its history and says so.
    Entry e;
    e.msecs = QDateTime::currentMSecsSinceEpoch();     // wall clock: the log's own time
    e.text = QStringLiteral("-- cleared --");
    toFile(boardName(universe), e);
    m_entries.remove(universe);
    emit logged(universe);
}

QByteArray SurfaceBoardLog::midiBytes(quint32 channel, uchar value, int midiChannel)
{
    const int mc = (midiChannel >= 0 ? midiChannel : int(channel >> 12)) & 0x0F;
    const quint32 c = channel & 0x0FFF;
    const char v = char(value >> 1);
    QByteArray b;
    auto put = [&b](std::initializer_list<char> l) { for (char x : l) b.append(x); };
    if (c < kNote)
        put({char(0xB0 | mc), char(c), v});
    else if (c <= kNoteMax)
        put({char((value == 0 ? 0x80 : 0x90) | mc), char(c - kNote), v});
    else if (c >= kAftertouch && c <= kAftertouchMax)
        put({char(0xA0 | mc), char(c - kAftertouch), v});
    else if (c >= kProgram && c <= kProgramMax)
        put({char(0xC0 | mc), char(c - kProgram)});
    else if (c == kChannelPressure)
        put({char(0xD0 | mc), v});
    else if (c == kPitchBend)
        put({char(0xE0 | mc), char((value & 0x01) << 6), v});
    return b;
}

QString SurfaceBoardLog::decode(const QByteArray &b)
{
    if (b.isEmpty())
        return QString();
    const uchar s = uchar(b.at(0));
    if (s == 0xF0)
        return tr("SysEx (%n byte(s))", "", int(b.size()));
    const int ch = (s & 0x0F) + 1;
    const int d1 = b.size() > 1 ? uchar(b.at(1)) : 0;
    const int d2 = b.size() > 2 ? uchar(b.at(2)) : 0;
    switch (s & 0xF0)
    {
        case 0x80: return tr("Note %1 off, ch %2").arg(d1).arg(ch);
        case 0x90: return d2 == 0 ? tr("Note %1 off (on at 0), ch %2").arg(d1).arg(ch)
                                  : tr("Note %1 on, ch %2, velocity %3").arg(d1).arg(ch).arg(d2);
        case 0xA0: return tr("Aftertouch note %1, ch %2 = %3").arg(d1).arg(ch).arg(d2);
        case 0xB0: return tr("CC %1, ch %2 = %3").arg(d1).arg(ch).arg(d2);
        case 0xC0: return tr("Program %1, ch %2").arg(d1).arg(ch);
        case 0xD0: return tr("Channel pressure, ch %1 = %2").arg(ch).arg(d1);
        case 0xE0: return tr("Pitch bend, ch %1 = %2 of 16383").arg(ch).arg((d2 << 7) | d1);
        default: return tr("System message");
    }
}

QString SurfaceBoardLog::entryText(const Entry &e)
{
    const QString when = QDateTime::fromMSecsSinceEpoch(e.msecs).toString(QStringLiteral("HH:mm:ss.zzz"));
    const QString dir = e.dir == In ? QStringLiteral("IN  ") : e.dir == Out ? QStringLiteral("OUT ")
                                                                           : QStringLiteral("--  ");
    const QString bytes = hexBytes(e.bytes);
    return QStringLiteral("%1  %2 %3  %4").arg(when, dir, bytes.leftJustified(9), e.text);
}

QString SurfaceBoardLog::text(quint32 universe) const
{
    QStringList out;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom->inputPatch(universe);
    OutputPatch *fb = iom->feedbackPatch(universe);
    out << tr("Board log, universe %1, %2").arg(universe + 1)
               .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
    out << tr("App: %1 %2").arg(QCoreApplication::applicationName(), QCoreApplication::applicationVersion());
    out << tr("Input: %1 (%2)").arg(ip != nullptr ? ip->inputName() : tr("none"),
                                    ip != nullptr && ip->plugin() != nullptr ? ip->plugin()->name() : QString());
    out << tr("Profile: %1").arg(ip != nullptr && !ip->profileName().isEmpty() ? ip->profileName() : tr("none"));
    out << tr("Feedback: %1").arg(fb != nullptr && fb->isPatched() ? fb->outputName() : tr("none"));
    out << QString();
    const QList<Entry> list = m_entries.value(universe);
    if (list.isEmpty())
        out << tr("Nothing yet: move or press something on the board.");
    for (const Entry &e : list)
        out << entryText(e);
    if (!m_ports.isEmpty())
    {
        out << QString();
        out << tr("Ports that came and went, and what the auto set-up did with each:");
        for (const Entry &e : m_ports)
            out << entryText(e);
    }
    return out.join(QLatin1Char('\n'));
}
