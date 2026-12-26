/*
  Q Light Controller
  inputpatch.h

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

#ifndef INPUTPATCH_H
#define INPUTPATCH_H

#include <QObject>
#include <QVector>
#include <QHash>
#include <QMap>
#include <QMutex>
#include <QPointer>

#include "qlcinputprofile.h"
#include "qlcengine_export.h"

class QLCIOPlugin;

/** @addtogroup engine Engine
 * @{
 */

#define KInputNone QObject::tr("None")

#define KXMLQLCInputPatchProfile       QStringLiteral("Profile")
#define KXMLQLCInputPatchUniverse      QStringLiteral("Universe")
#define KXMLQLCInputPatchPluginNone    QStringLiteral("None")
#define KXMLQLCInputPatchPlugin        QStringLiteral("Plugin")
#define KXMLQLCInputPatchInput         QStringLiteral("Input")
#define KXMLQLCInputPatch              QStringLiteral("Patch")

/**
 * An InputPatch represents one input universe. One input universe can have
 * exactly one input line from exactly one input plugin (or none at all)
 * assigned. An additional input profile can be provided, which helps users
 * in choosing the input channels (seeing logical channel names pertaining to
 * each individual control in their input devices instead of meaningless channel
 * numbers). Each universe can also be set to block all outgoing traffic
 * (=feedback) towards input plugins.
 */
class QLC_ENGINE_EXPORT InputPatch : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(InputPatch)

    Q_PROPERTY(QString inputName READ inputName NOTIFY inputNameChanged)
    Q_PROPERTY(QString pluginName READ pluginName NOTIFY pluginNameChanged)
    Q_PROPERTY(QString profileName READ profileName NOTIFY profileNameChanged)

    /************************************************************************
     * Initialization
     ************************************************************************/
public:
    InputPatch(QObject* parent = 0);
    InputPatch(quint32 inputUniverse, QObject* parent);
    virtual ~InputPatch();

private:
    /** The universe that this Input patch is attached to */
    const quint32 m_universe;

    /************************************************************************
     * Properties
     ************************************************************************/
public:
    /**
     * Assign an input line in a plugin to an InputPatch.
     *
     * @param plugin A plugin to assign
     * @param input An input line within that plugin to assign
     * @param profile An input profile for a patch (NULL for none)
     * @return true if successful, otherwise false
     */
    bool set(QLCIOPlugin* plugin, quint32 input, QLCInputProfile* profile);

    /**
     * Assign an input profile to the InputPatch
     *
     * @param profile Th reference to an input profile (NULL to unset)
     * @return true if successful, otherwise false
     */
    bool set(QLCInputProfile* profile);

    /** Close & open the current plugin-input combination (if any) */
    bool reconnect();

    /** The plugin instance that has been assigned to a patch */
    QLCIOPlugin* plugin() const;

    /** Friendly name of the plugin assigned to a patch ("None" if none) */
    QString pluginName() const;

    /** An input line provided by the assigned plugin */
    quint32 input() const;
    /** The device this patch opened (QLCIOPlugin::inputDeviceId(); 0: the
     *  plugin can't tell), as of its last set() or reconnect(): a device
     *  that moves to another line is followed by it, not by its name. */
    quint64 deviceId() const { return m_deviceId; }

    /** Friendly name of the assigned input line */
    QString inputName() const;

    /** The name the input line had when it was patched (the device: "Sony
     *  ... DualSense Wireless Controller (serial)", a MIDI port). A device
     *  that goes away and comes back is found again by it, whatever line it
     *  then turns up on -- see InputOutputMap::followInputDevices(). */
    QString inputUID() const { return m_inputUID; }
    /** The USB vendor:product ID of its device when it was patched
     *  (QLCIOPlugin::inputUsbId(); empty: not known). Saved with the show,
     *  so another computer knows the board by it whatever its port name. */
    QString usbId() const { return m_usbId; }

    /** Assigned input profile instance */
    QLCInputProfile* profile() const;

    /** Name of the assigned input profile (empty if none) */
    QString profileName() const;

    /** HID device profile name (maps controller axes/buttons by VID/PID).
     *  Separate from QLCInputProfile — stored as a plain name string. */
    QString hidProfileName() const { return m_hidProfileName; }
    void setHidProfileName(const QString &name) { m_hidProfileName = name; }

    /** Returns true if a valid plugin line has been set */
    bool isPatched() const;

    /**
     * A controller slot's device whose controls sit on other channels than
     * the show's (InputOutputMap::setInputSlot()): @p map[device channel]
     * is the show's channel for it. Channels past its end, and every
     * channel with an empty map, pass through as they are. One lookup per
     * value, nothing allocated.
     */
    void setChannelMap(const QVector<quint32> &map);
    QVector<quint32> channelMap() const;
    /** The show's channel for device channel @p channel. */
    quint32 showChannel(quint32 channel) const;
    /** The device's channel for the show's @p channel (the inverse). */
    quint32 deviceChannel(quint32 channel) const;

    /** The device channels beside @p channel that are the same control of
     *  the board (SurfaceLayout::folds(): the X-Touch One's one fader is any
     *  of a Mackie desk's nine): what it is sent, they are sent too. Empty
     *  on every other board. */
    QList<quint32> feedbackTwins(quint32 channel) const;

    /** Set a parameter specific to the patched plugin */
    void setPluginParameter(QString prop, QVariant value);

    /** Take parameter @p prop off the patched plugin (and the cache) */
    void unsetPluginParameter(const QString &prop);

    /** Retrieve the map of custom parameters set to the patched plugin */
    QMap<QString, QVariant> getPluginParameters();

