/*
  Q Light Controller Plus
  outputrulekeeper.h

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

#ifndef OUTPUTRULEKEEPER_H
#define OUTPUTRULEKEEPER_H

#include <QObject>
#include <QElapsedTimer>
#include <atomic>
#include <QByteArray>
#include <QList>
#include <QHash>
#include <QMap>
#include <QPair>
#include <QStringList>
#include <QMutex>
#include <QVector>
#include <QSet>
#include <memory>
#include <vector>
#include <functional>

#include "fixture.h"
#include "doc.h"
#include "outputlayer.h"
#include "genericfader.h"
#include "qlcengine_export.h"

class HazardSentToday;
class QXmlStreamReader;
class QXmlStreamWriter;

#define KXMLQLCOutputRuleSettings QStringLiteral("OutputRuleSettings")

/** @addtogroup engine Engine
 * @{
 */

/**
 * Keeps each universe's output-rule bits (Universe::setOutputRules()) in
 * step with the fixtures' Fixture::OutputRules: power relays and house,
 * work, hall and backstage-blue circuits that Blackout and the Grand Master
 * must not kill, and relays that switch rather than fade. Rebuilt when
 * fixtures are added, removed, changed (patched, moved, unpatched, their
 * rules edited) and when universes come and go -- so a fixture's bits
 * leave its old address with it.
 *
 * Which channels each rule covers:
 *  - ExemptGrandMaster, ExemptBlackout: every channel of the fixture. In
 *    the usual Intensity GM mode only intensity channels are scaled anyway,
 *    so this is the same; in All-channels mode an exempt fixture is exempt,
 *    not half-exempt. Blackout already keeps non-intensity channels, so for
 *    it the difference is the intensity ones holding their live level.
 *  - Switch, OnAtOpen: the fixture's intensity channels (all of them when
 *    it has none -- a relay pack defined some other way). Snapping a pan or
 *    colour channel to 0/255, or driving it to full, would make no sense.
 *
 *  - ShowOnly: every channel. The rules below.
 *
 * Show only: the rules. One mechanism, the stamp, and the live session.
 * Every operator action takes a stamp (GenericFader::stampEpoch(): a
 * number that only grows); a live session starts at a stamp of its own
 * (GenericFader::liveEpoch()); each Show-only channel keeps the stamp it
 * was made Show only at.
 *
 *  S0. The frame. In Operate, every frame, each Show-only channel is built
 *      from scratch (Universe::processFaders()): it starts at its safe
 *      value, and only the writers that count NOW are applied, HTP and LTP
 *      among themselves. A writer counts on a channel while its stamp is
 *      of the current session and later than the channel's own (a fixture
 *      patched or moved onto it, the rule given). A writer that does not
 *      count contributes nothing -- nothing is undone to what was there.
 *      With none, the channel is at its safe value: a cue letting go cuts
 *      it, whatever its channel group (board Q246). A writer that does not
 *      count writes nothing there at all, not even for a moment, and sets
 *      no flag (past the Grand Master): every write entry point drops it.
 *      A safe value goes out as it is, through the channel's modifier,
 *      never scaled by the Grand Master -- held or live alike.
 *      Every send. Every byte that leaves for a Show-only channel comes
 *      from this one builder (Universe::buildShowOnly()): the frame's own
 *      send; a send between two frames (Blackout on or off, Blind on or
 *      off, the emergency stop, a maintenance send, a plugin's own
 *      dumpOutput()) -- taken under the frame lock, never a copy of the
 *      stored values: safe when held or under Blackout, else what the last
 *      frame built there. A fade starting on one starts from that build.
 *      Blind freezes the other channels at the frame from before it (as
 *      stock QLC+ does) but sends one frame on entering it with the
 *      Show-only channels at safe -- what the rig keeps through Blind; All
 *      Off, Blackout and the emergency stop always send, Blind or not.
 *  S1. Outside Operate, and in Blind, every frame sent has a Show-only
 *      channel at its safe value (safeValue(): dark, closed, through the
 *      channel's modifier). Blackout always wins, Ignore Blackout or not.
 *  S2. A live session starts at each switch to Operate, at All Off, when a
 *      show is loaded or cleared, and when Blind ends in Operate (a GO in
 *      Blind is checked on screen: GO again after Blind to fire it).
 *      Input passthrough never reaches a Show-only channel.
 *  S3. Stamps. Every stamp is taken from GenericFader::stampEpoch(): a new
 *      one for a person's action, an automatic writer's own inside its
 *      GenericFader::StampScope.
 *      - A function is stamped by its sources (Function::showStamp()): one
 *        added (or renewed: a GO on a list already playing) is the show,
 *        unless it is a preview, an editor's Test or the Workbench (Play
 *        Live too: a preview). One started by another function takes that
 *        one's stamp -- only while that one is the show and worked out in
 *        this session, so the order the functions are refreshed in never
 *        matters -- and keeps it for the session: a cue a Script launched
 *        still drives after the Script ends. One with no source left (it
 *        is stopping) is held, fade-out and all. A fader reads its
 *        function's stamp every frame: a new session holds it at once,
 *        before any gate is worked out again.
 *      - A Show-only fixture moved (by any number of channels) or re-moded
 *        takes a fresh stamp on all its channels; on a channel it shares
 *        with another fixture Show only wins (no On when not in use, no
 *        Ignore Blackout there).
 *      - A function started by another from outside the MasterTimer's
 *        scope takes its parent's stamp, never a fresh one; the effect
 *        runner's writes on a Show-only channel carry their scene's stamp
 *        and meet the channel's mark as any writer's.
 *      - A Park, Mark or cue stack is stamped when set, started or stepped
 *        by hand; a Park or Mark loaded with the show (or a parked fixture
 *        patched later) is stamped by nothing.
 *      - A Simple Desk channel, a VC slider, XY pad or audio DMX bar when
 *        it is really moved (a changed value from a hand or an input --
 *        never an echo, a feedback re-sync, a rebuild, a mode trip, a load
 *        or a page change: a position set by code is no move); the stamp
 *        is the control's, so a fader rebuilt from a control left up is as
 *        old as the control. A playback slider that starts its function
 *        again (after a stop) is as old as its last move. A VC button's
 *        flash is a hand: its flash fader takes the press's stamp.
 *      - An automatic widget (VC audio triggers, a VC Clock) is the show
 *        only from the stamp the operator armed it with, in Operate: by
 *        switching it on, touching it, or working it by a key, an input or
 *        the web (Function::armAutoSource()); never by its own first
 *        start. Everything it drives -- its functions, its DMX bars, and a
 *        VC button, slider or cue list one of its bars works -- takes that
 *        stamp, never a hand's or a GO's (no GO is noted).
 *      - Timecode: a Show, or a section's linked cue list, that external
 *        timecode starts takes the stamp the Show's timecode link was
 *        armed with (Follow switched on in Operate: Show::timecodeArmEpoch());
 *        a Show Tree cue list's timecode GOs, the stamp its Follow
 *        timecode was switched on (or touched) with in Operate
 *        (ShowTreeController::listTimecodeArm()). Loaded on with the show,
 *        or switched on in Design, it is not armed.
 *      - A last look never holds a Show-only channel. Previews, editors'
 *        Tests, Locate, focus and fixture tests are never stamped;
 *        Identify and Reset are refused for a Show-only fixture and for
 *        any fixture sharing its addresses.
 *
 * The emergency stop (All Off, emergencyStop()):
 *  E1. Every Show-only channel goes to its safe value at once: no fade and
 *      no waiting on the function list before the cut (cut first, then
 *      the functions) -- but a pan or tilt (coarse or fine:
 *      FixtureRest::holdsPosition()) stays at what went out there last, in
 *      every frame, so no head moves (Q326; Universe::holdShowOnlyPositions()).
 *      The next write there that counts (E3) drives it again. Every function is stopped, queued ones too -- on
 *      the main thread, queued there when the stop came from another.
 *      From the cut on, nothing stamped before it counts (S0), stopped
 *      yet or not: a frame processed in the gap adds nothing.
 *  E2. It starts a new live session, exactly as the switch to Operate, a
 *      show loaded and a show cleared do.
 *  E3. A writer is stamped again only by an operator action after it: a GO
 *      or claim (for what it starts, and their children through the
 *      root's gate), a hand control really moved, an automatic widget
 *      re-armed in Operate, the timecode link re-armed.
 *  E4. There is no release: a GO on list B makes B's writers current and
 *      nothing else -- list A's fade-out, a stored level, a definition
 *      default, a last look, an armed trigger, schedule or timecode link, a
 *      rebuilt fader from before the stop all stay held.
 *  E5. A function stopped by it is held for the rest of its fade-out (S3:
 *      no source, held).
 *  E6. A Show-only channel's "nothing drives it" value is its safe value
 *      (Universe::setChannelDefaultValue(), Universe::reset()), so no
 *      definition default can come back.
 *  E7. The cut happens on the calling thread, at once; only the footer is
 *      told later. The Simple Desk and every VC Level slider let go of what
 *      they hold, on any channel, Show only or not, that was not moved
 *      since the stop; it stays out until moved.
 *  E8. Once the functions are stopped, every fixture is put at rest, as
 *      Stop all does, through the same code (FixtureRest::restAfterStop()):
 *      a fogger, a hazer or a WLED effect not marked Show only stops too
 *      ("Everything is off"; UX-70). On the main thread, never waiting for
 *      the MasterTimer.
 *  E9. A focus tool lighting the rig through its own layer (Quick focus,
 *      Venue focus, Focus this cue / the pad's walk) ends with it
 *      (ProgrammerController::emergencyStopStruck(), on the main thread):
 *      what it had not saved is put back, as leaving it unsaved does. The
 *      pad goes Stopped first, whatever route the stop came by
 *      (PadRun::stopStruck()). The follow spot (FollowSpotMover) is not
 *      stopped: it holds a position only, and its light came from the cue
 *      the stop has stopped.
 *
 * When OnAtOpen fixtures come on is the show's setting (saved with it,
 * Settings ▸ Output): when you switch to Operate (the default, the safer
 * one) or as soon as the show is open. Blackout-exempt fixtures also hold
 * through Blind (defaultBlindHoldsExempt(); board Q44).
 */
class QLC_ENGINE_EXPORT OutputRuleKeeper final : public QObject
{
    Q_OBJECT

public:
    /** When OnAtOpen fixtures go to full when nothing sets them */
    enum OnAtOpenWhen
    {
        /** From the first switch to Operate on, until another show is opened
         *  (going back to Design does not drop the house lights) */
        OnAtOperate = 0,
        /** As soon as the show is open (the rig-network gate protects) */
        OnAtShowOpen
    };
    Q_ENUM(OnAtOpenWhen)

    /** A new show's (board Q45: Operate, the safer choice) */
    /* Functions, not static data: a dllimport-ed constexpr data member odr-used
       outside the engine DLL fails to link with MinGW (Windows CI). */
    static constexpr OnAtOpenWhen defaultOnAtOpenWhen() { return OnAtOperate; }
    /** Board Q44: Blackout-exempt fixtures hold through Blind */
    static constexpr bool defaultBlindHoldsExempt() { return true; }

    explicit OutputRuleKeeper(Doc *doc);
    ~OutputRuleKeeper() override;

    /** Rebuild every universe's rule bits now (normally done for you,
     *  coalesced) */
    void rebuild();

    OnAtOpenWhen onAtOpenWhen() const { return m_onAtOpenWhen; }
    /** The show's setting: marks the show modified */
    void setOnAtOpenWhen(OnAtOpenWhen when);

    /** Saved only when it differs from a new show's */
    void saveXML(QXmlStreamWriter *doc) const;
    void loadXML(QXmlStreamReader &root);
    /** The show's file broke off before this was read to its end
     *  (Doc::loadXML()): who spots its hazards, and how long they may run,
     *  isn't known. Every hazard has nobody on its list, and never fires
     *  until its spotters are set again -- never the Board operator alone,
     *  which is what a hazard with no list means in a whole file. Again when
     *  a venue brings hazards of its own (App): for those alone. */
    void spottersNotRead();
    /** Whether the show open now broke off there (spottersNotRead()) */
    bool spottersLost() const { return m_spottersLost; }
    /** What to say of it, empty for a show with no hazards */
    QString spottersLostText() const;
    /** True when OnAtOpen fixtures are being held at full right now */
    bool onAtOpenArmed() const;

    bool blindHoldsExempt() const { return m_blindHoldsExempt; }
    /** For this session (tests; the default is defaultBlindHoldsExempt()) */
    void setBlindHoldsExempt(bool hold);

    /** The rule bits of one universe (Universe::ChannelType), UNIVERSE_SIZE
     *  bytes -- what rebuild() hands it */
    QByteArray bitsFor(quint32 universe) const;

    /** How many full rebuilds have run (tests) */
    int rebuildCount() const { return m_rebuilds; }
    /** How many fixtures have any rule (for tests and the UI) */
    int ruleFixtureCount() const { return m_count; }

    /** The Show-only fixtures (patched or not), in the show's order */
    QList<quint32> showOnlyFixtures() const { return m_showOnly; }
    /** Why the Show-only fixtures are held right now: Design, Blind --
     *  empty when nothing holds them (Operate, or there are none). In
     *  Operate the previews are still kept off them; that is not a hold
     *  of the show and says nothing here. */
    enum HeldBy { NotHeld = 0, HeldByDesign, HeldByBlind, HeldByEmergencyStop };
    HeldBy showOnlyHeldBy() const;
    /** "Lasers held: Design", "3 Show-only fixtures held: Blind" -- empty
     *  when not held. For the footer chip and the phone. */
    QString showOnlyHeldText() const;

