/*
  Q Light Controller Plus
  surfacelayout.h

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

#ifndef SURFACELAYOUT_H
#define SURFACELAYOUT_H

#include <QStringList>
#include <QString>
#include <QRectF>
#include <QSizeF>
#include <QColor>
#include <QList>
#include <QHash>
#include <QMap>

#include "qlcengine_export.h"

class QLCInputProfile;

/** @addtogroup engine Engine
 * @{
 */

/**
 * How a control surface is drawn, and the static roles it comes with
 * (docs/design/CONTROL_SCOPES.md section 3, the surface map). Data, not
 * code: one small JSON file per surface type, next to its input profile
 * (resources/inputprofiles/layouts/<profile file>.layout.json), built into
 * the engine as a resource.
 *
 * The board is a plane in grid units (a button is 1 x 1): each control of
 * the profile has its place and size there, the panel's sections their
 * labels. One physical control that sends on more than one profile
 * channel (the APC40's device knobs answer on the selected track's MIDI
 * channel) lists the others in "also". selfTest() holds a layout to its
 * profile: every channel placed exactly once, nothing overlapping, no
 * channel the profile lacks.
 *
 * roles() are the board's default jobs for this computer's desk
 * (DeskRecord's GO, Back, STOP and Grand Master: "PLAY is GO"), and
 * consoleRoles() its fixed console keys (Blackout, Sub GO...: board Q431).
 * One source (board Q435 A, docs/design/SURFACES_STATIC.md S3a): the
 * type's input profile, its <Role> per channel, read from the shipped copy
 * built into the engine (builtInTypePath()); the layout file only draws. A
 * role is learned for the desk the first time the board is patched here,
 * never over a role already learned (DeskRecord::seedDefaults()), unless
 * the layout says "seedRoles": false -- the board's own overlay already
 * does them (the PMJ's Go, Back and Master), and they are drawn as that
 * role. A layout read from elsewhere (a test's JSON) may still name
 * "roles"; a shipped one may not (qlcinputprofile_test's one-source check).
 */
class QLC_ENGINE_EXPORT SurfaceLayout
{
public:
    /** Indicator: a light only (the MaizeDMX's LEDs): it hears nothing. */
    enum Kind { Button, Pad, Fader, CrossFader, Knob, Encoder, Indicator };
    enum Lamp { NoLamp, Led, Rgb };
    /** How a control is cut: a key is a rounded rectangle, a transport
     *  button or an encoder cap is round ("shape": "round"). */
    enum Shape { Rectangle, Round, Panel };

    struct Control
    {
        quint32 channel = 0xFFFFFFFF;
        /** The same physical control on other profile channels. */
        QList<quint32> also;
        QRectF rect;            //!< in grid units
        Kind kind = Button;
        /** What a person calls it on the board ("PLAY", "Clip 1-1"). */
        QString face;
        /** What the board's own overlay does with it ("Level 1"), when it
         *  has one (the PMJ's); empty otherwise. */
        QString job;
        Lamp lamp = NoLamp;
        Shape shape = Rectangle;
        /** A motor fader's touch sensor ("touch": its profile channel): while
         *  a hand is on it the fader's motor is sent nothing. Invalid: none. */
        quint32 touch = 0xFFFFFFFF;
        /** The touch sensor of the same fader on its other profile
         *  channels ("touchAlso": {"33281": 240}: the P1-M's fader 8 in
         *  Master mode is channel 9's fader, its sensor note 112). */
        QHash<quint32, quint32> touchAlso;
        /** How a role on one of "also" reads when said ("alsoFace": "Fader 8
         *  with Master lit"); empty: the control's face. */
        QString alsoFace;
        /** What the board prints on the key, short ("●", "S", "M", "Sel"):
         *  drawn in its place when the job's words do not fit the control
         *  (a mixer board's small keys); empty: its face. */
        QString legend;
        /** What the board prints small under (or by) the key as its second
         *  job, held with Shift ("sub": the APC mini mk2's scene key 8 says
         *  "Stop All Clips"): drawn small under the key, never mapped. */
        QString sub;
        /** "band": [x, y, w, h] in grid units: where a mixer board's fader
         *  has its name written (the strip's job), clear of the slot; empty
         *  (a null rect): the top of the fader itself. On a key: where the
         *  board prints its name, under it (the X-Touch's): its job is
         *  written there, as a tape strip over the name would, and the key
         *  is its real size. */
        QRectF band;
        /** "cap": the one side of the key that is cut round ("left", "right",
         *  "up", "down": the X-Touch's bank and arrow keys); empty: none. */
        QString cap;
        /** "sensor": a touch sensor, not a key (a fader's own, no cap of
         *  its own to press): not counted among the keys. */
        bool sensor = false;

