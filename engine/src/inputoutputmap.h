/*
  Q Light Controller Plus
  inputoutputmap.h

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

#ifndef INPUTOUTPUTMAP_H
#define INPUTOUTPUTMAP_H

#include <QSharedPointer>
#include <QHostAddress>
#include "qlcengine_export.h"
#include <QObject>
#include <QSet>
#include <QHash>
#include <QVector>
#include <QMutex>
#include <QDir>
#include <atomic>
#include <functional>

#include "qlcinputprofile.h"
#include "faderpickup.h"
#include "universe.h"
#include "grandmaster.h"
#include "hazardfastpath.h"
#include "../../plugins/interfaces/qlcioplugin.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class QElapsedTimer;
class QTimer;
class QLCInputSource;
class AudioCapture;
class OutputPatch;
class InputPatch;
class Universe;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLIOMap               QStringLiteral("InputOutputMap")
#define KXMLIOBeatGenerator     QStringLiteral("BeatGenerator")
#define KXMLIOBeatType          QStringLiteral("BeatType")
#define KXMLIOBeatsPerMinute    QStringLiteral("BPM")
#define KXMLIORigNetwork        QStringLiteral("RigNetwork")
#define KXMLIONetworkServer     QStringLiteral("NetworkServer")
#define KXMLIONetworkType       QStringLiteral("Type")
#define KXMLIONetworkAutoStart  QStringLiteral("AutoStart")
#define KXMLIONetworkName       QStringLiteral("Name")
#define KXMLIONetworkPassword   QStringLiteral("Password")

/** What a listener hears of the controls while an Assign to Control… window
 *  is open: nothing that moves the show (board review 053-a). A press or a
 *  fader's move is dropped, and so is a 0: on a fader a 0 is a position (a
 *  submaster or the Grand Master at the bottom), not a release, and a fader
 *  can jump straight there (an OSC fader, a slammed MIDI one). The one 0
 *  that passes at once is the release of a control its profile calls a
 *  button, held before the window opened (round 2).
 *
 *  When the window closes (setListening(false)) each control moved while it
 *  was open is put back where it ended up, so no listener keeps a level the
 *  hardware has left: a fader at its last value, a button let go at 0. A
 *  press still held then is not replayed (it would fire on the close); only
 *  a fader -- its profile says so, or it was heard at two different values
 *  above 0 and never the same one twice running -- is replayed above 0.
 *
 *  A control read as steps is never replayed (review 053-a round 3): its
 *  value is a turn, not a place, so sending it again turns the parameter
 *  again on the close. That is a profile's encoder or a channel whose
 *  movement is relative (Kind Relative), and any control a listener reads
 *  as deltas (the @a deltas of setListening(): the encoder bank's encoders,
 *  a Virtual Console input in Relative or Encoder mode). Such a control is
 *  handed back in @a baselines instead: where it is now, for a listener
 *  that reads a change from the last position (the encoder bank's
 *  AbsoluteDelta) to take silently, so the next real turn counts from there.
 *
 *  Each listener keeps its own (the show's dispatch, a game pad's Run map)
 *  and feeds it every value it receives, listening or not, so it knows what
 *  that listener last heard. Header-only: no signals, nothing to export. */
class AssignInputGate
{
public:
    /** What the profile says a control is: Relative is an encoder, or a
     *  channel whose movement is relative (its value is a step). */
    enum Kind { Unknown, Button, Fader, Relative };

    /** A value to send again on the close: where @a key ended up. */
    struct Replay
    {
        quint64 key;
        uchar value;
        QString name;
    };

    bool listening() const { return m_listening; }

    /** True when @a value of the control @a key reaches the listener now.
     *  @a kind and @a name are read only while listening. */
    bool pass(quint64 key, uchar value, Kind kind = Unknown, const QString &name = QString())
    {
        Control &c = m_controls[key];
        if (value > 0)
        {
            if (c.lastAbove > 0 && value != c.lastAbove)
                c.varied = true;
            if (m_listening && c.moved && value == c.last)
                c.repeated = true;      // a step sent again: an encoder's
            c.lastAbove = value;
        }
        c.last = value;
        if (!m_listening)
        {
            c.heard = value;
            return true;
        }
        c.kind = kind;
        c.name = name;
        c.moved = true;
        if (value == 0 && kind == Button && c.heard > 0)
        {
            c.heard = 0;
            return true;
        }
        return false;
    }

    /** The window opened or closed. On the close: what to send again, so
     *  each listener hears where the moved controls ended up. @a deltas are
     *  the controls a listener reads as steps (never sent again); each of
     *  them that moved, and each Relative one, goes to @a baselines. */
    QVector<Replay> setListening(bool on, const QSet<quint64> &deltas = QSet<quint64>(),
                                 QVector<Replay> *baselines = nullptr)
    {
        QVector<Replay> out;
        if (on == m_listening)
            return out;
        m_listening = on;
        for (auto it = m_controls.begin(); it != m_controls.end(); ++it)
        {
            Control &c = it.value();
            if (on)
                c.repeated = false;     // judged on what the window sees
            if (!c.moved)
                continue;
            c.moved = false;
            if (on)
                continue;
            if (c.kind == Relative || deltas.contains(it.key()))
            {
                // A turn, not a place: nothing sent; the listener's last
                // position is moved to where the control is now.
                c.heard = c.last;
                if (baselines != nullptr)
                    baselines->append({ it.key(), c.last, c.name });
                continue;
            }
            if (c.last == c.heard)
                continue;
            const bool fader = c.kind == Fader
                    || (c.kind == Unknown && c.varied && !c.repeated);
            if (c.last > 0 && !fader)
                continue;       // a button still held, or steps: nothing fires
            c.heard = c.last;
            out.append({ it.key(), c.last, c.name });
        }
        return out;
    }

private:
    struct Control
    {
        uchar last = 0;         // the last value the control sent
        uchar heard = 0;        // the last value the listener heard
        uchar lastAbove = 0;    // the last value above 0
        bool varied = false;    // two different values above 0: a fader
        bool repeated = false;  // the same value above 0 twice running in the window: steps
        bool moved = false;     // sent something while the window is open
        Kind kind = Unknown;
        QString name;
    };
    QHash<quint64, Control> m_controls;
    bool m_listening = false;
};

class QLC_ENGINE_EXPORT InputOutputMap final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(InputOutputMap)

    friend class InputPatch;
    friend class BetweenFrames;

    /*********************************************************************
     * Initialization
     *********************************************************************/

public:
    /**
     * Create a new InputOutputMap object
     *
     * @param doc The QLC+ project reference
     * @param universes Number of universes
     */
    InputOutputMap(const Doc* doc, quint32 universesCount);

    /**
     * Destroy a InputOutputMap object
     */
    ~InputOutputMap();

private:
    const Doc *m_doc;

    /*********************************************************************
     * Blackout
     *********************************************************************/
public:
    enum BlackoutRequest
    {
        BlackoutRequestNone,
        BlackoutRequestOn,
        BlackoutRequestOff
    };

    /**
     * Toggle blackout between on and off.
     *
     * @return New blackout state (i.e. after toggling)
     */
    bool toggleBlackout();

    /**
     * Set blackout on or off
     *
     * @param blackout If true, set blackout ON, otherwise OFF
     * @return true if blackout state changed
     */
    bool setBlackout(bool blackout);

    /**
     * Schedule blackout on or off
     *
     * Scripts toggling blackout cannot wait for m_UniverseMutex to unlock
     * since they are within locked mutex. The solution is to toggle the blackout
     * later during dumpUniverses()
     *
     * @param blackout If true, set blackout ON, otherwise OFF
     */
    void requestBlackout(BlackoutRequest blackout);

    /**
     * Get blackout state
     *
     * @return true if blackout is ON, otherwise false
     */
    bool blackout() const;

private:
    /** Apply blackout to every universe and push output. The caller MUST hold
     *  m_universeMutex (or otherwise be serialised against the MasterTimer tick).
     *  Returns true if the state changed. Does not emit. */
    bool applyBlackout(bool blackout);

public:

    /**
     * Fork "Blind" support. Inhibits physical output on every universe (the
     * output plugins receive nothing) while leaving universeWritten() intact,
     * so the 2D monitor / preview still reflects the look. Independent of
     * blackout; used by the Programming tab to build looks without the stage
     * rig responding. Not persisted.
     *
     * @param inhibit If true, mute all physical output, otherwise resume
     * @return true if the state changed
     */
    bool setOutputInhibited(bool inhibit);

    /** Get the current Blind (output-inhibited) state. */
    bool outputInhibited() const;

    /** This show's spotter controls' path from the input threads (board
     *  Q352/Q353, second review N2): one per InputOutputMap, so another
     *  Doc never touches it. */
    HazardFastPath *hazardFastPath() { return &m_hazardFast; }
