---
slug: stage-networks
title: Stage networks
menu_order: 3
parent: hardware
---
How the signal gets from the computer to the lights, for a small show, a
medium one and a large one. Each grows into the next, and the lights and
DMX cable you have carry on.

| Your show | Build this |
|---|---|
| A classroom, band or small stage: about 32 lights, 512 channels | [Small: one DMX line](#small-one-dmx-line) |
| A musical, show choir or club: lights in several places | [Medium: a node in each place](#medium-a-node-in-each-place) |
| Several trusses, pixels, or a tour | [Large: a switch in each place](#large-a-switch-in-each-place) |
| A rolling set, or a spot no cable reaches, with any of them | [Wireless DMX](#wireless-dmx) |
| Crew phones, a tablet or WLED props, with any of them | [Where Wi-Fi fits](#where-wi-fi-fits) |

The three rigs are examples to copy from. We haven't built them exactly as
drawn. The limits are the industry's, [with their sources](#where-the-limits-come-from).

## Small: one DMX line

![A small show: the computer to a USB DMX interface by USB, then DMX cable to a splitter, which feeds a line of three front lights and a line of three back lights, each ending in a terminator](../assets/stage-small.png)

#### Connect it

Start without the splitter: the interface, then one cable from light to
light, and a terminator on the last. [Your first rig](/getting-started/first-rig/)
does it step by step, with a shopping list.

#### Make it bigger

- **Lights on two sides, or more than 32:** add a DMX splitter. Each output
  is a new line, with its own 32 lights and its own terminator. A Y-cable
  can't do that. All the lines share the same 512 channels.
- **A long way to go:** plan on up to about 1,000 ft (300 m) a line.
- **Nowhere to run a cable:** [wireless DMX](#wireless-dmx) stands in for one
  run.
- **More than 512 channels:** time for a network, below.

#### If something's wrong

| You see | Look at |
|---|---|
| Nothing lights | Is the interface in **Connections**? Then the first cable |
| It's dead or flickering after one light | The cable out of that light, then the next light |
| Everything flickers | The terminator, then any microphone cable in the line |
| One light does the wrong thing | Its address and its mode |

**Can't find it?** Unplug the line halfway along and put the terminator
there. If the first half is steady, the fault is in the second.

## Medium: a node in each place

![A medium show: the computer at 172.18.2.10 and a switch by the console, joined by network cable. The switch feeds three nodes, on the front truss at 172.18.2.21, stage left at .22 and stage right at .23. Each node has two DMX lines of lights](../assets/stage-medium.png)

One network cable carries every universe, and a
[node](/features/art-net-nodes/) turns it back into DMX right beside the lights.

| Part | In this example |
|---|---|
| Gigabit network switch, 8 ports | One. A plain one is fine, with no router and no internet |
| Art-Net nodes, 2 ports or more | Three. Each port is one universe and one DMX line |
| Network cable, Cat 5e or better | Four, each up to 328 ft (100 m) |

#### Connect it

1. **Plug the computer and every node into the switch.**
2. **Give each one a fixed address**, as in the picture, and write it on a
   label. The mask is `255.255.255.0` on all of them. You set a node's on
   its own buttons. [The app can too](/features/art-net-nodes/#a-new-node-out-of-the-box),
   but we've only tested that on a simulated node.
3. **Find the nodes.** In the **Connections** tab, press **Rescan** and they
   appear.
4. **Make a universe for every DMX line,** six here. Tick **By universe** and
   **Show unused universes**, then right-click ▸ **Add Universe** until you
   have them all.
5. **Patch each node.** Ctrl-click its two universes (⌘-click on a Mac),
   right-click ▸ **Patch 2 Selected Universes to…**, then choose **ArtNet**,
   your network port, the node and its first port. They then go to that node
   alone.
6. **Settings ▸ General ▸ Network**: set **This show's rig networks** to
   `172.18.2.0/24`. The app then sends DMX on that network only, whatever
   else the computer joins.

#### Make it bigger

- **Another place:** one more node on the switch, with the next address and
  universes of its own. The rest stays as it is.
- **One cable up the truss:** some nodes take their power from the network
  cable, given a PoE switch. The Pknight CR041R we use is one, by its maker's
  specification.
- **Keep two ports free:** one to grow, one for a laptop when you're hunting
  a fault.

#### If something's wrong

Start at the computer and work outward.

| You see | Look at |
|---|---|
| No light on the switch's port | That cable, or the power at its far end |
| The node isn't in **Connections** | **Rescan**. Still missing? Check its power. It may be [on another network](../../../docs/features/connections.md#setting-up-a-new-art-net-node) |
| The footer says the node *stopped answering* | Its power, then its network cable |
| The footer says *DMX output short* | The DMX line on that port |
| The node answers, but its lights are dark | The universe number. Art-Net counts from 0 and sACN from 1, so Universe 1 starts out as Art-Net 0 |
| A Mac reaches no node at all | **System Settings ▸ Privacy & Security ▸ Local Network**: turn on qlcconsole, then reopen it |

Past the node it's a DMX line, so the small show's list applies.

## Large: a switch in each place

![A large show: the computer and a main switch by the console. The main switch feeds a switch on the truss, one stage left and one stage right. Each of those feeds its own gear: 4-port nodes and pixel tubes, numbered by place, .21 and .22 on the truss, .31 and .32 stage left, .41 and .42 stage right](../assets/stage-large.png)

The same idea, one step up. Our own show rigs have a 4-port node on every
truss, two pixel tube controllers and 24 [OLA bridges](/features/ola/), all on
Art-Net.

#### Connect it

- **Make a star.** Cable each place's switch straight back to the main one.
  Never cable switches in a ring: the loop can stop the whole network.
- **Number by place,** so an address tells you where to walk: the 20s are
  the truss, the 30s stage left, the 40s stage right.
- **Use managed switches.** They show every port on one page, and can keep
  rig and crew apart on the same cables (VLANs). Turn off **Energy Efficient
  Ethernet**.
- **Send Art-Net to each node's own address.** It's what choosing a node in
  Connections does. sACN multicast needs both **IGMP snooping** and a
  **querier** on the switches, or it goes to every port.
- **More than 328 ft between switches?** Use fibre.

Speed isn't the problem: 100 universes need about 24 of a gigabit switch's
1,000 megabits a second.

#### Draw it first

In the Lighting Studio, **Add ▸ Add Network Node** puts your nodes on the
plot and draws each DMX run. **More ▸ Print & Reports ▸ Network Report…**
lists every node, port and universe. Tape a copy inside the rack.
[How it works](../../../docs/features/lighting-studio.md#network-nodes-and-cable-runs).

#### If something's wrong

| You see | Look at |
|---|---|
| Everything in one place is out | That place's switch: its power, then its cable to the main one |
| One node is out | The medium show's list |
| Everything stops at once | Unplug the last cable you added, in case it made a loop. Then the main switch's power |
| A node has died | Its spare. **Retarget N Selected Universes…** in Connections moves its universes in one step |

Carry a spare switch and a spare node, already set up and labelled.

## Wireless DMX

![Two groups side by side. Yours: a DMX cable from the interface or node to a transmitter set to red, which sends by radio to two receivers set to red, one for the lights on a rolling set and one for the lights no cable reaches. Another group's transmitter and receiver are both set to blue](../assets/stage-wireless.png)

A transmitter and its receivers stand in for one run of DMX cable. They use a
radio of their own, not your Wi-Fi.

We use the small plug-in kind, such as Donner's, on some things. It works fine
as long as no other group nearby is using it. If one is, agree on the colours.

#### Connect it

1. **Plug the transmitter in where the cable would go:** the interface, a
   splitter or a node's port. Nothing changes in the app.
2. **Choose its colour** with the small button on it: red, green, yellow, blue,
   purple, cyan or white.
3. **Set every receiver to the same colour.** They all carry the same 512
   channels.
4. **Write the colour on tape** on each one. The light shows that colour only
   until there's signal. Then a receiver blinks green. A transmitter may
   blink red.
5. **Put each receiver high up,** where it can see the transmitter, and a
   terminator on the last light after it.

#### Agree on the colours

A receiver follows any transmitter set to its colour, even another group's. At
a festival or a competition, ask who else has wireless DMX before you set up,
and give every transmitter a colour of its own. A second universe takes a
second transmitter, so it takes a second colour too.

#### Keep hazards on cable

No flames, pyro, CO₂, confetti, lasers, motors or lifts on wireless DMX. If the
link drops, your stop may never reach them.

#### If something's wrong

| You see | Look at |
|---|---|
| The lights do another show, or flicker between two | Another transmitter on your colour. Pick a free one, and change every unit |
| A receiver stays on its colour, with no green blink | It has no signal. Is it on the transmitter's colour, and does the transmitter have power and DMX? |
| It drops out | Move it nearer, or higher. People and scenery block it |
| It was fine until the house filled | Phones and Wi-Fi share its 2.4 GHz air. Put your crew Wi-Fi on 5 GHz |
| It dies partway through the night | The receiver's battery, if it has one |

Where you can, leave a DMX cable ready to plug in instead.

## Where Wi-Fi fits

![Two networks on one computer. By cable, the rig switch at 172.18.2.x feeds the nodes and a rig Wi-Fi for a tablet and WLED props. By another cable, a crew Wi-Fi at 10.20.0.x serves the spotters' and the crew's phones. The house Wi-Fi is on its own, and not for the show](../assets/stage-wifi.png)

**Art-Net and sACN go by cable. People go by Wi-Fi.** Wi-Fi never checks that a broadcast
arrived, sACN multicast included, and a full house of phones shares the same air.
The jobs below send little, and send it again if it's lost.

| Job | Which Wi-Fi |
|---|---|
| [Spotters' phones](/features/spotters-and-hazards/) and crew calls | **Crew Wi-Fi**, on its own network |
| [GO or focus from a tablet](../../../docs/features/gamepad-remote.md), and [WLED](/features/wled/) props on their JSON connection | **Rig Wi-Fi**, on the rig switch, with a password only you have |
| Downloads and updates | **House Wi-Fi**, before the day of the show |

#### Connect it

1. **Give the crew a small Wi-Fi router of their own,** with no internet. Cable
   one of its LAN ports to a second network port on the computer (a USB
   adapter will do), or join it with the computer's own Wi-Fi.
2. **Use different numbers from the rig.** Give the computer a fixed address,
   such as `10.20.0.1`, and set the router's own to `10.20.0.2`. Let it hand
   out addresses from `10.20.0.100` up. The printed QR codes hold the
   computer's address.
3. **File ▸ Show Settings ▸ Crew**: pick it as the **Phones' network**. Phones
   on it get the spotter and crew pages only.
4. **Walk each phone** to where its person will stand, and try it there.
5. **A rig Wi-Fi** is another small router, one of its LAN ports to the rig
   switch. Set its own address to `172.18.2.2`, and let it hand out addresses
   from `172.18.2.100` up, clear of the computer and the nodes.

On a USB DMX rig the crew Wi-Fi is the only network you need. In full:
[Setting up a crew network](../../../docs/features/show-control.md#setting-up-a-crew-network).

#### If something's wrong

| You see | Look at |
|---|---|
| A phone can't open the page | Is it on the crew Wi-Fi, not the house's or mobile data? |
| A phone says there's no internet | That's right. Tell it to stay connected |
| Every QR code stopped working | The computer's address changed. Set it back, or print them again |
| It drops out in one spot | Raise the router, or move it nearer |
| A WLED doesn't answer | The footer names it, and says when its Wi-Fi is weak |

## Before the house opens

**[Before the House Opens](../../../docs/features/dress-rehearsal.md)** checks
that every universe reaches its node, and warns you if DMX is going out over
Wi-Fi.

## Where the limits come from

- **32 lights and 1,000 ft a line, 328 ft a network cable:** Enttec on
  [lights](https://support.enttec.com/dmx/dmx-basics/how-many-fixtures-on-one-dmx-line)
  and [distance](https://support.enttec.com/dmx/dmx-basics/how-far-can-you-run-dmx-cable);
  ETC on [DMX cable](https://support.etcconnect.com/ETC/FAQ/DMX-512-Info).
- **Switches, stars and loops:**
  [Enttec](https://support.enttec.com/dmx/edmx-art-net-sacn-networking/art-net-network-design-unicast-broadcast-switches)
  and [ETC](https://www.etcconnect.com/WebDocs/Controls/EosFamilyOnlineHelp/en/Content/03_Eos_System_Requirements_and_Setup/Eos_Network_Requirements/Basic_Managed_Network_Requirements.htm).
- **Wireless DMX:** two makers' sheets on the
  [colours and lights](https://cdn.shopify.com/s/files/1/0606/3338/3062/files/Manual_-_Wireless_DMX_no_battery.pdf)
  ([the other](https://www.superlightingled.com/PDF/SKYDANCE/DM-WT,DM-WR(1).pdf)),
  a [QLC+ forum thread](https://forum.qlcplus.org/viewtopic.php?p=61520) on how
  a receiver picks a transmitter, City Theatrical on
  [range](https://citytheatrical.com/publications/what-is-wireless-dmx), ETC on
  [2.4 GHz](https://support.etcconnect.com/ETC/Power_Controls/ColorSource_Relay/Avoiding_Wireless_Interference_With_ColorSource_Relay)
  and Cameo on [hazards](https://www.manualslib.com/manual/2532625/Cameo-H1-D.html?page=10).
- **Wi-Fi and broadcasts:** the internet standards body's
  [RFC 9119](https://www.rfc-editor.org/rfc/rfc9119.html).
- **Speed:** our own Art-Net at its most, 50 full frames a second for every
  universe.
