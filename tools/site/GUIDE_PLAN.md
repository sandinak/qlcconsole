# User guide on qlcconsole.org: the plan

Status: **built on `site/053-guide`, nothing published.** The owner's answers
(Q385-Q390, all A): a Guide tab after Download; the new pictures go into the
app's help too; Connections is its own help guide (F1 in Connections opens
it); a guide-only search (`tools/site/wp/qlc-guide-search.php`, a must-use
plugin of its own); the bench checklist on the site as *Checking your
board*, per board; the three new help pages in the help's contents only.
The map that drives the site is `tools/site/guide.txt`; the rest of this
file is the proposal as it was approved.

## The idea in one paragraph

The site gets a **User guide** at `/guide/`, built at publish time from the
in-app help (`docs/features/*.md`), so the help a student reads with **F1**
and the page a pro finds on the web are the same words. The long help pages
are cut into web-sized pages at their `##` headings; the cutting, the
landing page, the contents boxes, breadcrumbs, prev/next and search are site
scaffolding in `tools/site/`. Anything new a reader needs (walkthroughs, a
glossary, Coming from Eos, a missing board) is written into
`docs/features/`, so the app gets it too.

## 1. The landing page: `/guide/`

One short line on top (*"Find the job you're doing. Every page here is also
in the app: press F1."*), a search box, then eight cards, each a task with
3-6 links and a one-line "start here":

| Card | Start here | Then |
|---|---|---|
| **Get started** | Your first show (walkthrough) | Starting the app · Finding your way around · Four ways a show comes together · A show end to end · Coming from QLC+ 4 · Coming from Eos · What's new |
| **Set up a rig** | Draw the rig (walkthrough) | Lighting Studio · Fixtures and groups · Inventory and patching · Output rules and hazards · Stage targets · Power · Printing the plot · Definition updates |
| **Connect** | Get light out of a node (walkthrough) | Connections and patch · Networks, nodes and trouble · WLED · Web access and the phone Run page · Tuning the computer |
| **Build looks and cues** | Build a look and save it as a cue (walkthrough) | Build tab · Workbench · Look Editor · Effects · Show Tree: writing the show · Tracking · Hits · AI Assist |
| **Run a show** | Run a show from the Run tab (walkthrough) | The Run tab · Playing the Show Tree · Show control and QLab · The timeline · Edit Live · Before the house opens · Show Review · At a venue: house rig, venue focus, focus this cue |
| **Control boards and pads** | Plug in a board (walkthrough) | Which board for which job · each board's page · What hears a control · The emergency stop · Pages · Triggers and the Control Map · Pad Run · Steam Deck remote · Stream Deck |
| **Teaching** | Set up a class (walkthrough) | Teaching mode · Levels · Make Student Handout · the course site · For teachers |
| **Troubleshooting** | Troubleshooting index (by symptom) | Lights · Files and fixtures · Boards · After a crash · Tuning for steady DMX · Reporting a bug |
| **Reference** | Keyboard and mouse | Glossary · The workspace (window, footer, settings) · Effect script API · Hardware checklists · Software updates · Full contents |

(That is nine: *Get started* is the owner's list plus the first card a
newcomer needs. *Reference* closes the grid.) Below the cards: **Full
contents**, every page in reading order, folded in a `<details>`.

The site's existing **Getting started** page gets a "Read the user guide"
button; the **Features** page's sections and the Home workflows table link
into the guide instead of to GitHub (this also closes review item 18).

## 2. How every docs/features page maps in

Rule: a page under ~600 lines stays one web page; a longer one is cut at its
`##` headings into parts of 150-500 lines, neighbours grouped. The text
before the first `##` goes on the first part. URLs are `/guide/<topic>/`
and `/guide/<topic>/<part>/`: by topic, not by card, so a page can move
between cards without breaking a link. WordPress gives these as nested
pages (parent `guide`, then the topic).

| File (lines) | Web page(s), URL under `/guide/`, and the `##` sections in each | Card |
|---|---|---|
| README.md (107) | *A show, end to end* `show-end-to-end/` (its "rough shape" section); its guide table is replaced by the landing page | Get started |
| getting-started.md (752) | `getting-started/` Starting the app · `getting-started/finding-your-way/` Finding your way around (views, levels, features, DMX monitor, saving for QLC+ 4) · `getting-started/workflows/` Workflows 1-4 (incl. importing, Eos import) · `getting-started/running/` Running the show, Keeping it quick, Where next | Get started |
| whats-new.md (1963) | `whats-new/`: the three newest releases · `whats-new/earlier/`: the rest (one `##` per release, so it splits by itself) | Get started |
| coming-from-qlc4.md (300) | stays the existing page `/getting-started/coming-from-qlc-4/`; the guide links to it (one page, not two copies) | Get started |
| *coming-from-eos.md* (new, see 4) | `coming-from-eos/` | Get started |
| lighting-studio.md (2913) | `lighting-studio/` Why, Opening it, The four planes · `lighting-studio/structures/` Stage structures (745 lines: cut again at its `###`: structures and stretching / people, socks, faces, hangers, scenery / fountains, pixel paths, wand, free string) · `lighting-studio/mounting/` Mounting a fixture, Calibration offsets · `lighting-studio/plot/` Plot symbols, Locks, Selecting and undo, Plot layers, Fixture outlines, Network nodes and cable runs (+ other-improvements: Plot layers panel, Studio groups, DMX & power lenses) · `lighting-studio/beams/` Beams, footprint and coverage, Lanterns · `lighting-studio/focus/` The Focus menu, Quick focus. Terminology → Glossary | Set up a rig |
| fixture-manager.md (1611) | `fixtures/` Why, Layout, the grid editor, folders, Creating a group, Sub-groups · `fixtures/inventory/` Inventory · `fixtures/output-rules/` Output rules, Behaves as, Hazards and arming · `fixtures/menu-and-definitions/` Context menu, Fixture definitions. Terminology → Glossary | Set up a rig |
| stage-targets.md (858) | `stage-targets/` Why, kinds, creating and binding, which the rig shows · `stage-targets/areas-and-lines/` Area and Line targets · `stage-targets/blocking/` · `stage-targets/aim-solver/` Aim Solver, Reachability, Line of sight · `stage-targets/follow-spot/` | Set up a rig |
| plot-drawing.md (72) | `printing-the-plot/` | Set up a rig |
| definition-updates.md (153) | `definition-updates/` | Reference (linked from Set up a rig) |
| other-improvements.md (1422) | not a page of its own: a grab bag, so its `##` sections go where a reader looks for them. Connections & patch (739) → `connections/` (intro to Editing a connection) · `connections/networks/` (Patches follow the network to Setting up a new Art-Net node) · `connections/wled-and-universes/` (WLED output, Everything for a universe, Feedback) — Power distribution → `power/` — Web access → `web-access/` — Control Map → `boards/control-map/` — Blind/Park/Highlight/Flash → on `build/looks/` — Show timeline & MTC follow → on `timeline/` — Plot layers panel, Studio groups, lenses → on `lighting-studio/plot/` — Window menu, Overrides chip, Readiness footer, Cloud storage, Advanced settings → `workspace/` | several |
| system-tuning.md (124) | `system-tuning/` | Connect, Troubleshooting |
| build.md (1247) | `build/` Why, Layout, Design vs. Operate mode, Saving · `build/workbench/` · `build/outline/` The outline, Filing into folders · `build/looks/` Building a look step by step, Transitions (+ Blind/Park/Highlight/Flash) · `build/look-editor/` The inline Look Editor, Encoder banks. Terminology → Glossary | Build |
| effects.md (1205) | `effects/` intro, The effect designer · `effects/catalogue/` Colour, Dimmer, Position, Beam, Pixels and grids · `effects/matrix/` Matrix effects, RGB Matrix algorithms, WLED · `effects/music-and-control/` · `effects/stacking/` Stack a movement and an intensity effect, How a look stacks, Diagnostics, Writing your own | Build |
| docs/dev/EFFECTSCRIPT_API.md (505, in the help already) | `effects/script-api/` | Reference |
| show-tree.md (3267) | `show-tree/` intro, The tab, Working on a cue in the Workbench · `show-tree/quick-start/` · `show-tree/layers/` Adding layers, Stack effects on a layer · `show-tree/looks/` Setting looks, Line aims · `show-tree/tracking/` Tracking, Convert to tracking, Detach to plain chaser · `show-tree/numbering/` Renaming, Reordering and numbering, Songs and sections, Productions · `show-tree/paperwork/` The cue sheet and tracking sheet, The calling script, Notes · `show-tree/editing/` Seeing it on the rig, Editing the tree, Reusable layers and cues, The Library, Undo · `show-tree/command-line/` · `show-tree/hits/` Hits, Sub-cues · `show-tree/playing/` The cue runner, Group masters, Playing it, Keys and mouse, Limits and not yet | Build (writing) and Run (playing) |
| ai-assist.md (364) | `ai-assist/` | Build |
| show-control.md (957) | `show-control/` intro, Cues and cue lists, What's next, Two GOs at once · `show-control/pad-run/` GO from the game controller (499) · `show-control/sub-cues/` Sub-cues, What a command does, After a crash · `show-control/qlab/` OSC, MSC, QLab out, Checking the hookup · `boards/stream-deck/` Stream Deck (Companion) | Run, Boards |
| shows.md (198) | `timeline/` (+ Show timeline & MTC follow) | Run |
| edit-live.md (105) | `edit-live/` | Run |
| refine.md (235) | `focus-this-cue/` | Run (at a venue) |
| focus-calls.md (580) | `venue-focus/` intro, Setting up the calls, Venues · `venue-focus/running/` Running venue focus, On a PlayStation pad, The focus report, Practice · `venue-focus/focus-cue/` A venue focus cue, Telling the operator where they are | Run (at a venue) |
| venues.md (498) | `venues/` chip to the clash check · `venues/from-another-show/` · `venues/roles/` Roles, Seeing who owns what, Old shows | Run (at a venue) |
| dress-rehearsal.md (90) | `before-the-house-opens/` | Run |
| show-review.md (525) | `show-review/` The chip and panel, Accepting a finding, From the command line · `show-review/checks/` What it checks | Run |
| control-surfaces.md (2206) | `boards/` intro, What hears a control, A fader is picked up, Surface types, The rules for a surface · `boards/which-board/` = the existing *Which board for which job* page moves here (old URL kept, see 3) · `boards/this-computer/` This computer's desk · `boards/surface-map/` · `boards/pages-and-stop/` Pages, The emergency stop · `boards/assigning/` The Control Map, Assign to Control, Where a trigger works, What a control's light says · `boards/setting-up/` A board is set up when you plug it in, A board's menu and Board Log, Setting up a controller, Other surfaces, Unplugged replugged asleep · one page per board (section 4) · `checklists/boards/` Check it on the real device (571) | Boards; checklist in Reference |
| gamepad-remote.md (569) | `steam-deck/` The two pages to The controller test · `steam-deck/more-controllers/` Controller jobs, Latency, Hardware checklist | Boards |
| teaching.md (224) | `teaching/` | Teaching |
| troubleshooting.md (456) | `troubleshooting/` (one page, with a contents box) + the generated index (section 4) | Troubleshooting |
| shortcuts.md (271) | `keys/` | Reference |
| updates.md (101) | `updates/` | Reference |
| programming-tab.md (7) | none: a forwarding stub for old links (the app sends it to build.md) | — |

About 75 web pages from today's help, plus ~25 from section 4.

**A guard against drift:** the map lives in one file,
`tools/site/guide.txt` (like `gallery.txt`: a page per line, its URL,
title, and `file.md#heading` list). build.py fails if any `##` section of
any `docs/features/*.md` is placed on no page or on two, or if a file in
the help's topic list is missing. So a new help section can't be left off
the site.

## 3. Navigation

- **On every page, top:** breadcrumbs (*Guide › Build looks and cues ›
  Show Tree › Tracking*; the card is the middle crumb), the page title, an
  **On this page** box (its `##`/`###` headings; hidden under four), and a
  search box.
- **On every page, bottom:** **← Previous · Next →** in reading order (the
  order of guide.txt: the cards top to bottom), *"In the app: F1, or Help ▸
  <guide name>"*, and *Something wrong on this page?* to the Support page.
- **Links between help pages** (`show-tree.md#tracking`) go to the web page
  that now holds that heading. Anchors are made as the app makes them
  (HelpBrowser's `headingSlug`, GitHub's rule), not Python-Markdown's
  (which turns *Connections &amp; patch* into a different id); a link to a
  heading that does not exist fails the build, as helpbrowser_test does.
- **Keys:** the help writes Mac keys (⌘⇧Z). The guide shows the visitor's
  own (Ctrl+Shift+Z on Windows/Linux) with a small *Mac | Windows & Linux*
  switch; the conversion is HelpBrowser's `keysForPlatform`, ported to
  build.py.
- **Top bar:** one **Guide** tab. ~100 guide pages would otherwise all
  drop down from the theme's page list, so the header hides the guide's
  children (one CSS line, as it hides Course feedback). Owner's choice
  (question 1): a seventh tab, or Guide in place of *Getting started*
  (which then becomes the guide's first card).
- **Old URLs:** `/features/which-board/` and `/getting-started/coming-from-qlc-4/`
  stay where they are (the app, the course and release posts link to them);
  the guide links to them rather than copy them.
- **Search:** WordPress's own search block (full text, the whole site, no
  plugin, no server change) on the landing page and in each page's header.
  Its results mix in news posts; scoping it to the guide needs a filter on
  the server (question 4). Plus a **Find in the guide** box on the landing
  page: every heading of the guide, filtered as you type, from a small list
  build.py writes into the page (no server, no third-party script).

## 4. The "more"

### Walkthroughs (new: `docs/features/how-to.md`, one `##` per job)

Step by step, each 8-15 numbered steps with *You should see* checks (the
course handouts' pattern), each step linking to its detail. Written on the
example shows so a reader can follow without a rig. In the app it is a
*How do I…* topic; on the site each `##` is its own page under `how-to/`:

1. Your first show: install, open an example, press GO.
2. Patch a rig: add fixtures, address them, Patch dialog, the channel check.
3. Get light out of a node: Art-Net/sACN, the node's address, the footer saying it's reached.
4. Draw the rig: stage, a truss, hang and aim fixtures, print the plot.
5. Make groups and palettes.
6. Build a look in the Workbench and save it as a cue.
7. Write a song: cues, times, tracking, section numbers.
8. Busk with hits, and put them on a board.
9. Plug in a board and run GO, Back, the Grand Master and the stop.
10. Take the show to a new venue: house rig, roles, venue focus call by call.
11. Before the house opens: Show Review and the dress-rehearsal page.
12. Set up a class: Teaching mode, Levels, a student handout.

(12 listed; the first 10 if we must cut. QLab and Pad Run already read as
walkthroughs in their pages.)

### Glossary (new: `docs/features/glossary.md`)

The course glossary does not fit as is: its terms carry lesson numbers and
describe the course's own stage (*our risers*, *TrussC-RGB*). Proposal: a
help-page glossary of the app's words (cue, look, layer, palette, tracking,
block, hit, sub-cue, Release/Untrack, Design/Operate, Blind/Park, venue,
house rig, focus call, universe, node, profile…), each a line and a link to
its section; it takes over the four `## Terminology` sections (build,
fixture-manager, lighting-studio, stage-targets), which then link to it.
The general stage words (upstage, cyc, FOH, practical, house lights) are
worded from the course's, without its rig. The course glossary stays the
course's.

### Coming from Eos (new: `docs/features/coming-from-eos.md`)

Nothing for Eos users exists in the help beyond *Importing an Eos show* (in
getting-started.md); the course has Lesson 3.10. A page like Coming from
QLC+ 4: Eos idea → qlcconsole (channel, group, palette/preset, cue list
with tracking, parts → sub-cues, subs, the command line's syntax, Live and
Blind, Update/Record → Capture), importing the show (moved, not copied,
from getting-started, which links to it), what's different (no Eos
command-line parity, no magic sheets beyond the import, effects), and
questions Eos users ask. Site page beside Coming from QLC+ 4.

