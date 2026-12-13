# Floor follow: the follow spot lights the floor under its subject — design

2026-12-13. His ask: *"given it's working on spots above .. and we have
uplights below .. can we extend followspot if we add the uplights to light
the ones under the target? This idea could be used for focus too where we
put the target on an uplight and use that as the measurement point.
Eventually I want to automate all this with cameras … but want to put the
bones in place."* Target release **0.7**. The full proposal and his answers
are in the design doc (project thread); this note is the repo's copy of
what was decided and what is built.

Lengths here are in feet and inches; the app shows every one in
**Settings ▸ Units**.

## Decisions (his answers, 2026-12-13)

1. **Any light in the floor, not only uplights.** The main case is the LED
   bars in the steps. A floor light is any light that cannot point, rigged
   in or on what people walk on. A bar is followed **cell by cell**.
2. **Both**: static floor lights come up by distance; floor movers are
   aimed up at the subject by the Aim look as they already are.
3. **Radius a foot or two**: Floor Radius defaults to 18 in.
4. **The studio plot is measured**: a target on an uplight trusts the
   fixture's plotted position (phase 2).
5. **Focus observations live in the show** (the tour's rig), not the venue
   sidecar (phase 2).
6. **Cameras are simple and far off**: no protocol work; the feed is an
   in-process API a test drives (phase 3).
7. **0.7.**

## Phase 1: floor lights (built)

No new model, tab or playback path: it is the follow spot's own effect
(`followspot.js`) and the scene's Aim look.

- **What is a floor light** (`FloorFollow::isFloorLight()`,
  `engine/src/floorfollow.{h,cpp}`): no pan or tilt channel in its mode,
  and mounted on a riser or step (face, top, inside a clear-topped step),
  standing on a deck, or placed free no higher than 0.5 m (1' 8"). A truss,
  pipe, tower or hanger mount never is. Any stage look.
- **Joining the effect**: `followspot.js` declares `effect.floorFollow =
  true` and the fixture type `"floor"`. `EffectInstance::typeFiltered()`
  lets a floor light through only while the look's **Floor Lights** is not
  Off, so every older show (and a look with it Off) has exactly the cells
  it had. The "could be a floor light" half (a walk of the channels) is
  cached per mode, like the other type matches; where it stands is asked
  each time.
- **Levels** (`FloorFollow::levels()`): each floor cell's floor distance to
  the look's Aim target (`aimCentre()`, the live blocking's position, the
  same point the follow spot's mover drives). **Within Radius**: 1 within
  the radius, falling evenly to 0 at twice it. **Nearest**: only the
  nearest cell, by the same rule. The host hands each floor cell
  `floorLevel`; the cells and their places are found again only when the
  cells or where they stand change, the levels when the subject moves or
  the settings change.
- **Output**: the script eases each cell toward its level over **Floor
  Fade** (ms, per cell, from the tick's real time) and writes a multiplier
  on what the scene gives the light: `level` on a cell of a bar (its own
  emitters), `dimmer` on a one-cell light (its master, else its colour). At
  full it writes nothing: the scene's own level, colour and fades. A cell
  that starts under the subject starts full (no fade up from dark).
- **Not touched**: the movers' aim, the follow spot's motion and its
  status, the floor lights' colour. A floor light gets no aim object (the
  host skips it).

Tests: `engine/test/floorfollow` (the arithmetic, what counts as a floor
light, the step bar cell by cell as the subject walks, Off as before, the
fade, Nearest's hand-on).

## Phase 2: a target on an uplight as a focus point (not built)

- `StageTarget` binding type `"fixture"`: a target that sits on a fixture
  and moves with it on the plot (typed by string, like the others).
- Venue focus to that target aims an overhead head at the uplight; the
  nudge saves the offset as today.
- Each save also records an **observation**: fixture, pan/tilt sent, the
  world point it hit, and where that came from (manual, uplight, camera).
  Kept in the **show**. Two or more per head later allow a least-squares
  fit of the offsets.

## Phase 3: the bones for cameras (not built)

- `TargetFeed` (engine, thread-safe): `submit(targetId, worldPoint,
  timestampUs, confidence)`. While a feed is live and confident for the
  followed target, `FollowSpotMover` moves the subject toward it with the
  stick's own smoothing, the stick a trim on top; on loss it holds and the
  stick takes over, with a footer note.
- The same observation record a camera that sees beam spots will produce.
- A simple-camera reader is a later phase on top of it.
