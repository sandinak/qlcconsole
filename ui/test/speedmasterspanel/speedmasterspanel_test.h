/*
  Q Light Controller Plus - Test Unit
  speedmasterspanel_test.h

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

#ifndef SPEEDMASTERSPANEL_TEST_H
#define SPEEDMASTERSPANEL_TEST_H

#include <QObject>

class Doc;

class SpeedMastersPanel_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void theRowsShowTheMasters();
    void aRowFollowsAndGoesBackToItsOwn();
    void aLoopIsRefusedAndTheRowPutBack();
    void tapRateAndPauseReachTheMaster();
    void aChaseAndItsStepsAreGivenAMaster();
    void aCollectionIsGivenAMaster();
    void theCountShowsTheMastersInUse();
    void theFooterShowsEachMastersTempo();
    void aMasterThatComesIntoUseIsShownAtItsWidth();
    /** Bench A5: a master set to follow the Show timeline (nothing else on
     *  it) shows its button in the footer, with its name and tempo. */
    void aMasterFollowingTheTimelineShowsInTheFooter();
    void aMastersInputsAreMappedInItsWindow();
    void itsPickersNeverShareAControl();
    void theBeatIsABlinkABarOrNothingAlwaysOrWhilePlaying();
    void doubleClickingAMasterChangesNothing();

private:
    Doc *m_doc = nullptr;
};

#endif
