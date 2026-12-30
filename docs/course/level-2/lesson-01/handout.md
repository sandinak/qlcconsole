---
title: "2.1 Student handout"
parent: "Lesson 2.1 — Tracking and Block"
grand_parent: "Level 2 — Intermediate"
nav_order: 2
---

# Lesson 2.1 — Tracking and Block

**Student handout**

## Why this matters

A cue is a change the audience feels
([Lesson 0.1](../../level-0/lesson-01/handout.md)), and a cue list only
writes the changes: whatever a cue doesn't change stays on. That is how
designers think about a song, but what stays on has to be what you
meant. A colour that belongs to the verse and bleeds into the chorus
blurs the contrast between sections
([Lesson 0.5](../../level-0/lesson-05/handout.md)); a stab of light on an
accent has to be gone on the next beat
([Lesson 0.6](../../level-0/lesson-06/handout.md)); a solo needs a clean
start. Today you decide, cue by cue, what carries on.

## Today you will

- read what tracks into a cue, and from where;
- let a layer go when its cue ends (**Release**);
- add a one-beat flash that doesn't carry on (**Cue-only**), and see why
  the Solo is a **Block** cue.

## Words for today

| Word | Means |
|---|---|
| **Tracking** | A light keeps its state into the following cues until a cue changes it. A tracked layer shows grey (⤳) with the cue it came from. |
| **S / T / R / M** | The tree's columns on a cue: **S** the layers it sets, **T** the layers tracking in, **R** the layers it releases; **M** its mode (**B** Block, **C** Cue-only, blank for Track). |
| **Tracked in** | On a cue's page: each layer tracking in, where from, and its values. |
| **Next cue receives** | On a cue's page: what the next cue starts from. |
| **Release** | Ticked on a layer: the layer leaves when its cue is left, back to the base cue, else dark. |
| **Cue-only** | A cue mode: the cue starts from the one before, but its changes don't pass on. For a moment that's there and gone. |
| **Block** | A cue mode: the cue starts from nothing, only its own layers. A **hard start**. |
| **Base cue** | The cue a released layer goes back to (extension). |

## Part 1 — Design it (on paper, everyone)

The director watched a run of the song and gave two notes:

1. *"In the chorus, the lavender step tops muddy the magenta. Lavender is
   the verse's colour."*
2. *"On the last word of the chorus, flash the riser tops white for one
   beat, then the scream."*

| Cue | When | Why (feel) | Lights |
|---|---|---|---|
| 1.0.1 Verse *(change)* | First words | | **StepTops** released when the verse ends |
| 1.0.2.5 Flash *(new)* | Last word of the chorus | | **Cue-only**. **StepTops**: White, Full |

What should the scream look like: with the white flash still on, or
without it? Why? ______________________

## Part 2 — Build it (at the laptop)

Roles: **Driver** (mouse), **Navigator** (reads each step aloud and checks
*You should see*), **Designer** (holds this sheet, watches the stage).
Switch roles after each part.

**On Windows or Linux:** where it says ⌘, press **Ctrl**.

### Get ready

1. Open qlcconsole, choose **File → Open** and open
   `lesson-2-1-start.qlcc` (where Level 1 finished).
2. Click the **Show Tree** tab (⇧⌘4) and open **View → Rig Overview**
   (⇧⌘R) beside it.

### Read the chorus

3. Click **1.0.2 Chorus**.
   - *You should see:* under it, the Steps (its own layer) and four grey
     ⤳ rows: TrussC-RGB and AT-Spots from **1.0.0**, StepTops and
     AT-W-ALL from **1.0.1**. On its row, **1** under **S** and **4**
     under **T**: the chorus sets one layer, four track in. The step tops are still
     lavender on stage.

![What tracks into the chorus](../../images/lesson-2-1/chorus-tracking.png)

   **(1)** the chorus sets 1 layer, 4 track in, and **(2)** the grey
   rows on its page.

4. Click the **Tracking** tab on the chorus's page (it reads
   **Tracking · 4**: four layers carried in).
   - *You should see:* **Tracked in**, each grey layer with where it came
     from and its values, and **Next cue receives**: all five layers.

![Tracked in and Next cue receives](../../images/lesson-2-1/chorus-receives.png)

5. Look at **1.0.4 Solo**'s row.
   - *You should see:* **B** under **M**, and nothing under **T**: a
     **Block** cue starts from nothing, so nothing tracks into it. It's a
     hard start (you made it in Lesson 1.3).

