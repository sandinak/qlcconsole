# Control surfaces

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

A control surface is anything with buttons, faders or encoders that is not
the mouse: a MIDI desk (an APC, a Launchpad, an X-Touch Mini, the PMJ), an
OSC app on a tablet, a Stream Deck through Companion, a game pad. This page
says what can hear a control, how to set each kind up, and the rules that
keep a brushed button from changing the show. Everything here is saved with
the show except what is said to be the computer's.

## What hears a control

**All of them are listed in one place**: **Control ▸ Control Surfaces…**
(first in the Control menu). Pick a board on the left for its own keys and
options, or **All Surfaces** for what is not one board's. (Connections ▸
Devices keeps the devices and the universe a board is patched to, and a
line and button that open this window.) On All Surfaces ▸ **Options**, each
line says what it is and what is
set up now (*3 triggers learned*, *Emergency stop: not learned*, *1 pad
connected and set up*, *Companion: web access off*), and its **Set Up…** button takes you
to the place in the table below. It reads the show as it is and keeps no
settings of its own, and it follows a device plugged in or pulled out at
once. A controller that is plugged in but on no universe's input is named:
a pad on the **Game pads** line (*DualSense: connected, not set up*), any
other MIDI or USB device on **Other connected devices** (*USB MIDI Device:
not set up*); **Set Up…** there goes to the patch in Connections (Connections ▸ Devices lists the devices
in its tree). The row is there only while one is waiting, and software ports (Midi Through, IAC Driver, PipeWire and JACK bridges, loopMIDI) are not counted. The **PMJ Blackout X1** line
counts only an input with exactly that profile, and says whether its
feedback line is patched (without it the board's lamps stay dark). The
**Grand Master** line's **Set Up…** opens the Virtual Console's Settings on
the Grand Master page, where its input is chosen. With **Control Surfaces** off for the show (see the
emergency stop below) the triggers and the encoder bank lines say so and
their buttons are off; the emergency stop line stays.

**One job per control.** A control (a MIDI note or CC, an OSC message, a
computer key) that one part of the program already listens to is refused
when you learn it for another, naming the owner: *Note 60 already does
Button "House lights" (Virtual Console). One job per control.* Press
**Move It Here** to take it from there and give it to what you are
learning (the old owner stops reacting at once), or **Cancel** to leave it
where it is -- Cancel changes nothing, on either side. Under the refusal a
**Recommended:** line says what to do: when the board's profile has a
button nothing uses yet, it names the first one (*Recommended: use another
control, a free one on this board: …*) and **Use …** beside Move It Here
learns that one instead, in one click, taking nothing from anyone; with no
free button left it says to Move It Here or press a control with no job. Move It Here takes
the control from every owner or from none: if one of them cannot let go,
each keeps it. Every Learn says this the same way: Assign to Control…, the
emergency stop, the encoder bank (a Learn, a preset, Custom turned back on
or another universe: each hands the bank a run of controls, and each
taken one is named with its own control), a widget's External Input
(auto-detect or Choose…), a speed master's Inputs…, the Grand Master's
input and a channel group's input. In a window with **OK** (a widget's
Properties, a speed master's Inputs…, the Virtual Console's Properties, a
channel group) Move It Here takes the control when you press OK: Cancel on
that window leaves it with its old owner. In a speed master's Inputs… its
Tap, Rate and Pause are asked of each other as they stand in the window,
so two of them never end up on one control. Move It Here is not on Undo:
to put a control back, learn it there again. Three exceptions, with no
Move It Here: the PMJ Blackout X1's controls that do something come with its
profile; the encoder bank's encoders, pushes and bank buttons are set up
as runs (one taken would take the rest of its run with it: change the
bank's controls first -- its Next and Previous buttons can be moved); and
nothing takes the **emergency stop's** control (the stop's own Learn can
take a control from anything except the PMJ's controls and the encoder
bank's runs). Two Virtual Console widgets on one input are Show Review's
*Same input twice* (VC-06), not refused here.

**What a control does now.** In the pickers of a widget's External Input,
a speed master's Inputs… and the Grand Master's input, **Choose…** lists
each control with what it does now in a **Does now** column (*free* when
nothing has it), and **Auto Detect** says it under the fields the moment
you move a control, before you press OK: *Fader 10: Grand Master (this
computer's desk)*. The refusal names every job the control has, this
computer's desk roles (STOP, Grand Master, GO, Back) and a surface page's
controls too (*It is also a surface page control: page Move: Pan, on page
Move only*; the page keeps it in Design). In these pickers **Move It Here**
may take a desk role: it is cleared on this computer when you press OK
(set it up again in Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards). A show's PIN keeps a
locked desk where it is. Assign to Control…'s *press any control* line
names the same jobs.

**This computer's own controls.** Two more owners are the computer's, not
the show's, and can never be moved. A **game pad's** buttons and triggers
are its Run map: a Control Map trigger or the emergency stop learned on
one is refused, naming its job in the pad's own words -- *Cross on the
pad: GO with L2 held (the pad's Run map)* -- because a trigger there would
fire a cue on one press, without the arm and the safety. Hits
have their own buttons on the pad, with RT held ([Hit
buttons](show-control.md#hit-buttons)). A **computer key** the app
already uses (a menu shortcut, an edit key, a Virtual Console key) is
named the same way: *the shortcut for Save Show*.

**A trigger has a place.** A Control Map trigger works where you learned
it, as a hit does: **in a cue** (only while that cue is live), **in a cue
list** (while it runs, or while it is the current production's main list
and nothing else runs), **in a production** (while it is current) or
**everywhere**. So one control may have several triggers at different
places -- *Note 60: Scene: Warm everywhere, except Hit: Stab in cue 2.3* --
and only the **same place** counts as a second job. More in [Where a
trigger works](#where-a-trigger-works) below.

A show saved before this, or with two jobs on a control for any other
reason, loads as it is. The **Who has it now** line at the bottom of
Control surfaces (there only while there is one) lists every such control with what listens to it and where
to fix it; the Devices line adds *1 control with two jobs*.

| What | Where you set it (or **Set Up…** in Control ▸ Control Surfaces… ▸ All Surfaces ▸ Options) | What it does |
|---|---|---|
| **Control Map** | Right-click a cue list, cue or hit (a scene or effect in the Classic QLC+ view) ▸ **Assign to Control…** ([the window](#assign-to-control)); the table is **Control ▸ Control Surfaces… ▸ All Surfaces ▸ Control Map** | One button fires one thing. See [Control Map](other-improvements.md#control-map-midi-and-osc-triggers). |
| **This computer's desk** | **Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards**: **Learn…** per role | STOP, Grand Master, GO and Back for every show on this computer ([below](#this-computers-desk)). |
| **Emergency stop** | The **Emergency Stop…** button on **Control ▸ Control Surfaces… ▸ All Surfaces ▸ Control Map** | One button is ALL OFF (below). |
| **Encoder bank** | The section on the **Control Map** tab | Endless encoders turn the Workbench selection in Design. See [Build](build.md#encoder-banks-a-midi-controller-turns-the-selection). |
| **Virtual Console input** | A widget's **External Input** | A button, a slider (the one to use for a fader that sets a level) or a cue list, as in QLC+. |
| **Speed master inputs** | The master's **Inputs…** | A fader or button for a speed master. |
| **Grand Master input** | Virtual Console ▸ Settings ▸ **Grand Master** (the Grand Master line's **Set Up…**) | One fader for the whole show's level. |
| **PMJ overlay** | Automatic, for the PMJ Blackout X1 only | The PMJ's faders, encoders and buttons (below). |
| **Companion** | The qlcconsole module in Bitfocus Companion | A Stream Deck over the web access socket. See [Stream Deck](show-control.md#stream-deck-companion). |
| **Game pads** | **Control ▸ Control Surfaces…**, under **Game Controllers** | Pad Run and the focus tools. See [Show control](show-control.md#go-from-the-game-controller-pad-run). |

## A fader is picked up before it follows

An external fader that is not where the control is does nothing until you
move it to, or through, the current value; then it follows. This stops a
fader that was left at the bottom from dropping a control to zero the
moment you touch it. It holds for a **speed master's Rate** fader, a
**channel group's** fader and a **Virtual Console slider** with **Catch
values** on, in Playback, Level or Speed master mode (every new slider or
knob has it on, however it is made: added, from a wizard, an Eos import or
a copy of one that has it; one in a saved show keeps its setting). An
encoder (an input in **Encoder** or **Relative** mode) has no position, so
it is never made to wait.

**Masters follow at once.** The **Grand Master** (footer and Simple Desk)
and a Virtual Console slider set to **Grand Master**, **Submaster** or
**Group master** do not wait: they follow their fader, up and down, from the
first value, whatever Catch values says. They stay that way until their
surface type declares them (below).

**A touch strip waits for the dot.** A touch strip jumps to where the finger
lands, so a brush would move a master with it. The **APC64**'s strip 8 (the
Grand Master) takes a touch only within a tenth of the master (its lit dot);
a touch anywhere else changes nothing, a drag that reaches the dot picks it
up, and once taken the finger follows everywhere, down to 0, until it lifts.
The next touch picks up again. (A pull to 0 is held back too: a brush at the
bottom does not black the stage out.)

**What the fader is.** A device's input profile can say what each fader is
(a *surface type*, [below](#surface-types)), and the pick-up follows it:

| The profile says | Pick-up |
|---|---|
| **Endless knob** (Relative) | never waits: it turns from where the value is |
| **Motor fader** | waits as a plain fader, and is sent the value once when it starts to wait, so the motor drives it there and it is picked up when it arrives |
| **Plain fader** (Absolute) | waits until it meets the value, as above |
| nothing (most profiles) | as above, unchanged |

A **master** on a fader its profile calls a **plain fader** waits only to be
raised: below the master and pushed up, or above it, it waits until it
meets it. Pulled down it is taken at once, every time, from the very first
move after the show opens (a move of a step or two is a resting fader's
jitter, not a pull) -- lowering a master is the safe way, so it never
waits. A master on a
motor fader, an endless knob or an undeclared fader follows at once, as
before.

A fader that is waiting says so in the tooltip of the control, and a speed
master's footer button gets an arrow, the way to move the fader:
*"Speed 1 fader: move it to 50% to take over"*. The percent is where on the
fader's travel: a speed master's Rate fader has 100% rate at its middle, so
it reads *"move it to 50%"*. It clears when the fader gets there (or when
you move the control on screen to where the fader is).

Right after the show opens nobody knows where a fader is. A fader that is
already at the control is taken at once; one anywhere else waits, whichever
way you move it, so a control never jumps to a fader that was somewhere
else. A resting fader's jitter is no move.

A Virtual Console slider with **Inverted appearance** reads its fader
upside down, and so does its pick-up: a slider at 0 is picked up by a
fader at the top. A level slider with limits is picked up where its value
sits on the fader's travel, and its hint says that place.

Giving a control another fader (Learn again) starts over: the new fader
waits until it reaches the control.

## Which board for which job

Each board is rated for the jobs a show asks of it, from **5** (the best
way to do it on any board) down to **0** (it cannot). The reason is beside
each number. The ratings are kept with each board's layout, and this table
is made from them. **Control ▸ Control Surfaces…** shows the same
ratings in the tooltip of a board's map title, with a *Good for* and a *Not for*
line.

<!-- ratings:begin (generated from the layouts' "ratings"; QLC_REGEN_RATINGS=1 surfaceratings_test rewrites it) -->
| Board | GO / Back | E-stop | GM | Group levels | Cue list | Timeline | Programming |
|---|---|---|---|---|---|---|---|
| **iCON P1-M** | **5**: big lit Play/Rew | **4**: STOP + RECORD together, on every layer | **3**: fader 8 is the GM only while Master is lit, else its group master | **5**: 8 motor faders, the group masters you assign, level lights | **4**: touchscreen buttons for songs and the sub-cue GO | **5**: a track per fader, transport, jog | **4**: 8 turn knobs (no light rings) |
| **Behringer X-Touch** | **4**: lit Play/Rew | **4**: Shift + Stop | **5**: own motor master fader, touch | **5**: 8 motor faders, the group masters you assign, level lights | **3**: F-keys for songs and the sub-cue GO | **5**: a track per fader, DAW transport, counts on its display, jog | **4**: 8 turn knobs (no ring lights yet) |
| **APC40 mkII** | **4**: Play/Record, DAW labels (sticker) | **4**: Shift + Stop All Clips, away from GO | **4**: Master fader, picks up | **4**: 8 faders, no motors | **5**: 40 RGB pads | **1**: no scrub | **5**: 16 knobs with light rings + faders |
| **APC64** | **4**: Play/Record | **4**: Shift + Stop All Clips | **3**: touch strip, follows only near the dot | **3**: touch strips | **5**: 64 pads + display | **1**: no scrub | **3**: touch strips + 1 turn knob |
| **APC mini mk2** | **3**: small scene keys | **4**: Shift + Scene 8, the release guarded too | **4**: fader 9, short throw | **4**: 8 faders, short throw | **4**: 64 pads | **0**: no transport | **2**: faders only |
| **Akai LPD8 mk2** | **3**: pads all alike: sticker | **3**: Pad 1 + Pad 8 | **2**: the knob does not reach full travel | **2**: knobs, no fader | **2**: 8 pads | **0**: no transport | **2**: 8 knobs, no ring lights |
| **MaizeDMX Playback Controller** | **5**: big GO/BACK | **4**: X10 + X9 together; GO releases it | **5**: own GM fader | **5**: 10 faders + flash keys | **4**: the X playback keys | **0**: no transport | **3**: faders, no turn knobs |
| **PMJ Blackout X1** | **5**: own Go/Back | **3**: Seq + O together; no stop key of its own | **5**: own Master | **5**: 10 faders, Groups page | **3**: page keys | **0**: no transport | **4**: 4 turn knobs + 10 faders |
| **PreSonus FaderPort 2** | **4**: Play/Rew | **4**: Shift + Stop | **5**: long motor fader, touch | **0**: one fader, never per channel | **3**: Prev/Next song | **3**: transport, markers, scrub | **2**: one turn knob, mode keys |
| **Behringer X-Touch One** | **5**: big lit Play/Rew, the next cue on its screen | **4**: STOP + ▶▶ together; STOP alone only releases the cue lists | **5**: 3.9 in (100 mm) motor fader, touch | **0**: one fader, the Grand Master's | **4**: the next cue's number and name, F-keys for songs and the sub-cue GO | **0**: none | **0**: it stores nothing: a run desk |
| **DualSense / DS4** | **5**: armed LT+A/B, from anywhere | **5**: four-control chord, every pad | **0**: no fader | **0**: no fader | **1**: sub-cue GO only, cannot change songs | **0**: no transport | **3**: focus, follow spot |
| **KORG nanoKONTROL2** | **3**: small Play/Rew | **1**: none of its own: learn one in All Surfaces, its Stop key sits next to Play | **3**: slider 8, short throw | **3**: 8 sliders, short throw | **2**: small S, M and R keys | **1**: transport keys, no scrub | **3**: 8 knobs, no ring lights |
<!-- ratings:end -->

What to pick, in one line each:

- **Running a show:** a pad for GO plus a fader box (MaizeDMX, PMJ, P1-M or X-Touch).
- **Running a Timeline show:** the P1-M or the X-Touch.
- **Building looks:** the APC40 mkII.
- **The smallest kit:** the FaderPort 2, for the Grand Master, GO and stop; or the
  X-Touch One, which adds hit keys and shows the next cue on its screen (not
  tried on a real one yet).

## Surface types

A **surface type** is the device's input profile with a few more lines: the
profile says it is one, which controls have a fixed **role** on this kind of
board (the Grand Master, GO, Back, the emergency stop, its console keys --
Blackout, Blind, Sub GO and the like -- the PMJ's page keys and strips), and
what each fader **is** (plain, motor, endless). A control
with no role is free for a show to assign. QLC+ 4 reads these profiles and
skips the new lines.

These come as surface types:

| Profile | Roles | Faders |
|---|---|---|
| **PMJ Blackout X1** | Master = Grand Master; Go, Back, Left, Right, page arrows; O = Blackout, Seq = Blind; **Seq + O** = stop; the five mode keys = pages; strip keys Select / Load / Up (reset); **1-Down** to **10-Down** = the cue's H1 to H10; encoders | plain |
| **Akai APC mini** | Slider 9 = Grand Master; scene keys: **Clip Stop** = GO, **Solo** = Back, **Stop All Clips** = stop | plain |
| **Akai APC mini mk2** | Slider 9 = Grand Master; scene keys: **Clip Stop** (Scene 1) = GO, **Solo** = Back, **Shift + Stop All Clips** (Scene 8) = stop (Shift + Scene 1 releases it); **Shift** is a Shift | plain |
| **PreSonus FaderPort 2** | Fader = Grand Master; **Play** = GO, **Rewind** = Back, **Shift+Stop** = stop (Shift+Play releases it) | motor |
| **iCON P1-M** | Fader 8 = Grand Master while the board's **Master** key is lit (its group master otherwise); **Play** = GO, **Rewind** = Back, **STOP + RECORD** pressed together = stop on every screen layer (PLAY releases it, once both are let go); faders 1-8 = the show's groups' levels, MUTE their mute (black; again: back), SOLO their Flash, SEL their selection; **F1-F8** = this computer's console keys: Sub GO, Previous Song, Next Song, Blind, Edit Live: Store, Blackout, Fade and stop (5 s, LATCH+), Clear the Selection (LATCH+); **LOOP** = Record into Cue, **LATCH + FF** = Update Cue; V-Pots = the Encoder bank; **FLIP** switches to the Timeline | motor |
| **Behringer X-Touch** | The master fader = Grand Master; **Play** = GO, **Rewind** = Back, **Shift+Stop** = stop; **F1-F8** = this computer's console keys, as the P1-M's (Shift+ for the two dangerous ones) | motor |
| **Behringer X-Touch One** | Its fader = Grand Master, whichever channel the board is on; **Play** = GO, **Rewind** = Back, **STOP + ▶▶** held together = stop (Play releases it); **Marker**, **Nudge**, **Cycle**, **Drop** = the cue's hits H1 to H4; **F1** Sub GO, **F2** / **F3** Previous / Next Song, **F4** Blind, **F6** Blackout; its screen shows the next cue | motor |
| **Akai APC40 mkII** | Master = Grand Master; **Play** = GO, **Record** = Back, **Shift + Stop All Clips** = stop | plain |
| **Akai APC64** | Touch strip 8 = Grand Master; **Play** = GO, **Record** = Back, **Shift + Stop All Clips** = stop | touch strip |
| **MaizeDMX Playback Controller** | GM fader = Grand Master; **GO** = GO, **Back** = Back, **X10** = stop | plain |
| **Akai LPD8** and **LPD8 mk2** | Knob **K1** = Grand Master; **Pad 4** = GO, **Pad 3** = Back, **Pad 1 + Pad 8** = stop (Pad 1 + Pad 4 releases it) | knobs, plain |
| **KORG nanoKONTROL2** | Slider 8 = Grand Master; **Play** (▶) = GO, **Rewind** (◀◀) = Back, taken when it is first plugged in (0.7: it has a drawing now); the STOP is learned in All Surfaces ▸ GO, STOP and Hazards (its Stop key sits next to Play) | plain |
| **PMJ 9 Faders**, **Behringer BCF2000** | the last fader = Grand Master | plain (BCF2000: motor) |

The X-Touch, the X-Touch One, the MaizeDMX and the nanoKONTROL2 also have the
show's [hit buttons](show-control.md#hit-buttons).

**The profile is the one place a type says what its fixed controls are**
(board Q435): this computer's desk learns a drawn board's GO, Back, STOP,
Grand Master and console keys from it the first time the board is plugged
in here. A board with no drawing (the APC mini, the fader boxes) is never
set up by itself: it is listed in **Control ▸ Control Surfaces…**
(*Connected (no drawing)*), and its page offers **Use Its GO, Back and Grand Master…**
(Design only), which makes its GO, Back and Grand Master this
computer's -- never its STOP (learn that in All Surfaces ▸ GO, STOP and Hazards: nothing says how
such a board guards it) -- and leaves, naming it, any control the show
uses (a trigger, a Virtual Console widget, the show's Grand Master input).
Not while the show runs; the show's PIN, where it has one. The board's
drawing on the map only draws (and gives a new show the P1-M's and the
X-Touch's group strips). The PMJ's roles are its own overlay's: drawn on
the map, never learned for the desk. Learning a control for this computer's
desk ([This computer's desk](#this-computers-desk)) is unchanged.

**Make one.** Connections ▸ the universe ▸ edit its input profile. On
**General**, tick **This profile is a surface type**; on **Input Mapping**
click a control and pick its **Role** (a strip or page role takes a
number, **FadeStop** its seconds) and, for a fader or knob, what the
**Fader** is. The console roles are **Blackout**, **Blind**, **SubGo**,
**NextSong**, **PrevSong**, **FadeStop** *N*, **ClearSelection**,
**EditLiveStore**, **EffectSize**, **TimelineCycle**, **SpeedTap** *N* and
**SpeedRate** *N* (*N* from 1: the first speed master). A shipped profile
is fixed: save your changes as a copy (a new name). The editor refuses to
save a type that breaks its rules -- the stop on anything but a button, the
Grand Master on anything but a fader, a role on two controls -- and says
which control.

### Show console or Busking

With two boards you can run the show on one and play the other live. In
**Control ▸ Control Surfaces…**, each board has a choice:

- **Show console** (how every board starts): the board's keys do what its type
  does, as in the table above, with the show's hit buttons and this computer's
  console keys.
- **Busking**: those are all off, GO and Back too, and every key and fader is
  free for the Virtual Console and your own triggers (**Assign to
  Control…**). **STOP and the hazard keys keep working.** A console job such as
  Blackout can't be put on it while it is set to Busking.

It is saved with the show. Set it back to **Show console** and everything the
board did is back; what you put on it by hand stays.

## The rules for a surface

These are the same rules the pad and the phone page follow, written so you
can check a desk against them.

1. **A press that starts a scene or an effect works in Design and in
   Operate.** Build tries them in Design.
2. **A cue list or a cue** is started by a press in Operate. In Design it is
   started only when it is **armed**: the list the Run tab plays, or what is
   selected in the Show Tree.
3. **A hit** is fired by a press only in Operate and only where its place is
   **live** (the narrowest live place, as a Virtual Console button and the
   phone page do). In Design a hit fires only when it is armed, as above.
   **A computer key follows the same rule** as a pad: a key bound to a hit
   fires in Operate only where the place is live, and a cue list or cue as in
   rule 2. A scene or an effect on a key fires in Operate only (a key is
   also typing). A key held back says why on the footer, as a pad does.
4. **Letting go is always allowed.** A press that stops something, or the
   release of a button held down, is never refused, even when the place
   has ended since.
5. **A refused press says so.** The footer reads *Not fired: Hit: Stab. Its
   place is not live.* (or *In Design a control fires only what is armed…*),
   and the Control Map's last-fired line shows it. A refused press has
   nothing to release: letting go of it stops nothing.
6. **A dedicated GO button needs no arm.** A GO on a desk is a button you
   mean to press, and the double-GO guard holds a second GO that comes too
   soon ([Two GOs at once](show-control.md#two-gos-at-once)). The pad has its
   two-control arm because a pad is held in the hand.
7. **A controller that goes away lets go.** Unplug a desk with a Momentary
   button held and what it held stops; plug it back and the same button
   works at the first press.
8. **Editing never happens in Operate from a surface.** The Encoder bank and
   the PMJ's encoders say *Encoders are off in Operate -- switch to Design to
   edit.*; the PMJ's faders say *Faders are off in Operate -- switch to Design
   to edit.* A master (the Grand Master) is not an edit and works.
9. **A release lets go of what its press did**, as the control was bound
   when it was pressed. Changing the mode or binding the control to something
   else while it is held does not turn the release into a Stop of something
   else.

10. **A board's STOP alone is an ordinary stop; the emergency stop takes
   two controls** (board Q397). The printed STOP key pressed alone releases
   the running cue lists with their fade out (never ALL OFF, never a
   Blackout); **Shift + STOP**, or the board's chord, is the emergency stop
   ([A stop is never one control](#a-stop-is-never-one-control)).
11. **A GO is never shadowed** (board Q423). A control that is a show list's
   **GO** or **Back** can't also do something else in one cue, song or list:
   **Assign to Control…** refuses it, naming the GO (*Pad 1 is GO of Main
   everywhere. A control that GOes can't also do something else in one cue,
   song or list: pick another control.*). That is any place not wider than
   the GO's that can be live while the GO is: its own list's cues, songs
   and the list, its production, and another list's too (two lists can run
   at once), and the GO's own place (a GO never steps through with
   anything). Only a place wider than the GO's, or one of its own list's
   cues that is never live with the GO's, may share the control. The
   Control Map table's **Works** refuses the same move, naming the GO.
   Whenever a GO or Back on a control is live, a press of it is that GO,
   whatever else is armed there. **Sub GO** counts as a GO here. A **Jump to
   Cue** does not: it is that one cue's own trigger, and a jump pad per song
   is meant to share a control by place. When a song a trigger works in
   moves onto a place that already has another trigger on the control, the
   trigger goes to its cue list (never wider), and when that has one too it
   is kept but not used, said in Triggers by place. A show that has both anyway (an older
   build, a file edited by hand) keeps the GO: the other trigger is kept,
   does nothing at all -- it does not even stop what it started -- and
   **Who has it now** says so, as the footer does when it is pressed.
12. **Shift and the stop's keys are the board's.** A board's **Shift** (the
   APC40 mkII's, the LPD8's Pad 1, the P1-M's Latch) and the keys of its
   stop chord (the P1-M's STOP + RECORD, the MaizeDMX's X10 + X9) can't take
   a trigger or the emergency stop: Assign to Control… says *That is the
   APC40 mkII's Shift: … Pick another key.* A trigger there would fire each
   time you reach for Shift+STOP. The board's map greys every show job on
   those keys (*… kept for Shift, no show job*). A show file that already has
   a trigger there keeps it, but it does nothing at all, its light is dark,
   and **Who has it now** (and the footer, when it is pressed) says why --
   the PMJ's **Seq** and **O** included.

After an emergency stop, one press of a GO button on a desk starts the list
again. That is by design (rule 6); the pad needs two controls to come back,
a desk does not.

## The Control Surfaces window

**Control ▸ Control Surfaces…** is the one window for everything a board
does: what each key does, its options, and this computer's GO and STOP.
Your surfaces are on the left. Pick one, and it is on the right.

It also opens from the footer's Surfaces chip, the desk chip, **Set Up
Hazard Buttons…** in the Run tab, Connections ▸ Devices ▸ Control surfaces,
a game controller in Connections, and the **Set up APC40 on this
computer?** window. It is not modal: the Run tab stays usable.

### The list on the left

- **All Surfaces**: everything at once, whichever board it is on
  ([below](#all-surfaces)).
- **Connected, Not Configured**: a board plugged in that this show does not
  use yet. Its page is its **Layout** and one **Set Up** button. The section
  is there only while a board is in it.
- **Plugged In**: the show's boards that are here.
- **In This Show, Not Plugged In**: the show's boards that are not here, as
  when a show is opened on another computer. Nothing is wrong; you can still
  change what their keys do.
- **This Computer's, Not Plugged In**: a board that is neither here nor in
  this show, listed because this computer keeps
  [console keys](#console-keys-this-computers-in-every-show) for it. Its page
  names them (*F1: Blackout*). They work again when it is plugged in; **Forget
  This Board…** takes them off this computer (the show's PIN where the desk is
  locked). A board of the show that is not here has the same button on its
  **Options**.
- **Game Controllers**: see [Game controllers](#game-controllers).
- **Computer Keyboard**: the keys of this computer that fire something.

A line says more than its name only when something needs a look, with a ⚠:
**Check** (a DAW may drive it too), **Profile missing** (its profile is not
on this computer), **Port shared** ([below](#two-universes-on-one-port)). A
board's other ports (its DAW port, say) are folded under it, marked **Not
used**.

Under the list (a right-click on a board has the same):

- **Add…** puts a board in the show before you have it here
  ([below](#a-board-that-is-not-here)).
- **Remove** takes the board you picked out of the show, plugged in or not.
  **Undo** is beside the line that says so. A board still plugged in moves to
  **Connected, Not Configured**. Triggers you learned on it stay in the show,
  in All Surfaces ▸ Control Map.
- **Rescan** looks for boards and controllers just switched on.

Boards are added and removed in Design, not in Operate.

### A board's page

- **Keys**: a drawing of the board with each key's job on it. Click a key, or
  press it on the board: the line under the drawing says its name, its job,
  and whether the job is kept in **This show** or on **This computer** (then
  every show has it). **Change Its Job…** gives it another (so does a
  double-click or a right-click on the key), **Clear** takes the job off, and
  **Undo** brings it back. **Use as** is **Show console** (its usual keys) or
  **Busking** (every key is yours). **Lamp Test…** and **Print Key Labels…**
  are beside it.
- **Key List**: the same keys as a list you can filter by key or by job, with
  the ones that do something first. A trigger has its **Works** place and its
  **When pressed** here. A key whose cue, hit or scene was deleted says *⚠
  Nothing: it fired a hit you deleted*, and **Remove It** at the top takes
  every such trigger off. **Clear Selected** takes the triggers off the keys
  you picked. Keys that print the same word are numbered from the left
  (*SEL 3*).
- **Options**, in two boxes so you know what a change touches:
  - **Saved with this show**: its **Layout** (the usual one is marked
    **(Default)**; **Set Up** gives the board the one picked, or sends its
    set-up again), its **Patch**, how many triggers and hit buttons the show
    has on it, **Stop needs Shift**, the spotters.
  - **Only on this computer**: the jobs this computer keeps on it (GO, STOP,
    console keys), **Never for This Board** (this computer never
    sets it up by itself; the button then says **Allow Set-Up by Itself**),
    **Not Used on This Computer** for a board that isn't plugged in
    ([Unplugged boards](#unplugged-boards)),
    its pages, **Controller Setup…** and **Board Log…**.

What is wrong is said over the tabs with its fix: **Patch Feedback** when its
lamps get nothing back, **Patch It…** when its profile is missing.

### A board that is not here

A board does not have to be plugged in, or ever have been. Pick it under **In
This Show, Not Plugged In**, or click **Add…**, pick its type and **Add**. It
is drawn with its type's usual keys, and you click keys to give them their
jobs, hits and names as you would with the board in front of you. The jobs
are the board's when it is plugged in.

Three things wait for the board: **Lamp Test…**, **Other… (plug the board in
first)**, which learns a control by a press, and giving its STOP key another
job.

### All Surfaces

- **GO, STOP and Hazards**: this computer's STOP, Grand Master, GO and Back
  ([This computer's desk](#this-computers-desk)), and under them its Hazard
  hold, Hazard arm and Hazard kill keys. The show's spotters are in **Settings
  ▸ Hazards ▸ Edit…**.
- **Control Map**: every trigger of the show in one table (a scene, an effect,
  a cue list, a cue or a hit, and the control that fires it), **Emergency
  Stop…** and the Encoder bank. **Assign to Control…** (right-click a cue
  list, cue or hit) adds to it.
- **Options**: Virtual Console inputs, speed masters, the Grand Master input,
  Companion, **Who has it now**, **Triggers by place** and **Keep board logs
  on disk**.

### Two universes on one port

When two universes listen to the same port (a show with universe 2, no
profile, and universe 79, the MaizeDMX, both on *USB2.0-MIDI Port 1*), each
message from the port reaches both. The port is one line (the board with the
profile), marked **Port shared**, and its page says *Universe 2 and universe
79 both listen to USB2.0-MIDI Port 1*, with **Unpatch Universe 2**: one click
takes that universe off the port (its triggers stay in the Control Map,
hearing nothing until it is patched again). **Undo** is offered on the
board's page; plugged in, **Edit ▸ Undo** has the step too.

The footer's warnings land here too: the readiness line *MIDI device 'APC40
mkII' not connected — universe 3* has **Show in Control Surfaces…** in its
details, and a click on a red Surfaces chip opens the missing board.

### What stays in Connections

The devices: which MIDI and HID
devices are plugged in, the profile and universe a board is patched to
(**Control surfaces** lists each board with its device and universe), the
devices waiting for a set-up (in its tree), and **Stop needs Shift**
on a board's universe. The **Control surfaces** page there is one line and
one button, *Set up what this board does in Control ▸ Control Surfaces…* (it
names the board you picked), and **Control Surfaces…** opens the window.
Connections ▸ Devices has no Control Map row.

### Finding a job on a board

**Search the boards' jobs…** at the top of the window (⌘F) finds the control
that does a job: type *Blind*, *Hazard hold* or a cue's name. Each match is
the control, its job, the board, and what the job takes besides the key:
*hold SHIFT*, or *Show Tree mode: press AUDIO TRACK first* when it is a job
of another of the board's modes. A board that isn't plugged in is searched
too, and its matches say so. A show's trigger on a key this computer has
a job of its own for says so (*not on this computer: the key is Sub GO here*).
A fixture's name (`curtain`) or a DMX
address (`3.45`: universe 3, channel 45) finds the controls that move it.

**Return** or a click shows it: the board is picked in the list, its **Keys**
tab opens with the control picked on the drawing, and the line beside the
search keeps saying what it needs. A computer key is picked in the **Computer
Keyboard**'s list, and a trigger on a board with no drawing in that board's
**Key List**. The search only looks; no job is done and nothing is sent to
the board's motors or lights.

The box over a **Key List** or the **Control Map** is another thing: it
filters that one list.

### Game controllers

Game controllers (an Xbox pad, a DualSense or DualShock 4, a Steam Deck
used as a pad) are in the list too, under **Game Controllers**: each one
connected, and each one this computer keeps jobs for that is switched off or
unplugged (*Not connected*). Two of one model are named apart by the end of their
Bluetooth address or their USB port. Everything a pad does is set here;
Connections keeps only its patch (the universe and input slot it is on).

You don't need a pad to see what one does. **DualSense (PS5)**, **DualShock 4
(PS4)** and **Xbox** are always in the list: with none of that kind here, its
line is grey (*Not connected*) and its page is the drawing of what every such
pad does as soon as it is connected, and **How to Connect…**, the steps that
pair it over Bluetooth. When you connect one, it takes that line's place.

A controller's page holds:

- **The picture**: the pad drawn as the real one (Xbox, DualShock 4 and
  DualSense each have their own shape and layout; any other make is drawn as
  an Xbox pad), with what each of its controls does (*GO or hit H1* on A or
  ✕) over the control's own name. A control with no job has no label. It follows the **Jobs** ticked: untick **Run cues** and GO, Back and
  the hits go from it.
- **Jobs**: **Run cues**, **Follow spot** and **Focus**, ticked for what
  this controller is for on this computer (saved with the computer, not the
  show; all three until you change them). One pad can run cues while
  another focuses the venue. The emergency stop (both bumpers and both
  triggers) is on every pad, whatever its jobs. An unplugged pad's jobs can
  be changed too; they are its own again when it comes back.
- **Hits**: which of its buttons fire hits while it runs cues, in the pad's
  own names (hold RT and press A, B, X, Y for the cue's H1 to H4, or the
  D-pad for the show's hits). They are the same in every show.
- **Known as**: how it is told from another of its model (its Bluetooth
  address, its USB port, or *by name only* when neither is known: two such
  pads share their jobs).
- **Test This Controller** (connected only): the live picture of the pad,
  every input it sends, its **Sticks** and **Centre Sticks**, **Check
  Mapping**, **Copy** and **Save…**, under the page (see
  [Controller test](lighting-studio.md#controller-test)). The test takes
  the pad: the pad that runs cues is disarmed while it is on (arm it again
  with both bumpers after), and nothing pressed runs the show except the
  emergency stop. Picking the controller never starts it; **Stop Test**,
  picking another line, or closing the window ends it.

The Controller Test window and the **Game controllers** group that Settings
had are gone; this page is where they were. In Connections,
right-click a controller under a universe's input and choose **Set Up in
Control Surfaces…** to come here with its test on.

## This computer's desk

**STOP, the Grand Master, GO and Back belong to this computer, not to the
show.** Learn them once and they work in every show you open here: a lab
computer, the show-day laptop and the bench Mac each keep their own. They
live in **Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and
Hazards** (see [the window](#the-control-surfaces-window)), with the hazard
keys under them (also **Set Up ▸ Set Up Hazard Buttons…** in the Run tab's
hazards column). One row
each: what the role is on now (*APC MINI · Note 82 · on Universe 1*), an
**On** tick, **Learn…** and **Clear**. **Clear** forgets the control, its
device plugged in or not, and reads **Undo** until you leave the page;
**On** only turns it off and keeps it.

- **Four learns, each for its own kind of control.** **STOP** takes a
  button pressed, released and pressed again (the panel asks for the second
  press). **GO** and **Back** take a button: one press and its release. The
  **Grand Master** takes a fader: move it. The wrong kind is refused, in
  words: a GO on a fader (*… sends a range of values: it is a fader or knob,
  not a button*), the Grand Master on a button (*… is a button. The Grand
  Master takes a fader.*). A control that is already another role's is
  refused, naming it, and still does its own job meanwhile (a GO pressed
  while Back is learning still GOes). A control refused once stays refused
  for that learn, so a fader pulled down to 0 never turns into a button.
  GO, Back and the Grand Master refuse the show's emergency stop control
  (*… is the show's emergency stop*): the show's stop would be blocked
  there. **Cancel** stops a learn and keeps what was there; a learn also
  ends by itself after 30 seconds with nothing pressed, when you leave the
  panel, when the show goes to Operate and when another show loads. While
  a learn listens, the presses it hears fire nothing of the show's: no
  trigger, Virtual Console button or slider, only the stops.
- **Kept on this computer, never in the show.** The record is in this
  computer's settings, by the device's identity: a MIDI port by its name on
  a Mac, by the *2-* Windows puts before a second unit of one name, by its
  ALSA port (*20:0*) on Linux. Saving a show writes nothing of it, a show
  from another computer does not change it, and **File ▸ New** keeps it.
- **Through the show's own patch.** A role works where a universe's input
  has its device. Move the device to another universe and the role follows
  it; the universe number never matters. Two devices of one name that
  nothing tells apart (two APC minis on a Mac) are said: the desk uses the
  first one patched. Unplug one, or use another port. A universe with
  **passthrough** on sends its input straight to DMX, so the desk can't
  hear a device patched there: the row says so, and the role is not live
  until passthrough is off.
- **The desk wins its controls.** A show listener never hears them: a
  Virtual Console button or slider, the show's Grand Master input, a channel
  group, a speed master and the encoder bank all skip a control the desk
  has. A show's Control Map trigger on one is **kept in the show, not armed
  here**, and listed under **Who has it now** as *blocked on this computer*
  with the reason; on a computer whose desk does not use that control it
  works as before. Assign to Control… on a desk control is refused, naming the
  role.
- **The show keeps its own stop, Grand Master and GO** (board Q314), so a
  computer with no desk still has them. The show's Grand Master input and its
  GO of the Run tab's list are fallbacks: they work only while this computer
  has no Grand Master or GO of its own. **Both stops are live** (Q315): the
  show's emergency stop and the desk's STOP each stop the show, unless the
  show's sits on a control the desk uses for something else.
- **STOP is ALL OFF, always**: in a show with no triggers, with Control
  Surfaces off for the show, with a Learn open, in Design and Operate,
  behind a dialog and while a show loads. Every press after a release is
  ALL OFF; a held button that keeps sending stops the show about once a
  second.
- **GO is one press**, on the Run tab's list, with the double-GO guard (no
  arm; the pad keeps its own): a second GO is held until the cue it
  started has begun (a quarter second at least), never after a **Fast**
  cue ([Two GOs at once](show-control.md#two-gos-at-once)). **Back** goes back on the same list. The
  footer chip's tooltip says what GO plays now: *GO → Act 2 main*.
- **The Grand Master waits to pick up** after a show loads, after its
  device is plugged in again, after its port is patched again (by hand or
  by Patch It) and after the computer wakes (board Q316). While a show
  loads it hears nothing of the desk at all. What
  the device sends in the first half second is its own state dump and moves
  nothing; then the fader does nothing until it reaches the Grand Master
  (the row and the chip say *GM waiting: bring the fader to 100 %*), and
  follows from there. A pull to 0 always applies at once. A Grand Master
  learned again on another fader, ticked **On** again, imported or
  repatched waits the same way, so the stage does not jump to where the
  fader sits. Another device coming back (a pad, a second box) does not
  make it wait.
- **On** turns one role off on this computer (Q317): its control is the
  show's again. The tick is kept with the computer.
- **The show's PIN guards the desk** (board Q319): with a PIN set, every
  change you make -- a learn, a tick, an import -- asks for it first. One PIN opens
  one change: the next one asks again, and so does any change after the
  PIN itself is set or changed. A board that sets itself up needs no PIN: a
  new one still gets GO, Back, STOP and the Grand Master where nobody has
  them, and [takes over](#the-surface-map) from one that is gone, so a spare plugged in
  half way through a show works at once.
- **Export…** saves the record to a small file (*.qlcdesk*); **Import…** on
  another computer sets that computer's desk from it, for a room of laptops
  set up the same way. The whole desk becomes the file's, so it first names
  what goes from this one (*GO: Play on X-Touch One becomes Note 82 on APC
  MINI*) and asks; there is no Undo, so **Export…** first to keep a copy.

**The footer warning.** The boards are named by the surface chips; there is
no Desk chip while all is well. A **red** *Desk not patched: Patch It* shows
when a learned role's device is here but this show's patch does not have it
(the tooltip names it), and an **amber** one when a role is off, its device is
not plugged in, two devices of one name can't be told apart or the Grand
Master waits to pick up. For a device not plugged in it says which key is
on it: *Desk: Hazard hold on APC MINI not connected*. If you no longer use
that device for it, **Clear** the key and the warning goes. A click on red patches the device to the first universe with a
free input (never one with passthrough on) and says so (*Patched APC MINI
to Universe 3's input.*); the chip then reads *Undo* for a moment, and a
click takes it off the patch again. Opening another show ends the Undo:
it never changes a show you did not patch. A click on amber opens Control
Surfaces on that key: **All Surfaces ▸ GO, STOP and Hazards**.

**A hazard key nobody can press** is a warning of its own. While the show
has a hazard it is for, a Hazard hold, arm or kill that is set but whose
device is not plugged in or not patched, or that is turned off, puts a
**red** *Hazard hold can't be pressed* in the footer before any other desk
warning (a click opens **Hazards**), a red line with the reason in the Run
tab's **Hazards** box, and an error in **Show Review** (FIX-22), which
**Before the House Opens** counts too. If only the patch is missing it
reads *Hazard keys not patched: Patch It*, and a click patches it.

**Hazard keys on the X-Touch.** The board sets none by itself. The row
**READ, WRITE, TRIM, TOUCH, LATCH, GROUP** has no job in any of its modes,
so it is the place for them: **Hazard arm** on READ, **Hazard hold** on
TRIM and **Hazard kill** on GROUP, with an unused key either side of the
hold. Learn each in **All Surfaces ▸ GO, STOP and Hazards**. The page says when they share GO's board:
that works, but a spotter who is not the operator is safer with a small board of their own.

**Show Review** has a **This computer** section when something here needs
doing: a role whose board is unplugged or not in the show, or a board whose
console keys do nothing. Double-click it to go to **GO, STOP and Hazards** or to
that board's page. It is not a check of the file -- the roles are
this computer's -- so nothing there is accepted or saved with the show.

### Console keys: this computer's, in every show

**Blackout, Blind, Sub GO and the like are this computer's too** (board
Q431). They act on the console, not on a thing of one show, so a board's
key for one is the same in every show you open here -- as GO and the Grand
Master are. A show's own things stay the show's.

| This computer's (kept in its settings) | The show's (kept in its file) |
|---|---|
| GO, Back, STOP, Grand Master, Hazard hold / arm / kill | Triggers: scenes, effects, cue lists, cues, hits, with their places |
| **Blackout, Blind, Sub GO, Next / Previous Song, Fade and stop, Clear the Selection, Edit Live: Store, Record into Cue, Update Cue, Tap the Tempo N, Effect Speed N, Effect Size, Cycle (Timeline)** | **Flash a Group N**, **A Group's Level N**, Spotter Status (fixture groups and spotters are the show's) |
| The page keys, the page on now | The encoder bank, Virtual Console inputs, channel groups |

- **You never pick where a job is kept** (board Q432): giving a job on a
  board's map ([The surface map](#the-surface-map)) keeps it where its kind
  says, and the map says it: *F6 · Blackout · this computer*, *Loop · Blind ·
  this show* -- in the control's tooltip, the click's menu and the table's
  **Kept** column.
- **A board brings its own.** The first time a board is plugged in here its
  type's console keys are learned for this computer, from its profile: the
  iCON P1-M's and the X-Touch's F1-F8, and the keys that record into a cue
  ([Record into a cue from a board](#record-into-a-cue-from-a-board)). A
  board set up here before a version had those two gets them once, the next
  time it is plugged in; its other keys stay as you left them. Plugged in while a show runs in
  Operate, it gets them when the show is back in Design: a key never takes
  on a job mid-show. A key the open show already uses -- a trigger, a
  Virtual Console widget, a speed master's or channel group's input, the
  encoder bank, the show's Grand Master input -- is left to it, and the
  board's Board Log names it. A show being opened is read whole first (its
  Virtual Console too) before its boards are given their keys; a board given
  its keys before the first show opened (the app's start) leaves off, for
  that show only, any key the show turns out to use, named the same way; the
  key stays this computer's and works in a show where it is free. No console
  key acts while the app starts, until the show is open. A key cleared afterwards stays cleared. A new show is given no console job (board Q434); its group
  strips are still the show's.
- **Each board its own.** Two boards may each have a Blackout key; giving a
  job to a key moves that job from another key of the same board.
- **Never on a protected key.** A console job is refused on a STOP or a
  hazard key, the board's Shift, a key of its stop chord, a page key, the
  show's emergency stop and the show's Grand Master input, each with the
  reason. **Page keys win in Design; console keys win in Operate**, with
  Edit Live on or off (the other page keys still page; a key never goes
  dead mid-show). In Design a page set that makes a console key a page key, or a desk
  file imported with one there, keeps the job but turns it off on that key
  there -- it never fires, and All Surfaces ▸ GO, STOP and Hazards, Show Review and the Board Log say
  *this key is a page key now*; back in Design from Operate the footer says
  which keys went off. In Operate the key is the console key and keeps
  working, and a page set that would land a page key on a live console key
  is refused (*F6 is Blackout on this computer: change page sets in
  Design.*). A page key is never given to a console key: give it **No job**
  first. Given on GO's, Back's or
  the Grand Master's control, that role gives it up (one job per control;
  Undo brings it back). Fade and stop and Clear the Selection still take
  Shift; a board without one can't have them.
- **The desk wins its keys.** A console key is static: no Virtual Console
  widget, show Grand Master input, channel group, speed master or encoder
  bank hears it.
- **The show's PIN guards them** (board Q436), as every desk change: at
  Student level giving, clearing or moving a console key asks for it.
- **All Surfaces ▸ GO, STOP and Hazards** lists them under **Console keys**, one fold per board
  (*Console Keys on iCON P1-M (10)*), each key with its job, where it stands
  and **Clear**. **Export…** / **Import…** carry them (the *.qlcdesk* file's
  version 2; a version 1 file from an older build sets the roles only and
  leaves the console keys as they are).

**An older show that keeps console jobs.** A show set up before this
version may keep its own Blackout, Blind or Sub GO on a board's keys. Until
they are moved:

| The show's console job is on a key where this computer has... | It does |
|---|---|
| **the same job** | nothing extra: one press, one Blackout (this computer's). Not listed. |
| **another job or a role** | nothing here: kept in the show, listed under **Who has it now** as *blocked on this computer*. |
| **nothing** | its job, as the show's (it says *this show* on the map). |

When such a show opens it asks (board Q433), **Move Console Jobs to This
Computer?**:

- **Move** -- each job goes to this computer, on the same key of the same
  board, and leaves the show (this computer's copy is live first, so a key
  never goes dead for a moment). A job this computer can't take (a
  protected key, another job of its own there) stays in the show, named.
  A key the show also uses for another trigger, at any place (F6 its
  Blackout everywhere and a cue's GO in Song 2), or that a Virtual Console
  widget or another of its listeners hears, stays the show's too (named): moved,
  the computer's Blackout would have the key alone in Song 2. The show file
  changes only when you save it. **Undo** in the next window (or **Undo the
  Move** in All Surfaces ▸ GO, STOP and Hazards) puts it back in one step, and takes off only what
  the Move gave this computer: a console key you gave since stays. With a
  PIN set, it is asked first.
- **Not Now** -- nothing changes; asked again the next time the show opens.
- **Never for This Show** -- nothing changes, and this computer does not ask
  again for that file.

A computer key's job (*F5 is Sub GO*) stays the show's. The question comes
only in Design, never while a show runs in Operate.

## The surface map

**Each board you patch is drawn as it is, every control where it sits,
with what it does now.** It is the board's **Keys** tab in
**Control ▸ Control Surfaces…**, one map per board (pick it in the list), for the **Akai
APC40 mk2**, the **Akai APC64**, the **PMJ Blackout X1**, the
**MaizeDMX Playback Controller** and the **PreSonus FaderPort 2**. The footer has a chip per drawn board
(**APC40**, **APC64**, **PMJ**, **MaizeDMX**):
a click opens its map.

- **Where GO is, at a glance.** The line over the map says this computer's
  fixed jobs on that board: *GO is PLAY · Back is RECORD · STOP is STOP ALL
  CLIPS · GM is MASTER*. Those controls are drawn in their own colours, the
  role's name on them: **GO** green, **Back** blue, **STOP** red, **GM**
  amber. A role this computer has on another board says so (*GO is on APC
  MINI*). A role it has nowhere says *No STOP on this computer yet.* with
  **Set Up STOP…**, which starts that role's **Learn…** above.
- **Used or free, at a glance.** A control that does something is a solid
  cap in its colour with a bright edge and its job in white; one that is
  **free** is hollow, a thin grey outline with only the name the board prints
  on it. It is the same with the board plugged in or not.
- **The colours say whose job it is.** **This computer's desk** (STOP, GM,
  GO, Back, the same in every show); **this computer's keys** (Blackout,
  Blind, green); **the board's own** (what the PMJ's own controls do: *Level
  1*, *Select 1*, *Blackout*; blue-grey: they come with the board); **this
  show** (teal: a trigger, a hit by its place, a Virtual Console input, the
  encoder bank, a speed master, the show's Grand Master or emergency stop:
  the name on the control). A trigger or hit armed only at a place that is
  not live now (another cue, another list) is outlined in its colour with a
  dark middle; hover it for its place. Hover any control for what it does and
  where it is set up.
- **Live.** Press or move a control on the board: it lights on the map, a
  fader or a knob with where it is now. The GM shows **Pick up** while it
  waits for the fader (see [A fader is picked up before it follows](#a-fader-is-picked-up-before-it-follows)).
  A press that no control on the drawing hears lights nothing; the line over
  the drawing then names what came (*Heard from the board, not on its map:
  Note 120 …*): the board is in another mode or layer than its profile
  expects (on the P1-M, another iMap layer).
- **The lights.** Each light on the map is what the app last sent the
  board (its colour on the APC40's pads): if the map and the board differ,
  the board did not take what it was sent.
- **Default roles.** A board's type can come with this computer's roles: the
  first time an **APC40 mk2** is patched here, **PLAY** is GO, **RECORD**
  Back, **Shift + STOP ALL CLIPS** STOP and the **MASTER** fader the Grand Master;
  on the **MaizeDMX Playback Controller** its **GO** and **BACK** keys, **X10 + X9**
  together STOP and the **GM** fader; on the **APC64**, as on the APC40, **PLAY**
  GO, **RECORD** Back, **Shift + STOP ALL CLIPS** STOP, and touch strip 8 the Grand
  Master; on the **APC mini mk2** the top scene key **Clip Stop** is GO,
  **Solo** Back, **Shift + Stop All Clips** (Scene 8) STOP and **Slider 9** the Grand Master; **Left** and **Right** page the faders (Colour, Move), lit when there is a page that way;
  on the **LPD8** and **LPD8 mk2** **Pad 4** is GO, **Pad 3** Back, **Pad 8**
  STOP with **Pad 1** held as Shift, and knob **K1** the Grand Master
  ([the LPD8s](#the-akai-lpd8-and-lpd8-mk2)).
  A role you have learned already (on any board)
  is never changed, a control the open show already uses keeps its job
  (that role is left for you to learn), and a board is set up once: a role
  you clear stays cleared. The PMJ Blackout X1's **Go**, **Back** and **Master** are its own
  (the board's overlay does them) and are drawn as GO, Back and GM.
- **The profile comes with the device.** A board patched with no profile
  gets the one made for it, by the name the system gives its port: **APC40**,
  **APC40 mkII**, the **APC64's DAW port**, **APC mini** and **mini mk2**
  (its *Control* port), the **FaderPort 2** (*PreSonus FP2*), the **LPD8**
  and the **LPD8 mk2** (*LPD8 mk2*). A profile you
  pick yourself is kept. The MaizeDMX's port is *USB2.0-MIDI*, a name many
  boxes share, so it is never chosen by name: pick its profile. The
  profile's init follows at once (the APC40 mkII's Ableton mode, the APC64's
  display), so a board that was patched with no profile starts working when
  it is patched or the show is opened.
- **An older copy of a profile in your folder.** A profile of the same name
  in your user folder is used before the built-in one, unless it no longer
  holds to the board's drawing (the old QLC+ APC40 mkII profile, without the
  knobs on the track channels): then the built-in one is used, your file is
  left as it is, and the **Controller setup** line under Control surfaces
  says which file and why. Rename your copy to keep both.
- **Another board takes over.** When the board that holds this computer's
  GO, Back, STOP and Grand Master is gone (unplugged, not here) and a new
  surface with defaults for them is patched or found, the roles move to it
  by themselves; the notice line says so (*GO, Back, STOP and Grand Master
  moved to APC64 from FaderPort 2.*) with **Undo**, which puts them back,
  keeps them there and also undoes that board's automatic set-up (one
  click, one set-up undone). While the old board is still plugged in nothing moves:
  the new one gets only the roles nobody holds, and the rest when the old
  board lets go of them (cleared, or its Learn replaced). Its own STOP key
  or fader then says where that job is (*FaderPort: this computer's STOP is
  on APC64 DAW (APC64). Click it on this board's map to move it here.*)
  rather than doing nothing silently.
- **A board's lamps stay on its own port.** Its feedback line follows the
  port by name: when another MIDI port goes, or the board itself is
  switched off and on, the lamps never land on whatever port took its place
  in the list (a network session, another board); they come back with it.
- **A board with no drawing** (an APC mini, a fader box) is named in one line
  under the maps; what its controls do stays in the rows below.
- **Drawn like the board.** Each map keeps the real board's proportions and
  its parts: round knobs and encoders, wide clip pads, square pads, long
  fader slots, round transport keys, and the groups the panel prints
  (**DEVICE CONTROL**, **SCENE LAUNCH**, **BANK SELECT**) outlined with their
  names. The **PMJ Blackout X1** has its Master fader on the left under the
  3 x 4 grid of keys, with **Back** and **Go** under it, and four
  big encoders over ten strips (a row of keys, the Load keys, the faders, and
  two rows of keys under them). The map is drawn by the app, not copied from
  a photo. Each drawing is held to the maker's published size and control
  counts, and pads and keys are drawn at the size and spacing measured on the
  board (the APC mini mk2's wide flat pads, the APC64's square ones, the
  APC40 mkII's wide clip pads). Measured on real boards (2026-11-30): the
  FaderPort 2 is 5.6 × 8 in (141 × 204 mm), tall, its fader on the left; the
  MaizeDMX is 6.7 × 6.3 in (170 × 160 mm); the APC mini mk2's Scene keys and
  Track keys are each 0.28 × 0.28 in (7 × 7 mm);
  the APC64's Velocity, Probability, Mutate, Save, Save To and Stop All are one
  column right of the pads, under the scene-launch keys (two of the eight slots
  are blank). Where the board prints a second job under a key (the
  APC mini mk2's *Stop All Clips* under Scene 8, *Volume* under Track 1), the
  map prints it small under the key too, and keys the board has but the app
  never hears (the APC64's mode keys, the LPD8 mk2's four mode keys, the
  FaderPort 2's Next, Link, Pan, Channel and Scroll) are drawn dashed.
- **A table of the controls.** Above each map is a table in the look of the
  Connections lists: one row per control, with **Control**, **Page**,
  **Job**, **Lamp** and **Picks up** (a fader that waits to reach the value
  before it moves it). Click a heading to sort (numbers sort as numbers:
  *Clip 1-2* before *Clip 1-10*); type in **Filter the controls** to narrow
  it to a name, a job or a page. A row you select is the control outlined on
  the drawing, and a control you click on the drawing is the selected row.
- **Click a control to give it a job.** A click on a key offers **GO**,
  **Back**, **STOP (all off)**, the show's board jobs (below), **Page ◀**,
  **Page ▶** and a key for each page; on a fader, **Grand Master** and the
  fader jobs; on a knob or encoder the page decides. Every list ends with
  **Other… (Assign to Control)** (it tells you how to assign a scene, cue or
  hit to the control) and **No job**. The job ticked is the one it has; a job
  with a number (a group, a cue, a speed master, a time) is a submenu, and
  its name says the one chosen. GO, Back, STOP and the Grand Master are this
  computer's desk (the same as **Learn…**, without the press); the page keys
  are this computer's too; the board jobs are the show's, saved with it. A
  control has one job: giving it another takes the first one off it. The last
  change has an **Undo** at the foot of the list. In Operate, a show with a
  PIN asks for it first, as **Assign to Control…** does.

### What a control can do

Each job below is kept where its kind says ([Console keys](#console-keys-this-computers-in-every-show)):
GO, Back, STOP, the Grand Master and the console jobs -- Sub GO, Next /
Previous Song, Tap, Blind, Edit Live: Store, Record into Cue, Update Cue,
Blackout, Fade and Stop, Clear the Selection, Cycle, Effect Speed and Effect
Size -- are **this computer's**,
in every show; Jump to Cue, Flash a Group, A Group's Level and Spotter
Status are **this show's**.

| On a key | What a press does | Its lamp |
|---|---|---|
| **GO**, **Back** | GO or Back on the Run tab's list (this computer's desk). | Ready while there is a cue to play. |
| **STOP (all off)** | The emergency stop. On a board that asks for it (the FaderPort 2, the APC mini mk2), only with Shift held: **Shift+Stop**; the P1-M and the PMJ take two keys pressed together (**STOP + RECORD**, **Seq + O**), see their sections. | Lit; blinks after a stop. |
| **Sub GO** | Sub GO on the Run tab's list: the next sub-cue of the cue playing; on a cue with no sub-cues, its hits ([Sub GO fires a cue's hits](show-tree.md#hits-busking)). From a board's key (the X-Touch's **F1**) a hit stays up while the key is held, whatever the hit's own Toggle, and always for its **Hold**; then it ends by itself: a look that stays on is a sub-cue's job. | Blinks (bright where the board has no blink) while a press would fire the next sub-cue or, in Operate, a hit; on while that hit is on; dark when a press would do nothing. |
| **Fire Hit ▸ The cue's H1** to **H10**, **Show hit 1** to **10** | Always that hit, while the key is held: the board's [hit keys](show-control.md#hit-buttons), changed for this show. The key that had it is free. **All Hit Keys Back to Default** undoes them all. | Dim with a hit to play, bright while it plays, dark with none. |
| **Fire Hit ▸ The cue's hits in turn** | In Design, plays the hits of the cue you are viewing in turn, each while the key is held: **H1**, the next press **H2**, then round again. They show over that cue as a preview: machinery and hazards stay as they are. Another cue starts at its own H1. With a hit selected it plays that one; a cue with no hits of its own takes its song's, its list's, the production's, then *everywhere*'s. After a GO, and in Operate, it fires the hits armed now, for real. The one it fires next is named on the X-Touch ([Show Tree mode](#show-tree-mode-audio-track), *Which hit goes next*) and outlined among the Show Tree's hit buttons. Let go, the hit waits out its **Hold** (a tap shows for at least a fifth of a second), an effect set to run once plays to its end, and it fades out ([Hits](show-tree.md#hits-busking)). No board has it from the start: each hit has [its own button](show-control.md#hit-buttons). | Ready while a press has a hit to fire; running while it is on; dark when there is none. |
| **Next Song**, **Previous Song** | The next (or previous) song's first cue is put on standby in the Run tab's list. Nothing plays until GO. | Dark when there is no song that way. |
| **Jump to Cue ▸ N** | GO cue N of the Run tab's list. | Ready while it can play. |
| **Flash a Group ▸ N** | While held, the group's lights are at full (the dimmer, or red, green, blue and white). Let go, they are back. It may work in one place only -- a song, a cue, a list -- set in the Control Map table's **Works**, so pad 5 can flash the truss in song 2 and the floor in song 3 ([Where a trigger works](#where-a-trigger-works)). | Bright while held; dark where it does not work now. |
| **Tap the Tempo ▸ N** | Taps speed master N: its tempo from your last taps. | Ready. |
| **Blind** | The toolbar's **Blind** button: a mute in Design, the Blind view in Operate. One press on, the next off. | Bright while Blind is on. |
| **Spotter Status ▸ N** | Nothing: a lamp only. The pad shows spotter N's state in a colour and a blink ([Spotter status on a board](#spotter-status-on-a-board)). A press only names the spotter and the state in the footer; it never holds, arms or kills. Works in Design and in Operate. | NO PHONE, SAFE, STANDBY, READY, REFUSED, ACTIVE, CUT or ARMED. |
| **Edit Live: Store** | Edit Live's **Store**: the trims are kept in the cue's looks (one undo step). Nothing to store, it says so. | Ready while there are trims. |
| **Record into Cue** | What the board's encoders turned on the layer open in the Show Tree is kept in that cue, as its own values (one undo step). Design only: in Operate it does nothing and the footer says why ([Record into a cue from a board](#record-into-a-cue-from-a-board)). | Ready while turns wait to be kept. |
| **Update Cue (Shift+)** | The same turns kept where the cue's values come from: on a layer only carried into the cue, the cue it tracks from, so the change carries on from there. **Hold Shift and press the key.** Design only. | Ready while turns wait to be kept. |
| **Blackout (Hold 1 s in Operate)** | Blackout on, the next one off. In Operate, **hold the key for 1 s**: the footer shows it arming. In Design one press. The hold follows the **Blackout key guard** ([A Blackout key](#a-blackout-key)). | Bright while blacked out. |
| **Fade and Stop (Shift+) ▸ N s** | Everything fades out over N seconds and stops, as the toolbar's **Fade and stop**. **Hold Shift and press the key.** | Ready while something runs. |
| **Clear the Selection (Shift+)** | The fixtures selected in Build are let go of. **Hold Shift and press the key.** | Ready while fixtures are selected. |
| **Design / Operate** | The mode button's job. In Design a press goes to Operate (with the mode button's own checks). In Operate **hold Shift and press the key** (a mode switch there takes two controls): Shift is the confirmation, so a quiet show goes straight back to Design with no question on the screen. A running show still asks, and so does a PIN set to be asked for there, as the mode button does. The screen's mode button always asks *Go back to Design?* (Stay in Operate is the default). Optional: no board has it until you give it a key. | Ready in Design; bright (the board's blink) in Operate. |
| **Page ◀**, **Page ▶**, **Page: name** | The board's page (this computer's). | Lit while there is a page that way. |

| On a fader (a knob: the Grand Master only) | What it does |
|---|---|
| **Grand Master** | The Grand Master (this computer's desk). On a fader or a knob only (board Q368), never a key or a pad -- a button would put the stage at full on the press and black on the release -- nor an endless encoder, which sends steps, not a level. |
| **A Group's Level ▸ N** | Group N's master: its lights scaled by the fader, as the Grand Master scales everything. Giving the job turns the group's master on, at full, so nothing changes until you move the fader. It waits to be picked up: bring the fader to the group's level (the footer says where) and it follows. All the way down is always taken at once. A board that has just come back does not move it. |
| **Effect Speed ▸ N** | Speed master N's rate: the middle is the tempo as set, the top twice it, the bottom stopped. It waits to be picked up: until the fader reaches the rate, the footer says where to move it. |
| **Effect Size** | How far every playing effect goes over what is under it: the top as made, half way half as far, the bottom none. Picked up at the top (where it starts). Not saved: it is the fader's place. |

A knob or encoder turns what the page says, unless you make it the Grand
Master.

**Only the show's jobs have a place.** **Flash a Group** is about the show,
so it may work in one song, cue or list (its **Works**). Every other job is
the console's -- Sub GO, Next and Previous Song, Blind, Blackout, Fade and
stop, Clear the Selection, Edit Live: Store, Tap the Tempo, the effect
faders, pages -- and works everywhere, always: a Blackout that works in one
song only would be a trap. Their **Works** offers only *Everywhere*.

**A Grand Master on a button or an endless encoder is not used.** A show
saved with its Grand Master's input on one loads without it. This computer's
Grand Master kept on one (an earlier build, a learn with no profile) is not
used there, and the footer and the board's **Board Log** say *Grand Master
on … not used* -- it is kept, in case the board's profile was set wrong for
a moment, and forgotten (*… dropped*) only when the profile and the board's
drawing both say it is a button or an encoder.
Give it a fader on the map.

**Two controls for the dangerous ones.** Fade and stop, Clear the
selection and Update Cue never fire on one press: hold the board's **Shift** and press the
key, as Shift+Stop. A press alone does nothing and the footer says
*Fade and stop takes two controls: hold Shift and press …*; a Shift pressed
and let go first does not count. A board with no Shift key (the PMJ)
cannot be given them: the list greys them out with *needs a
Shift key*. The **APC40 mkII**'s **Shift** (bottom right, beside **Bank**) is
its Shift; the **FaderPort 2**'s is its own. Blackout is held instead
([A Blackout key](#a-blackout-key)), so every board can have it.

### Record into a cue from a board

A board can write a cue, not only run it. In **Design**, open a layer in
the **Show Tree** (click its row under a cue): the board's encoders (the
Encoder bank -- the P1-M's and X-Touch's V-Pots by default) now turn **that
layer**, and the layer's page says so: *Encoders — Intensity · cue 2.0.1
Curtain · layer Steps*. What they turn:

| Bank | Encoder | On the layer |
|---|---|---|
| Intensity | Intensity | its level |
| Colour | any | steps through the colour palettes |
| Position | Pan, Tilt | moves it (not a layer aimed at a stage target: focus a fixture for that) |
| Beam | Zoom, Focus | its zoom and focus |
| Gobo | Gobo | steps through the gobo palettes |

Hold an encoder's push while you turn it for a fine step. The other
encoders say *… is not turned on a cue layer from a board*.

A turn is **not in the show yet**: it waits on stage over the cue, and the
page's line says *1 change not kept: Record into Cue keeps them*. Then:

- **Record into Cue** keeps it in **that cue**, as the layer's own values
  (a layer that was only carried in becomes the cue's own). One undo step;
  the footer says *Recorded 1 change into cue 2.0.1 Curtain*.
- **Update Cue** (Shift + its key) keeps it **where the cue's values come
  from**: on a layer only carried into the cue, in the cue it tracks from,
  so the change carries on through every cue after it. On the cue's own
  layer it is the same as Record.
- **Drop** (on the layer's page) lets it go: the stage goes back to the cue.

The changes stay with the cue they were made on. Open a layer of another
cue and the line says *1 change on cue 2.0.1 Curtain not kept*; the
encoders do nothing there until you record or drop them. Both keys are lit
while there is something to keep.

**Design only** ([rule 8](#the-rules-for-a-surface)). Going into Operate
lets the turns not kept go, and the footer says so; in Operate the encoders
are off and **Record into Cue** and **Update Cue** do nothing but say *off
in Operate*. One tool on the rig at a time: while a pad's **Focus this cue** or
**Quick focus** is on, the board's turns are refused and told why, and
while the board has changes not kept, the pad's Focus this cue is refused
until you record or drop them. An emergency stop lets the board's changes
not kept go, and no turn lights the rig until the stop is over.

On a **reusable** layer or cue, the first Record into Cue (or Update Cue)
says where else it is used; press the same key again to change it there
too, or **Drop**.

They come on these keys the first time the board is plugged in here
(this computer's console keys): the **iCON P1-M**'s **LOOP** and **LATCH +
FF**, the **X-Touch**'s **RECORD** and **SHIFT + REPLACE**, the **APC mini
mk2**'s **Scene 4** and **Shift + Scene 5**. Any other board: give them on
its map. In Design the **Update Cue** key pressed **alone** is
[Replay](show-tree.md): the cue you are editing plays again from the end of
the cue before (the X-Touch's **REPLACE**), and the key is lit while there is
one to replay. A board set up
before gets a new job once, and only on a key that neither this computer nor
the show uses. The P1-M's **RECORD** is half of its stop (**STOP + RECORD**), so
it never records.

### Riding a layer

A fader can **ride a layer** of the Show Tree: it sets the intensity of
that layer's fixtures in the cue on stage, as a value (the layer's level,
not a scale of it). It is a live override, like a master: nothing is
written into the show until you **Store** it.

- **What it rides**: the dimmers of the layer's fixtures (its intensity
  channels only; colour, position and beam are left as the cue plays
  them). A fixture with **no dimmer** (an RGB bar, a pixel head) is ridden
  by its colour, as its look's Dimmer dims it: its level is that Dimmer,
  the ride scales what its colour plays (a colour effect keeps moving
  under it), and Store writes a **Dimmer** look on it, never its colour.
  A layer with pars and bars rides both. A layer with neither a dimmer nor
  a colour is not ridden.
- **The cue on stage**: in **Operate** the running cue; in **Design** the
  cue you have selected (its preview), or the running cue while a GO holds
  the preview.
- **Picked up first**: the fader does nothing until it reaches the level
  the layer plays now, then follows ([pick-up](#a-fader-is-picked-up-before-it-follows)).
  From there it can go anywhere, up to full, brighter than the cue was
  written.
- **On top of the cue**, at Edit Live's place: over the cue lists and the
  preview, under Highlight, Flash, Focus and Park. The Grand Master and
  Blackout still apply, and the cue list's master scales it as it scales
  Edit Live's trims (from where the master was when you picked the layer
  up), so a ride is never brighter at a lower master.
- **It drops** -- at once, no fade, and the cue plays as written -- at a
  GO or Back that changes the cue on stage, when the list stops, at ALL
  OFF, at a switch between Design and Operate or of the board's mode, when
  the show closes and when the layer leaves the cue. In Design, selecting
  another cue (or none) drops it as a GO would. The fader is not followed
  after that until it is picked up again.
- **Store keeps it**: the level is written into the look that sets the
  layer's dimmer in that cue -- the ridden layer when it sets it, the
  earlier cue it tracks from when the level tracks -- the way Edit Live's
  Store keeps a trim. **One undo step**; the footer names what was stored
  where. The ride stays on stage until the cue changes.

### Spotter status on a board

A pad can show **where a spotter is** for the whole crew to see: **Spotter
Status ▸ N** is a **lamp-only job** (spotter N of the show's list, the order
of **Settings ▸ Hazards ▸ Edit…**). It is saved with the show, so it
works in **Design and in Operate** alike. **Put the Spotters on This Board**
(under the board's map, on the APC mini mk2 and the APC40 mkII) gives every
spotter of the show one pad each, on the board's free pads, top row first
and left to right, and says which pads. It never takes a pad that has a job,
a desk role, a page key or the Shift key; with too few free pads it puts
none and says how many it needs (**No room**). **Undo** takes them off
again. Spotters already on the board stay where they are.

A pad **never does anything**. Pressing one puts the spotter's name and
their state in the footer (*SL pyro: READY*) and stops there: it never
holds, arms, fires or kills, so a stray hand on the operator's board cannot
touch a hazard.

Every state has **a word, a colour and a blink**, so a pad is never read by
colour alone. The words are the phone page's and the Run tab's:

| State | Means | Colour | Blink |
|---|---|---|---|
| **NO PHONE** | no phone is paired and answering for them | dark | none -- **red, fast flash** when a call is out and they are not there to answer it |
| **SAFE** | their phone is there; not holding, nothing called | green | steady |
| **STANDBY** | the call is out and they are not holding yet | amber | slow pulse |
| **READY** | holding after the call: their part of the GO is in | yellow | steady |
| **REFUSED** | they were holding before the call: let go, then press again | red and white | alternating |
| **ACTIVE** | their hazard is out now | red | steady |
| **CUT** | they let go mid-cue, or the limit cut it | white | dim |
| **ARMED** | their Running hazard is armed (the laser safety officer): **it runs on its cues** | yellow | slow blink |

**Which boards.** The job is offered only on a **colour pad** of a board the
console has a colour table for, and the pad's menu says so elsewhere; it is
refused on a board's Shift key too. The APC mini mk2 and the APC40 mkII (colour is the
velocity; the board's own MIDI-channel patterns do the pulse and the blink;
the APC64's and the other boards' lamps have no colour table, so it is not offered there)
and the Launchpad MK2, Mini MK3 and Pro (the board pulses; every other
blink is stepped by the console, four times a second). Two colours by turns
(REFUSED) are always stepped by the console. **Fallback:** where a pad has no
colour table (a job in a show file on a single-colour key), the console
steps **on and off** only, never colour or a dim level: **ACTIVE is the only
steady light**; NO PHONE is dark; every other state blinks, and some share
a blink (READY and REFUSED, and a NO PHONE that a call needs, flash alike).
Press the pad to read its state in the footer or its tooltip. A pad whose spotter is gone from the list is dark.

**The iCON P1-M writes the words on its screen.** On the P1-M the spotters
go on its touchscreen's **Spotters page**, the page its **green** layer key
brings up: each panel says the spotter's **name** on its first line and the
**state word** on its second (*SL pyro* / *READY*), and the panel's light is
**off** (NO PHONE, SAFE, CUT: nothing needed), **flashing** (STANDBY,
REFUSED, and NO PHONE when a call needs them: a hand is needed) or **on**
(READY, ACTIVE, ARMED: holding or out). The words carry the state, so no
colour is needed. See [The Spotters page](#the-spotters-page-the-p1-ms-green-layer).

### A stop is never one control

A board's emergency stop is never on a single control that a hand can hit
by accident. Each board asks for two (the keyboard's and the footer's stop
stay one press).

**The printed STOP key alone is an ordinary stop** (board Q397): it releases
the running cue lists as the Run tab's **Stop** does, each fading out with
its cues' fade out. It is never ALL OFF, never a Blackout and never the
emergency stop, and the STOP lamp does not light for it (that lamp is the
emergency stop's). The footer says *FaderPort: cue list released. Shift +
STOP stops everything.* (a chord board says its chord). Within a second of a
GO the double-GO guard holds it and the footer says *STOP held by the
double-GO guard. Press it again.*; the emergency stop is never held. Once
everything has stopped, by this board or any other way, those lines go from
the footer by themselves. With nothing
running: in Operate the footer says the board's chord, in Design nothing
happens and nothing is said. A mixer board's STOP in its Timeline mode (the
P1-M's FLIP) keeps its Timeline meaning. The same STOP pressed while this
computer's STOP is on another board releases the lists too; with **Shift**
held it is the emergency stop wherever the STOP role is.

| Board | The emergency stop | In Operate with nothing running, a key alone says |
|---|---|---|
| **FaderPort 2** | **Shift + Stop** | *FaderPort: Shift+Stop stops.* |
| **APC mini mk2** | **Shift + Scene 8** (printed *Stop All Clips*). **Shift** is a Shift. After a stop **Shift + Scene 1** releases it | *APC mini: Shift + Scene 8 stops.* |
| **iCON P1-M** | **STOP + RECORD** pressed together, in either order, on every touchscreen layer | *P1-M: STOP + RECORD stops.* |
| **PMJ Blackout X1** | **Seq + O**, in either order. Seq alone is Blind (when you let go), O alone the Blackout key; together they are only the stop | |
| **APC64** | **Shift + Stop All Clips** (Launch 8). After a stop **Shift + Play** releases it | *APC64: Shift + Stop All Clips stops.* |
| **LPD8 / LPD8 mk2** | **Pad 1 + Pad 8** | *LPD8 mk2: Pad 1 + Pad 8 stops.* |

A learned STOP on any other key of a board with a chord is refused alone too,
with the chord's words, and a STOP can not be learned on a board's Shift.
The chord is heard with no role set (Identify Lamps, a PMJ-only rig) and the
desk's review lists it as always on. A board's layout file says it: `"shift"`
and `"guards"` for a Shift, and `"stopChord": [a, b]` for two controls held
together. A show that was
saved with the APC mini mk2's stop on its bare Shift key (an earlier build)
gets it moved to **Scene 8** the next time the board is seen.

### A Blackout key

Every board key that turns Blackout on or off follows one setting, the
**Blackout key guard** (**Settings ▸ Control Surfaces**, this
computer's): a Blackout job from the map on any board, the PMJ's **O**, and
a Virtual Console Blackout button played from a board.

| Blackout key guard | In Design | In Operate |
|---|---|---|
| **Guarded in Operate only** (the default) | One press. | Hold the key for 1 s. |
| **Always guarded** | Hold the key for 1 s. | Hold the key for 1 s. |
| **Never guarded** | One press. | One press. |

Held, the footer says *Blackout: arming — keep holding O for 1 s.* (*Blackout
off: arming …* when it is on); at 1 s it changes and the footer says
*Blackout on* or *Blackout off*. Let go sooner and nothing changes: the
footer says *Blackout not changed: let go too soon*. A board unplugged while
its key is held changes nothing, and a board that comes back reporting its
Blackout key held (its state dump on a replug or a wake) changes nothing
either: let go of the key and press it again. One key arms at a time, and a
key still held that sends another value (a pad's pressure, a key repeating)
is the same press: it never toggles Blackout back. What the hold does is
decided at the press: armed to turn Blackout on, it never turns it off
because someone clicked the toolbar meanwhile. An emergency stop or a
switch between Design and Operate lets go of an arming.

A Virtual Console Blackout button's own computer key is a Blackout key too:
its release is the key's, whatever modifier was let go first, and a key held
as the Virtual Console or the app loses the keyboard (or the mode changes)
is taken as let go.
A **Stream Deck** through Companion has a **Blackout (hold 1 s)** preset:
held for a second, like **ALL OFF**, whatever this setting says. The phone
and web pages' Blackout acts at once, as a click on the screen does.

**A momentary key only.** Blackout is never given to a fader, a knob or an
encoder, and **Learn** refuses a latching button (one that stays on after a
press: its "on" would meet the hold by itself), saying *looks like a latching
button*; set the button to momentary on the controller. A show saved with
Blackout on a fader or knob loads without it, and the board's **Board Log**
says *Blackout on … dropped*.

The emergency stop is not Blackout: it is never held, whatever this says.
The toolbar's **Blackout** button and its shortcut are on the screen, not a
board: they act at once, as a click on a Virtual Console Blackout button does.

Decided: **Blind** and **Edit Live: Store** are one press. Blind never
darkens a live show (in Operate it is the Blind view; in Design a mute you
see on the screen at once), and Store is one undo step that only keeps what
you trimmed, and does nothing when there is nothing. Neither can hurt the
stage.

In Design, a control the board's page uses (the APC40's faders 1 to 6 and 8,
its first two track knobs) does the page's job; its board job waits for
Operate, as a show's trigger does.
- **Page ◀ and Page ▶.** A board with pages (the APC40 mk2, the APC64, the
  PMJ, the MaizeDMX) has its page keys chosen here: give any key **Page ◀**
  or **Page ▶**, and a key of its own to a page. They are lit while there is
  a page that way, a key has one job (giving it another takes it off the
  first), and they are kept for this computer. The footer's chip and the
  map always say the page (*APC40 · Move*, in Operate too, where the page
  waits for Design); click the page name on the chip to pick one. A page change lights the chip for
  a second, so a board with no lamps and no screen still shows it; the page
  keys' lamps show it on the board, and a board's own screen is written
  with it where its device setup supports one (not built yet).
- **Print Key Labels….** Under the board's name. One dialog makes everything
  you stick on or keep beside the board:
  - **Sheet (PDF).** A cut-out for each key of each page, at the key's real
    size, with what the key does on that page. The pads of the **APC mini
    mk2**, **APC64** and **APC40 mkII** (clip pads and the clip-stop row) are
    cut at the size measured on the board and laid out at its real pitch, so a
    strip of labels goes on in one go; the other keys are the drawing's size.
    **Paper** is US Letter or A4 (the locale's to start). Print at 100%, never
    "fit to page". **Fader strips** (a strip for each row of faders, 12 high,
    cut to sit under them, one cell a fader) and the **Legend card** (one page
    for each page of the board: the board drawn with each control's job on it,
    at its real size when it fits the paper, else scaled; laminate it and keep
    it beside the board) can each be switched off.
  - **Ink** (the sheet's label type). What the keys are decides the choices.
    **Frosted backlit pads** (APC mini mk2, APC64, APC40 mkII): *On top of the
    pad (paper or vinyl)* keeps the pad's colour round the label; *Clear film:
    the light shows through the letters* has black ink only, a dashed cut guide
    and crop marks, the legend centred, so the whole pad lights through (clear
    laser or inkjet film, or clear TZe tape). **Solid unlit pads** (LPD8): *On
    top of the pad*, plain paper or vinyl. **Backlit caps that come off** (the
    PMJ's Cherry MX): *Clear film* on a clear cap, centred on the light, or
    *Covers the whole key (hides the old label)*, the size of the cap (18.5
    across). **Keys that come pre-labelled** (FaderPort 2, P1-M, MaizeDMX):
    *Covers the whole key* is the first choice, so the maker's legend does not
    fight ours; the legend card says where its legend and our job differ.
    **Output** switches between the sheet and tape; with tape chosen, Paper,
    Ink, Fader strips and Legend card are not shown. Every page keeps the
    printer's margin, and the legend card is scaled to fit inside it.
  - **Tape.** One label a key on TZe tape, from 6 mm (¼ in) to
    24 mm (1 in) wide, for a Brother P-touch CUBE, at its 180 dpi, saved as a
    PDF or as pictures, or printed. Use clear TZe on backlit pads.
    **On a Mac**, **Print…** goes straight to a **P-touch CUBE Plus
    (PT-P710BT)** over USB or Bluetooth: see
    [Printing to a P-touch on a Mac](#printing-to-a-p-touch-on-a-mac). On
    Windows and Linux it opens the system's print dialog, with the Brother
    picked when it is installed. A board whose keys come named (the X-Touch,
    P1-M, MaizeDMX, nanoKONTROL2, FaderPort 2) gets a label only for the keys
    that do another job here, and none for the P1-M's touch-screen keys.
  - **Label strips** (0.7). With tape chosen, **Labels** picks *A strip over
    each row of printed names that differ* or *One label a key*. Some boards
    print their keys' names on the panel beside them; on the **X-Touch** the
    F1 to F8 row and the MIDI to USER row do other jobs here (Sub GO, ◀ Song …;
    MIDI picks Cues, INPUTS the Timeline), and, once you give their keys jobs,
    the CONTROL to ENTER row (the hazard keys, [below](#this-computers-desk))
    and the MARKER to SOLO row, both on ⅜ in (9 mm) tape. The SHIFT
    to UNDO row's names sit in a gap about ³⁄₁₆ in (5 mm) high, too small for
    any tape, so its words ride on the CONTROL to ENTER strip: two lines a
    key, ▲ the key above over ▼ the key below (SAVE over CANCEL, READ over
    TOUCH). Each SHIFT row key sits straight above its CONTROL row key. A strip covers a row's printed names
    from the first key whose job is not its name to the last, a cell a key at
    the board's spacing, with a cut line at each end and a tick where one key
    ends. A key whose job is its name prints its name; a key with no job,
    nothing. No row whose names fit gets a strip. Which rows can take one is
    in the board's file (`keys.json`, *strips*). The X-Touch's spacing was
    measured on a real board (F1 to F8, 4 ⅓ in (110 mm) centre to centre; the
    names under the keys about ¼ in (5 mm) high): hold the first strip to the
    keys before you print the rest.
  - **Narrow rows, narrower tape.** A row can name its own tape in the
    board's file (`tapeMm`), for a gap too small for the tape you pick:
    ⅜ in (9 mm) TZe prints its words ¼ in (7 mm) high. The dialog says which tape to
    load for which rows, the rows of one tape together, and **Print…** asks
    for each tape in turn, so it's one swap.
  - **Boards with the names on the keys** (the MaizeDMX, P1-M and
    nanoKONTROL2). Their strips go beside the keys, in the clear space of the
    panel, and the dialog says which side:

    | Board | Row | Goes | Tape |
    |---|---|---|---|
    | **nanoKONTROL2** | S 1 to S 8 | above the keys | ⅜ in (9 mm) |
    | | R 1 to R 8 | below the keys | ¼ in (6 mm) |
    | | REW to REC | above the keys | ¼ in (6 mm) |
    | **iCON P1-M** | CH to Flip | above the keys | ¼ in (6 mm) |
    | **MaizeDMX** | 1 to 10, and ◁ (Left) 1 to 10 | above the keys | the one you pick |

    The hit keys say the show's [hit buttons](show-control.md#hit-buttons):
    **H1** to **H10** for the cue's own hits, **Show 1** and up for the others.
    Click a key on the board's drawing to change its hit, and the next strip
    you print has the new name.

    The nanoKONTROL2's sizes are from KORG's own picture and published size,
    so hold the first strip to the keys. The MaizeDMX's spacing isn't measured
    yet: the dialog says so, and no strip is offered when it is plugged in.
    The nanoKONTROL2's M keys have a slider on each side and the P1-M's other
    rows are about ³⁄₁₆ in (4 mm) apart, too close for a strip: choose *One
    label a key* for those, on ⅜ in (9 mm) tape for the P1-M.
  - **On first connect.** The first time such a board is set up on a
    computer, a small window asks *Print label strips?* **Print Label
    Strips…** opens this dialog on ½ in (12 mm) tape; **Not Now** asks again the next
    time the board is set up; **Don't Ask Again** remembers. It never takes
    the keyboard, so a board plugged in mid-show doesn't get in the way.
  - **When a key's job changes.** What each printed (or saved) strip said is
    kept on this computer. When the board is set up again or a show is
    opened, and a key in a printed row now does something else (the show
    gave it a job, a hazard key was learned on it), or a row needs a strip it
    never had, the same window names the keys (*LATCH: Hazard arm, had
    nothing*) and **Print Label Strips…** prints only those rows. **Don't
    Ask Again** stops these too. A key's words are compared only in the
    board mode they were printed in.
  - **A hazard key is never the board's.** A key you learned as Hazard hold,
    arm or kill does that in every board mode, even where a mode would use
    it (CYCLE in the Timeline), so a key the board takes over later can't
    take the deadman away.

  #### Printing to a P-touch on a Mac

  Brother has no Mac printer driver for the P-touch CUBE Plus (PT-P710BT), so
  it is never in the Mac's list of printers. qlcconsole prints to it by
  itself (0.7):

  1. Turn the printer on and connect it to the Mac with its USB cable. Or
     pair it in **System Settings ▸ Bluetooth** (PIN 0000 if it asks); the
     first time you print, let qlcconsole use Bluetooth. With both, USB is
     used. Over Bluetooth it takes one device at a time: disconnect a phone
     that is using it.
  2. In **Print Key Labels**, set **Output** to the tape that is in it and
     press **Print…**.
  3. It says how many labels and how much tape: press **Print**. Each label
     is cut as it comes out, after about 1 in (25 mm) of blank tape at the
     start.
  4. Label strips that take more than one tape print one tape at a time: when
     the first are out it says which tape to load for the next rows. With the
     wrong one in, it says so and asks again.

  The dialog says when they are printed, or what stopped them: the wrong tape
  in the printer, no tape, an open cover. The show goes on while it prints.

  **Through P-touch Editor instead** (another P-touch, or
  qlcconsole 0.6): Brother's **P-touch Editor** is free on the Mac App Store.

  1. In **Print Key Labels**, set **Output** to your tape and press **Save
     PNGs…**.
  2. In P-touch Editor, start a label on the same tape and import a picture.
     Leave the label's length on automatic, so the ends are not cut off.
  3. From 0.7 the picture comes in at its real size: leave it as it is. One
     saved by 0.6 comes in too large: with its proportions locked, set its
     length to the one **Print Key Labels** gives.
  4. Print.

  The key sizes follow **Settings ▸ Appearance ▸ Units**. The measured ones are from the
  owner's boards; the others come from the drawing's published size and the
  LPD8's 30 across is an estimate: check one against a rule before you cut a
  sheet (see **Key labels** in the checklist below).
- The map is a picture of the board's jobs: assign a scene, cue or hit
  from the thing (right-click a cue list, cue or hit ▸ **Assign to
  Control…**; a scene or effect in the Classic QLC+ view) or from the
  control's click.

The MaizeDMX's set-up, its keys and its lamps: [its own section](#the-maizedmx-playback-controller).

## The PreSonus FaderPort 2

The 2017 FaderPort 2 (its MIDI port is **PreSonus FP2**) is a one-fader desk
with a motor. It speaks Mackie Control on MIDI channel 1 once it is in its
native mode; patch it on that channel with the profile **PreSonus FaderPort
2**, with its feedback line (the lamps and the motor need it).

![The FaderPort 2 as the app draws it: the motor fader as the Grand Master, Play as GO, Rewind as Back](../images/board-faderport-2.png)

- **The fader** is a motor fader (pitch bend). It is the Grand Master, and
  the show moves it: when the Grand Master is somewhere else the fader is
  sent there and picked up when it arrives, as for any motor fader
  ([above](#a-fader-is-picked-up-before-it-follows)). Its **touch**
  sensor is a plain button in the profile, drawn on the map; the desk reads
  it for one job: while a hand is on the fader nothing is sent to the
  motor, and the moment it lets go the motor is sent the Grand Master, so
  the fader stays where you left it instead of driving back to the last
  place the app sent it. A board with no touch sensor does the same a
  moment (150 ms) after the last move. A move still waiting to pick up is
  not taken: the motor goes to the master, not to your hand. The board
  never says the motor arrived (it sends only what a hand does), so after
  a load, a replug, a wake or a hand letting go, the first move picks up
  when it starts within 10 % of the master: the hand started from where
  the motor put it, whichever way it goes. Starting further off (the motor
  did not get there) it waits to pick up as before. A board with no touch
  sensor always waits as before.
- **Shift lights** while it is held (the board lights nothing of its own in
  native mode; the app lights it, with the feedback line).
- **The knob** (CC 16) is an endless one, 1 to 63 clockwise and 65 to 127
  counter-clockwise; its push is note 32.
- **Roles** (this computer's desk, seeded the first time it is patched, as
  for the APC40): **Play** is GO, **Rewind** is Back, **Stop** is STOP, the
  fader is the Grand Master. **Play**, **Stop**, **Record** and **Loop**
  have lamps and follow [the lamp rule](#what-a-controls-light-says); the
  other keys are free to assign. The map draws the board; every key is on it.
- **Shift guards the stop.** **Stop** sits where a hand lands by accident,
  so on this board the emergency stop is **Shift+Stop**: Stop alone is
  only an ordinary stop (it releases the running cue lists; its lamp stays
  dim, rule 10), and with nothing running the footer says *FaderPort:
  Shift+Stop stops.* for a moment. After a stop, the GO that releases it is
  **Shift+Play** too: a bare **Play** does not release a stop (the footer
  says so); with no stop active **Play** is GO as ever. **Rewind** (Back)
  is never guarded. The keyboard's, the footer's and every other stop stay
  one press, and the stop is always reachable with Shift held. **Stop needs
  Shift** is this board's own setting, saved with the show, in
  **Connections ▸ Devices** on its universe (under its profile; the map's
  header shows it, greyed); **Releasing a stop needs Shift** is the map's
  option (the **FaderPort** footer chip, one click). Untick them for a show
  that wants the single press: going into Operate the footer then says
  *FaderPort: STOP is one key. Connections ▸ Devices ▸ FaderPort ▸ Stop
  needs Shift* and the chip blinks red for a few seconds (Operate goes on).
  A show saved before each board had its own setting keeps what it said:
  its one *Stop needs Shift* goes to every board with a Shift key. A board's
  layout file says which key is its Shift and what it guards by default
  (`"shift"`, `"guards"`, and `"guardWords"` for a board whose keys are
  not labelled Shift and Stop); the FaderPort 2 and the LPD8s ask for it.
- **What PreSonus's MIDI protocol says** (the FaderPort owner's manual,
  appendix *FaderPort Multichannel Controller MIDI Protocol*, for its native
  Studio One mode): the fader is pitch bend on MIDI channel 1, both ways
  (the board sends it when moved; the same message moves the motor); the
  touch sensor is note 104 (0x68), 127 touched, 0 let go; **Shift** is note
  70 (0x46), **Stop** 93 (0x5D), **Play** 94 (0x5E), **Record** 95,
  **Rewind** 91, **Fast Forward** 92, **Loop** 86. The profile matches all
  of these. There is no init message: the mode is chosen on the board, by
  holding **Next** while it powers on and pressing **Solo** (Studio One). A
  lamp is note on: 127 on, 0 off, 1 flashing. The manual gives the knob as
  CC 60 (0x3C); the profile has CC 16, which is what the board sends in its
  Mackie modes. If the knob does nothing, its Board Log says which it is.
- Names are the board's own labels where PreSonus's documents confirm them
  (the Mackie set: Arm, Solo, Mute, Shift, Read, Write, Trim, Touch,
  Marker, Nudge, Click, Loop, Rewind, Fast Forward, Stop, Play, Record).
  **Prev** (note 46) is not confirmed by a PreSonus document; rename it in the
  profile once the manual says. The keys **BYPASS**, **MASTER** (note 25) and
  **SECTION** are named as printed on the board (checked 2026-11-30).

## The Akai LPD8 and LPD8 mk2

The LPD8 is a small pad board: 8 pads in two rows and 8 knobs. There are
two models with different MIDI, and each has its own profile, **Akai
LPD8** (the original, 2009) and **Akai LPD8 mk2** (2020, RGB pads). Both
are set up when plugged in: the mk2's port is **LPD8 mk2**, the original's
**LPD8**. Use the board's factory **Program 1** with the pads in **PAD**
(original) or **NOTE** (mk2) mode; the other programs and modes send other
messages and the pads would do nothing.

![The LPD8 mk2 as the app draws it: eight pads (GO, Back and the stop among them) and eight knobs, K1 the Grand Master](../images/board-lpd8-mk2.png)

The pads are numbered as Akai prints them: **Pad 1** to **4** along the
bottom row, **5** to **8** along the top. The knobs are **K1** to **K4** on
the top row, **K5** to **K8** below.

- **Default jobs** (this computer's desk, set the first time the board is
  patched here, as for the APC boards): **Pad 4** (bottom right) is GO,
  **Pad 3** Back, knob **K1** the Grand Master.
- **The stop takes two pads.** All eight pads look alike, so no single
  pad stops the show. **Pad 1** (bottom left) is the board's Shift: hold
  it and press **Pad 8** (top right) to stop. **Pad 8** alone does nothing
  and the footer says *LPD8 mk2: Pad 1 + Pad 8 stops.* After a stop, the
  GO that releases it is **Pad 1 + Pad 4** (a bare Pad 4 says *LPD8 mk2:
  stopped. Pad 1 + Pad 4 releases the stop.*). These are its **Stop needs
  Shift** (Connections ▸ Devices, on its universe) and the map's
  **Releasing a stop needs Shift**, as on the FaderPort 2. The keyboard's and the footer's stop stay one press.
- **The other pads** (2, 5, 6, 7) and knobs **K2** to **K8** are free: give
  them a scene to flash, a hit or a fader with **Learn** like any other
  control. No pad ever picks the cue list; the Run tab does.
- **K1 is a knob, not a motor fader.** After a load or a replug the Grand
  Master waits for it to pick up: turn it past where the master is. The
  mk2 does not send a knob's last resting value (it can stop 1-3 steps
  short of the end), so turn it firmly to the stop for full or out.
- **Lights.** The original LPD8's pads are red LEDs that light when the
  board is sent the pad's note: a lit pad has a job that is ready or
  running. Pressing a pad changes its own LED; the app sends it again on
  the next change. The mk2's pads are RGB and ignore a note, so the app
  paints all eight with one SysEx message (below) whenever a lamp changes,
  each pad in its job's colour: **GO green**, **Back amber**, **STOP red**,
  **Shift white**, any other job **blue**; dim when ready, bright when
  running, dark with no job. On connect, a replug and a wake the pads are
  painted as the app has them. The mk2's **PROGRAM**, **NOTE**, **CC** and
  **PROG CHNG** buttons (named as printed on the board, checked 2026-11-30) repaint the pads in the program's own colours and
  send nothing the app can see: the app's colours return on the next lamp
  change, a replug, or **▾ ▸ Send to Board Again**.

**What is known, and from where.** Facts that a later reader should be able
to check:

| Fact | Original LPD8 | LPD8 mk2 | Source |
|---|---|---|---|
| Pads, Program 1 | notes 36-43, MIDI channel 1 | notes 36-43, MIDI channel **10** | original: Akai *LPD8 Editor User Guide* (the editor picture); mk2: two independent readings of real units, not Akai |
| Knobs, Program 1 | CC 0-7, channel 1 | CC 70-77, channel 1 | original: the same Akai picture, **not confirmed on a factory unit**; mk2: real units |
| Pads in CC mode | CC 0-7 (the knobs' numbers) | CC 12-19, channel 10 | not used by the profiles |
| Pad lights | a note on lights the pad | ignored; `F0 47 7F 4C 06 00 30`, then for pads 1-8 R G B each as two 7-bit bytes (`v >> 7`, `v & 7F`), `F7` | original: third-party; mk2: real units, not Akai (Akai says the host cannot set them) |
| USB vendor:product | 09e8:0075 (a Linux report, unconfirmed) | 09e8:004c (his unit, firmware 0x0249) | |
| macOS port | *LPD8* (its USB product name, unconfirmed) | *LPD8 mk2*, both ways (his unit) | |

Akai's own documents for both boards give the controls, the four programs
and the modes, but no factory MIDI numbers and no MIDI implementation for
the mk2. If a pad or knob does the wrong thing, open **▾ ▸ Board Log…** and
press it: the **IN** line shows what it sent (*Note 39 on, ch 10*).
Without the app, `swift tools/midi-probe.swift "LPD8 mk2" 60` (macOS)
prints what the board sends and sends it nothing; `--lpd8-paint` adds the
one pad-colour message, pads 1-8 red to white, to check the mk2's lights. A
profile's name match is its `<Match>` line (`LPD8 mk2*` for the mk2), so a
port named differently is one line to change.

## The iCON P1-M

The iCON Pro Audio P1-M is a desk of eight touch-sensitive motor faders,
eight push encoders (V-Pots) with a 12-segment meter on each strip, a jog
wheel, one row of transport keys and, beside each fader, a small stack of
**REC**, **SOLO**, **MUTE** and **SEL** keys. On the right it has the **DAW
1 2 3** keys, five **function layer** keys (blue, green, orange, **U1**,
**U2**), a touchscreen of sixteen panels (4 x 4), the **channel** and
**bank** keys, **Flip**, **Lock**, the automation row, **Master**, and
Move, jog and Zoom clusters; its Connections map draws them all, in that
order. The board has **no Shift key and no TRACK key**: on its screen's
orange page the first row is blank panels and **F1**-**F8** are panels on the
touchscreen, up only on that iMap layer (the green page is the [Spotters
page](#the-spotters-page-the-p1-ms-green-layer)). So qlcconsole uses two of its hard keys instead:
**LATCH** (the automation row, right end of its first row) is the board's
**Shift** and **FLIP** (beside Lock) is its **Timeline key**. It speaks Mackie Control; qlcconsole uses that, not HUI. Its
USB MIDI has four ports, **iCON P1-M Port 1** to **Port 4**: it is set up on
**Port 1** when you plug it in (*iCON P1-M ready on universe 5*, with
**Undo**), and the other three are listed under it in **Connections ▸
Control surfaces** as part of it, never as boards of their own.

![The iCON P1-M as the app draws it: eight motor faders named for their groups, the touchscreen keys and the transport](../images/board-icon-p1-m.png)

The drawing is to scale: each key, knob and fader is where it is on the board.
The job of a strip's **REC**, **S**, **M** and **Sel** is written under the key;
click the key or its name to give it a job.

**Put it in a DAW layer first.** The P1-M picks its DAW with the **DAW
select** keys **1** to **3** on its top panel; iCON's **iMap** app says which
DAW each key is. iMap has no preset called *Mackie Control*: in iMap, give
key **1** a DAW preset such as **Cubase** (its transport, faders and
V-Pots then speak Mackie Control), send it to the board, then
press **DAW 1**. If nothing on the board does anything in the app, this is
the first thing to check (see the Board Log, below).

**Two modes, said on its chip.** The board works the show's cues and
groups (**Cues**) or the **Timeline**. The footer chip always says which,
and which strips are on the faders: *P1-M: Cues*, *P1-M: Timeline ·
1-8*. Its **FLIP** key switches; in Operate it takes **LATCH + FLIP** (hold LATCH, press FLIP), so
one stray press never changes what **PLAY** does under a running show. The
mode never follows where the mouse is: clicking the Timeline does not move
the board into it. Closing the Timeline puts a board in it back to Cues,
and the footer says so. **FLIP** blinks in Timeline mode, and is on in Cues
when a press would switch (a show open in the Timeline, Design or **LATCH**
held).

**In both modes:**

- **There are eight faders, not nine.** Fader 8 is a strip like the
  others (in Cues, the group master you gave it, if any).
  It is the **Grand Master** only while the board's own **Master** key is
  lit: the board then sends fader 8 as its master fader (MIDI channel 9),
  and that moves the Grand Master and not its group; with **Master** off the
  Grand Master stays where it was. The map draws fader 8 once and says both
  jobs. The Grand Master has its motor: when it moves anywhere else (the
  footer, a fade, a VC slider) the fader is sent there while Master is lit;
  while a hand is on it (its touch sensor) nothing is sent to the motor, and
  when the hand lets go it is sent the Grand Master, so it stays where you
  left it. After a load it waits to be picked up as any master on a motor
  fader does ([above](#a-fader-is-picked-up-before-it-follows)).
- **STOP + RECORD, pressed together, is the emergency stop**, on every
  screen layer; **STOP** alone never is, and the footer says *P1-M: STOP +
  RECORD stops.* The two keys count in either order. The P1-M has no Shift
  key, so none is asked for the stop (it was, and the stop worked only while
  the layer holding the SHIFT panel was showing).
  After a stop the footer says *P1-M: stopped. PLAY releases the stop.*:
  one press of **PLAY** releases it (and GOes) once STOP and RECORD are
  both let go and half a second has passed (PLAY sits between them: a
  finger catching it as the hand lands or lifts releases nothing, and the
  footer says *Let go of STOP + RECORD, then press PLAY.*), as on the MaizeDMX and the
  PMJ, whose stop is a chord too -- the SHIFT panel was not on every layer
  (bench 9.11). In the Timeline mode **PLAY** only releases the stop
  (*Stop released*): the Run tab's list does not GO and the Timeline does
  not play. **Releasing a stop needs Shift** is the map's option (off on
  the P1-M); the stop's own two keys are not an
  option (in Connections ▸ Devices its stop reads *Stop takes two keys*, with
  nothing to untick). The keyboard's and
  the footer's stop stay one press.
- In the Timeline **BANK ◀ ▶** move the tracks by eight, **CHANNEL ◀ ▶**
  by one; in Cues they page nothing (the footer says so: each strip is the
  group master you gave it). **LATCH + BANK ◀ ▶** step the V-Pots' banks
  instead (below). The chip says the strips now, the Board Log has a
  *Bank:* line, and with a D2 or D4 display on the board its scribble strip
  shows their names (a board with no display ignores the message). Past the
  last track the footer says *no more tracks that way*.

**Cues mode** (the strips are the group masters **you** give them):

- **A strip is a group master only when you give it one.** Setting the
  board up gives its strips nothing, so no group lands on a fader because
  of the order the groups were made in. Until you give one, the chip says
  *P1-M: Cues · no group masters* and the board's map (**Control ▸ Control
  Surfaces…**) says *No group masters assigned: pick a strip* in
  its header. A strip with no group does nothing: its scribble strip
  shows *--* and its motor rests at the bottom.
- **To give a strip its group**, either:
  - on the board's map, click the strip's fader and pick the group under
    **A Group's Level**; or
  - on the board, in Design: hold the strip's **SEL**, turn its **V-Pot**
    through the show's groups (the scribble strip shows the one you are
    on, *push* under it; turned all the way left it is *--*, no group), and
    push the **V-Pot** to give it. Letting go of **SEL** first changes
    nothing.
  A group is on one strip at most: giving it to another strip takes it
  from the first. The choice is the show's, saved with it. Deleting a
  group empties its strip (*--*, motor down); give the strip another one.
- **Fader** = the group's level, its motor following the level when it is
  moved on the screen, never while your hand is on it, and sent the level
  when you let go. **MUTE** = mute the strip's group: it goes to black,
  whatever its level or the cue says, and **MUTE** again brings it back (a
  mixer's mute, in Design and Operate alike; its key blinks, the Run
  tab's fader says *MUTED*, and on the X-Touch the strip turns red with
  *MUTE* under the group's name while it is muted; the fader keeps its
  place, so **MUTE** again brings back the level it had).
  **SOLO** = flash the strip's group (full while held). **SEL** selects the
  group's fixtures in Build and is lit while they are selected; press it
  again to let them go. **REC** is free.
- **A show saved by an older build** had the board put its first groups
  on the strips by itself. Opened now, those groups stay on their strips as
  the show's own choice (nothing moves), and its old bank is dropped. A
  show with no saved board map starts with no group masters.
- GO, Back, STOP or the Grand Master that this computer has on another
  board stay there, and the Board Log names that board (its PLAY then says
  so in the footer).
- **PLAY** is GO and **REW** is Back on the Run tab's list (this computer's
  desk). **STOP** alone stops the list in place: **PLAY** brings the same cue
  back. **SHIFT + REW** goes to the beginning: the first cue is next, and
  nothing plays until **PLAY**.
- **F1** to **F8**: **Sub GO** (on a cue with no sub-cues it fires that cue's hits: one hit as its own trigger would, a Flash while F1 is held; several in turn, the footer saying *Sub GO: hit Ooh (1 of 2)*), **Previous Song**, **Next Song**, **Blind**,
  **Edit Live: Store**, **F6** Blackout, and two that take **Shift**:
  **F7** Fade and Stop (5 s), **F8** Clear the Selection (alone they do
  nothing and the footer says *… takes two controls*). **F6** is every
  board's Blackout key, with its guard: in Operate it is **held for a
  second** (the Blackout key setting, [A Blackout key](#a-blackout-key)).
- **LOOP** is **Record into Cue** and **LATCH + FF** is **Update Cue**: the
  V-Pots' turns on the layer open in the Show Tree are kept in its cue
  ([Record into a cue from a board](#record-into-a-cue-from-a-board)).
  **RECORD** is not one of them: it is half of the stop (**STOP +
  RECORD**), and a stop key never takes another job.
  In the Timeline (**FLIP**) LOOP and FF are the transport's Cycle and
  next marker; Record and Update are the Cues mode's.
- **The V-Pots turn the Build selection, or the Show Tree's open layer.**
  When the show has no Encoder bank yet, the board's eight V-Pots become it
  (preset **iCON P1-M (V-Pots)**): turn one in Design to change that
  attribute of the selected fixtures, or, on the Show Tree with a layer
  open, of that layer (kept with **LOOP**); push and turn for a fine step, tap the push to send it home.
  **LATCH + BANK ▶** and **LATCH + BANK ◀** step its banks (Intensity,
  Colour, Position, Beam, Gobo); **BANK** alone pages the faders, never the
  V-Pots. The rings stay dark. In
  Operate the encoders are off ([rule 8](#the-rules-for-a-surface)).

**Timeline mode** (the strips are the Timeline's tracks, top down):

- **Fader** = the track's level (its intensity submaster), the motor
  following it and never fighting your hand. **MUTE**, **SOLO** and **REC**
  mute, solo and arm the track, each lit while on; **SEL** selects the
  track in the Timeline and is lit. A track's arm is saved with the show;
  the Timeline has no recording into a track yet, so an armed track is a
  mark for now, not a take.
- **PLAY** plays the Timeline from the playhead (again: pause), **STOP**
  stops it where it is (a second STOP does nothing more), **REW** and **FF** jump to the previous and next section
  marker (REW past the first goes to the start), **RECORD** drops a marker
  at the playhead (in Design: a marker is an edit). The **jog** moves the
  playhead a tenth of a second a step while the Timeline is stopped or
  paused; **LATCH + jog** zooms. A Timeline that follows live timecode is
  never moved from the board.
- **In Operate, while the Timeline runs**, **STOP** alone **pauses** it (the
  playhead stops and the look holds; the footer says *Timeline paused: PLAY
  resumes it*), and **PLAY** alone resumes a paused one. **Starting** a
  stopped Timeline takes **LATCH + PLAY** (alone the footer says *hold LATCH
  and press PLAY*); **LATCH + REW** and **LATCH + FF** jump while it runs
  (alone the footer says *hold LATCH and press …*). **STOP + RECORD** is
  still the emergency stop, at once. The footer says what STOP did, never
  only what was asked: a Timeline that follows live timecode is not paused
  from the board (*the Timeline follows timecode: it is not paused from
  here*), and STOP during the **count-in** cancels it (*count-in cancelled:
  the Timeline did not start*).
- **A paused Timeline takes one press in Operate too**: REW, FF, the jog and
  PLAY (which resumes it from the playhead). In Design every key is one
  press, and STOP stops.
- **The mode ends with its Timeline.** Opening another show in the
  Timeline, a new or another show file, or closing the Timeline puts the
  board back in Cues, and the footer says so.
- **A touch sensor that sticks** (or a touch-off that is lost) stops holding
  the motor after ten seconds with no move of the fader (a fader still
  waiting to be picked up is not driven then). In the Timeline a track's
  fader is only ever sent its track's level.
- **Its own keys** (the strips' keys, BANK, CHANNEL, FLIP and, in the
  Timeline, the transport) can't be learned for something else: **Learn**
  says *… is the P1-M's own key*.
- The group jobs on the strips wait: nothing in the show fires from a strip
  while the board is in the Timeline.

**What is known, and from where.** His unit (2026-11-28): USB vendor
`1d03`, product `0807`, class-compliant MIDI, CoreMIDI ports *iCON P1-M Port
1* to *Port 4* both ways. Every MIDI number in the profile is the Mackie
Control protocol's, the protocol the P1-M speaks in a Mackie layer: faders
1-8 and the master are pitch bend on MIDI channels 1-9, both ways (the same
message moves the motor); their touch sensors notes 104-112 (0x68-0x70);
the V-Pots CC 16-23, turned as sign-magnitude steps, their pushes notes
32-39; REC, SOLO, MUTE, SEL notes 0-7, 8-15, 16-23, 24-31; Bank and Channel
left and right notes 46-49; Flip (the mode key) note 50; F1-F8 notes
54-61; Latch (the modifier) note 78; Loop 86, Rewind 91, Fast Forward
92, Stop 93, Play 94, Record 95; the jog wheel CC 60. iCON's manual gives no
MIDI table of its own, and older firmware names the ports with its version
(*iCON P1-M V1.02 Port 1*; on Windows *P1-M V1.02*), which also match. Flip and
Latch are the standard Mackie notes (50 and 78), which iCON's manual does not
print for the P1-M: if **LATCH + BANK** does not step the V-Pots, or **FLIP**
does nothing, open **▾ ▸ Board Log…**, press the key, and read its **IN**
line (the note it sent), then tell us the number. The scribble strip message is the Mackie one (`F0 00
00 66 14 12 00`, 8 names of 7 characters, `F7`). Of the four ports, iCON's
manual and its iMap notes give Port 1 to the DAW layer; for its sibling
boards the other ports are the second and third DAW layers and iMap's own
(Port 4). qlcconsole uses Port 1 for the keys, faders and lights, and Port 4
only to write the Spotters page's labels (below).

### The Spotters page (the P1-M's green layer)

The P1-M's touchscreen shows one of five pages of sixteen panels, picked by
its layer keys (blue, **green**, orange, U1, U2); **F1**-**F8** are on the
orange page. When the show's spotters are on the board, qlcconsole makes the
**green** page the **Spotters page** and writes its labels itself:

```
| SL pyro | SR pyro |  Flame  | Confetti|   line 1: the spotter's name
|  READY  | STANDBY |  SAFE   |NO PHONE |   line 2: the state word
|   LSO   |   ...   |         |         |   Green 1-12: spotters 1-12
|  ARMED  |         |         |         |
|  READY  |  ...    |         |         |   Green 13: how many are READY;
| 3 of 5  |         |         |         |   Green 14-16: spotters 13-15
```

- **Put the Spotters on This Board** (under its map in **Control ▸ Control
  Surfaces…**) puts spotter 1 on **Green 1**, spotter 2 on **Green 2** and on,
  skipping a panel that has another job or is this computer's Hazard hold,
  arm or kill key. The map draws Green 1-4 and 14-16 in the screen's top and
  bottom rows and Green 5-12 on the F1-F8 panels (*F1 / Green 5*): the same
  glass, another page. On the P1-M a Spotter Status job goes on the Spotters
  page only: anywhere else there would be no words, and the menu says so.
- A panel's two lines are at most **8 characters** each: a longer name is
  cut (*SR pyrotechnics* shows *SR pyrot*), accents are dropped (*José*
  shows *Jose*). Name spotters so the first eight letters tell them apart.
- **It puts iMap's Logic mode on the board.** A label write is iMap's whole
  layout write: it gives every key and panel the job iCON's factory
  **Logic** mode gives it, with only the green page's words changed. So the
  P1-M must be in **Logic** mode on **DAW 1** (the mode qlcconsole's map of
  the board is drawn for); a custom iMap layout on the board is replaced
  until the board is switched off.
- **Two P1-Ms** each get their own Spotters page: the labels go to the
  Port 4 of the same board as the Port 1 that is patched.
- **When it is written.** On the first spotter put on the board, every time
  the P1-M is plugged in or powered on (it forgets the labels when it is
  switched off), when a show is opened, and whenever a name or a state on
  the page changes, **at most twice a second**: the panel's light carries
  the fast part. A write is iMap's own message to the screen, sent over the
  board's **Port 4** at iMap's pace (a message every 10 ms, about a fifth of
  a second for the whole screen); every panel keeps the note iMap's Logic
  mode gives it, so every other key and F1-F8 work as before. The Board Log
  says *Screen labels: the Spotters page (Green) written to iCON P1-M Port 4*.
- **When it is not.** With no spotter on the board nothing is written and
  iMap's own labels stay. Taking the last spotter off writes iMap's labels
  back once. A P1-M whose **Port 4** the computer does not list is not
  written (the lights still work). A write that stops halfway (the board
  unplugged, re-patched, or the app quit) is always ended properly while the
  port is there, so the screen is never left mid-write; the Board Log says
  so. After every write all the board's lights are sent again.
- **It only shows.** A Spotters panel does nothing when pressed but put the
  spotter's name and state in the footer: it never holds, arms, fires or
  kills. The writer only sends to the screen; it never sends a key press,
  never reads an answer, and never waits for the board, so the faders and
  keys answer as fast as ever while it writes.
- Whether a label's style byte also colours the panel is not known yet: the
  words alone carry the state.

## The Behringer X-Touch

The full-size Behringer X-Touch (the *Universal Control Surface*) is a desk
of nine touch-sensitive 3.9 in (100 mm) motor faders (eight channels and a master),
eight V-Pot encoders with LED rings, a scribble strip above each channel,
**REC**, **SOLO**, **MUTE** and **SELECT** keys under each V-Pot, the assign,
function (**F1**-**F8**), view, modifier (**SHIFT**, **OPTION**, **CONTROL**,
**ALT**), automation and utility keys, a transport row, a cursor cluster and a
jog wheel. It is 17.8 × 11.9 in (452 × 301 mm) and about 3.9 in
(100 mm) high. Its **Compact**, **Mini** and **Extender** are other boards. It
speaks Mackie Control in its **MC** mode, which is how it leaves the factory;
qlcconsole uses that over USB. Its USB port is **X-TOUCH** (macOS shows two ports:
**X-Touch INT**, the board, and **X-Touch EXT**, its 5-pin MIDI DIN jacks, which
qlcconsole knows as part of the same board and never sets up; a show saved
before that, which set **X-Touch EXT** up as a board too, is put right when
it opens: the V-Pots' Encoder bank and any job on EXT's controls move to the
X-Touch's own universe (a job whose control is already used there stays on
EXT), EXT keeps its patch for its DIN jacks but is no longer a board, and the
footer and the Board Log say so once): it is set up on it
when you plug it in (*Behringer X-Touch ready on universe 5*, with **Undo**),
with its feedback line (the lamps, the motors and the scribble strips need it).
**X-Touch EXT** is never a second board, even on a computer that was once
told it was one: it is not in the list of Control Surfaces, has no chip, and the Board Log
does not listen for it after a replug. When the cable is pulled nothing more
is sent to the board's port; put back, qlcconsole waits for the X-Touch to
ask to connect (or about 1.5 s if it does not) before it sends its lights,
motors and scribble strips, and sends them a few at a time.

**It comes back where it was (0.7).** A board that drops off USB or loses
its power comes back in the mode it was in (Show Tree, Build, Speed or the
Timeline), on the same bank, so in Show Tree mode its faders ride the layers
again with no key pressed. If you selected another cue meanwhile, it starts
at that cue's first layer. Opening another show, or taking the board off its
universe yourself, starts it in **Cues** as ever.

**If the X-Touch does not come back after a cable replug, switch it off and
on.** With its power left on, the X-Touch's own USB often does not reconnect
after its cable is pulled and put back: the computer does not see it at all
(it is not in System Information either), whatever qlcconsole does. Switched
off and on, it is back within a couple of seconds, and qlcconsole picks it up
by itself. Ten seconds after a board goes, if it is still gone, the Board Log
says so; the footer's red chip for a missing X-Touch says the same.

![The X-Touch as the app draws it: Play as GO, Rewind as Back, Shift + Stop as the stop, the master fader as the Grand Master, and faders 1-4 given groups](../images/board-x-touch.png)

The drawing is to scale: each key, knob and fader is where it is on the board.
A key's job is written under it, where the board prints the key's name, and a
key with no job shows the printed name there. Click the key or its name to give
it a job.

It works as the iCON P1-M does ([above](#the-icon-p1-m)): the same two modes,
**Cues** and **Timeline**, faders 1-8 are the group masters **you** give them
(on its map, or hold **SEL** and turn the strip's **V-Pot**, push to give it;
until then the chip says *X-Touch: Cues · no group masters*; **MUTE** takes
the strip's group to black and back, **SOLO** flashes it, **SEL** selects it), **BANK** and **CHANNEL** move the
Timeline's tracks by eight and one, **F1** to **F8** do the P1-M's jobs, and
the V-Pots turn the Build selection (preset **Behringer X-Touch (V-Pots)**; the
rings stay dark). What differs:

- **The mode keys pick the run mode.** In the view row, **MIDI** is
  **Cues** and **INPUTS** is the **Timeline**: one press in Design, **SHIFT
  +** the key in Operate (so a running show never changes under one press).
  The mode's key blinks (in use) and the other is on when a press would
  switch to it (in Operate too, where it takes **SHIFT**: it can be used;
  dark with no Timeline open), by [the lamp rule](#what-a-controls-light-says); the two-letter display beside
  the timecode says **CU** or **TL**, and the scribble strips' lower line
  names the mode on strip 1. **TRACK** still switches back and forth. With
  no Timeline open, **INPUTS** says so and the board stays in Cues.
  **AUDIO TRACK** is **Show Tree** mode ([below](#show-tree-mode-audio-track)), **ST**
  on the display; **AUDIO INST** is **Build** mode ([below](#build-mode-audio-inst)),
  **BU** on the display; **USER** is **Speed** mode ([below](#speed-mode-user)),
  **SP** on the display. A scribble strip shows six characters: a value
  with a number drops its spaces to keep its end (**T0.0.3** for a layer
  tracked in from 0.0.3), and a note after **·** is left to the screen. A
  longer cue number drops the **T**, then its front, never its end:
  **1.1.10**, and **.10.12** for 1.10.12.
  The other view keys (**AUX**, **BUSES**, **OUTPUTS**) are colour, beam
  and effect inside a layer in Show Tree and Build mode
  ([below](#show-tree-mode-audio-track)); in Cues and the Timeline they are
  free to assign.
- **In the Timeline the transport is a DAW's.** **PLAY** plays (or pauses)
  the Timeline, never GO; a lone **STOP** stops the Timeline where it is
  (in Operate with it running, **STOP** pauses it and **PLAY** resumes; a second **STOP**
  does nothing more: it never rewinds; during the count-in **STOP** cancels it;
  a Timeline that follows live timecode is not paused from here, said), and **SHIFT + STOP** is still
  the emergency stop. **REW** and **FF** go to the previous and next marker
  (**REW** with no marker before the playhead goes to the start, so a few
  presses of it always get there; **SHIFT + REW** goes there in one press while
  the Timeline isn't playing; **FF** with no marker after the playhead
  goes to the end of the show); each is lit (dim) while a press would move
  the playhead and dark when it would not (**REW** at the start, **FF** at
  the end). Every transport key follows that rule in the Timeline: lit dim
  while a press would do something, bright while what it turns on is on
  (**PLAY** playing, **CYCLE**, **NUDGE**, **SCRUB**), dark when a press
  would do nothing (**MARKER** and **REC** in Operate, where markers are not
  added). A key that takes **SHIFT** in Operate (**PLAY** to start the
  Timeline; **REW**, **FF** and **CYCLE** while it runs) can be used, so it
  is lit too; in Cues a transport key with no job (**FF**, **NUDGE**, **SCRUB**,
  **CLICK**, **MARKER**) is dark;
  with **NUDGE** lit they step one beat instead (one second when the display
  shows the time). **CYCLE** turns the Timeline's Cycle on and off and is
  lit while on (in Operate with the Timeline running it takes **SHIFT**). **MARKER** (or **REC**) drops a marker at the playhead, in
  Design. **CLICK** flashes its own lamp on every beat (there is no audio
  click). **The jog moves the playhead** (the video viewer and the display
  follow): a tenth of a second a click, further the faster you turn it;
  with **SCRUB** blinking, one frame a click. Playing, it moves the playhead and
  the Timeline plays on from there (in Design; in Operate pause first).
  **SHIFT +** jog zooms. A key no mode, show or job uses here is kept dark:
  when the board is set up and on every change of mode the app turns off
  every light it doesn't use, since the board keeps a light as the last
  program left it (Logic lights **MARKER**, **NUDGE** and **CYCLE**). Hover
  any key on the board's map in **Control ▸ Control Surfaces…** and its last
  line says why its light is on or off now; *kept off here* on a key lit on
  the board means another program lit it. The jog has no light of its own, so **SCRUB** beside
  it says whether turning it does something now, in every mode: lit when
  it does (the Timeline's playhead; in Show Tree mode cue to cue; in an
  open effect, a swap for another of its kind), dark when it doesn't (in
  Cues, on Build's rows, with one cue in the list, while the Timeline runs
  in Operate or follows timecode). Pressed while dark, it says why.
- **The display counts.** In the Timeline the timecode display shows the
  playhead: bars, beat, sixteenth and ticks (**BEATS** lit) when the show
  has a tempo (a song's, or a 4/4, 3/4 or 2/4 time division), else hours,
  minutes, seconds and frames (**SMPTE** lit). **SMPTE/BEATS** flips it. In
  Cues the display is dark.

- **The master fader is the Grand Master**, always, and it is a motor
  fader with a touch sensor, as the FaderPort 2's: when the Grand Master moves
  anywhere else the fader is sent there, while a hand is on it nothing is sent
  to the motor, and when the hand lets go it is sent the Grand Master, so it
  stays where you left it. After a load, a replug or a wake the first move
  picks up when it starts within 10 % of the master
  ([above](#a-fader-is-picked-up-before-it-follows)). Fader 8 is only strip 8.
- **The stop is Shift + STOP**, never one key. **SHIFT** is a real key on
  this board. **STOP** alone only releases the running cue lists (rule 10)
  and, with nothing running, the footer says *X-Touch: Shift+Stop stops.* After a stop the GO that releases it is **Shift + PLAY**;
  a bare **PLAY** does not release a stop (the footer says so). **Stop needs
  Shift** is on by default for this board and is its own setting in
  **Connections ▸ Devices** on its universe, as the FaderPort 2's. **SHIFT**
  lights while it is held (the app lights it, with the feedback line).
- **GO is PLAY, Back is REW** (this computer's desk, seeded the first time it
  is patched). **RECORD** is **Record into Cue** and **SHIFT + REPLACE** is
  **Update Cue** (in the Cues mode; in the Timeline RECORD drops a marker):
  the V-Pots' turns on the layer open in the Show Tree are kept in its cue
  ([Record into a cue from a board](#record-into-a-cue-from-a-board)). **REPLACE**
  alone, in Design, is **Replay**: the cue you are editing plays again. **MARKER**,
  **NUDGE**, **CYCLE** and **DROP** are the cue's hits **H1** to **H4** (in the
  Timeline they keep the Timeline's jobs): see [Hit
  buttons](show-control.md#hit-buttons). **PLAY**, **STOP**, **REC**, **REW**, **FF** and **CYCLE** and
  the other keys have lamps and follow [the lamp rule](#what-a-controls-light-says).
- **The scribble strips** show the names of the strips' groups (Cues; *--*
  for a strip with none) or tracks (Timeline) on the eight strips, six
  characters each, with the Mackie Control message the P1-M sends; the
  lower line names the mode. The Board Log has a *scribble strip:* line.
- The other keys (assign, the view keys other than **MIDI**, **INPUTS** and **AUDIO TRACK**,
  automation, utility, cursor (in Show Tree mode the cursor keys are its own), **ZOOM**, **SCRUB**, **OPTION**, **CONTROL**,
  **ALT**) are drawn on the map and free to assign. In Cues **NUDGE**,
  **MARKER**, **CLICK** and **SMPTE/BEATS** are free too.

### Show Tree mode (AUDIO TRACK)

**AUDIO TRACK** puts the cue selected in the **Show Tree** on the strips, to edit
it from the board: one layer a strip, in the tree's order, eight at a time
(**BANK** and **CHANNEL** move them by eight and one; the chip says
*X-Touch: Show Tree · layers 1-8*, or *select a cue*). A cue too short for the
bank you are on opens at its first. The two-letter display
says **ST**; each scribble strip names its layer over the level it plays.

**What a strip's colour and lower line say** (0.7, one mapping for every
board with strips).
The X-Touch lights each scribble strip in a colour; every Mackie display
(the P1-M's D2 / D4 too) shows the same state as text on the lower line:

| State | X-Touch colour | Lower line |
|---|---|---|
| the layer's own value in this cue (a group master, a track) | white | its level, *80%* |
| tracked in from an earlier cue | blue | *T0.0.3*: the cue it comes from. A longer number shows without the T, *1.1.10*; one that still doesn't fit starts with a dot for its front, *.10.12* for 1.10.12 |
| ridden here, not stored yet | green | its level and a star, *62%** |
| being given a group (SEL held + V-Pot, Cues) | yellow | *push* |
| its group muted (**MUTE**, Cues) | red | *MUTE* |
| no group yet: free to give one (Cues) | cyan | *--* on the upper line |
| a layer is here, but its fader can't move it | magenta | why: *NoDim* (no dimmer or colour to set: a curtain, a machine), *NoFdr* (a row in Build that is not a cue's layer: set it on the screen). A layer released in a cue still plays in that cue, so its strip is lit and its fader rides it there |
| a hit of the cue, after its layers (Show Tree) | yellow | its level, *80%*; the upper line is the hit as the tree names it, *H1 Stab* |
| a layer with a hazard in it (fog, haze, a laser, flame...) | red | *SAFE* (in Design a hazard never goes out), *ACTIVE* while it is out; a star when set and not stored, *SAFE** |
| no job | off | blank |
| the selected strip (its SEL lit: the open layer, the picked light) | its own colour | **>** before its lower line, *>62%* |
| a colour part inside a light (**CO**) | the part's own colour: red, green, blue, white, yellow for amber, magenta for UV | its value; a star when changed, *47%** |

**Riding a tracked layer** sets it in the cue you are on: **ENTER** (or
**REC**) makes an own layer of that cue with just the level, its colour and
the rest still tracking, and the earlier cue stays as it was. **SHIFT +
ENTER** writes it into the cue it tracks from instead, so it changes there
and in every cue it tracks into. The colour message is Behringer's
addition to Mackie Control (`F0 00 00 66 14 72`, a byte a strip); the Board
Log has a *scribble strip colours:* line. A board that ignores it still
shows the text.

| Control | In Show Tree mode |
|---|---|
| Fader 1-8 | **rides** that layer's level ([Riding a layer](#riding-a-layer)): picked up at the level it plays, then the layer's dimmers follow it, up to full; the motor is sent the layer's level and left alone under your hand |
| **SOLO** | the preview's **Solo**: only that layer plays (again: the whole cue); lit while on |
| **SEL** | opens the layer in the **Workbench** and selects its fixtures |
| **REC**, **ENTER** | store: the rides (into this cue: a tracked layer gets an own layer with just its level) and the V-Pots' changes (Record into Cue), one undo step each. **SHIFT + ENTER**: a tracked layer's ride into the cue it tracks from |
| **CANCEL** | lets the edit go: the rides drop and the V-Pots' changes not kept go |
| **UNDO** | a fader moved and not stored yet first (back to the cue as written, as **CANCEL**); then the last Show Tree change. With a window or a question open (Fixture Properties, say), it waits: the footer says what to close first |
| **SAVE** | saves the show |
| V-Pots | **each strip's own layer, the whole of it** (0.7): pan, a push for tilt; colour after **AUX**, beam after **BUSES** (below: *A layer's V-Pot*). A strip with no Show Tree layer on it (a Build scene's row) leaves its V-Pot to the Encoder bank |
| jog | the next or previous cue selected **on the screen** (**SHIFT**: song to song); it never GOes and nothing goes live |
| **MUTE** | the preview's **Mute**, Solo's opposite: the cue plays without that layer (and its child layers), again with it; several may be muted, another cue lets go of them. The fader keeps its place while its layer is quiet, muted or not the one soloed; its meter is dark. Nothing in the show changes and nothing is stored; lit while on |
| **PLAY**, **REW**, **STOP**, master | as in Cues: GO, Back, **SHIFT + STOP** the emergency stop, the master the Grand Master |
| **◀**, **▶** | the previous / next layer opened (as **SEL**); inside a layer, the previous / next light selected |
| **▼** | **into the open layer**: the faders become its lights, one a fader in the layer's order (below) |
| **▲** | back out to the cue's layers |

#### SELECT and the jog in a typed command

While a command is half typed in the Show Tree's or Build's command line
([Clicks into a half-typed command](show-tree.md#clicks-into-a-half-typed-command)),
**SEL** puts what its strip is in the line instead of selecting it: in Cues
the group it masters; in Show Tree and Build mode the layer or the hit;
inside a layer, the light. SEL is lit on the strips that can go there next
and dark on the others. In Show Tree mode the **jog** steps the cue number
the line ends with. On the PMJ Blackout X1, **Select 1** to **10** put the
lights of the scene open in Build in the line. So: type `copy layer `, press SEL under Towers, type
`to `, turn the jog to the cue, Enter.

Only SEL and the jog do this, on the X-Touch, the iCON P1-M and the PMJ
Blackout X1, and only in Design with the keyboard in the line. GO, STOP, the hit and hazard keys, MUTE, SOLO and the
faders keep their jobs, and with nothing typed so do SEL and the jog.

**A cue's hits (0.7).** After the cue's layers, each of its own hits
has a strip (**H1** first), yellow, its name on top and its level below;
page over with **BANK** / **CHANNEL** to reach them. Yellow in Cues mode
means a strip being given a group, and reads *push*: that is another mode.

**Which hit goes next.** The X-Touch's **MARKER**, **NUDGE**, **CYCLE**
and **DROP** are always **H1** to **H4** ([Hit buttons](show-control.md#hit-buttons)),
so none of them takes turns. Give a key **Fire Hit ▸ The cue's hits in
turn** and the hit it fires next is named: its strip says the key's name
in place of its level (*ALT*; *NEXT* when the key is on another device),
the fader still showing the level, and the display reads *ALT H2*
whichever page the strips are on, a song's or the show's hit too (a hit
with no strip). After each press it moves to the one after, and to **H1**
when another cue is picked; the Show Tree's hit buttons outline the same
one. A key can't be dimmed on a Mackie board (its light is off, blinking
or on), so the name stands in for a dim key.

- **SEL** picks the hit (lit). **SEL** again, or **▼**, goes into it: the
  hit is selected in the Show Tree and its layers are the strips. Selecting
  a hit never plays it. **▲** goes back to its cue, with the hit still
  picked.
- The **fader** sets the hit's level without firing it: all its lights
  move up or down together, in proportion, green with a star until
  **ENTER** stores it (**CANCEL** or **UNDO** lets it go). A hazard in the
  hit keeps its own level.
- **SOLO** fires the hit by itself: the cue's own layers are muted while
  it plays, and come back when it ends, or at **SOLO** again. It plays as
  a preview, so the machinery stays where it is and a hazard never goes
  out.
- **MUTE** cuts the hit at once, and while **MUTE** is lit nothing fires
  it: not the board, a key, nor its button on the cue's page. **MUTE**
  again lets it fire.

As with layers these are edits: Design only, and nothing but **ENTER**'s
store is kept in the show. In Operate and Rehearsal the board says so.

**A cue's target moves (0.7).** After its layers and hits, each target the
cue moves (a person, a mark: [Target moves](show-tree.md#target-moves))
has a strip, cyan, the target's name on top and where it goes below
(*DSC*, as the Show Tree's row says it). A move tracked in from an earlier
cue is blue (*T 1.1.2*): it belongs to that cue, so only **REC** works on it.

| Control | On a target's strip |
|---|---|
| Fader | how far the target goes, from where it comes from (bottom) to where the cue has it (top), on the plot and the lights aimed at it; green (*50%\**) until **ENTER** records it there, one undo step; **CANCEL** lets it go |
| **MUTE** | the target stays where it comes from (the preview only; again: it moves) |
| **SOLO** | only the cue's layers aimed at the target play (again: the whole cue) |
| **REC** | **Record Moves in Cue** for this cue, lit while on: a drag of a target on the plot records the move here; again: off |
| **SEL** | says on the footer where the target goes and how many cues the move reaches |

**A hazard's layer (0.7).** A layer that holds a hazard (fog, haze, a
laser, flame, CO2, confetti, sparks) is red, *SAFE* beneath its name. Its
fader sets the level the cue will use, and **ENTER** stores it, but in
Design the hazard stays off: an edit never reaches a hazard. What the
fader may do with a hazard while a show runs (Rehearsal and Operate) comes
with the hazard arming work and isn't on the board yet.

**Level meters (0.7).** In Show Tree and Build mode each strip's meter
shows what its layer puts out now: the brightest of its lights on the
output. The fader is the layer's level; the meter moves by itself with a
chase, an effect, a fade or a hit while the fader holds still (a candle
effect flickers its meter, a layer fading in climbs). With **AUX** up (the
colour V-Pots) the meter is the colour part the strip's lower line names:
the brightest red of the layer's lights, say. Inside a layer each light's
strip shows that light, and at its colour parts each part. A hit's strip
is dark until the hit fires, then shows its lights while it plays and on
down through its fade out, frame by frame as the stage has them; while the
cue lights the same lights, it shows the cue's level after the hit.
Nothing shows on a hazard's layer (a meter never says a hazard is out),
stage machinery, a target's move, a layer muted or quiet while another is
soloed, an effect's settings, or in Cues, Timeline and Speed mode. Two
layers that share a light both show it: the output does not say which
layer lit it. A level that reads 0 % leaves the meter dark. The board's
top (red) light is never lit; on a mixer it means clipping.

The meters read the output twenty times a second and never wait for it, so
they never hold up a key, **GO** or Blackout. They are not written in the
Board Log, which would fill in seconds: it says when the meters go on and
off, and how long the longest reading took. The iCON P1-M lights its
12-segment meters the same way, and the Connections map draws them lit as
the board does.

**Inside a layer (0.7).** With a layer open (its **SEL** lit), **▼** puts
its lights on the faders: one light a fader, in the order the layer lists
them, eight at a time (**BANK** / **CHANNEL** page them). The display says
**LY** (**ST** at the cue's layers), the chip *X-Touch: Show Tree · Warm ·
lights 1-8*, and the strips name the lights over their levels. A fader
sets that light's level in this cue: picked up where the light is, then
pending (green, a star) until **ENTER** keeps it as that light's own value
(an exception under the layer, one undo step) or **CANCEL** lets it go.
A light with no dimmer (an RGB wash, a tube) has its level all the same:
the fader dims its colour, and **ENTER** keeps that level as its own
Dimmer, its colour untouched. A hand resting on a fader changes nothing;
**ENTER** with nothing moved says *nothing to store* and its lamp blinks
once. Each strip's V-Pot turns that light's position, colour or beam (below). **SEL** on a strip selects that light
(on the screen too), **◀** / **▶** step light to light, and the lit **SEL**
again goes back up; so does **▲**, another cue or another mode. A layer
only tracked in can't be gone into: ride it and **ENTER** to make it this
cue's own first. (**▶** and **SEL** open it like any other layer; **▼** then says so.) **▼** again (inside a layer of colour lights) puts its
**colour** on the faders, part by part in the Look Editor's order: Red,
Green, Blue, then White, Amber and UV where the lights have them (the
display says **CO**). The faders show the colour itself, before the
light's level dims it (blue at full reads 100% on a light at 47%). With a
light selected (**◀** / **▶**) the faders mix
that light's colour, else the whole layer's; the parts you don't move stay
as they show; **ENTER** keeps the mix as one
colour, **▲** goes back to the lights. Nothing needs the keyboard or mouse: jog to a cue, **▶**
to a layer, **▼** into it, ride, **ENTER**, **▲**.

**Aim with a game pad (0.7).** A game pad (a DualSense, a DualShock 4,
an Xbox pad) is the quickest way to aim lights while you program from the
board. Plug one in, go into a layer with **▼**, and pick a light with
**◀** / **▶** or its **SEL**: the pad's **left stick** moves that light's
pan and tilt (8° a second at a full push), the **right stick** finely (1°
a second), as in [Focus this cue](refine.md). With no light picked the
sticks move the whole layer. The move is pending like a fader's ride (the
light is on stage where you put it, the show is not changed yet): **A** on
the pad keeps it in the cue as that light's own position (as **ENTER**),
**B** lets it go (as **CANCEL**). It works in Design only, and only while
the board is inside a layer; the follow spot and the focus tools keep the
pad while they run, and a pad armed to run cues keeps **A** and **B** for
that. The pad needs the **Focus** job (on unless you turned it off under
**Test Controller and Jobs…**).

No pad? The **V-Pots** aim too. At a layer's lights each light's own
V-Pot moves it, and at the cue's layers each layer's own V-Pot moves the
whole layer (below). Elsewhere (in a layer's colour or effect) they are
the **Position** bank's (Pan on V-Pot 1, Tilt on V-Pot 2):
inside a layer they move the light picked with **◀** / **▶** or its
**SEL**, else the whole layer, a degree a click. Turned quickly they speed
up (up to eight times), so a light crosses the stage in a few turns;
pushed in while turned they go a tenth of a degree a click and never speed
up. **ENTER** keeps it, **CANCEL** lets it go. The first time you aim from
the board with no pad, a tip suggests one.

**Each light's V-Pot (0.7).** At a layer's lights (the display says
**LY**) the faders are the lights' levels and each strip's **V-Pot** is
that light's attributes:

| Key | The V-Pot turns | A push on it steps to |
|---|---|---|
| (none: the default) | its **pan** | **tilt**, and back |
| **AUX** (blinks) | its **colour**: **Red** | Green, Blue, then White, Amber, UV where it has them |
| **BUSES** (blinks) | its **beam**: **Zoom** | Focus, then Gobo where it has them and the show has gobo palettes (it steps through those) |

The key again puts the V-Pots back on pan and tilt, and so does **▲** out
of the layer. In its colour or effect **AUX** or **BUSES** comes back up to
the lights. While the V-Pots are on colour or beam that key blinks (the
others stay lit) and the strips' lower line shows each V-Pot's part and
value (*R 40%*, *Z 25%*, or a gobo's own name); on pan and tilt it shows the part for a moment after a turn or a
push, then the level again. A turn is pending like a fader's ride (the
strip goes green): **ENTER** keeps it as that light's own value, **CANCEL**
lets it go, **UNDO** puts it back. A light with nothing of that kind (no
pan on a wash, no zoom on a par) says so on the footer, and so does a zoom
or focus already as far as it goes that way (*zoom 100%: as far as it goes
that way*: turn it back). Pan and tilt speed
up when turned quickly, as above; colour moves 2% a click, zoom a degree.
For a whole colour at once, **▼** still puts the colour on the faders.

**A layer's V-Pot (0.7).** At the cue's layers, before you go into one
(in Show Tree and Build mode alike), each strip's **V-Pot** turns that
strip's **whole layer** the same way: its pan (a push: tilt), its colour
after **AUX**, its zoom, focus and gobo after **BUSES**, with the same
keys blinking and the same lower line (*P 52%*, *R 40%*: the layer's first
light with that part). A turn moves every light of the layer by the same
amount, so the lights keep their spread: a fan of movers stays a fan, and
lights with different colours each get the same step of red. Nothing has
to be opened first, and the other layers stay as they are. It is pending
like a ride (green): **ENTER** keeps it in the cue, **CANCEL** lets it go.
Some layers say why not on the footer instead: a **hazard's** layer (red,
*SAFE*) is never turned, a curtain or lift moves only when a run plays it,
and an aimed layer follows its target. A layer tracked in from an earlier
cue is turned as a whole as the Encoder bank turns it (**ENTER** keeps it
in this cue, **SHIFT + ENTER** where it tracks from); its lights one by one
wait until it is this cue's own. A hit's strip says to go into it (**SEL**,
then **▼**) to turn its layers.

**An effect's settings (0.7).** On a layer with an effect, **▼** past its
lights (and its colour, where it has one) puts the **effect's settings** on
the faders, in the order the layer page lists them (Speed, Size, Offset...;
the display says **FX**, the chip *· effect*). The strips name the
settings over their values; a list (a shape, a direction) steps through
its choices along the fader; a rate (Cycles per second) runs along the fader
by factor, so its slow end has room. A fader picks up where the setting is, then
sets it at once in this cue, as a change on the layer page does: a shared
effect is copied for this cue first, so other cues keep theirs; one undo
step a move. A setting carried in from an earlier cue reads **T** and the
cue, in blue. **▲** goes back.

**OUTPUTS: the effect, and the jog swaps it (0.7).** **OUTPUTS** goes
straight to the open layer's effect settings from wherever you are (the
cue's layers, the lights, the colour), and its lamp blinks there;
**OUTPUTS** again goes back up to the lights. On the effect's settings the
**jog** swaps the layer's effect for the next (or previous) effect of the
same kind, the way the Look Editor lists them: a pan and tilt effect steps
through the pan and tilt effects and their presets by name, a colour
effect through the colour effects. Each one plays on stage at once and the
footer names it with its place in the list (*Figure 8 (4 of 12) on stage:
ENTER keeps it, UNDO puts Phaser back*, the effect it was by the show's
name); the faders become the new effect's settings, with the speed
it keeps time with and its spread carried over. **ENTER** keeps it (its
lamp is lit until you do), **UNDO** or **CANCEL** puts back the one it was.
However far you spin, it is one undo step, and it is this cue's own: a
shared effect stays as it is in the other cues. Moving a setting's fader,
**▲** or **OUTPUTS** keeps the effect on stage too (**UNDO** still takes it
back). A layer with no effect has nothing to swap: give it one in the
Show Tree first.

**Editing is Design only.** In Operate the strips still name the layers,
but a fader, **SEL**, **MUTE**, **SOLO**, **REC**, **ENTER** or **UNDO** does nothing
and the footer says *Show Tree mode edits in Design only* (once every two
seconds, not on every step of a fader); their lamps are dark. A switch of
mode (**MIDI**, **INPUTS**, **TRACK**, or Design / Operate) drops the rides,
as a GO does. The selected cue moving (the jog, a click in the tree) drops
them too, once the new cue is on stage. A hit's level set on its fader goes
the same way: not stored, it is let go when you leave its cue (going into the
hit and back is still its cue), and the footer names it.

### Build mode (AUDIO INST)

**AUDIO INST** puts what the **Workbench** holds on the strips: one layer a
strip, in the Workbench's order, eight at a time (**BANK** and **CHANNEL**
page them; the chip says *X-Touch: Build · layers 1-8*, or *nothing in the
Workbench*). The display says **BU**; each scribble strip names its layer.
With nothing in the Workbench the strips are blank: **AUDIO INST** again, a
**SEL** or **SHIFT + F1** says why on the footer and in the Board Log.
The strips follow the Workbench: an undo (**UNDO** or ⌘Z) takes a row off
its strip too.

| Control | In Build mode |
|---|---|
| Fader 1-8 | on a **Show Tree cue's own layer** (a cue open in the Workbench): **rides** its level, as in Show Tree mode. On a scene, a collection's member or an effect the fader has no job: its strip shows **--** and the footer says so |
| **SEL** | selects that row in the Workbench, as a click on it: its fixtures the selection, the V-Pots turn it; lit on the row selected. **SEL** again on a cue's layer goes into it (as **▼**, below) |
| **SOLO**, **MUTE** | on a cue's layer, the preview's Solo and Mute, as in Show Tree mode; on any other row, no job (dark) |
| **REC**, **ENTER**, **CANCEL**, **SAVE** | as in Show Tree mode |
| **UNDO** | a fader moved and not stored yet first (as in Show Tree mode); then Build's undo (the same history as ⌘Z in Build) |
| **SHIFT + F1** | **+ Scene**: a new empty scene layer, after the row selected |
| **SHIFT + F2** | **+ EFX**: a new EFX on the row selected's fixtures |
| **◀** / **▶** | the previous / next row selected, as **SEL** (0.7) |
| **▼** / **▲** | **into the row selected** when it is a Show Tree cue's own layer, and back out (0.7): as in Show Tree mode, below |
| **F1-F8** alone | this computer's console keys, as in every mode |
| V-Pots | the Encoder bank, as in Show Tree mode |
| jog | no job in Build mode |

**Inside a row (0.7).** With the Workbench docked in the Show Tree, a
cue's own layer goes in as in Show Tree mode: **▼** puts its lights on the
faders, one a fader (the display says **LY**, the chip *X-Touch: Build ·
All · lights 1-2*), **▼** again its colour part by part (**CO**), **ENTER**
keeps what moved in that cue, **▲** comes back to the Workbench's rows
(**BU**). A scene's, a member's or an effect's row has no cue lights to
ride: **▼** there says so on the footer (edit it in the Workbench).

Editing is Design only, as in Show Tree mode: in Operate the strips name
the layers, and every edit (a fader, **SEL**, **SHIFT + F1**...) is refused
with *Build mode edits in Design only* on the footer.

**What is known, and from where.** Every MIDI number in the profile is the
Mackie Control protocol's, which the X-Touch speaks in its MC mode: faders 1-8 and the master are pitch bend on MIDI
channels 1-9, both ways; their touch sensors notes 104-112 (0x68-0x70); the
V-Pots CC 16-23 turned as sign-magnitude steps, their pushes notes 32-39; REC,
SOLO, MUTE, SELECT notes 0-7, 8-15, 16-23, 24-31; the assign, view, function,
modifier, automation, utility, transport and cursor keys notes 40-101 (**Shift**
70, **Cycle** 86, **Rewind** 91, **Fast Forward** 92, **Stop** 93, **Play** 94,
**Record** 95, **Zoom** 100, **Scrub** 101); the jog wheel CC 60. **Not yet
checked on the unit:** every one of those numbers (the profile was written from
the Mackie Control protocol, not from a capture), the port name on each system
(CoreMIDI *X-Touch INT*, seen on a real unit 2026-12-07, and older firmware *X-TOUCH*; Windows *X-TOUCH* and *MIDIIN2 (X-TOUCH)*), the scribble
strip message (`F0 00 00 66 14 12 00`, 8 names of 7 characters, `F7`: the
Mackie one, with the device id 14 the X-Touch answers to in MC mode), and the
sizes of the drawing, which are the 17.8 × 11.9 in (452 × 301 mm) overall size from retailers'
data sheets with the keys placed by eye. If a key does nothing, open **▾ ▸
Board Log…**, press it, and read its **IN** line.

### Speed mode (USER)

**USER** puts the show's [speed masters](effects.md) on the strips, one a
strip from the left, and the **main beat clock** on the last strip (**SP**
on the display). It is for the run as much as for programming: it works in
Design and Operate alike, it saves nothing, it needs no **SHIFT** in
Operate, and **USER** again (or the key of the mode you came from) goes
back to where you were. **PLAY**, **STOP** and the rest of the transport
keep the jobs they had.

- **Fader**: the master's rate. The middle is the tempo as set (100 %);
  the top runs it twice as fast, the bottom stops it.
- **V-Pot**: the tempo, a beat a minute a click.
- **SEL**: tap. Four taps set the tempo, and the beat lands on the last
  one.
- **MUTE**: pause. Everything on the master holds still (the strip turns
  red and reads *PAUSE*); **MUTE** again runs it.
- A master that **follows** something shows it under its tempo (**TL** the
  Timeline, **MC** the main clock, **S2** another master) and its strip is
  blue. A tap takes it onto its own tempo (white); push its **V-Pot** and
  it follows again.
- **The main clock's strip** (*Main*): **SEL** taps it, the **V-Pot** nudges
  it, and **REC** turns **Listen** on: the clock follows the beat heard on
  the audio input (pick the input in Connections, under Audio). Listening, the
  strip is green and reads *MIC* and the tempo; **REC** again stops. Listen
  is for busking: a timed show follows its Timeline, and a tap is still the
  quickest fix.


## The Behringer X-Touch One

The X-Touch One is a small desk for one hand: one touch-sensitive
3.9 in (100 mm) motor fader, 34 lit keys, a push knob with a light ring, a jog
wheel, a small colour screen (two lines of seven characters) and an amber
number display. It is 7.7 × 9.2 in (196 × 233 mm) and 2.6 in (65 mm) high.
qlcconsole sets it up as **the board that runs the show**: nothing on it, out
of the box, changes the show file.

> **Not tried on a real board yet.** What is here comes from Behringer's quick
> start guide and MIDI table, and from tests on a simulated board. [What only a
> real one can say](#what-only-a-real-x-touch-one-can-say) lists the rest.

![The X-Touch One as the app draws it: PLAY as GO, ◀◀ as Back, STOP with ▶▶ as the stop, the fader as the Grand Master, MARKER to DROP as the cue's hits](../images/board-x-touch-one.png)

Plug it in over USB in its **MC Std** mode, which is how it leaves the factory.
It sets itself up (*Behringer X-Touch One ready on universe 5*, with **Undo**).

| On the board | What it does |
|---|---|
| **PLAY** | GO |
| **◀◀** | Back |
| **STOP** alone | releases the running cue lists |
| **STOP** and **▶▶** held together | the emergency stop: everything |
| The fader | the Grand Master, with its motor and touch sensor |
| **MARKER**, **NUDGE**, **CYCLE**, **DROP** | the cue's hits **H1** to **H4** ([Hit buttons](show-control.md#hit-buttons)) |
| **F1** | Sub GO |
| **F2**, **F3** | Previous Song, Next Song |
| **F4** | Blind |
| **F6** | Blackout (held for 1 s in Operate: [A Blackout key](#a-blackout-key)) |
| Everything else | nothing |

- **The little screen says the next cue**: its number over the first seven
  letters of its name, so you can read what PLAY will do before you press it.
  The amber display says the number of the cue that is on. At the end of the
  list the screen says *END of list*; with no cue list in the Run tab, *NO CUE
  LIST*. While an emergency stop holds, it turns red and says *STOPPED* over
  the number of the cue the next PLAY plays. In [Busking](#show-console-or-busking)
  both are blank.
- **STOP is two keys.** PLAY and STOP are side by side, so STOP alone never stops
  everything: it releases the cue lists, and the footer says *X-Touch One: cue
  list released. STOP + ▶▶ stops everything.* **PLAY** then lets go of an
  emergency stop and plays the cue on the screen, once your hand is off both
  keys and half a second has passed: a PLAY caught by the hand that pressed the
  stop does nothing.
- **A key held down is one press.** A book on PLAY is one GO, and STOP still
  works under it.
- **The keys left with no job are left so on purpose.** **F5** is a gap beside
  Blackout. **RECORD** and **REPLACE** store and edit the show on the full-size
  X-Touch, so here they do nothing; nor do the wheel, the knob, the arrows,
  **BPM/TIME**, **CLICK** and both **SOLO** keys. Give any of them a job by
  clicking it on the drawing in **Control ▸ Control Surfaces…**.
- **It has one fader whatever channel it is on.** Inside, the board plays one
  strip of an eight-strip desk and its master, and **BANK**, **CHANNEL**,
  **MASTER** and **SELECT** pick which. qlcconsole hears all nine as the one
  fader and the one set of keys, and sends the motor, the lights and the screen
  to all nine, so pressing one of those by accident changes nothing. The screen
  is sent again after them.
- **The motor never fights your hand.** While you touch the fader nothing is
  sent to it, and when you let go it stays where you left it.
- **The board drops out mid-show:** the look stays and the Grand Master stays
  where it is. The footer says the board is disconnected, and keeps an amber
  *Desk: 4 keys on X-TOUCH ONE not connected* until it is back. Run on from the keyboard:
  **Space** is GO, and the emergency stop is **⌘⇧Esc** on a Mac,
  **Ctrl+Shift+Backspace** on Windows and Linux. Plug it back in and it takes
  its place by itself: it plays nothing, the fader goes to the Grand Master, and
  the screen and lights come back. A key that was down when it came back does
  nothing until you let go of it.
- **In the wrong mode it says so.** If the board is in its *MIDI* mode, the
  footer and its Board Log say *It is in its MIDI mode, not MC Std* and how to
  change it: hold **STOP** and press the knob, turn the knob to **MC Std**, and
  press the knob until the screen is back.
- **The foot switch socket** has no job until someone has tried one: what the
  board sends for it in MC Std is not in Behringer's table. If the pedal shows in the
  Board Log, it can be learned as GO like any key.

**Hazard keys on the X-Touch One.** The board sets none by itself. The arrows
right of the transport are the place for them, away from GO and STOP: **Hazard
arm** on ▲, **Hazard kill** on **ZOOM** in the middle and **Hazard hold** on ▼.
Learn each in **All Surfaces ▸ GO, STOP and Hazards**. A spotter who is not the
operator is safer with a small board of their own.

### What only a real X-Touch One can say

- The name of its USB port (**X-TOUCH ONE** is expected; a board that is not
  recognised is under **Connected, Not Configured** in **Control ▸ Control
  Surfaces…**).
- That the screen takes the text and the colour, and the amber display the
  numbers, as the full-size X-Touch's do.
- Which channel it starts on, and what **BANK**, **CHANNEL** and **MASTER** send.
- What the foot switch sends.
- Whether it needs its power cycled after its cable was pulled.
- Its measurements: the drawing is placed from Behringer's product picture.

## The Akai APC40 mkII

The board for building looks: sixteen knobs with light rings, nine
faders and forty colour pads. It runs a cue list well too (the pads), but
it has no transport to scrub a timeline.

![The APC40 mkII as the app draws it: GO, Back and STOP on their keys, the faders named for their colours, the knobs for pan, tilt, focus and zoom](../images/board-apc40-mkii.png)

- **Plugged in, it sets itself up.** A notice says *Akai APC40 mkII ready
  on universe N*, with **Undo**, and an **APC40** chip appears in the
  footer. The app sends it into Ableton mode (the pads take the app's
  lights and stop toggling their own) when it is patched, after a replug
  and after the computer wakes; **▾ ▸ Send to Board Again** on its chip sends
  it now. Patch it by hand on MIDI channel **Omni**, with the profile
  **Akai-APC40-mkII** and its feedback line: each track's fader and
  buttons send on that track's own MIDI channel (1-8, the master on 9),
  so on one channel only track 1 is heard.
- **This computer's jobs** (the first time it is patched here): **PLAY**
  is GO, **RECORD** is Back, **Shift + STOP ALL CLIPS** is STOP and the
  **MASTER** fader is the Grand Master. A role you set yourself is kept.
- **The stop** takes two keys: hold **Shift** (bottom right, beside
  **Bank**) and press **Stop All Clips**. The key alone does nothing and the
  footer says *APC40: Shift + Stop All Clips stops.* After a stop, **Shift +
  Play** releases it; **Play** alone says so and keeps the stop. A STOP you
  learn on another key needs Shift too, and Shift itself can't be the STOP.
  Shift is also the Shift for the jobs that take two controls, such as Fade
  and stop.
- **Pages** for building: **Pan** switches the device knobs to **Move**
  (pan, tilt, focus, zoom, gobo) and **Sends** to **Beam** (zoom, focus,
  iris, frost, strobe, shutter, prism); faders 1-6 are red, green, blue,
  white, amber and UV on every page. See [Pages](#pages). The encoder bank
  has an **APC40 (knobs)** preset.
- **Pads.** Give a clip pad a cue, a hit or a scene with **Assign to
  Control…**; its light says what it does ([What a control's light
  says](#what-a-controls-light-says)). **Print Key Labels…** makes labels
  cut to its clip pads and clip-stop keys.

## The Akai APC64

Sixty-four pads and a display make it a good cue board; its faders are
touch strips, so it is weaker for running levels by hand.

![The APC64 as the app draws it: 64 pads, the touch strips and the transport](../images/board-apc64.png)

- **Plugged in, it sets itself up** on its **APC64 DAW** port (its other
  ports, *Notes*, *MIDI* and *Custom*, are listed under it as part of the
  board and need nothing). The app takes its display and writes *qlc* and
  *console* on it; when the app closes the display is given back. Its pads
  match the app only in **Session** mode, which no message can set: press
  **SESSION** on the board. **Check Mode** in its set-up says so if it is
  not.
- **This computer's jobs**: **PLAY** is GO, **RECORD** is Back,
  **Shift + STOP ALL CLIPS** is STOP and touch strip 8 is the Grand Master.
- **The stop** takes two keys: hold **Shift** and press **Stop All Clips**
  (Launch 8). The key alone does nothing and the footer says *APC64: Shift
  + Stop All Clips stops.* After a stop, **Shift + Play** releases it.
- **The Grand Master strip waits for its dot.** Strip 8 takes a touch only
  near its lit dot, so a brush elsewhere on the strip changes nothing
  ([A touch strip waits for the dot](#a-fader-is-picked-up-before-it-follows)).
- **Pages**: turn the **encoder** for **Colour** (strips 1-7: red, green,
  blue, white, amber, UV, intensity) or **Move** (pan, tilt, zoom, focus,
  iris, gobo, intensity). The pads stay free for cues and hits.

## The Akai APC mini mk2

Small and cheap: eight short faders, a master fader and sixty-four pads.
A good fader box for group levels; its scene keys are small for calling
GO, and it has no transport.

![The APC mini mk2 as the app draws it: 64 pads, eight faders and the master, the scene keys with GO, Back and the stop](../images/board-apc-mini-mk2.png)

- **Plugged in, it sets itself up** on its *Control* port (its *Notes*
  port is listed under it, not used).
- **This computer's jobs**: the scene column's top key, **Scene 1** (printed
  *Clip Stop*), is GO, **Scene 2** (*Solo*) is Back, **Slider 9** is the
  Grand Master; **Scene 4** (*Rec Arm*) is **Record into Cue** and **Shift +
  Scene 5** (*Select*) is **Update Cue**
  ([Record into a cue from a board](#record-into-a-cue-from-a-board): the
  turns of an encoder bank on the layer open in the Show Tree). **Left** and **Right** page the faders between **Colour**
  and **Move**, each lit when there is a page that way.
- **The stop** takes two keys: hold **Shift** and press **Scene 8**
  (printed *Stop All Clips*). The key alone does nothing and the footer
  says *APC mini: Shift + Scene 8 stops.* After a stop, **Shift + Scene 1**
  releases it. **Shift** is only ever a Shift.
- **Pads.** Give a pad a cue, a hit or a scene with **Assign to
  Control…**; the pads light in colour. **Print Key Labels…** makes labels
  cut to its pads (on top of the pad, or clear film so the light shows
  through).

## The MaizeDMX Playback Controller

Built for running a show: big **GO** and **BACK** keys, ten faders with
flash keys and its own Grand Master fader. No transport and no turning
knobs.

![The MaizeDMX as the app draws it: ten faders on the Colour page, the X keys, GO and BACK](../images/board-maizedmx.png)

- **Plugged in, it asks once.** It shows up as **USB2.0-MIDI**, a name many
  USB MIDI boxes share, so a notice asks *USB2.0-MIDI Port 1: is this a
  MaizeDMX Playback Controller?* **Use It** sets it up with its profile
  **MaizeDMX Playback Controller** and its feedback line; after that it is
  set up by itself. The map and its jobs come from the profile, never the
  port's name.
- **This computer's jobs**: **GO** and **BACK** are GO and Back, **X10 +
  X9** together are STOP and the **GM** fader is the Grand Master.
- **The stop** takes two keys: press **X10** and **X9** together, either
  first. **X10** alone is only an ordinary stop (it releases the running cue
  lists, rule 10) and, with nothing running, the footer says *MaizeDMX: X10 + X9
  stops.*; **X9** alone is the Move page (it switches when you let it go, so
  a press that becomes the stop never switches the page). After a stop, one
  press of **GO** releases it. A STOP you learn on another key is refused
  alone the same way: the chord is always the stop. On the map and on
  printed key labels **X10** reads *X9+STOP*. **X9** and **X10** take no show
  trigger (rule 12): Assign to Control… refuses them, and one a show file
  has there never fires -- not when you let the key go, never as half of the
  stop -- and the footer says *… is part of the MaizeDMX's stop (X10 + X9
  together): a trigger there never fires.* A key held more than 3 seconds no longer counts as half of the
  chord: pressing the other key then does nothing (no stop, and neither
  key's own job), and the footer says *MaizeDMX: press X10 and X9 together
  to stop.* Let go and press the two together.
- **Blackout.** Its **BO** key is printed Blackout; the map says *Blackout
  (coming)*. Give it **Blackout** on the map: it follows the Blackout key
  guard ([A Blackout key](#a-blackout-key)), as every board does.
- **Lamps.** The small circles above the faders (*LED 1* to *LED 11*) are
  lights, not knobs: the map draws them as lamps. Its keys light by the
  note they send, once its feedback line is patched; **▾ ▸ Lamp Test** on
  its chip lights each in turn.
- **Pages**: **X7** is **Colour** (faders 1-6 red, green, blue, white,
  amber, UV; 7, 8 hue and saturation; 10 intensity) and **X9** is **Move**
  (pan, tilt, zoom, focus, iris, gobo, gobo rotation, frost), each lit
  while it is on. See [Pages](#pages).

## Pages

**A page is a labelled layer of the desk: colour on the faders, moves on
the knobs.** Each drawn board comes with a page set: named pages, each
giving its controls a job (an attribute of what you are editing: *Red*,
*Pan*, *Pan fine*, *Zoom*). The map labels every control with its job on
the page on now, the colour faders in their colours, and the footer chip
names the page: **APC40 · Move**.

- **Design only.** In Design a page edits what the encoders edit: the look
  open in the Look Editor, else the selected fixtures or group of the
  scene in Build. One move is one undo step. In **Operate** a page does
  nothing and its controls are the show's again: a trigger or a Virtual
  Console control you assigned to one works as you set it up, its light
  too (in Design a page key's light is the page's). While a Learn
  listens, the page rests. In Design
  the page has them, and the map names the show's job as kept from it.
  [Edit Live](edit-live.md) lets a page trim the running cue in Operate.
- **A fader picks up first.** A page's fader does nothing until it meets
  the value it edits, then follows; the Workbench line says where to move
  it (*Red: move it to 50%*). After a page switch or a new selection every
  fader picks up again, so a value never jumps.
- **A knob turns.** It moves the value from where it is. A knob marked
  *fine* turns the same attribute by the small step: on the APC40, knob 1
  is pan, knob 2 pan fine.
- **Never the desk's.** This computer's GO, Back, STOP and Grand Master
  are on no page; a page set that puts a job there is refused.

| Board | Pages | How you switch |
|---|---|---|
| **APC40 mk2** (*Build*) | **Move**: device knobs 1, 2 pan and pan fine; 3, 4 focus and zoom; 5, 6 tilt and tilt fine; 7, 8 gobo and gobo rotation. **Beam**: zoom, focus, iris, frost, strobe, shutter, prism, prism rotation. On every page: faders 1-6 red, green, blue, white, amber, UV, fader 8 intensity; track knobs 1, 2 hue and saturation. | **Pan** (Move) and **Sends** (Beam), lit when on; **Device ◀ ▶** step |
| **APC64** (*Build*) | **Colour**: touch strips 1-7 red, green, blue, white, amber, UV, intensity. **Move**: pan, tilt, zoom, focus, iris, gobo, intensity. The pads stay free; strip 8 is the GM. | Turn the **encoder** |
| **PMJ Blackout X1** (*Pages*) | **Looks** (on at start): the faders edit the open look (a colour look: 1-6 R G B W A UV; a dimmer look: 1), else the intensity of selected fixture N; encoders pan, tilt, hue, saturation. **Fix Cont**: faders 1-6 colour, 10 intensity, encoders pan, tilt, zoom, focus; press it again for gobo, gobo rotation, prism, iris. **Groups**: fader N is the level of the open scene's group N. **Effects** and **Macros**: nothing yet (their keys dim; the map and the Workbench say *Effects: coming*). Every fader picks up first; **1-Up…10-Up** zero the open look's channel on any page. | The mode keys, the lit one is the page |
| **MaizeDMX** (*Colour*) | **Colour**: faders 1-6 red, green, blue, white, amber, UV; 7, 8 hue and saturation; 10 intensity. **Move**: faders 1-8 pan, tilt, zoom, focus, iris, gobo, gobo rotation, frost; 10 intensity. | **X7** (Colour) and **X9** (Move), lit when on |

**Which set, and sharing one.** The **Pages** row over each map picks the
set this board uses **on this computer** (by the device, like this
computer's desk), names the page on now and how to switch. **Export…**
saves the set as a `.pageset.json` file; **Import…** adds one made for
this board (it is checked first: a set for another board, or one with a
job on the desk's controls, is refused with the reason). The built-in sets
cannot be changed: export one, edit the file, import it under a new name.
A set in your page sets folder that puts a job on the desk's GO, Back,
STOP or GM (edited by hand) is not used, and the Pages row says why.
A show saved with a set other than the board's own remembers it; opened on
a computer that uses another, the row offers it (**Use It** or **Not
Now**). Making pages in the app is the next step.

A show's **encoder bank** on the same board wins: while it is on, that
board's pages rest.

## The emergency stop

A control surface can have **one emergency stop**: **Emergency Stop…**, the
button under the Control Map table.

- It is **ALL OFF** through **the one path** every stop takes: the screen's
  **Stop All** (its button, Control ▸ Stop ALL Functions! and its key), a
  Virtual Console **Stop All** button with no fade, the pad's four-together
  stop, the phone page, Companion's ALL OFF and QLab's or MSC's ALL OFF.
  Each does the same: every function stops, every Show-only fixture is cut
  (but its pan and tilt, fine channels too, stay where they are: a
  Show-only head never moves when you stop), every fixture goes to rest, and the Simple Desk and Virtual Console
  **Level** sliders let go of what they hold -- all but pan and tilt, which
  stay where they are, as Stop All leaves every head, so no head swings
  across the stage. None can drift from the others.
- **Stop All is never greyed.** A level held with nothing running (a Simple
  Desk channel, a Level slider) is what it is for too, so it is always
  there. A level let go of stays out, through a GO, until you move its
  fader again (or pick a level or colour from its Click & Go); a fader left
  up on the screen does not light anything until then. (A master, Grand or group, only scales what is lit: it lights
  nothing of its own.)
- Its key is **⌘⇧Esc** on a Mac and **Ctrl+Shift+Backspace** on Windows and
  Linux (Ctrl+Shift+Esc opens the Task Manager on Windows, which would take
  the press first).
- It works in **Design and Operate**, at any moment, on Windows too, and
  needs no arm and no PIN (from the Control Map). It is never held by the double-GO guard.
- **Every press is ALL OFF.** It does not toggle, and holding it down does
  nothing more. The release does nothing.
- It is **learned on a button**, with a second press to confirm: press the
  button, release it, press it again. The dialog says so while you do. It
  refuses a control its input profile calls a fader, knob or encoder, and a
  control that sends two different values with no release between (a fader
  moving); a CC fader with **no profile** that only ever sends 0 and 127
  cannot be told from a button. A computer key is refused (a key works only
  in Operate).
- **It beats any learn.** A learn left waiting (an Encoder learn whose panel
  was closed) or an Assign to Control window that is open never eats a press of
  the stop. Learn dialogs refuse the stop's own control.
- **A stop is never lost for more than one press.** An extra ALL OFF is
  better than a missed one, so nothing marks a bound stop dead for good. Two
  rules: **(a)** a value above 0 that follows a 0, or the first value after
  the show loads or the controller is plugged in, is a press and fires;
  **(b)** any other value above 0 fires when a second has passed since the
  last ALL OFF that control sent. So a held button that keeps resending, or a
  fader that keeps moving, sends ALL OFF about once a second. The second's
  wait starts only when an ALL OFF actually ran.

  | The control sends | The stop does |
  |---|---|
  | 127 held, repeating at once | one ALL OFF |
  | 127 every 0.6 s for 3 s, never a 0 | one about every second (3 or more) |
  | 127, 0, 90, 0, 60, 0 (a velocity pad) | three |
  | 100, then 80 a moment later (the release was lost), then 0, then 100 | one, then one (the 80 is the same hold); flagged |
  | 100, then 80 five seconds later | two; not flagged |
  | 100, then 100 after a second | two |
  | 1, 1, 1, 127, 1 (a relative encoder, never 0) | one in the first second, flagged |
  | a fader swept quickly | one, then about one a second while it moves; flagged |
  | a fader moved once a second or slower | one for each move, **not** flagged |
  | a fader that reaches 0 between moves | one for each press after the 0; flagged |

- **A stop on the wrong kind of control is flagged loudly, not disarmed.**
  When different values arrive with no 0 between and less than a second apart, the footer says once
  *The emergency stop is bound to …, which moves like a fader: learn it again
  on a button.*, and the Emergency Stop… button and the Control Map row go red
  and say *moves like a fader*. The flag stays until the stop is learned
  again (an unrelated learn or removal keeps it) and the stop still fires as
  the table shows. A fader moved slowly enough (a step a second or slower) is
  never recognised, because it looks like a button pressed again; it stops
  the show on each move, which is the safe side. If the input profile calls the control a fader or knob, the stop
  **still fires** under the same press rule, and is flagged the same way: the
  footer says once per hold that it is a fader or knob, and the button and row
  say *is a fader or knob*; learn it on a button. A computer key (a show file
  can put it there) cannot be the stop: the press is refused in words on the
  footer and the button and row say *a computer key cannot be the stop*.
- **A button that keeps resending its value while held** fires one ALL OFF at
  the moment you learn it. That is deliberate: an extra ALL OFF beats a
  missed one.
- **A lost release at learn time** does not hold the first real press: the
  press that taught the stop is ignored until its release, until a second value arrives, or for one second.
- **A device that comes back sends its whole state**, and that is not a press.
  For half a second after a desk is plugged back in (or found again after a
  sleep), a stop whose first value is 0 is at rest, and the one press value
  that follows it in that half second is the desk's state dump: no ALL OFF,
  and the notice says *Ignored STOP's first value after replug (state dump)*.
  Only one value is ever ignored: a release and a press after it (a double
  tap on STOP right after the replug) fire ALL OFF. A first value above 0 is
  a press: one ALL OFF, however often the dump repeats it. After the half
  second every press is a press again.
- **Every other button is the other way round.** A GO, a Back, a hit, any
  other trigger, a Virtual Console button, this computer's GO and Back and
  the PMJ's Go and Back ignore every press value in the first quarter
  second after the desk comes back (that is the desk's burst, never a hand:
  some desks dump a key as release, press, release). For the rest of the
  half second they act only on a press that follows a release (0) from the
  same button: a "pressed" in the desk's dump is ignored, and the notice
  says so (*Ignored GO of Main's first value after replug (state dump)*).
  An unwanted GO is worse than a missed one: if nothing happened, press
  again. This computer's STOP keeps the stop's rule above. Faders are not
  affected: they pick up where they are, as before.
- **When the stop's desk is missing, you are told.** The Control surfaces
  hub's stop line turns amber and says *its device '…' is not connected, so it stops nothing
  until it is back* (or that its universe has no input patched), and Show
  Review's **CTL-01** says the same before the show. The screen's Stop All
  still works.
- It is saved with the show. A QLC+ 4 build opens the show and skips it.
- **No switch hides it.** With **Control Surfaces** turned off for the show
  (View ▸ Workspace ▸ Custom…, see
  [Features](getting-started.md#features)) the triggers and the encoder bank
  are put away, but the **Emergency Stop…** button stays and the stop still
  fires.

On **Companion**, the **ALL OFF** preset needs the key **held for one
second**, so a brush on the Stream Deck does not stop the show. It is not on
any dial, and it works with *Allow GO from the phone Run page* off and
**needs no PIN** (board Q323): ALL OFF and Stop from Companion or the phone
page never wait on the show's PIN; everything else does. That switch
(Settings ▸ Crew & Phones) is Companion's too: GO, Back, Stop and every other run
command from a Stream Deck follow it as the phone does; only ALL OFF does
not.

## The Control Map

How to learn a control and how a press acts is in [Control
Map](other-improvements.md#control-map-midi-and-osc-triggers). Two things
that matter to a desk:

- **Momentary** on a hit whose effect is set to run **Once** (or N times): a
  tap plays it to its end. A hit that reaches a hazard, a laser, fog,
  machinery or a switched outlet always stops when you let go.
- **Momentary** (on while held) lets go at the release, even if you changed
  mode or armed something else in between.
- A fader or a CC that goes on sending values is **one press** until it goes
  back to 0. Use a Virtual Console slider for a fader that sets a level.
- **GO and Back on one list.** A cue list's **Assign to Control…** learns its
  GO or, with **When pressed** set to **Back**, its Back: two controls, one
  list. Back goes back one cue on each press (the release does nothing),
  through the same path and the same double-GO guard as the Run tab's Back,
  and it is armed where the list's GO is. **Stop the list** stops it from
  either control: chosen with the window on the Back, the Back becomes a
  stop button (as the Control Map table's Back row allows) and stays one.
- **A GO, a Back or a hit is never learned on a fader.** Learn hears what
  the control sends: a fader or knob (its profile says so, or it sends
  different values with no 0 between, the emergency stop's own test) is
  refused, *CC 7 is a fader or knob (it sends a range of values): a GO fires
  on a press, so it takes a button, pad or key.* A scene may still go on a
  fader (one press until it is back at 0).
- **A latching button is flagged.** A button that sends on at one press and
  0 at the next (a toggle switch, a pad set to latch) reaches the show only
  every other press. Learn hears it when you press it a few times (on, then
  0 a press later, then on again; a momentary button let go within a
  second and a half is never taken for one) and turns **Toggle** into
  **Start only**, saying so. A mode you chose yourself is kept and the
  note says so: **Stop only** still stops, **Momentary** follows the
  latch (on, then off), and a list's **GO** or **Stop the list** stays
  what it is. Set the button to momentary on the controller if it can be.

## Assign to Control

Right-click a cue list, a cue or a hit and choose **Assign to Control…**
(it was *Learn Trigger…*; one item per thing, and once assigned it reads
*Trigger: Note 60 (C4), MIDI ch 1…*). A cue list's window assigns its GO
or, with **When pressed** set to **Back**, its Back. In the qlcconsole and
Everything views that is what a control fires: a cue, a list or a hit. A
raw scene or effect is offered it only in the **Classic QLC+** view; an
existing trigger on one keeps working and stays in the Control Map table.

The window is your desk as a list:

- **Who has each control, before you press.** Every control something
  already listens to is listed with its owner: *Scene: Warm (Control
  Map)*, *Button "House lights" (Virtual Console)*, the encoder bank, a
  master. This computer's desk roles read *this computer's GO
  (Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards) · can't be taken*, greyed: a show never
  takes them. The controls of each patched profile are listed too, free
  ones as **Free**.
- **Press or move a control to find it.** The press selects its row
  (added if it was not listed) and **fires nothing**, in Design and in
  Operate: no trigger, Virtual Console widget, master, channel group,
  game pad's Run button or desk GO hears a press while the window is open,
  and a fader pulled to the bottom stays where the show had it while the
  window is open. When you close it (OK or Cancel) each control you moved
  is heard once where you left it: a submaster or the Grand Master follows
  its fader to where it now is, and a button held down before you opened
  the window is let go of. A button pressed and let go in the window fires
  nothing, and so does an encoder turned in it: an encoder sends turns,
  not a place, so nothing it drives moves on the close, and its next turn
  counts from where it is now. The **emergency stop**
  (the show's and this computer's) still stops, and this computer's Grand
  Master still follows its fader. Clicking a row only finds it: the press
  on the device chooses.
- **The row says so as soon as you press.** Who Has It changes from *Free*
  to what you are assigning, *Hit: 1.1.2.H1 Stab* *(not saved until you press
  Assign Drop)*, and the button reads **Assign Drop** (the control you
  pressed). Nothing is kept until you press it. Open the window again and
  the row reads *Hit: 1.1.2.H1 Stab* *(this one)*.
- **A key the board uses in another mode says which.** The X-Touch's SAVE,
  UNDO, CANCEL and ENTER are free in Cues mode, and the board's own in its
  Show Tree and Build modes, where a trigger on them doesn't fire.
- **A GO, a Back or a hit is refused on a fader**, said in the window and
  on the fader's row (*a fader: a GO or a hit takes a button*).
- **A latching button is flagged** on its row (*latching: set it to
  momentary*), with the note below.
- **A Stream Deck through Companion.** While a phone or Companion is on
  this show's Run page, the window says a Stream Deck key is set in
  Companion, not pressed here: a key there sends GO, Back, ALL OFF or a hit
  through the qlcconsole module's presets.

**Control ▸ Control Surfaces…** has the same finder for any control: the line
**Press or move any control** under a board's map names who has
the control you touched last, or says it is free. Unlike the window, the
press there still does its job.

## Where a trigger works

Every trigger has a place, chosen in **Works** when you learn it and
changed later in the **Works** column of the Control Map table:

| Works | Armed while |
|---|---|
| **In cue 2.3 …** | that cue is the live cue of its list (the GO that leaves it disarms it) |
| **In song 2 Everybody Scream** | the live cue of its list is one of the song's cues -- never while the song is left out tonight (the running order), not even after a jump into it |
| **In cue list Act 1** | that list runs, or it is the current production's main list and nothing of that production runs |
| **In production …** | that production is current (or none is) |
| **Everywhere** | always -- what every trigger was before places, and what every older show loads as |

This is the hits' own rule: a trigger in cue 2.3 is armed exactly when a
hit living under cue 2.3 is. In **Design** a place is also armed while you
are looking at it: the cue (a sub-cue of it, or one of its hits) selected in
the Show Tree, the song's header (or a cue of the song) selected, the Run tab's list standing by in the song,
or the list selected there or chosen in the Run tab. The Operate / Design
rules above still apply on top.

**What a hit does in Design.** While the cue you picked is in preview, a
hit's key plays the hit **over that cue**, as a preview too: machinery stays
where it is and hazards stay off. With the hit itself picked, a press plays
it again from its start. Its row in the Show Tree has the **▶** and the bar
of a live cue while it is on, and its key goes from ready to running (on the
X-Touch: from steady to blinking). Picking another cue lets go of it. Once a
GO has taken the stage, the key fires the hit for real, as in Operate.

**A bank of pads per song.** A song (a section of a list, under a
numbering scheme or started by hand: [Songs and
sections](show-tree.md#songs-and-sections)) is offered in **Works**
between the cue and its list. Learn pads 1-8 on song 2's hits *In song 2*
and pads 1-8 again on song 3's *In song 3*: when the next song starts the
pads are its, with no paging, and dark in a song that has none. A hit can
live in a song too (drag it onto the song's header), and then its
trigger is offered the song and its cues. Renumber the song (2 → 4) and
its triggers and hits go with it -- a trigger keeps *which song*, not its
number, so a new song 2 is never the old one's. A song that goes (its
cues deleted, the Numbering scheme changed) sends its hits to its list and
holds its triggers: kept, never armed, said in Triggers by place, and armed
again only if that song comes back.

**Assign to Control… offers the place.** From a hit's right-click it starts
at the hit's own place, and a hit is offered only its own place and the
ones inside it: a hit fires only where its place is live, so a trigger
wider than that would hold the control and fire nothing. (One left wider
in an older show does not hold it: where the hit cannot fire, the next
wider trigger on that control fires.) A cue list's GO and a jump to a cue start at
**Everywhere**: their job is to bring that list or cue live, and a trigger
that works only once it is already live could never start the list or jump
to the cue. The cue or list you right-clicked is offered in the list, with
the places around it (the cue's list, its production) and the cue live
now. Learned from a scene or effect in Build it starts at Everywhere. Under the control, a line says what the control will do where:
*Key · F6: Scene: Warm everywhere, except Scene: Strobe in cue 2 Chorus.*

**Several triggers on one control.**

- At **different places**, the **narrowest armed** one fires: cue, then
  song, then cue list, then production, then everywhere. Learn says so in that line,
  and Learn does not refuse it. Two places of one kind live at once (two
  running lists, two cues of two lists) never step through each other:
  the one in the Run tab's list fires, else the first in the table.
- At the **same place**, Learn refuses it, naming the trigger that is
  there, with **Move It Here** -- and, on a button or key, **Step Through
  Them**: both stay and each press fires the next one (as a VC button with
  two hits at one place does). Each place keeps its own turn: when a cue's
  own trigger has the control for that cue, the list's pair carries on
  where it was in the next cue, and the control's light is the one that
  fires next. A pair you stepped through is not listed
  under **Who has it now**: it is your choice, not two jobs.
- The table's **Works** does not offer a place another trigger on that
  control already has: moving there would take that trigger. Learn the
  control again to replace it or step through them.
- Another listener (a VC widget, the encoder bank, a master, the PMJ) is
  refused whatever the place: those listen everywhere.
- **A show list's GO or Back is never shadowed** (rule 11): a narrower
  trigger on its control is refused whatever the place, with no Step
  Through Them; one a file has anyway never fires (**Its light** *Dark
  (kept: the GO on this control has it)*).

**Letting go.** A trigger whose place is no longer live can still stop
what it started (a Toggle press, a Momentary release): only a start is held
back. A computer key keeps the key rule there too: in Design a scene or
effect key does nothing, in its place or out of it. Its light stays bright while that runs, then goes dark.

**A place that goes.** Delete the cue, cue list or production a trigger
works in and the trigger moves out, as a hit does: to its production, or
everywhere when that is gone too (never onto a place another trigger on
that control has while a wider one is free). When every place it could
move to already has another trigger on that control, it stays where it
was and never fires -- it is not made to step through with that one --
and the note says so: choose a place in **Works**, or remove it. A hit's
trigger follows the hit when you move the hit to another place, with the
same rule. **Control ▸ Control Surfaces… ▸ All Surfaces ▸ Options ▸ Triggers
by place** and the trigger's **Works** say what happened: *Scene: Strobe
worked only in cue 2 Chorus, which was deleted: it works in production
Show now.* Undo the delete and it goes back.

**A place from a newer version.** A show saved by a later qlcconsole may
have a trigger at a place this one does not know (a layer, an effect). It
is kept, saved back exactly as it came, and never fires here: **Works**
says *In a place from a newer version*, **Its light** *Dark (place from a
newer version)*, and Triggers by place says so. Choose a place in Works
to use it here.

**A trigger from a newer version.** A later qlcconsole may write a trigger
this one can't run at all (a fader riding a layer or an effect). It is
listed at the bottom of the Control Map table as *… from a newer version:
kept, not used here*, never fires, and is saved back exactly as it came,
so opening and saving the show here never loses it. **Remove** takes it
out. A trigger this version knows but with something a newer one added
(*Ride="Level"*) is kept the same way and never fires: run as a plain
trigger it would do the wrong thing. (The emergency stop always stays
armed.) Its control stays its own: Assign to Control… refuses it until the
kept trigger is removed.

**Controls here.** The Show Tree's page of a cue, a song and a cue list
has a **Controls here** line: each control that works there (*Key · F5 ·
Scene: Stab*), one at a place around it said so (*Pad 5 · Flash Truss
(song)*), and a control's everywhere trigger that a narrower one takes
over here (*Key · F6 · Scene: Warm (everywhere, except here)*). Click one
to open it in **Control ▸ Control Surfaces… ▸ All Surfaces ▸ Control Map**. Nothing is
edited there; **Assign to Control…** stays on the right-click.

**Lights and the hub follow what is armed now.** A control's light is the
one of the trigger that would fire: when the GO leaves cue 2.3, a control
learned there goes dark (or shows the everywhere one's light). The table's
**Its light** says *Dark (not live here)*, *Dark (its hit is not live
here)* (a hit's trigger whose hit's own place is not live) or *Dark (a
narrower place has it)*. **Control ▸ Control Surfaces… ▸ All Surfaces ▸ Options ▸ Triggers by place** lists each control with a
trigger at a place, what it does where and which trigger has it now
(*Now: Scene: Strobe (in cue 2 Chorus)*).

The **emergency stop** has no place: it is everywhere, alone on its
control, and comes before every trigger and every place.

## What a control's light says

**The lamp rule: every key that would do something now is lit.** On every
board with lamps (and a feedback line), a key that a press would act on is
lit **dim** (or **on**, where the board's lamps are on / off only); a key
whose job is on now -- a list running, the mode it picks, a track muted, a
toggle that is on -- is **bright** (or the board's own **blink**, where
**on** already means "ready"); a key that would do nothing -- no job,
refused in this mode, nothing to act on -- is **dark**. The lamps follow
every change: Design and Operate, a board's own mode (the X-Touch's Cues
and Timeline), its page, **Shift held** (a key that works only with Shift
lights while Shift is down; a key that Operate asks to be pressed *with*
Shift -- a mode key, **PLAY** to start the Timeline -- can be used, so it
is lit with Shift up too), a list starting or stopping, a Timeline
playing. A key's lamp is read from the same answer its press reads, so a
lit key always acts and a dark one never does. Shift itself is a modifier:
it does nothing alone, so it is dark at rest and lit while held. The one
exception is the emergency stop: it is always lit, so it can be found on
a dark stage, even where Shift is needed with it.

| Board | Ready (a press acts) | On now (engaged) | Can it dim? |
|---|---|---|---|
| **APC mini mk2**, **APC64** pads | the job's colour, dim (25 %) | the same colour, full | yes |
| **APC40 mkII** pads | the job's colour, its dim shade | the colour, full | yes (a darker colour) |
| **APC mini mk2**, **APC64**, **APC40 mkII** buttons | on | blinking | no: on / off |
| **X-Touch**, **P1-M**, **FaderPort 2** | on | blinking (the board's own blink) | no: on / off |
| **LPD8 mk2** | the job's colour, dim | the colour, bright | yes |
| **LPD8** | on | on | no: on / off, no blink |
| **MaizeDMX** | dim | bright | as the board shows its levels |
| **PMJ Blackout X1** | lit | blinking | idles dim by itself (below) |

The colours on a colour pad are the LPD8 mk2's: **GO green**, **Back
amber**, **STOP red**, **Shift white**, any other job **blue**.

A desk with a feedback line gets its lights from the show, so a button says
what it would do **before** you press it. Every light is read from the one
place that owns the answer -- the same place the Run tab, the footer and the
pad read -- so no two surfaces can disagree.

| The light | What it means |
|---|---|
| **dark** | Pressing it does nothing here, now: a hit whose place is not live, a cue list or cue that is not armed in Design (rules 2 and 3 above), a *Stop only* control with nothing to stop, a cue list with every cue cut, or the thing it fired is gone. The footer says which when you press it. |
| **dim** (on, on a board that cannot dim) | Ready: a press would fire it. |
| **bright** (the board's blink, on a board that cannot dim) | What it fires is running. |
| **no light** | A trigger learned on another board (the PMJ's channel 9 note 1) on a universe whose drawn board has no such control: it sends no lamp, so an APC pad never blinks for a control it does not have. |
| **two blinks** | The double-GO guard held a command on that cue list ([Two GOs at once](show-control.md#two-gos-at-once)). The light then goes back to what it was saying. |
| **the emergency stop's button** | Dim at every other moment -- it always works, so it is always findable on a dark stage -- and **lit** from an ALL OFF until the next GO. Every other light is dark while it is lit: after an ALL OFF nothing is ready until the show runs again. |

The same words are in the **Its light** column of the Control Map table, so
a desk's lights can be read from the laptop with no desk plugged in.

**This computer's STOP, GO and Back light the same way.** On a desk with a
feedback line, this computer's STOP has the emergency stop's light, and its
GO and Back the light of the show's GO and Back of the Run tab's list
(they are always armed, in Design and Operate). A board's own overlay (the
PMJ's) leaves those buttons to them.

**A desk that glows dim by itself: the PMJ Blackout X1.** The PMJ lights every
button at a low level (15) when it is idle. There a dim light could not be
told from a button that does nothing, so on the PMJ the show uses its
profile's two levels instead: **lit** (127) when a press would fire it now
(a hit only while its place is live) or what it fired is running, **dim** at
every other moment. The emergency stop's button is **lit at every moment**
-- it always works -- and after an ALL OFF it **blinks lit and dim** until
the next GO. Two blinks are still two blinks. Pads whose low level is a
colour (the APC mini mk2, the Launchpad Mini MK3) keep the table above.

**A pad whose lights are colours, not brightnesses.** Some pads read the
velocity of a light message as a *colour index*, so a dim level there is
another colour, or nothing at all. The drawn APCs are dimmed their own way
(the table above); for a pad the app has no drawing of (the APC mini mk1, a
Launchpad), switch **Dim a control that is ready** off, under the Control
Map table: a ready control then stays dark, and running, GO held and
stopped are unchanged. The setting is saved with the show.

A computer key has no light, and nor has a control on a universe with no
feedback line: the table says so on that row.

## The PMJ Blackout X1

The app's input profile for this board is named **PMJ Black 1**, and so is the
board in shows saved with it: pick that name in the patch.

The PMJ's faders, encoders and buttons work only on an input patched with
the **PMJ Black 1** input profile, and only there. Patch it as an input on
**any MIDI channel**, with the feedback line, and the profile **PMJ Black 1**.
No restart: the board is found as soon as it is patched (or its profile is
set), and its lamps light then.
Any other controller that happens to send the same MIDI channel 9 notes or
CCs does nothing to it, and the PMJ's lights are sent only to the universe
the profile is patched on.

![The PMJ Blackout X1 as the app draws it: its faders, encoders and mode keys, Go and Back](../images/board-pmj-black-1.png)

The drawing is to scale: each key, knob and fader is where it is on the board's
control plate, read off PMJ's own picture of it. The case around the plate and
its sloped front are not drawn.

- **Master** is the Grand Master. **O** is Blackout (a toggle, not a stop):
  one press in Design, held for 1 s in Operate, as the **Blackout key guard**
  says ([A Blackout key](#a-blackout-key)). **Seq** is Blind, done when
  you let go of it.
- **Seq + O is the stop.** Hold **Seq** and press **O** (or the other way
  round): ALL OFF, and the pair is never a Blind or a Blackout as well. Neither
  key alone stops anything: **O** alone is still the Blackout key.
- **Ch 1-10** and **Enc 1-4** do the job of the page on now ([Pages](#pages)):
  on **Looks** the faders edit the open palette (Colour: R G B White Amber
  UV; Dimmer: intensity) or, with fixtures selected, their intensity, and
  the encoders pan, tilt, hue and saturation. **1-Up…10-Up** zero that
  fader's target on Looks. These are **Design only**: in Operate they are
  refused with the sentence above.
- **Select 1-10** and **Load 1-10** change the selection and work in either
  mode.
- **1-Down to 10-Down**, the bottom row beside Go, play the hits **H1** to
  **H10** of the cue you are in ([Hit buttons](show-control.md#hit-buttons)).
- **Two boards.** Only the first universe patched with the PMJ Black 1
  profile is heard. If a second is patched, the footer says *A second PMJ
  Blackout X1 is patched on universe N: only universe M is heard. Unpatch one.*
- **One lamp writer.** The Down row, and any button you learn for the show
  (**Go**, **Favorites**: a GO, a hit, the stop), is lit by the Control
  Map only. Moving the Master or any other change on the board never sends
  that lamp dark.
- **Go** and **Back** are the Run tab's GO and Back, on the list the Run
  tab plays, in either mode: in Design they do what the Run tab's GO does
  there. Two GOs inside the guard's window are held, as from the laptop
  ([Two GOs at once](show-control.md#two-gos-at-once)). Learn a trigger on
  either in the Control Map and that trigger is its job instead.
- **Left**, **Right**, **Pre Page** and **Next Page** do nothing yet. The
  mode buttons (**Effects**, **Groups**, **Looks**, **Macros**, **Fix Cont**)
  choose the page (see [Pages](#pages)).

### What the lamps mean

One rule for the whole board:

- **Lit**: a press does something now.
- **Blinking**: what is in use now. The board blinks it itself (every half
  second), so every blinking lamp is in step.
- **Dim**: the key has a job, but nothing to do now.
- **Dark**: the key has no job.

| Key | Lit | Blinking | Dim or dark |
|---|---|---|---|
| **Go** | The Run tab's GO would play a cue now. | | Dim: there is a cue list, but nothing left to GO. Dark: no cue list. |
| **Back** | The list is running, so Back has a cue to go back to. | | Dim: the list is stopped. |
| **Mode buttons** (Effects, Groups, Looks, Macros, Fix Cont) | A page you can switch to. | The page in use: **Looks** until you press another (see [Pages](#pages)). | Dim: a page with no jobs yet (Effects, Macros). |
| **1-10**, **1-Load…10-Load** | That strip has a fixture of the scene open in Build (strip 1 the first). | That fixture is selected. | Dark: no scene open, or the scene has no fixture for that strip. |
| **1-Up…10-Up** | That fader edits the open palette now (the Looks page). | | Dark: it edits nothing now. |
| **1-Down…10-Down** | The cue has that hit: a press plays it. | The hit is playing. | Dim: the cue has no hit of that number. |
| **O**, **Seq** | Ready: a press turns Blackout or Blind on. | Blackout or Blind is on. | |
| **A key you learned** | A press would fire it now. | What it fires (a hit, a scene) is running. | Dim otherwise ([What a control's light says](#what-a-controls-light-says)). |
| **The emergency stop's key** | At every moment: it always works. | Lit and dim in turn: the show is stopped (ALL OFF) until the next GO. | |

The app sends each lamp on its button's own note and MIDI channel (the PMJ
Blackout X1's buttons are all MIDI channel 9), whatever channel the MIDI
plugin's feedback line is set to.

#### A lamp lights under the wrong button, or not at all

The board's own setup decides which note each LED listens on. Out of the
box an OpenDeck board's LEDs listen on MIDI channel 1 in factory order, so
the app's lamps light nothing, or light the LED under another button (on
one such board the Effects page lamp lit under 1-Load, Seq's under
Effects, Blackout's under 10-Load, and Go's under none). The app cannot fix that from
here; the board's setup can. With **qlcplus-midi-profiler**:

1. Read it, writing nothing: `qlc-midi opendeck dump OpenDeck -m maps/pmj-now.json --raw`.
2. If its LEDs don't listen on their buttons' notes, pair them by pressing
   each one (`qlc-midi opendeck identify`, it restores the board after),
   then `qlc-midi opendeck align` (it backs the board up first) so every
   LED answers its own button's note on channel 9.

**Lamp Log…** on the PMJ Blackout X1 row shows the last lamps the app sent,
each with its note, MIDI channel, velocity and bytes, so you can tell a
lamp that was never sent from one the board did not light. Its **Lamp
Test** lights one button's lamp at every level and blink the board has,
one step every second and a half: say what each step looks like (a colour
means that LED is an RGB one).

Its page in **Control ▸ Control Surfaces…** says the same.

## A board is set up when you plug it in

Plug in a board the app knows (APC40 mkII, APC64, APC mini mk2, FaderPort
2, iCON P1-M, LPD8 mk2, PMJ Blackout X1, and any other with a built-in profile) and it is set up by
itself: its input is patched with its profile, its feedback goes to the same
device's output, and its init goes out (the APC40 mkII's Ableton mode, the
APC64's display). It goes on the universe it had on this computer last time
when that one is free, else on the first free universe (a new one when
none is). A notice says so, *Akai APC40 mkII ready on universe 5*, with
**Undo**: Undo lets it go, and it is not set up by itself again on this
computer until you patch it by hand. Its console keys (the P1-M's F1-F8) are this computer's from then on, in
every show ([Console keys](#console-keys-this-computers-in-every-show)). The desk roles that set-up gave the
board (GO, Back, STOP, Grand Master) go with it, so the Desk chip never
asks you to patch a board you just undid; a role you bound by hand stays, and a role that set-up took over from another
board goes back to it. Roles seeded in an earlier session of the app are not
released (they are then like roles you bound).
A board the show already has, or
waits for while it is unplugged, is left to the show's own patch.

**A board already patched is put right.** When a board the show has comes
online (plugged in again, the show opened, the app started), its universe
is checked: a feedback that is none, points at another board, at a network
session (*Network RTP Session 1*) or at a port that is gone moves to the
board's own port; a profile that is none, not installed or another board's
becomes its own; then its init goes out. A notice says what was done,
*PMJ Blackout X1: feedback repaired to its own port*, with **Undo**, and the
Board Log has a *Repaired* line. Undo puts the patch back as it was and
leaves it alone on this computer from then on. A feedback you set on
purpose to another port that is here and is not a board is never touched.

The name the computer gives the board is matched loosely: case, a trailing
*(APC64)*, port words such as *MIDI 1* or *Port 1*, and the maker's name do
not matter, but another model's word does (an *APC40 mkII* is never taken
for an *APC40*). A board with several ports is set up on the one its
profile uses: the APC64 on **APC64 DAW**, the APC mini mk2 on its
**Control** port. Its other ports show under it in **Control ▸ Control
Surfaces…** as *part of APC64 (not used by qlcconsole)*; nothing to patch
there.

The **MaizeDMX** shows up as **USB2.0-MIDI Port 1**, a name many cheap
USB MIDI cables share (its chip, USB 1a86:752d, is a generic one), so it
is never set up by itself. The notice asks *USB2.0-MIDI Port 1: is this a
MaizeDMX Playback Controller?* with **Use It**; one click sets it up and
this computer remembers the answer.

A MIDI input that no profile claims (a board qlcconsole does not know by name) is in
**Control ▸ Control Surfaces…** too, under **Connected, Not Configured**: its **Layout** box says *Pick a profile…*, and **Set Up** patches it
with the profile you pick (this computer remembers the answer). **Never for This Board** works on it. A port that
is part of a board that is set up (*X-Touch EXT*, *APC64 Notes*) is not a row. A network MIDI session (*Network RTP Session 1*) is listed too, *Connected, Never Set Up by Itself*: **Set Up** it by hand if a tablet or computer there is a control surface.

**Connections ▸ Devices ▸ Control surfaces** lists every MIDI input device plugged
in, patched or not (the devices stay there; what a board does is in **Control ▸ Control Surfaces…**): the boards set up, each with its universe, profile,
feedback line and init; a known board not set up yet (*APC64 DAW (APC64):
Akai APC64, not set up*); an unknown device (*Launchkey MK4 49 MIDI Out:
not set up*). Click one of the last two for its menu: **Use as** its
profile, **Another Profile**, or **Not a Control Surface** (it is hidden on
this computer). A board the show knows that is unplugged stays in the list,
greyed, *not connected*.

### Unplugged boards

A board the show knows that is unplugged keeps its universe and its patch,
and takes them back by itself when it is plugged in again. In the footer it
is part of the one [surfaces chip](#the-surfaces-chip): when the show uses
the board, the chip turns **red** and says *APC40: not connected*. A board
that drops mid-show also gets its notice (*... disconnected*). Plug it back
in and the chip is normal again. Every board stays listed in **Connections
▸ Devices** and in **Control ▸ Control Surfaces…**, greyed while it is away.

**Which unplugged boards matter.** Only boards the show *uses*. A board
that holds nothing but what its auto set-up gave it is nothing to worry about
while it is away. A board is *used* when any of
these is true:

- a trigger sits on one of its controls that its set-up did not place, or one
  it placed that a person has since changed (**Assign to Control…**, a job
  given on the board map);
- one of this computer's desk roles (GO, Back, STOP, Grand Master...) it holds
  is not on its layout's own default key for that role;
- the show's Encoder bank is on it and is not its layout's preset;
- the show names a page set for its model other than the default.

Its patch, feedback and profile records never count: the auto set-up makes
them.

**A board from another desk is not missing.** A show travels between
computers that have different boards: the one you write it on at home, the
show Mac, a lab computer. A board kept in the show that **this computer has
never had** belongs to the desk the show was written at, so here it is not
missing, used or not: there is no warning and no notice. With no board of
your own set up, the surfaces chip names it in grey, *X-Touch (Not
Connected)*. **Control ▸ Control
Surfaces…** lists it under **In This Show, Not Plugged In**, and **Connections ▸
Devices** says *another desk's or venue's — not used here, kept for it*.
The show keeps its patch untouched, so it works again on the desk that has
it. Plug it in here once and it is this computer's board too: from then on
it is missing here when it is unplugged, as above. This computer's own
boards are set up as ever when the show opens. Which boards a computer has
had is kept in its settings, never in the show.

**A venue's own board is not missing at another venue.** One computer can
tour (a touring rack): its own boards go everywhere, and a room may lend it
a board of its own. A board this computer has only ever had while one
[venue](venues.md) was applied is **that venue's own**: missing there when it
is unplugged, and not missing at another venue or with no venue applied
(*another desk's or venue's — not used here*). A board it has had with no
venue applied, or at two venues, travels with the computer and is missing
anywhere it is not plugged in. A renamed venue keeps its boards. The first
time a venue's own board is plugged in, apply the venue first, or it counts
as the computer's own.

**Not used on this computer.** Which boards belong to a computer is that
computer's to say, not the show's. A board this computer has had once but
doesn't use any more (it went back to the other desk) can be said so where
its warning is: **Not Used on This Computer** on its *not connected* line
in the footer's details, on its surfaces chip's menu, or in **Control ▸
Control Surfaces…**, on the board's **Options** (there, **Used on This
Computer** takes it back). From then on nothing on this computer says it is missing,
and the show keeps it, untouched, for the desk that uses it. Plug it in
here again and it is this computer's board again by itself. A board that
has not been plugged in here for 30 days is not missing either: the
board's page says *Not plugged in here for 41 days*.

Hazard keys are the exception, because nobody can press them. When a board
said not used holds this computer's **Hazard hold**, **arm** or **kill**,
you are told once, with **Open Hazards…** to learn them on a control this
computer has. They are not said again in the footer, but **Show Review**
still names them, the Run tab's Hazards box still says they can't be
pressed, and while this computer's **Hazard kill** can't be pressed the
Board operator's hazards don't arm (the hazard log says *Arm refused*).

**A board is known by its USB ID on another computer.** macOS, Linux and
Windows name one board's port differently (*APC40 mkII*, *APC40 mkII MIDI
1*, *2- APC40 mkII*). The show keeps each board's USB vendor and product ID
with its patch, so on a computer whose system names it otherwise the board
takes the universe the show kept for it, with its triggers, jobs, Encoder
bank and page set, not a new one. A show saved before this, or a board
the system gives no USB ID (one on a MIDI interface's DIN jacks, a network
or Bluetooth port), is matched by its model when the app has its layout. Two
boards of one model: the first one plugged in takes the first universe. **Remove from This Show** takes an unplugged board out of the show: its kept input, feedback and profile and what its set-up placed (its
default jobs and Encoder bank). A notice says so with **Undo**, which puts all
back. It is never offered for a plugged-in board. A
board plugged in again later is set up afresh by itself.

## A board's menu and its Board Log

![The Board Log: what the board sent (IN) and was sent (OUT), with the app's own steps, and Copy for a report](../images/board-log.png)

### The surfaces chip

The footer has **one** chip for every control surface. One board: its name
(**MaizeDMX**, **APC40**: the board's, never its port's *USB 2.0*). Two or
more: **3 Surfaces**. A click opens the board's map (with several boards, the
Control surfaces list). Hold the pointer on it: with nothing wrong it lists
the boards set up and the mode or page each is on; with a problem, what is
wrong, board by board.

- **Red, with a warning sign**: a board set up on this computer is missing
  (unplugged, and the show uses it).
- **Yellow, with a warning sign**: a board has a conflict: a DAW running here
  may also drive it (below), or a control of it has two jobs. The sign is
  there as well as the colour.
- **Grey, *(Not Connected)***: the only boards this show has are not plugged
  in, and none is missed here: one holding just its automatic set-up, or
  another desk's. It says which board to plug in, and it is the first thing
  to give way when the footer is short of room. A board said **Not Used on
  This Computer** is not named.

The **▾** beside the chip, or a right-click on it, lists every board set up
and configured, each a submenu. An unplugged board that is not missed is listed as *(Not
Connected)*, unless another of its model is plugged in or it was said **Not
Used on This Computer**. **Hide “Control Surfaces”** at the foot of the
right-click takes the chip out of the footer. Each board's submenu holds:

- **Map**: the board's map.
- **Send to Board Again**: everything the app keeps on the board, sent
  again as after a replug: its init when it has one (Ableton mode, the
  APC64's display), every lamp and motor fader, and the Grand Master's
  motor when the master is on it. Its tooltip says what it sends and the
  Board Log has a *Sent to the board again* line. Use it after another
  program (a DAW) drove the board.
- **A yellow chip**: a DAW is running on this computer that may also drive
  the board (below). The chip's words stay as they are; hold the pointer
  on it for the message.
- **Profile**: the profiles that fit this device, the one in use ticked.
  Choosing another patches the board again with it and sends its init.
- **Feedback**: *Paired to* its output, **Pair**, or **None**.
- **Lamp Test**: lights each of the board's lamps in turn, then all of
  them, then gives them back to the show. It needs a feedback line; without
  one the menu says *Feedback ▸ Pair first*.
- **Board Log…**: what the board sent and was sent.
- **Page**: a board with pages (the page on is ticked).
- **Stop Needs Shift**: this board's stop guard (each board its own, saved
  with the show); a board whose stop is a chord shows its two keys here
  (*Stop Needs Seq + O*) and has no setting to change.
- **Remove from This Show**: only for an unplugged board; it can be undone.

The menu's last entry is **Control Surfaces…**, the window of every board
this computer has found, its GO, Back, STOP and Grand Master and its hazard keys. A board's [controller setup](#setting-up-a-controller) is
on its **Options** tab there.

#### A board this computer has not seen

Plug in a board this computer has not set up before and a small window asks
**Set up APC40 on this computer?** It lists the layouts that fit the board,
the default selected. **Set Up** sets it up with the one picked; **Not Now**
leaves it and asks again the next time it is plugged in; **Never for This
Board** is remembered on this computer (Control ▸ Control Surfaces…, its row,
still sets it up). **Control Surfaces…** in the same window opens that list. A board this computer has seen sets itself up as
before.

Only a board that is plugged in now is asked about or set up. A board
macOS remembers from before but that is unplugged, a port another program's
test made under a board's name, and the computer's own keyboard, trackpad
and sensors are never offered: if the window names a board that is not
plugged in, the board's **Board Log** (*Port here: …*) says when the
computer listed it.

**A DAW on the same computer.** A board that speaks Mackie Control, HUI or
the FaderPort's own protocol (the P1-M, the X-Touch family, the FaderPort)
is grabbed by a DAW that has it set up as a control surface, even with the
DAW in the background: the DAW sends its own fader and lamp values, so the
board is slow and the motors fight. While such a board is set up, the app
looks every few seconds for Logic Pro, MainStage, Ableton Live, Pro Tools,
Cubase, Nuendo, Studio One, Reaper, Bitwig Studio and Digital Performer
(macOS, Windows, Linux). One running turns the surfaces chip **yellow** with
its name on it (*⚠ P1-M · Logic Pro*); the
tooltip and the Board Log say the rest, for example *P1-M: Logic Pro is
running and may also drive this board. Quit it, or remove the board in
Logic Pro's Control Surfaces Setup.*

An X-Touch, or another board that answers a Mackie Control host, also shows
when the DAW really connects to it: a line above the footer says *X-Touch:
Logic Pro is using this board too, so its lights and faders may be wrong*,
and so do the tooltip and the log. A DAW that was open on the board before
qlcconsole started can't be told from one that only runs, so then the chip
says *may*. An app that is not on the list is said once, without a name.

When the DAW quits, the chip is as before and the board is sent its lights,
names and motor faders again within a few seconds, by itself. A DAW still
open can leave the board wrong after you close its project: quit it, or
remove the board there, then **▾ ▸ the board ▸ Send to Board Again**. With no
such board set up nothing is looked for.

The **Board Log** keeps the last 500 MIDI messages in and out of each
board, newest last: the time to the millisecond, **IN** or **OUT**, the
bytes, and what they are (*Note 93 on, ch 1, velocity 127 (Stop)*, *Pitch
bend, ch 1 = 8192 of 16383 (Fader)*, *SysEx (12 bytes)*). The app's own
steps are in it too, marked **--**: the board recognised and patched, its
profile chosen, each init with the port it went out of (or why it could
not go), the motor fader sent to the Grand Master, a fader move not taken
because the Grand Master waits for it to pick up, a STOP refused because
Shift was not held. **Copy** puts the whole log, with the board's input,
profile and feedback line at the top, on the clipboard for a report.
**Clear** empties the window's view (the file below keeps its history and
gets a *-- cleared --* line). The map's options row has **Lamp Test…** and
**Board Log…** too.

The log is also kept **on disk**, as it happens, so it can be read without
the window: one file for each board each time the app runs,
`<board>-<yyyyMMdd-HHmmss>.log`, a line for each entry with its date and
millisecond, and `<board>-latest.txt` naming the newest. On a Mac the folder
is `~/Library/Logs/qlcconsole/boards/`, on Linux
`~/.local/state/qlcconsole/boards/`, on Windows
`%LOCALAPPDATA%\qlcconsole\Logs\boards\`; the window's **Show in Finder**
(**Open Folder**) opens it. A file is closed at 5 MB, and the newest 20 of a
board are kept. It is written a few times a second, off the MIDI path.
**Control ▸ Control Surfaces… ▸ All Surfaces ▸ Options ▸ Keep board logs on disk** (on by default)
turns it off.

## Setting up a controller

Some controllers need a setting on the device itself before their profile
works: a mode, or lamps that listen on the notes their buttons send. That
is part of setting the controller up, in **Control ▸ Control Surfaces…**, the
board's **Options ▸ Controller Setup…**. No other tool is needed. It says what is
known for each controller patched with a profile the app knows (with none,
*All patched controllers are set up*); **Set Up…**
checks the device (a read only) and offers the fix.

- **PMJ Blackout X1.** As it leaves the factory its lamps are in index order
  (lamp 1 on note 1, MIDI channel 1), not under their buttons, so every lamp
  the app lights is on another key. The check reads the board's lamp table
  and says so plainly: *54 of 54 lamps aren't under their buttons*.
  **Align Lamps** sets each lamp to its own button's note and channel
  (which lamp sits under which button ships with the PMJ Black 1 profile).
  Before anything is written the board's whole setup is backed up to a file,
  and the dialog shows its path. **Undo Align** puts that backup back (what
  the board had just before is backed up too, so the Align can be redone by
  aligning again).
- **Another OpenDeck board** (no pairing shipped): **Identify Lamps…**
  flashes each lamp in turn; press the button under it, or **Skip** when
  nothing flashes. **Finish** puts the board back as it was and keeps the
  pairing on this computer; then **Align Lamps**. While it listens, the
  board's keys do no job (no GO, no Back, no trigger); the emergency stop
  and this computer's STOP still stop. Only Identify lights the board
  meanwhile; when it ends, the show's lamps come back.
- **Akai APC40 mkII.** Its Ableton mode (the pads take the app's lights
  and stop toggling their own) is sent when it is patched, again after a
  replug and after the computer wakes. **Send Again** sends it now. The MIDI
  plugin's **Initialization message** is no longer needed for it.
- **Novation Launchpad Mini MK3.** Its programmer mode is sent the same way.
- **Akai APC64** (on its *APC64 DAW* port). When it is patched, after a
  replug and after a wake the app takes its display and writes *qlc* and
  *console* on it; when the app closes the display is given back. Its pads
  match the profile only in **Session** mode, which no message can set:
  **Check Mode** says *Press SESSION on the APC64, then press any pad*, and
  the pad's MIDI channel tells (channel 7 is Session). That press does no
  job.

Nothing is written to a device's memory unless you press **Align Lamps**,
**Undo Align** or **Identify Lamps…**. In Operate the dialog asks first,
since the board's buttons and lamps pause for a few seconds while it is
written. The backups are in the app's data folder, under *Controller
backups*, in the format of the
[qlcplus-midi-profiler](https://github.com/sandinak/qlcplus-midi-profiler)
tool this is ported from, so either one can restore the other's.

**Rescan**, beside **Set Up…**, looks for a controller just plugged in or
switched on. When it finds none it says so: *No new controller found. The
computer itself doesn't see one: check its power (the APC40 mk2 and many
pads need their own adapter), the cable (charge-only cables carry no data),
and the port.*

## Other surfaces

- **Akai APC40 mkII**, **APC64** and the **MaizeDMX Playback Controller**:
  see their own sections ([APC40 mkII](#the-akai-apc40-mkii),
  [APC64](#the-akai-apc64), [MaizeDMX](#the-maizedmx-playback-controller)).
- **Behringer X-Touch Mini**: no input profile yet. Set the unit to
  *Standard* mode, layer A, encoders *Relative 1*; patch it as an input; the
  encoder bank has an **X-Touch Mini** preset.
- **OSC** (TouchOSC, QLab): the QLab listener is off until you switch it on;
  `/go` and `/alloff` work when it is on. A sender on an OSC port patched
  into the Control Map is heard by anyone who can reach that port.
- **Windows**: a Control Map press, the encoder bank and Virtual Console
  inputs work on Windows. A pad's arm and MIDI timecode in are refused there
  (decided for the pad). Control surfaces on Windows are **not yet checked
  on a real Windows machine**.

## Unplugged, replugged, asleep

A cable pulled or a desk asleep mid-show never leaves anything stuck on,
and never surprises you when it comes back.

- **Whatever was held lets go.** A device that goes away never sends its
  releases, so everything that listens behaves as if each control were let
  go: a Control Map trigger held down (a Momentary) lets go, a Virtual Console
  button **flashing** goes off, a slider's **flash** button goes off, and a
  slider forgets where its fader was. The level stays where it is. When the
  desk is back, a slider that picks up (**Catch values** on, in Playback,
  Level or Speed master mode; see above) waits for its fader before it
  follows, so a fader moved meanwhile, or the state the desk sends when it
  is plugged in, does not jump the level. A slider with Catch values off,
  and every master (Grand Master, Submaster, Group master), follows the
  desk's first value at once, as it always does: set the fader where the
  level is before you plug the desk back in. A flash held with the mouse is
  not touched.
- **The unplug says what stopped working.** The notice and the footer name
  the jobs the device had: *MIDI device 'APC MINI' disconnected — universe 2.
  Not working until it is back: Emergency Stop, Grand Master, GO of Main.*
- **After a sleep**, the notice line says *Slept 40 s, finding devices…*
  while the devices come back; each one back, or still missing, is said as
  usual once it has settled.
- **A repatch says what moves.** In Inputs/Outputs, changing which device a
  universe's input is patched to (or unpatching it) while the show has
  controls on it asks first: *Universe 2's controls move from 'APC MINI' to
  'nanoKONTROL2': Emergency Stop, Grand Master, GO of Main. 'APC MINI' will
  do none of them.* **Cancel** leaves the patch as it was.

## Checking your board

These checks need the board itself. Do them once on the board you will run
the show with, and again after an update that changes how boards work;
note the app's version (**Help ▸ About**). Each step says what you should
see (*Expect*). When a step doesn't do what it says, open the board's
**▾ ▸ Board Log…** from its footer chip, **Copy** the log, and attach it to
a bug report (**Help ▸ Troubleshooting ▸ Report a Bug…**) with the version.

### Any board

**Plugged in, unplugged, patched**

Start with the app open and a show loaded, every board unplugged.

1. Plug in something that is no board (a keyboard, the Launchkey). *Expect:*
   **Connections ▸ Devices ▸ Control surfaces** lists it *…: not set up*; click it,
   **Not a Control Surface**. *Expect:* it is gone from the list.
2. Unplug a board that is set up. *Expect:* its row in **Connections ▸ Devices ▸ Control surfaces** and in **Control ▸ Control Surfaces…** is
   grey and says *not connected*, and its footer chip folds into the grey
   **1 board unplugged: APC40 mkII** chip at once (no ▾). Unplug a second board.
   *Expect:* the same chip, now **2 boards unplugged**; click it: both are
   listed, each with its universe and *set up as* its profile. Plug one back.
   *Expect:* its own chip is back in its old place, not grey, on the same
   universe, and the grey chip says **1 board unplugged: …** for the other.
3. Click a footer chip's **Design mode** chip and then press a board's
   Stop without Shift, one after the other. *Expect:* one message at a time
   in the footer, never two drawn over each other, and never under another
   chip's words.
4. **A board plugged in while Connections ▸ Devices is open.** Open
    **Connections ▸ Devices**, select universe 1, then plug in the PMJ.
    Select the PMJ's universe. *Expect:* **Input** shows *MIDI: OpenDeck |
    PMJ_BLACK_1* and the list has it; **Feedback To** shows the same port.
    Set **Feedback To** to *Network RTP Session 1*. *Expect:* it stays
    there (it does not jump back to the PMJ or to another board's port);
    set it back to the PMJ's port: it stays there too.
5. **A board unpatched keeps no feedback.** In **Connections ▸ Devices**,
    right-click the FaderPort's universe row under its input line ▸
    **Unpatch from This Interface**. *Expect:* the note *PreSonus FP2
    unpatched from universe N, its feedback with it*; under the FaderPort
    there is no *N: … feedback* row left. Patch it on universe 1 (the pane's
    **Input**). *Expect:* one feedback row (*1: …*), never a second one on
    another universe. A feedback row's own right-click ▸ **Unpatch from
    This Interface** takes that feedback off (the universe's DMX output
    stays). Then patch its feedback to universe 1 again (its output line's
    right-click ▸ **Patch a Universe Here (feedback)…**). *Expect:* still
    one FaderPort chip in the footer, never a second.
6. **A board patched by hand.** Patch the iCON P1-M's *Port 1* on a
    universe by hand (the pane's **Input**). *Expect:* its row in Control
    surfaces is not grey and never says *not connected* while it is
    plugged in.
7. **Plugged back while the app runs.** Unplug the APC64 and the P1-M, wait
   five seconds, plug them back. *Expect:* each one's *ready on universe N*
   notice (or, if the show has them, its chip back, not grey), without
   restarting the app. If one still never shows up, open any board's
   **▾ ▸ Board Log…**: at its end, *Ports that came and went* has a
   *Port here:* line for each port the app saw arrive and what it did with
   it (*set up as the Akai APC64 on universe N*, *no board profile matches
   this name*, *its set-up was undone on this computer*, *a network MIDI
   session*…). No *Port here:* line at all means the Mac never told the app
   the board arrived: on a Mac open **Audio MIDI Setup ▸ Window ▸ Show MIDI
   Studio**, see whether the board's icon is greyed and what name is under
   it, and put both in a bug report with that Board Log.

**The feedback line** (any board with lamps or motors)

1. Patch the board's input on a universe, then in Connections remove its
   feedback (the universe's right-click, **Remove Feedback**). *Expect:* the
   lamps go dark and Control surfaces says *no feedback line* with a **Patch
   Feedback** button.
2. Unpatch the input and patch it again. *Expect:* the status beside the
   Connections toolbar says *Feedback goes back to* the board, the lamps
   light and the fader follows the Grand Master, without touching feedback.
3. Remove feedback again and press **Patch Feedback** in Control surfaces
   (or in Controller Setup). *Expect:* the lamps light at once.
4. With two outputs of the board's name (or none that matches), press **Patch
   Feedback** on its page in **Control ▸ Control Surfaces…**. *Expect:* Connections opens
   with the board's input selected and says *Right-click the board's output,
   Patch a Universe Here (feedback)*; nothing is patched by guess.

### The lamp rule, board by board

Every key that would do something now is lit; one that would not is dark
([What a control's light says](#what-a-controls-light-says)). Check it on
each board you use, one or two boards plugged in at a time, each with its
feedback line, the app in **Design** with a show open (one cue list on the
Run tab), no scene running. Give each board a scene key first: **View ▸
Workspace ▸ Classic QLC+**, the **Functions** tab, right-click any scene ▸
**Assign to Control…**, press a key on the board that has no job yet (a
pad, or the key named in the step), then **View ▸ Workspace ▸ qlcconsole**.
That key is called *the scene key* below.

1. **APC mini mk2.** *Expect:* the scene key glows **dim blue**; a pad with
   no job is **dark**; **Scene 1** (GO) is on. Press the scene key.
   *Expect:* it turns **full blue** while the scene runs; press it again:
   dim blue.
2. **APC64.** The same as step 1 on its pads. *Expect:* dim blue, full blue
   while running, dark with no job; **PLAY** (GO) on.
3. **APC40 mkII.** The same on a clip pad. *Expect:* a **dark blue** pad
   (the colour's dim shade), **bright blue** while running, dark with no
   job; **PLAY** (GO) on; after **Shift + STOP ALL CLIPS** (the stop) the
   stop's key **blinks** until the next GO.
4. **Behringer X-Touch** (MC mode). *Expect:* in Cues, **MIDI** blinks (the
   mode in use) and **INPUTS** is **on** (a press switches); a strip you
   gave a group (SEL held + its V-Pot pushed) has **SEL**, **MUTE** and
   **SOLO** on, a strip with none has them dark; **PLAY** (GO) on. Open the **Timeline**
   tab with a show in it and press **INPUTS**. *Expect:* INPUTS blinks, MIDI on; **PLAY**,
   **STOP**, **REW**, **FF**, **CYCLE**, **NUDGE**, **CLICK**, **SCRUB**,
   **MARKER** on; a strip with a track has **SEL**, **MUTE**, **SOLO**,
   **REC** on, one past the last track dark. Press **PLAY**. *Expect:* PLAY
   blinks while the Timeline plays. Switch to **Operate**. *Expect:* **MIDI**
   stays on (in Operate it takes **SHIFT** + **MIDI**, so it can be used);
   hold **SHIFT**: MIDI still on; let go: still on.
5. **iCON P1-M.** *Expect:* in Cues **FLIP** is on (a show open in the
   **Timeline** tab) or dark (none open); press **FLIP**: it blinks, and the
   Timeline keys light as in step 4. **Play** (GO) on; in Operate **FLIP**
   stays on (it takes **LATCH** + **FLIP** there, so it can be used).
6. **PreSonus FaderPort 2.** *Expect:* **PLAY** (GO) on; **STOP** on (the
   stop, with Shift); hold **Shift**: it lights while held. Give **LOOP** a
   scene. *Expect:* on, and blinking while the scene runs.
7. **Akai LPD8.** *Expect:* the scene pad **on**, a pad with no job dark;
   the pad stays on while the scene runs (this board has no dim and no
   blink).
8. **Akai LPD8 mk2.** *Expect:* the scene pad **dim blue**, **bright blue**
   while it runs; **GO** dim green, **Back** dim amber; a pad with no job dark.
9. **MaizeDMX Playback Controller.** *Expect:* the scene key **dim**,
   **bright** while it runs, a key with no job dark. *If a ready key is
   dark instead:* this board's lamps are on / off; **▾ ▸ Board Log…**,
   **Copy** the log and attach it to a bug report.
10. **The page keys** (Design). The MaizeDMX's **X7** (Colour) and **X9**
    (Move), the APC40 mkII's **Pan** (Move) and **Sends** (Beam): *Expect:*
    the key of the page in use is bright (blinks, on a key that cannot dim),
    the other page's key dim (on). The APC mini mk2's **Left** and **Right**
    (page back, page on): *Expect:* on.

### Akai APC40 mkII

**Set up by itself**

Start with the app open and a show loaded, the board unplugged.

1. Plug in the **APC40 mkII**. *Expect:* within a second a notice *Akai
   APC40 mkII ready on universe N* with **Undo**; an **APC40** chip and a
   **▾** in the footer; the pads go dark and light only from the app
   (Ableton mode). Click **▾ ▸ Board Log…**. *Expect:* lines *Recognised
   APC40 mkII as Akai APC40 mkII*, then two **OUT** lines *F0 47 7F 29 60 00
   04 41 09 00 05 F7 … Init (Ableton mode), on patch, to APC40 mkII* and
   *… again, after its port opened*. If the pads are still not in Ableton
   mode: **▾ ▸ Send to Board Again**, then **Copy** the log and attach it to a bug report.
2. Click **Undo** on the notice. *Expect:* the chip goes at once. Unplug and
   replug it. *Expect:* no notice (it is not set up by itself again). In
   **Control ▸ Control Surfaces…** pick it in the list ▸ **Set Up**.
   *Expect:* it is set up on the universe it had (*ready on universe N*,
   the same N), never a new one. Patch it by hand in Connections.
   *Expect:* from then on it is set up by itself again.
3. **APC40 mkII on a stale channel.** Plug in the APC40 mkII. *Expect:* its
   Board Log (**▾ ▸ Board Log…**) has *APC40 mkII listened on MIDI channel 9
   only (a setting from before) … it now hears every channel* the first time
   only. Press a clip pad and move track fader 2. *Expect:* **IN** lines for
   both, and the map shows them move.
4. Patch the **APC40 mkII**'s port with no profile (leave the profile on
   *None*). *Expect:* it is given **Akai APC40 mkII**, the pads go to
   Ableton mode (they light only from the app), an **APC40** chip is in the
   footer. Unplug and replug it: *Expect:* Ableton mode again.
5. Open Control surfaces with the old QLC+ copy of the APC40 mkII profile
   still in your user folder. *Expect:* the Controller setup line names that
   file as older, the knobs on the track channels move their map dials, and
   the file is untouched.

**Board jobs**

Start with a show that has a fixture group and a cue list with two or more
songs as the Run tab's list, in Design, the APC40 mkII plugged in.

1. **Blackout, held in Operate.** Open **Control ▸ Control Surfaces…**, pick the
   **APC40** in the list on the left,
   click **Clip 1-1** (top left pad) on its map ▸ **Blackout (Hold
   1 s in Operate)**. *Expect:* the pad on the map says *Blackout*; on the
   board it is lit. In Design press it once. *Expect:* the stage goes
   black, the pad is bright; press again, it comes back. Switch to Operate
   and tap it. *Expect:* no blackout; the footer says *Blackout not changed:
   let go too soon*. Hold it. *Expect:* the footer says *Blackout: arming*,
   and after about a second the stage goes black. Hold it again to bring
   the stage back.
2. **Flash a group.** Click **Clip 1-2** ▸ **Flash a Group ▸** your group.
   Hold the pad. *Expect:* that group at full while held, the pad bright;
   let go, the stage as it was.
3. **Next song.** Click **Clip 1-3** ▸ **Next Song**. Press it. *Expect:*
   nothing plays; the Run tab's standby (and the footer's *Next:*) is the
   next song's first cue. Press **PLAY** (GO). *Expect:* that cue plays.
   On the last song the pad is dark.
4. **A group's level** (optional). Switch to Operate. Click **Fader 2** ▸
   **A Group's Level ▸** your group and move the fader. *Expect:* that
   group's lights follow it, nothing else.

**Triggers, the stop and the pads' light**

1. Patch on MIDI channel **Omni** with the **Akai-APC40-mkII** profile and
   the feedback line, and the Initialization message **APC40 Mk2 Ableton
   mode**. *Expect:* the pads light when idle, and all eight track faders
   are heard.
2. Learn a clip pad on a **hit** whose place is idle. Press it in Operate.
   *Expect:* nothing starts and the footer says *Its place is not live.*
   Start the list that is its place and press again: *Expect:* it fires.
3. In Design press a pad learned on a cue in a list that is not the Run
   tab's. *Expect:* *Not fired…armed.* Select that list in the Show Tree and
   press again: *Expect:* it fires.
4. **The stop takes two keys.** Start a scene. Press **STOP ALL CLIPS**
   alone in Operate, no cue list running. *Expect:* nothing stops; the footer says *APC40: Shift + Stop All
   Clips stops.* (A running cue list is released instead: board Q397.) Hold **Shift** and press **STOP ALL CLIPS**. *Expect:* ALL
   OFF. Press **PLAY** alone. *Expect:* the stop stays; the footer says
   *APC40: stopped. Shift + Play releases the stop.* Hold **Shift** and press
   **PLAY**. *Expect:* released, GO.
5. Learn **Emergency Stop…** on a pad (press, release, press) and press it
   alone while a scene runs. *Expect:* nothing stops; the footer names
   Shift. Hold **Shift** and press the pad, in Design and in Operate.
   *Expect:* ALL OFF each time. Try the track fader: *Expect:* refused.
6. Unplug and replug with a pad held. *Expect:* the lights come back and the
   next press fires.
7. **Does this pad dim?** With *Dim a control that is ready* on (the
   default), look at a pad learned on a scene that is not running.
   *Expect:* it glows faintly blue (the dim shade of the colour), and full
   blue while the scene runs. *If instead it is dark, or a surprising colour:*
   **▾ ▸ Board Log…**, **Copy** the log and attach it to a bug report (the
   lamp's velocity is its colour, its MIDI channel its brightness).

**A pad bank per song, a GO never shadowed, Shift kept (ctlmap-3)**

Start with a show whose production's **Numbering** is **Show.Part.Iteration**
and whose cue list (the Run tab's) has cues **1.0.1**, **2.0.1**, **2.0.2**
and **3.0.1**, two hits in its Hits section (*Stab* and *Wash*), in Design,
the APC40 mkII plugged in.

1. **A pad in one song.** In the Show Tree drag the hit *Stab* onto the
   header row **2**. *Expect:* it shows under **2** in a **Hits** row, and
   its page says *While the song is on stage: in song 2*.
   Right-click it ▸ **Assign to Control…** and press **Clip 1-1** (top left
   pad). *Expect:* **Works** reads *In song 2* and offers *In cue 2.0.1 …*,
   *In cue 2.0.2 …* and nothing wider. Press **OK**.
2. **It follows the songs.** Switch to Operate. Press **PLAY** (GO) once:
   cue 1.0.1 plays. *Expect:* **Clip 1-1** is dark; press it: nothing
   fires and the footer says *Its place is not live.* Press **PLAY**:
   2.0.1 plays. *Expect:* **Clip 1-1** lights; press it: *Stab* fires (press
   again to let it go). Press **PLAY** twice (3.0.1). *Expect:* the pad is
   dark again.
3. **Controls here.** Switch to Design, select the header row **2**.
   *Expect:* its page has a **Controls here** line naming the pad (**Clip
   1-1**) and *Hit: Stab*. Select cue **1.0.1**: *Expect:* no such line.
   Click it. *Expect:* **Control ▸ Control Surfaces… ▸ All Surfaces ▸ Control Map** opens with
   that row selected.
4. **A GO is never shadowed.** In the Show Tree right-click the cue list
   ▸ **Assign to Control…** and press **Clip 2-1**; leave **Works** at
   *Everywhere*, **OK**. Right-click cue **2.0.1** ▸ **Assign to
   Control…** and press **Clip 2-1** again. *Expect:* refused, the box says
   *… is GO of … everywhere. A control that GOes can't also do something
   else in one cue, song or list*; there is no **Move It Here** and no
   **Step Through Them**, and **OK** is greyed. **Cancel**.
5. **Shift is the board's.** Right-click the hit *Wash* ▸ **Assign to
   Control…** and press the board's **Shift** (bottom right, beside
   **Bank**). *Expect:* refused: *That is the APC40 mkII's Shift: … Pick
   another key.*, no **Move It Here**. Press **Clip 1-2** instead.
   *Expect:* taken. **OK**. Hold **Shift** and press **STOP ALL CLIPS** in
   Operate while *Wash* is on. *Expect:* ALL OFF, and *Wash* never fired on
   the Shift press.

### Akai APC64

1. Plug in the **APC64**. *Expect:* *Akai APC64 ready on universe N*; its
   display says *qlc console*; any board's Board Log ends with *Port here:
   APC64 DAW (APC64)* and *APC64 DAW (APC64): set up as the Akai APC64 on
   universe N*; in **Connections ▸ Devices ▸ Control surfaces** one
   row *APC64 DAW (APC64)* with *Notes*, *MIDI* and *Custom* folded under
   it as *part of Akai APC64 (not used by qlcconsole)*, and no *not set
   up* line for them.
2. Patch the **APC64**'s *DAW* port with no profile, in Session mode.
   *Expect:* **Akai APC64**; its display says *qlc console*; **PLAY** is GO,
   **RECORD** Back, **Shift + STOP ALL CLIPS** STOP, touch strip 8 the Grand Master
   (a touch counts only within a tenth of its lit dot: a touch anywhere
   else changes nothing, and the footer says *GM waiting: bring the fader to N %*).
3. With the PMJ or FaderPort holding the roles and an APC64 plugged in too,
   nothing moves. Unplug the FaderPort and patch (or replug) the APC64.
   *Expect:* a notice *GO, Back, STOP and Grand Master moved to APC64 from
   PreSonus FP2* with **Undo**; PLAY is GO at once; **Undo** puts the roles
   back on the FaderPort's controls.

### Spotter status on a board: APC mini mk2

Needs a show with spotters: in **Settings ▸ Hazards ▸ Edit…** add **SL
pyro** and **LSO**, give a CO2 jet (a Burst hazard fired by a cue) to **SL
pyro** and a hazer (a Running hazard) to **LSO**, tick **Spotters use their
phones** and press **Apply** (it needs a show PIN). Pair **SL pyro**'s phone
and **LSO**'s phone with their QRs.

1. Plug in the **APC mini mk2** (its *Control* port). Open **Control ▸ Control Surfaces…**, pick
   it in the list and press **Put the Spotters on This Board** under its map.
   *Expect:* a tip *Put 2 spotters on this board: …* naming the pads; the
   map shows *Spotter status: SL pyro* and *Spotter status: LSO* on the
   first two pads of the top row, SL pyro on the left; on the board both pads are **dark** (NO PHONE). Press
   **Undo** under the map: both go. Press **Put the Spotters on This
   Board** again.
2. Open **SL pyro**'s spotter page on their phone (it pairs from the QR).
   *Expect:* within two seconds **SL pyro**'s pad is **green and steady**
   (SAFE); the **LSO**'s pad goes green too once their phone is open.
3. Press **SL pyro**'s pad on the board. *Expect:* the footer says *SL pyro:
   SAFE*; the hazard chip in the footer says SAFE and the phone's
   HOLD button is unchanged.
4. Go to Operate (the footer's mode switch) and press **GO** until the call
   for the CO2 jet's cue is out (the footer says *Call CO2 jet: STANDBY*).
   *Expect:* **SL pyro**'s pad **pulses amber** (STANDBY).
5. Turn **SL pyro**'s phone Wi-Fi off. *Expect:* within two seconds the pad
   **flashes red, fast** (NO PHONE with a call out). Turn Wi-Fi on and reload
   the page. *Expect:* the amber pulse again.
6. Press and hold **HOLD** on the phone. *Expect:* **yellow, steady** (READY).
   Press **GO** on the console. *Expect:* **red, steady** (ACTIVE) while you
   hold. Lift your finger. *Expect:* **dim white** (CUT).
7. Press **Back** until the call is out again, press and hold **HOLD** on the
   phone **before** pressing **GO** to the call. *Expect:* **red and white
   alternating** (REFUSED). Lift, press again. *Expect:* **yellow** (READY).
   Lift your finger.
8. Press **ARM** on the **LSO**'s phone. *Expect:* the **LSO**'s pad **blinks
   yellow, slowly** (ARMED). Tap **ARM** again on the phone. *Expect:* back to
   green steady.
9. Go back to Design (the footer's mode switch). *Expect:* the pads keep
   showing their states.
10. If a pad does not pulse or blink where it should: **Controller Setup… ▸ Board Log…**, **Copy** the log and attach it to a bug report; the colours are still the state.

### Spotter status on a board: APC40 mkII

Needs a show with spotters: in **Settings ▸ Hazards ▸ Edit…** add **SL
pyro** and **LSO**, give a CO2 jet (a Burst hazard fired by a cue) to **SL
pyro** and a hazer (a Running hazard) to **LSO**, tick **Spotters use their
phones** and press **Apply** (it needs a show PIN). Pair **SL pyro**'s phone
and **LSO**'s phone with their QRs.

1. Plug in the **APC40 mkII** (Ableton mode, as the app sets it). Open **Control ▸ Control Surfaces…**, pick
   it in the list and press **Put the Spotters on This Board** under its map.
   *Expect:* a tip *Put 2 spotters on this board: …* naming the pads; the
   map shows *Spotter status: SL pyro* and *Spotter status: LSO* on the
   first two pads of the top row of clips, SL pyro on the left; on the board both pads are **dark** (NO PHONE). Press
   **Undo** under the map: both go. Press **Put the Spotters on This
   Board** again.
2. Open **SL pyro**'s spotter page on their phone (it pairs from the QR).
   *Expect:* within two seconds **SL pyro**'s pad is **green and steady**
   (SAFE); the **LSO**'s pad goes green too once their phone is open.
3. Press **SL pyro**'s pad on the board. *Expect:* the footer says *SL pyro:
   SAFE*; the hazard chip in the footer says SAFE and the phone's
   HOLD button is unchanged.
4. Go to Operate (the footer's mode switch) and press **GO** until the call
   for the CO2 jet's cue is out (the footer says *Call CO2 jet: STANDBY*).
   *Expect:* **SL pyro**'s pad **pulses amber** (STANDBY).
5. Turn **SL pyro**'s phone Wi-Fi off. *Expect:* within two seconds the pad
   **flashes red, fast** (NO PHONE with a call out). Turn Wi-Fi on and reload
   the page. *Expect:* the amber pulse again.
6. Press and hold **HOLD** on the phone. *Expect:* **yellow, steady** (READY).
   Press **GO** on the console. *Expect:* **red, steady** (ACTIVE) while you
   hold. Lift your finger. *Expect:* **dim white** (CUT).
7. Press **Back** until the call is out again, press and hold **HOLD** on the
   phone **before** pressing **GO** to the call. *Expect:* **red and white
   alternating** (REFUSED). Lift, press again. *Expect:* **yellow** (READY).
   Lift your finger.
8. Press **ARM** on the **LSO**'s phone. *Expect:* the **LSO**'s pad **blinks
   yellow, slowly** (ARMED). Tap **ARM** again on the phone. *Expect:* back to
   green steady.
9. Go back to Design (the footer's mode switch). *Expect:* the pads keep
   showing their states.
10. This board's pulse and blink channels are the least checked of the two: if a pad shows the colour but does not pulse or blink (STANDBY, NO PHONE with a call out, ARMED), **▾ ▸ Board Log…**, **Copy** the log and attach it to a bug report. Steady colours with no pulse are still readable: the footer says the word when you press the pad.

### Spotter status on a board: iCON P1-M

Needs the P1-M alone (no other board), on USB, in iCON iMap's **Logic** mode
on **DAW 1** (the console writes that layout to it with the labels), and a phone for each spotter. Needs a show with spotters: in
**Settings ▸ Hazards ▸ Edit…** add **SL pyro** and **LSO**, give a CO2
jet (a Burst hazard fired by a cue) to **SL pyro** and a hazer (a Running
hazard) to **LSO**, tick **Spotters use their phones** and press **Apply**
(it needs a show PIN). Pair **SL pyro**'s phone and **LSO**'s phone with
their QRs.

1. Plug in the **P1-M**. Open **Control ▸ Control Surfaces…**, pick **iCON
   P1-M** in the list and press **Put the Spotters on This Board** under its
   map. *Expect:* a tip *Put 2 spotters on this board: Green 1, Green 2*;
   the map shows *Spotter status: SL pyro* on the top-left screen panel and
   *Spotter status: LSO* on the one right of it.
2. Press the **green** layer key on the P1-M (left of the touchscreen,
   second from the top). *Expect:* within a second the screen's top-left
   panel says **SL pyro** over **NO PHONE**, the next one **LSO** over **NO
   PHONE**, the bottom-left panel **READY** over **0 of 2**, and the other
   twelve panels are blank; both spotters' panels are **dark**.
3. Press the **orange** layer key. *Expect:* the panels say **F1** to **F8**
   as before; press **F1** (Sub GO in a show with sub-cues). *Expect:* it
   does what it did before this build. Press the **green** key again.
4. Open **SL pyro**'s spotter page on their phone (it pairs from the QR).
   *Expect:* within two seconds **SL pyro**'s panel says **SAFE** and stays
   dark.
5. Press **SL pyro**'s panel on the screen. *Expect:* the footer says *SL
   pyro: SAFE*; the hazard chip in the footer says SAFE and the
   phone's HOLD button is unchanged.
6. Go to Operate (the footer's mode switch) and press **GO** until the call
   for the CO2 jet's cue is out (the footer says *Call CO2 jet: STANDBY*).
   *Expect:* **SL pyro**'s panel says **STANDBY** and its light **flashes**.
7. Press and hold **HOLD** on **SL pyro**'s phone. *Expect:* **READY**, the
   light **on**, and the bottom-left panel **1 of 2**. Press **GO** on the
   console. *Expect:* **ACTIVE**, light on, while you hold. Lift your finger.
   *Expect:* **CUT**, light off.
8. Press **ARM** on the **LSO**'s phone. *Expect:* the **LSO**'s panel says
   **ARMED**, light on. Tap **ARM** again on the phone. *Expect:* **SAFE**.
9. In **Settings ▸ Hazards ▸ Edit…** rename **SL pyro** to **SL CO2** and
   press **Apply**. *Expect:* within a second the panel says **SL CO2**.
10. Switch the P1-M off and on again (its power switch, or unplug its USB
    cable for five seconds and plug it back), then press its **green** key.
    *Expect:* within two seconds the panels say the spotters' names and
    states again (the board forgets them at power-off; the console writes
    them again).
11. Watch the screen while a label changes (step 9 again, back to **SL
    pyro**). *Note for the bug report:* whether the whole screen flickers or
    jumps to another page, and whether any panel's colour changes with its
    words (the style byte's colour is not known yet).
12. Make the labels change fast: on **SL pyro**'s phone press and lift
    **HOLD** quickly, again and again, for ten seconds, and meanwhile hold
    **STOP + RECORD** on the P1-M and move faders 1 and 2. *Expect:* the stop
    happens at once (the footer says *P1-M: stopped. PLAY releases the
    stop.*), the faders move their groups with no lag, and the panel ends on
    the state the phone is in. Press **PLAY** to release the stop.
13. Press and lift **HOLD** again and, within a second, quit qlcconsole
    (**⌘Q**). Then press keys and panels on the P1-M. *Expect:* the board
    answers its keys as normal (no frozen screen); restart qlcconsole and
    open the show: the panels say the names and states again within two
    seconds.
14. Under the map press **Undo** once (both spotter jobs go). *Expect:*
    the green page's panels say iMap's own labels again (*MIDI Tracks*,
    *Inputs*, …). If a label never appears: **▾ ▸ Board Log…**, look for a
    *Screen labels:* line, **Copy** the log and attach it to a bug report.

### Akai APC mini mk2

1. Plug in the **APC mini mk2**. *Expect:* *Akai APC Mini mk2 ready* on its
   *Control* port; its *Notes* port folded under it. Open **Control ▸ Control Surfaces…**, pick it in the list (its map is on the right) and move
   fader 1. *Expect:* the fader keeps its name, and its value (*50 %*) is a
   small number under it.
2. Patch the **APC mini mk2** (its *Control* port) with no profile. *Expect:*
   **Akai APC Mini mk2**, a map of 64 pads, the scene keys, the faders and a
   chip; **Clip Stop** is GO, **Solo** Back, **Shift + Stop All Clips**
   (Scene 8) STOP, **Slider 9** the Grand Master; **Left** and **Right** are lit (pages) (when no other board holds them).
3. Patch an **APC mini** (mk1 or mk2), put a VC **Grand Master** slider on
   **Slider 9**, GM at full. Pull Slider 9 to the bottom. *Expect:* the GM
   goes down with it at once, from the first move. Push it back up from the
   bottom while the GM sits at 30 % (set on screen). *Expect:* nothing until
   the fader meets 30 %.
4. On the APC mini check the keys its profile names: **Clip Stop** (GO),
   **Solo** (Back), **Stop All Clips** (stop) are the scene column's top,
   second and bottom keys. *Expect:* the names match the board.
5. Open a show with a trigger learned on the PMJ, with an APC patched.
   *Expect:* no pad blinks at row 8, column 2 (or anywhere else the APC
   has no control for the trigger).
6. **Record into Cue.** Open **Control ▸ Control Surfaces…** and
   point at **Scene 4** and **Scene 5**. *Expect:* *Record into Cue · this
   computer* and *Update Cue · this computer*. In Design press **Scene 4**
   with nothing turned. *Expect:* the footer says *Record into Cue: nothing
   to keep…*. Press **Scene 5** alone. *Expect:* the footer says it takes two
   controls. (The turns come from an encoder bank on another board: the
   mk2's own faders page Colour and Move in Build.)

### MaizeDMX Playback Controller

1. Plug in the **MaizeDMX**. *Expect:* a notice *USB2.0-MIDI Port 1: is
   this a MaizeDMX Playback Controller?* with **Use It**. Click it.
   *Expect:* set up with its feedback line; **X7** lit (Colour page). **▾
   ▸ Lamp Test**. *Expect:* each LED and key lamp lights in turn, then all,
   then the show's lamps come back; the Board Log has an **OUT** line per
   lamp. Unplug and replug: *Expect:* set up by itself, no question.
2. Patch the **MaizeDMX** with its profile and feedback line. *Expect:* the
   LEDs above the faders look like lamps, not knobs; **X7** is lit (Colour),
   press **X9**: it lights, X7 goes dark, faders 1-8 are pan to frost (the
   map says so); press **X7** to go back.
3. **MaizeDMX GO and BACK.** Set the MaizeDMX up (**Use It**) with no other
   board holding GO and Back. Press the key printed **GO**. *Expect:* GO
   (or the footer's *GO: …* if there is no list). Press **BACK**. *Expect:*
   Back. Move each fader slowly over its whole travel with **▾ ▸ Board
   Log…** open and **Copy** the log for a bug report if a fader still acts
   only some of the time.
4. **The stop takes two keys.** In Design, with **X7** lit (Colour), start
   a scene. Press **X10** alone. *Expect:* nothing stops (a running cue
   list is released: board Q397); in Operate the footer says
   *MaizeDMX: X10 + X9 stops.* Press **X9** alone. *Expect:* nothing stops;
   **X9** lights (Move). Press **X7** to go back to Colour.
5. Hold **X10** and press **X9**. *Expect:* ALL OFF; **X7** stays lit (still
   Colour). Press **GO** once. *Expect:* released, GO.
6. Hold **X9** and press **X10**. *Expect:* ALL OFF, and the page stays
   Colour (**X9** does not light). Press **GO** once. *Expect:* released.

### PreSonus FaderPort 2

**Its jobs, the stop and the motor fader**

1. Put the FaderPort 2 in native mode (MIDI channel 1) and patch it with the
   profile PreSonus FaderPort 2 and its feedback line. *Expect:* a map of
   the board under Control surfaces, a **FaderPort** chip in the footer,
   *GO is PLAY · Back is REW · STOP is STOP · GM is Fader*.
2. Move the Grand Master on screen. *Expect:* the fader's motor follows it
   to the new place and the Grand Master does not jump.
3. Set the Grand Master to 50%, then pull the fader to the bottom and push
   it up past 50%. *Expect:* a pull down is taken at once; a raise takes
   over where the fader meets the master.
4. Touch the fader without moving it, then let go. *Expect:* the **Fader
   touch** key lights on the map while touched; nothing in the show changes.
5. Start a cue list and look at the board. *Expect:* **Play** is lit, **Stop**
   and **Record** as the show says; **Stop** is lit while ALL OFF holds.
6. Press **Play**, then **Rewind**. *Expect:* GO fires the Run tab's list,
   Back steps back.
7. In Operate with no cue list running, press **Stop** alone. *Expect:*
   nothing stops; the footer says *FaderPort: Shift+Stop stops.* and the
   Stop lamp stays dim. In Design it does nothing and says nothing. GO a
   cue list and press **Stop** alone (board Q397). *Expect:* the list fades
   out over its fade out (not a cut), the footer says *FaderPort: cue list
   released. Shift + STOP stops everything.*, there is no ALL OFF and the
   Stop lamp stays dim; the next GO plays as usual.
8. Hold **Shift** and press **Stop**. *Expect:* ALL OFF (the footer says
   *held: emergency stop*); the Stop lamp is lit.
9. Press **Play** alone. *Expect:* the show does not restart; the footer says
   *FaderPort: stopped. Shift+Play releases the stop.* Then hold **Shift**
   and press **Play**. *Expect:* the stop is released and the list GOes.
10. Turn the knob a click each way. *Expect:* its dial on the map turns the
   way the knob does.
11. Put a finger on the fader and move it from 100% down to about 30%, then
   let go. *Expect:* the Grand Master follows your hand to 30% and the
   footer's GM stays at 30%; the fader stays at 30% (it does not drive back
   to 0 or to where it was).
12. Look for a Design or Operate chip in the footer. *Expect:* there is
   none (the Design / Operate switch says the mode); nothing in the footer
   takes the show live when clicked.
13. Click the **FaderPort** chip in the footer, at 1024 x 640 too. *Expect:*
   the chip has a small controller glyph; the map of that board alone
   opens with **Stop needs Shift** (ticked,
   greyed: it is set in Connections) and **Releasing a stop needs Shift**
   (ticked) in its header; **STOP** reads *Shift+STOP*, **Shift** is drawn
   as the board's own key. In **Connections ▸ Devices** select the
   FaderPort's universe and untick **Stop needs Shift**. *Expect:* the
   map's box follows; **Stop** alone now stops; another board's (an APC's)
   is still ticked on its own universe. Switch to **Operate**. *Expect:* the
   footer says *FaderPort: STOP is one key. Connections ▸ Devices ▸
   FaderPort ▸ Stop needs Shift* and the FaderPort chip blinks red for
   about ten seconds; Operate is on. Tick it again before the next step.
14. **Load the show again** (or unplug the FaderPort and plug it back),
   wait two seconds, then touch the fader and push it up from where the
   motor put it, without first bringing it down through the master.
   *Expect:* the Grand Master follows at once, and stops exactly where the
   fader stops, with no second move.
15. Hold **Shift** alone. *Expect:* its lamp lights while held and goes
   dark when let go.
16. **FaderPort Shift+Stop.** With the FaderPort holding the desk, hold
   **Shift** and press **Stop**. *Expect:* ALL OFF. If not, copy its Board
   Log at once for a bug report (it has the **IN** lines and why the STOP
   did nothing), with the universe(s) **Connections** shows the FaderPort
   on.
17. **Shift held on the map** (bench 9). Open the FaderPort's map, hold
   **Shift** for two seconds. *Expect:* its key on the map stays lit the
   whole time you hold it and goes dark when you let go; the Board Log
   says *Shift held (FaderPort)* and *Shift let go (FaderPort)*.
18. **Shift+Stop with STOP on another board** (bench 9). Plug in another
   board that takes this computer's STOP (the MaizeDMX), so the footer
   says STOP is on it. With nothing running, on the FaderPort press
   **Stop** alone. *Expect:* nothing stops; the footer says this
   computer's STOP is on the other board. (With a cue list running it is
   released.) Hold **Shift** and press **Stop**. *Expect:* ALL OFF; the Board
   Log says *STOP with Shift held: stop (this computer's STOP is on …)*.
19. **The motor after a plug** (bench 9). Set the Grand Master to about
   50 %, unplug the FaderPort, push its fader to the top, plug it back
   and keep your hands off it for two seconds. *Expect:* the fader goes
   to 50 % (if the board runs its fader to the top as it powers up, it
   comes back down to 50 % about a second later); the Board Log has
   *Motor fader sent to the Grand Master, 50 %* and *Motor sent again,
   the board settled*. Then push it up: the Grand Master follows at once.

**What it sends**

1. Plug in the FaderPort 2. *Expect:* *PreSonus FaderPort 2 ready on
   universe N*, a **FaderPort** chip.
2. **▾ ▸ Board Log…**, then **Clear**.
3. Touch the fader, move it from the bottom to about the middle, let go,
   and wait two seconds. *Expect:* **IN** *Note 104 on … (Fader touch)*, a
   run of **IN** *Pitch bend … (Fader)* lines, *Note 104 off*, then one
   **--** *Motor fader sent to the Grand Master* and an **OUT** *Pitch
   bend* at the place you left it. The fader stays there. If it drives
   back, the log says why (a *not taken … pick-up* line, or the **OUT**
   value).
4. Hold **Shift**, press **Stop**, let go of both. *Expect:* **IN** *Note
   70 on (Shift)*, *Note 93 on (Stop)* and **--** *Shift held (FaderPort)* then *STOP with Shift held: stop*;
   the show stops. In Operate, nothing running, press **Stop** alone.
   *Expect:* **--** *STOP alone: nothing running to release (Shift is not
   held)* and the footer says *FaderPort: Shift+Stop stops.* With a list
   running: **--** *STOP alone: 1 cue list(s) released (not the emergency
   stop)*.
5. Turn the knob a few clicks each way.
6. **Copy** the log: it is what a bug report about the FaderPort needs.

### Akai LPD8 mk2

1. Plug in the LPD8 mk2 with nothing else patched on it. *Expect:* *Akai
   LPD8 mk2 ready on universe N* and an **LPD8 mk2** chip in the footer;
   all eight pads go dark (the app has painted them), then **Pad 4** dim
   green, **Pad 3** dim amber, **Pad 8** dim red.
2. On the board press **PROGRAM** + **Pad 1** (Program 1) and **NOTE**.
   Click the chip's **▾ ▸ Board Log…**, then **Clear**.
3. Press each pad once, 1 to 8, then turn each knob a little, K1 to K8.
   *Expect:* **IN** *Note 36 on, ch 10 … (Pad 1)* up to *Note 43 … (Pad
   8)*, then *Control change 70, ch 1 … (Knob K1)* up to *77 … (Knob K8)*.
   Any other number: **Copy** the log for a bug report (the profile is one
   line off).
4. With a cue list on the Run tab, press **Pad 4**. *Expect:* GO; the pad
   bright green while the cue runs. Press **Pad 3**. *Expect:* Back.
5. In Operate, nothing running, press **Pad 8** alone. *Expect:* nothing
   stops; the footer says *LPD8 mk2: Pad 1 + Pad 8 stops.* (A running cue
   list is released: board Q397.) Hold **Pad 1**, press **Pad 8**. *Expect:* the
   show stops (ALL OFF), **Pad 8** bright red. Press **Pad 4** alone.
   *Expect:* the stop stays and the footer says *LPD8 mk2: stopped. Pad 1 +
   Pad 4 releases the stop.* Hold **Pad 1** and press **Pad 4**. *Expect:* released, GO.
6. Turn **K1** fully up, then to the middle. *Expect:* the Grand Master
   follows once the knob has passed it (the footer says *GM waiting* until
   then); fully down puts it at or near 0 %.
7. **▾ ▸ Lamp Test**. *Expect:* each pad lights in turn, all eight, then
   the show's colours come back.
8. Press **CC** on the board, then **NOTE**. *Expect:* the pads show the
   program's own colours (the app cannot see the button). **▾ ▸ Send to
   Board Again**. *Expect:* the app's colours are back.
9. Save the show, close it and open it again with the board plugged in.
   *Expect:* the same universe, no second *ready* notice, Pad 4 still GO.

### iCON P1-M

Start with a show that has **ten** fixture groups, each with a fixture
(Fixture Manager ▸ groups), a cue list of two or more cues as the Run
tab's list, and a Timeline show with three or more tracks; in Design.
Unplug the board first if it is plugged in.

1. **Its mode.** Open iCON's **iMap** with the board plugged in, give
   **DAW select** key **1** a DAW preset such as **Cubase** (iMap has no
   *Mackie Control* preset) and send it to the board;
   close iMap (it uses the board's ports). Press **DAW 1** on the board.
   Unplug it.
2. **Set up by itself.** Plug in the P1-M. *Expect:* the notice *iCON P1-M
   ready on universe N* with **Undo**, and a chip *P1-M: Cues · no group masters* in the
   footer. Open **Connections ▸ Devices ▸ Control surfaces**. *Expect:* one **iCON
   P1-M Port 1** row with its universe and feedback **iCON P1-M Port 1**;
   **Port 2**, **Port 3** and **Port 4** listed under it as part of it, not
   set up.
3. **iCON P1-M beside the FaderPort.** With the FaderPort plugged in, plug in
   the P1-M. *Expect:* its Board Log says *Not given here: GO, Back, STOP,
   Grand Master (this computer's, on PreSonus FP2)* and, in a show with no
   fixture group, *Faders and their keys left free: the show has no fixture
   group yet*; a line about the **Master** key and the board's Shift (**LATCH**). Press **PLAY** on the P1-M. *Expect:* the footer says
   *P1-M: this computer's GO is on PreSonus FP2.* Make a fixture group
   (Fixture Manager). *Expect:* fader 1's map label is that group's level,
   and the Board Log says *A new group: faders given …*.
4. **What it sends.** Click the chip's **▾ ▸ Board Log…**, then **Clear**.
   Touch fader 1 without moving it, then let go; move it a little; turn
   **V-Pot 1** right, then left; press **PLAY**, **STOP**, **REW**,
   **LATCH**, **FLIP**, **BANK ▶**, **F1**. *Expect, in that order:* **IN**
   *Note 104 on, ch 1 (Fader 1 touch)* and its off; *Pitch bend, ch 1
   (Fader 1)*; *Control change 16, ch 1 (Encoder 1)*, 1-15 right and 65-79
   left; *Note 94 (Play)*, *Note 93 (Stop)*, *Note 91 (Rewind)*, *Note 78
   (Latch)*, *Note 50 (Flip)*, *Note 47 (Bank right)*, *Note 54 (F1)*. Any
   other number, or nothing at all: the board is not in a Mackie Control
   layer (step 1); **Copy** the log and attach it to a bug report. (Pressing **BANK ▶** here
   pages the strips: press **◀ BANK** once to come back.)
5. **The faders are the groups you give them.** *Expect:* the chip says
   *P1-M: Cues · no group masters*; with a D2 or D4 attached, *--* on every
   scribble strip; faders 1-8 rest at the bottom. Hold **SEL 1**, turn
   **V-Pot 1** right one click at a time. *Expect:* the scribble strip over
   strip 1 shows your groups one by one, *push* under it. Stop on your first
   group and push **V-Pot 1**, then let go of **SEL 1**. Do the same on
   strips 2 to 8 with your next groups. *Expect:* the chip says *P1-M:
   Cues*. In Fixture Manager (or the group master strip), pull the first
   group's master to about half. *Expect:* fader 1 drives to about half by
   itself.
6. **The hand wins.** Put your hand on fader 1 and move it up slowly.
   *Expect:* the motor does not push back; the group's level follows once
   the fader has passed where it was (the footer says where to bring it
   until then). Let go. *Expect:* the fader stays where you left it.
7. **The master, only while Master is lit.** Press the board's **Master**
   key so it lights. Move the footer's Grand Master to about 30 %. *Expect:*
   fader 8 drives to about 30 %. Move it to full by hand. *Expect:* the Grand
   Master follows (the footer) and strip 8's group level does not; let go and it
   stays. Press **Master** again so it goes dark and move fader 8. *Expect:*
   strip 8's group level follows (the group master in Fixture Manager) and
   the Grand Master does not move. The Board Log shows the lines for each, and which message the **Master**
   key itself sends.
8. **SEL, SOLO and MUTE.** Press **SEL 2**. *Expect:* group 2's fixtures are
   selected in Build and SEL 2 is lit; press it again: let go, dark. Hold
   **SOLO 1**. *Expect:* group 1 at full while held, back when let go.
   Press **MUTE 1**. *Expect:* group 1 goes black, MUTE 1 blinks; press it
   again: back.
9. **No banks in Cues.** Press **BANK ▶**. *Expect:* nothing moves; the
   footer says *in Cues each fader is the group master you gave it (no
   banks)*. Press **CHANNEL ▶**. *Expect:* the same.
10. **GO and Back.** Press **PLAY**. *Expect:* GO on the Run tab's list.
   Press **REW**. *Expect:* Back.
11. **The stop takes two keys.** In Operate, nothing running, press
    **STOP** alone. *Expect:* nothing stops; the footer says *P1-M: STOP +
    RECORD stops.* (A running cue list is released, outside the Timeline
    mode: board Q397.) Press **STOP** and
    **RECORD** together (either first), on any touchscreen layer. *Expect:*
    ALL OFF and the footer *P1-M: stopped. PLAY releases the stop.* **LATCH +
    STOP** does not stop. Press **PLAY** alone. *Expect:* released, GO.
12. **F keys.** Press **F1**. *Expect:* Sub GO (or the footer says there is
    no sub-cue). Switch to Operate. Tap **F6**. *Expect:* no blackout; the
    footer says to hold it. Hold **F6** for a second. *Expect:* the stage
    goes black; hold it again for a second: back. Switch back to Design.
    Press **LATCH + BANK ▶**. *Expect:* the footer *P1-M: V-Pots: Colour*;
    the faders stay on their groups.
13. **The encoders.** In Build select a fixture with a dimmer and turn
    **V-Pot 1**. *Expect:* its intensity changes; the line under the
    Workbench's title says *Intensity*.
13a. **Record into a cue.** In Design, on the **Show Tree**, click a layer
    row under a cue (a layer on a group with dimmers). *Expect:* the layer's
    page has the line *Encoders — Intensity · cue … · layer …*. Turn
    **V-Pot 1** two clicks clockwise. *Expect:* the layer's lights get
    brighter on stage, the line adds *1 change not kept: Record into Cue
    keeps them*, **LOOP** lights. Press **LOOP**. *Expect:* the footer says
    *Recorded 1 change into cue …*, the layer's Dimmer row shows the new
    level, **LOOP** goes dark; **Edit ▸ Undo** puts it back.
13b. **Update needs LATCH.** Turn **V-Pot 1** a click, press **FF** alone.
    *Expect:* nothing kept; the cue plays again (Replay). Hold **LATCH** and press **FF**. *Expect:* the
    footer says *Updated cue …*.
13c. **Not in Operate.** Turn **V-Pot 1** a click, then switch to Operate.
    *Expect:* the stage goes back to the cue and the line (back in Design)
    says nothing waits. In Operate press **LOOP**. *Expect:* nothing changes;
    the footer says *Record into Cue is off in Operate*. Press **STOP +
    RECORD** together. *Expect:* the emergency stop, and no cue is recorded.
14. **Into the Timeline.** Open the Timeline view with your show. Press
    **FLIP**. *Expect:* the chip *P1-M: Timeline · 1-8*, FLIP lit, the
    faders drive to the tracks' levels (full unless you changed them), the
    scribble strip (if attached) shows the track names.
15. **The Timeline's transport.** Press **PLAY**. *Expect:* the Timeline
    plays from the playhead (the Run tab's list does not GO); PLAY lit.
    **PLAY** again: pause. **STOP**: stopped. Turn the **jog**. *Expect:*
    the playhead moves while stopped; **LATCH + jog** zooms the Timeline.
    Add two markers by hand (right-click the ruler), put the playhead at the
    start, press **FF**. *Expect:* the playhead jumps to the first marker;
    **FF** again: the second; **REW**: back to the first. Press **RECORD**.
    *Expect:* a marker *Mark N* at the playhead.
16. **Tracks on the strips.** Press **MUTE 1**. *Expect:* track 1 muted in
    the Timeline, MUTE 1 lit. **SOLO 2**: track 2 soloed, lit. **REC 3**:
    track 3 armed, lit (saved with the show). **SEL 3**: track 3 selected in
    the Timeline, SEL 3 lit. Move fader 1 with your hand: track 1's level
    follows; the motor does not fight you, and stays where you leave it.
    **CHANNEL ▶**: *Timeline · 2-9*, the strips move by one track.
17. **The stop in the Timeline.** With the Timeline playing, hold **STOP**
    and press **RECORD**. *Expect:* ALL OFF (the emergency stop, not the
    Timeline's stop). Press **PLAY** alone. *Expect:* the footer *Stop
    released*; the Timeline does not play and the Run tab's list does not GO.
18. **Operate while it runs.** Switch to Operate and press **PLAY**
    (stopped, one press plays it).
    Press **REW**, **FF** and **PLAY** one by one. *Expect:* none moves or
    pauses it; the footer says to hold LATCH. Tap **STOP**. *Expect:* it
    pauses (the look holds, nothing goes dark); the footer says *Timeline
    paused: PLAY resumes it*. Tap **STOP** again: nothing more happens. Tap
    **PLAY**: it resumes. Stop it on the screen and tap **PLAY**: the footer
    says *hold LATCH and press PLAY*; **LATCH + PLAY** starts it. **STOP +
    RECORD** is the stop (ALL OFF). **LATCH + FF**: it jumps to the next
    marker. Pause it with **STOP**; now **REW** alone moves it. Stop it on
    the screen, set the Timeline's count-in to 1 bar and press **Play** on
    the screen (or Space); while it counts in, tap the board's **STOP**. *Expect:* the count-in ends, the Timeline
    does not start; the footer says *count-in cancelled*. Switch back
    to Design.
19. **Another show.** In the Timeline pick another show in its show list.
    *Expect:* the chip *P1-M: Cues*, the footer *another show in the
    Timeline: back to Cues*; **PLAY** is GO.
20. **Back to Cues in Operate.** Switch to Operate. Press **FLIP** alone.
    *Expect:* no switch; the footer says *P1-M: hold LATCH and press FLIP
    to switch to Cues.* Hold **LATCH** and press **FLIP**. *Expect:* *P1-M:
    Cues*; **PLAY** is GO again; the faders drive back to their groups.
21. **The hand on the master is never fought** (bench 5414). Quit every
    DAW first. Press **Master** so it lights. **▾ ▸ Board Log…**, **Clear**.
    Move fader 8 slowly up by hand over about five seconds, pausing twice
    for a second with your hand still on it, then let go. *Expect:* the
    fader never moves under your hand or jumps back when you pause or let
    go; the Grand Master follows it. The log shows *Fader 8 touch* or
    *Master touch* **IN** lines, and one *Motor fader sent to the Grand
    Master* line, after the touch off, at the value you left it. Now move
    the footer's Grand Master. *Expect:* fader 8 drives there.
22. **A DAW grabbing the board.** Start Logic Pro with the P1-M in its
    Control Surfaces Setup (or any DAW from [the list](#a-boards-menu-and-its-board-log)).
    *Expect:* within a few seconds the P1-M chip turns yellow (its words do
    not change); the tooltip says *P1-M: Logic Pro is running and may also
    drive this board. Quit it, or remove the board in Logic Pro's Control
    Surfaces Setup.*; the Board Log has the same line. Quit Logic Pro.
    *Expect:* within a few seconds the chip is as before and the log says
    *No DAW that may drive this board is running now.*
23. **Send to Board Again.** After step 22 (the DAW left its own lamps and
    fader places), open the chip's **▾**. *Expect:* **Send to Board Again**
    is enabled; its tooltip says *every lamp and motor fader, the Grand
    Master's motor* (no init: the P1-M has none). Click it. *Expect:* the
    strips' lamps and faders 1-7 go back to the show's groups, fader 8
    (Master lit) to the Grand Master, and the Board Log says *Sent to the
    board again (asked from its chip): …*.
24. **The keys on the map.** Open **Control ▸ Control Surfaces…** and
    pick the P1-M, so its map shows. Press each key and each touchscreen panel
    (F1-F8 and the others on each layer). *Expect:* each
    lights on the map as you press it. A panel that lights nothing makes
    the line over the drawing say *Heard from the board, not on its map: …*
    with its note: copy that line (or the Board Log) into a bug report. If a
    panel lights nothing and that line does not change either, the panel
    sends on another of the board's ports (Port 2-4): say which layer.
25. **Undo.** Click the notice's **Undo** (or unplug, replug and repeat to
    get it again). *Expect:* the universe is let go, the faders, MUTE and F
    keys have no jobs in the map, the Encoder bank is off, and the board is
    not set up again by itself until you patch it by hand.

### Behringer X-Touch

**Its jobs, the stop and the motor faders**

1. Put the X-Touch in MC mode (the factory mode) and plug it in over USB.
   *Expect:* *Behringer X-Touch ready on universe N*, its map under **Control ▸ Control Surfaces…**, an **X-Touch** chip in the footer, *GO is PLAY · Back is
   REW · STOP is STOP · GM is Master fader*.
2. Look at the scribble strips. *Expect:* each shows the name of a fixture
   group of the show, from the first (blank where the show has fewer).
3. Move the Grand Master on screen. *Expect:* the master fader's motor
   follows it to the new place and the Grand Master does not jump.
4. Set the Grand Master to 50 %, then pull the master fader to the bottom and
   push it up past 50 %. *Expect:* a pull down is taken at once; a raise takes
   over where the fader meets the master.
5. Touch the master fader without moving it, then let go. *Expect:* the
   **Master touch** key lights on the map while touched; nothing changes.
6. Put a finger on the master fader, move it from 100 % to about 30 % and let
   go. *Expect:* the Grand Master follows your hand to 30 % and the fader stays
   at 30 % (it does not drive back).
7. **Load the show again** (or unplug and replug the X-Touch), wait two
   seconds, touch the master fader and push it up from where the motor put
   it. *Expect:* the Grand Master follows at once and stops where the fader stops.
8. Move faders 1, 2 and 3. *Expect:* each moves its group's level (Build
   shows it); **MUTE** under a fader flashes that group while held. Change a
   group's level on screen. *Expect:* its fader's motor follows, and never
   while your hand is on it.
9. Press **PLAY**, then **REW**. *Expect:* GO fires the Run tab's list, Back
   steps back. **PLAY** is lit.
10. With nothing running, press **STOP** alone. *Expect:* nothing stops; the
    footer says *X-Touch: Shift+Stop stops.* (With a cue list running it is
    released instead: rule 10, board Q397.)
11. Hold **SHIFT** and press **STOP**. *Expect:* ALL OFF (the footer says *held:
    emergency stop*); **STOP** is lit.
12. Press **PLAY** alone. *Expect:* the show does not restart; the footer says
    the stop is held and **Shift+Play** releases it. Hold **SHIFT** and press
    **PLAY**. *Expect:* the stop is released and the list GOes.
13. Hold **SHIFT** alone. *Expect:* its lamp lights while held and goes dark
    when let go.
14. In **Connections ▸ Devices** select the X-Touch's universe. *Expect:*
    **Stop needs Shift** is ticked. Untick it. *Expect:* **STOP** alone now
    stops. Tick it again.
15. Press **TRACK** with a Timeline open. *Expect:* the chip says *X-Touch:
    Timeline · 1-8*, **TRACK** is lit, the scribble strips show track names,
    **PLAY** plays the Timeline and **Shift + STOP** still stops everything.
16. Turn a V-Pot a click each way. *Expect:* its dial on the map turns the
    way it does (the ring stays dark).
16a. **Record into a cue.** Press **TRACK** until the chip says *Cues*. In
    Design, on the **Show Tree**, click a layer row under a cue. Turn **V-Pot
    1** two clicks. *Expect:* the layer brighter on stage, **RECORD** lit.
    Press **RECORD**. *Expect:* the footer says *Recorded 1 change into cue
    …*. Turn a click again, press **REPLACE** alone. *Expect:* the cue plays
    again from the end of the cue before (Replay). Hold **SHIFT** and press **REPLACE**. *Expect:*
    *Updated cue …*.
17. If anything above does nothing, open **▾ ▸ Board Log…**, press the key
    and copy the log (its **IN** lines say what the board sent) for a bug report.

**Group masters, MUTE, Sub GO, the transport lamps and a replug** (bench R1, build 6432)

18. Choose **Control ▸ Control Surfaces…**. In
    the list on the left click the X-Touch; its drawing shows beside it. Click
    fader 1 on the drawing; in the menu that opens point at **A Group's
    Level** and click a group. Click fader 2 and give it another group the
    same way. Close the window and click the **Run** tab. *Expect:* beside
    the cue list a fader for each of the two groups (giving a fader a group
    gives the group a master); the leftmost is fader 1's group, the next
    fader 2's, whichever group was made first.
19. On the **Run** tab drag fader 2's group master (the second fader beside
    the cue list) down to about 25 %; the X-Touch's fader 2 follows it. In
    Design hold **MUTE** on strip 2 of the board. *Expect:* while held, that
    group's lights at full, the Run tab's fader for it at the top with
    **FLASH** over it, the X-Touch's fader 2 driven to the top, and the
    footer *X-Touch: MUTE 2 flashes (its name) at full while you hold it.*
    Let go. *Expect:* both faders back at about 25 % (the master did not
    change) and the level reads 25 % again.
20. Hold **MUTE** on strip 2, then **MUTE** on strip 1 too. *Expect:* both
    groups and both pairs of faders at the top; let go of one: only its
    faders go back to its master. Then click the footer's **X-Touch** chip's
    **▾** and choose **Board Log…**. *Expect:* lines *MUTE 2: (its name)
    flashed at full, N channel(s); footer: …* and *MUTE 2 let go: the flash
    ends*.
21. With the Run tab's list not playing, press **F1** (Sub GO). *Expect:* the
    footer says *Sub GO:* and the reason (*… isn't playing.*); the Board Log
    has *Footer: Sub GO: …*.
22. **The transport lamps.** Click the **Timeline** tab and choose a show in
    its show list at the top. On the board press **INPUTS** (the small
    display shows **TL**). With the playhead at the start and the show
    stopped, in Design: *Expect:* **PLAY**, **FF**, **MARKER**, **REC**,
    **CYCLE**, **NUDGE**, **SCRUB** and **CLICK** lit dim, **REW** dark (it
    has nowhere to go). Press **FF** until the playhead is at the end of the
    show. *Expect:* **FF** dark there, **REW** lit. Press **PLAY**. *Expect:*
    **PLAY** bright while it plays. Switch the app to Operate (the Design /
    Operate button at the top right). *Expect:* **MARKER** and **REC** dark
    (markers are added in Design), the others as before. Press **MIDI** with
    **SHIFT** held (the display shows **CU**). *Expect:* **FF**, **NUDGE**,
    **SCRUB**, **CLICK** and **MARKER** dark. Switch back to Design.
23. **The cable out and back in** (no power cycle). Unplug the X-Touch's USB
    cable, wait 5 seconds, plug it back, wait 5 seconds, press **MUTE 1** on
    the board, then wait another 10 seconds and open **▾ ▸ Board Log…**.
    *Expect:* the lights and scribble strips back and MUTE 1 flashing its
    group. Whatever happens, copy the Board Log from *Found again: X-Touch
    INT* to the end and send it: it has *Mackie Control device query* (the
    app asking the board whether it is there), any answer of the board's
    (*the board asks the host to connect: answered*, *confirmed the
    connection*), an **IN** line for every message the board sent, and
    after 10 s either *N message(s) from X-Touch INT in the 10 s after it
    came back* or *Nothing from X-Touch INT …*, which says whether the
    board talked to the computer at all after the replug.
    *Also expect:* in the Board Log, no **OUT** line between *Gone
    (unplugged or asleep): X-Touch INT* and the board's own *the board
    asks the host to connect: answered* (or, if it never asks, about
    1.5 s after *Found again*); after that the lights go out over a
    fraction of a second, not all on one millisecond; and nothing at all
    about *X-Touch EXT* (no *Found again*, no *Listening*), and only one
    X-Touch in **Control ▸ Control Surfaces…**.
24. **Show Tree mode.** In Design, click a cue with two or more layers in
    the **Show Tree**, then press **AUDIO TRACK**. *Expect:* **AUDIO TRACK** blinks,
    the display says **ST**, the scribble strips name the cue's layers over
    their levels, and faders 1-N drive to those levels (the rest to the
    bottom).
25. Move fader 1 down slowly. *Expect:* the first layer's lights dim with
    it (nothing else changes); **ENTER** lights. Press **ENTER**. *Expect:*
    the footer says *Stored Level of …*; the cue's layer shows the new level
    in the tree. Press **UNDO**. *Expect:* the level is back in the tree.
26. Press **CANCEL**. *Expect:* the lights go back to the cue at once.
    Press **SOLO 1**. *Expect:* only the first layer plays; **SOLO 1** blinks.
    Press it again: the whole cue. Press **MUTE 1**. *Expect:* the cue
    plays without its first layer, **MUTE 1** lights, nothing changes in
    the tree; press it again: the layer is back. Press **SEL 1**. *Expect:* the layer
    opens in the Workbench and its fixtures are selected; turning **V-Pot 1**
    changes its intensity.
27. Turn the jog one click each way. *Expect:* the next cue, then the cue
    before, selected in the tree; nothing runs (**PLAY** does not light).
28. Switch to **Operate**, move fader 1. *Expect:* nothing changes on stage
    and the footer says *Show Tree mode edits in Design only*. **SHIFT +
    STOP** still stops everything.
29. **Build mode.** Back in Design, open a collection with two scenes in
    the Workbench (the qlcconsole view has no **Build** tab: in the Show
    Tree, right-click a layer that plays it, **Open “…”**, and it opens in
    the Workbench docked there; in the Everything view, click it in
    **Build**) and press **AUDIO INST**. *Expect:* **AUDIO INST** blinks, the
    display says **BU**, the scribble strips name the two scenes with
    **--** under them. Move fader 1. *Expect:* nothing changes and the
    footer says the fader has no job. Press **SEL 2**. *Expect:* the second
    row is selected in the Workbench and **SEL 2** blinks.
30. Hold **SHIFT** and press **F1**. *Expect:* a new empty scene layer
    appears in the Workbench. Press **UNDO**. *Expect:* it goes. Press
    **F1** alone. *Expect:* this computer's console key for F1 (Sub GO), as
    before.
31. Open a Show Tree cue in the Workbench (the tree's **Open in
    Workbench**), press **AUDIO INST**. *Expect:* the strips are the cue's own
    layers; fader 1 rides the first, as in Show Tree mode.

### Behringer X-Touch One

**Start:** the X-Touch One in **MC Std** mode, unplugged; a show with a cue list
of at least four cues open in the **Run** tab; **Design**. Leave about two seconds
between presses: a second press sooner than that is held on purpose (*Second GO
held…*, *BACK held…*).

1. Plug it in over USB. *Expect:* *Behringer X-Touch One ready on universe N*;
   its drawing in **Control ▸ Control Surfaces…**; PLAY lit; its screen shows the
   number and name of the first cue.
2. Press **PLAY**, then **PLAY** again, then **◀◀**. *Expect:* the first cue, the
   second cue, the first cue again. Each time the screen shows the cue after it and
   the amber display the cue that is on.
3. Move the Grand Master on screen to 50 %. *Expect:* the fader goes to the middle
   by itself. Move the fader by hand to about 30 % and let go. *Expect:* the Grand
   Master follows, and the fader stays there.
4. Press **BANK ▶**, **CHANNEL ▶** and **MASTER**, and do step 3 again after each.
   *Expect:* the same, and the screen still shows the next cue.
5. Switch to **Operate**. Press **PLAY**, then **STOP** alone. *Expect:* the cue list
   is released; the footer says *X-Touch One: cue list released. STOP + ▶▶ stops
   everything.*
6. Press **PLAY**, then hold **STOP** and press **▶▶**. *Expect:* ALL OFF, the screen
   red with *STOPPED*. Let go, wait a second and press **PLAY**. *Expect:* the stop
   lets go and the cue on the screen plays.
7. Put a finger on **PLAY** and keep it down for ten seconds. *Expect:* one GO.
8. Press every key with no job on the drawing, and turn the wheel and the knob.
   *Expect:* nothing changes on the stage or in the footer.
9. With a cue on, pull its cable. *Expect:* the stage does not change; the footer
   says *Desk: 4 keys on X-TOUCH ONE not connected*. Press **Space** in the Run tab. *Expect:* GO.
10. Plug it back in. *Expect:* nothing plays; within about two seconds the fader goes
    to the Grand Master and the screen shows the next cue. If it stays dead, unplug
    its power too, and say so: the full-size X-Touch can need that.
11. Open its Board Log (**Control ▸ Control Surfaces…**), press the foot switch if
    you have one, and copy the log.

### PMJ Blackout X1

1. Patch the PMJ as an input on any MIDI channel with the feedback line and
   the profile PMJ Black 1 (no restart). Patching a board as a universe's
   input (in Inputs/Outputs, or its universe's editor) moves the feedback to
   the board's own MIDI output too, when the feedback was empty or on
   another MIDI line -- left there by the board patched before; a feedback
   on another plugin is left as it is. *Expect:* **O** and **Seq** glow
   lit at once and **Looks** blinks (the page in use; Groups and Fix Cont
   lit, Effects and Macros dim); **Go** is lit when
   the show has a cue list. The strip buttons light only with a scene open
   in Build.
2. In Design, open a Colour look in Build and move the faders. *Expect:* the
   palette changes (the faders in use are lit).
3. Switch to **Operate** and move the same faders and turn Enc 1.
   *Expect:* nothing changes, and the footer says *Faders are off in
   Operate -- switch to Design to edit.* or *Encoders are off in
   Operate…* once a second at most.
4. In Operate move the **Master** fader. *Expect:* the Grand Master follows.
5. **O, the Blackout key.** In Design press **O** once. *Expect:*
   the stage goes black and **O** blinks; press again, it comes back. In
   Operate tap **O**. *Expect:* nothing changes; the footer says *Blackout
   not changed: let go too soon*. Hold **O**. *Expect:* the footer says
   *Blackout: arming — keep holding O for 1 s.*, and after about a second
   the stage goes black. Hold it again to bring the stage back. Hold **O**
   and pull the USB cable before a second passes. *Expect:* nothing
   changes. Keep **O** held and plug the cable back in. *Expect:* still
   nothing after two seconds; let go and hold **O** again and it works.
6. Patch a second MIDI controller that can send channel 9 (or send CC 0 on
   channel 9 from a MIDI tool) on another universe. *Expect:* the Grand
   Master does not move.
7. Without learning anything, press **Go**. *Expect:* the Run tab's list
   GOes (in Design too, as the Run tab's GO); press twice quickly (within
   a quarter second) and the second is held (*Second GO held: cue 1 still
   starting*). **Back** steps back. Then
   learn **Go** on the main cue list (Control Map) and press it: *Expect:*
   one GO a press, not two.
8. Learn **Emergency Stop…** on a PMJ button: press, release, press. *Expect:*
   the dialog asks you to press it again, then shows the control. (A PMJ
   button that does something itself, such as **O** or a Select button, is
   refused: *already does the PMJ Blackout X1's O (PMJ overlay)*. Use **Go**,
   **Favorites** or a Down button.) Start the
   list and a scene, press the button in Design and then in Operate.
   *Expect:* everything stops each time, with *ALL OFF* in the Control
   Map's last-fired line.
9. Try to learn the stop on a PMJ **fader**. *Expect:* refused, saying a
   fader cannot be the stop; learning goes on.
10. Unplug the PMJ with a Momentary button held, then plug it back.
   *Expect:* what it held stopped; the lights come back; the next press of
   that button works.
11. Patch a second input on the PMJ Black 1 profile and move a PMJ control on
    it. *Expect:* the footer names the second universe and says only the
    first is heard.
12. **The lights.** First with nothing learned on **Go**: *Expect:* with a
    cue list in the show, **Go** is **lit** and **Back** dim; after a GO,
    both lit; on the last cue Go goes dim
    (pressed, it keeps the cue up); Stop the list and Back goes dim.
    The blinking mode button is **Looks**; press **Groups** and Groups
    blinks, Looks lit again. Then with **Go** learned on the main cue list (step 7) and the
    stop learned (step 8): *Expect:* Go **lit** while a GO would play a
    cue; it **blinks twice** when you press Go twice inside a second, then
    lit again; the stop's button **lit** all along (it always works) and
    **blinking lit and dim** when the show is stopped, and while it blinks
    **Go is dim**; one GO after that, Go is lit again and the stop lit and
    still. The Control Map's
    **Its light** column says the same words throughout. Move the
    **Master** fader: *Expect:* Go and the stop's button keep their light.
13. **A hit's light.** Learn a hit that lives in one song on **Favorites**.
    *Expect:* dim while that song is not running, **lit** while it is (and
    while the hit plays), dim again after the list moves past it -- without
    touching anything.
14. **One job per control.** Assign to Control… on a hit and press **O**.
    *Expect:* refused, *… already does the PMJ Blackout X1's O (PMJ overlay).
    One job per control.*, the reason it can't be moved, and no **Move It
    Here**. Then give a Virtual Console button's External Input the
    **1-Down** button, and Assign to Control… on a hit with the same button.
    *Expect:* refused naming the VC button; **Move It Here** binds it to the
    hit, and pressing it in Operate fires the hit and not the VC button.
15. **A trigger at a cue.** Right-click cue 2 ▸ **Assign to Control…** on a
    hit (Works: *In cue 2 …*) and press **1-Down**. Learn a scene on the
    same button from Build (Works: *Everywhere*). *Expect:* Learn says
    *… everywhere, except … in cue 2*. In Operate: before cue 2, the button
    fires the scene; GO to cue 2 -- it fires the hit; GO past it -- the
    scene again. The light follows each GO without a press.
16. **Go is the bottom key.** Open the PMJ's map (its footer chip). *Expect:*
    **GO** is drawn on the bottom-left key and **Back** on the key over it. Press the bottom-left key. *Expect:* the Run tab's list GOes
    and the map lights GO; the key over it steps back. Neither of them alone
    stops anything: the stop is **Seq + O** together.
17. **A stale feedback.** In Connections set the PMJ's universe's
   **Feedback** to *Network RTP Session 1* (or any other board), then unplug
   the PMJ and plug it back. *Expect:* *PMJ Blackout X1: feedback repaired to
   its own port* with **Undo**; the PMJ's lamps light; the Board Log says
   *Repaired PMJ Black 1 … (it was Network RTP Session 1)*. Reopen the show
   with the same stale patch: *Expect:* the same notice.

18. **The hits.** In Operate, GO a cue that has two hits. *Expect:* **1-Down**
    and **2-Down** are lit and the rest of the bottom row is dim. Hold
    **2-Down**: H2 plays, and its key blinks until the hit has ended. Press
    **3-Down**: nothing plays.

### KORG nanoKONTROL2

The board must be in its factory CC mode (not a DAW mode). If its keys do
nothing in step 2, put it back: unplug it, hold **Track ◀**, **Track ▶**
and **Cycle**, plug it in, let go.

1. Plug in the **nanoKONTROL2**. *Expect:* it is patched by itself to a
   free universe with the **KORG nanoKONTROL2** profile, and listed in
   **Control ▸ Control Surfaces…** with its drawing: eight knobs,
   sliders and S, M and R keys, the transport keys on the left.
2. On its drawing, look at what is taken. *Expect:* GO on **Play**, Back on
   **Rewind**, Grand Master on **Slider 8** (each only when no other board
   has it), and no STOP. Press **Play** with a cue list loaded.
   *Expect:* GO. Press **Rewind**. *Expect:* Back. Move **Slider 8**.
   *Expect:* the Grand Master follows.
3. Press **Stop** (next to Play). *Expect:* nothing stops. Learn the STOP
   in **All Surfaces ▸ GO, STOP and Hazards** on a key you choose (twice, as every stop is learned).
4. Unplug it and plug it into another USB port. *Expect:* set up again,
   GO, Back and the Grand Master still on it.
5. **Print Key Labels…** with tape chosen. *Expect:* it asks for ⅜ in (9 mm)
   tape for S 1 to S 8 and ¼ in (6 mm) for the other rows, and says which go
   above and which below their keys. Print S 1 to S 8 and hold it above the S
   keys. *Expect:* each word is over its key; at the eighth it is no more
   than about ¹⁄₁₆ in (2 mm) off.

### Other boards

**Motor faders and masters** (a Behringer BCF2000)

1. Patch a **Behringer BCF2000** with its profile, put a VC **Level**
   slider (Catch values on) on fader 1 at 80 % and the fader at the
   bottom; move the fader a little. *Expect:* the motor drives the fader to
   80 % and the slider follows from there; it never drops.
2. On the same BCF2000 put a VC **Grand Master** slider on fader 8 and
   move the GM on screen. *Expect:* the motor follows the GM; moving the
   fader moves the GM at once, up and down (a motor master follows).

**Behringer X-Touch Mini**

1. Patch it, set the encoder bank to the **X-Touch Mini** preset, select a
   layer in Build and turn an encoder in Design. *Expect:* the value moves.
2. Switch to Operate and turn an encoder. *Expect:* *Encoders are off in
   Operate -- switch to Design to edit.*
3. Learn **Emergency Stop…** on a bottom-row button. Try an encoder or the
   fader instead. *Expect:* the button learns after the second press; the
   fader and the encoder are refused.

### Stream Deck with Companion

1. Add the **ALL OFF (hold 1 s)** preset from **Run the show** to a key.
2. With *Allow GO from the phone Run page* **off** (it covers Companion too)
   and a scene running, tap
   the key quickly. *Expect:* nothing stops.
3. Hold the key for one second. *Expect:* everything stops, even with Allow
   GO off. Set a PIN in the show and leave it **out** of the connection (or
   type a wrong one): *Expect:* ALL OFF and **Stop** still work; GO, Back and
   the hit keys do nothing and Companion's log says the show has a PIN.
4. Fire a hit key in Design, then in Operate with the hit's place live and
   not live. *Expect:* it fires only in Operate with the place live.

### Every stop, one path

1. **Windows:** with a scene running, press **Ctrl+Shift+Backspace**.
   *Expect:* everything stops, and the Task Manager does not open. Press
   Ctrl+Shift+Esc: the Task Manager opens and the show is untouched (that
   key is not Stop All on Windows). Control ▸ Stop ALL Functions! shows
   Ctrl+Shift+Backspace. **Mac:** ⌘⇧Esc stops everything.
2. **Held levels only:** stop every function, then raise a Simple Desk
   channel on an ordinary dimmer (not Show only), or a Virtual Console
   Level slider, so a light is up with nothing running. *Expect:* **Stop
   All** is not greyed; pressing it takes the light out, and it stays out
   through a GO until you move that fader again. With a moving head's pan
   held on the desk or a slider too: the head does not move.
3. **Desk STOP with the switch off:** learn **Emergency Stop…** on a desk
   button, then turn **Control Surfaces** off (View ▸ Workspace ▸
   Custom…). Start a scene and press the button in Design, with a Learn
   Trigger… dialog open, and in Operate. *Expect:* ALL OFF each time.
4. **A locked phone:** set a show PIN, open the Run page on the phone and do
   **not** unlock it. Start the list from the laptop. *Expect:* the PIN
   screen shows **STOP**; two taps stop the list. Connect a pad to the
   phone: LB + RB + LT + RT stops everything without the PIN. GO stays
   greyed until the PIN is given.
5. **Every route, the same stop:** for each of the screen's Stop All, a VC
   Stop All button, the desk's stop, the pad and the phone, press it with a
   Show-only fogger at full. *Expect:* the fogger cuts at once every time
   and the footer says *held: emergency stop* until the next GO.

### Key labels

1. Open the board's map ▸ **Print Key Labels…**, choose **Sheet**, your paper,
   **Save PDF…**. Print at **100%** (no fit to page) and lay the sheet on the
   board. *Expect:* each pad's cut lies over its pad, the gap between cuts is
   the gap between pads (APC mini mk2 and APC64 and APC40 mkII), and the
   clip-stop row's cuts are narrower than the clip pads'.
2. Cut one label for a frosted pad (*On top*) and stick it. *Expect:* it sits
   inside the pad edge with no rubber covered, and the pad's colour shows
   round it.
3. Choose **Clear film: the light shows through the letters**, print on clear film and stick it
   on a lit pad. *Expect:* the pad's colour comes through everywhere but the
   letters, and the legend is centred on the lit area.
4. On the PMJ with a clear Cherry MX cap: print **Clear film**, put the label
   in the cap. *Expect:* the legend is centred on the light. Print **Covers the whole key** for a cap that carries a legend. *Expect:* it covers the old one
   and the cap still fits (18.5 across).
5. Print the **legend card** at 100%. *Expect:* the board lies on its drawing
   (when the paper is big enough), and each control's job is written on it; on
   a board bigger than the paper the card says it is scaled to fit.
6. Print the **fader strips** and lay one under a row of faders. *Expect:* it
   is as wide as the row and each cell is under its fader.
7. X-Touch, ½ in (12 mm) TZe: **Print Key Labels…** ▸ Output *12 mm TZe tape* ▸
   Labels *A strip over each row of printed names that differ* ▸ **Print…**.
   Hold the F1 to F8 strip under the F-keys. *Expect:* each word sits under
   its key and the ticks fall between keys; if not, measure F1's centre to F8's
   and put a seventh of it in `keys.json` as the row's *pitchMm*.
8. On a Mac, a P-touch CUBE Plus (PT-P710BT) on its USB cable, turned on,
   with ½ in (12 mm) tape in it: the same **Print…**, then **Print** in the
   box that asks. *Expect:* both strips come out cut, the words the right way
   round and not mirrored, each strip as long as the dialog says and centred
   across the tape; the dialog says *Printed.*
9. The same with the 1 in (24 mm) TZe tape chosen and the ½ in tape still in the
   printer. *Expect:* nothing comes out, and the dialog says which tape is in
   it.
10. Unplug the USB cable, pair the printer in System Settings ▸ Bluetooth,
    and do step 8 again. *Expect:* macOS asks once to allow Bluetooth, the
    box says *Over Bluetooth*, and the same strips come out.

## See also

- [Control Map](other-improvements.md#control-map-midi-and-osc-triggers),
  [Keys on the computer keyboard](other-improvements.md#keys-on-the-computer-keyboard)
- [Encoder banks](build.md#encoder-banks-a-midi-controller-turns-the-selection)
- [Show control (QLab)](show-control.md): Pad Run, the emergency stop on the
  pad, Two GOs at once, MIDI Show Control and OSC
- [Steam Deck and gamepad remote](gamepad-remote.md)
