<!-- claude-projects-attribution: {"github_login":"sandinak"} -->
_Requested by **sandinak** · [project thread](https://claude.ai/code/project/chan_01XANmp2khQuWV1EddPs8Fvg?thread=cmsg_01XANmp2khQuWV1EddPs8FvgE9Vw1CSqnARNRDFjfXMWPL)_

## Description

**Summary of Changes:**

**1. Where a follow spot starts** (the owner's rule, 2026-12-29), for every cue with a follow spot on a target:

- **The cue puts the target somewhere:** the spot goes there, whatever was flown before, also when the show goes back to that cue.
- **The target moves in the cue:** the lights follow until the stick is pushed. The stick takes over from where the beam is at that moment; it used to jump to the end of the move first.
- **The cue says nothing about the target** (a tracked layer): it starts where a follow spot last had *that target* in this run. **Hold Last Position** used the last place any beam was driven, even on someone else, and even in a cue that places its own target.
- A light that is dark comes up already on the target. One that is lit goes there from where it is, over the cue's fade. **Move in Black** waits in the same place.

Two choices the rule left open: a takeover ends when a cue places the target again or the follow spot ends, and a stick already held over as the cue starts lets the cue's move finish, until it is pushed again.

`Blocking::startCue()` settles this on the MasterTimer thread, one answer a target (`Blocking::startOf()`), before the cue's scenes build their first frame.

**2. Lights turn straight to where a cue moves their target** (its own commit). When a cue moved a target over a fade, a look that stayed up swung every light with fine pan and tilt end to end until the fade was done. A scene's start holds the coarse and fine channel in one fade; the re-aim made two and started the coarse one from both bytes. They now stay in one fade. **This is in shipped 0.6 too.**

**Related Issues:** follows #268.

## Checklist

- [x] I have read and followed CONTRIBUTING.md and the coding guidelines qlcconsole's code follows.
- [x] My code adheres to the project's coding style.
- [ ] I have tested my changes on the following platforms:
  - [x] Linux (cloud, Debug, Qt 6.12.1)
  - [ ] Windows
  - [ ] macOS
- [x] I have added or updated the help (stage-targets.md "Moving a follow spot", BLOCKING.md, POSITION_ARCH.md) and two CHANGELOG lines.
- [ ] `make check` passes (the pool can't be reached from here), and the change has its own tests.

## Testing

- `Blocking_Test`: 193 pass. New: `aFollowSpotStartsWhereItsCueSays` (16 rows, lights lit and dark, every frame checked for jumps), `aPushedStickTakesOverFromACuesMove`, `aCueThatPlacesTheSubjectAgainHasTheSay` (Show Tree, Operate), `aFollowSpotGoneByLeavesNoOneFlown`, `aDarkLightWaitsWhereTheFollowSpotWillStart`, `aHeadGoesSteadilyWhereACueHasItsTarget` (fails on `main`: one frame went further than the whole move).
- Two `EffectInstance_Test` checks of a fade under way now light their heads first, because a dark follow spot light no longer fades to its target.
- 18 engine suites, monitor, followspotcue and padbenchshow pass. `Monitor_Test::aSavedComponentStampsItsLayoutOntoOtherFixtures` fails in the cloud with or without this, because it runs as root there.
- Not run here: strict, Release, Mac, Windows.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

https://claude.ai/code/session_01ANs4i19avj33mUiEwm3q9K
