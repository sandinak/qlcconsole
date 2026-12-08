# X-Touch run modes and the board as a show-editing surface

Written 2026-12-07 from Branson's bench of a full-size Behringer X-Touch (MC
mode, build 6262, `f87308028`) on dink:

> we have play as go .. but that kinda takes away from timeline ... there
> are mode buttons .. midi, inputs, audio inst, aux, busses, outputs and
> user .. perhaps we leverage those .. I think we should use the modes to set
> the run options for this board.

Scope widened the same evening: "take advantage of the board as much as we
can .. the premier way to do show editing". So this note maps the **whole
board** onto the models that already exist, in phases. **Phase 1** (run
modes: Cues and Timeline, with the counts on the display) is built on
`feat/060-xtouch-modes` for 0.6.0. **Phase 2 and later** (the editing modes)
are designed here and built after phase 1 lands.

## What was there already

`BoardTransport` (`engine/src/boardtransport.*`, help: *The iCON P1-M*)
already gives every Mackie Control board with a layout two modes, **Cues**
and **Timeline**, switched by one toggle key (the layout's
`"transport": {"mode": …}`: the X-Touch's **TRACK**, the P1-M's **FLIP**).
In Timeline mode PLAY / STOP / REW / FF / RECORD / the jog play the Timeline,
the strips are its tracks (fader = level, motor follows; MUTE / SOLO / REC /
SEL = mute / solo / arm / select). Nothing told the operator that TRACK was
the switch, the X-Touch's **CYCLE**, **MARKER**, **NUDGE**, **CLICK** and
**SMPTE/BEATS** keys did nothing, and its timecode display stayed dark.

Phase 1 attaches to that object. No new model, tab or playback path; no
menu item.

## The rules that hold in every mode

1. **Shift + STOP is the emergency stop** in every mode (DeskRecord's stop
   chord; `BoardTransport::owns()` gives STOP back to the desk whenever
   SHIFT is held). A lone **STOP is never the emergency stop.**
2. **The master fader is the Grand Master** in every mode (a desk role; no
   mode owns it).
3. **One status source**: `BoardTransport::mode()`. The footer chip, the
   Control Map header, the mode keys' lamps, the assignment display and the
   scribble strips all read it.
4. **A mode switch in Operate takes two controls** (SHIFT + the mode key),
   as TRACK already did: a running show never changes under one press.
5. In Timeline mode a lone STOP stops the *Timeline's transport*, which is
   what a DAW's STOP does. That does not conflict with the operator control
   rules (they forbid a single-control *emergency* stop and a single-control
   *disarm*; the Timeline's stop is neither). In **Operate with the
   Timeline running** a lone STOP still has to be **held for a second**
   (the existing Blackout-key hold), and PLAY (pause), REW and FF take SHIFT,
   so a show is never stopped or moved by a brush.

## Mode keys (the X-Touch's view row)

Mackie Control's "fader bank view" keys are notes 62-69 (QLC+ channels
190-197) and GLOBAL VIEW note 51 (179).

| Key (note) | Mode | Phase | Notes |
|---|---|---|---|
| **MIDI** (62) | **Cues** | 1 | run the cue list: PLAY = GO, REW = Back |
| **INPUTS** (63) | **Timeline** | 1 | DAW transport on the open Timeline, counts on the display |
| **AUDIO** (64) | Build | 2 | the Workbench: strips = layers |
| **A.INST** (65) | Show Tree | 2 | strips = cues around the current one |
| AUX (66) | Look (attributes) | 3 | V-Pots = attribute pages, faders = channels |
| BUSES (67) | Groups | 3 | faders = group masters whatever the run mode |
| OUTPUTS (68) | (spare) | -- | unassigned |
| USER (69) | (spare) | -- | unassigned |
| TRACK (40) | toggle Cues / Timeline | exists | kept, so nothing learned so far breaks |

