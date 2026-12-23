# Firing an armed hazard from the Simple Desk (proposal)

**Proposed 2026-12-23; nothing here is built, and it isn't until the owner OKs
the picture and the review.** In 0.7 hazard channels stay locked on the Simple
Desk, armed or not, and can only be turned off.

![U03 of the owner's show, drawn by the app, with the FIRE buttons added](images/simple-desk-fire.png)

## Layout (the owner's, 2026-12-23)

- Planned around a full universe in the fixture view, not one short unit:
  a fader is 43 to 45 px wide and most of the row is off the screen.
- **Built (PR 132):** the state beside the fixture's name and up each of its
  faders: SAFE and KEPT OFF (green with hashes), ARMED and HOLD DOWN (yellow),
  OUT NOW (dark red; a channel held by hand is a bright red).
- **FIRE, not built:** a button with a flame above the X on every channel of
  the unit, grey unless it is armed or its hold is down. Any of them fires the
  whole unit, so one is in reach however far the row is scrolled.

## Master lockout (not built)

The owner: "we probably also need a master lockout at the board". Proposed:

- **Lock Out Hazards** on the Run tab's Hazards box, and a key for it beside
  Hazard hold, arm and kill in Control Surfaces ▸ Hazards.
- On: every hazard off at once, as Hazard kill, and nothing arms, holds or
  fires, from a cue, a phone, a board or FIRE, until it is turned off here.
  Hazard kill alone can be armed again straight away.
- It is kept on this computer, so a restart does not open it. Turning it off
  leaves every hazard disarmed.
- The footer says **Hazards: LOCKED OUT**; the faders say LOCKED OUT in the
  same green with hashes.
- The keeper has the gate already: `OutputRuleKeeper::setRehearsing()` parks
  every hazard this way during a Rehearse run.

## How it works

1. The spotter arms (laser, haze, fog) or keeps **Hazard hold** down (flame,
   CO₂, confetti), exactly as for a cue.
2. Press and hold FIRE. Run says OUT NOW.
3. Let go and it is off, and stays off, even under a running cue, until the
   next GO that fires it.

The fader never fires anything. It fires at the levels a cue in the show
already uses for that unit (the cue on stage, else the next that uses it, else
the last), pan and tilt included; no such cue, no button. Many units arm in
the middle of one channel and fire on another, so one fader at full is wrong.

## What stops it

| What happens | Result |
|---|---|
| The button is let go, or the pointer leaves it | Off at once |
| Hazard hold let go, or disarmed | Off at once |
| Hazard kill, STOP ALL or Blackout | Off at once |
| The Burst limit runs out | Off; needs a new press of both |
| Another window in front; page, tab or mode changed | Off at once |
| The window freezes while held | Off within 0.25 s: the output wants the button to keep reporting |
| The app or the computer stops | Not covered: the unit's own key or stop button |

## Risks and guards

| Risk | Guard |
|---|---|
| Arming fires something already up | No level is stored; a press counts only if it starts after the arm or the hold |
| Pressed by accident | Two separate actions; Space, Enter and shortcuts don't press it |
| Fired from elsewhere | The mouse on this computer's Simple Desk only: no web, MIDI, OSC, command line or playback |
| Class 3B or 4 with no safety officer named | Stays locked, as for a cue |
| A Rehearse run, or Blind | Stays locked |

## Still to decide

- Whether it works in Design. Recommended: Rehearsal and Operate only.

Every row above gets its own test at the output, for a flame and a laser, then
one check on a real unit with the gas shut off or the laser in its case.
