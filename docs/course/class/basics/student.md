---
layout: student
title: "Using the app"
permalink: /class/basics/
nav_exclude: true
search_exclude: true
today: "The operations every lesson uses: open a show, save it, undo, get help, and quit without losing work. Mac and Windows side by side."
app: true
---

## Where the menus are

- **Mac:** at the top of the screen, while qlcconsole's window is in
  front. The first menu, **qlcconsole**, holds **Settings…**, **About**
  and **Quit**.
- **Windows and Linux:** at the top of the qlcconsole window: **File,
  Edit, View, Fixtures, Control, Window, Help**. Settings and Quit are in
  **File**, About is in **Help**.

**File ▸ Save** means: open the **File** menu, click **Save**.

## The keys

| To | Menu | Mac | Windows |
|---|---|---|---|
| Open a show | File ▸ Open | ⌘O | Ctrl+O |
| Open one you used lately | File ▸ Open Recent | | |
| Save | File ▸ Save | ⌘S | Ctrl+S |
| Save under a new name | File ▸ Save As… | ⇧⌘S | Ctrl+Shift+S |
| Go back to an earlier save | File ▸ Earlier Saves | | |
| Undo / redo | Edit ▸ Undo / Redo | ⌘Z / ⇧⌘Z | Ctrl+Z / Ctrl+Shift+Z |
| Go to a tab | Window ▸ Show Tree, Run… | ⇧⌘4, ⇧⌘7… | Ctrl+Shift+4, Ctrl+Shift+7… |
| See the stage | View ▸ Rig Overview | ⇧⌘R | Ctrl+Shift+R |
| Help on what you're looking at | Help ▸ qlcconsole Help | F1 (laptop: fn F1) | F1 |
| Full screen, and back | View ▸ Full Screen | ⌃⌘F | Ctrl+F11 |
| Settings | qlcconsole ▸ Settings… (Windows: File ▸ Settings…) | ⌘, | Ctrl+, |
| Quit | qlcconsole ▸ Quit qlcconsole (Windows: File ▸ Quit qlcconsole) | ⌘Q | Ctrl+Q |
| Right-click | | Control-click, or click with two fingers | Right button |
| Add to a selection | | ⌘-click | Ctrl-click |

⇧ is Shift, ⌃ is Control. **Linux** is as Windows.

## The window

![The Show Tree tab](../../images/lesson-1-1/showtree-tab.png)

- **The tabs** are along the bottom (**6**): Connections, Fixtures, Lighting Studio, Show Tree,
  Virtual Console and Run. Click one, or use **Window** and its shortcut.
  Some lessons in Level 3 add Build, Timeline and others.
  Simple Desk opens from **Window** when you need it; **View ▸ Workspace ▸ Custom…** changes the set.
- **The footer**, under the tabs, says whether your work is saved (bottom
  right) and reads *No outputs: preview only* in class: the course shows
  aren't connected to real lights.
- The other numbers belong to [Lesson 1.1](../1-1/).

## Choosing your tabs

A crew rarely needs every tab. A board op on the Run tab wants few; a
programmer wants the Show Tree and Lighting Studio close together. The set
and its order are yours to choose, and they are saved **with the show**, so
the next person who opens it sees the same tabs.

1. **View ▸ Workspace ▸ Custom…** opens the **Tabs & Features** window.
2. Click a tab's row to show or hide it. Drag a row to put it where you
   want it.
3. **OK**.

**Connections** is always first, so a dead output is the first thing you
see, and **Run** is always last. Their rows say *always first* and *always
last*, and you can't drag them. **Restore Defaults** puts the view's own tabs back. In **View ▸ Workspace**,
**Custom…** is ticked while the tabs are your own. A tab you hid is
still in the **Window** menu.

## Opening a show

1. Put the lesson's file in **Documents → qlcconsole** first. A browser
   saves to **Downloads**: move it.
2. **File ▸ Open**, pick the file, **Open**. Course shows end in `.qlcc`.

If it asks *"Do you wish to save the current workspace?"*, that's about
the show already open: **Yes** saves it, **No** drops its changes.

**File ▸ Open** greyed out: you're in Operate. Press **Stop** twice (the
second time it reads **Press Again**), then click **Operate** at the top
right: that button reads the mode you're in, and a click goes back to
**Design**.

## Saving

1. **Save As first, with your name:** **File ▸ Save As…** →
   `Lesson01-yourname.qlcc`. It opens in the lesson file's folder, and the
   lesson file stays as it came.
2. **Then ⌘S (Ctrl+S) as you work.** It saves over your own file.

How you can tell:

| Unsaved | Saved |
|---|---|
| The footer reads **● Unsaved changes**, in orange; the window title ends in **\*** | The footer reads **✓ Saved** |

**Autosaved** and a time in the footer is a recovery copy, not a save:
still save. To hand work in, take your `.qlcc` from **Documents →
qlcconsole** (USB stick, school drive or email).

## Undo

- **⌘Z** (Ctrl+Z) undoes the last change; **⇧⌘Z** (Ctrl+Shift+Z) redoes it.
- **Edit ▸ Undo** names the step first: *Undo …*.
- Each tab keeps its own undo: Show Tree, Fixtures, Lighting Studio
  and Connections. Undo on the tab where you made the change. The Run tab
  has none.

## Help

**F1** opens the app's help on what you're looking at; **Help ▸ Getting
Started** is the overview. On a Mac laptop, F1 needs **fn**, or use the
**Help** menu.

Now and then a **Tip** appears at the left of the footer, once, with a faster
way to do what you just did. **Got It** puts it away; **View ▸ Tips** turns
tips off. They never appear while the show is running (Operate).

## Quitting safely

1. In **Operate**, press **Stop** twice and click **Operate** at the top
   right to go back to **Design**: the app won't quit in Operate.
2. Save (⌘S / Ctrl+S).
3. Quit: **⌘Q** on Mac; **Ctrl+Q** (or **File ▸ Quit qlcconsole**) on
   Windows.

Quit with unsaved changes and it asks *"Do you wish to save…?"*: **Yes**
saves, **No** drops the changes, **Cancel** goes back.
