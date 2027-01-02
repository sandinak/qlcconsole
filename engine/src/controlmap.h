/*
  Q Light Controller Plus
  controlmap.h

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

#ifndef CONTROLMAP_H
#define CONTROLMAP_H

#include <climits>
#include <QMultiHash>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QList>
#include <QPair>
#include <QHash>
#include <QSet>
#include <functional>

#include "faderpickup.h"
#include "spotterstatus.h"
#include "surfacelamps.h"
#include "qlcengine_export.h"

class QXmlStreamReader;
class QXmlStreamWriter;
class EncoderBank;
class BoardTransport;
class P1mScreen;
class CueScreen;
class SurfacePages;
class EditLive;
class LayerRides;
class BlackoutKeyGuard;
class OutputLayer;
class Chaser;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCControlMap QStringLiteral("ControlMap")
/** This build has the emergency-stop target (the CS1 tests ask). */
#define CONTROLMAP_HAS_EMERGENCY_STOP 1
/** ... and the stop that says when it cannot work (stopHasProblem()). */
#define CONTROLMAP_STOP_REVIEWED 1
/** ... and the press rule (stopProblem(), stopStateChanged()). */
#define CONTROLMAP_STOP_FLAGS 1
/** ... and isInputConnected(), for the tests. */
#define CONTROLMAP_HAS_INPUT_PROBE 1
/** ... and the light that says standby, held and stopped (lamp(), CS3). */
#define CONTROLMAP_HAS_LAMP_STATES 1
/** ... and a place on each trigger (Place, Q295). */
#define CONTROLMAP_HAS_PLACES 1
/** ... and a Back on a cue list (CueListBackTarget, phase F). */
#define CONTROLMAP_HAS_BACK 1
/** ... and the board jobs (Sub GO, Blackout, Blind, Flash a group...: Q355). */
#define CONTROLMAP_HAS_BOARD_JOBS 1
/** ... and a song as a place (SectionPlace), placeRank(), the GO that is
 *  never shadowed and the triggers a newer build wrote kept (ctlmap-3). */
#define CONTROLMAP_HAS_SONG_PLACES 1

/**
 * The Control Map: a MIDI note or CC, or an OSC message -- any control on
 * any input universe -- bound straight to something to fire, with no
 * Virtual Console widget in between (docs/dev/CONTROLMAP.md). A binding
 * fires a function (a scene, an effect, a chaser...), GOes a Show Tree cue
 * list, GOes one cue of a list, or fires a hit; how a press acts is its
 * mode. The control's light says what the thing it fires is doing (input
 * feedback, as a VC button's does), where the universe has a feedback line:
 * dark when a press would do nothing now, dim when it is ready, bright
 * while it runs, two blinks when the double-GO guard held a command on it
 * (lamp(), CS3). Each of those is read from the one place that owns it --
 * ShowControl and the OutputRuleKeeper -- never worked out here, and never
 * per frame.
 *
 * Saved with the show as <ControlMap>, only when there is a binding, so a
 * show without one saves as before; QLC+ 4 skips the element.
 *
 * A computer key is a control too (docs/features/other-improvements.md,
 * "Keys on the computer keyboard"): its universe is KeyboardUniverse and its
 * channel the key with its modifiers (keyChannel()). The UI's KeyTriggers
 * hands keys to handleKey(), which fires one only where it may: in Operate,
 * or in Design while its target is armed (isArmed(): the Run tab's list,
 * or what is selected in the Show Tree). Saved as a Key attribute in
 * place of Universe/Channel, so a build without keys skips it.
 *
 * A trigger has a place (board Q295, Q296, Q303; docs/design/CONTROL_SCOPES.md
 * phase 3), as a hit has: a cue, a song (Q422), a cue list, a production or
 * everywhere. It is armed only while its place is live (the hits' own rule,
 * ShowTreeController::isHitPlaceLive(); in Design also while the place is
 * selected in the Show Tree or is the Run tab's list). One control may have
 * several triggers at different places: a press fires the narrowest armed
 * one (placeRank(), Q425: cue > layer > song > list > production > effect >
 * everywhere). Several at the same place step through, one per press
 * (Q157). A trigger whose place is not live can still let go of what it
 * runs. The emergency stop is always everywhere, alone on its control, and
 * comes before all of it. A show list's GO or Back is never shadowed (Q423):
 * a narrower trigger on its control is refused at Learn, and one a file
 * holds is kept but never armed (shadowReason()). Saved as Scope= and
 * ScopeOf= (and ScopeKey= for a song) on the trigger, only when not
 * everywhere: a show saved before places loads with every trigger
 * everywhere, as it was. A place that goes (its cue, song, list or
 * production deleted) widens the trigger as a hit's is (fixPlaces()), said
 * in placeNote(); a song renumbered carries its triggers; a place from a
 * newer version is kept, saved back as it was, and never armed. So is a
 * whole trigger whose target this build does not know (keptTriggers()), and
 * any attribute of a trigger it does not read.
 *
 * GUI thread only: input arrives queued from the input patches, feedback
 * follows the MasterTimer's started/stopped signals queued here. With no
 * binding (and not learning) nothing is connected, so input costs nothing.
 */
class QLC_ENGINE_EXPORT ControlMap final : public QObject
{
    Q_OBJECT

public:
    explicit ControlMap(Doc *doc);
    ~ControlMap();

    /** What a binding fires. */
    enum TargetType
    {
        FunctionTarget, //!< a function, by its id
        CueListTarget,  //!< a Show Tree cue list, by its id: GO
        CueTarget,      //!< a Show Tree cue, by its id: GO that cue
        HitTarget,      //!< a Show Tree hit (a Looks section's cue), by its id
        EmergencyStopTarget, //!< ALL OFF (id 0): the surface's emergency stop, one button
        /** A Show Tree cue list, by its id: Back (the cue before). A target
         *  of its own, so a GO and a Back on one list are two controls. */
        CueListBackTarget,

        /* The board jobs (board Q355; docs/features/control-surfaces.md,
           "What a control can do"): a control's job on the console, not a
           thing of the show. The id is the job's number N where it has one
           (a group, a speed master, seconds), else 0. Given from the map's
           click (Control ▸ Control Surfaces…), saved with the show. A
           build before them skips them (an unknown Target). */
        SubGoTarget,        //!< Sub GO on the Run tab's list (id 0)
        /** Fade and stop: every function fades out over id seconds and
         *  stops (FixtureRest::stopAll(), as the toolbar's Fade and stop).
         *  Guarded: Shift held (isGuardedJob()). */
        FadeStopTarget,
        /** Blackout on / off (id 0). Held for a second where the Blackout
         *  key guard says (BlackoutKeyGuard, board Q369), never Shift. */
        BlackoutTarget,
        BlindTarget,        //!< Blind on / off, as the toolbar's Blind button (id 0)
        FlashGroupTarget,   //!< fixture group id: its intensity at full while held
        NextSongTarget,     //!< the Run tab's list: the next song's first cue on standby (id 0)
        PreviousSongTarget, //!< ... the previous song's first cue on standby (id 0)
        EditLiveStoreTarget,//!< Edit Live's Store: the trims kept in the cue's looks (id 0)
        ClearSelectionTarget, //!< the fixtures selected in Build let go of (id 0). Guarded
        TapTarget,          //!< tap speed master id (0-based): its tempo from the taps
        GroupLevelTarget,   //!< a fader: fixture group id's master level (FixtureGroup::setMasterLevel())
        EffectSpeedTarget,  //!< a fader: speed master id's rate (middle: as set, top: twice)
        EffectSizeTarget,   //!< a fader: how far every playing effect goes (EffectScriptRunner::setSizeMaster())
        /** The Shows timeline's Cycle (A-B repeat) on / off, as its button
         *  and C (id 0); lit while it is on (BoardTransport::toggleTimelineCycle()). */
        CycleTimelineTarget,
        /** A lamp-only job (hazard workflow H4, board Q413 A): the pad shows
         *  the state of the spotter whose OutputRuleKeeper::Spotter::id is
         *  id (never their place in the list: removing one never moves
         *  another's pad; the menu says "Spotter status ▸ N", N their place)
         *  in a word, a colour and a blink pattern (SpotterStatus). A pad
         *  whose spotter was removed is dark and says "gone". A press holds, arms and fires
         *  nothing: at most the footer names the spotter and the state.
         *  Works in Design and Operate alike. */
        SpotterStatusTarget,
        /** Record into Cue (id 0): what the board's encoders changed on the
         *  Show Tree's open layer is kept into that cue, its own values, one
         *  undo step (BoardCueEdit::record()). An edit: Design only (surface
         *  rule 8), refused and said in Operate. */
        RecordCueTarget,
        /** Update Cue (id 0): the same changes kept where the cue's values
         *  come from (the cue it tracks them from), so they track on from
         *  there (BoardCueEdit::update()). Design only; guarded: Shift held. */
        UpdateCueTarget,
        /** Design / Operate (id 0; bench XT25, 0.7): a board's own switch
         *  for the app's mode, the mode button's job. In Design a press
         *  asks for Operate; in Operate it takes two controls (Shift held,
         *  the board's rule for a mode switch) and the screen asks before
         *  it leaves (App::slotModeDesignAsked()). Lit while in Operate. */
        DesignOperateTarget,
        /** Fire Hit (id 0; owner 2026-12-23; a hit's own key is HitButtonTarget): the next
         *  hit of the cue in edit, in turn from H1, played while the key is
         *  held (ShowTreeController::nextHitToFire(), pressHit()). In
         *  Design it plays over the cue in preview; in Operate it takes the
         *  armed hits in turn. */
        FireHitTarget,
        /** One of the show's hit buttons (HitButtons; id: its job): the
         *  cue's hit of that number, or the show's, played while held
         *  (ShowTreeController::hitOnButton()). Never a trigger of the
         *  show's or a job of the desk's: the map makes these from the
         *  show's hit buttons for the boards that are here (hitKeys()). */
        HitButtonTarget
    };

    /** How a press acts. On a cue list or a cue, Toggle and Start only GO,
     *  Momentary GOes on the press and stops the list on the release, and
     *  Stop only stops the list. On a list's Back, Toggle and Start only go
     *  back one cue (each press; the release does nothing) and Stop only
     *  stops the list. */
    enum Mode
    {
        Toggle,     //!< a press starts it, the next press stops it
        Momentary,  //!< on while held
        StartOnly,  //!< a press starts it (never stops)
        StopOnly    //!< a press stops it (never starts)
    };

    /** What a bound control's light says (CS3): the press rule (board
     *  Q269) made visible on the desk, so the operator does not find out
     *  by pressing. One status source each (lamp()). */
    enum Lamp
    {
        LampOff,        //!< dark: a press would do nothing now
        LampStandby,    //!< dim: a press would fire it
        LampRunning,    //!< bright: what it fires is running
        LampHeld,       //!< two blinks: the double-GO guard held a command
        LampStopped,    //!< the emergency stop's own light, after a stop
        /** Blinks where the board can (bright elsewhere): something waits
         *  for this key -- Sub GO's next sub-cue or a hit it would fire
         *  (bench XT15: "perhaps it should be blinking?") */
        LampWaiting
    };
    Q_ENUM(Lamp)

