# Keycap and pad labels for the PMJ Black 1 and the Akai pads

Research note, 2026-11-29. Not built. Items marked VERIFY could not be
confirmed from the web and need a look at the unit.

## 1. What the PMJ Black 1's keys are

**Pinned down 2026-12-25 (the owner):** the board is PMJ Controller's
[Blackout X1](https://pmjcontroller.es/producto/blackout-x1/). Its page lists
54 Cherry MX Red keys, 11 Alps faders and 4 Bourns encoders in a case 279 mm
wide, 302 long and 73 high. The app shows it as the PMJ Blackout X1; its input
profile keeps the name PMJ Black 1, which saved shows hold. The rest of this
section was written before that was known.

What the maker's sibling boards say:
- The MidiKey page (also OpenDeck-based) lists **Cherry MX Red** switches with
  **backlit buttons** in orange, white or blue.
- Buyers send the button names after ordering and PMJ prints them at no
  charge, so PMJ already does custom legends.
- Extra buttons are priced in **1x1, 1x1.5 and 1x1.75** sizes, which means
  ordinary keyboard-unit caps.
- The PMJ pages give no keycap profile, material or per-key size.

The repo gives no hardware hint. `PMJ-Black-1.layout.json` was a schematic
then (to scale since 2026-12-25) and the docs only discuss roles and LEDs.

So the working assumption is **MX stem, 1u caps (about 18 x 18 mm top, 18.5 to
19 mm pitch), caps removable**. VERIFY on the unit:
1. Pull one cap straight up. A cap puller or a thumbnail and a wobble works.
   Look at the stem: a "+" cross means MX or MX-compatible. A flat "H" or
   rectangular stem means something else, such as Choc or Alps.
2. Measure the cap's top face and the key pitch with calipers.
3. Look at where the LED sits. A **south-facing LED** is under the switch's
   lower edge, so side-lit caps (below) matter. A centre LED lights the whole
   cap.
4. Check the cap colour. Black opaque caps with shine-through legends mean
   the stock caps are double-shot.
5. Photograph the label a PMJ-printed key carries. That tells which print
   method PMJ uses, and you can simply ask them to reprint.

## 2. Custom labels for backlit MX keys, cheapest to best

| | Option | Per key | Lead | What we print | Backlight |
|---|---|---|---|---|---|
| a | **Relegendable two-piece caps.** Adafruit 5039 (10-pack, off-white base, clear cover, 18 x 18 x 8 mm), also sold by Little Bird. The cover pops off, a paper or film insert goes under. | about $4 to 5 (10-pack $4.95 each for 1 to 9 packs, $3.96 at 100) | days | Insert about **14 x 14 mm** (measure the window; the cover's opening is smaller than the cap) | **Opaque white base blocks most light**: it becomes under-glow only. Use a translucent-base relegendable, or pick option b. |
| b | **Clear (unprinted) MX caps + a printed film inside or under the cap.** Adafruit 5068, 12-pack of clear DSA caps. A letter is printed on clear film or clear label stock and stuck on the cap's underside or top. | about $1 to 1.50 plus label | days | Same insert size, black or white ink on clear | **Best light, fully clear.** Ink density sets the glow. White-ink or black-knockout (light through the text) both work. |
| c | **Custom-printed caps.** Double-shot PBT or ABS shine-through sets (Keychron Cherry-profile double-shot set, about $34 per 121 keys) are stock legends only. A custom service means a one-off double-shot (very costly), UV print on clear caps, or dye-sub on white PBT (which is not translucent, so it will not shine through). Laser-etched shine-through on black caps is the real "light through the letters" look. | about $5 to $15 each | 1 to 4 weeks | Artwork only, in the service's own template | Works only for shine-through (etched or double-shot). Ask PMJ: they already print legends. |
| d | **Clear laser/inkjet transparency or label stock on frosted caps.** See section 3. | pennies | same day | Cut label per cap, about 13 to 15 mm | Works, mostly on frosted caps. |

Notes:
- Two-piece caps are fine for the quick start. Fully clear caps (b) are what
  stops the backlight dying.
- An insert in a relegendable cap sits **behind** a clear cover, so it reads
  from the front: **no mirroring** for a paper insert read through the top.
  Mirror only if the print is on the underside of a clear piece read through
  the plastic (see output rules).
- Laser print on transparency film gives a denser black than inkjet and does
  not run. Print white text on a dark field if the LED is weak, since
  light must pass through the text.
- Second-source by the dozen: Pimoroni (16-pack Kailh-style caps), Adafruit,
  Little Bird, and the Deskthority relegendable wiki page as a reference.

## 3. Frosted RGB pads: Akai APC64, APC40 mkII, APC mini mk2

**Pad sizes: not found from the web.** VERIFY by measuring the unit. From
memory only, the APC mini mk2 pads are roughly **17 x 17 mm** on a 19 mm pitch
and the APC40 mkII clip pads are about **19 to 22 mm** square (not citable;
measure each).

Best stock, from user reports (no controlled test found):
- **Clear matte or gloss vinyl label sheets** (inkjet or laser, A4 or letter).
  A vMix user printed words on clear letter-size labels and cut them to fit
  an APC mini ("works like a charm"). DJTechTools users making Launchpad
  overlays said all of it must be clear because of the pad LEDs.
- Choose **laser-compatible clear polyester** for laser printers (inkjet
  clear film smears with fingers unless laminated). Examples to evaluate:
  Avery 5665 / 5666-style clear laser labels (letter) and 3-type clear
  labels from OnlyLabels (clear matte laser/inkjet). Exact part numbers
  were not verified here; buy one sheet of two types and test before a run.
- Wear: pads are pressed hard. A user suggested a clear tape overlaminate
  to keep the ink from rubbing off. Print on the **adhesive side's underside**
  (a mirrored print under a clear top film) if you can find a two-layer
  film, otherwise print normally and overlaminate.
- Never write on the rubber directly (users report it fails).
- Black ink still passes some light on lit APC pads (forum report), but
  white or coloured text on a clear field keeps the pad colour readable.

## 4. Recommendation

1. Pull one cap on the PMJ and check stem, size and LED position (section 1).
2. Cheapest good: **clear MX caps** (Adafruit 5068, $1 to 1.50 each) plus a
   laser-printed clear label inside or on top. Fully clear, any text, same day.
3. Neat and replaceable: a **translucent-base relegendable** cap, not the
   opaque-base Adafruit 5039, whose white base kills the backlight.
4. For a finished product look, ask PMJ to print legends: they already do it
   free at order time; ask for a reprint price for a Black 1.
5. A south-facing LED means choose side-print or edge-lit caps, not centred
   legends.
6. Frosted APC pads: **clear matte laser-compatible label stock**, cut to the
   pad, overlaminate with clear tape. Test two stocks first.
7. Print Key Labels must output a PDF sheet at 1:1 scale for each device.
8. Do not buy anything until the stem and cap size are measured.
9. Do not spend on custom UV or double-shot caps before a trial run.
10. Expect to tune ink density against the LED brightness: provide a
    "dark text / light text" toggle.

## 5. What Print Key Labels... would need to output

- **Profile per device**, each with: label width and height in mm, pitch in
  mm, corner radius, bleed 0.5 mm all round, and an inset safe area of about
  1 mm. Defaults (all VERIFY): PMJ 1u insert 14 x 14 mm on 19 mm pitch;
  APC mini mk2 pad 15 x 15 mm; APC40 mkII pad 17 x 17 mm.
- **Output** as PDF at true scale (no "fit to page"), with a registration
  box and a 1 mm cut mark for each label. Offer Avery-style A4 / Letter pages
  with the grid pre-set. Also offer a per-key SVG for the cutter or printer.
- **Mirror toggle**: off for labels read through a clear top cover or on a
  clear sticker stuck to the top; on only for a print on the underside of a
  clear piece read through the plastic (reverse print).
- **Ink toggles**: "dark text on light" and "light text on dark"; a density
  slider, since backlight has to get through the ink.
- **Text**: the app's job (GO, BACK, STOP, hit name), 1 to 2 lines, auto-shrunk
  to the safe area; a colour dot that matches the lamp colour the surface
  shows for that control.
- Take sizes in millimetres. The Units rule covers lengths the person reads or
  types, so show sizes through MeasurementUnits (feet and inches by default)
  and keep millimetres in storage.

## Sources

- [PMJ Controller MidiKey](https://pmjcontroller.es/producto/midikey/) (Cherry MX Red, backlit, custom button names, 1x1 / 1.5 / 1.75)
- [PMJ Controller site](https://pmjcontroller.es/producto/qlaunch/) (OpenDeck-based products)
- [Adafruit relegendable keycaps 5039](https://www.adafruit.com/products/5039)
- [Adafruit clear MX keycaps 5068](https://www.adafruit.com/products/5068)
- [Deskthority: relegendable key](https://www.deskthority.net/wiki/Relegendable_key)
- [Raymii: relegendable keycaps for a macropad](https://raymii.org/s/blog/Relegendable_keycaps_for_your_macropad.html)
- [Keychron shine-through double-shot PBT set](https://www.keychron.com/products/cherry-profile-double-shot-pbt-shine-through-keycap-set)
- [vMix forum: APC Mini button labels](https://forums.vmix.com/posts/m75309-APC-Mini-Button-Labels)
- [DJTechTools: transparent stickers for Launchpad Mini](https://forum.djtechtools.com/t/transparent-stickers-or-overlay-for-launchpad-mini/67088)
- [DJTechTools: Akai pad label](https://forum.djtechtools.com/t/akai-pad-label/68120)

## Measured on his PMJ Black 1 (2026-11-29)

- Stem: "+" cross, i.e. **Cherry MX** compatible. Caps come off.
- Cap: about **18.5 mm** across, a standard 1u MX cap (18 mm nominal; 19.05 mm pitch is the MX standard).
- So clear 1u MX caps (Adafruit 5068 class) or translucent-base relegendable MX caps fit; the label/insert is printed for a ~14 mm square top face (VERIFY on the chosen cap). Still open: whether the LED sits at the key's lower edge or its centre (decides centred vs south legends).
- **Light: centred** under the PMJ's keys, so legends are centred on the cap.

## Pads measured on his boards (2026-11-29, mm; replaces the VERIFY figures above)

"Span" = across two neighbouring pads, outer edge to outer edge; pitch = span - pad.

| Board | Pad W x H | Span 2 across / 2 down | Gap across / down | Pitch across / down |
|---|---|---|---|---|
| APC mini mk2 | 21 x 10 | 45 / 25 | 3 / 5 | 24 / 15 |
| APC64 | 20 x 20 | 43 / 43 | 3 / 3 | 23 / 23 |
| APC40 mkII clip grid | 27 x 10 | 58 / 24 | 4 / 4 | 31 / 14 |
| APC40 mkII clip-stop row | 16.5 x 10 | — | — | — |

Labels are cut to the pad with ~0.5 mm inset (no bleed onto the rubber between pads); the sheet lays them out at the real pitch so a strip can be stuck in one go.
