/*
  Q Light Controller Plus - qlcconsole
  webaccess_test.h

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

#ifndef WEBACCESS_TEST_H
#define WEBACCESS_TEST_H

#include <QObject>
#include <QTemporaryDir>
#include <QByteArray>
#include <QString>

class Doc;
class VirtualConsole;
class SimpleDesk;
class WebAccess;

/* Web access (-w, -wa) as a client on the network sees it: HTTP and
   WebSocket over loopback, against a WebAccess built in the test. */
class WebAccess_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    /* Who can reach it, and who it lets in */
    void itListensOnlyOnLoopbackByDefault();
    void withoutAuthAProjectCannotBeLoaded();
    void withoutAuthAFixtureCannotBeStored();
    void authWithNoUsersIsNotOpenToEveryone();
    void theFirstVisitorCannotMakeThemselvesAdmin();
    void aLoggedInGuestCannotBlackOutTheShow();
    void aPageOnAnotherSiteCannotDriveTheShow();

    /* What it serves */
    void filesOutsideTheWebFolderAreNotServed();
    void anUploadedFixtureStaysInTheFixtureFolder();
    void namesFromTheShowAreEscapedInThePage();

    /* Malformed input */
    void shortCommandsDoNotCrash();
    void unknownWidgetIdsDoNotCrash();
    /** What is no widget's number moves no widget, and a universe that is
     *  not there resets nothing. */
    void whatIsNotThereChangesNothing();
    void aMalformedUrlDoesNotAbort();
    /** The Pi's network page: an SSID or a password typed there is one
     *  nmcli argument, never split into several (red team, RC8 leftover). */
    void networkSettingsAreSingleArguments();
    void aHugeUploadIsRefusedEarly();
    /** Only a show or a fixture sent in may be big, and all that is still
     *  arriving has one limit together. */
    void onlyAnUploadMayBeBig();
    /** Refused while it still sends, it is heard out: the answer arrives and
     *  the connection stays until it is done. One that never stops is cut. */
    void aRefusedUploadHearsWhy();
    /** A page that never finishes asking, or never takes its answer, is hung
     *  up on; a slow upload and an open page are not. */
    void aPageThatStallsIsHungUpOn();
    void aMessageTooLongClosesThePage();
    void connectionsHaveALimit();
    void shutdownWithALiveClientIsClean();

    /* RC8 */
    void withoutAuthThisComputerStillHasFullAccess();
    void withoutAuthTheNetworkCanLookButNotTouch();
    void aRebindingNameIsNotThisComputer();
    void aFormOnAnotherSiteCannotLoadAProject();
    /** A page under a name somebody else gave this computer is another
     *  site's, whatever its Host says; this computer's own names are not. */
    void aConsoleIsKnownByItsOwnNames();
    void theFirstAdminComesFromThisComputer();
    void itListensWhereItIsTold();
    void systemCommandsNeedAnAdmin();
    /** An account deleted, or given another level or password: its open
     *  pages lose what they could do at once, and close. */
    void aChangedAccountsPagesClose();
    void wrongPasswordsAreCounted();
    void passwordsAreNotLogged();
    void uploadNamesAreSanitised();

    /* The password file and Basic authentication, WebAccessAuth on its own
       (coverage campaign): no server, no network. */
    void passwordFileFormats();
    void passwordFileRoundTrip();
    void basicAuthChecksTheCredentials();

    /* The show's own web access (ShowWebAccess, WebAccessController): saved
       with the show, started and stopped as shows open. */
    void theShowSettingRoundTrips();
    /** Bench (dink): a phone is sent only to an address it can use -- not
     *  loopback, link-local, a VPN or a /32 -- the show network first,
     *  then the default route's; the pick is kept with the show; where the
     *  server listens follows This computer / All networks / Show network
     *  only. */
    void phonesGetUsableAddressesShowNetworkFirst();
    /** Settings ▸ Web Pages ▸ Phones join: saved as its subnet (not
     *  the interface's name), found on whichever interface of this computer
     *  is on it, the QRs' address; not here: said, and no address; where it
     *  listens; Automatic as before. */
    void aCrewNetworkIsSavedAsItsSubnetAndFoundHere();
    /** Show network only, for real: the server listens on this computer's
     *  show-network address, and on 127.0.0.1 still. */
    void showNetworkOnlyListensThereAndOnThisComputer();
    /** Board Q437: Phones on means the show network only whenever this
     *  computer is on it, every network (for testing) only while it is
     *  not; a show set to the show network only is never widened; saved
     *  as Reach="Auto", which older builds read as all networks; the
     *  footer is told once each time it falls back. */
    void autoReachIsTheShowNetworkWhenThere();
    /** Q437, for real: the running server moves to the show network's
     *  address when it appears (a page on that real address kept) and back
     *  to every network when it goes, in place (the same server) -- never
     *  wider from apply() or one look, only on the second look running. */
    void autoReachMovesTheServerWithTheShowNetwork();
    /** Q437: a phone page and a plain page request that came in from
     *  another network are closed when the show network appears: its hold
     *  is let go of at once, before the close handshake, and nothing it
     *  sends after is read; a page on the show network stays. */
    void aPageFromAnotherNetworkIsClosedWhenTheShowNetworkComes();
    /** Q437 review: a show built at home with phones on and All networks
     *  answers on the show network when there once opened (and on the
     *  next Apply), said once; Show network only and phones off untouched. */
    void aShowWithPhonesOnNeverAnswersFromEveryNetwork();
    /** Q437 review: a start that failed (the port held) is tried again on
     *  the network checks, and the status says so. */
    void aFailedStartIsTriedAgain();
    /** Q437 re-review: a widening two looks confirmed is good for the
     *  apply() it asked for only; one left over (that apply() returned
     *  early: a show loaded through the web page) never widens a later
     *  apply() with no look at all. */
    void aLeftOverWideningIsForgotten();
    /** Q437 re-review: never every network while a spotter's phone holds
     *  or arms, or did a moment ago (their Wi-Fi went with the show
     *  network); the status says why. Web access turned off: what the
     *  phones held is let go of at once, not when the lease runs out. */
    void aSpottersHoldKeepsItOffEveryNetwork();
    /** Q437 re-review: on the show network only, a page from any other
     *  network is refused, whatever address of this computer it reached
     *  (macOS and Linux accept a packet for one interface's address on
     *  another); one already open goes when that changes, the show
     *  networks changing while where it listens stays the same included. */
    void aPageFromOutsideTheShowNetworkIsRefused();
    /** A page from the crew network gets the crew and spotter pages (and
     *  their commands) only, never the Virtual Console, the Run page or a
     *  path dressed as a phone page; this computer's own addresses, the show
     *  networks and loopback are never phones, IPv6 fails closed; a crew
     *  phone's wrong PINs lock it out, never the operator's PIN. */
    void aPageFromTheCrewNetworkGetsThePhonePagesOnly();
    /** CrewPinGate: no more guesses than the Run page allows, per phone and
     *  for the whole crew network, each lockout doubling; a phone that gave
     *  the right PIN before is heard while the network waits; counts lapse
     *  and their entries go. */
    void theCrewNetworksPinGateCountsAndDoubles();
    /** With the show network and the crew network both on this computer it
     *  listens on both, and follows the crew interface going and coming
     *  back without a restart. */
    void theCrewAddressIsListenedOnBesideTheShowNetworks();
    void anOldShowLoadsWithItOff();
    void aBadPortInTheFileFallsBack();
    void openingAShowStartsAndStopsIt();
    void aNewPortRestartsIt();
    void aPortInUseIsAStatusNotACrash();
    void theCommandLineWins();
    void aShowLoadedFromTheWebKeepsItRunning();

    /* The phone Run page (/run): GO, Back, Stop over the websocket, by
       ShowControl::run() with RouteWeb */
    void theRunPageIsServed();
    void goFromThePageIsTheWebRoute();
    void remoteGoIsOffByDefault();
    void thePinIsAskedOncePerSession();
    /** QLC+RUN|at|<stamp>|go: played when fresh, never when it is old. */
    void aLateGoFromThePageIsNotPlayed();
    /** Two lasers, two phones, the whole list by GO: armed once, on from
     *  the setup cue through the next ones; armed late; one phone gone. */
    void twoPhonesClearTwoLasersThroughTheShow();
    /** A page is asked for the PIN the show has now: one that got in before a
     *  PIN was set, or with the PIN before, is asked again. */
    void aNewPinIsAskedOfAPageThatWasIn();
    void tooManyWrongPinsLockTheGate();
    void stateReachesThePage();
    void holdAndResumeAreWebCommands();
    void groupMastersMoveFromThePage();
    void groupMastersFollowTheRemoteGoAndPinRules();
    void aPageNeedsAnAccountWithAccounts();
    void thePageDrivesAShowTreeCueListThroughTheOneGoPath();
    void theUploadPickersTakeOnlyFixtureFiles();
    void thePlainAddressHasAButtonForEachPhonePage();
    void liveIsGreenOnEveryPhonePage();
    void theKeypadPageSendsChannelsToTheDesk();
    void aSliderTopLabelIsEscapedInThePage();

    /* The Companion / Stream Deck surface: the same websocket, more words */
    void goToACueOnAListIsOneRun();
    void blackoutAndGrandMasterFromTheSocket();
    void dialTurnsAddUpAndClampAtTheEnds();
    void aDialWalksTheStandbyCue();
    void aHitFiresAtTheNarrowestArmedPlace();
    void aHitFiredFromThePageEndsWithItsPlace();
    /** The state names the hit RT fires next in the console pad's words
     *  (PadRun::hitText()), at every turn; the page's "hit" with no id
     *  takes the console pad's turn, so what both name is what fires. */
    void thePageNamesTheHitTheConsolePadFires();
    /** Rule 1 on the phone: the page's commands with no list named, its
     *  standby dial and the cues it shows are the list the console pad
     *  plays (the Run tab's pick, else the main one); a named list stays
     *  that list. */
    void thePagePlaysTheListTheConsolePadPlays();
    /** Walk the show (Q192): while the console's pad walks, the state names
     *  the cue (by id) and QLC+RUN|note|<cue id>|<text> keeps an open note
     *  on it by "Phone" (a '|' in the text kept, cut at 500); it needs a
     *  show PIN set and given (nopin, needpin), never "Allow GO from the
     *  phone Run page"; a cue the walk has left: moved; empty: nothing;
     *  one a second from a page (toosoon). */
    void aNoteFromThePhoneGoesOnTheWalkedCue();
    void companionWordsFollowRemoteGoPinAndMode();
    void aSpinIsOneNudge();

    /* A spotter's phone (/spotter, board Q403 A) */
    void theSpotterPageIsServed();
    /** Over the socket: a phone picks its spotter and holds (the console's
     *  spotter hold down); a second phone on the same spotter is refused
     *  and its up lets nothing go; the holder's up and its closed page let
     *  go; the PIN is asked when the show has one; the state names the
     *  call and the next cue that fires the hazard. */
    void aSpottersPhoneHoldsAndLetsGo();
    /** Safety review of 510df4ba3: S1 the next cues are worked out only
     *  when the show moves, not per poll; S4e a heartbeat from a phone that
     *  does not hold keeps nothing; N5 a changed PIN locks every phone and
     *  lets its hold go; S2 a change of spotters wants each phone's lift
     *  before its next press. */
    void aSpotterPhoneIsCheapAndKeptHonest();
    /** Re-review R1: the show opened again (same spotters) while a phone
     *  holds: its press in flight is refused until an up, and no other
     *  phone is left on "held elsewhere". */
    void aReopenedShowWantsEachPhoneLifted();
    /** Hazard workflow H1 (board Q411/Q412): a spotter on a Running
     *  hazard's list ARMs it from the phone (PIN first; kept by the beats;
     *  let go with the page), the phone follows a rename on the console,
     *  shows who else is on a hazard's list, and its KILL turns every
     *  hazard off and disarms. */
    void aSpotterPhoneArmsKillsAndFollowsARename();
    /** Safety review of ca6c766a5, B1: one spotter, two phones -- A holds,
     *  B arms. A goes quiet: its hold lapses however B beats; B goes
     *  quiet: its arm lapses however A beats. */
    void eachPhoneKeepsOnlyItsOwnLease();
    /* feat/053-phone-thread: web access talks on a thread of its own, and a
       phone's word reaches the keeper there, however busy the main thread
       is. Each phone in these runs on its own thread too, as a real one
       keeps beating while the console is busy. */
    /** The server's sockets are its own thread's, at the raised service
     *  level (user-interactive on macOS) */
    void webAccessTalksOnItsOwnThread();
    /** A phone holding (and arming) through a 3 s stall of the main thread
     *  keeps its hazard permitted the whole time: its beats renew the
     *  leases on the network thread. */
    void aHoldOutlastsABusyMainThread();
    /** A phone that goes quiet while the main thread is stalled still lets
     *  go within kSpotterLeaseMs (the output's own thread), and stays let go. */
    void aQuietPhoneLapsesWhileTheMainThreadIsBusy();
    /** A KILL and a lift from the phone act while the main thread is
     *  stalled; the KILL is acknowledged then too, and finished after. */
    void aPhoneKillActsWhileTheMainThreadIsBusy();
    void aPhoneLiftActsWhileTheMainThreadIsBusy();
    /** Board Q443 A: a phone paired by its QR KILLs before the show's PIN
     *  (main thread's path; logged with its station), hold and arm still
     *  want the PIN, a bad card or an unpaired name kills nothing */
    void aPairedPhoneKillsBeforeItsPin();
    /** A spotter's phone says which of theirs are dry, and which one fires
     *  for real though its kind starts dry */
    void thePhoneSaysDryAndLive();
    /** Q443 A on the network thread's path, the main thread stalled; the
     *  others (bad card, a name without the PIN, a crew page) kill nothing */
    void aPairedPhonesKillTakesTheFastPathBeforeItsPin();
    /** Q443 A: the Run page's and the crew network's PIN lockouts never
     *  stop a paired phone's KILL */
    void aPinLockoutNeverStopsAPairedKill();
    /** Safety review of 89219e3fb: a reissued QR or a removed spotter (or
     *  the phones switched) takes its phone's network-thread KILL away at
     *  setSpotterPlan(), not at the next poll; a rename keeps it */
    void aReissuedOrRemovedSpotterStopsItsPhonesKillAtOnce();
    /** The show's spotters change while a phone holds and arms: its beats
     *  keep neither alive (the keeper forgets the owner with web access) */
    void aPhoneLosesItsHoldWhenTheSpottersChange();
    /** Web access torn down, and a show closed, with phones beating on
     *  their own threads: joined cleanly, every hold and arm let go, no
     *  phone left that may kill. */
    void tearDownWithPhonesTalkingIsClean();
    /** Safety re-review of 43b0e8d27, R3: after another show opens, a
     *  phone finds its spotter again by the exact name only -- "SL Pyro"
     *  is not "SL pyro". */
    void aReopenedPhoneFindsOnlyTheExactName();
    /** Hazard workflow H2 (board Q410): a spotter's QR pairs a phone by id
     *  and their own secret. A wrong token, another spotter's, or a name
     *  pairs nothing; a paired phone cannot pick another name; a rename
     *  keeps it paired; a new QR (reissue) or a removal lets it go; and
     *  pairing is no PIN. */
    void aQrPairsAPhoneToItsSpotterAlone();
    /** The crew PIN lets a paired spotter's phone hold, on the show network
     *  and the crew's; it never works GO, an unpaired phone stays locked,
     *  and a new crew PIN takes the hold away */
    void theCrewPinLetsASpottersPhoneInAndNoFurther();
    void aPhoneIsThereOnlyWhileItBeats();
    void webAccessGoneTakesItsPhonesWithIt();
    /** In a show with no PIN no phone holds or arms; KILL works */
    void noPinNoPhoneHoldsOrArms();
    void aPageWithoutThePinIsNoPhone();
    /** H2: with the show's phones on no phone picks by name (the names are
     *  not even sent), and with no PIN set none can hold, arm or kill,
     *  whatever it sends as a PIN. */
    void phonesOnMeansQrOnlyAndNeedsAPin();
    /** Safety review S2, N1, N7: a new QR or a renewed identity (Save As,
     *  Student Handout, Collect for Transfer) closes the phone's hold and
     *  arm at once, and another show's card -- its show id, or its token
     *  for the same spotter id -- never pairs. */
    void aCopyOfTheShowAndANewQrLetGoOfHoldAndArm();
    /** Safety re-check SF-2, N-d: after a spotter change ARM says release
     *  (the page says how to go on) and goes again after one HOLD up; a
     *  pairing that waits in a phones-off show lets the page pick a name. */
    void armAfterASpotterChangeIsOneTap();
    void aRunningHazardsPhoneSaysWhatItIsDoing();
    void aWaitingPairingCanPickInAPhonesOffShow();
    /** Safety review S1: a page that picked a name in the show before is no
     *  spotter in a phones-on show that has the name, not even for ARM,
     *  hold or KILL. */
    void aPageFromTheShowBeforeIsNoSpotterInAPhonesOnShow();

    /* Crew calls (docs/design/CREW_CALLS.md): a station's phone at /crew */
    void theCrewPageIsServed();
    /** Paired by its QR and the PIN given, a station's page shows its
     *  next call coming, STANDBY when its cue is next in the Run's order,
     *  takes "Standing by" for that cue alone (the console's CrewCalls has
     *  it, for the Run tab), then GO when the cue fires and the next
     *  standby after; its beats make it a phone that is there. */
    void aCrewStationGetsItsStandbyThenItsGo();
    /** The ready check over real sockets: a station and a spotter asked at
     *  once, each answers on its own page; a page gone is Left; the answer
     *  arms nothing; a page without its PIN is not asked */
    void theReadyCheckAsksCrewAndSpotters();
    /** Another show's card (its show id) or a token not the station's
     *  pairs nothing */
    void aCrewCardOfAnotherShowPairsNothing();
    /** A curtain pulled by hand: its cue calls the station by itself, and
     *  only that station's Done says the move is made */
    void aCrewPhoneSaysTheCurtainIsDone();
    /** The same cue fires a laser, during a ready check: the station gets
     *  its move and no word of the laser, Done answers the move only and
     *  "in place" the check only; the laser's spotter is asked too, and
     *  neither answer arms it */
    void aHandMoveAndAHazardInOneCueOnTheCrewPhone();
    /** A station's page without the show's PIN hears {locked:true} and
     *  nothing else (no station, mode, cue or call words); a wrong PIN
     *  changes nothing; a show with no PIN locks every page */
    void aCrewPageWithoutThePinSeesNothing();
    /** Locked, its Standing by is refused (needpin), and lands with the PIN */
    void aLockedCrewPageCannotStandBy();
    /** Locked and beating, it is no phone for the Run tab */
    void aLockedCrewPageIsNoPhone();
    /** A changed crew PIN locks the pages the old one unlocked */
    void aNewPinLocksCrewPagesAgain();
    /** The crew PIN is the crew's alone: a crew-unlocked socket's GO and
     *  grand master want the show's PIN; the show's PIN does not unlock a
     *  crew page; the crew PIN does not unlock the Run page. */
    void aCrewUnlockedPageCannotGo();
    void theShowPinDoesNotUnlockACrewPage();
    void theCrewPinDoesNotUnlockTheRunPage();

    /* The stage manager's view at /calls (docs/design/CREW_CALLS.md) */
    void theCallsPageIsServed();
    /** Every station's call on the next cue with who has stood by, what is
     *  on stage and for how long, and what comes after; it follows GO, and
     *  its own words move and answer nothing */
    void theStageManagerSeesEveryCallAsItComesUp();
    /** A curtain pulled by hand says Moving until its station's Done, and a
     *  laser's spotter Not armed until they arm */
    void theStageManagerSeesMovesAndHazards();
    void hazardsInSubCuesReachTheirSpotters();
    /** The calling script and every cue, once, again when they change (after
     *  the show is left alone a moment), and not for a GO */
    void theStageManagerGetsTheScriptAndEveryCue();
    /** The crew PIN lets it in and nothing else does; it is then no
     *  station's phone, and a new PIN locks it again */
    void theStageManagersViewNeedsTheCrewPin();
    void theStageManagersViewSaysThereIsNoCueList();

    /* The focus remote and the gamepad (Steam Deck, phone) */
    void theFocusPageIsServed();
    void theGamepadTablesAreTheConsoles();
    void theRunPageMapIsPadRun();
    void theRemoteEmergencyStopNeedsNoCueList();
    /** Board Q256: the page's stop needs only the PIN (when one is set),
     *  never remote GO; every other command needs both. */
    void theRemoteStopsNeedNoPin();
    void aLockedPageStopsThePlayingList();
    void theFocusRemoteWorksTheRunningSession();
    void focusFollowsTheRemoteGoAndPinRules();
    void aBurstOfNudgesIsOneMove();
    void focusRoundTripOnLoopback();
    /** The cue on stage deleted: the page says it is held until GO. */
    void theRunPageSaysADeletedCueIsHeld();
    void theRunStateCarriesEveryNoteOfTheCue();
    void theRunStateCarriesShowStatusAndFocus();

    /* Blind and Solo from the remote (Q229), and Teaching's instructor flags */
    void blindFromTheRemoteIsDesignsMute();
    void soloFromTheRemotePlaysOneLayerOfThePreview();
    void teachingFlagsHoldTheRemotesGoAsTheConsoles();
    void theRemoteCannotChangeWhatTeachingHolds();

    /* Many clients: a phone per crew member (make perf, "web") */
    void fiftyClientsGetEveryChange();
    void pagesThatNeverPauseLeaveTheConsoleAlive();
    void whatPagesSendWhileTheConsoleIsBusyWakesItOnce();
    void whatAPageSendsIsAnsweredInOrder();
    void aPhoneThatTakesNothingIsLetGo();
    void cpuPerBroadcast();

