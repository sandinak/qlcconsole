# TODO — the roadmap and open work

Only what is still to do, grouped by release line. Shipped work, with its
build notes, is in [DONE.md](DONE.md): when something ships, move its entry
there (the clean-ups' moves are under "Moved from TODO.md (2026-12-16)"
and "(2026-12-20)"). Direction and guardrails: [STRATEGY.md](STRATEGY.md).

**Release lines** (docs/dev/RELEASE.md "Release lines"): `main` is
production, **0.6.x**, the line the Feb 3, 2027 show runs on. `next` is
**0.7.0**, the announce release (alpha, then betas on the updater's
Pre-release channel). A fix lands on main and reaches next by the main →
next merge; a feature lands on next only. Older section titles keep the
roadmap names they were written under ("0.4", "0.5", "0.5.x"); the
release-line headings below say where each item stands now.

---

## The roadmap at a glance (2026-12-22)

### 0.6.x on `main`: production, until the Feb 3 show

1. **0.6.0 is out** (published 2026-12-20, tag v0.6.0 = e481dedde), with
   the Art-Net shared-socket fix (PR #40) and the MP3 decoder fix. The
   site's 0.6.0 pages follow.
2. **Waiting for a main train** (fixes, tooling and docs, no features):

   | Item | Branch / PR | State |
   |---|---|---|
   | Space in the Run tab's Cue # box never fires GO (owner, 12-21) | being built | main first, then next |
   | Pool watchdog, pre-sleep list, memory limit | PR #34 | open |
   | Course Lesson 2.8, Typing the show (+ two command-line fixes) | PR #44 | strict and CI green; owner OK'd 12-20 |
   | Help: pictures of power distribution | PR #46 | open |
   | Console parity pass (Eos, grandMA3, MagicQ, Hog 4, ONYX, Titan) | PR #50 | docs only |
   | Website redesign: home page, hardware section, board pages | PR #57 | site |
   | gitsync: the full gate's line wins over a later strict line | `claude/project-thread-vntg4t` | built 12-14, never trained |

3. **Show nits and bench fixes only.** The show is written in the app every
   day; those fixes go before anything else. Nothing else lands on main.
4. **Stability and performance before the show.** Done: a 4 h soak on
   evoms (12-17: worst tick 18 ms, RSS flat), the show-safety read of
   0.6.0 against 0.5.2 (12-19, no show-stopper; leftovers below), 0.6.0's
   `make perf` on newaudio. Left: `make perf` again at the freeze (on a
   pool Mac's fast cores, not ender's), a reboot of evoms before Feb 3
   (swap). **evoms is the show Mac**; the on-site checklist is
   [PMS_ONSITE_CHECKLIST.md](PMS_ONSITE_CHECKLIST.md) (its "Running the
   show on 0.6" lists the behaviour changes to rehearse). The owner sets
   Behaves as: Light on the four fountain relays in the show file.
5. **Holiday, 12-26 to 1-3**: the owner works remotely over VPN; ender and
   brm2 likely travel, and dink leads the pool from the 12-24 cutover
   (planned in its own thread).
6. **Production freeze**: about Jan 20 (suggested, not yet confirmed).

### 0.7 on `next`: the announce release (feature lock coming)

**Still being built before the lock** (each to the three depths of
docs/design/DEPTH_PLAN.md, on next):

| Item | Branch / PR | State |
|---|---|---|
| G1 gels by number and Kelvin, matched per head's emitters | `claude/project-thread-9e6tje-g1` | built; cloud-tested, pool `--strict` not run |
| G2 Step Between: palette step effects, phase 1 (colour) | PR #58 | built; pool `--strict` asked |
| G3 fade curves and per-look delay (PLAYBACK_TIMING_DESIGN P2) | its own thread | being built |
| G4 cue Link and Loop in the Show Tree | PR #59 | engine tests green in cloud; pool `--strict` not run |
| Show files move between desks and venues; boards known by USB ID | PR #55 | built; pool `--strict` not run |
| Test orientation: aim level at centre stage | PR #54 | `--strict` pending |
| A printed sheet for each phone user, and the crew PIN for spotters (owner, 12-24) | `claude/project-thread-bm4c82` | built, after PR #141; pool `--strict` not run |
| The cue Edit page in rows, Blocking on or off per show, Advanced in teal, curves drawn (owner, 12-27; docs/design/CUE_PAGE_ROWS.md) | PR #222 | on `next` since Dec 28 |
| The layer page: a row no light in the layer can do folds into one line, Position on fixed lights says where they point, "Spots only" on a mixed layer, no Shutter row (UX-87, UX-93; owner, 12-27; docs/design/LAYER_PAGE_ROWS.md) | PR #222 | on `next` since Dec 28 (the Dec 29 train) |
| The cue page's second round: layers one line beside the tree that has them, on the page and in the docked Workbench; Cue and Cueing together, with Calls; notes under every tab (UX-94; owner, 12-28; docs/design/CUE_PAGE_ROWS.md) | PR #246 | on `next` since Dec 29 |
| Less to read on the Show Tree's pages: the explanations are on the ⓘ and mouseovers (UX-77; owner, 12-29; docs/design/CUE_PAGE_ROWS.md#less-to-read) | PR #255 | on `next` since Dec 29 |
| The top bar's "Changed: …" list is a count by the command line, "Also changed 22 other cues" (owner, 12-30; docs/design/CUE_PAGE_ROWS.md#less-to-read) | PR #295 | on `next` since Dec 30 |
| Stage at Risk by cause: off the show's network is one problem, with the universes under it (owner, 12-30; docs/features/other-improvements.md#one-cause-one-line) | PR #296 | built, for the next train |
| Operate stays on the current tab, no jump to Run (owner, 12-21) | its own thread | being built |
| Depth plan D3 to D6 (depth rows, the seven-control budget, a command per Tune setting, next-depth tips, walker click budgets) | after G2, depth-plan thread | not started |

**On next** (5d6c32ccd, 2026-12-21). Leftovers are in each section below.
- *Show Tree and running*: the 0.7 UI redesigns (R1–R3, A, B, C, S, state
  colour roles, the Student cue page), the depth plan's More fold and
  changed-from-default marks (D1, D2, PR #51), sub-cues (GO plays the
  cue's own look, Sub GO steps and loops), Rehearsal mode and Rehearse a
  cue list, faster cue picks and undo (PR #26) with row patching, the
  Library's group rows, Preview in Design as a setting, tips with an off
  switch (PR #31), the Timeline's video and rig side by side (PR #49).
- *Effects*: Ring with Stomp and Heartbeat (goes with a follow spot on the
  same target), Matrix Veins (PR #43), Mirror Ball (PR #52), Matrix Zips,
  Beam Shapes, Laser Pattern Chase and Step Climb with the effect browser
  grouped by job (PR #53), the effect engine speed-up (writeDMX 8.4 → 2.7
  ms, cached base values, number answers).
- *Boards*: X-Touch Show Tree and Build modes, tracked values on the board
  (own layer on ENTER, SHIFT+ENTER updates the source), strip state
  colours, the ▼ drill (lights, colour, effect), Speed mode on USER, a game
  pad aiming inside a layer, the bench ideas (MUTE, SOLO flash, F1 blink,
  Design/Operate key), label strips at the measured spacing (PR #25), the
  X-Touch bench walked on the virtual bench.
- *Rig and output*: heights from the stage deck with house floors (PR #41),
  floor follow phases 1 and 2 with the fitted offsets, layer rides and the
  virtual dimmer for RGB-only lights (PR #7), the Connections Protocol and
  Target columns, the OLA node check, RDM discovery and setup (PR #12),
  WLED pixels by DDP, real-time universe threads only up to what the Mac
  serves (PR #37), engine fixes and picks from upstream QLC+ (PR #42).
- *Other*: workspace levels L3 and L4, Pad Run / MSC / MTC on Windows,
  video track Mute (sound only) and Disable, hold updates for a show
  (PR #36).

**Built, waiting for a next train or the owner's OK:**

| Item | Branch / PR | State |
|---|---|---|
| Catch and Color Catch: lights that can't point come up, duck or take the colour as a moving light's beam sweeps through theirs, or as a person walks through it (asked 2026-12-27, [design](../design/CATCH.md); ROI: a look other desks need a tracking system or hand-built zones for, from the plot and follow spot code we have; two effects in the list, no new model, tab or menu item) | `claude/project-thread-yqmjqy` | built 12-27, PR #226; every cue of the February show plays the same; pool `--strict` left |
| Heights from the stage deck; house floors (flat, rake, pit) | PR #41 | strict gate=0, CI green; ready |
| Engine fixes and picks from upstream QLC+ (reviewed to 1bd1e92c1) | PR #42 | needs pool `--strict` |
| Matrix Veins effect (rising lightning veins, near and far) | PR #43 | built; preview video in project files |
| Timeline: the video and the rig side by side (ROI: line cues up against the picture and the stage at once, no window to arrange; reuses the Student stage pane, one bar button, no new menu bar item) | `claude/project-thread-d81jyf` | built; pool `--strict` left |
| Fade curves and a delay per look (console parity G3; ROI: a mover's visible move and a slow colour turn look natural, "light, then colour" without a follow cue; on the existing cue and look models, no new menu bar item) | `claude/project-thread-vm76gn` | built; pool `--strict` left |
| Mirror Ball effect: a turning mirror ball's spots across the steps, fences, tower bars and washes, by where each light stands (his ask 2026-12-20; ROI: a look the show asked for, one effect script, no new model) | `claude/project-thread-rzn9k9` | built; effect tests pass on Linux (cloud), pool `--strict` not run yet |
| DDP: the Patch dialog patches a DDP WLED on its own universes out as DDP | `claude/project-thread-k758a2` | built 12-23; pool `--strict` left |
| Cue Link and Loop (docs/design/CUE_LINK_LOOP.md, console parity G4; ROI: a pre-show that repeats until GO, the depth plan's failed task 4, on the cue model we have: one row, two command words, no menu item) | `claude/project-thread-ty62gs` | built; pool `--strict` left |
| Web fixture library, phase 1 (Search online in Add Fixture, nightly index) | `claude/project-thread-65mcj8` | built 12-16 |
| Behringer X-Touch One as the board that runs the show: GO, Back, STOP + ▶▶, Grand Master, H1 to H4, the next cue on its screen (owner's ask 2026-12-24; ROI: a small, cheap desk whose screen says what GO will do; a board type on the models we have, no menu item) | `claude/project-thread-tuwtt3`, on PR #188 and PR #180 | built 12-25; pool `--strict` and a real board left ([what only a real one can say](../features/control-surfaces.md#what-only-a-real-x-touch-one-can-say)) |
| `try` on the command line: a change to the selected cue seen and not recorded, `keep` or Esc (docs/features/show-tree.md "Try a change"; owner's ask 2026-12-29; ROI: a look is judged on stage before it is in the show, with nothing to undo) | `claude/project-thread-qlybub`, on PR #263 | built 12-30; pool `--strict` left |
| The command line's review (his pick 2026-12-29, "Bugs and all five"; ROI: a slip in Operate asks before it deletes, and an Eos or shell user's words work): eight bugs, questions in Operate, `cue 1.0.2 fade 3`, new things said; then `at 50`, `full`, `+10`, `3/5` and words like `rm`; then pasting several lines | `claude/project-thread-t76056`, PR #263 for the first part | built 12-29; pool `--strict` left |
| Seven more typed commands in the Show Tree: delete, renumber and move, cues named after fade / hold / modes, note and needswork, a layer's groups, renumber song, cue times (his pick 2026-12-22; ROI: no reaching for the mouse in the middle of typing a song; words in the one command line, no menu item) | `claude/project-thread-sywee3` | built, on top of the song rename branch; needs pool `--strict` |
| Tab on the command line says what can come next (docs/features/show-tree.md "Tab completion"; owner's ask 2026-12-27; ROI: a cue is typed without knowing the words or a name's spelling, and every new command completes from its row in the table with nothing more written; one list over the line, in the tree and in Build, no menu item) | `claude/project-thread-89fc7s`, PR #233 | built 12-27; pool `--strict` left |
| Typing and the mouse, balanced (UX-92; owner's asks 2026-12-27, "we want to be as comprehensive in this fix as we can"; ROI: a run of cues changed in one line or one page, and whichever hand is free works: a menu action shows its line, a click or a board's SELECT goes into a line half typed; words in the one command line, one page, no menu item) | `claude/project-thread-p8n0c6`, PR #232 | built 12-27; pool `--strict` left; what has no line on purpose is in "Later" below |
| The command line edits as a terminal does: Ctrl-U and the emacs keys, vi by choice, ↑ keeps a half-typed line (docs/features/show-tree.md "Editing the line"; owner's ask 2026-12-28; ROI: hands that know a shell fix a line without reaching for the mouse; keys in the one command line and one row in Settings, no menu item) | `claude/project-thread-i3ev1n`, on PRs #232 and #223 | built; pool `--strict` left |
| Where the command line is, on its prompt: production, set (cue list), song and the cue or layer selected as a path, `cd`, `ls`, `pwd`, `open` (or `.`) and `close`, a cue's short number inside a song, and `copy to …` from there or `copy 1.2.3 to` a song, cue list or cue by name (docs/features/show-tree.md "Where the line is"; owner's asks 2026-12-28 and 29; ROI: a song is written without typing its number in every line, and the prompt says what `delete` will reach; the tree's selection shown as a path, no new state, no menu item) | PR #243; `open` and `close` on `claude/project-thread-32fqvi` | on next since 2026-12-29; `open` built, pool `--strict` left |
| Cues put in between by typing: `copy`, `dup`, `paste` and `move` with `before` or `after`, a dash for `thru`, room made or point numbers taken as you answer, and the same question for ⌘V and ⌘D (docs/features/show-tree.md "Putting cues in between"; owner's asks 2026-12-29; ROI: a run of cues goes into the middle of a song in one line, without renumbering by hand first; words in the one command line, no menu item) | `claude/project-thread-8t5jc1` | built 12-29; pool `--strict` left |
| Copy one thing onto another by typing: cue, layer, look, times, hit, song, list, production, with a question before anything is replaced; `replace` a palette, `swap` two cues or groups, `move layer … to`; Copy Colour to Cues… by mouse (his ask 2026-12-27; ROI: a look, a song or last year's show carried over in one line; words in the one command line and one item on a look's menu, no menu bar item) | `claude/project-thread-8t5jc1`, PR #234, on top of PR #233 | built; pool `--strict` left |
| Site reel: record the website's clips from the app | PR #17 | used for the site; not gated |
| Roadmap note: performer tracking with UWB tags | `claude/project-thread-oq1d2m` (aad507b4e) | docs only; its text is in "Later" below |
| Locked and Mounted, Stage Groups and their icons in the Lighting Studio (his ask 2026-12-22; ROI: placing and locking a rig works one way everywhere, no light dragged off by accident; on the existing plot and Plot layers, no new menu bar item) | `claude/project-thread-xf3lvs` | built; pool `--strict` left |
| Run tab organized: hazards, spotters, crew, remotes and Parked in a column of their own, the next cue's hazards under NEXT and in Calls, a stage picture on a big screen, and a Hazards widget for the Virtual Console (his ask 2026-12-23; ROI: the operator sees every spotter and hazard before GO; it moves what was there, adds no tab or menu bar item) | on PRs #147, #149, #150, #104, #105 | built 12-24; pool `--strict`, a Mac and real phones left. Later: Dry or Live badges, *sent in Setup*, the hand-pulled curtain's Done button |
| Ready Check on Run: ask every crew and spotter phone *are you ready?* at once (his ask 2026-12-23; ROI: 5 minutes to test a whole show at a competition, and one press says who is missing; on the crew calls and spotters we have, one button, no menu item) | `claude/project-thread-keemu4` | built; pool `--strict` and real phones left |
| Crew Calls window: every cue's calls in one table, Window ▸ Crew Calls… (his ask 2026-12-28; ROI: a whole show's calls typed and checked in one place, not a cue at a time; on the crew calls we have, replaces their dialog, one menu item) | `claude/project-thread-8iuprn` | built 12-28; pool `--strict` left |
| Stage manager's view on a phone or iPad: on stage now, the next cue with every station's standby and who stood by, what is coming, the script beside it (his ask and pick 2026-12-28; ROI: the SM calls from one page instead of paper and the Run tab; it only looks, on the crew phones' web page) | `claude/project-thread-8iuprn`, after the window | built 12-28; pool `--strict` and a real iPad left |
| Hazards: none fires in Design, drawn SAFE / SKIPPED / NO SPOTTER on the rig views, going into Operate disarms (his ask 2026-12-23; ROI: a cue with a laser can be designed and seen without firing it; on the existing rig views, no menu item) | `claude/project-thread-yopye9`, on PR #132 | built 12-24; pool `--strict` left |
| Hazards: Dry or Live per hazard and mode, a dry run plays its cue and its spotters and nothing comes out, FIRES FOR REAL / DRY RUN alerts on Run, the footer and the phones (his ask 2026-12-23; ROI: rehearse a confetti cue without spending it; one button in Run's Hazards box) | `claude/project-thread-yopye9-dry`, on PR #150 and PR #141 | built 12-24; in by January 10 fully tested or left out; Dry/Live on the Hazards page and who must clear per mode are the phone spotters' branch; pool `--strict`, real units left |
| Two kinds of group: a cue picks a Stage Group, fixture groups follow the groups they are made of, no more Sets (his pick 2026-12-22; ROI: one less thing to learn, and a name says what it does; replaces a model, adds none) | PR #79, on PR #77 | built 12-22 with his three picks (Studio Groups folded in; ask on removing, tell on adding; Effects run across); pool `--strict`, and a 0.7 file in the 0.6.0 app, left |
| Settings in one window: the app's, this computer's and this show's pages, what is off its default, a picture of the network, Phones join and the Wi-Fi code on sheets (his asks 2026-12-27; ROI: one place to look instead of three, and "why is nothing going out" is answered by looking; replaces the General and Advanced tabs, the Show Settings boxes and Connections' web access box, no new menu item) | `claude/project-thread-286xxp`, after PR #223 | merged 12-28 and 12-29 (PRs #223, #247); Web Pages under This Show, with a footer line the first time a show turns them on here (his ask 12-29), built 12-29. Left: one network per venue; View ▸ Tips goes; Custom… into Tabs & Features |

**Waiting on the owner:**
- **Web fixture library phase 2** (Share a definition to OFL / QLC+): the
  owner's OK to contact OFL's maintainers. Proposal:
  https://claude.ai/artifact/AwT6kBMPWjq1mF26MBkVfD
- **Windows bench** for Pad Run / MSC / MTC (docs/dev/WINDOWS_CLASSROOM.md)
  before it rides a beta; a Win11 bench box is undecided. Code signing
  waits for a real Windows school.
- **Bench passes on hardware**: the X-Touch 0.7 steps
  (`/mnt/project-files/xtouch-07/bench-steps.md`, on evoms), DDP and the
  OLA check on the real WLED and Pi, RDM on a real fixture (USB Pro).
- **Companion module**: publishing it is the owner's call.
- **A usability session** with three students and two programmers on the
  depth plan's five tasks (DEPTH_PLAN.md).

**Candidates for 0.7 if they fit before the lock, else 0.8** (each wants
an ROI line and a depth line first, STRATEGY.md guardrails 2 and 9):
- **X-Touch**: spare keys steps 3 and 4 (Colour/Beam keys, Effect key with
  the jog picker), the V-Pot aiming fallback and its one-time tip; the drill
  for other attributes and members; run features (per-cue motor faders on
  GO, Pages on BANK, Control Map places Part B). The X-Touch is not in the
  show rack, so these ride the announce release.
- **The iCON P1-M with its display**: port the X-Touch features when the
  display add-on arrives; APC64 pad colours for the strip states.
- **Floor follow phase 3** (a tracker or a simple camera as TargetFeed) and
  EffectFit counting floor lights.
- **Effect engine, next**: what still allocates per tick (GC), then the
  threading scope (`/mnt/project-files/perf/effect-engine-threading-scope.md`).
- **Control surfaces CS4–CS8** and the bench passes no surface has had
  since the Build era ("Control surfaces" below).
- **Controller looks per pad type**, Steam Deck first (needs his Deck).
- **Effects run across** (was "Grid follows the plot"; his picks 2026-12-22):
  one setting on a fixture group, *The stage, from the front* / *The stage,
  from above* / *This group's own grid*. Built with PR #79.
- **Hit buttons for 0.7** (built 2026-12-24, `HitButtons`): RT held + a
  button. Course lesson 3.5 (student, handout, teacher guide), the glossary's
  Pad Run and the site's Control Surfaces page still say RT fires the armed
  hit; change them with the 0.7 release, not before.
- **Lesson 2.3 for 0.7**: Make Set… becomes a fixture group; change the
  lesson, its show files and the course glossary with the 0.7 release, not
  before (students are on 0.6). Then empty `EXPECTED_STALE` in
  `tools/check-course-ui-names.py`.
- **Ruler markers** (his idea 2026-12-22): marks on the plot's rulers that
  draw a line to line things up to, like the number line.
- **Timeline P3 and P4** (markers bound to sections, a timecode ruler) and
  the cue-list clip's leftovers ("Cue lists on the timeline" below).
- Q265 from the 2026-11-18 decisions: a Build scene dropped on a cue lands
  as layers, and ▣ blocks get Make It Layers….
- **Console parity majors** (docs/dev/CONSOLE_PARITY.md, pass of
  2026-12-20; ROI lines there): **G1** gels by number and whites by Kelvin,
  matched on each fixture's emitters (on next 2026-12-22, PR #62);
  **G2** palette step effects (steps or a wave between the show's palettes,
  with the Spread row); **G3** fade curves and a per-look delay
  (PLAYBACK_TIMING_DESIGN.md P2); **G4** cue Link / Loop. The weekly parity
  check adds to this line.

### 0.8: the next release after 0.7 (agreed 2026-12-21, not started)

Picked from work already scoped or put off (the console parity pass's G5
to G7 and older backlog); none of it is in 0.7. Each wants an ROI line and
a depth line before it is built.

1. **A hot-spare second laptop** (leads 0.8; owner, 2026-12-21). A second
   Mac follows the show Mac live (the same show file, the same cue and
   position), and takes over output if the first one stops, so a crash or
   a dead laptop does not drop a live show. Parity G7. Not multi-user
   editing (still on STRATEGY.md's "not built" list): the spare only
   follows. To scope first: how it follows (show file and cue state over
   the show network), what decides the takeover (manual key, or output
   lost for N frames), and how two desks never drive the same universes at
   once.
2. **Palette steps for position and beam** (G2 phase 2): position, beam
   and gobo palettes as steps. Needs an engine change: the script's look
   object has to carry those values (docs/design/G2_PALETTE_STEPS.md on
   PR #58).
3. **A Swop (solo flash) button** (G5; PLAYBACK_TIMING_DESIGN P4, never
   built): flash one thing and everything else out while held. The
   beat-quantized Swop in "Backlog — asked for" folds into it.
4. **Flame, CO₂, confetti and cold spark drawn in the Rig View**: hazard
   bursts draw nothing today (the concert effects survey, 2026-12-20, item
   3; deferred then because the rig has no SFX units). Agreed again by the
   owner 2026-12-24, after the comparison with other visualizers (item 10).
5. **MVR rig file import** (G6): bring in a rig (fixtures, positions,
   patch) from an MVR file made by another console or a CAD tool.
6. **OLA nodes: Fix on Node and discovery** beyond today's read-only check
   (the leftovers in "OLA nodes" under 0.7 below).
7. **Sharing fixtures with the Open Fixture Library** (web fixture library
   phase 2), if it misses 0.7.
8. **Strobe ranges handled by the app, the rest of it** (owner, 2026-12-23:
   "if a range is documented as part of strobe it should be treated that
   way"). Built for 0.6.x (PR #119): where a fixture's definition says a
   range strobes, an intensity level never lands in it, a "No strobe" range
   is never drawn as a strobe, and a channel modifier that already does the
   limiting is not limited a second time. The Strobe effect that uses each
   light's own strobe is 0.7's. Left:
   - **The two parts shown apart.** Wherever a level is set (faders, the
     channel console, the Look Editor, Test), a channel with both reads as
     Intensity 0-100% plus Strobe, off unless asked for, so nobody has to
     know about a modifier such as "LED-No Strobe" to dim a light.
   - **The light's own strobe when it shares the dimmer's channel.** The 0.7
     Strobe effect (PR #125) uses a light's own strobe only on a Shutter
     channel; one like the LM70 is flashed by level. Use its strobe range.
   - **Nine stock definitions too unclear to fix from the file alone**, listed
     in `QLCChannel_Test::noStockLevelLandsInAStrobe`: each needs its
     maker's manual.
9. **Assign Spotter on a fixture or a Fixture Group** (owner, 2026-12-23,
   for after the February show; ROI: a hazard gets its spotters where the
   light is patched, on the lists Show Settings ▸ Hazards already keeps, one
   right-click row; depth: Standard). Right-click ▸ Assign Spotter ▸ ticks
   the show's spotters; the people themselves stay in Show Settings. A group
   is one row there, its members take its spotters: one that joins gets
   them, one that leaves keeps what it had, and either change disarms it and
   shows in Show Review. It is never left with nobody without saying so.
10. **A perspective camera in the Rig Overview** (owner, 2026-12-24, for
    after the February show; ROI: every picture and clip of the rig reads as
    a room, and a saved view can be a real seat; depth: Standard, one choice
    in the View menu). Today the view is orthographic: near and far things
    draw the same size. The projection, the depth buffer, picking and the
    pointer's readout (`StructureStudioView::worldAt()`) all assume that, so
    scope those first. From the comparison with other visualizers
    (https://claude.ai/artifact/37ChPjz7vEdVacKGsNZYcb): Eos and grandMA3
    have one.
11. **Save a picture or a video of a cue or a song from the Rig Overview**
    (owner, 2026-12-24, for after the February show; ROI: a director sees
    the show before load-in, and it promotes the feature; depth: Standard).
    The picture is the small half and can go first. Best after item 10, so
    what is saved is in perspective.
12. **Import a show from an older ETC Express/Expression or Strand desk**
    (owner, 2026-12-27, for after the February show; ROI: a school replacing
    an old desk keeps its patch, groups, cues and subs, on the Eos import we
    have; depth: Standard, no new idea to learn). These desks save USITT
    ASCII, and `EosAsciiParser` already reads the standard's own `Patch`,
    `Group`, `Cue` and `Sub` records; no file from one of them has been
    tried. To scope first: get a few real show files, see which of each
    maker's extra records matter, and name the desks in **File ▸ Import**.
    When it ships, the site's Coming from Eos page drops its untested route
    through the Eos software ("Older ETC and Strand desks").
13. **Throw: a light that isn't there** (owner, 2026-12-27, picked from six
    playable ideas after Catch, https://claude.ai/artifact/CNufdSCwJxFpNVNkMU7Loj;
    ROI: a spell, a thrown lantern or a shooting star from the lights a show
    has, by the plot instead of a chase timed by hand; depth: drop it on a
    layer with an Aim, five settings, the rest folded). One effect: a ball of
    light flies from a target to the layer's Aim, the fixed lights and steps
    answer as it passes, the moving lights hold on it, it bursts where it
    lands. **Built 12-31** (the owner: "lets build the rest"), PR #230,
    kept out of 0.7 unless the owner asks for it there. Design:
    [THROW.md](../design/THROW.md). *Carried Light* and *Passing Light*
    follow it.
14. **A follow spot that leaves a trail** (owner, 2026-12-27: "Paint that
    follows followspot can be a setting on followspot"; ROI: a dancer paints
    the steps with color, from the point the follow spot already moves; depth:
    one setting beside Floor Lights). **Leaves a Trail**: Off, Fades, Stays
    (until the cue changes), in the layer's color. Catch's *A Person* with a
    long Trail already does the fading one. Takes the place of the bigger
    *Paint* (any color anywhere on the floor, solved over the rig).
15. **Live inputs: one way in for data from other apps** (owner, 2026-12-27:
    "we really should consider a consistent method to import data from other
    things like that .. not sure it should integrate directly"; to design
    before anything is built; ROI: a mixer, a tracker, a camera or a sensor
    can drive a look without the app knowing any of them; depth: Advanced).
    Named values in Connections (a level, an on/off, a color, a place on the
    stage), each with what it is now, when it was last heard and what happens
    when it goes quiet, sent over OSC. An effect or a target uses one by
    name. Never a hazard. Builds on the effect input slots
    (`QLCPalette::effectInputBindings()`, by channel number today) and takes
    in the joystick, midi and audio data channels and FLOOR_FOLLOW.md's
    `TargetFeed`. First user: *Voices* (whoever sings is lit, from the mixer
    app's levels).
    Not scheduled, from the same six ideas: *Voices*, *Rewind*, *Shadow*,
    then *Bounce*.

Ruled out by the owner, 2026-12-24: **Unreal Engine**, built in or as a
companion. The Rig Overview is good enough for what the app is for.

### Later (after 0.8, not scheduled)

- **A place to share effects** (owner, 2027-01-01: operators build and share
  effects; "a repository where people can upload and download .. and lookup",
  not needed right away). ROI: every show can start from what others made.
  0.7 made the effect file ready for it (`EffectFile`, the script API's
  versions, `promise.txt`: docs/dev/EFFECTSCRIPT_API.md "API versions").
  Left for its design:
  - An identity, author, licence and edition for each effect, given out when
    it is shared; My Effects then holds two of one name.
  - In the file too: the effect's own colors, Persist, and what it does when
    the next cue comes early.
  - Who checks what is uploaded, accounts, and students' privacy.
  - More of what the newest effects do in the app, opened up to scripts
    people write themselves.
- **To consider: a run-only lock for a fixed show** (owner, 2026-12-25: "that
  should all go in future state for consideration"). A prebuilt show handed
  to operators at a stock facility, a ship or a theme park, that they run and
  cannot edit. Not tied to a release, and the use case isn't settled. It
  would be for running only, unlike today's **Going back to Design asks for
  the PIN**, which is off unless ticked. Open questions:
  - What stays allowed while locked (GO, Back, STOP ALL and the masters;
    trims, parking a dead light, re-patching a swapped fixture?).
  - How support unlocks it remotely, and what happens when the network is out.
  - Whether anybody needs it.
- **Scrub a cue: scroll through its time, forward and back** (owner,
  2026-12-23: a future feature; the next step after Replay, PR #135).
  Stop anywhere in a cue and see its fades, delays and effects at that
  moment, then roll on or back. ROI: check one moment of a long fade or a
  wave without replaying the whole cue each time. Depth: extra, never
  needed to build or run a cue. Design only, greyed in Operate like Replay.
  - **Two ways in, he may mean either:** the X-Touch jog wheel, and a mouse
    wheel or trackpad scroll. Ask him which comes first. The jog already
    picks the next or previous cue in the Show Tree, so scrubbing needs a
    mode or a held key there (check his own key map first). A scroll needs
    a place of its own, such as a time bar on the cue page, so scrolling
    the page never moves the lights.
  - **The hard part:** Replay only restarts. Going backwards needs the look
    at any given time: the levels the cue started from, each fade worked
    out at time t, and each effect's state at time t. Effects run forward
    from their own clock, and one that builds on its last step or on chance
    can't simply be asked for an earlier moment. To scope first: which
    effects can be worked out from the time alone, and whether the rest are
    re-run from the cue's start or kept as snapshots.
  - **Machinery and hazards never move from scrubbing**, in either
    direction, and lists don't step: the same holds as Replay, with a test
    for each.
- **Channels held from the Virtual Console, second only to the Simple Desk**
  (owner, 2026-12-23): channels mapped to pages on a board through the
  Virtual Console, held over cues, effects, previews and Park, and under the
  Simple Desk. The place is kept in the order (`Universe::FaderPriority`,
  between Park and Desk). Today's sliders keep mixing with cues as they do;
  what a "held" control is, and how it lets go, is to be agreed first.
- **Hazards marked by channel and range** (owner, 2026-12-23): a definition
  says which values of which channel are safe, arm or fire; a laser of class
  3R and up is dangerous at any intensity, so every channel that can make it
  emit is held at its safe value. Until then the app holds 0 on every
  channel, which a few lasers' manuals do not promise is dark.
- **Check a hazard by hand on a real unit** (0.7, built 2026-12-23: Simple
  Desk faders in Rehearsal, and Lock Out Hazards): one flame or CO₂ with the
  gas shut off and one laser in its case. The rules and what stops it are in
  [SIMPLE_DESK_FIRE.md](../design/SIMPLE_DESK_FIRE.md).

- **The command line, further** (from the owner's ask of 2026-12-27, "tab
  complete will need to be fairly intelligent and useful for cli to really
  become awesome"; what is built is in 0.7 above). Each wants an ROI line
  first:
  - **See it before Enter.** The palette marked in Tab's list shown on the
    layer as you step (Design only, like Replay), and what was there back on
    Esc. The most useful of these; to settle first: what it does on a cue
    that is on stage.
  - **The rest of the word in grey** in the line itself as you type, taken
    with **→**. Tab's list already has it one key away, so only if typing
    without looking up proves slow.
  - **An order that learns.** Today's comes from the show (the cue's layers,
    recent palettes, the list's own). It could also count what is typed most
    in this show, and offer the line typed after this one last time.
  - **The jog wheel through the list,** SELECT to take one, for a hand
    already on the board.
- **Typing and the mouse: what has no typed line yet** (the pass over every
  Show Tree menu action and page setting, 2026-12-27; the rest is built, see
  UX-92 in 0.7 above). Each wants an ROI line first:
  - **Worth a line later:** deleting a whole cue list or production, a
    layer's place in its cue, muting or soloing a layer in the preview,
    where a song starts on timecode and which of its cues move with it,
    which universe a production's timecode comes from, saving the stage
    targets as a blocking, *Light on the Cyc: Not Meant* on a cue.
  - **Set up once, by eye:** Capture into Palettes, Convert to…, the calling
    script, the Cue Sheet, a control learned from a board. The dialog shows
    what the choice does; a line would hide it.
  - **Tidying the Library:** pins, folders of functions, old sets.
  - **On purpose, never typed:** GO, Back and STOP (a slip while typing must
    not play a cue), Focus This Cue and Rehearse (they move real lights with
    hands on), and a spotter's or a hazard's settings (read in full before
    they are changed).

- **Print labels from a phone** (owner, 2026-12-22: "could be useful down
  the line, we can consider it"). A portable P-touch CUBE Plus (PT-P710BT)
  beside the rig, a fixture's or a board's label printed from the phone. The
  Mac prints to it itself since 0.7 (`ui/src/ptouchprinter.*`), so the phone
  page could ask the Mac to print; printing from the phone's own Bluetooth
  needs an app of ours (and on an iPhone Brother's approval of it).
- **Handouts for the house crew, with a power report** (owner,
  2026-12-23): paper made from the show for the people at the house boards.
  Lighting gets the songs, their sections and each one's base colors, to
  enhance; sound gets the songs and solos; the house stage manager gets the
  riser layout and the outlets each rack and tower needs. Then a power
  report: the load per rack and tower, starting from the wattage in the
  fixture definitions, naming every fixture that has none instead of
  guessing it. Start from the Cue Sheet and the power distribution; the
  show has nowhere to say who sings a solo or how many outlets a rack
  needs. For the February show these are made outside the app. Wants an
  ROI line first.
- **Performer tracking with UWB tags** (owner, 2026-12-18: on the roadmap,
  looked at after this year's comp season). Worn UWB tags with fixed
  anchors, the way BlackTrax and zactrack do it: about 10 cm and a few ms,
  one tag per named performer, as one more source for floor follow phase 3's
  TargetFeed (beside a simple camera). Wi-Fi sensing was looked at and
  ruled out: about 0.5 to 1 m at best for one person in a trained room,
  hundreds of ms behind, no idea who is who, and it falls apart with a
  cast, a full house's phones, 2.4 GHz wireless DMX and moving scenery.
  Start with a hobby UWB kit on the bench; wants an ROI line first.
- **A safety spotter for motion** (owner, 2026-12-23): when big moving heads
  stand on the floor near people, their movement can need a spotter, the way
  a hazard does today: the same people, phones, KILL and record, with the
  "Must hold" option planned for hazards. Proposed, not decided: letting go
  stops the head where it is. It must not send pan and tilt to 0, which is
  itself a move. To scope first: which units and which moves need it (a
  Move in Black included), what the light does while the head is stopped,
  and how the head rejoins its cue without a sudden swing. Wants an ROI
  line first.
- **Ask hazers and foggers over RDM if they're there and ready** (owner,
  2026-12-23), without firing them. The first step uses what 0.7 has: the
  fixture's stored RDM UID, and does it answer. "Ready" (warm, fluid,
  faults) needs the status and sensor messages: `rdmprotocol.h` has their
  ids, nothing reads the values, and each maker decides what to report. It
  only works through an output that carries RDM both ways: nothing behind a
  transmit-only node such as the CR041R can answer, so the check says it
  can't tell, never Ready. Hazers already follow the hazard rules as
  Running hazards; low ground fog and other machines should fit them too.
  To scope first: which machines the rig has and what they answer. Wants an
  ROI line first.

Everything else below: the leftovers of shipped features, the work that
needs the real rig, the asked-for backlog and the ideas. Nothing there is
promised to a release; pick from it into a release line with an ROI line.
STRATEGY.md's "not built" list still holds (no Ableton Link, NDI, audio
engine, OSCQuery, multi-user editing, QLC+ 5 parity, relative layers).

---

# 0.6.x: production

## Watch: WledConfigCheck_Test::aFixtureAtAnOldAddressFollowsItsDeviceByMac

Counted 2 HTTP posts instead of 1 once on dink under load (feat/046-candle-safety's
run, 2026-11-14), passed on rerun. Network-timing test against FakeWled: if it
fails again, make it wait on the first post's reply instead of counting.

## His PL-4003 definition: Layout Width 64 for 40 heads

His user definition of "PL-4003 1 Bar" says Layout Width="64" but has 40
heads, so effects and the rig view spread its pixels over the first 62 % of
the bar. Fix in his file (Width="40"); ask before touching it.

## Show-safety read of 0.6.0: not fixed (2026-12-19, low odds)

The read of the DMX output path, playback and GO found no show-stopper; the
held-GO repeat and the off-thread ALL OFF were fixed (main 4e4e1c807). Left:
- emergencyStop's holdStageMachinery runs `OutputLayer::set` on a plugin
  thread for an OSC/MSC ALL OFF (only with machinery fixtures).
- `GenericFader::m_gate` is a plain pointer across threads (hazard layers
  only).
- Web access narrows to the show network when the show has spotters or crew
  calls.
- Companion resends a wrong PIN on reconnect, and five tries lock PIN entry
  for 30 s: check Companion's PIN matches the show's.
- LookEditor's constructor reads `m_pageColor` and its neighbours before
  they are set, in fitPageWidth (lookeditor.h lacks `= -1`).

## Record as a Cue: follow-ups (after main ad8bc3192, 2026-12-19)

- In Design, with a cue previewed over a running list, recording can darken
  a docked scene.
- The hint should say that clicking the new cue in Design previews it.
- A test of the DMX through a GO of the recorded cue.
- Not yet benched on hardware: on dink's list with the next build.

## Platforms and soak findings — open (2026-10-16)

- **Windows: engine ticks slow on heavy shows** — on the scaled soak show
  (94 universes, 2560 pixel fixtures) the tick can't keep its rate on
  Windows. `fix/win-tick-perf` (merged): the universe threads' per-tick
  qDebug formatting held their fader locks (68 ms mean tick, 660% CPU on the
  VM), and MinGW's std::recursive_mutex leaked a kernel Event per fader
  (~5000 handles/s). GenericFader uses QRecursiveMutex on Windows now: STRESS
  show on the VM at 8.1 ms / 0.2% over / 287% CPU, handles flat at ~1600
  (Linux on ender: 2.3 ms / ~165%). What's left is ordinary engine work
  (Scene::processValue, GenericFader::write). Still in CHANGELOG known issues
  until a heavy show is soaked on Windows.
- **The STRESS show is too heavy for the Windows 10 VM** — soak the VM
  with a lighter show; heavy-show Windows numbers want real hardware.
- **macOS: the on-screen app's memory grows** — about 50 MB/h in the
  first soak's real-show phase (RSS 201 → 1116 MB, no crash, ticks fine);
  neither the engine nor the App driven offscreen reproduces it. The
  second soak runs with `--heap-track` (hourly `heap -s` / `vmmap
  --summary`): diff two snapshots for what grew. **2026-11-06 (0.4.1):**
  an hour of `stresstest/studiosoak/` -- DanceHysteria-0.6 with the
  Lighting Studio in front, the Rig Overview open and looks cycling,
  offscreen, `MallocStackLogging=1`, snapshots every 10 min -- does not
  grow: footprint 286 MB at 1 min, 273-311 MB after, 302 MB at 60 min (it
  moves with the looks playing; ~65 MB of it is the stack logging), `leaks`
  0 at all six snapshots, the heap 187.0 MB at 12 min and 190.4 MB at
  52 min (the faders' FadeChannel hashes for the looks then running,
  harfbuzz font tables, the Rig Overview's throw cache: all bounded). So what grows is
  what offscreen does not draw: the Cocoa backing store / CoreAnimation
  path. Left: kronk's `--heap-track` snapshots (not on ender) or a
  `vmmap --summary` diff of the real app on kronk's screen.
- **WLED config check: log noise** — reported from the soak logs (where
  it logs from is not yet pinned down); find what logs it and how often,
  and quiet it.
- **Windows CI test step: fails the job (2026-10-26)** — the earlier
  "all 142 test binaries pass" (`fix/win-tests-and-nits`, run 38938082831)
  went stale: by 2026-10-24, 16 of 190 programs failed there unnoticed
  because the step was informational (TEST_MATRIX W1–W3: braced lists of
  `&Doc::signal`, unexported `Fixture`/`FixtureGroup`/UI classes, plugin
  signals by member pointer). Fixed (`fix/windows-rc4`); the step now fails
  the job, a program that can't run on the runner goes in its `SKIP` list
  with a reason, and `dllsignals_test` catches the pattern on every platform.
- **Windows leftovers** — not code-signed (SmartScreen warns); ~95 MB
  installer, mostly ffmpeg codec DLLs from Qt Multimedia (trim if it
  matters); `QLCIOPlugin`'s moc lives in each plugin DLL as well as the
  engine, so outside a plugin its signals are connected by name
  (`dllsignals_test` enforces it); no `-Werror` on MinGW, by design. Still to confirm on the VM:
  the main window's outer edges resizing, audio, DMX USB/D2XX, the file
  associations, and opening a .qlcc whose definitions the VM lacks.

---

# 0.7: next

## Floor follow (his ask 2026-12-13, 0.7; docs/design/FLOOR_FOLLOW.md)

- ~~Phase 2: a target bound to a fixture (an uplight as a focus point), the
  focus observation record (in the show)~~ built; ~~a fit of a head's
  offsets from two or more observations, listed in the focus report~~
  built (FocusFit, "Measured points", the plot's Take Fitted Offsets; on
  next 076e2c89f). Left: fitting a head's place and facing (only offsets
  are fitted); a UI test of Take Fitted Offsets.
- Phase 3: TargetFeed into FollowSpotMover (a tracker's positions, the
  stick a trim), driven by a test; a simple-camera reader later.
- EffectFit's "Runs on N of M" does not count floor lights (it cannot know
  where a fixture stands): a followspot look with step bars in it reads
  "Runs on 2 of 6". Teach it the floor, or say why.

## OLA nodes: check now, more later (0cradu, 2026-12-15; on next since train/next-i3)

Built: the read-only check (`OlaNodeCheck`, ui/src/olanodecheck.*): every
unicast Art-Net / sACN target that answers olad's web API on :9090 has its
patch read and compared (an input listening for exactly what is sent, an
output behind it); footer `ola.config` with Open OLA Page, the leg's ⚠ in
Connections, live status in the connection settings. Help: connections.md
"OLA nodes". Tested against a real olad 0.10.9's answers.

ROI: reach = any show with a Pi/OLA node (the owner's rig has one on the show VLAN);
cost ~1 day; it turns "why is that universe dark" into one footer line.

Leftovers, not built (each its own yes):
- **Bench on the real node** (the Pi's OLA, 172.18.2.218): open a show sending
  it Art-Net, see the right line; unpatch its output on the OLA page, see the
  footer within 30 s.
- **Fix on Node** (this and Discovery are 0.8): write the missing input/output patch with olad's
  `/new_universe` / `/modify_universe` POSTs after a confirmation, as WLED's
  Fix on Device (~1-2 days). Art-Net net/subnet live in OLA's plugin config
  files, not the web API, so only the universe's low nibble can be matched.
- **Discovery**: olad registers its web page over DNS-SD; WledDiscovery's
  mDNS browse could list OLA nodes, which would also cover multicast sACN
  (no address in the patch today) (~1 day).
- olad on another web port (`-p`): one setting, if anyone asks.

## RDM: find and set up fixtures (his ask 2026-12-16, 0.7; docs/design/RDM_DISCOVERY.md)

- ~~Phase 1 (find, read, set) and phase 2's core (RdmUid on a fixture, In
  the Show, send the show's address)~~ built on claude/project-thread-e2858j
  (PR #12): Art-Net per-port RDM (`QLCIOPlugin::sendRDMToPort`), AtcFlush,
  multi-block TOD, `RdmSession`, `RdmDevicesDialog` from Connections. On
  next since train/next-i3 (2026-12-19). Left: a bench, OLA's dummy RDM devices on the Pi
  (patch its dummy RDM port to an Art-Net universe), then the USB Pro
  (on order 2026-12-16) on a real RDM fixture.
- Left: Connections' node row saying **RDM · N devices** once searched; the
  Patch dialog's **From RDM…** (create fixtures from what was found);
  **Move Fixture to the Device's Address** (only the device side is
  offered); ACK_OVERFLOW answers re-asked and joined (none of phase 1's PIDs
  overflow); the old upstream RDM Manager (`ui/src/rdmmanager.*`, never
  reachable) can go once the raw-PID panel is an Advanced disclosure here.
- Phase 3: sensors, lamp/device hours, pan/tilt invert, RDMnet/LLRP for
  sACN-world gateways (needs a device to bench).
- The research notes from 2026-08 to 2026-10 (the CR041R node's missing
  RDM bit, OLA as a zero-hardware target, the reconcile cases, why a
  fixture keeps its UID) moved to DONE.md, "Moved from TODO.md
  (2026-12-20)".

## X-Touch on 0.7: what is left (68t0cz, on next since train/next-j)

Built: Show Tree and Build modes, tracked values (ENTER = own layer in this
cue for the touched attribute, SHIFT+ENTER = update the source cue), strip
state colours and lower-line markers, the ▼ drill (lights, then colour,
then effect: the order was Claude's pick, not yet confirmed by the owner),
USER = Speed mode, a game pad aiming inside a layer, label strips. Plans:
docs/design/SURFACE_STATE_COLOURS.md and the spare-keys plan
(https://claude.ai/artifact/BTEjb4eVqiYekpLaAw7Bet). Left:
- Spare keys step 3 (AUX = Colour, BUSES = Beam) and step 4 (OUTPUTS =
  Effect, the jog picks the effect); Pages loses AUX (decided 12-13).
- Aiming from the V-Pots (with acceleration) when no pad is there, and the
  one-time `Tips::gamepadAims()` tip.
- The drill for pan/tilt and the other attributes, and for a group's
  members (proposed: a group is one fader, SEL splits it).
- The same strip states on the APC64 (pad colours) and the iCON P1-M's
  display add-on (text works as MCU; its colour bar is iCON's own message,
  capture it from a DAW first). Port the X-Touch features to the iCON when
  the add-on arrives (owner, 12-18).
- The bench steps in `/mnt/project-files/xtouch-07/bench-steps.md` (0.7
  checks on evoms only).

## Hold updates for a show: follow-ups (PR #36, on next since train/next-l)

Built as a per-computer setting (Settings ▸ General ▸ Software Update,
both days included; that reading is not yet confirmed by the owner). Not
covered: fixture Definition Updates and the online fixture library during
the hold; a per-show date in place of a per-computer one; a Show Status
line.

## Upstream QLC+ intake for 0.7 (reviewed to master 1bd1e92c1, 2026-12-18)

PR #40 (Art-Net socket, main) and PR #42 (the rest, next) carry the picks;
the log is docs/dev/UPSTREAM.md on the PR #42 branch. Left as their own
intakes: translations (not over the qlcconsole_*.ts renames), KissFFT
(29929e87 + f2267a60, changes the audio bands), fixtures through
sync-fixtures at release, and the features (passthrough modes, rescan).

## Workspace levels: after L1 (board Q249, Q340–Q344)

L1 to L4 are built (L3 and L4, with Advanced's engine settings, on next
since train/next-a). L1 (docs/design/WORKSPACE_LEVELS.md §6: the model, the registry
`ui/src/levelregistry.cpp`, View ▸ Workspace's levels, the footer chip,
Teaching's reset and PIN unlock, Classic's rule, the menus and tabs, the
script editor at Advanced, Clear Hold at End and Shift-Click a Tab moved).
Still to do:
- ~~**L2, the course path**~~ built on feat/053-levels-l2: the Show Tree,
  Fixtures and Lighting Studio rows (Run has none: its items are all
  Student's), command-line and shortcut answers, the lesson-level course test,
  the §5 course text, start files re-saved at their levels, the focus report's
  Teaching line, `menuwords_test::noStudentTextSendsYouToAHiddenPlace`. Left
  for L3: the Show Tree's layer-page raw channel values, the production
  switcher, the head-layout grid editor's own Grey, Output rules in the
  shared rig menu, a click on a greyed control opening the notice.
- ~~**L3, the rest**~~ built on claude/project-thread-7giuaa (for the
  `next` line, 0.7): Connections read-only at Student (pane, undo, Test,
  Universes page under a banner, no rename in place, read-only right-click),
  show control & sync and web access, the hub's Set Up…, the VC's design
  actions and Settings, group making and the head-layout grid, Output
  Rules… in the shared rig menu, Settings ▸ Advanced / Performance / AI
  Assist as greyed pages with a Switch banner (`ShowLevel::bindPage()`),
  Scripts and Effects up to Advanced, the footer's and Show Review's fixes
  to a hidden place (`ShowStatus::setActionLevel()`), and a click on a
  greyed menu item or toolbar button opening the notice. Decided while
  building (WORKSPACE_LEVELS.md §6, "L3 as built"): Assign to Control…
  stays at Student (lesson 2.6 uses it), the production switcher stays
  (+ Production is Student's), the layer page has no typed raw value left
  to grey, Simple Desk was the L1 tab row. Open: the pad test is in
  Control ▸ Control Surfaces…, folded at Student since L1, so a student
  cannot test a pad (the table wanted it shown).
- CS10 (retiring New Programmer Frame from Input Profile…) is done with the
  L1 cleanups: the counted-item-by-item total now holds.

## Pad Run, MSC and MTC in on Windows (board Q257) -- built for 0.7, bench left

Built on `claude/project-thread-madrlk` for the `next` line: the Win32 MIDI
input takes SysEx (MIM_LONGDATA buffers: MSC, MTC full frames), Xbox pads
through XInput (triggers apart: the emergency stop could not be made with
winmm), DualShock 4 / DualSense through winmm into the layout, a pad's
arrival seen (WM_DEVICECHANGE), and `PadRun::padRunSupported()` true on
Windows. **Left: the Windows bench** in docs/dev/WINDOWS_CLASSROOM.md (Win11,
a real Xbox and PlayStation pad, QLab MSC GO and MTC) before it rides a beta.

## Control surfaces (asked 2026-11-17; CS1–CS3 shipped, the rest is a 0.7 candidate)

Branson: control surfaces hadn't had attention (2026-11-17); CS1 to CS3
shipped in 0.5.x, the X-Touch work went to 0.7 (its own section above).
The MIDI/OSC surface work (PMJ overlay, APC40 mk2,
X-Touch Mini encoder banks, Control Map, Stream Deck / Companion) was
designed for the Build era, before the Show Tree, Run, the One GO path,
the double-GO guard and the e-stop rules. An audit and ranked plan is being
written (docs/design, 2026-11-17); slices follow from it, each with a
per-device hands-on checklist.

**Scoped assignments** (Branson, 2026-11-17): a control can be assigned to
a setting tied to a **layer, a cue, a song, a show**, etc. -- the mapping
belongs to a scope and is live when that scope is (falling back to the
wider one). The audit covers the model: where it is stored, how scopes
resolve, LED feedback, fader pickup when the scope changes; GO and the
e-stop can never be mapped away.

**Where the slices stand** (2026-11-22,
[SCOPED_CONTROLS_2026-11-22.md](../design/SCOPED_CONTROLS_2026-11-22.md):
the scoped model as it will be built, plus an ROI line per remaining
slice). The audit's **CS1 safety floor and CS2 help shipped in 0.5.1**, so
**Q269 and Q270 need nothing more in software** -- only a bench pass, which
no surface has had since the Build era. **CS3, the run lamp from the one
status source, is built** for 0.5.3 (dark / dim / bright / two blinks / the
stop lit, each read from the place that owns it). Next by the audit's
ranking: **CS9** (one Win10 bench run) and **CS10** (retire the VC
Programmer Frame wizard) on the next bench day, then **CS4** (who hears this
control), **CS5 + CS8** together on the PMJ (Q271), then **CS6** faders and
**CS7** scoped buttons (Q272) -- CS7 wants CS3's lamp words and CS4's clash
warning under it.

## Controller looks per pad type: Steam Deck first (planned 2026-11-17; a 0.7 candidate)

Today the pad picture (`FocusControlMap`) has two looks: Xbox (also every
unknown pad) and PlayStation (DualShock 4 / DualSense: names, symbols,
touchpad, light bar). Asked: a look per controller type.

- **Steam Deck** (first): draw its two trackpads and four back grips
  (L4/R4/L5/R5), picked automatically. Plan the layout **at his Steam Deck
  hardware test** (next time he has time; the Deck is the one pad not yet
  tried, a 0.5.0 known issue): read what the HID plugin reports for each
  control on the real Deck first, then lay it out.
- DualSense Edge back paddles and Fn buttons (smaller).
- Nintendo layout (Switch Pro: A/B and X/Y swapped against Xbox) so labels
  never point at the wrong button; he owns none, risk is students' pads.

ROI: findability for students on the pad they hold; no engine change.

## Cue lists on the timeline, the timeline on timecode (design, 2026-11-04) — Q216–Q221 answered 2026-11-05 (all as recommended); P0, P1, P2 built (P1/P2 on feat/053-timeline-cuelists, 2026-12-06); P3–P4 not started

Design: [docs/design/TIMELINE_SHOWTREE.md](../design/TIMELINE_SHOWTREE.md).
The cue times in the Show Tree are the one truth. A cue list on a Shows track
becomes a cue-list clip that draws and edits those times; the timeline's
playhead is a clock the Show Tree chases (GO by position).
- **P0** (ROI 30): a timeline edit to a cue list's generated chaser is refused,
  with the reason; stale shows.md lines fixed. **In progress** (tlguard).
- **Asked 2026-11-17:** the Show Tree is missing from the timeline: its
  cue lists should be in the timeline's side panel ("Functions — drag onto
  a track", today functions only) and dragged onto a track as a tied-in
  cue-list clip (P1).
- **Two uses (2026-11-17, design 2.4a):** (1) run to the song, or mute the
  song track and follow Logic's timecode; (2) **cue practice**: the laid-out
  show plays with the song and shows a student when to call each cue,
  they press GO, each GO marked early/late -- practice at home. Build (2)
  after P1+P2 (it reads the clip and the timeline clock).
  Then **the cue lane** (design 2.4b): cues travel to a hit line, timing
  windows score points and streaks; catch double taps (the Q233 guard),
  stray GOs, skipped and held cues; three difficulty levels; an original
  look from the show's own data (rhythm games as genre reference only).
- **P1** (ROI 4): cue-list clip. **Built 2026-12-06** (feat/053-timeline-cuelists):
  the Shows side list's Show Tree group (productions, cue lists; a list drags
  as its chaser); a list dropped on a track is a `CueTimes` ShowFunction drawn
  by `CueListItem` (ui/src/showmanager/cuelistitem.*) from `CueListClip::layout`
  (engine/src/cuelistclip.*): section bands, cue ticks, anchor diamonds,
  dashed ticks for counted times, grey skipped, a GO-only count. Tick drag =
  setCueTimecode, band edge = setSectionStart (⇧ later follow), clip drag =
  rippleTimecode from the top; each a tree step, undone from the Shows tab in
  order with its snapshots (stamps). One clip per list per Show; Duplicate
  leaves it out; the ShowRunner never starts a clip's chaser. Tests
  CueListClip_Test (ui/test/cuelistclip).
  - [ ] Context menu (Space cues over the clip, Record GOs, Stretch section…,
    Insert/remove time here, Anchor/Un-anchor, Open in Show Tree): not built,
    the menu stays as it was; stretch is in the Show Tree.
  - [ ] Conflict rule 3 (a clip move that would overlap another item is
    refused, naming it): not built; the timeline's DAW push applies (a pushed
    clip moves its list, one undo step).
  - [ ] "Convert to cue-list clip" on an old chaser block: not built (P0's
    lock still guards it; drop the list again from the Show Tree group).
  - [ ] The Show Tree dock's own timeline editor (ShowTimelineEditor) still
    makes a chaser block from a list.
  - [ ] Snap (⌘G) for ticks and band edges; a drag shows the time on the tick.
  - [ ] The Q233 guard window shrinking to the gap between laid-out cues
    (design 2.4c).
- **P2** (ROI 5.3): the timeline's clock as a TimecodeCues source. **Built**:
  the timeline hand-off (acd4f00e7) made the playhead a TimecodeCues of its
  own; 2026-12-06 a dropped list follows it, and a list clipped on a Show
  follows only that Show's playhead (`CueListClip::listensTo`). A song file
  runs its cue lists; Learn takes the playhead.
  - [ ] A list on the **incoming** timecode clipped on a Show is drawn at
    time − offset but is not fed the timeline's clock (+ offset) when no
    outside timecode runs: needs the offset mapping in the engine (P4).
  - [ ] hotpath_test case with 3 clipped lists (rebuild is per tree change,
    not per tick, so no per-tick cost was added).
- **P3** (ROI 6): markers bound to sections by name; "Sections from markers";
  "Cue list here…" replaces "Link cue list…" (menu count flat).
- **P4** (ROI 8): a "Timeline 0 =" field and a timecode ruler. The offset
  mapping moves into the engine; the hour snap is announced and can be undone.
- Not built: MTC out (LATER, ROI 1.6). LTC out (NO: needs an audio engine).
- About 11.5 days in all.

## Decided 2026-11-18 (board Q263–Q273, all the recommended answers; Q265 not built yet)

Workflow (docs/design/WORKFLOW_EVAL_2026-11-17.md):
- **Q263** a cue layer's effect is designed in the docked Workbench pane
  (Build's designer, on that layer's fixtures, In Context / Solo, Keep on
  This Layer / Save in This Show, ↩); the modal Design Effect… window goes.
- **Q264** in the qlcconsole view, Library + Palette ▸ Effect and Edit
  Effect open that designer; the Look Editor keeps every other palette
  type (changes Q228; course lesson 2.4 steps 5–7 rewritten).
- **Q265** a Build scene dropped on a cue lands as layers (groups and looks
  copied, palettes shared), ⌥ keeps it ▣; ▣ blocks get Make It Layers….
- **Q266** keep "Show Tree"; add "cue lists, cues and hits" to its tooltip,
  Window entry and help title.
- **Q267** Build stays out of the qlcconsole view's default tabs.

Surfaces (docs/design/CONTROL_SURFACES_AUDIT_2026-11-17.md):
- **Q268** the safety floor (CS1, ~2 days) is the first 0.5.x item.
- **Q269** a dedicated GO on a desk surface needs no arm; hits and
  functions from a surface fire only in Operate at a live place.
- **Q270** a surface e-stop: one learned button (a second press confirms
  at learn time), ALL OFF through the one path, never held; Companion's key
  needs a 1 s hold; never a fader or encoder.
- **Q271** the PMJ overlay retires onto Control Map defaults + an
  encoder-bank preset (APC40 and X-Touch the same).
- **Q272** scoped controls: places, narrowest live wins, following the
  show by itself (first slice: buttons).
- **Q273** bench surfaces he has: PMJ, APC40 (mk1 and mk3, as written),
  X-Touch MIDI, Stream Deck, Launchpad, APC mini, APC64.

---

# Later: leftovers, the rig, backlog and ideas

## Two legs of one universe on two lines of one plugin: one live target

Undo and save now keep each leg's own target (fix/051-patch-legs:
`OutputPatch::lineParameters()` reads the leg's cache when the plugin's one
store belongs to the other line). What is *sent* is unchanged: QLCIOPlugin
still keeps one output line and one parameter map per universe
(`PluginUniverseDescriptor`), so the second leg has no live target of its own
inside the plugin. The full fix is a per-(universe, line) store in the
plugin interface. Pre-existing (stock).

## Effect host cost over many pixels (perf/053-effect-host, 2026-11-22) -- cut, leftovers

What it was: over the show's 96 step bars (6,144 pixel heads) the host's own
work for one effect frame cost 14.2 ms a tick when the effect drew nothing
and 21.9 ms with every head lit (val, Intel, Release). Branson, 2026-11-17:
adding the uplights to Fire Spread made the rig visualisation "very chunky
slow", worst while the front spreads.

Cut to 3.6 / 9.1 ms by taking the per-head work out of the tick: the cells and the type filter are kept until the fixtures
or their modes change, each member's aim objects are made once and changed
in place (so no cell is named again), the look's base values are worked out
only when something reads one (a colour effect never does), each head's
channels come off its mode once, an answer's keys go into their places
instead of being searched for thirty times a head, and the cells' array is
copied inside the engine instead of named place by place.
On dink (M-series, Release) the same two cases went 3.68 / 5.30 -> 0.68 /
1.83 ms, and a whole Fire Spread tick over the rig 5.88 -> 3.64 ms.
Guarded by **SpreadEffects_Test::theHostTickCostOverTheStepBars**, which
reports every piece and holds two SHARES -- the cells and the look's base
under a tenth of the tick, the arguments under half the answers -- plus a
per-row budget. The shares are what fail on the old code: an absolute
budget set from Intel numbers passes it on an M-series Mac (found by
gating the pre-change engine on dink, 2026-11-22).

Left open:

- **The look's base values still cost about 3.3 ms when an effect reads
  one** (a dimmer or level intent, or a look that points a head), and the
  show's rig has such heads. Caching them safely needs the argument
  snapshot of
  [EFFECT_TICK_THREADING.md](../design/EFFECT_TICK_THREADING.md#the-smallest-safe-first-slice):
  `QLCPalette` has no "a value changed" signal to invalidate on.
- **Reading the answers is the floor that is left** (7.3 ms with every head
  lit): one `QJSValueIterator` and one JS object a head. A flat
  protocol -- the script's answers written into a typed array the host reads
  as one block -- would remove it, and is a real API change.
- ~~**One fixture group of 6,144 heads still lays its cells out every tick**~~ (kept for a second, as the multi-group grid, on fix/060-group-cells-kept):
  the kept list covers the loose-fixture path and (for a second) the
  multi-group stage grid, not a single big laid-out group.
- Never measured on **kronk** (the Intel show laptop) with the real show:
  val stands in for it.
- The tick is still on the GUI thread, on purpose:
  [EFFECT_TICK_THREADING.md](../design/EFFECT_TICK_THREADING.md).

## Candidate: Run / Tools switch as a cue step (Q251, not to build now)

Run/Tools switch as a cue step (like the venue focus cue): owner's Q251 "as
a cue'd request or something". Since Q251 the pad no longer switches roles
(View + Menu held put a wired PlayStation clone into its Xbox mode and off
USB); the Run tab's Pad: button is the switch. A cue flagged "Tools here"
(as `setCuesFocusCall`) could put the pad into Tools when the list reaches
it and back to Run on the next GO, so a pre-show focus block needs no
laptop click.

ROI (first guess): reach = shows with a pre-show focus block run from a pad
(few now; his PMS show will); value = one laptop click saved per show, and
no reach for the laptop mid-pre-show; cost = small (FocusCallCue's pattern:
a cue flag, its arm/disarm on cueCurrent, the Run tab's line, tests, help);
risk = a role change by a GO the operator did not mean (needs the same
"said on every surface" as FOCUS). Rough ROI 2: after 0.5.0 unless he asks.

## Plot: fixture labels wrap mid-word (pre-existing, 0.4.6 follow-up)

The ux-reviewer saw fixture names on the plot wrap inside a word ("In the
b/ox", "Front s/trip") at every size; the platform labels had the same fault
and were fixed in 0.4.5 (one line each, size then name dropped as room
shrinks). Do the same for fixture labels.

## Laptop fit (fix/043-laptop-fit, 2026-11-10) -- built, leftovers

The first UX review's findings at 1024x640 (UX-34/36): scrolling Studio
editors and tall dialogs, menu arrows clear of their text, nothing cut.
Left from the code review:
- [ ] The edge-label test (`theStudioEditorsFitALaptop`) is brittle: a label
  with nowhere clear goes back home and the test fails for that fixed rig;
  labels don't avoid each other or the plane badge.
- [ ] "Shown outside the layout" looks one layout deep: a dialog child in a
  nested layout would be a false finding. Walk the layout tree.
- [ ] The off-screen dialog rule (1024x590 against `minimumSizeHint`) depends
  on fonts: a dialog near the limit on macOS can fail only on Linux (DejaVu
  is wider). Give it a margin or measure per platform.

## Follow spot size and framing (feat/043-followspot-size-framing, 2026-11-10) -- built, leftovers

D-pad Left/Right size a playing follow spot (Framing Size / Width on
Subject / beam angle), Framing from the person's height, Save Positions
keeps it (FollowSpotFraming, Scene::requestReaim(.., keepRunningFades)).
- [x] (fixed on fix/060-followspot-reaim-settle: re-aims while the beams move) ~~The re-aim after a size change runs 3 ticks (EffectInstance::
  syncFollowBeam): a zoom still moving after that (an effect depth
  fade-in, a fixture's own zoom smoothing, a slow tick) leaves the aim
  for an in-between beam until something else re-aims. Re-aim until the
  heads' beam angle stops changing instead (review round 3, finding 6).~~
- [ ] Not checked on a real rig: a follow spot framed on a person with
  real zoom heads (Branson's check).

## Loaded gobos by name (feat/043-loaded-gobos, 2026-11-08) -- built, leftovers

"I need to be able to configure some of the lights with a loaded gobo ..
like the moon in AT-2 3." Gobo Wheels… names a slot's loaded glass
(MonitorProperties::setGoboName, `Name=` on `<GoboSwap>`), opens on a
selection or a group of one kind (one rig undo), and a Gobo look of that
name finds it per unit (QLCPalette::resolveGobo → FixtureGlass). Names
route through FixtureGlass::slotName (Look Editor, channel console). FIX-19.
- [ ] Function Wizard's "Gobo macros" scenes still take the definition's
  slot names (one scene per slot across a type).
- [ ] A running scene keeps the slot it resolved at start; a name loaded
  while it plays takes effect on its next start.

## WLED pixels over Art-Net/sACN (feat/042-wled-pixels, 2026-11-07) -- built, leftovers

Pixels (Multi RGB/RGBW) mode: a head per LED, the count read from the
device, universes spanned as WLED lays them out, its own run of Art-Net
universes, Fix on Device for Multi RGB, the route finding, both-ways said.

- [ ] Not checked on the real WLED 16.0.1 (172.18.2.100): Branson's check.
- [x] DDP (WLED's own pixel protocol, UDP 4048) as its own connection,
  "Network (WLED pixels, DDP)": built 2026-12-16 for 0.7 (plugins/ddp, the
  DdpTransport; WledFixture::sendsDdp(), PatchPlanner::ddpPart()). Leftovers:
  - [x] Checked on the real WLED 16.0.1 (OfficeStaff, 172.18.2.100) by DDP
    2026-12-18: raw DDP and the app's Add Fixture / DDP output / Fix on
    Device, colours read back exact (headless harness on dink).
  - [x] The Patch dialog's planner gives a DDP pixel WLED its own run of
    universes from channel 1 and Apply aims them out as DDP (2026-12-23,
    PatchPlanner::ddpUniverses()).
  - [ ] DDP from a non-WLED pixel controller (ESPixelStick, Falcon): only a
    WLED model is offered; a generic pixel definition would need its own
    mode list.
- [ ] A pixel WLED in the inventory: the Patch dialog's planner places
  fixtures within one universe; patch it with Give It Its Own Universe.

## Free string (anchors) pixel path (feat/042-free-string, 2026-11-07) -- built, leftovers

A fairy string laid anywhere through anchors on the plot: Add Anchor and
clicks, drag, the anchor's menu (pin, reverse, insert, delete), Edit
Anchors…, Write Segments… with each span's own Reverse.

- [ ] Not verified on a real WLED string on the show VLAN (fake WLED only).
- [ ] Anchors are absolute stage points: moving or duplicating the fixture
  (the controller) leaves them where they are. Moving them with it, when
  wanted, is not built.
- [ ] Read Segments for a free string (pins from the device's segments).

## Free Spin: an effect for heads with free pan/tilt rotation (spin, 2026-11-06, 0.4.2) -- built, leftovers

Built on feat/042-free-rotate: FreeRotation (engine), free-spin.js, fitted
picker, Show Tree rows, picker preview, help + API docs.

- [ ] Rig view: draw the spin. The 2D/3D views read pan back from DMX
  (AimSolver::headDirection) and only repaint when DMX changes, so a constant
  spin value draws a still head; it needs a per-head turned angle integrated
  from FreeRotation::Spin::speedOf() at a nominal rpm, and a repaint timer
  while any head spins.
- [x] ~~Speed reads "60" in the Show Tree, not "60 %"; a param unit for
  percent would say it.~~ Fixed on fix/060-free-spin-percent (unit "%").
- [ ] RPM: no pan/tilt definition in the library gives rpm yet (gobo and
  prism ones do); the parser is there for those that will.

## Duplicate / Copy / Paste on lists, productions, reusable cues (Q215, dup-lists, 2026-11-04) -- built

ShowTreeController::pasteCueList / duplicateCueList / pasteProduction /
duplicateReusableCue (showtreeproductions.cpp); rows' menus + EditKeys in
ShowTreeView. Decided: a copied list shares the reusables its cues use (can
change); a list's Hits are not copied with it, a production's are; list /
production notes (not cue notes) stay with the original. Tests: showtree_test
duplicateAndPasteListProductionReusableCue, showtreeview_test
listsProductionsAndReusableCuesDuplicateCopyAndPaste. Typed since 2026-12-27:
`copy list "Act 1" to "Act 2"`, `copy production "Fall" to "Spring"`.

## The tree and the rig in step (rigsync, 2026-11-04) — built, leftovers

Branson on 90c9ef05d: "i disabled USTs tracking in a cue .. but the display
didn't change"; "a hit can't be soloed .. should have gone to nothing". Root
cause: in Design the preview played OVER a list running for real (any GO
in Design leaves one running), winning only the channels it set, so
anything an edit took away stayed lit from the run, and an empty hit or a
Solo showed the run. Now the run is held off stage (its cues' faders write
nothing, Universe::setFunctionsHeld; their effects draw nothing) while the
preview or a Solo has the stage (`ShowTreeController::runHeldOffStage()`),
back when the preview stops or on GO. Edits with nothing running already reached the rig in one
frame (measured on DanceHysteria-0.6). Tests: showtree_test
(anEditThatTakesLightAwayShowsOverARunningList,
anEmptyHitShowsItsCueAndSoloShowsOnlyIt,
anAutoFollowUnderThePreviewStaysOffStage), showtreeworkbench_test
(theEditIsAllThatShowsOverARunningList), effectinstance_test
(anEffectOfASceneHeldOffStageDrawsNothing). Leftovers:
- Release on a carried-in row (and its docked menu's "Release (Leaving
  This Cue)") still means "gone when this cue is left": the cue itself
  keeps the layer. If "disable tracking here" should take it out of THIS
  cue (grandMA-style release), that is the user's call (would be a new
  meaning for the grey row only).
- Operate stays blind by design (LIVE_BLIND.md): a cue live on stage
  changes on its next GO, not when edited.
- A generated scene a VC-fired hit shares with a cue of the running list
  is held off stage with it while a preview plays (rare: Design, a run,
  a preview and a hit at once).
- "Why is this on / not?" (whyon) doesn't yet name the hold: a light the
  run would light, dark under a Design preview, is not yet explained as
  "held off stage by the preview".

## Edit keys the same in every list (WF1-A, W1-27, W2-Q2; wfkeys, 2026-11-04) — built, leftovers

⌫ / F2 / ⌘C ⌘V / ⌘D / ⌘F / Esc in the Show Tree, Build (Palettes,
Effects, Scenes), Fixtures, Plot layers and the plot (ui/src/editkeys.*,
one table in docs/features/shortcuts.md#edit-keys-the-same-in-every-list).
⌘D is focus-scoped (a list with a selection). Leftovers:
- The Show Tree's Library has no ⌘D (palettes duplicate in Build).
- ⌘D in the Fixtures tab is not on ⌘Z (the copy is deleted with ⌫).
- (Q214 settled: Dump DMX moved to ⌥⌘D; Connections deletes a universe
  with ⌫ and never duplicates one.)

## Words and layout (wfwords, 2026-11-04) -- built

Buttons Title Case (menuwords_test reads code-given button texts; stock `.ui`
dialogs untouched), Show Review "Not a Problem" everywhere, Show Tree default
split 17:42:41 set at the first real width, footer chips drop by priority when
the window is narrow. Tests: menuwords, layoutsanity
(theShowTreeShowsCueNamesWithFreshSettings, theFooterChipsNeverOverlap).
Leftovers:
- Buttons whose text is set through a variable not named ...Btn/...Button/
  ...btn (e.g. `m_encLearn`) are not read by the check; a name outside the
  pattern is found by eye.

## Notes beside the Show Tree (Q212, notes, 2026-11-03) — built, leftovers

Notes pane under the cue page (follows the tree row or a Library palette),
dated entries with author, open/done, Snapshot the view (Rig Overview
camera + ~480 px JPEG + cue on stage) and Show me; ✎ marks on rows with the
newest note on hover; All notes… with filters, jump, Print and Export
(PDF / Markdown). Cue note = first entry; Needs work = an open note.
docs/features/show-tree.md#notes. Leftovers:
- (Checked 2026-12-16: Library palettes carry the ✎ mark; reusable
  layers and cues, group sets and sections take notes; the cue sheet and
  the web Run page list every entry.)
- Pictures are kept in memory for the session (undo can bring a snapshot
  back); only those a note uses are saved.

## Track ops: Bring Into This Cue / Start Here Instead (trackops, 2026-11-03) -- built

A grey (tracked) layer's right-click, in the tree and the Workbench: **Bring
Into This Cue** (own, same values, same output; later cues track from here)
and **Start Here Instead** (the layer's start moves to this cue; the cues
from the setter up to here lose it; confirm names them). Engine:
`ShowTreeController::bringIntoCue / startLayerHere` (+ `...Plan`),
`engine/src/showtreetrackops.cpp`, verified by re-resolving the edited list.
Decided: sub-cue lists and Looks refuse both (can change); a layer that is
one effect/aim across layers set by a cue look is refused (can change).
Leftover: Bring Into on a child layer needs its parent brought in first.

## Band instruments as stage targets (bandtargets, 2026-11-03) — built

Keyboard, Grand piano, Upright piano, Equipment rack and Speaker (on wheels)
beside Drum Kit: a default size, aim height, a plan glyph on the plot, a solid
shape in the Rig View, `]` / `[` turn them. Not built (listed for the user): a
Mic / Vocalist stand and a Guitar / Bass amp (a Person plus a Speaker covers
both for now); a facing field in Edit Target (the keys turn it); the Drum Kit
itself still draws as a rectangle, not a kit.

## Fountain fire height, fixtures and WLED in it, wands (fountainwand, 2026-11-03) — built

Fire height (silk from the inner wall's top; old shows keep the flame's
top), fixtures dropped in a fountain mount in it (pars aim up at the
flame), Pixel path (wall top rings, base ring, up the flame, wand), the
wand held by a Person. docs/design/FOUNTAIN_WAND.md. Fixed: the flame on
another layer than its fountain (locked, left behind on a move). Decided
(can change): a wand is a pixel path, not a stage look; the fan unit stays
on the base. Leftovers:
- The silk is drawn only while its relay is on (a fan blowing it); off,
  nothing shows above the wall.
- The structure editors' own flat planes (Front/Side in a Lighting Studio
  Editor) draw no flame outline or pixel path yet; the plot's Front and
  Side views do.
- Path LEDs light nothing (by design); a hand-held wand's glow in haze is
  not drawn.

## Studio selection: one rule for every item (studiosel, 2026-11-03) — built

A click on the plot selects exactly the item clicked (a line with its
people, a truss with its own parts); Select All Similar on every kind;
Select Group on a member and the Plot layers row select a group. Groups
stay as data. Built assemblies (MonitorGroup::assembly, set by Add Fountain and
component stamps; older fountains marked on load by Fountain::repair)
select whole; a
double-click enters one. A right-click inside the selection acts on all of
it (Lock/Unlock N Items, Move to Layer, Duplicate, Delete), one undo step.
Targets duplicate (Cmd/Ctrl+D) and copy-paste whole. Decided (can change):
Ctrl+G and Move selection here take a user group along only when all of it
is selected; a fixture has no own lock, so Lock N Items counts the rest;
a duplicate goes half a metre on, as Duplicate Selected always did.
Leftovers:
- The Rig Overview picks fixtures only: no targets or structures to select
  there yet, so nothing to change.
- Select All Similar for a stage piece (centre line, apron) is not offered.
- No per-item Hide on the plot (a layer's eye hides): nothing to apply to a
  selection there.
- Free fixtures are not in the plot's clipboard (a truss's are): Duplicate
  and Cmd/Ctrl+C skip them.

## Blocking: per-cue target places (Q211, blocking, 2026-11-03) — built

Named blocking sets of target offsets (and line/area shapes) on the
targets, a tracked Blocking on the cue, one reader
(MonitorProperties::targetPosition) for every view and solver, the live
blocking set by the cue's Collection as it starts, the Studio's picker,
banner and Default ghosts, BLK-01. docs/design/BLOCKING.md. Course: a
teacher note in level-2 lesson-05 (spike marks). Leftovers:
- No editor for an area's footprint in a blocking (model, file and solver
  have it); the target dialog edits Default only.
- Focus nudges move the Default mark (the venue's), whatever the Studio
  shows.
- Hits leave the blocking alone; a hit with its own blocking is not built.
- Two lists running: the last cue to GO sets the blocking for both.
- Show Review's other checks read Default; only BLK-01 reads each blocking.
- A course lesson on blocking (level 3?) if classes ask for it.

## Area cover: an Aim at an Area covers it (Q209, areacover, 2026-11-03) — built

Zones by where the lights hang (least-squares match of x and depth key to
the cells), subject height above the surface under each zone, coverage at
subject height, the plan under an area aim's Position row, MOV-13.
docs/design/AREA_COVER.md. Changes the DMX of existing area aims
(CHANGELOG ▸ Changed). Leftovers:
- Coverage reads the zoom from the scene's own values and its Zoom looks
  (feat/053-area-cover-leftovers), or the fixture's current ones, not a
  Zoom look on another layer of the cue.
- Coverage counts a low beam passing through subject height as lighting
  everyone in its path: no shadowing by the people in front.
- Done (feat/053-area-cover-leftovers, 2026-12-04): the area plan in the
  Look Editor (the Aim page's cover plan, the PanTilt page's areas) and
  the formation editor's preview; **Point at the centre** on an Aim look
  at an area.

## Follow spot: what is left (from the 0.4 fixes, moved to DONE.md 2026-12-16)

The four follow-spot fixes of 2026-11-03 to 11-06 (in a cue it moves, the
stick is the patched controller, a cue fires its effects every time, the
feel) shipped in 0.4.x; their notes are in DONE.md. What they left open:
- Confirm on his DS4 and the AT spots (on dink); repatch AT1-3z in its
  16-bit mode (its 18-channel mode is 8-bit and steps up to 0.5 m).
- Free-fly still beats against the effect runner's own 20 ms timer (JS
  ticks on the main thread), as every effect does.
- A line-of-sight "lost" state in the follow indicators.

## Rig view smooth on a busy show (fix/rigperf, 2026-11-03) — done

"dink's visualization has gotten very chunky." It was neither the new
definitions (about +10%) nor a regression (2926 behaves the same): the frame
budget held the view to 40% of one core (interval 1.25 x max(wall,
2 x CPU)), a GO's burst of re-thrown beams held the rate down for seconds,
every ray asked every piece of scenery (`Scenery::rayHit()` walked its
panels, allocating), and the cursor readout re-rasterised the whole frame
on the CPU over GPU frames. Fixed in `StructureStudioView` (share of
`SystemProbe::performanceCores()` less two; Operate 40% of one core and
15 fps; quick recovery; scenery boxes; a moving curtain re-asked alone;
one-row pick; low-priority pool); the picture is pixel-identical
(`RenderPerf_Test::beamShortcutsDrawTheSamePicture`). Leftovers:
- The GUI-thread work that could still move: docs/design/OFFLOAD.md (the
  user picks).
- Measure on Windows (hybrid-core count via efficiency classes, D3D path)
  when the VM is back; Linux big.LITTLE detection is untested on hardware.

## A light buried in the stage (FIX-15, place, 2026-11-03)

"UST-2 should throw an error in the footer if it's inside a stage feature."
Built: `PlacementCheck` (engine/src/placementcheck.*; the body is the rig
view's box, the volume each StagePlatform block, separating-axis overlap
over 3 cm), Show Review **FIX-15**, the footer's `fixtures.buried` error
(Sit on Top / Show; re-read 300 ms after any edit or rig change), the red
ring on the plot. Tests: ShowReview_Test::fix15 + fix15Geometry,
ProgrammingManager_Test::aBuriedLightIsAFooterErrorUntilItIsFixed,
Monitor_Test::aBuriedLightIsRingedOnThePlot.

- **Zero lens / zero pan-tilt defaults built (2026-11-03, branch
  fix/04-zero-lens):** `Fixture::effectiveBeam()` (15 degrees moving head or
  scanner, 25 colour changer, 6 effect, 40 LED bar, 20 other; pan 540 / tilt
  270 for a moving head with pan/tilt channels, 0 without) feeds the rig view
  traits, RigHeads, AimSolver and positionToValues; the Fixture Manager and
  plot tooltip say "(assumed: the definition says 0)"; Show Review FIX-18
  once per definition. Tests: Fixture_Test::zeroLensAndRangeGetDefaults,
  AimSolver_Test::zeroRangeDefinitionsStillAim, ShowReview_Test::fix18,
  Monitor_Test::aZeroLensFixtureDrawsABeam.
- **FIX-16 built (Q208, 2026-11-03):** "not on its row's riser" as a
  warning (`PlacementCheck::offRow()`, footer `fixtures.offrow`, amber ring,
  Sit on Top); on his show copy it flags UST-2 only. Row-mates = same type in
  a group, a name series or a line (docs/design/SHOW_REVIEW.md FIX-16).
  Tests: ShowReview_Test::fix16*, ProgrammingManager_Test and Monitor_Test
  below.
- (Earlier note, now superseded:) On the user's show copy nothing is flagged: UST-2 (z 0) abuts USP1's
  upstage edge (its body ends at y 3.760, the deck starts there) instead of
  being inside it, and the other USTs are deck-mounted at 0.61. "Not on its
  row's riser" would be a different check (siblings deck-mounted, this one
  not) -- not built; say if wanted.
- Not yet: scenery (walls, bowed sheets) and tower bodies; a Fix for a
  light that overhangs an edge (it only says "Move it clear").

## Steam Deck / gamepad remote — built, leftovers (deck, 2026-11-03)

Built on feat/04-deck-remote: /focus page (WebAccessFocus), gamepad
reading on /focus and /run (WebAccessGamepad, tables shared with the
tests), Run page Show Status + Focus link + 1280×800 landscape layout,
controller test panel, Valve IDs in GamepadLayout::deviceKind(). Docs:
docs/features/gamepad-remote.md.

- [ ] **Hardware check on the user's Deck** (checklist in
  gamepad-remote.md "Hardware checklist", rewritten 2026-11-10 as 14
  steps with expected results: controller test screenshot, Wi-Fi round
  trip, Run arm, Blind, Solo, Operate refusal, focus, sticks, back grips
  via Steam Input, Game Mode launch, Teaching, and the VID:PID).

## Colour picker: stage swatches, hover names, resize layout (cpick, 2026-11-03) — built

Done: 48 stage-colour swatches (`PaletteNaming::stageColours()`), hover names
(swatch and field), Blacklight drives UV, Look Editor colour page scrolls /
reflows (tests in lookeditor_test). Leftovers: native/Windows dialogs and the
VC / Monitor / Show Manager `QColorDialog::getColor` call sites still use Qt's
plain dialog; a user-editable swatch list.

## Settings ▸ Performance — built, leftovers (rttune, 2026-11-03)

Built: per-OS system check (SystemTuning, ui/src/systemtuning*), full speed
during Operate (macOS App Nap activity / Windows EcoQoS opt-out + no idle
sleep), Show Status entry "system.tuning" in Operate, MasterTimer reports
its scheduling (all three platforms; Linux SCHED_FIFO path verified on the
Pi 5 by the perf runs). Help: docs/features/system-tuning.md.

- Windows side unmeasured (VM down): EcoQoS opt-out, power-plan probe,
  SetThreadExecutionState. Measure on the Windows host when it is back.
- macOS App Nap hold not measured in the harness (qlcstress is not an app
  bundle, App Nap never applies to it); relies on Apple's documented
  behaviour, as ControllerKeepAlive does.
- Timer slack (PR_SET_TIMERSLACK) measured on Linux: no effect within the
  run-to-run noise, not added.
- Host checks (perf/host-leverage, merged: ui/src/systemtuninghost.cpp): architecture, measured
  late frames, universe threads, power, heat, Wi-Fi on every OS, Local Network,
  screen lock, backups/sync, updates, other programs, memory/disk, rig settings,
  rechecked during Operate. Open: Windows items unmeasured; KDE and other Linux
  desktops report no screen lock; no screen-awake hold on Linux; thresholds beyond the Pi's unproven.

## Performance page: precise limits and jitter — built, leftovers (perfprec, 2026-11-03)

Built: `perf_sweep.py --refine` bisects every limit after the doubling
ladder (to ~5%, each count decided by two runs of three, noisy band named), qlcstress
splits jitter by cause (timer wake-up lateness against its own loop, stall
inside a tick, late frames as scheduling or load), `extract.py precise`
→ `docs/perf-data/edges.csv` + `jitter.csv`, jitter charts, the gate runs
both self-tests. Pi 5 measured (normal and SCHED_FIFO), i7 container
measured (normal only). Leftovers:
- **M4 Max (ender) night run**: `~/perfprec-runs/night.sh`, waits for
  22:00–08:00 and an idle machine; extract with `extract.py precise m4max
  normal ~/perfprec-runs/normal`, redraw, replace the old M4 (RC8, dink)
  column of the envelope.
- **i7 container can't grant SCHED_FIFO** (unprivileged LXC: `prlimit
  --rtprio` refused) — the RT A/B there needs a privileged container or
  bare metal.
- **Pi 5: `olad` spins a core** (110% CPU, 62 h of CPU in 12 days), left
  running during the runs (stopping it was not ours to do). Rerun the Pi
  after it is fixed or stopped; the numbers are a Pi with a busy daemon.
- **SCHED_FIFO on the timer alone is not a free win** (Pi 5): +31% at the
  realistic load, +77% with static looks, but per-step chasers alone break
  at 180 instead of 260, and past ~134 universes the real-time tick waits
  inside itself (wall − CPU p99 16–34 ms) — most likely on work shared with
  the universe threads at normal priority. For the rttune work: try the
  universe threads at real-time too, then rerun `rt:a1p,cp` with
  `perf_sweep.py --refine --wrap ...`.
- Other sweeps (`r`, `bp`) are not refined yet; the Art-Net wire limits are
  still ladder-only.

## 0.4.0 coverage audit — leftovers (tcov, 2026-11-02)

Map: docs/dev/TEST_MAP.md Part 1b. Decide or fix:

- **Engine Show keeps a deleted function's block** (only the Shows tab
  prunes it); `Show_Test::aSceneDeletedWhileTheShowPlaysLeavesTheRestPlaying`
  has the QEXPECT_FAIL ("TODO 0.4 tcov").
- (Q202–Q205 were answered and built on 2026-11-03.)
- Still untested (med): HID trigger feedback per pad type (plugins/hid),
  Fixture Properties' universe box / truss paste Teaching asks, audio-trigger
  log bands, real LTC audio and the timecode footer chip, Snap-to-section on a
  real drop, Why-on entry points in each view, Show Review CLI warning-only
  exit, Companion module JS tests not in the gate.

## Backwash: light on the cyc only on purpose — built, leftovers (0.4, cyc, 2026-11-02)

Built: Show Review **PWR-12** (engine/src/showreviewzonechecks.cpp, sharing
PWR-11's beams), `Scenery::lightOnPurposeOnly()` (on for Cyclorama and Scrim),
`Layer::meantOnScenery` ("I Meant It", one Show Tree undo step), the panel's
I Meant It / Show Me / Not Meant, the Show Tree's "⚠ cyc" cue mark
(ui/src/showtreebackwash.cpp) and the layer right-click. ROI: one check on
geometry PWR-11 already follows; catches the commonest plot mistake a
student (and a tired LD) makes, before tech, at ~10 ms a review on
DanceHysteria. Each "decided (can change)": scrim guarded by default; a
target "on" the cyc is a mark / area / line within 0.5 m (never a person);
meant carries on while the light keeps landing.
Since (Q210, 2026-11-03): three visible states on the cue -- open amber
"⚠ cyc", meant green "cyc ✓" (Layer::meantBy/When/Note, Review group
"Meant"), Not a Problem (the old Accept…) hidden and under Accepted; one
menu (ShowReviewMarker::fillMenu) in the cue badge, Review rows and the chip;
chip tooltip "2 open · 1 meant · 3 not a problem". Only PWR-12 can be meant.
Not a Problem is an acceptance and not a Show Tree undo step (as before);
Meant → Not a Problem takes the mark off as the one undo step.
Since (cyc2, 2026-11-03): curtains stand where each cue leaves them (a
driven drape from the functions the cue plays; at rest = closed in a list
that moves it, else its set state -- decided, can change); one hover detail
and one right-click menu for every warning mark (ui/src/showreviewmarker.*:
cue mark, footer chip, Review rows); only the warning word in the warning
colour; platforms' Finish (rig) colour, stage black by default, drawn by the
rig views, a warned cyc outlined. Leftovers, not built:
- A driven curtain moved by a look (a dimmer palette on the curtain fixture)
  or a chaser step: only scenes and collections a cue plays are read.
- The 2D plot keeps the plot colour; the Finish is not shown there.
- The Lighting Studio drawing an unmeant beam's pool on the cyc in the
  warning colour (needs the cue the Studio is showing; the Studio draws live
  output, not a cue).
- A live hint in the Workbench while building a layer (nothing live exists
  for zones either; the Show Tree mark follows the re-check a moment later).
- "Keep unmeant light off" per cyc: it would clamp output in the runtime
  (per-frame, per-fixture geometry or a baked mask on the GO path) -- not
  built; the cost is a new playback path and hot-path work.
- "I Meant It" on a layer of a reusable cue's use is not synced to the
  reusable.

## One selection — built, leftovers (Q201, xsel, 2026-11-02)

Built: Studio / plot / Fixture Manager picks set the programmer selection;
Workbench, plot and Studio views follow it in front or not; whole groups
recognised (SelectionShape); near-miss chip (plot band outlines the miss);
Selection ▸ (New Layer from Selection, Add to Current Layer) in the plot,
Studio views, Fixture Manager, Fixtures & Groups and Workbench target rows.
Decided (can change): a group row picks its fixtures; only groups of 2+
count; whole groups → a layer each plus one for the rest; deselecting in the
Fixture Manager doesn't clear the programmer; a structure editor rings only
what is mounted on it; the Fixture Manager tree doesn't follow the selection
back; Create Group(s) from Selection stays under FM's Group ▸.
Leftovers:
- Head-level selections: the programmer selection is fixtures, so "a group's
  heads" is recognised only as its fixtures.
- The Studio views have no rubber band, so the "just outside the box" case
  is the plot's only; the Studio and FM chips use the count rules.
- The Look Editor has no fixture list of its own: it follows through the
  Workbench; ctx (context-menu audit) can slot SelectionMenu into any
  canonical menu still missing it.
- Offscreen tests emit the Studio's pick signal rather than a synthetic
  mouse click on a fixture.

## Course: what is left (Level 3 written; checked 2026-12-16)

All ten Level 3 lessons are written (docs/course/COURSE_PLAN.md). Left:
3.4's Part 3 and the Level 3 check wait on the real rig with Branson.
Candidates, not in the plan: a lesson on the pad's walk-the-show with a
real controller (a demo in 3.8's teacher guide today), a short lesson on
Running order for a show whose songs change night to night, the preshow
as section 0 of the show.

## Cues to sub-cues of the first selected, and back (feat/044-cues-to-subcues, 2026-11-12) -- built, leftovers

Several cues ▸ Make Sub-cues of <the first> (⌘]), sub-cues ▸ Make Main
Cues (⌘[), only the selected moving; one menu item whose words follow the
selection, greyed with why on a mixed selection; a Control Map binding on
a cue made a sub-cue plays it through its cue.
- [ ] Refusals (base cue, timecode, focus call, an included cue) are said
  in the hint line after the click, not in the menu's tooltip: a dry run
  per right-click would resolve the whole production.
- [ ] Not tried on the user's real show (Branson's check).

## Sub-cue ↔ inline cue — built, leftovers (0.4, subx, 2026-11-02)

Built: `ShowTreeController::makeInlineCues()` / `makeSubCues()`
(engine/src/showtreesubcueconvert.cpp), the tree's right-click (Make
Inline Cue, Make Sub-cue of <the cue before>), `inline` and `sub of [n]`
on the command line, help in show-tree.md, tests in showtreeplay_test
(rig output per press, round trips) and showtreeview_test. Each edit is
checked by resolving the production before and after (stage and
cue-wide spans per cue) and carries looks where the rules differ, else
refuses. Decided (can change): Make Inline Cue on 4.2 brings 4.3… along
(a sub-cue plays only after the ones before it) -- changed 2026-11-12:
only the selected move (Make Main Cues), the cue waits for GO; a cue's own sub-cues
come along as following sub-cues (the first auto-following at once);
converted sub-cues are Cue-only and include the one before when the
list's own rule wouldn't play them the same; a cue with no sub-cues gets
a stand-in first sub-cue for its own look (removed again by Make Inline
Cue when it is all that is left); the first sub-cue's "plays with GO"
is the cue's hold 0. Leftovers: the menu offers only the cue before
(`sub of 4` for another); a carried look can't keep a cue-wide effect
whole (refused); looks carried into the next cue stay there after a
round trip (the stage is the same).

## Encoder banks — built, leftovers (0.4, enc, 2026-11-01)

Built: `EncoderBank` (engine/src/encoderbank.*, owned by the Control Map and
saved in its element), `EncoderAttributes` (what a slot is on a fixture
selection), the Look Editor's `encoderAdjust/Home/Value` (lookeditorencoders.cpp),
the Workbench glue (workbenchencoders.cpp, the line under the title) and the
Control Map panel's Encoder bank section. Each "decided (can change)":
presets are three generic encodings plus the X-Touch Mini (standard mode,
layer A, Relative 1), the Midi Fighter Twister (3FH/41H, Omni patch) and the
APC40 knobs (absolute, read as a change); the numbers are the makers'
documented layouts and none was checked on a unit here; push held = fine,
tap = home; in Operate the encoders refuse (banks still step); a channel a
look of the scene drives is left alone and the line says so; the Workbench
must be showing. Open:
- Check the three presets on the real controllers (CC/note numbers, ring
  and lamp lines, relative mode names), and add the ones Branson owns.
- ~~Show Tree layer fallback untested.~~ Done (enc2), and it was wrong:
  a cue layer's scene is baked (shared by signature, never saved), so a
  turn there was lost at the next bake and merged into no step. The layer
  row now refuses and says "made from its looks"; an opened look row takes
  the turn (Look Editor path, one undo step). Tests: EncoderBankUi_Test.
  A Build stack of real scenes (collection / chaser) still turns the
  focused layer's scene; no test for that path yet.
- Colour: hue / saturation are for RGB and CMY heads only (not a colour
  wheel); Position steps whole degrees in a Pan / tilt look (the palette
  stores integers); no encoder for effects' parameters.
  ~~Shutter / Strobe looks, Aim looks.~~ Done (enc2): Beam bank slots 5-6
  (Strobe rate; Shutter state, range to range) on Strobe and Shutter
  looks, Position's first encoder is an Aim-at-a-line look's Spread (a
  param step, merged per gesture; decided: there is no target offset in
  the look, the stage target is shared). Strobe / Shutter on a fixture
  selection (a scene's raw channels) are not mapped yet: the line says
  "the selection has no strobe".
- RGB-only fixtures (no dimmer) take Intensity as the strongest colour.
- Hue wraps; everything else clamps. No acceleration beyond the speed the
  controller sends (a fast spin is several detents in one message).

## Line aim visuals: groups in colour, crossings as lines — built, leftovers (tvis, 2026-11-03)

Built: `LineFormation` (ui/src/lineformation.*), one model behind the order
strip and the plan view, from the engine's own rule (orderedLineHeads +
`LineSpread::fractions` / new `LineSpread::groupOf` + `AimSolver::linePoints`).
Groups wear a colour each (7 dataviz hues, validated adjacent + wrap on the
plan surface) and a bracket on the strip; the strip has hang-order squares
with connectors to the points, the plan colours beams; a caption says what
crosses (and that Cross is idle at Spread >= 0); plan names never overlap
(row stacking, leaders). Each "decided (can change)": **the Formation
preview keeps its cue-derived default pick, labelled** ("Showing AT-W-ALL
(aimed at Line 1 in cue 1.1.1 Verse).") with a **Show none** link, rather than
showing nothing until picked; with more than seven groups the colours go
round again (brackets and numbers still tell neighbours apart). Also
built (user ask on 138.png): stored positions (PanTilt, any non-Aim
Position) solved forward from DMX -- `engine/src/beamlanding.*`
(BeamLanding::land / describe / summary) -- shown as a line + plan under the layer's Position row and
on the Look Editor's PanTilt page; the direction is the aim agent's
`AimSolver::headDirection()` readback, so it matches the rig views. Fixed:
the plan view drew (x, height), not (x, y). Open: naming scenery a beam lands
on (only targets and stage areas now); landing on a riser's side.

## Line aim pop-out (lpv, 2026-11-01) — built, leftovers

Built: `LinePlanWindow` (ui/src/lineplanview.*) shows the order strip and
plan scaled to a resizable, non-modal window; `ShowTreeView::updateInspector`
feeds it on every rebuild of the layer page (no second model, nothing per
frame), dims it when the selection has no line aim, geometry in QSettings
`showtree/linePlanWindow/geometry`. Entry: the ⤢ button on the plan and a
right-click on either view; no menu item. Decided (can change): the window
is a child of the Show Tree view (closes with it); light names show once the
plan is drawn at 1.6x or more. ~~Open: the strip does not name the lights.~~ Built on
feat/next-line-strip-names: the pop-out's strip names each light over where it hangs.

## Play / Solo on the Show Tree pages — leftovers (solo, 2026-11-01)

Built (CHANGELOG 0.4.0 Fixed; DONE.md 2026-11-01): Play / Stop and Solo on
the cue and layer pages, greyed in Operate there and in the docked
Workbench. Open:
- The docked Workbench's Solo plays the layer's own scene
  (`TreeCueStack::playSolo`); the pages' Solo is the controller's
  (`setPreviewSolo`, the pad walk's), which takes the layer's child layers
  too. Decided (can change): left as they are; make the Workbench use the
  controller's if the difference shows.
- Decided (can change): Stop holds from layer to layer of a cue; picking
  another cue plays it (the latest action wins). No keyboard shortcut (none
  existed; the shortcut count stays flat).

## Raspberry Pi package — leftovers (pi, 2026-10-31)

Built: `platforms/linux/make-pi-deb.sh` (a .deb; decided, can change),
docs/dev/RASPI.md. Internal since 2026-12-23 (owner): `make pi` builds and checks it with each
release; it is not published. Open: build it in
CI (an arm64 runner), so nobody has to start it; a Pi 4 build host; a Pi image with the package preinstalled;
`debian/` and the `.spec` are still upstream's stale copies (unused).

## Pad Run — MVP built, leftovers (0.4 item 2, pad, 2026-10-31)

Built: the controller's **Run** role (`PadRun`, engine/src/padrun.*; the
Run tab's **Pad: Tools / Run / ARMED** button; docs/features/show-control.md
"GO from the game controller"). Every command goes through
`ShowControl::run(r, RoutePad)`. Open:
- ~~A Hits page on the pad~~ and ~~a pad chord to switch roles~~: built
  (feat/05-pad-hits): LB + RB fires the armed hit (narrowest place wins,
  through `armedTier()`, started like a VC button, Operate only, name
  spoken); hold View + Menu 1 s switches Tools / Run (a short press in
  Tools is Focus mode, on release; a third button cancels). decided: RB is
  the hit button, several at one place take turns (changed 2026-12-24: RT held
  + a button, each hit its own, `HitButtons`). Open: the
  focus confirm (the rest of "the full role"); not verified on a real pad.
- Q192's walk is built (MVP, below): Menu in the Run role.
- Q230: "Still at <venue>?" answered from the pad: hold A (1 s) = yes; no is
  the laptop's. Built on feat/044-padrun-hits.
- Not verified on hardware: the DualSense light bar / rumble on GO with a
  real pad (the code sends the same feedback the focus tools do). The
  per-pad morning checklist (Xbox One, DualShock 4, DualSense) is in
  docs/features/show-control.md "Check it on a real pad" (044); not run yet.
- decided (can change): GO needs LB held (a modifier, not a double-press);
  Back, Sub GO and Stop need it too; RT / LT and RS need no arm. Tools is
  the default role, kept per computer (QSettings controller/role). Any
  patched pad in the Run role can GO; the arm is per pad. No voice on a GO
  that went (the house hears the laptop): a buzz and the light bar; a GO
  with nothing to play buzzes long and is said, as the Feedback setting
  allows.

## Stream Deck / Companion module — built (sd, 2026-11-01)

Built: `tools/companion-module/` (`@companion-module/base` 2.2, node tests with
a mock server) over the Run socket (webaccess/src/webaccessrun.*; docs/features/show-control.md
"Stream Deck (Companion)"). Open:
- Not published (npm, Companion's module store, a PR to Bitfocus): Branson's call.
  See the ready file for what it takes.
- Hands-on on a Stream Deck + (dials, touch strip level bar): scratchpad checklist.
- A selected layer's dimmer on a dial (Design) is not built: web access has no selection.
- Web access with logins (-wa) is not supported by the module (PIN only).
- Hit and master "numbers" are positions in the show's list; a renamed or reordered list moves them.

## One GO path — built, leftovers (0.4 item 1, go1, 2026-10-31)

Built: every GO, Back, Sub GO, Stop, Load... enters through
`ShowControl::run(request, route)` and is guarded in one place,
`App::runCommand()` (docs/design/RUN_COMMANDS.md; DONE.md 2026-10-31).
Pad Run and the phone Run page call `run()` with their route (override
hits, built, are fired by a VC button's start, not a run command; ALL OFF,
which lets go of them, is one). Open:
- Phone Run page: built 2026-10-31 (feat/04-phone-run): `RouteWeb`, `/run`
  on web access, "Allow GO from the phone Run page" in Show Settings (off by
  default, the show's PIN once per session). ~~a QR code for the
  address~~ (built, feat/05-small-items: ui/src/qrencoder.*, beside "Open:" on
  the Show control page, the first network address's /run; shown only when
  reachable from the network); ~~Hold (Pause/Resume) buttons~~
  and ~~a slider for each group master~~ (built, feat/05-run-leftovers);
  following a list other than the main one (not decided; left open).
- DONE (vcgo, feat/04-vc-go-path): the VC Cue List (and the web page that
  drives it, which calls the same slots) and a VC button's next / previous
  step run a Show Tree main list through `run(request, RouteVcCueList)`;
  a plain QLC+ chaser steps directly as before. Decided (can change): the
  web VC page is not the phone Run page, so the remote-GO rule does not
  apply to it; a routed GO plays at full level with the list's own fades
  (the widget's submaster and crossfade apply to plain chasers only).
  Still stock: pause / resume, a row's sub-cue double-click.
- decided (can change): GO is never refused by Operate's PIN or Teaching
  (they lock Design); a GO that finds nothing to play holds no preview.

## Calling script view — built, leftovers (0.5 item 6, csv, 2026-11-01)

Built (`engine/src/callingscript.*`, `engine/src/showtreescript.cpp`,
`ui/src/callingscriptview.*`, More ▾ → Calling Script… on the Show Tree
tab; help: show-tree.md "The calling script"; course note: Lesson 1.5). Open,
each "decided (can change)":
- Decided (can change): it is a window of its own opened from the Show
  Tree's More menu, not a tab or a Run tab pane (no new top-level tab); the
  menu gains one item (Cue Sheet… and Calling Script… sit together).
  Folded back (fold, Q200): Calling Script… is a button in the Cue Sheet…
  dialog, so More has its four items again.
- Decided (can change): the script and its anchors are part of the
  production (`<CallingScript>` in the Show Tree XML, an older build skips
  it). A cue is anchored by id, so renumbering and moving keep it; deleting
  the cue removes the marker (undo brings it back); a deleted cue's anchor
  is not saved. Text edits move anchors by a prefix/suffix diff; a cue on
  replaced words goes to the start of the change.
- Decided (can change): GO in the view is the Run tab's route
  (`RouteRunTab`), no route of its own; it GOes the list whose script is
  shown (the main list's by default).
- Done (calling-script-per-list, 053): a script per cue list
  (`CueList::script`); the main list's is still saved as the production's
  `<CallingScript>` (an older build reads it, an older show's one script
  loads onto the main list), another list's inside its `<CueList>`; a
  production with no list keeps its script (`listlessScript`) until it has
  one. **Cue List:** in the view picks the list (hidden with one list),
  the view opens on the Show Tree's list. The margin keeps to the words
  while the text is typed (`ShowTreeController::anchorsAfterEdit`, edit by
  edit) and Done keeps those places (`setScriptTextWithAnchors`); text put
  in right at a cue now moves it along. Duplicate keeps a list's script
  (anchors remapped), merge keeps one and says which it dropped.
- Decided (can change): headings are Markdown `#` lines and lines equal to
  a song section's title or name (Q190); no other detection.
- Not done: no drag of an existing marker
  to move it (re-drop or Cue here moves it); a sub-cue is placeable but
  GO there is the cue's, not Sub GO; no per-page print layout (the PDF is
  the cue sheet's landscape Letter); a Show Review check ("cue with no line
  in the script"); web (phone) display of the script; .docx / .pdf import.

## Cue sheet and tracking sheet — leftovers (sheet, 2026-10-31)

Built (`engine/src/cuesheet.*`, `ui/src/cuesheetdialog.*`, More ▾ → Cue
Sheet… on the Show Tree tab; help: show-tree.md). Open, each "decided
(can change)":
- Decided (can change): the entry is the Show Tree's More ▾ menu, so the
  menu-item count is flat; no File menu entry.
- Decided (can change): the cue sheet follows tonight's running order; the
  tracking sheet is always in number order (tracking resolves in list
  order). A tracking cell lists the layer's values, a tracked one in
  brackets (grey in the PDF); a layer is a row, not each fixture.
- Decided (can change): one production at a time, every playable cue list
  of it; sub-cues appear on the cue sheet only; the hits "armed there" are
  those under the cue, the list / production / global ones sit once under
  the list's name.
- Not done: a row per fixture (fixtures x cues) with the fixture's own
  values; a column for a cue's mode (Block / Track); printing straight to a
  printer (the PDF prints); a Show Review check of notes and timing.

## Scoped hits (Q154 / Q157, sch, 2026-10-30)

Built (docs/features/show-tree.md "Hits"): a hit lives under a
cue, a cue list, its production or at the top; armed while its place is
live; a VC button holds several and fires the narrowest armed one; drag
hits between places and onto VC buttons. Open:
- Phase 2 (Q157) built: the map and Hits table, the same-place and
  override questions, ↳ overrides in the tree, on the face and in the Run
  tab, Show checks. Decided (can change): the map shows in the button's
  properties (no pop-up on OK); Step through / Together is one setting per
  button; the tree keeps "VC ×N" with the button names on hover; the Run
  tab's line is in the Run tab only (not the VC Cue Runner sizes); Show
  checks warn only for deleted hits and unanswered shared places.
- Decided (can change): a production's hits are armed while it is current
  or none is (a show with several productions: another production's hits
  are disarmed, a change from before); a list's hits while it runs, or —
  nothing of its production running — while it is the current
  production's main list; a hit for everywhere is kept in a production's
  Hits section (the one it was made or moved from); only a production's
  own hits have folders; a deleted cue or list moves its hits up to the
  production; among equally narrow armed hits a button fires the first
  added; a button with several hits shows the armed one's name instead of
  its caption; drops onto a VC button work in Design and Operate and have
  no undo (the VC has none).

## Controller slots — leftovers (ctl, 2026-10-30)

Built (CHANGELOG 0.3.1 "One input, whichever controller is here";
docs/features/other-improvements.md). Open, each "decided (can change)":
- The show's channels are the first device's (read off it when the slot is
  made with it connected, else the standard gamepad order) and saved with
  the slot; reordering does not change them.
- "Any game controller" takes the first free pad by the plugin's kind or a
  profile with gamepad roles; it keeps the one it has while it stays.
- Patching the universe by hand to a device not in its list replaces the
  list; undo of the patch puts it back (since 2026-12-29).
- The offer names one pad at a time (the notice line holds one); a pad is
  offered once per universe while it stays.
- Not verified on hardware yet: the Linux joystick layout for xpad and
  hid-playstation (codes from the drivers; SDL's mappings agree) and the
  real DualSense checklist (report of ctl).

## "Why is this on?": what is left (v1–v3 shipped in 0.4.0; notes in DONE.md)

- Pin a window, or several windows at once.
- Provenance of a Show Tree partial release at once (GenericFader::release
  with no fade drops the channel with no universe at hand).
- A group name plural by more than a trailing "s" ("Wash" reads singular).
- Why-on doesn't name the Design preview's hold: a light the run would
  light, dark under a preview, is not yet "held off stage by the preview".

## Show Tree tidy — leftovers (2026-10-29, DONE.md)

- Layers move (lyr, 2026-10-30): ⌘X / ⌘C / ⌘V and drag, ⌥ copies. Open,
  each "decided (can change)": cutting cues isn't built (drag them, or
  copy); a layer dropped on a row lands before it in its upper half, after
  it in its lower; a child layer moves only with its parent (moving it
  alone to another cue reparents it when that cue has the parent's target);
  in the docked Workbench a layer row drags to reorder only (to another cue:
  the tree's drag, or Cut and Paste).

## Live and blind — leftovers (docs/design/LIVE_BLIND.md, 2026-10-29)

Built (DONE.md 2026-10-29). Open, each "decided (can change)" in the note:
- Build's Workbench in Operate still plays what it loads live; make it
  blind too if "only the run is live" should cover Build.
- Reordering looks *within* one Show Tree layer (they play in kind order;
  a layer holds one effect per kind, so order changes nothing on stage
  today). Would need an order on Layer, saved, resolved and undone.

## Timecode (0.4) — built, leftovers

Built: LTC in (`ltc_test`) and cues at a timecode (`timecodecues_test`), DONE.md 2026-11-01 "Moved from TODO.md". Decided (each can change):
- decided: the first channel of the audio input chosen in the audio settings, no separate LTC device (can change)
- decided: a jump forward fires only the latest cue passed, a jump back re-arms (a step under 250 ms is jitter), a dropout holds, the first position fires only a cue exactly there, cues with no time are GO-only, times are stored in ms and shown at the source's frame rate (can change)

Built (Q198 1–4, q198, 2026-11-01): song sections on the timecode — a
section's start with cue offsets and anchor cues, Section times… for an
older show, Import Logic markers… (MIDI marker meta events, matched by name,
previewed, one undo step), Ripple timecode… / `ripple` / `stretch`, Learn
section starts (`timecodeanchors_test`, songsections_test, hotpath_test).
decided: the marker import adds the file's SMPTE offset, else one hour when
the show's starts are past 01:00:00:00 and the markers aren't (can change);
decided: Later sections follow also moves later cues with a time of their
own; a ripple at a section's first cue moves that section's start (can
change); decided: a section's first start (markers, Learn) keeps its cues in
place and makes them count from it (can change).
**Later (Q198 5):** timing maps per session version (festival cut vs full),
switchable like venues.

**Open:** LTC read backwards, a channel picker, an input level meter beside
the readout, and a time per frame rate (a cue stamped at 25 fps reads the
same milliseconds at 30).
(Left open on purpose in feat/05-run-leftovers: a time per frame rate
changes how a cue's time is stored and read back, which is not small.)

## Timeline waveform + markers — built, leftovers (0.4, tlw, 2026-11-01)

Built: DONE.md 2026-11-01 (`waveformpeaks_test`, `ShowManager_Test`), docs/features/shows.md.
Markers, their undo and the timeline were already in the Shows timeline; this
added the cached background waveform, the DAW marker import and the marker snap.
- decided (can change): the waveform is on the Shows timeline's audio clip and
  in its markers lane; the Show Tree's cue list has no linked audio track and no
  time view, so no waveform there.
- decided (can change): peaks are cached in the user cache, not beside the show.
- Marker import and section anchors moved to the Q198 timing model (q198); snap to a beat and snap while resizing are open.

## Walk the show from the stage with the controller — MVP built, leftovers (board Q192, 0.4, walk, 2026-10-31)

Built: see DONE.md 2026-10-31 (Walk the show, MVP) and docs/features/show-control.md. Focus calls and Refine (built 2026-10-24, design note moved to DONE.md): Branson's "Try this" with a real pad and a real-rig check on the show VLAN are still open.

Built since (walk2, 2026-11-01, DONE.md): **level** (hold LB + LT / RT)
and **the light itself** on its target (hold LB + sticks, LB + A keeps;
VenueCorrections / the show's calibration, one Show Tree step).

Open:
- Level and the light itself in Focus this cue without walking (no free
  control on Refine's own map yet; `RefineSession::nudgeLevel()` /
  `nudgeLight()` are there for one).
- A **Needs work filter** in the Show Tree itself (the cue sheet has its
  Needs work column, and All notes… filters the open notes).
- The cue's note **typed or spoken** from the walk: DONE (053, the
  phone's Run page while the pad walks; a note on the walked cue).
- PlayStation touchpad swipes (cue / layer) and the adaptive triggers:
  DONE (feat/04-dualsense-extras, Q199); a real-DualSense touch test is
  open. Still open: tap = tag, and the trigger click (Weapon mode) tuned
  by hand.
- In Operate, following the running cue as GO moves it: DONE (053;
  a change not kept holds the walk until A or B).
- "Layer 2 of 4: Movers, Blue": the layer's colour in the line: DONE (053).
- decided (can change, walk2): hold LB is the modifier for level and the
  light itself, so a tap of LB steps back a layer on its release; the
  sticks without LB stay the cue's (on an aimed layer still refused, now
  saying "pick the light and hold LB"); the light itself is one light at
  Fixture scope on a light the cue aims (an Aim position); A alone keeps
  the light when only it is pending; level is one value for the scope (a
  fan in the old Dimmer look is not kept) and a Show Tree cue only (not a
  Build scene); in Operate the light itself needs the cue running (quiet
  Refine, blind refuses).
- decided (can change): Menu enters and leaves; View solos, so undo is
  View + B; a tap of Y is still the scope and a hold (0.8 s) tags; solo is
  Design only and plays the layer's scene as the cue bakes it (a light an
  upper layer takes stays dark); stepping off a cue with a change not kept
  (or Menu) is refused and said; the walk starts on the cue picked in the
  tree (Design) or the running cue (Operate); no wrap at the list's ends.
- Not verified with a real pad on the rig.

Follow-up notes kept from the design (chat 2026-10-30): targets for layers
are set as for any light (drop a Library > Target on the layer); one button
map for Xbox and PlayStation, the touchpad only adds shortcuts; the button
budget is the walking map + hold LB as a modifier.

## House rig, tour package and universes per venue (board Q137-Q138, 2026-10-24)

**Status:** built on `main` (docs/design/VENUES.md): owners on fixtures and groups,
house rigs kept in the venue sidecar and swapped with the venue, group
fills, Tour/House slots, the venue's output patch, "not ours", the clash
check, the venue page, the plot's Owner overlay. Open: Branson confirms
docs/design/VENUES.md section 11; a real-rig check that a not-ours universe stays
silent on Art-Net/sACN.

## Lasers: orientation, look, starfield coverage (board Q172, 2026-10-29)

Design study of 2026-10-26 (parts A, B, C). **Part A
done** (0.3.1): one `RigHeads::fixedThrow` for the 3D view, the plot's
footprint, Quick focus and the orientation diagram; Face for fixed lights
(it aims them), a fixed light dropped on a truss chord faces that side;
Tilt in yoke worded up/down; a strip's Tilt tips up on any upright face,
the file keeping the old sense. Decided at night (can change): the Face
row reads the side the light throws nearest, blank in between; a yoke
tilt set by hand survives a Face change between upright sides; only a
fixed light with no face of its own takes a chord's face on a drop; a
bare typed number in Tilt in yoke means up. **Part B done** (0.3.1): a
laser in the Rig Overview is a box in a U yoke with its aperture window
toward its throw (`projectorParts()`, `FixtureVisualTraits::projector`),
its beams leave the window; `Fixture::LaserLook`, a Laser's Auto plot
symbol, under a new Effects section. Decided (can change): the yoke turns
to the bearing and stays square to its clamp, the box tilts in it; the
housing stays dark and only the apertures light; on a truss the box is
centred on its rig point (as a mover is, and the elevations), seated only
on a deck, riser or tower shelf; a Laser given another symbol draws as
that; the plot symbol turns with the icon rotation like every symbol (not
with the throw). **Part C, the audience-zone check, done** (Show Review PWR-09, rev2
2026-10-31). **Part C's H×V window and the no-light zones, done** (nlz,
2026-11-01): a laser is its H×V scan window (drawn in Top, checked by
PWR-09 and PWR-11); `NoLightZone` on the plot (Add ▸ Add No-light Zone,
saved in the show), Show Review PWR-11 (cue, lights, zone) and PWR-10 (static
or tight window). Decided (each can change): zones are saved in the show, not
the venue file (which carries only the power); H is the definition's widest
lens angle, V its narrowest when declared and narrower, else square (40
degrees when none); a zone keeps out all light, narrow beams (25 degrees or
less) and lasers, or lasers and star projectors; a beam stops at the stage
floor, so a pit's zone must reach up to it; PWR-11 names the first cue a beam
starts to cross; zones are click-through boxes (edit by double-click or the
right-click menu; dragging by the outline or centre handle since lft2,
2026-11-01); one new Add entry. **Open:** a density rule
that reads the laser's pattern (the show doesn't describe patterns), the
coverage outline, the Type=Laser emission inference, and FixtureDefCheck's
laser checks.

## AI Assist — P0–P3 built, leftovers (0.5, docs/design/AI_ASSIST.md; ai, ai2, ai3, mcp, 2026-10-31)

Built: P0 operation registry, P1 settings / providers / read-only ops, P2 write ops with preview and undo, P2b configuration import, P3 MCP server (DONE.md 2026-11-01 "Moved from TODO.md"; help in docs/features/ai-assist.md). Off by default, torn down in Operate, works offline; every apply is one undo step.

Decided (each can change):
- P1: decided: the Show Tree grammar stays one `command` operation in P0; its words become operations of their own in P2, when write operations get schemas and previews (can change).
- P1: decided: `?` alone and `? <one grammar word>` stay the command line's help; any other `? …` is a question, only with AI Assist on (can change).
- P1: decided: the answer shows in the command line's help pane, no new panel or dock (can change).
- P1: decided: a resource error raised in Operate stays in the footer until back in Design (can change).
- P1: decided: Virtual Console widgets aren't checked by `unused` yet (the UI can set `OperationRegistry::setFunctionUseProbe`; the answer says so; since vcx the VcIndex answers it) (can change).
- P2: decided: a typed line still runs as the `command` operation, unchanged; the change operations have no command-line word of their own -- they are the tool forms of the grammar's words, each rendering and running one grammar line, so the grammar stays the one text editor of the tree (can change).
- P2: decided: palette housekeeping (`palette … rename/delete`), `use`/`reusable`, `detach`, `convert`, hits and `vcpage` aren't offered yet: palette steps are a separate undo stack (PaletteOps) and would break "one undo step" in a mixed plan; the others are rarer (can change).
- P2: decided: the proposal applies where it was asked (the selection at the question), not where the tree is now (can change).
- P2: decided: a step refused when applied keeps the proposal on screen with why; Esc drops it (can change).
- P2: decided: the golden prompts are written in the shape Ollama's /v1 sends (P1's recorded call is real); the two live runs above are the real-model check (can change).
- P2b: decided: fixtures, groups and palettes are not part of `import_config`; File ▸ Import ▸ Workspace already brings those in with id and address remapping, and the summary says how many the file has, so the dangling-reference check has nothing to check (can change).
- P2b: decided: a universe has a "collision" when the target universe here has a non-default name or any patch in the selected sections; a fresh show's empty universes are not collisions, and the choice (skip / replace / renumber) must be given, never guessed (can change).
- P2b: decided: an input profile that isn't installed here is a warning, the profile name is kept (can change).
- P2b: decided: the typed command shows the preview and only `apply` makes the change (can change).
- P2b: decided: a universe's controller slot is not imported (a warning says so); only `.qxw` is read (can change).
- P2b: decided: the route checks run when planning/importing; the Operate-switch and route-change re-check of §5b stays with the existing rig-network gate (can change).
- P2b: decided: one new row in File ▸ Import (the design names it), no "Any Supported File" dispatch to it since a `.qxw` is the Workspace importer's (can change).
- P3: decided: transport = stdio through `qlcconsole --mcp` to a QLocalServer in the running app (a Unix socket in a per-user folder, a named pipe on Windows): no TCP port at all, and it works on the show that is open rather than loading a file headless (can change).
- P3: decided: the server needs AI Assist on as well as its own box, and proposals need a second box, both off by default (can change).
- P3: decided: a change call answers at once ("proposed as step N") rather than waiting for the operator; the client checks the result with the read-only tools (can change).
- P3: decided: an MCP proposal is refused while the operator has an in-app question or proposal open, and a new question discards an MCP proposal (can change).
- P3: decided: only one qlcconsole per user serves; a second reports it on the settings page (can change).

- One command line (feat/04-one-command-line, cli1): built -- command → run; typo → local spell-check (`ShowTreeCommand::suggest`, Enter runs / Esc restores); unparsed + AI on + Design → the assistant with the parser error and syntax (`AiAssist::ask(..., parserError)`); `?` forces a question; Operate never asks; the AI button is removed.
- cli1: decided: the correction goes in the line and a second Enter runs it (nothing runs that wasn't read), Esc puts back what was typed (can change).
- cli1: decided: only grammar failures (`Result::unparsed`) go to the AI; a failure the show answers (no such palette) gets the spell-check only (can change).
- cli1: decided: Build's command bar keeps `?` questions but has no plain-words fallback or spell-check yet (can change).

**Next:**
- MCP: a headless `--mcp <show>` mode on a file (the 2026-09-10 idea
  below) if wanted; Windows named-pipe path untested on the VM.
- Small: VC widgets in `unused`; Linux/Windows keychain (QtKeychain);
  Tab completion of the registry's words; palette and authoring operations
  (patch_fixture, create_scene/chaser/group of §4) once they can join a
  plan's one undo step; a ShowTreeView test of the applied selection
  (needs AiAssist in ui/test).

Guardrails: separate `ai/` module behind `QLC_AI_ASSIST`; no AI code on
MasterTimer/universe threads; an ROI line is in STRATEGY.md §3.3.

## Show Review: an auditor for the show's design (0.5; v1 frame built, rev, 2026-10-31)

Design in [docs/design/SHOW_REVIEW.md](../design/SHOW_REVIEW.md); help in
docs/features/show-review.md. Built: the engine registry, Accept with a note, `--review`, the Review chip and panel, 59 checks (DONE.md 2026-11-01 "Moved from TODO.md").

Decided (each can change):
- Songs (Q1) are the production's numbering-scheme song sections (Q190); no
  "song starts here" flag.
- Who (Q3): the name typed in the Accept dialog, remembered on this computer,
  starting from the account name; no new Settings item.
- Blockers and Operate (Q4): no question in v1; the chip says it.
- Hand In (Q5): the CLI only; the Level 2 check asks students to review.
- Strobe (Q7): four lights or more over 3 Hz at once is a warning, fewer a note.
- House zone (Q2) and Plays on (Q6): not needed yet (MOV-04/05, FX-01 not built).
- The chip re-checks 2 s after an edit, in Design only, and stops doing so
  after a run over 500 ms (the design had live review off by default).
- No menu item and no shortcut (menu count flat; ⇧⌘R is the Rig Overview).
- CUE-08 with no base cue is a note (releasing to dark is a way of working).
- PWR-01 doesn't resolve colour palettes (most of a run's time on a big
  show): an unresolved colour counts as white, the most it can draw.
- VC-01: any two hits in one place can be on together (accept when a
  button steps through them).
- PAL-02 reads Build's scenes only; the tree's say it as PAL-01/03.
- Accept is not an undo step yet.

Realistic move speed (mov, 2026-10-31): `MoveSpeed` (engine) gives travel time
from the definition's pan/tilt range; speed itself is a default per type,
decided (can change): moving head 0.4 s per 180 degrees, scanner 0.1 s (no
speed field exists in definitions). The Rig Overview walks each head with a
per-head `MoveSpeed::Follower` (the Rig Overview footer's "Real move speed"
button, on by default). MOV-02 reads the dark gap as the cue before's hold.
Left: MOV-03/04/05 (need cue-level position timing and the house zone); the
2D plot still snaps; a per-fixture speed override.

Leftovers of v1:
- v1 check not built: FX-01 (needs the plays-on setting and a per-script
  cost table per platform, measured on each target; not cheap). Built since
  (rev3, 2026-10-31): VEN-01/02/05/09/10, VC-02/07/09, CUE-15. Decided (can
  change): VEN-09 fires for an unreadable venue file, or a missing one when
  the show has venues or House universe slots (the show file itself never
  says a venue is applied); the CLI loads the venue file beside the show
  without applying it (`VenueCorrections::loadForReview`); CUE-15 doesn't
  count Operate's own Sub GO key (nothing on the console shows it), so it is
  a note; VC-09 owns Cue List widgets on an imported chaser and CUE-12 no
  longer says them twice; VC-02 only reads buttons holding both hits.
- VcIndex (done, vcx, 2026-10-31): one reader of the `<VirtualConsole>`
  element in the engine; the app saves the live console into memory and
  reads it back, `--review` reads the file, so they can't differ (decided,
  can change: not two fillers tested against each other, §5.3). VC-03/04/05/
  06/08 and CUE-13 on it, CUE-12's VC buttons, AI Assist `unused`. Show-control and
  OSC routes don't count for CUE-13 yet.
- Built after v1 (rev2, 2026-10-31): TEACH-01, PWR-09 (lasers and star
  fields into the audience; decided: no audience area is modelled, so the
  house is downstage of the stage edge below 3 m, can change), CUE-03,
  CUE-12 (chasers/collections/timelines and VC widgets still playing an
  original; the edited-original cases wait on a rebake compare), PAT-05, FIX-02 (definition errors only), FIX-08, FX-02, FX-03
  (EFX size/speed 0 and matrix speed 0; a paused speed master isn't read),
  FILE-03 (carried copies that fail or differ; the .qxw "uses the user
  folder" case isn't built).
- Parts of built checks: CUE-01's "past N cues" rule; CUE-05's loop and
  last-cue cases; CUE-06's gaps (notes); CUE-07's "jumped to" cases; PAL-01
  against tracked layers; PWR-01 hits with the running list; PWR-05 chases
  and matrices flashing under 333 ms; FILE-01 plot and scenery pictures.
- Accept all like this; Accept as an undo step; Review in Collect for
  Transfer (one-click fixes, Fix ▸, and a review before Operate, Before the
  House Opens…, are built); the chip hideable in
  Settings ▸ Appearance; counts saved with the show for the chip on open.
- The course and sample shows reviewed in the gate with expected results
  -- DONE 2026-11-06 (0.4.1, `showreviewshows_test`; the Truss Cyc boxes got
  the Cyc stage look). Open: a timing test on the stress-test show (serial
  list); MOV-08 on the 1.3+ shows (movers lit before any cue sets their
  position) and PWR-12 from the audience-tower washes' spill on the cyc are
  left as expected findings -- the lessons build those cues.

## Focus mode: shutters on profiles (future, asked 2026-10-23)

Framing shutters on a profile/ellipsoidal (and a par with barn doors): how
to define and set them in Focus mode is open. An idea to start from: the
triggers pick a side (top, bottom, left, right), then a stick moves that
shutter in and out and turns its angle. Needs: a model for four cuts per
light (in/out, angle), drawing them on the beam's footprint and in 3D, and
what a definition can tell us. Hard; after the freeze.

## Lighting Studio: handles on the plot (asked 2026-10-23)

With the plot unlocked, objects get handles instead of only the editor:
drag a wall's, truss's or pipe's **ends** to lengthen it, **⌥-drag an end**
to rotate it about the other end, and so on for decks and scenery.
**DONE 2026-11-10 (feat/043-plot-handles, docs/design/PLOT_HANDLES.md)**:
pipes get handles, a line's end dragged swings it about the other (snaps
to other ends, a 3° straight detent, Shift 15°, else the grid; ⌥ free),
hover tips on the handles, a locked selection says what holds it.
Open: handles in Front/Side (heights, trims), a boom's or stand's height on
the plan, a plain stretch snapping to an end on its line, keyboard nudge.

## Eos import (docs/design/EOS_IMPORT_DESIGN.md)

- **Phases 1–4 + magic-sheet placement, special circuits and subs as VC
  faders: in the 0.2.2 release candidate (trial/batch7, 2026-10-22).** File ▸ Import takes an Eos USITT ASCII
  export (.asc): the wizard (files, fixture types), the usual picker and
  merge, the cue lists into the Show Tree as tracking lists (one undo
  step). Tried on Branson's Element 2 show (01-30-23 .asc + Magic Sheet
  1, outside the repo: `QLC_EOS_SAMPLE_DIR` runs it in eosimporter_test).
  Left:
  - The magic-sheet calibration dialog (two reference channels → real
    coordinates); today a sheet lands as an uncalibrated layer.
  - BP values, effects, curves, subs' fader/bump behaviour, cue delays and
    links, per-part timing, multi-part fixtures' extra parts: reported,
    not carried.
  - ~~Library gaps: ColorSource Spot / Spot Jr / Cyc RGB modes~~ — done
    (ETC ColorSource Spot jr + CYC definitions, all Spot modes; they match
    Exact now).
  - Augment3d (.esf3d `working.a3d`): his file's is the empty default
    scene; nothing to read until a show has a model.

## Build + Workbench (docs/design/WORKFLOW_DESIGN.md, phases W0–W7)

- **W0–W5 are in the 0.2.2 release candidate (trial/batch7,
  2026-10-22)**: W1 Build tab + Workbench, W2 chasers + Classic, W3 Show
  Tree ↔ Workbench, W4 effect designer (hosted in Build ▸ Effects and the
  docked Workbench), W5 bridge + Upgrade This Show…, view modes. The help
  and the course describe them (docs/rc-022-sweep). Leftovers below; then
  W6 → W7.
- **W1 Build tab + Workbench — leftovers.** It
  carries the P1 outline (feat/programming-outline, never merged) as
  Build ▸ Scenes. Left over / open from W1:
  - A lone scene takes no + Scene / + EFX / + RGB Matrix (a scene is one
    layer); "make a collection of this scene and…" could come later.
  - (Chasers: done in W2, below.)
  - Palettes and Effects sections are today's lists behind the switch; the
    shared Library (P2/W6; **the Library and the command bar are in Build
    since 0.4**, below), the bench (W4) and the effect designer on a
    layer (W4) are to come.
  - Several look rows of one type edit together (done 0.4.7); rows of another kind say so on screen.
  - The Workbench's expansion is remembered per show folder and loaded
    function id.
- **W3 Show Tree ↔ Workbench — leftovers.** `TreeCueStack` (the engine's
  Simple Desk owns the name `CueStack`), docked in place of the tree's
  page; the tree's cue / layer pages lent to the editor pane. Left over:
  - Rows of a cue don't drag (reorder with ▲ ▼; layers between cues: in
    the tree). A layer row's own menu is short (Solo, Release, Remove,
    Show in the tree); the tree's full layer menu (split, make reusable,
    detach…) stays in the tree.
  - + Scene / + EFX put the new layer last (the tree's order), not after
    the selected one.
  - Cue looks (D6) show in the header count, not as rows of their own;
    edit them on the cue's page in the pane.
  - The dock is one per tree; a detached Show Tree window docks the
    Workbench there too (untested on a second monitor).
- **W2 Chasers in the Workbench + Classic — leftovers.** Step walker (`ChaserWalker`,
  `FunctionStack` chaser step), step header + step table, Chaser from
  selection, drops on a chaser, Make own copy (layer / step), Scenes ▸
  Folders | Classic. Left over / open from W2:
  - The chaser's own settings (run order, direction, speed modes) are still
    edited in the stock Chaser editor in the editor pane, and its edits are
    not on the shared history (as in W1).
  - No ⌥↑ / ⌥↓ shortcut for ◀ ▶ yet (a window-wide one would clash with
    the Show Tree); the step table takes ↑ ↓ when it has focus.
  - A scene step takes no + Scene / + EFX (a step plays one function);
    "make this step a collection" could come later.
  - Preview plays the step's function alone, not the chaser running
    through its steps (Play the chaser from VC).
  - Classic folder rename renames that folder for every function type
    filed in it (paths are shared, as in Folders).
  - ~~Retire the Functions window now Classic covers it~~ — done
    (board Q32, feat/retire-functions-window): Window → Functions opens
    Build ▸ Scenes ▸ Classic; every function type, the wizard, the
    startup function and Delete folder are on + Scene ▾ / the outline's
    right-click; sequences edit in the Workbench; Show Tree Open and Edit
    Chase… load there. The Functions window is hidden, not deleted:
    App::setFunctionsWindowShown(bool) is the one switch, for the coming
    view modes (Classic QLC+ shows it).
  - ~~View modes~~ — done (board Q35/Q36, feat/view-modes): View ▸
    Workspace ▸ Classic QLC+ / qlcconsole / Everything, saved per show
    (`View=` on `<Workspace>`); old QLC+ shows open in Classic, the rest
    and new shows in qlcconsole; a hidden tab's jump shows Everything
    with a note; Upgrade This Show… offers qlcconsole once.
- **W6 shared Library + command bar in Build — done (0.4, w6,
  2026-11-01).** The Show Tree's Library is lent to Build (one instance, one
  model, Recent shared); the Command bar runs the registry with a Build
  context (`Towers colour Blue`, `dimmer 50`, `palette …`, `undo`, `?`;
  cue words answer "Show Tree only"). Left over:
  - The Palettes section still shows its own palette tree and Bundles tab
    above the Library; folding them into the Library ("Bundles as a Library
    section") is the rest of P2.
  - A line's new palette (`dimmer 50` made one) is not part of the line's
    undo step; the scene's change is.
  - An effect's `fade` (and its own colour / dimmer) is the cue's: Build
    refuses it and points at the effect designer.
  - The AI Assist `? question` answers here; a plan it proposes needs a cue
    and so is for the Show Tree.
- Then W7.

## Show Manager parity (review 2026-10-29, docs/dev/SHOW_MANAGER_PARITY.md)

Five fixed; the rest, by the doc's numbers:
- **G1 (decide):** chasers on a show run on the show clock -- loop,
  ping-pong, random, backward, beat tempo and infinite holds play unlike
  4.14.4. Trivial: show-clock only Time/SingleShot/Forward chasers (loses
  scrub sync for the rest); medium: honour every mode. Hot path: perf.
- ~~**G2:** an Edit… action that opens the scene and chaser editors~~:
  built (`ShowManager::openFunctionEditor`, the item menu's open action).
- G3 undo of drag-move/resize (snapshot before the change); G4 fade-band
  press rewrites hold/fade modes; G5 timings tool scales all cues; G6
  master lock on every edit; G9 back-to-back clips of one function; G10
  per-ShowFunction track settings; G11 Sequence on a wrong-scene track
  deleted on reload; G12 missing Undo snapshots; G13 mute marks modified.
- Keep unless asked: G7 Delete with nothing selected, G8 M/S order.

## Small fixes and leftovers

- ~~**VC effect controls**~~ — done (feat/031-vc-controls; DONE.md
  2026-10-29). Open: a Speed Dial on an effect parameter; overrides that
  survive a stop; Store as an undo step (palette param edits have none yet).

- ~~**Web access saved with the show** (asked 2026-10-29: "enable
  webserver for a showfile in config and port")~~ — done
  (feat/031-show-webserver; DONE.md 2026-10-29). Open: a real-rig check
  from a tablet on the show VLAN.

- **Left from the RC8 security batch (red team, 2026-10-27):**
  - The QML UI's web access (`webaccess-qml.cpp`) still has the old
    `m_auth && level` checks; qmlui is off, harden it if it's ever built.
  - Web access is plain http: TLS (or a note to put it behind one) if
    anyone asks for it off the show network.

- **Found in the 0.2.2 docs sweep (2026-10-22, docs/rc-022-sweep):**
  - The help shots show Build ▸ Scenes as **Classic**: help-demo.qxw has
    no Show Tree, so it opens on Classic. Give the demo a Show Tree, or
    switch the outline to Folders in `HelpShots`. The Workbench bar's
    **Own copy** button has no number on the Build picture.
  - File ▸ Import's section header is `tr("Fixtures && patch")`: check
    how a section title shows `&&` (and whether macOS menus show section
    titles at all).
  - Not checked: whether the stock Functions tab keeps its own ⌘1–9 keys
    in the Classic and Everything views.

- **Rename a group in place in the Fixtures tree (2026-10-22,
  feat/group-rename-enter): done.** Return/F2 on a group row edits its
  name in the tree, Esc cancels; empty/unchanged names are ignored, as in
  the group editor. Esc now also disarms a fixture/universe row (it used
  to stay editable). Leftover: like every group edit, not on the ⌘Z
  history.

- **⌘N New here (2026-10-22; ⌘N on every tab and ⇧⌘N New show since
  2026-12-23): leftovers.** Run and Simple Desk have nothing to add yet;
  making a group in Fixtures has no key (New Group…).

- **W4 effect designer: follow-ons (2026-10-22)** (feat/w4-effect-designer,
  docs/design/WORKFLOW_DESIGN.md §3.3/§3.4):
  - ~~Host it in the Workbench's editor pane and Build ▸ Effects~~ — done
    (Build ▸ Effects, the docked Workbench's Effect row). Window ▸ Effects
    stays as a shortcut.
  - In context, the layer's old effect keeps playing under the draft. On
    intensity, highest-takes-precedence (HTP) can let it show through;
    Solo shows the draft alone. Muting just that layer's scene while
    designing would need a preview hook in `ShowTreeController`.
  - `pickEffect()` (a command, a test) doesn't add to the browser's
    Recent tab or switch to the effect's tab.
  - The bench's Try on is a menu, not a drop target; the design has groups
    dropped on it.
  - Not yet seen on the real rig (ender / show VLAN): the preview on
    AT-W-ALL and on the XL-450 boxes was checked offscreen only.
- **Workflow W5 leftovers (2026-10-22)** (feat/w5-bridge; design:
  docs/design/WORKFLOW_DESIGN.md §3.5):
  - **Upgrade this show…** built (feat/upgrade-show-menu): File menu +
    banner, chasers and collections with plans, Capture page, one undo
    step, Restore original. Not in it: a collection → **busk look** (§3.7
    lists it; there is no collection-to-look conversion yet), and a
    stand-alone chaser of collections becoming a cue list is what the
    cue-list row already does. The banner's ✕ still lasts only until the
    next show is opened.
  - The open banner is in the Show Tree tab (Build is W1's).
  - Capture into palettes reads Dimmer, Colour (RGB/W/A/UV, CMY, a wheel
    slot), Position (whole degrees) and an unnamed Gobo value. Shutter,
    zoom, prism and effect-mode channels stay in the "(rest)" scene. A
    scene with its own fades isn't offered (most of Sample.qxw's).
  - The originals' "Imported into Show Tree" mark is the list's record
    (`Original` entries) and the folder name, not an attribute on each
    function; the Functions window shows no banner on them yet.
  - Restore original re-points everything firing the list back to the
    chaser, including widgets pointed at the list after the import.

- **Workflow W0 leftovers (2026-10-22)** (feat/w0-seam-fixes, DONE.md;
  design: docs/design/WORKFLOW_DESIGN.md on design/programming-redesign):
  - The blend between scene steps (`ChaserRunner::blendScene()`) covers a
    cue that plays one scene **as it is**. A scene step read into a layer
    (groups + palettes) bakes to a tree scene, which doesn't blend: a
    chaser of such scenes stepping faster than their own fades would still
    differ mid-fade. None of the real shows does this; the dry run would
    show it.
  - The import re-point moves VC buttons, VC Cue Lists, VC sliders
    (playback), speed dials, clocks, audio triggers, Show timelines, the
    main cue list and the cue-list number (W5). XY pads and matrices
    can't hold a chaser. Not covered: input profiles' MSC/OSC by name,
    Scripts that start the chaser by id.
  - The sheet's check is static (as the cues stand); fades and effects
    aren't compared. The dry run (`importARealShow`) still plays both.

- **Definition updates: leftovers (2026-10-21)** (feat/definition-updates,
  DONE.md):
  - On ender, `~/Library/Application Support/QLC+` links to
    `~/Crew/SynologyDrive/QLC+`, which is gone (the folder is now
    `~/Crew/QLC+`). 51 of the 52 legacy links in the user folder lead
    nowhere, so those definitions don't load. Re-point the link (Branson's
    call), then run Fixtures → Definition Updates…: 12 stale copies are
    waiting in the QLC+ folder, including both 36LED copies at 4.12.6.
  - The standalone Fixture Definition Editor doesn't show "older than
    current" yet. It is a separate app; it could reuse
    `FixtureDefUpdates::scan()` for the open file.
  - Undo goes back one update at a time. Older backups stay in
    `.backup/` and are never pruned.

- **Software update: first real-release checks (2026-10-20)**: the updater
  (feat/update-check, docs/features/updates.md) is unit-tested against a
  local fake GitHub and fake apps only. Still to do:
  - When the first release with `SHA256SUMS` is out, update a signed
    /Applications copy end to end, from the previous release.
  - Test a standard (non-admin) account, which should fall back to Open
    Download.
  - Test the Windows silent install (`/S /D=`) and reopen on the Win10 VM.
  - Versions stay plain X.Y.Z; a build learns it is a pre-release from its
    own release's GitHub flag at its first check. Until that check, a
    pre-release build behaves as Stable. A SemVer suffix would also work, but
    it would break NSIS `VIProductVersion "${VERSION}.0"`.
  - `hdiutil attach -mountpoint` warns that it is deprecated on macOS 27, in
    favour of `diskutil image attach`. It still works.

- **Layers panel: a row the plot can't select loses its selection on any
  rebuild (2026-10-15)** — clicking a fixture the plot can't select (stacked
  inside a tower in plan view) now keeps its row selected, but the next
  `MonitorLayersPanel::reload()` re-selects from the plot's (empty)
  selection and clears it. Rebuilds are frequent (a rename, any
  `fixtureChanged`), so renaming T1-W from the list may still drop the row
  afterwards. Found when monitor_test's
  `aLayersRowStaysSelectedWhenThePlotCannotFollow` failed under QPA minimal:
  a queued rebuild landed after the click (the test now settles first).
  Fix: carry the list's own selection across a rebuild for items the plot
  can't hold.

- **macOS dev builds show no app icon (2026-10-15)** — `build/main/qlcconsole`
  is a bare binary, so the bundle's `.icns` never applies, and
  `AppUtil::setApplicationIdentity` deliberately skips the app-wide icon on
  macOS (it would override the `.icns` in a packaged Dock). Could set it only
  when not running from a bundle, if it matters.

## Line targets — leftovers (2026-10-17)

P1–P3 shipped (DONE.md). If wanted
later (docs/design/LINE_TARGET_DESIGN.md P4): Spread on a control-surface fader; a
"breathe" effect sweeping Spread on a speed master; dragging line handles in
the Rig Overview; effects that chase along a line. Also: the target menu's
"Lock Target" is undone by the next plot refresh (locks mirror the layer's).

## Show Tree: questions left from the first build (2026-10-16 to 10-18)

Its build notes are in DONE.md. These were open then and nothing since
says they were settled (the plain-language command line became AI Assist;
Detach, the tracking sheet and the palette-undo items shipped):
- Sub-cues (§10, 27–35): switching production while a list runs; no
  current production by default; a sub-cue's wait from fade-in or start;
  the cue's own fade with sub-cues; Swap's follow rule; Convert / Detach /
  import with sub-cues. The 0.7 sub-cue rework answers some of these.
- Reusable cues (§10, 17–20): what one shares (mode yes, timing no); a
  detached list's shared scenes stay locked until the tree lets go.
- Pan/Tilt with no declared Default: rest at centre (128) as most
  consoles home a mover, or 0 as now? Not changed (it moves real DMX on
  most shipped heads). His "36LED Moving Head" definition marks Pan as the
  fine byte, so Aim can't pan those heads: fix it in the definition.

## Needs the real rig / hardware

- **PlayStation pads: names and the touchpad (built 2026-10-29, board
  Q170, feat/031-pads-voice)** -- tested offscreen with the stub plugin's
  device kind and simulated touch channels only. On ender with the DS4
  (Bluetooth): the map says Cross/Share/Options and draws the touchpad and
  light bar; the Controller test window shows "buttonA · Cross" and the
  touchpadPrimary x/y rows; `ds4probe 20` while dragging one then two
  fingers confirms a lifted finger reads exactly (0, 0) (readTouch()
  takes that as a lift); a one-finger drag across the pad nudges ~4°, two
  fingers up spot the beam down; a firm drag that clicks only says the
  light. Tune touchDegrees()/touchBeamDegrees()/touchFocusSpan() and
  TouchpadGesture::slop()/jitter() on the hardware. A DualSense: "Create".
  Not built (Q170): the headphone jack (part 3, USB-only audio), SF
  Symbols on the map.

- **The voice waits for the selection (built 2026-10-29, board Q171)** --
  tested offscreen with SilentVoice (settle, cut, preempt, the real timer)
  only. On ender with the voice to the headphones: hold RB through 8
  lights and hear only the one you stop on, ~0.4 s after; switch the pad
  off mid-sentence and hear "Controller lost" at once. `say` is killed to
  cut a line: check it stops cleanly, with no click or half-word left on
  the headset feed. Not built (Q171 #12): a haptic tick per step while the
  voice waits.

- **Control Map with a real MIDI controller and OSC (built 2026-10-29,
  feat/031-control-map)** -- tested through the stub plugin only (learn,
  each mode, feedback values sent, save/load). On a controller with LEDs:
  RIG_TEST_PLAN.md section L (Note On/Off per profile, LEDs after reload
  and replug, OSC learn, the show in stock QLC+ 4.14.4).

- **Rig network gate on real networks (built 2026-10-19, feat/rig-network-gate)**
  — tested with a modelled machine (NetworkRoute::setResolverForTest) and
  Art-Net's test sink only; no packet was sent. On ender: with the show's
  rig network 172.18.0.0/20, unplug vlan0 / join another Wi-Fi and confirm
  with tcpdump on en0 that no Art-Net/sACN/ArtPoll leaves (and the footer
  goes red within ~5 s); plug back in and it resumes. Check WLED on the
  show Wi-Fi vs. a laptop whose default route is elsewhere. Also: a VPN
  route to the show network (source on utunN, outside the rig CIDR) is
  *held* by design — decide whether the VPN's own subnet should be listed.

- **Focus mode with a real controller (built 2026-10-18, feat/focus-alignment)**
  — docs/design/FOCUS_MODE_DESIGN.md. Tested offscreen with a stub controller and the
  keyboard only. On the rig with the Xbox pad: View + Menu opens it; the
  bumpers, A/B/X/Y, View/Menu and the D-pad (macOS raw mode now reports it
  as buttons 11–14 -- check the bits on a Series pad, and on an element-mode
  / 360-driver pad that 11–14 really are the D-pad); the right stick and
  triggers after the raw reader's axis reorder (LX LY LT RX RY RT, as the
  profile names them); stick right/up feel on hung, standing and inverted
  heads; 8°/s and 1°/s rates feel right; the offsets land the light on a
  real mark from two references across the stage.
  **Controller map and Use: Controller | Keyboard (2026-10-21,
  feat/focus-controller-map):** that each control on the panel's map lights
  as the real button is pressed (and the D-pad arms the right way round),
  that the stick caps follow the sticks the right way (up is up); that
  unplugging the pad mid-session switches to the keyboard with the note
  and plugging it back offers it (does HID's rescan emit
  configurationChanged on unplug on macOS, and how quickly?); that on
  Keyboard a resting / knocked pad moves nothing.
  **Background input and mappings (2026-10-21,
  fix/controller-background-mapping):** built and tested offscreen only.
  With the real pad, on USB and on Bluetooth: open **Controller test…**,
  press everything once, Save the log -- every row's *Maps to* must be the
  control pressed (it says whether GameController or which report layout
  read it); then in Focus mode switch to another app, let the display
  sleep, lock the screen, sleep the Mac, and let the pad switch itself off
  (15 min) and back on: the stick must keep moving the head behind other
  apps, and after each the pad must work again with no restart (or the
  panel says **Controller paused:** why). Check `pmset -g assertions` shows
  qlcconsole's activity only while Focus mode / a bound follow spot is on.

- **Matrix effects on the XL-450s (built 2026-10-18, feat/matrix-effects)**
  — the fourteen Matrix effects were checked offscreen only (no DMX from
  the laptop). On the rig: each on one box, on all eight as one canvas, in
  the 135ch and 30ch modes, and the white setting's five choices; that the
  head map's RGB/W/RGB/W/RGB rows are the box as built (Grid Probe); and
  how a look on the split TrussC-RGB + TrussC-W groups lays out against
  one group of all 75 heads per box. The second twelve (built 2026-10-21,
  feat/matrix-effects-2: Fire, Starfield, Spiral, Lissajous, Kaleidoscope,
  Bouncing Balls, Fireworks, Scanner, Dissolve, Gradient Sweep, Box VU,
  Image) and the **Each box, staggered** scope too: a GIF on the eight
  boxes (Fit / Fill / Each box), Box VU from the real audio input, and a
  staggered ripple across the rig.

- **Re-check the Oppsk wall-washer readings (2026-10-16)** — the 24 bars in
  DanceHysteria-0.4 carry Full 12.3 A / Half 2.7 / Standby 0.4 (White 6.6,
  R/G/B 2.3) against a definition rated 100 W: at 120 V that is 1.48 kW a
  bar at full and 48 W dark, 9.6 A for the 24 doing nothing. A DC-side or
  whole-chain reading would explain it; re-measure one bar on its mains lead.
  The V-Show PL-4003 definition has no power at all (now guessed at 50 W).

- **Rig test pass** — run `docs/dev/RIG_TEST_PLAN.md`, fix any ❌ (the gate on the
  freeze list).
- **Output trouble reporting, on the rig** (built 2026-10-15, DONE.md)
  — (1) unicast to an address with nothing on it for a few minutes — one
  "not reachable" line per target in the footer and log, no "recovered";
  (2) unplug a node that was answering — "stopped answering" within
  ~9-12 s, back ~6 s after it is plugged in, fixtures respond at once
  (reporting never holds output back); (3) short a DMX run on a node port
  that reports it (or pull the terminator if that trips it) — "DMX output
  short" on that universe's row, gone 10 s after it's cleared; (4) pull
  the console's own cable — "not reachable" within 1-2 s, gone ~30 s after
  it's back; (5) a node on another subnet: confirm it now appears and is
  watched (unicast polls), and that nothing on the show segment minds a
  poll every 3 s; (6) a healthy rig over a long run shows and logs
  nothing; (7) check a merging port no longer reads SHORT DETECTED.
- **WLED on a real device** — Branson tested some 2026-10-11: hit or miss,
  probably the WLED controller rather than the interface; needs more
  testing. Still to do: the live view included;
  effect / palette names read from the device (`/json/eff`, `/json/pal`);
  160 WLED effects ported, written from behaviour (WLED is EUPL -- never
  from FX.cpp): every 1D effect, the 23 sound-reactive 1D ones on the audio
  input; not ported: the 2D ones, Copy Segment, Image, Slow Transition.
  Compare the ports side by side with a real device -- Percent's share
  (intensity/255, from the docs' "% of fill") especially.
- **Control surfaces** — PMJ (OpenDeck) mapping as the show's operating
  surface; the control-surface engine (PMJ + APC40 mk2 + Xbox) was last
  "in progress, at the rig".
- **Fixture Test on an ADJ Focus Spot Three Z** — reported not lighting;
  the code looked right, root cause never confirmed (DONE.md, 2026-09-05).
- **Verify what shipped without a rig check** — DONE.md marks each such
  entry "not yet Branson-verified"; the lists from 2026-09-05 to 2026-09-26
  in particular. **Verified on the rig 2026-10-10/11:** a real step, front
  and top fixtures, with the power management; two-arm moving heads. The
  rest isn't rigged yet.
- **Hardware checks from the Connections work** — see "Connections tab —
  remaining" below (off-segment unicast probe, a hand-declared target
  actually passing DMX, reachability on `ender`).

## Backlog — asked for, not started

- **Signalling system (cue lights / stand-by / go signals to crew, house
  curtain controller)** — Branson, 2026-10-17: "eventually we'll need a
  signaling system". Drapes can now be driven by a curtain fixture
  (feat/drape-curtain; Lighting Studio "Curtains that move"): patching that
  fixture to a curtain motor controller or a DMX relay box is how a real
  curtain gets cued today. Still to come: stand-by/go cue lights for the
  fly floor and the curtain operator, warn/go timing in the show, and a
  house-curtain controller that is more than a channel.

Effects and playback (from Branson, 2026-10-11, in this order; scope each
before building):

1. **The spread layer, with speed masters and Link** — S1 beat clock, S2
   speed masters, S3 spread layer **done** (DONE.md 2026-10-11; demo in
   test-workspaces/speed-spread-demo.qxw). **S4** control-surface
   automapping (a Speed page: masters on faders, taps, beat LEDs; PMJ
   `Favorites` → Tap) is **backlogged until Branson is at the surface**
   (2026-10-12) -- but each master's Tap / Rate / Pause can already be
   mapped by hand (Speed Masters → Inputs..., 2026-10-12), and the masters
   sit in the footer; S4 is the automatic page on top of that. **S5** Ableton Link deferred (GPL licence).
   [SPEED_SPREAD_DESIGN.md](../design/SPEED_SPREAD_DESIGN.md).
2. ~~Field generators sampled at positions, plus fire~~ -- built: the
   effect host hands each script its heads' stage places (Fire Spread,
   Lightning Spread, Color Spread and the rest).
3. ~~Layers, blend modes and masks~~ -- not built, by STRATEGY.md's "not
   built" list (relative / multiply layers).
4. **Beat-quantized Swop** (Swop itself is 0.8, at the top) — GO on the beat is done (a chase or cue list
   holds a GO to the next beat or bar); Swop still lands the instant it's
   pressed.
5. **Keyframe shapes and spatial transitions** — the shape of a move
   between keyframes, and transitions that sweep across the rig spatially
   instead of everything changing at once.

- **Agreed 2026-10-13/15, still open:**
  - **Sub-cues** ([SUBCUES_DESIGN.md](../design/SUBCUES_DESIGN.md)) — P1 (engine)
    and P2 (editor, VC cue list, footer, ⌥⌘↩) shipped in 0.1.0 (DONE.md);
    P3 show control (`/cue/4.2/go`, `/go 4.2`, MSC GO 4.2, `/subgo`,
    `/subback`, LOAD 4.2 on Next) is in 0.2.0. Still to do: P4 step-based
    effects on Sub GO.
  - **Playback timing** (docs/design/PLAYBACK_TIMING_DESIGN.md): P2 fade shapes, P3
    per-chase-step transitions, P4 Swop (0.8; P2 is G3, being built for
    0.7) (P5, the clickable Load chip, is
    built: it opens what loads the engine).
- **Stage and inventory across show files** — keep a stage layout
  (structures, platforms, scenery) and the hardware inventory (fixtures,
  network gear, their patch) outside any one show, and bring them into a
  new show instead of copying a .qlcc and stripping it.
- **Stress test across Mac / Linux / Windows 11** — the 24-hour soak
  runner (`stresstest/soak24/`) now runs on all three (DONE.md 2026-10-16)
  and the second soak ran on 4 hosts (DONE.md). Still missing from the matrix: a real
  Windows 11 machine (only the Windows 10 VM so far), and the new paths at
  full rig (WLED/JSON output, effect runner) with outputs live rather than
  stripped.
- **One object editor** — merge Fixture Properties and "Edit Fixtures in
  Studio" into one: a tree of the object's fixtures by group, add by
  right-click or drag, multi-select → fixture group, distribute / put on
  face. Design options first.
- **Fixture Editor inside the main window** — not started; needs its own
  investigation (DONE.md, "Fixture Editor integration into the main window").
- **Post-freeze:** cue transition 4b (hold-on-miss + release-on-transition);
  "Look" as an assembly unit; pre-positioning / mark cues with a ghost
  visual.
- **Timecode slice 3** — auto-fill the internal latency; **audio
  calibration** — an active loopback self-test.

## Ideas — not started

From the 2026-08 ideas list (DONE.md), still not built:
- **Shareable effect looks**: portable bundles of effect groupings (a
  rolling sweep, a colour pattern) that users can share.
- **More movement shapes / draw-your-own**: draw a custom movement path on
  an XY canvas.
- **Dimmer curve per fixture or channel**: square, cubic and other
  responses in place of linear, per fixture or group, applied when DMX is
  written.

## 🔌 Connections tab — remaining

*(Shipped work moved to [DONE.md](DONE.md), 2026-08-28.)*

- **Hardware verification — status.** Use `build/tools/artnetprobe/artnetprobe`
  (`--selftest` / `--poll <addr>` / `--listen`).
  - ⚠️ **Off-segment unicast probe**: unproven. Every node reachable from this
    host is on a subnet it has an interface on, so it answers broadcast polls
    too and the reply is indistinguishable. Needs a node on a subnet with no
    local interface.
  - ⚠️ **Hand-declared target actually passing DMX**: unproven, and NOT
    testable from one host. Console and probe both bind 6454 with
    `ShareAddress`; broadcast reaches every bound socket but unicast reaches
    exactly one, so the probe cannot see the console's own unicast output.
    Run the probe on a different machine from the console.
- **Patch undo — remaining limits.** `PatchUndo` (engine/src/patchundo.{h,cpp})
  is ONE step deep: a second change discards the first, deliberately, since a
  state two changes stale would restore onto a rig that has moved under it.
  It covers patches and the universe list (add/delete/name/passthrough) from
  all three tabs, but nothing outside the patch — fixtures, functions, scenes.
  Ctrl+Z is scoped to the Connections widget (`Qt::WidgetWithChildrenShortcut`)
  so it cannot promise general undo elsewhere in the app.
- **Reachability probing — verify on `ender`.** Rescan now unicasts an ArtPoll
  at every address believed in but not heard from (hand-declared targets and
  addresses named by `outputIP`), so a node on another subnet can answer. Never
  tested against a real off-segment node. Note it probes only on an explicit
  Rescan, not on the 5 s tick — a live "is it up" indicator would need a
  cadence decision, and continuous unicast polling of every configured node is
  exactly the traffic this has been avoiding.
- **Probing is Art-Net only.** `QLCIOPlugin::probeTarget()` defaults to a
  no-op; nothing else implements it. Fine today, since Art-Net is the only
  plugin with addressable targets at all.

## Deferred / next candidates *(open slices carved out of shipped features)*

- **Build hosts** (checked 2026-12-16): the Pi 5 is measured (perfprec,
  SCHED_FIFO included) and builds the .deb; the ARM char tripwire is live
  (vcxypad_test); the Linux leg runs GCC 14 / Qt 6.8.2 on the Linux host.
  A Pi 4 build host (and a 32-bit armhf build, where `qsizetype` is 32
  bits) is still not set up.

- **Linux: package a way to actually grant SCHED_FIFO (2026-09-02, follow-on
  to the item above; 2026-11-03: Settings ▸ Performance now shows the
  limits.d / setcap commands and the timer reports its policy; the timer
  also takes priority within a smaller rtprio limit. Packaging (postinst
  setcap / bundled limits.d rule) still undecided)** — the DMX timer thread's real-time
  priority request will silently fall back to normal scheduling on a stock
  Linux install (no `CAP_SYS_NICE`, no rtprio limit). Options to weigh:
  `setcap cap_sys_nice=eip` on the installed binary from a `.deb`
  postinst/AppImage hook, vs. documenting a manual `/etc/security/
  limits.d/qlcconsole.conf` rtprio rule (the traditional pro-audio-Linux
  convention, needs the user in a group like `audio`). The `SCHED_FIFO`
  call itself is verified on the Pi 5 (perfprec).

- **TRAP: on Linux, a build-dir run loads NO I/O plugins and silently outputs
  nothing (2026-08-25)** — cost a full 10-minute soak that looked like a clean
  pass. `IOPluginCache::load` resolves via `QLCFile::systemDirectory(PLUGINDIR)`
  (`engine/src/qlcfile.cpp:181`), and on Linux that branch is just
  `dir.setPath(path)` with `PLUGINDIR` a **compile-time absolute**
  (`/usr/lib/qt6/plugins/qlcconsole`, or `qt5` on the Debian 11 box). There is
  no env override. macOS is fine because its branch resolves
  `applicationDirPath()/../PlugIns`, which the build tree mirrors — so this
  bites only on Linux and only when running from `build/` without installing.
  The failure is **silent and looks like success**: every universe logs
  `setOutputPatch - plugin: "None"`, the app runs happily, CPU sits at ~0%, and
  a punctuality soak reports **zero** late events because nothing was ever
  transmitted. Check `grep -c artnet` in the run log, or CPU > 0, before
  believing any Linux throughput/punctuality number.
  Workaround for a build-dir run:
  `sudo mkdir -p $PLUGINDIR && sudo ln -sf ~/git/qlcconsole/build/plugins/*.so $PLUGINDIR/`.
  Worth considering a `QLC_PLUGIN_PATH` env override so test rigs stop needing
  root to run what they just built.

- **Warnings outside the `-Werror` set**: swept 2026-11-06 (0.4.1), all
  fixed but a GCC 14 false positive in `encoderbank_test.cpp`; `-Wshadow`
  never swept.

- **Rig fidelity test not done (OPEN, 2026-08-25)** — throughput was measured
  at the NIC with tcpdump, which proves what the console *transmits* but not
  that a node *accepts* it. Branson has a single 4-universe node available;
  the full rig is in storage. That's the test that would confirm packet
  well-formedness end to end. `docs/dev/RIG_TEST_PLAN.md` as a whole remains
  unexercised.

- **Verify node IP setting (ArtIpProg) on a real node (2026-10-16)** — built on
  `fix/artnet-unconfigured-nodes` (see DONE.md 2026-10-16), tested only against
  a sink. On the rig: a factory-fresh node, Connections → **Rescan** (does it
  appear amber? if not, add the alias the docs give and Rescan again) →
  right-click → **Set node IP address…** → Ask the node, then Apply. Watch
  with `tools/artnetprobe --listen` from another machine if it misbehaves.
  Open: whether the limited-broadcast poll really leaves by the named
  interface on macOS/Windows (IP_PKTINFO), and whether nodes answer
  ArtIpProg from the old or new address (both are accepted).

- **Art-Net node configuration (ArtAddress) — send path built and proven, but
  no node here applies it (2026-08-26)** — `tools/artnet-config.py`
  builds and sends ArtAddress (OpCode 0x6000); the plugin defines
  `ARTNET_ADDRESS` and has never used it. Phase 1 (read/browse) shipped; this
  is the write half.
  Packet correctness is established two ways: the CR041R **acknowledges** a
  short-name write by moving its NodeReport to `0006` (`RcShNameOk`), and OLA
  logs `ArtNet got unknown packet 6000`, i.e. it read the header and opcode and
  simply does not implement ArtAddress.
  **But nothing applies.** Confirmed across a real power cycle of the CR041R:
  the name came back `CR041R_001`, not the value written. This node acks and
  discards -- it is front-panel configured, and its Status1 port-address
  programming-authority bits never say "set by network". OLA has no ArtAddress
  support at all. **Validating that changes stick needs a node that implements
  network programming**; until then the write path stays out of the UI.
  Two protocol notes worth keeping:
  - The **NodeReport code is how a node acknowledges a config write** -- the
    advertised fields may not change even on success, so diffing them is not a
    test. Watch the code (`0006` RcShNameOk, `0007` RcLoNameOk).
  - The NodeReport **counter does not reset on reboot** on this node (8943 →
    31425 → 31733 across a confirmed restart), so it is useless as a power-cycle
    indicator. The report *code* is the reliable signal.
  Also: `NetSwitch`/`SubSwitch`/`SwIn`/`SwOut` are only acted on when bit 7 is
  high (program 7 as `0x87`); `0x00` means "reset to zero" and `0x7f` means
  "leave alone", so `0x7f` -- not `0x00` -- is the safe default for a field you
  do not intend to change.
  **Re-checked 2026-10-26 (Branson cleared writes to the office node): no
  change.** The office converter is still the CR041R (`172.18.2.10`, firmware
  14, MAC 02:4D:48:12:02:0A). A short-name ArtAddress write was acked with
  NodeReport `0006` (RcShNameOk) and discarded -- the name read back
  `CR041R_001`, exactly as in August. Long-name and port-address writes were
  not run this time (the session's tool permissions stopped further writes),
  so nothing needed restoring. Verdict unchanged: **this node cannot validate
  node configuration; keep ArtAddress out of the UI** (it still is -- the
  plugin only defines `ARTNET_ADDRESS`; the UI has ArtIpProg "Set node IP
  address…" only). `tools/artnet-config.py` fixed the same day: Net/SubSwitch
  defaulted to `0x00` ("reset to physical switches") instead of `0x7f`, and its
  before/after diff compared raw name bytes, so the CR041R's stale buffer
  bytes (below) read as "CONFIG CHANGED".
  **CR041R reply quirk found:** its ArtPollReply reuses an uncleared buffer.
  Byte 23 (Status1) is garbage -- 40 polls gave `0x6F` x11, `0x74` x16,
  `0x00` x11, `0xA9` x3 -- and the bytes after the long name's terminator carry
  other packets' text (OLA's NodeReport, `tcp://…` strings, even our own
  ArtAddress `0x7f` bytes). So Status1 on this node means nothing, including
  the RDM bit (set in ~27% of replies, `0x6F`), and the August "flaps between
  0x00 and 0x74" note was the same bug.
  **Steadied in RC4 (Q165-a):** `ArtNetRdmFlag` (plugins/artnet/src) trusts
  the bit only after five agreeing replies with the same Status1, treats a
  Status1 that changes 4+ times in 16 replies as junk ("no RDM" until 64
  calm replies), and takes an ArtTodData reply as proof. A fresh 47-reply
  capture the same day (`00`/`74`/`AD` only, no RDM bit) is in ArtNet_Test.

- **RDM configuration tooling** (2026-08-25, Branson): built for 0.7
  (2026-12-16), see "RDM: find and set up fixtures" under 0.7 and
  docs/design/RDM_DISCOVERY.md on next. The research notes that were here
  are in DONE.md, "Moved from TODO.md (2026-12-20)".

- **Simple Desk sliders have no write-back-to-scene path (PARKED, 2026-08-12)**
  — found while triaging the old `live-edit-4.x` branch: Virtual Console
  sliders/XY-pads already write manual adjustments back into the running
  Scene via `CaptureManager::recordOverride()` (wired from `vcslider.cpp`/
  `vcxypadfixture.cpp`, with the existing capture/undo/diff/store workflow —
  see `LiveCaptureDialog`), but `SimpleDesk` (`ui/src/simpledesk.cpp`) has
  zero `CaptureManager` references — moving a Simple Desk fader doesn't
  persist anywhere. Better path is wiring Simple Desk's
  `slotUniverseSliderValueChanged` into `CaptureManager` rather than
  reviving `live-edit-4.x`'s standalone `LiveEditManager` (undo-less
  direct-write) — confirmed `CaptureManager` isn't just equal plumbing,
  it's strictly *better* than that reference implementation:
  - `LiveEditManager::findMostSignificantScene()` (the "which running Scene
    actually wins when several touch this channel" question) was left as an
    explicit `// TODO: Implement HTP/LTP priority logic` stub —
    `return scenes.first();`, i.e. never solved. `CaptureManager::buildPlan()`
    already solves exactly this: it walks running functions in **start
    order**, so the most-recently-started Scene wins LTP per (fxi, channel) —
    a real, reasoned answer, inherited for free.
  - `CaptureManager::buildPlan()` also already flags **chaser-driven
    channels** (a channel currently under a running Chaser step's Scene) and
    excludes them from capture by default — `LiveEditManager`'s plain
    fader-walk has no equivalent, so a Simple Desk tweak there could point-edit
    a Scene the Chaser immediately overwrites on its next step. Preserve this
    exclusion when wiring Simple Desk in.
  - One piece of `live-edit-4.x` *is* directly reusable regardless: unlike VC
    widgets (pre-bound to a specific function), a Simple Desk slider only
    knows an absolute `(universe, address)` — `LiveEditManager::
    findScenesForChannel()`'s address -> `(fixtureId, channel)` resolution
    via `Doc::fixtureForAddress()` is the correct, already-written way to get
    from "which slider moved" to the `(fxi, channel)` pair
    `CaptureManager::recordOverride()` actually wants.
  - Net effect: Simple Desk gains MORE than `live-edit-4.x` ever had (undo,
    conflict/chaser-driven visibility, save-as-new) for less new code than
    reviving `LiveEditManager` would take.
  Needs its own design/implementation pass, not a quick cherry-pick.

- **Cue transition model — hold-on-miss + release-on-transition (4b; DEFERRED,
  needs rig)** — DECIDED framing: a *missed/skipped* cue is a non-event → hold
  last look (no blackout); a cue that *fires* releases what it replaces (outgoing
  look + its effects fade out) → no dangling. Split confirmed: **fade intensity,
  hold position/colour**. Risky part = the intensity-latch core-mixer work; needs
  a live rig to test, so deferred until Branson has rig time. First verify whether
  the current timeline transition already releases the outgoing look or holds it.
- **Pre-positioning / mark cues + ghost visual + dangle detector** — how big
  consoles do move-in-black. See `docs/design/MOVEINBLACK_DESIGN.md`. Slices **1 + 2 SHIPPED**
  (all rig/visualiser-verify):
  - **1** — `MarkEffect` DMXSource (holds non-intensity, auto-releases on reveal,
    `<Mark>` XML) + Mark/Unmark buttons + dashed-violet monitor ghost.
  - **2a** — `CueOutput`: offline "what would this cue output" (unit-tested).
  - **2b** — `CueLookahead`: next cue + lead time for Chaser & Show.
  - **2c** — `MarkPlanner` + **Auto MIB** toolbar toggle: look-ahead → pre-set
    dark→lit→moving movers, dark-gap gated.
  - **2 persist** — Auto-MIB toggle + dark-gap round-trip (`<MoveInBlack>`) + a
    "s lead" toolbar spinbox. DONE.
  - **3 — dangle detector** — `MarkPlanner::dangleFixtures()` + `dangleFixturesChanged`
    signal, forwarded `ProgrammerController` → App footer chip. DONE (unit-tested,
    engine/test/markplanner). Runs regardless of Auto-MIB being on (manual marks
    dangle too). *Needs rig eyeball to confirm the chip reads right live.*
  - **Q38 — per list / per cue** — show default + cue list Use show's / On /
    Off + per-cue "Don't move in black into this cue" (`mib`, `nomib`,
    `allowmib`; badges; MIB tooltip). DONE (feat/mib-overrides). Lead time
    stays show-wide.
  Still open: **verify CueLookahead timing on a rig** (the dark-gap depends on it);
  **force-mark** per-cue override + dark-move fade. Also: mark "to a
  chosen look"; a monitor context-menu Mark action. *(from the cue-policy discussion)*

## Backlog — not started

### Power by intensity, per circuit (Branson, 2026-10-11, long term) — not started
A fixture can now be held to a maximum draw (its measured profile, the
limiter scaling its output). Take it a step further: control the power on
a whole **circuit** by intensity — keep everything on a circuit under its
breaker by scaling the fixtures on it together, rather than capping each
one on its own. Builds on PowerProfile/PowerModel and the power
distribution (circuits) already in the show.

### App-wide UI zoom, Cmd+/Cmd- (2026-09-03, long-term, not prioritized) — not started
Branson: VS Code-style zoom — Cmd+/Cmd- (and presumably Cmd+0 to reset)
scaling the whole app's fonts *and* icon sizes together, not just one view.
Explicitly deferred — filed for later, not asked for now.

Checked before filing, so the scope is accurate rather than guessed: **no
zoom infrastructure exists app-wide today.** Two views already have their
*own*, local zoom (Show Manager's timeline — a slider + Ctrl+scroll driving
a `timeScale` variable, `ui/src/showmanager/multitrackview.cpp`; Lighting
Studio's 2D view — Shift+scroll + trackpad pinch,
`ui/src/monitor/monitorgraphicsview.cpp`), but neither is wired to Cmd+/
Cmd-, and neither is what "app-wide" means here — a real implementation is
a different, bigger thing than extending either of those.

**Why this is more than "add a keyboard shortcut + scale the font,"
concretely:** `QApplication::setFont()` cascades point size to most widgets
via font-metric-based sizing, which covers a lot for free — but toolbar/
tree icon sizes are hardcoded pixel values scattered across many call
sites (`toolbar->setIconSize(QSize(20, 20))` appears independently in
Fixture Manager, Connections, and other manager toolbars — see this
session's own work touching several of them), not derived from font size
at all, so they would not scale along with text unless each site is
touched (or icon sizing is centralized first — its own small refactor)
and multiplied by the same zoom factor. `resources/qss/default.qss` also
has fixed-pixel padding/margin values that a pure font-size change
wouldn't touch, so some chrome would look increasingly cramped or loose
relative to the scaled text as the zoom level moves away from 100%.

Not scoped further than this — no design doc yet, no decision on whether
to centralize icon-size constants first or handle it site-by-site, no
persisted-setting design (a `workspace/uiZoom` `QSettings` key alongside
the existing theme/tab-label-mode pattern would be the obvious fit). Pick
up with a real audit of every `setIconSize()`/fixed-pixel QSS rule before
estimating effort for real.

### Show lifecycle: Construction / Test-Validate / Run *(2026-08-15, design doc written; "Production" renamed Run 2026-10-16, D1)*
See `docs/design/SHOW_LIFECYCLE_DESIGN.md` — names the three phases a show moves through
(building off-rig → matching Lighting Studio to the real rig → running on the
road) and settles that this is **not** a third `Doc::mode()`; it's the
existing Design/Operate axis crossed with a "connected to real hardware vs.
fully simulated" axis (real, non-Dummy plugin patched **and** not Blind —
Blind turned out to already BE the "disable real output" switch: it silences
every protocol at once and is already Design-only/force-off-in-Operate, see
the doc's 2026-08-15 finding). Follow-ons (checked 2026-12-16: 1 and 2
are built as the footer's readiness chip, "No outputs: preview only"; 4 in
part as Show Review ▸ Before the House Opens…):
3. Decide + build whether Design mode should auto-engage Blind when it
   detects real hardware patched, rather than leaving it opt-in.
4. Turn `docs/dev/RIG_TEST_PLAN.md`'s manual checklist into an actual in-app
   Test/Validate workflow (bigger; own design pass on where it lives).
5. Retroactively tag the rest of this backlog by which phase it serves, to
   sharpen prioritization instead of treating it as one flat list.
