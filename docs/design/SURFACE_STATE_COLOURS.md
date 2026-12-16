# One look for every board's strips: tracked values and state colours (0.7)

Planned 2026-12-16 from Branson's X-Touch bench on evoms (0.7.0 6711) and
his answers the same morning. Not built yet. Target: **0.7**.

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
| **Nothing to ride** | no dimmer and no colour channel, or released | red | `--` |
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

## 3. Build order and tests

1. Strip state in `BoardTransport` (own / tracked + source cue / changed /
   assigning / nothing / spare), fed from the resolver's per-layer origin.
2. Text markers on every display (covers mono boards and the fallback).
3. Colour for X-Touch strips, and pad colour for layouts that declare it.
4. The tracked-edit rule and SHIFT+ENTER update from the board.

Tests: SurfaceSim cases per state (text and colour SysEx bytes), a tracked
ride making an own layer with one attribute, and SHIFT+ENTER updating the
source cue. Each case must fail on the old code.

Related: Build-mode strips follow the tree's layer order (bench 12-16, being
fixed); see [XTOUCH_RUN_MODES.md](XTOUCH_RUN_MODES.md).
