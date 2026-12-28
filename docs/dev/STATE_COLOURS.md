# State colours

`ui/src/statecolours.{h,cpp}` (0.7, from the 2026-12-15 UX review). One
place says what colour a *state* is, so a state reads the same on the Run
tab, the Show Tree, the footer and a board, in every theme.

## Roles

| Role | Means | Where |
|---|---|---|
| **Live** | on stage now, ready | the live cue's row and bar, GO, ◉ READY, EDITING when the stage shows the edit |
| **Standby** | what GO plays next | the standby row's outline, STANDBY pane |
| **Warn** | can run, look at it | ▲ CHECK n, EDITING held by a GO, the stage pane's "not showing" strip |
| **Risk** | the audience will see it | ✕ STAGE AT RISK, STOP ALL, Stop List's outline, the blackout recovery |
| **Blind** | Blind is on (`OnView::blindOn()`), nothing else | EDITING · BLIND, the camera tag, the docked Workbench's band while it is on |
| **Muted** | there but not acting | EDITING · NOT ON STAGE / SCREENS ONLY, an Operate pick, tracked values |
| **Rehearse** | the show runs for real, editing open | REHEARSAL on the Run tab and the mode button (Rehearsal mode) |
| **Safe** | a hazard that can't fire | SAFE, KEPT OFF and LOCKED OUT on the Simple Desk, the hazard lockout |
| **Advanced** | a setting that is out of the way below the Advanced level | its name (never its value or control) on the cue's Edit page, and More Cue Settings, which holds them; the heading of a box in Settings that only Advanced opens |

Each role has a **text** colour (for words on the page) and a **fill** (for
a chip or a row), with **onFill** for words on the fill. Never colour
alone: every state also has a word or a symbol (▶, ◉, ▲, ✕). Advanced has its
word on hover ("Advanced: ...") and at the end of its accessible name; a whole
advanced section colours its heading once and leaves its rows plain
(`FieldRow`, `ui/src/fieldrow.h`; `SettingsSection`, `ui/src/settingspage.h`).

## How the colours are made

Each role has seeds: text on a dark page, text on a light page, text under
Red Shift, fill, Red Shift fill. `StateColours::setTheme()` (called from
`App::applyTheme()`) reads the theme's palette and nudges each text colour
lighter or darker, hue kept, until it reads at **4.6:1** on the theme's
Window, Base and AlternateBase; each fill is darkened until white or
black reads on it at 4.6:1, and onFill is whichever does. Red Shift keeps
blue at most half of red.

## Use

```cpp
label->setStyleSheet(StateColours::chipStyle(StateColours::Risk));
QColor c = StateColours::text(StateColours::Live);
connect(StateColours::instance(), &StateColours::changed, this, &X::repaint);
```

## The ratchet

`statecolours_test` (`noNewHexColourInAStylesheet`) counts the hex (and
grey) colours still written into stylesheets in `ui/src`, per file, against
`ui/test/statecolours/stylesheet-colours-baseline.txt`. A file may only go
down. When you move a file's colours to roles, run
`python3 -I tools/statecolours-baseline.py` and commit the lower baseline.
A colour that is not a state (a swatch of the user's own colour, a plot's
paint) says so with `colour-ok:` on its line.
