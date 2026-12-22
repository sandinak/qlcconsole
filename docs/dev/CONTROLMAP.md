# Control Map — static MIDI mapping (design + phased plan)

A persistent **{external input → action}** table that lives in the workspace,
is edited in one place, and is dispatched by one engine subscriber — with
LED/fader feedback back to the controller. The point: let a hardware MIDI wing
drive qlcconsole (fire looks, run functions, push submasters, hit blackout) **without
placing a Virtual Console widget on screen for every control**. Zero canvas
real-estate.

This is the fork's answer to the stock QLC+ model, where a MIDI CC/note does
nothing until some on-screen VC widget claims that `(universe, channel)` input
source.

## Why this is feasible (architecture)

Input in QLC+ is already a **flat broadcast**, not a per-widget route:

```
plugin (MIDI/OSC/HID)
  → InputPatch::inputValueChanged(uni, ch, value, key)
  → InputOutputMap::inputValueChanged(uni, ch, value, key)   [the one signal]
  → any QObject that connect()s to it and self-filters by (universe, channel)
```

A VC widget is just the most common subscriber. Strip it down and a binding is
only four things:

> **(a set of input sources) + (a subscription to the broadcast) + (a
> self-filter) + (an action)**

The on-screen widget is incidental. Two existing precedents prove widget-free
binding already works in this codebase:

- **Grand Master** — its binding is stored in a *config object*
  (`VCProperties::setGrandMasterInputSource`), not on a widget; the slider only
  *reads* it. → storage model.
- **ProgrammerController** — already subscribes straight to the broadcast with
  no widget (`connectControllerInput()` / `slotControllerInputChanged()`), with
  a learn/capture flow that binds the next incoming control to a pan/tilt axis.
  → engine-subscriber + learn-mode template.

Reusable pieces to lean on:

- `InputOutputMap::inputValueChanged` — dispatch source.
- `InputOutputMap::sendFeedBack(uni, ch, value, params)` — LED/motor feedback
  (only VC widgets call it today; the plugin's `feedbackToMidi()` scales
  0–255 → MIDI, Note-On/Off per profile).
- `InputSelectionWidget` — the standalone assign/learn/custom-feedback widget
  used throughout the property editors.
- `QLCInputProfile` / `QLCInputChannel` — per-channel semantics (button vs
  slider vs encoder), so mode is often inferable, not chosen.

## Storage owner

`Doc` owns one `ControlMap` (mirrors `PowerDistribution` / `MonitorProperties`),
persisted in the `.qxw`. `Doc` — not `VCProperties` — because the whole point is
independence from the Virtual Console.

## Target vocabulary (end state)

| Target            | Actuation                                              |
|-------------------|-------------------------------------------------------|
| Function          | start / stop / flash (toggle or momentary)            |
| Function intensity| fader → `requestAttributeOverride(Intensity, v)`      |
| Submaster         | fader → group/level submaster                         |
| Look / Palette    | recall via ProgrammerController (reuse, don't dup)    |
| Global action     | blackout, Grand Master, blind, park, chaser next/prev, timeline transport (SuspendTimeline / FollowTimecode / ClearLastLook already exist as VCButton actions) |

Mode (momentary/toggle/fader) is inferred from the input channel's
`QLCInputChannel` type where possible, same trick VC widgets use.

## Status (2026-10-29)

Phases 0-2 are built, with the 0.3.1 modes: `engine/src/controlmap.*`
(`Doc::controlMap()`, saved as `<ControlMap>`), learned from **Learn
trigger…** on Build rows and Show Tree cue lists, cues and hits
(`ui/src/controllearndialog.*`), listed in Connections ▸ Devices ▸ Show
control & sync ▸ Control Map (`ui/src/controlmappanel.*`). Targets:
Function, CueList (GO), Cue (GO that cue), Hit; modes Toggle, Momentary,
StartOnly, StopOnly. Feedback (phase 5's basics) follows the MasterTimer's
started/stopped, resent on reconnect and load. The Phase-0 prototype in
ProgrammerController is gone. Not built: fader targets (phase 3), palettes
and global actions (phase 4), banking (phase 6); no `page` field was
reserved -- a later one is a new attribute, which an older build ignores.
User help: docs/features/other-improvements.md, "Control Map (MIDI and OSC
triggers)".

## Computer keys (0.4.2)

A computer key is one more control: `universe = ControlMap::KeyboardUniverse`
(0xFFFFFFFE, no input universe has it), `channel` = the Qt key combination
with its modifiers (`ControlMap::keyChannel()`, the keypad flag dropped). So
one-control-one-thing, modes, press/release edges (`m_down`), deleting and
the table all work unchanged; a key has no feedback. Saved as
`<Trigger Key="Shift+1" …>` (PortableText) with no Universe/Channel, so a
build without keys fails `okU` and skips it.

- **Input** -- `ui/src/keytriggers.*`, made by the App: an application event
  filter, installed only while a key is bound. Per key event, once (at the
  focus widget): `focusBlocks()` (popup/modal/dialog; a QLineEdit, spin box,
  text edit, key-sequence edit or editable combo, which covers the command
  line and inline renames; an editor by class name; the Virtual Console,
  which keeps its own keys), then `ControlMap::handleKey()`. A fired key is
  used up. Auto-repeat is swallowed for a held key; a release is matched by
  physical key (scan code / virtual key) so Shift let go first still
  releases it, and is never gated. Losing the app's activation calls
  `releaseKeys()`.
- **Where** -- `ControlMap::keyMayFire()`: Operate (`Doc::mode()`), or
  `isArmed()` in Design: the Run tab's list (`setRunTabList()`, from the
  Full CueRunner's follow; invalid → ShowControl's main cue list) arms the
  list, its cues and hits living in it, its production or globally (plus
  `isHitArmed()`); the Show Tree's selection (`setSelectedTargets()`, from
  `slotTreeSelectionChanged`) arms a list (+cues, +hits under them), a cue
  (+its hits), a hit. Functions never arm. `armingChanged()` drives the
  menu's / table's "Armed".
