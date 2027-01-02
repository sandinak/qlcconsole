# Generator API Reference

A guide for writing **Generators** for this QLC+ fork — enough detail to
author new ones (including for an AI). Generators are small JavaScript files
that compute live DMX output for a scene, frame by frame. They are the
**single effect engine** for the Effect/looks workflow (the native C++ effects
were retired); a followspot, a colour chase, a position→intensity mapper are
all just Generators.

**Vocabulary:** a **Generator** is a `.js` file (the algorithm). An **Effect**
is a named configuration (Generator + pinned params) stored as a `.json` preset.
A **Look** is an assembled scene with colour/dimmer/Effect palettes stacked in
precedence order.

See `docs/design/POSITION_ARCH.md` for the position/followspot architecture that several of
these concepts (targets, convergence, followMode) come from.

---

## 1. Where Generators live & how they run

- **Location:** `resources/effectscripts/*.js`. On macOS the build copies them to
  `<build>/Resources/EffectScripts/` (the app reads `applicationDirPath()/../Resources/EffectScripts`).
  A user override dir also exists: `~/Library/Application Support/QLC+/EffectScripts`.
- **Loaded by:** `EffectScript` (`engine/src/effectscript.{h,cpp}`) parses and
  validates one file. `EffectScriptCache` scans the dirs. `EffectScriptRunner`
  ticks every live instance; `EffectInstance` builds the per-tick arguments and
  converts the returned intents to DMX.
- **When:** an instance exists for each **Effect palette** attached to a
  **running scene**. Scenes run in **both Edit (preview) and Operate** modes, so
  Generators tick in both. Tick rate is ~**50 Hz**.
- **Output priority:** Generator output is written through a GenericFader at
  `Universe::Override`, so it **layers on top of** the scene's own palettes and
  reliably wins LTP channels (pan/tilt). HTP channels (intensity) still max.
- **Editing a Generator:** re-run `cmake --build build` to refresh the copied file,
  then relaunch (Generators are loaded at startup).

---

## 2. Generator shape

A Generator is a `.js` file returning one `effect` manifest object:

```js
(function() {
    var effect = new Object;
    effect.apiVersion  = 2;                  // "API versions", below
    effect.name        = "My Effect";        // shown in the effect picker
    effect.description = "One-line tooltip";
    effect.notes       = "Longer help text shown in the look editor panel";
    effect.author      = "Your name";

    // ... manifest (sections 3) ...

    effect.tick = function(fixtures, inputs, palettes, params, state, data) {
        return fixtures.map(function(f) {
            return { /* intent — section 6 */ };
        });
    };

    return effect;
})()
```

The file must be a **pure expression** evaluating to the effect object (note the
trailing `()` with no semicolon issues). Standard JS is available; there is **no**
`require`, DOM, filesystem, or wall-clock — see Design Tenets (section 8).

---

### API versions

`effect.apiVersion` is the version of this API the script was written for. An
app with an older one refuses it ("it needs a newer qlcconsole") where it
would run it without what it asks for and light nothing. Say the lowest one
that has everything the script uses:

| Version | Release | Brought |
|---|---|---|
| 1 | 0.6 and before | Everything not named below |
| 2 | 0.7 | Manifest: `startPoint`, `runSteps`, `colourNames`, `mirrorPairs`, `playsPalettes`, `catches`, `floorFollow`. Fixtures: `ownStrobe`, `isLaser`, `mirrorOf`, `floorLevel`, `floorZ`, the tags `"laser"`, `"fixed"`, `"floor"` and `"strobe"`. Inputs: `_runs`, `_cycles`, `_ended`, `_seed`, `_timeRate`, `_dt`, `_startFrom` / `_startOrder` / `_startFar`, `_caught`. Answers: `mix`, `strobe`, `pattern`. Parameters: `tune`, `warnAbove`. |
| 3 | 0.8 | Manifest: `bounces`. Fixtures: the tag `"pointing"`. Inputs: `_bounce`, `_bounceEnd`, `_beams`. |

0.6 reads only whether there is a version at all, so it still runs a script
that says 2, without those.

**What is released stays.** People's shows, My Effects and the files they give
each other name a script, its settings, and an option by its number. So an
effect that shipped is not removed or renamed (`effect.hidden` takes it out of
the lists), a setting keeps its name (a better one lists the old in
`aliases`), its default and at least its range, and new options go at the end.
`EffectFile_Test::whatIsReleasedStays` checks that against
`engine/test/effectfile/promise.txt`.

**Adding to the API:** the first change after a release that brings something
new raises `EffectScript::ApiVersion` and adds a row here. Each new name goes
into `engine/test/effectfile/api.txt` with that version, and the scripts that
use it say it. `EffectFile_Test::aScriptSaysTheApiItUses` fails until they do.

Some of version 2 is there for one effect each, and the work is done in the
app, not in the script: `playsPalettes` (Palette Steps), `catches` (Catch),
`floorFollow` (Followspot), `mirrorPairs` (Fire Spread, Spell Spread) and the
number answers (`__packedAnswers`). They stay for as long as those effects do,
but may grow with them: a script of your own is better off with the rest.

## 3. Manifest fields

All manifest fields are optional except `name` and `tick`. Declaring a field is
how it shows up in the look editor and how the host knows what to inject.