    /** The emergency stop (ShowControl::AllOff): rules E1-E7. Safe from
     *  any thread (an OSC or MSC plugin's). */
    void emergencyStop();
    /** What the footer says: true from the emergency stop until the first
     *  GO after it (noteGo()), a switch of mode or another show. It holds
     *  nothing itself -- the rules do (E4: no release). */
    bool emergencyStopped() const;

    /** Everything is being stopped (the emergency stop, FixtureRest::
     *  stopAll()): a timeline this ends takes no look to hold. Counted, so
     *  a run tells a stop during it from one before. Any thread. */
    void noteStopAll();
    quint32 stopAllCount() const;
    /** The fixtures a stop holds where they are (holdStageMachinery()).
     *  Any thread. */
    QSet<quint32> stageMachineryHeldIds() const;
    /** A GO was carried out (ShowControl, a VC cue list, the Show tab).
     *  The first one after a stop lets the stage machinery it held go
     *  (holdStageMachinery()); an automatic GO (a StampScope) does not. */
    void noteGo();

    /** The show's lists the Run plays, read again (main thread; ShowControl
     *  calls it before each Run action): each with the list whose stamp
     *  (Chaser::runStamped()) its steps go by -- itself, or for a cue's
     *  sub-cues the list of that cue. Only their steps fire a hazard. */
    void refreshRunLists();

    /** Stage machinery stopped where it is (FixtureRest::freezesOnStop():
     *  a curtain, mid-move or at rest). Stop ALL, Fade and stop and the
     *  emergency stop call it before anything stops: every channel of each
     *  such fixture is held at what it has now, over everything that plays
     *  (Universe::Park, Override), so neither the cue letting go, its fade
     *  out, putting the rig at rest, a list stopped later nor a timer moves
     *  it. A Show-only one is held the way its pan and tilt would be
     *  (Universe::holdShowOnlyPositions()). Held until the operator's next
     *  GO (noteGo()) or releaseStageMachinery(). Safe from any thread (an
     *  OSC or MSC emergency stop): the fixtures are read on the main thread
     *  when the rig changes, the levels from the universes now. */
    void holdStageMachinery();
    /** Let go of what holdStageMachinery() holds: the channels keep the
     *  value they have (LTP) until something drives them. Any thread. */
    void releaseStageMachinery();
    bool stageMachineryHeld() const;
    /** "Curtain stopped at 40% — GO to carry on" (how far open, as the
     *  plot draws it: Scenery::poseFromValues()); "2 curtains stopped —
     *  GO to carry on"; empty when nothing is held. For the footer. */
    QString stageMachineryHeldText() const;

    /** Q350: Design, the Show Tree preview on stage (a cue picked while
     *  editing): stage machinery (FixtureRest::freezesOnStop(), the same
     *  predicate as a stop) stays where it physically is -- every channel
     *  of each such fixture held at what it has now, over everything that
     *  plays, the preview's own scenes too -- while the plot and the Rig
     *  Overview draw where the cue in edit puts it (@p drawn: fixture ->
     *  its channels' values; ShowTreeController works them out). The first
     *  call takes the levels; the next picks only change @p drawn. A Show-
     *  only one is held by Design already and is left to that. Main
     *  thread; stageMachineryChanged() when anything changed. */
    void holdMachineryForEdit(const QHash<quint32, QByteArray> &drawn);
    /** The preview let go of the stage (a GO took it, Operate, the preview
     *  stopped): each curtain travels from where it was held to what plays
     *  under it over @p glideMs (the cue's fade: a motor is never told to
     *  jump), else keeps the value it has (LTP). @p keepDrawn: nothing plays
     *  for real, so the plot goes on drawing each where the cue in edit had
     *  it, until it moves for real. Main thread. */
    void releaseMachineryForEdit(uint glideMs = 0, bool keepDrawn = false);
    bool machineryHeldForEdit() const;
    /** True while fixture @p fixtureId is held for editing; @p drawn (when
     *  given) where the cue in edit puts it -- empty when that cue (and the
     *  ones before it) never drives it: drawn where it is. So is one a
     *  preview or an editor would have moved (Universe::previewedValue()),
     *  and one releaseMachineryForEdit() keeps drawn. Main thread. */
    bool heldForEdit(quint32 fixtureId, QByteArray *drawn = nullptr) const;

    /****************************************************************
     * The Simple Desk: over everything but safety (Universe::Desk)
     ****************************************************************/
    /** What the Simple Desk holds now: absolute address -> value. Said by
     *  the desk at every change, whole. It is laid on the output by the
     *  desk's own fader; here it is for
     *  - a curtain (any machinery): where a stop, an edit pick or a Back
     *    holds it follows the hand, so letting go of the desk leaves it
     *    there; while editing it is drawn where the hand has it, not where
     *    the cue in edit would put it (heldForEdit());
     *  - a hazard: a channel of it held (only ever at 0: hazardAt()) turns
     *    the whole unit off, and it stays off, once let go too, until the
     *    next GO that fires it.
     *  @p repatched: the fixtures changed under it. Main thread. */
    void setDeskLevels(const QMap<uint, uchar> &levels, bool repatched = false);
    QMap<uint, uchar> deskLevels() const { return m_deskLevels; }
    /** True while the desk holds a channel of curtain (machine) @p fixtureId */
    bool deskMovesMachine(quint32 fixtureId) const;
    /** What the desk holds of curtain (machine) @p fixtureId: channel ->
     *  value. Any thread. */
    QMap<quint32, uchar> deskMachineLevels(quint32 fixtureId) const;
    /** The hazard absolute address @p abs belongs to, else
     *  Fixture::invalidId(): the desk never takes it above 0, armed or
     *  not. Any thread. */
    quint32 hazardAt(quint32 abs) const;
    /** Why the desk doesn't raise hazard @p fixtureId, and what does fire it */
    QString hazardDeskReason(quint32 fixtureId) const;

    /* A hazard worked by hand, on the Simple Desk's own faders (owner,
     * 2026-12-23: to test its DMX). Only in Rehearsal, only while every
     * spotter on its list has armed it (Running) or holds it (Burst), never
     * parked, in Blind, in a Rehearse run or locked out. Its fire layer is
     * its own, each gate read on the output's thread: a disarm, a Kill, a
     * hold let go of, a Burst's limit and the lockout close it at once.
     * What closed it takes the levels away for good: arming or holding
     * again finds nothing to let out. While the hand has it, its cue does
     * not; let go of, it stays off until a later GO fires it. */
    /** Whether the hand may raise hazard @p fixtureId now; @p why: what
     *  stops it, when not. Main thread. */
    bool handMayRaise(quint32 fixtureId, QString *why = nullptr) const;
    /** One channel of a hazard set by hand (absolute address); the unit's
     *  others stay as they went out. False, nothing changed, when it may
     *  not. Main thread. */
    bool setHandLevel(quint32 abs, uchar value, QString *why = nullptr);
    /** The hand lets go of hazard @p fixtureId (all of it): off */
    void releaseHand(quint32 fixtureId);
    /** What the hand holds on hazards: absolute address -> value. Any thread. */
    QMap<uint, uchar> handLevels() const;

    /** Q350 (Fixture::OneShotBehaviour): a Back from a run. Each one-shot
     *  (a kabuki, a dropping scrim) is held where it is -- dropped stays
     *  dropped -- until the next GO, so going back never fires it again.
     *  Called by Chaser::setAction() for every Back (any route), before
     *  the Back is stored; the Back's own GO after it lets nothing go.
     *  Main thread. */
    void noteBack();
    bool oneShotsHeldForBack() const;

    /*********************************************************************
     * Hazards and arming (board Q351, Q352 A, Q353 A)
     *********************************************************************/
    /** Every patched hazard (FixtureRest::isHazard(): fog, haze, flame,
     *  CO2, confetti, a 3R+ laser), in the show's order.
     *
     *  The rule (board Q352 A / Q353 A, second review): the only thing that
     *  ever puts a value other than safe on a hazard's channel is the value
     *  the cue a run stepped to sets for it, while that step is current.
     *  Three layers sit on top of everything (Park priority, on top of every
     *  Park): one holds every hazard channel at 0, always; over it a fire
     *  layer per kind lays the current step's own values -- read from the
     *  cue (ShowTreeController::cueLevels(), tracking and includes in) or
     *  the step's scene, never from what plays underneath -- and writes
     *  only while its gate is open (FaderGate): the Hold down (Burst) or
     *  the arming on (Running), and the grant still the current step's.
     *  So the Simple Desk, Edit Live, the Virtual Console, the web, input
     *  passthrough, override hits, Focus, the programmer, a fixture on the
     *  same address or a stray function never reach a hazard, armed or not;
     *  a cue that sets it to 0 puts it at 0.
     *
     *  At every step a list reaches -- a GO, Back, a jump, a timecode or
     *  audio step, an auto-follow, a sub-cue, a VC cue list, a chaser's own
     *  step -- what it granted before is closed at once (on the thread the
     *  step comes on) and the new step is granted on the main thread: a
     *  Burst if the Hold was down as it was reached, a Running hazard if
     *  armed then; never in Blind.
     *
     *  A Burst's Hold counts only after its standby call (board Q402 A):
     *  when the cue GO (or Sub GO) runs next fires a Burst hazard, that
     *  hazard is called (hazardCallText()); a Hold already down then does
     *  not count (REFUSED) until it is let go and pressed again -- a hold
     *  taped down never fires anything. From the GO there is no time
     *  limit: it fires while held for as long as the cue that fires it is
     *  live, tracking on through the cues after it, and letting go cuts
     *  it at once. Let go mid-cue, it stays cut for the rest of that span
     *  unless the cue says "Spotter may resume" (ShowTree::Cue::
     *  spotterResume), when a fresh press fires it again. The span ends
     *  with the cue's output (a step that no longer sets it, a stop, the
     *  emergency stop); the next call starts it all again. Each hazard
     *  keeps its own call state (HoldState).
     *
     *  Spotters (board Q403 A, generalised by the hazard workflow H1,
     *  Q408/Q409): each hazard has a list of spotters and answers only to
     *  ALL of their holds -- the Board operator's is this computer's
     *  Hazard hold, anyone else's is held from their phone
     *  (setSpotterHeld()). Every rule above holds per hold: the call is
     *  answered only when each of them has pressed after it (one down
     *  before it is REFUSED until they let go and press again), a let-go
     *  of any one cuts it, and a let-go spends only that spotter's own
     *  press. So a cue that fires two hazards fires each only under its
     *  own list's holds. A Running hazard is let on only while each
     *  spotter on its list has armed it (the Board operator with Hazard
     *  arm, the others from their phone). A hazard with no list of its own
     *  is the Board operator's, as before H1; an empty list, or a spotter
     *  with no hold, never fires.
     *  A phone's hold keeps a lease (kSpotterLeaseMs, renewed by its
     *  heartbeat): the output's own thread closes it when the lease runs
     *  out (FaderGate::lease), and the main thread then lets it go and
     *  wants a fresh press.
     *
     *  Disarmed on a show opened, the emergency stop, Stop ALL / Fade and
     *  stop, sleep and wake, and the spotter's device lost (DeskRecord); a
     *  Hold still down then counts only once let go of. The Hold let go and
     *  the Kill take effect from the input thread (HazardFastPath), with
     *  the main thread busy or not. A Park wins (parked: held at 0). An edit
     *  pick, Design and a programmer edit after a Design run take back what
     *  a run granted. Per frame: one gate read per fire fader. */
    QList<quint32> hazards() const;
    /** Whether @p fixtureId is a hazard of the Burst kind (main thread) */
    bool isBurstHazard(quint32 fixtureId) const;
    /** Whether hazard @p fixtureId, not a Burst, needs its spotters to hold
     *  as well as arm (SpotterPlan::mustHold; false for a Burst) */
    bool mustHold(quint32 fixtureId) const;
    /** Whether a hold counts for hazard @p fixtureId at all: a Burst, or one
     *  its spotters must hold */
    bool needsHold(quint32 fixtureId) const { return isBurstHazard(fixtureId) || mustHold(fixtureId); }
    /** Set it (as setSpottersOf(): saved with the show, everything let go) */
    bool setMustHold(quint32 fixtureId, bool on);
    /** Whether every spotter on hazard @p fixtureId's list holds now */
    bool heldFor(quint32 fixtureId) const;
    /** Whether spotter @p id's hold is down now */
    bool isSpotterHolding(quint32 id) const;
    /** Whether hazard @p fixtureId is parked (held at off) */
    bool isParkedHazard(quint32 fixtureId) const;
    /** Whether hazard @p fixtureId has nobody on its spotter list (or only
     *  ones since removed): it never fires, in any mode. The Board operator
     *  counts as one, and a hazard with no list of its own is theirs. */
    bool hasNoSpotter(quint32 fixtureId) const;
    /** Whether hazard @p fixtureId may be out now: what a run reached it
     *  with is let through (the hold is not on it). Any thread. */
    bool hazardLive(quint32 fixtureId) const;
    /** Every hazard coming out now, in the show's order. Main thread. */
    QList<quint32> hazardsLive() const;

