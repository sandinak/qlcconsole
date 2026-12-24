# Hazards and spotters: one workflow

Status: **decided** (2026-12-03, board Q406-Q412; see [Decisions](#decisions-2026-12-03),
which override the proposal below where they differ). **H1 built** on
`feat/053-hazard-h1`.
**H3's hazard type rows are retired in 0.7** (his ask 2026-12-23: "It should be
fixture definition predicated in all cases"): no new row can be made; an older
show's rows still count, and Show Review's FIX-29 moves each onto its fixtures
([HAZARD_MARKS.md](HAZARD_MARKS.md)).
Builds on [HAZARD_SPOTTERS.md](HAZARD_SPOTTERS.md) (Q403), board Q350-Q353,
Q402, Q404, and [SURFACE_PAGES.md](SURFACE_PAGES.md).

His words after trying it on dink (2026-12-03): *"wait, we configure the
hazards on [the Desk Set-Up of a] console? … hazards and spotters are
configured per show file; hazards are identified by fixture type … with a
risk profile; spotters for hazards are given names and configured in a
spotters menu item?; hazard cues then require spotters configured for them to
fire? or do we do it by fixture?; spotter status can be configured to
elements on a console (pads on Launchpad, grid on P-1M, etc.). Regardless
this workflow needs cleanup and consistency."*

## 0. The proposal in one screen

1. **Everything about the show's hazards is the show's**, edited in one
   per-show place: **File ▸ Show Settings ▸ Hazards** (a new tab of an
   existing dialog; no new menu item). It holds the hazard **types** (risk
   profile), the **spotters** (named people), who spots what, and the phone
   set-up (web access, PIN, a QR per spotter).
2. **Hazard → fixture type → unit.** A type's risk profile (kind, Burst limit,
   clearance, needs a spotter, notes) is set once per show for every unit of
   that type; **Behaves as** in Fixture Properties stays the per-unit
   override; the guess stays the fallback.
3. **Assignment by fixture, shown on the cue.** A Burst hazard has one
   spotter; a cue needs the spotters of the hazards it fires (derived, never
   typed). The cue's Hazards line names them; nothing per cue can drift.
4. **Every Burst hazard has a named spotter.** "Hazard hold (this desk)"
   stops being a pseudo-spotter: a spotter holds **from a phone** or **from
   this computer's Hazard hold key**. The show says *who* and *how*; the
   computer says only *which physical key*.
5. **Spotter status on a board**: a lamp-only board job, **Spotter status ▸
   N**, given from the map like any job (saved with the show), plus **Put the
   spotters on this board** to fill a free block in one click. On the P1-M
   the 4×4 grid shows name + state word; on pads (Launchpad, APC mini) a
   colour *and* a blink pattern, with printed key labels. Colour never alone.
6. **Desk Set-Up keeps only this computer's keys** (Hazard hold, arm, kill);
   its spotter table goes, replaced by one line and a button to the show's
   Hazards tab.

---

## 1. What exists (main @ adc470a79)

