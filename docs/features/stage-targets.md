# Stage Targets &amp; Aim Solving

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

Lengths in this guide are written in feet and inches, the default. The app shows and reads every length in your **Settings ▸ Appearance ▸ Units**.

## Why

Pointing a moving head at something specific — a mark, a drum kit, a
person — normally means dialing in raw pan/tilt DMX by hand, separately for
every fixture, because every fixture has a different rig position and mount
orientation. Move the truss, or re-hang the fixture, and you redo all of it.

This fork lets you mark **where** something is in 3D stage space once, as a
**Stage Target**, and have each fixture's own rig geometry decide **how** to
point there. Move the target — or the structure it's bound to — and every
look that aims at it re-solves automatically.

## Target kinds

| Kind | Represents | Drawn as |
|---|---|---|
| **None** (a plain mark) | A bare point | Amber crosshair |
| **Person** | A standing subject of a given **Height** (5'9" unless set), drawn that tall and aimed at the chest — 80% of it | Crosshair over a lofted human silhouette |
| **Drum Kit** | A low, wide subject | Crosshair over a footprint rectangle, aimed lower by default |
| **Keyboard** | A keyboard on an X-stand, 4 ft 7 in × 1 ft 8 in, aimed at 3 ft 7 in (hands and face) | A keybed with key stripes over the stand's X; in the Rig View, a slab on an X-stand |
| **Grand piano** | A grand, lid up, 4 ft 11 in × 5 ft 11 in, aimed at 3 ft 7 in | The curved case with the keybed on the house edge; in the Rig View, the case on legs with the lid propped |
| **Upright piano** | An upright, 4 ft 11 in × 2 ft, 4 ft 3 in tall, aimed at 3 ft 11 in | A box with the keyboard edge; in the Rig View, a box with the key ledge |
| **Equipment rack** | An amp or equipment rack, 2 ft × 2 ft, 3 ft 11 in tall, aimed at 3 ft 3 in | A box with rack-unit lines; in the Rig View, a box with units on its face |
| **Speaker** | A powered speaker on casters: the box 1 ft 10 in × 1 ft 8 in and 3 ft 3 in tall, sitting 4 in up; aimed at 2 ft 7 in | A box with the cone circle and a tick on the face it points from; in the Rig View, a cabinet on four little wheels |
| **Staff** | A hand prop: a pole 5 ft 11 in long unless its **Height** says otherwise. A person can [hold it](#props-someone-holds) | A wooden pole, upright; from above, its top as a ring round a dot |
| **Candle** | A hand prop: a flameless candle, 6 in, [lit by the show](#candles) through an IR remote | A small candle; a flame when it was last told to be lit |
| **Area** | A region of deck, not a point: the lights aimed at it [cover it](#area-targets), each its own part | A dashed-outline footprint rectangle |
| **Structure** | Bound to a truss/platform/steps/tower — its position *follows* whatever it's bound to | Crosshair, position always live |
| **Line** | A curve in space — every light aimed at it gets its **own** point on it, evenly spaced | The curve, square handles at its ends, round ones at its mid points, and a crosshair at its centre |

The band kinds (Keyboard, pianos, rack, speaker) start at the sizes above and
resize in **Size (W x D)** like a Drum Kit. They stand in front of a stage
feature as a person does (Show Review does not call them "on" the cyc). The
speaker, like the others, **turns with `]` and `[`** (15 degrees; `}` and `{`
one degree): its tick and its grille face the way it points, on the plot and in
the Rig View. They are the **Subject** choices in Edit Target; adding one adds
no menu item.

A target being **aimed at** by the currently-open scene shows fading
concentric rings around its crosshair — that's a separate, temporary fact
from the target merely existing (a target is always drawn once created).

## Creating and binding a target

Targets are created on the Lighting Studio plot (Top, Front or Side):

1. Right-click an empty part of the plot ▸ **Add Here ▸ Target Position**
   (or **Person** for a ready-made Person target), or right-click a deck,
   stand, tower or truss ▸ **Add ▸ Target Here** (or **Person Here**). The
   toolbar's **Add ▸ Add Target Position** works too.
2. The **Edit Target** dialog opens: name, X/Y/Z, a **Subject** kind
   (None/Person/Drum Kit/Keyboard/Piano/Rack/Speaker/Structure/Area), a **Follows** picker
   (a riser, truss or tower, for a plain or a Structure-kind target; or a
   **Light** in the floor -- see [A target on a light](#a-target-on-a-light-a-focus-point)),
   a per-target aim-height override, size
   (for Area, Drum Kit and the band kinds), and color.
3. An Aim palette named after the target is created for you automatically
   (unless one already exists) — an **Aim** palette, not a Pan/Tilt one,
   specifically because Pan/Tilt carries fixed angles and won't follow the
   target if it moves later.

To actually point fixtures there: in either the general Palette editor or
the Build tab's [Look Editor](build.md#the-inline-look-editor),
pick the target from the Aim palette's target combo, then drag that palette
onto a scene as a look — see [Build Tab](build.md). Every
aimable fixture the scene reaches (directly or through a group) points at
the target when the look resolves.

Deleting a target doesn't touch the palettes that reference it — any Aim
look using a deleted target just stops resolving, and the fixtures hold
their last position. The delete confirmation names every scene that would
be affected before you commit.

**Where a target is, in crew terms.** Beside each target the plot writes
its place from the stage marks ("SR 7' 11" · US 10' 2"", or `SL 2.4 · US 3.1 m` on a metric show: left or right of the
centre line, up or downstage of the number line), live while you drag
it. The Rig Overview writes it too, and focus calls say it ("SL 2, US
1"). **Show ▸ Target Positions** hides it. See
[Stage marks](lighting-studio.md#stage-marks-centre-line-curtain-line-number-line).

### A target on a light: a focus point

An uplight or a step bar sits where the plot says, and the studio plot is
measured: that makes it a point to focus to. In **Edit Target**, leave the
Subject at **None** and set **Follows** to the light (each light in the
floor is listed as **Light —** and its name). The target then stands on the middle of the top
of that light, and moves with it when the light is moved on the plot. Use
it in a focus call (**Focus to**) or Quick focus like any target: the
overhead head is aimed at the can, you nudge it until it really lands
there, and save.

Each save to a target also keeps a **focus observation** with the show:
the head, the target, the pan and tilt it was sent (its offsets in) and
where the target was -- the latest for each head and target. A target on
a light says so (*a light*); one placed by hand is *by hand*. Focus a head
to two or more points and the [focus report](focus-calls.md#measured-points-in-the-focus-report)
fits its offsets from them and says whether the points agree; a camera
that sees where a beam lands will add the same record later. Keeping one never marks the show
modified: it is saved with the show the next time you save it. A save during a
practice keeps none: its offsets are the practice's, not the rig's.

## Which targets the rig shows

The plot and the Rig Overview draw only the targets **the cue on show
uses**, so a busy stage reads at a glance: its Aim looks (line aims too)
and effects centred on a target. On show means:

- **Live**: what plays now (a list's cue, a preview) and the scene loaded
  in Build;
- **Blind** (Operate's Blind view): the cue you are editing in the Show
  Tree;
- **Nothing on show**: every target.

A target you place stays drawn (you can't lose one you just put down), and
so does a selected one. **Show ▸ All Targets**, on the plot's or the Rig
Overview's footer, draws them all, always; it is remembered.

## Area targets

An **Area** with a size (width across the stage, depth up and down it) is
covered, not pointed at: an Aim look at it splits it into one zone per
light and aims each light at its own zone. Every arm of a two-arm beam is a
light of its own. Before 0.3.1 every light pointed at the area's centre,
at the area's own height, and the corners stayed dark.

- **Who takes which part.** The lights are matched to the zones by where
  they hang: low and downstage lights take the downstage ranks, high and
  upstage ones the ranks behind, stage right lights the stage right zones.
  Two towers of three shelves either side of a chorus on risers: each
  tower lights its own half, the bottom shelf the front rank and the top
  shelf the back rank on the risers. For a regular rig no two beams cross.
  Where two ways of sharing the zones out fit where the lights hang
  equally well (the two arms of a beam bar, the washes mirrored on two
  towers), the one that lights more of the area wins.
- **How high.** Each light aims at its zone's centre, at subject height
  above whatever is under it there (the deck, a riser, a step's tread): a
  person's chest, 4 ft 7 in, or the area's aim height when you set one. Not the
  area's own Z.
- **How much it covers.** Under the layer's Position row in the Show Tree,
  and on the Aim look's page in the Look Editor (Build ▸ Workbench, or a
  Show Tree layer's look), the plan shows the area, each light's zone
  (dotted), each beam's footprint at subject height (as wide as its zoom
  has it: a Zoom look in the same scene or layer, else its own zoom value,
  else the fixture's now, else the definition's lens, else 20°), and
  hatches what no beam reaches. The Look Editor draws it for the lights
  the look is open with; opened on its own, with no lights, it says
  *Open this look from a scene or a Show Tree layer with moving heads to
  see how they cover Chorus.* A spot
  counts as lit only if it is lit **at head height and on the deck** (the
  deck, riser or step top under it): a wash that reads 100% at head height
  can still leave the deck corners dark. The plan hatches the two kinds of
  miss differently, with a small legend: red slanting one way where the
  **deck is dark**, violet slanting the other where **head height is dark**
  (crossed where both are). The line above it says how much is lit at
  both: *Covers 82% of Chorus · deck dark upstage left · heads dark
  downstage centre*. Show Review notes a cue that leaves more than a tenth
  of an area dark ([MOV-13](show-review.md)). Where the dark is, fix it with
  a wider zoom, a light more, or a steeper tilt for a beam that only grazes
  the deck. The aim points do not change: lights still aim at head height.
- **Point at the centre.** To put every light on the middle of the area
  instead (a tight special, a sculpted look), tick **Point at the
  centre** on the Aim look's page in the Look Editor. Every light then
  aims at the area's centre, at the same subject height above the deck
  or riser there; the plan draws all the beams meeting there and the line
  under it ends *· every light at its centre*. It belongs to the look, so
  every cue using that look changes with it. Untick it and each light
  takes its own part again.
- **When it's still a point.** An Area with no size, and every other kind,
  aims every light at its one point, as before.
- **The areas on other plans.** The Look Editor's Pan/Tilt page and a
  Formation's preview draw the show's areas under their plan, outlined
  and named, so you can see where a stored position or a line formation
  falls on them. That plan is still fitted to its lights, so an area far
  from them is cut off at the edge.

The zoning rule, the coverage model and why: docs/design/AREA_COVER.md.

## Line targets

A **Line** spreads lights out instead of converging them: every head an Aim
look points at a line gets its own point on it, the first light on one end,
the last on the other and the rest evenly between — evenly *along the
curve*, however it bends.

**Making one:** right-click the floor → **Target Line Here** (or the
Lighting Studio's **Add > Add Target Line**): a straight 13 ft line across
the stage, centred where you clicked. An existing target becomes one by
choosing **Line** as its Subject in the Edit Target dialog.

**Shaping it** (Lighting Studio, Top, Front or Side view, in Design mode):

| Do this | And |
|---|---|
| Drag an **end** (square handle) | Moves that end: extend, shorten, swing it round |
| **⌥-drag** an end | Extends or shortens it along the line's own direction only |
| **Double-click the line** | Adds a point there, on the curve, so nothing jumps |
| Drag a **mid point** (round handle) | Bends the line through it |
| **Double-click a mid point** | Takes it out (right-click > **Remove Point** too) |
| Drag the **line itself** or its centre | Moves the whole line, its shape with it |
| **⇧-drag** a handle | Keeps the drag level or upright on screen |
| ⌘Z | Undoes the last of any of these |

With **Snap** on, a dragged handle and a dragged target land on the grid.
A line is drawn in the colour set in Edit Target, with a small hollow
**diamond** on the curve at its centre (where every light goes at spread 0)
— no ring or crosshair; when a handle sits on the centre the diamond steps
aside, and a handle always grabs before the centre. Selected, the line
glows along its length; locked (its own lock, from its right-click menu,
or its layer's) it gets a red dashed outline along the curve and its
handles don't drag -- unlock it to shape it. A target is shown, hidden and
locked with its layer like everything else, and a new one never lands on
a locked layer (see [Locks](lighting-studio.md#locks)).

From above, a handle keeps its height above whatever is under it; the
**Front** and **Side** views drag it up and down — so between the views a
line can curve in any direction. Double-click the centre diamond (or
right-click > **Edit Target…**) for the target's dialog. The same
right-click has **Used By ▸**: the Aim palettes pointing at it, each opened
in the Look Editor when picked.

**Which light goes where:** by where the lights hang, measured along the
line — the stage-left head takes the stage-left end — so a full spread never
crosses beams by accident. The 2D plot's aim traces and the Rig Overview's
beams each go to their own point.

**A light with several arms** (a two-arm beam bar: each arm on its own pan
and tilt) is that many lights on the line: each arm takes its own place,
its own number in the order and its own group. Eight two-arm beams on a
line are sixteen points; with **Pairs**, a bar's two arms are a pair, so
**Each Group Flips** crosses each bar's arms and **Groups Swap Sides**
moves the bars, each keeping its arms in order. A bar of pixels on one
moving yoke is still one light.

The target's own point — what a follow spot, an effect pointed at the
target, or an older qlcconsole build sees — is the line's **centre**.

**A light standing on the deck** can't tilt below its own level. When its
point on the line is lower than it and out of its reach (a riser line, from
a beam on the floor beside the riser), it aims at the people standing on the
line instead — the aim's subject height above the point — rather than
sitting level and shining out over the house.

**People on a line:** give a line **People on it** in its dialog and it is
a performer line — that many people spread evenly along it, standing on
whatever is under them, drawn on the plot and lit in the rig view (see
[People on the stage](lighting-studio.md#people-on-the-stage)).

### Spread

An Aim look on a line has a **Spread** slider in the
[Look Editor](build.md#the-inline-look-editor), from **-5** to
**+5**, under the target picker:

- **+5** — evenly end to end (the default).
- **+2.5** — the same pattern squeezed into the middle half of the line.
- **0** — every light on the centre point.
- **below 0** — across the centre: each light the same distance on the
  *other* side, so the beams cross; fully crossed at **-5**.

The strip under it shows where each light lands, numbered from the light
nearest the line's start. Moving the slider moves the beams live, in the
Lighting Studio and the Rig Overview. The spread belongs to the look, not
the line: duplicate the look for a second spread on the same line. A cue
fading from one spread to another fades pan and tilt, so the beams travel
close to, but not exactly along, the line.

### Grouping

Under the Spread, **Group** picks lights that move together, in order along
the line — **Each Light**, **Pairs**, **Threes**, **Fours** or **Halves**
(with an odd count the middle light stays on the centre) — and **Cross**
says what crosses below 0:

- **Groups Swap Sides** — whole groups change sides of the centre, each
  keeping its order. Six lights in halves at -5: `4 5 6 | 1 2 3`. In pairs:
  `5 6 3 4 1 2` — each pair keeps its two points and moves as a block.
- **Each Group Flips (mirror)** — each group turns round where it is. Halves
  at -5: `3 2 1 | 6 5 4`; pairs: `2 1 4 3 6 5`.

With **Each Light**, both mean the whole line mirrored. **Share a point**
puts a group's lights on one point, the groups spread end to end (pairs at
+5: `1+2`, `3+4`, `5+6`).

**Order** chooses which light goes where: **Along the line, as they hang**
(the default — the head nearest the line's start takes the start) or **Look
order** (the look's groups in their head order, then its own fixtures).

### Reading the strip and the plan

The order strip (and the plan view, where there is one: a Show Tree
layer's Position rows, a Formation palette's preview) draw Grouping and
Cross, not only the numbers. Both are worked out by the same rule the rig
plays, so what they show is what the beams do.

- **Colours are groups.** With Pairs, Threes, Fours or Halves, lights that
  move together share a colour: the point on the line, the light's square
  and its beam. The colours run blue, orange, aqua, violet, red, green,
  magenta along the line, then round again; neighbouring groups never
  share one. On the strip a bracket under the line spans each group's
  points. With **Each Light** there are no groups, and the points stay
  amber.
- **Lines show what crosses.** The small squares along the top of the
  strip are the lights in the order they hang; a thin line runs from each
  down to its point. In the plan each beam runs from where the light hangs
  to its point. When nothing crosses, the lines fan out side by side.
  **Groups Swap Sides** draws whole bundles of lines crossing over the
  centre; **Each Group Flips** draws each group's lines crossing inside the
  group.
- **Cross needs Spread below 0.** At a Spread of 0 or more nothing crosses,
  whatever Cross says: the strip says *"Cross acts below Spread 0"*, and
  the plan's caption says the same.
- **The caption** under the plan says what you are looking at: *"Pairs: 4
  groups, a colour each. Groups swap sides: 24 beam crossings."* A crossing
  is a pair of lights that land the other way round to how they hang.
- **Names** show when the plan is big enough (open it in a window). Lights
  hung close together get their names on a second or third row, with a
  short line up to the light, so no two overlap; a name with no room left
  is in the tooltip instead.

### Steps as aim surfaces

A flight of **Steps** (Lighting Studio: Add > Add Steps, or a platform
whose Shape is Steps) is a real surface for aiming, tread by tread, not
one box:

- A target **bound to the steps** aims at the tread under the middle of
  the flight — and, like any bound target, follows the steps if they're
  moved, restacked or re-heightened.
- A target that stands somewhere on the steps — a Person, say — is aimed
  at its height **above the tread it's on**, not above the floor or the
  top of the flight. The same goes for a follow-spot subject walking up
  them.
- A beam that passes its aim point lands on the tread it actually hits.

## Blocking

Where the performers stand changes from number to number: one song puts
the front rank on the apron. **Blocking** keeps one target for them and
moves it per cue, so the same look ("Front Rank warm") lights them
wherever they are. Theatre calls the places *spike marks*.

A new show starts without it: tick **Blocking** in **View ▸ Workspace ▸
Custom…**. A show that already uses it opens with it on
([Features](getting-started.md#features)).

- **A blocking** is a named set of target places. **Default** is where the
  targets stand when nothing says otherwise. Another blocking ("Apron
  number") moves some targets; the rest stay where Default has them. A
  line's points and an area's or kit's size can change in a blocking too.
- **Each cue picks one** on its page in the Show Tree
  ([Blocking](show-tree.md#blocking)). It tracks: an unset cue keeps the
  one before.
- **Moving a target in a cue** is something you record
  ([below](#moving-a-target-in-a-cue)). Without that, a drag moves its home,
  whichever cue is open.
- **Which places the plot shows.** The Lighting Studio toolbar's **Blocking
  ▾** button says: those of the cue in edit, Default, or a set. A dashed ring
  marked *(home)* and a line show where each moved target's home is. Pick a set
  there to drag targets in that set: a blue bar over the plot reads **Moving
  targets in: Apron number** and how many cues use it. It ends with **Done**,
  another cue, another tab or Operate.
- **Storing a formation.** **Save Positions as Blocking…** (in the
  Blocking menu, on the plot's right-click on empty space, and on the cue
  page) keeps where the targets stand now as a new blocking and switches
  the plot to it, so the next drags change only it.
- **What follows it.** Everything that reads where a target is: the Aim
  looks on stage, area cover, line spreads, the follow spot, the plan
  views, the rig view, Blind and Focus. Live output uses the cue that went;
  Blind, the preview and the Studio use the cue in edit.
- **The follow-spot stick** moves the subject in the blocking of the cue
  that is playing (in Default, the target itself), and the subject goes
  back there when the cue ends. In Design, with an Aim look open in Build, the
  stick moves the target's home, or records the move while **Record Moves in
  Cue** is on. A wand a person holds goes with them.
- **Venues.** A blocking stores *how far* each target moves from its
  Default place, not a stage position. A venue that moves a Default mark
  moves the blocked one with it.
- **Show Review** says when a blocking puts a target where a light aimed
  at it can't reach (**BLK-01**), or aims a look at one that is off stage
  in it (**BLK-02**, [Off the stage](#off-the-stage-the-announcer-who-leaves)).

Not yet: an area's size in a blocking is set by file or test only (no
editor yet). The target's own dialog always sets its home.

### Moving a target in a cue

Where a target stands without any cue's say is its **home**. Dragging it on
the plot moves its home, and every cue that doesn't move it follows.

To move it in a cue:

1. Pick the cue in the Show Tree.
2. In the Lighting Studio, turn on **Record Moves in Cue** (on the toolbar;
   also **Record Its Move in …** on the target's right-click). An orange bar
   names the cue and what will change: *RECORDING MOVES IN 1.1.2 Solo Start:
   changes 16 cues, 1.1.2 to 6.0.1*.
3. Drag the target to where it goes. That cue and the ones after it change,
   until one that moves the target again. Cues before it never do. Move, copy
   or delete such a cue later, and only the target it moves goes with it.
4. Click **Done**. Picking another cue, another tab, or going to Operate turns
   it off too.

Undo takes a move back, on the plot or in the Show Tree.

Without the plot: type `target Announcer to DSC` on the Show Tree's command
line, or pick the move's row there and drag the end of its track ([Target
moves](show-tree.md#target-moves)). Both say what they change, so neither needs
the switch.

**If the open cue already moves the target** and you aren't recording, a drag
changes nothing: the target goes back and a menu asks whether you meant **Move
Its Home Here** or **Record the Move in** that cue. Moving a home leaves the
places recorded in cues where they are.

The Show Tree lists each move under its cue, where you can send the target home
or delete the move ([Target moves](show-tree.md#target-moves)).

A locked plot still records moves: the lock holds the homes.

### Placing a target in a blocking

Right-click a target on the plot (or its row in the list):

- With a cue open: **Record Its Move in** the cue, and **Not on Stage in** the
  cue (or **Back on Stage in** it). They change that cue and the ones after it.
- With no cue open, the menu's first line says which blocking the plot is in
  (**Blocking: Default**, or the set). In **Default**: **Move in Blocking ▸**
  lists the sets and **New Blocking…**; picking one switches the plot to it and
  selects the target, so the next drag places it there. **Not on Stage in ▸**
  takes it off the stage for one set without leaving Default. In a set: **Not
  on Stage in** and the set's name, or **Back on Stage** when it is off.

### Off the stage: the announcer who leaves

A target stays on stage in every cue unless a blocking says otherwise. A
**Person** is the persisting kind: the witch stands where Default puts her
in every cue, and in a cue she can stand somewhere else ([Moving a target in
a cue](#moving-a-target-in-a-cue)). To take someone away for a number, put
them **Not on Stage** in the blocking the number uses: the announcer who
opens the show is on stage in Default and in the cue that opens it, and in
the blocking for cue 1.1.2 he is **Not on Stage**. Choose the cue 1.1.2 in
the Show Tree and the Lighting Studio shows the stage that cue's blocking
says: the witch at her solo mark, the announcer gone.

Off stage means, in that blocking and the cues that track it:

- the target is not drawn in the plot, the rig view or the plan views;
- it is still listed in the Layers list, greyed and in italics, so it can be
  brought back (right-click ▸ **Back on Stage**);
- the Library's Targets list and an effect's *Starts from* do not offer it
  to aim at;
- a follow spot does not move it;
- a prop held by someone who is off stage goes with them.

**Default is always on stage.** Each choice is one undo step. The files
keep it as a `Hold="off"` on that blocking's entry for the target; a build
before this one shows the target on stage everywhere.

Show Review's **BLK-02** warns when a look in a cue still aims at a target
that is off stage in that cue's blocking ("aims at the Announcer, who is
off stage in Witch solo"): the lights keep their stored pan and tilt, so
the beam lands on an empty mark. Aim them somewhere else in that cue, or
bring the target back.

### Props someone holds

A **Staff** or a **Candle** target can be in a performer's hand. Who has
it is part of the blocking, so it is cued the way the places are: the cue
whose blocking first puts the staff in Ann's hand is when she gets it; a
later cue whose blocking says otherwise is when it is taken away. Nobody
has to be shown picking it up.

In each blocking a hand prop is one of:

- **its own place**: where it was put down (in Default, where it stands
  today);
- **held by** a person: in their right hand, at hand height, a little in
  front of them. It goes where they go, in that blocking and every view
  (plot, front, side, Rig View);
- **not on stage**: not drawn at all.

A blocking that says nothing about a prop does what Default says.

- **Hand it over.** Right-click the prop on the plot ▸ **Held By** ▸ a
  person, **Its Own Place** or **Not on Stage**. It changes the blocking
  the plot shows (the toolbar's **Blocking ▾**), as a drag does. Select
  several props first to change them all. Or drag the prop onto a person
  to put it in their hand, or anywhere else to put it down there.
- **One each.** Select the people, right-click one of them ▸ **Give Each
  a Prop** ▸ **Staff** or **Candle**: each gets a new one in their hand,
  in one step (one Undo). Done in a blocking set, the new props are not
  on stage in Default, so only the cues using that set have them.
- **Make a target a prop.** Edit Target ▸ **Subject**: Staff or Candle.
  A staff's **Height** is its length.
- **Light ignores them.** An Aim at a person covers the same heads
  whether or not they hold anything; a held prop is drawn only.

A wand (a pixel fixture laid along a staff) is held the same way, from its
own **Held by** field.

### Candles

Hand-held flameless candles that answer an infrared remote are lit by the
show: an IR blaster on the network sends the remote's buttons. Patch one
**Generic ▸ IR Candle Remote** fixture for the whole room (every candle
hears the same remote): channel 1 **Select** (1 On, 2 Off, 3 Candle
flicker, 4 Light steady, 5 Dim, 6 Brighten; 0 nothing) and channel 2
**Window** (how long the blaster keeps resending the button, in tenths of
a second; 255 constantly). A change of either sends the button again.

Five people with lit candles from cue 12 to cue 15:

1. **They have them on cue:** cue 12's blocking gives each a candle (Give
   Each a Prop ▸ Candle in that blocking), and cue 16's blocking does not.
2. **The candles come on:** a look in cue 12 sets the remote's Select to
   On (1) and Window long enough for the cast to catch the beam (30 = 3 s,
   or 255).

Select never fades, whatever the cue's fade: a fade would pass through the
other buttons on the way. With more than one remote in the show,
right-click a candle ▸ **Lit By**.

**On, Off, Candle and Light are states; Dim and Brighten are presses.**
Sending On again changes nothing, so a state tracks like any value. Each
Dim or Brighten the blaster sends takes every candle in the room one more
step, so a press does **not** track: the cue that sets it sends it, and the
cues after it send nothing there (Select 0) until a cue sets Select again.
That also means a later cue that only changes Window can't restart it.
What still sends it again is playing that cue again: **Back** to it, a jump
to it, or GO through it a second time. To dim the candles safely:

1. **Give the press a cue of its own:** a scene that sets Select to Dim (5)
   or Brighten (6), added to the cue as a layer (+ Scene).
2. **Keep Window short:** long enough to reach the cast, not much more
   (10 to 20 is 1 to 2 s). The blaster repeats the button for the whole
   window, and the candles may step more than once while it does.
3. **Let it go after its cue:** right-click the layer ▸ **Release After
   This Cue**, and don't GO on until the window has run (the next cue
   sends Select 0, which stops the blaster at once).
4. **Don't put it in a chase:** a chase presses it every time round.

Show Review's **CUE-17** warns about a press that tracks into the next cue
or sits in a chase. A busking hit can press Dim or Brighten too: it fires
once each time the button is pressed.

The plot shows **what was last sent**, not what a candle did: one in a
pocket, out of the beam, missed it. After On a candle is drawn lit at
full (they start full every time); Off dark; Candle a flickering flame;
Light a steady one; Dim one size smaller (the real candles step, and the
blaster repeats the button for the whole window, so the true level can't
be known); Brighten full again. Before anything is sent, a candle is
drawn unlit with a dashed outline. Hover a candle to read its state.

## The Aim Solver

For each fixture, the solver starts from a cached **Frame**: its rigged
world position (for each arm of a multi-arm fixture, the arm's own place), whether it's floor-mounted or hung (which flips which way
"home" tilt points), its pan-zero facing direction, calibration offsets, and
its physical pan/tilt range.

Given a target point, it computes the bearing and elevation to it, converts
that into a raw pan/tilt pair, and — because a yoke can usually reach the
same point two different ways (swing-and-tilt-forward, or the long way
round and tilt back through home) — picks whichever solution actually stays
in range, preferring the one that doesn't need to swing all the way around.
It reports **margin**: how much spare travel is left before the nearest
limit. Negative margin means the fixture physically can't get there at all.

The calibration offsets go into the DMX, after the geometry; every view
takes them out again when it turns DMX back into a direction, so a beam is
drawn on the target it is aimed at whatever the offsets are. See
[Calibration offsets](lighting-studio.md#calibration-offsets), and
[Quick focus](lighting-studio.md#quick-focus) for setting them.

**Arms aim from where they are.** A fixture whose heads each have their
own pan or tilt (a two-arm beam) is aimed an arm at a time, each from its
own place on the body. Definitions say only how wide the body is and how
many heads it has (Layout 2 × 1 on a 20 in bar), so each arm sits in the
middle of its share of the width, along the body as it is turned on the
plot — where the Lighting Studio draws it, 10 in apart on that bar. At a
point the arms converge, each at its own angle: a few degrees apart at
10 ft. Heads that share one pan and tilt (a pixel bar on a yoke) are
aimed as one fixture, as before.

Reachability is a question of pan/tilt range against the fixture's own
calibrated limits. Whether anything *stands in the way* is a separate
question — see [Line of sight](#line-of-sight).

### The pan turn and its seam

A head with more than a full turn of pan (540°, 630°) reaches most places
two ways: at one pan, or a whole turn further along the channel. Whichever
it uses, somewhere round the head there is a **seam**: the one bearing where
its answer jumps a whole turn. A beam moved across the seam — a follow spot
walked through it, a fade between two looks either side of it — swings
round the other way, the full length of the channel.

Which way it answers is the head's **pan turn**, kept with the head in the
show (and by venue). Turn 0, the default and every older show, works half
a turn either side of its pan zero, with the seam straight behind it. That
is right for a head over the stage, and for one facing the stage. A head
out front whose pan zero faces away from the stage has the seam in the
middle of the stage: "it ran up against the start and end of the channel
and had to rotate."

Fixture Properties shows it on its **Aim & Beam** tab, **Pan works
around**: the bearing with the most room either way and the turn, then, in
short, how clear of the stage the seam is (*seam 40° clear of the stage*,
in amber when it is on or near the stage); point at it for the whole of
it, where the seam is and what Centre on Stage would set. Three buttons change it, live like every row
(OK keeps it as one undo step, Cancel puts it back). When the head is live
(in Operate, or a running look sets it) each asks first: its beam moves
now, a whole turn round to the same place.


- **Centre on Stage** — the turn that keeps the seam off the stage with
  the most room. A head over the stage, or one the stage already clears by
  10° at turn 0, keeps turn 0: its pan zero still decides.
- **Earlier Turn** / **Later Turn** — a turn lower or higher on the pan
  channel, moving the seam round. A 540° head has three: turn −1, 0 and 1.

The stage is the stage pieces (the deck and what is butted on in front of
it) when there are any, else the stage grid. The stage close under a hung
head (within 20° of straight down) is left out: someone walking under a
head swings its pan right round whatever the turn. So a follow spot on a
front truss just inside the grid still counts as out front, and a head
whose seam is within 10° of the stage's edge counts as on it. The turn never changes on its
own: not when a calibration is nudged, the head moves a little, the grid
is resized or Settings ▸ Appearance ▸ Units changes. The app looks at it only at clear
moments in Design — a head placed or dragged on the plot, a position typed
in Fixture Properties, a fixture patched for the first time out of the
inventory — and changes it then only when the stage now crosses the seam,
saying so on the plot's notice line (Undo puts it back). Never in Operate
(a slip of the mouse on a live head moves nothing round), never on a
re-patch of a placed head (the turn you chose stands), and never when an
Undo, a Cancel or the Patch Planner puts the rig back. A venue keeps a
head's turn only when you changed the turn while that venue was applied;
otherwise the show's own turn stands there too. Switching to a venue that
turns a head says so on the notice line, and in Operate it never swings a
head round: the venue's turn waits until the show is in Design, and the
notice line says so then and when it goes on. Leaving a venue in Operate
works the same way: the live head keeps the venue's turn until Design,
but saving writes the show's own turn. A head you turn by hand in Operate
(Fixture Properties, after its question) keeps your turn: nothing waiting
replaces it in Design.
For several heads at once, the plot's right-click **Facing (pan zero) ▸
Centre Their Pans on Stage**, or Fixture Properties for the selection, does
them all in one step. The **Earlier Turn** and **Later Turn** buttons say,
when you point at them, where each would put the seam.

[Show Review](show-review.md) checks it (MOV-14): a head whose stage is on
the seam of its turn, or within 10° of it, is named, and its fix, **Centre
the Pan on Stage…**, says what changes before it does — and warns when the
head is live (in Operate, or a running look sets it): its beam moves now.
Several of these findings selected are fixed together, one undo step.
When no turn clears the stage — a head right at the front edge, facing the
audience — the finding says the best turn helps but cannot clear it, and
the real fix: point the head's Facing toward the stage (Fixture
Properties ▸ Facing), then Centre the Pan on Stage. A 360° head has one
turn and nothing to choose.

## Reachability

An Aim look's Targets panel in the Build tab flags, in red, exactly
which fixtures can't reach their assigned target — worse than the ordinary
amber "nothing covers this channel" warning, because the fixture isn't
idle, it's stuck at its limit pointing somewhere else.

In the Lighting Studio itself, two overlays answer the same question spatially
(Show menu, or a fixture/structure's own context menu):

- **Light footprint** — everywhere a selected head's full pan/tilt sweep
  *can* reach, shaded and named; layered on top, a hatched pattern shows
  where it's *currently* pointed. If a head can reach nothing at all from
  where it's rigged, a plain-language note explains why (e.g. standing
  upright with a tilt range that never dips below level) instead of just
  drawing nothing.
- **"Where selected heads CANNOT reach"** — the inverse: deck area none of
  the selected heads can aim at, at a configurable subject height.

## Line of sight

A head can be well within its pan and tilt range and still not light its
target, because something solid is between them: a closed main drape, a
wall, a riser, a tower. qlcconsole checks the straight line from each
head's beam to the point it's aimed at against the stage's solid features:

- **Drapes and travelers as they hang now** — closed, the whole curtain
  blocks; open, only the gathered halves do and the gap is clear; flown,
  nothing. A curtain **driven by a curtain fixture** (see
  [Curtains that move](lighting-studio.md#curtains-that-move)) blocks where
  that fixture has it at this moment: part open, the gap is as wide as it
  has opened, and a beam is cut off or let through as it moves. Legs,
  borders and the cyc block too. A **scrim** never does.
- **Walls, the back wall and the proscenium** (its piers and header — the
  opening is clear).
- **Platforms, risers and steps** — their sides, and their deck unless it's
  clear or open.
- **Towers**, and **trusses, pipes and stands** at least 8 in thick (a beam
  lights round a thin pipe; a stand pole never counts at that size).

On a **line target** each head is checked to its **own point on the
line** — the one it is aimed at — not the line's centre: with the lights
spread end to end, the head whose end is behind a leg is blocked and the
others are not, and crossing them changes which beams pass what.

A head's **own mount never blocks it** — the truss it hangs on (and the bar
that carries that), its pipe, its tower, the hanger's structure, the deck or
riser it's fixed to. Which kinds count is the stage's choice: Lighting
Studio → **Show → Line of sight** → *What blocks a beam*, saved with the
show (see [Line of sight in the studio](lighting-studio.md#line-of-sight)).

What it changes — only where you turn it on:

- **Follow spot: Fade When Blocked.** On the Followspot effect, set **Fade
  When Blocked** to a time in milliseconds (0, the default, is off). While
  the subject is behind something, the head fades out over that time; once
  the way is clear it comes back, and then hands the dimmer back to the
  look. Only the dimmer, only while it's fading — the same rule as **Fade
  Near Limit**, which dims a head as the subject nears the edge of its pan
  and tilt (the two combine: the darker wins).
- **Aim looks: "Dim lights that can't see the target".** A checkbox on an
  Aim look (the look editor's Aim page, or the palette dialog). On, a head
  the look points at a target it can't see fades its dimmer out (0.4 s) for
  as long as it's blocked, and back to the look's level when clear — a
  drape closing, a target walking behind a wall. Off by default: an
  existing show never changes. It takes down the look's own dimmer (a head
  with no dimmer: its colour), so a dimmer another scene adds on top still
  shows.
- **Warnings and traces** (always, since they change nothing): the Aim
  look's Targets panel names what's in the way — *"can't reach: Vocalist
  (blocked by Main drape)"* — and the Lighting Studio plot draws a blocked
  head's aim line red and dashed as far as the blocker, a cross where it
  stops, and a faint dotted line on to the target, with the blocker named in
  its tooltip.

Effect scripts get the same answer for every aimed head
(`fixture.sceneTarget.blocked`, `blockedBy`, `clearance`, …), so any aim
effect can use it — see the EffectScript API.

## Follow-spot behavior

Follow-spot is an **Effect**-type palette (`followspot.js`) rather than a
special mode. Two things change when a scene combines a follow-spot effect
with an Aim look:

- The Aim look's point is no longer the target's stored Z, but subject
  height (chest height by default) above whatever's actually under the
  target right now — so it tracks a person walking across a riser, not just
  across the flat floor.
- **The beam's size moves the aim.** On a Person, each head aims at the
  chest while its beam is narrow; as its zoom opens (or its iris closes
  less), it aims lower, so the top of the spot stays just over the head —
  covering more of them without washing the wall behind — down to the waist
  at most. Each head works from its own throw and its own beam, read live
  from its zoom and iris channels, so a near head and a far one land the
  same way. The Lighting Studio and the Rig Overview draw the same thing.
  With a size on the subject (a **Framing**, or a **Width on Subject**,
  below), the top stays just over the head at any size: a tight
  head-and-shoulders beam rises above the chest to keep the head in. It
  aims that way from the look's own settings, in Edit and preview as in a
  run.
- Movement stays **target-converged**: the effect moves the shared aim
  point, and the scene's Aim look re-aims every head at it — which is what
  keeps multiple heads genuinely converged on the same spot, rather than
  each flying its own per-fixture angle steps (which diverge from different
  rig positions). Per-fixture "free-fly" from a joystick is only used when
  no Aim look is present at all.
- **A walk never swings a head round** once its pan turn has the seam off
  the stage ([The pan turn and its seam](#the-pan-turn-and-its-seam)). A
  follow spot out front whose pan zero faces away from the stage: Show
  Review flags it, and Centre the Pan on Stage fixes it in one click.

### Moving a follow spot

A follow spot doesn't move by itself. It follows its subject -- the
target its look's **Aim** points at -- and a target stays where it is put
until something moves it. That something is the **stick**: the left stick
of the game controller patched as an input in **Connections** (a
DualShock 4, a DualSense, an Xbox pad -- its controller profile says which
axes are pan and tilt). Nothing else to set up: the stick is found when
the show opens and again whenever a controller comes, goes or is patched,
on whatever tab you are. Push the stick and the subject walks across the
floor; every head on it re-aims, so they stay together on the one spot.
Let go and it holds.

- **In a running cue.** Select the cue in the Show Tree, or fire it (GO,
  the Run tab, the pad, Operate), and the stick moves its follow spot,
  whatever is open in the Workbench. Only a follow spot open in the
  Workbench itself takes the stick from the cue's: that is programming
  it, and Save Positions keeps where you put it. With no follow spot
  playing, the stick drags the Aim target of the Workbench's scene, as
  before.
- **The subject keeps its height.** A person standing on a riser stays on
  it while you walk them across the floor.
- **Flying a spot never changes the show.** Where you drive the subject is
  yours for that moment; the show keeps every place you gave it, in this
  cue and in every other, whether you save during it, after it or not at all.
- **Across cues nothing jumps.** A layer that tracks into the next cue
  (the same subject followed there) carries on from where the stick left
  it. With **Persist across restarts** ticked on the follow-spot look, the
  subject stays where you drove it after the cue ends too, and the next
  cue that follows it starts from there -- the line then says *·
  persists*. Otherwise, when the follow spot is released, the subject
  glides back to where the show has it over the cue's fade (half a second
  at the least), never in one step.
- **A cue that moves the subject has the say.** If the next cue has a move
  recorded for it, the lights go there over that cue's fade, whatever you
  or **Persist** left it at, and also when you go back to that cue later.
  Going to Operate, or back to Design, also starts everyone where the show
  has them.
- **Push the stick to take over.** While the lights are still on their way
  to where the cue puts the subject, a push takes the spot from where it is
  at that moment, and the rest of the cue's move is dropped. If you were
  already holding the stick over when the cue started, the cue's move goes
  on; let go and push again, or push another way, to take it. You have it
  until a cue moves the subject again or the follow spot ends.
- **A follow spot that comes on in a cue that doesn't move its subject**
  starts where a follow spot last had that subject, in this run. It never
  starts where the lights were left on someone else. With no follow spot on
  them yet, it starts where the show has them. To start there every time,
  set the look's **Follow Mode** to **Snap to Target**.
- **A light that is dark comes up on the subject.** It is already pointing
  there as it comes up. A light that is lit moves there from where it is,
  over the cue's fade.
- **No controller patched**, it holds the subject where it stands, and
  says so.
- **With no Aim look** it flies each head's angle from the stick itself
  (free-fly); good for one head, not for several. The speed is the same
  Top Speed, turned into a pan and tilt rate over each head's throw to the
  middle of the stage, the same both ways.

### Floor lights under the subject

A follow spot can bring up the lights **in the floor** as the subject
walks over them: the LED bars in the steps, an uplight on the deck. Put
those lights in the follow spot's look (beside the movers) and, on the
Followspot effect, set **Floor Lights**:

- **Within Radius** -- every floor light near the subject comes up, full
  within the **Floor Radius** (18 in by default) and fading out by twice
  it. A step bar is followed **cell by cell**: the part of the bar the
  subject stands by lights, the rest of it stays down.
- **Off** (the default, and every older show) -- the follow spot leaves
  them to the scene, as it always did.

**Floor Fade** is how long a floor light takes to come up or go down (300
ms by default; 0 is at once). It scales what the scene gives the light, so
its colour and level stay the look's: a light right under the subject is
handed straight back to the scene.

**Leaves a Trail** is what those lights do once the subject has walked on:

- **Off** (the default) -- they go down over Floor Fade.
- **Fades** -- they go out behind the subject over the **Trail Time** (4
  seconds by default).
- **Stays** -- they stay up until the cue ends, so a dancer paints the steps
  as they cross them. The next time the cue plays, the floor starts clean.

The colour is the layer's own, the same as without a trail. A light the
subject only passed near stays as far up as they brought it. Change **Stays**
to **Off** while the cue plays and the floor clears over Floor Fade.

A floor light is a light that **cannot point** (no pan or tilt) rigged in
or on what people walk on: on a riser or a step (its face, its top, inside
a clear-topped step), standing on a deck, or placed on the floor (no more
than 1' 8" up). A light on a truss, a pipe, a tower or a hanger never is.
A **mover on the floor** is not a floor light either: it points, so the
Aim look aims it up at the subject like any other head.

Other lights can follow the subject too: a **Catch** effect with **Catches:
A Person** on any layer brings up the pars whose light they walk through
([Catch](effects.md#catch)).

### Where the operator stands

A spot operator is not always out front: a side tower, a balcony rail, a
bridge upstage. Tell qlcconsole where they stand and the stick turns with
them: pushed up, the subject goes the way they face -- away from them --
and right is their right. Nobody turns the picture round in their head.

- **Set it** on the Followspot effect (Build's Workbench, or the cue's
  layer in the Show Tree), on the **Operator** row: **Front of house** (the
  default), **SL tower**, **SR tower**, **Upstage** or **Back of house**.
  Each one sets where they stand, which way they face and a usual eye
  height. Change **facing** in 15° steps for an operator who stands at an
  angle (0° looks upstage, 90° toward stage left), and **eye** for their
  height above the stage floor, in the unit **Settings ▸ Appearance ▸ Units** picks. The
  row says whose it is: *For DUALSHOCK 4 in Main Hall*.
- **From the pad**: hold the **left stick click (LS, L3)** and push either
  stick toward centre stage as you stand, then let go of the click. The
  facing is set from the push, to the nearest 15° (*Facing 285°*). The
  subject holds still while you do it. The footer says *setting the facing*
  while you hold the click, and what it set when you let go. Pushed the
  way they already face, it says *Facing 270°, as it was*; pushed less
  than half way, *Facing unchanged*. On a narrow window the footer
  shortens the Follow chip to keep that message (*◎ Follow · Facing
  300°*); hover over it for the whole line. **View + LS** is still Centre Sticks.
- **Kept per controller and per venue**, with the show: a DualSense in the
  SL tower and a DUALSHOCK 4 out front each keep their own, and each venue
  its own (one set for the venue with no controller named is used for any
  controller). A venue renamed keeps its. Shows from before load as front of
  house. A pad that is asleep or unplugged keeps its own: the row says
  *DualSense (not connected)*.
- **Only the subject is turned.** With no Aim look (free-fly) the stick
  flies the head's own pan and tilt, from wherever you stand, as before.
- **Front of house** has the stick pushed up going upstage and right going
  stage left (the operator's right as they look at the stage).

Where you see it:

- **The footer** adds where they stand when it isn't front of house:
  *◎ Follow: AT-Spots ← ES-Witch · DUALSHOCK 4 · from SL tower · stick*.
- **The Lighting Studio plot** marks the operator with an arrow the way they
  face, labelled *spot op · SL tower*, just off the edge of the stage
  (front of house and back of house are further out than it draws them).
- **The Rig Overview's View** list, once the show has a follow spot, has **Operator**, the rig from the
  operator's side, looking the way they face and down from their eye height
  to centre stage, and **Operator plan**, the plan turned so they are at the
  bottom edge: the stick pushed up goes up the screen. The plan turns in
  quarter turns, so a facing between them shows the nearest one. Both views
  draw the operator where they stand (*spot op · SL tower*) and say whose
  view it is across the top: *Operator: SL tower, facing 270° · DualSense in
  Main Hall*. With none set, the caption says so and where to set one. Back
  to any other view puts back the angle you had.

### How fast, and how fine

A follow spot moves at the speed its look sets, measured on the stage, in
the unit **Settings ▸ Appearance ▸ Units** picks. Open the Followspot effect (Build's
Workbench, or the cue's layer in the Show Tree):

- **Top Speed** -- how fast the subject moves with the left stick pushed
  all the way: a brisk walk by default (6 ft/s, shown in your Settings ▸ Appearance ▸ Units). Raise it for a
  dancer who runs, lower it for a lecture. It takes a speed typed in any
  unit (6 ft/s, 1.8 m/s).
- **Fine Stick** -- the right stick moves the subject too, at this share of
  Top Speed at full throw (20% by default): the left stick for getting
  there, the right for the last few inches. The two add.
- **Response Curve** -- how much of the stick's travel is fine. At 0 the
  speed follows the stick evenly; higher, a small push creeps and only a
  full push reaches Top Speed (40% by default).
- **D-pad Up and Down** step the speed while the follow spot plays: ×0.25,
  ×0.5, ×1, ×1.5, ×2 of Top Speed. The footer says it -- *◎ Follow: … ·
  stick · Speed ×1.5* -- while it is not ×1, and for a moment after it
  goes back. It is for the run, not saved with the show.

### How big: framing and the iris

A spot operator opens and closes the beam while following: tight for a
ballad, wider when the dancer moves. On the Followspot effect:

- **Framing** -- how much of the person the beam takes, sized from the
  followed Person's **Height** (the target's, in the target editor):
  **Head & Shoulders**, **Waist Up** or **Full Body**. Each head works out
  its own zoom from its own throw and lens, so a near head and a far one
  make the same picture; and each is aimed so the top of its beam sits
  just over the head -- the wall behind stays dark. A head that comes in
  steeply needs less beam for the same height on the person, and never
  less than the shoulders. A lens that cannot get that tight (or that
  wide) does what it can, and its aim follows the beam it really has.
  Framing needs the scene's **Aim** look on the person: with none (free
  fly) there is no throw to size on, and only the Beam Angle counts.
- **Framing Size** -- the Framing a little looser or tighter: 100% as it
  is, 110% a tenth wider.
- **Custom** -- the **Width on Subject**: the beam this wide on the
  subject, whatever the throw.
- **Beam Angle** -- with no size on the subject, the angle every head zooms
  to (0: the scene's own zoom).

A row the Framing decides is greyed, and says why when you point at it:
*Set by Framing: Waist Up*.

**D-pad Right and Left** open and close the beam while the follow spot
plays, a step at a time: the **Framing Size** ten points a step, the
**Width on Subject** about an eighth (to a whole inch or centimetre), or
the **Beam Angle** a degree or more. Never past what the lenses can do:
when every head is at its widest (or narrowest) the footer says so --
*◎ Follow: … · stick · Width 9' (widest)* -- and the pad goes no further
that way. The footer says the size in the unit **Settings ▸ Appearance ▸ Units** picks
(*Waist Up 110%*, *Width 4' 6"*, *Beam 13°*). It is for the run.
**Save Positions** (enabled by the pad's change alone) keeps it in the look
it was made on -- the Workbench's, or a running cue's -- as one undo step:
the Framing stays and its size becomes the Framing Size; the footer says
*Saved: Waist Up at 110%*.

The beam starts and stops smoothly: it eases up to speed and eases to a
stop (a fifth of a second either way, no overshoot), and moves every DMX
frame by the time that frame took, so it neither steps nor stutters when
the computer is busy. Left and right, up and down, the same push is the
same speed.

A head with 8-bit pan and tilt can only move in its own DMX steps -- on a
540° head about 2° a step, a hand's width or more on the floor at a
follow-spot's throw -- so it moves in small jumps however smooth the
stick. Patch a mover in its 16-bit mode (pan and tilt fine channels) for
a follow spot that glides. A stick that drifts off the middle when let go
makes one direction faster than the other at a light push: centre it
(**Centre Sticks** on the controller).

Where you can see it:

- **The footer**, on every tab (Show Tree, Run, Operate): **◎ Follow:
  AT-Spots ← ES-Witch · DUALSHOCK 4 · stick moving** while one is on --
  which lights follow whom, with which controller (and *· from SL tower*
  when the operator isn't front of house), green while the stick
  moves them, amber (*· DUALSHOCK 4 · stick*) while it holds, red (*· no
  stick*) with no controller patched as an input. Gone when no follow
  spot plays. Hover it for the whole sentence.

- **The Followspot effect's editor**: a light and a line --
  *Following ES-Witch · moving · DUALSHOCK 4* (green), *· holding*
  (amber), or *which doesn't move -- patch a controller as an input* (red);
  *Not playing* when it isn't on.
- **The rig view**: the subject ringed, with a line from each head to it,
  in the same colours.
- **The Show Tree**: **follow spot** under Flags on the cue and its layer, lit
  green while it follows.

Person Height, Width on Subject and the footer's size show in the unit **Settings ▸ Appearance ▸ Units**
picks (5' 7" in feet), and take a length typed in any unit: 5' 6", 5.5 ft,
66 in, `1.676 m`. So do the target editor's heights.

The follow spot's stick is also the stick [Quick focus](lighting-studio.md#quick-focus)
uses: while Quick focus is on it nudges calibration offsets instead, with the
same deadzone and sensitivity (the right stick and the D-pad are then Quick
focus's too).

A beam does **not** stop at the point it's aimed at — it passes through and
lands on whatever real surface is actually behind it (the floor, or a
platform), fading out on its own if it hits nothing within range. Light
doesn't stop just because that's where you pointed it.

The words this guide uses are in the [Glossary](glossary.md).
