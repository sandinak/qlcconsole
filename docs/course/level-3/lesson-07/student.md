---
layout: student
lesson: "Lesson 3.7"
title: "House lights, work lights and power"
permalink: /class/3-7/
nav_exclude: true
search_exclude: true
today: "Add the house lights, work lights and a power relay with the output rules they need, then type a preshow: house up, half, out."
next: 3-8
next_title: "Lesson 3.8: Running a real show"
files: [ShowChoir-Classroom.qlcc]
app: true
words:
  - term: House lights / work lights
    means: "Over the audience, out when the show starts / plain bright light for working on stage."
  - term: Relay
    means: "A switch the console controls, for power: on or off, never dimmed."
  - term: Blackout
    means: "Takes every light to zero at once. Press again to bring them back."
  - term: Grand Master (GM)
    means: "The one fader over everything: the **GM** slider in the footer."
  - term: Output rules
    means: "Per fixture: **Ignore Blackout**, **Ignore the Grand Master**, **Switch (relay)**, **On when not in use**."
  - term: Behaves as
    means: "What a fixture is on stage: **Light**, **Machinery**, **One-shot**, **Switch** or a **Hazard** (**Burst** or **Running**). It decides whether building the show may move it and what a stop does to it."
  - term: Spotter
    means: "The crew member who watches a hazard (flame, CO₂, fog, a laser) and lets it fire from controls of their own: **Hazard hold** for a burst, **Hazard arm** and **Hazard kill** for one that runs."
---

## Why

House lights and work lights aren't part of the design, but they frame
it: the house going out tells the audience the show is starting
([Lesson 0.7](../0-7/)), and a work light must never vanish on a
Blackout while the crew is on stage.

## On paper

For a show day (load-in, house opens, the show, intermission, strike):
who's in the room, and are the house lights, work lights and stage power
on?

Roles: Driver, Navigator, Designer. Switch after each fixture.

## Steps

1. **File → Open** → `ShowChoir-Classroom.qlcc`.
2. Click the **Fixtures** tab (⇧⌘2); open **View → Rig Overview** (⇧⌘R).
3. **Add ▾ → Add Fixture…** → **Generic → Generic**. **Name**
   `House Lights`, **Channels** 1, **OK**.
4. The same for `Work Lights` and `Stage Power`.
5. Right-click **House Lights** → **Output Rules…**: tick **Ignore
   Blackout** and **Ignore the Grand Master**, **OK**. An amber badge
   appears on its icon.

   ![The Output Rules dialog for House Lights](../../images/lesson-3-7/output-rules-house.png)

6. The same for **Work Lights**.
7. **Stage Power** → **Output Rules…**: tick **Switch (relay)**, **Ignore
   Blackout**, **Ignore the Grand Master** and **On when not in use**,
   **OK**.

   ![The Output Rules dialog for Stage Power](../../images/lesson-3-7/output-rules.png)

   Its icon gets an **S**: it now *behaves as* a **Switch**. A switch, a
   curtain or a kabuki drop moves only when the show runs (GO, Back),
   never because you clicked a cue while building, and a stop leaves it
   as it is. Fog, flame and strong lasers are **Hazards**: a click never
   fires them, and a GO fires them only as the **spotter** lets it. A
   flame or CO₂ jet (**Burst**) fires only while the spotter holds their
   **Hazard hold** button, pressed after you call them on standby (the
   footer shows the call; a button held down before it never counts).
   Who spots each hazard is the show's: **File ▸ Show Settings ▸
   Hazards** gives each hazard its list of spotters — the board operator,
   people holding HOLD on their phones, or both — and **every** spotter
   on the list must hold before it fires, so a jet watched by two
   spotters needs both hands. Fog, haze and lasers (**Running**) run once
   every spotter on the list has armed them (**Hazard arm**, or **ARM**
   on the phone), until **Hazard kill**. Spotters on phones are set up
   there too: tick **Spotters use their phones** (it asks for a show PIN),
   press **Apply**, and each spotter's row shows a QR that pairs their
   phone to their name. A paired phone's **KILL** works at once; its HOLD
   and ARM wait for the show PIN (a kill can only make the stage safer). A pad board can show each spotter's state (NO
   PHONE, SAFE, STANDBY, READY, REFUSED, FIRING, CUT, ARMED) in a colour
   and a blink: **Control ▸ Control Surfaces… ▸ Put the Spotters on This
   Board** (on an iCON P1-M the screen's green page writes each name over
   its state word). Those pads are lamps only; pressing one never holds, arms or
   fires anything. A kind of fixture is set once for every unit of it in
   the same tab's **Hazard types**: Burst or Running, a Burst limit, the
   clearance the permit asks for, and **Needs an LSO** for a laser, which
   then fires only with a laser safety officer on its list. Why: the
   person who can see the stage decides, not the operator at the desk. A
   cue that reaches a hazard the spotter hasn't let fire skips it, and the
   footer says so.

8. **Settings** (⌘,) → **Advanced**: leave **"On when not in use"
   fixtures come on** at **When you switch to Operate**. Close Settings.
9. Click the **Show Tree** tab (⇧⌘4), click the **Command** line, and type
   each line, then **Return**:

   ```
   production "Spring Show"
   list "00-Preshow"
   cue + "House up"
   "House Lights" dimmer Full
   TrussC-RGB colour Blue dimmer Full
   cue + "House to half"
   "House Lights" dimmer Half
   cue + "House out"
   "House Lights" dimmer Out
   ```

10. Click **0.0.0 House up**: blue cyc, house lights at full.
11. Click **Blackout** (top right). The cyc goes dark; the house lights
    stay. Click **Blackout** again.
12. Drag the **GM** slider down, then up. The cyc follows; the house
    lights and relay don't.
13. **File → Save As** → `Lesson3-7-yourname.qlcc`.

**Stuck?** **Add ▾** greyed out: you're in Operate. Click **Operate** at the top right to go back to Design. "Can't find House":
quote names with spaces, `"House Lights"`. Cyc stays dark: Blackout is
on, or the GM is down.

## Exit ticket

1. What are **house lights** and **work lights** for?
2. Which output rules did you give the house lights, and why?
3. Why is a power **relay** a switch and not a dimmer? Why shouldn't
   clicking a cue while you build switch it?
4. When does our Stage Power relay come on by itself, and where is that
   set?

## At home

Do one:

- **App:** in your `Lesson3-7-yourname.qlcc`, add an intermission: a cue
  that brings the house to full and the stage to a quiet look, and one
  that takes the house out for Act 2. Bring in
  `Lesson3-7-Home-yourname.qlcc`.
- **Paper:** fill in the show-day table for a show you've seen or worked,
  then write its preshow and intermission as cues: number, name, house,
  stage, fade time.
