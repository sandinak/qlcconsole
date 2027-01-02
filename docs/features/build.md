# Build Tab

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

*"Scenes hold looks. Looks are made of palettes."* — the app's own guide text.

**Build** (it was the *Programming* tab; its tab wears a yellow hard hat)
is where the show's vocabulary is
made: palettes, effects, scenes and collections. The [Show Tree](show-tree.md)
puts them in order and runs them. Build works on ordinary QLC+ functions —
a scene stays a `Scene`, a collection a `Collection` — so a show built the
old way opens, plays and saves exactly as QLC+ made it: nothing is converted
when it loads, and nothing asks you to convert it.

**Where Build is.** Build is a tab of the **Everything** view; the
qlcconsole view hides it (it keeps running underneath). There the
[programmer strip](show-tree.md#the-programmer-strip) is the Show Tree's too,
palettes are the Show Tree's Library, and what would open in Build opens in
the Show Tree: a function docks the Workbench there (↩ Show Tree puts the
page back), a palette opens in the Look Editor. **Window ▸ Build** from the
qlcconsole view switches to Everything and says so. This guide describes
the Build tab itself.

## Busking or cued

Two ways to put light on the stage, and they share the same groups and
palettes:

- **Scripted: the Show Tree.** A cue in a list, GOne in order, the same
  every night. If you can write it down before the show, it is a cue.
- **Improvised: Build.** A scene, chaser or effect on a board page or a
  Virtual Console button, fired by hand on the night. If you can't know
  when it will happen, it is a busk look.

Why keep them apart: a cue list and a button don't know about each other.
If both light the same fixtures, the one started last wins the channel, and
the stage depends on what you pressed when.

The app guides, it never fences. While a busk look lights what the running
cue lights, the footer's Overrides chip says **Busking over cue 2.5**, and
clicking it offers **Park Cue List** (stop the list, keep the
look). Show Review's **VC-13** warns before the show: which busk look, which
cue, which fixtures; a double-click opens the cue. Light different fixtures
with the busk look, or park the list when you busk, and the warning is
gone. Nothing is blocked either way.

## Why

Stock QLC+ builds a Scene by setting raw per-channel DMX values, fixture by
fixture. Want "all the blue washes a little dimmer"? Re-touch every fixture's
channels by hand. Change your mind about the exact shade of blue? Re-touch
every scene that used it.

Build adds an indirection layer. A Scene stops being a flat bag of baked DMX
values and becomes a declaration of:

- **Targets** — which fixtures or groups this scene affects
- **Looks** — which reusable **palettes** (Color, Dimmer, Pan/Tilt, Aim, Beam,
  Gobo, Shutter, Effect) apply to them

Edit a palette once — say, nudge "Deep Blue" a little warmer — and every
scene that uses it updates. Raw channel values still work, side by side with
looks, and a collection of scenes, EFX and RGB Matrices still plays the way
QLC+ plays it.

## Layout

![The Build tab: the navigator on the left, a scene in the Workbench, a look in the editor pane](../images/build-tab-layout.png)

1. **Palettes | Effects | Scenes** — the section switch. Only the navigator
   under it changes.
2. **The navigator** — here Build ▸ Scenes: your scene folders with their
   scenes, collections and chasers ([The outline](#the-outline)).
3. **The Workbench's header** — ↩ back, where it is, its name and kind,
   where it is used, what fires it, what is on the rig.
4. **Its layers** — what is loaded, one row per layer
   ([The Workbench](#the-workbench)).
5. **+ Scene, + Effect ▾** (an effect palette, EFX or RGB Matrix), ▲ ▼,
   **Remove**, **▣ Open**.
6. **The editor pane** — what the selected row edits; here, the Look Editor.
7. **The Library** — under every section, to drag onto a layer
   ([The Library and the command bar](#the-library-and-the-command-bar)).
8. **Command** — the command bar under both panes.

The tools in Build's top bar are the **programmer strip**: Highlight,
Flash, Park ▾, Move in Black ▾, Beat ▾, Tap, Save Positions and More ▾. The
Show Tree has the same strip under its toolbar, acting on the same
selection and state, so the two always agree
([The programmer strip](show-tree.md#the-programmer-strip)).

Two panes, left to right:

- **Left — the navigator, by section.** Over it, **Search palettes,
  effects and scenes…** searches all three at once: what it finds is
  listed under **Palettes (n)**, **Effects (n)** and **Scenes (n)**.
  Click one to go to it in its section. Clear the search to go back to
  the section you were on. Each section's own **Filter…** still narrows
  just that list.
  - **Palettes**: the palette list (filterable, foldered; right-click to add
    one, double-click to edit one) and a **Bundles** tab.
  - **Effects**: the effect palettes, and the QLC+ effects — every EFX and
    RGB Matrix in the show. Click an effect palette to open it in the
    effect designer; click an EFX or RGB Matrix to load it in the
    Workbench; drag either onto a layer or a collection. **+ New ▾** and
    right-click make new ones ([Making effects](#making-effects)).
  - **Scenes**: [the outline](#the-outline) of your scene folders. Click a
    scene, a collection or a chaser and it loads in the Workbench.

  Under every section, **the Library** (the Show Tree's own, see
  [The Library and the command bar](#the-library-and-the-command-bar)). A
  show without a Show Tree view has **Groups &amp; fixtures** there instead, with a **Search fixtures &
  groups…** box: a row stays when it or anything under it matches, the
  folders on the way down open, and a matching group keeps all its
  fixtures. Clear the search and you stay on the row you picked: it
  stays selected, its folders stay open and it is scrolled to the middle.
  Right-click a row for the menu a fixture or group has
  everywhere ([one menu per kind](fixture-manager.md#right-click-menus)):
  on a group **Fixture Group “DS1” ▸** (its head layout and folder) and **Its
  12 Fixtures ▸**, on a fixture **Fixture Properties…**, **Fixture ▸** and
  **Group ▸**; then on both **Use in Cue ▸**, **Locate**, **Output Rules…**,
  **Park Here**, **Select ▸** and **Rename**
  ([what each does](fixture-manager.md#lights-and-groups)). The section you pick is the one the tab opens on next
  time.
- **Right — [the Workbench](#the-workbench)**: what is loaded, its layers,
  and the editor pane for the selected row. It is the same in every
  section: switching to Palettes to drag a colour onto a layer leaves the
  Workbench as it was.
- **The tab's tools**, in the top bar beside the show controls (or over
  the tab, with the show controls in the status bar, or the tab in a
  window of its own): **Highlight**, **Flash**, **Tap** and
  **Save Positions** as buttons; **Park** (park selected, unpark all),
  **Move in Black** (mark, unmark, auto move-in-black and its lead time;
  while Auto is on the drop-down is lit and reads **Move in Black · Auto**,
  or **MIB · n** while it pre-positions *n* heads — the same switch as the
  Show Tree's **MIB** button; see
  [Move in black](show-tree.md#move-in-black) for a cue list or cue that
  says otherwise),
  **Beat** (internal beat on, BPM, speed masters — the button reads the
  tempo) and **More** (snapshot live output, jog speed) as drop-downs.
  In a narrow window, what doesn't fit is under **»**.

**Resizing:** drag the handles — between the navigator and the Workbench,
between the layers and the editor pane, and over Groups &amp; fixtures. A
handle moves its edge and stops where a pane reaches its smallest — no pane
snaps shut. **Double-click a handle** to put it back where it started. The
badge columns are handles of their own (drag the line between the columns).
Where you leave them is remembered.

### The Library and the command bar

The bottom of the navigator is **the Library**: the Show Tree's very
widget, lent to Build while this tab shows and handed back when you go to
the Show Tree. It is one list, not a copy: the same groups, fixtures,
Stage Groups, palettes and functions, the same **Recent**, the same filter
and the same **+ Palette**. A palette you used in Build is Recent in the
Show Tree and the other way round.

- **Drag** a palette, a group or a fixture onto a layer row, onto the
  Look Editor or onto the Workbench, as you drag onto the tree.
- **Return** (or a double-click) in the Library adds what is selected to the
  scene the Workbench has: one undo step. The hint line says where it goes
  (*Return: add to “Mine”*).
- **⌄** at its top left (or **⇧⌘L**) folds it down to a line, and the lists
  over it take the room; the same arrow brings it back. Build remembers this apart from
  the Show Tree, where it [folds to a strip](show-tree.md#hiding-the-library).

Under both panes is **Command**, the Show Tree's command line, run through
the same Operation Registry, for the scene loaded in the Workbench:

    Towers colour Blue
    USTs colour Red dimmer 50
    dimmer 50
    Steps effect Sinelon
    Towers formation "Pairs crossed"
    palette colour "Amber" #ffb000
    undo
    ?

- **Groups and values** put the group and the palettes the values mean
  (the palette that plays exactly that, else a new one named as the
  show's are) on the scene, as a drop of them would. A value alone
  (`dimmer 50`) is the scene's own look. Every line is one undo step, **⌘Z**
  or `undo`.
- **`palette …`**, `set`, `?`, `help`, and the registry's questions
  (`groups`, `fixtures`, `conflicts`, `why …`) work as in the tree, and so
  does AI Assist's `? question`.
- **The keys** are the Show Tree's: **Tab**, **⌥↑ ⌥↓** or **⇧↑ ⇧↓** for
  earlier commands, **Ctrl+U** and the rest
  ([Editing the line](show-tree.md#editing-the-line)).
  **↑ ↓** move the selection in the list Build shows, and a letter typed in the
  scenes list goes in the line.
- **The cue words** — `cue`, `list`, `record`, `include`, `skip`, `mib`,
  `reusable`, `GO`, `wb` and the rest that need a cue — answer *“… is Show
  Tree only”* and change nothing. An effect's `fade` belongs to the cue
  that plays it, so it answers the same; Build's effect designer has the
  effect's own.
- **Tab** lists what can come next and completes the word, as in the tree
  ([Tab completion](show-tree.md#tab-completion)); **Esc** closes the help,
  **:** in the scenes list jumps to the line, **?** shows every word with
  examples, `clear` empties what it shows.

With the Workbench lent to the Show Tree there is nothing loaded here, and
the bar says so.

### Backing out (Esc)

**Esc** takes you back one level, to what was showing before. It works
with the focus in the navigator or in the Workbench:

- **A palette double-clicked open** in Palettes covers the page that was
  showing. **↩ Back** at the top of the Look Editor, or Esc, goes back to
  that page, with the same row selected.
- **A group's layout** goes back to the scene it was opened from
  (**← Back to …**), or to the page the rows show if no scene was open.
- **The effect bench** goes back to the scene it was opened from. If you
  have changed the effect and not kept it (saved it as a palette,
  updated the palette, or made it a layer), Esc asks first:
  *Leave the effect designer? This effect hasn't been kept.* **Keep
  designing** is the default, and Esc picks it too; **Leave** drops the
  effect. With nothing unsaved, Esc leaves at once. Clicking something
  else in the navigator leaves without asking, as it always has.
- **A ▣ opened layer** goes back to its collection or chaser (**↩**).

What you changed stays changed. Palette and scene edits are made as you go,
and **⌘Z** undoes them. Esc in a rename only cancels the rename. Esc never
stops playback: that is **⌘⇧Esc (Ctrl+Shift+Backspace on Windows and Linux)**, Stop all.

## The Workbench

One editor for "a stack of things that play together". It loads a scene, a
collection, a chaser or any other function and shows it the same way every
time: layers you can open, add, remove and reorder, an editor for the
selected row, and a live preview.

| Loaded | Its layers | The editor pane, nothing selected |
|---|---|---|
| a **scene** | one layer, opened up into its targets and looks | the scene's page (its layer is selected) |
| a **collection** | one layer per member, in order: a scene opens up into its targets and looks; anything else — a raw-value scene shows its fixtures and **▣**, an EFX, an RGB Matrix, a chaser, a nested collection — is a **▣** row that plays as it is | what it holds, where it's used, what fires it |
| a **chaser** | the layers of the step you are on, as if it were loaded on its own: a collection step's members, a scene step opened up, anything else a ▣ row — with the [step walker](#walking-a-chaser) over them | its run order, speeds and timing modes (the Chaser editor) |
| an **EFX, RGB Matrix, show, script…** | one row | its stock editor |

**The header** says where it is (its folder), its name and kind, what it
holds, **Used in** (the collections, chaser steps and shows that play it),
**Fired by** (Virtual Console buttons) and what is **on the rig**, with
**Stop** / **Play**. Something the Show Tree made for its cues is marked so,
with **Show in Show Tree**; it is changed there, not here.

**Record as a Cue** (the button under Play, or right-click a scene in **Build
▸ Scenes**, the **Functions** tab or the Library) makes a new cue in the Show
Tree that plays the scene. The Show Tree opens with the new cue selected.

- It goes after the cue selected in the Show Tree, or at the end of the cue list
  or song section selected there. With none of these selected, it goes at the end
  of the current production's main cue list. A show with no cue list gets its
  first one.
- The cue plays the scene itself, not a copy: change the scene later and the cue
  follows. It is named after the scene and numbered as **+ Cue** would, and one
  ⌘Z takes it out.
- In a tracking list it behaves as any new cue: what tracks in from earlier cues
  plays with the scene (on the same lights, the two mix), and the scene carries on
  into the cues after it until a Block cue.
- Making it doesn't change a running show. In Design the Workbench's preview
  stops and the Show Tree previews the new cue, unless a cue list is running:
  that keeps the stage, and **Play** previews the cue. In Operate, what you are
  playing live goes on.
- With the Workbench open in the Show Tree, it stays on what it has while you play
  live or a cue list runs, in Design and in Operate:
  - On a scene, the new cue is selected beside it. Double-click the cue to open it
    in the Workbench. That ends Play Live, as clicking any other cue does.
  - On a cue, that cue stays selected. Click the new one to open it. Recording
    several in a row puts each straight after the selected cue, so the last one
    made comes first.
- In a view with no Show Tree (Classic QLC+) it is greyed.

The button also takes a loaded collection, chaser or effect. It is not shown for
an empty scene (the menu item is greyed) or for a cue. To freeze what is on
stage instead, use the Show Tree's
[Record](show-tree.md#record-and-duplicate).

**Click a row** and the editor pane edits it, at full height:

| Selected | The editor pane |
|---|---|
| a scene layer | its name, folder, what it holds, its warnings in full, where it's used, what fires it, and its **Timing**: fades, [transitions](#transitions), speed master |
| a look | the [Look Editor](#the-inline-look-editor) |
| a group or fixture | its fixtures' channels, as the scene sets them (several fixtures of one type together); a group has **Edit Layout** |
| an EFX or RGB Matrix layer | its stock editor (EFX editor, RGB Matrix editor) |
| a chaser layer (in a collection) | its own Chaser editor; **▣ Open** it to walk it |
| a nested collection | **▣ Open** it |

The scene of the row you clicked is the one a control surface addresses.

**Several looks at once.** Select several look rows of one type (⌘-click or
⇧-click: three layers' Colour rows, say) and the Look Editor edits them
together. A colour pick or a level sets each of them, and one ⌘Z puts them
all back. A line over the editor says how many it is editing, and that a
selected look of another type is left as it is.
Naming the gobo does the same. Select a look together with a layer, a group
or a fixture and a line over the layers says the editor edits the current row
only and the others are left as they are: looks, fixtures and layers are
edited one kind at a time. Select rows of one kind to edit them together.

**▣ Open** (the button, a double-click, or right-click → **Open in Workbench**) loads
that layer in the Workbench on its own — a nested collection's layers, a
scene by itself, a chaser's steps. **↩** in the header (it names where it
goes) comes back to what was loaded before, with the row you opened
selected again. Loading something from the navigator starts afresh.

**Adding, removing, reordering** — on a collection:

- **+ Scene** adds scenes (or any function) from the show, picked in a list,
  after the selected layer (if it adds nothing, the line over the layers says
  why: already a layer, can't hold itself, or nothing loaded); its menu's **New Empty Scene** makes one, filed
  with the collection.
- **+ Effect ▾** → **Effect Palette…** designs an effect on the bench and
  **Make a Layer ▾** puts it here (on a Show Tree cue it designs the
  selected layer's own effect instead, in the pane);
  **EFX** or **RGB Matrix** makes a **new** one on the selected layer's
  groups — an EFX on its heads, an RGB Matrix on its first group — add it
  after that layer and open it in the editor pane. With no layer selected,
  it goes at the end, on nothing yet.
- **Drag** a scene, collection or chaser from the navigator onto the layers
  to add it (above the row you drop on; on empty space, at the bottom), or
  drag an EFX or RGB Matrix from Build ▸ Effects. Drag a layer within the
  list to reorder it.
- **▲ ▼** move the selected layer; the lower layer wins where two set the
  same channel (the one added last, as QLC+ plays a collection).
- **Remove** (or **⌫** on a layer row) takes the layer out. The function
  stays in the show, as *Remove from* always did.

A lone scene is one layer: nothing is added to it here. Load a collection to
build a stack.

**Palettes, groups and fixtures** drag onto any scene layer exactly as in the
outline (below): a palette dropped on a layer is a base look, on an effect
its own; a group a dynamic target, a fixture a fixed one. Rows drag between
layers — move, or copy with **⌥**.

**Shared members.** A scene in more than one collection or chaser step
carries a badge, **also in 2**; hover for where (*0.0.4-SHOUT, Full Show
(step 3)*). An edit here changes it everywhere it is used. To change it here
only, select it and press **Own Copy** (or right-click → **Make Own Copy**):
the layer becomes a copy of its own (named as a duplicate is, filed beside
the original) in the same place, and the other collections keep the
original. It is one step: ⌘Z puts the shared one back and the copy goes.

### Walking a chaser

Load a chaser (*Full Show*) and the Workbench walks it the way the Chaser
editor lists it, one step at a time, each step opened up. Under the header:

- **◀ · Step 3 of 7 · 0.0.3-Announcer · ▶** — the step before and after.
- **The step's header**: **Fade in**, **Hold**, **Fade out**, **Cue** and
  **Note**, edited in place (Return, Tab, a click elsewhere or a GO
  applies, to the step you typed it for, also when you walk on; Esc puts
  it back; times
  as the Chaser editor
  writes them — `1s.50`, `2m`, `∞` to hold until GO — or in seconds with
  either decimal mark: `1.5`, `1,5` and `1,5s` are all one and a half
  seconds). A time the chaser
  sets for every step (*Common*) or leaves to the function (*Default*) is
  shown greyed: change that in the Chaser editor on the right. A step's
  duration stays its fade in + hold, as the Chaser editor keeps it.
- **A note opens up while you type in it.** Click into **Note** and it
  word-wraps and grows to fit what you type, up to six lines; **Return**
  applies it, **Shift+Return** (or **⌥ Return**) starts a new line, **Esc**
  puts back what was there. Closed up it shows one line, cut short with
  *…*; hover it for the whole note. The same goes for the step table's
  **Notes** column (double-click a note to type there: it opens over the
  rows below), the Chaser editor's **Notes** column and a Show Tree cue's
  **Note**. In a one-line list a new line shows as ⏎.
- **also in …** when the step's function plays somewhere else too (another
  chaser, another step of this one), with **Make This Step's Own Copy**.
  **▣ Open** loads the step's function on its own; **↩** comes back to the
  same step.
- **The step table** — the Chaser editor's columns (#, Function, Fade In,
  Hold, Fade Out, Duration, Notes, Cue). Click a step to walk to it;
  double-click to open it (double-click its **note** to edit the note). **+ Step…** adds functions from the show after
  the step you're on; **drag scenes** from the navigator onto the table to
  insert them before the row you drop on (at the end on empty space). ▲ ▼
  move the step, **Remove Step** takes it out (its function stays).

Under the walker are **the step's layers**. A collection step works exactly
like a collection loaded on its own: + Scene, + Effect ▾, ⌫, ▲ ▼,
drag scenes in, a scene layer opened up into its looks. What you change is
the collection itself, so the chaser plays it at that step. The step you
are on plays on the rig (Design mode); walk to another and that plays
instead.

Every edit — a step's timing, note or cue number, a step added, moved or
removed, a layer of its collection, an own copy — is one step on the shared
history.

**Send to Show Tree…** (in the header of a loaded chaser, or right-click a
chaser's row in the navigator) opens **Upgrade This Show…** with just that
chaser ticked: its plan says whether it plays the same and what repeats is
set once and tracks; upgrade it and the Show Tree comes forward on the new
list.
The chaser is filed under `Imported/…`; **Restore original** on the list
puts it back. See
[Send to Show Tree, from Build](show-tree.md#send-to-show-tree-from-build).

### Two QLC+ habits, kept

- **Set the rig, save a scene, chase the scenes, run.** In Build ▸ Scenes
  select scenes in the order you want them (⌘-click), then **+ Scene ▾ →
  Chaser from selection** or right-click → **Chaser from Selection**: a new
  chaser with those scenes as its steps, in that order, filed in the last
  one's folder and
  loaded to walk. Or drag scenes onto a chaser's row in the navigator to
  append them as steps.
- **Scenes into collections with EFX and RGB Matrix, run.** Load a
  collection (or walk to a chaser step that plays one) and add layers with
  + Scene / + Effect ▾. The chaser of collections plays as QLC+
  plays it; nothing is converted.

**Live preview.** In Design mode what is loaded plays — a collection with
all its layers — and what you edit plays as you edit it. A layer added or
taken out of a playing collection is played at once. **Stop** in the header
holds it; **Play** (or loading something) plays again. Leaving the tab stops
it. A **GO** (the Run tab, ⌘↩, OSC, MSC, the Virtual Console) holds it too,
so the show plays alone: the header says **■ Held — GO took the stage**,
loading something else keeps it off while the show runs, and **Play**
previews over the show. In Operate mode what is loaded stays **off the stage**: the
header says *Not on stage: Play Live puts it there* and nothing you change reaches the stage, which keeps
the show. **Play Live** (one click, in the header) plays it on the stage and
the footer says *LIVE · Workbench: name*; **Take Off Stage** (the same
button), loading something else, leaving the Workbench or switching to Design
takes it off again. Play Live is still a preview for Show-only fixtures
(lasers, foggers): they stay held; only the show's GO drives them.

**Undo.** Every Workbench edit — a layer added, removed or reordered, a new
EFX or RGB Matrix (Undo takes the new function away too; Redo brings it
back with its id), and every edit in the outline and the editor pane — is
one step on the **one history** Build and the Show Tree share: **⌘Z** takes
it back, **⇧⌘Z** puts it back, in either tab.

### Making effects

Build ▸ Effects is where effects are made and changed, without leaving
the tab.

- **+ New** makes an effect palette: the
  [effect designer](effects.md#the-effect-designer) opens in the
  Workbench's editor pane, at full height, with the layers column put
  away to give it the width. It plays on the **Try on ▾** groups. Pick an
  effect, shape it, then **Save in This Show…**; the new palette appears in
  the list, and is back on the bench to keep working on.
- **+ New ▾** (the arrow) also makes a classic **EFX** (on the Try on
  groups' heads) or **RGB Matrix** (on the first Try on group). It loads
  in the Workbench with its own editor.
- **Click an effect palette** to open it in the designer. The designer
  works on a copy: **Update “name”** writes it back, **Save as
  palette…** keeps it as a new one.
- **Make a layer** puts the Try on groups and the effect into a scene
  as a layer. If a scene was loaded in the Workbench when you opened the
  bench, the button puts them back into that scene. Its menu offers the
  Show Tree's selected cue, another scene, or a new one. Each is one undo
  step, and the new layer is selected afterwards. See
  [Make a layer](effects.md#make-a-layer).
- **Right-click** an effect for the same menu it has everywhere ([right-click
  menus](fixture-manager.md#right-click-menus)): an effect palette is a
  palette — **Edit Effect**, **Runs ▸**, **Used By ▸**, **Move to Folder ▸**,
  **Save as Bundle…**, **Duplicate**, **Rename** (or F2), **Delete
  Palette…** (with several palettes selected: **Duplicate N Palettes**, one
  undo step) — and an EFX or RGB Matrix a function — **Open in Workbench**,
  **Assign to Control…** (Classic QLC+ view only), **Runs ▸**, **Used By ▸**,
  **Move to Folder ▸**, **Duplicate**, **Rename**, **Delete…**. Delete is last (⌫ too; it asks
  first, and says where the effect is used). Right-click empty space for
  **New Effect**, **New EFX** and **New RGB Matrix** (or **+ New**).

Loading anything else in the Workbench puts the designer away, and an
unsaved design with it; **Esc** asks first
([Backing out](#backing-out-esc)). Build ▸ Effects is effects' one home
(there is no separate Effects window, or Window menu item, any more).

![Build ▸ Effects: the right-click menu, and the effect designer in the Workbench](../images/build-effects-menu.png)

### On a Show Tree cue

The Show Tree opens a cue, a look or a layer in this same Workbench, in
place of its page (double-click, **✎ Workbench**, or `wb`): the cue's own
layers, each opening into one row per attribute, and — grey, read-only —
what tracks in, with where it comes from. Every edit there is a step of the
tree's. While it is there, Build shows a note in its place; **↩ Show Tree**
hands it back, loaded as it was. See [Working on a cue in the
Workbench](show-tree.md#working-on-a-cue-in-the-workbench).

### One selection

**Why:** on a console you pick lights wherever you can see them — a magic
sheet, the plot, a list — and they are what the next command works on.
qlcconsole has one fixture selection, the programmer's, and everything
reads it.

- **Picking anywhere picks for the Workbench.** A click or a lasso on
  the Lighting Studio plot, a click in the Rig Overview or a structure's
  editor, a layer in the Show Tree, a fixture row in the Fixture Manager (a
  group row picks its fixtures), a target row here, a Fixtures & Groups row,
  a VC button or the command line: that is the selection, and the Workbench
  shows those fixtures' channels whichever tab is in front. The status bar
  names it.
- **Lights you pick on the plot or in the Rig Overview are outlined**, the same
  in both while you design: a **white outline** round each light and its group's
  name once, **T-Spots · 8**. Where the group stands apart, each part says how
  much of it is there (**AT-W-ALL · 3 of 6**). A few loose lights are named
  one by one; a mixed pick has one name for all of it (**USTs + 2 lights**,
  or **40 lights**). On the plot, a blue count that hides picked lights has a
  white ring and says how many of its lights they are, **3/4**. The outline is
  only on the screen: it never changes the light, and there is none in
  Operate. What the Show Tree, the command line, a list or a board selects has
  no outline, so nothing is drawn over the look you are making, and a
  **⌘**-click in the view starts a pick of its own.
- **Whole groups are named as groups.** Pick every fixture of Front Wash
  and the selection *is* Front Wash: the status bar says **Front Wash (6)**,
  not "6 fixtures". Both towers: **SL Tower + SR Tower (12)** (a group that
  is exactly both, such as Towers, wins over the two). Whole groups plus a
  few more: **SR Tower + 1 fixture**. Only groups of two or more count;
  when two groups fit equally, the one used most in the show wins, then
  the name. Part of a group stays plain fixtures, and so do lights whose
  groups have only some of their cells (a bar's white ones): a look on such a
  group would miss the rest. Pick that group by its own row.
- **Near misses are offered, never made.** A group but for one or two of
  its fixtures shows a small chip beside the selection — *Front Wash is 6 —
  select all 6?* — and a group plus one stray offers to drop it. On the plot,
  a group member just outside the lasso you dragged (within a third
  of the group's spacing) is outlined in blue and offered the same way.
  Click the chip or press **Tab** to take it; **Esc**, ✕ or simply picking
  something else leaves the selection exactly as it is.
- **Use in Cue ▸** is on every right-click menu where fixtures are picked
  (the plot, the Studio views, the Fixture Manager, Fixtures & Groups, the
  Library). At its top is the cue, or the look, that is open; then:
  - **New Cue Layer** — a new scene layer in the collection
    loaded (in a Show Tree cue, a layer of the cue's own), selected and
    ready to edit. Whole groups get a layer each, on the group itself (so
    it follows the group and uses its head layout); the fixtures left over
    get one more. One Undo takes it back. A scene loaded on its own is one
    layer, so this is greyed with the reason.
  - **Add to Cue Layer “Towers”** — the selection added to the layer selected
    in the Workbench (whole groups as groups). One Undo.
  - **Recent Cues ▸** and **Choose a Cue…** — a new layer in any other cue,
    found by number, name or song. You stay on the page you are on.

  **Lights that are all of a group's** go in as that group, and the line at the
  top of the window says so: *New layer in Cue 12: USTs. These 6 lights are that
  group, so changes to it will follow.* If that isn't what you meant, **Use Just
  the 6 Lights** beside it puts those lights in instead, and one Undo still takes
  it all back. The reason is said once; after that it is *New layer in Cue 12:
  USTs* with **Just the 6 Lights**. When two groups have exactly those lights,
  it asks which one, and remembers it until you quit. The Show Tree's
  [command line](show-tree.md#lights-picked-on-the-plot) does the same, and
  what one has said or asked, the other doesn't again. From a fixture group's
  own row it is that group, with nothing to ask.

  The plot's old **New Layer from Selection…**, which makes a layer of the
  *plot*, is now **Move to Plot Layer ▸ New Plot Layer from Selection…**.

## The outline

Build ▸ Scenes: one tree of your scene folders, so a scene doesn't have to be
loaded to see or change what is in it.

**Rows.** Folders → scenes, collections and chasers. A scene opens into its
targets (◆ a group, a fixture) and looks (a colour shows its swatch). A
colour or dimmer under an effect is that effect's own; one above every
effect is the look's own. Collections and chasers are **full rows** with a
badge saying what they are (*collection · 3*, *chaser · 6*, *VC ×1*); an
EFX, RGB Matrix or show filed in one of these folders shows there too. The
scenes and collections the Show Tree made for its cues stay hidden, as
everywhere.

**Every function by type** is the stock QLC+ **Functions** tab
(**Window ▸ Functions**), not a second list here: "Classic" in qlcconsole
only ever means stock QLC+.

### Coming from the Functions window

The **qlcconsole** view doesn't show Functions as a tab; the **Classic QLC+** and
**Everything** views do ([Views](getting-started.md#views)). **Window →
Functions** opens the stock Functions tab, switching to **Everything** (with
a line saying so and a button back) when the view doesn't have it.

In **Classic QLC+** the tab works as in QLC+: click a function and its
editor opens on the right, beside the tree; pick several and it closes. In
**Everything**, a click selects (so you can drag it into the collection or
chaser that is open) and a double-click opens it. A scene or collection the
Show Tree made opens greyed, under a line saying so, with **Show in Show
Tree**: change it there. A chaser upgraded in place, and the scenes and
collections only it plays that its cue list doesn't, open greyed too, as
*Original from the import, kept for Restore original*, with the cue to
edit named and **Show in Show Tree** going to it: the show plays the cue
list, not them ([Upgrade this show](show-tree.md#upgrade-this-show)). A
scene the list plays as it is opens to edit as usual. Build's Workbench
does the same.

**Classic QLC+** doesn't list the Show Tree's own functions at all: the
scenes, collections and chasers it makes for its cues (and the originals an
upgrade keeps for Restore original) are edited in the Show Tree, and in the
tree they were only clutter. Right-click the tree and tick **Show the Show
Tree's own functions** to list every one of them, in any view (the cue
scenes, which QLC+ would hide, too). Untick it and Classic QLC+ leaves them
out again; the other views then list what QLC+ would. A show with no Show
Tree is listed exactly as in QLC+.

Scenes are coloured by what is in them: **grey**, channel values (a QLC+
scene); **blue**, looks on fixture groups, made in Build, with no channel
values of their own; **purple**, both. A blue scene is not empty: its scene
editor lists them under **Fixture groups and looks in this scene**.

#### The scene editor

As in QLC+, but with **General** on top instead of in a tab: the fixtures
in the scene, the channel groups in it and, for a scene made in Build, its
fixture groups and looks, each list scrolling up and down on its own.
Below it are the tabs, one per fixture (and **Channels Groups**), with the
sliders. Drag the bar between them to give either more room; the split is
remembered. A scene with no fixtures has no sliders to show, so General
fills the editor.

A fixture with many channels makes a long row of sliders. To scroll it
sideways:

- **Shift + scroll wheel**, or a sideways swipe on a trackpad, anywhere on
  the row, over a slider too. A plain wheel turn over a slider still moves
  that slider.
- **Drag the space between the sliders** (not a slider, a button or a
  value box), or drag anywhere on the row with the **middle button**.

To see the scroll bars all the time, not only while scrolling, turn on
**Settings ▸ Appearance ▸ Always show scroll bars** ([Appearance
settings](settings.md#appearance)).

Most of what the Function Manager did is also here in Build:

| Functions tab | Build |
|---|---|
| The function tree, every function by type | **Scenes** lists scenes, collections and chasers in your folders; every type is in the Functions tab |
| Double-click to edit | Click the row: it loads in the Workbench with its own editor (scene, chaser, sequence, collection, EFX, RGB Matrix, show, script, audio, video) |
| Add ▸ Scene, Chaser, Sequence, EFX, Collection, RGB Matrix, Script, Audio, Video (⌘1 … ⌘9) | **+ Scene ▾ → New Function ▸**, or right-click a folder or empty space in the outline → **New Function ▸**; ⌘1 … ⌘9 work with the Scenes section focused. **Show** is there too |
| New folder | **+ Scene ▾ → New scene in a new folder…**; drag rows onto a folder to file them |
| Rename / rename folder | **F2**, or right-click → **Rename** / **Rename Folder** |
| Delete folder | Right-click a folder → **Delete Folder**: what is in it moves up a level, nothing is deleted |
| Clone | Right-click → **Duplicate** (or ⌘C then ⌘V) |
| Delete | **⌫**, or right-click → **Delete…** (the question lists where each is used) |
| Select all | ⌘A in the outline |
| Function Wizard | **+ Scene ▾ → Function Wizard…** (also on the outline's right-click, on a folder or empty space) |
| Select Startup Function | **+ Scene ▾ → Startup Function…** |
| Palettes… / New palette | **Build ▸ Palettes** |
| Test / run in an editor | The same editors, with their own test and play buttons, in the Workbench |

Elsewhere, anything that opened a function in the Functions window now
loads it in the Workbench: **Open** on a Show Tree layer (in the
Workbench docked there when it is, with **↩** back to the cue), a
chaser step's **Edit Chase…** (↩ back to the chaser), and a show saved
with the Functions window in front.

**Click a row** and the Workbench loads it: a scene, collection or chaser
on its own; a look or target in a scene, its scene with that row selected
(or, when the collection loaded holds that scene, that row in it). A folder
leaves the Workbench as it is.

**Open and close.** **⊞ / ⊟** over the outline (or **⌘→ / ⌘←**) open or
close every row. **⌥-click a triangle** to open or close that row and
everything under it (**⌥→ / ⌥←** on the keyboard). What you leave open is
open again next time, per show. The Workbench's layers remember theirs too,
per collection.

**Badges**, in the right-hand column; hover for the details:

| Badge | Means |
|---|---|
| **⚠ n** | n things to look at: a target with no look for what it can do, heads that can't reach their aim target, unpatched fixtures, or a look the [stack checker](effects.md#how-a-look-stacks) flags. On a group: how many fixtures, marked ⚠ if any of that is about them. |
| **VC ×n** | n Virtual Console buttons fire the scene. |
| **▣** | The scene sets raw channel values directly (a fixed fixture row shows how many). On the Workbench, a layer that plays as it is. |
| **⇄** | It has a [transition](#transitions). |
| **⏱** | Its effects keep time with a speed master. |
| **◷** | A look with a fade, delay or curve of its own. |
| **also in n** | On the Workbench: a layer used in n other collections or chaser steps. |

**Drag and drop.** The line over the outline (and over the Workbench's
layers) says what a drop will do before you let go.

| Drag | Onto | Does |
|---|---|---|
| a look or target row | another scene (or a row in it) | **moves** it there; hold **⌥** to **copy**. A look keeps its own fade, a fixed fixture its raw values, an effect brings its own colour and dimmer. |
| a look row | another look in its own scene | reorders: it goes above that one (lower rows win) |
| a colour or dimmer row | an effect row | makes it that effect's own |
| a palette (Build ▸ Palettes) | a scene, or a row in it | adds it: a base look, or above the look it was dropped on, or the effect's own if dropped on an effect |
| a group or fixture | a scene | a dynamic or fixed target |
| a Stage Group (e.g. *Fountain SR*) | a scene | adds the lights it has now; the scene doesn't follow the plot |
| an older show's group set (e.g. *Towers*) | a scene | adds its groups (*SL*, *SR*) as targets; the scene holds the groups, not the set |
| a scene, collection or chaser | a folder; empty space | files it there; takes it out of its folder |
| a scene, collection or chaser | the Workbench's layers | adds it to the collection loaded, as a layer |
| scenes (or any function) | a chaser's row | appends them as its steps, in the order dragged |
| a scene | another scene in the outline | nothing — scenes don't include scenes; drop it on the Workbench to make it a layer of a collection |

**Several at once.** ⇧/⌘-click rows — across scenes too — then drag them,
or press **⌫** to take them all out of their scenes (the palettes, groups
and fixtures themselves stay). ⌫ on scene, collection or chaser rows asks
before deleting them, naming where each is used.

**Rename** with **F2** (or a slow second click): a scene, collection,
chaser, a folder (what is filed in it follows) or a palette.

**Right-click** a row for the same actions. On top, what the outline offers
there: remove from the scene, move a look up or down, show a palette in
Build ▸ Palettes, Chaser from Selection, a new scene in that folder, open or
close everything under it. Under them, the row's own menu, the same as
everywhere ([right-click menus](fixture-manager.md#right-click-menus)): a
scene's **Open in Workbench**, **Assign to Control…** (in the Classic QLC+
view only: elsewhere a control fires a cue, a cue list or a hit), **Record
as a Cue**, **Used By ▸** (the
chasers and collections it is in), **Move to Folder ▸**, **Duplicate**,
**Rename** and **Delete…**; a palette's **Edit Palette** to **Delete
Palette…**.

**+ Scene** (over the outline) makes a scene in the folder of the selected
row; its menu also makes a **collection**, a **chaser**, or a scene in a new
folder. Each loads in the Workbench, ready to name (F2) and fill.

### New here

**⌘N** makes the next thing for where you are in Build. The **Edit** menu
names it first, for example *New Scene in Act 1 (⌘N)*.

| Where | ⌘N makes |
|---|---|
| Scenes: a folder, or a scene in one | A new scene in that folder (nothing selected: at the top level), loaded, its name open to type |
| The Workbench, a collection loaded | A new empty scene as a layer, as **+ Scene ▸ New Empty Scene** |
| The Workbench, a chaser loaded | A new empty scene as the step after the one you are on, filed with the chaser, and walks to it |
| Effects | A new effect, in the designer |
| Palettes | A new palette of the kind you are on (a palette, or a type heading when grouped by type; else a Color) in that folder, open in the Workbench, its name open to type. *New Gobo Palette in Act 1* |

Each is one undo step, and the new row's name is open as **F2** opens it.
The same key works in the [Show Tree](show-tree.md#new-here), the
[Fixtures tab](fixture-manager.md) and the
[Lighting Studio](lighting-studio.md#selecting-and-undo-on-the-plot).

## Filing into folders

**Scenes, collections and chasers** file by dragging their rows in the
outline onto a folder row (empty space takes them back out to the top);
**F2** on a folder row renames it, and what is filed in it follows. **+ Scene
→ New scene in a new folder…** makes a folder with a scene in it. Folders
are saved with the show and are the same folders QLC+'s Function Manager
shows. Filing and renaming are steps on the history.

### Taking something out of a collection, chaser or show

A collection's members are its layers in the [Workbench](#the-workbench):
select one and press **⌫** (or **Remove**). The function stays in the
show. A chaser's steps come out with **Remove Step** under its
[step table](#walking-a-chaser); a show's tracks in **Shows**. The stock
editors are the Workbench's editor pane.

### Deleting palettes and functions

A scene, collection or chaser: select its row in the outline (several,
⇧/⌘-click) and press **⌫**, or right-click → **Delete…**. The question says
it deletes the function itself, everywhere, and names each collection,
chaser step and show track using it. (On the Workbench, ⌫ only takes a layer
out.) It is one step on the shared history: **⌘Z** brings each function back
with its id, in its place in every collection, chaser and show track, and on
the VC buttons and cue lists that played it; **⇧⌘Z** deletes it again.
**Duplicate**, **⌘D** and **⌘C ⌘V** are one step too: ⌘Z takes the copies
away. A copy is all its own: a Sequence's copy plays its own copy of the
bound scene, and a copy of a Show Tree cue's scene, collection or chaser
(Functions ▸ Duplicate) is a plain, listed function with its own copies of
what the cue made, so editing either leaves the other alone. ⌘D works in Palettes, Effects and Scenes on what is selected (with
nothing selected it does nothing; Dump DMX is ⌥⌘D); in Effects ⌘C ⌘V copies the
effect palette, EFX or RGB Matrix. **Esc** backs the Workbench out first,
then lets go of the selection
([Edit keys](shortcuts.md#edit-keys-the-same-in-every-list)).

A palette: right-click it (in Build ▸ Palettes, the Library or a cue's look row) → **Delete Palette…**, or select and press **⌫**.
The question lists every place the palette is used — each scene and which
look row, each effect look whose slot uses it — and says what happens:
scenes lose that look (their other looks and values stay), effect looks lose
that slot's palette and use their look's colours. With a folder selected, ⌫
deletes the folder: what was in it moves up a level, nothing is deleted.

A palette the Show Tree uses is named by its **cues and looks** ("Cue 1.0.1
Verse in Full Show — Towers"), not by the scenes the tree made for them, and
the **VC buttons** that fire those are listed too.

**Palette folders hold any type.** A folder in Build ▸ Palettes can hold
colours, aims, dimmers and effects together — say a folder per song,
"01-Everybody Scream", with everything that song uses. Right-click empty
space → **New Folder…** makes one at the top level. Drag a palette onto a
folder to file it; drag a folder into another. The tab shows folders first,
each palette with its type's icon, and the palettes in no folder below them.
Tick **Group by Type** in the right-click menu to see it the other way
round: Aim, Color, Dimmer… first, with the same folders under each type (it
is remembered). In that view a folder is still one folder: renaming or
deleting it under Color does it for every type, and dropping a palette on it
files the palette there whatever its type.

Shows saved before this had a folder per type (Color › 01-Song, Aim ›
01-Song); they open with those merged into one folder per name, and effect
looks that had been filed automatically under Effect › category › engine are
left in no folder. Only what is really that old layout changes: a folder
you made that happens to be named like a type (*Color* holding dimmers) or
*Colour* keeps its name. Saving keeps the new layout; an older version of
qlcconsole opening such a show shows the same folders at the top level. The
Show Tree's Library uses the same folders.

### Palettes here and in the Show Tree

New, Duplicate, Delete and Move to folder of a palette are the same
operations as in the Show Tree's Library ([Palettes in the
Library](show-tree.md#palettes-in-the-library)), and each is one step on the
**one history** the two tabs share: **⌘Z** here (or the Show Tree's) takes
back whatever was done last — an edit in the outline or the Workbench, a
Bundle stamp, a palette made, renamed, filed or deleted in either tab, a
folder of palettes renamed, moved or deleted, or a Show Tree change — and
**⇧⌘Z** puts back what was undone last. Deleting a palette here clears it
from everything that uses it — scenes, effect slots and the Show Tree's cues
and looks, as the Library's Delete does — and one ⌘Z brings it back with its
id, in every one of them.
The **Edit** menu's Undo / Redo name the step. Effect design, `.qxfx` files
and Bundles stay here.

## Building a look, step by step

1. Open the **Build** tab.
2. If you don't have any palettes yet, switch to **Palettes**, right-click
   the list and pick a type — Color, Dimmer, Pan/Tilt, Aim, Beam, Gobo, Shutter,
   Effect or Formation. (Strobing is an [effect](effects.md#dimmer).) It opens straight into the Look Editor for you to set its
   value; drag it into a folder afterward to file it.
3. Switch to **Scenes** and click a scene in the outline, or **+ Scene** to
   make one (it goes in the folder of the row selected; F2 names it). It
   loads in the Workbench.
4. **Drag a fixture group onto the scene's layer** to add it as a **dynamic**
   target — its membership is followed live, so adding a fixture to that
   group later pulls it into every scene using it. **Drag an individual
   fixture** instead for a **fixed** target with static membership.
5. **Drag a palette onto the layer** (switch to Palettes for the list: the
   Workbench stays as it is). Dropped on the scene's row, it becomes a base look (painted directly onto the targets). Dropped
   onto an Effect's row, a Color/Dimmer palette instead goes *under* it and
   belongs to that effect only — its colours, its level; the ones above
   every effect are the look's own and feed every effect that has none of
   its own. See [How a look stacks](effects.md#how-a-look-stacks).
6. Click a look's row to edit it in the Look Editor in the editor pane. Every edit
   there applies immediately; there's no separate "apply" step.
7. Reorder looks by dragging a look's row onto another in the same scene —
   the list is a stack read top to bottom, and the lower look wins on what
   two of them set (two Colours are colour 1 and colour 2 instead; see
   [How a look stacks](effects.md#how-a-look-stacks)). Right-click → **Move
   up / Move down** does the same a row at a time. Select rows and press ⌫
   to take them out of the scene.
8. Moving on to the next scene that uses the same group or look? Drag the
   row there (⌥ copies it).
9. Gathering scenes into a collection? **+ Scene ▸ New Collection** over the
   outline, then drag scenes onto its layers — or load one you have, and add
   an EFX or RGB Matrix on a layer's groups with **+ Effect ▾**
   ([The Workbench](#the-workbench)).
10. Save the workspace normally (⌘S).

If some of a scene's targets are still in the inventory (not patched), the
scene and the group show **⚠**, and the scene's page says so: they send no
DMX, and the look shows in the Lighting Studio and the Rig Overview only
until you patch them in the Fixture Manager.

A **Bundle** is a related, separate shortcut: a portable, shareable snapshot
of an ordered palette stack (no fixture targets attached). "Stamping" one
from the Bundles tab onto the selected scene replaces its whole look stack
in one action — handy for re-using a "look" across shows without re-dragging
every palette. A stamp is one step on the history (⌘Z).

## Transitions

A scene can arrive and leave as a **transition** rather than everything
fading together: a wipe across the stage, from the centre, a dissolve. The
row is under **Timing** on the scene's page:

**In:** [shape] [time]  **Out:** [shape] [time]  **Edge:** [%]

| Shape | What happens |
|---|---|
| **None (the scene's fade)** | No transition; the scene's own fade times apply. |
| **Fade** | Everything together over the time. |
| **Wipe to stage left / Wipe to stage right** | Across the stage. |
| **Wipe up / Wipe down** | By height. |
| **Wipe front to back / Wipe back to front** | Downstage to upstage, or the reverse. |
| **From the centre / To the centre** | Outward from, or inward to, the middle of the stage. |
| **Dissolve** | Heads in a fixed random order. |
| **Along each bar** | Pixel by pixel along every bar. |

Each head's moment comes from **where it is on stage** (its place in the
rig), so the rig needs to be laid out in Lighting Studio for wipes to mean
anything. **Edge** sets how soft the leading edge is: each head's own fade
as a share of the whole time — 100% and everything fades together, low and
it's a sharp line.

The **whole look** follows the transition, effects included, cell by cell.
Channels that can't fade (gobo, shutter and the like) switch when the
transition reaches them, not at the start.

Things to know:

- An active transition **replaces the scene's fade time**.
- It doesn't apply when the scene's tempo is **Beats**.
- If you change it while the scene is previewing, restart the scene to see
  the new one — the transition in is worked out when the scene starts.

## The inline Look Editor

![The Colour look editor: a colour picker, hue/saturation/value and RGB fields, and the R/G/B/W faders](../images/programming-tab-look-editor-color.png)

The editor shown depends on the selected look's palette type:

| Type | What you get |
|---|---|
| **Color** | A color-wheel picker, a grid of **stage-colour swatches** (below), and six numbered sliders (1 R · 2 G · 3 B · 4 White · 5 Amber · 6 UV — matching a physical-fader numbering convention). Amber/UV only appear if your target fixtures actually have those emitters. Fixtures with a colour wheel or a colour ring add a **Wheel / ring** list: *Nearest to the colour* (each wheel and ring takes its slot nearest the colour), or a slot by name — a ring's chase, which no colour can pick. See [Colour rings](show-tree.md#colour-rings). **Gel or K** takes a gel number or a white's temperature; see [Gels and whites by temperature](#gels-and-whites-by-temperature). |
| **Dimmer** | A gradient bar marked with the fixture's actual intensity capability regions (e.g. strobe bands), with a live capability-name readout. |
| **Pan/Tilt** | An XY pad plus Home/Down/Front/Left/Right preset buttons — the same raw pan/tilt pair applied to every target, regardless of where it's physically rigged. |
| **Aim** | A combo box listing your **Stage Targets** instead of raw angles — each fixture's actual pan/tilt is computed from its rig position, so fixtures in different spots converge on the same point. Needs fixtures placed in Lighting Studio first. On an **Area**, the page shows how the lights cover it (a plan and *Covers 82% of Chorus*) and a **Point at the centre** tick. See [Stage Targets](stage-targets.md) and [Area targets](stage-targets.md#area-targets). |
| **Beam** | Focus / Frost / Iris sliders. |
| **Gobo / Shutter** | A slider plus a picker of the target fixture's actual named capabilities, with thumbnail previews. |
| **Strobe** | A single rate slider (0–100%). Only an older show has these: a new strobe is the [Strobe effect](effects.md#dimmer), which works on lights with no strobe channel too. |
| **Effect** | The **effect browser** (below), a dynamically-built parameter panel, and Save/Export/Import for sharing `.qxfx` effect files. |
| **Formation** | A line aim's **Spread**, **Grouping** and **Cross**, each ticked to set it or left unticked so it comes from elsewhere, and a **preview**: the order strip and the plan view on a line and lights you pick there. See [Formation palettes](#formation-palettes). |

**The swatch grid is the stage colours, not Qt's generic basics.** Forty-eight
of them, by their common names: Flesh and three more skin tones (Pale, Warm,
Deep), Blacklight, Congo Blue, Cool and Warm Fluorescent, Tungsten 3200K,
Daylight 5600K, Candle, Sodium and Mercury Vapour, Moonlight, Lavender,
Amber, Straw, Bastard Amber, Surprise Pink, the primaries, and more. They are
LED renditions, so judge by eye on the rig. **Hover a swatch** for its name and
hex; **hover the colour field** for the nearest named colour (*≈ Flesh*). A
line under the picker always names the nearest colour to the one chosen.
**Blacklight** also sets the **UV** slider where the fixtures have a UV emitter
(on RGB-only fixtures it plays as a deep violet). The same grid opens from
every colour button elsewhere (palette editor, swatch buttons).

### Gels and whites by temperature

**Use it:** type a gel's number or a white's temperature in **Gel or K** on
the colour page: `L201`, `Lee 201`, `R80`, `G480`, `E201` or `3200K`. The
list under the field finds a gel by its name as you type (*lavender*). The
look takes the gel's colour, is named after it (*L201 Full C.T. Blue*,
*3200 K*) and remembers it.

**Shape it:** **Swatch Book…** opens the books (Lee, Rosco, GAM, Rosco
E-Colour+, about 950 gels) and **Whites by temperature** (2700 K to
6500 K), each gel as a swatch with its number and name; search by either.

**What the lights do with it:** each light makes the gel with the LEDs it
has. An RGB par mixes it from red, green and blue; an RGBW, RGBA, RGBAW,
RGBAL or six-colour head uses its white, amber, lime, cyan and indigo too,
as bright as that head can make the colour, so a 3200 K white on an RGBA par
uses its amber and a daylight white on an RGBW par its white LED. A gel's
colour is what it makes of a **tungsten** lamp, as a gel on a conventional
does (Full C.T. Blue is a daylight white, not a blue). A colour the LEDs
can't reach (a deep Congo Blue on most pars) keeps its hue, as near as they
come. A white-only head, a colour wheel and CMY take the swatch, as for any
colour. Under the field a note says when the gel is a white (*about 5600 K*).

Picking a colour with the picker, a swatch or the sliders afterwards makes it
a plain colour again. **Tune it:** on the Show Tree command line,
`Specials colour L201`, `Front colour 3200K` (one palette per gel, found
again however it is typed).

The gel data is the MIT-licensed `lighting_filters` dataset (measured under
illuminant A); see `resources/colorfilters/GELS-LICENSE.txt`.

The colour page never overlaps itself: if the panel is too narrow to hold the
picker and sliders side by side, the sliders move under the picker, and if it
is still too small the page scrolls.

Every type except Effect also shows a per-look **Fade in / Fade out**
override (leave at "step" to inherit the scene or chaser's own timing). A
scene [transition](#transitions), when set, takes the place of the scene's
fade. **More Fade Settings ▸** beside it has the look's **Delay** (how long
it waits before it fades in) and its **Curve** (Straight, Smooth, Ease in,
Ease out, or the one of the cue that plays the scene); the number on the row
is how many of the two are set. What they do:
[Fade curves and delays](show-tree.md#fade-curves-and-delays).

### Formation palettes

A **Formation** is a line aim's shape without the line: Spread (−5 … +5),
Grouping (each light, pairs, threes, fours, halves) and Cross (groups swap
sides, or each group flips), any of them. One *Pairs crossed* works with
every line target, stacked with whatever Aim palette a layer uses (see
[Line aims](show-tree.md#line-aims) for how it resolves).

- **Make one:** Palettes → right-click → **New Formation**, or type
  `palette formation "Pairs crossed" spread 0 group pairs cross mirror`.
  It is filed, renamed, duplicated, moved and deleted like any palette.
  Or build the look in the Show Tree on a layer (or cue) and keep it:
  **Save as Formation…** on its Spread / Grouping / Cross **⋯**
  ([Formation palettes](show-tree.md#formation-palettes)).
- **Set it:** tick **Spread**, **Grouping** or **Cross** to set it; untick it
  and the Formation leaves it to the cue's formation, else the Aim look's
  own. Each change is one undo step, and every cue using the Formation
  changes with it.
- **See it:** under the settings, pick a **Line** and tick **groups**
  (several make one formation, numbered by where the lights hang, as a
  cue-wide aim does) or **fixtures one by one**. The order strip and the
  plan view show where each light lands, each group in its own colour and
  crossed lights as crossing lines (see
  [Reading the strip and the plan](stage-targets.md#reading-the-strip-and-the-plan)).
  The show's areas are drawn under it, outlined and named.
- **What it starts on.** Until you pick, it shows the show's first line
  target and the groups the show most often aims at it, and says so above
  the strip: *"Showing AT-W-ALL (aimed at Line 1 in cue 1.1.1 Verse)."*.
  **Show none** clears it; tick anything and the note goes.
- **The preview is only to look.** It is drawn on the page and nothing
  plays on stage, as in Blind. The pick is not saved in the palette, the
  show or the undo history, and changing it doesn't mark the show changed.
  It is remembered per palette until you quit, so flipping between
  Formations keeps each one's preview.

### The name follows the value

When a look's name says its value, changing the value changes the name to
match. Pick a darker red on a look called "Red" and it becomes "Dark Red";
the **Name** field updates as you drag. Only the part of the name that says
the value changes. Anything you or the show's convention put around it
stays, and the look stays in its folder:

| Before | Value changed to | After |
|---|---|---|
| Red | a dark red | Dark Red |
| Act2 Red | a dark red | Act2 Dark Red |
| 02-01 Red Wash | a dark red | 02-01 Dark Red Wash |
| Intensity 45% | 60% | Intensity 60% |
| Verse Intensity 45% | full | Verse Full |
| Strobe 40% | 70% | Strobe 70% |
| Act2 Open (shutter) | Closed | Act2 Closed |
| Crimson Tide | anything | Crimson Tide (yours: never changed) |

Colour names come from a table of colours with light and dark variants,
such as Red, Dark Red, Light Red, Amber, Warm White, Flesh and UV. A colour word
the old value was close to also counts, so a "Blue" named by an older
version follows too. A look still called **New Color** (or **New Dimmer**)
is named after its value. If at least two other looks of that type in the
same folder share a naming pattern ("Act2 Red", "Act2 Blue"), the new one
follows it ("Act2 Amber").

The value change and the rename are **one Undo step**, and a drag counts as
one step. Undo puts back both the value and the name. Every colour and level
change in the Workbench is a step, a cue's own one-off values too: one press
of the mouse is one step however long you drag, and two clicks are two.

If the editor is showing a palette that isn't in the scene selected in the
outline, the scene **tries it on**: it plays on top of the look's own
palettes so you can see it on the rig, but it's never saved into the look.
The editor says "Trying it on “&lt;look&gt;” — not saved into it"; drag the
palette onto the look to keep it. With no look open it says "Not in a look".

![The Look Editor on an Effect look](../images/programming-tab-look-editor-effect.png)

1. **Change Effect…** opens the effect browser (below).
2. **Spread** — how the effect is spread across the heads
   ([Spread](effects.md#spread)).
3. **Timing** — the tab for how it runs: **Speed**, the speed master it runs on
   ([Speed masters](effects.md#speed-masters)), **Runs** (Loop, Once, N
   times), **At the end** and **Length**
   ([How many times it runs](effects.md#how-many-times-it-runs)). **Shape**,
   the other tab, is what it looks like.

### The effect browser

![The effect browser](../images/programming-tab-effect-browser.png)

1. **Search effects…** — every category at once.
2. **The tabs**, by what an effect does: Recent, Color, Intensity, Pixels, Movement, Beam, Spread, Nature, Sound & MIDI, Lasers, RGB Matrix, Other, Tests, WLED. A tab only shows when it has an effect for the fixtures you are working on.
3. **The effects**, each with a live preview; the one picked is playing.
4. **What the picked effect does**, what it works with and its settings.
5. **Done** keeps it; **Cancel** puts back what the look had.

An Effect look picks its effect from a browser rather than a dropdown. The
browser is a **window of its own**, so once an effect is picked its
settings have the look editor's whole width. Over the settings, one line
names the effect, with **Change Effect…** to open the browser again:

- **Every effect you pick plays at once**, with its own settings, so the
  rig shows it while you browse; the **arrow keys** step through the list,
  playing each as they go.
- **Done** (or Enter, or closing the window) keeps what is picked;
  **Cancel** (or Esc) puts back the effect the look had — its settings and
  name too.
- A new effect look, with nothing picked yet, opens the browser by itself.
- The window remembers where you put it.

- A **Search effects…** box searches every category at once, whichever tab
  is open. It finds what you mean as well as what an effect is called:
  *breathe* finds the pulses and glows, *circle* finds Orbit and Stage
  Shape as well as Circles, *sky* the sun, moon and aurora effects, *candle*
  the flickers. A preset is also found by the effect it is made from
  (*dimmer phaser* lists Breathe).
- **Intent chips** above the list, **Fire · Candle · Breathe · Chase ·
  Strobe · Circle · Sweep · Sky**, list every effect that fits the idea,
  whichever tab is open; hover a chip for when to use it. One chip at a time:
  click it again to let go. A chip and a search word work together.
- **Built-in · Mine · This show** filter by where an effect came from
  ([Where an effect came from](effects.md#where-an-effect-came-from)).
  With none on, everything is listed; turn some on to list only those,
  from every tab. A **mine** mark shows an effect you saved on this
  computer; the palette mark shows one of the show's effect palettes.
- Tabs: **Recent**, **Color**, **Intensity**, **Pixels**, **Movement**, **Beam**, **Spread**, **Nature**, **Sound & MIDI**, **Lasers**, **RGB Matrix**, **Other**, **Tests** and **WLED**, by what an effect does (the test patterns last, and only with **Show All Effects** on). Recent is remembered between sessions.
- **The list fits the look's fixtures.** Once the look has fixtures or
  groups, the browser lists only the effects that run on them, in the tabs
  and in search: WLED's own effects, and the "WLED …" ports of them, only where a WLED device is among them,
  position effects for pan/tilt heads, gobo effects for a gobo wheel, zoom
  and iris effects for fixtures that have them, matrix effects for a grid
  of heads (a pixel bar, or several fixtures together), colour effects for
  colour mixing, and the intensity effects for a dimmer. A mixed set fits an
  effect if any of it does -- hover the row for "Runs on 6 of 10
  fixtures". A look with no fixtures yet lists everything.
- **Show All Effects** (top right, once the look has fixtures) lists the
  rest too, greyed, with the reason on hover ("Needs a gobo wheel; none of
  these fixtures has one"). It starts off every time. The effect a look
  already runs is always listed and selected, with that reason under the
  list if it doesn't fit; nothing is changed for you.
- Each row shows the effect's name, what it does, and a live preview of
  what it does:
  - a **colour or dimmer** effect: a strip of 16 lights running it (amber
    and UV in their own colours, a shutter strobe blinking);
  - a **position** effect: where the heads point — the shape it traces (a
    diamond, an orbit, a figure 8, Stage Shape's outline round its target)
    as a faint line, every head as a dot along it, four of them bright —
    zoomed to fit its movement. One that only follows a joystick (a
    follow-spot) is shown being steered;
  - a **gobo, iris or zoom** effect: a row of beams seen end-on — their
    gobo pattern, or their size opening and closing.

  Presets sit under the effect they're built from.

Three effects are called fire-something:

- **Fire** is the RGB Matrix flame, rising from the lowest heads on stage
  (its Orientation setting flips it).
- **Firelight** is the per-fixture flicker. (Older looks that used it keep
  it.)
- **Fire Spread** sets the stage alight from one point, the look's Aim
  target, and burns with Firelight's flicker once the fire reaches each
  head (see [Fire Spread](effects.md#fire-spread)).

RGB Matrix scripts that share a name with an effect script are listed as
"&lt;name&gt; (RGB Matrix)" — Confetti, Lightning, Meteor, Plasma.

Settings come in a few shapes: a slider for a number, a list for a choice,
a pad for a drawn path, a compass for a direction, and — for an effect
that shows words — a **text box**. What you type is taken as you type it,
so the rig shows it as you go.

#### Text

**Text** puts words on a pixel grid — the look's group as laid out in its
head layout: a run of LED strips, a matrix. It is not the WLED text (that
one is drawn by the WLED device); this works on anything whose pixels are
heads. Settings:

- **text** — the words, in a 5 × 7 font covering every printable
  character. The grid needs to be 7 pixels tall for a whole letter.
- **style** — **Scroll** brings the text in from the right and out past the
  left, round and round; **Still** holds it in the middle.
- **speed** (pixels a second, scrolling), **size** (pixels per dot of a
  letter, 1–4, for a big matrix), **level**.
- **mirror** / **flip** — if it reads backwards or upside down, the strips
  count from the other end or the rows the other way up.

The letters are drawn in the look's **first colour**, over its **second**
when the look has one (otherwise the background is left as the rest of the
look sets it).

(The RGB Matrix's own **Text** algorithm, in its editor in the Workbench, gained a
**Centered** animation style too: the whole text still, centred across and
down, the X/Y offsets nudging it.)

#### Step Test Pattern

A diagnostic card for LED-strip steps whose fixtures are named the usual
way — front strips **"&lt;step&gt; #&lt;n&gt;"** ("DS1 #3": step DS1, its
third strip) and top bars **"&lt;step&gt;t&lt;n&gt;"** ("CS2t1"). On every
step's front:

- strip *n* lights its first *n* LEDs white, so the order of the strips
  and the end each counts from can be read;
- the last LED of every strip is white, so a strip's length can be checked;
- from the 10th LED, one vertical line per step number (DS1 one, CS3
  three), every other LED — **blue for DS, green for CS, red for US**;
- the step's **name** in the middle, white, and beside it a **spinner** as
  tall as the step going round once a second — if it stops, the output has
  frozen.

On every top bar a dim blue dot runs back and forth over the colour
pixels. If a name reads backwards, the strips count from the other end:
turn on **mirror**. Which strip is the top row comes from the strips'
heights on the rig (highest first), else their numbers.

**Effects on a big rig.** An effect's script is handed every head of every
fixture each tick; that list is now kept between ticks and only what
changed is updated, so a rig of 96 strips × 64 pixels costs about 8 ms a
tick in a release build (it was 68). Renaming or moving a fixture shows up
on the next tick.

An effect run across two or more groups is laid out **as the rig stands on
stage**: one grid with every head where the Lighting Studio draws it — across is
stage left to right, up is height (or upstage, when everything is at one
height). A sine over the towers, bars and steps then moves across the stage
as one, instead of group by group. An effect on a single group still uses
that group's own layout.

### WLED effects

Picking an effect from the **WLED** tab has the WLED fixtures in the look
run it **on the device itself**: they're sent the effect, its speed,
intensity, palette and option, the look's three colours and the look's
dimmer. Every other fixture in the look runs qlcconsole's own port of that
effect where one exists — 160 of them, every 1D effect WLED has: Android, Aurora, Blends, Blink, Blink Rainbow, Bouncing Balls, Bpm, Breathe, Candle, Candle Multi, Chase, Chase 2, Chase 3, Chase Flash, Chase Flash Rnd, Chase Rainbow, Chase Random, Chunchun, Color Clouds, Colorful, Colorloop, Colortwinkles, Colorwaves, Dancing Shadows, Dissolve, Dissolve Rnd, Drip, Dynamic, Dynamic Smooth, Fade, Fairy, Fairytwinkle, Fill Noise, Fire 2012, Fire Flicker, Fireworks, Fireworks 1D, Fireworks Starburst, Flow, Flow Stripe, Glitter, Gradient, Halloween Eyes, Heartbeat, Hyper Sparkle, ICU, Juggle, Lake, Lighthouse, Lightning, Loading, Meteor, Meteor Smooth, Multi Comet, Noise 1, Noise 2, Noise 3, Noise 4, Noise Pal, Oscillate, Pacifica, PacMan, Palette, Percent, Perlin Move, Phased, Phased Noise, Plasma, Police, Popcorn, Pride 2015, PS 1D Balance, PS Chase, PS Dancing Shadows, PS DripDrop, PS Fire 1D, PS Fireworks 1D, PS Hourglass, PS Pinball, PS Sparkler, PS Spray 1D, PS Springy, PS Starburst, Railway, Rain, Rainbow, Rainbow Runner, Random Colors, Ripple, Ripple Rainbow, Rolling Balls, Running, Running Dual, Saw, Scan, Scan Dual, Scanner, Scanner Dual, Shimmer, Sine, Sinelon, Sinelon Dual, Sinelon Rainbow, Solid, Solid Glitter, Solid Pattern, Solid Pattern Tri, Sparkle, Sparkle Dark, Sparkle+, Spots, Spots Fade, Stream, Stream 2, Strobe, Strobe Mega, Strobe Rainbow, Sunrise, Sweep, Sweep Random, Tetrix, Theater, Theater Rainbow, Traffic Light, Tri Fade, Tri Wipe, TV Simulator, Twinkle, Twinklecat, Twinklefox, Twinkleup, Two Areas, Two Dots, Washing Machine, Wavesins, Wipe, Wipe Random; and, following the audio input (Inputs/Outputs; with none they rest, dark), the sound-reactive DJ Light, Freqmap, Freqpixels, Freqwave, Gravcenter, Gravcentric, Gravfreq, Gravimeter, Juggles, Matripix, Midnoise, Noisefire, Noisemeter, Noisemove, Plasmoid, PS GEQ 1D, PS Sonic Boom, PS Sonic Stream, Puddlepeak, Puddles, Ripple Peak, Rocktaves, Waterfall — written from what each does on a device (not from WLED's
code), so they look the same on the WLED fixtures and the rest.
Hyper Sparkle, Police and Two Areas are WLED's older names, offered when a
device's firmware still lists them. WLED's 2D effects, and Copy Segment,
Image and Slow Transition (which need the device's other segments, its
stored images or its colour history), run on WLED devices only.

**Palette strips.** An effect's **palette** is picked by name, and each name
has a strip of the colours that palette would use, in the list and on the
closed box. The strips come from the WLED itself: the first time a WLED
answers, its palettes (names and colours) are read once and kept by its
hardware address, so they match its firmware and work with the device off.
A show with no WLED kept yet (or one that has never answered) shows WLED's
built-in palettes. The palettes that follow the effect's colours (Color 1,
Colors 1&2, Color Gradient, Colors Only) are drawn in the look's own
colours 1 to 3, and change as you change them; Random Cycle is drawn as a
soft rainbow, as it is a different set of colours every time.

**Runs** and **At the end** apply on the device too. Once runs WLED's
effect for one run's Length (Fireworks Starburst keeps launching bursts
until then), then Release lets go and Hold freezes the WLED on its frame.
Only a WLED connected as Network (WLED) can freeze; over Art-Net or E1.31
it keeps running. See [How many times it runs](effects.md#how-many-times-it-runs).

A look on a WLED that sets no WLED effect (a Colour look, or a dimmer and
a colour) puts the WLED on **Solid** in that colour. The effect from an
earlier cue doesn't stay on once its look has gone.

A WLED effect with no port runs on a WLED device and nowhere else, so the
browser only offers it when the look's targets include a WLED device;
otherwise the WLED tab lists just the ported ones. (An effect the look
already runs stays listed either way.)

The WLED list comes from a WLED fixture in the show, or from the installed
WLED fixture definition if there isn't one.

Red warning text appears if a look's type has no matching channel on any of
its targets (e.g. a Gobo look applied to fixtures with no gobo wheel), and —
for Aim looks specifically — the outline marks with ⚠ (hover for which)
the fixtures that physically **can't reach** the point they're aimed at (see
[Stage Targets](stage-targets.md#reachability)).

## Encoder banks (a MIDI controller turns the selection)

A MIDI controller with **endless encoders** (a Behringer X-Touch Mini, a
Midi Fighter Twister, the knobs of an APC40) can turn what Build has
selected, so the hands stay on the knobs and the eyes on the stage. One row
of eight encoders reaches five **banks** of attributes:

| Bank | Encoders |
|---|---|
| Intensity | Intensity |
| Colour | Hue, Saturation, Red, Green, Blue, White, Amber, UV |
| Position | Pan, Tilt |
| Beam | Zoom, Focus, Iris, Frost, Strobe, Shutter |
| Gobo / prism | Gobo, Gobo rotation, Prism, Prism rotation |

- **Set it up** in **Connections ▸ Devices ▸ Show control & sync ▸ Control
  Map ▸ Encoder bank**: pick the controller (or a generic one by how it
  counts: two's complement, binary offset, sign-magnitude), its input
  universe, and **Learn Encoder 1…** for a controller that is not listed.
  **Learn More…** learns the rest the same way: press or turn the control
  and it is set as the pushes (encoder 1's), the next-bank or previous-bank
  button, the first of the bank buttons (the next four follow it, and their
  lamps share the same numbers), or the rings (turn encoder 1: its ring is
  lit on that same number, as on an X-Touch Mini; a controller whose rings
  are on other numbers needs its preset). *Forget…* clears all of those but
  the encoders.
  If a knob runs backwards or jumps, change **Encoders** (the way it says
  which way it turned) or tick **Reverse**. The setting is saved with the
  show, in the Control Map.
- **A button steps the banks** (or one button a bank, where the controller
  has them); the controller's lamps show the bank. The line under the
  Workbench's title says which bank, which encoders have something to turn
  and what the last turn did.
- **Push** an encoder and turn it for a **fine** step; a **tap** on its
  push sends the attribute **home** (intensity and colours to 0, pan and
  tilt to the middle, the rest to the channel's default; hue to red,
  saturation to full).
- **The ring shows the value** of the encoder's attribute on the selection
  (and follows undo and a new selection), on controllers with a ring or LED
  feedback line patched.
- **On the Show Tree, a layer.** With a layer of a cue open in the Show
  Tree (Design), the encoders turn that layer instead: its intensity, pan
  and tilt, zoom and focus, and its colour and gobo palettes in steps. The
  change waits on stage until the board's **Record into Cue** (or **Update
  Cue**) keeps it ([Record into a cue from a board](control-surfaces.md#record-into-a-cue-from-a-board)).
- **It turns what you picked.** A look open in the Look Editor: the turn
  sets the control the look's own page has (a Dimmer look's bar, a Colour
  look's sliders, a Pan / tilt look's position, a Beam or Gobo look's
  sliders), exactly as a hand on it. A **Strobe** look takes the Beam
  bank's Strobe (its rate), a **Shutter** look its Shutter (open, closed,
  strobe: a turn is one range of the fixture's shutter); an **Aim at a
  line** takes Position's first encoder as its **Spread** (a tap is 0).
  An Aim at a single target, an effect or a Formation has nothing to turn
  and the line says so. Fixtures or a group picked under a scene: the turn
  moves the **channels of every selected fixture** from where each one is,
  in the scene (a fixture without that attribute is left alone).
- **A Show Tree cue's layer is turned through its looks.** The layer's own
  scene is baked from its looks, shared with every cue that plays the same
  and not saved, so the layer row refuses a turn ("a cue layer is made from
  its looks") instead of writing into it. Open one of its look rows (the
  Look Editor opens in the docked Workbench) and the encoders turn that
  look, as above.
- **Undo is one step per gesture.** Turns of one encoder within a moment of
  each other are one step on the shared history; another encoder is another
  step. Undo and Redo work from either tab.
- **If a look drives the channel** (the scene has a Dimmer look, say), a
  turn of the raw channel would show nothing: it is left alone and the line
  says so. Edit the look.
- **In Operate the encoders do not edit.** The show is running and a look
  about to be GOne is no place for a knob that was brushed; the line says
  "Encoders are off in Operate" and the banks still step. Switch to Design
  to edit. *(Decided, can change: Refine's quiet rule is for the one cue
  that runs, and an encoder has no cue to hold to.)*
- **Only while the Workbench is showing.** A hidden Build tab (or a Show
  Tree with the Workbench not docked) leaves the encoders alone and their
  rings dark.

The presets are the makers' factory layouts as documented, a starting
point to check on the unit (*decided, can change*): the X-Touch Mini in
standard mode, layer A, with its encoders set to **Relative 1** in the
X-Touch Editor; the Midi Fighter Twister in its 3FH/41H mode (its pushes and
side buttons are on MIDI channels 2 and 4, so patch the input in Omni
mode); the APC40's Device Control knobs, which send their position, so they
stop at the ends of their travel.

## Design vs. Operate mode

It follows the app's global Design/Operate mode:

- **Design mode**: what the Workbench has loaded plays live so you can see
  what you're building (**Stop** in its header holds it), and edits don't
  disturb a running show elsewhere.
- **Operate mode**: what is loaded stays off the stage, which keeps the show,
  until you click **Play Live**; the footer says *LIVE · Workbench* while it
  plays. Show-only fixtures (lasers, foggers) still wait for a GO.

The 2D Monitor plot, if open, stays in sync with the scene being edited.

## Saving your work

Ordinary look edits (color, dimmer, gradient, gobo, targets…) apply live —
there's nothing to "commit," just save the workspace as usual.

The one exception: dragging an Aim target's position or nudging a Pan/Tilt
palette with a joystick/HID controller in Design mode needs an explicit
**Save Positions** button (a two-click "arm, then confirm" action) before it
persists to the file — because that's the one edit path that isn't already
fully live.

**Snapshot** (toolbar button) is a different thing entirely: it bakes the
scene's *current live DMX output* into it as static values — useful for
capturing a look you built live on an external console.

The words this guide uses are in the [Glossary](glossary.md).
