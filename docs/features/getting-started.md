# Getting started

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

This guide walks through starting qlcconsole and the ways a show usually
comes together — from an empty workspace, from a patch you already have, and
from a show file you're bringing to a venue. Each step links to the guide
with the detail. Coming from QLC+ 4? [Coming from QLC+ 4](coming-from-qlc4.md)
says what stays the same, how to move a show over and back, and where
each old workflow lives now.

Press **F1** anywhere for the help on what you're looking at; **Help ▸
qlcconsole Help** opens this guide set. The **Help** menu also has
Getting Started, What's New, Keyboard and Mouse, Effects, Troubleshooting
and **All Guides**, **QLC+ Reference (online)** (⇧F1, the stock manual)
and **Check for Updates…**. In the help window ◀ ▶ go back and forward,
**Getting Started** comes home, and the search box lists the guides that
have a word, with how often. The numbered pictures are shrunk to fit the
page — click one to see it full size.

**The Show Tree course** (lessons, handouts and a teaching show for crews and
their teachers) is on the web: <https://sandinak.github.io/qlcconsole/>
(also qlcconsole.org/course).

## Installing

qlcconsole is free and runs on a Mac, Windows and Linux; you need no
lighting hardware to learn it or to build a show. Download it from the
[Releases page](https://github.com/sandinak/qlcconsole/releases): under the
newest release's **Assets**, pick your computer's file.

| Computer | File | To install |
|---|---|---|
| Mac (macOS 12 or later, Apple or Intel chip) | `….dmg` | Open it and drag **qlcconsole** to **Applications**. It is signed and notarized, so it opens like any app. |
| Windows 10 or 11 (64-bit) | `…-win64-setup.exe` | Run it. The installer isn't code-signed yet, so Windows warns first: **More info ▸ Run anyway**. |
| Linux (64-bit Intel or AMD) | `….AppImage` | Make it executable (`chmod +x`, or Properties ▸ *Allow executing*) and run it. |

Each release has a `SHA256SUMS` file to check a download against. The Mac
is the main platform, the one shows are run on; the Windows and Linux
builds are made on every release and tested less. There is no
Raspberry Pi download; on a Pi 5 you can build it from source. A Chromebook runs the Linux build only
with its Linux environment turned on and an Intel or AMD chip.

Once installed, the app checks for new versions itself and installs them
when you quit, never during a show ([Software updates](updates.md)). How
much a computer can drive, and how to keep its output steady:
[Tuning your computer](system-tuning.md).

## Starting the app

Open **qlcconsole** like any app. A small window shows what it's loading
(fixture definitions, plugins, the workspace), then the main window
opens.

From a terminal:

```
qlcconsole -o path/to/show.qlcc     # open a show
qlcconsole -o show.qlcc -p          # open it straight into Operate mode
qlcconsole -k -o show.qlcc          # kiosk: Virtual Console only, operate mode
qlcconsole -w                       # also serve the web interface, to this computer only
qlcconsole -wa --web-bind 0.0.0.0   # ...to the network, with logins (see Web access)
qlcconsole -f -o show.qlcc          # full screen, as QLC+ 4's -f ("-f resize" fills the screen by size)
qlcconsole -h                       # every option
```

To start on the show you had open last, tick **Settings ▸ qlcconsole ▸ Open
the last show** (this computer's, off at first). It opens the top
of **File ▸ Open Recent**; a show named with **-o** is opened instead. Either
way the app opens on the page the show was saved on.
Hold **Shift** while the app starts to skip it once, for a show that will
not load. If that show has moved or been deleted, the footer says **Last
show not found** and the app starts empty.

Always pass the show with **-o**. A bare file name on the command line is
not opened — and saving then can write an empty workspace over it.

A show is one file (**.qlcc**, or QLC+'s **.qxw**), never a folder.
Choosing a folder in **File ▸ Open** goes into it. A folder named with
**-o**, or an entry in **File ▸ Open Recent** that is now a folder or has
gone, is not opened: the app says so (“Shows” is a folder, not a show.
Choose a show file (.qlcc or .qxw) inside it.) and offers **Open…**,
starting in that folder. The show already open stays as it is, and
nothing is written.

Web access is off unless started with **-w** or the show asks for it
(**Settings ▸ Web Pages ▸ Start web pages with this show**), and
listens on this computer only unless told otherwise; see
[Web access](other-improvements.md#web-access) for reaching it from a
tablet and setting up users.

### Show files

- **.qlcc** is qlcconsole's own format, and what **Save As** starts on.
- **File ▸ New from Template** starts a new show from a ready-made stage
  instead of an empty one: a drawn stage with its lights hung and patched,
  groups, stage targets, colours and levels, and no cues yet.

  - **Show-choir stage (classroom)**: the course's teaching stage: risers, trusses, audience towers, 68 lights
  - **Theatre stage**: proscenium, drapes and cyc; front light in six areas, tops, cyc lights, four moving specials: 32 lights
  - **Rock band stage**: three trusses and a drum riser; washes, spots, beams, blinders, strobes: 43 lights
  - **DJ stage**: a booth, one truss, two totems; moving spots and washes, pixel bars, strobes: 28 lights
  - **Dance stage**: cyc and three wings; side light on booms at shin, waist and head, tops, four movers: 49 lights
  - **Band and choir concert**: choir risers and room for a band; a white wash, colour, two solo spots: 36 lights
  - **Assembly or talk**: lectern and panel table; 20 lights, none moving

  The lights are common models, there to be swapped for the ones you have:
  change them on the **Fixtures** tab, move them in the **Lighting Studio**.
  A template opens untitled, so **Save** asks for a name and the template
  stays as it was, and at the **Standard** level, so the Workbench and the
  tabs a pro uses are there (a Teaching show keeps its saved level). Nothing
  in it is patched to an output, so it sends nothing until you patch it.
  It opens on the stage it made, in the **Lighting Studio**, and a line above
  the tabs says what is in it and what comes next, with **Go to the Show
  Tree** for when the stage is yours.
- **.qxw** (stock QLC+) opens fine, and **Save** writes a show back in the
  format it was opened in. **Save As** offers it too (**QLC+ 4
  Workspaces**), and starts on it for a show opened from a .qxw. A .qxw
  saved here keeps the rig, palettes, looks and layers, but not the show's
  own copies of definitions and scripts (below): save it as .qlcc before
  taking it to another computer. See [Saving for QLC+ 4](#saving-for-qlc-4)
  for what QLC+ 4 itself reads from it.
- **Beside the show** live its pictures (truss socks and tower faces, in
  **images**), its venues (*Show*.venues.xml) and, while there are unsaved
  changes, its recovery copy; and the folder **Earlier Saves** (below).
  **Save As** to another folder copies the pictures there with the new show.
- **Autosave** writes a recovery copy every 5 minutes while there are
  unsaved changes (**Settings ▸ qlcconsole ▸ Autosave**: on or off, 1 to 60
  minutes); the footer reads **● Unsaved changes**, then **Autosaved** and
  the time. The copy is written again only when something has changed. For
  a saved show it is *Show*.qlcc.*computer*.autosave beside it, one for each
  computer, and opening the show (**File ▸ Open**, the recent list, `-o`)
  after a crash asks **Recover the unsaved changes from** *time*?: **Recover** opens
  the unsaved work under the show's own name (still unsaved: **Save** writes
  the show), **Open the Saved Show** opens the show and keeps the copy beside
  it as *Show*.qlcc.autosave-*date-time*, **Cancel** opens nothing. At
  start-up the question is in the start-up window. Recovered, a line at the
  top says so (**Save** keeps the work), and where the show was when it
  stopped, with **Go to Operate**. A show that stopped in Operate opens on
  the **Run** tab, still in Design until you say go. When another computer
  saved its own version meanwhile, the line says that too, after the rest,
  with **Open the Other Version**. Nothing writes over the
  copy before you answer. Opening a show is something you do on purpose, so
  it asks in Operate too. Saving, or a clean quit, removes the copy.
- **A show never saved** has its recovery copy in your user folder. The next
  start asks **Recover the show from** *time* **that was never given a
  name?** Recovered, it is the show that is open: the last show (or the one
  after `-o`) is not opened over it, so **Save** it under a name first.
  **Don't Recover** keeps it as untitled.qxw.autosave-*date-time* in the
  same folder.
- **If a recovery copy can't be written** (a full disk, a folder you can't
  write to), the footer turns to **⚠ Autosave failed**; hover it for why,
  and save the show.
- **The last 10 saves are kept, and one a day before that.** Each time you save, the save it replaces
  goes into the folder **Earlier Saves** beside the show, named by when it was
  saved (*Show* 2027-01-09 21.14.05-0500.qlcc). **File ▸ Earlier Saves** lists
  them, newest first, each with its number of cues; the last save is on top and
  a tick marks the one that is open. Choosing one opens it as the show, and
  nothing is replaced yet: look at it, or at the next one, and **Save** when it
  is the one you want. The save it replaces is kept as well, so you can always
  go back. **Back to the Last Save** in the line above the tabs drops it again.

  - It is the show's own file that is kept, not its venues file or its
    pictures.
  - Ten quick saves don't push out yesterday's: the last save of each day
    stays too, for the last 14 days you saved on, under a line in the list.
    To keep one for good, rename it in its folder, or open it and **Save
    As…**.
  - In a synced folder the list has the saves of every computer.
  - The folder's files are ordinary shows. **File ▸ Open** on one opens it as
    the show it belongs to, also when the show itself was deleted.
  - Not in Operate, as **Open** and **Open Recent** aren't: go to Design first.
- **A show that can't be read** offers the save before it: **Open That Save**
  opens it as the show, and the unreadable file stays until you save.
- **What you're still typing is saved too.** **Save**, **Save As…**, **New**,
  **Open** and quitting take the text in the field you're in as if you had
  left it, and you can go on typing. The recovery copy takes a note you're
  still typing; a name or a number goes in when you press Return or leave
  the field.
- **A save that can't finish never spoils the show.** The new file is
  written beside the old one first and takes its place in one step; if it
  can't be written whole, the old one stays as it was and the error names
  the file. Make room or Save As
  somewhere else.
- **Two computers, one synced folder.** If another computer saved the show
  while it was open here, **Save** asks instead of writing over it.
  **Save As…** keeps both: yours goes under a new name (*Show* (2).qlcc is
  offered). **Replace** gives yours the show's name and keeps the other
  version beside it as *Show* (other copy *date-time*).qlcc. **Cancel**
  saves nothing. In Design a line above the tabs says so within half a
  minute of the other version arriving, before you have done an hour's
  work on the old one. The same goes for the venues file: the other
  computer's version is kept as *Show* (other copy *date-time*).venues.xml.
  Each computer has its own recovery copy, so one left open doesn't write
  over the unsaved work of one that crashed. When you open the show and a
  copy was made before the show was last saved, or by another computer, the
  question says so and names the computer, and **Open the Saved Show** is the
  answer Return gives. Another computer's copy is never moved or removed: it
  may still have the show open.
- **Both saved before either had the other's**, at the same moment or with
  one of them off the network: the sync program makes the later save the
  show and puts the other beside it (Syncthing: *Show*.sync-conflict-….qlcc,
  Dropbox: *Show* (… conflicted copy …).qlcc). That one's last changes are
  not in the show. A line above the tabs says so when the show opens, and
  within half a minute if it was open, on each computer until that version
  has been opened there or made the show. **Open the Other Version**, or **File ▸ Earlier
  Saves ▸ Other Version**, opens it as the show; **Save** then makes it the
  show and keeps the one it replaces, **Back to the Last Save** drops it. The
  file itself is never removed: delete it when you no longer need it.
  Editing on one computer at a time is still the simplest way: the app
  doesn't merge two versions of a show.
- **What changed since the save?** Click **● Unsaved changes** in the
  footer (hover says how many). A list opens, newest first: the time, what
  sort of thing (cue, layer, look, target, fixture, settings) and what was
  done. Edits of the same cue or palette are joined: "2 Chorus — Colour,
  Dimmer (2 edits)". Double-click a row (or **Go to**) to select it in the
  Show Tree, the Library or Fixtures. **Save** saves the show, **Undo
  last** takes back the newest change, **Close** puts the list away; it
  stays up beside your work and follows it. The list is Undo's own
  history since the last save, plus fixtures added, patched or removed.
  Other edits (settings, values held in the programmer) are only counted
  as "Other changes", so the list says "some may be listed by area only":
  it is a guide to what you did, not a complete diff. Undoing a change
  removes its row; a change undone past the save is not listed.
- A .qlcc **carries its own copies** of every fixture definition, effect
  script and RGB script it uses that isn't part of the app, so it opens
  complete on another computer; where that computer's copy differs, the
  show keeps its own until you choose. See
  [Opening a show on another computer](fixture-manager.md#opening-a-show-on-another-computer).
  **File ▸ Collect for Transfer…** writes the show, those files, its
  venues and its pictures into one folder.
- This computer also keeps a copy of every non-shipped definition a show
  uses — the **show cache** — for shows saved as .qxw. See
  [Missing definitions and the show cache](fixture-manager.md#missing-definitions-and-the-show-cache).
- A show kept in a **cloud folder** (iCloud, Dropbox, Synology…) is saved
  safely; see [Cloud storage](other-improvements.md#cloud-storage).

### Save and quit from another computer

With no one at the screen, a signal over ssh (Mac and Linux) saves the
show:

```
pkill -USR1 -x qlcconsole    # save, and keep running
pkill -USR2 -x qlcconsole    # save, then quit
```

- **In Design** the show is saved to its own file, as **Save** does.
  Nothing is asked.
- **In Operate and Rehearsal it never quits.** The unsaved changes go to
  the show's recovery copy, the show's own file is
  left alone, and the show runs on.
- **If a save fails it stays open**, with the changes still in it.
- **If another computer changed the show** since it was opened here, that
  version is never written over: the changes go to the recovery copy, the
  answer says so, and it stays open.
- A show never saved goes to its recovery copy, offered at the next start;
  so does a show that opened damaged. Then it quits.
- An open menu or dialog is closed first when quitting, as **Esc** does:
  what was typed in it and not yet accepted is lost. **USR1** leaves it
  open.
- While a show is being opened, the signal waits for it, up to a minute.

A plain `kill`, the terminal's Ctrl+C or a dropped terminal session does
what **USR2** does. `kill -9` ends the app at once and saves nothing.

**Did it work?** The last answer is one line in `last-signal.txt` in your
user folder. On a Mac:

```
cat ~/Library/Application\ Support/qlcconsole/last-signal.txt
2026-12-28T10:02:11 pid 4120 SIGUSR2: SAVED /Users/you/Show.qlcc; quitting
```

On Linux it is `~/.qlcconsole/last-signal.txt`. It starts **SAVED**,
**NOTHING TO SAVE**, **RECOVERY COPY SAVED** or **NOT SAVED** with why, and
ends **quitting** or **still running**. Check its time, and that
`pgrep -x qlcconsole` prints nothing once it has quit. These need 0.7: an
older version ends on any of these signals without saving.

### Show settings

**File ▸ Show Settings…** opens [Settings](settings.md) at the pages that are
saved with the show, not on this computer: opening in Operate and the
[PIN](settings.md#operate--pin), the hazards and who watches them
([Spotters](fixture-manager.md#spotters)), the crew stations' phones ([Crew
calls](show-control.md#crew-calls)), output, the show's networks, its tabs and
features, and [Teaching mode](teaching.md). While the show runs in Operate
they open to read. Which button plays which hit is in **Control Surfaces**
([Hit buttons](show-control.md#hit-buttons)).

The File menu is in four groups: opening a show (**New**, **New from
Template**, **Open**, **Open Recent**, **Earlier Saves**, **Import**); saving
it (**Save**,
**Save As…**, **Collect for Transfer…**); this show's own (**Show
Settings…** and **Upgrade This Show…** while the
show has something to upgrade); then **Settings** and **Quit** (in the
qlcconsole menu on a Mac). This computer's boards and desk are **Control ▸
Control Surfaces…**, first in the Control menu.

### Choosing a computer

How big a show one computer can run, measured on the 0.3.0 release
candidate with a load heavier than a real show (170 RGB fixtures per
universe, a look on each, and chasers, RGB matrices, EFX and cue lists all
running at once):

| Computer | Runs smoothly |
|---|---|
| Raspberry Pi 5 | up to about 100 universes |
| Intel Core i7 laptop (6 cores), Linux | up to about 256 universes |
| Apple M4 Mac | up to about 768 universes |

Sending the DMX is not what runs out first: an M4 Mac sent 1,024
universes of Art-Net, every channel changing, at 50 fps (2026-12-18). On
a heavy show the engine's effects run out of time long before that. A typical school or
small-venue show, a few hundred fixtures on a handful of universes, uses
well under one core on any of these; on a Raspberry Pi 5, keep the show
near that size (a 240-fixture show ran for five hours at about half a
core, but a show with dozens of RGB matrices and chasers added kept three
of its four cores busy and fell behind). Heavy Art-Net *input* (a dozen
or more universes coming in) slowed the windows and the web interface in
0.3.0; 0.4.0 fixed it, and the output kept its rate in both. On Linux, the light timing is steadier when the
app may use real-time priority (an rtprio limit for your user).

The measurements, charts and method are on the
[Performance page](https://github.com/sandinak/qlcconsole/blob/main/docs/performance.md).

## Finding your way around

![The main window: the top bar, the open tab, the tabs, the footer](../images/getting-started-main-window.png)

1. **The top bar** — one row. On the left, the open tab's own tools (in Build, the
   programmer strip's Highlight, Flash, Park…); in a narrow window, what
   doesn't fit is under **»**. On the right, the show controls:
   **Stop All** (the panic button; its arrow offers **Fade and stop**),
   **Blackout** and **Blind** (with their names in a wide window; in a
   narrower one icons only, so they fit at 1024 wide: hover one for its name
   and shortcut), and one **mode button** that reads the
   mode you are in, **Design** or **Operate** (green), and switches to the
   other when clicked. **Blackout** lights red and **Blind** blue while they
   are on (in Operate, Blind shows the cue you are editing on the screens
   only: the Blind view).
2. **The open tab** — here the Show Tree.
3. **The tabs**, along the bottom.
4. **The footer** — is the show ready to run, what GO plays next, what is
   unsaved, the venue and the boards. Each chip has a small icon that says
   what it reports; hover one for its name.

   | Icon | Chip |
   |---|---|
   | check in a circle | Readiness (Ready / Not ready) |
   | map pin | Venue |
   | lightning bolt | Power estimate |
   | clock | Timecode |
   | play and bar | The next cue |
   | fader | Grand Master (and a master held below full) |
   | gauge | Engine load |
   | checklist | Show Review |
   | game controller | Pad |
   | controller board | Control surfaces (one chip per board) |
   | pencil in a circle | Edit Live |
   | lamp | Selected fixtures |
   | warning triangle | Hazards, move in black |
   | disk | Saved / unsaved |

   **View ▸ Footer** lists every chip with its icon: tick one to show it,
   untick it to put it away on this computer; **Reset Footer** brings them
   all back. Right-click a chip in the footer and choose **Hide** to put
   that one away. The chips
   that report a safety state (Ready / Not ready, hazards, Edit Live, the
   Pad, overrides, test mode, a desk that is not patched) and the
   **STUDENT** mark are greyed and ticked: they are always shown. When the
   window is narrow the footer drops the least important chips first; a
   chip that loses its room shrinks to its icon before it goes. The mode
   is the top bar's one **Design** / **Operate** button, not a footer chip.

**Settings ▸ Appearance** can put the show controls in the status bar
instead, at its right end beside Ready and the other show chips: the top
is then the tab's own tools alone. It changes at once, no restart, and the
shortcuts are the same either way (⌘⇧Esc (Ctrl+Shift+Backspace on Windows and Linux) Stop all, ⌘F12 Design / Operate).
There, they are icons only (their tooltips name them), and the footer's own
BLACKOUT chip steps aside for them. A tab moved to a window of its own
keeps its tools at its own top.

The tabs follow the order a show is built in:

| Tab | What it's for | Guide |
|---|---|---|
| **Connections** | How the console is wired: protocols, interfaces, the universes they carry, what each universe is sending | [Connections & patch](connections.md) |
| **Fixtures** | The fixtures in the show, the inventory, groups and their head layouts, patching | [Fixture Manager](fixture-manager.md) |
| **Lighting Studio** | The physical rig: structures, where every fixture hangs, the network, the 3D Rig Overview | [Lighting Studio](lighting-studio.md) |
| **Functions** | Every function by type, as in QLC+ (Classic QLC+ and Everything views only) | [Coming from the Functions window](build.md#coming-from-the-functions-window) |
| **Build** | Scenes built from looks, looks built from palettes and effects (Everything view only) | [Build Tab](build.md) |
| **Show Tree** | A show as one tree: cue lists, cues and the layers in them; the scenes and chaser are made for you | [Show Tree](show-tree.md) |
| **Shows** | The timeline: tracks, sequences, cues, timecode | [Shows](shows.md) |
| **Virtual Console** | The operator's surface | stock QLC+ |
| **Simple Desk** | Raw channel faders | stock QLC+ |
| **Run** | The operator's full-screen cue runner | [Show Tree](show-tree.md#the-run-tab) |

Which of these you see depends on the view (below).

### Design and Operate

The app is always in one of two modes, and the mode decides what a click
can do. **Design** is for building: you see what you make, and nothing
you didn't start runs. **Operate** is for the show: it runs for real and
the things that could spoil it are locked. Switch with **⌘F12**, the top
bar's mode button or the footer's mode chip; a show can
open straight into Operate (**Settings ▸ Operate & PIN ▸ Open this show in
Operate**, or **-p**).

| | Design | Operate |
|---|---|---|
| The patch (Fixtures, Connections) | Edit freely, or press **Lock** there to hold it once it's right | Locked: a bar says *Operate: the patch is locked*, with a **Design** button |
| The Workbench and Show Tree previews | Play live on the rig, so you see what you build | Off the stage, which keeps the show until a GO, or **Play Live** in the Workbench |
| GO | Works, for trying a list out (a line offers **Switch to Operate**) | Runs the show |
| Show-only fixtures (lasers, foggers, flame, curtains) | Held: nothing fires them | Fire only from the show: a GO; in Rehearsal, a Simple Desk channel you move too (a [hazard](fixture-manager.md#hazards-and-arming) only while it is armed) |
| Triggers, a board's keys, a VC button's input | Only what is armed (selected) | All of them |
| A Blackout key on a board | One press (by default) | Held for a second (by default: Settings ▸ Control Surfaces) |
| Going back to the other mode | — | Asks *Go back to Design?*, or for the show's PIN where that is ticked |

The Grand Master, the emergency stop and the footer's **Stop** work in
both. Going back to Design always asks first (0.7), from the button or its
**▾**: with nothing running,
*Go back to Design?* (**Go to Design**, or **Stay in Operate**, the default
for Return and Esc); while cues run, **Stop the Show and Edit** stops them
all and **Keep Running** stays. A show set to ask for its PIN there asks
for that instead. The phone's toggle (web access) skips the *Go back to Design?*
question: nobody may be at the console to answer it. A board's
**SHIFT + Design/Operate** skips it too when nothing is running (the
Shift held with the key is the confirmation); a running show or a PIN
set to be asked for there still asks. See [Running the show](#running-the-show) and
[Show only](fixture-manager.md#output-rules).

### Rehearsal mode

**Rehearsal** sits between the two, for a tech rehearsal: the show runs
for real, as in Operate, and the show itself stays open to change. Choose
it from the mode button's **▾** (Design, Rehearsal, Operate) or with
**Ctrl+Alt+F12**; the button and the Run tab's chip say **REHEARSAL** in a
colour of its own.

- **As in Operate:** the cue lists own the stage; boards, pads, the phone,
  triggers and the Virtual Console are live; show-only fixtures fire from
  the show; the patch, fixtures, universes and the show's settings are locked.
- **As in Design:** picking a cue in the Show Tree or the Workbench shows
  it on the rig (a GO takes the stage back, as in Design), and every cue,
  look, timing and note edit works. **Stop List** takes one press, and a
  double-click on a Run tab cue goes to it.
- **No PIN** to leave it, and **Before the House Opens** is not offered
  going in (it is still offered going on to Operate). Going to Design
  while cues run asks first, as from Operate; with nothing running it just
  goes. Going on to Operate turns Blind and Edit Live off.
- **N** on the Run tab writes a note on the cue that is live, for the
  Show Tree's notes. Afterwards **All Notes…** offers **This rehearsal**
  (and picks it the first time): the notes written while Rehearsal mode
  last ran.
- **Each list's run is kept**: when every GO was pressed. **Keep Timing
  (n)** on the Run tab makes it the list's calling times, which
  [Rehearse a cue list](shows.md#rehearse-a-cue-list) then calls.

### Views

**View ▸ Workspace** picks which tabs the main window shows:

- **qlcconsole** — seven tabs, in show order: Connections, Fixtures,
  Lighting Studio, Show Tree, Timeline (QLC+'s Shows), Virtual Console and
  Run. **Simple Desk** opens when you ask for it (**Window ▸ Simple Desk**, ⇧⌘D)
  as a tab with a close button. Build and Functions are in Everything
  (**Window** switches there for them, with a line to come back). Build keeps running hidden: the
  Show Tree borrows its Workbench and its programmer strip. The **Rig Overview** (⇧⌘R) opens in its
  own window, kept in front of the main window.
- **Classic QLC+** — the QLC+ tabs in QLC+'s order and names: Fixtures,
  Functions, Shows, Virtual Console, Simple Desk, Inputs/Outputs (the
  Connections tab), with QLC+'s toolbars: the main one (New, Open, Save,
  Save As, the [DMX Monitor](#the-dmx-monitor), the Rig Overview, the
  address tool, Full Screen, help, dump, live edit) and the Fixtures and
  Functions tabs' full rows of buttons. The footer shows only
  the Grand Master and Ready.
- **Everything** — every tab (Shows reads Timeline here too).
- **Custom…** — your own set. It opens the **Tabs & Features** window, and it
  is the ticked one once you change the show's tabs or [features](#features).

In **Tabs & Features**, click a tab to show or hide it, and drag it into
place. Connections (where a dead output shows) is always
first and Run (the pad's status) always last; they have no box to untick. The choice is saved with the show and comes back when it
opens; a show without one gets its view's tabs, and Restore Defaults puts
them back (and the features the show starts with).

Pick **qlcconsole** or **Everything** and you get that view as it comes, with
every tab of its own and the features the show starts with. Your Custom set
is kept until the show is closed: **Back to Custom**, in the line at the top,
brings it back, and **Custom…** opens on it. Classic QLC+ keeps QLC+'s own
tabs whatever the show has: there the tab list is greyed, and the features
below still switch.

### Levels

The **level** sits beside the view in **View ▸ Workspace**: **Student**,
**Standard** or **Advanced**. The view picks the tabs, and the level picks
how much each tab shows. The level is saved with the show, so a show handed
to a class carries its level to every student's computer.

- **Student** — the Show Tree, Run, focus calls, the Lighting Studio and
  the Virtual Console: everything course Levels 0 to 2 use. Build,
  Functions, Simple Desk and the Timeline are put away, and so are the
  menu items a class doesn't need (importing, the DMX Monitor, the
  Fixtures menu's tools, Live Edit, timecode). Inside the tabs that stay,
  what a class only reads is greyed, with the level in its tooltip: the
  Show Tree's **✎ Workbench**, move in black, a cue's mixing, text colour
  and timecode, **Focus This Cue** and the venue focus cue, converting and
  detaching a list; the Fixtures tab's inventory, patching, group folders,
  definitions, plot symbols and power; the Lighting Studio's
  Add menu, its Power, DMX, Network and Owner views, and **Edit Focus
  Calls** and the Venues. **Venue Focus…** and **Practice** stay.
  Connections is read, not changed: the universe's settings, **Undo
  Patch Change** and **Test** are greyed, nothing
  is renamed in place, and the right-click offers the patch list (with one
  greyed line for the rest); **Rescan** stays. Show control & sync (OSC,
  MIDI Show Control, timecode) and web access are greyed, and so is each
  control surface's **Set Up…**. The Virtual Console is pressed in
  Operate, not built: its Add, Edit and look items and its Settings are
  greyed, and a click on it in Design says so (**Make VC Page** builds a
  class's pages). Making fixture groups and a group's head-layout grid, name
  and owner are greyed; its **Group master** tick stays. In **Settings**,
  Output, Web Pages, Performance and AI Assist show what is set, greyed,
  under a line with **Switch to Standard**; Network's Phones' Wi-Fi is greyed too. A fix in the footer's list or in Show Review
  that would open a put-away place (patching, a definition, this
  computer's tuning) says its level on its button and, clicked, offers the
  switch. The footer shows **STUDENT**.
- **Standard** — every qlcconsole tool. A show made before levels opens
  at Standard, exactly as it did.
- **Advanced** — Standard, and the expert tools: the Look Editor's
  **Script ▾** (writing your own effect scripts) is here, and so are three
  boxes in Settings, their names in teal (greyed at Standard, with the level
  in their tooltip):
  Editing's **Effect Scripts**, Updates & Security's **Scripts** and
  Performance's **Engine** (frame rate, output thread priority, Copy Engine
  Diagnostics: [The engine](system-tuning.md#the-engine-advanced-level)).
  The Show Tree's layer rows show the raw value beside a palette's name
  (*Warm Red [#FF2000]*, *Half [DMX 128]*). Connections has QLC+'s own
  **Universes** page beside **Devices**, which does everything it does. The
  footer says nothing at Standard or Advanced:
  View ▸ Workspace has the ticked level.

Nothing is ever a dead end. A greyed item, in a menu, on a toolbar or on
a page, says its level when you point at it and, clicked, offers the
switch. A menu that has items put away ends with
**More at Standard…**, and the **Window** menu has **More Tabs at
Standard…**. Each one says what is there and offers **Switch to
Standard** in the line above the tabs. A link or a button that leads to a
put-away tab says the same thing, and so does a Show Tree command
(`mib`, `wb`, `detach`…), a double-click that would open the Workbench, and
the shortcut of a put-away item: each answers in that line, with the
level's name and **Switch**, never silently. It never switches by itself. Click the
footer's **STUDENT** mark, or use View ▸ Workspace, for the three levels.

What a level puts away is **hidden, never stopped**. A cue that uses an
effect still plays it at Student. These are never put away, at any
level: **Stop All**, **GO**, **Back**, **Sub GO**, **Sub Back**,
**Blackout**, **Blind**, the mode button, the **Grand Master** and the
footer's readiness.

Levels don't apply in **Classic QLC+**, which shows QLC+'s own tabs in
full. A show set to Student switches to the qlcconsole view, with **Back
to Classic QLC+** in the line above the tabs.

In a [Teaching](teaching.md#levels) show, going up a level asks for the
instructor's PIN.

### Features

The same window (**View ▸ Workspace ▸ Custom…**) turns **features** off and
on for the show, and so does **Settings ▸ Tabs & Features**. A show that never
tours needs no venue chip; a class that doesn't use a desk needs no
Control Map. A feature turned off is **put away**, and nothing it does to the
rig stops: its footer
chip, its menu items and its pages go, the show keeps everything it had
for it, and ticking it again brings it all back as it was. A show starts
with every feature on but **Blocking**, which waits until you ask for it.
An older show opens with every feature on, and Blocking if it uses it. The
choice is saved with the show, as the tabs are.

| Feature | Off, it puts away |
|---|---|
| **Venues** | The venue chip (while no venue is applied), **View ▸ Venue…**, and **Focus ▸ Venues** and **Focus Report…** in the Lighting Studio |
| **Power Estimate** | The footer's power chip, the **Power** folder in the Fixtures tab's tree and the fixtures' right-click **Power** menu, and the plot's **Power** overlay. The estimate itself stops too |
| **Grand Master** | The footer's Grand Master fader (the Grand Master still applies) |
| **Speed Masters** | The footer's speed masters (what follows them still does) |
| **Engine Load** | The footer's Load chip |
| **Show Review** | The Review chip, its marks on Show Tree cues, the re-check after each change, and the readiness list's **Show Review…** button |
| **Control Surfaces** | The Control Map's triggers and encoder bank, **Assign to Control…**, and the Run tab's **Pad** button while the pad has nothing to say |
| **Focus Calls** | **Venue Focus…** and **Edit Focus Calls…** (the Lighting Studio's Focus menu, the Run tab, the Show Tree's cue Focus menu) and **Make This a Venue Focus Cue** |
| **Blocking** | The **Blocking** row on a cue's page and its right-click **Blocking ▸**, the Library's **Blocking** folder, and the Lighting Studio's **Blocking ▾** button. A cue that has a [blocking](stage-targets.md#blocking) keeps it, and **Record Moves in Cue** stays |

Some things have no switch:

- **A live state is never hidden.** The Grand Master below full, or a
  speed master away from its tempo, is said in the footer (**GM 30%**,
  **Speed 1 ×0.50**) while its own chip is put away, by the feature or
  hidden from the footer. A venue applied keeps its chip with Venues off:
  turning Venues off while one is applied asks first (**Clear the Venue
  and Turn Off**, **Keep It Applied** or **Cancel**), and the dialog's
  Venues row says which venue is applied. Cleared, its corrections leave
  the rig and the chip goes; kept, the chip stays and reads **Venue: PMS ·
  Venues off**, its tooltip saying why.
  The Run tab's **Pad** button stays while the pad has a state to say
  (running the show, **Stopped** after the emergency stop).
- **The emergency stop is never hidden.** With Control Surfaces off, the
  **Emergency Stop…** button stays under the Control Map, a learned stop
  still fires ALL OFF. What a live control does is never put away: a
  learned trigger still fires.
- **WLED** is always on.
- **The follow spot** appears by itself: the Rig Overview's **Operator**
  and **Operator plan** views and a target's **Follow-spot aim height**
  are offered once a scene in the show has a Followspot effect, and not in
  a show without one.

![The Classic QLC+ view](../images/views-classic.png)

The same show in **Classic QLC+**:

1. QLC+'s main toolbar: New, Open, Save, Save As, the DMX Monitor, the
   Rig Overview, the address tool, Full Screen, help, dump and live edit.
2. The tab's own row of buttons, as in QLC+ (here the Fixtures tab's).
3. QLC+'s tabs, in QLC+'s order and names.
4. The footer: Ready, the Grand Master and the mode.

A view only shows and hides tabs. The show itself doesn't change, and
nothing on a hidden tab stops working. The view is saved with the show: it
marks the show changed, but it isn't an undo step. QLC+ ignores it when it
opens the file. A show saved without a view opens in **Classic QLC+** if
it is an old QLC+ show with no Show Tree, and in **qlcconsole** otherwise.
A new show, and the first launch, start in **qlcconsole** — or in
**Classic QLC+** with **Settings ▸ qlcconsole ▸ Start new shows in the
Classic view** ticked (this computer's setting, off at first; a show you
open keeps its own view). **View ▸ Workspace** is the one place to change
a show's view.

Choosing a tab the view hides (from **Window** or a link such as *Open in
Build*) switches to **Everything**. A line above the tabs says so and has
a button to go back. A tab broken out into its own window stays there
when the view changes. If the new view hides that tab, closing its window
puts it away instead of back on the tab bar. After **File ▸ Upgrade This
Show…** gives a Classic QLC+ show a Show Tree, a line above the tabs
offers the **qlcconsole** view, once. So does saving a .qxw as a .qlcc in
Classic QLC+. The first switch on a computer is followed by
[five short steps](coming-from-qlc4.md#what-changed-in-five-steps) on what
is different.

A show whose Virtual Console plays Show Tree content (a **Cue Runner**, or
a button, Cue List or slider on a Show Tree cue list or hit) says so in the
Classic QLC+ footer: *This show uses the Show Tree. Open the qlcconsole
view to edit it.* Its **Switch to the qlcconsole View** button changes the
view; nothing changes it for you. **×** puts the line away until the show
is next opened. In Classic QLC+ that content still plays (GO on a Cue
Runner, a hit's button); only editing it needs the qlcconsole view, where
the Show Tree and Run tabs are.

**Window** lists the view's tabs in their order, numbered as you see them:
⇧⌘1 is the first tab on screen, ⇧⌘2 the next, and so on (⇧⌘0 the tenth).
Change the view and the numbers follow it; in the qlcconsole view
Connections is ⇧⌘1, the Show Tree ⇧⌘4 and Run ⇧⌘7, in Classic QLC+
Fixtures is ⇧⌘1. The tabs the view hides are listed after them, with no
shortcut. Shift-click
a tab to break it out into its own window; Window brings it back.
**Functions** (QLC+'s Function Manager — chasers, EFX, RGB matrices,
scripts, audio, video) is the stock tab in the Classic QLC+ and Everything
views; **Window ▸ Functions** opens it, switching view from qlcconsole.
Build edits any of them in the Workbench. **View ▸ Rig Overview** (⇧⌘R) opens the whole rig
in 3D.

**View ▸ Full Screen** (⌃⌘F on a Mac, Ctrl+F11 elsewhere; ⌘F11 too, as
QLC+ 4 had it) fills the screen with the main window; again puts it back.
Classic QLC+'s toolbar has it, and **-f** starts the app that way.

### The DMX Monitor

QLC+ 4's **Monitor**: a box for each patched fixture, its channels and
their values as they go out, live. **View ▸ DMX Monitor**, or the monitor
button on Classic QLC+'s toolbar (where QLC+ had it), opens it in a window
of its own. Pick **All universes** or one; show the channels as DMX
addresses or the fixture's own numbers, and the values as 0-255 or
percent. A fixture added while it is open shows up. The Lighting Studio is
the Monitor's 2D view here, as a tab.

### Saving for QLC+ 4

QLC+ 4 opens a .qxw saved here: every fixture, group, channel group,
palette and function (scenes, chasers, collections, EFX, RGB matrices,
sequences, shows, scripts) as you saved it — the gate checks this
against QLC+ 4.14.4's own engine on every build. What only qlcconsole has
it reads past and leaves out, and drops the next time it saves: the Show
Tree (cue lists, cues and hits), the speed masters, the power plan, the
network map, the timecode source, parked and marked channels, focus
calls, the Lighting Studio's rigging (trusses, towers, scenery), Cue
Runner and Show Control widgets, and a venue's house fixtures (those are
in the venue file beside the show, which QLC+ doesn't read). The
Inventory's fixtures (staged, not patched) go in a part of the file of
their own: QLC+ 4 has no unpatched fixtures, and used to take every one
as patched at universe 1, address 1, keeping the first and deleting the
rest — and any real fixture patched there. It now leaves them out, and
qlcconsole reads them back.

The Teaching, Operate and web access settings and Effect Control widgets
are left out too.

When a .qxw you save holds any of these, the line above the tabs says
which, with how many of each (for example "the Show Tree (3 cue lists, 24
cues)"), once for that file, after the save is done — it never stops the
save. **Save as .qlcc…** there keeps a copy with everything; the .qxw
stays as you saved it. **Don't ask again for this show** turns the line
off for that file (on this computer; the show itself isn't changed).

**Design and Operate.** In **Design** mode (the default) you build: the
open scene plays live so you can see it, and nothing runs that you didn't
start. **Operate** (⌘F12) runs the show for real — and locks the editing
that would disturb it (moving fixtures, re-patching). The mode shows in
the footer.

![The footer: readiness, grand master, speed masters, what's next, mode](../images/footer.png)

1. **Ready** / **Not ready (N)** — click it for the list. With nothing
   patched to an output it reads **No outputs: preview only**, in grey.
2. **GM** — the grand master, over everything that's sent.
3. **Speed masters** — one button per master the show uses, showing its
   tempo; click one to set it
   ([Speed masters](effects.md#speed-masters)).
4. **Next:** — what the main cue list's GO (⌘↩) plays next; click it to
   bring the Run tab forward
   ([Show control](show-control.md#whats-next-and-go-from-anywhere)).
5. **DESIGN** / **OPERATE** — click to switch.

Others appear when they have something to say: **Overrides** (amber)
while something holds the rig, **MTC** once a timecode source is picked,
the **power estimate** for a show with its power set up, and **Load** if
you turn it on.

**View ▸ Footer** shows and hides the footer's chips. To hide one where it
stands, right-click it and choose **Hide**: the menu is about that chip only
(Review and the control surfaces have their own actions above it), and
**View ▸ Footer** brings it back. A chip that reports a safety state can't
be hidden, and its menu says so. **Engine load** is off at first. The choice
is this computer's, not the show's. In **View ▸ Footer**, a chip whose
feature is off for the show is greyed and says *off for this show*
([Features](#features) turns it on), and one that is ticked but has nothing
to say yet reads *nothing to show now*. In Classic QLC+ the menu
leaves out the chips Classic's footer never shows (speed masters, power
estimate, engine load, next cue and timecode).

**The footer** says whether the show is ready to run: **Ready**, or **Not
ready (N)** in red — click it for the list (unpatched or clashing
fixtures, universes going nowhere, missing definitions, WLED devices that
don't answer or aren't set up for the show…), each with its fix. **Load**,
when turned on, is how much of each 20 ms DMX tick the show is using;
**MTC** is the timecode source. See
[Readiness footer](other-improvements.md#readiness-footer).

## Tips

Now and then a tip appears at the left of the footer: one sentence about a
faster way to do what you just did, with **Show Me**, **Got It** and **⋯**.

- A tip shows **once** on a computer, and only in **Design**. None appears in
  Operate, while a cue list runs, or during a rehearsal, and a tip on screen
  goes the moment the show switches to Operate.
- **Got It** puts it away for good. **Show Me** takes you to the place it
  means. **⋯ ▸ Don't Show This Tip** turns that one off, and
  **⋯ ▸ Turn Off Tips** turns them all off.
- **View ▸ Tips** turns tips on and off. **Settings ▸ Appearance ▸ Tips** is the
  same switch, with **Show Again** (every tip you've seen or turned off
  can show again, and the offers you answered "Never" to ask again) and
  **All Tips…** (every tip at once, each with its own box).
- A tip never pops up over a dialog or a notice, and at most one shows every
  10 minutes.
- Each tip is for some levels: Student tips say where things are, Standard
  tips name a faster way, and Advanced gets only a few. In a Teaching show
  the instructor can turn tips on for students (see
  [Teaching mode](teaching.md#tips-for-students)).

The tips:

| Tip | When it shows | Levels |
| --- | --- | --- |
| A game pad aims lights faster than a board's encoders. Plug one in to try it. | You aim a light with an encoder bank's Position and no game pad is connected | Student, Standard |
| New to Build? Scenes hold looks, and looks are made of palettes. | The first time Build opens (**Show Me** opens "Building a look") | Standard |
| ⌘Z brings back what you just deleted. | You delete a cue or a layer in the Show Tree | Student, Standard |
| F1 opens the Help for whatever you're looking at. | The third time you open a guide from the Help menu | Student, Standard |
| Right-click a cue in the Show Tree for everything it can do. | You pick a cue in the Show Tree (**Show Me** opens its menu) | Student |
| Shift-click a tab to open it in its own window and see both at once. | You swap between the same two tabs six times in two minutes | Standard, Advanced |

## Workflow 1 — a new show, designing first

The way a show is usually planned: decide the rig, then patch it. Nothing
needs an address until the end. **File ▸ New** opens on the **Fixtures** tab,
and an empty Fixtures tab and an empty Lighting Studio plot each offer these
first steps as buttons: **Add to Inventory…**, **Add Truss…**,
**Add Platform/Riser…** and **New from Template…**.

1. **Stock the inventory.** Fixtures tab → **Add to inventory**: the
   fixtures you have or will hire, with no address yet. They're real
   fixtures — you can place, group and program them; they just don't send
   DMX. ([Inventory](fixture-manager.md#inventory-design-the-rig-before-patching))
2. **Build the rig.** Lighting Studio → **Add** (**Add Fixture** there adds
   to the inventory and sets what it makes down where you clicked): trusses,
   platforms, steps, boxes, scenery (cyc, drapes, walls), fountains. Towers,
   booms, electrics and stands are on the plot's right-click ▸ **Add Here**.
   Double-click any of them for its editor.
   ([Stage structures](lighting-studio.md#stage-structures))
3. **Put the fixtures on it.** Drag them from the **Inventory** panel onto
   a truss, tower or deck — they mount where you drop them. To move a
   fixture already on the plot onto a structure, **hold Shift as you drop**
   (a plain drag only moves it); a row of fixtures on a set of steps goes
   on with **Mount on → Deck → The deck under each**. Set **Orientation**
   (upright / hung) for anything that pans or tilts.
   ([Mounting a fixture](lighting-studio.md#mounting-a-fixture))
4. **Check it in 3D.** **⇧⌘R** — the Rig Overview. Hide layers in the
   Plot layers panel to see past things; the overview follows.
5. **Draw the network** (optional). **Add → Add Network Node** for each
   Art-Net/sACN node or wireless transmitter, where it'll really be rigged.
   ([Network nodes](lighting-studio.md#network-nodes-and-cable-runs))
6. **Patch.** Select the fixtures → **Patch…**: review the proposal (nearest
   node first, identical fixtures on contiguous addresses, one universe per
   network IP) and **Apply**. For a row of like structures — four towers,
   four step units — right-click one → **Patch Others Like This** so they're
   all addressed the same in their own universes.
   ([Patching](fixture-manager.md#patching-the-patch-dialog))
7. **Wire the universes.** Patch has already sent each universe on a node
   with an IP address to that node, on the interface on that node's
   network (the Patch dialog's summary says which, and why any was left);
   for the rest, in Connections ▸ Devices: select a universe and,
   in its settings beside the list, pick the protocol, the interface and
   the node's port. For a node not heard yet, right-click
   the interface ▸ **Add a Target on This Interface…**. Select a universe
   to see what it's sending.
8. **Group the fixtures** for effects and looks: select on the plot → right-click ▸
   **Group ▸ New Fixture Group (Light Together)…**, or lay a group out from the
   stage. ([Groups](fixture-manager.md#creating-a-group))
9. **Mark the places that matter** — marks, a drum kit, a performer — as
   **Stage Targets**, so moving heads aim at them.
   ([Stage Targets](stage-targets.md))
10. **Build looks.** In the Show Tree, make palettes in the Library
    (colour, dimmer, aim, effects…) and drag groups and palettes onto a
    cue's layers; scenes and collections are made in the Build tab, which only the
    Everything view shows (**View ▸ Workspace**), or by the cues themselves.
    ([Show Tree](show-tree.md), [Build Tab](build.md))
11. **Check the footer** says **Ready**, then run it from the **Run** tab
    (⇧⌘7 in the qlcconsole view), or from Virtual Console or Shows.

## Workflow 2 — the patch comes first

When the rig is already hung and the addresses are fixed (a house rig, a
hired rig with a patch sheet):

1. **Connections**: discover the interfaces and nodes (**Rescan** if one is
   missing), patch each universe out, name the universes.
2. **Fixtures → Add** each fixture at its address — or add them to the
   inventory and use the Patch dialog's **Place selected at universe /
   address** to lay a block in at once.
3. **Lighting Studio**: build the structures and mount the fixtures on them
   (drag from the plot with Shift held, or **Mount on** from the right-click
   menu) so aim, beams and the 3D view know where they are.
4. Carry on from step 8 of Workflow 1.

## Workflow 3 — bringing a show to a venue

1. **Open the show** (⌘O, or `-o`). A .qlcc brings its own definitions
   and scripts; if the footer says some **differ from this computer's**,
   **Review…** them. If it says definitions are missing, click it: they
   come from the show cache, your library, or can be repaired in the
   Fixture Editor.
2. **Pick the room.** Click the **Venue** chip in the footer (or **View ▸
   Venue…**): **Switch Venue ▸** this room if the show has been here
   before, or **New Venue…** for a new one. Its clashes with the show (a
   house light on a tour light's channels, channels the house keeps) are
   listed before it goes on; the room's house rig and patch come in with
   it, and the tour package stays as it is.
   ([House rig and tour package](venues.md))
3. **Connections**: are the nodes there? **Rescan**; check each universe
   goes where it should (**By universe** lists them in order with where
   each goes). Select a universe to watch what it sends.
4. **Check the footer** and work down its list.
5. **Test the rig.**
   - Fixture Properties → **Locate** flashes a fixture; **Test
     orientation** points a mover **straight up / down / out** (named for
     how it's mounted) or at a target, to check pan/tilt and calibration.
   - For LED-strip steps, a look with the **Step Test Pattern** effect
     shows each strip's number, each step's name and a spinner that stops
     if output freezes.
     ([Step Test Pattern](build.md#step-test-pattern))
6. **Power.** Fixtures that draw more than a circuit allows can be held to a
   maximum — measure them once and copy the profile to the same fixtures.
   ([A fixture's maximum draw](other-improvements.md#a-fixtures-maximum-draw))
7. **Focus for the room** if the show has focus calls: **Focus ▸ Venue
   focus** (or the venue menu's **Venue Focus…**); corrections are kept
   for the venue. ([Venue focus](focus-calls.md))
8. **Save.** The show file keeps the tour package and its own patch; the
   room's house rig, patch and focus corrections are kept with the venue,
   in the file beside the show, so there's no need for a copy of the show
   per room.

### Importing into a show

**File ▸ Import** brings things from another file into the show that's
open, without replacing it (**Open** replaces it). Pick what kind of file
it is; each entry's file dialog shows only that kind:

- **From a show file**
  - **QLC+ / qlcconsole Workspace (.qxw, .qlcc)…** — pick the fixtures,
    groups, functions and palettes to bring in from another show. Clashing
    IDs and addresses are sorted out for you, and everything brought in
    points at what came with it: a scene at its groups and palettes, a
    Sequence at its scene, an effect at its bound palettes. An aim keeps
    its target when this show has one of the same name; otherwise the
    summary says to pick it again.
  - **ETC Eos Show (ASCII .asc)…** — see
    [Importing an Eos show](coming-from-eos.md#importing-an-eos-show).
- **Fixtures &amp; patch**
  - **QLC+ Fixtures List (.qxfl)…** — the fixtures and groups of a list
    saved with **Fixtures ▸ Export fixtures** (**Fixtures ▸ Import
    fixtures** does the same). A light whose DMX address is taken in this
    show stays out, and is named when it's done. A list that's cut off or
    damaged brings in nothing, and the message says where it breaks off.
- **Any Supported File…** — one dialog for all of them; the importer is
  picked by the file's extension, as the single Import used to do.

### Importing an Eos show

An ETC Eos show (Element, Ion, Gio) comes in with **File ▸ Import ▸ ETC
Eos Show (ASCII .asc)…**: see [Coming from Eos](coming-from-eos.md#importing-an-eos-show).

## Workflow 4 — a row of like structures

Steps, towers and booms usually come in sets that should all be the same:

1. Build and rig **one** of them completely.
2. Copy and paste it (⌘C / ⌘V on the plot) for the others, or build them
   from a saved **Studio component**.
3. **Mount on → Deck → The deck under each** puts a selection of fixtures
   on their platforms' tops, upright, with nothing floating.
4. Right-click the first → **Patch Others Like This (N)…** and **Apply**:
   each fixture on the others gets the address of the one in the same place
   on the first, in its own structure's universe.
5. **Select ▸ All Similar** on a fixture picks every one of the same model,
   for setting a property (orientation, power profile) on all of them.

## Running the show

- **The Run tab** (⇧⌘7 in the qlcconsole view, ⇧⌘0 in Everything) is
  where a show is played: the cue list, GO and Back, and nothing that
  edits ([The Run tab](show-tree.md#the-run-tab)).
- **Operate** (⌘F12, or the top bar's mode button) — the show runs; editing that would disturb it is
  locked, including programmer faders on the Virtual Console and the Shows
  timeline. The Grand Master still works. GO works in Design too, for
  trying a list out; the first time you press it there in a session, a
  line at the top offers **Switch to Operate**. Going back to **Design**
  while functions run asks first: **Yes** stops them all and switches.
- **Show only** — a laser, fogger, flame relay or DMX curtain given the
  [Show only output rule](fixture-manager.md#output-rules) fires only from
  a GO in Operate: Design, Blind, the Workbench, Locate, Solo and focus
  keep it safe, and the footer says so (**Lasers held: Design**). Cues
  left running from Design hold Show-only fixtures until a GO in Operate.
- **Overrides** — an amber footer chip lists anything holding the rig over
  the show (Park, Highlight, Hold at end, Quick focus, Blind); click it to
  clear them all.
- **Control ▸ Hold at End** — when a show (the Shows timeline) stops or
  ends in Operate, its last look stays on the rig until the next cue
  takes over, instead of going dark. Untick it, or press **Stop All** or
  **Fade and stop**, to let a held look go (the held channels go dark; after
  a stop, a curtain or kabuki it holds stays where it is).
- **Control ▸ Exit Timeline Control** (Operate, while a show runs) hands
  the rig to the Virtual Console while the timeline's playhead keeps
  following timecode; untick it and the timeline takes over again from
  where it now is.
- **Control ▸ Live Edit ▸ Capture Live Edits** records what Virtual
  Console faders and XY pads change in running scenes; **Store** opens
  the list of changes to write into those scenes, and **Undo Last Store**
  takes the last one back.
- **Stop All** (⌘⇧Esc (Ctrl+Shift+Backspace on Windows and Linux)), or its menu's **Fade and stop** (hold the button),
  is the panic button. The lights go dark at once, whatever fade out their
  looks have; **Fade and stop** is the soft version: every light fades from
  where it is, one an effect or a hit holds too, over the time you pick,
  whatever fade out its cue has. It stops everything and
  puts every fixture at rest: fog and haze off, gobos, prisms and WLED effects out, each channel
  at its default; a mover's pan and tilt stay where they are (a Show-only
  mover's too, through the whole fade). After **Fade and stop** that
  happens once the fade is over, unless something was started meanwhile.
- **From QLab**: QLab (or anything that speaks MIDI Show Control or OSC)
  can GO a chase's cues by number. See
  [Show control (QLab)](show-control.md).
- The Virtual Console, Simple Desk and Shows timeline work as in stock
  QLC+; the **programmer strip** (Build and the Show Tree) has Highlight / Flash / Park, and
  the show controls Blind, for working on a running show.

### GO on the beat

A chase (and the cue list that plays it) can hold its GO for the music:
the chaser editor's **GO at once / GO on the beat / GO on the bar**. Press
GO a little early and the next cue lands on the next beat (or bar — four
beats) of the chase's speed master, or the main beat when it has none.
While a GO is waiting, the cue list's **Next** button turns amber; two
presses in one beat are still one cue. Starting a stopped chase waits for
the beat too. A chase played by the Shows timeline goes when the timeline
says, whatever this is set to.

## Keeping it quick

- On a big show (hundreds of fixtures, many universes, pixel effects), run
  a **release build** of the app — a debug build does the same work several
  times slower, and the screen lags behind.
- In the Rig Overview, **Quality: Fast** draws a frame in about half the
  time of **Smooth**, and hiding layers you don't need leaves less to draw.
- The footer's **Load** (tick **Engine Load** in **View ▸ Footer**) shows how much of each 20 ms DMX tick the show uses; as
  it nears the whole tick, the output can't keep time and starts to
  stutter. Click the chip to see which running functions cost the most
  (milliseconds per tick and share); click one to open it, click away to
  close the list. The engine only measures while the list is open.

## Where next

- [What's new](whats-new.md) — the latest changes.
- [Coming from QLC+ 4](coming-from-qlc4.md) — moving over from QLC+ 4.x.
- [Keyboard and mouse](shortcuts.md) — every shortcut.
- [Effects](effects.md) — what each built-in effect does.
- [Troubleshooting](troubleshooting.md) — when something isn't right.
- The [feature guide index](README.md).
- [The course](https://github.com/sandinak/qlcconsole/blob/main/docs/course/README.md) — *Lighting a show choir with the
  Show Tree*: lessons from the first cue to running a show, on a virtual
  stage (on GitHub).
