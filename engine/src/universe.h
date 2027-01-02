/*
  Q Light Controller Plus
  universe.h

  Copyright (c) Massimo Callegari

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


#ifndef UNIVERSE_H
#define UNIVERSE_H

#include <QScopedPointer>
#include "qlcengine_export.h"
#include <QSemaphore>
#include <QByteArray>
#include <QThread>
#include <QSet>
#include <QMap>
#include <QVariant>
#include <climits>
#include <atomic>
#include <memory>
#include <array>

#include "inputpatch.h"
#include "qlcchannel.h"
#include "fixturepower.h"
#include "rigowner.h"
#include <QMutex>
#include <QHash>
#include <QPair>

class QXmlStreamReader;
class QLCInputProfile;
class ChannelModifier;
class InputOutputMap;
class GenericFader;
class QLCIOPlugin;
class GrandMaster;
class OutputPatch;
class InputPatch;
class Doc;
class UniverseTape;

/** @addtogroup engine Engine
 * @{
 */

#define UNIVERSE_SIZE 512

#define KXMLQLCUniverse             QStringLiteral("Universe")
#define KXMLQLCUniverseName         QStringLiteral("Name")
#define KXMLQLCUniverseID           QStringLiteral("ID")
#define KXMLQLCUniversePassthrough  QStringLiteral("Passthrough")
#define KXMLQLCUniverseOwner        QStringLiteral("Owner")

#define KXMLQLCUniverseInputPatch    QStringLiteral("Input")
#define KXMLQLCUniverseOutputPatch   QStringLiteral("Output")
#define KXMLQLCUniverseFeedbackPatch QStringLiteral("Feedback")

#define KXMLQLCUniversePlugin           QStringLiteral("Plugin")
#define KXMLQLCUniverseLine             QStringLiteral("Line")
#define KXMLQLCUniverseLineUID          QStringLiteral("UID")
#define KXMLQLCUniverseProfileName      QStringLiteral("Profile")
#define KXMLQLCUniverseHIDProfileName   QStringLiteral("HIDProfile")
#define KXMLQLCUniversePluginParameters QStringLiteral("PluginParameters")
#define KXMLQLCUniverseNetwork          QStringLiteral("Network")
#define KXMLQLCUniverseUsbId            QStringLiteral("UsbId")
#define KXMLQLCUniverseInputSlot        QStringLiteral("InputSlot")
#define KXMLQLCUniverseInputSlotDevice  QStringLiteral("Device")
#define KXMLQLCUniverseInputSlotAny     QStringLiteral("Any")
#define KXMLQLCUniverseInputSlotRoles   QStringLiteral("Roles")

/** Universe class contains input/output data for one DMX universe
 */
class QLC_ENGINE_EXPORT Universe : public QThread
{
    Q_OBJECT
    Q_DISABLE_COPY(Universe)

    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    Q_PROPERTY(quint32 id READ id CONSTANT)
    Q_PROPERTY(bool passthrough READ passthrough WRITE setPassthrough NOTIFY passthroughChanged)
    Q_PROPERTY(InputPatch *inputPatch READ inputPatch NOTIFY inputPatchChanged)
    Q_PROPERTY(int outputPatchesCount READ outputPatchesCount NOTIFY outputPatchesCountChanged)
    Q_PROPERTY(bool hasFeedback READ hasFeedback NOTIFY hasFeedbackChanged)

public:
    /** Construct a new Universe */
    Universe(quint32 id = invalid(), GrandMaster *gm = NULL, QObject *parent = 0);

    /** Destructor */
    virtual ~Universe();

    /**
     * Channel types.
     * This is a bit mask to facilitate easy AND-mode type filtering
     */
    enum ChannelType
    {
        Undefined  = 0,
        LTP        = 1 << 0,
        HTP        = 1 << 1,
        Intensity  = 1 << 2,
        /* Output rules (Fixture::OutputRules), set by OutputRuleKeeper
           through setOutputRules(). setChannelCapability() keeps them:
           they belong to the fixture's rules, not its channel's role, and
           the keeper clears them when the fixture leaves the address. */
        GMExempt        = 1 << 3,   //!< the Grand Master leaves it be
        BlackoutExempt  = 1 << 4,   //!< Blackout (and Blind) sends its live value
        SwitchOutput    = 1 << 5,   //!< a relay: 0 or 255, never GM-scaled
        OnAtOpenOutput  = 1 << 6,   //!< full when nothing sets it (when armed)
        ShowOnlyOutput  = 1 << 7,   //!< only a real run drives it (setShowOnlyLive)
        OutputRuleBits  = GMExempt | BlackoutExempt | SwitchOutput | OnAtOpenOutput
                          | ShowOnlyOutput
    };

    static quint32 invalid() { return UINT_MAX; }

    /**
     * Set a friendly name for this universe
     */
    void setName(QString name);

    /**
     * Retrieve the universe friendly name
     */
    QString name() const;

    /**
     * Set the universe ID (or index)
     */
    void setID(quint32 id);

    /**
     * Retrieve the universe ID
     */
    quint32 id() const;

    /**
     * Returns the number of channels used in this universe
     */
    ushort usedChannels();

    /**
     * Returns the total number of channels in this universe
     */
    ushort totalChannels();

    /**
     * Returns if the universe has changed since the last MasterTimer tick
     */
    bool hasChanged();

    /**
     * Enable or disable the passthrough mode for this universe
     */
    void setPassthrough(bool enable);

    /**
     * Returns if the universe is in passthrough mode
     */
    bool passthrough() const;

    /**
     * Enable or disable the monitor mode for this universe
     */
    void setMonitor(bool enable);

    /**
     * Returns if the universe is in monitor mode
     */
    bool monitor() const;

    /**
     * Fork "Blind" support: when enabled, dumpOutput() skips the physical
     * output plugins while processFaders() still emits universeWritten(), so
     * the 2D monitor / preview keeps updating but the stage rig stays dark.
     * Distinct from blackout (which pushes zeros to the plugins). Not
     * persisted; toggled by the Programming tab's Blind button.
     */
    void setInhibitOutput(bool enable);
    bool inhibitOutput() const;

    uchar applyPassthrough(int channel, uchar value);

    /** A hazard held safe (OutputRuleKeeper's hazard arming, Q352/Q353):
     *  the input passthrough never reaches @p channel while @p held, as it
     *  never reaches a Show-only one. Any thread (read per channel only
     *  while passthrough is on). */
    void setPassthroughHeld(int channel, bool held)
    {
        if (channel >= 0 && channel < int(m_passthroughHeld.size()))
            m_passthroughHeld[size_t(channel)].store(held, std::memory_order_relaxed);
    }
    /** The show's spotter controls' own path (HazardFastPath, held by the
     *  InputOutputMap): the input patch feeds it on the plugin's thread. */
    void setHazardFastPath(class HazardFastPath *path) { m_hazardFast.store(path, std::memory_order_release); }
    class HazardFastPath *hazardFastPath() const { return m_hazardFast.load(std::memory_order_acquire); }
    bool passthroughHeld(int channel) const
    {
        return channel >= 0 && channel < int(m_passthroughHeld.size())
               && m_passthroughHeld[size_t(channel)].load(std::memory_order_relaxed);
    }

    /**
     * Group masters (GroupMasters, 0.4): a scale for each channel, 0..255
     * (255: none), applied to an intensity channel's value in the post-fader
     * stage just before the Grand Master -- so to everything the Grand
     * Master scales (cues, effects, override hits, Highlight, Flash, Focus),
     * never to a parked, Ignore-GM or relay channel. @a scales holds one
     * byte per channel from 0; channels past its end are 255. The channels
     * whose scale changed are worked out again at once. Any thread.
     */
    void setGroupMasters(const QByteArray &scales);

    /** The group master scale of @a channel (255: none) */
    uchar groupMaster(int channel) const;

protected slots:
    /**
     * Called every time the Grand Master changed value
     */
    void slotGMValueChanged();

protected:
    /**
     * Apply Grand Master to the value.
     *
     * @param channel The channel to apply Grand Master to
     * @param value The value to write
     *
     * @return Value filtered through grand master (if applicable)
     */
    uchar applyGM(int channel, uchar value);

    /**
     * Work out the output of a 16-bit pair as one number while a master is
     * scaling it: scaled byte by byte, a fade under a master saw-toothed (at
     * 50%, 0x81FF went out as 0x4180 and the next step, 0x8200, as 0x4100).
     *
     * @param channel Either byte of the pair
     * @param role Its role (m_pairRole)
     *
     * @return false when the pair must go byte by byte: no master is scaling
     *         it, or its two bytes are not treated alike (exempt, parked...)
     */
    bool updatePostGMPair(int channel, quint8 role);

