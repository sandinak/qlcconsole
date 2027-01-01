/*
  Q Light Controller Plus
  contextmenus_test.h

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

#ifndef CONTEXTMENUS_TEST_H
#define CONTEXTMENUS_TEST_H

#include <QObject>
#include <QList>

class Doc;

/* The right-click canon (docs/design/CONTEXT_MENUS.md): the builder's
   sections and checks, and every migrated menu built in every place it
   opens -- a fixture group and a fixture give the same items, in the same
   order, wherever they are right-clicked. Drift fails here. Offscreen. */
class ContextMenus_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void removingAFollowedLightAsksWhere();
    /** A Fixture Group cues use: taking lights out asks first and names the
     *  cues, adding goes ahead and says so, with Undo */
    void editingAGroupSaysWhichCuesChange();
    /** "Effects run across", set on the group itself */
    void effectsRunAcrossTheStageOrItsGrid();
    void sectionsLayOutInOrderWithOneSeparatorBetween();
    void theCanonCatchesDrift();
    void titleCase();

    /** The whole menu, submenus and what is greyed included, is the same in
     *  every place for the same selection: one light, several, mixed types,
     *  either kind of group, several groups, a group and a light */
    void theSameSelectionHasTheSameMenuEverywhere_data();
    void theSameSelectionHasTheSameMenuEverywhere();
    void removalsAreAtTheBottomInRed();
    void aFixtureGroupHasOneMenuEverywhere();
    void oneGroupMakesANewGroup();
    void whatHoldsItHasItsUnlockEverywhere();
    void whichGroupsTheLightsAreIn();
    void fixturesAndGroupsMakeANewGroupEverywhere();
    void aFixtureHasOneMenuEverywhere();
    /** What a light is, in words, over its menu (2026-12-28): from the rig
     *  view, one light and several, patched or not, whose, and on what */
    void aLightsMenuStartsWithWhatItIs();
    void severalLightsAreAddedUpOverTheirMenu();
    /** UX-72: Locate is greyed on a hazer, and says why */
    void locateIsGreyedOnAHazerAndSaysWhy();
    void theFixtureGroupItemsWork();
    void buildMenusFollowTheCanon();
    void theLibraryMenusFollowTheCanon();
    void thePlotMenusFollowTheCanon();
    void theFunctionsTabFollowsTheCanon();
    /** vc-context-menu: a function in the Functions tab has the function menu */
    void theFunctionsTabUsesTheFunctionMenu();
    /** vc-context-menu: the Virtual Console's right-click menus */
    void theVirtualConsoleMenusFollowTheCanon();

    void aPaletteHasOneMenuEverywhere();
    void severalPalettesDuplicateInOneStep();
    void aLookRowPutsItsOwnItemsOnTop();
    /** "no delete effect" (2026-12-24): what is set on a row can be deleted */
    void aLookRowHasADelete();
    /** vc-context-menu: a line row's ⋯ and the cue's Line ⋯ */
    void aLineRowFollowsTheCanon();
    void aFunctionHasOneMenuEverywhere();
    void aSceneMenuHasRecordAsACue();
    void aLayerHasOneMenuEverywhere();
    /** New ▸ + Layer on a cue, + Hit in the toolbar's More (2026-12-24) */
    void whatTheTreeMakesIsInBothMenus();
    void aCuesMenuFoldsHowItPlays();
    void keysMoveACueUpOrDown();
    void aCarriedInLayerOffersTheTrackOps();
    void theShowTreeMenusFollowTheCanon();
    /** Q310/Q325: Assign to Control…, one item per thing */
    void oneAssignItemPerThing();
    void theRigViewFollowsTheCanon();
    void testFixtureNeverDoesNothing();
    /** With QLC_SHOT_DIR: the VC widget and canvas menus, a line row's ⋯
     *  and the Functions tab's menu over their place, at three sizes */
    void migratedMenuShots();
    void stepsAndMembersHaveTheFunctionMenu();
    void theHeadLayoutMovesWhatIsPicked();
    void everyMenuKeepsTheLaws();
    /** A GO on a board, the next page or another look while a menu is open */
    void aMenuShutsWhenWhatItIsForGoes_data();
    void aMenuShutsWhenWhatItIsForGoes();

private:
    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
    quint32 m_groupA = 0;
    quint32 m_groupB = 0;
};

#endif
