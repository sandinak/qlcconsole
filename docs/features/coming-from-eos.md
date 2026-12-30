# Coming from Eos

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

For people who learned on an ETC Eos-family desk (Element, Ion, Gio). The
ideas you know (channels and groups, palettes, a tracking cue list, subs on
faders) are all here; what changes is the words and where things live. Your
show can come with you: import its USITT ASCII export and the patch,
groups, palettes and cue lists arrive as qlcconsole's own.

## Eos ideas, and where they are here

| On Eos | In qlcconsole |
|---|---|
| A **channel** (*11 House Lights*) | A **fixture**, named after the channel (*Ch 11 House Lights*). A moving light or an LED is one fixture with all its parameters, not several channels. |
| A **group** | A **fixture group**; imported ones are in a folder **Eos** ([Creating a group](fixture-manager.md#creating-a-group)). |
| **Palettes** and **presets** | **Palettes**: a colour, a level, a position, a beam, saved by name and dropped on a layer ([The Library](show-tree.md#the-library)). Change one and every cue that uses it follows, as on Eos. |
| A **cue list**, tracking | A **cue list** in the **Show Tree**, Tracking by default, with the same cue numbers. A value carried in shows grey, *tracked from* the cue that set it ([Tracking](show-tree.md#tracking)). |
| **Block** a cue | Mode **Block**: the cue starts from nothing. **Cue-only** is there too. |
| **Delay** time on a channel or parameter, and **Curve** | **⋯ ▸ Fade In / Out** on a look's row has its own times, **Delay…** and **Fade Curve**; a cue's **Curve** is on its page's **Fades** row ([Fade curves and delays](show-tree.md#fade-curves-and-delays)). |
| **Update** | On a tracked value, **⋯ ▸ Update Cue N**: the value changes where it was set ([Changing a tracked value](show-tree.md#changing-a-tracked-value)). |
| **Record** | **Record** in the Show Tree's header, or right-click a cue ▸ **Record as New Cue** ([Record and duplicate](show-tree.md#record-and-duplicate)). |
| **Live** and **Blind** | **Design** and **Operate** decide whether the stage follows what you edit; **Blind** edits on the screen while the stage keeps the show ([Design and Operate](getting-started.md#design-and-operate)). |
| The **command line** | The Show Tree has a command line, in words rather than Eos syntax: `Towers colour Red dimmer 45`, `cue + "Verse"`. `at 50`, `full`, `out`, `+10` and `3/5` work as you know them, but `at 5` is 5% ([The command line](show-tree.md#the-command-line)). |
| A **sub** on a fader | A **Playback fader** on the Virtual Console (an imported sub lands in the frame **Eos subs**); for a look you fire by hand over the running list, a **hit** ([Hits](show-tree.md#hits-busking)). |
| **Special circuits** (relays, house and work lights, backstage blues) | **Output rules** on the fixture: Switch (relay), Ignore Blackout, Ignore the Grand Master, On when not in use ([Output rules](fixture-manager.md#output-rules)). |
| A **magic sheet** | The 2D plot: an imported magic sheet's channels land on it, a layer per sheet. The Lighting Studio draws the rig as it really hangs ([Lighting Studio](lighting-studio.md)). |
| **Go** / **Stop/Back** on the desk | **GO** and **Back** on the **Run** tab (Space, ⌘↩ from anywhere), or on a control board ([The Run tab](show-tree.md#the-run-tab)). |

## Importing an Eos show

If the venue's rig lives on an ETC Eos-family desk (Element, Ion, Gio),
bring its show across instead of rebuilding it. On the Eos: **File ▸
Export ▸ USITT ASCII**. Here: **File ▸ Import ▸ ETC Eos Show (ASCII
.asc)…** and pick the `.asc`. The wizard goes through three pages:

1. **The show's files.** The `.asc`, plus any magic sheet XML exports
   (their channels land on the 2D map, a layer per sheet).
2. **Fixture types.** Each Eos personality and the fixture definition to
   patch it as. Your choices can be remembered for the next import, and
   a tick (on unless you take it off) brings the cue lists into the Show
   Tree.
3. **Special circuits.** Channels that aren't stage lights, read from
   their Eos labels: **Relay (power)**, **House**, **Work**, **Backstage /
   hall** (hall lights, backstage blues, stairs, exits) or **Normal**. The
   most specific word wins, so *Relay Linear House Lights* is a house
   circuit on a relay panel. Fix any row from its menu, or select several
   and **Set** them together. A channel with the Eos patch option *GM
   exempt* (`$$Options X`) is marked too.

What comes in: the patch, groups, palettes, presets, and each cue list as
a tracking cue list in the Show Tree. House and relay moves stay in the
cues, so the cue that brings the house up still does. The special
circuits come in with their
[output rules](fixture-manager.md#output-rules) set:

- **Relays**: Switch (relay), Ignore Blackout, Ignore the Grand Master,
  On when not in use. They come on when you switch to Operate; **Settings
  ▸ Output** (saved with the show) can make it when the show
  opens instead.
- **House, work and backstage**: Ignore Blackout, Ignore the Grand Master.
- **GM exempt** (`$$Options X`): Ignore the Grand Master.

The import report lists the rules each kind got. Each kind also gets a
group under **Eos** (**Power relays**, **House &amp; Work**,
**Backstage**). Each **sub** becomes a Playback fader on its scene,
labelled *Sub N label*, in a new Virtual Console frame **Eos subs**,
using the sub's up and down times. Bump
buttons, LTP and exclusive subs and effects aren't carried; the
import report lists everything that didn't come across. A cue's **Link** to
another cue of its list comes as the cue's **Then ▸ Go to cue**; one to a
cue that isn't there is in the report.

**Check the special circuits.** The import guesses from each channel's
label, and a label can mislead: a single dimmer called *Cyc Blue* reads as
a backstage blue. Look down every row of the **Special circuits** page and
set a stage light back to **Normal**. After the import, a fixture's output
rules are on its right-click ▸ **Output Rules…**.

## What's different

- **Fixtures, not channels.** A moving light is one fixture with its pan,
  tilt, colour and beam, and a look is built from groups and palettes
  dropped on a cue's layers, not channel levels typed into a cue.
- **Layers.** A cue is made of layers, each a group doing one job, so you
  can see and change *the towers in blue* as one thing
  ([Adding layers](show-tree.md#adding-layers)).
- **The rig in 3D.** The Lighting Studio holds the real rig, so lights can
  aim at stage targets and you can see a cue in the Rig Overview before
  you are in the room ([Stage targets](stage-targets.md)).
- **Venues.** The same show plays in many rooms; each room's house rig,
  patch and focus corrections are kept with that venue
  ([House rig and tour package](venues.md)).
- **Not carried by the import:** bump buttons, LTP and exclusive subs
  and effects. The import report lists everything that didn't come
  across.

## Learning it in class

The course has an optional lesson for students who know an Eos desk:
[Lesson 3.10 — Coming from Eos](https://sandinak.github.io/qlcconsole/level-3/lesson-10/index.html),
with a small Eos show to import and a translation table to fill in.
