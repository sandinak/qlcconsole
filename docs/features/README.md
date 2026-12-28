# qlcconsole feature guide

qlcconsole is a fork of [QLC+](https://www.qlcplus.org/) (Q Light Controller
Plus), based on QLC+ 4.14.4. Stock QLC+ programs a show as a flat list of fixtures, each
edited with raw per-channel DMX sliders. This fork adds a layer on top of
that aimed at designing and running a **physical rig**: build the truss/riser
structure the fixtures actually hang from, place fixtures on it, aim them at
places in the room, and build looks out of reusable presets instead of
per-fixture sliders.

Everything in this guide is fork-specific — none of it exists in upstream
QLC+. The stock scene editor, Virtual Console, Simple Desk, Show Manager
timeline, and I/O plugin system all still work the way they always have.

## Start here

In the app, **F1** opens the guide for whatever you're looking at, and
**Help** lists them all.

| Guide | What it covers |
|---|---|
| [Getting started](getting-started.md) | Starting the app, show files and autosave, finding your way around (the tabs and the Classic QLC+ / qlcconsole / Everything views), importing another show, and the ways a show comes together — designing first, patch first, at a venue, a row of like structures |
| [How do I…](how-to.md) | The jobs people do most, step by step: a first show, patching, light out of a node, drawing the rig, groups and palettes, a look as a cue, a song, busking, a board, a new venue, the check before the house opens, a class |
| [What's new](whats-new.md) | The latest changes |
| [Coming from QLC+ 4](coming-from-qlc4.md) | For QLC+ 4.x users: what stays the same, what's new, moving a show over and back, the old workflows and their new equivalents, what's different |
| [Coming from Eos](coming-from-eos.md) | For people who know an ETC Eos desk: each Eos idea and where it is here, importing an Eos show (special circuits, subs), what's different |
| [Lighting Studio](lighting-studio.md) | Building the physical rig: trusses, towers, platforms, pipes, stands, hangers, fixture mounting, plot symbols, locks, the stage lines (curtain line, number line) and the apron, the Focus menu and Quick focus; the Angled 3D view and Rig Overview, lit by the show (beams, haze, gobos, lanterns) |
| [Build Tab](build.md) | A tab of the Everything view (the qlcconsole view hides it; the Show Tree has its programmer strip and Workbench). Making the show's palettes, effects, scenes and collections: the navigator by section, the Workbench (a scene or a collection as layers, + Scene and + Effect ▾), looks out of reusable palettes instead of raw DMX, the inline look editor and effect browser, scene transitions, WLED effects |
| [Show Tree](show-tree.md) | Writing the show as one tree of cue lists, cues and layers: tracking, cue numbers and reordering, move in black, hits for busking, the Run tab and the cue runner |
| [Fixture Manager](fixture-manager.md) | Fixture-group folders, the head-layout grid editor, the inventory of fixtures not yet on the plot and the Patch dialog, output rules (relays, house and work lights), plot symbols and icons |
| [Finding fixtures online](fixture-library.md) | Search online in Add Fixture: fixtures from the QLC+ fixture library and the Open Fixture Library, downloaded, checked and kept in the show |
| [Definition updates](definition-updates.md) | Bringing old fixture definitions up to date, in your fixture folder and inside saved shows, with a way back |
| [Venue focus](focus-calls.md) | Focusing the rig for a venue on the controller, call by call; the focus calls, venues and their corrections, the focus report, scramble practice, the venue focus cue, the laptop's voice |
| [Steam Deck and gamepad remote](gamepad-remote.md) | A Steam Deck, phone or tablet as a Wi-Fi remote: the focus remote (sticks pan and tilt, the console's controller scheme), the Run page as a second screen, setup in Desktop and Game Mode, the back grips, the controller test, controller jobs for more than one pad |
| [Teaching mode](teaching.md) | A classroom flag saved with the show: scramble practice, real output held, the Operate warning, the one PIN, Make Student Handout |
| [House rig and tour package](venues.md) | Owners (Tour, House, Rental), each venue's house rig, universes and outputs per venue, channels not ours, the clash check |
| [Focus this cue](refine.md) | Focus this cue / Focus this look: changing a cue or a Build scene from the stage with the controller: position, zoom, focus, colour and gobo |
| [Stage Targets &amp; Aim Solving](stage-targets.md) | Marking points/areas/people in the room and having fixtures aim there automatically |
| [Connections &amp; patch](connections.md) | Getting the show out to the lights: protocols, interfaces and the universes they carry, editing a connection, patches that follow the network, the rig network, an output in trouble, a new Art-Net node, the WLED output, feedback to a control surface |
| [Settings](settings.md) | Every setting, page by page: the ones for the app, for this computer and for this show, finding one, what is off its default, and the picture of what goes where on the network |
| [Other improvements](other-improvements.md) | The window menu, the readiness footer and its fixes, cloud-storage safety and the show cache, Plot layers panel, editing a Stage Group in the Studio, Blind/Park/Highlight, power, auto-open shutters, web access, the Control Map, and more |
| [Shows (the timeline)](shows.md) | Tracks, items, sequences and cues, the show end, track flags, following timecode |
| [Show control (QLab)](show-control.md) | Cue numbers and cue lists; running the show from a game controller (Pad Run: arm, safety, hit, emergency stop, venue focus from the pad); QLab (or anything else) firing cues over MIDI Show Control or OSC |
| [Control surfaces](control-surfaces.md) | MIDI desks, OSC and Stream Deck: what hears a control, the rules a surface follows (modes, arming, hits and their place), the one emergency stop, the PMJ, per-device setup and a hardware checklist |
| [Effects](effects.md) | Every built-in effect, by what it does, and writing your own |
| [Keyboard and mouse](shortcuts.md) | Every shortcut, by view |
| [Before the house opens](dress-rehearsal.md) | One page before a show, offered as you go to Operate (Show Review's blockers, every universe reaching its node, Local Network, the controllers, the list Run plays, the pad's job, phone GO, power, the screen, autosave), the channel check from the pad, and the dress-rehearsal checklist for the room |
| [Glossary](glossary.md) | The words this help uses, each in a line, with where to read more |
| [What wins](what-wins.md) | When two things ask for one light: every step from the Simple Desk down to a held last look, what the Grand Master, Blackout and STOP ALL do to it, and what may reach a curtain, a laser or a flame |
| [Troubleshooting](troubleshooting.md) | When lights, the Lighting Studio or Rig Overview, files or fixtures aren't doing what you expect |
| [Software updates](updates.md) | Update checks from GitHub, the footer chip, installing at quit (never during a show), channels, and turning it off for a school |
| [Running qlcconsole in a Windows lab](windows-lab.md) | For school IT: the per-user install (no admin), the MSI, where settings and files live on Windows, MIDI controllers |

## Beyond this guide

These are on GitHub, not built into the app:

- [The course](https://sandinak.github.io/qlcconsole/) (the course website; sources in [docs/course](https://github.com/sandinak/qlcconsole/blob/main/docs/course/README.md)) — *Lighting a show choir with the Show
  Tree*, for high-school tech crews and their teachers: each lesson's
  teacher guide, handout, slides, exit ticket and at-home work, on a
  virtual copy of a show choir stage. Its lessons link back to the pages
  of this guide.
- [All the documentation](https://github.com/sandinak/qlcconsole/blob/main/docs/README.md) — this guide, the course, the
  design notes behind each feature, and the developer docs.

## The rough shape of a show, end to end

You can work in either order. The fork is built so you can **design the rig
first and patch it last** — the way a show is usually planned, before
anyone knows which node a fixture will end up on:

1. **Stock the inventory** in **Fixture Manager** — add the fixtures you
   have (or plan to hire) without addresses. They're real fixtures you can
   place, group and program; they just send no DMX yet (see
   [Fixture Manager](fixture-manager.md)).
2. **Build the physical rig** in **Lighting Studio** — trusses, towers,
   risers, platforms — and drag fixtures from the Inventory panel onto it,
   so the app knows where everything actually is in 3D space (see
   [Lighting Studio](lighting-studio.md)).
3. **Design the network** — place the Art-Net/sACN nodes and wireless
   receivers where they'll be rigged; the Studio draws the cable runs and
   the Network Report lists ports, universes and run lengths.
4. **Patch** — the Patch dialog addresses a selection in one go, and can
   place each fixture on the nearest node with room. Then wire the
   universes up in **Connections** — discover interfaces, patch them out,
   see what's actually talking (see
   [Connections &amp; patch](connections.md)). WLED
   devices get a universe each, by IP.
5. **Organize fixtures** into groups, laid out in the head-layout grid —
   or straight from where they stand on stage — for effects and
   Build-tab (Everything view) and Show Tree drag targets (see [Fixture Manager](fixture-manager.md)).
6. **Mark places that matter** — a mark on the deck, a drum kit, a person —
   as **Stage Targets**, so moving heads can aim at them instead of you
   dialing in pan/tilt by hand (see [Stage Targets](stage-targets.md)).
7. **Build looks** in the **Show Tree** (or the Everything view's **Build Tab**) by dragging color/dimmer/aim
   palettes onto scenes, instead of setting raw channel values, and give
   scenes transitions (see [Build Tab](build.md)).
8. **Check the footer.** When it says **Ready**, nothing is unpatched,
   clashing, unrouted or missing; when it says **Not ready**, click it and
   fix what it lists (see
   [Other improvements](other-improvements.md#readiness-footer)).
9. **Put it in order** in the **Show Tree** — cue lists, cues and the
   layers in them — and run it from the **Run** tab, the Virtual Console
   or show control (see [Show Tree](show-tree.md)). Virtual Console,
   Simple Desk and Show Manager still work as in stock QLC+.

If you already know the patch, the stock order still works: patch in
Connections first, add fixtures at their addresses, then build the rig
around them.

## A note on the screenshots

Every screenshot in this guide is taken from the app itself, running a real
(if synthetic) test rig — not mockups. Menu wording and layout will drift
slightly release to release; the workflow and concepts won't.