    uchar applyModifiers(int channel, uchar value);
    void updatePostGMValue(int channel);

signals:
    void nameChanged();
    void passthroughChanged();

protected:
    /** The universe ID */
    quint32 m_id;
    /** The universe friendly name */
    QString m_name;
    /** Reference to the Grand Master to perform values scaling */
    GrandMaster *m_grandMaster;
    /** Variable that determine if a universe is in passthrough mode */
    bool m_passthrough;
    /** setPassthroughHeld(): a hazard held safe, per channel */
    std::array<std::atomic<bool>, 512> m_passthroughHeld {};
    std::atomic<class HazardFastPath *> m_hazardFast { nullptr };
    /** Flag to monitor the universe changes */
    bool m_monitor;
    /** Fork Blind: when true, dumpOutput() skips the physical plugins. Set
     *  on the GUI thread, read by the Universe thread each frame (TSan L3). */
    std::atomic<bool> m_inhibitOutput { false };

    /************************************************************************
     * Patches
     ************************************************************************/
public:
    /** Returns true if this universe is patched with an input, output OR feedback
     *  otherwise returns false */
    bool isPatched();

    /** Sets an input patch for this Universe, and connect to it to receive signals */
    bool setInputPatch(QLCIOPlugin *plugin, quint32 input,
                       QLCInputProfile *profile = NULL);

    /** Add/Remove/Replace an output patch on this Universe */
    bool setOutputPatch(QLCIOPlugin *plugin, quint32 output, int index = 0,
                        const QMap<QString, QVariant> &params = QMap<QString, QVariant>());

    /** Add/Replace an output patch at @p index whose saved interface
     *  identity @p pendingUID did not match any line @p plugin currently
     *  offers -- see OutputPatch::setPending(). Never deletes: unlike
     *  setOutputPatch(), there is no "clear this patch" meaning here, only
     *  "remember it, unresolved". */
    bool setOutputPatchPending(QLCIOPlugin *plugin, const QString &pendingUID, int index = 0,
                               quint32 savedLine = UINT_MAX, const QString &network = QString(),
                               bool byNumber = false);

    /** A pending (or held) output patch at @p index found its line again:
     *  opened on @p line under the frame lock (OutputPatch::resolvePending()) */
    bool resolveOutputPatch(int index, quint32 line);

    /** Sets a feedback patch for this Universe */
    bool setFeedbackPatch(QLCIOPlugin *plugin, quint32 output);

    /** Flag that indicates if this Universe has a patched feedback line */
    bool hasFeedback() const;

    /**
     * Get the reference to the input plugin associated to this universe.
     * If not present NULL is returned.
     */
    InputPatch *inputPatch() const;

    /**
     * Get the reference to the output plugin associated to this universe.
     * If not present NULL is returned.
     */
    Q_INVOKABLE OutputPatch *outputPatch(int index) const;

    /** Return the number of output patches associated to this Universe */
    int outputPatchesCount() const;

    /**
     * Get the reference to the feedback plugin associated to this universe.
     * If not present NULL is returned.
     */
    OutputPatch *feedbackPatch() const;

    /**
     * This is the actual function that writes data to an output patch
     * A flag indicates if data has changed since previous iteration.
     * Every frame sent passes here: the Show-only channels are held in it
     * (setShowOnlyLive()) whoever calls it -- the frame, Blackout, leaving
     * Blind, a maintenance send. Serialised with processFaders().
     */
    void dumpOutput(const QByteArray& data, bool dataChanged);

    void flushInput();

protected slots:
    /** Slot called every time an input patch sends data */
    void slotInputValueChanged(quint32 universe, quint32 channel, uchar value, const QString& key = 0);

signals:
    /** Everyone interested in input data should connect to this signal */
    void inputValueChanged(quint32 universe, quint32 channel, uchar value, const QString& key = 0);

    /** Notify the listeners that the input patch has changed */
    void inputPatchChanged();

    /** Notify the listeners that one output patch has changed */
    void outputPatchChanged();

    /** Notify the listeners that the number of output patches has changed */
    void outputPatchesCountChanged();

    /** Notify the listeners that a feedback line has been patched/unpatched */
    void hasFeedbackChanged();

    /** The first Show-only channel was marked (none before): the I/O map
     *  holds its hardware outputs (N2, outputpatch.h) */
    void showOnlyStarted();
    /** The last Show-only channel was unmarked: the I/O map lets those
     *  holds go (N4) */
    void showOnlyEnded();

private:
    /** Reference to the input patch associated to this universe. */
    InputPatch *m_inputPatch;

    /** List of references to the output patches associated to this universe. */
    QList<OutputPatch*> m_outputPatchList;

    /** Reference to the feedback patch associated to this universe. */
    OutputPatch *m_fbPatch;

    /** A new output patch, its closing frame this universe's */
    OutputPatch *newOutputPatch();

    /** What a new output patch's Blackout is (setNewPatchBlackout()) */
    bool m_newPatchBlackout = false;

private:
    // Connect to inputPatch's valueChanged signal
    void connectInputPatch();
    // Disconnect from inputPatch's valueChanged signal
    void disconnectInputPatch();

    /************************************************************************
     * Channels capabilities and modifiers
     ************************************************************************/
public:
    /**
     * Define the capabilities of a channel in this universe
     *
     * @param channel The channel absolute index in the universe
     * @param group The group this channel belongs to
     * @param isHTP Flag to force HTP/LTP behaviour
     */
    void setChannelCapability(ushort channel, QLCChannel::Group group, ChannelType forcedType = Undefined);

    /**
     * Mark @a coarse and the channel after it as the two bytes of one 16-bit
     * value, so the masters scale them together. setChannelCapability() on
     * either byte undoes it: a patch marks its pairs after its capabilities.
     */
    void setChannelPair(ushort coarse);

    /** @a channel is no longer part of a 16-bit pair, nor is its partner */
    void clearChannelPair(ushort channel);

    /** Retrieve the capability mask of the given channel index
     *
     * @param channel The channel absolute index in the universe
     */
    uchar channelCapabilities(ushort channel);

    /**
     * Set the default value of a DMX channel to be considered on reset
     *
     * @param channel The channel absolute index in the universe
     * @param value the default DMX value
     */
    void setChannelDefaultValue(ushort channel, uchar value);

    /** Assign a Channel Modifier to the given channel index
      * $modifier can be NULL if the channel has no modifier */
    void setChannelModifier(ushort channel, ChannelModifier *modifier);

    /** Return the Channel Modifier assigned to the given channel
      * or NULL if none or not valid */
    ChannelModifier *channelModifier(ushort channel);

protected:
    /** An array of each channel's capabilities. This helps to optimize HTP/LTP/Relative checks */
    QScopedPointer<QByteArray> m_channelsMask;

    /** Vector of pointer to ChannelModifier classes. If not NULL, they will modify
     *  a DMX value right before HTP/LTP check and before being assigned to preGM */
    QVector<ChannelModifier*> m_modifiers;

    /** Modified channels with the non-modified value at 0.
     *  This is used for ranged initialization operations. */
    QScopedPointer<QByteArray> m_modifiedZeroValues;

