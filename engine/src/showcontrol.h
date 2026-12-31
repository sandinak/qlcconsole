/*
  Q Light Controller Plus
  showcontrol.h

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

#ifndef SHOWCONTROL_H
#define SHOWCONTROL_H

#include <climits>
#include <QByteArray>
#include "qlcengine_export.h"
#include <QObject>
#include <QSet>
#include <QPair>
#include <QString>
#include <QList>
#include <QHash>
#include <QMutex>
#include <QElapsedTimer>
#include <functional>
#include <memory>
#include <QMetaType>

class QXmlStreamReader;
class QXmlStreamWriter;
class Chaser;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCShowControl QStringLiteral("ShowControl")

/**
 * Show control: cues fired by number from outside -- QLab, or anything that
 * speaks MIDI Show Control or OSC (docs/design/SHOW_CONTROL_DESIGN.md).
 *
 * A cue list is a chaser; a cue is one of its steps, by its cue number
 * (Chaser::stepCue()). A command names a list by its number
 * (Chaser::cueListNumber()) or goes to the show's main cue list.
 *
 * The decoding is here, and pure: the MIDI plugin hands over SysEx as it
 * arrives (Doc wires it), the UI hands over OSC datagrams from its own
 * listener (the engine doesn't link Qt Network).
 */
class QLC_ENGINE_EXPORT ShowControl final : public QObject
{
    Q_OBJECT

public:
    explicit ShowControl(Doc *doc, QObject *parent = nullptr);

    /** SubGo / SubBack: through the sub-cues of the cue playing
     *  (docs/design/SUBCUES_DESIGN.md) -- OSC /subgo and /subback; MSC has none.
     *  ToStart: the list's first cue is next (Shift + Back); nothing plays or
     *  stops, a list playing plays on. */
    enum Command { Go, Stop, Pause, Resume, Load, AllOff, Reset, Back, SubGo, SubBack, ToStart };
    Q_ENUM(Command)

    /** Where a command came from: OSC, MSC, or this console (a key, the
     *  footer, the Virtual Console). */
    enum Source { Local, Osc, Msc };
    Q_ENUM(Source)

    /** One command: what, which cue (empty: none) and which list (empty:
     *  the main one). */
    struct Request
    {
        Command command = Go;
        QString cue;
        QString list;
        /** A list by its chaser (a Cue Runner following one): wins over
         *  @a list. UINT_MAX: by @a list. */
        quint32 chaser = UINT_MAX;
        /** Sub GO from a key held down (a board's F1): a hit it fires plays
         *  only while the key is held, whatever the hit's own Toggle (bench
         *  12-17: "a latched thing would be a sub-cue"). */
        bool held = false;
    };

    static QString commandName(Command command);

    /** The route a run command took to get here (docs/design/RUN_COMMANDS.md):
     *  every GO, Back, Sub GO, Stop... from anywhere enters through run()
     *  with its route, so the one place that guards it (App::runCommand())
     *  knows who asked. */
    enum Route
    {
        RouteKey,           //!< ⌘↩ and its family, Control ▸ GO (the App's actions)
        RouteRunTab,        //!< the Run tab's buttons and Space
        RouteVcRunner,      //!< a Cue Runner VC widget (click, its key or input)
        RoutePad,           //!< a controller profile's chaser step on a Show Tree list
        RouteVcCueList,     //!< a VC Cue List (and the web page driving it) or a VC button's next/previous step, on a Show Tree list
        RouteControlMap,    //!< a Control Map binding (GO / Stop a list or cue)
        RouteFocusCall,     //!< a focus-call cue going on with its list (none since 0.4.9: the list waits)
        RouteOsc,           //!< OSC (QLab and others)
        RouteMsc,           //!< MIDI Show Control
        RouteWeb,           //!< the phone / tablet Run page (web access; "allow remote GO")
        RouteTimecode,      //!< a cue list following timecode reached a cue's time (TimecodeCues)
        RouteOther          //!< anything else (a test, a script)
    };
    Q_ENUM(Route)
    static QString routeName(Route route);
    /** The console's own routes (a key, the Run tab, the pad): the App
     *  says what a GO held and offers Operate after one in Design. */
    static bool isConsoleRoute(Route route)
    {
        return route == RouteKey || route == RouteRunTab || route == RoutePad;
    }
    /** Board Q256 (answered): what a command from the phone or Deck page
     *  (RouteWeb) needs. Every command needs GO from the phone on in Show
     *  Settings, except the emergency stop (ALL OFF): a page must always be
     *  able to stop the show. Board Q323 (answered): ALL OFF and a list's
     *  STOP never need the page's PIN (the phone or Companion must be able
     *  to stop a locked show); every other command needs it when the show
     *  has one. WebAccessRun (the server's check and the page's stopNeedsRemote /
     *  stopNeedsPin) and App::runCommand() all read these two, so they can
     *  never disagree ("shown but not done"). */
    static bool webNeedsRemoteGo(Command command)
    {
        return command != AllOff;
    }
    static bool webNeedsPin(Command command)
    {
        return command != AllOff && command != Stop;
    }

