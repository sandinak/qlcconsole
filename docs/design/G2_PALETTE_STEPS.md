# G2: palette step effects (Step Between)

Console parity major G2 (docs/dev/CONSOLE_PARITY.md), built to the depth
rule (docs/design/DEPTH_PLAN.md, UX-86). The owner reviewed the design doc
and said "lgtm .. go ahead" on 2026-12-21, which approved the four picks
below.

## Decisions (2026-12-21)

1. Names: the action is **Step Between**, the effect is **Palette Steps**.
2. **Color Alternate** stays as it is, so old shows open unchanged.
3. Dropping a second colour palette on a layer that already has one
   offers "Step between these?" once, in the drop hint. The drop itself
   is the same as before.
4. Phase 2 (position and beam palettes) waits until phase 1 has been
   used. G1 gels are built next, in the thread "Check feature parity with
   major consoles".

## Depth line

- Use it: Step Between on two or more colour palettes, with no settings.
  Defaults are 1 s a step, snapped, Spread 1.
- Shape it: How (Step, Fade, Wave), Step Time, Spread.
- Tune it: Fade, Order (As Placed, Back and Forth, Shuffle), Direction.
  These sit behind **More Effect Settings (N)**. Typed:
  `<groups> step <colour> <colour>… [fade | wave] [time <s>] [spread <n>]`.
  Lowest level: Student.

## As built (phase 1)

- `resources/effectscripts/palette-steps.js` reads `palettes.look.colors`.
  That is every Colour palette under the effect, in order, with no count
  limit. Shuffle is the same at the same time for every light, and it
  never repeats a colour across rounds.
- Each step is the palette as that head shows it as a layer's Colour
  (`playsPalettes`, `ColourMatch::headColour()`, 2026-12-29): with its
  white, amber and UV, gels and Kelvin matched to the head's LEDs, and
  Black dark. Before, a step was red, green and blue alone, so a white LED
  stayed off and the layer's own colour showed on a black step. A plain
  colour from the picker (its white part 0) plays as it did.
- `EffectScript::ParamDef::tune` is new. A script marks a setting
  `tune: true`, and the Show Tree layer page's effect rows fold such
  settings under one MoreFold ("effectTune", kept for the session). The
  fold is closed at Student and Standard and shown as built at Advanced.
  When closed it counts the settings that are set away from their default.
  Any effect script can use it; G3's Tune settings should.
- `ShowTreeController::stepBetweenLook()` makes a one-off (inline) Effect
  palette with the script and the colours as the look's `own`. The
  Library's Step Between (`ShowTreeView::stepBetween`), the drop offer
  (`stepOffer()` / `takeStepOffer()`) and the `step` command word all use
  it, each as one undo step.

## Not in phase 1

- A time per step for each palette (one Step Time for all).
- Step Between from Build's Workbench, when Build has the Library lent.
  The action is offered only in the Show Tree.
- The effect designer (Build) shows every setting, with no fold.
- Position, beam and gobo palette steps (phase 2: the script's look
  object needs those values; this is an engine change).
