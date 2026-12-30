/*
  Q Light Controller Plus - qlcconsole
  surfaceboardlog.h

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

#ifndef SURFACEBOARDLOG_H
#define SURFACEBOARDLOG_H

#include <QObject>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include "qlcengine_export.h"

class Doc;
class QLCIOPlugin;
class QThread;
class BoardLogWriter;

/** @addtogroup engine Engine
 * @{
 */

/**
 * What a control surface sent and was sent, per board (universe), for
 * debugging on the real hardware: the last kSize MIDI messages in and out,
 * timestamped and decoded (note, CC, pitch bend, SysEx) with the control's
 * name from the board's profile, and the app's own steps beside them (its
 * init sent or not and why, a profile chosen, the motor fader sent where
 * the Grand Master is). Copied as text for a bug report (text()).
 *
 * In: every value the board's plugin hands over, before the input patch
 * gathers them (a fader's every step, not one per frame). Out: every
 * feedback value (InputOutputMap::feedbackSent) and every message the
 * surface setup sends (logSysExOut()). Owned by SurfaceSetup.
 */
class QLC_ENGINE_EXPORT SurfaceBoardLog final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kSize = 500;
    /** How long after a board is found again its messages are counted (ms). */
    static constexpr int kListenMs = 10000;
    /** How long a board may be gone before the log says to power it off and
     *  on (ms): the X-Touch's own USB never comes back after a cable replug,
     *  only after a power cycle (XT-27, dink 2026-12-17). */
    static constexpr int kStillGoneMs = 10000;

    enum Direction { In, Out, Note };

    struct Entry
    {
        qint64 msecs = 0;               ///< since the epoch
        Direction dir = Note;
        QByteArray bytes;               ///< the MIDI bytes (empty for a note)
        QString text;                   ///< decoded, or the note itself
    };

    explicit SurfaceBoardLog(Doc *doc, QObject *parent = nullptr);
    ~SurfaceBoardLog() override;

    /** Keep the log on disk too (BoardLogWriter: a file per board per run,
     *  written on its own thread). Off until called; the setting
     *  keepOnDiskSetting() decides whether it writes. @p dir empty = the
     *  platform's folder. */
    void startFileLog(const QString &dir = QString());
    /** The writer, when started (tests: its thread, its files). */
    BoardLogWriter *fileWriter() const { return m_writer; }
    /** Write to the files (the setting's value; off writes nothing). */
    void setKeepOnDisk(bool on) { m_keepOnDisk = on; }
    bool keepOnDisk() const { return m_keepOnDisk; }
    /** The QSettings key of "Keep board logs on disk" (default on). */
    static QString keepOnDiskSetting() { return QStringLiteral("boardlog/keepondisk"); }
    /** The board's name as the file's start: its profile, else "universe-N". */
    QString boardName(quint32 universe) const;
    /** @p device is a board's other port (X-Touch EXT, its DIN jacks), not a
     *  board: no "Found again", no listening after a replug. */
    bool isOtherPort(const QString &device) const;

    /** The entries of @p universe's board, oldest first. */
    QList<Entry> entries(quint32 universe) const { return m_entries.value(universe); }
    /** The whole log of @p universe as text: a header naming the board,
     *  its profile and lines, then one line per entry. */
    QString text(quint32 universe) const;
    /** One entry as text ("15:02:11.402  IN   E0 00 5A  Pitch bend ch 1 = 180 (Fader)"). */
    static QString entryText(const Entry &e);

    /** Note an app step for @p universe's board. */
    void note(quint32 universe, const QString &text);
    /** A message the app sent the board outside feedback (an init). */
    void logSysExOut(quint32 universe, const QByteArray &message, bool sent, const QString &why = QString());

    /** One of the app's own messages (the footer, the line above the tabs)
     *  for the file "messages", beside the boards': what was on screen and
     *  when, after it has gone. @p problem: marked as one. Not on disk
     *  unless the boards' logs are. */
    void logMessage(const QString &text, bool problem);
    /** @p universe's board is back but has sent nothing since, for
     *  kListenMs or more (silentAfterReturn(); until heardAgain()). */
    bool isSilent(quint32 universe) const { return m_silent.contains(universe); }
    /** How long a board just found again is listened to (tests; kListenMs). */
    void setListenMs(int ms) { m_listenMs = ms; }

    /** Clear @p universe's log. */
    void clear(quint32 universe);

    /** The ports' own log (logged() says it with this "universe"). */
    static constexpr quint32 kPorts = 0xFFFFFFFF;
    /** Note a MIDI or game controller port that came or went, or what the
     *  auto set-up did with it ("APC64 DAW (APC64): no board profile
     *  matches this name"). Kept apart from the boards (a port no
     *  universe has belongs to none) and printed at the end of every
     *  board's text(), so any board's log says why another was not set
     *  up (bench, build 5368: the APC64 plugged in, nothing said). */
    void notePort(const QString &text);
    /** The ports' entries, oldest first (the last kPortsSize). */
    QList<Entry> portEntries() const { return m_ports; }
    static constexpr int kPortsSize = 100;

    /** The MIDI bytes of QLC+ channel @p channel at @p value (0-255), as the
     *  MIDI plugin sends or reads them; @p midiChannel 0-15, or -1 for the
     *  channel's own. Empty when it is no channel message. */
    static QByteArray midiBytes(quint32 channel, uchar value, int midiChannel = -1);
    /** "Note 93 on, ch 1, velocity 127", "CC 16, ch 1 = 65",
     *  "Pitch bend, ch 1 = 8192", "SysEx (12 bytes)". */
    static QString decode(const QByteArray &bytes);

    /** Tests: how long a board may be gone before "Still gone" (kStillGoneMs). */
    void setStillGoneMs(int ms) { m_stillGoneMs = ms; }

    /** The board's plugin is watched for its raw input (tests: the stub). */
    void watchPlugin(QLCIOPlugin *plugin);

