# Tips: once, in Design, with an off switch

Status: **built for 0.7** (2026-12-18, branch off `next`). Plan reviewed
by the owner 2026-12-18; his answers are below. Rule: UX-85.

A tip is one sentence about a better way to do what the person just did.
It shows once, in the footer's tip chip, only in Design, and one switch
turns them all off.

## The rules

1. **Never in Operate**, while a cue list runs, or in a rehearsal. A tip on
   screen goes the moment one of those starts, and is not counted as seen.
2. **Once.** Each tip shows at most once on a computer; never on a timer.
3. **At the moment it applies**, after something the person did.
4. **Never in the way.** Never a dialog (UX-30); never takes the keyboard
   (Esc does nothing to it); never over a dialog or a notice; at most one
   every 10 minutes, none in the first 2 minutes after a show opens.
5. **Never needed.** Everything a tip says is also in Help.
6. **Off means off.** View ▸ Tips / Settings ▸ General ▸ Tips (one switch),
   Don't Show This Tip (one tip), Show Tips Again (bring them back).
7. **Real names, plain words**, one sentence, at most 90 characters.
8. **No dead ends.** A tip is only for the levels that show what it names.

## Where things live

| Part | Where |
| --- | --- |
| The tip table and the checks (`trigger()`, `whyNot()`) | `ui/src/tips.{h,cpp}` (`Tips`) |
| The footer chip: Show Me, Got It, ⋯ | `ui/src/tipchip.{h,cpp}` (`TipChip`), placed by `App::initStatusBar()` at the end of the left-hand chips |
| All Tips… | `ui/src/tipsdialog.{h,cpp}` |
| View ▸ Tips, the triggers, Show Me actions | `App::initMenuBar()`, `App::initTips()`, `App::noteTabSwitch()` |
| Settings ▸ General ▸ Tips | `AppSettings` |
| Tips for students (Teaching) | `TeachingSettings::tipsForStudents()`, saved `Tips="1"`; Show Settings ▸ Teaching |

Kept on this computer: `tips/enabled`, `tips/seen/<id>`, `tips/off/<id>`;
in a Teaching show, seen is `tips/seenIn/<file key>/<id>` so each class's
copy gets its tips fresh. Show Tips Again also clears the one-time offers'
"Never" answers (`Tips::offerKeys()`): `surfaces/declined`,
`thisComputersDesk/neverOfferMove`, `stockNoticeOff`,
`controlsurfaces/labelstrips`. It never changes anything saved in a show.

## Adding a tip

1. A row in `Tips::rows()`: id, sentence, levels, Help page.
2. One `Tips::instance()->trigger(Tips::yourTip())` where the thing happens.
3. A Show Me (`Tips::setShowMe()`) when the Help page is not the best place.
4. A line in getting-started.md "Tips" (`Tips_Test::theHelpListsEveryTip`
   fails without it) and a CHANGELOG line. Each tip gets an ROI line first.

## Kinds of message (not everything is a tip)

- **Tip:** a better way; can be turned off. This file.
- **Hint line:** a permanent grey line in a panel. Stays as it is; the tips
  switch does not hide it (owner, 2026-12-18).
- **Offer:** a one-time choice that does something (Use It, Move, Print). It
  keeps its own Never; Show Tips Again clears it.
- **Notice:** something to know now (a device gone, output held). Never
  switchable.

## Owner's answers (2026-12-18)

1. The switch: **both** View ▸ Tips and Settings ▸ General ▸ Tips.
2. Show Tips Again also brings back declined offers: **yes**.
3. Hint lines follow the tips switch: **no**.
4. A Teaching show can turn tips on for students, behind the PIN: **yes**.
5. Advanced: tips on, only the few marked Advanced.

## Later candidates

The Show Tree's command line after many mouse edits; Quick Focus for one
light; Rig View's cost on an older show computer; a palette instead of a raw
value typed into cue after cue. Each needs a clean trigger and an ROI line.
The X-Touch branch's aiming from the board's faders should call
`Tips::gamepadAims()` too.
