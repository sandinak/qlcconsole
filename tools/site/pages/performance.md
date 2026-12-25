---
slug: performance
title: Performance
menu_order: 8
parent: features
toc: yes
---
QLC+ 4 has a lean, steady engine that sends every universe 50 frames a
second. qlcconsole keeps it and measures it all the time, on real shows and
on loads far heavier than any show. Every number here was measured on our
own computers, and each chart says when and on which version; your show and
computer will differ.

## The short answer

- **Best:** a Mac with Apple silicon, plugged in, on wired Ethernet. It is
  where qlcconsole is built and tested first, and what our own shows run on.
- **Very good:** Linux on a PC. Give the DMX timer real-time priority (the
  app shows the one command); on a Pi 5 that cut late frames several times over.
- **Good, measured less:** Windows 10 or 11, 64-bit. Built and tested with
  every change, not yet measured on a show computer.
- **A small fixed rig:** a Raspberry Pi 5, up to about 100 universes.

A real show is light work for all of them: a 240-fixture show uses a quarter
of one core on a Mac or a Linux PC. The difference is headroom.

![Universes the engine computes smoothly, engine only with no DMX output: Apple M4 Max Mac 900 (December 2026), Intel i7 Linux in a container 256, Raspberry Pi 5 about 102, or 134 with real-time priority](../assets/perf-universes-6.png)

Since November the engine does the same work in over a quarter less time:
4.1 ms a frame instead of 5.5 at 768 universes, on the same M4 Max.

Sending the DMX is not what runs out first. On an M4 Max Mac the app sent
1,024 universes of Art-Net at 50 fps, every universe a fresh packet each
frame: about 50,000 packets a second, some 240 Mbit/s, well within a
gigabit port (December 2026, sent to the Mac itself, a light show of ten
fixtures a universe). On a heavy show the engine's effects run out of time
first, and a universe that isn't changing costs almost nothing to send.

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
- **Every release:** the full performance guard against a baseline, charted
  over time. A release can't be published without a pass.
- **Before a show:** hours of the real show on the computer that will run it.

![Memory through hours of a real show: about 100 MB for 12 hours on an Apple M4 Mac, 190 to 200 MB for 4 hours on Intel i7 Linux, 150 to 180 MB over 5 hours on a Raspberry Pi 5, rising about 3.6 MB an hour](../assets/perf-memory-6.png)

The checks on the show we are preparing for February 2027 found a few slow spots. A 4-hour
run of that show on the show Mac, outputs pointed at the Mac itself,
played 722,000 frames with none late.

![What the checks on a real show fixed: picking a cue in the Show Tree 58 to 21 ms, undo or redo 88 to 61 ms, renaming a cue 75 to 55 ms](../assets/perf-fixes-6.png)

## Coming next

Both measured on development builds, not in a release yet:

- **Effects:** the engine's share of each frame on the heaviest effect in
  our show (Fire Spread) drops from 8.4 ms to 2.7 ms, in 0.7.
- **Rig Overview:** with the whole rig lit, panning drops from 177 ms a
  frame to 49 ms, zooming from 201 to 78 and turning from 175 to 60.

Every table, chart and method is in [the performance notes](../../../docs/performance.md)
in the source.
