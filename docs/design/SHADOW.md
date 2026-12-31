# Shadow: say how tall, get the mark — design

2026-12-31. One light on the floor, a performer in front of it, and their
shadow stands twenty feet high on the cyc. Every designer has done it, by
walking the performer up and down until it looks right. The plot already
knows where the light, the cyc and the performer are, so the app can answer
the other way round: **say how tall the shadow should be, and it gives the
mark to stand on**. With red, green and blue pars the shadows come out in
colour.

The owner picked it from six playable mock-ups (2026-12-27) and asked for
the rest to be built on 2026-12-31. It stays out of 0.7: it is on the 0.8
list, on its own branch.

## What it is

One effect a layer can carry, **Shadow** (Intensity), beside Catch. No new
model, tab, menu item or playback path.

On the layer's page:

| Row | What it says |
|---|---|
| **What** | *One Giant*: one light throws it. *In Colour*: a red, a green and a blue part of the layer's colour, from three lights side by side. Where the person blocks one, the other two show |
| **Shadow Height** | from the stage deck to the top of the shadow, in the show's units |
| **Person** | whoever the layer's Aim follows (Catch's row). Nobody: someone 5 ft 9 in (175 cm) tall |
| **Mark** | which light, where to stand, how tall the shadow is where they stand now, and **Move … There**, which puts them on the mark from this cue on |
| **Other Lights** (tuning) | the share of their level the rest of the layer keeps: 0% |

In the Rig Overview the person's shadow is drawn on the cyc while the cue
plays or is previewed, so it is seen before anything hangs; the mark, the
line to the light and the height are drawn there and on the plot in Design.

## The geometry

A light at height `L`, a person whose head is at `H` (their height over
whatever they stand on), `d` from the light and the screen `D` from it along
the same line. The top of the shadow is at

    S = L + (H - L) * D / d         so      d = D * (H - L) / (S - L)

For a flat cyc every place with the same `d / D` gives the same height: the
mark is a line across the stage, so the person keeps their place side to side
and walks up or down only.

1. **The screen** is the first scenery the light meets past the person: a cyc,
   a drape, a scrim, a wall. A curtain counts where it is now, also part open.
2. **The mark** is the place on that light's line **nearest to where the
   person stands**, with their head inside its beam and nothing between the
   two. The height of the riser or step under their feet counts. Never nearer
   than 2 ft (60 cm) to the light or 1 ft (30 cm) to the screen.
3. **The light** is the one that asks for the least walking. It is kept while
   it still works: a follow spot flying the person, or a curtain moving, does
   not make the shadow jump to another par.
4. **Which lights.** Those that cannot point, by Catch's rule
   (`LightCatch::catches()`), in this layer. Not a strip or a bar: its light
   is as wide as it is, and the shadow is a blur.
5. **In Colour** takes that light and the two nearest to it that mix red,
   green and blue and also throw the person's shadow on the screen, at least
   1 ft (30 cm) apart, or the shadows would lie on each other. Two of them
   share: red and blue from one, green from the other. One plays as One Giant,
   and the row says so.

## Saying what it does

- Taller than the cyc: done as asked, and the row says the head runs off the
  top of it, with its height.
- The head outside the light's beam: the row says how far to tilt the light
  up. A plot is not always pointed as the rig is, so the light is still used
  when no other is better.
- Every light hangs above their head: a light over them can only throw a
  shadow *shorter* than they are, and the row says to add one on the floor.
- No cyc, wall or drape on the plot: there is no height to work out. One light
  is still lit alone, the one that faces them best.

## The rules it keeps

- **Never above the layer.** The light that throws it is left to the layer:
  its colour, its Dimmer, its fade. The rest get a share of theirs, and a share
  is never let through part way in a fade (Catch's rule,
  `EffectInstance::depthOfShare()`), so a cue with a Shadow never glows as it
  comes in.
- **The colour adds up.** The three parts of In Colour sum to the layer's colour
  on the cyc. White has three parts; pure red has one, so it has one shadow.
- **Lasers, flames, hazers and curtains never take part.**
- **A show without a Shadow does none of this work**: nothing is worked out,
  drawn or written (`ShadowCast_Test::nothingIsWorkedOutWithoutOne`).

## How it works

- `ShadowCast` (engine) is the geometry and nothing else: the lights, the
  person, the height, in; the lights to use, the mark, the reasons, out. The
  layer page, the effect and the views all ask it, so they agree.
- The effect says `effect.shadow = true`. The host works out the plan when the
  rig, the scenery, the person or the settings change, not each tick, and
  hands the script one number a head: dark, all of the layer's colour, or which
  parts of it.
- The views take the shadows that are playing from the effect runner
  (`EffectScriptRunner::shadows()`). The shadow is the person's figure cut out
  of that light's pool, as a riser's already is, so colour comes out by itself:
  what is left is the other two lights.
  Everyone who stands in that light throws one, as on a stage: a cast member
  drawn beside the person has a shadow too.
- **Move … There** is a cue's ordinary target move (one Undo), or the person's
  own place, for every cue, when the show does not use blocking. The hover text
  says which.

## Not in it

- Moving lights. One on the floor throws a fine shadow, but it is aimed by
  another layer; naming the light is a later step.
- A shadow that grows by itself. It grows when the person walks, or from cue
  to cue.
- Soft edges. A wide LED par's shadow is softer than a small lamp's; the view
  draws both sharp.
- A warning in Show Review when another light washes the cyc, or when the
  person is not on the mark. Both are worth having next.

Prior art: the trick is as old as footlights. No console found that works out
the mark (looked 2026-12-27).
