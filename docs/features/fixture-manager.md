# Fixture Manager

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

## Why

Stock QLC+'s Fixture Manager is a flat list, grouped only by universe. Its
"Fixture Groups" concept is a bare table you click cells in one at a time,
with no folders and no nested organization — fine for a handful of fixtures,
unworkable for a real rig with dozens of spatial groupings.

This fork turns the fixture tree into the single home for the whole patch —
fixtures, spatial groups, power distribution, universes — and gives fixture
groups two additions on top of QLC+'s: **folders**, so dozens of groups can
be organized hierarchically as well as in one list, and a fuller
**head-layout grid editor** with drag-and-drop placement, multi-cell
block moves, and reusable sub-group blocks.

These groups aren't just filing cabinets — they're the same spatial data
structure the Build tab's drag-and-drop **Targets** and the XY-pad /
EFX functions consume.

## Layout

![The Fixtures tab with fixture-group folders](../images/fixture-manager-groups.png)

The **Fixtures** tab is a tree on the left. Four sections are always there:

A show with no fixtures shows its first steps in the right-hand pane
instead of "Nothing selected": **Add to Inventory…**, **Add and Patch a
Fixture…** and **New from Template…**. **File ▸ New** opens on this tab.

1. **Fixture Groups** — present even with zero groups, so there's
   somewhere to right-click and create one. Groups nest under here by folder.