- **Learning** -- the dialog filters its own key presses (not via
  `handleInput`, which ignores the keyboard universe while listening);
  `KeyTriggers::refusal()` refuses the dialog's own keys (passed on so the
  dialog still works by keyboard), the edit keys, any registered
  QAction/QShortcut, and any VC widget's key (matched as VC does, ⌘
  dropped).

## Phased plan

Each phase ships and is testable on `test-workspaces/surfacetesting.qxw` independently. Nothing
changes existing VC/engine behaviour — all additive.

### Phase 0 — Vertical slice *(BUILT — needs hardware validation)*
Prove the full loop before building the model: learn one control → toggle one
Function → light its LED.

- Lives in `ProgrammerController` (it already owns a widget-free subscription +
  learn mode). Minimal, in-memory, **not persisted** — deliberately does not
  lock the schema.
- `learnFunctionTrigger(fid)` / `clearFunctionTrigger(fid)` /
  `hasFunctionTrigger(fid)` / `functionTriggerLabel(fid)`; learn captures the
  next press in `slotControllerInputChanged`.
- Dispatch: a press toggles `Function::start`/`stop`
  (`FunctionParent::ManualVCWidget`). Feedback: `Function::running`/`stopped` →
  `sendFeedBack(uni, ch, 255|0)`.
- UI: right-click a function in the Programming tab's function tree → **Learn
  MIDI Trigger…** / **Clear MIDI Trigger**.
- **Validates the three risky unknowns:** button/note semantics, feedback value
  scaling, `FunctionParent` ownership — on real hardware, before the schema is
  fixed.
- *Known Phase-0 limitations (resolved by Phase 1+):* not saved to the `.qxw`;
  parent id reuses `ManualVCWidget` (could in theory collide with a VC widget of
  the same numeric id); toggle-only; Function targets only.

### Phase 1 — Model + persistence + dispatcher
- `engine/src/controlmap.{h,cpp}`: list of
  `ControlMapEntry { QLCInputSource source; TargetType type; quint32 targetId;
  Mode mode; /* + page, see Phase 6 */ }`.
- `Doc` owns one `ControlMap`; dirty-tracking; `<ControlMap>` load/save in the
  `.qxw`.
- Move the Phase 0 subscriber into `ControlMap` (or a small dispatcher):
  subscribe once, self-filter, resolve `Doc::function(id)`, act with a dedicated
  `FunctionParent` (add `FunctionParent::ControlMap` to avoid id collisions).
- **Exit:** bindings survive save/reload; many functions on many controls; no
  leaked subscriptions on repatch.

### Phase 2 — Authoring UI
- A **Control Map** dialog (grid): each row = an `InputSelectionWidget` (gives
  auto-detect capture, manual pick, *and* custom-feedback editing) + target
  picker (`Doc::functions()`) + mode combo. Add/remove/duplicate rows.
- Reached from a menu/toolbar entry — **not** a VC widget.
- **Exit:** build a 8–16-control map by ear (learn) without touching the canvas.

### Phase 3 — Faders & submasters
- Add `FunctionIntensity` and `Submaster` targets. Fader CC →
  `requestAttributeOverride` / `releaseAttributeOverride`.
- Infer fader vs button behaviour from the profile channel type.
- **Exit:** a CC/motor fader drives function intensity smoothly; 14-bit /
  relative encoders track without jumps.

### Phase 4 — Looks/palettes + global actions
- `Look/Palette` target → route through `ProgrammerController` (reuse its
  palette routing) — closes out the old "MIDI-mapped look recall" backlog item.
- `GlobalAction` target → blackout, Grand Master, blind, park, chaser next/prev,
  timeline transport (reuse the existing VCButton action handlers).
- **Exit:** a bare wing runs looks + transport + blackout with no VC page open.

### Phase 5 — Feedback polish
- Centralize feedback on every target state change
  (`Function::running`/`stopped`/`flashing`, submaster level, global toggles).
- Handle Note-Off vs Note-On-0 per profile; resend full state on (re)connect so
  the wing lights correctly at startup.
- **Exit:** wing LEDs/motor faders always mirror engine state, incl. after
  reload and re-patch.

### Phase 6 — Banking / pages *(decision-gated)*
Only if a small surface should control more than its physical control count. A
modifier/page layer (à la the APC40 SHIFT/BANK chaser stepping already used in
this fork) multiplies the map. **Touches the data model** — reserve a `page`
field on `ControlMapEntry` in Phase 1 even if the layer is built last.

## Open decisions
1. **Banking now or never?** If ever, reserve `page` on the entry in Phase 1 to
   avoid an XML migration later.
2. **Storage owner** — `Doc` (recommended, VC-independent) vs `VCProperties`
   (where Grand Master's binding lives). Recommendation: `Doc`.

## Encoder bank (0.4, enc)

The Control Map also carries one Encoder bank scheme: `engine/src/encoderbank.*`
(the controller side: relative decodings, banks, push, rings and lamps;
saved as an `<EncoderBank>` child of `<ControlMap>`, which QLC+ 4 and older
builds skip), `engine/src/encoderattributes.*` (what a slot is on a fixture
selection) and the Workbench glue (`ui/src/workbenchencoders.cpp`,
`ui/src/lookeditorencoders.cpp`). The input path allocates nothing per turn
(`EncoderBank_Test::theInputPathDoesNotAllocate`). User help:
docs/features/build.md, "Encoder banks".