    /* Dry or Live (docs/design/HAZARD_WORKFLOW.md, "Dry run"): whether a
     * hazard its spotters have cleared really comes out. Dry, its cue, its
     * standby call and its spotters all work as they do Live, and the real
     * unit stays at off: a rehearsal of the workflow that spends no
     * confetti. Each hazard starts Dry or Live per mode (saved in the
     * show), and may be switched for the moment. Neither ever clears a
     * hazard: Live still fires only what every spotter has cleared. */
    enum class ShowMode { Design = 0, Rehearsal, Operate };
    enum class Firing { Dry = 0, Live };
    /** The mode the app is in, as a hazard's Dry or Live goes by. Any thread. */
    ShowMode showMode() const { return ShowMode(m_showMode.load(std::memory_order_acquire)); }
    /** What hazard @p fixtureId starts as in @p mode: the show's setting, or
     *  defaultStartsAs(). Design is always Dry. Any thread. */
    Firing startsAs(quint32 fixtureId, ShowMode mode) const;
    /** Without a setting: Dry in Design; in Rehearsal Dry for a Burst
     *  (confetti, CO2, flame, sparks), Live for a Running one (a laser,
     *  haze); Live in Operate. Any thread. */
    Firing defaultStartsAs(quint32 fixtureId, ShowMode mode) const;
    /** Set what hazard @p fixtureId starts as in @p mode, kept in the show.
     *  Design cannot be set. Made Live now, it stays off until a cue
     *  reached later fires it. Main thread. */
    void setStartsAs(quint32 fixtureId, ShowMode mode, Firing firing);
    /** Whether hazard @p fixtureId is dry now: nothing lets it out. Always
     *  in Design. Any thread. */
    bool hazardDryNow(quint32 fixtureId) const;
    /** Switch hazard @p fixtureId for the moment, over what it starts as: in
     *  Rehearsal or Operate only, until the mode changes or another show is
     *  opened; never saved. Dry takes it off at once. Live never fires the
     *  cue that is up: only one reached after it, cleared by its spotters
     *  as ever, a Burst by a press made after the switch. False when
     *  refused (Design, or no hazard). Main thread. */
    bool setFiringNow(quint32 fixtureId, Firing firing);
    /** Back to what it starts as (setFiringNow() undone) */
    void clearFiringNow(quint32 fixtureId);
    /** Whether hazard @p fixtureId was switched for the moment */
    bool firingChangedNow(quint32 fixtureId) const;
    /** Whether hazard @p fixtureId went from dry to Live in this mode, back
     *  to what it starts as or not: an arm made for the dry run still
     *  counts, so whoever made it has to be told. Any thread. */
    bool madeLiveNow(quint32 fixtureId) const;
    /** What a dry hazard would send now -- cleared, and its cue up -- while
     *  the real one stays at off. Empty when it would send nothing, or is
     *  not dry. Any thread. */
    QByteArray hazardDryOutput(quint32 fixtureId) const;
    bool hazardDryRunning(quint32 fixtureId) const { return !hazardDryOutput(fixtureId).isEmpty(); }
    /** What has to be said, loudly, while it lasts */
    enum class FiringAlert
    {
        None = 0,
        /** Rehearsal: it is Live, and one of its kind or this one starts Dry */
        FiresForReal,
        /** Operate: it is Dry, so the audience never sees it */
        DryInShow
    };
    FiringAlert firingAlert(quint32 fixtureId) const;
    /** The hazards with @p alert, in the show's order. Main thread. */
    QList<quint32> hazardsWithAlert(FiringAlert alert) const;
    /** "FIRES FOR REAL: CO2 jet", "DRY RUN: Confetti" -- what the alerts
     *  come to now; empty with none. Main thread. */
    QString firingAlertText() const;

    /** What a rig view draws for a hazard (the plot, the Rig Overview). It
     *  only ever changes a picture: nothing here writes an output. */
    enum HazardPicture
    {
        /** What really goes out (dark while it is held safe) */
        PictureOutput = 0,
        /** Design: what the cue picked, the cue a GO played, or the look
         *  playing sets it to. The real unit is held safe: no run fires a
         *  hazard in Design (owner, 2026-12-24), armed or not. */
        PicturePreview,
        /** Rehearsal: the cue playing sets it above off, but it was not
         *  cleared, or is locked out, so nothing comes out. */
        PictureSkipped,
        /** Rehearsal or Operate: cleared, and its cue is up, but it is dry
         *  (hazardDryNow()), so nothing comes out. */
        PictureDry
    };
    /** How hazard @p fixtureId is drawn now; @p levels (when given): the
     *  levels the cue sets, for the others but PictureOutput. Main
     *  thread. */
    HazardPicture hazardPicture(quint32 fixtureId, QByteArray *levels = nullptr) const;
    /** @p fx's channel values as a rig view draws them: its output, or in
     *  Design, or dry, what a hazard would do (PicturePreview, PictureDry).
     *  Main thread. */
    QByteArray drawnValues(Fixture *fx) const;
    /** Work the hazards' pictures out again now (a view does, a few times a
     *  second while it is shown: a palette edited says nothing by itself).
     *  hazardPictureChanged() when one changed. Main thread. */
    void updateHazardPicture();

    /** The spotter's Hold control down (true) or let go of (false). Let
     *  go: every Burst back to safe at once (from the next frame). After a
     *  disarm a hold already down counts only once it has been let go and
     *  pressed again. Any thread. */
    void setHazardHold(bool down);

    /* Hazard workflow H1 (board Q406-Q412; docs/design/HAZARD_WORKFLOW.md):
     * the show's spotters are named people with stable ids, edited in
     * Settings ▸ Hazards. The Board operator is a built-in spotter
     * (kBoardOperator) whose hold is this computer's Hazard hold key and
     * whose arm is its Hazard arm key; every other spotter holds and arms
     * from their phone. Each hazard has a LIST of spotters, and fires only
     * while EVERY one of them holds (Burst) or has armed it (Running): a
     * cue needs the union of the lists of the hazards it fires. A hazard
     * with no list of its own is the Board operator's (every show before
     * H1); an empty list, or a spotter with no hold, never fires. */

    /** The most named spotters a show has, each with a hold (the Board
     *  operator not counted) */
    static constexpr int kMaxSpotters = 15;
    /** The Board operator's spotter id: this computer's Hazard hold / arm */
    static constexpr quint32 kBoardOperator = 0;
    /** No spotter (a name that is not one) */
    static constexpr quint32 kNoSpotter = 0xFFFFFFFF;
    /** A phone's hold lapses this long after its last heartbeat (ms) */
    static constexpr int kSpotterLeaseMs = 1000;
    /** How often a spotter's phone says it is still there (ms) */
    static constexpr int kSpotterBeatMs = 250;

    struct Spotter
    {
        quint32 id = kNoSpotter;
        QString name;
        /** The secret behind this spotter's QR (hazard workflow H2, board
         *  Q410): a phone that presents it with their id is paired to
         *  them. Tied to the id, never the name: a rename keeps it, a
         *  removed spotter takes it away. Saved with the show. */
        QString token;
        bool operator==(const Spotter &o) const { return id == o.id && name == o.name && token == o.token; }
    };
    /** Everything about who spots what, as one value: what Hazards & Crew
     *  edits and applies on OK (setSpotterPlan()). */
    struct SpotterPlan
    {
        /** The named spotters, in the show's order (never the Board
         *  operator, who is always there) */
        QList<Spotter> people;
        /** Hazard fixture -> its spotters' ids (kBoardOperator included);
         *  a hazard with no entry is the Board operator's alone */
        QHash<quint32, QList<quint32> > lists;
        /** Hazard fixture -> its spotters in Rehearsal, where they are not
         *  @a lists' (the owner, 2026-12-23: "for rehearsal ... just board or
         *  board and spotter"). None: the same as in Operate. An empty one
         *  never fires in Rehearsal. */
        QHash<quint32, QList<quint32> > rehearsalLists;
        /** Hazards that are not a Burst whose spotters must hold as well as
         *  arm (the owner, 2026-12-24: "an option to require"): it comes on
         *  only when every spotter on its list is armed and holding as its
         *  GO goes, a let-go turns it off at once, and it stays off until
         *  the next GO that sets it. Off for every hazard to start with
         *  (arm once). A Burst always needs the hold, listed here or not.
         *  Kept by fixture, whatever kind of thing it is. */
        QSet<quint32> mustHold;
        /** The id the next new spotter gets (ids are never reused) */
        quint32 nextId = 1;
        /** Hazard workflow H2 (board Q410): the show's spotters hold from
         *  their phones, each paired by their QR. Needs a PIN
         *  (setSpotterPlan() refuses it without one); a phone then cannot
         *  pick a spotter by name. */
        bool phones = false;
        /** This show's own id (8 random bytes, hex; made on load and on
         *  the first plan): a card carries it, so a card of another show
         *  -- a copy, a handout, an earlier show with the same spotter
         *  ids and tokens -- never pairs here. Saved with the show. */
        QString showId;
        /** Which of the keeper's plans this was copied from (spotterPlan()):
         *  setSpotterPlan() refuses one copied before a later change
         *  (safety re-review S4), so a stale editor never overwrites */
        quint64 generation = 0;
        /** Add @p name (simplified): its id, or kNoSpotter for an empty
         *  name, one taken (any case), or the Board operator's */
        quint32 add(const QString &name);
        int indexOf(quint32 id) const;
        QString nameOf(quint32 id) const;
        /** A new token for spotter @p id (a lost card): the old QR stops
         *  working. False for an id that is not a named spotter. */
        bool reissueToken(quint32 id);
        /** Hazard @p fixtureId's list in @p mode (Design: Operate's; nothing
         *  fires there whoever clears it) */
        QList<quint32> listIn(quint32 fixtureId, ShowMode mode) const;
        /** Hazard @p fixtureId's list in Operate (the Board operator's when it has none) */
        QList<quint32> listOf(quint32 fixtureId) const;
    };
    SpotterPlan spotterPlan() const { return m_plan; }

    /* OLD SHOWS ONLY (owner, 2026-12-23: a fixture's definition says it is a
     * hazard, in all cases). Nothing in the app makes a row any more; a show
     * saved with some keeps every protection they gave, as below, until
     * moveTypeToFixtures() puts them on its fixtures (Show Review FIX-29).
     *
     * Hazard workflow H3 (board Q407 C; docs/design/HAZARD_WORKFLOW.md §2):
     * a hazard TYPE's risk profile, one row per fixture type in this show
     * (keyed by maker + model + mode), saved with the show. What a unit
     * behaves as resolves in one order (FixtureRest::behaviour()): the
     * unit's own Behaves as, else its type's row, else the definition's
     * default (its laser class, its type, its name: the guess).
     *
     * The safety rule: a row never lets anything fire with fewer
     * protections than without it. It names a hazard kind only (Burst or
     * Running: a type that is no hazard has no row, and taking a row away
     * leaves its units hazards, set by hand -- "once a hazard, a hazard");
     * its Burst limit only ever shortens a cue's; its LSO only ever adds a
     * spotter a Running hazard needs; every spotter list stays per unit,
     * whatever the row says. A generic definition (a dimmer channel) has
     * no type: it says nothing of what it feeds. */
    struct HazardType
    {
        QString manufacturer;
        QString model;
        QString mode;
        /** Fixture::HazardBurstBehaviour or Fixture::HazardRunningBehaviour */
        int kind = Fixture::HazardBurstBehaviour;
        /** The longest a Burst of this type is out in one span, ms, the
         *  cue's own limit when that is shorter; 0: the cue's alone */
        uint limitMs = 0;
        /** How far everyone keeps clear of it, millimetres (shown through
         *  MeasurementUnits); 0: not said */
        double clearanceMm = 0.0;
        /** A Running hazard of this type needs a spotter besides the Board
         *  operator on its list -- a laser safety officer -- or it never
         *  fires (Q-HW6) */
        bool needsLso = false;
        /** Permit, PPE, fuel: words for the crew */
        QString notes;
        QString key() const { return typeKey(manufacturer, model, mode); }
        bool operator==(const HazardType &o) const
        {
            return manufacturer == o.manufacturer && model == o.model && mode == o.mode && kind == o.kind
                   && limitMs == o.limitMs && qAbs(clearanceMm - o.clearanceMm) < 0.01
                   && needsLso == o.needsLso && notes == o.notes;
        }
        bool operator!=(const HazardType &o) const { return !(*this == o); }
    };
    /** A type limit's range, ms (a cue's Burst limit's) */
    static constexpr uint kTypeLimitMinMs = 100;
    static constexpr uint kTypeLimitMaxMs = 600000;
    /** The longest clearance a row takes, mm (a stadium's worth) */
    static constexpr double kTypeClearanceMaxMm = 100000.0;
    static QString typeKey(const QString &manufacturer, const QString &model, const QString &mode);
    /** @p fx's type key; empty for a fixture with no definition or a
     *  generic one (they get no row) */
    static QString typeKeyOf(const Fixture *fx);
    /** "MagicFX Stage Flame (2 Channel)" */
    static QString typeName(const HazardType &t);
    /** A new row for @p fx's type, as it is now: a Burst when any of its
     *  units (not set by hand) is guessed one, else Running when any is,
     *  else the kind @p fx would be; the cue's limit, no clearance said, an
     *  LSO for a laser of class 3R or above */
    static HazardType newTypeFor(const Fixture *fx);
    /** The show's rows, in the order given */
    QList<HazardType> hazardTypes() const;
    /** Which edit of the rows this is: setHazardTypes() refuses rows
     *  copied before a later change */
    quint64 hazardTypesGeneration() const { return m_typesGen; }
    /** Apply @p types (Hazards & Crew's OK), copied at @p generation. False
     *  (nothing changed), with @p why: a stale copy, a kind that is not a
     *  hazard, a limit or clearance out of range (never clamped: a typed
     *  safety value is taken as typed or refused), a type twice. A change
     *  to what fires how (kind, limit, LSO) disarms every hazard, as a
     *  change of spotters does. Main thread. */
    bool setHazardTypes(const QList<HazardType> &types, quint64 generation, QString *why = nullptr);
    /** Why setHazardTypes() would refuse @p types, the copy's age aside
     *  (empty: it would not) */
    static QString hazardTypesProblem(const QList<HazardType> &types);
    /** Show Review's FIX-29 Fix: row @p key moved onto its fixtures and
     *  gone -- its kind, Burst limit and LSO as removing it keeps them
     *  (keepRowProtections(): never looser), its clearance and notes as
     *  each fixture's own words (Fixture::setHazardWords()), in the show
     *  and in every venue's stored copy. Disarms. False, with @p why: in
     *  Operate, no such row, or a venues file that can't be written
     *  (nothing changed then). Main thread. */
    bool moveTypeToFixtures(const QString &key, QString *why = nullptr);
    /** A venue's house fixture switched away (@p xml, its id put in @p id)
     *  whose type row makes this build stricter with it than an older one:
     *  older builds are kept out */
    bool awayFixtureKeepsOlderBuildsOut(const QByteArray &xml, quint32 *id = nullptr) const;
    /** Take the row @p key away (its units that would come out looser are
     *  set by hand to what they were) */
    bool removeHazardType(const QString &key);
    /** What a unit keeps of a type row it left (hazard workflow H3, the
     *  one pin): its own Burst limit (0: none) and LSO */
    struct UnitKeep
    {
        uint limitMs = 0;
        bool lso = false;
        /** clearUnitKeep(): what each venue's stored copy kept, by venue
         *  (limit, LSO), so its undo puts each back as it was */
        QMap<QString, QPair<uint, bool> > copies;
    };
    /** Unit @p fixtureId's kept limit and LSO (Fixture::hazardKeepLimitMs(),
     *  hazardKeepLso()). Main thread. */
    UnitKeep unitKeep(quint32 fixtureId) const;
    /** Let unit @p fixtureId's kept limit and LSO go (the LD's word), in the
     *  show and its venue copies; disarms and logs the unit and what went.
     *  @p was: what it had (for an undo). False: it had none. Main thread. */
    bool clearUnitKeep(quint32 fixtureId, UnitKeep *was = nullptr);
    /** clearUnitKeep() for an undo: what it had, as a record the keeper
     *  keeps current while anyone holds it (a venue renamed after the
     *  Clear is renamed in it too). Null: nothing to clear. Main thread. */
    std::shared_ptr<UnitKeep> clearUnitKeepTracked(quint32 fixtureId);
    /** clearUnitKeep()'s undo: @p keep put back (only ever tighter). Main thread. */
    bool restoreUnitKeep(quint32 fixtureId, const UnitKeep &keep);
    /** What a hazard carries of its own, set by hand (Fixture Properties ▸
     *  Edit Limits…): a Burst limit (ms, 0: the cue's alone), the need for
     *  an LSO, how far to keep clear (mm, 0: not said) and notes. */
    struct UnitLimits
    {
        uint limitMs = 0;
        bool lso = false;
        double clearanceMm = 0.0;
        QString notes;

