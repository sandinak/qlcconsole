# Keyboard and mouse

On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift. The app defines each shortcut once, as Qt's Ctrl, and a Mac shows it as ⌘.

## Everywhere

The keys go to the page in front: after a show opens, a change of mode or a new tab, it has the keyboard, unless you had put it in a field there. The footer never takes it (its Grand Master moves with the mouse, the wheel and boards).

A ⌘ key held down does its job once, so ⌘1 or ⌘D held a moment too long makes one. Undo, Redo and the zooms go on while you hold them.

| Keys | Does |
|---|---|
| **F1** | Help on what you're looking at (the tab, window or editor in front); in the Show Tree's command line, every word it knows |
| ⌘N | **New, for the tab you are on**: see [What the New key adds](#what-the-new-key-adds). **Edit** names it first. It never starts a new show |
| ⇧⌘N | **New show** (File ▸ New), on every tab. It asks before it closes the show that is open, a saved one too |
| ⌘O / ⌘S | Open / Save workspace |
| ⇧⌘S | Save As (Ctrl+Shift+S on Windows and Linux too) |
| ⌘, | **[Settings…](settings.md)**: in the qlcconsole menu on a Mac, File elsewhere |
| ⇧⌘, | **Show Settings…** (File ▸ Show Settings…): Settings at what is saved with this show, such as opening in Operate, the PIN, Teaching, Hazards and Crew. In Operate, to read |
| ⌘F12 | Switch between **Design** and **Operate** |
| **Esc** | **Back out** of an editor to what was showing before: a palette opened from a list, a group's layout, the effect bench, a ▣ layer, the Workbench docked in the Show Tree, the Show Tree's Look Editor. What you changed stays changed. In a rename or another inline edit, Esc cancels just that edit; in a dialog it closes the dialog. Plain Esc stops nothing |
| ⌘⇧Esc on a Mac; **Ctrl+Shift+Backspace** on Windows and Linux | **Stop ALL Functions**: ALL OFF, as the desk's stop and the pad's (its arrow: fade 1/5/10/30 s and stop). Never greyed. Not Ctrl+Shift+Esc on Windows: that opens the Task Manager |
| ⌥⌘D | **Dump** the current DMX values into a function (Control ▸ Dump DMX Values to a Function; Ctrl+Alt+D on Windows and Linux). ⌘D is **Duplicate**, in every list ([Edit keys](#edit-keys-the-same-in-every-list)) |
| ⌘↩ / ⌘⇧↩ | **GO** / **Back** on the main cue list ([Show control](show-control.md#whats-next-and-go-from-anywhere)); with a [venue focus cue](focus-calls.md#a-venue-focus-cue-pre-show) waiting, ⌘↩ begins its calls instead (it is GO when there are none to begin) |
| ⌥⌘↩ / ⌥⌘⇧↩ | **Sub GO** / **Sub Back**: the next / previous [sub-cue](show-control.md#sub-cues) of the cue playing |
| ⇧⌘1 … ⇧⌘9, ⇧⌘0 | Bring forward the view's tabs, numbered as they are on screen (⇧⌘0 the tenth). qlcconsole: Connections, Fixtures, Lighting Studio, Show Tree, Shows (labelled Timeline), Virtual Console, **Run** (Simple Desk is not in this view; open it from Window) ([the Run tab](show-tree.md#the-run-tab)). Classic QLC+: Fixtures, Functions, Shows, Virtual Console, Simple Desk, Inputs/Outputs. Everything: Connections, Fixtures, Lighting Studio, Functions, Build, Show Tree, Timeline, Virtual Console, Simple Desk, Run. They renumber when the [view](getting-started.md#views) changes; a tab the view hides has no number in the Window menu, and choosing it switches to Everything |
| Space (in the Run tab) | **GO** for the list the Run tab plays |
| A key learned as a trigger | Fires its hit, cue, cue list or scene: in Operate, and in Design while armed (the Run tab's list, or selected in the Show Tree); never while you type or edit. In Design a letter or number typed in the Show Tree goes in its command line instead: an F key fires from there ([Keys on the computer keyboard](other-improvements.md#keys-on-the-computer-keyboard)) |
| ⇧⌘M | Lighting Studio |
| ⌥⌘F | **Quick Focus** (View ▸ Quick Focus…) |
| ⇧⌘R | **Rig Overview** — and again to close it when it's in front |
| ⌘I | **Why is this on?** for the light selected last (in the plot, the Rig Overview, the Fixture Manager or the Workbench): what sets it, or why it isn't on ([Troubleshooting](troubleshooting.md#why-is-this-light-on)) |
| ⌘W | Close the window in front: the Rig Overview, a structure's editor (as Cancel), a dialog. In the Classic Functions tab ⌘W is the Function Wizard |
| ⌘Q | Quit (Ctrl+Q on Windows and Linux) |
| ⌘M | Minimize |
| ⌃⌘F (also ⌘F11; Ctrl+F11 on Windows and Linux) | **Full Screen** (View ▸ Full Screen), and back |
| ⇧F1 | The stock QLC+ reference (online) |

**Right-click** a **tab** → **Open in Its Own Window**, or **Shift-click**
it, to break it out into its own window (or **Window ▸ Move … to Its Own
Window**). On a Mac, if the app isn't in front, the first click only brings
it forward — Shift-click again, or use the right-click menu, which works
either way; **Window ▸ Put Back in Main Window** returns
it. **Settings ▸ Appearance ▸ Shift-click a tab to open it in a window**
turns the Shift-click off, if it gets in the way.

### What the New key adds

**⌘N** (**Ctrl+N** on Windows and Linux) adds what the tab in front is for,
wherever in the tab you are:

| Tab | ⌘N adds |
|---|---|
| Connections | A universe |
| Fixtures | A fixture (**Add Fixture…**) |
| Lighting Studio | A target position, at the pointer |
| Show Tree | A cue after the selected one ([New here](show-tree.md#new-here)) |
| Timeline | A track, or a function on one (**Add a track…**) |
| Virtual Console | A button |
| Build | A scene, a palette or an effect, by the section ([New here](build.md#new-here)) |
| Functions | A scene |
| Run, Simple Desk | Nothing: the line at the bottom of the window says so |

In Operate, and where something is locked, the tabs that can't add then say
so at the bottom of the window. ⌘N was New show up to 0.6, and ⇧⌘N was New
here.

## Edit keys: the same in every list

The same keys do the same thing in the Show Tree, Build's Palettes,
Effects and Scenes, the Fixtures tab, Plot layers and the plot. The
menus are unchanged; the right-click menu has each one too.

| Keys | Does | Show Tree | Build (Palettes, Effects, Scenes) | Fixtures | Plot layers | The plot |
|---|---|---|---|---|---|---|
| ⌫ / Delete | Delete what's selected; ⌘Z brings it back | cue, layer (a list or production asks) | asks, naming where it's used | asks, naming the cues that use it (the toolbar's **Delete…**) | off the plot, as the plot; a layer row: the layer (its items go to Default) | **off the plot**: fixtures back to the Inventory (they stay in the show), a structure asks first; one ⌘Z puts it all back |
| F2 | Rename in place (Return too in the lists) | ✓ | ✓ | ✓ | ✓ | the selected item's row in Plot layers |
| ⌘C / ⌘V | Copy, then paste | cues, layers | palettes, scenes, effects (an effect palette, EFX or RGB Matrix) | a new fixture like each copied, in the Inventory; a group's copy | as the plot | trusses, decks, targets, scenery… |
| ⌘D | Duplicate | cues (on a layer, its cue) | palettes, scenes, effects | a new fixture like it, unpatched in the **Inventory**, named on (Front → Front #2); a group: a copy beside it | as the plot | 20 in on |
| ⌘F | To the search | the tree's search (**Search this tree…**); from the Library, its filter | Build's search | the fixture search | the tree's search | Plot layers' search |
| Esc | Back out first (the Workbench, the Look Editor, an assembly on the plot); with nothing to back out of, **let go of the selection** | ✓ | ✓ | ✓ | ✓ (the plot too) | ✓ |

**⌘F** in Connections goes to its search too.

**⌘D** is Duplicate and nothing else: in a list (or on the plot) with the
focus and something selected it duplicates; with nothing to duplicate it
does nothing. **Control ▸ Dump DMX Values to a Function** is **⌥⌘D**. In
Connections' Universes tab (at Advanced) **⌫ / Delete** removes the selected universe
(it asks first; **Undo Patch Change** brings it back) and ⌘D does nothing:
a universe is not duplicated.

Held down, **⌘D**, **⌘V** and **⌫ / Delete** act once.

## Lighting Studio (the plot)

| Keys / mouse | Does |
|---|---|
| Click / ⌘-click / ⇧-click | Select / add to or take from the selection |
| Drag | Move what's selected — **only moves** |
| **⇧ held as you drop** a fixture | Hang it on the truss or pipe, or stand it on the deck, it's over (outline turns green while it would) |
| Drag a mounted fixture | Nothing moves; the status line says what it is on. Move it in that feature's editor, or right-click ▸ **Unmount** |
| Double-click | Edit (a structure opens its editor; a fixture its properties) |
| Right-click | Everything else: Mount on (Truss / Boom / Hanger / Tower / Deck / Fountain), Unmount, Patch, Patch Others Like This, Rotate, groups, layers, Delete (asks first)… |
| ⇧-drag on empty canvas | Pan |
| ⇧-scroll | Zoom, centred on the pointer |
| ⌘A | Select all |
| ⌘C / ⌘V | Copy / paste trusses, decks, targets, scenery, towers, booms, stands and fountains; each brings the fixtures on it as new copies, and the paste asks: **Patch at next free addresses** (after the originals), **Leave unpatched** (**Patch Others Like This** addresses them later), **Without fixtures** or **Cancel**. The status line says what happened |
| ⌘D (on the plot, something selected) | Duplicate the selection 20 in on (a target keeps its kind, size and heights, numbered on: "Soloist 2") |
| ⌫ / Delete | Take the selection off the plot: fixtures back to the Inventory (still in the show), a structure or target asks first; one ⌘Z undoes it |
| F2 | Rename the selected item (its row in Plot layers) |
| ⌘F | To Plot layers' search |
| Esc | Out of an assembly first; then let go of the selection, lights picked in another view included |
| ⌘Z | Undo the last move, paste or edit |
| ⇧⌘Z | Do again what ⌘Z took back |
| ] / [ | Turn the selection 15° clockwise / anticlockwise |
| } / { | Turn it 1° |
| ⌘G / ⇧⌘G | New group of the selection (made at once, its name ready to type in Plot layers) / ungroup it |
| Pinch | Zoom |
| Click a footer box (View, Overlay) | Its next choice; its arrow lists them all |
| ⇧-drag / ⌥-drag a line target's handle | Keep it level or upright / extend an end along the line |

**In a structure's editor:** drag fixtures to place them, drag empty
canvas to pan (in 45°, to swing), scroll or pinch to zoom, ⌘- or ⇧-click
to add to the selection, double-click to edit, ⌘Z undoes the editor's
last change, a selected bar's ring rotates it (⇧ snaps to 15°), Return or
F2 renames a layer or group in its list. **⌘W closes it as Cancel**, putting back
everything it did.

**In Plot layers:** Return or F2 renames a row, Esc cancels; ⌥-click a
row's arrow opens or closes everything in it; drag a row to the line between
two others to change what draws on top; drag a
fixture's row onto a hanger, bar, tower or boom to hang it there. ⌫ takes
the selected items off the plot (a layer row: the layer goes, its items to
Default), ⌘D duplicates them, ⌘F goes to the search, Esc lets go of the
selection here and on the plot.

**In the Rig Overview / Angled view:** drag to swing, ⇧-drag to pan, scroll
or pinch to zoom, right-click a fixture for **Fixture Properties…** or
**LED Layout…**, ⇧⌘R or ⌘W to close.

**In Fixture Properties:** Ctrl+Tab and Ctrl+Shift+Tab go to the next and
previous tab (Fixture, Place, Aim & Beam); Esc cancels.

**Quick Focus** (⌘⌥F, or a tap of View + Menu on the controller in the Tools role) and **Venue
focus**: ] / [ (or Tab / ⇧Tab) next and previous light, arrows nudge 0.1°
(⇧ for 1°), + / − step size, , / . spot down / flood out (⇧ 5°), ; / '
softer / sharper, G one light or all, Return save (⇧Return save all),
Backspace revert (⇧Backspace every unsaved light), 0 zero, R the other
reference (in Venue focus R or T, the target page), PgDn / PgUp next /
previous focus call, U next unsaved, N how many unsaved, D mark dead, H
hold every light, W say the light (⇧W feedback), ⌘Z undo the last save,
Esc leave. See [Quick focus](lighting-studio.md#quick-focus) and
[Running venue focus](focus-calls.md#running-venue-focus).

**Focus this cue / Focus this look**: PgDn / PgUp layers, ] / [ (or
Tab / ⇧Tab) fixtures or groups, G scope, arrows move 1° (⇧ 5°), , / .
spot down / flood out, ; / ' softer / sharper, P the D-pad page, Return
keep (⇧Return keep in the cue it tracks from), S make that the rule,
Backspace back to the cue, 0 clear the exception, U next change not kept,
W say the light (⇧W feedback), H hold, ⌘Z undo, Esc leave. See
[Focus this cue](refine.md#changing-values).

## Build

Build is a tab of the Everything view; the qlcconsole view hides it.

| Keys / mouse | Does |
|---|---|
| Drag a group onto a scene (outline or Workbench) | Dynamic target (follows the group) |
| Drag a fixture onto a scene | Fixed target |
| Drag a palette onto a scene | Add it as a look |
| Drag a scene onto the Workbench's layers | Add it to the collection loaded |
| ⌫ on a Workbench layer | Take it out of the collection (the function stays) |
| Double-click a ▣ layer | Open it in the Workbench (↩ comes back) |
| **Esc** | Back out one level: a palette double-clicked open goes back to the page it covered (as its **↩ Back**), a group's layout to its scene (**← Back**), the effect bench to the scene it was opened from (asking first if the effect hasn't been kept), a ▣ layer to its collection (**↩**) ([Backing out](build.md#backing-out-esc)) |
| ⌘→ / ⌘← | Expand / collapse every row |
| ⌘Z / ⇧⌘Z | Undo / redo the last change, here or in the Show Tree (one history) |
| ⌘F | To Build's search (palettes, effects and scenes) |
| ⇧⌘L | Hide the Library under the lists, or show it again |
| ⌘N | New here: a scene in the selected folder; in the Workbench a scene layer (collection) or the next step (chaser); in Effects a new effect ([New here](build.md#new-here)) |
| Click a row (outline) | Load it in the Workbench |
| Double-click a palette / a group | The palette in the Look Editor / the group's head layout |
| **Return** (navigator / Workbench rows) | To the Workbench's layers / to the editor pane |
| **Return** / **F2** (Palettes, Effects, Groups &amp; fixtures) | Rename in place |
| ⌫ (Palettes, Effects) | Delete what's selected, asking first and saying where it's used |
| ⌘D (Palettes, Effects, Scenes) | Duplicate what's selected |
| ⌘C then ⌘V (Effects) | Copy the effect palette, EFX or RGB Matrix, then paste a copy |
| ⌫ (a look or target row) | Take it out of the scene; on a cue's value row in the Workbench, clear it |
| ⌥→ / ⌥← · ⌥-click a triangle | Open / close the row and everything under it |
| **⌥ held as you drop** rows | Copy instead of move |
| **Esc** (a step's Fade, Hold or Cue field) | Put back what the step has |
| ⇧↩ / ⌥↩ (in a note) | New line |
| ⌘X / ⌘C / ⌘V (chaser editor) | Cut / copy / paste steps |

## Show Tree

| Keys / mouse | Does |
|---|---|
| Drag from the Library onto a cue, a layer, or the page | One layer on everything dropped; onto a layer, added to it ([Adding layers](show-tree.md#adding-layers)) |
| **⌥ held as you drop** groups | A layer for each group (an older show's set: each member) |
| **⇧ held as you drop** groups on a layer | A child layer on them ([Child layers](show-tree.md#child-layers)) |
| Drop below the tree's last row | A new layer in the selected cue |
| **Return** / double-click (in the Library) | What is selected there goes to the tree's selection, as a drop would ([Adding layers](show-tree.md#adding-layers)) |
| **⌘F** | To **Search this tree…** above the tree: type, ↑ ↓ move through the matches, Return selects one, Esc puts the tree back ([Searching the tree](show-tree.md#searching-the-tree)) |
| **⇧⌘L** | Hide the Library, or show it again ([Hiding the Library](show-tree.md#hiding-the-library)) |
| **⌘F** in the Library, or **/** in the tree | To the Library's filter; type, then Return adds the first match |
| **Return** / **F2** (in the tree) | Rename the row in place ([Renaming](show-tree.md#renaming)) |
| **⌘N** | A new cue after the selected one (a layer or a sub-cue selected too), a cue list in a production, a hit in the Hits ([New here](show-tree.md#new-here)) |
| **⌘C** / **⌘V** / **⌘D** (in the tree) | Copy cues or layers / paste after (into) the selected cue / duplicate |
| ⌥-click **+ Layer** | A layer for each group selected in the Library |
| Drag cues up or down (before / after a row) | Move them there, renumbered for their place; with **⌥**, include it ([Reordering and numbering](show-tree.md#reordering-and-numbering)) |
| Delete / Backspace (in the tree) | Delete the selected cue or layer (a list or production asks first; in Operate everything does, and Space or Return there means **Cancel**) |
| A letter or number (in the tree or the Library), or **:** (in the tree) | To the command line at the bottom, with what you typed in it; in Operate only **:** ([One keyboard](show-tree.md#one-keyboard-for-the-tree-and-the-line)) |
| **Esc** (in the command line) | Close the help, then back to the tree |
| **Esc** (anywhere else in the tab) | The Workbench docked: back out a level, then **↩ Show Tree**. Otherwise the Look Editor under the page closes (**↩ Back** on it does the same). Nothing to back out of: the tree (or the Library) lets go of its selection |
| **Tab** / **⇧Tab** (in the command line) | List what can come next and complete the word; again, the next / the one before ([Tab completion](show-tree.md#tab-completion)) |
| `help` / `?` (in the command line) | Every word, or `help <word>` with examples |
| `cd` / `ls` / `.` (in the command line) | Go to a production, cue list, song, cue or layer, by its name, number or path; list what is there; open it in the tree ([Where the line is](show-tree.md#where-the-line-is)) |
| ↑ / ↓ (in the tree or the command line) | Move the tree's selection, with a command half typed too |
| **⇧↑** / **⇧↓** (in the tree) | Select several |
| **Return** (in a field of the page) | Take the value, and back to the tree |
| ← / → (in the tree, or the command line with nothing typed) | Close / open the row. From the line ← stops at the cue |
| **⌥↑** / **⌥↓** (in the tree or the command line), or **⇧↑** / **⇧↓** (in the command line) | Earlier / later commands; a half-typed line comes back with **⌥↓** |
| **Ctrl+U**, **Ctrl+A** / **Ctrl+E**, **Ctrl+W**, **Ctrl+Y**, **Ctrl+R**… (in the command line; Ctrl on a Mac too, not ⌘) | A terminal's keys: clear, start / end, cut a word, put back, find an earlier command. On from the start on a Mac; elsewhere, and for **vi** keys as well, turn them on in Settings ▸ Editing ([Editing the line](show-tree.md#editing-the-line)) |
| ⌘Z / ⇧⌘Z | Undo / Redo in the tree. In the command line: your typing, or with nothing typed the last change to the tree |
| **⌘R** (Show Tree) | Replay the cue selected from the end of the cue before |
| **⌘/** (in the tree) | Skip the selected cues, or put them back |
| **⌘↑** / **⌘↓** (in the tree) | Move the selected cues, or hits, up or down one place, in Design ([Reordering and numbering](show-tree.md#reordering-and-numbering)) |
| **⌘]** / **⌘[** (in the tree) | The selected cues become sub-cues of the first of them (one: of the cue before) / the selected sub-cues become main cues after their cue ([Sub-cue ↔ main cue](show-tree.md#sub-cue--main-cue)) |
| **⌥↩** (Library) | A layer for each group selected |
| **⌘D** (Library) | Duplicate the selected palettes (one: the copy opens to edit) or reusable cue; one ⌘Z undoes it |
| ↓ / Esc (Library filter) | Into the list / back to the tree |
| **F2** / ⌫ (Library) | Rename / delete the palette or folder |
| **?** typed first, or **F1** (command line) | Every word, with examples |
| **Esc** (a cue's fade, hold or wait) | Put the cue's own time back |
| Return / Esc (the Level… / Colour… strip) | Apply / cancel |
| Click a cue (Run tab) | Operate: pick it; Design: LOAD it and show it |
| **Enter** / **Load**, or a cue number + Enter (Run tab) | LOAD the picked (or typed) cue |
| Click a cue (Cue Runner widget) / double-click (both) | LOAD it / jump to it now (in Operate a double-click only LOADs it; GO plays it) |

## Connections

| Keys | Does |
|---|---|
| ⌘N | Add a universe |
| ⌫ / Delete | Delete the selected universe (Universes tab, at Advanced; asks first) |
| ⌘Z | Undo the last patch change (**Undo Patch Change**; Devices or Universes) |
| Double-click a universe | Its connection window: protocol, interface, port, input and feedback ([Editing a connection](connections.md#editing-a-connection)) |
| ⌘-click universes, then right-click | Retarget them, or set their transmit mode, all at once |

## Fixtures

| Keys | Does |
|---|---|
| **Return** / **F2** | Rename the selected fixture, group, group folder or universe in place; Esc cancels ([Layout](fixture-manager.md#layout)) |
| ⌘F | To the fixture search |
| Double-click | A group opens its grid editor, a fixture its properties, a folder renames |
| ⌫ / Delete | Delete the selected fixtures or groups: asks first, naming the cues that use them (as the toolbar's **Delete…**); ⌘Z brings them back |
| ⌘D | Duplicate: a new fixture like each selected one, unpatched in the **Inventory**, named on (Front → Front #2); a group, a copy of it in the same folder |
| ⌘C then ⌘V | The same, from what was copied |
| Esc | Let go of the selection |
| ⌘Z | Undo the rig's last change: a delete, a Patch dialog **Apply**, **Return to Inventory…**, properties, renames, plot symbols, output rules, a duplicate, a new group |
| ⇧⌘Z | Do again what ⌘Z took back |
| Drag fixtures or a group onto a universe | The **Patch** dialog, packed into that universe, to review and apply |

## Build ▸ Scenes (what the Functions window had)

| Keys | Does |
|---|---|
| ⌘1 … ⌘9 | New scene, chaser, sequence, EFX, collection, RGB matrix, script, audio, video (with the Scenes section focused) |
| ⌘C then ⌘V, or ⌘D | Duplicate (the Functions window's Clone) |
| ⌫ / Delete | Delete |
| F2 | Rename |
| Esc | Let go of the selection (after the Workbench has backed out) |
| ⌥→ / ⌥← | Next / previous fixture tab in a scene editor |

The Function Wizard and the startup function are on **+ Scene ▾**; a new
folder is **+ Scene ▾ → New scene in a new folder…**.

## Shows (timeline)

| Keys | Does |
|---|---|
| Space | Play / stop: the play chip (it says which); a Stop stops the songs too |
| ⌘Space | Stop; the playhead stays where it is (Return goes back to 0) |
| Return (timeline focused) | The playhead to the start; a playing show plays on from there |
| C (timeline focused) | Cycle (A-B repeat) on / off |
| ⌥← / ⌥→ (timeline focused) | The playhead to the previous / next marker (Alt+Left / Alt+Right on Windows and Linux); just after a marker, ⌥← goes to the one before it |
| Double-click a marker | The playhead to the marker (rename: right-click it ▸ Rename Marker…) |
| Shift-drag on the time ruler | Set the cycle's A and B, and turn it on |
| ⌘H | New show |
| ⌘N | Add a track or an existing function |
| ⌘E | New sequence (**Edit ▸ New audio** and **New video** have no key: ⌘A is Select all, ⌘D Duplicate) |
| ⌘D | Duplicate (**Edit ▸ Duplicate**, anywhere on the page): the selected clip again right after itself, else the selected track again as a new track; nothing selected, nothing. One ⌘Z takes it back |
| ⌘A | Select all: every clip on the timeline (**Edit ▸ Select All**, anywhere on the page; a text field keeps its own) |
| ⌘C / ⌘V / Delete | Copy (one clip) / paste / delete (every selected clip, one ⌘Z back) |
| ⌘G | Snap to grid |
| ⌘→ / ⌘← | Zoom the timeline in / out about the playhead (Ctrl+Right / Ctrl+Left on Windows and Linux) |
| ⌥-scroll | Zoom in / out about the pointer (Alt-scroll on Windows and Linux); a trackpad pinch does the same |
| ⌘T | Start time and duration of the clip |
| ⌘K | Lock item |
| ⌘Z | Undo |
| ⌘L | Change the item's colour |

## Functions (Classic QLC+ and Everything)

| Keys | Does |
|---|---|
| ⌘1 … ⌘9 | New scene, chaser, sequence, EFX, collection, RGB matrix, script, audio, video |
| ⌘L | New folder |
| ⌘W | Function Wizard |
| ⌘C | Clone |
| Delete | Delete |
| ⌘A | Select all |

## Virtual Console (Design mode)

| Keys | Does |
|---|---|
| ⇧⌘B / G / U / I / K / D / X / C / F / O / L / A / T / N | Add a button, button matrix (grid), slider (⇧⌘U: ⇧⌘S is Save As), slider matrix, knob, speed dial, XY pad, cue list, frame, solo frame, label, audio triggers, clock, animation |
| ⌘X / ⌘C / ⌘V / Delete | Cut / copy / paste / delete widgets |
| ⌘E | Widget properties |
| ⇧B / ⇧I / ⇧F / ⇧O | Background colour / image, foreground colour, font (⇧⌥ resets) |
| ⇧S / ⇧R / ⇧⌥S | Sunken / raised / no frame |
| ⇧C / ⇧⌥C | Choose a button's icon / no icon |
| ⇧↑ / ⇧↓ | Raise / lower |
| ⌘F | To **Search this console…** in the tab's tools, in Operate too ([Finding a control by name](other-improvements.md#finding-a-control-by-name)) |
| Drag a Cue Runner's dotted bars | Its buttons' height; GO's share of the row ([the Cue Runner widget](show-tree.md#the-cue-runner-vc-widget)) |

## Control Surfaces window

| Keys | Does |
|---|---|
| ⌘F | To **Search the boards' jobs…** at the top of the window ([Finding a job on a board](control-surfaces.md#finding-a-job-on-a-board)) |