    /** GO, Back, Sub GO and Sub Back put a cue on stage (RC8 holds the
     *  previews for them). */
    static bool takesStage(Command command)
    {
        return command == Go || command == Back || command == SubGo || command == SubBack;
    }

    /*********************************************************************
     * Cue lists
     *********************************************************************/
public:
    /** The main cue list: the chaser a command with no list goes to. */
    quint32 mainCueList() const { return m_mainCueList; }
    void setMainCueList(quint32 chaserId);

    /** The cue list @a list names: the chaser with that cue-list number;
     *  empty, the main cue list -- or, with none set, the show's only
     *  chaser. Null when there's none. */
    Chaser *cueList(const QString &list) const;

    /*********************************************************************
     * Commands
     *********************************************************************/
public:
    /** THE entry point of a run command (docs/design/RUN_COMMANDS.md): what
     *  every route calls. The double-GO guard first (below): a command it
     *  holds goes nowhere. Then, with a run handler (the App's runCommand():
     *  the guards, the preview hold, the console's notices), it goes there,
     *  which then calls execute(); with none (the engine alone, a test), or
     *  off this object's thread, straight to execute().
     *
     *  The double-GO guard (board Q233, "add the double-GO guard": a student
     *  at the laptop owns GO, the pad stays armed for the staff hits, the
     *  phone page can GO too). The rules -- every later change keeps them:
     *
     *   1. A GO arriving after a GO carried out on the same cue list is
     *      held -- refused, the cue does not advance -- until the cue that
     *      GO started has visibly begun (Q328, "the guard follows the
     *      cue"): the list's runner has started it AND goBegunMs() (250 ms)
     *      have passed; never longer than goGuardMs() (Settings ▸ This Show,
     *      "Double-GO guard", 1.0 s by default; 0 turns
     *      it off). decided: a cue with a wait before its fade has begun
     *      when its wait starts, not when its fade does, so a delayed cue
     *      never holds GO for its whole delay. A cue marked Fast
     *      (ChaserStep::fast, the Show Tree cue's Fast) has no guard after
     *      it: the GO after it is never held. The window runs from the
     *      command carried out; a held one does not lengthen it. Any
     *      source, the same one twice included.
     *   2. A hold is said on every surface at once, in one text
     *      (heldNotice(), commandHeld()): the Run tab, the footer's Next
     *      chip, the phone Run page, and the pad (its notice; a long
     *      rumble only when the held press was the pad's own) -- naming why, whose command was taken and that the
     *      second was held: "Second GO held: cue 3 still starting
     *      (Laptop's GO)"; rule 3's: "BACK held: Laptop's GO took it 0.3
     *      s ago".
     *   3. Back, Sub GO, Sub Back and Stop are held, and open the window,
     *      for the whole of goGuardMs() (a Back right after a GO is held,
     *      and a GO right after a Back): only a GO after a GO follows the
     *      cue (rule 1), and Fast changes only that. ALL OFF -- the
     *      emergency stop, from the pad, the phone, a key or MSC -- is NEVER
     *      held, and clears every window. Blackout is not a run command and
     *      never comes here. Pause, Resume, Load and Reset are not held.
     *   4. Each cue list has its own window: commands on different lists
     *      never hold each other.
     *   5. Enforced here, in run(), before the run handler and execute()
     *      (claim() included): the one path every route takes (the keys and
     *      the Run tab, the pad, the phone, the VC Cue List and Cue Runner,
     *      a VC button's step, the Control Map, a focus call, OSC, MSC).
     *      Never per surface. The two GOs that step a plain chaser outside
     *      the Show Tree directly, as in QLC+ 4 -- a VC button's step and a
     *      VC Cue List's Next / Previous / Play on one -- ask admitDirect(),
     *      the same check and the same window, before they act.
     *   6. Timed on a command's arrival only: nothing on the DMX /
     *      MasterTimer path, nothing per frame.
     *   7. Someone behind catches up by pressing GO, nothing else to
     *      remember (his ask 2026-12-24): when a GO was held by rule 1 and
     *      the same source presses again, its third press in a row or
     *      later, that GO goes, and so does each one after it until the
     *      pressing stops (catchUpGapMs() with no press). A double press
     *      still plays one cue. Counted per source, so three people's one
     *      GO each never add up; a repeat within pressMs() is a switch's
     *      bounce, not a press; a GO naming a cue is not counted. Only a
     *      GO after a GO: one after a Back or a Stop is held as rule 3
     *      says, and either ends the catching up. A cue the runner has not
     *      begun is still waited for. Pressing on stops at the last cue:
     *      a GO there within catchUpGapMs() of the press before is held,
     *      whatever the window, so it neither ends the list nor, ended,
     *      starts it again. Nor does a GO on its own there (below).
     *
     *  The last cue stays up (the owner's pick, 2026-12-24): a GO with no
     *  cue to go to, on a list that is playing, is held from every source,
     *  whatever the guard's setting, and said as a hold is. One GO too many
     *  took the stage dark, and the next one played cue 1. Stop ends the
     *  list; Back, a loaded cue, a named one, a Loop and a link go as ever.
     *
     *  decided: a list following timecode GOs at its cues' times; those GOs
     *  (RouteTimecode) are never held and open no window (can change).
     *  decided: the Show tab's Play is not held: it is a timeline's play /
     *  pause toggle, not a cue list's GO, and its second press (Pause)
     *  must act at once (can change).
     *  decided: a held command never reaches execute(), so it never stamps
     *  anything as the show (OutputRuleKeeper); ALL OFF clears every
     *  window, so the first GO after it plays at once. */
    bool run(const Request &request, Route route);

