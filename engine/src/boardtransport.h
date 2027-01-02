/*
  Q Light Controller Plus - qlcconsole
  boardtransport.h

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

#ifndef BOARDTRANSPORT_H
#define BOARDTRANSPORT_H

#include <functional>
#include <QElapsedTimer>
#include <QObject>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

#include "qlcengine_export.h"
#include "surfacelamps.h"

class QTimer;
class Doc;
class Show;
class Track;
class SurfaceLayout;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A mixer board's channel strips and transport keys (docs/features/
 * control-surfaces.md, "The iCON P1-M"): its layout's "strips" and
 * "transport". The board is in one of two modes, said on its footer chip
 * ("P1-M: Cues · 1-8", "P1-M: Timeline · 1-8") and switched only by its
 * mode key ("transport": "mode", the P1-M's TRACK), never by where the
 * mouse is: in Operate the switch takes the modifier too (the P1-M's LATCH: two controls), so a
 * show is never surprised by it.
 *
 *  - Cues: the transport is this computer's desk (PLAY GO, REW Back,
 *    Shift+STOP the stop); the strips are the show's fixture groups, eight
 *    at a time: the fader the group's level and MUTE its Flash (ControlMap
 *    jobs, given when the board was set up), SEL selects the group in
 *    Build and is lit while it is selected. SOLO and REC are free.
 *  - Timeline: the transport plays the Timeline (setTimeline(): the UI's
 *    show view), each strip is one of its tracks: the fader the track's
 *    intensity (its motor follows it), SEL selects it, MUTE, SOLO and REC
 *    mute, solo and arm it, each lit. PLAY plays (or pauses), STOP stops
 *    (Shift+STOP is still the emergency stop, and Shift+PLAY still
 *    releases one), REW and FF go to the previous and next marker,
 *    RECORD drops a marker at the playhead, CYCLE (the P1-M's LOOP) turns
 *    the Timeline's Cycle on / off and is lit while it is on, the jog
 *    scrubs (Shift: zooms).
 *
 * BANK and CHANNEL left / right page the tracks by 8 and by 1 in the
 * Timeline; the page is said in the Board Log and on the chip, and a board
 * with a Mackie scribble strip is written with the strips' names.
 *
 * Group masters (2026-12-07, Branson: "uniquely assigned, not just
 * randomly"): in Cues a strip's fader is a group master only for the group
 * a person gave it (a GroupLevel binding on the fader: the board's map, or
 * SEL held + the strip's V-Pot turned through the groups and pushed, in
 * Design). An unassigned strip does nothing: "--" on its scribble strip,
 * its motor parked at 0. MUTE flashes the strip's group, SEL selects it.
 *
 * Run-mode keys (docs/design/XTOUCH_RUN_MODES.md): a layout's "modeKeys"
 * (the X-Touch's MIDI = Cues, INPUTS = Timeline) pick a mode with one key
 * (SHIFT + the key in Operate), lit while it is the mode. In the Timeline
 * a board with "timecodeDisplay": "mcu" shows the playhead as time or bars
 * and beats (SMPTE/BEATS flips it), NUDGE makes REW / FF step a beat (or a
 * second), CLICK flashes its lamp on the beat, MARKER drops a marker.
 * Shift + STOP stays the emergency stop and the master the Grand Master
 * in every mode: neither is ever this object's.
 *
 * What it owns() in a mode, ControlMap and DeskRecord leave alone (their
 * lights included). GUI thread only.
 */
class QLC_ENGINE_EXPORT BoardTransport final : public QObject
{
    Q_OBJECT
    friend class CueScreen;            // mcuSysEx(): one way out to a Mackie board
    friend class ShowManager_Test;     // the jog on a real running show

public:
    explicit BoardTransport(Doc *doc, QObject *parent = nullptr);

    /** Cues and Timeline run the show; ShowTree edits the selected cue's
     *  layers from the strips, Build the Workbench's layers
     *  (docs/design/XTOUCH_RUN_MODES.md, phase 2). */
    enum Mode { Cues = 0, Timeline, ShowTree, Build,
                /** The speed masters (USER on the X-Touch, owner 2026-12-18):
                 *  a strip a master, the last the main beat clock. A run
                 *  control: any mode, Design or Operate, saves nothing; its
                 *  key again goes back to the mode it came from
                 *  (boardtransportspeed.cpp). */
                Speed };
    /** ShowTree or Build: the strips are layers to edit. */
    static bool isEditMode(Mode m) { return m == ShowTree || m == Build; }

    /** One setting of an effect on a layer, as the layer page lists it
     *  (the Effect level's faders, left to right). */
    struct EffectSetting
    {
        QString key;            ///< the effect look's key ("Effect.Dimmer")
        QString param;          ///< the script parameter
        QString label;          ///< what a person reads ("Speed")
        QString text;           ///< its value as the page writes it ("2.0", "Sine")
        double min = 0.0, max = 1.0, value = 0.0;
        int choices = 0;        ///< a list's length (0: a number)
        /** A rate (cycles per second, 0 to 20): the fader's travel even per
         *  factor, not per step, so its slow end is not crushed into the
         *  bottom few millimetres (bench walk XB20, 12-20: 0.2 of 0-20 sat
         *  in the bottom three steps). The bottom is the setting's minimum. */
        bool logScale = false;
        bool tracked = false;   ///< carried in, not this cue's own
        quint32 fromCue = 0xFFFFFFFF;
    };
    /** A setting's fader position (0-255) and back. */
    static int effectPosition(const EffectSetting &s);
    static double effectValueAt(const EffectSetting &s, int position);

    /** The Show Tree the UI shows (ShowTreeView): what Show Tree mode's
     *  SEL, jog and SAVE reach. Any member may be empty. */
    struct EditHandler
    {
        /** The jog: cue @a cueId selected on the screen (never GO). */
        std::function<void(quint32 cueId)> showCue;
        /** SEL: layer @a layerId of cue @a cueId opened in the Workbench. */
        std::function<void(quint32 cueId, quint32 layerId)> openLayer;
        /** The layer open in the Workbench or on the page (SEL's lamp). */
        std::function<quint32()> openLayerId;
        /** SAVE: the show saved. False (@a why): not saved. */
        std::function<bool(QString *why)> save;
        /** The Effect level: the settings of the effects on layer @a layerId
         *  of cue @a cueId, in the order the layer page lists them. */
        std::function<QList<EffectSetting>(quint32 cueId, quint32 layerId)> effectSettings;
        /** A fader on the Effect level: @a param of effect @a key set to
         *  @a value in that cue (its own; a shared effect forked for it
         *  first), one undo step a gesture. False: nothing changed. */
        std::function<bool(quint32 cueId, quint32 layerId, const QString &key, const QString &param,
                           double value)> setEffectSetting;
        /** The jog on the Effect level (spare-keys plan step 4): the
         *  effects the layer's first effect can be swapped for, in turn
         *  order, and in @a current the one it plays (-1: none of them). */
        std::function<QStringList(quint32 cueId, quint32 layerId, int *current)> effectChoices;
        /** That effect swapped for effectChoices()' @a index in this cue
         *  (its own copy), one Show Tree step. False: nothing changed. */
        std::function<bool(quint32 cueId, quint32 layerId, int index)> chooseEffect;
        /** The layer's first effect as the show names it ("Breathe"; empty: none). */
        std::function<QString(quint32 cueId, quint32 layerId)> effectName;
    };
    void setEditHandler(const EditHandler &handler);
    void clearEditHandler() { setEditHandler(EditHandler()); }

