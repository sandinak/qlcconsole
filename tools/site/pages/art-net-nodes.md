---
slug: art-net-nodes
title: Art-Net and sACN nodes
menu_order: 6
parent: features
toc: yes
---
A node turns the network into DMX lines for your fixtures. QLC+ 4's
Art-Net and E1.31 outputs already drive nodes from any maker. qlcconsole
keeps them and adds the jobs around a node: setting up a new one,
watching it during the show, and keeping show traffic on the rig network.

## Tested here

The nodes on our own rigs, running a real show or the bench.

| Node | DMX ports | Where it runs | What's been checked |
|---|---|---|---|
| Pknight CR041R | 4 | The bench node | Four universes out, found by **Rescan**, problems shown in the footer, and **no RDM** shown correctly (it has none) |
| Pknight CR011R | 1 | Several units | Art-Net out to one universe each |
| Chauvet DJ DMX-AN2 | 2 | Two units, on the show network | Art-Net out to both ports |
| V-Show pixel tube controller | 4 universes | Two, one stage left and one stage right, sold with a set of 16 pixel tubes each | The Dance Hysteria show: 32 tubes, 4 to a universe, 120 channels each |

Any other Art-Net or sACN node should work too. QLC+ 4 drives nodes from
every maker, and qlcconsole keeps that. The list above is only what
we've run ourselves.

## A new node, out of the box

Most nodes ship on 2.x.x.x or 10.x.x.x, or give themselves 169.254.x.x
when there is no DHCP server. **Rescan** finds them anyway and lists them
in amber, with what to do first: *set its IP*.

Right-click it ▸ **Set Node IP Address…** gives it a fixed address, DHCP
or its factory default, with Art-Net's own ArtIpProg, as DMX-Workshop
does. *So far this is tested against a simulated node, not yet on one of
the nodes above.* **Ask the node** reads its settings and changes nothing. Apply shows
the old and new settings and sends once, only when you confirm, and never
as a broadcast.

## Patching

- **Several universes at once:** pick them, pick a node, and they fill
  its ports in the order you clicked. One Undo takes it back.
- **Patches follow the network**, not one computer's network card, so a
  show opens patched on another console or after a laptop's address
  changes.
- **Off the show network, nothing is lost.** Those universes wait offline
  and reconnect a few seconds after the network comes back.

## During the show

Trouble shows in the footer, on the universe's row and in the log, and
clears itself once fixed. A brief hiccup doesn't flicker the footer.

| Trouble | Shown |
|---|---|
| The node can't be reached | *Art-Net to 172.18.2.50: not reachable since 20:14* |
| The node stops answering | after three missed polls in a row (about 9 s) |
| A DMX line is shorted | *DMX output short*, as the node reports it |
| A port stops outputting | that port, as the node reports it |

sACN receivers don't answer polls, so for sACN only *not reachable* is shown.

## Only on the rig network

A laptop that is also on a school's or office's network must not put
show traffic there. Name the show's **rig networks**, and Art-Net, sACN,
OSC and WLED output goes out only on those. Anywhere else it is held, the
patch kept, and the footer says so in red until you're back on the rig.

## RDM

A node's row in Connections says **RDM** or **no RDM**. Finding and
setting up RDM fixtures from the app is **coming in 0.7**.

In full, in the user guide (also **F1** in the app):
[a new Art-Net node](../../../docs/features/connections.md#setting-up-a-new-art-net-node),
[an output in trouble](../../../docs/features/connections.md#when-an-output-is-in-trouble),
[the rig network](../../../docs/features/connections.md#only-transmit-on-the-rig-network)
and [patches that follow the network](../../../docs/features/connections.md#patches-follow-the-network).
