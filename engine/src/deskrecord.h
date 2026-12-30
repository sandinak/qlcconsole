/*
  Q Light Controller Plus
  deskrecord.h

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

#ifndef DESKRECORD_H
#define DESKRECORD_H

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QList>
#include <QHash>
#include <QSet>
#include <functional>

#include <QSet>
#include "surfacelayout.h"
#include "controlmap.h"
#include "grandmasterpickup.h"
#include "qlcengine_export.h"

class QLCIOPlugin;
class QTimer;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * This computer's desk (docs/design/CONTROL_SURFACES_EVAL.md section 6,
 * phase D; decisions Q305-Q309, Q314-Q319, Q322 in CONTROL_SCOPES.md): the
 * static roles STOP, Grand Master, GO and Back belong to THIS computer, not
 * to the show. Each is a control of a device, learned once by pressing it,
 * and kept in this computer's settings (QSettings group settingsGroup(),
 * never in the show file), by the device's identity (ControllerJobs::
 * deskIdentityFor(): a MIDI port by its name, a Windows repeat by its "2- "
 * unit, ALSA by client:port).
 *
 * It reaches the program through the show's own patch (Q322): a role is
 * live where a universe's input has its device. A repatch moves it with
 * the device (rebind()); a show that has not patched the device says so
 * (NotPatched) and patchIt() patches it, named and undoable.
 *
 * Its controls are static: the one dispatch point (InputOutputMap::
 * setStaticControls()) keeps every show listener off them, and a show's
 * Control Map trigger on one is kept but not armed, listed as blocked
 * (Q309). Both stops are live, unless the show's sits on a control the
 * desk uses for something else (Q315). The show's own Grand Master input
 * and its GO of the Run tab's list are fallbacks, armed only while this
 * computer has no live role for them (Q314).
 *
 *  - STOP: ALL OFF on each press (ShowControl::allOff()), always: with no
 *    show, no binding, a Learn open, in Design or Operate, while loading.
 *    Learned press, release, press on a button.
 *  - GO / Back: one press GOes / goes back on the Run tab's list
 *    (ControlMap::runList()), through ShowControl::run() and its
 *    double-GO guard (Q317). Learned on a button; a fader is refused.
 *  - Grand Master: the fader, with GrandMasterPickup after a load (deaf
 *    while it loads), a replug, a wake and its port (re)patched (Q316).
 *    Learned on a fader; a button is refused.
 *  - Hazard hold / Hazard arm / Hazard kill (board Q352 A, Q353 A): the
 *    spotter's or laser safety officer's controls, independent of the
 *    operator (OutputRuleKeeper's hazard arming). Hold is the deadman a
 *    Burst hazard fires only under (down: held; released: safe at once);
 *    Arm arms the Running ones; Kill turns every hazard off and disarms
 *    (always, a learn or Identify open too, as STOP). Learned on a
 *    button, never on the control of GO, Back or a STOP (the desk's or
 *    the show's) nor on the computer keyboard (it can't hear one);
 *    another device than GO's is better (hazardDeviceNote()). Their
 *    device lost -- unplugged, its patch gone, the role turned off --
 *    disarms every hazard. One set for the show (per-hazard groups are a
 *    follow-up).
 *
 * Each role can be turned off on this computer (setOn(), Q317). Every change
 * a person makes asks for the show's PIN when it has one (Q319: isLocked()).
 *
 * The console jobs (board Q431-Q436, docs/design/SURFACES_STATIC.md):
 * Blackout, Blind, Sub GO, Next / Previous song, Fade and stop, Clear the
 * selection, Edit Live's Store, Tap N, Effect speed N, Effect size and
 * Timeline Cycle are this computer's too -- per board (its identity), a
 * table of control -> job, kept beside the roles and never in the show.
 * Seeded once per board from its type's profile (its console <Role>s),
 * given on the map (Control ▸ Control Surfaces…), carried by the .qlcdesk
 * file (version 2). The Control Map fires and lights them (liveJobs(),
 * ControlMap::deskJobOn()). An old show's own copies are offered to move
 * here when it opens (moveShowJobs(), Q433 B), one undo step.
 * GUI thread only.
 */
class QLC_ENGINE_EXPORT DeskRecord final : public QObject
{
    Q_OBJECT

public:
    explicit DeskRecord(Doc *doc, QObject *parent = nullptr);
    ~DeskRecord() override;

    enum Role { Stop = 0, GrandMaster, Go, Back, HazardHold, HazardArm, HazardKill, HazardLockout };
    Q_ENUM(Role)
    static constexpr int RoleCount = 8;

    /** Where a role stands on this computer in this show. */
    enum State
    {
        NotSet,         //!< nothing learned
        Off,            //!< learned, turned off on this computer (Q317)
        Live,           //!< its device is on a universe's input: it works
        NotPatched,     //!< its device is here, but this show's patch lacks it (Patch It)
        NotConnected,   //!< its device is not plugged in
        Busking         //!< its board is set to Busking in this show (HitButtons)
    };

    struct Binding
    {
        QString identity;       //!< ControllerJobs::deskIdentityFor()
        QString device;         //!< the device's name, as a person reads it
        QString plugin;         //!< its plugin ("MIDI")
        quint32 channel = 0xFFFFFFFF;
        QString control;        //!< the control in words, when learned ("Note 82, MIDI ch 1")
        bool on = true;         //!< Q317: turned off on this computer when false

        bool isSet() const { return !identity.isEmpty() && channel != 0xFFFFFFFF; }
        bool operator==(const Binding &o) const
        {
            return identity == o.identity && device == o.device && plugin == o.plugin
                   && channel == o.channel && control == o.control && on == o.on;
        }
    };

