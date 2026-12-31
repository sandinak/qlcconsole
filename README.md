<p align="center">
  <img src="resources/icons/png/qlcconsole.png" alt="qlcconsole logo" height="60" />
</p>

<h1 align="center">qlcconsole</h1>
<p align="center"><em>Design the rig, write the show as cues, focus it in every room, and run it live.</em></p>

<p align="center">
  <a href="https://github.com/sandinak/qlcconsole/releases/latest">
    <img src="https://img.shields.io/github/v/release/sandinak/qlcconsole" alt="Latest release version badge" /></a>
  <a href="https://github.com/sandinak/qlcconsole/commits/main/">
    <img src="https://img.shields.io/github/commit-activity/w/sandinak/qlcconsole" alt="Weekly commit activity badge" /></a>
  <a href="https://github.com/sandinak/qlcconsole/blob/main/COPYING">
    <img alt="License badge" src="https://img.shields.io/github/license/sandinak/qlcconsole?style=flat-square" /></a>
</p>

<p align="center">
  <img src="docs/course/images/lesson-1-1/rig-chorus.png" alt="The Rig Overview: a show choir stage lit by the show, with risers, trusses, towers and the cyc" width="900" />
</p>

**qlcconsole** is a lighting console for macOS (with Windows and Linux
builds), a fork of [QLC+](https://www.qlcplus.org/) (Q Light Controller
Plus), based on QLC+ 4.14.4. It keeps everything QLC+ does and adds a console-style
way to work: the rig designed in the Lighting Studio and seen in 3D in
the Rig Overview before anything is patched, the show
written as cue lists with tracking, the focus done from the stage with a
game controller, and a show that moves from room to room with its
corrections, house rig and outputs kept per venue.

A show runs from the laptop, a phone or Steam Deck, QLab, a Stream Deck or
an Xbox or PlayStation controller held on stage, with a safety on every
route.

It is built for:

- **Students and school crews**: show choir and school theatre, a show
  with a few dozen to a few hundred fixtures, programmed by students and
  run by a board op calling GO. The interface says what it is doing and
  why, and a Teaching show holds real output until the instructor allows it.
- **Working lighting techs and pros**: cue lists that track, palettes,
  stage targets, per-venue focus, show control in and out, and a
  controller that runs GO without a console in front of you.
- **Teachers**: a [course](docs/course/README.md) that takes a crew from
  "what does lighting do?" to running a real show, on a virtual copy of a
  show choir stage that is never connected to real lights.
- **Touring shows**: one show file, many rooms; the tour package travels,
  each venue keeps its own house rig, patch and focus.

qlcconsole is a personal fork and **is not affiliated with the QLC+
project**. If you want a general-purpose, cross-platform controller with a
large community and forum, use [QLC+](https://www.qlcplus.org/) itself.
QLC+ shows (.qxw) open in qlcconsole, and the **Classic QLC+** view keeps
QLC+'s own tabs. **Coming from QLC+ 4?** [This page](docs/features/coming-from-qlc4.md)
says what stays the same, what's new, how to move a show over (and
back), and where each old workflow lives now.

If you use QLC+ 5 and it works for you, keep using it. QLC+ 4.x is in
maintenance upstream; qlcconsole is for people who prefer the QLC+ 4
desktop UI, and for crews who want a theatre cue list, venues and
stage-side focus. What it promises QLC+ 4 users is in
[SUPPORT.md](SUPPORT.md); where it's going, in
[the strategy](docs/project/STRATEGY.md).

**The main workflows**