### Troubleshooting index (`troubleshooting/index/`, generated)

Symptom → page, built from the bold symptom lines (`**Nothing comes out of
a universe…**`) and `###` questions of troubleshooting.md, plus the trouble
sections elsewhere (*When an output is in trouble*, *Unplugged, replugged,
asleep*, *After a crash*, *A lamp lights under the wrong button*, *How to
tell it worked*, *Why is this light on?*), grouped Lights / Boards and pads /
Files / The screen / The computer. Generated, so it can't go stale; a
symptom with no page is a help gap.

### Per-board pages (`boards/<board>/`)

One page per board, assembled at build time from what already exists: the
board's `##` section in control-surfaces.md, its drawing (the surface map
shot), its ratings row with reasons (from its layout file, as Which board
does), its stop keys and default jobs, and a link to its checklist. Boards:
APC40 mkII, APC64, APC mini mk2, LPD8 / LPD8 mk2, iCON P1-M, PMJ Black 1,
FaderPort 2, MaizeDMX, game pads (the Sony ratings file + Pad Run), Stream
Deck, this computer's keyboard. Four of these have **no section** in the
help today (gap 1).

### Pictures

Every picture the guide shows is a help picture too (in `docs/images`,
in help.qrc), so the app and the site match. Help pictures today are 2x
and 400-600 KB; the site's are ~140 KB. build.py writes **web copies**
(1440 wide at most, 256-colour PNG via Pillow in publish.sh's venv; no
repo change), so the repo keeps one picture and the site stays light.
New pictures, all offscreen from the pool (`--shots`) or help-shots.sh,
on the help demo or example shows:

