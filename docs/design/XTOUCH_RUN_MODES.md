# The X-Touch: run modes, and the board as a show-editing surface

Written 2026-12-07 from Branson's bench of a full-size Behringer X-Touch (MC
mode, build 6262, `f87308028`) on dink, and his answers the same evening:

> we have play as go .. but that kinda takes away from timeline ... there
> are mode buttons .. midi, inputs, audio inst, aux, busses, outputs and
> user .. perhaps we leverage those .. I think we should use the modes to set
> the run options for this board.

> take advantage of the board as much as we can .. I wanna make it the
> premier way to do show editing given its rather complete set of options

> [faders in Cue mode] I think we can use it as group masters .. but those
> should be uniquely assigned not just randomly .. not sure why these were
> chosen

This note maps the **whole board** onto models that already exist, in
phases. **Phase 1** is built on `feat/060-xtouch-modes` for 0.6.0 (freeze
2026-12-11). **Phases 2 and 3** are designed here, built after phase 1
lands and is benched.

## What was there already

`BoardTransport` (`engine/src/boardtransport.*`, help: *The iCON P1-M*)
gives every Mackie Control board with a layout two modes, **Cues** and
**Timeline**, switched by one toggle key (the layout's `"transport":
{"mode": …}`: the X-Touch's **TRACK**, the P1-M's **FLIP**). In Timeline mode
PLAY / STOP / REW / FF / RECORD / the jog play the Timeline, and the strips
are its tracks (fader = level with motor, MUTE / SOLO / REC / SEL = mute /
solo / arm / select, BANK / CHANNEL page by 8 / 1, scribble strip = track
name). Nothing on the board said TRACK was the switch; the X-Touch's CYCLE,
MARKER, NUDGE, CLICK and SMPTE/BEATS did nothing; its timecode display was
dark; and in Cues the board's own set-up put the show's first eight groups
on the faders in the order they were made (layout `"jobs"`, Q355), paged by
BANK.

Every phase attaches to an existing model: `BoardTransport` (modes,
transport, strips), `ControlMap` bindings and **places**
([CONTROL_MAP_PLACES.md](CONTROL_MAP_PLACES.md): a binding may live in a
cue, a layer, a song, a list), the **page sets** (`SurfacePages`,
[SURFACE_PAGES.md](SURFACE_PAGES.md): this computer's, per device), the
encoder bank, Workbench layers, Show Tree cues and Timeline tracks. No new
top-level model, tab or playback path; no menu item.

## The rules that hold in every mode

1. **Shift + STOP is the emergency stop** in every mode (DeskRecord's stop
   chord; `BoardTransport::owns()` gives STOP back to the desk whenever
   SHIFT is held). A lone **STOP is never the emergency stop.**
2. **The master fader is the Grand Master** in every mode (a desk role; no
   mode owns it).
3. **One status source**: `BoardTransport::mode()`. The footer chip, the
   map's header, the mode keys' lamps, the assignment display and the
   scribble strips all read it.
4. **A mode switch in Operate takes two controls** (SHIFT + the mode key),
   as TRACK already did.
5. **In Timeline mode a lone STOP stops the Timeline's transport**, as a
   DAW's does, and only stops it: the playhead stays where it stopped and a
   second STOP does nothing more (his bench, build 6334: "given we have a <<
   button I'd expect << to go to beginning and STOP just stop"; REW is the
   way back to the start). This does not break the operator control rules: they forbid
   a single-control *emergency* stop and a single-control *disarm*; the
   Timeline's stop is neither. **In Operate** (his decision, bench X24,
   build 6334) a lone STOP does not stop the Timeline: it **pauses** it (the
   playhead stops, the look holds, nothing goes dark), and a lone PLAY
   **resumes** a paused one; **starting** a stopped Timeline (at the start,
   or after a locate) takes **SHIFT + PLAY**, so a brush never starts or
   darkens a show; REW, FF and CYCLE take SHIFT while it runs; SHIFT + STOP
   is the emergency stop. The old *hold STOP for a second* is gone.
6. **A strip is a group master only when a person gives it one**: never by
   the order groups were made in (his 20:05 answer).
7. **Editing from the board is Design only** (rule 8 of a surface): giving
   a strip a group, markers, layer attributes. In Operate the board runs.

## Mode keys (the X-Touch's view row)

Mackie Control's view keys are notes 62-69 (QLC+ channels 190-197); GLOBAL
VIEW is note 51.

| Key (note) | Mode | Phase | Faders 1-8 | Transport |
|---|---|---|---|---|
| **MIDI** (62) | **Cues** | 1 | the group masters you assign | PLAY GO, REW Back |
| **INPUTS** (63) | **Timeline** | 1 | the Timeline's tracks (8 a bank) | a DAW's, counts on the display |
| **AUDIO** (64) | **Show Tree** | 2 (built) | the selected cue's layers / their attributes | cue to cue |
| **A.INST** (65) | **Build** | 2 (built) | the Workbench's layers | as Cues |
| AUX (66) | **Pages** (per user) | 3 | this computer's fader pages | as Cues |
| BUSES, OUTPUTS, USER, GLOBAL | spare | -- | -- | -- |
| TRACK (40) | Cues / Timeline toggle | exists | -- | -- |

A board opts in by data: the layout's `"modeKeys"` (`{"190": "cues",
"191": "timeline"}`). A key not listed stays free to assign in the Control
Map. Left to right is "run, then edit".

**Feedback.** The mode's key lit, the other mode keys dark. The two-letter
**assignment display** says **CU** / **TL** (later **ST**, **BU**, **PG**).
The scribble strips' **lower line** names the mode on strip 1; the upper
line names what each strip is. The footer chip and the Board Log say it as
before.

## Phase 1 (built for 0.6.0)

### Cues

| Control | Job |
|---|---|
| PLAY / REW | GO / Back (Shift + PLAY releases an emergency stop) |
| STOP | alone: the running lists stop in place, PLAY brings the same cue back (footer: *Shift+Stop stops everything*); **Shift + STOP = emergency stop** |
| Shift + REW | to the beginning: the list's first cue is next, nothing plays |
| F1-F8 | this computer's console keys (Sub GO, Prev / Next Song, ...) |
| RECORD / Shift + REPLACE | Record into Cue / Update Cue |
| faders 1-8 | **the group masters you assign**; an empty strip does nothing, "--" on its scribble strip, motor parked at 0 |
| MUTE / SOLO / SEL | mute (black; again: back) / flash / select the strip's group (bench XT5 / XT6, 0.7: MUTE was the flash) |
| SEL held + V-Pot turned, pushed (Design) | give the strip a group (scribble strip shows the pick) |
| BANK / CHANNEL | nothing (said: the strips are yours, no banks) |
| master | Grand Master |
| timecode display | dark; assignment display **CU** |

**Group masters are the show's.** A strip's group is a `GroupLevel`
binding on its fader, saved in the show with its Control Map, set on the
board's map (pick the fader, **A Group's Level** ▸ the group) or on the
board (SEL + V-Pot). `setBinding()` already keeps a target on one control,
so a group is on one strip at most. The board's map says *No group masters
assigned: pick a strip* in its header until one is given.

**Older shows.** A show saved before this kept `BoardJob` records for the
groups the board placed. On load those become the show's own bindings
(nothing moves, nothing is paged or undone by the board any more); a strip
held empty is just free; the old bank is ignored. A show with no saved
board map starts with no group masters.

**Generic.** The same holds for every Mackie Control board with `"strips"`
(the P1-M too: its layout's `"jobs"` are gone).

### Timeline

| Control | Job | Operate, running |
|---|---|---|
| faders 1-8, MUTE, SOLO, REC, SEL | the tracks: level (motor), mute, solo, arm, select | -- |
| BANK / CHANNEL | tracks by 8 / 1 | -- |
| PLAY | play / pause the Timeline | resumes a paused one; starting a stopped one takes SHIFT; pausing a running one is STOP's (SHIFT + PLAY too) |
| STOP | stop the Timeline where it is (never the e-stop; a second STOP does nothing more: no rewind) | pauses it at once (PLAY resumes); stopped or paused: nothing, said |
| Shift + STOP | **emergency stop** | same |
| REW / FF | previous / next marker; REW before the first marker goes to the start, so REW reaches the start from anywhere in at most as many presses as there are markers before the playhead | take SHIFT |
| NUDGE (lamp) | REW / FF step one beat (BEATS) or one second (SMPTE) instead | as REW / FF |
| CYCLE (lamp) | the Timeline's Cycle (A-B loop) | takes SHIFT |
| MARKER, REC | a marker at the playhead | refused: Design only |
| CLICK (lamp) | the lamp flashes on each beat (visual: no audio engine) | -- |
| SMPTE/BEATS | the display: HHH.MM.SS.FF or BAR.BT.16.TCK; SMPTE / BEATS lamps | -- |
| jog | moves the playhead (the app's own seek: the video viewer and the display follow); a tenth of a second a click, x2 / x4 / x8 as it turns faster; Shift: zoom | refused, said: pause first |
| SCRUB (lamp) | fine jog: a frame a click, no speed-up | -- |

**The jog** (his 21:xx ask, a must for phase 1). Stopped or paused it
seeks the playhead through `TimelineHandler::seek` (`ShowManager::boardSeek`,
the same call the app's own marker jumps and keys use, so the video viewer
and the timecode display follow). Playing **in Design** it moves the
playhead and the Timeline plays on from there, as Logic's and Cubase's jog
does while playing; **in Operate** with the Timeline running it does not
move it (said), as REW / FF there take SHIFT. Speed follows the hand:
clicks under 120 / 60 / 30 ms apart go two, four, eight times as far;
clicks arriving under 4 ms apart were held up behind the GUI, not turned
that fast, and keep the speed the hand had. While the show **plays** each
seek restarts it (`boardSeek`: stop, wait, start), so a spin's clicks are
gathered and applied as one seek every 90 ms: the show restarts at most
once a window, never once a click (independent review, finding 1).
**SCRUB** lit makes it fine: one frame a click. Under the jog a *Stop
Here* marker (feat/060-timeline-menus) does nothing special; under PLAY it
pauses as on the app side, because the board's PLAY is the app's own
play. REW / FF are `jumpMarker(±1)`, the same call as the app's ⌥← / ⌥→.
A show following live timecode is never moved from the board.

**The counts.** BEATS reads the song under the playhead
(`Show::songTempoAt`, its own beats per bar), else the show's time division
(4/4, 3/4, 2/4 at its BPM). A show in plain Time starts on SMPTE, one with a
tempo on BEATS; the key flips it per board. The display is refreshed every
50 ms while a board is in the Timeline, sending only the digits that
changed (CC 64-73; assignment CC 74-75; lamps notes 113 / 114).

## Phase 2: editing from the board

### Show Tree mode (AUDIO)

For the **selected cue's layers** (the Show Tree's selection; the Workbench
docked there edits it):

| Control | Job |
|---|---|
| strips 1-8 | the cue's layers, 8 a bank (BANK / CHANNEL) |
| fader + motor | the layer's level (CONTROL_MAP_PLACES B3: picked up, able to go to full) |
| SOLO | the layer's **Solo** (the existing per-layer Solo, a confirmed win) |
| MUTE | the layer left out of the **preview** (Solo's opposite; decided 2026-12-13, question 7): Design only, nothing saved |
| SEL | the layer opened in the Workbench; its fixtures the selection |
| REC | store the layer (Record into Cue) |
| V-Pots + rings | the open layer's attributes: intensity, colour, shutter, pan / tilt ... (the encoder bank's banks; Shift + BANK steps them; rings follow the value) |
| V-Pot push | fine; push twice: home |
| jog | cue to cue in the list (Shift: song to song); nothing goes live |
| SAVE / UNDO / CANCEL / ENTER | Save, Undo, release the edit, store |
| scribble strips | layer names over the attribute's value |

### Build mode (A.INST)

The Workbench stack (`WorkbenchStack`): strips = its layers, as above,
plus **+ Scene / + EFX** on F-keys with SHIFT. Same attribute V-Pots.

**Built** (2026-12-13, `BoardTransport::Build`, `BuildHandler` installed by
the app on Build's Workbench): **BU** on the display; a cue's own layer
rides; a scene's, a member's or an effect's fader has no job ("--",
question 8); SEL selects the row; SOLO / MUTE only on cue layers; UNDO is
Build's shared undo; **SHIFT + F1** = + Scene (a new empty one, not the
picker), **SHIFT + F2** = + EFX; F1-F8 alone stay the console keys; no jog.

### Run per cue: faders that change with the cue

A cue may carry its own fader assignments: a fader bound to a setting in
that cue (an effect's size, speed, colour), a speed master or a group. This
is **CONTROL_MAP_PLACES Part B** (ctlmap-4: a fader binding at a **cue**
place, `ControlMap::Place::inCue()`, narrowest armed place wins, Q426-Q430
decided). The board adds only what a motor needs: on GO the strips whose
binding changed with the cue drive to the new values; the scribble strip
names the new job. So per-cue faders live **in the show** (Control Map,
places), never in a new store.

## Phase 3: per-user pages

**What lives where.**

| | Lives in | Why |
|---|---|---|
| Group masters, per-cue fader jobs, markers | the **show** (Control Map, places) | they are the show's design; they travel with the file |
| Fader **pages** (sets of assignments), the mode-key map, NUDGE / CLICK / SMPTE choice | **this computer**, per board identity (`SurfacePages` page sets, QSettings, as Q333 b) | they are the operator's way of working, not the show's |
| GO / Back / Stop / GM, F1-F8 console keys | this computer (DeskRecord, as today) | unchanged |

**Paging.** In **Pages** mode (AUX) the eight faders and V-Pots are the
page set's page; **SHIFT + F1-F8** pick page 1-8 (F1-F8 alone stay the
console keys; today SHIFT + F7 / F8 are Fade and Stop and Clear the
Selection: in Pages mode those two move to **OPTION + F7 / F8**, or the
pages use **BANK ◀ ▶** instead: open question 4). Shift + STOP is never a page
key (PageSet's checker already refuses a page job on GM, STOP, GO, Back).

## Generic vs X-Touch only

| Part | Generic (any Mackie Control board with a layout) | X-Touch only (layout data) |
|---|---|---|
| Mode keys | the `"modeKeys"` mechanism | its notes 62-63 |
| User-assigned group masters | yes (P1-M too) | -- |
| Cues / Timeline transport | yes | CYCLE, MARKER, NUDGE, CLICK keys exist |
| Timecode / assignment display | MCU CC 64-75 (`"timecodeDisplay": "mcu"`) | boards with the display |
| SMPTE / BEATS lamps | notes 113 / 114 | yes |
| Scribble strip lower line | MCU SysEx offset 56 | -- |
| Strip colours | -- | SysEx 0x72 (phase 2: mode colours) |

The P1-M's notes 62-69 are its user keys (*Green 1-8*) with jobs, so it
gets no `"modeKeys"`; it keeps FLIP.

**The flash is SOLO's, MUTE mutes** (bench XT5 / XT6, 2026-12-15, for 0.7:
"shouldn't mute black out, not full? ... I'd think solo would flash"). In
Cues **MUTE** takes its strip's group to black as a mixer's mute
(`GroupMasters::setMuted()`: the group's intensity channels scaled to 0,
master or none, until MUTE again; not saved, a new show lets go) and blinks
while it is; the fader keeps its place and the Run tab says *MUTED*. A held
**SOLO** is the flash below (a flash over a muted group is seen while held).

**The flash is at full whatever the group's master says** (bench X7,
build 6334). A group master scales every layer, so a Flash under a master at
118 of 255 (or at the bottom) came out dim or dark; `GroupMasters::setFlashed()`
now lifts the master off the channels of a group while it is flashed (the
Grand Master still applies), and the footer says what a held SOLO flashes, or
that its group has no dimmer or colour channel to flash.

**SOLO's flash (follow-up).** A held SOLO (MUTE before 0.7) flashes its strip's group
through `ControlMap::setGroupFlash` directly, not through `ControlMap::press`
with a FlashGroup binding, so it skips the place check a map job gets
(`placeLive`, Q424). In Cues a strip's group master has no place (it is the
show's, everywhere), so nothing is lost today; when per-cue faders (phase 2,
CONTROL_MAP_PLACES Part B) give strips places, the flash goes through
`press` with them. The flash is let go of when the board is unplugged or
patched again, and its lamp follows the map (an emergency stop drops it).

## ROI and build order

| # | Phase | What | Days (with tests) | ROI |
|---|---|---|---|---|
| 1 | 1 | mode keys, DAW transport, counts, user-assigned group masters | 2 | **High**: the bench's confusion (PLAY = GO in the Timeline, random groups on faders) gone before the February show; a DAW user needs no explanation (UX-76) |
| 2 | 2 | Show Tree mode: layer strips, Solo, attribute V-Pots with rings | 4 | **High** for the classroom (hands on faders, not mouse); medium for the show |
| 3 | 2 | per-cue fader jobs with motors on GO (ctlmap-4 Part B first) | 3 + Part B | **High** once Part B exists: the board follows the show |
| 4 | 2 | Build mode (Workbench layers) | 2 | Medium: shares most of 2 |
| 5 | 3 | per-user pages, Shift + F-key paging | 3 | Medium: power users; ships after 2 is benched |
| 6 | 3 | strip colours, GLOBAL / spare keys | 1 | Low |

## Decided (Branson, 2026-12-13)

The six questions below were answered:

1. **Mode keys**: MIDI = Cues, INPUTS = Timeline, AUDIO = Show Tree,
   A.INST = Build, AUX = Pages (the default).
2. **NUDGE** stays a toggle.
3. **CLICK** stays a beat on its own lamp.
4. **Pages** (phase 3) use **BANK ◀ ▶** in Pages mode; SHIFT + F-keys
   keep their jobs.
5. **Show Tree mode's jog** steps cues on the screen only, never GO / Back.
6. **Per-cue faders** (later): a strip with no job in the new cue falls
   back to the next wider live binding; with none it is empty, "--" on its
   scribble strip.

The board is for editing convenience now (not in the February show's
rack) and a selling point for the release later in 2027.

**Built** on `feat/next-xtouch-edit-modes` (next release line): the
layer-level ride engine (`LayerRides`, CONTROL_MAP_PLACES B3 without layer
places yet) and Show Tree mode on AUDIO (`BoardTransport::ShowTree`,
`engine/src/boardtransportedit.cpp`; the X-Touch layout's SAVE / UNDO /
CANCEL / ENTER became transport keys, owned only in Show Tree mode). What
the build settled that the table above left open: REC on any strip and
ENTER store everything the board changed (the rides and the V-Pots' Record
into Cue), not one strip's; the V-Pot push keeps the Encoder bank's rule
(held while turning: fine; a tap: home), not "push twice"; the strips stay
named in Operate but every edit there is refused, said, its lamp dark.

7. **MUTE in Show Tree mode** (decided 2026-12-13): a Design-only
   **preview mute**, the opposite of Solo. MUTE leaves that layer (and its
   child layers) out of the cue preview, so you see the cue without it;
   again, it is back. Several layers may be muted; another cue in preview
   lets go of them. Nothing in the show changes and nothing is saved or
   undone (`ShowTreeController::setPreviewMute`). Built.
8. **Build mode's faders** (decided 2026-12-13): on a Show Tree cue loaded
   in the Workbench the faders ride its layers as in Show Tree mode; on a
   scene, collection or other function layer the fader does nothing and
   the strip shows "--". SEL, the V-Pots and + Scene / + EFX work there.
   Riding a scene layer's intensity (Store into the scene's dimmer values)
   is a possible later slice.

## How question 7 was put (for the record)

   The tree
   has no operation that turns a layer off in one cue and back on: Release
   (`setLayerRelease`) stops a layer *tracking on after* the cue, Untrack
   From This Cue keeps it out of this cue and the ones after it, Delete
   removes it, and the preview's Solo is the opposite (only that layer).
   None is "off here, on again, the cues after unchanged". So MUTE is left
   unassigned in Show Tree mode (free for the Control Map). Options: (a) a
   new per-cue, per-layer *Off* flag in the model (a tree change, saved);
   (b) MUTE = Untrack From This Cue / Track Again (exists, but changes the
   cues after); (c) MUTE = a Design-only preview mute (the opposite of Solo,
   not saved: nothing in the show changes); (d) leave it free.

## Open questions for Branson (answered 2026-12-13, see above)

1. **Which mode on which key?** Default: MIDI = Cues, INPUTS = Timeline,
   AUDIO = Show Tree, A.INST = Build, AUX = Pages.
2. **NUDGE**: a toggle that makes REW / FF step (built), or a hold
   modifier (NUDGE held + REW / FF)?
3. **CLICK**: a visual beat on its own lamp (built), or should it light
   every strip's SEL on the beat, or be the Timeline's snap?
4. **Pages**: SHIFT + F1-F8 (moving Shift + F6-F8's jobs in Pages mode), or
   BANK ◀ ▶ in Pages mode?
5. **Show Tree mode's jog**: step cues on the screen only (proposed), or
   GO / Back in Operate?
6. **Per-cue faders**: should a strip with no job in the new cue keep the
   last cue's job (tracking) or go empty?