    /************************************************************************
     * Faders
     ************************************************************************/
public:
    /* Precedence, lowest first: requestFader() keeps m_faders sorted by
       priority and processFaders() writes them in that order, after
       zeroIntensityChannels(). An HTP channel takes the highest value of
       the faders that write it -- unless a fader's channel is Override,
       which replaces what the faders below it wrote. LTP channels take the
       last (so highest-priority) writer.

         Hold        a held last look (LastLookEffect): a base under
                     everything, merged like a running function -- HTP
                     with intensity, any function's write takes an LTP
                     channel (and a starting cue releases its fixtures).
         Tracked ... SimpleDesk   functions, the programmer, the desk.
                     In it, Override holds the scenes that win what
                     they touch, intensity too: an edit preview
                     (Scene::setEditOverride) and a Show track set to
                     Override. Their channels are FadeChannel::Override
                     | EditOverride (writeOverride): they replace the
                     faders below, HTP among themselves; let go of when
                     the scene stops, so its fade-out ends in what plays
                     underneath.
         HitOverride a Show Tree override hit (Collection::setHitOverride):
                     over everything the show plays, effects too. Its
                     faders mix (GenericFader::startOverrideMix,
                     writeMix): each channel goes from what the faders
                     below wrote this frame to the hit's value over its
                     fade in, and back to what they write then over its
                     fade out -- intensity pulled down as well as up, the
                     last fired on top. The hit's own effects have faders
                     here too, over its values (EffectScriptRunner).
         Highlight   the highlighted fixtures (HighlightEffect), Override:
                     their highlight look over anything running. The Grand
                     Master and Blackout still apply.
         Flash       a flash to identify a fixture (ProgrammerFlasher),
                     Override, for its length; GM and Blackout apply.
         Focus       Focus mode's heads (FocusSession), Override: it takes
                     over the heads it focuses; GM and Blackout apply.
         Park        parked fixtures (ParkEffect), Override and past the
                     Grand Master (writePastGM): a parked channel sends
                     its parked value whatever runs and wherever the Grand
                     Master is. Blackout still takes it out, as it does
                     everything but Ignore-Blackout fixtures (an Ignore-
                     Blackout fixture that is parked sends its park through
                     Blackout too). Blind mutes it like everything else.

       After the faders, the post-fader stage works out what goes out, the
       same on every path that does (the frame, a Grand Master move, an
       output-rule change; updatePostGMValue()): the Grand Master (not on
       Ignore-GM, relay or parked channels), the modifiers, the On-when-not-
       in-use floor on channels nothing sets, a relay's snap; then the
       auto-open shutters. Blackout and Blind are applied to that on the way
       out (dumpOutput()).

       Nothing writes into the pre-GM buffer from outside a fader to hold a
       level: processFaders() zeroes intensity every frame, so such a write
       never reaches the output (bug B1). See OutputLayer. */
    enum FaderPriority
    {
        Hold = -3,       /** Under everything: a held last look (LastLookEffect) */
        Tracked = -2,    /** Under everything: a cue list's tracked state put back
                            after Back or a jump (ChaserRunner::restack) */
        Background = -1, /** Below Auto: the Show timeline's base layer, so a
                            Virtual Console action at Auto overrides it per-channel */
        Auto = 0,
        Override,
        HitOverride, /** Over Override: a Show Tree override hit (its faders mix, writeMix) */
        Flashing, /** Priority to override slider values and running chasers by flash scene */
        SimpleDesk,
        Highlight,  /** Over everything that runs: the highlighted fixtures */
        Flash,      /** Over Highlight: a fixture flashed to identify it */
        Focus,      /** Over Flash: the heads Focus mode is using */
        Park,       /** Over everything that plays: the parked fixtures */
        /* A channel held from the Virtual Console (a fader mapped to a page
           of a board) goes here, between Park and the desk, once there is
           one: second only to the Simple Desk (docs/project/TODO.md). */
        Desk,       /** Over everything, Park too: what the Simple Desk holds */
        Safety      /** Over the Simple Desk: the hazards held safe, and fired
                        by their cue (OutputRuleKeeper) */
    };

    /** Request a new GenericFader used to compose the final values of
     *  this Universe. The caller is in charge of adding/removing
     *  FadeChannels and eventually dismiss a fader when no longer needed.
     *  If a fade out transition is needed, this Universe
     *  is in charge of completing it and dismissing the fader. */
    QSharedPointer<GenericFader> requestFader(FaderPriority priority = Auto);

    /** Dismiss a fader requested with requestFader, which is no longer needed */
    void dismissFader(QSharedPointer<GenericFader> fader);

    /** Request a new priority for a fader with the provided intance */
    void requestFaderPriority(QSharedPointer<GenericFader> fader, FaderPriority priority);

    /** Request a new fader (as requestFader()) that stays after every
     *  other fader of @p priority, even one requested later
     *  (GenericFader::onTopOfPriority()); of two of those the higher
     *  @p rank (GenericFader::topRank()). */
    QSharedPointer<GenericFader> requestTopFader(FaderPriority priority, int rank = 1);

    /** Keep the show's last seconds on @p tape, a frame at a time (OutputTape);
     *  null, as it is without an effect that plays them: nothing is kept. */
    void setTape(const QSharedPointer<UniverseTape> &tape);
    /** The one it writes. Main thread, which sets it. */
    QSharedPointer<UniverseTape> tape() const { return m_tape; }

    /** Retrieve a modifiable list of the currently active faders */
    QList<QSharedPointer<GenericFader> > faders();

    /** Whether a fader of one of @p functionIds (its parent function) is
     *  on this universe still -- a scene that has stopped keeps its fader
     *  while it fades out -- in @p has. False, @p has as it was, when the
     *  faders are being worked this moment: nothing waited for (a board's
     *  meter, on the main thread, BoardTransport::meterTick()). */
    bool tryHasFadersOf(const QSet<quint32> &functionIds, bool *has);

    /** Set every running fader with $functionID as parent,
     *  to the requested pause state */
    void setFaderPause(quint32 functionID, bool enable);

    /** Every function's fader of this universe fades out over @p fadeTime,
     *  whatever its function's own time (GenericFader::fadeAndStop()); what
     *  an effect or an override hit has on the wire fades from there.
     *  This is used from the fadeAndStopAll functionality, which stops the
     *  effects themselves after it. */
    void setFaderFadeOut(int fadeTime);

    /** STOP ALL: no function's fader fades out any more, the ones already on
     *  their way included (GenericFader::cutFadeOut()). Any thread. */
    void cutFaderFadeOuts();

    /** The faders of functions @a functionIDs write nothing until let go
     *  of (an empty set): they keep running, unseen. The Show Tree holds a
     *  cue list running for real off stage this way while its Design
     *  preview has the stage (ShowTreeController::runHeldOffStage()). */
    void setFunctionsHeld(const QSet<quint32> &functionIDs);
    /** Something other than @p but lights fixture @p fixtureID by one of
     *  @p channels: a level above 0 it is at or coming up to, or an effect on
     *  it, however low that is this frame. What is on its way out, held off
     *  stage or asked for by no one is not. Any thread. */
    bool isLitBy(quint32 fixtureID, const QList<quint32> &channels, const QSet<quint32> &but);
    /** An effect is moving channel @p channel of @p fixtureID now. Any thread. */
    bool isEffectOn(quint32 fixtureID, quint32 channel);

    /** Time from the timer's tick to this universe's frame having gone to its
     *  outputs, as counts per kSendLatencyBucketUs microseconds (the last
     *  bucket holds everything longer). The tick is only timed from the timer
     *  thread's side, so this is what the universe threads add to the frame. */
    static constexpr int kSendLatencyBuckets = 161;
    static constexpr int kSendLatencyBucketUs = 250;
    QVector<quint32> sendLatencyHistogram() const;
    /** What the universe threads got from the system */
    enum ThreadScheduling { ThreadsNormal, ThreadsElevated, ThreadsRealtime, ThreadsRefused };
    static ThreadScheduling threadScheduling();

    /** What the universe threads ask the system for (Settings ▸ Performance
     *  ▸ Universe threads, per computer). Standard: ordinary threads.
     *  Responsive: macOS user-interactive QoS. Real-time: macOS
     *  time-constraint policy, Linux SCHED_FIFO one level under the timer's
     *  (when granted). Running threads change at their next frame. */
    enum ThreadPriority { PriorityStandard, PriorityResponsive, PriorityRealtime };
    static void setThreadPriority(ThreadPriority priority);
    /** The one in effect: QLC_UNIVERSE_SCHED (standard|qos|rt) when it is
     *  set, else the one set, else defaultThreadPriority() */
    static ThreadPriority threadPriority();
    /** This platform's default (docs/performance.md#universe-threads) */
    static ThreadPriority defaultThreadPriority();
    /** Whether QLC_UNIVERSE_SCHED overrides the setting */
    static bool threadPriorityOverridden();

    /** The most universes real-time threads serve in time with @a cores
     *  performance cores at @a hz frames a second (macOS; worked out in
     *  docs/performance.md#universe-threads) */
    static int realtimeThreadLimitFor(int cores, uint hz);
    /** This computer's, at the frame rate in use; -1: no limit (not macOS) */
    static int realtimeThreadLimit();
    /** For tests: another limit, on any platform; -1 is the computer's own */
    static void setRealtimeThreadLimit(int universes);
    /** The universe threads running now */
    static int runningThreads();
    /** What @a universes threads run as when @a asked is set: Standard past
     *  @a limit (-1: none), where Real-time would make the timer wake late */
    static ThreadPriority threadPriorityFor(ThreadPriority asked, int universes, int limit);
    /** What they run as now: threadPriority(), held to the limit unless
     *  QLC_UNIVERSE_SCHED asks (a measurement gets what it asks for) */
    static ThreadPriority threadPriorityInUse();
    /** Whether @a priority does anything on this platform */
    static bool threadPrioritySupported(ThreadPriority priority);
    void resetSendLatency();

public slots:
    void tick();

public:
    /** Start the DMX writer thread without an event loop's wakeup pipe.
     *  run() never runs an event loop (a semaphore paces it), yet every
     *  QThread's default event dispatcher opens a pipe (two descriptors on
     *  macOS, an eventfd on Linux): 158 descriptors for a 79-universe show,
     *  2048 at universe 1024. When the computer's file table is all but full,
     *  that pipe fails and Qt aborts ("Cannot continue without a thread
     *  pipe"). Use this, not start(). */
    void startThread();

protected:
    void processFaders();
    friend class ShowTree_Test; // drives frames by hand, no `#define protected public`
    friend class PixelBoxes_Test;
    friend class SteppedShow;         // the tests' hand-stepped clock
    friend class FocusMode_Test;      // the focus light's DMX at the emergency stop (Q258)
    friend class DeskRecord_Test;     // a bare STOP's release fades (board Q397)
    friend class SurfaceSim_Test;     // a board's layer ride on the output

