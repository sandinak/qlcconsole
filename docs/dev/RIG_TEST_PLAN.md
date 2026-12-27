# Live-Rig Test Plan — recent features

A checkable test set for the fork's recent work, written to be run **on the real
rig by an operator/student** (no source knowledge needed). Work top-to-bottom;
tick each ✅ / ❌ and jot what you saw. Anything ❌ → note the cue/fixture and grab
a phone photo or screenshot.

## Rig prerequisites
- At least a few **moving heads** (pan/tilt + a separate dimmer) and a **pixel
  panel / LED strip** patched and visible (real or in the 2D monitor).
- A **MIDI keyboard** on an input (for the note-effect tests) and, if you have
  one, a **second MIDI controller** (Launchpad/APC) on another input.
- An **audio input** (line-in or mic) for the audio tests.
- For section H: the **PMJ (OpenDeck)** control surface patched as an input.
- For section I: at least one **truss** in the plot with **2+ fixtures bound**
  to it (some centered, some off-axis), plus a platform/pipe/stand/tower/image
  so a genuinely mixed multi-select drag (§I12-13) has more than one kind to
  test.
- Run with: `build/main/qlcconsole -o <your show>.qxw` (dev build), or the
  installed app (section K).
- To capture effect internals on a failure, relaunch with
  `QLC_EFFECT_DEBUG=/tmp/effect.log build/main/qlcconsole -o <show>.qxw` and attach
  `/tmp/effect.log`.

---

## A · MIDI note effects (Keys / Puddles / Comet)
Use a look that targets the **pixel panel**, with the effect (e.g. MIDI Puddles)
and a colour or two nested under it (see §B).

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| A1 | Open the look's effect params; open the **MIDI source** dropdown | Lists your inputs **by name** (e.g. "Universe 9 — Launchkey"), not a number slider | |
| A2 | Pick your keyboard as the source; play notes | Panel reacts to the keyboard only | |
| A3 | Click **Learn range…**, play your lowest key then highest, click **Stop & lock** | noteLow/noteHigh snap to the played notes; readout shows them | |
| A4 | Play your lowest key | Lights the **far-left** column | |
| A5 | Play your highest key | Lights the **far-right** column | |
| A6 | Play a single note on a multi-pixel fixture | Lights **individual pixels**, not the whole fixture flat | |
| A7 | Switch the effect script (Keys → Puddles → Comet) | Output **changes live**; note range / source / axis **carry over** (don't reset) | |
| A8 | Change **Axis** to Vertical | Notes spread across **rows** instead of columns | |
| A9 | Drag any effect param slider while playing | Change takes effect **immediately** on the rig | |
| A10 | Stop playing; leave the look up and idle | No flicker; the machine's load/CPU **stays low** while idle (it should wait for input) | |
| A11 | (2 controllers) Set one effect's source to the keyboard, another's to the Launchpad | Each effect reacts only to **its** device | |

---

## B · Looks tree — effect vs fixture colour
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| B1 | On an effect look, drag a **Colour onto the Effect** row | It **nests under** the effect; the panel is NOT flatly pre-lit that colour | |
| B2 | Play the effect | Strikes show in that colour on a dark panel (no wash-out) | |
| B3 | Drag a colour to the **top level** (above the effect) | It now **lights the fixtures** as a static base | |
| B4 | Right-click a nested colour → **Move to fixtures (static base)** | It jumps to the top level | |
| B5 | Right-click a base colour → **Feed effect ▸ <name>** | It nests under that effect | |
| B6 | Select a nested colour, press the **Up** arrow past the effect | It pops **out** to a base | |
| B7 | Look at the fade columns | Effect **Fade In** = "—"; nested colour fades = "—"; a base colour's fades are editable | |

---

## C · Effect behaviours
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| C1 | On an effect look, set its **Fade Out** (e.g. 2 s) in the Looks tree; run then stop the look | The effect **trails off** over 2 s instead of snapping black | |
| C2 | Apply an **RGBScript "Sunset"** look on the panel | **No flashing**; smooth; load is reasonable | |
| C3 | Set Sunset's **Playback = Once (hold last)** | Plays through once and **holds** the final frame (doesn't restart) | |
| C4 | Audio look "Audio VU"; set **Start/End Hz = 40–150**; play bass-heavy music | Reacts to the **kick/bass**, ignores highs | |
| C5 | Same, **Start/End Hz = 3000–5000** | Reacts to **cymbals/hats**, ignores bass | |
| C6 | Create an effect look with **no fixtures** assigned | Drives **nothing** (no random rig output) | |

