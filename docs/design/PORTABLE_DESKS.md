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

## Phase 2 (proposed, not built): triggers follow the board, not the universe

Triggers are stored by universe + channel. A board comes back to its kept
universe when its device name matches exactly (Mac to Mac, same model: fine).
When the name differs between desks (macOS *APC40 mkII*, Linux *APC40 mkII
MIDI 1*, Windows *2- APC40 mkII*), the other desk's board is set up on a new
universe and the show's triggers stay on the old one, so they do nothing
there.

Proposal: when a board is set up and the show holds another desk's board of
the **same model** (same profile / layout), take over that kept universe
instead of a new one (the loose name match the auto set-up already uses), so
its triggers, Encoder bank and page set follow. The other desk's record is
kept as a second device of that universe's input (the controller-slot list
pads already use), so going back to the first desk still works. Tests: a
show with an APC40 kept as *APC40 mkII* opened with *APC40 mkII MIDI 1* here.

## Phase 3 (only if wanted): the patch of a board belongs to the desk

Store a board's patch (universe, profile, feedback, init) on the computer
and none in the show; the show keeps only what it asks of the board (its
triggers by board model and control). Cleaner, but an older build opening
such a show would see no boards, and it is a new model for the save format.
Not proposed unless phase 1 and 2 leave something.
