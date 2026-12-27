# Catch: fixed lights answer moving beams — design

2026-12-27. The owner's question: how does the engine handle movers
sweeping in one layer with pars, *"and the target happens to end up where
the par is pointing?"* It didn't: a par knew nothing of the beam crossing
its light. Then: *"can we leverage the followspot code to generalize it for
the other use cases"*. A mock-up was made and the owner picked **Build it
for the show** (0.7), on the condition that every cue of the show plays the
same with it in the build.

## What it is

Two effects a layer can carry, beside its other effects as any two effects
of different kinds play together. No new model, tab, menu item or playback
path.

- **Catch** (Intensity): a light that cannot point **comes up**, or
  **ducks**, as a moving light's beam sweeps through its light, and goes
  back over a **Trail**.
- **Color Catch** (Color): it takes the beam's colour, and goes back to the
  layer's.

*Catches* says what they react to: the moving lights **in this layer** (any
in the show when the layer has none), **any moving beam**, or **a person**:
the layer's Aim target, which a follow spot moves.

The mock-up said *Beams in another layer*. It is built as **Any Moving
Beam**: no layer to pick, and it follows a cue whose movers change layers.
A choice of one group can come later if two sweeps at once need telling
apart.

**Any Moving Beam means moving.** On the February show's rig six tower
washes stand on the steps through whole songs. Counted, they held every step
bar up and no sweep could be seen in them. So a head that has stood still
for 3 seconds (`StageBeams::parkedMs()`) is not a moving beam; that is
longer than a slow sweep takes to turn round. In *Beams in This Layer* the
person chose the beams, and one that stops on a par holds it up.

## The rules

1. **Where a light counts from.** A light in or on the floor
   (`FloorFollow::isFloorLight()`, the follow spot's rule) from where it
   stands, a bar cell by cell. Any other from its **own light**: the beam it
   throws (`RigHeads::fixedThrow()` and its beam angle) where it lands, and
   between there and head height over it (1.7 m), so a backlight that is on
   the singer's face in the par's light counts though it lands two metres in
   front of the par's pool. A single uplight on the deck has both. A light
   with no throw at all (a pixel bar inside a truss, a lantern) lights
   itself: from the floor under it.
2. **How much.** 1 with the beam's edge on the middle of the light's own
   pool, eased down to 0 as the two part (`LightCatch::share()`); *Reach*
   scales the pool. A person near a floor light is `FloorFollow::level()`
   itself: the same share the follow spot's Floor Lights gives. A pool is
   never taken wider than a par's (1.2 m, `kMostPool`): a strip with 180
   degrees in its definition, or a 120 degree uplight, was in some beam 99%
   of the time.
3. **Only light counts.** Times how lit the beam is: its dimmer, its
   brightest emitter, 0 with its shutter closed. Before the Grand Master and
   Blackout, which dim the light that answers too.
4. **Where the head is, not where its DMX says.** Each head is followed at
   its type's speed (`MoveSpeed::Follower`, as the rig views draw it): a
   snap does not bring up a par the beam hasn't reached. A Catch that starts
   with the cue that moves the heads follows them from where they were.
5. **What is in the way stops it.** The beam goes to the first thing it
   meets (`BeamOcclusion`): a drape, a wall, a riser, the deck. A light
   whose own light is the other side of a closed drape does not catch.
6. **Never above the layer.** The answer is a share of what the layer gives
   the light, its Dimmer and colour. Up at full, nothing is written at all.
   It is a share of the level *as it fades*, so a cue that brings Catch in
   or takes it out never shows a light with no beam on it: other effects
   come in part way over their cue's fade, and part way in this one would
   let the layer's level through (`EffectInstance::depthOfShare()`). A light
   that was already up is eased down into it, and back up out of it.
7. **Which lights.** Lights that cannot point (`LightCatch::catches()`), by
   the Strobe effect's rule for what a light is: never a curtain, a relay, a
   flame, a hazer or a laser. Moving lasers are not beams to catch either.

## How it works

- `StageBeams` (engine): the beams of every head that can point, off the
  last frame each universe built (`Universe::tryFrames()`, never waited
  for). So it is right whatever moves a head: an effect, a palette's fade, a
  control pad, Highlight. A head is worked out once a tick for all that ask,
  and not at all while nothing does: a show without a Catch does none of
  this (`LightCatch_Test::nothingIsWorkedOutWithoutACatch`).
- The effect starts a frame or more after its scene does (the main thread
  hears of it), when a head snapped by the same GO already reads as there.
  So a scene with an effect keeps the stage's last frames as it is about to
  write its first (`StageBeams::keep()`), and the heads set off from those.
- `LightCatch` (engine): where each fixed light counts from, kept until the
  rig or what stands on the stage changes, and the share of each head. A
  light with no beam near it is passed over whole.
- `EffectInstance` hands an effect that says `effect.catches = true` one
  array of numbers (`inputs._caught`), and the two scripts ease it up and
  down. The script never works out geometry.
- **Blind** (`BlindEffects`) has its own: the beams of the blind look, never
  the live stage's.

One tick later than the head it reacts to (20 ms), as it reads what went
out.

## Not in it

- Reacting to a beam of a light qlcconsole does not drive.
- Two fixed lights reacting to each other.
- Gobos, frost, iris wheels: a beam is a round cone at its angle now.
- A real cue on arrival (a GO when a beam lands): an effect changes light
  only.