    static QList<Role> roles();
    /** "STOP", "Grand Master", "GO", "Back", "Hazard hold", "Hazard arm",
     *  "Hazard kill", "Hazard lockout" */
    static QString roleName(Role role);
    /** The settings key: "stop", "gm", "go", "back", "hazardhold",
     *  "hazardarm", "hazardkill", "hazardlockout" */
    static QString roleKey(Role role);
    /** The spotter's (Hazard hold, arm or kill) and the master lockout's */
    static bool isHazardRole(Role role)
    {
        return role == HazardHold || role == HazardArm || role == HazardKill || role == HazardLockout;
    }
    /** Why @p role may not be learned on @p universe / @p channel (it is
     *  GO's, Back's or a STOP's, the desk's or the show's, or a key of the
     *  computer keyboard: ControlMap::KeyboardUniverse); empty when it may.
     *  Only a hazard role is refused anything here. */
    QString learnRefusal(Role role, quint32 universe, quint32 channel) const;
    /** "Hazard hold shares APC MINI with GO: …" when a set hazard role is
     *  on the same device as the desk's GO; empty otherwise. */
    QString hazardDeviceNote() const;
    /** The hazard roles set here that nobody can press now (device away, not
     *  patched, turned off), while the show has a hazard they are for: Hold a
     *  Burst and Arm a Running one with the Board operator among its spotters,
     *  Kill any. Empty for a show with no hazards. */
    QList<Role> deadHazardRoles() const;
    /** Why @p role's device is not missing here though it is not connected
     *  (SurfaceAutoPatch::notExpectedReason(): "Not used on this computer",
     *  "Not plugged in here for 41 days"); empty when the role is live, or
     *  its device is simply away and wanted. Such a role is not warned
     *  about in the footer; a hazard key there is still named by Show
     *  Review and the Run tab, and a Hazard kill there refuses arming. */
    QString awayReason(Role role) const;
    /** A board was said not used here, or used again (SurfaceAutoPatch::
     *  setNotUsed()): changed() for the footer and the Run tab. */
    void awayChanged();
    /** The Grand Master takes a fader; the others a button. */
    static bool takesFader(Role role) { return role == GrandMaster; }
    /** The QSettings group the record is kept in. */
    static QString settingsGroup();

    /*********************************************************************
     * The record
     *********************************************************************/
public:
    Binding binding(Role role) const { return m_bindings[role]; }
    bool isSet(Role role) const { return m_bindings[role].isSet(); }
    bool anySet() const;
    State state(Role role) const;
    bool isLive(Role role) const { return state(role) == Live; }
    /** Whether the show has the board on @a universe set to Busking
     *  (HitButtons::isBusking()): its GO, Back and Grand Master and its
     *  console jobs are off here, kept for when it is a Show console again.
     *  A STOP and the hazard keys always work. */
    bool isBusking(quint32 universe) const;
    /** Whether a control is known to be a button (board Q368): its input
     *  profile's channel is not a slider, knob or encoder, or with no such
     *  channel, the board's drawing makes it a key or a pad. False when
     *  nothing says (an OSC fader, a MIDI box with no profile). The Grand
     *  Master is never on one: rebind() drops it, and says so in the Board
     *  Log. */
    bool isKnownButton(quint32 universe, quint32 channel) const;
    /** Whether a control is an endless encoder: its profile's channel is an
     *  Encoder (relative values), or with no such channel the board's
     *  drawing makes it one. */
    bool isEndlessEncoder(quint32 universe, quint32 channel) const;
    /** Why the Grand Master may not be on a control (board Q368: a slider
     *  or a knob only): a button, or an endless encoder whose relative
     *  values are no level. Empty: it may. */
    QString grandMasterRefusal(quint32 universe, quint32 channel) const;
    /** What the profile (profileKind()) and the board's drawing
     *  (layoutKind()) say a control is: -1 nothing, 0 a fader or knob,
     *  1 a button, 2 an endless encoder. */
    int profileKind(quint32 universe, quint32 channel) const;
    int layoutKind(quint32 universe, quint32 channel) const;
    /** Both say it is a button, or both an encoder: a Grand Master kept
     *  there is forgotten, not only left unused. */
    bool kindsAgreeNotForGrandMaster(quint32 universe, quint32 channel) const;
    /** The universe @p role reaches the program on now; invalid when not live. */
    quint32 universeOf(Role role) const;
    /** The roles whose device is @p universe's: live there, or (not live)
     *  waiting on it -- their device unplugged from it, or the universe
     *  waiting for a device of their device's name. What a notice of that
     *  universe's device going names (ControlOwners::jobsOn()). */
    QList<Role> rolesOn(quint32 universe) const;
    /** Whether @p universe / @p channel is a live role here (and which). */
    bool isDeskControl(quint32 universe, quint32 channel, Role *role = nullptr) const;
    /** As isDeskControl(), of a board that is not plugged in too: the role
     *  this computer keeps on it. What a drawing says; a press is
     *  isDeskControl()'s alone. */
    bool deskControlOn(quint32 universe, quint32 channel, Role *role = nullptr) const;
    /** "APC MINI · Note 82 · on Universe 3", "not set", "off on this
     *  computer", "APC MINI is not patched in this show". */
    QString stateText(Role role) const;

    /** Q319: a change asks for the show's PIN while one is set. */
    bool isLocked() const;
    /** The PIN: the next change is allowed (one PIN, one change: a learn,
     *  a tick, an import); relock(), a PIN change or a load lock it again. */
    bool unlock(const QString &pin);
    /** The UI asked for the PIN itself (ShowSettingsDialog::askForPin()):
     *  as unlock(), for the next change only. */
    void setUnlocked(bool on) { m_unlocked = on; }
    void relock();

    /** Learned bindings (each change false while locked or unchanged). */
    bool setBinding(Role role, const Binding &binding);
    bool clear(Role role);
    /** Q317: one static role off (or on again) on this computer. */
    bool setOn(Role role, bool on);

    /** The map's click-to-assign (Q355): make @p universe's control
     *  @p channel this computer's @p role, as a learn would, without the
     *  press. Refused (false, @p why says it) while locked, for a fader on a
     *  button role or a button on the Grand Master, and for the show's
     *  emergency stop on GO, Back and the Grand Master; the role's old
     *  control is let go, and another role on this control gives it up. */
    bool assignRole(Role role, quint32 universe, quint32 channel, QString *why = nullptr);

    /** Why the last change was refused ("Enter the show's PIN…"). */
    QString lockedText() const;

    /*********************************************************************
     * Console jobs (board Q431-Q436): this computer's, per board
     *********************************************************************/
public:
    struct Job
    {
        QString identity;       //!< ControllerJobs::deskIdentityFor()
        QString device;         //!< the board's name, as a person reads it
        QString plugin;
        quint32 channel = 0xFFFFFFFF;
        QString control;        //!< the control in words ("F6")
        QString job;            //!< ControlMap::consoleJobKey(): "blackout", "fadeStop:5"