    /** What a strip's SEL stands for in a command: one of these. */
    struct StripItem
    {
        quint32 group = 0xFFFFFFFF;     ///< Cues: the group it masters
        quint32 cue = 0xFFFFFFFF;       ///< Show Tree, Build: its layer's cue...
        quint32 layer = 0xFFFFFFFF;     ///< ...and the layer
        quint32 hit = 0xFFFFFFFF;       ///< a hit of the cue
        quint32 light = 0xFFFFFFFF;     ///< inside a layer: a light
        int row = -1;                   ///< Build: a layer of what the Workbench has open, no cue's

        bool isEmpty() const;
    };
    StripItem stripItem(quint32 universe, int strip) const;

    /** A command half typed in the window (UX-92, boardtransporttyping.cpp):
     *  while there is one, SEL puts what its strip is in that line, and Show
     *  Tree mode's jog steps the cue in it. Only those: a fader, MUTE, SOLO,
     *  GO, STOP and every other key keep their job. */
    struct TypingHandler
    {
        std::function<bool()> active;
        /** It can go in the line next: its SEL is lit. */
        std::function<bool(const StripItem &)> fits;
        /** Put in; what to say of it ("Copy Towers", "This needs a cue"). */
        std::function<QString(const StripItem &)> put;
        /** The jog: @a steps cues on. */
        std::function<void(int steps)> step;
    };
    void setTypingHandler(const TypingHandler &handler);
    bool isTyping() const { return m_typing.active && m_typing.active(); }
    /** @a item into the half-typed line, said for @a board ("X-Touch").
     *  False: no command is half typed, or it is nothing. */
    bool typeItem(const StripItem &item, const QString &board, QString *line = nullptr);
    /** The half-typed line changed, began or ended: SEL's lamps follow. */
    void typingChanged();
    /** The cue Show Tree mode edits: the Show Tree's selection (invalid: none). */
    quint32 editCue() const;
    /** The layers of editCue() in the Show Tree's order (each once). */
    QList<quint32> editLayers() const;
    /** The Show Tree layer on strip @p strip in Show Tree or Build mode
     *  (invalid: none, or a Workbench layer that is not a cue's). */
    quint32 stripLayer(quint32 universe, int strip) const;
    /** The cue's hit on strip @p strip (Show Tree mode, the cue's level,
     *  after its layers; invalid: none). */
    quint32 stripHit(quint32 universe, int strip) const;
    /** Show Tree mode, the cue's level: the target strip @p strip moves, after
     *  the cue's hits (none: kNone). */
    quint32 stripMove(quint32 universe, int strip) const;
    /** A hit's level as its fader shows it: set and not stored yet, else
     *  the highest of its lights' (hazards left out); -1: none to set. */
    int hitLevel(quint32 hitId) const;
    bool hasHitRides() const { return !m_hitRides.isEmpty(); }
    bool hasMoveRides() const { return !m_moveRides.isEmpty(); }
    /** Where target @p targetId's fader stands (0-255): how far it goes in the cue in edit. */
    int moveLevel(quint32 targetId) const;

    /** Show Tree mode's level (docs/design/SURFACE_STATE_COLOURS.md §3,
     *  boardtransportlevels.cpp): the cue's layers on the faders, or (▼ on
     *  the open layer) that layer's lights, a fader each. */
    enum class Level { Cue = 0, Layer, Colour, Effect };
    Level level(quint32 universe) const;
    /** At the Layer level, the layer the faders are inside (invalid: none). */
    quint32 openLayer(quint32 universe) const;
    /** At the Layer level, the light on strip @p strip (invalid: none). */
    quint32 stripFixture(quint32 universe, int strip) const;
    /** Inside a layer, the light picked (◀ / ▶, SEL); invalid: none. */
    quint32 pickedLight(quint32 universe) const;
    /** A board is inside a layer (any level below the cue's): a game pad's
     *  sticks aim there (ProgrammerController::routeFocusInput()). True with
     *  @p fixtureId the light picked on it (invalid: the whole layer). */
    bool aimTarget(quint32 *fixtureId = nullptr) const;
    /** At the Colour level, the parts on the faders left to right (0-5: red,
     *  green, blue, white, amber, UV, as the lights have them). */
    QList<int> colourParts(quint32 universe, bool anyLevel = false) const;
    /** What each light's V-Pot turns at the Layer level
     *  (boardtransportvpots.cpp): its position (pan, push: tilt), or, after
     *  the board's colour key (the X-Touch's AUX), its colour part by part,
     *  or, after its beam key (BUSES), zoom, focus and gobo. The key again,
     *  or leaving the layer: position. */
    enum class VPots { Position = 0, Colour, Beam };
    VPots vpotFamily(quint32 universe) const;
    /** The part light @p fixtureId's V-Pot can turn in @p family, in turn
     *  order (BoardCueEdit::LightPart values; none: it has no such part). */
    QList<int> vpotParts(quint32 fixtureId, VPots family) const;
    /** Strip @p strip's V-Pot part now (a BoardCueEdit::LightPart; -1: its
     *  light has none in the family). */
    int vpotPart(quint32 universe, int strip) const;
    /** Light @p fixtureId's colour part @p part (0-5) in cue @p cue as the
     *  board shows it, pending included (-1: none). */
    int lightColourValueOf(quint32 universe, quint32 fixtureId, int part, quint32 cue) const
    {
        return lightColourValue(universe, fixtureId, part, true, cue);
    }
    /** How long a strip's lower line shows its V-Pot's part after a turn
     *  or push in the Position family (the other families show it always). */
    static constexpr int kVPotShowMs = 1500;
    /** The Effect level's jog swapped the layer's effect and ENTER has not
     *  kept it yet (it plays on stage; UNDO / CANCEL put the one before
     *  back). */
    bool effectPickPending(quint32 universe) const;

    /** One row of the Workbench's stack (Build mode's strips). */
    struct BuildLayer
    {
        QString name;
        /** A Show Tree cue's own layer: the fader rides it. Invalid: a
         *  scene, a collection's member, an effect, a layer carried in
         *  (the fader has no job: "NoFdr"). */
        quint32 cueId = 0xFFFFFFFF;
        quint32 layerId = 0xFFFFFFFF;
    };
    /** The Workbench the UI shows (Build's): what Build mode's strips are
     *  and what SEL, UNDO and SHIFT + F1 / F2 reach. Any member may be
     *  empty. */
    struct BuildHandler
    {
        /** The stack's layers in its order (none: nothing loaded). */
        std::function<QList<BuildLayer>()> layers;
        /** What is loaded ("" nothing). */
        std::function<QString()> title;
        /** SEL: layer @a index selected in the Workbench (its fixtures the
         *  selection, the V-Pots turn it). */
        std::function<void(int index)> openLayer;
        /** The layer selected in the Workbench (-1: none; SEL's lamp). */
        std::function<int()> openLayerIndex;
        /** SHIFT + F1 / F2: + Scene (a new empty one) / + EFX on the
         *  selected layer. False (@a why): nothing made. */
        std::function<bool(bool efx, QString *why)> addNew;
        /** UNDO: Build's own undo; what it undid (""  nothing to undo). */
        std::function<QString()> undo;
        /** What UNDO would undo ("" nothing; its lamp). */
        std::function<QString()> undoText;
    };
    void setBuildHandler(const BuildHandler &handler);
    void clearBuildHandler() { setBuildHandler(BuildHandler()); }
    /** The title of the window open over the app, one that must be shut
     *  before anything else is done there ("" none): UNDO waits for it, as
     *  the keyboard's does. */
    void setOpenWindow(const std::function<QString()> &title) { m_openWindow = title; }
    QString openWindow() const { return m_openWindow ? m_openWindow() : QString(); }
    /** Build mode's strip @p strip: its Workbench layer (false: none). */
    bool buildLayerOn(quint32 universe, int strip, BuildLayer *layer) const;