    /** DMX writer thread worker method */
    void run() override;
    /** On the universe thread: setThreadPriority()'s, once per change */
    void applyThreadPriority();

    /*********************************************************************
     * Power limits
     *********************************************************************/
public:
    /** A fixture held to a maximum draw: its first channel in this universe
     *  and its draw model (PowerModel). */
    struct PowerLimit
    {
        quint32 fixtureId;
        int base;
        PowerModel model;
    };

    /** The fixtures held to a maximum draw in this universe (PowerLimiter). */
    void setPowerLimits(const QVector<PowerLimit> &limits);

    /** The fixtures held back as of the last output: fixture -> (amps it
     *  asks for, amps it is held to). */
    QHash<quint32, QPair<double, double> > powerHeldBack() const;

private:
    /** Hold each limited fixture in @p out to its maximum draw, scaling its
     *  emitters together so its colour stays. False when none is limited. */
    bool applyPowerLimits(QByteArray &out);

    mutable QMutex m_powerMutex;
    QVector<PowerLimit> m_powerLimits;
    QHash<quint32, QPair<double, double> > m_powerHeldBack;
    QByteArray m_lastLimited;

    /*********************************************************************
     * Output rules
     *********************************************************************/
public:
    /** The output-rule bits (GMExempt, BlackoutExempt, SwitchOutput,
     *  OnAtOpenOutput) of every channel, UNIVERSE_SIZE bytes; channels
     *  past the end have none. Only the rule bits of the channel mask
     *  change, one byte write each, so the universe thread never sees a
     *  channel without its HTP/LTP role. Safe from any thread. */
    void setOutputRules(const QByteArray &bits);

    /** OnAtOpen channels floor at full only while armed (OutputRuleKeeper
     *  decides when: on Operate, at open, or never). */
    void setOnAtOpenArmed(bool armed);
    bool onAtOpenArmed() const { return m_onAtOpenArmed.load(std::memory_order_relaxed); }

    /** While Blind is on, still send the Blackout-exempt channels' live
     *  values (with the rest as Blackout sends them). Off: Blind sends
     *  nothing at all, as it always did. */
    void setBlindHoldsExempt(bool hold);
    bool blindHoldsExempt() const { return m_blindHoldsExempt.load(std::memory_order_relaxed); }

    /** What Blackout does to a channel whose fixture is not a light */
    enum BlackoutRule
    {
        BlackoutAsLight = 0,    //!< as every channel: a dimmer to 0, the rest live
        BlackoutToSafe,         //!< a laser, a hazard: off, on any kind of channel
        BlackoutLeaves          //!< a curtain, a drop, a relay: it stays put
    };
    /** Every channel's BlackoutRule and, for BlackoutToSafe, the value it
     *  goes to (UNIVERSE_SIZE bytes each; past the end: BlackoutAsLight).
     *  @p units names the fixture each belongs to: one is cut, and comes
     *  back, whole. Set by OutputRuleKeeper. Safe from any thread. */
    void setBlackoutRules(const QByteArray &rules, const QByteArray &safe, const QVector<quint32> &units);

    /** Blackout is about to be let go: every laser and hazard something
     *  still asks for stays at its safe value, in every frame, so letting
     *  Blackout go never fires one. Each comes back with the next GO
     *  (noteGoAfterBlackout()) or once nothing asks for it any more, ready
     *  for a fresh start. */
    void cutAfterBlackout();
    /** A GO: what is still cut comes back as soon as its new cue brings it
     *  up, or has held it steady for kCutSteadyFrames. One the cue is
     *  fading out never shows again. */
    void noteGoAfterBlackout();
    /** Whether channel @p address is held off by cutAfterBlackout() */
    bool cutByBlackout(int address);
    /** What Blackout does to channel @p address */
    BlackoutRule blackoutRule(int address);
    static constexpr int kCutSteadyFrames = 25;

    /** Show only (Fixture::ShowOnly): @p safe holds each ShowOnlyOutput
     *  channel's safe value (UNIVERSE_SIZE bytes; off, closed -- what
     *  OutputRuleKeeper::safeValue() says). Set with the rule bits. */
    void setShowOnlySafeValues(const QByteArray &safe);
    /** A show being loaded (InputOutputMap::setLoadHold()): nothing of
     *  this universe reaches any plugin -- frames, sendCurrent(),
     *  sendHeld() -- until its patches have been checked against the
     *  Show-only rules (review 13: before the first frame after a load).
     *  A closing frame still goes out. Safe from any thread. */
    void setLoadHold(bool hold) { m_loadHold.store(hold, std::memory_order_relaxed); }

    /** Whether Blackout is on, for the output patches made from here on: an
     *  output added, or a show opened, under Blackout starts dark. The
     *  patches there already are told by InputOutputMap, whose
     *  m_universeMutex the caller holds. */
    void setNewPatchBlackout(bool on) { m_newPatchBlackout = on; }
    bool loadHold() const { return m_loadHold.load(std::memory_order_relaxed); }

