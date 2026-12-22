# Heights from the stage deck, and house floors below it — design

*2026-12-19, owner's ask: "do we have a way to designate the actual stage
platform over the audience height? We normally measure from stage to rig, so
I don't want to have index 0 below that." Follow-up: venues differ (a raked
house, an orchestra pit, a flat floor with risers). Owner picked "build it for
0.7". Branch `claude/project-thread-u7qi2q`, off `next`.*

## 1. What was there

One zero, called "the floor". Every height (trusses, mounting heights,
targets, platforms) was measured from it, and none could go below it. Only a
no-light zone's bottom could be negative, for a pit. Nothing modelled the
house: a beam past the stage edge stopped at 0, in mid-air over the seats if
the house is lower; PWR-09 took the audience as everything downstage of the
stage edge below 3 m. A show that drew the stage as a raised platform made 0
the house floor, so trims read high by the deck's height. DanceHysteria draws
the stage as the bare floor (risers on it), so its 0 is already the deck.

## 2. The convention

Theatre drafting measures heights from the **top of the stage deck at the
plaster line on the centre line**: trims, boom heights, deck mounts. Lower
areas carry negative heights (a house floor −3' 6", a pit −8'). A raked house
is given as its height at the front row and at the back.

## 3. The design

- **0 is the stage deck.** Unchanged in storage (Z was already "above the
  stage floor"); the words change: "stage deck" where they said "floor" for
  0 (the Rig Overview's elevation line, Set Mounting Height, a target's Z,
  the apron's Height help).
- **House areas** (`engine/src/housearea.*`, `HouseArea`): a named floor
  rectangle (stage metres, axis-aligned) with a kind, **Flat**, **Rake** (a
  height at the edge nearest the stage and one at the back, linear between)
  or **Pit** (one height, named as a pit), and its height from the deck. The
  deck is wherever no area is; later areas lie on top of earlier ones (a pit
  cut into a house floor). Saved in the show (`<HouseArea>` in `<Monitor>`),
  written only when there is one: a show without one is byte-identical.
- **The ground** (`HouseGround`): `heightAt(x, y)` (0 on the deck),
  `lowest()`, and `rayHit()`: the first of the deck plane where no area is,
  an area's floor (sloped for a rake), and the vertical walls where an area's
  floor meets different ground beside it (the face of the stage seen from a
  lower house, a pit's sides). With no area, `rayHit()` is the z = 0 plane the
  views always used.
- **Standing on it.** `platformHeightAt()` starts from the ground, so every
  caller (targets, performers, area cover, the light map, focus) stands in
  the house without change; `platformBaseZ()` puts a riser whose centre is in
  the house on its floor. The plot's `floorHeightAt()` (target drags) too.
- **Beams.** The Rig Overview (`beamThrowUncached`), BeamLanding, a laser's
  scan window on the plot, the no-light-zone stops (Show Review and the
  plot's leaks) use `groundRayHit()`; a ray-march over `platformHeightAt()`
  (the plot's coverage) gets it for nothing. The Rig Overview's throw cache
  keys on the areas.
- **PWR-09/PWR-10.** With house areas, the audience is the areas and their
  eyes anything below 3 m above the floor under them (a rake's back rows are
  higher); with none, exactly as before.
- **Fields go below 0** down to `lowestGround()`: Set Mounting Height, a
  target's Z, a truss's Height Z (edit and add).
- **UI.** Add ▸ Add Scenery ▸ **House Floor…** (one entry, kind picked in the
  dialog; the Add menu's top level does not grow). A blue dashed `ZoneItem`
  (role House) under everything on the plot: its rectangle in Top, the space
  between its floor and the deck in Front and Side. Dragged by its outline or
  centre square (dz moves both heights), double-click or right-click to edit
  or delete; each one undo step (RigEditSession). The Rig Overview draws its
  floor and walls under the rig.

## 4. Decided (can change)

- In the show, not the venue file (as no-light zones). A touring show's
  house really belongs to the room; moving it to the venue is a follow-up.
- Rectangles only, axis-aligned; a rake slopes along Y (away from the stage).
- Towers and stands still stand at 0 wherever they are (they have no base
  height); a stand on a house floor is a follow-up.
- No "convert a raised main deck to 0" action: a show drawn that way keeps
  its 0. Follow-up if a real show needs it.

## 5. ROI

Owner's ask for 0.7, measured trims typed as measured: value 4 (every
venue with a lower house or a pit; safety check right in the house),
confidence 4, effort 2 (engine + one dialog + drawing) → 4 × 4 ÷ 2 = **8**.

## 6. Tests

`MonitorProperties_Test::houseAreaFloorsAndStacking`, `::houseAreasRoundTrip`,
`::platformsAndTargetsStandOnTheHouseFloor`,
`::groundRayHitFindsDeckHouseAndWalls`; `ShowReview_Test::pwr09UsesTheHouseFloors`;
`Monitor_Test::houseFloorsAreOnThePlot`.
