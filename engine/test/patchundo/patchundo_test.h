/*
  Q Light Controller Plus - Test Unit
  patchundo_test.h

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

#ifndef PATCHUNDO_TEST_H
#define PATCHUNDO_TEST_H

#include <QObject>

class Doc;

class PatchUndo_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void nothingHeldInitially();
    void captureThenUndoRestoresTheOutputPatch();
    void undoRestoresPluginParameters();
    void undoClearsParametersTheChangeAdded();
    void undoRemovesAnExtraOutputLeg();
    void undoRestoresARemovedOutputLeg();
    void undoRestoresTheInputPatchAndProfile();
    void undoClearsAnInputPatchThatDidNotExist();
    void undoIsOneStepDeep();
    void undoSkipsUniversesThatWentAway();
    void captureIgnoresDuplicatesAndUnknownUniverses();
    void undoRestoresADeletedUniverseWithItsPatches();
    void undoRemovesAnAddedUniverse();
    void undoRestoresNameAndPassthroughOnlyWithTheList();
    void captureUniversesCanRestoreToAnEmptyWorkspace();

    /** The feedback patch goes back with its line and parameters, and one
     *  that did not exist is cleared (coverage campaign) */
    void undoRestoresTheFeedbackPatch();
    /** A room output kept offline (no route yet) is in the snapshot */
    void undoRestoresAKeptOfflineOutput();
    /** So is an input or a feedback kept for a board that isn't plugged in,
     *  its profile with it: undoing any change to the universe lost it */
    void undoKeepsAnInputThatIsntPluggedIn();
    void undoPutsBackAnInputThatIsntPluggedIn();
    void undoKeepsAFeedbackThatIsntPluggedIn();
    /** The board went between the change and the undo */
    void undoKeepsABoardUnpluggedSince();
    /** A line's number is only where it was: its name is what goes back */
    void undoFindsTheLineByItsName();
    void clearForgetsTheHeldStep();
    void changedSignalTracksAvailability();

private:
    Doc *m_doc;
};

#endif
