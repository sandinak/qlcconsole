/*
  Q Light Controller Plus
  surfacesim_test.h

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

#ifndef SURFACESIM_TEST_H
#define SURFACESIM_TEST_H

#include <QObject>
#include <QTemporaryDir>

class Doc;
class IOPluginStub;

/* The surface simulator's own checks, and every input profile driven
   through it (docs/design/SURFACE_SIMULATOR.md): each profile's every
   control sent as the device sends it, through the plugin's decoder, the
   input patch and its flush, arriving where the app listens; each control
   with a lamp lit back as MIDI that addresses it. One row per profile
   file, so a new profile is tested by being added. */
class SurfaceSim_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** The simulated board's bytes are the plugin decoder's (note on,
     *  note off, CC, the PMJ's MIDI channel 9) and what goes back out is
     *  MidiPlugin's MIDI. */
    void theBoardSpeaksMidi();
    /** A script (and a capture) plays on the board as the person did it. */
    void aScriptPlaysAsThePersonDidIt();

    /** Every control of every profile reaches the app; every lamp lights. */
    void everyProfileControlReachesTheApp_data();
    void everyProfileControlReachesTheApp();

    /** Phase R: a board's state dump after a replug fires no ALL OFF. */
    void aStateDumpAfterAReplugFiresNoAllOff();
    /** Phase R: the same dump fires no desk STOP or GO (both dump shapes). */
    void aStateDumpFiresNoDeskRole();
    /** Phase R: the PMJ's Go held across a replug, resending, is no GO
     *  until a release then a press (desk GO and a show trigger). */
    void aKeyHeldAcrossAReplugGoesOnlyAfterARelease();
    /** The desk's STOP and GO lamps are the Control Map's (PMJ, APC). */
    void deskLampsAreTheControlMaps_data();
    void deskLampsAreTheControlMaps();
    /** Q314: the show's GO's lamp follows the desk's GO going live or off. */
    void theShowsGoLampFollowsTheDesk();
    /** Two identical boards are two universes: a key learned on the
     *  second is not the first's. */
    void twoIdenticalBoardsAreTwoControllers();

    /** Every built-in surface layout holds to its profile: each control
     *  placed exactly once, nothing overlapping, no channel the profile
     *  lacks, its roles on a control of the right kind. */
    void everyLayoutHoldsToItsProfile();
    void theBoardsAreDrawnToTheirMakersFigures();
    void thePmjIsShownByItsMakersNameAndKeepsItsProfile();
    /** GO is the PMJ's bottom-left key, Back the one over it (bench 5368). */
    void thePmjsGoIsItsBottomLeftKey();
    void theBoardsDrawWhatTheyPrint();
    /** The self-test catches a broken layout (a channel missing, one
     *  twice, an overlap, one the profile lacks, a role on nothing). */
    void theLayoutSelfTestCatchesABrokenOne();
    /** A fresh computer and an APC40 mk2: its default roles are this
     *  computer's (PLAY GOes the Run tab's list; RECORD, STOP ALL CLIPS
     *  and MASTER are Back, STOP and the Grand Master). */
    void aNewBoardSeedsItsDefaultRoles();
    /** A GO learned on another board wins: the default seeds the rest. */
    void aLearnedRoleWinsOverTheDefault();
    /** A default cleared stays cleared: a board is seeded once. */
    void aClearedDefaultStaysCleared();
    /** A default role is not seeded onto a control the open show already
     *  uses (the desk would block the show's trigger). */
    void aDefaultLeavesTheShowsTriggerAlone();
    /** The MaizeDMX Playback Controller: GO, Back, the Grand Master and
     *  STOP (X10) from its layout. */
    void theMaizeDmxSeedsItsDefaults();
    /** The APC64 in Session mode (its DAW port): PLAY GO, RECORD Back,
     *  STOP ALL CLIPS STOP, touch strip 8 the GM; pads on MIDI channel 7
     *  apart from the buttons on 1. */
    void theApc64SeedsItsDefaults();
    /** 053 surfaces on the bench: a board patched with no profile gets the
     *  one made for its device (a profile's Match) -- the init, the map and
     *  the roles follow; a chosen profile and an unknown name are left. */
    void aProfileIsChosenByTheDevice();
    /** The APC mini mk2 is a drawn surface with the APC40's default roles. */
    void theApcMiniMk2SeedsItsDefaults();
    /** Bench 9.8: a board set up by itself (plug-in) has its lamps sent
     *  right after, not on the first press: the APC mini mk2, APC40 mkII
     *  and APC64. */
    void aBoardSetUpByItselfIsLitWithoutAPress_data();
    void aBoardSetUpByItselfIsLitWithoutAPress();
    /** Bench 9.2: a board's unplugged chip is for boards the show uses. */
    void anUnpluggedBoardIsUsedOnlyWhenTheShowGaveItSomething();
    void aBoardNewToThisComputerAsksBeforeItIsSetUp();
    void anotherDesksBoardIsNotMissingHere();
    void aVenuesOwnBoardIsNotMissingAtAnotherVenue();
    void aBoardIsKnownByItsUsbIdUnderAnotherPortName();
    void anyDevicePatchedHereIsSeenHere();
    void aBoardNotUsedHereIsNotMissing();
    void aBoardGoneForAMonthIsNotMissing();
    void notNowAsksAgainAndNeverNeverDoes();
    void removingAnUnpluggedBoardFromTheShowIsUndoable();
    /** The Akai LPD8 and LPD8 mk2, patched by their port names alone:
     *  Pad 4 GO, Pad 3 Back, K1 the Grand Master; STOP is Pad 8 with Pad 1
     *  (Shift) held, and Pad 8 alone is refused and said. */
    void theLpd8sSeedTheirDefaultsAndGuardTheStop_data();
    void theLpd8sSeedTheirDefaultsAndGuardTheStop();
    /** The LPD8 mk2's RGB pads ignore a note: its lamps go as one SysEx of
     *  all 8 pads, each in its job's colour, coalesced; its init paints
     *  them as the app has them. The original LPD8 is sent notes only. */
    void theLpd8Mk2PadsArePaintedBySysEx();
    void theNanoKontrol2IsFoundAndOffersItsRoles();
    /** A user's copy of a surface profile older than the built-in one (a
     *  legacy link) is not used, and the panel says so; a good copy is. */
    void anOlderCopyOfASurfaceProfileIsNotUsed();
    /** The board holding the core roles is gone when a new one comes
     *  online: the roles move, with a notice and an Undo. */
    void aGoneBoardHandsItsRolesToTheNewOne();
    /** The old board is still here: nothing moves; the new one is given a
     *  role only when the old lets go of it. */
    void aBoardSetsItselfUpWithAPinSet();
    void aBoardSetUpBeforeThePinStaysUnderIt();
    void aBoardThatIsHereKeepsItsRoles();
    /** A trigger learned on another board does not light a lamp on a drawn
     *  surface that has no such control (an APC pad blinking at 8,2). */
    void aLampForAControlTheBoardLacksIsNotSent();
    /** The MaizeDMX has two pages, each on its own X key. */
    void theMaizeDmxHasAPager();

    /* Setting up a controller (SurfaceSetup, the OpenDeck model in
       simopendeck.h): the device's own config, read and written over SysEx. */
    /** The PMJ's factory LEDs are read and found not under their buttons. */
    void theLampCheckReadsTheBoard();
    /** Align: a full backup first, then each lamp under its own button;
     *  Undo Align puts the factory order back (and keeps the aligned one). */
    /** A board that answers each question just in time holds the keys up only so long */
    void aSlowBoardIsNotWaitedForForever();
    void alignBacksUpAndUndoRestores();
    /** In Operate nothing is written unless the person confirmed. */
    void aWriteIsRefusedInOperate();
    /** A board that never answers: said, and nothing written. */
    void aSilentBoardIsSaidAndNotWritten();
    /** Identify: every lamp findable, flashed, paired by a press, the
     *  board put back and the pairing kept. */
    void identifyPairsLampsAndPutsTheBoardBack();
    /** The APC40 mkII's Ableton mode: sent when patched, on a replug, on a wake. */
    void theInitIsSentOnPatchReplugAndWake();
    /** Rescan says when the computer sees no new controller. */
    void aRescanThatFindsNothingSaysSo();
    /** While Identify listens, the board's keys do no job (no GO, no
     *  Back, no trigger); the desk's STOP still stops. */
    void identifyHoldsTheKeysJobs();
    /** While Identify flashes the board's lamps no other lamp writer
     *  reaches it; when it ends, the show's lamps are sent again. */
    void identifyHasTheLampsThenGivesThemBack();
    /** The APC64: its display taken and named on patch and replug, given
     *  back on exit; Session mode checked by a pad press. */
    void theApc64IsNamedAndItsModeChecked();

    /* The bench, 2026-11-27: every board patched by hand, nothing logged. */
    /** The boards' real port names (dink's CoreMIDI) find their profiles:
     *  case, a "(Device)" suffix, port words and a maker's name aside; of
     *  a board with several ports only its own one; the MaizeDMX's shared
     *  name is asked about, never matched. */
    void realPortNamesFindTheirProfiles();
    /** A known board plugged in is set up by itself: its input with its
     *  profile, its feedback to the same device, its init; the APC64's
     *  other three ports are left alone. Undo lets it go and it is not set
     *  up by itself again. */
    void aKnownBoardIsSetUpWhenPluggedIn();
    /** Every port that comes and goes, and why it was or was not set up, in
     *  any board's Board Log (bench 5368: the APC64, nothing said). */
    void aPortNotSetUpSaysWhyInAnyBoardsLog();
    /** The iCON P1-M (its four ports, only Port 1 its own) set up by
     *  itself: the desk's Play GO, Rewind Back, STOP + RECORD, the master the
     *  Grand Master; faders 1-8 the show's groups' levels; its V-Pots the
     *  Encoder bank. Its motors follow the show and the Grand Master, never
     *  while a hand is on them, and are sent the level when it lets go.
     *  Undo takes it all back. */
    void theIconP1mIsDrawnWithEightFadersAndItsRightHandSection();
    void everyP1mBindingIsAKeyTheBoardHas();
    void theIconP1mGrandMasterIsFader8OnlyWhileMasterIsLit();
    /** 2026-12-07 ("uniquely assigned, not just randomly"): a strip is a
     *  group master only when a person gives it one; set up, none is; the
     *  chip and the map's header say so, an empty strip's motor is parked
     *  at 0, BANK does not page groups, a group is on one strip at most and
     *  the master is the desk's always. */
    void theIconP1mStripsAreGroupMastersOnlyWhenGiven();
    void theIconP1mSetsItselfUpAndItsMotorsFollow();
    /** ... over a show that has its own job on fader 1 and its own Encoder
     *  bank: both left, and left by Undo. */
    void theIconP1mLeavesAShowsOwnJobsAlone();
    /** The Behringer X-Touch (MC mode): found by its "X-TOUCH" port and not
     *  mistaken for its siblings; drawn with nine faders at 452 x 301 mm;
     *  set up on plug-in with the P1-M's roles, Shift + STOP and a motor
     *  master with a touch sensor that picks up where the motor put it. */
    void theXTouchIsFoundByItsPortAndNotMistakenForItsSmallerSiblings();
    void theXTouchIsDrawnWithNineFadersAtItsPublishedSize();
    void theXTouchSetsItselfUpAndItsMotorsFollow();
    void theXTouchsMasterFaderPicksUpAndItsShiftLights();
    void anOlderShowsXTouchExtBoardIsMovedToInt();
    /** His show on dink (0.6.0): INT and EXT both patched with the X-Touch
     *  profile, and this computer's saved "yes, EXT is an X-Touch" from
     *  before EXT was known as the DIN port. After the load and a replug
     *  EXT is still no board: no profile, no "Found again", no listening. */
    void theXTouchsExtStaysNoBoardAfterAReplug();
    void anXTouchStillGoneIsToldToBePowerCycled();
    void anXTouchBackInTimeIsNotToldToBePowerCycled();
    /** The X-Touch's cable pulled (dink, 0.6.0): nothing is written to its
     *  port once the port is going (no "lights off" to a port CoreMIDI is
     *  taking away). */
    void theXTouchIsNotWrittenToAsItsPortGoes();
    /** Put back, the X-Touch is not spoken to first: nothing goes out until
     *  it asks to connect (its challenge, answered at once), then its
     *  refresh goes out paced, never all in one millisecond. */
    void aReturningXTouchWaitsToBeAskedThenIsSentPaced();
    /** One that never asks gets its refresh after a quiet moment. */
    void aReturningXTouchThatNeverAsksIsSentAfterAQuietMoment();
    /** X-Touch run modes (docs/design/XTOUCH_RUN_MODES.md): MIDI picks Cues,
     *  INPUTS the Timeline, the mode's key lit and the other dark, the
     *  assignment display says CU / TL; in Operate it takes SHIFT; with no
     *  Timeline open INPUTS is refused and MIDI stays lit. */
    void theXTouchsModeKeysPickTheRunModeAndLightIt();
    /** READ, TRIM and GROUP: free in every mode, learned as the hazard keys. */
    void theXTouchsAutomationRowTakesTheHazardKeys();
    void lightsNobodyHereUsesAreSentDark();
    void everyXTouchTransportKeyIsLitExactlyWhenItWouldAct();
    void theXTouchIsAskedAndAnsweredInMackieControl();
    /** Another app on the X-Touch (his ask 2026-12-23, Logic Pro): the
     *  board's connection query this app did not ask for is Logic
     *  connecting; Logic only running is not; its own query never is. Logic
     *  quits: everything sent to the board again, by itself. */
    void anotherAppTakingTheXTouchIsSeenAndUndone();
    void anUnknownAppOnTheXTouchIsSaidOnce();
    /** Back from a USB drop and silent, it is asked again until it speaks
     *  (2026-12-26). */
    void aSilentXTouchIsAskedAgainUntilItSpeaks();
    /** A quick first push of a layer's fader, reported before its touch, is
     *  taken: the motor put it there (2026-12-26, Washes in 0.0.1). */
    void aQuickPushOfALayersFaderIsTaken();
    /** The same for a group master's fader, also back from Show Tree mode
     *  (the video walk, 2027-01-02). */
    void aQuickPullOfAGroupMastersFaderIsTaken();
    /** Timeline mode is a DAW's transport: PLAY plays the Timeline (never
     *  GO; in Cues it is GO), a lone STOP stops it (no emergency stop),
     *  CYCLE loops, MARKER marks, NUDGE makes FF step a beat, the display
     *  counts bars and beats or shows the time (SMPTE/BEATS, lamps), CLICK
     *  flashes on the beat; back in Cues the display goes dark. */
    /** The lamp rule (2026-12-11), every drawn board: no job dark, a
     *  press that would fire live (the board's dim, or on), running engaged
     *  (bright, or its blink), a mode change followed, and on every lamp
     *  key lit == a press acts. */
    void everyBoardsKeysFollowTheLampRule_data();
    void everyBoardsKeysFollowTheLampRule();
    /** ... and on the X-Touch's and P1-M's own strip and transport keys,
     *  across Design / Operate, Cues / Timeline, playing, Shift held. */
    void aMixerBoardsKeysLightWhatAPressDoes_data();
    void aMixerBoardsKeysLightWhatAPressDoes();
    /** The X-Touch's values: on for live, the board's blink for engaged,
     *  dark without SHIFT in Operate; only changes sent, a resend all. */
    void theXTouchsKeysAreLitByWhatTheyDo();
    void theXTouchsTimelineTransportIsADawsAndCounts();
    /** Show Tree mode (XTOUCH_RUN_MODES.md phase 2, AUDIO): the strips are
     *  the selected cue's layers, ST on the display; the fader rides the
     *  layer (picked up, the motor sent its level), ENTER stores it into
     *  the cue, UNDO undoes, CANCEL lets it go, SOLO is the preview's Solo,
     *  SEL selects the layer's fixtures and opens it, the jog steps the
     *  selection (never GO), MUTE is the preview's Mute; the mode key
     *  switch drops a ride. In Operate the edits are refused, said. */
    void theXTouchsShowTreeModeRidesTheSelectedCuesLayers();
    void selectAndTheJogGoIntoAHalfTypedCommand();
    void theXTouchsFaderStaysWhereTheHandLeftIt();
    /** SURFACE_STATE_COLOURS.md §1-2 (approved 2026-12-16): each strip's
     *  state, one mapping for every board -- own (white, its level),
     *  tracked from an earlier cue (blue, "T <cue>"), ridden and not stored
     *  (green, level + "*"), spare (off, blank), the open layer's lower line
     *  inverted -- as the X-Touch's colour SysEx and the lower line's
     *  markers. ENTER on a tracked layer's ride sets it in this cue (an own
     *  layer with just its level; its colour keeps tracking, the earlier
     *  cue unchanged); SHIFT + ENTER writes it into the cue it tracks from.
     *  Fails on 9ca638306 (no strip state, no colour, a tracked ride stored
     *  into the earlier cue). */
    void theXTouchsStripsShowOwnTrackedAndChanged();
    /** The layout says what its display can show: "display": {"kind":
     *  "mcu", "colour": "xtouch"} on the X-Touch, plain "mcu" on the P1-M
     *  (text markers only, no colour SysEx). */
    void aLayerWithNothingToRideIsLitAndSaysWhy();
    void aReleasedLayerIsLitAndRidesInItsCue();
    void aCuesHitsAreYellowStripsAfterItsLayers();
    /** 0.7 review E4: a hit's level tried on its fader and not stored lets go
     *  with its cue (or the board's mode): ENTER in the next cue never writes it. */
    void aHitsTriedLevelLetsGoWithItsCue();
    /** The bench walk, 2027-01-02 (build 9036): a cue with
     *  fewer strips than the bank starts at shows its first bank, never blank;
     *  the chip counts the hits; a strip follows a stage that comes up late. */
    void aCueWithFewerStripsComesBackToItsFirstBank();
    void aStripFollowsALookThatComesUpLate();
    /** Muted, or quiet while another is soloed, a layer's fader keeps its place;
     *  heard again it is never read before its lights are back (0% under a lit layer). */
    void aMutedLayersFaderKeepsItsPlace();
    /** A muted hit's key says it is muted, not that it is on; a hit is named once. */
    void aMutedHitsKeySaysSo();
    void aHazardLayerIsRedAndSafeInDesign();
    void aCuesTargetMovesAreStripsAfterItsHits();
    void onlyAColourBoardIsSentStripColours();
    /** SURFACE_STATE_COLOURS.md §3 (approved 2026-12-16): the cursor keys
     *  go into the open layer and out with no keyboard or mouse -- ◀ / ▶
     *  open the previous / next layer, ▼ puts its lights on the faders (a
     *  fader a light, in the layer's order, LY on the display, the chip
     *  says where), a fader sets that light's level (pending, green, "*"),
     *  ◀ / ▶ select light to light (SEL lit, lower line inverted), ENTER
     *  keeps it as the light's exception in one step, ▲ goes back, another
     *  cue does too. Fails on 9ca638306 (the cursor keys did nothing). */
    void theXTouchsCursorKeysPutALayersLightsOnTheFaders();
    /** §3's attribute level: inside a layer of RGB lights ▼ puts its
     *  colour on the faders part by part (Red, Green, Blue, in that order;
     *  CO on the display); a fader mixes it (pending, green "*"), ENTER
     *  keeps it as one Colour look on the layer, ▲ ▲ goes back out. Fails
     *  on 36fc31e3 (▼ inside a layer did nothing). */
    void theXTouchMixesALayersColourOnItsFaders();
    /* Bench 12-21 (the owner's X-Touch on dink, board log 08:58:03 and
       09:02:23), replayed byte for byte: inside a layer of colour-only
       lights (no dimmer: T1-SW...) a light's fader did nothing and its motor
       put it back (RefineSession refused "No dimmer here"); in the colour,
       a hand resting on Green jumped Red and Blue (the faders showed the
       dimmed output, the mix started from the look's colour); ENTER with
       nothing to store logged "Store: " and lit nothing. Fails on 8cb1bc8e9. */
    void theRealXTouchStreamRidesAColourOnlyLightInsideALayer();
    /* 0.7 plan (owner 12-16, follow-up 12-17): Build mode's ▼ goes into the
       Workbench row selected when it is a Show Tree cue's layer, as Show
       Tree mode's does; a scene's row says why not. Fails on fd78ee8f
       (▼ in Build mode did nothing). */
    void theXTouchsBuildModeGoesIntoACuesLayer();
    /* Bench 12-18: MIDI TRACKS and INPUTS stayed dark though their lamps
       were sent before the key's release; a mode key's release sends the
       lamps again a moment later. Fails on 5c7d9517. */
    void theXTouchsModeLampsAreSentAgainAfterTheRelease();
    void theXTouchsUserKeyPutsTheSpeedMastersOnTheStrips();
    /* 0.7 spare-keys plan step 2: a game pad's sticks aim the light picked
       inside a layer on the X-Touch; A keeps, B lets go. */
    void aGamePadAimsTheLightPickedOnTheXTouch();
    /* Spare-keys plan step 2b (owner 12-18: the board's knobs as the
       fallback when there is no pad): inside a layer, the Position bank's
       V-Pots aim the light picked on the X-Touch (not the whole layer),
       and turned quickly they speed up. Fails on a54492f3f (they moved
       the whole layer, a degree a detent). */
    void theXTouchsVPotsAimThePickedLightWithoutAPad();
    void eachLightsVPotTurnsItsPositionColourOrBeam();
    void layersVPotTurnsTheWholeLayer();
    /* The owner 12-25 ("can we use that to show active settings per
       layer?"): in Show Tree mode each X-Touch strip's level meter is
       what its layer puts out now -- two bytes, D0 and strip << 4 | 0-13
       -- moving with the output while its fader holds still, sent again
       before the board lets it fall, the colour part with AUX up, nothing
       for a hazard's or a muted layer, never in the Board Log, never
       waiting for a frame being built; dark again back in Cues. */
    void aStripsMeterIsWhatItsLayerPutsOutNow();
    void undoWaitsForAnOpenWindow();
    void aHitsMeterLastsAsLongAsItsLights();
    void theHitFireHitTakesNextIsNamedOnItsStripAndTheDisplay();
    void outputsPutsTheEffectOnTheFadersAndTheJogSwapsIt();
    /* 0.7 plan §3 (owner 12-16: "effect should be settings in order"): ▼
       past a layer's lights (and colour) puts its effect's settings on the
       faders in the layer page's order (FX on the display); a fader picks
       up, then sets the setting in this cue; a list steps through its
       choices; a carried-in setting reads as tracked. Fails on f93db5b8
       (no Effect level). */
    void theXTouchPutsALayersEffectSettingsOnTheFaders();
    void theXTouchsShowTreeModeEditsInDesignOnly();
    void aRideLetGoOfIsSaidOnTheBoardAndInTheFooter();
    /* Bench NX2 (docs/design/VIRTUAL_DIMMER.md): fails on b06de9e4c, where
       a layer of colour-only lights parked its motor at 0 and rode nothing */
    void theXTouchRidesALayerOfColourOnlyLights();
    /** A.INST: Build mode, the Workbench's layers on the strips: a cue's
     *  layer rides, a scene's fader has no job ("--"), SEL selects the
     *  row, UNDO is Build's, SHIFT + F1 / F2 add a scene / an EFX (F1 / F2
     *  alone stay the console keys); Operate refuses. */
    void theXTouchsBuildModeIsTheWorkbenchsLayers();
    /** The jog in the Timeline moves the playhead (seek(), the app's own),
     *  a tenth of a second a click, faster the faster it turns (a burst of
     *  clicks held up behind the GUI keeps the hand's speed); SCRUB lit: a
     *  frame a click; SHIFT: zoom; the display follows; playing in Design
     *  the clicks are gathered into one seek; running in Operate or under
     *  timecode it does not move. */
    void theXTouchsJogMovesThePlayhead();
    void scrubIsLitWhenTheJogDoesSomething();
    /** Shift + STOP is the emergency stop in every mode, Design and Operate,
     *  with a MUTE's flash held and a strip's group half picked (the flash
     *  and its lamp go); a lone STOP never is. */
    /** A spin while the show plays keeps every click through a restart:
     *  the show not running yet and the screen reading the old place, the
     *  seek waits and lands at the clicks' sum. */
    void aJogSpinKeepsItsClicksWhileTheShowRestarts();
    void theXTouchsShiftStopIsTheStopInEveryMode_data();
    void theXTouchsShiftStopIsTheStopInEveryMode();
    void theXTouchsSoloSaysWhatItFlashes();
    void theXTouchsMuteTakesItsGroupToBlack();
    void theXTouchsF1FiresTheCuesHit();
    void theXTouchComesBackByItselfAfterAReplug();
    /** 0.7 review: it dropped off USB in Show Tree mode and came back in Cues,
     *  so its faders edited nothing until AUDIO TRACK was pressed. */
    void theXTouchComesBackInTheModeItWasIn();
    void theXTouchsTwoPortsComeBackInAnyOrder();
    void theXTouchsTwoPortsComeBackInAnyOrder_data();
    void theXTouchsStopPausesAndPlayResumesInOperate();
    /** Review 060a: STOP in Operate refuses under timecode, pauses through
     *  the pause hook, and never says "paused" while the show runs on. */
    void theBoardsStopNeverSaysPausedWhileTheShowRunsOn();
    /** Review 060a: STOP during a count-in in Operate cancels it. */
    void theBoardsStopCancelsACountInInOperate();
    void onlyAStripBoundToAGroupFollowsItsMaster();
    /** The board unplugged with MUTE and SEL held: the flash is let go of,
     *  the half-made pick dropped; the app changing mode drops a pick too. */
    void unpluggingTheXTouchLetsGoOfWhatItHeld();
    /** The P1-M's strips and transport (BoardTransport): BANK and CHANNEL
     *  page the groups (their jobs move) and the tracks, said on the chip
     *  and in the Board Log; SEL selects a group in Cues, lit; TRACK
     *  switches to the Timeline only with a Timeline open and, in Operate,
     *  only with Shift; there PLAY / STOP / FF / REW / RECORD / the jog
     *  play it (never the cue list; Shift+STOP still stops the show), the
     *  strips mute, solo, arm and select tracks, lit, and the fader is the
     *  track's level with its motor never fighting a hand. Closing the
     *  Timeline goes back to Cues, said. */
    void theIconP1mPagesItsStripsAndPlaysTheTimeline();
    /** Safety review F1, F7, amended by bench 9.11: after a stop in the
     *  Timeline mode one PLAY releases it, with no GO and no play. */
    void theP1mTimelineReleasesTheStopWithOnePlayOnly();
    /** F2: Operate, the Timeline running: STOP alone refused, PLAY / REW /
     *  FF take Shift; stopped or in Design one press. */
    void theP1mTimelineInOperateTakesShift();
    void aLostLatchReleaseDoesNotArmOperate();
    void aBindingOnTheOldP1mShiftAndTrackNotesMovesToLatchAndFlip();
    /** F3: the Timeline mode ends with its Timeline (another show, a new show). */
    void theP1mTimelineModeEndsWithItsTimeline();
    /** F4: a stuck touch lets the motor go; a touch-off always reaches the map. */
    void aStuckTouchLetsTheMotorGo();
    /** An older show whose strips the board gave its groups (BoardJob,
     *  BoardBank): loaded, the groups stay on their strips as the show's
     *  own jobs, no longer the board's to page or to Undo. */
    void anOldShowsStripGroupsStayAsItsOwnJobs();
    /** On the board itself (Design): SEL held + its V-Pot turned picks a
     *  group (the scribble strip shows it), the push gives it; SEL let go
     *  first changes nothing; in Operate the V-Pot is the Encoder bank's. */
    void selAndVPotGiveAStripItsGroupMaster();
    /** A group deleted: its strip goes empty ("--", motor at 0); a job a
     *  person gave the group off the strips stays. */
    void deletingAGroupEmptiesItsStrip();
    /** F8, amended 2026-12-07: in Cues BANK pages nothing (said); Shift + BANK steps the V-Pots' banks. */
    void bankKeysPageAndShiftBankStepsTheVPots();
    /** Minors: an owned key's Learn says why; the lights come back after a lamp test. */
    void theP1msOwnKeysSayWhyAndAreRelit();
    /** The P1-M's LOOP is the Timeline's CYCLE in its Timeline mode: a
     *  press toggles the Timeline's Cycle and its lamp follows; in Cues it
     *  is not the Timeline's. */
    void theP1mLoopKeyCyclesTheTimeline();
    /** Re-review R1: the Timeline's touch never drives a track fader to the group's level. */
    void aTouchInTheTimelineNeverDrivesTheGroupLevel();
    /** Re-review 6: STOP held a second stops a running Timeline in Operate. */
    void theP1mHoldsStopToStopARunningTimeline();
    /** Re-review 4: F6 Blackout held in Operate. */
    void theP1msF6BlackoutIsHeldInOperate();
    /** Re-review 2, 3: the placed record is the board's own; Cues never pages. */
    void theBoardRecordIsTheBoardsOwn();
    /** The Mackie Control scribble strip's message: 8 cells of 7 characters. */
    void theMcuScribbleStripSaysTheNames();
    /** The MaizeDMX ("USB2.0-MIDI Port 1"): asked about, not patched; a yes
     *  sets it up and is remembered. */
    void aSharedPortNameIsAskedAboutThenRemembered();
    void aBoardBackWithAStaleFeedbackIsRepaired();
    void aFeedbackChosenOnPurposeIsLeft();
    void aPadIsSetUpWhenItAppears();
    void aHandPatchedPadIsRepaired();
    void aPadSetUpByItselfYieldsToTheShowsSlot();
    void theRepairIsTheSameAsAHandRepatch();
    /** The FaderPort's Shift+Stop, all of it read within one frame, stops. */
    void theFaderPortsShiftStopInOneFrameStops();
    void theFaderPortsLastFaderValueReachesTheMaster();
    void theFaderPortsMotorFaderPicksUpWhereTheMotorPutIt();
    void theFaderPortsShiftLightsAndIsHeldAtOnce();
    void theFaderPortsFirstValueFarFromTheMasterWaits();
    void theFaderPortsMotorIsSentTheMasterAgainOnceItSettles();
    void aMotorSentToAClosedLineDoesNotPickUp();
    void theP1mMasterOffNeverJumpsTheGrandMaster();
    /** Bench 5414: a hand on the P1-M's master fader is never fought. Its
     *  touch is heard on note 111 (fader 8's) as on 112; a pause in a move
     *  sends nothing; with no touch heard a settle never sends the fader
     *  its own value back, nor does a late change signal; something else
     *  moving the master is sent once the hand is still. */
    void theP1mHandOnTheMasterIsNeverFought();
    /** Review B1: PLAY sits between STOP and RECORD. A PLAY while the chord
     *  is held, or just after the hand left it, releases nothing (and says
     *  to let go first); a PLAY after kChordReleaseMs releases. */
    void theP1mStopIsNotReleasedByAFingerOnPlay();
    /** Review S1, S3: the Grand Master's touch is the touch of the fader it
     *  is on (fader 1's when learned there, never the master's 112); a
     *  touch of fader 8 as group 8 with nothing moved sends no GM motor. */
    void theGrandMasterTouchIsItsOwnFaders();
    /** Review S2: a touch-off that never comes holds the GM motor only for
     *  the expiry; Send to Board Again with a hand on it sends no GM motor
     *  and says so in the Board Log. */
    void aLostGrandMasterTouchLetsTheMotorGo();
    void aRestingHandOnANoTouchMotorFaderNeverJumps();
    void onlyABoardThatAsksHasItsShiftLit();
    void theFaderPortsShiftLampNeverStaysLit();
    /** The Board Log: a fader's every step in, a lamp out, the init with
     *  where it went, timestamped and decoded with the control's name;
     *  the last 500 kept. */
    void theBoardLogSaysWhatTheBoardSentAndWasSent();
    /** The init goes once more after the port has settled. */
    void theInitGoesAgainOnceThePortHasSettled();
    /** The lamp test lights each lamp, then all, then gives them back;
     *  with no feedback line it says so. */
    void theLampTestLightsEveryLampThenGivesThemBack();
    /** A board named "APC64 DAW (APC64)" keeps this computer's roles
     *  across a restart (the identity is saved percent-encoded and read
     *  back raw), and a patch with no device on its line seeds no
     *  "midi:None". */
    void aBoardWithParenthesesKeepsItsRoles();

    /* Board Q373-Q375, Q374: no stop is on one control that can be hit by
       accident (docs/design/SURFACE_DEFAULTS.md, 2.1, 2.3, 2.4). */
    /** The APC mini mk2: Shift is a Shift (a bare one stops nothing and no
     *  single control stops); Shift + Scene 8 stops; a bare Scene 8 says
     *  so; after a stop Scene 1 alone does not release it, Shift + Scene 1
     *  does; a stop seeded on Shift by an earlier build moves to Scene 8. */
    void theApcMiniMk2StopNeedsShiftAndScene8();
    /** The iCON P1-M: no single control stops; STOP + RECORD stops, in
     *  either order; Shift + STOP no longer does; a bare STOP says how; in
     *  the Timeline's hold the chord lets go of the Timeline's stop. */
    void theP1mStopIsStopAndRecordTogether();
    void theP1mStopWithTheStopElsewhereKeepsItsTimelineAndChord();
    /** The APC64's touch strip 8, the Grand Master: a touch far from the
     *  lit dot changes nothing (down to 0 too), one near it follows, and
     *  the next touch picks up again; a sweep of where a touch starts. */
    void theApc64TouchStripPicksUpNearTheDot();
    /** The APC64's STOP ALL CLIPS is Shift + STOP ALL CLIPS. */
    void theApc64StopNeedsShift();
    /** Board Q391: the APC40 mkII's STOP ALL CLIPS is Shift + STOP ALL
     *  CLIPS, released with Shift + PLAY; no single control stops, a STOP
     *  learned on a pad needs Shift too, and Shift is never the STOP. */
    void theApc40StopNeedsShift();
    /** Board Q391: the MaizeDMX stops on X10 + X9 together, either first,
     *  and one GO releases it; X10 or X9 alone does not stop, X9 then X10
     *  is no switch to the Move page, a STOP learned on a lone key is refused. */
    void theMaizeStopIsX10AndX9Together();
    /** Code review of Q391: in Operate a show trigger on X9 fires nothing
     *  when X9 is half of the X10 + X9 stop, in either order; X9 alone still
     *  fires it (when let go). */
    void theMaizeChordKeysTriggerNothing();
    /** A lost release (no note-off) or a replugged board's dump never leaves
     *  X10 "down" for X9 to make a one-key stop of; both orders still stop. */
    void theMaizeChordForgetsALostRelease();
    /** X9 held into a chord when the board was pulled: after the replug the
     *  next X9 tap switches the page. */
    void theMaizeChordKeyPagesAfterAReplug();
    /** Second review of Q391: X10 held past the chord's 3 s, then X9 (and
     *  the other way round): no stop, no trigger on either key, and the
     *  footer says to press the two together. */
    void theMaizeSlowChordDoesNothingAndSaysSo();
    /** A chord key the stop took whose release was lost: its next tap is a
     *  tap, and fires its trigger once. */
    void theMaizeChordKeyLostReleaseStillFires();
    /** A PMJ with no role set (no overlay either): Seq + O stops, and the
     *  desk's review says the chord is always on. */
    void thePmjChordStopsWithNoRoleSet();

private:
    /** The first dimmer's pre-GM output level, frames driven by hand. */
    static int dimLevel(Doc *doc);

    Doc *m_doc = nullptr;
    IOPluginStub *m_stub = nullptr;
    QTemporaryDir m_settings;
    QTemporaryDir m_backups;
};

#endif