    /** The Timeline the UI shows (ShowManager): what the transport plays
     *  in Timeline mode. Any member may be empty. */
    struct TimelineHandler
    {
        std::function<Show *()> show;       ///< the timeline's show (null: none open)
        std::function<bool()> isPlaying;    ///< running and not paused
        std::function<bool()> isPaused;     ///< paused (the look is held); null: never
        std::function<void()> playPause;
        /** Pause a running show (the look holds) and nothing else: a board's
         *  STOP in Operate. Never claims or resumes; null: STOP cannot pause. */
        std::function<void()> pause;
        /** The count-in before the show starts is running (a STOP cancels it). */
        std::function<bool()> countingIn;
        std::function<void()> stop;
        std::function<void(int)> jumpMarker; ///< -1 the previous marker (or the start), +1 the next
        std::function<void()> addMarker;     ///< a marker at the playhead, no dialog
        std::function<void(int)> scrub;      ///< the playhead by jog steps
        std::function<void(int)> zoom;       ///< zoom by steps (+ in)
        std::function<void(Track *)> selectTrack;
        std::function<Track *()> selectedTrack;
        /** The show follows live timecode (it is slaved): never sought from a board. */
        std::function<bool()> followsTimecode;
        /** The transport's Cycle (A-B repeat): on, and the toggle (as C). */
        std::function<bool()> cycleOn;
        std::function<void()> toggleCycle;
        /** The playhead (ms), and moved to (NUDGE). */
        std::function<quint32()> position;
        std::function<void(quint32)> seek;
    };
    void setTimeline(const TimelineHandler &handler);
    /** The Timeline went away: every board in Timeline mode goes back to Cues, and says so. */
    void clearTimeline();
    bool hasTimeline() const;
    /** The Timeline's Cycle: on, and turned on / off (as its button and C).
     *  For the board's Timeline-mode CYCLE key and the map's "Cycle
     *  (Timeline)" job (ControlMap::CycleTimelineTarget). False: no
     *  Timeline open. */
    bool timelineCycleOn() const;
    bool toggleTimelineCycle();

    /** The group whose master strip @p strip of @p universe's board is
     *  (a GroupLevel binding on its fader); FixtureGroup::invalidId(): none. */
    quint32 stripGroup(quint32 universe, int strip) const;
    /** Whether any strip of the board is a group master. */
    bool hasGroupMasters(quint32 universe) const;
    /** Strip @p strip's fader made group @p groupId's master (taken from any
     *  other control that had it); invalidId(): the strip let go of. */
    bool assignStripGroup(quint32 universe, int strip, quint32 groupId);
    /** The strip being given a group on the board (SEL held + V-Pot), -1: none. */
    int assigningStrip(quint32 universe) const;

    /** The timecode display shows bars and beats (else time). */
    bool showsBeats(quint32 universe) const;
    bool nudgeOn(quint32 universe) const { return m_nudge.contains(universe); }
    bool clickOn(quint32 universe) const { return m_click.contains(universe); }
    /** CLICK is lit on any board: the Timeline sounds the beat too. */
    bool anyClickOn() const { return !m_click.isEmpty(); }
    /** SCRUB lit: the jog moves a frame a click (else it speeds up as it turns faster). */
    bool fineJog(quint32 universe) const { return m_fineJog.contains(universe); }
    /** Turning the jog does something now in this board's mode (SCRUB, the
     *  key beside it, is lit then and dark when it is not, owner 12-23):
     *  the Timeline's playhead, the Show Tree's cue to cue, an open
     *  effect's swap. */
    bool jogActs(quint32 universe) const;
    /** A board that confirms its connection has its lights sent again this
     *  often at most (ms) */
    static const int kConfirmMs = 1000;
    /** The clock the jog's speed is read from (ms; the tests set it). */
    void setClock(const std::function<qint64()> &clock) { m_clock = clock; }
    /** Tests: the meters read only when meterTick() is called, never on
     *  their own timer (which a busy machine fires during a test's wait). */
    void holdMeterTimer(bool held) { m_meterTimerHeld = held; updateMeterTimer(); }
    /** Speed mode's Listen (REC on the main clock's strip): tests stand in
     *  for the audio input (@p isOn, @p set); empty: the real beat
     *  generator (InputOutputMap::Audio). */
    void setListenHook(const std::function<bool()> &isOn, const std::function<void(bool)> &set)
    { m_listenIsOn = isOn; m_listenSet = set; }
    /** The ten characters of a Mackie timecode display for @p ms of @p show:
     *  "  1 1 1000" style (bars, beat, sixteenth, ticks) or time (hours,
     *  minutes, seconds, frames at 30 per second). */
    static QString timecodeText(Show *show, quint32 ms, bool beats);
    /** The beat (from bar 1 beat 1) and beats in a bar at @p ms of @p show. */
    static double beatAt(Show *show, quint32 ms, int *beatsPerBar = nullptr, double *beatMs = nullptr);
    /** The display, the assignment letters and the click sent again. */
    void refreshDisplay(quint32 universe);

    /** Whether @p universe's board has strips or transport keys. */
    bool isBoard(quint32 universe) const;
    /** The same, plugged in or not: what jobWords() and owns() say of a
     *  board that is only drawn. Nothing is sent to one. */
    bool isDrawnBoard(quint32 universe) const;
    /** Timeline only while the Timeline it was switched into is still the
     *  one open (a new show, another show or none: Cues). */
    Mode mode(quint32 universe) const;
    /** Switch @p universe's board (false and @p why when it can't: no
     *  Timeline open). A person's switch comes through handleInput(). */
    bool setMode(quint32 universe, Mode to, QString *why = nullptr);
    /** The first strip's index into the groups (Cues) or the tracks. */
    int bankOffset(quint32 universe) const;
    /** Page the strips by @p delta (8: a bank, 1: a channel). */
    bool page(quint32 universe, int delta);
    /** "P1-M: Cues · 1-8"; empty for a board without strips. */
    QString chipText(quint32 universe) const;
    /** The mode and the strips on the faders: "Cues · 1-8" (the map's
     *  header); empty for a board without strips. */
    QString modeText(quint32 universe) const;
    /** What @p channel of @p universe's board does in mode @p in, in words
     *  ("Track 1 level", "Mute track 1", "Play the Timeline", "Select
     *  Front"): the transport's and the strips' meanings only; empty when
     *  the control is not this object's in that mode (a group's level in
     *  Cues is a show job, said by the map as any other). @p brief: the
     *  few letters a key on the drawing has room for ("Mute 1", "Play"). */
    QString jobWords(quint32 universe, quint32 channel, Mode in, bool brief = false) const;
    /** "Save in its Show Tree and Build modes": what @p channel does in the
     *  board's modes it is not in now, where a trigger on it would not
     *  fire; empty when it is no mode's key, or this object's now. */
    QString otherModesText(quint32 universe, quint32 channel) const;
    /** Whether @p channel of @p universe is this object's now: ControlMap
     *  and DeskRecord neither fire nor light it. */
    bool owns(quint32 universe, quint32 channel) const;

    /** The tracks of the Timeline's show strip by strip (null past its end). */
    Track *trackOn(quint32 universe, int strip) const;
    /** The show's fixture groups in id order. */
    QList<quint32> groupIds() const;
    /** The groups that are a board strip's master (the Cues strips a
     *  person gave a group), in the board's strip order: strip 1 first,
     *  the boards in universe order. The Run tab's group masters are laid
     *  out in it, so fader 1 on the board is the leftmost there too. */
    QList<quint32> stripOrderedGroups() const;

