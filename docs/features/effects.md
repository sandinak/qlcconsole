# Effects

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

An **Effect** palette runs a small script on its look's fixtures, many
times a second: colour chases, flicker, pan/tilt shapes, pixel patterns,
music-driven effects. Pick one in the look editor's effect browser (see
[The effect browser](build.md#the-effect-browser)); its settings
appear beside the list. They're grouped here by what they do, as the
browser's tabs are (Color, Intensity, Pixels, Movement, Beam, Spread,
Nature, Sound & MIDI, Lasers, RGB Matrix, Tests, and WLED); its search
finds any of them by name or by what you mean (*breathe*, *circle*, *sky*), and
the chips above the list (Fire, Candle, Breathe, Chase, Strobe, Circle, Sweep, Sky)
list the ones for that idea.

Colours come from the **look**: an effect that uses a colour takes the
look's Colour palettes (first, second…) and its Dimmer, so the same effect
works in any colour.

See [How a look stacks](#how-a-look-stacks) for exactly how a look's
colours, dimmers, positions and effects combine, and which wins.

## The effect designer

To build an effect in detail, on the heads it is for, use the **effect
designer**. It has the effect browser down one side at full height, with
presets, Recent and WLED. Beside it are the effect's settings: its
parameters, Spread, the speed master and On the beat. Under those is the
effect's **own** colour and dimmer, which apply inside that effect only.
Whatever you pick plays at once on the rig, in Design mode, on just those
heads.

Each setting has a slider and, beside it, its number. Click the number
and type an exact value, in the setting's own units (a rate in cycles a
second, a level from 0 to 1); **Return** sets it and the slider follows.

It is always the **Workbench's editor pane** — docked in the Show Tree in
place of the cue's page, or in Build — never a window of its own. It comes
in two shapes: **on a layer**, playing on that layer's lights, and on the
**bench**, playing on the **Try on ▾** groups (remembered between
sessions) for an effect that has no home yet.

Open it from any of these places:

- **On a Show Tree layer.** Right-click the layer → **Design Effect…**,
  the ⋯ menu of its **Effect** row → **Design (a New) Effect…**, or **✎**
  on that row. The Workbench docks in place of the cue's page and the
  designer fills its editor pane, playing on that layer's fixtures. The
  layer's own colour and dimmer play under the effect, so it looks as it
  will in the cue. **In Context** keeps the rest of the cue playing;
  **Solo** plays that layer alone — the same Solo as the Workbench
  header's, so the two never disagree. While it designs, the designer takes
  the width the layers list was using (the split you set comes back when
  you leave), and every control shows without scrolling sideways, down to
  a 1024x640 window. **↩ Show Tree** puts the page back.
- **The Library's effect palettes** (qlcconsole view). **+ Palette ▸
  Effect** opens the designer on the bench: pick an effect, watch it on the
  lights, then **Save in This Show…** names and files it. Nothing is made
  until you keep it. Right-click an effect palette → **Edit Effect** opens
  the designer on that palette, where **Update “name”** writes the design
  back into it. (Every other palette type opens in the Look Editor, as
  before.)