        bool isSet() const { return !identity.isEmpty() && channel != 0xFFFFFFFF && !job.isEmpty(); }
        bool operator==(const Job &o) const
        {
            return identity == o.identity && device == o.device && plugin == o.plugin && channel == o.channel
                   && control == o.control && job == o.job;
        }
    };
    /** Every console job of this computer, board by board. */
    QList<Job> jobs() const { return m_jobs; }
    /** @p identity's (one board's). */
    QList<Job> jobsOf(const QString &identity) const;
    /** The boards that have console jobs here, in the order first given. */
    QStringList jobBoards() const;
    /** Whether @p universe / @p channel is one of this computer's console
     *  jobs, live here now (and which: @p job its key). */
    bool isDeskJobControl(quint32 universe, quint32 channel, QString *job = nullptr) const;
    /** As isDeskJobControl(), of a board that is not plugged in too. */
    bool deskJobOn(quint32 universe, quint32 channel, QString *job = nullptr) const;
    /** Every live console job: (universe << 32 | channel) -> its key. */
    QHash<quint64, QString> liveJobs() const { return m_liveJobs; }
    /** Where @p job stands: live here, its board not connected, not
     *  patched in this show, or not used (its control is a role's now). */
    bool isJobLive(const Job &job) const;
    /** Where a job stands, as a state: live; its board here but the job off
     *  (jobProblemHere(), a fader job on a key...); its board not patched in
     *  this show; not connected; a job this build doesn't know. */
    enum JobState { JobLive, JobOff, JobNotPatched, JobNotConnected, JobUnknown };
    JobState jobState(const Job &job) const;
    QString jobStateText(const Job &job) const;
    /** "Blackout", "Fade and stop over 5 s", "Tap Speed 1"; the key itself
     *  when it is none this build knows. */
    QString jobName(const QString &job) const;
    /** Why @p job may not be this computer's on @p universe / @p channel
     *  (the safety rules: never a role's control -- STOP, GO, Back, the
     *  Grand Master, a hazard's -- nor the board's Shift, a key of its stop
     *  chord, a page key, the show's emergency stop; a Shift+ job only on a
     *  board with a Shift; a fader job a fader's, a key job a key's). Empty:
     *  it may. */
    QString jobRefusal(quint32 universe, quint32 channel, const QString &job) const;
    /** Give @p universe's control @p channel console job @p job (the map's
     *  click). False while locked (Q436: the show's PIN, as every desk
     *  change) or refused (@p why). The same job elsewhere on that board
     *  moves here. */
    bool setJob(quint32 universe, quint32 channel, const QString &job, QString *why = nullptr);
    /** The control's console job off (false: none, or locked). */
    bool clearJob(quint32 universe, quint32 channel);
    bool clearJob(const QString &identity, quint32 channel);
    /** The whole table, as it was (an Undo). False while locked. */
    bool setJobs(const QList<Job> &jobs);

    /** The show is loaded, its Virtual Console too (a turn after
     *  Doc::loaded), or the app has started with none to load: the console
     *  keys go live; the waiting boards' are given; a key seeded before any
     *  show was ready that this show's listener has is left off for this
     *  show and named (the job stays this computer's). */
    void showReady();

    /** Q433 B: the open show's console jobs on a board's controls
     *  (ControlMap::showConsoleJobs()) moved to this computer, each on the
     *  same control of the same board: this computer's copy first, then
     *  the show's taken off, so a press never falls through a gap. A job
     *  this computer can't take (jobRefusal(), or another of its own on
     *  that control) stays in the show, named in @p kept. The show is
     *  marked modified (the file changes only when it is saved). One undo
     *  step: undoMove(). A key the show also uses -- another trigger at any
     *  place, or a listener in @p taken (universe << 32 | channel -> what:
     *  a Virtual Console widget, found by the UI) -- stays the show's.
     *  Returns how many moved; -1 while locked. */
    int moveShowJobs(QString *summary = nullptr, QStringList *kept = nullptr,
                     const QHash<quint64, QString> &taken = QHash<quint64, QString>());
    /** Whether the last move can be undone (in the show it moved from). */
    bool canUndoMove() const { return m_moveUndo.valid; }
    /** The show's copies back, this computer's table as it was. */
    bool undoMove();
    /** "Never for this show" (Q433 B): this computer does not offer again
     *  for the show file @p showPath (kept in its settings, never the show). */
    static bool neverOfferFor(const QString &showPath);
    static void setNeverOfferFor(const QString &showPath, bool never = true);
    /** What else of the show listens to a board's controls, found by the UI
     *  (ControlOwners: a Virtual Console widget, a speed master's or channel
     *  group's input, the encoder bank, the show's Grand Master input):
     *  channel -> what, in words, for @p channels of @p universe. Seeding a
     *  board's console keys leaves such a key to the show and names it in
     *  the Board Log, as Move and Use Its GO, Back and Grand Master… do. Unset (the engine
     *  alone): only the Control Map's triggers are known. */
    using TakenProvider = std::function<QHash<quint32, QString>(quint32 universe, const QList<quint32> &channels)>;
    void setTakenProvider(const TakenProvider &provider) { m_takenProvider = provider; }
    /** Which of @a channels the show's other listeners have, and whose they are. */
    QHash<quint32, QString> takenOn(quint32 universe, const QList<quint32> &channels) const
    { return m_takenProvider ? m_takenProvider(universe, channels) : QHash<quint32, QString>(); }
    /** The app starting (App::startup()): every DeskRecord made from now on
     *  keeps its console keys off until the first show is ready, or the app
     *  says there is none to load (showReady()): a press while the splash
     *  turns the event loop never fires a key of a show not open yet. */
    static void setHoldAtStart(bool hold);
    /** Seed @p identity's console jobs again from its type (the board's
     *  set-up done by hand), as seedDefaults() does the first time. */
    void forgetJobsSeeded(const QString &identity);
    /** Whether this computer keeps a console job on @p universe's control
     *  @p channel (live or not): a page key is never given there. */
    bool hasJobOn(quint32 universe, quint32 channel) const;
    /** Why a console job on @p universe / @p channel can't act here now,
     *  whatever its board (the checks rebind() makes): a role's control, a
     *  key of the stop chord, the Shift, a Shift+ job on a board with none,
     *  the show's emergency stop, a page key ("this key is a page key
     *  now"), the show's Grand Master input. Empty: it may. */
    QString jobProblemHere(quint32 universe, quint32 channel, const ControlMap::Target &job) const;