    /** The Mackie Control scribble strip's message: @p names, 7 characters
     *  each, on its top line (F0 00 00 66 14 12 00 ... F7), or its lower
     *  one (@p line 1: offset 38). */
    static QByteArray mcuStripText(const QStringList &names, int line = 0);
    /** The Mackie Control host connection reply to a board's 4-byte
     *  @p challenge (its "host connection query"): 4 bytes. */
    static QByteArray mcuChallengeResponse(const QByteArray &challenge);
    /** A SysEx from @p universe's board: a Mackie Control connection query
     *  is answered, its confirmation has the board's lights sent again. */
    void handleSysEx(quint32 universe, const QByteArray &sysEx);
    /** Ask @p universe's board whether it is there (the Mackie Control
     *  device query; nothing for another board): it answers with its
     *  connection query, and its lights are sent once it confirms. */
    void hello(quint32 universe) { mcuHello(universe); }
    /** This app has asked @p universe's board whether it is there, or its
     *  cable went in, in the last few seconds (kAskedMs): a connection query
     *  from it now is its answer to that. One at any other time answers
     *  another program (SurfaceSetup::boardTaken()). */
    bool askedLately(quint32 universe) const;
    void setAskedMs(int ms) { m_askedMs = ms; }
    /** A Mackie seven-segment character (the timecode and assignment
     *  displays' CC value, 0-127; @p dot lights its point). */
    static uchar mcuSegment(QChar c, bool dot = false);

    /** Every strip's lights, motors and names sent again (a page, a mode,
     *  the Timeline changing under it). */
    void refresh(quint32 universe);
    void refreshAll();
    /** Every light, motor and name sent again, whether it changed or not
     *  (a lamp test or a controller's setup gave the board back). */
    void resend(quint32 universe);
    void resendAll();
    /** A new show (ControlMap::reset()): every board back to Cues, said;
     *  nothing of the old show's kept (touches, banks, what was sent). */
    void reset();
    /** How long a running show's jog clicks are gathered into one seek (ms). */
    void setJogWindowMs(int ms) { m_jogWindowMs = ms; }
    /** "P1-M": for what is said about a board. */
    QString boardName(quint32 universe) const { return shortName(universe); }

    /** The lamp rule on @p channel of @p universe's board (boardtransportlamps.cpp):
     *  Dark when a press would do nothing now (not this object's key, or
     *  refused: no track, no Timeline, nothing to go to), Live when it
     *  would act -- a key that takes SHIFT where it is (Operate's two
     *  controls) can be used, so it is Live too -- and Engaged when what it
     *  does is on (the mode, a track muted, the Timeline playing). Read
     *  from the state its press reads. */
    SurfaceLamps::State keyLamp(quint32 universe, quint32 channel) const;
    /** One state per strip, the same on every board with strips
     *  (docs/design/SURFACE_STATE_COLOURS.md §2, boardtransportstate.cpp):
     *  each layout shows it with what its hardware has -- a colour scribble
     *  strip's backlight (the X-Touch), else the text markers on the lower
     *  line. */
    enum class StripState
    {
        Spare = 0,  ///< no job: off, blank
        Own,        ///< the layer's own value in this cue (a group master, a track): white, its value
        Tracked,    ///< a value carried in from an earlier cue: blue, "T 0.0.3"
        Changed,    ///< ridden here, not stored yet: green, its value + "*"
        Assigning,  ///< being given a group (SEL held + V-Pot): yellow, "push"
        Nothing,    ///< a layer is here but its fader has nothing to ride: magenta, and why (nothingText())
        Free,       ///< Cues: no group yet, free to give one (SEL held + V-Pot): cyan, "--"
        Muted,      ///< Cues: its group muted (MUTE): red, "MUTE"
        Hit,        ///< Show Tree: a hit of the cue, after its layers: yellow, "H1 Stab" over "80%"
        Hazard,     ///< a layer with a hazard (fog, haze, a laser, flame...): red, "SAFE" / "ACTIVE"
        Move        ///< Show Tree: a target the cue moves, after its hits: cyan, its name over where it goes
    };
    /** Strip @p strip's state now; @p fromCue: for Tracked, the cue the
     *  value comes from. */
    StripState stripState(quint32 universe, int strip, quint32 *fromCue = nullptr) const;
    /** The strip's SEL is lit as engaged (its layer open, its group or
     *  track selected): the lower line inverted where the board can. */
    bool stripSelected(quint32 universe, int strip) const;
    static QString stripStateName(StripState s);
    /** Strip @p strip's lower line marker for @p s (Show Tree and Build):
     *  @p level the layer's level (0-255, -1: none on stage), @p fromCue
     *  the Tracked value's cue. */
    QString stripMarker(StripState s, int level, quint32 fromCue) const;
    /** Why strip @p strip (StripState::Nothing) has nothing to ride, for its
     *  lower line: "NoDim" (no dimmer or colour: a curtain, a function),
     *  "NoFdr" (Build: a row that is not a cue's layer), "LetGo" (released
     *  in this cue). Five characters: ">" goes before the selected one's. */
    QString nothingText(quint32 universe, int strip) const;
    /** A hazard layer's lower line (StripState::Hazard): "SAFE" in Design,
     *  where a hazard never goes out (the fader sets the level its cue
     *  will use, ENTER stores it); "ACTIVE" while one of its hazards is
     *  out; "*" after either while set and not stored. */
    QString hazardText(quint32 universe, int strip) const;
    /** The X-Touch's backlight colour code for @p s (0 off, 1 red, 2
     *  green, 3 yellow, 4 blue, 5 magenta, 6 cyan, 7 white), +0x20 (the lower line inverted)
     *  when @p selected. */
    static uchar xtouchColour(StripState s, bool selected);
    /** The X-Touch backlight of colour part @p part (0-5: R G B W A UV):
     *  the part's own colour (red, green, blue, white, yellow, magenta). */
    static uchar xtouchPartColour(int part);
    /** Behringer's colour scribble strip SysEx: F0 00 00 66 14 72 and one
     *  colour byte per strip (8), F7. */
    static QByteArray xtouchStripColours(const QList<uchar> &colours);

