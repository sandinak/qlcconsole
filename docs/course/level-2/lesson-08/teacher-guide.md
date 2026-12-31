---
title: "2.8 Teacher guide"
parent: "Lesson 2.8 — Typing the show (optional)"
grand_parent: "Level 2 — Intermediate"
nav_order: 1
---

# Lesson 2.8 — Typing the show (optional)

**Teacher guide** · Level 2, lesson 8 · 50 minutes · optional: Parts 1
to 3 any time after Lesson 1.1, Parts 4 to 7 after Lesson 2.6

**Give students:** <https://sandinak.github.io/qlcconsole/class/2-8/> (the show file, the steps, the exit ticket and the at-home task; nothing else)

<img src="../../images/qr/class-2-8.svg" width="120" alt="QR code for https://sandinak.github.io/qlcconsole/class/2-8/">

**Builds on:** Lesson [1.1](../../level-1/lesson-01/teacher-guide.md) (the three cues), [2.1](../lesson-01/teacher-guide.md) (tracking, Block, Release), [1.4](../../level-1/lesson-04/teacher-guide.md) (fades), [1.3](../../level-1/lesson-03/teacher-guide.md) (aim) and [2.6](../lesson-06/teacher-guide.md) (hits). Nothing here is new lighting; only the typing is new.

## Objectives

Students can:

1. find the Show Tree's command line and use `help`, **Tab** and **Option+↑** (Alt+↑ on Windows);
2. type a production, a cue list and cues with their
   layers, in the right cue;
3. type tracking, fades and a hold, their own colour and level, an aim
   and a hit;
4. take back a wrong line with `undo`, and read a refusal.

## Before class

- [ ] [`lesson-1-1-start.qlcc`](../../shows/lesson-1-1-start.qlcc) on each laptop.
- [ ] On the projector: the start file open, **SHOW TREE** tab, **View ▸
  Rig Overview** beside it.
- [ ] Print the [handout](handout.md) (the words on one page) and the
  [exit ticket](exit-ticket.md).

## Timing

| Min | Part | What happens |
|---|---|---|
| 0–5 | **Design idea** | Call a look out loud; the command line is that call, typed |
| 5–10 | **Teacher demo** | Part 1: the line, `help`, `help cue` |
| 10–25 | **Hands-on** | Parts 2 and 3 (roles: Typist, Caller, Checker; switch each part) |
| 25–45 | **Hands-on** | Parts 4 to 7 |
| 45–50 | **Exit ticket** | On paper |

## 1. Design idea (5 min)

Call one cue of Lesson 1.1 out loud as a designer would: *"Steps in
magenta, at full."* Write it on the board as `Steps colour Magenta dimmer
Full`. Point out the order: who (the group), then what (colour, level).

## 2. Teacher demo (5 min)

Part 1 on the projector. Show that `help` is always right (it is made from
what the line reads) and that a click on an example puts it in the line.

## 3. Hands-on

Watch for:

| Students say | Usually | Say |
|---|---|---|
| *"It went into the wrong cue"* | A line acts on the **selected** cue | "`undo`, then `cue 1.0.1` (or click it), and type it again." |
| *"It can't find Warm White"* | A name with a space, no quotes | "Names with spaces go in quotes: `"Warm White"`." |
| *"It said Did you mean…"* | A typo, put right | "Read it. **Return** runs it, **Esc** gives your typing back." |
| *"Red words, nothing happened"* | The line was refused as a whole | "Read why, fix the line, **Return** again. Nothing changed." |
| *"Two layers, I wanted one"* | A comma between the groups | "A comma is a layer each; no comma is one layer." |

**Check after Part 2:** three cues, 1.0.0 Pose, 1.0.1 Verse, 1.0.2 Chorus,
as in Lesson 1.1. **At the end:** seven cues to 1.0.6 Solo, and the hit
*Red Stab* with its Virtual Console button.

**Extension:** type the rest of *Everybody Scream* from Lesson 2.1's cue
sheet without touching the mouse; time it against the mouse version.

## The course test

`CourseShow_Test::lessonTypingTheShow` (ui/test/courseshow) types every
line of the student page on the start file, checks the tree after Part 2
and at the end, the words before the line, the Tab, typo, Option+↑ and undo steps of Part 3, the fades, the
hold, Block, the Release, one palette for each typed value, and the hit.
With `COURSE_SHOTS` it takes the pictures in `images/lesson-2-8/`. The
lines are in `kTypingParts` there: change the page and the test together.

## Exit ticket answers

1. `cue +` makes a new cue after the selected one; `cue 1.0.3` selects
   that cue (it makes it only if it isn't there).
2. `US colour Lavender dimmer Half`.
3. With the comma, each group gets a layer of its own; without it, one
   layer holds both.
4. `undo`, then select the right cue (`cue 1.0.1` or a click), and type
   the line again.
