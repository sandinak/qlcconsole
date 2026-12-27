# One look for every board's strips: tracked values and state colours (0.7)

Planned 2026-12-16 from Branson's X-Touch bench on evoms (0.7.0 6711) and
his answers the same morning; approved that evening. Target: **0.7**.
**Built so far** (branch claude/project-thread-68t0cz): build steps 1-4 below
(strip state, text markers, X-Touch colour, the tracked-edit rule) and the
first part of step 5: Show Tree mode's cue level and layer level (a fader a
light) and the colour attribute (R G B then W A UV, CO), with ▲ ▼ ◀ ▶.
Not yet: the other attributes (pan / tilt, zoom...), effect settings, members of a collection, Build mode, the open thing's
name on strip 1 (it is on the chip and footer instead), and CU for the
cue level (the display keeps ST, which the bench already knows; LY inside
a layer). The colour SysEx and the inverted line are still to be checked
on the owner's board.

> should tracked values be changeable on followon cues vs the originating cue?
> … how do we indicate that .. does the tracked layer now become local to the
> cue .. or is it just relatively updated in line?

> [strip colours] this works .. and yeah .. I like it. We may want to
> normalize this on any boards that have strips

Two decisions: how a board edits a **tracked** value, and **one shared state
mapping** that every board with strips or displays uses (X-Touch, iCON P1-M,
APC64, and any later layout), instead of each board inventing its own.

## 1. Editing a tracked value from a board

It follows the Show Tree's existing rules ([SHOW_TREE_DESIGN.md](SHOW_TREE_DESIGN.md)
D6, D15, D22). Nothing new in the model:

- **Moving a tracked value on a later cue sets it in that cue.** The layer
  becomes an **own layer** of that cue holding only the attribute you touched
  (D15: attributes track on their own). Riding BackStage's dimmer on 0.0.5,
  when BackStage tracks from 0.0.3, gives 0.0.5 an own BackStage layer with
  just *Dimmer 60%*. Its colour keeps tracking from 0.0.3. The value is
  **absolute**, not relative, and it tracks on into later cues until a cue
  changes it. 0.0.3 is unchanged.
- **SHIFT+ENTER updates the source** (D22's *Update cue 0.0.3*): the value is
  written into the cue where it was set and tracks forward from there.
- A **Block** cue stops tracking as today: strips show nothing tracked across it.

## 2. One state mapping for every board

`BoardTransport` (`engine/src/boardtransport.*`) works out a **strip state**
per strip. Each layout then shows that state with whatever its hardware has.
Today the app writes only the strips' text (Mackie Control scribble SysEx) and
sends no colour.

| Strip state | Meaning | Colour (where the board has it) | Text marker (any display) |
|---|---|---|---|
| **Own** | the layer's own value in this cue | white | value |
| **Tracked** | value from an earlier cue | blue | lower line `T 0.0.3` |
| **Changed** | moved here, not stored yet | green (white once ENTER stores it) | value + `*` |
| **Assigning** | strip being given a group, or BANK picking | yellow | `push` |
| **Nothing to ride** | no dimmer and no colour channel, or a Build row that is not a cue's layer (a layer released in this cue plays here: it rides, 12-23) | magenta (was red, then off: they read as an error, then as broken) | why: `NoDim`, `NoFdr` |
| **Spare** | no job | off | blank |
| **Selected** | the SEL strip | inverted lower line | — |

### How each kind of board shows it

- **Colour scribble strips (X-Touch):** Behringer's colour SysEx (8
  backlight colours per strip, plus an inverted top or bottom line). It is
  Behringer's addition to Mackie Control, so verify it on the owner's board
  first. A board that ignores it still gets the text markers.
