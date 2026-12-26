---
slug: coming-from-qlc-4
title: Coming from QLC+ 4
menu_order: 6
parent: getting-started
---
qlcconsole is built on QLC+ 4.14.4: its engine, plugins, fixture library
and Virtual Console, with fifteen years of shows behind them. Your .qxw
shows open as they are, in a view that keeps QLC+'s own tabs, and you
can go back to QLC+ 4 at any time. If you use QLC+ 5 and it works for
you, keep using it.

![The Classic QLC+ view: QLC+'s toolbar, its tabs in QLC+'s order and names, and qlcconsole's footer](../../../docs/images/views-classic.png)

## What stays, what's added

| Stays as in QLC+ 4 | Added, all optional |
|---|---|
| The engine: scenes, chasers, sequences, collections, EFX, RGB matrices, shows, scripts, the same DMX output | The **Show Tree**: cue lists with tracking, cue numbers, sub-cues and hits |
| .qxw files, opened and saved as they are | The **Run** tab: GO, Back, standby, what the next cue changes |
| The fixture library, your own definitions, the fixture editor | **Build** and the Workbench: looks made of palettes on groups |
| Art-Net, sACN, DMX USB, MIDI, OSC, HID and the other plugins | The **Lighting Studio** to design the rig, and the **Rig Overview** to view it in 3D, lit by the show |
| The Virtual Console, Simple Desk and web access | Focus from the stage with a game controller; venues; QLab and MIDI Show Control |
| Show Manager, as the **Timeline** | A readiness footer, autosave, and control boards that set themselves up |

## QLC+ jobs, and where they are here

The left column still works, in the Classic QLC+ view.

| In QLC+ 4 you | In qlcconsole you can also |
|---|---|
| Make scenes in the Function Manager | Make looks from palettes on groups, in **Build** |
| Run a chaser from a VC Cue List | Run a **Show Tree** cue list, with tracking and cue numbers, from the **Run** tab |
| Collect scenes, EFX and matrices | Stack them as layers in the **Workbench**, and see it play as you build |
| Busk with VC buttons on scenes | Fire **hits** over the running cue list |
| Aim movers with pan and tilt | Aim them at [stage targets](../../../docs/features/stage-targets.md) |
| Watch the DMX Monitor | Watch the plot and the 3D **Rig Overview** |
| Lay out a show in Show Manager | Use the same thing, now the **Timeline** |

## Bring your show across

1. **Install it beside QLC+ 4.** It's a separate app with its own
   settings, so QLC+ 4 stays untouched. At every start it brings in your
   QLC+ fixture definitions, RGB scripts and input profiles.
2. **Open a show.** It opens in the **Classic QLC+** view, as it was, and
   **Save** writes the .qxw.
3. **Try the new parts when you want.** **View ▸ Workspace** shows the new
   tabs; **File ▸ Upgrade This Show…** turns the chasers you pick into cue
   lists, checks each cue plays the same, and keeps the original.
4. **Go back** with **Save As ▸ QLC+ 4 Workspaces**. Every build's tests
   open such a file with QLC+ 4.14.4's own engine and check that the
   fixtures, groups, palettes and functions are all there.

### Bring in only part of a show

**File ▸ Import** adds to the show you have open:

| Pick | You get |
|---|---|
| **QLC+ / qlcconsole Workspace (.qxw, .qlcc)…** | The fixtures, groups, functions and palettes you tick. Clashing addresses are sorted out for you |
| **Universes and I/O Setup (.qxw)…** | The universes and their Art-Net, sACN, MIDI and DMX patches, previewed first |
| **QLC+ Fixtures List (.qxfl)…** | The fixtures and groups of an exported list |

### Your QLC+ 4 settings

The first time it starts, qlcconsole lists your QLC+ 4 recent shows, I/O
and plugin preferences, and asks once whether to bring them over.
**Settings ▸ General ▸ QLC+ 4 ▸ Bring over…** does it later. QLC+ 4 itself
is never changed.

### What a .qxw keeps for QLC+ 4

| QLC+ 4 reads | Only qlcconsole reads |
|---|---|
| Fixtures and the patch, fixture groups, channel groups, palettes, every function, the Virtual Console | The Show Tree, speed masters, the Lighting Studio's rigging, focus calls, venues, parked channels, the timecode source |

A Show Tree cue list is also saved as a chaser of its scenes, so QLC+ 4
can play it, without what only qlcconsole does. Try it on the rig before
relying on it there. **.qlcc**, qlcconsole's own format, carries the
fixture definitions and scripts with the show.

## What's new to you

- **GO** is ⌘↩ (Ctrl+Enter), **Stop all** ⌘⇧Esc (Ctrl+Shift+Backspace). Plain Esc never stops
  playback.
- **Web access** answers only on this computer until you add
  **--web-bind**.
- **Always open a show with -o** on the command line.

Every workflow mapped old to new, and every difference, in
[Coming from QLC+ 4](https://github.com/sandinak/qlcconsole/blob/main/docs/features/coming-from-qlc4.md)
in the user guide (also **F1** in the app).
