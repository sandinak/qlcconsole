/*
  Q Light Controller Plus
  virtualbench_test.h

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

#ifndef VIRTUALBENCH_TEST_H
#define VIRTUALBENCH_TEST_H

#include <QObject>
#include <QStringList>
#include <QList>
#include <functional>

class QTemporaryDir;
class QTimer;
class QWidget;
class QLCIOPlugin;
class VirtualMidiBench;
class App;

/* The virtual bench (docs/dev/SURFACE_TESTS.md, "Through the real MIDI
   plugin"): his boards as CoreMIDI virtual ports with the names they
   report, found by the app's real MIDI plugin as it finds them on a USB
   cable, in the whole app (offscreen). Every byte the app sends a board is
   read where the board would read it. The stub-plugin tests passed while
   the real boards failed (2026-11-27): no auto-detect, no Ableton mode, the
   FaderPort's motor driving back, Shift+Stop doing nothing, lamps on the
   wrong port. macOS only. */
class VirtualBench_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    /** A port plugged in reaches the plugin by itself (CoreMIDI's
     *  notification): the run loop it needs, and whether it has one. */
    void aPlugReachesThePluginByItself();
    /** The plugin lists the bench's ports by the names his boards report,
     *  as hardware lines; the MaizeDMX's Port 2 as an output only. */
    void theBenchIsListedAsHisBoardsAre();

    /** The APC40 mkII plugged in: patched with its profile, its feedback
     *  its own port, Ableton mode sent to it (twice), a footer chip. */
    void theApc40IsSetUpWhenPluggedIn();
    /** A stale per-port setting (dink, build 5237): the APC40 mkII's input
     *  on MIDI channel 9 only. Set up, it hears every channel: a pad on
     *  channel 1 and a fader on channel 2 reach its universe. */
    void theApc40HearsEveryChannelOverAStaleSetting();
    /** A USB board CoreMIDI has seen before is plugged back as "offline"
     *  0 -> 1 -> 0, no add or remove: the plugin sees it go and come back,
     *  and it is set up again. */
    void aBoardMarkedOfflineGoesAndComesBack();
    /** Another program's bench port (evoms, 2026-12-04: a gate's bench
     *  "OpenDeck | PMJ_BLACK_1" made the installed app ask "Set up PMJ on
     *  this computer?" with nothing plugged in): CoreMIDI lists it, the
     *  plugin does not, and no board is set up or asked about. Made ours,
     *  it is the PMJ again (the filter, not an empty list). */
    void anotherProgramsBenchPortIsNotABoard();
    /** A port named after it appeared ("Port 1", then "APC40 mkII"): set
     *  up by the name it has now. */
    void aPortNamedLateIsSetUpByItsName();
    /** The APC64: its DAW port alone patched, the other three folded under
     *  it; its display taken and named on the DAW port only. */
    void theApc64UsesItsDawPortOnly();
    /** The MaizeDMX's shared port name: asked once ("is this a MaizeDMX?");
     *  Use It patches it and X7's lamp reaches its port. */
    void theMaizeIsAskedOnceThenLit();
    /** The MaizeDMX's GO key (note 14) is GO, its BACK key (note 13) Back
     *  (bench 053: they were swapped). */
    void theMaizeGoKeyIsGo();
    /** The PMJ Black 1 (OpenDeck's port name) beside an RTP session: set up
     *  by itself, its lamps on its own port, none on the session's. */
    void thePmjIsSetUpAndLitOnItsOwnPort();
    /** A port listed before the PMJ's goes (an APC40 unplugged): the PMJ's
     *  lamps stay on the PMJ, never on the port that moved into its place. */
    void aPortGoingKeepsThePmjLampsOnThePmj();
    /** The PMJ itself unplugged and plugged back (its power), the session
     *  listed after it: its feedback never becomes the session's line, and
     *  it is back on the PMJ when the PMJ is. */
    void thePmjsOwnReplugKeepsItsFeedback();
    /** His saved patch (2026-11-27): U01 input the PMJ, feedback the RTP
     *  session. When the PMJ appears its feedback is put on its own port
     *  (fix/053-board-repair; skipped before it). */
    void aPmjFeedbackOnTheRtpLineIsRepaired();

    /** The FaderPort 2: touch, move, let go -- the master follows, and the
     *  motor is sent the master (it stays); Shift+Stop is ALL OFF, Stop
     *  alone refused and said in the footer. */
    void theFaderPortMotorStaysAndShiftStopStops();
    /** dink's preferences (2026-11-27): STOP and the Grand Master already
     *  on the APC64. The FaderPort plugged in beside it. */
    void theFaderPortBesideAnApc64HoldingTheDesk();
    /** dink's desk as saved (build 5237: GO, Back, STOP and the GM on the
     *  FaderPort; the P1-M's waiting), the P1-M and the FaderPort both
     *  there when the app starts: Shift+Stop on the FaderPort stops. */
    void theFaderPortOnDinksDeskStops();
    /** The FaderPort patched twice (its universe, and U01 by Patch It):
     *  Shift+Stop still stops, its fader still moves the master. */
    void theFaderPortPatchedTwiceStillStops();
    /** The knob in both modes (CC 16 Mackie, CC 60 Studio One): it reaches
     *  the app and its Board Log names it. */
    void theFaderPortKnobInBothModes();

    /** The Akai LPD8 mk2 (its port "LPD8 mk2"): set up by itself, its
     *  pads painted by their one SysEx (and nothing else of SysEx), the
     *  lamp test lighting them through it, a footer chip. */
    void theLpd8Mk2IsSetUpAndPaintedWhenPluggedIn();
    /** Its pads and knob reach their jobs: Pad 4 GO, Pad 3 Back, Pad 8
     *  alone refused and said, Pad 1 + Pad 8 ALL OFF, K1 the master. */
    void theLpd8Mk2PadsReachTheirJobs();
    /** Saved and opened again: the same universe, profile and feedback,
     *  Pad 4 still GO; the show holds the patch, not the pads' colours,
     *  and nothing is set up twice. */
    void theLpd8Mk2SurvivesSaveAndReopen();
    /** The original LPD8 (port "LPD8"): set up as itself, never as the
     *  mk2; its lamps are notes on channel 1, never the mk2's SysEx. */
    void theOriginalLpd8LightsByNote();

    /** The iCON P1-M beside the FaderPort that holds the desk, in a show
     *  with no groups: the Board Log says what is not given and why (the
     *  desk's roles, no groups, the Master key and the SHIFT panel), PLAY
     *  says where GO is; a group made later goes on fader 1. */
    void theP1mSaysWhatWaitsAndTakesANewGroup();
    /** The P1-M patched by hand before (no jobs in the show): when it is
     *  found, its default jobs are given. */
    void theP1mPatchedBeforeGetsItsJobs();

    /** Unplugged: "not connected", greyed; plugged back: on its universe
     *  again, its init sent again. */
    void anUnpluggedBoardIsGreyAndComesBackWithItsInit();
    /** Bench R1.10 / X28: the X-Touch's two ports offline and back: its
     *  scribble strips reach it again (and the resend), its keys are heard. */
    void theXTouchComesBackLitAfterACableReplug();
    /** Bench 5 (5.2), board Q393 A: unplugged, its chip folds into the one
     *  grey "1 board unplugged: APC40" chip, and goes when its set-up is undone (the notice's
     *  Undo); undone while unplugged, set up again it is back on its own
     *  universe, not a fresh one. */
    void aBoardsChipGreysUnpluggedAndGoesOnUndo();
    void unpluggedBoardsFoldIntoOneChip();
    /** Bench 5237: a board's set-up undone lets go of the desk roles it
     *  seeded (only those), so the Desk chip never says "not patched" for it,
     *  and the cut-over notice's Undo undoes that set-up as well. */
    void undoingASetUpReleasesTheDeskRolesItSeeded();
    void aHandBoundRoleStaysWhenItsSetUpIsUndone();
    void theCutOverNoticesUndoUndoesTheSetUpToo();
    /** Review of the above: another board of the same model is never released,
     *  a later cut-over does not strand an earlier one, a locked desk or a
     *  stale notice leaves the set-up alone. */
    void undoingASetUpNeverReleasesAnotherBoardOfTheSameModel();
    void undoingACutOverBoardHandsBackWhatALaterCutOverLeft();
    void aLockedDeskOrAStaleNoticeLeavesTheSetUpAlone();
    /** A chain A -> B -> C of boards each taking STOP: undone in either order,
     *  it ends on A, never on a board whose set-up was undone. */
    void aChainOfCutOversUndoneBThenCEndsOnTheFirstBoard();
    void aChainOfCutOversUndoneCThenBEndsOnTheFirstBoard();
    /** Bench 5 (5.6): Connections ▸ Devices' pane lists a board plugged in
     *  after the pane was made (the PMJ), and a feedback chosen on another
     *  port of it (the RTP session) stays chosen, never back on the input's. */
    void thePaneListsANewBoardAndKeepsTheFeedbackChosen();
    /** Bench 5 (5.6): a port listed before the one picked goes after the
     *  list was filled: the pick still patches the port of its name. */
    void thePanePatchesThePortByItsName();
    /** Bench 5 (5.8): the FaderPort's input unpatched takes its feedback
     *  with it; its feedback row unpatches the feedback (not a DMX output);
     *  patched again, it has one feedback, never a stale second. */
    void aBoardUnpatchedLeavesNoFeedbackAndPatchedAgainHasOne();
    void theFaderPortUnpatchedAndRepatchedKeepsOneChip();
    /** Bench 5: a board patched by hand, plugged in, is never said "not
     *  connected" in the Control surfaces list. */
    void aBoardPatchedByHandIsConnectedInTheList();
    /** The PMJ and the APC40 together: the PMJ's Back lights, and nothing
     *  of it reaches the APC40. */
    void twoBoardsEachGetOnlyTheirOwnLamps();

    /* Bench walks (owner rule 2026-12-20: no bench step reaches the owner
       until it has been walked here first, in the build he will get). The X-Touch
       through the real MIDI plugin, the whole app; each walk states its
       start, presses the keys as the step says, checks what the board and
       the app show, and saves a picture of each screen the step names
       (QLC_SHOT_DIR). Every difference is listed (a [Walk N] line) before
       the walk fails, not only the first. */
    /** Step 27: Show Tree mode, a cue picked: SEL on a layer's strip marks
     *  its lower line with ">" (no other strip's); SEL on another moves it;
     *  the Board Log says the lower line. */
    void walk27SelMarksTheSelectedStripsLowerLine();
    /** Step 28: Build mode, a cue docked in the Workbench: a fader moved
     *  (green, "*"), UNDO puts it back (white, no "*", "undone: the fader
     *  change"); UNDO again undoes the Workbench's last change. */
    void walk28UndoPutsTheFaderBackThenUndoesTheWorkbench();
    /** Step 29: Build mode: SEL on a cue row, SEL again goes into its layer
     *  (LY, its lights), ▲ comes back (BU); a scene row's SEL says its
     *  settings are in the Workbench and SEL again does not go in. */
    void walk29SelGoesIntoACueRowButNotASceneRow();
    /** Step 30: Cues mode, a strip with no group: MUTE, SOLO and its V-Pot
     *  each say how to give it one, in the footer and the Board Log. */
    void walk30AStripWithNoGroupSaysHowToGiveItOne();
    /** Step 31: the Surfaces board picture draws AUDIO TRACK's and AUDIO
     *  INST's jobs (Show, Build) on them, their printed names in the
     *  tooltips; in Operate the footer asks for SHIFT by the printed name. */
    void walk31TheModeKeysAreNamedAsTheirKeycaps();
    /** Step 32: MIDI TRACKS pressed and let go: its lamp blinks, the other
     *  mode keys are lit (INPUTS only when the show has a Timeline), and
     *  the lamps are sent again after the release; walked without a
     *  Timeline and with one. */
    void walk32TheModeLampsAreSentAgainAfterTheRelease();
    /** Steps 33-38: USER is Speed mode: the masters on the strips, rate,
     *  BPM, taps, follow, pause, Listen, and Operate's way in and out. */
    void walk33to38UserIsSpeedMode();