    /*********************************************************************
     * A board with no drawing: its type's roles, offered (Surfaces S3a)
     *********************************************************************/
public:
    /** The desk roles @p universe's profile declares (a surface type with no
     *  drawing: the APC mini mk1, a fader box), for its Set Up to offer. They
     *  are never learned by themselves on a connect: nothing says how such a
     *  board guards its stop, and its keys may be a show's. STOP is never
     *  among them (learn it in All Surfaces). Empty: none, or the board has a
     *  drawing (its roles come with its set-up). */
    QList<SurfaceLayout::Role> offeredTypeRoles(quint32 universe) const;
    /** Learn offeredTypeRoles() for this computer, asked by a person (the
     *  board's Set Up). Never in Operate, never while locked (the PIN).
     *  Skipped, each said in @p notes: a control in @p taken (what the UI
     *  found there: a Virtual Console widget, the show's Grand Master
     *  input), one the show's Control Map has, one another role of this
     *  computer has. Returns the roles learned. */
    QList<Role> useTypeRoles(quint32 universe, const QSet<quint32> &taken, QStringList *notes = nullptr);

    /*********************************************************************
     * Learning (four typed learns)
     *********************************************************************/
public:
    /** Listen for @p role's control: STOP a button pressed, released and
     *  pressed again; GO and Back a button; the Grand Master a fader. The
     *  wrong kind is refused (learnRefused()), and a control refused once
     *  stays refused for this learn (a fader pulled to 0 is no press). The
     *  show's emergency stop is refused for GO, Back and the Grand Master.
     *  Another role's control still does its job meanwhile. A learn ends
     *  by itself after learnTimeoutMs(), on a load and on a mode change
     *  (learnCancelled()). False while locked. */
    bool learn(Role role);
    /** Stop listening, nothing learned (learnCancelled() with no words). */
    void cancelLearn();
    bool isLearning() const { return m_learning; }
    /** How long a learn listens before it gives up (ms; 30 s). */
    int learnTimeoutMs() const { return m_learnTimeoutMs; }
    void setLearnTimeoutMs(int ms) { m_learnTimeoutMs = ms; }
    Role learningRole() const { return m_learnRole; }
    /** STOP's two presses must come within this (ms). */
    void setConfirmMs(int ms) { m_confirmMs = ms; }

    /*********************************************************************
     * Devices and the show's patch
     *********************************************************************/
public:
    /** The desk's identity of the device on @p universe's input; empty: none. */
    QString identityOfUniverse(quint32 universe) const;
    /** The same of the board there, plugged in or not (its kept input's
     *  name): what is given to a key on its drawing is kept by this. */
    QString boardIdentity(quint32 universe) const;
    /** The device of @p universe's input is here now. */
    bool isBoardHere(quint32 universe) const;
    /** The board there is not plugged in and never was on this computer. */
    bool isFirstTime(quint32 universe) const;
    /** What such a board is given by itself when it is first plugged in
     *  here, by control: its type's desk roles nothing has yet and its
     *  console keys. Empty for a board this computer has had. */
    QHash<quint32, QString> jobsWaiting(quint32 universe) const;
    /** Give a board that is not plugged in its type's console keys now, as
     *  the first plug-in would, so a key changed on its drawing stays
     *  changed. True when any was given. */
    bool giveDefaultJobs(quint32 universe);
    /** "Two devices are called APC MINI: …" for each set role whose
     *  device can't be told from another here; empty when none. */
    QString duplicateWarning() const;
    /** The default roles of each board patched here whose surface type
     *  has them (SurfaceLayout::roles() with "seed": the APC40 mk2's PLAY
     *  is GO), learned for this computer the first time each board -- by
     *  its identity -- is patched: only a role not learned yet, never on
     *  a control another role has, never the show's emergency stop for GO,
     *  Back or the Grand Master. A board is seeded once: a role cleared
     *  afterwards stays cleared. The show's PIN (Q319) doesn't stop it: a
     *  board sets itself up in every show, and only what a person changes
     *  asks. Runs by itself on every patch and load; true when a role was
     *  learned. */
    bool seedDefaults();
    /** Undo of a board's set-up (SurfaceAutoPatch::undo()): the roles that
     *  seeding gave @p identity this session, still as seeded, let go (a role a
     *  person bound by hand, or re-bound since, stays), a cut-over it made
     *  handed back, and the board forgotten as seeded so a set-up by hand
     *  seeds it afresh.  A role it took over from another board goes back
     *  to that board; with no identity nothing is released. While locked, only
     *  what was seeded while locked. True when anything changed. */
    bool releaseSeeded(const QString &identity);
    /** The identity the last cut-over moved roles to; empty when none to undo. */
    QString cutOverIdentity() const { return m_cut.newIdentity; }
    /** The identities seedDefaults() has seeded on this computer. */
    QStringList seededDevices() const;

    /** Cut-over: a board that holds this computer's core roles (GO, Back,
     *  STOP, the Grand Master) and is gone -- unplugged, not here -- when a
     *  new surface with defaults for them comes online, hands them over:
     *  they move to the new board by themselves and cutOver() says so (the
     *  notice, with Undo). While the old board is still here nothing moves:
     *  the new one gets its defaults only for roles nobody holds, and is
     *  given a role when the board holding it lets go of it (cleared). */
    bool canUndoCutOver() const { return !m_cut.roles.isEmpty(); }
    /** The last cut-over's sentence ("GO, Back, STOP and Grand Master moved
     *  to APC64 from FaderPort 2"); empty when none can be undone. */
    QString cutOverText() const { return m_cut.text; }
    /** Put the roles of the last cut-over back on the board they came from,
     *  and never move them to that new board again. False: nothing to undo,
     *  or the desk is locked. */
    bool undoCutOver();

