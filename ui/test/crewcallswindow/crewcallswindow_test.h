/*
  Q Light Controller Plus - qlcconsole
  crewcallswindow_test.h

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

#ifndef CREWCALLSWINDOW_TEST_H
#define CREWCALLSWINDOW_TEST_H

#include <QObject>
#include <QList>

class Doc;

/** Window ▸ Crew Calls (docs/design/CREW_CALLS.md §4) */
class CrewCallsWindow_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyCueUnderItsSong();
    void typingIsOneUndoStep();
    void aNewCallKeepsNothingUntilItHasWords();
    void plusCallAsksTheStation();
    void oneStationTakesWordsOnEveryCue();
    void onlyCuesWithCalls();
    void aCallGoesToAnotherStation();
    void removingSeveralIsOneStep();
    void deleteClearsTheWordsPicked();
    void tabGoesFromWordsToWords();
    void aHandMovedMachinesCallsShow();
    void operateAsksFirst();
    /** Stage Manager's View… opens Hazards & Crew at the QR of theirs, in
     *  Operate too */
    void theStageManagersViewIsAButtonAway();
    void anEmptyShowSaysWhatToDo();
    void editsElsewhereShowAndTheCellStays();
    void theCuePageOpensItAtItsCue();
    void picturesForReview();

private:
    Doc *m_doc = nullptr;
    quint32 m_list = 0;
    /** Preshow 1.1, House out 1.2, Curtain 2.1, Finale 2.2 */
    QList<quint32> m_cues;
    quint32 m_house = 0;
    quint32 m_rail = 0;
};

#endif