| Piece | Where it is set | Stored | Code / help |
|---|---|---|---|
| **Behaves as** (Light / Machinery / One-shot / Switch / Hazard Burst / Hazard Running) | Fixture Properties; guess from definition, name, plot symbol | **show** (per unit, `Fixture::behaviourSetting()`) | `engine/src/fixture.h:723`, `engine/src/fixturerest.h:57-94`; fixture-manager.md "Behaves as"; Q350, Q351 |
| **Laser class** | fixture editor ▸ Physical (type) or Fixture Properties (unit) | **definition** (travels in a .qlcc) + **show** | `engine/src/qlcphysical.h:216`; FIX-21 |
| Hazard kind guess (Burst vs Running) | none: from the name / definition words | derived | `FixtureRest::guessHazardKind()` |
| Arming rules (Burst = deadman, Running = arm until kill; disarmed on open; skipped, never late) | — | — | `engine/src/outputrulekeeper.h:346-470`; Q352, Q353 |
| Standby call, READY / REFUSED / CUT | — | — | Q402; Run tab `ui/src/cuerunner.cpp:637-700` |
| **Spotter may resume**, **Burst limit** | Show Tree ▸ cue ▸ Timing | **show** (per cue) | `engine/src/showtreemodel.h:350-359`; Q402, Q404 |
| **Hazard hold / arm / kill** keys | Desk Set-Up ▸ Hazards, or Connections ▸ Control surfaces ▸ Hazards | **computer** (QSettings, by device) | `engine/src/deskrecord.h`; `HazardFastPath` |
| **Spotters** (name per Burst hazard, ≤ 15) | **Desk Set-Up ▸ Hazards** "Spotters — one per hazard" table | **show** (`<Spotter Fixture Name>` in `OutputRuleSettings`, `outputrulekeeper.cpp:404`) | `ui/src/desksetuppanel.cpp:208-233`; Q403 |
| Spotter phone page `/spotter` | the phone | — | `webaccess/src/webaccessspotter.h:33` |
| Web access on, reachable | Connections ▸ Devices ▸ Show control & sync ▸ Web access | **show** | `ui/src/showcontrolsyncpage.cpp:574-589` |
| PIN | File ▸ Show Settings ▸ PIN | **show** | `ui/src/showsettingsdialog.cpp:142` |
| Run tab Hazards box (call + a line per hazard), footer chip | — | — | `cuerunner.cpp:637`; button *Set Up Hazard Buttons…* opens Desk Set-Up |
| Show Review | — | — | FIX-20 (set by hand), 21 (laser as light), **22** (no hold/arm/kill *on this computer*, spotter past 15, no PIN), 23 (list), 24 (effect on a hazard), 25 (Burst tracks on); `engine/src/showreviewchecks.cpp:1120-1175` |
| Board lamps | Control Map jobs (saved with the show), lamp states Off / Standby / Running / Held / Stopped | **show** | `engine/src/controlmap.h:124`, `:180` |
| Board pages | Pages row on the map, **Design only** (Operate releases to the show) | **computer** | SURFACE_PAGES.md; control-surfaces.md "Pages" |
| P1-M touchscreen | panels SHIFT, TRACK, F1-F8 (10 of 16) with jobs; labels are iMap's, qlcconsole writes none | layout file | `resources/inputprofiles/layouts/iCON-P1-M.layout.json` (`jobs`) |

**What is inconsistent** (what he hit on dink):

- **Per-show data in a per-computer window.** The spotter table is saved with
  the show but edited in Desk Set-Up, the window that is otherwise *this
  computer's* GO / Back / STOP / GM. The Run tab's button to it says *Hazard
  Buttons*, and the panel's own heading has to say *(saved with the show)*.
- **Three places for one show's hazard set-up**: Fixture Properties (kind,
  laser class), Desk Set-Up (spotters), Connections ▸ Devices (web access) +
  Show Settings (PIN). The phone path alone crosses three dialogs.
- **"Hazard hold (this desk)" is both a key and a person.** A hazard is given
  to a spotter's name *or* to a physical key; FIX-22 then blocks a show that
  is complete on paper because this laptop has no key learned.
- **Spotters exist only through their hazards** (the list is the set of names
  typed into hazard rows): no spotter without a hazard, rename = retype each
  row, a typo makes a second spotter (N7 in HAZARD_SPOTTERS.md).
- **No type level.** Kind is per unit or guessed from words; four CO₂ jets of
  one type are four decisions. Only the laser class lives on the type.
- **Running hazards have no person**: one desk-wide Arm, no LSO by name.
- **No presence**: nothing says whether a spotter's phone is there until a
  call goes unanswered.

## 2. Where hazards are defined: type → unit → show

| Level | Holds | Edited in |
|---|---|---|
| **Type** (a definition used in this show) | **Kind** (Burst / Running / not a hazard), **Burst limit** default (10 s), **Clearance** (a length, through `MeasurementUnits`, never a bare unit), **Needs a spotter** (Burst: always; Running: off for haze, on for a 3R+ laser = an LSO), **Notes** (permit, PPE, fuel) | Show Settings ▸ Hazards ▸ **Types**: one row per hazard type in the rig; *Add a type…* for one guessed as a light |
| **Unit** | **Behaves as** override (exists), laser class override (exists), **Spotter** | Fixture Properties; the Fixtures list's **Spotter** column (shown once the show has a hazard) |
| **Cue** | Burst limit override, Spotter may resume (exist); **Needs:** the spotters, derived | Show Tree ▸ cue ▸ Timing (exists); the cue's Hazards line |

