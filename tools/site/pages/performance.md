---
slug: performance
title: Performance
menu_order: 8
parent: features
toc: yes
---
QLC+ 4 has a lean, steady engine that sends every universe 50 frames a
second. qlcconsole keeps it and measures it all the time, on real shows and
on loads far heavier than any show.

## The short answer

- **Best:** a Mac with Apple silicon, plugged in, on wired Ethernet. It is
  where qlcconsole is built and tested first, and what our own shows run on.
- **Very good:** Linux on a PC, once the DMX timer has real-time priority
  (the app shows the one command).
- **Good, measured less:** Windows 10 or 11, 64-bit. Built and tested with
  every change, not yet measured on a show computer.
- **A small fixed rig:** a Raspberry Pi 5.

A real show is light work for all of them: a 240-fixture show uses a quarter
of one core on a Mac or a Linux PC. The difference is headroom.

![Universes each computer runs smoothly: Apple M4 Mac 768, Intel i7 Linux PC 256, Raspberry Pi 5 about 102, or 134 with real-time priority](../assets/perf-universes.png)

The network has its own limit: fully changing Art-Net at 50 fps tops out
around 128 universes from a Mac, 64 from the PC and 32 from a Pi 5. Size a
rig by the smaller number.

## What we'd buy

- **A Mac with Apple silicon and 16 GB**, 24 GB for margin. A MacBook Pro's
  fan keeps it at full speed through a long show, but an Air runs one too:
  our own show Mac is an M5 MacBook Air.
- **An Intel Mac or older PC** runs the DMX fine. Its 3D Rig Overview is
  about four times slower, so keep that closed during the show.

## Set up the computer

**Settings ▸ Performance** checks the computer and lists what to change,
with the command or steps for each. The footer warns during Operate if
something important slips, such as the laptop coming unplugged.

- Plug it in, and send DMX over wired Ethernet.
- Pause backups and file sync, and finish updates, before the show.
- Close what the show doesn't need, and restart a machine that has been up for days.
- **Mac:** Low Power Mode off. **Windows:** the High performance power plan.
  **Linux and Pi:** give your user real-time priority, as the app shows.

Item by item: [Tuning your computer for steady DMX](../../../docs/features/system-tuning.md).

## How we keep it fast

A measurable slowdown is a bug, treated like a failing test.

- **Every change:** timing tests for the engine's hot paths, on macOS and Linux.
- **Every night:** the full performance guard, charted over time.
- **Every release:** no release ships without a passing guard.
- **Before a show:** hours of the real show on the computer that will run it.

![Memory stays level through hours of a real show: about 100 MB for 12 hours on an Apple M4 Mac, 190 to 200 MB for 4 hours on an Intel i7 Linux PC, 150 to 180 MB for 5 hours on a Raspberry Pi 5](../assets/perf-memory.png)

The checks before our February 2027 show found a few slow spots, all now
fixed, and a 4-hour run on the show Mac played 722,000 frames with none late.

![What the checks on a real show fixed: picking a cue in the Show Tree 58 to 21 ms, panning the Rig Overview 177 to 49 ms, zooming 201 to 78 ms, turning 175 to 60 ms](../assets/perf-fixes.png)

Every table, chart and method is in [the performance notes](../../../docs/performance.md)
in the source.