        bool operator==(const UnitLimits &o) const
        {
            return limitMs == o.limitMs && lso == o.lso && notes == o.notes
                   && qAbs(clearanceMm - o.clearanceMm) < 0.05;
        }
        /** Less protected than @p o: a longer or no limit, or no LSO */
        bool looserThan(const UnitLimits &o) const
        {
            return (o.limitMs > 0 && (limitMs == 0 || limitMs > o.limitMs)) || (o.lso && !lso);
        }
        /** These, with the shorter limit of the two and an LSO either needs */
        UnitLimits tightestWith(const UnitLimits &o) const
        {
            UnitLimits t = *this;
            t.limitMs = limitMs == 0 ? o.limitMs : o.limitMs == 0 ? limitMs : qMin(limitMs, o.limitMs);
            t.lso = lso || o.lso;
            return t;
        }
    };
    UnitLimits unitLimits(quint32 fixtureId) const;
    /** Set unit @p fixtureId's limits, in the show and its venue copies (a
     *  copy's stricter limit or LSO is let go only with @p loosenCopies). A
     *  changed limit or LSO disarms every hazard; the change is logged.
     *  Refused (false, @p why) in Operate and for a value out of range.
     *  Asking the PIN for a looser one is the caller's. Main thread. */
    bool setUnitLimits(quint32 fixtureId, const UnitLimits &limits, bool loosenCopies, QString *why = nullptr);
    /** @p fx's Burst limit beyond its cue's: its row's and its own kept
     *  one, the shorter (0: none). Main thread (its row: any). */
    uint effectiveLimitMs(const Fixture *fx) const;
    /** @p fx needs an LSO: its row says so, or it kept it. Main thread. */
    bool needsLsoFor(const Fixture *fx) const;
    /** A line for the hazard log from outside the keeper (the app's close) */
    void noteHazard(const QString &line) { logHazard(line); }
    /** A venue's house fixtures switched away, as read. Main thread only;
     *  the pointers are valid until the next keeper operation. */
    QList<const Fixture *> awayFixtures() const;
    /** @p fx's type row, when it has one. Any thread. */
    bool hazardTypeOf(const Fixture *fx, HazardType *out = nullptr) const;
    /** @p fx is a Running hazard whose type needs an LSO and whose list
     *  names no spotter besides the Board operator: it never fires */
    bool lacksLso(const Fixture *fx, ShowMode mode = ShowMode::Operate) const;
    /** @p fx's type row makes this build stricter with it than a build
     *  before H3 would be (one that reads no rows): the row makes it a
     *  hazard, makes a Running guess a Burst, needs an LSO, or limits a
     *  Burst. Part of olderBuildsMustNotOpen(). */
    bool typeKeepsOlderBuildsOut(const Fixture *fx) const;

    /** Board Q419 C: the hazards that make a show unsafe in an older build,
     *  by name -- so a show with any is saved with a root those builds
     *  refuse (QLCFile::newWorkspaceRoot()). Empty: the usual root.
     *  Released 0.5.0-0.5.2 have no hazard arming at all: they play every
     *  hazard on its cue, ungated. Development builds before 0.5.3 arm a
     *  Running hazard on their desk alone. The rule (board Q421 B) is
     *  olderBuildsMustNotOpen(): any hazard, Burst or Running, whose list
     *  is not the Board operator alone, and a venue's house fixture
     *  switched away with such a list. A hazard on the Board operator alone
     *  still opens -- and runs ungated -- in 0.5.0-0.5.2 (said on Save). */
    QStringList hazardsOlderBuildsCannotHonour() const;
    /** The show has a hazard at all: a patched one, or a venue's house
     *  fixture switched away that is one (review N-a) */
    bool hasHazards() const;
    /** The rule, in one place: whether hazard @p fx with spotter list
     *  @p list keeps older builds out (Q421 B; every hazard whatever its
     *  list would be kEveryHazardKeepsOlderBuildsOut) */
    bool olderBuildsMustNotOpen(const Fixture *fx, const QList<quint32> &list) const;
    static constexpr bool kEveryHazardKeepsOlderBuildsOut = false;
    /** Why @p name cannot be a spotter in @p plan (empty: it can): empty,
     *  the Board operator's, taken by another (any case), or holding " + "
     *  or the words an older build is given (safety re-review S5, S1).
     *  @p except: the spotter being renamed. */
    static QString spotterNameProblem(const SpotterPlan &plan, const QString &name, quint32 except = kNoSpotter);
    /** Apply @p plan (Hazards & Crew's OK). A rename alone keeps every hold;
     *  anything else that changes who holds what -- a list, a spotter
     *  added or removed -- disarms every hazard, and a hold still down
     *  counts only once let go of and pressed again. False (nothing
     *  changed), with @p why: a name empty or taken, or more than
     *  kMaxSpotters named spotters where there were fewer (a show loaded
     *  with more can always be brought down). Main thread. */
    bool setSpotterPlan(const SpotterPlan &plan, QString *why = nullptr);
    /** Why setSpotterPlan() would refuse @p plan (empty: it would not),
     *  were the show's PIN set (@p withPin) or not. Hazards & Crew asks
     *  before it changes the PIN, so its OK is all or nothing. */
    QString spotterPlanProblem(const SpotterPlan &plan, bool withPin) const;
    /** A token is exactly 32 lowercase hex digits */
    static bool validToken(const QString &token);
    /** The show's id (SpotterPlan::showId); empty before any spotter */
    QString spotterShowId() const { return m_plan.showId; }
    /** Whether @p showId is this show's (constant time, never empty) */
    bool spotterShowMatches(const QString &showId) const;
    /** New tokens for every spotter and a new show id (Save As: the copy
     *  must not answer to the original's cards): every phone paired is let
     *  go. False (said) when the plan is refused. Main thread. */
    bool renewSpotterIdentity(QString *why = nullptr);
    /** While a copy of the show is written (Student Handout, Collect for
     *  Transfer): the copy gets its own show id and tokens, this show
     *  keeps its own. begin/end must pair. */
    void beginCopySave();
    void endCopySave();
    /** Save As, once the copy is written: the show open here becomes the
     *  copy, so it takes the show id and tokens the copy was written with
     *  (between beginCopySave() and endCopySave()) and every phone paired
     *  is let go. Never before the write succeeded: a failed one keeps the
     *  show and its phones as they were. False (said) when refused. */
    bool adoptCopyIdentity(QString *why = nullptr);
    /** Every hazard disarmed and every phone's hold and arm let go (a
     *  phone still down presses again from up), for @p why. Main thread. */
    void letGoOfPhones(const QString &why);
    /** A spotter's QR was replaced and the show has not been saved since:
     *  an earlier save, a backup or an autosave brings the old card back */
    bool qrRotationUnsaved() const { return m_rotationUnsaved && m_doc->isModified(); }
    /** Opened with spotters on phones and the show id or a spotter's token
     *  missing or not valid in the file: one was made at the open, and the
     *  cards printed from it die at the next open unless it is saved. */
    bool identityMadeAtLoad() const { return m_identityMadeAtLoad; }
    /** What identityMadeAtLoad() owes, said: the show modified (Save is
     *  offered, closing asks) and the QR unsaved (qrRotationUnsaved()).
     *  On Doc::loaded, and again by the app once it has marked the opened
     *  show unmodified. Nothing when nothing was made. */
    void noteIdentityMadeAtLoad();
    /** The shortest token a spotter has (a token is 32 hex digits) */
    static constexpr int kMinTokenLength = 16;
    /** A fresh secret for a spotter's QR: 128 random bits, hex */
    static QString newSpotterToken();
    /** Spotter @p id's token (empty for none, and for the Board operator,
     *  who is never paired by a phone) */
    QString spotterToken(quint32 id) const;
    /** Whether @p token is spotter @p id's (never the Board operator's);
     *  compared in constant time. */
    bool spotterTokenMatches(quint32 id, const QString &token) const;
    /** The show's spotters hold from their phones, each paired by QR
     *  (SpotterPlan::phones) */
    bool spotterPhones() const { return m_plan.phones; }
    /** "Board operator" */
    static QString boardOperatorName();
    /** Spotter @p id's name; the Board operator's for kBoardOperator;
     *  empty for none */
    QString spotterName(quint32 id) const;
    /** The spotter called @p name (simplified, any case), or kNoSpotter */
    quint32 spotterId(const QString &name) const;
    /** The named spotters, in order */
    QList<Spotter> spotterPeople() const { return m_plan.people; }
    /** Add a named spotter: its id, or kNoSpotter (see SpotterPlan::add(),
     *  and past kMaxSpotters). Main thread. */
    quint32 addSpotter(const QString &name);
    bool renameSpotter(quint32 id, const QString &name);
    /** Removed, and from every hazard's list (a list left empty never
     *  fires: Show Review says so). */
    bool removeSpotter(quint32 id);
    /** Hazard @p fixtureId's spotters, in the order given */
    QList<quint32> spottersOf(quint32 fixtureId) const { return m_plan.listOf(fixtureId); }
    bool setSpottersOf(quint32 fixtureId, const QList<quint32> &ids);
    /** Who must clear hazard @p fixtureId in the mode the app is in
     *  (spottersOf() is Operate's list). Main thread. */
    QList<quint32> spottersNow(quint32 fixtureId) const { return m_plan.listIn(fixtureId, showMode()); }
    /** Its own list for Rehearsal, or back to Operate's; as setSpottersOf(). */
    bool setRehearsalSpottersOf(quint32 fixtureId, const QList<quint32> &ids);
    bool clearRehearsalSpottersOf(quint32 fixtureId);
    /** The hazards spotter @p id is on the list of (Burst and Running),
     *  in the show's order */
    QList<quint32> hazardsOf(quint32 id) const;
    /** Whether spotter @p id has a hold: the Board operator always, a
     *  named one among the first kMaxSpotters, never one not in the show */
    bool spotterHasHoldId(quint32 id) const;
    /** The spotters cue @p cueId needs: the union of the lists of the
     *  hazards it sets above off, in the show's order */
    QList<quint32> spottersForCue(quint32 cueId) const;
    /** "Board operator, SL pyro and SR pyro" */
    QString spotterNames(const QList<quint32> &ids) const;

