/*
  Q Light Controller Plus
  showcontrol_test.h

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

#ifndef SHOWCONTROL_TEST_H
#define SHOWCONTROL_TEST_H

#include <QObject>

class Chaser;
class Doc;

class ShowControl_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aStepsCueIsItsNumberOrItsPosition();
    void cuesMatchAsNumbersOrAsText();
    void cueNumbersAndTheMainListAreSaved();
    void aCommandFindsItsList();
    /** A list turned down (its Virtual Console fader, its frame's) stays
     *  there through a GO, a GO to a cue and a Back */
    void aListTurnedDownStaysThereThroughAGo();
    void goPlaysTheCueAndThenTheNext();
    void loadPutsACueOnStandby();
    void pauseResumeStopAndAllOff();
    void stopStopsInPlace_data();
    void stopStopsInPlace();
    void aShowNeverStartsAtTheCueLastWorkedOn();
    /** ... nor at one LOADed in Design or Rehearsal; one LOADed in Operate
     *  is kept through a visit to Design. */
    void aShowNeverStartsAtTheCueLoadedWhileWorking();
    /** What lets timecode play again after a stop, and what doesn't. */
    void timecodeWaitsUntilAGoByHand();
    /** Fade and stop is told as Stop All is: the Run tab offers the cue. */
    void fadeAndStopIsToldAsStopAllIs();
    void aCueThatIsntThereDoesNothing();
    void nothingStartsWhileAShowIsStillOpening();
    void mscIsDecoded();
    void mscIsOnlyForUs();
    void mscFromAPatchedInputFiresTheCue();
    void mscOnlyOnTheChosenInput();
    void theTimecodeSourceIsSavedWithTheShow();
    void oscIsDecoded();
    /** A bundle that says one of its messages is longer than what is there */
    void aBundleSizeIsCheckedAgainstWhatIsThere();
    void oscFiresTheCue();
    void removingTheMainListForgetsIt();
    void skippedStepsArePassedOver();
    void autoFollowPassesOverSkippedSteps();
    void standbyIsWhatGoPlaysNext();

    // Sub-cues (docs/design/SUBCUES_DESIGN.md P3)
    void aSubCueIsFoundByNumber();
    void goASubCueByNumberPlaysItsCueFirst();
    void oscSubGoAndSubBackAreDecoded();
    void oscSubGoAndSubBackStepTheCuePlaying();
    void mscGoAndLoadASubCue();
    void loadASubCuePutsItOnStandby();
    void stopASubCueOnlyWhenItsPlaying();

    // The one GO path (docs/design/RUN_COMMANDS.md).
    void runWithoutAHandlerExecutes();
    void runGoesThroughTheHandlerWithItsRoute();
    void oscAndMscComeThroughRun();
    void runOffTheThreadExecutesDirectly();
    void wouldTakeStageMatchesExecute();

    // Rehearse (board Q445; safety review of 6e55a0d51, should-fix 3).
    /** A Rehearse hook takes a GO from a plugin's thread, and one cleared
     *  while that GO is inside it lives until the GO returns */
    void aRehearseHookOutlivesItsClearingOffTheThread();
    /** The clock's own GOs go to the hook too; ALL OFF never does */
    void theRehearseHookSeesTheClocksGosButNeverAllOff();

    // QLab out: what a GO sends on (exact bytes).
    void aGoSendsOscAndMscWithTheCueNumber();
    void aCueWithoutANumberIsLeftOutWhenOnlyNumberedAreSent();
    void otherGearKeepsTheOldSubCueNumbers();
    void aGoInBlindSendsInANormalShow();
    void teachingHoldsShowControlOutByItsInstructorFlags();
    void aDisabledSendSendsNothing();
    void aGoThatFindsNothingSendsNothing();
    void aCommandFromOscOrMscIsNotEchoed();
    void theOutSettingsAreSavedWithTheShow();

    /* From the independent evaluation of 0.4.12. */
    /** Back on the first cue a list plays (step 0, or the first one not
     *  skipped) keeps the list playing: it never stops it. */
    void backOnTheFirstPlayedCueKeepsTheListPlaying();

private:
    Chaser *makeList(int steps, const QString &name);
    /** "Main": cues 1, 2, 3, cue 2 a chase of three steps on Sub GO. */
    Chaser *makeSubCueList(Chaser **inner = nullptr);
    void stopAll();

    Doc *m_doc = nullptr;
};

#endif
