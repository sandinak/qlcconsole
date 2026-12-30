---
layout: student
lesson: "Lesson 2.8"
title: "Typing the show"
permalink: /class/2-8/
nav_exclude: true
search_exclude: true
today: "Build the start of \"Everybody Scream\" again, this time by typing it on the Show Tree's command line, one short line at a time."
solo: "This lesson is optional: skip to the Level 2 check if you are short of time. Otherwise be all three roles, and say each line out loud before you type it."
next: 2-check
next_title: "Level 2 check: Design and program one full song"
files: [lesson-1-1-start.qlcc]
app: true
words:
  - term: Command line
    means: "The long box along the bottom of the **SHOW TREE** tab. You type what you want, press **Return**, and it happens, as if you had used the mouse."
  - term: Command
    means: "One line you type, like `Steps colour Blue`. Each one is a single step you can undo."
  - term: Tab
    means: "The **Tab** key finishes the word you are typing for you."
  - term: Selected cue
    means: "The cue picked in the tree. A command acts on it, and a new cue becomes the selected one."
---

## Why

A designer calls a look out loud: *"Steps in magenta, at full"*. The
command line lets you type exactly that. Once you know the words, typing
a cue is quicker than dragging, and you never hunt for a palette.
Everything you type is something you have already done with the mouse,
so nothing here is new except the typing.

Parts 1 to 3 need only Lesson 1.1. Parts 4 to 7 use Level 2 (tracking,
fades, aiming and hits).

On Windows and Linux, ⌘ is Ctrl.

Roles: **Typist**, **Caller** (reads each line out loud before it is
typed), **Checker** (watches the tree and the stage). Switch after each
part.

## Part 1: find the line

1. Open `lesson-1-1-start.qlcc` and **Save As** `Lesson2-8-yourname.qlcc`.
2. Click the **SHOW TREE** tab (⇧⌘4), and **View ▸ Rig Overview** (⇧⌘R).
3. Click the long box along the bottom of the tab: the command line.

   {% include inapp.html do="Jump to the command line" mac=":" win=":" see="Press **:** while the tree has the keyboard. **Esc** goes back to the tree." %}

4. Type `help` and press **Return**. A box opens above the line with
   every word it knows, in groups. Click any example in it: it is put in
   the line for you.

   ![help on the command line](../../images/lesson-2-8/help.png)

5. Type `help cue` and press **Return**: just that word, with examples.
   Press **Esc** to close the help.

## Part 2: Lesson 1.1 in eight lines

Type each line, then press **Return**. Watch the tree after every line.

```
production "Spring Show"
list "01-Everybody Scream"
cue + "Pose"
TrussC-RGB colour Blue dimmer Full
cue + "Verse"
StepTops colour "Warm White" dimmer 75
cue + "Chorus"
Steps colour Magenta dimmer Full
```

- `production` and `list` make the production and its cue list, as
  **+ Production** and **+ Cue List** do. The `01` at the front of the
  list's name numbers its cues from **1.0.0**, as in Lesson 1.1.
- `cue + "Pose"` makes the first cue, **1.0.0 Pose**, and selects it. The
  next lines act on it.
- A group, then what it does: the group's name, `colour`, a palette,
  `dimmer`, a palette or a number from 0 to 100.
- `cue + "Verse"` makes the next cue and selects it, so the next line
  goes into the Verse.
- Names with a space in them go in quotes: `"Warm White"`.

![The three cues, typed](../../images/lesson-2-8/typed-cues.png)

Check: the same three cues as Lesson 1.1, **1.0.0 Pose**, **1.0.1 Verse**
and **1.0.2 Chorus**. Click each cue and watch the Rig Overview.

**Where you are.** Look at the words before the line:
`/Spring Show/01-Everybody Scream/1/1.0.2/Steps>`. That is what is
selected: the production, the cue list, the song (song 1; it has no name
yet), the cue and the layer you just made. A line acts on what it ends in.
(No room for all of it? The front is cut short: point at it.) Click the
Verse and it ends in `1.0.1`. Click the Chorus's **Steps** row again, then
move by typing:

```
cd ..
cd ..
cue 2
```

- `cd ..` goes one up: from the layer to its cue, then to the song. `cd`
  and a name or a number goes down, and `ls` lists what is there.
- `.` (or `open`) opens it in the tree: on a cue, its layers. `close` shuts
  it.
