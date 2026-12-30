# The Show Tree at a glance (A, B, C)

0.7, from the 2026-12-15 UX review. Attaches to the Show Tree (no new
model): the tree, the docked picker strip, the cue and layer pages.

## A: Looks column and the live bar

- `LooksCol` after the flag columns. Layer rows: chips from the resolved
  layer (`lookChipsFor`): colour swatches with the first named, the level
  (*Full*, *Out*, *n%*), the position (*◎ name*); a one-off's chip shows its
  value only. Tracked rows the same, grey italic. Cue rows: the union of
  their layers' colours as swatches, six then *+N*.
- `layoutLookChips` folds from the right on a narrow column: position, then
  level; the swatches stay.
- Live: `refreshLiveCues()` (250 ms timer, only while the tab shows) reads
  every list's running cue. The delegate draws a 4 px Live bar and ▶ in
  words. Auto-reveal scrolls (never selects) the new live cue into view
  unless the tree was clicked, scrolled or keyed in the last 10 s.

## B: the scoped value popover

A click on a colour or level chip opens the docked picker strip with the
value now, **Cooler / Warmer** (a 300 K step of a colour-temperature gel:
the black-body colour at 6500∓300 K over 6500 K, channel by channel, peak
kept; Cooler is the inverse gel, so Warmer then Cooler returns), **Paler /
Deeper** (saturation ±10%), **−5 / +5%** (Shift: 1%) and **Reset**.

Scope: **This cue only** (default, never remembered as Everywhere): a
one-off in this cue, and in a tracking list the next played cue gets what
it carried before, so nothing after changes. **From here on**: the one-off
tracks on (the strip says to which cue). **Everywhere**: only for a named
palette used in more than one place; changes the palette (one palette
step). Each press is an absolute value written the way Colour… / Level…
write theirs: not a relative layer (STRATEGY's not-built list holds).

## C: one context bar

`makePageRig()` builds it for the cue and layer pages: EDITING (role:
Live when Design shows the edit on stage, Warn when a GO holds it, Blind
only while Blind is on, else Muted with the reason in words), the cue label (wraps, UX-36), kind (*CUE · mode · ↑in ↓out ·
hold GO*), Focus (cue page), ⓘ (list, production, layers, previewText,
fired by), PREVIEW On stage | Screens only, Play, Solo. The right half
moves under the left when the name and kind don't fit on one line beside it
(`BarWrap`, which also gives them the height they wrap to), so the page
never scrolls sideways. A STAGE line under it only while another cue is
live; a click selects it.

Docked, the Workbench plays the cue (the page's preview is off), so it has
the pair itself: `Workbench::setPreviewWhere()` reads and sets the page's
one choice, `staysOffStage()` keeps every preview of it dark (a pick, an
edit, Solo, an effect's designer), and Play or Replay there turns Screens
only off, as on the page.

Screens only: `syncPreview()` stops the preview and a pick calls
`ShowTreeController::markEdited()` (the Blind rig views follow, the stage
keeps what it had). Play turns it off. Default On stage (today's
behaviour); the review's "Screens only while a list runs" default is left
for the owner to decide, since it changes what a Design pick does.