    /** Rehearse (board Q445, docs/features/shows.md "Rehearse"): while
     *  one is set, run() hands it every command but ALL OFF first, before
     *  the guard; one it takes (true) is scored or parked, not carried
     *  out -- nothing advances, nothing is sent. The clock's own GOs
     *  (RouteTimecode) are parked: no list runs for real in a rehearsal. A
     *  GO from a key, the Run tab, a pad, a board or the phone is still
     *  the one GO path: it reaches run() as always and is counted there.
     *  A GO's show control out (QLab / OSC / MSC) is held while one is
     *  set ("held: Rehearse"). Empty: none (the default). */
    using Rehearse = std::function<bool(const Request &request, Route route)>;
    /** Any thread may be in run() while this is set or cleared (an MSC or
     *  OSC GO on its plugin's thread): run() takes its own copy under a
     *  lock, so the one it calls lives until that call returns. */
    void setRehearse(const Rehearse &rehearse, bool sendsOut = false);
    bool rehearsing() const;
    /** A rehearsal is set and holds a GO's show control out (QLab / OSC /
     *  MSC). One run on the rig (Rehearsal mode) sends it as the GO does. */
    bool rehearsalHoldsOut() const;

    /** THE emergency stop: ALL OFF through run(), from @a route. Every
     *  ALL OFF, Stop All and panic calls this one function, so they can't
     *  drift (control surfaces phase F): the screen's Stop All and its key,
     *  a VC Stop All button, the desk's stop (ControlMap::emergencyStop()),
     *  the pad's four together, the phone, Companion. OSC and MSC parse to
     *  the same request and reach the same run(). Never held, never asks a
     *  feature switch, a mode, a place or the PIN (Q323). True when it ran. */
    bool allOff(Route route);

    /** A GO on a list already running (a command here, a VC step button):
     *  its source renewed, so it is the show for Show-only fixtures
     *  (Fixture::ShowOnly), resumed if paused */
    void claim(Chaser *chaser);

    /** A line about a command that came from elsewhere (the VC's step
     *  button), told as a command's is (commandHandled()) */
    void say(const QString &line, bool done) { emit commandHandled(line, done); }

    /*********************************************************************
     * The double-GO guard (rules at run())
     *********************************************************************/
public:
    /** The window the Settings default to, ms. */
    static constexpr int defaultGoGuardMs() { return 1000; }
    /** The longest window Settings offer, ms. */
    static constexpr int maxGoGuardMs() { return 5000; }
    /** Rule 1: a GO after a GO is held at least this long, ms, even
     *  once its cue has begun -- what "visibly begun" takes (Q328). */
    static constexpr int goBegunMs() { return 250; }
    /** Rule 7: the press in a row, from one source, that is let through
     *  once one was held. */
    static constexpr int catchUpPresses() { return 3; }
    /** Rule 7: presses further apart than this, ms, are not in a row. */
    static constexpr int catchUpGapMs() { return 500; }
    /** Rule 7: a repeat sooner than this, ms, is a bounce, not a press. */
    static constexpr int pressMs() { return 50; }
    /** The window, ms; 0: off. The show's own (Settings ▸ This Show, saved
     *  with it), or this computer's for a show that has none. */
    int goGuardMs() const;
    /** This computer's window, from before a show kept its own: the console
     *  sets it (App, "showcontrol/goGuardMs"). None, and off, in the engine
     *  alone. */
    void setGoGuardMs(int ms);
    /** The show's own window: it holds a second GO the same way on every
     *  computer that opens it. */
    void setShowGoGuardMs(int ms);
    /** A show read from a file that says none (one saved before 0.7) takes
     *  the computer's, and keeps saying none until it is changed. A new
     *  show says what it has when it is saved. Until reset(). */
    void setGoGuardFromComputer(bool on);
    bool goGuardFromComputer() const;
    /** GO, Back, Sub GO, Sub Back and Stop: held and timed (rule 3). */
    static bool isGuarded(Command command)
    {
        return command == Go || command == Back || command == SubGo || command == SubBack
               || command == Stop;
    }
    /** Who a route is, as a hold names it: "Laptop", "Pad", "Phone"... */
    static QString sourceName(Route route);
    /** The words of a hold: @a held arrived @a agoMs after @a takenBy's
     *  @a taken. "Second GO held: Laptop's GO took it 0.4 s ago"; with
     *  @a startingCue (rule 1, a GO after a GO), why instead of when:
     *  "Second GO held: cue 3 still starting (Laptop's GO)". */
    static QString heldText(Command held, Command taken, Route takenBy, qint64 agoMs,
                            const QString &startingCue = QString());
    /** The last hold's words for heldNoticeMs() after it; empty after, or
     *  with none. What every surface shows (rule 2). */
    QString heldNotice() const;
    static constexpr int heldNoticeMs() { return 3000; }
    /** A GO, Back... on @a chaserId that does not come through run(): a
     *  plain chaser stepped directly (a VC button's step, a VC Cue List on
     *  a chaser outside the Show Tree). Held as run() would hold it (said
     *  the same way); else its window opens and true: go ahead. */
    bool admitDirect(quint32 chaserId, Command command, Route route);
    /** The clock the window is timed on, ms (monotonic; tests swap it). */
    using GuardClock = std::function<qint64()>;
    void setGuardClock(const GuardClock &clock);

signals:
    /** A command was held by the guard: @a text is heldNotice()'s, on cue
     *  list @a chaserId, the held command came by @a route. Once a hold,
     *  on the thread the command arrived on; commandHandled() says it too. */
    void commandHeld(const QString &text, quint32 chaserId, ShowControl::Route route);

private:
    /** True, and said (commandHandled()), when @a request comes while the
     *  show is still opening: a board, a phone, a clock or OSC can send one
     *  then, and its cue list may be half read. ALL OFF never is. */
    bool refusedWhileOpening(const Request &request);

