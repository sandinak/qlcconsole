---
title: "2.4 Student handout"
parent: "Lesson 2.4 — Effects: sparkle and wave"
grand_parent: "Level 2 — Intermediate"
nav_order: 2
---

# Lesson 2.4 — Effects: sparkle and wave

**Student handout**

## Why this matters

Movement is one of the four things light can do
([Lesson 0.2](../../level-0/lesson-02/handout.md)), and moving light pulls
the eye ([Lesson 0.4](../../level-0/lesson-04/handout.md)). In a dance
break the music is at its most energetic: light that sparkles and
travels matches it and builds to the peak
([Lesson 0.6](../../level-0/lesson-06/handout.md)). The same effect in a
verse would pull focus from the story. And effects are eye candy: they
go on the scenery, never at the cost of light on the singers.

## Today you will

- light the dance break: steps, step tops and truss boxes;
- make two **effect palettes** of the song's own;
- put a **sparkle** on the steps with **its own colour**, and a **wave**
  on the truss boxes.

## Words for today

| Word | Means |
|---|---|
| **Effect** | A pattern that moves through the lights: a sparkle, a wave, a chase. In the Show Tree, an effect palette dropped on a layer. |
| **Effect palette** | A palette that plays an effect. Made with **+ Palette → Effect**, which opens the **effect designer**: the effect is picked in the **effect browser** and kept with **Save in This Show…**. |
| **Sparkle** | Pixels flash and fade at random, like glitter. |
| **Wave** | Brightness that travels across the lights (here, *Rainbow* with one colour: it sweeps that colour across them). |
| **Finish** | On an early GO, the wave already crossing the stage runs out to its last light while the next cue starts. |
| **Its own colour** | A colour that belongs to the effect only: the sparkle glints white while the steps stay in the chorus colour. |
| **Eye candy** | Light that looks good on its own (moving scenery, sparkle) but doesn't light the people. |

## Part 1 — Design it (on paper, everyone)

After the bridge, the band kicks in and the choir dances.

| Cue | When | Why (feel) | Lights |
|---|---|---|---|
| 1.0.6 Dance Break *(new)* | The band kicks in | | **Block**. **Steps**: Chorus Colour, Full, **Step Sparkle** in White. **StepTops**: Blue, 25% (still). **TrussW-RGB**: Blue, Full, **Truss Wave** |

Which lights move, and which stay still? Why? ______________________

## Part 2 — Build it (at the laptop)

Roles: **Driver** (mouse), **Navigator** (reads each step aloud and checks
*You should see*), **Designer** (holds this sheet, watches the stage).
Switch roles after each part.

**On Windows or Linux:** where it says ⌘, press **Ctrl**.

### Get ready

1. Open qlcconsole, choose **File → Open** and open
   `lesson-2-4-start.qlcc` (where Lesson 2.3 finished).
2. Click the **Show Tree** tab (⇧⌘4) and open **View → Rig Overview**
   (⇧⌘R) beside it.

### The dance break, still

3. Click **1.0.5 Bridge**, then **+ Cue**, type `Dance Break` and press
   **Return**. On its **Tracking** tab set **Mode** to **Block**.
4. Drag **Steps** onto the cue's page, then **Chorus Colour** and **Full**
   onto its row.
5. Drag **StepTops** onto the cue's page, then **Blue** and **25%**.
6. Drag **TrussW-RGB** onto the cue's page, then **Blue** and **Full**.
   - *You should see:* the steps violet, the step tops dim blue, the
     truss boxes blue. Nothing moves yet.

![The dance break, still](../../images/lesson-2-4/rig-dance-still.png)

### A sparkle on the steps

7. In the Library, click the folder **Palettes → Colour → 01-Everybody
   Scream**, so the new effect goes in the song's folder. Then click
   **+ Palette → Effect**.
   - *You should see:* the **effect designer** fill the page's place —
     the browser down one side, the effect's settings beside it. Nothing
     has been made yet.