- The type row is stored in the show (keyed by maker + model + mode, like the
  .qlcc's own copy of the definition), so it needs no trip to the fixture
  editor and a bundled definition stays read-only. The definition's laser
  class stays where it is and fills the type row's kind.
- The guess (name words) is used only for a type with no row; Show Review
  FIX-23 offers **Confirm** to turn a guessed type into a row.
- Resolution order, one function (`FixtureRest::behaviour()`): unit override
  → type row → laser class → guess. "Once a hazard, a hazard" stays.

## 3. Spotters: named people, per show

**One home: Show Settings ▸ Hazards ▸ Spotters.** A list: **Name**, **Holds
with** (*Phone* | *This computer's Hazard hold key*), **Hazards** (ticks, or
the count), **Phone** (a QR, and its state). *Add*, *Rename*, *Remove*.
Each spotter gets a stable id, so a rename keeps holds and assignments.

- **Assignment by fixture** (today's model, kept): a Burst hazard has exactly
  one spotter; give several hazards one spotter for a group. Assign from
  either side, the same data: tick hazards on the spotter's row, or pick the
  spotter in Fixture Properties / the Spotter column (several fixtures at
  once). A **new** name is typed only in the list, never in a hazard's box
  (no typo-spotters).
- **What a cue needs to fire**: each Burst hazard it fires needs *its*
  spotter's hold, pressed after the standby call and held at the GO; each
  Running hazard needs to be armed (by the desk's Hazard arm, or its LSO's
  phone if Q-HW6 says so). The cue shows it: *Hazards: CO2 SL (SL pyro), Flame
  SR (SR pyro) · haze (armed)*. Not typed per cue (Q-HW3).
- **New show / first hazard**: Behaves-as → Hazard creates one spotter,
  **Spotter**, holding with *This computer's Hazard hold key*, and gives it
  every Burst hazard. The single-spotter show needs no visit to the list.
- **Why not a menu item** (his "a spotters menu item?"): the rule is a flat
  menu, and every other per-show setting already lives in File ▸ Show
  Settings. To be findable without explanation, every hazard surface opens
  the tab directly: the footer **Hazards** chip, the Run tab's Hazards box
  (**Spotters…**), each FIX-22 fix, Fixture Properties' Spotter box
  (**Edit spotters…**), and the Desk Set-Up Hazards tab's one line.
- **Per computer, only the keys**: Desk Set-Up ▸ Hazards keeps Hazard hold,
  arm, kill (Learn…). Its heading: *This computer's hazard keys. Who spots
  what is the show's: Show Settings ▸ Hazards.* FIX-22 splits: *show
  incomplete* (a Burst with no spotter: error) vs *this computer cannot
  hold* (a key-spotter and no Hazard hold learned here: blocker in Operate
  only, with **Learn…**).

## 4. The phone path, end to end

On the Spotters tab, a **Phones** block:

1. **Let spotters hold from their phones** (one tick). It turns on web
   access for this show and **reachable from the network** (the same two
   switches as Connections ▸ Devices ▸ Web access, saved with the show) and,
   with no PIN, asks for one there and then (*Set PIN…*). No PIN, no tick.
2. **Network**: the address the QRs use, picked from this computer's
   interfaces (*Show network: 172.18.2.10* ▾), remembered **per computer**;
   a single interface shows no choice.
3. **Each spotter's QR** (and *Print spotter cards…*: name, QR, their hazards,
   the call words). The QR opens `/spotter?s=<id>`: the phone lands on that
   spotter, asks the PIN once, and is paired. A spotter's row then says
   *Phone: connected (iPhone, 12 s)*.

So: tick, PIN, scan. The page and its fail-safe (lease, NO LINK, one phone
per spotter, lift and press again) are unchanged. Kill on the phone is Q-HW7.

## 5. Spotter status on boards

**States** (one status source: a small `SpotterStatus` read model beside
`OutputRuleKeeper`, fed by the keeper and the web layer's presence; the Run
tab, footer, phone and lamps all read it):

| State | Means | P1-M panel: LED · line 2 | Pads (RGB): colour · pattern |
|---|---|---|---|
| **No phone** | no phone paired / key spotter with no key here | off · `NO PHONE` | dark (red **fast flash** if a cue on standby needs them) |
| **Safe** (disarmed) | present, not holding, nothing called | off · `SAFE` | green · steady |
| **Standby** | the call is out, not held | flash · `STANDBY` | amber · slow pulse |
| **Ready** (armed) | held after the call | on · `READY` | yellow · steady |
| **Refused** | held before the call | flash · `LET GO` | red/white · alternate |
| **Active** | their hazard is out now | on · `ACTIVE` | red · steady |
| **Cut** | let go mid-cue or at the limit | off · `CUT` | white · dim |
| **Armed** (an LSO, Q-HW6) | their Running hazard armed | on · `ARMED` | yellow · steady |

**The binding**: a board job **Spotter status ▸ N** (spotter N in the list
order), lamp-only: a press does nothing but name the spotter and state in the
footer. Never a hold: the operator's board is not a spotter's control.
Saved with the show like every job (the spotters are the show's), so it
works in **Operate** (pages are Design-only and would not). **Put the spotters
on this board** on the map fills the first free block in order and says
which.

**P1-M (his studiolive-midi-controller work as the model).** The 4×4 grid is
iMap's touchscreen; each panel is a Mackie note, lit by note-on (0 off,
127 on, 1 flash), and its two 8-character lines are written over **Port 4**
in iMap's own SysEx (`F0 1D 03 10 07 26 44 <seq> 0A …`, a style byte then
two lines; style 1-3 one line, 4-7 two), replayed on every attach because
the P1-M forgets at power-off, paced 10 ms a message
(`icon-p1m-labels.ts`). qlcconsole writes no labels today; this ports that
writer. Proposed **Spotters** grid page:

