# How do I…

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

The jobs people do most, step by step. Each step is the short version; its
link has the detail. Follow them on one of the example shows (they are safe
on any network: nothing in them sends to a real light) before you try them
on a rig.

## Run my first show

Why: the quickest way to see what the app is for is to press GO on a show
someone else wrote.

1. Install the app ([Installing](getting-started.md#installing)) and open
   it.
2. **File ▸ Open** an example show (`.qlcc`). Pass a show with **-o** if you
   start the app from a terminal ([Starting the app](getting-started.md#starting-the-app)).
3. The footer says **No outputs: preview only** in grey: nothing goes to a
   real light, which is what you want for now.
4. Press **⇧⌘R** for the Rig Overview: the stage in 3D, lit by the show.
5. Open the **Run** tab. *You should see* the cue list, one cue marked
   **▷ STANDBY** ([The Run tab](show-tree.md#the-run-tab)).
6. Press **GO** (or **Space** on the Run tab, ⌘↩ anywhere). The rig changes
   and the next cue is on standby.
7. Press **Back** to go back a cue, **Stop** to stop everything.
8. Open the **Show Tree** tab to see how the cues were written
   ([Show Tree](show-tree.md)).

## Patch a rig

Why: every light needs an address before the console can talk to it.

1. **Fixtures** tab ▸ **Add to inventory**: the fixtures you have, by maker
   and model, no address yet
   ([Inventory](fixture-manager.md#inventory-design-the-rig-before-patching)).
2. Select them ▸ **Patch…**. The dialog proposes addresses (like fixtures
   on contiguous addresses, one universe per node); change any, then
   **Apply** ([The Patch dialog](fixture-manager.md#patching-the-patch-dialog)).
3. Already have a patch sheet? Add each fixture at its address instead
   ([Workflow 2](getting-started.md#workflow-2--the-patch-comes-first)).
4. Check the footer: **Ready**, or **Not ready (N)** with a list of what to
   fix, such as two fixtures on the same channels
   ([Readiness footer](other-improvements.md#readiness-footer)).
5. Print the patch list or labels for the crew
   ([The patch list](fixture-manager.md#the-patch-list)).

## Get light out of a node

Why: the patch says which address each light has; Connections says which
cable or network each universe goes out on.

1. Plug the computer into the lighting network (or the USB DMX interface
   into the computer).
2. **Connections ▸ Devices**: the interfaces the computer has, and the nodes
   heard on each. **Rescan** if one is missing
   ([Connections &amp; patch](connections.md)).
3. Select a universe and, in its settings beside the list, pick the
   protocol (Art-Net, sACN, DMX USB), the interface and the node's port
   ([Editing a connection](connections.md#editing-a-connection)).
4. A new Art-Net node with no address yet: set it up from Connections
   ([Setting up a new Art-Net node](connections.md#setting-up-a-new-art-net-node)).
5. *You should see* the universe under its node, and the footer's
   readiness without an output warning. Select the universe to watch what
   it sends.
6. Nothing lights? [When an output is in trouble](connections.md#when-an-output-is-in-trouble)
   and [Lights](troubleshooting.md#lights) in Troubleshooting.

## Draw the rig

Why: with the rig drawn where it really hangs, the app can aim lights at
places on the stage, show beams in 3D and print a plot.

1. **Lighting Studio** ▸ **Add**: the stage, then trusses, towers, pipes or
   stands where they are in the room ([Stage structures](lighting-studio.md#stage-structures)).
   Lengths follow **Settings ▸ Appearance ▸ Units**.
2. Drag fixtures from the **Inventory** panel onto a truss or tower: they
   mount where you drop them. Set **Orientation** (upright or hung) for
   anything that pans or tilts ([Mounting a fixture](lighting-studio.md#mounting-a-fixture)).
3. Press **⇧⌘R** to check it in 3D.
4. Mark the places that matter (a soloist's spot, a drum kit) as **Stage
   Targets**, so moving lights aim there by themselves
   ([Stage targets](stage-targets.md)).
5. Print the plot for the crew ([Printing the plot](plot-drawing.md)).

## Make groups and palettes

Why: a look built from groups and palettes ("the towers in blue") changes
in one place when the rig changes; a look of raw channel values doesn't.

1. Select fixtures on the plot ▸ right-click ▸ **Group ▸ New Fixture
   Group (Light Together)…**, or
   lay a group out from the stage ([Creating a group](fixture-manager.md#creating-a-group)).
2. Make palettes in the **Show Tree**'s **Library**: colour, dimmer, aim,
   beam, effects ([The Library](show-tree.md#the-library)).
3. Name both for what they mean to you (*Towers*, *Blue*), not for
   channel numbers: those names are what you drag and type from now on.

## Build a look and save it as a cue

Why: a cue is a look the show can play back; the Show Tree writes it from
the groups and palettes you just made.

1. **Show Tree** ▸ **+ Production**, then **+ Cue List** (a new list is
   **Tracking**).
2. **+ Cue**. Drag a group from the Library onto the cue page: that makes a
   layer. Drag a colour and a dimmer palette onto the layer's row
   ([Three cues with the mouse](show-tree.md#three-cues-with-the-mouse)).
3. In Design the cue plays on the rig as you build it: look at the stage or
   the Rig Overview.
4. Need finer control? Open the layer in the Workbench for the Look Editor
   and effects ([Working on a cue in the Workbench](show-tree.md#working-on-a-cue-in-the-workbench)).
5. **+ Cue** again for the next look. What you set before is carried in,
   grey (*tracked*); change only what is different
   ([Tracking](show-tree.md#tracking)).
6. **⌘S** saves the show.

## Write a song

Why: a song's cues are easier to run and to change when they are numbered
by section and track from one to the next.

1. One cue list for the whole show; **+ Cue List**, then **+ Section** for
   each song: its first cue is 1.0.1, the next song's 2.0.1, and so on.
   GO plays one list, so a list per song plays only its first song
   ([Songs and sections](show-tree.md#songs-and-sections)).
2. Add the cues in order, each changing only what changes
   ([Tracking](show-tree.md#tracking)).
3. Give each cue its fade (a new cue takes the one before's), and **Next
   cue plays on ▸ Auto-follow after** where one cue should run on from the
   last by itself, both on the cue's **Edit** tab ([Setting looks](show-tree.md#setting-looks)).
4. Name the song's sections (a verse, a chorus) the same way: the cue
   numbers' second and third places ([Songs and sections](show-tree.md#songs-and-sections)).
5. Add notes and the calling script for the stage manager
   ([Cue sheets, the calling script and notes](show-tree.md#the-calling-script)).
6. Play the list from the **Run** tab and fix what you see.

## Loop the pre-show until I press GO

Why: the walk-in looks go round by themselves while the house fills, and the
show starts on one GO.

1. Make the pre-show cues first in the show's list, and set **Next cue plays
   on ▸ Auto-follow after** on each (say 20 s)
   ([Tracking](show-tree.md#tracking), *Fades and what plays next*).
2. On the last of them set **Then** (in **More Cue Settings** at the
   Standard level) to **Loop from cue**, and pick the first. It says
   **until GO**. Typed: `loop 1 thru 4`.
3. GO starts them; the next GO, whichever cue is up, plays the cue after
   the loop.

## Busk with hits and a board

Why: some moments (a stab, a blackout, a crowd wash) happen when they
happen; a hit is a look you fire by hand.

1. Right-click a cue ▸ **New ▸ + Hit for This Cue** (or a list, or **+ Hit for
   everywhere**): where a hit lives is when it can fire
   ([Hits](show-tree.md#hits-busking)).
2. Build it as you build a cue: groups and palettes onto its page.
3. Right-click the hit ▸ **Assign to Control…** and press a pad or key on
   your board ([Assign to Control](control-surfaces.md#assign-to-control)).
4. In Operate, press it while its cue is live: the hit plays; its light on
   the board says when it can fire
   ([What a control's light says](control-surfaces.md#what-a-controls-light-says)).

## Plug in a board and run GO, Back and the stop

Why: a board puts GO, the Grand Master and the stop under your fingers, so
you can watch the stage instead of the screen.

1. Pick a board for the job ([Which board for which job](control-surfaces.md#which-board-for-which-job)).
2. Plug it in. A known board sets itself up: a notice says *ready on
   universe N*, with **Undo**, and a chip appears in the footer
   ([A board is set up when you plug it in](control-surfaces.md#a-board-is-set-up-when-you-plug-it-in)).
3. Click its footer chip for its map: GO, Back, STOP and the Grand Master
   are drawn in their colours on the controls that do them
   ([The surface map](control-surfaces.md#the-surface-map)).
4. With a cue list on the Run tab, press the board's GO, then Back.
5. Find the stop on your board before the show: on most boards it takes two
   keys held together, so a brushed key never stops a show
   ([The emergency stop](control-surfaces.md#the-emergency-stop)).
6. Run your board's checks once ([Checking your board](control-surfaces.md#checking-your-board)).

## Take the show to a new venue

Why: the show stays the same from room to room; the room's own lights,
patch and focus corrections are kept with the venue, not in a copy of the
show.

1. Open the show. Click the **Venue** chip in the footer ▸ **New Venue…**
   (or **Switch Venue ▸** a room the show has been to)
   ([The venue chip](venues.md#the-venue-chip)).
2. Read the clash check: a house light on a tour light's channels, or
   channels the house keeps ([The clash check](venues.md#the-clash-check)).
3. Give the room's house lights and stage lights their roles, so cues that
   ask for *house lights* work on whatever the room has
   ([Roles](venues.md#roles-house-lights-and-stage-light-in-any-room)).
4. **Connections**: check each universe reaches this room's nodes.
5. **Focus ▸ Venue Focus…**: go call by call, nudging each light to its
   mark from the controller or the keyboard; corrections are kept for this
   venue ([Running venue focus](focus-calls.md#running-venue-focus)).
6. Save. The venue file sits beside the show.

## Check the show before the house opens

Why: the problems that stop a show (a node not answering, a pad with a flat
battery, a fogger armed) are cheap to find an hour before and expensive at
curtain.

1. Click the footer's **Review** chip: Show Review lists what in the show
   needs fixing, each with **Fix**, or double-click it to go there
   ([Show Review](show-review.md)).
2. Do the channel check from the pad: every light, one at a time
   ([The channel check](dress-rehearsal.md#the-channel-check)).
3. Switch to **Operate** (⌘F12): **Before the House Opens** comes up
   first, one page that says whether every universe reaches its node, the
   controllers answer, which list Run plays, what the pad does, whether a
   phone may GO, and power and the screen are right; each line with its
   fix ([The page](dress-rehearsal.md#the-page)). Then **Go to Operate**
   ([Design and Operate](getting-started.md#design-and-operate)).
4. Work through the room's checklist with the crew
   ([The dress-rehearsal checklist](dress-rehearsal.md#the-dress-rehearsal-checklist)).

## Set up a class

Why: students learn fastest on a real show they can't break, and that
can't reach the school's real lights by accident.

1. Open the show for the lesson. **Settings ▸ Teaching ▸ Teaching mode**:
   real output is held and the patch asks before it changes
   ([Turn it on](teaching.md#turn-it-on)).
2. Set a PIN, so only you can turn it off ([The PIN](teaching.md#the-pin)).
3. Choose the **Level** students see (Student shows the least)
   ([Levels](getting-started.md#levels)).
4. **Settings ▸ Teaching ▸ Make Student Handout…** saves the copy to hand
   out; your own show is not changed ([Make Student Handout](teaching.md#make-student-handout)).
5. After class, **Reset to Handout** puts a student's copy back
   ([Reset to Handout](teaching.md#reset-to-handout)).
6. The course has a lesson plan, handouts and slides for each step: see
   [For teachers](https://qlcconsole.org/getting-started/teachers/).
