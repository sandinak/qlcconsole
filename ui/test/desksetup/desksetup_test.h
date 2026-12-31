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
    /** The footer names the key on a device that is gone; Clear forgets it, with Undo. */
    void aKeyOnADeviceGoneIsNamedAndCleared();
    void thePinGuardsThePanel();
    void exportAndImportFromThePanel();
    void anImportOverASetDeskAsksFirst();
    void theChipIsGreenAmberOrRed();
    void patchItFromTheChipIsNamedAndUndone();
    void theChipNamesWhatGoPlays();
    void theHubShowsTheDeskFirst();
    /** The hub is tabs: Map first, then Board Options, Triggers and Jobs; remembered */
    void theHubIsTabs();
    /** The Hazards tab is there with no hazard in the show, and says so */
    void theHazardsTabIsAlwaysThere();
    /** A show loaded after the page was built: the Hazards tab follows */
    void theHazardsFollowAShowLoaded();
    /** Control ▸ Control Surfaces…: one window, Boards, Desk Roles and Hazards, Hazards on request, from the hub's button */
    void theDeskSetUpWindowOpens();
    void deskShots();
    /** Shots: the Control Surfaces window's three tabs, and the hub with its link */
    void deskSetUpWindowShots();
    /** Hazard arming (Q352/Q353): the spotter's three rows show once the
     *  show has a hazard; GO's control and a computer key are refused,
     *  said on the panel; sharing GO's device is noted. Shots. */
    void theSpottersControlsAreSetHere();
    /** Hazard workflow H1 (board Q406 A): Desk Set-Up keeps only this
     *  computer's keys -- no spotter table -- and its button opens the
     *  show's Hazards tab. Shots of the Desk Set-Up window. */
    void deskSetUpKeepsOnlyThisComputersKeys();
    /** Settings ▸ Hazards: spotters added and renamed in the list,
     *  each hazard's spotters as chips (said in words, never colour alone),
     *  the cues and whom they need, a hazard left with nobody said to
     *  never fire; nothing applied until OK, then the show's lists. In
     *  Operate it opens read-only. Shots at three sizes. */
    void theShowSettingsHazardsTabGivesEachHazardItsSpotters();
    /** Hazard workflow H2 (board Q410): one tick for the phone path. No
     *  PIN, no tick (asked there and then, refused without); applying
     *  turns web access on and reachable (a show-network-only choice
     *  kept); each spotter gets a QR with its address as text, only once
     *  applied; Print All makes one sheet; a new QR is pending until
     *  applied; the PIN cannot be taken off while phones are on. */
    void thePhonePathIsOneTick();
    /** Crew calls (docs/design/CREW_CALLS.md): Settings ▸ Crew & Phones names
     *  the show's stations (Add, Rename, Remove, New QR), shows a station's
     *  QR only once applied, starts web access with the first station,
     *  says when the show has no PIN, and is read-only in Operate. */
    void theCrewTabNamesStationsAndShowsTheirQrs();
    /** Settings ▸ Web Pages ▸ Phones join: this computer's interfaces
     *  with address and subnet, Automatic first (as before); a pick is
     *  pending until applied, then the crew's and the spotters' QRs use its
     *  address; the Hazards tab says where it is set (no second control);
     *  the network gone: said plainly on both tabs, and no QR. */
    void theCrewAndHazardsPagesUseThePhonesNetwork();
    /** Show Settings' OK is all or nothing: a spotter plan the keeper
     *  refuses (here, one edited before another change) leaves the PIN set
     *  in the same window unapplied -- a PIN change lets every phone go. */
    void aRefusedSpotterPlanLeavesThePinAsItWas();
    /** A crew station or a spotter added is in the show at once: its QR is
     *  drawn beside the list there and then, with no Apply, and web access
     *  is started if it was off */
    void aStationOrSpotterAddedHasItsQrAtOnce();
    /** Return in a spotter's or station's name adds it and the window stays
     *  open, a name refused too; the same in every other box; on OK, Return
     *  still presses it */
    void returnInABoxKeepsShowSettingsOpen();
    void showSettingsOpensWithinTheScreen();
    /** Undo (⌘Z) takes back the last change made at once, Cancel every
     *  one: the stations, spotters, tokens, PINs and web access as they
     *  were, and a phone paired meanwhile let go; ids are never reused */
    void cancelTakesBackWhatWorkedAtOnce();
    /** Print Sheets… ▸ QR Codes Only… (both tabs): one sheet with every crew station and
     *  spotter, labelled with role and name, the address in words, never
     *  a token; no reachable address says so and prints nothing */
    /** Hazards & Crew ▸ Crew: the stage manager's view has a row and a QR
     *  of its own, no station's */
    void theStageManagersQrIsWithTheCrews();
    void onePrintedSheetHoldsEveryPhone();
    /** Print Sheets…: a page for each phone user with their QR, the crew
     *  PIN (never the show's), their job (kept with the show, one step) and
     *  their cues, on as many pages as they need; no secret in words */
    void eachPhoneUserGetsASheet();
    /** QLC_SHOT_DIR: the Crew and Hazards tabs with a station and a spotter
     *  just added, at 1024x640, 1280x800 and 1470x956 */
    void phoneTabsShots();
    /** Settings ▸ Hazards has no list of hazard types (the definition
     *  says it). An older show's row still counts and is said on its
     *  hazard's row, its distance in Settings ▸ Units; the page's OK leaves
     *  it, and moved onto its fixture the row says the same. */
    void theHazardsPageHasNoTypesButSaysAnOldOne();
    /** H3, the one pin: a unit's kept protections said on its hazard row
     *  with Clear Kept Protections… (and a link to it): Design only, the
     *  show's PIN asked, clears and is one undo step. */
    void keptProtectionsCanBeClearedFromTheHazardRow();
    /** Fixture Properties ▸ Edit Limits…: a Burst limit, an LSO, a clearance
     *  and notes; several at once, "mixed" left alone; looser asks the PIN. */
    void aHazardsLimitsAreEditedInFixtureProperties();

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