```
| SL pyro | SR pyro | Flame   | Confetti|   line 1: name
| READY   | STANDBY | SAFE    | NO PHONE|   line 2: state word
|  LSO    | (13-15 on the next grid page) |
| ARMED   |         |         |         |
| Haze    | HAZARD  |  Cues   |  Run    |   row 4: arm state,
| DISARMED|  KILL   |  page   | ALL RDY?|   Kill, back, summary
```

Rows 1-3 = spotters 1-12 (13-15 on a second grid page); row 4 = the Running
hazards' arm state, **Hazard kill** (allowed anywhere: Kill "may be
anything"), back to the cue panels, and a summary (*3/4 READY*). Labels
change only on a state change, debounced to 2 a second; the LED carries the
fast part: off = not holding, flash = needs a hand (standby, let go), on =
holding or out. Whether the style byte also sets the panel colour is unmeasured:
a bench step, and the words alone must be enough.

**Launchpad, APC mini mk2** (RGB pads, no labels): one pad per spotter
along a row or column; the colour from the table plus a distinct pattern per
state (the board's own flash/pulse where it has them, e.g. Launchpad MK2's
flash and pulse channels; else the app blinks), and their names on the
printed key labels (Print Key Labels exists). The map and legend card name
them too. A board whose lights are only on/off (`lampsOnOff`) uses the P1-M
LED column.

## 6. Migration and what stays per computer

| Today | After |
|---|---|
| `<Spotter Fixture Name>` per hazard | read into the spotter list (ids made from names); written **both** ways so an older build still reads its assignments |
| Hazards left on *Hazard hold (this desk)* | a spotter **Spotter** with *Holds with: this computer's Hazard hold key*; written with no `<Spotter>` for older builds (they fall back to the desk key, as now) |
| Desk Set-Up ▸ Hazards spotter table | removed; a line + **Open the show's spotters…** |
| FIX-22 *no Hazard hold on this computer* | split as §3 |
| Kind per unit or guessed | type rows offered from FIX-23 (**Confirm**); no change until confirmed |

