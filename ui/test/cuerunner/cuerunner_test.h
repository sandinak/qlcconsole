/*
  Q Light Controller Plus
  cuerunner_test.h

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

#ifndef CUERUNNER_TEST_H
#define CUERUNNER_TEST_H

#include <QObject>
#include <QHash>

class Doc;

/* The cue runner (docs/design/SHOW_TREE_DESIGN.md §6B, P7): the Run tab's runner and
   the Cue Runner VC widget. Offscreen; the timer is stepped by hand and the
   universes read, never sent. */
class CueRunner_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theRunnerShowsTheListAndItsSubCues();
    /** Crew calls (docs/design/CREW_CALLS.md): the Run tab's Calls column
     *  names each cue's stations, and on the NEXT cue whether each stood by
     *  (✓ = standing by / no ack / no phone); hidden with no station. The
     *  missing ack never holds GO. */
    void theCallsColumnShowsWhoStoodBy();
    void theCallsColumnShots();
    /** The ready check on Run: one press asks, each person's button says how
     *  they stand, a click ticks them by hand, GO is never held */
    void theReadyCheckSaysWhoIsMissing();
    void theReadyCheckShots();
    void theRunTabShowsHitsThatOverride();
    void theHitStripShowsTheArmedHitsNarrowestFirst();
    void aHitArmedByAGoLeavesTheShowUnmodified();
    void goStaysPutWhenACueHasAHit();
    void theHitStripFiresInOperateOnly();
    void aRunsOnceHitPlaysAgainFromItsButton();
    void theHitStripStaysNarrowAndOffTheKeyboard();
    void aFlashHitPlaysWhilePressedAndLetsGo();
    void aFlashHitHeldLetsGoWhenTheStripRebuildsOrDesignComes();
    void anOnHitStaysOnThroughARebuildAndOnePressTurnsItOff();
    void anOnHitLetsGoWhenItsPlaceEndsOrItIsDeleted();
    void theStripsButtonsAreNotVcWidgetsAndAreNotSaved();
    void theHitStripShots();
    /** Teaching: each GO and Back is written in crew words, tracked layers named */
    void theTeachingLogSaysWhatEachGoDid();
    /** Not a Teaching show: no log pane, no lines kept, plain tooltips */
    void nothingShowsWhenTeachingIsOff();
    /** Teaching: terms on the Run tab's heads and buttons carry the glossary */
    void glossaryLinesOnTheRunTab();
    void goSubGoBackAndWhatChanges();
    // R1: readable at a glance; R3: the way back after a Stop, Back or blackout.
    void theGlanceSaysWhatIsOnStageAndOnStandby();
    void aLoopSaysWhichTimeRound();
    void theButtonsGoInOrderOfRisk();
    void theRunTabHasItsOwnStopAllAndBlackout();
    void aStopInOperateOffersTheCueBack();
    /** Fade and stop in Operate: the same offer Stop All makes */
    void fadeAndStopOffersTheCueBack();
    void aBackInOperateOffersTheCueItLeft();
    void aBlackoutSaysSoUntilItIsLetGo();
    void designHasNoRecoveryStrip();
    void stopAllInDesignSaysStoppedAndTheWayOut();
    // A curtain: where it is, and which press would move it.
    void aCurtainIsSaidHeldAndWarnedOf();
    /** Moved by a person: GO calls it, and Done on the Run tab says it is made */
    void aCurtainPulledByHandHasADoneButton();
    /** A hazard and a hand move in one cue: the Calls column names both, and
     *  Crew names the station with nothing typed */
    void aHandMoveAndAHazardInOneCueAreBothCalled();
    /** The cue on stage deleted: "held until GO", the next cue is NEXT. */
    void theCueOnStageDeletedIsSaidHeldUntilGo();
    /** The pad's role on the Run tab (0.4 Pad Run): Tools / Run / ARMED,
     *  a click switches it, and the tooltip carries the button map. */
    void thePadRoleShowsOnTheRunTab();
    void phoneGoIsSetOnTheRunTabBehindThePin();
    void phoneGoShots();
    /** UX shots: the Run tab armed, stopped and disarmed at 1024x640,
     *  1440x900 and 1920x1080 (QLC_SHOT_DIR; skipped without it). */
    void padFrameShots();
    /** Full -> Compact -> Full: no widget the old layout owned is read
     *  after it is deleted when PadRun / focus-call state changes (a
     *  use-after-free that only -O2 shows; the Release leg runs it). */
    void resizingRunnerSurvivesStateChanges();
    void theRunTabHasTheGroupMasters();
    void clickLoadsDoubleClickJumps();
    void operateDoubleClickOnlyLoads();
    void operateStopTakesTwoPresses();
    /** Rehearsal mode (REHEARSAL_MODE.md B): the chip says REHEARSAL, Stop
     *  takes one press, a click loads; plain Operate locks again; the
     *  Rehearse… button says why a list with no timing can't be rehearsed
     *  and rehearses one with timecode, ended from the same button */
    void rehearsalModeStopsOnceAndRehearsesTheList();
    void anOffHitStaysReadable();
    void theListFollowsTheCueOnStage();
    /** A rebuilt list (its rows deleted, new ones made) never centres on the
     *  gone row, even when a new row takes its memory (Windows crashed). */
    void aRebuiltListForgetsTheRowItFollowed();
    /** The band of the cue on stage and the outline of the next one are on
     *  the screen in every cell of their row, straight after a GO and a Back:
     *  the window's own pixels, nothing repainted for the look. */
    void thePlayingRowIsPaintedWhole();
    /** A long name takes the room of the Note and Timing columns, on the Run
     *  tab and on the Virtual Console. */
    void theNameColumnComesFirst();
    /** A cue loaded by its number, and the first cue as Operate starts, are
     *  brought into view with the cues after them. */
    void theNextCueIsBroughtIntoView();
    /** LOAD next / previous follow tonight's running order and pass over
     *  the songs left out. */
    void loadNextAndPreviousFollowTheRunningOrder();
    void aClickInDesignShowsTheCue();
    void aClickInOperateOnlyPicksTheCue();
    void aLetterNeverMovesThePick_data();
    void aLetterNeverMovesThePick();
    void aLetterNeverPicksAnotherList();
    void noKeyOnTheClosedBoxPicksAnotherList_data();
    void noKeyOnTheClosedBoxPicksAnotherList();
    void theWheelNeverPicksAnotherList();
    void aHeldSpaceIsOneGo();
    void aClickInOperatePicksShots();
    void runnersAndShowControlMirrorOneState();
    void aRunnerFollowsOneListOfAnyProduction();
    /** Q75: one list, no Current production drop-down */
    void oneListHasNothingToChoose();
    /** 0.4.5: the Run tab's list is the pad's GO's list, saved with the show. */
    void theRunTabsListIsThePadsAndIsSaved();
    void theBoxNamesTheOpenedShowsProduction();
    void liveDesignAndTimecode();
    void liveIsTheFootersGreen();
    /** GO in Blind, on the wire (docs/design/LIVE_BLIND.md): Operate's Blind
     *  view leaves GO live, Design's holds the rig while the list moves on;
     *  the BLIND chip says which. */
    void goInBlindOnTheWire();
    /** The mode and BLIND chips click as the top bar's buttons do. */
    void theModeAndBlindChipsAreButtons();
    void theNextCueAtATimecodeAndItsCountdown();
    /** Stopped, the list's timecode line says it waits for GO */
    void aStoppedListsTimecodeWaitsForGo();
    void theTimelineHandOffIsSaidUnderTheList();
    void spaceIsGoInTheRunTab();
    void theVcWidgetSavesLoadsAndCopies();
    void swapWidgetOnAPage();
    void vcActionsFromInputsAndKeys();
    void vcFeedbackFollowsTheCue();
    void vcResizeGrowsTheInfo();
    void vcHandlesSizeAndPersist();
    void vcPropertiesRoundTrip();
    void textColoursOnEveryLine();
    void screenshots();

    /* Resume after a crash (crash-resume-cue, CueResume). */
    /** Each GO, Back and Stop in Operate writes the record once; frames,
     *  Design and a show with no file write nothing. */
    void theLiveCueIsKeptOncePerCommand();
    /** Kill simulation: a fresh Doc after a crash offers the cue, in
     *  Operate only; Load as Standby LOADs it, plays nothing, GO goes on. */
    void afterACrashTheRunTabOffersTheCueAsStandby();
    /** Dismiss forgets it: the record goes, the next start offers nothing. */
    void dismissForgetsTheOffer();
    /** A clean close (another show, quit) leaves nothing to offer. */
    void aCleanCloseOffersNothing();
    /** A cue deleted since is said, never loaded -- not even the cue that
     *  has its number now. */
    void aDeletedCueIsSaidNotLoaded();
    /** A GO before Load as Standby takes the offer away. */
    void aGoOvertakesTheOffer();
    /** With QLC_SHOT_DIR: the Run tab before (no offer) and with it, at
     *  1024, 1280 and 1920 wide. */
    void resumeOfferShots();
    /** Q62: no main cue list -- GO and the rest grey, why, and Upgrade. */
    void noMainListGreysGoAndOffersUpgrade();

private:
    /** Production "Dance" (current) with "Song": cue 1 (A Half), cue 2
     *  (A Full, B Half) with sub-cues 2.1 (B Full) and 2.2 (A Half), cue 3;
     *  and production "Corporate" with "Keynote": one cue (B Full). Ids:
     *  song, c1, c2, c3, s1, s2, keynote. */
    QList<quint32> show();
    QHash<quint32, uchar> settle(int ticks = 10);
    /** A session of show() in Operate at cue @a gos (GOs from the top),
     *  its record in @a path for show file @a show, then a crash: the Doc
     *  goes without a clean close and a fresh one loads the same show. The
     *  show's XML. */
    void crashedSession(const QString &path, const QString &show, int gos);

    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
};

#endif