    /** The devices set roles need that this show's patch lacks, but are
     *  plugged in (Patch It can patch them). */
    QStringList missingDevices() const;
    /** Patch the first of missingDevices() to a universe whose input is
     *  free (one added when none is). Returns the universe; @p what says
     *  it ("Patched APC MINI to Universe 3's input."). Invalid when there
     *  was nothing to patch. Undo with undoPatchIt(). */
    quint32 patchIt(QString *what = nullptr);
    /** Whether patchIt() can be undone: only in the show it patched (a
     *  load or clearContents() forgets it, and says changed()). */
    bool canUndoPatch() const { return m_patchedUniverse != 0xFFFFFFFF; }
    /** @p role's device sits on a universe whose input passes through to
     *  DMX: the desk can't hear it there (NotPatched, and Patch It leaves
     *  it alone: passthrough is the show's to turn off). */
    bool isOnPassthrough(Role role) const;
    /** The device patchIt() patched off again (and the universe it added
     *  removed). @p what says it. */
    bool undoPatchIt(QString *what = nullptr);

    /*********************************************************************
     * GO, and the Grand Master's pick-up
     *********************************************************************/
public:
    /** What GO plays: "GO → Act 2 main" (the Run tab's list), or that the
     *  Run tab has none. */
    QString goTargetText() const;
    /** The Grand Master waits to pick up (after a load, a replug, a wake):
     *  its fader spoke after the dump and is not at the master yet. */
    bool grandMasterWaiting() const
    { return isLive(GrandMaster) && m_gmPickup.waiting() && m_gmPickup.last() >= 0; }
    /** "GM waiting: bring the fader to 100 %"; empty when not waiting. */
    QString grandMasterHint() const;
    /** Wait to pick up again: a load, a replug, a wake. */
    void rearmGrandMaster();
    /** How long after the hand's last move a motor fader is sent the master
     *  again, on a board that has no touch sensor (ms); tests shorten it. */
    void setGrandMasterSettleMs(int ms) { m_gmSettleMs = ms; }
    /** How long after a plug, a replug, a load or a new feedback line the
     *  motor fader is sent the master a second time (ms): a board that has
     *  just powered up drives its fader by itself (the FaderPort 2 runs it
     *  to the top) and drops what it is sent meanwhile (bench 9). */
    void setMotorAgainMs(int ms) { m_motorAgainMs = ms; }
    /** How long a touch of the Grand Master's motor fader with no fader
     *  value holds the motor (a lost touch-off); tests shorten it. */
    void setGrandMasterTouchExpiryMs(int ms) { m_gmTouchExpiryMs = ms; }
    /** A hand is on the Grand Master's motor fader (its touch held, or a
     *  move not yet settled): nothing is sent to its motor now. */
    bool grandMasterHandOn() const;
    /** A clock in ms for the pick-up's dump window (a test's). */
    void setClock(const std::function<qint64()> &clock) { m_clock = clock; }

    /*********************************************************************
     * Shift guards: a board with a Shift key (SurfaceLayout::shiftChannel())
     * asks for it on STOP, and on the GO that releases a stop, so neither
     * is hit by a stray press. The board's own default, or the show's word
     * (ControlMap::shiftGuardStopSetting(board), each board its own). The keyboard's, the footer's
     * and every other stop stay one press.
     *********************************************************************/
public:
    /** Whether STOP on @p universe's board needs Shift held. */
    bool shiftGuardsStop(quint32 universe) const;
    /** Whether the GO that releases an emergency stop needs Shift. */
    bool shiftGuardsRelease(quint32 universe) const;
    /** Whether @p universe's board has a Shift key at all. */
    bool hasShift(quint32 universe) const;
    /** Going into Operate (board Q392): one line for each patched board
     *  whose own layout guards its STOP with Shift but whose show setting
     *  takes it off -- "APC64: STOP is one key. Connections ▸ Devices ▸
     *  APC64 ▸ Stop needs Shift". Empty when every board is as it should be. */
    QStringList unguardedStops() const;
    bool shiftHeld(quint32 universe) const { return m_shiftDown.contains(universe); }

    /*********************************************************************
     * The stop chord: a board whose layout names two controls
     * (SurfaceLayout::stopChord(): the P1-M's STOP + RECORD, the PMJ's
     * Seq + O) stops only while both are down, in either order. It is the
     * same two-control stop as Shift's, for a board whose Shift is not on
     * its panel or whose stop key does another job. A bare press of the
     * stop's own key says how it stops (guardedWords()); the keyboard's and
     * the footer's stop stay one press.
     *********************************************************************/
public:
    /** Hears one value of a control of @p universe's board: the chord's
     *  second control going down stops (ALL OFF). Called for every input
     *  here, and by an overlay that hears the board itself (the PMJ);
     *  hearing a value twice is the same value. True when it stopped. */
    bool chordInput(quint32 universe, quint32 channel, uchar value);
    /** Whether @p channel is in its board's stop chord and the chord's other
     *  control is down now (an overlay leaves what a chord press is for). */
    bool chordPartnerHeld(quint32 universe, quint32 channel) const;
    /** Whether the chord's other control is physically down now, however
     *  long ago it was pressed: then neither key's own job acts (a trigger,
     *  Blackout, Blind, a page). chordPartnerHeld() (within kChordHoldMs)
     *  decides only whether the pair stops. */
    bool chordPartnerDown(quint32 universe, quint32 channel) const;
    /** Whether @p channel is one of its board's stop chord's two controls. */
    bool isChordKey(quint32 universe, quint32 channel) const;
    /** The chord's other control for @p channel; invalid when it is none. */
    quint32 chordPartnerOf(quint32 universe, quint32 channel) const;
    /** How long a chord key counts as held after its press: a hand makes the
     *  chord within a second or two; a release that was lost (a cable
     *  pulled, a dropped MIDI note-off) must not leave the other key a
     *  one-key stop for longer than that. The boards send no repeat while a
     *  key is held, so the press is the only sign of it. */
    static constexpr qint64 kChordHoldMs = 3000;
    /** After a chord stop, and after the hand leaves the chord, the board's
     *  GO releases nothing for this long (review B1: the P1-M's PLAY sits
     *  between STOP and RECORD). */
    static constexpr qint64 kChordReleaseMs = 500;
    /** Whether @p channel is the desk's STOP on a board whose stop is a
     *  chord (a bare press of it is refused, and says so). */
    bool chordGuardsStop(quint32 universe, quint32 channel) const;
    /** How @p universe's board stops, in its own words ("STOP + RECORD",
     *  "Shift + Scene 8"); "Shift + STOP" when its layout says nothing. */
    QString stopWords(quint32 universe) const;
    /** "APC mini: Scene 8 is in use -- learn STOP on another key ...": a STOP found on a board's Shift that could not move. */
    QString stopNeedsRelearning(quint32 universe, const SurfaceLayout &layout) const;
    /** Whether a patched board has a stop chord (its keys are heard even
     *  with no role set: the chord is always on). */
    bool chordBoardPatched() const;

