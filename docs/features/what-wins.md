# What wins

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

Two things ask for the same light. Which one do you see? The higher step
wins.

![What wins: Lock Out Hazards, hazard kill, STOP ALL, Blackout and the Grand Master over it all, then the Simple Desk down to a held last look](../images/what-wins.png)

To ask about one light right now, select it and press **⌘I**:
[Why is this on?](troubleshooting.md#why-is-this-light-on) names what sets
it, highest first.

## The short version

1. **Your own hand beats the show.** The Simple Desk is on top, in
   Design and Rehearsal. In Operate it only shows the levels.
2. **The show beats what is left over** from before it.
3. **Between cues, hits and scenes, the brightest wins**, and for
   everything else (where it points, the gobo) the last one wins.
4. **STOP ALL, then Blackout, then the Grand Master are over all of it**,
   the Simple Desk included. Only a parked light gets past the Grand Master.
5. **A flame, a cannon or a strong laser does nothing until its spotter
   lets it**, whatever step asks.

## Every step, highest first

| | What | Takes the light, or shares it? | Let go of it with |
|---|---|---|---|
| 1 | [**Simple Desk**](other-improvements.md#simple-desk-wins), in Design and Rehearsal | Takes it | Click **Simple Desk holds N** in the footer |
| 2 | **Park** | Takes it | **Unpark** |
| 3 | **Quick Focus**, **Refine** and focus calls | Takes it | Leave it |
| 4 | **Flash** and **Locate** (which light is which?) | Takes it | It ends by itself |
| 5 | **Highlight** | Takes it, at full | Turn it off |
| 6 | **Edit Live**, and a layer you ride on the board | Takes what you moved | **Store**, or turn it off |
| 7 | A Virtual Console button set to **Flash**, with **Override priority** | Shares brightness, takes the rest | Let go of the button |
| 8 | An **override hit** | Takes it | Let the hit go |
| 9 | An **effect** | Takes it | Stop it |
| 10 | A cue you click in **Design**, a timeline track set to **Override**, and a Virtual Console slider that **monitors** its channels, once you move it | Takes it | Click away, stop it, or reset the slider |
| 11 | **Cues**, **hits**, **scenes**, plain **Flash** buttons and plain **sliders** | Shares it | Stop it |
| 12 | A timeline track set to **Background** | Shares it | Stop the timeline |
| 13 | What is left over: **Hold at end**, and a light getting ready in the dark (**Move in Black**) | Shares it | The footer's **Overrides** chip; the cue, for a move in black |

**Takes it**: you see that level even when something lower is brighter.
**Shares it**: brightness goes to the highest level, and so does each
colour of an RGB light. Everything else (pan, tilt, a gobo, a colour wheel)
goes to whatever set it last.

A plain slider sets those once, so a running cue takes them straight back.
To move a head by slider over a cue, tick **Monitor the selected channels**
in the slider's properties: it then sits at step 10.

Channels held from the Virtual Console are planned as a step of their own,
right under the Simple Desk. That isn't built yet.

## Inside a cue

A cue sorts out its own layers first, then joins the steps above as one
thing. The most specific one wins: a value the cue sets beats one tracked
in from an earlier cue, a layer beats the cue's own look, and a layer
inside a layer beats the one around it.
[Who wins](show-tree.md#who-wins) has the whole rule with an example.

- **Block** stops earlier cues tracking in; **Release** lets one layer go.
- **Solo** plays only the layer you picked. The cue's other layers stop
  asking until you turn it off. It doesn't silence the steps above.
- **Move in Black** only moves a light that is dark, so nothing on stage
  loses to it.

## Over it all

| | What it does | When you let go of it |
|---|---|---|
| **Lock Out Hazards**, on the Run tab | Every flame, cannon and laser is off, over any arm, hold, cue or phone. It stays on when the app restarts | Off until it is armed and fired again |
| **Hazard kill**, or not armed | That flame, cannon or laser is off | Off until it is armed and fired again |
| **STOP ALL** | Ends the look and lets go of the Simple Desk | Nothing comes back, by timecode either: press GO |
| **Blackout** | Hides every light, turns lasers and hazards off | The lights come back. Lasers and hazards wait for the next GO |
| **Grand Master** | Turns every light down | They come back up |

**Blackout is about light.** It never moves a curtain, a drop or a relay, and
a cue can still move one while it is on. Heads stay where they point. A laser
goes off whatever kind of channel fires it.

**Letting Blackout go never fires anything.** A laser, a flame or a hazer it
cut stays off until the next **GO**, even with its cue still running or its
hold still down. A GO pressed during Blackout doesn't count. In Design,
clicking a cue does. A laser that counts as a plain light also comes back if
you take it down to 0 and bring it up again. **Why is this on?** says when
Blackout is what keeps it off.

**STOP ALL works under Blackout**: turn Blackout off afterwards and the stage
stays dark.

## On the way out

When the steps have settled, the winner goes through these, in order:

| | What it does | What gets past it |
|---|---|---|
| **Group master**, then **Grand Master** | Turns the winner down, never up | Park. A fixture set to **Ignore the Grand Master** gets past the Grand Master |
| **Channel modifier** (Channel Behaviour) | Bends the level: inverted, a curve | Nothing |
| **Input passthrough** (a house desk through this one) | The higher of the two goes out | A Show-only fixture or a hazard takes none of it |
| **Blackout** | Brightness to 0; lasers and hazards off | A curtain, drop or relay. A light set to **Ignore Blackout**, never a laser, a flame or a cannon. A hazer set so goes off too, until the next GO ([below](#a-hazer-that-ignores-blackout)) |
| **Blind** in Design | Nothing new reaches the rig; lasers and hazards off | A fixture set to **Ignore Blackout**, never a laser or a hazard |

Blackout takes a parked light out too, and so does Blind. In Operate, Blind
changes the picture only: the stage plays on.

**STOP ALL** stops cues, hits, effects, scenes and the timeline at once, with
no fade. It turns off **Highlight**, and lets go of the Simple Desk, the
Virtual Console's sliders and **Hold at end**. Curtains stay where they are, until the next GO. A
parked light stays parked. **Fade and stop** fades Highlight and Hold at end
out with the look, and leaves the Simple Desk alone.

### A hazer that ignores Blackout

**Blackout** turns every hazard off, and a hazer set to **Ignore Blackout**
is one of them. It stays armed, and the next GO to a cue that sets or keeps it
runs it again, **even while Blackout is still on**. Letting Blackout go turns
it off once more, until the GO after that. To keep it off in Blackout whatever
the cues do, leave **Ignore Blackout** unticked.

## Lights, curtains, lasers and flames

What a thing is decides who may reach it at all.
[Behaves as](fixture-manager.md#behaves-as) says which kind each one is.

| | Design | Rehearsal | Operate |
|---|---|---|---|
| **A light**, or a laser whose definition says **class 1 to 2M** | Everything, a cue you click too | Everything but a cue you click: that waits for GO | The same, without the Simple Desk |
| **Curtain, drape, turntable**, a **kabuki drop**, a **relay** | GO, a hit or a button you press, a slider, the Simple Desk. Never a cue you click, or Highlight | The same | The same, without the Simple Desk |
| Anything set to **Show only** | Nothing | GO, a hit or a button you press, a slider, the Simple Desk | The same, without the Simple Desk |
| **Laser, class 3R and up** (3a on an older US label), class **Unknown** or **no class given**; **fog** and **haze** | Nothing. The rig views draw it, marked **SAFE** | A cue's GO, once every spotter has **armed** it, or its own Simple Desk faders while **armed** | A cue's GO, once **armed** |
| **Flame, sparks, confetti and CO₂ cannons** | Nothing. The rig views draw it, marked **SAFE** | A cue's GO, while its spotters **hold**, or its own Simple Desk faders while they **hold** | A cue's GO, while they **hold** |

For the last two rows nothing else gets through in any mode: not a slider, an
override hit, an effect, Highlight or the programmer.
[Hazards and arming](fixture-manager.md#hazards-and-arming) has the whole rule.

- **Off always wins.** **Lock Out Hazards**, the spotter's **Hazard kill**,
  STOP ALL, Blackout, Blind coming on, a Park and setting the channel to 0
  turn a hazard off at once.
- **A strong laser has no safe low level.** Dim is still on.
- **A laser is a hazard until its definition says otherwise.** Only a class
  of 1, 1M, 2 or 2M in the fixture's definition makes it a light. Fixture
  Properties can make a unit more hazardous, never less.

## If you know another version

- **0.6:** the Simple Desk sits at step 6, so Park, Quick Focus and
  Highlight beat it, and a curtain held by a stop or by a cue you clicked
  doesn't answer to it. Riding a layer on the board, and Rehearsal, are new
  in 0.7. The rest is the same.
- **QLC+ 4:** highest wins for brightness and last wins for the rest, as
  you know it, at step 11.

## Try it

In **Rehearsal**, one light with a dimmer, in a cue at 50 %.

1. **GO** the cue. The light is at 50 %.
2. Set its dimmer to 20 % on the **Simple Desk**. It drops to 20 %: the
   desk takes it, lower or not.
3. Press **⌘I**. The Simple Desk is the top line and the cue is under it.
4. Pull the **Grand Master** to half. The light goes to 10 %.
5. Put the Grand Master back and reset the channel on the Simple Desk. The
   cue has the light again, at 50 %.
