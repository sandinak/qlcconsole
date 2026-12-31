---
layout: student
lesson: "Lesson 1.2"
title: "Colour and intensity tell the mood"
permalink: /class/1-2/
nav_exclude: true
search_exclude: true
today: "Make the verse cold and eerie by changing its look, and add a red **Scream** cue with a cue look."
next: 1-3
next_title: "Lesson 1.3: Direction: aim the light"
files: [lesson-1-2-start.qlcc]
app: true
words:
  - term: Warm / cool
    means: "Warm colours (amber, warm white, red) read as friendly or hot; cool ones (blue, lavender, cyan) as calm, cold or eerie."
  - term: Saturated / pale
    means: "Deep and strong (Red, Blue) / white mixed in, softer (Lavender)."
  - term: Contrast
    means: "How different two moments are. A dark verse makes the chorus feel bigger."
  - term: ⋯ (more)
    means: "The button at the end of each row on a layer's page, with the ways to change that row."
  - term: One-off value
    means: "A colour or level that isn't a palette, stored on one layer only."
  - term: Make reusable
    means: "Turns a one-off value into a palette you can use anywhere."
  - term: Cue look
    means: "A colour or level for the **whole cue**: it reaches every layer that doesn't set its own."
---

## Why

Colour and level are how the audience reads a moment's mood
([Lesson 0.4](../0-4/)). The director's note is about how the verse
feels; the fix is a change of colour and intensity, and the scream is a
hit ([Lesson 0.6](../0-6/)).

## The plan

The director: *"The verse is too cosy. Make it cold and a little eerie.
And when they scream, the whole stage goes red."* Fill in **Why** first.

| Cue | When | Why | Lights |
|---|---|---|---|
| 1.0.1 Verse *(change)* | First words | | StepTops: **Lavender, 40%** (was Warm White, 75%) |
| 1.0.3 Scream *(new)* | The first scream | | TrussW-RGB and Lanterns, whole cue: **Red, Full** |

Roles: Driver, Navigator, Designer. Switch after each part.

## Steps

1. **File ▸ Open** → `lesson-1-2-start.qlcc` (Pose, Verse and Chorus from
   Lesson 1.1).
2. Click the **Show Tree** tab (⇧⌘4); open **View ▸ Rig Overview** (⇧⌘R)
   beside it.
3. In the tree, click **1.0.1 Verse**.
4. On the page, click the **StepTops** row under **Layers**. Its own page
   opens, with a **Colour** row and a **Dimmer** row.

   ![The layer's page](../../images/lesson-1-2/layer-page.png)

5. On the **Colour** row: **⋯ → Set to → Lavender**. The row over the
   command line, at the bottom, says *Also changed 1.0.2 Chorus*: StepTops
   tracks into the chorus.
6. On the **Dimmer** row: **⋯ → Level…**, type **40**, click **Apply**.
   The row reads *40% · 1.0.1 Verse StepTops*: a one-off value.
7. Click **Make reusable**. 40% is now a palette in the Library.

   ![The level and Make reusable](../../images/lesson-1-2/make-reusable.png)

8. Press **⌘Z** (Edit ▸ Undo) three times (warm again), then **⇧⌘Z**
   (Edit ▸ Redo) three times (cool again).

   ![The cool verse](../../images/lesson-1-2/rig-verse-lavender.png)

9. Click **1.0.2 Chorus**, then **+ Cue**, type `Scream`, press **Return**.
10. Drag **TrussW-RGB** (Groups → Trusses) onto the cue's page (not
    onto a row), then **Lanterns** (Groups → Lanterns) the same way.
11. Drag **Red** onto the **cue's page itself**, not a row. The top bar
    reads *reaches 2 of 2 layers*.
