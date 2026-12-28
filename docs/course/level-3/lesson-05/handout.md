---
title: "3.5 Student handout"
parent: "Lesson 3.5 — Show control and timecode"
grand_parent: "Level 3 — Advanced"
nav_order: 2
---

# Lesson 3.5 — Show control and timecode

**Student handout**

## Why this matters

A song with the music running from QLab can be lit two ways. QLab calls the cue ("GO 1.0.2") and the cue goes when the sound op's cue goes. Or both computers follow one clock, and each cue goes at its time with nobody pressing anything. A person can change their mind; a clock repeats exactly, every night. A show usually wants both: the clock for the song, a hand on GO for what isn't on the music ([Lesson 0.7](../../level-0/lesson-07/student.md)).

## Today you will

- set a cue list to follow timecode, with a time on each cue that belongs on the clock;
- say why a stab stays off the clock, and what QLab's cue numbers promise the sound op;
- name the routes a GO can take to the stage, and which one has its own switch.

## Words for today

| Word | Means |
|---|---|
| **Show control** | Another computer fires your cues by number. QLab, the sound and video program, does it over OSC or MIDI Show Control (MSC). |
| **Timecode** | A clock that counts hh:mm:ss:ff along with the music. Every cue carries a time; when the clock reaches it, the cue goes. |
| **Follow timecode** | A cue list's setting: its cues with a time go on by themselves when the incoming timecode reaches it. |
| **Pad Run** | The game controller as a GO button: hold **LB + RB** to arm it, then hold **LT** and press **A**. |
| **Phone Run page** | A web page on a phone with GO, Back and Stop. Off in every show until someone turns it on. |

## Part 1 — Plan it (on paper, everyone)

The song map from [Lesson 0.5](../../level-0/lesson-05/student.md): write the time of each section change and the cue that belongs there. Which of them must land on the beat, and which are a few seconds either side?

## Part 2 — Build it (at the laptop)

Roles: **Driver** (mouse), **Navigator** (reads each step aloud and checks *You should see*), **Designer** (holds the song map). Switch every few steps.

**On Windows or Linux:** where it says ⌘, press **Ctrl**.

1. **File ▸ Open** → `lesson-3-5-start.qlcc` (the song as Lesson 2.7
   left it). Open the **Show Tree** tab (⇧⌘4).
2. **Connections ▸ Devices**: scroll to **Show control & sync**. Click
   its three rows in turn: **OSC in**, **MIDI Show Control in**, **MIDI
   timecode**. Each says what it is listening to, and what it last heard.
   Change nothing: today the clock is the show's.
3. Back in the Show Tree, click the list **01-Everybody Scream** and tick
   **Follow timecode**.

   ![Follow timecode on the list](../../images/lesson-3-5/follow-timecode.png)
4. Click **1.0.0 Pose**. On its page's **Timing** tab, in **At timecode**, type `00:00:02:00` and press
   **Return**. Do the same for each cue in the table below.

   ![The At timecode box on the Verse](../../images/lesson-3-5/cue-time.png)

   | Cue | At timecode |
   |---|---|
   | 1.0.0 Pose | 00:00:02:00 |
   | 1.0.1 Verse | 00:00:10:00 |
   | 1.0.2 Chorus | 00:00:40:00 |
   | 1.0.3 Scream | 00:00:55:00 |
   | 1.0.4 Solo | 00:01:05:00 |
   | 1.0.5 Bridge | 00:01:30:00 |
   | 1.0.6 Dance Break | 00:01:50:00 |
   | 1.0.7 Fan | 00:02:10:00 |
   | 1.0.8 Button | 00:02:20:00 |

   Leave **1.0.2.5 Flash** empty. A stab that lands on a drum hit is
   fired by hand, not by the clock.
5. Open the **Run** tab (⇧⌘7).
   - *You should see:* **at 00:00:10:00** on the Verse's row, and the
     other times down the list. The Flash has none.

     ![The times on the Run tab](../../images/lesson-3-5/run-times.png)
6. Click the mode button at the top right, which reads **Design**, to go to **Operate** (**Before the House Opens** comes up first: press **Go to Operate**), then **GO** and **GO** again. A GO by hand still
   plays, whatever the clock says. Then press **Stop** twice (the second time it reads **Press Again**), then click **Operate** at the top right to go back to **Design**.
7. **Settings ▸ Crew & Phones**: find **Allow GO from the phone Run page**.
   Leave it off. Read its tooltip.
8. **File ▸ Save As** → `Lesson3-5-yourname.qlcc`.

**Stuck?** No **At timecode** box: click a cue, not the list, then its **Timing** tab. A red box
around the time: write all four parts, `hh:mm:ss:ff`. No times on the
Run tab: tick **Follow timecode** on the list first.

## One GO

Whichever way a GO arrives, it is the same GO: the key, the Run tab's
button, a pad, the phone page, QLab (OSC or MSC), a cue on the clock. It
holds the Design previews first, and in Design it offers Operate. A
rule on one door holds on all of them; the phone page is the door that
has its own switch, and its own PIN.

- **QLab fires by number.** QLab's cue says "GO cue 1.0.2" and the lights
  go to 1.0.2. Renumber the cues the night before and QLab fires the wrong
  ones, so a number is a promise to the sound op.
- **The pad.** Hold **LB + RB** (L1 + R1) for half a second to arm it; it
  stays armed until you hold them again. Armed, hold **LT** (L2, the
  safety) and press **A** (Cross): GO. B is Back, X and Y the sub-cue
  GO and Back, and **RT** fires the armed hit, named on the Run tab before you pull it (**Hit ▸** and its name; the same with **off** when the next pull lets it go). All four held at once (**LB + RB + LT + RT**) is the emergency stop. It works from every connected pad, whatever jobs that pad has and
  whatever it is doing: a second pad running a focus can stop the show too. A press without LT does nothing, so a pad knocked
  off a stool moves no cue. The pad never picks the list: the Run tab does.
- **The phone page.** It shows the cues and GO, Back and Stop. Stop takes
  two taps.

## Done early? (Extension)

Press **Learn** instead of typing: with a timecode source running, the box stamps the time coming in now onto the cue. Ask: "When would you rather learn a time than type it?" (*while the sound op plays the song once and the SM calls the cues*). Then a button on a MIDI controller: right-click the cue list, or a hit, in the Show Tree → **Assign to Control…**, and press the control (the window lists who has each control; a press there fires nothing). Ask why a dedicated button beats a mouse in the dark. No controller? Press a computer key in the same dialog: select the hit in the Show Tree and its key fires it while you build; in Operate it always does.
