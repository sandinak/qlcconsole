# The cue's Edit page in rows (0.7)

> "from a realestate pov can we organize things in horizontal rows more and
> still preserve usabilty given the change in dimensions of the window? Eg
> blocking can be it's own area .. fade can be it's own .. with in out curve
> .. cuing can be it's own" (owner, 2026-12-27)

Decided 2026-12-27, from three drawn layouts: **A, rows**. The cue page was
one long form, a field a line, most of its width empty and its lights below
the fold on a small window.

## The rows

An area is one row: a heading on the left, its fields side by side after it.
The order is the same at every level.

| Row | Fields | Folded at Student | Folded at Standard |
|---|---|---|---|
| **Cue** | Number, Name, Text colour | Text colour | Text colour |
| **Fades** | In, Out, (a hit's Hold), Curve | Curve | Curve |
| **Cueing** | Next cue plays on, Then, Sub GO; a hit's Fired by, When, Control | Then, Sub GO | Then, Sub GO |
| **Blocking** | the blocking the performers stand in | the row | |
| **Links** | Controls here, Reuse | the row | the row |
| **More Cue Settings (N) ▸** | opens the folded fields, each in its own row | | |
| **Layers**, **Cue looks** | the lists | | |

- A row that has nothing for this cue isn't there, nor is a rule beside it.
- **More Cue Settings** no longer moves fields under itself: opened, each
  shows in the row it belongs to. At Advanced they always show and the
  button is gone. N still counts the ones this cue has set.
- A window too narrow for a row wraps it, a field with its name together; no
  field is cut and nothing scrolls sideways
  (`theCuePageFitsWholeAtEverySizeAndLevel`: 1024, 1280 and 1920 wide, at
  each level, docked or not).

`FieldRow` and `FieldLabel` (ui/src/fieldrow.h) are made to be used by other
pages; the cue's are laid out in ui/src/showtreecuepage.cpp.

## What is Advanced, in teal

> "adv seems a bit much .. can we use color to denote ?"

The name of a setting that only Advanced shows unfolded is teal
(`StateColours::Advanced`); its value and its control are not. **More Cue
Settings** is teal too, since it holds them. The mouseover starts "Advanced:"
and says what the setting is for and where the level is changed; a screen
reader hears "Then, Advanced". Classic QLC+ has no levels and no teal.

In Red Shift it is a yellow-green: teal has too much blue, and a shade of that
theme's own text could not be told from it.

Not green, amber, red, blue, violet or grey: those say what a cue or a light
is doing (docs/dev/STATE_COLOURS.md).

## Show the curve as well as say it

> "also for fade curve.. can we show it as well as say it" (2026-12-27)

Wherever a fade curve is picked (this page, a look's **Fade In / Out ▸ Fade
Curve**, the Look Editor) its shape is drawn beside its name:
`ItemIcons::fadeCurveIcon()`, from the same function the fade runs on.

## No drop box

> "I don't think we need the target space anymore" ... "would be good to
> hilight the target when we get to it.. so we know what's happening"

The dashed box is gone. Drag groups or fixtures anywhere on the page, or on a
layer's row to join it: the page, the row in the list and the row in the tree
light up as they are reached. A cue with no layers has one grey line, "No
layers yet. Drag groups or fixtures here."

The **Layers** list is put in order by dragging, as the tree is: a line shows
where the layer lands (⌥ copies). A layer let go where it was is no change.

## Blocking, on or off

> "blocking can be it's own area .. and probably should be a global on/off
> somewhence .. if someone doesnt' need it it doesn't need to appear"

**Blocking** is a feature of the show like Hazards or Power (View ▸ Workspace
▸ **Tabs & Features…**, `ShowFeatures::Blocking`). Off, it is nowhere: not on
the cue page, a cue's menu or its row's marks, the plot's toolbar and menus,
or the Library. It is hidden, never stopped: a cue that names a blocking
plays it.

- A **new show** starts with it off.
- A show **saved before this** opens with it on when it uses blocking (a
  blocking set, or a cue that names one), else off.
- What is saved is what differs from how a new show starts: `Off="…"` for the
  others, `On="Blocking"`. An older 0.7 ignores `On`.

**Power Estimate** now stops its sums when it is switched off (it was only
hidden).
