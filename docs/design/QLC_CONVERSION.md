# A QLC+ show moves to .qlcc: say so, and show what changed

Status: **built for 0.7** (2026-12-22, on top of PR 77). The owner's ask:
"we should when we 'migrate to qlcc file' .. and the mode changes.. we let
the user know .. perhaps even a onetime walk thru with what changed on the
conversion?" and, on the drawing, "show the icon change in the card", "note
the fixtures are imported to the file", "and offer the new view".

ROI: small (one card, one line, no new model or menu item); it answers "where
did my tabs go?" for everyone who comes from QLC+ 4.

## Rules

1. **Offered, never done for them.** Save As from .qxw to .qlcc in Classic
   QLC+ stays in Classic; a line above the tabs offers the qlcconsole view
   (`App::noticeSavedAsQlcc()`). It never covers a line already up, and it
   says nothing in Operate or while a list runs.
2. **Every way out of Classic is one way**: that line, Upgrade This Show's
   line, the Classic footer's, and View ▸ Workspace ▸ qlcconsole all go
   through `App::switchFromClassic()`. The Student level's own switch and a
   show opened in the qlcconsole view do not start the steps.
3. **Five steps, once on a computer** (`ConversionTour`), each opening the
   real tab it is about, with the card over that tab (the owner, 2026-12-22:
   "these cards .. should prob goto the tabs being discussed"), and marking
   any other it names. On Run the card stays above GO. Done goes back to the tab they started from; Skip
   stays where they are. A tab that isn't on the bar is not opened, and no
   tab changes in Operate. A card, not a dialog; it never takes the keyboard. Done and
   Skip count as seen (`qlcConversion/tourSeen`). Operate, a running list, a
   rehearsal, Classic or another show put it away unseen.
4. **It says only what is so.** The counts are the show's. A .qlcc carries
   the definitions that don't ship with the app (`ShowEmbedding::collect()`),
   not all of them, and the step counts those.
5. **Tips off means off.** Show Tips Again brings it back, and so does Show
   What Changed on the Help's Coming from QLC+ 4 page.

The icons are `ItemIcons::groupIcon()` and `stageGroupIcon()`: the app's own,
whatever they become. Classic keeps QLC+'s box.