| Page | Picture | From |
|---|---|---|
| Each board page (8) | the board's surface map | surfacemap_test (the v0.5.3 news shots; APC40, APC64, APC mini, FaderPort, P1-M exist) + LPD8, PMJ, MaizeDMX |
| boards/setting-up | the "ready on universe N" notice and Board Log | surfacesetupui_test / desksetup_test |
| boards/pages-and-stop | the footer's board chip and the stop notice | footershots_test |
| The Run tab | the Run tab at STANDBY | course `lesson-1-5/run-standby.png` (exists) |
| show-tree/hits, sub-cues | hits on VC, Sub GO | course `lesson-2-6/vc-hits.png`, `lesson-2-7/run-subgo.png` (exist) |
| show-tree/paperwork | the cue sheet and the calling script | cuesheetdialog_test, callingscriptview_test |
| show-control/pad-run | the pad's arm state in the footer | padrunrules_test / footericons_test |
| steam-deck | the phone/Deck Run page | (web page: a headless browser shot of the built-in page, no app needed) |
| show-review | the Review panel with a Fix button | showreviewpanel_test |
| before-the-house-opens | the pre-show page | preshowcheck_test |
| timeline | the timeline with a song's sections | showmanager_test |
| edit-live | the Edit Live chip and a trim | editliveui_test |
| teaching | Make Student Handout's dialog | levels_test / help-shots |
| stage-targets | a line target and the follow spot | followspotcue_test, studioshots_test |
| printing-the-plot | a printed sheet | plotsheet_test |
| connections/wled-and-universes | WLED found on the network | wleddiscovery_test |
| workspace | the footer with its icons | footericons_test |
| lighting-studio/beams | the light map | lightmapview_test |
| how-to walkthroughs | one or two per walkthrough, mostly reused from the above | — |

