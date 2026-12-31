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
| **Cueing** | Next cue plays on, Then, Calls, Sub GO; a hit's Fired by, When, Control | Then, Calls, Sub GO | Then, Sub GO |
| **Fades** | In, Out, (a hit's Hold), Curve | Curve | Curve |
| **Links** | Controls here, Reuse | the row | the row |
| **More Cue Settings (N) ▸** | opens the folded fields, each in its own row | | |
| *a thin line* | | | |
| **Blocking** | the blocking the performers stand in | the row | |
| **Layers** | one line, *4 layers here, 4 tracked in ▸*, that opens the list | | |
| **Cue looks** | what the cue sets for all its layers | | |

> "ew should put the things that should be together together.. like cue and
> cueing" (2026-12-28)

Above the line is how the cue runs: which one it is, what happens at it and
whom it calls, how it gets there, and what fires it. Below it is what the cue
plays. Calls came from the Notes tab, where nobody looked for them.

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

## The layers are one line

> "in show tree workbench .. why do we list layres .. it's literally in the
> show tree next to it?" ... "folding is fine" (2026-12-28)

The tree beside the page has every layer of the cue, its own and the grey
ones carried in. So the page has one line for them, `LayersFold`
(ui/src/layersfold.h): how many are the cue's, how many tracked in, included
or from the base cue. A click opens the list, and it stays as it was left, on
this computer.

- Opened, it is the **whole** list, with each layer's values and in the order
  it plays, not only what the tree lacks. It is the one place that spells the
  values out, and the course reads a cue from it.
- At **Student** it starts open, for the same reason. A click there is
  remembered like anybody's.
- A cue with no layers has no line to open: it has the grey one that says
  what to do.
- **The Workbench docked in the Show Tree** has the same line in place of its
  rows, remembered on its own. Folded, it stands where the page stood, at the
  page's width, with a header of two rows and **+ Scene** and **+ Effect**
  on the line. The tree picks the layer. The rows go on working unseen (a
  board's strips read them). Opened, it is as it was before. A Workbench in
  Build, or on a function opened from the cue with **▣ Open**, has its rows as
  ever: no tree beside it has them.

## Notes along the bottom

> "we can keep notes in the bottom across all tabs?" (2026-12-28)

The cue's own note, **Needs work** and the notes left on the cue are one pane
under the page on every tab, and it goes with the page into the Workbench.
The **Notes** tab is gone:

- **Calls** went to **Cueing**.
- **Focus This Cue…** and **Make This a Venue Focus Cue** were already in the
  header's **Focus ▾**. A cue that is a venue focus cue says so under its name.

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

The opened **Layers** list is put in order by dragging, as the tree is: a line shows
where the layer lands (⌥ copies). A layer let go where it was is no change.

## Less to read

> "all the stuff below the cue is superfluous I thin .. no one is gonna read
> all that" (2026-12-29)

The Show Tree's pages show names, values and what is wrong
([UX-77](../dev/UX_RULES.md)). How it works is one step away:

| Was on the page | Now |
|---|---|
| "Drop a palette here … Grey values come from the cue or an earlier cue …", under a layer's rows | The layer page's **ⓘ** |
| "Steps in cue 1.0.2 Chorus", the bar's own words again | Not there. The line is only for what the bar doesn't say: *Tracked from 1.0.0 Pose*, *A child layer of Steps* |
| "a named layer for several cues and lists, every use live-linked" | The mouseover of **Make Reusable…** |
| "These lights have no gobo, zoom …" | The **ⓘ**, and the mouseover of *Contains* |
| Cue looks "(drop a palette here or on the cue)" | *none*, and its mouseover |
| Tracking's "every layer is set here", "it starts from nothing" | The mouseovers of **Tracked in** and **Next cue receives** |
| A hit's When "… it lives in …" | *While the production is current: in Spring Show* |
| The paragraph on a cue list's, a song's, a production's and the Hits page: what Tracking means, how numbers make a song, what GO plays, what a hit is | An **ⓘ** beside the page's title. The page keeps the count: *12 cues*, *10 cues, 1.0.0 to 1.0.8*, *1 cue list · 5 hits*, and each hit with what fires it |

And off the page, in the top bar (the owner, 2026-12-30: "what's thsi top line
about changed.. does it need to be there.. semes like clutter", then "that can
be in the terminal or response space for single line"): *"Changed: 1.0.2.1.S1
Second Ahhs, … +17 more"* after every edit is *Also changed 22 other cues* in
the command line's answer row, or the terminal, before the line that could
have been typed. The cue edited isn't in it, one other is named, the names are
its mouseover, and a change that reached none says nothing. Never over a
question, a *Did you mean* or a proposal of AI Assist's.

What stays: every setting and control, the notes, a fault (*Definitions
missing: Lanterns*, *Can't play: …*, a hazard with no spotter), where a value
comes from, and the one line on a cue with no layers.

## Blocking, on or off

> "blocking can be it's own area .. and probably should be a global on/off
> somewhence .. if someone doesnt' need it it doesn't need to appear"

**Blocking** is a feature of the show like Hazards or Power (View ▸ Workspace
▸ **Custom…**, `ShowFeatures::Blocking`). Off, it is nowhere: not on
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