        bool isFader() const { return kind == Fader || kind == CrossFader; }
        bool turns() const { return kind == Knob || kind == Encoder; }
        bool hears(quint32 ch) const { return channel == ch || also.contains(ch); }
    };

    /** Something printed or built into the board that sends nothing the
     *  app uses: drawn, never mapped (the P1-M's DAW keys, layer keys,
     *  screen panels that have no job yet, the 12-segment meters).
     *  "printed": [{"kind": "key", "face": "Flip", "x": ..., "local": true}]
     *  Kinds: key, layer (its "colour" hex), panel, meter, strip (a touch
     *  strip's LED column). "local": a key
     *  that works inside the board only, drawn dashed. A meter's
     *  "segments": its LEDs (the X-Touch's 8, the P1-M's 12, the default),
     *  the top one red; the meters, left to right, are strips 1-8's. */
    struct Printed
    {
        QString kind;
        QString face;
        QRectF rect;
        QColor colour;
        /** "shape": "round": a round key. */
        bool round = false;
        /** "band": where its name is written, as a control's; none: on it. */
        QRectF band;
        bool local = false;
        int segments = 12;
    };

    /** What the maker publishes about the board (its manual: "published":
     *  {"source": "...", "widthMm": 405, "heightMm": 204, "counts":
     *  {"fader": 8, ...}}). selfTest() holds the drawing to it: each count
     *  of the drawing equals the maker's, the drawing's shape is the
     *  board's within 2%. "drawnMm": [263, 251] when the drawing is only a
     *  part of that size (the PMJ's control plate, without its sloped
     *  front): the shape is then held to it. */
    struct Published
    {
        QString source;
        double widthMm = 0;
        double heightMm = 0;
        /** What the drawing covers; empty: the whole board. */
        QSizeF drawnMm;
        QHash<QString, int> counts;
        /** The size the drawing stands for, in mm. */
        QSizeF sizeMm() const { return drawnMm.isEmpty() ? QSizeF(widthMm, heightMm) : drawnMm; }
        /** The maker's size is known (a board with no published size is
         *  held to its counts only). */
        bool isValid() const { return widthMm > 0 && heightMm > 0; }
        bool hasCounts() const { return !counts.isEmpty(); }
    };

    struct Section
    {
        QString label;
        QRectF rect;
    };

    /** DeskRecord::Role's keys: "stop", "gm", "go", "back". */
    struct Role
    {
        QString role;
        quint32 channel = 0xFFFFFFFF;
        bool seed = false;
    };

    /** A board job given to a control the first time the board is set up
     *  here, when the show has what it needs ("jobs": the iCON P1-M's
     *  faders 1-8 are the show's first eight groups' levels). Only
     *  "groupLevel" today: @a n is the show's Nth fixture group (1-based,
     *  by id). ControlMap::seedBoardJobs(). */
    struct JobSeed
    {
        quint32 channel = 0xFFFFFFFF;
        QString job;
        quint32 n = 0;
    };

