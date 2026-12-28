# The Student cue page (0.7, UX review Redesign B)

Owner decided 2026-12-15: build it now (with the compact stage pane, S).

Since 2026-12-27 the page is laid out in rows, with one order at every level
and no drop box, and since 2026-12-28 Cueing comes before Fades and the notes
are under every tab: [CUE_PAGE_ROWS.md](CUE_PAGE_ROWS.md). The fold and the
rest of the tabs at Student are still as below.

## The problem (review F3)

The one thing a student does on the cue page, ten times a lesson, is drop a
group on **Layers**. At Student the drop box was the last thing on a long
page, under rows no lesson uses (several of them greyed by the level, still
rows to read past).

## What Student gets

The cue page's **Edit** tab, top to bottom:

1. The context bar and the tabs (unchanged).
2. **Cue**: Number, Name.
3. **Cueing**: Next cue plays on. **Fades**: In, Out.
4. **More Cue Settings (N) ▸**: one closed row (`stCueMore`). It holds Text
   colour, Calls, Sub GO, Controls here, Reuse, Blocking, the hit override and the
   **Timing** tab's rows (Advance, Sub-cues, At timecode, Timeline, Don't
   move in black, Skip, Fast, Spotter may resume, Burst limit, Needs). N
   counts the ones this cue has. Opened, each shows in the row it belongs
   to, and when any is greyed by the level a line says so
   (`stCueMoreLevel`: View ▸ Workspace ▸ Standard), so nothing is a dead end.
5. **Layers** (its list open, unless the student closed it), then **Cue looks**.

The tab bar is **Edit · Tracking**: Timing's rows are on Edit, so its
tab has nothing and drops out (the existing "a tab with nothing hides" rule).
An action that asks for the Timing tab at Student gets Edit with the fold
open. The fold's state is kept for the session, like the tab.

Standard (since the 0.7 depth plan, D1, decided 2026-12-19): the same order
and the same fold for Edit's rows; Timing stays its own tab, its rows open
there. Advanced: the page exactly as built (a test compares the rows). The
fold is `MoreFold` (ui/src/morefold.h), meant for every page's Tune it rows.

## How

`ShowTreeView::applyStudentCuePage()` runs on `ShowLevel::changed`. It
remaps Timing's rows to Edit; the order never changes. Visibility goes through one rule, `cueRowShown()`:
wanted by the cue, on the current tab, and not folded away.

## Not done here

- The **Layers** label stays (the course says "under **Layers**" ten times);
  "Lights in this cue" goes with the Level 1 re-save and pictures (Redesign C).
- Cue looks still shows for a cue without one (it takes palette drops).