    /** Spotter @p id's hold down (their phone's button touched) or let
     *  go. Down counts only from up, opens a lease of kSpotterLeaseMs
     *  (renewSpotterHold() keeps it), and is refused after a lapse or a
     *  disarm until let go of. The Board operator's is setHazardHold().
     *  False: refused, or no such spotter. Main thread. @p phone: the
     *  page's connection id (0: none) -- a fresh press records it as the
     *  hold's phone, whose word alone the network thread takes (phoneBeat()). */
    bool setSpotterHeld(quint32 id, bool down, quint64 phone = 0);
    /** The phone holding spotter @p id's hold is still there: the hold's
     *  lease runs kSpotterLeaseMs from now. Only the phone that holds may
     *  say so (safety re-review B1: another phone's word never keeps a lost
     *  phone's hold). Main thread. */
    void renewSpotterHold(quint32 id);
    /** The phone that armed for spotter @p id is still there: the arm's
     *  own lease, likewise only from that phone. Main thread. */
    void renewSpotterArm(quint32 id);
    bool isSpotterHeld(quint32 id) const;
    /** Hazard workflow H4 (board Q413/Q414): which named spotters have a
     *  phone on the console now. The web layer says so (its pages' beats);
     *  the keeper only keeps it, for the spotter status lamps and the Run
     *  tab to read (SpotterStatus). It holds nothing and fires nothing; a
     *  change emits hazardsChanged(). Main thread. */
    void setSpotterPhones(const QSet<quint32> &ids);
    /** Whether spotter @p id's phone was said to be there within the last
     *  kPhoneLapseMs: a publisher that stopped (web access torn down) can
     *  never leave a phone shown as present. */
    bool spotterPhoneHere(quint32 id) const;
    /** How long a "there" lasts unless it is said again (the web layer says
     *  it every 250 ms while a page is open) */
    enum { kPhoneLapseMs = 2500 };
    /** Test hook: the lapse, ms (0: the default) */
    void setPhoneLapseMs(int ms) { m_phoneLapseMs = ms > 0 ? ms : int(kPhoneLapseMs); }
    /** A lapse or a disarm let it go while it was down: a down counts only
     *  after an up */
    bool spotterMustLetGo(quint32 id) const;
    /** Spotter @p id arms (true) or disarms (false) the Running hazards on
     *  their list from their phone: a Running hazard is on from its next
     *  cue only while every spotter on its list has armed it. A phone's arm
     *  keeps a lease like a hold (lost: disarmed). Disarming takes back what
     *  their arm let on: armed again, it is on only from the next cue. The
     *  Board operator's arm is armHazards(). False: no such spotter.
     *  Main thread. @p phone: as setSpotterHeld()'s, for the arm. */
    bool setSpotterArmed(quint32 id, bool armed, quint64 phone = 0);

    /* The phones' fast path (feat/053-phone-thread): web access's network
     * thread acts on a phone's word as it arrives, however busy the main
     * thread is -- and only ever towards safe, by the phone's connection id
     * alone (the one a fresh press or arm recorded): a beat renews only the
     * leases that phone holds, an up or a DISARM lets go of only what it
     * holds, and a KILL only from a phone the main thread last said may
     * kill. A press and an ARM still go the main thread's way (they open
     * something). Each is atomics and one lock-guarded set; what is left
     * (the log, the calls, the grants) is finished on the main thread,
     * queued -- and by any main-thread call that comes first. Any thread. */
    /** The phone's heartbeat: @p down renews the hold's lease (if it still
     *  runs) and the arm's; up lets go of its hold */
    void phoneBeat(quint64 phone, bool down);
    /** The phone's hold let go of (its up): closed now */
    void phoneLetGo(quint64 phone);
    /** The phone's DISARM: its arm off now */
    void phoneDisarm(quint64 phone);
    /** The phone gone (closed, lost, dropped): its hold and arm let go now */
    void phoneGone(quint64 phone);
    /** The phone's KILL: every hazard shut now and disarmed (as the input
     *  thread's, HazardFastPath), finished on the main thread with the log
     *  line for its spotter. False (nothing done): not a phone that may kill. */
    bool phoneKill(quint64 phone);
    /** Which phones may KILL, each with its spotter (the web layer says so
     *  on every change of who is there, unlocked and paired). @p noPin: those
     *  of them that are paired by their QR but have not given the show's PIN
     *  (board Q443 A: KILL needs no PIN on a paired phone), for the log line.
     *  Main thread. */
    void setPhoneKillers(const QHash<quint64, quint32> &phones, const QSet<quint64> &noPin = QSet<quint64>());
    /** Whose a KILL from a spotter's phone was, as the log and the operator
     *  read it: "the SR pyro phone", "(paired, no PIN yet)" added when
     *  @p noPin (board Q443 A) */
    QString phoneKillSource(quint32 spotter, bool noPin) const;
    /** No phone holds or arms any line from now (web access forgot who
     *  does: the show's spotters changed). A hold or arm still down lapses
     *  with its lease unless a phone presses or arms it again. Main thread. */
    void forgetPhoneOwners();
    /** Spotter @p id's hold line (main thread; it never moves while the
     *  spotter stays in the show) */
    int spotterHoldLine(quint32 id) const { return holdOfSpotter(id); }
    /** Tests: hold line @p hold's gate (@p arm: its arm's), read as the
     *  output's thread reads it each frame -- a lease run out latched shut
     *  as it does -- the step's grant aside. Any thread. */
    bool holdLineOpenForTest(int hold, bool arm) const;
    bool isSpotterArmed(quint32 id) const;
    /** One spotter's own view of a Burst hazard's call (their phone):
     *  REFUSED when they were down at the call, READY when their press
     *  after it stands (the others may still be to press), else STANDBY;
     *  NoCall with no call. */
    enum HoldCall { NoCall, CallStandby, CallReady, CallRefused };
    HoldCall hazardHoldCallFor(quint32 fixtureId, quint32 spotterId) const;

    /* By name (the phone page's words, and the tests of board Q403 A). */
    /** The named spotters that have a hold, in order */
    QStringList spotters() const;
    /** Whether spotter @p name has a hold */
    bool spotterHasHold(const QString &name) const { return spotterHasHoldId(spotterId(name)); }
    /** The named spotters on hazard @p fixtureId's list, joined ("SL
     *  pyro, SR pyro"); empty: the Board operator's alone */
    QString spotterOf(quint32 fixtureId) const;
    /** Hazard @p fixtureId given to spotter @p name alone (added when new;
     *  empty: back to the Board operator). False: a new name past
     *  kMaxSpotters. */
    bool setSpotterOf(quint32 fixtureId, const QString &name);
    QList<quint32> hazardsOfSpotter(const QString &name) const;
    bool setSpotterHold(const QString &name, bool down);
    void renewSpotterLease(const QString &name) { renewSpotterHold(spotterId(name)); }
    bool spotterHeld(const QString &name) const { return isSpotterHeld(spotterId(name)); }
    bool spotterNeedsRelease(const QString &name) const { return spotterMustLetGo(spotterId(name)); }

    /** Whether every hold hazard @p fixtureId needs is held now */
    bool holdHeldFor(quint32 fixtureId) const;
    /** Whether every spotter on Running hazard @p fixtureId's list has
     *  armed it now (the Board operator with Hazard arm) */
    bool armedFor(quint32 fixtureId) const;
    /** Who has armed Running hazard @p fixtureId and who has yet to:
     *  "Spotter 1 armed, waiting for Spotter 2"; "waiting for Spotter 1
     *  and Spotter 2" when nobody has; "no spotter, so it never fires"
     *  when its list is empty. Empty once everyone has, and for a Burst.
     *  Main thread. */
    QString armingText(quint32 fixtureId) const;
    /** Whether some Running hazard may fire: every spotter on its list has
     *  armed it (armedFor()) and it isn't parked. One arm of two is not
     *  armed. Main thread. */
    bool anyHazardArmed() const;
    /** What holds hazard @p fixtureId, in words: "Hazard hold", "the SL
     *  pyro phone", "Hazard hold and the SL pyro phone" */
    QString holdNameFor(quint32 fixtureId) const;
    /** Board Q403 A: the next cues of the Run's lists that fire hazard
     *  @p fixtureId, from the one on standby on (at most @p max): {cue
     *  number, cue name}. Main thread. */
    QList<QPair<QString, QString> > cuesFiring(quint32 fixtureId, int max = 3) const;
    /** Board Q404 B: each live Burst's time up counted, and cut at its
     *  cue's Burst limit; the next check timed. Main thread. */
    void updateBurstClocks();
    /** Any hold down: the Hazard hold or a spotter's */
    bool hazardHeld() const;
    /** The Board operator's Arm control (this computer's Hazard arm): the
     *  Running hazards on their list armed (fired by the next cue that
     *  sets them, once every other spotter on its list has armed it too).
     *  Any thread. */
    void armHazards();
    /** Rehearse (board Q445; Rehearsal::begin()): while on, hazards are
     *  parked -- nothing arms (the desk's Arm and a phone's are refused),
     *  no step fires one and no spotter is called. Turning it on disarms
     *  and takes back every grant, as a Kill would; turning it off leaves
     *  them disarmed (armed again only on purpose). Any thread. */
    void setRehearsing(bool on);
    /** The master lockout: while on, nothing arms, holds or fires a hazard
     *  -- no cue, phone, board or hand on the Simple Desk -- until it is
     *  turned off at the desk. Turned on, it is a Kill first; turned off,
     *  every hazard is left disarmed and a hold still down must be let go
     *  of and pressed again. Kept on this computer, not in the show: still
     *  on when the app is opened again. hazardsChanged() says it. Main
     *  thread. */
    void setHazardLockout(bool on);
    bool hazardsLockedOut() const { return m_lockedOut.load(std::memory_order_acquire); }
    bool rehearsing() const { return m_rehearsing.load(std::memory_order_acquire); }
    /** Any arm on: the Board operator's or a spotter's phone's. Not
     *  "something may fire": that is anyHazardArmed() */
    bool hazardsArmed() const;
    /** The spotter's Kill control: every hazard off at once and disarmed.
     *  @p from: who pressed it, for the log ("the SL pyro phone"). */
    void killHazards(const QString &from = QString());
    /** A Kill the input thread took and no killHazards() has finished yet
     *  (every gate shut meanwhile): said on the chip */
    bool killPending() const;
    /** Finish a Kill the input thread took (queued by it, F2) */
    void finishInputKill();
    /** Where the spotter's Hold and Kill are (universe, channel), for the
     *  input thread's own path (HazardFastPath); invalid universe: none. */
    void setHazardControls(quint32 holdUniverse, quint32 holdChannel,
                           quint32 killUniverse, quint32 killChannel);
    /** Why the Board operator's hazards may not be armed now, whatever arms
     *  them (the desk's Arm, a phone of theirs): this computer's Hazard kill
     *  is set but nobody can press it (DeskRecord). Empty: they may. Arming
     *  with no way to kill at once is never offered. Any thread. */
    void setArmRefusal(const QString &why);
    QString armRefusal() const;
    /** Quiescence before the keeper goes (second review N4): the input
     *  threads' path detached (a feed in flight waited for), every list's
     *  signals let go, and the fire layers closed and cleared. Called by
     *  ~Doc before the keeper is deleted, and by the destructor. */
    void shutdownHazards();
    /** What hazard @p fixtureId sends now (granted and its gate open); empty
     *  when it is at safe. Main thread. */
    QByteArray hazardOutput(quint32 fixtureId) const;
    /** Every hazard safe and disarmed, for @p why ("the emergency stop").
     *  Logged when anything was armed, held or out. Any thread. */
    void disarmHazards(const QString &why);

    /** A hand on a hazard's channel -- a Level slider, the Simple Desk --
     *  while it is held safe: handHeldOnHazard() says why it stays dark,
     *  at most once every few seconds per hazard. Nothing for a light, or
     *  a hazard that is out. Main thread. */
    void noteHandOnHazard(quint32 fixtureId);
    /** The hazards some scene sets above off (a cue's, a VC button's):
     *  what the spotter has to let fire. Main thread. */
    QList<quint32> hazardsCued() const;
    /** "3 hazards stay off until the spotter arms them — Show Review lists
     *  them" for a show just loaded with hazards its scenes fire; empty
     *  without. */
    QString hazardLoadNotice() const;

    /** A GO a few frames on: which hazards its cue reached while not let
     *  fire -- skipped (main thread). Cleared by a GO that skips none, a
     *  stop, a mode change, another show. */
    QList<quint32> hazardsSkipped() const { return m_hazardsSkipped; }
    /** "CO2 jet skipped — not held", "Hazer skipped — not armed", two or
     *  more joined; empty when none was. For the footer. */
    QString hazardSkippedText() const;
    /** What the last GO left out, for the hazard's own row: "Didn't fire in
     *  cue 3.0.1: Dana wasn't holding" -- as it stood when the cue was
     *  reached, whatever they do since. Until the next GO; empty for one that
     *  wasn't skipped. Main thread. */
    QString hazardSkippedWhy(quint32 fixtureId) const { return m_hazardSkippedSaid.value(fixtureId); }