    /** A mixer board's channel strips ("strips": the iCON P1-M's eight),
     *  each one fader and its keys, in strip order (BoardTransport). A
     *  strip without a key has kNone there. */
    struct Strips
    {
        QList<quint32> faders, sel, mute, solo, rec;
        /** "vpots" / "vpush": each strip's V-Pot (turned) and its push: SEL
         *  held + the V-Pot picks the strip's group master (BoardTransport). */
        QList<quint32> vpots, vpush;
        /** "display": "mcu": a Mackie Control scribble strip (the P1-M's
         *  D2 / D4) is written with the strips' names. */
        bool mcuDisplay = false;
        /** "display": {"kind": "mcu", "colour": "xtouch"}: the scribble
         *  strips have Behringer's backlight colours too (the strip state
         *  colours, docs/design/SURFACE_STATE_COLOURS.md). Empty: none. */
        QString displayColour;
        /** "meters": "mcu": a level meter per strip that Mackie Control
         *  channel pressure lights (the X-Touch's eight LEDs, the P1-M's
         *  twelve): each strip's live output there (boardtransportmeters.cpp). */
        bool mcuMeters = false;
        int count() const { return int(faders.size()); }
    };

    /** A control the board sends as several ("folds": [{"ch": 513, "others":
     *  [4609, ...], "lamp": "first"}]): the X-Touch One has one fader, but
     *  speaks as whichever of a Mackie desk's eight strips (or its master)
     *  its own CHANNEL, BANK, SELECT and MASTER keys last chose, and says
     *  nothing of the choice. Heard on any of @a others it is @a channel
     *  (InputPatch), and what @a channel is sent goes to all of them, so the
     *  board has it right on every strip -- with @a lampFirst, to @a channel
     *  only (a SELECT lit on all eight would choose for the board). */
    struct Fold
    {
        quint32 channel = 0xFFFFFFFF;
        QList<quint32> others;
        bool lampFirst = false;
    };

    /** A named page of operating labels (the surface pages design: "Colour",
     *  "Position"): what a control does while that page is on. Read and
     *  kept; none of the built-in layouts has one yet. */
    struct Page
    {
        QString name;
        QHash<quint32, QString> labels;     //!< channel -> label
    };

    SurfaceLayout() {}

    bool isValid() const { return !m_profile.isEmpty() && !m_controls.isEmpty(); }
    /** The input profile it draws (QLCInputProfile::name()). */
    QString profileName() const { return m_profile; }
    /** "APC40 mkII" */
    QString name() const { return m_name; }
    /** For a footer chip: "APC40" */
    QString shortName() const { return m_short.isEmpty() ? m_name : m_short; }
    /** The DAW protocol the board speaks as set up here ("daw": "Mackie
     *  Control" for the P1-M, "FaderPort" for the FaderPort 2 in its native
     *  mode): a DAW running on this computer may grab it too
     *  (SurfaceSetup::dawWarning()). Empty: none. */
    QString daw() const { return m_daw; }
    QSizeF size() const { return m_size; }
    /** Millimetres of the real board in one grid unit (its key sizes for
     *  the key label sheets); 0: not known. Measured off the board's
     *  published size, to be checked with a rule. */
    double unitMm() const { return m_unitMm; }
    /** A fader cap's real size, across and along the slot ("faderCapMm":
     *  [14, 24]), on a board drawn true to scale: the fader is drawn as its
     *  slot with that cap. Empty: not given, the plain marker. */
    QSizeF faderCapMm() const { return m_faderCapMm; }

