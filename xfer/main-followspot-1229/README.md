# Two follow spot and blocking fixes for main (0.6.x)

Made on main af439afc2f (2026-12-25), 2026-12-30. Apply with `git am 0001*.patch 0002*.patch`.
Bug fixes only. The owner said yes to 0001 on 2026-12-29 ("0.6 sure can cut it tonight as a bugfix").

- **0001 Follow spot: flying a subject never writes the show.** The same fix as next's PR 268, without Move in Black
  and without 0.7's new start rule. One change to tell people: with Persist, where a stick left someone is no longer
  saved with the show.
- **0002 Lights turn straight to where a cue moves their target.** Found while testing 0001. When a cue moves a target
  over a fade, a look that stays up swung every light with fine pan and tilt end to end until the fade was done.
  Stands on its own: 0001 is right without it.

Tests run in the cloud (Linux, Qt 6.12, Debug, before 0002: aimsolver, controllerjobs, focussession, padrun,
programmercontroller, followspotcue, padbenchshow, monitor; with 0002: blocking 148, effectinstance 112,
followspotfeel 73, hotpath 23): all pass, except Monitor_Test::aSavedComponentStampsItsLayoutOntoOtherFixtures,
which fails there with or without them because the cloud runs as root. Not run: strict, Release, Mac, Windows.

When main is merged into next: next has both already (PR 268, and the PR after it), so keep next's side in the
files that conflict, and only one copy of the two CHANGELOG lines and five TEST_MAP rows.
