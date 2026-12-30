/*
  Q Light Controller Plus - Unit test
  showreviewpanel_test.h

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

#ifndef SHOWREVIEWPANEL_TEST_H
#define SHOWREVIEWPANEL_TEST_H

#include <QTemporaryDir>
#include <QObject>

class Doc;

class ShowReviewPanel_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /** Findings by severity; the summary counts them */
    void listsBySeverity();
    /** "This computer": each of this computer's desk roles and whether
     *  it reaches the program now (the eval's risk 20). */
    void thisComputerSection();
    void alikeRowsShareAHeadingByCue();
    /** A definition that says 0 for its lens / range is one FIX-18 note */
    void aZeroLensDefinitionIsOneNote();
    /** Accept stores the note and moves it to Accepted; Reopen puts it back */
    void acceptAndReopen();
    /** Open / Accepted / All and the search */
    void filters();
    /** Fix: a footer fix runs the footer's action, others go to the app's jumper */
    void fixGoesToThePlace();
    /** A footer design entry no check reads is listed under its id */
    void fixSeveralAtOnce();
    /** Two cuts for one head in a batch: the worst taped off once. */
    void oneHeadsCutIsTapedOffOnce();
    void footerEntriesFoldIn();
    /** The Show readiness dialog shows design entries' ids and opens the panel */
    void readinessDialogLeadsHere();
    /** Opening Show Review again and again on a 79-universe show holds no
     *  more descriptors or threads (the 6228 abort at open, evoms). */
    void openingHoldsNoDescriptorsOrThreads();
    /** PWR-12: I Meant It and Not Meant from the row; Show Me goes to the layer */
    void iMeantItFromTheRow();
    /** PWR-12: each breaching cue is marked in the Show Tree; a click opens its row */
    void showTreeMarksBreachingCues();
    void warningMarksShareDetailAndAnswers();
    void threeStatesEverywhere();
    void howToFixShownUnderTheFinding();
    void oneClickFixResolvesAndUndoes();
    void oneClickWaitsForDesignInOperate();
    /** FIX-29: an older show's hazard type row is a one-click Fix that puts
     *  it on its fixtures, says so and is one undo step; a guessed hazard
     *  (FIX-23) has nothing to fix here. */
    void fix29MovesAnOldHazardType();
    /** Safety review 2: Fix All Safe, and a Fix over several rows, never
     *  confirm a hazard type (FIX-23 is fixed one finding at a time). */
    void fixAllSafeNeverTouchesAHazard();
    void goThereSelectsAndRowMenuOffersTheFix();
    void fixAllSafeSkipsTheRest();
    /** CUE-18: its Fix gives every use the first one's fades and says so;
     *  a double-click, Return and Show Me only go to the first use, and
     *  Fix All Safe leaves it alone */
    void fadesOfAReusableChangeOnlyOnFix();
    /** A status fix is named for what it does, not Go There; one with no
     *  action here opens the tab, never a light of that number */
    void aFixIsNamedForWhatItDoes();
    void screenshots();
    void aKindIsOneWarningWithItsLightsInside();
    void fixShots();
    void onlyTheWarningBadgeIsColoured();
    void propsKeepTheirOwnColourOnTheRig();

private:
    Doc *m_doc = nullptr;
    /** This test's own settings (never the person's, nor another leg's
     *  copy of this test running at the same time in the gate). */
    QTemporaryDir m_settings;
};

#endif
