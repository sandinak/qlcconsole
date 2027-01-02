# Show control (QLab)

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

QLab — or anything else that speaks **MIDI Show Control** (MSC) or **OSC**
— can fire qlcconsole's cues by number: QLab runs the sound and video, and
its cues GO the lights.

Everything that controls or clocks the show from outside is set up in one
place: the **Show control & sync** rows at the bottom of **Connections →
Devices** — **OSC in**, **MIDI Show Control in** and **MIDI timecode**, each
with its state beside it ("Port 8000 · listening", "Off"). Click a row to
set it up on the right, with what it last heard. (It used to be in the
Settings dialog, then a sub-tab of its own; your settings carried over
unchanged.)

## Cues and cue lists

A **cue list** is a chase (a chaser). Its steps are the **cues**.

- **Cue numbers.** The chaser editor has a **Cue** column. A step with no
  number of its own answers to its position — 1, 2, 3… — shown in grey, so
  a chase works with no setup. Type a number to give a step its own ("12.5",
  "101"); it keeps it when steps around it move. **Renumber Cues** numbers
  every step 1, 2, 3… in the order they are now.
  Numbers match as numbers: "12.5" is "12.50".
- **The main cue list.** Tick **Main cue list** in one chase's editor: a
  command that doesn't name a list goes there. A show with only one chase
  needs no main list — that one is used.
- **Numbered lists.** Give a chase a **Cue list** number to drive it by
  name: MSC's cue-list field, or `/list/2/…` in OSC.
- **Skipping a step.** Untick a step in the chaser editor's **Step** column
  (or right-click → **Skip This Step**; several at once work too; under it is the menu of the function the step plays, and **Remove Step**) to leave
  it out without deleting it: GO, Next, Back and the steps that run on by
  themselves pass over it. It shows greyed and struck through, in the
  editor and in the Virtual Console cue list. Asked for by number — GO cue
  4, or picked in the cue list — it still plays. Tick it to put it back.

## What's next, and GO from anywhere

- The footer's **Next:** says what the main cue list's GO plays next — its
  cue number and name. It is status only: click it for the **Run** tab,
  where GO, Back, Stop and LOAD are.
- In Design the footer's **Next:** is grey while the rig pictures show
  another cue; point at it to see which. Never in Operate.
- **GO** is ⌘↩ and **Back** ⌘⇧↩, in every window, and in
  **Control** → GO / Back (Main Cue List).
- **Back** on the first cue a list plays (or the first one not skipped)
  leaves that cue on stage and the list playing: there is no cue before
  it, and the line says *cue 1 is the first: it stays*. A GO already
  waiting for the beat still plays.
- **GO on the last cue** a list plays leaves that cue on stage and the list
  playing (0.7): there is no cue after it, and every surface says *GO held:
  this is the last cue*. So one GO too many never takes the stage dark, and
  the next never plays cue 1 by surprise. **Stop** stops
  the list there, as on any cue: the next GO brings that cue back. Back, a cue loaded or
  asked for by number, a cue with **Then ▸ Go to cue** and a list that
  loops go as ever. A last cue with an **Auto-follow** time stays up too:
  it has nothing to go on to, so the list no longer ends dark by itself.
- Editing a list while it runs — a cue deleted, recorded or pasted before
  the one on stage — leaves the cue on stage where it is; the next GO
  plays the cue after it. A cue LOADed on standby stays the one loaded.
- Deleting the cue that is on stage holds its light as it is: the Run tab
  and the phone's Run page say *A deleted cue — held until GO*, the cue
  now in its place is **NEXT**, and GO plays it. **Back** plays the cue
  before it (the deleted cue was the first: it stays until GO). **Undo**
  brings the cue back as the one running.
- Hits armed right now are buttons under GO: see
  [Fire it from the Run tab](show-tree.md).