    enum HazardState { NoHazards, HazardsDisarmed, HazardsArmed, HazardsHeld };
    /** What the footer chip says: none in the show, SAFE, ARMED (some
     *  Running one has every arm it needs: anyHazardArmed()), HELD (the
     *  Hold is down; HELD wins over ARMED). */
    HazardState hazardState() const;
    /** "Hazards: SAFE" / "ARMED" / "HOLD DOWN" / "ACTIVE" (coming out
     *  now), "Hazards: ARMED · HOLD DOWN",
     *  "Hazards: waiting for Spotter 2" once one of two has armed (never
     *  SAFE then, nor with a standby call up),
     *  then " · " and hazardCallText(), hazardCutText() and
     *  hazardSkippedText(), each when there is one; empty with no hazard.
     *  @p compact: the call and the cut in a few words, for the footer
     *  ("Call CO2 jet: standby", "CO2 jet READY", "CO2 jet REFUSED: let go,
     *  press again", "CO2 jet CUT"); the full words are its tooltip. */
    QString hazardChipText(bool compact = false) const;
    /** The names of the hazards coming out now (hazardLive()), in the rig's
     *  order: what "ACTIVE" says. Main thread. */
    QStringList hazardsOutNow() const;
    /** When each hazard was last sent today, by whom it was cleared, and why a
     *  later cue left it out. Main thread. */
    HazardSentToday *sentToday() const { return m_sentToday; }
    /** Step @p step of @p chaserId lays @p fixtureId on (tracked in or its own). */
    bool cueSetsHazard(quint32 chaserId, int step, quint32 fixtureId) const;
    /** The footer chip's lines, longest first, each shorter than the one
     *  before; the last is never more than "Hazards: CO2 jet REFUSED"
     *  (the state word always kept), so the chip shortens before the
     *  footer drops it. */
    QStringList hazardChipVariants() const;
    /** The call state that matters most now, over every Burst hazard:
     *  REFUSED, then CUT, then READY, then STANDBY; NoCall when none.
     *  @p names: the hazards in that state. */
    enum CallLook { LookNone, LookStandby, LookReady, LookRefused, LookCut };
    CallLook hazardCallLook(QStringList *names = nullptr) const;
    /** The state word of a look ("STANDBY", "READY", "REFUSED", "CUT") */
    static QString callLookWord(CallLook look);
    /** A Burst hazard's standby call (board Q402 A): none, STANDBY (the
     *  call shown, its Hold not down since), READY (pressed after the
     *  call: the GO fires it), REFUSED (the Hold was already down when the
     *  call came: let go and press again). */
    HoldCall hazardHoldCall(quint32 fixtureId) const;
    /** The Burst hazards called now (the next cue fires them), in order */
    QList<quint32> hazardsCalled() const;
    /** "Call: CO2 jet spotter, standby — press and hold Hazard hold", "CO2 jet
     *  spotter READY — fires with the GO", "Call: CO2 jet spotter — Hazard
     *  hold was down before the call — let go and press again"; several
     *  hazards in one state named together. Empty: no call. */
    QString hazardCallText(bool compact = false) const;
    /** Let go mid-cue with "Spotter may resume" off: cut for the rest of
     *  its cue's span (main thread) */
    bool hazardCutBySpotter(quint32 fixtureId) const;
    /** Let go mid-cue in a cue with "Spotter may resume": off now, a fresh
     *  press of Hazard hold fires it again (main thread) */
    bool hazardResumable(quint32 fixtureId) const;
    /** Board Q404 B: cut at its cue's Burst limit -- the limit, ms; 0 when
     *  not (main thread) */
    uint hazardCutAtLimit(quint32 fixtureId) const;
    /** "10 s", "0.4 s" */
    static QString limitText(uint ms);
    /** "CO2 jet cut by its spotter — stays off until the next standby
     *  call"; empty when none is */
    QString hazardCutText(bool compact = false) const;
    /** Work out the call again now (it follows every step, GO, LOAD, edit
     *  of the show and change of the rig by itself). Main thread. */
    void updateHazardCall();

    /** The hazard log, oldest first, each line with its time: every fire,
     *  skip, arm, kill and disarm this session (at most kHazardLogLines).
     *  Each line goes to the app's log too (qInfo, "hazard:"; kept in
     *  ~/qlcconsole.log with --log), and to the Teaching show's GO log. */
    QStringList hazardLog() const { return m_hazardLog; }
    static const int kHazardLogLines = 500;

    /** The Park changed (ProgrammerController::parkChanged()): Park wins
     *  over every hold here -- a stop's, an edit's, a Back's -- and over
     *  the hazards' hold, so a parked fixture is let go of by each. Main
     *  thread. */
    void parkChanged();

    /** A Show-only channel's safe value: 0 for an intensity channel, and
     *  where nothing drives it (FixtureRest::restValue()) for the rest: a
     *  laser, fogger or hazer all 0, a gobo or colour wheel open. */
    static uchar safeValue(const Fixture *fx, quint32 channel);
    /** The safe values of one universe's Show-only channels (UNIVERSE_SIZE
     *  bytes, 0 elsewhere) -- what rebuild() hands it */
    QByteArray safeValuesFor(quint32 universe) const;
    /** What Blackout cut may come back: a GO, or a cue picked in Design.
     *  Nothing while Blackout is on. */
    void endBlackoutCut();
    /** One universe's Universe::BlackoutRule per channel: lasers and
     *  hazards off (@p safe: at what value), machinery left alone, and the
     *  fixture each belongs to (@p units) */
    QByteArray blackoutRulesFor(quint32 universe, QByteArray *safe, QVector<quint32> *units) const;
    /** Q326: one universe's Show-only pan and tilt channels
     *  (FixtureRest::holdsPosition(); one byte each, 1 where it is) --
     *  what the emergency stop holds where they are */
    QByteArray positionsFor(quint32 universe) const;

    /** The channel indices of @p fx a rule of @p rule covers (see above) */
    static QList<quint32> coveredChannels(const Fixture *fx, Fixture::OutputRule rule);

    /** A short plain-words line per rule set, for tooltips and badges:
     *  "Ignores Blackout, Grand Master" etc. Empty for none. */
    static QString describe(Fixture::OutputRules rules);

    /** A fixture's Show-only channels marked where it is now, at once.
     *  Doc::applyFixtureToUniverses() calls it before a Show-only fixture's
     *  defaults are written (R9-2), so none of them is ever sent. */
    void markNow(quint32 fixtureId);

signals:
    /** The Show-only fixtures, or why they are held, changed */
    void showOnlyChanged();
    /** The emergency stop struck, starting session @p epoch (the Simple
     *  Desk lets go of what was not moved since; the programmer ends its
     *  focus tools, E9). Emitted on the thread that struck it. */
    void emergencyStopStruck(quint32 epoch);
    /** emergencyStopped() went false: the first GO after the stop (not a
     *  timecode or other automatic one), a new session (Operate, Blind
     *  ending in Operate, a show loaded) or the show cleared. On the main
     *  thread. The pad's red follows it (PadRun::stopEnded()): the pad and
     *  the footer read one source. */
    void emergencyStopEnded();
    /** holdStageMachinery() held, or let go of, the machinery. On the main
     *  thread. */
    void stageMachineryChanged();
    /** setDeskLevels() changed something. Main thread. */
    void deskLevelsChanged();
    /** A hazard's arming, hold, list or skips changed. Main thread. */
    void hazardsChanged();
    /** hazardPicture() changed for a hazard. Main thread. */
    void hazardPictureChanged();
    /** A line was added to hazardLog() (with its time). Main thread. */
    void hazardLogged(const QString &line);
    /** noteHandOnHazard(): why it stays dark. Main thread. */
    void handHeldOnHazard(const QString &why);

private:
    void scheduleRebuild();
    /** A new live session (E2): Operate, All Off, a show loaded or cleared */
    void startSession();
    void pushPolicy();
    /** Every universe told whether the show may drive its Show-only
     *  channels (Universe::setShowOnlyLive(): Operate) */
    void pushShowOnlyLive();

    Doc *m_doc;
    bool m_pending = false;
    int m_count = 0;
    OnAtOpenWhen m_onAtOpenWhen = defaultOnAtOpenWhen();
    bool m_blindHoldsExempt = defaultBlindHoldsExempt();
    /** OnAtOperate: Operate has been entered since the show was opened */
    bool m_seenOperate = false;
    QList<quint32> m_showOnly;
    HeldBy m_lastHeldBy = NotHeld;
    /** The session the last emergency stop started (0: none) */
    std::atomic<quint32> m_stopEpoch { 0 };
    /** Where each Show-only fixture's channels are marked (absolute base,
     *  channel count) */
    QHash<quint32, QPair<quint32, quint32> > m_showOnlyAt;
    /** ...and in which mode (a mode change takes fresh marks: R8-3) */
    QHash<quint32, const class QLCFixtureMode *> m_showOnlyMode;
    int m_rebuilds = 0;
    class QTimer *m_rebuildTimer = nullptr;