private:
    HazardFastPath m_hazardFast;
public:

signals:
    /**
     * Signal that is sent when blackout state is changed.
     *
     * @param state true if blackout has been turned on, otherwise false
     */
    void blackoutChanged(bool state);

    /** Blind is about to end (before anything is sent again): Show only
     *  starts a new session (OutputRuleKeeper) */
    void outputResuming();
    /** Blind is about to begin (the frame it keeps not frozen yet): a
     *  hazard worked by hand goes to safe first (OutputRuleKeeper) */
    void outputInhibiting();
    /** Sent when the Blind (output-inhibited) state changes. */
    void outputInhibitedChanged(bool state);

private:
    /** Current blackout state */
    bool m_blackout;
    /** Current Blind (output-inhibited) state */
    bool m_outputInhibited = false;
    bool m_loadHold = false;

    /*********************************************************************
     * Universes
     *********************************************************************/
public:

    /**
     * Invalid universe number (for comparison etc.)
     */
    static quint32 invalidUniverse();

    /**
     * The most universes a show can have. QLC+ itself sets no limit, but a
     * universe is a set of 512-channel buffers, written every frame, so a
     * damaged or hand-edited show naming universe 65536 made the load add
     * 65537 of them, one at a time, and hang. Far above any rig a console
     * like this drives.
     */
    static quint32 maxUniverses();

    /**
     * Add a new universe and append it at the end of the
     * current universes list. Refused (false) at maxUniverses().
     */
    bool addUniverse(quint32 id = InputOutputMap::invalidUniverse());

    /**
     * Remove the last universe in the current universes list
     */
    bool removeUniverse(int index);

    /**
     * Remove all the universes in the current universes list
     */
    bool removeAllUniverses();

    /**
     * Start all the Universe threads
     */
    void startUniverses();

    /**
     * Get the unique ID of the universe at the given index
     * @param index The universe index
     * @return The universe ID or invalidUniverse()
     */
    quint32 getUniverseID(int index);

    /**
     * Retrieve the friendly name of the universe at the given index
     * @param index The universe index
     * @return The universe name or an empty string
     */
    QString getUniverseNameByIndex(int index);

    /**
     * Retrieve the friendly name of the universe with the given ID
     * @param id The universe unique ID
     * @return The universe name or an empty string
     */
    QString getUniverseNameByID(quint32 id);

    /**
     * Set a friendly name of the universe with the given index
     * @param index The universe index
     * @param name The universe new name
     */
    void setUniverseName(int index, QString name);

    /**
     * Set/unset the universe with the given index in passthrough mode
     * @param index The universe index
     * @param enable true = passthrough, false = normal mode
     */
    void setUniversePassthrough(int index, bool enable);

    /** The slot the universe at @p index is in the show: Tour or House
     *  (docs/design/VENUES.md section 5). */
    void setUniverseSlotOwner(int index, RigOwner::Owner owner);
    RigOwner::Owner universeSlotOwner(int index) const;

    /**
     * Retrieve the passthrough mode of the universe at the given index
     * @param index The universe index
     * @return true = passthrough, false = normal mode
     */
    bool getUniversePassthrough(int index);

    /**
     * Enable/disable the monitor mode for the universe with the given index
     * @param index The universe index
     * @param enable true = monitor, false = do not monitor
     */
    void setUniverseMonitor(int index, bool enable);

    /**
     * Retrieve the monitor mode of the universe at the given index
     * @param index The universe index
     * @return true = monitor, false = do not monitor
     */
    bool getUniverseMonitor(int index);

    /**
     * Return if a universe is patched with any input, output or
     * feedback line
     * @param index The universe index
     * @return true = patched, false = not patched
     */
    bool isUniversePatched(int index);

    /**
     * Retrieve the number of universes in the input/output map
     */
    quint32 universesCount() const;

    /**
     * Retrieve the list of references of the Universe in the input/output map
     */
    QList<Universe*> universes() const;

    /** The universes, read under the claim lock from any thread (an
     *  emergency stop from a plugin's thread). On the thread that holds
     *  the claim (the MasterTimer's tick) the list can't change, and it is
     *  read as it is: never a deadlock. */
    QList<Universe*> universesSnapshot();

    /**
     * Get a reference to a Universe from the given Universe ID
     * Return NULL if no Universe is found
     */
    Universe *universe(quint32 id);

    /**
     * Claim access to a universe. This is declared virtual to make
     * unit testing a bit easier.
     */
    QList<Universe*> claimUniverses();

    /**
     * Release access to a universe. This is declared virtual to make
     * unit testing a bit easier.
     *
     * @param changed Set to true if DMX values were changed
     */
    void releaseUniverses(bool changed = true);

    /**
     * Reset all universes (useful when starting from scratch)
     */
    void resetUniverses();

signals:
    void universeAdded(quint32 id);
    void universeRemoved(quint32 id);
    /** A universe's newest frame, on this object's (the GUI) thread. Frames
     *  made on a universe's own thread are coalesced: while one delivery is
     *  waiting, a newer frame replaces the older one rather than queueing
     *  behind it (relayUniverseWritten()). Universe::universeWritten() is
     *  still every frame, on the thread that made it. */
    void universeWritten(quint32 index, const QByteArray& universesData);

private:
    /** Universe::universeWritten(), on whichever thread made the frame */
    void relayUniverseWritten(quint32 id, const QByteArray &data);
    /** On this thread: each universe's newest waiting frame, in order */
    void deliverUniverseFrames();

    /** The rig views' frames, one per universe, waiting for this thread.
     *  Queued one event per frame, a GUI thread held up (a long paint) had
     *  every frame since waiting behind it -- 80 universes at 50 Hz -- and
     *  the views showed the show as it was, minutes late, and an old frame
     *  delivered after a newer one stayed (a universe only says when it
     *  changes). */
    QMutex m_framesMutex;
    QHash<quint32, QByteArray> m_pendingFrames;
    bool m_framesQueued = false;

    /** The values of all universes */
    QList<Universe *> m_universeArray;

    /** When true, universes are dumped. Otherwise not. */
    std::atomic<bool> m_universeChanged;

    /** Mutex guarding m_universeArray. Never held over a call that
     *  reaches a device: patch changes are made with an IODeferral open
     *  (iodeferral.h), and their device calls run after it is let go.
     *  A frame is worked out under it, so an edit to what a frame reads
     *  waits for it (BetweenFrames). Recursive: such an edit may be made
     *  while the universes are claimed. */
    QRecursiveMutex m_universeMutex;
    /** claimUniverses() opened the outermost IODeferral (iodeferral.h) */
    bool m_claimDeferral = false;

    /*********************************************************************
     * Grand Master
     *********************************************************************/
public:
    /**
     * Set grand master channel mode (intensity or all channels)
     */
    void setGrandMasterChannelMode(GrandMaster::ChannelMode mode);

    /**
     * Get grand master channel mode (intensity or all channels)
     */
    GrandMaster::ChannelMode grandMasterChannelMode();

    /**
     * Set grand master value mode (limit or reduce)
     */
    void setGrandMasterValueMode(GrandMaster::ValueMode mode);

    /**
     * Set grand master value mode (limit or reduce)
     */
    GrandMaster::ValueMode grandMasterValueMode();

    /**
     * Set grand master value (0-255)
     */
    void setGrandMasterValue(uchar value);

    /**
     * Get grand master value (0-255)
     */
    uchar grandMasterValue();

signals:
    void grandMasterValueChanged(uchar value);
    void grandMasterValueModeChanged(GrandMaster::ValueMode mode);

private:
    /** The Grand Master reference */
    GrandMaster *m_grandMaster;

    /*********************************************************************
     * Patch
     *********************************************************************/

public:
    void flushInputs();

    /** The line of @p lines that @p uid names: @p hint when that line has the
     *  name (one of several of a name), else the first of that name, else
     *  the "Name #N" N-th one; -1 for none. */
    static int resolveInputUid(const QStringList &lines, const QString &uid, quint32 hint);

    /**
     * Patch the given universe to go through the given input plugin
     *
     * @param universe The input universe to patch
     * @param pluginName The name of the plugin to patch to the universe
     * @param inputUID Unique plugin input line identifier as string
     * @param input An input universe provided by the plugin to patch to
     * @param profileName The name of an input profile
     * @return true if successful, otherwise false
     */
    bool setInputPatch(quint32 universe, const QString& pluginName,
                       const QString& inputUID, quint32 input,
                       const QString& profileName = QString());

    /**
     * Set an input profile to the given universe. If the universe doesn't
     * have an input patch, this method returns false
     *
     * @param universe The universe to patch
     * @param profileName the name of the input profile to set
     * @return true if successful, otherwise false
     */
    bool setInputProfile(quint32 universe, const QString& profileName);

    /**
     * Patch the given universe to go through the given output plugin
     *
     * @param universe The universe to patch
     * @param pluginName The name of the plugin to patch to the universe
     * @param inputUID Unique plugin output line identifier as string
     * @param output A universe provided by the plugin to patch to
     * @param isFeedback Determine if this line is a feedback output
     * @param index The output patch index
     *
     * @return true if successful, otherwise false
     */
    bool setOutputPatch(quint32 universe, const QString& pluginName,
                        const QString& outputUID, quint32 output = 0,
                        bool isFeedback = false, int index = 0,
                        const QMap<QString, QVariant> &params = QMap<QString, QVariant>());
