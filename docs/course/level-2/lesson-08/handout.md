---
title: "2.8 Student handout"
parent: "Lesson 2.8 — Typing the show (optional)"
grand_parent: "Level 2 — Intermediate"
nav_order: 2
---

# Lesson 2.8 — Typing the show

**Student handout: the words on one page.** Keep it beside the keyboard.

## Why this matters

A designer calls a look out loud: *"Steps in magenta, at full"*. On the
command line you type the same words. Every line is something you already
do with the mouse, and every line is one step that `undo` takes back.

## Getting there

| Do | How |
|---|---|
| Go to the line | Start typing in the **SHOW TREE** tab, or click the box along the bottom |
| Run a line | **Return** |
| Every word, with examples | `help` (one word: `help cue`). **Esc** closes it |
| Finish a word | **Tab**; **Tab** again for the next match |
| Last lines again | **Option+↑** and **Option+↓** (Alt on Windows) |
| Another row in the tree | **↑** and **↓**, from the line too |
| A typo | The line puts it right and asks *Did you mean…?*: **Return** runs it, **Esc** gives your typing back |
| Where you are | The word before the line: `1.0.2>`. Point at it for the whole way there: production, cue list, song, cue |
| See the lines before | **▴** at the end of the line opens it; **▾** folds it |
| Go somewhere | `cd` and a name or a number; `cd ..` one up; `ls` lists what is there, `.` opens it in the tree |
| Take a line back | `undo` (`redo` puts it back) |

## Building

| Type | Does |
|---|---|
| `production "Spring Show"` | Selects the production, or makes it |
| `list "01-Everybody Scream"` | Selects the cue list, or makes it (the `01` numbers its cues from 1.0.0) |
| `cue + "Pose"` | A new cue after the selected one (the first: 1.0.0), selected |
| `name "Pose"` | Names the selected cue |
| `cue 1.0.2` | Selects cue 1.0.2 (in song 1, `cue 2` does too) |
| `cue + "Bridge" block` | A new cue that starts from nothing |

## Looks (on the selected cue)

| Type | Does |
|---|---|
| `Steps colour Magenta dimmer Full` | The Steps layer: a colour and a level |
| `StepTops dimmer 75` | A level by number (0 to 100). `StepTops at 75` is the same, and `StepTops +10` goes up from there |
| `Steps colour #ff6600` | A colour by its code (a palette is made if none has it) |
| `Steps, StepTops dimmer 30` | A layer **each** (with a comma) |
| `TrussW-RGB TrussC-RGB colour Cyan` | **One** layer for both (no comma) |
| `AT-Spots aim "Soloist DS"` | Points them at a stage target |
| `target "Soloist DS" to DSC` | That target stands downstage centre from this cue on; the lights aimed at it follow |
| `release Steps` | The steps let go after this cue |

## Timing

| Type | Does |
|---|---|
| `fade 3` | Fade in and out over 3 seconds |
| `fade in 0 out 2` | Snap in, 2 seconds out |
| `hold 4` | The next cue plays by itself 4 seconds after this one has faded in |

## Busking

| Type | Does |
|---|---|
| `hit "Red Stab"` | Makes a hit and selects it: the next line is its look |
| `vcpage` | A Virtual Console button for each hit |

**Names with a space go in quotes:** `"Warm White"`, `"Soloist DS"`.
