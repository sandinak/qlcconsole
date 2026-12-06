# Control Map places: songs, layers, effects and scoped faders

Status: **decided** (board Q422-Q430, 2026-12-04; see *Decisions* below,
which override the proposal where they differ). Part A (ctlmap-3) is being
built on `feat/053-ctlmap-places-a`; Part B is not built. Covers two
roadmap items:

- **ctlmap-3-button-places**, *Control mapping 3: places for Control Map
  buttons* (M, target 0.5.3);
- **ctlmap-4-layer-effect-faders**, *Control mapping 4: layer and effect
  places, scoped faders* (M-L, target 0.5.4).

Read with [CONTROL_SCOPES.md](CONTROL_SCOPES.md) (the two layers, decisions
Q295-Q324), [SCOPED_CONTROLS_2026-11-22.md](SCOPED_CONTROLS_2026-11-22.md)
(the scoped model, §1), the audit's §5
([CONTROL_SURFACES_AUDIT_2026-11-17.md](CONTROL_SURFACES_AUDIT_2026-11-17.md))
and the help, [control-surfaces.md](../features/control-surfaces.md) ("Where
a trigger works", "What a control can do"). Code read on `origin/main`
`b98293e77`.

---

## Decisions (2026-12-04)

Branson's board answers to the open questions in §8. Where one differs from
the recommendation, the body of this note says the decided rule.

| Q | Open question | Answer | What it means |
|---|---|---|---|
| Q422 | CP1 songs for hits too? | **B** | The song place applies to triggers **and** hits together: a hit may live in a song (`HitScope::Section`), so the pad's RT, the phone page and VC buttons follow songs too (A1). *Differs from the recommendation (A).* |
| Q423 | CP2 a narrower trigger on a show list's GO / Back control? | **A** | Refused at Learn, naming the GO; a file holding both keeps the GO and disarms the other (A3). |
| Q424 | CP3 which board jobs may have a place? | **A** | Only the show things: Flash group N (and, in Part B, a group's level N). The console jobs stay everywhere; S3 moves them to this computer (A2). |
| Q425 | CP4 the order of places | **A** | cue > layer > song > list > production > effect > everywhere (`placeRank()`). |
| Q426 | CP5 how long is a layer's place? | **A** | While that layer is on stage in that list, tracked across cues, until it is released or replaced (B1). |
| Q427 | CP6 what a layer fader sets | **B** | The layer's level as a value, picked up at the level it plays now, able to go above it to full (B3). |
| Q428 | CP7 when does an effect ride end? | **B** | When the effect stops (the VC effect control's rule), **not** at GO (B3). *Differs from the recommendation (A).* |
| Q429 | CP8 Store on an effect ride | **A** | Store writes the parameter into the effect and says how many cues use it (B3). |
| Q430 | CP9 a group level / speed master at a place, when its place ends | **A** | Kept where the fader left it (a master): it does not go back to full (B3, §4). *Differs from the recommendation (B).* |

Q422-Q425 shape Part A (built now); Q426-Q430 are Part B's, recorded here so
Part B starts from them.

---

## 0. Where it stands

**Most of what the ctlmap-3 roadmap line describes is built.** Its text --
*"Control Map bindings get a place like hits; narrowest armed wins; step
through at the same place; lamps follow"* -- shipped in train 053j
(`2317e08ef`, 2026-11-24, `feat/053-control-button-places`) and the Q303
step-through fix after it (CHANGELOG, *a pair that steps through keeps its
turn*). The roadmap item still says *open*; it should say what is left,
which is this note's Part A.

| Piece | Built? | Where |
|---|---|---|
| A trigger has a place: cue, cue list, production, everywhere (Q295) | **Yes** | `ControlMap::PlaceScope`, `Place`, `Binding::place`; **Works** in Assign to Control… and in the Control Map table |
| Narrowest armed place wins (Q296), said at Learn | **Yes** | `ControlMap::isPlaceLive()` (the hits' rule, `ShowTreeController::isHitPlaceLive()`), `placesText()` |
| Same place: refused, or **Step Through Them** (Q297, Q303) | **Yes** | `setBinding(…, stepThrough)`, per-place turn |
| Lamps say what a press would do (CS3) | **Yes** | `ControlMap::lamp()`: dark / dim / bright / two blinks |
| A place that is deleted widens the trigger as a hit's does | **Yes** | `fixPlaces()`, `placeNote()` |
| A place from a newer build is kept, disarmed, saved back | **Yes** | `NewerPlace`, `Place::newerScope/newerOf` |
| Fader pick-up (Q299, ctlmap-2) | **Yes** | `FaderPickup`, S2 facts in the profile |
| Board jobs (Q355): Sub GO, Blackout, Flash group N, Tap N, group level, effect speed / size... | **Yes, everywhere only** | `setBinding()`: *"a board job is everywhere"* |
| **A song (section) as a place** | No | `PlaceScope` has no Section; `ShowTree::HitScope` neither |
| **A place on a board job** (Flash group N in song 2) | No | forced to Everywhere |
| **GO / Back of a show list never shadowed** (audit §5.4 rule 1) | No | a narrower trigger on the same control wins over a list GO |
| **The board's Shift key and stop-chord keys as owners** | No | `ControlOwners` has no Shift kind; the map never offers it, but Assign to Control… can take it by a press |
| **"Controls here" in the Show Tree inspector** | No | audit §5.5 |
| **A trigger a newer build knows is kept** | No | `ControlMap::loadXML()`: *"A target a newer build knows and this one doesn't: left out"* -- dropped on save |
| **Layer and effect places** (Q295, Q302) | No | `NewerPlace` reserves the strings |
| **Scoped faders / rides** (Q298, Q321) | No | the fader jobs exist only everywhere |

So: **Part A (ctlmap-3) is the finish of button places**: songs, jobs at a
place, two safety gaps, findability and file safety. **Part B (ctlmap-4)
is layer and effect places plus rides.**

---

## 1. The problem, in his terms

*An operator on a busking show.* "Pads 1-8 are this song's hits. When the
next song starts they should be the next song's hits, without me paging."
Today a trigger can be at a cue, a cue list or a production. A song is
neither: a song in a {S}.{P}.{II} list (Q190) is a run of cues, so a pad
for *Everybody Scream* has to be learned once per cue or left on the whole
list. The Show Tree already knows the songs (`ShowTree::sectionsOf()`), the
Run tab steps by them (Next Song), and his numbering scheme exists for this.

*The same operator, on faders.* "Fader 3 is the truss wash while the truss
look is up; fader 4 is how fast the chase goes in this song." Today a fader
can be the Grand Master, a group's level, a speed master or every effect's
size, and only everywhere. There is no "this layer's level" and no "this
effect's speed", and nothing that ends when the song does.

*A student.* "I pressed the pad that was GO and it fired a strobe." Today
that can happen: a show's list GO on pad 1 everywhere plus a hit on pad 1
in cue 2.3 means pad 1 is a hit in cue 2.3 (Q296's narrowest-wins). The
desk's own GO (this computer's, `DeskRecord`) can't be taken, but a show GO
trigger can be shadowed without a word at Learn beyond the *except* line.

*Anyone opening a show on an older build.* A trigger a newer build wrote
(a ride, a job this build does not know) is dropped on load and gone on the
next save. dink runs builds side by side; a show touched there loses work.

---

## Part A -- ctlmap-3: places for buttons (the finish)

### A1. A song as a place

**Proposal.** A trigger may work **in a song**: the cues of one section of
one cue list. Offered in **Works** wherever the list has songs (a numbering
scheme or Manual section heads), between the cue and the list:

| Works | Armed while (Operate) | Armed while (Design) |
|---|---|---|
| In cue 2.3 | that cue is its list's live cue | the cue is selected, as today |
| **In song 2 Everybody Scream** | the live cue of that list is in that song | a cue of that song, or its section row, is selected in the Show Tree; or the Run tab's list's standby cue is in it |
| In cue list Act 1 | as today | as today |

- Identity: the list id plus `ShowTree::sectionId()` (the key, *"2"*,
  *"200"*, or *"#<head cue id>"* for Manual). A renumber that moves a song
  to another key carries its triggers (the same hook that moves section
  heads; `renumberSong()`).
- **Default place** at Assign to Control…: unchanged for every target
  (a hit at its own place; a list GO or a jump to a cue at Everywhere).
  The song of the cue you are on is offered in the list, so it is one
  pick, not a default that surprises.
- **Skipped songs** (running order, Q190): a song left out tonight is never
  live, so its pads are dark.
- A song deleted (its cues gone, or numbering set to None) widens its
  triggers to the list, as a deleted cue widens to its list today
  (`fixPlaces()`), said in the note.
- **Hits too (Q422 B).** A hit may live in a song as it may live in a cue
  or a list: `HitScope::Section`, the list's id plus the song's key
  (`Cue::scopeOf`, `Cue::scopeKey`; Scope="Section" ScopeKey= on its
  `<Cue>`). It is armed while the live cue of that list is in the song, so
  the pad's RT, the phone page, the Run tab's hit strip and VC buttons
  follow songs with no paging. In the Show Tree a hit is dropped on (or
  made with + Hit under) a song's section row; its "Hits" row sits under
  that section. A song that goes widens its hits to the list, and a
  renumber that moves a song carries them, as it does its name. An older
  build reads a song's hit as a production hit (wider, never narrower).

**Attaches to:** `ControlMap::PlaceScope` (one more value), `ShowTree::HitScope`
(one more value, for hits),
`ShowTreeController::sectionOfCue()` for the live test, the existing
`placeChoices()`, `placeName()` (*"in song 2 Everybody Scream"*), the Works
combo and the Control Map table. No new window, tab or menu item.

**Engine note.** `PlaceScope` is compared as an int today (*"a higher value
is a narrower place and wins"*) and cast to `ShowTree::HitScope` in
`isPlaceLive()`. Adding values breaks both. Replace the int comparison with
one `placeRank()` and keep the HitScope cast for the four shared places
only. A test pins the order.

### A2. Show things on board jobs may have a place

Q355's job list has two kinds of job, and only one of them is about the
show:

| Kind | Jobs | Place |
|---|---|---|
| **About the show** | Flash a group N, Jump to cue N (already a cue trigger), A group's level N (fader, Part B) | may have a place |
| **About the console** | Sub GO, Next / Previous song, Blind, Blackout, Fade and stop, Clear the selection, Edit Live Store, Tap N, Effect speed N, Effect size, Timeline Cycle, pages | everywhere, always; these become this computer's in S3 ([SURFACES_STATIC.md](SURFACES_STATIC.md)) |

So *Flash Truss* can be pad 5 in song 2 and pad 5 can be *Flash Floor* in
song 3. One snag: `ControlMap` keys a binding by its **target** (one
binding per target: `binding(target)`, the load's *"one control per
thing"*), so *Flash Truss* can't be on pad 5 in song 2 and pad 7 in song 3.
That stays: one control per thing, as hits. The map's job menu gets a
**Works** line for these jobs (the same combo as Assign to Control…).

### A3. GO and Back of a show list are never shadowed

Audit §5.4 rule 1, never built. **Proposal:** a control that holds a show
list's **GO** or **Back** (a `CueListTarget` or `CueListBackTarget`
trigger) at any place refuses a narrower trigger, in words:

> *Pad 1 is GO of Main everywhere. A control that GOes can't also do
> something else in one cue. Pick another pad.*

- A show file that has both (an older build, a hand edit) keeps the GO and
  disarms the narrower trigger, listed under **Who has it now** with the
  reason; nothing is deleted.
- The emergency stop is already alone on its control; this changes nothing
  there.
- **Jump to cue N** (a `CueTarget`) is not GO of a list: it may share a
  control by place (a per-song jump pad is the point of A1).

See open question CP2 (allow it with a louder warning instead).

### A4. Shift and stop-chord keys are owners

`ControlOwners` has kinds for the desk, the pad, the keyboard, the PMJ and
the show's listeners, but none for a **board's Shift key** (its layout's
`shiftChannel()`) or for the **other key of a stop chord** (the PMJ's Seq
with O, the P1-M's RECORD with STOP, the LPD8's Pad 8 with Pad 1). The map
never offers them; **Assign to Control…** takes whatever is pressed. A hit
learned on the APC40 mkII's Shift would fire every time the operator
reaches for Shift+STOP.

**Proposal:** two owner kinds, both not movable:

- **Shift** -- *"That is the APC40 mkII's Shift: it is held with STOP, GO
  and the Shift+ jobs. Pick another key."*
- **Stop chord** -- the chord key that has no job of its own on that board
  (the LPD8's Pad 8). A chord key that has a layout job (the PMJ's O =
  Blackout, Seq = Blind) keeps being the layout's, as today, and can't take
  a show trigger: it is in the stop.

Hazard Hold / Arm / Kill are desk roles already (`DeskRecord`, owner kind
Desk) and are refused today; a test keeps it so for every new place.

### A5. "Controls here" in the Show Tree

The audit's §5.5 findability piece. The Show Tree inspector of a **cue**, a
**song** (section row) and a **cue list** gets one read-only line:

> *Controls here: Pad 3 · Hit Stab · Pad 5 · Flash Truss (song) · Key F6 ·
> Scene Warm (everywhere, except here)*

Each name is a link that opens **File ▸ Control Surfaces… ▸ Control Map**
at that row (`ControlSurfacesWindow::openControlMap`). Nothing to edit
there; Assign to Control… stays on the right-click. No new tab, panel or
menu item: one line in the existing inspector, hidden when empty.

### A6. A trigger this build does not know is kept

`ControlMap::loadXML()` drops a `<Trigger>` whose `Target=` it does not know
(*"left out"*), so a 0.5.3 build that opens and saves a 0.5.4 show deletes
its rides. **Proposal:** keep such an element verbatim (its attributes, in
order) and write it back on save, never armed; the Control Map table lists
it as *From a newer version: kept, not used here*. This is the same rule
`NewerPlace` already follows for places, and must ship **before** Part B so
that Part B's files survive the builds in between.

### A7. What a press does across a change of place

Already built and tested (`m_pressed`, rule 9; `aReleaseActsOnWhatWasPressed`):
a button held while its song ends releases what it pressed. A1 adds the
song to the sweep; no new mechanism.

---

## Part B -- ctlmap-4: layer and effect places, scoped faders

### B1. A layer as a place

A **layer** in the Show Tree is a target (groups, sets, fixtures) with its
looks, in a cue; in a tracking list it carries on into the next cues while
the target stays the same (`ShowTree::Target::signature()`, D5) until it is
released or replaced.

**Proposal:** **In layer Truss (Act 1)** is armed while the live cue of that
list plays a layer on that target -- its own, or tracked in from an earlier
cue -- and ends when the layer is released, replaced by another target or
the list stops. In Design: while that layer's row (in any cue of the list)
is selected in the Show Tree or the Workbench.

- Identity: the list and the **layer id where it was learned**; the live
  test resolves the live cue's layers (`ResolvedCue`) and looks for one on
  that layer's target. A layer edited to another target ends its place (the
  learned layer's target is what counts), said in the note.
- **Offered from**: a layer row's right-click in the Show Tree and in the
  Workbench (one **Assign to Control…** item, the existing one; menu count
  flat).
- **Place order** (Q296 put a layer between the cue and the list; a song is
  new): **cue > layer > song > list > production > effect > everywhere**
  (Q425 A).

### B2. An effect as a place

Q302 decided: *a control on an effect is armed wherever that effect plays;
learn it on the cue to narrow it.* An effect here is an effect look (an
effect palette, `ShowTree::isEffectKey()`), and in the Classic view an EFX
or RGB Matrix function.

**Proposal:** **Wherever Truss Wave plays** is armed while the effect runs
on stage (`EffectScriptRunner::isPlaying(paletteId)`; a function's
`isRunning()` in Classic), in any list, any production, in a hit. It is the
widest place but one (above everywhere): an effect that plays nowhere arms
nothing. Learned from the effect's right-click (the look editor's effect
row, the Library's effect palette).

### B3. Rides: faders on a layer or an effect

A **ride** is a fader on one thing at one place. Q298 and Q321 decided its
life: *the value drops at the GO, the cue plays as written, Store keeps it
into the cue; rides drop at GO for every place.* Q300: no RGBW, pan or tilt
faders in Operate.

| Ride | What the fader does | Picks up at | Engine path (exists) |
|---|---|---|---|
| **Layer level** | the layer's intensity, as a value (CP6) | the level the layer plays now | an override layer at Edit Live's priority (`OutputLayer`, as `EditLive`): only the intensity channels of the layer's fixtures, under Highlight / Flash / Focus / Park; GM and Blackout apply |
| **Effect: Speed, Size, Rate, Spread, Intensity** | that parameter of that effect, as the VC effect control does; ends when the effect stops (Q428) | the effect's value now | `EffectScriptRunner::setParamOverride()` / `clearParamOverride()` (VC_EFFECT_CONTROLS.md), the role table there |
| **A group's level at a place** | the existing job (`GroupLevelTarget`) with a place | the group master's level | `FixtureGroup::setMasterLevel()` |
| **Effect speed N at a place** | the existing job with a place | the rate | `SpeedMasters` |

Rules for every ride:

1. **Armed only while its place is live**, as a button. A fader whose place
   is not live does nothing and the map draws it dim (*"Fader 3: Truss
   level · in layer Truss: not live"*).
2. **A layer ride drops at the GO** that changes the live cue (Q321), and
   at the end of its place, the stop, ALL OFF and a switch of mode: the
   override is cleared at once (no fade), the cue plays as written. A held
   fader is not followed after that until it is picked up again. **An
   effect ride ends only when the effect stops (Q428 B)**, the VC effect
   control's rule: a GO that keeps the effect playing keeps the ride; the
   stop, ALL OFF and a switch of mode end it as they stop the effect.
3. **Pick-up** (Q299) for every ride; a motor fader (S2's declared fact)
   is driven to the value when its place starts and after each GO, never
   while touched (the existing `sendFaderToMotor()`).
4. **Store keeps it.** The board job **Edit Live: Store** (and Edit Live's
   own Store) stores the layer rides into the cue the way it stores trims
   (`EditLive::store()`: into the look that sets it now, one undo step). An
   effect ride's Store writes the parameter into the effect and says how
   many cues use it (Q429 A: *"Truss Wave's speed: 3 cues use it"*).
5. **Never an edit in Operate by itself** (surface rule 8): a ride is a
   live override like a master; only Store writes the show, and Store in
   Operate asks for the show PIN as Edit Live does.
6. **Two rides on one fader at different places**: the narrowest live one
   has it (Q296); at the same place, refused (Q303: no stepping for
   faders).
7. **Group level and speed master at a place** are masters, not rides
   (Q430 A): when the place ends the fader is no longer armed, and the
   level or rate stays where the fader left it (it does not go back to
   full). The map draws the fader dim with *"kept at 40 %"* so the level
   left set is visible.

**In Design** a ride works the same on the preview (the place is armed by
the selection), so a song's faders can be tried while it is built. The
pages (Design editing of the open look) are unchanged and win their
controls while a page is on, as today.

### B4. What the operator sees

- **The map** labels a ride with its thing and place (*"Truss level · in
  layer Truss"*), dim when not live; the pick-up hint beside it (*"move up
  to 62 % to pick up"*), as the GM chip does.
- **The footer** says once when a ride drops with a value moved: a layer
  ride at a GO (*"Fader 3 let go of Truss level (GO). Store keeps a
  ride."*), an effect ride when its effect stops. Not on every GO with
  nothing moved.
- **The Board Log** gets a line per drop and per Store (the existing
  `SurfaceBoardLog::note()`), so a bench report shows when a ride ended.
- **Edit Live's popup** lists the pending layer rides with the trims
  (*"Truss · Intensity · 70% → 85% (fader 3)"*), so Store says what it will
  keep.

---

## 2. XML and old builds

All in the existing `<ControlMap>`; every addition is an attribute or a
value an older build already handles, except where said.

```xml
<Trigger Universe="0" Channel="53" Target="Hit" ID="41" Mode="Momentary"
         Scope="Section" ScopeOf="12" ScopeKey="2"/>          <!-- A1: song 2 of list 12 -->
<Trigger Universe="0" Channel="60" Target="FlashGroup" ID="3"
         Scope="Section" ScopeOf="12" ScopeKey="3"/>          <!-- A2 -->
<Trigger Universe="0" Channel="50" Target="LayerLevel" ID="907"
         Scope="Layer" ScopeOf="907"/>                        <!-- B3: layer 907's level -->
<Trigger Universe="0" Channel="51" Target="EffectParam" ID="214" Param="Speed"
         Scope="Effect" ScopeOf="214"/>                       <!-- B3: Truss Wave's speed -->
```

| Build reading it | Section / Layer / Effect place | LayerLevel / EffectParam target |
|---|---|---|
| this one | as designed | as designed |
| 053j to the build before this (places, no song) | `NewerPlace`: kept, never armed, saved back | **dropped** unless A6 has shipped there -- hence A6 first |
| 0.5.2 and older (no places) | `Scope=` ignored: **fires everywhere** (as cue places already do; accepted in SCOPED_CONTROLS §1.1: wider, never narrower) | dropped |
| QLC+ 4 | `<ControlMap>` is skipped as a whole | -- |

A hit in a song (Q422 B) is saved on its own `<Cue>` in the Hits section the
same way: `Scope="Section" ScopeOf="12" ScopeKey="2"`. A build before this
one reads an unknown hit Scope as Production: the hit fires anywhere in its
production there (wider, never narrower).

`ScopeKey` is new; an older build ignores it. A song's key is a string so
it survives a show renumbered by hand. No change to `<ShowTree>`.

## 3. Per computer, per show

Everything in this note is **the show's** (`<ControlMap>` in the show
file): places, songs, rides, jobs at a place. Nothing here is per computer.
The console jobs that stay everywhere move to this computer in S3
([SURFACES_STATIC.md](SURFACES_STATIC.md)); the pages, the desk roles and
the board's set-up are this computer's already.

## 4. Safety

- **The emergency stop** is untouched: everywhere, alone on its control,
  before every place (`EmergencyStopTarget`). No place, ride or job can be
  learned on its control or on a stop-chord key (A4).
- **This computer's GO, Back, STOP, Grand Master and Hazard Hold / Arm /
  Kill** are static (owner kind Desk) and refuse every show trigger, at
  every place, as today. A test per new place kind keeps it so.
- **A show list's GO and Back** can't be shadowed by a narrower trigger
  (A3).
- **Shift** can't take a trigger (A4); Fade and stop and Clear the
  selection keep needing it.
- **Page keys** (Page ◀ ▶, Page N) are this computer's (SurfacePages) and a
  page's controls are not heard by show listeners while the page is on
  (`setPageControls()`); a ride on a page fader works only in Operate, where
  pages rest (surface rule 8).
- **A layer ride never outlives its cue** (Q321); an effect ride lives as
  long as its effect plays (Q428). Both are gone at ALL OFF, the stop and a
  mode switch. A scoped group master **stays where the fader left it** when
  its place ends (Q430 A); the map shows the level kept, so a group left low
  is never a mystery.
- **A scope change never fires anything** and never moves a level by
  itself (audit rule 2): it only changes what the next press or move does.
- **No RGBW / pan / tilt rides in Operate** (Q300): Assign to Control…
  offers Level and the effect parameters only.

## 5. Tests that fail on today's code

Engine (`engine/test/controlmap`, `editlive`, `showtreesections`):

- `ControlMap_Test::aSongPlaceIsLiveOnlyInItsCues` -- Operate and Design,
  a skipped song never live. *Today: no Section place.*
- `ControlMap_Test::aSongTriggerFollowsARenumber` -- renumber song 2 to 4,
  the trigger is still on that song.
- `ControlMap_Test::placeOrderIsCueLayerSongListProductionEffectEverywhere`
  -- one control, seven triggers, each place made live in turn.
- `ControlMap_Test::aFlashGroupJobKeepsItsPlace` -- save/load round trip.
  *Today: the place is reset to Everywhere.*
- `ControlMap_Test::aListGoIsNeverShadowed` -- learn a hit at cue 2.3 on the
  control of GO of Main: refused; a file with both keeps GO and disarms the
  hit.
- `ControlMap_Test::anUnknownTriggerIsSavedBack` -- byte-compare the
  `<Trigger>` element. *Today: dropped.*
- `ControlMap_Test::aLayerPlaceFollowsTracking` -- learned on the truss
  layer of cue 3, live in cues 3-6 where it tracks, not in 7 where it is
  released.
- `ControlMap_Test::anEffectPlaceIsLiveWhereverItPlays` -- a hit and a cue
  that both play Truss Wave.
- `ControlMap_Test::aLayerRideDropsAtGo` -- the override cleared on the GO;
  the fader is not followed until picked up.
- `ControlMap_Test::aRideIsGoneAtAllOffAndModeSwitch`.
- `ShowTree_Test::aHitInASongIsArmedOnlyInItsCues` (Q422: hits in songs).
- `ControlMap_Test::aScopedGroupLevelStaysWhereTheFaderLeftIt` (Q430).
- `ControlMap_Test::anEffectRideLastsWhileTheEffectPlays` (Q428: a GO with
  the effect still playing keeps it; the effect stopped ends it).
- `ControlMap_Test::noRgbwPanTiltRideInOperate`.
- `EditLive_Test::storeKeepsALayerRide` -- one undo step, the look changed,
  the ride gone at the next GO.

UI (`ui/test/controlmapui`, `showtreeview`, `surfacemap`):

- `ControlLearnDialog_Test::aSongIsOfferedFromACueOfASong`.
- `ControlLearnDialog_Test::shiftAndChordKeysAreRefused` -- the APC40 mkII's
  Shift, the LPD8's Pad 8. *Today: taken.*
- `ControlLearnDialog_Test::aLayerRowOffersLevelOnly` -- no RGBW / pan /
  tilt in the list.
- `ShowTreeView_Test::controlsHereNamesEachTrigger` -- cue, song, list rows;
  hidden when empty; a click opens the Control Map tab at the row.
- `SurfaceMap_Test::aRideIsDrawnDimOutOfItsPlace` (3 sizes for the shots).
- `ContextMenus_Test::oneAssignItemPerThing` -- the menu count unchanged
  on layer and effect rows.

Every new place kind also joins the existing sweeps: the place x live / not
x Design / Operate x mode sweep, the desk-control refusal per owner kind,
and the release-across-a-change test.

## 6. Help and course

- **Help** ([control-surfaces.md](../features/control-surfaces.md)): *Where
  a trigger works* gains the song, the layer and the effect rows and the
  place order; *What a control can do* gains the rides and which jobs may
  have a place; a new short section *Riding a layer or an effect* (what
  drops at GO, Store, pick-up); *The rules for a surface* gains rule 11
  (*a GO is never shadowed*). [edit-live.md](../features/edit-live.md): rides
  in the Store list. [show-tree.md](../features/show-tree.md): one line on *Controls here*.
- **Course**: Lesson 2.6 *Busking with Hits* -- one paragraph and a step:
  a pad per song (*Works ▸ In song 2*), with the student checking the pad
  goes dark in song 3. Lesson 3.5 -- one line under *This computer's desk*
  that a show's GO pad can't be taken by a hit. Rides get a teacher-guide
  note only (Level 3 extension), not a student step.
- **CHANGELOG** line per phase; TEST_MAP rows `| Mnew |`.

## 7. Phases, size and ROI

ROI = Value x Fit / Effort x risk (STRATEGY §3). Effort in developer-days.

| # | Phase | Item | Value | Fit | Effort | Risk | ROI | Notes |
|---|---|---|---|---|---|---|---|---|
| A-0 | Keep unknown triggers (A6) + `placeRank()` | ctlmap-3 | 3 | 5 | 0.5 | L | **30** | first: Part B's files must survive older builds |
| A-1 | GO / Back never shadowed (A3) + Shift and chord owners (A4) | ctlmap-3 | 4 | 5 | 1 | L | **20** | safety; small |
| A-2 | Song place (A1) + places on show jobs (A2) | ctlmap-3 | 4 | 5 | 2.5 | M | **6.4** | "a bank of pads per song" |
| A-3 | Controls here (A5) | ctlmap-3 | 3 | 5 | 1.5 | L | **10** | findability (UX-61) |
| B-1 | Layer and effect places for buttons (B1, B2) | ctlmap-4 | 3 | 5 | 2 | M | **6** | |
| B-2 | Layer level rides + Store (B3) | ctlmap-4 | 4 | 5 | 3 | M | **5.3** | engine path exists (Edit Live's layer) |
| B-3 | Effect rides (B3) | ctlmap-4 | 3 | 5 | 2 | M | **6** | VC effect controls' roles and overrides |
| B-4 | Group level / speed master at a place (B3, Q430: kept) | ctlmap-4 | 3 | 4 | 1.5 | M | **6.4** | |

Part A is about **5.5 days** (M, as the roadmap sized it); Part B about
**8.5 days** (M-L). Order: A-0, A-1, A-2, A-3 in one branch (ctlmap-3),
then B-1 and B-2 together, B-3, B-4 (ctlmap-4). Each phase: help, course
line where it applies, gate tests above, shots at 3 sizes for the map and
the dialog, a bench line in [RIG_TEST_PLAN.md](../dev/RIG_TEST_PLAN.md) for a song bank on the APC mini
and a ride on the FaderPort 2's motor fader.

## 8. Open questions (answered)

Numbered for the board; each had a recommendation. All nine are answered:
see *Decisions (2026-12-04)* at the top (CP1 = Q422 ... CP9 = Q430).

**CP1. Songs for hits too?** **Decided: B (Q422 B).**
A: a song place for **triggers** only now; a hit keeps its four places.
B: hits also get a song place (`HitScope::Section`), so the pad's RT, the
phone page and VC buttons follow songs too. C: neither (no song place).
*Recommend A now, B as its own roadmap item*: A gives the per-song pad bank
with no Show Tree model change; B touches the hit resolver every surface
uses and wants its own review.

**CP2. A narrower trigger on a show list's GO or Back control?** **Decided: A (Q423 A).**
A: refused, naming the GO (audit rule 1); a file that has both keeps the
GO and disarms the other. B: allowed (today, Q296), with a warning at
Learn and a red line under Who has it now. C: allowed for GO of a list,
refused for Back.
*Recommend A*: a GO pad that is a strobe in one cue is the wrong-button
failure the operator rules exist for; this computer's desk GO is already
static.

**CP3. Which board jobs may have a place?** **Decided: A (Q424 A).**
A: the show things only -- Flash a group N (and, in Part B, a group's level
N); the console jobs stay everywhere and move to this computer in S3.
B: every job. C: none (today).
*Recommend A*: Blackout or Sub GO that works in one song only is a trap;
a song's flash pads are useful.

**CP4. The order of places, narrowest first?** **Decided: A (Q425 A).**
A: cue > layer > song > list > production > effect > everywhere (Q296's
order with the song after the layer). B: cue > song > layer > list > ...
*Recommend A*: a layer is one thing on stage, a song is a stretch of time;
Q296 already put the layer just under the cue.

**CP5. How long is a layer's place?** **Decided: A (Q426 A).**
A: while that layer is on stage in that list, tracked across cues, until it
is released or replaced. B: only in the cue where it was learned.
*Recommend A*: B is a cue place with extra steps; A is what "the truss
layer's fader" means.

**CP6. What a layer fader sets.** **Decided: B (Q427 B).**
A: a scale, 0-100 % of what the layer is written at (picked up at the top,
never brighter than written). B: the layer's level as a value, picked up
at the level it plays now, able to go above it to full.
*Recommend B*: riding a layer up is half the reason to ride it, and it
matches Edit Live's trims, so Store keeps exactly what is on stage.

**CP7. When does an effect ride end?** **Decided: B (Q428 B).**
A: at every GO (Q321 as decided), even while the effect plays on. B: when
the effect stops (the VC effect control's rule).
*Recommend A*: the same rule for every ride, and "the cue plays as written"
holds at each GO; Store keeps a speed you want to stay.

**CP8. Store on an effect ride.** **Decided: A (Q429 A).**
A: writes the parameter into the effect, so every cue that uses it changes;
the Store line says how many (*"Truss Wave's speed: 3 cues use it"*).
B: no Store for effect rides. C: a copy of the effect for this cue.
*Recommend A*: the look editor and the VC effect control already store this
way; C makes copies nobody asked for.

**CP9. A group's level or a speed master at a place, when its place ends.** **Decided: A (Q430 A).**
A: kept (a master; the audit's Q14 second half). B: back to where it was
(full, or the speed as set) at the GO that ends its place, said once on the
footer. C: kept, and the footer warns.
*Recommend B*: a group left at 40 % after the song, with no fader on the
desk holding it, is a dark group in the next song that nothing explains.
An everywhere group fader stays a master, as today.
