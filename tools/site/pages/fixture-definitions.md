---
slug: fixture-definitions
title: Fixtures and their definitions
menu_order: 2
parent: hardware
toc: yes
---
To run a light, the console needs its **definition**: a small file that says
which channel is the dimmer, which is pan, what each gobo is and how wide the
beam goes. qlcconsole comes with almost 1,800 of them, from nearly 150 makers,
and keeps track of the ones you add.

## Where definitions come from

| Source | What it gives you |
|---|---|
| **Included** | QLC+'s fixture library, checked for new lights every release, plus some we've added. Pick the maker, the model and the mode, and it's ready. |
| **Your QLC+ 4** | If you've used QLC+ 4 on this computer, your own definitions come across when qlcconsole starts. |
| **A file someone gives you** | Any QLC+ definition (`.qxf`) works. Put it in the Fixtures folder in qlcconsole's user folder and restart. |
| **A show** | A `.qlcc` show file carries every definition it uses that didn't come with the app, so it opens right on another computer. |
| **You** | Make one from the light's manual in the fixture editor. |

**Add Fixture** has a **Source** column that says whether each one is
**Included** or **Local**, meaning yours. If you have your own version of an
included one, yours is used.

## Make or fix a definition

The fixture editor comes with the app. It checks your work as you type and
lists what's wrong or missing, such as two channels with one name or no beam
angle. If a file is broken and won't open, it shows the line and offers
repairs.

Before a show, try a new definition on the real light. A manual can
be wrong about its own channels.

## Keep them up to date

Definitions get corrected over time, and old copies stay behind on your
computer and inside saved shows. **Fixtures ▸ Definition Updates…** finds the
old ones and shows what would change, channel by channel.

- Nothing updates by itself, and every update keeps a backup you can go back to.
- A definition you've customised is never called old.
- A show keeps the version it was built with until you choose to switch.
- An update that would mean re-patching the show is refused, and it names the
  fixtures.

If a definition is missing, the fixture still keeps its real make, model and
mode, and the footer offers to fetch it.

## Your inventory

Start from the list of lights you own or are renting, before any of them has
an address. Place them on the plot, group them and build looks with them, then
patch them all in one go.

- **Folders and groups** keep a big rig tidy: *Movers/Front*, *Pars/Back*.
- **Owner** marks each light as Tour, House or Rental.
- **The patch list** says what hangs where, on which address. Save it as a
  spreadsheet, print it, or print a label for each light.

![The patch list grouped by where each fixture hangs, with its Group by, Show and Owner controls and the export and label buttons](../../../docs/images/patch-list.png)

## Coming next

**Search online** in Add Fixture, to find a definition that isn't on your
computer. It's built, but not in a release yet.

In full, in the user guide: [Fixture definitions](../../../docs/features/fixture-manager.md#fixture-definitions) ·
[Definition updates](../../../docs/features/definition-updates.md) ·
[Inventory](../../../docs/features/fixture-manager.md#inventory-design-the-rig-before-patching) ·
[The patch list](../../../docs/features/fixture-manager.md#the-patch-list)
