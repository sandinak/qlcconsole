/*
  Q Light Controller Plus - qlcconsole
  surfaceautopatch.h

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

#ifndef SURFACEAUTOPATCH_H
#define SURFACEAUTOPATCH_H

#include <QObject>
#include <QHash>
#include <QList>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <climits>
#include "qlcengine_export.h"
#include "controlmap.h"
#include "encoderbank.h"
#include "universe.h"

class Doc;
class QLCIOPlugin;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A known control surface is set up when it is plugged in (bench
 * 2026-11-27: "not found on plug-in", every board patched by hand).
 *
 * A MIDI or HID input line that appears and whose name fits a surface
 * profile (InputOutputMap::profileForDevice(): case aside, a trailing
 * "(Device)" and port words aside; of a board with several ports only the
 * one its profile names) is patched: its input with that profile, its
 * feedback to the same device's output, on the universe it last had on
 * this computer when that one is free, else the first free one (a new one
 * when none is). Its init follows (SurfaceSetup). A line whose name many
 * boxes share (the MaizeDMX's "USB2.0-MIDI") is never patched by itself:
 * askToUse() offers it.
 *
 * Nothing happens to a device a universe already has or waits for (the
 * show's own patch follows it), nor to one whose auto-patch was undone.
 * Off until the app turns it on (setEnabled()): a test's devices stay as
 * the test patches them.
 */
class QLC_ENGINE_EXPORT SurfaceAutoPatch final : public QObject
{
    Q_OBJECT

public:
    explicit SurfaceAutoPatch(Doc *doc, QObject *parent = nullptr);

    bool isEnabled() const { return m_enabled; }
    /** On: devices plugged in from now on are set up; with @p scanNow, the
     *  ones already here too. */
    void setEnabled(bool on, bool scanNow = true);

    /** How long after a device appears it is set up (ms): the show's own
     *  patch, or a person patching it, goes first. */
    void setDelay(int ms) { m_delayMs = ms; }

    /** Set up every known board that is here and no universe has. */
    void scanNow();

    /** A show from before a board's other port was known (the X-Touch's
     *  EXT, its MIDI DIN jacks: <MatchPort>) may have that port set up as a
     *  board of its own. Put right, once, on a load and a scan: what the
     *  show gave the other port as a board (the V-Pots' Encoder bank, a
     *  job on one of its controls) goes to the board's own port's universe
     *  when the show has it there, and the other port keeps its patch (its
     *  DIN jacks still work) but is no longer a board (no profile). Said in
     *  the Board Log and by otherPortMoved(). Returns what was done, in
     *  words (empty: nothing). */
    QString moveOtherPortsOff();

    /** Set up @p device of @p plugin now, as if it had just appeared
     *  (@p profile: this one; empty: the one its name fits). Returns the
     *  universe, or UINT_MAX when nothing was done (@p why says why). */
    quint32 setUp(QLCIOPlugin *plugin, const QString &device, const QString &profile = QString(),
                  QString *why = nullptr);

    /** Set up the game pad @p device (line @p line of @p plugin): its input
     *  patched (the pad's roles come from its HID profile, chosen by its
     *  USB ids; light bar and rumble go back on its own line), on the
     *  universe it had last on this computer when free, else the first
     *  free one. padPatched() says it. UINT_MAX: nothing done. */
    quint32 setUpPad(QLCIOPlugin *plugin, const QString &device, quint32 line);

    /** Undo the auto-patch of @p universe: its input and feedback let go,
     *  and its device is not set up by itself again on this computer
     *  until it is patched by hand. */
    bool undo(quint32 universe);

    /** A person's yes to askToUse(): the device is that board on this
     *  computer from now on, and is set up now. */
    quint32 useAs(QLCIOPlugin *plugin, const QString &device, const QString &profile);

    /** @p device was declined (an undo) on this computer. */
    static bool isDeclined(const QString &device);
    static void setDeclined(const QString &device, bool declined);

