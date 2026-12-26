/*
  Q Light Controller
  inputpatch.cpp

  Copyright (c) Heikki Junnila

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

#if defined(WIN32) || defined(Q_OS_WIN)
#   include <Windows.h>
#else
#   include <unistd.h>
#endif

#include <QDebug>
#include <QThread>

#include "qlcinputchannel.h"
#include "qlcioplugin.h"
#include "inputpatch.h"
#include "hazardfastpath.h"
#include "hazardinputtap.h"
#include "surfacelayout.h"
#include "universe.h"
#include "iodeferral.h"

#define GRACE_MS 1

/*****************************************************************************
 * Initialization
 *****************************************************************************/

InputPatch::InputPatch(QObject *parent)
    : QObject(parent)
    , m_universe(UINT_MAX)
    , m_plugin(NULL)
    , m_pluginLine(QLCIOPlugin::invalidLine())
    , m_profile(NULL)
    , m_nextPageCh(USHRT_MAX)
    , m_prevPageCh(USHRT_MAX)
    , m_pageSetCh(USHRT_MAX)
{
}

InputPatch::InputPatch(quint32 inputUniverse, QObject* parent)
    : QObject(parent)
    , m_universe(inputUniverse)
    , m_plugin(NULL)
    , m_pluginLine(QLCIOPlugin::invalidLine())
    , m_profile(NULL)
    , m_nextPageCh(USHRT_MAX)
    , m_prevPageCh(USHRT_MAX)
    , m_pageSetCh(USHRT_MAX)
{
}

InputPatch::~InputPatch()
{
    // First: the device's thread may be giving us a value right now.
    if (m_hazardTap != nullptr)
        m_hazardTap->setPatch(nullptr);
    if (m_plugin != NULL)
    {
        // After the locks (IODeferral): a reader that stopped answering waits there.
        QLCIOPlugin *plugin = m_plugin;
        const quint32 line = m_pluginLine, universe = m_universe;
        IODeferral::run([plugin, line, universe]() { plugin->closeInput(line, universe); return true; });
    }
}

/*****************************************************************************
 * Properties
 *****************************************************************************/

