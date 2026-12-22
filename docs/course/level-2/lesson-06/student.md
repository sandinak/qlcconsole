---
layout: student
lesson: "Lesson 2.6"
title: "Busking with Hits"
permalink: /class/2-6/
nav_exclude: true
search_exclude: true
today: "Build three hits ready for a vamp, put them on a Virtual Console page, and fire one live over the running verse."
next: 2-7
next_title: "Lesson 2.7: Sub-cues: stomps inside a cue"
files: [lesson-2-6-start.qlcc]
app: true
words:
  - term: Busking
    means: "Firing looks live by feel, on the music, instead of a fixed list."
  - term: Hit
    means: "A look kept ready to fire by hand over whatever the list plays. It never tracks."
  - term: Virtual Console
    means: "The on-screen desk of buttons and faders (⇧⌘6)."
  - term: Toggle button
    means: "Click: on. Click again: off."
---

## Why

A live show doesn't always follow the plan: the band vamps, a soloist
goes long, an encore. The op busks ([Lesson 0.7](../0-7/)), and a sting
on a drum hit ([Lesson 0.6](../0-6/)) only works if it's ready before
the moment. Hits are those looks, one button away.

## The plan

| Hit | For | Lights |
|---|---|---|
| **Red Stab** | A sting on a drum hit | **TrussW-RGB**: Red, Full |
| **Glow** | A warm hold while the choir resets | **Lanterns**: Amber, Full |
| **Faces** | Every face lit | **AT-W-ALL**: White, Full, aimed at **Center** |

When would you fire each one?

## Steps

1. **File ▸ Open** → `lesson-2-6-start.qlcc`.
2. Click the **Show Tree** tab (⇧⌘4); open **View ▸ Rig Overview** (⇧⌘R)
   beside it.
3. Right-click **Spring Show** → **+ Hit**. Name it `Red Stab`,
   **Return**.
4. Drag **TrussW-RGB** onto the dashed box; **Red** and **Full** onto its
   row.
5. **+ Hit** again: `Glow`, **Lanterns**, **Amber**, **Full**.
6. Again: `Faces`, **AT-W-ALL**, **White**, **Full**, then **Center** on
   its row.
7. Right-click **Hits** → **Make VC Page**: a button per hit.

   ![The Hits section](../../images/lesson-2-6/hits.png)

8. **File ▸ Save As** → `Lesson2-6-yourname.qlcc`.
9. Click the mode button at the top right, which reads **Design**, to go to **Operate** (**Before the House Opens** comes up first: press **Go to Operate**).
   In the **Run** tab (⇧⌘7): **GO**, then **GO** for
   the Verse.
10. **Window ▸ Virtual Console** (⇧⌘6): click **Red Stab**. The truss
    boxes go red over the verse.

    ![The hits on the Virtual Console](../../images/lesson-2-6/vc-hits.png)

11. Click **Red Stab** again: the verse is back as it was.
12. **Run** tab: press **Stop** twice (the second time it reads **Press Again**),
    then click **Operate** at the top right to go back to **Design**.

**Stuck?** The button does nothing: go to **Operate** first. Can't save:
go back to **Design**. No **+ Hit**: right-click a row in the tree.

## Scripted or improvised

The cue list is for what you can write down before the show: the
same cues, in order, every night. Hits and board buttons are for what you
can't: the drum hit, the soloist who goes long. Both light the same
fixtures, and the last one started wins the channel. So the footer says
**Busking over cue 1.0.2** while a button lights what the running cue
lights, and click it to **Park Cue List**. Nothing stops you:
it only tells you who has the lights.

## A hit for one moment

A sting that only makes sense in the chorus shouldn't fire in the
ballad. A hit lives where it belongs in the tree, and fires only there:
right-click the Verse cue → **New ▸ + Hit for This Cue**, or drag **Red Stab**
onto the cue. Outside that cue its button dims and does nothing. Drag
a second hit onto the same button and it fires whichever belongs to the
cue that's live: one **HIT 1** button, a different stab in each song.

## A key that fires a hit

On a busked number your hand is on the keyboard anyway. A hit can be
learned to a computer key the way it can to a MIDI button: right-click the
hit ▸ **Assign to Control…**, press the key (it reads *Key · F5*, with any
modifiers), and pick how it behaves. The window lists every control and
who already has it, so you can see what is free before you press; a press
there only finds the control and fires nothing. It fires in **Operate**; in Design,
only while it is armed: selected in the Show Tree, or in the Run tab's cue
list. It never fires while a text field, the
command line or an editor has the keyboard, and a key the app already uses
is refused with the reason. One control does one job **in one place**:
**Works** in that window says where the trigger is live -- a cue, a
list, or **Everywhere** (where a GO starts). A key with a trigger at the
same place is refused, naming it (**Move It Here** takes it over; **Step
Through Them** keeps both, a press each). At another place it is not: the
narrowest live place fires, so **F5** can be Red Stab in the verse and a
blackout everywhere else.

Learn **F5** to **Red Stab**. In Operate, with the Verse up, press it.

## A pad for each song

When the cues are numbered by song (1.0.1, 2.0.1 ...), each song has a
header row, and a song is a place too: drag a hit onto the song's header
and it fires only while one of that song's cues is up. Learn a pad to it
with **Works** set to **In song 2**, and the same pad to the next song's
hit **In song 3**: when the next song starts the pad is its own, with no
paging. A pad that is a list's **GO** stays GO everywhere -- a GO pad that
fires a strobe in one cue is the wrong-button mistake this rule prevents,
so Assign to Control… refuses it.

Put **Red Stab** in song 2 and learn **F6** to it **In song 2**. In
Operate, GO into song 3 and press **F6**: nothing fires, and the footer
says why.

## Exit ticket

1. Name two moments when you'd busk instead of pressing GO.
2. How is a **hit** different from a cue?
3. You fired Red Stab in the verse. What happened to the verse's lights,
   and when you let it go?
4. Why a button per hit, named for what it does?

## At home

Do one:

- **App:** download [`lesson-2-6-finish.qlcc`](../../shows/lesson-2-6-finish.qlcc).
  Right-click **Hits** → **+ Hit** for an encore look, then **Make VC
  Page** again: a new button, the others stay. A glow eases in where a
  stab snaps: on Glow's page set **Fade in** and **Fade out** to `2`.
  Fire your hits over the song in Operate. Bring in
  `Lesson2-6-Home-yourname.qlcc` (save in Design).
- **Paper:** four hit cards for a vamp (a name for what it does, the
  lights, the moment). A partner sings a vamp; you hold them up on the
  beat. Swap.
