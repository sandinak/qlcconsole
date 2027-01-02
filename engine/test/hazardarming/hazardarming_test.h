/*
  Q Light Controller Plus
  hazardarming_test.h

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

#ifndef HAZARDARMING_TEST_H
#define HAZARDARMING_TEST_H

#include <QObject>
#include <functional>
#include <QTemporaryDir>

class Doc;
class Chaser;
class Fixture;
class IOPluginStub;
class SimMidiDevice;

/* Hazard arming (board Q352 A, Q353 A): a Burst fires only under the
   spotter's Hold, a Running one once armed until their Kill; every press
   comes from a simulated PMJ Black 1, as the board sends it. */
class HazardArming_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Two kinds in the one dropdown; guessed; saved only when set by
     *  hand; 0.5.3's one-kind "Hazard" loads as the guessed kind. */
    void twoKindsGuessedSetAndLoaded();
    /** A Burst fires its cue only while the Hold is held; let go, it is
     *  safe the very next frame and stays cut for its cue (Spotter may
     *  resume off). The chip says READY, then the cut. */
    void aBurstFiresOnlyWhileHeld();
    /** Rehearse (board Q445; safety review of 6e55a0d51, should-fix 5):
     *  while the keeper is rehearsing nothing arms, a held Burst cue fires
     *  nothing and no spotter is called; it ends disarmed */
    void aRehearsalParksEveryHazard();
    /* Board Q402 A: the standby call, no tape-down, no time limit. */
    /** The call shows (chip, Run's text, the log) when the next cue fires
     *  a Burst; READY after a press; gone once its cue fires it. */
    void theNextCueFiringABurstIsCalled();
    /** A Hold down before the call is REFUSED: the GO skips the burst
     *  until it is let go and pressed again; then READY and it fires. */
    void aHoldDownBeforeTheCallIsRefused();
    /** Held through a GO into a cue that tracks it on: still out; the
     *  tracking cue reached with the Hold up: off, the span over. */
    void trackingAcrossCuesStillNeedsTheHold();
    /** "Spotter may resume" on the cue: a fresh press mid-cue fires it
     *  again (each logged); saved with the cue. */
    void spotterMayResumeLetsAFreshPressFireAgain();
    /** The output ended (a cue that sets it out, the emergency stop): the
     *  hold no longer matters, the next call starts it again. */
    void theOutputEndedStartsTheCycleAgain();
    /* The safety review of 52baf8993 (each fails there). */
    /** B1: a cue that sets the jet out and follows at once into one that
     *  fires it again, its grant not yet run: the next never inherits the
     *  span -- skipped, and the call after it REFUSED (the hold still down). */
    void aFollowAtOnceNeverCarriesTheSpan();
    /** S1: a let-go between a step and its grant grants nothing; a press
     *  after never fires it (Spotter may resume off), no "resumed". */
    void aLetGoBeforeTheGrantNeverFires();
    /** S2: a press counts for the cue it was called for: a jump to
     *  another cue that fires it skips it; a call moved by LOAD to a cue
     *  firing the same hazard keeps READY, one withdrawn then called again
     *  is REFUSED. */
    void aPressCountsForItsOwnCue();
    /** Board Q404: a plain Stop then GO keeps a READY spotter READY (the
     *  blast fires); Back to a cue that sets it out ends its span, and the
     *  hold still down is REFUSED at its call. */
    void stopThenGoAndBackCallAgain();
    /** S4: one Hold for two hazards: the jet in its span, the next cue
     *  calls the flame -- REFUSED, saying the Hold is in use for the jet. */
    void oneHoldForTwoHazardsSaysItIsInUse();
    /* Board Q403 A: a spotter per hazard, holding on their phone. */
    /** Two Burst hazards in one cue, each given its own spotter: each
     *  fires only under its own spotter's hold; this desk's Hazard hold
     *  readies neither, and each call names its own phone. */
    void aSpotterPerHazardNeedsEachOwnHold();
    /** One spotter's hold down before the call is REFUSED for their hazard
     *  alone; the other spotter readies and fires theirs. One spotter
     *  letting go mid-cue cuts only their hazard. */
    void aSpottersLetGoCutsOnlyTheirHazard();
    /** A phone gone quiet: the output's own thread closes its hazard once
     *  the lease runs out (main thread busy); a late heartbeat never
     *  revives it; let go, and the next down counts only after an up. */
    void aPhoneThatGoesQuietLetsGo();
    /** Saved with the show; another show has none; a change of spotters
     *  disarms and lets every phone go; at most kMaxSpotters. */
    void spottersAreSavedWithTheShow();
    /** Show Review: a Burst held from a spotter's phone needs no Hazard
     *  hold on this computer (no FIX-22 error for it); with no show PIN,
     *  a warning that anyone on the Wi-Fi could hold it. */
    void showReviewKnowsThePhoneHeldHazards();
    /* Hazard workflow H1 (board Q406-Q412): spotters are named people
       with ids, the Board operator one of them; each hazard has a list,
       and fires only while every one on it holds (arms). Each fails on
       the model before H1 (one spotter per hazard). */
    /** Q408/Q409: the Board operator alone on its list -- every show
     *  before H1 -- their Hazard hold is all it needs; a phone's hold
     *  neither readies nor blocks it. */
    void theBoardOperatorAloneIsEnough();
    /** Q408/Q409: the Board operator and spotters 1 and 3: all three must
     *  press after the call (spotter 2, not on it, counts for nothing);
     *  each phone sees its own READY; any one letting go cuts it. */
    void everySpotterOnTheListMustHold();
    /** A GO with one spotter of the list not holding skips the burst. */
    void aGoWithOneSpotterMissingSkips();
    /** Q411: a Running hazard armed by a phone spotter (and the Board
     *  operator's arm when on its list too); lost with the phone. */
    void aRunningHazardArmedByAPhoneSpotter();
    void aMustHoldHazardNeedsArmAndHold();
    void mustHoldIsSavedAndArmOnceStaysAsItWas();
    /** A list of its own for Rehearsal: only it counts there, Operate's
     *  everywhere else; the mode changing disarms, and a cue already up never
     *  comes on because fewer have to clear it now. */
    void rehearsalHasAListOfItsOwn();
    void theRehearsalListIsSavedOnlyWhenItDiffers();
    /** A show cut short before who spots its hazards: nobody does, and none
     *  fires until that is set again. A cut after it changes nothing. */
    void aCutShowsHazardsNeverFireOnTheBoardAlone();
    /** Show Review on Dry or Live and the lists per mode. */
    void showReviewSaysWhatIsOddAboutAMode();
    void armedOnlyOnceEverySpotterHasArmed();
    void spotterStatusFollowsTheKeeper();
    void spotterStatusRefusedAndArmed();
    void spotterStatusIsOnlyRead();
    void theStatusPadsShowTheirState();
    void aRefusedPadAlternatesAndAnArmedOneBlinks();
    void putTheSpottersOnTheBoard();
    void aLaunchpadTakesItsSpottersToo();
    void putTheSpottersSkipsTheHazardKeys();
    void presenceNeverRenewsALease();
    void thePhoneLapsesInTheKeeperItself();
    void theStatusJobIsOnlyOnColourPads();
    /** A rename keeps every assignment and every hold (no disarm). */
    void aRenameKeepsTheAssignment();
    /* Hazard workflow H3 (board Q407 C): per-show hazard TYPE rows. Each
       fails on the model before H3 (no rows). */
    /** The order: the unit's Behaves as, else its type's row, else the
     *  definition's default (the guess); a generic dimmer has no type; a
     *  row that is no hazard, a limit or clearance out of range, a stale
     *  copy are refused; a row taken away leaves its units hazards. */
    void aHazardTypeResolvesBetweenUnitAndDefinition();
    /** A row's Burst limit cuts sooner than the cue's, never later. */
    void aHazardTypeLimitOnlyShortensTheBurst();
    /** A Running type that needs an LSO never fires on the Board operator
     *  alone (Show Review errors); with the LSO on its list and both armed
     *  it fires; a row changed or taken away keeps the unit's list. */
    void aHazardTypeNeedsItsLso();
    /** Saved with the show (clearance in millimetres as typed, whatever
     *  the units); a show from before H3 has none; values that cannot be
     *  read are never taken as lower ones; a row that makes this build
     *  stricter keeps older builds out, one that only confirms does not. */
    void hazardTypesAreSavedWithTheShow();
    /* The safety review of the first H3 head (each fails there). */
    /** 3: a row that runs units guessed as Burst is warned in Show Review. */
    void aRowThatRunsBurstsIsWarned();
    /** 4: a row taken away keeps its unpatched units hazards too. */
    void aRowRemovedKeepsAnUnpatchedUnitAHazard();
    /** 5: a venue's house fixture switched away that only its type row
     *  makes a hazard keeps older builds out. */
    void anAwayHouseFixtureMadeAHazardByARowKeepsOlderBuildsOut();
    /* The re-review of 7e3d46b50 (each fails there). */
    /** 1-3: a venue's house fixture switched away counts as a unit of its
     *  type (Confirm refused, says its name); a row taken away pins it in
     *  the venue's own copy, so switched back it is still a Burst. */
    void anAwayHouseUnitIsPinnedAndCounted();
    /** 2: a Burst row taken away keeps a unit guessed Running a Burst. */
    void aRowRemovedNeverLetsABurstRun();
    /** 4: the LSO is on when any unit of the type is a strong laser. */
    void theLsoComesFromAnyUnit();
    void anUnclassedLaserIsDarkUntilArmed();
    /* The third review of 947ac54ae (each fails there). */
    /** 1: the away unit's pin is in the venues file: another Doc opening
     *  the show from disk, switched to that venue, finds it pinned. */
    void anAwayPinSurvivesReopening();
    /** 2: a house unit in the show pinned is pinned in its venue's stored
     *  copy too: switched away and back (as a practice ends), still pinned. */
    void aPinReachesTheVenuesStoredCopy();
    /** 4: an away unit's own laser label (in its venue's plot) asks the LSO. */
    void anAwayUnitsLaserLabelAsksTheLso();
    /** 5: a unit whose mode leaves its type's row stays what the row made it. */
    void aUnitThatLeavesItsTypeIsPinned();
    /** 6: an away fixture whose definition was missing is read again once
     *  the definition is there. */
    void anAwayFixtureIsReadAgainWhenItsDefinitionArrives();
    /* The fourth review of 42f0a9ffd (each fails there). */
    /** 1: two away units, both definitions missing then installed: both
     *  read again, both pinned in the venue's copy when their rows go. */
    void twoAwayUnitsAreBothReadAgainAndPinned();
    /** 2: a unit that leaves its row with the same kind keeps the row's LSO
     *  and Burst limit as its own (saved with the show). */
    void aUnitLeavingItsRowKeepsItsLsoAndLimit();
    /** 3: a venues file that cannot be written refuses the row's removal:
     *  the row stays, said why. */
    void anUnwritableVenuesFileRefusesTheRemoval();
    /** An old show's row moved onto its fixtures (Show Review FIX-29): each
     *  unit, here and at another venue, keeps its kind, limit, clearance
     *  and notes as its own, saved with it. Refused in Operate. */
    void anOldHazardTypeMovesOntoItsFixtures();
    /* The fifth review of a9b634f34 (each fails there). */
    /** 1: an away unit leaving its row keeps kind, limit and LSO in its
     *  venue copy, said by name (no reading freed under the pin). */
    void anAwayUnitKeepsEverythingInItsCopy();
    /** 2: a mode change with an unwritable venues file still pins the
     *  show's unit (its LSO), warns, and keeps the copy for the next save. */
    void aModeChangeStillPinsWhenTheVenuesFileIsReadOnly();
    /** 3: a stored copy is only ever tightened, never overwritten looser. */
    void aStoredCopyIsOnlyEverTightened();
    /** 4/5: the kept protections travel with the unit (its XML, a remap,
     *  a venue renumbering) and die with it (a new unit at its id has none;
     *  put back from its XML, as an undo does, it has them again). */
    void keptProtectionsTravelWithTheUnit();
    /** 6: clearing them logs the unit and what went, and is undone tighter. */
    void clearingKeptProtectionsIsLoggedAndUndone();
    /* The sixth review of b49edf978 (each fails there). */
    /** 1: a venues file that cannot be written is said (signal, hazard log,
     *  Show Review), leaves the show modified, and a new show clears it. */
    void anUnsavedVenuePinIsSaidAndKeepsTheShowModified();
    /** 2: every stored copy gets the row's whole protections, even when the
     *  show's own unit (set by hand) needed none. */
    void everyCopyGetsTheRowsProtections();
    /** 3: undoing Clear Kept Protections puts the venue copies' back too. */
    void undoingAClearRestoresTheVenueCopies();
    /* The 7th review of f9ee6cac1 (each fails there). */
    /** 3: each venue copy's own kept values come back with the undo of a
     *  Clear, and the log names what the copies had. */
    void undoingAClearRestoresEachCopysOwn();
    /** A unit's own limits set by hand (Fixture Properties ▸ Edit Limits…):
     *  they gate, disarm, reach the venue copies (a stricter copy kept) and
     *  are refused in Operate or out of range. */
    void aUnitsLimitsAreSetByHand();
    /** 4: a row change only the copies needed, with the venues file not
     *  writable, is refused. */
    void aCopiesOnlyPinThatCannotBeWrittenIsRefused();
    /** 5: Save As where the venues file cannot be written is said and owed. */
    void aSaveAsThatCannotWriteTheVenuesIsSaid();
    /** 8th review 1/5: a venue renamed between Clear and its undo still gets
     *  its own copy's values back (one write); a venue gone is said. */
    void undoingAClearFollowsAVenueRename();
    /* The 9th review of 632b52e9c (each fails there). */
    /** 1a: a rename before the Clear, and a new venue under the old name:
     *  each copy gets its own back. 1b: renamed Hall->Main before the
     *  Clear, Main->Hall after: no loop, Hall's own back, nothing "gone". */
    void undoingAClearIgnoresRenamesBeforeIt();
    /** 2/3: a show never saved owes its pins without a failed write; a new
     *  show zeroes held saves. */
    void aNeverSavedShowOwesWithoutAFailedWrite();
    /** Hazard workflow H2 (board Q410): a spotter's QR secret is tied to
     *  their id (a rename keeps it, a removal or a reissue kills it), is
     *  saved, is never the Board operator's, and a show from before H2
     *  gets one on load. */
    void aSpottersQrTokenIsTiedToTheId();
    /** H2: "Spotters use their phones" is refused without a PIN, and
     *  saved and loaded with the show. */
    void phonesNeedAPinAndAreSaved();
    /** Safety review S2, N1, N2: a show has an id of its own, saved; a copy
     *  (Student Handout, Collect, Save As) is written with its own id and
     *  tokens while the show keeps its own; Save As can renew them; a
     *  loaded token must be 32 hex digits and one spotter's alone. */
    void aCopyOfTheShowHasItsOwnIdentity();
    /** Independent review of H2: Save As takes the copy's identity only
     *  once the copy is written (adoptCopyIdentity(): exactly what was
     *  written); a show on phones whose id or token had to be made at the
     *  open owes it to the file (modified, QR unsaved); a plan is checked
     *  as it would be applied, with or without a PIN to come. */
    void aCopysIdentityIsTakenOnlyOnceWritten();
    /** Safety review S3, S4, N4: Show Review says when a replaced QR is not
     *  saved, when the QRs point outside the show network, and when web
     *  access has no address or failed. */
    void showReviewFollowsThePhoneNetworkAndAnUnsavedQr();
    /** A list changed: every hazard disarmed, a hold still down must be
     *  let go and pressed again. */
    void aReassignmentNeedsFreshPresses();
    /** An empty list, a spotter no longer in the show, the last spotter
     *  removed: never fires, the desk's Hazard hold neither; Show Review
     *  says so. */
    void anUnmappedHazardNeverFires();
    /** A show from before H1: one spotter per hazard becomes a spotter
     *  each and a list of one, "Hazard hold (this desk)" the Board
     *  operator; saved both ways, and what a build before H1 reads of a
     *  list of several never fires on its desk's Hazard hold. */
    void anOldShowMigrates();
    /* The safety review of ca6c766a5 (each fails there). */
    /** S5: names unique in any case: two old names that differ by case,
     *  and a person called "Board operator", each get their own name and
     *  keep their hazards; the same rules when typing. */
    void spotterNamesAreEachOnesOwn();
    /** S4: a plan edited from before another change is refused, a stale
     *  rename too; a fresh one applies. */
    void aStalePlanIsRefused();
    /** S3: a hazard removed and put back with its id (a venue switched
     *  away and back) still needs its spotters, never the desk alone. */
    void aRemovedHazardComesBackNeedingItsSpotters();
    /** S2: the input thread's Kill between a step reached (a phone held)
     *  and its queued grant: nothing opens. */
    void aKillBeforeAQueuedGrantGrantsNothing();
    /* The safety re-review of 43b0e8d27 (each fails there). */
    /** R1: the input thread's Kill BEFORE a step is reached (a phone still
     *  held, or a phone's arm on): the step's grant opens nothing, Burst or
     *  Running, until the main thread has let every phone go. */
    void aKillBeforeTheStepShutsEveryPhoneGate();
    /** R2: a venue's house hazard switched away keeps its list across a
     *  save and a reopen. */
    void aVenueHazardKeepsItsListAcrossASave();
    /* The safety re-review of 9c46d6b0d (each fails there or before). */
    /** F3: the R1 order for a phone-armed Running hazard alone (a hazer on
     *  [LSO]): 0 on the wire. */
    void aKillBeforeTheStepShutsAPhoneArm();
    /** F3: the R1 order for a list of two (a jet on [SL, SR], both held). */
    void aKillBeforeTheStepShutsAListOfTwo();
    /** F1: the gates are shut before the Kill is counted: a thread that
     *  sees the count finds every gate closed. */
    void aKillShutsTheGatesBeforeItIsCounted();
    /** F2/F3: a Kill only the input thread took (the slow path dropped it)
     *  is finished by the keeper: the chip says KILL PENDING meanwhile, and
     *  after a fresh standby the hazards fire again. */
    void anInputKillIsAlwaysFinished();
    /* The fourth review's nits. */
    /** N2: a Kill left pending (its finish lost) is finished when another
     *  show opens, never carried into it. */
    void anotherShowFinishesAPendingKill();
    /** N2: a list-of-two gate (FaderGate::also) is shut while a Kill is
     *  pending and open again once finished. */
    void aListGateHonoursTheKillCounters();
    /** N3: the input thread's Kill of a desk arm is logged as one line,
     *  saying what was armed. */
    void anInputKillOfTheDeskArmIsLoggedOnce();
    /* The safety review of 510df4ba3 (each fails there). */
    /** B1: after a let-go, a lapse or a change of spotters, the gate reads
     *  closed even to an output thread that read "held" just before. */
    void aLetGoNeverLeavesTheGateOpen();
    /** B2: a renewal that read the lease, then lost the race to its expiry
     *  on the output's thread, never opens the gate again: a lapse. */
    void aRenewalRacingExpiryNeverReopens();
    /** S2 / S4c / S4g: a change of spotters, or a hazard moved between two
     *  spotters that stay, keeps every hold that was down to be let go:
     *  a press arriving after it counts only after an up. */
    void aChangeOfSpottersWantsAFreshPress();
    /** S3: a spotter past the last hold (a show loaded with 16) never
     *  fires -- never on this desk's Hazard hold -- and Show Review errors. */
    void aSpotterPastTheLastNeverFires();
    /** Re-review R2: a show loaded with 17 spotters can be brought down
     *  (17 -> 16 accepted); only a change adding a spotter past 15 is
     *  refused. */
    void aShowWithTooManySpottersCanBeRepaired();
    /** S4b: Kill and the emergency stop with a phone holding: off at once,
     *  and the phone's next down counts only after an up. */
    void killAndStopWhileAPhoneHolds();
    /** S4d: a cue's Burst limit cuts a phone-held burst, also with the main
     *  thread busy. */
    void theBurstLimitCutsAPhoneHold();
    /** S4f: a phone-held burst tracked into the next cue still needs the
     *  hold; let go there, it is cut. */
    void aTrackedPhoneBurstStillNeedsItsHold();
    /** Kill, Stop ALL / Fade and stop and the emergency stop forget READY. */
    void killAndTheEmergencyStopForgetReady();
    /** A cue's sub-cue on Sub GO is called, readied and fired. */
    void aSubGoSubCueIsCalled();
    /** The footer's short words for READY, REFUSED and CUT. */
    void theFooterSaysEachStateShort();
    /* Board Q404 C. */
    /** B: a cue's Burst limit cuts the burst even with the Hold down (and
     *  Spotter may resume on); said in the chip, the hazard log and the
     *  Board Log; saved with the cue. */
    void theBurstLimitCutsEvenWhileHeld();
    /** B: a tracking span counts towards its first cue's limit. */
    void aTrackingSpanCountsTowardsTheLimit();
    /** A: FIX-25 flags a Burst that tracks past its cue, not one that ends there. */
    void showReviewFlagsABurstThatTracksOn();
    /* The safety re-review of a0aaec72a (each fails there). */
    /** N1: READY kept through a plain Stop, let go, down again with no
     *  call standing: the call back is REFUSED and the GO skips it. */
    void aPressKeptThroughAStopIsSpentByALetGo();
    /** N1: the same for a list never started whose call moved away. */
    void aPressForANeverStartedListIsSpentByALetGo();
    /** S-a: a let-go between a step's reads of the Hold grants nothing. */
    void aLetGoBetweenTheHoldReadsGrantsNothing();
    /** S-b: a step reached again while its grant is worked out keeps
     *  nothing of the reach before (each reach its own serial). */
    void aStepReachedAgainNeverInheritsTheOldAnswer();
    /** S-c: the Burst limit holds on the output's thread with the main
     *  thread's timer never running. */
    void theBurstLimitHoldsWithTheMainThreadBusy();
    /** The input thread's let-go is counted (HazardFastPath). */
    void theFastPathCountsALetGo();
    /* The scoped verify of 0a19df262 (each fails there). */
    /** N1: READY, let go while the call stands, then a plain Stop, then
     *  down with no call: the call back is REFUSED, the GO skips it. */
    void aLetGoBeforeAStopSpendsThePress();
    /** N1: a let-go only the input thread saw (a bounce the main thread's
     *  input coalesced) spends the press too. */
    void aLetGoOnlyTheFastPathSawSpendsThePress();
    /** A cue reached while not held skips the burst: the footer says
     *  "CO2 jet skipped — not held", and a hold after fires nothing. */
    void aCueReachedUnheldSkipsTheBurst();
    /** Armed, a Running hazard is on from its cue and stays on across
     *  cues; the Kill turns it off the same frame and disarms. */
    void armedRunningStaysOnUntilKill();
    void holdAtEndNeverHoldsAHazard();
    /** Reached unarmed: skipped; arming then fires nothing until the next
     *  GO whose cue sets it. */
    /** The Simple Desk at 0 on a hazard's channel: off the same frame,
     *  armed or not, and off after it lets go, until the next GO */
    void theSimpleDeskTurnsARunningHazardOff();
    void byHandARunningHazardIsNeverLeftUp();
    void byHandOffIsWhatItsDefinitionSays();
    void blindNeverFreezesAHazardOn();
    /** One set to Ignore Blackout goes off in Blind all the same */
    void blindTurnsOffAHazerThatIgnoresBlackout();
    void byHandOverItsCue();
    void byHandABurstNeedsItsHold();
    void theLockoutStopsEverything();
    void theSimpleDeskEndsABurst();
    void unarmedRunningWaitsForTheNextCue();
    /** The emergency stop, Stop ALL and another show opened disarm (a
     *  Hold still down counts only once let go of and pressed again). */
    void stopsAndOpeningDisarm();
    /** A hazard whose definition says 0 is not off is sent the value that is
     *  (docs/design/HAZARD_MARKS.md): disarmed, and by a cue that sets it out. */
    void offIsWhatItsDefinitionSays();
    /** The spotter's board unplugged: every hazard safe and disarmed. */
    void theSpottersDeviceLostDisarms();
    /** HazardRecord: the date, the show, the mode, the cue and who, in a
     *  file that is there once the app is gone; off the main thread. */
    void theRecordIsKeptInAFile();
    /** When a hazard was last sent today: only once a frame with it on went
     *  out; the cue that left it out after; there after a restart, gone the
     *  next day and for a unit patched somewhere else. */
    void lastSentTodayIsWhatWentOut();
    /** Never on GO's, Back's or a STOP's control, the show's GO or stop,
     *  nor a computer key; learned on a button of its own. */
    void theControlsAreRefusedOnGoAndTheKeyboard();
    /** Park still wins; an edit pick in Design never fires, armed or not. */
    void parkAndEditsNeverFire();
    /** Design (owner, 2026-12-24): a run fires no hazard, armed, held or
     *  not, and calls no spotter; the picture has what the cue sets, and
     *  Operate starts with nothing cleared. */
    void aRunInDesignFiresNothing();
    void backToDesignTakesItOut();
    /** hazardPicture() of a cue picked in Design. */
    void thePictureOfAPickedCue();
    /** Rehearsal: a hazard its cue sets, but nobody cleared, is Held. */
    void rehearsalShowsWhatWasHeld();
    /** An empty spotter list: nothing fires it, in any mode. */
    void nobodyOnItsListNeverFires();
    /** Into Operate, from Design or Rehearsal: disarmed, what is out off. */
    void intoOperateDisarms();
    /** Dry in Rehearsal by default (a Burst): the call, the press and the
     *  cue all run, the picture shows it, and nothing ever comes out. */
    void aDryRunFiresNothing();
    /** Dry to Live fires neither the cue that is up nor a press made for
     *  the dry run; the next cue under a new press does. */
    void liveNeverFiresTheCueThatIsUp();
    /** Live to Dry takes it off at once, by its cue or by hand */
    void dryTakesItOffAtOnce();
    /** Live is not cleared: nobody on the list, not armed, not held */
    void liveNeverSkipsASpotter();
    /** The switch goes with every change of mode; Rehearsal to Operate and
     *  back never lets the cue that is up out */
    void theSwitchGoesWithTheMode();
    /** What each hazard starts as is saved, read back, and is this show's;
     *  a word it cannot read is Dry */
    void startsAsIsSaved();
    /** FIRES FOR REAL and DRY RUN: when they are said, and in every chip */
    void dryAndLiveAreSaid();
    /** Another kind of hazard starts as that kind does, not mid-cue */
    void anotherKindNeverRelights();
    /** Show Review: an error when hazard cues have no Hold / Arm control;
     *  every hazard listed with its kind. */
    void showReviewSaysWhatIsMissing();
    void aKillOnABoardNotUsedHereRefusesArming();
    /** Every fire, skip, arm, kill and disarm is in the hazard log. */
    void everyEventIsLogged();

    /* The second review (each fails on 4975d59a5). */
    /** P1: a GO to a cue that sets the jet and the hazer out leaves them
     *  out, whatever the Simple Desk or a stray scene sends. */
    void aCueThatSetsItOutLeavesItOut();
    /** P2: armed at the cue's 50, nothing raises it (the Simple Desk, a
     *  scene); a later cue that sets it to 0 puts it at 0; every output
     *  change is logged. */
    void onlyTheCuesOwnValueGoesOut();
    /** P3: a laser given class 3B in Fixture Properties is held at once
     *  and listed. */
    void aLaserClassSetLaterIsHeldAtOnce();
    /** P4: a step no GO made (the chaser's own step: auto-follow, the
     *  editor's Test, a timecode) takes the burst back; a Hold pressed
     *  after never fires it. */
    void everyStepTakesTheBurstBack();
    /** 5: Hold and Arm are refused on a network input; Kill is not. */
    void holdAndArmAreRefusedOnTheNetwork();
    /** 6: sleep and wake disarm; after it the Hold needs a fresh press. */
    void sleepAndWakeDisarm();
    /** 7: the Hold let go and the Kill reach the output with the main
     *  thread blocked (sent from the plugin's own thread). */
    void releaseAndKillNeedNoMainThread();
    /** 8: a guessed hazard renamed stays a hazard until set by hand. */
    void aRenamedHazardStaysAHazard();
    /** 9: the Hold is learned from a press held about a second; a quick
     *  tap and a press never let go are refused. */
    void theHoldIsLearnedFromAPressHeld();
    /** 10: a GO in Blind grants nothing. */
    void aGoInBlindGrantsNothing();
    /** 12: the Hold is refused on Kill's control; hazard cues with no Kill
     *  are flagged in Show Review. */
    void theHoldIsRefusedOnTheKill();
    /** A programmer edit never drives a hazard, after a Design run too. */
    void aProgrammerEditNeverDrivesAHazard();

    /* The third review (each fails on bce438577 unless said). */
    /** N1: a plain chaser stepped by a VC button or a Test never fires a
     *  hazard; the footer says to fire it from Run. */
    void aVcOrTestStepNeverFires();
    /** N2: another Doc made and deleted never kills this show's fast path. */
    void aSecondDocNeverKillsTheFastPath();
    /** N3: the Hold refused on a network MIDI session. */
    void holdIsRefusedOverTheAir();
    /** Board Q402 (replacing N3's limit): a Hold kept down through its
     *  cue for longer than the old limit never times out. */
    void aHoldKeptThroughTheCueNeverTimesOut();
    /** N4: a show with a live hazard deleted with its timer running. */
    void teardownUnderLoad();
    /** N5: the same step said again (a crossfade ending) is no new step. */
    void aCrossfadeEndIsNoNewStep();
    /** N6: every step of a list that has a reach closes the grants. */
    void everyStepOfAReachedListClosesTheGrants();
    /** N7: a Running hazard follows its cue's fade; an effect on a hazard
     *  is noted in Show Review. */
    void aRunningHazardFollowsItsCuesFade();
    void anEffectOnAHazardIsNoted();
    /** N8: a live hazard's fire layer laid in place, never anew. */
    void aLiveHazardIsLaidInPlace();

    /* The fourth review */
    /** R1: a step from another route, on a list a GO started, fires nothing. */
    void aStepFromAnotherRouteNeverFires();
    /** R2: a start alone (the web's, the startup function's) never fires. */
    void aWebStartNeverFires();
    void aStartupFunctionNeverFires();
    /** The Run's own GO still fires, in Design and in Operate; and the
     *  list going on by itself after a held GO. */
    void aGoFiresInRehearsalAndOperateOnly();
    void anAutoFollowAfterAHeldGoStillFires();
    /** Blackout cuts one that fires, on a dimmer channel or any other */
    void blackoutCutsABurstOnAnyChannel_data();
    void blackoutCutsABurstOnAnyChannel();
    void blackoutCutsARunningHazardUntilTheNextGo();
    /** R4: an effect chase never closes the fire layers. */
    void anEffectChaseNeverClosesTheFireLayers();

    /* The fifth review */
    /** 1: a cue's sub-cues started alone (on a list a GO made the Run's)
     *  fire nothing; reached by the Run's GO, they fire. */
    void aSubCueStartedAloneNeverFires();
    void aSubCueTheRunBringsStillFires();
    void theCuesThatFireAHazardNameItsSubCues();
    /** 2: a step already being taken keeps its own (no) stamp. */
    void aStepInFlightKeepsItsOwnStamp();
    /** 3: a GO while Fade and stop fades keeps its stamp: its steps are
     *  a run's (skipped only for the Hold, then the next GO fires). */
    void aGoDuringFadeAndStopStillFires();
    /** Sixth review: a plain start then (the web's, a VC button's) restarts
     *  it unstamped: nothing fires. */
    void aStartDuringFadeAndStopNeverFires();

    /** A phone user's sheet: a spotter's cues in running order (on, stays
     *  on, off), how each comes and what else is in it; a station's calls;
     *  a skipped cue left out; the job kept with the show */
    void aPhoneUsersSheetListsTheirCues();
    /* A board or a game controller read on a thread of its own, the main
       thread busy: QLCIOPlugin::inputReadAtOnce(). */
    /** Kill pressed 100 ms into a 2 s stall: off at the output within
     *  300 ms, not when the stall ends; its copy, heard after, is no
     *  second Kill, and a fresh Arm then counts. */
    void aKillNeverWaitsForABusyMainThread();
    /** The Hold let go mid-stall: the same; the press it was read with, heard
     *  after the stall, holds nothing; a fresh press does. */
    void aLetGoNeverWaitsForABusyMainThread();
    /** At once only ever makes safe: a press of Hold or Arm holds and arms
     *  nothing, another line's or control's Kill is not ours. */
    void atOnceOnlyEverMakesSafe();
    /** The board unplugged with the Hold down, back on another line: off,
     *  its old line heard no more, its Kill at once again. */
    void aReplugKeepsTheKillAtOnce();
    /** Patches unpatched and patched again while a device thread sends
     *  values without a pause: none lands on a patch that has gone. */
    void aPatchGoesWhileItsDeviceSends();
    /** Many Kills read before the main thread gets to them queue one finish,
     *  and the next Kill after it is finished too. */
    void manyKillsQueueOneFinish();