bool InputPatch::set(QLCIOPlugin* plugin, quint32 input, QLCInputProfile* profile)
{
    bool result = false;

    // Deaf to the device's own thread while what it reads here changes.
    if (m_hazardTap != nullptr)
        m_hazardTap->setPatch(nullptr);
    {
        QMutexLocker locker(&m_inputBufferMutex);
        m_hazardAtOnce.clear();
    }

    qDebug() << "InputPatch::set - plugin:" << ((plugin == NULL)?"None":plugin->name())
             << ", line:" << input
             << ", profile:" << ((profile == NULL)?"None":profile->name());

    if (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine())
    {
        disconnect(m_plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)),
                   this, SLOT(slotValueChanged(quint32,quint32,quint32,uchar,QString)));
        disconnect(m_hazardConnection);
        disconnect(m_plugin, SIGNAL(timeCodeChanged(quint32,quint32,quint32,uchar)),
                   this, SLOT(slotTimeCodeChanged(quint32,quint32,quint32,uchar)));
        disconnect(m_plugin, SIGNAL(sysExReceived(quint32,quint32,QByteArray)),
                   this, SLOT(slotSysExReceived(quint32,quint32,QByteArray)));
        QLCIOPlugin *old = m_plugin;
        const quint32 line = m_pluginLine, universe = m_universe;
        IODeferral::run([old, line, universe]() { old->closeInput(line, universe); return true; });
    }

    /* Another plugin, as OutputPatch::set(): what the old one was told means
       nothing to it, and reconnect() would replay it (a board's MIDI channel,
       an Art-Net universe) when the new device comes back. */
    if (m_plugin != NULL && plugin != m_plugin)
        m_parametersCache.clear();

    m_plugin = plugin;
    m_pluginLine = input;
    m_profile = profile;
    readFolds();
    m_inputUID = (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine())
                 ? m_plugin->inputs().value(int(m_pluginLine)) : QString();
    m_usbId = (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine())
              ? m_plugin->inputUsbId(m_pluginLine) : QString();
    // The device it is patched to (0: the plugin can't tell): followed by it.
    m_deviceId = (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine())
                 ? m_plugin->inputDeviceId(m_pluginLine) : 0;

    if (m_plugin != NULL)
    {
        emit pluginNameChanged();
        if (m_pluginLine != QLCIOPlugin::invalidLine())
            emit inputNameChanged();
        if (m_profile != NULL)
            emit profileNameChanged();
    }

    /* Open the assigned plugin input */
    if (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine())
    {
        connect(m_plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)),
                this, SLOT(slotValueChanged(quint32,quint32,quint32,uchar,QString)));
        /* The spotter's Hold let go and their Kill (board Q352/Q353, the
           second review's 7): on the plugin's own thread, before anything
           is queued to the main thread -- a busy GUI never keeps a hazard
           out. Only those two controls do anything (HazardFastPath). */
        // By name: every plugin DLL has its own QLCIOPlugin (dllsignals_test).
        m_hazardConnection = connect(m_plugin, SIGNAL(valueChanged(quint32,quint32,quint32,uchar,QString)),
                                     this, SLOT(slotHazardValue(quint32,quint32,quint32,uchar,QString)),
                                     Qt::DirectConnection);
        /* MIDI boards and game controllers are read on a thread of their
           own, and their valueChanged() is queued to the main thread before
           it comes here: those two controls straight from that thread. */
        if (m_hazardTap == nullptr || m_hazardTap->parent() != m_plugin)
            m_hazardTap = HazardInputTap::on(m_plugin);
        m_hazardTap->setPatch(this);
        connect(m_plugin, SIGNAL(timeCodeChanged(quint32,quint32,quint32,uchar)),
                this, SLOT(slotTimeCodeChanged(quint32,quint32,quint32,uchar)));
        connect(m_plugin, SIGNAL(sysExReceived(quint32,quint32,QByteArray)),
                this, SLOT(slotSysExReceived(quint32,quint32,QByteArray)));
        /* After the locks when an IODeferral is open (true for now:
           InputOutputMap::setInputPatch() says how it went). */
        QLCIOPlugin *plugin = m_plugin;
        const quint32 line = m_pluginLine, universe = m_universe;
        result = IODeferral::run([plugin, line, universe]() { return plugin->openInput(line, universe); });

        if (m_profile != NULL)
            setProfilePageControls();
    }
    return result;
}

bool InputPatch::set(QLCInputProfile *profile)
{
    if (m_plugin == NULL || m_pluginLine == QLCIOPlugin::invalidLine())
        return false;

    m_profile = profile;
    readFolds();

    if (m_profile != NULL)
        setProfilePageControls();

    emit profileNameChanged();

    return true;
}

bool InputPatch::reconnect()
{
    if (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine())
    {
        /* The device on the line now (another, if one took its place): the
           plugin's list says, not the open -- read here, as the patch is
           reconnected, not when the deferred open runs (IODeferral). */
        m_deviceId = m_plugin->inputDeviceId(m_pluginLine);
        QLCIOPlugin *plugin = m_plugin;
        const quint32 line = m_pluginLine, universe = m_universe;
        const QMap<QString, QVariant> params = m_parametersCache;
        return IODeferral::run([plugin, line, universe, params]() {
            plugin->closeInput(line, universe);
#if defined(WIN32) || defined(Q_OS_WIN)
            Sleep(GRACE_MS);
#else
            usleep(GRACE_MS * 1000);
#endif
            const bool ret = plugin->openInput(line, universe);
            if (ret == true)
            {
                for (auto it = params.constBegin(); it != params.constEnd(); ++it)
                {
                    qDebug() << "[InputPatch] restoring parameter:" << it.key() << it.value();
                    plugin->setParameter(universe, line, QLCIOPlugin::Input, it.key(), it.value());
                }
            }
            return ret;
        });
    }
    return false;
}

QLCIOPlugin* InputPatch::plugin() const
{
    return m_plugin;
}

QString InputPatch::pluginName() const
{
    if (m_plugin != NULL)
        return m_plugin->name();
    else
        return KInputNone;
}

quint32 InputPatch::input() const
{
    return m_pluginLine;
}