- **iCON D4-T display on the P1-M (optional add-on):** names and values
  come over the P1-M's own Mackie port as the normal scribble-strip text,
  so the text markers work as is. It also shows a track-colour bar, but
  iCON sends that with its own message, not a documented Mackie one: capture
  it from a DAW (Cubase's V1-M/P1-M script drives it) on the owner's board
  before relying on it, then map the states onto it like the X-Touch
  (`"colour": "icon"`).
- **Mono displays (Mackie MCU, older iCON displays):** text markers only.
- **RGB pads or keys tied to a strip (APC64 and similar):** the same colours
  on the strip's pad, from the layout's palette.
- **No display:** SEL lamp only (lit = own/changed, dim = tracked).

A layout says what it can do (for example `"display": {"kind": "mcu",
"colour": "xtouch"}`). The mapping itself lives once, in `BoardTransport`,
so a new board only declares its capabilities.

## 3. Open-layer faders: drill into a layer (owner asked 2026-12-16)

Today the faders are always the cue's layers and opening a layer changes
only the V-Pots. The owner wants the faders to follow you in: open a layer
and they become what is inside it. Two conditions from the owner: it must
always be clear **which level the board is on**, and **left to right on
the board is the same order as on screen** at that level.

### Levels and what a fader is at each

| Level | Faders (left to right, 8 a bank) | Order comes from |
|---|---|---|
| Cue | the cue's layers, their level | the Show Tree's layer order (own layers, then tracked) |
| Layer of fixtures / groups | one fader per fixture or group, its intensity (virtual dimmer for RGB-only) | the layer's fixture/group order in the Workbench |
| An attribute of the open selection | that attribute's parts: dimmer = one value; colour = R G B then W A UV as the fixture has them; pan / tilt; zoom, focus ... | the fixture's channel order, grouped as the Look Editor shows it |
| Effect layer (EFX, RGB Matrix) | the effect's settings | the order the effect's editor lists them (size, speed, offset ...) |
| Collection / sub-cues | its members or sub-cues, their level | member order |

The V-Pots keep their job (the open selection's attributes), so hands can
ride intensities on faders and colour on knobs at once.

### Getting in and out, and always knowing where you are

- **In:** SEL on a strip (or opening the layer on screen) goes one level
  down; at the layer level, SEL on a fixture's strip opens its attribute
  pages (V-Pot bank keys pick which attribute the faders show).
- **Out:** the lit SEL again goes one level up; the mode key (A.INST /
  AUDIO) goes straight back to the cue's layers. Changing cue does too.
- **A dedicated navigation cluster** (owner 12-16: no trips to the keyboard
  or mouse): the X-Touch's cursor keys (Mackie notes 96-99, unused today):
  **▲ = up one level**, **▼ = into the selected strip**, **◀ / ▶ = the
  previous / next item at this level** (layer to layer, fixture to fixture),
  which also moves the selection on screen. A layout without cursor keys
  maps ▲ / ▼ to two spare keys it names, else keeps SEL in / lit SEL out.
  Shown on the X-Touch keycap labels (KEYCAP_LABELS) and in the footer
  help.
- **Nothing needs the keyboard or mouse:** open a cue (jog), go into a
  layer, a fixture, an attribute, ride it, store it (REC / ENTER), go back
  up, all from the board. Tests walk that path with SurfaceSim only.
- **Where:** the two-digit assignment display names the level (`CU` cue,
  `LY` layer, `CO` colour, `DI` dimmer, `FX` effect ...); the upper line of
  strip 1 names the open thing (`0.0.4 L2 Warm`), the screen highlights the
  same layer/fixtures in the tree and Workbench, and the footer says "Faders:
  Warm wash fixtures". Strips past the end are spare (off, "").
- Motors move to the new values on every level change, so a fader never
  jumps a value when touched (pick-up as today, CONTROL_MAP_PLACES B3).
- The §2 state colours apply at every level (a tracked fixture's intensity
  is blue; moving it makes an own layer for that attribute, §1).

### Open questions for the build

- Group vs fixture at the layer level when a layer holds a group: one fader
  for the group, SEL to split into its fixtures (proposed).
- Boards without a two-digit display (P1-M without D4-T, nanoKONTROL2): the
  level goes on the footer and the first strip's text only.

## 4. Build order and tests

1. Strip state in `BoardTransport` (own / tracked + source cue / changed /
   assigning / nothing / spare), fed from the resolver's per-layer origin.
2. Text markers on every display (covers mono boards and the fallback).
3. Colour for X-Touch strips, and pad colour for layouts that declare it.
4. The tracked-edit rule and SHIFT+ENTER update from the board.
5. Open-layer faders (§3): the level stack in `BoardTransport` (cue,
   layer, attribute, effect, members), order taken from the same model the
   screen lists, the assignment-display level codes.

Tests: SurfaceSim cases per state (text and colour SysEx bytes), a tracked
ride making an own layer with one attribute, and SHIFT+ENTER updating the
source cue; for §3, each level's fader order matches the screen's order
(colour R G B W, effect settings in editor order) and SEL in / out moves
the level and the motors. Each case must fail on the old code.

Related: Build-mode strips follow the tree's layer order (bench 12-16, being
fixed); see [XTOUCH_RUN_MODES.md](XTOUCH_RUN_MODES.md).