---

## C2 · One-shot effects (Wand / lifecycle)
Use a look on the pixel panel with the **Wand** effect.
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| C2a | Run the look once | The wand sweeps across the panel **one time** and clears — it does NOT loop | |
| C2b | Put the look on a chaser step and run the chase | The sweep **fits the step** (finishes about when the step ends), landing in time | |
| C2c | In the effect panel set **One-shot length = 3 s**, run again | The sweep now takes ~3 s regardless of the step (per-look override wins) | |
| C2d | Set One-shot length back to **auto** | Length follows the cue/step again | |

## D · 2D monitor / aim targets
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| D1 | Add an Aim target used by a scene with **both movers and a fixed panel** | Aim traces draw **only to the movers**; the fixed panel gets **no trace** | |
| D2 | Remove that target | Traces **disappear immediately** (no need to resize the window) | |

---

## E · Mark / move-in-black — MANUAL
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| E1 | Select some **dark** movers; aim/colour them (apply the next look); click **Mark** | They hold that position **while staying dark**; a **dashed violet outline** appears on them in the 2D monitor | |
| E2 | Bring those fixtures up in a cue/look | They reveal **already in position** (no sweep); the mark **auto-releases** (outline clears) | |
| E3 | Mark some, then click **Unmark all** | All marks clear; outlines gone | |

---

## F · Mark / move-in-black — AUTOMATIC (the big one)
Run your show as you normally would (chaser **or** show timeline).
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| F1 | Turn on **Auto MIB** in the Programming toolbar | Button stays lit | |
| F2 | Step to a cue where a mover is **dark**, and the **next** cue reveals it **pointing somewhere else** | During the dark cue the mover **quietly pre-swings** to the next position; violet outline in the monitor | |
| F3 | Let the next cue fire | The mover comes up **already aimed — no visible sweep** | |
| F4 | Set up a case where two cues are **back-to-back** (little gap) | The planner **skips** the pre-set (not enough dark time) rather than sweeping live | |
| F5 | **TIMING CHECK:** if F2 pre-sets too *late* (still moving when lit) or never | Note it — the **dark-gap** lead time needs tuning (currently ~0.8 s, dev to adjust) | |
| F6 | Turn **Auto MIB** off | Planner's pre-sets release; manual marks (if any) stay | |

---

## G · Odds & ends (quick)
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| G1 | Simple Desk → **per-fixture** view with many fixtures | A **horizontal scrollbar** lets you reach them all | |
| G2 | Fixtures page, an ArtNet universe | Shows the **target IP + universe**, not just "ArtNet" | |
| G3 | (If you have an encoder controller) map a **relative knob**; turn it | Smooth, no jumps; **invert** flips direction; live preview tracks | |

---