private:
    void startWeb(bool auth, const QString &passwdFile = QString());
    /** A CO2 jet (Burst) and a hazer (Running), both on spotter "SL pyro"'s
     *  list, the show's PIN 4321, the server up; returns the spotter */
    quint32 phoneHazardShow();
    /** @a n WebSocket clients on loopback, connected; each counts the
     *  FUNCTION messages it gets into @a got */
    QList<class QWebSocket *> openClients(int n, QVector<int> *got);
    QByteArray http(const QByteArray &request, int timeoutMs = 5000);
    /** A show with a main cue list of three cues ("Open", "Verse", "Chorus");
     *  returns its chaser */
    class Chaser *runShow(const char *section = nullptr);
    /** A Run page's websocket: connected, with everything it hears in @a heard */
    class QWebSocket *runPage(QStringList *heard);
    void dropPage(class QWebSocket *ws);
    /** The page beats as a real one does, every kSpotterBeatMs, saying
     *  its finger is @a down, until beatOff() or dropPage(): a hold or arm
     *  a test keeps across waits then lasts however slow the machine. */
    void beatOn(class QWebSocket *ws, bool down);
    void beatOff(class QWebSocket *ws);
    /** A crew page's beat (QLC+CREW|beat), as a real one sends it, until
     *  beatOff() or dropPage() */
    void crewBeatOn(class QWebSocket *ws);
    /** Crew calls: House called on the next cue ("Secret standby"), PIN
     *  4321, the server up; returns that cue */
    quint32 crewShow();
    /** A stage manager's view (/calls), beating, with the crew PIN given
     *  unless @p pin is empty */
    class QWebSocket *callsPage(QStringList *heard, const QString &pin = QStringLiteral("4321"));
    static bool heardAn(const QStringList &heard, const QString &prefix);
    QString wsRoundTrip(const QStringList &commands, const QByteArray &origin = QByteArray());

private:
    QTemporaryDir m_home;
    Doc *m_doc = nullptr;
    VirtualConsole *m_vc = nullptr;
    SimpleDesk *m_sd = nullptr;
    WebAccess *m_web = nullptr;
    quint16 m_port = 0;
    /** How late (ms) a runPage() page hears each message: a slow machine's
     *  page, whose replies land after the test has moved on. 0 = at once. */
    int m_pageLagMs = 0;
};

#endif
