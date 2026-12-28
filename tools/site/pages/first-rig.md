---
slug: first-rig
title: Your first rig
menu_order: 4
parent: getting-started
toc: yes
---
Four colour-changing lights, one USB box and a laptop: from an empty table
to pressing GO. The parts cost about $580, and you can start with one light
for about $230.

## What you need

**A computer you have:** a Mac with macOS 12 or later, 64-bit Windows 10 or
11, or a 64-bit Linux PC, with a free USB port.

| Part | About |
|---|---|
| **USB DMX interface:** DMXking ultraDMX MAX, 3-pin | $110 |
| **4 LED par lights:** Chauvet DJ SlimPAR 56 ILS | $400 |
| **1 DMX cable, 25 ft:** Accu-Cable, 3-pin | $17 |
| **3 DMX cables, 10 ft:** Accu-Cable, 3-pin | $42 |
| **1 DMX terminator:** Accu-Cable T Pack, 3-pin | $13 |

US prices from December 2026, before tax and shipping. qlcconsole itself is
[free](/download/). It doesn't run on tablets or most Chromebooks.

**How sure are we?** We picked these from their makers' specifications and
manuals, and checked every step in the app below without the lights
connected. We haven't run this exact set. We have used the ultraDMX Micro,
from the same maker, on several shows.

#### Spend less

- **Start with one light.** Buy the interface, one par and the 25 ft cable.
  Below, set **Quantity** to 1 and skip the steps for the other pars. Add the
  terminator when you add lights.
- **Use lights you have.** Any light with a DMX input will do. Look
  for its model in the app's list.
- **Buying another par?** Look for DMX in and out, a display to set its
  address, and power in and out. Then check that its model is in the app's
  list, which has almost 1,800.

#### Where to buy

