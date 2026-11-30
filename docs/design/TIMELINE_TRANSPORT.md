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

- It attaches to the existing Shows timeline toolbar (the manual-transport
  cluster, hidden while following timecode). No new tab, no new menu or
  menu item: every control is a button or a field on the bar, and the keys
  work only where they mean nothing else.
- One stop: every control that stops the timeline (the chip, Space, the ▾
  menu's Stop, a board, the show's end) goes through
  `ShowManager::slotStopPlayback()`, which stops the Show, and the Show
  stops what it runs, songs included.

## The bar

From left to right, in the centre cluster after the position display:

| Control | What it does | Key |
|---|---|---|
| Position | `bar.beat` when the show has a tempo (Time division BPM 4/4, 3/4, 2/4), else `hh:mm:ss.t`. During a count-in it counts the bars in as `-2.3`, `-1.1` ... | |
| Go to start | The playhead to 0. A playing show plays on from there, as a DAW's (the runner relocates on its own thread: `Show::seekRunning`). | Return (timeline focused) |
| Play / Stop | The play chip: **Play** stopped, **Stop** playing (word and icon follow the real state). Its ▾ keeps **Stop**, which on a stopped show goes back to 0. | Space (anywhere in the tab but a text field) |
| Cycle | On: playback loops from B back to A, songs and cues together. On with no range: the section under the playhead, else four bars from it. | C (timeline focused) |
| A / B | Set the cycle's start / end at the playhead. **Shift-drag on the time ruler** sets both and turns the cycle on. The cycle shows as a band on the ruler. | |
| Count-in | None, 1, 2 or 4 bars of clicks at the show's tempo before Play rolls; the position counts them in. A press of Stop during the count-in cancels it. | |
| Click | Metronome: a click on every beat while playing (the first beat of a bar is higher). | |
| Time division, BPM | As before: the time signature and the tempo, editable. The BPM field is now editable at Time too, for the count-in and click. | |

Not built:

- **Record**: the timeline doesn't record (nothing captures playback into
  items), so there is no record button. If capture-to-timeline is built, a
  record button belongs here.
- **Key** (the musical key in Logic's display): the show has no key.
- **Tempo "KEEP"** (Logic's tempo detection): the show has one tempo.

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

## Tests

`ui/test/showmanager`: each control through its widget (QTest mouse and
keys) with the song's Audio function state and the playhead checked; the
cycle loop also in `engine/test/show`. Layout: `layoutsanity` at 1024x640,
1440x900, 1920x1080, and before/after shots of the bar.