2. **Inventory** — fixtures that are in the show but not yet patched (see
   [Inventory](#inventory-design-the-rig-before-patching)), filed
   manufacturer → model → fixture, alphabetically, with a count on each
   folder. It stays even when empty, since it's where Add to inventory lives.
3. **Power** — power-distribution sources and circuits. Drag fixtures onto a
   circuit to put them on it; if that circuit is gone, a line under the tree
   says so and the fixtures stay where they were.
4. **Universes** — one folder per universe, pre-built so an empty universe
   shows up before anything is patched to it. Patched fixtures nest under
   whichever universe they're on.

Click a column header to sort by it, and again to turn the sort over. The
tab opens sorted that way next time, on this computer. It starts by address;
fixture groups, which have none, are then listed by name.

Two more appear at the very top **only when the show has the problem**:

- **Duplicate names (N)** (amber) — one row per name that more than one
  fixture has, its tooltip saying where each one is. Right-click →
  **"Number the Duplicates"**: the patched one keeps the name, the others
  become "name #2", "name #3"… Names are kept unique from now on; renaming
  to a taken name is refused, so this only turns up in older or merged shows.
- **Address clashes (N)** (red) — fixtures the show file puts on channels
  another fixture already uses. Stock QLC+ silently dropped the second one on
  load, taking every group, scene and cue that used it with it. Here it loads
  unpatched (it sends no DMX), is saved back exactly as it was, and waits
  here. Right-click → **"Patch the clashing fixtures..."** opens the Patch
  dialog with free channels proposed for each.

Selecting a fixture, group, universe, or power item swaps the right-hand pane
between an info browser, the group grid editor, the power view, or a
universe's address-usage grid. A fixture's info includes its **Connection**
(DMX, or Network with its IP), its **Definition** source (Included or Local,
below), and, for an unpatched one, "Unpatched — in the inventory".

Pick several fixtures, or a folder of them, and the pane says what they are
(*8 × SlimPAR Pro H USB. No address yet: they wait in the Inventory.*) with the
next steps as buttons, the same ones their right-click menu has: **Patch 8
Fixtures…**, **Place on the Plot** (or **Show on the Plot** once they are),
**New Fixture Group from Selection…** and **Fixture Properties…**.

**Renaming in the tree.** Select a fixture, a group, a group folder or a
universe and press **Return** (or **F2**), type the new name, and press
Return again; **Esc** keeps the old name. An empty name is ignored, and a
fixture name another fixture already has is refused (group names may
repeat). Double-clicking a group still opens its grid editor, and
double-clicking a fixture its properties; the group editor's Name field
follows a rename made in the tree.

## Inventory: design the rig before patching

Stock QLC+ won't let a fixture exist until it has a universe and an address.
This fork lets you start from the kit list instead: add what you have, place
and group it in the Lighting Studio, build looks on it, and only then give
it real addresses, guided by which node actually serves that part of the rig.

An unpatched fixture is a full member of the show — it can be placed on the
plot, mounted, grouped and used in looks, and the Lighting Studio shows what it
would do — it just sends no DMX until it's patched. The footer's "Not
ready" list names the unpatched fixtures a cue or function uses ("2
fixtures in cues have no address", with **Patch…**); one still waiting
unused in the inventory is not a finding. A Build-tab look warns when
any of its targets are unpatched.

### Adding to the inventory

- **"Add to inventory..."** (toolbar, or right-click the Inventory root)
  opens the Add Fixture dialog without a universe, address or channel count
  — the mode you pick is only what you expect to use, and can be changed
  when you patch. Quantity goes up to 999 at once, since staged fixtures
  take no channels. With the Inventory root selected, plain **Add** means
  add to the inventory too.
- Right-click a **model's folder** (or one staged fixture) →
  **"Add more X to inventory..."** opens Add already on that model and mode;
  on a manufacturer's folder, on that manufacturer.
- **⌘D** (or **⌘C** then **⌘V**) on a fixture anywhere in the tree adds
  one more like it to the inventory: the same definition, mode and
  settings, unpatched, named on ("Front" → "Front #2"). On a group it makes
  a copy of the group, the same fixtures laid out the same, in its folder.
  The whole duplicate is one undo step: **⌘Z** takes the copies away again,
  **⇧⌘Z** puts them back. A new group (**New Group…**) and a
  group's rename are one step each the same way, and so is
  [deleting](#deleting-fixtures-and-groups).
  The list stays where it was, with the same folders open; the copy is
  selected, and after an undo or redo the row it touched, scrolled into view
  only as far as needed.
  **Esc** lets go of the selection. The keys are the same in every list
  ([Edit keys](shortcuts.md#edit-keys-the-same-in-every-list)).
- **Operate locks the patch**, and so does Rehearsal. There the Fixtures and
  Connections tabs wear a lock, show a bar ("Operate: the patch is locked.
  Design to change it", or "Rehearsal: …") with a **Design** button (it asks
  for the show's PIN when that is ticked in Settings ▸ Operate & PIN), and every editing
  control is greyed with that sentence as its
  tooltip. Reading still works: search, the tree, Locate.
- **Lock** (0.7) keeps a finished patch from being changed by mistake, in
  Design too. Press **Lock** in the Fixtures toolbar, or at the top right of
  the Connections tab: both tabs wear a lock and a bar, "This show's
  connections and fixtures are locked. Unlock to change them". **Unlock** in
  the bar opens both again, and they stay open until you press **Lock**
  again. It asks for the show's PIN when one is set (Settings ▸ Operate & PIN).
  - Held: adding, removing, patching, renaming and grouping on the two tabs,
    every connection setting, imports that bring fixtures or connections, and
    the web page's connection settings. A change that starts on another tab
    (patching from the Lighting Studio, a fix in Show Review) asks
    **Unlock and Change** or **Cancel** first.
  - Not held: cues, looks and palettes, positions in the Lighting Studio,
    playback and live output, and a board that reconnects. On the two tabs,
    looking and checking still work: Fixture Properties, Test, Reset, Export,
    Locate, Rescan.
  - The lock is saved in the show file, so it goes with the show to another
    computer, and student handouts of a locked show are locked too. An older
    build opens the show without the lock.
- Adding is Design mode only, like Add Fixture.

### Patching: the Patch dialog

**"Patch Inventory…"** (on the Inventory root) or **"Patch…"** —
**"Patch N Fixtures…"** for several (staged fixtures, patched ones, or a mix;
a manufacturer/model folder stands for everything under it) — opens the **Patch** dialog. It
opens on a proposal, which you review and edit before anything changes:

![The Patch dialog, proposing addresses for the show's fixtures](../images/patch-dialog.png)

1. **How to place** the selected rows (into the free space, keeping their
   spacing, packed, one universe each).
2. **In what order** — by name, movers first then by kind, or as they hang.
3. **The proposal** — one row per fixture; edit any mode, universe or
   address.
4. **What Apply will do**, and any conflicts.
5. **Apply** — off while there are conflicts; the line beside it says why.

- One row per fixture: model, **Mode** (the mode decides the DMX
  footprint, so it's chosen here — a generic dimmer gets a channel count),
  channels, **Connection**, **Universe**, **Address**, **Via** (the node port
  that will feed it) and **Status** (ok / new universe / moves from U.A /
  CONFLICT). Conflicts are flagged live and Apply stays off while any remain.
- **A conflict names what is in the way**: "28 is used by Fountain 24 relay",
  a channel the venue reserves, or an address that runs past 512. **Use Next
  Free** beside Apply moves what is in conflict to the next address with room
  for it in the same universe; nothing is patched until Apply. To take the
  address itself, move or remove the fixture that has it first.
- A fixture that a scene sets channel-by-channel keeps its mode: the scene
  stores channel numbers, so another mode would put its values on the wrong
  channels.
  The universe is picked **by name** from a list of the show's universes in
  name order (numbers in names count as numbers, so U3 comes before U12),
  followed by **New universe N** for the ones a patch can open.
- **"Place by nearest node"** — a DMX fixture placed on the plot goes to the
  nearest network-node port (or wireless receiver) with room; a free port on
  that node claims a new universe, written onto the port when you Apply.
  It's only offered once nodes are placed on the plot (Lighting Studio).
  Everything else is packed into the first free channels, identical fixtures
  on contiguous addresses.
- **A universe on a node's port goes out to that node.** When you Apply,
  each universe that a node drawn on the plot carries, and that has no
  output yet, is sent to the node's **IP address** (Add Network Node ▸ its
  editor) as the node's protocol says: Art-Net unicast, or sACN unicast,
  on the interface of this computer whose network holds that address.
  That includes a universe whose fixtures don't move. The dialog's summary
  says so before you press Apply, in the protocol's numbering (*Outputs
  set: universe 2 → 10.0.0.7 (SL Node, Art-Net 0:0:1)*); for a node not
  heard on the network yet it says which of the node's ports should listen
  on that number. For a universe it can't send, it says why and *set it in
  Connections ▸ Devices*: a node with no IP; an IP that isn't a plain IPv4
  device address written as four numbers (not *10.0.7*, a name, or IPv6);
  the broadcast or network address of the interface's network; no
  interface here on the node's network; or a universe that two nodes on the
  plot carry (it goes to neither: give it to one). It is unicast only,
  never a broadcast and never a default: an output you set yourself is not
  changed, and a USB or wireless node is set by hand. In **Operate** the
  nodes get live values the moment you press Apply. **Undo** (⌘Z) takes
  the outputs away with the patch. The result is an ordinary output in
  **Connections ▸ Devices**, where you change it.
- A **Network** fixture gets a universe of its own at its IP (unicast);
  fixtures behind one IP share it. Its universe goes out by the same rules
  as a node's: to its IP, on the interface whose network holds it, and
  only for a plain IPv4 device address. A fixture with no IP, or one no
  interface here is on, gets no output (the summary says so: give it an IP
  or set the output in **Connections ▸ Devices**). If a node on the plot
  carries the same universe, the fixture's own IP wins and the summary
  says the node is on it too; a network fixture with no IP on a node's
  universe is reached through the node. A universe that already goes out
  on Art-Net or sACN is re-aimed at the fixture only when nothing else
  needs it: if it also feeds other fixtures or a node at another address,
  it is left (*Universe 1 also feeds 2 other fixtures: not re-aimed*);
  give the fixture its own universe. It is also left when its interface is
  down (the cable is out) or is a VPN.
- **Adding a network fixture** (Add Fixture, Connection: Network) puts it
  on a universe sent to its IP. If no output can be set there, it **stays
  where it is** and you are told why, for example *No network card here
  is on 10.0.5.20's network. Plug in the show network, or set the output
  in Connections ▸ Devices*. A device on a **routed subnet** (one this
  computer reaches only through a router, not on any of its own networks)
  is never reached automatically: set its output in **Connections ▸
  Devices** yourself.
- **"Place selected at universe / address … in order …"** puts the
  selected rows — or all of them — where you say, in one **addressing
  order**, the same every time: **by name** (numbers count as numbers, so
  B2 before B10), **movers first, then by kind** (movers, scanners, pixel
  bars, beam bars, washes, strobes, dimmers, effects, atmospherics — each
  by name), or **as they hang** (structure by structure, in their order
  along it). The table lists the rows in that order, and the choice is
  remembered.
  - **into the free space** (the default) addresses them one after another
    in that order, around whatever else is in the universe — so the
    addresses read in order, and the same group always lands the same way,
    wherever its fixtures were before. Any with no room are **flagged** — "no room in U06:
    needs 165 channels, the widest gap is 47" — and left where they were,
    and a bar under the table offers two ways on: **Carry on into the next
    universe** (the patch continues there, packed) or **Fit by changing
    modes** (the biggest fixtures step down to a smaller mode, one at a
    time, until everything fits — only to modes they can take; it says so
    if even their smallest modes don't fit);
  - **keeping their spacing** (move a block as is, gaps and all);
  - **packed together** (in the order too, first free channels from there,
    spilling into the next universe);
  - **one universe each, counting up** (the first row that universe, the
    next the one after, each at that address — a row of lanterns, a node's
    ports).
- **Mode** can be changed for any row, patched or not — to fit a group into
  a universe, say; Status reads **mode changes**, and Apply changes the
  fixture. A mode is shown disabled, with why, when the fixture can't take
  it: a scene sets its channels by number, or the mode has fewer heads than
  a fixture group lays out (a fixture in no group can change its head
  count).
- **Patch the others like [structure] → Match** — offered when the
  fixtures in the dialog hang on more than one structure (four towers, four
  step trusses). Pick one as the pattern: every fixture on the others takes
  the address of the fixture **in the same place** on the pattern — paired
  by where it hangs along the structure, not by name or the order it was
  added — in **its own structure's universe** (T-2's bars stay in T-2's
  universe, at T-1's addresses). Structures carrying a different number or
  kind of fixtures are paired as far as they go, and a note under the table
  says what could not be; one with nothing patched yet is left alone (it
  has no universe to keep). The pattern is taken as it is patched in the
  show, not as edited in the dialog. In the Lighting Studio, right-click a
  structure → **Patch Others Like This (N)…** opens this dialog already
  matched to it.
- **Re-plan** throws away your edits and proposes again. **Apply** patches
  and moves everything at once, all or nothing.

Moving an already-patched fixture is Design mode only. **Apply is one undo
step**: ⌘Z — on the Fixtures tab or in the Lighting Studio — puts every
fixture it moved back where it was, with the mode it had, and returns any
it patched from the inventory to it.

**Dropping on a universe.** Drag fixtures, or a fixture group, onto a
universe row: the Patch dialog opens with them packed into that universe,
for you to review and apply.

**Return to inventory.** Right-click patched fixtures → **"Return to
inventory..."** releases their universe and address but keeps everything
else — placement, groups, looks. They stop sending DMX until patched again.
Design mode only.

**Free universes first.** A fixture that needs a universe of its own — a
network fixture's IP (a WLED lantern), a free node port, a DMX overflow —
takes a **free** one before a new one: nothing patched on it, nothing patched
to its output, no node port carrying it. A run of free universes long enough
for all of them is preferred, so they land together; otherwise the free ones
in order, then new ones past the last. DMX fixtures are placed first, so a
lantern never takes the universe they pack into.

**Universes are named the show's way.** A universe a patch puts fixtures on
that is still called "Universe N" is named as the show names its universes:
the scheme is learned from the names it already has — "U17-US1-1",
"U65-US1-Tops" is a prefix, the universe's number padded the same way, then
what is on it — and what is on it is its fixtures' names ("Lantern #1" on
universe 81 becomes **U81-Lantern-1**; several fixtures, what their names
share). A show with no scheme gets just the label. A name somebody gave is
never changed.

### Network fixtures: one IP each

**Add Fixture's search** finds a model by any words of its maker and its
name, in any order (*mega american*), shows the matches open and says how
many there are. **Return** picks the first one, a second **Return** adds it.
A model you had picked is only added while the search still lists it.

**Add Fixture finds room.** If the fixtures you are adding outgrow the gap
the address is in (a higher **Amount**, a bigger mode, a wider **Gap**), the
address moves to the next free gap on that universe that takes all of them,
and a line beside it says so ("Moved to address 57: no room at 17 for 32
channels."). If no gap on the universe is big enough it says that and
leaves the address alone: pick another universe. An address you type is
never moved, and a fixture being edited keeps its own. A fixture type you
have just made in the Fixture Editor is in the list at once, without a
restart.

**Search online**, beside Add Fixture's search box, also lists fixtures from
the QLC+ fixture library and the Open Fixture Library that aren't on this
computer; picking one downloads and checks it, and the show keeps a copy. See
[Finding fixtures online](fixture-library.md).

A show has at most 1024 universes. Add Fixture refuses a fixture that would end
past the last one, with a message saying so: pick a lower universe or address.

Add Fixture's **Connection** is chosen per fixture:

- **DMX** — hangs off a node or a wireless receiver.
- **Network (ArtNet/sACN)** — the fixture is its own endpoint, sent Art-Net
  (or sACN) at its own IP. If the universe the dialog shows already reaches
  that IP (unicast to it, or broadcast on its network) it goes there as
  ever. If it doesn't, the dialog says so under Address ("U01-Office goes to
  172.18.2.10, not this IP: it goes on a universe sent to its IP, at this
  address"), and the fixture goes on the universe already sent to its IP,
  or one of its own sent there, **at the address you typed** (the device
  listens there; a batch takes it on each one's universe). Art-Net is sent
  to the IP; sACN is sent unicast (multicast off, to the receiver's IP). An
  Art-Net node already heard at that IP is sent on a Port-Address one of
  its ports listens to (0:0:15, say), not the universe's own number. One
  **Undo** takes the fixture and its universe back out; Fixture Properties
  does the same when the universe no longer reaches the IP.
- **Network (WLED, JSON over Wi-Fi)** — a WLED device, sent its look's state
  through WLED's own API (only when it changes), not Art-Net. Added this
  way, each WLED **gets a universe of its own**, sent to its IP through the
  WLED output, at once: the dialog greys Universe and Address and says
  "Gets a universe of its own, sent to its IP." A batch with counting-up IPs
  gets a universe each; a WLED whose IP already has its universe goes back
  on it. A universe that goes out as Art-Net, or carries other fixtures, is
  never changed. One **Undo** (Cmd/Ctrl+Z on the Fixtures tab) takes the
  fixture and its universe back out. The Patch dialog patches a staged WLED
  the same way, never borrowing an Art-Net universe. A WLED that's slow to answer or on weak Wi-Fi shows up in
  the footer by fixture name. A WLED split into segments gets the look on
  every segment, and an effect's **Reverse** turns each one round from its
  own way (see Sprinkle loops in [Lighting Studio](lighting-studio.md)).

**A WLED as its LEDs (Art-Net or sACN).** Pick a WLED definition (WLED
Lantern, WLED Effect Mode) with Connection **Network (ArtNet/sACN)** and the
Mode list also offers **Pixels (Multi RGB)** and **Pixels (Multi RGBW)**:
the WLED is patched as its LEDs, **one RGB (or RGBW) head per LED**, so
pixel effects, RGB Matrix and the pixel paths (Wand, Sprinkle loops, Free
string, a straight run) light each LED on this show's own timing. The
**LEDs** row is read from the device as soon as its IP is typed (**Read
from WLED** asks again; "Read from the WLED: 50 LEDs, RGB."), and it picks
RGBW when the device says its LEDs have white; a device that doesn't answer
leaves the count to type. A string of more than 170 LEDs (128 RGBW) takes
more than one universe, as WLED does: the first from its start address, as
many whole LEDs as fit up to channel 512, every next one from channel 1,
170 (128) LEDs each. The dialog says how many: "Gets 3 universes of its
own, one after another, sent to its IP as Art-Net." It gets them at once, a
run of free universes, each sent to its IP as Art-Net with consecutive
universe numbers; a universe carrying other fixtures, or sent to another
device, is never changed. One **Undo** takes it back out.

Then set the WLED itself with **Fix on Device…**: DMX mode Multi RGB (or
Multi RGBW), the start universe and address, Art-Net or E1.31, **Receive
realtime streams** on, every segment (not the main segment only), and a
realtime timeout of 2.5 s. The WLED's own brightness still scales what the
show sends, as its owner set it (often to keep a strip inside its power
supply); turn on **Fix on Device sets WLED pixels to full brightness** in
Settings ▸ Network and Fix on Device also turns on its **Force max
brightness**, so levels go out as sent (brighter, and more current). It reads the device first, shows the changes, and writes them on one
**Yes**, then reads them back.

**A WLED as its LEDs by DDP.** Connection **Network (WLED pixels, DDP)**
sends the LEDs by DDP, WLED's own pixel protocol, instead of Art-Net or
sACN. It is offered for a WLED model only, and its Mode list has only the
two **Pixels** modes (DDP carries LEDs, nothing else). DDP has no
universes: the LEDs go as **one run**, so the string has no gaps, the
device has no start universe or DMX mode to set, and a long string is one
stream. In the show it still takes universes of its own, one after another
from channel 1, a channel per byte with no gaps (300 RGB LEDs: 900
channels, two universes; the dialog says "Gets 2 universes of its own, one
after another, sent to its IP as DDP."). Each goes out through the **DDP**
output, aimed at the WLED's IP at the place in its run where that
universe's channels go. A frame goes once all of its universes have given
it, the last packet saying "show it now", so the string changes all at
once. A look that holds is sent again once a second, no more, so the WLED
doesn't time out back to its own effects and Wi-Fi is spared. **Fix on
Device…** only asks that it listens (**Receive realtime streams** on), that
its DMX start address is 1 (WLED moves what DDP sends by it), every
segment and the realtime timeout (full brightness only when Settings ▸
Network says so, as above). The footer finds one
whose universes don't go out through the DDP output ("is sent its LEDs by
DDP, but U03 goes out as Art-Net: it needs the DDP output"), or not at the
place in its run they hold; **Give It Its Own Universe** puts them right.
The **Patch dialog** does the same for one that isn't patched yet: it gives
it a run of free universes of its own from channel 1 (a run past 512
channels is no conflict there), says "universes 4-6 → 10.0.0.53 as DDP"
before Apply, and Apply aims each one out through the DDP output.
Changing a pixel WLED from Art-Net/sACN to DDP in Fixture Properties lays
it out again with no gaps and moves its universes to the DDP output.

**Which way to drive a WLED.** Use **Network (WLED, JSON over Wi-Fi)** when
the device should run its **own effects** (sent a look's state only when it
changes): little traffic, fine on Wi-Fi, but each LED is the device's to
work out. Use **Pixels** over Art-Net/sACN, or better by **DDP**, when the
show should light **each LED** itself, in step with the master timer and
every other fixture: a full frame for every LED, many times a second, so it
wants a good network (wired, or strong Wi-Fi). DDP is the simpler of the
two: nothing to number on the device, no gaps, and a held look is sent once
a second instead of every frame. A WLED receiving a stream **ignores its own effects** and
its API looks until the stream stops for the realtime timeout. So one
device is one or the other: adding the same IP the other way says so in the
dialog ("172.18.2.100 is already Sprinkles, driven through WLED's API ...
Use one of the two."), and Fix on Device then leaves Receive realtime
streams as it is, so it never flips between them.

**A WLED on a universe that doesn't reach it.** A WLED (by its own API) on a
universe that goes out as Art-Net or sACN, has no output, or is sent to
another IP never hears its looks. The footer says so by name: "WLED Test is
on U01-Office, which goes out as Art-Net: nothing reaches the WLED".
**Give It Its Own Universe** moves it to a universe of its own as above,
leaving the universe it was on as it was (one undo). A WLED patched as its
LEDs is the other way round: it hears only Art-Net or sACN. The footer finds
one whose universe goes out through the WLED output ("is patched as its
LEDs, but U03 goes out through WLED's API: it needs Art-Net or sACN"), has
no output, is sent to another IP, or spans universes that don't go out one
after another ("spans 3 universes, which go out as universes 20, 9, 22").
The same button gives it its own run of Art-Net universes. Changing a fixture to
WLED in Fixture Properties, or its IP or mode, does this by itself.

**An Art-Net or sACN fixture on a universe that doesn't reach it.** The
same for a network fixture moved by hand: the footer says "Fence is on
U01-Office, which is sent to 172.18.2.10, not to its IP 172.18.2.50" (or
"goes out as DMX USB", "has no output", "goes out on 10.0.0.0/24"), and
**Send to Its IP** puts it where it is heard, same address, one undo. A
universe sent to an Art-Net node on a Port-Address none of its ports
listens to is a footer line of its own, with **Send on Its Port**.

**A WLED string isn't aimed.** A string of LEDs run by a WLED (sent by
WLED's own API, or a WLED definition) isn't hung and pointed like a light,
so its **Fixture Properties** shows what a string has: its connection and
IP, its LEDs, its string length and its pixel path. The aiming rows are
hidden: Aim, Tilt in yoke, Beam, Masking, Orientation, Face, Tilt, the
symbol turn and the facing diagram (it has no Aim & Beam tab; its height
offset is on Place). Anything
already set in them is kept, not cleared. A WLED driving something that
pans or tilts is aimed as a light again.

**The WLED's LED count.** When the show says how many LEDs a WLED fixture
has (its **LEDs** in Fixture Properties, or its heads) and the device drives
a different number, the fixture's **WLED** row and the footer say so: "the
WLED drives 30 LEDs; this fixture has 50". **Fix on Device…** then asks on
its own, with a warning: a wrong count can leave LEDs dark, and the WLED
restarts its LED output to apply it (it is rebooted if it has to be), dark
for a few seconds. Only the count changes, never the LED type, colour order,
pins or Wi-Fi. While it works the row says what it is waiting on, then
"WLED (172.18.2.100) now drives 50 LEDs", or what went wrong. A WLED with
more than one LED output, or set up as a 2D matrix, is not changed: it says
to set those counts in the WLED's own settings. Writing to the device can't
be undone from here, and a Teaching show that holds real output refuses it.

**WLEDs found on the network.** Every WLED says it is there on the
network (mDNS), so there is no IP to type. The Fixture Manager looks every
minute and as it opens, and WLEDs the show doesn't have yet are listed at
the top of the **Inventory**, greyed, under **Found on the network**: "Staff
L — WLED (172.18.2.100) · 50 LEDs", with the WLED's own name. Select one to
see its address, network name, LED count, hardware address and version.
Right-click ▸ **Patch** makes it a WLED fixture (WLED Effect Mode, its
Effect mode, Network (WLED)) named after the device, with its IP, its LED
count and a universe of its own sent to it: one **Undo** takes it back out.
**Look for WLEDs Again** asks the network at once. While the show's rig
networks hold output elsewhere (Settings ▸ Show Network), only those networks are
asked.

A WLED is known by its hardware address, so one that comes back at another
IP (a new Wi-Fi lease) is still the same fixture: the footer says "WLED Test
is now at .105 (was 172.18.2.100)", and **Follow It** sends the fixture and
its universe there (one undo). A WLED in the show that isn't answering is
the footer's "not answering or on weak Wi-Fi" line.

**Set Up WLED.** Patching a WLED (Patch, Add Fixture, or the Inventory's
found WLEDs) sets the device up the way the show drives it, without asking,
and the footer says what was done ("Set up …", or "Reconfigured …" with what
it was taking before); setting a universe's WLED devices on Connections does
the same. What it changes: its **name** becomes the fixture's, and its network name to match
(Staff L → staff-l.local, from when it next starts); it stops **taking
brightness, colour, effect and palette from other WLEDs** and sending its
own (WLED sync: out of the box one WLED's button or app changes the others);
it stays **dark at power-on** until the show drives it; and, when the
fixture has a **Max draw** and its **LED supply** is known (Fixture Properties,
the voltage its LEDs run on: 5 V unless you change it, 12 V, 24 V), its brightness limit follows
them (the Max draw's watts at the circuit's voltage, over the LED supply's).
With the LED supply set to Not known nothing is guessed: the limit is left
as the WLED has it. Only what differs is written, then read back; a device
that does not answer is said in the footer, and set up when it is patched
again or with **Fix on Device…** once it answers. Its Wi-Fi, LED
type, pins and colour order are never changed. A WLED that drifts from this
later (renamed, sync turned back on, lit at power-on) is a **Fix on
Device…** finding in the footer like any other. A Teaching show that holds
real output writes nothing, and says why.

Adding a batch of network fixtures gives them **one IP each, counting up**
from the one you type (…60, …61, …62, carrying past .255), and the dialog
shows the range under the IP field — "One each: 172.18.2.60 to
172.18.2.63" — or says when there aren't enough addresses left.

### The patch list

The paperwork for the crew who hang, name and address the rig. Open it from
the menu bar's **Fixtures → Patch List…**, or the Lighting Studio's
**More → Print & Reports → Patch List…**.

![The patch list grouped by location, with the Group by, Show and Owner controls and the export and label buttons](../images/patch-list.png)

1. **Group by** — **Location** (the default, and remembered): what each
   fixture hangs on — "Truss FOH", "Bar Elec 1", "Tower SL", "Riser A",
   "Deck 2" (a fixture on a hanger is listed under the truss or tower the
   hanger is on); a fixture hung on nothing is listed under its fixture
   group (the first one that holds it); one in neither is **Not placed**,
   last. **Universe** (a heading per universe, the inventory last),
   **Type** (Moving Head, LED Bar (Pixels) …) or **None** (one list in
   universe and address order, the inventory last). Within a heading the
   fixtures are in universe and address order. Headings are in name order,
   numbers counted ("Truss 2" before "Truss 10").
2. **Show** — **All fixtures**, **Discrete fixtures** or **RGB Matrix &
   pixel fixtures**. A fixture is *pixel / matrix* when its definition's
   type is **LED Bar (Pixels)**, or its mode has **two or more heads with
   colour (RGB) channels of their own** — the bars, panels and strips an
   RGB Matrix draws across. Everything else (a single-cell par, a moving
   head, a dimmer, a hazer) is discrete.
3. **Owner** — anybody's, or only the **Tour**, **House** or **Rental**
   fixtures (see [Owner: Tour, House or Rental](venues.md#owner-tour-house-or-rental)).
4. The list: a row per fixture under its heading. Right-click a row (or
   several, or a heading for all of its rows) for **Print Label…** /
   **Print N Labels…**, **Print Labels for the List Shown…** and **Copy the
   List**.
5. **Save XLSX…** — the export (below). **Print…** sends the list shown
   straight to the system's print dialog (the same page as **Save PDF…**).
6. **Print Labels…** — labels for the rows selected, or for the list shown
   (below).

In **Connections**, right-click a universe and choose **Patch List for
U13…** to open this list with only the fixtures patched on that universe (a
line beside the filters says so, and **All Universes** shows them all again).

Right-click a row, or several, for its labels, **Copy the List**, and
[the menu lights have everywhere](#lights-and-groups): their properties,
groups, cues and patch. The list stays open beside the app and follows what
changes in the show.

What Show and Owner leave out is left out of the copy, the exports, the PDF
and the labels too, and they follow the grouping.

| Column | What it says |
|---|---|
| **Patch** | Universe (and its name) and the channels, one-based as the crew reads them: "1: Stage left · 12–23". A clashing fixture is listed where it asked to be, marked **clash**. A fixture with no address yet (still in the inventory) is highlighted, amber and italic: **— not patched**; point at it for why. Its label prints "—" for the address. |
| **Fixture** | Its name. |
| **Make / model** | From its definition. |
| **Mode** | The mode, and how many channels it takes when the name doesn't say: "18 Channel", "165ch", "Open + Fly (2 ch)". |
| **Connection** | DMX, or a network fixture's transport and the name its IP goes by ("WLED lantern-2"), or the IP when it has none ("WLED 172.18.2.50"). Point at it for the IP. |
| **Goes to** | Where its universe goes: the output and device ("Art-Net → CS1 (172.18.2.211) · port 1 · universe 0:0:0" — port is the socket on the node, universe its Art-Net address), or nothing; point at it for all of it when the column is narrow. |
| **Mounted on** | The same words as Fixture Properties: "Truss FOH · 8' 2" along", "Tower T2 · shelf 3", "free / on the floor". |
| **Owner** | Tour, House or Rental — only when some fixture in the show is not the tour's. |
| **Gel** | The fixture's gel, as a swatch and its colour value ("#1E50FF") — the **Colour** set in the Lighting Studio's [Fixture Properties](lighting-studio.md#fixture-properties). Only when some fixture in the show has one, so a rig of LED fixtures gets no empty column. For a fixed light (a par, a profile) it tells the crew what to cut and drop in. |

- **Save CSV…** / **Save XLSX…** — the list shown, in the order shown: the
  heading in a first column of its own (Location, Universe or Type; none
  when not grouped), then every column plus the fixture ID, the channel
  count, the first and last channel, X/Y/Z on the plot (in the plot's
  units), a note, the location, fixture group, type and kind (Discrete or
  Pixel / matrix), the owner when there is one, and the gel when some
  fixture has one. The PDF has a Gel column too, with the swatch. The XLSX is an Excel
  workbook (Numbers and Google Sheets open it), the header bold and frozen,
  numbers as numbers.
- **Save PDF…** — a landscape Letter page, a table per heading (per
  universe headed with where that universe goes), the header row repeated
  on each page. Addresses on a list that is not grouped by universe read
  "U3.001–012". The CSV and XLSX have a **DMX address** column that reads
  the same way. The same form is used in the Fixture Manager's clash note,
  the Patch dialog's "moves from" and Duplicate Structure's preview.
- **Copy** — the CSV on the clipboard, to paste straight into a sheet.

#### Labels

**Print Labels…** (or **Print Label…** on a right-click) makes a label to
stick on each fixture (or its case) and prints it, or saves it as a PDF.

![Fixture labels on 24 mm (1 in) tape: the stock, tape width, template and cut gap, and a preview of the first label](../images/patch-labels.png)

1. **Stock** — remembered for next time (table below). When a Brother
   PT-P710BT is on the Mac's USB, or installed as a printer, and you haven't
   chosen a stock before, the dialog opens on its preset, says **Brother
   PT-P710BT found**, and **Print…** goes to it. A stock you have chosen
   wins.
2. **Tape** — 12 mm (½ in) or 24 mm (1 in), for a tape stock.
3. **Label says** — the template, remembered: **`{name} D{address}`**
   unless you change it ("Spot 3 D101"); **Default** puts it back. The
   fields: `{name}`, `{address}`, `{universe}`, `{mode}`, `{location}`,
   `{owner}`, `{group}`. A field the label doesn't know is printed as
   typed.
4. **Cut gap** — blank tape between one label's text and the next, half at
   each end of a label, where it is cut (5/32 in unless changed).
5. The first label, as it prints.
6. **Print…** — the system's print dialog, set to the label's size, or on
   a Mac with the Brother stock straight to the P-touch;
   **Save PDF…** saves the same pages.

**The address:** `{address}` is the DMX start address, one-based —
"101". When the show patches fixtures in **more than one universe** it says
which first, as grandMA writes it: **U2.101**, the universe, a dot, the
address padded to three digits ("Spot 3 U2.101"; address 1 on universe 3 is
"U3.001"). A saved template with `D{address}` reads the same way. That is decided
over the whole show, not the fixtures you are labelling, so every label of
a show reads the same way. A fixture still in the inventory gets "—"; one in
an address clash, the address it asked for.

On tape the label is **one line**, as tall as the tape prints — 18 mm (¾ in) of a
24 mm (1 in) TZe tape, about 9 mm (⅜ in) of a 12 mm (½ in) one — and **as long as the longest
label's text** needs, with the cut gap — the same length for all of them,
1 to 6 in (25 to 150 mm); text longer than that is set smaller. On the sheets and the
roll the template's line is large and the mode, the universe's name, a
network fixture's transport and name, and where it hangs follow, smaller.
A line too long is set smaller, then cut short with "…"; nothing runs off
the edge.

| Stock | What it is |
|---|---|
| **Continuous tape** (the default) | Label-printer tape, 12 mm (½ in) or 24 mm (1 in): one label a page, the printer's driver cuts between them. |
| **Brother PT-P710BT** | The same tape (24 mm (1 in) unless changed). On a Mac **Print…** goes straight to the printer over USB or Bluetooth, and cuts after each label: Brother has no Mac driver for it, and it needs none ([Printing to a P-touch on a Mac](control-surfaces.md#printing-to-a-p-touch-on-a-mac)). On Windows and Linux **Print…** picks the PT-P710BT when it is installed (by its name or model, PT-P710BT or PT-P710). The dialog starts on this stock when the printer is there and nothing else was chosen before. |
| **Avery 5160** | US Letter sheets, 30 labels (3 across, 10 down), each 2⅝ × 1 in. Avery's 5260, 5960, 8160 and other "30 per sheet" labels are the same layout. |
| **62 mm roll** | A continuous 62 mm (2.4 in) roll (Brother DK-22205 and the like), one 62 × 29 mm (2.4 × 1.1 in) label a page; the printer cuts between them. |

and **which fixtures**: the list shown, or the rows selected (the default
when some are). The dialog says how many labels that is and, on tape, how
long each one is, on sheets how many sheets. Print a saved PDF at **100% /
actual size** — "fit to page" shrinks it and the labels no longer line up
with the sheet or the tape.

## The head-layout grid editor

![The head-layout grid: the Pars group, eight fixtures in a row with per-head labels](../images/fixture-manager-grid-editor.png)

Select a group to open it: a name field, an "Add Group as Block…" button,
and a grid of cells. Each occupied cell shows the fixture's icon, name, head
number, DMX address/universe, and a short tag for what that head actually
is — `[RGB]`, `[RGBW]`, `[Wheel]`, `[W]`, `[Amber]` — derived from its real
channel makeup.

### Populating the grid

- **Drag one or more fixtures** from the tree onto a cell — each fixture's
  heads place starting there, spreading rightward across the row.
- **Drag individual heads** — while the group editor is open, fixture rows
  in the source tree expand to show draggable per-head children, so you can
  place one head of a multi-head fixture without the rest.
- **The four arrow buttons** on the right edge open a fixture/head picker
  and place selections advancing in that direction from the current cell.
- **"Add Group as Block…"** pastes another whole group's layout in,
  anchored at the selected cell, preserving its relative positions.

### Moving things around

- Click-drag an occupied cell (or a multi-cell selection) to move a block; a
  wireframe preview shows the drop target and only accepts drops that don't
  collide with anything outside the moving set.
- Shift+click/drag extends a rectangular marquee selection; ⌘-click toggles
  one cell at a time.
- Right-click a cell for **Move “`<fixture>`” ▸ Up / Down / Left / Right**
  (every head of the fixture as a unit; with cells of several fixtures
  picked, **Move 3 Fixtures ▸**) or, on a pasted block, **Move Block ▸**. A
  way with something in it is greyed. **Remove Head from Group** is last. In
  between is [the menu lights have everywhere](#lights-and-groups).
- ⌘Z undoes the last edit (50-deep history).

## Fixture-group folders

A group's folder is just a `/`-separated path string (e.g. `Movers/Front`)
— there's no separate "folder" object, so an empty folder only exists as
long as at least one group references it.

Three ways to file a group into one:

1. **Right-click a folder (or the root) → "New Group..."** — the new group
   is filed there immediately; typing a never-before-seen path creates the
   folder.
2. **Move to Folder ▸** (right-click a group ▸ **Fixture Group “DS1” ▸**, or
   several ▸ **4 Groups ▸**) — pick
   **Fixture Groups (no folder)** or any folder in use, or **New Folder…**
   to name a new one; it is made inside the folder the groups are in (a
   `/` in the name nests it further).
3. **Drag and drop** a group onto a folder, onto another group (joins its
   folder), or onto empty space / the root (un-files it).

**Select ▸ All Similar** (right-click a fixture; **All Similar Groups** on a
group) picks out the rest of its kind, ready to group or file in one go. The
number after it is how many you will have:

- **A fixture**: every fixture of the same definition and mode in the rig.
  For one that is in a group, **All Similar in “DS1”** stays in that group,
  and **All in Fixture Group “DS1”** takes the whole of it.
- **A group**: every group in the same folder made of the same fixtures —
  as many of each kind — with as many heads. A truss's DS1t, DS2t, CS1t…
  tops are alike; its faces (DS1f…) and a "DS1t RGB" split (the same
  fixtures, only their RGB heads) are not. The grid shape is not
  compared.

Then **4 Groups ▸ Move to Folder ▸ New Folder…** files them together,
or **4 Groups ▸ New Fixture Group (Light Together)…** makes one group of
them, each as a block. Groups made from a selection start in the folder it was made in.
None of these are on the Undo (⌘Z) history, which covers the rig and the
patch; moving them back is the same menu.

Rename a folder the same way as any tree row: select it, press Return/F2, or
double-click, and type the new name. Every group in that folder — and every
group in a sub-folder underneath it — gets its path updated to match.

## Deleting fixtures and groups

**⌫**, the toolbar's **Delete…** and **Delete Fixture Group…** in any
right-click menu ask the same question: what goes, by name, and which cues
use it. Return is **Cancel**. Deleting a group leaves its fixtures in the
show; deleting a fixture takes it out of the show, its groups and its cues.

**⌘Z** brings it all back as it was, on Fixtures, in the Lighting Studio, in
the Show Tree or in Build: the address, the place on the plot and its aim,
the circuit, the groups, and what every scene, effect and cue held for it.
**⇧⌘Z** deletes it again. If something else has taken the address in the
meantime, the fixture comes back without one and the message says so. What
you changed since stays changed.

The number of a deleted fixture or group is never given to a new one, so a
cue that still names it lights nothing, not the next light you add.

## Creating a group

- **Right-click "Fixture Groups" or any folder → "New Group..."** — an empty
  group at your chosen grid size.
- **Select fixtures and/or groups → right-click → Group ▸ New Fixture Group
  (Light Together)…** (one group: **Fixture Group “DS1” ▸**, several:
  **3 Groups ▸**), or the toolbar's
  **Add Fixture to Group** arrow ▸ **New Fixture Group from Selection…** at
  the top — one group of the selection, a
  group per head type, or a group per head type for each fixture, previewed
  before any is made (below). Fixtures and groups picked together (⌘-click)
  make one group: each group a block, each fixture whole. The Lighting
  Studio's Plot Layers and Build ▸ Groups & fixtures offer the same item and
  open the same window, a mix of fixtures and groups too.

### New Fixture Group from Selection

One window for one group or many, from **New Fixture Group (Light
Together)…** on any right-click menu. Take eight bars, each with 16 RGB pixels and 4 white strobe
cells. It offers:

1. **One group with every head** — all 160 heads in one group, made just
   as the old one-click *Create Group from Selection* made it (below). On
   by default when the fixtures have one type of head, or when groups are
   selected.
2. **A group per head type, across all the fixtures** — "Bar · RGB pixels"
   (128 heads) and "Bar · White pixels" (32 heads). On by default when the
   fixtures have more than one type of head.
3. **A group per head type for each fixture** — "Bar 1 · RGB pixels",
   "Bar 1 · White pixels", "Bar 2 · RGB pixels"… 16 groups, filed in a
   folder named after the selection.

**One group.** How the heads are laid out depends on what is selected:

- **Groups selected** (with or without fixtures): with **Each group
  selected as a block, as it is laid out** ticked (the default), each
  group goes in keeping its own layout, one under the other, tagged as a
  [sub-group](#sub-groups-pasted-blocks-with-provenance) so it moves as a
  unit; fixtures selected as well go in a row below them (a head already
  in one of the groups isn't added twice). It's what **Add to Group** does
  into an empty group. Untick it to lay every fixture out afresh instead.
- **Fixtures placed in the Lighting Studio**: laid out from where they
  really stand, the way **Effects run across** says ([below](#effects-run-across)),
  with **"Close up the gaps"** (on by default: each keeps its place relative
  to the others, empty rows and columns dropped; off is the rig to scale).
- **Otherwise**: the heads fill a **Grid** row by row, the fixtures in
  their order on the 2D plot (top row first, left to right; ones not on
  the plot after, as picked). The grid is suggested from the plot (a row
  of fixtures per band of the plot), else a near-square of the head
  count; change it there, or resize the group later.

#### Effects run across

One setting on a fixture group says which way a chase, a wave or a matrix
goes over its lights. It is under the group's grid in the Fixture Manager,
and in this window:

| Effects run across | What an effect follows |
|---|---|
| **The stage, from the front** | where the lights are, as the audience sees them: left to right, and up |
| **The stage, from above** | where they are on the plan: left to right, and upstage |
| **This group's own grid** | the rows and columns you lay out here, wherever the lights are |

With either stage choice, effects keep up when a light moves on the plot. A
new group starts with the front or the plan, whichever its lights spread
over; a group from an earlier show keeps its own grid. A group made from an
older set, or from a cue layer of several groups, also shows **The stage, as
they ran before**: its effects look as they did. Pick another and that one
goes away.

#### Changing a group that cues use

**Taking lights out asks first** and names the cues: *This changes the lights
in 2 cues: Main · 1 Opener, Main · 2 Blues.* **Adding lights goes ahead and says so** at
the bottom of the window: *“Par 9” added to “SL”. It is in 12 cues, they
change too*, with **Undo**. Cues that use a group which keeps up with this
one are counted too. A group no cue uses changes without a word.

**What a head type is.** Fixture definitions don't name their heads'
types, so it is read from each head's channels: its colours ("RGB",
"RGBW", "White"; "Dimmer" for plain intensity) and whether it moves (pan
or tilt in the head, or on the fixture's body: "RGBW movers"). Two heads
are the same type when those match — whatever fixture model they are on,
so the RGB pixels of a bar and of a strip share "· RGB pixels" in option
2. Tick **Keep fixture models apart** to give each model its own group
instead. A head with no colour, intensity or movement is "Other". A
mover's head with only a dimmer (its colour on a wheel) is just
**Movers**. A head whose only colour is a colour wheel or colour-macro
channel — a mover's **colour ring** round the lens — is **Ring** on a
fixture that moves and **Colour macro** elsewhere, so a mover with a ring
as its own head makes a "· Movers" group and a "· Ring" group (see
[Colour rings](show-tree.md#colour-rings)).

**Strobe isn't a type.** A shutter or strobe channel doesn't make a head
a different type: the bars' white strobe cells are "White", and an RGB
head with its own strobe channel is still "RGB". Only colour, intensity
and movement count.

**Names.** Each group is named after what its fixtures' names share, less
a trailing number ("Bar 1"…"Bar 8" → "Bar"), and its head type; a group
per fixture takes the fixture's name. When every fixture in a group has
more than one head of its type, the type is called **pixels** ("Bar · RGB
pixels", "Bar · White pixels"); fixtures of one head of it keep the plain
type ("Par · RGB"), and movers stay movers ("Spot · RGBW movers") however
many heads they have. Type a **Name** to name them all after that
instead. Selecting only groups names them after the groups. Every name in
the list can be changed (double-click it) and any group unticked before
**Create**. A group that already exists with exactly the same heads is
shown as such: in options 2 and 3 it's left unticked; the one group of
option 1, asked for, is still made unless you untick it. **Folder** files
them all (empty: no folder).

**Layout of a group per type.** Fixtures placed in the Lighting Studio are
laid out where they stand, as for one group, each fixture's heads of that
type turned the way it is rigged. Fixtures that aren't placed get a row
each, one under the other, in their order on the 2D plot (a panel keeps
its own grid); fixtures of one head each fill a near-square instead.
Click a group in the list to see its layout.

### LED Layout

A pixel fixture's definition says how big its LED grid is (an XL-450:
15 × 5) but not which head sits in which cell. Many number their heads by
kind instead: the XL-450's 165-channel mode numbers its 45 RGB heads first
and its 30 white ones after, while the bar is built **RGB / W / RGB / W /
RGB**, a row of 15 each. The **LED layout** says where each head really is,
once per model and mode, and everything that draws or groups heads uses it.

**Where to find it.** Right-click a fixture — in the Fixture Manager, on the
Lighting Studio plot or its Plot layers tree, or in the Rig Overview — and choose
**LED Layout…**; or press **LED Layout…** at the top of **Fixture
Properties**. It is offered for fixtures with more than one head (greyed
for a single-head one), and it makes no group: it is the fixture's map, and
nothing else.

**What it shows.** The fixture as it is built: every cell of the grid, each
head in its cell with its number, coloured by its kind — a colour kind
(RGB, RGBW…) runs red to violet in head-number order, white heads are
white, amber amber, UV purple — so an RGB row reads as a rainbow and a
wrong order shows as a broken one. Empty cells are drawn too.

- **Rows, top to bottom** — type the kind of each row, `RGB, W, RGB, W, RGB`
  (or `RGB/W/RGB/W/RGB`, any case, "White" for W), then **Apply Rows**
  (or Return): each row fills with the next heads of its kind, in head
  order. A pattern that can't hold the heads says why ("RGB rows hold 60
  heads, it has 45"). A strip with no declared grid is one row; typing
  `RGB, W` makes it two rows of half the heads each.
- **Click a head, then another** to swap them, or **an empty cell** to move
  the head there. Click it again to let go.
- **Grid** — columns × rows; grow it to leave gaps (heads keep their
  cells; one that no longer fits takes the first free cell). Too small for
  the heads, the other side grows to fit.
- **Flip ↔ / Flip ↕** — mirror it (a bar seen from behind, or hung upside
  down). **Head Order** puts the heads back in number order, row by row.
- **▶ Preview Order** walks the heads 1, 2, 3… with a fading trail, on the
  grid and on the strip beside it (the heads in number order; click one to
  light it). Tick **Light the fixture too** to light each head on the real
  fixture as well, full and one at a time, to check the map against it; it
  goes back as it was when the preview stops or the dialog closes.

**Where it's kept.** **Save to Show** keeps it in the show (one layout per
make, model and mode, so every XL-450 in that mode shares it, and it
travels with the file). **Save as Default for This Model** also keeps it on
this computer, in the **HeadLayouts** folder of your user data folder
(beside **Fixtures**), one small file per model and mode: new shows, and
shows with no layout of their own for the model, use it. A show's own
layout always comes first; **Use Default** loads the default (or head
order) into the editor. Collect for Transfer copies a show's layouts out
as **HeadLayouts/**.

**What uses it.** Matrix effects' canvas (a loose XL-450 is a 15 × 5 grid
with white rows 2 and 4 — see [The white pixels](effects.md#the-white-pixels)), groups
made by head type, the Lighting Studio plot, the Rig Overview and Angled
views (pixel by pixel, and where each beam starts), and the light
footprints. An edit shows at once in all of them.

### Split by Head Type

Some fixtures mix head kinds — an XL-450 bar is rows of RGB and white
pixels; a bar patched as two fixtures (its RGB part and its white part)
does the same across a selection. **Split by Head Type…** makes one group
per kind ("FART-SR RGB", "FART-SR W"), each fixture's heads of that kind
laid out as a block turned the way it's rigged (a bar hanging down is a
column) and placed as on stage. The wizard shows the fixture's grid
coloured by kind with head numbers, lets you correct the head order (a row
pattern, or click two heads to swap), name each kind's group, and pick the
same From the front / From above / Close up the gaps choices. The grid is
the same editor as [LED Layout](#led-layout); the map you fix is kept in
the show, and — with **Also save as the default for this model**, ticked
to start with — as your default for the model.

It's in **Group ▸** for mixed fixtures, wherever they are right-clicked, and in
**Fixture Group “DS1” ▸** on a group's row. (In the Fixture Manager, option 2 of
[New Fixture Group from Selection](#new-fixture-group-from-selection) does the
same job.)

### Lay Out from the Stage

A group filled in head order — poured into a square, say — can be put
right in place: on a fixture group's row in the Lighting Studio's Plot layers
list, **Lay Out from the Stage…** opens the same dialog on *that* group,
keeping its name, and **Apply** re-lays it from where its fixtures stand.

### Group master

The group editor's **Group master** box gives the group an intensity
master: a fader on the Run tab (and one a Virtual Console slider can
take) that scales the group's dimmers as the Grand Master does everything.
See [Group masters](show-tree.md#group-masters).

## Where a group is used

Each light has a **Groups** column: how many groups it is in, Fixture Groups
and its Stage Group together. Point at the number for their names. The Patch
List has the same column (on screen, not in what it exports), and a light in
Build, in Plot Layers and in the Show Tree's Library shows the same names when
you point at it. On a touchscreen, **Group ▸ In 3 Groups ▸** is that list.

Each fixture-group row has a **Used** column: how many places in the show use
that group. A group nothing uses reads as a dim dash, which makes the
leftovers easy to find when you clean up a show.

A place is counted once, however many times it names the group:

- **Scenes**: a scene that holds the group, or a look scoped to it. A scene
  the Show Tree makes for its own layers is not counted; its layer is.
- **Effects**: an RGB Matrix on the group.
- **Show Tree cues**: a cue with a layer on the group, directly or through a
  group set it is in. Two layers of one cue on the group are one use.
- **Looks**: a look in a Looks section with a layer on it.
- **Old sets**: each group set from a show made before 0.7 that has it as a member.
- **Group master**: the group's own master, if it has one.
- **Control surface**: each fader or flash button a board has on the group.
- **Virtual Console**: each slider that is the group's master or an effect
  control on it.
- **Focus calls**: each call that names it.
- **In groups**: each group that holds it as a sub-group.
- **Stage Groups**: a Stage Group bound to it in the Studio (Seed or Adopt).

Hover the count for the list, by kind, with the first ten places and "and N
more"; **double-click the count** for the whole list in a small window. The
counts update as you edit the show; opening the tab does not walk the show
again unless something changed.

## Sub-groups: pasted blocks with provenance

When you paste one group's layout into another as a block (via "Add group as
block…" or **Group ▸ Add to Group**), every head that came along is tagged with the
source group's id. This is what lets the editor:

- **Color-code** the pasted block distinctly from the rest of the grid, so
  you can see at a glance which heads came from which source group.
- **Move the whole block as one unit** (right-click ▸ **Move Block ▸**), instead of
  dragging every head separately.
- **Rebuild a composite from its members** — re-pull each source group's
  *current* layout (even if it's since been edited) and re-block them side
  by side, ordered by their position on the 2D plot. Useful for a group like
  "all step fronts" assembled from several smaller per-step groups.

### Change Definition

Select fixtures of one type and right-click → **6 Fixtures ▸ Model & Mode in
This Show…**. It lists the type's other modes, and every other definition of
the same manufacturer that is a **drop-in**: every mode they use is there by name,
with the same channels in the same order. Addresses, names, groups and
everything programmed stay; only what the definition adds changes — a
mover's colour ring made a head of its own, say. A mode a scene could not
follow is left out, with the reason, and a mode with more channels asks where
to patch them. With several types selected the item is greyed. Undo it the same way (the old definition is a
drop-in for the new one).

**Fixtures ▸ Remap Fixtures…** is QLC+'s own tool, for a show of scenes and a
Virtual Console: it moves them to another set of lights, with new numbers, in
a new file. It can't be used on a show with cues, or with a hazard that has a named
spotter (or none): those name their lights by number, and would end up on the wrong
ones. It says so, and points here.

## Output rules

Some of a rig's "dimmers" are not lights in the show: the power relays
that feed the movers, the house, work and hall lights, backstage blues.
An Eos show patches them as plain dimmers; here they must not go out with
Blackout or the Grand Master, and a relay must switch, not fade. Others
must fire only in the show: lasers, foggers, flame relays, a curtain on
DMX.

Select fixtures (or a group — every member) and right-click →
**Output Rules…**. The same item is on a group or fixture in Build's
*Groups & fixtures* and in the Show Tree's Library. Five rules, any
together:

| Rule | What it does |
|------|--------------|
| **Ignore Blackout** | Blackout leaves it as it is: it keeps whatever the show gives it, live. It also holds through **Blind**, except on a laser or a hazard, a hazer included: Blind turns those off. A laser, a flame or a cannon goes off in Blackout all the same. A hazer goes off too, but the next GO runs it again with Blackout still on ([what wins](what-wins.md#a-hazer-that-ignores-blackout)). A curtain, drop or relay needs no tick: Blackout never moves one. |
| **Ignore the Grand Master** | The Grand Master does not dim it. |
| **Switch (relay)** | On at 50% and over, off below — never in between, never faded (a fade-in switches at once). The Grand Master cannot switch it off, and the power limiter never scales it. |
| **On when not in use** | At full whenever nothing in the show sets it. Anything that sets it — a cue, a slider, even to zero — wins; when that lets go, it is back at full. |
| **Show only** | Only a real run of the show drives it: a GO in **Operate**. Everywhere else it stays at its safe value — off, closed — while the plot still draws what it would do. |

**Show only**, in full. Building looks must never fire a laser, a fogger
or a flame relay. One rule decides it: **in Operate, a Show-only fixture
answers only to what was started, set or moved since Operate began** (and,
after an emergency stop, since the stop; after opening a show, since it
opened — over the web while in Operate too). So:

- **Held** (its output stays safe): everything in **Design** — the Show
  Tree's preview, **Solo**, the Workbench, a GO from the Run tab while you
  try a list out, effect previews, the Simple Desk — and **Blind** in
  either mode. In Operate the things that are not the show stay off it
  too: the Workbench (its **Play Live** too: a preview), **Locate** (greyed for it, as for a laser),
  Highlight, the programmer's flash, focus calls, **Quick Focus** and
  **Venue Focus**, Refine, a fixture test, a power measurement, editors'
  Test buttons (and the Show editor's Play, and what a Script under one
  starts) and the Scene editor's own output.
- **What counts as the show** in Operate: a GO from anywhere (the Run tab,
  the pad, the phone, QLab, a Stream Deck, the Show Tree, a VC cue list or
  a VC step button, the Show tab's Play), the cue's hits and effects; and,
  set or moved in Operate, a **Park** or a **Mark**; in Rehearsal, a
  **Simple Desk** channel too (your own hand on it, which is how you test a
  fogger before doors) or a Simple Desk **cue stack**. Not GOs, but the show too: VC buttons,
  sliders, the XY pad, a VC button's flash, a Control Map MIDI or OSC
  binding and the web page's function command — moved or pressed by you:
  a position or level the console sets itself (loading the show, a page
  change) is no move.
- **Control surfaces**: a motor fader's echo and an OSC surface re-sending
  its page send the value a fader already has — that is not a move, and
  drives nothing new.
- **One rule, every frame.** In Operate each Show-only channel is worked
  out from scratch every frame: it starts at its safe value, and only what
  counts now — started, set or moved in this session, after the fixture
  was patched where it is — is put on it. Nothing else adds anything, and
  nothing that stopped counting stays behind.
- **Automatic widgets wait to be armed.** Audio triggers and a VC Clock's
  schedule drive a Show-only fixture only once **you** have worked them in
  Operate: switched audio triggers on (a click, a key, an input, the web),
  touched the clock or played or reset it (a click, a key, MIDI/OSC, the
  web). Never their own first peak or schedule: a show opened straight
  into Operate has them all unarmed. What an audio bar does to a VC
  button, slider or cue list is the audio widget's, not a hand's or a GO's
  — armed or held with it.
- **Timecode** starts a Show (and, at a freeze, its section's linked cue
  list) that drives Show-only fixtures only if you armed **Follow timecode**
  in Operate. Saved on with the show, or switched on in Design, it plays
  them held: switch Follow off and on again in Operate to arm it. The same
  for a Show Tree cue list set to **Follow timecode**: its timecode GOs
  drive Show-only fixtures only once you switch Follow on (or touch it) in
  Operate. All Off disarms both.
- **Input passthrough** (a house desk merged into a universe) never
  reaches a Show-only channel.
- **Cues left running from Design hold Show-only fixtures until a GO in
  Operate.** A list you tried out in Design and left running keeps them
  safe after the switch until you GO on it (a GO on a running list makes it
  the show without restarting it). A Park, Mark or cue stack set in Design,
  or a VC slider or Simple Desk channel left up from Design, holds them
  until you set or move it again in Operate; parking another fixture does
  not wake it. A Park or Mark saved with the show is held when it opens,
  until you set it again.
- **A cue a Script started** keeps driving after the Script ends, for as
  long as the session lasts. A VC playback slider that restarts its cue by
  itself after a stop is held until you move it again.
- **When a cue lets go**, its Show-only fixtures go to safe at once: they
  never fade out of a cue (a stopped cue is no longer the show), and no
  channel keeps the cue's level — a fogger's fog channel included.
- **Stop All and Fade and stop** leave a Show-only head's **pan and tilt**
  (fine channels too) where they are, through the fade and after it, as
  the emergency stop does; its dimmer, colour and the rest go to safe.
- **Blind**: a GO in Blind is checked on screen; GO again after Blind to
  fire it. Leaving Blind in Operate starts afresh, as switching to Operate
  does. Going into Blind, the rig keeps the look from before it (as in
  QLC+) except the Show-only fixtures, which are sent to safe first; **All
  Off** and **Blackout** still reach the rig while in Blind.
- **Every send, not just the frame**: Blackout on and off, Blind on and
  off, All Off, Identify and any other output a plugin sends between two
  frames put a Show-only fixture at the same value the frame does — safe,
  or what the show's GO gives it. A preview never shows through, not even
  for an instant.
- **Moving, holding or unpatching an output** sends its Show-only fixtures
  safe first: an output re-patched to another line, aimed at another node
  or universe, held (Teaching mode, an interface off the rig network),
  unpatched, or its universe removed gets one last frame with them at safe
  before it stops — and it reaches the device, a USB interface or a WLED
  too — so a node that keeps its last frame never keeps a laser on. In
  Blind that frame has the rest of the rig as it was before Blind, never the
  preview. A held output comes back with what the show gives them now.
- **Show-only fixtures need a network output** in this version: Art-Net,
  sACN (E1.31) or WLED, aimed anywhere. A universe with one can't be patched to anything else (USB, MIDI, Loopback,
  OSC…), refused saying why, and one already there is held, its last frame
  sending the Show-only channels safe — because such an interface can be
  unplugged, swapped or rescanned and come back as another device. While it
  is held, its interface is kept for its lasers: every other universe on
  it is held too, and nothing else opens on it (remove that output to free
  it). Take the rule off and they all come back as before.
- **Sharing an address**: a fixture patched over a Show-only one cannot
  turn it on — **On when not in use** and **Ignore Blackout** do nothing on
  the shared channels. The Grand Master never scales a safe value (a gobo
  wheel's "open"), held or live.
- **Patched or moved mid-show** (by any number of channels, or its mode
  changed): whatever was driving the addresses it lands on — a cue stack, a
  fader, a Simple Desk channel, an effect, even its own GO from before the
  move — does not drive it there until you move or GO it again.
- **A last look** never holds a Show-only fixture.
- **Its safe value**: every intensity channel at 0 (a relay open, a laser
  or flame off); a laser's, fogger's, hazer's or plain dimmer's every
  channel at 0; anything else at its default (a gobo or colour wheel open).
  It is also what the channel goes back to when nothing drives it — never
  its definition's default (a laser's control mode).
- **Switching** to Operate starts it from safe: nothing a Design preview
  left on it comes out (nor when you give it the rule while in Operate).
  Back to Design, it is safe again at once.
- **Blackout always wins**: it puts a Show-only fixture at its safe value,
  even one marked Ignore Blackout. Ticking **Show only** unticks and greys
  **Ignore Blackout** in the dialog, and says why.
- **The emergency stop** (the pad's, the phone's or the laptop's **All
  Off**) cuts every Show-only fixture to its safe value at once, with no
  fade -- all but its **pan and tilt** (and their fine channels), which
  stay exactly where they were, in every frame, so a Show-only head never
  swings when you stop; its dimmer, colour and the rest go safe (the next
  GO, or a pan or tilt you move, drives the head again). It starts
  afresh, as switching to Operate does: **nothing from
  before the stop comes back**. A GO drives what it starts; a control
  drives once you move it again; an audio trigger or VC Clock once you
  switch it on or touch it again; timecode once you arm Follow again. A GO
  on another list does not bring back a fade-out, a stored level, a last
  look, a Park or a fader left up from before the stop. The Simple Desk lets go of the Show-only channels you
  had not moved since. The footer says **… held: emergency stop -- a GO or
  a control you move drives them again** until the next GO (what that GO
  does not drive stays held) or the next switch of mode.
  Every other fixture is then put at rest, as **Stop all** does: fog and
  haze off, effects stopped, gobos and colour wheels open, pan and tilt
  left where they are. Opening another show clears it.
- **With On when not in use**, Show only wins: nothing turns a laser or a
  flame on just because nothing else is using it.
- **The VC step button** in Operate steps only the show: the most recent
  list playing as the show — never a preview, an editor's Test or the
  Workbench — and a list inside another as that list (a chaser on a Show's
  timeline steps itself, as part of its Show). With none, it says so and
  does nothing. A VC cue list's crossfader is a GO on a list already
  running (it never starts one), and its step and cue changes are held by
  the double-GO guard as any GO is.
- **Move-in-black** never pre-sets a Show-only fixture: a laser's mode
  channel may be what turns it on.
- **Identify and Reset** (the plot's, and Fixture Properties' Find it row,
  the Fixtures tab's Reset) are refused for a Show-only fixture — and for
  any fixture patched over its addresses — in Design and Operate, as
  Locate is: greyed, saying why.
- **A Show-only fixture moved or patched mid-show** is held at its new
  address at once; a Simple Desk channel moved there for what was patched
  before holds it until you move that fader again.
- **A reset** (a universe cleared, a Simple Desk channel let go) leaves a
  Show-only channel at its safe value.
- **You can see it**: while it is held the footer says so in amber —
  **Lasers held: Design**, **Fog held: Blind**, **Flame L held: Design**,
  **3 Show-only fixtures held: Design** (click it for their Output Rules)
  — and the plot gives each an amber dashed outline and a pause badge
  beside its left edge, still drawing what it would do.

Teaching mode, which holds the network output, still holds it: a teaching
show fires nothing, Show only or not.

When **On when not in use** fixtures come on is the show's setting, in
**Settings ▸ Output**: **When you switch
to Operate** (a new show's, the safer choice: nothing switches on while you
patch) or **When the show opens**. With *When you switch to Operate* they
stay on if you go back to Design; opening another show waits for its own
Operate. The Grand Master does dim an *On when not in use* light unless it
also ignores the Grand Master.

With several fixtures whose rules differ, a rule some have and some not
shows partly ticked and is left as each has it — click it to set it for
all. **⌘Z** undoes the change (one rig undo step).

A fixture with rules has a small amber lightning badge on its icon in the
Fixture Manager, Build and the Library; hover it for the rules in words.

Which channels: *Ignore Blackout*, *Ignore the Grand Master* and *Show
only* cover all of the fixture's channels (Blackout already keeps the
non-intensity ones; this keeps the intensity ones too). *Switch* and *On
when not in use* cover its intensity channels — all of them if it has
none.

The rules are saved with the fixture, only when it has any, so a show
without them is unchanged; QLC+ and older qlcconsole builds skip them.

**Known limit:** the Show-only rule checks the kind of output, not where
it is aimed or what happens to it after. An Art-Net, sACN or WLED output
can be aimed at this computer — fine for a visualiser. But a universe
passed through to another (input passthrough), or received on this
computer by a Loopback or another program that sends it on to a USB
output, can still reach a laser that way, and nothing checks that chain.
Don't route a Show-only universe's channels through a passthrough or
Loopback chain to a USB interface.

## Behaves as

Every fixture says what it is on stage, which decides **when it may move**
and **what a stop does to it**. The **Behaves as** column in the Fixtures
list shows it for everything that is not a plain light (it appears once
the rig has one), and a letter on its icon: **M**, **1**, **S** or **H**
(a light has none). A guess is in grey italics; one you set is in plain
type.

| Behaves as | For | Moves when | A stop (Stop all, Fade and stop, the emergency stop) |
|---|---|---|---|
| **Light** | every light | anything plays it: a GO, a cue you pick, a preview, Locate | puts it at rest |
| **Machinery** | a curtain, a drape, a turntable, a winch, a flown piece | only a run: **GO**, **Back** or a jump, in Design or Operate | freezes it where it is until the next GO |
| **One-shot** | a kabuki drop, a dropping scrim | as Machinery; **Back never fires it again** — dropped stays dropped | holds its state |
| **Switch** | a relay, house or work lights on when not in use | as Machinery | holds its state |
| **Hazard — Burst** | flame, CO₂ jets, confetti, cannons, sparkulars, pyro | only a run, and only **while its spotter holds** (Hazard hold, or their phone) | off at once, disarmed |
| **Hazard — Running** | fog, haze, a Class 3R, 3B or 4 laser | only a run, once **the spotter has armed it**, until their **Hazard kill** | off at once, disarmed |

A hazard is never fired by an edit, a preview, Locate, a Virtual Console
slider or the Simple Desk: they say why in the status bar. See
[Hazards and arming](#hazards-and-arming).

**Picking a cue in Design holds them.** Click from cue to cue in the Show
Tree while you build and Machinery, One-shots and Switches stay where they
are on stage; the plot draws each one where the cue you picked puts it,
with an amber dashed outline and a **held** badge (a curtain gets its
**held while editing** mark). A GO from the Run moves them for real,
over the cue's fade. **Blind** changes only what is drawn.

**Only a deliberate command moves them.** A GO, a Virtual Console button or
fader, and the Simple Desk do. A preview, an editor's **Test**, the scene
editor's sliders, the programmer, **Highlight**, **Flash** and **Locate**
don't: the lights in the same scene follow, the curtain stays where it is. You set this once, on the fixture;
the scene only says where the curtain goes. Changing the curtain's own value
in a look the show is playing right now does move it, as **Edit Live** does.

**Solo isolates lights.** Neither **Solo** nor **Stop** takes the curtain
away: the plot and the Rig Overview go on drawing it where the cue in edit has
it. Test a scene that sets the curtain and they draw it there, with the
**held** badge, while the real one stays put.

**Where it is, in words.** A held curtain is in no cue's look, so the Run tab
says it on a line of its own: *Main drape: open, held since 1.0.1*. Rest the
mouse on the footer's stage chip, ask **Why is this on?**, or open the phone's
Run page for the same words. With no cue named, someone moved it by hand or
it is still moving.

**Before it moves.** When the next GO, or a cue you loaded, would move one,
**NEXT** says so first: *moves Main drape: open to closed*. A jump or a Back
puts it where the list would have it by then; *Back moves …* is on the
machinery line and on the Back button's hover.

**The guess.** Absent from the show file, it is worked out from the
definition (its maker and model too), the fixture's name and the plot
symbol, so a show from before this loads and plays as it did — apart
from hazards, which stay off until the spotter lets them fire. Names
are read as whole words: *Flame Red* (a gel), *Flameless candle*,
*Smokey Pink* and *Vegas Sign* are lights. A curtain (the Stage
Curtain definition, the **Curtain** plot symbol, or the fixture driving
a drape on the plot), a turntable, winch or hoist is Machinery; a kabuki
or a dropping scrim One-shot — but never a fixture that is a light by
its definition or its name (*Backdrop curtain wash*). A hazer or smoke
machine, a MagicFX effect, anything named for fog, haze, flame, CO₂,
confetti, cannons or sparks, and a laser of class 3R, 3B, 4, Unknown or
none given is a Hazard: **Burst** for flame, CO₂, confetti, sparks and pyro,
**Running** for fog, haze, smoke and lasers. A fixture with the **Switch
(relay)** or **On when not in use** output rule, or named a relay, is a
Switch; everything else a Light. Renaming a fixture can change its guess;
Show Review lists every guessed Hazard and Switch (**FIX-23**), and lists
one again when it changes.

**Setting it.** Open **Fixture Properties** (double-click the fixture)
and pick **Behaves as** — **Auto (…)** names the guess and goes back to
it. With several fixtures picked, it sets them all. Show Review lists
every fixture set to something other than its guess (**FIX-20**), so the
next person to run the show knows.

**A hazard by its definition.** A fixture's definition is what decides:
its **Hazard** tab, or its laser class. For such a fixture **Behaves as**
offers only the hazard it is, or the stricter one (a Running can be made
a Burst); the rest are greyed, with the reason under them. To make it a
light, edit the definition, or a copy of it. A show that had such a unit
set to **Light** opens with it as the hazard it is, and Show Review says
so (**FIX-21**).

**Lasers.** A laser's class comes from its label. Set it in the fixture
editor, on the **Hazard** tab (or **Physical**: it is the same setting).
An older US label that says **3a** (IIIa) is Class 3R here.
Class 1, 1M, 2 and 2M behave as a light; 3R, 3B, 4 and **Unknown** as a
hazard (Running). **A laser whose definition gives no class is a hazard
too**, and none of the bundled laser definitions gives one: each stays
dark until it is armed. **Laser class** in Fixture Properties can raise
one unit's class; a low one there does not make a laser a light.

#### Marking what is dangerous: the Hazard tab

In the fixture editor, **Hazard** says which of the fixture's channels can
make something come out, and at which values.

![The Hazard tab for a sky laser](../images/fixture-editor-hazard.png)

1. **This fixture is**: *Not a hazard*, *Hazard — Running* (a laser, fog,
   haze) or *Hazard — Burst* (flame, CO₂, confetti, sparks). For a laser
   set its **Laser class** from its label; with 3R or above, or none
   given, it can't be *Not a hazard*.
2. **Taken from**: the manual and page, or the label.
3. Each channel has a row with a suggestion; the reason is the tip on its
   name (the **Why** column in a wide window). Tick **Can cause output** for
   any channel that can make something come out, by itself or with the
   others: intensity, laser colour, strobe, macros, sound mode, a hazer's
   fan and smoke, a fogger's timer. Not a heater, a prism, pan or tilt.
4. The bar shows its values from 0 to 255. **Red** can cause output,
   **striped green** can't. Drag the end of a red range to move it; it
   catches on the channel's own ranges. Drag across a green stretch, or
   right-click and pick **Add Hazard Range**, for another one;
   right-click a red one for **Remove Hazard Range**. **At values** takes
   exact numbers: `10-255`, or `1-9, 20-255`.
5. **0** has its own block at the left: *0 off*, *0 on* or *0 ?*. Click it
   to answer. Only a definition that says so is suggested as off at 0:
   some lasers are not dark at 0.
6. **Confirm All** when you have checked them against the manual or the
   unit: with every channel outside its red ranges, nothing comes out.

A channel that isn't confirmed is locked at **every** value, one whose 0
is still *?* included. Changing a row, or the channel on its own tab, asks
for that one again. When a channel has no value that turns it off, the tab
says so in red: a stop sends 0, which may not be dark, so use the unit's
key switch. When 0 is not off but another value is, a stop, a kill and a
disarmed hazard send that value. A disarmed hazard is still held off on
all its channels, the green ones too.

A show carries its own copy of a definition that isn't bundled. When it
and this computer's copy differ, the stricter of the two counts. qlcconsole
0.6 can't read the tab; a show saved here tells it which of its fixtures
are hazards, but one patched new in 0.6 is known only by its laser class,
type or name.

### A curtain pulled by hand

Not every curtain has a motor. In **Fixture Properties**, under **Behaves
as: Machinery**, **Moved by** says who moves it: **A motor**, or **A person**
at one of the show's [crew stations](show-control.md#crew-calls) (*A person:
Fly rail*). **Crew Stations…** at the end of the list opens the tab where
they are named. Then:

- **The cue calls the move by itself.** The cue that opens the curtain puts
  *Main drape: pull open* on that station's phone and in the Run tab's
  **Calls** column, with nothing typed. Words you did type for the same
  station stay, with the move after them; if they name the curtain already,
  only yours are shown.
- **Before the GO**, NEXT says who is called: *calls Main drape: pull open
  (Fly rail)*. A sub-cue that moves it is called with its own number, so
  nobody pulls at the main cue: *WAIT for 1.1.2*.
- **After the GO** the Run tab says *Main drape: called open in 1.0.1*. It
  says *open, held since 1.0.1* only once somebody presses **Done**, on the
  crew phone or on the Run tab. **GO never waits for it.** The next cue that
  moves the curtain makes a new call, and a late Done for the old one counts
  for nothing.
- **The first cue that sets it always calls**, closed too: until then nobody
  knows where it is.

The plot and the Rig Overview draw the curtain where the cue wants it, done
or not. Who was called and who is done is not saved with the show. An older
version of the app opens the show and treats the curtain as a motor's. With
no crew station chosen only the Run tab calls it, and Show Review says so
(**FIX-31**).

**Check it.** In a show whose cue 2 opens a curtain:

1. In **Settings ▸ Crew & Phones ▸ Edit…** add **Fly rail**. In the curtain's
   Fixture Properties set **Moved by** to **A person: Fly rail**.
2. On the Run tab press **GO** for cue 1. *You should see:* NEXT says *calls
   Main drape: pull open (Fly rail)*.
3. Press **GO**. *You should see:* *Main drape: called open in 2*, and a
   button **Done: Main drape open**.
4. Press **Done: Main drape open**. *You should see:* *Main drape: open,
   held since 2*, and the button is gone.

### Park

**Park Here** holds a fixture exactly where it is now, over every cue, a
cue you pick, the emergency stop and the GO after it, until you
**Unpark** it. Right-click it — on the plot, in the Fixtures list, in
Build or the Show Tree — ▸ **Park Here** or **Unpark** (it parks everything
picked). A parked fixture
has a **P** beside it on the plot and on its icon, the Fixtures list says
**· Parked**, and the **Run** tab lists every parked fixture under
**Parked** (double-click one, or pick and **Unpark**; none picked unparks
all). Parks are saved with the show. A hazard parks **off**, whatever it
is doing — and stays off parked, whatever an older show saved for it.

**Check it.** In a show with a relay, a curtain or a hazer:

1. In Design, click a cue that switches the relay on. It stays off; the
   plot draws it on, with the held badge.
2. GO that cue from the Run. It switches on.
3. Right-click the relay → **Park Here**. GO the next cue that turns it
   off: it stays on. The Run tab lists it under **Parked**.
4. **Unpark** it there. The next GO drives it again.
5. GO a cue that sends the hazer, with nothing armed. It stays off; the
   footer says **Hazer skipped — not armed**.

## Hazards and arming

A hazard fires only when **the spotter** — or the laser safety officer —
lets it, on controls of their own, never the operator's GO. And then
**only at the level its cue sets**: nothing else ever reaches a hazard's
channels — not the Simple Desk (only [by hand, in Rehearsal, while it is
armed](other-improvements.md#hazards-on-the-simple-desk)), Edit Live, a Virtual Console slider, the
web page, input passthrough, an override hit, Focus or Highlight, the
programmer, a fixture sharing its address, or a function left running.
A cue that sets it to 0 puts it at 0. An effect on a hazard — an EFX,
an RGB matrix, an effect look, a chase inside the cue — never drives it
(Show Review notes it on the cue, **FIX-24**). Only a **run** fires one,
**step by step**: a step of the show's own lists that a **Run GO** brought
— GO, Back, a jump or Sub GO — or that the list went on to by itself after
one (an auto-follow). Every GO that goes through the show's GO is a Run
GO: the Run tab and the keys, the web page's **Run** GO, a pad, OSC or
MIDI GO through the controller map, a timecode or audio-bar GO, and a
Virtual Console cue list on a Show Tree list. A cue's **sub-cues** fire
only when that Run GO (its Sub GO, a jump, or the cue's GO for its first
sub-cue) brought them. Any other step never fires one, even on a list a GO
started: a Virtual Console button, the programmer's step, the chaser
editor's **Test**, a web widget, a start alone (the web's function
switch, the **startup function**, sub-cues started on their own), and
every step after a stop or a switch between Design and Operate until the
next GO — the footer says **CO2 jet skipped — fire it from Run**. A GO during
**Fade and stop** starts the list again and fires what it plays. Two kinds,
picked in **Behaves as**:

- **Hazard — Burst** (flame, CO₂ jets, confetti, cannons, sparkulars,
  pyro): the spotter's **deadman**, with a **standby call**:
  - **The call.** When the cue the next GO runs fires a Burst hazard, the
    Run tab's **Hazards** box shows the call to make, large, after a
    badge with its state word (**STANDBY** amber, **READY** yellow,
    **REFUSED** red, **CUT** grey): **Call: CO2
    jet spotter, standby — press and hold Hazard hold** (several named together); the
    footer chip says it short, **Call CO2 jet: STANDBY** (its tooltip has
    the full words; in a narrow window it shortens to **Hazards: CO2 jet
    STANDBY**, never leaving the footer). Call the spotter on standby.
  - **Ready.** The spotter presses **Hazard hold** after the call: the
    call reads **CO2 jet spotter READY — fires with the GO** (footer:
    **CO2 jet READY**).
  - **Not held until the call.** A Hold that was already down when the
    call appeared does not count — a button taped down never fires
    anything. The call reads **Hazard hold was down before the call — let
    go and press again** (REFUSED), and a GO then skips the hazard
    (**CO2 jet skipped — Hazard hold not pressed after its standby
    call**). Let go and press again: READY.
  - **For its cue, up to its Burst limit.** From the GO it fires while
    the Hold is held, for as long as the cue that fires it is live —
    including the cues after it that track it on, which still need the
    Hold. Letting go cuts it the same frame. A Burst goes out at its cue's
    level at once (no fade).
  - **Burst limit.** Each cue that fires a Burst has a **Burst limit**
    (Show Tree ▸ the cue ▸ **Timing**, 10 s unless set): once the hazard
    has been out that long in its span — the cue and the cues it tracks on
    into, counted together — it is cut, held or not: **CO2 jet cut at its
    10 s limit**, in the footer, the Run tab, the hazard log and the Board
    Log. It fires again only after its next standby call; **Spotter may
    resume** does not override it. The output itself holds the limit too,
    a quarter of a second later at most, if the computer is too busy to
    cut it on time. That backstop is one for every Burst: when the
    computer is more than a quarter second late, another Burst firing at
    the same time can go dark with it for a moment and come back without
    a new press once the computer catches up. Show Review warns (**FIX-25**) about a
    Burst that tracks on past its own cue.
  - **Let go mid-cue.** It stays off for the rest of that cue and the cues
    it tracks on into — **CO2 jet cut by its spotter — stays off until the
    next standby call** — unless the cue has **Spotter may resume** ticked
    ([Show Tree](show-tree.md#spotter-may-resume)): then a fresh press
    fires it again (a flame operator's repeated bursts). Off is the safe
    default.
  - **The end of its output** — a cue that sets it out, a stop, the
    emergency stop, a Kill — ends it: the Hold no longer matters, and the
    next standby call starts again.
  - **A press is for its own cue.** It counts only for the cue it was
    called for: a jump to another cue that fires the same hazard skips it
    until that cue is called. A **LOAD** that moves the call to another
    cue firing it keeps a spotter who is READY and still holding READY.
    A plain **Stop** of one list keeps a READY spotter READY while they
    keep holding: when the list is GO'd again and the call comes back, the
    press still counts. Any let-go — even a bounce of the button too quick
    to see — spends it: the next call needs a fresh press.
    **Fade and stop**, **Stop ALL**, **Hazard kill**, the emergency stop
    and every disarm clear it: the spotter lets go and presses again after
    the next call.
  - **Every spotter on its list.** Each hazard has a list of spotters
    ([Spotters](#spotters)) and fires only while **all** of them hold:
    every rule here — the call, REFUSED, the span, the cut — counts each
    of them. The call is answered (READY) only when each has pressed after
    it; any one of them down before it is REFUSED until they let go and
    press again; any one letting go cuts it. A cue that fires two hazards
    fires each only under its own list. Hazards that share this desk's
    **Hazard hold** share it: while it is held for one hazard in its cue,
    another the next cue calls cannot be readied — its call says **Hazard
    hold is in use for CO2 jet**, and the next GO skips it while the Hold
    is held.
  - A cue reached while the Hold is up **skips** it — **CO2 jet skipped
    — not held** — and a Hold that comes after fires nothing in that cue.
- **Hazard — Running** (fog, haze, Class 3R/3B/4 lasers): **Hazard arm**
  arms it with one press, and it stays armed; each cue reached while
  armed sends its own level (tracking and includes count, so a hazer a
  cue tracks on stays on), **following the cue's fade**: a haze cue with
  a 10 s fade fades in over 10 s, and a later cue that sets it lower fades
  it down. A very long fade down carries on through the cues after it
  until a step sets the hazard again (which starts from where the fade
  has got to). **Hazard kill** turns everything off at once and disarms, as a
  stop or a lost device do. A cue reached unarmed skips it (**Hazer skipped — not
  armed**); arming then fires nothing until the next cue is reached.

Every step closes what the step before let fire, at once; a GO in
**Blind** lets nothing fire, and a hazard that is on goes off as Blind
begins. A GO onto the cue that is already playing
(a re-GO) is no new step: the cue keeps what it was first reached with,
so a hold pressed since fires nothing until the next cue.

**In Design no hazard fires**, armed, held or neither. Cues, GO and Back
all work, and the rig views draw what each cue would do, marked **SAFE**;
the real units stay off and no spotter is called. The footer says
**Hazards: SAFE (Design)**. **Rehearsal** and **Operate** fire hazards for
real, and only as their spotters let them. **Going into Operate**, from
Design or from Rehearsal, turns off what is out and disarms everything:
each spotter arms again for the show.

**A hazard with nobody on its spotter list never fires**, in any mode. The
Board operator counts as somebody, and a hazard nobody was picked for is
the Board operator's. The rig views tag one **NO SPOTTER** in red and Show
Review lists it as an error (**FIX-22**).

**Disarmed, always:** every show opened, going into Operate, the emergency stop, **Stop ALL**
and **Fade and stop**, the computer going to sleep or waking, and the
spotter's device lost (unplugged, its patch gone, its role turned off).
A Hold still held through a disarm counts only once it is let go of and
pressed again. Letting go of the Hold and the Kill act straight from the
device's input, even when the app is busy. A **Park** wins (a parked
hazard stays off), and picking a cue or going back to Design takes back
what a run let fire.

**Once a hazard, a hazard.** A fixture guessed a Hazard stays one when
its guess changes (renamed "CO2 jet" to "DS Jet", say): it is set to its
kind by hand and the hazard log says so. Only setting **Behaves as** to
something else by hand makes it a light again (logged, and listed in
Show Review), and only when its definition no longer says it is one. A
laser given a class of 3R or more, a scenery or a symbol change re-reads
every guess at once.

**Where to see it.** The footer's **Hazards** chip, whenever the show has
one: **SAFE** (nothing can come out), **ARMED** (a Running one every spotter on its list has
armed; with one of two it says *waiting for SR spotter*, neither SAFE nor ARMED), **HOLD DOWN** (the Hold is
down), **ACTIVE** (coming out now) or **LOCKED OUT**, with the standby call, a cut, and what the last cue skipped; its
tooltip lists each hazard and the last events, and a click opens
**Settings ▸ Hazards ▸ Edit…** (who spots what). The **Run** tab's **Hazards**
box shows the call in bold over a line per hazard with its kind, the
spotters it needs when it is not the Board operator's alone, and its state (**ACTIVE**,
**STANDBY**, **READY**, **REFUSED**, **CUT**, **HOLD DOWN**, **ARMED**,
**SAFE**, or **NO SPOTTER**, which never fires; with who has armed and whom it waits for). One the last
cue left out says **SKIPPED** and why until the next GO (*Didn't fire in cue 12: Board operator wasn't
holding*), never a green SAFE. With no **Hazard hold** button set on this computer the call says so, and
where to set one, in place of asking you to press it; with one, it names the key (*Hazard hold (TOUCH,
X-Touch One)*). Above them, a chip
per spotter through the run: **SAFE** (their phone is here), **ARMED**,
**ACTIVE**, **NO PHONE** (not joined yet), and **DROPPED** in red once a
phone that was here has gone. What the next cue can't fire yet, and whom it
waits for, is said before you press GO. The words and their colors are the same
in the footer: green only ever means nothing can come out, yellow is cleared to
fire, amber is press and hold now, and red is coming out now or refused. In the **Show Tree**, a cue and a
layer that fire a hazard carry a red **H** and its spotters' names, or
**H no spotter**: it never fires; hover for the reason. Opening a show whose cues fire hazards says
how many stay off until the spotter lets them. Show Review errors when
cues set a hazard that nobody can let fire: no spotter on its list, or
the Board operator on it and no Hazard hold (for a Burst) or Hazard arm
(for a Running one) set on this computer (**FIX-22**), and lists every
hazard with its kind (**FIX-23**). Its buttons: **Spotters…** (Settings
▸ Hazards ▸ Edit…) and **Hazard Buttons…** (this computer's keys).

**On the rig.** The Rig Overview, the Lighting Studio's planes and the plot
draw each hazard with its state, so you can see it without reading a list:

- **Normal** — idle: nothing special is drawn.
- **Yellow ring** — ready, and **the next cue fires it**: a Burst whose Hazard
  hold was pressed after its standby call and is still held (READY), or a
  Running hazard that is armed, and the cue GO plays next sets it above off.
  A Burst held down before the call (REFUSED) or cut by its spotter is not
  yellow. This is "as we approach the cue".
- **Red ring** — **firing**: its output is live now (the Run tab says ACTIVE).
- **Dashed green ring, SAFE, preview only** — in **Design**: the cue you
  picked or played, or the look you have open, sets it above off. Its light
  or effect is drawn as a still picture, and the real unit stays off.
- **Dashed gray outline, SKIPPED** — in **Rehearsal**: its cue fired but its
  spotters had not cleared it, or hazards are locked out, so nothing came
  out. In Operate only what really comes out is drawn.
- **Dashed green ring, DRY RUN, nothing comes out** — its cue is up and its
  spotters cleared it, but it is on a dry run (below): the effect is drawn
  moving, as it would look, and the real unit stays off.
- **NO SPOTTER, never fires**, in red — nobody is on its spotter list, in
  any mode.

On the plot a hazard keeps its ring and tag while it is hidden behind its
structure's blue count; hiding its layer hides them.

While a hazard is out its effect is drawn too: a **Burst** (CO₂, flame,
confetti) throws a plume of particles along the fixture's aim in the angled
view, and opens rings from it in the flat views and the plot; a **Running**
hazard (haze, fog) shows a soft haze. They stop the moment the output does,
and nothing is drawn or polled while the view is hidden. The Rig Overview's
**Show ▸ Fixture Names** writes every fixture's name beside it (off, only the
selected ones are named); it is remembered. The plot's names are **Show ▸
Fixture Labels**.

**The log.** Every call, ready, refusal, cut, resume, fire, skip, arm,
kill and disarm is kept, with its
time, in the hazard log: the footer chip's tooltip shows the last ones,
a Teaching show's GO log has every one, and with `qlcconsole --log -d 1`
each is a `hazard:` line in `~/qlcconsole.log`.

**Dry or Live.** Some hazards cost money every time (confetti, CO₂), so a
hazard can go through a rehearsal without coming out. On a **dry run** its
cue, its standby call and its spotters all work as they do in the show, the
rig views draw it tagged **DRY RUN**, and the real unit stays off. **Live**
means it comes out, once every spotter on its list has cleared it: Live never
stands in for a spotter.

| Mode | Burst (confetti, CO₂, flame, sparks) | Running (laser, haze, fog) |
|---|---|---|
| Design | dry, always | dry, always |
| Rehearsal | starts dry | starts Live |
| Operate | starts Live | starts Live |

**Dry or Live** at the top of the Run tab's hazards column says what each one
does now, ticked (**CO2 jet: Dry Run, Nothing Comes Out**), and under it
switches it for the moment, in Rehearsal or Operate: **Switch CO2 jet to Fire
for Real…** asks first, **Switch CO2 jet to Dry Run** takes it off at once. The cue that is up when you switch to real doesn't
fire it, and neither does a Hazard hold pressed for the dry run: it fires from
the next cue that sets it, on a new press. What it starts as comes back
whenever the mode changes. On the Simple Desk a hazard on a dry run stays
locked.

Spotters who armed for the dry run stay armed. The question names them, so you
can tell them first, and their phones say **FIRES FOR REAL** as soon as you
switch (and buzz, on phones that let a web page do that).

Two alerts stay up as long as they are true, on the Run tab, in the footer and
(for their own hazards) on the spotters' phones: **FIRES FOR REAL: CO2 jet**,
solid red, when a hazard that would start dry is Live in Rehearsal, and **DRY
RUN: CO2 jet** when one is dry in Operate, where the audience would miss it.
The hazard log says what a dry run would have done: *CO2 jet DRY RUN: would
have fired at 255, nothing came out*. An older version of qlcconsole doesn't
know about dry runs: there a cleared hazard fires in Rehearsal too.

**The lockout.** **Lock Out Hazards** at the top of the Run tab's right-hand column is the
master switch at the board. Every hazard goes off at once, and nothing arms,
holds or fires one, from a cue, a phone, a board or the Simple Desk, until
somebody presses **LOCKED OUT: Unlock** here. After a Hazard kill anyone can
arm again; after a lockout they can't. The footer says **Hazards: LOCKED
OUT**. It stays on when qlcconsole is closed and opened again, on this
computer, for any show. Unlocked, every hazard is disarmed: arm it on purpose.
It stops what qlcconsole sends. It is no substitute for a laser's own key,
the gas valve or the power switch when somebody works on the unit.

**The controls** are four of this computer's desk roles — **Hazard
hold**, **Hazard arm**, **Hazard kill** and **Hazard lockout** — on the **Hazards** tab of
**Control ▸ Control Surfaces…** (**Set Up ▸ Set Up Hazard Buttons…** in the
Run tab's hazards column opens it on that tab). The tab is always there, with or without a hazard in the show.
Each is learned with **Learn…**: the Hold by **pressing a button, holding
it about a second and letting go**; the others with a press. Limits:

- never the control of **GO**, **Back**, a **STOP** (the desk's, or the
  show's own GO, Back or emergency stop) or another hazard role (the Hold
  on the Kill's button would lose the Kill);
- never a computer key;
- the Hold, the Arm and the Lockout only on a device plugged into this computer (USB,
  a MIDI cable): an input over the network or the air (OSC, Art-Net,
  sACN, the web, an ENTTEC Wing, a CoreMIDI network session, Bluetooth
  MIDI) never says it was lost. A spotter's phone is the one network
  hold, because it says it is still there four times a second and lets
  go when it stops ([Spotters on phones](#spotters-on-phones)). The Kill
  may be anything;
- the Hold must be a **momentary button**: a fader, knob or encoder, a
  tap too short, or a latching / toggle button (one that does not let go
  when the hand does) is refused.

They may share a device with the operator's GO, but the setup says so: a
device of the spotter's own, away from the operator's hands, is better.
Hazard kill works even while a Learn or Identify is open. Show Review
warns when cues fire hazards and no Hazard kill is set. One set for the
show; a hold per hazard, or per group of hazards, is a spotter's phone
(below).

### Spotters

**Who must hold each hazard is the show's**, set in one place: **Settings
▸ Hazards ▸ Edit…**. The footer's **Hazards** chip, the Run tab's
**Spotters…** button, **Edit Spotters…** in Fixture Properties, Show
Review's FIX-22 and **Open the Show's Spotters…** in Control Surfaces all open
it. (Control ▸ Control Surfaces… keeps only **this computer's keys**: which control is
Hazard hold, arm and kill.)

- **Spotters**: the people, a row each. **Board operator** is always
  there: whoever runs this computer, holding with its **Hazard hold** key
  and arming with its **Hazard arm** key. Type a name (**SL pyro**,
  **LSO**) and press **Add** (or Return: the window stays open) for each
  person who holds from their phone, up to 15. A row shows **their
  hazards**: **+ Hazard** gives them another, a hazard's **✕** takes it
  off. Then whether their phone is here, their **QR**, **Rename** (or click
  the name and type; it keeps their hazards and their phone) and
  **Remove**, which takes them off every hazard's list.
- **Hazards**: each hazard with a chip per spotter.
  A ticked chip reads **✓ SL pyro**: that spotter is on its list. **Every
  spotter ticked must hold it** (a Burst) **or have armed it** (a
  Running hazard) — tick the Board operator alone and their key is all it
  needs; tick the Board operator, SL pyro and SR pyro and all three must
  press after the call, and any one letting go cuts it. The line under
  the chips says it in words (**Fires while all hold: Board operator and
  SL pyro**). A hazard with nobody ticked says **NO SPOTTER: never fires, in any mode**
  — and it never does. The two sections are the same lists seen from
  either side.
- **Operate** and **Rehearsal**, a line for each on every hazard. **Live**
  or **Dry** is what it starts as in that mode (Design is always dry), and
  the chips beside it are who must clear it there. Rehearsal is **Same as
  Operate** until you press **Different for Rehearsal…** and tick its own
  list; **Same as Operate** puts it back. Dry or Live can be switched for the
  moment on the Run tab; who must clear it can't. Going from one mode to the
  other disarms everyone when any hazard's lists differ, and the cue that is
  up never lights because fewer have to clear it now. Show Review warns when
  Rehearsal needs fewer people than Operate or a Burst is Live there, and
  shows an error when a hazard is Dry in Operate or has nobody in Rehearsal.
  An older build (0.6) uses Operate's list in both modes and has no Dry.
- **Arm Once** or **Must Hold**, on each hazard that isn't a Burst.
  **Arm Once** is what each one starts on, a laser and haze too: every
  spotter arms, and each GO that fires it turns it on. With **Must Hold**
  every spotter arms and also holds as the GO goes. The moment any one
  lets go, or a phone is lost, it is off, and it stays off until the next
  GO that fires it, whoever presses again. A Burst always needs the hold,
  so it has no choice here. With the Board operator on the list of one set
  to Must Hold, this computer needs a Hazard hold key as well as Hazard
  arm (Show Review says so). It is saved with the show; an older build
  (0.6) doesn't know it and takes such a hazard as Arm Once.
- **When it was last sent today**: point at the line under a hazard's
  chips. **Last sent 7:02 PM in 1.2.1 Chorus (Rehearsal), cleared by
  SL-SP1 and SL-SP2** means a frame with it on left this computer then;
  whether the unit lit is for someone's eyes to say. Blind, a Blackout or a
  universe with no output is not sent. A later cue that left it out is said
  beside it, with why. It is there after a restart the same day, and starts
  again the next day or when the unit is patched somewhere else.
- **Cues that fire hazards, and whom they need**: each cue that sets a
  hazard, and the spotters it needs — every one on the lists of the
  hazards it fires. Never typed per cue; the cue's own **Timing** page
  in the Show Tree says it too (**Needs**).
- Changes apply on **OK**. A rename keeps every hold. Anything that
  changes who holds what — a spotter added or removed, a chip ticked or
  cleared — disarms every hazard: a spotter still holding lets go and
  presses again.
- Running the show (Operate), the tab opens to read only: spotters change
  in Design.

Every hazard starts on the **Board operator** alone, as every show did
before 0.5.3. A show saved before this keeps what it had: each spotter
name becomes a spotter of the show with that one hazard on their list,
and a hazard left on *Hazard hold (this desk)* is the Board operator's.
The show is saved both ways: a qlcconsole before this reads a list of one
as that spotter, and a list of several as one name no spotter has
(**All of: Board operator + SL pyro**), which it never fires on its
desk's Hazard hold alone.

**Older versions and hazards.** qlcconsole 0.5.0 to 0.5.2 have **no
hazard arming at all**: they play every hazard (pyro, CO₂, flame, haze, a
laser) on its cue, with no hold, no arm and no spotter. A show where any
hazard has spotters other than the Board operator alone (a phone, an LSO,
a mix, or nobody) is saved in a form those versions refuse to open (they
say they can't read the file). The first save that does this says *Older
qlcconsole versions can't open this show: it has hazards that need their
spotters*; saving it as a .qxw (the file type for QLC+ 4) says every time
that QLC+ 4 can't open it either; Show Review notes it under FIX-22. **A
show whose hazards are all on the Board operator alone still opens in 0.5.0
to 0.5.2 — and its hazards fire there on their cues, ungated:** its first
Save of a session says *qlcconsole 0.5.2 and older open this show and play
its hazards on their cues with no hold or arm* (for a .qxw: *QLC+ 4 and
qlcconsole 0.5.2 and older …*), and Show Review notes it under FIX-22
when cues fire the hazards. Giving such a hazard a spotter besides the
Board operator keeps older versions out — and here it then also needs
that spotter's hold or arm.
Don't run a show with hazards on a qlcconsole before 0.5.3. A
show that needs a newer qlcconsole than this one says which version to use
when you try to open it, before the open show is cleared.

**Their status on a board.** Each spotter can have a pad on an APC mini mk2,
an APC40 mkII or a Launchpad that shows their state (NO PHONE, SAFE, STANDBY,
READY, REFUSED, ACTIVE, CUT, ARMED) in a word, a colour and a blink, for the
operator and the crew to read at a glance; on an iCON P1-M its touchscreen's
green page says each spotter's name over their state word. **Control ▸ Control
Surfaces… ▸ Put the Spotters on This Board** places them; the pads are lamps only and never
hold, arm or kill ([Spotter status on a board](control-surfaces.md#spotter-status-on-a-board)).

### What a hazard's fixture carries

**The definition says what a kind of fixture is, once, for every unit of
it.** Four CO₂ jets of one model are one definition: mark it on the Fixture
Editor's **Hazard** tab ([Marking what is dangerous](#marking-what-is-dangerous-the-hazard-tab)).
There is no list of types to keep in the show.

**Hazard types from an older show.** Up to 0.6, **Settings ▸ Hazards ▸ Edit…**
had a list of **Hazard types**: a kind, a Burst limit, a laser safety
officer (LSO), a clearance and notes for each kind of fixture. The list is
gone, but nothing it said is. A show that has some keeps every one, working
as it did, until you move it:

1. Open **Show Review**. **FIX-29** has one line for each old type, saying
   what it holds.
2. Press **Fix** on it. Every fixture of that type, here and at every venue,
   is given what the type said as its own, and the type is gone. Every
   hazard is disarmed. **Undo** brings the type back.

Nothing gets less protected: a fixture that was a hazard stays one, a unit
whose definition or name says Burst goes back to needing a hold, and the
shorter Burst limit and the farther clearance win. It is done one line at a
time, never by **Fix All Safe**.

**What one hazard needs beyond its definition** is set in **Fixture
Properties ▸ Hazard limits ▸ Edit Limits…** (pick several fixtures to set
them together; what they differ on reads *mixed* and stays until you change
it), and is said on its row in **Settings ▸ Hazards ▸ Edit…**:

- **Burst limit** (a Burst): the longest it stays out in one span. It cuts
  **sooner** than the cue's own Burst limit, never later: a cue set to 0.6 s
  still cuts at 0.6 s under a fixture's 30 s. **The cue's** leaves it to the
  cue.
- **Needs a laser safety officer (LSO)** (a Running one): it fires only with
  a spotter **besides the Board operator** on its list, who arms it too.
  Without one its row says *Never fires until then*, and Show Review errors
  (FIX-22).
- **Keep clear**: how far everyone keeps clear when it fires, typed in the
  units of **Settings ▸ Appearance ▸ Units**; and **Notes** (permit, protective gear,
  fuel). Both are for the crew to read and stop nothing.

**OK** sets them at once, as one step **Undo** takes back; Cancel in Fixture
Properties does not. A changed limit or LSO disarms every hazard. A longer
limit, none, or no LSO where one was needed asks the show's PIN when there is
one (and Undo never loosens one in such a show). In Design only. A venue's
own copy of a house fixture follows, and keeps a stricter limit of its own
until you let it go here.

They go with the fixture (a duplicate, a paste, an import, a remap) and go
when it is deleted. **Clear Kept Protections…** on its row there
lets go of the limit and the LSO together, with the same PIN.

**The order**, for each unit: the definition decides, and its own **Behaves
as** in Fixture Properties can only make it more hazardous; for a definition
that says nothing, **Behaves as**, then an older show's type, then what its
type and name suggest (the guess).

### Spotters on phones: one tick

**Settings ▸ Hazards ▸ Edit…** has one tick above the spotters,
**Spotters use their phones**. It replaces the three places the phone path
used to cross (web access, who can reach it, the PIN):

- **No PIN, no tick.** Ticking it with no PIN asks for one there and then
  (**Set PIN…**, 4 to 8 digits); decline, and the box stays off and says
  why. A show whose spotters are on phones with no PIN is refused, not
  just warned: the console will not apply it, the phone page says **NO PIN
  SET** and holds nothing, and Show Review's FIX-22 is an error.
- **It works at once**, no Apply needed: the tick turns on **web access
  with this show** (if it is off), reachable from the **show network only
  whenever this computer is on it**, and from every network only while it
  is not, for testing at home (**The show's network, else all** in Settings ▸
  Web Pages ▸ Every page opens on). **Details** says which, in words, and shows by
  itself when something keeps a phone out: *Reachable from the show network
  only (172.18.2.0/24)* or *No show network: reachable from every network,
  for testing*; the footer says it too, once, when it falls back. Plug into
  the show network and a phone that joined from the house Wi-Fi is
  closed: it scans its QR again on the show network. If the show is set to
  **The show's network only** that stays, never widened; with phones on, an
  **Every network** chosen since moves back to the show network when there
  at the next **Apply**, said in the footer. Unticking takes the QRs away
  and leaves web access as it is, in case it serves other things.
- **What a phone needs works at once, each its own step**: the tick,
  **Add** (a spotter), **New QR** and **Set PIN…**. **⌘Z** in the window
  takes back the last; **Cancel** takes back every one (since the window
  opened, or since **Apply**) and lets go of any phone that paired
  meanwhile. Rename, Remove and who holds what still wait for
  **OK** or **Apply**. A refused OK changes none of them.
- **A QR per spotter**: **QR** on their row shows it, large, as soon as they
  are added (a QR that would not work is never drawn). Under it is the address it sends the
  phone to, in words: this computer's address on the **show network** (the
  rig network of Connections ▸ Devices), or the one the default route
  leaves by, never loopback, a tunnel or a link-local address. A computer
  with several addresses gets a picker beside **Print Sheets…**; with none
  the page says **No network address a phone can reach**. **A crew
  network** (its own Wi-Fi for the phones) is picked once, in **Settings
  ▸ Web Pages ▸ Phones join**, for the spotters and the crew
  stations alike: the QRs then use this computer's address on it, the
  picker here goes away, and the tab says *Phones' network: 10.20.0.0/24
  … Set in Settings ▸ Web Pages*. If this computer is not on it the tab says so in
  red (*The crew network 10.20.0.0/24 is not on this computer*), no QR is
  drawn and **Print Sheets…** prints nothing and says why. Setting one up: see
  [Setting up a crew network](show-control.md#setting-up-a-crew-network). The QR opens
  **/spotter** already paired to that person; the page keeps it for the
  browser tab and takes it off the address bar.
- **The secret is the spotter's, not their name's.** Each spotter has a
  token saved with the show, tied to their id: a **rename** keeps it, so a
  printed card still works; **Remove** takes it away; **New QR** (a lost
  card) makes another at once: the old one pairs nobody and a
  phone paired by it is let go. The token is only in the QR, never in
  words on the page, the tooltip or the sheet.
- **A new version keeps its cards, a new show gets its own.** **File ▸ Save
  As…** under another name asks which it is. **New Version of This Show** (what
  Return gives) keeps the QR codes, so printed cards and paired phones go on
  working. **New Show** gets new ones, taken once the file is written: every
  phone is let go and every hazard disarmed, its cards must be printed, and the
  first show keeps the old ones. A save that fails changes nothing. A show
  opened whose QRs had to be made again (missing
  from its file) opens as changed: save it before printing the cards.
- **Pairing is no PIN, but KILL needs none** (board Q443 A). The first
  hold or arm on a paired phone still asks for the PIN; its **KILL** works
  as soon as it is paired, before the PIN and even while wrong PINs have
  the phone or the crew network locked out (a KILL only makes things
  safer). The page says so above HOLD: *KILL works now. Type your PIN
  to hold or arm.* A KILL from a paired phone that has not given the PIN
  yet is logged with its station: **Kill from the SL pyro phone (paired,
  no PIN yet)** (**(paired, no PIN)** in a show with no PIN to give). A phone that paired nothing (no card, a wrong or reissued
  one) kills nothing. A paired phone is that spotter's alone: it
  cannot pick another name, and with phones on **no** phone picks by name
  (the names are not even sent): it scans.
- **Print Sheets…** (here and on the Crew tab) makes a page for each phone
  user: their QR and PIN, what they do, and the cues to watch for. Or every
  QR code on one sheet. See [A sheet for each phone
  user](show-control.md#a-sheet-for-each-phone-user).
- **The PIN a spotter types** is the crew PIN (Settings ▸ Crew & Phones ▸ Edit… ▸ Set
  Crew PIN…), once their phone has scanned their QR. It opens their own page
  and nothing else. The show's PIN works too, but it also works GO from a
  phone and opens Design, so keep it to the operator.

### Spotters on phones

A spotter other than the Board operator holds and arms from **their
phone** over the show Wi-Fi. They open **this computer's address/spotter**
on their phone (web access on and reachable from the network:
**Settings ▸ Web Pages**, as for
the Run page; the show needs a PIN, and they type it), pick their name, and see:

- **The call** for their own hazards, large: **STANDBY** (amber), **READY**
  (yellow), **ACTIVE** (red, coming out now), **REFUSED**, **CUT**, with the words
  to act on (**Standby CO2 jet — press and hold**). READY is their own
  part: when other spotters on its list still have to press, it says so
  (**CO2 jet READY for you — keep holding; it also needs SR pyro**);
- each of their hazards with the **next cues that fire it**, sub-cues by
  their own number, a Running one marked **Running (arm)**, and **Also needs:** the other spotters on
  its list;
- the **HOLD** button: touched is held, lifted is let go. A finger sliding
  off it, the phone locked, another app, the page closed, the phone off
  the Wi-Fi: let go. Idle it is outlined (amber on STANDBY, yellow on
  READY); it says **NO LINK**, **HELD ELSEWHERE** or **LOCKED** (the PIN)
  when a touch would do nothing. It is there only for a spotter with a
  Burst (flame, CO2, confetti) or a hazard set to **Must Hold** on their
  list: a laser or haze on **Arm Once** needs only **ARM** and then the
  **GO**, so its spotter's page has none;
- for a laser's or haze's spotter, the same large word says what it is
  doing: **SAFE** (nothing armed), **WAITING** (you are armed, another
  spotter is not: it names them), **ARMED** (the GO of its next cue turns
  it on; or *too late for this cue*, when the GO came before the arm:
  that GO has to be pressed again) and **ACTIVE** (on now). Hazards locked
  at the board: **LOCKED OUT**, on every spotter's page;
- **ARM**, when a Running hazard (haze, a laser) is on their list: a tap
  arms it (**ARMED — TAP TO DISARM**), a tap disarms. A Running hazard is
  on from its next cue only once every spotter on its list has armed it
  (the Board operator with the desk's Hazard arm). Disarmed, what their
  arm let on goes off at once and stays off until the next cue that sets
  it.
- **KILL**, on every spotter's page: one tap turns every hazard off and
  disarms them all, as the desk's Hazard kill does. On a phone paired by
  its QR it needs no PIN (board Q443 A); on a phone that picked its name
  it needs the PIN, like HOLD and ARM.
- **NO LINK — NOT HOLDING**, across the top, whenever the page has not
  heard the console for a second and a half (the console answers every
  heartbeat): the phone is not holding, whatever the finger does.
- **Change** (pick another name) is refused while holding or while a
  hazard fires.

**Fail-safe.** A phone's hold or arm is only a permission to fire, never
a fire. The page says it is still there four times a second; when it has
not for **1 second**, the output lets go by itself — even if the app is
busy — and the console says **The SL pyro phone lost … lift and press
again** (or, armed, **… disarmed; arm again from the phone**): the
spotter lifts their finger and presses again (a late word from the phone
never brings it back). The other way round holds too: web access listens
on a thread of its own, so a phone that is still there keeps its hold
while the app is busy for a few seconds (a show loading, a big dialog),
and its lift, its **DISARM** and its **KILL** act at once even then; only
a fresh press or **ARM** waits for the app. The phone's link light answers from that thread too, so it stays
on while the app is busy: if a press or **ARM** never takes, the app
itself is stuck, not the phone. One phone holds (and arms for) a spotter at a
time: a second phone on the same spotter only watches (**Held on another
phone**). The call, REFUSED (held before the call), the span, **Spotter
may resume** and the Burst limit work for each spotter exactly as for
the Hazard hold. **In a show with no PIN no phone holds or arms**, since
anyone on the Wi-Fi could be that phone: the page says **NO PIN SET**, its
**KILL** still works, and Show Review lists the hazard as an error. Give the
show a PIN in Settings ▸ Operate & PIN. Changing the PIN locks every phone again
and lets its hold and arm go. A changed spotter list, Kill, the emergency
stop and every disarm want each phone lifted before its next press
counts: after a spotter is added or removed, or the show opened again, a
spotter's first **HOLD** is refused (**Let go: lift your finger, then press
again**) and the second holds; **ARM** takes one tap. A tap sent before the
phone heard of the change arms nothing (**The show changed as you tapped:
tap ARM again**). ARM, KILL and HOLD are always whole on the screen, with the
browser's bars showing and with the phone on its side; only the list of
hazards scrolls. A rename on the console keeps each phone
on its spotter. A show loaded with more than 15 spotters (hand-edited,
or from a later version): the spotters past the 15th have no hold, so
their hazards never fire — Show Review says so (FIX-22) — never this
desk's Hazard hold; remove one to give the next its hold.

**Set it up and check it** (two phones on the show Wi-Fi; the test show
`test-workspaces/hazard-arming.qlcc` with a second Burst hazard, *Flame
left*, added to the CO₂ cue; never Art-Net 0:0:0):

1. Choose **File ▸ Open…**, pick `hazard-arming.qlcc`, press **Open**.
   (Phones: step 3 ticks the one box that turns on web access, the network
   and the PIN.)
2. Choose **Settings… ▸ Hazards ▸ Edit…**.
   Expected: the Spotters list holds only **Board operator (this
   computer's keys)**; under **Hazards**, *CO2 jet*, *Flame left* and the hazer each have **✓ Board
   operator** ticked and **Fires while all hold: Board operator** (the
   hazer: **On once all have armed**).
3. Type **SL pyro** in the name box, press **Add**; type **SR pyro**,
   press **Add**. On the *CO2 jet* row click **SL pyro** and **✓ Board
   operator** (off); on the *Flame left* row click **SR pyro** and **✓
   Board operator** (off). Expected: *CO2 jet* reads **Fires while all
   hold: SL pyro**, *Flame left* **… SR pyro**; the cue list reads the
   CO₂ cue **needs SL pyro and SR pyro**. Tick **Spotters use their
   phones**. Expected: it asks for a PIN: type 2468 twice. Press **QR** on
   SL pyro's row. Expected, with no Apply: SL pyro's QR in a window with
   an address like `http://172.18.2.10:9999/spotter` under it (this
   computer's show-network address); SR pyro's the same.
   Press **Apply** (the chips).
4. Point phone 1's camera at SL pyro's QR and open the link. Expected: a
   PIN screen, no list of names. Type 2468, tap **Unlock**. Expected: the
   page says *SL pyro*, **NO CALL**, lists *CO2 jet* with its next cue,
   and shows **KILL**; there is no **Change** button. On phone 2 do the
   same with SR pyro's QR. Press **OK**.
5. Switch to Operate. On the Run tab press GO to the cue before the
   CO₂ cue. Expected: both phones show **STANDBY** amber; the Run tab's
   Hazards box says **press and hold the SL pyro phone** and **… the SR
   pyro phone**, and its lines say **needs SL pyro** / **needs SR pyro**.
6. Hold phone 1's **HOLD** button only. Expected: phone 1 shows **READY**
   green; phone 2 still **STANDBY**. Press GO. Expected: the CO₂ jet's
   DMX goes up (phone 1 shows **GO** red); the flame stays at 0 and the
   footer says *Flame left skipped — not held*.
7. Lift phone 1's finger. Expected: the jet drops at once; phone 1 shows
   **CUT**.
8. Back in Design, **Settings ▸ Hazards ▸ Edit…**: on the *CO2 jet*
   row tick **SR pyro** too and press **OK**. GO to the cue before the
   CO₂ cue. Hold phone 1 only. Expected: phone 1 says **CO2 jet READY for
   you — keep holding; it also needs SR pyro**; the Run tab still says
   STANDBY. Hold phone 2 too: **READY**. GO: both fire. Lift phone 2's
   finger only. Expected: the jet and the flame both drop at once.
9. With phone 1 holding, turn its Wi-Fi off. Expected: within about a
   second the jet drops; the footer chip's log says *The SL pyro phone
   lost*. Turn the Wi-Fi back on: the page reconnects showing **HOLD**,
   not holding, and asks to lift and press again.
10. Hold phone 1's button, then lock the phone (or switch to another
    app). Expected: the jet drops at once.
11. Open the SL pyro page on phone 2 too and hold phone 1's button.
    Expected: phone 2's button is greyed, *Held on another phone*.
12. Rename **SL pyro** to **Stage left** in Settings ▸ Hazards ▸ Edit… (**Rename**
    on their row), **OK**. Expected: phone 1 now says *Stage left* without picking
    again, and is still holding.
13. Tick **SR pyro** on the hazer's row (Board operator off), **OK**. On
    phone 2 tap **ARM**. Expected: **ARMED — TAP TO DISARM**. GO to the
    hazer's cue: it runs. Tap **KILL** on phone 1. Expected: the hazer
    stops at once, the chip reads **SAFE**, the log says *Kill from
    the Stage left phone*.
14. Open **Show Review**. Expected: no FIX-22 error for *CO2 jet* or
    *Flame left*. Clear the show PIN in Settings ▸ Operate & PIN and review again.
    Expected: a FIX-22 error that they are held from a spotter's phone
    with no PIN, and phone 1 reads **NO PIN SET**. Untick every chip on *Flame left*: Show Review errors
    **it has no spotter: it never fires**.
15. Show network when there (board Q437). Unplug this computer from the
    show network so it is on the house Wi-Fi only, open
    `hazard-arming.qlcc` and **Settings ▸ Hazards ▸ Edit…**.
    Expected: the phones' status reads **Web access: on. No show network:
    reachable from every network, for testing.** and the footer says *No
    show network: phones and crew pages are reachable from every network,
    for testing.* once. Open SL pyro's QR on phone 1 (on the house Wi-Fi).
    Expected: the PIN screen; it works for testing.
16. Plug this computer into the show network. Expected: within about two
    seconds the Hazards tab reads **Reachable from the show network only
    (172.18.2.0/24).**, **Settings ▸ Network** draws the web pages on the
    show network only, and phone 1's page loses its
    connection and does not get it back on the house Wi-Fi (the SL pyro
    lamp reads **NO PHONE**). Put phone 1 on the show Wi-Fi and scan SL
    pyro's QR again. Expected: it opens and holds as in step 6. Unplug
    again: after about four seconds the footer says *No show network…*
    once more.

**Set it up on a real board** (a FaderPort 2, a PMJ Blackout X1, an APC40 or
APC64 — any MIDI button box):

1. Plug the spotter's board in and patch it to a universe's input
   (**Connections ▸ Inputs/Outputs**), with its profile.
2. Check **Behaves as** for every hazard (Fixture Properties): the CO₂
   jets and flame **Hazard — Burst**, the hazer and lasers **Hazard —
   Running**; give each 3R+ laser its **Laser class**.
3. Choose **Control ▸ Control Surfaces…** and click the **Hazards** tab. Under
   **Hazards — this computer's keys**, press **Learn…** beside **Hazard
   hold**, then press the button the spotter will hold, keep it down
   about a second and let go. Learn **Hazard arm** and **Hazard kill**
   with a press each (three different buttons).
4. Try learning one on the board's GO: it is refused. If the board is
   also the operator's, the panel says so; prefer a second board.
5. Open **Show Review**: **FIX-22** is gone; **FIX-23** lists each hazard
   and its kind.
6. In Operate, GO to a CO₂ cue **without** holding: the jet stays off and
   the footer says **CO2 jet skipped — not held**. Hold now: nothing.
7. GO to the cue before the jet's: the footer reads **Call: CO2 jet
   spotter, standby — press and hold Hazard hold**. Hold **Hazard hold**: **CO2 jet
   spotter READY**. GO: it fires, and stays out as long as it is held; let
   go mid-cue: it stops at once and stays off (**cut by its spotter**).
   On the Simple Desk the jet's channels say **SAFE**, **HOLD DOWN** or **ACTIVE**, and don't move.
8. Hold **Hazard hold** down *before* the call appears, then GO to the cue
   before the jet's: the call says the Hold was down before it; GO the jet
   cue: it stays off. Let go, press again, and the next jet cue fires.
9. Press **Hazard arm** (chip **ARMED**), GO the hazer's cue: it runs, and
   stays on through the next cues. Press **Hazard kill**: it is off at
   once and the chip reads **SAFE**.
10. Arm again and GO the hazer on; unplug the board: everything is off
    and disarmed. Plug it back in: nothing fires until armed again and a
    cue sets it.
11. Arm, then hit the emergency stop: disarmed. Open the show again:
    disarmed.
12. Press **Lock Out Hazards** with the hazer on: it is off at once and the
    footer reads **Hazards: LOCKED OUT**. Hazard arm does nothing. Quit and
    open qlcconsole: still locked out. Unlock: disarmed.

**Hardware check, any board, in full.** For the bench: any MIDI button box
(three buttons), plugged in by USB, and a show with a Burst hazard and a
Running hazard (the test show `test-workspaces/hazard-arming.qlcc`: a
*CO2 jet* and a *Hazer*, a cue list *Main*). Use a universe that is not
Art-Net 0:0:0.

1. Plug the board in. Start qlcconsole. Choose **File ▸ Open…**, pick
   `hazard-arming.qlcc`, press **Open**. In **Connections ▸ Inputs/Outputs**
   patch the board to a universe's input with its profile, if it is not.
2. Choose **Control ▸ Control Surfaces…**. Expected: a window titled
   **Control Surfaces** with **All Surfaces** first in the list on the left.
3. Click **All Surfaces**, then the **GO, STOP and Hazards** tab, and scroll
   to the hazards. Expected: three rows, **Hazard hold**,
   **Hazard arm**, **Hazard kill**, each *not set*, each with **Learn…**.
   There is no *This show has no hazard fixtures yet* line, because the
   show has two.
4. Click **Learn…** beside **Hazard hold**. Press button 1 on the board,
   keep it down for about a second, let go. Expected: the line under the
   rows says *Hazard hold learned: …* and the row names the board and the
   button.
5. Click **Learn…** beside **Hazard arm**, press button 2 once. Click
   **Learn…** beside **Hazard kill**, press button 3 once. Expected: each
   row names its board and button.
6. Click **Learn…** beside **Hazard kill** again and press button 1.
   Expected: refused, naming the Hazard hold. Click **Cancel**.
7. Scroll up on the same page, **Learn…** beside **GO**, press button 1.
   Expected: refused (it is the Hazard hold's).
8. Switch to Operate. On the Run tab, select **Main**. Expected: the
   **Hazards** box lists *CO2 jet · Burst · SAFE — fires only while
   held* and *Hazer · Running · SAFE*, and a button **Hazard
   Buttons…**.
9. Press GO to the CO2 cue without touching the board. Expected: the jet
   stays off; the footer says the cue skipped it, not held.
10. Hold button 1, press GO to the next CO2 cue. Expected: the jet fires
    (its DMX goes up) and the footer chip reads **HOLD DOWN**. Let go of
    button 1. Expected: the jet drops at once.
11. Press button 2. Expected: the chip reads **ARMED**. Press GO to the
    haze cue. Expected: the hazer runs, and stays on through the next
    cue.
12. Press button 3. Expected: the hazer is off at once, chip
    **SAFE**.
13. Press button 2 and GO the haze cue again. Unplug the board. Expected:
    the hazer goes off and the chip reads **SAFE**. Plug it back in.
    Expected: nothing fires until button 2 is pressed and a cue sets it.
14. With a hazard armed, press the emergency stop. Expected: SAFE.
    Choose **File ▸ Open…** and open the show again. Expected: SAFE.
15. Open **Connections ▸ Devices ▸ Show control & sync ▸ Control surfaces**
    and click **Control Surfaces…** beside its first line. Expected: a
    window titled **Control Surfaces**; click **All Surfaces**, then **GO,
    STOP and Hazards**: the same three rows and their buttons. Click **Close**.

## Context menu

### Right-click menus

Every right-click menu has three parts, top to bottom:

1. **What only this place offers.** On a cue's look row that is
   **Set to ▸**, **None (off here)** and **Clear (inherit)**; on the plot,
   **Mounting & Facing ▸** and the locks; in the Library, **Pin**.
   The list's own view (**Expand All**, **Group by Type**) is here too.
2. **The thing's own menu.** It is the same, in the same order and with the
   same words, wherever the thing is right-clicked:
   - its editor (the default, as a double-click);
   - what it does;
   - selecting more like it;
   - making something from it and filing it;
   - Copy, Paste, Duplicate and Rename.
3. **What takes something away**, in red: first **Remove from …**, which
   leaves it in the show, and **Delete …** last. On a cue's look row that
   is **Delete Colour from This Layer** (or Dimmer Effect, Position…).

So a palette right-clicked in Build, in the Library, on a cue's look row or
in the Workbench offers the same **Edit Palette**, **Used By ▸**, **Move to
Folder ▸**, **Save as Bundle…**, **Duplicate**, **Rename** and **Delete
Palette…**. A fixture group, a fixture, a function, a Show Tree layer and a
stage target or structure each have one menu of their own the same way.

The same two parts hold elsewhere:

- **A Virtual Console widget** (in Design): its own on top (a frame's
  **Add ▸**, a button's **Icon ▸**), then **Widget Properties…** (as a
  double-click does), **Swap Widget** (only on a Cue List or Cue Runner
  it can swap), **Background ▸**, **Foreground ▸**, **Font ▸**,
  **Frame ▸**, **Stacking Order ▸**, then **Cut**, **Copy**, **Paste**,
  **Rename…**, and **Delete Widget…** last (it asks first). Right-click
  empty space for **Add ▸**, the console's Background, Foreground and
  Font, and **Paste**.
- **A function in the Functions tab** has the menu it has in Build and
  the Library: **Edit Function** (in the tab's own editor), **Used By ▸**,
  **Move to Folder ▸**, **Duplicate**, **Rename…** and **Delete…**, under
  the tab's own **New ▸**, **New Folder**, **Palettes…**, **Select All**
  and **Show the Show Tree's Own Functions**. A function the Show Tree
  made is edited there, so its menu here only opens it and lists its uses.
- **A line's Spread, Grouping or Cross ⋯** on a layer's page (and the
  cue's **Line ⋯**) is all that row's own: its values, **Clear (inherit)**
  and **Save as Formation…**. The **Formation** row is a look row: **Set
  to ▸**, **None (off here)**, **Clear (inherit)** and **Save as
  Formation…**, then the Formation palette's own menu.

#### Lights and groups

The same selection has the same menu in the Fixtures tab, the Lighting Studio
(the plot and Plot Layers), Build, the Show Tree's Library, the Patch List and
the Head Layout grid (these two list lights only):

| | Lights | A group, of either kind |
|---|---|---|
| Itself | **Fixture Properties…** (**Properties of 6 Fixtures…**) | **Fixture Group “DS1” ▸** or **Stage Group “Truss 1” ▸**: what changes the group |
| The lights | **Fixture ▸** (**6 Fixtures ▸**) | **Its 12 Fixtures ▸**: the same, and their properties and patch |
| Groups | **Group ▸**: a new Fixture Group or Stage Group, add to one, take out of one | in the submenus above |
| Cues | **Use in Cue ▸** | **Use in Cue ▸** |
| What it does | **Locate**, **Why is this on?** (one light), **Patch…**, **Output Rules…**, **Park Here** | **Locate**, **Output Rules…**, **Park Here** |
| Select more | **Select ▸** | **Select ▸** |
| Name | **Rename** (one light) | **Rename** (one group) |
| Last | | **Delete Fixture Group…** (it asks, naming the cues that use it; the lights stay, and ⌘Z brings it back) or **Delete Stage Group (Keep What's in It)** (one undo step, so it doesn't ask) |

Over it all, a light's menu says what the light is: its name, model and mode,
**DMX** (universe and channels), **Output** (where that universe goes),
**Owner** (tour, house or rental, and the group that says so), **Mounted on**
with its height, and **Groups**; then its unit number, channel, purpose and
behaviour, when it has them. What needs doing is in amber: not patched, an
address another fixture has, or a universe that goes nowhere yet. With several
lights picked it adds them up: their names, channels, owners and places.

The words follow what is selected: one light reads **Fixture**, several
**6 Fixtures**, several groups **3 Groups** and **Their 30 Fixtures**.

**Fixture ▸** starts with what the lights are (*Chauvet Maverick MK2, 36
channels*, or *2 types: 4 LM70, 2 PAR*). Then:

- **Model & Mode in This Show…** changes which model or mode these lights are
  in this show ([below](#change-definition)).
- **Definition for All Shows…** opens the type's own file in the
  [fixture editor](#the-fixture-editor): every show on this computer that uses
  the type gets the change.
- These two need lights of one type. With several types they are greyed, and
  the tip says how many types there are.
- **Plot Symbol ▸**, **LED Layout…** (one light with several heads), **Gobo
  Wheels…**, **Channel Behaviour & Modifiers…** and, on the plot, **Number…**.

**Group ▸** starts with the groups the lights are in, of both kinds: **In 3
Groups ▸**, **In Fixture Group “DS1”** when it is one, or *In No Group*.
Choosing one goes to its row, or selects what is in it where the list has no
row for it. With several lights selected, **DS1 (2 of 6)** is a group that
holds two of the six, there and in **Add to Fixture Group ▸**.

It makes and changes groups too. **New Fixture Group (Light
Together)…** opens the [new group window](#new-fixture-group-from-selection).
**New Stage Group (Move Together)** files them together on the plot; it is
greyed, with the reason, for lights that aren't on the plot or hang on
different features. **Add to Fixture Group ▸** and **Add to Stage Group ▸**
list the groups there are; **Remove from Fixture Group …** is last.
On a group's row the same items are first in **Fixture Group “DS1” ▸** or
**Stage Group “Band” ▸**, and on several in **3 Groups ▸**. A new Fixture
Group from a group has it as a block. What is greyed has the reason under it;
a locked plot layer stops the Stage Group items and not a new Fixture Group.

**Use in Cue ▸** puts the lights in a cue:

- With a cue open, its name is at the top: **New Cue Layer in Cue 12** adds them
  as a layer of their own, and **Add to Cue Layer “Towers”** to the layer
  selected in it.
- **Recent Cues ▸** has the cues you opened last.
- **Choose a Cue…** lists every cue by production, show and song. Type part of
  a name or number to find one among hundreds; Return takes it.

Lights that are all of a group's go in as that group, so what you change in the
group later follows. The line at the top of the window says so, with **Just the
6 Lights** to click if you meant only those ([One selection](build.md#one-selection)).

**Select ▸** only selects: **All Similar**, **All in Fixture Group “DS1”**,
**All in Stage Group “Truss 1”**, everything on the same truss or tower. Each
says how many you will have.

**What Locate does.** It flashes the light over whatever is playing, in the
Locate colour and level (Settings ▸ Editing ▸ Locate Flash), then gives back what was
there. Every dimmer flashes: a dimmer pack's every channel, a bar's every
head. Some kinds are handled their own way:

- A **hazer, fogger or fan** is never flashed. Its level is its output, so a
  flash would fill the room. Locate is greyed for it, and says why.
- A **laser** is never fired to find it. Locate is greyed for it too.
- A light with **no address** can't flash: with none patched, Locate is greyed
  (*Not patched: no address to flash*). With some patched it flashes those and
  its tip counts the rest.
- A **strobe light** flashes at a quarter of the Locate level, steady, not
  as a full burst. Its strobe channels are left as they are.
- A channel named for fog or haze on any other light (a moving light with a
  fog channel) is left alone.

With several fixtures picked, Locate flashes the ones it can and its tip
says the hazers, foggers, fans, lasers and stage machinery are left alone.

A place leaves out only what makes no sense there:

- **The Fixtures tab** adds **Test & Reset ▸** and **Power ▸** on top. Test
  and Reset work on one fixture; on a group or several they are greyed with
  the reason. At the bottom are **Return to Inventory…** (**Return 6 to
  Inventory…**) and **Delete Fixture from Show…**. **View ▸** (Expand All,
  Collapse All) is on the roots, not on a fixture or group row.
- **Where something is locked on the plot**, every tab has its **Unlock** on
  top, by name (**Unlock Plot Layer “Stage”**), or **Unlock ▸** when several
  locks hold it.
- **The Lighting Studio** adds **Mounting & Facing ▸**, the locks, **Move to
  Layer ▸** and **Show in Plot Layers** (or **Show on Map**) on top, and
  **Remove from Plot** (**Remove 6 from Plot**) at the bottom. In a
  structure's own editor it is **Remove from Tower**.
- **A Build scene** lists a group or fixture as part of that scene. It
  adds **Focus This Look…** on top and **Remove from Scene** at the bottom,
  and has no Delete or Move to Folder.
- **The Library** adds **Pin** on top.

The rest of what the Fixtures tab offers depends on the row clicked:

- empty space: Add Fixture / Add RGB Panel;
- a universe: its output and Delete Universe… (below);
- the power roots: Add Power Source… / Add Circuit…;
- a group folder: New Group…;
- their roots: Number the Duplicates, Patch the Clashing Fixtures…;
- the inventory: Add … to Inventory / Patch Inventory….

Patch is offered whenever none of the fixtures has an address yet; moving
patched ones is Design mode's — the same rule everywhere.

Picking rows here is the
programmer's selection too — a fixture or head row its fixture, a group row
its fixtures — so the Workbench, the plot and the Studio follow it; a
deselect (or the tree rebuilding) leaves the selection alone. One or two
short of a group brings a chip under the tree offering the rest (click it
or **Tab**; **Esc** leaves it). See [One selection](build.md#one-selection).

#### Coloured menus

**Settings ▸ Appearance ▸ Colour menu sections** tints the parts of a right-click menu. It
is off to start with: a menu is plain, with what takes something away written
in red. Turned on, the thing's own menu sits on a dim version of your theme's
selection colour, the place's own items on grey, and what takes something away
on dim red.

### Plot Symbol

**Plot Symbol ▸** sets what the fixtures selected — and every fixture of a
group selected — look like: **Auto** (named for what their type is closest
to, as *Auto (Moving head spot)*), then the symbols under **Moving**, **Fixed
conventional**, **Fixed LED**, **Effects** (Laser / star projector),
**Practicals** (Lantern, Staff) and
**Scenery** (Curtain: the fixture drives a curtain and is drawn as its drape
— see [Plot symbols](lighting-studio.md#plot-symbols)), with icons. The one they all share is
ticked. A fixture with a symbol shows its icon in this list and the other
fixture lists, and its shape on the plot and in the studio; see
[Plot symbols](lighting-studio.md#plot-symbols). Fixture Properties has the
same choice as its **Plot symbol** row. A symbol changes only the icon and the
drawing, never the DMX, so Plot Symbol ▸ is offered in Operate mode too, and
⌘Z undoes it.

### Icons

A fixture has one icon, and it is the same wherever the fixture is listed:
here, Build's *Groups & fixtures* and Scenes outline, the Show Tree and its
Library, the plot's Inventory and Plot layers panels, Fixture Properties, the
channels-group and remap dialogs and the Virtual Console's fixture lists.
What decides it, in order:

1. **Its plot symbol**, when you have given it one (Plot Symbol ▸ above).
2. **A curtain** — a fixture that gives no light and has an *Open*,
   *Position* or *Fly* channel (the plot draws it as its drape) — shows a
   drape on its track. (One you mark with the **Curtain** symbol shows it by
   rule 1.)
3. **Its closest symbol**, when it is on Auto and the plot's **Show ▸ Show
   Auto fixtures as their closest plot symbol** is on.
4. Otherwise **what it is**: a fixed wash, a moving spot, a moving wash or
   a moving head, else its definition's type (a hazer, a fan, a strobe...).

A fixture with [output rules](#output-rules) adds the amber badge. A group
shows the group version of its fixtures' shared icon — all curtains, one
symbol (with the setting on) or one kind — and the plain group icon when they
differ. Every list redoes its icons when a symbol, the rules or the setting
change.

### Patching a universe's output

A universe row patches where the universe goes in the Connections tab's
own connection window, with the same rules and undo (see
[Editing a connection](connections.md#editing-a-connection)):

- **Patch Output…** — on a universe that goes nowhere yet: the connection
  window opens on that universe, not patched; pick the protocol, the
  interface and (Art-Net) the node port — the visible devices' ports, free
  ones first, with **Another address…** and **Broadcast**. A port another
  universe already uses is refused.
- On a patched universe the menu says where it goes now, e.g. **Output:
  ArtNet → CS1 (172.18.2.211) · port 1 · universe 0:0:0**, then **Edit
  connection…** (the same window, filled in) and **Unpatch Output**.
- With several universe rows selected: **Patch N Selected Universes to…**
  puts them on a device's ports in the order you clicked them, and
  **Unpatch N Selected Universes** takes them all off.
- **Show in Connections** opens the Connections tab on that universe.

Each is one step of **Undo Patch Change** in Connections, and the row's
"— destination" updates as soon as the patch changes.

## Fixture definitions

### Where a definition comes from

Every definition says where it comes from, in a **Source** column in Add
Fixture and in the fixture editor's browser, in the editor's window title,
and in the Fixture Manager's info pane:

- **Included** — ships with the app. Editing one saves your change as a
  local copy.
- **Local** — your own, in your Fixtures folder. **"Local — replaces the
  included one"** when it has the same make and model as an included one:
  yours is used.

If you have two local files for one fixture, the most recently changed is
used, and the footer lists the unused ones ("same as X" / "older than X,
not used") with **Move to Trash**.

### Out-of-date definitions

**Fixtures → Definition Updates…** lists your definitions that are older
than the current version of the same fixture — the included one, or a
newer copy of your own — split into those the open show uses and the rest,
with what an update would change. **Update from Current** keeps a backup
and can be undone; linked files in the synced QLC+ folder are handled
explicitly; a customised copy is never called old. The footer says when
there are any. See [Definition Updates](definition-updates.md).

### The fixture editor

**Definition for All Shows…** (right-click a fixture, several of one type, or
a group of them ▸ **Fixture ▸**) opens the fixture editor on its
definition. On top of stock QLC+'s editor:

- **A version**, on the General tab: it goes up by one with every save, with
  the date, so two copies can be told apart. See
  [The version of a definition](definition-updates.md#the-version-of-a-definition).
- **Repair view.** A definition that won't load opens in a Repair view
  instead of "unable to load": it says where it breaks (line, column, why),
  shows the file with that line marked and editable, re-checked as you
  type, and lists **proposed repairs, each tried before it's offered** —
  "\>" for "/>", a bare "&", a mismatched closing tag, unquoted attributes,
  curly quotes, a missing DOCTYPE, no mode at all (one is made with every
  channel), a mode naming a channel that isn't there (the nearest real
  name), and more; a last resort is deleting the bad line. Repairs chain,
  so a file broken several ways is fixed in a few clicks. Fixes that can't
  be wrong — the "\>" typo, for one — are applied on open, with a
  "Fixed automatically: …" note and **Undo**. The repaired file opens
  unsaved, for you to look over and save. The footer's "could not be read"
  entries offer **Repair in Fixture Editor…** (and Move to Trash).
- **Problems panel**, checked as you edit. **Errors** are broken data: no
  manufacturer or model, no channels or modes, a mode with no channels,
  overlapping or backwards capabilities, two channels or modes with one
  name. **Warnings** are missing data: no size, no light output, no beam
  angle, no pan/tilt range, a pixel layout that doesn't hold the heads,
  values no capability covers. Double-click one to jump to it. Saving with
  errors asks first.
- **Physical tab → Dimensions in your own units.** Width, height, depth
  and weight show in the unit chosen in qlcconsole's **Settings ▸ Appearance ▸ Units**
  (feet and inches by default, or millimetres, centimetres, metres or inches; weight in
  kg with the metric ones, lb with inches and feet). Type a bare number in
  that unit, or any unit with the number and it's converted: `7.5"`,
  `7 1/2"`, `7.5 in`, `0.625'`, `0.625 ft`, `6' 3"`, `190.5 mm`, `19.05 cm`,
  `0.19 m`; `12 kg`, `26.5 lb` (or `lbs`), `400 g`, `5 lb 4 oz`. With
  inches set, `7.5"` reads **7 1/2"** (inches and feet read like a tape
  measure, to the nearest 1/8"); with millimetres it becomes
  `190.5 mm`. Something it can't read turns the field red, with a
  tooltip saying what it accepts, and the value stays as it was.

  The file is unchanged and still opens in stock QLC+: it keeps **whole
  millimetres** (halves round up, so 7.5" = `190.5 mm` is saved as
  `191 mm`) and kilograms. The field's tooltip says what will be saved.
  A saved size in a metric unit shows with the fewest decimals that mean
  the same millimetre; in inches or feet it reads to the nearest 1/8", so
  `191 mm` reads 7 1/2" again. The Fixture
  Manager's information panel shows sizes and weight in the same unit, and
  the Lighting Studio's grid follows it (metres or feet).
- **Physical tab → "Look in the Lighting Studio"** — how the Lighting Studio and
  the Rig Overview draw it:
  - **Body**: Box, or Lantern (a cage glowing all round).
  - **Light**: Beam (a cone at the lens angle), or All round (a bare source
    lighting what's near it).
  - **Source**: one point, or a number of LEDs drawn one by one — a
    **hanging LED cluster** (a wire string through the cage) or **LED tape**
    (wound tight round a core).
  - **Glass**: **Diffuse** (the default — it glows, the LEDs a blur behind)
    or **Clear** (every LED shows).

  A fixture in the show can override its LEDs and glass for its own build
  (Fixture Properties, or the Studio inspector); a WLED that answers says
  how many LEDs it really drives.
- Saving a definition while the show is open re-reads its physical data in
  place, so a "no light output" warning clears without reopening the show.
- When qlcconsole opens the editor for you (Definition for All Shows, or a
  repair from the footer), it **closes when you're done** — window closed or
  repair cancelled — rather than leaving an empty editor behind. An editor
  you already had open is left alone.

### Missing definitions and the show cache

A fixture whose definition isn't on this computer stands in as a generic
dimmer, as in stock QLC+ — but here it **keeps its real make, model and
mode**, and saves them. Stock QLC+ wrote "Generic", and the real fixture
was gone for good. The footer lists such fixtures as an error, with
**Fetch Definitions**, which gives each its definition back where the
mode and channel count match. Saving the show while any are missing warns
first, naming them.

So a show never depends on files that may not be there on show day, the
app keeps a **show cache** on this computer: a copy of every non-shipped
definition a show uses, refreshed whenever a show loads or saves. When a
show opens, each definition comes from your library, else the show cache,
else — if it's an online-only file in cloud storage — it's fetched (with a
"Waiting for the cloud…" window you can Skip) and then cached.

### Opening a show on another computer

A **.qlcc carries its own copies** of every fixture definition, effect
script, RGB Matrix script and [channel modifier](#channel-modifiers-and-other-computers)
it uses that isn't part of the app — your own
definitions, ones linked in from the old QLC+ folder, ones from the show
cache. Saving writes each one into the show file exactly as it is on disk
(a few KB each); the ones that ship with the app stay out. A **.qxw** is
saved as before, without them, so stock QLC+ can still open it.

When the show opens, each copy is compared with this computer's:

| This computer… | What happens |
|---|---|
| has none | The show's copy is used while the show is open. The footer notes **"N definitions came with this show"** (a note — the show is still Ready); **Install on This Computer** puts them in your user folder. |
| has the same, byte for byte | Nothing to say. |
| has a **different** one | The **show's** copy is used — nothing changes under a patched rig by itself — and the footer warns **"N items in this show differ from this computer's"**. |

**Review…** on that warning lists each difference with:

- **Which looks newer** — "This computer's is newer: version 3, the show
  has 2" when both copies have a
  [version](definition-updates.md#the-version-of-a-definition). Otherwise
  "Updated on this computer since the show was
  saved", "This computer has an older copy", or "Can't tell which is
  newer" (from the app version that saved each copy, then the file's time when
  it was saved into the show and the file's time here). Pick a row to see
  what changes, mode by mode and channel by channel.
- **Safe to switch?** — *Compatible* when every mode the show's fixtures
  use is in this computer's copy with the same channels in the same order,
  and every setting the show's looks and RGB matrices set is still there,
  of the same kind. Otherwise *Not compatible*, naming the fixtures, the
  functions that use them, or the looks, and what changed ("Mode “4ch”
  goes 4 → 5 channels: 2 fixtures would need re-patching").
- **Use This Computer's** — the show switches now (asking first when it's
  not compatible) and carries this computer's copy from the next save.
  A switch that would need re-patching — a mode that's gone, or fixtures
  that would grow into the next one — is refused, naming them.
  **Use This Computer's for All Compatible** does every safe one at once,
  and **Undo** goes back to the show's copies in one step.
- **Keep the Show's** — stop warning about it. Remembered in the show,
  until this computer's copy changes again.
- **Install the Show's** — writes the show's copy over this computer's
  (asking first; the old file goes to the Trash), so every show opened here
  uses it.

**Fixtures → Fixture Definitions…** lists everything the show carries, whether
or not it differs, with the same choices. See
[Old definitions inside a show](definition-updates.md#old-definitions-inside-a-show).

**Save never swaps versions:** it writes the copy the show is using. A
newer definition on this computer reaches the show only through **Use This
Computer's**. Opening another show starts from this computer's copies
again.

#### Channel modifiers and other computers

A channel modifier (**Channel Behaviour & Modifiers…**) shapes or limits what
one channel sends: *LED-No Strobe* can keep a dimmer below its strobe range.
Yours are files on the computer you made them on, and a .qlcc carries a copy
of each one it uses, name and curve, so they work on any computer.

- **An older show** has only the names. It gets its copies the next time it
  is saved on the computer that has the modifiers.
- **This computer has another curve of that name:** the show's is used, and
  **Review…** says which channels would send something else, and what each
  would send at full. A modifier saved again with the same curve is no
  difference.
- **Neither the show nor this computer has it:** the footer and
  [Show Review](show-review.md) (FIX-30) name the fixture and the channel.
  Until it is back **that channel's values go out unchanged**, with no curve
  and no limit, so a dimmer the modifier kept out of a strobe range can
  strobe. The name stays on the channel and in the file, also when you
  confirm Channel Behaviour & Modifiers.
- **Changing a light's mode** (0.7) takes its modifiers with it, and its HTP,
  LTP and Can fade: each stays on its channel, by name, wherever the new mode
  has it. One whose channel the new mode doesn't have comes back with the old
  mode, but not once the show is saved and opened without it, so look at
  **Channel Behaviour & Modifiers…** after such a change.
- **Editing one** and saving it in the modifier window changes it on this
  computer and in the open show. Opening a show never writes to this
  computer's modifiers; **Install on This Computer** does.

#### Collect for Transfer

**File → Collect for Transfer…** makes a folder named after the show
holding the show as a .qlcc and, beside it, **Fixtures/**, **EffectScripts/**,
**RGBScripts/**, **ChannelModifiers/** and **HeadLayouts/** (the show's LED maps) — everything it
uses that isn't part of the app, as plain files. The show's venues
(*Show*.venues.xml: each room's focus corrections, house rig and patch)
go in beside it, and every picture it uses goes in **images/**: truss
socks, tower faces, pictures placed on the plot, RGB matrix images and
the Virtual Console's backgrounds and button icons, and the pictures of
gobos you swapped for your own (from your gobo folder or a file
elsewhere), from the show's own folder or anywhere else on this
computer. The collected show names them there, so it finds them on
another computer. (A gobo from the app's own library stays a name: every
computer with qlcconsole has it.) The show you have open stays as it is,
still using its own files.

Opening a show also looks in its own folder's **Fixtures/**,
**EffectScripts/** and **RGBScripts/** for anything neither the show nor
this computer has, so a collected folder opens complete even as a .qxw,
and definitions kept beside a show are found. (A copy in the show file
comes first, then this computer's, then the show's folder.)

The words this guide uses are in the [Glossary](glossary.md).
