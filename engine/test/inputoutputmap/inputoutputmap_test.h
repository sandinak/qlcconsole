/*
  Q Light Controller Plus - Unit test
  inputoutputmap_test.h

  Copyright (c) Massimo Callegari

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

#ifndef INPUTOUTPUTMAP_TEST_H
#define INPUTOUTPUTMAP_TEST_H

#include <QObject>

class Doc;
class InputOutputMap_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void initial();
    void pluginNames();
    void pluginInputs();
    void pluginOutputs();
    void configurePlugin();
    void inputPluginStatus();
    void outputPluginStatus();
    /** A patch naming a plugin line this machine doesn't have is reported,
        so the UI can say the rig won't output instead of failing silently. */
    void danglingOutputPatchDetected();
    /** A patch inside the plugin's real line count is not reported. */
    void validOutputPatchNotFlagged();
    /** A patch naming an interface identity (an ArtNet IP, say) that the
     *  plugin does not currently offer must not silently trust the numeric
     *  index alongside it -- that index may still be in range on THIS
     *  machine and point at a completely different real interface. It
     *  should go pending instead: reported, inert, mapping preserved. */
    void unresolvedInterfaceIdentityGoesPendingNotWrongIndex();
    /** "None" is OutputPatch::outputName()'s own sentinel for "no line was
     *  ever resolved", not a real interface identity -- it must not be
     *  mistaken for one and sent pending. */
    void noneSentinelDoesNotGoPending();

    /* Two boards of one name are two lines (the name alone is not a line) */
    void sameNameBoardsPatchTheirOwnLines();
    void sameNameBoardsSurviveSaveLoad();
    void aNameOnlyShowOpensTheFirstOfTheName();

    /* Patches follow the network, and are never lost offline */
    void offlineShowSavesPatchesByteIdentical();
    /** A network patch with no identity ("None" and a line number) is not
     *  bound to whichever interface has that number here: it follows its
     *  target, or stays offline, and is saved as it came (TEST_MATRIX C7). */
    void aNetworkPatchWithOnlyALineNumberIsNotGuessed();
    void offlinePatchIsInertAndListed();
    void wledBackupsKeptOfflineUnchanged();
    void aRoomOutputIsNotReachedOverAVpn();
    void tunnelInterfacesAreRecognised();
    void followsNetworkToAnotherMachine();
    void followsRoutedPath();
    void defaultRouteIsNotTheShowNetwork();
    void storedNetworkResolves();
    void offlinePatchReconnectsWhenNetworkAppears();
    void userUnpatchOfflineRemovesIt();
    void inputDeviceGoesAndComesBack();
    void inputDeviceFollowedToANewLine();
    void inputDeviceAbsentAtLoadAttachesWhenItAppears();
    void inputOnANonDevicePluginIsLeftAlone();

    // Controller slots: one input, any of several devices
    void slotUsesTheFirstConnectedDevice();
    void slotNoneConnectedKeepsTheFirstOffline();
    void slotSavesAndLoads();
    void singleDevicePatchSavesAsBefore();
    void slotMapsControlsByRole();
    void theSecondPadOfASlotDrivesTheInputAndNoOtherDoes();
    void slotMappingLatency();
    void slotAnyGameController();
    void slotOfferAndAdopt();
    void slotHandPatchDropsIt();
    void slotRemoveAndMove();
    void stockGamepadInputProfiles();
    void inputAndFeedbackKeptOffline();
    void missingPluginKept();
    void routeLookupLoopback();

    /* The rig network transmit gate */
    void rigNetworkParsing();
    void rigNetworkHeldOffTheRigNetwork();
    void rigNetworkHeldPatchResumesOnTheRigNetwork();
    void rigNetworkLivePatchAndSettingsHoldAndRelease();
    void rigNetworkNoneSetBehavesAsBefore();
    void rigNetworkLoopbackAndNonNetworkUnaffected();
    void rigNetworkDeviceTargetsFollowTheRoute();
    void rigNetworkSaveLoadRoundTrip();
    void rigNetworkSuggestedFromPatchesNotWritten();
    void rigNetworkDecisionRefreshedOnChangeAndTick();
    void cleanup();

    void universeNames();
    void addUniverse();
    void addUniverseInBlind();
    /** A universe thread opens no descriptor (no event loop wakeup pipe):
     *  a 79-universe show started with the computer's file table all but
     *  full aborted with "Cannot continue without a thread pipe". */
    void universeThreadsOpenNoDescriptors();
    /** A held-up GUI thread gets each universe's newest frame once, not a
     *  queue of every frame since; a frame made on it is never followed by
     *  an older one. */
    void aHeldUpGuiThreadGetsEachUniversesNewestFrame();
    void aConnectionThatIsOffSendsNothing();
    void review10_rigGateBackOnSendsTheClosingFrame();
    void everyRigCheckHoldsWithTheClosingFrameFirst();
    void review11_unplugReplugOneOfTwoComesBackOnItsOwnDevice();
    void review11_twoIdenticalDevicesUnplugReplugKeepTwoLines();
    void review11_keptPendingDoesNotCloseTheLineAnotherUniverseMovedTo();
    void h5_identicalNamesLoadOnTheirSavedLines();
    void n1_aShowOnlyUniverseHasNoHardwareOutput();
    void n1_undoCannotPutAShowOnlyUniverseBackOnUsb();
    void n2_markingALaserOnUsbLeavesEveryChannelSafeOnTheWire();
    void n2_markingAGroupHoldsOnceEveryFixtureIsSafe();
    void n2_aHoldOnASharedLineHoldsEveryPatchOnIt();
    void n3_aShowLoadedWithLasersOnUsbKeepsThemPending();
    void n4_aHoldComesBackByNameAsStock();
    void review15_aLaserUniverseIsNeverOnUsbThroughASwapUnmarkAndMark();
    void review15_n4AfterALoadHoldOpensByNameAsStock();
    void review15_teachingNeverOpensALaserUniverseOnUsb();
    void review15_aLaserUniversesFeedbackLineIsAllowedItsOutputHeld();
    void f3_aHoldWithNoNameWaitsOnItsLineNumber();
    void f4_aHandPatchOntoAHeldLaserInterfaceIsRefused();
    void f4_aLoadOntoAHeldLaserInterfaceIsKeptPending();
    void f5_onlyArtNetSacnAndWledMaySendToShowOnly();
    void r17n_aSharedLineIsHeldAlikeAtRuntimeAndOnLoad();
    void scope_aShowOnlyUniverseMaySendToAVisualiserHere();
    void r17n_heldPatchesSayWhy();
    void r18n_aNetworkHoldClosesOnlyThatUniverse();
    /** Review 19 (independent): red tests, see each */
    void r19_aFormerLaserLoadedByNameComesBackOnTheLineItShared();
    void r19_removingAHeldPatchStopsTheUniversesOpenOne();
    /** Review 20 (independent), finding 3 */
    void r20_removingOneOfTwoOpenLegsStopsTheOther();
    /** Review 21 (independent): red tests, see each */
    void r21_undoOfAReAimSendsTheClosingFrameToBroadcast();
    void r21_theLegLeftAfterItsSiblingIsRemovedSendsToItsOwnNode();
    void r21_siblingLegsNeverLeaveALineOpen();
    /** Pending leg round-trip and per-line parameters (found in the review of c54477406) */
    void r21r_undoKeepsAPendingLegAndTheOthersTarget();
    void r21r_twoLegsOnTwoLinesEachKeepTheirTarget();
    void r21r_anOldShowWithTwoLegsLoadsAndSavesTheSame();
    /** Review of c54477406 (independent): red tests, see each */
    void r21r_venueSwitchSendsNoClosingFrameToTheDefault();
    void r21r_clearingTheFeedbackTargetKeepsTheOutputOnItsNode();
    void r21r_removingFeedbackOnTheOutputsLineKeepsTheOutputOpen();
    void r16_fixtureRemapLeavesALaserUnheldOnUsb();
    void r16_holdingADanglingPatchKeepsIt();
    void r16_patchingTwoLasersOntoUsbClosesWithBothSafe();
    void r16_noOrdinaryUniverseRenumbersOntoAHeldLaserInterface();
    void r17_aSharedLineHoldLeavesTheFoggerOnTheWire();
    void r17_anOrdinaryUniverseKeptOffASharedLineNeverComesBack();
    void r17_aFailedN4KeepsReservingWithNoLaserLeft();
    void r18_aSharedLineHoldSendsTheClosingFrame();
    void r18_aFormerLaserOnASharedIdenticalUsbLineComesBack();
    void removeUniverse();
    void universe();
    void profiles();
    void setInputPatch();
    /** Unpatched by name (no plugin, a valid line), then patched again:
     *  the patch left with no plugin is not dereferenced. */
    void repatchAfterUnpatchByName();
    void setOutputPatch();
    void setMultipleOutputPatches();
    void slotValueChanged();
    void slotConfigurationChanged();
    void loadInputProfiles();
    void inputSourceNames();
    void profileDirectories();
    void claimReleaseDumpReset();
    void blackout();
    /** An output made while Blackout is on starts dark */
    void blackoutHoldsForANewOutput();
    void grandMaster();

    /* Fork: operator-supplied labels, hand-declared targets, and the input
       conflict query the connections tree warns from. */
    void targetAliases();
    void lineAliases();
    void manualTargets();
    void manualTargetPorts();
    void universesWithInputOn();
    void aliasesAndTargetsSurviveSaveLoad();
    void networkServerSurvivesASave();
    void universeIdAlwaysEqualsItsArrayIndex();
    /** Teaching mode holds network output until the teacher lets it through */
    void teachingHoldsNetworkOutput();
    void teachingHoldsUsbOutput();
    /** Rehearse (Q445) holds real output as Teaching does, and its end
     *  leaves every patch as it was: open ones open, a Teaching show's
     *  still held for Teaching */
    void rehearsalHoldsAndRestoresOutput();
    void heavyInputIsHandedOverOncePerUniversePerFrame();
    void beatsThatComeInTogetherLeaveTheTempo();
    void unpatchingAUniverseKeepsTheOthersOutputSettings();
    /** Opening a show never moves the list a tick is copying. */
    void loadingNeverWritesTheUniverseListUnclaimed();
    /** A move of the Grand Master is said, whatever the timer is doing. */
    void aMovedGrandMasterIsAlwaysSaid();

private:
    Doc* m_doc;
};

#endif


