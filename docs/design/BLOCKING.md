# Blocking (board Q211)

> Blocking: named sets of target positions (and line/area shapes) chosen per
> cue and tracked forward; drag on the plot edits the cue's blocking; every
> view, Focus, coverage and Show Review use it. (user, 2026-11-03)

Since 2026-12-24 a drag no longer edits the cue's blocking by itself:
[Moves in a cue](#moves-in-a-cue-2026-12-24).

Some numbers put the performers on the apron. With one position per target
the only way to light them there was a second target and a second look.
With blocking, looks keep aiming at the same targets and the targets move
per cue, so one look ("Front Rank warm") works wherever the people stand.

Since 2026-12-27 it is a feature of the show, off in a new one (View ▸
Workspace ▸ Custom…): off, nothing here is shown, and a cue that
names a blocking still plays it
([CUE_PAGE_ROWS.md](CUE_PAGE_ROWS.md#blocking-on-or-off)).

Not "formation": that word is the line spread (Q197/Q206, the Formation
palette). Theatre calls where people stand *blocking*, and its marks *spike
marks*; the course uses both words.

No new tab, no new playback path: it attaches to the stage targets and adds
one tracked cue property.

## Model

- **Blocking sets** live on `MonitorProperties` (`blockingSets()`: id, name).
  Id 0 is **Default**: today's positions, always there, never stored as a set.
- **Overrides** live on each `StageTarget`, keyed by set id
  (`StageTarget::Blocked`): a position *offset*, and for a line its points,
  for an area or kit its footprint. A target with no override in a set stands
  where Default puts it. Deleting a set drops its overrides; deleting a target
  drops its own.
- **One reader.** `MonitorProperties::targetPosition(t, blocking)`,
  `targetLinePoints()` and `targetFootprint()` are the only way to read where
  a target is. `targetAimPoint()` (and so AimSolver, AreaCover, the follow
  spot, beam landing, the plan views, the rig view, Focus and Show Review) goes
  through them. `blocking` defaults to `MonitorProperties::currentBlocking()`.

### Which blocking

- **Live**: `MonitorProperties::liveBlocking()`, an atomic id. A Show Tree
  cue's Collection carries its cue's resolved blocking (set when it is baked,
  not saved); `Collection::preRun()` sets the live blocking before it starts
  its scenes, so the scenes it starts aim at the new marks on their first
  frame. Running scenes that stay up (a look shared with the cue before) are
  re-aimed over the cue's fade in (`Scene::requestReaim(fadeMs)`). The last
  cue to GO wins when two lists run; a hit leaves the blocking alone unless
  it has one of its own.
- **Everything else** (Blind, the Studio plot, plan views, Show Review):
  `BlockingScope` (engine/src/blocking.h) sets a thread-local blocking for the
  duration of a computation on the UI thread. `currentBlocking()` is the scope
  if one is open, else the live blocking. The MasterTimer thread never opens
  a scope, so live output is untouched by what a view previews.
- **Preview** plays the cue's Collection, so it sets the live blocking to the
  edited cue's, the same way GO does.

### The follow-spot stick

The stick **flies** the followed target; it never moves it in the show
(2026-12-30). `StageTarget::fly()` lays the flown place over what the show
has: every reader of where a target stands now gets it (the beams, the plot,
the rig view), and nothing that reads or writes the show does: saving, undo, a
cue read on its own (an open `BlockingScope`), a drag's sums. So nothing has
to be put back when the cue ends, and there is nothing to put back in the
wrong cue.

- **A cue that says nothing about the target carries the flight on**; one that
  puts it somewhere else wins, over its own fade, followed or not. The rule is
  one compare: the flight holds while the live blocking has the target where it
  took off from. An edit of that place (a drag, a typed move, an undo) ends it
  the same way.
- The follow released, the target glides back to where the live cue has it,
  over the cue's fade. With **Persist** it stays where it was flown until a
  cue moves it, a follow spot set to **Snap to Target** takes it, or Design and
  Operate change over: a run starts with everyone where the show has them.
- **Where a follow spot starts** (the owner's rule, 2026-12-29), settled by
  `Blocking::startCue()` on the MasterTimer thread before the cue's scenes
  build their first frame, one answer a target (`Blocking::startOf()`):
  1. The cue places the target: there, whatever was flown or remembered, which
     is forgotten. "Places" is the cue's own move, as `cueTargetMoves()` has
     it: it stands somewhere else than in the blocking the cue before leaves
     (`Collection::blockingBefore()`, baked beside `blocking()`). So going back
     to that cue puts it there again.
  2. A follow spot is on it already: it carries on.
  3. Else, for a follow spot that starts on it, where one last had it
     (`StageTarget::heldIn()`, a place of the target's, not of the lights:
     they may have been on someone else since). It holds while the show has the
     target where that flight took off, and for this run. **Snap to Target**
     starts where the show has it.

  `BlockingScope(doc, cue)` reads the same without starting it, for Move in
  Black.
- **The lights**: one that is out as the cue starts is there on its first
  frame, one that is lit goes there from where it is over the fade
  (`Scene::followLightsOut()`; only in a scene with a follow spot look). All
  other scenes fade a dark light's pan and tilt like any other channel.
- **A push takes over from the cue's move**: `FollowSpotMover` starts the
  flight where the beam is at that moment, not where the cue had it going, and
  closes the lights in on it over 0.4 s. A stick held since before the cue
  started doesn't count until it moves or the lights are there. It ends as any
  flight does: a cue that places the target, or the follow spot released.
- A wand held by a person (`PixelPath::heldCentre`) goes with them, flown too.
- An undo on the plot puts the rig back from a snapshot, which has no flight in
  it. The flight outlives it (`StageTarget::takeFlightOf()`), unless what was
  undone is the target's place.
- **Move in Black** plans the next cue under `BlockingScope(doc, cue)`: that
  cue's blocking, and every target where its GO will start it, so a dark light
  waits where the follow spot comes on.

Until then the stick wrote into the live cue's blocking and the follow's end
wrote the old place back -- into whichever blocking was live by that time. A
move recorded in the next cue was lost with no word and no undo step; with
that cue in Default, the target's home went, and every move recorded from it
shifted (`Blocking_Test::flyingASpotNeverWritesTheShow`).

In Design, for an Aim look open in the Workbench, the stick follows the
rule of [Moves in a cue](#moves-in-a-cue-2026-12-24), as a drag does.

### Tracking

`Cue::blocking`: invalid (unset) = what the cue before it in the list has; 0 =
Default, explicitly; n = set n. The first cue of a list starts from Default; a
skipped cue is passed over, like everything else that tracks; a sub-cue's
first starts from its parent cue. `ShowTreeController::cueBlocking(cueId)`
resolves it; the bake caches it on the Collection so nothing walks the list
per frame.

### Hot path

Resolving is a hash lookup under the target's existing position mutex: no
allocation per tick. The cue's resolved set is cached on its Collection at
bake time.

## Moves in a cue (2026-12-24)

Asked for after a target dragged to rehome it changed 22 cues: "we need to
make sure target movement is on purpose and not because we happen to be in a
specific state", "might be something we just record for a cue and add it as a
tracked set of information in the tree". Agreed with the user, 2026-12-24.

- **A drag is for one thing at a time, and the plot says which**
  (`MonitorGraphicsView::dragFor()`): the target's **home** (Default),
  whichever cue is open; the **cue**, only while **Record Moves in Cue** is on;
  a **set** picked by hand in Blocking ▾. When the open cue already moves the
  target, a drag with nothing recording changes nothing and asks: its home, or
  the cue. The same rule for a line's points (refused with a notice), a hand
  prop dropped or given, and the stick on an Aim look in Design.
- **Recording is not a place to be left in.** `setRecordingMoves()` holds the
  cue it records in; another cue picked, that cue gone, Operate, another tab or
  **Done** ends it. It is never saved. A set picked by hand ends the same ways.
  The plot's lock holds homes, so a move can be recorded on a locked plot.
- **Storage is unchanged**: moves are still blocking sets, so a show made
  before plays the same. What is new is reading and editing one cue and one
  target at a time (engine/src/showtreemoves.cpp):
  - `cueTargetMoves(cue)`: the targets whose place differs from the cue
    before (own), and those still away from home (tracked, with the cue that
    moved them). A set named again further down the list is not a move.
  - `recordTargetMoves(cue, states)`: changes that cue and those after it,
    until a cue that moves the same target itself or is set to Default; its
    sub-cues too. Never a cue before it. A set that other cues play as well is
    copied, named after the cue; one nobody else plays is changed in place.
    One Show Tree step, which the plot's Undo reaches too.
  - A cue left with no moves goes back to tracking.
  - `keepTargetMoves()` (in `edit()`): a set holds the place of every target,
    so a cue moved, copied, swapped, made a sub-cue or left with another cue
    before it would bring places it only tracked. Each cue keeps the moves that
    were its own there, and the rest is what tracks in where it is now; its set
    is changed, or copied when another cue plays it, as in `recordTargetMoves()`.
    In Operate the set on stage is never changed: the cue has another at its
    next GO. A cue that names a set and moves nobody (a set named again), and
    one set to Default, say where everyone is: they stay whole. Skip doesn't do
    this: it is for tonight, and unskipping must give back the same show.
- **A home moves alone** (`StageTarget::moveHome()`): sets hold offsets from
  home, so each one that moves the target is changed by as much the other way,
  and a recorded place stays where it was recorded. Not with a venue applied:
  its fit carries the recorded places along.
- **In the Show Tree** a move is a row under its cue (*Target Announcer
  to DSC*, *to home*, *to off stage*), grey with the source cue and ⤳ n where it
  tracks. Its menu: **Target … To ▸**, **Move on the Plot…**, **Send Home in
  This Cue**, **Delete Move**. The row, the undo step and the menu use the words
  the command line takes: `target Announcer to DSC`.
- **The track** (`TargetTracksView`, on a move row's page only: the track is the
  target's, not that of a layer aimed at it): the end of the cue's own move is dragged
  there with no switch, since picking the row says which move is meant. The
  start is another cue's to change, a tracked move the cue's that made it: both
  link there. The drag previews through `setPreviewTargetState()`.
- **Stage change or lighting move** is worked out per cue, never set
  (`targetFollowers()`): one list of positions, since the same person matters
  to light in one cue and not the next. A layer follows a target when it aims
  at it, has an effect that starts from it, or aims at a prop in its hand. The
  move's row names those layers, or says *no lights follow*. Only a follow
  spot's layer (`targetsFollowedBy()`) says where its subject goes.
- **Trying a move** (`StageTarget::setPreview()`): the readers answer with it
  for that set until it is cleared; nothing recorded changes, and a cue read on
  its own (an open `BlockingScope`) doesn't see it. A board's fader sets it part
  way (`setPreviewTargetMove()`). Another cue, Operate, or a run ends it.
- **Points** (`StagePoints`): nine stage areas found from the deck and the
  centre line, and the show's own marks (targets that aren't people, lines or
  hand props). Not stored: a target within 0.15 m of a point is at it, so the
  row says so whichever way it got there. A mark dragged on the plot carries the
  moves that go to it, in one undo step with the mark, and says which cues. An
  area that shifts because the deck was edited carries nothing: those rows read
  as distances again.

## Props someone holds (2026-11-14)

Asked for: "for props like staff and others .. can we assign to a person
to 'hold' and would move with them .. should be cued as to when they get
the prop and when it's taken from them" and hand-held IR candles, "just
that they have them on cue and they lose them on cue". Decided with the
user: who holds a prop is part of Blocking; a held prop changes nothing
an Aim covers ("given it's lit it won't matter"); a candle starts full on
every On and can be dimmed.

- **Which kinds.** `StageTarget::isHandPropKind()`: **Staff** and
  **Candle**, two new target kinds (no generic "prop" kind existed; the
  stage props -- Steps, platforms, scenery, the Box, the fountain -- are
  structures, not targets, and nobody carries them). A Person is never one,
  and only a Person holds, so a hold can never loop. The wand stays a pixel
  fixture with its own `heldBy` (FOUNTAIN_WAND.md); it now reads its holder
  through the same `MonitorProperties::holderFeet()`.
- **Model.** `StageTarget::Blocked` gains `hold` (Unset, OwnPlace, HeldBy,
  OffStage) and `holder`. Default's hold is kept as `m_blocked[0]` (only a
  hold: Default's place is the target itself). `StageTarget::holdIn(set)`:
  the set's own hold, else Default's, else OwnPlace -- so a set that says
  nothing about a prop does what Default does, as with places.
- **One reader.** `targetPosition()` of a held prop is
  `handPoint(holder, blocking)`: the holder's place in that blocking, feet
  on the deck under them, a hand to their right (-X, 0.25 m) and 0.1 m
  in front, at 55% of their height. `targetHolder()` and `targetOnStage()`
  say who has it and whether it is drawn. The check is a kind compare, so
  no other target's read changes; nothing new runs per frame.
- **Cue tracking** is the blocking's: a cue that sets a blocking whose hold
  says "held by Ann" is where she gets it; a later cue with a blocking that
  says otherwise is where it is taken (put down, handed on, or off stage).
- **Light.** Aims, area cover and the solvers read the person, never the
  prop: nothing in them looks at a hand prop (tested).
- **UI.** The plot's right-click: Held By ▸ (Its Own Place, Not on Stage,
  each person), Give Each a Prop ▸ (Staff, Candle: one new prop in each
  selected person's hand, one undo step), Lit By ▸ for candles. A prop
  dropped on a person (within 0.6 m of where they stand) goes into their
  hand; dropped elsewhere it is put down there. All in the blocking the
  plot shows. Edit Target's Subject offers Staff and Candle; a staff's
  Height row is its length.
- **Candles** (`CandleRemote`, engine/src/candleremote.h): one Generic >
  IR Candle Remote fixture (Select + Window, the blaster's chart). What a
  candle shows comes from the Select channel as the plot already reads
  fixture output (`Fixture::valuesChanged`, UI thread), a change of Select
  or Window being one button press: On lit full, Off dark, Candle flicker,
  Light steady, Dim one step down, Brighten full. Unknown until the first
  button of the session (or Select's value when the Studio first opens).
  The plot animates the flicker only while it paints the candle; the rig
  view marks it with two sparks. A candle's `litBy` names its remote;
  unset = the only one in the show.
- **Presses don't track** (0.4.6). Dim and Brighten carry `Press="true"`
  in the definition (`QLCCapability::isPress()`; an older build ignores
  it): a channel with one never fades, and the Show Tree sends a press only
  in the cue whose own layer sets it. Every other cue of a list that
  presses there gets a generated guard scene, its last member, holding
  Select at what tracks with presses as 0, or 0 where nothing sets it
  (`ShowTreeController::pressGuards()`, engine/src/showtreepresses.cpp) --
  so a Back to a cue it tracked into, a jump, a later Window change or a
  Release to a base cue that has it sends nothing. Back to the press cue
  itself, or a chase through one, still presses: Show Review CUE-17.
- **File.** `<Blocked Set="2" Hold="held" HeldBy="7"/>`, `Set="0"` for
  Default's, `Kind="staff"`/`"candle"`, `LitBy="12"`. An older build reads
  the kind as a plain mark and skips a Blocked with only a hold (and every
  Set="0"): the prop is a mark at its own Default place.

## Venues: offsets, not absolute positions

A blocking stores **offsets from Default** for positions. A venue (Q128)
moves a target's Default position (`m_base` holds the show's, `position()` is
the venue's). With offsets, the apron blocking stays "1.8 m downstage of
where they usually stand" in every venue, which is how the blocking is
directed: if the venue's stage is shallower and the venue pulls the mark
upstage, the apron mark comes with it. Absolute positions would leave the
apron mark where it was in the last room, possibly off the edge. With no
venue applied the two are identical.

Line points and footprints are already relative to the target's centre, so a
blocking stores them as they are (a shape, not a place).

## UI

- **Cue page** (Show Tree): a *Blocking* row: a combo (`Tracks (Apron
  number)` for an unset cue, `Default`, each set), *Save Positions as
  Blocking…* (a copy of where they stand in this cue, used from it on) and
  *Rename…*. The same *Save Positions as Blocking…* is in the Studio's
  Blocking menu and on its empty-plot right-click: the crew's "store a formation".
  A cue that changes blocking shows a small flag in the tree's flags column,
  with the set's name in the tooltip.
- **Lighting Studio plot**: a *Blocking ▾* button in the toolbar (not the
  footer: it is full, and widening it moved the plot) (`Default`,
  `Cue in edit (…)`, each set, *Save Positions as Blocking…*). Dragging
  writes the picked blocking for whatever is selected (one target or many);
  how the plot selects and groups is the Studio's own rule. When it is not Default a banner over the plot reads
  "Moving targets in: Apron number" and each moved target leaves a dashed
  ghost at its Default place. In Default, a drag moves the target itself, as
  before.
- **Show Review**: `BLK-1` "A blocking leaves a target where no light can
  reach": for each set a cue uses, the Aim looks at a target with an override
  are checked with the existing reach logic (`AimSolver::reach`) under that
  blocking.

## Off the stage (2026-12-10)

`Blocked::hold = OffStage` applies to any target, not only a hand prop, in a
non-Default set: `MonitorProperties::targetOnStage()` is false for it there,
and for a hand prop whose holder is off stage. Default is always on stage
for a non-prop (setTargetHold refuses it; only the set's own hold is read,
so a damaged file cannot take someone off in Default). "Back on stage" is no
hold at all (nothing stored). Everything that draws or offers a target asks
`targetOnStage()`: the plot (`targetInScope`), the rig view, the plan views,
the Library's Targets and the effect's Starts From pickers, the follow-spot
mover; the Layers list greys it. A look aimed at it keeps the target's
position, so the lights do not move: Show Review BLK-02 warns. Undo is a
TargetBlock step on the plot. Files: `Hold="off"` on the target's
`<Blocked Set=...>`; an older build reads such an entry as empty and shows
the target on stage.

## File format

```xml
<StageTarget ID="3" Name="Front Rank" X="0.000" Y="3.000" Z="0.000">
  <Blocked Set="1" DX="0.000" DY="1.800" DZ="0.000" W="6.000" D="1.500"/>
  <Blocked Set="2"><LinePoint X=".." Y=".." Z=".."/>...</Blocked>
</StageTarget>
<Blocking ID="1" Name="Apron number"/>
```

and `Blocking="1"` on a `<Cue>` that sets one. An older build skips both
(it sees Default everywhere). An old show loads with Default only, and its
output is byte-for-byte what it was (tested).
