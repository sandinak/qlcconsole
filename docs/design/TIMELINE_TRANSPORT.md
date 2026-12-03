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
| A / B | Set the cycle's start / end at the playhead. **Shift-drag on the time ruler** sets both and turns the cycle on. The cycle shows as a band on the ruler. | |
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
  are counted (`TransportClick::count()`) and the position display shows
  them.

## A song's own tempo (board Q400)

- `TempoDetector` (`ui/src/showmanager/tempodetect.*`, our own code, no
  library): an onset envelope at 200 frames a second from the decoded mono
  mix (four one-pole bands, each band's log power rising over the highest
  of its last four frames), the tempo by autocorrelation over 50..220 BPM
  under a log-normal prior around 120, refined by folding the whole song at
  each candidate period (a hundredth of a frame), a twice-as-fast check
  (off-beats as strong as the beats), steadiness as the share of strong
  onsets within 30 ms of a beat (under 0.45: no steady tempo), the first
  downbeat at the first strong onset, moved to a clearly louder bar
  position. `TempoService` runs it on the global thread pool, once per file
  (path, size, date) per session; never on the GUI thread, never near DMX.
- Kept on the `ShowFunction` (`Tempo`, `Downbeat`, `TempoSource` =
  None/Detected/Manual attributes), so copies, duplicates and Undo carry it.
  A Manual one is never replaced by a detection that was not asked for.
- `Show::songTemposOf()` gives the songs (start, end, BPM, the downbeat in
  show time); `MultiTrackView` keeps them for the ruler, grid and snap
  (`ShowHeaderItem::forEachGridLine`), `ShowManager` for the position, the
  count-in, the click and the cycle's four bars.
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
