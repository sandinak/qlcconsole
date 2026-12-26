# The Run tab at a glance (R1, R2, R3)

0.7, from the 2026-12-15 UX review ("Review app UI design and
accessibility"; walk notes in the project files, ux-review/). Built on the
`next` line. The show-safety fixes for 0.6 (Stop pressed twice in
Operate, a double-click only loads, Operate→Design keeps the show) are
main's and merge in under these.

## R1: readable from across the booth

- Two panes over the list: **ON STAGE** (the cue, 2.2× type, its fade as a
  bar; *ON STAGE · PAUSED*; the detail line beside the caption) and
  **STANDBY** / **NEXT · GO plays this** (the cue, its fade and note beside
  the caption, what changes under it).
- Rows: live filled (Live), standby outlined (Standby, 2 px), an Operate
  pick dashed (Muted) with *picked · Enter loads* and no selection fill.
- Buttons in order of risk: Back, Pause | GO (flat Live fill, *Space* on
  it; disabled is neutral and says *Nothing on standby*) | Sub GO, Sub Back
  only while the list has sub-cues | Stop List far right (Risk outline).
- The tab's own STOP ALL and Blackout (44 px) beside the panes: the top
  bar's actions, triggered (`CueRunner::setSafetyActions`).
- Space: in Operate a window shortcut while the Run tab shows (a text field
  keeps its spaces); in Design only with the focus in the tab.
- Fits 1024×640: the panes share the row with the safety buttons, the
  detail lines sit beside the captions (layoutsanity_test).

## R2: one ready light

`ReadyLight` is Before the House Opens' verdict: the worst line wins
(NotReady → **✕ STAGE AT RISK**, Check → **▲ CHECK n**, else **◉ READY**).
It looks every 5 s and on ShowStatus changes; a footer entry raises it at
once (Error → at risk, else check). The badge in the Run tab's header and
the footer chip are the same words and role colours. A drop in Operate
pulses the badge three times (outline ↔ chip, never gone, never resized)
and says one line through the operator announcements, once until the
light has been ready again. With no output anywhere both say "No outputs:
preview only · n to check" in grey (`shownVerdict()`), in every mode; Before
the House Opens still lists the missing outputs as Not ready.

## R3: the way back

Operate only. After Stop List, STOP ALL or Back, the message row says what
happened and when, with **Load <cue> as Standby** (a Load: nothing plays,
GO plays it) and **Dismiss**; GO or Load clears it. Blackout says so with
**Blackout Off** until it is let go anywhere. Buttons take no focus, so
Space stays GO.