signals:
    /** @p universe's board (@p device) came back and has sent nothing for
     *  the time it was listened to: it may not be answering. */
    void silentAfterReturn(quint32 universe, const QString &device);
    /** ... and has now sent something, or has gone again. */
    void heardAgain(quint32 universe, bool gone);
    /** @p universe's log grew. */
    void logged(quint32 universe);
    /** One line for the files (queued to the writer's thread). */
    void fileLine(const QString &board, qint64 msecs, const QString &line);

private slots:
    /** A plugin's raw value (connected by name: plugin DLLs). */
    void slotPluginValue(quint32 universe, quint32 input, quint32 channel, uchar value, const QString &key);

private:
    void add(quint32 universe, Direction dir, const QByteArray &bytes, const QString &text);
    QString controlName(quint32 universe, quint32 channel) const;
    void slotRawInput(QLCIOPlugin *plugin, quint32 input, quint32 channel, uchar value);

    void toFile(const QString &board, const Entry &e);

    Doc *m_doc;
    QThread *m_thread = nullptr;
    BoardLogWriter *m_writer = nullptr;
    bool m_keepOnDisk = true;
    QHash<quint32, QList<Entry>> m_entries;
    /** A board just found again: until when (ms since the epoch) every message
     *  it sends is counted, and how many came (bench R1.10). */
    QHash<quint32, qint64> m_listenUntil;
    QHash<quint32, int> m_heardAfterReplug;
    int m_listenMs = kListenMs;
    QSet<quint32> m_silent;
    /** A board gone: a serial per universe, so a "Still gone" timer that
     *  outlived its board's return (or a later going) says nothing. */
    QHash<quint32, quint64> m_goneSerial;
    int m_stillGoneMs = kStillGoneMs;
    QList<Entry> m_ports;
    QList<QPointer<QLCIOPlugin>> m_watched;
};

/** @} */

#endif
