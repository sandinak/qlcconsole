# A layer's page shows what its lights can do (0.7)

> "for things that can have certain attributes .. are we not displaying those
> in a layre .. or are we handling them as they are .. for instance .. if I
> have a par can .. it's aim is fixed .. that might be useful .. but it's not
> editable .. it also probably doesn't have a gobo .. but it might" (owner,
> 2026-12-27)

A layer of pars had the same eight rows as a layer of moving spots, five of
them empty and none able to do anything.

## Which rows there are

| The layer's lights | The row |
|---|---|
| At least one has it | The row, as ever. Where only some have it, it says whose it is: **Spots only**, else whose it isn't, *all but F1-Leds*, else *8 of 12 lights*: the first that fits on the row's line (`LayerReach::onlySome`, `ShowTreeController::partLabel`: the layer's own groups first) |
| None has it | No row. The page's **ⓘ** and the mouseover of *Contains* name them all: *"These lights have no gobo, zoom, focus, frost or iris."* (`LayerReach::noneOfThese`). It was one grey line at the end until 2026-12-29 ([Less to read](CUE_PAGE_ROWS.md#less-to-read)) |
| None has it, but a value is set here or tracked in | The row, beside it *"no gobo"*, so what is there can be seen and cleared |
| Position, and none can move | Where they point, to read and not to set: *"Fixed: all 4 point centre stage. **Show on the Plot**"* |
| Position, and some can't move | The row, and under it where the others point: *"Front Pars are fixed: centre stage."* |
| An effect only some can run | **Runs on**: *"Spots · 8 fixtures (Front Pars hold still and keep the colour and level)"* |

Several layers selected read the same way, over all of their lights.

Nothing here changes what plays. A look a light can't do was ignored before
and is ignored now.

## What counts as having it

`ShowTreeController::lookMisses`, as the counts always were, with two
corrections: a zoom, focus, frost or iris channel that a definition files
under *Beam* or *Custom* by name counts as one, and a Beam effect counts any
of them.

A light whose definition isn't on this computer stands in as a dimmer, and what
it has isn't known. A layer of nothing else keeps every row (*definition
missing* beside each); beside others one grey line on the page says so,
*"Definitions missing: Lanterns"*, and the **ⓘ** who it is not about: *"Not
counting Lanterns: their definition is missing."*

## Where a fixed light points

`BeamLanding::landFixed` follows the beam from where the light is hung and
aimed on the plot to the stage, a riser or the house floor, and
`BeamLanding::places` names it: *centre stage*, *near Singer* (a stage target
by it), *DS left (2), DS right (2)*, three at most. A beam that never comes
down says its heading instead: *up*, *over the audience*, *upstage*.

Only lights with a beam to point (pars, profiles, lasers) say anything. A bar,
a strip or a WLED prop has no one place, and one that nobody has put on the
plot isn't guessed at: Position then goes with what the lights don't have.

## No Shutter row

> "we're not gonna operate them as a separate channel .. eg it was interpreted
> by intent .. vs discrtely set"

[UX-87](../dev/UX_RULES.md). A shutter opens by itself on a light given a
level; strobing is the **Strobe** effect, on a light's own strobe where it has
one and by level where it hasn't.

- The Shutter row is there only while a value is set here or tracked in.
- **Set Look** on several layers has no Shutter; **Clear Look** does.
- **New Palette** has no Strobe, and neither has the command line: `palette
  strobe` says where strobing is. **New Shutter** stays, to close one on
  purpose; it is dropped on a layer.
- Strobe and Shutter palettes a show has are listed, edited and play as they
  did.

## Not here

Shutters cut by hand (a profile's blades, a par's barn doors) belong to the
light where it hangs, not to a cue. They are on the roadmap for after the
February show.