    struct Target
    {
        TargetType type = FunctionTarget;
        quint32 id = 0xFFFFFFFF;

        bool isValid() const { return id != 0xFFFFFFFF; }
        bool operator==(const Target &o) const { return type == o.type && id == o.id; }
        bool operator!=(const Target &o) const { return !(*this == o); }
    };

    /** Where a trigger is armed (Q295): the places a hit has. The values
     *  are only names: how narrow a place is, is placeRank() (Q425). */
    enum PlaceScope
    {
        Everywhere = 0, //!< always (the old behaviour, and every old show's)
        ProductionPlace,//!< while that production is current (or none is)
        ListPlace,      //!< while that cue list runs (or is its production's main list, nothing running)
        CuePlace,       //!< while that cue is the live cue of its list
        /** While the live cue of list Place::id is in song Place::song
         *  (board Q422; ShowTreeController::isSongLive()). */
        SectionPlace,
        /** A place this build does not know (a show saved by a later one:
         *  a layer, an effect), or one it cannot read: kept as it was
         *  saved and never armed -- never widened to everywhere. */
        NewerPlace = 100
    };
    /** How narrow a place is, a higher one winning (board Q425): cue 6 >
     *  (layer 5) > song 4 > list 3 > production 2 > (effect 1) >
     *  everywhere 0; the gaps are Part B's. A newer version's place, never
     *  armed, sorts last (7). */
    static int placeRank(PlaceScope scope);

    struct Place
    {
        /* A constructor, not an aggregate: GCC's -Wmissing-field-initializers
           (the Linux leg's -Werror) rejects a brace list that leaves the
           newer-place strings out, and most places name only scope and id. */
        Place() {}
        Place(PlaceScope s, quint32 i) : scope(s), id(i) {}
        Place(PlaceScope s, quint32 i, const QString &ns, const QString &no)
            : scope(s), id(i), newerScope(ns), newerOf(no) {}

        PlaceScope scope = Everywhere;
        quint32 id = 0xFFFFFFFF;    //!< the production, list or cue (not for Everywhere); a song's list
        /** NewerPlace: the Scope= and ScopeOf= it was loaded with, saved back as they were. */
        QString newerScope;
        QString newerOf;
        /** SectionPlace: the song's key (ShowTree::sectionId()) as it is now;
         *  NewerPlace: the ScopeKey= it was loaded with, if any. */
        QString song;
        /** SectionPlace: what the song is (not what it is numbered): its
         *  anchor cue -- the song's first cue when it was last found, the
         *  one rekeySections() and a song's hits follow too -- and the
         *  numbering scheme it was a song under (ShowTree::Numbering; -1:
         *  not yet known). Saved as ScopeAnchor= and ScopeScheme=; never
         *  compared (two places are one song by their list and key). */
        quint32 anchor = 0xFFFFFFFF;
        int scheme = -1;

        bool operator==(const Place &o) const
        {
            if (scope != o.scope)
                return false;
            if (scope == NewerPlace)
                return newerScope == o.newerScope && newerOf == o.newerOf && song == o.song;
            if (scope == SectionPlace)
                return id == o.id && song == o.song;
            return scope == Everywhere || id == o.id;
        }
        bool operator!=(const Place &o) const { return !(*this == o); }
    };

    struct Binding
    {
        /* As Place: a binding written { universe, channel, target, mode }
           (every one from before places) means everywhere. */
        /* Overloads, not default arguments: GCC wants Target's and Place's
           member initializers before ControlMap ends, so a default
           argument of either type is refused here. */
        Binding() {}
        Binding(quint32 u, quint32 c) : universe(u), channel(c) {}
        Binding(quint32 u, quint32 c, const Target &t) : universe(u), channel(c), target(t) {}
        Binding(quint32 u, quint32 c, const Target &t, Mode m)
            : universe(u), channel(c), target(t), mode(m) {}
        Binding(quint32 u, quint32 c, const Target &t, Mode m, const Place &p)
            : universe(u), channel(c), target(t), mode(m), place(p) {}

        quint32 universe = 0xFFFFFFFF;
        quint32 channel = 0xFFFFFFFF;
        Target target;
        Mode mode = Toggle;
        Place place;
        /** One of this computer's desk's roles (its STOP, GO or Back), as
         *  this map lights it (deskLamps()): never in bindings(), never
         *  saved, never compared. */
        bool desk = false;

        bool operator==(const Binding &o) const
        {
            return universe == o.universe && channel == o.channel && target == o.target && mode == o.mode
                   && place == o.place;
        }
    };

    static Target function(quint32 id) { return Target{ FunctionTarget, id }; }
    static Target cueList(quint32 id) { return Target{ CueListTarget, id }; }
    /** Back on cue list @a id (ShowControl's Back, through run()). */
    static Target cueListBack(quint32 id) { return Target{ CueListBackTarget, id }; }
    /** Whether @a type plays a cue list (GO, a cue's GO, Back): its modes
     *  are the list's (modesFor()), and it is armed as the list is. */
    static bool isListType(TargetType type)
    { return type == CueListTarget || type == CueTarget || type == CueListBackTarget; }
    static Target cue(quint32 id) { return Target{ CueTarget, id }; }
    static Target hit(quint32 id) { return Target{ HitTarget, id }; }
    /** The emergency stop (ALL OFF through ShowControl::run(), the one path).
     *  Only one binding of it can exist. */
    static Target emergencyStop() { return Target{ EmergencyStopTarget, 0 }; }
    /** A board job (Q355) with its number @a n (0: none). */
    static Target job(TargetType type, quint32 n = 0) { return Target{ type, n }; }
    /** Whether @a type is a board job (SubGoTarget and after). */
    static bool isJobType(TargetType type) { return type >= SubGoTarget; }
    /** Whether a board job of @a type may have a place (board Q424 A): only
     *  a job about the show -- Flash a group. The console's own jobs (Sub
     *  GO, Blackout, Blind, Tap, the songs, Fade and stop...) are
     *  everywhere, always. (Part B adds a group's level fader.) */
    static bool jobMayHavePlace(TargetType type) { return type == FlashGroupTarget; }
    /** Whether a trigger of @a type is GO-class: a show list's GO or Back,
     *  or Sub GO -- what a narrower trigger on its control may never shadow
     *  (Q423). A jump to one cue (CueTarget) is not: it is that cue's own
     *  trigger, and a jump pad per song shares a control by place (A1). */
    static bool isGoOrBack(TargetType type)
    { return type == CueListTarget || type == CueListBackTarget || type == SubGoTarget; }
    /** A job that a fader does: it follows every value, never a press. */
    static bool isFaderJob(TargetType type)
    { return type == GroupLevelTarget || type == EffectSpeedTarget || type == EffectSizeTarget; }
    /** A job that takes two controls (the operator rules: a dangerous job
     *  is never one press): it fires only while the board's Shift is held
     *  (SurfaceLayout::shiftChannel()), as Shift+STOP does. On a board with
     *  no Shift it is not offered, and a press of one is refused. A
     *  computer key: only with Shift in its keys. */
    static bool isGuardedJob(TargetType type)
    { return type == FadeStopTarget || type == ClearSelectionTarget || type == UpdateCueTarget; }
    /** A job that writes into the show (Record into Cue, Update Cue):
     *  never from a surface in Operate (rule 8), refused and said there. */
    static bool isEditJob(TargetType type) { return type == RecordCueTarget || type == UpdateCueTarget; }
    /** Fire Hit: a console key added after Record and Update (DeskRecord seeds it on its own). */
    static bool isHitJob(TargetType type) { return type == FireHitTarget; }
    /** The board keys here that are the show's hit buttons (HitButtons): each
     *  a binding the map makes and never saves. */
    QList<Binding> hitKeys() const { return m_hitKeys; }
    /** The hit button on a control; null: it is none, or this computer has
     *  given the key another job. A trigger bound there has the key where it
     *  is armed (armedOn()), the hit button everywhere else. */
    const Binding *hitKeyOn(quint32 universe, quint32 channel) const { return hitKeyAt(key(universe, channel)); }
    /** hitKeyOn(), null where a trigger armed everywhere always has the key:
     *  what the board's map and its printed labels say. */
    const Binding *hitKeyShown(quint32 universe, quint32 channel) const;
    /** The hit job (HitButtons) hitKeyShown() has there, or that the key has
     *  once its board is plugged in; HitButtons::Nothing: none. */
    int hitJobShown(quint32 universe, quint32 channel) const;
    /** The spotter status job of the spotter whose stable id is
     *  @a spotterId (OutputRuleKeeper::Spotter::id, never a list index). */
    static Target spotterStatus(quint32 spotterId) { return job(SpotterStatusTarget, spotterId); }
    /** Where spotter @a spotterId is in the show's list (-1: not there, removed). */
    int spotterIndex(quint32 spotterId) const;
    /** A Spotter status job loaded from a show the first H4 builds saved
     *  (its ID a place in the list, no SpotterId) is marked so until the
     *  show's spotters are in; resolveSpotterPlaces() makes it their id. */
    static constexpr quint32 kSpotterPlaceMark = 0x40000000u;
    /** Every marked Spotter status job given the id of the spotter at its
     *  place (Doc::loaded; at once when the map is loaded on its own). */
    void resolveSpotterPlaces();
    /** One of this computer's console jobs (board Q431 A, docs/design/
     *  SURFACES_STATIC.md): Sub GO, Fade and stop, Blackout, Blind, Next /
     *  Previous song, Edit Live's Store, Clear the selection, Tap N, Effect
     *  speed N, Effect size, Timeline Cycle, Record into Cue, Update Cue, Fire Hit. Kept by DeskRecord, per board,
     *  in this computer's settings, never in the show; a show's own copy of
     *  one (an old show's) is a fallback where this computer has none. Flash
     *  a group, a group's level and Spotter status stay the show's. */
    static bool isConsoleJob(TargetType type)
    {
        switch (type)
        {
            case SubGoTarget: case FadeStopTarget: case BlackoutTarget: case BlindTarget:
            case NextSongTarget: case PreviousSongTarget: case EditLiveStoreTarget:
            case ClearSelectionTarget: case TapTarget: case EffectSpeedTarget:
            case EffectSizeTarget: case CycleTimelineTarget:
            case RecordCueTarget: case UpdateCueTarget: case DesignOperateTarget:
            case FireHitTarget:
                return true;
            default:
                return false;
        }
    }
    /** A console job as this computer's settings keep it: "blackout",
     *  "fadeStop:5", "tap:0" (0-based), "effectSpeed:1"; empty for a target
     *  that is no console job. */
    static QString consoleJobKey(const Target &target);
    /** consoleJobKey() back to a target; false: not one this build knows. */
    static bool consoleJobFromKey(const QString &key, Target *target);
    /** A type's console role, as its input profile names it ("Blackout",
     *  "FadeStop 5", "SpeedTap 1": 1-based) as a target; false: none. */
    static bool consoleJobFromRole(const QString &role, Target *target);
    /** This computer's console job on a control, live (DeskRecord): null
     *  when none. The map holds it as a binding it never saves (as the
     *  desk's GO and Back, deskLamps()); it has its control (Q309). */
    const Binding *deskJobOn(quint32 universe, quint32 channel) const { return deskJobAt(key(universe, channel)); }
    /** Whether show binding @a b is the same job as this computer's on the
     *  same control (an old show's copy, Q433): one press, one action -- the
     *  computer's acts, the show's is silent (never listed as blocked). */
    bool isSameAsDeskJob(const Binding &b) const;
    /** The show's console jobs on a board's controls (not a computer key's):
     *  what the open-time offer moves to this computer (Q433 B). */
    QList<Binding> showConsoleJobs() const;
    /** Fade and stop's default time, seconds. */
    static constexpr quint32 kDefaultFadeStopSeconds = 5;

