# Performance

How much one computer running qlcconsole can drive, measured on three
machines against the 0.3.0 release candidate (RC8, `849abc83d`) in October
2026, and since November 2026 with every limit bisected to about 5% and
jitter measured on its own ([Limits to ±5%](#limits-to-5-november-2026),
[Jitter](#jitter-how-steady-the-frames-are)). The numbers are from synthetic loads built to be heavier than a real
show (see [What "realistic load" means](#what-realistic-load-means)) and
from long runs of a real show. The data behind every table and chart is in
[`perf-data/`](perf-data/); [How to reproduce](#how-to-reproduce) has the
commands.

## Safe operating envelope

| Computer | Smooth at the realistic mixed load | Fails at | At the smooth limit: tick p99, CPU, memory | Art-Net out at the full 50 fps, every channel changing |
|---|---|---|---|---|
| Raspberry Pi 5 (8 GB) | **80 universes** (13,600 fixtures, 40,800 channels); 128 borderline (frame interval p99 32 ms) | 256 (tick p99 31.8 ms) | 5.5 ms, 1.3 cores, ~130 MB | **32 universes** (64 drops to 27 fps) |
| Intel i7-9750H (Linux container, 8 vCPU) | **256 universes** (43,500 fixtures, 130,000 channels); 384 borderline (30.6 ms) | 512 (21.7 ms) | 8.5 ms, 3.0 cores, ~400 MB | **64 universes** (128 drops to 23 fps) |
| Apple M4 Mac (32 GB) | **768 universes** (130,000 fixtures, 392,000 channels) | 1024 (27.8 ms), also the engine's universe maximum | 8.0 ms, 6.7 cores, ~1.3 GB | **128 universes** (256 drops to 35 fps) |

- **Smooth** means the timer's tick time at the 99th percentile stays under
  its 20 ms budget and the interval between output frames stays at or under
  30 ms at the 99th percentile. **Fails** is the first step where the tick
  p99 goes over 20 ms.
- The engine and the network are separate limits: a Pi 5 can compute 80
  universes of this load, but sends only 32 universes of fully changing
  Art-Net at 50 fps. Size a rig by the smaller of the two.
- Static looks alone cost the timer almost nothing (tick p99 under 1 ms).
  What limits them is the one output thread per universe: smooth to 192
  universes on the Pi 5, 512 on the i7 and the 1024 maximum on the M4.
- A real show is much lighter than this load: the 240-fixture show used
  for the long runs takes a quarter of a core or less on the i7 and the
  M4, and about half a core on the Pi 5.

## Limits to ±5% (November 2026)

The envelope above comes from a doubling ladder (1, 8, 16, 32, 64, 80,
128, 192, 256 … universes): each limit there is a last pass and a first
fail up to 2× apart, which is why its numbers sit on powers of two. Since
November each limit is bisected between them, each count decided by two
runs out of three ([Method](#method)). A limit is the middle of the final
bracket ± half its width; the **noisy band** is where single runs went
either way, so a rig sized inside it will sometimes see the problem.

The realistic mixed load, source `ddb33495f` (0.4.0), Release, no I/O
plugins, offscreen:

| Computer | Timer priority | Smooth to (frame interval p99 ≤ 30 ms) | Noisy band | Breaks at (tick p99 > 20 ms) | Measured |
|---|---|---|---|---|---|
| Raspberry Pi 5 | normal (SCHED_OTHER) | **102 ± 2 universes** (101 held, 104 did not) | 92–110 | 188 ± 4 | 3 Nov 2026, Debian 13, kernel 6.18, Qt 6.8.2, 51 runs |
| Raspberry Pi 5 | real-time (SCHED_FIFO) | **134 ± 2 universes** (132 held, 136 did not) | 128–148 | 134 ± 2 | 3 Nov 2026, as above, 22 runs |
| Intel i7-9750H (Linux container) | normal | measuring: a gate host, its runs fit between gates | | | |
| Apple M4 Max | normal | measuring at night, on an idle machine | | | |

**What this means for sizing a rig:** size by the smooth limit, not the
break: on a Pi 5 at normal priority, frames are already arriving late
(a third of them past 30 ms at 176 universes) long before the tick time
crosses its budget. Plan a Pi 5 for about 100 universes of this load, or
about 130 with real-time priority granted, and stay below the noisy band
for a show.

Static looks alone (one 170-fixture look per universe, nothing else
running), Pi 5 at normal priority: jitter from **142 ± 2 universes**
(band 128–144), breaks at **276 ± 4** (October: smooth to 192).

These are the same machines as the October envelope, on newer code: the
October Pi 5 column says 80 smooth and 128 borderline, which the bisection
puts at 102. The Pi 5 had a system daemon (`olad`) using about one core
throughout (see [Caveats](#caveats)), and the runs were at nice 19.

## Jitter: how steady the frames are

The engine sends a frame every 20 ms. **Jitter** is how far the interval
between frames strays from that, measured on every frame after warm-up:
its median, 99th and 99.9th percentiles and maximum, and the share of
**late frames** (more than 30 ms after the one before). Each late frame is
put down to one of two causes ([Method](#method)): **waiting**, the timer
thread ready but not running (woken late, or held up inside its tick),
or **load**, the tick's own work taking too long.

Raspberry Pi 5, realistic mixed load (median of the runs at each count):

| Universes | Priority | Frame interval p50 / p99 / p99.9 / max (ms) | Late frames | Of them, waiting | Timer wake-up p99 / p99.9 (ms) | Tick p99 (ms) |
|---|---|---|---|---|---|---|
| 32 | normal | 20.0 / 22.5 / 23.4 / 24.0 | 0% | – | 1.5 / 2.0 | 2.9 |
| 32 | real-time | 20.0 / 22.5 / 23.3 / 23.9 | 0% | – | 0.11 / 0.14 | 2.8 |
| 64 | normal | 20.0 / 26.4 / 41.9 / 44.2 | 0.67% | all | 7.6 / 13.9 | 5.3 |
| 64 | real-time | 20.0 / 23.7 / 27.4 / 29.1 | 0% | – | 0.22 / 0.33 | 5.0 |
| 128 | normal | 19.8 / 32.1 / 41.9 / 47.5 | 3.0% | 43 of 44 | 12.2 / 23.3 | 8.8 |
| 128 | real-time | 20.0 / 25.6 / 35.3 / 37.8 | 0.2% | 2 of 3 | 0.33 / 0.38 | 8.0 |
| 192 | normal | 26.9 / 44.9 / 57.5 / 60.5 | 38% | all | 28.0 / 31.3 | 22.9 |
| 192 | real-time | 24.2 / 46.3 / 70.7 / 80.7 | 6.0% | 70 of 73 | 0.51 / 0.55 | 39.3 |

![Frame interval at the 99th percentile against universes, normal and real-time priority, Raspberry Pi 5, with the 30 ms line where jitter starts](images/perf/jitter-rt-pi.svg)

- **At normal priority the Pi 5's jitter is scheduling, not work.** The
  tick itself stays well inside its budget to past 128 universes, but the
  timer thread wakes later and later as the cores fill (p99 from 0.01 ms
  at 1 universe to 12 ms at 128), and nearly every late frame is that wait.
- **Real-time priority takes the wake-up lateness away at every load**
  (p99 under 1 ms even at 256 universes), and the frames stay steady to
  about 134 universes instead of 102.
- **Past that, with real-time priority, the tick waits inside itself**
  (wall time minus CPU time: p99 16 ms at 140 universes, 34 ms at 192):
  most likely blocked on something it shares with the universe threads,
  which still run at normal priority on full cores (the measurement can
  tell waiting from working, not what it waits for). That is why its tick
  p99 crosses 20 ms sooner (134 against 188 universes), and why the two
  edges coincide with real-time priority on.
- **What it means for sizing:** below about 64 universes a Pi 5 is steady
  either way (p99.9 under 42 ms, no late frames with real-time priority);
  between 64 and 100, normal priority loses about one frame in 150 to
  waiting; real-time priority is worth granting on a Pi from there up.

## What "realistic load" means

Every universe holds 170 RGB fixtures (510 channels) and everything below
runs at the same time, all the way through:

- one 170-fixture look per universe;
- for every 4 universes, a chaser with real step times (0.2–1 s holds,
  0–0.5 s fades), a scripted RGB matrix and an EFX;
- for every 8 universes, a Show Tree-style cue list (8 cues × 4 layers,
  2 s crossfades, auto-follow).

At 128 universes that is 128 looks, 32 chasers, 32 RGB matrices, 32 EFX
and 16 cue lists, all running. The number of fixtures per universe (16 to
170, at 32 universes) made no measurable difference to the tick time.

## Charts

### Timer tick vs universes

![Tick time at the 99th percentile against universes for the three computers, with the 20 ms budget line](images/perf/tick-p99.svg)

The tick is the 50 Hz MasterTimer's work for one frame: every running
function's step and the mix into the universes. Each point is a 40 s run
after 10 s of warm-up. A hollow marker is past the safe envelope: over the
budget, or with frames arriving more than 30 ms apart.

The M4's curve dips between 192 and 512 universes. It has 4 performance
and 6 efficiency cores, and which kind the timer lands on changes from run
to run; treat the dip as scheduling, not as the load getting cheaper.

### CPU vs universes

![Whole-process CPU, in cores busy, against universes for the three computers](images/perf/cpu.svg)

Up to the knee, the tick's wall time is its CPU time. Past it, the CPU is
saturated (the Pi 5 at about 3 of its 4 cores, the i7 container at about 5
of 8, the M4 at about 7 of 10) and the tick waits to be scheduled. Memory
grows by about 1.6 MB per universe of this load.

### Art-Net output vs universes

![Art-Net frames per second per universe against universes sent, with the 50 fps full rate line](images/perf/artnet-fps.svg)

One EFX per universe changes every channel every frame, so every frame is
a new ArtDMX packet. The output goes to 127.0.0.1 and is captured there,
so this measures the sender, not a network or a node. About 0.5% of frames
arrive one tick late on every computer at every load: a jitter floor, not
loss. Sequence gaps (dropped frames) appeared only on the overloaded i7, at
128 universes and above.

### Per-function limits

One function type at a time, on 32 universes × 170 RGB fixtures.

The Raspberry Pi 5 column is bisected (November 2026, 0.4.0 `ddb33495f`,
normal priority): the count where jitter starts (frame interval p99 over
30 ms), then where it breaks (tick p99 over 20 ms), each ± half its final
bracket; one number when the two coincide. The other two columns are
still the October ladder: the most that ran smoothly, then the count that
failed, up to 2× apart; "≥" means nothing failed up to the largest count
tried. This is a table rather than a chart: several cells have no failure
to plot.

| Function | Raspberry Pi 5 (bisected) | Intel i7-9750H (Linux container, October ladder) | Apple M4 Mac (October ladder) |
|---|---|---|---|
| Static 170-fixture looks | **440 ± 8** (October: 256 / 512) | ≥ 2048 | ≥ 2048 |
| Chasers, per-step timing (0.2–1 s holds, 0–0.5 s fades) | **260 ± 4** (256 / 512) | 512 / 1024 | 1024 / 2048 |
| Chasers stepping every tick (a worst case) | **4.5 ± 0.5** (fails at 8) | 16 / 32 | ≥ 1024 |
| Scripted RGB matrices (64–256 heads) | jitter from **102 ± 2**, breaks at **158 ± 2** (128 / 256) | 256 / 512 | 512 / 1024 (jitter from 128) |
| EFX (4–19 heads) | **656 ± 16** (512 / 1024) | 1024 / 2048 | ≥ 4096 |
| Cue lists (8 cues × 4 layers, 2 s crossfades, auto-follow) | jitter from **59 ± 1**, breaks at **79 ± 1** (64 / 128) | ≥ 256 | ≥ 256 |

**What this means for sizing a rig:** each row is one function alone on
top of 32 full universes; functions together add up, so a show that uses
several of them heavily runs out before any one row says. Where one
function dominates a Pi 5 show, its bisected row is the number to stay
under, with some margin for the noisy band (in
[`perf-data/edges.csv`](perf-data/edges.csv): `band_lo`, `band_hi`).

Scripted RGB matrices are the most expensive function per instance; a
chaser that steps every frame is the worst case of all, and not something
a show does on purpose.

## Long runs and memory

### The long runs

Each computer ran a real show (DanceHysteria, about 240 fixtures, looping its
cues; no input or output plugins) for hours, then the same show with a
generated block of extra universes, RGB matrices and chasers merged in and
all running ("scaled"). The app ran offscreen with a sandbox home folder.
It was sampled every 30 s; memory slopes are fitted after 30 minutes of
warm-up.

| Computer | Show | Hours | Ticks over 20 ms | Worst tick | CPU | Private memory (macOS: footprint) |
|---|---|---|---|---|---|---|
| Raspberry Pi 5 | real | 5.0 | 22,943 (5,931 in the first hour; 300 to 8,200 an hour after) | 81 ms | 0.55 cores | 141 → 178 MB, +3.6 MB/h |
| Raspberry Pi 5 | scaled | 5.0 | 275,763 (55,000 an hour: **31% of ticks late**) | 153 ms | 3.1 cores | 177 → 280 MB, +1.6 MB/h |
| Intel i7-9750H (Linux container) | real | 4.0 | 48 (12 an hour) | 35 ms | 0.12 cores | 187 → 197 MB, +0.8 MB/h |
| Intel i7-9750H (Linux container) | scaled | 4.0 | 50 (13 an hour) | 44 ms | 3.4 cores | 223 → 297 MB, flat after warm-up (−0.1 MB/h) |
| Apple M4 Mac | real | 12.0 | 5 | 22 ms | 0.24 cores | 106 → 101 MB, flat (−0.06 MB/h) |
| Apple M4 Mac | scaled | 12.0 | 63 (5 an hour; 14 in the first) | 179 ms | 2.0 cores | 155 → 164 MB, no growth (about 210 MB at most, mid-run) |

An hour at 50 Hz is 180,000 ticks, so the i7's 12 an hour is 0.007%, the
M4's scaled 5 an hour 0.003%, and the Pi 5's real-show rate of a few
thousand an hour 1 to 5%. **The scaled show is past what a Pi 5 can run:**
three of its four cores busy and almost a third of the ticks late, for
the whole run. Sized by the envelope above, a Pi 5 show should stay near
the real one. None of the six runs crashed, hung or had to be restarted.

The M4's scaled run had a handful of single slow ticks (worst 179 ms in
its third hour) with the rest of each hour on time; it runs on a Mac
with performance and efficiency cores and the macOS scheduler moving the
timer between them, as in the sweeps. Its memory rose for the first two
hours and then fell back: no leak. The Pi 5's private memory was still
rising slowly at the end of both runs (+1.6 to +3.6 MB an hour); five
hours is too short to say whether it levels off, and the 24-hour run on
a Pi is still to do.

![Private memory over the real-show long run, 10-minute means, for the three computers](images/perf/soak-memory.svg)

![Ticks over the 20 ms budget in each hour of the real-show long run, log scale with a separate zero row](images/perf/soak-ticks-over.svg)

The Pi 5's first hour includes the show loading and every cue's first
playback. Its later hours swing between 300 and 8,200 late ticks an hour,
with the show's cues looping every 30 minutes; the CPU stays near half a
core, so the cause is not load alone (open; the Pi 5 has no SCHED_FIFO
unless granted, see below). The i7's rate matches the earlier
measurements on the same container (11.3 to 13.2 an hour since
mid-October).

### Leaks

Under LeakSanitizer on Linux (a Debug build with ASan and UBSan), cycles of
open a show, make Build edits, run, close leak **74 KB per cycle**, the
same as at RC4:

| Source | Per cycle |
|---|---|
| `Fixture::genericDimmerDef` / `genericDimmerMode`: a fixture definition per generic dimmer (L1) | 35 KB |
| `RGBAudio::~RGBAudio` creates the show's audio capture (L2) | 30 KB |
| `QLCFixtureDef::loadXML`: the reader leaks on a read error (L3) | 5 KB |
| `Fixture::setFixtureDefinition` (most likely L1 again) | 4 KB |

Also still present: the Fixture Manager's group menu keeps its old actions
(L4, about 1,300 actions per open of a big show), and a UBSan report at
teardown (L7). The Inputs/Outputs list growing with each show opened (M1)
is fixed. The labels are those of the leak table in
[TEST_MATRIX.md](dev/TEST_MATRIX.md#matrix-2-scale-leaks-and-clean-installs-on-rc4-items-2-4).

On macOS, `ps` RSS grows by about 60 MB a minute once Art-Net input starts,
while the footprint (what the system charges the app) stays at 145–265 MB.
The growth is reusable allocator pages, not a leak; what the allocator is
holding them for is not known yet.

## Art-Net, OSC and web under input load

The whole app, offscreen, with only the Art-Net and OSC plugins: 32
universes of the realistic load out over Art-Net, plus 16 universes of
Art-Net input and 8 of OSC input. Each phase ran 3 minutes.

| Phase | Raspberry Pi 5: CPU, ticks over 20 ms an hour, web round trip p99 | Intel i7 (Linux container) | Apple M4 Mac |
|---|---|---|---|
| idle (output only) | 1.7 cores, 720, 18 ms | 0.9 cores, 40, 2.5 ms | 0.8 cores, 20, 5 ms |
| 4 universes of Art-Net in | 2.4 cores, 1,200, 258 ms | 2.1 cores, 0, 41 ms | 0.8 cores, 0, 6 ms |
| 16 universes of Art-Net in (44 fps, every channel changing) | 2.4 cores, 1,876, **6.4 s** | 2.2 cores, 897, **1.7 s** | 2.3 cores, 0, 225 ms |
| OSC, 2,000 messages a second | 1.8 cores, 864, 45 ms | 0.9 cores, 0, 2.3 ms | 0.8 cores, 0, 2.6 ms |
| web: 8 WebSocket clients plus HTTP | 1.7 cores, 864, 24 ms (357 requests/s) | 0.9 cores, 0, 3.6 ms (377 requests/s) | 0.8 cores, 0, 4 ms (297 requests/s) |
| all at once | 2.4 cores, 2,230, 6.5 s | 2.2 cores, 622, 3.1 s | 2.3 cores, 0, 207 ms |

- **The output held 49–50 fps in every phase on every computer.**
- **Heavy Art-Net input slowed the GUI and the web interface** in 0.3.0,
  which share the main thread with the input's processing: with 16 fully
  changing universes coming in, a web client waited seconds for an answer
  on the Pi 5 and the i7. OSC and web load on their own cost little.
  **Fixed in 0.4.0:** the main thread rebuilt the effect scripts' MIDI
  data on every input value, and every value crossed from its universe's
  thread as a separate event. On the i7, 16 universes in, 120 s:

  | 16 universes of Art-Net in | 0.3.0 base | 0.4.0 |
  |---|---|---|
  | CPU | 2.2 cores | 1.2 cores |
  | Ticks over 20 ms | 22–25 | 0 |
  | Web round trip p50 / p99 | 0.7 s / 1.8–2.1 s | 2 ms / 41 ms (as idle) |
  | Web requests a second | 9 | 345 |

- The Pi 5's first run of this test crashed as 16 universes of Art-Net
  input started; an identical rerun didn't. The cause is not known yet.

## SCHED_FIFO on Linux

The MasterTimer asks Linux for real-time scheduling (SCHED_FIFO). Without
the `CAP_SYS_NICE` capability or an rtprio limit for the user, Linux refuses
and the timer competes at normal priority with one thread per universe.
On the Pi 5, granting it (`prlimit --rtprio`) at the realistic load:

| Universes | Normal priority: tick p99, frame interval p99, late frames | SCHED_FIFO |
|---|---|---|
| 64 | 5.7 ms, 24.8 ms, 2 late | 5.0 ms, 23.9 ms, 0 late |
| 128 | 7.4 ms, 30.6 ms, 18 late | 13.4 ms, 25.5 ms, 5 late |
| 192 | 15.3 ms, 41.5 ms, 241 late | 22.7 ms, 30.2 ms, 16 late |
| 256 | 28.8 ms, 52.6 ms | 45.7 ms, 55.1 ms |

Real-time priority steadies the frame cadence below saturation (3 to 15
times fewer late frames) but does not raise the ceiling.

**November 2026, with the edges bisected** (0.4.0, `ddb33495f`; the whole
realistic-load sweep at each priority, [Jitter](#jitter-how-steady-the-frames-are)
has the detail; data in [`perf-data/edges.csv`](perf-data/edges.csv) and
[`perf-data/jitter.csv`](perf-data/jitter.csv), `priority` = `normal` or
`rt`):

| Raspberry Pi 5 | Normal priority | SCHED_FIFO |
|---|---|---|
| Smooth to (frame interval p99 ≤ 30 ms) | 102 ± 2 universes | **134 ± 2** (+31%) |
| Timer wake-up lateness p99, at 64 / 128 / 192 universes | 7.6 / 12.2 / 28.0 ms | 0.22 / 0.33 / 0.51 ms |
| Late frames at 128 universes | 3.0% | 0.2% |
| Tick p99 over 20 ms from | 188 ± 4 universes | 134 ± 2 |

Per function (32 universes × 170 RGB fixtures; smooth to, then breaks at):

| Raspberry Pi 5 | Normal priority | SCHED_FIFO |
|---|---|---|
| Static 170-fixture looks, one per universe (universes) | 142 ± 2, breaks 276 ± 4 | **252 ± 4** (both) |
| Chasers, per-step timing | 260 ± 4 | **180 ± 4** (worse) |
| Scripted RGB matrices | 102 ± 2, breaks 158 ± 2 | 106 ± 2, breaks 164 ± 4 |

Granting real-time priority is worth about a third more universes of
steady output on a Pi 5 at the realistic load, and three quarters more
with static looks, and removes the timer's wake-up lateness outright. It
is not a free win: many per-step chasers alone break sooner with it
(180 against 260), and scripted matrices barely move. It does not raise how much work fits in a tick: past about 134
universes the real-time timer waits inside its tick instead. The i7
container cannot grant SCHED_FIFO at all (an unprivileged LXC refuses
`prlimit --rtprio`), so it has no real-time column. To grant it, give
the user an rtprio limit (for example `@audio - rtprio 95` in
`/etc/security/limits.d/` and the user in `audio`), or the binary
`cap_sys_nice`. The i7 container could not grant it at all.

## Universe threads

Each universe has a thread that builds its frame and sends it, woken by
the MasterTimer every tick. The timer is real-time (a time-constraint
thread on macOS, SCHED_FIFO on Linux when granted); the universe threads
used to be ordinary threads. Since 0.5.3 they are real-time too by default
on macOS and Linux (**Settings ▸ Performance ▸ Universe threads**: Standard /
Responsive / Real-time, saved per computer; `QLC_UNIVERSE_SCHED=standard|qos|rt`
overrides it for a run). Windows keeps Standard: not measured there.

The A/B behind the default is `UniverseSched_Test::abOnTheShowsRig`
(`QLC_SCHED_AB=1`, off in the gate): the show's rig (80 universes, 50
sparse, 260 fixtures, 26,364 channels; a Plasma matrix over every pixel, a
circle EFX on the movers, three chasers with fades) and a second copy of it
for 160 universes, to a counting output, offscreen, Release, each mode
20 s after 5 s of warm-up, in one process back to back, the order turned
round every round, the 1-minute load read before each run. 27 November 2026,
`perf/053-faster`, Qt 6.12. Medians of 4 runs (2 for the second newaudio set):

| Host | Universes | Mode | Load | Tick p50 / p99 / p99.9 | Stall p99 | Send p99.9 (worst run) | CPU |
|---|---|---|---|---|---|---|---|
| newaudio (M4 Pro, 8 perf cores) | 80 | Standard | 5.2-13.4 | 0.05 / 7.5 / 11.9 ms | 0.00 | 3.9 ms (9.8) | 37.0% |
| | | Real-time | 5.8-10.5 | 0.07 / 10.2 / 11.9 ms | 0.00 | **1.1 ms** (1.3) | 38.0% |
| | 160 | Standard | 1.5-7.5 | 0.07 / 17.2 / 18.6 ms | 0.01 | 2.3 ms (2.8) | 60.5% |
| | | Real-time | 1.2-3.8 | 0.07 / 17.1 / 18.0 ms | 0.01 | **1.5 ms** (1.5) | 55.7% |
| newaudio, again | 80 | Standard | 5.7-12.0 | 0.05 / 7.4 / 10.2 ms | 0.00 | 3.6 ms (4.0) | 37.5% |
| | | Real-time | 6.7-7.5 | 0.05 / 7.5 / 9.4 ms | 0.00 | **1.3 ms** (1.3) | 36.3% |
| newaudio, Responsive fixed (3 runs) | 80 | Standard | 4.6-7.7 | 0.05 / 6.9 / 8.0 ms | 0.00 | 3.0 ms (3.0) | 36.9% |
| | | Responsive | 3.9-6.3 | 0.06 / 7.6 / 10.4 ms | 0.00 | 1.8 ms (2.3) | 36.1% |
| | | Real-time | 4.9-8.7 | 0.06 / 7.0 / 9.0 ms | 0.00 | **1.0 ms** (1.3) | 35.4% |
| | 160 | Standard | 2.8-11.1 | 0.07 / 17.4 / 20.1 ms | 0.01 | 2.3 ms (2.5) | 60.3% |
| | | Responsive | 2.1-13.2 | 0.07 / 16.6 / 18.4 ms | 0.01 | 1.5 ms (1.5) | 57.0% |
| | | Real-time | 1.7-9.1 | 0.07 / 17.2 / 18.2 ms | 0.01 | **1.5 ms** (1.5) | 55.7% |
| evoms (M5, 4 perf cores) | 80 | Standard | 1.7-5.6 | 0.08 / 11.3 / 12.5 ms | 0.00 | 1.3 ms (8.0) | 42.8% |
| | | Real-time | 1.9-4.4 | 0.07 / 11.3 / 12.1 ms | 0.00 | **0.8 ms** (0.8) | 38.4% |
| | 160 | Standard | 1.6-2.8 | 0.06 / 16.6 / 17.8 ms | 0.00 | 1.5 ms (1.5) | 63.0% |
| | | Real-time | 1.5-5.8 | 0.05 / 15.3 / 16.2 ms | 0.00 | **1.0 ms** (1.3) | 52.3% |
| dink (M4, 4 perf cores), a gate running beside it | 80 | Standard | 2.6-7.4 | 0.02 / 4.7 / 9.2 ms | 0.00 | 1.4 ms (2.5) | 22.4% |
| | | Real-time | 2.8-5.2 | 0.03 / 5.8 / 7.1 ms | 0.00 | **0.5 ms** (1.0) | 18.1% |
| | 160 | Standard | 2.8-4.4 | 0.06 / 9.9 / 12.6 ms | 0.01 | 6.5 ms (13.5) | 47.2% |
| | | Real-time | 3.0-3.7 | 0.04 / 13.7 / 17.2 ms | 0.00 | **1.1 ms** (1.3) | 36.8% |

"Tick" is the MasterTimer's compute (wall) per frame, "stall" that minus
the timer thread's CPU (time it was runnable but not running), "send" the
time from the tick to a universe's frame having gone to its output (every
universe's frames together). In the first sets Responsive (user-interactive
QoS) was refused to the threads (a Mach policy set ahead of it) and is left
out; granted, it sits between Standard and Real-time.

- **On a Mac the timer does not stall**: its stall p99 is 0 in every mode,
  so the tick's tails are its own work, not scheduling, and real-time
  universe threads leave them as they were. Their p99 here is the RGB
  matrix's step (one tick in ten, below).
- **The send's tail is the universe threads**, and real-time ones cut it:
  p99.9 to a third to a half, and the worst run's from up to 13.5 ms to
  1.5 ms or less, on all three Macs at both sizes.
- **No more CPU, often less**: 4 to 11 points less at 160 universes (likely
  fewer preemptions and core moves mid-frame; not measured).
- On a Raspberry Pi 5 (Linux, 160 universes, real-time timer granted) the
  same change took stall p99 from 16.7 to 5.0 ms, tick p99 from 20.0 to
  9.7 ms and send p99.9 from 24 to 13.8 ms, for about 10% more CPU: there
  the timer did wait on ordinary universe threads.
- Not measured: Windows.

### Very large shows on a Mac: Standard past a limit

On macOS, Real-time is used up to a number of universes worked out from the
performance cores and the frame rate. Past it the show's threads run as
Standard, whatever the setting, and Settings ▸ Performance says so.
`QLC_UNIVERSE_SCHED=rt` still forces them real-time, for measuring.

**Why.** The timer declares 1 ms of computation a frame. On a big show it
uses more: 5.6 ms at 1,024 universes, then 1.5 to 3 ms to wake the universe
threads. Past its allowance, the real-time threads it wakes take its core,
so it gets through waking them only as fast as they finish. Measured on
ender (M4 Max, 10 performance cores), 18 December 2026, every universe full
(170 RGB fixtures each), no output, 20 s a run after 6 s of warm-up:

| Universes | Threads | Timer's compute p50 | Waking the threads | Frames/s | Late |
|---|---|---|---|---|---|
| 256 | Real-time | 1.8 ms | 2.3 ms | 49.9 | 0.1% |
| 512 | Real-time | 2.7 ms | 6.8 ms | 49.9 | 0.1% |
| 768 | Real-time | 3.8 ms | 10.6 ms | 49.8 | 0.1% |
| 1,024 | Real-time | 5.6 ms | **14.9 ms** | **36.8** | **31.6%** |
| 1,024 | Real-time, the timer declaring 15 ms | 5.6 ms | 8.2 ms | 49.5 | 0.4% |
| 1,024 | Standard | 5.5 ms | 1.5 ms | 49.7 | 0.1% |

- Waking them takes about the universe threads' whole work (0.14 ms each)
  divided by the performance cores. At 1,024 that and the timer's own compute
  pass 20 ms, and the next frame is late.
- What the universe threads declare makes no difference: 0.1 to 0.5 ms of
  computation and 5 to 20 ms of constraint all gave 35 to 37 frames/s. A
  light show (10 fixtures a universe) held 50 at 1,024 real-time threads.
- Declaring 15 ms for the timer also cured it, which is what shows the cause.
  It is not the fix: it reserves most of a core on every Mac, and the send's
  p99.9 was 10 ms, near Standard's 12.

**The limit** (`Universe::realtimeThreadLimitFor()`) keeps that sum within
86% of the frame:

    universes x (5 us + 140 us / performance cores) <= 0.86 x period

At 50 Hz that is 905 universes with 10 performance cores, 764 with 8 and 430
with 4; at 100 Hz, half. The 86% comes from running both ways near the edge on
ender, 19 December 2026 (`QLC_UNIVERSE_SCHED`, 40 s a run after 10 s of
warm-up, three runs each; each cell has the three):

| Universes | Threads | Late | Frame interval p99 | Send p99.9 | CPU |
|---|---|---|---|---|---|
| 850 | Real-time | 0.13 / 0.07 / 0.20% | 22.3 / 22.3 / 22.4 ms | 5.3 / 5.0 / 5.3 ms | 607 / 614 / 615% |
| | Standard | 0.07 / 0.07 / 0.07% | 22.4 / 22.5 / 22.5 ms | 13.5 / 9.5 / 11.0 ms | 653 / 633 / 657% |
| 900 | Real-time | 0.07 / 0.27 / 0.07% | 23.1 / 23.1 / 22.9 ms | 5.0 / 5.3 / 4.8 ms | 665 / 641 / 636% |
| | Standard | 0.07 / 0.07 / 0.07% | 22.9 / 23.0 / 23.2 ms | 10.8 / 11.5 / 11.8 ms | 709 / 705 / 724% |
| 930 | Real-time | 0.13 / **0.74** / 0.20% | 22.7 / 23.1 / 22.7 ms | 5.0 / 5.8 / 5.5 ms | 665 / 677 / 659% |
| | Standard | 0.07 / 0.07 / 0.07% | 22.8 / 22.6 / 22.7 ms | 12.0 / 11.0 / 11.8 ms | 723 / 732 / 724% |
| 960 | Real-time | **1.28** / 0.13 / **0.67**% | **38.6** / 22.8 / 23.5 ms | 5.0 / 4.8 / 4.8 ms | 692 / 678 / 675% |
| | Standard | 0.07 / 0.07 / 0.07% | 22.9 / 23.1 / 23.0 ms | 11.3 / 11.8 / 16.0 ms | 737 / 764 / 761% |

Real-time sends sooner, so it is kept while its frames are on time: in every
run at 900. At 930 one run began to slip, and at 960 only 3 of 9 runs on 0.7
had a frame interval p99 within 30 ms (up to 7% of frames late; 0.6's main:
4 of 6).

The cores' part was checked on ender by adding 0.21 ms of work to each
universe, close to what the same show would be on 4 cores: 448 universes held
50 frames/s, 512 gave 46. It was not measured on a 4-core Mac. The limit
counts every universe as full, so a light show past it uses Standard too,
with later sends.

Linux has no such limit: SCHED_FIFO ranks the timer above the universe
threads, so they can't take its core. That is by design, not measured at
these sizes (the Pi 5 stops at about 134 universes; the Linux build host
can't grant SCHED_FIFO).

**Before and after**, ender, the same day, as shipped (no override), 40 s a
run after 10 s of warm-up, three runs each. Before is `next` at fd9d55082.
The 1,024 and 512 runs after were made with the limit at 968, which runs both
sizes the same way:

| Universes | Build | Threads | Frames/s | Late | Frame interval p99 | Send p99.9 | CPU |
|---|---|---|---|---|---|---|---|
| 1,024 | before | Real-time | 35.1 / 35.0 / 35.4 | 35.3 / 35.5 / 35.1% | 43.6 / 43.6 / 43.7 ms | 7.8 / 4.5 / 6.0 ms | 546 / 539 / 539% |
| | after | Standard | **49.9 / 49.9 / 49.9** | **0.07 / 0.07 / 0.07%** | **23.1 / 23.1 / 23.0 ms** | 15.0 / 14.0 / 16.5 ms | 805 / 825 / 821% |
| 960 | before | Real-time | 48.5 / 49.2 / 48.4 | 3.0 / 1.6 / 3.2% | 39.6 / 39.1 / 39.9 ms | 5.8 / 4.8 / 6.0 ms | 680 / 680 / 676% |
| | after | Standard | **49.9 / 49.9 / 49.9** | **0.07 / 0.07 / 0.07%** | **22.9 / 23.1 / 23.1 ms** | 11.3 / 11.5 / 12.5 ms | 730 / 763 / 733% |
| 930 | after | Standard | 49.9 / 49.9 / 49.9 | 0.07 / 0.07 / 0.07% | 22.7 / 22.7 / 22.7 ms | 11.0 / 11.3 / 11.0 ms | 727 / 726 / 752% |
| 900 | after | Real-time | 49.9 / 49.9 / 49.9 | 0.20 / 0.13 / 0.07% | 23.1 / 22.9 / 22.8 ms | 6.5 / 5.0 / 4.8 ms | 652 / 654 / 643% |
| 512 | before | Real-time | 50.0 / 50.0 / 49.9 | 0.07 / 0.07 / 0.07% | 21.8 / 22.1 / 21.9 ms | 4.8 / 4.8 / 4.5 ms | 359 / 363 / 352% |
| | after | Real-time | 50.0 / 50.0 / 49.9 | 0.07 / 0.07 / 0.07% | 22.1 / 21.9 / 22.1 ms | 4.5 / 4.5 / 4.3 ms | 353 / 354 / 347% |

## RGB matrix maps ahead

An RGB matrix running a script (Plasma, Fire, ...) gets a new map from
the script at each step. Scripts run on the one script thread, and the
tick used to wait there for the map: Plasma over the show's 6,156 pixels
took about 16 ms, five times a second. Since 0.5.3 the next step's map is
asked for as a step begins and made on the script thread while the frames
go on (`RGBMatrix::mapsAhead()`; `QLC_MAPS_AHEAD=0` for the old way). A
map not ready at its step leaves the last one out until it is, counted as
a late map; a script slower than its steps sends the newest map it has
made, even one for an older step, so the effect keeps moving at the
script's own pace (`RGBMatrix_Test::aScriptSlowerThanItsStepsStillMoves`).
A run's first map is asked for the same way and waited for a little: all
the matrices starting in a frame wait at most 3 ms together, so a matrix
taking over a chase step with no fade does not go out dark for a frame; a
first map slower than that (a busy script thread) goes out the frame it is
ready. On time, the output is the same frame for frame
(`RGBMatrix_Test::mapsAheadSendTheSameFrames`). Starting a matrix never
waits for the script thread: what the timer asks of a script (how many
colours it takes) is what the script last said, kept on the script
(`RGBMatrix_Test::aStartingMatrixNeverWaitsForTheScripts`). A tick by
hand and a matrix without a script make the map at the step as before. A
matrix (or its script) is never deleted while a job for it may run: every
queued map job is counted and waited for, and a script's queued colour
updates run before it goes
(`RGBMatrix_Test::aMatrixDeletedMidMapWaitsForIt`,
`::aColourChangeRunsBeforeItsScriptGoes`).

What still waits on the script thread, with its worst case: the script
thread runs one job at a time, so a blocking call queues behind whatever
map jobs are in flight -- one per running scripted matrix, ~16 ms each for
Plasma over the show's 6,156 pixels (measured above), 0 ms with none
running. The tick no longer makes such calls in a frame of the running
timer (a matrix's properties at its start are queued too); the editors
(setAlgorithm, setProperty, a preview) do, from the UI thread, holding the
matrix's lock, so a tick that reaches that matrix during the edit waits as
long. Edits are not made during a show's Operate as a rule. A map asked for
before an edit (a colour, a property, the algorithm) is dropped when it
comes back and asked for again; for a script that keeps state between
maps (Snowball, Fireworks) that edit skips one step of it.

`ui/test/showscale` on newaudio (M4 Pro), on / off / on / off, Release:

| Maps ahead | Tick p50 | p95 | max | p95 CPU | Late frames | Late maps |
|---|---|---|---|---|---|---|
| on | 0.01 ms | **1.71 ms** | 2.72 ms | 1.71 ms | 0 | 0 |
| off | 0.01 ms | 17.50 ms | 17.75 ms | 1.86 ms | 0 | -- |
| on | 0.01 ms | **1.76 ms** | 2.77 ms | 1.76 ms | 0 | 0 |
| off | 0.01 ms | 17.57 ms | 17.75 ms | 1.95 ms | 0 | -- |

On evoms (M5, 4 performance cores), the same order: p95 1.47 / 15.78 /
1.49 / 15.32 ms, max 2.40 / 16.51 / 2.45 / 15.52 ms, nothing late.

showscale's budget is now the guardrail's, the p95 under half the period.
What is left of a matrix step is its own CPU, writing the map to the
faders (`updateMapChannels`): ~2 ms in showscale, but 7-11 ms in the A/B's
rig above, not explained yet. A worker pool for matrices was not built:
the rig has one matrix, so there is nothing to spread; caching each head's
channels per run is the next candidate.

## Show time follows the clock

Every fade, hold and effect advances one tick (20 ms at 50 Hz) per frame.
The timer used to run one catch-up frame after a late one and start its
schedule again from there, so the frames a stall missed were lost and a
fade with a 100 ms stall in it ended ~80 ms late. Now the frames it missed
follow at once, back to back, so the count of frames keeps to the clock
(`MasterTimer::catchesUp()`), but only while the tick leaves headroom
(the last tick under 0.75 of the period: a tick at 0.95 never makes the
real-time timer run frames back to back), at most 10 frames a second, and
not past half a second late (a computer that slept); otherwise it starts
again from now and the time is lost, as before
(`MasterTimer_Test::theTimerCatchesUpOnlyWhatItCan`).
`MasterTimer_Test::aLateTickDoesNotStretchAFade`: a 600 ms fade with a
100 ms stall a third of the way in ends within a frame of its time.

## Tuning your computer

**Settings ▸ Performance** checks the computer a show runs on for what
steadies the DMX timer (real-time scheduling, CPU governor, Wi-Fi power
saving, Low Power Mode, the Windows power plan) and gives the command or
steps for each; the app holds full speed itself during Operate (no App
Nap / EcoQoS). The user guide is
[docs/features/system-tuning.md](features/system-tuning.md).

## Keeping it fast

The envelope above is a promise to anyone sizing a rig, so a measurable
slowdown is treated as a bug, the same as a failing test. Three things
hold the engine to it.

### The performance guard: `make perf`

**When it runs:** nightly (`tools/perf/nightly.sh` at 03:15 on ender, only
when `main` moved since the last measured night, after any gate on the
machine and never beside one), and once per release, on a quiet machine, as a step of
cutting it ([RELEASE.md](dev/RELEASE.md)); not on every change. A
regression it finds is bisected across the release's merges (each merge
a gated commit on `main`) and fixed before the release ships. Between
releases the gate's `hotpath_test` catches gross slowdowns on every
change.

`make perf` (`tools/perf/guard.py`) builds the engine Release in
`build-perf/`, runs it under the same harness and loads as the sweeps
above, and compares the numbers with this machine's own baseline. It takes
about 9 minutes on an idle machine (the first build longer: it builds the
UI library for the drawing point), runs offscreen with no I/O plugins, and
between 08:00 and 22:00 runs at the lowest priority (nice 19).

| Point | Load | Why |
|---|---|---|
| `a1p-u0008` … `a1p-u0256` | the realistic mixed load at 8, 32, 128 and 256 universes | the envelope's own curve, from a small show to past a Pi 5's limit |
| `cp-chasers-n0064` | 64 chasers with per-step timing, 32 universes | chaser stepping and fades |
| `c-matrix-n0064` | 64 scripted RGB matrices, 32 universes | the most expensive function per instance |
| `c-efx-n0256` | 256 EFX, 32 universes | EFX maths |
| `hotpath` | `HotPath_Test::cpuPerOperation`: one universe frame, a fader writing 510 channels, an engine frame with a 170-fixture look, a script's map for 16 × 16 heads, a frame of 512 input values | CPU nanoseconds per operation, this thread only |
| `rig-mixed-u0032` | the realistic mixed load on [the mixed rig](#the-mixed-rig), 32 universes: a group look per position, per 4 universes a chaser, a matrix over a stage group and a pan/tilt EFX, a cue list of group looks per 8 | a real rig: movers, LED pars, pixels, dimmers, the power cap |
| `rig-efx-pantilt-n0256` | 256 pan/tilt EFX on the rig's 128 moving heads, 32 universes | 16-bit position maths, fine channels written |
| `rig-matrix-stage-n0064` | 64 scripted matrices over the stage groups (pixel rows, 120 × 8 pixel grids and par grids with the gaps between fixtures) | matrices on groups laid out across a stage, not dense grids |
| `hotpath-rig` | `HotPath_Test::cpuPerRigOperation`, on the 32-universe rig: an engine frame with 32 group looks (256 pars held to their cap), pan/tilt EFX on 64 movers, a matrix over a 120 × 8 stage grid, the power estimate of 960 fixtures, a capped universe frame, and a 200-cue tracking Show Tree: GO under load, working out what the last cue plays, an edit | CPU nanoseconds per operation (the matrix: the process's, its script runs on its own thread) |
| `gui` | `RenderPerf_Test::cpuPerFrame` (`ui/test/renderperf`), 240 fixtures of the rig, offscreen: a frame of the 3D/rig view angled with beams and in plan, a frame of the Lighting Studio's 2D plot, every fixture changed; an idle live tick; and a running show (values changing every 40 ms, Live on) as CPU per second | what drawing the rig costs (the process's CPU: the 3D view renders on a thread pool) |
| `web` | `WebAccess_Test::cpuPerBroadcast`: one change sent to 50 WebSocket clients on loopback | a crew's phones on the web page |

Each point runs 40 s after 10 s of warm-up and records the tick p50 and
p99, the timer thread's CPU per tick, the frame interval p99, the
process's CPU and its peak RSS; across the `a1p` points, the RSS per
universe. Every metric is "lower is better".

**Baselines are per machine.** A run is only compared with the same
machine: `docs/perf-data/baseline-<host class>.csv`, where the host class
names the hardware (from `--host-class`, `$QLC_PERF_HOST`, the first line
of `~/.config/qlcconsole/perf-host`, or else derived from the CPU model
and core count, such as `macos-apple-m4-max-10p4e`), never a hostname. A
machine with no baseline records one. The committed baselines:

| Host class | Machine | Recorded | Tick p99 at 8 / 32 / 128 / 256 universes | One engine frame with a 170-fixture look |
|---|---|---|---|---|
| `macos-apple-m4-max-10p4e` | Apple M4 Max, 10 performance + 4 efficiency cores, macOS 27, Qt 6.11.1 | 29 Oct 2026, with the owner's copy of the app also running (46% of the CPU busy) | 1.0 / 2.0 / 5.4 / 5.9 ms | 11.2 µs |
| `linux-intel-core-i7-9750h-8t` | the i7-9750H Linux container above, Qt 6.8.2 | 29 Oct 2026, idle | 1.0 / 1.9 / 4.9 / 8.5 ms | 33.9 µs |

**Tolerances come from measured noise.** Recording runs every point three
times, keeps the median and sets each metric's tolerance to the larger of
its floor and twice the spread it saw between the runs. A metric fails
only when it is worse than the baseline by more than its tolerance *and*
by more than an absolute floor (0.05 ms for tick p50 and CPU per tick,
0.5 ms for tick p99, 2 ms for the frame interval, 5% of a core, 8 MB of
RSS), and a point with a failing metric is run again: only a slowdown seen
twice fails. The noise measured when the baselines were recorded:

| Metric | Spread between runs, M4 Max: typical (worst) | i7: typical (worst) | Floor of the tolerance |
|---|---|---|---|
| Tick p50 | 6% (12%) | 2% (17%) | 15% and 0.05 ms |
| Tick p99 | 5% (7%) | 6% (9%) | 25% and 0.5 ms |
| CPU per tick | 6% (12%) | 4% (6%) | 15% and 0.05 ms |
| Frame interval p99 | 1% (3%) | 1% (1%) | 8% and 2 ms |
| Process CPU | 4% (9%) | 1% (3%) | 15% and 5% of a core |
| Peak RSS | 0.2% (1.4%) | 0.3% (0.4%) | 10% and 8 MB |
| CPU per operation (hotpath) | 5% (11%) | 3% (35%) | 15% |

The worst cases set their own tolerances: the i7's script map comes out
at one of two speeds from one run of the program to the next (7.4 or
10.9 µs), so its tolerance is 69%; everything else stays within 15 to 35%.
A check right after each recording passed with every metric within 10%.
An injected slowdown (a 2 KB read loop added to every fader's write, about
3 µs a frame per fader) failed it at once: a scene frame 28% slower, the
process's CPU two to four times higher.

The last line says it: `perf=0` within tolerance, `perf=1` a regression
(exit 1, the table marks each metric REGRESSED), exit 2 a build or run
error, exit 3 the machine was too busy to measure (others using more than
35% of the CPU; `--force` measures anyway). A check also writes
`build-perf/guard-result.txt`, which a release needs (below).

**Rebasing** is a decision, not a fix: `make perf-record` records the
machine's baseline again, and the commit that changes a baseline says why
(a slowdown taken for a feature worth it, a faster engine, new hardware).

**A fixed harness rebases what it measured.** The mixed rig used to hang
its fixtures at Z = 6000 (the plot reads Z in metres, so 6 km up) and the
`gui` point drew beams that landed on nothing; with the rig at 6 m the
frames carry real beams and cost more. Re-record that point once per
release, on a quiet machine: `make perf-record PERF_ARGS=--points=gui`
(three runs; the other rows stay as recorded).

**Adding points** leaves the rest alone: `make perf-record
PERF_ARGS=--points=gui,web` records only those points (three runs) into
the existing baseline and keeps every other row as it was recorded, with an
`# added:` line in its header. A check measures points that are not in the
baseline yet (another machine's, say) and lists them without judging them.
`QLC_PERF_ONLY=<prefix>` runs only the matching operations of
`cpuPerRigOperation`, to profile one.

### The size check: the shows we run

`ui/test/showscale` (in the gate, serial) runs the whole app on a made-up
show the size and shape of ours ([STRATEGY.md](project/STRATEGY.md),
guardrail 7): 260 fixtures and 26,364 channels over 80 universes, 50 of
them holding one or two devices for cabling, mostly pixel bars
(`engine/test/common/scalerig.h`). With a Show Tree cue list fading, an RGB
matrix (Plasma) over all 6,156 pixels, an EFX on all 32 movers and three
chasers running in Operate, it holds the MasterTimer's frame at 50 Hz
(p95 and max under the 20 ms period, nothing late), every universe sent
every frame (a counting output), the UI thread's longest stall with the
Rig Overview and the Lighting Studio's plot open (their frame budgets on
the same rig are `RenderPerf_Test::theShowsWeRunDrawInBudget`, where every
Studio change is measured), memory flat over a minute of the
show, and Open/Save to budgets measured on the pool's newaudio (the
numbers are next to the asserts; Release asserts them, Debug reports them),
each scaled by how much slower the machine running it is than newaudio (a
fixed C++ and JavaScript workload, timed first). On newaudio (Release): a
frame's p95 17.4 ms wall but 1.8 ms of CPU -- the matrix's script map,
five a second, is made on the script thread while the tick waits, ~16 ms
each, the largest cost in the frame; the Rig Overview 49 ms a frame
(3.6 fps under Operate's share); Open 0.9 s; memory +95 MB in the first
seconds of the show, then flat. On val (an Intel i7 iMac, busy) everything
took four to five times as long and about one frame in ten was dropped:
the script map blocking the tick was the first thing to move off it, and
has ([RGB matrix maps ahead](#rgb-matrix-maps-ahead): p95 1.7 ms).

### Work counts in the gate

Timing can't fail the gate without flaking it, but how much work the
engine does can be counted exactly. `engine/test/hotpath` (in the gate,
under a second) asserts that:

- a static look sends its first frame and then no more, however long it runs;
- a running scene is one fader on its universe, holding exactly its
  channels, and it stays that size;
- 200 start/stop cycles of a look leave no fader behind;
- a looping chaser of looks never holds more than three faders at once;
- an RGB matrix computes its map once a step, not once a frame;
- on the mixed rig: a pan/tilt EFX on moving heads moves the fine bytes
  of pan and tilt, not only the coarse ones;
- the power estimate of the 960-fixture rig adds up: dark, every fixture
  its standby; at full, the rated draws (the pars at their cap, the
  unrated ones at their guess); grouped by type, every fixture counted;
- the power cap holds every par of all 32 universes, on what goes out,
  while the stored values stay at full;
- a GO in a 200-cue tracking Show Tree builds and deletes no function.

`ui/test/renderperf` (in the gate) counts paints: with the rig view open
(angled, beams, Live on, its own timer running) or the Lighting Studio's 2D
plot open, an idle 240-fixture show draws **no frame** in a second; a
change is drawn. That is the bug the engine benchmark could never see: an
idle show that redrew the rig 25 times a second used 3.8 cores for 19 hours.
`WebAccess_Test::fiftyClientsGetEveryChange` checks that 50 clients each
get every one of 40 changes, in order.

With `InputPatch_Test::flushFromAUniverseThreadIsOneEvent` (a frame of
input reaches the GUI thread as one call per universe, not one event per
value), these are the counts behind the fixes of the October campaign.
The CPU-per-operation slots run each operation once in the gate (no
`QLC_PERF_REPORT`), just to keep them working; only the guard measures and
judges them.

### The display

Drawing is held to a target like the DMX, and a display regression fails the
gate like an engine one. The target (2026-11-03): **on an M-series machine
with 4 performance cores, at 1280×800, Smooth, the rig view of a ~200-fixture
show playing a cue draws a frame in under 40 ms (p95, wall), with no more
than 100 ms between frames**, while the DMX tick interval p99 stays where it
is with the view closed. On the 240-fixture mixed rig, a frame of the angled
view with beams stays under 100 ms of CPU.

How the view keeps to it (`StructureStudioView::paintEvent()`):

- **A share of the performance cores.** The live rate follows the frame's
  cost: interval = 1.25 × max(wall, 2 × CPU ÷ share), where the share is
  `SystemProbe::performanceCores()` less two (Apple silicon:
  `hw.perflevel0.logicalcpu`; Linux: the CPUs the process may use, the big
  ones on big.LITTLE; Windows: the highest efficiency class). It was one
  core whatever the machine, which kept his show to 4 frames a second.
- **Operate: the show first.** The share is one core, the rate at most
  `monitor/rig/operatefps` (15), pointer frames wait for the next one, and
  the drawing pool runs at `QThread::LowPriority` with two cores left free.
- **Quick recovery.** The estimate comes down by half the gap a frame and
  goes up by at most three times a frame, so a GO's burst no longer holds
  the rate down for seconds.
- **Rays ask only what they can reach.** Each piece of scenery has a box
  per frame; a ray that misses it is not asked of it. A curtain a fixture
  moves is asked again on its own, and kept landings stand.
- **Picking reads one row.** Over a GPU frame the cursor readout draws the
  depth of the pointer's row only.

The gate's checks (`ui/test/renderperf`): the running-show share and the
Operate ceiling; recovery after a burst; pointer frames in Operate; the beam
shortcuts draw **the same pixels** as every ray thrown afresh
(`beamShortcutsDrawTheSamePicture`, which also fails a moving frame over
120 ms of CPU in a Release build); the one-row pick gives the whole frame's
depth (with a graphics card).

Measured on Dance Hysteria 0.6 (210 fixtures), 1280×800, Smooth, GPU, beams
on, offscreen: a harness that opens the show, plays its cues and times each frame.
Process CPU per frame and the interval between frames while values change:

| Machine | Case | Before (6a4fa9ed3) | After |
|---|---|---|---|
| ender, M4 Max (under load) | GO 1.1.1, the first seconds | 665 ms CPU, every 1471 ms | 30 ms, every 55 ms |
| ender | playing 1.1.2 | 107 ms, every 635 ms | 27 ms, every 134 ms |
| ender | beams off, playing | 31 ms, every 106-240 ms | 18-19 ms, every 37-40 ms |
| ender | Operate, playing | 65-370 ms, every 420-640 ms | 43-46 ms, every 99-105 ms |
| dink, M4, 4 performance cores (quiet) | playing 1.1.2 | 48 ms wall (p95 80) / 78 ms CPU, every 245 ms | 23 ms wall (p95 30) / 45 ms CPU, every 56 ms |
| dink | GO 1.1.1 | 118 / 230 ms, every 750 ms | 24 / 53 ms, every 65 ms |
| dink | the pointer moving over the playing rig | 16 / 42 ms, 60 fps | 12 / 35 ms, 55 fps |

DMX tick interval p99, the rig view open and playing: 20.1-20.4 ms before
and after, Design and Operate, on both machines (20.1-20.3 ms with the view
closed). The rest of the GUI thread's work, and what could still move off
it: [docs/design/OFFLOAD.md](design/OFFLOAD.md).

### The mixed rig

Until October 29 every point above was Generic RGB fixtures: EFX in RGB
mode, matrices on dense random grids, nothing that moves, no power model,
no drawing. `qlcstress --rig mixed` (`ShowSpec::MixedRig` in
`stresstest/engine/showbuilder.cpp`) builds a rig instead, the same on
every universe (a truss position):

| Per universe | Fixture | Channels |
|---|---|---|
| 4 moving heads | Martin ERA 300 Profile, 21-channel mode: 16-bit pan and tilt, 16-bit dimmer, CMY, pan/tilt speed, gobos, prism, zoom, focus | 84 |
| 8 LED pars | Chauvet SlimPAR Pro Q USB, 5 channels; measured (0.8 A at full) and held to a 0.6 A cap | 40 |
| 4 pixel bars | Chauvet ColorBand Pix IP, 36 channels, 12 pixels | 144 |
| 2 pixel strips | a generic 30-pixel RGB strip | 180 |
| 12 dimmers | one channel each | 12 |

30 fixtures, 132 heads, 460 channels a universe. Universe *u* hangs at
position *u* mod 8 (1.5 m apart, upstage) in the 12 m stage segment *u* ÷ 8,
with plot positions in the venue, every fixture on its universe's 20 A
circuit. The groups follow the stage: a 120-column pixel row per position
(the dark columns between bars kept), and per segment a 120 × 8 pixel grid,
a 16 × 8 par grid with the gaps between pars, and a mover group. Scenes are
group looks (levels, colours, positions, gobo, prism, zoom, shutters open),
EFX run in pan/tilt mode on the movers, matrices over the stage groups, cue
lists layer group looks. `perf_sweep.py --sweeps r` sweeps it.

First numbers, M4 Max (Release, 29 October 2026; the guard's baseline has
the medians of three runs):

| Point | Tick p50 / p99 | CPU | Compare (Generic RGB, same baseline) |
|---|---|---|---|
| `rig-mixed-u0032`: the mixed load on the rig, 32 universes | 0.10 / 1.7 ms | 10% of a core | `a1p-u0032`: 0.30 / 2.0 ms, 22% (the rig has fewer channels per universe, 460 against 510, and its looks are group looks) |
| `rig-efx-pantilt-n0256`: 256 pan/tilt EFX on 128 movers | 0.93 / 4.7 ms | 12% | `c-efx-n0256` (RGB mode, 256 EFX): 3.8 / 5.7 ms, 32% |
| `rig-matrix-stage-n0064`: 64 matrices over the stage groups | 1.0 / 8.8 ms (frame interval p99 27 ms) | 15% | `c-matrix-n0064` (dense grids): 2.2 / 5.9 ms |

| Operation (`hotpath-rig`, `gui`, `web`) | CPU |
|---|---|
| An engine frame of the rig, 32 group looks, 256 pars capped | 0.36 ms |
| Pan/tilt EFX on 64 movers, a frame | 35 µs |
| A matrix over a 120 × 8 stage grid, a step every frame (with its script thread) | 1.7 ms |
| The power estimate of 960 fixtures, with the rows by type | 0.64 ms |
| A universe frame with 8 pars held to their cap | 0.5 µs |
| Show Tree, 200 tracking cues: GO under load, a frame | 0.36 ms |
| Show Tree: what the last cue plays (tracking resolved) | 0.45 ms |
| Show Tree: an edit (one look on one cue: re-bake and undo step) | 109 ms |
| The 3D rig view, angled with beams, 240 fixtures, a frame | 62 ms |
| The 3D rig view in plan, a frame | 2.4 ms |
| The Lighting Studio 2D plot, every fixture changed, a frame | 15 ms |
| The rig view's idle live tick (nothing changed: nothing drawn) | 1.6 µs |
| One change sent to 50 web clients | 23 µs |

The new points were recorded with other work on the machine (gates of
other branches; 21% of the CPU busy at the start, more later), so their
tolerances are wide (the realtime rig points' tick p99 up to 6×); record
them again on a quiet night (`make perf-record
PERF_ARGS=--points=rig-mixed-u0032,rig-efx-pantilt-n0256,rig-matrix-stage-n0064,hotpath-rig,gui,web`).
The Linux i7 has no rows for them yet.

Found and fixed on the way:

- **The power estimate** (the status bar's, every half second in Design
  mode while levels change) took 3.0 ms for the 960-fixture rig, almost
  all of it a regular expression run on every fixture's empty bulb name
  (`QLCPhysical::powerConsumption()`): now 0.93 ms. And it held the
  universes -- the engine timer's write lock -- for the whole estimate; it
  now holds them only to copy the values.
- **`FixtureGroup::fixtureList()`** was quadratic in the heads (a list
  search per head); a stage-wide pixel group has 864. A Show Tree edit on
  200 cues went from 184 to 155 ms (same run, back to back).

Found, not fixed (queued, too big for this pass):

- **A Show Tree edit re-plans every cue.** On 200 tracking cues over the
  stage groups an edit (a look on one cue) costs 110 to 155 ms of CPU, nearly all
  in `ShowTreeController::planCue()` over all 200 cues on every bake. An
  incremental bake (only the cues whose resolved state changed) is the fix.
- **The 3D rig view with beams costs 62 ms of CPU a frame** for 240
  fixtures (the process's, over its render threads; in plan 2.2 ms). Idle
  it draws nothing now, but with Live on during a running show it draws up
  to 25 times a second: about 1.5 cores for this rig, more for a bigger
  one. A frame budget (fewer frames or a lower supersample while values
  change fast) would bound it.

### The nightly run and the trend

`tools/perf/nightly.sh` moves a clone of the repository to origin/main,
builds it and runs the guard, appending to a history on that machine. It
is not installed anywhere by default. To install it on a machine with a
committed baseline:

```sh
git clone https://github.com/sandinak/qlcconsole.git ~/git/perf-nightly/qlcconsole
# Linux: crontab -e, then
15 3 * * * $HOME/git/perf-nightly/qlcconsole/tools/perf/nightly.sh >/dev/null 2>&1
```

On a Mac, a LaunchAgent in `~/Library/LaunchAgents/org.qlcconsole.perf-nightly.plist`
with `ProgramArguments` `/bin/sh` and the script's path and
`StartCalendarInterval` `Hour` 3, `Minute` 15, loaded with
`launchctl bootstrap gui/$(id -u) <the plist>`. It takes the machine's
gate lock (`~/gates/.gatelock`, as a pool gate does) before it builds, so it
waits while a gate or a Linux leg runs there, and none starts until it is
done. It skips the night after 4 hours without the lock (`PERF_LOCK_WAIT`
seconds), or when a soak or a sweep is running.

Each night leaves `~/git/perf-nightly/latest.txt`, whose first line is
`perf=N host=<class> rev=<sha> date=<when>`, the run's folder under
`runs/` (the last 30 are kept), and a row per metric in
`~/git/perf-nightly/trend.csv`:

| Column | |
|---|---|
| `date` | when the run started, `YYYY-MM-DDTHH:MM`, local time |
| `rev` | the commit measured |
| `host_class` | the machine's host class |
| `qt` | the Qt version it was built with |
| `point`, `metric` | as in the baseline |
| `value` | this run's number |
| `baseline` | the baseline's number it was judged against |
| `verdict` | `ok`, `regressed`, `improved` or `missing` |

The history stays on the machine; at a release, its rows are copied into
[`perf-data/trend.csv`](perf-data/trend.csv) and `tools/perf/plot.py`
draws them (`--trend` on any guard run appends the same rows):

The chart starts with the first check on each baselined machine; the
nightly history fills it in.

![The median guard metric as a percentage of each machine's baseline, per run](images/perf/trend.svg)

### Releases, and when the envelope moves

A release needs a passing guard on its own commit: `make beta` and
`make release` refuse to publish without `perf=0` for HEAD in
`build-perf/guard-result.txt` ([RELEASE.md](dev/RELEASE.md), step 0).

The guard watches a few fixed points; this page's envelope is the whole
sweep. Rerun the sweeps (`perf_sweep.py --sweeps a1p,c`, above) on the
three computers and update the tables and charts when:

- a release changes the engine's hot path (MasterTimer, Universe, the
  faders, a function's write, plugin input or output, the Show Tree's
  runtime);
- the guard reports a point faster or slower than its tolerance and the
  change is kept (the baseline is rebased in the same commit);
- the Qt version a release is built with changes.


## Performance over time

Every guard run adds to a history, so the page gains data points as tests
run, not only when someone rebases a baseline. The charts below plot one
metric over the runs in date order, a line per machine class; lower is
better. A **red** point is a metric past its tolerance in that run, a
**hollow** point is a short hand run (an A/B or a bisect, not judged), a
**dashed vertical line** is a baseline re-recorded, a **dotted** one is a
change worth knowing. Hover a point for its commit, machine, baseline and
verdict.

![Mixed rig: timer tick, median, over runs](perf-data/images/trend-rig-tick-p50.svg)

![Mixed rig: CPU over runs](perf-data/images/trend-rig-cpu.svg)

![64 RGB matrices: timer tick, median, over runs](perf-data/images/trend-c-matrix-tick.svg)

![64 chasers: timer tick, median, over runs](perf-data/images/trend-cp-chasers-tick.svg)

Memory per universe shows the 2026-10-31 regression and its fix: the
effect-fade merge grew `FadeChannel` from 96 to 104 bytes, a 128-universe
show held about 15 MB more, and the next day's run (red) found it; the
floats went into existing padding and the size is back to 96 (a
`static_assert` guards it).

![Memory per universe over runs, with the FadeChannel regression and its fix marked](perf-data/images/trend-a1p-rss-per-universe.svg)

![Hot path: a scene frame, over runs](perf-data/images/trend-hotpath-scene-frame.svg)

![Hot path: a fader write, over runs](perf-data/images/trend-hotpath-fader-write.svg)

![Hot path: a universe frame, over runs](perf-data/images/trend-hotpath-universe-frame.svg)

### How a point gets added

- `tools/perf/guard.py` appends the run to
  [`perf-data/history.csv`](perf-data/history.csv): `make perf` as kind
  `perf`, `make perf-record` as `record`, and `nightly.sh` as `nightly`
  (into its own `~/git/perf-nightly/history.csv`). Appending never fails a
  run: a write that goes wrong only warns. `--no-history` skips it,
  `--history FILE` writes elsewhere.
- The file is in a long format, one row per metric per run, so a new
  metric or scenario needs no new column:
  `date,sha,host,machine,qt,kind,scenario,metric,value,baseline,verdict`.
  `date` is UTC; `host` is the host class the baselines use; `scenario`
  is a guard point (`all` carries the run's own verdict, metric `perf`,
  value 0 or 1); `verdict` is `ok`, `improved`, `regressed`, `missing`,
  `record`, or empty for a run that was not judged. The metrics kept are
  `tick_p50_ms`, `tick_p99_ms`, `tick_cpu_ms`, `cpu_pct`, `rss_mb`,
  `rss_mb_per_universe` and every hot-path `*_ns`.
- **Getting rows into the repository** (decided, can change): a guard run
  in a checkout only changes the working tree, and the nightly runs in a
  detached clone that is reset every night, so a step does it:
  `make perf-history-commit` merges the nightly's file
  (`PERF_HISTORY_FROM=FILE`, default `~/git/perf-nightly/history.csv`)
  into `docs/perf-data/history.csv` and commits that one file. It never
  pushes; the release flow runs it (RELEASE.md, step 0) and the merge
  train or the lead pushes the commit.
- `python3 -I tools/perf/plot.py trends` redraws the charts into
  `docs/perf-data/images/trend-*.svg`. Changes worth a mark go in
  [`perf-data/annotations.csv`](perf-data/annotations.csv)
  (`date,sha,text,charts`).
- The first rows were filled in from what already existed: the two
  baselines (and the points added to the M4 Max one), the first guard
  check on each, and the 2026-11-01 runs including the RSS bisect. A
  bisect row's date is when its file was last written. Numbers are as the
  guard measured them; nothing was estimated.

## Method

1. **Engine sweeps.** `stresstest/perf_sweep.py` drives `qlcstress engine
   --mode realtime`: the real MasterTimer at 50 Hz with its universe
   threads, 40 s per step with the first 10 s excluded. Per tick, on the
   timer thread: compute time (wall and CPU), the interval between output
   frames, the number of running functions. Every second: process CPU
   (getrusage), RSS and the universe threads' backlog. A step is **broken**
   when the tick p99 is over 20 ms or the universe threads are a frame
   behind in 5% or more of samples; it has **jitter** when the frame
   interval p99 is over 30 ms.
2. **Finding the edges** (since November 2026, `perf_sweep.py --refine`).
   The doubling ladder (1, 8, 16, 32, 64, 80, 128, 192, 256 … universes;
   8, 16 … 4096 functions) only brackets a limit between its last pass
   and first fail, up to 2× apart. After the ladder, each edge (where
   jitter starts, where it breaks) is bisected between them until the
   bracket is within 5% of its count or one unit. Every count the edge
   rests on is decided by **two runs out of three** (the third only when
   the first two disagree), so the edge is where a run fails as often as
   not. Counts that passed some runs and failed others are **mixed**: they
   show how wide the noisy band around the edge is. A limit is reported as
   the middle of the bracket ± half its width, with the band beside it.
   Near a noisy edge the band is wider than the 5% bracket: the machine
   itself is not more repeatable than that, and the page says so.
3. **Jitter, split by cause.** On every tick the harness also works out
   when the tick was due, following the timer's own loop (deadlines a
   period apart; after a tick that ends past the next deadline, a
   catch-up tick at once, then a full period after its end). **Wake-up
   lateness** is how long after that the tick started: the timer thread
   waiting for a CPU. **Stall** is the tick's wall time minus its CPU
   time: inside the tick, the thread was runnable but not running. A
   **late frame** (more than 30 ms after the previous one) counts as
   **scheduling** when wake-up lateness plus stall make up at least half
   of its delay, else as **load** (the tick's own work ran long). Every
   run also records the timer's scheduling class (SCHED_OTHER or
   SCHED_FIFO), Qt, the OS and the source's SHA.
4. **Art-Net on the wire.** `stresstest/wire/wire_sweep.py`: qlcstress
   sends to 127.0.0.1, the loopback is captured (Linux: AF_PACKET in a
   network namespace; macOS: tcpdump on lo0), and each universe is checked
   for frame rate, interval p99 and maximum, late frames and ArtDMX
   sequence gaps.
5. **The full app under input load.** `stresstest/wire/io_load.py`, as in
   [the table above](#art-net-osc-and-web-under-input-load).
6. **Long runs.** `stresstest/soak24/run_soak.py`: the real show, then the
   scaled show, sampled every 30 s.
7. **Leaks.** `stresstest/m2leak` under ASan, LSan and UBSan, over 1, 10
   and 40 cycles; bytes per cycle are the slope between them
   (`m2leak/lsan_parse.py`).
8. **SCHED_FIFO A/B.** `stresstest/rt_ab.sh` (October); since November the
   whole a1p sweep with its edges, at each priority:
   `perf_sweep.py --refine --wrap "sudo -n prlimit --rtprio=95:95 setpriv ..."`.

### Hardware and versions

| Computer | CPU | Memory | OS | Qt | Build |
|---|---|---|---|---|---|
| Raspberry Pi 5 | Cortex-A76, 4 cores at 2.4 GHz (ondemand governor, about 55 °C, not throttled) | 8 GB | Debian 13 (November: kernel 6.18.50+rpt) | 6.8.2 (Debian) | Release, GCC 14.2, from a `git archive` of RC8 (November: of `ddb33495f`) |
| Intel i7-9750H (Linux container) | i7-9750H, 6 cores / 12 threads; an LXC container with 8 vCPU | 16 GB | Debian 13 in LXC on Proxmox | 6.8.2 (Debian) | Release, GCC 14.2, from a `git archive` of RC8 |
| Apple M4 Mac | Apple M4, 4 performance + 6 efficiency cores | 32 GB | macOS 26.7 | 6.9.3 (bundled) | the RC8 DMG: qlcstress linked against the DMG's own engine library and Qt |

### How to reproduce

The harness is in [`stresstest/`](../stresstest/README.md). Build the app
(Release), then qlcstress against its engine library:

```sh
cmake -S stresstest/engine -B stress-build -DCMAKE_BUILD_TYPE=Release \
      -DQLC_BUILD=$PWD/build-rel -DCMAKE_PREFIX_PATH=<your Qt>/lib/cmake
cmake --build stress-build

# The scaling sweep (a1p) and the per-function sweeps; hours per host.
# --only-first 2 --seconds 6 --warmup 2 is a one-minute smoke test.
QT_QPA_PLATFORM=offscreen python3 stresstest/perf_sweep.py \
    --qlcstress stress-build/qlcstress --resources resources \
    --out perf/sweep --sweeps a1p,bp,cp,c,a2

# The same with every edge bisected to ~5% (three runs at each end of the
# bracket); --estimate prints the runs and hours first. --quiet-cmd waits
# for (and redoes runs that overlapped) other work on the host.
QT_QPA_PLATFORM=offscreen python3 stresstest/perf_sweep.py \
    --qlcstress stress-build/qlcstress --resources resources \
    --out perf/precise --sweeps a1p,c,cp,a2 --refine --rev "$(git rev-parse --short HEAD)"
python3 -I tools/perf/extract.py precise pi normal perf/precise  # -> perf-data/edges.csv, jitter.csv

# The mixed rig: universes, pan/tilt EFX, matrices over stage groups
QT_QPA_PLATFORM=offscreen python3 stresstest/perf_sweep.py \
    --qlcstress stress-build/qlcstress --resources resources \
    --out perf/rig --sweeps r

# Art-Net on the wire (Linux: inside a loopback-only namespace)
sh stresstest/wire/run_netns.sh $HOME python3 stresstest/wire/wire_sweep.py \
    --qlcstress stress-build/qlcstress --resources resources \
    --plugins <folder with only the Art-Net plugin> --out perf/wire \
    --capture linux --universes 8,32,64,128

# The long run: the real show, then the scaled one
python3 stresstest/soak24/run_soak.py --show show.qlcc \
    --scaled-show show-STRESS.qlcc --phases real,scaled --hours 4 --out perf/soak
```

`stresstest/chain_linux.sh` and `stresstest/chain_mac.sh` run the whole
set on one host in order, with the paths the campaign used. The campaign's
`analyze.py` turns the result folders into tables; then

```sh
python3 -I tools/perf/extract.py <campaign folder>   # -> docs/perf-data/*.csv
python3 -I tools/perf/plot.py                        # -> docs/images/perf/*.svg
```

rebuild this page's data and charts. `make perf` ([Keeping it
fast](#keeping-it-fast)) is the short check against a baseline. The charts are deterministic: the
same data gives byte-identical SVGs.

## Caveats

- **The loads are synthetic.** They run every function at once with
  full-universe looks; real shows are much lighter (compare the long runs).
- **Tick time covers the MasterTimer thread only.** The universe output
  threads, the GUI and the plugins are measured through CPU, the frame
  interval and the backlog, not the tick.
- **The Linux machine is a container** (LXC on Proxmox, 8 of 12 threads)
  that could not grant SCHED_FIFO; bare metal with real-time priority
  should do at least as well.
- **The M4 has performance and efficiency cores**, which makes its curves
  less smooth than the others.
- **The long runs are 4 to 12 hours**, not 24: a slow leak under about
  1 MB an hour, or a once-a-day event, would not show.
- Art-Net was measured on loopback. A real network, switch and nodes add
  their own limits.
- The Linux and Pi 5 builds report "build 0" in their version string (built
  from a `git archive`, without the git history the build number comes
  from).
- Steps above 1024 universes (past the engine's maximum) are left out.
- **The November runs** were at nice 19 (working-hours rule for the
  shared hosts). On the Pi 5 a system daemon, `olad`, kept about one of
  its four cores busy throughout; it was left running. The Pi 5 limits
  are those of a Pi with one busy background process, and the normal-
  priority column feels it more than the real-time one. The i7 container
  is also a gate host: its runs wait for gates to finish, and a run that
  overlapped one is discarded and run again (`--quiet-cmd`).
- **A bisected limit is only as repeatable as the machine.** The noisy
  band beside each limit is where single runs disagreed; the ± is the
  bracket the majority of runs held to, not a confidence interval.
