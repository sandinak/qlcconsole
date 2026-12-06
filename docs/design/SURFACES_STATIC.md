# Surfaces S3: static controls per computer

Status: **decided** (2026-12-04: board Q431-Q436, below), being built as
S3a-S3c on `feat/053-surfaces-s3`. Roadmap item **surf-s3-static**, *Surfaces S3: static
controls per computer* (L, target 0.5.4, after surf-s2-types).

Read with [CONTROL_SCOPES.md](CONTROL_SCOPES.md) (§1 the two layers, §10
the S1-S5 plan, decisions Q305-Q324),
[CONTROL_SURFACES_EVAL.md](CONTROL_SURFACES_EVAL.md) (§6: phase D, *This
computer's desk*, built for February instead of the full S3),
[SURFACES_CONFIG_HOME_2026-12-04.md](SURFACES_CONFIG_HOME_2026-12-04.md)
(everything a board does is set up in **File ▸ Control Surfaces…**) and
the help, [control-surfaces.md](../features/control-surfaces.md) (*This
computer's desk*, *Surface types*, *What a control can do*, *A board is set
up when you plug it in*). Code read on `origin/main` `b98293e77`.
Its sibling for the show's own controls is
`CONTROL_MAP_PLACES.md` (on docs/053-ctlmap-surfaces-design).

## Decisions (2026-12-04)

His board answers to §9's SS1-SS5 and SS8 (Q431-Q436). They override the
body where they differ; the body below is updated to match.

| Q | Was | Answer |
|---|---|---|
| **Q431** | SS1 Which jobs become this computer's | **A.** The console jobs -- Blackout, Blind, Sub GO, Next / Previous song, Fade and stop, Clear the selection, Edit Live Store, Tap N, Effect speed N, Effect size, Timeline Cycle -- belong to this computer. Group jobs (Flash a group N, a group's level N) and triggers stay the show's. |
| **Q432** | SS2 How a job given on the map knows where it is kept | **A.** By its kind, labelled on the map *this computer* / *this show*; no per-click choice. |
| **Q433** | SS3 Old shows that carry console jobs | **B (not the note's recommendation).** When an old show that carries console jobs opens, it **offers** to move them to this computer, asking first: **Move / Not Now / Never for this show**. *Not Now* keeps the old rule (§2.4): the same job on the same control fires once; a clash is blocked and listed (Q309). Moving is **one undo step**. The show file changes only when it is saved after a move. |
| **Q434** | SS4 Do new shows still get console jobs written into them | **A.** No: only group jobs are seeded into a show. The STOP / GM / GO fallbacks (Q314) stay. |
| **Q435** | SS5 One source for a type's static controls | **A.** The input profile's `<Role>` (S2); `layout.json` only draws (and seeds the show's group strips). |
| **Q436** | SS8 Who may change this computer's console jobs at Student level | **A.** The show's PIN, like every desk change (Q319). |

SS6 (the computer-owned line) and SS7 (the encoder bank per computer) were
not asked: both stay LATER (S3d, S3e).

**After the safety review (2026-12-05)**, which overrides §2.3, §2.4 and §2.5
where they differ: page keys always win (a console job there is refused on
every path, and one a page set or an import brings there is kept but off,
never fired, and listed); a console job never takes the show's Virtual
Console Grand Master input; Move leaves as the show's any job whose key also
has another show trigger at any place (Q296), and its Undo takes off only
the Move's own entries; a board plugged in during Operate gets its console
keys back in Design; a board with **no drawing** is never seeded on a
connect (the Q318 bench is not confirmed): its Boards page offers **Use Its
Desk Roles…** (GO, Back, GM; never STOP), naming any control the show uses
(the Control Map, a Virtual Console widget, the show's GM input).

Safety, for every phase: never two actions on one press; the emergency
stop, Hazard hold / arm / kill, Shift and the page keys are never moved or
taken; a console job moved to this computer keeps working for an armed Pad
Run or a board in Operate with no gap (the move takes the show's copy off
only after this computer's copy is live, in one step).

---

## 0. Where it stands

His rule (2026-11-24): *"static controls are the same for each surface
type ... the static mapping is per computer; configurable controls are per
show file."* The roadmap line for S3 lists five pieces. Three are built,
by the February route (phase D of the evaluation, Q322) rather than the
way CONTROL_SCOPES §10 first drew them:

| S3 piece (roadmap) | Built? | Where |
|---|---|---|
| Enable a surface by identity on this computer | **Yes** | `SurfaceAutoPatch` sets a known board up when plugged in, remembered per computer; `ControllerJobs::deskIdentityFor()` |
| Static roles live in every show | **Yes, for GO, Back, STOP, Grand Master and Hazard Hold / Arm / Kill** | `DeskRecord` (QSettings, by device identity); seeded from the board's layout `"roles"` (`seedDefaults()`); Desk Roles and Hazards tabs |
| Static owner + refusal (Q309) | **Yes** | owner kind `Desk` in `ControlOwners`; `InputOutputMap::setStaticControls()` keeps every show listener off a desk control; a show trigger there is kept, blocked, listed |
| Old shows (Q308, replaced by Q314 / Q315) | **Yes** | the show keeps its own stop, GM and GO as fallbacks; both stops live |
| Computer-owned input line (Q305) | **No, on purpose** | Q322: through the show's own patch until after February; the red *Desk not patched: Patch It* chip covers it |

What is **not** static yet, and is what S3 now means:

1. **Every other console job is the show's.** Blackout, Blind, Sub GO,
   Next / Previous song, Fade and stop, Clear the selection, Edit Live
   Store, Tap N, Effect speed N, Effect size and Timeline Cycle are Control
   Map jobs (Q355) **saved in the show**. A board's layout seeds its
   default jobs **into each show** the first time the board is set up there
   (`ControlMap::seedBoardJobs()`, the iCON P1-M's and X-Touch's 8 console
   keys each) and records them as `<BoardJob>`. Open last week's show on
   another computer, or a show made before the board arrived, and the keys
   are different or missing. Q306 decided these are static roles (its
   step B), and nothing has moved them.
2. **Two sources say what a type's static controls are.** S2 put `<Role>`
   in the input profile (`.qxi`: PMJ, APC minis, LPD8s, FaderPort 2,
   X-Touch, fader boxes); the drawing's `layout.json` has its own
   `"roles"` (GO, Back, STOP, GM, with `seed`) and `"jobs"`. The desk seeds
   from `layout.json` only, so the APC mini's and fader boxes' `.qxi` roles
   are, in the help's words, *"written down for the desk to use, which a
   later version does"* (S2's open note: *data-only till S3*).
3. **The desk's Grand Master does not read S2's declared facts** (motor or
   not); S2's note lists it open.
4. **The computer-owned line** (Q305) is still the "after February" item.
5. **Design editing** (Q306 step C: the encoder bank) is still the show's;
   pages are already this computer's.

## 1. The problem, in his terms

*The operator with a P1-M.* "F1 is Blackout, F5 is Next Song. On my show.
On the lab show I opened from a student, F1 does nothing -- or it is
something the student set." The P1-M's eight F keys are furniture: they
should be the same in every show on this desk, as GO and the Grand Master
already are.

*The teacher with six laptops.* "I set the desks up once, exported the desk
file, imported it on each laptop. GO, Back, STOP and GM came across.
Blackout and Blind did not: they are in whatever show is open." Export /
Import (`.qlcdesk`) carries only the desk roles.

*The student who builds a show on the APC mini at home and plays it on the
lab's FaderPort 2.* Today the show carries the APC mini's console keys into
a lab where nothing is on those notes, and the FaderPort's own keys are not
there unless the FaderPort was seeded into this show. Per show, this kind
of control is always wrong somewhere.

*Anyone adding a board type* (Make a Surface, S4): "I marked Blackout on
this key in the profile editor; why doesn't it do it?" Because the desk
reads the other file.

## 2. Proposal

### 2.1 Two kinds of job, decided by the job, not by a checkbox

Every job a control can be given (Q355's list) is either about **the
console** or about **the show**:

| Kind | Jobs | Kept | Why |
|---|---|---|---|
| **This computer's** (static) | GO, Back, STOP, Grand Master, Hazard Hold / Arm / Kill (built); **Blackout, Blind, Sub GO, Next / Previous song, Fade and stop (Shift+), Clear the selection (Shift+), Edit Live Store, Tap N, Effect speed N, Effect size, Timeline Cycle, the page keys** | QSettings, by the board's identity (as `DeskRecord` now) | they act on the console; they mean the same in every show |
| **The show's** (assigned) | scenes, effects, cue lists, cues, hits (triggers, by place); **Flash a group N, A group's level N** (fixture groups are the show's); the encoder bank (for now, §2.6); VC inputs, channel groups | the show file (`<ControlMap>`) | they name things of one show |

The person never picks which: **giving a job on the board's map** (File ▸
Control Surfaces… ▸ Boards, a click on a control, the job list) keeps it
where its kind says. The map says it, under the job, in the words the desk
already uses: *"F1 · Blackout · this computer"*, *"F9 · Flash Truss · this
show"*. (Open question SS2 offers a per-click choice instead.)

Speed masters are numbered in every show (*Tap 1*, *Speed 1*), so Tap N and
Effect speed N are console jobs; if a show has fewer masters the job does
nothing and the lamp is dark, as today.

### 2.2 Where they are kept: the desk record grows a table per board

`DeskRecord` keeps one binding per **role** (one GO per computer, with the
cut-over when boards change). Console jobs are different: two boards may
each have a Blackout key, and each board type has its own. So:

- **Roles** (GO, Back, STOP, GM, the hazard three): unchanged, one each.
- **Board jobs** (new): per board identity, a list of *control -> job*.
  Filled from the board type's defaults the first time the board is set up
  on this computer (as `seedDefaults()` does for roles, once per identity;
  a job cleared afterwards stays cleared), and from the map's job list.

Both are in the same QSettings group and the same `.qlcdesk` export, which
gets a version 2 (a version 1 file still imports: roles only). Teaching /
Student level: a change asks for the show's PIN (Q319), as every desk
change does.

The dispatch point is unchanged: every control in the table joins
`setStaticControls()`, so a VC widget, the show's GM input, a channel
group, a speed master's own input and the encoder bank never hear it, and a
show trigger on it is kept, not armed, listed as blocked (Q309). The
`ControlOwners` owner kind `Desk` names the job (*"this computer's
Blackout"*).

**Runs through** the existing `ControlMap` job code (`controlmapjobs.cpp`:
`jobLamp()`, the Shift guard, the Blackout key guard, Fade and stop's
seconds): a static job becomes a run-time binding the map holds but never
saves, exactly as the desk's GO and Back are (`deskLamps()`). One lamp
writer, one Shift rule, one Board Log.

### 2.3 One source for a type's static controls

The type's **input profile** (`.qxi`, S2's `<Role>`) is the one place a
type says *"this control is Blackout / GO / the Grand Master"*. It is the
QLC+ format, the profile editor already edits it (*This profile is a
surface type*, *Role*), and Make a Surface (S4) writes it.

- `layout.json` keeps **how the board is drawn** (and its strips, Shift,
  chords, ratings, pages), and its `"roles"` / `"jobs"` for the boards that
  have no `.qxi` roles yet move into their `.qxi` (APC40 mkII, APC64,
  MaizeDMX, iCON P1-M; the X-Touch already has a `.qxi` with roles). A gate
  test fails when a layout still names a role or console job.
- `seedDefaults()` and the new job seeding read the profile's roles
  (`QLCInputChannel` role) through one function.
- The group jobs a layout seeds (the P1-M's and X-Touch's faders 1-8 = the
  first eight groups, MUTE = their Flash) stay `layout.json` **job seeds
  into the show**, as today: they name the show's groups.
- The APC mini's and the fader boxes' roles go **live** (the help's *"which
  a later version does"*), after their bench check (Q318).
- The desk's Grand Master reads the declared fader fact: a motor GM is sent
  the master's level on load, replug and wake (as the P1-M is today by
  hand), a plain one waits to pick up (Q316, unchanged).

### 2.4 Shows that already carry console jobs

Every show touched by 0.5.2 / 0.5.3 with a P1-M or X-Touch, or given jobs on
a map, holds console jobs as `<Trigger Target="Blackout" …>` and
`<BoardJob …>`. Nothing in the file changes by itself (Q308's rule: the file
never changes by itself). **When such a show opens, it offers to move them
(Q433 B, §2.5).** Until they are moved (*Not Now*, *Never for this show*, or
a job that could not move), each one is one of:

| The show's console job is on... | It does | Said |
|---|---|---|
| a control where this computer has **the same job** | nothing extra (the computer's acts; one press, one Blackout) | nothing |
| a control where this computer has **another job or role** | kept in the show, not armed (Q309) | Who has it now: *"F1: Blind (this show) is blocked here: this computer's F1 is Blackout"* |
| a control this computer gives **nothing** | works, as the show's (a fallback, as Q314 does for STOP, GM and GO) | the map says *"this show"* |

New shows stop receiving console jobs (Q434): `seedBoardJobs()` seeds only
the group jobs into the show; the console jobs go to this computer's table.
STOP, GM and GO fallbacks are written into new shows as today (Q314).

### 2.5 Moving a show's console jobs to this computer (Q433 B)

When a show opens that holds console jobs on a board's controls (not a
computer key: those stay the show's), and the person has not said *Never*
for that show on this computer, one window asks:

> *This show keeps 8 console jobs (Blackout, Blind, Sub GO...) for its
> iCON P1-M. They now belong to this computer, so they work in every show.
> Move them to this computer?*  **Move** · **Not Now** · **Never for This Show**

- **Move**: the show's PIN first, where it has one and the desk is locked
  (Q436, Q319). Each job goes into this computer's table on the same
  control of the same board (by its identity), then the show's copy is taken
  off: one press keeps doing one thing all the way through, so an armed Pad
  Run or a board in Operate sees no gap. A job this computer cannot take
  (its control is a role's, Shift, a page key, the stop chord; or this
  computer has another job there) stays in the show and is named. The
  show is marked modified: **the file changes only when it is saved**.
  **One undo step** (the window's *Undo*, or File ▸ Control Surfaces… ▸
  Desk Roles ▸ *Undo the Move*) puts the show's copies back and this
  computer's table as it was.
- **Not Now**: nothing changes; the §2.4 rule holds. Asked again the next
  time the show opens.
- **Never for This Show**: as Not Now, and this computer does not ask again
  for that show file (kept in this computer's settings, never in the show).

(The note's first proposal, a button on the board's page with no prompt at
load, is replaced by this offer.)

### 2.6 What stays as it is

- **The computer-owned line** (Q305): not in this slice (open question
  SS6). The desk keeps reaching the program through the show's own patch,
  with Patch It.
- **The encoder bank** (Q306 C): the show's, and while on it wins its board
  over the pages (as today). Its move to this computer is S3's last,
  optional phase (open question SS7).
- **Companion** (Q312): its own static layout on its computer.
- **Game pads**: already this computer's (`ControllerJobs`, Pad Run);
  nothing changes.

### 2.7 What the operator sees

- **Boards tab**, a board's map: each control's job, and *this computer* or
  *this show* in its tooltip and legend (the map already has a static /
  this show / free legend from S1; static now covers the console jobs).
- **Desk Roles tab**: the roles as now, then one fold per board, **Console
  jobs on APC40 mkII (8)**, each row *Key · Job · where it stands* with
  *Clear*; Learn stays on the map (one place to give a job). *Undo the
  Move* while a move made this session can be undone. The tab's height stays within a
  1024x640 screen (the folds start closed).
- **The surfaces chip and Board Log**: a console job that did not land
  (its control is another role's, the board has no Shift for a Shift+ job)
  is a Board Log line at set-up, as the roles' are (`noteWhatWaits()`).
- **Show Review**, *This computer*: one line per board, *"APC40 mkII: 8
  console jobs, all live"*, or what is not live and why.
- **Export / Import**: carries the jobs.

## 3. Per computer and per show

| Thing | Per computer (QSettings) | Per show (file) |
|---|---|---|
| A board set up (patch remembered), its identity | yes | its universe patch is the show's |
| GO, Back, STOP, Grand Master, Hazard Hold / Arm / Kill | yes (built) | the show's STOP, GM, GO as fallbacks (Q314) |
| Blackout, Blind, Sub GO, Next / Prev song, Fade and stop, Clear selection, Edit Live Store, Tap N, Effect speed N, Effect size, Timeline Cycle | **yes (S3)** | old shows' copies kept, used only where the computer has none (§2.4) |
| Page sets, the page on now | yes (built) | a show's choice of page set is remembered and offered (built) |
| Flash a group N, A group's level N, the P1-M's / X-Touch's group strips and bank | no | yes |
| Triggers on scenes, effects, cue lists, cues, hits, with their places | no | yes |
| Encoder bank | no (until SS7) | yes |
| VC inputs, channel groups, speed masters' own inputs | no | yes |
| Stop needs Shift per board (Q392) | the board's | the show's word per board, as today |
| The type's static controls (which key is what) | the profile (`.qxi`), shipped or the user's copy | no |

## 4. Safety

- **The emergency stop does not move and loses nothing.** STOP is a desk
  role and the show's own stop stays live (Q315); no console job can be
  given a STOP control or a stop-chord key (the type's rules, enforced by
  the profile editor's save check and by the map). A console job never
  becomes ALL OFF.
- **Never on the Hazard keys, GO, Back, the Grand Master, Shift or page
  keys.** The map's job list refuses a control another role has, as today;
  a type whose profile puts a console job on a role's control is refused
  at save (*"Blackout and GO on one key"*). Shift stays the Shift.
- **Two controls for the dangerous ones**, unchanged: Fade and stop and
  Clear the selection need the board's Shift held, and a board with no
  Shift can't be given them (the map greys them, as today). Blackout keeps
  its hold guard (Q369). A static job on a board where the guard can't
  apply is not seeded, and the Board Log says why.
- **One press, one action.** Where a show's old job and this computer's
  are the same on one control, only the computer's acts (§2.4), so an old
  show never toggles Blackout twice (on then off) on one press.
- **The dispatch point covers the new controls** (`setStaticControls()`),
  so a VC button learned on F1 in an old show can't also fire with the
  computer's Blackout.
- **A board that goes away lets go** (rule 7): a held Flash or a Blind
  turned on stays as the console has it (Blind is a toggle, as the toolbar
  button); held controls are released by the existing unplug path.
- **Learning a desk change never fires the show** (the existing
  `setDeskLearning()` silence) and the PIN guards every change.

## 5. XML, settings and old builds

- **No change to the show format.** Old `<Trigger Target="Blackout">` and
  `<BoardJob>` elements are read and written back exactly; a show saved by
  this build on a computer with console jobs writes none of them unless it
  had them.
- **QLC+ 4** skips `<ControlMap>`; S2's `<Role>` and `<Facts>` in profiles
  are already skipped there with a warning.
- **An older qlcconsole** opening a new show: it has no console jobs in the
  file, so its board's console keys come from its own seeding (it seeds
  into the show on first set-up, as now). Nothing breaks; the keys are its
  own computer's defaults.
- **QSettings**: `desk/jobs/<identity>/<channel> = <job>[:<n>]`, beside the
  roles. `.qlcdesk` version 2 adds a `jobs` list; version 1 imports roles
  only; an import from a newer version keeps what it knows and says what it
  skipped.

## 6. Tests that fail on today's code

Engine (`engine/test/deskrecord`, `controlmap`, `qlcinputprofile`):

- `DeskRecord_Test::consoleJobsWorkInEveryShow` -- give F1 Blackout on the
  P1-M; File ▸ New; load another show; F1 is Blackout in each. *Today: only
  in the show it was given in.*
- `DeskRecord_Test::consoleJobsAreNeverWrittenToTheShow` -- byte-compare a
  save.
- `DeskRecord_Test::aTypesProfileRolesSeedTheDesk` -- APC mini: GO, Back,
  STOP, GM learned from the `.qxi` roles on first set-up. *Today: from
  `layout.json` only.*
- `DeskRecord_Test::twoBoardsEachKeepTheirBlackout`.
- `DeskRecord_Test::exportImportCarriesJobs` -- version 2 round trip;
  version 1 file imports roles only.
- `ControlMap_Test::anOldShowsSameJobFiresOnce` -- show Blackout + computer
  Blackout on one key: one toggle per press.
- `ControlMap_Test::anOldShowsOtherJobIsBlocked` -- listed under Who has
  it now with the reason.
- `ControlMap_Test::anOldShowsJobWorksWhereTheComputerHasNone`.
- `ControlMap_Test::seedBoardJobsSeedsOnlyGroupJobsIntoTheShow`.
- `Dispatch_Test::aConsoleJobSkipsShowListeners` -- one row per listener
  kind (VC button, VC slider, GM input, channel group, speed master input,
  encoder bank).
- `QLCInputProfile_Test::noLayoutNamesARoleOrConsoleJob` -- the one-source
  check over every shipped layout.
- `DeskRecord_Test::aMotorGrandMasterIsSentTheLevelOnReplug` (S2's open
  item).

UI (`ui/test/desksetup`, `surfacemap`):

- `DeskSetup_Test::consoleJobsFoldPerBoard` (3 sizes for the shots).
- `SurfaceMap_Test::aJobSaysWhereItIsKept` -- *this computer* / *this show*.
- `ConsoleJobsOffer_Test`: an old show's console jobs offered at open;
  Move (one undo step; the file unchanged until saved), Not Now (the §2.4
  rule), Never for this show (not asked again).
- `SurfaceMap_Test::aConsoleJobIsRefusedOnAHazardKeyShiftOrStopChord`.

Plus the existing STOP matrix (`DeskRecord_Test::stopMatrix`) re-run with
console jobs on the same board, and `windowsanity` for the changed tab.

## 7. Help and course

- **Help** ([control-surfaces.md](../features/control-surfaces.md)): *This
  computer's desk* becomes *This computer's desk and console keys*, with
  the table of which jobs are this computer's and which the show's (§2.1)
  and §2.4's three cases; *Surface types* loses *"which a later version
  does"* and says the profile is the one place; *What a control can do*
  gets a *Kept* column; *A board is set up when you plug it in* says the
  console keys come with the board on every show.
- **Course**: Lesson 3.5 *Show control and timecode*, under *This
  computer's desk*: one sentence and one step (give F1 Blackout on the map,
  open another show, press it). The teacher guide's lab set-up: Export /
  Import now carries the console keys.
- **Show Review** help: the *This computer* section's new line.
- **CHANGELOG** line per phase; TEST_MAP rows `| Mnew |`; a bench entry in
  [RIG_TEST_PLAN.md](../dev/RIG_TEST_PLAN.md) for the P1-M (F keys across two
  shows and File ▸ New) and the APC mini (roles from its profile).

## 8. Phases, size and ROI

ROI = Value x Fit / Effort x risk (STRATEGY §3). Effort in developer-days.

| # | Phase | Value | Fit | Effort | Risk | ROI | Notes |
|---|---|---|---|---|---|---|---|
| S3a | **One source** (§2.3): profile roles read by the desk; layouts' roles moved into `.qxi`; APC mini and fader-box roles live (after Q318's bench); desk GM reads the motor fact | 4 | 5 | 2 | M | **8** | closes S2's open items |
| S3b | **Console jobs per computer** (§2.1, 2.2, 2.4): the table, seeding, dispatch, old shows, the map's *this computer / this show* | 4 | 5 | 4 | M | **4** | the core; the P1-M and X-Touch first |
| S3c | **Seen and carried** (§2.5, 2.7): Desk Roles folds, the open-time offer (Move / Not Now / Never, Q433 B), Show Review line, `.qlcdesk` v2 | 3 | 5 | 1.5 | L | **10** | teacher's lab, findability |
| S3d | Computer-owned line (Q305), if SS6 says so | 3 | 4 | 6 | H | **1.2** | LATER: needs the counted shared open and a Windows check |
| S3e | Encoder bank per computer (Q306 C), if SS7 says so | 2 | 4 | 3 | M | **2.1** | LATER |

S3a + S3b + S3c is about **7.5 days** (L, as the roadmap sized it). Order:
S3a, then S3b with S3c in one branch. S3b wants an independent review
before the train (it changes what a press does on every board: the
safety-review rule for surface branches).

## 9. Open questions

Numbered for the board; each has a recommendation. **Answered 2026-12-04
(Q431-Q436): see Decisions at the top.** SS3 went B, against the
recommendation.

**SS1. Which jobs become this computer's?**
A: the console jobs -- Blackout, Blind, Sub GO, Next / Previous song, Fade
and stop, Clear the selection, Edit Live Store, Tap N, Effect speed N,
Effect size, Timeline Cycle; group jobs (Flash group N, group level N) stay
the show's. B: A plus the group jobs by number (group N = the show's Nth
group). C: only Blackout and Blind (Q306's first list), the rest later.
*Recommend A*: these are what the P1-M's and X-Touch's F keys are; groups
are the show's, and "the Nth group" means a different thing in every show.

**SS2. How does a job given on the map know where it is kept?**
A: by its kind (§2.1), said on the map (*this computer* / *this show*).
B: a choice on every click (*This computer* / *This show*). C: console jobs
only from the Desk Roles tab with Learn.
*Recommend A*: one click, nothing to explain (KISS); B asks a student a
question they can't answer.

**SS3. Old shows that carry console jobs.**
A: kept in the file; the same job as the computer's is silent; another job
on a computer's control is blocked and listed (Q309); a job where the
computer has none works as the show's. B: on first open, offer to take
them into this computer (Use Here / Not Here, Q308's prompt). C: ignore
them (kept, never armed).
*Recommend A*, with §2.5's button for whoever wants to move them: Q315
chose a fixed rule over a prompt, and C would silently lose working keys on
a computer with no desk set up.

**SS4. Do new shows still get console jobs written into them?**
A: no: only the group jobs are seeded into a show; STOP, GM and GO
fallbacks stay (Q314). B: yes, as fallbacks for a computer with no desk
(as Q314 does for STOP, GM, GO).
*Recommend A*: the board type seeds the console keys on every computer the
board is plugged into, so a fallback is never needed; B brings back the
"different keys in every show" drift S3 exists to end.

**SS5. One source for a type's static controls.**
A: the input profile's `<Role>` (S2); `layout.json` only draws (and seeds
the show's group strips). B: `layout.json`'s `"roles"` and `"jobs"`;
remove `<Role>` from profiles. C: both, the profile wins.
*Recommend A*: it is the QLC+ format, the profile editor and Make a Surface
already write it, and a person's copy of a type is one file.

**SS6. The computer-owned line (Q305), now?**
A: not in S3: Patch It stays the way in (Q322); revisit after the February
show if touring or a pro desk needs it. B: build it in S3 (the counted
shared device open first, and a Windows check, since Windows opens a MIDI
port for one program only).
*Recommend A*: S3a-c fix the per-show drift without opening a device twice;
B is 6 days at high risk for a journey not yet seen.

**SS7. The encoder bank per computer (Q306 step C)?**
A: later; the show's encoder bank keeps winning its board over the pages.
B: now: the bank is this computer's, a show's bank a fallback.
*Recommend A*: pages already give Design editing per computer; the bank is
rarely set per show by hand (Unplugged boards: *"a hand-set Encoder bank"*
counts as used), so the gain is small.

**SS8. Who may change this computer's console jobs at Student level?**
A: the show's PIN, as every desk change (Q319). B: hidden at Student level;
the teacher sets them. C: anyone.
*Recommend A*: one rule for the whole desk; Export / Import already lets a
teacher set a room.
# Surfaces S3: static controls per computer

Status: **proposal** (2026-12-04), for Branson's board. Docs only; nothing
here is built. Roadmap item **surf-s3-static**, *Surfaces S3: static
controls per computer* (L, target 0.5.4, after surf-s2-types).

Read with [CONTROL_SCOPES.md](CONTROL_SCOPES.md) (§1 the two layers, §10
the S1-S5 plan, decisions Q305-Q324),
[CONTROL_SURFACES_EVAL.md](CONTROL_SURFACES_EVAL.md) (§6: phase D, *This
computer's desk*, built for February instead of the full S3),
[SURFACES_CONFIG_HOME_2026-12-04.md](SURFACES_CONFIG_HOME_2026-12-04.md)
(everything a board does is set up in **File ▸ Control Surfaces…**) and
the help, [control-surfaces.md](../features/control-surfaces.md) (*This
computer's desk*, *Surface types*, *What a control can do*, *A board is set
up when you plug it in*). Code read on `origin/main` `b98293e77`.
Its sibling for the show's own controls is
[CONTROL_MAP_PLACES.md](CONTROL_MAP_PLACES.md).

---

## 0. Where it stands

His rule (2026-11-24): *"static controls are the same for each surface
type ... the static mapping is per computer; configurable controls are per
show file."* The roadmap line for S3 lists five pieces. Three are built,
by the February route (phase D of the evaluation, Q322) rather than the
way CONTROL_SCOPES §10 first drew them:

| S3 piece (roadmap) | Built? | Where |
|---|---|---|
| Enable a surface by identity on this computer | **Yes** | `SurfaceAutoPatch` sets a known board up when plugged in, remembered per computer; `ControllerJobs::deskIdentityFor()` |
| Static roles live in every show | **Yes, for GO, Back, STOP, Grand Master and Hazard Hold / Arm / Kill** | `DeskRecord` (QSettings, by device identity); seeded from the board's layout `"roles"` (`seedDefaults()`); Desk Roles and Hazards tabs |
| Static owner + refusal (Q309) | **Yes** | owner kind `Desk` in `ControlOwners`; `InputOutputMap::setStaticControls()` keeps every show listener off a desk control; a show trigger there is kept, blocked, listed |
| Old shows (Q308, replaced by Q314 / Q315) | **Yes** | the show keeps its own stop, GM and GO as fallbacks; both stops live |
| Computer-owned input line (Q305) | **No, on purpose** | Q322: through the show's own patch until after February; the red *Desk not patched: Patch It* chip covers it |

What is **not** static yet, and is what S3 now means:

1. **Every other console job is the show's.** Blackout, Blind, Sub GO,
   Next / Previous song, Fade and stop, Clear the selection, Edit Live
   Store, Tap N, Effect speed N, Effect size and Timeline Cycle are Control
   Map jobs (Q355) **saved in the show**. A board's layout seeds its
   default jobs **into each show** the first time the board is set up there
   (`ControlMap::seedBoardJobs()`, the iCON P1-M's and X-Touch's 8 console
   keys each) and records them as `<BoardJob>`. Open last week's show on
   another computer, or a show made before the board arrived, and the keys
   are different or missing. Q306 decided these are static roles (its
   step B), and nothing has moved them.
2. **Two sources say what a type's static controls are.** S2 put `<Role>`
   in the input profile (`.qxi`: PMJ, APC minis, LPD8s, FaderPort 2,
   X-Touch, fader boxes); the drawing's `layout.json` has its own
   `"roles"` (GO, Back, STOP, GM, with `seed`) and `"jobs"`. The desk seeds
   from `layout.json` only, so the APC mini's and fader boxes' `.qxi` roles
   are, in the help's words, *"written down for the desk to use, which a
   later version does"* (S2's open note: *data-only till S3*).
3. **The desk's Grand Master does not read S2's declared facts** (motor or
   not); S2's note lists it open.
4. **The computer-owned line** (Q305) is still the "after February" item.
5. **Design editing** (Q306 step C: the encoder bank) is still the show's;
   pages are already this computer's.

## 1. The problem, in his terms

*The operator with a P1-M.* "F1 is Blackout, F5 is Next Song. On my show.
On the lab show I opened from a student, F1 does nothing -- or it is
something the student set." The P1-M's eight F keys are furniture: they
should be the same in every show on this desk, as GO and the Grand Master
already are.

*The teacher with six laptops.* "I set the desks up once, exported the desk
file, imported it on each laptop. GO, Back, STOP and GM came across.
Blackout and Blind did not: they are in whatever show is open." Export /
Import (`.qlcdesk`) carries only the desk roles.

*The student who builds a show on the APC mini at home and plays it on the
lab's FaderPort 2.* Today the show carries the APC mini's console keys into
a lab where nothing is on those notes, and the FaderPort's own keys are not
there unless the FaderPort was seeded into this show. Per show, this kind
of control is always wrong somewhere.

*Anyone adding a board type* (Make a Surface, S4): "I marked Blackout on
this key in the profile editor; why doesn't it do it?" Because the desk
reads the other file.

## 2. Proposal

### 2.1 Two kinds of job, decided by the job, not by a checkbox

Every job a control can be given (Q355's list) is either about **the
console** or about **the show**:

| Kind | Jobs | Kept | Why |
|---|---|---|---|
| **This computer's** (static) | GO, Back, STOP, Grand Master, Hazard Hold / Arm / Kill (built); **Blackout, Blind, Sub GO, Next / Previous song, Fade and stop (Shift+), Clear the selection (Shift+), Edit Live Store, Tap N, Effect speed N, Effect size, Timeline Cycle, the page keys** | QSettings, by the board's identity (as `DeskRecord` now) | they act on the console; they mean the same in every show |
| **The show's** (assigned) | scenes, effects, cue lists, cues, hits (triggers, by place); **Flash a group N, A group's level N** (fixture groups are the show's); the encoder bank (for now, §2.6); VC inputs, channel groups | the show file (`<ControlMap>`) | they name things of one show |

The person never picks which: **giving a job on the board's map** (File ▸
Control Surfaces… ▸ Boards, a click on a control, the job list) keeps it
where its kind says. The map says it, under the job, in the words the desk
already uses: *"F1 · Blackout · this computer"*, *"F9 · Flash Truss · this
show"*. (Open question SS2 offers a per-click choice instead.)

Speed masters are numbered in every show (*Tap 1*, *Speed 1*), so Tap N and
Effect speed N are console jobs; if a show has fewer masters the job does
nothing and the lamp is dark, as today.

### 2.2 Where they are kept: the desk record grows a table per board

`DeskRecord` keeps one binding per **role** (one GO per computer, with the
cut-over when boards change). Console jobs are different: two boards may
each have a Blackout key, and each board type has its own. So:

- **Roles** (GO, Back, STOP, GM, the hazard three): unchanged, one each.
- **Board jobs** (new): per board identity, a list of *control -> job*.
  Filled from the board type's defaults the first time the board is set up
  on this computer (as `seedDefaults()` does for roles, once per identity;
  a job cleared afterwards stays cleared), and from the map's job list.

Both are in the same QSettings group and the same `.qlcdesk` export, which
gets a version 2 (a version 1 file still imports: roles only). Teaching /
Student level: a change asks for the show's PIN (Q319), as every desk
change does.

The dispatch point is unchanged: every control in the table joins
`setStaticControls()`, so a VC widget, the show's GM input, a channel
group, a speed master's own input and the encoder bank never hear it, and a
show trigger on it is kept, not armed, listed as blocked (Q309). The
`ControlOwners` owner kind `Desk` names the job (*"this computer's
Blackout"*).

**Runs through** the existing `ControlMap` job code (`controlmapjobs.cpp`:
`jobLamp()`, the Shift guard, the Blackout key guard, Fade and stop's
seconds): a static job becomes a run-time binding the map holds but never
saves, exactly as the desk's GO and Back are (`deskLamps()`). One lamp
writer, one Shift rule, one Board Log.

### 2.3 One source for a type's static controls

The type's **input profile** (`.qxi`, S2's `<Role>`) is the one place a
type says *"this control is Blackout / GO / the Grand Master"*. It is the
QLC+ format, the profile editor already edits it (*This profile is a
surface type*, *Role*), and Make a Surface (S4) writes it.

- `layout.json` keeps **how the board is drawn** (and its strips, Shift,
  chords, ratings, pages), and its `"roles"` / `"jobs"` for the boards that
  have no `.qxi` roles yet move into their `.qxi` (APC40 mkII, APC64,
  MaizeDMX, iCON P1-M; the X-Touch already has a `.qxi` with roles). A gate
  test fails when a layout still names a role or console job.
- `seedDefaults()` and the new job seeding read the profile's roles
  (`QLCInputChannel` role) through one function.
- The group jobs a layout seeds (the P1-M's and X-Touch's faders 1-8 = the
  first eight groups, MUTE = their Flash) stay `layout.json` **job seeds
  into the show**, as today: they name the show's groups.
- The APC mini's and the fader boxes' roles go **live** (the help's *"which
  a later version does"*), after their bench check (Q318).
- The desk's Grand Master reads the declared fader fact: a motor GM is sent
  the master's level on load, replug and wake (as the P1-M is today by
  hand), a plain one waits to pick up (Q316, unchanged).

### 2.4 Shows that already carry console jobs

Every show touched by 0.5.2 / 0.5.3 with a P1-M or X-Touch, or given jobs on
a map, holds console jobs as `<Trigger Target="Blackout" …>` and
`<BoardJob …>`. Nothing in the file changes (Q308's rule: the file never
changes by itself). On load, each one is one of:

| The show's console job is on... | It does | Said |
|---|---|---|
| a control where this computer has **the same job** | nothing extra (the computer's acts; one press, one Blackout) | nothing |
| a control where this computer has **another job or role** | kept in the show, not armed (Q309) | Who has it now: *"F1: Blind (this show) is blocked here: this computer's F1 is Blackout"* |
| a control this computer gives **nothing** | works, as the show's (a fallback, as Q314 does for STOP, GM and GO) | the map says *"this show"* |

New shows stop receiving console jobs: `seedBoardJobs()` seeds only the
group jobs into the show; the console jobs go to this computer's table.
STOP, GM and GO fallbacks are written into new shows as today (Q314).

### 2.5 Moving a show's console jobs to this computer

A one-time hand-over for the person who set a board up per show before S3:
**Boards ▸ (board) ▸ Make This Show's Jobs This Computer's** -- a button on
the board's page in the window, shown only while the open show holds
console jobs on that board that this computer does not have. It copies
them into this computer's table (PIN asked), leaves the show's copies in
the file (they then match, so they are silent), and Undo takes them back.
No prompt at load (Q315 chose no prompt over Q308's).

### 2.6 What stays as it is

- **The computer-owned line** (Q305): not in this slice (open question
  SS6). The desk keeps reaching the program through the show's own patch,
  with Patch It.
- **The encoder bank** (Q306 C): the show's, and while on it wins its board
  over the pages (as today). Its move to this computer is S3's last,
  optional phase (open question SS7).
- **Companion** (Q312): its own static layout on its computer.
- **Game pads**: already this computer's (`ControllerJobs`, Pad Run);
  nothing changes.

### 2.7 What the operator sees

- **Boards tab**, a board's map: each control's job, and *this computer* or
  *this show* in its tooltip and legend (the map already has a static /
  this show / free legend from S1; static now covers the console jobs).
- **Desk Roles tab**: the roles as now, then one fold per board, **Console
  jobs on APC40 mkII (8)**, each row *Key · Job · On tick*; Learn stays on
  the map (one place to give a job). The tab's height stays within a
  1024x640 screen (the folds start closed).
- **The surfaces chip and Board Log**: a console job that did not land
  (its control is another role's, the board has no Shift for a Shift+ job)
  is a Board Log line at set-up, as the roles' are (`noteWhatWaits()`).
- **Show Review**, *This computer*: one line per board, *"APC40 mkII: 8
  console jobs, all live"*, or what is not live and why.
- **Export / Import**: carries the jobs.

## 3. Per computer and per show

| Thing | Per computer (QSettings) | Per show (file) |
|---|---|---|
| A board set up (patch remembered), its identity | yes | its universe patch is the show's |
| GO, Back, STOP, Grand Master, Hazard Hold / Arm / Kill | yes (built) | the show's STOP, GM, GO as fallbacks (Q314) |
| Blackout, Blind, Sub GO, Next / Prev song, Fade and stop, Clear selection, Edit Live Store, Tap N, Effect speed N, Effect size, Timeline Cycle | **yes (S3)** | old shows' copies kept, used only where the computer has none (§2.4) |
| Page sets, the page on now | yes (built) | a show's choice of page set is remembered and offered (built) |
| Flash a group N, A group's level N, the P1-M's / X-Touch's group strips and bank | no | yes |
| Triggers on scenes, effects, cue lists, cues, hits, with their places | no | yes |
| Encoder bank | no (until SS7) | yes |
| VC inputs, channel groups, speed masters' own inputs | no | yes |
| Stop needs Shift per board (Q392) | the board's | the show's word per board, as today |
| The type's static controls (which key is what) | the profile (`.qxi`), shipped or the user's copy | no |

## 4. Safety

- **The emergency stop does not move and loses nothing.** STOP is a desk
  role and the show's own stop stays live (Q315); no console job can be
  given a STOP control or a stop-chord key (the type's rules, enforced by
  the profile editor's save check and by the map). A console job never
  becomes ALL OFF.
- **Never on the Hazard keys, GO, Back, the Grand Master, Shift or page
  keys.** The map's job list refuses a control another role has, as today;
  a type whose profile puts a console job on a role's control is refused
  at save (*"Blackout and GO on one key"*). Shift stays the Shift.
- **Two controls for the dangerous ones**, unchanged: Fade and stop and
  Clear the selection need the board's Shift held, and a board with no
  Shift can't be given them (the map greys them, as today). Blackout keeps
  its hold guard (Q369). A static job on a board where the guard can't
  apply is not seeded, and the Board Log says why.
- **One press, one action.** Where a show's old job and this computer's
  are the same on one control, only the computer's acts (§2.4), so an old
  show never toggles Blackout twice (on then off) on one press.
- **The dispatch point covers the new controls** (`setStaticControls()`),
  so a VC button learned on F1 in an old show can't also fire with the
  computer's Blackout.
- **A board that goes away lets go** (rule 7): a held Flash or a Blind
  turned on stays as the console has it (Blind is a toggle, as the toolbar
  button); held controls are released by the existing unplug path.
- **Learning a desk change never fires the show** (the existing
  `setDeskLearning()` silence) and the PIN guards every change.

## 5. XML, settings and old builds

- **No change to the show format.** Old `<Trigger Target="Blackout">` and
  `<BoardJob>` elements are read and written back exactly; a show saved by
  this build on a computer with console jobs writes none of them unless it
  had them.
- **QLC+ 4** skips `<ControlMap>`; S2's `<Role>` and `<Facts>` in profiles
  are already skipped there with a warning.
- **An older qlcconsole** opening a new show: it has no console jobs in the
  file, so its board's console keys come from its own seeding (it seeds
  into the show on first set-up, as now). Nothing breaks; the keys are its
  own computer's defaults.
- **QSettings**: `desk/jobs/<identity>/<channel> = <job>[:<n>]`, beside the
  roles. `.qlcdesk` version 2 adds a `jobs` list; version 1 imports roles
  only; an import from a newer version keeps what it knows and says what it
  skipped.

## 6. Tests that fail on today's code

Engine (`engine/test/deskrecord`, `controlmap`, `qlcinputprofile`):

- `DeskRecord_Test::consoleJobsWorkInEveryShow` -- give F1 Blackout on the
  P1-M; File ▸ New; load another show; F1 is Blackout in each. *Today: only
  in the show it was given in.*
- `DeskRecord_Test::consoleJobsAreNeverWrittenToTheShow` -- byte-compare a
  save.
- `DeskRecord_Test::aTypesProfileRolesSeedTheDesk` -- APC mini: GO, Back,
  STOP, GM learned from the `.qxi` roles on first set-up. *Today: from
  `layout.json` only.*
- `DeskRecord_Test::twoBoardsEachKeepTheirBlackout`.
- `DeskRecord_Test::exportImportCarriesJobs` -- version 2 round trip;
  version 1 file imports roles only.
- `ControlMap_Test::anOldShowsSameJobFiresOnce` -- show Blackout + computer
  Blackout on one key: one toggle per press.
- `ControlMap_Test::anOldShowsOtherJobIsBlocked` -- listed under Who has
  it now with the reason.
- `ControlMap_Test::anOldShowsJobWorksWhereTheComputerHasNone`.
- `ControlMap_Test::seedBoardJobsSeedsOnlyGroupJobsIntoTheShow`.
- `Dispatch_Test::aConsoleJobSkipsShowListeners` -- one row per listener
  kind (VC button, VC slider, GM input, channel group, speed master input,
  encoder bank).
- `QLCInputProfile_Test::noLayoutNamesARoleOrConsoleJob` -- the one-source
  check over every shipped layout.
- `DeskRecord_Test::aMotorGrandMasterIsSentTheLevelOnReplug` (S2's open
  item).

UI (`ui/test/desksetup`, `surfacemap`):

- `DeskSetup_Test::consoleJobsFoldPerBoard` (3 sizes for the shots).
- `SurfaceMap_Test::aJobSaysWhereItIsKept` -- *this computer* / *this show*.
- `SurfaceMap_Test::makeThisShowsJobsThisComputersHasUndo`.
- `SurfaceMap_Test::aConsoleJobIsRefusedOnAHazardKeyShiftOrStopChord`.

Plus the existing STOP matrix (`DeskRecord_Test::stopMatrix`) re-run with
console jobs on the same board, and `windowsanity` for the changed tab.

## 7. Help and course

- **Help** ([control-surfaces.md](../features/control-surfaces.md)): *This
  computer's desk* becomes *This computer's desk and console keys*, with
  the table of which jobs are this computer's and which the show's (§2.1)
  and §2.4's three cases; *Surface types* loses *"which a later version
  does"* and says the profile is the one place; *What a control can do*
  gets a *Kept* column; *A board is set up when you plug it in* says the
  console keys come with the board on every show.
- **Course**: Lesson 3.5 *Show control and timecode*, under *This
  computer's desk*: one sentence and one step (give F1 Blackout on the map,
  open another show, press it). The teacher guide's lab set-up: Export /
  Import now carries the console keys.
- **Show Review** help: the *This computer* section's new line.
- **CHANGELOG** line per phase; TEST_MAP rows `| Mnew |`; a bench entry in
  [RIG_TEST_PLAN.md](../dev/RIG_TEST_PLAN.md) for the P1-M (F keys across two
  shows and File ▸ New) and the APC mini (roles from its profile).

## 8. Phases, size and ROI

ROI = Value x Fit / Effort x risk (STRATEGY §3). Effort in developer-days.

| # | Phase | Value | Fit | Effort | Risk | ROI | Notes |
|---|---|---|---|---|---|---|---|
| S3a | **One source** (§2.3): profile roles read by the desk; layouts' roles moved into `.qxi`; APC mini and fader-box roles live (after Q318's bench); desk GM reads the motor fact | 4 | 5 | 2 | M | **8** | closes S2's open items |
| S3b | **Console jobs per computer** (§2.1, 2.2, 2.4): the table, seeding, dispatch, old shows, the map's *this computer / this show* | 4 | 5 | 4 | M | **4** | the core; the P1-M and X-Touch first |
| S3c | **Seen and carried** (§2.5, 2.7): Desk Roles folds, Make This Show's Jobs This Computer's, Show Review line, `.qlcdesk` v2 | 3 | 5 | 1.5 | L | **10** | teacher's lab, findability |
| S3d | Computer-owned line (Q305), if SS6 says so | 3 | 4 | 6 | H | **1.2** | LATER: needs the counted shared open and a Windows check |
| S3e | Encoder bank per computer (Q306 C), if SS7 says so | 2 | 4 | 3 | M | **2.1** | LATER |

S3a + S3b + S3c is about **7.5 days** (L, as the roadmap sized it). Order:
S3a, then S3b with S3c in one branch. S3b wants an independent review
before the train (it changes what a press does on every board: the
safety-review rule for surface branches).

## 9. Open questions

Numbered for the board; each has a recommendation.

**SS1. Which jobs become this computer's?**
A: the console jobs -- Blackout, Blind, Sub GO, Next / Previous song, Fade
and stop, Clear the selection, Edit Live Store, Tap N, Effect speed N,
Effect size, Timeline Cycle; group jobs (Flash group N, group level N) stay
the show's. B: A plus the group jobs by number (group N = the show's Nth
group). C: only Blackout and Blind (Q306's first list), the rest later.
*Recommend A*: these are what the P1-M's and X-Touch's F keys are; groups
are the show's, and "the Nth group" means a different thing in every show.

**SS2. How does a job given on the map know where it is kept?**
A: by its kind (§2.1), said on the map (*this computer* / *this show*).
B: a choice on every click (*This computer* / *This show*). C: console jobs
only from the Desk Roles tab with Learn.
*Recommend A*: one click, nothing to explain (KISS); B asks a student a
question they can't answer.

**SS3. Old shows that carry console jobs.**
A: kept in the file; the same job as the computer's is silent; another job
on a computer's control is blocked and listed (Q309); a job where the
computer has none works as the show's. B: on first open, offer to take
them into this computer (Use Here / Not Here, Q308's prompt). C: ignore
them (kept, never armed).
*Recommend A*, with §2.5's button for whoever wants to move them: Q315
chose a fixed rule over a prompt, and C would silently lose working keys on
a computer with no desk set up.

**SS4. Do new shows still get console jobs written into them?**
A: no: only the group jobs are seeded into a show; STOP, GM and GO
fallbacks stay (Q314). B: yes, as fallbacks for a computer with no desk
(as Q314 does for STOP, GM, GO).
*Recommend A*: the board type seeds the console keys on every computer the
board is plugged into, so a fallback is never needed; B brings back the
"different keys in every show" drift S3 exists to end.

**SS5. One source for a type's static controls.**
A: the input profile's `<Role>` (S2); `layout.json` only draws (and seeds
the show's group strips). B: `layout.json`'s `"roles"` and `"jobs"`;
remove `<Role>` from profiles. C: both, the profile wins.
*Recommend A*: it is the QLC+ format, the profile editor and Make a Surface
already write it, and a person's copy of a type is one file.

**SS6. The computer-owned line (Q305), now?**
A: not in S3: Patch It stays the way in (Q322); revisit after the February
show if touring or a pro desk needs it. B: build it in S3 (the counted
shared device open first, and a Windows check, since Windows opens a MIDI
port for one program only).
*Recommend A*: S3a-c fix the per-show drift without opening a device twice;
B is 6 days at high risk for a journey not yet seen.

**SS7. The encoder bank per computer (Q306 step C)?**
A: later; the show's encoder bank keeps winning its board over the pages.
B: now: the bank is this computer's, a show's bank a fallback.
*Recommend A*: pages already give Design editing per computer; the bank is
rarely set per show by hand (Unplugged boards: *"a hand-set Encoder bank"*
counts as used), so the gain is small.

**SS8. Who may change this computer's console jobs at Student level?**
A: the show's PIN, as every desk change (Q319). B: hidden at Student level;
the teacher sets them. C: anyone.
*Recommend A*: one rule for the whole desk; Export / Import already lets a
teacher set a room.
