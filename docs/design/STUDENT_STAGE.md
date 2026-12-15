# The stage beside the work (S)

0.7, from the 2026-12-15 UX review (Student walk, F1 and Redesign A). At
the Student level every action should show on a stage without managing a
window: the Rig Overview was a window of its own that fell behind the main
window or covered it.

`StagePane` (ui/src/stagepane.*) holds the Rig Overview's renderer,
`StructureStudioView` in `StageKind`, Angled, standing on centre stage,
locked, live values on. Under it three controls: **View** (45°, Top,
Front), **Fit**, **Rig Overview ⇱** (the full window, all its views). Over
it a chip: *LIVE · cue* (Live), *PREVIEW · cue*, or *Nothing playing*. An
amber strip when something keeps the lights off the picture (today:
Blackout, with **Turn Off**).

Where: the Run tab beside the list (list and stage share the row), the
Show Tree under the cue page (60 / 40 in the page splitter). Made the
first time the level is Student (`ShowLevel::changed`), hidden at the other
levels; hidden, it is not drawn (the view's live timer runs only on
screen), so Standard and Advanced pay nothing.

Not done here, for later: the Student cue page ("one cue, three things",
More cue settings ▸) and the Rig Overview's own window becoming the docked
pane's pop-out (they are two views of one renderer today).
