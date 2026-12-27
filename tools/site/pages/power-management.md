---
slug: power-management
title: Power management
menu_order: 9
parent: features
toc: yes
---
A touring show plugs into whatever the room has: two wall outlets in a
gym, a few circuits in a church hall. qlcconsole knows what your rig draws,
cue by cue, so a breaker doesn't trip in the middle of the show.

## Know the draw before you plug in

Tell it what the room gives you: an outlet, a distro and its breakers, a
breakout box, a UPS. Then put each fixture on the circuit it's plugged
into, or press **Auto-assign…** and it fills the circuits heaviest first,
keeping each under its safe limit (80% of the breaker unless you change it).

![The circuits editor: the demo rig on two 20 A wall outlets, SR and SL, each side of the stage on its own outlet: 3.5 A each at full, against a safe limit of 16 A](../assets/power-circuits.png)

## See it while you build

While you build, the footer shows what the rig draws in amps and kW, live.
It turns red past a breaker. Hover for the breakdown: the heaviest fixture
types, and whether each figure was measured, taken from the fixture's
definition or guessed.

![The footer's power figure with its breakdown: the biggest draws by fixture type and where each figure comes from](../assets/power-footer.png)

On the plot, the **Power** lens colours every fixture by its circuit, so
the cabling is easy to check.

![The Lighting Studio plot in the Power lens: the outlets marked SR and SL, and each side's fixtures in its outlet's colour](../assets/power-lens.png)

## Every cue checked before the show

**Before the House Opens** works out what each cue draws on each circuit.
A cue over a breaker is a blocker; a cue over the circuit's safe limit
gets a warning, and so does a fixture that's on no circuit. You find out at the venue's power panel, not during the second act.

## Keep a power-hungry fixture in check

An LED bar can draw far more at full white than any cue needs. Give it a
**maximum draw** and qlcconsole scales its colours down together, so it
dims but keeps its colour. LED draw isn't linear, so it works from clamp
meter readings: **Measure…** lights the fixture one state at a time and
asks for each reading. Measure one, then **Copy to Same Fixtures…**.

| A bar under a 3 A maximum | Draws, unlimited | Sent at |
|---|---|---|
| Red alone | 2 A | full, as it's under 3 A |
| Full white | 6 A | about 69% |

## On a battery

Mark a source as a UPS or battery, give it its VA rating and one runtime
from its datasheet. It warns when the load is over the VA rating and
estimates how many minutes the battery lasts at the current load.

Step by step: [Power distribution](/guide/power/) in the user guide.
