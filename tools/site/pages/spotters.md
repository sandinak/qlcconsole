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
Test button or a Virtual Console button never do. Blackout cuts them until the
next GO (a hazer set to **Ignore Blackout** runs on), and the emergency stop
disarms them.

**Set each laser's class** in Fixture Properties. Without one it counts as a
plain light, and Show Review lists it until you do.

## Spotters on their phones

Any phone with a camera and a web browser will do, over Wi-Fi, with no app
to install. Tick **Spotters use their phones** in **File ▸ Show Settings ▸ Hazards**,
set a PIN, and each spotter gets a QR code. Their phone opens a hold
button already paired to them. One sheet prints every code.

**Give every spotter the PIN.** Their phone asks for it before the first hold
or arm. From 0.6.3, a show with no PIN lets no phone hold or arm: it reads
**NO PIN SET**, and Show Review lists the hazard as an error.

![Show Settings, Hazards: Spotters use their phones is ticked, each spotter has a QR code and the PIN is set](../news/images/v0.6.0-spotters-phones.png)

Each phone shows its spotter's own call, a big **HOLD** button and a
**KILL** button that turns every hazard off, PIN or not. Haze and lasers get an **ARM**
button too. A lost QR card gets a **New QR**, and the old one stops working.

## If the Wi-Fi drops

A phone only ever gives permission, and losing the phone takes it away:

- **The spotter lifts their finger**, locks the phone or switches to another
  app: the hazard cuts at once.
- **The phone drops off the Wi-Fi** or its battery dies: the hazard cuts
  within about a second, an armed one (haze, lasers) too. The phone tells the console it is still there four
  times a second.
- **The phone comes back:** nothing fires by itself. The spotter lifts and
  presses again, or arms again.

The phone says **NO LINK — NOT HOLDING** and the console says whose phone was
lost. So a bad signal can cost you the effect, but it can't hold one on. Keep
the effect's own safety switch and a trained operator as well.

## Setting up the Wi-Fi

The phones can join the network the console already uses, but a **crew
network** of their own is better, and the audience should never be on it:

- Give the phones their own Wi-Fi name, kept apart from the house Wi-Fi and
  from the network that carries DMX.
- Give the show computer a fixed address on it, because the printed QR codes
  hold that address.
- Let the access point hand out the phones' addresses, with no internet. If
  a phone asks to switch networks, tell it to stay.
- Pick it in **File ▸ Show Settings ▸ Crew ▸ Phones' network**. Phones on it get the
  spotter and crew pages only, never the console's own.
- Before the audience comes in, walk each phone to where its spotter stands
  and try a hold there.

A drawing of the crew's Wi-Fi beside the rig:
[where Wi-Fi fits](/hardware/stage-networks/#where-wi-fi-fits). For whoever runs the network:
[Setting up a crew network](../../../docs/features/show-control.md#setting-up-a-crew-network).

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
