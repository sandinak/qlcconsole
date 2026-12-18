---
slug: performance
title: Performance
menu_order: 8
parent: features
toc: yes
---
QLC+ 4 has a lean, steady engine: it sends a DMX frame to every universe 50
times a second, and it has done that reliably on small computers for years.
qlcconsole keeps that engine and measures it all the time, on real shows and
on loads far heavier than a real show. This page says which computer to run
a show on, how to set it up for steady output, and how we keep the app fast
from one release to the next.

## The short answer

- **Best:** a Mac with Apple silicon (any M-series chip), plugged in, on
  wired Ethernet. It is the platform qlcconsole is built and tested on
  first, and the one our own shows run on.
- **Very good:** Linux on a PC, once the DMX timer is allowed real-time
  priority (one command, shown in the app).
- **Good, measured less:** Windows 10 or 11, 64-bit. It is built and its tests
  run with every change, but it is not yet measured on a show computer.
- **For a small fixed rig:** a Raspberry Pi 5, up to about 100 universes.

A real show is light work for any of these. A 240-fixture dance show takes a
quarter of one processor core or less on a Mac or a Linux PC, and about half
a core on a Pi 5. What separates them is how much headroom is left, and how
smoothly the 3D Rig Overview draws next to the show.

## Which computer, and how far it goes

<div class="qc-conn" markdown="1">
<section markdown="1">
#### Mac, Apple silicon

**macOS 12 or later**, the signed and notarized app

**Measured:** smooth to **768 universes** on an M4 at a load much heavier
than a real show. A 4-hour playback of a real show on an M5 MacBook Air:
722,000 frames, none late, memory flat.

**Set up for you:** the DMX timer gets the same real-time priority audio
apps use, and the app holds full speed during Operate. Nothing to install.
</section>
<section markdown="1">
#### Linux PC

**x86_64**, the AppImage

**Measured:** smooth to **256 universes** on an Intel i7-9750H, running in a
container with no real-time priority at all; bare metal does at least as well.

**One step:** let the timer run at real-time priority. The app shows the
commands (an `rtprio` limit for your user) and lets you copy them.
</section>
<section markdown="1">
#### Windows

**Windows 10 or 11, 64-bit**, the installer

**Built and its tests run** with every change. The real-time timer (Windows'
Multimedia Class Scheduler) and full speed during Operate are built in, but
not yet measured on a show computer.

**One step:** set the power plan to **High performance** and the power mode
to **Best performance**.
</section>
<section markdown="1">
#### Raspberry Pi 5

**64-bit Debian**, built on the Pi

**Measured:** smooth to about **100 universes**, or about **130** once the
timer has real-time priority.

**Best for:** a fixed rig that runs the same show every day. Use the
official power supply and a fan or heatsink.
</section>
</div>

## What we'd buy for a show

- **A Mac with Apple silicon and 16 GB of memory.** A base M4 or newer has
  plenty of headroom for the engine and the Rig Overview together; 24 GB
  gives margin for a long run with other apps open.
- **A MacBook Pro over an Air for very long shows,** because its fan keeps
  it from slowing down when it gets warm. An Air does run a show: our own
  show Mac for February 2027 is an M5 MacBook Air with 16 GB.
- **An Intel Mac or an older PC still runs the DMX fine.** The 3D Rig
  Overview is drawn on the processor, and on an Intel chip it is about four
  times slower than on Apple silicon. On those computers keep the Rig
  Overview closed during the show, or use its plan view with Live off.

## How big a rig

The figures above come from a deliberately heavy test load: every universe
full of RGB fixtures, with a chaser, an RGB matrix and an effect for every
four universes and a cue list crossfading for every eight, all at once.
Size a rig by **the smaller of two limits**: what the computer can compute
in time, and what the network can carry.

| Computer | Computes smoothly | Art-Net out, every channel changing at 50 fps |
|---|---|---|
| Apple M4 Mac | 768 universes | 128 universes |
| Intel i7 Linux PC | 256 universes | 64 universes |
| Raspberry Pi 5 | about 100 (130 with real-time priority) | 32 universes |

Static looks cost almost nothing to compute; a rig full of fast effects
costs the most.

## Set up the computer

**Settings ▸ Performance** checks the computer the show runs on and says
what to change, one line each: **OK**, **Can improve** (with the reason and
the command or steps, and a **Copy** button), **Not available** or **Worth
knowing**. Items marked **●** matter most, and the footer says so during
Operate. The app never changes a system setting that needs an administrator
and never asks for a password; those are yours to make, with the command
shown.