private:
    /** setOutputPatch()'s bookkeeping, under the universe claim; its device
     *  calls are queued (IODeferral) and run once the claim is let go */
    bool patchOutput(quint32 universe, const QString& pluginName,
                     const QString& outputUID, quint32 output,
                     bool isFeedback, int index, const QMap<QString, QVariant> &params);
public:

    int outputPatchesCount(quint32 universe) const;

    /**
     * Get mapping for an input universe.
     *
     * @param universe The internal input universe to get mapping for
     */
    InputPatch* inputPatch(quint32 universe) const;

    /** The board on @p universe's input, plugged in or not: a universe whose
     *  device is away keeps its input (Universe::OfflinePatch), which says
     *  what board it is and by which profile. What is drawn, named and
     *  programmed by hand asks these; what a press does asks inputPatch(). */
    /** A device is on @p universe's input now. */
    bool isInputHere(quint32 universe) const;
    /** The input kept for @p universe's device that is not here; false: none. */
    bool keptInput(quint32 universe, Universe::OfflinePatch *kept = NULL) const;
    /** The profile's name of the board there, here or kept; empty: none. */
    QString boardProfileName(quint32 universe) const;
    /** That profile; NULL when there is none, or it is not loaded. */
    QLCInputProfile *boardProfile(quint32 universe) const;

    /**
     * What the fader on @p universe's input @p channel is, as the input
     * profile patched there declares it (QLCInputChannel::faderFact()):
     * Unknown when the universe has no patch, no profile, or the profile
     * has no such channel. FaderPickup's rule follows it.
     */
    FaderFact faderFact(quint32 universe, quint32 channel) const;

    /**
     * Get the output mapping for a QLC universe.
     *
     * @param universe The internal universe to get mapping for
     */
    OutputPatch* outputPatch(quint32 universe, int index = 0) const;

    /**
     * A universe whose output patch does not resolve to a real line on this
     * machine, in one of two ways:
     *
     * - PENDING: the patch remembers an interface identity (an ArtNet IP,
     *   say) that this plugin does not currently offer -- a workspace
     *   opened on a machine that is not on the network it was built for.
     *   Deliberately inert (OutputPatch::isPending()): nothing is opened,
     *   nothing is sent, and the mapping is preserved for when the right
     *   network IS present again. missingInterface names what is missing.
     *
     * - out of range: an older patch with no recorded interface identity at
     *   all, only a numeric line index that is out of bounds on this
     *   machine (workspaces store the output line by INDEX, and for network
     *   plugins that index is a position in the local interface list).
     *   missingInterface is empty for this case; line/availableLines are 0
     *   for the pending case above.
     */
    struct DanglingPatch
    {
        quint32 universe;       //!< 0-based universe index
        QString pluginName;
        quint32 line;           //!< the line index the workspace asked for (out-of-range case)
        int availableLines;     //!< how many that plugin actually offers here (out-of-range case)
        QString missingInterface;   //!< the interface identity that did not resolve (pending case)
        QString kind = QStringLiteral("output");   //!< "output", "input" or "feedback"
        bool pluginMissing = false; //!< the plugin itself is not installed here
        QString heldReason;         //!< pending because the rig network gate holds it
    };

    /** Output patches pointing at plugin lines this machine doesn't have.
     *  Empty means every patched universe can actually reach its output. */
    QList<DanglingPatch> danglingOutputPatches() const;

    /**
     * Apply one patch exactly as a workspace stored it (Universe::loadXML).
     *
     * Network lines are resolved by NETWORK, not by interface: see
     * NetworkRoute::resolve(). A patch that cannot be opened on this
     * machine -- interface/network not present, device unplugged, plugin
     * not installed -- is KEPT (an output as OutputPatch::isPending(), an
     * input/feedback or plugin-less one as a Universe::OfflinePatch), saved
     * back unchanged, and reconnected by retryOfflinePatches() as soon as
     * it resolves. It is never silently dropped.
     */
    void loadPatch(quint32 universe, const Universe::OfflinePatch &patch);

    /** A venue's patch on (or the show's back): every output patch of
     *  @p universe -- live, pending, kept -- replaced by @p patches, each
     *  applied as loadPatch() applies one from a file. */
    void replaceOutputPatches(quint32 universe, const QList<Universe::OfflinePatch> &patches);

    /** Try every kept (offline/pending) patch again; returns how many
     *  reconnected. Runs by itself every few seconds while any exist. */
    int retryOfflinePatches();

    /** A show being loaded (Doc::loadXML()): no universe sends anything to
     *  a plugin -- universes added meanwhile neither -- until it is let go,
     *  after recheckPatchesAfterLoad() */
    void setLoadHold(bool hold);
    /** N3, F4 (outputpatch.h): once a show's Show-only fixtures are known,
     *  every output of their universes that is not a network DMX one is
     *  held, then any other the load opened onto an interface those
     *  reserve -- before any output is let go. Returns how many. */
    int recheckPatchesAfterLoad();

    /** Are any patches being kept offline right now? */
    bool hasOfflinePatches() const;

    /** The user unpatched an offline universe: forget every kept patch on
     *  it (pending outputs included). */
    void forgetOfflinePatches(quint32 universe);

    /*********************************************************************
     * Controller slots: one input, whichever of several devices is here
     *********************************************************************/
    /**
     * Bind @p universe's input to an ordered list of devices ("any of"):
     * the first one connected drives it, the others wait. A show that
     * travels finds an Xbox pad at one place and a DualShock 4 at the next;
     * each keeps its own input and controller profile. While the live one
     * is not the device the slot was made from, its controls are put onto
     * the show's channels by gamepad role (@p roles, see
     * Universe::inputSlotRoles(); empty: taken from the live device now if
     * the first entry is connected, else the standard gamepad order), so a
     * Control Map binding or VC input made on one pad fires from another's
     * same button. An empty @p devices removes the slot (the live patch,
     * if any, stays).
     */
    void setInputSlot(quint32 universe, const QList<Universe::InputSlotDevice> &devices,
                      const QStringList &roles = QStringList());
    QList<Universe::InputSlotDevice> inputSlot(quint32 universe) const;
    /** The slot entry driving @p universe now, -1 when none is connected
     *  (or there is no slot). */
    int inputSlotLive(quint32 universe) const;

    /** Add device @p device (a line of @p pluginName) to @p universe's slot
     *  -- made from its present patch, live or kept, if it has none yet --
     *  at the end, with the stock input profile for its kind of pad. Empty
     *  @p device: "Any game controller". False if it is already there or
     *  @p universe has no input to add to. */
    bool addInputSlotDevice(quint32 universe, const QString &pluginName, const QString &device);
    /** Take entry @p index out; a slot left with one device becomes an
     *  ordinary patch on it again. */
    bool removeInputSlotDevice(quint32 universe, int index);
    /** Move entry @p from to @p to (the order is the preference). */
    bool moveInputSlotDevice(quint32 universe, int from, int to);

    /** A game controller that could stand in for a missing one. */
    struct InputSlotOffer
    {
        quint32 universe = 0;
        QString plugin;
        QString device;     //!< the controller's line name
    };
    /** Connected game controllers nothing has, each with the first universe
     *  whose input waits for a device that is not here (an input kept
     *  offline, or a slot none of whose devices is connected). */
    QList<InputSlotOffer> inputSlotOffers() const;

    /** The stock input profile (.qxi) for a pad of @p kind ("xbox",
     *  "dualshock4", "dualsense"), empty when there is none here. */
    QString stockInputProfile(const QString &kind) const;

    /** The gamepad role of each of @p plugin's line @p line channels, as
     *  its controller profile says ("lx", "a"...), trailing blanks off. */
    static QStringList channelRoles(QLCIOPlugin *plugin, quint32 line);
    /** The standard order (what the stock Xbox and PlayStation controller
     *  profiles give every pad they read): axes, then buttons. */
    static QStringList standardChannelRoles();
    /** Device channel -> show channel for a device with @p deviceRoles in a
     *  slot whose channels have @p showRoles: each control to the show's
     *  channel with its role; a channel with no role, or a role the show
     *  has not, stays where it is. Empty when nothing moves. */
    static QVector<quint32> slotChannelMap(const QStringList &showRoles,
                                           const QStringList &deviceRoles);

    /** Re-pick every slot's live device now (done by itself on each device
     *  change and retry tick). */
    void applyInputSlots();
    /** A line of @p plugin named @p name whose device no input patch
     *  follows (by QLCIOPlugin::inputDeviceId(); with no ids, no patch on
     *  the line): a pad of that name that no universe has. */
    bool hasFreeInputDevice(QLCIOPlugin *plugin, const QString &name) const;

    /** A show that moves between computers (docs/design/PORTABLE_DESKS.md
     *  phase 2): the line of @p plugin with the same board as universe
     *  @p universe's kept input @p rec, though its port is named otherwise
     *  here (macOS "APC40 mkII", Linux "APC40 mkII MIDI 1"). The same USB
     *  vendor:product ID when both are known, else, for a drawn board, the
     *  same profile. Only a line no universe has, and no other universe's
     *  kept input names; never a board's other port. -1: none. */
    int lineForSameBoard(QLCIOPlugin *plugin, const Universe::OfflinePatch &rec, quint32 universe) const;
    /** lineForSameBoard() for every universe whose input is kept: each takes
     *  its board here. How many were taken. */
    int adoptSameBoards();

    /** The plugin called @p name; NULL when this computer has none. */
    QLCIOPlugin *pluginNamed(const QString &name) const;

    /** How a patch with saved identity @p uid would resolve here: a line
     *  index, or -1 when nothing on this machine reaches it. */
    int resolveSavedLine(QLCIOPlugin *plugin, bool output, const QString &uid,
                         const QString &network, const QString &target,
                         quint32 savedLine = UINT_MAX) const;

    /** Why the last setOutputPatch() was refused by N1 (outputpatch.h): a
     *  universe with Show-only fixtures onto a hardware line. Empty when it
     *  was not; cleared by each call. */
    QString lastPatchRefusal() const { return m_lastPatchRefusal; }

    /** N1's words: @p device can't send to Show-only fixtures */
    static QString networkOnlyText(const QString &device);
    /** F4's words: @p device is cabled to @p universe's lasers; remove its
     *  @p output output there to free it */
    static QString reservedText(const QString &device, const QString &universe,
                                const QString &output = QStringLiteral("USB"));
    /** N1: why a universe with Show-only fixtures may not send through
     *  @p plugin's @p line (named @p lineName) -- not a network DMX output
     *  (QLCIOPlugin::isNetworkDmxOutput()); empty when it may. The target
     *  is not checked: one on this computer (a visualiser) is fine. */
    static QString showOnlyRefusal(QLCIOPlugin *plugin, const QString &lineName, quint32 line);
    /** Why @p universe's output patch @p index may not be patched by hand
     *  onto @p pluginName's @p line (N1, F4); empty when it may. The I/O
     *  tab asks before it changes anything. */
    QString outputPatchRefusal(quint32 universe, const QString &pluginName, quint32 line, int index = 0) const;

    /** N2: marks made between begin and end (a fixture's channels, a
     *  group's fixtures) hold a hardware patch once, after the last of
     *  them -- its closing frame then has every one at safe. Nests. */
    void beginShowOnlyMarks();
    void endShowOnlyMarks();
    /** beginShowOnlyMarks() / endShowOnlyMarks() for a scope */
    class ShowOnlyMarks
    {
    public:
        explicit ShowOnlyMarks(InputOutputMap *io) : m_io(io) { if (m_io) m_io->beginShowOnlyMarks(); }
        ~ShowOnlyMarks() { if (m_io) m_io->endShowOnlyMarks(); }
    private:
        Q_DISABLE_COPY(ShowOnlyMarks)
        InputOutputMap *m_io;
    };

    /*********************************************************************
     * Rig network transmit gate
     *********************************************************************/
