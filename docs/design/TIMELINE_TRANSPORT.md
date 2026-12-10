# Timeline transport bar

Status: built (053). Owner: the Shows timeline (`ui/src/showmanager/`).

## Why

Branson, bench build 5368, rehearsing a song on the Shows timeline: the play
chip paused the playhead and left the music playing, Space did the same, and
the chip never said Stop. He asked for a transport that looks and works like
a DAW's (his picture was Logic's control bar) with the tools that make
rehearsing a song quick: go to start, cycle (A-B repeat), a count-in and a
click. The picture is a reference for function; the look is ours.

ROI: Value 4 (every music show is built and rehearsed on this timeline),
Fit 4 (it deepens the Show timeline, an existing model; nothing new to
learn for anyone who has used a DAW), Effort 1.5 days, Risk L (UI on the
existing transport, one small engine hook for the loop), Maint. L.
ROI = 4 × 4 ÷ 1.5 ≈ **11**: excellent.

## Guardrails

- It attaches to the existing Shows timeline toolbar, on the clock's row in
  one panel with the clock (bench 9: one row, not a row of its own). No new
  tab, no new menu or menu item: every control is a button or a field on
  the bar, and the keys work only where they mean nothing else.
- **Always on the bar** (bench 9.16: it was hidden while following MTC, so
  a show that follows had no transport at all). Narrow windows compact the
  row step by step (`ShowManager::applyTransportCompaction()`: the "Time
  division:" words, icon-only buttons, shorter count-in words, a narrower
  shows list and clock); only where even that does not fit does the
  transport move to a row of its own below (`updateTransportFit()`). It is
  never folded into the toolbar's ».
- **Following timecode it is greyed**, every control with the tooltip
  "Following MTC: the timecode drives the show. Turn off Follow MTC to play
  from here.", whether or not timecode is arriving. Space, Return, C and a
  board's play do nothing to the show and say that line (the timeline's
  status line and the app's footer, `ShowManager::said`). Bench 9.13: Space
  started the songs on the internal clock while the playhead waited for
  timecode that never came.
- One stop: every control that stops the timeline (the chip, Space, the ▾
  menu's Stop, a board, the show's end) goes through
  `ShowManager::slotStopPlayback()`, which stops the Show, and the Show
  stops what it runs, songs included.

## The bar

From left to right, in the centre cluster after the position display:

| Control | What it does | Key |
|---|---|---|
| Position | `bar.beat` when the show has a tempo (Time division BPM 4/4, 3/4, 2/4), else `hh:mm:ss.t`. During a count-in it counts the bars in as `-2.3`, `-1.1` ... | |
| Go to start | The playhead to 0, only when stopped or paused (bench 9.14, as Logic): while playing the button is greyed and Return does nothing. | Return (timeline focused) |
| Play / Stop | The play chip: **Play** stopped, **Stop** playing (word and icon follow the real state). Its ▾ keeps **Stop**, which on a stopped show goes back to 0. | Space (anywhere in the tab but a text field) |
| Cycle | On: playback loops from B back to A, songs and cues together. On with no range: the section under the playhead, else four bars from it. The button is checkable and shows the mode: a sideways hourglass (⧓) in the palette's Highlight while on, dim while off; tooltip "Cycle A-B (C)". A surface: the board job **Cycle (Timeline)** (`ControlMap::CycleTimelineTarget`, any key, lit while on) and the P1-M's LOOP in its Timeline mode (`"cycle"` in the layout's transport keys, `BoardTransport::toggleTimelineCycle()`). | C (timeline focused) |
| A / B | Set the cycle's start / end at the playhead. **A drag on the ruler's cycle strip** (its top 12 px; Shift-drag anywhere on the ruler too) sets both, on the snap division, and an edge of the band drags alone; and turns the cycle on. The cycle shows as a band on the ruler. | |
| Count-in | None, 1, 2 or 4 bars of clicks at the show's tempo before Play rolls; the position counts them in. A press of Stop during the count-in cancels it. | |
| Click | Metronome: a click on every beat while playing (the first beat of a bar is higher). | |
| Snap | Bar, Beat, 1/2, 1/4 or Off (`transportSnap`; was the toolbar's Snap to Grid button, Cmd+G kept): what a dragged or dropped item lands on, at the tempo where it lands. Shift-drag (or Shift held at a drop) places freely. | Cmd+G |
| Time division, BPM | As before: the time signature and the tempo, editable. The BPM field is now editable at Time too, for the count-in and click. | |

Not built:

- **Record**: the timeline doesn't record (nothing captures playback into
  items), so there is no record button. If capture-to-timeline is built, a
  record button belongs here.
- **Key** (the musical key in Logic's display): the show has no key.
- **Tempo "KEEP"** (Logic's tempo detection) as Logic has it: there is no
  tempo map to edit. Instead each song (an audio item) has its own tempo
  and first downbeat, found in its audio (board Q400, below).

## How it works

- The **cycle loop is in the engine**: `Show::setCycle(on, a, b)` (not saved
  with the workspace: it is a rehearsal tool, like the playhead). On the
  timer thread `ShowRunner::write()` sends the playhead back to A when it
  reaches B (`seekTo(A)`, the same relocate a timecode jump uses), so audio
  and cues loop together with no GUI round trip. Never while following
  timecode (the code is the clock) and only when B > A.
- The **count-in** is a GUI timer on the show's tempo: N bars × beats per
  bar clicks, then the same Play as the chip. The chip says Stop during it.
- The **click** follows the playhead: each time the beat number changes
  while playing, one click (accent on beat 1).
- The **sound** is two short generated tones played with `QSoundEffect`.
  Under the offscreen test platform no sound device is opened; the clicks
  are counted (`TransportClick::count()`), the ones asked to sound are
  counted (`sounded()`, off when Settings ▸ Timeline Click ▸ Sound is off)
  and the position display shows them. The sound is on by default at 70 %
  (`timeline/clickSound`, `timeline/clickVolume`, this computer's). Click
  runs when the Click button is on **or** CLICK is lit on a board
  (`BoardTransport::anyClickOn()`); the board still flashes its lamp. No
  mixing, routing or device choice: one `QSoundEffect` per tone on the
  default output (STRATEGY: no audio engine).

## Seek on click, drops

- A click on the ruler or an empty part of a track emits `playheadSought`;
  while the show runs, ShowManager seeks there (`boardSeek`, as ⌥← / ⌥→) and
  it plays on. We chose to seek on both the ruler and the tracks (a click
  there already moved the playhead; selecting a clip is a click on the clip).
- A drop that a timeline cannot hold (a Show: the type has no clip) says why
  in the footer, before any track or undo step is made. A drop below the last
  track makes the new track by itself, one undo step.
- The marker lane's right-click offers marker actions only over a marker in
  the lane; the ruler and empty lane space offer Add Marker Here.

## Markers: rename, drag, follow cue

- A marker is a labelled `[start, end]` section keyed by its start. A
  **double-click** on it opens a name box in place (Enter commits one undo
  step, Esc or an empty name leaves it); "Go to Marker" is in its menu.
- A **drag** moves it (a body drag keeps its length; an edge drag resizes).
  With Snap on it lands on `snapToDivision()` (Shift frees it), as clips do;
  a click that never moves is not an edit (no undo step). The hover cursor is
  a <-> arrow (`SizeHorCursor`) on the body and while it moves, the split arrow (`SplitHCursor`) on an edge and while its length changes.
- **Follow cue**: `ShowMarker::followFunction` (a Function id) and
  `followOffset` (marker start minus the first clip of that Function, ms,
  signed). `Show::syncFollowedMarkers()` moves every bound marker to
  clip + offset, keeping its length; the Timeline calls it after a clip
  moves and whenever the view is rebuilt (undo, delete, load). One clip per
  Function: the earliest if it is placed more than once.
- **When the cue goes** (its last clip deleted, or the Function removed): the
  marker stays at its last time and is unbound; the status line names it.
  Undo restores clip and binding together (the undo snapshot carries both).
- Saved as `FollowCue="<function id>"` and `FollowOffset="<ms>"` on the
  `<Marker>`; a show without them loads with free markers and an unknown
  attribute is ignored, as the loader reads the attributes it knows.

## A song's own tempo (board Q400)

- `TempoDetector` (`ui/src/showmanager/tempodetect.*`, our own code, no
  library): an onset envelope at 200 frames a second from the decoded mono
  mix (four one-pole bands, each band's log power rising over the highest
  of its last four frames). **The tempo map** (bench 2026-12-03: "mp3s
  typically don't hold a static tempo ... Logic solves this with a tempo
  track"): an anchor, the clearest 8 s window (`analyseWhole()`: the tempo
  by autocorrelation over 50..220 BPM under a log-normal prior around 120,
  refined by folding, a twice-as-fast check); from it the beat is followed
  a bar (4 beats) at a time to both ends, each bar's shift (±P/4) and period
  (±4 %) put on its strongest onsets; a clear bar (comb over its mean ≥ 2,
  an onset on two beats) moves the tempo (the clearer, the more), an
  unclear one (a break) is passed on the tempo it had. The steady part runs
  from three clear bars in a row to the last three, and needs half its bars
  *locked* (moved < 30 ms, an onset on three of four beats: clicks at random
  make a clear bar now and then, seldom a locked one). The map is the beat
  time against beat number as one continuous line with the fewest bends
  (weighted least squares, a bend at least 8 beats from another, kept when
  it moves the tempo ≥ 0.6 %): a tempo point at the steady start and at each
  bend, so the bar grid never jumps. Before the steady start: an intro with
  no beat (`steadyFromMs`), counted back on the first tempo. The first
  downbeat: the first beat of the steady part with an onset (back into a
  bar too short to show the beat), moved to a clearly louder bar position.
  Too short to follow (or no steady part): the whole-song tempo as before.
  `TempoService` runs it on the global thread pool, once per file (path,
  size, date) per session; never on the GUI thread, never near DMX.
- Kept on the `ShowFunction` (`Tempo`, `Downbeat`, `TempoSource` =
  None/Detected/Manual attributes, and `TempoMap="ms:bpm[m];…"`,
  `TempoFrom` for the map; an older show has the one tempo), so copies,
  duplicates and Undo carry it. A Manual one is never replaced by a
  detection that was not asked for; a point set by hand (`m`) stays through
  any detection (`TempoMap::merged`).
- `TempoMap` (`engine/src/showsongtempo.*`): points (time → BPM, each until
  the next, the first running back), bar 1 beat 1; `beatAt()`/`msAtBeat()`
  integrate through the points (O(log n)), so a beat part way through a
  change is part long, part short.
- `Show::songTemposOf()` gives the songs (start, end, BPM, the downbeat and
  the tempo map in show time); `MultiTrackView` keeps them for the ruler,
  grid and snap (`ShowHeaderItem::forEachGridLine`, through the map),
  `ShowManager` for the position, the count-in, the click and the cycle's
  four bars.
- **Speed masters on the timeline**: a running `Show` tells
  `SpeedMasters` its BPM grid and songs when it starts
  (`timelineStarted`), its playhead each tick (`timelineAt`, one uncontended
  lock) and when it stops; a master following `ShowTimeline` reads the song
  under the playhead through its map (else the show's grid; neither: the
  main clock). It used to walk every function on each read, and skipped a
  show laid out in time. A master set to follow the timeline counts as used
  (it shows) and as playing while a show runs (its beat shows).
- Measured 2026-12-03 on the bench song (Everybody Scream, which failed
  as "No steady tempo") against the click in its click-track mix (384
  clicks at exactly 120 BPM, 41.6 to 233.1 s; none in the intro), each
  file decoded stereo at its own rate as the app does: the plain mix finds
  every beat, 7.4 ms late at the median (the band's drums against the
  click), 10.8 ms at the 95th, 11.2 ms at most; the click mix 1.4 ms, 2.0
  and 2.1 ms. Both maps hold 120.00 BPM from about 40 s; the intro before
  (no drums) is free, a short point at its end (115-118 BPM, 36-42 s) where
  something keeps a pulse before the band.
- Detection runs when audio is added (toolbar, Cmd+A, drop from Finder);
  an existing clip is looked at on demand (Song Tempo... ▸ Find in the
  Audio). Real recordings are not in the gate: synthesised click tracks
  and beats are (`ui/test/tempodetect`).

## Tests

`ui/test/showmanager`: each control through its widget (QTest mouse and
keys) with the song's Audio function state and the playhead checked; the
cycle loop also in `engine/test/show`. Every control `isVisible()` on the
clock's row at 1024x640, 1440x900 and 1920x1080 in each timecode mode (not
following; following, no code; following, code arriving), greyed with the
reason while following; Space, Return and C under follow start nothing and
say so; Return while playing doesn't jump; the Cycle button follows C, a
click, a Shift-drag, a board's CYCLE and the map's job (its lamp too);
`engine/test/surfacesim`: the P1-M's LOOP in the Timeline mode. Layout: `layoutsanity` at 1024x640,
1440x900, 1920x1080, and before/after shots of the bar.