QString InputPatch::inputName() const
{
    if (m_plugin != NULL && m_pluginLine != QLCIOPlugin::invalidLine() &&
            m_pluginLine < quint32(m_plugin->inputs().count()))
        return m_plugin->inputs()[m_pluginLine];
    else
        return KInputNone;
}

QLCInputProfile* InputPatch::profile() const
{
    return m_profile;
}

QString InputPatch::profileName() const
{
    if (m_profile != NULL)
        return m_profile->name();
    else
        return KInputNone;
}

bool InputPatch::isPatched() const
{
    return input() != QLCIOPlugin::invalidLine();
}

void InputPatch::setChannelMap(const QVector<quint32> &map)
{
    QMutexLocker inputBufferLocker(&m_inputBufferMutex);
    m_channelMap = map;
}

QVector<quint32> InputPatch::channelMap() const
{
    QMutexLocker inputBufferLocker(const_cast<QMutex *>(&m_inputBufferMutex));
    return m_channelMap;
}

void InputPatch::readFolds()
{
    const SurfaceLayout layout = m_profile != NULL ? SurfaceLayout::forProfile(m_profile->name()) : SurfaceLayout();
    QMutexLocker inputBufferLocker(&m_inputBufferMutex);
    m_folds.clear();
    m_foldTwins.clear();
    for (const SurfaceLayout::Fold &f : layout.folds())
    {
        for (quint32 other : f.others)
            m_folds.insert(other, f.channel);
        if (!f.lampFirst)
            m_foldTwins.insert(f.channel, f.others);
    }
}

quint32 InputPatch::heardAs(quint32 channel) const
{
    if (!m_folds.isEmpty())
        channel = m_folds.value(channel, channel);
    return channel < quint32(m_channelMap.size()) ? m_channelMap.at(int(channel)) : channel;
}

QList<quint32> InputPatch::feedbackTwins(quint32 channel) const
{
    QMutexLocker inputBufferLocker(const_cast<QMutex *>(&m_inputBufferMutex));
    return m_foldTwins.isEmpty() ? QList<quint32>() : m_foldTwins.value(channel);
}

quint32 InputPatch::showChannel(quint32 channel) const
{
    QMutexLocker inputBufferLocker(const_cast<QMutex *>(&m_inputBufferMutex));
    return channel < quint32(m_channelMap.size()) ? m_channelMap.at(int(channel)) : channel;
}

quint32 InputPatch::deviceChannel(quint32 channel) const
{
    QMutexLocker inputBufferLocker(const_cast<QMutex *>(&m_inputBufferMutex));
    if (m_channelMap.isEmpty())
        return channel;
    const int at = m_channelMap.indexOf(channel);
    if (at >= 0)
        return quint32(at);
    /* Not where any of its controls go: past the map it is itself,
       inside it nothing of the device lands there. */
    return channel < quint32(m_channelMap.size()) ? QLCIOPlugin::invalidLine() : channel;
}

void InputPatch::setPluginParameter(QString prop, QVariant value)
{
    qDebug() << "[InputPatch] caching parameter:" << prop << value;
    m_parametersCache[prop] = value;
    if (m_plugin != NULL)
    {
        QLCIOPlugin *plugin = m_plugin;
        const quint32 line = m_pluginLine, universe = m_universe;
        IODeferral::run([plugin, line, universe, prop, value]() {
            plugin->setParameter(universe, line, QLCIOPlugin::Input, prop, value);
            return true;
        });
    }
}

void InputPatch::unsetPluginParameter(const QString &prop)
{
    m_parametersCache.remove(prop);
    if (m_plugin != NULL)
    {
        QLCIOPlugin *plugin = m_plugin;
        const quint32 line = m_pluginLine, universe = m_universe;
        IODeferral::run([plugin, line, universe, prop]() {
            plugin->unSetParameter(universe, line, QLCIOPlugin::Input, prop);
            return true;
        });
    }
}

QMap<QString, QVariant> InputPatch::getPluginParameters()
{
    if (m_plugin != NULL)
        return m_plugin->getParameters(m_universe, m_pluginLine, QLCIOPlugin::Input);

    return QMap<QString, QVariant>();
}