public:
    /**
     * The show's rig networks ("172.18.0.0/20"), saved with the show: the
     * networks its network output belongs on. While the gate is active
     * (transmitGateActive()), a network output patch -- Art-Net, E1.31/sACN,
     * OSC, WLED: any line named after a local address, or any patch aimed at
     * IPv4 targets -- transmits only from a local interface whose address
     * lies inside one of them. Anything else is HELD: kept as a pending
     * patch (OutputPatch::isHeld()), its plugin line not opened, nothing
     * sent, no unicast through the default route and no broadcast. The
     * offline retry tick re-checks held patches with the reconnect check and
     * they resume by themselves once this machine is on a rig network.
     *
     * Loopback (127.0.0.0/8) is never held, and patches that are not network
     * output (USB DMX, MIDI, ...) are not looked at. With no rig networks
     * set nothing is held -- an older show behaves as it always did -- and
     * transmitGateStatus() says so, for the footer to suggest setting them.
     *
     * The plugins enforce the same list themselves for everything a line
     * sends (QLCIOPlugin::setTransmitNetworks()), which also covers what a
     * patch hold cannot see: an input line answering ArtPolls, a rescan's
     * discovery polls. They keep the decision cached per line or device and
     * work it out again when the list changes and on the retry tick, so the
     * send path only reads a flag.
     *
     * One more thing holds output (the owner, 2026-12-28: "just enable
     * output per computer interface and then set the network in the
     * showfile"): a connection of this computer that sends no DMX
     * (connectionsOff()), whatever network it is on and whether or not the
     * show has rig networks.
     */
    QStringList rigNetworks() const;

    /** Set the rig networks; entries that do not parse are dropped (see
     *  RigNetwork::normalise()). Re-applies the gate at once. */
    void setRigNetworks(const QStringList &networks);

    /** A starting suggestion for a show that has none: the distinct saved
     *  Network values of its network patches (open, held, offline). */
    QStringList suggestedRigNetworks() const;

    /** The connections (interfaces, "en1") this computer sends no DMX on: a
     *  preference of this machine, none by default. Kept by name, for the
     *  address there comes and goes. Re-applies the gate. */
    QStringList connectionsOff() const;
    void setConnectionsOff(const QStringList &interfaces);

    /** May something be sent from local address @p local: its connection
     *  sends DMX, and it is on a rig network while those are checked */
    bool maySendFrom(const QHostAddress &local) const;

    /** "Transmit anyway, this session": lifts the check of the networks (not
     *  a connection that is off) until the app quits or another show is
     *  opened. Never saved. */
    bool transmitOverride() const;
    void setTransmitOverride(bool override);

    /** Something may be held: the show has rig networks and that check
     *  isn't lifted, a connection is off, or Teaching holds */
    bool transmitGateActive() const;
    /** The rig network check alone is on (rig networks set, not lifted) */
    bool rigGateActive() const;

    /** Why a patch on @p lineName with @p params may not transmit right now,
     *  or empty when it may (or is not network output at all). */
    QString transmitHoldReason(const QString &lineName,
                               const QMap<QString, QVariant> &params,
                               const QLCIOPlugin *plugin = NULL) const;

    struct TransmitGateStatus
    {
        enum State
        {
            Clear,          //!< nothing to say: no network output, or all allowed
            NotSet,         //!< network output, but the show has no rig networks
            Held,           //!< network output is being held
            Overridden      //!< "Transmit anyway, this session"
        };
        State state = Clear;
        bool teaching = false;         //!< Teaching mode is holding real output
        bool rehearsal = false;        //!< ...because a rehearsal runs (Rehearse), not the show's Teaching
        int held = 0;                   //!< network output patches held
        int heldByConnection = 0;       //!< ...of them, on a connection that is off
        int networkOutputs = 0;         //!< network output patches in all
        QStringList networks;           //!< the rig networks
        QStringList connected;          //!< "en0 10.4.12.7", this machine's own
        QStringList reasons;            //!< "Universe 3: 10.4.12.7 is not on ..."
    };

    /** What the footer (and anything else asking) should say */
    TransmitGateStatus transmitGateStatus() const;

    /** Teaching mode (TeachingSettings) holds real network output: every
     *  network output patch is held, like a patch off the rig network, until
     *  the teacher allows it. Set by the show's Teaching settings. */
    bool teachingHold() const { return m_teachingHold; }
    void setTeachingHold(bool hold);

    /** Rehearse (board Q445) holds real output as Teaching does, for as
     *  long as a rehearsal runs, whatever the show's Teaching settings:
     *  teachingHold() is either. Turned off, every patch is as it was
     *  before (a Teaching show's stay held). */
    bool rehearsalHold() const { return m_rehearsalHold; }
    void setRehearsalHold(bool hold);

    /** Hold every open network output patch that may not transmit, push
     *  the gate to the plugins, and resume held ones that may again.
     *  Returns how many were newly held. Runs on the retry tick. */
    int applyTransmitGate();

