---
slug: usb-dmx
title: USB DMX interfaces
menu_order: 7
parent: features
toc: yes
---
A USB DMX interface plugs into the computer and gives you one DMX line,
with no network to set up. It's the simplest rig: a laptop, one cable,
the lights. qlcconsole uses QLC+ 4's DMX USB support, so the
interfaces QLC+ drives work the same here, on Mac, Windows and Linux.

New to this? [Your first rig](/getting-started/first-rig/) goes from the
shopping list to pressing GO.

## Tested here

| Interface | Status |
|---|---|
| DMXking ultraDMX Micro | Used on several shows. It works well. |
| Enttec DMX USB Pro | Just arrived. Testing now. |

QLC+'s DMX USB plugin also drives the Enttec Open DMX USB, Eurolite
USB-DMX512 PRO, DMX4ALL NanoDMX and Stageprofi, plus Peperoni, uDMX and
Velleman interfaces through their own plugins. We haven't run those
ourselves yet.

## Where to buy

- **DMXking ultraDMX Micro:** the shops we checked now carry the
  **ultraDMX MAX** instead, which we haven't run ourselves:
  [DMXking's list of shops](https://dmxking.com/buy) ·
  [DMX Pro Sales](https://dmxprosales.com/products/dmxking-ultradmx-max)
- **Enttec DMX USB Pro:** [Enttec](https://www.enttec.com/product/dmx-usb-interfaces/dmx-usb-pro-professional-1u-usb-to-dmx512-converter/) ·
  [Thomann](https://www.thomannmusic.com/enttec_dmx_usb_pro_interface.htm)

Plain links, checked in December 2026. We earn nothing from them.

## What qlcconsole adds

- **An interface that stops taking data says so.** If a USB interface
  refuses every frame for a second (it was unplugged, or its driver gave
  up), the footer shows *DMX USB … : not taking data since 20:14:05*. The
  message clears once frames have gone through for 3 seconds.
- **The last frame reaches the lights.** When you re-patch, hold or
  unpatch a universe, the interface sends its final frame before the port
  closes, so the lights don't freeze on the frame before.
- **It's on the patch at a glance.** In Connections ▸ By universe, the
  universe's row shows **D** for DMX USB, followed by the interface's name.

In full, in the user guide (also **F1** in the app):
[an output in trouble](../../../docs/features/connections.md#when-an-output-is-in-trouble).
