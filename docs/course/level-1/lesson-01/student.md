---
layout: student
lesson: "Lesson 1.1"
title: "From a song to cues"
permalink: /class/1-1/
nav_exclude: true
search_exclude: true
today: "Program the first three cues of \"Everybody Scream\" in the Show Tree and play them with **GO**."
solo: "Be all three roles: read a step out loud, do it, then look at the stage before the next one."
next: 1-2
next_title: "Lesson 1.2: Colour and intensity tell the mood"
files: [lesson-1-1-start.qlcc, lesson-1-1-web-start.qlcc]
app: true
web: true
words:
  - term: Cue
    means: "A planned lighting change, tied to a moment in the song. It has a number (1.0.0, 1.0.1…) and a name."
  - term: Cue list
    means: "The show's cues, in order. GO plays one list, top to bottom. Ours is called *01-Everybody Scream*, after its song."
  - term: Production
    means: "The whole show: every cue list in it."
  - term: Group
    means: "A named set of lights used together, like *Steps* or *TrussC-RGB* (the truss pixels that light the cyc)."
  - term: Layer
    means: "One group doing one thing in a cue: \"TrussC-RGB, Blue, Full\"."
  - term: Palette
    means: "A saved colour or level, like *Blue* or *Half*, that you drag onto a layer."
  - term: Cyc
    means: "The white cloth across the back of the stage, lit with colour. Said \"sike\"."
  - term: Tracking
    means: "A light holds its state into the next cues until a cue changes it."
  - term: GO
    means: "Plays the next cue."
---

## Why

A song has sections, and each should feel different
([Lesson 0.5](../0-5/)). A cue is how that change reaches the stage, and
each cue is built in layers, one group doing one job
([Lesson 0.3](../0-3/)). Today's three cues are the first three rows of
a song map.

## The plan

Fill in **Why** on paper first: what should the audience feel?

| Cue | When | Why | Lights |
|---|---|---|---|
| 1.0.0 Pose | Before the first note | | TrussC-RGB: Blue, Full |
| 1.0.1 Verse | First words | | StepTops: Warm White, 75% |
| 1.0.2 Chorus | First chorus | | Steps: Magenta, Full |

Roles: **Driver** (mouse), **Navigator** (reads each step), **Designer**
(watches the stage). Switch after each cue.

## Steps

1. Open qlcconsole: **File ▸ Open** → `lesson-1-1-start.qlcc`.

   {% include inapp.html do="Open a show" path="File ▸ Open" mac="⌘O" win="Ctrl+O" see="**File ▸ Open Recent** lists the shows you've opened lately." %}

2. Save it under your name now, so your work goes in your own file:
   **File ▸ Save As** → `Lesson01-yourname.qlcc`.

   {% include inapp.html do="Save under a new name" path="File ▸ Save As…" see="Type the name, click **Save**. The window title shows the new name; the lesson file stays as it came." %}

3. Click the **Show Tree** tab (⇧⌘4).
4. **View ▸ Rig Overview** (⇧⌘R), beside the Show Tree. The footer reads
   *No outputs: preview only*: expected in class.

   ![The Show Tree tab](../../images/lesson-1-1/showtree-tab.png)

5. **+ Production**, type `Spring Show`, **OK**.
6. **+ Cue List**, type `01-Everybody Scream`, **OK**.
7. **+ Cue**. Its **Name** box is ready: type `Pose`, press **Return**.
   The tree reads **1.0.0 Pose**.

   {% include inapp.html do="Add a second song later" path="+ Section" see="GO plays one list, so a second song goes in this one, as a **section** with numbers of its own (2.0.0…). Don't make a second list. Lesson 3.8 does it." %}

8. In the Library, open **All → Groups → Trusses** and drag
   **TrussC-RGB** onto the dashed box under **Layers**, right under the
   name (at Student the page keeps its other settings behind **More Cue
   Settings**). The note in the top bar says where the drop lands: read
   it before you let go.

   ![Dragging a group onto the cue](../../images/lesson-1-1/drop-group.png)

   {% include inapp.html do="Undo a mistake" path="Edit ▸ Undo" mac="⌘Z" win="Ctrl+Z" see="**⇧⌘Z** (Ctrl+Shift+Z) redoes. Edit ▸ Undo names the step it will undo." %}

9. From **Palettes → Colour**, drag **Blue** onto the TrussC-RGB row;
   from **Dimmer**, drag **Full** onto it. The cyc turns blue. Always give
   a layer a colour *and* a level.

   ![Colour and level on the layer](../../images/lesson-1-1/drop-palettes.png)

