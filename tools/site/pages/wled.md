---
slug: wled
title: WLED
menu_order: 5
parent: features
toc: yes
---
[WLED](https://kno.wled.ge/) runs on small Wi-Fi LED controllers: lanterns,
pixel strings, props, a strip along a set piece. QLC+ 4 already drives a
WLED as an Art-Net or sACN receiver, like any DMX device. qlcconsole keeps
that and adds more around it. It can talk to a WLED in its own language,
find WLEDs on the network, check that each one is set up the way the show
drives it, and run WLED's own effects as part of a look.

## Three ways to connect a WLED

You pick the connection when you add the fixture. A show can mix all three.

<div class="qc-conn" markdown="1">
<section markdown="1">
#### WLED's JSON API

**Network (WLED, JSON over Wi-Fi)**

**Sends:** WLED's own JSON state, only when the look changes.

**Best for:** lanterns and props that run WLED's effects. Wi-Fi traffic
stays small, Hold can freeze an effect, and backup lanterns follow the
primary.
</section>
<section markdown="1">
#### Art-Net

**Network (ArtNet/sACN)**, sent as Art-Net

**Sends:** a DMX stream, in WLED's Effect, Single RGB or Single DRGB mode,
or as its pixels (Multi RGB or RGBW).

**Best for:** a WLED beside other Art-Net gear, or every LED as a head of
its own.
</section>
<section markdown="1">
#### sACN (E1.31)

**Network (ArtNet/sACN)**, sent as sACN

**Sends:** the same DMX modes as Art-Net, unicast to the device.

**Best for:** the same jobs on an sACN network.
</section>
</div>

**Coming in 0.7: DDP**, WLED's own pixel protocol. A WLED's LEDs go out
as one run, with no universes to plan.

## WLED's own connection

Pick **Network (WLED, JSON over Wi-Fi)** as the connection, and the WLED
gets a universe of its own, aimed at its IP address. No Art-Net is involved.

- **Only changes are sent.** A held look goes once and then nothing more.
  When only the brightness changes, only the brightness goes.
- **A snap is a snap.** A cut reaches the WLED on the same GO as the DMX
  fixtures, a few milliseconds behind plus the Wi-Fi's own delay.
- **Fades follow the cue.** A fade goes as the show's own steps, up to
  about ten a second, blended on the device. It keeps the cue's time and
  curve, and pauses or crossfades with it.
- **Backup lanterns.** A universe can drive up to 16 devices. Backups show
  the same look as the primary, with nothing programmed twice. If one
  stops answering, the others carry on and the footer names the silent one.
- **Live pixels.** The Lighting Studio and the Rig Overview ask the WLED
  what its LEDs are showing and draw that.
- **Locate** flashes a WLED in the Locate colour, even mid-effect, then
  puts it back on the look.

## Every LED as a head (Art-Net or sACN)

Pick a WLED definition with an Art-Net or sACN connection, and the mode
list adds **Pixels (Multi RGB)** and **Pixels (Multi RGBW)**. Every LED
becomes a head of its own, so pixel effects, the RGB Matrix and the pixel
paths light each LED on the show's own timing.

- **The LED count is read from the device** as soon as you type its IP,
  along with whether its LEDs have white.
- **Long strings span universes the way WLED does:** 170 RGB or 128 RGBW
  LEDs each. The patch takes a run of free universes and says how many.
- **Pixel paths** place each LED where it really hangs: round a fountain,
  across a box's front, up a wand, or in sprinkle loops. **Write
  Segments…** sets the WLED's segments to match, with no need for its web
  page.

## Found, patched and set up from the app

- **Found on the network.** WLEDs announce themselves (mDNS). The ones the
  show doesn't have yet are greyed in the Fixture Manager's Inventory.
  Right-click ▸ **Patch** makes the fixture with its name, IP, LED count
  and a universe of its own.
- **Followed by hardware address.** A WLED that comes back at a new IP is
  recognised by its MAC, and the fixture follows it.
- **Set up when you patch it.** Patching a universe to a WLED sets the
  device up in the same step: its name, no WLED sync, dark at power-on, a
  brightness limit from the fixture's Max draw, and no stray streams
  taking it over. The settings say what was changed.
- **Checked while you work.** Every 30 seconds each WLED's own settings are
  read and compared with how the show drives it: its protocol, universe,
  address, DMX mode and LED count. A mismatch shows in the footer and on
  the fixture. **Fix on Device…** shows exactly what it would change, and
  writes it only when you agree.
- **Weak Wi-Fi is flagged.** A WLED that doesn't answer, or answers below
  −75 dBm, is listed by name in the readiness footer before the house
  opens.

## WLED's effects in a look

The look editor's **WLED** tab runs an effect **on the device itself**,
with its speed, intensity, palette and the look's three colours. Every
other fixture in the same look runs qlcconsole's own version of that
effect: 160 of them, every 1D effect WLED has, sound-reactive ones
included. So the WLEDs and the rest of the rig move together.

- **Palettes show their colours**, read from the WLED itself so they match
  its firmware, and still there with the device switched off.
- **Runs and Hold** work on the device: run an effect once, then let go
  or freeze it on its last frame. Freezing needs WLED's own connection.
- **A colour look puts a WLED on Solid**, so an effect from an earlier cue
  never lingers.

## Where to read more

The full detail is in the user guide (also **F1** in the app):
[WLED output](../../../docs/features/connections.md#wled-output),
[a WLED as its LEDs](../../../docs/features/fixture-manager.md#network-fixtures-one-ip-each),
[WLED effects](../../../docs/features/build.md#wled-effects) and
[pixel paths on a WLED](../../../docs/features/lighting-studio.md#pixel-paths-on-a-wleds-own-leds).
