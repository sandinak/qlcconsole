---
layout: student
lesson: "Lesson 1.5"
title: "Calling and running the show"
permalink: /class/1-5/
nav_exclude: true
search_exclude: true
today: "Call cues as stage manager and take them as board op, then run the whole song live from the Run tab."
solo: "You are the SM and the board op: say each call out loud, then press GO on your own word. Skip the clapping drill and the role switches. Any song with a verse, a chorus and a big moment will do."
next: 1-check
next_title: "Level 1 check: Light a 30-second clip"
files: [lesson-1-5-start.qlcc]
app: true
words:
  - term: Stage manager (SM)
    means: "Runs the show in performance and **calls** every cue."
  - term: Board op
    means: "Runs the console and takes each cue when the SM calls it."
  - term: Standby
    means: "The warning before a call. The op answers \"Standing by\"."
  - term: GO / Back / Stop
    means: "Play the next cue / return to the previous one / stop the list (the stage goes dark)."
  - term: LOAD (STANDBY)
    means: "Click a cue in the Run tab, then **Load**: it says **▷ STANDBY**, and the next GO plays it."
  - term: Design / Operate
    means: "Building (clicking a cue shows it) / running: the Run tab says **LIVE** and only GO changes the stage."
---

## Why

A cue only works if it happens on the moment. The stage manager calls it
and the board op takes it on GO ([Lesson 0.7](../0-7/)); today you run
that with the real tool.

## The call

| Who | Says |
|---|---|
| SM | "**Standby** lights cue one-oh-two." |
| Op | "**Standing by.**" |
| SM | "Lights cue one-oh-two… **GO**." |
| Op | presses GO on the word **GO**, never before |

Drill in pairs: one calls, one claps on the GO. The caller tries to catch
the op jumping early. Swap.

| Cue | Call it when… |
|---|---|
| 1.0.0 Pose | the choir is in place, before the first note |
| 1.0.1 Verse | the first words |
| 1.0.2 Chorus | the first chorus, on the hit |
| 1.0.3 Scream | the scream (the Solo follows by itself) |

Roles: **SM**, **Board op** (the only one on the laptop), **Spotter**
(watches the Rig Overview). Switch after each run.

A real SM calls from a **script**, with the cue numbers pencilled on the
words where each standby and GO is called. The app can keep that copy:
The **Calling Script…** button on a cue list's page (or **More ▾ → Cue Sheet…** on the Show Tree tab, then its **Calling Script…** button) shows the lyrics with
the cues in the margin and follows the show as it runs. Each cue list
keeps a script of its own (a band list, the lyrics): **Cue List:** at the
top of the window picks the one you read. If the script's
**SCENE:** and **LIGHTING:** lines already say what the lights do, its
**Make Cues…** button turns them into cues. You don't need it today; you
may want it for the check.

The lights are not the only department on the call. The house lights, the
curtain, a follow spot and the fly rail each wait for their own standby and
GO. In the app each of them can be a **crew station** with the calls on a
phone: the operator taps **Standing by**, and the board op sees it on the
Run tab beside the cue. It never stops a GO: the SM still listens for the
answer.

## Steps

1. **File ▸ Open** → `lesson-1-5-start.qlcc`.
2. Click the **Run** tab (⇧⌘7); open **View ▸ Rig Overview** (⇧⌘R)
   beside it.
3. The button at the top right reads the mode you're in: **Design**.
   Click it to go to **Operate**. **Before the House Opens** comes up
   first: one page of what must work before a show. Read it, then press
   **Go to Operate**. The Run tab shows **LIVE**.

   {% include inapp.html do="Operate and Design" path="Control ▸ Operate" mac="⌘F12" win="Ctrl+F12" see="Pick **Design** there, or click the top right button again, to switch back. In Operate the app won't open a show or quit." %}

   ![The Run tab](../../images/lesson-1-5/run-standby.png)

4. Call and take **1.0.0 Pose**. The cyc fades up blue; NEXT reads
   *1.0.1 Verse*.
5. Call and take the verse.
6. That GO came too early: press **Back**. The stage is back in Pose.
7. SM: "Standby lights cue one-oh-two." The op **clicks the 1.0.2 Chorus
   row**, then **Load** (or Enter): **▷ STANDBY** (LOAD). The click alone
   only picks the row.
8. SM: "…GO." Op: **GO**. The chorus snaps in.
9. SM: "Go straight to the solo!" The op **double-clicks the 1.0.4 Solo
   row**: it goes on **▷ STANDBY**. Then **GO**: the solo starts.
10. Press **Stop**, and again when it reads **Press Again** (in Operate
    Stop takes two presses). The stage goes dark; NEXT stays on
    1.0.4, so GO would bring the Solo back.
11. **⇧**-click **Back**: NEXT is back on 1.0.0. Play the song and run the whole list, called by the SM. **Stop**,
    switch roles, run it again.
12. Press **Stop** (twice), then click the top right button, which now
    reads **Operate**, to go back to **Design**.

**Stuck?** The wrong cue played: read the **NEXT / STANDBY** line before
every GO. **File ▸ Open** greyed out: go back to **Design** (step 12).

## Exit ticket

1. Who decides **when** a light cue happens?
2. The SM says "Standby lights cue one-oh-three". What do you say, and
   when do you press GO?
3. In Operate, what does a **click** on a cue in the Run tab do, and what
   puts it on STANDBY?
4. The Run tab says **LIVE**. What does that mean for the board op?

## At home

This week you start the [Level 1 check](../1-check/). Do one:

- **App:** write the cue sheet for your 30-second clip (3–5 cues: when,
  why, lights, timing). Start programming it from
  [`lesson-1-1-start.qlcc`](../../shows/lesson-1-1-start.qlcc), run it
  with someone at home calling, and bring in
  `Level1-check-yourname.qlcc` with the sheet.
- **Paper:** the same cue sheet, then practise calling it aloud while the
  clip plays.