About 30 new pictures; at web size ~4 MB on the site. In the app the
originals add to help.qrc (question 2).

## 5. Gaps in the help (ranked)

From CHANGELOG (0.5.x and Unreleased) against `docs/features`:

1. **Four boards have no section of their own**: the APC40 mkII, APC64,
   APC mini mk2 and MaizeDMX are rated, drawn and set up by themselves, but
   their keys, stop and default jobs are only scattered through
   control-surfaces.md (and its bench checklist). The FaderPort 2, LPD8,
   P1-M and PMJ each have one. Needed for the board pages.
2. **The Run tab has no page.** It is where a show is run, yet F1 there
   opens *The cue runner* (93 lines in show-tree.md); STANDBY, Pause, Stop,
   the Pad button, Edit Live's switch, the cue list following the cue on
   stage are told in pieces across six files. Proposal: a `## The Run tab`
   section in show-tree.md beside the cue runner (no code change; F1 can
   point at it later).
3. **Connections live in "Other improvements".** The patch and every
   network/node setting (739 lines) are where nobody looks; the site fixes
   the findability by placement, but in the app it is still a grab bag.
   Optional: move it to its own `connections.md` (old anchors forwarded, as
   programming-tab.md is). Question 3.
4. **Design and Operate in one place.** The mode that changes what every
   tab does (Operate locks the patch, the Workbench goes Blind, the double-GO
   guard, PIN) is told in 13 lines in build.md and pieces elsewhere. A short
   `### Design and Operate` in getting-started.md's *Finding your way
   around*.