The keys come from the layout's new `"modeKeys"` (`{"190": "cues", "191":
"timeline"}`), so a board opts in by data and the code stays generic. A key
not in `"modeKeys"` stays free to assign in the Control Map. Left to right is
"run, then edit": the run modes on the first two keys, the editing modes
after them.

**Feedback.** The active mode's key is lit, the other mode keys dark (TRACK
stays lit in Timeline, as before). The two-character **assignment display**
says **CU** or **TL**. The scribble strips' **lower line** says the mode
(`CUES`, `TIMELN`) on strip 1; the upper line keeps the groups' or tracks'
names. The footer chip and the Board Log say it as before ("X-Touch:
Timeline · 1-8").

## Per-mode key map

### Cues (phase 1: today's behaviour, unchanged)

| Control | Job |
|---|---|
| PLAY | GO (Shift + PLAY releases an emergency stop) |
| REW | Back |
| STOP | nothing alone (footer: *Shift+Stop stops*); **Shift + STOP = emergency stop** |
| F1-F8 | this computer's console keys (Sub GO, Prev / Next Song, ...) |
| RECORD / Shift + REPLACE | Record into Cue / Update Cue |
| faders 1-8, MUTE, SEL | groups (level, Flash, select in Build) |
| master | Grand Master |
| timecode display | dark |

### Timeline (phase 1)

| Control | Job | Operate, running |
|---|---|---|
| PLAY | play / pause the Timeline | pause takes SHIFT |
| STOP | stop the Timeline (not the e-stop) | hold 1 s |
| Shift + STOP | **emergency stop** | same |
| REW / FF | previous / next marker | take SHIFT |
| NUDGE (lamp) | toggles REW / FF to step one beat (BEATS) or one second (SMPTE) instead of a marker | as REW / FF |
| CYCLE (lamp) | the Timeline's Cycle (A-B loop) on / off | -- |
| MARKER, RECORD | a marker at the playhead | refused: markers are added in Design |
| CLICK (lamp) | visual click: the CLICK lamp flashes on every beat while on | -- |
| SMPTE/BEATS | the display shows time (HHH.MM.SS.FF) or counts (BAR.BT.16.TCK); SMPTE / BEATS lamps say which | -- |
| jog | scrub (stopped or paused); Shift: zoom | -- |
| faders 1-8, MUTE, SOLO, REC, SEL | tracks: level, mute, solo, arm, select | -- |
| BANK / CHANNEL | tracks by 8 / by 1 | -- |
| master | Grand Master | -- |

**The counts.** BEATS reads the show's tempo: the song under the playhead
(`Show::songTempoAt`, its own beats per bar), else the show's time division
(4/4, 3/4, 2/4 at its BPM). A show in plain Time with no song tempo starts in
SMPTE; one with a tempo starts in BEATS; the key flips it per board. The
display is refreshed ten times a second while a board is in Timeline mode.

CLICK is visual only: qlcconsole has no audio engine (STRATEGY "Not built").

### Build (phase 2)

Attaches to the Workbench and the encoder bank / page sets
(`workbenchencoders.cpp`, `SurfacePages`, Design only).

| Control | Job |
|---|---|
| strips 1-8 | the open stack's layers (BANK / CHANNEL page them) |
| fader + motor | the layer's level; motor follows the screen |
| SOLO | the layer's **Solo** (the existing per-layer Solo, a confirmed win) |
| MUTE | the layer off / on |
| SELECT | the layer becomes the one the editor shows; its fixtures the selection |
| REC | store the live programmer into that layer |
| V-Pots + rings | attributes of the selection (the X-Touch encoder bank, ring lamps follow the value) |
| V-Pot push | fine / home the attribute |
| SAVE / UNDO / CANCEL / ENTER | the app's Save, Undo, Clear, Store |
| cursor keys, ZOOM | next / previous fixture in the selection, zoom the preview |
| scribble strips | layer names over attribute values |

### Show Tree (phase 2)

| Control | Job |
|---|---|
| strips | the cues around the current one (strip 1 = current) |
| jog | step through cues (Shift: through songs) |
| SEL | open the cue in the Workbench |
| MARKER | a cue at the Timeline's playhead (the Timeline / Show Tree link that exists) |
| F-keys | as in Cues |

### Look and Groups (phase 3)

Look: faders = channels of the selected fixture, V-Pots = attribute pages
(page set). Groups: faders = group masters (the Cues strips, kept when the
transport is in Timeline).

## Generic vs X-Touch only

| Part | Generic (any Mackie Control board with a layout) | X-Touch only (layout data) |
|---|---|---|
| Mode keys | the `"modeKeys"` mechanism | which notes (62-69) |
| Cues / Timeline transport | yes (P1-M, Icon, BCF2000 MC) | CYCLE, MARKER, NUDGE, CLICK keys exist |
| Timecode / assignment display | the MCU CC 64-75 message (`"timecodeDisplay": "mcu"`) | boards that have the display |
| SMPTE / BEATS lamps | notes 113 / 114 | yes |
| Scribble strip lower line | MCU SysEx offset 56 | X-Touch strip colours (SysEx 0x72): phase 2 |

The P1-M's notes 62-69 are its user keys ("Green 1-8") with show jobs, so it
gets no `"modeKeys"`; it keeps its FLIP toggle.

## ROI

- **Phase 1** (2 days with tests): one press to the mode you want instead
  of a hidden toggle; the board's own transport keys and display do what
  their legends say, so a DAW user needs no explanation (UX-76 KISS). High:
  it removes the bench's "PLAY is GO in the Timeline" confusion before the
  February show.
- **Phase 2** (4-5 days): Build and Show Tree from the board, layer Solo and
  REC on the strips. High for the classroom (hands on faders instead of
  mouse), medium for the show.
- **Phase 3** (3 days): Look and Groups. Medium; build after phase 2 is
  benched.

## Open questions

1. Which mode on which key (default: MIDI = Cues, INPUTS = Timeline,
   AUDIO = Build, A.INST = Show Tree).
2. NUDGE as a REW / FF step toggle, or as a hold modifier.
3. CLICK as a visual beat flash; or should it be the Timeline's snap?
