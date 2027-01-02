---
slug: coming-from-qlab
title: Coming from QLab
menu_order: 8
parent: getting-started
---
For people who run sound and video from QLab. You already think in cues,
standby and GO, and so does qlcconsole. Your sound and video stay in QLab
and its cues call the lights by number; light cues are made again here.

## QLab words, and where they are here

| In QLab | In qlcconsole |
|---|---|
| The playhead, standing by | **STANDBY** on the **Run** tab, with what the next cue changes |
| GO, on the space bar | **GO**: Space on the **Run** tab, ⌘↩ (Ctrl+Enter) anywhere |
| Double-GO protection | The **double-GO guard**: a second GO does nothing until the cue has begun |
| Auto-follow | **Auto-follow after N s**, counted from the end of the cue's fade in |
| Auto-continue, so cues start together | **Layers** of one cue: groups of lights, each doing one job |
| Disarm a cue | **Skip Cue** (⌘/ or Ctrl+/): GO passes over it and plays the next cue |
| A hotkey cue | A **hit**: a look you fire by hand over the running cue |
| A cue number | A **cue number**, in numbers and dots: 12, 12.5, 1.0.2 |
| An instrument, a light group | A **fixture**, a **fixture group** |
| A light cue that leaves other lights as they were | A **tracking** cue list, with **Block** and **Cue-only** when you want them |
| Esc, to panic | **Stop all**: ⌘⇧Esc (Ctrl+Shift+<wbr>Backspace). Esc on its own never stops the lights |

![The Run tab in Operate: the cue on standby in the list, what it changes, and GO, Back, Pause and Stop underneath](../../../docs/images/run-tab-standby.png)

On the **Run** tab: 1 the cue on standby, 2 what it changes, 3 GO, 4 Back,
5 Stop, 6 the show is live.

## Bring your show across

A QLab workspace doesn't import. If your lights are in QLab today, the
light cues are made again here:

1. **Patch the fixtures** and put them in groups, as in QLab's light
   groups.
2. **Write the cues** in the **Show Tree**, with the numbers they had in
   QLab. Set **Numbering** to **Free numbers**. For a number with
   letters, such as LX12, use a plain 12 here and in the Network cue.
3. **In QLab,** put a Network cue where each Light cue was, as
   [below](#use-them-together).

Sound and video cues stay in QLab, just as they are.

## Use them together

QLab runs the sound and video, and its cues call the lights.

1. **Here:** in **Connections ▸ Devices ▸ Show control & sync ▸ OSC in**,
   tick **Listen for OSC cue commands**. The port is 53100, and the page
   shows this computer's address. You need 0.6.3 or newer: before that
   the box stayed greyed out.
2. **In QLab:** in **Workspace Settings ▸ Network**, add a network output
   with that address and port, over UDP. On the same Mac, use 127.0.0.1.
3. **Add a Network cue** with an OSC message, such as `/go 12.5`. Put it
   just before its sound cue and set it to auto-continue: one GO runs both.
4. **Test it.** Switch qlcconsole to **Operate**, fire the cue and look at
   **OSC in**: it shows the last command that arrived and what came of it.

| QLab sends | The lights |
|---|---|
| `/go 12.5` | GO cue 12.5 |
| `/go` | GO the next cue |
| `/load 12.5` | Put cue 12.5 on standby |
| `/stop` | Stop the cue list |
| `/alloff` | Everything off |

Esc in QLab stops QLab only: the lights stay up until `/alloff`, or
**Stop all** here. And if two light cues come right on top of each other,
tick **Fast** on the first, so the double-GO guard lets the second through.

QLab's Network, MIDI and Timecode cues need a QLab licence, of any kind.
Renumber your light cues and QLab still sends the old numbers, so settle
the numbers with whoever runs sound.

### Other ways to link them

- **MIDI Show Control.** A QLab MIDI cue can send GO with the cue number, in
  the **Lighting** command format. Patch its MIDI port as an input here.
- **Timecode.** A QLab Timecode cue starts the clock, and a cue list set to
  **Follow timecode** plays each cue at its time.
  For MIDI timecode, patch the MIDI port the same way.
- **The lights call QLab.** Turn on **QLab out**, also under **Show control &
  sync**, and each GO here starts the QLab cue with the same number. QLab
  listens on port 53000. In QLab, allow **Control** access
  without a passcode in the workspace's OSC settings.

On Windows, qlcconsole doesn't take MIDI Show Control GOs or MIDI timecode
yet. OSC works on Mac, Windows and Linux.

## What's new to you

- **The rig drawn as it hangs.** The Lighting Studio is the 2D plot. The
  Rig Overview shows a cue in 3D before you're in the room.
- **Palettes.** Change a colour once and every cue that uses it follows.
- **Songs on the Timeline.** For a number set to music, lay the cues
  [along the song](/features/songs-on-the-timeline/) itself.

Every command and setting:
[Show control](../../../docs/features/show-control.md) in the user guide.