8. Click **Try on** and pick **Steps**, so it plays on the steps. In the
   browser's search box type `Sparkle`, then click **Sparkle · Dimmer**.
   - *You should see:* the steps twinkle **now**, before the effect has a
     name or a home.

![The effect designer](../../images/lesson-2-4/effect-picker.png)

   **(1)** search, **(2)** the effect, **(3)** Try on, **(4)** Save in
   This Show.

   The browser's **Built-in · Mine · This show** buttons narrow the list
   by where an effect came from: shipped with qlcconsole, saved on this
   computer, or one of this show's own effect palettes. A grey
   **based on Sparkle** line says what yours was made from.

9. Click **Save in This Show…**. It is filed in the song's folder, and its
   name opens in the Library: type `Step Sparkle` and press **Return**.
   Then **↩ Show Tree** — once to leave the designer, again to put the
   cue's page back.
10. Click **1.0.6 Dance Break**, then drag **Step Sparkle** onto the
    **Steps** row.
    - *You should see:* the steps twinkle in the cue, pixel by pixel.
11. Click the **Steps** row. On its **Dimmer effect** row, click
    **⋯ → Its Own Colour / Dimmer → White**.
    - *You should see:* the row reads **Step Sparkle in White**: white
      glints over the violet steps.

![The sparkle and its own colour](../../images/lesson-2-4/sparkle-row.png)

   **(1)** the effect row and **(2)** its ⋯.

The sparkle plays for as long as the cue does (**Runs: Loop**, on the **Timing** tab in the Look
Editor); **Once** or **N times** stop it after that many runs. A wave such
as Breathe runs whole breaths: on **Once** it rises, falls and stops on its
floor, and its **Length** is that one breath. If GO comes early, a wave
finishes while the next cue starts; a sparkle has no end, so it fades out
(try it in *Done early?*).

![The steps sparkle](../../images/lesson-2-4/rig-dance-sparkle.png)

### A wave on the trusses

12. Click the **01-Everybody Scream** folder in the Library again, then
    **+ Palette → Effect**.
13. **Try on**, pick **TrussW-RGB**; search `Rainbow` and click
    **Rainbow**. Then **Save in This Show…**, name it `Truss Wave` and
    press **Return**.
14. Click **1.0.6 Dance Break** and drag **Truss Wave** onto the
    **TrussW-RGB** row.
    - *You should see:* a wave of blue travels across the truss boxes.
      With one colour in the look, Rainbow sweeps that colour instead of
      the rainbow. The step tops stay still.

![The dance break](../../images/lesson-2-4/rig-dance-break.png)

15. **↩ Show Tree** until the cue's page is back.

### Save

16. Save with **File → Save As** → `Lesson2-4-yourname.qlcc` in
    **Documents → qlcconsole**.

## Stuck?

| Problem | Try |
|---|---|
| The browser shows nothing for your search | Clear the search box first: it keeps what you typed last time. |
| The new palette isn't in the song's folder | Click the folder in the Library before **+ Palette**. Or right-click it → **Move to Folder**. |
| No **Its Own Colour / Dimmer** in the menu | Use the ⋯ on the **Dimmer effect** row, not the Colour row. |
| Nothing twinkles in the designer | **Try on** has no lights picked: click it and pick **Steps**. |
| The steps don't twinkle in the cue | Drop Step Sparkle on the **Steps** row, not beside it on the page. |
| Something else went wrong | Undo (⌘Z) one step at a time. |

## Done early? (Extension)

**One effect over the whole stage.** An effect dropped on the cue, not
a layer, plays on every layer in it that has no effect of its own, and
each keeps its own level. A chase across the stage then reads as a chase.

1. In the song's folder, **+ Palette → Effect**; search `Color Chase`,
   click it, **Save in This Show…**; name it `Stage Chase`.
2. Click **1.0.2 Chorus** and drag **Stage Chase** onto the cue itself
   (its row in the tree), not a layer. The Dance Break's washes keep
   their own Truss Wave, so the chase would not reach them.
   - *You should see:* the hint "reaches 2 of 2 layers"; the colour runs
     box by box across the truss, and the steps move with it at their own
     levels.