    /** Whether a real run of the show may drive the Show-only channels:
     *  true in Operate. False (Design, the default): every frame sent has
     *  them at their safe value, whatever wrote them -- universeWritten()
     *  still carries what they would be, for the rig views. True (S0):
     *  every frame each of them starts at its safe value and only the
     *  faders that count now (GenericFader::showStamp(): of this session,
     *  later than the channel's own stamp) are applied on it; the rest add
     *  nothing. Back to true, the stored values start from safe, so nothing
     *  a Design preview left on an LTP channel comes out. Safe from any
     *  thread. */
    void setShowOnlyLive(bool live);
    bool showOnlyLive() const { return m_showOnlyLive.load(std::memory_order_relaxed); }
    /** The emergency stop (E1): every Show-only channel's stored values
     *  back to safe at once, under the frame lock */
    void cutShowOnly();
    /** @p off (channel 0-511, and the value that turns it off) in the frame
     *  Blind keeps on the rig, sent at once: a hazard never stays on through
     *  Blind. Nothing when not in it */
    void cutChannels(const QMap<int, uchar> &off);
    /** Q326: which Show-only channels are a head's pan or tilt (coarse or
     *  fine: FixtureRest::holdsPosition()), one byte per channel, non-zero
     *  where it is -- set by OutputRuleKeeper with the safe values */
    void setShowOnlyPositions(const QByteArray &mask);
    /** The channels of the stage machinery patched here (curtains, drops,
     *  relays: FixtureRest::freezesOnStop()), in order. A fader that is not
     *  a deliberate command (GenericFader::notACommand(): a preview, an
     *  editor) writes nothing there, so each keeps what it had. Set by
     *  OutputRuleKeeper. */
    void setMachineChannels(const QVector<int> &channels);
    /** Where a preview or an editor playing now would have machine channel
     *  @a address, had it been a command (writeFader() drops it there): what
     *  the plot draws while the machine keeps its place. False: none does. */
    bool previewedValue(int address, uchar *value) const;
    /** setShowOnlyPositions() for one channel (a fixture marked mid-show) */
    void setShowOnlyHoldsPosition(int channel, bool holds);
    /** Q326, the emergency stop: each Show-only pan and tilt channel rests
     *  from now on at what went out there last, not at its safe value, so
     *  no head moves; the next write that counts there (a GO, a hand on a
     *  fader) drives it again and lets the hold go. Called before the
     *  stop's new session starts, under the frame lock. */
    void holdShowOnlyPositions();
    /** Whether @p channel is held where the emergency stop left it */
    bool showOnlyHoldingPosition(int channel);
    /** One channel made Show only (@p on, at @p safe) or not, at once --
     *  a Show-only fixture moved or patched mid-show, before the full
     *  rebuild (OutputRuleKeeper) catches up. @p remark: a fresh mark even
     *  if it was Show only already (the fixture moved or re-moded: R8-3) */
    void markShowOnly(int channel, bool on, uchar safe, bool remark = false);
    /** S0, every send: a send between two frames (Blackout, leaving Blind,
     *  a maintenance send) -- under the frame lock, the Show-only channels
     *  from the S0 builder */
    void sendCurrent();
    /** The emergency stop's send, entering Blind, Blackout in Blind --
     *  always sent, Blind or not: the Show-only channels at safe, the
     *  others as they are (in Blind: frozen at the frame from before) */
    void sendHeld();
    /** R9-1: the last frame for an output line that stops receiving this
     *  universe (re-patched, held, unpatched, the universe removed, the
     *  patch destroyed): built as sendHeld() builds it, under the frame
     *  lock -- the Show-only channels at safe, the others as they are (in
     *  Blind: frozen), as Blackout makes it when @p blackout. False (and
     *  nothing sent): there are no Show-only channels, or none of ours go
     *  out here at all. OutputPatch::setClosingFrame(). */
    bool closingFrame(QByteArray &frame, bool blackout);
    /** What a held send starts from (frame lock held): the live values,
     *  or in Blind the frame from before it with anything past its end at
     *  0 -- never the preview */
    QByteArray heldBaseFrame() const;
    /** Blackout on @p frame for a held send: in Blind, intensity (HTP) at
     *  0 on the frozen values, never m_blackoutValues (the preview) */
    QByteArray heldBlackoutFrame(const QByteArray &frame);
    /** Where a fade starting on @p address starts from: for a Show-only
     *  channel, what the last S0 frame built there (never a value stored
     *  mid-frame) */
    uchar fadeStartValue(int address);
    /** How many channels are Show only */
    int showOnlyChannelCount() const { return m_showOnlyCount.load(std::memory_order_relaxed); }
    /** True when the frames sent now hold the Show-only channels at their
     *  safe value: not live, or Blind (inhibitOutput()) */
    bool showOnlyHeld() const;

private:
    /** Each fader is written by processFaders(); one that holds the
     *  Show-only channels (live) has them put back as they were after it */
    void writeFader(GenericFader *fader, bool keepShowOnly);
    /** dumpOutput() with whether the show is live for this frame, read
     *  once (processFaders() reads it once for the whole frame). Takes
     *  care of Show only on every path a frame is sent by. */
    void dumpOutputFrame(const QByteArray &data, bool dataChanged, bool live);
    /** S0, the one builder of every send: the Show-only channels of
     *  @p frame at their safe value (through the modifier, never GM-scaled)
     *  when @p held or under @p blackout, else at what the last frame built
     *  (m_showOnlyOut) -- never what @p frame carried */
    void buildShowOnly(QByteArray &frame, bool held, bool blackout);
    uchar showOnlySafeOut(int c);
    /** What a Show-only channel rests at with nothing that counts on it
     *  (rules lock held): its safe value, or where the emergency stop held
     *  a pan or tilt (holdShowOnlyPositions()) */
    uchar showOnlyRestLocked(int c) const;
    /** Q326: @p c held where the stop left it or not (rules lock held),
     *  keeping m_showOnlyHeldCount */
    void setHoldingLocked(int c, bool on);
    /** m_showOnlyOut/m_showOnlyPre of @p c back to safe (rules lock held) */
    void setShowOnlyOutSafeLocked(int c);
    /** The live frame's end: a Show-only channel at its safe value goes out
     *  at it unscaled; what each was built at is kept (m_showOnlyPre) */
    void finishShowOnlyFrame();
    /** What the frame sends on the Show-only channels, kept for every send
     *  until the next frame (m_showOnlyOut) */
    void recordShowOnlyOut(const QByteArray &postGM);
    /** S0: a write on @p address dropped -- its writer does not count there
     *  (set by writeFader() for the fader writing) */
    bool writeBlocked(int address) const;
    /** True when the Show-only channels of @p frame differ from the last
     *  frame sent, or the rules changed since: a changed frame, so a
     *  plugin that sends only changes sends it. Keeps @p frame's. */
    bool showOnlySentChanged(const QByteArray &frame);
    /** m_showOnlyMaxMark worked out again (m_outputRulesMutex held) */
    void updateMaxMarkLocked();
    /** The Show-only channels from @p address on, @p range of them, back
     *  to their safe value (a reset: E6) */
    void restoreShowOnlySafe(int address, int range);
    /** The "not ours" ranges of @p frame at zero (m_notOursMutex held) */
    void zeroNotOurs(QByteArray &frame) const;

private:
    /** True when any channel up to @p count is Blackout-exempt */
    bool hasBlackoutExempt(int count) const;
    /** What Blackout sends: m_blackoutValues (intensity zero, the rest
     *  kept) with the Blackout-exempt channels' live values from @p live */
    QByteArray blackoutFrame(const QByteArray &live);
    /** After the faders: the OnAtOpen channels nothing sets go to full;
     *  the ones that no longer should, back to what is stored. */
    void applyOnAtOpen();
    /** What an OnAtOpen channel nothing sets sends: full, through the Grand
     *  Master (unless exempt or a relay) and the modifiers, a relay snapped */
    uchar onAtOpenValue(int channel);

    QMutex m_outputRulesMutex;
    QVector<int> m_onAtOpenChannels;
    QVector<int> m_onAtOpenRestore;
    std::atomic<bool> m_onAtOpenArmed { false };
    std::atomic<bool> m_blindHoldsExempt { true };
    /** Show only: the channels (under m_outputRulesMutex), their safe
     *  values, and room to keep what a frame had there -- sized when the
     *  rules change, never per frame */
    QVector<int> m_showOnlyChannels;
    QByteArray m_showOnlySafe;
    /** setBlackoutRules(), under m_outputRulesMutex: the channels with a
     *  rule, in order, so a rig with none pays nothing a frame */
    struct BlackoutChannel
    {
        int channel;
        BlackoutRule rule;
        uchar safe;
        quint32 unit;
        uchar last = 0;         //!< what was asked for in the frame before
    };
    /** cutAfterBlackout(): the fixtures still cut -> frames held steady
     *  since a GO, or -1 before one. Under m_outputRulesMutex; the flag is
     *  read first, so nothing cut costs one load a frame. */
    QHash<quint32, int> m_blackoutCut;
    std::atomic<bool> m_anyBlackoutCut { false };
    /** The frame's end: let go of what may come back, hold the rest */
    void holdBlackoutCut();
    /** What is cut at its safe value again (under m_outputRulesMutex) */
    void coverBlackoutCut();
    QVector<BlackoutChannel> m_blackoutChannels;
    /** Put them on @p out, a Blackout frame. A machine keeps what @p live
     *  sends; in Blind that is the preview, so it keeps the frozen frame's. */
    void applyBlackoutRules(QByteArray &out, const QByteArray &live);
    /** What the last frame sent had on them (under m_outputRulesMutex) */
    QVector<uchar> m_showOnlyLastSent;
    bool m_showOnlySentDirty = true;
    /** The frame sent while they are held: a copy kept, not made per frame
     *  (under m_frameMutex, as every dumpOutput() is) */
    QByteArray m_showOnlyFrame;
    std::atomic<int> m_showOnlyCount { 0 };
    std::atomic<bool> m_showOnlyLive { false };
    std::atomic<bool> m_loadHold { false };
    /** Channels made Show only while live: the next frame starts them
     *  from safe (m_showOnlyResetChannels, under m_outputRulesMutex) */
    std::atomic<bool> m_showOnlyReset { false };
    QVector<int> m_showOnlyResetChannels;

    /*********************************************************************
     * Auto-open shutters
     *********************************************************************/
public:
    /** One head's level: lit when every gate is above zero and, if there
     *  are any, at least one of anyOf too -- and something gave it that
     *  level lately (a resting default is not a level). */
    struct AutoOpenHead
    {
        QVector<int> gates;
        QVector<int> anyOf;
    };

    /** A shutter channel opened while any of its heads has a level and
     *  nothing sets the shutter itself (ShutterAutoOpen). */
    struct AutoOpenRule
    {
        int shutter;
        uchar open;
        QVector<AutoOpenHead> heads;
    };

    /** The shutters to auto-open in this universe; empty turns it off. Safe
     *  from any thread: applied on the universe's own, on the next frame. */
    void setAutoOpenRules(const QVector<AutoOpenRule> &rules);

    /** A one-shot writer (a slider, a programmer edit) left @p count
     *  channels from @p address where it put them: they count as set until
     *  something else writes them (GenericFader, on auto-removing them). */
    void holdChannels(int address, int count);

    /** True when @p address was written in this frame or the one before,
     *  or is held (holdChannels()). */
    bool isChannelSet(int address) const;

    /** One channel as the last frame left it, for "Why is this on?"
     *  (WhyOn): read on demand from the UI under the frame lock, so a whole
     *  frame's values -- never one half-built. Nothing is recorded for it. */
    struct ChannelSnapshot
    {
        uchar preGM = 0;        //!< after the faders, before the masters
        uchar postGM = 0;       //!< what goes out (before Blind / Blackout)
        uchar mask = 0;         //!< ChannelType bits (HTP, Intensity, rules)
        bool pastGM = false;    //!< written past the Grand Master (Park)
        bool set = false;       //!< written lately (isChannelSet())
        quint32 framesSinceWrite = 0;
        QString modifier;       //!< the channel modifier's name; empty: none
        uchar passthrough = 0;  //!< the input passthrough's level (0: off)
        uchar groupMaster = 255;    //!< the group masters' scale (255: none)
    };
    ChannelSnapshot channelSnapshot(int address) const;

