# Rehearsal mode, and Rehearse from the Run tab and Show Tree (0.7)

Status: **built** (2026-12-16) on branch claude/project-thread-k7wolf; the owner picked the edit scope "cues, looks, timing, notes; patch and setup locked" (2026-12-15). See "As built" at the end. Line: `next`
(0.7), built on the 0.7 UI redesigns (R1 Run tab). Follows
[TIMELINE_SHOWTREE.md §2.4d](TIMELINE_SHOWTREE.md) (Rehearse as built in
0.6, Shows tab only).

Two asks from the owner (the "Rehearse" follow-ups list, items 2 and 3):

- **A. Rehearse a cue list from the Run tab or the Show Tree**, for lists
  that are not laid out on a Show timeline. Rehearse needs to know when each
  GO is due; a hand-called list has no clock today.
- **B. A Rehearsal mode** between Design and Operate: the cues run for real
  on the rig, without Operate's lock and its two-press Stop. Today that
  middle ground is Design, which the Run tab labels as practice and where
  the Show Tree previews instead of owning the stage.

They meet in one place: a run in Rehearsal mode can be scored (A's
scoring, on the real rig), and a run in Rehearsal mode can become a list's
calling reference (A's due times).

---

## B. Rehearsal mode

### What it is

A tech rehearsal: the board op runs the show as in Operate, the designer
fixes things between (and during) cues, and nobody needs a PIN to do
either.

| | Design | **Rehearsal** | Operate |
|---|---|---|---|
| Cue lists own the stage (GO, auto-follow, timecode, the clock's GOs) | no (Show Tree previews) | **yes** | yes |
| Virtual Console, boards, pads, phone, MSC/OSC in | editing | **live** | live |
| Last look kept on a stop | no | **yes** | yes |
| Hazards | never fire; drawn SAFE | **arm before firing, spotter calls, as Operate**; one its cue fired uncleared is drawn SKIPPED; a Burst starts as a **dry run** (nothing comes out), a Running one Live, each switchable on Run | arm before firing, spotter calls; going in disarms all |
| Edit cues, looks, timing, notes (Show Tree, Workbench, cue sheet) | yes | **yes** (see "Edit scope") | no (Edit Live only) |
| Patch, fixtures, universes, show settings | yes | **no** (as Operate) | no |
| Stop | one press | **one press** | two presses (3 s) |
| Run tab double-click | jumps | **jumps** | loads (STANDBY) |
| Leaving it | — | **no PIN, no prompt**; to Design asks Keep Running / Stop the Show and Edit, as Operate does | the show's PIN, if Show Settings ask for it there (off by default since 2026-12-25) |
| Before the House Opens offered on entering | — | **no** | yes |
| Open the show in it | no | **yes** (Show Settings: Open in Design / Rehearsal / Operate) | yes |
| Colour, word | theme | **amber, REHEARSAL** | green, LIVE |

### Edit scope (the owner's pick)

Rehearsal is Operate with the show-content lock off. What a designer fixes
in a rehearsal is cue content: a level, a look, a fade, a follow, a cue's
name or number, a note. Those edits go to the live cue as they do from
Design, as Show Tree steps (undo works). Patch and setup stay locked,
because a patch change under running lists moves channels on stage.

The alternative is "everything Design allows, with the lists running", i.e.
only the Stop and double-click differ. Simpler to build, but a patch edit
mid-cue is the one change that can put light where nobody expects it.

### How it is built

`Doc::Mode` stays two values. **Rehearsal is `Doc::Operate` plus a flag**,
`Doc::isRehearsalMode()` (with `rehearsalModeChanged()`), because:

- About 320 checks across engine, ui and webaccess ask `mode() ==
  Doc::Operate` / `!= Design` to mean "the show runs": VC widgets, cue list
  ownership, last look, hazards, webaccess, plugins, upstream QLC+ code. A
  third enum value would have to be decided at every one of them, and an
  upstream intake would add more. As a flag, all of them see Operate and
  behave as the show runs, which is right for Rehearsal.
- Only the **lock** checks ask the flag: `OperateLock` (4 callers), the Show
  Tree's / Workbench's / cue sheet's read-only switches, Stop's arm-twice
  (`CueRunner` `kStopArmMs`), the Operate double-click load, the leave-Operate
  PIN, and the mode button / Run tab chip. These are listed and each gets a
  test (`rehearsalmode_test`): every Operate-only lock is either lifted in
  Rehearsal or on a short "stays locked in Rehearsal" list (patch, fixtures,
  universes, show settings, workspace levels).
- `Doc::setMode(Design)` clears the flag; entering Operate from Rehearsal
  clears it. The flag is never saved in the show; the show's "open in"
  setting is (`ShowOperate`).

Mode switch: the top-right mode button becomes three named halves
**Design | Rehearsal | Operate** (the redesign's one button, with Rehearsal
added); ⌘F12 keeps toggling Design ↔ the last running mode, and
**⌥⌘F12** goes to Rehearsal. Student level: Rehearsal is shown (classroom
tech rehearsals are its main use); its edits follow the level as Design's
do.

Rehearsal also turns on two small things that make it a rehearsal:

- **Note on this cue (N on the Run tab):** a note on the live cue, with the
  time into the list, in the Show Tree's notes (ShowNotesPane). The notes
  list filters to "this rehearsal" afterwards.
- **The run is kept:** each GO's time from the list's first GO is recorded
  (the GO log, which today runs only in Teaching shows). After the run:
  **Use this run's timing for Rehearse** (A).

---

## A. Rehearse a cue list (Run tab, Show Tree)

### Where it starts

- Run tab: the list's ▾ (beside GO) ▸ **Rehearse This List…**
- Show Tree: a cue list's context menu ▸ **Rehearse…**
- Shows tab: as today (a Show with cue-list clips).

All three open the same start box (student name, from which cue, the
scoring settings) and the same bar and report (`RehearseBar`, moved out of
`ui/src/showmanager/` so the Run tab can host it).

### When each GO is due (the calling reference)

In order, per cue:

1. **The list's calling reference**, when it has one: the times of a run
   recorded in Rehearsal mode (B, "Use this run's timing"), or typed in the
   cue sheet's new **Called at** column (hidden until a list has a
   reference). Saved with the list (`<Rehearse>` under the cue list: cue id
   and ms from the first GO). Not timecode: nothing fires from it.
2. **The cue's timecode**, when the list follows timecode and the cue has
   one (`Cue::timecode`, resolved anchors).
3. Otherwise the cue is **not called** (it is shown, not scored). If no cue
   of the list has a time, Rehearse is greyed with the reason: "This list
   has no timing yet: run it once in Rehearsal mode and keep the run's
   timing, or type Called At times in the cue sheet."

Auto-follow cues are never called (nobody presses GO for them); the list's
skipped cues are not called, as on the timeline.

### The clock

No Show plays, so the `Rehearsal` keeps its own clock: a monotonic timer
started at the first call's time less the Standby lead, ticked by a 100 ms
`QTimer` (not per frame), with a 4-beat **count-in** shown (and spoken if
calls are spoken). Pause holds the clock. The engine change is to make
`Rehearsal`'s source of calls and time pluggable: `callsOf(doc, show,
filter)` stays, `callsOfList(doc, list)` is added, and `position()` is fed
by either the Show (as now) or the internal clock. Scoring, the Gate,
the hook into `ShowControl::run()`, the hazard park and the report do not
change.

### Output

As on the Shows tab: real output is held, the list does not run for real,
the GO is scored, not carried out. The Run tab shows the list advancing as
if it ran (the cue on standby, the cue that would be live) in the Rehearse
colour, so the student sees their place, and the rig view (if open) shows
the would-be look from preview.

**Scored on the rig (Rehearsal mode only):** in Rehearsal mode, the start
box has **Run on the rig** (on by default there): the GO goes out for real
*and* is scored. This is the 2.4a idea that Q445 set aside for Design (a
list left live after End); in Rehearsal mode a list on stage after the run
is expected, it is a rehearsal. Design keeps the held, scored-only run.

---

## Out of scope here

Count-in and per-student score history beyond the report (the follow-ups
list's item 1), following outside timecode (item 4), the game view (2.4b).

## Phasing, ROI

| Step | Days | Risk | Tests |
|---|---|---|---|
| B1 the flag, lock audit, mode button, Stop/double-click, open-in | 2 | M (lock audit) | `rehearsalmode_test`, appviews, cuerunner |
| B2 notes on the live cue, run kept | 1 | L | showtree notes, golog |
| A1 `Rehearsal` list source + own clock | 1.5 | L | `rehearse_test` (list, clock, count-in) |
| A2 Run tab / Show Tree entry, bar moved, cue sheet Called At | 2 | M (UI) | rehearse_test, cuerunner, showtreeview |
| A3 calling reference from a Rehearsal run; scored on the rig | 1 | M (live output) | rehearse_test, pmsrehearsal |

About 7.5 days. ROI: high for the classroom (students rehearse the list
they actually call, and tech rehearsals stop needing Design) and for the
February show's tech week (Rehearsal mode).

Help: getting-started.md (the modes) "Rehearsal mode", dress-rehearsal.md, shows.md "Rehearse" (lists),
show-tree.md; course: Level 1 lesson 5 (modes) gets Rehearsal, Level 3
calling lesson uses Rehearse a list. CHANGELOG line each.

---

## As built (2026-12-16)

Where the build differs from the proposal above, this wins.

- **The flag.** `Doc::setRehearsalMode()`, `isRehearsalMode()`,
  `isLocked()` (= Operate and not Rehearsal), `rehearsalModeChanged(bool)`
  emitted after `modeChanged` when both change. `setMode()` (either way)
  clears it. The programmer's show lock and autosave follow `isLocked()`.
- **What "editing open" means.** The Show Tree already edits in Operate
  (blind, reaching the stage on GO). What Rehearsal adds: **Play** in the
  Show Tree and the Workbench shows the cue in edit until the next GO or
  the next cue clicked. A click alone never puts a cue on stage: that is
  Design only (his rule 2026-12-23; it used to preview as Design does),
  `ShowTreeController::picksStayOffStage()`:
  `ShowTreeController`'s preview checks, `showtreeplay.cpp`,
  `ShowTreeView::previewCurrentCue`, `workbench.cpp` read `isLocked()`.
  Design-only structure (sub-cue conversion, AI plans) stays Design-only.
- **Mode switch.** One button kept (Q79 width): its word is the mode,
  Rehearsal in the new `StateColours::Rehearse` role (violet; pale gold in
  Red Shift; not amber, which is Standby's and Warn's). Its **▾** menu
  (MenuButtonPopup) has Design / Rehearsal / Operate. A click goes to
  Design from Rehearsal, as from Operate. **Ctrl+Alt+F12** is Rehearsal.
  Not in the Control menu (menu count flat).
- **App.** `slotModeRehearsal()`: from Design, `askBeforeLive()` (the
  programmer-edits and Teaching questions, factored out of
  `slotModeOperate()`), no Before the House Opens, the tab in front stays; from
  Operate, the show's PIN if it has one. `slotModeOperate()` from
  Rehearsal just locks. `slotModeDesign()` asks the PIN only when locked.
  Live Edit needs no PIN in Rehearsal.
- **Run tab.** `CueRunner`: Stop once, click loads, double-click goes to
  the cue when not locked; chip REHEARSAL; **Rehearse…** (`crRehearse`) and
  **Keep Timing (n)** (`crKeepTiming`) in the header; **N** notes the live
  cue (`noteLiveCue`). `ListRehearse` hosts a list rehearsal (bar under the
  message row, report after).
- **Keeping a run.** `RehearsalRun` (engine) hears `ShowControl::cueTaken`
  (GO only, main cues) in Rehearsal mode; a GO on a stopped list starts a
  run afresh; `keep()` = `ShowTreeController::setListCalledAt()`, one step.
- **Called at.** `Cue::calledAt` (`CalledAt=`), on the cue page's Timing
  tab for every main cue (folded at Student with the tab's rows),
  `Rehearsal::parseTime()` for what is typed.
- **The list's clock.** `Rehearsal(doc, listId, …)`: calls moved so the
  first is at `leadMs()` = 3 s count-in + the Standby time; a 100 ms
  timer; `setPaused()`; ends itself once every call is scored.
- **Run on the rig** (built 2026-12-16): `Rehearsal::setOnRig()`, taken
  only for a list in Rehearsal mode; the hook scores the GO and returns
  false so it runs; no output hold; `ShowControl::setRehearse(hook,
  sendsOut)` lets show control out go (`rehearsalHoldsOut()`); the
  OutputRuleKeeper stays rehearsing (hazards parked) -- a choice on the
  safe side, a hazard cue is not fired from a scored run.
- **This rehearsal** (built 2026-12-16): `Doc::rehearsalStarted()/Ended()`
  (whole seconds, this run of the app, not saved); the notes list's state
  filter offers it once there is a session and picks it the first time;
  the Run tab says how many notes the session took when it ends.
- **Leaving it** (built 2026-12-30): Rehearsal -> Design without the
  leave-Operate box when nothing runs. Rehearsal -> Operate is no
  `Doc::modeChanged()` (the mode was Operate all along): Before the House
  Opens is offered (`App::offerPreshowFirst()`), and
  `App::slotRehearsalModeChanged()`, `EditLive` and `LayerRides` turn Blind,
  Edit Live and the rides off, as the other mode changes do.
