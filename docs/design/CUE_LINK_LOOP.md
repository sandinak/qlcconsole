# Cue Link and Loop (0.7, console parity G4)

A cue can say what the list plays after it: another cue (**Link**), or an
earlier one again, a number of times or until GO (**Loop**). Eos has Link and
Loop on a cue, Hog and MA have the same; we had only a whole list set to
Loop. The depth plan's critical pass (docs/design/DEPTH_PLAN.md) failed task
4, *make the pre-show cue repeat until GO*, for want of it. Approved
2026-12-21.

## The model

`ShowTree::Cue` has `link` (a cue of the same list) and `loop`:

| `loop` | It is | Plays |
|---|---|---|
| `LoopNone` (0) | a link | after this cue, that cue, every time |
| N (2 to 999) | a counted loop | the cues from `link` to this one, N times in all, then on |
| `LoopUntilGo` (-1) | a loop until GO | round by itself until a GO |

One pair of fields, on the loop's **last** cue. Not a separate "loop" object
over a range: a cue that is moved, copied or deleted then carries it, and the
page has one row. Bake puts them on the chaser's step (`ChaserStep::linkTo`,
by function, so an index never goes stale, and `linkTimes`). Saved as
`Link=` / `Loop=` ("go" or N) on the cue and `LinkTo=` / `LinkTimes=` on the
step; nothing is written for a cue without. An older build ignores them and
plays the list straight through.

## What GO does

- **Link**: GO, or the cue's own Auto-follow, plays the cue linked to.
- **Loop N times**: GO steps through it like any cues, going round included.
  A counted loop of cues that wait for GO is a legal thing (two bumps, four
  times).
- **Loop until GO**: a GO at **any** of its cues plays the cue after the
  loop's last. The operator pressing GO to start the show doesn't know or
  care which walk-in look is up. The list goes round only by itself, so its
  cues are on Auto-follow; one that waits for GO would stop it, and the GO
  it waits for leaves. The page's hint, the typed command's answer and Show
  Review (CUE-19) say so. We don't set the cues to Auto-follow ourselves:
  the times are the operator's.
- At the list's end, GO out of a loop finds nothing after it: the list ends,
  as after any last cue.

Where it is played: `ChaserRunner::linkedNext(from, byItself)`, asked before
the plain next step by `getNextStepIndex()`, `computeNextStep()` and the look
ahead, so Move in black, crew calls, output rules and the Run tab all see the
same next cue.

## Edges

- **Back** goes to the cue a link or a loop came from, one level (then the
  cue before, as ever), and puts the loop's count back with it. Back into a
  counted loop that was over leaves it over.
- **A jump** starts every count again; Back after it is the cue before.
- **Skipped cues**: a skipped cue's link isn't taken; a link to one plays the
  next cue that plays.
- **One cue left** in a loop (the rest skipped): it stays up, its hold
  counted again. Letting go and starting it again would dip. The page and the
  command refuse a one-cue loop: a cue that waits for GO already stays up.
- **The state on stage**: going back to an earlier cue by a link or a loop
  is a jump to the tracked state (`restack()`), so a cue looks the same the
  third time round as the first. The rule of docs/design/SHOW_TREE_DESIGN.md:
  however you get to a cue, it looks the same.
- **Hazards**: an Auto-follow after a GO carries that GO's stamp, so a
  hazard cue in it fires. Round a loop, or back by a link, with nobody
  pressing, the stamp is dropped (`m_stepStamp = 0`): a hazard fires the
  first time through and never again until a GO brings it.
- **Editing**: `followLinks()` runs after every edit of the tree. The first
  or last cue of a loop deleted, or made a sub-cue, the loop closes on the
  cues left; a link to a deleted cue goes to the one after. A pre-show loop
  never comes undone, running on into the show, because a look in it was cut.
- **Copies**: a duplicate goes on to its next cue; a loop pasted whole loops
  its copies; a copied list keeps its own.
- **Not for**: sub-cues, hits, a list a timeline clocks (its times say
  when), Random, Ping-pong or Backward orders.

## Three depths (UX-86)

- **Use it**: **Then ▸ Loop from cue** is a working loop until GO in one
  pick: it starts at the first of the cues that Auto-follow into this one.
- **Shape it**: which cue, and how many times.
- **Tune it**: nothing more. Typed: `link <cue>`, `link off`,
  `loop [<cue> thru <cue>] [<times> | go]`, `loop off` (on any cue of the
  loop: the innermost one round it ends).

The row sits under **Next cue plays on**: folded in **More Cue Settings**,
counted with ●, at Student and Standard; open at Advanced. No menu item.

## Left out

- A link to another list's cue (Eos has it): a list hands over with show
  control or a hit. The Eos import still reports those.
- A loop's end that fades differently from a GO, and a loop for a set time.