    /** What a printed key label is stuck on ("keys": {"surface": ...}):
     *  Frosted: a backlit pad under a frosted cover (the APC pads), so a
     *  label sits on top and may be clear, ink only; Solid: an unlit pad
     *  (the LPD8), an opaque label; Keycap: a backlit key whose cap comes
     *  off (the PMJ's Cherry MX), clear ink on a clear cap, or a full
     *  cover; Prelabelled: keys that already carry the maker's legend
     *  (FaderPort 2, P1-M, MaizeDMX), a cover that hides it. Unknown: not
     *  said. */
    enum KeySurface { SurfaceUnknown, Frosted, Solid, Keycap, Prelabelled };
    /** The real size of a group of keys, as measured off the board (the
     *  drawing is only a picture): "keys": {"sizes": [{"kind": "pad",
     *  "face": "Clip stop", "maxW": 1.2, "mm": [21, 10], "pitchMm": [24, 15],
     *  "coverMm": [18.5, 18.5]}]}. The first rule whose kind (button / pad),
     *  face prefix and largest drawn width match a control wins. @a mm is
     *  the label's cut (the pad, or a cap's legend window), @a cover the
     *  size that hides the whole cap, @a pitch the distance from one key's
     *  start to the next across and down (a sheet is laid out at it). All
     *  millimetres, as stored; 0: not given (the drawing times unitMm()). */
    struct KeySize
    {
        QString kind;           //!< "button", "pad" or empty: either
        QString facePrefix;     //!< empty: any
        double maxW = 0;        //!< drawn width, grid units; 0: any
        QSizeF mm, cover, pitch;
        KeySurface surface = SurfaceUnknown;    //!< empty in the file: the board's
    };
    KeySurface keySurface() const { return m_keySurface; }
    const QList<KeySize> &keySizes() const { return m_keySizes; }
    /** A row of keys whose names are printed on the board beside them (the
     *  X-Touch's F1 to F8, its MIDI to USER row): a tape strip, made by
     *  Print Key Labels…, goes over those names when the keys do other jobs
     *  here. "keys": {"strips": [{"name": "F1 to F8", "keys": [182, ...],
     *  "pitchMm": 0, "bandMm": 0}]}: @a channels left to right, @a pitchMm
     *  one key's centre to the next and @a bandMm the height of the printed
     *  names, as measured on the board (0: not measured; the drawing's
     *  spacing times unitMm() then). */
    struct LabelStrip
    {
        QString name;
        QList<quint32> channels;
        double pitchMm = 0;
        double bandMm = 0;
        int tapeMm = 0;     ///< the tape the row takes (a narrow gap: 9); 0: the one chosen
        /** The row above, key over key (its names' gap too small for a strip):
         *  printed as a second line on this one, ▲ over ▼. Empty: one line. */
        QList<quint32> upper;
        /** "place": where the tape goes when the names are printed on the
         *  keys and not beside them (the nanoKONTROL2's S): "above" or
         *  "below" the keys. Empty: over the names printed beside them. */
        QString place;
    };
    const QList<LabelStrip> &labelStrips() const { return m_labelStrips; }
    /** The index in keySizes() of @p c's rule; -1: none. */
    int keySizeIndex(const Control &c) const;
    /** What its Board Log says when the board is set up ("setupNote"):
     *  what of its defaults needs a key or a screen of the board's own
     *  (the iCON P1-M's Master key, its LATCH key: it has no Shift). */
    QString setupNote() const { return m_setupNote; }

