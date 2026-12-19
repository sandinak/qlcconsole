# Teaching mode

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

Teaching mode marks a show as a **classroom show**. A show you hand to
students carries it. It turns on the practice features, keeps the show from
sending real network output to the school's lights, and says so when someone
runs it for real. It is saved in the show file, so it follows the show to the
student's computer.

It is a flag on the show, not a view: a classroom show can be in any
workspace view. Teaching sets the Student [level](getting-started.md#levels),
and the PIN opens the others (below).

## Turn it on

**File ▸ Show Settings…**, then **Teaching mode**. While it is on:

- A blue **TEACHING** chip sits in the footer in every view, and the window
  title ends in "(Teaching)". Click the chip for a menu: what Teaching
  mode does, the lesson handout (when the show names one), and the Teaching
  settings.
- **Practice (scramble)…** appears under **Focus** in the Lighting Studio
  and in the focus calls list. Without Teaching mode it is not there, and
  the engine refuses a scramble. Reports of a practice already made still
  export, so a teacher can grade one on a copy that is not a Teaching show.
  See [Practice: scramble and focus back](focus-calls.md#practice-scramble-and-focus-back).
- **Real network output is held.** Art-Net, sACN, OSC and WLED outputs are
  kept as patched but not opened, like a patch off the rig network, and the
  footer says "Output held — Teaching mode holds real output". A student copy
  cannot reach the school network. Writing to a WLED's own settings
  (**Fix on Device…**, **Write Segments…**) is refused too, with the reason.
- **USB and other hardware outputs are held too** (an Enttec or DMX USB
  dongle, MIDI out), so a student copy sends nothing to a rig plugged into
  the computer. They are kept as patched, like the network ones. Loopback,
  Dummy and a network output aimed at this computer itself are not held.
- **The patch asks first.** Adding fixtures to the patch, removing them,
  releasing or changing their addresses (Patch dialog, Remap, Import, RGB
  panel) shows "This is a Teaching show, and its patch is part of the
  lesson" with **Change the Patch** / Cancel. Staging fixtures in the
  Inventory does not ask, it changes nothing on the wire. Fixture
  Properties in the Lighting Studio asks the same way when its universe or
  address boxes move a fixture (Cancel puts the boxes back), and so does
  pasting a truss with its fixtures patched at the next free addresses.
- The **focus report** of a Teaching show says "Teaching show", the lesson, and
  whether a PIN was set, above the practice score.

**Let real output through (instructor)** in the same dialog opens the held
outputs again (network and hardware). Use it on the teacher's own show when a lesson does run lights.

**Lesson** and **Handout link** are optional. A link adds "Lesson 3.6 handout"
to the chip's menu.

## Instructor settings

Show Settings ▸ Teaching holds three things back from a student copy, and can
turn tips on for students. Each is
the instructor's to change, and each is saved with the show behind the same
PIN (the next section).

| Setting | Default in a Teaching show | What it does |
| --- | --- | --- |
| **Let real output through** | held | Art-Net, sACN, OSC, WLED and hardware lighting outputs (above). |
| **Let show control out (QLab / OSC / MSC) through** | held | The cue trigger a GO sends to QLab, OSC and MSC ([Show control](show-control.md)). |
| **Hold show control out while Blind is on** | send | Off: a GO sends its show control in Blind, as in any show. On: nothing is sent while Blind is on. |
| **Tips for students** | off | Tips show in this show on any computer, even one where tips are turned off (below). |

When a GO's show control out is held, the footer says what and why ("Show
control held: Teaching (cue 4 not sent)", or "held: Blind (Teaching)"), and
the Show control page's **Last sent** line says the same. A held trigger is
not kept: when it is let through, or Blind ends, only the next GO sends.

A GO from the phone or Steam Deck remote ([Run page](gamepad-remote.md))
is held in the same way. The page shows a TEACHING chip and says what is
held. The remote cannot change these settings.

### Tips for students

A lab computer is shared, and a student may turn tips off with View ▸ Tips.
With **Tips for students** ticked, the show's tips show anyway, and a tip's
**⋯** menu says **Tips Turned On by Your Instructor** instead of
Turn Off Tips. In a Teaching show a tip counts as seen per show file, so each
class's copy gets its tips fresh. A handout copy keeps the setting.
[Tips](getting-started.md#tips) lists them.

Outside Teaching mode a real GO always sends, Blind or not: Blind only keeps
edits off the stage. A Make Student Handout copy is written with the safe
defaults (everything held, Blind sends).

## The PIN

A show has one PIN (Show Settings, [Show settings](getting-started.md#show-settings)).
With a PIN set, **turning Teaching mode off**, **letting real output
through** and letting show control through (or sending it in Blind again) ask for it. A wrong PIN leaves things as they were.

The PIN also locks Design in Operate, as it always did. Untick **Going back to
Design asks for the PIN** to use the PIN for Teaching only: that is how a
handout is made, so a student can still leave Operate.

The PIN is saved as a salted hash. It keeps students from switching Teaching
mode off by accident or on a whim. It is **not a lock**: the show is a plain
text file, and a student with a text editor can delete the Teaching line. Keep
your own master copy without Teaching mode. If the PIN is forgotten, the master
is the way back. There is no back door.

## Levels

Turning Teaching mode on sets the show to the **Student** level
([Levels](getting-started.md#levels)): the Show Tree, Run, focus calls
and the Lighting Studio, with the tools a class doesn't need put away.
A Teaching show opens at the level saved in it, so a Level 3 handout can
be saved at **Standard** (Make Student Handout's **Level** box, below).

- **Going up a level asks for the PIN**: **View ▸ Workspace ▸ Standard**,
  a **Switch to Standard** line, or the TEACHING chip's **Unlock
  Standard…** and **Unlock Advanced…**. A wrong PIN changes nothing.
- **An unlock lasts until the show is closed, and is never saved.** The
  student copy reopens at its own level, whatever was unlocked while it
  was open.
- **Going down never asks, and is never saved either**: a student who
  steps down from a Standard copy can step back up to Standard without
  the PIN, and the copy still reopens at Standard.
- With **no PIN set**, Teaching still sets Student, and going up asks
  for nothing, as Teaching's other switches do.
- **Classic QLC+** shows QLC+'s tabs in full, so a Student show opens
  in the qlcconsole view. **Back to Classic QLC+** asks for the PIN.

### What each level lets a class do

| | Student | Standard | Advanced |
|---|---|---|---|
| Show Tree, Library, Run, GO log | write cues, layers, hits, Make VC Page | + the Workbench, move in black, mixing, timecode, converting lists | same |
| Lighting Studio | look, select, aim, Venue Focus, Practice | + Add, the Power/DMX/Network/Owner views, Edit Focus Calls, Venues | same |
| Fixtures | read the rig; tick a group's **Group master** | + add, patch, groups and their grid, definitions, Output Rules | same |
| Connections | read the patch and the universes; Rescan | + patch, rename, Test, show control, web access | same |
| Control surfaces | play them | + **Set Up…** each one | same |
| Virtual Console | press in Operate | + Add, Edit, Settings, building in Design | same |
| Build, Functions, Simple Desk, Timeline | put away (**More Tabs at Standard…**) | here | same |
| Settings | General, Appearance; the rest read under a banner | all but the expert boxes | + Scripts, Effects, **Engine** |
| Look Editor | | | + **Script ▾** |
| Show Tree layer rows | palette names | palette names | + the raw value beside each |

Anything a level puts away is greyed or folded, never gone: it says its
level when you point at it and, clicked, offers the switch (your PIN in a
Teaching show). Pick the handout's level by the table: a lesson that
patches, sets up a surface or builds a Virtual Console page by hand needs
Standard.

## Running a Teaching show

Operate is a lesson in itself (Level 1, lesson 5), so a Teaching show goes to
Operate without a dialog. You get:

- A line above the tabs: "This show is in Teaching mode. Practice features are
  on and real output is held…", with a **Show Settings…** button. Once for each
  time the show is opened.
- An entry in the footer's **Not ready** list: "Teaching mode is on". It clears
  when the show goes back to Design or Teaching is turned off.
- A note in Show Review (**TEACH-01**) while Teaching is on, so a show isn't
  handed to a crew with it still on. Accept it with a note such as "class copy".

Only when real output has been let through **and** a network output is patched
(the show looks like a real one) is there a question as well: **Run this show
for real?** with **Turn Off Teaching Mode…** (asks for the PIN), **Operate in
Teaching Mode** and **Cancel**. It is asked once per opening. A start nobody
answers for — the `-p` option, **Open this show in Operate**, kiosk mode, web
access — only gets the line and the Not ready entry.

## Rehearse: calling practice with a score

A student can practise calling a show at home or in class with
[Rehearse](shows.md#rehearse) on the Shows tab: the song (and its video,
in the Viewer) plays, each cue on the timeline's cue-list clips is called
ahead (*Standby 3.0.1 Witch Appears*, then *GO 3.0.1*), and the student
presses GO on the call from a key, a board or a pad. Each GO is scored
early, on time, late or missed; at the end a report per student (name,
show, cue list, each cue's result) can be copied or saved as CSV and
handed in.

Rehearse holds real output and show control out for the whole rehearsal,
in a Teaching show or not, and gives them back exactly as they were when
it ends (a Teaching show's stay held). The cue lists it calls never run
for real, hazards are disarmed and can't be armed until it ends, and
going to Operate ends it. Its scoring (on time within ±0.5 s,
missed after 2 s, the Standby 5 s ahead, spoken calls off) is saved with
the show beside the Teaching settings, so a handout carries the
teacher's choice.

## What just happened (the GO log)

In a Teaching show the **Run tab** has a small log under the cue lines: one
line for every GO, Back and hit, written when the command arrives, in crew
words:

```
14:02:11 GO → cue 2.1 'Hit' (fade in 1 s): B in → Full; A tracked
14:02:40 Back → cue 1 'One': A → Half
14:03:05 HIT → 'Red Stab' (Dance): Towers in → Red
```

The cue and its name, the fade, and what changes on stage (the same words as
NEXT above it), then the layers that carried in from earlier cues and did
not change: **tracked**. It is the same line whichever way the command came
(key, the Run tab, a controller, OSC, the phone page). It keeps the last 200
lines, is cleared when Teaching is turned off, and is not saved with the
show. In a show that is not Teaching the log is not there and nothing is
kept. The line is built once, when the command arrives, from the cue as the
Show Tree resolved it; nothing is added to the frame loop.

## Why is this on?, in plain sentences

**Why is this on?** (right-click a light, or ⌘I) opens with **Plain words**
ticked in a Teaching show, and then tells each fixture group the light is
in as two or three sentences above the detailed lines: the level, the cue
(or hit, effect, Park, desk) that set it, and the Grand Master or group
master if one scales it. A dark group gets its reason in one sentence. It
reads best next to Show Review: the review says what is likely wrong, the
window says what a given light is doing now. Outside a Teaching show,
tick **Plain words** to get the same. See
[Troubleshooting](troubleshooting.md#why-is-this-light-on).

## Glossary popovers

In a Teaching show, hover a term and its tooltip ends with a one-line
definition: the Show Tree's **S T R M F** column heads, the Run tab's cue
list heads and its GO, Sub GO and Back buttons, and the Operate settings in
Show Settings. (Shift+F1, What's This, shows the same on a touch screen.)
All definitions come from one list (`TeachingGlossary`), worded from the
course glossary (docs/course/GLOSSARY.md) and cut to a line. A show that is
not Teaching has the plain tooltips.

## Make Student Handout

**File ▸ Show Settings… ▸ Make Student Handout…** saves a copy for students.
Your open show, its file name and its settings are left as they are.

The copy is always a `.qlcc`, so its fixture definitions travel with it, and:

- Teaching mode is on, real output is held (untick **Hold real network
  output** to let it through).
- It carries a PIN if you give one. The PIN is for Teaching only, so a student
  can still go from Operate to Design. It never opens in Operate.
- **Leave out practice venues and their answer key.** The practice's answer
  key (the right calibration of every light) is in plain text in the venue
  file beside the show, so the handout leaves practices out. Do not hand out a
  show with a practice in progress.
- **Blank the "checked by" names** in the venue file.
- Lesson and handout link, filled from the settings.
- **Level**: what the copy shows when it opens. **Student** by default,
  which is enough for course Levels 0 to 2. Choose **Standard** for a
  Level 3 lesson that patches, imports or uses show control.

Put the copy in the same folder as the show if the show uses pictures kept
beside it. [Collect for Transfer](shows.md) is the way to move a show with its
files.

## Reset to Handout

A student copy keeps, inside the file, the show exactly as Make Student
Handout wrote it (the whole show, deflated; the file grows by about a tenth).
**File ▸ Show Settings… ▸ Teaching ▸ Reset to Handout…** puts the open show
back to that: patch, looks, cues, Virtual Console, settings. It asks for the
PIN when the show has one, then asks once more, because the students' work is
replaced. The file on disk is not touched until you save; the show is marked
changed. The handout state stays in the show, so it can be reset again.

Only a show made by Make Student Handout has it. Your own master has none and
the button is off. Practice venues and the venue file are not part of it (the
handout leaves them out): a reset does not bring back a practice, or take away
the student's venue file.

## Limits

- Teaching mode is a classroom aid, not security. Scores are only as honest as
  the student and the file.
- QLC+ 4 and older qlcconsole builds skip the Teaching setting. A show saved
  through QLC+ 4 loses it.
- The flag is off for every show made before it existed.