void InputPatch::slotHazardValue(quint32 universe, quint32 input, quint32 channel,
                                 uchar value, const QString &key)
{
    Q_UNUSED(key)
    if (input != m_pluginLine || (universe != UINT_MAX && universe != m_universe))
        return;
    {
        QMutexLocker locker(&m_inputBufferMutex);
        channel = heardAs(channel);
        // Given already, as the device read it: one press, not two.
        auto it = m_hazardAtOnce.find(atOnceKey(channel, value));
        if (it != m_hazardAtOnce.end())
        {
            if (--it.value() <= 0)
                m_hazardAtOnce.erase(it);
            return;
        }
    }
    // This show's own path (its Universe's; another Doc's never).
    if (Universe *uni = qobject_cast<Universe *>(parent()))
        if (HazardFastPath *h = uni->hazardFastPath())
            h->feed(m_universe, channel, value);
}

void InputPatch::hazardReadAtOnce(quint32 input, quint32 channel, uchar value)
{
    if (input != m_pluginLine)
        return;
    Universe *uni = qobject_cast<Universe *>(parent());
    HazardFastPath *h = uni != nullptr ? uni->hazardFastPath() : nullptr;
    if (h == nullptr)
        return;
    {
        QMutexLocker locker(&m_inputBufferMutex);
        channel = heardAs(channel);
    }
    /* Its copy is queued only once we return (the plugin says this one
       first), so it never comes before it is counted here. */
    if (h->feed(m_universe, channel, value, true))
    {
        QMutexLocker locker(&m_inputBufferMutex);
        m_hazardAtOnce[atOnceKey(channel, value)]++;
    }
}

void InputPatch::slotValueChanged(quint32 universe, quint32 input, quint32 channel,
                                  uchar value, const QString& key)
{
    // In case we have several lines connected to the same plugin, emit only
    // such values that belong to this particular patch.
    if (input != m_pluginLine)
        return;
    if (universe != UINT_MAX && universe != m_universe)
        return;

    /* Every ON/OFF change must pass through: the value it replaces goes out
       now, not at the next flush -- and, ahead of it, everything read
       before it and not yet given out (the frames flushed and queued, then
       this frame's other values, in the order they came). Only the edge
       going out alone put a press ahead of an older one: the FaderPort's
       Shift held, Stop pressed and let go within one frame (a loaded
       machine, a quick chord), and the desk heard Stop before Shift and
       refused it (the virtual bench, 2026-11-29). It all goes out AFTER
       the lock is let go -- never emit with m_inputBufferMutex held. A
       receiver on this thread (the pad's role lookup:
       ProgrammerController::controllerRole() -> deviceChannel()) takes it
       again, and the GUI froze for good (0.4.0 on ender, a game
       controller). */
    QList<InputFrame> due;
    {
        QMutexLocker inputBufferLocker(&m_inputBufferMutex);
        channel = heardAs(channel);
        InputValue *was = m_inputBuffer.find(channel);
        if (was == nullptr)
        {
            m_inputBuffer.insertNew(channel, InputValue(value, key));
        }
        else if (was->value != value)
        {
            if (was->value == 0 || value == 0)
            {
                due.swap(m_pendingFrames);
                due.append(InputFrame());
                due.last().swap(m_inputBuffer);
                m_inputBuffer.reserve(due.last().size());
                m_inputBuffer.insertNew(channel, InputValue(value, key));
            }
            else
            {
                was->value = value;
                was->key = key;
            }
        }
    }

    for (const InputFrame &frame : std::as_const(due))
        emitValues(frame);
}

void InputPatch::slotTimeCodeChanged(quint32 universe, quint32 input,
                                     quint32 msPosition, uchar fps)
{
    // Only forward timecode arriving on this patch's own line.
    if (input != m_pluginLine)
        return;
    if (universe != UINT_MAX && universe != m_universe)
        return;

    emit inputTimeCodeChanged(m_universe, msPosition, fps);
}

void InputPatch::slotSysExReceived(quint32 universe, quint32 input, const QByteArray &sysEx)
{
    // As timecode: only what arrives on this patch's own line.
    if (input != m_pluginLine)
        return;
    if (universe != UINT_MAX && universe != m_universe)
        return;

    emit inputSysExReceived(m_universe, sysEx);
}