| You want to | Start here |
|---|---|
| Build the rig before anything is patched | [Lighting Studio](docs/features/lighting-studio.md) |
| Write the show as cues | [Show Tree](docs/features/show-tree.md) |
| Make looks, effects and scenes | [Build](docs/features/build.md), [Effects](docs/features/effects.md) |
| Focus the rig in a room | [Venue focus](docs/features/focus-calls.md) |
| Move one show between rooms | [Venues](docs/features/venues.md) |
| Run the show | [Run tab](docs/features/show-tree.md#the-run-tab), [game controller](docs/features/show-control.md#go-from-the-game-controller-pad-run), [phone and Steam Deck](docs/features/gamepad-remote.md), [QLab](docs/features/show-control.md) |
| Check the show before the house opens | [Before the house opens](docs/features/dress-rehearsal.md) |
| Teach it | [The course](docs/course/README.md) |

**Contents:** [Major features](#major-features) ·
[Download](#download-and-install) · [Getting started](#getting-started) ·
[For teachers](#for-teachers) · [Documentation](#documentation) ·
[For developers](#for-developers) · [Support](#support) ·
[Licence and credits](#built-on-qlc)

## Major features

Every picture here is taken from the app itself, offscreen, by its own
tests. Each feature links to its page in the user guide, which is also
built into the app: **F1** opens the page for whatever you are looking at.

### The Show Tree: the show as cues

<img src="docs/course/images/lesson-1-1/showtree-tab.png" alt="The Show Tree tab: the Library, the tree of cues and layers with its S T R M F columns, and the cue page" width="900" />

The whole show is one tree: **production → cue list → cue → layer**. A
layer is a group and the looks it plays (colour, intensity, position,
gobo, beam), each a palette. Cue lists **track** as on an Eos or MA: a
cue carries on whatever it doesn't change, and grey rows say where a
value came from. The tree's **S T R M F** columns count what each cue
sets, tracks in and releases, and show its mode (Block, Cue-only) and
flags (base, skip, no move in black, venue focus). **Hits** are busking
states fired from Virtual Console buttons; a show can hold several
**productions**, and sub-cues step with Sub GO. A command line types it
all too (`Towers colour Blue dimmer 45`).
→ [Show Tree](docs/features/show-tree.md)

### Build and the Workbench

<img src="docs/images/build-tab-layout.png" alt="The Build tab: the navigator by section, the Workbench's layers, and the look editor" width="900" />

**Build** makes what the tree schedules: palettes, effects, scenes and
collections. The **Workbench** shows a scene, collection or chaser as
layers you drop palettes, groups and fixtures onto, with **+ Scene** and
**+ Effect ▾**, an inline look editor, an effect browser, scene
transitions (a look arriving fixture by fixture) and WLED effects, all
previewed live on the rig. The Show Tree borrows the same Workbench to
edit a cue, and has Build's programmer strip. Build is a tab of the
Everything view; the qlcconsole view hides it.
→ [Build](docs/features/build.md) · [Effects](docs/features/effects.md)

### The Lighting Studio and the Rig Overview

<img src="docs/images/lighting-studio-stage-marks.png" alt="The Lighting Studio's top view: trusses with movers and pars, the curtain line, the apron and the number line, a target with its stage position" width="900" />

The **Lighting Studio** is the plot: trusses, towers, risers, steps,
hangers, scenery and fixtures mounted on them, drawn in Top, Front and
Side views, with plot symbols, locks per object and per layer, and
**Plot layers** that follow the rig. The **Stage** layer holds the stage
marks (centre line, **curtain line**, **number line**) and the **apron**,
so every target reads in crew terms (*SL 2.4 · US 3.1*, in the units
set in **Settings ▸ Appearance ▸ Units**). **Stage
targets** (a mark, a riser, a soloist) let moving heads aim at places
instead of pan and tilt values. The **Rig Overview** (⇧⌘R, the picture at
the top) is the show seen from the house: beams that land where they're
aimed, haze, gobos, LED bars glowing in their live colour.
→ [Lighting Studio](docs/features/lighting-studio.md) ·
[Stage targets](docs/features/stage-targets.md)

### Focus from the stage

<img src="docs/images/focus-calls-panel.png" alt="The Venue focus panel: the call, the fixture, the save lamp, Feedback and Voice, and the controller map" width="560" />

Every focus tool is on one **Focus ▾** menu, driven from an Xbox or
PlayStation controller (or the keyboard) by someone standing on stage:

- **Quick focus**: the rig, a head at a time, into the show's own
  calibration.
- **Venue focus**: the show's **focus calls** ("Movers → Centre") in
  order, each correction saved **for this venue**, never into the show.
- **Focus this cue** (in Build, **Focus this look**): change a cue's own
  position, zoom, focus, colour or gobo from the stage, kept as one Show
  Tree step.

One controller layout serves all three. The laptop says each light aloud
(**Voice**: Terse, Standard or Verbose) and the pad's light bar and rumble
confirm a save. A **scramble** practice knocks the movers off their marks
for a crew to focus back against the clock, and the **focus report**
(HTML, PDF or CSV) is the paperwork.
→ [Venue focus](docs/features/focus-calls.md) ·
[Quick focus](docs/features/lighting-studio.md#quick-focus) ·
[Focus this cue](docs/features/refine.md)

### Venues: house rig and tour package

<img src="docs/images/venue-rig-page.png" alt="A venue's page: its house rig, the universes as Tour or House slots with this venue's outputs, and the clash check" width="700" />

The **venue chip** in the footer (*Venue: Lincoln HS*) says which room the
show is set up for; it and **View ▸ Venue…** open one venue menu: switch,
new, rename, rig and universes, venue focus, the focus report. Fixtures
belong to the **Tour**, the **House** or a **Rental**; each venue keeps its
house rig, its outputs for every universe, the channels that are not
ours, its truss trims and its target positions, in a file beside the
show. A **clash check** runs before a venue is applied and turns the chip
amber with a count when the room and the show disagree.
→ [House rig and tour package](docs/features/venues.md)

### Connections, devices and show control

<img src="docs/images/connections-by-universe.png" alt="Connections ▸ Devices by universe: each universe and what it is patched to, show control and timecode rows, and the live DMX of the universe picked" width="900" />

**Connections** replaces QLC+'s I/O manager with one device tree: this
computer, its protocols and interfaces (Art-Net, sACN, WLED, USB DMX),
each node and port, and the universes on them, with live DMX beside it.
Every patch is edited in **one connection window**, from Connections or
from the Fixture Manager, and has undo. Patches follow the network when a
show opens on another machine. **Show control** sits in the same tree:
OSC and MIDI Show Control in (QLab firing cues by number) and MIDI
timecode.
→ [Connections and patch](docs/features/connections.md) ·
[Show control](docs/features/show-control.md)

### The patch list and labels

<img src="docs/images/patch-list.png" alt="The patch list grouped by location, with filters, and its Copy, CSV, XLSX, PDF and Print Labels buttons" width="900" />

Fixtures can be stocked as an **inventory** and placed on the plot before
they have addresses; the **Patch dialog** then addresses a selection in
one go, to the nearest node with room. The **patch list** groups the rig
by location, universe or type, filters by kind and owner, and exports to
CSV, Excel and PDF; **Print Labels** makes tape labels ("Spot 3 D101") for
a Brother label printer or a sheet.
→ [Fixture Manager](docs/features/fixture-manager.md) ·
[The patch list](docs/features/fixture-manager.md#the-patch-list)

### Run and the Cue Runner

<img src="docs/course/images/lesson-1-5/run-standby.png" alt="The Run tab: the cue list with STANDBY, the next cue's description, and GO, Back, Pause and Stop" width="900" />

The **Run** tab is the board op's view: the cue list with what is
running and on standby, a description of what GO will do, and big GO,
Back, Sub GO, Pause and Stop targets, with GO on the keyboard. The
**Cue Runner** is the same runner as a Virtual Console widget. **Design**
and **Operate** keep a running show from being edited by accident, and
the readiness footer says *Ready* only when nothing is unpatched,
clashing or unrouted.
→ [The Run tab](docs/features/show-tree.md#the-run-tab)

### Three views: Classic QLC+, qlcconsole, Everything

<img src="docs/images/views-classic.png" alt="The Classic QLC+ view: QLC+'s toolbars and its tabs Fixtures, Functions, Shows, Virtual Console, Simple Desk and Inputs/Outputs" width="900" />

**View ▸ Workspace** picks the tabs: **qlcconsole** (Connections,
Fixtures, Lighting Studio, Show Tree, Timeline, Virtual Console, Run;
Simple Desk opens from **Window**), **Classic QLC+** (QLC+'s tabs, names, order and toolbars, for
someone coming from QLC+), or **Everything**. A view only shows and hides
tabs; the show is the same. An old QLC+ show opens in Classic QLC+, and
**File ▸ Upgrade This Show…** gives it a Show Tree.
→ [Getting started: views](docs/features/getting-started.md#views)

### Run the show from a game controller

<img src="docs/images/focus-mode-controller-map.png" alt="The controller map: what each button and stick of an Xbox controller does in the focus tools" width="700" />

An Xbox One or Series, DualShock 4 or DualSense pad (Bluetooth or USB)
can run the cue list from anywhere in the room (macOS and Linux for now). The pad's **Run** role
follows a few fixed rules, so a pad knocked off a stool moves nothing:

- **Arm** by holding **LB + RB**; hold them again to disarm. No other
  button arms or disarms.
- **LT is the safety.** Armed, hold LT and press **A** for GO, **B** for
  Back, **X** for Sub GO, **Y** for Sub Back. **RT** fires the armed hit.
- **LB + RB + LT + RT is the emergency stop**, on every connected pad,
  whatever it is doing.
- The pad never picks the list: the Run tab does. The Run / Tools switch
  is on the computer, the Run tab's **Pad:** button, never a pad chord.

The footer, the frame round the Run tab and the pad's light bar say one
state: **Pad: ARMED** (orange), **STOPPED** (red), **FOCUS** (blue).
With more than one pad, each has **jobs** (Run cues, Follow spot, Focus):
one pad can run cues while another focuses the venue. The same pad starts
a waiting venue focus cue with **LT + Menu**, works its calls, and ends it
the same way; its test in **Control ▸ Control Surfaces…** and **Check Mapping** show what a pad
really sends. A Steam Deck, phone or tablet is a Wi-Fi remote with the
same rules.
→ [Pad Run](docs/features/show-control.md#go-from-the-game-controller-pad-run) ·
[Controller jobs and the remote](docs/features/gamepad-remote.md) ·
[Controllers coming and going](docs/features/connections.md#controllers-and-midi-devices-coming-and-going)

### Control boards: plug in and run

<img src="tools/site/news/images/v0.5.3-board-icon-p1m.png" alt="The iCON P1-M as Control Surfaces draws it: eight faders named for their groups, the touchscreen keys and the transport, each key labelled with its job" width="900" />

Plug in a board the app knows and it **sets itself up**: its profile, its
lamps, and GO, Back, STOP and the Grand Master on its own keys, with
**Undo** if you didn't want it. It knows the Akai APC40 mkII, APC64, APC
mini mk2 and LPD8, the iCON P1-M, the Behringer X-Touch and X-Touch One, the PreSonus
FaderPort 2 and the PMJ Black 1 (the MaizeDMX asks first). **Control ▸ Control Surfaces…** draws
each board as it looks on the desk, every key labelled with its job: click
a key to give it another, and **Print Key Labels…** makes labels to cut out
and stick on. **No stop sits on a key a hand can brush**: a board without a
stop key of its own stops with two keys held together (APC mini mk2
**Shift + Scene 8**, APC64 **Shift + Stop All Clips**, PMJ **Seq + O**,
P1-M **STOP + RECORD**). Each board is rated for each job (GO, the stop, group
levels, a cue list), so you can pick the right one.
→ [Control surfaces](docs/features/control-surfaces.md) ·
[Which board for which job](docs/features/control-surfaces.md#which-board-for-which-job)

### The follow spot

A joystick **Followspot** effect aims a moving head at a subject you walk
across the stage with the pad's sticks. It knows where its operator
stands (front of house, a side tower, a balcony), can fade the head out
near its limits or when scenery blocks it, and keeps a head with more than
a turn of pan from swinging round on a long walk.
→ [Moving a follow spot](docs/features/stage-targets.md#moving-a-follow-spot) ·
[Effects: Followspot](docs/features/effects.md)

### Safe to run

A running show is hard to change by accident, and one stop always works.

- **Show only** output rule: a laser, fogger, flame relay or DMX curtain
  fires only from what is started in Operate, never from Design, a
  preview, Blind or a Test button; the emergency stop cuts it at once.
- **Design and Operate** keep a running show from being edited by
  accident; the Workbench opens off the stage in Operate.
- Two GOs a moment apart play one cue. After a crash the Run tab offers
  the cue the show was on, as a standby.
- **Before the House Opens** (Show Review) checks, on one page, that
  every universe reaches its node, the controllers are present, power and
  the screen are set, and nothing blocks the show.
- A **Teaching** show holds real output and show control out.
→ [Fixture Manager: output rules](docs/features/fixture-manager.md#output-rules) ·
[Before the house opens](docs/features/dress-rehearsal.md) ·
[Teaching mode](docs/features/teaching.md)

### WLED and hand-held candles

Patching a universe to a **WLED** device sets the device up for the show
(its name, no WLED sync, dark at power-on) and says what it did; WLED
effects play from the Workbench. Hand-held flameless candles are lit by
the show through the network IR blaster (**Generic ▸ IR Candle Remote**),
and a performer can hold a staff or candle cue by cue.
→ [Build](docs/features/build.md) · [Candles](docs/features/stage-targets.md#candles)

### And more

The readiness footer and its fixes, Blind / Park / Highlight, cloud
storage safety and the show cache, fixture definition updates, Eos show
import (with its special circuits and subs), power distribution, the
show timeline following timecode, a script that turns a calling script
into cues, and software updates that never install during a show.
→ [What's new](docs/features/whats-new.md) ·
[Other improvements](docs/features/other-improvements.md) ·
[CHANGELOG](CHANGELOG.md)

## Download and install

Releases are on
[GitHub Releases](https://github.com/sandinak/qlcconsole/releases). Under a
release's **Assets**:

| Computer | File | Notes |
|---|---|---|
| Mac (Apple silicon or Intel, macOS 12+) | `qlcconsole-<version>-universal-<date>-<rev>.dmg` | Signed and notarized: open the DMG and drag the app to Applications |
| Windows (64-bit) | `qlcconsole-<version>-win64-setup.exe` | Not code-signed, so Windows warns before it installs |
| Linux (x86_64) | `qlcconsole-<version>-x86_64.AppImage` | Make it executable and run it |

**Platform status.** macOS is the primary platform and the one the show
is run on. The Windows installer and the Linux AppImage are built by CI
on every release, and are tested less: Windows is checked on a Windows 10
machine only. There is no Raspberry Pi download: a Raspberry Pi 5 (64-bit
Debian 13) can [build it from source](docs/dev/RASPI.md).

Each release has a `SHA256SUMS` file to check the download against. The
app checks GitHub for updates and installs them at quit, never during a
show; schools can turn that off
([Software updates](docs/features/updates.md)). Students should follow the
course's [install page](docs/course/install.md), which says which release
the lessons use.

How big a show a computer can run (about 100 universes on a Raspberry Pi 5,
256 on a Linux i7, 768 on an Apple M4, computed by the engine at a test load
heavier than a real show, before output)
is measured on the [Performance](docs/performance.md) page.

## Getting started

Open the app, then **File ▸ Open** a show, or start a new one. The user
guide's [first page](docs/features/getting-started.md) covers the tabs and
views, show files and autosave, importing a QLC+ or Eos show, and four ways
a show comes together (designing first, patch first, at a venue, a row of
like structures). The
[feature guide index](docs/features/README.md#the-rough-shape-of-a-show-end-to-end)
walks a show end to end, from inventory to GO.

**Coming from QLC+ 4?** Start with
[Coming from QLC+ 4](docs/features/coming-from-qlc4.md).

**New to lighting?** The course's [Lesson 1.1](docs/course/level-1/lesson-01/handout.md)
writes the first cues of a song on the teaching show, with the mouse.

## For teachers

**The course website: <https://sandinak.github.io/qlcconsole/>** (also
qlcconsole.org/course).

[**Lighting a show choir with the Show Tree**](docs/course/README.md) is a
course for high-school show choir tech crews, released under CC BY 4.0. It
starts with no computers and ends with a crew running a real show:

- Level 0, *Lighting concepts*: why a show is lit, what the audience
  reads, lighting a song, building momentum, running a show and busking,
  with no computers; then the virtual stage.
- Level 1, *Basics*: a song into cues (colour, intensity, direction,
  timing, GO).
- Level 2, *Intermediate*: tracking, palettes, effects, moving lights,
  busking.
- Level 3, *Advanced*: patching, the rig, focus and venues, show control,
  running a real show.

**Where it stands:** every app step in Levels 0 to 2 is checked against
qlcconsole 0.5.2. Level 3 is written, and parts of it wait on time with
the real rig.

**For students:** each lesson has a [student page](https://sandinak.github.io/qlcconsole/class/1-1/)
with the show file, the steps, the exit ticket and the work for home, and
nothing else; its teacher guide gives the link and a QR code. Students
without the app can use the [browser version](docs/course/web/index.html)
of the Show Tree.

**Feedback:** a student page ends with *How was this lesson?*: zero to five
stars and an optional comment, with no names. The answers are not public;
ask for your lessons' answers as a spreadsheet (CSV) through
[Support](SUPPORT.md).

Each lesson also has a teacher guide, a slides outline and its own show
file. Start with the [course plan](docs/course/COURSE_PLAN.md); to help
write it, see [For volunteers](docs/course/VOLUNTEER.md).

## Documentation

All of it is in [`docs/`](docs/README.md):

- [User guide](docs/features/README.md): every feature, the same pages as
  the in-app help.
- [Coming from QLC+ 4](docs/features/coming-from-qlc4.md): moving from
  QLC+ 4.x, and the old workflows mapped to the new ones.
- [Course](docs/course/README.md): lessons, handouts and teacher guides.
- [Performance](docs/performance.md): how much one computer can drive,
  measured, with the method and the data.
- [Design notes and reviews](docs/README.md#design-notes): why things work
  the way they do.
- [Developer docs](docs/README.md#for-developers): building, the test
  gate, the test map, releasing.

## For developers

qlcconsole is C++ and Qt 6 (6.8 or later) widgets, built with CMake. The
engine (`engine/src`: Doc, fixtures, functions, the Show Tree model, DMX)
has no UI; `ui/src` holds the tabs, editors and consoles.

```sh
cmake -S . -B build                      # once, or when sources are added
cmake --build build -j"$(sysctl -n hw.perflevel0.logicalcpu 2>/dev/null || nproc)"
build/main/qlcconsole -o your-show.qlcc  # always open a show with -o
```

- **The test gate.** `./check-all.sh` (`make check`) builds three legs
  (Qt 6 Debug, Release, and Debug with warnings as errors) together and
  runs their test programs concurrently, then the timing-sensitive ones
  alone; it ends with `gate=0` when everything passes. `make quick` builds
  one leg and tests only what a change touches, for iterating. `make pool`
  (`./check-all.sh --remote auto --rev SHA`) runs the whole gate of a
  commit on whichever Mac of the pool is idle. CI builds and tests macOS
  and Linux on every push.
- **The help and the course are tested.** `helpbrowser_test` checks every
  link, heading and picture in the user guide; `courseshow_test` does the
  course's lessons with the mouse and takes their pictures;
  `tools/help-shots.sh` retakes the guide's pictures from the real app,
  offscreen.
- **Where to read next:** [CLAUDE.md](CLAUDE.md) (architecture, build and
  conventions), [CONTRIBUTING.md](CONTRIBUTING.md) (coding style, PNGs
  without colour profiles), [docs/dev/TEST_MAP.md](docs/dev/TEST_MAP.md) (which
  test covers what), [RELEASE.md](docs/dev/RELEASE.md) (version numbers, signed
  macOS releases, Windows and Linux builds).

This is primarily a personal fork built around one show workflow, so the
bar for outside contributions differs from upstream's; see
[CONTRIBUTING.md](CONTRIBUTING.md). A change that is really about QLC+
itself belongs [upstream](https://github.com/mcallegari/qlcplus).

## Support

See [SUPPORT.md](SUPPORT.md), which also holds what qlcconsole promises
QLC+ 4 users. Bugs and questions about qlcconsole, its QLC+ 4 parts
included, go to
[this repo's issues](https://github.com/sandinak/qlcconsole/issues), not to
the upstream forum.
When something isn't doing what you expect, try
[Troubleshooting](docs/features/troubleshooting.md) first.

## Built on QLC+

qlcconsole is written and maintained by one person, Branson Matheson. It is a
fork, not a project with its own developer community, and the people below do
not work on it or endorse it. What they did is the reason it exists.

**Massimo Callegari** wrote and maintains [QLC+](https://www.qlcplus.org/). The
engine, the plugins, the fixture library, the web interface and most of what
qlcconsole does on the wire are his work, along with fifteen years of keeping
it going. **Heikki Junnila** wrote Q Light Controller, the program QLC+ grew
from.

qlcconsole also carries code, fixture definitions and translations from many
QLC+ and Q Light Controller contributors. They are listed below by what they
gave, and QLC+'s own
[contributor list](https://github.com/mcallegari/qlcplus/graphs/contributors)
is the full record. A fix that belongs in QLC+ itself goes
[upstream](https://github.com/mcallegari/qlcplus), and qlcconsole takes
upstream's fixes in each release ([UPSTREAM.md](docs/dev/UPSTREAM.md)).

<details>
<summary>Upstream contributors whose work qlcconsole inherits</summary>

**QLC+ 4**

*   Jano Svitok (bugfix, new features and improvements)
*   David Garyga (bugfix, new features and improvements)
*   Lukas Jähn (bugfix, new features)
*   Robert Box (fixtures review)
*   Thomas Achtner (ENTTEC wing improvements)
*   Joep Admiraal (MIDI SysEx init messages, Dutch translation)
*   Florian Euchner (FX5 USB DMX support)
*   Stefan Riemens (new features)
*   Bartosz Grabias (new features)
*   Simon Newton, Peter Newman (OLA plugin)
*   Janosch Frank (webaccess improvements)
*   Karri Kaksonen (DMX USB Eurolite USB DMX512 Pro support)
*   Stefan Krupop (HID DMXControl Projects e.V. Nodle U1 support)
*   Nathan Durnan (RGB scripts, new features)
*   Giorgio Rebecchi (new features)
*   Florian Edelmann (code cleanup, German translation)
*   Heiko Fanieng, Jannis Achstetter (German translation)
*   NiKoyes, Jérôme Lebleu, Olivier Humbert, Nils Van Zuijlen (French translation)
*   Raymond Van Laake (Dutch translation)
*   Luis García Tornel (Spanish translation)
*   Jan Lachman (Czech translation)
*   Nuno Almeida, Carlos Eduardo Porto de Oliveira (Portuguese translation)
*   Santiago Benejam Torres (Catalan translation)
*   Koichiro Saito, Dai Suetake (Japanese translation)

**Translations and fixtures (from the QLC+ 5 credits, shipped here)**

*   Felix Edelmann (fixture definitions, German translation)
*   Hannes Bossuyt (Dutch translation)

**Q Light Controller**

*   Stefan Krumm (Bugfixes, new features)
*   Christian Suehs (Bugfixes, new features)
*   Christopher Staite (Bugfixes)
*   Klaus Weidenbach (Bugfixes, German translation)
*   Lutz Hillebrand (uDMX plugin)
*   Matthew Jaggard (Velleman plugin)
*   Ptit Vachon (French translation)

</details>

## License

<a href="https://github.com/sandinak/qlcconsole/blob/main/COPYING">
  <img alt="GitHub License badge" src="https://img.shields.io/github/license/sandinak/qlcconsole?style=flat-square" />
</a>

Licensed under the **Apache 2.0** License. See [COPYING](COPYING) for the
full text.

QLC+ and Q Light Controller portions: Copyright © Heikki Junnila, Massimo
Callegari, and the [QLC+ contributors](https://github.com/mcallegari/qlcplus/blob/master/COPYING).
qlcconsole additions: Copyright © Branson Matheson.

---
<p align="center">
  <img src="https://img.shields.io/badge/c++-%2300599C.svg?style=for-the-badge&logo=c%2B%2B&logoColor=white" alt="C++ badge" />
  <img src="https://img.shields.io/badge/Qt-%23217346.svg?style=for-the-badge&logo=Qt&logoColor=white" alt="Qt badge" />
  <img src="https://img.shields.io/badge/CMake-%23008FBA.svg?style=for-the-badge&logo=cmake&logoColor=white" alt="CMake badge" />
</p>
