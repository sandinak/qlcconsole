/*
  Q Light Controller Plus - Unit test
  surfacemap_test.h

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

#ifndef SURFACEMAP_TEST_H
#define SURFACEMAP_TEST_H

#include <QObject>
#include <QTemporaryDir>

class IOPluginStub;
class Doc;

/* The surface map (Connections ▸ Control surfaces, Q311), on simulated
   boards (engine/test/common/surfacesim): a press lights its own control,
   each control's job in its group, the lamps as last sent, a board with no
   layout falls back to the rows, the footer's chip opens its map. */
class SurfaceMap_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** A press on the APC40 lights that pad; a fader moved shows its value. */
    void aPressLightsItsOwnControl();
    /** The desk's roles, the show's jobs and the free controls, each in
     *  its group; a hit armed only in another cue is dimmer, its place in
     *  the tooltip. */
    void eachJobIsInItsGroup();
    /** "GO is PLAY ...": the board's fixed jobs said in one line; a role
     *  the computer lacks has Set Up…, which starts the desk's Learn. */
    void theFixedJobsAreSaidAndALackingOneIsSetUp();
    /** The PMJ's own jobs (its overlay's) are the board's, Go its GO. */
    void thePmjsOwnJobsAreTheBoards();
    /** A light shows what the app last sent it. */
    void aLampShowsWhatWasSent();
    /** A board with no layout: no drawing, one line, the rows stay. */
    void aBoardWithNoLayoutFallsBackToTheRows();
    /** The footer's chip per board opens its map. */
    void theFooterChipOpensItsMap();
    void twoBoardsOfOneNameOneUnpluggedIsGrey();
    void oneBoardOnTwoUniversesComesBackOnBoth();
    /** The X-Touch's INT and EXT both patched with its profile (his show on
     *  dink): one board in Boards and one chip, EXT's patch left as it is. */
    void theXTouchsExtPortIsNotASecondBoard();
    void aHitAssignedToTheXTouchsDropFiresInDesign();
    /** Marker, Nudge, Cycle and Drop are the cue's H1 to H4 from the start,
     *  while held; one with no hit is dark and plays nothing. */
    void theXTouchsHitKeysFireTheCuesHitsByNumber();
    /** The hit keys are in the board's default layout, on its drawing; a
     *  click gives one to another key, No job frees it, Undo and All Hit
     *  Keys Back to Default put them back; never on STOP's key or the Shift. */
    void aHitKeyIsChangedOnTheDrawing();
    /** With QLC_SHOT_DIR: each board's default layout, as the map draws it. */
    void defaultLayoutShots_data();
    void defaultLayoutShots();
    /** A tap of a Momentary key plays a Runs Once hit to its end; one that
     *  reaches a hazard stops the moment the key is let go of. */
    void aTappedHitThatRunsOncePlaysToItsEnd();
    void theUnpluggedChipKeepsTheFootersHeight();
    /** The FaderPort 2 is drawn: its fader, knob and transport keys, its
     *  jobs GO / Back / STOP / GM, and what is pressed lights. */
    void theFaderPort2IsDrawn();
    void aHeldKeyStaysLitUntilLetGo();
    /** Bench 2026-11-27: with the FaderPort patched and a show running, its
     *  footer chip is there at 1024x640 and 1440x900, and a click opens the map. */
    void theFaderPortChipIsInTheFooterAtSmallSizes();
    /** A bare Stop says "Shift+Stop stops" in the footer; Shift+Stop stops. */
    void aBareStopSaysShiftStopInTheFooter();
    void anXTouchsMuteAndSubGoSpeakInTheFooterAsOnDink();
    void theRunTabsGroupMastersShots();
    /** Board Q373, Q374: the APC mini mk2's bare Scene 8 and the P1-M's
     *  bare STOP stop nothing and the footer says how they do stop. */
    void aBareStopKeySaysHowItStopsOnTheMiniAndTheP1m();
    /** The map says each job, the Shift combos too; its header has the
     *  board's options: Set Up…, the Shift guards (the show's). */
    void theFaderPortMapSaysTheShiftCombosAndHasItsOptions();
    /** Board Q392: Stop needs Shift per board, in Connections ▸ Devices. */
    void stopNeedsShiftIsEachBoardsOwnInConnections();
    /** Board Q392: into Operate, a board whose STOP is one key says so in the footer. */
    void operateWarnsOfAStopThatIsOneKey();
    /** Bench 2026-11-27: a footer click never takes a Design show to Operate. */
    void aFooterClickNeverGoesLive();
    /** A surface chip has a controller glyph and says it opens the map. */
    void aSurfaceChipReadsAsABoard();
    /** A chip's click shows that board's map alone; Connections lists all. */
    void aChipOpensOnlyItsBoard();
    /** The MaizeDMX's LEDs are lights (their tooltip says so), its pager keys are on the map. */
    void theMaizeLedsAreLightsNotKnobs();
    /** The APC mini mk2 is drawn, and an older user copy of a profile is named in the setup row. */
    void theApcMiniMk2IsDrawnAndAnOlderCopyIsSaid();
    /** Each built-in board is drawn like the real one: the PMJ's Master, Go
     *  and Back left of the strips, its keys 3 across by 4 down, ten
     *  faders and four round encoders; the FaderPort's one long fader; the
     *  APC40's 8 x 5 clip grid and its eight device knobs; the APC64's 8 x 8
     *  pads between its touch strips; the LPD8s' two rows of pads (1-4 at
     *  the bottom) left of their two rows of round knobs. */
    void eachBoardIsDrawnLikeTheRealOne();
    /** The iCON P1-M's map: its mode in the header ("No group masters
     *  assigned: pick a strip" until a strip is given one; live), each strip control labelled with its job in that mode (the
     *  Timeline's tracks after TRACK), the other mode's in the tooltip; it
     *  fits beside Connections' list at 1024 px. */
    void theP1mMapSaysItsModeAndItsJobs();
    /** UX-36: no word on a P1-M control is cut at 1024, 1440 or 1920, in
     *  Cues or the Timeline. */
    void theP1mLabelsAreNeverCut();
    void theMiniPrintsItsSecondJobsUnderItsKeys();
    void putTheSpottersFromTheMap();
    void theApc64PrintsItsColumnOfSecondJobs();
    void noBoardPaintsAStubWithAStop();
    void theBoundStopReadsAsStopOnTheMiniAndTheApc64();
    /** Board Q391: the MaizeDMX's X10 reads as STOP in the stop colour, and
     *  says on it that X10 + X9 together stop, alone it does not. */
    void theMaizeStopKeySaysItsChord();
    void theP1mIsDrawnAsTheRealBoard();
    void theXTouchIsDrawnToScale();
    void aKeyWithAJobStandsOutFromOneWithout();
    void gameControllersAreDrawnWithNoneHere();
    /** A board's level meters on its drawing (the owner 12-25): in Show
     *  Tree mode each printed meter is lit as the board lights its own,
     *  strip by strip from what its layer puts out (BoardTransport::
     *  meterLevels()), never the red top LED; dark on a strip with
     *  nothing, and every meter dark again back in Cues. */
    void aBoardsMetersAreDrawnLitAsItsLayersPutOut();
    /** The control table: one row per control, the columns, a sort, the
     *  filter box, and a row and its control select each other. */
    void theControlTableAndTheDrawingSelectEachOther();
    /** A click on a control offers its jobs; GO, Back, STOP, GM and the
     *  page keys go to the desk and the pages; No job and Undo; the PIN in Operate. */
    void aClickGivesAControlAJob();
    /** Page ◀ and ▶ the map lets you choose: they step the pages, are kept
     *  for this computer, and the chip's page name picks a page. */
    void pagesHaveKeysTheMapChooses();
    /** Q355: the picker lists every board job (the N ones in submenus,
     *  the Shift+ ones said so), a fader job takes a fader, one job per
     *  control, and Undo puts a moved job back. */
    void theBoardJobsAreInThePicker();
    void showJobsAreGreyAndRefusedOnShiftAndChordKeys();
    /** A board with no Shift: Fade and stop and Clear are not given; one
     *  from a file is dark and its press refused, said. Blackout is given
     *  (Q369: the Blackout key guard's hold, not Shift). */
    void aBoardWithNoShiftHasNoShiftJobs();
    /** Board Q368: the Grand Master only on a fader, knob or encoder --
     *  never offered or given on a key; no shipped profile or layout puts
     *  it on one; this computer's on a button is dropped, said in the
     *  Board Log. */
    void theGrandMasterIsNeverOnAButton();
    /** Board Q368: a show whose Grand Master input is a button loads
     *  without it; the Board Log and the footer say why. */
    void aShowsGrandMasterOnAButtonIsDropped();
    /** Q368 review: a Grand Master the profile alone calls a button is not
     *  live, said once, and kept (forgotten only when the profile and the
     *  board's drawing agree). */
    void aGrandMasterOnAButtonByTheProfileAloneIsKept();
    /** Q369 review: a show with Blackout on a fader loads without it,
     *  said in the Board Log; on a pad it loads. */
    void aBlackoutOnAFaderIsDroppedAtLoad();
    /** Each board job fires from a press on the simulated APC40; the
     *  guarded ones refuse a single press and fire with Shift held. */
    void everyBoardJobFiresFromTheBoard();
    void aBlackoutTapHeardLateIsStillATap();
    /** Every board job is saved with the show and loads back the same. */
    void theBoardJobsRoundTripThroughTheShowFile();
    /** Review of Q355: a Flash never drives stage machinery, a one-shot, a
     *  switch or a hazard (a press is not a run). */
    void aFlashLeavesMachineryAlone();
    /** ... the emergency stop lets go of a Flash held through it. */
    void theEmergencyStopEndsAFlash();
    /** ... a Shift held as the board went away is not held when it is back. */
    void aShiftHeldAcrossAReplugIsNoShift();
    /** ... a guarded job on the Shift key itself never fires on its press. */
    /** Q369: an APC40 Blackout job held in the board's replug dump never
     *  arms or toggles Blackout, in Design or Operate; a fresh press does. */
    void aBlackoutJobInTheReplugDumpDoesNothing();
    void aGuardedJobOnTheShiftKeyNeverFires();
    /** ... a group's level fader picks up first (no jump on a brush or a
     *  replug's dump); giving the job keeps the group where it is. */
    void aGroupLevelFaderPicksUpFirst();
    /** ... the Effect size fader's job taken off: the effects as made. */
    void effectSizeComesBackWhenItsFaderGoes();
    /** With QLC_SHOT_DIR: the job picker (a key's, its submenu, a fader's)
     *  and the map with board jobs, at three sizes. */
    void jobPickerShots();
    /** Print Key Labels: a sheet at the real key sizes, one set per page,
     *  as a PDF; tape labels at 180 dpi for the 12, 18 and 24 mm tapes as
     *  PNGs and a PDF; sizes through the units setting. */
    void keyLabelsAtTheRealKeySizes();
    /** A board's name in Connections ▸ Control surfaces has its usability
     *  ratings as its tooltip; shots of it at three sizes. */
    void aBoardsNameShowsItsRatings();
    /** Print Key Labels…: the paper (Letter / A4), the label types the board's
     *  pads take (frosted: on top or clear ink; caps: also a full cover), the
     *  PDF made as chosen, none of it a length written in a unit. */
    void theKeyLabelsDialogOffersTheBoardsLabels();
    /** Print Key Labels…: the dialog at three window sizes, on the APC40 mkII
     *  (frosted pads) and the PMJ (caps); shots only (QLC_SHOT_DIR). */
    void keyLabelsDialogShots();
    /** A map never clips: under its smallest cell it asks for the width. */
    void theMapScrollsRatherThanClips();
    /** Bench 5414: a DAW running here that may drive the P1-M too turns
     *  its chip yellow and names the DAW on it; the full message is in its
     *  tooltip and the Board Log, and goes when the DAW quits. Shots at
     *  1024, 1440 and 1920, light and dark (QLC_SHOT_DIR). */
    void aDawRunningTurnsTheChipYellow();
    /** Bench 9.11 ("nothing in the screen buttons changed"): every key and
     *  touchscreen panel of the P1-M lights on its map when pressed, and a
     *  press the map has no control for is named over the drawing. */
    void everyP1mKeyLightsOnItsMap();
    /** Send to Board Again on the P1-M (no init): its lamps and the Grand
     *  Master's motor again, said in its tooltip and Board Log. */
    void sendToBoardAgainPutsTheP1mRight();
    /** The chip's ▾ (and a right-click): Map, Send to Board Again, Profile ▸
     *  (the one in use ticked; another re-patches and sends the init),
     *  Feedback ▸ (paired, Pair, None), Lamp Test, Board Log…, Set Up…. */
    void theChipMenuDoesWhatTheBoardNeeds();
    /** A fader moved on the map keeps its name ("Fader 1"); its value is
     *  its own small number. */
    void aMovedFaderKeepsItsName();
    void theOneChipNamesTheBoardNotItsPort();
    void aMissingBoardTheShowUsesTurnsTheChipRed();
    void anotherDesksBoardIsNamedQuietly();
    void theChipMenuListsEveryBoardAsASubmenu();
    void theBoardsTabListsEveryBoardFound();
    void theBoardsTabRendersEachKindOfRow();
    void theBoardsTabListsAnUnknownDeviceAndSetsItUp();
    /** Q417 refined 2026-12-04: pick a board on the left, its map (the footer chip's view) on the right. */
    void theBoardsTabPicksABoardAndShowsItsMap();
    /** Opened with no board, then one plugged in: its map and jobs show at once, not at the next opening. */
    void theBoardsTabShowsTheFirstBoardPluggedIn();
    /** A board the show has and this computer does not (his bench, build 5765): its row, said calmly, its patch and jobs, Patch It…. */
    void theBoardsTabListsEveryBoardTheShowHas();
    void aBoardKeptForItsConsoleKeysHasItsPage();
    /** 2026-12-07 ("the format shows the same board twice"): one tree, by section, each board once, no table. */
    void theBoardsTabListsEachBoardOnceBySection();
    /** His show: universes 2 and 79 on one port are one row, with a warning and Unpatch Universe 2 (undoable). */
    void theBoardsTabFoldsTwoUniversesOnOnePort();
    /** The same, plugged in: Unpatch takes the live patch off; Undo (and Edit ▸ Undo) puts it back. */
    void theBoardsTabUnpatchesASharedLivePort();
    /** The footer's "not connected" line opens the window on that board's row. */
    void theNotConnectedWarningOpensItsBoard();
    /** Triggers and Jobs and Board Options are tabs of Control ▸ Control Surfaces…; Connections keeps a pointer and the device rows. */
    void boardSetUpLivesInTheWindowAndConnectionsPointsToIt();
    /** The footer chip's click, the window's own Learn… and Connections' button all land in the one window. */
    void everyEntryPointOpensTheOneWindow();
    /** Add… puts a board in the show with none here: drawn, its keys given
     *  jobs by clicking them; saved with the show, and Remove takes it out. */
    void aBoardIsAddedWithoutOneHere();
    /** Jobs given to a board that is not here are its own when it is
     *  plugged in, and a press does them. */
    void jobsGivenToABoardNotHereWorkWhenItComes();
    /** Remove on a board that is plugged in: it is Connected, Not
     *  Configured; Undo has it back with its jobs. Never in Operate. */
    void aPluggedInBoardIsRemovedAndUndone();
    /** The Key List: one board's keys, searchable; a trigger whose scene was
     *  deleted is flagged there and on the key line, and Remove It takes it off. */
    void theKeyListIsOneBoardsAndFlagsWhatWasDeleted();
    /** Computer Keyboard: only its keys. */
    void theComputerKeyboardHasItsOwnPage();
    /** Options counts the jobs the drawing shows; keys that print the same are numbered. */
    void theOptionsCountTheJobsOnTheDrawing();
    /** Every page of the window, for review (QLC_SHOT_DIR). */
    void theWindowShots();
    void theNewBoardWindowHasThreeAnswers();
    void theChipStatesMenuTooltipAndWindowAreShot();
    /** Connections ▸ Control surfaces lists every plugged-in device before
     *  any patch: a known board (its other ports folded under it), an
     *  unknown one a click from its profile or "Not a Control Surface";
     *  unplugged, a board is greyed "not connected". */
    void everyPluggedInDeviceIsUnderControlSurfaces();
    /** The Board Log dialog shows the log and copies it as text. */
    void theBoardLogDialogCopiesTheLog();
    /** A plugged-in X-Touch's F-keys and view keys do other jobs than their
     *  printed names: the board offers label strips (its jobs, from its map),
     *  one window at a time; Not Now asks again, Don't Ask Again and Print
     *  Label Strips… do not; Print opens Print Key Labels on 12 mm strips.
     *  With QLC_SHOT_DIR, the strips as PNGs and a PDF. */
    void theXTouchOffersItsLabelStripsOnce();
    /** The nanoKONTROL2 plugged in: drawn, its GO and Back keys offer their strip, and Print Key
     *  Labels says which tape and which side of the keys; on tape one label a key is the keys with
     *  a job only. The MaizeDMX's rows are printed on request (its spacing not measured: said) and
     *  never offered. With QLC_SHOT_DIR, the board's map and the dialog. */
    void theNanoKontrol2AndTheMaizeDmxPrintTheirStrips();
    void theXTouchOffersNewStripsWhenAKeysJobChanges();
    /** A board pulled out while its Key Labels window is open: the window stays, and the boards are
     *  drawn again once it is shut. */
    void aBoardPulledAsItsKeyLabelsAreOpen();
    /** Print… straight to a P-touch (a stand-in): the rows of one tape, then the next tape asked for;
     *  one that isn't in is asked for again; every row that came out is kept as printed. */
    void thePTouchPrintsStripsATapeAtATime();
    /** With QLC_SHOT_DIR: the hub with each board's map at three sizes. */
    void shots();
    /** With QLC_SHOT_DIR: the Board Log, the board menu, Control surfaces
     *  with plugged-in devices and the footer's one message, at three sizes. */
    void boardShots();
    /** With QLC_SHOT_DIR: each board alone on a new show, as the website's
     *  board pages show it: the first board patched here, so its GO, Back,
     *  STOP and Grand Master are drawn on its keys, its strips given groups. */
    void siteBoardShots_data();
    void siteBoardShots();

private:
    void dropDoc();
    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    QTemporaryDir m_settings;
};

#endif
