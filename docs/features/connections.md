# Connections &amp; patch

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

![The Connections tab: protocols, interfaces, and the universes they carry](../images/connections-devices-tab.png)

The Connections tab reworks stock QLC+'s I/O patching into one place that
answers "how is this console actually wired," following the signal outward:
**protocol → interface → devices heard on it → the universes they carry.**
**Devices** (shown above) does all of it. QLC+'s own Inputs/Outputs page,
**Universes**, is a second tab beside it at the
[Advanced level](getting-started.md#levels) and in Classic QLC+, which opens
on it: nothing is only there. (0.3 folded the old **Overview** spreadsheet
into Devices: its columns are By universe's, below.)

**Universes** lists the open show's universes, one row each — only that
show's, however many shows were opened before it. Its toolbar works on
the universe selected: **Add Universe** (⌘N, anywhere in Connections), **Delete Universe** (⌫),
**Undo Patch Change** (⌘Z), **Universe name** (rename it in place),
**Passthrough**, and **Slot**, **Tour** or **House** (see
[Universes: slots](venues.md#universes-slots-the-rooms-patch-not-ours)).

At the bottom of Devices, **Show control &amp; sync** lists
what controls or clocks the show from outside — OSC and MIDI Show Control
cue commands in, [live inputs](show-control.md#live-inputs-levels-from-the-mixer)
such as each mic's level, MIDI timecode with its sync health — each row with its
state; click one to set it up on the right. See
[Show control (QLab)](show-control.md#checking-the-hookup).

Because Devices follows the wiring, a patched universe appears only under
the output it goes to, and only unpatched ones gather in their own
**Unpatched** folder. Tick **By universe** for the other way round: every
universe in number order, each with its protocol's letter (**P**), its
**Target** — where it goes, and nothing more ("172.18.2.50", "broadcast",
"multicast", "e0:8c:fe:f9:92:e0" for a WLED, the widget's name for a USB
interface, or "not patched") — and the far end's own universe (**U**:
"15", "0:1:3" when the net or subnet isn't 0, "7" for sACN), and what it
carries; hover the Target for the whole
sentence ("ArtNet → CS1 (172.18.2.211) · port 1 · universe 0:0:0", with
"· via" the interface it leaves by when there is more than one). A universe sent two or more ways reads "2 outputs" (its P lists each protocol, "A·S") and has a
row for each under it (the arrow beside it folds them), each with its own
Output, IP, U and Mode and its own ⚠: in red for one that can't be reached
now (a kept output for an interface this computer doesn't have), never a
live one beside it. Click an output's row and the settings on the right
edit that output (their heading says which: "Universe 3: Universe 3 ·
Output 2 of 2"); right-click it for **Remove This Output** (a live one is
closed, a kept one forgotten; **Undo Patch Change** brings it back). If that
output changed while the menu was open (it reconnected, or your edit in the
settings moved it), nothing is removed and the note at the top says so.
Right-click a universe for **Add Another Output…**: the settings open on a
new output that sends nothing until you fill in **Send To** (a node's IP,
or Broadcast picked from its list) — never a broadcast by itself. Each
output needs its own network interface: a node reached through the
interface another output of the universe already sends from is refused
("This universe already sends from en0…"), because the protocol keeps one
destination per universe on an interface and the first node would go dark.
A universe never broadcasts and unicasts on the same network either: the
broadcast already reaches that node, which would get every frame twice. A
broadcast beside an output to a node on its network, or an output to a
node inside a broadcast's network, is refused ("This universe already
broadcasts on 192.168.20.0/23; a unicast output to 192.168.20.50 would get
the same data twice…") and nothing changes. On different networks (a
broadcast on the wifi, a node on the show network) both are allowed. A show
saved with both on one network opens as it was saved; its broadcast says
**Not supported** with a ⚠, and **Remove the Broadcast Output** fixes it.
Two
things are said with a ⚠ on the output and its universe, never fixed by
themselves: an output **the same as another** (protocol, interface,
destination and universe), with **Remove the Duplicate Output** on the
universe's right-click, and **a broadcast beside an output to a node** on
another network (it reaches every node on its own network, not only that
one), with **Remove the Broadcast Output**. Same
right-click actions, renamed inline the same way. The choice
is remembered. By universe, only the universes **in use** are listed — a
fixture patched into it, an output or an input — with a line at the foot
saying how many are hidden; tick **Show unused universes** to see them all.
(They're only hidden: universes are numbered by position and every patch
refers to them, so one from the middle can't be removed without renumbering
the rest.) In the wiring, only the **Device** column is edited in place;
Detail and Carries describe the row and aren't text to type over. By
universe has no Detail column: P and Target stand in its place.

By universe, the rows carry the whole patch as columns, output side first:
**P**, the protocol as one letter (A Art-Net, S sACN, W WLED, D DDP, U a USB DMX
interface — DMX USB, uDMX, Peperoni, Velleman —, M MIDI, O OSC, L OLA, B Loopback;
any other its first letter; hover a letter for the name); **Target**, where it goes
(the node's IP or broadcast for Art-Net, the unicast address or multicast for
sACN, the lantern for WLED or DDP, the device itself for USB and MIDI; ⚠ in red when
it can't be reached now, with why on hover); and **U**, the universe on the
far end (for Art-Net the universe alone while net and subnet are 0, "15",
else net:subnet:universe, "0:1:3"; the sACN universe). P, Target and U are
always shown. Then the input side: **Input** (with its Art-Net universe or
MIDI channel), **Profile**, **Feedback** (with its address) and **PT**
(passthrough), used far less, which scrolls in from the right (the
universe's name stays at the left edge while you do, so you always know
which row you are reading). **Mode** (the transmit mode spelled out,
Standard, Full or Partial, or a MIDI output's mode) is in the settings beside
the list and off in the list to begin with. Right-click the list's header, or
use **Columns**, to show or hide Mode and the input side; the choice is
remembered. At 1024x640 the name and the whole output side are in view
without scrolling.

**Sort by a column**: By universe, click a column's header to sort the
universes by it, click again for the other way, and a third time for
universe-number order again; the arrow shows which column. **Target** sorts
by IP address as a number (172.18.2.9 before 172.18.2.211), with the
addresses before the outputs that have none (broadcast, a WLED's MAC, a USB
device); a universe with several outputs sorts by its first. Universes with
nothing in that column, or not patched, are always at the bottom. The sort
holds as the list updates and is remembered on this computer. The wiring
keeps the order of its signal path and doesn't sort.

**Search**: the box above the list (**⌘F**) shows only the rows with
those words in a column on screen, in either view: a device's name or IP, a
universe's name or number, a protocol, an interface. By universe, a node is
found by its name and a protocol by its own ("artnet"), though Target shows
the IP and P a letter. **Carries** only counts, so it isn't searched: "2"
doesn't find a universe because it has 2 fixtures. A row that matches
shows whole, with what is under it (a node with its ports); the branches
above a match open to show it, and close again when the search is cleared.
The search holds as the list updates.

**Double-click a cell to change what it shows** (or click the selected
row's cell, or press F2): **P** lists the protocols by letter and name;
**Target** is a field for the IP (the nodes heard on the network drop down
as you type; empty is broadcast for Art-Net, multicast for sACN), the
lantern's IP for a WLED (typed, so a lantern that is off or on a network
this computer isn't on can be set while the show is written; its backups
are in the **WLED devices** window, on the universe's right-click), and a
list of the devices for USB and MIDI;
**U** is a field for the universe. Enter or leaving the cell makes it, Esc
cancels. A universe sent two ways has a row for each output, each with its
own P, Target, U and Mode. A clash with another universe's node port is a
warning on both universes, not a refusal, so two universes patched
backwards are swapped in two edits; an output that exists twice is edited
from either copy (the copy goes in the same step), and Remove This Output
always works.

A WLED output's Target is the lantern's hardware (MAC) address once
it is known — from its fixture, or from the lantern itself on the network —
else its IP: the MAC stays the lantern's when its IP
changes. **Patching a universe to a WLED sets the WLED up** in the same
step: once its devices are set (the **WLED devices** button in the
settings beside the list), each one with a WLED fixture on that universe is
read and sent what this show needs of it — its name (and network name) the
fixture's, nothing taken from or sent to other WLEDs, dark at power-on, its
brightness limit from the fixture's Max draw, and no Art-Net or sACN
streams taking it over — then read back. Nothing is asked; the settings
say what was done under the button: "Set up …" for a fresh one, or
"Reconfigured …: it receives E1.31 (sACN) streams (universe 3). Now: …"
for one that was set up for something else. The same lines are in the
footer. A device whose fixture on that universe has an old address is
recognised by its hardware address: the fixture follows it ("OfficeStaff is
this device (e0:8c:fe:f9:92:e0): its address was 172.18.2.100, now
172.18.2.187.") and it is set up. When nothing answers at the universe's
address but the fixture's WLED answers at its own, the settings say so and
**Send to …** sends the universe there; when neither answers, both
addresses are named ("one of them is out of date"). A WLED with no WLED
fixture on its universe is set up without a name (no sync, dark at
power-on, no streams), and said so. One that can't be set up has its Output
in red with a ⚠ and the reason; set its devices again, or use **Fix on
Device…** in the footer once it answers. Undo Patch Change puts the patch
back (and a fixture's address it followed), not the device's own
settings. **An output that can't be reached now** — its interface not
plugged in, its protocol missing, a node not answering — has its Output
cell in red with a **⚠**; hover it for why. An input or feedback kept for
a device that isn't here shows the same way in its own cell.

**The columns are a grid you edit in place**, for setting many universes up
quickly: double-click a cell (or click one on the selected row) — **P** picks
the protocol (or **Not patched**), **Target** takes a node's address (or
empty to broadcast) or picks the USB/MIDI device, **U** takes the universe on the node (a bare number works:
`15` is 0:0:15), and **Mode**, **Input**, **Profile** and **PT** are lists.
Each is made as you leave the cell, as one step of **Undo Patch Change**,
through the same rules as the settings beside the list; one that is refused (a port
another universe holds, a universe past 32767) says why and changes nothing.

![Connections, by universe, with Universe 1's output showing](../images/connections-by-universe.png)

1. **By universe** — every universe in use, in number order.
2. **The universes**, each with its Output (where it goes, down to the
   universe on the node), what it carries, and the patch columns you've
   chosen — double-click a patch cell to edit it.
3. **The selected universe's settings**: where it goes, its input and
   feedback.
4. **What the selected universe is sending**, channel by channel.
5. **Columns** — which of the patch's columns to show (also the header's
   right-click).

Select a universe and, beside the list, its **settings** open: the same
fields as the connection window (below) — name, protocol, interface, Send
To, the universe on the node, input, feedback — made as each is committed
(a list picked, a field left), one undo step each; **Esc** puts back what
you typed but haven't made yet. The grid and the settings edit the same
patch, so each follows the other. To their right, what the universe is
**sending**, live (with no output here to send it to, its title says
*preview only*): all 512 channels, each with its value and a bar as high, the channels
of each patched fixture shaded together and named where they start. The
values are what goes out, after the grand master. Each row is labelled
with the address it starts at, and the line above the grid says where the
pointer is as it moves: the address, and whose channel it is with that
fixture's range ("124 · Front Wash 3 (121-136) · ch 4 Blue"), or the free
run it sits in ("121 · free 121-140, 20 channels"); a pointer that rests
gets the same with the value it sends. On a narrower window the grid
puts fewer channels on a row; the settings keep their width.

**Test.** The **Test** button on the Connections bar turns on Test mode:
click a channel's block on the map to set it (the top of the block is 255,
the bottom 0), drag to move it, double-click to type 0-255, right-click to let
that channel go. The values sit **on top of whatever is playing**; held
channels are outlined, a banner and the footer say **Testing channels: N
held**, and turning Test off (the button, the footer chip, leaving the tab)
lets all of them go at once, each channel back to what the show gives it.
The **emergency stop** and **All Off** turn Test off too, and it stays off
until you turn it on again. Test is refused in **Operate** (the banner says
why) and Operate ends it; Test follows Operate: wherever Operate is not on (Design, or a Teaching show in Design) it works. A
Show-only fixture keeps its rule: a channel set on it stays safe. Test values
are never saved: closing the show clears them.

**What each block is.** A block is coloured by the kind of channel it
carries, read from the fixture definition's channel group and colour, as the
Simple Desk reads them: red, green, blue, amber, white and UV channels are a
dull shade of their colour at 0 and rise to the bright colour at 255; a dimmer
is a grey ramp; a **pan** channel draws a left-right arrow that moves along
the block with its value, a **tilt** channel an up-down arrow that moves up
with it; gobo, colour wheel, shutter, speed, prism, beam and effect channels
each have a small mark that brightens with the value. A channel nothing is
patched to stays plain, with no outline. Point at a block and the line above
(and the tooltip) names its fixture, mode and channel, as the Simple Desk
does. A small legend under the grid says what the colours and marks are.

**Which channels are one fixture.** Each fixture's channels are drawn as one
group, so a long row is not a wall of blocks:

- An **outline** runs round the fixture's channels. Where they wrap onto the
  next row the outline is an open bracket: no side at the wrap, so the two
  pieces read as one.
- Neighbouring fixtures alternate between two outline colours and a faint
  tint, so two fixtures side by side are never one.
- The fixture's **name** is written in the strip above its first block when it
  fits; a narrow fixture shows its name cut short, or only its id (#12), and a
  wrapped one repeats its name on the next row. The line above the grid and
  the tooltip always have the whole name.
- **Two fixtures on one address** (an overlap) are drawn in **red**: the
  blocks that are shared are red-washed and boxed, the outlines are red, and
  the line above says "OVERLAPS" and whose. Move one of the two in the
  patch.
- **Point at any channel** of a fixture and the whole fixture lights up in the
  theme's highlight colour. **Click** a channel (when Test is off) to keep it
  lit; click it again, or an empty channel, to let it go. They are the
universe's editor: no window opens on top of them. A double-click edits in
place what is under it — a patch cell, or the universe's name (to rename
it).

Each row's right-click offers what that level of the wiring owns:

- **The top row:** **Add a Protocol ▸**.
- **A protocol:** **Add an Interface…**, **Add a Target…** and
  **Configure &lt;protocol&gt;…**.
- **An interface:** **Rename Interface…**; on Art-Net and sACN **Add a
  Target on This Interface…** or **Add a Target from Device Library…**; on a
  USB widget or MIDI line, where the line itself is the destination, **Patch
  a Universe Here (output)…** / **(input)…**. **Reroute N Universes to Another
  Interface…** moves everything patched there to another network
  card in one step, and **Stop Showing This Interface** hides one with
  nothing on it.
- **A node (target):** **Rename Target…** and **Set Node IP Address…**;
  on a node you added by hand, also **Add a Port…** and **Delete
  Target…**.
- **A port:** **Patch a Universe to This Port…**, and **Delete Port**
  on one you added.
- **A universe:** **Rename Universe…**, **Unpatch from This Interface**
  and, last, **Delete Universe…** (where it goes is in the settings beside
  the list). Those act on the one row you right-clicked; ⌘-click several
  universes first for **Retarget N Selected Universes…** and **Transmit
  Mode of N Selected Universes**. **View ▸ Collapse All Below**, **Expand All
  Below** and **Add Universe** are on top of every row's menu.

## Editing a connection

On Connections, the settings beside the list hold everything about where
the selected universe goes; from the Fixture Manager, a universe's
right-click ▸ **Edit Connection…** opens the same form as one window, which
is what the rest of this section describes. Patching an
unpatched universe and editing a patched one are the same window; a patched
one opens filled in.

- At the top: the **universe** (switch to another without closing), its
  **name**, the **protocol** (or **Not patched**) and the **interface**.
- **The interface is picked for you** on Art-Net and sACN: it is the one on
  the network the address you send to is on, or the one the computer routes
  it through, and the window says which and why ("en5 · 172.18.2.138
  (automatic) — 172.18.2.60 is on its network"). A network's broadcast
  address (172.18.2.255) picks that network's interface. When nothing on
  the computer reaches the address (the show network isn't plugged in) it
  keeps the one it had and says so in amber. **Choose** picks one by hand;
  **Automatic** goes back. A saved show keeps the interface it was patched
  on: if that is where the address leads anyway it reads automatic, and if
  it was set to another by hand, it stays chosen by hand. A USB widget or
  MIDI port still has its list: there, the interface is the device.
- Below, that protocol's own settings, in place:
  - **Art-Net** (and any protocol that sends to a node): **Send To** is one
    field. Type the node's IP and that's where it goes — no list to scroll
    first; pick **Broadcast** from its list (or type a broadcast address) to
    broadcast. A universe newly given Art-Net sends nothing until you do one
    or the other; a line
    under it says what it will do, or why the text isn't an address. Any IP is
    accepted and saved, whatever network this computer is on; beside the field
    **Not connected** says this computer isn't on that IP's network right now:
    nothing is sent to it (never out of another network, such as wifi), and it
    sends when this computer is on that network. **Not available** that it is but
    nothing answers from there, and nothing means all is well. Its
    list holds **Broadcast** and every port of every device heard on the
    network, added by hand or only named by an existing patch, **free ones
    first**, then the ones another universe holds, saying which — picking
    one fills in the node and its universe. **Universe on the Node** takes
    net:subnet:universe or a bare number: `15` becomes 0:0:15, `300`
    1:2:12 (net × 256 + subnet × 16 + universe); past 32767 is refused.
    Left empty, it is the universe's own number. Then the **transmit mode**.
  - **sACN (E1.31)**: the sACN **universe**, **Multicast** or a unicast
    address (typing one unticks Multicast; emptying it ticks it again), the
    **priority** (0–200, 100 by default) and the transmit mode.
  - **MIDI**: the output mode.
  - **WLED**: its devices — the primary and any backup lanterns — are set in
    their own window: the button opens it, and a universe newly sent to WLED
    opens it when you press OK.
  - **A USB widget** (and other plugins whose interface is the device):
    nothing more to set per universe.
  - **Configure &lt;protocol&gt;…** opens the protocol's own settings window
    (a USB widget's output speed, Art-Net's interfaces) — it stays a window
    of its own; the plugins only have it as one.
- At the foot: the universe's **input** and **input profile** (and, for a
  MIDI input, its channel; for Art-Net, the universe it listens to),
  **feedback** (with its address for a network protocol) and
  **Passthrough**. Rows that don't apply are greyed, not hidden.

Nothing changes until **OK**, and then as one step of **Undo Patch Change**;
**Cancel** leaves the universe as it was. A port another universe already
sends to is refused with its name (one port, one universe), and so is
unicast with no address. In the lists, **port** is the socket on the node
(port 1, 2…) and **universe** its Art-Net address (net:subnet:universe,
e.g. 0:0:1). The **Universes** page (Advanced, and Classic QLC+) keeps
QLC+'s own patch editor.

**Input profiles.** In that patch editor the row of a patched input has its
profile: the list, **Edit**, and QLC+ 4's **New…** and **Delete**. **New…**
opens the profile editor on an empty profile for a controller none of the
list describes; on OK it is saved in your own profile folder (as
*Manufacturer*-*Model*.qxi, asking before it replaces a file of that name)
and this universe uses it. **Delete** asks, then deletes the chosen
profile's file; a universe that used it has none.

**Several universes at once.** Ctrl-click (⌘-click on a Mac) universes —
in either view, patched or not — and right-click one of them:

- **Patch N Selected Universes to…** asks the protocol, the interface and
  the device, then the port to start from. The universes go onto the ports
  **in the order you clicked them**, not the order they are listed: the
  first one you picked on the starting port, the second on the next, and so
  on (a shift-click range counts in list order). Before anything changes it
  shows the whole plan to confirm. If there are more universes than ports,
  the ones that fit are patched and the rest are named and left as they
  were. A port another universe already sends to is skipped (one port, one
  universe) and the plan says whose it is; universes in the same selection
  can swap ports freely. Choose **Broadcast** to put them all on the
  interface with no target, or **Another address…** to number up from a
  port address you type. On a protocol without devices (a multi-universe
  USB widget) they go onto consecutive interfaces.
- **Unpatch N Selected Universes** removes the patch from every one of them
  at once.
- **Retarget N selected universes…** re-aims already-patched universes at
  one node on consecutive port addresses, also in clicked order.
- **Transmit mode of N selected universes** sets the mode of every
  selected Art-Net (Standard, Full, Partial) and sACN (Full, Partial)
  universe at once.

Each is one step for **Undo Patch Change**. The Fixture Manager's universe
rows open the same connection window (**Patch Output…**, or **Edit
connection…** on a patched one) and offer the same plural actions — see
[Patching a universe's output](fixture-manager.md#patching-a-universes-output).
(The Devices tab keeps all of this
to one row over the list — **By universe**, **Show unused…**, a one-line
"Right-click a row for what it can do" whose tooltip has the whole
explanation, the search status, **Undo Patch Change** and **Rescan** — so
the list and the output view get the window's height.) Going to the
Devices tab polls the network once (an Art-Net poll on every interface,
patched or not), so an unpatched node has a chance to answer; the app
opening on the tab doesn't, nor does a headless run: nothing leaves the
computer that you didn't ask for. **Rescan** polls whenever you press it. A full patch-change **undo**
(⌘Z, from either sub-tab) snapshots and restores the whole
patch state, not just the last single edit. Boards and nodes that aren't
plugged in keep their patch through it, and one unplugged since the change
goes back to waiting for its device, never onto another one.

qlcconsole also adds some patching fixes of its own: device discovery
places an ArtNet node it can't match by name, rather than on loopback, universe renumbering under live
controllers, rescan working on every plugin type, hardware lines no longer
silently filtered from the "heard on" liveness view, and manual
targets/ports/aliases that persist with the workspace.

An Art-Net node's row says **RDM** or **no RDM**, from the RDM bit the
node sends in every poll reply. Some nodes fill that byte with junk (the
CR041R's changes from reply to reply), so the row only changes once the
node has said the same thing five replies running, and a node whose
status keeps changing reads **no RDM** until it settles for a few minutes.
A node just heard reads **no RDM** until its first few replies agree.
A node that answers RDM discovery with its table of devices reads **RDM**
whatever its status byte says.

## Find and set up fixtures by RDM

RDM lets the console talk back to a fixture over its DMX cable: find what
is on a line, see what each unit is and where it is addressed, and set its
address, mode and label without climbing to its menu.

Right-click an Art-Net node, one of its ports, or a universe patched to an
output, and choose **Find RDM Devices…**. The window lists the node's ports
on the left (a port needs no universe patched to it) and the devices found
on the selected one on the right. **Find Devices** asks the line: the node
searches its own DMX line, and each unit found is read (maker and model,
label, address and the slots it uses, mode, firmware). Devices on another
node or port never mix into the list.

- **Identify** (the tick in the first column, or the button under the
  list) makes a unit flash or move so you can see which one it is.
  **Identify Off for All** stops every one; closing the window does too.
- Select a unit to change its **Label**, **Address** or **Mode**, then
  **Send to Device**. The table shows what the unit says afterwards, not
  what was asked: a unit that refuses (an address that would run past 512,
  a locked unit) says why in **Status**. Changing the mode changes the
  number of slots, and the overlaps are checked again.
- Units whose slots overlap are marked red, with whom they overlap.
- Select several and **Address Them** lays them out one after another from
  the address you give, each starting where the previous one ends.
- **In the Show** says how each unit stands against the patch: the
  fixture patched at its address (with a **?** until you confirm it with
  **This Is the Fixture at This Address**, which the show then remembers),
  **not patched**, or, for a unit the show knows that has since been moved,
  where the show has it, with **Set Device to the Show's Address** to send
  it back. A fixture patched in the show that does not answer is not
  flagged: most conventional and many LED fixtures have no RDM.

RDM works only in **Design**: in Operate the window shows the last
results and changes nothing. What can answer:

- **Art-Net nodes that do RDM.** Many cheap nodes only send DMX and find
  nothing (their row says **no RDM**). A node that speaks both Art-Net and
  sACN is searched over Art-Net even when the show sends it sACN; sACN
  itself carries no RDM.
- **An Enttec DMX USB Pro** (or a DMXking ultraDMX RDM Pro) on a wired
  line, through the universe patched to it. Searching a wired line pauses
  its DMX for a few seconds.
- **OLA**, as an Art-Net node, with RDM devices of its own or its dummy
  test devices.

## Patches follow the network

Art-Net, E1.31 (sACN) and OSC universes are patched to a **network**, not
to one computer's network card. A show built on one console opens on
another on the same show network — or on the same laptop after its address
changed — already patched, with every target and port as it was; nothing
needs re-patching.

When a show opens (and whenever a universe is waiting, every few seconds),
each such patch picks the interface that reaches its network:

1. For a **unicast** universe (a target address such as 172.18.2.60), the
   interface this computer would send to that address through — a network
   it is plugged into, or a route to it (a router, a VPN). The ordinary
   default route (home Wi-Fi out to the internet) doesn't count.
2. The very interface address it was saved with, if this computer has it.
3. Any interface on the **same network** — the one saved with the show
   (for example 172.18.2.0/24), or for shows saved before this, the network
   of the saved address (using the interface's own netmask, or /24 if that
   isn't known).

If several interfaces qualify, the first one in the interface list is used.
Devices shows the network each interface is on ("output, input · network
172.18.2.0/24").

**Away from the show network**, nothing is lost: universes whose network
isn't present are **kept, offline** — in Devices under a red row named
after the missing interface ("172.18.2.219 · not present — kept, will
reconnect"), "172.18.2.219 — not present" in the universe list, and one
line in the footer, however many there are ("Off the show's network
(172.18.2.0/24): 37 universes are waiting for it"; see
[One cause, one line](other-improvements.md#one-cause-one-line)). Nothing
is sent to them meanwhile. Saving writes them back exactly as they were.
When the network appears — the laptop joins the show VLAN, a cable goes in,
the VPN comes up — they reconnect by themselves within a few seconds. The
same holds for **inputs and feedback** patched to a device or interface
that isn't present, and for any patch whose plugin isn't installed on this
computer. Patching or unpatching an offline universe by hand works as
usual; **Unpatch…** (right-click it) drops a kept patch for good.
Selected, a kept universe's settings show its patch as saved (protocol,
Send To, universe on the node) with "Saved on 172.18.2.126 (not on this
computer)" and the interface it would send from here. Renaming it, its
slot, input or passthrough leave the patch exactly as saved; only an edit of
its output (protocol, Send To, universe on the node, interface, mode) patches
it again here, and first asks **Send from en0 · 192.168.20.157?** —
**Cancel** leaves it as saved. An edit that still sends to an IP marked
**Not connected** asks nothing: it stays kept, as edited.

Saved shows keep the interface address and line number older versions
read, plus the network they're on (a `Network` attribute older versions
ignore).

## Controllers and MIDI devices coming and going

A game controller (PS4, PS5 or Xbox pad) or a MIDI surface patched as a
universe's **input** stays patched to that **device**, not to a line
number. A Bluetooth pad switched off, asleep, out of range or flat, or a
USB one unplugged, can go and come back at any time — including after the
show was opened without it:

- **While it is away,** the universe's input is kept, with its input
  profile, its controller profile (the gamepad roles Quick focus, the
  follow spot and focus calls use) and its settings. **Connections ▸
  Devices** shows the device under its plugin, greyed: "input · not
  connected — kept, reconnects by itself", its universe under it. The
  notice line above the tabs says **Controller 'DualSense Wireless
  Controller' disconnected — universe 2** in amber (**not connected** when
  the show opened without it), and the readiness footer lists it until it
  is back. Saving keeps the patch exactly as it was.
  For a DualSense, DualShock 4 or Xbox pad the line has **How to
  Connect…**, and so does the footer's list (see
  [Pairing a controller over Bluetooth](#pairing-a-controller-over-bluetooth)).
- **When it comes back** — on whichever line it now appears — the input is
  patched to it again by itself, within a moment of the computer seeing it,
  and the notice says **Controller '…' connected — universe 2. It was gone
  for 30 s.**, then goes.
  Quick focus, the follow spot and focus calls carry on with it without a
  restart: Quick focus takes it back by itself and says **Controller back**
  (see [Controller or keyboard](lighting-studio.md#controller-or-keyboard)).
- **A pad's own auto-off** (an Xbox pad left idle switches itself off
  after about 15 minutes) is the same: said, kept, and back when you press
  its Xbox button. On a Mac this is seen whichever way the pad is read —
  through Apple's GameController framework (Xbox, DualShock 4, DualSense)
  or through IOKit — and, should the system not announce it, within a few
  seconds anyway.
- **Another desk's device is not news either.** A show written on another
  computer keeps that computer's controllers and boards. One **this
  computer has never had** is not missing here: no notice, no warning in the
  footer (a control surface is named there in grey), and **Connections ▸ Devices** says *another desk's or venue's —
  not used here, kept for it*. Its patch is saved unchanged, so
  the show works again where it came from. Once it has been connected here
  it is this computer's too, and said when it goes, as above (see
  [A board from another desk](control-surfaces.md#unplugged-boards)).
- **A quick drop is not news.** A pad that drops out and is back within
  a couple of seconds (Bluetooth waking, reconnecting) is not mentioned,
  once.
- **Two drops in ten minutes are.** The line reads **MIDI device 'X-Touch
  INT' dropped off USB twice in 2 minutes and is back — universe 3. Check
  its cable and the USB hub it is on.** in amber, even when the device is
  back. When another device went at the same moment, it names it: the two
  share a hub, or its cable. After the computer slept nothing is counted;
  every USB device goes then.
- **A board that is back but silent** is said ten seconds later: **'X-Touch
  INT' is back but has sent nothing since. Press a key on it…**, with the
  jobs it has. The readiness footer lists it until anything arrives from the
  board. A board nobody has touched says nothing either, so a key press is
  the test: if the warning stays, switch the board off and on again.
- **Two of the same pad** are told apart by their serial number, where the
  pad reports one.

The device is found by its name — maker, model and serial, as listed in
Connections — so another device that turns up on the same line is never
taken for it without asking. **Unpatch…** (right-click the greyed
universe) stops waiting for it.

### Pairing a controller over Bluetooth

**How to Connect…**, on the amber line that says a pad is not connected (or
click the readiness footer and pick the pad's line), opens the steps for that
pad on this computer. The bar at the top turns green when the pad is here; the
show carries on meanwhile. A pad **used on this computer before** only needs
its PS or Xbox button pressed. The first time, or after it was used with
something else:

| Pad | Get it ready | Then hold, until it flashes |
|---|---|---|
| **DualSense** | unplug it; hold **PS** until the white lights go out | **Create**, then **PS** too: the light bar flashes |
| **DualShock 4** | unplug it; hold **PS** until the light bar goes out | **Share** and **PS** together: the light bar flashes |
| **Xbox** | press the **Xbox button** to switch it on | the small **Pair button** on its top edge: the Xbox button flashes quickly |

Then **Open Bluetooth Settings** and pick the controller. If it won't pair,
plug it in with a USB cable that carries data. If a different pad turns up
than the one the show had, the window says so and offers **Use It**.

### One input, whichever controller is here

A show that travels meets a different pad at each place: an Xbox pad in
one room, a DualShock 4 in the next, a DualSense at home. A universe's
input can be bound to a **list of controllers** — any of them will do —
and whichever is switched on drives it.

- **Adding one.** When a game controller turns up that nothing uses, while
  a universe waits for one that isn't here, the notice line says so and
  offers **Use 'DUALSHOCK 4 Wireless Controller' for universe 2 (and
  remember it)**. One click: it drives universe 2 from then on, and is
  added to that universe's list, saved with the show. It gets the stock
  input profile for its kind of pad (Microsoft Xbox Controller, Sony
  DualShock 4, Sony DualSense). Nothing is ever taken without that click.
- **Which one is used.** The first controller in the list that is
  connected. With several switched on, the one higher in the list wins,
  and the notice says which: **Controller '…' in use — universe 2 (2 of 3
  in its list)**. When none is here the universe waits greyed, as above,
  and the notice says **none of its 3 controllers is connected**; any of
  them coming back is picked up by itself.
- **The list.** In **Connections ▸ Devices** each controller in the list
  is a row under its universe's input: "1. Xbox Wireless Controller · in
  use", "2. DUALSHOCK 4 … · connected — standing by", "3. DualSense … · not
  connected". Right-click one to **Move Up (preferred)**, **Move Down** or
  **Remove from universe 2**, or **Also Take Any Game Controller (last)**:
  the first pad of any make that no other universe has. Take the list down
  to one and the universe is an ordinary patch on that pad again. Patching
  the universe by hand to a device that isn't in its list replaces the list.
- **Each keeps its own settings.** Every controller in the list keeps its
  own input profile, controller profile and settings, and gets them back
  whenever it is the one in use.
- **The show works from any of them.** Quick focus, the follow spot, focus
  calls, Control Map bindings and Virtual Console inputs work whichever pad
  is live, and the panels, map and voice use its own names: "Cross" on the
  PlayStation pad, "A" on the Xbox one (see
  [On a PlayStation pad](focus-calls.md#on-a-playstation-pad)). Xbox,
  DualShock 4 and DualSense pads are all read into the same layout, so a
  binding made on one is the same button on the others. A pad whose
  controller profile lists its controls in another order is matched by
  each control's gamepad role (A, LB, the left stick…) onto the channels of
  the pad the list was made from; a control with no role stays on its own
  channel number, in the standard gamepad order. Nothing is added per
  control: the input path is as quick as before.
- **Older builds** open the first controller in the list, as an ordinary
  patch; a show with a single controller loads and saves exactly as before.

On a Mac, controllers are noticed coming and going over USB, Bluetooth and
Bluetooth LE, and after the Mac wakes. On Linux, a controller's joystick
device appearing or going is noticed, Bluetooth included, and an Xbox pad,
DualShock 4 or DualSense is read into the same layout as on a Mac (its
touchpad is a separate device there and is not read). MIDI devices
follow the same rules wherever the system reports them coming and going.

## Only transmit on the rig network

A laptop that is on some other network — a school's, a venue office's
Wi-Fi — must not put show traffic on it. Each show can say which networks
its output belongs on, its **rig networks**, and network output then goes
out only from this computer's interfaces on them.

Set them in **Settings ▸ Show Network**: **Networks** takes one
or more IPv4 networks, separated by commas (for example 172.18.0.0/20).
They are checked as you type — an address without its /size, or anything
that isn't an IPv4 network, is pointed out in red and the show keeps the
networks it had until it reads right — and they are saved with the show. A show that has none but
already has network patches offers the networks its patches were saved
with (the grey example in the box, and **Use These**); nothing is filled in
until you say so.

**Settings ▸ Network** draws the networks this computer is on: how many
universes go out on each, what is held, and, on a network that isn't the
show's, **Allow DMX on …** to add it ([Settings](settings.md#network)).

There too, **Send DMX on** has a tick for each connection of this computer,
its Ethernet and its Wi-Fi. All are on until you turn one off, and it is a
setting of this computer, not the show. With the Wi-Fi off, no show opened
here ever sends DMX on it, on whatever network that is. DMX goes out where
both agree: the connection is on, and it is on one of the show's networks.

Every Art-Net, E1.31 (sACN), OSC, WLED and DDP output is checked:

- An output whose interface — or, for a WLED, the interface this computer
  would reach the device through — is **not on a rig network, or is off,
  is held**:
  the patch is kept exactly as it is and saved unchanged, and nothing is
  sent. No unicast through the default route, no broadcast, no Art-Net
  polls or poll replies, no discovery on that interface either.
- A held output **resumes by itself** within a few seconds of this
  computer joining a rig network — the same check that reconnects an
  offline patch — and at once when its connection is turned on.
- **Loopback** (127.x.x.x) is never held, and outputs that aren't on a
  network (DMX USB, MIDI and the like) aren't looked at.
- A WLED named by a host name rather than an address can't be checked, so
  it is held in a show with rig networks.

The footer says so in red, beside the readiness chip: **"Output held — not
on the rig network (172.18.0.0/20). Connected: en0 10.4.12.7"** — the
show's networks and where this computer actually is. Hover it for each
universe and why; click it for the picture of what
goes where, with the way out. For a connection that is off it reads
**"Output held — Send DMX is off for its connection (Settings ▸ Network)"**,
and a click goes there. In Devices a held patch reads "held: … — kept,
resumes on the rig network".

**Send Anyway…** (in Settings ▸ Network) lets output go out
wherever this computer is, after asking, except on a connection that is off
under **Send DMX on**: turn that on instead. It lasts until qlcconsole quits or
another show is opened, is never saved, and the footer says "Transmitting
anyway" the whole time; the same button then reads **Check the Network Again**.

A show with **no rig networks** set transmits as it always did, with an
amber footer note suggesting you set them, on every connection that is on.

## When an output is in trouble

The Art-Net and E1.31 outputs say when where a universe goes stops working,
in three places: the **readiness footer** (one line per problem, with the
universes it hits: "Art-Net to 172.18.2.50: not reachable since 20:14
(universes 3 and 4)"; when nothing on a network answers, or this computer
isn't on it, [one line for all of them](other-improvements.md#one-cause-one-line)), the universe's **row in Connections** (in the wiring
tree the problem appended to Detail in red; By universe, the Output cell in
red with a ⚠; all of them in the tooltip), and the log. Each clears by itself once it is fixed.

| Message | What it means |
|---|---|
| **Art-Net to 172.18.2.50: not reachable since 20:14** (or **E1.31 to …**) | This computer can't send to that address: the interface is down or gone, there's no route, or the address doesn't answer on the network (nothing there). |
| **Art-Net node CR041R (172.18.2.10): stopped answering since 20:14** | A node this session has heard from has missed three polls in a row (about 9 s). Unplugged, powered off, or its cable/switch is down. |
| **Art-Net node CR041R (172.18.2.10), port 2 (0:0:1): DMX output short since 20:14** | The node reports a short on the DMX line of the port carrying this universe — a bad cable, connector or fixture on that run. |
| **Art-Net node …, port 2 (0:0:1): not outputting DMX since 20:14** | That port was outputting earlier and has stopped, though the console is still sending to it. |
| **OSC output has no target IP: nothing is sent. Set one in Connections** | An OSC output on a network interface has nowhere to send until it is given an IP. |
| **DMX USB … : not taking data since 20:14:05** | A DMX USB widget has refused every frame for a second or more: unplugged, or its driver gave up. It clears once frames have gone through for 3 seconds. |

They are judged, not echoed, so they don't flicker:

- **Can't send** shows once sends have failed for a second or more (a brief
  hiccup is ignored; a hard error such as a packet too big, at once) and
  clears only after sends have worked for **30 seconds** without a break —
  a node that isn't there can make sends "succeed" for a few seconds at a
  time, which is not the same as being back.
- **Stopped answering** needs three missed polls in a row and clears after
  replies to two in a row. Only nodes heard from at least once this session
  are watched: one powered down before the show started isn't flagged.
- **Port faults** need the same fault in two replies in a row and clear
  after 10 seconds of clean replies. "Not outputting" is only said of a
  port seen outputting earlier, so a node that never reports it isn't
  flagged.

On a **broadcast** universe, the nodes watched are those that output its
Art-Net universe; on a **unicast** one, the node at that address.

What the console sends for this: nothing new on a node's own subnet — the
Art-Net plugin already polls each interface it outputs on every 3 seconds
(ArtPoll, broadcast), and the answers are what's watched. A unicast target
on **another** subnet never hears that broadcast, so it gets one unicast
ArtPoll every 3 seconds as well. E1.31 has no reply from a receiver, so
for E1.31 only "can't send" is shown.

## Setting up a new Art-Net node

A node fresh out of the box usually isn't on your network yet: Art-Net
nodes ship on a **2.x.x.x** or **10.x.x.x** address, some on their maker's
own default (192.168.0.x, say), and one set to DHCP with no DHCP server
gives itself **169.254.x.x**. Connections lists such a node **amber**, with
what to do first in its detail — "on its factory Art-Net address, not this
network: set its IP" — instead of as a usable green node.

**Rescan** (Connections, or the patch grid's **Rescan Devices**) is what
finds one: on top of the usual poll to each interface's own broadcast
address, it sends one ArtPoll to the **limited broadcast**
(255.255.255.255) out of each interface — one small datagram per interface,
only when you press it. A node on a foreign address may ignore the usual
poll, but every network stack takes that one.

Whether its answer gets back depends on the node. If it answers to this
computer's address or to 255.255.255.255, it appears. If it answers to its
**own** network's broadcast (2.255.255.255) — as Art-Net 3 nodes do — the
operating system throws the answer away before any program sees it, and the
node can't appear until this computer has an address on that network too
(below).

To set its address: right-click the node → **Set Node IP Address…**. The
dialog shows the node (name, address, MAC, interface), and:

- **Fixed address** (IP, subnet mask, optionally a gateway), **DHCP** (if
  the node says it supports it) or **Factory default address**.
- **Ask the node** asks for its current settings and changes nothing.
- **Apply to node…** asks you to confirm — node, MAC, old and new
  settings, the interface it goes out of — and only then sends. It's sent
  **once**, as an ArtIpProg, to the node's **current** address. The node's
  answer (or "no answer within 3 s") is shown underneath. Anything patched
  to the old address stops reaching the node; re-point it afterwards.
- It won't send an address that's this computer's own, another node's, a
  network or broadcast address, or a broken mask.

**A node not on any of this computer's networks can't be sent to.** The
dialog says so and doesn't offer **Apply**. ArtIpProg has to go to the
node's own address, and it doesn't say which node it is for — broadcast, it
would re-address **every** node on the cable that accepts it — so the
console never broadcasts it. Instead, give this computer a temporary
address on the node's network. The dialog shows the exact command for the
interface the node was heard on, for example on a Mac:

    sudo ifconfig vlan0 alias 2.255.255.250 netmask 255.0.0.0

(Linux: `sudo ip addr add 2.255.255.250/8 dev vlan0`; Windows, as
administrator: `netsh interface ipv4 add address "Ethernet" 2.255.255.250
255.0.0.0`.) Then **Rescan**: the node answers, is no longer amber, and
**Set Node IP Address…** can send to it.
When it's done, remove the address (the dialog shows that command too) and
**Rescan** again to find the node at its new address.

Nothing about a node is ever changed without that confirmation; hearing a
node, Rescan and opening the dialog send nothing to it. Nodes set from a
front panel or a web page may ignore ArtIpProg — the dialog then says it
got no answer.

## OLA nodes

A computer running [OLA](https://www.openlighting.org/ola/) (olad, the Open
Lighting Architecture daemon, often a Raspberry Pi with USB DMX widgets on
it) is reached like any Art-Net or sACN node: send the universe to its
address. **The console checks that the node takes what it is sent.** Each
universe sent to an address (Art-Net to a node's IP, or sACN unicast) is
asked whether that address runs olad, on olad's web page (port 9090). When
it does, the node's patch is read and compared with what this show sends:

- an **input** on the node has to listen for exactly what the universe
  sends — the same Art-Net net:subnet:universe, or the same sACN universe;
- the OLA universe that input feeds has to have an **output** (a USB
  widget, a DMX port, another protocol), or nothing reaches the fixtures.

What doesn't match is said in three places: the footer (**N universe(s)
not taken by their OLA node**, one line each, with **Open OLA Page** to
patch it there), the universe's Output in **Connections** (in red with a
⚠; hover it for why), and under the connection's settings as you type an
address or a universe ("Nothing on OLA at 172.18.2.218 listens for Art-Net
0:0:5 (it listens for Art-Net 0:0:2, 0:0:3)"). When all is well the
settings say where it goes: "OLA universe 2 on 172.18.2.218 takes Art-Net
0:0:2 and sends it out on Dummy Port". When another source feeds the same
OLA universe, that is said too: OLA merges them (LTP unless set to HTP), so
whatever else sends there mixes in.

It only reads. Nothing is ever written to the node: patch it on its own OLA
page (Open OLA Page, or `http://<its address>:9090`). OLA's Art-Net input
listens on its universe's low four bits under the net and subnet in its
Art-Net settings, so sACN is the simpler match: OLA's sACN input listens on
the OLA universe's own number. Broadcast Art-Net and sACN multicast name no
node, so they aren't checked; send to the node's address to have it
checked. An address that isn't an OLA node is asked again every five
minutes (or at once when its patch or settings change); one that stops
answering is the output's own trouble, not a patch to fix.

## WLED output

A new output plugin for Wi-Fi LED controllers running WLED (lanterns,
strings, small pixel props). Each WLED device gets **one universe of its
own, aimed at its IP address** — add the fixture with the connection
"Network (WLED, JSON over Wi-Fi)" and patching does the rest, using the
WLED output rather than borrowing Art-Net.

- It sends WLED's own JSON state, not a DMX stream, and only **when the look
  actually changes**. A held look is sent once and then nothing more. This
  keeps Wi-Fi traffic small.
- **A snap is a snap.** A change goes to the device the moment the engine
  writes it, not on a send tick. A step (on or off, another effect, a
  change after the look stood still) goes with no WLED transition, so a
  WLED cuts with the DMX fixtures on the same GO: a few milliseconds after
  the Art-Net bytes leave, plus the Wi-Fi's own delay (about 40 ms on the
  office WLED).
- **A fade** goes as the show's own steps, at most about ten a second per
  device, each with a short WLED transition so they blend. That follows
  the cue's own time and curve, and a pause or a crossfade with another
  cue. The device is sent DMX levels, not the cue, so it never does the
  fade by itself.
- Only what changed goes. When the device's effect, palette and colours
  are already right, it is sent just its brightness. A change it can't
  show (it is dark before and after) waits a moment to go out with the
  brightness that usually follows it in the next frame.
- **Locate** on a WLED that runs an effect turns it Solid, in the Locate
  colour (white unless Settings ▸ Editing ▸ Locate Flash says otherwise), flashing on and
  off over whatever look is playing; afterwards the device is back on that
  look, or as it was if nothing plays. Locate from a right-click flashes it
  where you are: from the Show Tree, the cue you are building stays on
  stage (a held effect in its new colour comes back as it was).
- Every few seconds it checks in with each device. Any that **don't answer,
  or answer on weak Wi-Fi** (weaker than -75 dBm), are listed by fixture name
  in the [readiness footer](other-improvements.md#readiness-footer).
- While the Lighting Studio or the Rig Overview is showing a WLED fixture, it asks that device
  what its LEDs are actually showing and draws that — a **live view** of the
  real pixels. It stops asking when the view is closed.

**Is each WLED set up the way the show drives it?** Every 30 s (and a
moment after the show loads or a fixture changes) each WLED fixture's own
settings are read from the device (`/json/cfg`) and compared:

- Driven through **WLED's API**: it should not take realtime streams — an
  E1.31/Art-Net stream on its universe would take it over from the show.
- Driven by **Art-Net or sACN**: it has to listen for that protocol, on the
  universe its output sends, at its patched address, in the DMX mode its
  definition's mode needs (Effect (15ch) → WLED's *Effect*, Single DRGB →
  *Single DRGB*, Single RGB → *Single RGB*).
- Either way: it should drive as many LEDs as the show says the fixture has
  (its **LEDs**, or its heads). Setting the count is asked for on its own,
  with a warning ([Fixture Manager](fixture-manager.md)).

What does not match is listed in the footer ("N WLEDs not set up as this
show drives them") and on the fixture itself (a **WLED** row in the studio
inspector and Fixture Properties). **Fix on Device…**, in both places, shows
exactly what it would change on the device and writes it there only when you
agree, then reads it back.

Effects that the WLED device runs itself are picked in the look editor —
see [WLED effects](build.md#wled-effects).

### Backup lanterns

A WLED universe can drive **more than one device**: a backup lantern beside
the primary shows the same look, with nothing programmed twice. If the
primary dies mid-show, the backup carries on.

**To add one:** in **Connections** (or the Fixture Manager's universe
row), right-click the WLED universe → **WLED Devices / Backup Lanterns…**.
Click **Add Backup**, type its IP (the show's WLED fixture addresses are
offered as you type), and **OK**. The patch now reads "WLED → 172.18.2.50
+ 1 backup".

- Each device gets the **same state**, read from the same channels — or,
  for a backup that is a different kind of device, from its own
  **Address** and **Channels** (leave them on *As primary* otherwise).
- **Move Up** / **Move Down** reorder the list; the top one is the
  **primary**. It's the one older versions of the app send to, and the one
  whose address and channels the backups follow.
- **Remove** takes a backup off. OK stays off while something is wrong:
  an empty or malformed IP, a device listed twice, or a device another
  universe already sends to (a device follows one universe).
- The change is **one step for Undo Patch Change** in Connections, like any
  patch change.

Every device is handled separately. Each has its own request in flight and
its own idea of what it was last sent, so a device that is off or hanging
**never slows the others**. A device that comes back after not answering
(switched off and on, out of Wi-Fi range) is sent the whole look again
straight away, even if nothing changed meanwhile.

**Status:** the universe's row in Connections says "1 of 2 answering —
172.18.2.51 not answering" while one is down. The readiness footer lists
the silent device by name ("Lantern SL backup"), and the WLED output's info
in Connections lists every device with its own answer. The Lighting Studio
and Rig Overview show the live pixels of the **first device that
answers**, so a dead primary doesn't leave the picture dark.

In the show file the extra devices are saved as `outputIP2`, `outputIP3`…
(with `wledAddress2`/`wledChannels2`… only when a backup has its own) next
to the primary's `outputIP`. Older versions of the app ignore them and send
to the primary alone. Up to 16 devices per universe. A universe whose
network isn't present is kept offline with its whole device list and
reconnects with it; the network is chosen by the primary's address, so
keep the backups on the same network as the primary.

So far the WLED output has been checked against a stand-in that answers
like a WLED device, not yet against real WLED hardware on a show network —
try it on your own devices before relying on it for a show.

## DDP output

**DDP** (UDP port 4048) is WLED's own pixel protocol, also spoken by
xLights, ESPixelStick and Falcon controllers. The DDP output sends a WLED's
LEDs as **one run**: there are no universes on the device, so nothing to
number there, and a long string has no gaps. Add the WLED with the
connection **Network (WLED pixels, DDP)** and patching does the rest
([Fixture Manager](fixture-manager.md)): the string takes universes of its
own in the show, one after another, each sent through the DDP output to the
WLED's IP (**P** is D, **Target** the WLED).

- A universe's settings say where its channels go in the device's run:
  `outputIP`, and for a string over several universes `ddpOffset` (the byte
  on the device its first channel goes to: 0, 512, 1024…), `ddpAddress`
  and `ddpChannels` (which of its channels: from 1, as many as the string
  has there) and `ddpPixel` (3 RGB, 4 RGBW). Patching sets them; the
  footer says when they no longer match the fixture.
- The universes aimed at one device are put together as one frame, sent
  once every one of them has given it, in packets of whole LEDs (480 RGB or
  360 RGBW), the last one saying "show it now": the whole string changes
  at once. A universe that's late holds nothing up.
- A look that holds is sent again **once a second**, no more: Wi-Fi is
  spared, and the WLED doesn't time out back to its own effects.
- The rig network gate holds it like every other network output.
- DDP is one way: a device never answers on it, so its row in the tree
  says "sent by DDP, which doesn't answer back" rather than "not heard
  from", and it isn't counted as a silent node.

The DDP output is checked against a stand-in device here; try it on your
own WLED before relying on it for a show.

## Everything for a universe is on Devices

Select a universe on **Devices** (the tick on **By universe** lists them all)
and its settings are the pane beside the list: **Name**, **Slot** (Tour or
House), the protocol and interface, the input with its **Input Profile**
(**Edit…**, **New…** and **Delete** beside it work on the profile), **Feedback**, **Passthrough**.
A board with a Shift key (APC40 mkII, APC64, APC mini mk2, FaderPort 2,
LPD8s) has **Stop needs Shift** under its profile: on by default, it is this
board's own, saved with the show -- untick it on the APC64 and the APC40
stays guarded. A board that stops with two keys of its own (the PMJ's **Set
+ O**, the P1-M's **STOP + RECORD**, the MaizeDMX's **X10 + X9**) says so
there instead, with nothing to untick. Going into Operate with a board's
**Stop needs Shift** off, the footer says *APC64: STOP is one key.
Connections ▸ Devices ▸ APC64 ▸ Stop needs Shift* and that board's chip
blinks red for ten seconds; Operate goes on.
**Add Universe** and **Delete Universe…** are on any row's right-click,
**Undo Patch Change** and **Rescan** are above the list. The **Universes**
tab (Advanced, and Classic QLC+) is QLC+'s own page, kept for people who know
it: nothing is only there. The computer's audio input and output device, sample rate, channels and level meter are the **Audio** box at the bottom of the pane.

**Show control & sync ▸ Control surfaces** lists each board recognised as a
control surface (its name, universe, profile, and whether it has a feedback
line): the device and the universe it is patched to. What the board does
(its layout, its map, what each control does, triggers and jobs, options) is
set up in **Control ▸ Control Surfaces…**: the page on the right says so and
its **Control Surfaces…** button opens it. A MIDI or USB input patched with no profile is listed as *not set
up*: click it and choose or confirm its profile on the right. With no board
the row says so. Every branch of the list has a tooltip saying what it is,
and an empty one has a grey line saying why and what to do.

## Feedback to a control surface

Feedback is what the app sends back to a board so its lamps and motor
faders follow the show: a lit GO button, a fader that moves with the Grand
Master. It is an output line of the same device, patched on the universe
that has the board's input.

- **Patching the input pairs it for you.** Patch a MIDI or USB board as a
  universe's input and, when the same device has an output with the same
  name and that universe has no feedback yet, the app sets it and says so
  beside the toolbar: *Feedback goes back to* the device. Art-Net, sACN and
  OSC are never paired this way: they need an address.
- **By hand.** Right-click the board's interface line and choose **Patch a
  Universe Here (feedback)**, then the universe. Or right-click the universe
  and choose **Send Feedback To…** and the line. **Remove Feedback** takes it
  off again. Each is one step of **Undo Patch Change**.
- **From Control ▸ Control Surfaces….** The page of a patched controller with a
  profile (FaderPort, APC, PMJ, any surface) that has no feedback line says *Its
  lamps and faders get nothing back from the show*, and **Patch Feedback** pairs
  its own output in one click. A board with no single match opens Connections on its input instead.

The menu items appear only where they can act: the feedback item on a line
of a protocol that can send it, and **Send Feedback To…** on a universe that
has an input and no feedback yet.