## H · Control surface (PMJ)
Board connected and patched as a MIDI input for the whole section.

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| H1 | Launch with the PMJ connected | Blackout (`O`)/Blind (`Seq`) LEDs dim when idle; everything else that doesn't do anything yet stays dark (not lit-for-no-reason) | |
| H2 | Press `O` | Output blacks out; `O` LED goes bright | |
| H3 | Press `Seq` | Blind engages; `Seq` LED lights bright (was a hardware LED-channel wiring bug, since rewritten to the board — confirm it actually lights now, not just toggles) | |
| H4 | Turn the Master fader | Grand Master follows | |
| H5 | Focus a Look with a **PanTilt** palette; turn Enc 1 clockwise | On-screen XY pad dot moves **right**, live output pans with it | |
| H6 | Turn Enc 2 (tilt) clockwise | Dot moves down/up consistently — same "clockwise = increase" rule as pan | |
| H7 | Focus a **Color** palette; move faders 1-6 | Labelled "1 R".."6 UV"; each drives the matching channel live, in sync with the on-screen color dialog | |
| H8 | Focus a **Dimmer** palette; move fader 1 | Drives intensity live; faders 2-10 stay inert | |
| H9 | Focus nothing (no palette open in the Look Editor) | All faders 1-10 stay dark/inert — no stray submaster fallback | |
| H10 | Press an "N-Up" button while its fader is in use | Zeroes that channel; the button's own LED lights only when its fader is actually in use | |
| H11 | Switch which Look is focused while the board stays connected | Fader LED highlighting updates immediately — no stale highlight from the previous Look | |
| H12 | (Selection mode) Open a Scene with several fixtures in the Programming tab; press `Select` 1-10 | Toggles that target fixture into the programmer selection; LED brightens once it's actually selected | |
| H13 | Press `Load` on a strip | Replaces the whole selection with just that one target fixture | |
| H14 | With a fixture selected via Select/Load, move faders 1-6 | Drives that fixture's intensity live — first-time-tested write path for this mode, worth watching closely rather than a quick glance | |
| H15 | Unplug/replug (or unpatch/repatch) the PMJ mid-session | LEDs re-sync to the board without an app restart | |

---

## I · Lighting Studio: truss / rig geometry
Needs a truss with 2+ bound fixtures (see prerequisites). Almost none of this
section has ever been confirmed with a real click-drag on an actual canvas —
it all shipped on code review, so treat every ❌ here as genuinely new
information, not a regression check.

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| I1 | Fresh launch of a show that reopens directly into Lighting Studio | Trusses, layers, and every fixture render immediately — the canvas is never briefly/silently empty | |
| I2 | Drag a free fixture onto a truss, touching but not centered | Attaches on drop, stays exactly where you dropped it (not forced onto the centerline) | |
| I3 | Drag that fixture further away, off the truss's edge | A red "detaching" border appears as a warning before it actually lets go | |
| I4 | Drag the truss itself | Every bound fixture moves with it, keeping its own offset from the truss | |
| I5 | Click directly on one bound fixture (not the truss) | Only that fixture selects/moves — the truss does **not** come along | |
| I6 | Click the truss itself | Truss + all its bound fixtures highlight together as a group | |
| I7 | With the truss selected (previous step), click one of its own fixtures | Selection narrows to **just** that fixture — doesn't stay stuck moving the whole group | |
| I8 | Look at a fixture sitting right on the truss body | No tether line drawn (only an off-truss fixture gets one) | |
| I9 | Drag a fixture off the truss surface, still touching | A dashed tether line appears back to its anchor point, roughly perpendicular to the truss | |
| I10 | Select the truss while an off-center fixture is tethered to it | The tether line **and** that fixture's own outline both turn amber together | |
| I11 | Right-click a bound fixture → **Detach**, then click it alone afterward | The truss no longer gets pulled into the selection (this was a real saved-data corruption bug — the fix only prevents it going forward; an **already-corrupted older file** needs a fresh truss+fixture setup, not this same file, to test cleanly) | |
| I12 | Unlock the plot, select everything (Ctrl+A), drag to recenter, then reload the file | Every item kind — fixtures, trusses, platforms, pipes, stands, towers, images, targets — keeps its new position | |
| I13 | Drag a genuinely **mixed** selection (some fixtures + some trusses/platforms together) | All of them keep their new position, not just whichever one you happened to grab | |

---

## J · Hardware tab: power + universe usage
| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| J1 | Hardware tab → select a universe | Right pane shows the 512-cell address grid, colour-coded per fixture, with a legend | |
| J2 | Hardware tab → Power folder → **Add power source…**, then **Add circuit…** | New source/circuit appear nested under Power | |
| J3 | Drag a fixture from anywhere in the tree onto a circuit | Assigns it; the footer Power chip (⚡) updates | |
| J4 | Click the footer Power chip | Opens the Circuits dialog | |

---