    const QList<Control> &controls() const { return m_controls; }
    const QList<Section> &sections() const { return m_sections; }
    const QList<Printed> &printed() const { return m_printed; }
    const Published &published() const { return m_published; }
    /** What the drawing has of @p kind: "fader", "encoder" (knobs, V-Pots
     *  and wheels), "key" (buttons and pads, touch sensors apart), "panel",
     *  "layer", "meter". */
    int countOf(const QString &kind) const;
    /** What a person calls the control that hears @p channel, as it is
     *  heard there: its face, or its "alsoFace" on an "also" channel. */
    QString faceHeardOn(quint32 channel) const;
    const QList<Role> &roles() const { return m_roles; }
    /** The type's fixed console keys (its profile's console roles, board
     *  Q431): @a role is the profile's word ("Blackout", "FadeStop 5",
     *  "SpeedTap 1"), seed as roles(). ControlMap::consoleJobFromRole(). */
    const QList<Role> &consoleRoles() const { return m_consoleRoles; }
    /** "gm", "go", "back" or "stop" for a profile role ("GrandMaster",
     *  "Go", "Back", "EmergencyStop"); empty for any other. */
    static QString deskRoleKey(const QString &profileRole);
    /** Whether a profile role is one of this computer's console jobs
     *  (Blackout, Blind, SubGo, NextSong, PrevSong, FadeStop N,
     *  ClearSelection, EditLiveStore, EffectSize, TimelineCycle,
     *  SpeedTap N, SpeedRate N, RecordCue, UpdateCue). */
    static bool isConsoleRole(const QString &profileRole);
    /** The desk roles and console roles @p profile declares, in channel
     *  order, each with @p seed. */
    static void typeRolesOf(const QLCInputProfile *profile, bool seed, QList<Role> *roles, QList<Role> *console);
    /** Take the roles from @p profile (the one source); a profile that
     *  declares none leaves the layout's own. */
    void takeTypeRoles(const QLCInputProfile *profile);
    /** Whether the board's roles are learned for this computer's desk
     *  ("seedRoles", true unless the layout says false: the PMJ). */
    bool seedsRoles() const { return m_seedRoles; }
    const QList<Page> &pages() const { return m_pages; }
    const QList<JobSeed> &jobSeeds() const { return m_jobSeeds; }
    const Strips &strips() const { return m_strips; }
    /** A transport key's channel ("transport": {"play": 222, "mode": 168,
     *  "jog": 60, "bankLeft": ...}); invalid when the board has none. */
    quint32 transportKey(const QString &name) const { return m_transport.value(name, 0xFFFFFFFF); }
    /** Every transport key's name, as the layout gives them. */
    QStringList transportKeys() const { return m_transport.keys(); }
    /** The board's run-mode keys ("modeKeys": {"190": "cues", "191":
     *  "timeline"}: the X-Touch's view row, docs/design/XTOUCH_RUN_MODES.md):
     *  channel -> mode name. Empty: the board has only its "mode" toggle. */
    const QMap<quint32, QString> &modeKeys() const { return m_modeKeys; }
    /** "timecodeDisplay": "mcu": a Mackie Control timecode display (CC 64-73)
     *  and two-letter assignment display (CC 74-75). */
    bool mcuTimecode() const { return m_mcuTimecode; }
    /** The controls the board sends as several; empty: none (every board
     *  but the X-Touch One). */
    const QList<Fold> &folds() const { return m_folds; }
    /** "cueDisplay": {"kind": "mcu", "colour": "xtouch", "redrawKeys": [...]}:
     *  the board's one scribble strip and its time display say the next cue
     *  and the one playing (CueScreen). The keys are the board's own, which
     *  may write on that screen themselves: it is sent again after them. */
    bool showsCues() const { return m_showsCues; }
    bool cueScreenHasColour() const { return m_cueScreenColour; }
    const QList<quint32> &cueScreenRedrawKeys() const { return m_cueScreenRedraw; }
    /** "wrongMode": {"channels": [...], "say": "..."}: channels the board
     *  sends only in a mode of its own this layout is not for, and what to
     *  say when one is heard (DeskRecord). */
    const QList<quint32> &wrongModeChannels() const { return m_wrongModeChannels; }
    QString wrongModeWords() const { return m_wrongModeWords; }
    /** The Encoder bank preset (EncoderBank::presetKeys()) the board is set
     *  up with when the show has no Encoder bank yet; empty: none. */
    QString encoderPreset() const { return m_encoderPreset; }

    /** The index of the control that hears profile channel @p channel
     *  (its own, or one of "also"); -1: none. */
    int indexOf(quint32 channel) const;
    /** The default role on @p channel's control; empty when none. */
    QString roleOn(quint32 channel) const;
    /** The channel of default role @p role ("go"); invalid when none. */
    quint32 roleChannel(const QString &role) const;

