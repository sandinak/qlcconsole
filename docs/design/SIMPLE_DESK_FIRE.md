# Working an armed hazard by hand, and the lockout

**Built for 0.7 (PR 132), as the owner decided on 2026-12-23.** An earlier
version had a FIRE button per unit. The owner dropped it: what "fire" sends is
a set of values that must all land together (a laser's intensity and its
red), which the app can't guess and the faders already are.

## The rules

| Mode | Lights | Hazards |
|---|---|---|
| Design | Faders work | Locked, armed or not; Off works |
| Rehearsal | Faders work | Faders work while armed; a burst also needs its Hazard hold down |
| Operate | Shown, no changes | Shown, no changes; Hazard kill stops one |

- The desk is for troubleshooting. Going into Operate lets go of all it holds.
- The first raise of a unit in each Rehearsal asks first, and names the unit:
  the app can't tell a DMX test from a live one.
- The state is a word **beside** the fader, never on it: SAFE, KEPT OFF and
  LOCKED OUT (green with hashes), ARMED and HOLD DOWN (yellow), ACTIVE (dark
  red). A channel held by hand is a bright red.

## How it works

`OutputRuleKeeper::setHandLevel()` is the only way in. It takes the **whole
unit** from its cue, starting at what the cue has out, so a channel nobody
touches doesn't change. The levels go out through fire layers of their own,
behind the same gates as a cue's plus one that is open only in Rehearsal. The
output's thread reads the gates each frame, so a closed one is dark in that
frame, whatever the main thread is doing. Then `checkHands()` drops the level,
and `letGoGen` keeps a gate opened again before that from showing it.

Let go of, the unit stays off until a GO after that fires it.

## What stops it

| What happens | Result |
|---|---|
| Its X, or Off | Off at once |
| Hazard hold let go, disarmed, a phone gone quiet | Off at once |
| Hazard kill, STOP ALL, the lockout | Off at once |
| Operate, Design, a Rehearse run, Blind, Blackout | Off at once, and none is raised in Blackout or Blind |
| Parked, patched elsewhere, its kind changed | Off at once |
| The Burst limit runs out | Off; the time is per press, so pumping the fader doesn't stretch it |
| The app or the computer stops | Not covered: the unit's own key or stop button |

## What can't raise one

The web, a board's page, a desk cue or playback, the mouse wheel, a reset, a
saved value: nothing but the fader on this computer's Simple Desk.

## The lockout

`OutputRuleKeeper::setHazardLockout()`: the Run tab's **Lock Out Hazards** and
the **Hazard lockout** key. It kills everything and holds every gate shut,
over arms, holds, phones and cues. Kept in this computer's settings, not in
the show. Off, everything is disarmed, and a hold that was down the whole time
counts only once it is let go of and pressed again.

## Left

- Definitions that mark which channels and values are dangerous. Until then
  the whole unit is locked, its timer and pan included.
- One check on a real unit, gas shut off or the laser in its case.
