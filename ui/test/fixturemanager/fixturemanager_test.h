/*
  Q Light Controller Plus - Test Unit
  fixturemanager_test.h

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

#ifndef FIXTUREMANAGER_TEST_H
#define FIXTUREMANAGER_TEST_H

#include <QObject>

class Doc;

class FixtureManager_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** ⌫ / Delete on the fixtures list deletes the selection, asking first
     *  (wfaudit2: as in the Show Tree, Build and the Library); No keeps it,
     *  and a key in a rename's editor is the editor's. */
    void theDeleteKeyDeletesTheSelectionAskingFirst();

    /** Right-clicking the Inventory root must offer inventory actions, and NOT
     *  the generic "Add fixture..." (which patches, and asks for a universe). */
    void rightClickOnInventoryOffersInventoryActionsNotAGenericAdd();
    /** ...while the same click on the Universes root still offers the normal add. */
    void rightClickOnUniversesStillOffersAFixtureAdd();
    /** The toolbar's plain "Add fixture" with the Inventory root selected stages
     *  the fixture instead of asking for a universe and address. */
    void addFixtureWithInventorySelectedStagesIt();

    /** A patched fixture's right-click offers Return to inventory; a staged one's does not. */
    void returnToInventoryIsOfferedForPatchedFixturesOnly();
    /** Confirming it releases the fixture's address and keeps the fixture. */
    void returningToInventoryReleasesTheAddress();

    /** Right-clicking a manufacturer or model folder in the inventory offers to
     *  patch every staged fixture beneath it. */
    void rightClickOnAnInventoryFolderOffersToPatchWhatIsInIt();
    void choosingReturnToInventoryFromTheMenuReleasesIt();
    void choosingAddToInventoryFromTheMenuStagesAFixture();
    void choosingPatchFromTheMenuPatchesThoseFixtures();
    void aNetworkFixturesInfoStatesItsConnection();
    /** A 0 lens / 0 pan-tilt definition shows the default, marked assumed. */
    void aZeroLensDefinitionSaysItsFigureIsAssumed();
    void theInventoryActionsFollowTheAddAction();
    void editingAStagedFixtureKeepsItStaged();
    void deletingInventoryFixturesUpdatesTheFolderCounts();

    /** Deleting a fixture that lives under a universe folder (the
     *  Fixture Manager tree's default shape) must actually remove its
     *  row, not just the underlying Doc object. */
    void deletingAFixtureRemovesItsRowUnderItsUniverse();
    /** A deleted group's row goes, in a folder too, and with it the page. */
    void deletingAGroupRemovesItsRow();
    /** Delete says what goes, what uses it and that Undo brings it back. */
    void theDeleteQuestionNamesWhatUsesIt();
    /** Deleting a light and a group is one step, on the rig's Undo and on
     *  the Show Tree's: undone from either, once. */
    void deletingIsOneUndoStepOnBothHistories();
    /** Return to Inventory gives the addresses back on Undo. */
    void returnToInventoryIsAnUndoStep();
    /** Clicking a fixture group opens its layout editor. */
    void selectingAGroupOpensItsLayoutEditor();
    /** Integration test for the fixture-group workflow: create two groups
     *  through the real "New Fixture Group" dialog (the shared factory
     *  Fixture Manager, the Programming tab and the Studio all use), open
     *  one's real layout editor by selecting it (as
     *  selectingAGroupOpensItsLayoutEditor() already proves opens it),
     *  click a real empty cell to set where the next paste lands, paste
     *  the other group in as a block through the real "Add group as
     *  block..." button's own handler and its real picker dialog, then
     *  move that block as a unit and confirm every head landed exactly
     *  where the geometry says. */
    void populatingAndMovingAFixtureGroupBlockThroughRealUi();
    /** The sibling workflow test above deliberately anchors its paste on an
     *  empty cell to sidestep collision behaviour (see its own step-5
     *  comment). This test asks the question directly: paste a block
     *  anchored so it lands on a cell another fixture already occupies, and
     *  confirm what actually happens to the occupant. */
    void pastingABlockOntoAnOccupiedCellOverwritesTheOccupant();
    /** The real UI gesture for moving a sub-group is a mouse drag, which
     *  internally builds a genuine QDrag/QDropEvent session
     *  (FixtureGroupEditor::startCellDrag()) -- a materially bigger, riskier
     *  thing to fake under offscreen QTest than synthetic mouse events (no
     *  window manager, no real drop target to negotiate with). This drives
     *  the real Drop branch of eventFilter() with a synthetic QDropEvent
     *  instead, exercising its actual dx/dy-from-drop-position math and
     *  canMoveHeads() guard while skipping QDrag::exec() itself. */
    void draggingASubGroupBlockMovesItThroughTheRealDropPath();

    /** Group tools: similar fixtures are the same definition and mode;
     *  similar groups share a folder and a make-up. */
    void similarFixturesAndGroupsFollowTheirRules();
    /** Select All Similar is offered on a selection and selects, in the tree,
     *  the groups alike and the fixtures alike (inside a group: its own). */
    void selectAllSimilarSelectsTheRowsAlike();
    /** Move to Folder lists the folders in use and New Folder…, and files the
     *  groups there -- a new folder inside the one they are in. */
    void moveToFolderMenuFilesGroups();
    /** Create Group(s) from Selection files the groups in the folder the
     *  selection was made in. */
    void createGroupFromSelectionStartsInTheCurrentFolder();
    /** Group ▸ in the right-click menu starts with a new group of what is
     *  picked, in a show with no groups too, and it makes one. */
    void theGroupSubmenuMakesANewGroup();
    /** The same tools on DanceHysteria-0.6's 50 groups, in the Fixture
     *  Manager and Build's Groups & fixtures list. */
    void groupToolsOnARealShow();
    /** ⌘N: Add Fixture…, whatever is selected; nothing in Operate */
    void newHereIsAddFixture();
    /** Each group row's Used column: the count, a dim dash for none. */
    void theUsedColumnCountsWhereAGroupIsUsed();
    /** Its tooltip lists the uses by kind, ten, then "and N more"; a
     *  double-click on the count opens the whole list. */
    void theGroupsColumnCountsTheGroupsALightIsIn();
    void theUsedColumnTooltipListsByKind();
    /** A scene deleted drops the count on the row (no reopening the tab). */
    void benchTheUsedTooltipAndWindowSayTheirWords();
    void theUsedColumnFollowsADeletedScene();
    /** Shots of the Fixtures tab with groups in use and not (QLC_SHOT_DIR). */
    void usedColumnShots();
    /** Output Rules…: a group's members with mixed rules (tri-state), the
     *  Fixture Manager's and Build's menus, the row's tooltip. */
    /** Duplicate, a new group and a group renamed: each one ⌘Z on the
     *  rig's history, and ⇧⌘Z does it again. */
    void duplicateNewGroupAndRenameAreUndoSteps();
    /** The tree stays where it was across a duplicate, ⌘Z, ⇧⌘Z and a rename
     *  undo; the row the step touched is current and in view. */
    void duplicateAndUndoKeepTheViewAndSelectTheRow();
    void renameUndoSelectsTheGroupAndKeepsExpansion();
    /** Several rows, or an Inventory folder, picked: the page beside the list
     *  says what they are and has the next steps as buttons, by the names of
     *  the right-click menu; it was "8 items selected" and nothing else. */
    void whatIsPickedSaysWhatToDoNext();
    /** Greyed at Student, the toolbar's Add says so on hover. */
    void aGreyedAddSaysWhy();
    /** Operate: the patch is locked on Fixtures (bar, greyed controls, the
     *  sentence as their tooltip, the Design button); none of it in Design. */
    void operateLocksTheFixturesTab();
    void theShowsLockHoldsInDesign();
    void rigHistoryWaitsForDesignAndEndsWithTheShow();
    void outputRulesForFixturesAndGroups();
    void editDefinitionForFixturesSharingOne();
    /** A show read rebuilds each list once, not once per fixture (0.5.1). */
    void aShowLoadBuildsEachListOnce();
    /** The group menu's actions are replaced, not piled up, on each
     *  refresh (TEST_MATRIX L4: 1,323 left per show open). */
    void theGroupMenuKeepsOneActionPerGroup();
    void stageLookIsOfferedInOperate();
    /** Q51: Plot Symbol ▸ ends with a Scenery section holding Curtain */
    void stageLookMenuHasAScenerySectionWithCurtain();
    /** "the toolbar's Properties opens Fixture Properties for several
     *  fixtures": two selected, one editor, OK sets both. */
    void toolbarPropertiesEditsEverySelectedFixture();
    /** "Plot Symbol ▸ in Operate: it changes only the picture": the symbol
     *  changes (one rig undo step on the plot), the show's output does not. */
    void plotSymbolInOperateChangesOnlyThePicture();

    /** A drop on a circuit that is gone says so (wfaudit-silent-failures) */
    void aRefusedCircuitDropSaysWhy();

    /** Groups are listed by name while the tab sorts by address, and a sort
     *  clicked on the header is there at the next start (2026-12-23). */
    void groupsAreByNameUnderTheAddressSort();
    void aClickedSortIsKeptForTheNextStart();
    void remapIsRefusedOnAShowWithCues();
    /** Return in a group's Width or Height, nothing typed: no edit, so the
     *  show isn't marked changed (2026-12-31). */
    void returnInAGroupsSizeIsNoEdit();

private:
    Doc* m_doc;
};

#endif
