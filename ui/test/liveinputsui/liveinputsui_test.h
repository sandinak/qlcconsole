/*
  Q Light Controller Plus
  liveinputsui_test.h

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

#ifndef LIVEINPUTSUI_TEST_H
#define LIVEINPUTSUI_TEST_H

#include <QObject>

class Doc;

/** The live inputs' ears and page: LiveInputListener, LiveInputsPanel, whose
 *  mic is whose, and what Voices says of itself in a layer. */
class LiveInputsUi_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // The listener
    void offUntilAskedFor();
    void hearsThisComputerOnly();
    void hearsTheNetworkPicked();
    void aNetworkNotPickedIsNotRead();
    void aNetworkThatIsAway();
    void aBusyPortIsTakenLater();
    void aFloodAndGarbage();
    void theFooterSaysSo();

    // The page
    void thePageFollowsTheListener();
    void theRowOnShowControl();
    void addingGivesTheMicToThatPerson();
    void namesArePlainText();
    void editingARow();
    void whoseMic();
    void removingAsksWhenItIsSomebodys();
    void tryIsHeldAndOnlyInDesign();
    void aFullList();

    // Who uses it
    void fromTheMixerToTheLight();
    void theTargetsOwnWindow();
    void whatVoicesSaysInALayer();

    /** Pictures, with QLC_SHOT_DIR set. */
    void shots();

private:
    Doc *m_doc = nullptr;
};

#endif