**Stays per computer**: which physical key is this desk's Hazard hold / arm /
kill (DeskRecord); the network interface the QRs use; which board page set a
board uses. **Per show**: types, spotters, assignments, how each spotter
holds, phones on, PIN, status jobs on a board. **Per cue**: Burst limit,
Spotter may resume.

## 7. Phases, size, ROI

| Phase | What | Size | ROI |
|---|---|---|---|
| **H1 One home** | Show Settings ▸ Hazards: spotter list with ids, assign both ways, *Holds with*, Desk Set-Up trimmed, Run tab / chip / FIX-22 links, migration, help + course note | M (~4 d) | Value 5, Fit 5, Effort 4, Risk M → **5.0** |
| **H2 Phone path** | the Phones block (one tick, PIN, interface, QR `?s=id`), presence, *Phone: connected*, spotter cards | S-M (~3 d) | 5 × 5 ÷ 3 × 0.8 → **6.7** |
| **H3 Types** | per-show type rows (kind, limit, clearance via units, LSO, notes), resolution order, FIX-23 Confirm | M (~3 d) | 4 × 5 ÷ 3 × 0.8 → **5.3** |
| **H4 Status on boards** | `SpotterStatus`, job **Spotter status ▸ N**, *Put the spotters on this board*, pad colours + patterns, key labels | M (~3 d) | 4 × 5 ÷ 3 × 0.8 → **5.3** |
| **H5 P1-M grid** | the Port 4 label writer, the Spotters grid page, bench | M (~3 d, + bench) | 3 × 4 ÷ 3 × 0.6 → **2.4** |

Tests each fail on old code: `outputrulekeeper_test` (rename keeps a hold,
old XML round-trip), `showreview_test` (FIX-22 split), `showsettings_test`
(the tab), `spotterstatus_test` (state per keeper event, presence lapse),
`controlmap_test` (status job lamp in Operate), surface simulator for the
P1-M label write and pad patterns.

## 8. Dry or Live (2026-12-24)

His ask, 2026-12-23: "some things when they fire in rehearsal are expensive
( confetti cannon ) .. so you'd want to have the ability to test to a point to
validate workflow .. but not actually fire the device?"; "the dry or live is
defaults and can be overridden .. but not spotting".

- `OutputRuleKeeper::startsAs(fixture, mode)`: saved in the show
  (`<HazardStarts Fixture Rehearsal Operate>`, only where set). Defaults:
  Design dry; Rehearsal dry for a Burst, Live for a Running one; Operate Live.
  A word it can't read is dry.
- `setFiringNow()`: over it for the moment, in Rehearsal and Operate. Gone at
  every change of mode and show; never saved.
- Dry is decided in one place, `applyHazards()`: nothing is laid over the safe
  layer. Calls, presses, grants, spans and limits run as they do Live, so a dry
  run rehearses the real thing.
- Dry to Live, by any road (switched, set on the page, another mode, another
  kind of hazard): `settleFiringLocked()` strips its grant, its reach, its
  press and its call. Nothing reached or pressed before fires it. An arm stays:
  it covers all of that spotter's hazards.
- `hazardOutput()` and `hazardLive()` are what really goes out;
  `hazardDryOutput()` is what would.
- Alerts: `firingAlert()`. FIRES FOR REAL in Rehearsal when it, or its kind,
  starts dry; DRY RUN in Operate. None for one that can't fire anyway (parked,
  no spotter, locked out).

## Decisions (2026-12-03)

His answers on the board; where they differ from §0-§7, these win.

- **Q406 (Q-HW1) A.** One **Hazards** tab in **File ▸ Show Settings**,
  per show, opened from the footer hazard chip, the Run tab's hazard
  box, Fixture Properties and Show Review's FIX-22. No new menu item.
  **Desk Set-Up keeps only this computer's keys** (which physical
  control is this desk's Hazard hold / arm / kill).
- **Q407 (Q-HW2) C.** The hazard type's risk profile: the definition's
  as a default, the show's row wins. **Phase H3** — not built in H1.