signals:
    /** The gate's settings or what it is holding changed */
    void transmitGateChanged();

private:
    /** transmitHoldReason(), and in @p byConnection whether it is for a
     *  connection that is off */
    QString transmitHold(const QString &lineName, const QMap<QString, QVariant> &params,
                         const QLCIOPlugin *plugin, bool *byConnection) const;
    /** Which addresses the connections that are off have now */
    void readAddressesOff();
    /** Hold output patch @p index of @p universe (open or not) */
    void holdOutputPatch(quint32 universe, int index, QLCIOPlugin *plugin,
                         const QString &uid, quint32 savedLine,
                         const QString &network, const QString &reason, bool byConnection);
    /** Push the effective network list into every loaded plugin, and have
     *  each work its cached per-line decisions out again */
    void pushTransmitNetworks();
    /** Is a patch on @p lineName with @p params network output (a line named
     *  after a non-loopback local address, or aimed at IPv4 targets)? */
    bool isNetworkOutput(const QString &lineName, const QMap<QString, QVariant> &params) const;
    /** A USB / MIDI / other hardware output of @p plugin (Teaching mode holds
     *  these too); false for the network ones and Loopback / Dummy. */
    bool isLocalHardwareOutput(const QString &lineName, const QMap<QString, QVariant> &params,
                               const QLCIOPlugin *plugin) const;
    /** Has this machine an address on one of the rig networks? */
    bool onRigNetwork() const;
    /** Re-apply the gate after a setting changed, and announce it */
    void reapplyTransmitGate();
    /** Emit transmitGateChanged() when the status summary changed */
    void noteTransmitGateStatus();

    QStringList m_rigNetworks;
    QStringList m_connectionsOff;
    QList<QHostAddress> m_addressesOff;
    /** Either of the two below (what the gate reads) */
    bool m_teachingHold = false;
    bool m_teachingShowHold = false;
    bool m_rehearsalHold = false;
    void applyTeachingHold();
    bool m_transmitOverride = false;
    QString m_lastGateSummary;

public:

    /**
     * Get the feedback mapping for a QLC universe.
     *
     * @param universe The internal universe to get mapping for
     */
    OutputPatch* feedbackPatch(quint32 universe) const;

    /**
     * Get a list of available universes.
     */
    QStringList universeNames() const;

    /**
     * Check, whether a certain input in a certain plugin has been mapped
     * to a universe. Returns the mapped universe number or QLCIOPlugin::invalidLine()
     * if not mapped.
     *
     * @param pluginName The name of the plugin to check for
     * @param input The particular input to check for
     * @return Mapped universe number or -1 if not mapped
     */
    quint32 inputMapping(const QString& pluginName, quint32 input) const;

    /**
     * Check, whether a certain output in a certain plugin has been mapped
     * to a universe. Returns the mapped universe number or QLCIOPlugin::invalidLine()
     * if not mapped.
     *
     * @param pluginName The name of the plugin to check for
     * @param output The particular output to check for
     * @return Mapped universe number or -1 if not mapped
     */
    quint32 outputMapping(const QString& pluginName, quint32 output) const;

    /*********************************************************************
     * Plugins
     *********************************************************************/
public:
    /**
     * Get a description text for the given plugin.
     */
    QString pluginDescription(const QString& pluginName);

    /**
     * Get a list of available input plugins as a string list
     * containing the plugins' names
     *
     * @return QStringList containing plugins' names
     */
    QStringList inputPluginNames();

    /**
     * Get a list of available Output output plugins as a string list
     * containing the plugins' names
     *
     * @return QStringList containing plugins' names
     */
    QStringList outputPluginNames();

    /**
     * Get the names of all input lines provided by the given plugin.
     *
     * @param pluginName Name of the plugin, whose input count to get
     * @return A list containing the name of each input line
     *
     */
    QStringList pluginInputs(const QString& pluginName);

    /**
     * Get the names of all output lines provided by the given plugin.
     *
     * @param pluginName Name of the plugin, whose output count to get
     * @return A list containing the name of each output line
     */
    QStringList pluginOutputs(const QString& pluginName);

    /**
     * Check, whether a plugin supports feedback
     *
     * @param pluginName The name of the plugin to check from.
     * @return true if plugin supports feedback. Otherwise false.
     */
    bool pluginSupportsFeedback(const QString& pluginName);

    /**
     * A device line that can carry feedback back to a control surface:
     * an output line of a plugin with QLCIOPlugin::Feedback.
     */
    struct FeedbackLine
    {
        QString plugin;
        quint32 line = 0;
        QString name;
        /** An address-less line a board's own output can be paired to
         *  (not a network protocol: those need an address) */
        bool pairable = false;
    };

    /** Every feedback-capable output line of every plugin. */
    QList<FeedbackLine> feedbackLines();

    /**
     * The feedback line that is the same device as the input patched on
     * @p universe: a hardware (MIDI, HID) line of the input's plugin with
     * the input's name, and only one of them. Network protocols never
     * pair. Empty plugin if none.
     */
    FeedbackLine feedbackLineFor(quint32 universe);

    /**
     * Set @p universe's feedback to feedbackLineFor() when it has an input
     * and no feedback yet.
     * @return the device name paired, or an empty string (nothing done)
     */
    QString pairFeedback(quint32 universe);

    /**
     * @p universe's input is a board now: a feedback to that board's own
     * port (feedbackLineFor()) on another universe that has no input of its
     * own, live or kept offline, is let go -- left there when that
     * universe's input was unpatched, it would light the board twice
     * (bench 5: the FaderPort patched again had two feedbacks).
     * @return how many were let go
     */
    int dropOrphanFeedback(quint32 universe);

    /**
     * Open a configuration dialog for the given plugin
     *
     * @param pluginName Name of the plugin to configure
     */
    void configurePlugin(const QString& pluginName);

    /**
     * Check, whether a plugin provides additional configuration options.
     *
     * @param pluginName The name of the plugin to check from.
     * @return true if plugin can be configured. Otherwise false.
     */
    bool canConfigurePlugin(const QString& pluginName);

    /**
     * Get a status text for the given plugin.
     *
     * @param pluginName Name of the plugin, whose status to get
     * @param input A specific input identifier
     */
    QString inputPluginStatus(const QString& pluginName, quint32 input);

    /**
     * Get a status text for the given plugin. If no plugin name is
     * given, an overall mapping status of all universes is returned.
     *
     * @param pluginName Name of the plugin, whose status to get
     * @param output Plugin's output line for getting more specific info
     */
    QString outputPluginStatus(const QString& pluginName, quint32 output);

    /**
     * Send feedback value to the input profile e.g. to move a motorized
     * sliders & knobs, set indicator leds etc.
     */
    bool sendFeedBack(quint32 universe, quint32 channel, uchar value, const QVariant &params);

    /** A board's level meter (Mackie channel pressure: BoardTransport sends
     *  a strip's many times a second while a board shows its meters): out
     *  at once as sendFeedBack() sends it, but never held for a returning
     *  board (a meter is now or nothing; the next one follows), never kept
     *  as lastFeedback() (the channel is every strip's), and not said by
     *  feedbackSent(): the Board Log and the surface map's lamps would be
     *  flooded with it. False: not sent (no feedback line, the board held,
     *  its port going, its setup listening). */
    bool sendMeter(quint32 universe, quint32 channel, uchar value);

    /** What sendFeedBack() last sent to @p channel of @p universe's
     *  feedback line (what the board's light was told: the surface map
     *  shows it). False: nothing was sent there yet. Any thread. */
    bool lastFeedback(quint32 universe, quint32 channel, uchar *value) const;

    /**
     * A Mackie Control board (the X-Touch) found again by its kept patch
     * (retryOfflinePatches()) is not spoken to first (dink, 0.6.0: our
     * queries, strips and ~300 lights went out in one millisecond, 2 s
     * before the board's own connection query). Everything for its
     * universe -- sendFeedBack() and the SysEx given to holdOrSend() -- is
     * held, newest value per control, until the board speaks (a SysEx in
     * from it: its connection query) or replugQuietMs() pass without one,
     * then sent kReplugPerTick at a time every kReplugTickMs, in order.
     */
    static constexpr int kReplugQuietMs = 1500;
    static constexpr int kReplugPerTick = 16;
    static constexpr int kReplugTickMs = 10;
    /** @p universe's board is held (waiting for it, or its refresh going out paced). */
    bool isFeedbackHeld(quint32 universe) const;
    /** How many messages wait for @p universe's board. */
    int heldFeedbackCount(quint32 universe) const;
    /** @p universe's feedback port is being taken away (the plugin said
     *  so, its patch not yet let go): nothing is written to it. */
    bool isFeedbackGoing(quint32 universe) const;
    /** @p send now, or after the hold of @p universe's board (in its turn).
     *  @p urgent (a reply to the board's own question) goes now regardless. */
    void holdOrSend(quint32 universe, const std::function<void()> &send, bool urgent = false);

