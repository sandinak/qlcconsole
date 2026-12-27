---
slug: rig-overview
title: Rig Overview
menu_order: 9
parent: features
toc: yes
thumbs: yes
---
The Rig Overview shows your stage in 3D, lit by the show as it plays. It's
built into the app, not a separate visualiser, and it draws from the plot
you laid out in the Lighting Studio. Press **⇧⌘R** in any view.

<div class="qc-film"><video width="1280" height="800" autoplay muted loop playsinline preload="metadata"
  poster="../assets/rig-overview-4-poster.jpg"
  aria-label="The Rig Overview playing a song: a blue verse, a magenta pre-chorus, then an amber chorus with white beams on centre stage and four white hits on the pars">
  <source src="../assets/rig-overview-4.mp4" type="video/mp4"></video></div>

## One stage, every cue

The same stage, a cue at a time, as the Rig Overview drew each one. These
pictures come from the course's demo show.

<div class="qc-boards" markdown="1">

![The verse](../../../docs/course/images/lesson-1-1/rig-verse.png)

![The chorus](../../../docs/course/images/lesson-1-1/rig-chorus.png)

![The scream](../../../docs/course/images/lesson-1-2/rig-scream.png)

![The dance break](../../../docs/course/images/lesson-2-4/rig-dance-sparkle.png)

![The bridge](../../../docs/course/images/lesson-2-3/rig-bridge.png)

![The solo](../../../docs/course/images/lesson-1-3/rig-solo.png)

</div>

## Built into the app

| It comes from | So |
|---|---|
| The **Lighting Studio** plot | Every truss, riser, drape and light you place shows here. Hide a plot layer and it leaves this view too. |
| The show's live output | It follows each fade and chase as it plays, in Build or in a run. |
| **Stage targets** and performers | A mover aimed at "Soloist" lands on the soloist, and the view labels where they stand in stage terms. |
| The programmer | Click a light here to select it for programming, or right-click it for its properties. |
| The show file | Saved views (*From FOH*, *Director's seat*) are kept with the show. |

## What it draws

| It draws | What you see |
|---|---|
| **Beams** | Cones that land where they're aimed and stop at a deck, a drape or a wall. |
| **Real move speed** | A mover takes 0.4 s for a half turn and a scanner 0.1 s, so a cue that snaps a head across the stage shows as the move the audience will see. |
| **Haze** | None, Light, Medium or Heavy: how visible beams are in the air. |
| **Room** | Work light, House, Dim or Blackout. In a Blackout, only the light the rig puts out has colour. |
| **Light Map** | An estimate of the light on a person standing on stage, as a heat map with the dark spots outlined. |
| **No-light zones** | The pit, the conductor, a camera position, marked on the plot. |
| **Views** | Top, Front, Back, Side and 45°, plus your own saved views. |

## Every cue checked against the stage

Because the 3D stage is part of the show, **Show Review** checks each cue
against it before you run:

| Check | Warns when |
|---|---|
| **PWR-14** | A cue leaves an acting area dark: more than half of it under 10 fc on a person standing there. |
| **PWR-11** | A lit beam crosses a no-light zone: the pit, the conductor, a camera. |
| **PWR-12** | Light lands on the cyc and no one meant it to. |

It works from the same model the view draws: each light's beam and distance,
stopped by anything solid, and the curtains as that cue leaves them.

## The follow spot, from the operator's side

<p><img data-nothumb src="../assets/rig-overview-followspot.jpg" alt="The follow spot: two spots on the downstage truss keep a soloist lit as they cross the stage, over a dim blue wash" style="width:100%;height:auto;border-radius:10px"></p>

Once a show has a follow spot, the **View** menu adds **Operator**, the
stage seen from where the spot op stands, and **Operator plan**, the plan
turned so that pushing the stick up moves the spot up the screen.

## It stays out of the show's way

While the show runs, the show comes first. In Operate, the view draws at
most 15 frames a second on part of one core, and its drawing runs below the
DMX. A hidden or covered window draws nothing. The numbers are on the
[Performance](/features/performance/) page.

Step by step:
[The Lighting Studio and the Rig Overview](../../../docs/features/lighting-studio.md#angled--the-free-3d-view)
and [Show Review](../../../docs/features/show-review.md#what-it-checks) in the user guide.