    /** A board plugged in that this computer has not set up before is not
     *  set up by itself while this is on: newBoard() asks first (board Q398
     *  A). Off by default (a test's devices stay as it patches them); the
     *  app turns it on. Boards seen before (seenHere()) are set up as ever. */
    void setAskForNewBoards(bool on) { m_askNew = on; }
    bool asksForNewBoards() const { return m_askNew; }
    /** This computer has had @p device set up (by itself, or patched by hand
     *  in some show) before. */
    static bool seenHere(const QString &device);
    /** Record that @p device was live here, with @p venue applied (empty:
     *  none). Any input device on a hardware line, a board or not. */
    static void markSeenHere(const QString &device, const QString &venue = QString());
    /** @p device goes where this computer goes: seen here with no venue
     *  applied, at two venues or more, or before venues were recorded. */
    static bool travelsHere(const QString &device);
    /** Whether @p device belongs here with @p venue applied: it travels with
     *  this computer, or it is the own board of that venue (only ever live
     *  here while it was applied). False for a device never seen here:
     *  another desk's. A device not expected is not missing when absent. */
    static bool expectedHere(const QString &device, const QString &venue);
    static bool expectedHere(const Doc *doc, const QString &device);
    /** A person said @p device is not used on this computer (the missing
     *  board's "Not Used on This Computer"): it is not expected here at any
     *  venue, so not missing when absent. Kept in this computer's settings,
     *  never the show; cleared by itself once it is live here again
     *  (markSeenHere()). */
    static bool notUsedHere(const QString &device);
    static void setNotUsedHere(const QString &device, bool notUsed);
    /** setNotUsedHere() for @p universe's unplugged board (its kept input),
     *  said to everything that warns of it (devicesChanged(), the desk's
     *  changed()). Returns the device's name; empty when the universe has
     *  no unplugged input. */
    QString setNotUsed(quint32 universe, bool notUsed);
    /** The device @p universe's input is kept for while it is unplugged
     *  (empty: live, or no input). */
    static QString awayDevice(const Doc *doc, quint32 universe);
    /** Days since @p device was last live here; -1 when not known (seen
     *  before this was kept, or never seen). */
    static int daysSinceLiveHere(const QString &device);
    /** A board not live here for this many days is not expected here any
     *  more: plugged in once, long ago, it is not this computer's board. */
    static constexpr int kQuietAfterDays = 30;
    /** Why @p device is not expected here, in words for its row ("Not used
     *  on this computer", "Not plugged in here for 41 days"); empty when it
     *  is expected, or was never here (another desk's). */
    static QString notExpectedReason(const QString &device, const QString &venue);
    /** The venue applied in @p doc (empty: none). */
    static QString venueOf(const Doc *doc);
    /** @p universe's input is kept for a device not expected here
     *  (expectedHere() false): another desk's, or another venue's own board.
     *  It is not warned about, and kept in the show, untouched. False for a
     *  live input, no input, or a device that is expected (that one is
     *  missing). */
    static bool belongsElsewhere(const Doc *doc, quint32 universe);
    /** The layouts that fit @p device, the default first (empty: none). */
    QStringList layoutsFor(const QString &device) const;

    /** The universes set up by this object this session (for undo). */
    QList<quint32> patchedUniverses() const { return m_patched.keys(); }

    /**
     * A recognised board already patched (it came back, the show loaded,
     * the app started): what is wrong with its universe is put right
     * (Branson, build 4910: U01 had the PMJ as input and its feedback on
     * "Network RTP Session 1", left by the APC40 patched there before).
     *  - its feedback, when it is none, or points at another known board,
     *    a network session or a port that is gone: the board's own output.
     *    A feedback set to another port that is here and is not a board is
     *    a choice and is left;
     *  - its profile, when it is none, not installed or another board's:
     *    the board's own;
     *  - then its init goes out.
     * Logged in the Board Log; repaired() says it (with Undo: undoRepair()).
     * @return what was repaired, in words (empty: nothing).
     */
    QString repair(quint32 universe);
    /** repair() for a game pad's universe: an input profile of a board's
     *  (a pad needs none) is cleared, a feedback patch on another board, a
     *  network session or a gone port is let go (its light bar and rumble
     *  go back on its own input line). */
    QString repairPad(quint32 universe);
    /** Undo the last repair() of @p universe (PatchUndo), and leave that
     *  universe's patch as it is on this computer from now on. */
    bool undoRepair(quint32 universe);