signals:
    void inputValueChanged(quint32 inputUniverse, quint32 channel,
                           uchar value, const QString& key = 0);

    /** Emitted when the patched plugin delivers an absolute timeline
     *  position (e.g. MIDI Time Code) on this patch's line. */
    void inputTimeCodeChanged(quint32 inputUniverse, quint32 msPosition, uchar fps);
    /** A SysEx message (MSC) arrived on this patch's line. */
    void inputSysExReceived(quint32 inputUniverse, const QByteArray &sysEx);

    void inputNameChanged();
    void pluginNameChanged();
    void profileNameChanged();

public:
    /** A value as its device read it, on the device's own thread, ahead of
     *  the plugin's valueChanged() for it (HazardInputTap): only the
     *  spotter's Hold and Kill are looked at. */
    void hazardReadAtOnce(quint32 input, quint32 channel, uchar value);

private slots:
    /** Every value, on the plugin's own thread (a direct connection):
     *  the spotter's Hold let go and Kill to HazardFastPath. */
    void slotHazardValue(quint32 universe, quint32 input, quint32 channel, uchar value,
                         const QString &key = QString());
    void slotValueChanged(quint32 universe, quint32 input,
                          quint32 channel, uchar value, const QString& key = 0);

    void slotTimeCodeChanged(quint32 universe, quint32 input,
                             quint32 msPosition, uchar fps);
    void slotSysExReceived(quint32 universe, quint32 input, const QByteArray &sysEx);

private:
    /** The reference of the plugin associated by this Input patch */
    QLCIOPlugin* m_plugin;
    /** The plugin line open by this Input patch */
    quint32 m_pluginLine;
    /** The line's name when it was patched (inputUID()) */
    QString m_inputUID;
    QString m_usbId;
    quint64 m_deviceId = 0;
    /** The reference of an input profile if activated by the user (otherwise NULL) */
    QLCInputProfile* m_profile;
    /** HID device profile name assigned by user (stored by name, not pointer) */
    QString m_hidProfileName;
    /** The patch parameters cache */
    QMap<QString, QVariant>m_parametersCache;
    /** Device channel -> show channel (setChannelMap()); guarded by
     *  m_inputBufferMutex, which every value takes anyway */
    QVector<quint32> m_channelMap;
    /** Reads the folds of the profile's layout: once, as it is given. */
    void readFolds();
    /** The channel the board means by device channel @p channel: folded,
     *  then this show's (m_inputBufferMutex held). */
    quint32 heardAs(quint32 channel) const;
    /** Device channel -> the control it is one of, and each control's
     *  others to send to; both guarded by m_inputBufferMutex. */
    QHash<quint32, quint32> m_folds;
    QHash<quint32, QList<quint32>> m_foldTwins;
    /** The plugin's values to HazardFastPath, on its own thread */
    QMetaObject::Connection m_hazardConnection;
    /** The device's, on the device's thread; the plugin's
     *  child, for the next patch once this one has gone */
    QPointer<class HazardInputTap> m_hazardTap;
    /** Hold and Kill values given to HazardFastPath at once, whose copy by
     *  valueChanged() is still to come: not a second press. By channel and
     *  up/down; guarded by m_inputBufferMutex */
    QHash<quint64, int> m_hazardAtOnce;
    static quint64 atOnceKey(quint32 channel, uchar value) { return (quint64(channel) << 1) | (value > 0 ? 1 : 0); }

    /************************************************************************
     * Pages
     ************************************************************************/
