---
title: "1.5 Student handout"
parent: "Lesson 1.5 — Calling and running the show"
grand_parent: "Level 1 — Basics"
nav_order: 2
---

# Lesson 1.5 — Calling and running the show

**Student handout**

## Why this matters

A cue only works if it happens on the moment. The stage manager calls it
and the board op takes it on GO
([Lesson 0.7](../../level-0/lesson-07/handout.md)); today you run that
with the real tool.

## Today you will

- call cues as a stage manager and take them as a board operator;
- run the show from the Run tab with GO, Back, Standby and Stop;
- run the whole song live, with the music.

## Words for today

| Word | Means |
|---|---|
| **Stage manager (SM)** | Runs the show during performance, watching the stage and **calling** every cue. |
| **Board operator (board op)** | Runs the lighting console and takes each cue when the SM calls it. |
| **Call** | The SM's spoken instruction that makes a cue happen. |
| **Standby** | The warning before a call: the cue is coming up. The op answers "Standing by". |
| **GO** | Plays the next cue. The op presses it **on the word "GO"**, never before. |
| **Back** | Returns to the previous cue. |
| **LOAD (STANDBY)** | Click a cue in the Run tab, then **Load** (or Enter): it becomes **▷ STANDBY**, the cue the next GO plays, even if it isn't next in the list. In Operate the click alone only picks the row. |
| **Stop** | Stops the cue list, and the stage goes dark. In Operate it takes two presses: the first turns it red and reads **Press Again**, so a stray click never ends the show. The list stays on its cue: GO brings it back, and **⇧**-click **Back** goes to the beginning. |
| **Design / Operate** | **Design** is for building the show: clicking a cue shows it on stage. **Operate** is for running it: the Run tab says **LIVE**, and only GO changes the stage. |
| **Rehearsal** | In between, for a tech rehearsal (the mode button's **▾**): the show runs for real, as in Operate, but you can still fix cues, Stop takes one press, and **N** writes a note on the live cue. The Run tab says **REHEARSAL**. |
| **Point cue** | A cue numbered between two others (1.0.2.5 between 1.0.2 and 1.0.3), so a late cue doesn't change anyone else's number. *(Extension.)* |

## Part 1 — The call (everyone, no computers)

Every cue is called the same way:

| Who | Says |
|---|---|
| SM | "**Standby** lights cue one-oh-two." |
| Op | "**Standing by.**" |
| SM | "Lights cue one-oh-two… **GO**." |
| Op | presses GO on the word **GO** |

**Calling drill.** In pairs, one of you calls and the other claps on the
GO. The caller tries to catch the op jumping early ("Lights cue… *wait
for it*…"). Then swap.

**The cue sheet for the SM:**

| Cue | Call it when… |
|---|---|
| 1.0.0 Pose | the choir is in place, before the first note |
| 1.0.1 Verse | the first words |
| 1.0.2 Chorus | the first chorus, on the hit |
| 1.0.3 Scream | the scream (the Solo follows by itself) |
| 1.0.4 Solo | — (it follows the Scream) |

## Part 2 — Run it (at the laptop)

Roles: **SM** (calls the show from the cue sheet), **Board op** (the
only one touching the laptop), **Spotter** (watches the Rig Overview:
right cue, right time?). Switch after each run.

**On Windows or Linux:** where it says ⌘, press **Ctrl**.

### Get ready

1. Open qlcconsole, choose **File → Open** and open
   `lesson-1-5-start.qlcc` (where Lesson 1.4 finished).
2. Click the **Run** tab (⇧⌘7) and open **View → Rig Overview** (⇧⌘R)
   beside it.
3. Click **Operate** at the top right of the window. **Before the House
   Opens** comes up first: one page of what has to work before a show
   (the lights reach their nodes, the pad, the phone, power). Read it,
   then press **Go to Operate**.
   - *You should see:* **LIVE** in the Run tab's top right corner. From
     now on, only GO changes the stage.

![The Run tab](../../images/lesson-1-5/run-standby.png)

**(1)** a cue on **STANDBY**, **(2)** what the next GO will play and
what it changes, **(3)** **GO** (or **Space**), **(4)** **Back**, **(5)**
**Stop** and **(6)** **LIVE**.

### A practice run

4. SM: "Standby lights cue one-oh-oh." Op: "Standing by." SM: "Lights cue
   one-oh-oh… GO." Op: **GO**.
   - *You should see:* the cyc fades up blue, **▶** appears beside
     **1.0.0 Pose** in the list, and the line under the list shows
     **NEXT**: *1.0.1 Verse*.
5. Call and take the verse.
   - *You should see:* lavender risers, with faces lit from the front.
6. Suppose that GO came too early. Press **Back**.
   - *You should see:* the stage back in the Pose, with NEXT on the verse
     again.
7. SM: "Standby lights cue one-oh-two," skipping the verse and going
   straight to the chorus. The op **clicks the 1.0.2 Chorus row** in the
   list, then **Load 1.0.2** (left of Back), or presses Enter.
   - *You should see:* the click alone only picks the row; after Load,
     **▷ STANDBY** on that row, and the line reading
     *▷ STANDBY 1.0.2 Chorus: …*. This is **LOAD**. (Typing **1.0.2** and
     Enter does the same.)
8. SM: "Lights cue one-oh-two… GO." Op: **GO**.
   - *You should see:* the chorus snap in, with magenta on the steps.
9. SM: "Go straight to the solo!" The op **double-clicks the 1.0.4 Solo
   row**, then presses **GO**.
   - *You should see:* the double-click put the Solo on **▷ STANDBY** (in
     Operate a double-click only loads, so it can't play a cue by
     accident); GO starts it, fading up over its 3 seconds to a dark stage
     with the spots on the soloist.
10. Press **Stop**, and again when it reads **Press Again**.
    - *You should see:* the stage go dark, the line read **Stopped**, and
      NEXT stay on *1.0.4 Solo*: Stop stops in place, so GO would bring
      the Solo back.

### Show time

11. Hold **⇧** and click **Back**: NEXT returns to *1.0.0 Pose*, the
    beginning. Play the song and run the whole list from start to finish, called by
    the SM: Pose, Verse, Chorus and Scream, with the Solo following on its
    own. Then press **Stop**, **⇧**-click **Back**, switch roles and run it
    again.
12. When you've finished, press **Stop** twice and click the top right
    button, which now reads **Operate**. A box asks *Go back to Design?*:
    click **Go to Design** (Return or Esc stays in Operate, so a stray click
    never ends the show).
    - *You should see:* **DESIGN** in the corner again.

## Stuck?

| Problem | Try |
|---|---|
| GO does nothing | Check that the **Run** tab is showing and you aren't at the end of the list. Press **Stop**, then **⇧**-click **Back**: the next GO starts from 1.0.0. |
| The wrong cue played | Someone pressed **Load** (or Enter) on a row. Read the **NEXT / STANDBY** line before every GO. |
| **File → Open** is greyed out | You're in Operate. Press **Stop** (twice), then click **Operate** at the top right to go back to Design. |
| A box says "The show is running. Going to Design stops every cue and the stage goes dark." | Cues are still running. Click **Stop the Show and Edit** (or **Keep Running**, and press **Stop** first). |
| **Stop** turned red and reads **Press Again** | That is the first press in Operate. Press it again within 3 seconds to stop. |
| Clicking cues in the Show Tree doesn't change the stage | That's LIVE working as intended: only GO changes the stage. Click **Operate** at the top right to go back to Design and build again. |

## Done early? (Extension)

1. **Recovery drill.** The SM calls a GO too early on purpose; the op
   recovers with **Back** and waits for the next call.
2. On paper, design a sixth cue for the **ending** of the song: when it
   happens, why, which lights, and its timing.
3. **A late cue.** At rehearsal the director asks for one more moment: a
   cue called **Fill** on the drum fill right after the chorus. The SM has
   already written 1.0.3 and 1.0.4 into the script, so those numbers must
   not change. Press **Stop**, click **Operate** at the top right to go back to Design, then the **Show Tree** tab
   (⇧⌘4).
   1. Click **1.0.2 Chorus**, click **+ Cue**, type `Fill` and press
      **Return**.
      - *You should see:* **1.0.2.5 Fill** between the Chorus and the
        Scream. It's a **point cue**: it fits between two cues without
        changing either number.
   2. Give it a look: drag **Lanterns** onto its drop area, then **White**
      and **Full** onto the Lanterns row.
   3. The director changes their mind: the fill goes after the Solo.
      Drag the **1.0.2.5 Fill** row in the tree onto the lower half of
      **1.0.4 Solo**. Before you let go, the note in the top bar says
      where it goes and its new number.
      - *You should see:* **1.0.5 Fill** at the end of the list. A cue's
        number always matches its place in the list, so moving a cue
        gives it a new number; the other cues keep theirs.
   4. **Undo** (⌘Z) puts it back at 1.0.2.5.

   On a list that nobody has written numbers down for yet, right-click a
   cue → **Renumber This Level…** numbers the cues 1, 2, 3… in one go. Once
   the SM's script (or QLab) uses the numbers, add point cues instead.
