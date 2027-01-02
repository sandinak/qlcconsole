---
slug: wled
title: WLED
menu_order: 5
parent: features
toc: yes
---
[WLED](https://kno.wled.ge/) runs small Wi-Fi LED controllers: lanterns,
pixel strings, props. QLC+ 4 already drives a WLED over Art-Net or sACN,
like any DMX device. qlcconsole keeps that, and adds WLED's own language,
finding and checking WLEDs on the network, and WLED's effects in a look.

## Three ways to connect

Pick one when you add the fixture. A show can mix all three.

<div class="qc-conn" markdown="1">
<section markdown="1">
#### WLED's JSON API

**Network (WLED, JSON over Wi-Fi)**

Sends only what changed. Best for lanterns and props running WLED's own
effects, with backups that follow the primary.
</section>
<section markdown="1">
#### Art-Net

**Network (ArtNet/sACN)**

A DMX stream, or every LED as a head of its own. Best beside other
Art-Net gear.
</section>
<section markdown="1">
#### sACN (E1.31)

**Network (ArtNet/sACN)**

The same as Art-Net, unicast, for an sACN network.
</section>
</div>

**Coming in 0.7: DDP**, WLED's own pixel protocol: a WLED's LEDs go out
as one run, with no universes to plan.

## Where to buy

WLED is free software that runs on many makers' controllers. The WLED
project keeps a [list of controllers](https://kno.wled.ge/basics/compatible-controllers/),
with the ones sold with WLED already installed first.

Plain links, checked in December 2026. We earn nothing from them.

## What each connection gives you

| | JSON | Art-Net or sACN |
|---|---|---|
| A snap lands on the same GO as the DMX rig | ✓ | ✓ |
| Fades keep the cue's time and curve | ✓, about ten steps a second, blended on the device | ✓, 50 frames a second |
| Traffic on Wi-Fi | Only changes; a held look sends nothing | A steady stream |
| Backups: up to 16 devices show one look | ✓ | |
| Hold freezes a WLED effect | ✓ | |
| Every LED as a head, for pixel effects | | ✓ |

A long pixel string spans universes the way WLED does, 170 RGB or 128
RGBW LEDs each, and the patch takes the run of universes for you.

## Found, set up and checked by the app

- **Found:** WLEDs announce themselves, and the ones the show doesn't
  have yet wait greyed in the Inventory. **Patch** fills in name, IP and
  LED count, and a WLED that moves to a new IP is followed by its MAC.
- **Set up as it's patched:** no WLED sync, dark at power-on, a
  brightness limit, no stray streams.
- **Checked every 30 seconds** against how the show drives it.
  **Fix on Device…** shows what it would change before it writes.
- **Weak Wi-Fi** (below −75 dBm, or no answer) is named in the footer
  before the house opens.

## WLED's effects in a look

The look editor's **WLED** tab runs an effect on the device itself, with
its palette and the look's colours. Every other fixture in the look runs
qlcconsole's own copy of it: all 160 of WLED's 1D effects, sound-reactive
ones too, so the WLEDs and the rest of the rig move together.
[Try them in your browser](/features/effects/wled-effects/).

In full, in the user guide (also **F1** in the app):
[WLED output](../../../docs/features/connections.md#wled-output),
[a WLED as its LEDs](../../../docs/features/fixture-manager.md#network-fixtures-one-ip-each),
[WLED effects](../../../docs/features/build.md#wled-effects) and
[pixel paths](../../../docs/features/lighting-studio.md#pixel-paths-on-a-wleds-own-leds).