    static Place everywhere() { return Place(); }
    static Place inProduction(quint32 id) { return Place{ ProductionPlace, id, QString(), QString() }; }
    static Place inList(quint32 id) { return Place{ ListPlace, id, QString(), QString() }; }
    static Place inCue(quint32 id) { return Place{ CuePlace, id, QString(), QString() }; }
    /** Song @a key (ShowTree::sectionId()) of cue list @a listId (Q422). */
    static Place inSong(quint32 listId, const QString &key)
    {
        Place p(SectionPlace, listId);
        p.song = key;
        return p;
    }

    /** The universe of a computer-keyboard key's binding (its channel:
     *  keyChannel()). No input universe has this number. */
    static constexpr quint32 KeyboardUniverse = 0xFFFFFFFE;
    static bool isKey(const Binding &b) { return b.universe == KeyboardUniverse; }
    /** A key and its modifiers as a binding's channel (the keypad flag
     *  dropped, so a number is the same key either side). 0: no key, or a
     *  modifier on its own. */
    static quint32 keyChannel(int key, Qt::KeyboardModifiers modifiers);
    /** A key channel in words, as the system writes it ("F5", "⇧1" on a
     *  Mac, "Shift+1" elsewhere). */
    static QString keyName(quint32 channel);

    /** A trigger 0.6 could put on the game pad's RT (Pad="RT" in place of
     *  Universe/Channel, board Q439). RT is held for the show's hit buttons
     *  now (HitButtons, PadRun), so a hit saved there is left out as the show
     *  opens: it has its own button. Nothing new goes on it. */
    static constexpr quint32 PadUniverse = 0xFFFFFFFD;
    static constexpr quint32 PadRtChannel = 1;
    static bool isPad(const Binding &b) { return b.universe == PadUniverse; }
    /** Whether @a universe is no input universe: a computer key's or the pad's. */
    static bool isComputerControl(quint32 universe)
    { return universe == KeyboardUniverse || universe == PadUniverse; }
    /** Why @a b never fires: it is on a game pad's own control (a show made
     *  where pad buttons are free, a hand edit), its Run map's here (Q324).
     *  Empty: it is not. Kept and listed, never armed. */
    QString padControlReason(const Binding &b) const;

    /** The Encoder bank scheme: a MIDI controller's endless encoders
     *  driving the selection in Build (docs/features/encoder-banks.md).
     *  Saved with this map; off until a device is set up. */
    EncoderBank *encoderBank() const { return m_encoderBank; }
    /** A mixer board's strips and transport, and its Cues / Timeline mode
     *  (the iCON P1-M's): what it owns() is left alone here. */
    BoardTransport *transport() const { return m_transport; }
    /** The patched boards' surface pages (docs/design/SURFACE_PAGES.md):
     *  the page on now, its keys; the show names the sets it was built
     *  with inside this map. */
    SurfacePages *surfacePages() const { return m_surfacePages; }
    /** The iCON P1-M's touchscreen labels (hazard workflow H5): the
     *  Spotters page written over its Port 4 while a Spotter status job is
     *  on the board. */
    P1mScreen *p1mScreen() const { return m_p1mScreen; }
    /** The next cue on the screen of a board that runs the show (the
     *  Behringer X-Touch One). */
    CueScreen *cueScreen() const { return m_cueScreen; }
    /** Edit Live (docs/features/edit-live.md): in Operate, the pages trim
     *  the running cue, and Store keeps the trims in its looks. */
    EditLive *editLive() const { return m_editLive; }
    /** The layer rides (CONTROL_MAP_PLACES B3): a fader on a Show Tree layer. */
    LayerRides *layerRides() const { return m_layerRides; }
    /** The Blackout key guard (board Q369): every board key that turns
     *  Blackout on or off goes through it -- this map's Blackout job, the
     *  PMJ's O, a VC Blackout button played from a board. */
    BlackoutKeyGuard *blackoutGuard() const { return m_blackoutGuard; }

    /*********************************************************************
     * Bindings
     *********************************************************************/
public:
    QList<Binding> bindings() const { return m_bindings; }
    int count() const { return m_bindings.count(); }
    bool isEmpty() const { return m_bindings.isEmpty(); }

    /** The binding firing @a target (null: none). */
    const Binding *binding(const Target &target) const;
    /** The binding a press of a control fires now: of the armed ones
     *  (armedOn()), the next one (they step through). Null: none is armed
     *  (or nothing is bound there). */
    const Binding *bindingOn(quint32 universe, quint32 channel) const;
    /** Every binding on a control, in the table's order. */
    QList<Binding> bindingsOn(quint32 universe, quint32 channel) const;
    /** Whether a control fires something here (at any place). */
    bool isBound(quint32 universe, quint32 channel) const
    { return m_byControl.contains(key(universe, channel)) || hitKeyAt(key(universe, channel)) != nullptr; }

    /** Binds @a b. One thing has one control, so a binding for the same
     *  target is replaced. On the same control, one at the same place is
     *  replaced too -- unless @a stepThrough: then both stay and a press
     *  fires each in turn (Q303). Different places share a control (Q296).
     *  The emergency stop is alone on its control: either one replaces the
     *  other. Marks the show modified. */
    void setBinding(const Binding &b, bool stepThrough = false);
    /** Drops @a target's binding (its light goes off); false: none. */
    bool removeBinding(const Target &target);
    /** Changes how @a target's control acts; false: no binding. */
    bool setMode(const Target &target, Mode mode);
    /** Moves @a target's binding to @a place. False: no binding, the
     *  emergency stop (always everywhere), or another trigger on its
     *  control is at that place (isPlaceTaken(): never replaced from here;
     *  Learn refuses it, or steps through them). */
    bool setPlace(const Target &target, const Place &place);
    /** Whether another binding on @a b's control is at @a place. */
    bool isPlaceTaken(const Binding &b, const Place &place) const;
    /** Whether a computer key is bound. */
    bool hasKeyBindings() const { return m_keyBindings > 0; }
    /** Drops every binding (each light off), and the kept triggers. */
    void removeAll();

    /** A trigger a newer build wrote that this build can't run as it was
     *  written -- a target it does not know (a ride, a job of Part B), or
     *  an attribute it does not read on one it knows (Ride="Level"): kept
     *  as it came, every attribute in order, never armed, saved back
     *  (docs/design/CONTROL_MAP_PLACES.md A6), so a show opened and saved
     *  here keeps it for that build. Its control is still taken: nothing
     *  else is learned on it while it is there (ControlOwners). */
    struct KeptTrigger
    {
        QList<QPair<QString, QString>> attributes;
        /** Its control (hasControl false: none this build can read). */
        bool hasControl = false;
        quint32 universe = 0xFFFFFFFF;
        quint32 channel = 0xFFFFFFFF;
        /** Its control and target in words, for the Control Map's table. */
        QString control;
        QString target;
        /** Why it is kept (empty: a newer version wrote it): "song places
         *  come in a later build" for a song's trigger (songPlaces() off). */
        QString why;
        /** A song's trigger kept with songs off (songPlaces()): it was at
         *  its own place, so it shares its control with triggers at other
         *  places as it did -- never a collision with them -- yet no new
         *  trigger is learned on its control here. */
        bool song = false;
    };
    QList<KeptTrigger> keptTriggers() const { return m_kept; }
    /** Drops kept trigger @a index (the table's Remove); false: none. */
    bool removeKeptTrigger(int index);

    /** Back to a new show's (no bindings, not learning); doesn't mark it
     *  modified or send feedback. */
    void reset();

    /*********************************************************************
     * Learning
     *********************************************************************/
public:
    /** Listens for the next press on any input universe (a value above 0:
     *  a release or a fader at zero doesn't count): heard() says which. */
    void listen();
    /** listen(), then bind what is heard to @a target with @a mode. */
    void learn(const Target &target, Mode mode = Toggle);
    /** listen() for a button, and only a button (the emergency stop):
     *  the first press is not heard yet, it asks for a second one on the
     *  same control (confirming(), after a release), and heard() comes only
     *  then. A control the profile calls a fader, knob or encoder, aftertouch,
     *  or one whose values are not a button's (anything between the press
     *  and its repeat) is refused (refused() says why) and learning goes on. */
    void listenForButton();
    void stopListening();
    bool isListening() const { return m_listening; }
    /** Whether a control is a button: not a fader, a knob, an encoder or
     *  aftertouch, by its input profile, else by what a MIDI channel number
     *  is. OSC, programs and unknown lines are buttons. */
    bool isButtonControl(quint32 universe, quint32 channel) const;
    /** Test hooks: how long a first press waits for its second, and the gap
     *  after which a non-zero on the stop is a new press, not the same run. */
    void setConfirmMs(int ms) { m_confirmMs = ms; }
    bool isInputConnected() const { return m_inputConnected; }
    void setStopDebounceMs(int ms) { m_estopDebounceMs = ms; }
    /** How long after a device comes back (a replug, a wake) what it sends
     *  may be its state dump (phase R): a stop whose first value then is 0
     *  ignores the ONE non-zero that follows inside this (ms); a second
     *  press, or any press after another 0, fires. */
    void setDumpWindowMs(int ms) { m_dumpWindowMs = ms; }
    /** The first part of the dump window, in ms: what a device sends this
     *  soon after it came back is a burst (its state dump), never a hand.
     *  OpenDeck dumps a key as 0, 127, 0 (at rest, then its lamp echoed as
     *  a note on): its leading 0 is no release. */
    static constexpr int kDumpBurstMs = 250;
    /** Test hook: the burst's length (kDumpBurstMs). */
    void setDumpBurstMs(int ms) { m_dumpBurstMs = ms; }
    int dumpBurstMs() const { return m_dumpBurstMs; }
    /** The state-dump guard for a trigger, a VC button, the desk's GO and
     *  Back and the PMJ's Go and Back (phase R): inside the dump window
     *  after @a universe's device came back, any non-zero inside the first
     *  dumpBurstMs() is ignored (the burst), and after it a non-zero acts
     *  only when a 0 from that same control came first, after the burst (a
     *  real release, then press). True: @a value is ignored (the device's
     *  dump of "pressed"), said once per control and replug as @a what
     *  (stateDumpIgnored()). The opposite of the stop's rule on purpose: an
     *  unwanted GO is worse than a missed one, which the operator sees and
     *  presses again. Never for a stop (isStateDump()) or a fader (pick-up
     *  handles those). A 0 is never ignored; after the burst it arms the
     *  control. */
    bool isTriggerDump(quint32 universe, quint32 channel, uchar value, const QString &what);
    /** The stop's state-dump guard (phase R), for the show's stop and this
     *  computer's desk's STOP alike: a stop whose first value after a
     *  replug is 0 ignores the ONE non-zero that follows inside the dump
     *  window (at most one per replug: an extra ALL OFF beats a missed
     *  one). Call it with every value of the stop's control, 0s included.
     *  True: @a value is ignored. */
    bool isStateDump(quint32 universe, quint32 channel, uchar value)
    { return isStateDump(key(universe, channel), value); }
    int dumpWindowMs() const { return m_dumpWindowMs; }
    /** How long a motor fader sent somewhere may still be on its way (ms):
     *  until then what it reports says nothing about where it stands. */
    void setMotorTravelMs(int ms) { m_motorTravelMs = ms; }
    int motorTravelMs() const { return m_motorTravelMs; }
    /** What is wrong with the stop's control, in words (empty: nothing):
     *  its profile calls it a fader or knob (it still fires; said), it is a computer
     *  key (never works), or it has been seen moving like a fader (it still
     *  fires; shown loudly: the panel, one footer line). */
    QString stopProblem() const;
    bool stopHasProblem() const { return !stopProblem().isEmpty(); }
    /** The stop's device, when its universe hears nothing now (phase R):
     *  "'APC MINI' is not connected", "universe 3 has no input patched";
     *  empty when it is there (or no stop is learned, or it is a key). */
    QString stopDeviceMissing() const;