void InputPatch::setProfilePageControls()
{
    if (m_profile != NULL)
    {
        if (m_plugin != NULL)
        {
            const QMap<QString, QVariant> settings = m_profile->globalSettings();
            if (settings.isEmpty() == false)
            {
                QLCIOPlugin *plugin = m_plugin;
                const quint32 line = m_pluginLine, universe = m_universe;
                IODeferral::run([plugin, line, universe, settings]() {
                    for (auto it = settings.constBegin(); it != settings.constEnd(); ++it)
                        plugin->setParameter(universe, line, QLCIOPlugin::Input, it.key(), it.value());
                    return true;
                });
            }
        }
        QMapIterator <quint32,QLCInputChannel*> it(m_profile->channels());
        while (it.hasNext() == true)
        {
            it.next();
            QLCInputChannel *ch = it.value();
            if (ch != NULL)
            {
                if (m_nextPageCh == USHRT_MAX && ch->type() == QLCInputChannel::NextPage)
                    m_nextPageCh = m_profile->channelNumber(ch);
                else if (m_prevPageCh == USHRT_MAX && ch->type() == QLCInputChannel::PrevPage)
                    m_prevPageCh = m_profile->channelNumber(ch);
                else if (m_pageSetCh == USHRT_MAX && ch->type() == QLCInputChannel::PageSet)
                    m_pageSetCh = m_profile->channelNumber(ch);
            }
        }
    }
}

void InputPatch::flush(quint32 universe)
{
    if (universe != UINT_MAX && universe != m_universe)
        return;

    /* Off the GUI thread, the frame goes from the buffer to the queue in
       ONE locked step (round-5 review): a deliverNow() between the two
       would find neither, and the frame would come later -- after the
       pad was reset, as the new device's. */
    const bool here = QThread::currentThread() == thread();
    InputFrame batch;
    {
        QMutexLocker inputBufferLocker(&m_inputBufferMutex);
        if (m_inputBuffer.isEmpty())
            return;
        const int size = m_inputBuffer.size();
        if (here)
            batch.swap(m_inputBuffer);
        else
        {
            m_pendingFrames.append(InputFrame());
            m_pendingFrames.last().swap(m_inputBuffer);
        }
        // The next frame is likely this one's size: no regrowing from empty.
        m_inputBuffer.reserve(size);
    }

    /* Universe::processFaders() flushes on the universe's own thread, once a
       frame, and every receiver lives on the GUI thread: emitting there made
       one queued event per value per receiver (~720,000 a second for 16
       universes of changing Art-Net input, with the event queue's lock fought
       over by every universe thread). One queued call per universe per frame
       instead; the values go out from the GUI thread, in the same order, to
       the same receivers (pb5). The frame waits in m_pendingFrames, so
       deliverNow() can still deliver it first. */
    if (here)
    {
        emitValues(batch);
        return;
    }
    QMetaObject::invokeMethod(this, &InputPatch::deliverPendingFrame, Qt::QueuedConnection);
}

void InputPatch::deliverPendingFrame()
{
    InputFrame batch;
    {
        QMutexLocker inputBufferLocker(&m_inputBufferMutex);
        if (m_pendingFrames.isEmpty())
            return;     // delivered already (deliverNow())
        batch = m_pendingFrames.takeFirst();
    }
    emitValues(batch);
}

void InputPatch::deliverNow()
{
    QList<InputFrame> frames;
    {
        QMutexLocker inputBufferLocker(&m_inputBufferMutex);
        frames.swap(m_pendingFrames);
        if (!m_inputBuffer.isEmpty())
        {
            const int size = m_inputBuffer.size();
            frames.append(InputFrame());
            frames.last().swap(m_inputBuffer);
            m_inputBuffer.reserve(size);
        }
    }
    for (const InputFrame &frame : std::as_const(frames))
        emitValues(frame);
}

void InputPatch::emitValues(const InputFrame &values)
{
    for (const InputFrame::Entry &e : values.entries())
        emit inputValueChanged(m_universe, e.channel, e.value.value, e.value.key);
}