| Field | Type | Purpose |
|---|---|---|
| `apiVersion` | int | The API version it was written for (see [API versions](#api-versions)). The newest is `3`. |
| `version` | int | Generator content version (default `1`). Bump when you change params/behaviour so Effects (presets) authored against an older version can be reasoned about. |
| `name` | string | Display name in the effect picker. |
| `hostSpread` | string | The script takes the **host's spread** (the look editor's Spread row): when `inputs._spread` is true it reads each fixture's `phase` instead of working out its own offset. The value names the script's own params the host spread stands in for, comma-separated (`"spread,reverse"`); the look editor hides them while it's on. `""` if it has none. |
| `spreadLeads` | string | With `hostSpread`: which end of the phases the script plays first, so the Spread row's Direction names the way its wave really runs. `"last"` (the default): it **adds** `phase` to its time, so the largest phase is ahead. `"first"`: it **takes it off** (`t * speed - f.phase`), as Wave and Sweep do. `"none"`: the phase is a place, not a moment (Fan, Stage Shape). `SpreadLayer_Test` plays every shipped script and checks it. |
| `playsPalettes` | bool | The script plays the look's **palettes themselves** (Palette Steps): each fixture gets `look`, every Colour palette under the effect as that head shows it as a layer's Colour, with its white, amber and UV and its gels matched to the head's LEDs. What it answers is the head's colour, so a black answer is dark, not "no colour": the layer's own colour doesn't show through. Without it, `palettes.look.colors` (r, g, b) is all a script gets. |
| `cycleParam` | string | The script is a **wave**: names the param that sets its cycles per second (per beat on a speed master), e.g. `"rate"`. Run Once or N times, the host plays whole cycles at that rate -- `inputs._time` stops exactly on the end of the last one, so the wave ends where it began (a sine Breathe on its floor) -- and the look editor's Length is one cycle (it sets the param to 1 / length). Omitted: a run lasts the cue's time or the set Length. |
| `runSteps` | object | The script plays in **steps**, each whole in itself (a zip, a flash): `{ rate, timing, division, perBeat }` names the params for its steps a second, whether it is on the beat (0 = on it) and how often, and lists the steps a beat for each `division`. A matrix script on `MATRIX.clock()` uses `MATRIX.runSteps()`. Run Once or N times with its Length on auto, the host plays that many steps from the moment it starts: `inputs._time`, `_beat`, `_beatCount` and `_beatPos` count from there and stop at the end of the last, and `inputs._runs` is how many. The script shows nothing outside them (`MATRIX.clock().off`). A set Length plays for that time instead. Matrix Zips and Matrix Strobe use it. |
| `targetDistance` | bool | The script spreads **out from a point**: each fixture gets `fromTarget`, how far it stands from the look's Aim target on the floor (metres; centre stage when the look has no Aim; each pixel of a pixel fixture by its own place), and inputs carry `_fromTargetFar` (the farthest head's) and `_targetAimed` (an Aim target was found). Worked out only when the heads, where they stand or the target change. Fire Spread and Spell Spread use it. |
| `startPoint` | bool | The script measures from **where it starts, which may be walking**: the look's Aim target where it stands now (a follow spot on it, a recorded move), centre stage when the look has no Aim. Not a property a head, as `targetDistance` gives, but blocks of numbers, so a big rig can follow a moving person fifty times a second: `inputs._startFrom` (each head's distance on the floor, metres), `_startOrder` (the heads nearest first, to look only at those a front is on), `_startFar` and `_targetAimed`. The blocks are made new when the start or the heads move and never changed: keep the one a wave set out with and it stays where it was. The layer page offers **Starts from**, as it does for `targetDistance`. Ring uses it. |
| `colourNames` | string[2] | What the effect calls its first and second colour, e.g. `["Ring", "Tail"]`: the layer page shows a button for each, always, and picking one gives the effect that colour of its own. |
| `floorFollow` | bool | The script brings up the **floor lights under the look's Aim target** (the follow spot's subject; `FloorFollow`): the fixture type `"floor"` lets through lights that cannot point and stand in or on what people walk on (a riser or step, a deck, the floor), only while the look's `floorLights` is not 0, and each such cell gets `floorLevel`, 0..1, from its floor distance to the target by `floorLights` and `floorRadius` (cm). A pixel fixture's heads each by their own place. Worked out again when the subject, the heads or the settings change. `followspot.js` uses it. |
| `catches` | bool | The script answers **moving lights' beams, or a person** (`LightCatch`, docs/design/CATCH.md): each tick it gets `inputs._caught`, how much of a beam is on each head and its colour, and `inputs._dt`. The host reads two of the script's own parameters: `catches` (0 the beams of the layer's moving lights, as 1 when it has none; 1 every one in the show that moves, not a parked wash; 2 the layer's Aim target, a person) and `reach` (percent of each light's own pool). What it answers as `dimmer` or `level` is a share of the light's level as that fades with its cue, never part way over it. Use it with the fixture type `"fixed"`. `catch.js` and `catch-color.js` use it. |
| `bounces` | bool | The script passes **one beam from light to light** (`BounceRoute`, docs/design/BOUNCE.md): the host works out which light can put its beam on which and the way round them, and each tick hands over `inputs._bounce`, `inputs._beams`, `inputs._dt` and, for a run that ends with an Aim on the layer, `inputs._bounceEnd`. The host reads three of the script's own parameters: `path` (0 another way every round, 1 the same one), `house` (1: a beam may come down in the house) and `pattern` (which way round; 0 the effect's own). What it answers as `dimmer` or `level` is a share of the light's level as that fades with its cue, as with `catches`; a head that was dark as the cue came in goes to its first place at once. Use it with the fixture type `"pointing"`. `bounce.js` uses it. |
| `floorPlace` | bool | The script sweeps **in from a side of the stage**: each fixture gets `floorX` and `floorY`, where it stands on the floor (metres; +X stage left, +Y downstage; each pixel of a pixel fixture by its own place), and `floorZ`, how high it is (metres, up), and inputs carry `_floorBox` (`{x0, y0, x1, y1, z0, z1}`, the heads' extent). Worked out with `targetDistance`'s distances, only when the heads or where they stand change. Spell Spread's From and Mirror Ball's spots use it. |
| `mirrorPairs` | string | The name of one of the script's params. While that param is on (0.5 or more), each fixture gets `mirrorOf`: the index of the fixture standing in its place across the target's line up- and downstage (centre stage without a target), or -1. Partners are the same kind of head, on opposite sides, within 1 m of each other's mirrored place. Worked out with `targetDistance`'s distances. Fire Spread and Spell Spread's Edge Match use it. |
| `cueTime` | bool | The script reads the **cue's time** as `inputs._cueTime` (seconds): the look's Length when set, else the chase step or Show Tree cue it plays in (its fade in when the cue waits for Go), else `naturalDurationMs`. For a looping effect whose opening fits the cue (Fire Spread's Spread over: The cue's time). |
| `endsWhenDone` | bool | Run **Once** with **At the end: Hold** and its Length on auto, the run ends when the script sets `state.done` (true once it has finished), not at the cue's time; At the end: Hold then keeps that frame. A set Length, N times, or Loop are as ever. Fire Spread sets `state.done` once the fire has reached every head and settled. (A `lifecycle: "oneshot"` script may also end early on `state.done`, but never later than its run length.) |
| `description` | string | One-line tooltip. |
| `notes` | string | Long help shown in the editor panel. |
| `author` | string | Credit. |
| `fixtureTypes` | string[] | Capability tags the effect targets: `"moving"`/`"mover"`/`"pantilt"`, `"rgb"`/`"rgbw"`/`"color"`, `"dimmer"`, `"shutter"`, `"colorwheel"`, `"freerotate"` (a head that turns endlessly on pan or tilt — see `fixture.spin`; filed under **Position**). `"laser"` (a laser or star projector: a Laser definition, or a fixture whose model says laser, `FixtureRest::drivesAsLaser()`). `"floor"` (with `floorFollow`: the floor lights under the Aim target, see `floorLevel`). `"fixed"` (a light that cannot point, never a laser, a flame, a hazer, a curtain or a relay: `LightCatch::catches()`): on its own, all of them; beside other tags, those of them that match one. `"pointing"` (a light that points, never a laser, a flame or a hazer: `BounceRoute::passes()`): on its own, all of them; beside other tags, those of them that match one. The host **filters** the scene's fixtures to those matching at least one tag. Empty/omitted = all fixtures. `"matrix"` matches no fixture by itself: it files the effect under the browser's **Matrix** tab (give it beside the real tags, `["matrix", "rgb", "dimmer"]`). |
| `hidden` | bool | Not offered in any list; looks that use it still play. |
| `requires` | string[] | Helper libraries from `effectscripts/lib/` evaluated before the script: `"wled"` (the WLED ports' segment and maths), `"matrix"` (`lib/matrix.js`: the canvas, each head's place on it or in its own box, the shared white-pixel setting, repeatable hash/noise and the beat clock — the matrix effects are built on it; `MATRIX.scoped(cv, fixtures, inputs, params, state, MATRIX.cycle(...), draw)` gives an effect the three scopes, Whole canvas / Each box / Each box staggered, from `MATRIX.SCOPES` and `MATRIX.staggerParams()`), `"fire"` (`lib/fire.js`: Firelight's flame, `FIRE.flame(t, seed, speed)`, and its colours, `FIRE.colour(flame, coolness, intensity)`; for thousands of heads, `FIRE.phases(seeds)` once, `FIRE.clock(t, speed)` a tick and `FIRE.flameAt(phases, i, clock)` a head; Firelight and Fire Spread burn with it), and `"spread"` (`lib/spread.js`: a front that reaches each head in turn -- `SPREAD.seconds(params, inputs)` its length from Spread Over / Spread Time / `_cueTime`, `SPREAD.front(inputs, from)` each head's share of the way out from the Aim target or in from a side, `SPREAD.arrival(frac, i, seed, spread, edge)` when it is reached with a ragged Edge, `SPREAD.arrivals(fixtures, inputs, from, seed, spread, edge, state)` every head's, kept in `state` until `_placesBuilt` or the settings change, `SPREAD.light(f, colour, level, levelled, wheel)` what each kind of head shows, `SPREAD.dark(f)` each kind held dark; `SPREAD.ring(behind, width, soft)` how lit a light is as a ring of light passes over it; Fire Spread, Spell Spread and Ring share it). |
| `dataChannels` | string[] | Real-time host data channels to subscribe to (e.g. `["joystick"]`). Arrive as `data.<name>` each tick. |
| `inputs` | InputDef[] | Named 0..1 control slots (joystick axis, MIDI CC, OSC…). |
| `palettes` | PaletteDef[] | Named palette references the host resolves and injects as `palettes.<name>`. |
| `targets` | TargetDef[] | Named stage-target references; host injects per-fixture aim as `fixture.aimAt[name]`. (Followspot no longer uses this — it reads the scene's look implicitly via `fixture.sceneTarget`.) |
| `parameters` | ParamDef[] | User-editable params shown in the look editor. |

```js
effect.inputs = [
    { name: "x", description: "Pan axis",  defaultValue: 0.5 },  // 0..1, default 0.5
    { name: "y", description: "Tilt axis", defaultValue: 0.5 }
];

effect.palettes = [
    { name: "color",  type: "Color",  optional: true },   // type = a QLCPalette type
    { name: "dimmer", type: "Dimmer", optional: true }
];

effect.targets = [
    { name: "center", description: "Aim point", optional: true }
];

effect.parameters = [
    { name: "speed", description: "Scale", min: 0.1, max: 3.0, defaultValue: 1.0 },
    // warnAbove + warning: over that many a second (at the speed it plays) the
    // editor and the cue's effect rows say the warning:
    { name: "rate",  description: "Flashes a second", min: 0.5, max: 10, defaultValue: 3,
      warnAbove: 3, warning: "Over 3 a second: post a strobe warning" },
    // 'values' present → integer-index dropdown:
    { name: "mode",  description: "Mode",  defaultValue: 0, values: ["A", "B", "C"] },
    // type:"path" → XY drawn-path widget; value is a JSON array [[x,y],...] of 0..1 pairs:
    { name: "path",  description: "Movement path", type: "path" },
    // type:"direction" → compass widget; value is a screen bearing in DEGREES
    // (0 = left→right, 90 = top→bottom, …) that previews the look's colours.
    // Project floor positions with px = pos.x, py = -pos.y (stage +y is upstage
    // = screen up) so it reads WYSIWYG against the 2D Monitor:
    { name: "angle", description: "Gradient direction", type: "direction", min: 0, max: 360, defaultValue: 0 },
    // type:"text" → a text box in the look editor; the value is a string, and
    // a string defaultValue is what the box (and params.<name>) start with:
    { name: "text", description: "The words to show", type: "text", defaultValue: "HELLO" },
    // type:"image" → Choose…/Clear in the look editor; the picture (a still or an
    // animated GIF, up to 2 MB) is kept IN the look as a data URI and arrives
    // decoded (see params below):
    { name: "image", description: "The picture or GIF", type: "image" },
    // unit:"cm" → a length, kept (and handed to tick) in centimetres; the look
    // editor shows and takes it in the unit Settings → Units picks (5' 7"):
    { name: "personHeight", description: "Height", unit: "cm", min: 50, max: 250, defaultValue: 170 },
    // 'aliases' = former names for this param. A stored value under an old name
    // maps to this one, so renaming a param doesn't break saved looks/Effects:
    { name: "rate", description: "Cycles/sec", aliases: ["speed"], min: 0, max: 20, defaultValue: 1 },
    // unit:"°" → an angle, shown with a degree sign.
    // 'activeWhen' = the row only counts while other params have (is) or
    // haven't (not) these values; the look editor greys it otherwise and
    // says why ("Set by Framing: Waist Up"). Every condition must hold:
    { name: "beamAngle", description: "Beam angle", unit: "°", min: 0, max: 90, defaultValue: 0,
      activeWhen: [{ param: "framing", is: [0] }, { param: "sizeOnSubject", is: [0] }] }
];

effect.dataChannels = ["joystick"];
```

---

## 4. The tick function

```js
effect.tick = function(fixtures, inputs, palettes, params, state, data) { ... }
```

Called every ~50 Hz tick while the scene runs. It is a **pure function** of its
arguments (sections 5) and **returns an array of intents** (section 6), **one
entry per fixture, in the same order as `fixtures[]`**.

---

## 5. Arguments

### `fixtures` — array of fixture descriptors

One object per (filtered) fixture in the scene. Fields:

| Field | Type | Notes |
|---|---|---|
| `id` | int | Fixture id. |
| `head` | int | Head index (0 = single-head). |
| `name` | string | The fixture's name, for a script that works by how a rig is named ("DS1 #3", "CS2t1" — see `step-test-pattern.js`). |
| `heads` | int | How many heads the fixture has (a 64-pixel strip: 64), so a pixel script knows a strip's length. |
| `panRange` | number | Pan travel in **degrees** (from physical, default 360). |
| `tiltRange` | number | Tilt travel in **degrees** (default 270). |
| `hasPanTilt` | bool | Has pan and/or tilt channels. |
| `hasRGB` | bool | Has additive R **and** G **and** B — the whole **fixture**'s (every head of a box with RGB and white pixel rows says yes). |
| `headRGB` | bool | **This head** has additive R, G and B. |
| `headWhite` | bool | **This head** has a white emitter. A box of RGB rows and white rows (the Warmdance XL-450's 165ch mode) has heads that are one or the other: send a white head only `w`, an RGB head no `w` (on a head with no white, `w` is made of its R, G and B, and a `w` of 0 there blacks out its colour). |
| `hasColorWheel` | bool | Has a colour wheel channel. |
| `hasDimmer` | bool | Has a master/intensity dimmer: a channel that sets the level, not a white, amber or UV emitter (an RGBW wash with no dimmer says no). |
| `hasGobo` | bool | Has a gobo channel. |
| `hasShutter` | bool | Has a shutter/strobe channel. |
| `pos` | `{x,y,z}` | 3-D rig world position in **metres** (`{0,0,0}` if unplaced). |
| `phase` | number | Where this head is in the effect's cycle, in **cycles**, from the host's spread (amount × its place along the chosen axis, direction, wings and blocks). 0 when the spread is off. Use it as the offset you'd otherwise compute from `i / n`: `t * rate + (inputs._spread ? f.phase : i * spread / n)`. |
| `look` | array | Only with `playsPalettes`: one `{r, g, b, w, a, uv}` (0-255) for each colour of `palettes.look.colors`, in that order, for this head. `w`, `a` and `uv` are there only for an LED the head has (a white-only head has `w`). Answer the ones it gives you. |
| `fromTarget` | number | Only with `targetDistance`: how far the head stands from the look's Aim target (centre stage without one), on the floor, in metres. A pixel fixture's heads each by their own place. |
| `mirrorOf` | number | Only while the param `mirrorPairs` names is on: the index of this head's partner across the target's line, -1 without one. |
| `floorLevel` | number | Only with `floorFollow`, and only on a floor cell: how far up it comes for where the subject stands, 0..1 (1 within `floorRadius`, 0 by twice it). |
| `floorX`, `floorY`, `floorZ` | number | Only with `floorPlace`: where the head stands on the floor, in metres (+X stage left, +Y downstage), and how high it is (`floorZ`, metres up). A pixel fixture's heads each by their own place. |
| `switches` | bool | The fixture only switches on and off: a relay (its Switch output rule) or a silk flame (its fan is on a relay). A level between none and full chatters it: send `dimmer` 0 or 1. |
| `ownStrobe` | bool | The light has a strobe of its own (a strobe channel, or a strobe range on its shutter): it takes the `strobe` answer. |
| `isLaser` | bool | A laser. An effect that lets lasers through must never raise their level. |
| `ended` | bool | A wave with the host's spread, run Once or N times: this head has played its cycles. |
| `grid` | `{col,row,cols,rows}` | Cell coords for **pixel-style / matrix effects** (ripple, comet, plasma, RGBScript ports). `col,row` = this fixture's cell; `cols,rows` = grid size. Sourced from the fixture group's **head layout** (the same map RGB Matrix uses) when the scene targets a single laid-out group; with no laid-out group, a fixture that is a grid of its own (its head map, or its definition's layout: an XL-450 is 15 × 5) is laid out as that grid, fixtures side by side; otherwise the fixtures are a **1-D strip** in list order (`cols = N, rows = 1, row = 0`). Always present, so an effect can render on a grid unconditionally — a 1×N strip is just the degenerate case. |
| `aimAt` | `{ <slot>: {pan,tilt,reachMargin, blocked,blockedBy,blockedKind,blockedAt,clearance} }` | Per-fixture aim **degrees** toward each bound `effect.targets` slot, with the same reach and [line-of-sight](#line-of-sight) fields as `sceneTarget`. Empty object per slot when unbound/unsolvable. |
| `sceneTarget` | `{x,y,z, pan,tilt}` | The scene's **own Aim look** (implicit target). **Present only when the scene carries an Aim look.** `x,y,z` = the target's **world location** in metres (shared by all fixtures) — centre a shape/formation on it and return world-space aim intents (`aimX/aimY/aimZ`). `pan,tilt` = this fixture's pre-solved aim **degrees** at the target (subject-height biased; present only with usable rig geometry) — the followspot defers to the host's converged aim when these are present. With them: `reachMargin` (degrees to spare before a pan/tilt limit; negative = it cannot point there), `distance` (metres to the subject), `level` (how flat the throw comes in: 1 straight on, toward 0 from overhead -- a beam stretches down an upright body by 1 / level), `height` (a Person's own height in metres, 0 for other kinds), `beamWidth` (the followspot only: the width wanted on the subject from this head, metres, 0 for none -- the host's FollowSpotFraming, the pad's change in it), and the [line-of-sight](#line-of-sight) fields `blocked`, `blockedBy`, `blockedKind`, `blockedAt`, `clearance`. |
| `spin` | `{pan, tilt}` | **Free (endless) rotation**, per axis, as this head's definition gives it — absent when the head can't spin on either. Each axis present only when it can: `{reverses, band, rpm}` — `reverses`: it goes both ways round; `band`: it spins on the channel that points it (a Junman two-arm beam's 128-255), so it stops by pointing (send `pan`); `rpm`: `[slowest, fastest]` revolutions per minute when the definition says, else absent. Ask for a spin with the `panSpin` / `tiltSpin` intents. |
| `lastSpot` | `{pan,tilt}` | Pan/tilt **degrees** where this fixture's beam was left by the previous Operate tick (possibly a different scene). Absent if no prior position. Enables `followMode = lastPosition` handoffs. |

#### Line of sight

Whether anything solid on stage stands between this head's beam and the
point it is aimed at — a closed drape, a wall, a riser, a tower; the kinds
the stage counts (Lighting Studio → Show → Line of sight). The head's own
mount never blocks it. Present on `sceneTarget` and on each `aimAt` slot
whenever `pan`/`tilt` are.

| Field | Type | Meaning |
|---|---|---|
| `blocked` | bool | Something is in the way. |
| `blockedBy` | string | Its name (`"Main drape"`, `"Riser 2"`); `""` when clear. |
| `blockedKind` | string | `"drape"`, `"wall"`, `"platform"`, `"tower"`, `"truss"`, `"pipe"`, `"stand"`; `""` when clear. |
| `blockedAt` | number | Metres from the head to where the beam stops (to the aim point when clear). |
| `clearance` | number | Metres the beam clears the nearest solid feature by — negative when blocked (how far in from the blocker's edge). Capped at 2. A soft margin: fade as it drops below, say, 0.3. |

The host does no dimming for a script: fade on `blocked` yourself, writing
`dimmer` only while fading so the look keeps its dimmer otherwise (as
`followspot.js`'s **Fade When Blocked** does).

### `inputs` — control values

Each declared input slot as a **0.0–1.0** float (or its `defaultValue` when
unbound). Plus host-injected timing, always present:

| Key | Meaning |
|---|---|
| `inputs.<name>` | declared input slot value, 0..1 |
| `inputs._time` | seconds since the scene started |
| `inputs._beat` | 0.0–1.0 sawtooth phase within the current beat — of the app's one beat clock, so every effect is on the same beat |
| `inputs._bpm` | current tempo, may be fractional (0 = no clock) |
| `inputs._beatCount` | whole beats since this effect started |
| `inputs._beatPos` | the beat clock's running count; its fraction is `_beat` |
| `inputs._timeRate` | how far `_time` runs in a second: beats a second on a speed master, else the effect's own rate |
| `inputs._runs` | a wave (`cycleParam`) or a stepped script (`runSteps`) run Once or N times: how many cycles or steps it plays; 0 = it loops, or runs for a time |
| `inputs._cycles` | the cycles such a run has played so far, from 0 wherever a speed master's beat was |
| `inputs._ended` | true on such a run's last frame, the one Hold keeps |
| `inputs._seed` | which effect this is (its palette's id): the same for its preview and on stage, another for another look's effect. Seed a pattern of the effect's own from it (Matrix Veins' Pattern 0); absent in the effect browser's preview |
| `inputs._fade` | how far in the effect is, 0..1: its fade in and out (the look's or the Show Tree's), 1 while it plays full. An effect whose output can't be mixed part way — a spin speed — eases itself by it |
| `inputs._spread` | true when the look's host spread is on (see `hostSpread`, `fixture.phase`) |
| `inputs._spreadAmount` | the host spread's amount in cycles, for an effect that lays heads out by it rather than offsetting time (`f.phase / _spreadAmount` is 0..1 along the spread) |
| `inputs._fromTargetFar` | only with `targetDistance`: the farthest head's `fromTarget` (0 when every head is on the point) |
| `inputs._targetAimed` | only with `targetDistance` or `startPoint`: true when the look has an Aim target, false when the heads are measured from centre stage |
| `inputs._startFrom` | only with `startPoint`: an `ArrayBuffer` to read as `new Float32Array(inputs._startFrom)`, each head's distance from the start in metres, in the order of `fixtures` |
| `inputs._startOrder` | only with `startPoint`: an `ArrayBuffer` to read as `new Int32Array(inputs._startOrder)`, the heads' indexes, nearest first |
| `inputs._startFar` | only with `startPoint`: the farthest head's distance (0 when every head is on the start) |
| `inputs._caught` | only with `catches`: an `ArrayBuffer` to read as `new Float32Array(inputs._caught)`, four numbers a head in the order of `fixtures`: how much of a moving beam (or of the person) is on it, 0..1, and the beam's colour, r g b 0..1 at full |
| `inputs._bounce` | only with `bounces`: the way round, one object as long as it is the same one. A **light** is a fixture, or one arm of a fixture whose arms point on their own. `built` a number that goes up with every new route; `of` each cell's light in the order of `fixtures` (-1 none); `at` x, y, z of each light (metres), one after another; `has` whether each light has a turn; `turn` the light of each bounce, in order, each shining on the next one's, and from the last to the first again; `travel` the ms that light's head may need to get there from its turn before |
| `inputs._beams` | only with `bounces`: an `ArrayBuffer` to read as `new Float32Array(inputs._beams)`, four numbers a light: the way its head really points by now (x, y, z) and the cosine of how far off its aim still counts as there; all 0 when nobody knows (it is where it was sent) |
| `inputs._bounceEnd` | only with `bounces`, in a run that ends, with an Aim on the layer its last light can reach: `[x, y, z]` of the Aim target, where the last bounce goes |
| `inputs._dt` | only with `catches` or `bounces`: seconds since the last tick, real time whatever the speed master does (0 on the first) |
| `inputs._cueTime` | only with `cueTime`: the cue's time in seconds (see `cueTime`) |
| `inputs._floorBox` | only with `floorPlace`: `{x0, y0, x1, y1, z0, z1}`, the extent of the heads' `floorX` / `floorY` / `floorZ` (metres) |
| `inputs._placesBuilt` | only with `targetDistance` or `floorPlace`: a count that changes exactly when `fromTarget` / `floorX` / `floorY` are worked out again, so a script can keep what it works out from them (when each head is reached) in `state` until it does |

When the effect runs on the main clock or a **speed master** (the look
editor's Speed, or its look, chase step, chase or collection), the clock
above is that master's and **`inputs._time` counts its beats instead of
seconds**: a script computing `phase = _time * rate` then runs `rate`
cycles per beat, locked to the master's beat, and stands still while the
master is paused. Off a master `_time` is seconds since the effect started,
as always.

### `palettes` — resolved palette references

For each declared `effect.palettes` slot, a flattened value object (or empty):

| Palette type | Shape |
|---|---|
| `Color` | `{ r, g, b }` (0..255) |
| `Dimmer` | `{ dimmer }` (0..1) |

**The look is the data source (auto-bind).** A slot is filled in this priority:

1. **Explicit binding** — if the user dragged a palette onto the slot, that wins.
2. **The look, in precedence order** — otherwise an unbound `Color` slot is
   auto-filled from the scene's own **Color** looks (the palettes the user
   stacked in the Looks list), and an unbound `Dimmer` slot from the look's
   master **Dimmer**. Colour slots claim look colours in declaration order:
   declare `color1, color2` and a look of *Red, Blue* gives `color1 = Red`,
   `color2 = Blue` with **no binding required**.
3. **Empty** — if neither applies, the slot is an empty object and your script
   falls back to its own default (`palettes.color1.r === undefined`).

This means a creator assembles a look and effects consume it; binding slots are
optional per-slot overrides, not a setup step. Prefer reading the look over
hard-coding colours in the script.

`palettes.look` exposes the whole ordered look for effects that want more
colours than they declare slots for (e.g. an N-way spread):

| Key | Shape |
|---|---|
| `palettes.look.colors` | `[{ r, g, b }, …]` — every Colour look, **precedence order** |
| `palettes.look.dimmer` | `0..1` — the look's master dimmer (`1.0` if none) |
| `palettes.look.ownColors` | how many of `colors` are the effect's own (Colour looks under it in the list), absent when none: the layer does not show those, so an effect that leaves a head to the layer has to show them itself (Color Catch) |
| `palettes.look.ownDimmer` | `0..1` — the effect's own Dimmer look (one under it in the list), absent when it has none. A script that reads `palettes.look` takes its colours itself, so the host no longer adds that Dimmer to its intents: apply it yourself (Fire Spread does). The look's own Dimmer (above the effects) the host still applies |

### `params` — user parameter values

`params.<name>` — scalar number for normal/dropdown params (dropdowns give the
**integer index**). `type:"path"` params arrive as a JS array of `[x,y]` pairs
(0..1). `type:"text"` params arrive as a **string** — what was typed in the
look editor, else the parameter's string `defaultValue`. `type:"image"`
params arrive as `null` (no picture yet) or an object decoded once by the
host: `{ name, width, height, frames, delays, totalMs, key }` — `frames` an
array of ArrayBuffers of `width × height × 4` RGBA bytes (premultiplied, so
transparent is black; wrap one in `new Uint8Array(...)`), `delays` each
frame's ms (0 for a still), `key` the same for the same picture (cache by
it). The object is the same from tick to tick until the picture changes.

### `state` — persistence

A plain object that **persists across ticks** for this instance and is **reset
on scene start**. Use it for accumulators (velocity setpoints, phase, strobe
cycle). It is the only mutable carry-over; everything else is recomputed.

### `data` — real-time channels

For each subscribed `effect.dataChannels` name, `data.<name>` is an object. The
host-provided **`joystick`** channel:

| Key | Meaning |
|---|---|
| `data.joystick.pan` | pan axis 0..1 (0.5 = centre) |
| `data.joystick.tilt` | tilt axis 0..1 |
| `data.joystick.sensitivity` | global sensitivity (device/I-O Manager) |
| `data.joystick.deadzone` | global deadzone (fraction; default 0.05) |

The host-provided **`midi`** channel (live note state from any patched MIDI
input; declare `dataChannels: ["midi"]`):

| Key | Meaning |
|---|---|
| `data.midi.velocity` | `[128]` last-struck velocity per note (0–127) |
| `data.midi.held` | `[128]` bool — is the key physically down |
| `data.midi.sustain` | bool — sustain pedal (CC64) |
| `data.midi.lastNote` | last note struck (−1 if none) |
| `data.midi.lastVelocity` | velocity of the last note struck |
| `data.midi.noteOnCount` | bumped on every fresh note-on (diff it to detect new strikes) |

`velocity` is the value captured at the last strike (kept after release as the
decay reference); `held` tells you if the key is still down. Do your own
attack/decay in `state` (see the shipped `midi-keys`/`midi-flash`/`midi-puddles`/
`midi-comet` effects). Note reactivity is opt-in and gated on `data.midi` being
present, so an effect is safe when no MIDI is connected.

The host-provided **`audio`** channel (live spectrum from the shared audio
capture; declare `dataChannels: ["audio"]`). Subscribing turns the capture
**on** (and unsubscribing off), so only pay for audio when an audio effect runs;
it needs an audio input assigned in Inputs/Outputs:

| Key | Meaning |
|---|---|
| `data.audio.bands` | `[16]` spectrum magnitudes 0..1, low→high frequency |
| `data.audio.level` | overall volume 0..1 |
| `data.audio.peak` | loudest band 0..1 |

Present only while an audio input is delivering; guard on `data.audio` so the
effect is dark-safe with no audio (see the shipped `audio-spectrum`/`audio-vu`).

---

## 6. Return value — intents

Return **one object per fixture**, same order as `fixtures[]`. Each may contain
any of the keys below. **An omitted key means "don't touch"** — the scene's own
palette retains that channel. Return `{}` to drive nothing for a fixture.

| Key | Units | Effect |
|---|---|---|
| `pan` | degrees (0..panRange) | Pan position. Converted via the fixture's pan range → DMX (16-bit aware). |
| `tilt` | degrees (0..tiltRange) | Tilt position. |
| `aimX`,`aimY`,`aimZ` | metres (absolute world) | **World-space aim.** Give `aimX`+`aimY` (and optional `aimZ`, default 0) and the host solves this fixture's pan/tilt with the shared **AimSolver** — the same rig geometry the Aim palette uses, so the beam points the same way in Edit and Run. Lets every head converge on its **own** stage point (e.g. a different point on a shape's outline). Needs the fixture placed in the 2D Monitor; unsolvable fixtures are skipped. Explicit `pan`/`tilt` override this if both are present. |
| `panSpin`, `tiltSpin` | -1..1 | **Free rotation** (heads with `fixture.spin`): > 0 clockwise, < 0 counter-clockwise, its size from the slowest the head goes (just above 0) to its fastest (1); **0 stops it** (the definition's stop value; a `band` head has none: send `pan` to point it). The host finds the channel and the DMX in the head's own capability ranges (`FreeRotation`, engine/src/freerotation.h): a channel of its own or a band on the pan channel, slow-to-fast or fast-to-slow, presets or the words of the definition. A head that only goes one way goes that way. Written whole, never mixed part way during a fade (`DmxWrite::snap`). Gobo and prism rotation are never touched. |
| `pattern` | int (0-based) | **A laser's pattern** (`fixtureTypes: ["laser"]`): the index-th selectable pattern on its pattern channel -- the first channel named for its patterns ("pattern", "graphic", "figure", "shape"), else a gobo wheel -- skipping "off", "blackout", "sound", "music", "auto" and "random" slots, round again past the last (`EffectInstance::patternSlots()`). Only the pattern channel is written: the laser's on/off, colour and size stay with the scene, and a hazardous laser still needs its hold. Laser Pattern Chase uses it. |
| `strobe` | flashes a second | **The light's own strobe**, at the nearest speed its definition has (`StrobeRange`). Written whole, never faded, and put to steady when the effect stops sending it. Ignored by a light with none (`fixture.ownStrobe`). |
| `dimmer` | 0.0–1.0 | Master intensity channel. |
| `level` | 0.0–1.0 | On a head with no dimmer channel, and only without `dimmer` or a colour in the same intent: each of the head's emitters is **what is under the effect** (the cue, a layer below, the look's own colour) times this. It brightens and dims the colour already there: an emitter at 0 stays at 0, no white is added. Spotlight Chase uses it on a wash with no dimmer when the look gives it no colour. |
| `mix` | 0.0–1.0 | **How far this answer goes over what is under it**: 0 none of it (nothing is written), 1 all of it, between them that much of the way from the cue to the answer's colour and level. For light that passes over a stage and leaves it as it was (Ring). With it, `dimmer` is a level of its own and not a share of the look's. On a light with a dimmer the colour runs a little ahead of the level, so one that was dark comes up in the right colour. Heads that share one dimmer (a bar of pixels) each get their own `mix`: the host works out every head's light from its colour and the dimmer as it then is, so the heads left alone look as they did (`SharedDimmer`, engine/src/shareddimmer.h). Strobe, spins and a colour wheel's slot mean nothing part way and are written whole; at 0 a wheel's slot is still written, so it can turn before its light comes up. Leave `mix` out for an answer that is all there, as every other effect does. |
| `r`,`g`,`b`,`w`,`a`,`uv` | 0–255 | Additive colour channels (Red/Green/Blue/White/Amber/UV). If `r/g/b` are given but the fixture has **no** additive RGB, the host falls back to the **closest colour-wheel slot**. |

> Units recap: **degrees** for angles, **0..1** for normalized levels, **0..255**
> for colour components — symmetric with what you read (`f.sceneTarget.pan` is
> degrees, `palettes.dimmer.dimmer` is 0..1, `palettes.color.r` is 0..255).

> Note: `gobo`/`shutter` appear in the fixture `hasGobo`/`hasShutter` flags but
> are **not yet wired** as intent keys in the host's intent parser. Adding a new
> intent key is a small, backward-compatible host change (`EffectInstance::parseIntents`).

### Answers as numbers

A script over a big rig (thousands of heads) may answer with **one block of
numbers** instead of an object per head, when the host reads them that way:
the global `__packedAnswers` is `true` then (the playing effect's host; a
preview, the Effect Browser or Lantern Pixels may not, and get objects).

```js
// { keys: [...], values: Float64Array(heads * keys.length) }
return { keys: ["r", "g", "b", "w", "dimmer"], values: v };
```

A row a head, in `fixtures[]` order, a column a key from the table above, in
`keys` order. **NaN means the key is not given** (an omitted key); a row all
NaN is `{}` (drives nothing). Numbers only: the same values an object would
carry. `lib/spread.js` has the writer Fire Spread uses: `SPREAD.answers(n,
state)` (null when the host reads objects: answer as ever), `SPREAD.put(P, i,
o)`, `SPREAD.lightInto(P, i, ...)` = `SPREAD.light()`. Both forms must write the
same DMX (`FireSpreadPerf_Test::numberAnswersWriteWhatObjectsDid`). Reading an
object a head and collecting it after was most of what answering cost on the
stage rig.

---

## 7. Execution & composition model

- **Per tick:** `inputs`, `params`, `data`, and `state` carry the run-time
  dynamics. (The position/look architecture caches *subscribed look data* where
  possible; see `docs/design/POSITION_ARCH.md`.)
- **Layering:** output is Override-priority, on top of the scene's palettes.
  Omit a channel and the scene keeps it — this is how a position-only effect
  leaves colour/dimmer alone.
- **Both modes:** Generators tick in Edit (on the previewed scene) and Operate.
- **The "defer" pattern:** when the host can drive something better than the
  script (e.g. multi-head convergence on a moving target), the script returns an
  **empty intent** for that fixture and lets the host/scene drive. The followspot
  does this whenever `f.sceneTarget` is present.
- **Position-only effects** must never emit colour/dimmer; **colour effects**
  must never emit pan/tilt — so they compose.

---

## 8. Design tenets (binding on every script)

- **Pure & testable:** `tick` is a pure function of `(fixtures, inputs,
  palettes, params, state, data)`. No globals, no DMX, no filesystem, and **no
  wall-clock** — `Date.now()`/`Math.random()` are unavailable/forbidden. Drive
  time from `inputs._time`/`inputs._beat`; drive any "randomness" from a seed in
  `state` or the fixture index. This keeps scripts runnable in a harness.
- **High-level intent, not DMX:** emit degrees/levels/colours; the host converts
  to channels (16-bit, colour-wheel fallback, ranges). Never compute DMX
  addresses.
- **Readable & single-purpose:** a small manifest + one `tick`. Prefer several
  small effects over one do-everything effect.
- **Backward-compatible:** adding a new input/param/data-channel/intent key must
  not break existing scripts. Version via `apiVersion`.
- **Consistent units** (section 6), symmetric between read and write.

---

## 9. Worked examples

### A. Position → intensity (subscribe to look domains)

Dim fixtures the further upstage they aim. Reads the scene's aim, writes dimmer
only (leaves colour/pan/tilt to the scene).

```js
(function() {
    var effect = new Object;
    effect.apiVersion = 1;
    effect.name = "Dim by depth";
    effect.description = "Dim fixtures as their aim moves upstage";
    effect.tick = function(fixtures, inputs, palettes, params, state) {
        return fixtures.map(function(f) {
            if (!f.sceneTarget || f.sceneTarget.tilt === undefined) return {};
            // crude proxy: more tilt-from-centre => deeper => dimmer
            var depth = Math.abs(f.sceneTarget.tilt - f.tiltRange / 2) / (f.tiltRange / 2);
            return { dimmer: Math.max(0.1, 1.0 - depth) };  // 0..1, dimmer only
        });
    };
    return effect;
})()
```

### B. Colour strobe (time-driven, state cycle, no globals)

```js
(function() {
    var effect = new Object;
    effect.apiVersion = 1;
    effect.name = "Colour strobe";
    effect.description = "Alternate two colours each strobe cycle";
    effect.parameters = [
        { name: "rate", description: "Strobes/sec", min: 1, max: 20, defaultValue: 8 }
    ];
    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var rate = params.rate || 8;
        var on = (Math.floor(inputs._time * rate) % 2) === 0;  // time from host
        return fixtures.map(function(f) {
            return on ? { r: 255, g: 0, b: 0 } : { r: 0, g: 0, b: 255 };
        });
    };
    return effect;
})()
```

### C. Joystick free-fly (data channel + state setpoint)

```js
effect.dataChannels = ["joystick"];
effect.tick = function(fixtures, inputs, palettes, params, state, data) {
    var js = data && data.joystick;
    var x = js ? js.pan  : 0.5, y = js ? js.tilt : 0.5;
    var dz = (js && js.deadzone) || 0.05, sen = (js && js.sensitivity) || 1.0;
    function vel(v){ var d=v-0.5; return Math.abs(d)<dz?0:(d>0?1:-1)*((Math.abs(d)-dz)/(0.5-dz)); }
    var xv = vel(x), yv = vel(y), dt = 0.02;
    return fixtures.map(function(f) {
        if (!f.hasPanTilt) return {};
        var pk="p_"+f.id, tk="t_"+f.id;
        if (state[pk]===undefined){ state[pk]=0.5*f.panRange; state[tk]=0.5*f.tiltRange; }
        state[pk]=Math.min(f.panRange, Math.max(0, state[pk]+xv*f.panRange*sen*dt));
        state[tk]=Math.min(f.tiltRange,Math.max(0, state[tk]+yv*f.tiltRange*sen*dt));
        return { pan: state[pk], tilt: state[tk] };  // degrees
    });
};
```

See `resources/effectscripts/followspot.js` for the full reference effect
(joystick subscription, implicit scene target, defer pattern) and the other
shipped scripts for colour/position patterns.

---

## 10. Gotchas

- **Order matters:** the returned array must match `fixtures[]` order and length.
  Returning fewer entries silently drops the tail.
- **The fixture objects are kept between ticks**, and so are the objects
  hanging off them. The host builds each fixture's object once and changes
  only what moved -- its `pos` when it moves, and the `aimAt`,
  `sceneTarget`, `lastSpot` and `lookAim` objects **in place**, so the
  values in them are always this tick's and the fixture object itself is
  touched only when one of them appears or goes. A big pixel rig therefore
  costs little to hand over. Treat them all as **read-only**: anything you
  set on one would still be there next tick, and a reference you keep to
  `f.sceneTarget` sees the *current* aim, not the one you kept it from.
  Keep your own per-fixture data in `state` (keyed by `id`/`head`). The
  *array* is new every tick, so sorting or reversing `fixtures` in place is
  safe -- but return the intents in the original order.
- **Answers: only the keys you mean.** The host reads each intent's own keys
  (an intent is usually `{r,g,b}`); a key it doesn't know is ignored.
- **`fixtureTypes` filters the array:** if you tag `["moving"]`, wash fixtures
  won't appear in `fixtures[]` at all.
- **Stage/azimuth convention** (for position effects): degrees are clockwise from
  downstage — `pan/tilt` are fixture-local degrees the host maps to DMX; floor
  positions in `pos`/aim are metres with `+x` = stage-right, `+y` = upstage.
- **Don't fight the scene:** emit only the channels you own; omit the rest.
- **Come to an end:** reading the script in may take 5 seconds, a `tick()` 2
  and an RGB script's `rgbMap()` 1. One that runs over is stopped, the footer
  names it, and it isn't run again until its file changes. Those are for a
  loop that never finishes: a tick should take well under a millisecond.
- **No `Date`/`Math.random`:** use `inputs._time`, `inputs._beat`, `state`, or
  the fixture index instead.