    /** The emergency stop's fader rule, for any run of values: a value
     *  that differs from the last one, with no 0 (a release) between them
     *  and under @a windowMs after it, is a fader moving -- a button sends
     *  the same value again, or a 0 first. */
    static bool movesLikeFader(bool releasedSince, qint64 sinceLastMs, uchar last, uchar value,
                               int windowMs);
    /** What learning heard a control send, since the Learn window began
     *  (kept across its presses -- listen() again after heard() -- and
     *  forgotten by stopListening()). Whether it is a fader for a GO or a
     *  hit: its profile calls it a fader, knob or encoder, or it moved
     *  like one (movesLikeFader()). A computer key never is. */
    bool learnSawFader(quint32 universe, quint32 channel) const;
    /** Whether a control is known to be a fader, knob or encoder: by its
     *  input profile's channel, else the board's drawing. False when
     *  nothing says (unlike isButtonControl(), never guessed from MIDI). */
    bool isKnownContinuous(quint32 universe, quint32 channel) const;
    /** Whether it sent one value per press, as a latching button does: on,
     *  then 0 a press later, then on again (each a press apart, never a
     *  release inside a press's hold in between), and nothing else. A
     *  press on such a button is a press only every other time. */
    bool learnSawLatching(quint32 universe, quint32 channel) const;
    /** Test hook: the shortest gap between two values of a latching
     *  button's run (a release quicker than it is a momentary button's). */
    void setLatchGapMs(int ms) { m_latchGapMs = ms; }
    /** Test hook: the longest a press is held. A 0 sooner than this after
     *  the on is a release (momentary), never a latching button's 0. */
    void setLatchHoldMs(int ms) { m_latchHoldMs = ms; }

    /*********************************************************************
     * Names
     *********************************************************************/
public:
    /** The control in words: its input profile's name for it, else a MIDI
     *  note or CC ("Note 60 (C4), MIDI ch 1"), else its channel number;
     *  with the universe's name. */
    QString controlName(quint32 universe, quint32 channel) const;
    /** What a target is ("Scene: Warm wash", "Cue list: Act 1",
     *  "Cue 4 of Act 1", "Hit: Stab"); "(gone)" when it isn't there. */
    QString targetName(const Target &target) const;
    /** Whether @a target is still in the show. */
    bool targetExists(const Target &target) const;
    /** The mode in words, as it acts on a target of @a type. */
    static QString modeName(Mode mode, TargetType type = FunctionTarget);
    /** The modes a target of @a type is offered, in the order the Learn
     *  window and the table list them. */
    static QList<Mode> modesFor(TargetType type);

    static QString typeToString(TargetType type);
    static bool stringToType(const QString &str, TargetType *type);
    static QString modeToString(Mode mode);
    static bool stringToMode(const QString &str, Mode *mode);

    /*********************************************************************
     * Places (Q295, Q296, Q303)
     *********************************************************************/
public:
    /** Whether @a place is live now: everywhere always; otherwise the
     *  hits' rule (ShowTreeController::isHitPlaceLive()), and in Design
     *  also while the cue is selected in the Show Tree, or the list is
     *  selected or the Run tab's. A place that is gone never is. */
    bool isPlaceLive(const Place &place) const;
    /** Of the bindings on a control, the armed ones at the narrowest live
     *  place (cue > list > production > everywhere), in the table's order.
     *  A hit counts only while it may fire (surfaceMayFire()). Two places
     *  of that scope live at once: the run list's (isRunListPlace()), else
     *  the first in the table. More than one: they share that one place
     *  and step through. */
    QList<Binding> armedOn(quint32 universe, quint32 channel) const;
    /** Why this computer's desk keeps @a b from its control (Q309: the
     *  desk has the control, it is kept and not armed; Q314: the show's GO
     *  of the Run tab's list while the desk has a GO); empty when it does
     *  not. Both stops are live (Q315) unless the show's sits on a control
     *  the desk uses for something else. */
    QString deskBlockReason(const Binding &b) const;
    /** Every binding the desk keeps from its control, with why. */
    QList<QPair<Binding, QString>> deskBlocked() const;
    /** Whether @a b is one of the armed ones on its control (armedOn()). */
    bool isArmedOnControl(const Binding &b) const;
    /** The place in words, as a sentence ends: "everywhere", "in cue 2.3
     *  Chorus", "in cue list Main", "in production DanceHysteria". */
    QString placeName(const Place &place) const;
    /** What a control does where, as one line: "Scene: Warm everywhere,
     *  except Hit: Stab in cue 2.3" (narrower places after "except"); two
     *  at one place "... (each press the next)". @a bindings: one control's. */
    QString placesText(const QList<Binding> &bindings) const;
    /** The places a trigger learned at @a where may have, narrowest first:
     *  that place and the ones around it (a cue, its song, its list, its
     *  production, everywhere), then those around the cue live now (or
     *  selected in the Show Tree), each once. Everywhere is always one of
     *  them. For a hit @a target, only its own place and those inside it
     *  (placeOfHit()); for a console job (jobMayHavePlace() false), only
     *  everywhere. */
    QList<Place> placeChoices(const Place &where) const;
    QList<Place> placeChoices(const Place &where, const Target &target) const;
    /** Whether @a inner is @a outer or inside it (a cue in a list, a list
     *  in a production; everything is inside everywhere). */
    bool isPlaceWithin(const Place &inner, const Place &outer) const;
    /** Whether @a place is (or holds) the run list: everywhere, its
     *  production, the list itself or one of its cues. */
    bool isRunListPlace(const Place &place) const;
    /** The place of hit @a hitId (where a binding learned on it goes). */
    Place placeOfHit(quint32 hitId) const;

    /** Why @a b is kept but never armed because a show list's GO or Back
     *  holds its control (Q423 A): "Pad 1 is GO of Main everywhere, ...";
     *  empty when it is not (goShadows()). Two GOs or Backs at one place
     *  (stepping through, from a file): the first in the table keeps it. */
    QString shadowReason(const Binding &b) const;
    /** Every binding a GO keeps from its control, with why (Who has it now). */
    QList<QPair<Binding, QString>> goShadowed() const;
    /** Whether a GO or Back @a go (isGoOrBack()) at @a goPlace on a control
     *  would be shadowed by @a other at @a otherPlace on the same control:
     *  at the same place, always (a GO never steps through with anything);
     *  elsewhere when @a otherPlace is not wider than the GO's (placeRank())
     *  and the two can be live at once (mayBeLiveTogether(): any other list
     *  can run beside the GO's). The one rule Learn, the table's Works and a
     *  file's pair are held to; at a press, a live GO wins anyway (armedOn()). */
    bool goShadows(const Target &go, const Place &goPlace, const Target &other, const Place &otherPlace) const;
    /** Why trigger @a target may not move to @a place (empty: it may): a
     *  show list's GO on its control would be shadowed, or the trigger is
     *  a GO that would shadow another there. Named as Learn names it. */
    QString placeRefusal(const Target &target, const Place &place) const;
    /** Whether places @a a and @a b can be live at the same moment: always,
     *  unless both are places of one list that exclude each other (two of
     *  its cues, a cue and another song). Two lists can run together. */
    bool mayBeLiveTogether(const Place &a, const Place &b) const;

    /** A board's own keys a show trigger never has (ctlmap-3 A4): its
     *  Shift, held with STOP, GO and the Shift+ jobs, and the keys of its
     *  stop chord (the P1-M's STOP + RECORD, the MaizeDMX's X10 + X9, the
     *  PMJ's Seq + O). */
    enum BoardKey { NoBoardKey, ShiftKey, ChordKey };
    /** Which of the board's own keys @a channel of @a universe is, by the
     *  layout of the board patched there (each profile's read once);
     *  @a board its name, @a words the chord's own words ("X10 + X9"). */
    BoardKey boardKeyOf(quint32 universe, quint32 channel, QString *board = nullptr, QString *words = nullptr) const;
    /** Why @a b never fires (it is kept, and said under Who has it now): it
     *  is a show trigger on its board's Shift or a stop-chord key -- a show
     *  file from before the refusal, or a hand edit. Empty for the
     *  emergency stop (the chord is the stop's own rule), a key and the rest. */
    QString boardKeyReason(const Binding &b) const;
    /** Every binding a board key keeps from firing, with why. */
    QList<QPair<Binding, QString>> boardKeyBlocked() const;
    /** The rule in words, for a refusal: "%1 is GO of Main everywhere. A
     *  control that GOes can't also do something else in one cue, song or
     *  list: pick another control." */
    QString goRuleText(const Binding &go) const;

