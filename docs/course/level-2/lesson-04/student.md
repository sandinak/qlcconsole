---
layout: student
lesson: "Lesson 2.4"
title: "Effects: sparkle and wave"
permalink: /class/2-4/
nav_exclude: true
search_exclude: true
today: "Light the dance break with two effects of the song's own: a sparkle on the steps in its own colour, and a wave on the truss boxes."
next: 2-5
next_title: "Lesson 2.5: Moving lights and lines"
files: [lesson-2-4-start.qlcc]
app: true
words:
  - term: Effect palette
    means: "A palette that plays a moving pattern: **+ Palette → Effect**, then pick it in the effect browser."
  - term: Effect designer
    means: "Where an effect is made: the browser, its settings, and **Try on** to pick the lights it plays on while you shape it. **Save in This Show…** keeps it for the whole show."
  - term: Sparkle / wave
    means: "Pixels flash at random like glitter / brightness travels across the lights."
  - term: Finish
    means: "On an early GO, the wave already crossing the stage runs out to its last light while the next cue starts."
  - term: Based on
    means: "The grey line under an effect's name: the effect it was made from. Built-in effects come with qlcconsole, **Mine** are saved on this computer, **This show** are the show's own palettes."
  - term: Its own colour
    means: "A colour inside the effect only: white glints over violet steps."
  - term: Eye candy
    means: "Light that looks good but doesn't light the people. It goes on the scenery."
---

## Why

Movement is one of the four qualities of light ([Lesson 0.2](../0-2/))
and it pulls the eye ([Lesson 0.4](../0-4/)). The dance break is the
energy peak ([Lesson 0.6](../0-6/)): light that moves matches it. Effects
go on the scenery, never at the cost of light on the singers.

## The plan

| Cue | When | Why | Lights |
|---|---|---|---|
| 1.0.6 Dance Break *(new)* | The band kicks in | | **Block**. **Steps**: Chorus Colour, Full, **Step Sparkle** in White. **StepTops**: Blue, 25%. **TrussW-RGB**: Blue, Full, **Truss Wave** |

Which lights move, and which stay still?

## Steps

1. **File ▸ Open** → `lesson-2-4-start.qlcc`.
2. Click the **Show Tree** tab (⇧⌘4); open **View ▸ Rig Overview** (⇧⌘R)
   beside it.
3. Click **1.0.5 Bridge**, **+ Cue**, type `Dance Break`, **Return**.
   **Tracking** tab, **Mode**: **Block**.
4. Drop **Steps** (Chorus Colour, Full), **StepTops** (Blue, 25%) and
   **TrussW-RGB** (Blue, Full) as layers.
5. In the Library click **Palettes → Colour → 01-Everybody Scream**, then
   **+ Palette → Effect**. The **effect designer** opens in place of the
   page: nothing is made yet.
6. **Try on**, and pick **Steps**; then search `Sparkle` in the browser and click
   **Sparkle · Dimmer**. **The steps twinkle now** — before the effect has
   a name or a home.

   ![The effect designer](../../images/lesson-2-4/effect-picker.png)

   The browser lists every effect. **Built-in · Mine · This show** narrow it by where an effect came from.

7. **Save in This Show…**. It is filed in the song's folder and its name
   opens in the Library: type `Step Sparkle`, **Return**. **↩ Show Tree**
   leaves the designer; press it again to put the cue's page back.
8. Click **1.0.6 Dance Break**; drag **Step Sparkle** onto the **Steps**
   row. Now it twinkles in the cue.
9. **↩ Show Tree** until the cue's page is back, then click the **Steps**
   row. On **Dimmer effect**: **⋯ → Its Own Colour / Dimmer → White**.

   ![Its own colour](../../images/lesson-2-4/sparkle-row.png)

10. Click the song folder again, **+ Palette → Effect**; **Try on**, pick
    **TrussW-RGB**; pick **Rainbow**; **Save in This Show…** and name it
    `Truss Wave`; **↩ Show Tree** back.
11. Click **1.0.6 Dance Break**; drag **Truss Wave** onto the
    **TrussW-RGB** row: a wave of blue across the boxes.

    ![The dance break](../../images/lesson-2-4/rig-dance-break.png)

12. **↩ Show Tree** until the cue's page is back. **File ▸ Save As** →
    `Lesson2-4-yourname.qlcc`.

An effect comes in with its cue, so a sudden sparkle never jumps out of a slow build: over the cue's fade in it grows from nothing to its full movement, and over the fade out of the cue that ends it, it dies away. To change that, use **⋯ → Fade In / Out** on the effect's row. The same menu is on every look: **Delay…** makes the sparkle wait a moment after GO, and **Fade Curve → Smooth** lets a colour turn gently instead of at one steady speed.

The sparkle runs as long as the cue plays (**Runs: Loop**, on the **Timing** tab in the Look Editor). Once and N times stop it after that many runs. A wave such as Breathe runs whole breaths: on **Once** it rises, falls and stops on its floor, and its **Length** is that one breath.

**What if GO comes early?** Singers don't wait for a wave to end, so you may have to call the next cue while one is still crossing the stage.

- **A wave** (Breathe, a phaser, a pulse) on Once finishes: it runs out to the last light while the next cue starts on your GO.
- **An effect with no end** (a sparkle, a chase, fire) fades out.
- **An effect that moves heads** stops, and the heads go to the next cue's position.

The wave's **Timing** tab has the choice: **On the next GO: Finish the wave** or **Start over**.

![The same two cues set each way: the first wave finishes, or is cut off at the GO](../../images/lesson-2-4/early-go-waves.png)

**Stuck?** The search finds nothing: clear the box first. Nothing twinkles
in the designer: **Try on** has no lights picked. No *Its own colour*: use
the ⋯ on the **Dimmer effect** row. Not twinkling in the cue: drop it on
the **Steps** row, not beside it on the page.

## Exit ticket

1. Why does the dance break get effects, and the verse doesn't?
2. Which lights in our dance break are eye candy, and what must never be
   given up for it?
3. What does **its own colour** do on the Step Sparkle?
4. Why make effect palettes in the song's folder, named for their job?
5. The singer comes in early and you press GO with a Breathe wave halfway
   across the stage. What do you want the first wave to do, and why?

## At home

Do one:

- **App:** download [`lesson-2-4-finish.qlcc`](../../shows/lesson-2-4-finish.qlcc).
  On the dance break's Steps, set the sparkle's own colour to **Amber**,
  then **None of Its Own**. Which suits it best, and why? Bring in
  `Lesson2-4-Home-yourname.qlcc` set that way.
- **Paper:** list our stage's lights; for each write still or moves (and
  how), keep the lights on the dancers still, and say how fast each
  effect goes against the music.
