/*
  Q Light Controller Plus - Test Unit
  lookeditor_test.h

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

#ifndef LOOKEDITOR_TEST_H
#define LOOKEDITOR_TEST_H

#include <QObject>

class LookEditor_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** A script parameter reads the same in the Look Editor as in the Show
     *  Tree's rows, for every bundled effect (UX-77). */
    void aParamReadsTheSameInTheLookEditorAndTheShowTree();
    /** A position or zoom look on lights that can't do it says so */
    void anOldSpreadKeepsItsMotionAndShowsItsRealName();
    void aLookTheTargetsCantDoIsSaid();
    /** An Aim look on a line shows the line's Spread; the slider and the
     *  box move together, write the look's param, and the strip shows where
     *  the lights land. A point target hides them. */
    void aLineLooksSpreadIsSetOnTheAimPage();
    void theAimPickerFollowsTargetsAddedInTheStudio();
    /** Group, Cross, Share and Order are set on the Aim page, each its own
     *  param, and the strip shows the crossing. */
    void aLineLooksGroupingIsSetOnTheAimPage();
    void aLevelReadsInPercent();
    void aColourDarkerThanAFifthIsCalledOut();
    void aDarkRedLookWarnsUntilItIsBrightened();
    void colourPickerLayoutHoldsAtEveryWidth();
    void colourSwatchesAreTheStageColours();
    void hoveringTheFieldNamesTheNearestColour();
    void blacklightSwatchDrivesUv();
    /** A colour look offers the colour ring's slots by name (Wheel /
     *  ring): picking a chase makes the look name it; a colour slot sets the
     *  picker too; "Nearest to the colour" goes back. */
    void aColourLookCanPickARingSlot();
    void anAimLookCanDimLightsThatCannotSeeItsTarget();
    /** "if I create a gobo it doesn't give me a gobo selector?" A gobo made
     *  from the palette list has no look yet; the picker falls back to the
     *  workspace's fixtures, with a chooser when several wheels differ. */
    void aNewGoboOffersTheWorkspacesWheels();
    /** A new Shutter look shows the type's Open (what it sends); picking
     *  Closed stores a value that closes, a Closed at 0 too; a strobe-only
     *  shutter is not offered (its one "Strobe" is a Strobe look's). */
    void aShutterLookOffersClosed();
    /** A slot a unit has fitted with other glass (Gobo Wheels…) is listed
     *  as that glass, by name, with its picture. */
    void aSwappedSlotShowsItsOwnGlass();
    /** A slot a unit has loaded named glass in ("Moon") is called that for
     *  that unit; a Gobo look picked there is named after it. */
    void aLoadedGlassIsCalledByItsName();
    /** "when selecting an effect we need a better way than a drop down ...
     *  AND for WLED based fixtures we should be selecting WLED effects". */
    void effectsArePickedFromABrowserWithWledsOwn();
    void testEffectsOnlyWithShowAll();
    /** A WLED effect's palette is a dropdown of names, each with its strip;
     *  colour-slot palettes take the look's colours; picking sets the number. */
    void aWledPaletteIsPickedByNameWithItsStrip();
    /** "can we put the sets in alpha order?" */
    void anEffectsTextIsTypedIn();
    /** Q95: New script… / Edit script… under one Script ▾. */
    void scriptsAreUnderOneScriptButton();
    void anEffectsPictureIsShownAndCleared();
    void previewsShowWhatEachEffectDoes();
    void anEffectIsPutOnASpeedMaster();
    void ownSpeedHasASetting();
    void aLooksSpeedMasterAndSpreadSurviveADoubleClick();
    void theHostSpreadStandsInForTheEffectsOwn();
    void theSpreadIsPreviewed();
    void theEffectPickerIsAWindowOfItsOwn();
    void aNewEffectLookStartsAsANewEffect();
    void thePickerOpensWhenTheEditorIsShown();
    void wledOnlyEffectsNeedAWledTarget();
    void theBrowsersListsAreAToZ();
    /** Where an effect came from: Built-in · Mine · This show filters, a
     *  "mine" mark and the palette mark, "based on Color Chase" with what
     *  differs on hover; one of the show's is copied in when picked. */
    void anEffectSaysWhereItCameFrom();
    void anEffectGoesToAnotherComputer();
    void editingOneOfOursMakesACopy();
    /** Runs: Loop | Once | N times, At the end: Hold | Release, Length --
     *  on every effect, kept on the look. */
    void anyEffectRunsOnceOrNTimes();
    void effectPanelHasShapeAndTimingTabs();
    void runsIsInViewOnTimingAtSmallSizes();
    void aWledOverDmxSaysHoldCannotFreezeIt();
    void anEffectSettingTakesATypedValue();
    void aLengthShowsAndTakesTheChosenUnit();
    void theFollowSpotEditorSaysWhatItIsDoing();
    void aFastStrobeSaysToPostAWarning();
    void aWavesLengthIsOneCycle();
    void aWaveSaysWhatTheNextGoDoes();
    /** Fire Spread's Colours: Fire, its Front and Behind settings greyed
     *  until Front and Behind is chosen. */
    void fireSpreadOffersFrontAndBehindColours();
    /** Colours: Front and Behind shows a Front and a Behind swatch for the
     *  Colour looks under the effect: empty "+" with none, picking makes the
     *  look under the effect (front first), undo removes it. */
    void frontAndBehindSwatchesEditTheColourLooksUnder();
    void aSwatchPickedOnFireSwitchesToFrontAndBehind();
    /** One effect's block of settings has a faint tint of its own, in light
     *  and dark themes, alternating from one effect to the next. */
    void anEffectsSettingsHaveATintOfTheirOwn();
    /** The settings say which colours the effect plays: the Colour looks
     *  under it, else the look's, else its own; live. */
    void anEffectSaysWhichColoursItPlays();
    /** No Colours setting: "its own" until a Colour look is under it. */
    void anEffectWithoutAColoursSettingSaysItsOwn();
    /** A swatch's tooltip says where else its Colour look is used. */
    void aSharedColourLookSaysWhereElseItIsUsed();
    /** Pictures of the colour line, swatches and tint (QLC_SHOT_DIR). */
    void effectColourAndTintShots();
    /** Fire Spread's settings pictured (QLC_SHOT_DIR only). */
    void fireSpreadSettingsShots();
    /** Lightning Spread's settings: Mode (One Burst, Static Generator), the
     *  burst's settings live and the generator's greyed, the other way round
     *  once Static Generator is chosen (kept on the look); pictured with
     *  QLC_SHOT_DIR in both modes. */
    void lightningSpreadOffersItsTwoModes();
    /** Fire Spread's Intensity (board Q259): a row named Intensity with the
     *  effect's other settings, 100% to start, 0 to 100 %; set to 50 % it is
     *  kept on the look and in the show file, and the page opens on it
     *  again; a look saved with the old 0-1 "intensity" at 0.5 opens on
     *  50 %. Its run Length's tooltip says auto ends when the fire has
     *  reached every light. */
    void fireSpreadShowsItsIntensity();
    /** "if we go from Red to Dark Red .. we should auto update the title ..
     *  only update the color part .. the folder should stay consistent."
     *  The name field follows live; the value and the name are one Undo. */
    void aLooksNameFollowsItsColour();
    void aGelIsTypedOrPickedFromTheSwatchBook();
    /** A name of the user's own is never rewritten. */
    void aCustomNameStays();
    /** "Intensity 45%" -> "Intensity 60%"; "Strobe 40%" -> "Strobe 70%". */
    void aLevelInTheNameFollowsTheLevel();
    /** A new colour in a folder whose colours share a naming is named
     *  their way ("Act2 Red", "Act2 Blue" -> "Act2 Amber"). */
    void aNewColourIsNamedLikeItsSiblings();

    /** Q197: a Formation palette's page -- Spread / Grouping / Cross, each
     *  set or left unset, one undo step each. */
    void aFormationIsEditedOnItsPage();
    /** Its preview pick (line, groups, fixtures) never sticks: the show
     *  stays unmodified, no undo step, the saved file unchanged. */
    void aFormationsPreviewPickNeverSticks();
    /** The plan for two picked groups is what the same Formation and line
     *  give on a cue with those two layers; the default pick is the line's
     *  most-aimed groups. */
    void aFormationsPreviewMatchesTheCue();
    /** The strip and plan's shared model: each light's group and colour,
     *  its point (the engine's own), and whether beams cross for each
     *  Cross (swap sides, mirror, nothing crossed at a positive Spread). */
    void aLineFormationShowsGroupsAndCrossings();
    /** Eight closely hung lights with long names: no two names overlap on
     *  the plan. */
    void planNamesNeverOverlap();
    /** A stored position solved forward from its DMX: a hung head, a
     *  standing one and an indexed-pan head each land within 10 cm of the
     *  point an Aim at that target writes; the landing is named (target,
     *  off stage, into the air); the PanTilt page draws it with lights in
     *  context. */
    void aStoredPositionLandsWhereItAims();
    /** An Aim look at an area shows, on the Aim page, the plan of how the
     *  lights in context cover it and the cover line; without lights it
     *  says how to get them. Point at the centre is the look's, and the
     *  plan follows it. A point target hides it all. */
    void anAreaAimShowsItsCoverOnTheAimPage();
    /** The PanTilt page's and the formation editor's plans draw the show's
     *  areas (a sized Area target, not a point or a size-less one), each
     *  outlined and named; the Show Tree's plan does not unless asked. */
    void theLookAndFormationPlansDrawTheAreas();
    /** Pictures (QLC_SHOT_DIR only), three sizes: the Aim page on an area
     *  with no lights, with six, pointed at the centre, and the PanTilt
     *  page with the show's areas. */
    void areaCoverShots();
    void fadeSettingsAreBehindTheirFold();
};

#endif
