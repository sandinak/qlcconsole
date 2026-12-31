# Glossary

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

The words this help uses, each in a line, with where to read more. The
course has its own glossary for its stage and its lessons; this one is the
app's.

## The stage

| Word | Means |
|---|---|
| **Upstage / downstage (US / DS)** | Toward the back / the front of the stage. |
| **Stage left / stage right (SL / SR)** | The performers' left / right as they face the audience. |
| **Centre line, DSC / CL** | The line down the middle of the stage; downstage centre is where it meets the front. [Stage marks](lighting-studio.md#stage-marks-centre-line-curtain-line-number-line) |
| **Curtain line** | Where the main curtain hangs, across the stage (also the setting line; the plaster line is the proscenium's). On the plot it is in **Show ▸ Stage Lines**. |
| **Number line** | A line across the front of the stage numbered out from the centre, in the units set in **Settings ▸ Appearance ▸ Units**, for spiking and focusing. The plot's own is in **Show ▸ Stage Lines**; a real one laid on the floor is **Add ▸ Add Scenery ▸ Number Line…**. |
| **Apron** | The stage downstage of the curtain line. On the main deck's plot layer, with its depth and front curve. |
| **Stage pieces** | The centre line and DSC mark, curtain line, number line and apron: each shown, locked and moved on its own. |
| **Cyc (cyclorama)** | The large cloth across the back of the stage, lit to fill the background with colour. |
| **Truss / tower / boom / pipe** | What lights hang on: a metal frame, a standing frame, an upright pipe on a base, a plain bar. [Stage structures](lighting-studio.md#stage-structures) |
| **House / front of house (FOH)** | Where the audience sits / lights out there, pointing at the stage. |
| **House lights / work lights** | The lights over the audience / plain bright light for working on stage. Neither is a show light. [Output rules](fixture-manager.md#output-rules) |
| **Practical** | A light that is part of the set and seen as a light: a lamp on a table, a lantern. |

## Lights and the rig

| Word | Means |
|---|---|
| **Fixture** | One light (or other device) in the show. |
| **Head** | One lit part of a fixture: a pixel bar has many, a moving light one. |
| **Fixture definition** | The file that says what each channel of a fixture does. **Included**: shipped with the app; **Local**: your own (it replaces an included one of the same make and model). [Fixture definitions](fixture-manager.md#fixture-definitions) |
| **Mode** | One way a fixture can be set up: its channels in order, and so how many it takes. |
| **The show's own copy** | A definition or script saved inside a `.qlcc`, so the show opens on a computer without it. |
| **Show cache** | This computer's copy of every definition a show uses that the app doesn't ship. |
| **Inventory (staged fixture)** | A fixture in the show with no address yet: it can be placed, grouped and programmed, and sends nothing until patched. [Inventory](fixture-manager.md#inventory-design-the-rig-before-patching) |
| **Fixture group** | A named set of fixtures used together (*Towers*), laid out as a grid of heads for effects. [Creating a group](fixture-manager.md#creating-a-group) |
| **Sub-group** | Which group a block of heads pasted into another group came from, so it can be moved and rebuilt as one. |
| **Group set** | One name for several groups, in shows made before 0.7. Now a fixture group does that. [Older sets](show-tree.md#group-sets-from-older-shows) |
| **Mount / face / orientation** | What a fixture hangs or stands on; which side of it the fixture faces; upright or hung. [Mounting a fixture](lighting-studio.md#mounting-a-fixture) |
| **Hanger** | The clamp, arm and chain a fixture hangs from on a truss or tower. |
| **Bar** | A short truss hung on another truss. |
| **Sock / faces** | Fabric over a truss that the lights inside glow through / solid panels on a tower's sides. |
| **Placement: Inside** | A fixture centred inside its structure rather than on its face. |
| **Plane** | Which view the Lighting Studio shows: Top, Front, Side or Angled (a structure's editor also has Back). [The four planes](lighting-studio.md#the-four-planes) |
| **Plot layer** | Things on the plot you hide or lock together. **Layer lock** holds a whole layer (nothing on it can be selected); an object's own **Lock Position** leaves it selectable. [Plot layers](lighting-studio.md#plot-layers) |
| **Locked / Mounted** | Locked: it can't move. Mounted: it goes where the truss, tower, deck or fountain it is on goes, and is moved in that feature's editor. [Locks](lighting-studio.md#locks) |
| **Stage Group** | Things on the plot filed together in Plot layers, to select, move and lock as one. A cue can pick one: it lights the lights in it. A **fixture group** is lights only, from anywhere, for looks and effects. [Grouping stage features](lighting-studio.md#grouping-stage-features) |
| **Shift-drop** | Holding Shift as you drop a fixture over a structure, to hang or stand it there; a plain drop only moves it. |
| **Count badge** | The numbered circle a structure's fixtures collapse into when they would hide it on screen. |
| **Rig Overview** | The whole rig in 3D, lit by the show (**⇧⌘R**). |
| **Haze** | How visible beams are in the air; it doesn't change where light lands. |
| **Light footprint / coverage** | Everywhere a fixture's full pan and tilt can reach, as against where it points now. [Beams, footprint and coverage](lighting-studio.md#beams-footprint-and-coverage) |
| **Calibration offsets** | A head's pan and tilt offsets, so the real light lands where it is meant to. [Calibration offsets](lighting-studio.md#calibration-offsets) |
| **Output rules** | Per fixture: ignore Blackout, ignore the Grand Master, switch like a relay, on when not in use, Show only. [Output rules](fixture-manager.md#output-rules) |
| **Relay** | A switch for power: on or off, never dimmed. |
| **Show only** | A fixture (a laser, a fogger, flame) that fires only from the show in Operate, never while you build. |
| **Behaves as / hazard** | What a fixture is (a light, machinery…), and for a hazard whether it bursts or runs, and how it is armed. [Hazards and arming](fixture-manager.md#hazards-and-arming) |

## Aiming

| Word | Means |
|---|---|
| **Stage target** | A named place on stage (a soloist's mark, a drum kit) that moving lights aim at. Its **kind** (person, drum kit, area, line…) sets its aim height and how it is drawn. [Stage targets](stage-targets.md) |
| **Line target** | A target that is a line: each light aimed at it gets its own point along it. **Spread** says how they share it. [Line targets](stage-targets.md#line-targets) |
| **Bound target** | A target that moves with the structure it is bound to. |
| **Aim palette** | A palette that names a target instead of fixed values; each fixture is aimed at it by the Aim Solver. [The Aim Solver](stage-targets.md#the-aim-solver) |
| **Reachable / margin** | Whether a light can reach a target with its pan and tilt, and how much travel it has to spare. |
| **Line of sight** | Whether something solid (a drape, a wall, a riser) stands between a light and where it is aimed. |
| **Height (person)** | How tall a person target is; light is aimed at 80% of it. |
| **Follow-spot aim height** | Where a follow spot aims above the deck (a chest), not how tall anyone is. [Follow spots](stage-targets.md#follow-spot-behavior) |
| **Focus call** | A step of the focus: some lights and the point they focus to. [Venue focus](focus-calls.md) |
| **Quick Focus** | Setting each head's calibration in turn, aimed at its reference. [Quick focus](lighting-studio.md#quick-focus) |
| **Venue focus / correction** | Running the focus calls in a new room; how far each light is off there, kept with that venue. |

## Building looks

| Word | Means |
|---|---|
| **Look** | What the lights are doing; in a cue, what a layer does, one value per attribute (colour, intensity, position…). |
| **Palette** | A saved, named value (a colour, a level, a position, an effect) that you drop on a layer. Change it and every cue that uses it changes. [The Library](show-tree.md#the-library) |
| **Bundle** | A saved stack of palettes with no fixtures in it, to stamp onto any scene. |
| **Layer** | One part of a cue or scene doing one job: a group (or several) and its look. [Adding layers](show-tree.md#adding-layers) |
| **Child layer** | A layer on part of its parent (one member of a set, a group inside it): it sets only what it sets. |
| **Base look / nested look** | A look before any effect, painting fixtures directly / a colour or dimmer look under an effect, feeding it. [How a look stacks](effects.md#how-a-look-stacks) |
| **Effect** | A pattern that moves through the lights: a chase, a sparkle, a rainbow. [Effects](effects.md) |
| **Finish (a wave)** | On an early GO, the wave already traveling runs out to its last light while the next cue starts. [When the next cue comes early](effects.md#when-the-next-cue-comes-early) |
| **Speed master** | A tempo effects run on, so one tap moves them together. [Speed masters](effects.md#speed-masters) |
| **Workbench / editor pane** | The editor for a scene or a cue as layers / its right-hand part, where the selected row is edited. [The Workbench](build.md#the-workbench) |
| **Outline** | Build ▸ Scenes: the tree of scene folders, scenes, collections and chasers. [The outline](build.md#the-outline) |
| **Target (of a scene)** | The fixture or group a scene's looks apply to: a group follows its members, a fixture stays fixed. |
| **Snapshot** | A scene's live output baked into it as plain values. |
| **Programmer** | Values you hold by hand while building, over what plays. [The programmer strip](show-tree.md#the-programmer-strip) |
| **Blind / Park / Highlight** | Build on the screen without the stage seeing it / hold a fixture where it is through every cue / light the selection to find it. [Blind, Park, Highlight, Flash](other-improvements.md#blind--park--highlight--flash) |

## The show

| Word | Means |
|---|---|
| **Production** | The whole show: every cue list in it. |
| **Cue list** | Cues, numbered and in order, run the same way every performance. |
| **Cue** | A planned change, tied to a moment in the show; numbered 1.0.0, 1.0.1… |
| **Point cue** | A cue numbered between two others (1.0.2.5), added late without renumbering. |
| **Section** | One song (or the preshow) inside a cue list, found by the cue numbers' first number. [Songs and sections](show-tree.md#songs-and-sections) |
| **Tracking** | A layer holds into the following cues until a cue changes it; a tracked value shows grey. [Tracking](show-tree.md#tracking) |
| **Block / Cue-only** | A cue that starts from nothing / a cue whose changes don't pass on to the next. |
| **Base cue** | The cue a list's released layers go back to. |
| **Release / Untrack** | Release: a layer plays in this cue, then lets go. Untrack: a layer carried in never reaches this cue. |
| **Include** | A cue that plays another cue's layers inside it. |
| **Move in black (MIB)** | Turning a light to its next place while it is dark, so the audience never sees it swing. [Move in black](show-tree.md#move-in-black) |
| **Fade / hold / follow** | How long a change takes / how long a cue waits before the next plays by itself / a cue that plays by itself. |
| **Delay / fade curve** | How long one look waits after GO before it fades / whether a fade runs straight, or starts or ends gently. [Fade curves and delays](show-tree.md#fade-curves-and-delays) |
| **Sub-cue** | A cue inside a cue (1.0.2.S1) for stomps and stings within a section; **Sub GO** steps them. [Sub-cues](show-tree.md#sub-cues) |
| **Hit** | A look kept ready to fire by hand over the running list, for busking; where it lives is when it can fire. [Hits](show-tree.md#hits-busking) |
| **What wins** | Which of two things asking for one light you see. [What wins](what-wins.md) |
| **Override hit** | A hit that wins over everything on its lights, brightness too. |
| **Library** | The Show Tree's panel of groups, targets and palettes to drag. |
| **Cue sheet / tracking sheet / calling script** | The stage manager's paper, made from the show. [The calling script](show-tree.md#the-calling-script) |
| **Timeline (Shows)** | Tracks of functions, audio and video against time, for a show that runs to a clock. [Shows](shows.md) |
| **Timecode** | A clock counting hours, minutes, seconds and frames with the music; a list can follow it. |
| **Show Review / finding** | A read of the show that lists what is probably wrong / one thing it reports, which you fix or accept. [Show Review](show-review.md) |

## Running the show

| Word | Means |
|---|---|
| **Design / Operate** | Building, where you see what you make / running the show for real, with the patch locked. [Design and Operate](getting-started.md#design-and-operate) |
| **Run tab** | The operator's screen: the cue list, STANDBY, NEXT and big buttons. [The Run tab](show-tree.md#the-run-tab) |
| **GO / Back / Stop** | Play the next cue / go to the cue before / stop everything. |
| **Standby / LOAD** | The cue the next GO plays. On the Run tab, click a cue and press **Load** (or Enter) to load it; in Design the click alone loads. |
| **Grand Master (GM)** | The one fader over every light. |
| **Group master** | A Grand Master for one group; it and the GM multiply. [Group masters](show-tree.md#group-masters) |
| **Blackout** | Every light to zero at once, whatever runs; again to bring them back. |
| **Emergency stop (ALL OFF)** | Stops everything, from any route: the screen, a board, the pad, the phone. [The emergency stop](control-surfaces.md#the-emergency-stop) |
| **Double-GO guard** | A second GO is held until the cue the first started has begun; keep pressing and GO goes through. [Two GOs at once](show-control.md#two-gos-at-once) |
| **Venue** | One room the show plays in; its house rig, patch and corrections are kept beside the show. [House rig and tour package](venues.md) |
| **House rig / tour package / owner** | The lights a room has / the lights that travel with the show / whose a light is (Tour, House, Rental). |
| **Edit Live** | A board's page trimming the running cue in Operate. [Edit Live](edit-live.md) |
| **Show control** | Another computer (QLab) firing cues by number over OSC or MIDI Show Control. [Show control](show-control.md) |
| **Teaching mode / Level** | A classroom show with real output held / how much of the app a show shows (Student, Standard, Advanced). [Teaching mode](teaching.md) |

## Connections and boards

| Word | Means |
|---|---|
| **DMX / universe** | The signal that tells lights what to do / one line of it, 512 channels. |
| **Address / footprint** | Where a fixture's channels start in its universe / how many channels it takes. |
| **Patch** | Which address each fixture is at. [Inventory](fixture-manager.md#inventory-design-the-rig-before-patching) |
| **Address clash** | Two fixtures on overlapping channels; the second is loaded unpatched until you re-patch it. |
| **Art-Net / sACN** | DMX over a network. |
| **Node** | A box that turns network universes into DMX cable ports. [Connections](connections.md) |
| **Connection** | How a fixture is fed: DMX from a node, or over the network at its own address (Art-Net, sACN, WLED). |
| **WLED** | Open firmware for LED strips, driven over the network. [WLED output](connections.md#wled-output) |
| **Input profile** | What a board's controls send, by name. |
| **Feedback** | What the app sends back to a board: its lamps and motor faders. [Feedback to a control surface](connections.md#feedback-to-a-control-surface) |
| **This computer's desk** | GO, Back, STOP and the Grand Master on a board, kept with the computer, not the show. [This computer's desk](control-surfaces.md#this-computers-desk) |
| **Surface map** | A board drawn as it is, each control with its job. [The surface map](control-surfaces.md#the-surface-map) |
| **Page** | A set of jobs a board's faders and knobs switch to (Colour, Move). [Pages](control-surfaces.md#pages) |
| **Pick up** | A fader does nothing until it meets the value it edits, so nothing jumps. [A fader is picked up](control-surfaces.md#a-fader-is-picked-up-before-it-follows) |
| **Board Log** | The last messages in and out of a board, by control name. [A board's menu](control-surfaces.md#a-boards-menu-and-its-board-log) |
| **Live input** | A number another app sends while the show runs, such as how loud a mic is, used by its name. [Live inputs](show-control.md#live-inputs-levels-from-the-mixer) |
| **Trigger** | A control (a key, a pad, an OSC message) that fires a cue, hit or scene. [Where a trigger works](control-surfaces.md#where-a-trigger-works) |
| **Pad Run** | A game controller as the show's GO, armed with two buttons so a dropped pad does nothing. [Pad Run](show-control.md#go-from-the-game-controller-pad-run) |
| **Phone Run page** | A web page with GO, Back and Stop, off until the show allows it. [The Run page](other-improvements.md#the-run-page-phone-and-tablet) |
