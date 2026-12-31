/*
  Q Light Controller Plus - Test Unit
  showtreeworkbench_test.h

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

#ifndef SHOWTREEWORKBENCH_TEST_H
#define SHOWTREEWORKBENCH_TEST_H

#include <QObject>
#include <QList>

class Doc;

/* W3 (docs/design/WORKFLOW_DESIGN.md §3.4): a Show Tree cue opened in the Workbench,
   docked in the tree -- the TreeCueStack back end, the dock and ↩. */
class ShowTreeWorkbench_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /** A cue docks the Workbench in place of the page: own layers and,
     *  grey, what tracks in, each attribute a row with where it comes
     *  from; the cue plays in context. */
    void openShowsTheCue();
    /** A value dropped on a layer changes the output at once; Undo and
     *  Redo (the tree's) take it back and put it back, the rows follow. */
    /** Docked: the add bar's width floor must not starve the editor. */
    void theDockedEditorIsNotStarvedByTheAddBar();
    void editUndoRedo();
    /** A cue's one-off value (a level, "A one-off value of this cue")
     *  changed in the Look Editor is one undo step on the shared history:
     *  Undo puts the value and the stage back, Redo again. Two layers'
     *  Dimmer rows selected: one change sets both, one Undo puts both back. */
    void aCuesOneOffValueIsAnUndoStep();
    void theDockedLayerMenuReleasesAndSetsTheCueMode();
    /** Carried-in rows: not removed, cleared or moved; a value set on one
     *  makes it the cue's own (the tree's rule). */
    void lookRowsDragToAnotherLayer();
    void trackedRowsReadOnly();
    /** The tree's own pages are lent to the editor pane; a value with a
     *  palette edits in the Look Editor. */
    void editorPane();
    /** ↩ Show Tree: the page back, the cue and the layer selected. */
    void backKeepsSelection();
    /** Build's Workbench is lent and given back loaded as it was; Build
     *  works after; leaving the tab hands it back and coming back docks. */
    void buildAfterHandBack();
    /** `wb`, double-click, ✎, following the tree. */
    void waysIn();
    /** Solo: only the selected layer plays; off, the cue in context. */
    void solo();
    // Solo isolates lights: a curtain the cue has open stays open.
    void soloLeavesTheCurtainAlone();
    /** REGRESSION GUARD (2026-11-01, "what happened to our solo and play
     *  buttons"): Play and Solo are there, enabled, and change the output
     *  on every step a user takes -- a cue, a layer, another layer,
     *  another cue -- on the tree's own pages AND in the docked Workbench.
     *  The pages never had them (only the docked Workbench did, since
     *  4984db0be), so a cue opened the usual way had none. Don't delete. */
    void soloAndPlayStayAvailable();
    /** Replay on the cue's and the layer's page, in the right-click menus
     *  and in the docked Workbench (Solo too): the end of the cue before,
     *  then what is picked. Greyed in Operate. */
    void replayIsOnThePagesTheMenusAndTheWorkbench();
    /** Operate: only the run is live -- Play and Solo stay in view, greyed,
     *  saying why (the docked Workbench hid Play), on the pages and docked. */
    void soloAndPlayGreyInOperate();
    /** A ▣ layer opens in the Workbench (↩ back to the cue); + EFX is one
     *  tree step with its function. */
    void opaqueLayersAndAddNew();
    /** ⌘N with the focus in the docked Workbench: a cue there makes the
     *  tree's next cue (the Workbench follows to it); a collection opened
     *  there gets a new scene layer -- each one undo step. */
    void newHereInTheDockedWorkbench();
    /** Esc backs out (shortcuts.md): a colour palette double-clicked open
     *  in Build ▸ Palettes goes back to the page that was showing, the
     *  rows' selection and the edit kept -- from the list, from the Look
     *  Editor, from inside its colour picker (which no longer hides
     *  itself); ↩ Back does the same. A rename in the list: Esc cancels
     *  only the rename. */
    void escBacksOutOfAPaletteInBuild();
    /** 0.3.1 (lyr): a layer row of the docked Workbench drags (it carried
     *  nothing, so a drag only selected it): dropped on another own layer
     *  it moves above it; the bottom is below the last. */
    void layerRowsDragToReorder();
    void aLayerRowDroppedOntoAnotherMerges();
    /** Esc on a group's layout: ← Back to the scene (or to the rows'
     *  page); on a ▣ opened layer: ↩ to the collection, the row selected. */
    void escBacksOutOfALayoutAndAnOpenedLayer();
    /** The Show Tree: Esc in the docked Workbench backs out a level at a
     *  time (a palette, then ↩ Show Tree, the layer selected); undocked,
     *  the Look Editor under the page closes (↩ Back too). */
    void escBacksOutInTheShowTree();
    void aPaletteClosesOnAnotherCue();

    /** W3_SHOTS=<dir> W3_SHOW_06=<copy of DanceHysteria-0.6.qlcc>
     *  W3_SHOW_01=<copy of DanceHysteria-0.1.qlcc>: real-cue pictures. */
    void shots();
    /** A real busy cue (a course show, copied) at 1024x640, 1440x900 and
     *  1920x1080: lists the pane's controls; QLC_SHOT_DIR also shoots it. */
    void aBusyCourseCueAtThreeSizes();
    void theCuePageIsTabbedInTheWorkbench();
    /** Beside the tree the layers are one line ("1 layer here, 1 tracked
     *  in"), the bench in the page's place; opened, the rows as before. */
    void theLayersAreOneLineBesideTheTree();
    void theFoldedWorkbenchFollowsTheTreesPick();
    void openingSeveralSelectedLayersEditsThemAll();
    void aCountThatChangesOffScreenFitsItsTab();
    void theTrackedListWrapsAtASmallSize();
    void aRealMouseDragMovesALookRowAndAltCopiesIt();
    void aFunctionLayerCanBeReleasedFromTheDockedWorkbench();
    void aHoldTypedInTheStepHeaderIsWhatGoPlays();
    /** 2026-11-04 (Branson, DanceHysteria): with a list running for real in
     *  Design, an edit that takes light away from the cue in edit, an empty
     *  hit and Solo -- on the page and in the docked Workbench -- show on the
     *  rig and in the rig views' model at the next frame, not the run's
     *  look left standing under them; the run comes back on leaving. */
    void theEditIsAllThatShowsOverARunningList();
    void theCameraTagSaysWhatIsOnView();
    void theCameraTagNeverNamesAStoppingShowsChild();
    void theCameraTagNeverCallsAnEndingPreviewLive();
    void stopAllStaysStoppedUntilACueIsClicked_data();
    void stopAllStaysStoppedUntilACueIsClicked();
    void stopThenGoStaysOnTheCueInTheTree();
    void stopAllStaysStoppedWithThePreviewOnAuto();
    void stopAllStaysStoppedInSolo();
    /** 0.7 review 2026-12-29: PREVIEW Screens only let go once the
     *  Workbench was docked; the next cue clicked lit the rig. */
    void screensOnlyHoldsWithTheWorkbenchOpen();
    void screensOnlyHoldsAfterARunAndAStopAll();
    void screensOnlyHoldsForAnEffectAndSolo();
    void inRehearsalAClickStaysOffTheStage_data();
    void inRehearsalAClickStaysOffTheStage();
    /** UX-61 / F-04, bench D8: Build's Workbench has Record as a Cue only
     *  while a look worth recording is loaded, never on a cue; a click
     *  makes the cue and selects it in the Show Tree. WBP_SHOTS=<dir> also
     *  takes the pictures at three sizes. */
    void theWorkbenchRecordsAsACue();
    void recordAsACuePlaysTheScene_data();
    void recordAsACuePlaysTheScene();
    void recordAsACueUndone_data();
    void recordAsACueUndone();
    void recordAsACueMakesTheFirstList();
    void recordAsACueLeavesTheStage();
    void recordAsACueInARunningShow_data();
    void recordAsACueInARunningShow();
    void recordAsACueWhileDockedLive_data();
    void recordAsACueWhileDockedLive();
    void recordAsACueAfterADockedCue_data();
    void recordAsACueAfterADockedCue();
    void recordAsACueBesideADockedCue_data();
    void recordAsACueBesideADockedCue();
    void recordAsACueKeepsAPickedPreview();
    void recordAsACueBesideADockedScene_data();
    void recordAsACueBesideADockedScene();
    void recordAsACueThenCarryOn_data();
    void recordAsACueThenCarryOn();
    void recordAsACueOpensInTheDockedWorkbench();
    void recordAsACueGoesInTheSelectedList();

private:
    quint32 dimmer(int level, const QString &name);

    Doc *m_doc = nullptr;
    QList<quint32> m_fixtures;
};

#endif