    /** A board's level meters (boardtransportmeters.cpp; a layout's
     *  "meters": "mcu", the X-Touch's and the P1-M's). In Show Tree and
     *  Build mode each strip's meter is what its layer puts out NOW, the
     *  brightest of its lights on the output, where the fader is the level
     *  set: a chase moves the meter while the fader holds still. With the
     *  colour V-Pots up (the X-Touch's AUX) a strip's colour part instead.
     *  A hit's strip: its lights. Inside a layer each light's own, at the
     *  Colour level each part's. A hazard's layer, a curtain's, a muted or
     *  a released one, a target's move, the Effect level's faders and the
     *  Cues and Timeline modes: nothing. Read every kMeterTickMs from the
     *  last finished frame, never waiting for one being built (a key's
     *  press waits behind the main thread); a lit meter is sent on every
     *  tick, a dark one once (the board lets a meter fall by itself: the
     *  owner's X-Touch dropped each held meter's top light between sends
     *  200 ms apart, 2026-12-26). Never in the Board Log. */
    static constexpr int kMeterTickMs = 50;
    /** @p universe's board shows its meters now. */
    bool showsMeters(quint32 universe) const;
    /** Each strip's meter now, as last read (0-255; -1: nothing on it);
     *  empty: the board shows none. The drawing and the tests read it. */
    QList<int> meterLevels(quint32 universe) const;
    /** The key that fires the next hit (ControlMap's Fire Hit job, the
     *  X-Touch's DROP), as board @p universe prints it: "DROP". "NEXT" when
     *  the job is on another device's key; empty when no key has it (then
     *  no strip and no display says which hit is next). */
    QString fireHitKeyName(quint32 universe) const;
    /** The key of board @p universe that has the Fire Hit job, by the name
     *  printed on it ("DROP"); empty when none of its keys has it. */
    QString fireHitFace(quint32 universe) const;
    /** The Mackie meter value for @p level (0-255): 0 dark (a level that
     *  reads 0 %, 0 or 1), else 1-12 (0xC, 100 % in the Mackie rules: the
     *  X-Touch's top orange LED; 0xD-0xF are not levels, and a light at
     *  full is no clip, so the red one never lights). */
    static uchar mcuMeterValue(int level);
    /** The channel pressure data byte for strip @p strip (0-7) at Mackie
     *  value @p value: strip << 4 | value. */
    static uchar mcuMeterByte(int strip, uchar value) { return uchar(((strip & 0x07) << 4) | (value & 0x0F)); }
    /** How many meter messages went to the boards (tests). */
    int meterMessages() const { return m_meterMessages; }
    /** How long the last meterTick() took (ns), and the longest since the
     *  meters started (the show's cost, said in the Board Log once). */
    qint64 lastMeterTickNs() const { return m_meterTickNs; }

