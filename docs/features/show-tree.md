# Show Tree: cue lists, cues and hits

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

The Show Tree tab (**⇧⌘4** in the qlcconsole view; Build is a tab of the Everything view) is where you write a show
as cues. Everything is in one tree:

**Production → Cue list → Cue → Layer**

- A **layer** is a group (or several groups, a group set, or some
  fixtures) and the looks it plays in that cue, one per attribute: Colour,
  Dimmer, Position, Gobo, Zoom, Focus / Frost / Iris, and effects.
  Each look is a palette. A layer can have **child layers** on part of it.
- A **cue list** can be **Tracking**, where a cue carries on whatever it
  doesn't change, as on an Eos or MA. It can also be **Non-tracking**, where
  each cue plays only what it holds, as a chaser does.
- Cues have **Track / Block / Cue-only** modes, **Release**, a **base cue**
  and **includes**. Values that come from somewhere else show grey and say
  where they came from.
- Beside its cue lists, a production has a **Hits** section: busking states
  built the same way, fired from Virtual Console buttons
  ([Hits](#hits-busking)).
- The Show Tree is the **scripted** path; Build's scenes, chasers and
  effects on a button are the **improvised** one. When a busk look lights
  what the running cue lights, the footer says **Busking over cue 2.5** and
  Show Review's VC-13 warns ([Busking or cued](build.md#busking-or-cued)).
- A show can hold **several productions**; the **current** one is what GO
  plays ([Productions](#productions)). A cue can have **sub-cues** 4.S1,
  4.S2… that **Sub GO** steps through ([Sub-cues](#sub-cues)). The **Run**
  tab and the **Cue Runner** VC widget play it all
  ([The Run tab](#the-run-tab)).

**The Build tab works alongside it** (in the Everything view; the
qlcconsole view hides it and the Show Tree borrows its Workbench and
programmer strip). It makes what the tree schedules:
palettes, effect design, `.qxfx` files, Bundles, scenes and collections,
in its Workbench. The
everyday palette work — new, rename, folders, delete — is also in the
Library here ([Palettes in the Library](#palettes-in-the-library)). Both
tabs use the same palettes, groups and Look Editor, and the same palette
undo.

**You never build the playback by hand.** Each cue list plays as a
**chaser** of the same name, each cue as a **collection**, and each layer as
a **scene**. The tree makes these for you, files them under `Productions/`,
and rewrites them after every change. The scenes and collections are hidden.
The chaser is visible, so it plays anywhere a chaser does: a Virtual Console
Cue List, GO (⌘↩) and the Run tab, or show control by cue number. What the tree makes
is changed only in the tree: elsewhere it is locked. See
[Playing it](#playing-it).

## The tab

- **Folding a level.** A Production or Show row shows two small buttons at
  its right edge when the mouse is over it or it is selected: **fold to
  songs** closes everything under the row except its songs and sections, and
  **open all** opens every song and cue under it. The row you have selected
  stays in view. Cue rows have no buttons.
- **Tick boxes explain themselves.** Hover a tick box or its label in the cue
  or list page for a short note on what it does and when to use it; this page
  has the long version.
- **Header.** It has + Cue List, + Cue (**+ Hit** in a Hits section),
  + Layer, Record, ✎ Workbench, **More ▾** (**+ Production**, **+ Sub-cue**,
  **+ Hit** and **Merge**), Delete, Undo and Redo; **Upgrade This Show…** while the
  show has chasers to upgrade; and the **Production** switcher once there
  are two productions.
  At its right end, by the show controls, is **MIB**, the show's auto
  move-in-black (see [Move in black](#move-in-black)); a narrow window
  folds the buttons into **»**, never MIB.
  On the right is what the drop will do while you drag, and why something
  didn't happen. How many other cues an edit reached is said [by the command
  line](#how-far-an-edit-went), and what the rig shows by the **stage chip in
  the footer**, such
  as *"Stage: 1.0.1 Verse (Show Tree)"* (see
  [Seeing it on the rig](#seeing-it-on-the-rig)).
- **The programmer strip.** A row under the toolbar, the same widget as
  Build's top bar (see [The programmer strip](#the-programmer-strip)).

Left to right: **the Library**, **the tree**, **the page** — so a drag
from the Library lands in the tree right beside it.

- **Left: the [Library](#the-library).** It holds fixture
  groups, Stage Groups, targets, palettes and functions to drag in (and, under
  All, **Not in a Group**:
  a patched fixture just added, such as a WLED, is a row there until it
  joins a group; one still in the inventory is not; drag it onto a cue for a layer on just that fixture, or find
  it with the filter by name or model; a fixture in a group is a row
  under its group, so the filter finds it there by name and opens the
  group to it, and a drag makes a layer on just that fixture), or to add with Return (see
  [Adding layers](#adding-layers)). It is one widget shared with
  [Build](build.md#the-library-and-the-command-bar): Build borrows it while
  that tab shows, so Recent, the filter and + Palette are the same in both,
  and Build has the same command line (words that need a cue answer *Show
  Tree only* there). When you work from the keyboard, **‹** at its top (or
  **⇧⌘L**) [folds it away](#hiding-the-library).
- **Middle: the tree.** It shows productions, cue lists, cues, and each cue's
  layers. Grey **⤳** rows under a cue are layers it doesn't hold itself but
  that are on stage in it. Beside each is only the number of the cue it
  came from: plain for *tracked from*, **⊕ 1.0.0** for *included from*,
  **↳ 4.S1** for a sub-cue, **■ base** for the base: that is the **Info**
  column, which also marks the **main** list. Then a narrow column
  each (hover the header for its name and meaning):
  - **S** (Sets), **T** (Tracks in), **R** (Releases) — on a cue, how many
    layers it sets here, how many track into it, how many it lets go; on a
    layer, a **●** in the one that applies (a carried row's is under T).
  - **M** (Mode) — on a cue, **B** for Block, **C** for Cue-only; blank
    when it tracks. On a cue list, **⇢** for Tracking, **B** for
    Non-tracking (hover it, or the list's name, for the words).
  - **In**, **Hold**, **Out** — on a cue, its fade in and fade out in
    seconds (**0**: at once). **Hold** is a hit's: how long it stays up
    before it fades out. A cue has none, it stays until the next GO; one
    that plays the next by itself says **↧ N s** under F.
  - **F** (Flags) — the rest, in words: **base**, **skip**, **no MIB**, **focus** (a [venue focus cue](focus-calls.md#a-venue-focus-cue-pre-show)),
    **⊕ N** (includes N), **×N** (reusable, N uses), **mix**, **VC ×N**,
    **follow spot** (a [follow spot](stage-targets.md#moving-a-follow-spot) in
    the cue and on its layer: green while it follows, orange when no stick
    is bound to move it).

  Right-click the header to hide a column you don't need; it stays hidden.
  In a narrow pane the times fold away first, then the letter columns shrink
  and fold, before the names do.
- **Hover for the details.** A grey row's tooltip names the layer, where
  it came from, and each value it brings (*Colour: Blue*, *Dimmer: Full*),
  with its own cue when a value came from somewhere else. A cue row's
  tooltip lists everything that tracks in, what the cue sets or releases,
  what the next cue receives, and whether the last edit changed it. The
  cue page has the same list in full under **Tracked in**.
- **Sizing the tree.** Drag the lines between the Library, the tree and
  the page to share the room; drag the line after the names to make the
  **Info** column beside them (a list's **main** mark, where a grey row came from) wider or
  narrower; the letter columns keep their width. The names get the rest, and
  text too long for its column ends in "…". Both are remembered. A layer
  that plays a function as it is shows **▣**. A use
  of a [reusable](#reusable-layers-and-cues) layer or cue shows **⟲** and
  how many uses there are. Under the cue lists, **Hits** holds the
  production's busking hits, in their folders; a hit that lives under a
  cue sits straight under it by its number, **1.1.2.H1**, a cue list's
  straight under the list, and one for everywhere in a **Hits** row at the
  bottom of the tree ([Hits](#hits-busking)). A hit,
  and the **Hits** row over it, wears a yellow **lightning bolt**; a layer
  wears what it lights (a fixture, a group), and a cue has no picture, so a
  hit is never taken for either. A hit a VC button fires shows **VC ×1**.
- **Right: the page** for what is selected. It has names, values and what is
  wrong; how it works is on the **ⓘ** at its top, and on mouseovers:
  - **A production** shows whether it is **current**, its **main list**
    and its **timecode** source ([Productions](#productions)).
  - **A cue list** shows its mode and base cue, **Follow timecode** and
    where from (**Timecode from**: the incoming timecode or the Show
    timeline; [Cues at a timecode](shows.md#cues-at-a-timecode),
    [Cues on the Show timeline](shows.md#cues-on-the-show-timeline)) and, with song
    sections, its **Timecode** row ([Song sections on the
    timecode](#song-sections-on-the-timecode)), **Convert to
    tracking…** and **Detach to Plain Chaser…**. To see and set its cue
    times against a song, drag the list from the **Show Tree** group of
    the Shows tab's side list onto a track: a cue-list clip whose ticks
    are these cues' times, and dragging them there changes them here
    ([Cue lists on a track](shows.md#cue-lists-on-a-track)).
  - **A cue**'s page is in three tabs under its header: **Edit** ([in
    rows](#the-edit-tab-in-rows)), **Tracking** (mode, base,
    mix, includes, **Tracked in**, *Next cue receives*) and
    **Timing** (sub-cues, **At timecode**, skip, **Fast**,
    **Spotter may resume**, **Burst limit**), the same here as in the
    Workbench ([Working on a cue in the Workbench](#working-on-a-cue-in-the-workbench)).
    Along the bottom of all three are its [notes](#notes): the **Cue note**,
    **Needs work**, and the box to add one.
    The tab you pick stays picked as you click from cue to cue; a new cue
    opens on **Edit**, ready for its name.
    **What is Advanced** has a teal name; rest the pointer on the name to
    read what it is for. At **Standard** those are behind one closed row,
    **More Cue Settings ▸**: the text colour, the fade **Curve**, **Then**,
    **Sub GO** and the **Links** row. Open it and each is in its own row
    above. At **Student** the **Timing** tab's rows (skip, sub-cues, **At
    timecode**…), **Calls** and Blocking are behind it too, the tab bar reads
    **Edit · Tracking**, and the greyed ones say which level has them. It
    stays open or closed for the session. **Advanced** shows everything.
    The rows are in the same order at every level.
    Closed, the row's number is how many of those settings this cue has
    set (none set: no number); each one set has a **●** after its name,
    and a right-click on that name offers **Reset to Default**.
    It shows its number, name, **Text colour**, mode, base
    check box, **Overlapping layers mix**, **Skip**, **Don't move in black
    into this cue**, **At timecode** with **Learn** (the time a list that
    follows timecode plays it; [Cues at a timecode](shows.md#cues-at-a-timecode)),
    **Timeline** (Play timeline, Stop timeline or Jump to marker as the cue
    goes on; [Cues on the Show timeline](shows.md#cues-on-the-show-timeline)),
    includes, fade in /
    out, hold, its **sub-cues** (and + Sub-cue), cue looks, how many
    layers are on stage in it, and *Next cue receives*. **Focus ▾** in its
    header has **Focus This Cue…** ([Focus this cue](refine.md)) and
    **Make This a Venue Focus Cue**
    ([A venue focus cue](focus-calls.md#a-venue-focus-cue-pre-show)); the
    page says so on a cue that is one. A
    **sub-cue** shows **Advance** (Sub GO, or Auto-follow after a wait) in
    place of the mode, base, includes and hold. The **Cue note** opens up
    while you type in it: Return applies it, Shift+Return starts a new
    line, Esc puts it back. A **fade** or **hold** typed is kept when you
    leave the field (Return, Tab, or a click on another cue or anywhere
    else) and when you press **GO** or **Play** with the field still open,
    so the GO you test it with plays the new time; **Esc** in the field
    puts the old time back.
  - **A layer** shows what it contains, then one row per attribute.
  - **A hit** shows its name, note, fade in / out, Hold, *Fired by* (the VC
    buttons, **Make VC Page**, **Move to Folder…**), **When** (where it
    lives, so when it fires, and whether it is armed now), its looks and
    layers; **Hits** or a hit folder lists its hits and has **Make VC Page**.
- **Under the page: the Look Editor**, when **✎** opens a value or a
  palette is edited from the Library. Its **Used by** line says where the
  palette is used (*"Used by: 6 cue(s), 2 hit(s) · 1 VC button"*); click
  *which* for the list, and a cue or look to go there. **↩ Back** at its
  top, or **Esc**, closes it, and so does going to another cue or hit;
  what you changed stays. At the
  bottom, full width, is **[the command line](#the-command-line)**, which
  is always there, and opens to a terminal under the tree.

The dividers between them can be dragged; their places are kept.

### The Edit tab in rows

A cue's **Edit** tab is one row for each part of the cue, in the same order
at every level. In a narrow window a row carries on to the next line, name
and field together.

| Row | Holds |
|---|---|
| **Cue** | **Number**, **Name**, **Text colour** |
| **Cueing** | **Next cue plays on** (GO, or Auto-follow after a wait), **Then** (go on to another cue, or loop: see [Tracking](#tracking)), **Calls** (whom it calls: [crew calls](show-control.md#crew-calls)), **Sub GO**. A hit's row is **Firing**: *Fired by*, **When**, **Control**, **Override** |
| **Fades** | **In**, **Out**, **Curve** ([Fade curves and delays](#fade-curves-and-delays)); a hit's **Hold** |
| **Links** | The controls that act at this cue, and **Make Reusable…** |
| **Blocking** | Where the stage targets stand from this cue on, with the feature on ([Blocking](#blocking)) |
| **Layers** | How many layers are on stage in the cue, and where from: *4 layers here, 4 tracked in* |
| **Cue looks** | What the cue sets for all its layers |

A thin line parts how the cue runs, above it, from what it plays.

**Layers is one line**, as the tree beside the page has them all. Click it
to open the list: every layer in the order it plays, with its values
written out. Drag a layer up or down there to change the order, or drop a
palette or a group on one. The line stays open or closed as you left it. At
**Student** it starts open.

A **teal** name is an Advanced setting. Rest the pointer on it to read what
it is for. Below the Advanced level it is behind **More Cue Settings ▸**.

### The programmer strip

Under the toolbar is the **programmer strip**: Highlight, Flash, **Park ▾**
(Park selected fixtures, Unpark All), **Beat ▾** (Internal beat on,
BPM, Speed Masters…), **Tap**, **Save Positions** and **More ▾**
(Snapshot live output into the scene, Jog speed). Build's top bar is the
same widget, with **Move in Black ▾** as well (here it is **MIB**, in the
header), so the two tabs agree: both act on the programmer selection
(fixtures picked in the Lighting Studio's 2D plot, the Library or the
Workbench) and on the same state: park, highlight, move in black and the
beat. In Design, picking a layer in the tree selects its lights, so
Highlight, Flash and Park work on the layer you have open; picking a cue
leaves the selection as it was. A Highlight left on moves to the next layer
you pick, and goes off rather than light a hazard or stage machinery.

**Snapshot** works when a scene is open in the Workbench docked here;
otherwise it says that **Record** makes a cue of what is on stage. The
joystick's axes bind (**I/O ▸ Mapping ▸ Joystick**) whenever a strip
shows.

### What each cue looks like (0.7)

- **Looks column.** Beside the flag columns, each layer row shows what it
  sets: a swatch and the colour's name, the level (*Full*, *Out*, *50%*) and
  the position (*◎ Centre*), and an effect by name (*fx Color Chase*). A layer with a colour and no level in the cue
  says *no level*: its lights stay dark until a Dimmer is set, here or on
  another layer (click it to set one; the layer page's Dimmer row says the
  same). A hit's colour isn't marked, as it plays over a lit cue. A tracked
  row shows what it carries in, grey
  and italic. A cue row shows its colours as swatches (six, then *+N*) and
  the effect running in it (*fx ×2* for two; hover for the names).
  On a narrow tree an effect shortens to *fx*, then the position goes, then
  the effect and the level; the swatches stay. Right-click the header to hide the column.
- **The live cue.** The cue playing now on any list has a green bar at its
  left edge and **▶** before its name. The tree scrolls it into view, never
  selects it, and leaves the scroll alone for 10 s after you touch the tree.
- **A touch warmer, a bit paler, down five.** Click a colour or level chip
  in the Looks column: a strip opens over the command line with the value
  now and **Cooler** / **Warmer** (300 K along the colour-temperature line),
  **Paler** / **Deeper**, or **−5%** / **+5%** (Shift: 1%), and **↶ Reset**.
  **Apply to:** **This cue only** (the next cue keeps what it had),
  **From here on** (it says where the value tracks to), or, for a named
  palette used elsewhere, **Everywhere** (the palette itself, with how many
  places use it). It always opens on *This cue only*. Each press is an
  absolute value made the way **Colour…** makes one, and **Apply** is one
  undo step. In Operate the title starts *Shows on its next GO*;
  **Everywhere** says *changes the stage now* when the live cue plays that
  palette, because it does.
- **One context bar.** A cue or layer page starts with one bar: **EDITING**
  and the cue whole, what it is (*CUE · Track · ↑3s ↓2s · hold GO*),
  **Focus**, **ⓘ** (its list and production, layers, what is on the rig,
  what fires it; on a layer, what its lights can't do and what to drop there), **PREVIEW On stage | Screens only**, **Play**, **Replay**
  and **Solo**. EDITING is green when the stage shows what you edit and amber when
  a GO holds the stage. When the stage doesn't show it, it is grey and says
  why: **NOT ON STAGE** (Operate, or stopped), **SCREENS ONLY**, or, in
  Operate with the live cue itself open, **SHOWS ON NEXT GO**. **BLIND**, in
  blue, is there only while **Blind** is on. Under it, only while the stage shows another cue, a
  **STAGE: ● LIVE 1.0.8 Verse (Main)** line; click it to select that cue.
  **Screens only** (Design) keeps the stage as it is: a cue you pick shows
  in the rig views and Play puts it on stage. With the
  [Workbench](#working-on-a-cue-in-the-workbench) open the same pair is at its top, and it
  holds there too: click through the cues, and the stage stays as it is.
  Where it starts is
  **Settings** (⌘,) ▸ **Editing** ▸ **A cue you pick in Design plays**:
  **On stage** (the default), **Screens only**, or **Screens only while a
  list runs**, which switches by itself: Screens only as soon as a cue
  list runs for real, On stage again when none does. A click on the bar
  still changes it for now, until the next list starts or stops.

## Searching the tree

The field above the tree, **Search this tree…**, gets you to a row quickly
in a big show. **⌘F** (Ctrl+F on Windows and Linux) puts the cursor in it
whenever the Show Tree has the keyboard; **⌘F** from the Library goes to the
Library's filter as before, and **/** in the tree still goes there too.

- **Type.** After a short pause the tree narrows to the rows that match,
  whatever the case. It looks at a cue's number (**1.0.2**, **0.0.11**) and
  name (**Ahhs**), at productions and cue lists, and at layers by their name
  and by what they hold: a group, a fixture, a palette (**USTs**,
  **Breathe**). Several words must all be in the one row. Layers a cue only
  carries in from an earlier one are not searched: their own cue is.
- **You can see where it lives.** The rows above each match stay, open, and
  the match is **bold and underlined** (the one **Return** would open also
  has a fill).
- **What is in a match is there too.** A song or a cue list found by its
  name opens on its cues; a cue found by its name keeps its layers, closed,
  with the arrow to open it.
- **↑ and ↓** move that mark through the matches (the first, top to bottom,
  to start with); the tree scrolls to it.
- **Return** selects the marked match, exactly as a click on it would: the
  cue's page or the Workbench shows it. It never plays or GOes anything by
  itself. The search stays so you can pick the next one; the keyboard goes to
  the tree.
- **Esc** clears the search (from the field or the tree) and puts the tree's
  open and closed rows back as they were. What is selected stays selected, and
  is kept in view.
- **No match** says so in the tree: *No match for 'text'*.

It only hides and shows rows that are already there: it never reloads the
show, changes it or the undo stack, and works in Operate too (it plays nothing
there). An edit made while a search is on keeps the search.

## Working on a cue in the Workbench

To work on a cue's layers in detail, open it in the **Workbench** — the
same editor Build has ([The Workbench](build.md#the-workbench)), here in
place of the page. **Double-click** a cue, a hit or a layer, press
**✎ Workbench** in the header, choose **Open in Workbench** from its
right-click menu, or type **`wb`** (`wb 0.0.3` for another cue of the
list). The Library and the tree stay where they are: click another cue in
the tree and the Workbench follows it.

![A cue in the Workbench: Movers picked in the tree, its page under the header, and one line for the layers](../images/show-tree-workbench.png)

It stands where the page stood, at the same width, with the cue's page (or
the layer you pick in the tree) under its header.

- **The header** names the cue and says what is on the rig, with **On stage
  | Screens only** (the page's own **PREVIEW** choice: **Screens only**
  keeps the lights as they are, whichever cue you click), **Stop**,
  **Replay** and **Solo**. Rest the pointer on its name for the list and
  production, the mode, fades and hold, and what it includes.
- **The layers are one line**, as the tree beside it has them: *4 layers
  here, 4 tracked in ▸*, with **+ Scene** and **+ Effect ▾** beside it.
  Pick a layer in the tree to work on it. Click the line to open **the
  rows**, for every value of every layer at once; the Workbench then takes
  more of the window. It stays open or closed as you left it, whichever cue
  you open.
- **The rows** are what is on stage in the cue, in order. Each of its own
  layers opens up into one row per attribute (*Colour Blue*, *Dimmer
  Intensity 45%*…). A layer carried in — tracked, included, back to the
  base — is **grey**, with where it comes from (*⤳ tracked from 0.0.1
  Setup*); so is a value inherited from an earlier cue or a cue look. A
  layer that plays a function as it is (**▣**: a raw scene, an EFX, a
  collection) opens in the Workbench itself with **▣ Open** or a
  double-click; **↩** comes back to the cue.
- **The editor pane**, under the header or beside the rows, edits what is
  selected:
  - nothing: the cue's own page (number, name, mode, fades, includes…),
    in three tabs:
    **Edit** ([in rows](#the-edit-tab-in-rows)), **Tracking**
    (mode, base, mix, includes, **Tracked in** and **Next cue
    receives**) and **Timing** (sub-cue advance, timecode, skip, fast), with
    its [notes](#notes) along the bottom of each.
    A tab with something to look at says so in its title: **Tracking · 3**
    is three layers carried in; **Timing ●** has a timecode. The tab you were on is kept while the app is open, and
    a tab with nothing to show (a hit has no tracking) is left out. The
    tree's own page, beside the Library, has the same tabs;
  - a layer: its page as the tree has it — every attribute with **✎** and
    **⋯**, Release, Make reusable, a line aim's strip;
  - a value: its palette in the **Look Editor**, at full height. It says
    whether the palette is shared (changing it changes every cue that uses
    it) or a one-off of this cue;
  - an **effect**: the **effect designer**, on that layer's lights, with
    the browser, the effect's settings and its own colour and dimmer --
    **In Context** / **Solo**, then **Keep on This Layer** (a one-off) or
    **Save in This Show…** (a palette for the whole show). ↩ comes back to
    the layer's page, asking first if nothing has been kept
    ([The effect designer](effects.md#the-effect-designer)).
- **Changing things.** Drop palettes, groups and fixtures from the Library
  onto a layer row (below the rows: onto the cue), exactly as onto the tree.
  Right-click a value for the tree's menu (set, clear, off, Level…);
  **⌫** on a value clears it, so it inherits again. Right-click a layer for
  Solo, Release, Remove. **+ Scene** plays scenes (or any function) from
  the show as layers; **+ Effect ▾** → **Effect Palette…** designs the
  selected layer's effect in the pane, beside the effects it already has,
  and **EFX** or **RGB Matrix** makes a new one on that layer's fixtures. **▲ ▼** and **Remove** work on the cue's own
  layers.
- **Carried-in rows are read-only.** They aren't removed, moved or
  cleared here: they belong to the cue they come from. Setting a value on
  one (a drop, or a value's menu) makes it this cue's own, as in the tree.
- **On the rig.** In Design mode the cue plays **in context** — what tracks
  in too — and every edit shows at once; the selected layer's fixtures are
  highlighted on the 2D view, and clicking a fixture there selects the
  layer that lights it. **Solo** plays only the selected layer. **Stop**
  holds the preview, **Play** brings it back, and **Replay** plays the
  cue again from the end of the cue before. A GO holds it too, and while
  the list runs the footer chip says **Show Tree preview held** until you
  press **Play** (see
  [Seeing it on the rig](#seeing-it-on-the-rig)). In Operate nothing
  previews, as everywhere in the tree: **Play** and **Solo** stay in view,
  greyed, and say why.
- **Undo.** Every edit is one step of the tree's, on the one history:
  **⌘Z** in the Show Tree takes it back.
- **↩ Show Tree** puts the page back, with the cue — and the layer the
  Workbench had selected — selected in the tree. The Workbench goes back to
  Build, loaded as it was there. Leaving the tab does the same; coming back
  opens the cue again.
- **Esc** backs out one level at a time. A palette opened over the page
  goes back to the page first, then the next Esc is **↩ Show Tree**. Your
  edits stay ([Backing out](build.md#backing-out-esc)).

## Quick start

### From a chaser you already have

1. **Upgrade This Show…** (the Show Tree's header, the File menu, or the Run
   tab when there is no cue list) → tick the chasers you want. Each becomes
   a cue list that plays exactly as the chaser did. What repeats from step
   to step is set once and tracks
   ([below](#what-repeats-is-set-once-and-tracks)). See
   [An old show: upgrade it](#an-old-show-convert-it).
2. A sheet says what was made:
   - **Plays the same**: each cue's channels checked against its step's.
     *0 channels differ* means every cue puts out what its step did;
     otherwise it names each cue that differs and by how many channels.
     It compares the cues as they stand, not mid-fade; effects (EFX, RGB
     Matrix, effect palettes) play as they are on both sides.
   - **What each step became**, a row per cue:
     - Each step became a cue. Its number comes from the step's cue
       number, else from a name like `0.0.4-SHOUT`, else its position.
       Fades, hold and note are kept.
     - A scene of groups and palettes became a layer.
     - A step's collection used inside another step became an
       **include**.
     - A collection inside a step that is **no step itself** (a
       `0.0.0-base` every step holds) is read into the cue: its scenes
       become the cue's layers, as the step's own do. One that plays
       nothing is left out. **Collections read into the cues** lists
       them.
     - Anything else plays as it is (▣). That covers raw channel values,
       EFX, RGB Matrix, a scene with its own fades, and so on.
       **Played as they are, and why** gives the reason once per
       function, with how many times it occurs. To edit one, open it from
       the tree ([how](#adding-layers)).
     - A chaser of raw scenes with their own fades (a looping par chase)
       plays the same too: the list fades from one scene to the next as
       the chaser did, even when a step is shorter than the fade.
   - **Set once, then tracking**: the cues that track and what each no
     longer repeats, with the releases made
     ([below](#what-repeats-is-set-once-and-tracks)). In the table, **⤳**
     marks a cue that tracks and **○** a layer released when its cue
     ends.
   - **Two scenes on one group**: where two scenes in one cue set the same
     group, the chaser ran both, HTP on intensity and LTP on the rest. The
     cue list keeps the later scene's values, and the check above shows
     whether that changes anything.
   - **Mixes and notes**: where a cue includes another at full and sets
     the same fixtures lower itself (0.0.5 includes 0.0.4's StepTops at
     full and has its own at 45%), the chaser showed the brighter level.
     Where the tree's rule would change that, the cue **mixes** (see
     [Who wins](#who-wins)): the include plays beside its own scene, so it
     looks as it did. The sheet names each such cue and how many channels
     the rule would change. Cues where the rule plays the same are left
     alone.
   - **Import in place** (ticked): the chaser, and the collections and
     scenes only it plays, are filed under `Imported/<chaser> (originals)`
     in Build ▸ Scenes, and a Show timeline that played the chaser
     plays the list. Nothing is deleted; **Restore original** puts it all
     back ([how](#an-old-show-convert-it)). Untick it to keep both side by
     side.
   - **Fire the cue list from what fires the chaser now** (ticked): VC
     buttons, VC Cue Lists, sliders, speed dials, clocks and audio
     triggers that played the chaser, the main cue list and its cue-list
     number move to the new list. It is part of
     the import's undo step: **Undo** puts them back on the chaser. Untick
     it to leave them on the chaser. It isn't offered when nothing fires
     the chaser.
   - **Undo import** takes the whole import back; **Done** keeps it.
3. Click a cue. In Design mode it plays on the rig. Open a layer and change
   it.

#### What repeats is set once and tracks

A chaser repeats whatever stays on: the same `0.0.0-base` collection in
every step, the same scene in three steps running, the step before's
collection inside the next. The import reads that the way a console
would:

- it is **set in the first cue** where it appears, and the cues after it
  **track** it, as long as it appears in each step in a row. Those cues
  don't repeat it;
- in the **last cue** where it appears, its layer is ticked **Release**,
  so it leaves when the next step doesn't play it (a layer that only
  tracked into that cue gets a Release layer of its own there);
- after a **gap** (in steps 1 and 2, not 3, back in 4) it is **set
  again** in the cue where it comes back;
- an **include** of a step whose layers the cue before already plays is
  taken out: tracking brings them.

"The same" means the same function (the same scene, EFX or collection
member), not two that happen to set the same values. The first cue stays
**Block**. Every cue is checked: one that would then play differently stays
Block and repeats what it has, as before. Where anything tracks, the list
is **Tracking**; where nothing repeats, it stays Non-tracking. The sheet's
**Plays the same** check runs on the result.

**To go further:** select the list → **Convert to Tracking…**
([how](#convert-to-tracking)). It also tracks values that only repeat what
is on stage (two scenes with the same looks) and makes cues Cue-only where
that saves repeating. It shows what it will change, and every cue then
plays exactly as before.

By hand instead (or after it, to go further):

1. Select the list and set **Mode: Tracking**.
2. Pick a **Base cue**.
3. Tick **Release** on layers that should leave when their cue ends.
4. Delete layers that only repeat the cue before.
5. Remove includes of the cue before (the cue page, **Includes**, **−**).

*Next cue receives* on each cue page shows what carries on as you go.

### An old show: convert it

A show made the QLC+ way (scenes, collections, chasers, no Show Tree)
opens as it is: nothing is converted on load, and it plays and saves as
before. The Show Tree tab says so once, in a line at the top: *This show
has 2 chasers that work like cue lists (Full Show, New Chaser 8). They
play as they are; Upgrade This Show… makes them Show Tree cue lists,
checked, when you want.*
**Upgrade This Show…** opens the upgrade (below); **✕** puts the line
away for this show. **Upgrade This Show…** is the one way in: in the File
menu, the Show Tree's header, the Run tab when there is no cue list, and
Build's **Send to Show Tree…** (the same dialog with just that chaser
ticked; [below](#send-to-show-tree-from-build)).

**Upgrade This Show…** lists every chaser of the show, told apart by how it
runs:

- **Cue list**: it waits for GO on some step, has notes or cue numbers,
  answers to a cue-list number, is the show's main cue list or plays in
  a VC Cue List. It is ticked, with its plan below: the cues, layers, ▣
  rows, includes and nested collections it would make, and **Plays the
  same**: the import's channel-by-channel check, run without changing
  anything.
- **Effect**: it only loops on its own timing (a strobe, a par chase, a
  pan sweep). It is not offered: it stays a function, and plays as a ▣
  layer wherever you drop it on a cue. Tick it if you want it as a list
  anyway.

**Upgrade** imports each ticked chaser in one of two ways (**Convert
by**), and the whole upgrade is one undo step:

- **Import in place** (the default). The list takes over from the chaser:
  - the list is linked to the chaser it came from;
  - the chaser and the collections and scenes only it plays go to
    `Imported/<chaser> (originals)` in Build ▸ Scenes. What the list
    still plays as it is (a raw scene on a ▣ row) and what another
    function plays stay where they are;
  - VC buttons, VC Cue Lists, sliders, speed dials, clocks, audio
    triggers, Show timelines, the main cue list and the cue-list number
    fire the list instead.
- **Import beside the chaser**: the list is made and both stay, as the
  plain import does.

#### Send to Show Tree, from Build

A chaser you are working on in Build goes over from there: load it in the
Workbench and click **Send to Show Tree…** in its header, or right-click
its row in **Build ▸ Scenes** → **Send to Show Tree…**. It opens **Upgrade
This Show…** with just that chaser ticked and nothing captured; its plan
says whether it **Plays the same**. Upgrade it and the Show Tree comes
forward with the new list selected; close without upgrading and nothing
changes. ⌘Z undoes the upgrade. A chaser the tree made, or one sent
already, has the item greyed with the reason.

The list's page says where it came from. **Restore Original…** (on the
list's page or its right-click menu) undoes Import in place: the list
leaves the tree, with any change made to it since; the chaser and its
originals go back to their folders; and what fires the list fires the
chaser again. It asks first and is one undo step.

Until then the originals are **view only**. Click the chaser, or a scene
or collection only it plays that the list doesn't play as it is, in the
Functions tab or Build, and it opens greyed under *Original from the
import, kept for Restore original*, naming the cue to change instead (*The
show plays the Show Tree's cue list Haunted Variety Show; edit cue 6.1
Backout there*), with **Show in Show Tree** going to that cue. Editing an
original would change nothing that plays. That includes a scene left
where it was filed (an Eos show's *Eos/Preshow*, say) and one Capture into
palettes took out of the list. A scene the list plays as it is (a ▣ row)
is still yours to edit, as is one something else plays too: editing it
changes the show. What the tree made itself keeps *Made by the Show Tree
— edit it there*.

**Raw scenes into palettes.** A ▣ row that plays a scene of raw channel
values has **Capture into Palettes…** (on its page and its right-click
menu). It reads the scene fixture by fixture into Dimmer, Colour,
Position and Gobo looks that put out exactly its values, reusing the
show's palettes where one plays the same value and naming new ones as the
show names its own. Fixtures with the same looks become one layer (on a
group when one holds exactly them). What no look plays exactly (an
effect-mode channel, say) stays raw in a scene of its own, *Wash-Red
(rest)*, beside the new layers. It asks with the plan, then changes every
cue that plays the scene as it is, but only where every cue of the list
then puts out exactly what it did; a cue that would change keeps the
scene. The scene itself is kept. One undo step. A scene with its own
fade times, a transition, a blend mode or a speed master isn't offered:
a layer would play it differently.

### Upgrade this show

**File → Upgrade This Show…** (or **Upgrade This Show…** on the old-show
line, or the **Upgrade This Show…** button the Run tab shows while there is
no main cue list) is the converter with everything around it, in one place. Nothing
happens until you press **Upgrade**, and none of it is needed: a show
built the old way keeps playing as it always has.

**1. Chasers and collections** lists every chaser and collection with
what would become of it:

- a **cue-list chaser**, ticked: *cue list:* its cues and layers, and
  **Plays the same** (the channel-by-channel check). Untick it to
  **leave it alone**;
- an **effect chaser**: *kept as a function*;
- a **collection**: *read into the cues of* the ticked lists that play
  it, or *leave alone* (it plays as it is; drop it on a cue for a ▣
  layer). One already filed by an import says so;
- a chaser already **upgraded in place**: greyed, with why (*Upgraded
  already: cue list Haunted Variety Show*) and **Restore Original…** on its
  row, which asks first and is one undo step.

The chasers the Show Tree makes for its own cue lists aren't listed; a line
under the table counts them. When nothing is left to upgrade, the dialog
still opens and says so (*Nothing left to upgrade*), so you can see why and
put a chaser back. The Show Tree's header shows **Upgrade This Show…** only
while there is a chaser to upgrade. **File ▸ Upgrade This Show…** shows
while the show has something to upgrade: a cue-list chaser that is not a
Show Tree cue list yet, or a raw scene the tree plays that Capture would
make palettes of. It comes back by itself when an import brings some.
(**Restore Original…** on a cue list's page puts one chaser back.)

**2. Raw scenes into palettes** lists the raw scenes the tree plays on ▣
rows, and the ones a ticked list would. Tick one to **Capture it into
palettes** (as above): the row shows how many layers and palettes it
makes and what stays raw; select it for the looks. None is ticked for
you. A scene that can't be captured says why (its own fades, say).

**Convert by**: in place (the default) or beside the
chaser. **Upgrade** converts the ticked chasers, then captures the ticked
scenes. A capture still keeps the scene in any cue that would come out
different. The whole upgrade is **one undo step** (*Undo Upgrade this
show*). **Restore Original…** later puts one chaser back.

### From an Eos show

**File ▸ Import ▸ ETC Eos Show (ASCII .asc)…** brings an Eos-family
desk's show in: its patch, groups and palettes, and each of its cue lists
as a tracking cue list here, in Eos's cue numbers. See
[Importing an Eos show](coming-from-eos.md#importing-an-eos-show).

### Three cues with the mouse

Use your own group and palette names in place of Towers, USTs, Blue and Red.

1. **+ Production**. Then, with it selected, **+ Cue List** named
   `01-Opener` (a leading number numbers its cues: the first is 1.0.0). A
   new list is **Tracking**.
2. **+ Cue** → **1.0.0**. Type the name `Preshow`.
3. Drag **Towers** from the Library (All → Fixture Groups) onto the cue's
   page, or onto the cue in the tree: that makes a layer. What will take it
   lights up. Drag **Blue** and a dimmer palette onto the layer's row.
4. **+ Cue** → **1.0.1** `Verse`. Towers is there already, grey: *tracked
   from 1.0.0 Preshow*.
   - Drag **USTs** onto the page and **Red** onto its row.
   - Click the grey Towers row. On its Dimmer row, **⋯ → Level…** 100 sets
     it in this cue.
5. **+ Cue** → **1.0.2** `Out`. Set its **Mode** to **Block**: it starts
   from nothing, so with no layers it is dark.
6. The list plays as the chaser **01-Opener**. GO it from the **Run** tab (⌘↩ from
   anywhere), or pick it in a Virtual Console Cue List.

### The same, typed

Click the command line (or press **:** in the tree), then:

```
list "01-Opener"
cue + "Preshow"
Towers colour Blue dimmer 45
cue + "Verse"
USTs colour Red
Towers dimmer 100
cue + "Out" block
```

- `list "…"` makes a **Tracking** list in the selected production (or the
  only one), as **+ Cue List** does.
- Each `cue +` adds a cue after the selected one and selects it, so the
  lines after it act on that cue. `cue + after 1.0.1` puts it after another.
- `Towers dimmer 100` in 1.0.1 brings the tracked Towers layer into the cue,
  keeping its Blue.
- Every line is one undo step.

To learn the command line step by step, the course has a short class on
it: [Lesson 2.8, Typing the show](https://sandinak.github.io/qlcconsole/class/2-8/).

## Adding layers

Drag from the Library onto the **tree** or onto the **page** on the right;
both take the same drops. What will take the drop lights up: a cue's or a
layer's row, or the page. The line at the top right says what a drop will
do before you let go, for example *"one layer on Towers + USTs in 1.0.0
Preshow (⌥: a layer for each group)"*.

- **Several groups (or fixtures) dropped together make one layer** on all
  of them. Hold **⌥** as you drop for a layer each, in one undo step.
- **+ Layer** does the same with what is selected in the Library: one
  layer, or **⌥-click** (or its arrow → *A layer for each*) for one each.
- **Onto a layer**, groups are added to that layer. That works on its row in
  the tree, its row on the cue page, or anywhere on its own page.
- **Onto a grey (carried-in) layer**, the layer is brought into this cue
  with the new groups added, keeping the values it carried. This is one
  undo step.
- **A palette** onto a layer sets that layer's look. Onto the cue (its row,
  or the page outside a layer) it is a **cue look**.
- **A function** (an EFX, an RGB Matrix, a scene with channel values) onto
  a cue plays as it is, as a layer of its own (▣). The tree doesn't set
  its looks, and it has no Release. Several dropped together make a layer
  each, in one undo step.
- **To edit what a ▣ layer plays**, double-click it, or right-click →
  **Open "Haze"…**, or select it and press **Open** on its page. The
  function opens in its own editor in the Workbench (the scene,
  EFX, RGB Matrix, collection or chaser editor): the Workbench docked
  beside the tree when it is open there (**↩** comes back to the cue),
  Build's otherwise. What you change there is what the cue plays. The page lists where else the function plays
  (**Also in:** other cues, the show's own collections and chasers): those
  change too.
- **Below the tree's last row**, a drop is a new layer in the selected cue
  (or the selected layer's cue): *"New layer in 1.0.3 Out: Towers"*.
- After a drop on the cue page, the cue stays selected, so you can keep
  dropping.
- **To change the order**, drag a layer up or down, in the tree or in
  the opened **Layers** on the cue page: a line shows where it goes. Where two layers set
  the same thing on the same light, the lower one wins. **⌥** makes a copy.
- **To make two layers one**, drag a layer onto the middle of another: that
  row lights up, and they [merge](#split-and-merge-layers).

**Without dragging.** In the Library, **Return** (or a double-click) does
what a drop on the tree's selection would:

- a **cue** selected: the groups or fixtures selected in the Library become
  a new layer (several: one layer; **⌥Return** a layer each), and the cue
  stays selected for the next; a palette becomes a cue look;
- a **layer** selected: groups join it, a palette sets its look;
- a function: a layer that plays it; a target: Position aims at it.

The line at the top right says what Return will do. **⌘F** from the
Library (or **/** in the tree) jumps to the Library's filter: type a few letters and press
**Return** to add the first match (or what is selected); **↓** goes into the
list, **Esc** back to the tree. Each add is one undo step.
- To take a group out, right-click a layer on several groups →
  **Remove from Layer ▸** and the group (never its last).

A layer stays **one layer** when its groups change. Added to in a cue it was
tracked into, it takes the tracked layer's place and values. Added to where
it is set, the change carries on to the cues it tracks into.

### Split and merge layers

- Right-click a layer on several groups → **Split Layer (One per Group)**.
  You get a layer per group (and one on its fixtures), each with the same
  looks. Nothing on stage changes, and the pieces keep tracking as the layer
  did: where the same layer is set again in a later cue, it is split there
  too.
- **Merge Layers** makes one layer from several layers of one cue:
  1. In the tree, click one layer, then **⌘-click** the others (or
     **⇧-click** to take the rows between).
  2. Click **More ▾ → Merge** in the header, or right-click one of them → **Merge N
     layers**.

  Both are greyed until two or more layers of **one** cue are selected (a
  grey ⤳ row or a layer of another cue in the selection greys them). The
  merged layer is selected, and it is one undo step.

  Or **drag a layer onto another** of the same cue, in the tree, in the cue
  page's **Layers** or in the Workbench: over the middle of a row it lights
  up and the two merge; over its top or bottom edge a line shows, and the
  layer goes there instead. The layer you drop on keeps its place and name.

  Merge is **refused,
  with the reason**, rather than guessed, when:
  - they set an attribute differently (*"Towers sets Colour to Blue, USTs to
    Red"*);
  - one is released and another isn't;
  - merging would change what a later cue plays (*"Merging would change what
    cue 0.0.5 plays on USTs (Dimmer)"*).

### Editing several layers

Select several layers in the tree (⌘-click, ⇧-click) — of one cue or of
several — and the page edits them **together**:

- the header says *"3 layers in cue 0.0.1 Startup — edited together"* (or
  *"in 2 cues"*), with their names and how many fixtures they hold;
- **Release** is ticked when all are released, empty when none are, and
  part-ticked when some are; a click releases them all (and, when all
  already are, carries them all);
- each attribute row shows the value they **share** (grey when it comes
  from elsewhere) or *mixed*; *8 of 12 lights* adds up the ones that have
  that attribute, and what none of them has is on the **ⓘ**, as on one layer;
- whatever you set there — a palette dropped on the page, **⋯ → Set to**,
  **Level…**, **Colour…**, **None**, **Clear**, Spread / Grouping / Cross —
  goes on **every** selected layer, in one undo step;
- right-click: **Release After This Cue** and **Untrack From This Cue** act
  on every selected layer, grey (carried-in) rows from other cues included,
  in one undo step. When some are released already the item says *"2 of 3
  released"*; Untrack is for grey rows only, so with a layer set in its own
  cue in the selection it is off and says why;
- right-click one of them → **N selected layers** → Release on / off, Set
  look, Clear look, Split each; **Merge** and **Delete** take the selection
  as before;
- on the command line, start with the attribute and it acts on them all:
  `colour Blue`, `dimmer 45`, `release on`.

The Design preview shows the cue of the layer you clicked last.

### Several groups as one

*Towers* is *SL* + *SR*: one name to light them by, in any cue, list or
production. It is a **fixture group** made of the two.

- **Make one:** in the Library, select the groups, lights or Stage Groups
  (⌘-click), right-click → **2 Groups ▸ New Fixture Group (Light
  Together)…**, and name it. Or type `set "Towers" SL SR`.
- **It keeps up with the groups it is made of.** Add a light to *SL* and
  *Towers* has it too; take one out and it leaves. To hold it as it is,
  untick **Keep up with changes to SL, SR** as you make it, or later
  **Keep Up with SL, SR** in the group's **Group** menu on the Fixtures tab.
  A light a Stage Group brought in is copied as it is now: to follow the
  plot, use the Stage Group itself (below).
- **Its heads lie as the lights stand on the stage**, each group's own
  layout kept whole. **Effects run across** in the window says which way
  chases and waves go over them: the stage from the front, from above, or
  [the group's own grid](fixture-manager.md#effects-run-across).
- **Take lights out of a group cues use** and you are asked first, with the
  cues named; add some and a line says which cues change, with **Undo**.
- **Groups that are alike:** right-click a group → **Select ▸ All
  Similar Groups** selects every group in the same folder made of the same fixtures (as
  many of each kind) and as many heads: all the truss tops, say, but not
  their RGB-only groups. Then make one group of them.
- **Use it** as any group: drag it onto a cue, or type its name
  (`Towers dimmer 45`). It stays one layer, and keeps its tracking, however
  its lights change.
- **A layer you built from separate picks** becomes one group too:
  right-click the layer → **Layer Tools ▸ Make This Layer One Fixture
  Group**. Its looks stay, and so do the cues it tracks into. If a group with
  exactly those lights exists, it is offered first. When an effect or a fan
  in the layer would run in a different order, the window says in which cues.

### Stage Groups in a cue

A **Stage Group** ([made in Plot layers](lighting-studio.md#grouping-stage-features):
*Fountain SR*, *Band*) says where things are. The Library lists the ones with
lights in them under **All → Stage Groups**, nested as in Plot layers. Drag
one onto a cue, or type its name, and the layer is on its lights.

- **Lights only.** Risers and scenery are ignored, and so is anything that
  isn't a light: a flame, a hazer, a relay, a pump or a motor filed there is
  never in the layer. Hover the row to see what is left out. Pick one of those
  by itself to use it.
- **The cue follows the plot.** Mount another light on the fountain and the
  cue lights it. In Design you are asked first, with the cues named:
  **Change 12 Cues**, **Keep the Old Lights in Those Cues** (they get a
  fixture group of the lights they had) or **Cancel**, which puts the plot
  back. Moving things about never asks, because the lights are the same.
- **If a fixture group has the same name** and other lights, typing the name
  asks which: `stage "Fountain SR"` or `fixture "Fountain SR"`.
- In 0.6 the layer opens as a set of the same lights, with the same colours
  and levels. It no longer follows the plot, and an effect on it goes from one
  light to the next instead of across the stage: two bars hung one above the
  other run one after the other there, and together in 0.7.

### Group sets from older shows

Shows made before 0.7 can have **group sets**, made with *Make Set…*. They
play as they did, and the Library lists them among the fixture groups as
*"Towers (old set: SL + SR)"*. Right-click one → **Turn into a Fixture
Group**: every cue that uses it uses the new group, in one undo step. If an
effect or a fan would then run in a different order, you are asked first.
**Rename Set…** and **Delete Set** (refused while a cue uses it) are there
too. No new ones can be made.

What is laid out across several groups goes by where the lights are:

- **Spread by where they stand.** Each member keeps its own head layout, and
  whatever is laid out across the set goes by the fixtures' places on stage,
  not by group or patch order. An effect lays out over the rig as it hangs.
  A line aim numbers the lights along the line by where they hang, so the
  towers on both sides and the spots between them interleave (see
  [Line aims](#line-aims)).

### Child layers

A **child layer** is on part of its parent: one member of its set, a group
inside it, or some of its fixtures. *Steps: White, Base* with a child *US:
Red* — US is Red and still at Base; the rest of Steps stays White.

- **Make one:** hold **⇧** as you drop groups onto a layer (on its row in
  the tree, its row on the cue page, or its page). With **⌥⇧**, a child
  each. Or right-click the layer → **Add Child Layer** (the groups inside
  it, or the Library's selection), or type `US in Steps colour Red`.
- A child must be **inside** its parent. If it isn't, the hint says so:
  *"Floor isn't part of Steps: a child layer is on part of its parent"*.
- **It sets only what it sets.** The parent lights the rest of it, and its
  page shows those values grey: *"Base — from Steps (parent)"*. The line over
  its rows names it: *"A child layer of Steps"*. Cue looks
  reach the parent, not the child.
- **No show-through.** Where the child sets something, the parent doesn't
  light it there at all. A child at 20% under a parent at full is at 20%,
  not full.
- **The parent's effect works from the child's level.** A Breathe, Wave or
  Candle on the parent keeps running on the child's lights, and scales each
  from its own level: a child at 20% breathes between 0 and 20%, not up to
  the parent's full. On a light with no dimmer (an RGB bar) the same goes
  for its colour. A light nothing gives a level still breathes from full.
- In the tree a child sits under its parent's row. Deleting the parent
  deletes its children (one undo step). A parent can't lose fixtures its
  children need. Split and Merge refuse a layer with children.
- Carried into later cues, a child keeps its parent (*"⤳ US (in Steps)"*).
  A later cue that sets the parent's colour sets it on the child too — this
  cue beats earlier ones.

### Where layers overlap

Two layers of one cue on fixtures in common (*All* and *Some* inside it)
don't fight: on each fixture, for each attribute, one of them sets it — the
same rule as everywhere else in the tree, see [Who wins](#who-wins). The
other isn't lit there for that attribute, so a lower level is never
overridden by a higher one (no highest-wins show-through); what only one of
them sets, it plays.

Overlap is **per head**: a group made of a fixture's heads covers only
those heads. A mover with a colour ring made into **Movers** and **Ring**
groups (see [Colour rings](#colour-rings)) has two layers that don't
overlap at all, though they are the same fixtures. A layer on the whole
fixture and one on its ring do overlap on the ring: the lower layer wins
the ring, the whole-fixture layer keeps the rest.

## Setting looks

A layer's page has one row per attribute, in sections. Each section has its
icon left of its bold title and a band behind its rows (the bands alternate
a shade apart, in the theme's own colours), so a long effect's settings
don't run into what follows:

| Section | Icon | |
|---|---|---|
| Colour | colour wheel | Colours dropped together are colour 1, 2, 3 |
| Dimmer | bulb | |
| Position | arrows | Formation, Spread, Grouping and Cross indented under it when it aims at a line ([Line aims](#line-aims)) |
| Gobo | gobo | |
| Beam | a beam | A title row of its own; Zoom and Focus / Frost / Iris indented under it, each resolving on its own |
| *kind* effect | script | One section per effect kind (Colour effect, Position effect…), plus an **Effect** row to add one; indented under each, what it runs on and each of its settings ([Effects](#effects)) |

**Only what these lights can do has a row.** What none of them has is on the
page's **ⓘ** and on the mouseover of *Contains*: *"These lights have no pan,
tilt, gobo or zoom."* Add one light that has it and the row is there. A value set anyway, or tracked in
from an earlier cue, keeps its row, so you can see it and clear it.

**Lights that don't move** (pars, profiles) say where they point in place of
a position to set: *"Fixed: all 4 point centre stage. Show on the Plot"*. The
link picks them on the plot, where they are hung and aimed. A target set on
them for an effect to go by (where a spread starts) says *used by the
effect*: clear it and the effect loses it.

**There is no Shutter row.** A shutter opens by itself on a light given a
level ([Auto-open shutters](other-improvements.md#auto-open-shutters)), and
strobing is an effect, for any light: on the **Effect** row, **⋯ ▸ Design a
New Effect…**, then **Strobe** ([Strobe](effects.md#dimmer)). To close a
shutter on purpose, drop a **Shutter** palette on the layer; it then has its
row, as every shutter value an older show holds does.

Over the rows, right under **Play** and **Solo**, the **This cue:** strip
holds what the layer does in this cue: **Release** (hover it for what it
does). Play and Solo only preview; what is in the strip is programmed.

Each row shows its value, where it comes from, and four controls:

- **A value set here** is plain. **One that comes from elsewhere** is grey
  and italic and says where: *"Blue — from cue 1.0.0 Preshow"* (a cue look),
  *"Intensity 45% — tracked from 1.0.0 Preshow"*, *"… — included from …"*,
  *"… — base, from …"*. A row with nothing on it shows —.
- **Spots only** (or *all but F1-Leds*, or *8 of 12 lights*) appears when only some of the layer's
  lights have that attribute (or, for a gobo by name, that gobo). The rest
  ignore the look; hover to see which ones. Under Position it says where
  those that can't move point: *"Front Pars are fixed: centre stage."*
- **✎** opens the value's palette in the **Look Editor** at the bottom of the
  tab (the Build tab's, see
  [The inline Look Editor](build.md#the-inline-look-editor)). A
  named palette is shared, and the editor says so: changing it changes every
  cue and scene that uses it. It closes when you go to another cue, so a
  change meant for that one isn't made to a palette left open.
- **⋯** opens a menu:
  - **Set to** (or **Set in This Cue**, for a grey value): any palette of
    that kind, the ones you used recently first.
  - **Update Cue X**, for a tracked or included value: see
    [Changing a tracked value](#changing-a-tracked-value).
  - **Level…** (Dimmer) or **Colour…** (Colour): a value you pick, in a
    strip that opens at the bottom of the Show Tree (inside the window,
    never behind it). It opens **at the value the layer plays now** (a Blue
    layer opens on blue, a 50% one at 50%; with none yet, 100% or white, which
    **Apply** sets), and the stage shows each change
    as you make it; the Colour picker carries the **stage swatches**
    (Flesh, Blacklight, the fluorescents, Tungsten...). **Apply** or Return
    keeps it, as one undo step, and reuses a palette that already plays that
    value instead of filing a new one; **Cancel** or Esc puts the row back
    as it was. See
    [Values you pick or type](#values-you-pick-or-type).
  - **Fade In / Out**: the look's own times, delay and curve
    ([Fade curves and delays](#fade-curves-and-delays)).
  - **Its Own Colour / Dimmer** (on an effect row): see
    [Effects](#effects).
  - **None (off here)**: the attribute is off in this layer, whatever it
    would inherit.
  - **Clear (inherit)**: takes this layer's value away, so the row inherits
    again.
  - **Delete … from This Layer**, at the bottom: the same, named for the
    row, such as **Delete Dimmer Effect from This Layer** or **Delete Colour
    from This Layer**. A palette from the Library stays in the show. It is
    greyed on a value that comes from another cue: **None (off here)** stops
    that one.

Setting anything on a grey layer makes it this cue's own, in the same undo
step, with its carried values kept.

**Cue looks.** A palette dropped on a cue (or `cue look …` typed) is a look
for the cue. It reaches every layer of the cue's own that doesn't set that
attribute itself. It does not reach grey (carried-in) layers. Before you let
go, the hint says how far it reaches: *"Blue → cue look on 1.0.0 Preshow:
reaches 2 of 3 layers"*.

**A Dimmer look on fixtures with no dimmer channel** (RGB bars, pixel heads)
dims their colour: Blue at 19% goes out as a dim blue, and the Rig Overview
shows it that way.

### Who wins

**One rule, up and down the tree: for each fixture and attribute, the most
specific source wins.** (Between a cue and everything outside it, such as
the Simple Desk, a hit or an effect, see [What wins](what-wins.md).) From
least to most specific:

1. what **tracked in** from earlier cues — a later cue's value over an
   earlier one's;
2. an **included** cue (the later include first);
3. the **cue's looks**;
4. the **layer's** own looks;
5. a **child layer's** own looks;
6. an **effect's own** looks (they belong to that effect, inside it only).

Where two layers of a cue set the same thing from the same level of that
list — two layers' own values, two cue looks reaching them, two tracked
values from the same cue — the **deeper** one wins (a child, wherever it
sits, as a child beats its parent), then the **lower** one in the cue. That
is the same rule read along the cue: further down is nearer the point of
use, as a child is under its parent and a later cue after an earlier one.
There are no exceptions to it for overlaps: an overlapping layer's own
value beats a cue look reaching a lower layer, because a layer's own is
more specific than a cue look.

*Example.* Cue 2 has a cue look **Blue**, a layer **Steps** at *Full* with
a child **US** (a group inside Steps) at *20%*, and below them a layer
**Floor** at *50%* that overlaps US and part of Steps. Cue 1 left **Red**
on Steps.

| Fixtures | Colour | Dimmer | why |
|---|---|---|---|
| US | Blue | 20% | Blue: the cue look reaches Steps, and US is lit by its parent for what it doesn't set. 20%: a child beats its parent, and is deeper than Floor |
| Steps in Floor | Blue | 50% | Floor is lower than Steps, and both are layers' own |
| the rest of Steps | Blue | Full | the cue look beats the Red tracked in from cue 1 |

**Fixtures with no dimmer channel** (RGB bars, pixel heads) show a Dimmer
as their colour scaled. There the Dimmer that wins dims the colour that
wins: a child's 20% dims the Blue its parent gives, and so does a lower
layer's level. (The layer whose Dimmer wins plays that colour on those
fixtures itself.)

**The one place it doesn't apply: a cue that mixes.** A cue made by
**Upgrade This Show…** from a chaser whose scenes overlap plays them both at once, as the
chaser did (the highest intensity wins). So does a cue that includes
another at a level above its own on the same fixtures: in a cue that
mixes, an included cue's layers play beside the cue's own instead of
giving way to them (what it passes on to a tracking cue is the rule's).
Its page has **Overlapping layers
mix (as a chaser)** ticked and the tree's **F** (Flags) column says **mix**, with a tooltip.
**Convert to Tracking** puts every such cue on the rule where that plays
exactly the same, and lists the ones where it would not, which keep mixing.
Untick the box to put one on the rule anyway.

### Values you pick or type

A level or colour you pick (⋯ → **Level…** / **Colour…**) or type
(`dimmer 45`, `colour #33aa55`) **reuses the palette that plays exactly that
value**. Later you can adjust it everywhere at once by changing that
palette. If several palettes play it, the order is:

1. the one this cue list already uses most;
2. the one you used most recently;
3. the first by name.

Only plain Dimmer and Colour palettes are matched.

When no palette plays it:

- **Typed:** a **new palette** is made, named and filed the way your
  palettes of that kind are. With `Intensity 45%` in `Palettes/Dimmer`,
  `dimmer 30` makes `Intensity 30%` there. Colours get a colour's name or
  hex, as yours do (`Red`, `Sea Green #33aa55`). The command line says
  *reused "Intensity 45%"* or *new palette "Intensity 30%" in
  Palettes/Dimmer*. Undo takes the value off the cue; the new palette stays.
- **Picked:** you get a **one-off** value, just for this layer. It shows in
  the Library's **Recent**, not in All. **Make reusable** next to it on the
  row turns it into a palette in one click, named as above. To choose the
  name yourself, right-click it in Recent → **Make Reusable…**. Either is one
  undo step: undo makes it a one-off again. A one-off that no cue uses any
  more is deleted. Its name says the cue it is in (*30% · 1.0.1 Towers*) and
  follows the cue when it is renumbered, renamed or duplicated.
- **Stored from a board, a game controller or [Edit Live](edit-live.md):** a
  one-off too, named the same way: its value, then the cue and the layer or
  the light (*78% · 7.0.3 Verse 1 Towers*, *Pan 270° Tilt 135° · 1.0.1
  Spot 3*). A fan says both its ends (*30% to 80%*).

### Colour rings

Some movers have a **colour ring**: a ring of LEDs round the lens, driven
by one channel of named colours and chases (off, Red … White,
Red/Yellow-Chase … RGB/Random-Chase). With a definition that makes the
ring a head of its own, **Group ▸ New Fixture Group (Light Together)…** by head type
makes a **Movers** group and a **Ring** group, and each is an ordinary
layer: cascade, tracking, Release and the preview all work on it as on any
group.

- **A Colour look on the Movers group** sets only the colour wheel; **on
  the Ring group**, only the ring; **on the whole fixture** (or a group of
  both heads), each its nearest slot.
- **Which slot a colour picks**, on a wheel and on a ring alike: black is
  the ring's **off** (a wheel has no off and stays on its open/white slot —
  the dimmer makes it dark); white or a grey is **White**; any other colour
  the slot of the **nearest hue** (dark orange → Yellow on the ring, Orange
  on the wheel; pink → Red; teal → Cyan). A dim colour still picks its hue:
  the ring has no dimmer.
- **A chase is no colour**, so it is picked by name: in the Look Editor's
  **Wheel / ring** list, or typed — `Ring colour Red/Yellow-Chase` makes (or
  reuses) a palette named after it. Where a wheel or ring has no slot of
  that name it plays the look's colour instead.
- **A gel or a white by number**: `Specials colour L201`, `Front colour
  3200K` (`Lee 201`, `R80`, `G480`, `E201`, `3200 K` too) makes a colour
  palette named after it (*L201 Full C.T. Blue*, *3200 K*), or reuses the one
  that is already that gel. Each light makes it with its own LEDs; see
  [Gels and whites by temperature](build.md#gels-and-whites-by-temperature).
- **Typing the group:** a group made per head type is named
  *fixtures · type* ("Mover · Ring"); the type alone (`Ring colour Blue`)
  names it as long as only one group ends that way and nothing else is
  called that. `"Mover · Ring"` in quotes always works.
- **"Applies to N of M"** counts the ring like a wheel: a Colour look on a
  Ring group applies to all of it.

With a definition that keeps the ring in the spot's head (or in no head), a
Colour look sets **both** the wheel and the ring, each to its nearest slot
— the same in either mode. To set them apart, move the fixtures to a
definition with the ring as a head of its own (Fixture Manager → **Change
Definition…**).

### Gobos by name

A gobo look can mean *the same gobo* on fixtures with different wheels.

1. Open the look in the Look Editor (✎).
2. Pick the gobo on one type's wheel (**Wheel of** chooses the type).

The look takes that gobo's name (for example "Dots"), and every other type
plays **its own** gobo of that name. A type whose wheel has none ignores the
look, and *applies to* counts only the fixtures that have it. The editor
lists, per type, what each one plays.

- Pick a slot on another type's wheel and it is kept for that type. This
  helps when the names differ ("Dot Ring" on one, "Dots" on the other).
- **Gobo name** changes the name. Each type finds its gobo by the first of
  these that finds anything:
  1. glass **loaded** in that very light under the same name (a "Moon" you
     named in [Gobo Wheels](lighting-studio.md), in whichever slot that
     light carries it: slot 3 in one, slot 5 in another);
  2. a slot **picked** for that type;
  3. the **same name**, where case, spaces, `-` and `_` don't matter. A
     gobo's picture names it too, with its folder: `ClayPaky/gobo00006` (a
     picture name only ever matches that picture). A slot with named glass
     loaded in it goes by that name, not the definition's;
  4. **singular or plural**, ignoring the word "gobo" and numbers: "Dot",
     "Dots" and "Gobo 3 Dots" are the same;
  5. the **one** slot whose name starts with or contains it, for 3 letters or
     more ("Breakup" finds "Breakup Rotating").
- If a step finds **more than one** gobo on a type ("Dots" when the wheel has
  only "Dots Shake" and "Dots Rotating"), nothing is guessed:
  - that type ignores the look;
  - the row says *"ambiguous: pick per type…"* (hover to see which);
  - the link opens the Look Editor so you can pick the gobo on that type's
    wheel.

  The same name twice on one wheel (an "Open", say) counts as one gobo.
- A gobo look that was never named this way plays one DMX value on every
  fixture, as before. Editing a gobo palette in the Look Editor (on either
  tab) names it.

### Effects

An effect palette dropped on a layer (or set from the **Effect** row's ⋯)
runs on that layer's fixtures. On the effect's row, **⋯ → Its own colour /
dimmer** gives it a colour or dimmer that applies inside the effect only
(*"Sinelon in Red"*). On the command line, a colour or dimmer right after an
effect is its own: `Steps effect Sinelon colour Red`.

**Under the effect's row, what it does here**, indented as a line aim's
Spread and Grouping are under Position:

- **Runs on**: the groups it drives and how many fixtures — *"Towers ·
  2 fixtures (Pars hold still and keep the colour and level)"* when some of
  them can't run it. An effect on the cue names every layer it runs across.
- **Moves**: what changes on stage (Position, Colour, Intensity, Beam); not
  there for a script that is no one of those.
- **Colours** (a colour effect): its own colours, else the layer's Colour
  it plays in.
- **Each setting** (speed, size, direction, lengths in the units of
  Settings ▸ Appearance ▸ Units…) with its value and where it comes from: plain when it
  is this cue's own; grey and italic with *"from Effect “Chase”"* (the
  effect palette), *"the “Fire” preset's"*, *"the script's default"*, and
  *"tracked from 1.0.1"* when the effect is carried in. **Runs** says Loop,
  Once or N times.

**Each setting is set on its row, live**, as in the effect designer: a
slider for a number, a list for a choice. While the slider moves, the
effect on stage follows it; let go (or stop pressing keys for a moment)
and the value is kept, one undo step. The setting's **⋯** has values
across its range, a typed value, and **Back to Its Default**.

**Changes: This Cue | Everywhere.** On an effect palette that other cues
share, this row (with *“Fire Spread”, 4 cues*) says where a change goes:

- **This Cue** (the default): the value becomes **this cue's own**. The
  palette is copied into a one-off for this cue first, so the palette and
  its other cues keep theirs. An effect carried in from an earlier cue is
  copied the same way.
- **Everywhere**: the palette itself changes, in every cue that plays it.
  The choice is kept for that palette while the show is open.

An effect that is already this cue's one-off changes in place and has no
choice to make.

**Forked from: fold a cue's own copy back.** A cue that changed a setting
for itself plays its own copy of the palette, and its effect page says
*Forked from “Fire Spread” · this cue's own settings*. **Fold back into
“Fire Spread”** puts this cue's settings into the palette (every cue
playing it plays them) and this cue plays the palette again: one undo
step. The palette's **Used by** counts these copies (*4 cues · 1 cue with
its own copy*), since an edit to the palette doesn't reach them, and its
**which** menu lists them under *Own copies*.

**Make reusable** on an effect one-off names it by the effect and the group
it runs on (*Fire Spread Lanterns*), not by its cue.

**Fire Spread** (and the other effects that spread out from a point) adds two
rows: **Starts from**, the point it spreads out from (the layer's Aim
target, or *Centre stage* with none; pick a target to aim the layer there),
and **Front / Behind**, its two colours as swatches, there whichever way its
Colours is set (a colour picked on *Fire* switches it to *Front and Behind*).
**Ring** has its own two there, **Ring** and **Tail**. When a follow spot in
the cue is on the same target, **Starts from** says *moves with the follow
spot*, and the follow spot's page lists the effect under **Goes with it**
([Ring](effects.md#ring)).

**Catch** and **Color Catch** ([what they do](effects.md#catch)) run on the
layer's lights that can't point: **Runs on** says how many, and that the
rest are what they catch. With **Catches: A Person** a **Person** row says
who (the layer's Aim target; *Nobody* until you pick one).

**Shadow** ([what it does](effects.md#shadow)) has a **Person** row too, and
under it **Mark**: where that person has to stand for a shadow that tall, how
far that is from the light that throws it, and how tall it is where they stand
in this cue now. It follows the **Shadow Height** slider and a drag on the
plot. **Move … There** puts them on the mark from this cue on, as a move of
theirs in the cue ([Blocking](stage-targets.md)); in a show without Blocking it
moves them for every cue. One Undo either way.

**An effect on the cue is one effect across its layers.** Drop it on the
cue (or `cue look effect Sinelon`): a Sinelon runs across the stage as one,
over every layer of the cue's own, laid out by where the fixtures stand.
Each layer still keeps its own level and colour under it. A layer that sets
that kind of effect itself, or sets it to **None**, is left out. The rows
say *"one effect with Towers + USTs"*. It carries on as one into the cues
it tracks into, until a later cue changes some of those layers.

**Effects fade in and out with the cue.** When a cue starts an effect,
the effect comes up over the cue's fade in. When a later cue releases
or replaces it, it goes like any level change on that cue, from where it
is, with no jump: over that cue's fade in where the level comes up without
it (a breath held at its floor), over its fade out where it goes down.
Only how much the
effect does fades: a dimmer pulse starts as a gentle wobble and grows to
its full swing, while the layer's own level fades on the cue's time as
usual. An effect that carries on into the next cue just keeps running. A
wave such as Breathe can finish instead of fading
([When the next cue comes early](effects.md#when-the-next-cue-comes-early)). A
cue with no fade times starts and stops its effects at once. On the
effect's row, **⋯ → Fade In / Out** chooses:

- **With the Cue's Fades**: the default for a new effect.
- **At Once**: the effect starts and stops at full, whatever the cue's
  fades are.
- **Own Times…**: its own fade in and fade out, in seconds, in the strip
  at the bottom of the Show Tree.
- **Delay…** and **Fade Curve**, as on any look
  ([Fade curves and delays](#fade-curves-and-delays)). An effect with a
  delay doesn't start until the delay is over.

From the command line, `fade` goes right after the effect (or after its
own colour or dimmer): `Steps effect Sinelon fade 2` (in and out),
`Steps effect Sinelon fade in 2 out 0.5`, `fade cue` (with the cue's
fades) or `fade atonce`. On an effect already there, `effect Sinelon fade
2` changes only its fades and keeps its own looks. It is one undo step, and
AI Assist can propose it in Design.

If an effect is let go while it is still fading in, it fades out from
the point it had reached. Effect fades are saved with the show. An
effect saved with no fade setting (a show from before effect fades, or one
written by another tool) opens set to **With the Cue's Fades**, like a new
effect; choose **At Once** on its row if it should snap. A chosen **At
Once** is saved and stays At Once. An EFX or RGB Matrix played as a layer keeps QLC+'s
own handling of the cue's fades: an EFX grows from nothing over the fade
in and stops at once, and an RGB Matrix fades in and out.

**From the effects bench.** An effect tried on groups in Build ▸ Effects
can come here as a new layer: select the cue, then
**Make a layer ▸ Into the Show Tree's cue** in the designer. The new layer
is on the Try on groups, plays the effect, and is selected in the tree.
It is one undo step. See [Make a layer](effects.md#make-a-layer).

## Line aims

A **line target** (drawn in the Lighting Studio, see
[Line targets](stage-targets.md#line-targets)) spreads the lights aimed at
it along it. In the Show Tree a Position can aim at one, with three settings
of its own.

- **Aim:** the Library's **All → Targets** lists the stage targets (a line
  says *"(line)"*). Drop one on a layer or a cue. The Aim palette that
  already points there is used, else one is made (*"Aim DS-Edge"*). Typed:
  `Towers aim DS-Edge`.
- **Spread, Grouping, Cross** are rows under Position, each set and carried
  on by itself:

  | Row | Values | Not set |
  |---|---|---|
  | **Spread** | −5 … +5: +5 end to end, 0 all on the centre, below 0 crossed | the Aim look's own (+5) |
  | **Grouping** | each light, pairs, threes, fours, halves | each light |
  | **Cross** | groups swap sides, or each group flips (mirror) | swap sides |

  Set them from the row's **⋯** (values, or **Spread…** for any), or type
  `Towers spread 0 group pairs cross mirror`. A row says where its value
  came from, as any row does: *"0 — from cue 1.0.1"*.
- **A layer is one formation.** A layer of several groups (*T-Spots +
  USTs*) spreads all their lights along the line as one row, numbered by
  where they hang: hung spots and standing heads interleave. Two layers
  that each set the same aim spread on their own, so each group covers the
  line end to end; for one row across layers, set the aim on the cue.
- **On the cue: one formation.** An aim at a line set on the cue spreads the
  lights of all the cue's own layers along it **as one row**, numbered by
  where they hang along the line across all of them. Towers and the spots
  between them interleave. The cue page's **Line ⋯** (or `cue look spread
  +5`) sets Spread, Grouping or Cross for the cue. These reach only the
  layers whose Position aims at a line, so a wash layer doesn't carry a
  meaningless Spread on.
- A layer that sets **its own** Position, Spread, Grouping or Cross leaves
  the formation and spreads on its own. A formation carries on as one until
  a later cue changes some of its layers.
- **The order strip** under Position shows where each light lands: numbered
  dots along the line, 1 nearest its start, across the whole formation.
- **The plan view** under it shows the same from above: the line, each
  light where it hangs with its beam to its point (numbered as the strip),
  and, as **rings**, where the cue before put the same lights, with the
  sweep between them dashed. It follows Spread, Grouping and Cross as you
  change them: each group in a colour of its own, and crossed lights seen
  as crossing beams (see
  [Reading the strip and the plan](stage-targets.md#reading-the-strip-and-the-plan)).
- **In a window.** On a small screen, **⤢** on the plan (or right-click
  the strip or the plan ▸ **Open in a Window**) opens both in a window of
  their own: resize it, put it on a second screen, and the dots, numbers
  and light names grow with it; the strip there names each light over the
  square where it hangs (cut short in the middle when they are close). It updates as you edit, from the tree rows,
  the cue's Line ⋯, the command line, the pad or undo, and follows the cue
  and layer you select. When the selection has no line aim it says so and
  keeps the last plan, dimmed. There is one window; **Esc** or **⌘W**
  closes it, and its size and place are remembered.
- **Between cues** a Spread change fades over the cue's fade time, so the
  beams sweep.
- **Where each light lands.** Every light takes its own place on the
  line, and each arm of a two-arm beam is a light: eight beams are sixteen
  places, the arms numbered, grouped and crossed one by one (Pairs pairs a
  beam's two arms). At a point each arm aims from where it hangs, so the
  two converge on it. A light
  standing below the line that can't tilt down to it (a beam on a riser
  aimed at the stage edge) lights the people on the line instead, at the
  show's subject height above it. Spread, Grouping and Cross reach only a
  line; at a point or a person every light aims at the target itself. The
  rig views draw each beam from the DMX the light is sent, so a beam that
  lands off its point there is off on stage too.

### Formation palettes

A **Formation** palette holds Spread, Grouping and Cross (any of them) and
works with any line: drop *Pairs crossed* on a layer, or on a cue for the
cue's formation, beside an Aim palette. Set a Spread, Grouping or Cross on a layer and choose **Save as
Formation…** in the Formation menu; edit them in the Everything view's Build
([Formation palettes](build.md#formation-palettes)); typed:
`Towers formation "Pairs crossed"`, `cue look formation "Pairs crossed"`.
They are in the Library under **Palettes ▸ Formation**: drag one onto a cue
or a layer, the same as the **⋯ ▸ Formation** menu. Dropped on one of several
selected cues, it sets all of them, as one undo.

- **Who wins**, setting by setting: the layer's own Spread / Grouping /
  Cross row, else a Formation on the layer, else the cue's formation (its
  own rows, then a Formation on the cue), else the Aim look's own.
- **It shows where it came from.** A **Formation** row sits under Position
  with the palette and what it sets (*Pairs crossed (spread 0, pairs,
  mirror)*), and each row it sets says so: *"Pairs — from Formation 'Pairs
  crossed'"*. The row's **⋯**, and the cue's **Line ⋯ ▸ Formation**, set or
  clear it.
- **Keep a layer's own rows as one.** **Save as Formation…** (on the Spread,
  Grouping, Cross or Formation row's **⋯**, and the cue's **Line ⋯ ▸
  Formation**) asks a name (suggested from the values, *Pairs crossed*),
  makes a Formation with exactly the rows set here, links the layer (or cue)
  to it and clears its own rows, so it reads *"Pairs — from Formation 'Pairs
  crossed'"*. One undo step takes it all back. Greyed when no row is set;
  typed: `Towers formation save "Pairs crossed"`.
- **It tracks** row by row, as the rows do: a later cue's Formation changes
  only what it sets; the rest carries on.
- **It is shared.** Editing the palette changes every cue that uses it.
- **Not at a line:** on a layer whose Position doesn't aim at a line it does
  nothing, and its row says so (hover for why).
- A show with no Formation palettes plays as before. An older qlcconsole (or
  QLC+ 4) reads a Formation as a palette of unknown type: it loads, plays
  nothing, and the cues it was on play the Aim look's own spread. Saving
  the show from such a build keeps the palette but drops its settings.

### Where a stored position lands

A Position that is **stored** pan and tilt (a PanTilt look such as
*UST-0*, not an aim at a target) is shown the same way. Under the layer's
Position row:

- **One line** says where the beams go: *"Lands DS centre, 2 heads off
  stage"*. A beam that lands near a stage target is named for it
  (*"≈ Announcer"*, *"≈ Line 1"*); otherwise by the stage area (US / CS /
  DS, left / centre / right, stage left on the right of the plan), or *off
  stage*, *into the audience* or *into the air*.
- **The plan** (from above, downstage at the bottom) draws the stage's
  outline, its targets, each light where it hangs and its beam to where it
  lands, one colour per group. A beam that misses the stage is dashed and
  ends in a hollow ring. **⤢** opens it in a window, as for a line aim.
  With nothing to draw, the line says so and there is no plan.
- It is worked out from the DMX the way the rig view reads it (the fine
  channel too, and an indexed-pan head's pointing band), with the rig's
  mounting, pan zero, invert and calibration, so it shows what the rig
  will do.

The Look Editor's **PanTilt** page shows the same plan beside the XY pad
when it has lights in context.

## Renaming

A layer's **name** is its own, separate from its groups (until you name it,
it is called after them). Fixtures picked one by one are named by the
whole fixture groups they make up, largest first (*FOH + 1st Elect*), then
any left over (the first three and a count, past four), here and in
*Next cue receives*. The tree shows just the name (what it holds is
in the row's tooltip). The main window shows what it holds: on the cue
page a compact line under its name, and on its page **Contains:**
*"TrussC-RGB (8) · TrussW-RGB (8) — 16 fixtures"*.
There each group is a link that shows it in the Library, and **✕** takes it
out of the layer (one undo step; never its last). A named layer's name
works on the command line as its groups do (`Truss wash dimmer 45`), and
Tab completes it; with a layer selected, the command line says what it
holds.

- **In place, as in the Build tab:** select the row in the tree and
  press **Return** (or **F2**). Type, then **Return** to keep it or **Esc**
  to leave it as it was. An empty name goes back to the groups' name.
- It works the same on a cue (its name; its number stays), a cue list and
  a production.
- Typed: `name "Hero"` names the selected layer (or else the cue); `name ""`
  goes back to the automatic name. Right-click → **Rename…** still works.
- One undo step. A renamed layer is the same layer: it tracks as before.

## Tracking

Select a cue list to set its **Mode**:

- **Non-tracking**: each cue plays only its own layers and includes, as an
  imported chaser does.
- **Tracking**: a cue starts from the one before and changes only what it
  sets.

Each cue has a **mode** too, set on its page or by typing it:

| Mode | Starts from | Passes on |
|---|---|---|
| **List default** | as Track in a Tracking list, as Block in a Non-tracking one | as that mode |
| **Track** | the cue before | everything on stage |
| **Block** (⊘) | nothing: only its own layers and includes | everything on stage |
| **Cue-only** (◐) | the cue before | what it started from: its changes don't pass on |

- **Mode from the menu.** Right-click a cue → **Skip & Mode ▸**
  (**Skip, Blocking & Mode ▸** with [Blocking](#blocking) on) → **Mode ▸** List default /
  Track / Block / Cue-only; with several cues selected it sets them all,
  one undo step. In the Workbench, a layer's right-click menu has the
  cue's **Cue Mode ▸** too.
- **Release and Untrack.** Two words end a tracked layer, and they mean
  the same everywhere (menus, tooltips, the command line):
  - **Release** -- the layer plays in *this* cue, then lets go. Tick
    **Release** in the **This cue:** strip at the top of the layer's page, or right-click the layer
    (in the tree or the Workbench) → **Release After This Cue**; `release
    Towers` on the command line. On a grey row it makes the layer this
    cue's own first.
  - **Untrack** -- the layer never reaches *this* cue. Right-click a grey
    (carried-in) row → **Untrack From This Cue**; `untrack Towers` on the
    command line. The Release goes on the cue it is carried from (the cue
    played before this one), so that cue still plays it and this cue and
    the ones after start without it. Use it from the cue where you notice
    the layer shouldn't be there.

  Either way the layer goes back to what the **base cue** plays on it,
  else dark. Each is one undo step; with several grey rows selected, both
  act on all of them (*Untrack From This Cue (3 Layers)*). Untrack is only
  on a grey row, and greyed with the reason when it can't work: the layer
  comes from an include or is already back at the base cue, the cue before
  is **Cue-only** (a Release there doesn't pass on) or a use of a
  **reusable cue** (a Release there would change every use), or this is
  the first sub-cue (it starts from its cue's look: release it in the cue
  or before).
- **How long it has tracked.** A grey row's **T** reads **⤳ 3**: the third
  cue since the one that set it. Its tooltip says *Set in 1.1.1 Setup ·
  tracking 3 cues*, and *· ends after 1.1.5* when a later cue releases it.
  A released layer's **R** dot says *Release: it ends after 1.1.3
  (released before 1.1.4)*. Right-click a grey row → **Go to 1.1.1 Setup**
  selects the cue that set it.
- **Stopping a scene played as it is.** A **▣** layer (+ Scene, or a
  function dropped on a cue) tracks like any other layer. To stop it, find
  the **last cue it should play in**, right-click its row there (grey if it
  tracked in) → **Release After This Cue**: the cue after plays without
  it. Or right-click its grey row in the first cue that shouldn't have it →
  **Untrack From This Cue**. To keep it in its own cue only, make that cue **Cue-only**; to start
  a cue without it, make that cue **Block**.
- **Base cue.** Pick it on the list's page, or tick *"The list's base cue"*
  on a cue. It is marked ■ base.
- **Includes.** A cue plays the output of the cues it includes, as if you
  stood in them, under its own layers. When the included cue changes, so
  does this one.
  - On the cue page, **+** adds one. A cue that would make a loop (one that
    already plays from this cue) is greyed out with the reason.
  - **−** takes one out; **↑ ↓** reorder them (the later one wins).
  - You can also drag a cue onto another with **⌥** held.
- **Next cue receives**, on a cue's page, says what the cue after it starts
  from:
  - each layer with its values;
  - what goes *back to the base*;
  - what a release leaves *dark*;
  - *nothing* when the next cue is a Block cue.

**Fades and what plays next.** A cue's **Fades** (**In** and **Out**) and
**Next cue plays on** are on its **Edit** tab. **GO** (the default): the next
cue waits for you. **Auto-follow after N s**: the next cue plays by itself
N seconds after this one has faded in, as a chaser step does (0: at once).
The tree marks an auto-follow **↧ N s** in its flags column. On the last
cue that plays there is nothing to follow, so it stays up (0.7). A new cue
takes the **fades** of the cue it follows (not its follow), however you make
it: **+ Cue**, `cue 1.0.9 "Verse"`, a new song or the calling script. Typed: `fade 3`,
`fade in 1 out 3`, `hold 4` or `follow 4`, `follow go`.

**Link: go on to another cue.** After a cue the list plays the next one,
unless the cue's **Then** (beside **Next cue plays on**; at the Student and
Standard levels it is in **More Cue Settings**) says **Go to cue** and names
another cue of the list. It goes there when you press GO, or by itself on
Auto-follow. The cue it was in for (a verse cut tonight, a reprise that is
an earlier cue) needs no copy. Typed: `link 12`, and `link off` for the next
cue again.

**Loop: play some cues again.** On the last cue of the ones to repeat, set
**Then** to **Loop from cue**, pick the first one, and say how many times:

- **until GO**: the cues go round by themselves for as long as you like,
  and one GO, at any of them, plays the cue after the last. This is the
  pre-show or the walk-in: set each of its cues to **Auto-follow**. A cue in
  it that waits for GO stops it there; the row says which, and so does Show
  Review (**CUE-19**).
- **N times**: the cues play N times in all, then the list goes on. GO steps
  through them as through any cues.

Typed, on the last cue: `loop go`, `loop 3`; or name the cues from anywhere
in the list: `loop 1 thru 5`, `loop 1 thru 5 3`. `loop off`, on any cue of
the loop, ends it, and the answer names its cues (a loop inside another: the
inner one first).
The tree marks a link **→ 12** and a loop **↺ from 1 until GO** in its flags
column, and the Run tab says which time round it is on.

- **Back** goes to the cue you came from, over a link or round a loop, and
  takes a count back with it.
- **A jump** to a cue (a double-click, a cue number) starts a counted loop
  from the beginning.
- **Skipped cues.** A link to a skipped cue plays the next one after it. A
  skipped cue's own link or loop isn't taken.
- **Hazards.** A hazard cue inside a loop fires the first time through. When
  the loop goes round by itself it does not fire again: nobody pressed.
- **Deleting cues.** Delete the first or the last cue of a loop and the loop
  closes up on the ones left. A link to a deleted cue goes to the one after
  it. A duplicate of a cue has no link; a whole loop copied and pasted loops
  its copies.
- Links and loops are for a cue list's own cues, not sub-cues, and not a
  list a timeline plays: there the clock says when.
- An older qlcconsole opens the show and plays the list straight through.

### How far an edit went

When a change reaches cues you didn't edit, the row over the command line
says how many: *Also changed 22 other cues*; one is named, *Also changed
1.0.2 Chorus*. Its mouseover lists them. They are the cues after it that track from it (up to a
Block cue), the cues that include it, and for a palette every cue that uses
it. A typed command has it at the end of its answer. With nothing else to say
the row goes after a few seconds, and a change that stays in its own cue says
nothing.

### Fade curves and delays

Every fade runs **Straight** unless you say otherwise: the same speed all
the way. Two things can change that, and a cue that uses neither fades as
it always has.

**The cue's Curve** is on its page's **Fades** row (behind **More Cue
Settings** below Advanced), and shapes its fade in and its fade out:

| Curve | How it goes |
|---|---|
| **Straight** | The same speed all the way. |
| **Smooth** | Starts and ends gently. Good for a slow crossfade, or lights that move while you can see them. |
| **Ease in** | Starts slowly, then speeds up. |
| **Ease out** | Starts quickly, then settles slowly. |

The curve never changes how long a fade takes or where it lands.

**One look in the cue** can go its own way: on its row, **⋯ → Fade In /
Out**.

- **With the Cue's Fades**, **At Once** or **Own Times…**: how long that
  look takes to come in and go.
- **Delay…**: how long after GO it waits before it starts to fade in. The
  light comes up, then two seconds later the colour turns. The delay is
  only on the way in; the look leaves with no wait.
- **Fade Curve ▸**: a curve of its own, or **The Cue's**.

The row says what is set (*delay 2s, Smooth*). Put another palette in its
place and the timing stays. It tracks with the look: a cue it carries on
into plays it on, with no second wait.

Good to know:

- While you edit in Design, the preview skips the delay, so you see the
  look at once. **Replay** plays the cue with the wait.
- With a wipe or any other [transition](build.md#transitions), the look's
  delay is added in front of it and its curve shapes each light's fade.
- A hit that overrides the show comes in as one, on the hit's fades and
  curve, so a delay inside it is ignored.
- An EFX or RGB Matrix played as a layer fades straight.
- A show with curves or delays opens in 0.6, which plays them straight and
  with no delay.

From the command line: `curve smooth` is the selected cue's (`easein`,
`easeout`, `straight`). Right after a look, `fade`, `delay` and `curve` are
that look's own: `Towers colour Blue fade 4 delay 2 curve smooth`. For the
colour already there, leave its name out: `Towers colour delay 0`.
`curve cue` and `fade cue` go back to the cue's.

**However you get to a cue, it looks the same.** A cue shows what the list
played from the top would show there, whether you got to it with GO, with
**Back**, or by a jump (a double-click, show control, timecode). That goes
for what the cue doesn't set itself too: a fixture it leaves dark, or lights
with only a dimmer, keeps the colour, position and beam the cues before it
left on it, as it would played from the top. A setting only later cues
make goes back to what the stage had when the list started. GO from there
carries on as from the top. Back plays the cue's own fade; what it doesn't
set goes back under the leaving cue's fade-out. This holds for Block,
Cue-only, Release, includes and cues that mix. Effects move by themselves,
so their channels go on from wherever they are. A Loop list that goes round
carries on from its last cue; a jump to its first cue plays it as from the
top.

### Skipping cues

A cue can be **skipped** without deleting it: a song cut from tonight's
set, a cue you are not ready for in rehearsal. Put it back the same way.

- **To skip a cue:**
  - right-click it → **Skip & Mode ▸** → **Skip Cue** (on a
    skipped cue: **Unskip Cue**);
  - select it and press **⌘/**;
  - tick **Skip: GO passes over it** on its page;
  - type `skip 0.0.3`, `skip 0.0.3 thru 0.0.5` or `skip 0.0.3, 0.0.7`
    (`unskip` puts them back; with no number, the selected cue).
- **Several at once.** With several cues selected, the menu and ⌘/ act on
  them all. They skip them, or put them back when every one is skipped
  already. Each change is **one undo step**, and it is
  saved with the show.
- **How it looks.** A skipped cue stays in the list, grey and struck
  through, with a small skip mark before its name and **skip** in the **F**
  column, and everything under it (its layers, what
  tracks in, its sub-cues) is grey too. Its tooltip says *Skipped: GO
  passes over it*.
- **Playing.** **GO**, **auto-follow** and **Back** pass over a skipped
  cue. **NEXT** (in the Run tab, the footer's **Next:** and the Cue Runner)
  names the next cue that plays.
- **A jump still plays it.** Double-click it in the Run tab or a Cue
  Runner, fire it by number from show control (`GO 3`), or select it in
  the tree in Design: it plays, because you asked for it. Show control's
  log says *(skipped: played as named)*. The preview line says *(skipped:
  GO passes over it; played as picked)*. GO from there goes on to the next
  cue that plays, and that cue looks as it does played from the top.
- **Tracking: as if it weren't in the list.** Nothing of a skipped cue
  passes on: the cue after it starts from the cue before it, so its
  changes don't track forward and its releases don't happen. A skipped
  **Block** cue blocks nothing. Every other cue plays exactly what it
  would with the skipped cues deleted. The **T** counts, the tooltips and
  **Next cue receives** all read it so. A jump to a skipped cue plays it
  as from the cue before it that plays.
- **The edges.**
  - The first cue skipped: GO from stopped starts at the first cue that
    plays.
  - The last cue skipped: the cue before it is the last one, and GO there
    [keeps it up](show-control.md#whats-next-and-go-from-anywhere).
  - Every cue skipped: GO does nothing (show control says *every cue is
    skipped*).
  - A skipped cue's **sub-cues** don't play from GO either. A sub-cue can
    be skipped on its own: Sub GO passes over it.
  - A cue that **includes** a skipped cue still plays its output.
  - A skipped **base cue** is still what Release goes back to.
  - Hits (busking) can't be skipped; they are fired, not GOne through.
- **Import and Convert.** Importing a chaser keeps each step's skip flag,
  and **Convert to Tracking** keeps it.

### Text colours

A cue list, and any cue in it, can have a **text colour**: a quick way to
read a long list at a glance — songs in their own colour, the cues the
stage manager calls in red. It changes how the cue reads, never what it
plays.

- **To set it:**
  - right-click a cue list or a cue → **Colour ▸**: Red, Orange, Yellow,
    Green, Cyan, Blue, Purple, Pink, **Custom…** (any colour) or **None**;
  - on the cue list's or the cue's page, the **Text colour** button opens
    the same menu;
  - type `textcolour red` (the selected cue), `textcolour blue list` (the
    whole list), `textcolour #33aa55 0.0.3 thru 0.0.5` or
    `textcolour none 0.0.3` (`textcolor` works too).
  With several cues selected, the menu acts on them all. Each change is
  **one undo step**.
- **Who wins.** A cue's own colour wins over its list's; a cue with
  **None** takes its list's. A sub-cue takes its cue's, unless it has
  its own.
- **Where it shows:** the cue's row in the Show Tree, the docked
  Workbench's header, the **Run** tab's list and its **NOW**, **NEXT** and
  **SUB NEXT** lines, the **Cue Runner** widget (with its upcoming
  lines), and a VC **Cue List** playing the list (its rows and *Next:*).
- **Readable in every theme.** Where a colour would be hard to read on the
  theme's background — yellow on white, blue on a dark theme — a lighter
  or darker shade of the same colour is drawn instead. Done cues in the Run
  tab and skipped cues stay grey.
- **Saved with the show.** An older build opens the show as it was, without
  the colours.

### Needs work

A cue can be tagged **Needs work**: a reminder that it needs more work
later at the laptop. It is only a mark. Nothing plays differently.

- **From the stage.** While [walking the show](show-control.md#walk-the-show-from-the-stage)
  with the controller, hold **Y** (Triangle) to tag the cue you're on.
  Hold it again to clear the tag.
- **On the laptop.** Tick **Needs work** along the bottom of the cue's page.
- **It is an open note.** Needs work means the cue has an open
  [note](#notes). Tagging a cue adds an open note "Needs work". Clearing the
  tag ticks its open notes done. A note added in the notes pane tags the
  cue, and ticking the last open one done clears the tag. Write what needs
  doing in the note.
- **Where it shows.** The cue's row says **needs work** in orange among
  its flags. A walk that reaches the cue says "Needs work" too.
- **Undo.** Each tag is one undo step.
- **Saved with the show.** An older build opens the show as it was,
  with the tag and without the notes.

**To go back to them:** click **Needs Work** beside **Search this tree…**. The
number on it is how many cues are tagged.

- **Only those cues are listed**, each under its song or cue list. A bar
  with an orange edge over the tree says so for as long as it is on, and how many are left.
- **▲ ▼** on the bar select the previous or next one, as a click on it would.
- **Clear the tag and the cue stays where it is**, so you don't lose your
  place; the count goes down. It leaves the list the next time you turn the
  filter on.
- **Search at the same time:** the search looks in the tagged cues only. **Esc**
  clears the search and leaves the filter on.
- **A cue you add** while the filter is on is listed too.
- **Show All** on the bar, or **Needs Work** again, lists every cue.

It only hides rows: nothing is changed or played, and it works in Operate. It
is off when a show opens.

To read what you wrote on them instead, open **All Notes…** in the
[notes](#notes) pane and filter it to **Open**.

### Fast cues

The [double-GO guard](show-control.md#two-gos-at-once) holds a second GO
until the cue that just started has begun: its fade in has started and a
quarter of a second has gone (never longer than the setting, 1.0 s by
default). A cue with a wait before its fade has begun when its wait starts.
For a cue the next one is called right on top of, that can still be too
long.

- **Tick Fast: Next GO Never Held** on the cue's page. The GO after that
  cue is never held, from any GO: the Run tab, ⌘↩, the pad, the desk's
  GO, the Control Map, the phone or Companion.
- **Only that GO.** The cue after a Fast cue is guarded again, and a Back
  right after a Fast cue is still held.
- **Where it shows.** The cue's row says **fast** among its flags.
- **Main cues only.** A Looks section's looks and a cue's sub-cues have no
  Fast tick (they are fired, or go on Sub GO).
- **Undo.** Each tick is one undo step.
- **Saved with the show.** Off for every cue until you tick it. An older
  build opens the show as it was, without it.

### Spotter may resume

A cue that fires a **Burst** hazard (flame, CO₂, confetti) has a
**Spotter may resume** tick on its **Timing** tab. It says what happens
when the spotter lets go of **Hazard hold** while that cue is running
(see [Hazards and arming](fixture-manager.md#hazards-and-arming)):

- **Off — the safe default.** Let go, the hazard stops at once and stays
  off for the rest of the cue, and through the cues it tracks on into.
  The footer and the Run tab say **CO2 jet cut by its spotter — stays off
  until the next standby call**. Pressing again does nothing until the
  next standby call for it.
- **On.** Each let-go still stops it at once, and each fresh press fires
  it again while held. Use it when the spotter times several bursts within
  one cue (a flame operator's hits on the beat). Each resume is logged.
- **Only where it means something.** The tick shows only on a cue that
  fires a Burst hazard. A hold down before the standby call never counts,
  on or off.
- **Undo.** Each tick is one undo step. **Saved with the show**; an older
  build opens the show without it.
- **Burst limit** sits beside it (10 s unless set, 0.1 s to 10 min): once
  the hazard has been out that long in its span (this cue and the cues it
  tracks on into), it is cut, held or not, until its next standby call.
  Spotter may resume does not override it. One undo step; saved with the
  show.

### Blocking

A cue's **Blocking** says where the stage targets stand from that cue on
([Blocking](stage-targets.md#blocking)): the apron number moves the front
rank downstage, and every look aimed at them follows, with no second look.

- **Turn it on first.** A new show starts without it: tick **Blocking** in
  **View ▸ Workspace ▸ Custom…** ([Features](getting-started.md#features)).
  A show that already uses blocking opens with it on. Turned off, its row,
  menus and badges are put away; a cue that has a blocking keeps it and
  plays it.
- **On the cue page.** The **Blocking** row is on the **Edit** tab (the
  one the page opens on; at Student, behind **More Cue Settings**): pick **Tracks (…)**, **Default** or a set. **Save Positions as Blocking…** makes a set from where
  the targets stand in this cue now (a formation) and uses it from this
  cue on; **Rename…** renames the one
  the cue plays.
- **By right-click.** Right-click a cue ▸ **Skip, Blocking & Mode ▸** ▸
  **Blocking ▸**: **Tracks (…)**,
  **Default**, each set (the cue's own ticked), then **New Blocking from
  Positions Now…**. With several cues selected it sets all of them, in one
  undo step; it is the same choice as the cue page's row.
- **Taking someone off the stage.** A blocking can put a target (the
  announcer) **Not on Stage**; choosing that cue shows the stage without
  them ([Off the stage](stage-targets.md#off-the-stage-the-announcer-who-leaves)).
- **From the Library.** **All ▸ Blocking** lists Default and every set. Drag
  one onto a cue (onto one of several selected cues: all of them) and it
  uses it from there on, the same as the cue page; **Return**, a double-click
  or right-click ▸ **Use from This Cue On** does it for the selected cue. A
  new or renamed set shows there at once.
- **It tracks.** An unset cue keeps the blocking of the cue before it; the
  first cue starts from Default; a skipped cue passes nothing on. A cue
  that changes blocking says **blocking: Apron number** among its flags.
- **On stage.** When the cue goes, the heads it brings up aim at the new
  marks. A look that stays up from the cue before moves to them over the
  cue's fade in.
- **Saved with the show.** An older build opens it with every target in
  Default.

#### Target moves

Each target a cue moves has a row under it, after its layers: *Target
Announcer to DSC*, *Target Announcer to SR 24' 0" · DS 3' 4"*, *Target Announcer
to home*, *Target Announcer to off stage*.
In the cues after it the row is grey, with **⤳**, the cue the move comes from
and how many cues it has tracked, as a layer's is.

**Pick the row and you see the move**: the stage from above, with the track of
each target the cue moves, from where it starts (a ring) to where it goes (a
dot). The picked one is orange, the ones an earlier cue moved are grey and
dashed.

- **Drag its end** to change where it goes. The lights follow while you drag,
  and the drop is one undo step; **Esc** while dragging puts it back. The words
  above the picture say how many cues change.
- **It snaps to a point** when dropped near one: a stage area (**USR USC USL**,
  **SR C SL**, **DSR DSC DSL**) or one of the show's own marks. Hold **Shift**
  to put it anywhere. Within 6 inches of a point the row reads with the point's
  name; elsewhere with its distances.
- **By name**: the button above the picture, or right-click ▸ **Target …
  To ▸**, lists the points.
- **Where it starts isn't dragged**: it is where an earlier cue put it, and the
  link goes to that move. A grey row links to the cue that made the move.
- In Operate the lights stay where the run has them while you drag, and the
  drop [asks first](#changing-a-cue-while-the-show-runs).

**Which moves matter to lighting.** The app works it out for each cue; there is
nothing to set. A move that lights follow has a small beam on its row, and the
**Looks** column names those layers. A move that no light follows only changes
the stage, and its row says *no lights follow*. The same move can be one in this
cue and the other in the next. A follow spot's layer says where its subject goes
(*On Announcer, going to DSC in this cue.*, with a link to the move); other
layers don't, since the move is the target's.

**Marks** are the show's own stage targets that aren't people, lines or things
someone carries (a podium, a piano, a plain mark). A mark named like a stage
area (*DSC*) takes that area's place. Drag a mark on the plot, and the moves
that go to it go along; a message says in which cues, and one Undo puts it all
back.

Right-click a row:

- **Target … To ▸**: the show's marks, then the stage areas.
- **Move on the Plot…** (or a double-click) opens the Lighting Studio with
  **Record Moves in Cue** on for this cue and the target selected: drag it.
- **Send Home in This Cue**: from this cue on it stands at its home again.
- **Delete Move** (or the Delete key): this cue no longer moves it, so it stays
  where the cue before has it.

Typed on the command line it is `target Announcer to DSC`, the words the row
reads.

How to record one: [Moving a target in a
cue](stage-targets.md#moving-a-target-in-a-cue).

### Changing a tracked value

A grey value came from an earlier cue. On its row, **⋯** offers two
choices:

- **Set in This Cue**: the value changes here and from here on, and the
  layer becomes this cue's own;
- **Update Cue 1.0.0 Preshow**: the value changes *where it was set*, so
  every cue it tracks into follows. Its **None (off from there on)** turns it
  off at the source.

### Values set again to what tracks in

A value a cue sets to **exactly what tracks in** anyway reads
**= tracked**: on the layer page as *Blue = tracked from 2.0.1*, and in
the tree beside the layer (*= tracked*, or which values, *Colour = tracked*).
It plays the same, but it stops a later change: change Blue in 2.0.1 and
every cue that set Blue again keeps the old Blue. A duplicated cue sets
everything again, and so does picking a value "to be sure".

- One value: its **⋯** ▸ **Clear (inherit)** lets it track in again.
- The whole list: select the cue list and press **Tidy Repeats…** on its
  page ([below](#tidy-repeats)).

### Bring a tracked layer into this cue

Right-click a grey (carried-in) layer, in the tree or in the Workbench. At
the top of its menu, with the other items that belong to this place:

- **Bring Into This Cue.** This cue now holds the layer with exactly the
  values it carried in, as the grey row shows them (a cue look and
  inherited values included). Every cue plays as before. The cues after it
  that tracked the layer now track from here, and the earlier cue is
  unchanged. Use it before a subtle change, or to pin a layer to this cue.
  One undo step. (Editing the grey row, a drop or **Set in This Cue** still
  brings it in without asking, as before.)
- **Start Here Instead.** The layer's start moves from the cue that sets it
  to this cue. That cue and the cues between it and this one no longer have
  the layer; this cue sets it with the carried values; later cues track from
  here. Use it to move a layer forward without leaving it behind. The
  item's tooltip, and a confirm line before it runs, name the cues that
  lose it (*"1.0.1 Verse and 1.0.2 Chorus will no longer have Towers"*).
  One undo step.

Each is greyed, with the reason as its tooltip, when it could not keep the
show the same:

- **Start Here Instead** is refused when a cue that would lose the layer is
  **included** by another cue (the include would change), when the layer
  reaches this cue from an include or the base cue, when this cue is
  **Cue-only** (what it sets doesn't pass on, so the cues after it would
  lose the layer), when the layer's old cue is the **base cue** and a
  release goes back to it, or when it has child layers there.
  A **Block** cue between is not a problem: the layer starts at the Block
  cue, so only the Block cue and the cues after it lose it.
- Either is refused when the layer is one effect or aim shared with other
  layers by a cue look (on its own it would play as several). **Start Here
  Instead** is also refused on a child layer whose parent is carried in too
  (bring the parent in first); **Bring Into This Cue** on a child layer
  brings its parent in as well, in the same step: one undo.
- **Bring Into This Cue** on a layer that comes in from an include leaves
  the include as it is, and works in a Cue-only cue.

### Record and duplicate

**Record** (in the header, or right-click a cue → **Record as New Cue**)
freezes what is on stage into a new **Block** cue right after the selected
cue. Each layer becomes its own, with the looks it plays. "What is on stage"
can mean three things:

- **The selected cue**: what it puts on stage, including its own layers,
  what tracked in and what it includes. This is what Design previews.
- **The running cue**: the cue its cue list is playing for real (GO, the Run
  tab, a Virtual Console Cue List).
- **Everything lit**: every cue list running, the Design preview on top, and
  any other scene, EFX or RGB Matrix that is on (each as a layer that plays
  it as it is). Programmer and Simple Desk values are not recorded.

When only one of these has anything, or they would record the same thing,
Record just records it. When they differ, it **asks**. In Design the dialog
starts on the selected cue; in Operate, on the running cue. Tick **Don't ask
again** to make your answer the default.

The defaults live in **Settings** (⌘,) ▸ **Editing**. There is one for
Design and one for Operate, each set to Ask or one of the three.
A default that names something not on stage (the running cue, with nothing
running) asks instead. Typing `record selected`, `record running` or
`record lit` skips the question.

**Duplicate** (right-click a cue, ⌘D, or `dup`) copies the cue's own
content, not what tracks into it. It is never the base cue.

In a **Tracking** list, Duplicate on one cue that sets values asks first,
offering **+ Cue (tracks)**: a new cue after it already plays the same,
and a later change to the cue still reaches it. A copy sets every value
again (*= tracked*), so such a change stops at the copy. Pick **+ Cue
(tracks)** (the default; Return) or **Duplicate**. **Don't ask again**
keeps your answer; **Settings** (⌘,) ▸ **Editing** ▸
**Duplicate in a tracking list** changes it (Ask, + Cue or Duplicate).
It isn't asked where a new cue would play differently (after a Cue-only
cue, or one that releases a layer), in a Non-tracking list, for hits,
sub-cues or several cues. Typed `dup` never asks: it makes the copy, and
says that `cue +` makes one that tracks instead. On a **layer**,
Duplicate, ⌘D and `dup` duplicate its cue: a cue has one layer on a group,
so there is nowhere in it for a second one.

**What a copy shares.** Duplicate, Copy / Paste (cues, layers, hits, lists,
productions) and Unlink here give the copy its *own* one-off values (a
colour, level or effect set right on a layer, with an effect's own colours),
so an edit to the copy never changes the original. Named palettes from the
Library stay shared, and a reusable layer or cue stays linked: editing those
changes every cue that uses them, as it is meant to. A show saved before
this was so gets each cue its own one-offs again when it is opened.
A one-off's name says its cue (*50% · 1.1.1 Music Start*): a copy is named
for its new cue, and renumbering or renaming a cue renames its one-offs in
the same undo step. Names in a show saved before this stay as they are until
that cue is edited.

**What a copied cue brings.** Everything under it in the tree: its layers and
looks, its **sub-cues** and its **hits** (and theirs), with its fades, note and
crew calls. That is so for every way to copy one, and for the cues of a copied
song or cue list. The copies are their own: change one and the other stays. A
copied hit has the number it had (**H1**), so the same button fires it while the
copy is live. A button you gave the original on the Virtual Console still fires
the original only.

These stay with the original, and the line says so (*not its link and its
timecode*):

- its **timecode**, and what it does to the **Timeline**. With two cues at one
  time only one would go, and **GO** on the copy would start the song again.
- its **link** to another cue, and its loop unless all of the loop is copied.
- its **sub-cues**, when you put the copy among another cue's sub-cues: a
  sub-cue has none of its own.

A cue that [moves a target](#target-moves) brings that move and no other: the
other targets stay where the cues around the copy have them. The same goes for
a cue you move, and after one you delete.

With a cue open in the tree, a run you select has its hits and sub-cues
selected too. They go with their cue, and are not copied as cues of their own.

**Duplicate and paste a song, a cue list, a production or a reusable
cue.** The same **Copy**, **Paste** and **Duplicate** (**⌘C**, **⌘V**,
**⌘D**) work on a song's row, a cue list's row, a production's row and a
reusable cue in the Library. A song's copy is a new last song of the list
you paste it in, numbered to the scheme; it keeps its name, or gets
"(copy)" where a song there has that name. The message says what a song's
copy leaves behind (`copy song "Opener" to song "Finale"`, further on, is
the typed way, onto a song too). A
copy is a deep one: every cue and sub-cue with its layers, tracking,
blocking and notes, made again with its own ids, so editing the
copy never changes the original. **Duplicate** puts "Name (copy)" beside it;
**Paste** puts a copied list into the selected production (a production
other than its own keeps the name), a copied production at the top level
("Name (copy)", never made current), and a reusable cue in the Library. Each
is one undo step. A list copied beside its original doesn't follow timecode
(its cues keep their times): both would go at each time. Tick **Follow
timecode** on the one that should. A copied list that uses a reusable layer or cue keeps
using the *same* one: the reusable is shared, not copied, so editing it
still changes every use. The hits at a song's or a list's cues are copied
with it. The hits of the list itself, its songs' own and the production's are
copied with the production only (*not the list's own hit*).

**Copy, cut and paste.** In the tree, **⌘C** copies the selected cues
(several: ⌘-click them), **⌘V** pastes them right after the selected cue, in
their order, each numbered in turn. This works into another cue list too.
Where a cue has the next number already, it asks
([Putting cues in between](#putting-cues-in-between)).
Copied **layers** paste into the selected cue (at its end), or **after the
layer** when a layer row is selected; a layer on a group the cue already has
sets its looks there. **⌘X** cuts the selected **layers** (cues move by
dragging): nothing is taken away until you paste, and **⌘V** then **moves**
them, into another cue, a sub-cue, a hit or a cue of another list, or, in the
same cue, to a new place in its order. The paste is one undo step and empties
the clipboard. Several selected layers go together, with their child layers.
A moved or pasted layer keeps its looks and, when it is a use of a reusable
layer, stays that same reusable (the hint says so). A note on a layer goes with
it when it moves. A hit's layers have no
Release, so a layer coming into a hit has it turned off. A layer that
carried on from an earlier cue starts fresh in another cue. Also in the
tree's right-click menu (**Cut**, **Copy**, **Paste After This layer** /
**Move into this cue**) and typed: `copy`, `copy cue 1.0.2 1.0.3`,
`copy layer Towers`, then `paste` (or `paste after 1.0.5`). The copies are the cue's own layers on the
same groups, so they track as any cue's own do; includes come only within the
same list. One undo step per paste. In the command line and the page's
fields, ⌘C and ⌘V copy text as usual.

**Copying one thing onto another.** Typed, one line says from where and to
where:

- **`copy to 1.0.5`** copies what the [prompt](#where-the-line-is) ends in: the
  cue, the layer, the hit, the song, the cue list or the production you are in.
- **`copy 1.2.3 to bar`** copies that cue from anywhere, with nothing selected
  first. The word `cue` can stay or go.

**Where it can go** is a number or a name, or a path as in the prompt (`copy
1.2.3 to ../Finale`). Capitals and quotes don't matter:

| `bar` is | The cue |
|---|---|
| a song, or a cue list | becomes a new cue at the end of it, numbered there. Nothing is replaced, so it doesn't ask |
| a cue | goes onto that one, which keeps its number and name. It asks first if there is something in it |
| the name of more than one | The line says what each is, with what to type (*There are 2 called “Encore”: type /Fall/Set 2/Encore or /Spring/Songs/Encore.*). Nothing runs. `to song Encore`, `to list Encore` and `to cue Encore` say which kind too |
| nothing yet | It asks: `y` makes a new cue called *bar*, a copy of 1.2.3 right after it. Close to a name there is, it says that one instead |

A layer goes into a cue by its name in the same way, a song into a cue list,
and a hit to a song, a cue list or a production fires from there.

**In between, with `before` and `after`.** `copy 1.2.1-1.2.2 after 1.3.1` puts
copies of both right after 1.3.1; `before 1.3.2` puts them right before it. The
cues are named any way a cue is, and `dup`, `paste` and `move` end the same
way:

| The cues | Typed |
|---|---|
| one | `copy 1.2.1 after 1.3.1`, or its name: `copy Verse after Chorus` |
| a list | `copy 1.2.1, 1.2.4 after 1.3.1` (or with spaces, or `and`) |
| a run | `copy 1.2.1 thru 1.2.3 after 1.3.1`; a dash is `thru`: `1.2.1-1.2.3` |
| what is selected | `copy after 1.3.1` |

Whether another cue's number changes is asked first
([Putting cues in between](#putting-cues-in-between)).

- **`copy cue 1.0.2 to 1.0.5`** gives 1.0.5 the layers, looks and times of
  1.0.2. It keeps its own number, name, notes and place. `to 1.0.5 thru
  1.0.8` or `to 1.0.5, 2.1` does several. If no cue has the number yet, the
  copy becomes a new cue there, with the name. Several cues go to a number no
  cue has, and on from it: `copy 1.2.1-1.2.2 to 1.4.1` makes 1.4.1 and 1.4.2.
  The sub-cues of 1.0.2 take the place of the ones 1.0.5 has; if 1.0.2 has
  none, those stay. Its hits join the ones there, and take the place of any
  with the same name.
- **`copy layer Towers to 1.0.5`** puts the selected cue's Towers layer in
  that cue (`from 1.0.2` takes it from another one).
- **`copy Towers colour to 1.0.5 thru 1.0.8`** copies one look only, or
  several: `copy Towers colour dimmer to …`.
- **`copy Towers to Steps`** makes Steps look like Towers in the selected
  cue.
- **`copy list "Act 1" to "Act 2"`** and **`copy production "Fall" to
  "Spring"`** copy the whole thing with everything in it. A name nothing has
  yet makes a new one. `copy list "Act 1" to production "Spring"` puts a copy
  of the list there.
- **`copy song "Opener" to "Finale"`** puts the cues of one song in place of
  another's, numbered in it (`copy to Finale` in that song does the same).
  Finale keeps its number, its name and its start
  time. A name no song has makes a new song at the end, and `to list "Act 2"`
  copies the song into another cue list.
- **`copy 1.1.2.H1 to 1.1.4`** (or `copy hit "Stab" to 1.1.4`) gives another
  cue the same hit. Onto a hit (`to 1.1.4.H1`) it takes that one's place.
- **`copy times 1.0.2 to 1.0.5 thru 1.0.8`** copies only how the cue goes: its
  fades, their curve and its hold. The looks stay.

When what you copy onto already has something in it, the line **asks first**
and says what would go and what stays: *Replace 1.0.5 Verse? It has 3 layers,
2 sub-cues and the hit H1 Clap. It keeps its number and name.* Type
**`y`** to replace it, or **`n`** (or Esc) to leave it. Typing any other
command leaves it too. A line that ends in **`anyway`** doesn't ask. Each is
one undo step.

By mouse, right-click a look of a layer → **Copy Colour to Cues…** (or
Dimmer, Aim, …) and give the cue numbers. It asks the same question, and the
line under the tree shows what you could have typed.

**Replacing a palette.** **`replace Blue with Navy 1.0.1 thru 1.0.9`** puts
Navy wherever those cues use Blue. `replace Blue with Navy` does the selected
cue and `replace Blue with Navy list` the whole cue list. The palettes
themselves don't change. The line says how many looks it changed.

**Moving and trading places.** **`move layer Towers to 1.0.5`** takes the layer
out of the selected cue and puts it in that one (or on other lights: `move
layer Towers to Steps`). It asks first, as a copy does, when it would take
another's place.

**`swap 1.0.2 1.0.5`** makes two cues trade places. Each goes where the other
was with its name, looks, times, notes, sub-cues and hits. The numbers, the
song names and the times on the clock stay where they are. **`swap Towers
Steps`** makes two groups trade looks in the selected cue; put cue numbers or
`list` at the end to do it in those cues or in the whole cue list. When a name
has several words, say `with` between the two: `swap Towers with Back to
Front`. Nothing is lost in a swap, so it doesn't ask.

**With several cues selected**, `replace` and `swap Towers Steps` do all of
them, and `copy Towers from 1.0.2` puts the layer in each. With two selected,
`swap` alone makes them trade places. A copy that leaves out where it is from
(`copy to 1.0.5`) needs one cue selected, and says so.

**Dragging a layer.** Press on a layer row and drag it: onto a **cue**, a
sub-cue or a **hit** row it joins that cue, at the end; to the top or bottom
edge of another **layer row** it lands before or after that row, with a line
to show where; onto the middle of a layer of its own cue the row lights up
and the two [merge](#split-and-merge-layers). The line under the tree says
what will happen, and why when they can't. Hold **⌥** to copy instead of
move. Select several layers (⌘-click) to drag them together. Dropping a layer
on a list or production does nothing. A click without moving only selects the
row; the drag starts when you move past the system's drag distance. A move is
one undo step. A layer that is only carried into a cue (grey) isn't dragged:
set a value on it first to make it the cue's own. A child layer moves with its
parent; dragging it alone out to another cue puts it there as its own layer.

Record and Duplicate number the new cue as + Cue does. + Cue goes after the
selected cue and counts up its last number when that is free (1.0.0 →
1.0.1). Otherwise it makes a point cue: with 0.0.4 and 0.0.5 taken, you get
0.0.4.5. **Adding a cue never renumbers the others unless you say so**,
because show control fires them by number. A cue's number changes only when
you change it: type a new one, drag the cue to another place, **Renumber This
Level…** ([Reordering and numbering](#reordering-and-numbering)), or answer
that a copy may make room for itself
([Putting cues in between](#putting-cues-in-between)).

## Reordering and numbering

A cue list's order is always its cue numbers' order, compared level by
level as numbers (0.0.4 < 0.0.4.5 < 0.0.5 < 0.0.10). So a number and a place
are one thing: change one and the other follows.

**Typing a number moves the cue.** Change a cue's number in its **Number**
field, or rename its row in place (**F2**: the row opens as it reads, *2.5
Fog*, so you can change the number, the name or both). The cue moves to its
place in the list at once and stays selected. Number and name together are
one undo step. A number another cue of the list has is refused, with a
message naming that cue. So is one a sub-cue answers to: other gear sends
4.1 for sub-cue 4.S1, and a main cue numbered 4.1 would be fired instead. So is a
number that would put the cue's own sub-cues on another cue's number.
Numbers are digits and dots only.

**Dragging a cue renumbers it.** Drag cues up or down within their list.
Drop on the upper half of a row to go before it, on the lower half to go
after it. The hint at the top right says where they go and the number they
will get, for example *Move 4 Fog after 2 Bump, as 2.5*. The dropped cue is
numbered between its new neighbours by the same rule **+ Cue** uses, and no
other cue is renumbered:

1. The cue before it with its last place counted up, if that is still below
   the cue after it and free: dropped after 2, before 5 → **3**. Dropped
   after the last cue → its last place + 1 (after 4.5 → **4.6**).
2. Otherwise a point cue one level down from the cue before, trying .5,
   .6, .7, .8, .9, then .1, .2, .3, .4: between 2 and 3 → **2.5**; between
   2 and 2.5 → **2.1**; between 1.0.2 and 1.0.3 → **1.0.2.5**.
3. Otherwise the same from one more level down, up to three levels below
   the cue before: between 2 and 2.1 → **2.0.5**.
4. Dropped above the first cue: one less in its last place while that stays
   1 or more (above 5 → **4**, above 0.0.3 → **0.0.2**); else the first
   number cut short (above 2.1 → **2**); else a point cue just under it
   (above 1 → **0.5**, above 0.0.1 → **0.0.0.5**).

A number a sub-cue already answers to is skipped (with sub-cues 4.S1 to 4.S5,
a cue dropped between 4 and 4.6 becomes 4.0.5). If nothing fits three levels
down, the drop is refused and the hint says to use **Renumber This Level…**
first. **Move Up or Down ▸** on a cue's right-click menu, or **⌘↑** / **⌘↓** in the
tree (Design mode), renumbers in the same way.

Several selected cues dragged together move as a block. They keep their
order, and each is numbered in turn after the one before it (three cues
after 3, at the end: 4, 5, 6). They stay selected. Holding **⌥** still
makes the cue you drop on include the dragged one; that takes one cue at a
time.

### Putting cues in between

`copy`, `dup`, `paste` and `move` with `before` or `after`, and **⌘V** and
**⌘D** in the tree, put cues between two others. With numbers free there, they
take the next ones and nothing is asked: after 1.2.2, the song's last, they are
1.2.3 and 1.2.4.

With no room, the line asks first and names every number either answer gives.
For `copy 1.2.1-1.2.2 after 1.3.1`, with 1.3.2 there:

> *Make room after 1.3.1? y: 1.3.2 becomes 1.3.4, and the copies are 1.3.2 and
> 1.3.3. n: the copies are 1.3.1.5 and 1.3.1.6, and no other cue changes. Esc: nothing
> changes.*

| You type | What happens |
|---|---|
| **y** | It makes room: the cues after move up, only as many as have to and only in that part of the song (never into the next). Their sub-cues and point cues go with them, and so does everything that points at them: links, notes, one-offs' names, what show control sees |
| **n** | The new ones take point numbers, and no cue there changes |
| **Esc**, or another command | Nothing at all changes |

- **`anyway`** at the end of the line makes room without asking, **`points`**
  takes the point numbers. **Tab** offers both there, each with the numbers it
  gives.
- **⌘V** and **⌘D** ask the same in a window: **Make Room**, **Use Point
  Numbers** or **Cancel**. It says so too when show control (OSC, MSC) is
  listening, since whatever fires the old numbers has to be changed.
- Point numbers start at .5, as with **+ Cue** and dragging. That leaves room
  to put a cue before them later, and leaves .1, .2, .3 to sub-cues, which other
  gear calls by those numbers. If no point number fits either, only **y** is
  offered.
- The answer says which cues got new numbers (*1.3.2 is now 1.3.4*). It is all
  one undo step.
- **+ Cue** and dragging never ask: they take a point number, as above.

**Renumber This Level…** (right-click a cue) renumbers the cues at that
cue's level: the ones with the same number of places and everything before
the last place the same. With 1.0.0, 1.0.1, 1.0.1.5 and 1.0.4, the level of
1.0.1 is 1.0.0, 1.0.1 and 1.0.4. They become 1, 2, 3… in the last place, in
list order, or from **Start** in steps of **Step** (from 10 in tens: 1.0.10,
1.0.20…). A point cue under one of them keeps its own places under its
cue's new number (1.0.1.5 → 1.0.2.5 when 1.0.1 becomes 1.0.2), and sub-cues
follow their cue (1.0.4.S1 → 1.0.3.S1). Right-click the point cue itself to
renumber the points at its level. The dialog lists every number that
changes before you press OK. A renumber that would make two cues share a
number or put the level out of order with the cues around it is refused.

**Renumber Song…** (right-click a song's header row, or a cue when every
cue of one song is selected) tidies a whole song at once: after **Make Main
Cues** or a few cues added between, its numbers read 1.0.2, 1.0.5,
1.0.5.5, 1.0.5.6, 1.0.6. Under **Show.Part.Iteration** each part of the
song is numbered 1, 2, 3… in the last place, in list order (or from
**Start** in steps of **Step**), and the song and part stay: 1.0.2, 1.0.5,
1.0.5.5 become 1.0.1, 1.0.2, 1.0.3, and 1.2.3, 1.2.8 become 1.2.1, 1.2.2,
so no cue changes song or part. **Point cues (1.0.3.5) get whole numbers
too** is on by default; turn it off and a point cue keeps its point under
its cue's new number, as with Renumber This Level. Sub-cues follow their
cue, and a cue with fewer places (the song's count-in, *1*) stays as it is.
Under **Hundreds per song** the song's cues are numbered in its hundred
from Start (from 0: 200, 201, 202…). With free numbers (QLab) the numbers
say nothing about the song, so the item is greyed: use Renumber This
Level… on its cues. The dialog lists every change as *old → new* and the cue's name, sub-cues indented under their cue, and leaves out the cues that keep their number; a renumber that would
reach a number outside the song (past 299 for song 200) or put the song out
of order with the cues around it is refused, saying why. The song's name,
running-order place and timecode start stay. One undo step, and it asks
first while OSC or MSC is listening, as Renumber This Level does.

**What follows a new number.** Inside the tree, cues refer to each other by
the cue itself, not its number: includes, the base cue, sub-cues and
reusable cues all follow. The cue list's chaser, its steps' cue numbers and
the collections' names (*2.5-Fog*) are made again straight away. So the Run
tab, the VC Cue Runner and Cue List, the **Cue** menu's Load, the command
line's `goto` and show control (OSC, MSC, QLab) see the new number at once.
A cue LOADed on standby by show control stays loaded when it moves. The show
itself stores no cue number anywhere else. Anything **outside** the show
that fires cues by number will fire whatever now has that number: a QLab
cue, a desk's macros, a MIDI or OSC controller. If OSC or MSC is listening
(Show control settings), **Renumber This Level…** lists the numbers that
change and asks before it renumbers.

**Tracking follows the new order.** A cue tracks from the cue before it in
the list. A cue that moves therefore starts from its new neighbour's state,
and the cue after its old place now starts from the cue that was before it.
What a moved cue sets itself is unchanged. What it receives by tracking, and
what it passes on, are now those of its new place. This is expected; check
the tracked values (**Tracked in**, the **T** counts) after a move.

**Undo.** Every move, typed number and renumber is one step on the tab's
shared undo history, whatever it changed.

**Operate.** These edits work in Operate as other tree edits do
([it asks once](#changing-a-cue-while-the-show-runs)): they wait for a GO. The running list picks up the new order and numbers at the next
GO.

**Older shows.** Numbers are saved as typed (`Number="2.5"`,
`Number="0.0.4.5"`), so point cues round-trip, and a show saved before this
loads as it was. Nothing is re-sorted or renumbered on load. A list whose
cues are out of number order stays so until you move or renumber a cue in
it. A cue with no number answers to its position. The first move or
renumber in its list gives it that number to keep, so it doesn't change
under you.

## Songs and sections

A show is **one cue list**. Its songs are **sections** of that list, not lists
of their own: GO, the Run tab and show control play one list, so a show
built as a list per song plays only its first song. Sections follow the cue
numbers, so you don't keep them by hand.

**Numbering** (the production's page) says how the show numbers its cues,
and so what a section is:

| Numbering | Cues | A section is |
| --- | --- | --- |
| **Show.Part.Iteration** | 0.0.1 setup, 0.0.2 preshow, 1.0.1 music starts, 1.2.1 | the first number: 0 the preshow, 1 the first song… |
| **Hundreds per song** (Eos, MA) | 100, 101, 101.5, 200 | each hundred: 100s, 200s |
| **Free numbers** (QLab) | anything | a cue you start a section at (**+ Section** with it selected) |
| **None** | anything | no sections (every older show) |

Every level is its own number, separated by dots, so a part or a song past 9
is fine (1.10.2, 12.0.1). A new production starts on Show.Part.Iteration, and the first cue of an
empty list is **0.0.1** (setup), so the first **+ Section** is song 1
(**1.0.1**). A show saved with no scheme keeps it; **+ Section** sets
Show.Part.Iteration for it in one undo step. With no scheme yet, the production page says what
the numbers look like (*Its cue numbers look like Show.Part.Iteration. Use
it*); nothing changes until you click it or pick one. The cue list's page
says the same beside **+ Section** (or, when nothing looks like a scheme,
*No song sections: set Numbering on the production's page*, with a link to
it), so you find it where you look for sections; **+ Section** stays greyed
until a scheme is set.

**In the tree and the Run tab** each section is a header row its cues fold
under: *1 — Everybody Scream*. Click ▸ to fold it; it stays folded while you
work. Select a header for its page:

- **Name**: the song, shown in the header here and in the Run tab.
- **Block at section start**: the section's first cue starts from nothing,
  so what the song before left on stage doesn't carry in. It is that cue's
  own mode (**B**), in a Tracking list.
- **+ Section**: a new section after the last, its first cue numbered to the
  scheme (**2.0.1**, **300**). Also on the list's page. That cue is empty:
  the first cue you add to the song is that one, so the song doesn't open
  on a GO that changes nothing. Put anything in it first (a layer, a name, a
  note, a time) and it stays, and the cue you add comes after it. Typed
  `cue +` does the same, and `cue 2.1.1` gives it that number.
- **Remove Section** (free numbers only): its cues join the section before.
- **Delete** (**⌫** on the header, **Delete Song…** in its right-click menu,
  or `delete song 2`): the song goes with its cues and their sub-cues, after
  it asks (*Delete song 2 “Ballad” and its 5 cues?*). Hits stay, under Hits.
  Undo brings all of it back in one step. With several headers selected,
  those songs go together.
- **Controls here**: each control that works in the song, as on a cue's
  and a cue list's page (*Key · F6 · Scene: Wash*; one at the list around
  it says *(cue list)*). Click one to open it in **Control ▸ Control
  Surfaces… ▸ Control Map**. Hidden when there is none ([Where a trigger
  works](control-surfaces.md#where-a-trigger-works)). A hit for a
  song is not offered in this build (songs come in a later build): make
  it for the cue or the list.

**+ Cue** numbers to the scheme: with a header selected the new cue goes at
the section's end (after 1.0.3 → **1.0.4**, never 2.0.1); after a cue it
stays in that cue's section (between 1 and 3 in section 1 → **1.5**, not 2).

**Merge Lists into One…** (the production's page) turns a show built as a
list per song into one list. Tick the lists and drag them into order; each
becomes a section named after it. Cue numbers stay, unless two clash (two
songs both numbered from 1): then the later cue gets a number between its
neighbours, and the message lists every one renumbered. Every cue plays as
it did:

- each list's first cue becomes **Block**, as it started from nothing on its
  own (a list starting with Cue-only cues: up to its first other cue);
- a cue that played its list's default (a Non-tracking list's cue merged
  into a Tracking one) gets that mode for itself;
- a list's text colour and **Move in black Off** go onto its cues.

The merge checks what every cue puts on stage before and after and names any
cue that would play differently (a list whose base cue isn't the first
list's: its released layers now go back to the merged list's base). The
merged list keeps the first list's place, settings and chaser and takes the
production's name; it is the main list. VC buttons and Cue Lists that fired
a list that went now fire the one list, from its top. With no scheme, the
merge sets the one the numbers show, else free numbers with a section at
each list's start. One undo step.

**Running Order…** (the production's page) changes tonight's song order for
the Run and GO without renumbering or rebuilding a cue. Drag the songs into
the order you will play them; untick a song to leave it out tonight (GO
passes over it; a jump to it still plays it). The Run tab, GO, the footer, a
VC Cue List and show control then play in that order, and the Run's section
headers follow it. **Reset to number order** puts it back. The order is saved
with the show and is one undo step; a song added later goes after the song
before it in number order. The cues stay where their numbers put them. A
song that doesn't start **Block** still looks as it does in number order (it
tracks from the song before it by number), so set **Block at section start**
on the songs you move.

Apart from the running order, sections are only how the list reads and
numbers. The show saves its scheme and section names (`Numbering=`,
`Section` entries) and the running order (a `RunningOrder` element), which
an older build ignores.

### Song sections in a VC Cue List

A Virtual Console **Cue List** on a list with song sections shows the same
section rows as the Run tab: the section's title, bold across the list,
above its first cue, in tonight's running order. A section row is a
heading, not a cue: it can't be picked, a double-click on it plays
nothing, and **GO**, **Next** and **Previous** pass it (the arrow keys go on
to the cue next to it). The section of the cue playing (stopped: the cue
picked) is named over the list, so it stays in sight however far the list
scrolls. Rename a section or change the running order and the rows follow.
A list with no sections, or a plain QLC+ chaser, looks as it always did, and
a saved Virtual Console layout loads unchanged: nothing new is saved.

### Song sections on the timecode

A show on timecode often runs from a DAW session: Logic plays the track,
the click and the timecode. When the song is cut for time or a section gets
longer, every later cue's time is wrong. So in a list that **follows
timecode** ([Cues at a timecode](shows.md#cues-at-a-timecode)) each song
section can have a **start** on the timecode, and its cues' times count from
it. Move the start and the section's cues move with it: one number, not
every cue.

- **Starts at** (the section's page): where the section starts, typed
  (hh:mm:ss:ff) or **Learn** (the timecode coming in now; in a list on the
  Show timeline, its playhead while it plays). Tick **Later
  sections follow** before you change it to move every later section, and
  every later cue, by as much: a verse cut short or a chorus made longer.
- **A cue's time** (its page's **At timecode**) is still typed as the time
  it goes. In a section with a start it is kept as an offset from it, and
  the page says so: *+4.0 s from 1 — Everybody Scream*.
- **Anchor** (the cue's page, beside At timecode): the cues after it in its
  section count from this cue instead. Move it (a hit that moved in the new
  mix) and they move with it.
- **Section Times…** (the list's page, in its **Timecode** row): an older
  show keeps its times as they are until you click this. Each section
  without a start then starts at its first timed cue, and every cue stays
  exactly where it was. One undo step.
- **Import Logic Markers…** (the same row): in Logic, export the project as
  a MIDI file with its markers (File ▸ Export ▸ Selection as MIDI File, with
  the marker track). The markers are matched to the sections by name
  (*Chorus 2* matches *CHORUS-2*; case and punctuation don't count), and you
  see what changes before anything does: *3 — Chorus 2 moved +6.0 s, 14
  cue(s) follow*, a marker no section is named for, a section no marker
  names. The markers count from the file's SMPTE start; with none, and the
  show's starts past 01:00:00:00 (Logic's usual session start), an hour is
  added. A section that gets its first start keeps its cues where they are.
  **OK** applies all of it as one undo step.
- **Learn section starts** (the same row): play the new export with its
  timecode out, and press the button (it reads **Tap at: 2 — Chorus**) as
  each section starts. Each tap sets that section's start, its cues follow,
  and the next section is up. Each tap is its own undo step.
- **Ripple Timecode…** (a cue's right-click menu ▸ **Renumber or Ripple Timecode ▸**, only in a list that
  follows timecode): **Insert time** or **Remove time** at the cue — it and
  everything after move later or earlier — or **Stretch** its section to a
  length, its cues spread in proportion and everything after moving by the
  difference. One undo step each. Typed in the command line too:
  `ripple +2.5 at 3.1`, `ripple -1 at 4`, `stretch Chorus 2 to 0:42`
  (seconds, or m:ss).

The show saves each section's start (`Start=`) and each cue's offset
(`TimecodeOffset=`) beside its time; the time saved (`Timecode=`) is where
the cue goes now, so an older build plays the show the same.

## The cue sheet and the tracking sheet

The stage manager's paper, made from the tree whenever you ask: **More ▾ →
Cue Sheet…** on the Show Tree tab (a production selected, or the only one).
Nothing is stored; change a cue and open it again. The dialog's
**Calling Script...** button closes it and opens the calling script (below).

- **Cue sheet** — a row per cue in the order the Run plays them: the
  production's cue lists in turn, each song (section) under its heading,
  each cue under it with its sub-cues indented. Columns: the number (the
  production's `{S}.{P}.{II}` or hundreds numbering), name, **Fade in**,
  **Fade out**, **Follow / wait** (`GO`, `auto after 4s`, a sub-cue's `Sub
  GO`), **Notes** (every entry the Notes pane holds for the cue, one a
  line with its kind: `Note: Call the follow spot`, `Layer Towers (done):
  Slow the fade`, the cue's own note among them, in the pane's order), and the **hits armed here** — the hits under that cue. The
  hits armed the whole time (the list's, the production's and the global
  ones) are listed once under the list's name. A cue's **crew calls** are
  in its Notes cell (`Call House: standby House to half · GO House out`),
  and the printed sheet ends with **Calls by station**: a table per crew
  station with its calls in running order (see [Crew
  calls](show-control.md#crew-calls)). A skipped cue, or a cue of a
  song left out tonight, is marked `SKIPPED`; tonight's running order
  (above) is the order of the rows.
- **Tracking sheet** — a row per layer (the groups and fixtures it lights,
  children indented), a column per cue **in number order**, because that is
  the order tracking resolves in. A cell holds what the layer plays in that
  cue. A value the cue sets or changes is shown plain (bold on paper); one
  that only **tracks** in from an earlier cue is grey in brackets, like
  `(Red)`. `release` marks the cue a layer is released in, and `out` the
  cue it has gone from the stage. It reads the same cascade the Run plays,
  so it cannot disagree with the stage.

The **Sheet** box switches between the two. **Save CSV…**, **Save XLSX…**
and **Save PDF…** write the sheet shown: the CSV and XLSX open in any
spreadsheet (a tracked value keeps its brackets, so it survives as text),
the PDF is landscape Letter, a wide tracking sheet continuing across
tables with the layer names repeated.

## The calling script

The stage manager's script or the lyrics, with the cues on the lines where
they are called: the **Calling Script…** button on a cue list's page (on an
empty list it reads **Start from a Script…**), or **More ▾ → Cue Sheet… →
Calling Script…** on the Show Tree tab (a production selected, or the only one). It opens a window of its own beside
the tree; it is a view of the production's cue lists, not another place
to keep cues.

- **A script per cue list.** Each cue list has a script of its own: the
  main list calls from the script, a band list from the lyrics or the
  chart. With two cue lists or more, **Cue List:** at the left of the
  window picks the one shown (the main list is marked `(main)`, and comes
  first). The window opens on the cue list selected in the Show Tree (a
  sub-cue's: its cue's list), else the main list. A list with no script
  yet opens ready to type into. GO, Follow, **Make Cues…** and **PDF…** are
  the shown list's. A show saved before scripts were per list opens with
  its one script on the main list.

- **Get the text in.** **Edit Text** lets you type or paste it; **Import…**
  reads a plain text or Markdown file (UTF-8). The script is kept with its
  cue list in the show file. A list without one has none. Its
  SCENE and LIGHTING lines can become cues in one go:
  [Cues from the script](#cues-from-the-script).
- **Place a cue.** Drag a cue from the Show Tree onto a word: its **GO** is
  called there (hold Alt for its **standby**). Or select the words, pick the
  cue in the box beside **Make Cues…** (it follows the cue selected in the
  tree; the shown list's cues come first) and press **Cue Here** or
  **Standby Here**; the box then moves to the next cue, so a script is
  called through from top to bottom. Right-click a line to place a cue
  there or take a cue off. Any cue of the production can be called on any
  of its scripts.
- **Read the margin.** Each line shows the cues called on it: `STBY 1.0.2
  Chorus`, `GO 1.0.2 Chorus`, with the number and name as the cue has them
  now (note in the printout). A name too long for the margin is cut short:
  hold the pointer over it for the whole line and its note. The words a cue
  is called on are underlined.
  Markdown `#` lines and lines that are a song section's title or name
  (the production's numbering scheme) are drawn as headings, also while you
  type.
- **The cue stays on its words.** Cues are placed by identity: renumbering
  or moving a cue changes the number in the margin and leaves it on its
  line; deleting the cue removes its marker (undo brings it back). Editing
  the text moves the markers with their words as you type: the margin keeps
  the numbers and the standby marks beside the lines they are called on,
  keystroke by keystroke, and turning **Edit Text** off keeps them there,
  in one undo step. A line typed in right where a cue is called
  pushes the cue down with its words; a marker on words you rewrite goes to
  the start of what you rewrote.
- **Follow the show.** With **Follow** on, the running cue's line is marked
  green and scrolled into view, and the next standby (the loaded cue, else
  the next to play) is marked amber, for the cue list shown. **GO** in the
  window is the Run tab's GO of that cue list (the main list's script: the
  main cue list): it goes through the same GO path as ⌘↩, the pad and show
  control, with the same guards.
- **Print.** **PDF…** writes the script with its margin as a PDF, in the
  cue sheet's page layout.

The main list's script is saved as a `CallingScript` element of its
production, as a production's one script was, so an older build still reads
it; another list's is saved inside its `CueList`, which an older build
skips.

### Cues from the script

A script that already says what the lights do can write the cues for you.
**Make Cues…** in the calling script's window reads every line that begins
**SCENE:**, **LIGHTING:** or **LIGHTS:** (any case, as a Google Docs ▸
Download ▸ Plain text export has them) and proposes a cue for each. The
line under the window counts the ones still to cue.

- **You see them first.** The list shows each proposed cue under its song:
  the number it would get, a name (the line's first words) and its note
  (the line's words). Untick a line, or a whole song, and the rest are
  numbered again. Nothing is made until you press **Make N Cues**;
  **Cancel** makes nothing.
- **Numbered for the show.** Under `{S}.{P}.{II}` each cue goes in its song:
  a line that is a song's name (`EVERYBODY SCREAM` for "Everybody Scream")
  starts that song, and a title line in capitals with a **LIGHTING:** line
  under it starts the next one, named from the script (`HEADS WILL ROLL`
  becomes "Heads Will Roll"). Lines before the first song are the preshow,
  song 0. A cue already on the script puts the script in its song from that
  line. In a song, a new cue goes after the cue called before it, else
  after the song's last cue: a cue not on the script yet is taken to come
  right after the one before it, so place your cues on their lines first
  if the new ones should go between them. Numbers follow the same rule as
  **+ Cue** (`1.0.3` after `1.0.2`, `1.0.1.5` between `1.0.1` and `1.0.2`).
  Without a scheme they follow on from the last cue.
- **Lines that have a cue are skipped.** A line where a cue's GO is called
  is shown greyed with that cue and gets no new one, so Make Cues can be
  used again as the script grows.
- **Made in one step.** The cues go into the cue list whose script is
  shown (**Cue List:**), each called on its line (the margin shows
  `GO 1.0.3 …`), its note the line's words. One **⌘Z** takes
  them all back, with the songs' new names and the marks on the script.

## Notes

Tech notes beside the tree: what you were thinking about a cue, a layer, a
show, a song section, a production or a palette, with the date, who wrote it and, if you
like, a snapshot of what you were looking at.

- **The notes pane** is along the bottom of the page, whichever tab is up,
  and goes with it into the Workbench. On a cue it starts with the **Cue
  note** and **Needs work**. It is as tall as what it holds:
  with no notes, its title and the box to add one, so the page
  above keeps the room; with notes it grows to about six lines, then
  scrolls. It follows the selection: the
  row selected in the tree, or a palette picked in the Library. Newest
  first, each note says when, who (**Your name** in Show Review, else the
  computer's account) and what.
- **Notes on a show or a song.** The Show page and the Section page have a
  **Notes** field too: plain text, for your thoughts on how to arrange its
  looks and the like. It is the first entry of the pane, marked "show note"
  or "section note", and it is in **All notes…** and the Markdown export, so a
  person or an AI can read it later. Clearing the field removes the entry.
- **Notes in the Library.** A palette, a reusable layer, a reusable cue and a
  group set take notes too: pick the row in the Library and the pane is on
  it. A row with notes shows the same **✎** mark at its right edge (in the
  warning colour while a note is open, plain when all are done), and hovering
  it shows the newest note. The notes are saved with the show; a note whose
  reusable or set is deleted goes with it (Undo brings both back). **All
  notes…** lists them and jumps to the row.
- **Add one.** Type in the box at the bottom and press **Return** (Shift+Return
  for a new line), or **Add**. A new note is open.
- **Snapshot the View.** **Snapshot the View** adds the note with the Rig
  Overview's camera (plane, turn, angle, zoom and pan), a small picture of
  it and the cue that was on stage. The Rig Overview opens if it is not
  already open. **Show Me** on the note puts the camera back. In Design it
  also selects that cue, so it is on the rig again. In Operate only the
  camera moves and the stage is left alone.
- **Open and done.** Tick a note when it is done; untick to open it again.
  An open note on a cue is [Needs work](#needs-work).
- **⋯ on a note.** Edit it, snapshot the view again, remove the snapshot or
  delete the note.
- **Marks on the rows.** A row with notes shows **✎** in its flags: orange
  with the count while notes are open, grey when they are all done. Hover
  the row to read the newest note.
- **All notes…** (the pane's header) lists every note in the show. Filter it
  by open or done, by item, or by words (a cue number works). Double-click a
  row, or **Go to**, to select its item in the tree. **Print…** prints the
  list. **Export…** writes it as PDF, with the pictures, or as Markdown, a
  checklist for after rehearsal.
- **Undo.** Every add, edit, tick, snapshot and delete is one step on the
  Show Tree's undo.

The notes are saved in the show file, inside the `ShowTree` element: a
`Notes` element with a `Note` for each, and each picture once as a
`NoteImage` (base64, a JPEG about 480 pixels wide, usually 20 to 60 KB). A
cue's note is still saved in the cue's `Note` attribute and Needs work in
`NeedsWork`, so an older build keeps both and skips the rest. The pane warns
when the pictures add more than 4 MB to the file; remove the snapshots you
no longer need. A deleted item's notes stay until the show is saved, so
undoing the delete brings them back.

## Seeing it on the rig

**Design mode: the cue you are editing is on the rig.**

- Selecting a cue, or a layer in it, plays that cue (its whole tracked
  state), and every change shows at once. The footer's stage chip says *"Stage:
  1.0.1 Verse (Show Tree)"*; click it to jump to that cue.
- Selecting another cue moves the preview there. A layer both cues share
  keeps running, with no re-fade.
- Its effects play on top of its looks, every time: a Breathe, a chase, a
  follow spot start with the cue you pick, in any order, picked again or
  after another. A follow spot in it takes the stick (whatever is open in
  the Workbench) and the footer says **◎ Follow:** who follows whom -- see
  [Moving a follow spot](stage-targets.md#moving-a-follow-spot).
- Selecting the list or nothing, or leaving the tab, stops the preview.
- **Play / Stop, Replay and Solo** sit at the top of the cue's page and of a
  layer's page (docked, the Workbench's own take their place):
  - **Stop** takes the cue off the rig; it stays off while you move
    between its layers, until **Play** or until you pick another cue.
    **Play** puts it back: on a layer's page, the whole cue with that
    layer in context.
  - **Replay** (**⌘R**) plays it again: the stage goes back to the end of the cue
    before (tracking included, and its last sub-cue if it has any), then
    this cue comes in with its fades, delays, transitions and effects. On a
    layer's page it is still the whole cue; with **Solo** on, only the
    soloed layer. A
    list's first cue comes from dark. **Replay** is also in the right-click
    menu of a cue and a hit. A layer's has **Replay This Layer**: only that
    layer goes back and comes in, and the rest of the cue stays up; one
    carried in plays from the cue that sets it. It is a preview: no cue list
    moves on, curtains and other machinery stay where they are, and hazards
    stay held. When every layer of the cue is carried in, it says there is
    nothing to play: replay a layer.
  - **It replays by itself after a change.** Half a second after you stop
    changing an effect that ends (Once, or a number of times), that effect
    plays again, over the rest of the cue. A new fade time, delay
    or curve replays the whole cue. A drag gives one replay, when you stop. An effect that loops
    is never started again: it takes the change as it runs. To turn this
    off, open the arrow on **Replay** and clear **Replay After a Change**
    (kept on this computer).
  - **Solo** plays only the selected layer (and its child layers), as the
    controller's walk does. Select another layer of the cue and that one
    plays alone instead; on the cue's page the whole cue plays until you
    pick a layer. Leaving the cue turns Solo off. Only means only: a list
    running for real goes on unseen while Solo plays, and a hit soloed
    plays only the hit (an empty one: a dark rig).
  - In Operate they stay in view, greyed: only the run is live there.
- **GO holds the preview.** GO, Back or Sub GO — from the Run tab, ⌘↩,
  the Control menu, OSC, MSC, the Virtual Console or a controller button
  bound to step a list — stops the preview *before* the cue plays, so
  only the run's values reach the stage. From the console the line at the
  top says *"Stopped the Show Tree preview so GO plays alone — Play brings
  it back"*; from OSC, MSC and the VC it happens without a word. The
  Workbench (in Build or docked here, Solo too), the Effect designer and
  the editors' Test plays hold the same way. Simple Desk, the Virtual
  Console, Focus and Refine and the programmer's flash are not previews:
  GO leaves them running.
- **The latest thing you do wins.** After GO the footer chip says
  *"● LIVE · Full Show · 1.0.1 Verse · Show Tree preview held"*; hover it
  for what is held and how to get it back (**Play**), click it to jump to the cue.
  Select a cue — another one, or click the one already selected — and it
  is on the stage again, and **only it**: the running list keeps going,
  unseen, so what you see is the cue you are on and nothing of the run
  under it. A dimmer you edit down, a layer you take out or Release, a
  Block, an empty cue or hit, a Solo — each shows on the rig at the next
  frame, not the run's look left standing (*"Stage: 1.0.1 Verse (Show
  Tree) · Full Show running"* in the footer chip). **Play** (in the
  toolbar, or the Workbench's) does the same. The next GO, or the preview
  stopping, brings the run back as it plays then; the next GO also holds
  the preview again.
- **The Run tab, in Design**: clicking a cue there shows it on the stage
  too, and puts it on standby, so GO plays the same look. Leaving the Run
  tab lets go of it. In Operate a click there only picks the cue; **Load**
  (or Enter) puts it on standby.
- **What you see is what GO plays.** The preview puts out what the cue puts
  out when it is played — the same values on every channel, also where
  layers overlap and in a cue that mixes (its own layers mix with each
  other there as they do on GO, highest intensity winning).
- When the preview stops, the stage is what really runs again. Nothing a
  chaser or the Virtual Console started is stopped.

**Operate mode: only the run is live.** Selecting and editing a cue in
the tree doesn't touch the rig; it reaches the stage when the cue next
plays, on GO, the live cue's own layers too. The top right says *"Operate:
changes to this cue reach the stage on its next GO"*. This isn't Blind:
that word, and its blue, show only while the **Blind** button is on.

### Changing a cue while the show runs

Every way works: dragging, the right-click menu, the keys (**⌘↑ ⌘↓**
too), the cue's page, **Crew Calls** and the command line. The first change
asks, *"In Operate: change the show's cues?"*, so a slip on the desk changes
nothing. Say yes and it asks no more until you leave Operate. A delete, and a
change to which list GO plays, still ask each time. **Cancel** is what Space
and Return press in these, so a hand going back to GO changes nothing.
**Rehearsal** doesn't ask,
and running the show (GO, Load, hits, notes) never does. A control surface's
edits, the AI Assist's plans and turning cues into sub-cues stay Design's, and
the plot, the patch and the Timeline stay locked.

**One edit doesn't wait: a palette itself.** Change a named palette (its
own page, or **Apply to: Everywhere**) and every cue playing it follows at
once, the live one too. To change only the cue you have open, use **This cue
only**.

- **Blind**, in Operate, is the **Blind view**: the plot, the Lighting
  Studio and every fixture picture show the cue you are editing here
  instead of the stage, while the stage keeps playing the run. Turn it on
  with the **Blind** button or **View ▸ Blind**; the footer turns blue and
  names the cue. Its effects move there as they would on stage: a dimmer
  pulsing, a chase, a colour change, a mover sweeping, timed from when you
  turned the view on or picked the cue. Only the pictures move; the stage
  doesn't change by a byte, and the effects stop when the view goes off,
  the window is minimised or the cue has none. Off (and after every mode
  change) they show the stage.
- **Blind** in Design mutes the physical rig while the 2D views keep
  showing, and that includes the preview. The footer says so in blue.
- The footer's live **power estimate** counts the preview as anything else
  lit in Design (see
  [Power distribution](other-improvements.md#power-distribution)).

**The camera tag.** A small camera in the bottom left corner of the Rig
Overview and of the Lighting Studio's plot names what that picture is
showing, whatever the rest of the window says:

- **PREVIEW · 1.1.2 Solo Start**: the cue, layer or hit you are editing. It
  also says *Solo: Towers in 1.1.2…* and *…without USTs*.
- **LIVE · 1.1.2 Solo Start**: what is running for real: a cue list, the
  Timeline (with its time), a hit or a button.
- **BLIND · …**: on the screens only; the lights don't show it.
- **Nothing playing**: nothing is on.

In Design the footer's **Next:** is what GO would play, which is often not
the cue you are looking at. It turns grey while the rig pictures show
something else; point at it to see what. In Operate it is never grey.

**The stage chip.** One item in the footer, right of centre, always says
what is lighting the stage, so a glance tells you whether the cue list is
doing it:

- **● LIVE · Act 1 · 1.2 Verse** (green): a cue list is running and its
  output reaches the rig; the list and its cue.
- **BLIND · stage holds 1.2 Verse** (white on the blue footer): Blind view.
  What you edit shows on the screens and does not reach the lights; the
  stage keeps the cue. **BLIND · rig muted** is Design's Blind.
- **Stage: 1.2 Verse (Show Tree)**: the cue you picked in the Show Tree is
  what is on: in Design, and in Rehearsal once you put it on stage.
- **Stage: Build look**: the Workbench preview or the programmer is what is
  on, over any list that runs underneath.
- **Stage: nothing on**: nothing runs, nothing is being built.
- **BLACKOUT · stage dark** (red) and **HELD · no output** (amber, Teaching
  holding real output): nothing reaches the lights whatever plays.

Hover it for the detail; click it for the Run tab while a list runs, else
the Show Tree. It changes when a list starts, stops or steps and when Blind,
Blackout, Teaching or the mode change, never per frame.

## Stack effects on a layer

A layer plays one effect of each kind together — say a **Position** effect
(a ballyhoo) and a **Dimmer** effect (a breathe) on the same movers:
the movement keeps its pan and tilt, the breathe scales the level. On the
layer's **Effect** row, **⋯ ▸ Set to** adds any effect palette beside the
others, and **Design a New Effect…** designs one there — in the Workbench
docked in place of the page, on that layer's lights, **↩ Show Tree** back;
each kind gets
its own row (*Position effect*, *Dimmer effect*…). Another of the same
kind replaces that row's. See [Stack a movement and an intensity
effect](effects.md#stack-a-movement-and-an-intensity-effect).

In the docked Workbench, **drag a look's row onto another layer** to move
it there (⌥ copies), one undo step; press and drag moves, ⇧/⌘-click
selects several. **Drag a layer row** between the cue's own layers to change their order (below the
last: it plays last), or onto one to
[merge](#split-and-merge-layers) the two; moving a layer to
another cue is the tree's drag, or Cut and Paste. **Renaming** (Return, F2) selects the cue's words, not
its number: type to rename. A cue with no name yet opens with the cursor after
its number and nothing selected. Backspace or click into the number to change
that too.

## The command line

The line at the **bottom** of the tab is for typing what you would say. It
is always there and calls the same operations as the mouse.
New to it? [Typing the show](https://sandinak.github.io/qlcconsole/class/2-8/)
(the course's Lesson 2.8) teaches it in seven short parts.

- **Getting to it.** Start typing. A letter or number typed in the tree or the
  Library goes in the line, so there is nothing to click first
  ([One keyboard](#one-keyboard-for-the-tree-and-the-line)). **Esc** goes back
  to the tree.
- **Running a command.** **Enter** runs it. What it did, or why it couldn't,
  is in the row over the line. It goes when you move on to another row with
  the mouse or the arrows; a question waits for its answer. **⌥↑ ⌥↓** or
  **⇧↑ ⇧↓** bring back earlier commands, also those of the last time the app
  was open.
- **Seeing what you typed before.** **▴** at the end of the line opens it to a
  terminal ([The line as a terminal](#the-line-as-a-terminal)).
- **Clearing it.** **Ctrl+U** clears the line and **Ctrl+Y** puts it back: on
  from the start on a Mac, elsewhere once you pick it
  ([Editing the line](#editing-the-line)).
- **Tab shows what can come next** and completes the word
  ([Tab completion](#tab-completion)).
- **Every word, with examples.** The **?** button beside the line opens the
  help over it, and closes it again. So do **?** typed first in the line, **F1**
  while the line has the keyboard, and `help`. Click an example to put it in
  the line.
- **Emptying it.** `clear` (or `cls`) takes away the answer, the help and what
  the terminal shows, as in a shell. The show and your earlier commands stay,
  and so does a question waiting for its answer.
- **Typos and plain words.** A line that doesn't read is first told apart:
  a **typo** (the command line's words and the show's names with a slip --
  `towrs colour blu`, `relase Towers`, `go 1.2.3`) is put right in the line
  (*Did you mean …?*), nothing runs, and **Enter** runs the corrected line
  while **Esc** puts back what you typed. **Plain words** (*make the towers
  blue for the chorus*, *why is FOH 3 on*, or a command that goes on in
  words) go to AI Assist when it is on (Settings ▸ AI Assist) and the
  console is in Design; a spinner turns in the line and *Asking AI Assist…
  Esc cancels* shows beside it until the answer comes. With it off, plain
  words say where to turn it on; in Operate they say AI Assist is Design's,
  and only the spell-check runs. Build's command bar does the same. See
  [AI Assist](ai-assist.md).
- **One undo step each.** Every command is one undo step. A command that
  fails part way changes nothing: the line stays, and the reason shows in
  red over it, with a **✕** in the terminal.
- **After one that didn't run**, all of it is selected: type the next one and
  it takes its place, or click a cue in the tree, which selects it. To put the
  line right, press **→** or click in it. **⇧↑** brings it back later.
- **Quotes only when needed.** A name needs no quotes where it can only be
  the name: `cue + Big chorus block`, `section Everybody Scream`,
  `palette colour Amber 2 #ffb000 in 01-Song`. What may follow the name
  (`block`, `follow 2`, a value, `in` and a folder) is read as that, so a
  cue called just *block* is `cue + "block"`. Where the words could be more
  than a name, nothing runs and the line says how to type it:
  `hit Cut in the dark` asks for quotes, and so does `cue 9 dup` when there is
  no cue 9 to duplicate. Quotes always work.
- **Where it acts.** The prompt before the line says where you are, as a
  shell's does: `1.0.2>`, or `Towers>` with a layer selected. That is what is
  selected in the tree, always, and a command acts on it ([Where the line
  is](#where-the-line-is)). It leaves the selection on what it made or
  touched: on a layer, `fade 2`, `undo` and `help` leave you on that layer.
  A look typed with only the cue selected goes on all of it, and the line says
  so: *dimmer 50 on the whole cue*.
- **Several cues at once.** Select them in the tree, or name them first:
  `cue 1.0.5 thru 1.0.8`. The words then act on every one of them, as the
  right-click menu does, in one undo step ([below](#several-cues-at-once)).
- **It shows the line for what the mouse did.** Skip three cues from the
  right-click menu and the line says *Or type: skip 1.0.5 thru 1.0.7*; drag a
  cue, set a fade on its page or drop a palette on a layer, and it says the
  words for that. Click them to put them in the line, to run again or change.
  Before them is [how far the edit went](#how-far-an-edit-went), when other
  cues changed with it.
  It says nothing when no single line does all of it, and nothing about what
  you typed yourself.
- **Click what you'd type next.** While a command is half typed, a click
  puts a name in it ([below](#clicks-into-a-half-typed-command)).

| Type | Does |
|---|---|
| `cd Fall/Set 1/Thriller` · `cd thriller` · `cd 1.0.2` · `cd Towers` · `cd ..` · `cd /` · `cd -` · `cd` | Goes to a production, a cue list, a song, a cue or its layer, by its path, its name or its number; one up; to the top; back where you were; to the main list ([Where the line is](#where-the-line-is)) |
| `ls` · `ls ..` · `pwd` | What is there: its songs, its cues, a cue's layers; click one to go to it. `pwd` says the whole path |
| `.` · `open` · `open 1.0.2` · `. Thriller` · `close` | [Opens the row in the tree](#where-the-line-is), one level down: a cue shows its layers. `close` shuts it |
| `production "Corporate Gig"` | Selects that production, or makes it |
| `production "Corporate Gig" current` · `production current` · `production none` | Makes it (or the selected one) the **current production**, or none |
| `production rename "Spring Gala"` · `production "Fall" rename "Spring"` | The selected production's name, or that one's |
| `numbering show.part.iteration` · `numbering hundreds` · `numbering free` · `numbering none` | The production's **Numbering**: how its cues are numbered, and so its songs |
| `main` | Makes the selected list its production's main list |
| `list "01-Opener"` | Selects that cue list, or makes a new **Tracking** one in the selected production |
| `cue 1.0.1` · `cue Verse` | Selects that cue, by its number or its name. A number no cue has makes one, and the line says *New cue 1.0.1* |
| `cue 1.0.9 "Verse"` | Makes cue 1.0.9 with that name. On a cue there is, the quotes say it is a name: it is renamed |
| `cue 1.0.2 fade 3` · `cue 1.0.2 Towers colour Blue` · `cue Verse skip` | Does what follows in that cue, and selects it. A cue's name never changes this way: `cue 1.0.2 Hero` puts `cue 1.0.2 rename Hero` in the line, to run with **Enter** |
| `cue + "Verse"` | A new cue after the selected one, numbered as + Cue does (from a sub-cue: after its cue) |
| `cue + after 1.0.4` · `cue + Verse before 1.0.4` | A new cue there, wherever you are, with a point number where no whole one is free. By a cue's name too: `cue + after Chorus`. A name with that in it goes in quotes: `cue + "after 1.0.4"` |
| `sub "Hit"` · `sub + "Sweep" follow 0.5` · `sub "Strobe" subgo` | A **sub-cue** of the selected cue (after the selected sub-cue); Auto-follow after 0.5 s, or Sub GO |
| `follow 1.5` · `subgo` | The selected sub-cue auto-follows after 1.5 s, or waits for Sub GO |
| `subend loop` · `subend stop` | At the end of the cue's sub-cues, Sub GO goes to .1 again, or does nothing |
| `fade 3` · `fade in 1 out 3` · `fade out 2` | The selected cue's fade in and out, in seconds |
| `hold 4` · `follow 4` · `hold go` | A main cue: the next cue plays by itself 4 s after this one has faded in; `go` waits for GO again. A hit: its Hold, the least time it is up |
| `link 12` · `link off` | After the selected cue the list goes to cue 12 instead of the next one; `off`: the next one again |
| `loop 3` · `loop go` · `loop 1 thru 5` · `loop 1 thru 5 3` · `loop off` | The cues from 1 to 5 play again: 3 times in all, or (`go`, or no number) until GO. With no cues named the loop ends at the selected cue and starts at the first of the cues that Auto-follow into it |
| `curve smooth` · `curve easein` · `easeout` · `straight` | The selected cue's [fade curve](#fade-curves-and-delays) |
| `Towers colour Blue fade 4 delay 2 curve smooth` | That look's own fade, delay and curve |
| `fade 3 0.0.3 thru 0.0.5` · `hold 4 0.0.3, 0.0.7` · `curve smooth 0.0.3 thru 0.0.5` · `block 0.0.3 thru 0.0.5` | The same (and `track`, `cueonly`, `default`) for the **cues named**, not the selected one, in one undo step |
| `timecode 00:01:23:10` · `timecode 00:01:23:10 0.0.3` · `timecode none` | **At timecode** of the selected cue, or the cue named; it plays when the list follows timecode (the line says so if it doesn't) |
| `called at 1:02.5` · `called at 1:02.5 0.0.3` · `called none` | **Called at**: when Rehearse calls that cue's GO |
| `song "Everybody Scream"` (or `section`) · `song 2` | Goes to that song of the list, by its name or its number. A name it hasn't makes a new song at the end of the list (+ Section); sets Show.Part.Iteration first if the show has no scheme |
| `section rename "New name"` · `section "Everybody Scream" rename "Scream"` | **Renames a song**: the one selected (its row, or a cue in it), or the one named |
| `list rename "New name"` · `list "01-Opener" rename "01-Finale"` | Renames the selected cue list, or the one named (when each song is a list of its own) |
| `rename "New name"` (or `name`) | Renames what is selected: the layer, else the cue, else the song or cue list whose row it is |
| `cue 1.0.1 rename "Verse"` | Renames cue 1.0.1 (it has to be there) |
| `rename ""` | Takes the name away. `rename` with nothing after it changes nothing |
| `undo` · `undo 3` · `redo` | Takes back the last change, or the last three |
| `renumber 0.0.3 to 0.0.5` · `renumber to 0.0.5` | Gives a cue (none named: the selected one) another number, and its place in the list. A number another cue has is refused |
| `move 0.0.3 after 0.0.7` · `move 0.0.3 thru 0.0.5 before 1.0.1` · `move after 0.0.7` | Moves cues, numbered to fit where they land. It asks before another cue's number changes ([Putting cues in between](#putting-cues-in-between)) |
| `renumber song` · `renumber song from 10 step 5` | **Renumber Song**: the selected song (its row, or a cue in it) from 1 by 1, or as you say. While show control (OSC or MSC) is on it asks first, since that fires cues by number |
| `renumber level` · `renumber level from 10 step 5` · `renumber hits` | **Renumber This Level**: the cues at the selected cue's level, the same way; the selected cue's hits **H1**, **H2**, **H3** in order |
| `cue 4.S2` (or `cue 4.2`) | Selects sub-cue 4.S2 (when no main cue has that number) |
| `inline` | The selected sub-cue becomes a main cue of the list, right after its cue; the sub-cues after it stay ([Sub-cue ↔ main cue](#sub-cue--main-cue)) |
| `sub of` · `sub of 4` | The selected cue becomes the last sub-cue of the cue before it, or of cue 4 |
| `track` · `block` · `cueonly` · `default` | Sets the selected cue's mode (`default` = List default). Also works after `cue …`: `cue + "Out" block` |
| `track list` · `block list` | The cue list's own **Mode**: Tracking, or Non-tracking (each cue plays on its own) |
| `base` | Makes the selected cue the base cue |
| `Towers colour Blue dimmer 45` | The cue's layer on Towers (made if needed; a grey one is brought in), then its looks |
| `Towers USTs dimmer 100` | **One** layer on both, as a drop of both does |
| `Towers+USTs dimmer 100` | The same |
| `Towers, USTs dimmer 100` | A layer **each**, as an ⌥-drop does |
| `Movers/Front/Spots colour Red` | A group by its folder path |
| `T1-CW colour Red` | A fixture by name works as a group does |
| `cue look colour Red` · `colour Red` | A cue look. The short one works while a cue's row is selected (with layers selected it sets them) |
| `cue 1.0.5 thru 1.0.8` · `cue 1.0.5, 1.0.7` | Selects those cues, for the lines that follow |
| `cue 1.0.5 thru 1.0.8 Towers dimmer 50` · `cue 1.0.5 thru 1.0.8 fade 3` | Does what follows in each of those cues, and leaves the selection where it was ([Several cues at once](#several-cues-at-once)) |
| `update Towers dimmer 50` · `update dimmer 50` | **Update Cue**: changes the value in the cue that set it, not in this one, and says which cue that was. The short one is for the layer selected |
| `Steps effect Sinelon colour Red` | An effect, and its own colour. Any effect of the library works, before the show has used it: the show then has it too, and the answer says *new palette*. Where the show has its own effect of that name, it is the show's |
| `Steps effect speed 2` · `Steps effect Sinelon speed 2 size 40` | An effect's settings, by the names on its rows, for this cue only (it becomes the cue's own). `default` puts one back. A rate can be typed as the time one cycle takes: `speed 2s`. `speed` is how fast any effect goes, also one whose row calls it *Cycles per second* or *Flicker rate*. A setting it hasn't: the line lists those it has |
| `palette Sinelon speed 2 runs once` | The same on the effect's palette: every cue that plays it, and it says which. `runs loop`, `once` or a number |
| `Towers gobo none` (or `off`) | None: off here |
| `Towers gobo clear` | Clear: inherit again (`effect none` / `clear` covers every effect there) |
| `Steps colour #33aa55` | Reuses the palette that plays exactly that, else makes one ([how](#values-you-pick-or-type)) |
| `Steps dimmer 45` (or `45%`) | The same for a level, 0–100 |
| `function Haze look, House lights` | Functions played as they are, a layer each |
| `release Towers` · `release Haze look` | Turns Release on, or off again, on the layer of those groups, or on the ▣ layer playing that function. The answer says which. `release Towers on` or `off` says it yourself. With several cues selected, all of them get the same |
| `bring Towers` · `starthere Towers` | On a layer the cue carries in (a grey row): **Bring Into This Cue**, or **Start Here Instead**, which says the cues that no longer have it. `starthere` asks first, as the menu does (`y` or `n`; `anyway` at the end skips it) |
| `split` · `split Towers USTs` · `merge` · `merge Towers, USTs` | **Split Layer** (one per group) and **Merge Layers**: the layers selected, or the ones named |
| `add USTs` · `add USTs to Towers` | Puts a group, set or fixture **into a layer** the cue has: the selected one, or the one on the groups after `to`. Its looks stay |
| `remove USTs` · `remove USTs from Towers USTs` | Takes it out again; the layer's last group stays (`delete layer` takes the layer) |
| `delete` · `delete cue` · `delete 0.0.3 thru 0.0.5` · `delete 0.0.3, 0.0.7` | **Deletes** the selected layers (else the selected cues), always the selected cues, or the cues named. As with ⌫: Undo brings them back, and it asks only [in Operate](#what-it-asks-first). On a grey layer (carried in from an earlier cue) `delete` changes nothing and says what does: `untrack` stops it here. On a target's move it deletes the move |
| `delete song 2` · `delete song "Ballad"` · `delete song` | **Deletes** a song and all its cues: the one named, else the one selected. It asks first (`y` does it); `delete song 2 anyway` doesn't ask |
| `delete layer` · `delete layer Towers` · `delete layer Towers, Haze look` | Deletes the selected layer, or the selected cue's layers on those groups or playing that function |
| `note Wait for the bow` · `note 0.0.3 "Wait for the bow"` · `note ""` | The cue's **note**, in place of the one it has; `""` takes it away. A cue named needs the text in quotes |
| `note list "Keep it dark"` · `note song "Cold open"` | The selected cue list's **Notes**, or its song's |
| `target Announcer to DSC` · `target Announcer to Podium` · `to home` · `to off stage` | The selected cue moves that [stage target](#target-moves) there, to a stage area or a mark of the show, and it stays until a cue moves it again. The line says how many cues change |
| `needswork` · `needswork 0.0.3 thru 0.0.5` · `needswork off` | Marks cues **Needs work**, or clears it |
| `blocking Apron number` · `blocking default` · `blocking track` | The selected cue's **Blocking**: one of the show's, Default, or the cue before's. Cues can be named after it, as after every setting below: `blocking Apron number 0.0.3 thru 0.0.5` |
| `fast` · `fast off` · `mix` · `mix off` · `venuefocus` · `venuefocus off` · `anchor` · `anchor off` | The cue page's ticks: **Fast: Next GO Never Held**, **Overlapping layers mix**, **Make this a venue focus cue**, a timecode **Anchor** |
| `call House standby "House to half" go "House half"` · `call House none` | What that [crew station](show-control.md#crew-calls) is told at the cue. The part you don't type stays as it was |
| `include 0.0.3` | Includes that cue; again, takes it out |
| `skip 0.0.3` · `skip 0.0.3 thru 0.0.5` · `skip 0.0.3, 0.0.7` · `skip` | **Skips** those cues (none named: the selected one); [Skipping cues](#skipping-cues) |
| `unskip 0.0.3` · `unskip 0.0.3 thru 0.0.5` · `unskip` | Puts them back: GO plays them again |
| `timeline play from "Song 1"` · `timeline play "Main Show" from 1:23` · `timeline stop` · `timeline jump Finale` · `timeline none` | What the selected cue does to the Show timeline as it goes on: plays it (from a marker, song or time), stops it, or jumps to a marker and plays on; `none` takes it away ([Cues on the Show timeline](shows.md#cues-on-the-show-timeline)) |
| `timeline follow` · `timeline follow off` | The selected list follows the Show timeline's playhead (Follow timecode, from the Show timeline), or stops following |
| `timecode follow` · `timecode follow off` | The selected list follows the incoming timecode (**Follow timecode**), or stops following |
| `mib on list` · `mib off list` · `mib show list` · `mib` | The list's **Move in black**: on or off whatever the show says, or the show's again; alone, says what it is ([Move in black](#move-in-black)) |
| `nomib 0.0.3` · `nomib 0.0.3 thru 0.0.5` · `allowmib 0.0.3` | **Don't move in black into** those cues (none named: the selected one); `allowmib` takes it away |
| `try Towers colour Blue` · `try off` | [Shows a change without recording it](#try-a-change) |
| `keep` | Records what you are trying |
| `record` | Record as new cue, as the button does (your setting, or it asks) |
| `record selected` · `record running` · `record lit` | Records what the word says |
| `US in Steps colour Red` | A **child layer** on US under the cue's Steps layer |
| `set "Towers" SL SR` | Makes a **fixture group** of the groups, which keeps up with them (again: new members) |
| `stage "Fountain SR" dimmer 45` · `fixture "Fountain SR" dimmer 45` | A Stage Group's lights, or the fixture group of that name; only needed when both have it |
| `Towers dimmer 45` | A Stage Group or an older show's set works by name as a group does |
| `Towers aim DS-Edge spread 0 group pairs cross mirror` | A line aim and its settings |
| `cue look spread +5` | The cue's Spread: reaches the layers aiming at a line |
| `name "Hero"` · `name ""` | Names the selected layer (else the cue); "" = automatic |
| `copy` · `copy cue 1.0.2` · `copy layer Towers` · `paste` · `paste before 1.0.5` | Copy and paste, as ⌘C / ⌘V: every cue selected, else every layer |
| `copy 1.0.2 after 1.0.5` · `copy 1.0.2-1.0.4 before 2.0.1` · `copy after 1.0.5` | New cues right there: one, a list, a run (`thru` or a dash) or what is selected. It asks before another cue's number changes: `y` makes room, `n` takes point numbers ([Putting cues in between](#putting-cues-in-between)) |
| `cut` | Cuts the selected layers, as ⌘X: `paste` moves them into the selected cue |
| `copy to 1.0.5` · `copy to "Finale"` | Copies what the prompt ends in: the cue, layer, hit, song, cue list or production you are in |
| `copy 1.0.2 to "Finale"` · `copy 1.0.2 thru 1.0.4 to "Act 2"` | From anywhere, as new cues at the end of that [song or cue list](#record-and-duplicate). A cue's name works too, and it asks before it replaces that one |
| `copy cue 1.0.2 to 1.0.5` · `copy cue 1.0.2 to 1.0.5 thru 1.0.8` | [Copies that cue onto another](#record-and-duplicate): its layers, looks and times. A number no cue has makes a new cue (several cues: from that number on). It asks before it replaces anything: `y` or `n` |
| `copy layer Towers to 1.0.5` · `copy layer Towers from 1.0.2 to 1.0.5 thru 1.0.8` | A layer into other cues, from the selected cue or the one after `from` |
| `copy Towers colour to 1.0.5 thru 1.0.8` · `copy cue look colour to 1.0.5` | One look only (or several), into other cues |
| `copy Towers to Steps` | Steps looks like Towers in the selected cue |
| `copy list "Act 1" to "Act 2"` · `copy list "Act 1" to production "Spring"` · `copy production "Fall" to "Spring"` | A whole cue list or production onto another, or to a new name |
| `copy song "Opener" to "Finale"` · `copy song "Opener" to list "Act 2"` | A song's cues in place of another's, as a new song (a name no song has), or into another cue list |
| `copy 1.1.2.H1 to 1.1.4` · `copy hit "Stab" to 1.1.4 thru 1.1.6` · `copy 1.1.2.H1 to 1.1.4.H1` | A hit, to other cues or onto another hit |
| `copy times 1.0.2 to 1.0.5 thru 1.0.8` | Only the cue's fades, their curve and its hold |
| `move layer Towers to 1.0.5` | The layer goes from the selected cue into that one. It asks before it takes another's place |
| `swap 1.0.2 1.0.5` · `swap` | [Two cues trade places](#record-and-duplicate); the numbers stay. Alone: the two selected |
| `swap Towers Steps` · `swap Towers Steps 1.0.1 thru 1.0.9` · `swap Towers Steps list` | Two groups trade looks: in the selected cue, in those cues, or in the whole list |
| `… anyway` · `… points` · `y` · `n` | Doesn't ask: replaces, or makes room · doesn't ask: point numbers · answers what the line asked. **Esc** leaves everything as it is |
| `replace Blue with Navy` · `replace Blue with Navy 1.0.1 thru 1.0.9` · `replace Blue with Navy list` | Another palette wherever this one is used: in the selected cue, in those cues, or in the whole list |
| `reusable` · `reusable "Back Wash"` | **Make reusable**: the selected layer (else the cue), named as given |
| `use Back Wash` | A use of that reusable: a layer in the selected cue, or (a reusable cue) a cue after it |
| `unlink` | **Unlink Here**: the selected layer (else cue) keeps what it is, as its own |
| `detach` · `detach list` | The selected layer to a plain scene; the selected list to a plain chaser. `detach list` asks first, as the menu does |
| `convert` · `convert apply` | **Convert to Tracking**: what would change, in the help pane; then do it |
| `tidy` | **Tidy Repeats** on the selected list: it plays as before |
| `replay` | **Replay** of the selected cue, layer or hit |
| `deselect` | Lets go of [lights picked on the plot](#lights-picked-on-the-plot) or in the Rig Overview (also `unpick`, or **Esc**) |
| `palette colour "Amber 2" #ffb000` · `palette dimmer "Half" 50 in "Levels"` | A **new palette** of that type (colour, dimmer, position, aim, beam, gobo, zoom, shutter, effect), valued and filed if you say so; it opens in the Look Editor |
| `palette Amber rename "Amber 3"` · `move "01-Song"` · `move none` · `dup` · `edit` | Rename, file in a folder (or none), duplicate, open in the Look Editor |
| `palette Amber delete` · `delete anyway` | Delete: refused while something uses it (it says what), unless `anyway` — then every use is cleared with it (Undo puts them back) |
| `palette folder "01-Song"` · `rename "02-Song"` · `delete` | A palette folder: new, renamed, deleted (what is in it moves up) |
| `hit folder "Stings"` · `rename "Big Stings"` · `delete` | A folder of hits, the same way; `hit "Stab" in "Stings"` files a hit in it |
| `hit "Stab"` · `hit "Stab" in "Stings"` · `hit "Slam" for cue 2.3` · `hit "Slam" for list` | Selects that **hit** of the production, or makes it (and the Hits section); `in` files it. `for cue 2.3` makes it a hit for that cue (it may fire only while that cue is live; the cue must exist in the selected list, else the line says so), `for list` one for the selected list; neither takes a folder. Then set its layers as on a cue (`look` still works) |
| `override` · `override off` · `subgo` · `subgo off` | The selected hits: **Override**, and whether **Sub GO** fires them in turn |
| `1.1.2.H1` · `hit 1.1.2.H1` · `hit H1` | Selects a **cue's hit by its number** in the selected list; **H1** alone is the selected cue's (with none selected, the cue on stage's). A number that isn't there says so and makes nothing. It works where a cue number does: `1.1.2.H1 rename Ahhh`, `note 1.1.2.H1 "on the breath"`, `delete H2`, `renumber 1.1.2.H3 to H1` |
| `vcpage` | **Make VC Page** for the hits where the selected hit lives, or its folder (else the production's own hits) |
| `adopt "Old Busk"` | **Adopt as a Hit**: a scene becomes a hit |
| `wb` · `wb 0.0.3` | The selected cue (or layer), or that cue, in the **Workbench** ([Working on a cue in the Workbench](#working-on-a-cue-in-the-workbench)). A sub-cue, a hit or a cue's name does too: `wb 1.0.2.S1`, `wb Verse` |
| `dup` · `dup 1.0.2-1.0.4` · `dup after 1.0.5` | As **Duplicate**: every cue selected or the ones named, right after the last of them, or where you say. Always the copy, without the question ⌘D asks in a tracking list |
| `undo` · `redo` | Undo and Redo (one history with the palettes, [Undo](#undo)) |
| `help` · `help spread` · `?` | The language, with examples (see below) |
| `clear` (or `cls`) | Empties what the line shows, never the show |

### Where the line is

The line is always somewhere, as in a Unix shell: in a **production**, a **set**
(a cue list), a **song** and a **cue**. The prompt says the last part of that
path, and pointing at it says all of it, here `/Fall/Set 1/Thriller/1.0.2`:

```
1.0.2> fade 3
```

**The whole path before the line**, if you would rather have it there, is
**Settings ▸ Editing ▸ Command Line ▸ Prompt shows**. The
[terminal](#the-line-as-a-terminal) has it in its title.

**The path and the tree are one thing.** The prompt shows what is selected:
click a row and the prompt says it; type `cd` and the tree selects that row.
So a command, `delete` too, acts on what the prompt ends in; only a cue you
name by its number is another.

The tree scrolls to put a place you typed in its middle, unless it is about
there already.

| Selected | The path ends in |
|---|---|
| A song, a cue list, a production | `/Thriller`, `/Set 1`, `/Fall` |
| A cue, a sub-cue | `/Thriller/1.0.2`, `/Thriller/1.0.2.S1` |
| A cue's layer | `/1.0.2/Towers`. A grey row is no layer of that cue yet: `/1.0.2` |
| A hit | Where it fires: `/Thriller/1.0.2.H1`, `/Set 1/Clap`, `/Hits/Blackout` |
| Several cues | `/Thriller/1.0.2 thru 1.0.4`, `/1.0.2, 1.0.7`, or `/9 cues`. Of two songs: `/Set 1/1.0.2, 2.0.1` |
| Several layers | `/1.0.2/2 layers`; the same one in two cues: `/1.0.2, 1.0.3/Towers` |

| Type | Goes |
|---|---|
| `cd Fall/Set 1/Thriller` | Down to that song. No quotes needed for spaces; capitals don't matter |
| `cd Thriller` | To it from anywhere, if only one place has that name. If two have, it says both paths and stays where it is |
| `cd 1` | In a list: to its song 1. In a song, or a cue of it: to that song's cue 1, as `cue 1` does (no such cue: to song 1) |
| `cd 1.0.2` · `cd 2 thru 4` | To that cue, or those |
| `cd Verse` | To the cue of that name: this song's, else this list's, else any. A song or a list called that comes first; two cues of the name in one place, and it says both |
| `cd Towers` · `cd H1` | In a cue: to its layer on the Towers, to its hit. A grey one, carried in from another cue: it says which, and stays |
| `cd ..` · `cd ../..` · `..` | One up, from a cue to its song; two up |
| `cd /` · `cd /Fall` | To the top; from the top down |
| `cd` | To the production's main list |
| `cd -` | Back where the last `cd` or `song` left from, the same cues selected |
| `.` or `open` | Stays, and opens it: what is below shows in the tree |
| `. 1.0.2` or `open 1.0.2` | To that cue, opened |
| `song Thriller` · `song 1` | To that song of the list you are in, from anywhere in it |

**`.` opens what the prompt ends in**, one level down, as the arrow beside
the row does: a production shows its cue lists, a list its songs, a song its
cues, a cue its layers and hits. On a cue, the **Layers** line on its page
opens too, for that cue only: the next cue's is as you left it. `open` is the
same word written out, and either takes a name, a number or a path. **`close`**
shuts it again; on a layer it shuts the layer's cue, and `close Thriller` in a
cue of Thriller leaves the song selected. They only show and hide rows. Going
to another cue, `. 1.0.2`, selects it, so in Design the preview follows as
with a click; after **STOP ALL** the stage stays off.

`ls` lists what is there with links to click (the sets of a production, the
songs of a set, the cues of a song, a cue's layers and what each plays),
`ls Set 2` what is in there, and `pwd` says the whole path. After `cd `,
`ls ` and `open `, **Tab** lists the places, one level at a time, then the
cues and layers near; a click on a row puts it in. A name with a `/` in it
works as it is: `cd AC/DC`. Out of the cue list by a name alone, the answer is
the whole path.

**A cue's short number means this song's.** In Thriller, song 1:

| Type | Means |
|---|---|
| `cue 2.3` | **1.2.3** |
| `cue 3` | the only cue of the song that ends in 3. If 1.1.3 and 1.2.3 both do, nothing runs and the line says both |
| `cue 1.0.5`, `cue 2.0.1` | A whole number is itself, from anywhere |
| `delete 2 thru 4` · `copy cue 2 to 5` · `skip 3` | The same, wherever a cue's number goes. A cue's name does too: `skip Verse` |

A short number the song doesn't have is refused, with the whole number of
the cue elsewhere that you may have meant: it never reaches into another song
by itself. This is for lists numbered *song.part.cue*, and for **Hundreds**
(in song 1, `cue 5` is 105). In a list of whole numbers, `cue 7` is cue 7
wherever you are.

**A copy starts from there.** `copy to 1.0.5` copies what the prompt ends in,
and in a song `copy to Finale` copies that song. From anywhere else, say which:
`copy 1.2.3 to Finale` ([Copying one thing onto
another](#record-and-duplicate)).

**What is new goes there.** `cue + "Bow"` goes after the cue on the prompt;
with the song there, at the end of that song. In a song `cue 9` makes **1.0.9** (a song with several
parts asks which: `cue 2.9`). Tab lists the song's own cues first.

A whole path too long for the prompt is shortened from the front
(`…/1.0.2>`) so that the line keeps its room. `set` is another word: it makes a
**fixture group** (`set "Towers" SL SR`), never a place.

### Lights picked on the plot

Click or lasso lights on the Lighting Studio's plot, or click them in the Rig
Overview (**⌘-click**, Ctrl on Windows and Linux, adds one; a drag there turns
or moves the view). The prompt says them after the cue:

```
1.2.1 · USTs> colour Blue
```

- **A line that starts with a look is about those lights** in that cue, as one
  layer: `colour Blue`, `full`, `+10`, `effect Sinelon`, and `release`. Any other
  line is about the cue, as always: `fade 3`, `name Verse`, `Towers colour Red`.
- **The cue stays selected**, so the next look goes on them too. Go to another
  cue and the lights come along. A layer you had selected gives way to its cue.
- **Lights that are all of a group's** go on the cue as that group, so what you
  change in the group later follows. The line says so the first time, with **Use
  just the 6 lights** to click if that isn't what you meant. A cue that has a
  layer on them already keeps that one.
- **Two groups with the same lights:** it asks which one, and remembers it until
  you quit.
- `delete` asks too: the cue, or only its layer on those lights. `delete layer`
  and `delete cue` don't ask.
- **Type where you are.** With the lights picked, a letter on the plot or in the
  Rig Overview starts the line, while the Show Tree is in front in its window.
- **Letting go:** **Esc** (in the line, the tree, the plot or the Rig Overview),
  `deselect`, or a click on an empty part of the plot. Picking a layer in the
  tree does it as well.

It is the same when you type a group light by light: `LM70 1, LM70 2, …` with
every light of **USTs** in it makes one layer on USTs, not one for each. And it is
the same from a right-click: **[Use in Cue ▸](build.md#one-selection)** puts the
lights in as their group, says so, and has **Just the 6 Lights** beside it.

Only while you design: in **Operate** the prompt says the cue alone.

### Several cues at once

Select cues in the tree (⇧-click, ⌘-click), or type `cue 1.0.5 thru 1.0.8`
(`cue 1.0.5, 1.0.7` for cues apart; a dash between two numbers is `thru`
wherever cues are named, `fade 3 1.0.5-1.0.8`), and the next lines act on all of
them:
`fade 3`, `hold 4`, `curve smooth`, `track`, `block`, `cueonly`, `skip`,
`delete`, `copy`, `dup`, `nomib`, `needswork`, `textcolour red`,
`release Towers`, `untrack Towers`, `function Haze look`. They stay
selected for the line after. The same words work right after the cues, with
nothing selected first: `cue 1.0.5 thru 1.0.8 skip`.

**One look in all of them:** `cue 1.0.5 thru 1.0.8 Towers dimmer 50` sets the
Towers' level in each, as if you had typed it cue by cue. In a tracking list
it is set only where it has to be: the first cue sets it, a cue that had its
own value for it is changed, and the others track it, so a later change to
the first cue still reaches them. The line says which cues set it, and when
the value tracks on into the cue after the last.

A word that is one cue's by nature (`note`, `renumber`, `name`, `timecode`,
`record`, `link`, `target`, `include`, `reusable`, `use`, `sub`) says so and changes nothing.

**With the mouse:** with several cues selected, the page beside the tree is
for all of them. It has their **fades** and curve, what the next cue waits
for (**GO**, or **Auto-follow after** a time), **Mode**, **Skip** and
**Don't move in black into them**. A field reads *mixed* where the cues
don't agree, and leaves them alone until you set it. **One look** at the
bottom puts a look on a group in every one of them: pick the group, the
attribute and the look, then **Set in All 4**. Each change is the line you
could have typed, which the command line then shows, and one undo step.
Several hits selected have a page too, with their fades and Hold.

**Names** are the Library's (groups, fixtures, palettes, functions), matched
whole and ignoring case; the longest name that fits wins. A name with spaces
works as it is (`AT W ALL dimmer 100`). Put it in quotes if it would clash
with another name or holds a `,` or `+`.

**Values.** A palette's name, `none` / `off` / `clear`, a level (Dimmer) or a
`#rrggbb` colour (Colour). Other attributes take palette names only.

**Other words it takes:** `color`; `dim` and `level`; `pos`; `focus`,
`frost` and `iris` (all Focus / Frost / Iris); `strobe` (Shutter); `fx`
(effect); `fn` (function); `grouping`; `cue-only`; `cue new`; `pal`
(palette); and `layer` before a group.

### Words from another desk or a shell

These run as they are:

| Type | Does |
|---|---|
| `Towers at 50` · `Towers @50` | Dimmer 50. The number is a percent: `at 5` is 5% |
| `Towers full` · `Towers out` | Dimmer 100, dimmer 0. A dimmer palette named *Full* or *Out* is used if you have one |
| `Towers +10` · `Towers -10` | The level the Towers play in this cue, up or down by 10. The cue keeps the new level, not the step. Over several cues, each goes up from its own level |
| `fade 3/5` | In 3 seconds, out 5; on a look too: `Towers at 50 fade 3/5` |

With layers selected, `at 50`, `full` and `+10` need no name before them.

Others have our word for it, and **the line you meant is put in for you**:
Enter runs it, Esc brings back what you typed.

| You typed | You get |
|---|---|
| `time 3` | `fade 3` |
| `label Hero` | `rename Hero` |
| `rm`, `del`, `erase` | `delete` |
| `cp 1.0.2 1.0.9` | `copy 1.0.2 to 1.0.9` |
| `mv 1.0.2 1.0.5` | `move 1.0.2 after 1.0.5` |
| `goto 1.0.5`, `jump 1.0.5` · `goto Finale` | `cue 1.0.5` · `cd Finale` |
| `dir` | `ls` |

A group of yours with one of these names comes first. **GO, Back and Stop are
never typed**: they are buttons and keys, on the Run tab and in the footer.

### Pasting several lines

Paste lines from an e-mail or a text file, one command to a line. They wait
in the command line with a **↵** between them, and it says how many there are.
**Enter** runs them in order, as if you had typed each; empty lines are
skipped. One **Undo** takes them all back.

If one doesn't work, they stop there. The line says which one and why, and it
and the rest stay to be put right: Enter goes on from there. A line that
[asks first](#what-it-asks-first) stops them too, unless the next line is its
answer, `y` or `n`. The Build tab's command line takes one line at a time.

### What it asks first

A question waits for **y** or **n**; any other line leaves everything as it
was. `anyway` at the end of a line skips the question. It asks before:

- **A copy or a move that would replace something**
  ([Record and duplicate](#record-and-duplicate)).
- **In Operate, a delete or a change to what GO plays:** `delete`, `main`,
  `production … current`, `production none` and `palette … delete`. The tree
  asks the same when you use **⌫** or the menu. In Design none of them ask:
  Undo brings back what was deleted.
- **A song you delete**, in Design too: it takes all its cues with it. The
  tree asks the same. Undo brings it back.
- **In Operate, the first change to a cue**, whatever it is
  ([once until you leave Operate](#changing-a-cue-while-the-show-runs)).
- **A new name that is nearly one you have:** `song Thriler` when there is a
  *Thriller* asks before it makes a second song; so do `list` and
  `production`. In quotes it is taken as you typed it. *Set 1* and *Set 2*
  are two names, and don't ask.

### Try a change

Put **`try`** in front of a line to see what it does **without recording it**:
`try Towers colour Blue`, `try Steps effect Sinelon`, `try +10` on the layer
selected. The selected cue plays with the change, and the cue itself, the show
file and Undo stay as they are.

- **You can see that you're trying.** A strip over the command line has what
  you are trying, where it shows, and **Keep** and **Let Go**. The cue's page
  says **TRYING · NOT RECORDED** in place of **EDITING**.
- **It shows where a cue you edit shows:** on stage and in the rig views, or
  only in the rig views with **Screens only** or in Blind. If the show has the
  stage (Rehearsal, or after a GO), the strip says it is not on stage until you
  press **Play**.
- **Another `try` adds to it**, so you can build a look up in steps.
- **`keep`** (or **Keep**) records it, as if you had typed the lines without
  `try`. One Undo takes it back; a change to an effect's settings can take a
  second one.
- **Esc** with nothing typed, **Let Go**, `try off` or **Undo** puts the cue
  back. So does anything that moves on: another cue, a GO, STOP ALL, Operate, or
  a change you do record, and the command line says that it let go. Nothing of it stays on, and no palette is left over.

You can try what shows in a cue: looks, levels and effects, and `add`,
`remove`, `delete layer`, `untrack`, `update`, `include` and `function`. Times,
names and numbers change nothing you would see, so `try fade 3` says so. A hit
shows only when it is fired, so it can't be tried. It is for Design: in Operate
the stage belongs to the show. Curtains and lifts stay where the recorded cue
has them while you try.

### Clicks into a half-typed command

Type `skip ` and click a cue in the tree: the line reads `skip 1.0.3`. While
the line has text and the keyboard is in it, a click names a thing instead of
selecting it, so the cue you are editing stays selected and stays on stage.
With nothing typed, every click does what it always did.

| Click | In the line |
|---|---|
| A cue, a hit, a song, a cue list, a production | Its number or name |
| A layer, in the tree | The layer, else its groups, else its cue: whichever the command can take |
| A group, light, palette, function, reusable, target or blocking, in the Library | Its name. A palette after a group brings its own word: `Towers`, then a click on Blue, is `Towers colour Blue` |
| Another one straight after | Takes the first one's place |
| **⇧-click** another cue | `thru` it. An earlier cue starts the run instead |
| **⌘-click** another cue (Ctrl on Windows and Linux) | `, ` and that one too |

The line's ground is tinted while clicks go in it, and what can't go there
next is faint. Clicked all the same, it says what the command needs: *This
needs a cue. Esc stops.* **Enter** runs the line; **Esc**, or a click
anywhere but the tree and the Library, and clicks select again. A drag, a
double-click, a right-click and the arrows that open a row work as ever.

A board does it too: a strip's **SELECT** puts its layer, hit, light or group
in the line, and the X-Touch's jog steps the cue number
([Control surfaces](control-surfaces.md#select-and-the-jog-in-a-typed-command)).
The command bar in Build takes clicks on its palettes, effects, groups and
lights the same way. All of it is for Design: in Operate a click never waits
for a line.

### Help

**`help`** (or **`?`**) lists every word, grouped: navigate, build, looks,
tracking, record and copy, reuse (with detach and convert), palettes, hits
(busking), sub-cues, undo. **`help <word>`** (`help record`, `help
spread`) shows its syntax (optional parts in [ ], alternatives with |),
what it does, examples and related words. The help shows in a small pane
above the line, or among the answers in the open terminal: **Esc** closes the
pane, and a click on an example puts it in the line for you to run or change.
A word the line doesn't know, or an attribute
misspelt, says what you probably meant: *"Did you mean “record”?"*.

**The app's `help` is the reference:** it is made from the same table the
command line reads, so it is always right. The table above is a summary.

### The line as a terminal

**▴** at the end of the line opens it under the Library and the tree, ten lines
high: what you typed and what each line answered, newest at the bottom, and the
same line to type in under them. **▾** folds it to the single line again, with
what was said kept for the next time you open it.

- **More of it, or less.** Drag its top edge. A double click on the edge has it
  as high as **Settings ▸ Editing ▸ Command Line ▸ Terminal opens to** says.
  The panes over it keep what they need, so in a low window it is lower.
- **Where it is.** **⋯** on its title: **Under the Tree**, **Under the Page**
  (the tree has all of its height, and the page or the Workbench gives some) or
  **In Its Own Window**, for a second screen or beside the Rig Overview. Closing
  that window puts the line back in the tab.
- **The title** is the whole path. Click a part of it to go there. In its own
  window it says the cue's name too.
- **An earlier line.** Click it: it is in the line again, to run or change.
  Nothing runs by a click. **Esc** puts back what the line had before.
  **⌥↑** brings back the last one.
- **What went wrong** is red and starts with **✕**.
- **AI Assist** answers over the line, as before. When you move on, or press
  **Esc**, its answer goes among the others, under your question. **Close**
  beside it takes it away.
- **Copying from it.** Mark some of it and press **⌘C**. Anything typed there
  goes in the line.
- **Colours.** The theme's, or an old screen's: **Settings ▸ Editing ▸ Command
  Line ▸ Terminal colours** has **Green on black** and **Amber on black**. In
  Red Shift it stays red whatever is picked.

Place, height and whether it was open are kept on this computer. In Operate it
opens and scrolls as well, and leaves the keyboard to your hits' own keys.

### One keyboard for the tree and the line

You don't have to know which of the two you clicked last:

- **↑ ↓** always move the selection in the tree, from the line too, and with a
  command half typed. The words before the line follow. **PgUp PgDn** go
  further.
- **⇧↑ ⇧↓** are for where the keyboard is: in the tree they select several, in
  the line they bring back earlier commands, as **⌥↑ ⌥↓** do in both. To select
  several from the line, type them (`cue 1.0.4 thru 1.0.8`), or press **Esc**
  first.
- **Letters and numbers** always go in the line, from the tree and the Library
  too, even one that is a hit's key: while you build, a letter starts a command
  and an F key or a board fires the hit. In **Operate** they stay out of it, so
  a hit's own key (**Assign to Control…**) still fires it. A key set on a
  Virtual Console button works only while you are in the Virtual Console.
- **← →** open and close a row in the tree while nothing is typed in the line.
  With something typed they move the cursor in it. From the line **←** folds the
  cue you are on and stops there; in the tree it goes on up to the song.
- **Return in a field of the page** (a name, a time, a note) takes what you
  typed and gives the keyboard back to the tree, in Operate too. So after
  **+ Cue**, a name and Return, what you type next is a command.

A few keys do belong to one or the other, because they mean something else in
each: **Return** runs the line or renames the row, and **⌫** deletes a letter or
the cue. The part that has them is **outlined**, and a click, **Esc** or a letter
moves the outline. An empty line never deletes a cue.

**/** still goes to the Library's filter and **:** to the line. To jump to
something by its name, type `cd` and the start of it, then **Tab**; or search the
tree with **⌘F**.

### Tab completion

Press **Tab** and a list opens over the line with everything that can come
next, likeliest first. It stays with the line as you type, until you run it,
empty it or press **Esc**.

![Tab's list over the command line](../images/command-tab.png)

- **Only what fits is there.** After groups, the attributes; after `colour`,
  colours; after `include`, the cues; after `release` or `delete layer`,
  the layers this cue has. Each says what it is: a palette's
  colour, a cue's name and song, what a layer plays now.
- **Likeliest first:** the selected cue's own layers, the palettes you picked
  lately, those used in this cue list, then the rest by name. Cues start at
  the selected one.
- **Cues are there whatever is selected.** With no cue list selected they are
  the production's main list's, and the list says so (*Cues of “Act 1”.*). The
  line runs in that list too, so `copy cue 1.0.1 to 1.0.5` needs nothing
  selected first.
- **After `to` or `with`** come only the things that can go there, never the
  one you are copying, moving or swapping.
- **What is selected needs no name:** `copy to`, `copy times to`, `copy list
  to`, `copy song to`, `move after`. Tab offers `to` for it last, after the
  ones you can name.
- **After `copy … to`** come the cues, then the songs and cue lists it can go
  into.
- **Any part of a name finds it:** `wash` finds *Truss Wash*, `cue scream` the
  cues of that song. A letter wrong finds it too, when nothing else fits.
- **Under the choices** it says what you can type that no list has (a level, a
  gel, seconds), and how the command goes on: optional parts in [ ],
  alternatives with |.

| Key | In the list |
|---|---|
| **Tab** | Completes the word as far as it is sure. Pressed again, puts the next choice in the line |
| **⇧Tab** | The one before |
| **↑ ↓** | Move through the choices. **Tab** then takes the one marked and goes on to the next word |
| Click | Takes that one |
| **Space** | Goes on to the next word |
| **Enter** | Runs the line as it stands |
| **Esc** | Closes the list and puts back what you typed |

- **When only one fits,** Tab puts it in whole and the list shows what comes
  after it. So `tow` Tab `col` Tab `bl` Tab types *Towers colour Blue*.
- **The line is what runs.** Nothing in the list happens by itself: a choice
  goes in the line, and Enter runs the line.
- **In the middle of a line** Tab completes the word the cursor is in and
  leaves the rest alone.
- **A line may start with an attribute** (`colour`, `dimmer`) while layers are
  selected, and Tab knows it.
- **Quotes.** A name you begin with a quote is closed for you. A name with a
  `,` or `+` in it is put in quotes.
- With the list closed, **↑ ↓** move the tree's selection again.

Every word the line knows completes this way, in Build's command bar too.

### Editing the line

**⌥↑ ⌥↓**, or **⇧↑ ⇧↓** with the keyboard in the line, bring back the commands
you ran, and what you were typing comes back too: go **⌥↑** with a line half
typed, and **⌥↓** past the last one has it again. The last 300 are kept on this computer when the app quits, for this line
and for Build's.

On top of the keys any text field has, there are a terminal's. Turn them on in
**Settings ▸ Editing ▸ Command Line**, one, the other or both at once. They are
the same for this line and Build's:

- **Emacs keys**: on from the start on a Mac. Off on Windows and Linux, because
  Ctrl+A and Ctrl+W have other jobs there.
- **vi keys**: for hands that know them. You start each line typing; **Esc**
  makes letters into commands.

Ctrl here is the Ctrl key on a Mac too, not ⌘.

| Emacs keys | |
|---|---|
| **Ctrl+A** / **Ctrl+E** | To the start / the end of the line |
| **Ctrl+B** / **Ctrl+F** | Back / on one character |
| **Ctrl+U** | Clear the line |
| **Ctrl+K** | Cut to the end |
| **Ctrl+W** | Cut the word before the cursor (`1.0.5` is one word) |
| **Ctrl+Y** | Put back what was cut. Several cuts in a row come back together |
| **Ctrl+H** / **Ctrl+D** | Delete the character before / after the cursor |
| **Ctrl+T** | Swap the two characters around the cursor |
| **Ctrl+P** / **Ctrl+N** | Earlier / later commands; up and down in Tab's list while it is open |
| **Ctrl+L** | Empty what the line shows, as `clear` does; what you are typing stays |
| **Ctrl+R** | Find an earlier command with what you typed in it. Again: the one before |

On a Mac, Ctrl+C clears the line too. On Windows and Linux Ctrl+C, V, X and Z
stay copy, paste, cut and undo. Cut words don't go to the clipboard, so what you
copied is still there to paste.

| vi, after Esc | |
|---|---|
| `h` `l` `w` `b` `e` `W` `B` `E` `0` `^` `$` | Move. A number first repeats: `3w` |
| `f` `t` `F` `T` and a character, `;` `,` | To that character, and again |
| `i` `a` `I` `A` | Type here, after, at the start, at the end |
| `d` `c` `y` and a move | Cut, change, copy: `dw`, `cW`, `y$`. `dd`, `cc`, `yy`: the whole line |
| `diw` `ci"` | The word the cursor is in; what is between the quotes |
| `x` `X` `s` `S` `C` `D` `r` `~` | As in vi |
| `p` `P` | Put back what was cut, after / before |
| `u` `.` | Undo; the last change again |
| `k` `j` | Earlier / later commands |

- **vi: normal** or **vi: insert** beside the line says where you are, and a
  block marks the cursor in normal mode.
- **Esc** with Tab's list open closes the list, keeps the line as it reads and
  goes to normal mode. **Tab** in normal mode completes the word you are on.
- **Esc** again, in normal mode, does what it does without vi: closes the
  help, then back to the tree. Where the screen offers Esc for something (*Did
  you mean …?*, a copy waiting for y or n), it does that first.

In the command line, **⌘Z** undoes your typing. With nothing typed it undoes
the last change to the tree or a palette, so you can take back what a command
just did without leaving the line; the message says what went. **⇧⌘Z** puts
it back. `undo` and `redo` typed do the same.

## Undo

- **Every change in the tab is one step** of **Undo** (⌘Z) / **Redo** (⇧⌘Z),
  or the header buttons, whose tooltips name the step. One undo gives back
  exactly what was there before. That includes every drop, however much is
  dropped at once (several groups, an ⌥-drop, several functions, a colour
  and a dimmer together), every ⋯ choice, every command, Record, Split,
  Merge, a Delete of several rows, **Make reusable** (a value, a layer or
  a cue), **Unlink Here**, a reusable renamed or deleted, **Detach to plain
  scene**, **Detach to Plain Chaser**, **Convert to Tracking** and an
  import. Up to 200 steps.
- **You keep your place.** Undo a copy or a new cue, and the cue you had
  selected before it is selected again; undo a new layer, and its cue is. A
  cue deleted with **⌫** comes back selected.
- Undo puts the tree back and rebuilds the scenes, collections and chaser
  from it, including the chaser's playback settings and any one-off values.
  Undoing a Detach removes the plain scene it made; Redo brings it back as
  it was. Undoing a Detach to plain chaser gives the list back on the same
  chaser and collections (locked again); Redo hands them over again.
- **Palettes are on the same history.** A palette made, renamed,
  duplicated, filed or deleted — in the Library, typed, or in the
  Build tab's palette list — is a step too, and Undo takes back
  whichever came last: a tree change or a palette change. Undoing a
  palette's delete brings it back with its id, and every cue, layer, look,
  reusable, scene and effect slot the delete cleared has it back in its
  place — one step, the show exactly as it was.
- **A value changed in the Look Editor** (a colour dragged, a level
  moved) is a step too: a drag is one step, with the rename when the
  name follows the value.
- **What undo doesn't cover:**
  - a palette a command made (`dimmer 30` with none at 30%): undo takes the
    value off the cue, and the palette stays, as an ordinary palette;
  - a VC page made by **Make VC Page** (delete the frame on the console).
- **Cues edited on the web were rebuilt.** A show whose cues, layers or
  palette values were changed in the web editor carries a mark saying so.
  Opening it, the app makes each cue's scenes, collections and chaser again
  from the tree as it now reads, so every cue plays what the web edit says,
  and the notice bar says **Cues edited on the web were rebuilt**. The show
  is then unsaved: **Save** keeps the rebuilt cues and drops the mark. The
  rebuild is not a step: there is nothing before it to undo to. A show
  without the mark opens exactly as it was saved. Importing from such a
  show, or checking it with Show Review from the command line, rebuilds it
  the same way first. If the file is damaged (cut short), nothing is
  rebuilt: the notice says **Cues edited on the web were not rebuilt**, the
  cues play as the app last saved them, and the mark stays, so opening a
  complete copy rebuilds them.
- **The Build tab is on the same history.** ⌘Z / ⇧⌘Z there take
  back whatever was done last: an edit in the Workbench, a
  Bundle stamp, or a step of this one history (a tree change or a palette
  operation, from either tab). The **Edit** menu's Undo / Redo name the
  step the tab you are in would take back.

## The Library

The panel on the left (⌘F in it, or **/** in the tree, jumps to its filter). One filter box at its top narrows every section. It
finds a group at any depth, or a folder by its name, and clearing it closes
again what it opened.

**⊞** beside the filter opens every row and **⊟** closes them all; a heading
you close stays closed. Every tree in the app has the same two buttons. Over
the Show Tree itself, ⊟ folds to the songs and leaves what is selected in
sight.

- **Recent**: the last ten groups, palettes and functions you used in this
  session, one-off values included.
- **In this song: 1 — Entrance**: the same, for the song (section) the
  selected cue is in, above the cue list's, so a song's own vocabulary is at
  hand. It follows the selection to another song; it isn't there when a
  list or production is selected, or the show has no song sections
  ([Songs and sections](#songs-and-sections)).
- **In this cue list**: what the selected list already uses, most used
  first, for example *"Towers ×6"*. It shows while a list or one of its cues
  is selected.

  The rows of these three stay where they are while you drag from the
  Library, whatever the count beside them says, until you pick another cue.
- **Pinned**: right-click anything → **Pin** (★). This is kept on this
  computer.
- **All**:
  - **Targets**: the stage's points, areas and lines ([Line aims](#line-aims));
  - **Blocking**, with the feature on: **Default** and each saved set ([Blocking](#blocking)).
    Drag one onto a cue, or onto the selected cues;
  - **Reusable**: the [reusable layers and cues](#reusable-layers-and-cues),
    each with how many use it (hover: *Used by*);
  - **Stage Groups**: the plot's groups with lights in them ([Stage Groups in a
    cue](#stage-groups-in-a-cue)). Not there when none has any;
  - **Fixture Groups**, in the Fixture Manager's folders. Right-click one (or
    several) for the same menu a fixture group has everywhere ([one menu
    per kind](fixture-manager.md#right-click-menus)): **Fixture
    Group “SL” ▸** (Edit Head Layout…, Move to Folder ▸ and the rest of what
    changes the group), **Its 12 Fixtures ▸**, **Use in Cue ▸**, **Locate**,
    **Output Rules…** (sets [output
    rules](fixture-manager.md#output-rules) on every member), **Park Here**,
    **Select ▸**, **Rename…** and **Delete Fixture Group…**. A Stage Group or
    a fixture has the same menu, with its own first item;
  - **Palettes**, by type with your folders under each, or folders first
    ([Palettes in the Library](#palettes-in-the-library));
  - **Functions** (played as they are): not chasers, and not what the tree
    made. Right-click a scene → **Adopt as a Hit** ([Hits](#hits-busking)).

Select several items (⌘- or ⇧-click) to drag them together or use **+
Layer**.

### Hiding the Library

**‹** at the top left of the Library folds it to a thin strip, and the tree
and the page take its room. **›** on the strip brings it back as wide as it
was. **⇧⌘L** does both, from the tree, the page or the command line
(Ctrl+Shift+L on Windows and Linux). It stays as you leave it on this
computer.

What needs the Library opens it: **/** in the tree, a group clicked on a
layer's page, **+ Layer** with nothing selected, a palette's name to type.
**Esc** from the Library then folds it again. Folding it lets go of what was
selected in it.

In [Build](build.md#the-library-and-the-command-bar) the Library is under the
lists: there it folds down to a line, and Build remembers its own.

### Palettes in the Library

The everyday palette work happens here, without going to Build. Every
operation is one undo step on the tab's [Undo](#undo).

- **+ Palette** (beside the filter, or right-click a palette folder →
  **New Palette ▸**): pick the type — Colour, Dimmer, Pan/Tilt, Aim, Beam,
  Gobo, Zoom, Shutter, Effect. It is made in the folder selected in
  the Library (else where the show keeps that type), selected, and opened
  in the Look Editor under the page.
- **Rename**: **F2** on a palette (or right-click → Rename) renames it in
  place; Return keeps, Esc leaves it.
- **Folders hold any type.** A folder per song, *01-Everybody Scream*, can
  hold its colours, levels, positions and effects together. Right-click →
  **New Folder…**; **F2** (or **Rename Folder**) renames a folder;
  right-click → **Delete Folder**
  moves what is in it up a level (nothing is deleted). Every type follows a
  folder renamed or deleted.
- **Move** palettes by dragging them onto a folder (the **Palettes**
  heading itself is *no folder*), or right-click → **Move to Folder ▸**.
- **+ Palette ▸ Effect** opens the **effect designer** on the bench
  (pick it, watch it on the lights, **Save in This Show…** names it);
  every other type makes a palette to set in the Look Editor.
- **Edit Palette** (the Look Editor) — on an effect palette, **Edit
  Effect** (the designer) —, **Duplicate**, **Used By** (every cue and
  look by number and layer, scenes, effect slots, and the VC buttons that
  fire them; click a cue or look to go there).
- **Delete** (⌫, or right-click → **Delete Palette…**) asks first and names everything
  that uses it — and everything that uses it lets go of it: every cue,
  layer and look (a look with nothing else left is cleared, not set to
  None), reusable layers and cues, scenes and effect slots. Nothing is left
  showing *(missing)*. One Undo brings the palette back with every use, each
  in its place.
- **Two views.** Right-click the Palettes heading → **Group by Type**:
  ticked (the default), Colour, Dimmer… each with your folders under it;
  unticked, your folders first with every type inside, and the palettes in
  no folder below. It is remembered.
- **One folder model** with the Build tab's palette list: the same
  folders, the same palettes in them, whichever tab files them.
- **Older shows** kept a folder per type (*Color › 01-Song*, *Dimmer ›
  01-Song*). Opening one makes those one folder, *01-Song*. Only what is
  really that old layout changes: a folder you made that happens to be
  called like a type (*Color* holding levels) or *Colour* stays as it is.
  Saved, every path says it is the new kind, and is never changed again.
- **Still in Build** (a tab of the Everything view): Bundles, and
  capturing a scene into palettes from there. Effects are **not**: the
  designer, the browser, presets, WLED and `.qxfx` import and export are
  here too, in the docked Workbench
  ([The effect designer](effects.md#the-effect-designer)).

## Editing the tree

Click a row to select it. **⌘-click** adds or removes a row, **⇧-click**
takes the rows between. The page on the right, the Design preview and
everything that acts on one row follow the row clicked last; several layers
selected are edited together on the page ([Editing several
layers](#editing-several-layers)), and Merge and Delete take them all.

Right-click in the tree: what the tree makes on top, then the clicked
node's own menu, the same as wherever else it appears ([right-click
menus](fixture-manager.md#right-click-menus)):

- on top: **+ Cue List…**, **+ Hit** (**+ Hit for This Cue** on a cue,
  **+ Hit for This List** on a list: [where it fires](#hits-busking)),
  **+ Cue**, **+ Sub-cue**, **+ Layer** on a cue or layer (on what is
  selected in the Library) (and **+ Production…** on a production or on
  empty space, with **+ Hit for Everywhere**); on a layer, **Merge Layers**
  and, with several selected, **N Selected Layers ▸**; on a layer,
  **Release After This Cue**, and on a grey (carried-in) row also
  **Untrack From This Cue** and **Go to 1.1.1 Setup** (the cue that set it), then
  **Bring Into This Cue** and **Start Here Instead**;
- **several selected:** the menu offers only what acts on all of them, and
  says how many: **Copy 2 Layers**, **Duplicate 3 Cues**, **Move 2 Cues
  Down** (they move as a block), **Delete 3 Cues**. Items that work on one
  thing (Rename, Record as New Cue, Make Reusable, Focus This Cue…) appear
  when one is selected;
- a cue: **Open in Workbench** | **Assign to Control…** (a MIDI or OSC control or a key
  fires it: [the window](control-surfaces.md#assign-to-control) lists
  who has each control, and a press there fires nothing), **Skip
  & Mode ▸** (**Skip Cue**, **Don't Move in Black into This Cue**,
  **Mode ▸**, and **Blocking ▸** with [Blocking](#blocking) on), **Colour ▸**, **Record as New
  Cue**, **Copy to a Hit** (what it puts on stage, as a new hit),
  **Renumber This Level…** (on a list that follows timecode, in
  **Renumber or Ripple Timecode ▸**; [Reordering and
  numbering](#reordering-and-numbering)) | **Make Sub-cue(s) of …** /
  **Make Main Cue(s)** (⌘] / ⌘[), **Make Cue Reusable…** (or, on a use, **Unlink Here**),
  **Move Up or Down ▸** (⌘↑ / ⌘↓) | **Copy**, **Paste After This Cue** /
  **Paste into This Cue**, **Duplicate** | **Delete Cue**. Its base cue,
  mode and includes are on its page;
- a hit: the same, with **Make VC Page** and **Move to Folder ▸**; Hits or
  a hit folder: **New Folder…** on top, **Make VC Page**, **Rename
  Folder**, **Delete Folder**;
- a layer (the same on its row in the Workbench): **Open “…”…** (a
  function played as it is), **Open in Workbench** | **Capture into
  Palettes…**, **Why is this on?**,
  **Design Effect…**, **Focus This Cue…**, **Split Layer (One per Group)**,
  **Add Child Layer ▸**, **Remove from Layer ▸** (never its last group),
  **Detach to Plain Scene** | **Make Reusable…** (or **Unlink Here**) |
  **Cut**, **Copy**, **Paste After This Layer** (a cut: **Move Here, After
  This Layer**), **Duplicate**, **Rename…** | **Delete Layer**;
- a cue list: **Assign to Control…**, **Convert to Tracking…**, **Colour ▸**,
  **Move in Black ▸**, **Make Main List**, **Play on GO**, **Detach to
  Plain Chaser…**, **Restore Original…** | **Copy**, **Paste**,
  **Duplicate**, **Rename…** | **Delete Cue List…**;
- a song: **Renumber Song…** | **Copy**, **Paste**, **Duplicate** |
  **Delete Song…**;
- a production: **Make Current Production** | **Copy**, **Paste**,
  **Duplicate**, **Rename…** | **Delete Production…**;
- a reusable cue (in the Library): **Use in the Selected Cue**, **Used By
  ▸** | **Copy**, **Paste**, **Duplicate**, **Rename…** | **Delete…**.

A look row (its **⋯**, or a right-click on it in the Workbench) puts its own
**Set to ▸**, **None (off here)** and **Clear (inherit)** on top, and the
menu of the palette set there under them: **Edit Palette**, **Used By ▸**,
**Move to Folder ▸**, **Save as Bundle…**, **Duplicate**, **Rename…**,
**Delete Palette…** — the same as in the Library and Build. Just above
**Delete Palette…**, **Delete Colour from This Layer** (or Dimmer, Position,
Dimmer Effect…) takes it off this layer only.

### New here

**⌘N** makes the next thing for where you are. The **Edit** menu says what
that is before you press it, for example *New Cue After 0.0.3 (⌘N)*.

| Selected | ⌘N makes |
|---|---|
| Nothing, and no production yet | A production, **Show** |
| Nothing, or a production | A cue list in it (the current production when nothing is selected) |
| A cue list | A cue at its end |
| A new song | Its first cue: the empty one it came with |
| A cue, or a layer in it | The next cue after it, numbered as **+ Cue** numbers it: after 0.0.3 comes 0.0.4, or a point cue between when 0.0.4 is taken |
| A sub-cue | The next main cue after its cue, as **+ Cue** does (**+ Sub-cue** makes another sub-cue) |
| A hit, or Hits | The next hit |

The new row is selected with its name open to type, as **F2** opens it.
**Return** keeps the name, **Esc** keeps the default. **⌘N** while the name
is open keeps it and makes the next one: ⌘N, a name, ⌘N, a name. The key
works wherever in the tab you are, the Library and the cue's page too; a
layer is **+ Layer**, or **Return** in the Library. Making it is one undo
step and the name is another.

With the [Workbench docked](#working-on-a-cue-in-the-workbench) and the
focus in it, a cue there follows the same rules. A collection or chaser you
opened there with **▣ Open** gets the Workbench's own ⌘N, as in
[Build](build.md#new-here).

**Moving cues.** Drag cues up or down in their list: before a row (its upper
half) or after it (its lower half). Each dropped cue is renumbered for its
new place, and several move as a block ([Reordering and
numbering](#reordering-and-numbering)). With **⌥** held, the drop makes the
other cue include it instead (one cue at a time).

**When a drop does nothing, the hint says why.** Over a spot that can't
take what you drag, the hint at the top right says why instead of going
blank: *"✕ Towers is already in layer Towers (⇧: a child layer on part of
it)"*, *"✕ A function goes on the cue, not on a layer: drop it on the cue's
row"*, *"✕ Layer Haze plays a function as it is: looks and groups go on a
look layer or on the cue"*. If you let go anyway, the reason stays up. The
same goes for the cue page, the layer page and the Workbench's rows.

**Deleting.** **Delete** (or Backspace) in the tree deletes the selected cue
or layer at once. With several cues and layers selected, they all go, in one
undo step. A cue list or production asks first, and is deleted only on its
own: with one in a multi-selection, Delete says so and does nothing. Undo
brings any of them back.

**Detach to Plain Scene** turns a layer into an ordinary, visible scene
named after the cue and layer. The layer then plays that scene as it is, and
the tree no longer edits its looks. The scene has its own copy of each
one-off value it plays, a value tracked in from an earlier cue too, so
editing it leaves the rest of the tree alone. It is one undo step.

## Reusable layers and cues

A **reusable layer** is a layer you use in many cues: a "BackStage" wash,
the house "Works". A **reusable cue** is a whole state you put in many
lists: a "Walk-in", a "Blackout". Palettes stay the reusable *values*;
reusables are reusable *arrangements*.

- **Make reusable.** Right-click a layer (or a cue) in the tree → **Make
  reusable…**, or the page's *Reuse* line, or type `reusable "Back Wash"`.
  Give it a name. It goes into the Library under **All → Reusable**, and
  the layer (cue) is its first use. A child layer can't be made reusable
  (make its parent), nor a layer of a reusable cue's use (the cue is).
- **Use it.** Drag it from the Library onto a cue (or select it and press
  **Return**, or `use Back Wash`):
  - a reusable **layer** becomes a layer of that cue;
  - a reusable **cue** becomes a new cue right after it, numbered as + Cue
    numbers, with the timing it was made with.
  The drop hint says which before you let go.
- **Live-linked.** Every use is the same: change one — a look, an
  effect's fade in or out, a group added, its name, a cue's mode, a layer
  added to a reusable cue — and
  every use changes, in one undo step. The tree marks each use **⟲** with
  how many there are; the page says *"Reusable layer Back Wash — used in 3
  place(s), all change together"*.
  In a show saved before an effect's fades were shared, the uses can have
  fades of their own: each keeps them, as saved, until Show Review's
  **CUE-18** Fix makes them one.
- **What stays each use's own.** A layer's **Release**, its parent and
  what it carries on from. A cue's **number**, **note**, **fades and hold**
  and **includes**.
- **Tracking.** A use is an ordinary layer on its groups: it tracks into
  the next cues as any layer does, and a tracked value set with *Update cue
  X* sets it in the use it came from — that is, in all of them.
- **Unlink Here** (the page's link, right-click, or `unlink`) makes this use
  a plain copy of its own, as it is now. The other uses stay linked. No
  badge stays on it; its tooltip says *"Unlinked from Back Wash"*. A
  reusable deleted while used leaves the same on each use.
- **Used by.** Right-click it in the Library → **Used By** lists every use
  by list and cue (click one to go there), the reusable cues it is part of,
  and any VC button that plays one of its uses' cues or layers. The page's
  **Used by…** link does the same.
- **Rename** it in the Library (right-click → Rename…) or by renaming any
  use: every use takes the name.
- **Delete** it in the Library: while it is used, it asks first, and each
  use stays as it is, unlinked.
- **Split** and **Merge** are refused on a use (every use would change):
  unlink it first.

## Convert to tracking

An imported list tracks only what its steps repeated
([what repeats is set once](#what-repeats-is-set-once-and-tracks)); the
rest of its cues are Block, repeating what stays on or including the cue
before. **Convert to Tracking…** (the list's page,
right-click the list, or `convert`) makes it a Tracking list that plays
**exactly** as it did, cue by cue:

- each cue **tracks** from the cue before wherever it then plays the same;
  an **include of the cue before** is taken out (tracking brings it);
- a layer the cue before passes on but this cue doesn't light is
  **released** there, so it doesn't track in;
- a value a layer only **repeats** (the same as what tracks in) is taken
  out, and a layer left with nothing of its own goes too;
- a cue that can't track without changing (it plays something else, a base
  cue would bring a value back) **stays Block**;
- a cue whose changes the next cue undoes (*0.0.6 STOMP* adds FlashWashes,
  *0.0.7* goes back to 0.0.5) is made **Cue-only** where that takes
  repetition out: the next cue starts from what it started from, so no
  Release is needed and what would only repeat goes;
- a cue that **mixes** (an import, *mix* under Flags) is put on the tree's one rule
  ([Who wins](#who-wins)) where every channel plays the same; where it
  wouldn't, the plan says so (*"1 Red-Base: stays Mix — the one rule would
  change 1056 channel(s) on 22 fixture(s)"*) and it keeps mixing.

Before anything changes it shows the plan, one line per change (*"0.0.5
WHO ARE WE: tracks from 0.0.4 SHOUT (its include of 0.0.4 SHOUT taken
out)"*), and asks. It is one undo step. Each change is kept only if every
cue still puts the same looks on the same fixtures; on DanceHysteria's
Full Show, 0 channels differ in any cue before and after. Typed: `convert`
shows the plan in the help pane, `convert apply` does it.

It leaves alone what it can't prove plays the same: cue looks, a mixing cue
the rule would change, and reusable uses. A list that tracks already says
*Nothing to convert*.

## Tidy Repeats

**Tidy Repeats…** on a tracking cue list's page takes out every value a
cue sets to exactly what tracks in (*= tracked*,
[above](#values-set-again-to-what-tracks-in)), so a later change to the cue that
sets it reaches every cue after it again. Its tooltip says how many there
are; it is greyed when there are none.

- Before anything changes it shows the plan, one line per layer (*"2.0.2
  Ahhs: Steps Colour, Dimmer — tracks in, taken out"*), and asks. One undo
  step.
- **Nothing plays differently.** Each value goes only where every cue still
  puts the same looks on the same fixtures, checked as Convert to tracking
  checks; one that would change something is kept, and the plan says so.
- A layer left with nothing of its own goes too, unless it has a name, a
  Release or a child layer.
- It changes nothing else: no cue's mode, include or Release. A **Block**
  cue starts from nothing, so its values are never repeats; nor is a value
  the cue's own look would replace.

A Non-tracking list has nothing to tidy: **Convert to Tracking…** takes out
what repeats as it converts.

## Detach to plain chaser

**Detach to Plain Chaser…** (the list's page, right-click the list, or
`detach list`) hands a cue list back as an ordinary chaser:

- the list's **chaser** and its cues' **collections** become your own
  functions, unlocked and shown in Build ▸ Scenes where they are
  (`Productions/<production>/…`), to edit as any chaser;
- the **scenes** only this list plays go with them; a scene another list
  still plays is **copied**, and the chaser plays the copy, so it is all
  its own from the start (the tree keeps its scene for the other list);
- one-off values those scenes play become ordinary palettes; one the
  rest of the tree still plays (a reusable layer's, say) is copied first,
  so editing the chaser's leaves the other lists as they are;
- the list **leaves the tree**. VC widgets and show control that play the
  chaser keep playing it, unchanged.

It asks first, and is one undo step: undo puts the list back on the same
chaser and collections.

## Hits (busking)

A **hit** is a state you fire by hand from a Virtual Console button — a
stab, a blackout, a crowd wash — rather than a cue in a list. (Older shows
called them looks; they open as they were.)

- **Where it lives is when it fires.** A hit lives somewhere in the tree,
  and is **armed** — its buttons fire it — while that place is live:

  | It lives | Shown | Armed |
  |---|---|---|
  | under a **cue** (or sub-cue) | straight under the cue, after its layers and sub-cues, by its number (**1.1.2.H1**) | while that cue is live |
  | in a **song** (a section of a list) | a **Hits** row under the song's header | while the list's live cue is one of the song's cues -- never while the song is left out tonight |
  | under a **cue list** | straight under the list, after its cues, by its name | while the list runs; with nothing of its production running, while it is the current production's main list |
  | in a **production** | the production's **Hits** section, in its folders | while the production is current (or none is) |
  | at the **top** | **Hits** marked *everywhere*, at the bottom of the tree | always |

  In a show with several productions, a production's hits now fire only
  while it is current: drag one to the top to fire it any time.
  Outside its place a hit is disarmed: a button with only that hit is
  dimmed, crossed out, and does nothing. A hit a button, a phone or a
  Companion key is holding when its place ends — GO moves on, the list
  stops, another production is made current — lets go over its
  **Fade out**; so does one that moves a curtain or switches a relay.
- **A cue's hits have numbers.** The first hit of cue 1.1.2 is
  **1.1.2.H1**, the next **1.1.2.H2**: say it on headset, write it on a cue
  sheet, type it. The **H** says it is a hit, so it is never mistaken for
  sub-cue 1.1.2.S1. Where the cue is plain it is just **H1**: the Run tab's
  buttons (*H1 Ahhh*), Sub GO, the pad, the phone page and the printed cue
  sheet. **A number stays with its hit**: delete H1 and H2 is still H2; drag
  them into another order and each keeps its own; a new hit takes the
  number after the highest. Renumber the cue and its hits go with it
  (1.1.5.H1). A hit moved or copied to another cue takes the next number
  there. To close the gaps, right-click a hit ▸ **Renumber Hits**: H1, H2,
  H3 in the order they are in; one hit's own, type `renumber 1.1.2.H3 to
  H1`. A hit that is not a cue's (a list's, the production's, everywhere's)
  has no number and goes by its name. The numbers are saved with the show.
  An older show gets them when it opens, in tree order; 0.6 plays the hits
  as before but drops the numbers when it saves, so they count from the top
  again afterwards.
- **Make one.** **+ Hit** makes it where you are: right-click a cue →
  **+ Hit for This Cue**, a cue list → **+ Hit for This List**, a
  production or its Hits section → **+ Hit**, a hit → **+ Hit** (another
  for the same place), empty space under the tree → **+ Hit for
  everywhere**. The header's **+ Hit** (with a hit or a Hits section
  selected), ⌘N and `hit "Stab"` (the production's Hits) work too. The
  first hit of a production makes its Hits section. Name it on its page.
- **Move it** to change when it fires: drag it onto a cue, a cue
  list, a production, a **Hits** section or another place's hit;
  **⌥** copies it there instead. A hit a file has at a song is kept as it came and never fires
  (song places come in a later build). Dragged onto a folder of the production's Hits section,
  it is filed there and is the production's again (only those hits have
  folders). One undo step each. A hit can move to another production's
  cue or list; it goes into that production's Hits section. Delete a cue
  or a list and its hits move up to the production's **Hits** (undo puts
  them back).
- **Build it as a cue.** A hit has the same layers, attribute rows,
  child layers, group sets, effects, line aims and reusable layers as a cue,
  and the same drops, pickers and commands (`Towers colour Red dimmer
  Full`). Its page has no cue number, mode, includes, hold or *Next cue
  receives*, and its layers no Release: **a hit never tracks** — it plays
  only what it has.
- **Fade in / Hold / Fade out.** A hit ends by itself: that is what makes
  it a hit and not a sub-cue. Fired, it comes up over its **Fade in**, stays
  for its **Hold**, and goes over its **Fade out** (all in seconds on the
  hit's page; 0, the default, for each). **Hold is the least time it is up:**
  let go of the key early and the hit still waits it out, then fades; keep
  the key held past it and the hit stays up until you let go, then fades.
  With 0 a tap still shows for a fifth of a second. A Hold never delays a GO
  or another hit. This is the same from a console key (Start only, Toggle or
  Momentary), the **HITS** buttons, **Replay**, Sub GO and a Flash button. A
  Toggle pressed again while the hit is up ends it early. A hit that reaches
  a hazard, a laser, fog, machinery or a switch keeps its own rules: letting
  go stops it at once, and nothing times it. All three are saved with the
  show and undo like any edit; the fades come along when a cue is pasted
  into Hits. A hit played as a step of something else (a chaser, a timeline)
  takes that step's times instead. For something to stay on until you say
  so, make a [sub-cue](#sub-cues). A hit uses only its own times: its cue's
  fades never slow it.
- **A hit needs an intensity.** With a colour and no Dimmer look or effect, a
  hit colours the lights the cue has up. A light the cue has out stays dark,
  one with no dimmer of its own (an RGB bar) too.
- **It has a button already.** H1 to H4 are on RT + A, B, X and Y of the game
  controller and on the X-Touch's MARKER, NUDGE, CYCLE and DROP; the MaizeDMX,
  the PMJ and the nanoKONTROL2 have more. They stay put: see [Hit
  buttons](show-control.md#hit-buttons).
- **Its key works for the cue you see.** In Design a hit's key is on while
  its cue is, picked in the Show Tree, in the Run tab or from a board.
- **A one-shot in a hit.** A hit with a Once or N times effect (a 5.5 s
  Breathe) lets go by itself when every such effect has finished, in
  Design and Operate, and the cue is back: the next press plays it again,
  from a button, a console key (Start only, Toggle or Momentary) or the
  pad. A press on a Toggle while it is still playing turns it off (see
  [Effects](effects.md)). With a longer **Hold**, it stays for that. A wave
  that loops (a Breathe on Loop) plays one cycle at least; held, it goes on.
- **Play it in Design.** The cue's page has a **HITS** row, a button for each
  of its hits (*1.1.2.H1 Ahhh*). Hold one and the hit plays over the cue you
  are viewing, as a preview: machinery and hazards stay as they are. After a
  GO it fires for real. The button and the hit's row are lit while it is on,
  and an effect that runs once plays to its end on a click. Each hit's own
  [button](show-control.md#hit-buttons) on the X-Touch, the MaizeDMX, the
  nanoKONTROL2 or the game controller does the same.
- **Fire it from the Run tab.** Under GO, the Run tab shows a button for
  each hit **armed right now**, the narrowest place first: the live
  cue's hits, then the list's, the production's, and hits for
  *everywhere* last. A button is captioned with the hit's name (a cue's with its number, *H1 Ahhh*) and coloured by
  its first colour, as **Make VC Page** does. It fires the hit exactly as
  a VC button does: a **Toggle** fires it (an *on* hit has a
  bold outline and the button ends it early), a **Flash** (when a VC button holds the
  hit as Flash) stays up while pressed; the hit's **Fade in**, **Hold** and
  **Fade out** apply. Like every surface, the buttons work in **Operate**
  only; in Design they are dimmed. With the Teaching show on, a press is
  written to *What just happened*, as a VC button's is. The strip wraps
  (two rows, then it scrolls) and never takes the keyboard from GO.
- **Sub GO fires a cue's hits.** On a cue with **no sub-cues**, Sub GO
  (the Run tab's, the X-Touch's or P1-M's **F1**, any control given Sub
  GO) fires the hits made with **+ Hit for This Cue**, while that cue is
  live: one hit, each Sub GO plays it as its own trigger would (a
  **Toggle** fires it, again ends it early; a **Flash** -- a VC button holds it as
  Flash, or its control is held as Flash -- plays while Sub GO is held,
  from a board's Sub GO key or the Run tab's button; from ⌥⌘↩, the pad,
  a VC cue list, the phone page or OSC, which never say they are let go,
  a Flash hit plays as a Toggle instead);
  several, each Sub GO fires the next in tree order and wraps, the footer
  saying *Sub GO: hit H1 Ooh (1 of 2)*. Only that cue's own hits count, not
  the list's, the production's or those for everywhere. A cue with
  sub-cues steps them as always; a cue with neither says *Sub GO: cue
  1.1.2 has no sub-cues and no hits on Sub GO*. Like every hit, it fires in
  **Operate** only; GO to another cue lets go of what Sub GO left on, and
  the emergency stop stops it. The cue's page says what Sub GO does there
  (*Sub GO: fires hit H1 Vocal*, *Sub GO: fires H1 Ooh, H2 Aah in turn*, *…its
  sub-cues*), the hit's page *Sub GO fires this while cue 1.1.2 is live*.
- **Choose which hits Sub GO takes.** On that cue's page, under the
  **Sub GO** line, each of the cue's hits has a tick: Sub GO fires only
  the ticked ones, in the order shown, and skips the rest (they still fire
  from their own buttons and controls). A new hit is ticked, so a cue's
  hits all take turns until you untick one. Each tick is an edit **Undo**
  takes back, and it is saved with the show. With none ticked the line
  reads *Sub GO: no hits chosen, it does nothing here*, and a Sub GO there
  says *Sub GO: cue 1.1.2 has no hits chosen for Sub GO*. An unticked
  hit's own page says *Sub GO skips this on cue 1.1.2*.
- **Give it a control from its page.** A hit's page has **Assign to
  Control…** (it reads **Trigger:** and the control once it has one): the same Learn window
  as the right-click's, for this hit at its own place.
- **Folders.** **New Folder…** on Hits or a folder; drag hits onto a
  folder (or onto *Hits* for none), or **Move to Folder**. **F2** renames
  a folder; **Delete** moves what is in it up.
- **Fire it from VC.** In a VC button's properties, **Attach a function**
  opens the picker with a **Hits** section: each production's hits, by
  folder. Or drag a hit from the tree onto a VC button (hover the
  **Virtual Console** tab to open it): the button fires it, a Toggle if it
  was neither a Toggle nor a Flash. Pick one: **Toggle** turns it on and off, **Flash** plays it
  while the button is held and lets go on release (a hit already on stays
  on; Flash's Override and Force LTP don't apply to hits). The button
  fires **the hit itself**, not just what plays it: rename the hit, edit
  it, delete it and undo, and the button still fires it (the function
  line reads *Hit Stab (DanceHysteria)*). Each hit plays as a
  **collection** of its own, named after it and filed under
  `Productions/<production>/Hits/<folder>` in other function pickers; a
  button given that collection in an older show fires it as before. **Make VC Page** (on Hits,
  a folder, a hit's page, or `vcpage`) puts a frame on the Virtual Console
  with one Toggle button per hit there: on a production's **Hits** the hits
  that live in the production, on a cue's hit that cue's. Each is captioned with its name and
  coloured by its first colour. **Again**, it updates that frame: a button
  for each hit added since, the buttons it made for hits since deleted (or
  filed elsewhere) taken away; buttons you moved or resized and widgets of
  your own in the frame stay as they are. Delete the frame on the console
  and the next Make VC Page makes a new one. The hit's page lists the buttons that fire
  it (*Fired by*); the tree marks them **VC ×N**.
- **One button, several hits.** Drag more hits onto a button (or **Add
  hit…** in its properties): it fires the **armed hit with the narrowest
  place** — the live cue's before the running list's, before the current
  production's, before one for everywhere; among equals, the first added.
  So one **HIT 1** button can be the stab of every song: a hit for
  everywhere, and one under each song's cue or list that does something
  else there. Its face shows the armed hit's name and a dot (it holds
  several), and **↳ overrides** while that hit fires instead of a wider
  one; with none armed it is dimmed. Its properties' **Hits** table lists
  each hit with **When** (where it lives, read-only: move the hit in the
  tree to change it) and what it overrides or shares, under the button's
  map in words: *HIT 1 fires Blackout everywhere, except Strobe in cue
  2.3 (overrides Blackout); 2 hits live in cue 4 (Pop, Flash): step
  through.* **Add Hit…** and **Remove** change it. A VC button's hits
  have no undo of their own (the Virtual Console has none).
- **Adding a hit asks** (by drag or Add Hit…), never guessing:
  - a second hit at the **same place** as one the button has: **Step
    through** (each press fires the next), **Together** (a press fires
    them all), **Replace** (the one there goes) or **Cancel**;
  - a hit **narrower** than one it has (or wider): *“Blackout” fires
    everywhere; “Strobe” fires instead in cue 2.3. Override there?*
- **Seeing it.** A hit that overrides another on a button is marked
  **↳ overrides** in the tree (its **VC ×N** names the buttons on hover).
  While the show runs, the **Run** tab lists the buttons whose hit for
  this moment overrides a wider one (*HIT 1: Strobe ↳ overrides
  Blackout*). **Show checks** (the footer's status) list every override,
  every pair sharing a place, and every deleted hit a button still holds
  (a deleted hit, or a pair the button was never told how to fire, is a
  warning).
- **Older builds.** A show saved here opens in an older qlcconsole with
  every hit in its production's Hits section, firing at any time, and a
  button with several hits firing its first.
- **Over a running cue list** a hit mixes as any function does: the
  highest intensity wins, and for colour, position and the rest the last
  started wins. Stop it, and what the list plays is back. An **override
  hit** wins instead (below).
- **Override hits.** Tick **Override: wins over everything the show
  plays** on a hit's page. On the channels the hit sets it now wins over
  every cue and effect the Show Tree is playing, **intensity too**: a
  *Blackout* hit pulls a cue at full down to 0, a *House lights to full*
  hit pulls them up. It comes in over its **Fade in** from what is playing,
  not from dark. Let go (the button released or turned off, its place
  ended), those channels fade over its **Fade out** back to what the show
  plays **then** — if GO moved on while the hit was held, they come back
  to the new cue, not to what was there when it fired. The tree marks it
  **override** (hover for what it does).
  - **Two overrides on one channel:** the last fired wins; let it go and
    the earlier override is back. Firing one again puts it on top.
  - **Stop All** (⌘⇧Esc; Ctrl+Shift+Backspace on Windows and Linux) and **ALL OFF** (OSC or MSC show control) let go of
    overrides with everything else.
  - **The Blind view** draws an override hit over the cue in edit only
    while the hit is live on stage, since it would win over that cue too;
    a hit not fired isn't drawn. *Decided (can change).*
  - What wins over an override: Highlight, a fixture flash, Focus mode,
    parked channels, a VC Flash button with its Override, the Simple
    Desk, the Grand Master and Blackout. An effect in the override hit
    plays over the hit's own colours and levels, and wins with them: a red
    Breathe breathes in red. A function
    the hit plays as it is (an adopted chaser, an EFX) plays above the
    show but mixes as before. A live override also wins over the Design
    preview of a cue. *Decided (can change).*
  - **From the command line:** `override` makes the selected hit an
    override hit, `override off` a plain one again (one undo step; Design
    only). Firing it stays below.
  - Firing a hit stays a VC button's (or a step's) start, not a run
    command; ALL OFF, which lets go of it, comes through the one GO path.
    *Decided (can change).*
  - Saved with the show as `Override="1"`; an older build opens it as a
    plain hit.
- **The standard house cues.** The first **Fill Roles** on a venue page
  makes six reusable cues in the Library (House to half, House out, House
  full, Stage up, Stage out, Work lights) on the show's house roles,
  and one override Global hit for each (at the top of the tree): put one in
  a cue list from the Library like any reusable cue (the preshow list's
  "House to half", "House out"), or fire its hit any time. They play on
  whichever of the room's lights fill each role; a layer on a role the
  room lacks shows **none in** and the venue's name. See
  [Roles](venues.md#roles-house-lights-and-stage-light-in-any-room).
- **Seeing it.** Selected in Design, a hit is not on, as it isn't in the show
  until you fire it: the rig shows the cue it lives under, with all that cue
  tracks, the curtain too. A hit that lives anywhere else shows the cue you
  had selected last (or the one a list is playing, after a GO). Its key, its
  **HITS** button or **Replay** fires it over that cue, and it ends by
  itself. While you edit it, the hit is fired again once a change to its
  layers, looks, times or effect stops (**Replay After a Change**, on
  Replay's arrow). **Solo** keeps the hit alone on the rig, or a layer of it,
  to work on. The line at the top of the tree says *2.0.1 Two. Stab is not
  fired: fire it, or Solo to see it*. In Operate nothing previews — what runs
  owns the stage. In Blind, where nothing is fired, the screen draws the hit
  over its cue.
  **Record as New Cue → everything lit** records a hit a button fired as
  its layers.
- **Copy to a Hit** (right-click a cue) freezes what the cue puts on stage —
  tracked, included and its own — into a new hit. **Copy / Paste** copy
  layers and cues between lists and hits too; **Cut** and **Paste**, or a
  drag, move a layer there (a hit's layers have no Release).
- **Adopt as a Hit** (Library → Functions, right-click a scene, or `adopt`)
  makes a hit from an existing scene: its groups and palettes become a
  layer when they play exactly the same, else the scene plays as it is
  inside the hit. The scene stays. When VC buttons fire the scene, it
  offers to point them at the hit.
- What the tree made for a hit is locked elsewhere, as for cues.

## Productions

A show can hold several productions — a tour's two sets, the dance show
and the corporate gig in the same venue. They share the Library (groups,
palettes, targets, reusables); each has its own cue lists and its own Looks
section. **Undo is one history** for all of them.

**With one production** (most shows) none of this shows: it is the one GO
plays, and there is no Current button, switcher or **· main** mark (a main
list is offered only once it has two lists). Add a second production and
the rest of this section applies.

- **The current production** is what plays: GO (**⌘↩**, the Run tab), Back,
  Sub GO, show control (QLab, OSC, MSC) and every Cue Runner set to follow
  "the current production". Pick it in the header's **Production:** switcher,
  on the production's page (**Make current**) or from its right-click menu.
  The tree marks it **▶ current**.
- **Its main list** is the one GO plays (its first list until you choose):
  the production page's **Main list**, a list's right-click **Make main
  list**, or **Play on GO** (makes the production current too). The tree
  marks it **· main**. The current production's main list *is* the show's
  main cue list: choosing a main cue list in a chaser editor moves the
  current production with it, and choosing a plain chaser there means no
  production is current.
- **Its timecode source.** The production page's **Timecode** picks where its
  timecode comes from while it is current: the show's setting (Connections →
  Devices → MIDI timecode), any source, or one universe — QLab's MTC for one
  production, a desk's for the other. The show's own setting is kept.
- Switching production never stops a list that runs: the next GO plays the
  new one. That first GO lets go of a production that is over: a list on its
  last cue, with nothing left to go to, goes out over that cue's own Out,
  and the footer names it. A list with a cue or a sub-cue still to go to
  plays on underneath. Played again, the finished one starts at its first
  cue. Which production is current is saved with the show, and is not a
  step of Undo (it is what GO plays, not an edit).
- The footer says whose GO it is: *"Dance ▸ Next: 1.0.2 — Build"*.

## Sub-cues

A cue can have **sub-cues** — 4.S1, 4.S2… — that **Sub GO** (**⌥⌘↩**)
steps through while GO still goes on to cue 5: the hit, the sweep and the
strobe inside a chorus.

- **+ Sub-cue** (the header's **More ▾**, a cue's right-click menu, or the cue page's
  *Sub-cues* line) adds one under the selected cue, after the selected
  sub-cue. They are numbered under their cue with an **S**, as a hit is
  with an H: **4.S1** is a sub-cue, **4.1** a cue between 4 and 5. Every
  list of cues shows them under their cue. A new main cue never takes a
  number a sub-cue answers to.
- **By number:** type `4.S1` (or `4.s1`) on the command line or in the Run
  tab's **Cue #** box. The older form, `4.1`, still finds the sub-cue when
  no cue is numbered so. Other gear (OSC, MSC) sends and gets `4.2`, as
  before, and the show file keeps it, so nothing outside needs a change.
- **Each is a cue of its own**: layers, cue looks, groups and palettes
  dropped on it, its own fade in and out, a name and a note — everything a
  cue has but a mode, base, includes or hold.
- **Advance** (on its page): **Sub GO** waits for Sub GO; **Auto-follow
  after** a wait goes on by itself that long after the sub-cue before it has
  faded in (4.S1: after cue 4's own look). The tree says *Sub GO* or *auto
  0.5s*, and its fade.
- **A cue is a cue** (0.7): **GO** into cue 4 plays cue 4's own look by
  itself; **Sub GO** then plays 4.S1, then 4.S2, then 4.S3. **Sub Back** from
  4.S1 goes back to cue 4's own look.
- **At the end** (on the cue's page or any of its sub-cues', beside
  Advance; `subend stop` / `subend loop`): **Stop**, the default, does
  nothing at Sub GO past the last sub-cue (the footer says *end of 4*);
  **Loop to S1** goes to 4.S1 again. GO still goes to cue 5.
- **Playing a 0.7 show in 0.6.1** works: every cue and sub-cue plays as it
  does here. Don't change it there: after any change in 0.6.1's Show Tree,
  even a name, **GO** into a cue with sub-cues skips the cue's own look and
  plays its first sub-cue. Opened in 0.7 again, each cue has its own look
  and all its sub-cues, if this version of 0.7 or a later one saved the show
  before 0.6.1 did. What 0.6.1 doesn't have (*Loop to S1*, links, fade
  curves) is gone once it saves.
- **Shows from before 0.7**, where GO played cue 4 together with 4.S1, play
  the same at every press when opened:
  - a 4.S1 that only stood for cue 4's own look (Make Sub-cue put one
    first) is taken out;
  - a 4.S1 with looks of its own is **folded into cue 4** (its layers, its
    looks and its fades, the ones GO used), so GO lights what it did and
    Sub GO starts at 4.S2 as before; what cue 5 would now pick up is carried
    into it;
  - when that can't be done without changing something -- 4.S1 has hits
    or a control-surface trigger of its own, is on the calling script, is
    a reusable cue's use, or a cue would light differently -- cue 4 keeps
    the old rule: its Sub-cues line reads *Older show: the first plays
    with GO* with **Make 4 a step of its own**, which folds it once you
    have moved what was in the way, and says what changed.

  Each cue that changed (or didn't) gets a note saying so, and the show is
  marked changed: save it to keep it.
- **Tracking:** 4.S1 starts from what cue 4 puts on stage, 4.S2 from 4.S1. A
  value set in 4.S1 shows grey in 4.S2, marked **↳ 4.S1** (*from sub-cue 4.S1*
  in its tooltip).
- **Cue-only:** what the sub-cues change doesn't pass on. Cue 5 starts from
  cue 4's own state, however far Sub GO got (D9).
- **Back** (⌘⇧↩) goes to the previous main cue; **Sub Back** (⌥⌘⇧↩) to the
  previous sub-cue. Show control fires a sub-cue by its number (`/go 4.2`,
  MSC GO 4.2), and `/subgo` / `/subback` step ([Show control](show-control.md)).
- Under the hood, cue 4's step plays a hidden chaser of the sub-cues'
  collections, held on Sub GO — the same sub-cues a hand-made chaser gets
  ([sub-cues in the chaser editor](show-control.md#sub-cues)). A scene two
  sub-cues share keeps running through Sub GO, with no re-fade.

### Sub-cue ↔ main cue

A stomp built as point cue 4.5 that should be a sub-cue, cues 5 and 6
that belong inside cue 4, or a sub-cue that should be a cue GO steps
through: select them and right-click (or **⌘]** / **⌘[**). **What is on
stage at every press stays the same**; only which button takes you there
changes. One undo step each, Design mode only (greyed in Operate, saying
so). The menu has one item for it, its words following the selection.

- **Make Sub-cues of 4** (two or more cues of a list selected; **⌘]**):
  the 2nd, 3rd… selected become sub-cues of the **first selected**, in
  their order, after any sub-cues it already has. Cues between them that
  aren't selected stay main cues. With **one** cue selected the item is
  **Make Sub-cue of 4**, naming the cue before it (`sub of`, or `sub of
  4` for another cue before it); the list's first cue has none.
  - **Numbering:** a cue keeps its number when it already reads as one
    under its new cue (4.5 under 4 is 4.S5); otherwise it is numbered
    as **+ Sub-cue** would (4.S1, 4.S2… after the ones there), and the hint
    line says which. Nothing else is renumbered.
  - **Advance:** reached by GO, it is Sub GO; reached by cue 4's hold, it
    auto-follows after that wait, and its own hold becomes cue 4's.
  - **A selected cue's own sub-cues come along**, flattened after it
    (sub-cues are one level), the first following it at once.
  - GO plays cue 4's own look by itself, so nothing stands for it: a
    cue that came right after cue 4 at once (hold 0) auto-follows it.
  - **Carried looks:** a cue that tracked passed its changes on to the
    cue after; as a sub-cue it wouldn't, so they are set in that cue
    (*Looks carried into 5*). A Block cue started from nothing; as a
    sub-cue it starts from cue 4's look, so what it didn't light is
    turned off in it.
  - **Stays a cue**, saying why and what to do: the list's base cue, a cue
    on timecode, one with a **Timeline** action or **crew calls** (only a
    cue has them: give them to cue 4, or clear them first), a venue focus
    cue, one another cue includes. A **Called at** time is taken off it, and
    the hint line says so.
- **Make Main Cues** (one or more sub-cues of one cue selected; **Make
  Main Cue** for one; **⌘[**; `inline`): they become cues of the list
  right after their cue, in order, numbered as they were (4.S2 is 4.2) when that
  is free and in order there, else as **+ Cue** would (the hint line says
  so).
  - **Only the selected ones move.** Sub-cues you didn't select stay
    under the cue, and keep their numbers; when some stay after the ones
    that moved, cue 4 now waits for GO (*4 waits for GO now*) so Sub GO
    still reaches them, and they get what the moved ones set carried in.
  - **Advance:** Sub GO becomes GO; Auto-follow after 0.5 s becomes the
    hold of the cue before (*auto after 0.5s*); cue 4's own hold moves to
    the last that moved. (An older show's cue that keeps the old rule:
    its first sub-cue played with GO, so cue 4 goes on to it at once.)
  - **Tracking:** a sub-cue started from its cue's look and passed nothing
    on. When the list's own rule plays every cue the same, that is what
    they get; otherwise they are **Cue-only**, each **including** the one
    before (4.S2 from 4.S1's look, cue 5 still from cue 4's).
- **A mixed selection** (cues with sub-cues, sub-cues of two cues, cues
  of two lists) greys the item; its tooltip, or the hint line for the
  keys, says what to select.
- **Kept:** the cue's id, so its calling-script anchors, hits under it,
  a MIDI / OSC control learned on it (it now plays its cue at that
  sub-cue, as `/go 4.2` does), its skip flag, note, colour and fades stay
  with it. Show control and MSC by number follow the number it has now.
- **Refused, with why, nothing changed:** the list's base cue, a cue on
  timecode, a focus-call cue, a cue that begins a song section (Manual
  numbering), a cue another cue includes, under a skipped cue, and
  anything that would still play differently after carrying looks (a
  look set for the whole cue that would split into one per layer, a
  reusable cue's use that would have to change): the hint line names the
  cue and what would change.

## The Run tab

The **Run** tab (**⇧⌘7** in the qlcconsole view; ⇧⌘0 in Everything) is where a show is run:
the cue list, big GO and Back, and nothing else to bump. Writing and
changing the show is the Show Tree's job; on the Run tab you only play it,
so a stray click can't edit a cue in the middle of a scene. The **Cue
Runner** Virtual Console widget is the same runner on a VC page.

![The Run tab in Operate: the cue on stage, the next one, and GO, Back and Stop List](../images/run-tab-standby.png)

1. **ON STAGE**: the cue that plays. Its row in the list is green too.
2. **NEXT**: what the next GO plays, and what it changes on stage.
3. **GO**.
4. **Back**.
5. **Stop List**.
6. **LIVE**: the show is in Operate. Green, as in the footer: red on this
   page means trouble or **STOP ALL**.

At a glance:

| Where | What it says or does |
|---|---|
| Header | Which list it plays (the box), the timecode, **LIVE / DESIGN** (click to switch), **BLIND** while it is on, **Venue Focus…**, the **Pad** button, **Phone GO** and the **Edit Live** switch |
| The list | Every cue with its state (**▶** running, **▷ STANDBY**, **NEXT**, **SUB NEXT**), its timing and note, and one line on what the next cue changes |
| Buttons | **GO**, **Sub GO**, **Sub Back**, **Back**, **Pause** / **Resume**, **Stop** |
| Beside the list | The group masters' faders, and what is **Parked** |
| Under the list | **Hazards**, with each spotter's status ([Hazards](fixture-manager.md#hazards-and-arming)), and **Remotes** |

**Remotes (0.7)** says who else is working the show, a chip each, and
whether they are there. The row is not there at all while the show has none.

| Chip | Whom |
|---|---|
| A control surface or game controller | **HERE**, **NOT HERE** (not plugged in since the show opened) or **DROPPED** in red: it was here and has gone, so its keys and faders do nothing |
| A [crew station](show-control.md#crew-calls) | **HERE**, **STANDING BY** (they answered the next cue's call), **NOT HERE** (amber when the next cue calls them) or **DROPPED** in amber |
| **Run page** | The phones, tablets and Companion on the Run page, with how many. **DROPPED** in amber when the last one goes while **Phone GO** is on |
| **Focus remote** | Only while a phone has that page open |

None of them holds GO: that is only ever your call. A surface or
controller another desk uses, never plugged in here, is not listed, and
nor is an OSC, Art-Net or MIDI Show Control sender: those never say whether
anyone is there.

**Readable at a glance (0.7).** Above the list two panes say what matters
from across the booth: **ON STAGE**, the cue the audience sees now in large
type with its fade under it (and *ON STAGE · PAUSED*), and **STANDBY** or
**NEXT · GO plays this**, the cue GO plays with its fade and note. The
list's live row is filled green, the standby row outlined amber, and in
Operate a row you click is only *picked* (a dashed outline, *picked · Enter
loads*). The buttons go in order of risk: **Back** and **Pause**, a gap,
**GO** (with **Space** on it; in Operate Space is GO anywhere in the window
while the Run tab shows, except in a text field), a gap, **Sub GO** and
**Sub Back** only while the list has sub-cues, and **Stop List** alone at
the far right. The tab has its own large **STOP ALL** and **Blackout**
beside the panes; they do what the top bar's do.

**One ready light.** The badge in the header (and the footer chip) is
Before the House Opens' verdict in a word and a symbol: **◉ READY**,
**▲ CHECK n** or **✕ STAGE AT RISK**. It looks again every few seconds and
whenever the footer hears of a problem; click it for the page. If it drops
while the show runs it pulses three times and says why once (*Stage at
risk: Universe 2 reaches no node*), not again until it has been ready. With
nothing patched to an output it says **No outputs: preview only**, in grey,
as the footer does: nothing on a stage is at risk.

**The mode and Blind.** **DESIGN** / **LIVE** in the header is a button:
click it to switch, as the mode button at the top of the main window does
(it asks before it stops a show). While Blind is on, a blue **BLIND** chip
says what GO does, in a window of its own too; click it to turn Blind off:

- **BLIND RIG MUTED** (Design): the lights hold while GO moves the list on.
  Fixtures set to ignore Blackout still follow it, and a cue's OSC and MIDI
  messages still go out. Turn Blind off and the lights go to where the list
  is.
- **BLIND GO IS LIVE** (Operate): only your screens show the cue you are
  editing. GO still changes the stage.

**Stop stops in place.** After **Stop List** (or a board's, a pad's or the
phone's stop) the cue it stopped on is **NEXT**: **GO** brings it back, and
the GO after that moves on. In Design, a cue you click in the Show Tree while
the list is stopped is next instead. **Shift** + click **Back** goes to the
beginning: the list's first cue is next, and nothing plays until GO (a list
that is playing plays on). On a board, hold **Shift** and press **Back**
(**REW** on an X-Touch). Entering Operate, a show starts at its first cue,
not at the cue you last worked on, or loaded, in Design or Rehearsal; a list stopped in
Operate keeps its place if you go to Design and back. **STOP ALL** in Operate
starts afresh, and offers the cue it stopped (below); so does **Fade and
stop**. After any of the three, timecode plays nothing until you press GO
([Cues at a timecode](shows.md#cues-at-a-timecode)).

**The way back.** In Operate, after **Stop List**, **STOP ALL**, **Fade and
stop** or **Back**,
one line in the message row says what happened and when (*Stopped at 2
Chorus (21:14).*, *Went back from 2 Chorus to 1 Verse (21:15).*) with
**Dismiss**. After **Stop List** GO brings the cue back; after the others
**Load 2 as Standby** loads it, and plays nothing until GO. A blackout says *BLACKOUT: every light at zero.* with
**Blackout Off** until it is let go, wherever that is done.

**Out of STOP ALL in Design.** One press stops everything and it stays
stopped: the Show Tree's cue doesn't come back by itself. The Run tab says
**STOPPED**, the footer *Stage: stopped*. Three ways on: click any cue in
the Show Tree and it is on stage to work on (the one already selected
too); **Show Cue 2** on that line does the same from the Run tab; **GO**
runs the cue list. Only GO moves the list on. In Operate a click in the
tree never reaches the stage. In Rehearsal it doesn't either: press
**Play** to see the cue you are working on, until the next GO or the next
cue you click.

**The stage beside the list (Student).** At the Student level the Run tab
shows the stage beside the list, and the Show Tree under the cue page: the
Rig Overview's own picture, live, with **View** (45°, Top, Front), **Fit**
and **Rig Overview ⇱** for the full window. A chip says what is live; an
amber strip says when something keeps the lights off the picture
(*Not showing the lights: Blackout is on.* with **Turn Off**).

**The stage picture on a big screen (Standard and Advanced).** On a window
at least 1600 wide and 850 tall the Run tab shows the same picture beside
the list. **Stage Picture** in the header puts it away and brings it back,
and this computer remembers. Drawing the rig live is work for the computer,
so turn it off if the show computer runs hot or slow; nothing else changes.
On a smaller window, and on the Show Tree, it is not there.

In more detail:

- **Header:** the production and cue list it plays (switch with the box:
  the current production, or any list of any production; with only one
  list there is nothing to choose and no box), the **timecode** once
  there is a source (*TC 01:02:03:15*, *hold* when it stops arriving),
  **LIVE / DESIGN** (⌘F12 switches), and **Venue Focus…** (greyed, with
  why, while there is nothing to focus). With a
  [venue focus cue](focus-calls.md#a-venue-focus-cue-pre-show) armed, a
  line says *Venue focus: waiting for the controller — press Start*, with
  **Start Venue Focus**.
- **Nothing moves under your click.** Under the header is a message row
  that is always there, at one height, and empty while there is nothing
  to say. A GO held by the double-GO guard, the offer after a crash, venue
  focus waiting for its Start and the game controller's hit buttons all show there,
  so GO, Back, Sub GO, Stop, the list and the group masters stay exactly
  where they are when a message comes or goes, even one that appears just
  as you click. While the Run tab is showing, the notice line that is
  otherwise above the tabs (the Operate offer, a controller unplugged)
  shows in this row too.
  When there are more than the row holds, the most important are shown
  first: a GO held, then a controller unplugged, then what **STOP ALL** or a
  stop left with the way back, then the crash offer, then the rest; once one
  does not fit, all after it fold. A message is shown whole or folded; only
  the most important, where it alone is wider than the row, ends in *…* with
  its buttons whole. The others fold into a **+N More** button at the row's left
  end; hover it to read them, or click it: a panel opens over the cue
  list with each folded message whole and its own buttons (**Load as
  Standby**, **Dismiss**), which do exactly what the row's would. It never
  covers GO, the other transport buttons or the group masters, and GO
  still works while it is open; nothing on the Run tab moves. Close it
  with its **×**, Esc, **+N More** again, or by using one of its buttons. With nothing to say the row reads
  *No messages*, dimly. What the show's fixture files say waits for Design. A hazard's standby call keeps its room in the hazards column, and in a
  show with hits the hit strip under GO keeps its room too. The header's
  buttons that come and go (the timecode, **Pad**, **Edit Live**) sit at
  its left, next to the name, so the list box, **Phone GO** and **LIVE /
  DESIGN** stay put.
- **The column at the right,** under **STOP ALL** and **Blackout**, is what
  you watch, not what you press to run a cue. From the top:
  - **Lock Out Hazards**, **Dry or Live** (says which each hazard is now, and
    switches it for the moment; **DRY** stands before the badge of one on
    a dry run), and **Set Up** (**Spotters…** and **Hazard Buttons…**).
  - **Hazards:** a row for each, its state on a badge: **SAFE**,
    **WAITING** (one spotter of two has armed), **ARMED**, **STANDBY**,
    **READY**, **ACTIVE**, **CUT**, **REFUSED**, **SKIPPED** (the last GO
    left it out: the row says why), **LOCKED OUT**, or **NO
    SPOTTER** when it can never fire.
    Beside the badge, *Sent 7:02 PM* is when it was last sent today (only
    the time, or a **✓**, where there is less room); hover it for the
    cue, the mode and who cleared it. *Not sent today* says it hasn't been.
    Sent means this computer sent it: look at the unit to know it lit.
  - **Spotters:** a row for each and the hazards they watch. **NO PHONE**
    is one who hasn't joined; **DROPPED**, in red, one whose phone was here
    and has gone.
  - **Crew:** a row for each crew station, with **Ready Check** under them.
    While a check is on, each crew and spotter row has a box that ticks
    itself as they answer; click it to tick somebody on a radio by hand.
  - **Remotes** on one line (*3 HERE, 1 NOT*; hover it for the names). One
    that drops gets a red row of its own.
  - **Parked** fixtures, with **Unpark**.

  Every hazard and every spotter is always in view. On a short window the
  second lines go first, then the rows stand two across. The column is
  hidden in a show with nothing to put in it.
- **What the next cue does with the hazards** is a line of its own under
  **NEXT**: *Fires SL-LASER, SR-LASER*, or which stays off and whom it
  waits for, so you know before you press GO.
- **The Calls column** says what a cue asks of people: an **H**
  with the spotters its hazards need (*H SL-SP1 + SL-SP2*, or *H no
  spotter*), then the crew it calls. On the next cue, ✓ is a station
  standing by.
- **The list:** every cue, its sub-cues under it, each with its state —
  **▶** running (with its fade's progress), **▷ STANDBY** (loaded), **NEXT**,
  **SUB NEXT** — its timing (fade; *Sub GO* or *auto 0.5s*; an older show's
  kept first one *with GO*) and
  its note. Done cues are grey.
- **What changes.** NEXT (or STANDBY) and SUB NEXT carry one line: only what
  differs between the stage now and that cue, from the tracking — *"Towers
  → Red, spread +5, gobo Breakup; BackStage in → Green, Intensity 45%;
  USTs out"*. GO into a cue with sub-cues shows what the cue itself brings;
  SUB NEXT then what 4.S1 does.
- **No main cue list** (a show from QLC+ 4, say): the Run tab says *This
  show has no cue list yet. Upgrade turns its chasers into one.* and has an
  **Upgrade This Show…** button (the File menu's, see
  [Upgrade this show](#upgrade-this-show)) while there is something to
  upgrade; with nothing, it says to start one with **+ Production** in the
  Show Tree. GO and the other buttons are grey: there is nothing for them
  to play.
- **Buttons:** **GO** (⌘↩; **Space** in the Run tab), **Sub GO** (⌥⌘↩),
  **Sub Back** (⌥⌘⇧↩), **Back** (⌘⇧↩), **Pause** / **Resume** (holds the
  fade and an auto-follow's wait) and **Stop** (⌘⇧Esc, or Ctrl+Shift+Backspace
  on Windows and Linux, stops everything).
  Back and a jump land on the cue as GO from the top would
  ([Tracking](#tracking)).
  With a game controller connected, **GO**, **Back**, **Sub GO**, **Sub
  Back** and **STOP ALL** say its keys under their word, as printed on it:
  *LT + A* on an Xbox pad, *L2 + ✕* on a PlayStation one. The cue keys show
  while **Pad:** is in Run and nothing else has the controller, and they work
  once it is
  [armed](show-control.md#go-from-the-game-controller-pad-run) (hold LB +
  RB). **Pause**, **Stop List**, **Blackout** and **Load** have no
  controller key.
- **Click a cue, then Load** — in Operate a click only picks the row, so a
  stray click mid-show never changes what the next GO plays. **Load**
  (beside Back, it reads *Load 2.1*) or **Enter** puts the picked cue on
  STANDBY, what the next GO plays. Or type the cue number (the list sends
  the digits to the **Cue #** box) and press Enter; a number the list
  hasn't says *No cue 9.9* there. In the box **Space** does nothing (no GO
  while you type) and **Esc** clears it. A letter never moves the pick, in
  any mode. In Design a click loads at once, and shows the cue.
  **Double-click: jump** to it now (a sub-cue: its cue first).
- **Operate leaves you on the tab you are on**, and so does Rehearsal: run
  the show from the Run tab, the Virtual Console, the Timeline or the Show
  Tree. **GO** (⌘↩) works from every tab; **Space** is GO in the Run tab.
- **After a crash** the Run tab (Operate) offers the cue each list was on:
  *The show was at cue 2.3.1 (Main) when it stopped. Load it?* **Load as
  Standby** LOADs it, nothing plays, and GO goes on
  ([After a crash](show-control.md#after-a-crash)).
- **One state everywhere.** The Run tab, every Cue Runner widget, the
  footer, the keys and QLab / OSC / MSC all drive the same list: what one
  does, all show.
- **Which list.** The Run tab plays one list; pick it in the header's box.
  That list is also the one this computer's desk, a board's GO and Back,
  the pad and the footer's *Next:* follow
  ([Where a trigger works](control-surfaces.md#where-a-trigger-works)).
- **The list follows the cue.** The running cue moves down to the middle
  of the list and stays there as the list scrolls under it; at the end,
  blank space lets the last cue reach the middle too. A hand on the list is
  not fought.
- **A second GO waits.** Two GOs a moment apart would skip a cue, so a
  second GO is held until the cue the first one started has begun (the
  [double-GO guard](show-control.md#two-gos-at-once)).
- **Pad** and **Edit Live** in the header: the game controller's state
  (*Pad: armed*, *Stopped* after the emergency stop; a click for its
  settings) and, in Operate, the switch that lets a board's page trim the
  running cue ([Edit Live](edit-live.md)).
- **Phone GO** in the header, pressed in while on (its tooltip starts *On:*
  or *Off:*): whether the phone Run page may
  GO (the show's *Allow GO from the phone Run page*, saved with it). A
  click switches it, in Operate too; turning it on in Operate asks the
  show's PIN when it has one, and a wrong PIN leaves it off. Off never
  asks ([The Run page](other-improvements.md#the-run-page-phone-and-tablet)).
- **Group masters and Parked.** A group with a group master has a fader
  here ([Group masters](#group-masters)); a fixture parked with
  **Park Here** (its right-click menu) is listed under **Parked**, with **Unpark**.
- **GO plays alone.** GO, Back and Sub GO hold every Design preview first
  (the Show Tree's, the Workbench's, Solo, the editors' Test plays), so
  only the run reaches the stage; **Play** brings a preview back over the
  run (see [Seeing it on the rig](#seeing-it-on-the-rig)). A controller's
  A and B don't step the list: outside the focus tools they do nothing
  unless you bind them in its profile, and then a Show Tree list moves only
  as a GO or Back.

### The Cue Runner VC widget

Virtual Console → Add → **New Cue Runner**.
Its properties (double-click in Design) choose what it **plays** (the
current production, or one list — several widgets can each follow a
different list or production) and its **size**: **Compact** (on now, next,
GO and Sub GO) or **List** (the whole runner). The old **Cue List**
widget stays for plain chasers. Right-click it → **Swap Widget** turns a
Cue List playing a Show Tree list into a Cue Runner on it, in the same
place (and a Cue Runner back into a Cue List); the item is there only on
those two.

- **The info on top, the buttons under it.** The header is the
  production and list, with small **LIVE** / **DESIGN** and timecode chips
  (the timecode only while there is a source), and a blue **BLIND** chip
  while Blind is on. In Operate, click the mode chip to go back to Design,
  and BLIND to turn Blind off. Under it: the cue on now,
  large, with a thin fade bar while it fades; **NEXT** and what it
  changes; **SUB NEXT** while a sub-cue waits; then, in the compact size,
  the cues after NEXT ("then 3 Chorus"). Under the info: **GO** and **Sub
  GO** (dimmed until a sub-cue waits), and **Back** and **Stop** as small
  buttons (the list size adds **Sub Back** and **Pause**).
- **Make it bigger and the info grows**: a larger cue name, NEXT on up to
  three lines, more of the cues to come. The buttons keep their height.
  Made smaller, the lines elide (the whole line is in the tooltip), the
  small buttons go first, and the widget stops at a minimum size where GO
  still works.
- **Handles inside it.** In Design mode, drag the dotted bar between the
  info and the buttons to set the buttons' height, and the one between GO
  and Sub GO to share the row. Both are saved with the show. In Operate
  they're hidden and locked.
- **What it shows.** The properties' **General** tab: how many **upcoming
  cues** to list (0-5, as the room allows), and whether to show the
  **timecode**, **Sub GO** and **Back and Stop**.
- **External Input.** The properties' **External Input** tab maps each
  action: **GO**, **Sub GO**, **Back**, **Sub Back**, **Pause / Resume**,
  **Stop**, **Load next** and **Load previous** (they move STANDBY one
  main cue, in tonight's [running order](#songs-and-sections), past skipped
  cues and songs left out tonight, as GO passes them). Each one takes a controller input and a key, as a Cue List's
  buttons do: auto-detect or choose the input, the input profile's
  settings and custom feedback values. They act in Operate mode only. A
  mapped control with feedback is lit while its action can do something:
  GO while there is a cue to GO to, Sub GO while a sub-cue waits, Back and
  Stop while the list runs, Load next / previous while there is a cue to
  load, and Pause while paused.

### The Hazards VC widget

Virtual Console → Add → **New Hazards**. The show's hazards and their
spotters, in the same rows as on the Run tab, and **Lock Out Hazards**. It
can lock every hazard out; it never arms, fires or unlocks one (unlock on
the Run tab), so it is safe on a page someone else runs. There is nothing to
set: it always shows every hazard and every spotter, with less detail as it
gets smaller, and it won't go smaller than that.

## Group masters

A **group master** is a fader for one fixture group's intensity: at full
the group plays as the cues say, at half its dimmers give half, at 0 it
is dark (still aimed and coloured). It scales the way the Grand Master
does, but for one group: "the side washes are too hot tonight" is one
fader, not an edit to every cue.

- **Give a group one.** Fixture Manager ▸ the group ▸ tick **Group
  master** in its editor. Untick it and the group plays as programmed
  again.
- **The Run tab** shows a fader for each group with a master, beside the
  cue list, its level over it (orange below full) and its name under it.
  **Double-click the name** for full. A show without group masters has no
  strip. The groups on a board's faders (the X-Touch's or the P1-M's
  strips) come first, in the board's order: fader 1 is the leftmost, as
  your hand finds it; the others follow. While a board's **MUTE** (or a
  Flash key) holds a group at full, its level reads **FLASH**.
- **The command line:** `master Backs 50` moves the master of the group
  called Backs to 50%; `master "Front Wash" full`, `master Backs off`.
  It works in Operate and is not an undo step: moving a master is playing.
- **The phone Run page** lists the masters under the cues, a slider each,
  and follows them when they move elsewhere. They move under the same rules
  as GO from the page: **Allow GO from the phone Run page** on, and the
  show's PIN once per session.
- **The Blind view** shows them: the fixtures it draws are held back by a
  master as the stage is, so you see the cue as it would look tonight.
  The Grand Master and Blackout stay out of that picture. *Decided (can
  change).*
- **A Virtual Console slider** can be one too: its properties' **Group
  master** tab ▸ choose the group ▸ **Switch to Group Master Mode**
  (choosing a group gives it a master). It moves with the Run tab's
  fader and the other way round. Map a MIDI or OSC fader to that slider
  (its **External Input**) to have the master on a controller.
- **What it scales:** intensity only: dimmers and the colour mix of an
  LED fixture (red, green, blue...), as the Grand Master does. Pan, tilt,
  gobos, colour wheels and the rest are left alone. A fixture that is only
  partly in the group (some heads of a bar) is scaled on those heads; its
  master dimmer only when the whole fixture is in the group.
- **Where it sits:** after everything the show plays (cues, effects, VC
  sliders and buttons, the Simple Desk, override hits, Highlight, a flash
  and Focus) and just before the Grand Master, with which it multiplies:
  a group master at 50% and the Grand Master at 50% give 25%. An override
  hit's *House lights to full* under a group master at half is half.
  Parked channels and channels set to ignore the Grand Master are not
  scaled. *Decided (can change).*
- **A fixture in two mastered groups** is scaled by both, multiplied:
  *All washes* at 50% and *Stage left* at 50% leave stage left at 25%.
  *Decided (can change).*
- **Saved with the show:** which groups have a master and where each
  was left. A show from before has none. QLC+ 4 opens the show without
  them (the save check says so) and plays the groups at full.
- **Not on the game controller or the Control Map.** The Control Map
  fires things (a press), and the pad's Run role is GO, Back and Stop; a
  level is a fader's job, so a group master on a controller goes through
  a VC slider. *Decided (can change).*

## Playing it

- Each cue list plays as a chaser of the same name, at
  `Productions/<production>` in Build ▸ Scenes. Its steps carry the
  cue numbers, fades, holds and notes.
- Play it from the **Run** tab or a **Cue Runner** widget
  ([The Run tab](#the-run-tab)), pick the chaser in a Virtual Console
  Cue List, GO it with ⌘↩ (the footer's **Next:** says what it plays, and
  a click on it brings the Run tab forward), or fire its cues from QLab by number
  ([Show control](show-control.md)). What GO plays is the **current
  production's** main list ([Productions](#productions)).
- The cue collections and layer scenes are hidden, in
  `Productions/<production>/<list>`. A scene two cues play is the same
  scene, so it keeps running through GO, with no re-fade, and effects keep
  their place.
- **They are changed here, and locked everywhere else.** Outside the tab,
  what the tree made says *"Made by the Show Tree — edit it there."*:
  - **The chaser's editor** (Build's Workbench, Shows, a
    Virtual Console widget's live edit) opens with its steps and name
    locked, under a bar that says so and has **Show in Show Tree**. Its
    playback settings stay yours to set and are kept: run order,
    direction, speed modes, GO on the beat, its cue-list number. It plays
    and can be tested as any chaser.
  - **A cue's collection or a layer's scene**, should one be opened, shows
    only that bar. A layer's scene's bar also has **Detach to plain
    scene**, which makes the plain scene that is then edited.
  - **Deleting** one, **renaming** it in place, **moving** it to another
    folder or **adding to** or **taking out of** it is refused, with the
    same words and **Show in Show Tree**. Delete the cue list in the tree
    instead.
  - Clicking **Show in Show Tree** brings the tab forward with the list,
    cue or layer selected.
- A show saved with a Show Tree still opens and plays in a build without
  one. The chaser and its cues are ordinary functions there; only the tree
  is lost if you save it there.

### Move in black

**Auto Move-in-black** looks ahead to the next cue while the show runs. Any
mover that cue will light, and that is dark now, is sent ahead of time to
where it will be revealed: pan and tilt, colour, gobo, beam. If that cue
moves the target it aims at, it waits at the new place. Its level is
left alone, so nobody sees it move. Each light is let go as its cue lights
it. A next cue closer than the **lead time** (0.8 s for a new show) is too
soon to move in black, so nothing new is sent for it. A cue that waits
for GO gives the lights as long as it holds: they are moved during it.

**Dark** means the light's dimmer is down, or its shutter is closed. A
spot whose dimmer sits up behind a closed shutter is dark, and a light
with a shutter but no dimmer can be moved in black too. "Closed" is what
the fixture definition calls closed (a Shutter channel's close setting),
never a guess, so a strobe channel that has no closed setting doesn't
count. A light with neither a dimmer nor such a shutter isn't moved.

The dimmer counts wherever the fixture definition has it: one for the
whole light, or inside its head, as many moving heads have it. A light
with several heads is dark only when **all** of them are. A **colour
ring** round a mover's lens has no dimmer, so while it is on the light is
not dark and isn't moved: set the ring to off in the dark cue. The next
cue's ring colour comes on with the GO, not before.

- **Dark by its dimmer:** everything else is sent ahead, the next cue's
  shutter included; the GO brings the level up.
- **Dark only by its shutter** (the dimmer is up, or there is none): its
  shutter is left closed while it moves. The cue opens it, and that is
  when the light is let go.

A next cue that leaves a light's shutter closed doesn't light it, so the
light isn't moved for that cue.

A **WLED** that runs effects is moved in black too. While it is dark, its
next look's effect, speed, palette and colours are sent to the device
(off). The GO then only turns it on at its brightness, which is the
smallest request and the quickest. This holds even when the cue it is
dark in sets it to Solid. A WLED's settings come from its WLED look, not
the scene, and Move in black reads them from that look as it will play.

If the cue it was moved for never plays (you jump past it, or GO a cue
that doesn't use it), the light goes back to what it had before. A later
cue that only brings its level up shows that, never the look of the cue
you skipped.

It is one setting of the show. Its switch is the Show Tree's **MIB**
button; **Move in Black ▾** in Build shows and changes the same setting:

- **The Show Tree's header: MIB**, at its right end, just left of Stop
  all, Blackout and Blind. Click
  it to turn it on (it lights up) or off. Its arrow holds the same switch
  and the **Lead time**. While it is moving lights, it says how many:
  *MIB · 3*.
- **Build's Move in Black ▾**, in its top bar: **Auto move-in-black** and **Lead time**,
  with marking lights by hand. While Auto is on it reads **Move in Black ·
  Auto** (see [The Build tab](build.md#layout)).

It is saved with this show, not this computer: another show keeps its own,
and a new show starts with it off.

That switch is the show's **default**. A cue list, or a single cue, can
say otherwise:

- **A cue list: Move in black ▸ Use show's / On / Off.** Right-click the
  list, or use **Move in black** on its page. *Use show's (On)* (or
  *(Off)*) follows the switch above; **On** moves lights in black for
  this list's cues even with the show's switch off; **Off** never does,
  even with it on. A list whose setting differs from the show's carries
  a badge beside its mode: **▸ MIB** (on here, off for the show) or
  **⊘ MIB** (off here, on for the show). Its tooltip says which. A
  cue's sub-cues follow their cue's list.
- **A cue: Don't move in black into this cue.** A tick on the cue's page
  and on its right-click menu (with several cues selected, all of them).
  No light is moved in black for that cue, whatever its list and the
  show say. Use it for a cue where the audience should see the heads
  move, or one that comes too close after the cue before it. A cue that
  says so, in a list that would move in black, shows **no MIB** under
  Flags. A sub-cue also takes its cue's tick.
- **Typed:** `mib off list`, `mib on list`, `mib show list` (back to the
  show's), `mib` alone says what the list does; `nomib 0.0.3`,
  `nomib 0.0.3 thru 0.0.5` (no number: the selected cue), and
  `allowmib 0.0.3` takes the tick away.

The lead time stays the show's for every list. Each change is one undo
step, saved with the show. A build from before this keeps the show's
switch and ignores the rest. The **MIB** button still shows the show's
switch. When any list or cue says otherwise, its tooltip says how many,
and *MIB · n* counts the lights a list set **On** is moving.

## Keys and mouse

| Keys / mouse | Does |
|---|---|
| ⇧⌘4 | Bring the Show Tree forward (the qlcconsole view; ⇧⌘6 in Everything) |
| ⇧⌘7 | Bring the **Run** tab forward (the qlcconsole view; ⇧⌘0 in Everything) |
| ⌘↩ / ⌘⇧↩ | GO / Back: the current production's main list |
| ⌥⌘↩ / ⌥⌘⇧↩ | Sub GO / Sub Back |
| **Space** (in the Run tab) | GO, for the list the Run tab plays |
| Click a cue (Run tab) | Operate: pick it; Design: LOAD it (STANDBY) and show it |
| **Enter** / **Load**, or a cue number + Enter (Run tab) | LOAD the picked (or typed) cue: STANDBY |
| Click a cue (Cue Runner widget) / double-click (both) | LOAD it (STANDBY) / jump to it now (in Operate a double-click only LOADs it; GO plays it) |
| Drag from the Library onto a cue, a layer, or the page | One layer on everything dropped; onto a layer, added to it |
| **⌥** held as you drop groups | A layer for each group (a set: each member) |
| **⇧** held as you drop groups on a layer | A child layer on them (⌥⇧: one each) |
| Double-click a cue, look or layer · **✎ Workbench** · `wb` | Open it in the Workbench, in place of the page ([Working on a cue in the Workbench](#working-on-a-cue-in-the-workbench)); **↩ Show Tree** comes back |
| **Return** / **F2** (in the tree) | Rename the row in place; Return keeps, Esc leaves it |
| **⌘N** | New here: the next cue, or a production, cue list or hit, by what is selected ([New here](#new-here)) |
| **⌘C** / **⌘X** / **⌘V** / **⌘D** (in the tree) | Copy cues or layers / cut layers / paste after (into) the selected cue, or after the selected layer (a cut moves) / duplicate. It asks before another cue's number changes ([Putting cues in between](#putting-cues-in-between)) |
| Drag a layer row onto a cue, a hit or another layer row | Move it there (before or after a layer row, by the edge nearest); onto the middle of a layer of the same cue, merge the two; **⌥** copies |
| **⌘R** | Replay: the cue selected, from the end of the cue before |
| **⌘/** (in the tree), or the tick on a cue row | Skip the selected cues, or put them back ([Skipping cues](#skipping-cues)) |
| **⌘↑** / **⌘↓** (in the tree) | Move the selected cues, or hits, up or down one place, in Design ([Reordering and numbering](#reordering-and-numbering)) |
| ⌥-click **+ Layer** | A layer for each group selected in the Library |
| Drag cues up or down (before / after a row) | Move them there, renumbered for their place ([Reordering and numbering](#reordering-and-numbering)); with **⌥**, include it |
| Click / **⌘-click** / **⇧-click** (in the tree) | Select a row / add or remove one / take the rows between |
| Delete / Backspace (in the tree) | Delete the selected cues and layers, one undo step (a list or production asks) |
| **⇧⌘L** | Hide the Library, or show it again ([Hiding the Library](#hiding-the-library)) |
| **F2** (in the Library) | Rename the palette or palette folder in place |
| Delete / Backspace (in the Library) | Delete the selected palettes (asks, saying where each is used) or folder |
| Drag palettes onto a Library folder | File them there (onto *Palettes*: no folder) |
| Drag hits onto a hit folder | File them there (onto *Hits*: no folder) |
| A letter or number (in the tree or the Library), or **:** (in the tree) | To the command line, with what you typed in it (in Operate only **:**) |
| **Esc** (in the command line) | Close the help, then back to the tree |
| **?** first, or **F1** (in the command line) | Every word, with examples (F1 again, or the **?** button: close it) |
| **Tab** / **⇧Tab** (in the command line) | List what can come next and complete the word; again, the next / the one before ([Tab completion](#tab-completion)) |
| ↑ / ↓ (in the tree or the command line) | Move the tree's selection |
| **⇧↑** / **⇧↓** (in the tree) | Select several |
| **⌥↑** / **⌥↓** (in the tree or the command line), or **⇧↑** / **⇧↓** (in the command line) | Earlier / later commands |
| Enter (in the command line) | Run it |
| ⌘Z / ⇧⌘Z | Undo / Redo the last change, to the tree or a palette (in the command line too, when nothing is typed in it) |
| F1 | This guide |

## Limits and not yet

- **A hit has no transition or speed master of its own** yet; its fades, its
  Hold and its scenes' own settings are what there is. A
  hit's MIDI trigger is set on its VC button.
- **Make VC Page** isn't on Undo (the console has its own Delete).
- **A Dimmer dims a colour it doesn't own** (no dimmer channel) only when
  the Dimmer's layer has no Colour of its own, and one colour look per
  layer; otherwise each layer's colour is scaled by its own Dimmer.
- **Convert to Tracking** leaves cue looks alone (taking one out could
  change which value wins where layers overlap).

- **Gobo names ignore numbers** in the singular/plural step. So "Gobo 3
  Shake" can find a wheel's only "Gobo 2 Shake" (with several, it is
  ambiguous). Pick the slot for that type to be sure. A second gobo wheel
  and a swapped glass aren't matched by name.
- **An effect can have its own Colour and Dimmer, not its own Gobo.** Prism
  and gobo rotation have no rows yet.
- **Blind editing in Design** (editing a cue without previewing it while
  the rig shows something else) isn't there; Design's Blind mutes the whole
  rig. In Operate the Blind view's effects keep their own time, not the
  stage's: a cue that also plays live isn't drawn in step with the stage,
  and an effect that follows MIDI, audio or a joystick shows without that
  input.
- **Edits in Operate** reach the stage on the cue's next GO, except a change
  to a palette the live cue plays, which shows at once.
- **Import** doesn't carry a step's own speed master or Sub GO steps (a
  chaser step plays as a function layer).
- **Sub-cues are one level** (no 4.S1.S1) and have no includes, mode or base.
  Convert to tracking and
  Detach to plain chaser leave a list with sub-cues alone.
- **No tracking sheet** yet (so no sub-cue columns in it); the Run tab's
  list and *what changes* line read the tracking instead.
- **An effect laid out over several layers** writes each layer's part from
  its own scene. A script that looks at its neighbours' base colour sees
  only its own layer's.
- **Later:**
  - the tracking sheet (cues × layers, with sub-cue columns);
  - a "stage now" strip of swatches in the runner;
  - a plain-language command line ("make the towers blue at half").
