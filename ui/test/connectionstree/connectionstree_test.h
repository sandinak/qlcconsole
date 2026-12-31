/*
  Q Light Controller Plus - Test Unit
  connectionstree_test.h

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

#ifndef CONNECTIONSTREE_TEST_H
#define CONNECTIONSTREE_TEST_H

#include <QObject>

class Doc;

class ConnectionsTree_Test final : public QObject
{
    Q_OBJECT

private slots:
    void theListTakesTheHeightNotTheHeader();
    void theHintGivesWayBeforeRescan();
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    /* Construction and the rebuild contract */
    void byUniverseShowsOnlyTheUniversesInUse();
    void initial();
    void refreshLeavesEditingEnabled();

    /** The DMX map says "sending" only of a universe with an output here;
     *  one patched to nothing said it too. */
    void theMapSaysSendingOnlyWithAnOutput();

    /* Visibility gating -- a hidden tab must cost nothing */
    void timerOnlyRunsWhileVisible();
    void firstShowRescansAndRestartsTheClock();
    /** With the arrival scan off (startup, headless) a first show polls
     *  nothing; the next operator arrival once it is on polls once (pb3). */
    void arrivalScanWaitsForTheOperator();

    /* Rescan reaches every plugin, not just the ones with a dialog */
    void rescanReachesEveryPlugin();
    /** Patch a Universe Here (feedback) is on a feedback-capable line only. */
    void feedbackMenuItemOnlyOnAFeedbackLine();
    /** Send Feedback To / Remove Feedback on a universe row; undo restores. */
    void feedbackIsPatchedFromAUniverseAndUndone();
    /** An input on a MIDI-like line pairs its own output; a network one never. */
    void inputPairsItsOwnOutputAsFeedback();
    /** The universe pane has a Slot row; it is the Universes toolbar's Slot, undoable, saved. */
    void thePaneSetsTheSlotLikeTheToolbar();
    /** Everything the Universes tab offers for a universe is also in Connections ▸ Devices (UX-83). */
    void theUniversesTabHasADevicesCounterpart();
    /** Every branch says what it is, and an empty one says why (UX-82, UX-84); sample and empty show. */
    void everyConnectionsBranchIsExplained();

    /* Which lines are worth showing */
    void unpatchedLineIsHiddenByDefault();
    void hardwareLineIsShownWithoutAPatch();
    void newlyAppearedLineIsShown();
    void showUnusedRevealsEverything();

    /* Discovered and hand-declared targets */
    void discoveredDeviceAppearsUnderItsLine();
    void manualTargetIsRendered();
    void discoveredTargetWinsOverManualOne();
    void manualTargetPortsAreRendered();

    /* Labels */
    void lineAliasIsShownOnTheRow();
    void anAbsentInputDeviceIsShownNotConnected();
    void aControllerSlotListsItsDevices();
    void testControllerOpensThePictureOnIt();
    /** Controller jobs: two of one model told apart by their ports as rows
     *  of Control ▸ Control Surfaces…, each with its own jobs, saved on this
     *  computer; Test This Controller; an unplugged one still listed. */
    void testControllerJobsAreSetFromIt();
    void aConnectedPadTakesItsKindsLine();
    void targetAliasIsShownOnTheRow();

    /* Default expansion and its memory */
    void defaultExpansionStopsBelowTheInterface();
    void operatorExpansionSurvivesRebuild();

    /* The "still searching" banner */
    void bannerHidesOnceSomethingIsHeard();

    /* Repointing an existing patch */
    void retargetWritesTargetOntoTheExistingPatch();
    void aBoardPatchedWhereAnotherWasTakesItsLampsWithIt();
    void retargetToBroadcastRemovesTheParameters();

    /* Plugin parameters previously reachable only from Overview */
    void patchParameterDistinguishesAbsentFromZero();
    void setPatchParameterWritesOutputAndInputPatches();

    /* Bulk retarget across a selection */
    void selectedUniversesRejectsAMixedPluginSelection();
    void selectedUniversesDeduplicatesFannedOutUniverses();
    void onlyTheNameIsEditedAndASelectedUniverseShowsWhatItSends();
    /** "why does the connections set jump every time I select a universe ..
     *  I cant select and patch cause it jumps" */
    void aRefreshKeepsTheSelectionAndThePlace();
    void noRefreshUnderAnOpenMenu();
    void bulkRetargetNumbersPortsUpwardAndIsOneUndoStep();
    /** Unpatching the stop's input, then Cancel on the warning: the patch and
     *  the previous undo step are both kept (PatchUndo holds one step). */
    void cancelledUnpatchKeepsThePreviousUndoStep();
    /** Two universes may share a NIC, but not a node port. */
    void twoUniversesCannotTargetTheSameNodePort();

    /* Patching and unpatching several selected universes at once
       ("when I select a group to patch or unpatch from the universes
       listing in connection it doesn't work") */
    void selectionRemembersTheOrderUniversesWerePicked();
    void multiPatchPutsThemOnTheDevicePortsInPickedOrder();
    void multiPatchSkipsAPortAnotherUniverseHolds();
    void multiUnpatchRemovesEveryOneInOneStep();

    /* 0.3.1 (k): QLC+ 4's Add and Remove input profile, beside Edit */
    void inputProfilesCanBeMadeAndDeleted();

    /* Reachability probing */
    void rescanProbesUnheardTargetsOnly();
    void rescanProbesAddressesNamedByPatches();

    /* Live input activity */
    void inputActivityTintsTheUniverseRow();

    /* Capabilities that used to live only in the Detailed tab */
    void passthroughIsReadableAndSettableHere();
    void protocolRowCarriesThePluginDescription();

    /* Tooltip rendering */
    void propertyTooltipRendersPairs();
    void deviceRowCarriesItsPropertiesAsATooltip();
    void deviceNeedingAttentionSaysSoOnItsRow();
    /** "why is there no patched folder in the connections view?" -- By
     *  universe: all of them, in order, each saying where it goes. */
    void byUniverseListsEveryUniverseWithWhereItGoes();

    /* Output problems a plugin reports (QLCIOPlugin::outputProblems()):
       on the row, in both views, and in the footer -- and gone once fixed. */
    void outputProblemsShowOnTheRowAndClear();
    void outputProblemsReachTheFooterOncePerProblem();

    /* A click or the periodic rebuild never scrolls the list sideways. */
    void clickingARowDoesNotScrollSideways();

    /* A target address is picked from the ports visible on the interface. */
    void targetPickerListsFreePortsFirst();
    void retargetOffersTheVisiblePortsWithTheCurrentOne();

    /* "port" is the node's socket, "universe" its port-address: everywhere. */
    void portAndUniverseReadTheSameEverywhere();

    /* Re-patching asks the interface again, the current one preselected. */
    void repatchAsksTheInterfaceAgain();

    /* The device view and the universe list show the same patches. */
    void bothViewsListTheSameTargets();
    void offlinePatchesShowKeptNotUnpatched();

    /** Connections' Ctrl+N adds a universe, Ctrl+D deletes the last one,
     *  and Undo Patch Change (Ctrl+Z there) puts either back */
    /** Operate: the patch is locked on Connections too. */
    void operateLocksTheConnectionsTab();
    void theShowsLockHoldsInDesign();
    void ctrlNAddsAndCtrlDDeletesAUniverseAndUndoPutsItBack();

    /* One connection window (ConnectionEditor): a double-click on a
       universe opens it, as right-click > Edit connection… does; patching
       a new universe and editing a patched one are the same window, the
       second filled in; Art-Net, sACN and a USB widget each show their own
       settings in it; OK is one undo step, Cancel changes nothing. */
    void doubleClickingAUniverseOpensNoWindow();
    void aUniverseOpensItsOwnPatchList();
    void theMapColoursChannelsByKindAndValue();
    void testModeSetsChannelsFromTheMap();
    void theMapHoverNamesFixtureModeAndChannel();
    void aUniversesMenuHasNoEditConnection();
    void byUniverseOutputSaysWhereEachProtocolGoes();
    void targetSaysOnlyWhereItGoes();
    void doubleClickEditsWhatTheCellShows();
    void columnsSavedBeforeTargetKeepTheirInputSide();
    void aTargetsNameDoesNotOutliveIt();
    void theUniverseGridSaysTheAddressUnderThePointer();
    void aWledNotSetUpSaysWhyOnItsUniverse();
    void connectionEditorPatchesANewArtNetUniverse();
    void offNetworkArtNetIpIsKeptAndSaysNotConnected();
    void outputCellNamesTheDestinationNotTheLocalIp();
    void deviceTreeNamesTheDestinationNotTheLocalIp();
    void offNetworkIpCommitsFromTheTreeCell();
    void aPatchOnAnAbsentInterfaceStillReadsAndEdits();
    void eachOutputLegReadsItsOwnDestination();
    void removeThisOutputTakesOnlyThatOne();
    void removeOutputFindsItAgainAfterACommit();
    void removeOutputRefusesWhenItReconnected();
    void broadcastAndUnicastNeverShareANetwork();
    void addAnotherOutputWaitsForSendTo();
    void duplicateOutputWarnsWithOneClickFix();
    void editingACopyOfADuplicatedOutputKeepsOne();
    void twoSacnOutputsAreNeverACopy();
    void removeWinsOverARefusedEditInThePane();
    void aNewNodeTakesTheFirstFreePortAddress();
    void anOutputRowsCellsAreFields();
    void aProtocolPickWithNowhereToSendOpensItsOwnRow();
    void darkListsAlternateBySubtleShade();
    void darkDisabledAndPlaceholderTextReads();
    void darkDisabledButtonTextReads();
    void darkThemeDisabledTextShots();
    void tooltipsReadAndStayUp();
    /** Review of a1164b8bc (independent): red on it */
    void aKeptLegIsLeftAsSavedByAnUnrelatedEdit();
    void aBroadcastKeptLegIsPatchedAgainOnlyOnAYes();
    void editingOneKeptLegLeavesTheOthers();
    void aShowWithAnAbsentInterfaceSavesAsItLoaded();
    void benchSendToAppliesWhenLeftAndHintsTheFirstFreePort();
    void pickingArtNetAppliesNothingUntilSendToSays();
    /** Review of c3e4ac31d (independent): red on it */
    void anOffNetworkIpSendsNothingUntilItsNetworkIsHere();
    void aKeptRecordIsFoundAgainWhenApplied();
    void reachStatusSaysNotConnectedForAVanishedInterface();
    /** Review of c54477406 (independent), V5: red */
    void r21r_editorLineChangeSendsNothingToTheDefault();
    void r21r_editorLineChangeSendsNoClosingFrameToTheDefault();
    void connectionEditorOpensFilledInForAPatchedUniverse();
    void connectionEditorSetsSacnSettings();
    void connectionEditorPatchesAUsbWidget();
    void connectionEditorRefusesATakenPortAndChangesNothing();
    void connectionEditorSetsAMidiInputsChannel();

    /* By universe carries the patch as columns, shown or hidden from the
       header's right-click and remembered; read-only, edited through the
       connection window (board Q153: the Overview sub-tab folded in). */
    void byUniverseColumnsShowHideAndAreRemembered();
    void byUniverseOutputSideIsWholeAndInputSideScrolls();
    /* By universe: the name (column 0) stays put while the list scrolls
       right, and is the row's own to click, rename and right-click. */
    void byUniverseNameStaysWhenScrolledRight();
    void clickingTheFrozenNameSelectsItsRow();
    void contextMenuOnTheFrozenName();
    void byUniverseColumnsReadThePatch();
    void severalSelectedTakeOneTransmitMode();

    /* Patching simpler (M996/M997): the interface follows the destination,
       a bare number is a universe, typing an IP is Send To; By universe
       edits in place and shows the selected universe's settings. */
    void portAddressTakesABareNumber();
    void interfaceFollowsTheDestination();
    void typingAnIpPicksSendToAndTheInterface();
    void aHandPickedInterfaceStaysChosen();
    void byUniverseShowsTheSelectedUniversesSettings();
    void byUniverseCellsEditThePatch();
    void byUniverseShots();
    /** With QLC_SHOT_DIR: the controller's right-click menu and File ▸
     *  Control Surfaces… on it (two of one model), its page and its test,
     *  at three sizes. */
    void controllerJobsShots();

    /* "Connections needs a search bar like the rest do": the search above
       the list hides what does not match, through the rebuild every few
       seconds, in both views; ⌘F goes to it. */
    void searchHidesWhatDoesNotMatch();
    void searchFindsADeviceInTheWiring();
    /* "also columns should be sortable .. specifically IP": a header click
       sorts By universe, Target's IP by number; again the other way, a
       third time number order; remembered. */
    void byUniverseSortsByIpAsNumbers();
    /* By a column on screen only, U by number; the search reads what is on
       screen, a protocol by its name and a node by its own. */
    void byUniverseSortsAndSearchesTheColumnsOnScreen();
    /* A search is for a name or an address: not Carries' counts, nor the
       "port 1" and "universe 0:0:0" of what Target says on hover. */
    void searchReadsNamesNotCounts();
    void byUniverseSortKeepsThePickAndHoldsThroughARebuild();

private:
    Doc *m_doc;
};

#endif
