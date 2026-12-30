/*
  qlcconsole
  settingswindow_test.h

  Copyright (c) qlcconsole contributors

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

#ifndef SETTINGSWINDOW_TEST_H
#define SETTINGSWINDOW_TEST_H

#include <QObject>
#include <QTemporaryDir>

class App;

/** Settings, the one window (File ▸ Settings…): its three groups, the
 *  search, what is off its default, the network picture and the Wi-Fi the
 *  phone sheets carry. */
class SettingsWindow_Test : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void thePagesAreInThreeGroupsByName();
    void theSectionsAreUnderTheirPages();
    void theOutlineLeavesTheTitleBe();
    void theHeadingsNameTheShowAndTheComputer();
    void aChangeAppliesAtOnceAndIsMarked();
    void theSearchFindsARowOnAnyPage();
    void changedOnlyGathersWhatIsOffItsDefault();
    void theCommandLinesKeys();
    void blockingIsMarkedAgainstHowTheShowStarts();
    void whatIsAdvancedSaysSo();
    void theShowsPagesAreReadOnlyInOperate();
    void settingsOpensOverARunningShow();
    void everyPageHasItsHelp();
    /** "Settings ▸ Web Pages ▸ Phones join", in a message, the help or a
     *  lesson, is a page the window has and something on it. */
    void everyPlaceNamedInSettingsIsThere();
    void thePictureSaysWhereEverythingGoes();
    void thePictureSaysWhatIsHeldAndAllowsIt();
    void eachConnectionSendsOrDoesNot();
    void typingIsNeverPulledAway();
    void thePictureSaysWhatHasNoWayOut();
    void phonesJoinOneNetwork();
    void theWebPagesAreTheShows();
    void aShowThatBringsWebPagesSaysSoOnce();
    void theWifiIsKeptOnThisComputer();
    void theSheetsCarryTheWifisCode();
    void everyPageFits();

private:
    App *m_app = nullptr;
    QTemporaryDir m_dir;
};

#endif