- **Q408 + Q409 (Q-HW3, Q-HW4)**, his words: *"spotters for a hazard are
  cumulative: if just the board op is identified, that's all that's
  needed, but if the board op and spotters 1 and 3 are on the list then
  all three have to arm"*. So each hazard has a **list** of spotters,
  not one (this replaces §3's "a Burst hazard has exactly one spotter");
  **all** on its list must hold (Burst) / arm (Running); a cue needs the
  union of the lists of the hazards it fires, shown on the cue.
- **Q410 (Q-HW5).** The phone path (one tick, PIN, interface, QR
  `?s=id`, presence) is **phase H2** — not built in H1, and H1 must not
  block it (the phone page follows a spotter by id).
- **Q411 (Q-HW6)**, his words: *"a spotter CAN be the operator at the
  board OR someone on a phone -- doesn't have to be just the board"*. The
  **Board operator** is a built-in spotter entry whose hold is this
  computer's Hazard hold key (and arm its Hazard arm key), usable on
  Burst and Running lists alike; any other spotter holds and arms from
  their phone. (This replaces §3's per-spotter "Holds with" choice.)
- **Q412 (Q-HW7) A.** A **KILL** on every spotter page, PIN-unlocked like
  HOLD.

**How H1 reads them** (interpretations, for the review):

- *Unmapped never fires*: a hazard whose list is empty, or names a
  spotter with no hold (past the 15th, or an id the show no longer has),
  never fires — never falls back to this desk's Hazard hold. A hazard
  with no list of its own (every show before H1, and a hazard just made
  one) is the Board operator's alone. Removing a spotter takes them off
  every list; a list left empty says *NO SPOTTER: never fires, in any mode* and
  FIX-22 errors.
- *Running from a phone*: a phone spotter on a Running hazard's list arms
  it with an **ARM** toggle on their page (a lease like the hold's: the
  phone lost is a disarm). Disarming takes back what their arm let on,
  so arming again fires only from the next cue that sets it (as after a
  Kill). Q-HW6's "a type says needs an LSO" is H3's.
- *Reassignment*: a rename (and a new order) keeps every hold. A spotter
  added or removed, or any list changed, disarms every hazard; a hold
  still down is then REFUSED at the next call until lifted and pressed.
- *Older builds*: a list of one named spotter is written as that name
  (as before); the Board operator alone writes nothing (as before); a
  list of several, or none, writes one name no spotter has (**All of:
  Board operator + SL pyro**, **(no spotter: never fires)**), so a build
  before H1 needs a phone to hold that name on purpose and never fires
  it on its desk's Hazard hold alone.
- *Holds*: a named spotter keeps the hold slot (1-15) they were given
  while they are in the show; the first 15 in list order have one, so a
  show loaded with more is repaired by removing spotters.

**After the safety review of ca6c766a5:**

- *Leases are each phone's own*: a hold's lease is renewed only by the
  phone that holds, an arm's only by the phone that armed.
- *Older builds' words read back*: the placeholder names a build before H1
  is given are written untranslated and read back as the list (or as no
  spotter), never as a person a phone could pick. A name may not hold
  " + " or start with "All of:".
- *Names*: unique in any case; "Board operator" is reserved. A loaded
  case-duplicate or a person called "Board operator" gets "(2)", keeping
  their id and hazards. A phone's pick prefers the exact name.
- *Kill*: every Kill (the input thread's too) is counted; a step reached
  before one grants nothing after it, whatever a phone still said. And the
  input thread's Kill shuts every fire gate (a `veto` every hold and arm
  gate reads) until the main thread's Kill has let every phone go, so a
  step reached in between opens nothing either (re-review R1).
- *A fixture removed keeps its list*: put back with the same id (a venue
  switched away and back, a sidecar imported) it needs whom it needed,
  never the Board operator alone. Lists are saved for fixtures in the
  show and for a venue's house fixtures switched away (their ids kept,
  re-review R2).
- *Stale edits*: Show Settings edits the plan it copied; a plan copied
  before a later change is refused, and a window opened read-only (in
  Operate) applies nothing. A window whose Hazards tab was not edited
  applies its other tabs and leaves the spotters alone. After another
  show opens, a phone finds its spotter again by the exact name only.
- **Q418 A** (2026-12-03): an older build must not open a show whose
  spotter lists it cannot honour. 0.5.x reads no file version at all
  (App::loadXML reads only Creator/Name; unknown elements are skipped);
  the only thing it refuses is a root element that is not `Workspace`.
- **The premise, corrected** (safety review of Q419 C, X1): released
  0.5.0-0.5.2 have **no hazard arming at all** -- every hazard plays its
  cue there, ungated, with no hold, arm or spotter; they ignore
  `<OutputRuleSettings>` entirely. Only development builds between
  0d334c301 (2026-11-26) and H1 arm a Running hazard from the desk alone.
- **Q419 C** (2026-12-03, built): a show some hazard of which older
  builds cannot honour is saved with the root
  `<ShowWorkspace MinVersion="0.5.3">` (same DOCTYPE, same children),
  which 0.5.x refuses ("Workspace node not found"). The rule is one
  function, `OutputRuleKeeper::olderBuildsMustNotOpen()`.
- **Q421 B** (2026-12-03, built): that rule is **any hazard, Burst or
  Running, whose spotter list is not exactly the Board operator alone** --
  a phone or LSO list, a mixed list, an empty list -- and a venue's house
  fixture switched away with such a list. A hazard left on the Board
  operator alone keeps `<Workspace>`, so 0.5.0-0.5.2 still open such a show
  and play its hazards ungated: the first Save of a session that writes a
  show with hazards on `<Workspace>` says "qlcconsole 0.5.2 and older open
  this show and play its hazards on their cues with no hold or arm.", and
  Show Review (FIX-22) notes it when cues fire hazards.
  (`kEveryHazardKeepsOlderBuildsOut`, every hazard whatever its list, stays
  off.) This build, the web editor (which
  writes back the root it read) and every engine reader take both roots.
  The first save onto the new root says so once; a .qxw on it says QLC+ 4
  can't open it; Show Review (FIX-22) notes it.
- **MinVersion, from now on**: every build reads the root's `MinVersion`
  and refuses, before the open show is cleared, a show naming a release
  above its own (QLCCONSOLE_VERSION) or one it can't read (fails closed).
  Release versions only, no build ids. File ▸ Open, recent files, startup
  (said in the notice bar), a web-access upload and Import check it;
  venue and configuration import and `--review` read only parts of a show
  and don't. A show on the newer root writes the release that first reads
  it, never above the writer's own (so a development build before the
  VERSION bump opens what it wrote).

