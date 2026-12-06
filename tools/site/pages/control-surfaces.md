---
slug: control-surfaces
title: Control surfaces
menu_order: 3
parent: features
thumbs: yes
toc: yes
---
Run the show from a real board. Plug it in, and GO, Back, STOP and the
Grand Master are on its keys and faders, its lamps show what the show is
doing, and a brushed key cannot stop the show. This page says which
boards qlcconsole supports, what each one does the moment it is
plugged in, and what is still open. Click a picture to see it full size.

[Which board for which job](/features/which-board/) rates each board from
0 to 5 for GO, the stop, the Grand Master, group levels, cue lists, the
Timeline and programming.

## The boards

Each picture is the board's map as the app draws it, from **File ▸
Control Surfaces…**: every control labelled with its job.

### Akai APC40 mkII

40 RGB pads, eight faders, 16 knobs with light
rings, a Master fader. GO is Play, Back is Record, STOP is Shift + Stop All Clips (the key alone does nothing).
Its pads take the app's lights and its Ableton mode is sent when it is
plugged in, after a replug and after the computer wakes. The board for
building looks.

![The Akai APC40 mkII map](../../../docs/images/board-apc40-mkii.png)

### Akai APC64

64 pads, eight touch strips, an encoder and a display
that reads *qlc* and *console*. It is set up on its **APC64 DAW** port,
with the board in Session mode. STOP is Shift + Stop All Clips.

![The Akai APC64 map](../../../docs/images/board-apc64.png)

### Akai APC mini mk2

64 pads, eight faders and a Master on a small
frame. GO is Scene 1, Back is Solo, and STOP is Shift + Scene 8, so no
single key stops the show.

![The Akai APC mini mk2 map](../../../docs/images/board-apc-mini-mk2.png)

### Akai LPD8 mk2

(and the LPD8). Eight pads and eight knobs, the
small, cheap kit. Pad 4 is GO, Pad 3 is Back, Pad 1 + Pad 8 is STOP, and knob
K1 is the Grand Master. The mk2's pads are lit over SysEx.

![The Akai LPD8 mk2 map](../../../docs/images/board-lpd8-mk2.png)

### PMJ Black 1

Ten faders, its own Go and Back, a Master, four turn
knobs and five mode keys that pick the page. STOP is Seq + O together.
Its lamps ship in factory order, not under their buttons; **Control ▸ Control Surfaces… ▸ Board Options ▸ Controller setup ▸ Set Up…** reads the board and says how many lamps are wrong, and **Align Lamps** backs up its setup to a file and moves each lamp under its button.

![The PMJ Black 1 map](../../../docs/images/board-pmj-black-1.png)

### MaizeDMX Playback Controller

Ten strips of three keys, an LED and a
fader each, the master column, ten X keys, GO and BACK. STOP is X10 + X9 pressed together. It shows up as *USB2.0-MIDI Port 1*, a name many cheap USB
MIDI cables share, so it is never set up by itself and asks: *is this a
MaizeDMX?* with **Use It**.

![The MaizeDMX Playback Controller map](../../../docs/images/board-maizedmx.png)

### PreSonus FaderPort 2

One long motor fader, touch-sensitive, as the
Grand Master; Play is GO, Rewind is Back, Shift + Stop is STOP. The
smallest kit that still has a Grand Master and a stop.

![The PreSonus FaderPort 2 map](../../../docs/images/board-faderport-2.png)

### iCON P1-M

Eight motor faders named for the show's groups, a touchscreen, the transport and a jog. The motors follow the show.
STOP is STOP + RECORD together, on every layer. With the X-Touch, one of the two boards that also run a Timeline show.

![The iCON P1-M map](../../../docs/images/board-icon-p1-m.png)

### Behringer X-Touch

(the full-size desk, in Mackie Control mode). It
works as the P1-M does: nine motor faders with the master as the Grand
Master, V-Pots, scribble strips for group names, STOP as Shift + STOP.
**In progress:** its profile was written from the Mackie Control
protocol, not from a capture, and has **not been checked on the unit
yet**. If a key does nothing, the Board Log shows what it sent. The
Mini has no profile; it works through the encoder bank preset.

### Game controllers

