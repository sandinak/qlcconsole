---
title: Course plan
nav_order: 2
---

# Show Tree course — plan for review

*Status (2026-10-29): Level 0 and Level 1 are written — 0.1–0.8, 1.1–1.5
and the Level 1 check — each with teacher guide, handout, slides outline,
exit ticket, at-home page and student page. Level 0 is now seven short
lighting-concepts lessons (no computers) before the virtual stage (0.8).
Every app step is checked by the course test on 0.3.0 (release candidate
4), the pictures retaken on it. Level 2 is being written a lesson at a
time, each published when done: all seven (2.1 tracking and Block,
2.2 palettes, 2.3 parts of a group, 2.4 effects, 2.5 lines, 2.6 hits,
2.7 sub-cues) and the Level 2 check are written and checked by the
course test. Level 3: all ten lessons are written (3.1 patching, 3.2 definitions and 3.4 building the rig with a Part 3 that waits on the real rig) — 3.3 plot symbols, 3.5 show control and timecode,
3.6 focus and calibration (focus
calls on the controller, venues, the scramble practice and its focus
report, Focus this cue; with pictures), 3.7 house lights, work lights and power,
3.8 running a real show, 3.9 troubleshooting and the Level 3 check,
3.10 coming from Eos — each checked by the course test. Volunteers start at
[For volunteers](VOLUNTEER.md); new lessons start from `_template/`.*

The Show Tree is the main tool for this year's show. This course takes a
high-school show choir tech crew from "what does a lighting designer do?"
to programming and running a real show in qlcconsole, using a stage that
looks like ours: risers, trusses, a cyc, pixel boxes and lanterns.

The course teaches **the why before the how**. Level 0 teaches lighting
itself, with no computers: why a show is lit, what the audience reads,
how a song and a show are lit and run. Every lesson after it opens with
the reason for its step, linked back to the Level 0 lesson it applies,
then ends with the Show Tree action that makes it happen.

---

## 1. Audience and assumptions

