# Rehearsal mode, and Rehearse from the Run tab and Show Tree (0.7)

Status: **proposal, awaiting the owner's pick** (2026-12-15). Line: `next`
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
| Hazards: arm before firing, spotter calls | as now | **as Operate** | yes |
| Edit cues, looks, timing, notes (Show Tree, Workbench, cue sheet) | yes | **yes** (see "Edit scope") | no (Edit Live only) |
| Patch, fixtures, universes, show settings | yes | **no** (as Operate) | no |
| Stop | one press | **one press** | two presses (3 s) |
| Run tab double-click | jumps | **jumps** | loads (STANDBY) |
| Leaving it | — | **no PIN, no prompt**; to Design asks Keep Running / Stop the Show and Edit, as Operate does | the show's PIN |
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