    qint64 guardNow() const;
    /** True, with the words, when the guard holds @a request (rules 1-4). */
    bool holds(const Request &request, Route route, QString *text, quint32 *chaserId);
    /** holds(), and said on every surface when it does. */
    bool holdIfGuarded(const Request &request, Route route);
    /** A GO with no cue left to play: held, and said (run()'s last rule). */
    bool holdAtLastCue(const Request &request, Route route);
    /** @a command was carried out on @a chaserId: its window opens. A GO
     *  names the @a step it started (-1: not known, a direct step), the
     *  step @a from it left (-1: none), its @a cue's name and whether it
     *  is @a fast (rule 1). */
    void markTaken(quint32 chaserId, Command command, int step = -1, int from = -1, bool fast = false,
                   const QString &cue = QString());

    struct GuardMark
    {
        qint64 at = 0;
        Route route = RouteOther;
        Command command = Go;
        int step = -1;          ///< the step a GO started (-1: not known)
        int from = -1;          ///< the step it left (-1: none, from stopped)
        bool fast = false;      ///< that step is Fast: no guard after it
        QString cue;            ///< its cue's name, for the hold's words
    };
    /** Rule 7: plain GOs pressed in a row by one source on one list. */
    struct GoPresses
    {
        qint64 at = 0;          ///< the last press
        int count = 0;
        bool held = false;      ///< one of them was held by rule 1
    };
    mutable QMutex m_guardMutex;            ///< a command may arrive on a plugin's thread
    int m_goGuardMs = -1;                   ///< this computer's, ms (-1: none said)
    int m_showGoGuardMs = -1;               ///< the show's (-1: it has none)
    bool m_goGuardFromComputer = false;
    /** goGuardMs(), with the lock held */
    int guardMs() const { return qMax(0, m_showGoGuardMs >= 0 ? m_showGoGuardMs : m_goGuardMs); }
    void guardChanged();
    QHash<quint32, GuardMark> m_guardMarks; ///< cue list -> the last command carried out
    QHash<quint32, QHash<int, GoPresses>> m_goPresses;  ///< cue list -> route -> its presses
    QString m_heldText;
    qint64 m_heldAt = -1;
    GuardClock m_guardClock;
    QElapsedTimer m_guardElapsed;

public:

    /** The one place run commands are guarded, set by the App; empty: none.
     *  It must end in execute() for anything it lets through. */
    using RunHandler = std::function<bool(const Request &request, Route route)>;
    void setRunHandler(const RunHandler &handler) { m_runHandler = handler; }
    bool hasRunHandler() const { return bool(m_runHandler); }

    /** True when chaser @a chaserId plays as a Show Tree main or parallel
     *  cue list (not a Looks list, not sub-cues), so a stock QLC+ widget
     *  that drives it (the VC Cue List, a VC button's next/previous step)
     *  goes through run(). False for any other chaser, which those widgets
     *  keep stepping directly, as in QLC+ 4. */
    bool isTreeGoList(quint32 chaserId) const;

    /** Carries out @a request. False when it found nothing to act on (no
     *  such list or cue); commandHandled() says what happened either way.
     *  Only run() and its handler call this: a route calls run(). */
    bool execute(const Request &request);