    /** Stage machinery (FixtureRest::freezesOnStop()) as the rig is now:
     *  worked out on the main thread (rebuild(), a stop there), read by a
     *  stop from any thread. */
    struct Machine
    {
        quint32 fixture = 0;
        quint32 base = 0;       //!< absolute address (universe << 9 | address)
        quint32 channels = 0;
        bool showOnly = false;
        Fixture::Behaviour behaviour = Fixture::MachineryBehaviour;
        /** On when not in use: its full goes out after the faders (never
         *  in the pre-Grand-Master values), so it is read from what is sent */
        bool onAtOpen = false;
        /** Per channel, 1 where it is intensity (HTP): a Show-only one's
         *  hold there is let go at the GO, as a 0 is no write there */
        QByteArray intensity;
    };
    QVector<Machine> machinesNow() const;
    /** What each of @p machines has on the output now (the faders' last
     *  frame, before the Grand Master), and the levels holding it there */
    QHash<quint32, QByteArray> capture(const QVector<Machine> &machines,
                                       QList<OutputLayer::Level> *levels) const;
    static QList<OutputLayer::Level> levelsOf(const QHash<quint32, QByteArray> &held);
    bool isParked(quint32 fixtureId) const;
    /** The hazards read again as the rig and the Park are now (main
     *  thread), then applyHazards() */
    void layHazards();
    /** The three layers laid from the hazards and the grants: the
     *  passthrough held first, then safe everywhere, then the grants. Main
     *  thread (and stops on any thread). */
    void applyHazards();
    /** A list's step changed (any thread): its grant closed now, the new
     *  step granted on the main thread with the Hold / arming / Blind as
     *  they are at this moment. Also a list stopped (@p step -1). */
    void hazardStepReached(class Chaser *chaser, int step);
    /** A step no GO brought (not run-stamped) that sets a hazard: said on
     *  the footer, "skipped — fire it from Run"; nothing is granted or closed
     *  (main thread, once per list however fast it steps). */
    void noteUnrunStep(quint32 chaserId);
    /** The grants worked out again from every running list's step and what
     *  each step was reached with (main thread); @p stepped: the list whose
     *  step this is for, whose skips the footer says. */
    void grantHazards(quint32 stepped);
    /** hazardSkippedWhy(): why one is left out (m_hazardSkippedBurst's
     *  numbers) of cue @p cue, and the spotters it waited for. */
    QString skippedWhyText(int why, const QString &cue, const QList<quint32> &missing = QList<quint32>()) const;
    /** Step @p step's fade in, as the chaser plays it (ms) */
    uint stepFadeMs(const class Chaser *c, int step) const;
    /** What step @p step of list @p chaserId sets the hazards to */
    QHash<quint32, QByteArray> hazardStepLevels(quint32 chaserId, int step) const;
    /** Every grant taken back now (an edit pick, Design, a Kill, a stop). */
    void revokeHazards();
    /** Each hazard's output now, compared with the last: every change logged */
    /** @p reached: a cue was, so what stays on is on in that one too */
    void logHazardOutputs(const QString &why, bool reached = false);
    /** One line in the hazard log (queued to the main thread) */
    void logHazard(const QString &line);
    void emitHazardsChanged();
    /** The rig's guesses changed (a laser class, a scenery, a symbol) */
    void guessesChanged();
    void watchChaser(class Chaser *chaser);
    void emitMachineryChanged();
    std::atomic<quint32> m_stopAllCount { 0 };
    mutable QMutex m_machineMutex;
    QVector<Machine> m_machines;
    /** What is held now: fixture -> its channels' values (guarded) */
    QHash<quint32, QByteArray> m_machineHeld;
    /** The machines held (guarded): what a release lets go of */
    QVector<Machine> m_machinesHeld;
    /** Counts holds and releases (guarded): a GO's late release lets go
     *  only of the hold it found */
    quint32 m_machineGen = 0;
    /** The held levels on the output (non-Show-only machinery) */
    std::unique_ptr<OutputLayer> m_machineLayer;
    /** Q350, held while editing (guarded by m_machineMutex): fixture ->
     *  the values held on the output, and where the cue in edit puts it */
    QHash<quint32, QByteArray> m_editHeld;
    QHash<quint32, QByteArray> m_editDrawn;
    /** releaseMachineryForEdit(keepDrawn): fixture -> where it is drawn,
     *  and where it was; over once it is anywhere else (main thread) */
    QHash<quint32, QPair<QByteArray, QByteArray> > m_restDrawn;
    /** Every patched machine (rebuild()), and the wait for a preview to put
     *  one somewhere else on the plot (main thread) */
    QSet<quint32> m_machineIds;
    QTimer *m_previewedTimer = nullptr;
    size_t m_previewedSeen = 0;
    /** What the universes hold on @p fixture's channels now */
    QByteArray machineLevels(const Fixture *fixture) const;
    void forgetDrawnMachinery();
    void checkPreviewedMachinery();
    std::unique_ptr<OutputLayer> m_editLayer;
    /** What the Simple Desk holds (main thread) */
    QMap<uint, uchar> m_deskLevels;
    /** The machinery among it (guarded by m_machineMutex): fixture ->
     *  channel -> value */
    QHash<quint32, QMap<quint32, uchar>> m_deskMachines;
    /** One-shots held by a Back until the next GO (guarded) */
    QHash<quint32, QByteArray> m_backHeld;
    quint32 m_backGen = 0;
    /** noteBack() this turn of the event loop (guarded by m_machineMutex) */
    std::atomic<bool> m_backFresh { false };
    std::unique_ptr<OutputLayer> m_backLayer;
    struct Hazard
    {
        quint32 base = 0;       //!< absolute address (universe << 9 | address)
        quint32 channels = 0;
        bool burst = true;
        /** Not a Burst, and its spotters must hold too (SpotterPlan::mustHold) */
        bool mustHold = false;
        /** Parked: held at off, never let fire (Park wins, at off) */
        bool parked = false;
        /** The holds it answers to, one bit each (1 << hold): a Burst's
         *  holds, a Running one's arms -- every one of its spotters' (H1).
         *  Bit 0 the Board operator; kNeverHold's for a spotter with no
         *  hold or an empty list: never all held, never fires. */
        quint32 holds = 1;
        /** Its type row's Burst limit, ms (H3; 0: none, the cue's alone) */
        uint typeLimitMs = 0;
        /** What turns each channel off: 0, or its definition's off value */
        QByteArray off;
        QString name;
    };
    Hazard hazardOf(const Fixture *fx) const;
    /** One fixture added or changed: its hold laid now, not after the
     *  event loop (a repatch mid-show, a show straight into Operate) */
    void layHazardNow(quint32 fixtureId);
    /** The absolute addresses the passthrough is kept off (apply mutex) */
    QSet<quint32> m_passHeld;
    bool m_passForce = false;
    /** Every hazard (written on the main thread, guarded by m_hazardMutex) */
    QHash<quint32, Hazard> m_hazards;
    QList<quint32> m_hazardOrder;
    /** How each running list's current step was reached (guarded) */
    /** Hold 0: this computer's Hazard hold; 1..kMaxSpotters: spotters'
     *  (board Q403 A) */
    static constexpr int kHolds = kMaxSpotters + 2;
    /** The hold of a spotter with none of its own (safety review S3): never
     *  held, so its hazards never fire */
    static constexpr int kNeverHold = kMaxSpotters + 1;
    /** A press after a call (board Q402 A), per hazard: the cue it was
     *  called for (only that cue fires on it) and, for each of its holds
     *  that has pressed since the call, the let-go count it was made under
     *  (safety re-review N1): any let-go of that hold since spends it.
     *  READY when every hold of the hazard has a press standing. */
    struct Press
    {
        quint32 cue = 0xFFFFFFFF;
        quint32 mask = 0;
        quint32 gen[kHolds] = {};
    };
    struct Reach
    {
        int step = -1;
        /** Each hold, as the step was reached */
        bool held[kHolds] = {};
        /** Each arm, as the step was reached (0: the Board operator's) */
        bool armed[kHolds] = {};
        /** The Kill count as it was reached (safety re-review S2): a Kill
         *  since -- the input thread's too -- grants nothing from it */
        quint32 killGen = 0;
        bool blind = false;
        quint32 epoch = 0;
        /** Board Q402 (safety review B1/S1): what the Hold counted for as
         *  it was reached -- each press for a call, with the cue it was
         *  called for (it counts only for that cue) -- and the Bursts the
         *  list's step before was granted (its span going on; empty when
         *  that step was never granted). The let-go count then. */
        QHash<quint32, Press> press;
        QSet<quint32> spanCarry;
        /** Each hold's let-go count then */
        quint32 letGo[kHolds] = {};
        /** Which reach this is: a step reached again is another */
        quint32 serial = 0;
        /** Worked out once, by its first grant: which Bursts it granted */
        bool decided = false;
        QSet<quint32> granted;
    };
    QHash<quint32, Reach> m_reach;
    /** The lists whose step grants something now (guarded): only their
     *  steps close the gates (an effect chaser stepping elsewhere does not) */
    QSet<quint32> m_granting;
    /** refreshRunLists(): a Run list's chaser -> the chaser holding its
     *  stamp (m_hazardMutex; a removed one leaves at once). */
    QHash<quint32, class Chaser *> m_runLists;
    QSet<quint32> m_unrunPending;
    /** What the grants lay (guarded): fixture -> values */
    QHash<quint32, QByteArray> m_burstGrant, m_runningGrant;
    /** A Running grant's fade: from what the step before laid, over the
     *  step's own fade (guarded) */
    QHash<quint32, QByteArray> m_runningFrom;
    QHash<quint32, uint> m_runningFadeMs;
    /** What each layer last laid (apply mutex): unchanged, untouched (N8) */
    QList<OutputLayer::Level> m_lastSafe;
    HazardSentToday *m_sentToday = nullptr;
    /** What went out last, for the log (main thread) */
    QHash<quint32, QByteArray> m_lastOut;
    mutable QMutex m_hazardMutex;
    /** One applyHazards() at a time, so the layers are laid in order */
    QMutex m_hazardApplyMutex;
    /** One hold: this computer's Hazard hold (0) or a spotter's (board
     *  Q403 A). The flags are read on any thread; down and shown on the
     *  main thread. */
    struct HoldLine
    {
        std::atomic<bool> held { false };
        /** After a disarm or a lapse: a hold already down counts once let
         *  go of */
        std::atomic<bool> needsRelease { false };
        /** Every let-go, the input thread's too (HazardFastPath): a step
         *  reached held whose grant comes after a let-go grants no Burst
         *  (safety review S1) */
        std::atomic<quint32> letGoGen { 0 };
        /** A phone's lease (FaderGate::lease; kLeaseLapsed: none, closed) */
        std::atomic<qint64> lease { FaderGate::kLeaseLapsed };
        /** As the log last said it (main thread) */
        bool shown = false;
        /** Down or up, as the device / phone has it (main thread): a press
         *  is fresh only from up */
        bool down = false;
        /** The hold's gate (its Burst hazards) */
        FaderGate gate;
        /** The same with no Burst limit's deadline: a hazard its spotters
         *  must hold is out as long as they do, whatever limit a Burst
         *  beside it has */
        FaderGate keepGate;
        /** The let-go count as the main thread last saw it: one more is a
         *  let-go only the input thread saw (applyHazardHold()) */
        quint32 letGoSeen = 0;
        /** H1: a spotter's phone arming their Running hazards, with a
         *  lease of its own (hold 0's arm is m_hazardArmed, the desk's) */
        std::atomic<bool> armed { false };
        std::atomic<qint64> armLease { FaderGate::kLeaseLapsed };
        FaderGate armGate;
        /** The phones' fast path: the connection that pressed this hold and
         *  the one that armed it (0: none, or not a phone) -- the network
         *  thread acts on their word alone. Set by the main thread before
         *  the lease opens; cleared when it lets go / disarms. */
        std::atomic<quint64> holdPhone { 0 };
        std::atomic<quint64> armPhone { 0 };
        /** Let go of / disarmed on the network thread, not yet finished on
         *  the main thread (finishPhoneWork()) */
        std::atomic<bool> phoneLetGo { false };
        std::atomic<bool> phoneDisarmed { false };
        /** The hand's own gates (setHandLevel()): this hold down under the
         *  very let-go count the hand raised it at, this arm on */
        std::atomic<quint32> handGen { 0 };
        FaderGate handGate;
        FaderGate handArmGate;
    };
    HoldLine m_holds[kHolds];
    /** H1: one fire layer per kind and set of holds, its gate open only
     *  while every one of them is (FaderGate::also). Made when a set is
     *  first needed and kept until shutdown -- a fader may still read its
     *  gate -- so there are only as many as the show's distinct lists.
     *  Guarded by m_hazardApplyMutex. */
    /** What opens a hazard: every hold (Burst), every arm (Running), or
     *  every arm and every hold (ArmAndHold: SpotterPlan::mustHold) */
    enum GateKind { BurstGates, RunningGates, ArmAndHoldGates };
    static GateKind gateKind(const Hazard &h)
    {
        return h.burst ? BurstGates : h.mustHold ? ArmAndHoldGates : RunningGates;
    }
    struct GateSet
    {
        GateKind kind = BurstGates;
        /** The hand's (setHandLevel()), not a cue's */
        bool hand = false;
        quint32 mask = 0;
        FaderGate gate;
        const FaderGate *others[2 * kHolds] = {};
        /** Declared after the gate: gone before it */
        std::unique_ptr<OutputLayer> layer;
        QList<OutputLayer::Level> last;
    };
    std::vector<std::unique_ptr<GateSet> > m_gateSets;
    /** The set for @p kind and @p mask, made now if new (apply mutex) */
    GateSet *gateSet(GateKind kind, quint32 mask, bool hand = false);
    /** Whether every gate of @p mask is open now (any thread) */
    bool gatesOpen(GateKind kind, quint32 mask) const;
    /** A hold let go: what its spotter must hold (mustHold) goes, and stays
     *  off until the next step that sets it (main thread) */
    void takeBackHold(int hold);
    std::atomic<bool> m_hazardArmed { false };
    std::atomic<bool> m_rehearsing { false };      ///< setRehearsing()
    std::atomic<bool> m_lockedOut { false };       ///< setHazardLockout()
    QString m_armRefusal;                          ///< setArmRefusal(), under m_armRefusalMutex
    mutable QMutex m_armRefusalMutex;
    /** No run fires, arms or calls anything now */
    bool nothingFires() const
    {
        return m_rehearsing.load(std::memory_order_acquire) || m_lockedOut.load(std::memory_order_acquire);
    }
    /** Design: a run's step reaches no hazard and calls no spotter, armed
     *  or not (arming stays allowed: it is theirs, for the run to come) */
    std::atomic<bool> m_design { true };
    bool noRunFires() const { return m_design.load(std::memory_order_acquire) || nothingFires(); }
    /** ShowMode, moved on in changeFiring() with what follows from it */
    std::atomic<int> m_showMode { int(ShowMode::Design) };
    /** What each hazard starts as, where the show says so (m_hazardMutex) */
    struct StartsAs
    {
        bool rehearsalSet = false, operateSet = false;
        Firing rehearsal = Firing::Dry, operate = Firing::Dry;
    };
    QHash<quint32, StartsAs> m_startsAs;
    /** Switched for the moment (m_hazardMutex) */
    QHash<quint32, Firing> m_firingNow;
    /** Those switched from dry to Live since the mode began */
    QSet<quint32> m_madeLive;
    /** What every dry hazard would send, as last said (main thread) */
    QHash<quint32, QByteArray> m_dryOut;
    Firing defaultStartsAsLocked(quint32 fixtureId, ShowMode mode) const;
    Firing startsAsLocked(quint32 fixtureId, ShowMode mode) const;
    bool dryLocked(quint32 fixtureId) const;
    /** The hazards dry now */
    QSet<quint32> dryOnesLocked() const;
    /** After a change of anything dryLocked() goes by: each of @p wasDry that
     *  is Live now has no grant, no reach and no press left from before, and
     *  a hand on one now dry goes. */
    void settleFiringLocked(const QSet<quint32> &wasDry);
    /** Make @p change to what dryLocked() goes by, and lay what follows
     *  before anything else can fire (main thread) */
    void changeFiring(const std::function<void()> &change, const QString &why);
    /** The mode as the Doc has it now: what was switched for the moment goes */
    void followShowMode();
    /** What hazard @p fixtureId is granted and let send, dry or not */
    QByteArray grantedOutputLocked(quint32 fixtureId) const;
    /** hazardPicture()'s levels, by hazard; main thread */
    QHash<quint32, QByteArray> m_picture;
    std::atomic<bool> m_picturePending { false };
    /** Into Operate, from Design or from Rehearsal: everything disarmed */
    void disarmForShow();
    /** updateHazardPicture() soon, once for a burst of changes. Any thread. */
    void scheduleHazardPicture();
    /** Every Kill, the input thread's (HazardFastPath) and the main
     *  thread's: a step reached before one grants nothing after it */
    std::atomic<quint32> m_killGen { 0 };
    /** Kills asked (the input thread's and killHazards()'s) and finished
     *  (killHazards() done, every hold and arm let go): every fire gate is
     *  shut while they differ (R1, F1, F4) */
    std::atomic<quint32> m_killsAsked { 0 };
    std::atomic<quint32> m_killsDone { 0 };
    /** finishInputKill() is queued and has not begun */
    std::atomic<bool> m_inputKillQueued { false };
    /** The desk's arm was on when the input thread's Kill cleared it (N3) */
    std::atomic<bool> m_armedAtKill { false };
    /** When a Kill was last logged: the slow path's second call for the
     *  same press adds no "nothing was armed" line (N3) */
    QElapsedTimer m_killLogged;
    /** The plans handed out (SpotterPlan::generation) */
    quint64 m_planGen = 1;
    /** The step epoch: moved on by every step that closes a grant, a Kill,
     *  a stop; the grant is open only while m_hazardGrant equals it */
    std::atomic<quint32> m_hazardStep { 1 };
    std::atomic<quint32> m_hazardGrant { 0 };
    std::unique_ptr<OutputLayer> m_hazardLayer;
    /** One Burst hazard's call and span (board Q402 A; m_hazardMutex) */
    struct HoldState
    {
        bool called = false;        //!< the next cue fires it
        quint32 calledFor = 0xFFFFFFFF; //!< the cue that call is for
        /** The holds that were down as it was called (H1: each of its
         *  spotters'): REFUSED until each of them has been let go */
        quint32 refused = 0;
        bool cut = false;           //!< let go mid-span, may not resume
        /** Board Q404 B: how long its output has been up in its span (ms,
         *  plus since upSince while up; -1: down), and the limit it was cut
         *  at (0: not cut at a limit) */
        qint64 upMs = 0;
        qint64 upSince = -1;
        uint cutLimit = 0;
        quint32 spanCue = 0xFFFFFFFF; //!< the cue that fired it (its span)
    };
    QHash<quint32, HoldState> m_holdStates;
    /** Each press after a call: hazard -> its Press; a step's Reach takes
     *  a copy (m_hazardMutex). Any let-go since -- the input thread's too,
     *  which the main thread may never see as a 0 -- spends that hold's. */
    QHash<quint32, Press> m_press;
    /** A press still standing for hazard @p id: every one of its holds
     *  pressed after its call, and no let-go of any of them since
     *  (m_hazardMutex held) */
    bool pressStands(quint32 id) const;
    bool m_callPending = false;
    /** The holds hazard @p hazardId answers to (m_hazardMutex held) */
    quint32 holdsOf(quint32 hazardId) const { return m_hazards.value(hazardId).holds; }
    /** Whether every hold of @p mask is down (main thread) */
    bool allDown(quint32 mask) const;
    /** The holds of @p mask that are down (main thread) */
    quint32 downOf(quint32 mask) const;
    /** Whether hazard @p hazardId's spotters all hold their holds down
     *  (main thread, m_hazardMutex held) */
    bool spotterDown(quint32 hazardId) const { return allDown(holdsOf(hazardId)); }
    /** Hold @p hold down or let go (main thread) */
    void applyHazardHold(int hold, bool down);
    /** "Hazard hold", "the SL pyro phone" */
    QString holdName(int hold) const;
    /** "Hazard hold and the SL pyro phone": every hold of @p mask */
    QString holdsName(quint32 mask) const;
    /** The words an older build is given for a list it cannot hold
     *  (untranslated: read back on load, safety re-review S1) */
    static QString noSpotterWords() { return QStringLiteral("(no spotter: never fires)"); }
    static QString allOfWords() { return QStringLiteral("All of: "); }
    /** A name made unique in @p plan ("SL pyro (2)") */
    static QString uniqueName(const SpotterPlan &plan, const QString &name);
    /** Every name of @p plan made a spotter's own (unique, not reserved) */
    static void fixNames(SpotterPlan &plan);
    /** Spotter @p id's hold: 0 the Board operator, 1..kMaxSpotters a
     *  named one's, kNeverHold for none */
    int holdOfSpotter(quint32 id) const;
    /** The spotter whose hold is @p hold, kNoSpotter for none */
    quint32 spotterOfHold(int hold) const;
    /** The show's spotters and lists (saved with the show; main thread) */
    SpotterPlan m_plan;
    /** H3: the show's hazard type rows, by key, and their order (written on
     *  the main thread, read from any under m_typeMutex) */
    QHash<QString, HazardType> m_types;
    QStringList m_typeOrder;
    mutable QMutex m_typeMutex;
    quint64 m_typesGen = 1;
    /** The rows set, every hazard laid again (main thread). @p pin: every
     *  unit that would lose a protection keeps it (keepRowProtections());
     *  false while loading.
     *  False, the rows as they were, with @p why: a venues file that could
     *  not be written. */
    bool applyTypes(const QList<HazardType> &types, bool disarm, bool pin, QString *why);
    /** The one pin: @p fx no longer has @p row as it did (removed, loosened,
     *  its definition or mode changed, its venue switched); it keeps the
     *  row's kind (Behaves as, in the show (@p inShow) and every venue's
     *  stored copy), Burst limit and LSO wherever it would lose them.
     *  False, with @p why, when the venues file could not be written. */
    bool keepRowProtections(const Fixture *fx, const HazardType &row, Fixture::Behaviour kindBefore, bool inShow,
                            bool refuseOnWriteFailure, QString *why);
    /** @p fx made only ever stricter: kind (a hazard kind; -1 none), its
     *  kept limit the shorter, its LSO on. Whether anything changed. */
    static bool tighten(Fixture *fx, Fixture::Behaviour kind, uint limitMs, bool lso);
    /** Every venue's stored copy of house fixture @p id through @p edit
     *  (true: it changed); how many, -1 when the venues file could not be
     *  written (the copies changed in memory, written on the next save) */
    int rewriteStoredCopies(quint32 id, const std::function<bool(Fixture *)> &edit,
                            const QString &onlyVenue = QString());
    /** Cached away readings are retired only when no operation is using
     *  them (m_awayDepth 0): an AwayHold for each operation */
    struct AwayHold
    {
        const OutputRuleKeeper *k;
        explicit AwayHold(const OutputRuleKeeper *keeper) : k(keeper) { ++k->m_awayDepth; }
        ~AwayHold() { if (--k->m_awayDepth == 0) k->flushAwayCache(); }
        AwayHold(const AwayHold &) = delete;
        AwayHold &operator=(const AwayHold &) = delete;
    };
    mutable int m_awayDepth = 0;
    mutable QSet<QByteArray> m_awayStale;
    mutable QList<std::shared_ptr<Fixture> > m_awayGrave;
    void flushAwayCache() const;
    /** Clears still to be undone (their records follow venue renames) */
    QList<std::weak_ptr<UnitKeep> > m_clearRecords;
    struct AwayEntry { std::shared_ptr<Fixture> fx; int defs = -1; };
    /** The away house fixtures as read (main thread), by their XML, with
     *  how many definitions there were when each was read */
    mutable QHash<QByteArray, AwayEntry> m_awayCache;
    const Fixture *awayFixture(const QByteArray &xml) const;
    /** Every venue's stored copy of each house fixture away (several per id) */
    QList<const Fixture *> awayFixtureCopies() const;
    /** Units with a row (in the show and away): the row and their kind, so
     *  one that leaves it keeps its protections (pinTypeLeavers()) */
    struct Typed { HazardType row; int kind = 0; };
    QHash<quint32, Typed> m_typedKind;
    void pinTypeLeavers();
    bool m_pinningLeavers = false;
    /** Every venue's stored copy of house fixture @p id set to @p kind by
     *  hand (and the venues saved); how many, -1 when the venues file could
     *  not be written (nothing changed) */
    int pinStoredCopies(quint32 id, Fixture::Behaviour kind, uint limitMs, bool lso);
    /** setSpotterPhones(): the named spotters with a phone here now (main thread) */
    QHash<quint32, qint64> m_phonesHere;
    int m_phoneLapseMs = int(kPhoneLapseMs);
    class QTimer *m_phoneLapse = nullptr;
    bool m_rotationUnsaved = false;
    bool m_identityMadeAtLoad = false;
    bool m_spottersLost = false;
    /** The hazards that has been done for: one given its spotters since keeps them */
    QSet<quint32> m_spottersLostFor;
    QString m_copyShowId;
    QHash<quint32, QString> m_copyTokens;
    /** Named spotter id -> its hold (1..kMaxSpotters), kept while they are
     *  in the show: a spotter added or removed never moves another's */
    QHash<quint32, int> m_holdOfSpotter;
    /** The holds given out again for m_plan: who keeps theirs keeps it,
     *  a hold freed or newly given starts let go (main thread) */
    void assignHolds();
    /** One hold line back to rest: not held, no lease, no arm, its presses
     *  spent */
    void resetHoldLine(int hold);
    /** A spotter's arm went off (a disarm from the phone, a lapse): what it
     *  let on is taken back (main thread) */
    void takeBackArm(int hold);
    /** Leases that ran out, let go on the main thread (board Q403 A) */
    void checkLeases();
    /** What the phones' fast path left to do here: each let-go and disarm
     *  taken there logged, its calls and grants worked out (main thread;
     *  run first by every call that changes a hold or an arm) */
    void finishPhoneWork();
    /** A phone's KILL taken on the network thread, finished (main thread) */
    void finishPhoneKill(quint32 spotter, bool noPin);
    /** The phones of @p spotters (every phone when @p all) may KILL from
     *  the network thread no more, at once (a QR reissued, a spotter
     *  removed, another show); the web layer's next poll says who may */
    void forgetPhoneKillers(const QSet<quint32> &spotters, bool all);
    /** phoneLetGo() / phoneDisarm() for hold @p hold, any thread */
    void phoneLetGoHold(int hold, quint64 phone);
    void phoneDisarmHold(int hold, quint64 phone);
    void postPhoneWork();
    /** The phones that may KILL from the network thread, each with its
     *  spotter (guarded by m_phoneMutex) */
    QHash<quint64, quint32> m_phoneKillers;
    /** Those of m_phoneKillers paired but not unlocked (board Q443 A) */
    QSet<quint64> m_phoneKillersNoPin;
    mutable QMutex m_phoneMutex;
    /** A finishPhoneWork() is queued already */
    std::atomic<bool> m_phoneWorkPosted { false };
    QTimer *m_leaseTimer = nullptr;
    /** The Burst limit of cue @p cueId, ms (the default for none) */
    uint burstLimitMs(quint32 cueId) const;
    QTimer *m_burstLimitTimer = nullptr;
    /** The earliest Burst limit due, on the output's thread (FaderGate::
     *  deadline; -1: none), with a little grace: the main thread's timer
     *  cuts first, this holds if it is late (safety re-review S-c) */
    std::atomic<qint64> m_burstDeadline { -1 };
    static constexpr qint64 kBurstDeadlineGraceMs = 250;
    /** Each Reach's own number (safety re-review S-b) */
    quint32 m_reachSerial = 0;
    /** The hazards the Simple Desk holds off (m_hazardMutex), and the last
     *  step reached when it took or let go of each: only a later one fires
     *  it again */
    QSet<quint32> m_deskOff;
    QHash<quint32, quint32> m_deskOffSerial;
    /** Those of m_deskOff the desk holds at 0; the rest the hand has */
    QSet<quint32> m_deskZero;
    /** m_deskOff worked out again (m_hazardMutex held); true: it changed */
    bool retakeDeskLocked();
    /** What the hand has up (m_hazardMutex): hazard -> its every channel */
    QHash<quint32, QByteArray> m_hand;
    /** How long each Burst has been up by hand under this press of its
     *  holds: it is cut at its limit, and pumping the fader buys no more */
    struct HandBurst
    {
        qint64 usedMs = 0;
        qint64 upSince = -1;
        quint64 press = 0;      //!< its holds' let-go counts, summed
    };
    QHash<quint32, HandBurst> m_handBursts;     // main thread
    /** The hand's gate over all its holds: Rehearsal on, and the step the
     *  levels were laid at still the current one */
    std::atomic<bool> m_handOpen { false };
    std::atomic<quint32> m_handStep { 1 };
    std::atomic<quint32> m_handGrant { 0 };
    std::atomic<qint64> m_handDeadline { -1 };
    /** [0] Running, [1] Burst (with the limit) */
    FaderGate m_handCommon[2];
    QTimer *m_handTimer = nullptr;
    /** Whether the output lets the hand's levels for such a hazard out */
    bool handGatesOpen(GateKind kind, quint32 mask) const;
    /** Whether every hold (arm) of @p mask is on now, granted or not */
    bool holdsOn(GateKind kind, quint32 mask) const;
    quint64 pressCount(quint32 mask) const;
    uint handLimitMs(quint32 fixtureId) const;
    /** Every hand level whose gate has closed goes. Main thread. */
    void checkHands();
    void dropHands(const QSet<quint32> &ids, const QString &why);
    void updateHandClock();
    void updateHandOpen();
    /** Tests only: run between the two reads of a step's Hold state, and
     *  in a grant between its working out and its write-back */
    static std::function<void()> s_testBetweenHoldReads;
    static std::function<void()> s_testMidGrant;
    /** Tests only: in a lease renewal between its read and its exchange */
    static std::function<void()> s_testMidRenew;
    QElapsedTimer m_burstClock;
    /** Hold @p hold went down fresh (from up) / was let go (main thread) */
    void holdPressed(int hold);
    void holdLetGo(int hold);
    /** The Show Tree cue that step @p step of list @p chaserId plays */
    quint32 cueOfStep(quint32 chaserId, int step) const;
    /** The cues playing now or on standby (with their sub-cues) */
    QSet<quint32> cuesAhead() const;
    /** The cues (and sub-cues) of every list that is not playing */
    QSet<quint32> cuesOfStoppedLists() const;
    /** Whether cue @p cueId says "Spotter may resume" */
    bool spotterMayResume(quint32 cueId) const;
    /** updateHazardCall() once the event loop turns (any thread) */
    void scheduleHazardCall();
    /** Every call, readiness and cut forgotten (a disarm, a kill, a
     *  take-back): the next call starts afresh. Any thread. */
    void resetHoldCalls();
    /** A line in the Hold's own board's log too (Board Log) */
    void logBoard(const QString &line);
    class HazardFastPath *m_fast = nullptr;
    QList<QMetaObject::Connection> m_chaserConnections;
    bool m_shutDown = false;
    QSet<quint32> m_watched;
    /** Doc::clearing() to cleared(): nothing of the rig is read */
    bool m_clearing = false;
    /** hazardsSkipped() and why each (true: a Burst not held) (main thread) */
    QList<quint32> m_hazardsSkipped;
    /** Why each was skipped: 0 not held, 1 not armed, 2 not from Run,
     *  3 held, but not pressed after its standby call */
    QHash<quint32, int> m_hazardSkippedBurst;
    /** hazardSkippedWhy() of each */
    QHash<quint32, QString> m_hazardSkippedSaid;
    QStringList m_hazardLog;
    QHash<quint32, qint64> m_handSaidAt;
};

/** @} */

#endif