    /** One line of "Controls here" (the Show Tree inspector, audit §5.5). */
    struct HereLine
    {
        Binding binding;
        /** "Pad 3 · Hit: Stab", "Pad 5 · Flash Truss (song)", "Key F6 ·
         *  Scene: Warm (everywhere, except here)". */
        QString text;
    };
    /** The triggers that work at @a here (a cue, a song or a cue list):
     *  those at it, those at a place around it (said: "(song)", "(cue
     *  list)", "(production)"), and on a control that has one of those, the
     *  one everywhere it takes the control from here ("(everywhere, except
     *  here)"). Empty: none. Never the emergency stop or a kept one. */
    QList<HereLine> controlsHere(const Place &here) const;

    static QString placeScopeToString(PlaceScope scope);
    /** NewerPlace for anything this build does not know (never everywhere). */
    static PlaceScope stringToPlaceScope(const QString &str);
    /** Whether @a place is in the show now (everywhere always; a newer
     *  version's place never). */
    bool placeExists(const Place &place) const;
    /** What happened to @a target's place, in words (empty: nothing to
     *  say): its cue, list or production was deleted, so it was widened as
     *  a hit is (ShowTreeController's scoped-hit fix-up: to its production,
     *  else everywhere); or its place is from a newer version, so it never
     *  fires here. */
    QString placeNote(const Target &target) const;
    /** placeNote() of every trigger that has one, each as a sentence. */
    QStringList placeNotes() const;

    /*********************************************************************
     * Computer keys: where they may fire
     *********************************************************************/
public:
    /** Key @a channel (keyChannel()) pressed or released. A press fires
     *  its binding when keyMayFire(); a release lets go of a key that
     *  fired (whatever the mode is now). True: it was a key trigger's (the
     *  key is used up); false: not one, or not now. */
    bool handleKey(quint32 channel, bool pressed);
    /** Whether a key held down fired something (its repeats are used up). */
    bool isKeyDown(quint32 channel) const
    { return m_down.contains(key(KeyboardUniverse, channel)); }
    /** Lets go of every key held (the app lost the keyboard). */
    void releaseKeys();
    /** A key may fire @a target now (board Q277): the surface rule
     *  (surfaceMayFire()) for a cue list, cue or hit; a scene or effect only
     *  in Operate (a key is also typing). */
    bool keyMayFire(const Target &target) const;
    /** A MIDI or OSC press may start @a target now (CS1, board Q269): a
     *  function always (Build tries scenes and effects in Design; a
     *  Show-only fixture is held in Design anyway); a cue list or a cue in
     *  Operate, and in Design when isArmed(); a hit only where its place is
     *  live in Operate (ShowTreeController::isHitArmed()), and in Design
     *  when isArmed(). What is running can always be let go or stopped, and
     *  the emergency stop always works. */
    bool surfaceMayFire(const Target &target) const;
    /** Why @a target may not start now, in words (empty: it may). */
    QString refusalFor(const Target &target) const;
    /** Armed for keys in Design: @a target is in the run list (the cue
     *  list the Run tab plays: that list, its cues and the hits living in
     *  it, its cues, its production or everywhere; and any hit whose place
     *  is live) or selected in the Show Tree (a selected list arms itself,
     *  its cues and its hits; a cue itself and its hits; a hit itself). A
     *  scene or effect is never armed: its key fires in Operate only. */
    bool isArmed(const Target &target) const;
    /** The cue list the Run tab follows (invalid: the current production's
     *  main cue list), and the one that is now. The Run tab's pick is the
     *  pad's list too (PadRun) and is saved with the show. */
    void setRunTabList(quint32 listId);
    quint32 runTabList() const { return m_runTabList; }
    quint32 runList() const;
    /** What is selected in the Show Tree (cue lists, cues, hits). */
    void setSelectedTargets(const QList<Target> &targets);
    QList<Target> selectedTargets() const { return m_selected; }
    /** What Design arms the keys of: the selection, or the cue on stage as
     *  the preview when that is another one (picked in the Run tab). */
    QList<Target> lookedAt() const;
    /** The songs whose section rows are selected in the Show Tree: in
     *  Design they arm their song's triggers (Q422) as a selected cue does. */
    void setSelectedSongs(const QList<Place> &songs);
    QList<Place> selectedSongs() const { return m_selectedSongs; }

    /*********************************************************************
     * Input and feedback
     *********************************************************************/
public slots:
    /** One input value (InputOutputMap::inputValueChanged). Public for
     *  tests: it is what a control does. */
    void handleInput(quint32 universe, quint32 channel, uchar value);

public:
    /** The function whose running state a binding's light shows (the
     *  function; a hit's or cue's collection; a cue list's chaser).
     *  Invalid: none. */
    quint32 feedbackFunction(const Binding &b) const;
    /** Sends every binding's light as it is now (a controller plugged
     *  back in, a show loaded): every one, whether it changed or not. */
    void resendFeedback();

    /** What a control's light says now: that of the binding a press would
     *  fire (bindingOn()); none armed, that of one whose function runs (its
     *  press lets go); else dark. */
    Lamp controlLamp(quint32 universe, quint32 channel) const;

    /** What @a b's light says now (CS3). Dark when a press would do
     *  nothing: the target is gone, the press would be refused
     *  (surfaceMayFire(), the Q269 rule), a Stop-only on something idle, a
     *  cue list with nothing left to GO (ShowControl::standbyStep()), or
     *  the show is stopped (OutputRuleKeeper::emergencyStopped()). The
     *  emergency stop's own light is lit while the show is stopped. Never
     *  worked out here: each answer comes from the one place that owns it. */
    Lamp lamp(const Binding &b) const;
    /** A status job's state now (SpotterStatus), @a urgent (when given): a
     *  call out that needs a spotter who is not there. Main thread. */
    SpotterStatus::State spotterStatusOf(const Binding &b, bool *urgent = nullptr) const;
    /** The spotter a status job @a b shows (empty: it is gone). */
    QString statusSpotterName(const Binding &b) const;
    /** "Put the spotters on this board" (hazard workflow H4, board Q413 A):
     *  a Spotter status job for each spotter of the show not already on
     *  this board, on the board's free pads in reading order (top row
     *  first, left to right; never a pad that has a job, a desk role, a
     *  page key or the Shift key). All or nothing: refused, with the
     *  reason in @a summary, when there are no spotters or not enough
     *  free pads. @a summary says which pads when it worked. @a placed
     *  (when given) is what was bound, for an undo. Works in Operate. */
    bool putSpottersOn(quint32 universe, QString *summary, QList<Binding> *placed = nullptr);
    /** The pads of @a universe's board a status job could take now, in
     *  reading order (profile channels). */
    QList<quint32> freeStatusPads(quint32 universe) const;
    /** Why a Spotter status job cannot go on @a universe's @a channel (empty:
     *  it can): not a colour pad with a known dialect (a single-colour lamp
     *  could not tell ACTIVE from READY), or the board's Shift key. */
    QString statusJobRefusal(quint32 universe, quint32 channel) const;
    /** How @a universe's @a channel takes a status lamp. */
    SpotterStatus::Dialect statusDialect(quint32 universe, quint32 channel) const;
    /** A light in words, as the Control Map's table says it. */
    static QString lampName(Lamp lamp);
    /** The value a light is sent as, 0..255 (a MIDI velocity is half of
     *  it). @a dim false: a control that is ready stays dark, for a pad
     *  whose LEDs take a colour in the velocity and not a brightness. */
    static uchar lampValue(Lamp lamp, bool dim = true);
    /** Whether a desk on input profile @a profileName lights every button
     *  at a dim level by itself when idle, so the show must light a ready
     *  control at the profile's lit level to be seen. The one list of
     *  them: only the PMJ Black 1 (its 15/127). A pad whose Feedback
     *  LowerValue is a colour (APC mini mk2 1/26, Launchpad Mini MK3) is
     *  not one: its lamps stay as lampValue() and the Lights switch say. */
    static bool idlesDim(const QString &profileName);
    /** The lamp levels the input profile gives control @a channel of
     *  @a universe, as sent (0..255: a MIDI profile's velocities doubled,
     *  since the MIDI plugin halves them on the way out) -- only on a desk
     *  that idles dim (idlesDim()) and whose profile gives the control a
     *  dim level (a Feedback LowerValue above 0: the PMJ's 15).
     *  False: lampValue() is the light. */
    bool profileLampRange(quint32 universe, quint32 channel, uchar *dim, uchar *lit) const;
    /** The value @a lamp is sent as on @a owner's control: on a profile
     *  with its own range (profileLampRange()) lit when a press would fire
     *  it or what it fired runs, the profile's dim level otherwise (the
     *  emergency stop: always lit -- it always works -- and blinking lit /
     *  dim from an ALL OFF until the next GO); else lampValue() with the
     *  Dim switch. */
    uchar lampValueOn(const Binding &owner, Lamp lamp) const;
    /** Whether a control that is ready glows dim (the default) or stays
     *  dark. Saved with the show (Lights="onoff"). The emergency stop is
     *  never dimmed away by it: a panic button is always findable. */
    bool dimWhenReady() const { return m_dimWhenReady; }
    void setDimWhenReady(bool on);
    /** A board with a Shift key asks for it on its STOP and on the GO that
     *  releases a stop (SurfaceLayout::shiftGuardsStop()): the board's own
     *  default, or this show's word, saved with it (ShiftStop /
     *  ShiftRelease). Auto follows the board. */
    enum ShiftGuard { GuardAuto = -1, GuardOff = 0, GuardOn = 1 };
    /** "Stop needs Shift" is each board's own (board Q392): @p board is
     *  its input profile's name ("Akai APC64"); Auto follows the board's
     *  layout. Saved with the show (StopGuard Board= Shift=). A show from
     *  before, whose one ShiftStop said off (or on) for every board, gives
     *  that word to every board with a Shift key when it loads. */
    int shiftGuardStopSetting(const QString &board) const { return m_shiftStopBoards.value(board, GuardAuto); }
    void setShiftGuardStop(const QString &board, int setting);
    /** The boards this show has a word for (board -> GuardOn / GuardOff). */
    QHash<QString, int> shiftGuardStopSettings() const { return m_shiftStopBoards; }
    int shiftGuardReleaseSetting() const { return m_shiftRelease; }
    void setShiftGuardRelease(int setting);
    /** The light a running hit or function shows on universe @a universe's
     *  board, in place of its profile's lit level: a board that blinks by
     *  the value it is sent (the PMJ Black 1's OpenDeck) blinks what runs
     *  and keeps lit for what a press would fire (board Q327). @a value is
     *  as sent (0-255, a MIDI velocity doubled); -1 = the profile's lit. */
    void setRunningLampValue(quint32 universe, int value);
    /** Test hook: how long each step of the held blink lasts. */
    void setBlinkMs(int ms) { m_blinkMs = ms; }
    /** Whether the held blink is running on @a b now. */
    bool isBlinking(const Binding &b) const;
    /** Blind, as the console's Blind button has it (a mute in Design, the
     *  Blind view in Operate): the UI's toggle and whether it is on. With
     *  none set (the engine alone, a test), Blind is the output mute
     *  (InputOutputMap::setOutputInhibited()). */
    void setBlindHandler(const std::function<void()> &toggle, const std::function<bool()> &isOn)
    { m_blindToggle = toggle; m_blindOn = isOn; }
    bool blindIsOn() const;
    /** Whether the Shift key of the board on @a universe is held now (a
     *  guarded job's second control). Heard only while a guarded job is
     *  bound. */
    bool isShiftHeld(quint32 universe) const { return m_shiftDown.contains(universe); }
    /** The Shift key's channel on @a universe's board (its layout's), or
     *  invalid when it has none. */
    quint32 shiftChannelOf(quint32 universe) const;
    /** Flash group @a groupId at full (on) or let go: a mixer board's MUTE
     *  on a strip whose group master it is (BoardTransport, Cues). */
    void setGroupFlash(quint32 groupId, bool on) { flashGroup(groupId, on); }
    /** Whether the Flash of group @a groupId is held now. */
    bool isFlashing(quint32 groupId) const { return m_flashHeld.contains(groupId); }
    /** How many channels the held Flashes put at full now (0: they have no
     *  dimmer or colour to light, or no patched fixture): what a board
     *  says when a MUTE flashes nothing. */
    int flashedChannels() const { return m_flashChannels; }
    /** The light pass, asked from outside (the Blind button toggled). */
    void refreshLamps() { slotLampsMayHaveChanged(); }
    /** The cue of the Run tab's list Next song (@a dir 1) or Previous song
     *  (-1) puts on standby: its chaser's step, -1 when there is none. */
    int songStep(int dir) const;

