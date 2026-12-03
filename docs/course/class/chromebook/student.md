---
layout: student
title: "Editing on a Chromebook"
permalink: /class/chromebook/
nav_exclude: true
search_exclude: true
today: "The school Chromebooks can't run qlcconsole. The web editor opens the same show file in the browser, so you can patch, group, build cues and edit palettes at your desk, then finish on the lab computer."
---

## Why

The cue list, the groups, the palettes and the patch are paperwork: they
are decisions about what the show does, and they take the time. Light is
the part that needs the lab computer: seeing the stage, playing a cue,
checking a fade. The web editor does the paperwork on a Chromebook and
saves the same `.qlcc` file the app opens, so lab time goes to looking at
light.

It never plays a cue and never sends DMX. If a step says *Run tab*,
*Rig Overview* or *GO*, that step is for the lab computer.

## Edit a show

1. Copy the lesson's show first. In the **Files** app, copy
   `lesson-1-2-start.qlcc` and rename the copy `Lesson1-2-yourname.qlcc`.
   The web editor saves into the file you open, so open your copy, never
   the course file.
2. Open the web editor: **https://qlcconsole.org/edit/** in Chrome.
3. **Open show…** and choose your copy. The page lists what is in it:
   fixtures, groups, palettes, cue lists, cues. The file stays on your
   Chromebook; nothing is uploaded.
4. Work in the tabs: **Patch**, **Groups**, **Cues**, **Palettes**.
   **Undo** and **Redo** (**Ctrl+Z**, **Ctrl+Shift+Z**) go back through
   the last steps you made on any tab.

   ![The Cues tab: a cue list with its cues](../../images/web-editor/cues-list.png)

5. **Save** (**Ctrl+S**). Chrome asks once whether the page may change the
   file: allow it. If it downloads a copy instead, the copy is in
   **Downloads** (a second save may add *(1)* to its name): rename it to
   your file name before you hand it in.

The title bar says **(changed)** until you save.

## Finish on the lab computer

1. Open your file in qlcconsole: **File ▸ Open**, **Ctrl+O**, or
   double-click it.
2. The footer reads **Cues edited on the web were rebuilt. Save to keep
   them.** That is expected. The page changes the cue list; the app
   builds what the cues play from it, once, as it opens the file. Press
   **Ctrl+S**.
3. Open the **Show Tree** tab and play your cues in the **Run** tab with
   **GO**, as the lesson says.

How the file gets from the Chromebook to the lab computer is in
[Install qlcconsole](../install/) under *Your shows*: the school drive, a USB
stick or an email to yourself. Ask your teacher which one the class uses.

## What the web editor does

| Tab | You can |
|---|---|
| **Patch** | Search the fixture library, pick a mode, add a fixture at the next free address, move or rename one, remove one. It says why before **Add** works if two fixtures overlap. |
| **Groups** | Make a group (a folder like `Front/Spots` is optional), add and order its fixtures, rename, delete. |
| **Cues** | Make cue lists and cues, number and name them, set fade in, fade out, hold and notes, put a group and a colour, level, position or shutter palette on a layer, set a layer to **Release**. |
| **Palettes** | Make a colour, dimmer, shutter, pan/tilt or aim palette, change its value, rename it, file it in a folder. |

## What stays in the app

| You need | Why it is not here |
|---|---|
| Playing a cue, GO, the Run tab, the Rig Overview | The page has no stage and sends no light. |
| Effect, gobo, zoom, beam, strobe and formation palettes | You can see them, not change them. |
| Block and Cue-only modes, tracking, sub-cues, hits, child layers, group sets | The app works these out from the cue list. |
| Deleting a cue that sub-cues or a song start point to | The page says so and changes nothing. |
| The first Production and cue list in an empty show | The page shows *Make one in the app first*. |
| Patch dialog (moving a block), patch list, labels, the DMX map | Lesson 3.1 does these in the app. |

If the page says a change is *the app's*, it has not touched the file.
Do that step on the lab computer.
