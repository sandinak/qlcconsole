# Bounce: one beam goes from light to light — design

2026-12-31. From the list of ideas after Catch. The owner, 12-27: *"bounce
will be harder"*; 12-31: *"lets build the rest"*. **For 0.8**: it is built on
its own branch and stays out of 0.7 unless the owner asks.

## What it is

An effect for lights that move (Position, beside Ballyhoo and Beam Shapes).
On each beat one light comes up with its beam on the next light, and on the
next beat *that* light has it: the beam seems to bounce off one light to
another, round the rig. No new model, tab, menu item or playback path.

*ROI: one new thing to look at with the lights already hung; it reuses
Catch's beams and the Aim geometry. Cost: about one Catch.*

## What real heads can do

The hard part is speed: each light has to be on its next target before its
turn comes round. So the way round is worked out first, and the time is a sum
that can be checked. On the February show's rig (its own plot, 22 heads and
arms placed, main drape open):

| Lights in it | Lights in a round | Shortest time between two bounces, heads at the app's 450°/s | Heads 2.5 times slower |
|---|---|---|---|
| 8 T-Spots | 8 | 0.08 s | 0.20 s |
| 8 T-Spots and the 12 arms of the USTs | 20 | 0.05 s | 0.13 s |
| Either, *Path: Same Each Round* | 8 or 20 | any: no head moves | any |

A beat at 120 is 0.5 s, so a bounce a beat, or two, is easy even for slow
heads. Four a beat (0.125 s) is at the edge of it for slow ones, and that is
what *Same Each Round* is for. The makers of these heads publish no speed, so
the real one has to be timed on the bench (*To settle*).

What makes it possible: a light has a whole round, less its own turn, to get
to its next place, in the dark. The route is laid out so that no light's next
turn comes too soon (`Turn::rest`).

Two more things the plot said:

- **The eight front tower heads can pass the beam on but never get it.** A
  beam that lands on them from the stage goes on over the front rows. The
  route leaves them out, and the layer says so.
- **With the main drape closed** it is the same 20 lights: nothing of theirs
  crosses it.

## The rules

1. **Which lights.** Every light that can point, each arm of a two-arm light
   on its own. Never a laser, a flame or a hazer (`BounceRoute::passes()`,
   the rule `StageBeams` uses).
2. **Who can pass it to whom.** Only where the head can reach, nothing on
   the stage is in between, and it is not two arms of the same light. The
   light's own truss or tower is not in its way, nor is the one the other
   light hangs on.
3. **Never into the house.** A beam goes on past the light it lands on. Where
   it would come down at head height or lower (2.2 m) in the house, that
   light is not passed to. The beam's edges are looked at as well as its
   middle, with the zoom at its widest: the look sets the zoom, not Bounce.
   *Into the House: Allowed* lifts this one. A place that must stay dark (a
   no light zone) is never crossed.
4. **Long and with corners.** Of the ways round, one with long throws and
   real turns is picked; lights less than 1.5 m apart, or a beam straight
   back along itself, only where there is no other way.
5. **Dark until it is there.** A light comes up only once its beam is on the
   light it is passed to, at the speed its head can go (`StageBeams`). Too
   fast for the heads, a bounce comes up late or not at all; it is never a
   sweep across the stage.
6. **It turns in the dark.** When its beam has gone out, a light goes
   straight to its next place, its next colour with it.
7. **Never above the layer.** Its level is a share of the layer's, as
   Catch's is, and fades with the cue the same way.
8. **The same every night.** The same rig and settings give the same route,
   from its first light, each time the effect starts. *Pattern* picks another.
9. **A curtain that moves** leaves the route as it is while every leg of it
   is still clear; otherwise a new one is worked out. One that opens, so more
   lights have a way now, lets them in once it stands still.

## Settings

| Setting | | |
|---|---|---|
| Timing, Division, Speed | On the beat (every beat) or free, as the other stepped effects | |
| Path | New Each Round: another way through the lights each time (six rounds, then again). Same Each Round: always the same way, so no head has to move | |
| Beams Held | How many of the last beams stay up. 1: one beam. More: a path that grows and lets go of its end. As many as there are lights, with Same Each Round: a web | |
| Colors | Next Color Each Bounce, when the layer has more than one; or the layer's own | |
| Fade Out | How long a beam takes to go once it is passed on. Shorter when the head has to leave sooner | |
| Oldest Beam | The level of the oldest beam held | Advanced |
| Into the House | Never, or Allowed | Advanced |
| Pattern | 0: this effect's own; another number, another way round | Advanced |

A layer with an **Aim** and Bounce set to play once or N times ends on it:
the last light puts its beam on the target instead of the next light. That is
what the Aim means there, so it needs no setting.

The layer page's *Goes round* says how many lights it is, which it leaves out and
why, and how many bounces a second its heads keep up with, for heads 2.5
times slower than the app draws them.

## How it works

- `BounceRoute` (engine): which light can pass to which, and the rounds. It
  works on the plot only, so a test can ask it anything. Worked out once when
  the effect starts, and again when a light, the stage, the house or a
  setting changes. The search is bounded by steps, never by time, so every
  computer finds the same route.
- `EffectInstance` hands a script that says `effect.bounces = true` the route
  (`inputs._bounce`, an object made again only when the route is) and where
  each head really points (`inputs._beams`). Its levels are a share, as
  Catch's (`EffectScript::sharesLevel()`).
- `bounce.js` keeps the time: whose turn it is, what is held, the colours. It
  answers an aim point (`aimX/Y/Z`) and a level a light.
- **Blind** has its own beams, as Catch does.
- A show without a Bounce works none of this out.

## Not in it

- A beam that grows from light to light: light can't be seen to travel, and a
  lamp can't shorten its beam.
- A first bounce off something that is not a light (a wand, a mirror).
- Scenery that reflects.

## To settle

- **Real heads.** Time one T-Spot and one UST arm over 90° and 180° on the
  bench. If they are slower than 180°/s, the last column above changes and so
  does the number on the layer page.
- **Where it starts.** Move in Black does not know where an effect will want
  a head, so on a snap the first beam comes up when its head gets there:
  within about a second, or two with slow heads.
- **Haze.** The beams are only there to see in haze.

## Tests

`Bounce_Test` (engine): who can pass to whom, what stops it, the house, the
rounds, rest, the same route every time, one beam at a time on the beat, dark
until it is there, never above the layer, never a laser, Blind, and nothing
worked out without a Bounce. `EffectFit_Test` and `ShowTreeView_Test`: which
lights it is offered for, and what the layer page says.