    /** The board's Shift control (profile channel), when it has one: the
     *  modifier of a "Shift+" job. Invalid when none. */
    quint32 shiftChannel() const { return m_shift; }
    /** Touch of the Grand Master's motor fader (profile channel); invalid
     *  when the board has none. */
    quint32 gmTouchChannel() const { return m_gmTouch; }
    /** Whether @p channel is a touch of the Grand Master's motor fader:
     *  "gmTouch" is one channel or a list of them (the P1-M's master
     *  touch, note 112, and fader 8's, note 111: fader 8 is the master
     *  fader while its Master key is lit, and which touch note it sends
     *  then is the board's). */
    bool isGmTouch(quint32 channel) const
    { return channel != 0xFFFFFFFF && (channel == m_gmTouch || m_gmTouchAlso.contains(channel)); }
    /** The board's touch strip is the Grand Master and jumps to the finger
     *  ("touchPickup": the APC64): each touch picks up first, counting only
     *  near the master (DeskRecord, GrandMasterPickup::touchBegan()). Needs
     *  a gmTouch. */
    bool touchPicksUp() const { return m_touchPickup; }
    /** The board lights nothing of its own on its Shift key: the app lights
     *  it while Shift is held ("shiftLamp": the FaderPort 2 in native mode).
     *  A board that lights its own, or has no lamp there, never says it. */
    bool shiftLamp() const { return m_shiftLamp; }
    /** The board's stop chord ("stopChord": [a, b], profile channels): the
     *  controls that stop only when held together, in either order (the P1-M's
     *  STOP + RECORD, the PMJ's Seq + O). Empty: none. The one two-control
     *  stop beside Shift's (shiftGuardsStop()); DeskRecord::chordInput(). */
    const QList<quint32> &stopChord() const { return m_stopChord; }
    /** The touch sensor of motor fader @p fader (its "touch"); invalid
     *  when it has none. */
    quint32 touchOf(quint32 fader) const;
    /** The motor fader whose touch sensor is @p touch; invalid when none. */
    quint32 faderOfTouch(quint32 touch) const;
    /** The board asks for Shift on its STOP (the e-stop is Shift+STOP), and
     *  on the GO that releases a stop, unless a show says otherwise
     *  (ControlMap::shiftGuard()). */
    bool shiftGuardsStop() const { return m_shift != 0xFFFFFFFF && m_guardStop; }
    bool shiftGuardsRelease() const { return m_shift != 0xFFFFFFFF && m_guardRelease; }
    /** How the board's own faces name the guarded stop and release, for a
     *  board whose keys are not labelled Shift, Stop and Play (the LPD8's
     *  pads: "Pad 1 + Pad 8"); empty: "Shift+Stop" and "Shift+Play". */
    QString guardedStopWords() const { return m_guardedStop; }
    QString guardedReleaseWords() const { return m_guardedRelease; }

    /** The colour an RGB lamp shows for a value sent to it (0..255, as
     *  InputOutputMap::sendFeedBack() takes it). Invalid when the layout
     *  has no colour table. */
    QColor lampColour(uchar sent) const;
    bool hasLampColours() const { return !m_lampColours.isEmpty(); }
    /** "onOff": a light is on (any value above 0, at full) or off, and
     *  nothing else -- its colour is set on the device (the APC64 in Custom
     *  Mode: Akai's Project Editor); a blink is the app's, on and off by
     *  turns. Empty: the value is a level or a colour. */
    QString lampKind() const { return m_lampKind; }
    bool lampsOnOff() const { return m_lampKind == QLatin1String("onOff"); }

    /** What a lamp of one kind (Led or Rgb) is sent for each state of the
     *  lamp rule (SurfaceLamps: dark / live / engaged), from the layout's
     *  "lampLevels": {"led": {...}, "rgb": {...}} (docs/features/
     *  control-surfaces.md, "What a control's light says"). Velocities are
     *  MIDI's 0..127; a channel is the MIDI channel offset a lamp is sent
     *  on (the APCs' brightness or blink), -1 the control's own. */
    struct LampLevels
    {
        /** The layout gives them; else the app's old levels (15 / 127). */
        bool given = false;
        int live = 15;              ///< "live": a press would act (led)
        int engaged = 127;          ///< "engaged": what it does is on (led)
        int on = 127;               ///< "on": the steady full light (the console's own blinks)
        int liveChannel = -1;       ///< "liveChannel" (rgb: a lower brightness)
        int engagedChannel = -1;    ///< "engagedChannel"
        /** "dimColour" (rgb): live is the hue's dim colour (the APC40 mkII,
         *  whose channel is a behaviour, never a brightness). */
        bool dimColour = false;
        /** "dims": live is shown dimmer than engaged on the hardware.
         *  False: on / off only (live on, engaged the board's blink or on). */
        bool dims = true;
        /** "engagedBlinks": engaged is the board's own blink. */
        bool engagedBlinks = false;
    };
    /** The levels of @p channel's lamp (by its kind; Led for a channel the
     *  drawing lacks). */
    LampLevels lampLevels(quint32 channel) const;
    bool hasLampLevels() const { return m_ledLevels.given || m_rgbLevels.given; }

