# Web editor: a lite qlcconsole for Chromebooks (proposal, 2026-12-02)

> "what would it take to create a lite version of this tool that could run
> on chrome books and generate files usable by the full version?" (user,
> 2026-12-02)

Status: **approved as a 0.6 candidate (Q394, 2026-12-02); phases 1-5 built; hosted at https://qlcconsole.org/edit/. Q405 A (2026-12-03): the page looks and works like the app (the Show Tree, Workbench, Fixture Manager, the app's colours, icons, names and keys).**

Decisions (board, 2026-12-02):
- **Q394** Build the MVP as a 0.6 candidate: **yes**.
- **Q395** The students' Chromebooks are school-managed with Linux apps off:
  the full app can not run there, so this page is the only route.
- **Q396** Palettes editable in the MVP **if possible**: colour, dimmer,
  shutter, pan/tilt and aim palettes are in the MVP (below); effect and gobo
  palettes stay view-only.
- **Q405 A** (2026-12-03) Make it look and work like the app: the Show
  Tree on the left, a Workbench-style editor on the right (layer rows,
  palette swatches and chips), Patch as the Fixture Manager list, the app's
  colours, icons, names and keys. Still a light page: fast, offline, safe
  with the file. See *The page's layout* below.

## Why

Students have Chromebooks, school-managed with Linux apps switched off
(Q395), so the full app (AppImage in the Linux container) is not an option
there. Today a student can only prepare a show at the lab Mac.
A page in Chrome that opens a show file, lets them patch, group and lay out
cues, and saves a file the full app opens, moves the paperwork part of a
show out of lab time. The same page serves the iPad editing direction
parked on 2026-11-03.

**ROI line:** students prepare at their desks, the lab Mac is for focus and
programming with light; one page covers Chromebook, iPad and any laptop.
Cost about 7-8 agent-weeks for the MVP (palettes editable), then a ~10-15 % tax on file-format
work, held honest by one gate test.

## What it is, and is not

- **Is:** an editor of the show file (`.qlcc`, plain Workspace XML) in a
  browser. Open, edit a defined subset, save. Works offline. No server, no
  accounts; a static site on qlcconsole.org.
- **Is not:** a console. No DMX, no Art-Net (a page can not send UDP), no
  playback, no effects engine, no boards, no Virtual Console. It never
  computes a channel value.

## The rule that makes it safe: edit the XML in place

The page keeps the file as a DOM and changes the elements of its subset in
place. Everything else (151 element types in DanceHysteria-0.6: effects,
VC, boards, venues, network topology, Embedded definitions) is written back
byte-for-byte as it came. It never rebuilds a file from a model of its own,
so it can not drop what it does not know, today or after a format change.

## The subset

| Area | In the file | MVP | Later |
|---|---|---|---|
| Patch | `<Fixture>` (manufacturer, model, mode, universe, address), `<Embedded><FixtureDefinition>` | add, remove, readdress, rename; clash check; universes | positions on the plot |
| Fixture types | the show's embedded definitions; the library for new types | types already in the show; search the library, embed the one picked | full library browse with modes and channels |
| Groups | `<FixtureGroup>` with `Path` folders and `<Head>` grid | create, rename, folders, members | the head-layout grid editor |
| Palettes | `<Palette Type= Value=>`: abstract values, never channels (Color `#rrggbb` plus extra emitters, Dimmer and Shutter 0-255, PanTilt degrees, Aim a stage point) | create, edit, rename, folder: colour picker, level, pan/tilt, aim on a plan of the stage (Q396) | effect and gobo palettes (view-only in the MVP) |
| Show Tree | `<ShowTree><Production><CueList><Cue><Layer Groups= Release=><Look Key= Palettes=>` | cue lists, cues with S.P.II numbering, names, fades, notes; layers as group x palette | Release/Untrack, sub-cues, hits |

Lengths follow a Units setting like the app's Settings ▸ Units, with the
same default (feet and inches); storage stays millimetres.

Not in any phase: effects, RGB Matrix, scripts, timeline, VC, inputs,
venues, blocking, network topology.

## The one change the full app needs: bake on open

The Show Tree stores its cues as groups x palettes and **generates** the
scenes, collections and chasers that play them (`<Generated Scenes=...>`).
`ShowTreeController::bake()` runs on every edit in the app, but **not on
load**: a loaded show plays the generated functions as saved. A cue changed
in the browser would play its old look.

So the page marks what it touched, `<ShowTree ... EditedBy="web">`, and the
app, loading a tree with that mark, bakes once, clears the mark and says so
in the footer ("Cues edited on the web were rebuilt"). The page never
writes generated functions itself. That keeps every lighting rule in one
place (the engine) and is a small, testable change in
`engine/src/showtreecontroller.cpp`.

## The contract (a gate test)

`webeditor_test` (engine, offscreen): for each sample show, apply a scripted
set of edits with the page's own code (run headless under Node in the
gate; every pool host and the Linux leg need Node, a new gate dependency),
then load the result with the engine, save it again, and compare:

1. Every element outside the subset is unchanged (byte compare per element).
2. The edits mean what they said (fixture at the new address, cue renamed,
   layer's palette changed).
3. After the bake-on-open, each edited cue's generated scene matches the
   one the app makes for the same edit done in the app.

A file-format change in the app that the page does not follow fails this
test the day it lands, never a student's file.

## Fixture library

1,792 definitions, 18 MB as `.qxf`. A build step packs them into one index
(manufacturer, model, modes, channel count; a few hundred KB) plus one small
file per definition, fetched when picked and embedded in the show on save,
as the app does. The step runs from `resources/fixtures` in the same tree,
so the page and the app ship the same library.

## The page's layout (Q405 A)

The page is the app's window: a toolbar on top (Open…, Save, Undo, Redo
and the tab's own tools: + Cue List, + Cue, + Layer, Delete; Add Fixture…,
+ Group, Delete…), the tabs along the bottom with the app's icons
(**Fixtures**, **Show Tree**), the status bar (the fixture library, Units,
what just happened, ✓ Saved / ● Changed).

- **Show Tree**: the Library (In this cue list; All > Groups, Palettes by
  type, as the app's), the Show (productions > cue lists > cues > layers,
  the app's numbers and names, sub-cues and hits shown, not edited) and the
  Workbench for the selection: a cue (number, name, fade in/out, hold,
  note; its layer rows with their looks; the picked layer's groups,
  Release and a row per look of palette chips), a cue list (name, mode), a
  palette (the app's stage colours, level, pan/tilt, aim; Used by; folder)
  or a group. Under 1200 px the Library and the Show share the left column
  (a Show | Library switch); under 700 px the Workbench goes below.
- **Fixtures**: the Fixture Manager's list (Fixture Groups by folder,
  Inventory, Universes > Universe N, columns Name, Universe, Address,
  Make / model) and the selection's editor: the fixture's information and
  Fixture Properties (name, universe, address, Next Free; an overlap is said
  before Save works), Add Fixture (the library search), or the group editor.
- **Colours**: light is the palette the app draws with on a light system
  (window #efefef, base #fff, highlight #308cc6); dark is the app's Blue
  theme (`App::themePalette`, as the docs show). Both follow the system.
- **Icons**: the app's PNGs (`resources/icons/png`, copied by the build)
  and its painted icons (`ui/src/itemicons.cpp`: a palette's swatch, a
  level's dial, a shutter, an aim's bullseye, a group's kind with its badge,
  the Show Tree tab) drawn from the same shapes as SVG.
- **Keys**: arrows, Home / End, → / ← in a tree (one focus stop), Return,
  Delete / Backspace, F2, ⌘Z / ⇧⌘Z (Ctrl elsewhere), ⌘S, ⌘O, ⌘F.
- **Touch**: rows and buttons are 44 px under a finger (`any-pointer:
  coarse`), the app's denser 30 px with a mouse.

## Technology

A static page (TypeScript, no framework beyond what the site uses),
installable as an offline web app. Files open and save through Chrome's
file-system access (Drive and Downloads on ChromeOS); Safari/iPad falls
back to download and upload. Its own folder, `webeditor/`, its own help
page, and a course note in the Level 0-1 lessons where a student prepares a
patch.

## Phases and effort

| Phase | What | Agent effort |
|---|---|---|
| 0 | This note approved; `webeditor_test` skeleton; bake-on-open in the app | ~1 wk |
| 1 | Open/save in place, offline, fixture library pack | ~1.5 wk |
| 2 | Patch | ~1.5 wk |
| 3 | Groups (folders, members) | ~1 wk |
| 4 | Show Tree cue lists (MVP: numbering, names, fades, notes, layers) | ~1.5 wk |
| 5 | Palettes editable: colour, dimmer, shutter, pan/tilt, aim (Q396) | ~2 wk |
| **MVP** | phases 0-5 | **~7-8 wk** |
| 5b | Head grid, 2D plot, effect/gobo palettes | ~1-2 wk |
| 6 | Release/Untrack, sub-cues; touch polish, iPad | ~1.5-2 wk |

Calendar: phases 2-5 run in parallel after phase 1, so the MVP is about 4-5
weeks of calendar with his reviews and one classroom trial setting the pace.

## Risks

- **Cue semantics drift.** Tracking and Release/Untrack live in the engine;
  the page only edits the tree, and bake-on-open keeps the engine the judge.
- **Format tax.** Every new Show Tree or patch attribute needs a look from
  the page; the contract test makes the miss loud.
- **Managed Chromebooks may block file-system access or installs** (they
  are managed, Q395). Check the school's admin settings before phase 1;
  download/upload still works when they do.
- **An aim palette is a stage point** (millimetres in the file): its field
  follows the Units setting, and the plan view needs the venue's stage
  size, read from the show.
- **Token cost.** MVP first; phases 5-6 only after a classroom trial.

## Answered

Q394 yes, Q395 managed / no Linux, Q396 palettes editable (see Status).
Still to check before phase 1: the school's Chromebook admin settings for
file-system access and installed web apps.
