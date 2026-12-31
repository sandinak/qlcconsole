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
  the radius, falling evenly to 0 at twice it. (A third mode, Nearest --
  only the closest cell -- was dropped before 0.7 shipped; a look saved
  with it, value 2, reads as Within Radius: `FloorFollow::fromParams()`.)
  The host hands each floor cell
  `floorLevel`; the cells and their places are found again only when the
  cells or where they stand change, the levels when the subject moves or
  the settings change.
- **Output**: the script eases each cell toward its level over **Floor
  Fade** (ms, per cell, from the tick's real time) and writes a multiplier
  on what the scene gives the light: `level` on a cell of a bar (its own
  emitters), `dimmer` on a one-cell light (its master, else its colour). At
  full it writes nothing: the scene's own level, colour and fades. A cell
  that starts under the subject starts full (no fade up from dark).
- **Leaves a Trail** (`floorTrail`, 2026-12-31; the owner, 2026-12-27:
  *"Paint that follows followspot can be a setting on followspot"*): Off,
  Fades, Stays. All in the script: each cell keeps how far it has been
  walked over (the most `floorLevel` it was handed), down over the **Trail
  Time** for Fades, for the run for Stays, and eases up to that over Floor
  Fade; going out it follows the trail's own pace, never Floor Fade's. Off
  is every older show. A run's state is new, so the cue starts with a clean
  floor.
- **Not touched**: the movers' aim, the follow spot's motion and its
  status, the floor lights' colour. A floor light gets no aim object (the
  host skips it).

Tests: `engine/test/floorfollow` (the arithmetic, what counts as a floor
light, the step bar cell by cell as the subject walks, Off as before, the
fade, a saved Nearest read as Within Radius).

## Phase 2: a target on an uplight as a focus point (built)

- **A target on a light**: `StageTarget` binding type `"fixture"` (typed by
  string like the others, so no file-format trap). `MonitorProperties::
  targetPosition()` asks a resolver Doc sets
  (`setFixturePointResolver()` -> `FloorFollow::markPoint()`): the middle
  of the top of the light's body (its centre, raised half the definition's
  height, 0.1 m when it gives none; a hung light's centre). Read every
  time, so a light moved on the plot takes its target along; a light that
  is gone leaves the target where it was put. A blocking's offset applies
  as for any bound target.
- **Edit Target** lists the lights in the floor under **Follows** ("Light
  — Uplight 3"), for a Subject of None (a bare mark) as well as Structure.
  No new menu item.
- **Focus observations** (`FocusObservation`, `engine/src/focusobservation.*`):
  `FocusSession::saveHead()` on a target keeps fixture, target, the pan and
  tilt the head is sent (offsets in, `AimSolver::solve()` on the rig as
  saved), the offsets, the point, the source (Fixture for a target on a
  light, else Manual; Camera reserved) and the time. Latest per head and
  target. Kept in the **show** (`<FocusObservation>` in `<Monitor>`, none
  written when there are none); recording never marks the show modified
  (a venue focus must not), so it is saved with the show next time.
  Deleting a fixture forgets its observations. An undone save keeps its
  observation (it was a real measurement).

Tests: `FloorFollow_Test::aTargetOnALightStandsOnItsTop`,
`::focusingToALightKeepsAnObservation`, `::observationsAreKeptWithTheShow`.

- **The fit** (`FocusFit::fit()`, `engine/src/focusobservation.*`, built
  2026-12-16): each observation, on the plot as it is now, implies one pair
  of offsets -- the sent pan and tilt with the mirrors undone
  (`AimSolver::intendedAngles()` with no offsets) less the angles that
  point the head's frame at the point (the inverse of `beamDirection()`),
  of the two ways a head reaches a direction the one nearer no offset. The
  fit is their mean (pans unwrapped round the first). Each point's miss is
  the distance across at the point between the beam the fitted offsets give
  its sent pan/tilt and the line to it; under `FocusFit::kAgreeM` (15 cm,
  6 in) everywhere the points agree. Read-only.
- **The focus report** ends with **Measured points**
  (`FocusReport::observationsHtml()`): light by light, each point (target,
  where, a light / by hand / a camera, when, missed by, red past kAgreeM)
  and the light's fit in words (`FocusReport::fitText()`). Not in the CSV
  (Lightwright's columns).

Tests: `::aFitFindsTheOffsetsThePointsAgreeOn` (a hung spot and a
mirrored floor mover), `::pointsThatDisagreeSayTheLightMoved`,
`::theFocusReportListsTheMeasuredPoints`.

- **Taking it** (`FocusFit::apply()`, the plot's right-click **Take
  Fitted Offsets (N points)**, `Monitor::takeFittedOffsets()`): only when
  asked; shown only when `changesOffsets()` (a twentieth of a degree or
  more). Refused in Operate, during a practice, and when the head's offsets
  are not the ones it was fitted against. `FocusFit::setHeadOffsets()` sets
  them as a focus save does (`ensureBase()` + `record()` with a venue
  applied); the undo step (`pushUndoCallback`) goes back through it too, so
  the venue's correction follows. Test: `::takingTheFitIsAskedForAndGuarded`.

Not yet: fitting the head's place or facing when the points disagree (with
three or more points the five unknowns are solvable; the plot is measured,
so a disagreement is shown, not fixed, for now).

## Phase 3: the bones for cameras (not built)

- `TargetFeed` (engine, thread-safe): `submit(targetId, worldPoint,
  timestampUs, confidence)`. While a feed is live and confident for the
  followed target, `FollowSpotMover` moves the subject toward it with the
  stick's own smoothing, the stick a trim on top; on loss it holds and the
  stick takes over, with a footer note.
- The same observation record a camera that sees beam spots will produce.
- A simple-camera reader is a later phase on top of it.
