# Voices: whoever is singing is lit — design

2026-12-31. From the page of ideas after Catch: the mixer knows who is
singing, so the lights can. The owner: *"I also like voices"*, then *"lets
build the rest"*, with one condition: the mixer is not wired to the effect.
The levels come in through **live inputs** ([LIVE_INPUTS.md](LIVE_INPUTS.md)).

## What it is

One effect a layer can carry, **Voices** (Intensity). No new model, tab,
menu item or playback path. The layer's lights come up on whoever is
singing and go back when they stop.

- **A light that cannot point** comes up as far as the singer stands in its
  light, by the same shares the follow spot's floor lights and Catch's *A
  Person* use (`LightCatch`).
- **A light that can point** is given a singer: it goes to them **dark**,
  comes up when it is there, and stays with them, walking with them if their
  target moves, until they have stopped.

**Who**: every stage target with a mic (a live input's name, picked on the
Live inputs page or in the target's own window). When the layer has an Aim
at someone with a mic, only that person: *light Elphaba when she sings*.

## The rules

1. **Never above the layer.** As Catch: the answer is a share of what the
   layer gives the light, its Dimmer and colour, and it fades with its cue.
2. **No news is not silence.** With none of its mics heard (no mixer, no
   Wi-Fi, the app closed) the layer plays **as if the effect were not
   there**, over its Fade Up: every light at the layer's level, and the ones
   that point at the layer's own aim. A lost link can never leave a singer
   in the dark. One mic missing among others that are heard is silent.
3. **Nobody has a mic**: the same, and the layer's page says so.
4. **A breath is not the end of the phrase.** A singer counts until they
   have been under the level for the Hold (1 s), then goes out over the
   Fade Down.
5. **A neighbour's mic is not a singer.** Two people close together are in
   each other's mics, 15 dB down or so. A mic that far under the loudest
   one doesn't count (Ignore Spill). Who already sings keeps counting to a
   little further down, so nobody flickers in and out on the line.
6. **Lights don't swap for nothing.** A light that points keeps its singer
   while they sing. A new singer gets free lights first, then ones from
   whoever has the most over their share. Of the free ones, the one with the
   least way to go, and never one that can't reach them or has a wall, a
   drape or a riser in the way.
7. **Enough voices is everyone.** When most of the people with mics sing
   (two thirds, and at least three), the layer comes up whole: a chorus is
   not twelve solos. *All Singing* says from when, or never.
8. **Which lights**: the Strobe effect's rule for what a light is, without
   its lasers. Live inputs' own rule stands under it: only what behaves as a
   Light.

## Settings

| | Default | |
|---|---|---|
| Sings Above | 45% | on the meter's 60 dB: -33 dB |
| Hold | 1 s | how long a pause may be |
| Fade Up / Fade Down | 0.15 s / 0.8 s | |
| Level When Not Singing | 10% | of the layer's level |
| All Singing | Most of Them | or Everyone, Never |
| Lights for Each Singer | 2 | that point; or All of Them, shared out |
| *Depth:* Swells With the Voice | 30% | louder is brighter |
| *Depth:* Ignore Spill | 15 dB | |
| *Depth:* Reach | 100% | as Catch |

## How it works

- `VoiceLights` (engine): people, their levels, the time, and what each head
  could do for each of them, in; how lit each person is, who each pointing
  head has and how bright it is, out. No Doc, no clock, no sockets, so the
  rules above are tests with made-up singers.
- `LightCatch::people()`: `person()` for several at once.
- `EffectInstance::addVoices()`: finds the people and their mics, asks
  `LightCatch` and `AimSolver` (only again when somebody, a light or the
  scenery moved), runs `VoiceLights` and hands the script four numbers a
  head: how much, and where to point.
- `voices.js` turns that into answers, as `catch.js` does.

## Trying it with no mixer

- **Hold to Try** on the Live inputs page: one mic, as if it were loud.
- `tools/sing.py` sends a made-up cast's levels as the mixer's app does:
  taking turns with breaths and spill, a duet, a chorus, chatter that should
  light nobody, a mixer that drops out.
- `VoiceLights_Test` plays the same in the gate, frame by frame, down to the
  DMX.

## What it costs the shows there are

Nothing. An effect that isn't in a show isn't run; a show without live
inputs saves the same file; the listener is off until it is turned on. The
two places it shares with Catch in the engine (a share of the layer's
level) ask the same question by another name.

## Not now

- **Who is where, from the mixer**: a mic says who, not where. People are
  where the blocking or a follow spot has them.
- **A solo's own colour**: a layer has one colour. Color Catch with *A
  Person* does it for one.
- **Instruments**: nothing says a target must be a Person. A drum kit with a
  mic works; the words on the page say singing.