**Why is that light on?** On a tracking show a light can be on because of
a cue three cues back. Don't guess: ask. Right-click a step top in the
Lighting Studio ▸ **Why is this on?** The top line names the cue and
layer that set it and where the level tracked in from (*tracked from cue
1.0.1 Verse*); click it to go there. Tick **Plain words** and the window
adds a sentence per group, such as *The Front Wash is at 70 % because cue
1.0.1 Verse set it, and nothing later changed it*. Read that first, then
the lines under it.

### Note 1: let the lavender go

6. Click **1.0.1 Verse**, then its **StepTops** row (the white one, not
   grey).
7. In the **This cue:** strip, tick **Release**: after this cue the layer
   lets go, back to the base cue, else dark.
   - *You should see:* the row over the command line says **Also changed 2
     other cues** (hold the mouse on it: the chorus and the scream), and the
     verse's row reads **1** under **S**, **2** under **T** and **1** under
     **R**: it sets AT-W-ALL, the cyc and the spots track in, and it
     releases the step tops.

![Release on the verse's step tops](../../images/lesson-2-1/release.png)

   **(1)** Release and **(2)** the verse's S, T, R.

8. Click **1.0.2 Chorus**.
   - *You should see:* no grey StepTops row, **3** under **T**, and the
     step tops dark on stage: the magenta steps stand alone.

![The chorus, step tops released](../../images/lesson-2-1/rig-chorus-released.png)

Not sure why a light is dark? Right-click a step top ▸ **Why is this
on?** A dark light lists why it isn't on first: here *layer StepTops was
released leaving cue 1.0.1 Verse*.

### Note 2: a flash for one beat

9. With **1.0.2 Chorus** selected, click **+ Cue**, type `Flash` and
   press **Return**.
   - *You should see:* **1.0.2.5 Flash** between the chorus and the
     scream (a point cue, Lesson 1.5).
10. Drag **StepTops** (Groups → Steps) onto the cue's page, then drag
    **White** and **Full** onto its row.
    - *You should see:* the riser tops white.
11. On the Flash's page (**Tracking** tab), set **Mode** to **Cue-only**.
    - *You should see:* **C** under **M**, and over the command line
      **Also changed 1.0.3 Scream**. **Next cue receives** begins *what
      this cue started from (it is cue-only)*, with no StepTops in it.

![The flash, cue-only](../../images/lesson-2-1/flash-cue.png)

   **(1)** Mode: Cue-only and **(2)** C in the tree's M column.

![The flash on stage](../../images/lesson-2-1/rig-flash.png)

12. Click **1.0.3 Scream**.
    - *You should see:* no grey StepTops row (**4** under **T**), and the
      step tops dark in the scream: the flash was there for its cue only.

### Save

13. Save with **File → Save As** → `Lesson2-1-yourname.qlcc` in
    **Documents → qlcconsole**.

## Stuck?

| Problem | Try |
|---|---|
| There's no Release box | You clicked a grey row in the chorus. Click **1.0.1 Verse**, then its own StepTops row. |
| The new cue is 1.0.3.5 | You had the Scream selected. Undo (⌘Z), click **1.0.2 Chorus**, then **+ Cue**. |
| The scream still has white step tops | Set the Flash's **Mode** to **Cue-only**. |
| The step tops are dark in the flash too | Drop **White** and **Full** on the Flash's StepTops row, not beside it on the page. |
| Something else went wrong | Undo (⌘Z) one step at a time. |

## Done early? (Extension)

**A base cue.** Released layers go back to the **base cue**, or dark if
it doesn't light them.

1. Click **1.0.0 Pose**. Drag **StepTops** onto its page, then
   **Blue** and **10%** onto its row.
2. On the Pose's page (**Tracking** tab), tick **The list's base cue (released layers go
   back to it)**. The Pose's row shows **base** under **F**.
3. Click **1.0.1 Verse** and read **Next cue receives**: *StepTops (Blue,
   10%) — back to the base*. Click **1.0.2 Chorus**: the step tops glow a
   dim blue instead of going dark.
4. Which do you prefer under the magenta chorus: dark, or a dim blue
   glow? Why?

**Ask the light.** Which lights are on in the chorus, and which cue is
holding them? Click **1.0.2 Chorus**, right-click a light of **AT-W-ALL** in
the Rig Overview → **Why is this on?** (or select it and press ⌘I).

1. Read the top line: it names cue **1.0.1 Verse**, and the layer
   AT-W-ALL, though the Chorus is the cue on the rig.
2. Why is the verse's layer still lighting the faces in the chorus? Which
   of the two kinds of cue in this lesson would have switched it off?
