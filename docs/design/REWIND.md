# Rewind: the last seconds of light, played back — design

2026-12-31. The owner, of the ideas after Catch: *"lets build the rest"*.
This one is Rewind: the last few seconds of light played backwards, frozen,
stuttered or echoed. A playable mock-up came first. It is kept on its own
branch for 0.8. Other desks have something like it, so it is not presented
as a first.

## What it is

Four effects, listed together under **Time**. Each is an ordinary effect: on
a layer in a cue, or on a hit, which is the likely use. No new model, tab,
menu item or playback path.

- **Rewind** plays the last seconds backwards, then lets go. *How Far Back*,
  *Speed*, *Moving Lights*.
- **Freeze** holds the lights as they were. *Frozen At* is how long before
  the press: on a fader it is a scratch.
- **Stutter** plays the last moment over and over. *Speed*, *Moving Lights*.
- **Echo** repeats every change of level and color behind it, dimmer each
  time. *Speed*, *Each One Keeps*.

Four names and not one effect with a mode: the name says what happens when
it is pressed.

## The rules

1. **Only light is on the tape.** The Strobe effect's rule for what a light
   is (`FixtureRest::takesStrobe()`): never a hazard, a laser, a flame, a
   hazer, a relay, a curtain or any other machine, and never a fixture that
   is Show only or a switch. On a light, never a fog output, a lamp or reset
   channel, or a laser built into it. Kept off as it is recorded and again
   as it is played.
2. **A show without one of these plays exactly as before.** The tape runs
   only while the show has one of them. Without it nothing is recorded and
   no fader is added.
3. **The tape has the show, not what Rewind does to it.** What plays under a
   Freeze goes on being recorded, so a second press rewinds the show and
   not the first press.
4. **What wins stays as it is.** On a cue these play over the cues and their
   effects, and under an override hit, as any effect does; on an override
   hit, with that hit. Flash keys, the Simple Desk, Park, the group masters,
   the Grand Master, Blackout and the hazard stops are all over them and act
   at once.
5. **STOP ALL clears the tape**, and so do going in or out of Operate,
   opening a show, and a change to the patch. Nothing from before one of
   those can come back.
6. **A follow spot stays on its person.** *Moving Lights* is Follow Spots
   Stay Live unless it is changed to All on the Tape or All Stay Live.
7. **It lets go to now.** The lights go back to what the show has by then. A
   channel nothing sets (a head left where it points) goes back to where it
   was at the press.
8. **Eight seconds**, the most *How Far Back* asks for. A light asked for
   more than there is gets the oldest there is.
9. **Echo is levels and colors only**: never where a head points, a gobo or
   a shutter. The brighter of the light now and its echoes shows, and every
   echo ends in the dark.
10. **Blind** has no tape: what is on stage is not the blind look's past.

## How it works

- `OutputTape` (engine), one `UniverseTape` per universe. Each universe
  writes its own as it builds a frame (`Universe::processFaders()`), after
  the hits and flash keys and before the Simple Desk, Highlight and Park. A
  frame like the last one is not kept twice, so a still look costs one frame.
- A fader that plays the tape says so (`GenericFader::playsTape()`). The
  universe keeps what each channel had just before it, and records that
  (rule 3).
- A script says `effect.tape = true` and answers, for each light,
  `tape: seconds` (as it was that long before the run began) or `echo` and
  `echoEvery`. It never sees a level. The host reads the tape and writes the
  light whole: aim, color, gobo and level of the same moment.
- A run holds on to the frames it started with, up to its own press: the
  first frames of the cue it came with are not part of the past.
- These go on faders of their own above the other effects', so an effect
  that scales a level does not scale the tape.

## Not in it

- Recording a passage to play in a later cue. That is a look or a timeline.
- Sound. The music does not go backwards.
- Fixtures that run their own effect (WLED running its own, a head's
  built-in program): the tape has what they were told, not what they drew.
