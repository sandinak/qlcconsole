---
slug: ola
title: OLA bridges
menu_order: 8
parent: features
toc: yes
---
[OLA](https://www.openlighting.org/ola/), the Open Lighting Architecture,
turns a small computer such as a Raspberry Pi into a bridge. Art-Net or
sACN comes in from the network, and DMX, pixels or other protocols go
out. It's a cheap way to put a DMX line or a pixel string anywhere a
network cable can reach.

## Tested here

Our show rig has 24 Raspberry Pi 3 Model B boards running OLA. Each one takes
4 universes of Art-Net from qlcconsole and passes them on:

| Out of the Pi | Drives |
|---|---|
| A Fadecandy board | WS2812 pixel strings |
| A USB DMX interface | A DMX line of ordinary fixtures |

To qlcconsole, each Pi is just another Art-Net node. You patch it the same
way as the [nodes](/features/art-net-nodes/), and it works with every
build: Mac, Windows, Linux and the Pi.

## The OLA plugin

The Linux and Raspberry Pi builds can also talk to OLA running on the
same computer, through QLC+'s OLA plugin. The Mac and Windows builds
don't include that plugin. Use Art-Net or sACN to reach an OLA bridge
from those.

## Planned

A check of an OLA bridge's universes and ports from Connections, the way
qlcconsole already checks a [WLED](/features/wled/).