## K · Release 0.1.0 — run this first (October's work)
Run the installed app (`/Applications/qlcconsole.app`, from the 0.1.0 DMG) on
the show machine — kronk — with the office rig. Not while the soak is
running on it (`pgrep -f "run_soa[k].py"`): it drives the same rig.

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| K1 | Open qlcconsole from the Dock / Finder | It opens straight into qlcconsole — no window asking Fixture Editor or qlcconsole | |
| K2 | Help → About | **0.1.0**, and under it the build (`4.14.2+qlcconsole.N`) and a commit; Finder → Get Info also says 0.1.0 | |
| K3 | Double-click a `.qlcc` in Finder (app closed) | The show opens; a `.qxf` opens in the Fixture Editor | |
| K4 | First output to the rig | macOS asks to allow **local network** access; allow — the rig answers | |
| K5 | Open DanceHysteria-0.3, run looks with effects | The rig follows; the footer **Load** stays well under full | |
| K6 | Chaser editor on a chase: set **Cue** numbers, tick it **Main cue list**, **Renumber** | Numbers stay; the footer shows **Next:** the cue GO plays | |
| K7 | GO (⌘↩) and Back (⌘⇧↩) from another window (e.g. the Studio) | The main list steps forward / back; Next: updates | |
| K8 | Untick a step's box in the Step column (or right-click → Skip) | GO, Next and Back pass over it; it's greyed in the VC cue list | |
| K9 | (If QLab is to hand) Settings → Show control: OSC on; from QLab send `/cue/1/go` (or MSC GO on the patched MIDI input) | That cue fires; STOP / ALL OFF stop it | |
| K10 | Speed masters: assign a chase to one, **Tap** a tempo | The chase steps on the taps; the footer shows the master's beat — and nothing blinks with nothing playing | |
| K11 | Rig Overview (⇧⌘R), **GPU** ticked, Quality Fast, rig lit | Smooth; washes have soft-edged pools, profiles crisp; untick GPU — same picture, slower | |
| K12 | Rig Overview → **Layers** → untick a layer | It leaves the overview at once; the Studio's layer eye shows hidden too; **Show all** brings it back | |
| K13 | Operate (run) mode: Studio layer **eye** and **A** buttons | They work; the **lock** is greyed (Design only) | |
| K14 | New show, change something, quit → **Don't Save**; reopen | No "recover the autosave?" question | |
| K15 | Change something, force-quit (Activity Monitor), reopen | The autosave **is** offered back | |
| K16 | F1 on the Programming tab, the Patch dialog, the footer | The right guide opens; pictures fit; a click shows one full size | |
| K17 | Save the show, quit, reopen | Nothing moved, lost, or changed value | |

---