- From a game controller: [Pad Run](#go-from-the-game-controller-pad-run).
- A **Virtual Console cue list** shows a **Cue** column beside the step
  number and a **Next:** line under its list — the cue, its name and its
  note.
- **The cue list follows the cue on stage**, in the Virtual Console and on
  the Run tab. From the top the highlight moves down to the middle of the
  list; from there the list scrolls and the cue on stage stays in the
  middle. At the end the list keeps scrolling over blank space, so the last
  cue reaches the middle too. Back, a click and a jump follow the same way,
  and a song header scrolls like any row. While your mouse or the wheel is
  on the list it is left alone; the next GO puts the cue back in the middle.
- Two GOs a moment apart play one cue: [Two GOs at once](#two-gos-at-once).

## Two GOs at once

When more than one person can GO — a student on the laptop calling the
script, you on the pad, someone on the phone's Run page — two GOs can land
a moment apart, and the second would skip a cue. The **double-GO guard**
stops that: on one cue list, a GO that comes before the cue the last GO
started has **begun** is **held**. The first plays; the second does nothing.

- **The guard follows the cue.** A second GO is held until the cue that
  just started has visibly begun: its fade in has started **and** at least
  a quarter of a second (0.25 s) has gone. It is never held longer than the
  setting (**1.0 s** by default, below). So a quick double press is held,
  but a GO called close behind a fast cue goes.
- **Behind? Keep pressing GO.** A quick second GO is held, but if you press
  a third time right after it, that GO goes, and so does every one after it:
  one cue a press, until you stop pressing for half a second. So a nervous
  double press never skips a cue, and nothing holds you back when you need
  to catch up. The presses must come from one place: three people pressing
  GO once each at the same moment still play one cue. Pressing on stops at
  the last cue (*GO held: this is the last cue*): it never ends the list or
  starts it again. If you are many cues
  behind, **Load** the right cue and press GO instead, so the ones between
  don't flash by.
- **A cue with a wait before its fade** has begun when its wait starts,
  not when its fade does: a delayed cue never holds GO for its whole delay.
- **Fast cues.** Tick **Fast: Next GO Never Held** on a cue's page in the
  [Show Tree](show-tree.md#fast-cues) for a cue the next one is called
  right on top of: the GO after a Fast cue is never held. Its row says
  **fast** among its flags. Saved with the show; off for every cue until
  you tick it (an older QLC+ ignores it).

- It doesn't matter where either came from: ⌘↩, the Run tab's GO or
  Space, the calling script's GO, the pad, the phone, a Virtual Console
  cue list or Cue Runner, the Control Map, OSC or MSC — or the same one
  twice (a double press).
- **Back**, **Sub GO**, **Sub Back** and **Stop** are held for the whole
  setting, as before: a Back right after a GO is held, and so is a GO
  right after a Back. Only a GO after a GO follows the cue, and Fast
  changes only that.
- **Emergency stop** (All Off: the pad's four, the phone's) and
  **Blackout** are **never** held. After an emergency stop the next GO
  plays at once.
- Pause / Resume and LOAD aren't held, and nor is the **Show** tab's Play:
  it plays and pauses a timeline, and a second press there is Pause.
- A Virtual Console button's step or cue list on a plain chaser (one that
  isn't a Show Tree cue list) is held the same way.
- A held GO doesn't count as a GO for anything: it never lets go of the
  emergency stop's hold on **Show only** fixtures. The first GO after an
  emergency stop plays (and lets go of it).
- Each cue list has its own guard: a GO on the main list doesn't hold a
  GO on a parallel list.
- A list following timecode GOs at its cues' times; those are never held.
  After a stop they wait for a GO that isn't timecode's
  ([Cues at a timecode](shows.md#cues-at-a-timecode)).

Every surface says the same thing at the same moment, naming why and
whose GO was taken:

> Second GO held: cue 3 still starting (Laptop's GO)

A Back (or another command) held after a GO says when instead:

> BACK held: Laptop's GO took it 0.3 s ago

It shows under the header of the **Run** tab, in the footer's **Next:**
chip, on the phone's Run page (which buzzes too), and aloud when the voice
is on. The pad rumbles once, long, only when the held press was its own: a
Back held from a board (the PMJ, a FaderPort), a key or OSC never buzzes a
pad nobody pressed. It stays a few seconds.

Set the time in **Settings ▸ This Show ▸ Double-GO guard**
(up to 5 s, in tenths): the longest a GO is held, and the whole window
for Back, Sub GO, Sub Back and Stop. **Off** (0) turns it off. It is saved
with the show, as a cue's **Fast** is, so GO is the same on every computer
that runs it. A show saved before 0.7 has none of its own and uses the one
this computer had, until you change it.

## GO from the game controller (Pad Run)

> **Windows** (since 0.7): an Xbox controller is read through XInput and a
> DualShock 4 or DualSense through Windows' joystick driver, both into the
> same layout as on a Mac, so the arm chord, GO, the hit and the emergency
> stop (LB + RB + LT + RT) are the same buttons. Plug the pad in or switch it
> on while the app runs and it is found. With two Xbox pads, each takes the
> next free XInput player (the ring on the pad shows which); give the Run
> role to the one whose presses you see on the Controller test.

Stand anywhere with an Xbox, DualShock 4 or DualSense controller and run
the show from it. The controller has two **roles**:

- **Tools** (the default): Focus mode, Venue focus, Focus this cue and the
  follow spot, as before. A controller picked up mid-show never moves it.
- **Run**: the controller runs the show.

Switch with the **Pad:** button in the **Run** tab's header (**Pad: Tools**
/ **Pad: Run**). The choice belongs to this computer and is kept for next
time. Its tooltip shows the button map in the words of the pad you're
holding; the footer's **Pad** chip shows the same map as a table when you hover it (it also names a press the pad refused and how to leave Walk), and **Control ▸ Control Surfaces…**, the pad's page, **Test This Controller** lists what each
button does in the Run role (**Run: GO (armed, LT held)**).

**A controller is set up when it appears.** Plug in (or pair) an Xbox
pad, a DualShock 4 or a DualSense that no universe takes input from and it
is patched as the pad by itself, with no click: on the universe it had last
on this computer when that one is free, else the first free one (one is
added if every universe has one). It needs no input profile: its buttons
and sticks come from its HID profile, picked by its USB ids, and its light
bar and rumble go back on its own line. A notice says *DUALSHOCK 4 ready
as the pad* with **Undo**, and the Pad chip shows the Run role. Undo lets
it go, and it is not set up by itself again on this computer until you
patch it by hand; then the footer offers it: *Pad: DUALSHOCK 4 · not
patched, click to use it*, and a click patches it. A pad the show already
has is put right when it comes online: a board's input profile on it is
taken off, and a feedback left on another board or a network session is
let go (*DUALSHOCK 4: feedback back on its own line*, with **Undo**). A pad is set up by itself only while the show has no
pad of its own: give a universe an *Any game controller* slot and a pad
set up by itself on another universe is let go, the slot takes it, and the
show file keeps *Any game controller*, not the name of the pad that was here.

**One state, shown the same everywhere.** The Run tab's **Pad:** button,
the frame round the Run tab, the footer's **Pad** chip (from every tab; it shows only while a game
controller is connected, appears when one is plugged in or patched and goes when it is
unplugged -- **Show Review** lists the controllers the show maps) and
the pad's own light all show the same state, from one place in the app:

| State | Button and footer | Colour | Pad light |
|---|---|---|---|
| Run, not armed | **Pad: Run** | none | the pad's own |
| Armed | **Pad: ARMED** | orange | orange; blinks green while a cue fades |
| After the emergency stop | **Pad: STOPPED** | red | red |
| Walking | **Pad: Walk** | none | the walk's |
| A venue focus cue's calls (below) | **Pad: FOCUS** | blue | blue |
| A tool has the pad | **Pad: Venue Focus**, … | none | the tool's |

**The rules.** They hold for every control, and anything added later keeps
them:

1. **The pad never picks the list.** The screen does (the Run tab).
2. **The bumpers are the mode, and only that.** Hold **LB + RB** (L1 + R1)
   for half a second to arm. Let go: it stays armed. Hold them again to
   disarm. No single button, held or pressed, arms or disarms. A trigger
   squeezed while both bumpers are down (the emergency stop, or one
   begun) spends the hold: nothing arms until both bumpers are let go
   and squeezed again, so letting go of the triggers first after a stop
   never arms.
3. **The left trigger is the safety.** No cue moves without it: armed, hold
   **LT** (L2) and press the button.
4. **The right trigger is for hits.** Armed, hold **RT** (R2) and press a
   button: each button plays its own hit (below). RT alone does nothing.
   With LT held too, the button does nothing: it can't tell which you meant.
5. **The emergency stop is all four:** LB + RB + LT + RT, on every pad in
   either role (Run or Tools) whatever the pad is doing: armed or not, walking, or with a tool
   on the laptop holding it. Only the controller test (Control ▸ Control
   Surfaces…, the pad's **Test This Controller**) stops it
   (nothing pressed there runs the show).

| Does | Xbox | PlayStation |
|---|---|---|
| **Arm**, and disarm | hold LB + RB | hold L1 + R1 |
| **GO** | armed, hold LT + A | armed, hold L2 + Cross |
| **Back** | armed, hold LT + B | armed, hold L2 + Circle |
| **Sub GO** | armed, hold LT + X | armed, hold L2 + Square |
| **Sub Back** | armed, hold LT + Y | armed, hold L2 + Triangle |
| The **cue's hits H1 to H4** (below) | armed, hold RT + A / B / X / Y | armed, hold R2 + Cross / Circle / Square / Triangle |
| The **show's hits 1 to 4** | armed, hold RT + D-pad up / right / down / left | armed, hold R2 + the same |
| **Emergency stop**: everything off | LB + RB + LT + RT | L1 + R1 + L2 + R2 |
| Say the list and what's on standby | RS click | R3 |
| Walk the show (below), not while armed | Menu | Options |
| Start a waiting **venue focus cue** (below), and finish it | armed, hold LT + Menu (a pad with Focus and no Run cues: LT + Menu) | armed, hold L2 + Options (a Focus-only pad: L2 + Options) |
| Switch the role: Tools / Run | on the computer: the Run tab's **Pad:** button (held View + Menu only says so) | the same (held Create + Options only says so) |

- **One hold, one change.** Once LB + RB have armed, disarmed or been
  refused, holding them on changes nothing more: let go of both to use
  the chord again. Letting go of one bumper and pressing it again is not
  a new hold: the footer says *Let go of both bumpers, then hold LB and
  RB again.*
- **Armed stays armed.** The arm drops only on the LB + RB hold, or with
  no button of the Run map at all: the role is switched (the Run tab's
  **Pad:** button, on the computer), a tool started on the laptop takes the pad, the
  controller disconnects, or the emergency stop goes.
  Each of those says so on the footer's Pad chip ("Disarmed: the
  controller went away.").
- **One safety for every cue command.** LT with A, B, X or Y. The button
  alone, the safety only brushed, or the right trigger in its place does
  nothing, and the Pad chip says what it needs ("GO is LT held and A.").
- **The emergency stop** stops everything that plays (the same as ALL
  OFF), in the Run role whatever the pad is doing, and then puts every
  fixture at rest as **Stop all** does: a fogger, a hazer or a WLED effect
  stops too, whether it is marked Show only or not (pan and tilt stay
  where they are). A Quick focus, Venue focus, Focus this cue or walk
  running then ends with it, and what it had not saved is put back. The arm drops, and the
  button, the frame, the chip and the pad's light turn red (**Pad:
  STOPPED**), over a walk or a tool too. An ALL OFF from anywhere else
  (the laptop, the phone page, OSC or MSC) does the same: the pad turns
  red, buzzes three times and says so, and a focus or walk it was armed
  beside never arms it again. It stays red until the footer's **held:
  emergency stop** ends -- the two go together: a GO that drives the show
  again from anywhere (the laptop, the phone page, OSC, MSC, a VC Cue
  List) or switching into Operate. A cue reached by timecode, a Load, a
  Reset, another ALL OFF or switching the role off and on does not end
  it. You can arm again (LB + RB) while it is held: the pad then reads
  **Pad: ARMED · held: LT + A brings the show back**, and your LT + A
  brings it back. Until then no pad starts a venue focus. There is no
  "stop the list" on the pad:
  stop a list on the Run tab.
- **A pad with no light buzzes instead.** Two short buzzes: armed. One
  long: disarmed. Three long: the emergency stop. An Xbox pad's light
  cannot be set, so on it read the buzz and the screen.
- **GO is confirmed on the pad.** A GO gives a short buzz and turns the
  light green; it blinks green and orange for as long as the cue fades,
  then goes back to steady orange. A long buzz means there was nothing to
  play, and the laptop says so if the voice is on — or that a GO was
  [held](#two-gos-at-once): the pad's own, or anyone's, a moment after
  another GO; the footer's Next chip names whose GO played.
- **An unarmed press does nothing.** The voice says "Not armed: hold LB
  and RB.", and the footer's Pad chip shows it for a few seconds, also
  with feedback set to lights only.
- **The list is the Run tab's.** The pad's GO plays the list the Run tab
  plays: the current production's main list, or the one picked in the
  list box in the Run tab's header, beside the list's name (**Current
  production (…)** or *production · list*; it shows when the show has
  more than one list). The pick is saved with the show. The pad cannot
  change it: sight unseen, a wrong list is too easy. RS says which list
  it is.
- **Nothing on the pad leaves Run.** Run / Tools is switched on the
  computer, with the Run tab's **Pad:** button (below). Menu walks the
  show and Menu again comes back, still in Run.
- **Venue focus from the pad: Pad: FOCUS.** With a [venue focus
  cue](focus-calls.md#a-venue-focus-cue-pre-show) waiting, armed, hold
  **LT** and press **Menu**: the calls begin and the pad is in **FOCUS**
  (blue on the button, the frame, the chip and the light bar) — not armed
  and not disarmed. Menu alone, armed, does nothing to the focus; not
  armed, the start is refused ("Not armed. To start the venue focus, hold
  LB and RB to arm, then LT + Menu."). In FOCUS the focus has the pad
  (sticks, bumpers, triggers, A, B, …, as in Focus mode), no cue plays
  from the pad, and the emergency stop (all four) still stops. Hold LT +
  Menu again to finish (a Menu tap, or RT past the last call, only says
  so; in FOCUS, LT steps back a call when you let it go, and not at all
  when Menu was pressed with it, so the chord never moves the focus): the laptop asks about anything unsaved and the pad is **ARMED**
  again. The list stays on the focus cue (**Venue focus done: LT + A for
  the next cue**) until LT + A or GO on the laptop moves it on; ending
  the focus never moves the list, from the pad or the laptop. A focus
  started on the laptop while armed is FOCUS too and comes back ARMED.
  The controller going away mid-focus: back not armed. With two pads, a
  pad with Focus and not Run cues starts it with **LT + Menu**, no arm,
  and the pad that runs cues stays armed with nothing playing from it
  until the focus ends (**Pad: FOCUS** names the focus pad): see
  [Controller jobs](gamepad-remote.md#controller-jobs-more-than-one-controller).
  While armed, Menu does nothing ("Armed. To walk, disarm first: hold LB
  and RB."): armed, the pad is the cue map and nothing else.
- **Two pads.** The pad that armed is the one whose presses count; another
  pad's GO is refused and named ("DualSense (…77:93) is running cues.")
  and it cannot disarm the first. With two pads or more the **Pad: ARMED**
  chip names the pad that armed, and only its light shows the arm. Each
  pad's jobs (Run cues, Follow spot, Focus) are set in Connections ▸
  right-click the controller ▸ **Test Controller and Jobs…**: see
  [Controller jobs](gamepad-remote.md#controller-jobs-more-than-one-controller).
- **The same buttons on every pad.** The map goes by button, not by
  channel, so a [controller slot](connections.md#one-input-whichever-controller-is-here) that finds a
  DualSense in place of the Xbox pad keeps it.
- **One path.** A pad GO is the same GO as ⌘↩ and the Run tab's button:
  the previews hold for it, and in Design it offers Operate.
- **The tools win.** A Focus mode or Focus this cue started on the laptop
  takes the controller until it ends, and the arm drops with it. The Run tab's button and the footer
  name it meanwhile (**Pad: Venue Focus**, **Pad: Focus This Cue**). In the Run role, View + Menu doesn't
  start Focus mode, and Menu alone walks the show (below). A focus-call
  cue's calls begin with **LT + Menu**, armed (in the Tools role, Start
  (Menu)).
- The sticks stay the follow spot's in either role. While a follow spot
  plays, the right stick is its fine stick and **D-pad Up / Down** step its
  speed ([How fast, and how fine](stage-targets.md#how-fast-and-how-fine)).

### Hit buttons

Every hit in the Show Tree already has a button on the game controller and on
the boards below. A button always plays the same hit of the cue you are in:
it never moves when you add or delete another hit, and it never takes turns.

| Hit | Game controller, armed, RT held | X-Touch, X-Touch One | MaizeDMX | PMJ Blackout X1 | nanoKONTROL2 |
|---|---|---|---|---|---|
| The cue's **H1** to **H4** | A, B, X, Y | MARKER, NUDGE, CYCLE, DROP | keys 1 to 4 | 1-Down to 4-Down | S 1 to 4 |
| The cue's **H5** and up | none | none | keys 5 to 10 | 5-Down to 10-Down | S 5 to 8 |
| **Show 1** and up | D-pad ▲ ▶ ▼ ◀ (1 to 4) | none | ◁ 1 to 10 | none | R 1 to 8 |

- **H1** is the hit numbered [H1](show-tree.md#hits-busking) in the cue that is
  on. **Show 1** is a hit that belongs to a song, a cue list, the production
  or *everywhere*. Each of those keeps its number for as long as it exists.
- **No hit of that number: nothing plays.** The key is dark, and the game
  controller buzzes long and says so. It never plays another hit instead.
- **Hold it and it stays up.** Let go and it waits out its
  [Hold](show-tree.md#hits-busking), then fades out by itself; an effect set
  to run once plays to its end.
- **The lamps:** dim when the key has a hit to play, bright while it plays,
  dark when it has none. The PMJ's keys always glow a little, so there a key
  is lit when it has a hit to play and blinks while it plays.
- **In Design** the buttons play the hits of the cue you are viewing, over
  that cue, as a preview: machinery and hazards stay as they are. The game
  controller has to be armed there too.
- **They are named before you press.** While the game controller is armed the
  Run tab says **Hits ▸ hold RT: A H1 Ahhh · B H2 Stab**, with **(on)** by one
  that is playing; the footer's Pad chip says the same in fewer words when it
  has room, and the phone Run page shows it under its ARMED banner. The Run
  tab's own hit buttons say which key plays each. The voice says a hit's name
  as it starts.
- **On the X-Touch's Timeline mode** those four keys keep their Timeline jobs.
- **A key that takes turns.** A key given **Fire Hit ▸ The cue's hits in turn**
  plays H1, then H2, and round again. The hit button it plays next has an
  outline in GO's next colour, and its tip names the key; the X-Touch names
  it on its strip and display ([Show Tree mode](control-surfaces.md#show-tree-mode-audio-track), *Which hit goes next*).
- **Its printed labels** say **H1** to **H4** and **Show 1**, as the drawing does
  ([Labels](control-surfaces.md#key-labels)).

**They are part of each board's default layout**, beside its GO, Back and
STOP. See them on the board's drawing in **Control ▸ Control Surfaces… ▸
Boards**: the hit keys read **H1**, **H2**, **Show 1** and so on.

**Change one** by clicking its key on that drawing: **Fire Hit** lists the hits,
and any other job, or **No job**, frees the key. A hit is on one key of a board
at a time, so the key that had it is free. **All Hit Keys Back to Default**, at
the end of the same menu, puts them all back. Changes are saved with the show,
so the keys are the same on every computer. The game controller's buttons are
the same in every show.

**One more button for a hit:** right-click the hit ▸ **Assign to Control…**
and press a key on a board or the keyboard, or put it on a Virtual Console
button. On a hit button, what you put there by hand wins where it works, and
the hit button is back everywhere else. The game controller's own buttons
take no triggers.

**Two boards:** set one to **Busking** and it is yours to map as you like,
while the other runs the show. See [Show console or
Busking](control-surfaces.md#show-console-or-busking).

A show from an earlier 0.7 build with a hit put on RT opens with that taken
off: the hit has its own button now.

**In the other jobs of the controller** (Focus mode, Venue focus, Focus This
Cue and walking the show) RT is still *next* and plays no hit. While RT is held
for hits, the D-pad is the hits' and not the follow spot's.

Hardware check (needs a real pad): 1. A cue with two hits, Operate, arm (LB +
RB). Pull RT alone: nothing. 2. Hold RT, press B: the second hit, and its name
is spoken. Press A: the first. 3. Hold RT, press Y: a long buzz, nothing plays.
4. Hold LT and RT, press A: nothing plays, and the chip says to let one go. 5.
Disarm, hold RT and press A: "Not armed: hold LB and RB.", a long buzz. 6. Arm,
hold LB + RB + LT + RT: the emergency stop, no hit plays.

### DualSense extras: triggers and swipes

Two things a PlayStation DualSense adds to the Run role. Neither is needed:
everything has a button, and an Xbox pad simply has no triggers to feel.

- **Adaptive triggers.** While armed both triggers are firm: L2 is the
  safety and R2 fires the hit, so each takes a squeeze and a brush does
  neither. While walking, both
  triggers give a light click at the end of each pull, one click a cue
  stepped. The triggers go back to off when you disarm, leave the walk or
  the Run role, lose the pad, or quit.
- **Touchpad swipes.** One finger across the touchpad steps. One swipe is
  one step, and a swipe never fires a GO: it previews and selects.
  While walking: swipe **right / left** for the next / previous cue and
  **down / up** for the next / previous layer. In the Run map, not walking
  and not armed:
  down / up do nothing (the list is the Run tab's), and right / left start
  a walk from the next / previous cue (Design only; in Operate the cue
  moves with GO). Armed, a swipe does nothing. A second finger, a click, a slanted drag and a swipe too soon after
  the last do nothing.

While walking, one finger now swipes, so aiming with the touchpad needs LB
held (two fingers still zoom and focus).

decided (can change): swipes need no arm: they preview and walk, never GO.

### Switch roles: on the computer

Run / Tools is switched on the computer, with the Run tab's **Pad:**
button; the voice says which ("Run role. Hold LB and RB to arm." / "Run
role off."). The pad does not switch it. Holding **View + Menu** (Create +
Options) for a second does nothing to the role or the arm; the voice and
the footer's Pad chip say *Run / Tools is switched on the computer: the
Run tab's Pad: button* (in Tools too). In Tools, a tap of View + Menu
(let go before the second) is still Focus mode, on its release.

decided (board Q251, 2026-11-16): the pad's hold is gone because holding
Create + Options puts a wired PlayStation clone into its Xbox mode: the
pad drops off USB and comes back as another device, mid-show. (can
change: a Run / Tools switch as a step of the show, like a venue focus
cue, is a TODO candidate.)

decided (2026-11-14, the operator's rules): the bumpers are the mode only
(the arm a latch on the two of them, never a button held); the left
trigger is the one safety for GO, Back, Sub GO and Sub Back; the right
trigger is the armed hit; the pad has an emergency stop and no "stop the
list"; the pad never picks the list. A hold of 1 s is the role chord.

**No show trigger on a pad button** (board Q324). The pad's buttons and
triggers are its Run map, so **Assign to Control…** (and the emergency stop's
Learn) refuses one, naming what it does on the pad: *Channel 7 already does
Cross on the pad: GO with L2 held (the pad's Run map).* A trigger there
would fire on one press, without the arm and the safety. Hits have their own
buttons there, with RT held ([Hit buttons](#hit-buttons)); for a GO or Back on a button of its own, use
a MIDI or OSC control or a computer key ([Control
surfaces](control-surfaces.md#the-control-map)).

### Walk the show from the stage

Stand on stage with the controller in the Run role and press **Menu**
(Options): the pad walks the show. It is **Focus this cue** on the cue in
hand, with its own map for moving around, so you can look at each cue and
each layer where the audience will see it, fix what the pad can fix, and
tag the rest for later.

- **The cue in hand.** In Design, the cue picked in the Show Tree, else
  the list's standby cue. In Operate, the cue the list is running, and
  the walk [follows it](#in-operate-the-walk-follows-the-cue) as GO moves
  the list.
- **Focus This Cue** opens on the laptop, so whoever is there sees where
  you are.

While walking:

| Xbox | PlayStation | Does |
|---|---|---|
| RT / LT | R2 / L2 | next / previous cue. In Design it is previewed, never a GO |
| RB / tap LB | R1 / tap L1 | next / previous layer ("Layer 2 of 4: Movers, Blue.": its place, its name and the colour it plays). LB steps on its release, because it is also the modifier |
| hold LB + LT / RT | hold L1 + L2 / R2 | **level** of the walked layer, group or fixture, down / up. Pull harder to go faster. Let go of the trigger and the voice says the level ("Level 60%.") |
| hold LB + sticks | hold L1 + sticks | **the light itself**: turn the picked light on its target (below) |
| hold LB + A | hold L1 + Cross | keep the light itself |
| View | Create | **solo** the layer, or play the whole cue again |
| View + B | Create + Circle | undo the last keep or tag |
| tap Y | tap Triangle | the scope: layer, group, fixture (the bumpers then step groups or fixtures) |
| hold Y | hold Triangle | tag the cue **Needs work** (hold again to clear it) |
| Menu | Options | stop walking (back to the Run map) |

The sticks, the D-pad, A (keep), B (back to the cue), X, LS and RS do what
they do in [Focus this cue](refine.md). Position, zoom, focus, level, colour and gobo can be changed. Every keep
is one Show Tree step, so undo takes it back here or on the laptop.

#### Level

Hold LB and pull LT to bring the level down, RT to bring it up. A full
pull moves half the range a second. The change starts from what the cue
gives it, shows on the rig at once, and A keeps it in the cue as the
layer's own intensity (at Group or Fixture scope, an exception), the same
as a zoom or a colour. One level for the scope: a fan in the old
intensity is not kept.

#### Zero a light on its target

A light that is twisted on its mount misses its target in every cue that
aims it there. Fix it once, from the stage:

1. Walk to a cue that aims the light at a target (an Aim position).
2. Tap Y until the voice names the light (Fixture scope).
3. Hold LB and move the sticks until the beam sits on the target. The
   left stick is coarse, the right stick fine.
4. Still holding LB, press A to keep it.

This moves the light's own calibration, not the cue. Every cue that aims
it at a target uses the new aim. It goes where [Venue focus](focus-calls.md)
saves its corrections: into the venue that is applied, or into the show's
own calibration when no venue is. Keeping it is one Show Tree step, so
View + B (or undo on the laptop) puts the light back.

- Without LB the sticks still do what Focus this cue does. On a layer
  aimed at a target they are refused, and the voice says to pick the
  light and hold LB.
- At Layer or Group scope the light itself is refused ("Pick the light
  first"), and on a light this cue doesn't aim at a target too.
- B, or leaving the cue, puts a light not kept back where it was.
- **In Operate** it follows the quiet Refine rules: only while the cue
  runs. When GO moves on, it is refused, because nothing is sent.

- **Solo** plays only the walked layer and its exception layers, as the cue
  plays them. A light that a higher layer takes over stays dark. The solo
  follows you to the next layer and the next cue.
- **Needs work** marks the cue in the Show Tree. Say what needs doing in
  a [note from the stage](#a-note-from-the-stage), or write it in the
  cue's note on the laptop. See [Needs work](show-tree.md#needs-work).
- **Nothing is thrown away.** A cue step or Menu with a change not kept
  is refused, and the voice says to keep it (A) or go back (B) first.
- **In Operate** the walk follows the quiet Refine rules. Only the
  running cue can be walked, GO moves it (and the walk with it, below),
  nothing blinks or dims, and solo is refused. If the cue on stage was
  deleted (its light held until GO), there is no cue to walk: Menu says so, and that a cue has to play
  first. With nothing running, Menu says the same way round: a GO from
  the pad needs the arm and an armed pad does not walk, so GO on the
  laptop (or arm, GO and disarm), then press Menu.
- **No GO while walking**, and no arm. Menu first, then arm (hold LB + RB) and hold LT + A.
- A focus-call cue that is armed still takes Menu to begin its calls.
  When the laptop then asks "Still at *venue*?", **hold A** for a second
  to say yes, same room. A tap does nothing; another room is answered on
  the laptop or by voice.

#### In Operate the walk follows the cue

In Operate the walk is on the cue the list is running. When a GO moves
the list, from the laptop, a board or the phone, the walk goes with it:
Focus This Cue moves to the cue now running, on its first layer, and the
voice says it ("Cue 5, Ballad. Layer 1 of 3: Movers, Blue."). The walk
never sends a GO of its own.

- **A change not kept holds the walk.** It stays on its cue, sending
  nothing, and the voice and the Pad chip say: *Cue 5 is running. Keep
  the change here (A) or go back (B), then the walk follows.* A keeps the
  change in the cue it was made in, B lets it go. Either way the walk then
  goes to the cue that is running.
- **A cue with nothing to walk** (no layer on lights, a blackout) is
  waited past: the voice says so once, and the walk goes on with the next
  cue that has something.
- **The list stops**: the walk stays on its cue, sending nothing, and goes
  to the next cue that runs.
- **Into Operate while walking**: the walk goes to the cue the list is
  running.
- **A chord on its way is never cut off.** While you hold LB (a level or
  the light itself) or View, the walk waits; it goes to the running cue
  when you let go.

#### A note from the stage

Say what needs doing while you stand where the audience will see it. Open
the [Run page](gamepad-remote.md#a-note-from-the-walk) on your phone
before you walk. While the pad walks, the page shows **Walking cue** and
the cue's number and name, with a box for a note. Type the note, or tap
the microphone on the phone's keyboard and say it. Then press **NOTE**
(or Return).

- The note goes on the cue the pad is walking, as an open note in its
  Notes pane, so the cue is marked **Needs work**. The voice says *Note on
  cue 5 kept.* and the pad buzzes once.
- The note is about the cue the page showed. If a GO moved the walk on
  before you sent it, it is not kept, and the page says *The walk moved to
  cue 6: note not kept.* The text stays in the box: send it again if it
  is about the new cue.
- The note is the phone's, not the pad's: View + B on the pad does not
  take it back. The voice says *The last step is a note sent from the
  phone: take it back on the laptop.* Undo on the laptop does. In the
  Notes pane the note is by **Phone**.
- A note changes the show but no output, so it works with **Allow GO from
  the phone Run page** off. It needs a show PIN: set one in **Settings ▸
  Operate & PIN**, and type it on the phone when the page asks. Without one
  the box says *Set a show PIN (Settings ▸ Operate & PIN) to send notes.*
- One note a second from a phone, up to 500 characters each. With the pad
  not walking, the page says so and keeps nothing.

Everything above is on the buttons, the same on both kinds of pad. The
PlayStation touchpad adds [swipes](#dualsense-extras-triggers-and-swipes).

decided (can change): In Operate the walk follows the cue the list runs,
on its first layer; a change not kept holds it until A or B. A note from
the stage comes from the phone's Run page, not the pad (a pad has no
keyboard), and goes on the walked cue as an open note by Phone. It needs
a show PIN, set and given, not GO from the phone: a note changes no
output. The pad's View + B never takes back a phone's note.
decided (can change): Menu enters and leaves the walk. View solos, so the
undo moves to View + B. A tap of Y is still the scope and a hold tags.
Solo is for Design only. A cue with nothing to walk is passed over.
Hold LB is the modifier for level and for the light itself, so a tap of LB
steps back a layer when it is let go. The sticks without LB stay the cue's.
The light itself works on one light at a time, at Fixture scope.

### Check it on a real pad

A morning check of Pad Run on each pad you will use: an Xbox One pad, a
PS4 DualShock 4 and a PS5 DualSense, one after the other in one sitting.

**Before you start.** Open a show with:

- a main cue list of at least three cues, and a second cue list (so the
  Run tab shows its list box);
- a [scoped hit](show-tree.md) under the main list's first cue;
- a [focus-call cue](focus-calls.md) at the top of a third list (Pre-show).

Put the show in **Operate**, turn the voice on, and set the Run tab's
button to **Pad: Run**. Connect one pad at a time, and check that
**Control ▸ Control Surfaces…** lists it under **Game Controllers** (a line named after it, its page saying
*Game Controller, Connected*).

**For each pad**, in this order (Xbox name first, PlayStation second):

1. Press **A** (Cross), then hold **LT** (L2) and press A. *Expected:*
   nothing plays either time; the footer's Pad chip reads **Pad: Run · Not
   armed: hold LB and RB.** (L1 and R1 on a PlayStation pad) for a few
   seconds, and the voice says it.
2. Hold **LB** (L1) alone for two seconds, then **RB** (R1) alone.
   *Expected:* nothing. Now hold **LB + RB** together for half a second.
   *Expected:* two short buzzes; the Run tab's button and the footer's Pad
   chip say **Pad: ARMED** in orange, the Run tab has an orange frame, and
   on a PlayStation pad the light bar turns orange. Let go of both: all of
   it stays.
3. Press **A** alone. *Expected:* nothing plays; the Pad chip says **GO is
   LT held and A.** Hold **LT** (L2) and press **A** (Cross). *Expected:*
   the main list goes to its first cue; a short buzz; on a PlayStation pad
   the light bar goes green, blinks green and orange while the cue fades,
   then is steady orange.
4. Hold LT + **A**, then LT + **B** (Circle). *Expected:* GO moves to the
   second cue, Back returns to the first; a short buzz each.
5. Hold LT + **X** (Square). *Expected:* Sub GO runs the cue's next
   sub-cue; with none, a long buzz and the voice says there was nothing
   to play. LT + **Y** (Triangle): Sub Back.
6. Armed, press every button once and hold each for two seconds, one at a
   time: A, B, X, Y, LB, RB, LT, the D-pad, LS, RS, Menu, View, the Xbox
   (PS) button. *Expected:* **Pad: ARMED** the whole time, on the button,
   the frame and the chip; nothing plays and nothing stops.
7. GO the main list's first cue again (LT + A), then hold **RT** (R2) and
   press **A**. *Expected:* the cue's H1 plays and the voice says its name;
   let go of A and it ends in its own time. RT alone does nothing. Still
   armed.
8. Hold **LB + RB** for half a second. *Expected:* one long buzz; **Pad:
   Run**; the frame and the orange are gone everywhere; the light bar goes
   back to its own colour. Look at all four edges of the Run tab: **the
   frame round the Run tab disappears at the same moment** as the button
   and the chip change, with no orange line left at any edge (and none
   left after you move the mouse over it or switch tabs and back). Do the
   same after the emergency stop's red (step 9, then disarm) and after a
   venue focus's blue ends.
9. Arm again. Press and hold all four: **LB + RB + LT + RT** (the bumpers
   first). *Expected:* everything stops; three long buzzes; the button,
   the frame, the chip and the light bar are red, **Pad: STOPPED**. LT + A
   does nothing. Arm again (LB + RB): orange, and LT + A plays.
10. On the laptop, pick the Pre-show list in the Run tab's list box.
    Press RS: the voice names Pre-show. Hold LT + A.
    *Expected:* the focus-call cue arms ("Venue focus ready. Hold LT and
    press Menu to begin."); nothing steps. The Run tab says *waiting for
    the controller*.
11. Still armed, press **Menu** alone. *Expected:* nothing starts; the
    Pad chip says *LT + Menu starts the venue focus*. Disarm (LB + RB)
    and hold **LT** and press **Menu**. *Expected:* refused: *Not armed.
    To start the venue focus, hold LB and RB to arm, then LT + Menu.* Arm
    again and hold **LT** and press **Menu**. *Expected:* the calls
    begin, **Pad: FOCUS** in blue on the button, the frame, the chip and
    the light bar, and the laptop asks "Still at *venue*?" with the voice
    saying to hold A. Tap A once. *Expected:* nothing is answered. Hold
    **A** (Cross) for a second. *Expected:* a short buzz, "Still at
    *venue*.", and the first call begins. (With no venue applied, answer
    on the laptop.) In FOCUS, press LT + A: nothing plays. Hold LT and
    press Menu to finish: **Pad: ARMED** again, and the list is still on
    the focus cue (*Venue focus done: LT + A for the next cue*).
12. Arm, then hold **View + Menu** (Create + Options) for two seconds.
    *Expected:* still **Pad: ARMED**; the chip and the voice say *Run /
    Tools is switched on the computer: the Run tab's Pad: button*. On a
    wired PlayStation clone: the pad stays connected (no new device in
    the Controller Test, its light and buzz still work). Disarm. Click the
    Run tab's **Pad:** button: **Pad: Tools**; hold View + Menu again:
    still Tools, the chip shows the same words. Tap View + Menu (let go
    at once): Focus mode opens. Close it, click **Pad:** for Run.
13. On a wired PlayStation clone, tap View + Menu (Create + Options) ten
    times in Tools. *Expected:* Focus mode each time, and the pad never
    drops off USB. If it does, note how long the tap was.
14. In Run, not armed, press every button once, then hold each for two
    seconds, as in step 6. *Expected:* never armed, and the Run tab's
    button never reads **Pad: Tools**: nothing on the pad leaves Run.
    (Menu walks: Menu again comes back.)
15. Arm, then unplug the pad (or switch it off). *Expected:* **Pad: Run**
    and the chip says **Disarmed: the controller went away.** Plug it in:
    still not armed.
16. Save the show with Pre-show picked in the Run tab's list box, close it and
    open it again. *Expected:* the Run tab plays Pre-show, and armed, LT +
    A GOes it.

**Walking in Operate, once, on any one pad** (with a phone for the note):

1. On the laptop, in the Show Tree, drop a colour palette (for example
   **Blue**, from the Library's palettes) on the first layer of the main
   list's cue 2. In **Settings ▸ Operate & PIN** set a PIN (for example
   **4321**) and leave **Allow GO from the phone Run page** off (a note
   does not need it). On a phone, open the Run page (the QR code beside
   **Open:** in **Connections ▸ Devices ▸ Show control & sync ▸ Web
   access**) and type the PIN when the page asks. Put the show in
   **Operate**, the pad in **Pad: Run**, not armed.
2. On the laptop press **⌘↩** (GO) so the main list plays cue 1. On the
   pad press **Menu** (Options). *Expected:* **Pad: Walk** on the Run tab's
   button and the footer's Pad chip; the voice says cue 1 and "Layer 1
   of …"; Focus This Cue opens on the laptop on cue 1. The phone's Run
   page shows **Walking cue 1** with a note box and a **NOTE** button.
3. On the laptop press **⌘↩** (GO). *Expected:* the list plays cue 2 and
   the walk goes with it: the voice says "Cue 2, … Layer 1 of …: …,
   Blue.", Focus This Cue shows cue 2, the phone shows **Walking cue 2**.
   The pad stays **Pad: Walk** and sent nothing.
4. On the pad hold **LB** (L1) and pull **RT** (R2) a little, then let go
   of both. *Expected:* the walked layer gets brighter, and the voice says
   the level. Do not press A. On the laptop press **⌘↩** (GO).
   *Expected:* the list plays cue 3, but the walk stays on cue 2: one
   long buzz, and the voice and the Pad chip say *Cue 3 is running. Keep
   the change here (A) or go back (B), then the walk follows.* Press **B**
   (Circle). *Expected:* the change goes, and the walk goes to cue 3 (the
   voice says cue 3), or, if cue 3 has no layer on lights, the voice says
   *Cue 3 has nothing to walk: the walk waits for the next cue.*
5. On the phone, type **test note** in the note box and tap **NOTE**.
   *Expected:* the page says *Note kept on the cue.*; the pad buzzes once;
   the voice says *Note on cue … kept.*; on the laptop the walked cue is
   marked **Needs work** in the Show Tree, and its Notes pane has *test
   note*. Now tap the microphone on the phone's keyboard, say **fronts
   too hot**, and tap **NOTE**. *Expected:* the same, with the words you
   said.
6. On the phone type **late note** in the box but do not tap NOTE yet.
   On the laptop press **⌘↩** (GO). *Expected:* the walk goes to the next
   cue (the voice says it, the phone shows the new **Walking cue**). Now
   tap **NOTE**. *Expected:* the page says *The walk moved to cue …: note
   not kept.*, *late note* is still in the box, and neither cue's Notes
   pane has it.
7. On the pad hold **LB** (L1) and keep holding it. On the laptop press
   **⌘↩** (GO). *Expected:* the walk stays where it is while LB is held.
   Let go of LB. *Expected:* the walk goes to the cue now running (the
   voice says it), with no layer step.
8. On the pad hold **View** (Create) and press **B** (Circle).
   *Expected:* one long buzz and the voice says *The last step is a note
   sent from the phone: take it back on the laptop.*; the notes stay. On
   the laptop, in the Show Tree, undo (**⌘Z**). *Expected:* the last note
   is gone from the Notes pane.
9. On the pad press **Menu** (Options). *Expected:* the voice says *Walk
   off. Run role.*; **Pad: Run**; the note box is gone from the phone.

**What differs by pad:**

- **Xbox One / Series on a Mac:** no light bar, so steps 2, 3, 8 and 9 are
  checked on the Run tab's button and frame and by the buzz. Before step 1, open
  its test (**Control ▸ Control Surfaces…**, the pad's page, **Test
  This Controller**): the pad is listed once (USB: "read via
  GameController framework" or "Xbox USB report (GIP)"). macOS also makes
  a copy of the pad called **GamePad-1** (Microsoft 045E:028E) for other
  apps; it must not be in the list, and no input slot may point at it.
  Press A, B, X and Y one at a time in the test: each lights its own
  box, and D-pad Up lights only D-pad Up.
- **PS4 DualShock 4:** watch the light bar and the buzz: neither has been
  checked on a real pad yet. No adaptive triggers.
- **PS5 DualSense:** as the DualShock 4, plus: both triggers are firm while
  armed, and both click once a pull while walking (see
  [DualSense extras](#dualsense-extras-triggers-and-swipes)).

Write down any step that did not give its expected result, with the pad
and how it was connected (USB or Bluetooth).

## Sub-cues

A cue can have cues inside it: cue 4 brings up a look, and **4.1, 4.2,
4.3** step through changes within it on a second button, **Sub GO**, while
GO still goes on to cue 5.

- **Making one.** Use a chase as a step of the cue list (drag it in like any
  function). Its steps are that cue's sub-cues. In the chaser editor the
  step gets a disclosure triangle: open it to see the steps under it,
  numbered, with their fades and holds. They're read-only there —
  right-click → **Edit Chase…** (or double-click one) opens that chase to
  change them. The chase can still be used anywhere else.
- **Sub-cues column.** On the chase step: **Own timing** (the default, and
  what every older show has) runs the chase on by itself, as ever.
  **Sub GO** holds each of its steps until a Sub GO.
- **Playing.** GO into cue 4 plays its first sub-cue (past skipped ones)
  and holds there (a Show Tree cue's sub-cues differ: GO plays the cue's
  own look first, [Sub-cues](show-tree.md#sub-cues)) — the chase's own holds aren't counted. **Sub GO** plays
  the next sub-cue with its own fade; **Sub Back** the one before. At the
  last (or first) one they do nothing. **GO** goes on to cue 5 whatever
  sub-cues are left, and **Back** to cue 3; the chase stops either way, as
  it would. If cue 4 has a hold of its own, it follows on to 5 when that
  runs out. A chase set to **GO on the beat** holds a Sub GO for the beat
  too.
- **Numbering.** A sub-cue is its cue's number, a dot, an S and its place
  in the chase — 4.S1, 4.S2… (grey, in the editor) — unless the step has a cue
  number of its own in that chase, which it keeps.
- **Where you see them.** The Virtual Console cue list shows the same
  nesting, with the sub-cue playing highlighted under its cue; a cue list
  with a Sub GO step gets **Sub GO** and **Sub Back** buttons, and clicking
  a sub-cue plays it (its cue first, if that isn't the one playing). The
  footer reads **Sub: 4.S2 · Next: 5** while sub-cues are left, or
  **Sub: (end of 4)**; its menu has Sub GO and Sub Back.
- **Keys.** **Sub GO** is ⌥⌘↩ and **Sub Back** ⌥⌘⇧↩ (Ctrl+Alt+Enter and
  Ctrl+Alt+Shift+Enter), in every window, on the main cue list — beside GO
  ⌘↩ — and in **Control** → Sub GO / Sub Back (Main Cue List).

One level only: a sub-cue's own chase steps run on their own timing.

- **In the Show Tree,** sub-cues are made in the tree (+ Sub-cue) and can
  **auto-follow**: see [Sub-cues](show-tree.md#sub-cues).
- **The current production.** With Show Tree productions, a command with no
  list goes to the **current production's** main list — the same list
  GO (⌘↩) and the Run tab play. See
  [Productions](show-tree.md#productions) and
  [The Run tab](show-tree.md#the-run-tab).

### Sub-cues from QLab

- **By number.** `/cue/4.2/go`, `/go 4.2` and MSC GO 4.2 play sub-cue
  4.S2 — cue 4 first, if another cue is playing or the list is stopped. A
  main cue numbered "4.2" of its own wins; otherwise "4.2" is sub-cue 4.S2.
  Digits and dots are all MSC can send. `/go 4.S2` works too, and is only
  the sub-cue. What this console sends out has the plain number, 4.2.
- **Sub GO and Sub Back** over OSC: `/subgo` and `/subback` (send them from
  a QLab Network cue). They step the cue playing, as ⌥⌘↩ does; an
  argument is ignored. MSC has no Sub GO command — send a numbered GO
  (GO 4.2) instead.
- **LOAD 4.2** (`/cue/4.2/load`, MSC LOAD) puts the sub-cue on standby:
  **Next:** in the footer and in the cue list shows it — "Next: 4.S2 —
  Wash" — and the next GO plays it. The Run tab loads a sub-cue too.
- **STOP 4.2** stops the list only when 4.S2 is the sub-cue playing.
- When Sub GO can't, **Connections → Devices → Show control & sync** says why:
  "cue 1 has no sub-cues on Sub GO", "end of 4", "4 is at its first
  sub-cue".

## What a command does

| Command | What happens |
|---|---|
| **GO** | With a cue: that cue (or sub-cue, 4.2). Without: the cue on standby (LOAD) if there is one, else the next not skipped. If the list isn't playing: the cue it stopped on, or the first if it hasn't been stopped partway. Starts the list if it's stopped. A chase set to **GO on the beat** still waits for its beat. |
| **LOAD** | Puts a cue on standby: the next GO without a cue goes there. Nothing changes on stage. One loaded in Design or Rehearsal (a click on a cue in Run) is let go of on entering Operate (0.7): a show starts at its first cue. |
| **STOP** | Stops the list in place: the next GO brings the same cue back. With a cue, only if that cue is the one playing. |
| **BACK** | The cue before the one playing (past skipped ones). |
| **SUB GO** / **SUB BACK** | The next / previous [sub-cue](#sub-cues) of the cue playing; nothing at the ends. |
| **PAUSE** / **RESUME** | Holds the list where it is, and carries on. |
| **RESET** | Stops the list and forgets what's on standby and where it stopped: GO starts at the first cue. |
| **ALL OFF** | Stops everything that's running — the panic button. |

## After a crash

If qlcconsole stops in the middle of a show without closing it — a crash,
a force-quit, the battery or the power — open the same show again (with
**Open the last show** in Settings ▸ qlcconsole it opens by itself)
and switch to **Operate**. The **Run** tab says where the show was:

> The show was at cue 2.3.1 (Main) when it stopped. Load it?

- **Load as Standby** LOADs that cue: it waits on **▷ STANDBY**, nothing
  plays and the stage stays as it is. The next **GO** (the button, Space,
  ⌘↩, the pad) plays it, and the show goes on from there.
- **Dismiss** forgets it: GO starts from the cue on standby as usual.
- A GO before either (starting again from the top, say) takes the offer
  away: it would undo what you just did.
- Several lists running (Main and a parallel list) are named together,
  and **Load as Standby** LOADs each of them.
- It is the cue, not how far through its [sub-cues](#sub-cues) it had
  got: GO plays the cue as GO from the cue before would (its first
  sub-cue), then **Sub GO** on to where you were.

On another tab, a line above the tabs says the same, with **Go to Run**.

Nothing is ever played by itself: the offer only LOADs, and only from the
Run tab. The pad and the phone's Run page don't show it or accept it — once
it is loaded they show the cue on standby like any other.

It is offered only when the app ended without closing the show, and only
in Operate. After a normal quit, **File ▸ New** or opening another show
there is nothing to offer. A cue deleted since (an older copy of the show,
an edit) is never loaded, even when another cue has its number now: the
Run tab says *…but that cue is no longer in the show: nothing to load.*

What it keeps: on each GO, Back, Stop, Reset and All Off in Operate (never
per frame), the show's file and the cue each list is on, in
`resume-cue.json` in your user folder (beside the untitled show's autosave;
`~/Library/Application Support/qlcconsole` on a Mac). Never in the show
file. A show that has never been saved isn't kept: it has no file to find
it by. A recovered autosave of the show counts as the show: open it with
**Recover** and the offer follows.

## OSC — QLab's Network cue

1. **Connections → Devices → OSC in**: tick **Listen for OSC
   cue commands** and pick a port (53100 by default). It's off until you
   turn it on, because anyone on the network could fire a cue. It takes
   effect at once, and the page shows this computer's address to send to.
2. In QLab, point a network patch at that address and port. If QLab runs on
   the same computer, use 127.0.0.1 — and a port other than 53000 and
   53001, which QLab uses itself.
3. Add a **Network cue** with an OSC message:

| Message | Does |
|---|---|
| `/go` | GO the next cue (or the one on standby) |
| `/go 12.5`, `/go/12.5` | GO cue 12.5 |
| `/cue/12.5/start`, `/cue/12.5/go` | GO cue 12.5 |
| `/cue/12.5/load`, `/load 12.5` | LOAD cue 12.5 |
| `/cue/12.5/stop` | STOP, if cue 12.5 is playing |
| `/go 4.2`, `/cue/4.2/go` | GO sub-cue 4.S2 (cue 4 first if need be) |
| `/subgo`, `/subback` | Sub GO, Sub Back in the cue playing |
| `/stop`, `/pause`, `/resume`, `/reset`, `/back` | as named |
| `/subgo`, `/subback` | SUB GO / SUB BACK |
| `/go 4.2`, `/load 4.2` | a sub-cue by its number: GO it (its cue first), or LOAD it |
| `/panic`, `/alloff` | ALL OFF |

Put `/list/2` in front for cue list 2 (`/list/2/cue/5/start`), and
`/qlcconsole` in front of either if you like (`/qlcconsole/go`). A cue
given as an argument can be a number or text; a float is read to the
digits it holds (4.2, not 4.199999809).

## MIDI Show Control — QLab's MIDI cue

> **Windows** (since 0.7): MIDI Show Control in and MIDI timecode in work as
> on a Mac. QLab on a Mac reaches a Windows computer over network MIDI
> (rtpMIDI) or a USB MIDI interface; on one Windows computer, a loopback
> port (loopMIDI) carries it between programs.

1. **Connections**: patch the MIDI port QLab sends on as an **input** of any
   universe (the same as for MIDI timecode).
2. **Connections → Devices → MIDI Show Control in**: **Answer
   MIDI Show Control** is on; set the **device** number QLab sends to (1 by
   default). A message to the all-call device (127) is always answered.
   **Listen on** is **All MIDI inputs** (the default) or the one port QLab
   sends on. The choice names the port, not a universe, and belongs to
   this computer, so it holds for every show. Under it the page says where
   MSC can come in — the universes with that input patched — or, if the
   chosen port isn't patched in this show, says so in red: MSC isn't
   answered then (it doesn't quietly fall back to every input). **Patch a
   MIDI input…** goes to where inputs are patched.
3. In QLab, a **MIDI cue** sending MSC with the command format **Lighting**
   (or Moving Lights, or All Types), the command, and the cue number — and
   the cue list, for a list other than the main one.

MSC's **STOP** holds the cue in progress and **RESUME** carries it on, so in
qlcconsole they are PAUSE and RESUME; **GO_OFF** stops the list. GO, LOAD,
ALL_OFF, RESET and TIMED_GO (as GO) are answered too.

## QLab out — sending a GO on

The other direction: when a cue goes on stage from this console (⌘↩, the
Run tab, the footer, the Virtual Console, a controller), qlcconsole can
send it on to QLab, a sound desk or anything else that listens. It is off
until you turn it on, and it is **this show's** setting, saved with the
show: **Connections → Devices → Show control & sync**, **QLab out**.

- **Send OSC to** a host and port (QLab listens on 53000). The address is
  `/cue/{cue}/start` by default, `{cue}` being the cue number that went, so
  QLab starts the cue with the same number; `/go` sends QLab's own GO
  instead. It leaves from the OSC plugin's output on the network the host
  is on (or the interface you pick under **From**). No new socket and no
  patching needed.
- **Send MIDI Show Control GO to device** *n* on a MIDI output: MSC GO,
  lighting format, with the cue number (`4`, `12.5`, `4.2`), through the
  MIDI plugin's output you pick under **On**.
- **Send** every cue, or only cues with a cue number of their own (set in
  the cue list, or by Renumber). A cue without one is then left out; with
  every cue, its position is its number.

Only a GO that actually puts a cue on stage sends: a GO that finds no such
cue or list sends nothing, and neither does a preview or a Blind edit. A real
GO while Blind is on does send: Blind hides edits from the stage, not a GO.
(A Teaching show can hold show control out, or hold it in Blind; see
[Teaching mode](teaching.md#instructor-settings).)
A command that came in by OSC or MSC is not sent back out, so QLab and
qlcconsole can't GO each other in a loop. **Last sent** on the page shows
what went. Back, Stop and the like are not sent (decided: GO only, can
change).

## Stream Deck (Companion)

Bitfocus Companion can drive a show from a Stream Deck, a Stream Deck +
(with its four dials and touch strip) or any Companion surface, and put the
current and next cue on the keys. The module is `companion-module-qlcconsole`
in the repository's `tools/companion-module/` folder. It talks to the same
web access socket as the phone [Run page](other-improvements.md#the-run-page-phone-and-tablet),
so there is nothing new to switch on in qlcconsole and the same safety rules
apply.

### Set it up

1. In qlcconsole: **Settings ▸ Web Pages**, tick **Start web pages with this
   show** and set **Every page opens on** to **The show's network only**
   (Companion on the same computer needs only the tick).
2. **Settings ▸ Crew & Phones**, tick **Allow GO from the phone Run page**.
   This is off in every show until you do. If the show has a PIN, you give it
   to Companion in the connection's settings.
3. In Companion, **Settings ▸ Developer modules path**: the `tools` folder's
   `companion-module` directory (run `npm install` in it once). Add a
   connection of type **qlcconsole**, enter the computer's address and the
   port (9999).
4. Presets: **Run the show** (GO showing the next cue, Back, Stop, **ALL OFF
   (hold 1 s)**, Sub GO, Hold, Blackout, now/mode displays), **Hits** and **Dials**. Drag them onto
   keys or dials.

It is for the show network: web access is plain http, so keep it off a
shared network. A web access with logins (**-wa**) is not supported by the
module (decided: can change); use it with the show's PIN instead.

### What the keys and dials do

- **GO, Back, Stop, Sub GO, Hold/Resume, GO a cue** (a cue number on the
  main list or a numbered list) are run commands by the web route, so a GO
  holds the Design previews exactly as from the keys. Refused while **Allow
  GO** is off, and -- all but **Stop** -- until the PIN is given. **Stop**
  needs no PIN: a locked Companion or phone can always stop the list.
- **Hits.** A key fires the hit as a Virtual Console button does: only a hit
  that is armed, the **narrowest** armed place wins, and only in Operate;
  press again to let it go. A hit still on when its place ends (GO moves on)
  lets go over its **Fade out**, a relay's or a curtain's too; one left on
  some other way can still be let go from its key. There are 32 numbered hit keys and one that
  fires "the armed hit". A key lights red while its hit is on and blue
  while it is armed.
- **ALL OFF** (the **ALL OFF (hold 1 s)** key) stops everything, in any mode,
  even with Allow GO off, and needs no PIN (Companion without the PIN, or
  with a wrong one, still stops the show). It
  needs the key held for one second so a brush does not stop the show, and it
  is on no dial. See [Control surfaces](control-surfaces.md#the-emergency-stop).
- **Blackout** toggles, and shows red while it is on.
- **Dials.** Turn a **group master** dial to move it (5 percent a click, set
  in the connection), press it to go to full, press again to go to 0. The
  **Grand Master** dial is the same. The touch strip shows the name, the
  level and a level bar. Fast spins are added up in the module and sent as
  one message, and the level is held between 0 and 100.
- **Walk the cues dial.** Turning puts the next or previous cue on standby,
  without playing it (the footer's *Next:* and the key show it). **Pressing
  GOes only while the dial is armed**, that is within five seconds of a turn,
  so a knock on the dial does not GO the show. It follows the same Allow GO
  and PIN rules.

### What the keys show

The current and next cue (number and name), the list, production and song
section, Design or Operate, whether remote control is allowed, blackout,
the Grand Master and each group master's level, and each hit's on and armed
state, as Companion variables (`$(qlcconsole:next_num)`,
`$(qlcconsole:next_name)`, `master_1_level`, `hit_1_name`...) and as
feedbacks that colour a key.

### The socket (for other tools)

The module sends one text per command to `ws://host:9999/qlcplusWS`, after
`QLC+RUN|hello` (and `QLC+RUN|pin|…` when the show has a PIN); it hears
`RUN|state|{json}` on every change and `RUN|ack|word|answer` to each
command (`ok`, `nothing`, `refused`, `needpin`, `design`). The words are
`go[|cue[|list]]`, `back`, `stop`, `subgo`, `subback`, `pause`, `resume`,
`standby|next|prev` (a LOAD, no GO), `hit[|id]`, `blackout|on|off|toggle`,
`grand|percent`, `master|group|percent`, `nudge|grand|delta` and
`nudge|master|group|delta` (a signed percent added to the level now, held to
0..100).

decided (can change): nudging the selected layer's dimmer from a dial is not
built; web access has no selection to act on (it lives in the Build tab), and
Design edits are not remote-controlled.

## Live inputs: levels from the mixer

A **live input** is a number another app sends while the show runs, such as
how loud each microphone is. An effect uses it by name:
[Voices](effects.md#voices) lights whoever is singing. A live input never
fires a cue, and it never reaches a hazard, a relay, a curtain or a laser.

They are in **Connections ▸ Devices ▸ Show control & sync ▸ Live inputs**:

![The Live inputs page: four singers in the list, each with whose mic it is, a level and when it was heard, and two more arriving that are not in the list yet](../images/connections-live-inputs.png)

1. Tick **Listen on port** (1). It is off until you do, and it is this
   computer's own setting. If the mixer's app runs on another computer, pick
   the network it is on under **From**; anything from another network is not
   read. The line under it says where the other app sends to.
2. In the mixer's app, turn on sending. In StudioLive MIDI Controller, open its
   Preferences window and tick **Send input levels to a lighting app (OSC)**,
   with the address and port from step 1.
3. What arrives shows up at the bottom, under **Heard now, not in the list**.
   Pick rows and **Add**, or **Add All** (2). The names come from the mixer.
4. **Whose Mic** (3) says whose it is. A [person on the
   plot](stage-targets.md) with the same name as the channel gets it by
   itself. The same choice is in the person's own **Edit Target** window,
   under **Mic**. One person can have two, and two people can share one.

**Hold to Try** is for when there is no mixer in the room: while you hold it,
everything that uses that input is as if it were loud. Only in Design.

**Edit…** has the row's name (whoever uses it follows a new one), its OSC
address, which numbers mean nothing and full, and what it does once nothing
has been heard for 2 seconds: fall to nothing, or stay where it was.

The list is saved with the show, at most 128 rows. What was heard is not.

If people in the show have a mic and nothing is heard, the footer says so.

**From another app**: send one OSC message for each input, over and over, at
least once a second: any address, a number first (type `f`, `d` or `i`), and
if you like its name after it as text, such as `/studiolive/line/5 0.82
"Elphaba"`. Bundles are read too. An OSC message to **OSC in**'s port is a
cue command; one to this port never is.

## Checking the hookup

**Connections → Devices → Show control & sync** says whether OSC is listening —
green, or in red why it can't, such as "Can't listen for OSC on port 53100"
when another program has the port (pick another) — and, for OSC and MSC
each, the **last command** that arrived, when, and what came of it: "GO
cue 12.5 — Main", or why not: "no such cue in Main", "no main cue list
(mark one in its chaser)". An OSC message that isn't a cue command shows
its address ("/qlab/hello — not a cue command"), so a typo in QLab shows
up too; an MSC command says which universe's input it came in on. Fire a
cue from QLab and look there first.

The same page's **MIDI timecode** section picks which universe's input
timecode is taken from: MTC on a MIDI input, or Art-Net TimeCode on an
Art-Net input, or LTC played into the audio input (see
[Following timecode](shows.md#following-timecode)) (the same choice as the footer's **MTC** chip) and
saves that choice with the show (it's a universe of the show's patch; a
show that names a universe it doesn't have follows any; with two coming in
at once it stays with the one that was rolling until that one stops), and shows the
code as it arrives with its **sync health**: healthy, usable or
unstable, from how fast it runs against real time, its jitter and how
often it updates.

When the music runs from a DAW session, time the cues from their song
sections: a section's start moves its cues with it, Logic's markers (from an
exported MIDI file) or a tap per section set the starts, and **ripple** /
**stretch** shift everything after a cut. See [Song sections on the
timecode](show-tree.md#song-sections-on-the-timecode).

The page's **Web access** section has the addresses to open, the Run page's
QR code, and how it stands. **Web Pages in Settings…** goes to where it is
turned on, **[Settings ▸ Web Pages](settings.md#web-pages)**: the web server (the
Virtual Console in a browser) then starts whenever this show opens, on the
port you pick; see
[Web access saved with the show](other-improvements.md#web-access-saved-with-the-show).
**Every page opens on** says who can reach it; **The show's network, else
all** answers on the show network only whenever this
computer is on it and on every network while it is not. **Status** says
which in words, such as *Reachable from the show network only
(172.18.2.0/24)* or *No show network: reachable from every network, for
testing*.

## Crew calls

The stage manager calls more than the lights: the house curtain, the house
lights, a follow spot, the fly rail. Each of those is a **crew station**,
and its operator gets the calls on their own phone, beside the console's
cue list.

**Name the stations.** **Settings ▸ Crew & Phones ▸ Edit…**: type a name
(**House**, **Fly rail**, **Spot 1**) and **Add**: the station is in the
show at once and its QR shows beside the list with the address it opens.
Adding one starts web access if it is off, as the spotters' phones do:
the show network only whenever this computer is on it, every network (for
testing) while it is not; **Start Web Access** is there too. The tab says
which: *Reachable from the show network only (172.18.2.0/24)* or *No show
network: reachable from every network, for testing*. A crew phone that
joined from another network is closed when the show network appears: scan
the QR again on the show network. **Rename**,
**Remove** and **New QR** (a lost card) are under it; New QR works at once
(the old card stops working), Rename and Remove wait for **OK** or
**Apply**. **Add**, **New QR** and the crew PIN are each their own step:
**⌘Z** takes back the last, **Cancel** every one, and a phone that paired
meanwhile is let go.

The list's last row is the **stage manager's**: its QR opens [every call as it
comes up](#the-stage-managers-view).

**Print Sheets…** makes a page for each phone user: see [A sheet for each
phone user](#a-sheet-for-each-phone-user).

**The phones' network.** **Settings ▸ Web Pages ▸ Phones join** says which
network the crew's and spotters' phones are on. It lists this computer's
network interfaces with their address (*en7, 10.20.0.1*), after
**Automatic (the show's network)**, which is what a show has until you pick
one: the show network when this computer is on it, else every network. The
Crew and Hazards tabs say which it is. Pick the crew network:

- the crew and spotter pages answer on this computer's address there, and
  every crew and spotter QR, its caption and the printed sheets use that address;
- a phone on the crew network gets the **crew, stage manager's and spotter
  pages only**:
  the Virtual Console, the Run page and the rest stay where web access's
  reach puts them (the show network, or this computer alone);
- the show saves the **subnet** (10.20.0.0/24), not the interface's name:
  opened on another computer it finds whichever interface is on that
  subnet;
- the Hazards tab uses the same setting and says where it is set; it has
  no picker of its own while a network is picked.
- with **The show's network only** (or **The show's network, else all**) and this
  computer not on the show network but on the crew network, web access
  now starts on the crew network's address alone, for the phone pages;
  the console's own pages are then for this computer only. It never
  opens to every network for the crew;
- with **Automatic** and this computer not on the show network, web
  access answers on every network for testing, and then every phone gets
  every page, the console's too: the Crew tab says so in amber. Pick a
  phones' network to keep the crew's phones to their pages;
- a network that overlaps the show network (10.0.0.0/8 around a rig on
  10.1.2.0/24) cannot be picked: every console page from it would become
  a phone page. The picker greys it, and if the show network grows into
  the crew network later, the crew network is not used (said on both
  tabs and in Show Review) until you pick one apart from it;
- a PIN typed on a phone on the crew network (a spotter's show PIN, a
  crew page's crew PIN) has its own count of wrong tries, apart from the
  console's and the show network's, so it never locks the operator or the
  crew phones on the show network out. Five wrong from one phone lock that
  phone out for 30 seconds; five wrong from the crew network within a
  minute, or more than twenty within ten minutes (slow guessing from many
  addresses), make new phones there wait 30 seconds. Each lockout doubles
  the next (up to 16 minutes), and a quiet ten minutes resets them. A
  phone paired by its card (the spotter's or station's QR) that has given
  the right PIN during the show is still heard while the network waits --
  known by its card, never by its address -- and a phone already let in
  stays in: no lockout takes a spotter's hold, arm or **KILL** away. A
  spotter's phone paired by its QR can **KILL** before it has given the PIN
  at all, lockout or not (board Q443 A). When the crew
  network locks, the footer and Show Status say *Wrong PINs from the crew
  network* until it ends: if it is not your crew, change the PIN.

If this computer is not on that network (another computer, a cable out),
the Crew and Hazards tabs and the footer say so in red: *The crew network
10.20.0.0/24 is not on this computer*. No QR is drawn for an address no
phone can reach, and the spotters' phones fail safe as they do whenever
the link goes. Plug the crew network in and the QRs come back within a
couple of seconds. Pick **Automatic** to go back to how it was.

#### Setting up a crew network

A crew network is a Wi-Fi of its own for the crew's and spotters' phones,
apart from the house Wi-Fi and the rig:

1. **Its own SSID on its own VLAN**, carried to the show computer, with
   **no gateway and no internet**. A phone that finds no internet may ask
   to switch networks: tell it to stay connected.
2. **A static address on the show computer's crew interface** (for
   example 10.20.0.1/24, no router set). The printed QR cards hold that
   address; a changing address breaks every card.
3. **DHCP from the switch or the access point, not from the show
   computer**, for the phones' addresses (10.20.0.100 upward, no gateway,
   no DNS needed).
4. **Client isolation on the SSID**, so the phones reach the show computer
   and not each other.
5. **Ideally a separate network port from Art-Net / sACN**: phone traffic
   never shares the rig's wire, and unplugging one never takes the other.

Then pick that interface in **Settings ▸ Web Pages ▸ Phones join**, type the
Wi-Fi's name and password in **Settings ▸ Network ▸ Phones' Wi-Fi** (a button
under the pick goes there), and print the cards: each then has a code that
joins the Wi-Fi beside the one that opens the page.

**The crew PIN** is the crew's own: **Set Crew PIN…** on the Crew tab (4 to
8 digits, typed twice). A phone sees nothing of the show until it is given;
with none set the tab says *Set a crew PIN so phones can join* and every
crew phone stays locked. It unlocks the crew page and the [stage manager's
view](#the-stage-managers-view) and nothing else: not the
phone Run page (GO, the grand master), not a spotter's page. The show's
PIN, in turn, does not unlock a crew page. Changing or removing the crew
PIN locks every crew phone again. It is saved with the show, hashed like
the show's PIN. The list says which stations have a phone
answering now (**phone: connected**).

**Give the cues their calls.** **Window ▸ Crew Calls…** is one table of
every cue's calls, in the cue list's order under its songs: the cue, the
**Station**, its **Standby** words ("House to half") and its **GO** words
("House out"). Click a cell and type; **Tab** goes on to the next words.

- A cue nobody is called for has **+ Call** in its row: click it, pick the
  station and type. **Add Call** does the same for the cue you are on, or for
  all the cues you have picked.
- **Calls for** shows one station instead of **Everyone**. Every cue then
  has a row to type that station's words in, so a whole fly plot goes in
  without the mouse.
- **Only cues with calls** leaves out the rest.
- **Remove Call** takes the picked calls off their cues. **Delete** clears
  only the words you are on. A call with no words left is no call.
- Double-click a call's station to give the call to another one, or the
  cue's number or name to see that cue in the Show Tree.
- Calls in grey are made by a [curtain pulled by
  hand](fixture-manager.md#a-curtain-pulled-by-hand): the cue moves it, so
  the cue calls it. **No station** there means nobody is called for that
  move yet.

The window stays open beside your work, and follows it. Each change is one
undo step (⌘Z works in it), and the calls are saved with the show (an older
build opens the show without them). In **Operate** the first
change asks, [as any change to a cue does](show-tree.md#changing-a-cue-while-the-show-runs);
[Rehearsal mode](getting-started.md#rehearsal-mode) doesn't ask. From one cue, the
**Calls…** button on its page in the Show Tree (**Edit** tab, **Cueing**
row; at Student behind **More Cue Settings**) opens the same window at that
cue.

**On the phone.** The operator scans the station's QR: the page (`/crew`)
asks for the PIN once, then shows

- **NO CALL** and the station's next calls coming (*House to full — cue 14*);
- **STANDBY** in amber when the cue GO plays next calls them, with the
  standby words and the cue, and a big **Standing by** button;
- **GO** in green, with the GO words, for five seconds when that cue fires,
  then the next standby;
- a move it was asked to make (**Main drape: pull open**) with a **Done**
  button, which stays until it is pressed. A
  [curtain pulled by hand](fixture-manager.md#a-curtain-pulled-by-hand)
  makes these calls itself;
- **NO LINK** in red when it has not heard from the console for a moment.

**On the Run tab** the **Calls** column (shown once the show has a station)
lists each cue's stations. On the **NEXT** cue each says **✓** (standing by:
acknowledged on the phone), **no ack**, or **no phone**. An acknowledgement
lasts only while its cue is NEXT: once a cue is taken (GO, Back, a jump) or
the list stops, it is gone, so a cue that comes round again wants a fresh
**Standing by**. **A
missing acknowledgement never holds GO**: a call is not a
hazard interlock, only something you can see before you go.

**On paper**: the cue sheet's Notes cell carries each cue's calls, and the
printed sheet ends with **Calls by station** — a table per station, in
running order (see [The cue sheet](show-tree.md#the-cue-sheet-and-the-tracking-sheet)).

### The stage manager's view

Everything the stage manager calls, as it comes up, on a phone or an iPad
beside them. It follows the console by itself. **It only looks**: there is no
GO on it, and it answers for nobody.

**Open it.** In **Window ▸ Crew Calls…** press **Stage Manager's View…**, or go
to **Settings ▸ Crew & Phones ▸ Edit…** and pick **Stage manager, sees every
call**, the last in the list. Scan the QR and type the **crew PIN** once. No
camera? Type the address under the QR. Everyone who calls can have it open: an
assistant, or the board operator on a second screen.

| It shows | What is in it |
|---|---|
| **On stage** (green) | The cue that is on, how long it has been on, and what it called. A [curtain pulled by hand](fixture-manager.md#a-curtain-pulled-by-hand) says **Moving…** until its station presses **Done**, even when later cues have gone. A cue with [sub-cues](show-tree.md#sub-cues) also says what **Sub GO** plays next, and the spotter of a hazard it fires |
| **Next** (amber) | The cue the next GO plays, its note, and a line for everyone in it with what they have answered. The corner sums it up: *Waiting for Fly rail*, *Waiting for 2 of 5*, *Everyone has answered* |
| **Coming up** | The cues after it, who each one calls, and the ones that follow by themselves |
| **Script** or **All cues** (iPad) | The [calling script](show-tree.md#the-calling-script) with its GO and standby marks, or every cue of the list. It moves on with the show. Scroll ahead to read: it stays there until the next cue, or tap **Back to now** |

What each line under **Next** says:

| It says | It means |
|---|---|
| **Standing by ✓** | They pressed **Standing by** on their phone |
| **Not yet** | Their phone is there; they have not answered |
| **No phone** | Nobody can answer: call them on headset |
| **Armed ✓**, **Holding ✓** (yellow, as on the spotter's phone) | A [hazard's spotter](fixture-manager.md#spotters) has cleared it: it can fire |
| **Not armed**, **Not holding**, **Must let go first** | The spotter still has something to do |
| **Holds at Sub GO** | A flame or jet in one of the cue's sub-cues: its spotter holds when that sub-cue is called, so nothing to wait for yet |
| **Locked out** (green outline) | Hazards are locked out at the console: it can't fire |
| **Never fires** (red) | The hazard has no spotter: it will not fire in this cue |
| **Parked** | It is left out for now, so there is nothing to wait for |

A hazard that only a sub-cue fires is listed with its cue, by the
sub-cue's number: *Laser, in 4.2*. As on the Run tab, a missing answer never holds GO.

- **Keep the screen on.** In the iPad's own Settings app, under **Display &
  Brightness ▸ Auto-Lock**, pick **Never** while you call. The page can't do
  that for you. If **Never** is grey or missing, turn off Low Power Mode; a
  school's managed iPad may not allow it.
- **NO LINK, THIS MAY BE OLD** in red, with the rest greyed: it has not heard
  from the console for a second and a half. It comes back by itself when the
  Wi-Fi does. Call from the paper meanwhile.
- **Anybody with the crew PIN can open it**, a crew phone too. To shut out a
  lost phone, change the crew PIN.
- **On paper as well**: print the [calling
  script](show-tree.md#the-calling-script) before the show.

### Ready check: are you ready?

As people get into position, one press on the **Run** tab asks all of them
at once. **Ready Check** goes to every crew station's phone and every
[hazard spotter's](fixture-manager.md#spotters). It shows on Run once the
show has a crew station or a named spotter.

**On the phone** a blue box asks *House: are you ready?* with one button,
**Yes, I'm in place**. Android phones buzz too; iPhones don't. The box
never covers a **STANDBY**, a **GO** or **ARMED**, and **ARM**,
**KILL** and **HOLD** stay where they are. Once answered it goes, and the
top of the page says **✓ In place**.

**On the Run tab** one line sums it up: *3 of 5 in place. Missing: Fly
rail, SL-SP2*, then *Everyone's in place (5)*. Under it each person has a
button:

| It says | It means |
|---|---|
| **✓ House** (blue) | They answered, and their phone is still there |
| **✓ Fly rail (by hand)** (blue) | You ticked them |
| **SL-SP2: no answer yet** | Asked on their phone, not answered |
| **Fly rail: no phone** | No phone to ask, or its PIN isn't typed yet |
| **House: phone gone** (amber) | They answered, then closed the page, lost the Wi-Fi or let the phone sleep |

- **Somebody on a radio?** Click their button to tick them by hand. Click
  again to take it back. A tick by hand stays, phone or no phone.
- **A phone that goes** stops counting within about two seconds. Back
  within three seconds, the answer stands. Later than that, the phone asks
  again.
- **A follow spot on a game controller** at the desk has no phone. Add a
  station for its operator (**Settings ▸ Crew & Phones ▸ Edit…**, *Follow
  spot*) and tick it by hand, or let them scan its QR and answer on their
  own phone.
- **Ask Again** clears every answer and asks everyone. **End Check** stops
  asking. Opening another show ends it too. Nothing is saved.

**It only asks.** It never holds **GO**, and *in place* is not **ARMED**:
spotters still arm on their own phones, as ever.

### Check it on two phones

1. Open a show with a cue list of at least three cues. In **Settings ▸
   Crew & Phones ▸ Edit…** press **Set Crew PIN…** and type 4321 twice. Type
   **House**, **Add**, type **Fly rail**, **Add**. Expected, with no Apply:
   the list reads **House — phone: none** and House's QR shows beside it.
2. Close both windows. Open **Window ▸ Crew Calls…**, click **+ Call** on
   the **second** cue, pick **House**, type *House to half*, press **Tab**,
   type *House out* and press **Return**. The line under the table says
   *1 call on 1 cue. House: 1, Fly rail: 0*.
3. Phone 1: scan House's QR (Settings ▸ Crew & Phones ▸ Edit…, House selected). The page
   asks for the crew PIN; type 4321, **Unlock**. Expected: the header says
   **House**, the big box says **NO CALL**, and **COMING UP** lists *House
   to half — cue 2*. Settings ▸ Crew & Phones ▸ Edit… now says **House — phone:
   connected**.
4. Phone 2: scan **Fly rail**'s QR but do not give the PIN. Expected: only
   the PIN box; nothing of the show, not even the station's name.
5. On the console go to the **Run** tab and press **GO** once. Expected on
   phone 1: amber **STANDBY**, *House to half*, *cue 2*, and a **Standing
   by** button. On the Run tab the Calls column on the NEXT row says
   **House — no ack**.
6. On phone 1 tap **Standing by**. Expected: the button turns green, **STANDING
   BY ✓**; the Run tab's NEXT row says **House ✓**.
7. Press **GO**. Expected on phone 1: green **GO**, *House out*, *cue 2*,
   for about five seconds, then **NO CALL**.
8. Press **Back** on the console (cue 2 is NEXT again). Expected: phone 1
   shows **STANDBY** with a plain **Standing by** button again (not ✓), and
   the Run tab's NEXT row says **House — no ack**.
9. Turn phone 1's Wi-Fi off. Expected: within two seconds a red **NO LINK**
   banner on the phone, and Settings ▸ Crew & Phones ▸ Edit… says **House — phone:
   none**.
10. Turn phone 1's Wi-Fi back on and type the PIN on phone 2. On the
    **Run** tab press **Ready Check**. Expected: a blue *are you ready?* box
    on both phones, and *0 of 2 in place. Missing: House, Fly rail* on Run.
11. Tap **Yes, I'm in place** on both. Expected: *Everyone's in place (2)*.
12. Lock phone 1's screen. Expected: within about two seconds Run says
    **House: phone gone** in amber and *Missing: House*. Wait five seconds
    and unlock it. Expected: the phone asks again.

### A sheet for each phone user

**Settings ▸ Crew & Phones ▸ Edit…** (or **Hazards**) **▸ Print Sheets…** makes a
page to hand to each person with a phone, crew and spotters alike:

- their **QR code** and the address it opens, and the **crew PIN**. With the
  Wi-Fi's name set (**Settings ▸ Network ▸ Wi-Fi name**), a first code joins
  the Wi-Fi and the second opens the page;
- **what they do**, in your own words (type it in the window; it is kept
  with the show), then the buttons their phone has. A spotter's page names
  each hazard they watch, who else must clear it, and its clearance and
  notes, and says how to work it: ARM once, ARM and HOLD (**Must Hold**), or
  HOLD alone for a burst. It is always the show's list, not Rehearsal's;
- **their cues, in the order GO plays them**: the cue, what happens (*ON:
  SL-LASER*, *Stays on*, *Off*, or their standby and GO), how it comes (GO,
  or by itself), the cue to get ready after, and what else is in it: other
  hazards, scenery that moves, other stations' calls. A curtain pulled by
  hand is on its crew station's page as the calls its cues make. Skipped
  cues are left out. The cues run on to more pages when they need to.

Untick anyone who doesn't need a page. Your own cue notes are never on it.

**The PIN on the sheet is the crew PIN**, never the show's: the show's PIN
also works GO from a phone and opens Design. The crew PIN lets a spotter's
phone in too, once it has scanned that spotter's QR, and nothing else. The
show keeps it scrambled, so type it here to print it, or leave it empty for
a line to write it on. With none set, **Set Crew PIN…** is in the window.

**Print on the computer that runs the show, on the show's network.** The QR
codes open that computer's address, which the window shows. Print again if
the address changes, or when the cues do: each page has its date.

**The stage manager's sheet** has their QR and the PIN, and what [their
view](#the-stage-managers-view) shows. The cues are on their [calling
script](show-tree.md#the-calling-script).

**A lost sheet** has both the code and the PIN on it. Press **New QR** for
that person: the lost one then opens nothing, and a phone that used it is let
go. Then print them another. The stage manager's has no **New QR**: change the
crew PIN.

**QR Codes Only…** puts every phone's QR on one sheet to cut up (*Crew:
House*, *Spotter: Alex*), twelve to a page, with no PIN on it. Both go
through the system's print dialog (a PDF from there). With no network
address a phone can reach, nothing is printed and the tab says so.

## See also

- [Spotters on phones](fixture-manager.md#spotters) — the hazard phones the crew page is built on.
- [Shows (the timeline)](shows.md) — following MIDI timecode instead.
- [Getting started](getting-started.md#running-the-show).