    /** Would execute() put a cue on stage for @a request -- a GO, Back, Sub
     *  GO or Sub Back whose list (and named cue) is there? Exactly when
     *  execute() emits aboutToTakeStage(). */
    bool wouldTakeStage(const Request &request) const;

    /** The cue GO with no cue goes to next, on a stopped list; -1: none.
     *  For a LOADed sub-cue, its parent step (loadedSubCue() says which). */
    int loadedStep(quint32 chaserId) const { return m_loaded.value(chaserId).step; }
    /** The sub-cue LOADed in loadedStep() (LOAD 4.S2); -1 for a main cue,
     *  or none. */
    int loadedSubCue(quint32 chaserId) const { return m_loaded.value(chaserId).subCue; }
    /** The LOADed cue of @a chaserId is now step @a step (its cue moved
     *  when the Show Tree reordered the list); -1 lets go of it. */
    void moveLoaded(quint32 chaserId, int step) { movePlace(m_loaded, chaserId, step); }

    /** Stop stops in place (owner, 2026-12-23): the cue a stopped list is
     *  on -- the one it was stopped on, or in Design the one picked since --
     *  which the next GO plays. -1: none, GO starts at the first cue. What
     *  Design and Rehearsal leave is forgotten on entering Operate, so a
     *  show never starts at the cue last worked on; a Stop in Operate is
     *  kept through a visit to Design. */
    int stoppedStep(quint32 chaserId) const { return stoppedPlace(chaserId).step; }
    /** Design: cue @a step (sub-cue @a subCue) of @a chaserId was picked: GO
     *  starts there when the list is stopped. Nothing plays or changes a list
     *  playing. No effect outside Design. */
    void pickPlace(quint32 chaserId, int step, int subCue = -1);
    /** Everything is about to stop (Stop All, Fade and stop): outside
     *  Operate each list playing keeps its place, as with Stop. */
    void keepPlaces();
    /** Fade and stop stopped everything: said as Stop All's is
     *  (cueListStopped()), so the Run tab offers the cue it stopped, and
     *  timecode waits for a GO by hand (below). */
    void noteFadedAndStopped();

    /*********************************************************************
     * Timecode after a stop (the owner's pick, 2026-12-30)
     *
     * Nothing a stop ended comes back by itself. What timecode plays waits
     * for a hand:
     *  - after Stop, the GOs timecode takes on that list, until a GO by hand
     *    (any route but RouteTimecode) on it;
     *  - after Stop All or Fade and stop, every list's, and the start of a
     *    Show timeline on Follow, until a GO by hand on any list;
     *  - Follow timecode switched on again, or the timeline played by hand,
     *    is a hand's go-ahead as well.
     * Reset, and a list let go of when the next production starts, hold
     * nothing. A stop in Design or Rehearsal is forgotten on entering
     * Operate; one in Operate is kept through a visit to Design.
     *********************************************************************/
    /** Is timecode waiting for a hand on cue list @a chaserId; with none
     *  named, since everything was stopped (a timeline on Follow)? Any
     *  thread. */
    bool timecodeWaits(quint32 chaserId = UINT_MAX) const;
    /** A hand's go-ahead: over for everything a Stop All held, and for
     *  @a chaserId's own stop. Any thread. */
    void letTimecodePlay(quint32 chaserId = UINT_MAX);
    /** The steps the standby and the stopped places are on (-1: none), and
     *  put back after the list's cues moved: each still the same cue. */
    QList<int> heldSteps(quint32 chaserId) const
    {
        return { m_loaded.value(chaserId).step, m_stoppedAt.value(chaserId).step, m_workAt.value(chaserId).step };
    }
    void moveHeldSteps(quint32 chaserId, const QList<int> &steps)
    {
        movePlace(m_loaded, chaserId, steps.value(0, -1));
        movePlace(m_stoppedAt, chaserId, steps.value(1, -1));
        movePlace(m_workAt, chaserId, steps.value(2, -1));
    }

    /** The step a GO with no cue plays next on @a chaser -- what's on
     *  standby: the loaded cue; else, playing, the next not skipped; else
     *  the cue it stopped on (stoppedStep()); else the first not skipped. -1: none (the end of a single-shot list, or
     *  every step skipped). */
    int standbyStep(const Chaser *chaser) const;
    /** The sub-cue of standbyStep() on standby: a LOADed sub-cue, or
     *  the one the list stopped on; -1 when what's on standby is a main cue. */
    int standbySubCue(const Chaser *chaser) const;

    /** Cue @a step (sub-cue @a subCue, -1 for the cue itself) of
     *  @a chaser as a command names it: "4", "4.S2". */
    static QString cueName(const Chaser *chaser, int step, int subCue);
    /** The words after its number: a Show Tree cue's function is named
     *  "1.0.2-Chorus", so just "Chorus". Empty: no such cue. */
    static QString cueTitle(const Chaser *chaser, int step, int subCue);