    /** A board's default jobs from its layout ("jobs": the iCON P1-M's
     *  faders 1-8 are the show's first eight fixture groups' levels, by
     *  id), given on @a universe the first time the board is set up here
     *  (SurfaceAutoPatch::setUp()). Never over a control that has a
     *  trigger or is this computer's desk's, never a group whose level is
     *  on another control already; a fader past the show's last group is
     *  left free. Returns the jobs given (empty: none). */
    QList<Target> seedBoardJobs(quint32 universe);

    /* What a board's own set-up and paging placed (the P1-M's strips and F
       keys), by control: only these does paging move and Undo take off; a
       job a person gives one of those controls makes it theirs. An invalid
       target is a strip the board holds with nothing on it (past the show's
       last group). Saved with the show (BoardJob, BoardBank). */
    void notePlaced(quint32 universe, quint32 channel, const Target &target);
    void forgetPlaced(quint32 universe, quint32 channel);
    bool isPlaced(quint32 universe, quint32 channel) const { return m_placed.contains(key(universe, channel)); }
    Target placedOn(quint32 universe, quint32 channel) const { return m_placed.value(key(universe, channel)); }
    /** Whether @a channel's binding is still what the board placed there
     *  (none, for a strip held empty). */
    bool stillPlaced(quint32 universe, quint32 channel) const;
    /** The first group on a board's strips (BoardTransport's bank in Cues). */
    int boardBank(quint32 universe) const { return m_boardBank.value(universe, 0); }
    void setBoardBank(quint32 universe, int first);
    /** Every binding the board placed on @a universe and still has, taken
     *  off; the record and the bank forgotten. With @a profile, only what
     *  that board placed (another board's record on the universe stays).
     *  Returns how many. */
    int removePlaced(quint32 universe, const QString &profile = QString());
    /** One control a board's set-up placed, as it was (for putting it back). */
    struct PlacedRecord
    {
        quint32 channel = 0;
        Target target;
        QString by;             ///< the profile of the board that placed it
        bool held = false;      ///< the binding was still the board's own
        Binding binding;
    };
    /** What @a universe's board placed (the record removePlaced() empties). */
    QList<PlacedRecord> placedRecords(quint32 universe) const;
    /** Put back what placedRecords() listed before removePlaced(), and the bank. */
    void restorePlaced(quint32 universe, const QList<PlacedRecord> &records, int bank);
    /** Whether @a universe has a trigger the board's own set-up did not
     *  place (or one a person has since changed): what a person gave it
     *  (Assign to Control, a job on a placed control). */
    bool hasPersonalBindings(quint32 universe) const;
    /** How long a touch with no fader move counts (a sensor stuck on, a
     *  touch-off lost): after it the motor follows again. */
    void setTouchExpiryMs(int ms) { m_touchExpiryMs = ms; }
    /** Whether a hand is on motor fader @a channel of @a universe now (its
     *  layout's "touch" sensor is held): its motor is sent nothing. */
    bool isFaderTouched(quint32 universe, quint32 channel) const
    { return m_faderTouched.contains(key(universe, channel)); }

    /** This computer's desk's STOP, GO and Back where they are live, as
     *  this map lights them: the one lamp writer of every control (an
     *  overlay leaves them alone). The STOP's light is the show's stop's,
     *  GO's and Back's the show's GO and Back of the Run tab's list, but
     *  always armed (the desk works in either mode). And this computer's
     *  live console jobs (board Q431): each a binding the map fires and
     *  lights as a show's job, never saved. */
    QList<Binding> deskLamps() const { return m_deskLamps; }
    /** The controls with the Fire Hit job (it fires ShowTreeController::
     *  nextHitToFire()): the show's and this computer's console jobs. */
    QList<Binding> fireHitControls() const
    {
        QList<Binding> out;
        for (const QList<Binding> *list : { &m_bindings, &m_deskLamps })
            for (const Binding &b : *list)
                if (b.target.type == FireHitTarget)
                    out << b;
        return out;
    }

public slots:
    /** This computer's desk changed (DeskRecord::changed: a role learned,
     *  live, unplugged, turned off): its lamps, the show's fallbacks'
     *  arming (Q314) and their lights follow. */
    void slotDeskChanged();

