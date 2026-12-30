# Where a follow spot starts (0.7), and the pan and tilt swing

Two commits on top of PR 268's head 59c2b2f1. They become their own PR, base next, once 268 is merged.
Until then: `git am 0001*.patch 0002*.patch` on a next that has 268.

- **0001 Lights turn straight to where a cue moves their target**: the swing, also in shipped 0.6 (../0.6/0002).
- **0002 Follow spot: it starts where the cue puts its subject, or last had them**: the owner's rule of 2026-12-29.
  docs/design/BLOCKING.md, "The follow-spot stick".

Run in the cloud (Linux, Qt 6.12, Debug) on 59c2b2f1 plus these: 18 engine suites, monitor, followspotcue,
padbenchshow. And 14 engine suites again merged with next c6c7442e, a clean merge. All pass except
Monitor_Test::aSavedComponentStampsItsLayoutOntoOtherFixtures, which fails there without them too (the cloud runs as root).
Not run: strict, Release, Mac, Windows.