    /** How far the cue @a chaser plays has faded in, 0..99 -- its sub-cue's
     *  own fade when it has sub-cues; -1 when nothing of it is fading (not
     *  running, no fade, or the fade is done). */
    static int fadeProgress(const Chaser *chaser);

signals:
    /** The main cue list was set (by the chaser editor, the Show Tree's
     *  current production), or let go of with its chaser. Not on load. */
    void mainCueListChanged(quint32 chaserId);

    /** A command arrived and was carried out (@a done), or not, with a
     *  line saying which and why: "GO cue 12.5 — Main", "GO cue 9: no such
     *  cue in Main". */
    void commandHandled(const QString &what, bool done);

    /** The same, with where the command came from -- and for MSC, the
     *  universe whose MIDI input it arrived on (UINT_MAX otherwise). */
    void commandFrom(ShowControl::Source source, quint32 universe,
                     const QString &what, bool done);

    /** A Sub GO fired a hit, turned one off or let a held one go: the
     *  footer's line ("Sub GO: hit Stab", "Sub GO: hit Ooh off (1 of 2)",
     *  "Sub GO: let go"), once per press. Not for a Control Map press run at
     *  once: the map says its own (ControlMap::fired). */
    void subGoSaid(const QString &what);

    /** A GO or Back is carried out (not on a refusal): @a chaserId's list
     *  went from step @a fromStep (sub-cue @a fromSub; -1: not playing) to
     *  @a step (sub-cue @a sub, -1: the cue itself). Emitted once per
     *  command on the thread it arrived on, never per frame: the Teaching
     *  log (GoLog) builds its line from it. */
    void cueTaken(ShowControl::Command command, quint32 chaserId, int fromStep, int fromSub,
                  int step, int sub);

    /** A Stop or Reset stopped (or let go of) @a chaserId's list, or the next
     *  production's first GO did (letGoFinished()); UINT_MAX: All Off, or Fade
     *  and stop, stopped every list. Once per command, when carried out (the
     *  crash-resume record, CueResume, follows it with cueTaken()). */
    void cueListStopped(quint32 chaserId);
    /** ToStart on @a chaserId: its first cue is next. */
    void wentToStart(quint32 chaserId);
    /** What timecode plays began or stopped waiting for a hand
     *  (timecodeWaits()). On the thread of the command. */
    void timecodeWaitsChanged();

    /** A GO, Back, Sub GO or Sub Back is about to put a cue on stage, from
     *  anywhere (a key, the Run tab, OSC, MSC, the VC): emitted before it
     *  acts, on the thread the command arrived on. The Show Tree holds its
     *  Design previews on it (RC8, "GO holds previews"). */
    void aboutToTakeStage(ShowControl::Source source);

    /*********************************************************************
     * Show control out (QLab out)
     *********************************************************************/
public:
    /** Which GOs are sent on: every cue, or only those with a cue number
     *  of their own (decided: the "external cue" is the cue number a cue
     *  has been given -- no second number to keep (can change)). */
    enum OutCues { OutAllCues, OutNumberedCues };

    /** The per-show settings of what a GO sends on, saved with the show. */
    struct OutSettings
    {
        bool oscEnabled = false;
        QString oscHost;                          //!< where QLab (or anything) listens
        int oscPort = 53000;                      //!< QLab's own OSC port
        /** The OSC plugin line (an interface address) it leaves from;
         *  empty: the one on the host's subnet. */
        QString oscLine;
        /** The address, "{cue}" being the cue number: "/cue/{cue}/start",
         *  or "/go" to GO whatever QLab has next. */
        QString oscPath = QStringLiteral("/cue/{cue}/start");

        bool mscEnabled = false;
        QString mscOutput;                        //!< the MIDI plugin's name for the output
        int mscDevice = 1;                        //!< the MSC device ID sent to (0..111, 127)
        OutCues cues = OutAllCues;

        bool operator==(const OutSettings &o) const
        {
            return oscEnabled == o.oscEnabled && oscHost == o.oscHost && oscPort == o.oscPort
                   && oscLine == o.oscLine && oscPath == o.oscPath && mscEnabled == o.mscEnabled
                   && mscOutput == o.mscOutput && mscDevice == o.mscDevice && cues == o.cues;
        }
    };

    /** One message on its way out, ready to send. */
    struct OutMessage
    {
        enum Kind { Osc, Msc } kind = Osc;
        QString line;                             //!< OSC: the interface line; MSC: the MIDI output
        QString host;                             //!< OSC only
        int port = 0;                             //!< OSC only
        QByteArray data;                          //!< the OSC packet, or the SysEx F0 ... F7
    };

    const OutSettings &outSettings() const { return m_out; }
    void setOutSettings(const OutSettings &settings);

    /** The OSC packet for @a path with no arguments ("/cue/4/start"):
     *  the path and ",", each NUL-padded to a multiple of 4. */
    static QByteArray oscMessage(const QString &path);
    /** The MSC GO to @a deviceId for @a cue (lighting, all-call format
     *  01): F0 7F dev 02 01 01 cue F7. */
    static QByteArray mscGo(int deviceId, const QString &cue);