    /** "Why is this on?" v2: a fader that stopped writing @p count channels
     *  from @p address (an auto-removed channel at its target, a fader
     *  dismissed or deleted with channels left). Only when that happens --
     *  never per frame -- and no allocation: two relaxed stores a channel.
     *  An LTP channel keeps the value its last writer left: letGo() names
     *  that writer later. */
    void noteLetGo(int address, int count, quint32 token)
    {
        const quint32 frame = m_frame.load(std::memory_order_relaxed);
        for (int i = 0; i < count; ++i)
        {
            const int a = address + i;
            // R9-3: a held writer (S0) never wrote it: it lets go of nothing
            if (a < 0 || a >= UNIVERSE_SIZE || writeBlocked(a))
                continue;
            m_letGoBy[a].store(token, std::memory_order_relaxed);
            m_letGoFrame[a].store(frame, std::memory_order_relaxed);
        }
    }

    /** Who left channel @p address where it is: the last fader that let
     *  go of it, if nothing has written it since. Asked for on demand (the
     *  UI), under the frame lock then the faders' lock. */
    struct LetGo
    {
        quint32 token = 0;          //!< 0: nobody known
        quint32 framesAgo = 0;      //!< since it let go
        bool alive = false;         //!< the fader still runs (other channels)
        QString name;               //!< the fader's name
        quint32 functionId = UINT_MAX;
        int priority = 0;
        bool isValid() const { return token != 0; }
    };
    LetGo letGo(int address);

private:
    /** A fader leaving the list (dismissed or deleted): its channels let
     *  go, and who it was is kept a while for letGo(). Under m_fadersMutex. */
    void noteDeparted(const QSharedPointer<GenericFader> &fader);

    /** Fade and stop: the channels effects write and override hits cover
     *  go, at the level on the wire, onto one fader that setFaderFadeOut()
     *  fades. Under m_frameMutex and m_fadersMutex. */
    void freezeForFadeOut();

    /** Per channel: the token (GenericFader::token()) of the fader that let
     *  go of it last, and the frame it did */
    std::unique_ptr<std::atomic<quint32>[]> m_letGoBy;
    std::unique_ptr<std::atomic<quint32>[]> m_letGoFrame;
    /** Where a fader of @p priority goes in m_faders: after the last one at
     *  or below it, but under any kept on top of its priority by a higher
     *  rank than its own (GenericFader::topRank()). Under m_fadersMutex. */
    int faderInsertPosition(int priority, int topRank) const;
    /** The next fader's token (requestFader()); under m_fadersMutex */
    quint32 m_nextFaderToken = 0;
    /** The last faders that left, who they were: a fixed ring, so a fader
     *  leaving copies a name (shared, never allocated) and nothing more */
    struct Departed
    {
        quint32 token = 0;
        QString name;
        quint32 functionId = UINT_MAX;
        int priority = 0;
    };
    std::array<Departed, 32> m_departed;
    int m_departedNext = 0;

    void markWritten(int address)
    {
        m_writtenFrame[address].store(m_frame.load(std::memory_order_relaxed),
                                      std::memory_order_relaxed);
        m_held[address].store(0, std::memory_order_relaxed);
    }
    bool writtenRecently(int address) const
    {
        return quint32(m_frame.load(std::memory_order_relaxed)
                       - m_writtenFrame[address].load(std::memory_order_relaxed)) <= 1;
    }
    /** The tape, read by the frame being built; under m_frameMutex */
    QSharedPointer<UniverseTape> m_tape;
    /** A fader that plays the tape is about to write, and has: what the show
     *  has by then, without it (m_tapeShow). */
    void beforeTape(bool first);
    void afterTape();
    /** Put on m_tapeShow what was written since afterTape(). */
    void foldTape();
    /** The shutters that nothing sets, open on m_tapeShow. */
    void openOnTape();
    /** The frame's end of the show, before what is over it: kept. */
    void recordTape(bool played);
    QByteArray m_tapeShow;          ///< the show without the tape's faders
    QByteArray m_tapeOut;           ///< the frame as the last of those left it
    bool m_tapePlayed = false;      ///< one of them wrote in the last frame

    /** After the faders, before the output: open the shutters whose heads
     *  have a level and that nothing sets; put back the ones that no
     *  longer should be. Works on the post-GM values, never the stored
     *  pre-GM ones, so turning it off leaves the show exactly as it was. */
    void applyAutoOpen();

    QMutex m_autoOpenMutex;
    QVector<AutoOpenRule> m_autoOpenRules;
    /** Shutters a previous rule set may have opened: put back next frame */
    QVector<int> m_autoOpenRestore;
    /** The frame each channel was last written in (m_frame) */
    std::unique_ptr<std::atomic<quint32>[]> m_writtenFrame;
    /** Channels a one-shot writer left set (holdChannels()) */
    std::unique_ptr<std::atomic<quint8>[]> m_held;
    /** Counts processFaders() frames; starts past 1 so nothing is "recent" */
    std::atomic<quint32> m_frame { 16 };
    /** The frame each channel was last written past the Grand Master in
     *  (writePastGM()). Only the frame being built counts: a park let go
     *  of is under the Grand Master again on the very next frame. */
    std::unique_ptr<std::atomic<quint32>[]> m_pastGMFrame;
    /** Each channel's group master scale (setGroupMasters()), 255 = none:
     *  read once per written channel, so a byte and no lock */
    std::unique_ptr<std::atomic<quint8>[]> m_groupMaster;
    /** The channel's part in a 16-bit pair (setChannelPair()): one of
     *  PairRole. The fine byte is always the address after its coarse one. */
    enum PairRole : quint8 { NotPaired = 0, PairCoarse = 1, PairFine = 2 };
    std::unique_ptr<std::atomic<quint8>[]> m_pairRole;
    bool pastGM(int address) const
    {
        return m_pastGMFrame[address].load(std::memory_order_relaxed)
               == m_frame.load(std::memory_order_relaxed);
    }

signals:
    void universeWritten(quint32 universeID, const QByteArray& universeData);

protected:
    QSemaphore m_semaphore;
    std::atomic<qint64> m_tickedNs { 0 };
    std::unique_ptr<std::atomic<quint32>[]> m_sendLatency;
    /** The thread's own: the setThreadPriority() generation it applied */
    int m_priorityApplied = -1;
    int m_priorityAsked = PriorityStandard;   ///< ...and what it asked for

    /** Indicated if the DMX writer worker thread is running. Atomic: set
     *  by the thread, cleared by the destructor on another one. */
    std::atomic<bool> m_running;

    /** IMPORTANT: this is the list of faders that will compose
     *  the Universe values. The order is very important ! */
    QList<QSharedPointer<GenericFader>> m_faders;

    /** Mutex used to protect the access to the m_faders array */
    QRecursiveMutex m_fadersMutex;
    /** setFunctionsHeld(); under m_fadersMutex */
    QSet<quint32> m_heldFunctions;

    /** Held for a whole frame (processFaders()) and by everything that
     *  reallocates what a frame reads: the channel roles and the intensity
     *  lists, the value arrays (reset(), a copy of preGMValues()). The
     *  universe thread computes the frames; a test may compute one by hand,
     *  and the patch and its roles change from the UI while the timer runs.
     *  Two of those at once corrupted the heap (a QList or QByteArray
     *  reallocated under the other thread). Recursive: a fader's write
     *  reads preGMValues() inside the frame. Taken before m_fadersMutex. */
    mutable QRecursiveMutex m_frameMutex;

    /************************************************************************
     * Values
     ************************************************************************/
public:
    /**
     * Reset all values to 0.
     */
    void reset();

    /**
     * Unapplies Grand Master to the given address range and resets values to 0.
     *
     * @param address Starting address
     * @param range Number of channels, starting from address, to reset
     */
    void reset(int address, int range);

    /**
     * Get the current post-Grand-Master value (used by functions and everyone
     * else INSIDE QLC+) at specified address.
     *
     * @return The current value at address
     */
    uchar postGMValue(int address) const;

    /**
     * Get the current post-Grand-Master values (to be written to output HW)
     * Don't write to the returned array to prevent copying. Not that it would
     * do anything to UniverseArray's internal values, but it would be just
     * pointless waste of CPU time.
     *
     * @return The current values
     */
    const QByteArray *postGMValues() const;

