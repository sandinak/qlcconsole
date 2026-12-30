# Live and blind

What reaches the stage, and what the screens show, in each mode. One page;
2026-10-29, from Branson's notes 4 and 5 of that day. It attaches to what is
there: the Show Tree preview (`ShowTreeController::previewCue`), its RC8 hold
(`takeStageForRun`), the Workbench and the app's Blind button. No new tab,
model or playback path.

## Words

- **Live**: what the stage plays. Shown in the theme's own colours.
- **Blind**: the Blind button is on (Design's mute or Operate's view).
  **Always blue** (`ui/src/blindstyle.h`, one blue `#1565c0`, white words).
- **Not on stage**: an edit the stage doesn't show, with Blind off.

2026-12-25, Branson, with a cue open in Operate: "says editing in blind ..
but not in blind mode?". The word had two meanings: the button, and any
edit that waits for a GO. Now it is only the button. `OnView::blindOn()` is
the one question; the badge, the header's line, the docked Workbench's band
and line and the value picker's title ask it. In Operate with Blind off they
say *not on stage* and *next GO*, in grey.

## Design: the latest action wins

| You do | The stage shows |
|---|---|
| Select a cue (or a layer in it) in the Show Tree, or click it again | that cue, and only it (a running list goes on unseen) |
| The docked Workbench follows the tree | the same |
| Click a cue in the Run tab | that cue; it is also on standby, so GO plays it |
| GO, Back, Sub GO (anywhere) | the run's cue; the preview holds |
| Play beside the held line | the selected cue again, instead of the run |

A refresh of the same selection (a rebuild, the tab coming back) is not an
action and keeps the hold. Leaving the Show Tree or the Run tab lets go of
what it put up. `ShowTreeController::pickCue()` is "an action";
`previewCue()` stays "a refresh".

Blind in Design is the existing mute: the rig is dark, the screens show the
edit. The footer turns blue and says *"BLIND: the rig is muted, the screens
show the edit"*; the Show Tree's line is blue.

## Operate: only the run is live

- Only the Run (GO and its friends, VC cue lists, show control) reaches the
  stage. Selecting and editing a cue in the Show Tree doesn't; it plays as
  edited on its next GO. The tree's line and the docked Workbench's say so.
- **Except a palette's own value**: scenes read a palette as they run, so
  editing one the live cue plays changes the stage at once
  (`showtreeview_test::whatAnEditInOperateReaches`). The tooltips and the
  help say so. Whether it should wait for a GO is open.
- The Run tab's click only picks the row (board Q441, 2026-12-05: a stray
  click used to move STANDBY and the next GO played it). **Load** or Enter,
  or a cue number typed and Enter, loads it (standby).
- **The Blind button is the Blind view.** Off (the default, and on every
  mode change): the rig views show the stage. On: the plot, the studio and
  every fixture picture show the **cue in edit**, the Show Tree's last
  selected cue (`ShowTreeController::editedCue()`), as levels
  (`cueLevels()`); the stage keeps playing the run and nothing on the wire
  changes. The footer turns blue and names the cue.

Stage targets follow the same rule: the plot and the Rig Overview draw the
targets the cue on show uses (Live: what plays and Build's loaded scene;
Blind: the cue in edit), all of them when nothing is on show or with
**Show ▸ All targets** (item 10).

## The camera tag

2026-12-23, Branson: "misleading in design .. we have the cue at the first ..
but the view is something else .. put a camera type bug on the rig view
saying what is actually being visualized".

- `OnView::now()` (`ui/src/onview.*`) is the one place that puts what the rig
  pictures show in words, read from what runs, not from what is selected. The
  Rig Overview's and the plot's corner tag, the Student stage's line (the
  Timeline's rig too) and the footer's grey Next all ask it.
- In order: Operate's Blind view; the Workbench's Solo; the Show Tree's
  preview (its solo and muted layers, a hit over its cue, a replay); Build's
  or a Test's preview; what runs (the Timeline, cue lists, then hits and
  buttons). A list held off the picture under a preview is not named.
- The word before it: PREVIEW, LIVE, or BLIND / HELD when the picture shows
  it and the lights don't.
- The footer's Next stays and is greyed in Design while
  something else is on view, with why in its tooltip. Not when that cue is
  the one on view, nor when its own list is what runs. Never in Operate or
  Rehearsal: there it is what GO plays.

## Where it is

- **View ▸ Blind**, moved from the Control menu (the menus keep their
  count), and the Blind button on the top bar (or in the footer).
- No setting: Blind starts off, and every mode change turns it off, so a
  muted rig or a blind view never carries over by accident.

## Decided (can change)

- **The Blind view is the existing Blind button**, not a second toggle on
  each rig view: one control, one meaning ("the screens are not the
  stage"), a menu count kept flat.
- **The cue in edit is the Show Tree's**, kept when the tab is left, so the
  Lighting Studio can show it blind.
- **The Blind view moves effects** (2026-10-30): the cue's levels, and
  its effects over them as the stage would lay them. No second engine:
  `BlindEffects` (engine/src/blindeffects.*) makes one `EffectInstance`
  an effect look, as the stage's runner does, but private (never a DMX
  source) and timed by the view (`EffectInstance::setOffStageClock()`):
  its scene counts as up, so a dimmer isn't held at 0 by a scene that
  isn't running. It runs at 25 frames a second only while the view is
  on, the cue has an effect and the window shows. The clock starts at 0
  when the view comes on or another cue is picked, and keeps going
  through an edit to the effect's settings.