    /** Where an outgoing message goes; the default hands it to the OSC or
     *  MIDI plugin's output (no sockets of its own). A test swaps it. */
    using OutSender = std::function<bool(const OutMessage &message)>;
    void setOutSender(const OutSender &sender) { m_outSender = sender; }

    /** What a GO of @a cue (step @a step of @a chaser) sends, per the
     *  settings -- nothing for a cue left out by OutNumberedCues. */
    QList<OutMessage> outMessagesFor(const Chaser *chaser, int step, const QString &cue) const;

signals:
    /** A GO sent @a count messages on (for the page's "last sent" line). */
    void sentOut(const QString &what, bool ok);

    /** A GO's show control out was held (Teaching's instructor flags,
     *  board Q203): @a what says what and why. Nothing is sent later. */
    void outHeld(const QString &what);

private:
    void sendOut(const Chaser *chaser, int step, const QString &cue);
    bool sendViaPlugin(const OutMessage &message);

private:
    OutSettings m_out;
    OutSender m_outSender;

    /*********************************************************************
     * MIDI Show Control
     *********************************************************************/
public:
    /** The device ID MSC is answered on (0..111); the all-call 127 and
     *  the group IDs (112..126) are always answered. */
    int mscDeviceId() const { return m_mscDeviceId; }
    void setMscDeviceId(int id);

    bool mscEnabled() const { return m_mscEnabled; }
    void setMscEnabled(bool enable) { m_mscEnabled = enable; }

    /** The one input MSC is answered on, by the plugin's name for it
     *  ("MIDI", "IAC Driver Bus 1") -- the port belongs to the machine, so
     *  it's named, not numbered by universe. Empty: every patched input. */
    void setMscInput(const QString &plugin, const QString &input);
    QString mscInputPlugin() const { return m_mscInputPlugin; }
    QString mscInput() const { return m_mscInput; }

    /** The universes whose input patch is the chosen MSC input (none when
     *  it isn't patched in this show); with no choice, every universe with
     *  an input patched. */
    QList<quint32> mscUniverses() const;

    /** Whether MSC arriving on @a universe's input is answered. */
    bool acceptsMscFrom(quint32 universe) const;

    /** Decodes one MSC message (with or without its F0 ... F7) for device
     *  @a deviceId. False when it isn't MSC, isn't for us, or isn't a
     *  command we carry out. */
    static bool parseMsc(const QByteArray &sysEx, int deviceId, Request *out);

public slots:
    /** SysEx from a patched MIDI input: an MSC command is carried out. */
    void handleSysEx(quint32 universe, const QByteArray &sysEx);

    /*********************************************************************
     * OSC
     *********************************************************************/
public:
    /** The commands in one OSC datagram (a message, or a bundle of them).
     *  Addresses we don't know are left out. */
    static QList<Request> parseOsc(const QByteArray &datagram);

    /** Carries out the commands in @a datagram; the count carried out. */
    int handleOsc(const QByteArray &datagram);

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    void reset();
    bool loadXML(QXmlStreamReader &root);
    bool saveXML(QXmlStreamWriter *doc) const;

    /*********************************************************************
     * Sub GO fires the cue's hits (a cue with no sub-cues)
     *********************************************************************/
public:
    /** Whether a hit plays as a Flash (held while the control is down)
     *  rather than a Toggle: the console sets it (a VC button holding the
     *  hit as Flash). Unset, or a Control Map trigger on the hit held as
     *  Momentary, decides alone. */
    using HitFlashOf = std::function<bool(quint32 hitId)>;
    void setHitFlashOf(const HitFlashOf &flashOf) { m_hitFlashOf = flashOf; }
    bool hitIsFlash(quint32 hitId) const;
    /** The release of a Sub GO control on @a route (a board key: RouteControlMap,
     *  the Run tab's button: RouteRunTab): the last Flash hit a press on that
     *  route started lets go. False: it held none. */
    bool subGoRelease(Route route);
    /** Whether a Sub GO from @a route says when it is let go (subGoRelease()):
     *  only then does a Flash hit play as a Flash; elsewhere as a Toggle. */
    static bool subGoReleases(Route route);
    /** The hits Sub GO fires on @a chaser now: its live cue has no Sub GO
     *  sub-cues, and these hits are armed at that cue (tree order) and
     *  chosen for Sub GO on its page (@a chosenOnly false: chosen or not). */
    QList<quint32> subGoHitsNow(const Chaser *chaser, bool chosenOnly = true) const;
    /** The hit Sub GO last held down (a Flash) and still holds, else invalid. */
    quint32 subGoHeldHit() const { return m_subGoHeld.isEmpty() ? UINT_MAX : m_subGoHeld.last().first; }
    /** How many Flash hits Sub GO holds down now. */
    int subGoHeldCount() const { return m_subGoHeld.size(); }
    /** The hit @a hitId, started by a control that keeps no watch on it (Sub
     *  GO, a phone, Companion): when its place ends -- GO moves on -- it is
     *  let go over its fade out, as a VC button's. A hazard's, a relay's or
     *  a curtain's has no time of its own and would stay on. Main thread
     *  only; call it where the hit is started. */
    void letGoWithItsPlace(quint32 hitId);

private:
    /** Sub GO on @a chaser's cue @a cue, which has no sub-cues: its hits,
     *  from @a route. Main thread only. */
    bool subGoHit(Chaser *chaser, const QString &cue, Route route, QString *line);
    /** subGoHit(), with the line said for it: what it fired, or why not. */
    bool subGoHitOutcome(Chaser *chaser, const QString &cue, Route route, QString *line);
    /** Hits of m_endWithPlace whose place is no longer live: let go; and GO
     *  leaving the cue starts its hits' turns over. */
    void letGoDisarmedHits();
    /** Hear when a hit's place ends (letGoDisarmedHits()). */
    void watchHitPlaces();
    /** ALL OFF: forget the hits Sub GO holds and those that end with their
     *  place. Main thread only. */
    void clearSubGoHits();

