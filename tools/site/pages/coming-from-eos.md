---
slug: coming-from-eos
title: Coming from Eos
menu_order: 7
parent: getting-started
match_parent: yes
---
For people who learned on an ETC Eos-family desk (Element, Ion, Gio).
Channels, groups, palettes, a tracking cue list and subs are all here
under other names, and your show can come with you.

## Eos words, and where they are here

| On Eos | In qlcconsole |
|---|---|
| A channel | A **fixture**: a moving light is one fixture with all its parameters |
| A group | A **fixture group** |
| Palettes and presets | **Palettes**: change one and every cue that uses it follows |
| A tracking cue list | A **cue list** in the **Show Tree**, tracking by default, same cue numbers |
| Block | Mode **Block**; **Cue-only** too |
| Update | **Update Cue N** on a tracked value changes it where it was set |
| Live and Blind | **Design**, **Operate** and **Blind** |
| The command line | A command line in words: `Towers colour Red dimmer 45` |
| A sub on a fader | A **Playback fader** on the Virtual Console, or a **hit** fired over the running list |
| Special circuits | **Output rules**: relay, Ignore Blackout, Ignore the Grand Master |
| A magic sheet | The 2D plot, a layer per imported sheet |
| Go and Stop/Back | **GO** and **Back** on the **Run** tab, the keyboard or a board |

## Bring your show across

On the Eos: **File ▸ Export ▸ USITT ASCII**. Here: **File ▸ Import ▸ ETC
Eos Show (ASCII .asc)…**. The patch, groups, palettes, presets and every
cue list come in, the cue lists as tracking lists in the Show Tree. Subs
become Playback faders in a Virtual Console frame of their own. Magic
sheet exports land on the plot.

The last page sorts out the **special circuits**: relays, house, work and
backstage lights, read from their Eos labels, so the house lights still
come up on the cue that brought them up.

![The import's Special circuits page: each channel's Eos label and the role it gets, Relay, House, Work or Backstage](../../../docs/course/images/lesson-3-10/special-circuits.png)

| Comes across | Doesn't |
|---|---|
| The patch, groups, palettes and presets | Effects |
| Every cue list, with its cue numbers and times | Cue links |
| Subs, with their up and down times | Bump buttons, LTP and exclusive subs |
| Magic sheets: their channels, on the plot | Magic sheet backgrounds |

A cue in parts becomes one cue with one set of times. The import report
lists everything that didn't come across.

### Older ETC and Strand desks

ETC says its Eos software reads USITT ASCII files from the **Express**,
**Expression**, **Emphasis** and **Obsession**, and from **Strand** desks. So
save the old show as ASCII, open it in Eos, export it from there as above,
and import that here. We haven't tried this route with a real older show, so
check every cue, and [tell us how it went](/support/).

## What's new to you

- **Layers.** A cue is groups doing one job each, so *the towers in blue*
  is one thing to see and change.
- **The rig drawn as it hangs.** The Lighting Studio is the 2D plot, and
  lights can aim at stage targets. The Rig Overview shows a cue in 3D
  before you're in the room.
- **Venues.** One show plays many rooms; each keeps its house rig, patch
  and focus corrections.

The course has a lesson for Eos users, with a small Eos show to import:
[Lesson 3.10](../../../docs/course/level-3/lesson-10/index.md). The full
version of this page: [Coming from Eos](../../../docs/features/coming-from-eos.md) in the user guide.
