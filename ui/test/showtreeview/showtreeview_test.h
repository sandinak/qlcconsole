/*
  Q Light Controller Plus
  showtreeview_test.h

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

#ifndef SHOWTREEVIEW_TEST_H
#define SHOWTREEVIEW_TEST_H

#include <QObject>

class FixtureGroup;
class Doc;

class ShowTreeView_Test final : public QObject
{
    Q_OBJECT

private slots:
    void theLayerPageSaysWhatTheBoardsEncodersTurn();
    void init();
    void cleanup();

    void theTreeShowsProductionsListsCuesAndLayers();
    /** A theme change sends several palette and style events: the tree is
     *  built again once for all of them, and again for the next change. */
    void aThemeChangeBuildsTheTreeOnce();
    /** The level buttons on a Production / Show row fold it to its songs
     *  or open it all; the selected row stays in view; cue rows wear none. */
    void levelButtonsFoldAShowToItsSongs();
    /** Every tick box of the cue and list inspectors says on hover what it
     *  does, briefly; the base cue's names the released layers. */
    void inspectorCheckBoxesExplainThemselves();
    /** A form label's tooltip follows its field's when that changes. */
    void formLabelsFollowTheirFieldsTooltip();
    /** At 1024x640 nothing in the cue inspector is cut off: it never scrolls sideways. */
    void cueInspectorNeverScrollsSideways();
    /** The level buttons sit clear of the flag columns on a hovered row. */
    void levelButtonsNeverCoverTheFlags();
    void shotsHoveredShowRowAndTooltip();
    /** ⌘N, New (here): nothing -- a production; a production -- a cue
     *  list; a list -- a cue at its end; a cue, or a layer in it, wherever
     *  the focus is -- the next cue after it (D23 numbering; a sub-cue: the
     *  next main cue), a name being typed kept first; a look -- a look.
     *  Each one undo step, selected, renaming in place. */
    void newHereMakesTheNextThing();
    void trackedLayersShowGreyWithWhereTheyCameFrom();
    void groupsDroppedOnACueBecomeLayers();
    /** A fixture in no group is a Library row (All > Fixtures) and a cue drop makes a one-fixture layer. */
    void aFixtureInNoGroupIsInTheLibraryAndMakesALayer();
    void aGroupedFixtureIsUnderItsGroupAndMakesALayer();
    /** With QLC_SHOT_DIR: the Library without / with the Fixtures section, three sizes. */
    void libraryFixturesShots();
    void groupsDroppedOnALayerJoinIt();
    void aPaletteOnTheCueIsACueLookAndTheHintSaysWhatItReaches();
    void layerRowsShowOwnAndInheritedValues();
    void theLayerPageSaysOnlyWhatTheBarDoesNot();
    void whatNoLightHasFoldsAndWhatIsSetStays();
    void fixedLightsSayWhereTheyPoint();
    void noStrobePaletteToMake();
    void aHazardsCueAndLayerNameItsSpotters();
    void beamRowsSayWhatTheyApplyTo();
    void goboLooksMatchByNamePerType();
    void oneOffValuesGoToRecentNotAll();
    void noneAndClear();
    void cueFieldsEditTheCue();
    void undoAndRedoFromTheView();
    void theLibraryFilters();
    void theLibraryShowsGroupsInTheirFolders();
    void importingAChaserSelectsTheNewList();
    void inlinePalettesStayOutOfThePaletteTree();
    void dropsOnTheTreeWidget();
    void anEffectGetsLooksOfItsOwn();
    /** An effect row: a one-off says so in italics, beside Make reusable;
     *  its ⋯ sets how it runs (Runs: Once, At the end: Release). */
    void anEffectRowSaysOneOffAndHowItRuns();
    void theLookEditorEditsARowsPalette();
    void cuesReorderAndRenumber();
    void selectingACuePreviewsItOnTheRig();
    void inDesignTheEditShowsOverItsRunningList();
    void theLatestActionWinsAndOperateIsBlind();
    // P2: tracking in the tab
    void trackingControlsOnTheListAndCuePages();
    void includesAddMoveRemoveAndNoLoops();
    void nextCueReceivesSaysWhatPassesOn();
    void aCarriedInLayerCanBeReleased();
    void aCarriedInLayerCanBeBroughInOrStartHere();
    void releaseAndUntrackOnTheGreyRow();
    /** Several selected layers (grey rows across cues, or a mix with a
     *  layer set in its cue) take Release / Untrack as one undo step. */
    void severalLayersReleaseAndUntrackTogether();
    /** Release on a layer of a reusable cue says it also changes its other uses. */
    /** ⌘D on the Library's palettes: a copy (one undo step), two at once. */
    void libraryPalettesDuplicateOnCmdD();
    void releaseSaysWhenItAlsoChangesOtherUses();
    void updateCueWhereATrackedValueWasSet();
    void recordAsNewCueFromTheHeader();
    void theLibraryShowsWhatTheListUses();
    void theLibraryShowsWhatTheSongUses();
    void theLibraryStaysPutWhileDragging();
    void theCommandLine();
    // P2 answers (2026-10-17)
    void recordAsksWhenTheChoicesDiffer();
    void theEmptyPagesSayWhatCanBeDone();
    void severalGroupsOneLayerOrEach();
    void aPickedValueReusesAPalette();
    void pictureOfARealShow();
    void aBigTreesPickAndUndoBench();
    /** A cue picked in the tree is started once: the held curtains worked
     *  out in one walk back, not a pick's and then a preview's. */
    void aPickInTheTreeWorksTheCurtainsOutOnce();
    /** A rebuild of the tree resolves each list once, not again for each
     *  cue row's tooltip; the rows say the same. */
    void aRebuildResolvesEachListOnce();
    /** An edit, an undo and a redo patch the tree: the rows that stay
     *  are the same rows, and every row reads as a tree built afresh. */
    void anEditPatchesTheRowsItChanged();
    void aQuestionIsAboutTheRowItNamed();
    void upgradeRefusedInOperateChangesNothing();
    void aDeletedCueLeavesNothingSelected();
    void anEmptyFolderOrListOpensForWhatIsAdded();
    void pictureOfTrackingInTheTree();
    void aDimmedColourOnPixelBarsReachesTheUniverse();
    // Drop on the page (2026-10-17)
    void dropsOnTheCuePage();
    void refusedDropsSayWhy();
    void severalSelectedMenusActOnAll();
    void dropsOnTheLayerPage();
    // Documenting gaps closed (2026-10-17)
    void mergeLayersBySelectingThem();
    void severalRowsSelectedDeleteAndDrag();
    void aNewCueListIsTracking();
    void generatedFunctionsAreLockedElsewhere();
    void originalsOpenViewOnlyElsewhere();
    void everyActionIsOneUndoStep();

    // P3 (2026-10-17)
    void groupSetsInTheLibrary();
    void stageGroupsInTheLibrary();
    void anOldSetAndALayerBecomeAFixtureGroup();
    void libraryGroupToolsSelectSimilarAndMove();
    void libraryGroupToolsOnARealShow();
    void childLayersByMouse();
    void renameInPlace();
    void lineAimsInTheTab();
    void theLibraryFollowsTargetsAddedInTheStudio();
    void planViewOfALineAim();
    /** A stored position (PanTilt) on a layer: a line saying where it lands
     *  and a plan of each head's beam to its landing, in group colours. */
    void planViewOfAStoredPosition();
    void planViewOfAnAreaAim();
    /** Q197: a Formation's rows say where their values came from; one on a
     *  layer not aimed at a line says on hover that it does nothing. */
    void formationRowsSayWhereTheyComeFrom();
    void saveAsFormationIsOnTheRowMenuAndGreyedWhenNothingIsSet();
    void planPopOutWindow();
    void thePopOutStripNamesItsLights();
    void copyPasteAndHelp();
    /** ⌘C, ⌘V and ⌘D of a cue with sub-cues, a hit and a time (0.7 review). */
    void copiesInTheTreeSayWhatStaysBehind();
    void libraryTreeEditorAndAddingWithoutDragging();
    void aSplitSavedWhileDockedDoesNotHideThePage();
    void namedLayersShowWhatTheyHold();
    void editSeveralLayersAtOnce();

    // P4 (2026-10-17): reusable layers and cues, Detach a list, Convert
    void reusablesInTheTreeAndTheLibrary();
    void convertAndDetachFromTheListPage();
    void tidyRepeatsFromTheListPage();
    void duplicateInATrackingListOffersAddCue();
    void trackedRepeatsShots();
    void duplicateOnALayerIsItsCue();
    void cuesSelectedTakeTheTypedLine();
    void layerPageFitsAShortScreen();
    void theCallingScriptIsOnTheListPage();

    // R2: palettes in the Library; R3: the Looks section
    void anEffectMadeInBuildIsInTheLibraryAtOnce();
    void renameSelectsTheWords();
    void renameLeavesAnUnnamedCuesNumber();
    void palettesInTheLibrary();
    void aPaletteDeletedFromTheLibraryComesBackWithUndo();
    void paletteStepsAreOneUndoStepAndSharedWithProgramming();
    void looksSectionInTheTree();
    void hitsLiveUnderTheirPlace();
    void aSongHitStandsForItsList();
    void makeVcPageAndAdoptAsLook();
    void makeVcPageUpdatesItsFrame();
    void aHitsRowIsItsOwnHitsOnly();
    void looksAreOneUndoStepAndTyped();

    // P5: multiple productions
    void theProductionSwitcherAndPage();

    // P6: sub-cues in the tree
    void subCuesInTheTree();
    void eachRowKindHasItsOwnIcon();
    void aHitsMenuNamesAHit();

    // Tracking in the tree: a badge, details on hover (2026-10-21)
    void trackingIsABadgeWithDetailsOnHover();
    void theTreeColumnsResizeAndAreRemembered();

    // Skipped cues (2026-10-21)
    void skipCuesInTheTree();
    void subCuesAndInlineCuesFromTheMenu();
    void selectedCuesBecomeSubCuesOfTheFirstAndBack();
    void subCueConversionShots();
    void listModeIsAFlag();
    void releaseAFunctionLayer();
    void cueModeFromTheMenus();
    void textColoursInTheTreePagesAndWorkbench();
    /** Q38: Move in black per list (page, right-click, command) and per cue
     *  (page, right-click, nomib), the badges and the MIB button's tooltip. */
    /** Needs work (Q192): the cue page's box, the row's flag and note. */
    void needsWorkInTheTree();
    void followSpotFlagInTheTree();
    void followSpotRowsTheFramingDecidesAreGreyed();
    void moveInBlackPerListAndCueInTheTree();
    void theCuePagePicksTheBlocking();
    void theCueRightClickPicksTheBlocking();
    void theBlockingRowIsOnTheEditTab();
    /** The Library offers Formation palettes under a Formation heading
     *  (not Effects) and the blocking sets under Blocking; dropped on a
     *  cue, a layer or the selected cues they set the formation / the
     *  blocking, and a save shows there with no refresh. */
    void theLibraryOffersFormationsAndBlocking();
    void aFormationDroppedOnSelectedCuesSetsThemAll();
    void theBlockingButtonDoesNotSayFormation();
    void theLibrarysNamesAreWholeAtTheSmallestSize();
    void theLibraryShowsNewFormationsAndBlockings();
    /** QLC_SHOT_DIR: the Library with a Formation and two blocking sets,
     *  at three sizes (the visual check). */
    void libraryFormationBlockingShots();
    void cuesAtATimecodeAreSetOnTheCueAndListPages();
    void theShowTimelineIsPickedOnTheListAndCuePages();
    void shotsTimelineHandOff();
    /** A picture of a real show with cues skipped: QLC_SKIPCUE_SHOW (a
     *  .qlcc, read only) and QLC_SKIPCUE_SHOT (a .png). */
    void pictureOfSkippedCues();

    // W0: seam fixes
    void openAnOpaqueLayer();
    void openLandsInTheWorkbench();
    void theImportSheetReadsAndRepoints();
    void theImportSheetCanUndoOrLeaveVcAlone();
    void sendToShowTreeFromBuild();
    // W5: the bridge
    void anOldShowOpensWithABanner();
    void theConverterImportsCueListsInPlace();
    void restoreOriginalPointsVcBack();
    void captureFromTheOpaqueRow();
    void upgradeThisShow();
    void upgradeListsWhatIsUpgradedAlready();
    // UX review (2026-10-23)
    /** Q59: the command line's syntax folded away, shown on ? / F1 / the
     *  button, remembered. */
    void commandHelpIsThereWhenAskedFor();
    void commandLineAsksTheRegistry();
    void aCopyOverSomethingAsksInTheLine();
    void anotherShowDropsTheLinesAnswerAndItsQuestion();
    /** A palette that undo took away isn't left open to edit. */
    void aPaletteUndoneClosesItsPage();
    void aPalettesPageClosesOnAnotherCue();
    /** Moving on by mouse or arrows, the last line's answer goes; the line's
     *  own move keeps it, and a question waits. */
    void anAnswerGoesWhenTheSelectionMovesOn();
    void copyLookToCuesFromTheMenu();
    void oneCommandLineSpellChecksAndHintsAtAi();
    void anAiAnswerGoesWhenYouMoveOn();
    void aProposalWaitsUnderYourCommands();
    void oneCommandLineTypoOrLanguage();
    void liveOllamaTypoOrLanguage();
    /** Q61: Level… / Colour… open docked in the window, not in a separate
     *  window that can fall behind it: Return / Apply applies, Esc / Cancel
     *  just closes, one at a time. */
    void pickersDockInTheWindow();
    void pickersOpenAtTheLayersValueShowLiveAndCancelReverts();
    // A: the Looks column and the live bar; B: the scoped value popover.
    void highlightFollowsTheLayerPicked();
    void aColourWithNoLevelSaysItStaysDark();
    void theLooksColumnShowsEffects();
    void theLooksColumnShowsEachLayersLooks();
    void lookChipsFoldFromTheRight();
    void theLiveCueHasABar();
    /** The cue in edit's hits are buttons on its page: held, one plays. */
    void theCuesHitsAreButtonsHeldToPlay();
    /** The hit a Fire Hit key fires next is outlined, its tip names the key. */
    void theHitFireHitTakesNextIsOutlined();
    void theValuePopoverNudgesThisCueOnly();
    void theValuePopoverChangesASharedPaletteEverywhere();
    // C: one context bar.
    void theContextBarSaysWhatIsInEditAndOnStage();
    /** 0.7 review 2026-12-29: it kept the old name until another click. */
    void aRenamedCueIsRenamedInTheContextBar();
    void blindIsSaidOnlyWhileBlindIsOn();
    void whatAnEditInOperateReaches();
    void theContextBarNeverCutsItsText();
    /** A page nobody touches is left alone: it was laid out for ever */
    void aPageAtRestIsNotLaidOutAgain();
    void screensOnlyKeepsTheStage();
    void previewInDesignIsASettingThatCanFollowTheRun();
    void theStudentCuePageIsNameLightsTiming();
    void theFoldCountsWhatTheCueSets();
    /** Link and Loop: the cue page's Then row (docs/design/CUE_LINK_LOOP.md). */
    void cuePageThenRow();
    void stepBetweenFromTheLibraryAndTheDropOffer();
    /** Q60: a typed time is kept when focus leaves its field -- a click on
     *  another cue, Tab, the page changing; Esc puts it back. */
    void typedTimesAreKeptWhenFocusLeaves();
    void aTimeNotYetLeftIsWhatGoPlays();
    /** A time typed with either decimal mark is the same time, in any
     *  language: "1.5" in German is not 15 s (L1). */
    void aTimeTakesEitherDecimalMark();
    /** Q96: + Production, + Sub-cue and Merge under More ▾; + Production
     *  on the bar too while the show has none. */
    void theHeaderFoldsUnderMore();
    /** Q93: a cue's right-click keeps what acts on a selection; + Production
     *  only on a production or empty space. */
    void aCuesRightClickIsShort();
    /** Q75: a show with one production has no Current on its page, and GO
     *  plays its list; a second production brings Current back. */
    void oneProductionHasNothingToChooseAndGoPlaysIt();
    /** Renumber this level asks first while OSC / MSC is listening: No
     *  changes nothing, Yes renumbers; not listening, no question. */
    void renumberThisLevelAsksFirstWhileShowControlListens();
    void renumberSongFromTheSongMenu();
    /** One word per idea p2: the menus say Copy to a hit and Adopt as a
     *  hit (no "look"), and each makes a hit. */
    void theHitMenusSayHit();
    /** The MIB button reads "MIB · n" while n heads are pre-positioned. */
    void theMibButtonCountsWhatItPrePositions();
    /** Q104: each flag column names itself on hover; right-click the
     *  header hides one; in a narrow pane they fold before the names. */
    void theFlagColumnsNameThemselvesHideAndFold();
    void theTimesHaveColumns();
    /** COURSE_PLAN §8 #18: + Palette → Effect, twice: the second starts as
     *  New Effect with the picker open, whatever the editor showed. */
    void aPickerSetsWhatItShowsWhenThereIsNoneYet();
    void aSecondNewEffectPaletteStartsAfresh();

    /** 0.3.1 (lyr): cut / copy / paste and drag move layers between cues,
     *  hits and within a cue; Runs on an effect and `release` on a function
     *  layer. */
    void cutAndPasteMovesLayersInOneUndoStep();
    void pasteOnALayerGoesAfterIt();
    void aDragMovesLayersAndAltCopiesThem();
    void aLayerRowIsDraggableAndAClickOnlySelects();
    void layersIntoAHitLoseTheirRelease();
    void effectRunsIsAnUndoStep();
    void benchTheEffectRowsMoreMenuOffersFadeInOut();
    void theRunsRowOffersLoopOnceNTimes();
    void releaseTakesAFunctionLayer();
    void theEditTabHasFadesAndTheNextCueRow();
    void theHitPageFadeBoxesSetTheHitsFades();
    void theHitPageHasAHoldAndShowsItsLinesWhole();
    void listsProductionsAndReusableCuesDuplicateCopyAndPaste();
    void duplicateGivesTheCopyItsOwnOneOffValues();
    /** UX-69 (sweep 2026-11-07, #10-#12): Detach and Clone make copies of
     *  their own. */
    void aDetachedLayersSceneHasItsOwnLooks();
    void aListDetachedToAChaserLeavesTheOtherListsLooksAlone();
    void cloningACueListsChaserMakesAPlainChaserOfItsOwn();

    /** 0.4.1 (fxrows): an effect's rows on the layer page, as a line aim's
     *  under Position -- what it runs on ("2 of 4 fixtures (Pars have no
     *  pan/tilt)"), what it moves, each setting with where it comes from
     *  (own / carried in / the palette's / the script's default); a value
     *  set here becomes this cue's own, one undo step. */
    void anEffectShowsWhatItRunsOnAndWhereEachValueComesFrom();
    void anEffectSettingSetHereBecomesThisCuesOwn();
    /* 0.7 board plan: what the X-Touch's FX level reads and sets
       (EffectRowsBoard::settings / set): the page's settings in
       order with their values; a fader's gesture forks a shared effect for
       this cue, then merges into one step. Fails on f93db5b8 (no such). */
    void anEffectSettingFromABoardIsThisCuesOwn();
    void aBoardsFaderMovesTheEffectRowsInPlace();
    /** A board's fader on an effect that ends plays it again once, when the
     *  fader stops. */
    void aBoardsFaderReplaysItsEffectOnceItStops();
    void theBoardsJogSwapsALayersEffectForAnotherOfItsKind();
    /** F8: This cue / Everywhere on the layer page, live sliders, a fork
     *  folded back, reused effects named by effect + group, Fire Spread's
     *  Front / Behind and Starts from. */
    void anEffectSettingGoesEverywhereWhenAsked();
    void anEffectSliderPlaysLiveAndKeepsOnLetGo();
    void anEffectForkFoldsBackIntoItsPalette();
    void anEffectsSettingsTyped();
    void anEffectsSpeedTyped_data();
    void anEffectsSpeedTyped();
    void aReusedEffectIsNamedByEffectAndGroup();
    void aFireSpreadShowsItsColoursAndWhereItStarts();
    void aRingStartsWhereTheFollowSpotIs();
    void aCatchSaysWhoItCatchesAndWhatItRunsOn();
    void aRewindSaysHowLongItIsAndWhatStaysLive();
    void anEffectRowEditUndoesAsOneStep();
    void effectRowLiveShots();
    void aColourChaseShowsItsColoursAndACueEffectItsLayers();
    /** With QLC_SHOT_DIR: the two effect layer pages at three sizes. */
    void aFreeSpinSaysWhichHeadsCanTurn();
    void aFreeSpinsSpeedReadsAsAPercent();
    void freeSpinShots();
    void effectRowsShots();
    void aBoardOpensALayerCarriedIntoTheCue();
    void aLooksDelayAndCurveFromItsMenu();
    /** 0.7, the cue page in rows (docs/design/CUE_PAGE_ROWS.md). */
    void theCuePageFitsWholeAtEverySizeAndLevel();
    void theCuePageSaysWhatIsAdvanced();
    /** Its second round (2026-12-28): like with like, the layers one line
     *  beside the tree that has them, the notes under every tab. */
    void theCuePageKeepsLikeWithLike();
    void theCuePagesLayersAreOneLine();
    void theLayersLineCountsWhereTheyComeFrom();
    void notesAreAlongTheBottomOfEveryTab();
    void trackedInTakesOnlyTheRoomItNeeds();
    void theCuePagesLayersAreReorderedByDragging();
    void aLayerDroppedOntoALayerMerges();
    void aDragLightsUpWhatItLandsOn();
    void blockingOffIsAwayButStillPlays();
    void theBarsButtonsStartAtTheLeftOnALineOfTheirOwn();
    void targetMovesAreRowsUnderTheirCues();
    void aMovesTrackIsDrawnAndDragged();
    /** Keyboard fuzz test, 2026-12-30: one press is one edit however long it
     *  is held, and while the show runs Space and Return keep the cue. */
    void aHeldKeyEditsOnce();
    void whileTheShowRunsTheQuestionDefaultsToCancel();

private:
    quint32 dimmer(int level, const QString &name);
    quint32 colour(const QColor &c, const QString &name);
    FixtureGroup *group(const QString &name, int from, int count);

    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
};

#endif
