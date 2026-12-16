# One intensity for every fixture (virtual dimmer)

Status: **approved 2026-12-15 (owner: "keep effects moving"), built** for 0.7 (`next`). From bench item NX2 on
evoms: the *Washes* layer (RGB-only pars) had no dimmer to ride, so its
X-Touch fader parked at 0 while the cue's Dimmer for it read "■ base".

## What the engine already does

The Show Tree already treats a level on a fixture with no dimmer channel as a
**virtual dimmer**: a Dimmer look on an RGB bar dims its colour at output
(`QLCPalette::dimScaleWithoutDimmer`, show-tree.md "A Dimmer look on fixtures
with no dimmer channel", decision 16 of SHOW_TREE_DESIGN). Effects
(`level` on a dimmerless head), the Grand Master, group masters, Flash and
Shutter auto-open all already treat the colour emitters as the level of a
head with no dimmer.

Three places don't, and they are what the owner meets on the board:

| Where | Today on a fixture with no dimmer | Problem |
|---|---|---|
| **Layer rides** (X-Touch strip in Show Tree / Build mode, NX2) | not ridden: "has no dimmer to ride"; `level()` is -1, the motor parks at 0 | the strip is dead for RGB-only layers |
| **Edit Live** intensity trim (encoders) | scales the colour, and **Store writes a Colour look** | bakes the level into the colour: the next cue that changes colour loses the level, and the cue's Dimmer row says nothing changed |
| **Build encoders** (`EncoderAttributes`, Workbench) | scales the scene's colour values | same baking, at programming time |

## The rule

**Every fixture has one intensity, 0-100 %, and everything that sets a level
sets that.**

- **A fixture with a dimmer** (a master, or one per head): intensity is the
  dimmer. Colour is never touched by a level. (As today.)
- **A fixture with no dimmer but colour emitters** (RGB, RGBW, RGBAW+UV):
  intensity is a **virtual dimmer** that scales all its emitters together.
  The Colour look is the colour at full; the Dimmer look is the level. The
  two stay independent, exactly as on a fixture with a real dimmer.
- **Shutter / strobe is not intensity.** A level never opens, closes or
  strobes a shutter; Shutter auto-open (already) opens a resting-closed
  shutter when the head has a level, from a dimmer or, with none, a colour.
- A fixture with neither (a mover's gobo-only head, a hazer) has no
  intensity, and a ride/trim says so as today.

So "the Dimmer is Base" on an RGB bar means what it means on a par: the
level comes from the base cue, and riding it changes the level, not the
colour.

## What changes

1. **Layer rides / X-Touch strips.** A layer's fixtures with no dimmer are
   ridden through their virtual dimmer. The strip's level (motor position,
   pick-up) is the layer's level: the highest of its real dimmers and its
   virtual ones. A virtual one's level is the cue's winning Dimmer look on
   that fixture (100 % when none sets one) times the list master, so the
   motor sits where a real dimmer at the same look would.
   On stage, the ride **scales what plays on the emitters** (the owner's
   pick: a colour effect keeps moving under it): each emitter goes out as
   what is under the ride this frame times ride / the level it was picked
   up at. It is an `OutputLayer` level with a scale (`Level::scale`:
   `FadeChannel::Override | Mix` at depth 0, the multiply an effect's
   `level` already uses), on the rides' layer at the Simple Desk's
   priority: over cues and effects, under Highlight, Flash, Focus and Park,
   and the Grand Master still applies. No new per-channel scale in the
   universe's post-fader stage was needed. A list master moved after the
   pick-up is in what is under it, so the ride follows it as a dimmer ride
   does. From a level of 0 (the look's Dimmer at 0) there is nothing to
   scale: the ride lights the cue's colour at full times the ride, until
   the cue changes. A layer mixing pars (dimmer) and bars (none) rides
   both together.
2. **Store** of a ride writes a **Dimmer look** on those fixtures (the same
   one a par gets), never a Colour look. The colour is untouched.
3. **Edit Live's intensity trim** on such fixtures stores a Dimmer look too
   (was: a Colour look): the level is the look's Dimmer times the trim's
   ratio of the strongest emitter (`EditLive::snapshot()`), and the trimmed
   emitters are held on stage until GO. Not when the fixture's colour was
   trimmed as well, or brought up from black (the encoder makes a white of
   its own): those store as colour, as before. The trim itself still holds
   the colour on stage (Edit Live's layer is absolute), unlike a ride.
4. **Build encoders**: unchanged in this branch (a scene's raw values have no
   look to put a level in). A follow-up can make the Workbench's Intensity
   encoder write the layer's Dimmer look when the layer has one.

### Decided

The owner chose (2026-12-15) the live-scaling ride over holding the
colour still. After a Store the stage keeps playing the old look until the
cue changes (as for a dimmer ride), so the scale keeps the level it was
picked up at as its base, not the stored one.

## UI

- The strip, scribble strip and footer don't change, except that an RGB
  layer now rides instead of "has no dimmer to ride".
- The Show Tree's Dimmer row already shows the virtual dimmer's look; after
  a Store it shows the new level ("Stored Level of Washes").
- Help: control-surfaces.md "A fixture with no dimmer is not ridden" becomes
  "is ridden by its colour (a virtual dimmer)"; edit-live.md and
  show-tree.md get the one rule above. Course note in course/rig.md
  ("Colour only" lights).

## Show files

No new XML. A Dimmer look on a dimmerless fixture is already saved, read
and played by 0.6 (and played the same: colour times level). A 0.7 show
stored from a ride on RGB bars opens and plays identically in 0.6.x. Shows
where Edit Live already baked a level into a Colour look keep it (nothing is
rewritten).

## Tests

- `editlive_test`: ride an RGB-only layer (genericRGBPanelDef): pick-up at
  the look level, ride down/up, output = colour x level, list master
  followed, drop on GO; a mixed par + bar layer; Store writes a Dimmer look
  and leaves the Colour look; Edit Live intensity trim Store writes Dimmer.
- What plays under the ride changing (the list master) shows through it;
  from black the cue's colour comes up; Store in Design is not scaled twice.
