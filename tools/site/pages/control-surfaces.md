---
slug: control-surfaces
title: Control surfaces
menu_order: 3
parent: features
thumbs: yes
toc: yes
---
Run the show from a real board. Plug one in and GO, Back, STOP and the
Grand Master are already on its keys and faders, its lamps show what the
show is doing, and no single brushed key can stop the show.
[Which board for which job](/features/which-board/) helps you pick one.

## The boards

Click a board for its own page: its map with every control labelled,
what it is good for and how it rates.

{{BOARDTABLE}}

*Controls tested* is every key, fader and knob in the board's profile.
Each one is played through a simulated board, as the MIDI the real board
sends, in every test run. The simulator stands in for
the board, not for the computer's own MIDI, so each board also has a
[checklist for the real unit](https://github.com/sandinak/qlcconsole/blob/main/docs/features/control-surfaces.md#checking-your-board).

Also: a **Stream Deck** through Bitfocus Companion, and a **Steam Deck,
phone or tablet** through the console's own web pages, with nothing to
install.

Each board's page says where to buy it.

## Legacy boards

No longer made, so look for a used one.

{{LEGACYCARDS}}

**The original Akai APC40** (2009) is on QLC+'s own list of controllers, and
its input profile and lamp set-up come with the app. You patch it and learn
its keys yourself: it has no drawn map and doesn't set itself up.

## What happens when you plug one in

- **It sets itself up**, with **Undo**. The first time, it asks once.
- **Lamps say what a press would do:** dim when ready, bright when
  running, dark when a press does nothing.
- **Faders pick up** before they move anything, so a fader left at full
  doesn't snap the stage.
- **Pages** let one board do several jobs. They change in Design only.
- **The Control Map** learns any cue, cue list or hit onto any key:
  right-click it, **Assign to Control…**, press the key.
- **The Board Log** shows each message in and out, to the millisecond.

![The Board Log: what the board sent and was sent, with the app's own steps between](../../../docs/images/board-log.png)

All of it is in one window, **Control ▸ Control Surfaces…**, which stays
open beside the Run tab.

## Pad Run

An Xbox, DualShock 4 or DualSense pad runs the show from anywhere in the
room, built so a dropped pad does nothing. Pad Run works on macOS and
Linux for now.

| To | Hold |
|---|---|
| Arm or disarm | LB + RB, half a second |
| GO / Back | LT + A / LT + B |
| Sub GO / Sub Back | LT + X / LT + Y |
| Fire the armed hit | RT |
| Emergency stop, armed or not | LB + RB + LT + RT |

The pad's light turns orange when armed and red when stopped. The screen,
never the pad, picks the cue list.

## The spotter's keys

Flame, CO₂ and confetti fire only while a spotter holds **Hazard hold**;
a hazer, or a laser whose **Laser class** is set (3R or stronger), runs only
between **Hazard arm** and **Hazard kill**.
A spotter can use any MIDI button or their phone. An unplugged spotter's
board disarms everything.

## A board that isn't listed

Any MIDI board works today: plug it in, watch its Board Log, and learn
its keys in the Control Map. The input profiles you made or collected in
QLC+ come along too: at every start the app brings in the ones in your
QLC+ user folder. What a supported board adds is the drawn
map, set-up on plug-in and lamps that follow the show. To ask for one,
open an [issue](https://github.com/sandinak/qlcconsole/issues/new) with
its make, model and a Board Log of every control pressed once.

Board by board, in full: [Control surfaces](https://github.com/sandinak/qlcconsole/blob/main/docs/features/control-surfaces.md)
in the user guide (also **F1** in the app).