- **Decided (can change): the blind effects keep their own time**, not
  the stage's: a cue that also plays live is not drawn in step with it.
  Input-driven effects (MIDI, audio, joystick) get no input blind.
- **What is in edit is all that shows** (2026-11-04, Branson: "i disabled
  USTs tracking in a cue .. but the display didn't change"; "an empty
  hit .. should have gone to nothing"). The preview used to play over a
  list running for real, winning only the channels it set, so an edit that
  took light away (a Release, a Block, a layer out), an empty cue or hit
  and Solo left the run's look standing. Now, while the preview or a Solo
  has the stage in Design, the running list's cues are held off stage --
  their faders write nothing (`Universe::setFunctionsHeld`), their effects
  draw nothing (`ShowTreeController::runHeldOffStage()`); every cue of the
  list, so an auto-follow never flashes through. The run keeps going and is
  the stage again when the preview stops or the next GO takes it.
- **A selected hit shows its cue, not itself** (2026-12-23, Branson: "this
  should start with nothing cause the hit isn't fired right.. when I fire it
  should go full and then fade out"; "a hit should have a lifetime .. that's
  why it's a hit not a sub cue"). What shows is the cue it is fired over
  (`ShowTreeController::cueUnderHit()`): the one it lives under, else the
  last cue up, with all it tracks, the curtain too (his report the same day,
  when a hit picked played alone). For one day it showed over that cue as if
  fired. Its key, its HITS button and Replay fire it; Solo is the hit alone,
  steadily, and an empty one then dark. Blind, where nothing is fired, draws
  the hit over its cue.
- **A hit ends by itself** (`ShowTreeController::lifeStep()`): fade in, its
  Hold (`Cue::hold`; "waits for GO" reads as 0), a Runs Once effect's run, a
  looping wave's one cycle, then its fade out. Held by what fired it, it
  stays up past that. **Decided (can change):** hazards, lasers, fog,
  machinery and switches are left to their own rules (`hitStopsAtRelease()`);
  a hit a chaser or a timeline plays ends as its step says.
- **A Run click in Design previews.** It was load-only; in Design it now
  also shows the cue (what you click is what you see; GO plays the same).
- **Build's Workbench in Operate is unchanged**: what it loads plays live,
  as before (a busking aid). Only the Show Tree's cues wait for a GO. If "only
  the run is live" should cover Build too, that is one line in
  `Workbench::startOperate()`.
- **The Run tab's mode chip is a button** (2026-12-23): a click does what
  the top bar's mode button does, with the same questions. DESIGN is
  outlined, as that button is: it was in the theme's highlight, which is
  blue on many themes and read as Blind. LIVE is green since 2026-12-30, as
  the footer's LIVE has always been, here and on the phone pages (it was red,
  the on-air tally): on Run red means trouble or STOP ALL, nothing else.
- **The Run tab says BLIND** (2026-12-23), in a blue chip while it is on,
  because Run in a window of its own shows neither the top bar nor the
  footer. *RIG MUTED* in Design, *GO IS LIVE* in Operate; a click turns
  Blind off.
- **GO stays live in Operate's Blind view** (his pick, 2026-12-23): a GO
  that does nothing in a show is worse than one that works while the
  screens show something else. In Design's mute GO moves the list on and
  the wire holds, except fixtures that ignore Blackout and a cue's OSC and
  MIDI messages.

## History ("where did it go")

- `91a1fb1c6` (2026-07-15) made Blind a Design-only mute with the whole
  footer blue; it has been greyed in Operate since, so Operate had no blind
  colour at all.
- `dbf7b48e1` (2026-08-18) removed the Programming tab's blue in-context
  *"BLIND — rig muted, preview only"* banner and the footer's caption with
  it (the blue footer was thought enough).
- `cc4a510fd` (2026-10-18) gave the Run tab a blue DESIGN chip, so blue
  meant two things.
- `eb131f072` (2026-10-21) lit the Blind button a second blue (`#1f5fd1`).

This change brings the footer's words back, gives Blind a job in Operate,
and makes blue mean blind only, in one shade.

## Tests

`showtree_test::theLatestActionWins`, `aCuesLevelsAreWhatItPutsOnStage`;
`showtreeview_test::theLatestActionWinsAndOperateIsBlind`,
`inDesignTheEditShowsOverItsRunningList`;
`showtree_test::anEditThatTakesLightAwayShowsOverARunningList`,
`anEmptyHitShowsItsCueAndSoloShowsOnlyIt`,
`aPickedHitShowsOverItsCue`,
`anAutoFollowUnderThePreviewStaysOffStage`;
`showtreeworkbench_test::theEditIsAllThatShowsOverARunningList`;
`effectinstance_test::anEffectOfASceneHeldOffStageDrawsNothing`;
`cuerunner_test::aClickInDesignShowsTheCue`;
`mainbar_test::operateClearsBlindAndMakesItAView`,
`theBlindViewMovesTheCuesEffects`; `blindeffects_test` (a dimmer and a
position effect frame by frame, the stage byte-identical meanwhile).