    /** A board came or went, or a Virtual Console widget's input changed:
     *  which keys are hit buttons is worked out again, once per turn. */
    void queueHitKeys();

signals:
    /** A binding was added, removed or changed. */
    void bindingsChanged();
    /** listen(): the control pressed. */
    void heard(quint32 universe, quint32 channel);
    /** listenForButton(): the first press was heard; press it again. */
    void confirming(quint32 universe, quint32 channel);
    /** A MIDI or OSC press was not carried out (not armed in Design, a hit's
     *  place not live), in words: the footer and the Control Map say so. */
    void blocked(const QString &why);
    /** listenForButton(): that control is not a button, in words. */
    void refused(const QString &why);
    /** A control fired its target: what it did, in words. */
    void fired(const QString &what);
    /** A board's Design / Operate key (DesignOperateTarget) asks the app to
     *  go to Operate (@a toOperate) or back to Design: the app's own way,
     *  with its questions (App::slotModeOperate(), slotModeDesignAsked()). */
    void modeSwitchAsked(bool toOperate);
    /** The stop's control was seen moving like a fader (or its state
     *  changed): the panel shows it. */
    void stopStateChanged();
    /** A control's first value after its device came back (a replug, a
     *  wake) on @a universe / @a channel was taken for the device's state
     *  dump and ignored (phase R): the stop's (@a what "STOP", at most one
     *  value per replug) or a trigger's or VC button's (@a what "GO of
     *  Main", said once per control and replug; isTriggerDump()).
     *  InputDeviceNotices says so. */
    void stateDumpIgnored(quint32 universe, quint32 channel, const QString &what);
    /** What isArmed() says may have changed (the mode, the Run tab's
     *  list, the Show Tree's selection, a cue list moving on). */
    void armingChanged();
    /** The Run tab's list changed (a pick, a show loaded or cleared). */
    void runTabListChanged(quint32 listId);
    /** A light may say something else now (CS3): the Control Map's table
     *  reads lamp() again. Not per frame: on a GO, a list stopped, a
     *  function started or stopped, the arming, the mode, the stop. */
    void lampsChanged();
    /** A Shift guard setting changed (setShiftGuardStop() / Release()). */
    void shiftGuardsChanged();

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    bool saveXML(QXmlStreamWriter *doc) const;
    bool loadXML(QXmlStreamReader &root);

private slots:
    void slotFunctionStarted(quint32 id);
    void slotFunctionStopped(quint32 id);
    void slotFunctionRemoved(quint32 id);
    /** A GO, a list stopped, a function started or stopped, the arming,
     *  the mode, an emergency stop struck or ended, a tree edit: asks for
     *  a light pass. One pass per turn of the event loop, however many
     *  events arrive in it -- a pass asks ShowControl for each cue-list
     *  binding's standby cue, and that takes the Chaser mutexes the
     *  MasterTimer thread holds while it steps. Queued twice over, in
     *  fact: the signals arrive on their own threads. */
    void slotLampsMayHaveChanged();
    /** The Show Tree changed: a trigger whose place went away is widened
     *  (fixPlaces()); not while a show loads (Doc::loaded does it then). */
    void slotTreeChanged();
    /** The double-GO guard held a command on cue list @a chaserId: every
     *  control that GOes it blinks twice (ShowControl::commandHeld). */
    void slotGuardHeld(const QString &text, quint32 chaserId);
    void slotInputDeviceConnected();
    /** A controller went away or came back: a press it held is let go. */
    void slotInputDeviceChanged(quint32 universe);
    /** A controller came back: what it sends first may be its state dump. */
    void slotInputDeviceBack(quint32 universe);

private:
    static quint64 key(quint32 universe, quint32 channel)
    { return (quint64(universe) << 32) | channel; }
    static quint64 targetKey(const Target &t) { return (quint64(t.type) << 32) | t.id; }
    /** A place as a key (a song's has its key in it). */
    static QString placeKey(const Place &p)
    { return QStringLiteral("%1:%2:%3").arg(int(p.scope)).arg(p.id).arg(p.song); }
    /** The song cue @a cueId is in, as a place (Everywhere: none). */
    Place songOfCue(quint32 cueId) const;
    /** Whether the Run tab's list's standby cue (or live cue) is in song @a place. */
    bool runListOnSong(const Place &place) const;
    /** A trigger whose place is gone (its cue, list or production
     *  deleted) moves out, as a scoped hit does: to its production, else
     *  everywhere (a place another trigger on the control has is passed
     *  over while a wider one is free; with none free it is held where it
     *  is, never armed, and not made to step through with that trigger).
     *  Said in placeNote(). A widened one
     *  whose place comes back (Undo) goes back to it. Marks the show
     *  modified when it moved one. */
    void fixPlaces(bool fromEdit = false);
    /** Whether a trigger @a b can ever work at @a place: it is in the show,
     *  and for a hit, not apart from where the hit lives now. */
    bool isPlaceUsable(const Binding &b, const Place &place) const;
    /** Remembers each live place's production and name, so a place that
     *  goes can still be widened and named. */
    void rememberPlaces();
    /** Rebuilds the lookups and (dis)connects input and feedback. */
    void changed(bool modified);
    void rebuild();
    void updateConnections();
    /** @return whether the press may start things (its release acts).
     *  @a placeLive false: its place is not live, it may only let go. */
    bool press(const Binding &b, bool placeLive = true);
    /** The binding a press of control @a k fires: the next of the armed
     *  ones; @a advance moves the step on. False: none is armed. */
    bool pick(quint64 k, Binding *out, bool advance) const;
    /** A binding on control @a k whose function runs (narrowest first):
     *  with none armed, a press of it still lets go. Null: none. */
    const Binding *runningOn(quint64 k) const;
    /** Whether binding @a b may have its control now: its place is live,
     *  and a hit may fire. */
    bool holdsControl(const Binding &b) const;
    /** The bindings on control @a k that a GO-class trigger keeps from it,
     *  each with the one that does (index in m_bindings). Worked out among
     *  armed ones only, to a fixed point: a trigger kept from its control
     *  for another reason (a board key, this computer's desk, a song held)
     *  shadows nothing, and one only a shadowed GO stood in front of arms. */
    QHash<int, int> shadowedOn(quint64 k) const;
    /** Whether @a place is live by what plays (the hits' rule), not by what
     *  is selected in Design. */
    bool placeRuns(const Place &place) const;
    /** Design: cue @a cueId, or a sub-cue of it, is selected in the Show Tree. */
    bool isCueSelected(quint32 cueId) const;
    /** A hit binding on control @a k whose place is live but which may not
     *  fire (its own place is not live). Null: none. */
    const Binding *refusedHitOn(quint64 k) const;
    /** Says why a press of control @a k fired nothing armed. */
    void sayNotLive(quint64 k);
    /** The cue list of cue @a cueId (a sub-cue's: its cue's). */
    quint32 listOfCueId(quint32 cueId) const;
    /** The binding whose light control @a k shows (null: dark). */
    const Binding *lampOwner(quint64 k) const;
    /** This computer's live console job on control @a k (null: none). */
    const Binding *deskJobAt(quint64 k) const;
    const Binding *hitKeyAt(quint64 k) const;
    /** m_hitKeys from the show's hit buttons and the boards patched now. */
    QList<Binding> makeHitKeys() const;
    /** What the show's hit buttons say control @a k does (HitButtons::liveJob()). */
    int hitButtonJob(quint64 k) const;
    /** The emergency stop's binding when it is on control @a k. */
    const Binding *stopOn(quint64 k) const;
    /** Sends control @a k's light (dark when nothing is bound there now). */
    void sendControlLamp(quint32 universe, quint32 channel, bool force);
    void release(const Binding &b);
    /** The emergency stop: ALL OFF through ShowControl::run() (never held). */
    void emergencyStop(const Binding &b, uchar value);
    /** A board job's press (Q355): carried out, or refused and said why
     *  (a guarded job without Shift). True when it did something its
     *  release lets go of (a Flash). */
    bool pressJob(const Binding &b);
    void releaseJob(const Binding &b);
    /** A fader job's value (every value, 0 too). */
    void faderJob(const Binding &b, uchar value);
    /** What fader job @a target is at now, 0..255 (-1: nothing to say: the
     *  group or the speed master is gone). */
    int faderJobValue(const Target &target) const;
    /** Whether @a channel of @a universe is a motor fader (its profile's
     *  Facts Fader="Motorised"): its "lamp" moves it. */
    bool isMotorFader(quint32 universe, quint32 channel) const;
    /** A motor fader with a fader job follows the job (a group's level
     *  moved on the screen): sent where the job is, unless a hand is on it.
     *  A plain fader is sent nothing (it has no light). */
    void sendFaderToMotor(const Binding &owner, bool force);
    /** A motor fader's touch sensor (its layout's "touch") on @a channel:
     *  held, its motor is left alone; let go, it is sent its job's value. */
    void noteFaderTouch(quint32 universe, quint32 channel, uchar value);
    /** What a board job's light says (lamp()). */
    Lamp jobLamp(const Binding &b) const;
    /** Sub GO's light (jobLamp()): waiting while a press would fire the
     *  next sub-cue or a hit, standby while it would turn an "on" hit off,
     *  off when it would do nothing. */
    Lamp subGoLamp() const;
    /** The fader job on control @a k (null: none). */
    const Binding *faderJobOn(quint64 k) const;
    /** Flash group @a groupId at full (on) or let go. */
    void flashGroup(quint32 groupId, bool on);
    /** Every Flash let go of (the emergency stop) */
    void dropFlashes();
    /** Notes the board's Shift going down or up. */
    void noteShift(quint32 universe, quint32 channel, uchar value);
    /** blocked(), said once per hold of control @a k */
    void say(quint64 k, const QString &why);
    /** listenForButton(): one control heard while learning. */
    bool learnButtonHeard(quint32 universe, quint32 channel, uchar value);
    /** Every value heard while learning: what learnSawFader() and
     *  learnSawLatching() read. */
    void observeLearn(quint64 k, uchar value);
    /** What the footer says of a hit fired by a key: on, or muted on its strip (Design). */
    QString hitOnText(quint32 hitId, const QString &what, bool overPreview) const;
    /** Starts, stops or toggles (start: 1, stop: 0, toggle: -1) a function. */
    void actOnFunction(quint32 fid, int how, const QString &what, quint32 hitId = 0xFFFFFFFF);
    void goList(const Binding &b, bool stop);
    /** The cue list @a b GOes: for a cue, its step and sub-cue in it
     *  (@a subCue -1: a main cue). Null: it has none (or a sub-cue the
     *  list no longer holds). What goList() sends and what lamp() reads,
     *  so they can never disagree. */
    Chaser *targetChaser(const Binding &b, int *step = nullptr, int *subCue = nullptr) const;
    /** Pushes @a b's light when lamp() says something else than was last
     *  sent to that control (always with @a force: a device plugged back
     *  in). A light nothing changed about sends nothing, so a mode switch
     *  with forty bindings does not flood a MIDI line. */
    void sendLamp(const Binding &b, bool force = false);
    /** @a behaviour: a MIDI channel offset for the pad's own pattern (a
     *  status pad's pulse and blink); -1: the profile's. */
    void sendLampValue(const Binding &b, uchar value, bool force, int behaviour = -1);
    /** The lamp rule's state of @a lamp on @a owner's control (SurfaceLamps). */
    SurfaceLamps::State lampState(const Binding &owner, Lamp lamp) const;
    /** What @a state is sent as on @a owner's control by its board's
     *  layout ("lampLevels"); false: the board has none (the old levels,
     *  lampValueOn()) or idles dim (the PMJ's profile range). */
    bool layoutWire(const Binding &owner, SurfaceLamps::State state, SurfaceLamps::Wire *w) const;
    /** A status job's pad: its state's colour and pattern (SpotterStatus). */
    void sendStatusLamp(const Binding &b, bool force);
    /** One step of the console's own blink for the status pads that need it. */
    void statusTick();
    /** Every binding's light (sendLamp() each). */
    void sendLamps(bool force, quint32 onlyUniverse = UINT_MAX);
    /** The light of a control that fires nothing any more: dark. */
    void darkenLamp(const Binding &b);
    /** One step of the held blink (on, off, on, off, then the truth). */
    void blinkStep();

private:
    Doc *m_doc;
    BoardTransport *m_transport = nullptr;
    EncoderBank *m_encoderBank = nullptr;
    SurfacePages *m_surfacePages = nullptr;
    P1mScreen *m_p1mScreen = nullptr;
    CueScreen *m_cueScreen = nullptr;
    EditLive *m_editLive = nullptr;
    LayerRides *m_layerRides = nullptr;
    BlackoutKeyGuard *m_blackoutGuard = nullptr;
    /** Bound controls seen as a game pad's (notePadControls()): sticky, so
     *  one stays refused after its pad has gone. */
    QSet<quint64> m_padControls;
    void notePadControls();
    void repatchPadControls(quint32 universe);
    QList<Binding> m_bindings;
    /** control -> indexes in m_bindings (several: at different places, or
     *  stepping through at one) */
    QHash<quint64, QList<int>> m_byControl;
    /** Q303: per control and per place on it (placeKey()), the ones it
     *  last stepped through there and the next one's index; a change of
     *  what is at that place starts again at the first. Per place, so a
     *  narrower place taking the control for a cue leaves the wider one's
     *  turn where it was (stepping through its cues keeps it). */
    mutable QHash<quint64, QHash<QString, QPair<QList<Target>, int>>> m_step;
    /** controls held down (a press is an edge from 0) */
    QSet<quint64> m_down;
    /** the press a learn heard, until its release */
    QSet<quint64> m_swallow;
    /** Momentary functions a press started (the release stops only those) */
    /** The hit each held Fire Hit control or hit button plays, by its key(). */
    QHash<quint64, quint32> m_fireHeld;
    QSet<quint32> m_heldStarted;
    /** presses that started something (their release lets go; a refused
     *  press has nothing to let go) */
    QSet<quint64> m_fired;
    bool m_listening = false;
    bool m_learnBind = false;
    bool m_learnButton = false;
    /** listenForButton(): the control pressed once, the value it sent, and
     *  whether it was let go since */
    quint64 m_pendingKey = 0;
    bool m_pending = false;
    bool m_pendingReleased = false;
    uchar m_pendingValue = 0;
    QElapsedTimer m_pendingAt;
    /** controls heard while learning a button that sent more than a button
     *  does: a fader stays refused even when its sweep passes through 0 */
    QSet<quint64> m_notButtons;
    /** how long a first press waits for its second */
    int m_confirmMs = 15000;
    /** What a control sent while learning (observeLearn()). */
    struct LearnSeen
    {
        uchar last = 0;
        bool any = false;
        QElapsedTimer at;
        bool fader = false;
        uchar on = 0;           //!< a latching run's one "on" value
        int latchSteps = 0;     //!< on, 0, on...: 3 is a latching button
        bool quickRelease = false;  //!< a release under m_latchHoldMs: momentary
    };
    QHash<quint64, LearnSeen> m_learnSeen;
    int m_latchGapMs = 400;
    /** a 0 this soon after the on is a press let go, not a latch's 0 */
    int m_latchHoldMs = 1500;
    /** repeats of the emergency stop's press inside this are one */
    int m_estopDebounceMs = 1000;
    /** What a stop's control last sent: the value, when, whether a 0 (a
     *  release) came since, and whether this run of values moves like a
     *  fader. See emergencyStop(). */
    struct StopHold
    {
        uchar value = 0;
        QElapsedTimer last;
        bool released = false;
        QElapsedTimer lastFired;    //!< the last ALL OFF this control sent (invalid: none)
    };
    QHash<quint64, StopHold> m_estopHeld;
    /** The state-dump guard (phase R): when each universe's device came
     *  back, the stop controls heard since, and those whose first value
     *  was 0 (a button at rest: the next value, if non-zero and inside the
     *  window, is the device's dump, not a press; ignored once, then the
     *  guard is off). */
    QHash<quint32, QElapsedTimer> m_backAt;
    /** A show trigger on a key of its board's stop chord (the MaizeDMX's X9,
     *  the PMJ's Seq and O) fires when the key is let go, and only when the
     *  chord's other key was not pressed meanwhile: the chord is the stop's,
     *  never the trigger's too. Waiting presses (their value), the ones the
     *  other key spoiled, and the presses the stop took (the other key was
     *  already down). */
    QHash<quint64, uchar> m_chordWait;
    QSet<quint64> m_chordSpoiled;
    QSet<quint64> m_chordEaten;
    bool m_chordReplay = false;
    /** Forget @p universe's held chord keys (UINT_MAX: every board's). */
    void dropChordKeys(quint32 universe);
    /** A press this map still owes a release: fired, or a chord key waiting or taken. */
    bool heldHere(quint64 k) const { return m_down.contains(k) || m_chordWait.contains(k) || m_chordEaten.contains(k); }
    QSet<quint64> m_backHeard;
    QSet<quint64> m_backAtRest;
    /** isTriggerDump(): the controls that sent a 0 since their device came
     *  back (their next press is a press), and those whose ignored dump
     *  was said. */
    QSet<quint64> m_backReleased;
    QSet<quint64> m_backSaid;
    /** slotInputDeviceChanged() letting go of held controls: its 0s are
     *  not the device's, and never arm a control (isTriggerDump()). */
    bool m_releasingLost = false;
    /** What a trigger dump on @a k is called: "GO of Main", "Back of Main",
     *  else targetName(). */
    QString dumpName(quint64 k) const;
    int m_dumpWindowMs = 500;
    int m_dumpBurstMs = kDumpBurstMs;
    /** slotDeskChanged(): the desk's roles as lamps (deskLamps()). */
    QList<Binding> m_deskLamps;
    /** The hit buttons on the boards here (hitKeys()). */
    QList<Binding> m_hitKeys;
    bool m_hitKeysQueued = false;
    /** The desk's lamp on control @a k (null: none). */
    const Binding *deskLampOn(quint64 k) const;
    /** The desk's GO and Back aim at the Run tab's list as it is now. */
    void refreshDeskTargets();
    /** Whether anything here has a light: a binding or a desk role. */
    bool hasLamps() const { return !m_bindings.isEmpty() || !m_deskLamps.isEmpty() || !m_hitKeys.isEmpty(); }
    bool m_deviceResendConnected = false;
    /** Whether the stop's value @a value on @a k is part of a state dump
     *  (and is ignored). */
    bool isStateDump(quint64 k, uchar value);
    /** stop controls seen moving like a fader: shown loudly (the panel, one
     *  footer line) until the stop is bound again; never stops them firing */
    QSet<quint64> m_estopFlagged;
    /** a refused press said once per hold (and once a second) */
    QHash<quint64, QElapsedTimer> m_blockedHeld;
    /** when a press that taught a control was swallowed, and the controls
     *  that have sent a value since (a second one ends the swallow) */
    QHash<quint64, QElapsedTimer> m_swallowAt;
    QSet<quint64> m_swallowSeen;
    void endSwallow(quint64 k) { m_swallow.remove(k); m_swallowAt.remove(k); m_swallowSeen.remove(k); }
    /** the binding each held control pressed: its release acts on it, not
     *  on what the control is bound to by then */
    QHash<quint64, Binding> m_pressed;
    Binding m_learning;
    /** key bindings in m_bindings */
    int m_keyBindings = 0;
    quint32 m_runTabList = 0xFFFFFFFF;
    QList<Target> m_selected;
    void slotPreviewChanged();
    quint32 m_shownCue = 0xFFFFFFFF;    ///< slotPreviewChanged(): the last one said
    QList<Place> m_selectedSongs;
    /** Triggers a newer build wrote, kept as they came (keptTriggers()). */
    QList<KeptTrigger> m_kept;
    /** What a newer build wrote on the emergency stop's trigger that this
     *  one does not read: the stop stays armed, and this goes back on save. */
    QList<QPair<QString, QString>> m_stopExtra;
    bool m_inputConnected = false;
    bool m_feedbackConnected = false;
    /** The status sources behind the lights (CS3): ShowControl and the
     *  OutputRuleKeeper, connected only while there is a binding. */
    bool m_stateConnected = false;
    /** The last value sent to each control, so only a change is sent. */
    QHash<quint64, int> m_lampSent;
    /** A control that is ready glows dim; off for a pad whose LEDs take a
     *  colour in the velocity (the APCs) and show nothing at a dim level. */
    bool m_dimWhenReady = true;
    QHash<QString, int> m_shiftStopBoards;    ///< board (profile) -> GuardOn / GuardOff
    int m_shiftRelease = GuardAuto;
    QHash<quint32, uchar> m_runningLamp;     ///< setRunningLampValue()
    /** Each place a trigger has, while it is in the show: its production
     *  and its name (placeKey()). */
    struct PlaceHome
    {
        quint32 production = 0xFFFFFFFF;
        QString name;
    };
    QHash<QString, PlaceHome> m_placeHomes;
    /** Triggers widened because their place went (targetKey()): where
     *  they were and what it was called. */
    struct Widened
    {
        Place from;
        QString fromName;
        Place to;
    };
    QHash<quint64, Widened> m_widened;
    /** Song triggers held (targetKey()): their song is gone (its anchor cue
     *  deleted, or no song under the numbering scheme it had), or it moved
     *  where another trigger is and its list had one too. Kept where they
     *  were, never armed, said in placeNote(), saved (ScopeHeld="1"), and
     *  armed again only when their anchor heads a song again with room for
     *  them. The song's name as it was. */
    struct HeldSong
    {
        QString name;
        /** A hit's trigger held because its hit moved where this control
         *  already has another trigger: the hit's place in words (empty:
         *  its song is gone). */
        QString hitPlace;
    };
    QHash<quint64, HeldSong> m_heldSongs;
    /** The song a song place is now, by its anchor and scheme (an old
     *  file's, with none: by its key, once). Its anchor cue deleted, the
     *  song is the one the first surviving of @a cues (the song's cues
     *  when it was last found) is in -- never a song by its number alone.
     *  False: it is no song now. */
    bool resolveSong(const Place &place, Place *out, const QList<quint32> *cues = nullptr) const;
    /** Why a held song trigger does nothing, without its name. */
    QString heldReason(const Target &target) const;
    /** One trigger's place as fixPlaces() leaves it, for an Undo of the tree
     *  step it followed (attachToLastStep()): the place with its anchor,
     *  whether it is widened (and from where) and whether it is held. */
    struct PlaceEntry
    {
        Place place;
        bool widened = false;
        Widened was;
        bool held = false;
        HeldSong heldSong;
        bool operator==(const PlaceEntry &o) const;
        bool operator!=(const PlaceEntry &o) const { return !(*this == o); }
    };
    PlaceEntry placeEntry(const Binding &b) const;
    /** For each trigger whose place a step's fix-up changed: as it was
     *  before, and as the fix-up left it. */
    struct PlaceChange
    {
        PlaceEntry before;
        PlaceEntry after;
    };
    /** Puts each of @a changes back to its @a before (Undo) or forward to
     *  its after (Redo) -- only a trigger that still has the other one (a
     *  place changed by hand since is left alone) -- with no fix-up of its
     *  own: the tree it belongs to comes next. */
    void restorePlaces(const QHash<quint64, PlaceChange> &changes, bool back);
    /** Each song trigger's song's cues when it was last found (targetKey()):
     *  what its anchor is taken again from when the anchor cue goes. */
    QHash<quint64, QList<quint32>> m_songCues;
    /** The last tree step whose fix-up was attached (ShowTreeController::undoStamp()). */
    quint64 m_stampSeen = 0;
    /** The bindings blinking because the guard held a command on their
     *  cue list, how many steps of the blink are left (0: none), and
     *  whether a chain is in flight -- which the counter cannot say: it is
     *  0 through the last step's wait, and a hold landing there must not
     *  start a second chain on the same counter. */
    QList<Binding> m_blinking;
    int m_blinkLeft = 0;
    bool m_blinkRunning = false;
    int m_blinkMs = 150;
    /** The stop's blink after an ALL OFF on a desk that idles dim: lit /
     *  dim every m_blinkMs until the show runs again. */
    class QTimer *m_stopBlink = nullptr;
    /** The status pads' blink where the board does not do it (running only while one needs it) */
    class QTimer *m_statusBlink = nullptr;
    int m_statusPhase = 0;
    bool m_stopBlinkLit = true;
    void stopBlinkStep();
    /** A light pass is waiting: everything that can change a light (a
     *  function started or stopped, a GO, the arming, a tree edit) asks
     *  for one, and a whole batch of them is one pass. */
    bool m_lampsQueued = false;