private:
    /** @p control read by its device's thread at @p value (0..127), as the
     *  MIDI plugin says it: at once, then its copy queued to the main thread. */
    void readByDevice(const QString &control, uchar value);
    /** Runs @p onDevice on a device's thread @p at ms into a main thread
     *  stalled for @p stall ms, the output running on its own thread; how
     *  long until @p fixture was at 0 on it (-1: not while stalled). */
    qint64 darkDuringStall(const char *fixture, int at, int stall, const std::function<void()> &onDevice);
    static void seedCopy(class VenueCorrections *v, const QString &venue, Fixture *house);
    void setHold(quint32 cue, uint ms);
    quint32 jetSubCues();
    /** Cue @p cue sets group @p group to palette @p palette (by names) */
    bool setLevel(quint32 cue, const char *group, const char *palette);
    /** A GO, its step taken on another thread with the main thread's event
     *  loop held back (as a busy GUI does): @p ticks timer ticks there. */
    void goOffThread(int ticks);
    void fadeAndStopThenRestart(bool byGo);
    void tick(int n = 1);
    int at(const char *fixture);
    void go();
    /** The GO's check, a few frames on */
    void waitForCheck();
    Fixture *named(const char *name) const;
    bool bindRole(int role, const QString &control);
    /** A second Burst hazard, @p name at @p address, in a group of its own */
    Fixture *addBurst(const char *name, quint32 address);

    QTemporaryDir m_settings;
    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    SimMidiDevice *m_pmj = nullptr;
    Chaser *m_chaser = nullptr;
    quint32 m_c1 = 0, m_c2 = 0, m_c3 = 0, m_c4 = 0, m_c5 = 0, m_c6 = 0, m_list = 0;
    /** The Simple Desk's own fader on @p fixture's channel 0 at @p value */
    void deskPush(const char *fixture, uchar value);
    class Scene *strayScene(int value);
};

#endif