**On every computer**

- Plug it in. A laptop on battery slows itself down.
- Send DMX over **wired Ethernet**, not Wi-Fi.
- Pause backups and file sync (Time Machine, iCloud, Dropbox, OneDrive and
  the like) until after the show, and let system updates finish beforehand.
- Close what the show doesn't need.
- Restart a computer that has been up for days before a show, so it starts
  with its memory free.
- Leave **Run at full speed** and **Keep the display awake** on. They apply
  only during Operate.

**Mac:** Low Power Mode set to **Never** (or **Only on Battery**, and keep
it plugged in). If every Art-Net or sACN output fails, turn qlcconsole on in
System Settings ▸ Privacy & Security ▸ Local Network.

**Windows:** the **High performance** power plan, the **Best performance**
power mode, and the Multimedia Class Scheduler service running (it is by
default).

**Linux and Raspberry Pi:** give your user a real-time limit, as the app
shows; it is what steadies the frames. On a Pi 5 at 128 universes, the
real-time timer with the `performance` CPU governor cut the late frames from
40–60 a run to 1–4 (the governor alone changed nothing). A real-time kernel and
overclocking are not needed.

**The Rig Overview** draws on the same computer that sends the DMX. During
a show, 15 to 30 frames a second and a supersample of 1 or 2 are plenty
(both in its settings).

The full list, item by item, is in the user guide:
[Tuning your computer for steady DMX](../../../docs/features/system-tuning.md).

## How to tell it is working

- **The footer warns during Operate** when an item marked ● is off: the
  laptop came unplugged, the computer is running hot, a backup started.
- **Measured with this show** counts the frames that actually left late in
  the last 15 seconds. 1% or more is flagged.
- **The rig view is slowing the DMX output** appears if drawing the rig
  live starts to make frames late, with what to turn down.
- **Engine Load** (right-click the footer to show it) gives how long each
  frame takes to compute. Click it to list the running functions that cost
  the most, each a click away from opening.

## How we keep it fast

A measurable slowdown is treated as a bug, the same as a failing test. The
engine is checked at four levels, from every change to the real show.

<div class="qc-conn" markdown="1">
<section markdown="1">
#### Every change

**Tests in the gate**

Hot-path timing tests (a scene frame, a fader write, a universe frame), a
paint-rate test for the 2D View and tests that hold the heaviest effects
inside their budget run with every change, on macOS and Linux.
</section>
<section markdown="1">
#### Every night

**The performance guard**

When the code changed that day, a build machine runs the full performance
guard against its own baseline. Every run is added to a history, so a slow
drift shows up as a line on a chart, not a surprise.
</section>
<section markdown="1">
#### Every release

**No release without it**

A beta or a release can't be published without a passing guard on its own
commit. A regression is traced to the change that caused it and fixed
before the release ships.
</section>
<section markdown="1">
#### Before a show

**The real show, on the show computer**

Hours of playback of the real show on the computer that will run it: late
frames, worst frame, memory and processor use, every cue played.
</section>
</div>

## What the checks have found

From the checks before our February 2027 show, all fixed:

- **The 2D View kept painting while cues played,** and spent most of the
  interface's time doing it. It now draws at most 25 frames a second, and a
  hidden one does no work at all.
- **Picking a cue in the Show Tree took 58 ms.** It now takes 21 ms; undo
  and redo got faster too.
- **A 0.6 s pause about 2 s after a GO in Design mode,** because playing
  marked the show as changed and started an autosave. Playing no longer
  changes the show.
- **Panning the Rig Overview** with the whole rig lit went from 177 ms a
  frame to 49 ms.
- **The Rig Overview's rulers** made its plan frame slower (2.3 to 3.5 ms).
  The performance guard caught it, it was traced to the change that caused
  it, and it was fixed before the release.

Against the previous release, on the same computer and the same Qt, the
engine got faster where it counts: the slowest 1% of timer ticks at 256
universes went from 5.3 to 3.5 ms, and an RGB matrix tick from 2.9 to 1.2 ms.

## Long runs

Real shows are played for hours on a Mac, a Linux PC and a Pi 5, and the
timer runs a 12-hour soak on a Mac: 2.16 million ticks with none late
and the worst at 0.27 ms. Memory is tracked through every run, and leaks are
hunted with the compiler's leak checker on Linux.

## All the numbers

Every table, chart and command behind this page, with the method and its
caveats, is on the [Performance](../../../docs/performance.md) page in the
source: the limits to ±5%, frame-to-frame steadiness, the long runs, and the
performance history chart by chart.
