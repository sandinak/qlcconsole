/*
  Q Light Controller Plus
  showtree_test.h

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

#ifndef SHOWTREE_TEST_H
#define SHOWTREE_TEST_H

#include <QObject>
#include <QHash>

#include "showtreecommand.h"

class FixtureGroup;
class Chaser;
class Doc;

class ShowTree_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** Mutation gap 2 (RC6): a show whose tree is only a production --
     *  no list, nothing baked or generated -- still saves the tree, and
     *  opens with it; so does one with an empty cue list. */
    void saveKeepsAProductionWithNothingBaked();

    // The model and the cascade (§2, §3), no Doc behind them
    /** Target::sameAs() (what == is) says what equal signatures say,
     *  without building them: order and repeats ignored, sets apart. */
    void sameTargetIsWhatTheSignatureSays();
    void globalLayerEffect_3_1();
    void trackingAcrossThreeCues_3_2();
    void aBlockCue_3_3();
    void cueOnlyAndAnInclude_3_4();
    void cueLooksReachOnlyOwnLayers();
    void noneStopsAnInheritedValue();
    void aNonTrackingListPlaysEachCueAlone();
    void anIncludeThatWouldLoopIsLeftOut();
    void numbering();
    void numberedNames();
    void numberBetweenRule();
    void aRenumberedCueMovesToItsPlace();
    void aDraggedCueIsNumberedBetweenItsNeighbours();
    void subCuesAreNumberedWithAnS();
    /** A show saved with its sub-cues' functions named "4.1-…": a refused
     *  line or a bake with no edit leaves the file as it was; the first
     *  change writes "4.S1-…". */
    void aRefusedLineLeavesTheNamesAsSaved();
    void renumberThisLevel();
    void aMoveKeepsShowControlsStandby();
    void pointCuesRoundTripInXml();
    /** Cue::calledAt (Rehearse a list's calling reference) saves as
     *  CalledAt= on a main cue, reads back, and is never written for a
     *  cue without one */
    void calledAtRoundTripsInXml();
    /** Crew calls (docs/design/CREW_CALLS.md): the show's stations and a
     *  cue's calls come back from the file as they went (ids, names, QR
     *  tokens, standby and GO words), a setCueCall() is one undo step, and
     *  a show without stations writes no CrewStations element at all. */
    void crewCallsRoundTripWithTheShow();
    void xmlRoundTrip();
    void aLayerWithTwoGroupsTracksAcrossCues();
    void addingAGroupToATrackedLayer();
    void aBlockCueKeepsItsOwnLayerWhenAGroupIsAdded();
    /** Taking a fixture out of a layer: the target loses it in one undo
     *  step, the cues tracking the layer follow, and the last one stays. */
    void removingAFixtureFromALayerIsOneStepAndKeepsTracking();

    // Baking (§4)
    void bakeMakesAChaserCollectionsAndScenes();
    void identicalLayersShareOneScene();
    void bakeIsDeterministic();
    void anEditRebakesAndDropsWhatIsUnused();
    void undoAndRedo();
    /** Undo keeps the last 200 steps (kUndoLimit): the oldest beyond go. */
    void undoKeepsTheLastTwoHundredSteps();
    void inlinePalettesComeBackWithUndo();
    void aRunningSceneIsNotDeletedUnderTheShow();
    void theTreeSavesAndLoadsWithTheShow();
    void aShowWithoutATreeSavesAsBefore();
    /** WEB_EDITOR.md bake on open: a tree marked EditedBy="web" (a layer's
     *  palette and two palette values changed in the file's text) is baked
     *  as it loads, its generated scenes play the new looks, the show is
     *  modified and the mark is not saved again. */
    void cuesEditedOnTheWebAreRebuiltOnLoad();
    /** The same edits without the mark: the functions play as saved. */
    void aTreeWithoutTheWebMarkPlaysAsSaved();
    /** A marked show cut short inside <ShowTree> (a damaged file) is not
     *  baked: no function or palette that was read is deleted, and the mark
     *  stays, saved again, so a whole copy is rebuilt when it opens. */
    void aDamagedWebEditedShowIsNotRebuilt();
    /** A reader that skips <ShowTree> still loads the baked chaser, cue
     *  collections and scenes as ordinary functions, and the chaser plays
     *  the same DMX. */
    void anOlderReaderPlaysTheBakedFunctions();
    void lookReachCountsFixturesThatHaveIt();
    /** Branson's mover with a colour ring as two heads: layers on its
     *  Movers and Ring groups set the wheel and the ring apart, track,
     *  preview, and the command line names the ring group and its chases. */
    void ringGroupsAreLayersOfTheirOwn();
    void goboPalettesMatchByNamePerFixtureType();

    // Preview: the selected cue on the rig (Design mode)
    void previewPlaysTheSelectedCue();
    void anEditShowsOnThePreviewAtOnce();
    void aSceneTwoPreviewedCuesShareRunsOn();
    void noPreviewInLiveMode();
    void inDesignTheEditWinsOverARunningList();
    void theLatestActionWins();
    /** 2026-11-04 ("i disabled USTs tracking in a cue .. but the display
     *  didn't change"): with a list running for real in Design, an edit to
     *  the previewed cue that takes light away -- a Release in the cue
     *  before, a Block, a layer taken out -- is dark on the rig in the
     *  same frame; the run, held off stage, comes back when the preview
     *  stops and with the next GO. */
    void anEditThatTakesLightAwayShowsOverARunningList();
    /** 2026-11-04 ("a hit can't be soloed .. should have gone to
     *  nothing"): a selected hit plays alone, as a cue does -- an empty
     *  one is a dark rig, also with a list running; Solo on a hit's layer
     *  plays only that layer. */
    void anEmptyHitShowsItsCueAndSoloShowsOnlyIt();
    void aPickedHitShowsOverItsCue();
    /** A running list that follows on by itself under the preview never
     *  flashes through: every cue of it is held, not only the one playing. */
    void anAutoFollowUnderThePreviewStaysOffStage();
    void aCuesLevelsAreWhatItPutsOnStage();

    // Import (§7)
    void importReadsScenesIncludesAndOpaqueFunctions();
    void importTracksWhatRepeats();
    void importedListPlaysAsTheChaserDid();
    void importListsHtpConflicts();
    void importARealShow();
    void importAnIncludeBrighterThanTheCuesOwnMixes();
    void dryRunUsesTheShowsOwnDefinitions();
    // W0: the import report's own check; raw scenes blend as in the
    // chaser; the stock sample; something outside the tree in an undo step
    void importChecksTheOutput();
    void importedRawScenesBlendAsTheChaserDid();
    void importTheSampleShow();
    void anUndoStepCarriesWhatItChangedOutside();
    // W5: the bridge -- classify, plan, flatten, Import in place, Restore
    // original, Capture into palettes, on made-up shows and the two real ones
    void bridgeTellsCueListsFromEffects();
    void bridgeFlattensCollectionsThatAreNoStep();
    void bridgePlansWithoutChangingTheShow();
    void importInPlaceFilesTheOriginals();
    void originalsKeptForRestoreAreViewOnly();
    void restoreOriginalPutsTheShowBack();
    void importInPlaceMovesTimelinesToTheList();
    void theBridgeLinkSavesAndAnOlderReaderSkipsIt();
    void captureARawSceneIntoPalettes();
    void bridgeDanceHysteria();
    void bridgeTheSampleShow();
    void saveABridgedShow();
    void upgradeAShowIsOneUndoStep();
    void upgradeTheSampleShowIsOneUndoStep();

    // P2: tracking in the tab, D22/D23, the Library's list usage, the
    // command line
    void theRebakeChain();
    void aBakeChangesOnlyTheChain();
    void includesAreCycleProof();
    void updateCueWhereATrackedValueWasSet();
    void recordAsNewCueFreezesTheStage();
    void duplicateACue();
    void duplicatingACueGivesTheCopyItsOwnOneOffs();
    void pastingCuesAndLayersGivesEachItsOwnOneOffs();
    void namedPalettesStaySharedWhenACueIsCopied();
    void aReusableLayerStaysLinkedWhenItsCueIsDuplicated();
    void unlinkingAReusableLayerGivesItItsOwnOneOffs();
    void anOlderShowsSharedOneOffIsSplitWhenItLoads();
    void oneOffNamesFollowTheirCue();
    void usageInAList();
    void previewShowsTheTrackedState();
    void convertAnImportToTracking();
    void cueTimingCommands();
    void songsAndListsRenamedByCommand();
    void namesNeedNoQuotes();
    void namesThatCouldBeMoreSayQuotes();
    void commandLine();
    void commandLineStepsBetweenColours();
    void commandLineFailsAsAWhole();
    void commandLineDeletes();
    void commandLineRenumbersAndMoves();
    void commandLineSetsSeveralCues();
    void commandLineCueNotesAndTimes();
    void commandLineLayerGroups();
    void commandLineTargetMoves();
    void commandLineCompletes();
    void commandLineSpellCheck();
    void commandLineTypoOrLanguage();
    void commandLineCompletesEveryWord_data();
    void commandLineCompletesEveryWord();
    void commandLineTabCyclesAndRuns();

    // P2 answers (2026-10-17)
    void recordTheRunningCueOrEverythingLit();
    void splitALayerKeepsTracking();
    // Bring Into This Cue / Start Here Instead on a carried-in layer
    void bringIntoKeepsEveryCueTheSame();
    void startHereMovesTheStartForward();
    void trackOpsEdgeCases();
    void bringIntoChildBringsParent();
    void untrackEndsTheLayerBeforeThisCue();
    void untrackEdgeCases();
    void trackSpanCountsTheCuesSinceItWasSet();
    void releaseAndUntrackCommands();
    void mergeLayersKeepsTracking();
    void mergingIntoALayerKeepsItsPlaceAndName();
    void aTypedValueReusesAPalette();
    void aNewPaletteIsNamedAsTheShowsAre();

    // Documenting gaps closed (2026-10-17)
    void aNewListIsTrackingAnImportedOneIsNot();
    void makeReusableIsOneUndoStep();
    void detachIsOneUndoStep();
    void generatedFunctionsAreFoundInTheTree();

    // P3: Scene::excludedFixtures, layout spans
    void sceneExcludedFixturesAreNotWritten();
    void exclusionIsThreadSafeWithLivePreview();

    // P3: group sets, child layers, overlap
    void groupSetsAreOneTargetAndKeepTracking();
    void aStageGroupInACueIsItsLightsOnly();
    void aStageGroupInACueFollowsThePlot();
    void aStageGroupIsSavedAsASetAnOlderBuildPlays();
    void aStageGroupTypedByName();
    void aSetIsTurnedIntoAFixtureGroup();
    void aLightAddedToAGroupLeavesTheLayerUnderIt();
    /** A target's fixtures are named as the fixture groups they make up,
     *  and a long remainder as a count ("this is a bit messy"). */
    void aTargetIsNamedByItsWholeGroups();
    void childLayersExcludeTheirFixturesFromTheParent();
    void overlappingLayersLowerWins();
    void childLayerEditsWhileTheDmxThreadRuns();
    void anImportedOverlapMixesAsTheChaserDid();

    // P3: cue-level effects (D10), line aims (D16-D19)
    void aCueEffectIsOneAcrossItsLayers();
    /** Effect fades (0.4): a new effect follows its cue's fades, an own
     *  time or "at once" on its row; baked onto the generated scene;
     *  saved; one saved with no fade setting follows its cue. */
    void anEffectFadesWithItsCue();
    /** No FadeIn / FadeOut on an effect's look loads as With the Cue's
     *  Fades; a chosen At Once is written and round-trips. */
    void anEffectSavedWithNoFadeFollowsTheCue();
    void cueSpreadReachesOnlyLineAims();
    void aCueAimIsOneFormationByPosition();
    void saveAsFormationKeepsTheRowsAndLinksTheLayer();
    void saveAsFormationOnTheCueAndWithNothingSet();
    void aLayerOfHungAndStandingGroupsIsOneLineFormation();
    void layersWithTheSameLineAimEachSpreadEndToEnd();
    void aSpreadChangeFadesOverTheCueFade();
    void formationResolveOrder();
    void formationTracksRowByRow();
    void formationSharedEditChangesEveryCue();
    void formationOnTheCue();
    void formationOnANonLineLayer();
    void formationSavesAndAnUnknownTypeLoads();
    void formationCommandWords();
    void aFormationPlaysOnTheUniverseAndSurvivesSaveAndLoad();

    // The command line's help; copy / paste
    void everyCommandWordHasHelpAndItsExamplesParse();
    void copyAndPasteCues();

    // P4: reusable layers and cues, Detach a list, Convert to tracking
    void reusableLayersAreLiveLinked();
    void reusableCuesInSeveralLists();
    void reusablesSaveLoadAndUndo();
    void detachAListToAPlainChaser();
    void convertToTrackingPlaysTheSame();
    void convertToTrackingSyntheticLists();
    void tidyRepeatsKeepsWhatPlays();
    void reuseDetachAndConvertTyped();

    // R1/R2: palette housekeeping (PaletteOps), Used by, one history
    void paletteOpsFoldersAnyType();
    void paletteOpsUndoBringsADeletedPaletteBack();
    void deletingAPaletteClearsEveryUse();
    void paletteUsageNamesCuesLooksAndScenes();
    void oneHistoryForTreeAndPalettes();
    void paletteCommands();

    // R3: the Looks section
    void aLookBakesToACollectionOfItsOwn();
    void looksNeverTrack();
    void aLookPlaysOverARunningListHtpLtp();
    void lookFoldersSaveLoadAndUndo();
    void hitsLiveAtAPlace();
    void adoptASceneAsALook();
    void recordLitTakesARunningLooksLayers();
    void lookCommands();
    void hitCommandMakesAndPlaysAHit();
    void aCuesHitsAreNumbered();
    void deletingAHitRenamesNoOther();
    void hitNumbersAreSavedAndRead();
    void hitsByNumberOnTheCommandLine();
    void hitForCueCommand();
    void anOlderLooksSectionKeepsItsName();
    void aFlashButtonPlaysAHitWhileHeld();

    // Answers 12-20 (2026-10-18)
    void oneRuleUpAndDownTheChain();
    void aChildDimmerDimsItsParentsColourWithoutADimmer();
    void previewPlaysWhatGoPlays();
    // Skipped cues (2026-10-21)
    void skippedCuesTrackAsIfNotThere();
    void aSkippedCueStillPlaysWhenJumpedToAndIncluded();
    void skippedCuesBakeToSkippedSteps();
    void skippedCuesSaveLoadAndUndo();
    void duplicateAndPasteListProductionReusableCue();
    /** Q38: move in black per list and per cue -- the decision matrix, the
     *  lookup the planner uses, save/load, undo, and an older reader. */
    void moveInBlackDecisionMatrix();
    void moveInBlackPerListAndCue();
    void moveInBlackSaveLoadUndo();
    void moveInBlackTyped();
    void skipAndUnskipTyped();
    void importAndConvertKeepTheSkip();
    // Text colours (2026-10-22)
    void textColoursInheritSaveLoadAndUndo();
    void textColoursAnOlderReaderIgnores();
    void textColourTyped();
    void colourFleshTypedByName();
    void colourGelsAndWhitesTypedByNumber();
    void textColoursAreMadeReadable();
    // Mutation gaps (2026-10-28)
    /** Between two tracked values on a fixture, the later cue's wins. */
    void theLaterTrackedValueWinsOverAnEarlierOne();
    /** previewChanged() fires when what the preview plays changes, only. */
    void previewChangedOnlyWhenWhatPlaysChanges();
    /** Every word for a record source parses; nonsense doesn't. */
    void recordSourceStrings();
    /** effectKind() is empty for a non-effect, "Other" for a bare effect. */
    void effectKindIsForEffectsOnly();

    /** An effect's fade set in one use of a reusable layer is every use's,
     *  and an edit in another use does not wipe it. */
    void reusableLayerEffectFadeIsEveryUses();
    /** A None effect look saves its fades and reloads as it was. */
    void noneEffectLookKeepsItsFadesOnReload();
    /** A show saved before an effect's fades were shared: its reusable's
     *  uses keep their own fades through loading and every edit after. */
    void olderShowsReusableUsesKeepTheirFades();
    /** Show Review CUE-18 names such a reusable and its cues; its Fix
     *  makes the fades one, one undo step, shared from then on. */
    void ownFadesAreReviewedAndShared();
    /** A reusable cue's use keeps each layer's own fades when another use
     *  gets a layer inserted at the top, its layers reordered or deleted. */
    void reusableCueLayersKeepTheirOwnFadesWhenUseOneIsRearranged();
    void aLookHasItsOwnDelayAndCurve();