    /** The strip and transport keys of a board (those with a lamp). */
    static QList<quint32> lampKeysOf(const SurfaceLayout &l);
    /** How many lamp messages this object's keys were sent (tests). */
    int lampMessages() const { return m_lamps.messages(); }

public slots:
    /** Every board refreshed once this turn (many changes, one pass). */
    void queueRefresh();
    /** Layer rides let go of (@p layers, because of @p reason: "GO",
     *  "another cue", "stop"...): said in the footer and in each Show Tree /
     *  Build board's Log, so a fader that stops riding is never silent
     *  (bench NX2). */
    void ridesDropped(const QStringList &layers, const QString &reason);
    /** What the Workbench holds changed (its stack, its layers, the row
     *  selected): Build mode's strips are read afresh. */
    void buildChanged();
    /** One input value (InputOutputMap::inputValueChanged). */
    void handleInput(quint32 universe, quint32 channel, uchar value);
    /** One reading of every board's meters (the meter timer's; the tests
     *  call it): the frames read, each meter sent where it changed or is
     *  due again. */
    void meterTick();

signals:
    void modeChanged(quint32 universe);
    void pageChanged(quint32 universe);
    /** What chipText() says changed (into a layer, its colour...): the
     *  footer chip follows (bench walk XB15, 12-20: it still read "layers
     *  1-4" inside Washes). */
    void chipChanged(quint32 universe);
    /** A press that did nothing or something worth saying, in words (the footer). */
    void said(const QString &text);
    /** A board's meters read differently (meterLevels()): the drawing follows. */
    void metersChanged(quint32 universe);
    /** Everything of @p universe's board was sent again (it came back, a
     *  lamp test gave it back): what others write on it follows. */
    void resent(quint32 universe);
    /** A Mackie Control board confirmed its connection: it hears now. */
    void boardConfirmed(quint32 universe);
    /** The said() that follows is a refusal: the press did nothing. The app
     *  keeps it on screen until it is seen (FooterBar::showProblem()). */
    void refused(const QString &text);

private:
    /** Say @p text as a refusal: refused(), then said(). */
    void refuse(const QString &text) { emit refused(text); emit said(text); }

private:
    /** A fixture group deleted: the strips that were its master and flash
     *  are left empty. */
    void groupRemoved(quint32 groupId);
    /** A board gone or patched again: what its held keys did is let go of. */
    void letGoOfHeld(quint32 universe);
    /** A running show's gathered jog clicks: one seek. */
    void flushJog();
    SurfaceLayout layoutOf(quint32 universe) const;
    void send(quint32 universe, quint32 channel, uchar value);
    void note(quint32 universe, const QString &text);
    void pressStrip(quint32 universe, const SurfaceLayout &l, quint32 channel);
    bool pressTransport(quint32 universe, const SurfaceLayout &l, quint32 channel);
    void moveFader(quint32 universe, int strip, uchar value);
    void stripLights(quint32 universe);
    /** Show Tree mode (boardtransportedit.cpp). */
    void moveLayerFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value);
    void pressLayerStrip(quint32 universe, const SurfaceLayout &l, quint32 channel);
    bool pressEditKey(quint32 universe, const SurfaceLayout &l, quint32 channel);
    void jogCues(quint32 universe, const SurfaceLayout &l, int steps);
    /** A strip's SEL while a command is half typed: into its line. False:
     *  none is, or the strip has nothing a line names. */
    bool typeStrip(quint32 universe, const SurfaceLayout &l, int strip);
    QStringList layerNames(quint32 universe, QStringList *levels) const;
    void layerMotors(quint32 universe);
    /** Layer @a layer of @a cue plays nothing in the preview: muted, or another is soloed. */
    bool quietInPreview(quint32 cue, quint32 layer) const;
    /** What @a layer's strip says and its motor goes to: its level on stage;
     *  quiet in the preview, and while it comes back, the level it had. */
    int layerLevel(quint32 cue, quint32 layer) const;
    SurfaceLamps::State editLamp(quint32 universe, quint32 channel) const;
    bool ownsInShowTree(quint32 universe, const SurfaceLayout &l, quint32 channel) const;
    QString editJobWords(const SurfaceLayout &l, quint32 channel, Mode in, bool brief) const;
    /** Refused in Operate, said (at most every two seconds per board). */
    bool designOnly(quint32 universe, const SurfaceLayout &l, const QString &what);
    /** A cue's hits on its strips, after its layers (boardtransporthits.cpp). */
    QList<quint32> editHits() const;
    QList<quint32> hitFixtures(quint32 hitId) const;
    QHash<quint32, int> hitStoredLevels(quint32 hitId) const;
    QString hitMarker(quint32 universe, int strip) const;
    /** The display's text in Show Tree and Build mode: the hit the Fire Hit
     *  key fires next ("DROP H2"), blank when there is none. */
    QString nextHitText(quint32 universe) const;
    void moveHitFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value);
    bool storeHitRides(QStringList *notes, QStringList *refused);
    /** The cue whose hits the strips show: the cue selected, or, inside one
     *  of its hits, still that cue. */
    quint32 hitsCue() const;
    /** Let go of the hit levels tried and not stored, as a layer's ride is
     *  (@p reason empty: the person's own CANCEL or UNDO, said there). */
    void dropHitRides(const QString &reason = QString());
    /** Another cue selected: what was tried on the last one's hits lets go. */
    void followHitRides();
    /** @p key: 0 SEL, 1 MUTE, 2 SOLO. */
    void pressHitStrip(quint32 universe, const SurfaceLayout &l, int strip, int key);
    SurfaceLamps::State hitKeyLamp(quint32 universe, int strip, int key) const;
    bool enterHit(quint32 universe, const SurfaceLayout &l, quint32 hitId);
    bool leaveHit(quint32 universe, const SurfaceLayout &l);
    void followHitSolo();
    /** A cue's target moves on its strips, after its hits (boardtransportmoves.cpp). */
    QList<quint32> editMoves() const;
    QString moveName(quint32 targetId) const;
    StripState moveState(quint32 universe, int strip, quint32 *fromCue) const;
    QString moveMarker(quint32 universe, int strip) const;
    /** @p key: 0 SEL, 1 MUTE, 2 SOLO, 3 REC. */
    void pressMoveStrip(quint32 universe, const SurfaceLayout &l, int strip, int key);
    SurfaceLamps::State moveKeyLamp(quint32 universe, int strip, int key) const;
    void moveMoveFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value);
    bool storeMoveRides(QStringList *notes, QStringList *refused);
    void dropMoveRides();
    void followMovePreview();
    void endMoveSolo();
    void endHitSolo();
    /** Layer @p layerId's name as cue @p cueId resolves it (none: editCue()). */
    QString layerName(quint32 layerId, quint32 cueId = 0xFFFFFFFF) const;
    /** The open layer's name, as its own cue resolves it. */
    QString openLayerName(quint32 universe) const;
    /** Where ▼ goes in from: the open layer and its cue (Show Tree: the
     *  tree's; Build: the Workbench row selected, if a cue's layer). False:
     *  none (@p why, said). */
    bool levelSource(quint32 universe, quint32 *cue, quint32 *layer, QString *why = nullptr) const;
    /** Open-layer faders (boardtransportlevels.cpp). */
    QList<quint32> openFixtures(quint32 universe) const;
    int fixtureLevel(quint32 universe, quint32 fixtureId) const;
    StripState fixtureState(quint32 universe, int strip, quint32 *fromCue) const;
    QStringList fixtureNames(quint32 universe, QStringList *levels) const;
    void fixtureMotors(quint32 universe);
    void moveFixtureFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value);
    void pressFixtureStrip(quint32 universe, const SurfaceLayout &l, quint32 channel);
    void pickLight(quint32 universe, const SurfaceLayout &l, int index);
    bool enterLayer(quint32 universe, const SurfaceLayout &l);
    void leaveLayer(quint32 universe, const SurfaceLayout &l, const QString &why = QString());
    /** Back to the Cue level when the cue, the mode or the layer changed. */
    void checkOpenLevel(quint32 universe);
    /** A cue with fewer strips than the bank starts at: back to its first. */
    void checkBank(quint32 universe);
    /** ▲ ▼ ◀ ▶ (the layout's "up", "down", "left", "right"): true when taken. */
    bool pressNavKey(quint32 universe, const SurfaceLayout &l, quint32 channel);
    void openLayerOf(quint32 universe, const SurfaceLayout &l, quint32 layer);
    SurfaceLamps::State navLamp(quint32 universe, const SurfaceLayout &l, quint32 channel) const;
    SurfaceLamps::State fixtureKeyLamp(quint32 universe, const SurfaceLayout &l, quint32 channel) const;
    /** The Colour level: the lights its faders mix (the picked one, else the layer's). */
    QList<quint32> colourFixtures(quint32 universe) const;
    int colourValue(quint32 universe, int part, bool withPending = true) const;
    StripState colourState(quint32 universe, int strip, quint32 *fromCue) const;
    void enterColour(quint32 universe, const SurfaceLayout &l);
    void leaveColour(quint32 universe, const SurfaceLayout &l);
    /** The Effect level: the open layer's effect settings (@p anyLevel:
     *  whatever the level, for ▼'s lamp). */
    QList<EffectSetting> effectSettings(quint32 universe, bool anyLevel = false) const;
    void moveEffectFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value, int handBefore);
    void enterEffect(quint32 universe, const SurfaceLayout &l);
    void leaveEffect(quint32 universe, const SurfaceLayout &l);
    /** Build mode (boardtransportedit.cpp). */
    QList<BuildLayer> buildLayers() const;
    /** The layers ShowTree or Build mode pages through. */
    int editCount(quint32 universe) const;
    /** The cue the strip's layer is of (Show Tree: editCue()). */
    quint32 stripCue(quint32 universe, int strip) const;
    /** The strip's layer name ("" none). */
    QString stripName(quint32 universe, int strip) const;
    bool pressBuildKey(quint32 universe, const SurfaceLayout &l, quint32 channel);
    /** Speed mode (boardtransportspeed.cpp): the speed master on strip
     *  @p strip (0..), -1 none; the last strip is the main clock. */
    int speedMasterOn(quint32 universe, int strip) const;
    bool isSpeedClockStrip(quint32 universe, int strip) const;
    bool ownsInSpeed(const SurfaceLayout &l, quint32 channel) const;
    /** A Speed-mode strip control: true when it took it. */
    bool speedInput(quint32 universe, const SurfaceLayout &l, quint32 channel, uchar value);
    SurfaceLamps::State speedLamp(quint32 universe, quint32 channel) const;
    StripState speedState(quint32 universe, int strip) const;
    QStringList speedNames(quint32 universe, QStringList *lower) const;
    void speedMotors(quint32 universe);
    QString speedModeText(quint32 universe) const;
    QString speedJobWords(quint32 universe, const SurfaceLayout &l, quint32 channel, bool brief) const;
    /** The Layer level's V-Pots and the colour / beam keys
     *  (boardtransportvpots.cpp): true when it took the control. */
    bool vpotInput(quint32 universe, const SurfaceLayout &l, quint32 channel, uchar value);
    bool ownsVPots(quint32 universe, const SurfaceLayout &l, quint32 channel) const;
    void pressFamilyKey(quint32 universe, const SurfaceLayout &l, VPots family);
    /** The light's colour part @p part (0-5) as the cue gives it, or pending
     *  (-1: the light has none). */
    int lightColourValue(quint32 universe, quint32 fixtureId, int part, bool withPending,
                         quint32 cue = 0xFFFFFFFF) const;
    /** Part @p part of light @p fixtureId now (0-255, -1 unknown), in @p cue
     *  (none: the open layer's). */
    int vpotPartValue(quint32 universe, quint32 fixtureId, int part, quint32 cue = 0xFFFFFFFF) const;
    /** "42%", "Star": part @p part's value as a person reads it. */
    QString vpotValueText(quint32 universe, quint32 fixtureId, int part, quint32 cue = 0xFFFFFFFF) const;
    /** At the cue's layers (owner 12-24): strip @p strip's V-Pot turns its
     *  whole layer, as a light's turns the light inside it. */
    bool layerVPotInput(quint32 universe, const SurfaceLayout &l, int strip, int steps);
    /** The parts the lights of strip @p strip's layer have in the cue
     *  level's family (any light's), in turn order. */
    QList<int> layerVPotParts(quint32 universe, int strip) const;
    /** The lights of strip @p strip's layer a V-Pot may turn, or why not
     *  (a hazard's, a curtain's, no lights). */
    QList<quint32> layerVPotLights(quint32 universe, int strip, QString *why = nullptr) const;
    /** "P 42%", "R 100%", "Go Star": the strip's lower line for its part. */
    QString vpotPartText(quint32 universe, int strip) const;
    /** The strip's lower line shows its V-Pot's part now. */
    bool vpotPartShown(quint32 universe, int strip) const;
    static QString lightPartName(int part);
    static QString vpotFamilyName(VPots family);
    /** The effect key (the X-Touch's OUTPUTS): the open layer's effect on
     *  the faders, the jog swapping it; again: back up. */
    void pressEffectKey(quint32 universe, const SurfaceLayout &l);
    void jogEffect(quint32 universe, const SurfaceLayout &l, int steps);
    /** ENTER / UNDO / CANCEL while the jog's swap is not kept: true when it took the key. */
    bool effectPickKey(quint32 universe, const SurfaceLayout &l, quint32 channel);
    /** The jog's swap kept (@p keep) or put back, the picker done. */
    void endEffectPick(quint32 universe, bool keep);
    /** Listen: the main clock follows the beat heard on the audio input. */
    bool isListening() const;
    /** A board that speaks Mackie Control (the X-Touch) */
    bool speaksMackie(quint32 universe) const;
    /** The device query sent to a Mackie Control board: "are you there?" */
    void mcuHello(quint32 universe, bool urgent = false);
    /** A board that came back and has said nothing yet: asked again, further
     *  and further apart, until it speaks (askAgain()'s list runs out). */
    void askAgain(quint32 universe);
    /** Drive strip fader @p fader's motor to @p level, noting when (motorAt()). */
    void sendMotor(quint32 universe, quint32 fader, int level);
    /** Where strip fader @p fader stands as its report @p value comes in:
     *  what it was last sent (or last said), once its motor has had time to
     *  get there. -1: not known (no motor, still travelling, or a report too
     *  far off for one step of a hand: the motor never went). Read before
     *  the report is noted in m_sent. */
    int motorAt(quint32 universe, quint32 fader, uchar value) const;
    /** The board on @a universe back to Cues with nothing held, everything sent again. */
    void startAfresh(quint32 universe);
    /** @p universe's board dropped off: what it showed is for its return. */
    void boardDropped(quint32 universe);
    /** The board that dropped off @p universe is back: its mode and bank as
     *  they were. False: another board, or nothing to give back. */
    bool takeUpAgain(quint32 universe);
    /** A board set to Busking lets go of its lights and names; one that is a
     *  Show console again starts afresh. */
    void buskingChanged();
    /** @p msg to @p universe's board, in its turn while the board is held
     *  after a replug (InputOutputMap::isFeedbackHeld()); @p urgent (the
     *  reply to its connection query) at once. */
    void mcuSysEx(quint32 universe, const QByteArray &msg, const QString &why, bool urgent = false);
    void stripNames(quint32 universe);
    void watchTracks();
    bool pressModeKey(quint32 universe, const SurfaceLayout &l, quint32 channel);
    /** SEL held + V-Pot / push on a strip (Cues, Design): true when taken. */
    bool assignInput(quint32 universe, const SurfaceLayout &l, quint32 channel, uchar value);
    void sendCached(quint32 universe, quint32 channel, uchar value);
    /** The jog in the Timeline: the playhead by @p steps clicks (seek()). */
    void jog(quint32 universe, const SurfaceLayout &l, int steps);
    void updateDisplayTimer();
    void displayTick();
    QString shortName(quint32 universe) const;
    /** Every key's lamp (keyLamp()), sent where it changed (all with @p force). */
    void lampKeys(quint32 universe, bool force = false);
    /** ENTER pressed with nothing to store: its lamp lit for a moment. */
    void flashEnter(quint32 universe);
    static constexpr int kEnterFlashMs = 300;
    /** Whether REW (@p forward false) or FF would move the Timeline's
     *  playhead now, with SHIFT where it takes it (boardtransportlamps.cpp;
     *  keyLamp() reads it). */
    bool seekWouldAct(quint32 universe, bool forward) const;

    Doc *m_doc;
    /** The keys' lamps as sent (the lamp rule: only a change goes out). */
    SurfaceLampWriter m_lamps { m_doc };
    /** Boards whose idle lamps (keys nobody here lights) were sent dark since
     *  they came (lampKeys(): another program's lights, Logic's, never linger). */
    QSet<quint32> m_lampsSwept;
    TimelineHandler m_timeline;
    EditHandler m_edit;
    std::function<QString()> m_openWindow;
    TypingHandler m_typing;
    bool m_wasTyping = false;
    BuildHandler m_build;
    mutable QList<BuildLayer> m_buildLayers;    ///< buildLayers(), until buildChanged()
    mutable bool m_buildCached = false;
    QHash<quint32, int> m_layerOffset;  ///< Show Tree mode: the first strip's index into editLayers() (the Layer level: its lights)
    /** A board inside a layer (the Layer level): the cue and layer, the
     *  cue level's bank to go back to, the light picked (-1 none). */
    struct Open
    {
        quint32 cue = 0xFFFFFFFF;
        quint32 layer = 0xFFFFFFFF;
        int cueOffset = 0;
        int pick = -1;
        bool colour = false;    ///< the Colour level (▼ inside the layer)
        bool effect = false;    ///< the Effect level (▼ past the lights / colour)
        int lightOffset = 0;    ///< the lights' first strip, back from the Effect level
        int vpots = 0;          ///< what each light's V-Pot turns (VPots)
        QHash<int, int> vpart;  ///< a light's place in the layer -> its V-Pot's part (an index in vpotParts())
    };
    QHash<quint32, Open> m_open;
    QHash<quint32, int> m_hitRides;         ///< a hit's level set on its fader, not stored yet (0-255)
    quint32 m_hitCue = 0xFFFFFFFF;          ///< the cue whose hits m_hitRides are
    QHash<quint32, quint32> m_hitPick;      ///< universe -> the hit SEL picked
    struct HitSolo
    {
        quint32 cue = 0xFFFFFFFF, hit = 0xFFFFFFFF;
        QList<quint32> muted;               ///< the cue's layers SOLO muted (unmuted when it ends)
    };
    HitSolo m_hitSolo;
    QHash<quint32, qreal> m_moveRides;      ///< target -> how far its fader has it go, not stored yet (0-1)
    QSet<quint32> m_moveMuted;              ///< targets MUTE leaves where they come from (the preview)
    struct MoveSolo
    {
        quint32 cue = 0xFFFFFFFF, target = 0xFFFFFFFF;
        QList<quint32> muted;               ///< the cue's layers SOLO muted (unmuted when it ends)
    };
    MoveSolo m_moveSolo;
    quint32 m_moveCue = 0xFFFFFFFF;         ///< the cue m_moveRides / m_moveMuted are for
    QSet<quint64> m_pickedUp;           ///< Layer-level faders that have picked up their light
    QHash<quint64, int> m_handAt;       ///< Layer-level faders: where the hand last had them
    QHash<quint32, qint64> m_refusedAt; ///< designOnly()'s last word per board (wall ms)
    QHash<quint32, qint64> m_noJobAt;   ///< Build mode's "this fader has no job", its last word per board
    QHash<quint32, qint64> m_enterFlashAt; ///< ENTER with nothing to store: when (flashEnter())
    QHash<quint32, QString> m_faderNote;   ///< a light's fader: its last Board Log word (said once)
    QHash<quint32, QString> m_vpotNote;    ///< a light's V-Pot: its last Board Log word (said once)
    QHash<quint64, qint64> m_vpotShownAt;  ///< a strip's V-Pot last turned or pushed (Position family)
    QHash<quint32, int> m_cueVPots;        ///< at the cue's layers: what each layer's V-Pot turns (VPots)
    QHash<quint64, int> m_cueVPart;        ///< (universe, layer) -> its V-Pot's part (an index in layerVPotParts())
    QHash<quint64, qint64> m_cueVPotShownAt; ///< (universe, layer): its V-Pot last turned or pushed
    /** The Effect level's jog (pressEffectKey()): the Show Tree's undo depth
     *  before its first swap, the choice it started on and is on now, and
     *  the stamp of its swap step (anything else done since: not undone). */
    struct EffectPick
    {
        quint32 cue = 0xFFFFFFFF;
        quint32 layer = 0xFFFFFFFF;
        int depth = 0;
        int start = -1;
        int at = -1;
        QString startName;
        quint64 stamp = 0;
        bool changed = false;
    };
    QHash<quint32, EffectPick> m_effectPick;
    QHash<quint32, int> m_mode;
    /** What a board showed when its input went (startAfresh()). The board
     *  back after it dropped off by itself (a cable, its power) gets it back;
     *  one a person unpatched starts in Cues, as any newly patched board. */
    struct Left
    {
        int mode = 0;
        quint32 show = 0xFFFFFFFF;      ///< the show its Timeline mode was in
        quint32 cue = 0xFFFFFFFF;       ///< the cue its bank of layers was on
        int layerOffset = 0;
        int trackOffset = 0;
        bool dropped = false;           ///< it went by itself (inputDeviceDisconnected)
        QString profile;                ///< which board it was
    };
    QHash<quint32, Left> m_left;
    QHash<quint32, int> m_trackOffset;
    QSet<quint32> m_busking;             ///< the boards buskingChanged() last saw set to Busking
    QHash<quint32, quint32> m_modeShow;  ///< the show a board was switched into the Timeline of
    QSet<quint32> m_shift;              ///< universes whose Shift is held
    QSet<quint64> m_touched;            ///< Timeline faders a hand is on
    QHash<quint64, int> m_sent;         ///< the last value sent to a control
    QHash<quint32, QElapsedTimer> m_asked;  ///< since the board was last asked for (askedLately())
    int m_askedMs = 10000;
    QHash<quint64, qint64> m_sentAt;    ///< strip faders: when their motor was last sent somewhere (motorAt())
    /** It confirmed a Mackie Control connection: its lights sent again */
    void confirmed(quint32 universe);
    QHash<quint32, qint64> m_confirmedAt;
    QSet<quint32> m_confirmWaits;       ///< one more to send at the end of that second
    QHash<quint32, int> m_unheard;      ///< a Mackie board back and silent: times asked again (askAgain())
    QHash<quint32, QByteArray> m_names;   ///< the scribble strip's last message
    QHash<quint32, int> m_counter;      ///< 1 beats, 0 time: a board's own choice (else the show's)
    QSet<quint32> m_nudge;
    QSet<quint32> m_click;
    QSet<quint32> m_fineJog;
    QHash<quint32, qint64> m_lastJog;
    QHash<quint32, int> m_jogSpeed;     ///< the last click's speed (x1-x8): a burst keeps it
    QSet<quint32> m_jogPending;         ///< boards whose clicks wait for the window's seek
    QTimer *m_jogTimer = nullptr;
    int m_jogWindowMs = 90;
    /** A spin of the jog while the show plays: where it has the playhead
     *  (ms, -1 none), when that was (wall ms), its last click (wall ms). */
    qint64 m_spinTo = -1;
    qint64 m_spinWall = 0;
    qint64 m_spinLast = 0;
    bool m_spinPlaying = false;
    qint64 m_jogSeekAt = 0;             ///< when the spin's last seek restarted the show (wall ms)
    std::function<qint64()> m_clock;
    QSet<quint64> m_selHeld;            ///< SEL keys held (universe, strip)
    QHash<quint32, int> m_speedFrom;    ///< Speed mode: the mode its key goes back to
    QHash<quint32, QString> m_chipSent; ///< chipText() as chipChanged() last said it
    std::function<bool()> m_listenIsOn;     ///< setListenHook()
    std::function<void(bool)> m_listenSet;
    /** A following master tapped on its own: what it followed (source,
     *  ratio), until its V-Pot's push puts it back. */
    QHash<int, QPair<int, double>> m_speedWasFollowing;
    /** A strip being given a group: universe -> (strip, the candidate's
     *  place in groupIds(), -1 none) */
    QHash<quint32, QPair<int, int>> m_assign;
    QHash<quint64, quint32> m_flashing;  ///< a SOLO held (Cues): the group it flashes
    QTimer *m_displayTimer = nullptr;
    /** The level meters (boardtransportmeters.cpp): what each strip's
     *  reads, worked out at refresh() so a tick only reads bytes. */
    struct MeterSpec
    {
        QList<quint32> fixtures;        ///< the lights a strip reads
        int part = -1;                  ///< their colour part (0-5: R G B W A UV), -1 their level
        quint32 gate = 0xFFFFFFFF;      ///< a function that must be running for it to read (a hit's), else none
        QSet<quint32> gateParts;        ///< its looks: while one still fades out, it reads on
        bool operator==(const MeterSpec &o) const
        {
            return fixtures == o.fixtures && part == o.part && gate == o.gate && gateParts == o.gateParts;
        }
    };
    struct Meters
    {
        QList<MeterSpec> specs;         ///< per strip: what it reads
        QList<QList<quint64>> sources;  ///< per strip: (universe << 32 | address) of each channel it reads, sorted
        QList<QList<quint32>> stripUniverses;   ///< per strip: the universes those are on
        QSet<quint32> universes;        ///< all of them
        bool stale = false;             ///< the patch changed: every strip worked out again at refresh()
        QList<int> levels;              ///< per strip: as last read (0-255, -1 nothing)
        QList<int> sent;                ///< per strip: the Mackie value last sent (-1 none)
        QList<bool> tail;               ///< per strip: a hit's lit as last seen (playing, or the looks it stopped fading out)
    };
    QHash<quint32, Meters> m_meters;
    QHash<quint32, QByteArray> m_meterFrames;   ///< universe -> its last finished frame read
    QTimer *m_meterTimer = nullptr;
    int m_meterMessages = 0;
    qint64 m_meterTickNs = 0;
    qint64 m_meterTickMaxNs = 0;
    /** The board's meters worked out again (refresh()); off: zeroed. */
    void meterSources(quint32 universe);
    MeterSpec meterSpec(quint32 universe, int strip) const;
    /** @p spec's channels, sorted, each once (each light's from m_meterKeys). */
    QList<quint64> meterKeys(const MeterSpec &spec) const;
    /** (light << 8 | colour part + 1) -> its channels; a patch change clears it. */
    mutable QHash<quint64, QList<quint64>> m_meterKeys;
    /** The patch changed (Doc::fixtureChanged...): m_meterKeys and each board's strips again at refresh(). */
    void meterPatchChanged();
    bool m_meterRefreshQueued = false;
    bool m_meterTimerHeld = false;  ///< holdMeterTimer()
    void updateMeterTimer();
    bool sendMeter(quint32 universe, int strip, uchar value);
    bool m_refreshQueued = false;
    /** How long after a cue is picked its strips read the stage, each after the last, and how many have. */
    static constexpr int kStageLookMs[] = { 150, 350, 1000 };
    int m_stageLooks = 0;
    /** layerLevel(): the cue the levels last shown are of, and them by layer. */
    mutable quint32 m_shownCue = 0xFFFFFFFF;
    mutable QHash<quint32, int> m_shownLevel;
    QSet<quint32> m_quiet;          ///< the edited cue's layers quiet in the preview (quietInPreview())
    QSet<quint32> m_comingBack;     ///< those heard again whose lights may not be up yet
    /** the context of the tracks' connections: one set at a time */
    QObject *m_trackWatch = nullptr;
    static constexpr int kReplugResendMs = 1500;    ///< a replugged board is sent its lights again after this
    /** In Operate with the Timeline running, a key that changes what it does
     *  (STOP, pause, REW, FF) takes Shift: alone it is refused and said. */
    bool guardedInOperate(quint32 universe, const SurfaceLayout &l, const QString &what);
    /** The modifier key's face in capitals ("SHIFT"; the P1-M has no Shift key, its modifier is "LATCH"). */
    static QString shiftFace(const SurfaceLayout &l);
};

/** @} */

#endif