signals:
    /** A controller's setup let go of @a universe's lights
     *  (setSetupListening()): what it flashed is not what the show's lamps
     *  say, so each lamp owner sends its own again. */
    void boardLampsReleased(quint32 universe);

    /** Feedback went to @a universe's feedback line (sendFeedBack()): what
     *  a lamp log shows (the PMJ's, ControlSurfacesPanel) and what the
     *  surface map's lamp column reads. */
    void feedbackSent(quint32 universe, quint32 channel, uchar value, const QVariant &params);

private:
    mutable QMutex m_feedbackMutex;
    QHash<quint64, uchar> m_lastFeedback;

    /** A returning board's held messages (isFeedbackHeld()). */
    struct HeldMessage
    {
        bool isControl = false;     // a sendFeedBack(): the newest value per channel
        quint32 channel = 0;
        uchar value = 0;
        QVariant params;
        std::function<void()> send;
    };
    struct FeedbackHold
    {
        qint64 quietUntil = 0;      // ms since the epoch; 0: the board spoke, sending
        qint64 lastBatch = 0;       // ms since the epoch of the last batch sent
        QList<HeldMessage> queue;
    };
    QHash<quint32, FeedbackHold> m_holds;           // under m_feedbackMutex
    std::atomic<int> m_holdCount { 0 };
    QSet<quint32> m_goingFeedback;                  // under m_feedbackMutex
    std::atomic<bool> m_anyGoing { false };
    QTimer *m_holdTimer = nullptr;
    void startFeedbackHold(quint32 universe);
    void slotFeedbackHoldTick();
    void slotBoardSpoke(quint32 universe, const QByteArray &sysEx);
    bool sendFeedBackNow(quint32 universe, quint32 channel, uchar value, const QVariant &params);

private:
    /** In case of duplicate strings, append a number to make them unique */
    void removeDuplicates(QStringList &list);

    /**
     * Keep input patches on @p plugin's devices with their devices. A
     * device that went away (a Bluetooth pad asleep, a MIDI surface
     * unplugged) leaves its patch KEPT offline -- profile, controller
     * profile and parameters with it -- and retryOfflinePatches() puts it
     * back when the device reappears. One whose line moved (another device
     * left before it) is reopened on its new line. Matched by the line's
     * name (InputPatch::inputUID(): the device, with its serial where it
     * has one), never by the line number alone.
     */
    void followInputDevices(QLCIOPlugin *plugin);
    /**
     * The same for feedback patches on @p plugin's devices (a board's lamp
     * port): one whose port moved to another line is reopened there, one
     * whose port went is KEPT offline by that port's name and comes back
     * with it -- never left on the line number another port moved onto
     * (the virtual bench, 2026-11-27: the PMJ's lamps went to an RTP
     * session, and the show was saved that way).
     */
    void followFeedbackDevices(QLCIOPlugin *plugin);

    /** A hand patch of @p universe (setInputPatch()) with a slot on it:
     *  kept when the device is one of the slot's, else the slot goes. */
    void keepOrDropInputSlot(quint32 universe, const QString &pluginName,
                             const QString &inputUID, quint32 input);
    /** Pick @p universe's slot device (highest connected), patch it, say
     *  so; true when the live device changed. */
    bool applyInputSlot(quint32 universe);
    /** The line slot entry @p dev is on here, -1 when it is not connected
     *  (or, for "Any game controller", none is free). */
    int slotDeviceLine(quint32 universe, const Universe::InputSlotDevice &dev,
                       QLCIOPlugin **plugin) const;
    /** A game controller line (its plugin says what kind, or its profile
     *  gives it gamepad roles). */
    static bool isGamepadLine(QLCIOPlugin *plugin, quint32 line);
    /** True when an open output patch other than @p except sends on
     *  @p plugin's @p line (review 11: a kept-off patch must not close it) */
    bool lineUsedByAnother(const QLCIOPlugin *plugin, quint32 line, const OutputPatch *except) const;
    /** N2/N3: @p universe has Show-only fixtures -- each of its outputs that
     *  is not a network DMX one is held (N1's words), closing frame first;
     *  @p fromLoad: waiting on its saved line */
    void holdShowOnlyOutputs(Universe *universe, bool fromLoad);
    /** F4: why @p plugin's @p line is reserved by a held laser universe
     *  (but @p except); empty when it is not */
    QString reservedWhy(const QLCIOPlugin *plugin, quint32 line, const OutputPatch *except) const;
    /** N2, N4: follow @p uni's Show-only fixtures coming and going */
    void watchShowOnly(Universe *uni);

private slots:
   /** Slot that catches plugin configuration change notifications from UIPluginCache */
    void slotPluginConfigurationChanged(QLCIOPlugin* plugin);
private:
    /** Another input patch than @p except follows device @p id of
     *  @p plugin (QLCIOPlugin::inputDeviceId(); 0: none can). */
    bool inputDeviceFollowed(const QLCIOPlugin *plugin, quint64 id, const InputPatch *except) const;
private slots:

    void slotRetryOfflinePatches();

    /*********************************************************************
     * The one dispatch point (This computer's desk)
     *********************************************************************/
public:
    /** The controls (universe << 32 | channel) THIS COMPUTER's desk has
     *  now (DeskRecord: its STOP, Grand Master, GO and Back, by the
     *  device's identity; docs/design/CONTROL_SURFACES_EVAL.md risk 3).
     *  No show listener hears them: they listen to showInputValueChanged(),
     *  which drops them, so a static control can never also fire a Virtual
     *  Console widget, the show's Grand Master input, a channel group, a
     *  speed master or the encoder bank. */
    void setStaticControls(const QSet<quint64> &controls);
    QSet<quint64> staticControls() const { return m_staticControls; }
    /** The controls a surface page has now (SurfacePages, in Design): no
     *  show listener hears them either. Kept apart from the desk's: they
     *  come and go with the page and the mode. */
    void setPageControls(const QSet<quint64> &controls) { m_pageControls = controls; }
    bool isPageControl(quint32 universe, quint32 channel) const
    { return !m_pageControls.isEmpty() && m_pageControls.contains((quint64(universe) << 32) | channel); }
    bool isStaticControl(quint32 universe, quint32 channel) const
    { return !m_staticControls.isEmpty() && m_staticControls.contains((quint64(universe) << 32) | channel); }
    /** This computer's desk has a live Grand Master (board Q314): the
     *  show's own Grand Master input is a fallback, armed only while this
     *  is false. */
    void setDeskGrandMaster(bool live) { m_deskGrandMaster = live; }
    bool deskGrandMaster() const { return m_deskGrandMaster; }
    /** The show's own Grand Master input (the Virtual Console's, its page
     *  bits dropped), mirrored here by the Virtual Console so the engine
     *  can keep it: this computer's console job is never live on it, so the
     *  show's Grand Master never goes deaf (Surfaces S3). Invalid: none. */
    void setShowGrandMasterInput(quint32 universe, quint32 channel);
    bool isShowGrandMasterInput(quint32 universe, quint32 channel) const
    { return m_showGmUniverse != UINT_MAX && universe == m_showGmUniverse && channel == m_showGmChannel; }
    /** This computer's desk is learning a role: while it listens no show
     *  listener hears a press (a value above 0) of any control, so the
     *  presses of a learn never fire the show's triggers, widgets or
     *  masters. Releases still pass, so nothing held is left on. */
    void setDeskLearning(bool on) { m_deskLearning = on; }
    bool deskLearning() const { return m_deskLearning; }
    /** A controller's setup is listening for presses on @p universe
     *  (Identify Lamps, a mode check: SurfaceSetup; invalidUniverse() =
     *  none): as during a desk learn, no show listener hears a press of
     *  that universe, the Control Map fires nothing from it and the desk's
     *  GO, Back and Grand Master ignore it. The show's emergency stop and
     *  the desk's STOP still stop. Releases pass.
     *
     *  The board's lights are the setup's meanwhile (one lamp writer:
     *  Identify flashes lamp after lamp and pairs each by a press):
     *  sendFeedBack() to that universe sends nothing. When the hold ends,
     *  boardLampsReleased() asks each lamp owner (the Control Map and the
     *  desk, the encoder bank, the PMJ's overlay) to send its own again;
     *  not when @p repaint is false (the setup going with the show). */
    void setSetupListening(quint32 universe, bool repaint = true);
    quint32 setupListening() const { return m_setupUniverse; }
    bool isSetupHeld(quint32 universe) const
    { return m_setupUniverse != UINT_MAX && universe == m_setupUniverse; }
    /** An Assign to Control… window is open (ControlLearnDialog, phase A):
     *  no show listener hears any control move meanwhile -- a press or a
     *  fader finds the control in the window and fires nothing, in Design
     *  and Operate, a fader's 0 included (AssignInputGate). Only the release
     *  of a profile's button held before the window opened passes. On the
     *  close each control moved meanwhile is sent again where it ended up
     *  (showInputValueChanged()), so a fader pulled down to find it is not
     *  left at its old level. The emergency stop is the Control Map's and
     *  still stops. */
    void setAssignListening(bool on);
    bool assignListening() const { return m_assignListening; }
    /** What @a universe's profile says @a channel is (Unknown: no profile,
     *  or not in it; Relative: an encoder, or a relative movement). */
    AssignInputGate::Kind controlKind(quint32 universe, quint32 channel) const;
    /** The controls (universe << 32 | channel) a listener reads as steps
     *  now (collectAssignDeltas()): never sent again on the close. */
    QSet<quint64> assignDeltaControls();