## L · Control Map (MIDI / OSC triggers)
A MIDI controller with LEDs (an APC, a Launchpad, the PMJ) patched as an
input, with its **feedback** line patched to the same device and its input
profile chosen. Then an OSC sender (TouchOSC, QLab) on the OSC plugin.

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| L1 | Build: right-click a scene → **Assign to Control…**, press a pad | The dialog names the pad (the profile's name, or "Note 60 (C4), MIDI ch 1"); OK | |
| L2 | Press the pad, then again | The scene starts, then stops; the pad's LED is lit while it runs, dark after | |
| L3 | Set the mode to **Momentary** (Connections ▸ Devices ▸ Show control & sync ▸ Control Map) | On while held, off on release; LED follows | |
| L4 | Show Tree: Assign to Control… on a cue list, press its pad twice | GO, then the next cue; the LED is lit while the list runs | |
| L5 | Assign to Control… on a cue and on a hit | The cue is jumped to (its LED lit while it is on stage); the hit plays as its mode says | |
| L6 | Start the scene from the Workbench or a VC button | The pad's LED lights anyway | |
| L7 | Save, close, reopen the show | The triggers work and the LEDs show what runs, without learning again | |
| L8 | Unplug and replug the controller | The LEDs come back as they were | |
| L9 | An OSC message from TouchOSC / QLab (learn on a scene) | It fires; the Control Map row names it | |
| L10 | Open the saved show in stock QLC+ 4.14.4 | It opens; nothing else is lost | |

---

## Known rig-verify focus (tell the dev)
1. **F5 — Auto-MIB dark-gap timing** is the #1 unknown: the "how soon does the
   next cue fire" figure was never tested against a running chaser/timeline.
2. **E2 / F3 — mark auto-handoff** release point (does it let go exactly as
   intensity comes up, no flash or late snap?).
3. Anything in **A3–A5** if the note-range mapping still feels off on your panel.
4. **Section H (PMJ)** — individual pieces were each confirmed once, in
   isolation, across many separate rounds; the whole set has never been run
   through together end-to-end on one board in one sitting.
5. **Section I (truss geometry)** — a long chain of canvas-interaction fixes,
   almost none of them confirmed with a real click-drag on the actual canvas.
6. **Save/reload round-trip** — after working through H/I, close and reopen
   the file. Nothing should silently move, disappear, or reinterpret channel
   values (ties to the fixture-mode-change data-corruption risk already
   flagged elsewhere).

## S · Control surfaces: the safety floor (CS1)

Run on the real desk after any build that changes a surface; the numbered
steps, with what to expect, are in
[Control surfaces ▸ Checking your board](../features/control-surfaces.md#checking-your-board)
(PMJ Black 1 steps 1-9, APC40 mk2 1-5 and its stop steps 4-5, MaizeDMX stop steps 4-6, X-Touch Mini 1-3, Stream Deck with
Companion 1-4). Record the build and the desk.

## T · A stop is never one control (053 stop guards)

For each board: plug it in, open a show with something running (a cue
playing), and set up the board as the app offers. Press every other control
of the board once first; nothing may stop the show. Record the build.

**T1 · APC mini mk2** (Shift is a Shift; the stop is Shift + Scene 8)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T1.1 | Tap **Shift** alone, then **Scene 8** (*Stop All Clips*, the lowest of the 8 keys at the right of the grid) alone | Nothing stops. The footer says *APC mini: Shift + Scene 8 stops.* after Scene 8 | |
| T1.2 | Hold **Shift**, press **Scene 8** | ALL OFF, the footer says so | |
| T1.3 | After the stop, press **Scene 1** (*Clip Stop*, the top one) alone | Still stopped; the footer says *Shift + Scene 1 releases the stop* | |
| T1.4 | Hold **Shift**, press **Scene 1** | Released (GO) | |
| T1.5 | Open **Connections ▸ Control surfaces**, the mini's map | **Scene 8** reads *Shift+STOP* and **Shift** is drawn as the board's Shift | |
| T1.6 | A computer that had the mini's stop on its bare Shift (an earlier build): start the app with the mini plugged in, tap **Shift** | Nothing stops; Scene 8 is the stop now | |

**T2 · iCON P1-M** (STOP + RECORD together, on every screen layer)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T2.1 | Press **STOP** alone | Nothing stops; the footer says *P1-M: STOP + RECORD stops.* | |
| T2.2 | Press **STOP** and **RECORD** together, then let go; repeat pressing **RECORD** first | ALL OFF both ways | |
| T2.3 | Switch the touchscreen to each layer in turn (blue, green, orange, U1, U2) and press **STOP + RECORD** on each | ALL OFF on every layer (with the SHIFT panel showing or not) | |
| T2.4 | Hold **LATCH** (the P1-M has no Shift key) and press **STOP** | Does not stop | |
| T2.5 | In the Timeline mode (**TRACK**) with a Timeline playing in Operate, hold **STOP** and press **RECORD** | ALL OFF at once; the STOP half pauses the Timeline, then the chord stops everything (no second stop) | |
| T2.6 | Press **STOP + RECORD** and, still holding them, tap **PLAY**; let go of both, tap **PLAY** at once; wait a second, press **PLAY** | At the stop the footer says *P1-M: stopped. PLAY releases the stop.*; the PLAY while held and the one at once say *Let go of STOP + RECORD, then press PLAY.* and release nothing; the last one releases it (and GOes) | |
| T2.7 | Hold **STOP** alone for 3 s | Never an e-stop (in the Timeline in Operate it pauses the Timeline only) | |

**T3 · PMJ Black 1** (Seq + O)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T3.1 | Press **O** alone (Design) | Blackout toggles as before; nothing else | |
| T3.2 | Press **Seq** alone | Blind toggles when you let go of it | |
| T3.3 | Hold **Seq**, press **O** | ALL OFF; no Blackout and no Blind change | |
| T3.4 | Hold **O**, press **Seq** | ALL OFF (in Design the O may have toggled Blackout first: say if it did) | |
| T3.5 | In Operate: hold **Seq**, press and hold **O** for 2 s | ALL OFF at once; no Blackout follows after the hold | |
| T3.6 | Press every other key and move every fader and encoder | None stops the show | |

**T5 · APC64 stop** (Shift + Stop All Clips)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T5.1 | Press **Stop All Clips** (Launch 8) alone | Nothing stops; the footer says *APC64: Shift + Stop All Clips stops.* | |
| T5.2 | Hold **Shift**, press **Stop All Clips** | ALL OFF | |
| T5.3 | After a stop press **Play** alone, then **Shift + Play** | Bare Play says it needs Shift; Shift + Play releases | |

**T6 · APC40 mkII stop** (Shift + Stop All Clips, board Q391)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T6.1 | Press **Stop All Clips** alone | Nothing stops; the footer says *APC40: Shift + Stop All Clips stops.* | |
| T6.2 | Hold **Shift**, press **Stop All Clips** | ALL OFF | |
| T6.3 | After a stop press **Play** alone, then **Shift + Play** | Bare Play: *APC40: stopped. Shift + Play releases the stop.*; Shift + Play releases | |
| T6.4 | Open the APC40's map | **Stop All Clips** reads *Shift+STOP* in red | |

**T7 · MaizeDMX stop** (X10 + X9 together, board Q391)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T7.1 | Press **X10** alone, then **X9** alone | Nothing stops; after X10 the footer says *MaizeDMX: X10 + X9 stops.*; X9 switches to Move when let go | |
| T7.2 | Press **X7** (Colour), then hold **X10** and press **X9** | ALL OFF; still the Colour page | |
| T7.3 | Press **GO** once | Released (GO) | |
| T7.4 | Hold **X9**, press **X10**; then **GO** | ALL OFF, the page stays Colour (X9 never lights); GO releases | |

**T4 · APC64** (strip 8, the Grand Master, picks up near its lit dot)

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| T4.1 | Set the Grand Master to about 80 % (footer) and touch strip 8 at the very bottom | Nothing changes; the footer says *GM waiting: bring the fader to 80 %* | |
| T4.2 | Touch strip 8 at the top | Nothing changes (about 100 % is outside a tenth of 80 %) | |
| T4.3 | Touch strip 8 at the dot (about 80 %) and slide down to the bottom | The Grand Master follows the finger, down to 0 | |
| T4.4 | Lift, touch far from the new dot, then slide the finger up to the dot | Nothing changes until the finger reaches the dot, then it follows | |
| T4.5 | Brush strip 8 anywhere with a fingertip quickly | The Grand Master never jumps | |
| T4.6 | In **Connections ▸ Control surfaces** ▸ Board Log, touch strip 8 | The log has the *Strip 8 touch* note on before the strip's value; if it comes after, say so (the pick-up depends on the order) | |

## S2 · iCON P1-M: eight faders and the Master key (053, fix/053-p1m-eight-faders)

On his P1-M (Mackie Control on Port 1, DAW 1 set up in iMap as in
[the P1-M's check, step 1](../features/control-surfaces.md#icon-p1-m)),
a show with ten fixture groups, in Design. Record the build and the Board
Log's **Copy** for steps 4 and 5.

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| S2.1 | Open **Connections ▸ Control surfaces**, the P1-M's map. Count the faders, then the keys right of the strips | **Eight** faders (no ninth). Right of the strips: DAW 1-3, five layer keys, the 4 x 4 screen (F1-F8 and eight empty panels, no SHIFT or TRACK), channel and bank keys, Flip, Lock, the automation row, one row of six transport keys, Shuf, Master, Move, the jog, Zoom. A 12-segment meter above each strip's REC/SOLO/MUTE/SEL stack | |
| S2.2 | Put the map beside the board (one photo each, same size) | Parts are where the board has them, in the same order; any part missing or wrong is named in the report | |
| S2.3 | With the **Master** key **dark**, move fader 8 from bottom to top | Group 8's level follows (Fixture Manager's group master); the footer's Grand Master does not move; the map's fader 8 lights | |
| S2.4 | Press **Master** (it lights). Move fader 8 | The footer's Grand Master follows; group 8's level does not move | |
| S2.5 | Board Log ▾ Clear, then press **Master** twice, touch fader 8, move it, let go | **Copy** the log: the message the Master key sends (note or CC number) and fader 8's pitch bend MIDI channel (8 dark, 9 lit) and its touch note (111 dark, 112 lit) | |
| S2.6 | With Master lit, move the footer's Grand Master to about 30 % | Fader 8 drives to about 30 % (the app sends the master fader, channel 9). Press Master again (dark) and move the footer's Grand Master: say whether fader 8 still moves (the board may ignore channel 9 while dark) | |
| S2.7 | **BANK ▶** with ten groups | Strips show 9-10 (chip *Cues · 9-16*); fader 8 has nothing; the Grand Master (Master lit) still moves it | |
| S2.8 | Press each screen panel (F1-F8) with the layer showing them, then **FLIP** and **LATCH** | The Board Log shows F1 54..., Flip 50, Latch 78; nothing else of the panels is expected yet | |

## S3 · Console keys are this computer's (053, feat/053-surfaces-s3)

Board Q431-Q436, [SURFACES_STATIC.md](../design/SURFACES_STATIC.md). Two
boards at most on USB: the **iCON P1-M** (Mackie Control on Port 1) and the
**Akai APC mini** (mk1, no drawing). A show *A* with no Control Map, and an
older show *B* saved by 0.5.3 with the P1-M set up in it (its F1-F8 in its
file). Record the build.

| # | Step | Expect | ✅/❌ |
|---|------|--------|------|
| S3.1 | Quit the app. Plug in the P1-M only. Start the app, open show *A* in Design. **Control ▸ Control Surfaces… ▸ Boards**, the P1-M, hover **F6** | The map's F6 reads **Blackout**; its tooltip says *Blackout · this computer: in every show on this computer*; the table's **Kept** column says *this computer* for F1-F8 | |
| S3.2 | Press **F6** on the board | Blackout on (the footer says so); press again: off | |
| S3.3 | **File ▸ New**. Press **F6** | Blackout on, then off: the key works with no show set up | |
| S3.4 | **Desk Roles** tab: open the fold **Console Keys on iCON P1-M (8)** | Eight rows, F1-F8, each with its job and *live* | |
| S3.5 | Open show *B* | A window: *Move Console Jobs to This Computer?* with **Move**, **Not Now**, **Never for This Show** | |
| S3.6 | **Not Now**. Press **F6** once | One Blackout (on), never on-then-off; **Who has it now** lists nothing for F6 | |
| S3.7 | Close and open show *B* again; **Move** | *Moved 8 console jobs…* with **Undo**; the title bar shows the show modified; nothing is saved | |
| S3.8 | **Undo** in that window | The show's copies are back (map: F6 still *this computer*, the show's copy silent); open *B* again and choose **Never for This Show**; open it once more: no question | |
| S3.9 | In Operate with a Pad Run armed, hold **LATCH** and press **F7** | Fade and stop over 5 s; F7 alone does nothing and the footer says why | |
| S3.10 | Unplug the P1-M; plug in the **APC mini** (mk1) on its own. **Desk Roles**, then **Boards ▸ APC mini ▸ Use Its GO, Back and Grand Master…** | On the plug-in nothing is learned. The button gives GO (Clip Stop), Back (Solo) and the Grand Master (Slider 9), never STOP; the window says to learn STOP in Desk Roles | |
| S3.11 | Plug the P1-M back (two boards). Show Review ▸ **This computer** | A line *iCON P1-M: 8 console jobs, all live* | |