private:
    /** A reusable layer "Wash" in cues One (l1) and Two (l2), an effect
     *  faded in over 3 s, saved and loaded with use 2's fade made 4 s (an
     *  older build's show). Its id; invalid if the XML wasn't as expected. */
    quint32 olderShowWithOwnFades(quint32 *c1, quint32 *l1, quint32 *c2, quint32 *l2, ShowTree::Look *fx);
    /** What a dry run of the import on a show file found (importARealShow). */
    struct DryRun
    {
        struct Played
        {
            QString list, cue;
            int lit = 0, differ = 0;
        };
        bool loaded = false;
        int lists = 0, cues = 0;
        int differ = 0;             //!< channels, imported vs the chaser, all cues
        int convertedDiffer = 0;    //!< channels, converted vs imported
        int staticDiffer = 0;       //!< channels, the import report's own check (W0)
        int showDefinitions = 0;    //!< fixture definitions used from the show
        QList<Played> played;
        QStringList mixedIncludes;
        QStringList problems;
    };
    DryRun dryRunImport(const QString &path);
    /** The show at @a path loaded as App opens it (keep a HomeAway alive). */
    bool loadShowFile(const QString &path, DryRun &run);
    DryRun dryRunLoaded(DryRun run);
    /** HOME pointed at @a path while it lives: the user folder out of the way. */
    struct HomeAway
    {
        explicit HomeAway(const QString &path);
        ~HomeAway();
        QByteArray home, profile;
    };
    QList<QByteArray> playEveryStep(Chaser *c);
    /** Upgrade this show (§3.7) on a copy of @a path: every cue-list chaser
     *  (all chasers, @a cueListsOnly false) imported in place and its raw
     *  scenes captured, grouped into one undo step, then undone, redone and
     *  undone again; problems listed (empty: XML-equal each way). */
    QStringList upgradeAsOneStep(const QString &path, bool cueListsOnly, int *steps);
    /** W5 on a real show: what bridgeDanceHysteria / bridgeTheSampleShow found. */
    struct Bridge
    {
        int lists = 0, cues = 0, opaqueBefore = 0, opaqueAfter = 0, filed = 0;
        int differImported = 0, differCaptured = 0, captured = 0, scenesCaptured = 0;
        bool restoredEqual = false;
        QStringList problems;
    };
    Bridge bridgeAShow(const QString &path, bool cueListsOnly);

    quint32 dimmer(int level, const QString &name);
    quint32 colour(const QString &name);
    FixtureGroup *group(const QString &name, const QList<quint32> &fixtures);
    /** A show with one of every kind of word the command line takes. */
    ShowTreeCommand::Context completionShow();
    QHash<quint32, uchar> settle(int ticks = 10);
    void tick(int n = 1);
    void go(Chaser *c);
    void stopAll();
    QList<QHash<quint32, uchar>> playAll(Chaser *c);

    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
};

#endif