signals:
    /** setShowGrandMasterInput() changed it. */
    void showGrandMasterInputChanged();
    /** setAssignListening() changed: a listener with its own gate (a pad's
     *  Run map) opens or closes it, and sends again what it returns. */
    void assignListeningChanged(bool on);
    /** Asked on the close: a listener that reads a control's values as
     *  steps (the encoder bank's encoders, a Virtual Console input in
     *  Relative or Encoder mode) adds its key (universe << 32 | channel).
     *  Connect it directly: the set is filled before the emit returns. */
    void collectAssignDeltas(QSet<quint64> *keys);
    /** On the close, for a control read as steps that moved while the
     *  window was open: where it is now. Nothing is sent to the show; a
     *  listener that reads a change from the last position takes it as
     *  that position, so its next turn counts from here. */
    void showInputBaseline(quint32 universe, quint32 channel, uchar value);

private slots:
    /** inputValueChanged() again as showInputValueChanged(), without the
     *  desk's controls. */
    void slotDispatchInput(quint32 universe, quint32 channel, uchar value, const QString &key);

private:
    QSet<quint64> m_staticControls;
    QSet<quint64> m_pageControls;
    bool m_deskGrandMaster = false;
    quint32 m_showGmUniverse = UINT_MAX;
    quint32 m_showGmChannel = UINT_MAX;
    bool m_deskLearning = false;
    quint32 m_setupUniverse = UINT_MAX;
    bool m_assignListening = false;
    AssignInputGate m_assignGate;

private:
    QTimer *m_offlineRetry;
    QString m_lastPatchRefusal;
    /** beginShowOnlyMarks() depth, and the universes marked meanwhile */
    int m_showOnlyMarks = 0;
    QSet<quint32> m_showOnlyMarked;
    /** applyInputSlot() is patching: not the user choosing one device */
    bool m_applyingSlot = false;

signals:
    /** Signal emitted when a profile is changed */
    void profileChanged(quint32 universe, const QString& profileName);
    /** A patch with no profile was given @p profileName for its device
     *  (profileForDevice()); said once, for a notice. */
    void profileAutoSelected(quint32 universe, const QString &profileName, const QString &deviceName);

    /** Notifies (InputOutputManager) of plugin configuration changes */
    void pluginConfigurationChanged(const QString& pluginName, bool success);

    /** @p universe's kept input @p was takes @p line of @p pluginName, the
     *  same board under another name (adoptSameBoards()): said just before it
     *  is patched, so what this computer keeps for the board can follow. */
    void keptInputAdopted(quint32 universe, const QString &pluginName, const QString &was, quint32 line);

    /** Kept offline patches reconnected (or were forgotten). */
    void offlinePatchesChanged();

    /** The device input @p universe is patched to (@p device, a line of
     *  @p pluginName) went away; the patch is kept offline. */
    void inputDeviceDisconnected(quint32 universe, const QString &pluginName,
                                 const QString &device);
    /** setUniversePassthrough() turned @p universe's passthrough on or off. */
    void universePassthroughChanged(quint32 universe);
    /** A kept input patch's device came back and the patch reopened on it. */
    void inputDeviceConnected(quint32 universe, const QString &pluginName,
                              const QString &device);
    /** @p universe's controller slot changed: its list, or which device is
     *  live. */
    void inputSlotChanged(quint32 universe);

    /** @p universe's input was patched or unpatched (setInputPatch()), by
     *  hand or by its controller slot. */
    void inputPatchChanged(quint32 universe);

    /** @p universe's feedback line was patched or unpatched
     *  (setOutputPatch() with isFeedback): what is sent to a board's lamps
     *  and motor goes out there from now on. */
    void feedbackPatchChanged(quint32 universe);

    /** One of @p universe's outputs was patched or unpatched
     *  (setOutputPatch()), from whichever page, or sent somewhere else (its
     *  line's settings): what is said about where the show goes out is read
     *  again. */
    void outputPatchChanged(quint32 universe);

    /** Every input value, the desk's controls included: for what reads
     *  raw input (Learn, the activity lights, the desk itself). A show
     *  listener connects to showInputValueChanged() instead. */
    void inputValueChanged(quint32 universe, quint32 channel, uchar value, const QString& key = 0);
    /** inputValueChanged() without the controls this computer's desk has
     *  (setStaticControls()): what every show listener hears (a Virtual
     *  Console widget, the Grand Master input, a channel group, the speed
     *  masters, the encoder bank). */
    void showInputValueChanged(quint32 universe, quint32 channel, uchar value, const QString& key = QString());

    /** Emitted when an input line delivers an absolute timeline position
     *  (e.g. MIDI Time Code). Consumed by the Doc's timecode source. */
    void inputTimeCodeChanged(quint32 universe, quint32 msPosition, uchar fps);
    /** A SysEx message (MSC) arrived on an input universe. */
    void inputSysExReceived(quint32 universe, const QByteArray &sysEx);

    /*************************************************************************
     * Input profiles
     *************************************************************************/
