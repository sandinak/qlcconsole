# Throw: a light that isn't there — design

Designed 2026-12-27, built from 2026-12-31 (PR #230). Asked for: another
feature after Catch, *"new and fresh and exciting"*; six ideas were made
playable and the owner picked this one, then: *"lets build the rest"*. It
stays out of 0.7 (the February show) unless the owner asks for it there.

It stands on Catch (`StageBeams`, `LightCatch`, [CATCH.md](CATCH.md)).

## What it is

One effect a layer can carry, **Throw** (listed under **Dimmer**, beside
Catch: every light can take part). A ball of light flies from one place on the stage
to another. There is no such light: the rig plays it. Each fixed light comes
up as the ball passes through its light, the steps glow under it, the moving
lights hold their beams on it, and it bursts where it lands.

- **ROI:** a spell, a thrown lantern or a shooting star with the lights a
  show already has. By hand it is a chase per light, timed by eye and
  wrong again in the next venue. Here it is one effect that goes by the
  plot, so it follows a rig that moved and a person who moved. About the
  size of Catch to build, as it reuses Catch, the Aim solver and Fire
  Spread's colors.
- **Depth.** *Use it:* drop **Throw** on a layer that has an Aim. *Shape
  it:* From, Flight Time, Size, When It Lands (To is the layer's Aim).
  *Tune it:* seven more under **More Effect Settings**.
- No new model, tab, menu item or playback path. No new hardware.

## The settings

On the layer page, with the effect:

| Row | Says | Default |
|---|---|---|
| **Runs on** | who aims at it and who only lights as it goes by: *10 moving lights follow it, 46 fixed lights answer it* | |
| **Colors** | two swatches, **The Light** and **The Landing**: the layer's first and second color, as Fire Spread's Front / Behind. None: a fire's own colors | the layer's |
| **From** | who or what throws it: a stage target | *Above the target*: it drops out of the air |
| **To** | the layer's Aim target, picked here too (as Fire Spread's *Starts from*) | the layer's Aim |
| **Flight Time** | seconds in the air | 1.1 s |
| **Keeps up** | the shortest flight the moving lights here can follow, or the one that can't: *Every moving light here, from 0.6 s* | said, not set |
| **Size** | how far from the ball a light still answers | 2' |
| **When It Lands** | **Bursts** (a ring runs out from there and is gone), **Stays** (the light rests there while the layer plays), **Goes Out** | Bursts |

Under **More Effect Settings**:

| Setting | Does | Default |
|---|---|---|
| **Wind Up** | the ball gathers where it starts before it flies, so the moving lights are there when it leaves | 0.3 s |
| **Arc** | how high over a straight line it goes, at the middle | 3' |
| **Trail** | how long a light takes to go back once the ball has passed | 0.35 s |
| **Moving Lights** | **Follow It**, or **Leave Them** where the layer has them | Follow It |
| **Timed By** | the Flight Time, or **The Cue's Time** | Flight Time |
| **Burst Reach** | how far the ring runs | 15' |
| **Flicker** | 0% a steady light, 100% a flame | 40% |

Lengths are shown and typed in Settings ▸ Units (a script's own length unit,
as the follow spot's Floor Radius).

## The rules

1. **Where the ball is** is worked out, never drawn from chance: at *From*
   through the Wind Up, then along a straight line to *To* with the Arc on
   top. The same time gives the same place, so a picture of a cue at any
   time is right, and two layers with the same settings throw the same ball.
2. **From** is read once, as it leaves; **To** is read all the way, so it
   lands on someone who is walking. A **Staff** throws from its top; a candle from its flame; a person from their chest; a
   structure or a place from itself. **To** is where an Aim look would point
   (`AimSolver::aimPointFor()`).
3. **Which fixed lights answer it.** Catch's own places, with the ball in
   the beam's place:
   - a hung light, and each cell of a pixel bar, by how far the ball is
     from the line its own light goes along, at any height and any distance
     in front of it (Catch counts people's heights only: a ball is not a
     person). So a bar lights behind the ball as the house sees it. Its pool
     is capped as Catch caps it (`kMostPool`, 1.2 m, about a par's), or a
     wide flood would be up the whole way;
   - a light with no throw of its own (`RigHeads::fixedThrow()` says no: a
     pixel bar inside a truss, a lantern) as if it faced the house. Catch
     counts those from the floor under them, which suits a beam or a person.
     A ball passes high, and on the February rig those are the eight truss
     bars, the ones that should show it going by;
   - a light that stands on the floor or in a step, cell by cell, by how far
     it is from the spot **under** the ball, whatever the height. That is the
     follow spot's Floor Lights rule. Measured in space instead, a throw over
     the February steps lights none of them
     ([numbers](#tried-on-the-february-rig)).

   Full within the Size, then eased out over the light's own pool (a floor
   light's is the follow spot's Floor Radius, 1' 6"). A closed drape or a
   wall between the two stops it.
4. **Moving lights** aim at the ball, each at its own real speed
   (`MoveSpeed`). One is **lit only while its beam is on the ball**: a head
   that isn't there yet is dark, never a beam swinging across the stage after
   it. Its share is read from `StageBeams`, where the head is now, not where
   its DMX says. Heads simply aim at the ball: aiming ahead of it was tried
   and gained nothing (below). A head **goes on turning** past the end of its
   pan (`AimSolver::solveNear()`, `solveAlong()`): the usual answer jumps a
   whole turn where the bearing passes the seam, and a head that spins round
   in the middle of a throw loses the ball. It ends where the layer's own Aim
   points it, so it doesn't move again when the ball has landed.
5. **The layer's colors and Dimmer are the ball's.** Wherever they stand in
   the look (`QLCPalette::effectOwnsLook()`), they are never painted on the
   lights: a Dimmer beside a Throw would have every light up before the ball
   came. A light goes from what is under the layer to the ball and back
   (the answer `mix`), and is never brighter than the layer's Dimmer.
6. **It starts at once.** A cue's fade in doesn't dim a throw: over a 2 s
   fade, a 1.1 s throw would land half lit. The cue's fade out, the layer's
   fader, the Grand Master, Blackout and STOP ALL take it as they take any
   effect.
7. **Its end.** Bursts and Goes Out are over when the last light has gone
   back (`state.done`), and the effect's Runs is **Once** by default. As a
   hit it is up for its run, by the rules every hit has (Hold is the least
   time it is up). Stays goes on until the layer goes.
8. **Which lights.** Every light, fixed or moving, and lights only
   (`LightCatch::isLight()`): never a laser, a flame, a relay, a hazer or a curtain. A silk
   flame that should light as the ball lands goes on a layer of its own with
   the look's **Delay** at the Wind Up plus the Flight Time, and Fire Spread
   the same way. Pyro and flame stay on their own keys with their spotters.
9. **It is a light like any other once it is out.** A Catch on **Any Moving
   Beam** answers the heads that follow the ball (they turn, which is what
   that setting counts), not the ball itself.
10. **A show without a Throw plays the same**, and works nothing of this out.

## Tried on the February rig

A model of rules 3 and 4 in Python on the plot of the show copy of 12-23
(positions from the plot, 20° beams from the definition), not the engine: a
throw from the top of the Witch's staff to each fountain, 28' and 26' of
flight, Arc 3', for the eight truss spots and the two front spots, so 20
throws by one head. To run again on the engine before the defaults are
settled.

| | At `MoveSpeed`'s 450°/s | Heads 2.5 times slower |
|---|---|---|
| On the ball all the way, 0.6 s flight | 19 of 20 | 12 of 20 |
| ... 1.1 s | 20 of 20 | 17 of 20, the worst for 86% of it |
| ... 1.6 s | 20 of 20 | 19 of 20 |
| Aiming ahead of the ball instead of at it | the same | no better, 4% worse at 0.6 s |
| Heads start on *To*, no Wind Up, 1.1 s | 7 of 20, the last one on it after 0.25 s | 7 of 20, the last after 0.59 s |
| ... with 0.3 s of Wind Up | 20 of 20 | 11 of 20, the last after 0.32 s |

- So 1.1 s and 0.3 s are the defaults. The layer page says how fast this
  rig can go, from the same sum: *Your slowest light here keeps up from
  1.1 s.*
- Steps, cell by cell: with distance measured in space none answer at 2',
  as the ball passes 4' 6" and more over them. By rule 3, 27 to 31% of the
  6,144 cells answer on the way, at most 9% at once, each for about 0.2 s.
  That is why there is a Trail.
- Pixel bars inside the four trusses, facing the house: about half their
  cells answer (59% to the stage right fountain, 47% to the stage left one),
  each for a quarter to a third of the flight. The four truss washes: three
  of them, and two.

## How it works

- `Flight` (engine, new, pure): the place at a time, from From, To, Arc,
  Wind Up and Flight Time. The plot and the effect ask the same one.
- `LightCatch::point()`: a fourth thing to catch beside the layer's beams,
  any beam and a person; it shares their places, sight lines and `share()`.
  Moving lights get the share of their real beam that is on the point, from
  `StageBeams::beamsOf()`.
- An effect that says `effect.flies = true` gets, each tick, `inputs._light`
  (where the ball is, and whether it is winding up, flying or down, and for
  how long) and the same packed `inputs._caught` Catch gets. `throw.js` only
  decides how it looks. The burst is a ring as the Ring effect makes
  them: `inputs._startFrom` (`effect.startPoint`) for how far each head is from
  where it lands, and `SPREAD.ring()` for its light. Each answer goes over
  what is under it by `mix`, as a ring's does.
- **From** is an effect's own target slot. The slot exists: a manifest's
  `effect.targets`, `QLCPalette::effectTargetBindings()`, saved as
  `<EffectTargetBinding>`. No shipped effect uses it and only the look
  editor shows it, so the layer page gets a row for it. No new XML.
- **Plot and Rig Overview** (`FlightPath`): while its cue or look is open in
  Design, a dashed line of the path and a circle the Size of the ball at the
  middle of it. From and To are the targets themselves, so they move by
  dragging them.
- **The Cue's Time**: the ball lands exactly as the cue's time is up, so the
  next cue can be what it sets off. Its burst is then that cue's to give:
  one in the same look is cut by the change.
- **Blind** works it out from the blind look (`BlindEffects`), as Catch does.
- **Cost**: one point against each light, where Catch does one per beam, so
  no more than a Catch with one beam. Nothing when no Throw plays.
- An app without Throw opens a show with one and plays its layer without the
  effect: the lights then just show the layer's color and Dimmer.

## To settle on the engine

- **Move in Black** sends dark heads to the next cue's *palettes*, so to
  *To*, not to *From* (MOVEINBLACK_DESIGN.md leaves effects out). The Wind
  Up covers it. If real heads need more, the planner asks the effect where
  it starts.
- **Real heads.** `MoveSpeed`'s 0.4 s for 180° is generous for small spots,
  and it leaves out how a head speeds up and brakes. Time one truss spot on
  the bench before the page tells anyone what keeps up.
- **The beam's edge in haze.** Two or three beams that cross on the ball
  make the ball. With one, it is a follow spot on nothing: the page says so
  when a layer has a single moving light and nothing else.

## Tests

`Throw_Test` (engine/test/throw): the place at any time, From read once and
To followed; a par answers with the ball inside its light and not beside it;
step cells answer under a ball 9' up; a head is dark until its beam is there
and lit from then on; a cue's fade in doesn't dim it; over after the burst
and never with Stays; The Cue's Time lands it on time; a drape stops it; no
laser, flame, relay, hazer or curtain takes part; Blind reads the blind look;
nothing is worked out without one. `AimSolver_Test`: a head goes on past its
seam. `ThrowLayer_Test` (ui/test/throwlayer): the layer page's rows, Undo, a
later cue's own From, and the way it goes on the plot and in the rig view.
`EffectFit_Test`: where it is offered, and its preview.

## In parts

1. **Throw**, all of the above.
2. **Carried Light**: the same light in someone's hand: it stays with a
   target, walks with it, flickers. Two settings, nothing new under it.
   (A person who walks and a light that only the fixed lights answer is
   Catch with *A Person*; this adds the glow round a prop, and the heads.)
3. **Passing Light**: across the stage or over it, in at one side and out
   at the other: a train, headlights, a sunrise. Its path is a side to a
   side, not two targets.

Each ships with its help, a course note, TEST_MAP rows and a CHANGELOG
line.

## Not in it

- A ball that hits things on the way, bounces or splits. (*Bounce*, a beam
  passed from light to light, is its own idea, later.)
- A path drawn by hand. *Drawn Path* does that for heads.
- A real thing in the air. Nothing here knows whether anyone threw
  anything: it goes on the GO or the hit.
- Sound, and anything that fires a hazard.