    /*********************************************************************
     * What Show Review and the desk chip say of this computer
     *********************************************************************/
public:
    /** One line per role, whatever its state: "STOP: APC MINI · Note 82 ·
     *  reachable now", … (the desk chip's tooltip). */
    QStringList reviewLines() const;
    /** What somebody can do something about here (his ask 2026-12-23:
     *  "review should only report things actionable .. and a click takes
     *  you there"): a role that can't reach the program, console keys that
     *  do nothing and why. What works, what is off on purpose and what was
     *  never set are not listed. */
    struct ReviewIssue
    {
        bool warns = false;     //!< a role that is dead; else a note
        QString text;
        QString howToFix;
        QString jump;           //!< ShowReviewPanel::runJump(): "deskroles", "board"
        QVariantList data;      //!< "board": the board's identity
    };
    QList<ReviewIssue> reviewIssues() const;
    /** Whether console keys kept for @p identity are on a board's spare
     *  port ("X-Touch EXT", its MIDI sockets): an earlier build took it for a
     *  board of its own. Nothing presses them. False once the show gives the
     *  port a profile of its own (another board plugged into the sockets). */
    bool isSparePort(const QString &identity) const;
    /** Whether anything there needs looking at (a role not live). */
    bool reviewNeedsAttention() const;

    /*********************************************************************
     * A small file, to carry the record to another computer
     *********************************************************************/
public:
    bool exportTo(const QString &path, QString *error = nullptr) const;
    /** Replaces the record (false, and nothing changed, while locked or
     *  for a file that is not one). Version 2 (this build's) carries the
     *  console jobs too; a version 1 file imports the roles only and
     *  leaves this computer's console jobs as they are; a newer file
     *  imports what this version knows and importNote() says what not. */
    bool importFrom(const QString &path, QString *error = nullptr);
    /** What importing @p path would take from this computer, a line each
     *  ("GO: Play on APC MINI becomes Go on X-Touch"): the question before
     *  it. Empty when nothing set here would go, or the file can't be read
     *  (@p error). */
    QStringList importReplaces(const QString &path, QString *error = nullptr) const;
    /** What the last import skipped ("2 parts ... were skipped"); empty: nothing. */
    QString importNote() const { return m_importNote; }

private:
    /** A desk file as read, before any of it is this computer's. */
    struct DeskFile
    {
        int version = 0;
        Binding roles[RoleCount];
        QList<Job> jobs;
        int skipped = 0;
    };
    static bool readFile(const QString &path, DeskFile *out, QString *error);