12. Drag **Full** onto the cue's page the same way. Both rows read **Red,
    Full**; the stage floods red.

    ![The Scream's cue looks](../../images/lesson-1-2/cue-looks.png)

13. Click Pose, Verse, Chorus and Scream in turn. Is there real contrast
    between the verse and the chorus?
14. **File ▸ Save As** → `Lesson1-2-yourname.qlcc`.

**Stuck?** No ⋯ buttons: click the StepTops row first. Red went onto one
layer only: ⌘Z and drop it on the cue's page. Anything else: the app's
help covers the tab you're in.

{% include inapp.html do="Help on what you're looking at" path="Help ▸ qlcconsole Help" mac="F1" win="F1" see="It opens on the page for what you're looking at. On a Mac laptop, hold **fn** and press F1." %}

## The same keys everywhere

Changing a show is mostly copying, renaming and deleting, so the keys are
the same in every list: the Show Tree, the Library's palettes, the Fixtures
tab and Plot layers. Select a row, then:

| Key | Does |
|---|---|
| **F2**, **Return** | Renames it in the list |
| **⌘C**, **⌘V** | Copy it, paste it (Ctrl+C, Ctrl+V) |
| **⌘D** | Duplicates it |
| **Delete** (⌫) | Deletes it (**⌘Z** brings it back) |
| **⌘F** | Goes to the list's search box: type part of a name |
| **Esc** | Backs out of an editor to what was showing; with nothing to back out of, lets go of the selection |

Select **1.0.3 Scream** and press **⌘D**. In a tracking list it asks
first: **+ Cue (tracks)** makes a new cue that starts from the Scream,
**Duplicate** a copy that sets every value again. Pick **Duplicate**, then
**Delete** the copy.

In the Show Tree, **⌘X** cuts layers (nothing goes until you paste, and **⌘V** then moves them), and
**⌘C** with several cues selected (⌘-click) copies them all: **⌘V** puts them
after the selected cue, in order, even in another cue list. A whole cue
list copies the same way (Lesson 3.8).

## What did I change?

Before you save over a file, check what you are saving. Click **● Unsaved
changes** in the footer: the changes since the last save, newest first,
each cue or palette once, with how many edits. Double-click one to go to
it. **Save** and **Undo last** are in the same window.

## On a Chromebook

Why: a colour and a level are palettes, and the web editor edits palettes
and puts them on layers. Make **Lavender at 40%** there, see it play on
the lab computer. Copy and open your file as in
[Editing on a Chromebook](../chromebook/).

1. **Show Tree** tab. Above the Library, **+ Palette** → **Dimmer**. It
   opens on its page: type `Verse 40%` over its name and move the
   **Level** slider to **40 %**.

   ![A new dimmer palette set to 40 %](../../images/web-editor/palette.png)

2. In the Show, click **1.0.1 Verse**. In its layer's **Colour** row click
   **Lavender**: it takes the place of *Warm White*.
3. In the **Dimmer** row click **Verse 40%**.
4. Click **1.0.2 Chorus**, then **+ Cue**: `Scream`, **1.0.3**.
   **+ Layer** → **TrussW-RGB**, **Red** on **Colour**, **Full** on
   **Dimmer**.
5. **Save**. On the lab computer: open the file, **Ctrl+S**, then click
   Pose, Verse, Chorus and Scream and answer step 13.

**Undo** on the page takes the last step back, the same as **Ctrl+Z** in
the app. Step 7, **Make reusable**, is the page's **New palette**.

## Exit ticket

1. You changed the verse to **Lavender at 40%**. How does it feel now,
   and what makes it feel that way?
2. How do you change the colour of a layer you've already programmed?
3. After **Level… 40**, the row read *40% · 1.0.1 Verse StepTops*. What
   does that mean, and what does **Make reusable** do?
4. What is a **cue look**?

## At home

Do one:

- **App:** download [`lesson-1-2-finish.qlcc`](../../shows/lesson-1-2-finish.qlcc).
  New note from the director: *"Make the whole song happy and warm, like a
  party."* Rework every cue with **⋯ → Set to**, **⋯ → Level…** and cue
  looks; keep contrast between verse and chorus. Bring in
  `Lesson1-2-Home-yourname.qlcc`.
- **Paper:** design the verse twice, *eerie* and *happy*: for each, a
  group, a colour, a level and one sentence of why.
