# Live inputs: one way in for data from other apps — design

2026-12-31. The owner, on tying the lights to the mixer: *"we really should
consider a consistent method to import data from other things like that ..
not sure it should integrate directly"*. So the mixer app does not talk to
the Voices effect. It sends plain numbers, qlcconsole keeps a list of
**named values**, and whatever wants one uses it **by its name**. The first
sender is studiolive-midi-controller, the first user is **Voices**
([VOICES.md](VOICES.md)). Neither knows about the other.

## What was there

| Way in | What it carries | Why it is not this |
|---|---|---|
| A universe's input (MIDI, OSC, Art-Net, HID) | a controller's faders and keys, 0-255 | it is a board: soft takeover, feedback, hold and fire. A meter that moves 25 times a second is not a hand on a fader |
| OSC in (Show control & sync) | cue commands | it fires cues. Data must never be able to |
| The effects' `joystick`, `midi`, `audio` channels | one source each, wired in code | nobody can see them, name them or say what happens when they stop |
| `TargetFeed` (FLOOR_FOLLOW.md) | a place on the stage from a camera | designed, not built. It becomes the *place* kind here |

## The list

A **live input** is one row, saved with the show:

- **Name**: what everything else calls it ("Elphaba"). Unique, any case.
  Renamed, whoever uses it follows.
- **Address**: the OSC address it is heard on (`/studiolive/line/5`).
- **Kind**: what it means. Built now: a **level** (0 to 1; a true or false
  is 1 or 0). An on/off, a color and a place on the stage come with their
  first user, in the same list. A row of a kind this version doesn't know is
  left out as the show opens, and the app says so.
- **Range**: the numbers the sender uses for nothing and for full, when they
  are not 0 and 1 (a MIDI-minded 0 to 127, a meter in dB from -60 to 0). In
  the row's Edit… window.
- **When it goes quiet**: nothing heard for 2 seconds, and the value
  **falls to nothing** or is **held**. Either way it is no longer *heard*,
  and whoever uses it is told so. A sender keeps sending while nothing
  changes: silence means the link is gone, not that the singer is.

Live, never saved: the value now, when it was last heard and from which
computer.

## Where it is

**Connections ▸ Devices ▸ Show control & sync ▸ Live inputs**, a row beside
OSC in and MIDI timecode. No new tab, window or menu item. Its page has, top
to bottom:

1. **Listen on port** (53200), **From**, and what it says now.
2. The list: name, whose mic it is, a meter, when it was last heard, Edit…,
   and **Hold to Try**: held down, it is as if that input was at a good level, so
   everything that uses it can be seen with no mixer in the room. Only in
   Design.
3. **Heard now, not in the list**: what is arriving that no row wants, with
   the name its sender gives it. **Add** makes a row of one, **Add All** of
   all of them.

**Whose mic it is** is saved on the stage target, by the input's name: a
person can have two mics, and a hand-held can belong to two people. The
target's own window has the same choice.

## The message

OSC over UDP, one message a value:

    /any/address  ,f   0.42
    /any/address  ,fs  0.42  "Elphaba"

The first argument is the value: a float, a double, an integer, true or
false. A text after it is the name the sender gives it, and is only ever
shown, or offered as the row's first name. Messages may come in bundles.
TouchOSC, QLab, Max, a Python script or a sensor board can send it as it is.

## What it may do

1. **It never fires anything.** No cue, no key, no hold. It is not an input
   in the Control Map, and there is no way to bind one to a GO.
2. **It never reaches a hazard.** An effect that reads live inputs is given
   only fixtures that are lights by the Strobe effect's rule
   (`LiveInputs::mayDrive()`): not a hazer, a flame, a relay, a curtain, a
   laser, or anything marked a hazard. Checked where the engine picks the effect's fixtures,
   not in the script.
3. **It never makes the stage dark.** A value that isn't heard is not a
   value of 0: a user is told the difference and must have an answer for it.
   Voices' answer is the layer as it would be without the effect.
4. **It is off until it is turned on**, on each computer.

## What it takes from the network

- **From this computer only**, until a network is picked. *From* lists this
  computer's own networks by address; one is picked, and nothing from any
  other address is read. The pick is this computer's setting. When that
  network isn't there, nothing is heard and the page says so.
- Every length in a message is checked against what is there before it is
  read. Bundles go 4 deep, a packet gives at most 512 messages, an address
  is at most 128 letters, a name 64, and both must be printable.
- A number that is not a number, or is endless, is dropped. The rest are
  held to the row's range.
- At most 128 rows in a show, and at most 128 addresses kept that no row
  wants: a new one takes the place of the one quiet for longest, and one
  quiet for 30 seconds is let go.
- Reading stops after 5 ms a pass (`UdpReadPass`), so a flood leaves the
  window working.
- A name from the network is shown as plain text everywhere.
- Nothing is sent back, ever.

## How it works

- `OscValues` (engine): reads one datagram into addresses, numbers and
  names. No state and no sockets, so a test can throw anything at it.
- `LiveInputs` (engine, the Doc's): the rows, what is heard, what isn't
  wanted, and the names' users. Main thread. `Doc::clearContents()` empties
  it; a show without rows writes nothing, so an older show is saved as it
  was.
- `LiveInputListener` (ui): the socket and this computer's settings.
- An effect script asks with `dataChannels: ["live"]` and gets
  `data.live.level["Elphaba"]` and `data.live.heard["Elphaba"]`
  (EFFECTSCRIPT_API.md). A script that doesn't ask isn't given it.

## Not now

- **On/off, color, place**: the rows and the file have room for them. The
  place kind is FLOOR_FOLLOW.md's `TargetFeed`: x, y (and z) in metres and
  how sure the sender is, bound to a target.
- **The joystick, MIDI and sound channels as rows**: they work, shows use
  them, and moving them gains nothing until something wants to mix them.
- **A bus or a control on a live input** (a layer's Dimmer that follows a
  number). It is the next obvious user, and it needs the rule about hazards
  above on the control, not on the effect.
- **Sending**: OSC out is the OSC plugin's and Show control's.
