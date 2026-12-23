# Firing an armed hazard from the Simple Desk (proposal)

**Proposed 2026-12-23; nothing here is built, and it isn't until the owner OKs
the picture and the review.** In 0.7 hazard channels stay locked on the Simple
Desk, armed or not, and can only be turned off.

![The Simple Desk at its real fader width](images/simple-desk-fire.png)

## Layout

- Simple Desk faders are narrow (43 px a channel), so nothing with words fits
  on one. Wide faders with the words on them are for the Virtual Console.
- **FIRE is in one line above the faders**, one button per unit with its words
  beside it, shown only while something is armed, held or firing: "SL-LASER:
  ARMED [FIRE] as cue 2", "CO₂ jet: HAZARD HOLD IS DOWN [FIRE] as cue 5",
  "Hazer FIRING: let go to stop [ON]". Not on the faders: whole fixtures often
  don't fit on the screen (owner, 2026-12-23), and FIRE must stay in reach.
- The faders only change colour; a locked channel keeps its padlock.
- Yellow = armed, or the hold is down; still off. Grey with a padlock =
  locked. **Dark red with ON** = firing: a channel held by hand is already
  bright red, so the two must not look alike.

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