    /** @p universe's feedback, paired to @p output of its input's plugin
     *  (empty: let go); false when that is no such line. */
    bool setFeedback(quint32 universe, const QString &output);
    /** Choose @p profile for @p universe's board: it is patched again with
     *  it, and its init goes out. */
    bool setProfile(quint32 universe, const QString &profile);

    /** Why @p universe's board is USED by the show (words; empty: it holds
     *  only what its auto set-up gave it). Used means any of:
     *   - a Control Map trigger on one of its controls that its set-up did
     *     not place, or one it placed that a person has since changed
     *     (Assign to Control, a job given on the board map);
     *   - a desk role (GO, Back, STOP, Grand Master...) it holds that is not
     *     its layout's own default for that role;
     *   - the show's Encoder bank on it, other than its layout's preset;
     *   - a page set the show names for its model (not the default one).
     *  The patch, feedback and profile records do not count: they are what
     *  the auto set-up makes. Boards with a live input are asked too. */
    QStringList usedBy(quint32 universe) const;
    /** What @p universe holds, for the footer and the Connections lists. */
    enum BoardState
    {
        NoBoard,                    ///< no control surface here (or none kept)
        BoardPresent,               ///< plugged in
        BoardUnpluggedUsed,         ///< unplugged, the show uses it (usedBy()): worth a chip
        BoardUnpluggedDefaultOnly,  ///< unplugged, only its auto set-up: not worth one
        BoardElsewhere              ///< kept for a board not expected here
                                    ///< (belongsElsewhere()): another desk's or venue's, not missing
    };
    BoardState boardState(quint32 universe) const;
    /** Every universe whose board is in @p state (ascending). */
    QList<quint32> boardsIn(BoardState state) const;
    bool isUsed(quint32 universe) const { return !usedBy(universe).isEmpty(); }

    /** Take the unplugged board of @p universe out of the show: its kept
     *  input, feedback and profile records and what its set-up placed (jobs,
     *  Encoder bank). False: the board is plugged in, or nothing is kept
     *  there. boardRemoved() says it; undoRemove() puts all back. */
    bool removeFromShow(quint32 universe);
    bool undoRemove(quint32 universe);
    bool canUndoRemove(quint32 universe) const { return m_removed.contains(universe); }
    /** removeFromShow(), of a board that is plugged in too: its patch is let
     *  go as well, and it is not set up by itself again on this computer
     *  until it is set up by hand (setDeclined()). undoRemove() puts it all
     *  back, live. False: no board there, or the show is in Operate. */
    bool takeOut(quint32 universe);