    /*********************************************************************
     * Input
     *********************************************************************/
public:
    /** Desk roles count for "want input" (the eval's risk 4): connected
     *  while a role is set or a learn listens, outside the Control Map's
     *  own cycle, so the desk's STOP is heard in a show with no binding. */
    bool isInputConnected() const { return m_inputConnected; }

public slots:
    /** One input value (InputOutputMap::inputValueChanged), raw. */
    void handleInput(quint32 universe, quint32 channel, uchar value);
    /** Work out again where each role is (a patch, a device, a load). */
    void rebind();

signals:
    /** The record, or where it reaches the program, changed. */
    void changed();
    void learned(DeskRecord::Role role);
    void learnRefused(const QString &why);
    /** A learn ended with nothing learned: @p why says why (it ran out of
     *  time, a show loaded, the mode changed); empty for cancelLearn(). */
    void learnCancelled(const QString &why);
    /** STOP's first press heard: press it again. */
    void learnConfirming(DeskRecord::Role role);
    /** A role did its job ("ALL OFF", "GO Act 2 main"). */
    void fired(const QString &what);
    /** A press did nothing, and why ("GO: the Run tab has no cue list"). */
    void refused(const QString &why);
    /** What refused(@a why) asked for is done (the stop made, or let go of):
     *  its words need not stand any longer. */
    void answered(const QString &why);
    /** A line for the footer that is neither a refusal nor a firing (how a
     *  stop on a chord board is let go). */
    void said(const QString &what);
    void grandMasterWaitingChanged(bool waiting);
    /** The Run tab's list changed: what GO plays now. */
    void goTargetChanged(const QString &text);
    /** Roles moved to a new board because the one holding them is gone
     *  (cutOverText()); canUndoCutOver() is true. */
    void cutOver(const QString &text);

private:
    void load();
    void save() const;
    bool changeAllowed();
    void updateConnections();
    void applyStatic();
    qint64 now() const { return m_clock ? m_clock() : m_elapsed.elapsed(); }
    void learnHeard(quint32 universe, quint32 channel, uchar value);
    void finishLearn(quint32 universe, quint32 channel, uchar value);
    void refuseLearn(quint64 k, const QString &why);
    /** End a learn with nothing learned; @p why for learnCancelled(). */
    void endLearn(const QString &why);
    /** Whether @p universe / @p channel holds the show's emergency stop. */
    bool isShowStop(quint32 universe, quint32 channel) const;
    /** The Grand Master left unused on a button (rebind()): said once per control. */
    QString m_gmRefusedNoted;
    bool isFaderOnProfile(quint32 universe, quint32 channel, bool *known) const;
    QString controlName(quint32 universe, quint32 channel) const;
    void stopPressed(quint64 k, uchar value);
    /** refused(@p why), whose words are about making a stop (or, with
     *  @p release, about letting go of one): answered() once that is done,
     *  whoever does it -- this board, another, the keyboard, a phone. */
    void refusedOverStop(const QString &why, bool release = false);
    /** answered() for each of @p said, now empty. */
    void answerAll(QStringList &said);
    QStringList m_stopSaid;             ///< refusedOverStop()'s, until a stop
    QStringList m_releaseSaid;          ///< and until the stop is let go of
    void goPressed(bool back, bool toStart = false);
    /** A hazard role's control: Hold down / up, Arm, Kill. */
    void hazardInput(Role role, quint64 k, quint32 universe, quint32 channel, uchar value);
    /** Hazard roles live at the last rebind(): one lost disarms them. */
    void checkHazardRolesLost();
    void grandMaster(uchar value);
    void notifyGrandMasterWaiting();
    /** The Grand Master's fader is a motor fader (its surface type says
     *  Motorised: the FaderPort 2's): send it where the master is now, so it
     *  drives there (FaderPickup's rule for a Motorised master). Nothing for
     *  any other fader, or while the fader itself is moving the master. */
    /** @p parks: a load, a replug, a wake, the board's feedback paired
     *  just after its plug-in, or a hand letting go -- on a board with a
     *  touch sensor the hand's next value may pick up from where the motor
     *  put the fader (GrandMasterPickup::motorAt()). Never on a plain
     *  follow of the master (a fade, the footer). */
    void sendGrandMasterToMotor(bool parks = false);
    /** The hand let go of a motor fader (@p touchOff: its touch sensor
     *  let go; else its last move settled): the motor is sent where the
     *  master is, so it stays there instead of driving back to the last
     *  position it was sent. A settle never sends the fader its own last
     *  value back (the iCON P1-M, bench 5414: the echo of a value the hand
     *  had already left pulled the fader back a few steps). */
    void handReleased(bool touchOff = true);
    /** The settle timer ran out: handReleased(false), but only after every
     *  fader value already queued for this thread is read (@p gen: the
     *  hand's move it was started for; a later move starts its own). A
     *  busy GUI thread may run an overdue timer before the input that
     *  came meanwhile. */
    void handSettled(quint64 gen);
    /** The board's Shift lamp lit while Shift is held (@p down), where the
     *  profile gives that key a lamp: the FaderPort 2 lights nothing of its
     *  own (the bench, build 5368: "shift never lights"). */
    void lampShift(quint32 universe, quint32 channel, bool down);
    /** @p universe's Shift lamp dark, if the desk lit it. */
    void shiftLampOff(quint32 universe);
    /** The universes whose Shift lamp the desk lit and has not put out. */
    QSet<quint32> m_shiftLit;
    SurfaceLayout layoutOf(quint32 universe) const;
    /** The guarded chord in the board's own words ("Pad 1 + Pad 8"), for a
     *  layout that names it (guardWords): its words while @p channel is the
     *  control it seeds for @p role ("stop" or "go"), else Shift's and
     *  @p channel's names; empty for a board without guardWords. */
    QString guardedWords(quint32 universe, quint32 channel, const QString &role) const;
    /** The Grand Master is on a touch strip that jumps to the finger (touchPicksUp()). */
    bool touchStripGrandMaster() const;
    /** A port opened, closed or moved (@p universe, or any): rebind(), and
     *  the Grand Master waits out its dump if it was its port (Q316). */
    void portChanged(quint32 universe, bool anyComesOnline = false);
    /** seedDefaults() with cut-over for the board on @p cutOverOn (or every
     *  board when @p cutOverAll): a board comes online at a patch, a
     *  reconnect, a load or the app's start, never at any other change. */
    bool seedFor(quint32 cutOverOn, bool cutOverAll);
    QStringList deferredRoles() const;
    /** A learn listens (or no longer): the show's listeners hear no press meanwhile. */
    void setLearning(bool on);
    void endSwallow(quint64 k);
    /** @p universe's device went away or came back: what it held lets go. */
    void forgetHeld(quint32 universe);
    void forgetPatchUndo();
    /** The plugin's and the device's names of the board there, here or not. */
    void deviceOn(quint32 universe, QString *plugin, QString *device) const;
    /** What is kept for the device @p from is @p to's: one board under two names. */
    void moveIdentity(const QString &from, const QString &to);
    /** Lines of every input plugin with @p identity: (plugin, line). */
    QList<QPair<QLCIOPlugin *, quint32>> linesOf(const QString &identity) const;

private:
    Doc *m_doc;
    Binding m_bindings[RoleCount];
    /** Where each role is live now (rebind()). */
    quint32 m_universes[RoleCount];
    /** Where each role was last live (kept while its device is away). */
    quint32 m_lastUniverses[RoleCount];
    /** What each role's state() was at the last rebind(). */
    State m_lastState[RoleCount];
    /** Whether each role was on a passthrough universe at the last rebind(). */
    bool m_lastPassthrough[RoleCount];
    /** Whether each hazard role was live at the last rebind(). */
    bool m_hazardWasLive[RoleCount] = {};
    bool m_inputConnected = false;
    bool m_unlocked = false;

    // Learning
    bool m_learning = false;
    /** The Hold: held at least this long when learned, and let go of
     *  within kHoldReleaseMs (second review, 9) */
    static constexpr qint64 kHoldLearnMs = 800;
    static constexpr int kHoldReleaseMs = 5000;
    QTimer *m_holdLearnTimer = nullptr;
    Role m_learnRole = Stop;
    int m_confirmMs = 3000;
    quint64 m_pendingKey = ~quint64(0);
    uchar m_pendingValue = 0;
    bool m_pendingReleased = false;
    int m_pendingPresses = 0;
    QElapsedTimer m_pendingAt;
    /** Controls refused in this learn: never taken by it after. */
    QSet<quint64> m_learnRefused;
    int m_learnTimeoutMs = 30000;
    QTimer *m_learnTimer = nullptr;
    /** Faders: the distinct values a control sent while learning. */
    QHash<quint64, QSet<int>> m_faderSeen;
    /** The press that taught a role, swallowed until its release (or, its
     *  release lost, a second value or a second of quiet). */
    QSet<quint64> m_swallow;
    QHash<quint64, qint64> m_swallowAt;
    QSet<quint64> m_swallowSeen;

    // STOP: a held press resends; ALL OFF again only once a second.
    struct StopHold
    {
        bool released = true;
        QElapsedTimer lastFired;
    };
    QHash<quint64, StopHold> m_stopHold;
    QSet<quint64> m_down;

