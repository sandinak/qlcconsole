# Console parity: qlcconsole against the major desks

A feature-by-feature check of qlcconsole against the consoles a school or
mid-size show crew is likely to have learned on or will meet in a venue.
It is kept current by a weekly check (see [The weekly check](#the-weekly-check)),
which reads each maker's release notes since the last pass and adds or
moves rows here.

**Last full pass:** 2026-12-27, against main `af439afc` (0.6.x) and next
`e07e6500` (0.7). (First pass 2026-12-20.) **Consoles and versions read:**

| Console | Version read | Release notes |
|---|---|---|
| ETC Eos family (Element, Ion, Gio, Apex) | v3.3.11 (Nov 2026, a patch release) | [Eos v3.3](https://www.etcconnect.com/Explore-Eos-v3-3.aspx), [release notes](https://www.etcconnect.com/WebDocs/Controls/EosFamilyOnlineHelp/en/Content/01_Welcome/Eos_Family_Release_Notes.htm) |
| MA Lighting grandMA3 | 2.5 (Sept 2026; 2.4 and 2.5 notes read 2026-12-27) | [2.5 features](https://help.malighting.com/grandMA3/2.5/HTML/rn_features-2-5.html), [2.4 features](https://help.malighting.com/grandMA3/2.5/HTML/rn_features-2-4.html) |
| ChamSys MagicQ | 1.9.9.1 (1.9.8 and 1.9.9 notes read 2026-12-27) | [1.9.9 change notes](https://docs.chamsys.co.uk/magicq-change-notes/stable/version1-9-9/v1.9.9-change-notes.html), [1.9.8](https://docs.chamsys.co.uk/magicq-change-notes/stable/version1-9-8/v1.9.8-change-notes.html) |
| Obsidian ONYX | 4.32 | [ONYX 4.32](https://www.usitt.org/news/obsidian-releases-onyx-432) |
| Avolites Titan | v19.1 (maintenance) | [Titan 19.1 notes](https://web3.avolites.com/Portals/0/Downloads/ReleaseNotes/TitanSuite/TitanReleaseNotesV19.1.pdf) |
| High End Hog 4 | 4.x (now on ETC's legacy list) | [Hog 4 OS archive](https://www.etcconnect.com/Products/Legacy/Live-Events-High-End-Systems/Consoles/Hog-4-Consoles/Hog-4-OS-Software-Archive.aspx) |

**Scope.** STRATEGY.md says who qlcconsole serves (school and show-choir
crews, teachers, small touring shows, QLC+ 4 users) and who it doesn't
(big-console operators wanting an offline editor for a large rig, media
servers and pixel mapping at scale, multi-operator editing). A desk
feature that only matters at that scale is listed as **out of scope**,
not as a gap. The earlier, smaller list of gaps from the December UX pass
(F-01 to F-09) is in [UX_RULES_PROPOSALS.md](UX_RULES_PROPOSALS.md#parity-gaps-that-are-features-not-rules);
its open rows are folded in below.

**Key:** **Have** = built and documented. **Partly** = the idea is there
but a desk operator will notice something missing. **Gap** = not there.
**Out** = out of scope by STRATEGY.md. "All" in the *who has it* column
means all six desks above.

## Summary

- **Strong already, often ahead of the desks for this audience:** the
  tracking cue list (Track, Cue-only, Block, Update at the source), Move in
  Black, the 3D Rig Overview and 2D plot, stage targets and the aim
  solver, venues and focus calls, hazards with spotters, timecode and
  QLab/OSC/MSC show control, boards that set themselves up, teaching.
- **Effects** are broad (a large preset library, one Spread row with
  axis/direction/wings/blocks, speed masters, beat clock, Runs and At the
  end, per-look fade-in of an effect's depth, scripted effects). The one
  big desk idea missing is **building your own effect from the show's
  palettes** (grandMA3 phasers, Eos step/absolute effects, MagicQ and Hog
  FX, Titan key-frame shapes).
- **Specials** (relays, house and work lights, practicals, haze, flame and
  CO₂, confetti, lasers, fountains, machinery, follow spot) are covered
  more safely than any desk does it. Small gaps only.
- **The four major gaps of the first pass are built on next (0.7):** gels
  and Kelvin matched across mixed fixtures (G1), palette step effects (G2,
  colour palettes; position and beam palettes not yet), fade curves and
  per-look delay (G3), and cue Link/Loop (G4). No new major gap since.
  The medium and small gaps follow them.

## The matrix

### Patch and fixtures

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Patch by selection, address in one go | All | Have | Patch dialog |
| Fixture library + editor | All | Have (online search is the 0.7 fixture-library plan) | Fixture editor; memory fixture-library |
| Out-of-date definitions found and updated | MA3, Eos | Have | Definition updates |
| RDM discovery and setup | All | Partly (0.7 branch, PR #12) | rdm |
| Dimmer curves per channel | All | Have (QLC+ channel modifiers) | Connections |
| Virtual intensity for RGB-only fixtures | All | Partly (0.7, PR #7) | virtual-dimmer |
| MVR / GDTF import of a plot and patch | MA3, Eos (Augment3d), MagicQ, Onyx, Capture | **Gap (G6)** | — |
| MVR export of the patch (for a visualiser or another desk) | MA3 (2.4), MagicQ (1.9.9.1) | **Gap (with G6)** | — |
| See a fixture's modes side by side before patching | MagicQ (1.9.8 View Head Modes), MA3 (2.5 Channel Map) | Partly: Add Fixture lists each mode's channels, one at a time | Add Fixture |
| sACN priority, Art-Net, many universes | All | Have | Connections |
| Sig-Net output | MagicQ (1.9.9) | Gap, low ROI (no school or mid-size node we know of speaks it) | — |
| DMX input merge / passthrough | All | Have | Connections |
| Patch list, labels, paperwork | Eos (via Lightwright), MA3 | Have, ahead | Patch list, Print Labels |
| Import another desk's show | Eos (ASCII), MA3, MagicQ | Have for Eos ASCII; not its effects, links, LTP subs | Coming from Eos |

### Selection, programmer and manual control

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Groups, group folders, head layout | All | Have | Fixture Manager |
| Command line | All | Have (words, not Eos syntax) | Show Tree command line |
| Highlight, Locate, Flash, Park, Solo | All | Have | Build, Show Tree |
| Highlight Next/Back one light at a time | Eos, Hog 4, MA3, MagicQ (per element since 1.9.8) | Partly: the pad and focus calls do it, Build's Highlight doesn't (F-01) | gamepad-remote |
| Lowlight / Rem Dim | Eos, Hog 4, MA3 | **Gap (small, F-02)** | — |
| Sneak (let go of manual values over a time) | Eos, MA3 (Release with time), Hog 4 | **Gap (small, F-05)** | — |
| Fan / spread values across a selection | All (Eos Fan, MA3 MAtricks, Hog Fan) | Partly: Spread/Group/Cross on line aims and effects; no Fan for intensity or colour levels | Line aims |
| Selection tools (odd/even, every Nth, reverse, shuffle) | All (MA3 MAtricks) | Partly | Build |
| Blind editing of a cue while the stage plays another | All (MA3 2.4 adds a whole Preview of sequences) | Partly: Design's Blind mutes the rig; Operate edits are blind | Show Tree Limits |
| Undo history list | MA3 (Oops list), Onyx | **Gap (small, F-03)** | — |
| Query / "why is this on" | Eos (Query, About), MA3 search | Have, ahead | Why is this light on? |
| Recall From / Copy To between cues | Eos, MA3, Hog | Partly: Copy/Paste, Bring a tracked layer into this cue | Show Tree |

### Palettes and colour

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Palettes by kind, referenced from cues | All | Have | The Library |
| Colour picker (HSV/RGB, emitters) | All | Have | Look Editor |
| **Gel picker** (Rosco, Lee, GAM by number) | All | **Built on next (G1, PR #62)** | — |
| **Colour temperature (Kelvin) for whites** | All | **Built on next (G1, PR #62)**; a fixture's own CCT channel not yet | — |
| Colour matched across different LED engines (CIE xy, gamut) | Eos, MA3, Onyx | **Built on next (G1, PR #62)** | — |
| Colour rings and gobos by name | MA3, Onyx | Have | Show Tree |
| Preset filters / recipes | MA3 | Out (scale) | — |

### Cues and cue lists

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Tracking, Cue-only, Block, Update | All | Have | Tracking |
| Record, Record as new cue, renumber | All | Have | Record and duplicate |
| Wait (delay) and auto-follow | All | Have | Tracking |
| Per-look fade in / out (colour snaps, movers glide) | All (Eos IFCB, MA3 per attribute) | Have | Own Times… |
| **Per-look delay** | All | **Have, on next (G3)** | Own Times |
| **Fade curves (S-curve, ease)** | All | **Have, on next (G3)**: PLAYBACK_TIMING_DESIGN.md P2 | Own Times |
| Fixture-by-fixture timing (fan timing) | MA3, Eos, Onyx | Have (Transitions) | Build |
| **Cue Link / Loop (jump to another cue, loop N times)** | All (Eos Link/Loop, Hog Loops and Links, MA3 Goto, MagicQ jump to a cue on another playback) | **Have, on next (G4)** | Link and Loop |
| Part cues | Eos, Onyx | Partly: sub-cues on Sub GO, per-look times | Sub-cues |
| Move in Black / Mark | All | Have, with auto look-ahead | Move in black |
| Preheat | Eos | **Gap (small)** | — |
| Assert / Allfade | Eos, MA3, Hog | Partly: Block covers the start-from-nothing case; no Assert | — |
| Macros fired from a cue | All | Partly: a Script function can be a layer; no recorded command-line macro | — |
| Cue notes, calling script | Eos (notes), MA3 | Have, ahead | Calling script |
| Skip a cue, needs-work marks | Onyx (4.32 skip cues), MagicQ | Have | Skipping cues |
| Tracking sheet (cues × channels) | All | **Gap (small)**: listed in Show Tree "Later" | — |

### Playback

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| GO, Back, Sub GO, Pause, Stop | All | Have | Run tab |
| Faders / executors / subs | All | Have (Virtual Console, boards, pages) | Control Surfaces |
| Grand Master, Blackout, group masters | All | Have | Group masters |
| Flash | All | Have | VC buttons, hits |
| **Swop (solo-flash: everything else's intensity out)** | All | **Gap (G5)**; designed as P4, not built | — |
| LTP / exclusive / inhibitive subs | Eos, MA3, Hog | Partly: group masters; LTP and exclusive subs aren't imported | — |
| Manual crossfade (A/B fader, rate) | All | Partly: VC cue list crossfader | — |
| GO on the beat | MA3, Onyx, MagicQ | Have | Playback timing P1 |
| Hits for busking | All | Have | Hits |
| Named screen layouts recalled in one key | MagicQ, Onyx, MA3, Eos | **Gap (small, F-04)** | — |

### Effects

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Waveform effects on dimmer, colour, position, beam | All | Have (large library, browser, designer) | effects.md |
| Spread across heads: direction, wings, blocks/groups | All (MA3 MAtricks, Eos groups, MagicQ spread) | Have, plus spread by stage position and around a target | effects.md Spread |
| Speed masters, tap tempo, BPM, MIDI clock | All | Have | Speed masters, On the beat |
| Live audio tempo | MA3 (BPM analysis improved in 2.3), MagicQ, Onyx | Have (external beat from audio pulls the clock) | On the beat |
| Effect fades in and out (entry / exit) | All | Have (an effect's depth comes up over its fade-in) | Scene PaletteFade |
| Run once / N times, hold or release at the end | Eos, MA3, MagicQ (1.9.8 One to Four Shot; the cue waits for it) | Have | How many times it runs |
| Effect size and rate on a fader | All | Have | Effect controls on the VC |
| **Build an effect from the show's palettes (steps or a wave between 2+ palettes, per-step time and spread)** | All (MA3 phasers and 2.4 recipes, Eos step and absolute effects, MagicQ FX from palettes and 1.9.8 PosDimCol, Hog FX, Titan key-frame shapes, Onyx FX) | **Partly, on next (G2)**: Palette Steps / Step Between chases colour palettes (Step, Fade, Wave, Spread); position and beam palettes not yet | effects.md Step Between |
| Relative effects round the current value | All | Have (movement effects play round the look's position) | effects.md |
| An effect with its own gobo, prism or rotation rows | MA3, Eos | Partly (gobo chase, iris and zoom pulses; Limits says no gobo/prism rows on an effect) | Show Tree Limits |
| Pixel effects on matrices, images and GIFs | All | Have | Matrix effects |
| Video or media mapped onto pixels | MagicQ, MA3, Titan, Onyx | Out (STRATEGY: pixel mapping at scale) | — |
| Fizzle / sparkle layered on a pixel effect | MagicQ 1.9.7 | Partly (matrix effects have their own sparkle and edge settings) | Matrix effects |
| Write your own effect | MA3 (Lua), Titan | Have (scripted effects) | Writing your own |
| WLED's own effects | — | Have, ahead | WLED |
| Reusable effect shapes and multi-step recipes | MA3 (2.4 shape pool, phaser recipes) | Partly: effect palettes and the designer's saved effects; no shared shape pool | effects.md |

### Specials (relays, practicals, atmospherics, SFX)

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Relays / non-dim circuits | All | Have (Switch output rule) | Output rules |
| House, work and backstage lights outside the Grand Master and Blackout | Eos (GM exempt), MA3 | Have | Output rules |
| Practicals drawn and patched as set pieces | — | Have | Lighting Studio |
| Haze and fog | All (as fixtures) | Have, with Running hazards that arm first | Behaves as |
| Flame, CO₂, confetti that fire only while held | — (desks rely on the SFX controller) | Have, ahead (Burst hazards, spotters on phones) | Hazards and spotters |
| Lasers, foggers, relays only from a running show | — | Have, ahead (Show only rule, laser power class) | Show only output |
| Laser show control (Pangolin Beyond / ILDA) | MA3, Hog, Onyx (by DMX or Art-Net to Beyond) | Have as DMX fixtures; no direct Beyond link (out) | — |
| Machinery (curtain, winch, turntable) only from a run | — | Have | Behaves as Machinery |
| Fountains | — | Have | Lighting Studio |
| Follow spot run by a person | Eos (Augment3d + tracking), MA3 | Have (pad sticks, floor follow) | The follow spot |
| Tracking systems (PSN, BlackTrax, zactrack) | MA3, Eos, MagicQ | Gap; floor follow phase 3 is the 0.7 candidate (out of scope at desk scale) | followspot-floor |
| **Haze top-up timer (N seconds every M minutes)** | All, by macro or effect | **Gap (small)** | — |
| Strobes and blinders as their own kind | All | Have (strobe cells; blinders as fixtures) | Fixture Manager |

### Show control and time

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| MIDI, MSC, OSC, QLab in and out | All | Have | Show control |
| MTC and LTC timecode | All | Have | Following timecode |
| Art-Net timecode in | MagicQ, MA3, Eos | Have | Following timecode |
| Timeline against a song | MA3 (timecode shows), Onyx, MagicQ | Have, ahead (tempo maps, sections, rehearse) | Timeline |
| **Real-time clock / scheduled events** (a time of day, sunset) | All (Eos RTC, MA3 Agenda, MagicQ and Onyx schedulers) | **Gap (small)**: schools use it for house light presets | — |
| Stream Deck / Companion | All | Have | Stream Deck |

### Visualising and paperwork

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| 3D visualiser | Eos (Augment3d), MA3, MagicQ (MagicVis), Onyx | Have, ahead for theatre (haze, gobos, line of sight) | Rig Overview |
| 2D plan / magic sheets with live levels | Eos (magic sheets), Onyx (2D plan) | Have (Lighting Studio); custom buttons live on the VC | Lighting Studio |
| Focus tools and reports | Eos (Augment3d focus) | Have, ahead | Focus and venues |
| Print the plot | — | Have | Print the plot |
| Gels shown as they look under tungsten | MagicQ (1.9.8 visualiser) | Have, on next: a gel's colour is its colour over tungsten, matched on each light's LEDs (G1) | build.md Gels |

### System

| Feature | Who has it | qlcconsole | Where |
|---|---|---|---|
| Offline editor / runs on a laptop | All | Have (it is the laptop) | — |
| Phone / tablet remote | All (iRFR, MA3 app) | Have | Phone Run page |
| **A hot-spare second laptop that follows the show** | All (Eos backup, MA3 session, MagicQ, Onyx) | **Gap (owner call, G7)**: STRATEGY rules out a backup *desk for large rigs*, not a spare laptop for one show | — |
| Multi-user editing, partitions | Eos, MA3 | Out (STRATEGY) | — |
| Device health reporting | Eos 3.3 | Partly (readiness footer, Show Review; the remote OLA node check on 0.7) | Readiness footer |

## The gaps, ranked

Each one says what it attaches to (STRATEGY.md guardrails: no new
top-level model or tab) and has an ROI line. **Major** means a student or
a visiting operator from any of the six desks will look for it in the
first week.

| # | Gap | Size | Attaches to | ROI |
|---|---|---|---|---|
| **G1** | **Built on next (PR #62).** **Gels and Kelvin**: pick Rosco/Lee/GAM by number or a white by Kelvin, and get the nearest match on each fixture's own emitters (RGB, RGBW, RGBA, CMY, wheel) | Major | Look Editor's Colour, colour palettes, the command line (`colour R80`, `colour 3200K`) | High. Designers and teachers spec colour as gels; schools run mixed conventional and LED rigs. Every desk has it. A gel table (published RGB/xy per swatch) plus the existing colour-to-emitter code; no new model. |
| **G2** | **Built on next for colour palettes (Step Between).** **Palette step effects**: an effect that steps or waves between two or more of the show's palettes (colour, position, beam), with per-step time, fade and the existing Spread row | Major | The effect designer (a new effect kind), effect palettes | High for busking and choir shows: "chase these three colours across the risers" without a chaser per colour. Uses the existing Spread, speed masters and Runs. |
| **G3** | **Built on next.** **Fade curves and per-look delay**: S-curve / ease in / ease out on a cue or look, and a delay beside the per-look fade (colour waits 2 s, then fades) | Major | Own Times…, cue page, FadeChannel (designed as P2) | Medium-high. Theatre crossfades with movers look mechanical without it; per-look delay is how every desk writes a sunrise. Engine change in the hot path, so `hotpath_test` and `make perf` matter. |
| **G4** | **Built on next.** **Cue Link / Loop**: a cue that goes on to another cue number, and a loop that runs a range N times or until GO | Major | Cue page's Follow row, the command line (`link 12`, `loop 3`) | Medium. Pre-show loops, scene-change loops and choir vamps; Eos and Hog teach it in level 1. |
| G5 | Swop (solo flash) on a hit or board key | Medium | Hits, VC buttons (designed as P4) | Medium for busking, small build. |
| G6 | MVR import (plot and patch from Vectorworks, Capture, MA3, Eos), and export (MA3 2.4, MagicQ 1.9.9.1 export the patch) | Medium | Lighting Studio, Import into a show | Medium: mid-size shows get an MVR from the designer; schools rarely. Big parser job. |
| G7 | Hot-spare laptop that follows the running show | Owner call | Run tab, Connections | Safety for a real show; STRATEGY needs an explicit yes. |
| S1 | Lowlight / Rem Dim (F-02) | Small | Highlight | |
| S2 | Sneak (F-05) | Small | Release, Overrides chip | Teaching value. |
| S3 | Undo history list (F-03) | Small | Shared undo stack | |
| S4 | Named screen layouts (F-04) | Small | Workspace views | |
| S5 | Highlight Next/Back in Build (F-01) | Small | Build's Highlight | The pad already does it. |
| S6 | Fan levels across a selection | Small | Look Editor, command line (`dimmer 20 thru 80`) | |
| S7 | Gobo / prism rows on an effect | Small | Effect designer | Already in Show Tree Limits. |
| S8 | Haze top-up timer | Small | Running hazards | |
| S9 | Real-time clock events | Small | Show control | School assemblies, house lights. |
| S10 | Preheat, Assert | Small | Cue page | Rarely asked for. |

## The weekly check

A scheduled task runs this check once a week, on this thread. Each run:

1. Reads each console's release notes (the table at the top) for versions
   newer than the ones recorded here.
2. Reads what landed on `main` and `next` since the last pass (CHANGELOG,
   TODO.md) and moves any row it closes from Gap to Have.
3. Adds a row for each new desk feature this audience would look for, and
   ranks it with the same ROI line.
4. Opens a docs PR with the changes. A new **major** gap is also added to
   TODO.md's 0.7 candidates and reported in the thread; nothing is built
   without the owner's yes.