    /* Board jobs (Q355) */
    std::function<void()> m_blindToggle;
    std::function<bool()> m_blindOn;
    /** universes whose board's Shift is held */
    QSet<quint32> m_shiftDown;
    /** bindings that need Shift, and fader jobs: counted at rebuild() */
    int m_guardedJobs = 0;
    int m_faderJobs = 0;
    /** groups whose Flash is held, and the layer it writes on */
    QSet<quint32> m_flashHeld;
    int m_flashChannels = 0;        //!< the channels of the held Flashes put at full
    OutputLayer *m_flashLayer = nullptr;
    /** each fader job's pick-up (control key), and the job it picks up for
     *  (type << 32 | id): another job on the control starts over */
    QHash<quint64, FaderPickup> m_pickups;
    QHash<quint64, quint64> m_pickupJob;
    /** where the app last put each job's motor fader and when (steady ms),
     *  until the fader's first report after that: motorPutAt() */
    struct MotorPut
    {
        int at = -1;
        qint64 when = 0;
    };
    QHash<quint64, MotorPut> m_motorPut;
    int m_motorTravelMs = 300;
    /** Where control @a k's motor put its fader, when @a value is its first
     *  report since and no further off than a hand moves it in one (else
     *  -1). Asked once per send. */
    int motorPutAt(quint64 k, uchar value);
    /** motor faders (control keys) a hand is on (noteFaderTouch()) */
    QSet<quint64> m_faderTouched;
    /** when each touched fader last moved or was touched (m_touchClock ms) */
    QHash<quint64, qint64> m_touchSeen;
    QElapsedTimer m_touchClock;
    class QTimer *m_touchTimer = nullptr;
    int m_touchExpiryMs = 10000;
    /** a touch with no move for m_touchExpiryMs is let go of (its motor sent) */
    void expireTouches();
    /** every touch held on @a universe forgotten (its board went or changed) */
    void dropTouches(quint32 universe);
    /** The iCON P1-M's old SHIFT / TRACK panel notes (198, 168) are LATCH / FLIP (206, 178). */
    quint32 p1mKeyNow(quint32 universe, quint32 channel) const;
    bool migrateP1mKeys(quint32 universe);
    /** the controls a board placed (notePlaced()) and its bank */
    QHash<quint64, Target> m_placed;
    QHash<quint64, QString> m_placedBy;     ///< the profile of the board that placed it
    QHash<quint32, int> m_boardBank;
    /** the Effect size fader's last level, 0..255 (255: as made) */
    int m_effectSize = 255;
};

/** @} */

#endif