private:
    void setProfilePageControls();

private:
    ushort m_nextPageCh, m_prevPageCh, m_pageSetCh;

public:
    void flush(quint32 universe);

    struct InputValue
    {
        InputValue() : value(0) {}
        InputValue(uchar v, QString const& k)
            : value(v)
            , key(k)
        {}
        uchar value;
        QString key;
    };

    /** One frame of input: each control's latest value, given out in the
     *  order the controls first changed in it. A QHash alone gave them out
     *  in its own order, and a press that passed straight through went out
     *  ahead of an older one still buffered: the FaderPort's Stop reached
     *  the desk before the Shift held for it, and Shift+Stop did not stop
     *  (the virtual bench under load, 2026-11-29). A value keeps its first
     *  arrival position in the frame: only a nonzero->nonzero change
     *  updates it in place; an edge flushes the frame first. */
    class InputFrame
    {
    public:
        struct Entry
        {
            quint32 channel;
            InputValue value;
        };

        /** @p channel's value: a new one at the end, a known one in place */
        void insert(quint32 channel, const InputValue &value)
        {
            QHash<quint32, int>::const_iterator it = m_index.constFind(channel);
            if (it == m_index.constEnd())
            {
                m_index.insert(channel, int(m_entries.size()));
                m_entries.append(Entry{ channel, value });
            }
            else
            {
                m_entries[*it].value = value;
            }
        }
        /** @p channel, known NOT to be in this frame (find() said so): at
         *  the end, with no second lookup (the hot path) */
        void insertNew(quint32 channel, const InputValue &value)
        {
            m_index.insert(channel, int(m_entries.size()));
            m_entries.append(Entry{ channel, value });
        }
        /** Room for @p n channels (a frame swapped out leaves its size) */
        void reserve(int n)
        {
            m_entries.reserve(n);
            m_index.reserve(n);
        }
        /** @p channel's value in this frame, or nullptr */
        InputValue *find(quint32 channel)
        {
            QHash<quint32, int>::const_iterator it = m_index.constFind(channel);
            return it == m_index.constEnd() ? nullptr : &m_entries[*it].value;
        }
        bool isEmpty() const { return m_entries.isEmpty(); }
        int size() const { return int(m_entries.size()); }
        void clear()
        {
            m_entries.clear();
            m_index.clear();
        }
        void swap(InputFrame &other)
        {
            m_entries.swap(other.m_entries);
            m_index.swap(other.m_index);
        }
        /** In the order the channels first came */
        const QVector<Entry> &entries() const { return m_entries; }

    private:
        QVector<Entry> m_entries;
        QHash<quint32, int> m_index;
    };

    /** Guards m_inputBuffer and m_channelMap. Held only to copy or swap
     *  them: NEVER while emitting. A receiver of inputValueChanged() on the
     *  same thread may call back in (deviceChannel(), showChannel(),
     *  channelMap(), setChannelMap()), and the mutex is not recursive. */
    QMutex m_inputBufferMutex;
    InputFrame m_inputBuffer;
    /** Frames flushed on a universe thread and not yet delivered on the
     *  GUI thread, oldest first (guarded by m_inputBufferMutex): kept here,
     *  not in a queued call, so deliverNow() can deliver them first. */
    QList<InputFrame> m_pendingFrames;

    /** Deliver, now and in order, every value read and not yet delivered
     *  -- the frames flushed and queued, then the buffer -- before the
     *  device behind this patch is treated as gone (its stop press still
     *  counts; board Q253's fourth review). GUI thread. */
    void deliverNow();

private:
    /** Emit inputValueChanged() for each of @p values, in its order (GUI thread). */
    void emitValues(const InputFrame &values);
    /** The oldest flushed frame, delivered (the universe thread's queued call). */
    void deliverPendingFrame();
};

/** @} */

#endif
