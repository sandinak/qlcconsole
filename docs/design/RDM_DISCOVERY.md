# Find and set up fixtures by RDM

Status: **approved for 0.7 (owner 2026-12-16: "yes RDM for 0.7"); built
2026-12-16 on claude/project-thread-e2858j (phase 1 and phase 2's core, §9),
not yet benched.** Line: `next`. Replaces the open TODO item
"RDM configuration tooling — DMX-Workshop-class rig setup" and STRATEGY's
"RDM find-and-address in the Patch dialog" row (LATER, needs the rig).

The ask: discover RDM fixtures the way a node tool such as DMX-Workshop does,
through Art-Net nodes, sACN nodes and USB DMX where the hardware allows, and
show and set each fixture's address, mode (personality) and label from the
console instead of climbing to its menu.

## 1. What is already in the tree

The plumbing exists; the workflow does not.

| Piece | Where | State |
|---|---|---|
| E1.20 packetizer/parser, PID table | `plugins/interfaces/rdmprotocol.{h,cpp}` | real, upstream; **no tests** |
| Plugin API: `QLCIOPlugin::RDM`, `sendRDMCommand(universe, line, cmd, params)`, `rdmValueChanged(universe, line, map)` | `plugins/interfaces/qlcioplugin.h` | real |
| Art-Net: ArtTodRequest, ArtRdm, ArtTodData/ArtRdm parsing | `plugins/artnet/src/artnetcontroller.cpp:431`, `artnetpacketizer.cpp:496` | works against OLA (proved headless 2026-10-26) |
| Art-Net node "RDM / no RDM" (Status1 bit 1, steadied) | `artnetrdmflag.h`, Connections node rows | shipped |
| Enttec DMX USB Pro RDM (full discovery: unique branch, mute) | `plugins/dmxusb/src/enttecdmxusbpro.cpp:1120` | real, never benched here |
| sACN (E1.31) | `plugins/E1.31` | **no RDM: the protocol carries none** |
| RDM Manager: worker thread, UID list, raw "read/write a PID" panel | `ui/src/rdmmanager.{h,cpp,ui}` | **unreachable** (its Fixture Manager tab is commented out, upstream too) |
| Simulator | `tools/rdm-sim.py` (ArtPoll, TOD, ArtRdm GET for the table PIDs) | works with `tools/artnet-probe.py` |

### Gaps found reading the code

1. **RDM rides the output patch.** `sendRDMCommand` takes a QLC+ universe and
   sends to whatever node/port-address that universe is patched to. A node
   port that no universe is patched to (a new node, a spare port) cannot be
   searched. DMX-Workshop searches every port of every node it hears.
2. **The reply's universe is the wrong number.** `processTODdata` and
   `processRDMdata` return the Art-Net *port-address* from the packet and the
   controller emits it as the QLC+ universe. They agree only when universe N
   is patched to port-address N.
3. **Replies don't say which node sent them.** Two nodes with the same
   port-address are indistinguishable; DMX-Workshop's per-node, per-port tree
   needs the sender.
4. **Big tables are truncated.** ArtTodData over 200 UIDs comes in blocks
   (`BlockCount`, `UidTotal`); only one block is read.
5. **No flush.** We send ArtTodRequest without ArtTodControl/AtcFlush, so a
   node hands back the table it already holds, possibly stale or empty.
6. **No transaction layer.** The worker sleeps and polls a state variable;
   no timeouts per request, no retry, no `ACK_TIMER` (device busy, ask again
   later) or `ACK_OVERFLOW` (reply in parts, e.g. SUPPORTED_PARAMETERS), and
   one worker per universe with no limit on what is in flight.
7. **No tests anywhere** for RDM.

## 2. What the hardware on hand can do

- **The CR041R** (the office/rig Art-Net node) is transmit-only: confirmed by
  DMX-Workshop 2026-08-26 ("Node is not RDM capable"). No RDM through it,
  whatever the fixture supports.
- **OLA** (Pi, 172.18.2.218) answers Art-Net RDM correctly, and its Dummy
  plugin has simulated RDM fixtures (dimmer, moving light, with
  personalities and labels). Patching OLA's dummy RDM port to a universe gives
  a full end-to-end bench with **no fixture**: this is the development target.
- **USB:** the ultraDMX Micro on hand very likely has no RDM (OLA's wiki
  lists none). Wired RDM needs an Enttec DMX USB Pro or a DMXking ultraDMX
  RDM Pro (Enttec Pro protocol; same plugin path).
- **sACN nodes:** sACN itself has no RDM. Nodes that speak sACN reach RDM
  one of two ways: their Art-Net side (most dual-protocol nodes: Art-Net RDM
  works whatever protocol carries the DMX), or **RDMnet / LLRP (E1.33)**, the
  ESTA way (ETC gateways and newer gear). Phase 1 covers the first; RDMnet is
  phase 3 (§6).

So "discover through sACN nodes" means, in 0.7: a node that speaks Art-Net
RDM is found that way even when the show sends it sACN. The window says so
for a node heard only by sACN.

## 3. Where it lives

A feature attaches to an existing model (STRATEGY guardrail). Connections
already lists every node it hears, node by node and port by port, with
"RDM / no RDM" on each node row: the DMX-Workshop shape.

**Recommended: an RDM Devices window opened from Connections.**

- On an Art-Net node row, the detail cell becomes **RDM · 4 devices** once
  searched; a node or port row's right-click menu gets **Find RDM devices…**
  (one new context-menu item; the main menu count does not change).
- A universe row patched to a USB Pro gets the same item.
- The window: a tree on the left (node ▸ port, USB interface ▸ line, as in
  Connections and as in DMX-Workshop's per-output counts), the device table on
  the right for what is selected.

Alternatives considered:

- **Fixture Manager tab** (where upstream parked it). Fixture Manager is the
  patch; RDM is the rig. The tab would need its own node tree, duplicating
  Connections. Reconcile (phase 2) does surface in Fixture Manager, as a
  column/flag, not a tab.
- **Patch dialog only** (STRATEGY's row). Good for "patch what you found"
  (phase 2), too narrow for setting addresses across a rig.

The upstream RDM Manager's raw "read/write a PID" panel survives as an
**Advanced** level disclosure in the window ("Raw PID…"), not as the front.

## 4. Phase 1 (0.7): find, read, set

### The device table

One row per discovered device, filled by GETs sent automatically after
discovery (no PID knowledge needed):

| Column | PIDs |
|---|---|
| Identify (toggle) | `IDENTIFY_DEVICE` set 1/0 |
| Manufacturer · Model | `MANUFACTURER_LABEL`, `DEVICE_MODEL_DESCRIPTION` (fallback: `DEVICE_INFO` model id) |
| Label (editable) | `DEVICE_LABEL` |
| Address (editable) | `DMX_START_ADDRESS` (`DEVICE_INFO` start address) |
| Footprint | `DEVICE_INFO` footprint |
| Mode (editable, drop-down) | `DMX_PERSONALITY` + `DMX_PERSONALITY_DESCRIPTION` per personality (name + footprint) |
| Firmware | `SOFTWARE_VERSION_LABEL` |
| UID | from discovery |
| Status | waiting / read / no reply / NACK reason |

- **Overlap check** across the devices on one port: address ranges that
  collide are tinted and say with whom ("overlaps 2 Spot (UID …) at 17-24").
  Re-checked after any address or mode change (a mode changes footprint).
- **Edit in place**: address and label are spin/edit cells, mode a drop-down;
  a SET is sent, then the PID is read back and the cell shows what the device
  now says (devices clamp or refuse; NACK reasons shown in words).
- **Identify** per row, and **Identify off for all** in the window footer;
  closing the window turns off any identify we turned on.
- Multi-select + **Set addresses from…**: lays the selected devices out one
  after another from a start address (the DMX-Workshop "auto address"
  step), with the overlap check before sending.
- Addresses typed and shown 1-512 with the universe as Connections shows it.
  (No lengths: Settings ▸ Units does not apply.)

### Safety

- **Design mode only** for discovery and SETs. In Operate the window shows
  the last results read-only and says why. Wired discovery stops DMX on that
  line while it runs (the USB Pro turns the line round to listen); Art-Net
  nodes vary. The window says "Finding devices pauses DMX on this line for a
  few seconds" before a wired search.
- Never from the MasterTimer thread. All RDM traffic goes through one
  transaction queue per transport line, on the plugin's own thread/socket.

### Engine / plugin work

- **`RdmSession`** (new, `ui/src/rdm/`; engine-free, testable): a transaction
  queue per (plugin, line, target). One request in flight per target,
  timeout (Art-Net 2 s, wired 50 ms per E1.20) and up to 2 retries,
  `ACK_TIMER` (wait the time the device asks, then ask again),
  `ACK_OVERFLOW` (keep asking, concatenate), NACK reasons. A device model
  (`RdmDevice`: UID, PIDs read, status) that the window shows.
  Replaces `RDMWorker`'s sleep-and-poll; `RDMManager`'s raw panel moves onto it.
- **Art-Net, per node and port, not per patch** (gaps 1-5):
  - `ArtNetPlugin` gains invokables (called by name, like the node-config
    calls already are): `rdmFlushTod(line, nodeIp, portAddress)` (AtcFlush,
    then ArtTodRequest), `rdmSend(line, nodeIp, portAddress, cmd, params)`
    (ArtRdm unicast to the node).
  - TOD and ArtRdm replies carry `NODE_IP`, `PORT_ADDRESS`, `BIND_INDEX` in
    the reply map, and the emitted universe is the QLC+ universe patched there
    (or `invalidUniverse()` when none); multi-block TOD is assembled by
    `UidTotal`/`BlockCount` before it is emitted.
  - ArtTodRequest built to the spec's 56 bytes (Address[32]); OLA takes
    both, a strict node may not.
- **USB Pro**: keep `EnttecDMXUSBPro`'s discovery (unique branch with mute);
  `RdmSession` drives the binary search with the timeouts above. Reached
  through the universe patched to it (a USB line is one universe).
- **No new top-level model, tab or playback path.** No `.qxw` change in
  phase 1: nothing is stored.

### Tests (gate)

- `rdmprotocol_test`: packetize/parse round trips, checksum, DEVICE_INFO,
  personality description, NACK, ACK_TIMER, ACK_OVERFLOW, a short/garbled
  packet rejected (fuzz like Art-Net's matrix 2).
- `artnet_test` additions: AtcFlush/TodRequest bytes (56), multi-block
  TodData, sender + port in the reply, universe mapping.
- `rdmsession_test`: a fake transport (port of `tools/rdm-sim.py`'s devices)
  for discovery → table, timeouts and retry, ACK_TIMER, overflow, set +
  read-back, overlap check, Operate refusal.
- `rdmdevices_test` (ui, offscreen): window from a Connections node row, the
  table filling, edits sending SETs, Identify off on close; shots for the
  UX review.
- Bench (owner, evoms or ender): OLA dummy RDM on the Pi patched to a
  universe; then a real RDM fixture over a USB Pro or an RDM-capable node.

### Help and docs

`docs/features/connections.md` section "Find and set up fixtures by RDM";
course note in the rig-setup lesson; site page Hardware ▸ Art-Net and sACN
nodes updated from "RDM discovery isn't built" to what it does and which
hardware it needs; CHANGELOG line; TEST_MAP rows.

## 5. Phase 2 (0.7 if time allows): reconcile with the patch

- **Fixture remembers its RDM UID** (`<Fixture … RdmUid="7a70:00000001"/>`,
  optional; a `.qxw` schema addition). Without it, matching is by address
  only, which cannot tell "this fixture moved" from "another fixture is here".
- Reconcile verdicts (only one is an error):

  | Found | Patched | Verdict |
  |---|---|---|
  | yes | same address | matched (UID stored on first match) |
  | yes | nothing there | offer **Patch this** (pick the definition and mode; offered by manufacturer/model name match) |
  | no | yes | normal on a mixed rig (most conventionals have no RDM): **not flagged** |
  | yes | different address | the real conflict: **Move fixture to …** or **Set device to …** |

- Fixture Manager shows the verdict as a small RDM column; the Patch dialog
  gets **From RDM…** (STRATEGY's row).

## 6. Phase 3 (later): maintenance and RDMnet

- Sensors, lamp hours, device hours, power cycles (read-only, per row).
- Pan/tilt invert and swap, display invert/level, DMX fail mode: a
  per-device settings sheet.
- **RDMnet / LLRP (E1.33)** for sACN-world gateways: ETC's open-source
  RDMnet library (Apache 2.0) would be the route. Needs an RDMnet device to
  bench; not before one is on hand.
- Proxied devices (RDM through splitters with RDM proxies), sub-devices.

## 7. ROI line

| Candidate | Value | Reach | Builds on | Cost | Risk | Eng | ROI | Status |
|---|---|---|---|---|---|---|---|---|
| RDM find and set up (phase 1: device table, address/mode/label, identify, overlaps) | 4 | 4 | Connections node tree, RDM plumbing | 5 | M | M | 3.2 | BUILD (0.7) |
| RDM reconcile with the patch (phase 2) | 4 | 4 | phase 1, Fixture Manager, Patch dialog | 4 | M | M | 4 | BUILD (0.7 if time) |

## 8. Decided (owner, 2026-12-16)

1. The window opens from **Connections** node, port and universe rows.
2. Hardware: a **USB Pro is on order**; OLA's dummy RDM devices on the Pi
   are the Art-Net bench until then.
3. **Yes**, a fixture stores its RDM UID in the show file (`<RdmUid>`,
   written only when known; upstream QLC+ skips the unknown tag).

## 9. As built

- `QLCIOPlugin::sendRDMToPort()` (interface id 0.7.0.1); Art-Net's
  `ArtNetController::sendRDMToPort()`, `universeForPort()`, TOD block
  assembly (bounded at 64 pending tables), AtcFlush, 56-byte TodRequest.
- `RDMProtocol::parsePacket()` adds `RESPONSE_TYPE`, `COMMAND_CLASS`,
  `NACK_REASON`, `ACK_TIMER_MS`, `DEVICE_LABEL`, `SOFTWARE_VERSION_LABEL`,
  `IDENTIFY`, and no longer decodes a NACK's, ACK_TIMER's or SET ACK's
  data as the PID's value.
- `EnttecDMXUSBPro`: only DISC_UNIQUE_BRANCH goes as a discovery request
  (label 11); mute and un-mute as ordinary RDM (label 7), as E1.20 and the
  Pro's API want. Before, a mute's reply was parsed as a branch answer.
- `ui/src/rdmsession.*`: the transaction queue and device model (§4).
  ACK_TIMER re-asks the same request after the wait rather than polling
  QUEUED_MESSAGE; ACK_OVERFLOW is taken as the first part (no phase-1 PID
  overflows).
- `ui/src/rdmdevicesdialog.*`: the window; `ConnectionsTree::openRdmDevices
  / openRdmUniverse`; "Find RDM Devices…" is one item on node, port and
  output universe rows of a plugin with the RDM capability.
- `Fixture::rdmUid()`, carried through Doc's fixture remap.
- Not done yet: see TODO.md "RDM: find and set up fixtures".