| | Assumption (change any of these) |
|---|---|
| **Students** | Grades 9–12, on the show choir tech crew. Most have never run lights. Some have run a board once. |
| **Class period** | **50 minutes** (confirmed). Each lesson fits one period: 10 min design idea, 10 min teacher demo, 20 min hands-on, 10 min check and exit ticket. A 45-minute period drops the extension. |
| **Pace** | About one lesson a week (confirmed), between rehearsals. Level 0–1 before the fall show's tech week; Level 2 through the winter; Level 3 for the students who will run the spring show. Level 0's concepts lessons (0.1–0.7) are 20–30 minutes each and pair up in one period (0.1 + 0.2, 0.3 + 0.4, 0.5 + 0.6, then 0.7 with time to finish the song map), so Level 0 takes five periods, 0.8 included. |
| **Laptops in class** | **Few at first** — one per pair or three. The projector shows the teacher's screen. |
| **Computers at home** | Mixed: Mac, Windows, and **Chromebooks**. A Chromebook runs qlcconsole only if its Linux environment (Crostini) is turned on **and** it has an Intel/AMD chip — the Linux build is x86_64 only. **The school's Chromebooks don't allow Linux** (Branson, 2026-10-21), so they can't run the app. Chromebook students use the browser [practice version](web/index.html) (§10) for Lesson 1.1's hands-on work and the [web editor](#11-the-web-editor-chromebooks-and-the-lab-computer) (§11) to edit real show files; each lesson keeps its paper version too. |
| **The stage** | The **teaching show** (below): a virtual copy of a show choir stage. It is never connected to real lights. The **Rig Overview** is the stage. |
| **Real lights** | First hands on the real rig in **December or January**, with Branson: Level 3 starts there. Until then, only the virtual stage. |

### Roles for shared laptops

With one laptop for two or three students, they rotate roles **every
cue** (not every lesson), so everyone drives:

| Role | Does |
|---|---|
| **Driver** | Hands on the mouse and keyboard. Only the driver touches the laptop. |
| **Navigator** | Reads the handout steps aloud and checks each "You should see" line. |
| **Designer** | Holds the cue sheet. Decides colour and level, says *why*, and watches the Rig Overview to say whether it worked. |

A pair skips the designer role; the navigator does both.

---

## 2. Levels and lessons

Four levels. Each level ends with a short practical check. Lesson numbers
are *level.lesson*.

### Level 0 — Lighting concepts (8 lessons)

*Outcome: students can say what light is for in a show choir number, mark
a song's sections and what the audience should feel at each change, use
the crew's words (look, cue, build, hit, button, standby, busking), and
find their way round the virtual stage.*

**Why Level 0 is concepts first.** The teacher (2026-10-29): most of the
crew doesn't know what busking means, why the parts of a song are lit
differently, what an audience reads from the light, or how a show builds
anticipation and momentum; "take the time to be comprehensive and start
from the beginning … they need to know the WHY of what they're doing
before the HOW." So Level 0 assumes nothing: it starts with why a show
is lit at all and builds up, one idea per lesson, before any app. It
covers more ground than the five lessons first proposed: **0.1** (why we
light, the crew) and **0.3** (the parts of a look) were added, because
the jobs of light and a look's layers are what every later lesson,
starting with 1.1's layers, rests on. Each lesson opens with its *why*;
each app lesson from 1.1 on opens with one or two sentences of *why*
linking back here. The writing stays concise: one idea per step, student
pages under about 400 words.

| # | Lesson | Design idea | Activity (no computer) |
|---|---|---|---|
| 0.1 | **Why we light a show** *(written)* | Work light shows everything; show light chooses. The six jobs: visibility, focus, mood, time and place, story, rhythm. The crew: designer, programmer, SM, board op. | Work light vs the solo picture; a clip (teacher picks), naming the job of each change. |
| 0.2 | **What light does** *(written)* | The four qualities a designer controls: intensity, colour, direction, movement. | The same clip again, a light log by quality and job; the picture sort. |
| 0.3 | **Building a look** *(written)* | A look is layers, each with one job: front light and fill, back, side, uplight, background, wash, special. Faces first. | A torch on a volunteer; take `rig-verse-center` apart; design a ballad verse in layers. |
| 0.4 | **What the audience reads** *(written)* | Where the eye goes (brightest, contrast, movement, colour, faces); a soloist is up **and** the rest down; what colour and direction say; silhouette, blackout; a cue is a change the audience feels. | "Where's your eye?" on three pictures; a colour-swatch sort. |
| 0.5 | **Lighting a song** *(written)* | Song structure (intro, verse, pre-chorus, chorus, bridge, dance break, final chorus, button); how a designer works before equipment; lighting the staging and choreography; contrast, one look per idea. | Listen twice to the song ("Everybody Scream" if possible): a **song map**. |
| 0.6 | **Anticipation and momentum** *(written)* | Builds, holding back, hits on the accents, timing on the beat, snap vs fade, the button, pacing a show, restraint. | The song again: builds, hits, S/F, peak and button on the map; pace a set list. **Level 0 check, part 1:** the song map. |
| 0.7 | **Running a show: cues, calls and busking** *(written)* | The cue list; standby / GO; who does what before and during the show; busking: what, when (a vamp, a soloist goes long, an encore, a problem), how. | The SM calls the song map, the op flips cue cards; then busking three hit cards over a looped vamp. |
| 0.8 | **The virtual stage** *(written)* | The stage words: upstage / downstage, stage left / stage right (the singers' left and right), risers, trusses, cyc, audience towers (front of house). | Install and open qlcconsole. Open `lesson-1-1-finish.qlcc`. **View → Rig Overview** (⇧⌘R): its View (Top, Front, 45°) and Room (Work light…) to find each part of the stage. Run tab: press GO three times. Nothing you do can break real lights. **Level 0 check, part 2:** label the stage plan. |

### Level 1 — Basics (5 lessons)

*Outcome: from a song, students write a short cue sheet and program it as
a cue list of looks (colour, intensity, direction, timing), then run it
with GO.*

| # | Lesson | Design idea | In the tool |
|---|---|---|---|
| **1.1** | **From a song to cues: your first three looks** *(written; song: "Everybody Scream")* | A song has sections; a cue is a moment where the light changes. A look is a group of lights in a colour at a level. | Production → cue list → cue. A group dropped on a cue is a **layer**; a colour and a level dropped on the layer. Three cues: Pose, Verse, Chorus. GO in the Run tab. |
| 1.2 | **Colour and intensity tell the mood** *(written)* | Warm vs cool; saturated vs pale; bright isn't always better. Contrast between sections. The director's note: the verse is too cosy. | The verse's StepTops in place: ⋯ → **Set to** Lavender, ⋯ → **Level…** 40, **Make reusable**; Undo / Redo. A new cue 1.0.3 *Scream*: TrussW-RGB and Lanterns with **cue looks** Red, Full. Extension: **Colour…**. |
| 1.3 | **Direction: aim the light** *(written)* | Front light shows faces; back and side light shape bodies; uplight is drama. Every number needs faces lit. | AT-W-ALL Warm White, Full in the verse — it lights the front row as it is — then **Aim Center** (Library → Targets). A **Block** cue 1.0.4 *Solo*: AT-Spots White, Full light the floor (the shutter opens by itself; no position yet), then **Aim Soloist DS**. |
| 1.4 | **Timing: fades and holds** *(written)* | A snap is a hit; a slow fade is a breath. Cue timing follows the music. | Fade in / Fade out / Hold typed on the cue page: Pose 3 s, Verse 2 s, Chorus a snap, Scream hold 2 s and fade out 3 s (the Solo, fade in 3 s, follows by itself). Played in the Run tab. |
| 1.5 | **Calling and running the show** *(written)* | Standby / GO. The stage manager calls; the board op runs. | **Operate** (LIVE); Run tab: GO, Back, LOAD a cue (click, then Load: STANDBY), double-click to load, Stop (two presses in Operate); Design again. Students call each other's cues. Extension: a late cue as a **point cue** (1.0.2.5), dragged to a new place and renumbered for it; **Renumber This Level…**. **Level check** (its own page, with the rubric): light a 30-second clip (3–5 cues) and run it. |

### Level 2 — Intermediate (7 lessons)

*Outcome: students program a whole song the way a pro does: with
tracking, reusable palettes, effects on the pixel fixtures, moving lights
on lines, and busking hits for the unexpected.*

| # | Lesson | Design idea | In the tool |
|---|---|---|---|
| 2.1 | **Tracking and Block** *(written)* | What stays on unless you change it; what should carry on and what shouldn't (one look per idea, 0.5; a sting is gone on the next beat, 0.6). A "hard start". | Read the chorus: grey ⤳ rows, the tree's **S / T / R / M** counts, **Tracked in**, *Next cue receives*. Director's notes: **Release** the verse's StepTops (dark in the chorus); a point cue 1.0.2.5 *Flash* (StepTops White, Full), **Cue-only**, so the Scream starts without it. The Solo (1.3) is the **Block** cue. Extension: the Pose as the **base cue** (StepTops Blue, 10%). |
| 2.2 | **Palettes: change once, change everywhere** *(written)* | A designer's colours for a song (0.4, 0.5). The director says "less pink" an hour before the show. | **Used By** on Magenta; **Duplicate** it, name the copy for its job (*Chorus Colour*) in the Look Editor, **Move to Folder → New Folder…** *01-Everybody Scream*; drop it on the chorus's Steps and on the grey TrussC-RGB row; the note: **✎** → Basic colors' violet (now stage colours) (hover for names), *Changed: 1.0.2, 1.0.2.5, 1.0.3*. Extension: **Group by Type** off. |
| 2.3 | **Parts of a group** *(written)* | Highlight one row of singers; symmetry and breaking it (0.3, 0.4, 0.5): the bridge as a call and response. | 1.0.5 *Bridge* (Block): **Make Set…** *Truss Sides* (Trusses SR + SL), one layer Blue, Full; **Add Child Layer → Trusses SR** in Amber (a set's layer can't be split: Split is greyed); Steps Blue, 25% with a ⇧-dropped child **US** in White, Full. Extension: CS + DS dropped together, **Split Layer**, **More ▾ → Merge**. |
| 2.4 | **Effects: sparkle and wave** *(written; planned as "sparkle, chase, matrix")* | Energy and rhythm (0.2, 0.4, 0.6). Eye candy vs. light on people. | 1.0.6 *Dance Break* (Block): Steps, StepTops, TrussW-RGB still; **+ Palette → Effect** in the song folder, the effect browser (*Sparkle · Dimmer*) → *Step Sparkle* on the Steps, **⋯ → Its own colour → White**; *Rainbow* → *Truss Wave* on TrussW-RGB (a wave of its blue). Extension: **Speed: Main Speed** (footer); a Color Chase on the cue, across the whole stage (§8, 17). |
| 2.5 | **Moving lights and lines** *(written)* | Beams as scenery; fans and crosses on the button of a song (0.2, 0.3, 0.6). | 1.0.7 *Fan* (Block): Truss-Spots White, Full, **Riser Line** dropped on the row (the order strip, the plan view, Spread +5); 1.0.8 *Button* (tracks): the grey row's **Spread ⋯ → −5**, Red (the colour wheel and ring take their nearest slots), fade in 1 s. Extension: Spread 0, Grouping Pairs, the USTs on the line too (§8, 20). |
| 2.6 | **Busking with Hits** *(written)* | When the band vamps, or the soloist goes long (busking, Lesson 0.7; a sting, 0.6). | Right-click Spring Show → **+ Hit**: *Red Stab* (TrussW-RGB Red, Full), *Glow* (Lanterns Amber, Full), *Faces* (AT-W-ALL White, Full, Aim Center); right-click Hits → **Make VC Page**; Operate, GO to the Verse, **Red Stab** clicked on the Virtual Console over it and let go. At home: a fourth hit, Make VC Page again. |
| 2.7 | **Sub-cues: stomps inside a cue** *(written)* | Stomps, stings and buttons in a chorus (Lesson 0.6); cue-only (2.1). | 1.0.2 Chorus: **+ Sub-cue** (the page's Sub-cues row), **More ▾ → + Sub-cue**: 1.0.2.1 *Stomp* (Lanterns White, Full; Sub GO), 1.0.2.2 *Stomp Out* (Out; **Auto-follow after 0.5 s**); Run tab: GO, **Sub GO**, GO to the Flash (no lanterns). **Level check** (its own page, with the rubric, `/class/2-check/`): one full song from a cue sheet, with Block and Release or Cue-only, a palette of its own, an effect and a hit. |
| 2.8 | **Typing the show** *(written, optional)* | Calling a look out loud (Lesson 0.7's calls); the cues of 1.1. | The Show Tree's command line on `lesson-1-1-start.qlcc`: `help`, Lesson 1.1's three cues in eight lines (`production`, `list`, `cue 1.0.1 "Pose"`, `cue +`, *group* `colour` … `dimmer` …), Tab, a typo put right, ↑, `undo`; then `release`, `block`, `fade`, `hold`, `#rrggbb` and a number making palettes, comma vs no comma, `aim`, `hit` and `vcpage`. Parts 1–3 any time after 1.1. |

### Level 3 — Advanced (10 lessons)

*Outcome: students can set up the real rig, fix it when it breaks, and run
the show. Patching and everything else that touches real hardware lives
here.*

| # | Lesson | In the tool |
|---|---|---|
| 3.1 | **DMX, universes and patching** *(written)* | Addresses and channels; universes; Art-Net and sACN; the Patch dialog; **Connections ▸ Devices** and its one connection window (**Edit connection…**); the **patch list** (by location, universe or type; XLSX) and **Print Labels…** for the cable ends. *(First lesson on the real network, with Branson.)* |
| 3.2 | **Fixtures and definitions** *(written)* | The Fixture Manager; definitions and modes; the Fixture Editor; groups by head type (a pixel box's RGB and white heads; colour rings). Shows that carry their own definitions. |
| 3.3 | **Reading the plot: symbols** *(written)* | A plot and its symbol key. The Lighting Studio plot's **Show ▸ Show Auto fixtures as their closest plot symbol**; **Plot Symbol ▸** to correct the guesses (AT-W-ALL: *Moving head round wash*); the Lanterns as **practicals**. A symbol is only the picture. |
| 3.4 | **Building the rig** *(written)* | Lighting Studio: structures (walls with a door, towers, booms, stands; copy and paste them), mounting fixtures (a group Shift-dropped on a truss all hangs; **Mount on** for the selection), a fixed light's **Face**, **Points** and **Tilt in yoke** in **Aim & Beam**, **Plot Layers** (what hangs on what; a layer's lock and an object's own lock), stage targets and lines; why the rig must match the room for aims to work. |
| 3.5 | **Show control and timecode** *(written)* | QLab (or a sound op) firing cues by number (and why renumbering matters then); OSC in, MIDI Show Control in and MIDI timecode, each a row in **Connections ▸ Devices ▸ Show control & sync**; **cues at a timecode** (**Follow timecode** on the list, **At timecode** on each cue; a stab left to the hand); the **one GO**: key, Run tab, pad (**Pad Run**: hold LB + RB to arm, LT + A for GO, RT for the armed hit, all four for the emergency stop), the **phone Run page** (off in every show, **Allow GO from the phone Run page**), QLab and the clock are one GO. Extension: **Learn**, and a MIDI controller button with **Assign to Control…**. |
| 3.6 | **Focus and calibration** *(written)* | How a focus call runs: the electrician at the light, the designer at the point (back to the light), the words (hot spot, home, sharp and soft, spot down and flood out, "lock it"), the laptop's voice on the headsets. **Stage marks** (the plot's **Stage** layer in Plot layers): the curtain line, the number line, the apron; reading "SL 1' · DS 1' 1"" off the plot. **Venue focus** with the show's focus calls (Truss-Spots → Center, AT-Spots → Soloist DS, AT-W-ALL → Center) run on the controller or the keys, corrections kept for the venue *Classroom* in a file beside the show (the footer's **Venue: Classroom** chip); touring: house rig and tour package, outputs per venue. Scored: **Practice (scramble)** on Easy. Hand-in: its **focus report** (PDF). **Focus this cue** on a typed solo cue: spot down kept in the cue, one spot as an exception. On the real rig (Part 3): Quick focus's fixed lights, holds, dead lamps, the real report. |
| 3.7 | **House lights, work lights and power** *(written)* | Three generic dimmers (House Lights, Work Lights, Stage Power); **Output Rules…**: Ignore Blackout, Ignore the Grand Master, Switch (relay), On when not in use; Settings ▸ Advanced ▸ Output; a preshow list typed; Blackout, the GM slider and Blind. Part 3 on the theatre's own house and work lights. |
| 3.8 | **Running a real show** *(written)* | Operate mode (it locks editing), the preshow checklist, power. A show of several songs is one cue list: a section per song (**Numbering ▸ Show.Part.Iteration**, **+ Section**, a name on the header), **Block at section start** so one song doesn't carry into the next. The operator's tools: a **group master** (Fixtures ▸ the group ▸ **Group master**; the Run tab's fader; `master Lanterns 50`), an **override hit** (`hit "Hush"`, `override`, `vcpage`), Blackout and **Stop All** (⌘⇧Esc), and the paper: **More ▾ → Cue Sheet…** (cue sheet and tracking sheet). The pad's Menu walk is a teacher demo. Extension: **Running Order…**. |
| 3.9 | **Troubleshooting, and the Level 3 check** *(written)* | The footer's **Not ready** list (true now, here) against **Show Review** (true in the saved show): **Fix ▸**, **Not a Problem…** with a note; **Why is this on?** (right-click a light or ⌘I; *Why it isn't on*); **Solo** and **Play** on a cue's layers; Undo and the autosave copy. The start file is 3.8's finish with three faults (a song that doesn't Block, a hit no button fires, the Lanterns master at 0). **Level check** (`/class/3-check/`, with the rubric): the preshow check and a song on the real rig, with Branson. |
| 3.10 | **Coming from Eos** *(written, optional)* | For students from an Eos programme, any time after 3.7: **File ▸ Import ▸ ETC Eos Show** with `shows/classroom-eos.asc`; the **Special circuits** page (one wrong guess to fix); where channels, groups, cue lists and subs land. |

---

## 3. The design-concepts strand

Level 0 teaches these ideas with no computers; every later lesson opens
with the one it applies. The table says where each is taught and where it
maps to the Show Tree.

| Concept | What students learn | In the Show Tree |
|---|---|---|
| **Intensity** (0.2) | How bright. The eye goes to the brightest thing. | The **Dimmer** row; palettes Full, 75%, Half, 25%, 10%, Out. |
| **Colour** (0.2, 0.4) | Warm/cool, saturated/pale, what it says (blue = night, cool, calm; red/magenta = energy). | The **Colour** row; the colour palettes. |
| **Direction (position)** (0.2, 0.3) | Front light shows faces, back light separates, side light sculpts, uplight is drama. | Which **group** you choose (AT-W-ALL from the front, StepTops from below, TrussC-RGB on the cyc), and **Position** / Aim for moving lights. |
| **Movement** (0.2) | Light that changes while you watch: fades, chases, moving beams. | Fade times, **effects**, moving lights on a **line**. |
| **Focus the audience** (0.1, 0.4) | Light where you want them to look; dark where you don't. | Which layers are in a cue; a soloist special. |
| **Mood and story** (0.1, 0.4) | What the song is about; what changes in it. | Colour choices per song; palettes per song. |
| **Energy** (0.1, 0.6) | Match the music: verse low, chorus high, button big. | Levels and how much of the rig is on; effects; snaps vs fades. |
| **Reading a song** (0.5) | Intro, verse, pre-chorus, chorus, bridge, dance break, button (the final hit). | One **section** of the show's cue list per song; a **cue** per section or moment. |
| **The parts of a look** (0.3) | Front light and fill, back, side, uplight, background, wash, special; faces first. | A cue's **layers**, one group doing one job. |
| **Anticipation and momentum** (0.6) | Builds, holding back, hits, snap vs fade, the button, pacing a show. | Fade and hold times (1.4), sub-cues (2.7), hits (2.6). |
| **Running and busking** (0.7) | Standby / GO; who does what; busking a vamp. | The **Run** tab and Operate (1.5); **Hits** over a running list (2.6). |

### The cue sheet

Students design on paper before they touch the computer. The same sheet is
used from Lesson 1.1 to the capstone (it is in Lesson 1.1's handout).

| Cue | Where in the song (words or count) | What the audience should feel | Lights (group: colour, level) | Time |
|---|---|---|---|---|
| 1.0.0 | Before the first note, singers in pose | Mystery, waiting | TrussC-RGB: Blue, Full | snap |
| … | | | | |

The app prints the same paper back (0.4): **More ▾ → Cue Sheet…** on the
Show Tree tab makes the cue sheet (what the stage manager calls from) and
the tracking sheet (what each layer holds in each cue, new values plain and
tracked ones grey) from the show itself. Use it in the Level 2 capstone: the
students' paper sheet is the plan, the printed one is what they built;
where they differ, one of them is wrong. No lesson of its own.

---

## 4. Lesson template

Every lesson has the same parts, so a substitute can teach it. Level 0's
concepts lessons (0.1–0.7) are the short form: 20–30 minutes, no
computers, a *why*, the idea, an activity on paper or by ear, and the
exit ticket.

1. **Objectives** — 2–3 "I can…" statements.
2. **Vocabulary** — the new words, each defined once (and in the
   [Glossary](GLOSSARY.md)).
3. **Design idea (10 min)** — no computers. It opens with the *why*: one
   or two sentences on why the step matters, linked to the Level 0 lesson
   it applies. Then a picture, clip or discussion.
4. **Teacher demo (10 min)** — on the projector, the exact steps the
   handout will ask for, with the class calling out what to do next.
5. **Hands-on (20 min)** — handout steps in pairs/triads, with roles. Each
   step has a **You should see** line.
6. **Check for understanding** — 2–3 questions while groups work.
7. **Exit ticket (5 min)** — on paper or a form.
8. **Extension** — for groups that finish early.
9. **At home** — the same task on a home computer, or a paper version for
   students who can't install it.

Each lesson's folder holds: `index.md`, `teacher-guide.md`, `handout.md`,
`slides.md` (a slide outline that can become a deck), `exit-ticket.md`,
`at-home.md`, and its pictures in `images/lesson-L-N/` (Lesson 1.2:
`images/lesson-1-2/`); its show files are `shows/lesson-L-N-start.qlcc`
and `…-finish.qlcc`, each lesson starting from the one before's finish.
Blank copies of the six files are in `_template/`.

---

## 5. Classroom logistics

- **Projector demo first, always.** The teacher builds the lesson on the
  projector before anyone touches a laptop. Students without a laptop
  follow on the paper cue sheet.
- **Stations.** With fewer laptops than groups, run two stations and swap
  at half time:
  - **Laptop station** — the hands-on steps.
  - **Design station** (no computer) — the paper cue sheet for the next
    song, a colour-swatch card sort (which colour for which mood), or
    "board op" practice: one student calls "Standby cue 2… GO", another
    flips a printed cue card.
- **Peer review.** Groups show their Run tab to the next group: three
  GOs, the other group says what each cue made them feel.
- **Nothing to break.** The teaching show sends nothing to real lights, so
  "try it and see" is safe. Undo (⌘Z / Ctrl+Z) takes back any step.
- **Save often, on your own computer.** Students save under their own
  name (`Lesson01-Jordan.qlcc`), never over the course file, in a
  **qlcconsole** folder in their Documents (the app has no folder of its
  own for shows: the first Save offers wherever the computer starts, and
  after that the last folder used). Files come to class on a USB stick, by
  the school's cloud drive, or emailed to themselves — see
  [Install → Saving your work](install.md#saving-your-work).
- **Keyboard shortcuts** are shown as Mac keys (⌘). On Windows and Linux
  use **Ctrl** for ⌘ and **Alt** for ⌥.
- **The Student level (for the teacher).** A crew new to a console loses
  time in menus that have nothing to do with the lesson, so a handout opens
  at the **Student** level: the Show Tree, Run, focus calls, the Lighting
  Studio and the Virtual Console, which is everything Levels 0 to 2 use.
  The footer says **STUDENT**. Build, Functions, Simple Desk, the Timeline
  and tools like importing or the DMX Monitor are put away, and each menu
  that lost something ends with **More at Standard…**, so nothing a
  student finds is a dead end. What a class only reads is greyed: the
  patch and Connections, control surface Set Up…, building the Virtual
  Console by hand (Make VC Page still builds a page), groups' layouts, and
  Settings beyond General and Appearance; a group's Group master tick
  stays (lesson 3.8). The full table is in
  [Teaching mode ▸ What each level lets a class do](../features/teaching.md#what-each-level-lets-a-class-do). **Make Student Handout** has a **Level**
  box: leave it on Student for Levels 0 to 2, and choose **Standard** for
  Level 3 lessons that patch, import or use show control. Going up a
  level in a Teaching show asks for your PIN. It stays open until the
  show is closed and is never saved, so the copy a student takes home
  reopens at its own level. Use the TEACHING chip's **Unlock Standard…**
  to show the class something above their level, then close the show.
  See [Teaching mode ▸ Levels](../features/teaching.md#levels).

---

## 6. Online: the course on GitHub

### Where it lives

The whole course is Markdown in this repo, in `docs/course/`. That keeps
the course next to the app it teaches: when the app changes, the course
and its test change in the same commit, and the course test
(`courseshow_test`) fails if a lesson step stops working.

### The website: GitHub Pages with the just-the-docs theme (approved)

- **Why:** students get a clean website (search, a sidebar of levels and
  lessons, works on a phone) with no build step for the teacher: edit a
  `.md` file, push, the site updates. The same `.md` files also read fine
  on GitHub itself.
- **Teacher material stays on GitHub** (Q187): teacher guides, slides
  outlines, this plan and the volunteer pages are excluded from the site
  (`_config.yml`), and the site links to them on GitHub.
- **How:** `docs/course/_config.yml` is a Jekyll config with the
  just-the-docs remote theme. `.github/workflows/pages.yml` builds **only
  `docs/course`** and deploys it, on a push to `main` that touches
  `docs/course/**` (and by hand, *Run workflow*). GitHub runs a workflow
  only from the default branch, so the site goes live when this branch is
  merged to `main` and Pages is switched on:
  1. **Settings → Pages → Build and deployment → Source: GitHub
     Actions.**
  2. **Settings → Environments → github-pages** (made by step 1):
     *Deployment branches and tags* must allow `main` (the default rule,
     "protected branches" or "selected: main", does).
  3. **Settings → Actions → General → Workflow permissions:** the default
     (read) is enough; the workflow asks for `pages: write` and
     `id-token: write` itself.
  4. Merge to `main`, then Actions → **Course site** → *Run workflow*
     once (or push a change under `docs/course`). The site is at
     `https://sandinak.github.io/qlcconsole/`.

### Downloads for students

- [Install qlcconsole](install.md) points at the **show-tree pre-release**
  on GitHub Releases (macOS dmg, Windows installer, Linux AppImage), with
  install notes per computer. That pre-release isn't published yet.
- Each lesson links its show files (`docs/course/shows/`). On GitHub, a
  student opens the file and clicks **Download raw file**; on the site, the
  link downloads it.

### Licence (approved, 2026-10-20)

- qlcconsole is **Apache-2.0** (`COPYING`), as QLC+ is.
- **Course text and pictures: CC BY 4.0.** Other teachers can use and adapt
  it if they credit it; unlike CC BY-SA, it doesn't force their whole
  handout packet under the same licence, and it sits comfortably beside an
  Apache-2.0 app (both only ask for credit).
- **The teaching show files and the course's scripts and test: Apache-2.0**,
  like the app: they are software and data built from and for it.
- Written into `docs/course/LICENSE.md`.

---

## 7. Assessment

- **Exit tickets** every lesson (quick, low stakes).
- **Level checks:**
  - Level 0, in two parts: (1) a **song map** (Lessons 0.5–0.6): every
    section of a song marked, a light change at each with **what the
    audience should feel**, builds and hits, snap or fade at each change,
    the peak and the button; (2) label the stage diagram (0.8: US/DS/SL/SR,
    risers, trusses, audience towers, cyc).
  - Level 1: *Light this 30-second clip* — a cue sheet with 3–5 cues, the
    cue list built, and run live with GO while the clip plays.
  - Level 2: *Design and program one song* — cue sheet, tracking used on
    purpose, at least one palette of their own, one effect, one busking
    hit.
  - Level 3: run the real rig through a preshow check and a song.
- **Final project (capstone):** a team designs, programs and runs one song
  of the show. Graded on: the cue sheet (does every cue have a reason?),
  the program (does it play what the sheet says?), running it (clean
  GOs on the calls), and a 2-minute talk: "here's what we wanted the
  audience to feel and how the light did it."
- A simple rubric (4 levels: beginning / developing / proficient /
  advanced) for design, programming, operation and teamwork goes with
  Level 1's check: [level-1/lesson-05/level-check.md](level-1/lesson-05/level-check.md).

---

## 8. Where the course and the app disagreed

Fixed in the app (`fix/course-app-issues`, merged into `feat/show-tree`
and into this branch), and the course updated to match:

1. ~~**A new production isn't the one GO plays.**~~ **Done.** A new
   production becomes current by itself when nothing else has GO. The
   handout's "Make current" step and its picture are gone. Since 0.3.0
   (board Q75) a show with one production has no **Current** button or
   production switcher at all: GO plays its list, and Lesson 1.1 just
   says so.
2. ~~**The drop area's text is hard to read.**~~ **Done.** Readable in every
   theme (`images/lesson-1-1/new-cue.png` retaken).
3. ~~**Moving lights have no home.**~~ **Done.** The "Branson 36LED
   Moving Head" definition (AT-W-ALL) has Pan as a coarse channel with
   default 128 and Tilt default 32 (Branson, 2026-10-19); the classroom
   show carries the fixed copy (`derive-classroom-rig.py` patches it, and
   the course test checks a colour-only AT-W-ALL sends pan 128 / tilt 32).
   Tilt 32 is 15° below horizontal: 128 is straight up and the head tilts
   280°, which last season's aim scenes bear out (they reached the singers
   with tilt 45–54, near horizontal, within 2° on average).
   **The facing, worked out from last season's show** (tpihab-1.3 /
   showfiles/out.qxw, scenes *Risers-US/CS/DS-Center*, *Risers*,
   *Apron-Solo*, against the towers where DanceHysteria has them): at pan
   centre, tilted forward, these heads point straight **across** the
   stage, toward stage left — rig pan-zero **270°**, fitted to within
   about 10° rms over 29 aims from both towers — not downstage (0°), which
   is why a bare colour and level used to light the house floor. Both
   towers were rigged the same way round, so the SL heads only reached the
   stage by tilting back over the top (tilt ~208), and no one definition
   default could light the stage from both sides. The classroom rig
   therefore has the washes turned on their shelves to face the middle of
   the front riser row: **SR 252°, SL 108°** (the mirror). With that,
   **"AT-W-ALL, Warm White, Full" on its own lights the front row and the
   soloist** (checked offscreen; facing straight across, 270°/90°, the
   pool fell on the floor in front of the risers), and *Aim Center* still
   lands on Center. Lesson 1.3 can start bare and then aim. For the real
   show (DanceHysteria) the change is Branson's: the per-fixture facing
   and how the SL heads are set on the tower.
4. ~~**The footer is red in class.**~~ **Done.** The teaching show has no
   outputs, so the footer says **No outputs: preview only** in grey, not
   a red **Not ready**; red is kept for real problems on a rig with
   outputs. The handout, install and rig pages say to expect it.
5. ~~**Blue on the cyc looks pale.**~~ **Done.** Coloured light on the grey
   cyc is clearly coloured — brightest at the top, as the cyc boxes aim
   upward. The handout now says "a clear blue, brightest at the top"
   (`rig-*.png` retaken).
6. ~~**A crash on close with the Show Tree up.**~~ **Done.** The course
   test no longer hides the window before deleting the App.

---

### Found writing Level 0 and Lessons 1.2–1.5 (on 0.2.0)

Not changed in the app (this branch doesn't change app code); each is
worked around in the course and checked by the course test.

7. **The AT-Spots stay dark at Full: their shutter is closed.** The
   *Focus Spot Three Z*'s Strobe/Shutter channel rests at 0 (*Off*), and a
   Dimmer look doesn't open it, so "AT-Spots White, Full" lights nothing.
   **Resolved by auto-open (2026-10-21):** the app now opens a closed
   shutter when a light is given a level, as many consoles do — on by
   default, saved per show (Settings → Advanced, *Auto-open shutters when
   a light is given a level*). A Shutter palette still sets the shutter
   (closed, strobe or open). Lesson 1.3 no longer has an **Open** step;
   the classroom show keeps its **Open** palette. DanceHysteria has the
   same spots and gets the same.
8. **Make reusable files a picked level in a folder of its own.** After
   **Level… 40** and **Make reusable**, *40%* lands in **Palettes →
   Dimmer → Show Tree**, though the show's other levels are in no folder
   (the help says it is filed "the way your palettes of that kind are").
   **Worked around:** the handout says where it goes.
9. **The Run tab's production box can keep the last show's name.** Seen in
   the course test: after a show whose production was *Qualities*, opening
   `lesson-1-4-finish.qlcc` left the box at *Current production
   (Qualities)* while the header said *Spring Show*. The box refreshes when
   the current production changes, and both shows' productions had the
   same id. Every course file uses *Spring Show*, so students won't meet
   it; the course test takes the 0.2 pictures (the *Qualities* production)
   last. **Fixed in 0.3.0:** the box is refilled on every Show Tree change,
   opening a show included, and compares the names, not only the ids
   (`cuerunner_test` `theBoxNamesTheOpenedShowsProduction`).
10. **The command line's last message carries over to the next show** (the
    bottom right still said *✓ TrussW-RGB colour White dimmer Full* after
    File → Open). Cosmetic.
11. **Settled: the colour picker is docked.** **⋯ → Colour…** (Lesson
    1.2's extension) and **⋯ → Level…** open in a strip at the bottom of the
    Show Tree, never a separate window (board Q61), so the Mac's own colour
    panel no longer comes into it.

Also: the classroom show was rebuilt from DanceHysteria-0.6 as it is now
(the SR tower's shelves were changed after the last build: now 3 ft 3 in /
5 ft / 8 ft (1.0 / 1.524 / 2.438 m), with its spot and washes on different shelves). The bare AT-W-ALL still lights the front row
(Lesson 1.3's first picture), and the aims still land.


### Found writing Level 3's lessons (on 0.3.0 before release, then numbered 0.2.2)

12. **A Grand Master move briefly drops an "On when not in use" relay.**
    In the course test, Stage Power (Switch, Ignore the Grand Master, On
    when not in use, set by nothing) read 0 right after the GM moved, and
    full again on the next engine frame. A relay on real hardware could
    click off for a frame. Not changed here (no app code on this branch);
    the test waits for the next frame and says why.
13. **The virtual stage has no house lights.** Lesson 3.7's students set
    the rules and watch the cyc go dark on Blackout; the house lights'
    behaviour is checked by the course test and shown on the real rig in
    Part 3.
14. **Auto guesses the AT-W-ALL washes as spots** (*Auto (Moving head
    spot)*) and the LED lanterns as LED PARs. Lesson 3.3 uses both as the
    corrections students make.

### Found writing Level 2 (on 0.3.0)

Found in the app and since fixed in 0.3.1 (cbug), except 16 (not a bug);
the course now teaches the fixed behaviour (Lessons 2.4, 2.5).

15. **The truss boxes' white pixels never light from the Show Tree.**
    TrussW-W and TrussC-W (the XL-450's 30 white heads) send 0 with any
    look: White and Full, Full alone, even *Trusses colour White* (which
    lights only the RGB pixels). Lesson 2.1's flash uses the StepTops.
    *Resolved (cbug):* a colour's white lights them (Full alone still
    doesn't: the box has no dimmer, the colour is the light).
16. **A group set's layer can't be split** (Split is greyed: the set is
    what the layer is). Not a bug; Lesson 2.3 lights one side with a
    child layer and shows Split and Merge on a layer of two groups.
17. **Effects on the truss pixel boxes.** Dimmer effects (Sparkle, Dimmer
    Phaser) don't move TrussW-RGB at all; a colour effect (Rainbow) does.
    One effect spanning several layers (dropped on the cue, or one
    palette on two layers) didn't move the boxes or the step tops, and a
    Color Chase across the stage crawled (fixtures per second, spread
    over every pixel head).
    *Resolved (cbug):* one effect over several layers or the cue moves
    every layer, each at its own level; the chase goes box by box.
    Lesson 2.4's extension teaches it.
18. **A new effect palette's first name, and the picker.** A new effect
    palette could start with the previous effect's name instead of *New
    Effect*, and the picker opened only if the Look Editor was already
    open (the handout said to click **Change Effect…**).
    *Resolved (cbug):* it starts as *New Effect*, the picker open; the
    step is gone from the handouts.
19. **The course test's rig pictures** picked the Rig Overview's 45° view
    by its place in the list; since the Back view was added that was
    Side. They now pick it by name (Level 1's pictures were taken
    before, and are right).
20. **The upstage beams (USTs) on a line.** Aimed at the Riser Line, the
    eight two-arm beams sent tilt 0 and their beams went out over the
    house.
    *Resolved (cbug):* they light the people on the line. Lesson 2.5's
    extension fans them with the truss spots.

## 9. Decisions (Branson, 2026-10-18) and what's still open

| # | Question | Answer |
|---|---|---|
| 1 | Period and pace | 50-minute periods, about one lesson a week. |
| 2 | The song | **"Everybody Scream"** — Lesson 1.1's cue list is `01-Everybody Scream`. |
| 3 | Group names | The real show's style: the **Trusses** across the back, with letters for what's on them: **Truss-Spots**, **TrussW-RGB / -W**, **TrussC-RGB / -W**, **USTs** (the upstage beams), and likewise **Steps**, **StepTops**, **US / CS / DS**, **AT-Spots**, **AT-W-ALL**, **Lanterns**. |
| 4 | Riser Line | Fine. |
| 5 | 68 fixtures | Fine. |
| 7 | What students install | **qlcconsole 0.3.0** or later from GitHub Releases (Levels 0 and 1 were written on 0.2.0; Level 3's lessons need 0.3.0, and every written lesson is checked on it by the course test). |
| 8 | GitHub Pages | Yes — the workflow is ready (§6); it needs the merge to `main` and the settings in §6. |
| 9 | Licence | CC BY 4.0 (text, pictures) + Apache-2.0 (show files, scripts): approved (§6). |
| 10 | Real lights | First hands on the real rig in **December or January**. |
| 11 | Where students save | On their own computers (see §5 and the install page). |
| 12 | App issues | Fixed (§8); the moving-head definition fixed too, and its facing worked out — set on the classroom rig, DanceHysteria's is Branson's call. |

**Still open:**

1. ~~**Chromebooks**~~ **Answered (2026-10-21):** the school Chromebooks
   don't allow Linux. The browser practice version (§10) is the at-home and
   Chromebook path; every lesson keeps its paper *At home* version.
2. **The 0.3.0 release's name and files**: the install page says "0.3.0
   or later", a full release (**qlcconsole 0.3.0**) or a pre-release
   (**Show Tree 0.3.0 (beta)**) — check the name and the files when it's
   published.
3. ~~**The AT-Spots' shutter**~~ **Answered (2026-10-21):** auto-open
   shutters in the app, on by default (§8, 7). Lesson 1.3 drops the
   **Open** step; the practice version opens them the same way.
4. **Video clips**: pick them, and check each plays in the room. Lessons
   0.1 and 0.2 share one 2–3 minute show choir number with clear changes
   (a chorus, a soloist picked out, a colour change, the ending); 0.4
   (optional) a soloist picked out of the ensemble, or a silhouette
   opening; 0.6 (optional) a number's **button**; 0.7 (optional) a stage
   manager calling a show; and the Level 1 check's clip. Each teacher
   guide says what to look for. None is linked until someone has checked
   it and its rights.

---

## 10. The browser practice version (Chromebooks and home)

School Chromebooks can't run qlcconsole (no Linux, §9), so the course has a
**practice version of the Show Tree that runs in a browser**:
[`web/index.html`](web/index.html). It is plain HTML, CSS and JavaScript
with no build step and no network use. It runs from the course website, or
opened as a file, on a Chromebook, a phone or a tablet. It says on every
screen that it is a practice copy, not the real app.

**What it does now (Lesson 1.1):** the app's layout and words (Library |
Tree | Page, + Production / + Cue List / + Cue, layers, grey *tracked from*
rows, *Changed:* in the top right, the Run tab with NEXT, GO, Back, Stop);
groups, targets and palettes from the teaching show; a layer's colour,
level, aim and shutter, by drag, by tap-then-tap, from the layer's page or
typed (`TrussC-RGB colour Blue dimmer Full`); tracking; fade-in times; a
front-and-above stage drawing (glowing groups, the cyc wash, beams for
aimed heads); the Lesson 1.1 steps ticked off as they're done. Work is kept
in the browser and saves to / opens from a small JSON file (not a .qlcc).

**How it's made:** `tools/export-web-show.py` reads
`shows/ShowChoir-Classroom.qlcc` and writes `web/show.json` and
`web/show-data.js` (fixtures with position, kind, heads and what they can
do; groups and folders; targets; palettes; risers, trusses, towers, cyc,
drape, proscenium). Run it again whenever the teaching show changes.

**How it would grow**, a lesson at a time, each checked against the app:

| Lesson | Adds |
|---|---|
| 1.2 | ⋯ → **Set to** / **Level…** (any level, not only palettes), **Make reusable** into a palette, **cue looks** (a palette dropped on the cue); a fourth cue. |
| 1.3 | Already has aim, Targets and the AT-Spots' shutter (auto-open, as the app); add **Block** cues (the Solo is one), and check the beams against the app's pictures. |
| 1.4 | Fade out and **Next cue plays on ▸ Auto-follow after** (the hold), shown in the Run tab's Timing column. |
| 1.5 | Operate (LIVE) vs Design, **LOAD**/STANDBY and jump, which the runner mostly has; a "call the cues" mode for pairs. |
| Level 2 | Cue modes (Track / Block / Cue-only), Release and the base cue (2.1); editing a palette everywhere (2.2); child layers and group sets (2.3); a simple pixel effect on the steps and truss boxes (2.4); lines, spread and cross for the movers (2.5); hits fired from buttons (2.6); sub-cues (2.7). Past 2.4 the stage drawing needs per-pixel heads, which the exporter already counts. |

Level 3 (patching, DMX, the real rig) stays in the app.

**Limits to say out loud in class:** it can't open or save .qlcc files, send
DMX, or do anything past Lesson 1.1's tools; its stage is a sketch, not the
Rig Overview's 3D view, and its beams are only roughly where the app's
fall. A student moving to the app rebuilds their cues there (the same
steps).

---

## 11. The web editor: Chromebooks and the lab computer

The school's Chromebooks can't run the app, and the lab computers are
Windows PCs ([Running qlcconsole in a Windows lab](../features/windows-lab.md):
install, where files live, keys). The **web editor**
([`webeditor/`](../../webeditor/README.md); the plan is
[WEB_EDITOR.md](../design/WEB_EDITOR.md)) is a page that opens a `.qlcc` in
Chrome, edits it and saves the same file the app opens. A student can patch,
group, build cues and edit palettes at a desk, then use lab time for what
needs light: the Run tab, the Rig Overview, GO.

The students' side is one page, [Editing on a Chromebook](class/chromebook/student.md)
(`/class/chromebook/`), and an **On a Chromebook** section in the lessons
where the page can do the work:

| Lesson | What the Chromebook path covers | What waits for the lab computer |
|---|---|---|
| 1.1 | The three cues: cues, layers, colour and level. Needs `lesson-1-1-web-start.qlcc` (below) | Running them, the tracked rows |
| 1.2 | A 40% palette, Lavender on the verse, the Scream cue | Playing them |
| 1.3 | Layers with a colour, level and an aim; the Solo cue and the Pose mark | **Block** mode, playing |
| 1.4 | Fade in, fade out and hold on each cue | The Run tab's timing |
| 2.2 | A song palette, in a folder, used on the chorus; edit it once | Playing the result |
| 3.1 | Add a fixture at the next free address; the overlap refusal; one fixture moved | The Patch dialog, patch list, labels, DMX map |

The other lessons are the app's: tracking and Release (2.1), group sets and
child layers (2.3), effects (2.4), formations (2.5), hits (2.6), sub-cues
(2.7), Run (1.5), the plot and the rig (3.3, 3.4), show control (3.5).

### Before the first Chromebook lesson

- [ ] **The address.** The web editor is at <https://qlcconsole.org/edit/>
  (HTTPS, so Chrome saves in place). Put it on the board and in the class's
  page; check it opens on a school Chromebook (the school's filter must
  allow qlcconsole.org). Once the page has loaded it works offline. After a
  change to `webeditor/`, `tools/site/publish-webeditor.sh` puts the new
  build there (`--dry-run` first).
- [ ] **`lesson-1-1-web-start.qlcc`.** The page can't make the first
  Production or cue list. Once, in the app: open `lesson-1-1-start.qlcc`,
  do steps 5 and 6 of Lesson 1.1 (**+ Production** `Spring Show`, **+ Cue
  List** `01-Everybody Scream`), **Save As**. Give it to the Chromebook
  students with the other start files.
- [ ] **Try it once yourself** on a Chromebook with a lesson file: open,
  edit, save, open on the lab computer and read the footer.

### How files move

- **One file per student, named by them:** `Lesson1-2-yourname.qlcc` (as in
  the app). The page saves into the file it opened, so each student copies
  the lesson's start file in the **Files** app first and opens the copy.
  Nobody opens the course file.
- **Chromebook to lab computer.** In order of how little goes wrong:
  1. **The school's cloud drive** (Google Drive): save to the Drive folder
     in the Files app, open it from the same account on the lab computer
     (the Drive app, or the browser, then **Download**). The lab computer
     may block the sign-in: ask IT before the first class.
  2. **A USB stick.** Chromebooks and Windows PCs both read FAT32/exFAT.
     Copy in the Files app, eject before pulling it.
  3. **Download and email to yourself**, as a last resort: some school mail
     filters strip `.qlcc`.
- **On the lab computer** the file goes in **Documents → qlcconsole**, and
  **File ▸ Open** or a double-click opens it (the setup program associates
  `.qlcc`; see the Windows lab page). A file saved from the web opens with
  the footer *Cues edited on the web were rebuilt. Save to keep them.* The
  student presses **Ctrl+S**; nothing else is wrong.
- **Back to the Chromebook** the same way, if the lesson goes on there. A
  file saved in the app opens in the page as it is.
- **A student who saved a copy by mistake** (the download carries *(1)* in
  its name) hands in the one with the newest time; rename it before it is
  collected.

### What can't be done on the web

Say it out loud on the first day, with the table on the students' page:

- **No light and no stage:** no Run tab, GO, Rig Overview, DMX, Art-Net or
  effects playback. Anything that *looks* at a result is the lab
  computer's.
- **View-only:** effect, gobo, zoom, beam, strobe and formation palettes show
  but don't change. Shown, not edited: a cue's own (inline) palette, a
  reusable cue's layers, a layer that plays fixtures, a set or a function.
- **The app's, by design:** Block and Cue-only modes, tracking, Release
  and Untrack beyond the layer's **Release** box, sub-cues, hits, child
  layers, group sets, scripts, the timeline, the Virtual Console, venues,
  blocking, inputs, boards, the plot and the head-layout grid editor.
- **Refused with a sentence:** deleting a cue that sub-cues, a song head,
  a script anchor or a hit's scope point at; a patch that overlaps; a
  cue number that is taken. The page changes nothing, and the student does
  that step on the lab computer.
- **A show with no cue list** says *Make one in the app first*.

The page never writes the generated scenes, collections or chasers: the app
rebuilds those from the cues on open (**bake on open**), so a cue edited on
the web plays exactly as one made in the app.