public:
    /** Load all input profiles from the given directory using QDir filters */
    void loadProfiles(const QDir& dir);

    /** The profile a hardware input line named @p deviceName is for: the
     *  first profile (a user's copy first, else a built-in one) whose
     *  <Match> fits it; empty when none does. A built-in profile a user's
     *  copy of the same name replaced still counts (its Match is the
     *  type's, the user's copy may predate it). */
    QString profileForDevice(const QString &deviceName) const;
    /** The profile whose board @p deviceName is another port of ("APC64
     *  Notes (APC64)": the APC64's, used on its DAW port); empty if none. */
    QString profileOfOtherPort(const QString &deviceName) const;
    /** The profile that may be @p deviceName's (its <MatchAsk>: a name many
     *  boxes share), not yet confirmed or turned down; empty if none. */
    QString profileToAskFor(const QString &deviceName) const;
    /** A person's answer for @p deviceName, kept on this computer: the
     *  profile it is (empty: none said). */
    static QString confirmedProfile(const QString &deviceName);
    static void setConfirmedProfile(const QString &deviceName, const QString &profileName);
    /** "Not a control surface": @p deviceName is not listed as one to set up. */
    static bool isNotSurface(const QString &deviceName);
    static void setNotSurface(const QString &deviceName, bool notSurface);

    /** A profile file another of the same name replaced: what was loaded
     *  first (a user's copy) wins, unless it is a copy of a surface type
     *  that no longer holds to its built-in layout (a legacy link to an old
     *  QLC+ profile: it lacks controls the surface map draws), when the
     *  built-in one is used instead. Nothing is ever deleted. */
    struct ShadowedProfile
    {
        QString name;           ///< the profile's name
        QString path;           ///< the file that is not used
        QString usedPath;       ///< the file that is
        bool builtInUsed = false;   ///< the built-in one was used over the user's copy
        QStringList problems;   ///< why the user's copy fails its layout (builtInUsed only)
    };
    QList<ShadowedProfile> shadowedProfiles() const { return m_shadowed; }
    /** One line each for the Control surfaces panel: "Your copy of the
     *  Akai APC40 mkII profile (…/InputProfiles/…) is older than the
     *  built-in one: the built-in one is used." Empty: none.
     *  @a patchedOnly: only for the boards on an input now. */
    QStringList shadowedProfileNotes(bool patchedOnly = false) const;

    /** Get a list of available profile names */
    /**
     * A user-supplied name for an output target (an Art-Net node address, for
     * example). Nodes cannot always be renamed over the wire -- plenty of
     * cheap hardware acknowledges an ArtAddress write and discards it -- and a
     * bare IP tells an operator nothing at 2am. Keyed by target address rather
     * than by MAC on purpose: the address is what a patch actually points at,
     * and it is the only identity available for a node nothing has answered
     * from, which is exactly the case that most needs a label.
     */
    QString targetAlias(const QString &address) const;
    void setTargetAlias(const QString &address, const QString &name);
    QMap<QString, QString> targetAliases() const;

    /**
     * A target declared by hand rather than heard on the wire.
     *
     * Discovery only ever tells you about hardware that answers a poll, which
     * leaves two ordinary cases with no row to point at: a node on a subnet
     * this machine cannot broadcast into (reached by unicast through the
     * router, so it never replies to a broadcast poll), and a node that is
     * not plugged in yet because the rig is being patched in the shop the
     * week before. Both need to be describable in advance, and both need to
     * survive a restart, so they are part of the workspace.
     *
     * Keyed by address like the aliases, and for the same reason: the address
     * is what a patch points at and the only identity a silent node has.
     * `line` is the plugin line the target hangs under -- stored as an index
     * because that is what a patch stores too, so it is no more fragile than
     * the patch it exists to serve; a stale index falls back to line 0 rather
     * than dropping the target.
     */
    struct ManualTarget
    {
        ManualTarget() : line(0) {}
        QString plugin;
        quint32 line;
        QString address;
        /** Art-Net style port addresses: (net << 8) | (sub << 4) | universe. */
        QList<quint32> ports;
    };

    /**
     * A user-supplied name for a plugin LINE -- "FOH rack", "dimmer world" --
     * as opposed to targetAlias(), which names something on the far end.
     *
     * Keyed by plugin name plus the line's own identifier string rather than
     * its index, because the index is positional and the string is not: a NIC
     * appearing or a USB widget being unplugged shifts indices, and a label
     * that follows the shift ends up on the wrong cable.
     */
    QString lineAlias(const QString &plugin, const QString &lineName) const;
    void setLineAlias(const QString &plugin, const QString &lineName,
                      const QString &alias);

    /**
     * Universes whose INPUT comes from this plugin line.
     *
     * A universe has exactly one input patch, but nothing stops two universes
     * subscribing to the same line -- and for MIDI that is almost always a
     * mistake, because every event then fires twice, once per universe, with
     * no indication of why. Callers use this to say so before it happens.
     */
    QList<quint32> universesWithInputOn(const QString &plugin, quint32 line) const;

    /** The output line of @a plugin that is the same device as its input
     *  line @a inputLine (the same name: a MIDI board's own port back, where
     *  its lamps go); -1: it has none. */
    int partnerOutput(const QString &plugin, quint32 inputLine);

    /**
     * A board's lamps follow its input: universe @a universe's feedback is
     * moved to the output of the device its input now comes from, when that
     * device has one (feedbackLineFor(), as pairFeedback() and the board
     * repair) and the feedback is unpatched or on
     * another line of the same plugin -- left behind by the board patched
     * there before (Branson, build 4910: the PMJ patched where an APC was,
     * its lamps still sent to the APC's old line). Feedback on another
     * plugin is a route chosen on purpose and is left. True: it moved.
     */
    bool feedbackFollowsInput(quint32 universe);

    /**
     * One step of undo for patch changes. Owned here because this is what owns
     * the patches; the UI reaches it through the map rather than keeping its
     * own, so a change made from any surface can be undone from any other.
     */
    class PatchUndo *patchUndo() const;

    QList<ManualTarget> manualTargets() const;
    /** True if this address was declared by hand (so it can be removed). */
    bool isManualTarget(const QString &address) const;
    /** No-op if the address is already declared. */
    void addManualTarget(const QString &plugin, quint32 line, const QString &address);
    /** Drops the target and every port on it. Patches pointing at it are
        deliberately left alone -- removing a label must not silently
        unpatch a universe. */
    void removeManualTarget(const QString &address);
    void addManualPort(const QString &address, quint32 portAddress);
    void removeManualPort(const QString &address, quint32 portAddress);

    QStringList profileNames();

private:
    /** @p prof has the name @p have has: one is used, the other is kept as shadowed. */
    void keepOneOf(QLCInputProfile *have, QLCInputProfile *prof);
public:

    /** Get a profile by its name */
    QLCInputProfile* profile(const QString& name);

    /** Add a new profile */
    bool addProfile(QLCInputProfile* profile);

    /** Remove an existing profile by its name and delete it */
    bool removeProfile(const QString& name);

    /**
     * Get input source names for the given input universe and channel.
     *
     * @param src (IN) The input source, whose universe & channel names to get
     * @param uniName (OUT) The name of the universe, if available
     * @param chName (OUT) The name of the channel, if available
     *
     * @return true if uniName & chName contain something, otherwise false
     */
    bool inputSourceNames(const QLCInputSource *src,
                          QString& uniName, QString& chName) const;
    bool inputSourceNames(QSharedPointer<QLCInputSource> const& src,
                          QString& uniName, QString& chName) const;

    /**
     * Get the default system input profile directory that contains installed
     * input profiles. The location varies greatly between platforms.
     *
     * @return System profile directory
     */
    static QDir systemProfileDirectory();

    /**
     * Get the user's own default input profile directory that is used to save
     * custom input profiles. The location varies greatly between platforms.
     *
     * @return User profile directory
     */
    static QDir userProfileDirectory();

private:
    /** List that contains all available profiles */
    QList <QLCInputProfile*> m_profiles;
    /** Profiles whose name another already had (profileForDevice() reads
     *  their Match), and the record of which file won (loadProfiles()). */
    QList <QLCInputProfile*> m_shadowedProfiles;
    QList <ShadowedProfile> m_shadowed;

    /** Operator-supplied names for output targets, keyed by address. */
    QMap<QString, QString> m_targetAliases;
    QList<ManualTarget> m_manualTargets;
    class PatchUndo *m_patchUndo;
    /** Keyed "plugin|lineName". */
    QMap<QString, QString> m_lineAliases;

    bool m_localProfilesLoaded;

    /*********************************************************************
     * Beats
     *********************************************************************/
public:
    enum BeatGeneratorType
    {
        Disabled,   //! No one is generating beats
        Internal,   //! MasterTimer is the beat generator
        Plugin,     //! A plugin is the beat generator
        Audio       //! An audio input device is the beat generator
    };

    void setBeatGeneratorType(BeatGeneratorType type);
    BeatGeneratorType beatGeneratorType() const;

    QString beatTypeToString(BeatGeneratorType type) const;
    BeatGeneratorType stringToBeatType(QString str);

    void setBpmNumber(int bpm);
    int bpmNumber() const;

    /** Tap tempo (MasterTimer::tap()): the tempo from the last few taps and
     *  the beat on this one. Ignored while the beat generator is Disabled.
     *  Returns the tempo, fractional. */
    double tapBeat();

    /** Audio input block latency in ms (captureSize / sampleRate) when the beat
     *  generator is Audio and a capture device is live; -1 otherwise. A measured
     *  floor for the auto-tap detection-latency correction. */
    int audioInputBlockMs() const;

protected slots:
    void slotMasterTimerBeat();
    void slotPluginBeat(quint32 universe, quint32 channel, uchar value, const QString &key);
    void slotProcessBeat();

signals:
    void beatGeneratorTypeChanged();
    void bpmNumberChanged(int bpmNumber);
    void beat();

private:
    BeatGeneratorType m_beatGeneratorType;
    int m_currentBPM;
    QElapsedTimer *m_beatTime;
    AudioCapture *m_inputCapture;

    /*********************************************************************
     * Network server
     *********************************************************************/
public:
    enum NetworkServerType
    {
        NativeServer,
        WebServer
    };

    void setNetworkServerType(NetworkServerType type);
    NetworkServerType networkServerType() const;

    QString networkServerTypeToString(NetworkServerType type) const;
    NetworkServerType stringToNetworkServerType(const QString &str) const;

    void setNetworkServerAutoStart(bool enable);
    bool networkServerAutoStart() const;

    void setNetworkServerName(QString name);
    QString networkServerName() const;

    void setNetworkServerPassword(QString password);
    QString networkServerPassword() const;

private:
    NetworkServerType m_networkServerType;
    bool m_networkServerAutoStart;
    QString m_networkServerName;
    QString m_networkServerPassword;

    /*********************************************************************
     * Defaults
     *********************************************************************/
public:
    /**
     * Load default settings for input/output mapper from QLC+ global settings
     */
    void loadDefaults();

    /**
     * Save default settings for input/output mapper into QLC+ global settings
     */
    void saveDefaults();

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /**
     * Load the input/output map contents from the given XML node.
     *
     * @param root An XML subtree containing the input/output map contents
     * @return true if the map was loaded successfully, otherwise false
     */
    bool loadXML(QXmlStreamReader &root);

    /**
     * Save the input/output map instance into an XML document, under the given
     * XML element (tag).
     *
     * @param doc The master XML document to save to.
     * @param wksp_root The workspace root element
     */
    bool saveXML(QXmlStreamWriter *doc) const;

};

/** @} */

#endif // INPUTOUTPUTMAP_H