3. Why would you keep this for the last chorus, not the verse?

The truss boxes' white pixels now light from a colour's white: drop
**TrussC-W** on the cue's page and **White** on its row, and the whole box
is lit, not only its RGB pixels.


**On the beat: a speed master.** An effect can run on a **speed
master**, so one tap moves everything on it together.

1. In the Library, right-click **Truss Wave** → **Edit Effect**: the
   designer opens on it.
2. Set **Speed** to **Main Speed**, then click **Update “Truss Wave”** —
   the designer works on a copy, and Update keeps it everywhere the effect
   plays.
3. Look at the footer: a **Main Speed 120** button appears, beside the
   Grand Master. The wave now counts in beats of that master.
4. Which effects in a show would you put on the same master, and why?

**A string that goes where the set goes.** A fairy string tied along a
railing or swagged over a doorway isn't a straight bar. If the plot draws
it as one, a chase that looks right on the plot runs the other way on
stage. Lay it where it really is, on a copy of your show, with any pixel
fixture:

1. Double-click it on the plot. Set **Pixel path** to **Free string
   (anchors)** and its **String length**.
2. Click **Add Anchor**, then click the plan where the string starts, each
   place it is tied, and where it ends. **Esc** ends.
3. Right-click an anchor → **Pin LED Here…** when you know which LED sits
   there. Which way does the wave run along it now?

**An effect fades with its cue.** Click **1.0.6 Dance Break** and select
the **Steps** layer. An effect made now fades in with its cue, and out with
the fade out of the cue that replaces it, while the layer's colour fades as
usual.

1. In the command line, type `Steps effect Step Sparkle fade atonce`: the
   sparkle starts and stops at full, whatever the cue's fades are.
2. Now `Steps effect Step Sparkle fade in 2 out 0.5`: its own times.
3. Back with `Steps effect Step Sparkle fade cue`. (The same three choices
   are in the effect row's **⋯ → Fade In / Out**.)
4. When would a sparkle that snaps on be right, and when would it be
   wrong? Think about the cue's fade.

**GO comes early.** The singer jumps in, and you press GO while a wave is
still crossing the stage. See what the wave does, on a copy of your show.

1. In the song's folder, **+ Palette → Effect**. **Try on**, pick
   **Steps**, search `Breathe` and click it.
2. On the **Shape** tab, under **Spread**, set the first box to **1** and
   change **In look order** to **Stage left to right**. On the **Timing**
   tab: **Runs** **Once**, **Length** **6**. **On the next GO** already says
   **Finish the wave**. **Save in This Show…** and name it `Step Wave`.
3. Click **1.0.6 Dance Break**, **+ Cue**, name it `Wave 1`, and set its
   **Mode** to **Block**. Drop **Steps**, then **Blue**, **Full** and **Step
   Wave** onto its row. Right-click the cue → **Duplicate**. It asks; choose
   **Duplicate** again, because the copy has to start the wave, not track
   it. Name the copy `Wave 2`.
4. On the **Run** tab, click `Wave 1` and press **GO**. Count to four, then
   press **GO** again.
   - *You should see:* the first wave carries on across the steps to the
     last light, while the second starts behind it on your GO.
5. **Edit Effect** on **Step Wave**, **Timing** tab: set **On the next
   GO** to **Start over**, then **Update “Step Wave”**. Play the two cues again.
   - *You should see:* the first wave is cut off, and only the second plays.

   ![The same two cues set each way](../../images/lesson-2-4/early-go-waves.png)

   This picture is of a wave that goes out from the center. Each row is one
   light. Find the GO. Which lights would the audience see go out?
6. Which one would you want under a ballad? Is there a moment where the cut
   is right?
7. Now think of the other effects. A sparkle has no last step, so it fades
   out. Heads that are sweeping go to where the next cue wants them. Why
   would it look wrong if they finished their sweep first?