private:
    void chainOfCutOvers(bool bFirst);
    QLCIOPlugin *midi() const;
    quint32 universeOf(const QString &device) const;
    /** Empty when the footer shows at most one message, drawn over no chip. */
    QString footerProblem() const;
    void settle(int ms = 0);
    /** Skips the test when a real board of @p port's name is connected
     *  (the bench never talks to real hardware). */
    bool realBoard(const QString &port) const { return m_realPorts.contains(port); }

    QTemporaryDir *m_pluginDir = nullptr;
    VirtualMidiBench *m_bench = nullptr;
    QTimer *m_pump = nullptr;
    App *m_app = nullptr;
    int m_lockFd = -1;
    QStringList m_footerMessages;
    QStringList m_footerProblems;
    /** Ports on this computer before the bench plugged any: real devices,
     *  never set up by the app under test (declined in init()). */
    QStringList m_realPorts;
    /** Accepts any message box while it runs (a repatch's confirm). */
    QTimer *m_acceptBoxes = nullptr;
    void acceptBoxes(bool on);
    /** The Control surfaces rows of @p tree: name / detail. */
    QStringList surfaceRows(class ConnectionsTree &tree) const;

    /* The walks' helpers. */
    /** The show the walks play: dimmers, a cue of two layers, a collection
     *  of two scenes (made once; groups are made by each walk, as cleanup()
     *  deletes them). */
    void makeWalkShow();
    /** The X-Touch plugged in and set up: its INT port, its universe. */
    class VirtualMidiPort *plugWalkXTouch(quint32 *universe);
    bool waitUntil(const std::function<bool()> &ok, int ms);
    /** A key pressed and let go on @p port (note on, then off). */
    bool xtKey(class VirtualMidiPort *port, int note);
    /** One pass condition: logged as a [Walk] line, kept when it differs. */
    void walkCheck(const QString &step, bool ok, const QString &what, const QString &seen);
    /** A picture of @p w in QLC_SHOT_DIR as @p name.png (nothing without it). */
    void walkShot(const QString &name, QWidget *w);
    /** The Board Log open on @p universe, pictured as @p name, then closed. */
    void walkBoardLogShot(const QString &name, quint32 universe);
    /** Every footer message from @p from on, joined by " || ". */
    QString footerSince(int from) const;
    /** The Board Log's lines of @p universe logged at or after @p msecs. */
    QStringList boardLogSince(quint32 universe, qint64 msecs) const;
    QStringList m_walkDiffs;
    bool m_walkShowMade = false;
    QList<quint32> m_walkDimmers;
    quint32 m_walkCue = 0;
    quint32 m_walkList = 0;
    quint32 m_walkCollection = 0;
};

#endif