- In song 1, `cue 2` is enough for **1.0.2**: the Chorus is selected again.

## Part 3: let it type for you

1. Type `Tru` and press **Tab**. A list opens over the line with every
   group starting *Tru*, and the part they share is filled in. Press
   **Tab** again to step through them. **Esc** closes the list.

   ![Tab lists the groups](../../images/lesson-2-8/tab.png)

2. Clear the line. Type `Steps colour Mag` and press **Tab**: *Magenta*.
3. Clear the line. Type it badly on purpose: `stepz dimer haf`, then
   **Return**. Nothing runs. The line puts the right words in for you and
   asks *Did you mean…?* Press **Return** to run the fixed line, or
   **Esc** to get your own typing back.

   ![A typo put right](../../images/lesson-2-8/typo.png)

4. Press **Option+↑** (**Alt+↑** on Windows): your last line comes back. Again
   goes further back. **↑** and **↓** alone move the selection in the tree.
5. Type `undo`, **Return**: the steps go back to Full. Every line is one
   step, so `undo` takes back exactly one line. `redo` puts it back.

## Part 4: tracking, typed

```
cue + "Scream"
TrussC-RGB colour Red
release Steps
cue + "Bridge" block
Lanterns colour Amber dimmer Half
```

- In the Scream, the cyc was blue, tracked from the Pose (a grey row).
  `TrussC-RGB colour Red` makes it this cue's own and keeps its level.
- `release Steps` lets the steps go after this cue.
- `block` makes the Bridge start from nothing: only the lanterns.

## Part 5: timing

```
cue 1.0.0
fade 3
cue 1.0.2
fade in 0 out 2
cue 1.0.3
hold 4
```

- `cue 1.0.0` selects that cue (no `+`: nothing new is made).
- `fade 3`: the Pose fades in and out over 3 seconds.
- `fade in 0 out 2`: the Chorus snaps in.
- `hold 4`: four seconds after the Scream has faded in, the Bridge plays
  by itself.

## Part 6: your own colours, many groups

```
cue 1.0.4
cue + "Dance Break" block
Steps, StepTops colour #ff6600 dimmer 30
TrussW-RGB TrussC-RGB colour Cyan dimmer Full
```

- `#ff6600` is a colour by its code. There is no palette for it, so one
  is made (*Orange Red #ff6600*), and the line says *new palette*.
  `dimmer 30` makes a *30%* level the same way. Next time you type them,
  the line says *reused*. In 0.6.0 each of the two groups gets a palette
  of its own, so you will see both in the Library twice; that is fine.
- With a **comma**, each group gets a layer of its own.
- **Without** a comma, both groups share one layer.

## Part 7: aim, and a hit

```
cue + "Solo" block
AT-Spots colour White dimmer Full aim "Soloist DS"
TrussC-RGB colour Blue dimmer 25
target Soloist DS to DSC
hit "Red Stab"
Lanterns colour Red dimmer Full
vcpage
```

- `aim` points the spots at a stage target, as Lesson 1.3's drop does.
- `target Soloist DS to DSC` moves that target downstage centre in this cue
  and the ones after it, and the spots go with it. The tree shows it in the
  same words, in a row under the cue.
- `hit "Red Stab"` makes a hit (Lesson 2.6) and selects it; the next line
  is its look. `vcpage` gives it a Virtual Console button.

![Seven cues and the hit, typed](../../images/lesson-2-8/finished.png)

Then **Run** tab (⇧⌘7), **⇧**-click **Back** (the beginning) and **GO**
through the song.
Save: **⌘S**.

**Stuck?** Red words beside the line say why a line didn't run, and
nothing changed: fix the line and press **Return** again. A line went
into the wrong cue: `undo`, click the right cue (or type `cue 1.0.2`),
and type it again.

## Exit ticket

1. What does `cue +` do that `cue 1.0.3` doesn't?
2. Write the line for: *the US steps in Lavender at half*.
3. What is the difference between `Steps, StepTops dimmer 30` and
   `Steps StepTops dimmer 30`?
4. You typed a line and it went into the wrong cue. What two things do
   you type to fix it?

## At home

Do one:

- **App:** from `lesson-1-1-start.qlcc`, type the first five cues of a
  song you choose, with no page open, then play them with GO. Hand in
  `Lesson2-8-Home-yourname.qlcc` and a list of the lines you typed.
- **Paper:** write a song's first five cues as the lines you would type,
  then check each with `help` in class.
