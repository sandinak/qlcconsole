# A show that moves between desks

Owner's ask (2026-12-21): "we need to handle that files are portable between
desks that have different configs locally. I think rn we have surfaces tied
to file .. we probably should tie to location so that we don't get warnings
when moving files between desks/locations."

Read here as: a *desk* is a computer and the boards, pads and MIDI boxes
plugged into it (the home Mac, the show Mac, a lab computer). Venues stay what
they are (the room's rig and focus); a desk can go to any venue.

## What a show holds today, and what a computer holds

| Kept in the show (.qxw) | Kept on the computer (settings) |
|---|---|
| each board's input patch (device name, profile), feedback line, init | desk roles: GO, Back, STOP, Grand Master (DeskRecord) |
| triggers and jobs on its controls, by **universe + channel** | console keys (P1-M F1-F8 ...), hazard keys |
| the Encoder bank, page sets, Stop Needs Shift | which universe each board had last (`surfaces/lastUniverse/`) |
| controller slot lists (any of these pads) | boards declined, never-ask, seen (`surfaces/seen/`) |

A board that is not plugged in keeps its patch in the show (an *offline
patch*) and takes it back when it returns. Before this change every such
patch was treated as *missing*, wherever the show was opened:

- the notice line and the footer said *MIDI device 'X-Touch INT' not
  connected — universe 6* for every absent device, used or not;
- the output readiness list said *Universe 6 — feedback MIDI "X-Touch INT"
  not present — kept, will reconnect*;
- the surfaces chip went red for an absent board the show *uses* (a trigger a
  person gave it, a page set, a hand-set Encoder bank).

So a show written at home and opened on the show Mac warned about the home
desk's boards, and the other way round.

## Phase 1 (built): another desk's devices are not missing

The rule: **a device this computer has never had is another desk's.** The
computer already recorded the boards it had (`surfaces/seen/`); now every
input device live on a hardware line is recorded (game pads and MIDI boxes
with no drawn layout too; a protocol line such as Art-Net or OSC is not).

- `SurfaceAutoPatch::belongsElsewhere(doc, universe)`: the universe's input is
  kept for a device never seen here.
- `SurfaceAutoPatch::BoardElsewhere`: such a board, used or not. It is never
  `BoardUnpluggedUsed`, so the surfaces chip does not go red.
- InputDeviceNotices: not said, not in the footer (`Device::otherDesk`).
- App output readiness: its input and feedback records are left out.
- Control Surfaces ▸ Boards: listed as before, *Not plugged in here*; Connections ▸ Devices: *another
  desk's — never plugged in here, kept for that desk*.
- The show's records are untouched, so the show works again on that desk.
- Plugged in here once, it is this computer's too, and missing when gone.

Safety: the show Mac has had every board of the show plugged in at
rehearsal, so a board missing on show day is still red there. The show's own
emergency stop on another desk's board is still named by Show Review and the
Control Surfaces panel (it is the show's stop, not a convenience); this
computer's STOP (Desk Roles) is unaffected.

Migration: a computer running an older build recorded only boards. A pad or
generic MIDI box that has been used here but is off when the first show opens
after the update is quiet until it connects once.

## Phase 1b (built): a touring computer and a venue's own boards

Owner 12-21: "several computers in the same venue .. or a single computer to
multiple venues .. like the touring rack". The computer also records the
venues (by name) each device was live at (`surfaces/seenAt/`, `<no venue>`
for none), when a show finishes loading, when a device is patched and when a
venue is applied. `expectedHere(device, venue)`:

- never seen here: another desk's, not expected;
- seen with no venue applied, at two venues or more, or before venues were
  recorded: it travels with this computer, expected everywhere (missing when
  absent, the show-day warning kept);
- seen at one venue only: that venue's own board, expected only there.

`belongsElsewhere()` / `BoardElsewhere` use it; switching venue re-checks the
notices and the readiness list; renaming a venue renames it in the records.
Gap: a rack board first plugged in at one venue is that venue's until it is
seen with no venue or at a second venue.

## Phase 1c (built, 2026-12-24): this computer says which boards it uses

The owner on ender with build 7087: "I am still being pinged for missing
board", the X-Touch. Phase 1b counts a board seen with no venue applied,
or seen before venues were kept, as travelling with the computer, so a
board plugged into ender once warned there for good. Which boards belong
is the computer's, not the show's:

- **Not Used on This Computer** (the footer's not-connected line, the
  surfaces chip's menu, the Boards row): `surfaces/notHere/<device>` in
  this computer's settings. `expectedHere()` is false, so the board is
  BoardElsewhere, quiet everywhere phase 1 is quiet. The show is
  untouched. `markSeenHere()` clears it: plugged in here again, it is used
  again by itself. **Used on This Computer** on the Boards row undoes it.
- **Gone 30 days** (`kQuietAfterDays`): `surfaces/lastLive/<device>`,
  stamped whenever it is live (each load, each patch, hourly while
  plugged in) and when it goes. A device seen before the stamp counts from
  the first load that has it.
- **Hazard keys** (DeskRecord, per computer): a role on such a board has
  an `awayReason()`. The Desk chip says nothing of it, but `stateText()`
  says why, Show Review's FIX-22 still lists it, the Run tab's Hazards box
  still shows it, and the person is told once when they say the board is
  not used, with Open Hazards…. While this computer's Hazard kill is set
  and can't be pressed (for any reason), `OutputRuleKeeper::armHazards()`
  refuses: no arming with no way to kill at once.

## Phase 2 (built): a board is known by its USB ID, whatever its port is called

Triggers are stored by universe + channel, and a board comes back to its kept
universe by its port's name. The name differs between systems (macOS *APC40
mkII*, Linux *APC40 mkII MIDI 1*, Windows *2- APC40 mkII*), so on another
system the board was set up on a new universe and the show's triggers did
nothing. Owner 12-21: match by USB vendor + product ID; telling two identical
boards apart (vendor + product + computer) is for later.

- `QLCIOPlugin::inputUsbId(line)` ("09e8:0028", lower-case hex; empty when
  not known or not on USB). Interface id bumped to 0.7.0.2.
- The MIDI plugin reads it on each system (`midiusbid.h`): **Linux** from the
  ALSA client's card in sysfs (`/sys/class/sound/cardN/device` → `idVendor`,
  `idProduct`); **macOS** CoreMIDI's `USBVendorProduct` property (set by
  the USB MIDI driver, inherited by the endpoint; read by its key name); **Windows** the input's
  device interface path (`DRV_QUERYDEVICEINTERFACE`, `VID_xxxx&PID_xxxx`).
