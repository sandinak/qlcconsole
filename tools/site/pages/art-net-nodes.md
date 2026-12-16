---
slug: art-net-nodes
title: Art-Net and sACN nodes
menu_order: 6
parent: features
toc: yes
---
An Art-Net or sACN node turns the network into DMX lines for your
fixtures. QLC+ 4's Art-Net and E1.31 outputs already drive nodes from any
maker. qlcconsole keeps those outputs and adds the jobs around a node:
finding a new one, giving it an address, keeping an eye on it during the
show, and making sure show traffic only goes where it should.

## Setting up a new node

A node fresh out of the box is usually not on your network yet. Most ship
on a 2.x.x.x or 10.x.x.x address, and one set to DHCP with no DHCP server
gives itself 169.254.x.x.

- **Found with Rescan.** Rescan sends one extra poll to the limited
  broadcast address on each network, so a node on a foreign address still
  hears it. It's one small packet per network, and only when you press it.
- **Flagged, not hidden.** A node on its factory address is listed in
  amber, with what to do first: "on its factory Art-Net address, not this
  network: set its IP".
- **Its address set from the app.** Right-click the node ▸ **Set Node IP
  Address…** sets a fixed address, DHCP or the factory default, using
  Art-Net's own ArtIpProg, as DMX-Workshop does. **Ask the node** reads its
  settings first and changes nothing.
- **Nothing changes without asking.** Apply shows the node, its MAC, the
  old and new settings and the network it goes out on, and sends once
  only when you confirm. The node's answer is shown underneath.
- **Never broadcast.** ArtIpProg can't say which node it is for, so the app
  never broadcasts it. If a node isn't on any of this computer's networks,
  the dialog shows the exact command to give the computer a temporary
  address on the node's network (Mac, Linux and Windows), and the one to
  take it off afterwards.

## Patching to nodes

- **Patch several universes at once.** Select universes, pick a node, and
  they go onto its ports in the order you clicked. The whole plan is shown
  before anything changes, and one Undo takes it back.
- **Patches follow the network,** not one computer's network card. A show
  built on one console opens on another, or on the same laptop after its
  address changed, already patched.
- **Away from the show network, nothing is lost.** Universes whose network
  isn't present are kept offline and reconnect by themselves within a few
  seconds of the network coming back.

## Watching nodes during the show

Problems show in the readiness footer, on the universe's row in
Connections and in the log, and clear by themselves once fixed:

- **Can't send:** "Art-Net to 172.18.2.50: not reachable since 20:14".
- **A node stops answering:** three missed polls in a row (about 9 s).
- **Port faults the node reports:** a short on a DMX line ("DMX output
  short"), or a port that has stopped outputting.

They are judged, not echoed, so a brief hiccup doesn't flicker the footer.
A node on another subnet gets its own poll every few seconds so it can be
watched too. sACN receivers don't answer, so for sACN only "can't send" is
shown.

## Only on the rig network

A laptop that is also on a school's or a venue office's network must not
put show traffic there. Each show can name its **rig networks**, and
Art-Net, sACN, OSC and WLED output then goes out only on those. Anywhere
else, output is held, with the patch kept as it is, and it resumes by
itself on the rig network. The footer says so in red, and **Transmit
Anyway, This Session…** overrides it after asking.

## RDM

A node's row in Connections says **RDM** or **no RDM**, from what the node
reports. Some nodes send a noisy status byte, so the flag only changes
once the node has said the same thing several replies running. Finding
and setting up RDM fixtures from the app is not part of qlcconsole yet.

## Where to read more

The full detail is in the user guide (also **F1** in the app):
[setting up a new Art-Net node](../../../docs/features/connections.md#setting-up-a-new-art-net-node),
[when an output is in trouble](../../../docs/features/connections.md#when-an-output-is-in-trouble),
[only transmit on the rig network](../../../docs/features/connections.md#only-transmit-on-the-rig-network)
and [patches follow the network](../../../docs/features/connections.md#patches-follow-the-network).
