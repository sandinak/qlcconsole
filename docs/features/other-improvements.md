# Other improvements

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

Smaller fork-specific features that don't need a full guide of their own.

## Window menu

Every tab is in **Window**. The tabs the [workspace view](getting-started.md#views)
shows come first, in its order, numbered as they are on screen: ⇧⌘1 is
the first tab, ⇧⌘0 the tenth. In the qlcconsole view that is ⇧⌘1
Connections, ⇧⌘2 Fixtures, ⇧⌘3 Lighting Studio, ⇧⌘4 Show
Tree, ⇧⌘5 Shows (labelled Timeline), ⇧⌘6 Virtual Console, ⇧⌘7 Run; in
Classic QLC+, ⇧⌘1 Fixtures … ⇧⌘6 Inputs/Outputs. They renumber when the
view changes. The tabs the view hides follow, with no shortcut.
Choosing one brings it forward — its
tab, or its own window when it has been broken out (right-click a tab →
**Open in Its Own Window**, Shift-click it, or **Move … to Its Own
Window**),
which the menu marks "in its own window". **Put Back in Main Window**
returns one, **Put All Back in Main Window** all of them; **Minimize** (⌘M)
as usual. **Rig Overview…** (⇧⌘R) and **Crew Calls…** (every cue's calls
to the crew) are here too, and under them **every other
window that is open**: Control Surfaces, the DMX Monitor, the help, a
dialog left open behind the main window. The one in front is ticked;
choosing one brings it forward, also when it is minimized. The Fixture
Editor is a program of its own, with its own icon in the Dock or taskbar,
but what it has open is listed here as well (*Fixture Editor — Chauvet
Hurricane*). Effects have no item of
their own: they live in the Library's Effects (Show Tree) and [Build ▸ Effects](build.md#making-effects) (Everything view). A tab that the workspace view hides (**View ▸
Workspace**) switches the view to **Everything** when you choose it, with
a line above the tabs to go back; see
[Views](getting-started.md#views).

**Build is a tab of the Everything view.** The qlcconsole view hides it
(it keeps running, so the Show Tree can borrow its Workbench);
**Window ▸ Build** there switches to Everything, with a line to go back.

**Functions is the stock QLC+ tab.** The qlcconsole view doesn't show it
(the Classic QLC+ and Everything views do); there, **Window ▸ Functions**
switches to Everything to show it, with a line above the tabs to go back.
"Classic" in qlcconsole only ever means stock QLC+. In Build each function
opens in the Workbench with its own editor, and new functions of every
type, the Function Wizard and the startup function are on **+ Scene ▾** and
the outline's right-click; see
[Coming from the Functions window](build.md#coming-from-the-functions-window).

## Overrides chip

When something holds the rig over the show, the footer says so in one
amber chip: **Overrides: Park (3), Hold at end · Clear**. It lists Park,
Highlight, Hold at end, Quick focus and Blind, and is hidden when none of
them is on. Click it to let go of all of them at once (Quick focus asks
first if it has unsaved offsets). **Stop All** and **Fade and stop** let go
of Highlight and Hold at end too, but never of Park. If the rig looks wrong
and you don't know why, look there first. [What wins](what-wins.md) has the
whole order.

**Busking over cue 2.5** joins the list when a scene, chaser or effect you
started from Build or a Virtual Console button is lighting fixtures the
running cue lights: whichever started last wins those channels, and the
chip says which cue it is over. The chip then reads **· Park or Clear**: click it for **Park Cue List**
to stop the list and keep the busk look. Nothing is blocked, and the chip
goes when the two no longer share a fixture. See
[Busking or cued](build.md#busking-or-cued).

## Simple Desk wins

A channel you set on the **Simple Desk** is yours until you let go of it.
It goes over cues, effects, previews, Solo, tracked looks, a Park and the
hold on a curtain or lift, in Design and in Rehearsal, on stage **and** in
the plot, the Rig Overview and the Lighting Studio.

**In Operate it only shows.** The Simple Desk is for finding out what is wrong
with a light, not for running a show. In Operate its faders follow what is
going out and can't be moved. Going into Operate lets go of everything it
held, and says how many channels that was. Click **Rehearsal** in the footer
to work them.

From the top, what wins a channel:

1. **STOP ALL**: one press lets go of everything the Simple Desk holds and
   stops its playbacks. Heads and curtains stay where they are.
2. **Safety**: a [hazard](fixture-manager.md#hazards-and-arming) needs its
   arm or its hold, and a [Show-only](fixture-manager.md#output-rules) fixture
   is held in Design.
3. **Simple Desk**.
4. **Park**.
5. Quick Focus, Refine, Flash and Highlight.
6. The show: cues, hits, effects, sliders and previews.

The **Grand Master**, **Blackout** and **Blind** still work on what the
Simple Desk holds: they are there to take the rig down. Blackout doesn't move
a curtain. [What wins](what-wins.md) has every step.

**What it holds** is always in the footer: **Simple Desk Holds 3**. Click it
for the list, each with its address, fixture and level. **Let Go of All**
gives every one back; a click on a line lets go of that one. Held channels
are not saved in the show and end when another show opens.

**Lights** go back to whatever is playing when you let go. **A curtain or a
lift** goes back to the cue that is running; with nothing playing it, it stays
where you left it, so letting go never drops or closes it by surprise.

**Two views.** The Simple Desk opens in the fixture view: every fixture of the
universe side by side, whole, with a scroll bar under them when they don't all
fit. The button at the top left switches to pages of channels by address, as
many as the window is wide, and back; your choice is kept on this computer.

### Hazards on the Simple Desk

A flame, CO₂, confetti, haze, a class 3R and up laser or a laser with **no
class in its definition** says where it stands, beside each of its faders and
beside the fixture's name. What is a hazard comes from the
[fixture's definition](fixture-manager.md#behaves-as); Fixture Properties can
make a unit more hazardous, never less.

| Word | Looks | Means |
|---|---|---|
| **SAFE** | Green with hashes | Nothing arms or holds it |
| **KEPT OFF** | Green with hashes | You turned it off here; it stays off until you let go |
| **LOCKED OUT** | Green with hashes | The [lockout](fixture-manager.md#hazards-and-arming) is on |
| **ARMED** | Amber | A laser, haze or fog is armed, still off |
| **HOLD DOWN** | Amber | A flame, CO₂ or confetti's Hazard hold is down, still off |
| **ACTIVE** | Red | It is firing |

**By hand, in Rehearsal only.** To check that a unit answers, go to
**Rehearsal** and have its spotter arm it, as for a cue. Its faders now work.
A flame, a CO₂ jet or confetti needs its **Hazard hold** kept down as well.
The first time you raise one the app names the unit and warns you that the
real one will fire; answer, then raise the fader. Clear the area first: if you
only want to see the DMX change, unplug the unit or shut off its gas, because
qlcconsole can't tell.

It goes off at once, and never comes back on by itself, when you let go of it,
let go of the hold, disarm, press Hazard kill or STOP ALL, lock hazards out,
turn on Blind or leave Rehearsal. While you have it, its cue doesn't drive it;
let go of, it stays off until a GO fires it. A burst also ends at its limit.
Its faders don't answer the mouse wheel, a board or the web.

**Off** under a fader turns a firing hazard off in Design and Rehearsal, even
while its cue runs: it sends the value the definition says is off, 0 if it
says none. In Design and Operate its faders are locked, armed or not.
In Operate use **Hazard kill**.

## The footer, chip by chip

The footer is the one place that says whether the show is safe to run and
what is holding the rig. Each chip has an icon; hover any chip for what it
says in full. Right-click a chip and choose **Hide** to put away one you don't need on this
computer, and bring it back in **View ▸ Footer**; the chips that report a safety state are always shown (marked
*always* below).

| Chip | What it tells you | More |
|---|---|---|
| **Ready** / **Not ready (N)** (*always*) | Whether anything needs fixing before the show; a click lists it, each with its fix | [Readiness footer](#readiness-footer) |
| **Venue** | The venue applied and its corrections | [The venue chip](venues.md#the-venue-chip) |
| **Teaching**; **STUDENT** (*always*) | A Teaching show; the Student level | [Teaching mode](teaching.md), [Levels](getting-started.md#levels) |
| **Review** | Show Review's findings; a click opens the panel | [Show Review](show-review.md#the-review-chip-and-the-panel) |
| **Rig network** | Output is held to the show's rig networks, and whether one is missing; a click opens the picture of what goes where, or sets them when there are none | [Only transmit on the rig network](connections.md#only-transmit-on-the-rig-network) |
| **Lasers held** and the other output-rule chips | A Show-only fixture is held, and why (*Design*, *Blind*) | [Design and Operate](getting-started.md#design-and-operate) |
| **Hazards** (*always*) | A hazard (flame, CO₂, haze) is armed or held | [Hazards and arming](fixture-manager.md#hazards-and-arming) |
| **Update** | A new version is ready; it installs when you quit, never during a show | [Software updates](updates.md#what-you-see) |
| **GM**; a master held below full (*always*) | The Grand Master, and any master that is down | [Group masters](show-tree.md#group-masters) |
| **Speed masters** | Each speed master's tempo; a click sets it | [Speed masters](effects.md#speed-masters) |
| **Next:** | What GO plays next; a click brings the Run tab forward | [What's next](show-control.md#whats-next-and-go-from-anywhere) |
| **Timecode** | The timecode coming in, or *hold* when it stops | [Following timecode](shows.md#following-timecode) |
| **Load** | How hard the engine works (off at first) | [Tuning your computer](system-tuning.md) |
| **Power** | The rig's estimated draw against its circuits | [Power distribution](#power-distribution) |
| **Move in black** | A fixture moved in black (set, but dark) that no cue coming up will light | [Move in black](show-tree.md#move-in-black) |
| **Stage:** | What the rig is showing now (*Stage: 1.0.1 Verse (Show Tree)*) | [Seeing it on the rig](show-tree.md#seeing-it-on-the-rig) |
| **Timeline** | The Shows timeline has the rig | [Running the show](getting-started.md#running-the-show) |
| **Selection** | How many fixtures are selected | [Building a look](build.md#building-a-look-step-by-step) |
| **Pad** (*always*) | The game controller: armed, disarmed, **Stopped** after an emergency stop | [Pad Run](show-control.md#go-from-the-game-controller-pad-run) |
| **Follow spot** | A follow spot is following a performer | [Follow spots](stage-targets.md#follow-spot-behavior) |
| **Overrides** (*always*) | Park, Highlight, Hold at end, Quick focus or Blind holding the rig over the show; a click clears them | [Overrides chip](#overrides-chip) |
| **Simple Desk Holds N** (*always*) | Channels held by hand over the show; a click lists them and lets go | [Simple Desk wins](#simple-desk-wins) |
| **Test** (*always*) | Test mode holding channels from Connections | [Connections](connections.md) |
| **Desk: … not patched** (*always*) | This computer's desk (GO, Back, STOP, GM) has a board that this show has not patched yet | [This computer's desk](control-surfaces.md#this-computers-desk) |
| **APC40**, **FaderPort**, … | One chip per board, never two for one board: its page; **▾** opens its menu (Map, Send to Board Again, Lamp Test, Board Log, Set Up) | [A board's menu](control-surfaces.md#a-boards-menu-and-its-board-log) |
| **1 board unplugged: APC40 mkII**, **2 boards unplugged** | The boards the show knows that are unplugged, in one grey chip; a click lists each with its universe and what it was set up as. Plug one back and its own chip returns in its place | [Unplugged boards](control-surfaces.md#unplugged-boards) |
| **Edit Live** (*always*) | A board's page is trimming the running cue | [Edit Live](edit-live.md) |
| **Programmer** | Values held in the programmer | [The programmer strip](show-tree.md#the-programmer-strip) |
| **Saved** / **Unsaved** | Whether the show has changes not saved yet | [Show files](getting-started.md#show-files) |

## Readiness footer

The status chip at the bottom of the window reads **Ready** when nothing
needs attention, and **Not ready (N)** in red when something does. A show
with **nothing patched to any output** reads **No outputs: preview only**
in grey instead (with **· N to check** when something else is listed):
nothing reaches a rig, so nothing there is urgent, and red stays for real
problems on a rig with outputs. Click it then to open Connections, or for
the list when it has one. Hover it
for a one-line reason per problem; click it for the full list, where each
problem can be fixed on the spot. One you marked **Not a Problem** in
[Show Review](show-review.md#accepting-a-finding) no longer counts: it is last
in that list and says so. It checks for:

- fixtures **not patched** (they appear in the Lighting Studio but send no DMX);
- fixture types that **declare no light output** (no lumens or watts, so the
  Lighting Studio and the Rig Overview have to guess how bright they are);
- **address clashes** — a show file with two fixtures on overlapping
  channels now loads the second one unpatched and flagged, instead of
  silently dropping it;
- **duplicate fixture names**;
- **definitions that can't be read**, grouped under *Local* (your own) and
  *Included* (shipped with the app), each with the reason and, where another
  copy of the same fixture loaded instead, which one is being used;
- **duplicate definitions** — two of your own files for the same fixture,
  where only the newest is used;
- **what keeps DMX off the rig**, one line for each cause however many
  universes it stops (see [One cause, one line](#one-cause-one-line)): the
  show's network, an interface or a plugin that isn't here, Teaching, Send
  DMX off, a switch nothing answers behind;
- **universes with fixtures but no output**, so what they send goes
  nowhere;
- **network outputs in trouble** (see
  [When an output is in trouble](connections.md#when-an-output-is-in-trouble)), one line
  per problem with the universes it hits, and **Open Connections**;
- **network fixtures on a universe that doesn't reach them** — an Art-Net
  or sACN fixture whose universe is unicast to another IP, broadcast on
  another network, sent another way (DMX USB, OSC, WLED) or not sent at
  all: "Fence is on U01-Office, which is sent to 172.18.2.10, not to its IP
  172.18.2.50". **Send to Its IP** puts each on the universe already sent to
  its IP, or one of its own sent there, at the same address (one undo);
- **universes sent to an Art-Net node on a port it doesn't listen to** — the
  node answers, but none of its ports is set to that Port-Address: "U02-Probe
  goes to OLA Probe (172.18.2.218) on 0:0:1, but its ports listen on
  0:0:15". **Send on Its Port** sends each on a port of the node no other
  universe uses (one undo);
- **WLED devices not answering**, or on weak Wi-Fi;
- **WLEDs not set up as the show drives them** (see WLED output), with
  **Fix on Device…**;
- **controllers and MIDI devices not connected** — a device a universe's
  input is patched to that is switched off, asleep or unplugged (see
  [Controllers and MIDI devices coming and going](connections.md#controllers-and-midi-devices-coming-and-going));
- **boards that came back silent** — plugged in again, but nothing has
  arrived from them since. It goes as soon as anything does;
- **channels the Simple Desk is holding** — a channel touched on the desk
  overrides every look and scene until released, so a look that "doesn't
  change the fixture" is often this. Listed by universe and channel, with
  **Release**;
- **files in cloud storage that aren't on this computer** (see
  [Cloud storage](#cloud-storage));
- **fixtures with no definition here** — standing in as plain dimmers until
  their definition is back.
- **problems loading the show** — what the file asked for that couldn't
  be done as written, one line each: a damaged file, a universe the show
  can't have, a fixture with more channels than a universe holds, an RGB
  matrix whose script isn't installed (see
  [Troubleshooting](troubleshooting.md#files-and-fixtures));
- **effect looks that cannot run** — no effect chosen in the look, or its
  script gone;
- **fixture definitions older than the current version**, **items in this
  show that differ from this computer's** (with **Review…**), and **the
  show's own copies that cannot be used** (see
  [Definition updates](definition-updates.md) and
  [Opening a show on another computer](fixture-manager.md#opening-a-show-on-another-computer)).

Select the rows you want (shift-click for a range; click a heading to take
everything under it) and use the fix offered for that problem:
**Patch…**, **Re-patch…** (clashes), **Edit Definition…**, **Repair in
Fixture Editor…**, **Move to Trash…**, **Number Them** (gives duplicates
"#2", "#3", keeping the name on the patched one), **Open Connections**,
**Download Now**, **Fetch Definitions**, **Send to Its IP**, or **Send on
Its Port**. The list updates as each fix
lands.

### One cause, one line

A problem that causes others is listed once, and what it causes is under it.
Off the show's network, the list says so in one line instead of one for each
universe:

> **Off the show's network (172.18.2.0/24): 37 universes are waiting for it**
> &nbsp;&nbsp;▸ 37 universes: 1 to 36 and 40
> &nbsp;&nbsp;▸ 4 WLED devices not answering
> &nbsp;&nbsp;▸ Web access could not start

Open a ▸ row for each one: the universe and where it was to go, the WLED by
its fixture's name. The chip, the Run tab's badge,
[Before the House Opens](dress-rehearsal.md) and the phone page count it as
one too.

| The cause | What is under it |
|---|---|
| **Off the show's network**, or **Not connected to** one of its networks | Every universe that goes out there, the WLEDs and nodes on it, web pages served on the show's network. **Network Settings…** shows the picture |
| **Nothing answers on** a network this computer is on | Each node and WLED there: look at the switch. While one of them does answer, each that doesn't is a problem of its own |
| An interface that **isn't connected** (a DMX USB, a cable) | The universes it carries |
| A **plugin is not installed here** | Its universes, and the fixtures that go dark with them |
| **Teaching** or a rehearsal **holds real output**; **Send DMX is off** for a connection; a connection that **is not on the show's network** | The universes it holds |
| A **universe with fixtures but no output** | The network fixtures and WLEDs on it that nothing reaches |

What has a cause of its own is always a line of its own, whatever else is
wrong: a node that went while others answer, a port that reports a short, a
universe sent to the wrong address, a WLED not set up as the show drives it.

When the cause is fixed its line goes, with everything under it. What is still
wrong is then listed by itself, and about ten seconds later, when the nodes
had time to answer, the footer says what came back and what is left:
*36 universes are sending again (1 to 36). Still to fix: Art-Net node CR041R
(172.18.2.10): stopped answering since 20:14 (universe 40).*

"Repair in Fixture Editor…" opens the broken file in the Fixture Editor's
repair view, which shows where the file breaks and why, offers repairs it
has already tried, and closes again when you're done. Once it's saved, the
definition loads without restarting.

### Problems stay until you have seen them

A press that was refused (*X-Touch: Lanterns is not a Show Tree cue's
layer.*), a hazard's reason to stay dark, a device gone: these stand in
**amber** in the footer. A message that comes after one is shown beside it,
never in its place.

- **×** dismisses it. A click on its words opens the list below.
- Left alone for a minute (20 seconds in Operate, so the footer's chips are
  back) it folds into a small **⚠ 1** at the right of the footer. That stays
  until you click it: the number is how many problems you haven't seen.
- The same problem again is one line with a count. An amber line above the
  tabs that another line takes the place of is counted the same way.

**Recent messages**, in the window a click on the status chip or on **⚠ 1**
opens, lists what the footer and the line above the tabs said since the app
started, with the times, newest first, problems marked. It holds the last
300 and doesn't hold up the show: GO still works while it is open. They are
also on disk, a file for each run named *messages-…* in the boards' log
folder (**Board Log… ▸ Show in Finder** / **Open Folder**), unless **Keep
board logs on disk** is off.

## Cloud storage

Show files, fixture definitions and scripts often live in a synced folder
(Synology Drive, iCloud Drive, OneDrive, Dropbox). Those services can leave
a file **online-only** — listed in the folder, but not actually on this
computer — and reading one means waiting on the network. With the network
out of reach, that wait used to hang the whole startup.

- **Startup never waits on the cloud.** Online-only files are skipped
  instead of fetched, and the footer says how many, in which folders, and
  which service holds them. **Download Now** fetches them in the
  background; fixtures and effects then load straight away, anything else
  on the next start. Better still, set the folder to stay on this computer.
- **The show cache.** Every definition a show uses that doesn't ship with
  the app is kept in a cache on this computer, refreshed whenever the show
  loads or saves — so a production run never needs the network.
- **Before a show loads**, each definition it names comes from the fixture
  library, else the show cache, else is fetched from the cloud under a
  "Waiting for the cloud…" window with a **Skip** button — and then cached.
- **Nothing lost on save.** A fixture whose definition isn't here still
  stands in as a generic dimmer, but it now **keeps its real manufacturer,
  model and mode** and saves them. (Stock QLC+ saved it as "Generic", and the
  real fixture was gone for good.) Saving with such fixtures warns first,
  and **Fetch Definitions** in the footer restores each one once its
  definition is back.

## Finding a control by name

**Search this console…** is in the Virtual Console tab's tools, in Design
and in Operate (⌘F goes to it). Type what you want and the matches are
listed under it, best first: the control, what it does, and the frame and
page it is on. ↑ ↓ move through them, **Return** or a click goes to one, Esc
clears the search. It finds a control by:

- **its name**, or a frame's page by the page's name;
- **what it plays**: a cue list, scene, effect, hit or group, and what is
  inside it (a cue in its list, a scene in its collection);
- **its key** (`F7`) or the board control it is on (`Fader 3`);
- **a fixture it moves** (`curtain`), from three letters;
- **a DMX address it moves**: `3.45` is universe 3, channel 45 (`U3.045` and
  `u3 45` too). The slider set on that very channel comes first, then
  whatever plays it. An address is also found as a control's own input.

Going to one opens the frames round it if they are folded, turns them to its
page, scrolls to it and marks it with a yellow ring for a few seconds; in
Design it is selected too. **The search only looks.** Nothing is pressed,
played or changed, no page turns while you type, and the keys you type in it
never reach a button or GO, Space included.

The same search for a board's keys is in
[the Control Surfaces window](control-surfaces.md#finding-a-job-on-a-board).

## Plot layers panel

A docked, tree-based organizer for everything on the 2D map — fixtures,
trusses, platforms, targets, power sources, images — each layer with its own
visibility, lock, and place in the order
([the top of the list draws on top](lighting-studio.md#what-draws-on-top)), plus a separate nested **group** tree
for spatial select-together groupings underneath it. New items land on
whichever layer is currently active.

Multi-select a set of rows for bulk actions: move to layer, or "New
Folder/Layer from selection…" (creates and populates it in one step). Rows
are labeled with what kind of grouping they actually are — *on truss*, *on
riser*, *on pipe*, *frame*, *fixture group* — so double-clicking one
reliably opens the right editor instead of guessing between four
visually-similar folder kinds.

- **Two locks: the object's and the layer's.** An object's right-click menu
  has **Lock Position** (that object; it stays selectable and its row shows
  a padlock) and **Lock Plot Layer “Rig”** (everything on the layer). Everything
  locked is outlined in red. A Stage Group's **Lock** locks everything in
  it. See
  [Locks](lighting-studio.md#locks) -- including what happens to a 0.2
  show's "Locked" layer.
- **What hangs on what is a tree**, **Selected only**, **New Folder** --
  see [Plot layers](lighting-studio.md#plot-layers).
- **Rename any row** — select it and press Enter (or F2), fixture groups
  included. The editor starts from the bare name, without the "· on truss"
  label, and a rename shows everywhere the fixture appears.
- **Fixture groups are listed under the structures** their fixtures are on
  — under every group a fixture belongs to — or under their layer, or under
  **Fixture Groups** in [the Inventory
  panel](lighting-studio.md#the-inventory-panel) when they span layers. Right-click a group's row to move
  its fixtures to another layer, lay it out again from the stage, or remove
  it from a truss/tower.
- **Select ▸ All Similar Groups** on a fixture group's row selects the other groups
  in the same folder made of the same fixtures (the four step fronts find each
  other); **All with the Same Fixtures** adds those in other folders; on a fixture, every fixture of the same model and mode. Selecting
  plot items also selects their rows here.

## Edit a Stage Group in the Studio

A [Stage Group](lighting-studio.md#grouping-stage-features) of lights can be
arranged and turned as one piece: right-click it in Plot layers ▸ **Edit in
Studio…**, or a light in it on the plot ▸ **Group ▸ Edit “Pod” in Studio…**.
Built for cases like a run of steps, each with lights on its front and its
top. The first time, the group is given a middle and an angle of its own;
nothing moves.

- **Top, Front and Side** views draw its lights as bars to drag, with
  distribute and put-on-face buttons and what they stand on (a platform's
  outline, or a truss's line) drawn in. Turn the group and its lights turn
  with it.
- **Lights joining or leaving stay where they are.** So do they all when the
  group is dissolved or filed in another.
- It can take its places from a [fixture group](fixture-manager.md)'s grid
  (**Seed**), or fill that grid from where its lights are (**Adopt**).
- **Save an arrangement as a component** and stamp it onto other lights.

Shows from before 0.7 called these *Studio Groups*. They open as Stage
Groups, with every light where it was, and an older version still opens them.

## DMX &amp; power overlay lenses

The **Overlay** box on the Lighting Studio plot's footer — **Normal**,
**Power**, **DMX**, **Network**, **Owner** or **Stage only** — colours the
plot by what you are checking (distinct from the rig view's
beam/footprint overlays). In a narrow window the footer's **View** box moves
down beside the position readout, so all of it stays in sight. Two of the
overlays in detail:

- **DMX lens** — colours every fixture by its DMX universe, so fixtures
  sharing a colour share a physical DMX run, and flags overlapping address
  ranges on the same universe in red with an "⚠ address clash" tooltip — a
  patch-planning aid.
- **Power lens** — colours fixtures by power circuit/source (part of the
  power-distribution model below).

![The plot in the Power lens: each side of the rig in its outlet's colour, the outlets marked SR and SL](../images/power-lens.png)

## Blind / Park / Highlight / Flash

A classroom-safety and rigging-focus trio: Blind from the show controls
(top bar, or status bar) and **View ▸ Blind**, the rest from the
programmer strip (Build's top bar, and a row under the Show Tree's toolbar):

- **Blind** means the screens are not the stage, and it is blue wherever
  it shows (the button, the footer, the Show Tree's and the Workbench's
  line). In **Design** it mutes physical DMX output while the 2D preview
  keeps updating — build and check a look with the room dark. In
  **Operate** it is the **Blind view**: nothing on the wire changes; the
  plot, the studio and the fixture pictures show the cue you are editing in
  the [Show Tree](show-tree.md#seeing-it-on-the-rig) while the stage plays
  the run, its effects moving as they would on stage. Every mode change turns it off. Fixtures set to **Ignore Blackout**
  (house and work lights, power relays —
  [Output rules](fixture-manager.md#output-rules)) stay as they are through
  Blind, as through Blackout: a universe with any sends them live and
  everything else as Blackout would.
- **Park** holds selected fixtures' output frozen, out of cue control, and
  persists that with the workspace. A parked fixture sends exactly what it
  was showing when you parked it, whatever runs (a cue, a fader, Highlight,
  the programmer; only the [Simple Desk](#simple-desk-wins) is over it) and wherever the **Grand Master** is. **Blackout** still
  takes it out, like everything except fixtures set to **Ignore Blackout**,
  and Blind mutes it with the rest. Unpark it and it follows the show again
  from the next frame.
- **Highlight** / **Flash** briefly drive selected fixtures to full white,
  for identifying which physical fixture is which. Both are over
  everything that runs (only a park and the
  [Simple Desk](#simple-desk-wins) are above them): a Flash takes a dim
  fixture up to full and a bright one down to dark for its moment, whatever
  the cue gives it. The Grand Master and Blackout still apply to them.

**Blackout** (top bar, Control menu) takes every light to zero whatever
is running, except fixtures set to **Ignore Blackout**, which keep their
live level. Lasers, hazers, flames and cannons go off whatever channel fires them,
and a curtain, drop or relay doesn't move
([what wins](what-wins.md#over-it-all)).

While Park, Highlight or Blind holds the rig, the footer's
[Overrides chip](#overrides-chip) says so; one click on it lets go of
them all.

## Power distribution

A model of real electrical circuits sitting underneath the rig: a
**PowerSource** (voltage) feeds **PowerCircuits** (rated amps, derate %),
each carrying a set of fixtures. A live amperage/wattage estimate appears in
the footer in Design mode; a circuit-assignment dialog can auto-bin-pack
fixtures onto circuits, and UPS/battery entries get a runtime estimate.

![The circuits editor: two 20 A wall outlets, each carrying its side of the rig, with each one's load against its breaker's safe limit](../images/power-circuits.png)

Each fixture counts as its full power times its level (dimmer times the
average of its colours), before the Grand Master; dark, a mover idles at 15%
of it and anything else at 2 W. Full power is the fixture's own readings if
it has been measured, else its definition's power. A definition that gives
none is guessed at per fixture — 150 W a mover, 50 W anything else, 40 W a
channel for a dimmer pack — never per channel for LED gear, where a 40-pixel
bar's 120 colour channels once read 4.8 kW. Hover the footer's figure for
the breakdown: the biggest draws by fixture type, each marked **measured**
(its readings), **rated** (its definition) or **guessed** (no power in its
definition), a warning when a measured full draw is over twice what the
definition says (check the readings), which definitions have no power to go
on, and what the figure assumes (before the Grand Master, at the default
voltage where no circuit gives one). Click it to open the circuits editor.

![The footer's power figure and its breakdown: the biggest draws by fixture type, rated or measured](../images/power-footer.png)

### A fixture's maximum draw

Some fixtures are power hogs — a wall-washer bar pulling 6 A at full — and
a breaker doesn't care that the show only ran them full for one cue. Each
fixture can be held to a **maximum draw**, in amps (Fixture Properties →
**Max draw**, set on several at once with a multi-selection).

That needs its draw **measured**, because LED fixtures are far from linear:
the same bar drew 1.7 A at half, not 3, and 2 A with only red at full. The
readings are the whole fixture's current off a clamp meter, standby included:
each colour alone at full, everything at half, everything off, and
(optionally) everything at full.

- **Measure…** lights the fixture a state at a time — over anything else, and
  past its cap — and asks for each reading, then gives it back. Its other
  channels are left alone, so stop what else is running on it first. The
  readings can be used for all the fixtures selected (each keeps its own
  maximum).
- **Profile…** types in readings already taken. A colour left unmeasured
  shares what is left of the everything-at-full reading. With several
  selected, it opens on the readings of one that has been measured.
- **Copy to Same Fixtures…** gives a measured fixture's readings to every
  other fixture of the same make, model and mode in the show — measure one
  bar, copy, done. Each keeps its own maximum. With several selected, the
  measured one among them is the source, wherever it is in the selection.

From those it works out what the fixture draws at whatever it's sent: each
colour's share, split among its pixels, bent by the curve the half reading
gives. Whenever that would go over the maximum, its colours are scaled down
**together** — the colour holds, only the brightness drops — on what its
universe sends. Red alone at 2 A under a 3 A maximum is left as it is; full
white at 6 A is sent at about 69%. The universe panel in Connections, the
Lighting Studio, the Rig Overview and the power panel all show the held-back output, and the power
panel's footer names the fixtures being held back. A fixture with a maximum
but no readings isn't limited, and says so. The live and full-load
estimates use the readings (and the cap) wherever a fixture has them.

## Auto-open shutters

A moving spot has a **shutter**: a blade that blocks the beam. Many spots
rest with it **closed**. The AT-Spots in the classroom show and
DanceHysteria (American DJ Focus Spot Three Z) are like this: their shutter
channel sits at 0, *Off*. Before auto-open, a look of White at Full left
them dark until a **Shutter → Open** look was added too.

With **Settings ▸ Output ▸ Open the shutter when a light is given a level** on
(auto-open), qlcconsole works like a lighting console's
"auto open":

- A light **given a level** (a dimmer, or a colour on a light with no
  dimmer) by a look, a layer, a cue, a slider or the programmer, **whose
  shutter nothing sets**, has its shutter **opened** on output.
- The open value comes from the fixture definition: the shutter's default
  when that is already open, otherwise its **Open** / **Shutter open**
  capability. A plain strobe channel opens at 0. Iris channels are never
  touched.
- **An explicit shutter value always wins.** A look, slider or programmer
  edit that sets the shutter to Closed, Strobe or anything else keeps it
  there.
- **A Shutter look sends what it says.** *Closed* closes the shutter,
  *Strobe* strobes it, *Open* opens it — also on a spot whose shutter has
  an Open capability, which a Closed look used to open anyway. A Shutter
  look with no value (or 0, as every look made before Closed could be
  picked) is an *Open* look. On a mixed group the look's value is read on
  the fixture type it was picked from (a type that tags its capabilities
  comes first); every other type gets its own Open, Closed or a strobe at
  the same rate. A fixture whose shutter cannot close — a plain strobe
  channel, 0 open and the rest strobe — stays open under a Closed look:
  take its level down instead. To strobe it, use the
  [Strobe effect](effects.md#dimmer).
- **A light with no level is left alone**, so nothing lights by itself. A
  dimmer that only rests at full because of its definition's default does
  not count as a level.
- It applies to everything that goes out: the DMX output, the 2D view and
  the Rig Overview all show the same thing. It changes only what is sent:
  the values your looks store are unchanged, and turning it off puts every
  shutter back to what the show sets.

It is **on** for new shows and for shows qlcconsole saved before it
existed. It is **off** for a show saved by QLC+ 4.x, so an old show opened
here sends the same DMX it sends in QLC+; turn it on in **Settings ▸
Output** if you want it. It is **saved with the show**, not with this computer,
because it changes what the rig does: a show programmed with it on looks
the same on any computer.
Turn it off when a show wants every shutter to be programmed by hand, as
in QLC+. While it is on, the Build tab no longer warns "no look for:
shutter".

## Web access

qlcconsole can serve its Virtual Console, Simple Desk and Configuration
pages to a web browser. It is **off** unless the show asks for it (below)
or the app is started with **-w** (or **-wa**):

```
qlcconsole -o show.qlcc -w                        # this computer only
qlcconsole -o show.qlcc -wa --web-bind 0.0.0.0    # tablets on the network, with logins
```

- **It listens on this computer only.** By default the page is at
  **http://127.0.0.1:9999/**, reachable from a browser on the same
  computer and nowhere else. To reach it from a tablet or another
  computer, add **--web-bind** (**-wb**) with the address to listen on:
  this computer's address on the network the tablet is on, or
  **0.0.0.0** for every network. On start the app prints the address it
  listens on, and a warning when it is reachable from the network.
  **-wp** picks another port.
- **The page at that address asks what you are here to do**, with one
  button for each phone page: **Run**, **Crew**, **Spotter**, **Stage
  manager** and **Focus**. QLC+'s own page is the link under them, **Virtual
  Console, Simple Desk and Configuration**.
- **Anyone else needs -wa.** Started with **-w** alone, a browser on this
  computer can do everything; a browser anywhere else can look at the
  pages but change nothing (no buttons, faders, Grand Master, Simple
  Desk, show loading, patching or system commands). To control the show
  from another device, start with **-wa** and give each person an account.
- **Setting up users (-wa).** Until there is an admin account, nobody is
  let in, except a browser on this computer, which may create the first
  admin and nothing else: on this computer open the page, press
  **Configuration**, and add a user with **Everything** under **Users**. From then
  on everyone logs in, this computer included. Levels: **Only Virtual
  Console** (buttons, faders, cue lists), **Virtual Console and Simple
  Desk** (plus single channels and the Grand Master), **Everything**
  (loading a show, fixture definitions, patching, users, and on the
  Raspberry Pi image reboot, shut down, network and hotspot). Names are
  letters, digits and `. _ @ -`. Accounts live in **web_passwd** in the
  app's folder in your home folder, or the file given with **-a**.
- **Other sites can't drive it.** A page on another web site, open in a
  browser on this computer or on a logged-in tablet, is refused: the
  console only takes commands from its own pages.
- A show loaded through the web page never runs programs from its
  scripts (see **Let scripts run programs on this computer** in
  [Settings](settings.md#updates--security)).

Web access has no encryption (plain http): use it on the show network,
not on a network shared with the public.

### Web access saved with the show

A show can start web access itself whenever it opens: **Settings ▸ Web
Pages** ([Settings](settings.md#web-pages)). The picture in **Settings ▸
Network** shows which networks the pages are on.

- **Start web pages with this show** turns it on, on **Port**
  **9999** unless you pick another. It starts at once, and from then on
  every time this show opens. Saved with the show.
- **A show that turns it on here for the first time** (one from somebody
  else) says so in the footer: *This show turned on web pages (Settings ▸
  Web Pages). Reachable from the show network only (172.18.2.0/24).*
  **Turn Off** beside it stops them, in this show: save it to keep them off,
  or it says so again next time. A show you saved here with them on says
  nothing, and nor does one opened here before.
- **Every page opens on** says who can reach it. **This computer only**
  (as **-w**); **The show's network only** (this computer's address on one
  of the networks of **Settings ▸ Show Network**, and this computer itself;
  with no address there it does not start, and **Now** says why); **Every
  network** this computer is on (as **--web-bind 0.0.0.0**); or **The show's
  network, else all**: the show network only whenever this
  computer has an address on it, every network only while it has none
  (testing at home, away from the rig). It follows the computer's networks
  as they come and go, every two seconds, without restarting: plug into
  the show network and it answers there only; a page that came in from
  another network (the house Wi-Fi) is let go of at once (a spotter's
  hold or arm released), closed, and joins again on the show network.
  Anything that would make it reachable more widely (unplugging, a
  setting, a show opened) waits until two looks running still want it,
  so a blip of the show network's cable never opens it to every network,
  and never while a spotter's phone holds or arms, or did in the last 30
  seconds (their Wi-Fi may have gone with the show network): **Now**
  says why it stays. On the show network's address it serves pages only
  to devices on the show network and this computer itself; a page from
  any other network is refused even if it finds a way to that address.
  Turning web access off (or a restart) lets go of every phone's hold
  and arm at once.
  A start that failed (the port held) is tried again every few seconds,
  and **Now** says so.
  This is what **Spotters use their phones** and a crew station turn on; a
  show set to **The show's network only** keeps it. A show with phones on that
  was saved on **Every network** (built at home) opens on this choice
  instead, and **Apply** in the Hazards & Crew window moves it back if it
  was changed; the footer says *Phones are on: web access now answers
  only on the show network when there.* The Hazards & Crew window reads
  *Reachable from the show network only (172.18.2.0/24)* or *No show
  network: reachable from every network, for testing*, and the footer says
  so once each time it falls back while phones are on. Saved with the
  show; an older build opens such a show on every network: a crew-only
  show (no spotters on phones) opens in 0.5.x, where web access then
  listens on every network. Picking **Every network** by hand while phones
  are on is allowed (until the next Apply on Hazards or Crew), and the
  window says that the phone pages are then reachable from every
  network.
- **What counts as the show network**: the networks in
  **Settings ▸ Show Network**, or, when none is set, the networks the show's
  patches use, a WLED found on the Wi-Fi included. When the show has a rig
  network, set it there so the Wi-Fi is never taken for it. With several
  addresses on the show network, web access listens on the one picked for
  the phones, else the first.
- **People log in**: everyone logs in with an account, as with **-wa**
  (see *Setting up users* above). Turn it on with the network: without it,
  other devices can look but change nothing.
- **Open:**, in **Connections ▸ Devices ▸ Show control &amp; sync ▸ Web
  access**, lists the address to type in a browser, one per network when
  it is reachable from the network — only addresses a phone can use (never
  127.0.0.1, a 169.254 address, a VPN or a point-to-point /32), the show
  network first, then the one the default route leaves by. The QR code
  beside it opens the Run page; the box under it picks which address the
  QR uses (kept with the show). **Status:** on a line of its own, says whether it runs —
  or, in red, that the port is held by another program (another
  qlcconsole or QLC+, often); pick another port. The show opens either
  way, and the footer says web access could not start.
- Opening a show **without** it stops web access; one on another port
  restarts it there. **File ▸ New** stops it.
- A show loaded **through the web page** leaves web access running as it
  is, so whoever loaded it keeps their page.
- **-w** / **-wa** on the command line win: web access runs as the command
  line says for the whole session, and the show's setting is used the
  next time qlcconsole starts without them.
- Whoever can open the page can run the Virtual Console: with web access
  reachable from the network, turn on logins. A show saved for QLC+ 4
  keeps the setting; QLC+ 4 ignores it.

### The Run page (phone and tablet)

Web access also serves a page to run the show from a phone or tablet:
**http://&lt;address&gt;:9999/run**. It shows the production and cue list,
the song section, the cue **on now** and the one **next** (number and name),
and has big **GO**, **BACK** and **STOP** buttons, a **HOLD** button
(it pauses the running list and becomes **RESUME**), plus **SUB GO** and
**SUB BACK** when the list has sub-cues. A show with
[group masters](show-tree.md#group-masters) gets a slider for each under the
cues. It is dark and made for one
thumb: GO sits at the bottom of the screen. It keeps the screen awake where
the phone allows, and follows the show live: a GO from the console, a
pedal or QLab shows up on the phone too.

To open it on a phone:

1. In **Settings ▸ Web Pages**, tick **Start web pages with this show** and set
   **Every page opens on** to **The show's network only** (or start with
   **--web-bind 0.0.0.0**). Phone and computer must be on the same network.
2. In **Connections ▸ Devices ▸ Show control &amp; sync ▸ Web access**, point
   the phone's camera at the **QR code** beside **Open:**: it is the
   **/run** address of the first network address (it shows only when the
   page is reachable from the network). Or read an address under
   **Open:** (there is one per network), type it into the phone's browser
   and press **Run**. Either way, add it to the phone's home screen once.
3. In **Settings ▸ Crew & Phones** tick **Allow GO from the phone Run page**,
   or press **Phone GO** in the Run tab's header (pressed in while on) (it works in Operate
   too, where this show's settings are greyed: there it asks the show's PIN first,
   when the show has one), or **Allow Phone GO** on the Before the House
   Opens page. **This is off in every show** until you do: the page then
   shows the cues but its buttons stay grey and say so.

How it keeps the show safe:

- **Off by default, per show.** The setting is saved with the show. A
  student handout never carries it.
- **A PIN, once per session.** When the show has a PIN (Settings ▸ Operate & PIN), the
  page asks for it before any button works, then remembers it until the
  browser tab is closed. Five wrong tries in a row lock the PIN prompt for
  30 seconds. Another phone asks for itself.
- **With logins (-wa),** the account needs the level **Only Virtual
  Console** or more. Without logins, anyone who can reach the page and has
  the PIN (if any) can send GO: web access is plain http, so use it on the
  show network, not a shared one.
- **Masters and Hold follow the same rules.** HOLD, RESUME and the group
  master sliders are refused while **Allow GO from the phone Run page** is
  off, and wait for the PIN like GO does.
- **STOP takes two taps** (the button asks "tap again to stop"), so a thumb
  in the dark doesn't end the show.
- **It is the same GO.** The page sends the command by the route every
  other GO takes (the console's keys, the Run tab, the pad, OSC), so cues
  hold the Design previews and play exactly as from the console.

- **A late GO is not played.** A GO that a stalled Wi-Fi delivers more than
  two seconds after the tap is refused, and the page says *Too late*. When
  the console doesn't answer for two seconds, the page says **NO LINK** and
  its GO is off until it is back; it reconnects by itself. STOP is always
  tried.

The page drives the cue list the console's Run tab plays (the one picked
there, else the show's main list), the same list as the console's game
controller, and shows that list's cues. A Companion button or an OSC
message that names a list plays that list.

A game controller works the page too (hold LB + RB to arm, then LT + A for GO), and a Steam
Deck can use it as a second screen; there is a focus remote beside it. See
[Steam Deck and gamepad remote](gamepad-remote.md).

## Show timeline &amp; MTC follow

The Show Manager tab and the Build tab's embedded timeline editor
share: per-track intensity submasters, solo / solo-safe / hold-last /
priority flags, MIDI Timecode follow (auto-detect or a manual source
override) with freeze-on-stop and locate/seek, a draggable show-length end
handle, and footer sync-health/load indicators. Virtual Console widgets can
override the timeline per-channel while it's live.

## Control Map (MIDI and OSC triggers)

A key, pad or button on a MIDI controller (a note or a CC), or an OSC
message, can fire something straight away, with no Virtual Console
button in between: a scene, an effect or any function, a Show Tree cue
list (GO), one cue of a list (a jump to it) or a hit.

- **Learn it where the thing is.** Right-click a cue list, cue or hit in
  the Show Tree (in the Classic QLC+ view also a scene or an effect) →
  **Assign to Control…** ([the window](control-surfaces.md#assign-to-control)). Press
  the control; the dialog names it (*"MIDI · Note 60 (C4), MIDI ch 1"*).
  Press another to change your mind, pick how a press acts, then **OK**.
  Any patched input universe is heard. A sub-cue has no trigger of its
  own: its cue's GO plays it.
- **How a press acts.** **Toggle** (the default): a press starts it, the
  next press stops it. **Momentary**: on while held. **Start only** and
  **Stop only**: a press only starts, or only stops, it. On a cue list or
  a cue: **GO**, **GO while held** (the list stops on the release) or
  **Stop the list**; a cue list also has **Back** (a second control, so
  one list can have a GO and a Back). A fader or a CC that goes on sending
  values counts as one press until it goes back to 0; a GO, a Back or a hit
  is never learned on a fader, and a latching button turns a Toggle into
  **Start only** (a mode you chose is kept)
  ([Control surfaces](control-surfaces.md#the-control-map)).
- **One control, one thing in one place.** A trigger has a place
  (**Works**: a cue, a cue list, a production or everywhere), and one
  control may have a trigger at each place: the narrowest live one fires
  ([Where a trigger works](control-surfaces.md#where-a-trigger-works)).
  Learning a control that already fires something at the same place is
  refused, naming it, with **Move It Here** (or **Step Through Them** on a
  button); a thing has one control: learning again replaces it. Once bound, the menu reads
  **Trigger:** and the control's name; the dialog's **Remove Trigger**
  takes it off.
- **The light follows.** The control's LED is on while what it fires
  runs (a cue's while that cue is on stage), however it was started, as a
  VC button's is. It needs the universe's **feedback** line patched, as
  for VC; the input profile's channel settings are used. Plugged back in,
  every light is sent again.
- **See them all.** **Connections ▸ Devices ▸ Show control & sync ▸
  Control Map** lists every trigger: the control, what it fires and how
  (changed from the table), **Remove** and **Remove All…**, and the last
  one fired, which is a quick way to check a controller.
- **Saved with the show.** A show without triggers saves as before; QLC+
  4 opens a show with them and skips the Control Map (the save check says
  so). Deleting a function takes its trigger with it.
- **Encoders too.** A controller with endless encoders can turn Build's
  selection (intensity, colour, position, beam, gobo / prism, banks with
  a button): the **Encoder bank** section under the table, described in
  [Build](build.md#encoder-banks-a-midi-controller-turns-the-selection).
- **Or a computer key.** In the same dialog, press a key on the computer
  keyboard, with any modifiers: *"Key · F5"*, *"Key · ⇧1"*. It is learned
  and works as a MIDI press does ([Keys on the computer
  keyboard](#keys-on-the-computer-keyboard)).
- **Where it fires.** A MIDI or OSC press follows the mode: a scene or
  effect in Design or Operate; a cue list or cue in Operate, in Design only
  when armed; a hit in Operate only where its place is live. A press held
  back says why in the footer. The rules, the **Emergency Stop…** button
  and the checklist for each desk are in [Control surfaces](control-surfaces.md).
- **Or the QLC+ way.** A Virtual Console button, slider or cue list with
  an external input works as in QLC+, and is what you want for a fader
  that sets a level. Game pads have their own map in the focus tools
  ([The controller map](lighting-studio.md#the-controller-map)).

### Keys on the computer keyboard

**Assign to Control…** also takes a key on the computer keyboard: press it
(with ⇧, ⌥, ⌘ or ⌃ if you like; on Windows and Linux Shift, Alt, Ctrl or the Windows key) while the dialog listens. The same choices
of how a press acts, the same **one control, one thing in one place**, the same
**Remove Trigger**; the Control Map table lists the key (*Key · F5*); it is
saved with the show, and deleting a scene takes its key with it. Holding
a key is one press (auto-repeat is ignored); letting go is the release,
so **Momentary** and **GO while held** work. A hit's key fires and lets
go exactly as its MIDI trigger would.

- **When a key fires.** In **Operate** (⌘F12, Control ▸ Operate), always. In
  **Design** only what is **armed**, so you can try hits and cues while
  you build:
  - **The Run tab's cue list** arms its own key, its cues' keys and the
    keys of the hits that live in it: hits under its cues or the list, its
    production's hits and global hits (and any hit whose place is live,
    as on a VC button).
  - **What is selected in the Show Tree**: a selected hit arms its key; a
    cue (or one of its layers) its own and its hits'; a cue list its own,
    its cues' and the hits under them. A hit plays over the cue in
    preview ([What a hit does in Design](control-surfaces.md#where-a-trigger-works)).
    A **letter or number** typed there goes in the command line instead, so
    give a hit you try while building an **F key**.
  - A scene's or an effect's key (learned in Build) fires in Operate only.
  - In Design the menu reads **Trigger: Key · F5 · Armed…**, and the
    Control Map table says **Armed**, while a key may fire.
- **Never while you type or edit.** A key goes to its trigger only when
  nothing else needs the keyboard: not while a text field, a spin box, the
  Show Tree's command line, a rename or an editor (Build, the Workbench,
  the Look Editor, a function editor, the timeline, the Fixture Manager,
  the Simple Desk) has the keyboard, and not while a dialog or a menu is
  open. A key that fires is used up: the list or button with the focus
  doesn't also act on it.
- **Keys the app needs are refused.** The dialog says why and learns
  nothing for a key that is already a menu shortcut (⌘S, ⌘F12, ⌘↩ …),
  one of the edit keys (⌫, Delete, F1, F2, ⌘C / ⌘V / ⌘D / ⌘F / ⌘Z, : and
  / in the Show Tree), or a key the dialog itself works with: Esc, Tab,
  Return, Space and the arrows still cancel, move, OK and choose in the
  dialog while it listens.
- **Virtual Console keys.** A key a VC widget already has (a button's key,
  a cue list's GO…) is refused: *"F9 is already used by Virtual Console
  Button "House lights"."* If a VC key is set later to one a trigger has,
  the Virtual Console wins while it has the keyboard, as in QLC+; anywhere
  else the trigger fires. In Operate a VC key works wherever the keyboard is
  on the console, a cue list or a fader you clicked included (the list keeps
  the keys no widget has), but not in a text or number field. A **Flash**
  held by its key goes off when the key is let go, and at once if the
  keyboard goes to another tab, field or app. **⌘** (Ctrl on Windows and
  Linux) with a key is always the app's, never the widget's on that key.
- **Older builds.** A key trigger is saved as a `Key` attribute; a build
  without key triggers leaves it out and loads the rest. QLC+ 4 skips the
  Control Map as before.