    /** The board types that can be put in a show without the board: every
     *  MIDI profile with a drawing. */
    QStringList boardTypes() const;
    /** Put a board of type @p profile in the show, not plugged in: kept as
     *  an unplugged board's patch is, on a free universe, so it is drawn,
     *  its keys can be given jobs, and it is this one when a board of the
     *  type is plugged in (InputOutputMap::adoptSameBoards()). Returns the
     *  universe, or UINT_MAX (@p why says why). */
    quint32 addBoard(const QString &profile, QString *why = nullptr);

signals:
    /** @p universe's unplugged board (@p name, "APC40 mkII") was removed from the show. */
    void boardRemoved(quint32 universe, const QString &name);
    /** @p device was set up on @p universe with @p profile: "APC40 mkII
     *  ready on universe 5" (with Undo). */
    void autoPatched(quint32 universe, const QString &profile, const QString &device);
    /** @p universe's board (@p profile) had its patch put right: @p what
     *  ("feedback repaired to its own port"). */
    void repaired(quint32 universe, const QString &profile, const QString &what);
    /** moveOtherPortsOff() put an older show right: @p what in plain words. */
    void otherPortMoved(const QString &what);
    /** The game pad @p device was set up on @p universe: "DUALSHOCK 4
     *  ready as the pad" (with Undo: undo()). @p name: its short name. */
    void padPatched(quint32 universe, const QString &name, const QString &device);
    /** @p device is a board this computer has not seen: "Set up APC40 on this
     *  computer?" -- @p layouts fit it, @p defaultProfile first and
     *  preselected. The answer: setUp() (Set Up), nothing (Not Now: it asks
     *  again the next time it is plugged in), setDeclined(device, true)
     *  (Never for this board). */
    void newBoard(const QString &plugin, const QString &device, const QString &defaultProfile,
                  const QStringList &layouts);
    /** @p device may be the board of @p profile (a shared port name): ask. */
    void askToUse(const QString &plugin, const QString &device, const QString &profile);
    /** A device of @p plugin came or went (the Control surfaces list follows). */
    void devicesChanged();

private:
    void slotPluginChanged(const QString &pluginName);
    /** Every device live now (or @p universe's) is seen here at the venue applied. */
    void markLiveHere(quint32 universe = UINT_MAX);
    /** A venue renamed: the devices seen at it were seen at the new name. */
    void renameSeenVenue(const QString &from, const QString &to);
    /** Not Now (board Q398 A): a board gone from every port is asked about again when it comes back. */
    void forgetGoneAsks();
    /** @p universe's controller slot set: a pad set up by itself on
     *  another universe meanwhile is let go and the slot takes it. */
    void slotInputSlotChanged(quint32 universe);
    /** Set up @p device of @p plugin when it is a known board no universe
     *  has; what became of it goes in the ports' log (say()). @p arrived:
     *  it was just plugged in (else a scan: said only when it changed). */
    void consider(QLCIOPlugin *plugin, const QString &device, bool arrived = false);
    void say(const QString &device, const QString &what, bool arrived);
    bool known(QLCIOPlugin *plugin, const QString &device) const;
    quint32 freeUniverse(const QString &device);
    void snapshot();
    /** A board just set up on @p universe: its layout's default jobs
     *  (ControlMap::seedBoardJobs()) and its Encoder bank preset, when the
     *  show has none; kept for undo(), said in the Board Log. */
    void seedJobs(quint32 universe);
    /** A board the show had patched already (by hand, an older build, a
     *  show saved before its jobs existed): its default jobs when none of
     *  its controls has a job or a record of one (seedJobs()). */
    void seedIfNeverGiven(quint32 universe);
    /** The show gained a fixture group: strips a board holds empty (past
     *  the show's groups when it was set up) take it, on its first bank. */
    void fillEmptyStrips();
    /** A recognised MIDI board hears every MIDI channel: its profile's
     *  controls carry their channel (the APC40 mkII's on 1-9). A setting
     *  from before that listened on one only (bench 053: the APC40 mkII on
     *  channel 9 alone, every control dead) is put right, and said. */
    void hearEveryChannel(quint32 universe);
    /** The Board Log says what of the board's defaults did not land and why:
     *  this computer's GO, Back, STOP or Grand Master on another board, and
     *  its layout's setupNote(). */
    void noteWhatWaits(quint32 universe);

    Doc *m_doc;
    bool m_enabled = false;
    int m_delayMs = 400;
    QHash<QString, QSet<QString>> m_present;     ///< plugin -> its input lines
    QHash<quint32, QString> m_patched;           ///< universe -> device, this session
    QHash<quint32, QString> m_deskId;            ///< universe -> the board's desk identity at set-up (undo while unplugged)
    QHash<quint32, QString> m_padStandIns;       ///< universe -> pad set up by itself (setUpPad())
    bool m_settingUpPad = false;                 ///< our own setInputPatch() in progress
    QSet<QString> m_asked;                       ///< asked this session
    QSet<QString> m_askedNew;                    ///< newBoard() asked this session
    bool m_askNew = false;
    QHash<QString, QString> m_said;              ///< device -> what the ports' log last said of it
    QHash<quint32, QString> m_repairUndo;        ///< universe -> its repair's undo summary
    struct Removed
    {
        QList<Universe::OfflinePatch> patches;
        QList<ControlMap::PlacedRecord> placed;
        int bank = 0;
        bool hadEncoders = false;
        EncoderBank::Device encoders;
        QString encoderPreset;
        QString deskId;
        bool live = false;          ///< it was plugged in (takeOut())
        QString device;             ///< its port's name
        bool declined = false;      ///< Never for This Board, before
    };
    QHash<quint32, Removed> m_removed;           ///< removeFromShow(): what undoRemove() puts back
    QSet<quint32> m_seededEncoders;              ///< universes whose Encoder bank seedJobs() set
};

/** @} */

#endif
