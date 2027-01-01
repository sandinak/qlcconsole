/*
  Q Light Controller Plus - Unit test
  effectinstance_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef EFFECTINSTANCE_TEST_H
#define EFFECTINSTANCE_TEST_H

#include <QObject>
#include <QList>

class Doc;
class FixtureGroup;
class QLCPalette;

class EffectInstance_Test final : public QObject
{
    Q_OBJECT

private slots:
    void theStepTestPatternCountsNumbersAndNamesTheSteps();
    void theFixturesAScriptSeesFollowTheRig();
    void aWholeRigOfPixelsTicksQuickly();
    void theTextEffectSpellsOnAGrid();
    void crackleRestsPulsesUpAndFadesBack();
    /** Firelight's flame moved to lib/fire.js: its output is what the
     *  maths it had gave, number for number. */
    void firelightIsUnchangedOnTheSharedFlame();
    /** Fire Spread, the script: heads catch in proportion to their
     *  distance, dark before, flare then settle, all burning after the
     *  spread and still flickering, the same seed the same fire, a
     *  dimmer-only, a colour-only and a colour-wheel head. */
    void fireSpreadCatchesOutwardFromThePoint();
    /** Fire Spread on a rig: a dimmer at the Aim target and a pixel strip
     *  away from it, pixel by pixel, run on Loop: it never starts again. */
    void fireSpreadBurnsTheRigFromTheAimTarget();
    void fireSpreadMeasuresALightFromItsMiddle();
    void mirrorPairsFindTheHeadAcrossTheLine();
    void fireSpreadEdgeMatchesLeftAndRight();
    /** Fire Spread's Colours: Front and Behind with the effect's own
     *  Colour looks (blue, red) under it, to DMX: a reached par is blue,
     *  red once the backfill reaches it, flickering; a dimmer burns as
     *  Fire's; a colour-wheel mover dark until reached, then on its blue
     *  slot at full, then its red one flickering on its dimmer; no pan. */
    void fireSpreadFrontAndBehindTakesItsOwnColours();
    /** A Dimmer at 50% under Fire Spread puts an RGB par with no dimmer and
     *  a par's dimmer at half, in Fire and in Front and Behind; with the
     *  look's own Dimmer at 50% above it too, a quarter (each once). */
    void fireSpreadTakesItsOwnDimmer();
    /** The look's base values (what a dimmer effect scales) are kept from
     *  tick to tick, and worked out again the tick after a palette, the
     *  scene, or the look's palette list changes; never kept under an Aim */
    void baseValuesKeptUntilTheLookChanges();
    void everyAnswerKeyHasItsOwnPlace();
    /** Fire Spread's Intensity (board Q259) at 50 %: an RGB par with no
     *  dimmer at half its colour, a par's dimmer at half and its colour
     *  the fire's (once, not a quarter); never set, as at 100 %. In Fire and in
     *  Front and Behind. A setting of 0-100 %, 100 % to start. A look saved
     *  with the old 0-1 "intensity" at 0.5 loads as Intensity 50 % and
     *  plays as it. */
    void fireSpreadIntensityScalesTheFire();
    /** Spotlight Chase with no colour of its own on RGB and RGBW washes with
     *  no dimmer, a red cue under them: the hot spot is that red at the
     *  chase's level; green, blue and white stay 0 (to DMX). */
    void spotlightChaseBrightensTheColourUnderIt();
    /** A level on a forced-LTP RGB wash: the cue's value stays, and is
     *  kept when the cue and the chase stop (never run down to 0). */
    void aLevelLeavesAnLtpChannelItsValue();
    /** Spotlight Chase and a dimmer effect on one wash with no dimmer: the
     *  cue's red scaled by both, the same in either order. */
    void aLevelAndADimmerScaleTheCueInEitherOrder();
    /** A level stopped: the cue's colour at once; released over a fade: back
     *  up to it by the end. */
    void aLevelLetsGoWhenTheEffectStopsOrFadesOut();
    /** Color Chase's Peak dimmer on RGBW washes with no dimmer: the chase
     *  and the background at that level. */
    void colorChasePeakDimmerOnAWashWithNoDimmer();
    /** Rainbow at 50% on an RGBW wash with no dimmer: half, not a quarter. */
    void aWashWithNoDimmerFadesInAStraightLine();
    /** The matrix effects on a box of RGB and white pixel rows, eight boxes
     *  as one canvas, its RGB-only and white-only modes and a plain RGB
     *  matrix: each head told what it emits, every effect running through
     *  the host, its output in range and where it belongs. */
    void matrixEffectsRunOnBoxesAndTheirModes();
    /** The same effects frame by frame (as the host hands them their
     *  heads): moving, repeatable, in range, white pixels doing what the
     *  white setting says; and still frames that must not drift. */
    void matrixEffectsAreRepeatableAndKeepTheirWhites();
    /** Heads past the grid they claim: every matrix effect answers them. */
    void matrixEffectsTakeCellsOffTheGrid();
    /** The second set of matrix effects: the look's colours, speed scaling
     *  their time, the beat clock deciding where they are. */
    void matrixEffectsTakeTheLooksColoursAndKeepTime();
    /** Each box, staggered: the same picture in each box, each a set part
     *  of a cycle behind the last, in the order chosen. */
    void matrixEffectsStaggerBoxToBox();
    /** Matrix Veins: the veins rise (a pixel a set time), minus speed
     *  sinks them, Direction moves them down, left, right or on a slant,
     *  the far layer adds veins of its own, the haze fills behind them,
     *  and Pattern 0 is each effect's own (seeded by its palette). */
    void matrixVeinsRiseWithDepthAndHaze();
    void paletteStepsStepThroughEveryColour();
    void paletteStepsShowEachPaletteAsALayersColour();
    /** Matrix Image: a GIF kept in the show as a data URI, decoded once,
     *  played at its own pace or on the beat, fitted, filled or stretched,
     *  and through a look's save and load to DMX. */
    void matrixImagePlaysAGifKeptInTheShow();
    /** Every matrix effect in each scope on eight XL-450s, within budget. */
    void matrixEffectsKeepTimeOnEightBoxes();
    /** Not a check: frames of each new effect to look at, when asked. */
    void matrixEffectPreviews();
    /** A loose pixel box with no group is drawn on as its grid, not a
     *  strip of its heads. */
    void aLooseBoxIsItsOwnGrid();
    void init();
    void cleanup();

    /** An Effect look with no fixture/group targets must drive ZERO fixtures
     *  (safety: no run-on-the-whole-rig fallback). */
    void emptyLookDrivesNothing();

    /** Assigning a group targets exactly that group's fixtures. */
    void groupTargetDrivesItsFixtures();
    void effectsStartedApartAreOnTheSameBeat();
    void anEffectOnASpeedMasterCountsItsBeats();
    void ownSpeedScalesTheEffectsTime();
    /** Runs: Loop | Once | N times and At the end: Hold | Release, on any
     *  effect (EffectRuns): a looping script made to run once, or three
     *  times, then hold its last frame or let go. */
    void anyEffectRunsOnceOrNTimesThenHoldsOrReleases();
    /** A one-shot script told to loop (or repeat) starts each run afresh;
     *  left as it is, it runs once. */
    void aOneShotScriptCanLoop();
    /** Answers as numbers that say they are longer than they are, or start
     *  past their end, are not read. */
    void anAnswerLongerThanItIsIsNotRead();
    void anotherEffectPickedPlaysAtOnceDespiteARelease();

    /** Effect fades (0.4): the depth ramps 0 -> 1 over the fade in and
     *  1 -> 0 over the fade out; a release part way in goes from there. */
    void anEffectsDepthRampsInAndOut();
    void aReleaseMidFadeInFadesOutFromWhereItWas();
    /** A dimmer effect read off the universe frame by frame, fading in
     *  over what is under it and out to it. */
    void aDimmerEffectFadesInAndOutFrameByFrame();
    /** FadeFollow: the fades the scene starts and stops with (a cue's);
     *  none (0) plays as before, at full at once. */
    void anEffectFollowsItsScenesFades();
    void anEffectWithNoFadeTimesPlaysAsBefore();
    /** A later cue removing an effect that follows the cue's fades: each
     *  channel from where it is, over that cue's fade in where the level
     *  goes up (a held breath at its floor), its fade out where it goes
     *  down; Own Times and At Once keep theirs. */
    void aRemovedEffectGoesUpOnTheNextCuesFadeIn();
    /** Through the timer, as live: the stopped cue's elapsed() is 0 by the
     *  time its stop arrives; the next cue is still found (by start order),
     *  and a cue's layer comes before a hit on the same heads. */
    void aRemovedEffectFindsTheNextCueThroughTheTimer();
    void aRemovedEffectPrefersTheNextCuesLayerToAHit();
    void aRemovedEffectGoesDownOnTheNextCuesFadeOut();
    void aRemovedLoopFadesFromItsCurrentValue();
    void aRemovedEffectWithOwnTimesOrAtOnceKeepsThem();
    /** A scene held off stage (the Show Tree preview over a running list,
     *  ShowTreeController::runHeldOffStage): its effect draws nothing, and
     *  draws again, still running, once it is let go of. */
    void anEffectOfASceneHeldOffStageDrawsNothing();
    /** Two effects on one channel, one going and one coming. */
    void effectsPartWayInOrOutCompose();
    /** An answer with "mix" goes that far over what is under it: its dimmer
     *  is a level of its own (not a share of the look's), a colour leads its
     *  dimmer up, one dimmer for two heads goes as far as the further, and 0
     *  says nothing. */
    void anAnswerWithMixGoesThatFarOver();
    /** ...and with the levels of other effects on the same channel. */
    void anAnswerWithMixComposesWithLevels();
    /** One dimmer for many coloured cells, a ring on some: the rest give the
     *  light they did, with other effects above and below it too. */
    void aRingOnCellsWithOneDimmerKeepsTheLightOfTheRest();

    /** Assigning a single fixture targets only that fixture. */
    void singleFixtureTargetOnly();

    /** A multi-head fixture yields one cell PER HEAD (pixel addressing), not one
     *  cell for the whole fixture. */
    void multiHeadYieldsPerHeadCells();
    void oneGroupsCellsAreKeptNotLaidOutEveryTick();
    void groupsAreLaidAcrossTheStageWhereTheyStand();
    void oneGroupFollowsThePlotTheWayItIsSeen();
    void aStageGroupsLightsRunAsTheRigStands();
    void aBarsHeadsAreAlongItsLength();
    void aLanternIsBuiltOfItsLeds();
    void wledPortsRunAsWledDoes();
    void everyWledPortRuns();
    void aWledLookRunsOnTheDeviceAndThePortElsewhere();
    void aWledRunOnceThatReleasesLetsGoOfTheDevice();
    void aWledRunOnceThatHoldsFreezesItOnItsOwnApiOnly();
    void aWledRunThreeTimesEndsAfterThreeRunLengths();
    void aWledBesideOtherFixturesEndsItsRunWithThem();
    void startingTheLookAgainUnfreezesTheWled();
    void aLoopingWledLookIsNeverFrozen();
    void aWledsEffectSettingsAtRestAreSolid();
    void bothFiresAreOfferedAndEachComesBackAsItself();
    void anEffectArrivesByItsScenesTransition();
    void anEffectRunsOnUnpatchedFixturesToo();
    void aRainbowOnRgbwWithNoDimmerIsAHueNotWhite();
    void aRainbowWithALookColourSweepsThatColour();
    void deletingAPlayingSceneWithTheOnlyEffectDoesNotHang();
    void effectsOnOneChannelLayerAsADeskDoes();
    void aMovementEffectMovesRoundWhereTheLookPoints();
    void aDimmerInTheHeadBreathesAndTheWheelHoldsItsColour();
    /** Rainbow (declared for RGB) runs on a CMY mover: cyan = 255 - red
     *  and so on, the fine channels left alone; an RGB par beside it is
     *  written exactly as before. */
    void aRainbowMixesOnCmy();
    /** On a mover with a colour wheel only, each colour goes to the slot
     *  nearest it, written whole, and the slot changes as the colour
     *  crosses to the next. */
    void aRainbowStepsAWheelToTheNearestSlot();
    /** The Ayrton Rivale Profile's own definition (CMY and a wheel):
     *  Rainbow runs on it, mixed on CMY, the wheel left where it is. */
    void aRainbowRunsOnTheRivaleProfile();
    void aSharedDimmerTakesItsBrightestHead();
    /** A follow-spot with Fade Near Limit takes a head's dimmer down when its
     *  target is out of that head's reach, and leaves the dimmer to the scene
     *  when it is comfortably within it. */
    void followSpotFadesAHeadThatCannotReach();
    void followSpotFadesAHeadThatCannotSeeTheSubject();
    void aScriptIsToldWhatIsInTheWay();
    /** A two-arm fixture's arms are each their own cell for an aim: the
     *  scene target's pan and an aimX/aimY intent are solved from each arm's
     *  own origin and written to that arm's own pan, not to both. */
    void eachArmAimsFromWhereItIs();
    /** Size On Subject zooms a head so its beam is that wide where it lands,
     *  whatever the throw, within the lens's range. */
    void followSpotZoomsToHoldSizeOnSubject();
    /** Framing sizes the beam from the followed Person's Height (head &
     *  shoulders, waist up, full body), each head from its own throw and
     *  lens, and the aim keeps the beam's top just over the head -- at a
     *  near and a far throw. */
    void followSpotFramesThePerson_data();
    void followSpotFramesThePerson();
    /** The pad's change (a Framing's scale, a Custom width, a beam angle)
     *  sizes the beam for the run, apart from the look and its overrides. */
    void followSpotLiveSizeAndBeamAngle();
    /** The effect's beam-size re-aim keeps whatever moves the heads: a
     *  running fade its time (not cut, not restarted), a wipe its order, a
     *  manual crossfade its morph. A blocking re-aim (no follow spot) still
     *  takes the new cue's fade. */
    void followSpotSizeReaimKeepsARunningFade();
    void followSpotReaimsUntilTheZoomSettles();
    void followSpotSizeReaimKeepsAWipe();
    void followSpotSizeReaimKeepsACrossfade();
    void aBlockingReaimStillTakesTheNewCuesFade();
    void framingStraightDownIsTheSteepest();
    /** A live control on the follow spot's Framing aims framed: set,
     *  cleared, the look edited under it, faded out and brought back. */
    void followSpotLiveFramingAimsFramed();
    /** A follow spot on an Aim look: two heads in different places both
     *  land on the follow-spot point, and moving the point moves both to
     *  the same new place (they converge; the effect leaves pan/tilt alone). */
    void followSpotMovesEveryHeadToTheSamePoint();
    /** "1.1.2 has a follow spot ... and it doesn't move": a follow spot in a
     *  running cue (a collection, nothing open in the Workbench) moves with
     *  the stick, every tick, for a one-head mover and for each arm of a
     *  two-arm one; its subject goes back where the show has it after. */
    void followSpotInARunningCueMovesWithTheStick_data();
    void followSpotInARunningCueMovesWithTheStick();
    void followSpotKeepsItsSubjectAcrossCues_data();
    void followSpotKeepsItsSubjectAcrossCues();
    /** A script that leaves out notes, lifecycle and the rest: empty and
     *  the defaults -- not the word "undefined" shown under the effect. */
    void aScriptsMissingTextIsEmptyNotUndefined();
    /** Labels are names, descriptions are tooltips: every bundled script's
     *  parameter reads as a short name, and no list shows an identifier. */
    void everyBundledParamHasAShortReadableLabel();
    void matrixZipsRunAlongAndFade();
    void aRunOnceZipZipsOnce_data();
    void aRunOnceZipZipsOnce();
    void beamShapesOpenCloseAndMorph();
    void laserPatternChaseStepsThePatterns();
    void stepClimbClimbsTheSteps();
    void browserFilesEffectsByWhatTheyDo();
    /** Input on the note range updates the "midi" data channel once per
     *  tick, not once per value: a busy Art-Net input landed there too and
     *  rebuilt it ~90,000 times a second on the GUI thread (pb5). */
    void midiDataIsPublishedOncePerTick();
    /** A control this computer's desk has (a static control) never reaches
     *  a MIDI-reactive script: the runner hears the one dispatch point. */
    void deskControlsNeverReachScripts();
    /** Runs and length from a show file are clamped before they become ints:
     *  1e30, -1e30 and NaN were cast straight to int (undefined). */
    void outOfRangeRunSettingsAreClamped();
    /** The Look Editor's palette strips and an instance read the look's
     *  colours from the one call (EffectInstance::sceneLookColours). */
    void theEditorAndTheInstanceShareTheLooksColours();
    void anEffectWaitsThenComesInOnItsCurve();
    /** The Strobe effect: each light's own strobe where it has one. */
    void strobeUsesEachLightsOwn();
    void strobeFlashesACountedNumberOfTimes();
    void strobeStopsWhenTheEffectGoes();
    void strobeRangeReadsTheDefinition();
    void aTailHoldsEachPixelsOwnColourOnce();
    /** A look's script, and the helpers it needs, are read only from a file
     *  of a script's size; anything else is refused with the reason. */
    void onlyAScriptFileIsReadAsOne_data();
    void onlyAScriptFileIsReadAsOne();

private:
    Doc          *m_doc = nullptr;
    FixtureGroup *m_group = nullptr;
    QLCPalette   *m_palette = nullptr;
    QList<quint32> m_fixtureIds;
};

#endif
