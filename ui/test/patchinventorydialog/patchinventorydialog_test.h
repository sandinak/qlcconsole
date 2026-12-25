/*
  Q Light Controller Plus - Test Unit
  patchinventorydialog_test.h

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

#ifndef PATCHINVENTORYDIALOG_TEST_H
#define PATCHINVENTORYDIALOG_TEST_H

#include <QObject>

class Doc;

class PatchInventoryDialog_Test final : public QObject
{
    Q_OBJECT

private slots:
    void likeStructuresAreMatched();
    void init();
    void cleanup();

    void opensOnAProposalForEveryStagedFixture();
    void onlyTheGivenFixturesAreListed();
    void editingIntoACollisionFlagsItAndBlocksApply();
    void applyPatchesTheFixtures();
    void replanDiscardsEdits();
    void aGenericDimmersChannelsAreChosenHere();
    void aModeIsChosenFromTheDefinitionsModes();
    void modesTheFixtureCannotMoveToAreOfferedButDisabled();
    void aSceneThatSetsChannelsLocksTheChannelCount();

    void replanKeepsTheModesChosen();
    void changingOneRowsModeLeavesTheOthers();
    void aSingleModeFixtureShowsItsModeAsText();
    void aCollisionWithTheShowIsFlaggedToo();
    void newUniversesAndNotesAreSpelledOut();
    void problemsDuringApplyAreReported();

    void nearestNodeProposalsShowWhereTheyGoAndApply();
    void untickingNearestNodeProposesFirstFit();
    void applySendsTheUniverseToItsNode();
    void aNodeOffEveryInterfaceIsNeverSentTo();
    void aMalformedNodeAddressIsNeverSentTo();
    void broadcastIsTheInterfacesNotTheLastOctet();
    void theNarrowestNetworkIsTheInterface();
    void anSacnNodeGetsSacnUnicast();
    void anUnmovedFixturesUniverseIsSentToo();
    void undoTakesTheNodeOutputsAway();
    void aUniverseOnTwoNodesGoesToNeither();
    void applyLeavesWhatItCannotAimAndSaysWhy();
    void applyNeverChangesAnOutputSomebodySet();
    void aHandEditedUniverseDropsTheProposedPort();
    void aNetworkFixtureWithNoIpOpensNoOutput();
    void aNetworkFixtureGoesOutOnItsOwnNetwork();
    void aNetworkFixtureOffEveryInterfaceIsNeverSentTo();
    void aMalformedOrBroadcastFixtureAddressIsNeverSentTo();
    void aUniverseOnANetworkFixtureAndANodeShowsWhatApplyDoes();
    void aRowApplyWillNotMoveSetsNoOutput();
    /** A re-aim whose line's network cannot be told (interface down) is
     *  refused: a broadcast address would get through unchecked */
    void aReaimOnALineWithNoKnownNetworkIsRefused();
    /** A re-aim out a VPN line (lineForUnicast() skips it) is refused */
    void aReaimOutATunnelIsRefused();
    /** Two lines on one network (Wi-Fi and Ethernet): a re-aim out the
     *  second is made, not refused as "not the interface" */
    void aReaimOnOneOfTwoLinesOnTheSameNetworkIsMade();
    /** An output already aimed at the fixture is not "Shared": nothing is cut */
    void anOutputAlreadyAimedThereIsNotCalledShared();
    /** A universe's output is not re-aimed at a moved fixture while it
     *  still feeds other fixtures; the summary says so */
    void aReaimNeverCutsWhatElseTheUniverseFeeds();
    void aSecondPatchAtTheIpDoesNotHideTheCut();
    /** The patch's one undo puts a re-aimed output's old outputIP back */
    void undoingAReaimPutsTheOldAddressBack();
    void oneUndoOnThePlotTakesThePatchAndEveryOutput();
    void withNoNodesOnThePlotThereIsNothingToTick();

    // Re-addressing fixtures that are already patched
    void patchedFixturesStartWhereTheyAre();
    void placeMovesTheSelectionAsABlock();
    void placePacksAroundTheOtherRows();
    void applyMovesABlockOntoItsOwnChannels();
    void aClashSaysWhereItWantedToBe();
    /** "an option on the patching window to do them incrementally": one
     *  universe each, counting up. */
    void placeCountingUpGivesEachTheNextUniverse();
    void universesArePickedByNameInNameOrder();
    void fitKeepsWhatIsThereAndFillsTheGaps();
    void whatHasNoRoomIsFlaggedAndCanCarryOn();
    void fitByChangingModesShrinksTheBiggestFirst();
    void theSameGroupLandsTheSameWayInNameOrder();
    void moversFirstThenByKind();

    /** With a venue applied that clashes, the summary line names it. */
    void aVenueClashIsNamedInTheSummary();
    /** "unable to repatch this .. apply doesn't enable" (2026-12-23): the
     *  row and the line by Apply name what holds the address, and one click
     *  takes the next free one. */
    void aConflictNamesWhatHoldsTheAddress();
    void aConflictWithTheVenueOrTheEndIsNamed();
    void nextFreeClearsEveryConflict();
    /** A removed fixture's addresses are free at once, here and in Fixture
     *  Properties. */
    void aRemovedFixturesAddressesAreFree();
    /** Fixture Properties: OK takes an address typed and not left, or stays
     *  open and says why it can't. */
    void okInFixturePropertiesTakesATypedAddress();
    void theModeColumnFitsItsLongestName();
    void theIntroIsWholeAtTheSmallestSize();

private:
    Doc *m_doc;
};

#endif