    /**
     * Get the current pre-Grand-Master values (used by functions and everyone
     * else INSIDE QLC). Don't write to the returned array to prevent copying.
     * Not that it would do anything to UniverseArray's internal values, but it
     * would be just pointless waste of CPU time.
     *
     * @return The current values
     */
    const QByteArray preGMValues() const;

    /** preGMValues() into @p out, unless a frame is being built this
     *  moment: then false, @p out as it was, and nothing waited for. For a
     *  reader that would rather keep the last frame it has than hold up
     *  its own thread (a board's level meters, BoardTransport, ten times a
     *  second on the main thread, where a key's press waits behind it). */
    bool tryPreGMValues(QByteArray *out) const;

    /** One finished frame, both ways: before the Grand Master and Blackout
     *  into @p before, as sent into @p sent. As tryPreGMValues(): false, and
     *  both as they were, while a frame is being built (what an effect that
     *  reacts to the stage reads, StageBeams, on the main thread). */
    bool tryFrames(QByteArray *before, QByteArray *sent) const;

    /**
     * Get the current pre-Grand-Master value (used by functions and everyone
     * else INSIDE QLC+) at specified address.
     *
     * @return The current value at address
     */
    uchar preGMValue(int address) const;

    /** preGMValue() and postGMValue() as the last finished frame left them.
     *  A frame starts with every intensity channel at 0 and builds it up
     *  again (processFaders()): read from another thread meanwhile, a lit
     *  dimmer reads 0. For whatever decides on a level (lit or dark), not
     *  for a frame's own writers. Waits for the frame being built; never
     *  call it holding m_fadersMutex. */
    uchar settledPreGMValue(int address) const;
    uchar settledPostGMValue(int address) const;

    /** Set all intensity channel values to zero */
    void zeroIntensityChannels();

    /** Return a list with intensity channels and their values */
    QHash <int, uchar> intensityChannels();

protected:
    void applyPassthroughValues(int address, int range);

protected:
    /**
     * Number of channels used in this universe to optimize the dump to plugins.
     * This is a dynamic counter that can only increase depending on the
     * channels used in this universe starting from when a workspace
     * is loaded
     */
    ushort m_usedChannels;
    /**
     * Total number of channels used in this Universe.
     * This is set only when a Universe is instructed about Fixture
     * channel capabilities. Basically just set once if loading an
     * existing workspace, or several times when adding/removing
     * Fixtures
     */
    ushort m_totalChannels;
    /**
     *  Flag that holds if the total number of channels have changed.
     *  This is used to inform the output patch (if present) how many
     *  channels to expect
     */
    bool m_totalChannelsChanged;
    /** A list of intensity channels to optimize operations on HTP/LTP channels */
    QVector<int> m_intensityChannels;
    /** A flag set to know when m_intensityChannelsRanges must be updated */
    bool m_intensityChannelsChanged;
    /**
     * Intensity channels sorted as ranges, to further optimize ranged operations
     * (ie set all to zero)
     */
    QVector<int> m_intensityChannelsRanges;
    /** A list of non-intensity channels to optimize operations on HTP/LTP channels */
    QVector<int> m_nonIntensityChannels;
    /** Array of values BEFORE the Grand Master changes */
    QScopedPointer<QByteArray> m_preGMValues;
    /** Channels an Override fader wrote this frame (writeOverride) */
    QByteArray m_overrideWritten;
    /** Array of values AFTER the Grand Master changes (applyGM) */
    QScopedPointer<QByteArray> m_postGMValues;
    /** Array of the last preGM values written before the zeroIntensityChannels call  */
    QScopedPointer<QByteArray> m_lastPostGMValues;
    /** Array of non-intensity only values */
    QScopedPointer<QByteArray> m_blackoutValues;

    /** Array of values from input line, when passtrhough is enabled */
    QScopedPointer<QByteArray> m_passthroughValues;

    /* impl speedup */
    void updateIntensityChannelsRanges();

    /************************************************************************
     * Blend mode
     ************************************************************************/
public:
    enum BlendMode {
        NormalBlend = 0,
        MaskBlend,
        AdditiveBlend,
        SubtractiveBlend
    };

    /** Return a blend mode from a string */
    static BlendMode stringToBlendMode(QString mode);

    /** Return a string from a blend mode, to be saved into a XML */
    static QString blendModeToString(BlendMode mode);

    /************************************************************************
     * Writing
     ************************************************************************/
public:
    /**
     * Write a value to a DMX channel, taking Grand Master and HTP into
     * account, if applicable.
     *
     * @param address The DMX start address to write to
     * @param value The value to write
     * @param forceLTP Force to skip the HTP check
     *
     * @return true if successful, otherwise false
     */
    bool write(int address, uchar value, bool forceLTP = false);

    /**
     * Write a channel from an Override fader (an edit preview over whatever
     * runs): it replaces what lower-priority faders wrote, LTP -- but on an
     * HTP channel two Override faders in the same frame take the higher, as
     * the same functions would played at Auto (the Show Tree's Design
     * preview of a cue that mixes plays what GO plays).
     */
    bool writeOverride(int address, uchar value);

    /**
     * Write a channel from an override hit's fader: @a value over what the
     * faders below wrote this frame, by @a mix (1: @a value; 0: what is
     * under it; between, the line from one to the other), on any channel,
     * LTP. So an override pulls an HTP intensity down, and fades back to
     * what the show plays now rather than to a snapshot.
     */
    bool writeMix(int address, uchar value, qreal mix);

    /** writeMix() of a value of @a channelCount bytes as one number, so a
     *  16-bit channel moves evenly instead of saw-toothing in its fine byte */
    bool writeMix(int address, quint32 value, int channelCount, qreal mix);

    /**
     * Write a channel from a Park fader: replaces what every fader below
     * wrote (as forceLTP) and is sent past the Grand Master this frame, as
     * a channel set to Ignore the Grand Master is. Call from a fader only,
     * on the universe thread (processFaders()).
     */
    bool writePastGM(int address, uchar value);

    /**
     * Write a channel from the Simple Desk's fader (Universe::Desk):
     * replaces what every fader below wrote, a Park's included -- and with
     * it the Park's going past the Grand Master, which a Park alone has.
     * Call from a fader only, on the universe thread (processFaders()).
     */
    bool writeDesk(int address, uchar value);

    /**
     * Write a value representing one or multiple channels
     *
     * @param address The DMX start address to write to
     * @param value the DMX value(s) to set
     * @param channelCount number of channels that value represents
     *
     * @return always true
     */
    bool writeMultiple(int address, quint32 value, int channelCount);

    /**
     * Write a relative value to a DMX channel, taking Grand Master and HTP into
     * account, if applicable.
     *
     * @param address The DMX start address to write to
     * @param value The value to write
     * @param channelCount number of channels that value represents
     *
     * @return true if successful, otherwise false
     */
    bool writeRelative(int address, quint32 value, int channelCount);

    /**
     * Write DMX values with the given blend mode.
     * If blend == NormalBlend the generic write method is called
     * and all the HTP/LTP checks are performed
     *
     * @param address The DMX start address to write to
     * @param value The value to write
     * @param channelCount The number of channels that value represents
     * @param blend The blend mode to be used on $value
     *
     * @return true if successful, otherwise false
     */
    bool writeBlended(int address, quint32 value, int channelCount, BlendMode blend);

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:

    enum PatchTagType { InputPatchTag, OutputPatchTag, FeedbackPatchTag };

    /**
     * Load a universe contents from the given XML node.
     *
     * @param root An XML subtree containing the universe contents
     * @param index The QLC+ Universe index
     * @param ioMap Reference to the QLC+ Input/Output map class
     * @return true if the Universe was loaded successfully, otherwise false
     */
    bool loadXML(QXmlStreamReader &root, int index, InputOutputMap *ioMap);

    /**
     * One patch exactly as a workspace described it: plugin, line UID and
     * index, the network it was built on, profile names and every plugin
     * parameter. Used to hand a just-parsed patch to InputOutputMap, and to
     * KEEP one that cannot be opened on this machine -- an input or
     * feedback patch whose interface/device is not present, or any patch
     * whose plugin is not installed here. Kept patches are written back by
     * saveXML() unchanged and retried by InputOutputMap until they resolve.
     * (Output patches whose plugin IS present use OutputPatch::isPending()
     * instead, which the Connections view already shows.)
     */
    struct OfflinePatch
    {
        PatchTagType tag = OutputPatchTag;
        QString plugin;
        QString uid;
        quint32 line = UINT_MAX;
        QString profile;
        QString hidProfile;
        QString network;
        /** An input's device's USB vendor:product ID ("09e8:0028"; empty:
         *  not known). Saved; how another computer knows the board whatever
         *  its port is called there (retryOfflinePatches()). */
        QString usbId;
        QMap<QString, QVariant> params;
        /** An input that went with its device (InputOutputMap::
         *  followInputDevices()): the devices still here then
         *  (QLCIOPlugin::inputDeviceId()) -- not the one to reopen it on.
         *  Not saved. */
        QSet<quint64> notTheDevice;
        /** The universes where a board of its name stayed live as it went
         *  (two of one model with no device id: MIDI): those are not it.
         *  Not saved. */
        QSet<quint32> twinsLiveOn;
    };

