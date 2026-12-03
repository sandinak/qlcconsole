/*
  Q Light Controller Plus - Unit test
  desksetup_test.h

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

#ifndef DESKSETUP_TEST_H
#define DESKSETUP_TEST_H

#include <QTemporaryDir>
#include <QObject>

class IOPluginStub;
class Doc;

/* Connections ▸ Control surfaces ▸ This computer's desk, and the footer's
   desk chip: four typed learns, the On tick, the show's PIN, export and
   import; green, amber and red, Patch It and its Undo, what GO plays. */
class DeskSetup_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    /** Phase A: Assign to Control… shows this computer's desk roles as
     *  this computer's, never taken; a press of one fires nothing */
    void assignShowsTheDeskAsThisComputers();

    void thePanelLearnsEachRole();
    void anOpenLearnEndsWithThePanel();
    void theOnTickTurnsOneRoleOff();
    void thePinGuardsThePanel();
    void exportAndImportFromThePanel();
    void theChipIsGreenAmberOrRed();
    void patchItFromTheChipIsNamedAndUndone();
    void theChipNamesWhatGoPlays();
    void theHubShowsTheDeskFirst();
    /** The hub is tabs: Map first, then Desk Roles, Hazards, Board Options, Triggers and Jobs; remembered */
    void theHubIsTabs();
    /** The Hazards tab is there with no hazard in the show, and says so */
    void theHazardsTabIsAlwaysThere();
    /** A show loaded after the page was built: the Hazards tab follows */
    void theHazardsFollowAShowLoaded();
    /** Desk Set-Up…: one window, both tabs, Hazards on request, from the hub's button */
    void theDeskSetUpWindowOpens();
    void deskShots();
    /** Shots: the Desk Set-Up window, the Roles tab with Export/Import, the empty Hazards tab */
    void deskSetUpWindowShots();
    /** Hazard arming (Q352/Q353): the spotter's three rows show once the
     *  show has a hazard; GO's control and a computer key are refused,
     *  said on the panel; sharing GO's device is noted. Shots. */
    void theSpottersControlsAreSetHere();
    /** Board Q403 A: the Hazards tab lists each Burst hazard (not a Running
     *  one) with its spotter; a name typed gives it one (saved with the
     *  show, every list offers it); back to Hazard hold; hidden with no
     *  Burst hazard. Shots of the Desk Set-Up window with two spotters. */
    void eachHazardIsGivenItsSpotterHere();
    /** The phones line under the spotters: web access OFF with Turn On Web
     *  Access, which turns on the show's own web access setting (reachable
     *  from the network) and shows this computer's /spotter address with
     *  Copy and a QR; the PIN line and Set PIN…; Open Web Access Settings…
     *  goes to Connections. Shots at three sizes. */
    void thePhonesLineTurnsWebAccessOnHere();

private:
    void send(quint32 universe, quint32 channel, uchar value);
    void learnGo();

    Doc *m_doc = nullptr;
    /** This test's own settings (never the person's, nor another leg's
     *  copy of this test running at the same time in the gate). */
    QTemporaryDir m_settings;
    IOPluginStub *m_stub = nullptr;
};

#endif