    /** The board's own screen, when it has one (the APC64's: 3 lines of 8
     *  characters): its size, and what each line shows (device setup
     *  writes them). 0 lines: no screen. */
    int displayLines() const { return m_displayLines; }
    int displayChars() const { return m_displayChars; }
    QStringList displayShows() const { return m_displayShows; }

    /** Reads a layout file. Invalid (and @p error says why) when it is not one. */
    static SurfaceLayout fromFile(const QString &path, QString *error = nullptr);
    static SurfaceLayout fromJson(const QByteArray &json, QString *error = nullptr);

    /** The built-in layout of input profile @p profileName; invalid when
     *  the type has none (the map falls back to the list rows). */
    static SurfaceLayout forProfile(const QString &profileName);
    /** What the board of input profile @p profileName is called on screen:
     *  the profile's name, or its drawing's where the maker calls it something
     *  else (the profile "PMJ Black 1" is the PMJ Blackout X1).  Shows and
     *  settings keep the profile's name; never compare this one. */
    static QString boardName(const QString &profileName);
    /** Every built-in layout file (resource paths). */
    static QStringList builtInFiles();
    /** The shipped surface type profile @p fileName ("PMJ-Black-1.qxi"),
     *  as built into the engine: its resource path, to read with
     *  QLCInputProfile::loader(). The installed copy may be a user's. */
    static QString builtInTypePath(const QString &fileName);
    /** Every one of them, by path. */
    static QStringList builtInTypes();

    /** Every problem of this layout against @p profile: a channel of the
     *  profile not placed, or placed twice; a channel the profile lacks;
     *  two controls overlapping; a control off the board; a role on a
     *  channel no control has, a role twice, or one of an unknown name.
     *  Empty: it holds. */
    QStringList selfTest(const QLCInputProfile *profile) const;

private:
    QString m_profile;
    QString m_name;
    QString m_short;
    QString m_daw;
    QString m_setupNote;
    QString m_lampKind;
    int m_displayLines = 0;
    int m_displayChars = 0;
    QStringList m_displayShows;
    quint32 m_shift = 0xFFFFFFFF;
    quint32 m_gmTouch = 0xFFFFFFFF;
    QList<quint32> m_gmTouchAlso;
    bool m_touchPickup = false;
    bool m_shiftLamp = false;
    QList<quint32> m_stopChord;
    bool m_guardStop = false;
    bool m_guardRelease = false;
    QString m_guardedStop;
    QString m_guardedRelease;
    QSizeF m_size;
    double m_unitMm = 0;
    QSizeF m_faderCapMm;
    KeySurface m_keySurface = SurfaceUnknown;
    QList<KeySize> m_keySizes;
    QList<LabelStrip> m_labelStrips;
    QList<Control> m_controls;
    QList<Section> m_sections;
    QList<Printed> m_printed;
    Published m_published;
    QList<Role> m_roles;
    QList<Role> m_consoleRoles;
    bool m_seedRoles = true;
    QList<Page> m_pages;
    QList<JobSeed> m_jobSeeds;
    Strips m_strips;
    QHash<QString, quint32> m_transport;
    QMap<quint32, QString> m_modeKeys;
    bool m_mcuTimecode = false;
    QList<Fold> m_folds;
    bool m_showsCues = false;
    bool m_cueScreenColour = false;
    QList<quint32> m_cueScreenRedraw;
    QList<quint32> m_wrongModeChannels;
    QString m_wrongModeWords;
    QString m_encoderPreset;
    QList<QColor> m_lampColours;
    LampLevels m_ledLevels;
    LampLevels m_rgbLevels;
    QHash<quint32, int> m_index;
};

/** @} */

#endif
