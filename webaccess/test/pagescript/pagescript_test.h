/*
  Q Light Controller Plus - qlcconsole
  pagescript_test.h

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

#ifndef PAGESCRIPT_TEST_H
#define PAGESCRIPT_TEST_H

#include <QJsonArray>
#include <QJsonObject>
#include <QJSValue>
#include <QObject>
#include <QStringList>

class QJSEngine;

/* The web pages' own scripts -- the phone / Steam Deck Run page (/run),
   the focus remote (/focus) and the gamepad reader both share -- run as
   the console serves them (WebAccessRun::html(), WebAccessFocus::html())
   in a QJSEngine, on a stand-in browser (pagestubs.js): the page's markup
   as a DOM, a WebSocket that records what the page sends, timers and
   animation frames stepped by the test, and a fake controller. Each test
   feeds the page the console's state and checks the words it sends and
   what it shows. No network, no window, no real time. */
class PageScript_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* Both pages */
    void bothPagesLoadAndSayHello();
    void theyReconnectAndGiveThePinAgain();
    /** Crew calls: the /crew page shows only the PIN box while locked,
     *  STANDBY with its words, and its Standing by sends the ack for that
     *  cue; stood by, the button says so; no word for a while is NO LINK. */
    void theCrewPageStandsByForItsCue();
    /** The ready check: asked, answered for the check it names, never over
     *  a call or a hold, never while there is no link */
    void theCrewPageSaysItIsInPlace();
    void theSpotterPageSaysItIsInPlace();
    /** A move by hand: its Done sends that call, and no link greys it */
    void theCrewPageSaysAMoveIsDone();

    /* The stage manager's view (/calls) */
    void theCallsPageShowsWhoStandsByAndWhatComes();
    /** It never says anything but who it is, its PIN and its heartbeat, and
     *  once the console is quiet it greys and says so */
    void theCallsPageOnlyLooks();
    void theCallsPageFollowsTheScript();
    /** A changed PIN: what was on it stays, greyed, while the PIN it has is
     *  tried; a wrong one is asked again */
    void theCallsPageKeepsItsViewWhileThePinIsTried();

    /* The Run page */
    void runButtonsSendTheirWords();
    void stopNeedsASecondTapInTwoSeconds();
    void nothingIsSentWhileRemoteGoIsOff();
    void thePinIsAskedAndKeptForTheSession();
    void everyPadWordNeedsTheArmAndItsTrigger();
    void theControllerTestSendsNothing();
    /* The pad rules, tried as a pad on stage breaks them (padrunrules) */
    void theStopsOwnBumpersDoNotArmThePage();
    void aTriggerInTheChordSpendsItOnThePage();
    void noHitOnTheWayToTheStopOnThePage();
    /** RT held, A B X Y and the D-pad play the hit whose button they are. */
    void rtHeldPlaysTheButtonsHitOnThePage();
    /** The hit RT fires next (the state's "hit", the console's words) shows
     *  under ARMED while the page's pad is armed, follows each new state
     *  (each pull, the cue moving on), and is gone disarmed, after the
     *  stop and when the console names none. */
    void theArmedHitIsNamedUnderTheBanner();
    /** The page never shows EMERGENCY STOP for a stop it did not send
     *  (the PIN not given): it says STOP NOT SENT and why; with remote GO
     *  off and no PIN the stop goes (eval/0412; board Q256). */
    void aLockedPageStillStops();
    void noStopIsShownThatWasNotSent();
    void theTestOpenedMidChordArmsNothing();
    void aPadGoneMidHoldDisarmsThePage();
    void acksSayWhyInPlainWords();
    void teachingShowsWhatItHolds();
    void blindAndSoloFollowTheState();
    void blindAndSoloButtonsSendTheirWords();
    /** Walk the show (Q192): the note box shows only while the console's
     *  pad walks, names the cue, sends the note as typed (button or
     *  Return), one at a time until the console answers, nothing when
     *  empty, with the cue id the page showed, and says each answer in
     *  words (moved, too soon, no PIN); it needs a show PIN set and
     *  given, never GO from the phone. */
    void theWalkNoteSendsItsWords();
    void theConsolesOwnStateDrawsOnThePage();

    /* The focus remote */
    void focusButtonsAndKeysPressTheirRoles();
    void aTriggerPressesPastHalfAndLetsGoUnderAThird();
    void aStickSendsMovesAtMost40ASecond();
    void aStickInsideTheDeadZoneSendsNothing();
    void theDpadRepeatsWhileHeld();
    void arrowKeysNudgeAndTypingDoesNot();
    void focusShowsBlindAndTeaching();

    /* The spotter's phone (/spotter, board Q403 A) */
    /** Touch = hold|1, lift (or cancel, or the finger sliding off) =
     *  hold|0; a beat every state's "beat" saying whether it is down;
     *  hidden, it lets go; the socket lost, it shows not holding and
     *  holds nothing after reconnecting until touched again. */
    void theSpotterPageHoldsOnlyWhileTouched();
    /** A show with no PIN: NO PIN SET on HOLD and ARM, KILL in reach */
    void theSpotterPageOfAShowWithNoPin();
    /** The console let go (a lapse, a disarm): the page sends its up and
     *  says to lift and press again; another phone holding: disabled. */
    void theSpotterPageFollowsTheConsole();
    /** Hazard workflow H1 (board Q411/Q412): ARM shown for a spotter with a
     *  Running hazard, saying armed in words; KILL on every page; both
     *  locked without the PIN or a link; who else is on a hazard's list. */
    void theSpotterPageArmsAndKills();
    /** Board Q443 A: a paired phone before its PIN ("pin" and "kill" both
     *  true) has KILL live, HOLD and ARM locked in words, and the PIN asked
     *  in the page (not over it) with one line saying so; "kill" false: the
     *  PIN over the page and KILL off, as before. */
    void theSpotterPageKillsBeforeThePin();
    /** UX review: no word from the console (socket open or not) is a
     *  full-width "NO LINK — NOT HOLDING" and a disabled button that says
     *  NO LINK, letting go; the idle button is outlined on STANDBY;
     *  another phone's hold reads HELD ELSEWHERE; Change is refused while
     *  holding or firing. */
    /** The Run page: a GO pressed on a dead link is never sent, one sent says
     *  when it was pressed, and the page makes a new link by itself. */
    void aGoAfterAStalledLinkIsNotSent();
    void aDeadLinkIsTriedAgainAndARightPinIsKept_data();
    void aDeadLinkIsTriedAgainAndARightPinIsKept();
    void theSpotterPageSaysNoLinkInWords();

private:
    void loadPage(const QString &html, int scripts = 2);
    /** Run @a code in the page; an error is kept and fails the test. */
    QJSValue js(const QString &code);
    /** The console says @a message to the page (its websocket). */
    void hear(const QString &message);
    void runState(const QJsonObject &state);
    void focusState(const QJsonObject &state);
    /** What the page sent since the last call. */
    QStringList sent();
    QString text(const QString &id);
    bool shown(const QString &id);
    bool enabled(const QString &id);
    bool click(const QString &id);
    /** Hold these controls down (role: value) for @a ms. */
    void pad(const QJsonObject &down, int ms = 50, const QJsonArray &axes = QJsonArray());
    /** The chord on the pad: LB + RB held, then let go (arms, or disarms). */
    void armPad();

private:
    QJSEngine *m_js = nullptr;
    QStringList m_errors;
};

#endif
