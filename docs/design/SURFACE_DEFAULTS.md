# Surface defaults: a layout for every board he owns, drawn as it is

Status: **proposal** (2026-11-29), for Branson's board. Design only, no code.
Builds on [SURFACE_PAGES.md](SURFACE_PAGES.md) (page sets),
[CONTROL_SURFACES_AUDIT_2026-11-17.md](CONTROL_SURFACES_AUDIT_2026-11-17.md),
[CONTROLLER_JOBS.md](CONTROLLER_JOBS.md) and the help page
[control-surfaces.md](../features/control-surfaces.md). Read against train/053u
(c6c0d9db5).

His asks (2026-11-29):

1. Default layouts for each board that use its physical layout and every
   feature (the P1-M's screen too). Coloured pads mapped to key jobs, with
   stickers. The same for faders, paged when there are several. The FP2 never
   puts per-channel jobs on its fader; it can use the scroll wheel.
2. A usability rating per device and feature, so people know what to pick.
3. P1-M: a real plan for the custom screen buttons (tabs? pages by tab?). In
   the Timeline: a track per fader with REC/SOLO/MUTE (built), and holding
   STOP for 1 s stops a running Timeline (built, confirmed).
4. The map picture must look like the board. *"Close in a lot of places but
   not accurate."*

The rules every proposal here keeps: his operator control rules (two controls
to arm, the e-stop always reachable and never one stray press from GO, one
status source); the Grand Master only on a fader or knob; motor faders wait to
be picked up; no new menu item, tab or model (everything attaches to the
Control surfaces map, the Show Tree, Build/Workbench or the Timeline);
stickers print through the existing **Print Key Labels…** code
(`ui/src/surfacekeylabels.*`).

---

## 0. What we found (read this first)

| # | Finding | Weight |
|---|---|---|
| F1 | **The P1-M has 8 motor faders, not 9.** iCON's manual (*P1-M Top Panel Layout*, p. 9) and product page: 8 touch-sensitive motor faders, and a **Master** key that makes fader 8 the master channel. Our profile and map draw a ninth **MASTER** fader (pitch bend on MIDI channel 9) and the help says "nine". So on a real unit the Grand Master moves only while the Master key is lit, and then group 8 is off the board. | **High**: GM |
| F2 | **The P1-M has no SHIFT, TRACK or F1-F8 keys on its panel.** They are **panels on its touchscreen** (iCON's default green layer has *Shift, Option, Ctrl, Alt*). So **SHIFT + STOP** (the e-stop) works only while the layer that holds the SHIFT panel is showing. | **High**: e-stop reach |
| F3 | **The APC mini mk2's e-stop is its bare Shift key** (seeded role `stop` = 250), with no guard. The help also says the mini "has no Shift key" for Shift-guarded jobs. It has one: we spent it on STOP. | Medium: safety |
| F4 | **The APC64's touch strips jump to where you touch** (Akai: *"Touching a spot on the fader will set the parameter to that level immediately"*). Strip 8 is the seeded Grand Master, so a brushed strip moves the GM with no pick-up. | Medium: safety |
| F5 | The FaderPort 2 map is missing 8 of its 24 keys (**Bypass, Next, Link, Pan, Channel, Scroll, Master, Section**) and labels three wrong (*TRIM*, *NUDGE*, *25*). | Medium: map |
| F6 | Sticker sizes are unknown for 4 boards (no `unitMm`: APC mini mk2, LPD8 mk2, MaizeDMX, P1-M). The APC64's drawing is about 3% too wide (383 mm drawn, 371 mm published). | Low |

F1 and F2 come from iCON's English manual (P1M-PD3A102), pages 9 to 12 and
27 to 31. F4 comes from the APC64 user guide, section 3.1 L. F5 comes from
the FaderPort owner's manual, sections 2.2 to 2.5 and 6.4. Facts that only a
unit can settle are marked **bench** below.

---

## 1. The colour and lamp language (every RGB board)

**Use one meaning for every colour on every board, and keep red for STOP
alone.** Today only the LPD8 mk2 has a scheme (GO green, Back amber, STOP red,
Shift white, anything else blue). This extends it to every RGB pad and lit key.

| Colour | Means | Examples |
|---|---|---|
| **Green** | Plays cues | GO, Sub GO, Jump to Cue |
| **Amber** | Moves back or puts a cue on standby, and plays nothing | Back, Previous/Next Song |
| **Red** | **STOP, and nothing else** | e-stop key |
| **White** | A modifier | Shift |
| **Blue** | A hit, or a scene flash | the show's hits |
| **Cyan** | A group | Flash a Group, a group's select |
| **Purple** | A page or bank key | Page ◀ ▶, Colour, Move |
| **Yellow** | A guarded key (hold or Shift+) | Blackout, Fade and Stop, Blind |
| Off | No job | |

A lamp's state works the same everywhere:

- **Dim**: ready.
- **Bright**: running or held.
- **Slow blink**: waiting. That covers a fader still to pick up, a Blackout
  hold arming, and a stop to release.
- **Fast blink**: after an e-stop, on the STOP key only.

A hit with its own colour shows that colour. It is never red.

---

## 2. Per device: the real board, what our map gets wrong, the defaults

Each device below gets three things:

- **Board**: the physical layout as the maker documents it.
- **Map today**: what the drawing gets wrong.
- **Defaults**, given for each mode:
  - **Operate**: the show is running.
  - **Design**: Build, the Workbench and the Look Editor.
  - **Timeline**: given only where the board has transport.

Several conventions hold throughout this section:

- **"(new)"** marks a job that does not exist yet. Every other job is already
  on the map's job list.
- **This computer's desk roles** are GO, Back, STOP and GM. They are never on
  a page.
- **Fader paging** means *bank keys move the group levels by one bank*. This
  is the P1-M's strip bank, generalised in slice S6.

### 2.1 iCON P1-M (Mackie Control on Port 1)

**Board** (405 x 204 mm, iCON manual p. 9):

- **Eight channel strips, left to right.** Each strip has these parts:
  - A push encoder at the top, with no LED ring, and its number printed
    under it.
  - A **12-segment LED meter**.
  - A 100 mm touch-sensitive motor fader.
  - To the fader's right, at mid height, a small vertical stack of four
    keys: **● (REC, lights red)**, **S (SOLO, green)**, **M (MUTE, blue)**
    and **Sel**.
- **The right-hand section, top to bottom:**
  - **DAW 1 2 3** select keys. These are local to the board: they pick which
    of three iMap DAW setups is live.
  - A vertical **Function Layer** column of five lit keys: **blue, green,
    orange** (6a), then **U1** (purple) and **U2** (red) (6b).
  - Beside it, a **4-inch touchscreen of 16 panels (4 x 4)**. Each layer
    shows its own 16 panels, so there are 80 functions in all. Each panel's
    name and its message (a Mackie function, a MIDI note or CC, or a
    keyboard hotkey) are set in iCON's **iMap** app.
  - A row: **|◀ ▶|** (channel ◀ ▶), **◀8 8▶** (bank ◀ ▶), **Flip** and a
    **Lock** key. Lock freezes the faders, and it is local to the board.
  - The automation row: **Off, Read, Trim, Write, Latch, Touch**.
  - The transport row: **◀◀ ▶▶ Loop Stop Play ●Rec**.
  - Below the transport:
    - **Shuf**, then **Master (PTCH)**.
    - A **Move** cluster: ◀▶, ▲▼ and **Navi**.
    - The **jog wheel**, which also pushes.
    - A **Zoom** cluster: **Focus**, ◀▶ and ▲▼.
- **Rear panel:** footswitch inputs **User A** and **User B**, plus sockets
  for the optional **D-4T** display. The D-4T shows per-channel names and
  timecode. Without it there is no scribble strip.

The MIDI is Mackie: faders 1-8 are pitch bend on channels 1-8. In Master
mode fader 8 is channel 9 (**bench**: confirm that the Master key does this).
The touch sensors are notes 104-112. Strip keys are notes 0-31, bank and
channel keys 46-49, transport 91-95 and Loop 86. The automation keys are
74-78, and Off is **bench**. Flip is 50, the Move arrows 96-99, Zoom 100 and
Scrub 101. User A and B are 102 and 103. A screen panel sends whatever iMap
gives it.

**Map today, what is wrong:**

- It draws 9 faders. There are 8.
- REC, SOLO, MUTE and SEL are drawn as four wide bars across the strip above
  the fader. On the board they are a small stack beside the fader, at mid
  height.
- The meters are missing. (0.7: drawn, and lit in Show Tree and Build mode with each layer's output.)
- **SHIFT** and **TRACK** are drawn as hard keys at the top right, and
  **F1-F8** as a 2 x 4 key block. None of these exist as keys. They are
  screen panels.
- These parts are missing from the drawing:
  - the 4 x 4 screen
  - the five layer keys
  - DAW 1-3
  - the automation row
  - Flip and Lock
  - Master
  - Shuf
  - the Move and Zoom clusters
- Loop sits in the wrong row: on the board it shares the transport row.
- The transport is drawn as two rows of three keys. On the board it is one
  row of six.

**Defaults:**

| Control | Operate (Cues) | Design | Timeline (built) |
|---|---|---|---|
| Faders 1-7 | Group level 1-7, motor, bank of 7 | same | Track 1-7 level |
| **Fader 8** | **Grand Master**, on both channel 8 and channel 9, so the Master key no longer matters (Q1) | GM | GM |
| Meters (new) | Each group's output level (not built: dark in Cues) | the same | Each track's level (not built) |
| MUTE | Flash a Group | Flash a Group | Mute the track |
| SOLO | free | Highlight the group (new) | Solo the track |
| REC | free | free | Arm the track |
| SEL | Select the group's fixtures (lit) | same | Select the track |
| V-Pots | off (rule 8) | Encoder bank (Intensity, Colour, Position, Beam, Gobo) | off |
| ◀8 8▶, \|◀ ▶\| | Bank by 7, step by 1 | same | Tracks |
| PLAY / REW | **GO / Back** | GO / Back | Play/pause, previous marker |
| FF | Sub GO | Sub GO | Next marker |
| STOP | nothing alone. **SHIFT + STOP = e-stop** | same | Hold 1 s stops it (built) |
| ●Rec (transport) | Edit Live: Store | Store the open look (new) | Drop a marker |
| Loop | Blind | Blind | Loop the section (new) |
| Jog | nothing (Q8) | Turn the attribute under the mouse while **Focus** is lit (new) | Playhead; Shift + jog zooms (built) |
| Flip | free | Faders take the page's colour attributes instead of group levels (new) | free |
| Move ◀▶ ▲▼ | free | Previous/next fixture in the selection, previous/next group (new) | Track bank |
| Zoom ◀▶ ▲▼ | free | free | Zoom and scroll the Timeline (new) |
| Read/Write/Touch/Latch/Trim/Off | free | Write = Store look; others free | free |
| Footswitch A/B | free (Q3 c) | free | free |
| Master, Lock, DAW 1-3 | the board's own, drawn and labelled *board* | | |
| Screen | see section 3 | | |

Mode switching (Cues ⇄ Timeline) moves to a screen panel. Today **TRACK** is
note 40, which is iCON's default **Track** panel on the blue layer, so
nothing changes in the MIDI. In Operate it keeps needing SHIFT.

### 2.2 Akai APC40 mkII

**Board** (Akai protocol v1.2, the profile and the help):

- **Top left:** 8 track knobs with 15-LED rings.
- **The clip grid:** 5 x 8 **RGB clip pads** (wide), with **Scene Launch
  1-5** (RGB) and **STOP ALL CLIPS** to their right.
- **Under the grid**, each track has a **Clip Stop**, a **Track select (1-8)**,
  an **A|B** crossfader assign, an **activator (number)**, **S** (solo) and
  **●** (arm). The track keys are single-colour. **Master** select sits at
  the end of the track select row.
- **9 faders:** 8 tracks and **MASTER**. They have no motors.
- **The right block:**
  - **Pan, Sends, User** and **Metronome**.
  - The **Device control** block: 8 knobs with rings in 2 x 4, with
    **Device ◀ ▶, Bank ◀ ▶** and **Dev On/Off, Dev Lock, Clip/Dev View,
    Detail View**.
  - **Tap Tempo** and **Nudge − / +**.
  - **Tempo** and **Cue level** (endless knobs).
  - **Play, Record, Session**.
  - **Shift** and **Bank**.
  - The bank-select diamond **▲ ◀ ▶ ▼**.
  - The **crossfader**.

The pad colours come from the 128-colour palette. The MIDI channel sets
solid, pulse or blink.

**Map today:** close. The control counts and the MIDI agree with the
protocol. **Bench**: compare the right-hand block's spacing and the pads'
proportions with a photo of the unit. The drawing does not show the printed
secondary labels under the keys (*Shift* functions).

**Defaults:**

| Control | Operate | Design |
|---|---|---|
| PLAY / RECORD | **GO / Back** (seeded) | same |
| STOP ALL CLIPS | **STOP** (seeded, red; it sits apart from PLAY) | same |
| MASTER fader | **GM** (seeded, picks up) | GM |
| Faders 1-8 | Group levels 1-8, banked by **Bank ◀ ▶** in Operate (new) | Page set *Build* (built: colour faders) |
| Clip grid 5 x 8 | **Hits and jump cues** from Assign to Control, coloured per section 1. Empty pads stay dark | same, plus a hit test |
| Scene Launch 1-5 | Sub GO, Previous Song, Next Song, Blind, Tap Tempo 1 | same |
| Clip Stop 1-8 | Flash a Group 1-8 (cyan) | same |
| Track select 1-8 | Select the group's fixtures | same |
| Nudge − / + | Previous / Next Song | same |
| Tap Tempo | Tap Tempo 1 | same |
| Track knobs, Device knobs | off | Page set (built) |
| Crossfader | **Effect Size** (it is a fader) | same |
| Shift | Shift (Fade and Stop and Clear Selection keys need it) | same |
| Session, Metronome | Edit Live: Store; Blackout (hold) | Store look (new); Blackout |

### 2.3 Akai APC64

**Board** (Akai user guide, section 3.1; 371 x 272 mm):

- **Top row:** Session View, Note Mode, Chord Mode, Step Seq, Project,
  Custom, then **Play, Stop, Record**.
- **8 touch strips**, each with a column of LEDs (a white dot marks its
  value). Strips 1-4 sit at the left in two pairs, one pair over the other,
  and strips 5-8 the same at the right.
- **The left column:**
  - Device, Volume, Pan, Send, Channel Strip and Off.
  - Tempo, Clear, Duplicate, Fixed Length, Quantize, Undo and **Shift**.
  - Rec Arm, Mute, Solo and Clip Stop.
- **The grid:** 8 x 8 RGB pads, with 8 **LAUNCH** keys to the right. Their
  printed shift labels run Velocity, Probability, Mutate, Save, Save To… and
  **STOP ALL**, the last on key 8.
- **Below the grid:** a **Track Select** row (1-8), and under it a
  **Control Row** of 8.
- **Bottom left:** a **cursor diamond**.
- **Bottom right:** a **display** and a **push encoder**.

**Map today:**

- The six top-row mode keys are missing. They are probably local to the
  board: draw them as *board* keys.
- The strips' LED columns are not drawn.
- The drawing is 3% wide.
- The rest matches.

**Defaults:**

| Control | Operate | Design |
|---|---|---|
| PLAY / RECORD | GO / Back (seeded) | same |
| LAUNCH 8 (*STOP ALL*) | **STOP** (seeded). The sticker says STOP | same |
| Strip 8 | **GM, with touch pick-up** (new, Q5): a touch counts only within 10% of the lit dot, then it follows the finger | GM |
| Strips 1-7 | Group levels 1-7 with touch pick-up, banked by ◀ ▶ | Page set (built: Colour, Move) |
| Pads, rows 1-7 | Hits and jump cues | same |
| Pads, row 8 | Flash a Group 1-8 | same |
| LAUNCH 1-7 | Sub GO, Previous Song, Next Song, Blind, Tap Tempo 1, Edit Live: Store, Blackout (hold) | same, with Store look |
| Track Select | Select the group's fixtures | same |
| Encoder | off | Steps the page (built) |
| Display | *Page / GO ready / STOPPED* (the layout says what it shows; its SysEx is **bench**: Akai publishes no protocol) | |

### 2.4 Akai APC mini mk2

**Board** (Akai user guide, p. 5; 240 x 210 mm):

- 8 x 8 RGB pads (wide).
- **8 scene keys** at the right. Their printed shift labels are Clip Stop,
  Solo, Mute, Rec Arm, Select, Drum, Note and **Stop All Clips**.
- **8 track keys** below the grid. Their shift labels are Volume, Pan, Send,
  Device, ▲ ▼ ◀ ▶.
- **Shift**, at the right of the track row.
- **9 faders** (8 plus master), with no motors.
- The track keys are red and the scene keys green, single-colour.

**Map today:** right. The only work is to draw the printed shift labels
small under each key, as the board prints them.

**Defaults:**

| Control | Operate | Design |
|---|---|---|
| Scene 1 / Scene 2 | GO / Back (seeded) | same |
| **Shift** | **Shift** (changed, Q4) | Shift |
| **Shift + Scene 8 (*Stop All Clips*)** | **STOP** (changed, Q4). A bare Scene 8 does nothing and the footer says so | same |
| Fader 9 | GM (seeded) | GM |
| Faders 1-8 | Group levels, banked by Shift + ◀ ▶ (new) | Page set: Left/Right (built) |
| Pads, rows 1-7 | Hits and jump cues | same |
| Pads, row 8 | Flash a Group 1-8 | same |
| Scenes 3-7 | Sub GO, Previous Song, Next Song, Blind, Blackout (hold) | same |
| Track keys | Select the group's fixtures | same |

### 2.5 Akai LPD8 mk2

**Board:**

- **8 RGB pads**, 2 x 4. Pads 1-4 are the bottom row, 5-8 the top.
- **8 knobs**, 2 x 4, absolute. Their last step can stop short of the end.
- **Program, Note, CC and Prog Chng** keys, which send nothing the app sees.

**Map today:** matches his unit. **Bench**: draw the four mode keys as keys
(*board*), not as a caption.

**Defaults:** the seeded set stays:

- **Pad 4** is GO and **Pad 3** Back.
- **Pad 1** is Shift: **Pad 1 + Pad 8** stops, and **Pad 1 + Pad 4**
  releases a stop.
- **K1** is the GM.

The new defaults:

- **Operate:** Pad 2 = Sub GO, Pad 5 = Previous Song, Pad 6 = Next Song,
  Pad 7 = Blind. K2-K8 = group levels 1-7, picked up.
- **Design:** K2-K8 = page attributes (Intensity, R, G, B, W, Pan, Tilt).

All eight pads look alike, so **stickers are not optional on this board**
(section 4).

### 2.6 MaizeDMX Playback Controller

**Board** (the maker's post; the profile):

- **10 playback faders** plus a **GM** fader, with **11 LEDs** above them.
- **45 blue-backlit keys:**
  - each playback has a number key and **◁ ▷**
  - **Δ ∇ BO** sit over the GM
  - **X1-X10**
  - a large **GO** and **BACK**

**Map today:** the counts match. **Bench**: compare the positions with the
unit, and measure the key size (no `unitMm`).

**Defaults:**

| Control | Operate | Design |
|---|---|---|
| GO / BACK | GO / Back (seeded) | same |
| X10 | STOP (seeded) | same |
| GM fader | GM (seeded) | GM |
| Faders 1-10 | Group levels 1-10, banked by **Δ ∇** (new) | Page set: X7 Colour, X9 Move (built) |
| Number keys | Flash a Group | same |
| ◁ ▷ | Hits (two per playback) | Select the group / select the next fixture |
| BO | Blackout (hold) | Blackout |
| X1-X6 | Sub GO, Previous Song, Next Song, Blind, Tap Tempo 1, Edit Live: Store | same |
| X8 | free | free |

The keys are blue only, so a lamp tells only lit from unlit.

### 2.7 PMJ Black 1 (OpenDeck)

**Board** (his own build: the profile is the reference, and no public page
exists for it):

- **4 encoders** across the top.
- A **3 x 4 key block** (Effects, Groups, Looks, Macros, Fix Cont,
  Favorites, Set, Pre/Next Page, Left, Right and **O**).
- **10 strips**, each with a key row, a **Load** key, a fader, and **Up /
  Down** keys.
- A **Master** fader with **Go** and **Back** at the left.
- The lamps are blue and white.

**Map today:** drawn from the profile and matching it. **Bench**: compare
the spacing with a photo.

**Defaults** (its overlay is built; this adds only):

- **Operate:** faders = group levels (the *Groups* page) by default, rather
  than the last page used.
- **E-stop:** the board has none today. Proposed: **Set + O** = STOP (Set
  held as Shift, Q10). Otherwise the rating says "no e-stop on
  the board".

### 2.8 PreSonus FaderPort 2

**Board** (PreSonus owner's manual, sections 2.2 to 2.5):

- **One 100 mm touch-sensitive motor fader**, on the left.
- **Strip keys:** **Solo** (yellow), **Mute** (red), **Arm** (red), with
  **Bypass** (blue) under Solo, and **Shift**.
- **Automation:** **Touch/Latch, Write/Trim, Read/Off** (RGB).
- **The Session Navigator:**
  - **Prev ◀ [push encoder] ▶ Next**.
  - Under it, a 2 x 4 block of mode keys: **Link, Pan, Channel, Scroll**
    (RGB), then **Master** (orange), **Click** (green), **Section** and
    **Marker**. Their shift labels are Lock, Flip, Lock, Zoom / F1-F4.
- **Transport:**
  - **Loop** (blue), **◀◀ ▶▶** (green) and **Record** (red).
  - Big **Play/Pause** (green) under them.
  - **Stop** (orange) at the left.

**Map today:**

- 8 keys are missing: Bypass, Next, Link, Pan, Channel, Scroll, Master and
  Section.
- *TRIM*, *NUDGE* and *25* are not keys on this board.
- The Navigator's 2 x 4 block is drawn as one row.
- The keys' colours are not drawn.

**Bench**: read what each missing key sends in its Mackie mode, from the
Board Log.

**Defaults.** **The fader is the GM, always.** It never carries a group or
any other per-channel job, on any page (his rule).

| Control | Operate | Design |
|---|---|---|
| Fader | GM (seeded, motor, touch) | GM |
| Play / Rew | GO / Back. Shift + Play releases a stop (built) | same |
| **Shift + Stop** | **STOP** (built) | same |
| FF | Sub GO | Sub GO |
| Loop | Blind | Blind |
| Record | Edit Live: Store | Store look (new) |
| Click | Tap Tempo 1 | Tap Tempo 1 |
| **Section** mode: Prev / Next / encoder | Previous / Next Song (the encoder does nothing, Q8) | — |
| **Channel** mode | — | The encoder and Prev/Next step through the groups, then through the fixtures of the selected group (new) |
| **Scroll** mode | — | The encoder = intensity of the selection |
| **Pan** mode | — | The encoder = pan; Shift + encoder = tilt |
| **Link** mode | — | The encoder turns the Workbench control under the mouse (new) |
| **Marker** mode | — | Timeline: the encoder moves the playhead, Prev/Next jump markers, a push drops one |
| **Master** mode | free (an endless encoder cannot be a level) | free |
| Solo / Mute / Arm / Bypass | free | Highlight / free / free / free |

### 2.9 DualSense (PS5) and DualShock 4 (PS4)

The Pad Run rules are fixed (operator control rules 1-7), and this proposal
changes nothing:

- **Armed with LB + RB.**
- **LT + A = GO** and **LT + B = Back**.
- **Both triggers + both bumpers = e-stop**, on every pad.
- The light bar shows the state.
- **No Grand Master** (no fader), **no list changes**.

Their jobs are Run cues, Follow spot and Focus. Test Controller already
draws the pad.

---

## 3. The P1-M screen (16 panels x 5 layers)

**What the screen can do:**

- Each panel sends a message chosen in **iMap**: a Mackie function, a MIDI
  note or CC on a chosen channel, or a keyboard hotkey.
- Its **name is set in iMap**. **Bench**: whether a host can write the names.
  iCON documents only iMap.
- The layer keys switch which 16 panels show. **Bench**: whether a layer key
  sends anything. The plan does not depend on it.
- **Two panels in different rows can be held together** (iCON's *dual
  button* function). That is a chord, which the guards can use.

The plan therefore **never relies on the app relabelling the screen**. Each
panel sends a **unique note on MIDI channel 16**: layer x 16 + panel, so
notes 0-79. The app always knows the layer from the note.

### Option A: fixed layers by job (recommended)

| Layer | Name | Row 1 | Row 2 | Row 3 | Row 4 |
|---|---|---|---|---|---|
| **Blue** | **Run** | Sub GO · Prev Song · Next Song · Blind | Tap 1 · Tap 2 · Edit Live: Store · Cues ⇄ Timeline (Shift+ in Operate) | Hit 1 · Hit 2 · Hit 3 · Hit 4 | **SHIFT** · Fade & Stop 5 s (Shift+) · Blackout (hold) · Clear Sel. (Shift+) |
| **Green** | **Build** | Intensity · Colour · Position · Beam (V-Pot bank) | Prev fixture · Next fixture · Select all · Highlight | Store look · Undo · Redo · Home selected | **SHIFT** · Gobo bank · Flip faders · Blind |
| **Orange** | **Timeline** | Prev marker · Next marker · Drop marker · Loop section | Zoom in · Zoom out · Follow playhead · To start | Tracks ◀ · Tracks ▶ · Clear solos · Clear mutes | **SHIFT** · Undo · Redo · Cues ⇄ Timeline |
| **U1** | **Go to** | Run · Build · Show Tree · Timeline | Patch · Connections · Show Status · Virtual Console | Design ⇄ Operate (Shift+, PIN as the toolbar's) · Board Log · This board's map · Help | **SHIFT** · — · — · — |
| **U2** | **Hits** | Hit 5-8 | Hit 9-12 | Hit 13-15 · — | **SHIFT** · Hit 16-18 |

Three rules hold across the layers:

- **SHIFT is the same panel (bottom left) on every layer** (Q3). SHIFT +
  STOP is then always two controls away, whichever layer shows.
- A Design-only panel pressed in Operate does nothing. The footer says
  *Build keys wait for Design* (rule 8).
- **Hits are labelled by number on the glass.** The map, the footer and a
  sticker legend give their names, since a hit changes per show and the
  screen names cannot follow.

**Pros:** the labels on the glass are always true. The layer is a place a
hand learns ("blue is the show"). It works with no D-4T.
**Cons:** setting it up in iMap is a one-time job: 80 panels. That cost goes
away if iMap can import a preset file, which we ship (**bench**).

### Option B: pages that follow the app's tab

The layer is ignored and the app re-reads each panel by the tab in front:
the same panel is Sub GO in Run and Store in Build.

- **Pros:** fewer panels to set up.
- **Cons:** **the glass shows the wrong name** unless the host can write
  names (unconfirmed). It breaks "the board tells you what it does", and a
  tab click changes what a key does under a running show. **Not recommended.**

### Option C: a soft menu

One layer holds ◀ ▶ "menu" panels and 14 generic slots, with names shown on
the computer (map and footer).

- **Pros:** unlimited jobs.
- **Cons:** you look at the computer to use the board, and every job is two
  steps. Keep it only as a later fallback for **U2** if the hit count
  outgrows it.

**Recommendation: A.** U1 gives him "tabs" without B's risk, and the layer
colours line up with the modes he asked about (Run, Build, Timeline).
Shipping it takes three things:

1. A **qlcconsole iMap setup** for DAW key 1: a preset file if iMap imports
   one, else a printed one-page sheet of the 80 panels (section 4).
2. The profile's 80 new channels.
3. The map, which draws the 4 x 4 screen with **the layer last pressed** and
   its names. The footer chip says *P1-M: Cues · 1-7 · Blue (Run)*.

---

## 4. Stickers and the legend card

**Everything prints from the board's map, through the existing Print Key
Labels… code.** No new menu item is added; this widens what that one entry
prints.

| What | For | How | Size |
|---|---|---|---|
| **Keycap labels** (built) | keys and pads | the existing cut-out sheet or Brother TZe tape. Add **clear TZe** for backlit pads, so the colour shows through | the key's real size (table below) |
| **Fader strip** (new) | each fader row, per page | one strip per bank or page: *G1 Front · G2 Back …*, cut to sit under the faders | the row's width x 12 mm; on tape: 12 mm TZe |
| **Legend card** (new) | the whole board, one per mode or page (Operate, Design, Timeline; P1-M: one per screen layer) | the map's own drawing as a PDF page, the jobs written on it, colours per section 1. Laminate it and keep it beside the board | US Letter or A4 (follows the locale); the card is the board at its real width when it fits |
| **P1-M screen sheet** (new) | iMap setup | the 5 x 16 grid of section 3 with each panel's note, to type into iMap | Letter or A4 |

Key sizes:

| Board | Key size (from the layout) | Status |
|---|---|---|
| APC40 mkII | clip pad 32 x 12 mm, track keys 15 x 6 mm | known (`unitMm` 36.2) |
| APC64 | pad 21 x 21 mm, column keys 17 x 8 mm | known; fix the 3% width first |
| APC mini mk2 | pad about 23 x 12 mm, keys 9 x 8 mm | **measure**, add `unitMm` |
| LPD8 mk2 | pad about 30 mm | **measure** |
| MaizeDMX | keys | **measure** |
| PMJ Black 1 | keys 17-19 mm | known (`unitMm` 19.05) |
| FaderPort 2 | keys 12 x 8 mm, transport 11-18 mm | known (`unitMm` 17.5) |
| P1-M | strip keys about 8 mm | **measure** after the redraw |

Sizes follow **Settings ▸ Units** (they print as inches by default).

**Rule:** a sticker never goes over a STOP key in any colour but red, and
never says GO on a key that is not this computer's GO.

---

## 5. Usability ratings

The scale runs 5 = the best way to do it, down to 0 = cannot. Each cell
gives the rating and its reason.

| Board | GO / Back | E-stop | GM | Group levels | Cue list | Timeline | Programming |
|---|---|---|---|---|---|---|---|
| **iCON P1-M** | **5**: big lit Play/Rew | **3**: Shift+Stop, but Shift is a screen panel (5 once on every layer) | **4**: motor fader 8 (5 once Q1 is fixed) | **5**: 7 motor faders, banks, meters | **4**: screen panels for songs and Sub GO | **5**: a track per fader, transport, jog | **4**: 8 V-Pots, no rings |
| **APC40 mkII** | **4**: Play/Record, DAW labels (sticker) | **4**: own key, away from GO | **4**: Master fader, picks up | **4**: 8 faders, banks, no motors | **5**: 40 RGB pads | **1**: no scrub | **5**: 16 ring knobs + faders |
| **APC64** | **4**: Play/Record | **3**: a *LAUNCH* key (sticker) | **2**: touch strip jumps (3 with pick-up) | **3**: touch strips | **5**: 64 pads + display | **1** | **3**: strips + 1 encoder |
| **APC mini mk2** | **3**: small scene keys | **2**: bare Shift today (4 after Q4) | **4**: fader 9, short throw | **4**: 8 faders, paged | **4**: 64 pads | **0** | **2**: faders only |
| **LPD8 mk2** | **3**: pads all alike: sticker | **3**: two-pad chord | **2**: knob stops short | **2**: knobs | **2**: 8 pads | **0** | **2**: 8 knobs |
| **MaizeDMX** | **5**: big GO/BACK | **4**: X10 | **5**: own GM fader | **5**: 10 faders + flash keys | **4**: X keys | **0** | **3**: faders, no encoders |
| **PMJ Black 1** | **5**: own Go/Back | **1**: none on the board (3 with Set+O) | **5**: own Master | **5**: 10 faders, Groups page | **3**: page keys | **0** | **4**: 4 encoders + 10 faders |
| **FaderPort 2** | **4**: Play/Rew | **4**: Shift+Stop | **5**: 100 mm motor, touch | **0**: one fader, never per channel | **3**: Prev/Next song | **3**: transport, markers, scrub | **2**: one encoder, mode keys |
| **DualSense / DS4** | **5**: armed LT+A/B, from anywhere | **5**: four-control chord, every pad | **0**: no fader | **0** | **1**: Sub GO only, no list changes | **0** | **3**: focus, follow spot |

**What to pick**, in one line each:

- **Running a show:** a pad for GO plus a fader box (MaizeDMX, PMJ or P1-M).
- **Running a Timeline show:** the P1-M.
- **Building looks:** the APC40 mkII.
- **The smallest kit:** the FaderPort 2, for GM, GO and stop.

**Where people see it:**

- **Help:** a new short section in *Control surfaces*, **"Which board for
  which job"**, holding this table and the one-line picks. It is generated
  from the layouts, so it cannot drift (test below).
- **The Control surfaces list:** each board's line gets a tooltip with its
  ratings, plus one plain line under the map: *Good for: GO/Back, GM, group
  levels · Not for: Timeline*.
- **The course:** a short note in the setup lesson, as a link to the help
  section.

---

## 6. Map accuracy: how the drawing becomes the board

1. **Each layout carries a `published` block**, holding the maker's control
   counts by kind, the overall size in mm, and its source (manual and page).
   A test fails when the drawing's counts or aspect ratio stray from it by
   more than 2%. That catches F1, F5 and F6 for good.
2. **Draw what the board prints:**
   - the secondary (Shift) labels, small, under keys
   - key cap colours where they are fixed (the FP2's yellow Solo, red Arm,
     green Play)
   - LED meters and strip LED columns
   - screens
   - the board-local keys, dashed and labelled *board*
3. **Draw screens as screens:** the P1-M's 4 x 4 with the current layer, and
   the APC64's display with its text.
4. **Bench check per board:** one photo beside one map shot at the same
   size, signed off by the ux-reviewer (feedback_visual-check-before-merge).

---

## 7. Implementation plan

ROI = Value x Fit ÷ Effort (days) x risk (L 1.0, M 0.8), as STRATEGY §3.

Every slice follows the same rules:

- It attaches to the Control surfaces map, the layouts, the Workbench or the
  Timeline.
- It adds no menu item.
- It ships with a CHANGELOG line, a help update and a RIG_TEST_PLAN entry.
- It is "passes my tests, not yet on your board" until a bench trace or he
  confirms it.

| # | Slice | Value | Fit | Days | Risk | ROI | Tests (each must fail on today's code) |
|---|---|---|---|---|---|---|---|
| **S1** | **APC mini mk2 stop guard** (Q4): Shift is Shift, Shift + Scene 8 is STOP, the release is guarded, and the help no longer says "no Shift" | 4 | 5 | 1 | M | **16** | sweep: every single control never stops; Shift + Scene 8 stops; a bare Scene 8 says so |
| **S2** | **P1-M truth** (Q1, Q3): 8-fader layout redrawn as section 2.1; fader 8 = GM on channels 8 and 9; strips bank by 7; help fixed ("nine") | 5 | 5 | 2 | M | **10** | layout `published` count test; GM from channel 8 and from channel 9 PB; bank sweep; pixel test of the map |
| **S3** | **Ratings** in the layouts + help table + list tooltip | 3 | 5 | 1 | L | **15** | the help table generated from the JSON equals the committed text |
| **S4** | **APC64 touch pick-up** (Q5) | 4 | 5 | 1.5 | M | **10.7** | a touch far from the dot changes nothing; near it, it follows; GM sweep |
| **S5** | **Colour language** (section 1) on APC40, APC64, mini and LPD8 mk2: one table in code | 4 | 5 | 2 | L | **10** | per board: every job kind maps to its colour; nothing but STOP is red (pixel and MIDI asserts) |
| **S6** | **Map accuracy** (section 6): `published` blocks, FP2's 8 keys, APC64 mode keys and strip LEDs, printed labels, the mini's shift labels | 4 | 5 | 2 | L | **10** | the counts and aspect test for every layout; ux-reviewer shots at 3 sizes |
| **S7** | **Stickers**: fader strips, legend card (Letter/A4), clear tape, `unitMm` for the 4 boards | 4 | 4 | 2 | L | **8** | the PDF page size and each key cut within 0.5 mm; one legend page per page set |
| **S8** | **P1-M screen, option A**: 80 channels, the layer chip, the screen drawn, the iMap sheet or preset; Run, Build, Timeline and Go-to jobs (the "Go to tab" jobs are new) | 5 | 5 | 3 | M | **6.7** | sweep: each of the 80 notes maps to its layer and job; a Build panel in Operate does nothing; SHIFT on every layer + STOP stops |
| **S9** | **Operate fader banks** for APC40, mini, MaizeDMX and PMJ (the P1-M's strip bank, made general in the layout JSON) | 4 | 5 | 3 | M | **5.3** | bank sweep per board; pick-up after every bank change; GM never banked |
| **S10** | **FP2 Session Navigator modes** (Section, Channel, Scroll, Pan, Link, Marker) | 3 | 4 | 3 | M | **3.2** | per mode: what the encoder and Prev/Next do; the fader stays GM in every mode |

**Order (smallest high-value first):** S1 → S2 → S3 → S4 → S5 → S6 → S7 → S8
→ S9 → S10. About 20 days in all. S1-S4 together are about 5.5 days and fix
the three safety findings (F1-F4). S2 and S8 need one P1-M bench session:

- Master-key behaviour
- what the automation key Off sends
- whether a layer key sends anything
- holding a screen panel while pressing STOP
- iMap preset import

Branches: `fix/053-mini-stop-guard`, `fix/053-p1m-eight-faders`,
`feat/053-surface-ratings`, `fix/053-apc64-touch-pickup`,
`feat/053-surface-colours`, `feat/053-map-accuracy`,
`feat/053-legend-card`, `feat/053-p1m-screen`, `feat/053-operate-banks`,
`feat/053-fp2-navigator`. Every test runs on the surface simulator
([SURFACE_SIMULATOR.md](SURFACE_SIMULATOR.md)), sweeps every control
(armed and not, Design and Operate), and asserts rendered pixels for the
map.

---

## 8. Open questions

**Q1. The P1-M's Grand Master (it has 8 faders, not 9).**
(a) Fader 8 is always the GM (on channel 8 and 9); strips 1-7 bank by 7.
(b) Fader 8 is group 8; the GM works only while the board's Master key is lit (today, in effect).
(c) No GM on the P1-M; 8 groups.
**Recommend (a).**

**Q2. The P1-M screen.**
(a) Fixed layers by job: Blue Run, Green Build, Orange Timeline, U1 Go to, U2 Hits.
(b) Panels follow the app's tab.
(c) A soft menu with names on the computer.
**Recommend (a).**

**Q3. The P1-M's SHIFT (it is a screen panel).**
(a) A SHIFT panel in the same corner of all five layers.
(b) SHIFT on one layer only; elsewhere the e-stop is the keyboard's or the footer's.
(c) A footswitch on User A as SHIFT.
**Recommend (a).**

**Q4. The APC mini mk2's stop.**
(a) Shift becomes Shift; STOP = Shift + Scene 8 (*Stop All Clips*), with the release guarded too.
(b) Keep the bare Shift as STOP.
**Recommend (a).**

**Q5. The APC64's GM on a touch strip.**
(a) A touch counts only near the lit dot (pick-up for strips).
(b) No GM on the APC64 by default.
(c) Leave it.
**Recommend (a).**

**Q6. Colours.**
(a) One language on every RGB board, with red only for STOP (section 1).
(b) Each board its own.
**Recommend (a).**

**Q7. Stickers.**
(a) Add the legend card and fader strips to Print Key Labels…, with clear tape for backlit pads.
(b) Keycap labels only (today).
**Recommend (a).**

**Q8. A jog or encoder in Operate (P1-M jog, FP2 encoder).**
(a) Nothing; songs only on keys (Previous/Next Song put a cue on standby).
(b) It steps the standby cue within the list; nothing plays until GO.
**Recommend (a)**, since rule 1 keeps list moves on the screen.

**Q9. Group banks in Operate on the other boards.**
(a) Yes: their bank keys page the group levels (APC40 Bank ◀ ▶, mini Shift + ◀ ▶, MaizeDMX Δ ∇).
(b) Pages stay Design-only.
**Recommend (a).**

**Q10. The PMJ's e-stop.**
(a) Set + O = STOP.
(b) None on the board (the rating says so).
**Recommend (a).**

## Decisions (2026-11-29, board Q371-Q380)

- **Q371 P1-M Grand Master: B.** Fader 8 is group 8; the GM works only while the board's Master key is lit (its master message drives the GM). Strips bank by 8.
- **Q372 P1-M screen: A.** Fixed layers by job: Blue = Run, Green = Build, Orange = Timeline, U1 = Go to (tabs), U2 = Hits; each panel a unique note on MIDI channel 16; ship an iMap preset.
- **Q373 P1-M e-stop: A** (answered 14:06 on the re-ask). STOP + RECORD pressed together is the e-stop, on every layer; no SHIFT panel needed for it. The keyboard's and the footer's stop stay one press.
- **Q374 APC mini mk2 stop: A** ("find another key or put it in A"). Shift is Shift; STOP = Shift + Scene 8; releasing the stop is guarded too.
- **Q375 APC64 touch strip GM: A.** A touch counts only near the lit dot (pick-up for strips).
- **Q376 Colours: A.** One language on every RGB board; red only for STOP.
- **Q377 Stickers: A.** Legend card per mode (Letter/A4), fader strips, clear tape for backlit pads, via Print Key Labels….
- **Q378 Jog/encoder in Operate: A.** Nothing; songs only on keys.
- **Q379 Group pages in Operate: A.** Bank keys page the group levels in Operate.
- **Q380 PMJ e-stop: A.** Set + O = STOP.
- **Q381 PMJ stop release: B.** GO releases a stop with one press (the PMJ has no Shift); only the stop itself takes two keys.
- Earlier: hold STOP 1 s stops a running Timeline (bench 1.4, yes).

## Labels: surfaces differ (his note, 2026-11-29)

- **Frosted, backlit pads** (APC64, APC40, APC40 mkII, APC mini mk2): the label must let the pad's light through and read when lit and when dark. Clear (transparent) label stock with dark text, or text printed knocked out of a translucent tint; never opaque white paper over a pad.
- **Solid, unlit pads** (LPD8): opaque labels are fine; plain paper or vinyl, high contrast.
- **Keys that come pre-labelled** (FaderPort 2, P1-M transport and REC/SOLO/MUTE/SEL, MaizeDMX, PMJ): our job may differ from the printed legend. Print a cover label sized to the keycap that hides the old legend, or a replacement keycap where the key takes one (PMJ: see the keycap research). The legend card lists where the printed legend and our job differ.
- **Default labels use the board's own names wherever the job matches** (PLAY stays PLAY when it is GO's twin, STOP stays STOP, BANK stays BANK), so a label is printed only where our job differs from what's on the board.