An Xbox pad, a DualShock 4 or a DualSense is set
up when it appears, with no profile. See [Pad Run](#pad-run).

### Steam Deck, phone and tablet

Not a MIDI board: the Deck opens the
console's own web pages (the Focus remote and the Run page) in its
browser. It sends the same commands the phone Run page does, with the
same limits. Nothing is installed on it.

### Stream Deck

(and a Stream Deck +), through Bitfocus Companion. Keys
for GO, Back, Stop, Sub GO, Hold, Blackout, hits and a held-for-a-second
ALL OFF, and dials for group masters, with the current and next cue on
the keys.

## What works the moment it is plugged in

- **It sets itself up.** A board the app knows is patched with its profile (the first time this computer sees a board, a small window asks *Set up … on this computer?* with **Set Up**, **Not Now** and **Never for This Board**), its lamps go to the same device, its init goes out, and a
  notice says so with **Undo**. A board the show already has is checked
  and put right when it is plugged in again or the show opens (a
  feedback pointed at the wrong port moves to the board's own).
- **Defaults on the keys.** GO, Back, STOP and the Grand Master are
  already where the table above says. A role you learned yourself stays;
  clearing a default keeps it cleared.
- **Lamps in colour.** A lamp says what a press would do before you
  press it: dim when it is ready, bright when what it fires is running,
  dark when a press does nothing now, and the stop's key is always
  findable. The APC pads light in colour; the PMJ uses lit and dim only. **Lamp Test** lights each lamp in turn and gives them back to
  the show.
- **Faders are picked up before they follow.** A fader that is far from
  the level on stage moves nothing until it reaches it, and the control's tooltip or the footer line says where to move it.
- **Pages.** One board does several jobs by page: the APC40's Pan and Sends keys, the APC64's encoder, the PMJ's mode keys, the MaizeDMX
  faders as Colour and Move. Pages edit in Design only; in Operate
  the controls belong to the show.
- **The Control Map.** One table of what each control fires: a scene, an
  effect, a cue list, a cue or a hit, with where it works and how its
  light behaves. Right-click a cue and pick **Assign to Control…**, press
  the key, and it is learned.
- **The Board Log.** The last 500 messages in and out of each board, the
  time to the millisecond, the bytes and what they are (*Note 93 on,
  ch 1, velocity 127 (Stop)*), with the app's own steps marked in
  between. **Copy** puts it on the clipboard with the board's input,
  profile and feedback line at the top, for a report.

![The Board Log: what the board sent and was sent, with the app's own steps between](../../../docs/images/board-log.png)

## Control ▸ Control Surfaces…

**Control ▸ Control Surfaces…** is the one window where this computer's
boards are set up. It opens from the File menu, from the footer's
Surfaces chip and from the Hazards box. It is not modal: the Run tab
stays usable. It has six tabs:

- **Boards:** every board, plugged in or not, with its status in words
  (**Connected**, **Not Connected**, **Connected, Not Set Up**), its
  layout, **Set Up**, **Remove** and **Never for This Board**, and under
  them the board's map, **Lamp Test…** and **Board Log…**.
- **Control Map:** the table of what every control fires, and
  **Emergency Stop…**.
- **Triggers and Jobs:** what is set up, in a line each, with a **Set
  Up…** that opens its place.
- **Board Options:** the PMJ lamps, **Controller setup**, **Rescan**,
  game pads, and **Keep board logs on disk**.
- **Desk Roles:** this computer's GO, Back, STOP and Grand Master.
- **Hazards:** this computer's Hazard hold, arm and kill keys.

Devices and the universe a board is patched to stay in **Connections ▸
Devices**; what a board does is all here.

## Pad Run

Stand anywhere with an Xbox, DualShock 4 or DualSense controller and run
the show from it. It is built so a dropped pad does nothing:

- Hold **LB + RB** (L1 + R1) for half a second to **arm**. Hold them
  again to disarm. No single button arms.
- Hold the left trigger as the safety: **LT + A** is GO, **LT + B** is
  Back, **LT + X** is Sub GO, **LT + Y** is Sub Back. The button alone
  does nothing.
- Pull the right trigger on its own to fire the armed hit.
- The emergency stop is all four: **LB + RB + LT + RT**, on every pad,
  armed or not.
- The pad never picks the list; the screen does. The pad's light turns
  orange armed, red stopped.

The default role is **Tools** (focus and the follow spot); switch to
**Run** with the **Pad:** button in the Run tab. Pad Run is off on
Windows for now (the emergency stop still works there).

## The spotter's keys

Flame, CO₂ jets, confetti and other bursts fire only while the spotter
holds **Hazard hold**. A hazer or a laser runs only once the spotter has
pressed **Hazard arm**, until **Hazard kill**. A spotter can do this from
a phone: tick **Spotters use their phones** under **File ▸ Show Settings ▸
Hazards**, scan each spotter's QR code, and the phone holds, arms and
kills. The show needs a PIN for this, and **File ▸ Show Settings ▸ Crew**
sets which network the phones answer on.

A spotter can also use a board of their own: any MIDI button will do.
Learn the three keys under **Control ▸ Control Surfaces… ▸ Hazards**;
learning one on the board's GO is refused. A spotter's board that is
unplugged turns everything off and disarms it, and nothing fires until it
is armed again. Who spots which hazard is set per hazard in **File ▸ Show
Settings ▸ Hazards**.

## Adding a board

There are two ways to use a board the app does not know, and a longer
road to get it supported out of the box.

**What you can do yourself today.** Plug the board in. **Connections ▸ Devices ▸ Control surfaces** lists it as *not set up*; click it for **Use as** (pick a profile that fits) or **Another Profile**. Press a key or move a fader, and the board's **Board Log** (**Control ▸ Control Surfaces… ▸ Boards ▸ Board Log…**) shows what it sent: *Note 93 on, ch 1, velocity 127*. Then use the
**Control Map**: right-click a cue list, cue or hit, pick **Assign to
Control…**, press the key, and it is learned. The same **Learn…** works
for this computer's GO, Back, STOP and Grand Master on the **Desk Roles**
tab. This works with any MIDI board. What you do not get is a drawn map,
set-up when you plug it in, or lamps that follow the show unless the
board listens on the notes its keys send.

**What a supported board takes.** Each is a few files in the repo and the
tests that hold them:

1. **A capture.** The Board Log of every key, fader and knob (use **Copy**,
   which puts the board's input, profile and feedback line at the top),
   and whatever the board's makers publish about its lamps and modes.
2. **An input profile** (`resources/inputprofiles/<Maker>-<Model>.qxi`).
   It lists each control's number, type and name, the port names it
   matches, and, for a surface, a **Role** on the controls with a fixed job
   (Grand Master, GO, Back, the stop) and **Facts** about what a fader is
   (plain, motor or endless). The editor refuses a profile that breaks the
   rules: a stop on anything but a button, a Grand Master on anything but
   a fader, one role on two controls.
3. **A layout** (`resources/inputprofiles/layouts/<name>.layout.json`).
   The board drawn to its real size: each control's place, shape and
   printed name, whether it has a lamp, the keys that must be held
   together for the stop, and its ratings for each job. A test checks that
   every layout control is in its profile.
4. **Defaults and lamps.** The roles the board is seeded with the first
   time it is patched, and its lamp rule: a lamp is dim when ready, bright
   when running, with the board's own levels or colours where it has them.
5. **Pages**, where the board does several jobs from the same knobs.
6. **Tests.** `everyProfileControlReachesTheApp` plays every control of
   every profile through the simulator and expects it to reach the app, so
   a new profile is covered by it at once. Beside it go the board's own
   tests: that its port name finds its profile and not a sibling's, that
   it sets itself up on plug-in, that its defaults and stop guard hold,
   that its layout is drawn to the maker's published sizes, and that an
   unplug and replug mid-show fires nothing.
7. **A check on the real board**, from *Checking your board* in the user
   guide, once, with the Board Log copied for any step that fails. Until
   it is done the docs say the board is not yet checked on the unit, as
   the X-Touch is.

**How to ask for a board.** Open an
[issue](https://github.com/sandinak/qlcconsole/issues/new) with the
board's make and model, the port name your computer gives it, and the
Board Log from pressing every control once. A board whose MIDI the maker
documents is quicker; one that has to be read off a real unit needs a unit
and someone to run the real-device check.

## Every board is tested in the gate

Any board with an input profile can be played by the surface simulator: a script plays its keys and faders as the MIDI bytes the board sends, through the same path a real board takes into the app, and reads back the lamps the app sends out. The gate's tests play every control of every profile through it, and cover the shipped boards' set-up on plug-in, default roles, lamps, pages and stop, with unplug and replug mid-show tested across boards. Some of these tests are per board and some are shared, so the depth differs from board to board. A new board is meant to go in with its tests, and nothing ships if one fails.

The simulator is not a real board. The operating system's own MIDI
reading is not part of it, and each board still has a checklist to run on
the real device ([Checking your board](https://github.com/sandinak/qlcconsole/blob/main/docs/features/control-surfaces.md#checking-your-board)).
Control surfaces on Windows have **not yet been checked on a real Windows
machine**.

The full detail, board by board, is in
[Control surfaces](https://github.com/sandinak/qlcconsole/blob/main/docs/features/control-surfaces.md)
in the user guide (also **F1** in the app).