    HitFlashOf m_hitFlashOf;
    quint32 m_subGoCue = UINT_MAX;      ///< the cue whose hits take turns
    quint32 m_subGoList = UINT_MAX;     ///< its cue list
    int m_subGoTurn = 0;                ///< the next of them
    QList<QPair<quint32, Route>> m_subGoHeld;   ///< Flash hits held Sub GOs play, and their routes
    QSet<quint32> m_endWithPlace;       ///< started by Sub GO or a phone: letGoWithItsPlace()
    bool m_subGoMomentary = false;      ///< run() of a Request with held: its hit plays as a Flash

private slots:
    void slotFunctionRemoved(quint32 id);

private:
    QString listName(const Chaser *chaser) const;
    void go(Chaser *chaser, int step);
    /** A GO carried out: the footer's "emergency stop" goes */
    void noteGo();
    /** The keeper told the show's lists, before a Run action stamps one. */
    void noteRunList();
    void goSubCue(Chaser *chaser, int step, int subCue);

private:
    Doc *m_doc;
    quint32 m_mainCueList;
    struct Standby
    {
        int step = -1;
        int subCue = -1;                ///< a LOADed sub-cue of step; -1: none
        bool atWork = false;            ///< LOADed in Design or Rehearsal: not the show's
    };
    QHash<quint32, Standby> m_loaded;   ///< chaser id -> cue on standby
    QHash<quint32, Standby> m_stoppedAt; ///< ... -> the cue Stop left it on, in Operate
    QHash<quint32, Standby> m_workAt;   ///< ... -> in Design and Rehearsal: stopped on, or picked in Design
    static void movePlace(QHash<quint32, Standby> &places, quint32 chaserId, int step)
    {
        if (!places.contains(chaserId))
            return;
        if (step < 0)
            places.remove(chaserId);
        else
            places[chaserId].step = step;
    }
    /** What timecode plays waits: @a chaserId's list was stopped, UINT_MAX
     *  every one (timecodeWaits()). */
    void holdTimecode(quint32 chaserId);
    mutable QMutex m_waitsMutex;        ///< guards the one below (a Stop comes on any thread)
    /** Lists stopped by Stop (UINT_MAX: Stop All) and no GO by hand since ->
     *  stopped in Design or Rehearsal: not the show's. */
    QHash<quint32, bool> m_timecodeWaits;
    /** @a starting is about to be the first list of its production to play:
     *  each list of another production with no cue left to go to, only
     *  holding its last one, lets go (the owner's pick, 2026-12-30). Their
     *  names; empty: none. */
    QString letGoFinished(const Chaser *starting);
    /** Operate itself, not Rehearsal. */
    bool inShow() const;
    /** Where a stopped @a chaserId stands (stoppedStep()). */
    Standby stoppedPlace(quint32 chaserId) const;
    /** @a chaser stops now: its place kept. */
    void keepPlace(const Chaser *chaser);
    /** What GO with no cue plays: loaded, or (stopped) the place kept. */
    Standby standbyPlace(const Chaser *chaser) const;
    void forgetPlace(quint32 chaserId);
    int m_mscDeviceId;
    bool m_mscEnabled;
    QString m_mscInputPlugin;           ///< empty: any input
    QString m_mscInput;
    RunHandler m_runHandler;            ///< the App's runCommand(); empty: none
    std::shared_ptr<const Rehearse> m_rehearse; ///< setRehearse(); null: none
    bool m_rehearseSends = false;       ///< setRehearse()'s sendsOut
    mutable QMutex m_rehearseLock;      ///< guards m_rehearse (run() is called from any thread)
    Source m_source;                    ///< of the command being carried out
    quint32 m_sourceUniverse;           ///< MSC: the universe it came in on
};

/** @} */

#endif