    // The Grand Master
    GrandMasterPickup m_gmPickup;
    bool m_gmWasWaiting = false;
    /** grandMaster() is setting the master from the fader: not sent back */
    bool m_gmFromFader = false;
    /** A hand is on the motor fader (its touch sensor): nothing is sent to it. */
    bool m_gmTouched = false;
    /** The fader moved the master (or tried to) since the motor was last sent. */
    bool m_gmMoved = false;
    /** The fader's last value (0..255; -1: none since it was bound) and a
     *  count of its values, so a settle knows a later move came. */
    int m_gmHandValue = -1;
    quint64 m_gmHandGen = 0;
    /** A motor send held back while the hand was on it: sent at its release. */
    bool m_gmPending = false;
    qint64 m_gmTouchSeenAt = 0;
    int m_gmTouchExpiryMs = 10000;
    QTimer *m_gmTouchWatch = nullptr;
    /** @p channel of @p universe is the touch of the fader the Grand Master is on. */
    bool isGmTouch(quint32 universe, quint32 channel) const;
    /** The fader the Grand Master is on has a touch sensor. */
    bool grandMasterHasTouch() const;
    void watchGrandMasterTouch();
    int m_gmSettleMs = 150;
    qint64 m_gmRefusedNoteAt = -100000;   ///< when the board log last said a move was not taken
    qint64 m_wrongModeSaidAt = -100000;   ///< when a board last said it is in another mode
    static constexpr int kWrongModeAgainMs = 15000;
    qint64 m_elsewhereSaidAt = -100000;   ///< when a board's own STOP/GM last said it is another's
    /** A board's own STOP key or Grand Master fader (its layout's default)
     *  touched while that role is another device's on this computer: said,
     *  never silent. True when it was said. */
    bool sayRoleElsewhere(quint32 universe, quint32 channel, uchar value, quint64 k);
    /** A channel @p lay's board sends only in another mode of its own (the
     *  X-Touch One in its MIDI mode): said, with how to put it right, at
     *  most every kWrongModeAgainMs. */
    bool sayWrongMode(quint32 universe, quint32 channel, const SurfaceLayout &lay);
    /** Q397 A: the board's printed STOP pressed alone (Shift not held, the
     *  chord's other key not held): the running cue lists released, as the
     *  Run tab's Stop (their fade out), never the emergency stop. Says so in
     *  the footer; with nothing running, in Operate the chord's words (not
     *  @p elsewhere), in Design nothing. True when it said something. */
    bool bareStop(quint32 universe, quint32 channel, bool chord, bool elsewhere = false);
    /** Every running Show Tree cue list stopped as the Run tab's Stop; how many. */
    int releaseCueLists();
    /** How many Stops of the last releaseCueLists() the double-GO guard held. */
    int m_releaseHeld = 0;
    /** A bare STOP's value is a replugged board's dump (ControlMap::isTriggerDump(),
     *  GO's strict rule: a release, then a press); a release arms the next press. */
    bool bareStopIsDump(quint32 universe, quint32 channel, uchar value);
    QTimer *m_gmSettle = nullptr;
    int m_motorAgainMs = 1200;
    QTimer *m_motorAgain = nullptr;
    /** The motor sent the master once more, m_motorAgainMs after a re-arm. */
    void sendMotorAgainLater();
    /** The universes whose board has its Shift key held. */
    QSet<quint32> m_shiftDown;
    /** controlKey()s of the stop chord's controls held now, and when each
     *  was pressed (now()): a key counts as held for kChordHoldMs at most. */
    QHash<quint64, qint64> m_chordDown;
    /** Per universe: when its chord last stopped, and when a chord key was
     *  last let go (now()). */
    QHash<quint32, qint64> m_chordStopAt;
    QHash<quint32, qint64> m_chordUpAt;
    /** A hand is on @p universe's stop chord, or just left it (kChordReleaseMs). */
    bool chordHandOn(quint32 universe) const;
    /** The live Grand Master's identity|universe|channel, last rebind(). */
    QString m_gmLiveKey;
    QElapsedTimer m_elapsed;
    std::function<qint64()> m_clock;

    // Cut-over (seedFor())
    struct CutOver
    {
        QString text;
        QString newIdentity;
        QList<Role> roles;
        QList<Binding> was;
    };
    CutOver m_cut;
    /** What seedFor() bound this session, per role (releaseSeeded() lets go only of these). */
    QHash<int, Binding> m_seededBinding;
    /** What a seeded role replaced (a cut-over), per role: handed back on release. */
    QHash<int, Binding> m_seededWas;
    /** A claim under the top one of a role: the seeded binding of a board
     *  whose role a later board cut over, and what it had replaced. */
    struct Claim
    {
        Binding seeded;
        Binding was;
    };
    /** Per role, the claims under the top (m_seededBinding/m_seededWas), the
     *  one directly under it last: undone in any order, a role goes back to
     *  the nearest board still set up, never to one that was undone. */
    QHash<int, QList<Claim>> m_below;
    /** "new identity|old identity": a cut-over undone, not done again this session. */
    QSet<QString> m_cutRefused;
    /** Boards that took roles while the desk was locked: their Undo needs no
     *  PIN either (nothing the PIN guards is given away). */
    QSet<QString> m_seededLocked;
    QString m_cutAnnounced;

    // Console jobs (Q431)
    QList<Job> m_jobs;
    QHash<quint64, QString> m_liveJobs;
    /** seedFor()'s console jobs of one board from its type's roles. */
    bool seedJobsFor(quint32 universe, const QString &identity, const QList<SurfaceLayout::Role> &console,
                     QStringList *seededJobs);
    int jobIndex(const QString &identity, quint32 channel) const;
    struct MoveUndo
    {
        bool valid = false;
        QList<Job> added;       //!< only the Move's own entries: Undo takes these off
        QList<ControlMap::Binding> show;
    };
    /** Jobs said in the Board Log as disarmed here (identity|channel|why). */
    QSet<QString> m_disarmedNoted;
    MoveUndo m_moveUndo;
    QString m_importNote;
    TakenProvider m_takenProvider;
    /** Its board is here, set to Busking (rebind()). */
    bool m_busking[RoleCount];
    /** A show loads: a board's console keys wait for it all (showReady()). */
    bool m_holdJobSeeding = false;
    /** Jobs seeded before any show was ready (the app's start), to check
     *  against the first one that is. */
    QList<Job> m_justSeeded;
    /** A show has been ready since the app started (showReady()). */
    bool m_showWasReady = false;
    /** The app's start: no console job is live until the first show is
     *  ready, or the app says there is none to load (holdAtStart()). */
    bool m_holdLive = false;
    /** identity|channel -> the show's listener: a job seeded before the show
     *  was ready, left off for this show (it comes back in one where the
     *  key is free). Forgotten with the show. */
    QHash<QString, QString> m_showTaken;

    // Patch It
    quint32 m_patchedUniverse = 0xFFFFFFFF;
    bool m_patchAddedUniverse = false;
    QString m_patchedDevice;
};

/** @} */

#endif