- **Build ▸ Effects** (Everything view). **+ New**, or click an effect
  palette: the same designer, on the bench. Right-click an effect for the
  palette menu it has everywhere: Edit Effect, Runs ▸, Used By ▸, Move to
  Folder ▸, Duplicate, Rename and Delete Palette…. See
  [Making effects](build.md#making-effects).
- **The Workbench's + Effect ▾ → Effect Palette…**. On a Show Tree cue it
  designs the **selected layer's** effect, beside the effects that layer
  already has; in a Build collection or scene it is the bench, and
  **Make a Layer ▾** puts what you design there.

The designer works on a copy, so nothing in the show changes until you
pick one of these. **While the effect plays** — in a cue on stage, a
scene in Build — your changes show on the rig at once (speed, size,
colours, any setting, another effect picked); **leaving** the designer
puts it back as it was, **Update** keeps them.

- **Keep on This Layer** (on a layer): a one-off for that layer, named
  after the effect and the cue ("Color Chase · 0.0.3 Announcer
  AT-W-ALL"). It works like a value picked in the tree. Its row offers
  **Make reusable** later, which names it by the effect and the group it
  runs on (*Fire Spread Lanterns*; a second one *Fire Spread Lanterns 2*). The
  designer stays on it: change something and Keep again, and that same
  effect takes the change. An effect of another kind goes **beside** the
  layer's effects (a movement and an intensity effect play together); one
  of the same kind replaces it. Opened from one effect's own row, the
  designer changes that effect. Designing the layer's own one-off again
  changes that one-off; it doesn't make a second.
- **Save in This Show…**: files the effect where the show keeps its effect
  palettes, named after the effect (no name box first), so you can use it
  anywhere; in Build ▸ Effects its name is open to type over at once. On a
  layer it also goes on the layer. The Show Tree's Library lists it at
  once.
- **Update "name"**: shown when the designer started from a named
  palette. It writes the design into that palette, which changes it
  everywhere it plays.
- To take an effect to another show, or give it to somebody, **Export…** it
  from the effect pane (a portable .qxfx file) and **Import…** it there
  ([Giving an effect to somebody else](#giving-an-effect-to-somebody-else)).
  The browser's presets —
  the ones that come with qlcconsole and any you saved before — are still
  starting points.
- **Save to My Effects…** is in the Look Editor with an effect palette
  open, under **Import…** and **Export…** (not in the designer). It keeps
  the effect and its current settings as a named effect among the
  browser's presets on this computer (**Mine**), and the palette then
  plays that effect. An effect of the same name is replaced only if you
  say so. To take it to another computer, use **Export…**.
- **↩** (the Workbench's back) and **Esc** leave the designer and throw
  the copy away. The show is left as it was, and a show that was saved
  stays saved. A design nobody has kept is never dropped in silence: they
  ask first (**Keep designing** / **Leave**), and so does clicking another
  layer, another row or another cue while you are designing
  ([Backing out](build.md#backing-out-esc)). Leaving the tab drops the
  draft, as closing a window did.

### Where an effect came from

An effect is one of four kinds. Each one says which it is, wherever it
shows:

| Kind | How you make one | Where it lives | How it is marked |
|---|---|---|---|
| **Built-in** | Comes with qlcconsole | Every show, every computer | No mark |
| **Mine** | **Save to My Effects…** | Every show on this computer | A small **mine** mark |
| **This show** | **Save in This Show…** | This show's effect palettes | The palette mark |
| **One-off** | **Keep on This Layer** | That one layer of that cue | *one-off* in italics, with **Make reusable** |

In the effect browser, **Built-in · Mine · This show** filter the list by
where an effect came from. Picking one of the show's effect palettes there
copies it into the look you are editing, with every setting.

Anything made from another effect has a grey **based on Fire** line under
its name: in the browser, under the effect's name in the look editor and
designer, and beside it in Build ▸ Effects. When some of its settings
differ from that effect, the line counts them (**based on Fire · 2
changes**). Hover over the line to see which settings changed, and from
what.

### Giving an effect to somebody else

**Export…** writes the effect as it is in front of you to a .qxfx file: its
name, every setting, the words, drawn path or picture it has, and its
script. **Import…** on the other computer puts it in **My Effects**, ready
to pick in every show there.

- **One of ours needs no copy.** An effect made with one that comes with
  qlcconsole plays with the other computer's own version of it. If theirs
  is too old to have it, Import says the effect needs a newer qlcconsole and
  leaves everything as it was.
- **A script of your own goes along.** If they have a different script of
  the same name, theirs stays as it is and yours is put beside it; the
  effect you gave them plays yours.
- **Colors come from the look** it is put on, as with any effect, and so do
  the lights it plays on and what it is aimed at.
- A script is a small program. It can't open files or use the network, but
  take effects only from people you know.

### How many times it runs

Any effect can run in a loop, once, or a set number of times. In the Look
Editor an effect's settings are two tabs, **Shape** (what it looks like:
colours, its own settings, spread) and **Timing** (how it runs: Speed,
Runs, At the end, Length), so Runs is one click away, never down a
scroll. The tab you pick is kept while the program runs. In the Show Tree,
the effect's **Runs** row is a button: click it to choose Loop, Once or N
times. It is also in the ⋯ menu of an effect's row, and on the right-click
in Build ▸ Effects (**Runs ▸**):

- **Runs: Loop | Once | N times.** Loop plays for as long as the look
  does. Once and N times play that many runs, then stop.
- **At the end: Hold | Release.** Hold keeps the effect's last frame on
  the rig. Release lets go, so the look's own values come back, or
  whatever is under it.
- **Length.** How long one run lasts. **auto** takes the cue's time: the
  chase step it plays in, or the Show Tree cue (its fade in when the cue
  waits for Go). With neither, the effect's own length applies. Set a
  time to fix it.

**Matrix Zips** and **Matrix Strobe** count instead: with Length on auto,
Once is one zip or one flash, and N times is that many. The first starts at
the GO or the press, on the beat or free, and the pixels end dark. Set a
Length and it repeats for that long, as before.

On a **WLED's own effect** (picked from the WLED tab), the WLED fixtures
run the effect themselves, and Runs sets how long they run it: Once is one
run's Length, not one cycle of the effect. A WLED effect that keeps
launching, like Fireworks Starburst, keeps launching bursts for the whole
run, then the run ends. At the end, **Release** stops sending the effect,
so the WLED goes back to the look's own values. **Hold** freezes the WLED
on the frame it is showing, on every segment, when it is connected as
**Network (WLED)**. A WLED on Art-Net or E1.31 can't freeze: Hold keeps its
settings and the effect keeps running, and the At the end row says so. Use
Release there, or connect it as Network (WLED). Firing the cue again
unfreezes it and starts the run over. The Lighting Studio shows the same
thing: the frozen frame, or the look's own values after a Release.

A **wave** (Breathe, Dimmer Phaser, Colour Phaser, the pulses) runs in
whole cycles instead. Once is one cycle: a Breathe rises from its floor,
peaks and comes back down, and it ends on its floor rather than wherever
a time cut it off. Its **Length** is one cycle, in seconds. Type **5.5**
for a five-and-a-half-second breath. The Length sets the wave's rate
(1 ÷ length), so the rate setting above moves with it, and moving the
rate changes the Length. N times plays that many cycles. With a **Spread**, Once and N times still
play whole cycles on every head: the spread becomes each head's start
delay. The heads start one after another in the order the spread chases
when it loops (Forward, Reverse, Centre-out and Ends-in run the same way
either way): the leading head breathes at once, and a head a quarter of a
cycle behind it waits a quarter of a cycle on its floor, then breathes.
The run ends when the last head finishes,
then holds its floor or releases. Looping, the spread stays an offset in
the wave. Setting Runs
while it plays starts the run again, so you see the change at once.

**A hit that carries a Once or N times effect lets go by itself** when the
run is over (all of them, if it has several), in Design and Operate,
whatever fired it: a console key, a button, the pad. The cue is back, and
the next press plays the hit again. At the end makes no difference there:
the effect keeps its last frame until the hit is off. A press on a
**Toggle** while it is still playing turns the hit off, as for any Toggle.
A hit whose effect loops ends by itself too, after its
[Hold](show-tree.md#hits-busking) and one cycle at least; held, it loops
until you let go. A button or key
on a look or a collection that is no hit stays on after the run, and the
next press plays it again.

Each new start of what carries the effect plays a Once or N times effect
again from its start. That includes a cue's **GO** (also the next cue
copied from this one, sharing its effect), a hit fired again, and a
chaser step. If the last wave is still on its way out, it can finish while
the new one starts ([When the next cue comes early](#when-the-next-cue-comes-early)).
A cue that only **tracks** the layer through, setting
nothing of its own on it, leaves the effect as it is: a breath that has
finished stays on its floor. **Back** to such a cue, or a jump to it, shows
the effect finished too, and doesn't play it again (0.7); only Fire Spread
and Lightning Spread, which find their own end as they burn, play again.

A dimmer effect starts with the look. On the first frame the look is
already at the effect's level (a Breathe at its floor), so the look's
own level never flashes up before the effect begins. It scales the
look's level: a Breathe (5% to 100%) on a look at 20% breathes between
1% and 20%. On a light without a dimmer it scales the look's colour,
white included.

A light's white, amber or UV emitters are not a dimmer. A wash of RGB and
white with no dimmer channel (an RGBW par, a bar of colour and white
pixels) fades in its colour the way an RGB-only wash does, in a straight
line: half the effect's level is half the light. Before 0.4.13 those
lights were taken to have a dimmer and their mid-levels came out darker,
a quarter at half, so check the fades you set on them.

An effect written to run once (a wand sweep) starts on **Once**, with its
own end. It can loop too: each run starts again from the beginning.

A classic **EFX** or **RGB Matrix** has its own **Run order**. Its
**Runs ▸** in Build ▸ Effects sets that: **Loop** is Loop and **Once** is
Single shot, which plays once and stops. N times and Hold don't apply to
them.

A run that has ended stops working: a held or released effect costs
nothing while the cue goes on.

### When the next cue comes early

You press GO while an effect is still playing. What happens to it depends
on the kind of effect:

| Effect | On the next GO |
|---|---|
| **A wave**: Breathe, Dimmer Phaser, Color Phaser, Warm Cool, and the amber, UV, iris and zoom pulses | Can finish the wave it is in, while the next cue starts on GO |
| **No clear end**: a chase, fire, sparkle | Fades out with the cue |
| **Moves heads**: orbit, sweep, ballyhoo | Stops with its cue, and the heads go to the next cue's position |

![Two waves going out from the center, the second GO pressed at one second. Set to Finish the wave, the first runs out to the end lights while the second starts. Set to Start over, the first is cut off at the GO](../images/early-go-waves.png)

**A wave can finish.** Say a Breathe goes out from the center, once, in two
cues in a row, and you call the second cue early. The first wave carries on
out to the last light, and the second leaves the center on your GO. Nothing
waits. Where the two waves meet on a light, the brighter one shows, so no
light dips or jumps. With a color wave, a light keeps the first wave's color
until the second wave reaches it.

**On the next GO:**, on the wave's **Timing** tab, chooses. A new effect
has the setting marked *new*:

| Runs | Choices |
|---|---|
| **Once**, **N times** | **Finish the wave** (*new*) or **Start over** |
| **Loop** | **Stop with the cue** (*new*) or **Finish the wave** |

**Finish the wave** means every wave already on its way runs out to the last
light, and no new one starts behind it. Of N times, the repeats that haven't
begun are dropped. A loop that the next cue plays too just carries on.

An effect saved before 0.7 is on **Start over** (**Stop with the cue** on
Loop), so a show you already have plays as it did until you change it. 0.6
ignores the setting and always starts over.

**The next cue still wins.** If it gives those lights a different look, it
takes them on its own fade and the wave doesn't hold them. Stopping the cue
list stops the wave too, and [**Replay**](show-tree.md#seeing-it-on-the-rig)
cuts it, so the cue you replay plays from its start with nothing left over.
After an iris or a zoom pulse, a light the next cue doesn't light still goes
out on the cue's fade: the pulse finishes, but it doesn't keep the light on.

**An effect with no clear end fades out.** There is no last step to wait
for, so these effects don't have the setting. They go out over the next
cue's fade, or at once if it has none
([Effects fade in and out with the cue](show-tree.md#effects)).

**Heads never run on.** An effect that moves heads never outlasts its cue.
From wherever they are, with no jump, the heads go to the next cue's
position on the cue's fade in. If that position look has a fade time, delay
or curve of its own ([Fade curves and delays](show-tree.md#fade-curves-and-delays)),
the heads follow those.

### Make a layer

On the bench, **Make a layer** turns what you tried the effect on into
programming: a new layer on the **Try on** groups, playing the effect.

- If you opened the bench with a cue or a scene loaded in the Workbench,
  the button says where: **Make a layer in cue 1 Chorus** or **Make a layer
  in “Verse wash”**. Click it to put the layer there.
- The arrow (or the whole button, when you came from nowhere in
  particular) opens the menu: **Into the Show Tree's cue…** (the cue
  selected in the Show Tree), **Into a Scene…** (pick one) or
  **Into a new scene…** (name it; the effect and the groups are offered).

In a Show Tree cue it is a new layer on those groups, with the effect as
its Effect look. In a scene, the groups it doesn't have yet are added as
targets and the effect as a look. A new scene gets both. Either way it is
one undo step: one in the Show Tree's history for a cue, one in Build's
for a scene.

The layer plays the **palette** when the bench has a saved effect palette
on it, unchanged: **Save in This Show…** first, or start from one in the
list. Otherwise it plays a **one-off** copy of the design, made the same way
**Keep on This Layer** makes one ("Matrix Fire · 1 Chorus Towers"). The
bench keeps your design either way, so you can make another layer from
it.

Afterwards the new layer is selected where it went: in the Show Tree, or
with the scene loaded in the Workbench and the effect's look selected.
Make a layer needs a picked effect and at least one Try on group.

![Make a layer: back into the scene the bench came from, or another cue or scene](../images/make-a-layer.png)

The preview is a hidden scene on the chosen heads. It plays only in Design
mode and only while the designer is on screen; in Operate nothing
previews.

## Colour

| Effect | What it does |
|---|---|
| **Color Alternate** | Cycles up to four colours across the group |
| **Color Catch** | Lights that can't point take the colour of a moving light's beam as it sweeps through them (see [Catch](#catch)) |
| **Palette Steps** | Steps through the colour palettes under it, in their order, any number of them: **Step** snaps, **Fade** crossfades, **Wave** rolls them across the group. **Step Time** is the seconds on each colour, **Spread** how many steps each light is on from the next (0: all together). Under **More Effect Settings**: **Fade** (how much of a step is the crossfade), **Order** (As Placed, Back and Forth, Shuffle) and **Direction**. Made by **Step Between** (below) |
| **Color Chase** | A band of colour chases through the fixtures; a second colour fills behind it. Its speed is in fixtures a second along the line they stand in: pixel boxes and bars go box by box (one pixel fixture on its own, pixel by pixel) |
| **Color Gradient** | A smooth gradient between two colours, optionally moving |
| **Color Phaser** | A waveform crossfade between two colours, phase-spread across the fixtures |
| **Color Spread** | Two colours distributed across the group |
| **Rainbow** | Continuous hue rotation across the fixtures. With a colour in the look it sweeps **that colour** instead (a wave of it across the heads); with two or more, it sweeps through them |
| **Spatial Gradient** | A gradient laid across the rig by where each fixture really is (its 3D position), at a direction you set on a compass |
| **Mirror Ball** | Spots of a turning mirror ball sweep across the set: step faces, risers, fences, tower bars and washes lit as one picture by where each light (each pixel) really stands |
| **Spell Spread** | The look's colour reaches each light in turn, out from the look's Aim target or in from a side of the stage; lights not yet reached keep what the cue under them gives |
| **Warm Cool** | Alternates warm (white) and cool (blue) across the fixtures |
| **Amber Pulse** / **UV Pulse** | A phase-shifted pulse or chase on the amber / UV emitters; Amber Pulse's **Variation** wanders each head on its own, like a candle |

### Step Between: a chase through palettes

Select two or more colour palettes in the Show Tree's **Library**
(⌘-click), select a layer in the tree, then right-click one of the
palettes ▸ **Step Between**. The layer steps through the colours in that
order, one second on each, each light a step on from its neighbour. That
is a **Palette Steps** effect, and the colours belong to it. One undo
step. If a cue is selected and no layer, the whole cue steps.

Each colour looks as it does when it is the layer's own **Colour**: a white on
an RGBW light uses its white LED, amber and UV their own LEDs, a gel or a
Kelvin white is matched to each light, and **Black** is dark.

When you drop a second colour palette on a layer that already has one,
the hint at the top offers **Step between Red and Blue?** Click it to
step between the two. Ignore it and the layer simply takes the new
colour, as before.

On the command line: `Towers step Red Blue Amber`, and add `fade` or
`wave`, `time 2` (seconds on each colour) or `spread 0` (all together).

The effect's rows on the layer page are **How**, **Step Time** and
**Spread**. Its finer settings are under **More Effect Settings ▸**,
which says how many of them are set (**More Effect Settings (1) ▸**).
Once opened, it stays open for every effect until the show is closed. At
the **Advanced** level these settings are always shown.

### On CMY and colour-wheel fixtures

Every colour effect above, and every other effect made for RGB fixtures
(the WLED ports among them), also runs on a mover with no red, green and
blue emitters, and the effect browser lists them for it:

- **CMY mixing** (an Ayrton Rivale Profile, most profiles): the colour is
  mixed on its cyan, magenta and yellow filters -- cyan is the red taken
  out, magenta the green, yellow the blue -- so a rainbow fades through the
  hues as it does on an RGB par. A fixture with both CMY and a wheel mixes
  on CMY and leaves its wheel where the look put it.
- **A colour wheel only**: each colour goes to the wheel slot nearest it
  (the slot colours come from the fixture's definition), so the wheel
  **steps** from slot to slot as the colour crosses from one to the next,
  rather than fading. Matched by hue at full, so a breathing colour stays on
  its slot.

To see both at once on a test rig, a ready-made show has one of each beside an RGB par:

1. Open **test-workspaces/rainbow-movers.qlcc** (File ▸ Open; it sends Art-Net to the OLA probe, 172.18.2.218 universe 0:0:15, never 0:0:0).
2. In Run, **GO** the cue **Rainbow on**.
3. Watch the **CMY Mover** mix through the hues like the **RGB Par**, and the **Wheel Mover** step from slot to slot. **GO** *Rainbow off* to stop it.

Black from an effect leaves the filters or the wheel to the look; the
fixture's dimmer makes it dark. Pixel (matrix) effects stay for RGB pixels.

### Spell Spread

**Spell Spread** brings a colour to the lights one by one: the spell
sweeping the stage from the witch, the steps lighting as the cast is
bespelled, blood running down the steps. It starts from the look's **Aim
target**, or sweeps in from a side of the stage, and the colour reaches
each light in turn at an even speed: a light twice as far away is reached
twice as late. As it arrives a light flashes brighter and whiter, then
settles into the colour and holds it for as long as the look plays.

Until the spell reaches a light, the effect leaves that light alone: it
keeps what the cue under it gives, whether that is the cue's earlier
colour, another layer's, or dark.

To spread a colour out from the witch:

1. Put the group that holds the lights on a layer (the steps, the
   lanterns and fountains, the whole rig).
2. Pick **Spell Spread** as its effect, and give it **its own colour**
   (⋯ ▸ Its Own Colour / Dimmer on the effect's row), red, say. Without
   one it uses the layer's Colour; with no colour at all it spreads white.
3. Add an **Aim** look at the point it starts from: the witch's target.
   With no Aim look it starts at centre stage.

To run it down the steps instead, set **From** to **Upstage**: it starts
at the most upstage light and runs downstage. **Downstage** runs it the
other way, and **Stage Left** and **Stage Right** sweep it across from that
side. The distances come from where the rig stands in the 2D plan, each
pixel of a pixel bar by its own place, so a step bar running across the
stage lights all at once from Upstage and pixel by pixel from Stage Left.
Lights that aren't placed stand in one spot and are reached together.

Each kind of light shows the colour its own way. A par takes the colour on
its colour channels and the layer's level on its dimmer. An RGB batten or
a pixel bar with no dimmer (the step bars) takes the colour at the layer's
level, pixel by pixel. A pixel bar whose one dimmer serves all its pixels
has that dimmer at full while any of it is lit. A moving head takes colour
and dimmer only and never moves. A colour wheel goes to its nearest slot
and doesn't flash, so the wheel never chases. A WLED lantern in its Effect
mode takes the colour and level, and its effect, speed and palette
channels are left as they are. Lights with no colour at all, a dimmer or a
relay such as a silk flame, are not the spell's: they keep what is under
them.

The spread is how the effect opens. It isn't a cycle. On **Runs: Loop**
(the default) the colour spreads once from the start and then holds. It
never starts again, and the next cue that keeps the same effect keeps the
colour. Once the look has stopped, starting it again spreads it again.
**Once** plays for one **Length** (auto takes the cue's time), then
**Hold** freezes the last frame or **Release** lets go.

| Setting | Does |
|---|---|
| **From** | Where the spell starts: **The Aim Target** (the look's, else centre stage), or the side it sweeps in from: **Upstage** (it runs downstage), **Downstage**, **Stage Left**, **Stage Right** |
| **Spread Over** | What times the spread: **Spread Time**, or **The Cue's Time** (the look's Length when set, else the chase step or Show Tree cue it plays in, its fade in when the cue waits for Go) |
| **Spread Time** | Seconds for the spell to reach the last light (6) |
| **Edge** | How ragged the front is: 0 is a hard line; up to 1, lights are reached a little early or late at random and glow faintly in the colour just before (0.2) |
| **Edge Match** | **Left and Right**: lights that mirror each other either side of the target are reached together, however ragged the Edge, even when they aren't placed quite the same (up to about 3' out). **Off** (the default): each light on its own. Not for a spell in from Stage Left or Stage Right |
| **Flash** | How bright and white a light flashes as the spell reaches it (0.5) |
| **Seed** | The same seed gives the same ragged front every run (1) |

### Mirror Ball

**Mirror Ball** lights the set as if a turning mirror ball were throwing
its spots onto it. The step faces and risers, the fences, the towers' bars
and the washes each show the part of a spot that would land on them, so a
spot slides along a step bar, off its end and onto the next light along,
and the whole set reads as one picture of moving spots.

It works from where the rig stands: the 2D plan and each light's height,
each pixel of a pixel bar by its own place. The ball hangs above the
highest light, in front of the stage, over it, or upstage of it, and the
spots are worked out as the ball would see each light. Lights that aren't
placed all sit in one spot and light together.

To put a mirror ball on the set:

1. Put the lights on a layer: the step bars, the fences, the tower bars,
   the washes, or a group that holds them all.
2. Pick **Mirror Ball** as its effect. With no colour in the look it throws
   white spots on a deep blue background.
3. For your own colours, add Colour looks: the first is the spots, the
   second the background, the third a second spot colour (set **Spot
   Colours** to **Two Colours**).

Each kind of light shows it its own way, as with Spell Spread: a par takes
the colour and its level on its dimmer, a pixel bar takes it pixel by
pixel, a colour wheel goes to its nearest slot. Moving heads take colour
and dimmer only and never move. A relay is left alone.

| Setting | Does |
|---|---|
| **Ball At** | Where the ball hangs, above the highest light: **In Front** of the stage (out in the house), **Overhead**, or **Upstage** |
| **Direction** | Which way the spots run: **Stage Left** or **Stage Right** across the set, **Up** or **Down** it. With the ball Overhead, Up runs upstage and Down downstage |
| **Speed** | How fast the ball turns, in turns a minute (2). 0 holds it still |
| **Spot Size** | How big a spot is, in degrees as the ball sees it (4). The same size covers more of a light far from the ball |
| **Spots** | How many of the ball's mirrors catch the light, 1 for every one (0.75) |
| **Softness** | How soft a spot's edge is: 0 hard, 1 a glow that fades to its middle (0.35) |
| **Twinkle** | How much the spots flicker as the mirrors catch the light (0.3) |
| **Background** | How bright the look's second colour is between the spots, 0 for black (0.15) |
| **Spot Colours** | **One Colour** (the look's first), **Two Colours** (its first and third, spot by spot), or **Rainbow** (each spot its own hue) |
| **Seed** | Which ball: the same seed is the same pattern of spots every run (1) |

To fade the ball in or out, give the cue a fade time: the effect follows
the layer's level like any other.

## Dimmer

| Effect | What it does |
|---|---|
| **Candle Flicker** | Organic brightness flicker around the look's own level, each fixture and each pixel of a bar on its own |
| **Catch** | Lights that can't point come up, or duck, as a moving light's beam sweeps through them (see [Catch](#catch)) |
| **Crackle** | Fixtures pulse up at random in their own colour and fade back to a rest level |
| **Dimmer Phaser** | A waveform intensity chase with phase spread |
| **Firelight** | Warm flickering fire colours, each fixture and each pixel of a bar on its own |
| **Fire Spread** | The stage catches fire from the look's Aim target and the fire spreads out until everything burns |
| **Lightning** | Random storm flashes across the rig |
| **Lightning Spread** | Lightning from the look's Aim target: one blast out in every direction that flickers out, or a static generator's arcs crawling out from the centre |
| **Ring** | A ring of light runs out across the lights from a person, or in to them (see [Ring](#ring)). **Stomp** and **Heartbeat** are Ring ready set |
| **Sparkle** | Random fixtures flash and fade like stars |
| **Spotlight Chase** | A hot spot chases across the rig, with a dimmer trail |
| **Throw** | A ball of light flies from one target to another: the lights it passes come up, the moving lights follow it, and it bursts where it lands (see [Throw](#throw)) |
| **Wave** | A travelling sine wave across the fixtures |
| **Strobe** | Flashes any light: by its own strobe where it has one, by level where it has none |

**Strobe** is one strobe for a mixed set of lights:

- **Speed** is flashes a second, 3 to start with. Over 3 it says *Over 3 a
  second: post a strobe warning*, because faster flashing can set off a
  seizure in someone with photosensitive epilepsy. Show Review flags it too
  (PWR-05).
- **Flash Length** is how much of each flash is lit, for the lights flashed
  by level.
- **Use** is **Own strobe** (a light with a strobe channel, or a strobe
  range on its shutter, does the flashing itself) or **By level** (every
  light at the same speed and in step). A light's own strobe is only as
  exact as its definition: most say no more than slow to fast, taken as 1 to
  20 a second. A light whose strobe is on its dimmer channel is flashed by
  level, and so is one whose strobe channel has a channel modifier that
  changes its strobe values.
- **Lasers** are left out unless this is set to **Strobe too**. The effect
  then only sets their strobe: it never turns a laser on. Curtains, relays,
  flames and hazers are never strobed.

For a single flash on a hit, set **Runs** to **Once**; for a set number,
**N times**. Counted flashes are by level on every light, because a light's
own strobe can't count, and with **At the end: Hold** they end dark. When
the effect goes, a light's own strobe stops at once, without passing through
other speeds.

*Strobe* replaces *Native Strobe*, the *Strobe* preset and the Strobe
palette in the lists. Looks that already use those still play.

On a wash with no dimmer channel, a **Spotlight Chase** with no colour of
its own brightens and dims the colour already on each light: everything
below it is scaled by the chase, the cue, the look's own colour, layers
placed above its own in the list, and a Workbench preview playing there
too. It never adds white or lights an emitter that is off. On a channel
that holds its last value (forced LTP), it scales only the look's own
colour, or leaves the light as it is.

**Crackle** rests every fixture at a quiet level and, at random moments,
snaps one up to the look's own level in the look's own colour, then fades it
back to rest. Sparkle flashes and fades like stars; Crackle keeps the
colour and returns to the look's level. A dimmer effect only scales the
look, so the look's level is the **peak** and the effect cannot rise above
it: set the look's Dimmer to the brightness you want the pulses to reach, and
**Rest** (a fraction of that, 35% by default) is the level between them. A
look at full still crackles, from Rest up to full. Raise Rest to 100% and
nothing pulses.

| Setting | Does |
|---|---|
| **Rate** | Pulses a second across the whole group (3) |
| **Rest** | The level between pulses, of the look's level (0.35) |
| **Peak** | How high a pulse goes, of the look's level (1.0) |
| **Attack** | How fast it snaps up, in seconds (0.03) |
| **Decay** | How long it takes to fade back, in seconds (0.7); a long decay lets several overlap |
| **Seed** | The same seed gives the same crackle every run (1) |

### Catch

**Catch** makes the lights that can't point answer the ones that can. As a
moving light sweeps the stage, each par comes up while the beam is in its
light and fades back behind it; a step bar lights cell by cell as the beam
crosses the steps; an uplight answers when the beam reaches it.

![Eight moving lights in blue swept over to stage right. Of the row of eight pars, the five whose light the beams are in are up in amber, and the other three are dark](../images/effects-catch.png)

1. Put the moving lights and the pars, uplights or step bars on one layer,
   and give the moving lights their movement (a Sweep, a Ballyhoo, a
   palette that fades).
2. Add **Catch** to the same layer. It changes only the lights that can't
   point.

   If the moving lights already have a layer of their own, or play from an
   earlier cue, give the pars or step bars their own layer with a Colour, a
   Dimmer and Catch: it answers every beam that moves.
3. Set the layer's Dimmer to how bright they should get. Catch never goes
   above it.

| Setting | Does |
|---|---|
| **Catches** | **Beams in This Layer**: the moving lights of the same layer, moving or not (with none in the layer, as Any Moving Beam). **Any Moving Beam**: every light in the show that can point, whatever layer it is on, while it moves. **A Person**: whoever the layer's Aim follows, one a follow spot moves too. Pick who on the **Person** row under it |
| **When It Arrives** | **Come Up** to the layer's level, or **Duck** away from it |
| **Trail** | How long a light takes to go back once the beam has moved on, in seconds (1) |

Under **More Effect Settings**:

| Setting | Does |
|---|---|
| **Reach** | How near is near enough: 100% is each light's own pool, more reaches further out |
| **Fade Up** | How long a light takes to react as the beam arrives (0.15 s) |
| **Level With No Beam** | With Come Up: what a light keeps while nothing is on it, of the layer's level (0%) |
| **Level When Ducked** | With Duck: what it goes down to (10%) |

**Color Catch** is the same for colour: a light takes the beam's colour as
it passes and goes back to the layer's own over the Trail. Two beams on one
light mix. It leaves the level alone, so for lights that come up *in* the
beam's colour put both on the layer: Catch and Color Catch.

What counts:

- **A hung light counts from its own light**: where it lands, and up to
  head height over that. A light on the floor or in a step counts from where
  it stands. So it goes by the [plot](lighting-studio.md): a light has to be
  placed on it and pointed the way it really is. A light that isn't on the
  plot never catches: the layer page's **Runs on** says which.
- **Only a lit beam counts.** At half it brings a light half way; dark, or
  with its shutter closed, not at all.
- **A parked wash is not a moving beam.** With **Any Moving Beam** a head
  that has stood still for 3 seconds doesn't count, so the washes that light
  the stage all through a song don't hold every light up. On the layer
  itself (**Beams in This Layer**) a beam counts for as long as it is there.
- **A wide light counts from the middle of its light**, about as much as a
  par covers. A strip with no lens lights half the stage, and would always
  be in some beam.
- **A light inside a truss or a prop, and a lantern,** throws nothing on the
  stage: it answers when the beam lands under it.
- **The beam has to get there.** A head that snaps across the stage brings
  the par up when the beam arrives, not when the cue fires, and a closed
  curtain or a wall in the way stops it.
- **Lasers, flames, hazers, curtains and relays never take part.**

The Grand Master, Blackout, the layer's fader and STOP ALL work as they do
on any effect.

### Throw

**Throw** sends a ball of light flying across the stage: a spell, a lantern
someone hurls, a shooting star. There is no such light. The rig plays it:
each par comes up as the ball passes through its light, the steps glow
under it, the moving lights hold their beams on it, and it bursts where it
lands.

![A ball of light on its way across the stage: the beams of the moving lights cross on it in the air, the pars under it are up and the ones it hasn't reached are dark](../images/effects-throw.png)

1. Put the lights that should play it on one layer: moving lights, pars,
   uplights, step bars, or all of them.
2. Add **Throw** to it.
3. On **To**, pick the target it lands on. That is the layer's Aim look.
4. On **From**, pick who throws it.

While the cue is open in Design, a dashed line on the plot and in the Rig
Overview shows the way it goes, with a circle the Size of the ball at the
middle of it. Drag either target and the line goes with it.

| Setting | Does |
|---|---|
| **Colours** | **The Light** is the ball as it flies, **The Landing** the burst: the layer's first and second Colour. With none it burns as a fire does |
| **From** | Who or what throws it. A staff throws from its top, a candle from its flame, a person from their chest. **Above the target**: nobody does, and it drops out of the air |
| **To** | Where it lands. If the target moves while the ball is in the air, it lands where they are by then |
| **Flight Time** | How long it is in the air, in seconds (1.1) |
| **Size** | How near the ball a light has all of it (2'). Further off it fades out over the light's own pool |
| **When It Lands** | **Bursts**: a ring of light runs out from there and is gone. **Stays**: the light rests there for as long as the layer plays. **Goes Out**: it is gone |

**Keeps up**, under Flight Time, is the shortest flight your moving lights
can follow all the way, and names any that can't point at all of it. A light that falls behind goes dark until it is on
the ball again, so a throw that is too fast loses beams; it never swings one
across the stage behind the ball.

Under **More Effect Settings**:

| Setting | Does |
|---|---|
| **Wind Up** | How long it gathers where it starts before it flies: time for the moving lights to get there (0.3 s) |
| **Arc** | How high over a straight line it goes, at the middle of the way (3') |
| **Trail** | How long a light takes to go back once the ball has passed (0.35 s) |
| **Moving Lights** | **Follow It**, or **Leave Them** where the layer has them |
| **Timed By** | The Flight Time, or **The Cue's Time**: it lands as the cue's time is up, so the next cue can be what it sets off |
| **Burst Reach** | How far the ring runs from where it lands (15') |
| **Flicker** | 0% a steady light, 100% a flame (40%) |

What to know:

- **The layer's Colour and Dimmer are the ball's.** They never light the
  lights by themselves, or every light would be up before it came. Until the
  ball reaches a light, that light shows what is under the layer, and it goes
  back to that behind it. The ball is never brighter than the layer's Dimmer.
- **It starts at once.** A cue's fade in doesn't dim it: over a 2 second
  fade, a 1 second throw would land half lit.
- **Runs** is **Once**: it is thrown when the cue or the hit goes, and is
  over when the last light has gone back. On **Stays** it goes when its layer
  does.
- **Two moving lights or more.** Beams that cross are what makes the ball in
  the haze. One alone is a beam with nothing at the end of it.
- **A moving light on the floor upstage shines through the ball at the
  house.** Leave it out of the layer if that is more than you want.
- **It goes by the plot**, as [Catch](#catch) does: a light has to be placed
  on it and pointed the way it really is. A light on the floor or in a step
  answers as the ball goes over it, however high; a closed curtain or a wall
  in the way stops it.
- **Something that should go off as it lands**, a silk flame or a Fire
  Spread, goes on a layer of its own with the look's **Delay** at the Wind Up
  plus the Flight Time.
- **Lasers, flames, hazers, curtains and relays never take part.** Real
  flame and pyro stay on their own keys, with their spotters.

The Grand Master, Blackout, the layer's fader and STOP ALL work as they do
on any effect.

### Fire Spread

**Fire Spread** sets the stage alight from one point. The head nearest the
point catches first and the fire runs outward across the floor at an even
speed, so a head twice as far away catches twice as late. As each head
catches it flares, brighter and whiter, and within a second settles into
Firelight's flicker, each head and each pixel of a bar flickering on its
own, so the burning rig reads as flames, not bands. Once the whole rig has caught it keeps burning for as
long as the look plays.

**It burns over what's there.** Until the fire reaches a head, Fire Spread
leaves that head alone: it shows whatever is under it, the layers below or
the look's own Colour and Dimmer. Where the fire is, the fire lays over
it. Over black, nothing lit under it, a head stays dark until the fire
reaches it. To keep the stage dark before the fire, give the look no
Colour or Dimmer of its own above the effect (a Colour look under the
effect is the effect's own and doesn't light anything before the fire).

The point is the look's **Aim target**, the same one the Spread row's
*out from the target* uses. On the Show Tree layer page the effect's
**Starts from** row says which it is and picks it: *Centre stage* (no Aim
look) or any target from Lighting Studio. Picking one aims the layer there
(the same Aim look `aim <target>` gives; heads with no pan/tilt only use it
as the starting point). With no Aim look the fire starts at centre stage. The
distances come from where the rig stands in the 2D plan, each pixel of a
pixel bar or strip by its own place. Heads that aren't placed stand in one
spot and catch together.

To make the stage catch fire from one point:

1. Put the group that holds the whole rig on a layer.
2. Pick **Fire Spread** as its effect.
3. On the layer page, set **Starts from** to the point the fire starts
   from (or add an **Aim** look there yourself).

Each kind of head burns its own way. A dimmer flickers in level. An RGB
par takes the fire colours, from deep red to yellow. A moving head takes
colour and dimmer only and never moves. On a colour wheel it holds one
orange slot so the wheel doesn't chase, and flickers on its dimmer. A WLED
lantern in its Effect mode takes the fire's colour and level; its effect,
speed and palette channels are left as they are. A relay, such as a silk
flame's, switches on as the fire catches it and stays on: a flicker would
chatter it. A pixel bar burns pixel by pixel as the fire crosses it, and
each pixel shows what is under it until the fire reaches it.

To bring a colour in the same way without the fire, use
[Spell Spread](#spell-spread).

**A front in one colour, the fire behind in another.** A fire is often played as a line of hot colour sweeping the stage with
the burn following on: a white-hot or blue edge with red behind it, or a
green spell's front with the stage left smouldering orange. **Colours:
Front and Behind** does that with the look's own colours, so the fire
can match the show's palette instead of Firelight's.

- **Colour 1 is the front.** As the front reaches a head, the head snaps
  to it, with the Flare.
- **Colour 2 is the backfill.** A second front follows from the same
  point, **Front Width** seconds behind. As it reaches a head, the head
  crossfades into colour 2 and keeps burning there, flickering in level
  like the fire. Turn **Flicker Behind** off for a steady backfill.
- **One colour:** the front is that colour and the fire burns behind it.
- **No colour:** it is plain Fire.

The colours are the effect's own Colour looks (put them under the effect
in the look's list, front first), else the look's. Front Width sets how
deep the band of front colour is: at an even spread speed, a wider front
is a deeper band across the floor. Edge makes the backfill's line ragged
too, in its own way, but never so early that a head skips the front
colour.

To play a fire in two colours:

1. Pick **Fire Spread** as the layer's effect.
2. Click the **Front** swatch under **Colours** and pick the front's
   colour, then the **Behind** swatch for the backfill's. The swatches are
   there whichever way Colours is set: a colour picked while it is still
   **Fire** sets it to **Front and Behind**, so the colour shows. Each is a
   Colour look under the effect in the list (the swatch makes it, or
   changes it); an empty swatch shows **+**. The swatch's tooltip says when
   other scenes or cues play the same Colour look ("Also used in 3 cues"),
   since changing it changes them too. On the Show Tree layer page the
   effect's **Front / Behind** row has the same two swatches, right under
   Colours: they set the effect's own colours on that layer (the layer's
   Colour is taken over when it has none of its own), one undo step. You
   can also add the Colour looks yourself, front first.
3. Set **Front Width** to how long each head holds the front's colour.

Change **Colours** or **Front Width** while the effect is playing and it
cuts over at once: heads already burning jump to what the new setting
gives them, without a fade. Set them before the cue runs.

**Intensity** sets how bright the fire is, from 0 to 100% (100% to
start): at 50% every head burns half as bright. It scales only the fire's
own light: a head the fire hasn't reached keeps what is under it. A relay
stays on unless Intensity is 0%. A Dimmer look placed under the effect
sets the fire's level the same way, and the two multiply. Both work in
either Colours setting.

A head that can't show colour keeps the plain fire. A dimmer flickers in
level as before, and a relay switches on as the front reaches it. A colour
wheel goes to its nearest slot for each colour, the front's and then the
backfill's, and never stops between slots. A moving head takes colour and
dimmer only.

The spread is how the effect opens. It isn't a cycle. On **Runs: Loop**
(the default) the fire spreads once from the start and then burns. It
never starts again from the point, and the next cue that keeps the same
effect keeps it burning. Once the look has stopped, starting it again lights
it again from the point.

**Keeping the fire as it ends.** To have the fire spread once and then
stay on stage as it stands, set **Runs** to **Once** and **At the end**
to **Hold** (the default for Once). With **Length** on auto, Once to Hold runs
until the fire has reached every head and settled, however long the
spread takes, and then holds that last frame. It holds until the cue
is released, you GO to a cue without the effect, or you use **Stop all**
or the emergency stop (**All Off**), which clear it at once. **Release**
instead lets go at the end of the cue's time, as before. A set **Length** ends the run at that time
instead.

| Setting | Does |
|---|---|
| **Spread Over** | What times the spread: **Spread Time**, or **The Cue's Time** (the look's Length when set, else the chase step or Show Tree cue it plays in, its fade in when the cue waits for Go) |
| **Spread Time** | Seconds for the fire to reach the farthest head (8) |
| **Edge** | How ragged the front is: 0 is a hard line; up to 1, heads catch a little early or late at random and kindle with a faint ember just before (0.3) |
| **Edge Match** | **Left and Right**: lights that mirror each other either side of the target catch together, however ragged the Edge, even when they aren't placed quite the same (up to about 3' out). **Off** (the default): each light on its own |
| **Flare** | How bright and white a head flares as it catches (0.6) |
| **Colours** | **Fire**, the fire's own colours (the default); or **Front and Behind**, the look's first colour as the front and its second as the backfill behind it |
| **Front Width** | Front and Behind: seconds each head holds the front's colour before the backfill reaches it (1.5; 0.1 to 20) |
| **Flicker Behind** | Front and Behind: the backfill flickers in level like the fire; Off holds it steady (On). A fire backfill (one colour) always flickers |
| **Flicker Speed** | How fast the fire flickers, as Firelight's (1) |
| **Intensity** | How bright the fire is, 0 to 100%; scales only the fire's own light (100%) |
| **Coolness** | Shifts the fire toward blue-white: 0 fire, 1 ice (0) |
| **Seed** | The same seed gives the same fire every run (1) |

### Lightning Spread

**Lightning Spread** is lightning from one point, the look's **Aim
target** (centre stage with no Aim look), the same point
[Fire Spread](#fire-spread) starts from. **Mode** picks one of two ways
to play it.

**One Burst** is a single blast. A front races out from the point in
every direction at once, so a head twice as far away is hit twice as
late, but the whole rig is hit in a fraction of a second (**Burst
Time**). Each head flashes to full the moment it is hit, then flickers
out the way lightning does: the strike dies away, the head strikes again
once or twice at uneven gaps, weaker each time, and goes out. The
flicker is different on every head and the same on every run, because the
**Seed** sets it. When the last head is out the effect is at rest: it
leaves each head to what is under it, which is dark over black.

**Static Generator** keeps going, like the arcs of a static generator.
The heads nearest the point never go dark; they glow, jagged, at the
**Core Glow**. Every so often, at uneven gaps (**Rate** a second on
average), an arc crawls out from the centre through a random few heads,
flickering on each as it passes and weaker the further it goes. No arc
goes past the **Reach**, measured from the nearest head to the farthest:
at 50%, the far half of the rig is never touched.

To blast the stage with lightning from one point:

1. Put the group that holds the whole rig on a layer.
2. Pick **Lightning Spread** as its effect.
3. Add an **Aim** look at the point the lightning comes from.
4. For one blast that ends, set **Runs** to **Once**. For arcs that keep
   crawling, set **Mode** to **Static Generator**.

The colour is the effect's own Colour look (put it under the effect in
the look's list), else the look's colour, else a cold, slightly blue
white. With **Strike** on **White-Hot** (the default), each strike burns
white at its core and a cold blue at its edge as it dies away, then
fades out in that colour: a red look gives white strikes with a blue
edge and a red afterglow. **Look's Colour** keeps every level in the
colour. A colour wheel keeps the look's slot either way, so a flicker
never turns the wheel. Each kind of head shows it its own way. A dimmer flickers in
level. An RGB par flickers in the colour. A moving head takes colour and
dimmer only and never moves. On a colour wheel it holds the nearest slot
and flickers on its dimmer. A pixel bar is hit pixel by pixel. A relay,
such as a silk flame's, is left alone, because a flicker would chatter
it. The distances come from where the rig stands in the 2D plan; heads
that aren't placed stand in one spot and are hit together.

**How it ends.** A burst on **Runs: Once** (At the end: Hold, Length on
auto) ends when the last head has flickered out, and holds that rest
until the cue is released. On **Runs: Loop** (the
default) it bursts once when the cue starts and then stays at rest;
start the cue again for another blast. A Static Generator plays until the
cue lets it go.

| Setting | Does |
|---|---|
| **Mode** | **One Burst**, a single blast that flickers out (the default); or **Static Generator**, arcs crawling out from the centre again and again |
| **Burst Time** | One Burst: seconds for the blast to reach the farthest head (0.3) |
| **Edge** | One Burst: how jagged the blast's front is; 0 is a clean ring, up to 1 heads are hit a little early or late at random (0.4) |
| **Flicker Out** | One Burst: seconds each head flickers before it is out (1.5) |
| **Strikes** | One Burst: the most strikes a head flickers with, the first and its re-strikes; some heads get fewer (3) |
| **Rate** | Static Generator: arcs a second, on average, at uneven gaps (4) |
| **Reach** | Static Generator: how far out the arcs go, of the way from the nearest head to the farthest (60%) |
| **Crawl Time** | Static Generator: seconds an arc takes to crawl out to the Reach (0.3) |
| **Core Glow** | Static Generator: how bright the heads at the centre glow between arcs; they never go dark (25%) |
| **Intensity** | How bright the lightning is, 0 to 100%; a Dimmer look under the effect scales it too (100%) |
| **Seed** | The same seed gives the same lightning every run (1) |

### Ring

**Ring** sends a ring of light running across the floor, over whatever the
lights are already doing, and leaves the stage as it was. Two in the list
are Ring ready set:

- **Stomp** is one hard ring as something is hit: a foot, a staff, a
  landing. It plays once and lets go.
- **Heartbeat** is a strong soft ring with a weaker one right behind it,
  then a rest, again and again.

**Where it starts.** From the layer's **Aim target**, the point
[Fire Spread](#fire-spread) starts from too: pick it in the effect's
**Starts from** row. With no target it is centre stage.

**The target ties an effect to a follow spot.** A target that moves takes
the effect with it. Put a follow spot on the *Witch* and a Heartbeat that
starts from the *Witch* on another layer, and the rings come from wherever
the witch has walked to. The **Starts from** list says which targets a
follow spot in this cue is on, and the follow spot's own page says what
**Goes with it**. Two follow spots are two targets, so each can have its
own effect. Fire Spread, Spell Spread, Lightning Spread and Catch's person
go with their target the same way.

To put a heartbeat round a person a follow spot is on:

1. Aim the follow spot's layer at the person's target.
2. Add a layer for the lights the rings run over: the steps, the floor
   pars, the whole stage.
3. Pick **Heartbeat** as its effect.
4. Set **Starts from** to the same person. The row then says *moves with
   the follow spot*.

A ring keeps the place it set out from, as a wave on water does, however
far the person walks before it is gone. The next one sets out from where
they are then. With **Direction** on **In** the ring closes on them, and
follows them while it does.

**Its colour.** With a colour of its own (**Ring** in the Colours row) it
runs *over* the cue: a light turns to the ring's colour as it passes and
goes back. **Tail** is a second colour behind it. In a layer with a Colour
and none of its own, the layer's light *is* the ring: up where the ring is,
down to **Between Rings** elsewhere. With no colour at all it is white.
Moving lights take colour and level only and never turn. Relays, flames
and lasers are left alone.

| Setting | Does |
|---|---|
| **Direction** | **Out** from where it starts (the default), or **In** to it from the farthest light |
| **Beat** | **One Ring** at a time, or a **Heartbeat**: a strong ring and a softer one a third of a second behind it |
| **Rate** | Rings or heartbeats a second; a beat on a [speed master](#speed-masters) (0.5) |
| **Ring Time** | Seconds a ring takes to the farthest light (1.5) |
| **Ring Width** | How wide the ring is on the floor (8') |
| **Fade With Distance** | How much weaker it is at the farthest light than where it starts (40%) |
| **Intensity** | How bright it is at its strongest (100%) |
| **Timing**, **On the Beat** | Rings at the Rate (**Free**, the default), or on the show's tempo: every bar, every 2 beats, every beat or twice a beat |
| **Reach** | How far it goes, of the way to the farthest light (100%) |
| **Softness** | 0% is a hard front that dies away behind; 100% swells and fades evenly (60%) |
| **Between Rings** | In the layer's own Colour: how much of its light stays on where no ring is (0%) |

**Runs: Once** plays one ring, or one heartbeat, and ends when the last of
it is off the last light. Hit again before that, the first ring runs on out
while the new one sets off.

## Position (moving heads)

A movement effect moves **round where the look points each head**: put an
**Aim** look (a stage target) or a **Pan/Tilt** look in with it, and the
ballyhoo, orbit, figure 8, diamond, Lissajous, phaser, wander, sweep, wave
or fan runs over that point — each head round its own aim at the target.
The effect's own centre setting (or a joystick) then nudges it from there.
Without one, it runs round the middle of each head's pan and tilt (on a
hung mover, about straight down). A spotlight chase leaves the look's aim
where it is.

| Effect | What it does |
|---|---|
| **Ballyhoo** | Wide, pseudo-random audience-scan sweeps |
| **Diamond** / **Figure-8** / **Lissajous** | Shapes traced by each head |
| **Drawn Path** | Heads follow a path you draw in the look editor |
| **Free Spin** | Turns heads that rotate endlessly on pan or tilt round and round — see [Free Spin](#free-spin) |
| **Fan** / **Orbit** / **Followspot** | Fan out, orbit, or follow a joystick's X/Y (see [Moving a follow spot](stage-targets.md#moving-a-follow-spot): the editor shows what it is doing with a light). Followspot can fade a head out near its pan/tilt limit (**Fade Near Limit**) or while a drape, wall or riser is between it and the subject (**Fade When Blocked** — see [Line of sight](stage-targets.md#line-of-sight)), and bring up the floor lights under the subject as they walk (**Floor Lights** — see [Floor lights under the subject](stage-targets.md#floor-lights-under-the-subject)) |
| **Pan/Tilt Phaser** | Independent pan and tilt sines, phase-spread |
| **Beam Shapes** | A line of beams makes a shape in the air — see [Beam Shapes](#beam-shapes) |
| **Stage Shape** | Heads trace the outline of a shape (circle, polygon, star, line) round the look's Aim target, on the floor or stood up as a wall. With **Spread** on, the spread decides which head takes which point — Axis *stage left to right* puts the leftmost heads on the left of the line, no beams crossing |
| **Sweep** | A synchronised pan or tilt scan with a cascade |
| **Wander** | Organic drift, each head on its own path |


### Beam Shapes

Each head (each arm of a two-arm light) aims at its own point in the air,
so a line of beams makes a shape in the haze. Place the lights on the plot:
each aims from where it is. Colour and dimmer stay with the look's other
palettes.

| Setting | What it does |
|---|---|
| **Shape** | **Curtain** (all parallel), **Fan** (opening out from the middle), **Tent** (all meeting over the middle), **Cross** (each side crossing to the other), **Scissors** (neighbours crossing; a two-arm light's arms open as a V) or **Wave** (a ripple rolls along the curtain) |
| **Then** | A second shape to snap to and back on every step, or **Hold the shape** |
| **Timing** / **Division** / **Speed** | When it snaps: on the beat, every so many beats, or free at so many changes a second |
| **Move** | How much of a step the beams take to get there; the rest of the step they hold |
| **Height** | How far above the lights the shape is; a minus height points it below them, for lights hung on a truss |
| **Lean** | How far toward the audience |
| **Width** | How far the fan, scissors and wave open |

### Free Spin

Some heads turn round and round on pan or tilt without stopping: an
*endless*, *continuous* or *free* rotation. **Free Spin** runs them by what
their own definition says — a channel of its own ("Endless Pan rotation")
or a band on the pan channel (a two-arm beam whose pan points with 0–127
and spins with 128–255) — so you set a direction and a speed, never a DMX
value. It runs only on heads that can free-rotate: the effect picker lists
it when at least one fixture you're working on can, and its **Runs on** row
in the Show Tree says how many of them do ("2 of 4 fixtures (Pars have no
free rotation)"). A gobo or prism that rotates is not the head turning: it
is left alone.

| Setting | What it does |
|---|---|
| **Axis** | Pan, tilt, or both. A head that only spins one way round turns on the axis it has |
| **Speed** | A percentage: from the slowest the head goes (1%) to its fastest (100%), each head by its own range |
| **RPM** | Revolutions per minute, for a head whose definition gives them; 0 (off) uses Speed |
| **Direction** | Clockwise, counter-clockwise, alternate fixtures, or **Bounce**: reverse every **Seconds between bounces**, easing through each reversal |
| **Stagger seconds per fixture** | Each fixture starts this many seconds after the one before |
| **Fade-in seconds** | How long it takes to come up to speed. The look's Fade Out takes the spin down the same way |
| **When it stops** | **Hold where it stopped** sends the head's stop value; **Return to the look's position** also points it where the look does |

A head that spins on its pan channel itself can only stop by pointing, so
it returns to the look's position either way. A speed is written whole —
never part way to what is under it, which would be another speed or a
position.

## Beam

| Effect | What it does |
|---|---|
| **Gobo Chase** | Steps through gobo wheel positions across the fixtures |
| **Iris Pulse** | Iris pulse or chase, closed to open |
| **Zoom Pulse** | Beam zoom pulse or chase, narrow to wide |

## Lasers

| Effect | What it does |
|---|---|
| **Laser Pattern Chase** | Steps lasers through their own patterns on the beat, as Gobo Chase steps a gobo wheel — see [Laser Pattern Chase](#laser-pattern-chase) |

### Laser Pattern Chase

A new pattern on every step: **On the beat** (every bar, every 2 beats,
every beat, twice or four times a beat) or **Free** at **Speed** patterns
a second. It uses the laser's own patterns: the channel named for them
(Pattern, Graphic, Figure, Shape), or a gobo wheel where the definition
files its patterns as gobos. Slots that are off, sound active, auto or
random are skipped. It is listed for a fixture whose definition is a
Laser, or whose model says laser (a "laser moving head"), and only when
it has such a channel: a star-field laser with only dimming, strobe,
prism and colour macros (the Starry Laser Sky Light) has no patterns to
step, so the chase is not offered for it.

| Setting | What it does |
|---|---|
| **Order** | In order, back and forth, or random |
| **First** / **Patterns** | Which of the laser's patterns to use: from the First, so many of them (round again past the laser's last) |
| **Lights** | All on the same pattern, or each laser a step on from the last |

Only the pattern is set. Turning the laser on, its colour and its size stay
with the scene's other looks.

**It never steps a laser that is a hazard**, armed or not: a hazard takes
only the levels its cue sets, never an effect's
([Hazards and arming](fixture-manager.md#hazards-and-arming)). That is a
laser of class 3R or above, and one whose definition gives no class, as
none of the bundled ones do. Where the label says class 1 to 2M, set
**Laser class** on the definition's Hazard tab and the chase runs. For the
others, set the pattern in each cue; Show Review lists the cues where an
effect is on a hazard (**FIX-24**).

## Pixels and grids

These draw on a **grid**: the look's group as laid out in its head layout
(a run of strips, a matrix), or, across several groups, the rig as it
stands on stage. For pixel boxes and panels see also
[Matrix effects](#matrix-effects).

| Effect | What it does |
|---|---|
| **Confetti** | Random coloured speckles that blink and fade |
| **Meteor** | A meteor with a fading trail sweeps across the pixels |
| **Plasma** | Smooth shifting colour fields |
| **Step Climb** | Light climbs the steps a row at a time and drops back — see [Step Climb](#step-climb) |
| **Text** | Words on the grid — scrolling, or still in the middle; see [Text](build.md#text) |
| **Wand** | A bright wand sweeps across once, then clears |

### Step Climb

Light climbs the steps a row at a time and drops back to the bottom. A
step is every light at one height on the plot; where they are all at one
height, every light at one depth; where nothing is placed, one row of the
group's grid.

| Setting | What it does |
|---|---|
| **Pattern** | **One step and a tail**, **Fill up** (the steps fill from the bottom), or **Up and back down** |
| **Climb** | On the beat: how long one climb takes (a beat to four bars); **Free**: climbs a second at **Speed** |
| **Tail** | How many steps fade behind the lit one |
| **Direction** | Up, or down from the top |
| **Colour** | The look's first colour, or a colour a step through the look's colours |

## Matrix effects

Effects for **pixel boxes and panels** — the looks a pixel-mapping desk
throws across a festival box rig, done as effects. Each draws on a
**canvas**: the look's group as laid out in its head layout (eight boxes
side by side are one 120 × 5 picture), the rig as it stands on stage for
a look on several groups, or — a box in a look with no group — the box's
own grid (an XL-450 is 15 × 5). They're under the **Pixels** tab of the
effect browser, and work on any RGB matrix, strip or row of pars as well.

| Effect | What it does | Main settings |
|---|---|---|
| **Matrix Bars** | Bars of colour scan across, up or down, or bounce between the edges | Direction, Bars, Width, Tail |
| **Matrix Bouncing Balls** | Balls bounce round inside the canvas — floating free off every edge, or dropping and bouncing on the floor — with a soft trail and a flash as they hit | Count, Size, Trail, Gravity (off / on) |
| **Matrix Box Chase** | Whole boxes light in turn round the rig, a white hit as each comes on; on one box, its fifths take turns | Order (left to right, bounce, out from the middle, odd/even, random…), Lit, Fade, Flash |
| **Matrix Box VU** | Each box is a VU meter filling with the live audio — the whole level, low to high across the boxes, the bass or the highs — a peak dot holding the top; simulated on the beat while there's no audio | Source, Band, Gain, Release, Peaks, From (bottom, middle, left, middle across), Colours |
| **Matrix Checker** | A checkerboard that swaps on the beat — colours trade squares, squares go on and off, or crossfade | Swap, Square, Fade, Flash |
| **Matrix Chevrons** | Arrows march the way they point: right, left, up, down, out from or in to the middle | Direction, Spacing, Thickness, Angle |
| **Matrix Dissolve** | Pixel by random pixel from one look colour to the next, or to black and back, with a glint as each piece turns | Timing, Mode, Grain, Fade, Glint |
| **Matrix EQ** | Equaliser bars with falling peak dots, from the live audio input — simulated on the beat while there's none | Source, Bar width, Gain, Peaks, From (bottom / middle), Colours |
| **Matrix Fire** | Flames rise from the bottom and flicker, white-hot at the heart (the white pixels) | Height, Intensity, Cooling, Palette (look colours, classic fire, blue fire) |
| **Matrix Fireworks** | Rockets climb and burst into sparks that spread, fall and crackle out — bursting on the beat (the rocket goes up just before), or at random | Timing, Rise, Sparks, Size, Fade |
| **Matrix Gradient Sweep** | The look's colours as a gradient laid at any angle, sweeping along it, smooth or in bands, a line of white riding it | Angle, Width, Speed (minus = backwards), Blend, Sheen |
| **Matrix Image** | A picture or animated GIF on the pixels — see [Pictures and GIFs](#pictures-and-gifs) | Image, Fit (fit, fill, stretch), Timing, Speed, Tint, Highlights |
| **Matrix Iris** | An eye opens and closes in the middle — breathing, blinking, or snapping open on the beat | Motion, Shape (eye, circle, box, slit), Edge, Background |
| **Matrix Kaleidoscope** | A shifting pattern of the look's colours mirrored round the middle, turning slowly | Mirrors (2, 4, 6, 8-fold), Pattern (noise, bars), Scale, Spin |
| **Matrix Lissajous** | A bright line traces a figure-8 — or any Lissajous figure — its trail fading through the look's colours | X and Y frequency, Phase, Line width, Trail |
| **Matrix Noise** | Drifting clouds of colour sized for big pixels, with white glints at the peaks | Scale, Drift, Contrast, Palette (look, rainbow, fire, ocean), Glints |
| **Matrix Radar** | A line (or two, three, four blades) turns round the middle with a fading wake | Blades, Width, Wake, Direction |
| **Matrix Rain** | Drops fall down the columns with fading trails, each column at its own pace | Density, Trail, Direction |
| **Matrix Ripple** | Rings spread out from the middle, an edge, or anywhere — free running or one a beat | Timing, Spacing, Width, Fade, Origin |
| **Matrix Scanner** | KITT's scanner: a bar sweeps back and forth, easing at the ends, a tail fading behind | Direction (across, up and down), Count, Width, Tail, Motion |
| **Matrix Snake** | Snakes wind along a path: along the rows, up and down the columns, spiralling in, round the edge | Path, Snakes, Length, Colours |
| **Matrix Sparkle** | Colour twinkles that fade, with quick white flashes | Density, Decay, Flashes, Background |
| **Matrix Spiral** | Spiral arms wind round the middle and turn, a pinwheel of the look's colours | Arms, Tightness, Width, Direction |
| **Matrix Starfield** | Stars stream out from a point, faster and brighter as they come: warp speed | Density, Trails, Centre (middle, an edge, wandering) |
| **Matrix Strobe** | Strobe hits on the beat: the whole canvas, alternate boxes, a random box, random blocks, halves or rows | Pattern, Colour, Flash length, Decay |
| **Matrix Veins** | Veins of lightning climb slowly across the pixels (up, down, sideways or on a slant): big bright ones in front with white-hot cores, smaller dimmer ones behind rising more slowly (the depth), both swaying as they climb, on a haze of the look's second colour; hot pink on red with no colours in the look | Speed (minus runs them the other way), Direction (up, down, left, right, up on a slant), Pattern (0: this effect's own veins, unlike any other; 1–999: a pattern you pick, to match two looks), Size, Width, Sway, Far veins, Haze |
| **Matrix Zips** | Strobe flashes zip along the pixels and die away in a tail — one way, back and forth, out from or in to the middle, random zips per strip — or the whole run hits and fades (**Burst**); with **Look colours, white core** the core flashes white over a colour that lingers, like a hybrid strobe's tube over its plate | Pattern, Direction, Zip time, Width, Tail, Colour |
| **Matrix Wipe** | Colour fills and empties — across, from the middle, diagonally, as a circle — or wipes each look colour over the last | Direction, Cycle, Edge |

Colours come from the look, in its order (each bar, ring, chevron or step
takes the next); with no colour in the look each has colours of its own.

**Speed.** **speed** is in sweeps, rings or steps a second — or a beat
when the look is on a speed master ([Speed masters](#speed-masters)).
Effects with a **timing** setting can instead step **On the beat**, with a
**division** (every bar, every 2 beats, every beat, twice or four times a
beat); on the beat, every one lands on the same beat as the rest of the
show. With no beat running they fall back to their speed.

**Scope.** **Whole canvas** draws one picture across every box; **Each
box** draws the same picture in each — a ripple from the middle of every
box, a radar in each. **Each box, staggered** draws the same picture in
each box too, but each box a little behind the last, so the picture rolls
across the rig: a ripple starts in the first box and follows on box by
box, a scanner sweeps a moment later in each. Two settings go with it:

| Setting | What it does |
|---|---|
| **staggerOrder** | the order the boxes go in: **Left to right** (as they stand on stage), **Right to left**, **Out from the middle** (the middle pair first, then outwards, mirror boxes together), or **Random** (a fixed shuffle) |
| **stagger** | how far behind each box is, as a fraction of the effect's cycle — a sweep, a ring, a turn, a dissolve, a beat. 0.125 on eight boxes spreads one cycle across the rig; 0 is plain Each box |

Every matrix effect with a scope has all three (all but Box Chase, Noise,
Rain, Sparkle and Strobe, which work on the rig as a whole). On the beat,
the stagger is in steps of the beat clock, so the boxes still land on the
show's beat, one after another. Matrix EQ and Box VU keep the last few
seconds of the live audio, so a staggered box shows what was playing at its
moment. Only a fixture that is itself a grid counts as a box: a strip in a
matrix built of strips, or a par in a row of them, is just a place on the
canvas (staggered or not, it draws with the whole canvas).

**Spread.** Matrix Noise and Matrix Box Chase take the look's
[Spread](#spread) row: with it on, the spread decides where each head
sits in the clouds (Noise) or which box goes when (Box Chase, in place of its Order).

### Pictures and GIFs

**Matrix Image** plays a still picture or an animated GIF on the canvas.
In the look editor, **Choose…** picks the file (PNG, JPEG, GIF, BMP and
the rest this desk can read), and the line above it says what is
there: its name, size and frames. **Clear** lets it go; until there is a
picture, a heart beats in the look's first colour.

- **Kept in the show.** The picture is stored inside the look itself — the
  file as it was, encoded as text in the show file — so it travels with the
  show (another desk, a backup, a .qlcc) with nothing to relink or lose.
  Files up to **2 MB** are taken; a box rig is a few hundred pixels, so a
  small GIF is plenty. Decoded, frames are kept to 160 × 160 and the first
  240 of an animation.
- **Fit** shows the whole picture, letterboxed on black; **Fill** fills the
  canvas and crops what falls outside; **Stretch** fits it to the canvas
  exactly. On eight boxes side by side (120 × 5) Fill shows a band across
  the middle of a picture; Each box puts the whole picture in every box.
- **Timing.** A GIF plays at its own pace (**speed** 2 is twice as fast),
  or steps a frame **on the beat** (division as above).
- **Tint** blends the picture towards the look's first colour, keeping its
  light and shade; **Highlights** sends its near-white parts to the white
  pixels as accents.
- Each pixel is the average of the part of the picture it covers, so detail
  comes down to big pixels without sparkling. The frames are decoded once,
  ahead of the show, and shared by every look using the same picture.

### The white pixels

A box like the Warmdance XL-450 has rows of RGB pixels and rows of white
ones (RGB, W, RGB, W, RGB). Every matrix effect has a **white** setting
for them and a **whiteLevel** to scale them:

| white | The white pixels… |
|---|---|
| **Colour + accents** (default) | carry the white part of the colour — none for a saturated red, all of it for white — plus the effect's **accents**: a bar's leading edge, a sparkle's flash, a drop's head, a strobe hit |
| **Follow brightness** | light wherever the picture is lit (Matrix EQ's default, so the bars are solid) |
| **Accents only** | light only for the accents |
| **RGB only** | stay out of it; the accents go on the RGB pixels |
| **White only** | show the picture; the RGB pixels stay out of it |

It degrades gracefully: on a canvas with no white pixels (the XL-450 in its
135ch RGB mode, any RGB matrix) the accents flash white on the RGB pixels,
and **White only** draws the picture in white on them; on one with no RGB
pixels (its 30ch white mode) the picture is drawn in white whatever the
setting, and two-colour effects (the checker) go on and off instead.

A plain look does the same for the white pixels: a **Colour** lights them
with the white in it (White and Warm White do, Red and Blue don't), dimmed
by the look's **Dimmer** — the box has no dimmer of its own, so the colour
is the light and a Dimmer alone leaves the box dark.

**Set the box up first.** The XL-450's 165ch mode numbers its 45 RGB heads
before its 30 white ones, so its LED layout must say which row is which:
right-click the fixture → **LED Layout…**, type `RGB, W, RGB, W, RGB`,
**Save to Show** — see [LED Layout](fixture-manager.md#led-layout) (or
check with **Grid Probe**). The canvas follows the layout as soon as it is
saved, a loose box as its own 15 × 5 grid. Make one group of the boxes as they hang for a whole-rig
canvas, or use a group per kind (RGB rows, white rows) when you want them
driven apart.

## Music and control

| Effect | What it does |
|---|---|
| **Audio Spectrum** / **Audio VU** | Light with the live audio spectrum / level |
| **MIDI Keys** / **MIDI Flash** / **MIDI Comet** / **MIDI Puddles** | Light from the notes played on a MIDI keyboard — keys, a flash, comets, ripples |

### On the beat

Effects that follow the beat (a **Beat sync** setting, or a beat-made
effect) all read **one beat clock**, so they're on the same beat however far
apart they were started. Turn the clock on in the programmer strip's
(Build and the Show Tree) **Beat** menu (**Internal beat on**, and the **BPM**; the button then reads
"Beat 120"), or **Tap** it: the tempo comes from
your last four taps (pause two seconds to start over), and the beat lands
on your last tap — every beat effect jumps onto it. A single tap just moves
the beat. An external beat (MIDI clock, audio) pulls the clock onto its
beat gently rather than jolting it.

### Spread

Effects that chase across their heads share one **Spread** row in the look
editor, so they all spread the same way: the dimmer, colour and pan/tilt
phasers, the pulses, rainbow, warm/cool, gobo chase — and
every movement effect: orbit, diamond, figure 8, Lissajous, ballyhoo,
sweep, wave, wander, fan, drawn path, spotlight chase, and Stage Shape's
outline:

- **Amount** — how far the effect's cycle runs across the heads: **1** is
  one full wave across them, **0.5** half a wave, **2** two waves. At
  **its own** (0) the effect uses its own spread setting, as before.
- **Axis** — what puts the heads in order: **in look order**, the head
  layout's **columns** or **rows**, or where they stand: **stage left to
  right**, **front to back**, **by height** — or round the look's **Aim
  target**: **out from the target** (nearest first, a ripple outward) or
  **around the target** (from straight downstage of it, round towards
  stage right, a sweep). Heads at the same place share a phase (a column, a bar seen
  from the side). With no Aim look, the target axes use centre stage.
- **Direction** — which way the wave runs. **Forward** goes the way the axis
  is named: the first head to the last, stage left to right, front to back,
  from the top down, out from the target. **Reverse** goes the other way,
  **centre out** starts in the middle, **ends in** at both ends.
- **Wings** — split the heads into mirrored parts, the first running the way
  Direction says (2 wings: *forward* runs in from both ends to the middle
  seam, *reverse* out from it).
- **Blocks of** — neighbouring heads that share a phase.

Up to 0.6.1 these names read backwards on many effects (a *centre out*
Breathe ran from the ends to the middle). Shows made there keep moving
exactly as they did; the row now shows the name for the way each one really
runs, so an old *reverse* may read *forward*.

With the spread on, the effect's own spread (and a phaser's reverse) is
hidden — the Spread row stands in for them — and a **preview** under it
shows the look's heads where they stand, coloured by phase (the same colour
is the same moment in the cycle; a cross marks the target).

On **Stage Shape**: **Size** (the shape's radius) and **Height** are lengths,
shown and typed in the unit Settings ▸ Appearance ▸ Units picks; a closed shape gives each head its phase as its place
round the outline (amount 1 = evenly round it once); a **Line** runs the
heads end to end at amount 1. Any direction works: *reverse* walks them the
other way round, *centre out* / *ends in* and **wings** pair heads up on
the same point, which is a look in itself.

### Speed masters

Tempo masters for effects to run on, so one tap or one fader moves
everything on a master together. Open them from the programmer strip's
(Build and the Show Tree) **Beat** menu → **Speed Masters…**. **Masters:** at the top sets how many
the show uses — 4 to 16 (fixed slots, so a control surface can map them).
Each row has:

- **Follows** — **Its own tempo** (a BPM — typed numbers apply as you
  type — **Tap**, a **Rate** fader from 0 to 200 %), or the **Main
  clock**, the **Show timeline** or another master at a **Ratio** (×¼ to
  ×4): ×2 plays two beats to the other's one, on the other's beats; ×½ one
  to its two. A master can't follow one that follows it.
- **Show timeline** follows the running show's beats at its playhead:
  inside a song with its own tempo (see Shows, *A song's own tempo*) the
  song's beats from its first downbeat, elsewhere the show's beat grid (a
  BPM Time division). So when the show follows MIDI timecode, everything
  on the master locks to the song's bars and beats. A master set to follow
  the timeline shows in the footer even with nothing on it yet, and its
  light and footer button beat while a show plays. With no show running
  it follows the main clock.
- **Pause** — the master stops; everything on it freezes where it is.
  A following master picks up on the beat again when un-paused.
- A light that flashes on the master's beat.
- **Inputs…** — drive the master from a MIDI controller (or any input):
  **Tap** and **Pause** on buttons (Pause: press to stop, again to go on),
  **Rate** on a fader — its middle is the tempo as set, the top double,
  the bottom stopped. Move the control with **Auto Detect** on, or choose
  it; the button then reads how many are mapped. Saved with the show.

- **From the Virtual Console** — a **slider** (or knob) in **Speed
  master** mode (its properties → **Speed master** tab → **Switch to Speed
  Master Mode**) moves one master's **Rate** (the middle is the tempo as
  set, the top double, the bottom stopped) or its **Tempo** between two
  BPMs you choose; it reads "100 %" or "128 BPM" and follows the master
  tapped or moved anywhere else. A master following another has no rate
  or tempo of its own: the slider reads *n/a*. A **Speed Dial** set to a
  master (its properties → **Speed master**) makes its time one beat —
  500 ms is 120 BPM — and its **Tap** taps the master. A controller mapped
  to the slider's or dial's external input drives the master the same
  way. Saved with the show.

A master **nothing uses** stays out of the way: its row is here to set up,
but its light is an empty ring ("Nothing is on this master yet") and doesn't
flash. A master is used when an effect, a look, a chase, a chase step or a
collection is on it, when a controller input or a VC slider or dial
drives it, or when a used master follows it.

The used masters also sit in the **footer**, beside the Grand Master: a
button for each, reading its tempo ("Pars 120", or "paused") and lit
orange on its beat — none at all until something is on a master. While its
**rate** is being moved (the fader, or a controller), a green bar fills the
button left to right to the level (half way is 100 %, full is 200 %), then
fades a second after you let go. **Settings ▸ Appearance ▸ Speed master
beat** chooses how the beat shows: a **Blink**, a **Bar across each beat**
(an orange bar filling the button's foot through each beat), or **No
beat**, and **Show the beat** chooses when: **Only while something on it
plays** (the default: a look, chase or effect on that master, or on one
following it, is running), or **Always**. Click one to open this window at
that master. Untick **Speed Masters** in **View ▸ Footer** to put
them away (or right-click them and choose **Hide**). With more than eight in use the names are
shortened (an unnamed one shows its number, "S9"); the tooltip has it all.

**What runs on a master** — choose **Speed** in any of these; the
innermost choice wins:

| Where | Setting | Default |
|---|---|---|
| The effect | Look editor → **Speed** | As the look |
| The look | The look's header → **Speed** | As played |
| A chase step | The chaser's **Speed** column | As the chase |
| A chase | The chaser editor's **Speed** | As played |
| A collection | The collection editor's **Speed** | As played |

"As played" means whatever started it says: a chase hands its master (or
the step's own) to the look it plays, a collection to its members — so the
same look can run on Speed 1 in one chase and Speed 3 in another. With
nothing set anywhere an effect keeps its own speed, as before.

**Own speed** has a setting of its own beside the **Speed** list:
**Own speed ×1.00**. ×2 runs the effect twice as fast, ×0.5 half — every
effect has it, also those with no speed setting of their own (Confetti,
Matrix Sparkle), and it multiplies the effect's own speed when it has one.
A change never jumps the effect. On the main clock or a master the master
sets the pace instead, and the setting is hidden.

**A WLED effect** that runs on the device follows both too. Own speed
multiplies the look's **Speed** that is sent to the WLED (×2 sends twice
the speed, up to the WLED's top speed). On the main clock or a master the
Speed is as set at 120 BPM: twice it at 240, half at 60, and it moves with
the master's tap and rate fader. The device runs its effect on its own
clock, so it follows the tempo but not the beat itself.

**An EFX or RGB Matrix** in a collection or a chase follows the
collection's or chase's **Speed** the same way: as made at 120 BPM, twice
as fast at 240, held while the master is paused. Off a master it keeps its
own speed.

A look's **Speed** and its **Spread** belong to the look, not to the
effect: trying other effects in the look editor's picker — a click or a
double-click on a tile — keeps them, so you can audition effects without
setting the master again. An effect preset that sets one of them still
wins. How it runs (**Runs**, **At the end**, **Length**) stays with the
effect it was set for.

On the main clock or a master, an effect's **rate** (or **speed**) counts
**cycles per beat** — 1 is once a beat, 0.25 once a bar — and the look
editor labels it "(per beat)". It stays on the beat, follows the master's
tap and rate, and stops when it's paused.

A **chase that counts in beats** (its tempo set to Beats) on a master
steps on that master's beats — tap the master and the chase follows; pause
it and the chase holds on its step. A chase counting in time keeps its
times; only the effects in its looks follow the master.

### Effect controls on the Virtual Console

A **slider or knob** on the Virtual Console can move one setting of an
effect while it plays, so a busking op rides an effect's speed or spread
on a fader instead of opening the look editor. In the slider's properties,
**Effect** tab → **Switch to Effect Mode**, then choose:

- **Controls** — **The current effect** (the effect started last, or
  selected last in Build's look editor, that still plays: one fader for
  every song), **The effect playing on a group** (the newest one on that
  group's fixtures), or **This effect** (one effect palette). The current
  effect can be limited to a **Group**.
- **Setting** — **Speed**, **Size / Width**, **Rate**, **Offset /
  Spread**, **Direction**, **Intensity** or **Colour 1 hue**. Each effect
  calls these its own way; the slider finds them (an effect's `speed` or
  `rate`, `size` or `width`, `spread`, `phaseSpread` or `offset` — else the
  look's **Spread** amount —, `direction` or `reverse`, `intensity` or
  `level`). The slider covers the setting's own range; a list (a
  direction's choices) steps through them. An EFX or RGB Matrix that
  starts is an effect too: **Speed** (×¼ to ×4, the middle as it was),
  **Direction**, **Intensity**, an EFX's **Size**, an RGB Matrix's
  **Colour 1 hue**.

The slider reads the value ("1.50", "Clockwise", "×2.00") and, under it,
the effect and setting ("Truss Wave · Speed"); **n/a** when the effect has
no such setting, *not playing* when this effect doesn't play, *no effect*
when none does. The value is **live**: the palette (or the EFX) keeps what
it had, and the value goes when the effect stops — start it again and it
plays as stored. **Store**, under the slider, keeps it: into the effect
palette (Colour 1 hue stays live: the colour belongs to the look), or in
the EFX / RGB Matrix. A controller mapped to the slider's external input
moves it as any slider. Saved with the show.

## Stack a movement and an intensity effect

Several effects play together on the same lights when each does a
different thing: a **Ballyhoo** (or Circle) on pan and tilt, and a
**Breathe** (or any dimmer effect) on the level. Why it works: a movement
effect leaves the dimmer alone and a dimmer effect only scales the level,
so neither covers the other.

- **In the Show Tree**: on the layer, use the **Effect** row's **⋯ ▸ Set
  to** (every effect palette is listed) or **Design a New Effect…**. A
  layer holds one effect of each kind — Colour, Dimmer, Position, Beam,
  Other — each on its own row; another of the same kind replaces it.
  One effect palette on several layers, or an effect on the whole cue,
  is **one** effect over all of them: every layer's lights move, each
  from its own layer's colour and level.
- **In Build**: a scene's Looks list takes as many effects as you like:
  drop them in, or **+ Effect ▾ ▸ Effect Palette…** in the Workbench. Drag a
  look's row to change the order (lower wins where two set the same
  channel; ⌥ copies).
- **Which colours an effect plays** is said in one line at the top of its
  settings: *the Colour looks under this effect*, else *the look's own
  colour* (no Colour look under the effect), else *its own* colours. It
  changes as you add or remove a Colour look. An effect that takes no
  colours has no line.
- **An effect's own colour or dimmer** sits under it in the list and stays
  with it. Each effect's block of settings has a faint tint behind it, a
  shade different from the next effect's, so you can see where one begins
  and ends.
- **Moving a look to another layer**: drag its row onto the layer in the
  Workbench (⌥ copies), one undo step. Within one layer of a cue the
  looks play in their kind's order.

## How a look stacks

A look's **Looks list** is a stack, read **top to bottom**. The same rules
hold for every fixture, every look and every effect, whether the look is on
fixtures or on a fixture group, and while you edit it live.

### 1. Static looks set the base

Colour, Dimmer, Pan/Tilt, Aim, Gobo and the rest paint the look's base.

- **The lower one wins** on what two of them both set: two Dimmers, the
  lower one's level; two Pan/Tilts, the lower one's position — never "the
  higher value", never a mix.
- **Colours are numbered, not stacked.** The first Colour look is the look's
  **colour 1**, the next **colour 2**, and so on. A fixture with one colour
  shows colour 1, whole. A fixture with more colour sets (a bar with two RGB
  cells per head) takes colour 2 on its second set. Effects use them as
  their first, second, third colours. A colour wheel, CMY and a white LED
  follow colour 1.
- **A Dimmer on a fixture with no dimmer channel** (an RGB batten) dims its
  colour instead — the same way it dims an effect's colour on it.

### 2. Effects play on top of the base

Effects run over the base, in list order:

- A **colour effect** (Rainbow, a chase, a WLED effect…) **replaces** the
  base colour on the heads it lights — it doesn't add to it: Cyan under a
  rainbow doesn't wash every hue pale, Blue under a red effect isn't
  magenta. White, and any emitter the effect doesn't name, go dark under it.
  Heads it leaves black keep the base colour.
- A **dimmer effect** (Breathe, Dimmer Phaser, Wave, Candle…) **scales**
  whatever is there: the fixture's master dimmer; else the head's own dimmer
  (a mover whose definition puts its Dimmer in its head); else, with no
  dimmer at all, its colour. Half of a look at 50 % is 25 %. On a fixture
  whose master dimmer serves several heads (a two-arm beam), the brightest
  head sets it: one lit arm is enough.
- A **movement effect** (Ballyhoo, Orbit, Figure 8…) moves round where the
  look's Aim or Pan/Tilt points each head ([Position](#position-moving-heads)),
  and leaves the colour and dimmer alone.
- On a **colour-wheel** fixture an effect's colour picks the nearest slot by
  its **hue**, not its brightness — a breathing blue stays on the blue slot
  while the dimmer breathes.

**Two effects on the same thing:** the **lower one wins** (a colour, a
position, a gobo); **dimmer effects multiply** (two at half: a quarter); a
colour that only adds to what's there (sparkle over a pulse) combines with
it, the brighter showing.

### 3. What belongs to an effect

A **Colour or Dimmer placed under an effect** — after it in the list, before
the next effect; dropping one onto an effect nests it there — **belongs to
that effect and applies to it only**:

- An effect that uses colours takes them as **its** colours and level,
  whatever the look's are.
- An effect that doesn't (a ballyhoo, a gobo chase) has them applied **with
  its output, on the heads it drives**, for as long as it plays.
- They are **not** part of the look's base: the heads the effect doesn't
  drive don't get them.

An **Aim, Pan/Tilt, Gobo** (anything that isn't a Colour or Dimmer) is never
an effect's: wherever it sits in the list, it is the look's.

### 4. The look's own apply across all its effects

The Colours and Dimmers **above every effect** are the **look's own**:
they're the base, and every effect that has **no** colour or dimmer of its
own uses them. An effect with its own uses its own.

### The stack checker

![A covered movement effect, marked in the Build tab's outline](../images/effects-stack-checker.png)

1. **A marked look** — a warning sign in its row; hover it for why. Here two
   movement effects are on the same heads: the lower wins, so the upper one
   is **Covered**.
2. **The scene's row** counts what is marked in it (⚠ n); its page lists
   them in full.

The Build tab's outline checks the stack against these rules as you build it, and
marks a look (a warning sign in its row; the reason in its tooltip) when it
won't do what it seems to, with a line under the list saying how many:

- **Never shows** — a static look the one below it always covers (two
  Dimmers, two Pan/Tilts: the lower wins).
- **Covered** — an effect another below it overrides on the same heads (two
  colour effects, two movement effects); "on 3 of its 8 heads" when only some.
- **Replaced** — the look's colour, where a colour effect with its own colour
  lights the heads (it shows only where the effect leaves a head dark).
- **Belongs to the effect** — a Dimmer under a movement effect reaches only
  the heads that effect moves; the look's other heads get no dimmer.
- **Does nothing** — an effect for a kind of fixture the look hasn't.
- **No Aim or Pan/Tilt** — a movement effect with nothing to move round.
- **Colour 3 of the look** — a colour no fixture has a set for and no
  effect uses.
- **Black** — a Colour look that is all zero (a "White" saved as
  #000000): the heads it colours give no light, and an effect that takes the
  look's colours (Confetti, a chase) gets black from it too.
- **Can't move** — on an Aim, Pan/Tilt or movement look: a fixture whose
  definition marks every Pan (or Tilt) channel Fine has no coarse channel to
  turn the head, so it stays at 0 whatever the look says. Make the main
  channel Coarse in the fixture definition.
- **No targets** — the look lights nothing until fixtures or groups are
  added.

### Trying a palette on

While the look editor edits a palette the look on the canvas doesn't have,
it's **tried on** that look (not saved into it) by the same rules: a Colour
as the look's colour 1 — so an effect with no colour of its own shows it
too — and anything else as the lowest of the look's own, above the first
effect, so it wins what it sets.

### Examples

On a par (master dimmer), an RGB batten (no dimmer), a colour-wheel mover
(its dimmer in its head) and an RGB mover:

| Looks, top to bottom | What you get |
|---|---|
| Blue · Red | Blue (colour 1); a two-cell fixture: blue and red |
| Full · Dimmer 50 % | 50 % — the lower |
| Blue · Dimmer 50 % | Blue at 50 %; the batten's blue itself at half |
| Blue · Full · colour effect | The effect takes the look's Blue |
| Blue · Full · effect · **Red** | The effect's own Red; Blue doesn't show through |
| Blue · Full · red effect | Red — replaced, not mixed |
| Full · effect · Green · effect · **Blue** | Blue — the lower effect, each with its own colour |
| Blue · Full · Breathe | Blue, its level breathing (master, head or colour dimmer) |
| Blue · Full · Breathe · Breathe | The two multiply |
| Blue · Full · Ballyhoo | Movers sweep round the look's aim, blue at full |
| Blue · Full · Ballyhoo · **Red · 50 %** | The movers red at 50 % while it sweeps; the pars stay blue at full |
| Blue · Ballyhoo · **Full** | The movers at full; the pars dark — Full is the ballyhoo's, not the look's |
| Blue · effect · **Pan/Tilt** | The Pan/Tilt still points the heads: it's always the look's |
| Full · Ballyhoo · Orbit | The Orbit moves them — the lower |
| Green · Full · colour effect · Breathe · Ballyhoo | Every effect uses the look's Green and Full |

These are the look-stack tests (`engine/test/lookstack`): every row above
is checked end to end, through to DMX, on all four kinds of fixture.

## Diagnostics

These are the browser's **Tests** tab, last. They check a rig, not a show, so the tab shows only with **Show All Effects** on (greyed, with why), and a board's jog never steps onto them.

| Effect | What it does |
|---|---|
| **Grid Probe** | Colours each pixel by its grid column (red) and row (blue) — shows how a group's layout maps onto the rig |
| **Step Test Pattern** | For LED-strip steps: each strip counted, each step numbered and named, a spinner that stops if output freezes — see [Step Test Pattern](build.md#step-test-pattern) |

## WLED

| Effect | What it does |
|---|---|
| **WLED device effect** | Any of the device's own effects, run on WLED fixtures themselves |
| **WLED Android, Aurora, Blends, Blink, Blink Rainbow, Bouncing Balls, Bpm, Breathe, Candle, Candle Multi, Chase, Chase 2, Chase 3, Chase Flash, Chase Flash Rnd, Chase Rainbow, Chase Random, Chunchun, Color Clouds, Colorful, Colorloop, Colortwinkles, Colorwaves, Dancing Shadows, Dissolve, Dissolve Rnd, Drip, Dynamic, Dynamic Smooth, Fade, Fairy, Fairytwinkle, Fill Noise, Fire 2012, Fire Flicker, Fireworks, Fireworks 1D, Fireworks Starburst, Flow, Flow Stripe, Glitter, Gradient, Halloween Eyes, Heartbeat, Hyper Sparkle, ICU, Juggle, Lake, Lighthouse, Lightning, Loading, Meteor, Meteor Smooth, Multi Comet, Noise 1, Noise 2, Noise 3, Noise 4, Noise Pal, Oscillate, Pacifica, PacMan, Palette, Percent, Perlin Move, Phased, Phased Noise, Plasma, Police, Popcorn, Pride 2015, PS 1D Balance, PS Chase, PS Dancing Shadows, PS DripDrop, PS Fire 1D, PS Fireworks 1D, PS Hourglass, PS Pinball, PS Sparkler, PS Spray 1D, PS Springy, PS Starburst, Railway, Rain, Rainbow, Rainbow Runner, Random Colors, Ripple, Ripple Rainbow, Rolling Balls, Running, Running Dual, Saw, Scan, Scan Dual, Scanner, Scanner Dual, Shimmer, Sine, Sinelon, Sinelon Dual, Sinelon Rainbow, Solid, Solid Glitter, Solid Pattern, Solid Pattern Tri, Sparkle, Sparkle Dark, Sparkle+, Spots, Spots Fade, Stream, Stream 2, Strobe, Strobe Mega, Strobe Rainbow, Sunrise, Sweep, Sweep Random, Tetrix, Theater, Theater Rainbow, Traffic Light, Tri Fade, Tri Wipe, TV Simulator, Twinkle, Twinklecat, Twinklefox, Twinkleup, Two Areas, Two Dots, Washing Machine, Wavesins, Wipe, Wipe Random** | WLED's effects with a qlcconsole version that runs on the look's other fixtures too, at WLED's speed, intensity, palette and colours |
| **WLED DJ Light, Freqmap, Freqpixels, Freqwave, Gravcenter, Gravcentric, Gravfreq, Gravimeter, Juggles, Matripix, Midnoise, Noisefire, Noisemeter, Noisemove, Plasmoid, PS GEQ 1D, PS Sonic Boom, PS Sonic Stream, Puddlepeak, Puddles, Ripple Peak, Rocktaves, Waterfall** | WLED's sound-reactive effects, the same way, following the audio input (Inputs/Outputs); dark with none |

See [WLED effects](build.md#wled-effects).

## RGB Matrix algorithms

The classic **RGB Matrix** function (Build ▸ Effects) has its own
algorithms — Fire, Text (with a **Centered** style), Plasma and many
scripted ones. The effect browser lists them in a tab of their own,
**RGB Matrix**; where one shares a name with an effect, it is
"&lt;name&gt; (RGB Matrix)".

## Writing your own

An effect is a JavaScript file in your **EffectScripts** folder
(`~/Library/Application Support/qlcconsole/EffectScripts` on a Mac,
`%USERPROFILE%\qlcconsole\EffectScripts` on Windows,
`~/.qlcconsole/EffectScripts` on Linux); it
appears in the browser next time the app starts. The script is handed every
fixture (each head of a pixel fixture), the look's colours and its own
settings each tick, and returns what each should do. In the Look Editor,
an Effect look's **Script ▾** has **New Script…** (a new one from a
template) and **Edit Script…** (the one behind the picked effect; for one
that comes with qlcconsole it offers **Make My Copy** and edits that, since
the next update would replace changes to ours). They are
at the **Advanced** [level](getting-started.md#levels): at Student and
Standard, **Script ▾** holds **More at Advanced…**, which offers the
switch. Effects already written play at every level. See the
[Effect script API](../dev/EFFECTSCRIPT_API.md) for the full reference.