10. **+ Cue**, `Verse`, **Return**. The grey row is the cyc, tracked from
    Pose.
11. From **Groups → Steps**, drag **StepTops** onto the dashed box, then
    **Warm White** and **75%** onto its row.

    ![The verse: a tracked row and a new layer](../../images/lesson-1-1/tracked-row.png)

12. **+ Cue**, `Chorus`, **Return**.
13. Drag **Steps** onto the dashed box, then **Magenta** and **Full** onto
    its row.
14. Click the **Run** tab (⇧⌘7) and press **GO** (or Space) three times.
    If a line offers **Switch to Operate**, close it with **×**.

    ![The Run tab](../../images/lesson-1-1/run-tab.png)

15. Save: **⌘S**.

    {% include inapp.html do="Save your work" path="File ▸ Save" mac="⌘S" win="Ctrl+S" see="The footer, bottom right, goes from **● Unsaved changes** to **✓ Saved**." %}

| Pose | Verse | Chorus |
|---|---|---|
| ![Pose](../../images/lesson-1-1/rig-pose.png) | ![Verse](../../images/lesson-1-1/rig-verse.png) | ![Chorus](../../images/lesson-1-1/rig-chorus.png) |

**Stuck?** Dropped in the wrong cue: **⌘Z**, click the right cue, drag
again. Can't find a palette: type its name in **Filter the Library**.
Stage dark: select a **cue** in the tree.

## Quicker next time

Once you know where things go, the buttons are the slow part. **⌘N**
(Ctrl+N) makes the next thing for where you are: with a cue selected,
the next cue after it; with a cue list selected, a cue at its end. The new
row opens with its name ready to type. The **Edit** menu names what it
will make before you press it. It follows you to the other tabs: on
the Fixtures tab it adds a fixture, on the Timeline a track, in
Connections a universe. A new show is **⇧⌘N** (Ctrl+Shift+N), and it asks
before it closes yours.

Click **1.0.2 Chorus**, press **⌘N**, type `Button`, **Return**. Then
**⌘Z** twice: the name goes, then the cue.

## On a Chromebook

**No other computer?** Do the whole lesson in the
[practice version](../../web/): the same steps 5 to 14, with our stage and
GO in the browser. Then **Save to file**. (That file opens only in the
practice version.)

**With a computer that has the app to finish on:** use the web editor.
Why: the web editor builds the cues; the stage and GO are the lab
computer's. The page can't start a Production or a cue list, so steps 5
and 6 are already done in `lesson-1-1-web-start.qlcc` (download it above): it has
`Spring Show` and its list `01-Everybody Scream`. Follow
[Editing on a Chromebook](../chromebook/) to copy, open and save it.

The page is laid out like the app's **Show Tree** tab: the Library on
the left, the Show in the middle, the cue page on the right.

1. **Show Tree** tab. Click **01-Everybody Scream**, then **+ Cue**. In the
   cue page type `Pose` in **Name**. The page numbers it **1.0.0**.
2. **+ Layer** → **TrussC-RGB**. In the layer's **Colour** row click
   **Blue**; in **Dimmer**, **Full**.
3. **+ Cue**: `Verse`, **1.0.1**. **+ Layer** → **StepTops**, **Warm
   White**, **75%**.
4. **+ Cue**: `Chorus`, **1.0.2**. **+ Layer** → **Steps**, **Magenta**,
   **Full**.
5. **Save**. On the lab computer open the file, press **Ctrl+S** at the
   footer line, then do steps 14 and 15: **Run** tab, **GO** three times.

![A cue on its page: its layer, with a colour and a level](../../images/web-editor/cue-layer.png)

The grey tracked rows of steps 10 to 13 are not on the page: the app adds
them when it opens the file.

## Exit ticket

1. Explain what a **cue** is, as you would to someone new to the crew.
2. Cue 1.0.0 Pose has one **layer**. Write it the way the Show Tree shows
   it (group, colour, level).
3. You didn't touch the cyc in 1.0.1 Verse, yet it was still blue. Why?
4. Pick one cue. What should the audience feel, and how does the lighting
   get them there?

## At home

Do one:

- **App:** build the three cues again from `lesson-1-1-start.qlcc`
  without the pictures, then recolour every cue for a different story (a
  ballad, a horror number). Play them with GO and bring in
  `Lesson01-Home-yourname.qlcc`.
- **Browser:** the same in the practice version, then **Save to file** and
  hand the file in.
- **Paper:** a cue sheet of 3–5 cues for the first minute of a song you
  choose: when, what the audience should feel, and the lights (group:
  colour, level).
