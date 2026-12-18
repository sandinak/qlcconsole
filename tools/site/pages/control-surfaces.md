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

Each drawing is the board's map as the app draws it, every control
labelled with its job. Click one to see it full size.

<div class="qc-boards" markdown="1">
![APC40 mkII](../../../docs/images/board-apc40-mkii.png)

![APC64](../../../docs/images/board-apc64.png)

![APC mini mk2](../../../docs/images/board-apc-mini-mk2.png)

![LPD8 mk2](../../../docs/images/board-lpd8-mk2.png)

![PMJ Black 1](../../../docs/images/board-pmj-black-1.png)

![MaizeDMX Playback Controller](../../../docs/images/board-maizedmx.png)

![PreSonus FaderPort 2](../../../docs/images/board-faderport-2.png)

![iCON P1-M](../../../docs/images/board-icon-p1-m.png)

</div>

| Board | GO | Back | STOP | Grand Master | Controls tested |
|---|---|---|---|---|---|
| Akai APC40 mkII | Play | Record | Shift + Stop All Clips | Master fader | 188 |
| Akai APC64 | Play | Record | Shift + Stop All Clips | Touch strip | 130 |
| Akai APC mini mk2 | Scene 1 | Solo | Shift + Scene 8 | Fader 9 | 106 |
| Akai LPD8 mk2 (and LPD8) | Pad 4 | Pad 3 | Pad 1 + Pad 8 | Knob K1 | 16 |
| PMJ Black 1 | Go | Back | Seq + O | Master | 69 |
| MaizeDMX Playback Controller | GO | BACK | X10 + X9 | GM fader | 67 |
| PreSonus FaderPort 2 | Play | Rewind | Shift + Stop | The motor fader | 23 |
| iCON P1-M | Play | Rewind | STOP + RECORD | Fader 8 (Master lit) | 102 |
| Behringer X-Touch | Play | Rewind | Shift + Stop | Master fader | 129 |

*Controls tested* is every key, fader and knob in the board's profile.
Each one is played through a simulated board, as the MIDI the real board
sends, in every test run. The simulator stands in for
the board, not for the computer's own MIDI, so each board also has a
[checklist for the real unit](https://github.com/sandinak/qlcconsole/blob/main/docs/features/control-surfaces.md#checking-your-board).

Also: a **Stream Deck** through Bitfocus Companion, and a **Steam Deck,
phone or tablet** through the console's own web pages, with nothing to
install.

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
its keys in the Control Map. What a supported board adds is the drawn
map, set-up on plug-in and lamps that follow the show. To ask for one,
open an [issue](https://github.com/sandinak/qlcconsole/issues/new) with
its make, model and a Board Log of every control pressed once.

Board by board, in full: [Control surfaces](https://github.com/sandinak/qlcconsole/blob/main/docs/features/control-surfaces.md)
in the user guide (also **F1** in the app).