    QList<OfflinePatch> offlinePatches() const;
    void addOfflinePatch(const OfflinePatch &patch);

    /*********************************************************************
     * Controller slot: one input, any of several devices
     *********************************************************************/
    /**
     * One device a universe's input may come from (a controller slot): the
     * show travels, and the pad at one place is an Xbox, at the next a
     * DualShock 4. Each keeps its own input profile, controller profile and
     * parameters. With @c anyGamepad the entry is "Any game controller": the
     * first game controller that no other universe has.
     */
    struct InputSlotDevice
    {
        QString plugin;
        QString uid;            //!< the device's line name; empty for anyGamepad
        bool anyGamepad = false;
        quint32 line = 0;       //!< the line it was last seen on (for older builds)
        QString profile;        //!< input profile (.qxi) name, empty for none
        QString hidProfile;     //!< controller profile name
        QMap<QString, QVariant> params;
    };

    /** The devices in order: the first connected one drives the input.
     *  Empty: an ordinary single-device input patch. */
    QList<InputSlotDevice> inputSlot() const { return m_inputSlot; }
    void setInputSlot(const QList<InputSlotDevice> &devices) { m_inputSlot = devices; }
    bool hasInputSlot() const { return m_inputSlot.isEmpty() == false; }
    /** Which entry is live (-1: none is connected). */
    int inputSlotLive() const { return m_inputSlotLive; }
    void setInputSlotLive(int index) { m_inputSlotLive = index; }
    /** The show's channel layout for the slot: the gamepad role of each
     *  channel ("lx", "a"...) as the device the slot was made from has
     *  them. Another device's controls are put onto these channels by
     *  role. Empty: none known, nothing is moved. */
    QStringList inputSlotRoles() const { return m_inputSlotRoles; }
    void setInputSlotRoles(const QStringList &roles) { m_inputSlotRoles = roles; }
    void removeOfflinePatch(int index);
    /** Drop every kept patch of @p tag (the user re-patched/unpatched it). */
    void clearOfflinePatches(PatchTagType tag);

    /*********************************************************************
     * Venues (docs/design/VENUES.md section 5)
     *********************************************************************/
    /** The slot this universe is in the show: Tour (default) or House --
     *  which kind of fixture the show means to put in it. Saved in the show. */
    RigOwner::Owner slotOwner() const { return m_slotOwner; }
    void setSlotOwner(RigOwner::Owner owner);

    /** Every output patch as saveXML() would write it now: the live ones,
     *  the pending ones and the kept (offline) ones. */
    QList<OfflinePatch> outputPatchDescriptions() const;
    /** A venue's patch is on: the show's own, held so saveXML() writes it
     *  and not the venue's. */
    void setShowOutputBase(const QList<OfflinePatch> &patches);
    bool hasShowOutputBase() const { return m_hasShowOutputBase; }
    QList<OfflinePatch> showOutputBase() const { return m_showOutputBase; }
    void clearShowOutputBase();

    /** "Not ours" (the venue's house desk keeps it): @p whole -- nothing at
     *  all is sent to this universe's outputs -- or @p ranges of channels
     *  (zero-based, first..last inclusive), which go out as zero in every
     *  frame whatever asks for them. Not saved: the venue applies it. */
    void setNotOurs(bool whole, const QList<QPair<int, int>> &ranges);
    bool notOursWhole() const { return m_notOursWhole.load(std::memory_order_relaxed); }
    QList<QPair<int, int>> notOursRanges() const;
    /** @p channel (zero-based) is not ours, the whole universe included. */
    bool isNotOurs(int channel) const;

private:
    QList<OfflinePatch> m_offlinePatches;
    QList<InputSlotDevice> m_inputSlot;
    int m_inputSlotLive = -1;
    QStringList m_inputSlotRoles;
    RigOwner::Owner m_slotOwner = RigOwner::Tour;
    bool m_hasShowOutputBase = false;
    QList<OfflinePatch> m_showOutputBase;
    std::atomic<bool> m_notOursWhole { false };
    mutable QMutex m_notOursMutex;
    QList<QPair<int, int>> m_notOursRanges;

public:

    /**
     * Load an optional tag defining the plugin specific parameters
     * @param root An XML subtree containing the plugin parameters contents
     * @param currentTag The type of Patch where the parameters should be set
     * @param patchIndex Index of the patch to configure (ATM used only for output)
     * @return true if the parameters were loaded successfully, otherwise false
     */
    bool loadXMLPluginParameters(QXmlStreamReader &root, PatchTagType currentTag, int patchIndex);

    /**
     * Save the universe instance into an XML document, under the given
     * XML element (tag).
     *
     * @param doc The master XML document to save to.
     * @param wksp_root The workspace root element
     */
    bool saveXML(QXmlStreamWriter *doc) const;

    /**
     * Save one patch (input/output/feedback)
     *
     * @param doc
     * @param tag
     * @param pluginName
     * @param line
     * @param profileName
     * @param parameters
     */
    void savePatchXML(QXmlStreamWriter *doc,
        QString const & tag,
        QString const & pluginName, const QString &lineName,
        quint32 line,
        QString profileName,
        QMap<QString, QVariant>parameters,
        const QString &hidProfileName = QString(),
        const QString &network = QString(),
        const QString &usbId = QString()) const;

    /**
     * Save a plugin custom parameters (if available) into a tag nested
     * to the related Input/Output patch
     *
     * @param doc The master XML document to save to.
     * @param wksp_root The workspace root element
     * @param parameters The map of custom parameters to save
     */
    bool savePluginParametersXML(QXmlStreamWriter *doc,
                                 QMap<QString, QVariant>parameters) const;

private:
    /** S0: the stamp each channel was made Show only at
     *  (GenericFader::newStamp()); a writer counts there only if stamped
     *  later. Under m_outputRulesMutex; the highest of them, read lock-free
     *  per fader (writeFader()'s fast path). Last in the class: nothing on
     *  the per-channel write path moves for it. */
    QVector<quint32> m_showOnlyMark = QVector<quint32>(UNIVERSE_SIZE, 0);
    std::atomic<quint32> m_showOnlyMaxMark { 0 };
    /** S0, every send: each Show-only channel's value as the last live
     *  frame sent it (post-GM) and as it stood before the Grand Master
     *  (fade starts); safe until a frame builds them */
    QByteArray m_showOnlyOut = QByteArray(UNIVERSE_SIZE, char(0));
    QByteArray m_showOnlyPre = QByteArray(UNIVERSE_SIZE, char(0));
    /** Q326 (under m_outputRulesMutex): the Show-only channels that are a
     *  head's pan or tilt, those the emergency stop holds now, and where */
    QByteArray m_showOnlyHoldsPos = QByteArray(UNIVERSE_SIZE, char(0));
    QByteArray m_showOnlyHolding = QByteArray(UNIVERSE_SIZE, char(0));
    QByteArray m_showOnlyHoldValue = QByteArray(UNIVERSE_SIZE, char(0));
    /** How many are held now: 0 (every frame until a stop) skips the hold
     *  entirely, so a frame costs what it did before Q326 */
    int m_showOnlyHeldCount = 0;
    /** writeFader(): the channels the fader writing now does not count on,
     *  and whether any (the universe thread, in the frame) */
    QByteArray m_showOnlyBlocked = QByteArray(UNIVERSE_SIZE, char(0));
    bool m_writeGuard = false;
    /** setMachineChannels(), under m_outputRulesMutex; the count is read
     *  first, so a rig with none pays one load a fader */
    QVector<int> m_machineChannels;
    std::atomic<int> m_machineCount { 0 };
    /** previewedValue(): the value, and one past the frame it was dropped in */
    void notePreviewed(int address, uchar value);
    std::array<std::atomic<uchar>, UNIVERSE_SIZE> m_previewed {};
    std::array<std::atomic<quint32>, UNIVERSE_SIZE> m_previewedFrame {};
    /** Blind: the frame from before it, what the rig keeps (Show-only
     *  channels at safe when sent: sendHeld()) */
    QByteArray m_blindFrozen;
    /** m_postGMValues' bytes, written in place: never detached, so an
     *  unlocked reader never sees the array swapped under it */
    char *m_post = nullptr;
};

/** @} */

#endif
