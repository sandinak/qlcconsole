---
slug: spotters-and-hazards
title: Spotters and hazards
menu_order: 11
parent: features
toc: yes
---
Flame, CO₂, confetti, haze and lasers fire only when their spotter lets
them, never on the operator's GO alone. The spotter holds the hazard from
their own phone.

## A hazard needs its spotter

Every fixture behaves as a **Light**, **Machinery**, a **One-shot** or a
**Hazard**, guessed from its definition and name, and you can set it.
There are two kinds of hazard:

| Kind | For | Fires |
|---|---|---|
| **Burst** | flame, CO₂ jets, confetti, pyro | only while every spotter on its list holds it, and only for its own cue |
| **Running** | fog, haze, a Class 3R, 3B or 4 laser | once its spotter has armed it, until they kill it |

Before a cue fires a Burst, the Run tab shows the call to make: *CO2 jet
spotter, standby*. The spotter presses and holds. If they let go, it cuts
that same frame. A hold that was down before the call doesn't count, so a
taped-down button never fires anything. Each Burst also has a time limit
for its cue, 10 seconds unless you change it.

Only a GO of the show's own cue lists fires a hazard. A preview, Blind, a
Test button or a Virtual Console button never do, and the emergency stop
disarms them all.

## Spotters on their phones

Tick **Spotters use their phones** in **File ▸ Show Settings ▸ Hazards**,
set a PIN, and each spotter gets a QR code. Their phone opens a hold
button already paired to them. One sheet prints every code.

![Show Settings, Hazards: Spotters use their phones is ticked, each spotter has a QR code and the PIN is set](../news/images/v0.6.0-spotters-phones.png)

The phones answer on the show network, or on a **crew network** of their
own, set in **Show Settings ▸ Crew**. A lost card gets a **New QR**, and
the old one stops working.

## Crew calls on the same phones

The house curtain, house lights, follow spot and fly rail can be **crew
stations**. Each operator gets their standby and GO calls on a phone,
cue by cue, beside the console's cue list.

## Where you see it

The footer's **Hazards** chip and the Run tab say each hazard's state:
STANDBY, READY, REFUSED, CUT or ARMED. The Rig Overview draws a yellow
ring on a hazard the next cue fires and a red one while it fires. A board
can show each spotter's status on its lamps. Every call, hold, cut and
skip goes in the hazard log.

Step by step: [Hazards and arming](../../../docs/features/fixture-manager.md#hazards-and-arming) and
[Crew calls](../../../docs/features/show-control.md#crew-calls) in the user guide.