5. **The footer's chips.** Every chip (Venue, Desk, a board's, Pad, Edit
   Live, Review, update, power, timecode) and View ▸ Footer: a table of what
   each says and what a click does, in *Readiness footer*. Today there is
   one line on View ▸ Footer.
6. **Installing.** No help page says how to install on each system
   (macOS, Windows, the AppImage, the Pi's .deb); it is in README and the
   course's install.md. Short `## Installing` at the top of
   getting-started.md (the site's Download page links to it).
7. **Coming from Eos** (section 4): only the import is told.
8. **Glossary** (section 4): four separate Terminology lists, no one place.
9. **Virtual Console and Simple Desk**: "they work as in QLC+" but the
   fork's changes (Song sections in a VC Cue List, cue lists that follow the
   cue, Assign to Control, kiosk mode) have no home. A short page that says
   what changed and links QLC+'s own manual for the rest.
10. **Studio groups (Fixture Studio)**: 21 lines for a whole editor.
11. **Raspberry Pi**: the .deb and the Pi recipe are in docs/dev/RASPI.md
    only; system-tuning.md has the tuning. A user-facing section.

## 6. Effort and order

| Step | What | Size | Gate |
|---|---|---|---|
| A | build.py's guide: guide.txt map and its drift check, the cutting, anchors as the app makes them, links between pages, contents, breadcrumbs, prev/next, keys switch, web copies of pictures, the landing page, the Find box, board pages from existing text; load.py: Guide tab and hidden children. Output with `publish.sh --build` only. | 1-1.5 days | none (site only); a preview to show the owner |
| B | Help text for gaps 1, 2, 4, 5, 6 (boards, Run tab, Design/Operate, footer, installing) | 1 day | `--quick` on the pool: helpbrowser_test, units_test |
| C | New help files: how-to.md (walkthroughs), glossary.md, coming-from-eos.md, each in help.qrc and `kTopics` | 1.5 days | `--quick`, then `--strict` |
| D | Pictures: the shots above, offscreen via `--shots`, into docs/images and help.qrc | 0.5 day | `--quick` |
| E | Optional: gap 3 (connections.md), gaps 9-11 | 0.5-1 day | `--quick` |
| F | Owner review of the preview; then he publishes | — | — |

A alone gives a complete guide of today's help; B-D are what make it
detailed. A and B can run side by side (different files).

## 7. Questions for the owner

1. **Top bar:** a seventh tab *Guide*, or Guide in place of *Getting started*?
2. **Pictures in the app:** ~30 new help pictures add a few MB to the app
   (web copies are separate and small). OK, or keep some site-only?
3. **Connections:** move it out of Other improvements into its own help
   page (in-app links forwarded), or leave the app as is and fix it on the
   site only?
4. **Search:** site-wide WordPress search (no server change), or a small
   server filter so the guide's search shows only guide pages?
5. **Hardware checklists** (the 571-line bench list, the pad checklist):
   on the site under Reference, or GitHub only? They read as a bench list.
6. **New help topics** how-to, glossary, coming-from-eos: OK to add three
   entries to the Help menu (the menu-count guardrail: it grows by three)?