**How H3 reads them** (built on `feat/053-hazard-h3`; interpretations,
for the review). Safety rule: a type row never lets anything fire with
fewer protections than without it.

- *Order*: the unit's Behaves as → its type's row → the definition's
  default (laser class, definition type, name: the guess)
  (`FixtureRest::behaviour()` / `defaultBehaviour()`). Rows live in the
  keeper, keyed maker + model + mode; a generic definition has no type.
- *The one pin* (fourth review): whenever a row stops applying to a unit
  as it did -- removed, loosened by an edit, the unit's definition or mode
  changed, an away copy read again without its mode -- the unit keeps every
  protection of that row it would lose, as its own: its kind (Behaves as,
  in the show and in every venue's stored copy, the venues file written at
  once; an unwritable one refuses the change, the rows as they were), the
  Burst limit and the LSO (the unit's own `<HazardKeep>` in its `<Fixture>`,
  so it travels with the unit: a duplicate, a paste, an import, a remap, a
  venue's stored copy, a renumbering; deleted with it, back with its undo),
  each copy only ever tightened. An unwritable venues file refuses a row
  change; a mode change cannot be refused, so the show's unit is pinned,
  the copies kept pinned in memory and written on the next save, and it is
  said. Shown on the unit's hazard row with **Clear Kept Protections…**
  (Design only, the show's PIN, disarms, logged, one undo step). Only Confirm's
  undo lets its own row's units go back to what they were; every other
  unit is pinned as always. Units added later follow the row as it is.
- *Kind*: Burst or Running only. "Not a hazard" is no row; Remove leaves
  the units hazards, set by hand, patched or not and a venue's house units
  switched away too (pinned in the venue's own copy): a unit that loses
  its row is pinned to its kind whenever it would come out looser (no
  hazard, or a Burst becoming Running). A unit whose type keeps a row is
  what the row says. A pin of a house unit goes into every venue's stored
  copy (a practice's source too) and the venues file is written at once.
  A unit whose definition or mode changes, leaving its row, is pinned the
  same way. Confirm's undo takes back only its own row, pinning nothing,
  once, and is refused when that row was edited since. A row CAN make a
  unit guessed as Burst run as Running (the show's row wins, Q407 C): that
  is a loosening the LD chose, so Show Review warns (FIX-23 *"…'s row makes
  N unit(s) guessed as Burst run as Running: they no longer need a hold"*).
- *Confirm* (FIX-23) is a per-finding Fix, never Fix All Safe or a Fix over
  several rows (every FIX-2x / safety fix is excluded from bulk). It is
  offered only when every unit of the type not set by hand is guessed the
  same kind (guesses are per unit: a relay pack's "Hazer" and "Flame bar"),
  a venue's away house units counted too;
  otherwise it is refused, saying which units run and which burst. A new
  row (Confirm or Add a Type) is a Burst when any unit is guessed one.
- *Burst limit*: a cap. The effective limit is the shorter of the cue's and
  the type's; "the cue's" (0) is the default, so a new row never changes a
  cue's limit. A fractional `LimitMs` loads rounded down; one below the
  shortest (0, unreadable) loads as the shortest. `Lso` is on unless plainly off (0/false/no/off).
- *Needs a spotter / LSO*: Burst always needs its list (as H1); for a
  Running type, *Needs an LSO* means a spotter besides the Board operator
  on the unit's list, else it never fires (FIX-22 error). New rows for a
  3R+ laser have it on (Confirm included: said in its result).
- *Clearance*: millimetres in the show (`ClearanceMm`), a LengthSpinBox in
  Settings ▸ Units; informative (the hazard's row, FIX-23), gates nothing.
- *Spotter lists* stay per unit, untouched by any row change.
- *Greyed values* (a Burst limit on a Running row, an LSO on a Burst row)
  are kept, not cleared, and still apply to units set by hand to the other
  kind; the tab says so when the kind changes.
- *Older builds*: `olderBuildsMustNotOpen()` also holds a hazard whose row
  makes this build stricter than one that reads no rows (a hazard only the
  row makes, Running guessed but Burst by the row, an LSO, a type limit).
  A confirm-only row keeps `<Workspace>`. A venue's house fixture switched
  away is checked against the rows too, not only its list.
- *Unreadable values* load stricter, never looser: an unknown kind is a
  Burst, a too-short limit the shortest, a bad clearance none.

**Still open** (H4, H5 and the order; the proposal stands until answered):

- **Q-HW8. Spotter status on a board: how is it bound?**
  (A) a lamp-only job **Spotter status ▸ N** saved with the show, plus *Put
  the spotters on this board* *(recommended: works in Operate)* · (B) a
  built-in "Spotters" page per board type (per computer; pages are
  Design-only today, so it would need an Operate exception) · (C) both.
- **Q-HW9. Which states does a status pad show?**
  (A) every state of §5 (no phone, safe, standby, ready, refused, firing, cut,
  armed for an LSO) *(recommended: the same words as the phone and Run
  tab)* · (B) his three: not logged in, disarmed, armed · (C) (B) plus
  standby.
- **Q-HW10. The P1-M grid.**
  (A) qlcconsole writes its own grid labels over Port 4 on attach (ported
  from studiolive-midi-controller) with a Spotters grid page *(recommended)*
  · (B) LEDs only on iMap's labels; names on a printed card · (C) not the
  P1-M; pads boards only.
- **Q-HW11. Order.**
  (A) H1 → H2 → H4 → H3 → H5 *(recommended: fixes what he hit first)* ·
  (B) H1 → H3 → H2 → H4 → H5 · (C) H1 + H2 only now, the rest later.

**ROI**: H1-H4 together ~13 days, Value 5, Fit 5 (attaches to Show Settings,
Fixture Properties, the Show Tree cue, Control Map jobs, the phone page; no
new tab or menu item), Risk M → **ROI ≈ 1.5 overall, ≥ 5 per phase**; H5
2.4 (hardware bench).