- `InputPatch::usbId()`, kept in the offline record when the board goes, and
  saved as the input's `UsbId` attribute (older builds ignore it).
- `InputOutputMap::lineForSameBoard()` / `adoptSameBoards()`: a kept input
  whose name is not here takes a line with the same USB ID; when either side
  has none (an older show, a port the system gives no ID, a board not on
  USB), a drawn board by its model (the line's profile is the record's).
  Never a line a universe has or another universe's kept input names, never
  a board's other port. Run after every name has had its own: at the end of
  a show's load and after each `retryOfflinePatches()`.
- One board with several ports of one ID (X-Touch INT and EXT, a Launchkey's
  MIDI and DAW ports; seen on dink 12-22): the port its profile takes, never
  its other port, then the one whose name shares the most words with the
  kept name.
- Two identical boards (same ID): the first free one. A generic USB-MIDI chip
  shared by unrelated products (the MaizeDMX's 1a86:752d) only matches a
  record with that same ID, as its name would.

Read from code only: the Mac and Windows readers are compiled by CI but not
yet seen on a real board; Linux is exercised by the cloud build (sysfs).

## Phase 3 (only if wanted): the patch of a board belongs to the desk

Store a board's patch (universe, profile, feedback, init) on the computer
and none in the show; the show keeps only what it asks of the board (its
triggers by board model and control). Cleaner, but an older build opening
such a show would see no boards, and it is a new model for the save format.
Not proposed unless phase 1 and 2 leave something.