- **Interface:** [DMX Pro Sales](https://dmxprosales.com/products/dmxking-ultradmx-max) ·
  [DMXking's list of shops](https://dmxking.com/buy)
- **Lights:** [Chauvet DJ](https://www.chauvetdj.com/products/slimpar-56-ils/) ·
  [Music & Arts](https://www.musicarts.com/chauvet-slimpar-56-ils-wash-light-main0538855) ·
  [I DJ Now](https://www.idjnow.com/chauvet-dj-slimpar-56-ils-light.html)
- **Cables:** [Guitar Center](https://www.guitarcenter.com/American-DJ/3-Pin-DMX-Lighting-Cable.gc), 10 ft and 25 ft
- **Terminator:** [Monkey Wrench Productions](https://store.monkeywrenchpro.com/dmx-cable-accu-cable-term-term-pack-terminator-t-pack/)

Plain links. We earn nothing from them. Other interfaces are on
[USB DMX interfaces](/features/usb-dmx/).

## Plug it together

![The wiring: the computer to the USB DMX interface by USB, then one line of DMX cable through par 1 at address 1, par 2 at address 8, par 3 at address 15 and par 4 at address 22, with a terminator on the last](../assets/first-rig-wiring.png)

1. Stand the lights on the floor, or on a table, where they won't be kicked.
2. Plug each light into the wall. These pars can also pass power from one to
   the next.
3. Run the 25 ft DMX cable from the interface to **DMX in** on the first
   light.
4. Go from **DMX out** on each light to **DMX in** on the next. It is one
   line, so never split it with a Y-cable.
5. Put the terminator in **DMX out** on the last light. It stops the signal
   echoing back, which can make lights flicker.
6. Plug the interface into the computer.

**Use DMX cable, not microphone cable.** The plugs are the same, but a mic
cable can garble the signal on a longer run.

**Hanging lights over people** needs a clamp rated for the light, a safety
cable on every one, and someone who has done it before.

## Give each light its address

Each par listens to seven channels, so each one starts seven after the last.

| Light, in 7-CH mode | Address |
|---|---|
| Par 1 | 1 |
| Par 2 | 8 |
| Par 3 | 15 |
| Par 4 | 22 |

On the back of a SlimPAR 56 ILS, press **MENU** until it shows **7-CH**, then
**ENTER**. Use **UP** and **DOWN** to set the address, then **ENTER**.

## Get light

1. [Install qlcconsole](/download/) and open it. It starts with an empty show.
2. **Connections** tab: click **Universe 1**. Set **Protocol** to **DMX
   USB**. Your interface's name shows under it.
3. **Fixtures** tab: click **Add and Patch a Fixture…** and search for
   `SlimPAR 56`. Open **Chauvet** and pick it: the ILS model uses the same
   seven channels. Set **Name** to `Par`, **Mode** to **7-Ch**, **Address** to
   1 and **Quantity** to 4, then **OK**.

    ![Add fixture: SlimPAR 56 picked under Chauvet, named Par, 7-Ch mode, address 1, quantity 4](../assets/first-rig-add-fixture.png)

4. Back in **Connections**, where Universe 1 is still selected, press
   **Test**. On the map, double-click channel **7** (Par 1's
   dimmer) and type `255`, then do the same on channel **1** (its red).

    ![The channel map in Test: Par 1's red and dimmer at 255](../assets/first-rig-test.png)

5. **Par 1 turns red.** The app calls it Par #1. Try channels 8 and 14 for Par 2. Press **Test** again
   to let everything go.

## Make two cues and press GO

1. **Fixtures** tab: click the first par, Shift-click the last, right-click ▸
   **Selection ▸ Create Fixture Group from Selection…**. Name it `Pars` and
   press **Create**.
2. **Show Tree** tab: **+ Production**, name it, **OK**. Then **+ Cue List**,
   name it `01-First`, **OK**.
3. **+ Cue**, type `Blue`, press Return. In the Library on the left, open
   **All ▸ Groups** and drag **Pars** onto the dashed box.
4. Click **Pars** under the cue. Its settings open on the right. On the **Colour** row, **⋯ ▸ Colour…**, pick
   a blue, **Apply**. On the **Dimmer** row, **⋯ ▸ Level…**, type `80`,
   **Apply**. The lights turn blue. A light needs both a colour and a level.
5. Click the cue **1.0.0 Blue**, then **+ Cue**, and name it `Warm`. On the right,
   set its **Fade in** to `3`.
6. Open **1.0.1 Warm** in the tree and click its grey **Pars** row: grey means
   it carries on from the cue before. Set its **Colour** to
   orange the same way, then **Apply**.

    ![The Show Tree: the Pars row under 1.0.1 Warm is picked, its Colour row is on the right, and the colour picker below is on orange](../assets/first-rig-colour.png)

7. **Run** tab: press **GO** for blue, and **GO** again to fade to orange over
   three seconds. The app offers **Switch to Operate**, which locks the show
   for a performance; you don't need it yet.
8. **File ▸ Save As…** to keep it.

![The Run tab: cue 1.0.0 Blue is on, 1.0.1 Warm is next with a 3 second fade, and the big green GO](../assets/first-rig-run.png)

## No light?

- **DMX USB isn't in the Protocol list:** the interface isn't seen. Unplug it,
  plug it back in and press **Rescan**. On Linux your user may need to be in
  the `dialout` group; log out and in after adding it.
- **Nothing lights:** check that each light is on and shows its address, not
  a colour program. A par needs its dimmer up as well as a colour.
- **The wrong light answers:** two addresses are swapped. Compare each display
  with the table above.
- **All flicker:** check the terminator, then swap the cables one at a time.

More in [Troubleshooting](../../../docs/features/troubleshooting.md).

## Where to go next

- **Learn to light a song:** [the course](/course/) starts with no rig at all.
- **More pars:** carry on down the same line, to about 32 lights or 512
  channels, whichever comes first.
- **Lights in several places, or more than one line:**
  [Stage networks](/hardware/stage-networks/).
- **Lights with an IP address:** [Art-Net and sACN nodes](/features/art-net-nodes/).
- **LED strings and props:** [WLED](/features/wled/).
- **Real faders and a GO key:** [which board for which job](/features/which-board/).
