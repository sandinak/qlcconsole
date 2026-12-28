# House rig and tour package

A touring show carries its own lights (the **tour package**) and uses
the lights each room already has (the **house rig**). qlcconsole keeps
the two apart: the tour package is saved in the show, and each venue's
house rig is saved with that venue. When you move the show to the next
room, apply that room's venue and its house rig comes in. The tour
package stays exactly as it was.

The venue is the one you apply with the **venue chip** in the footer (or
**View ▸ Venue…**, or **Focus ▸ Venues** on the Lighting Studio toolbar),
kept in the file next to the show with its focus corrections. See [Venue
focus](focus-calls.md#venues-corrections-that-stay-with-the-room).

## The venue chip

The footer says which room the show is set up for, beside **Ready** and
the Grand Master: **Venue: Lincoln HS**, or **Set Venue…** (a click
chooses one) with no venue applied. It is always there in the qlcconsole and Everything
views; in Classic QLC+ only once the show has a venue.

![The venue chip in the footer, amber: Lincoln HS clashes with the show's own rig](../images/venue-chip.png)

1. The chip: the venue applied, and here its clashes with the show
   ("· 2 clashes"). It turns **amber** with the count while there are
   any.

Click it for the **venue menu**. **View ▸ Venue…** and **Focus ▸
Venues** in the Lighting Studio open the same menu.

![The venue menu: switch, new, rename, the venue page, venue focus, the focus report and the clashes](../images/venue-menu.png)

1. **Switch Venue ▸**: the show's venues, and **None** (the show's own
   calibration, rig and patch). Clashes are listed first, as with Apply
   now (see [The clash check](#the-clash-check)).
2. **New Venue…**: name the room you are in; its corrections start from
   the venue changed last. It is applied at once. **From a Show…** in
   the same dialog takes the room's house rig from another show file (see
   [A venue from another show](#a-venue-from-another-show)).
3. **Rename…** the venue applied. Its corrections, house rig and patch
   go with the name.
4. **Rig and Universes…**: [the venue page](#the-venue-page).
5. **Venue Focus…**: run the focus calls in this room.
6. **Focus Report…**: the venue's focus, light by light.
7. **Clashes (n)…**, only when there are any: the venue page, its clash
   list in front.

The venue menu needs a saved show: a venue's corrections are kept in a
file beside it, so until the show is saved its entries are greyed with
**Save the show first**. While Quick focus or Venue focus is running,
switching venue is refused (the heads are being worked on): leave it
first. **New Venue…** then makes the venue but doesn't apply it, and a
name the show already has is refused — switch to that venue instead.

The chip follows everything that changes it: a venue applied, renamed or
deleted, a fixture patched onto the room's channels. When the show was
last focused for a venue more than 20 hours ago, the chip says **Venue:
Lincoln HS?** and the menu starts with **Still at Lincoln HS?…** until
you answer (see [Still at the
venue?](focus-calls.md#venues-corrections-that-stay-with-the-room)).

## Owner: Tour, House or Rental

Every fixture has an owner:

- **Tour**: it travels with the show. This is the default.
- **Rental**: hired for the run; it travels with the show too.
- **House**: the room's own.

Set it on a **fixture group** and every fixture in the group follows:
open the group in the Fixture Manager and pick **Owner** beside its
name (**Not set (Tour)** until you do). One fixture can say otherwise in
**Fixture Properties** (its **Owner** row; the first choice follows the
group and says what that gives: "From FOH wash: House"). A fixture in two
groups that disagree takes the first group's owner. A fixture nobody
says anything about is Tour.

## Where a house fixture is saved

With a venue applied, a fixture that becomes House goes into **that
venue's file**, not the show's: the fixture, its place on the plot and
its place in the show's groups. Add a fixture to a House group while
Lincoln HS is applied and it is Lincoln HS's. Set a house fixture back
to Tour and it comes on tour: the show keeps it from then on.

Applying another venue takes the old venue's house rig off and puts the
new one's on. **None** leaves only the tour package. Neither changes the
show file, so the show is not marked modified.

With **None** applied, House is only a label: the fixture is still saved
in the show. When you then apply a venue, its page offers **Move the
show's house fixtures in**. Nothing moves until you press it.

## Cues on whatever house rig the room has

Write cues against **groups** ("FOH wash", "Side L"), not single house
fixtures. The group belongs to the show; each venue fills it with its
own house fixtures. A Show Tree cue with a layer on FOH wash plays on
Lincoln HS's front-of-house pars at Lincoln HS and on the Grand Hall's
at the Grand Hall.

To fill a group for a venue, apply the venue and put its house fixtures
in the group, in the Fixture Manager or the group's head-layout grid, as
you would any fixture.

A value set on one house fixture by itself (a classic scene's channel,
an EFX fixture) belongs to that fixture only, and it does not carry to
another venue's rig. Use groups for house lights.

## Universes: slots, the room's patch, not ours

Change a universe's **Slot** here, on the **Connections ▸ Universes**
toolbar (beside **Universe name**) or in the universe pane on
**Connections ▸ Devices** (under **Name**): **Tour** or **House**. It says which kind of fixture you mean to
put there ("U1 to U4 Tour, U5 and U6 House"). The clash check lists a
house fixture in a Tour slot and a tour fixture in a House slot.

**The room's patch.** Networks differ from room to room. With a venue
applied, change an output on the Connections tab (an Art-Net node's IP,
an sACN universe, a USB interface) and the change is that venue's: the
venue keeps the outputs of every universe as they are then. The show
file keeps the show's own outputs. Apply None and the show's go back
on; apply the venue again and its go on.

**Not ours.** A room's house desk often keeps some channels: the house
lights, or a whole universe. Mark them on the venue page. Nothing of
ours is sent there:

- **A whole universe**: nothing at all is sent to its outputs, Blackout
  and Blind included.
- **A range** in a universe we use (401-512, say): our frames carry zero
  there, whatever asks for them. DMX has no gaps, so a desk that shares
  the line needs a merge (HTP) at the node; marking the whole universe is
  the clean way.

A fixture can't be patched onto channels that are not ours: the Patch
dialog marks it **CONFLICT**.

## The venue page

**Rig and Universes…** in the venue menu (for the venue applied; greyed
until one is), or **Rig and Universes…** in the focus calls list (for the
venue chosen beside it: with **None** or **New Venue…** chosen, it asks
you to choose a venue first), opens the venue page. Apply the venue first to change its house rig or its
patch; **Not ours** and the clash check work either way.

![The venue page: the house rig, each universe's slot, output and channels not ours, and the clash check](../images/venue-rig-page.png)

1. The house rig: the venue's house fixtures and the groups they fill.
2. Each universe: its slot, its output in this venue, the channels not ours.
3. Keep the outputs on the Connections tab as this venue's patch.
4. What clashes now.

- **House rig**: its house fixtures and the groups they fill, and **Move
  the show's house fixtures in** when there are any (while the venue is
  applied).
- **Universes**: each universe with its **Slot** (Tour or House; change
  it here or on the **Connections ▸ Universes** toolbar), its **Output in this
  venue** (the venue's own, or the show's), and **Not ours** (type
  `all`, a range such as `401-512`, or several: `1-24, 500-512`).
- **Keep this patch for Lincoln HS** makes the outputs on the
  Connections tab now the venue's; **Use the Show's Patch** forgets them.
- **Clash check**: what clashes now.

## The clash check

**Apply Now** (in the focus calls list, beside the venue), or **Switch
venue ▸** in the venue menu, first lists what clashes with the show, with
**Apply anyway** or **Cancel** (the default). Once a venue is applied, the
footer's chip turns amber with the count while anything clashes, and
**Clashes (n)…** in its menu opens the list.
Starting the focus calls on a venue applies it without asking, so press
Apply Now first in a new room:

- **Overlap**: two fixtures on the same addresses in a universe, at
  least one of them the room's: a house fixture and a tour or rental
  fixture, or two house fixtures.
- **Not ours**: a fixture on channels the venue keeps.
- **Slot**: a house fixture in a Tour slot, or a tour fixture in a House
  slot (only once the show has House slots).

A house fixture on a tour fixture's addresses goes in **unpatched**,
keeping the address it wants, so it never drives the tour fixture's
channels. Opening a show whose venue has clashes says so, and the Patch
dialog lists the venue's clashes under its table.

## A venue from another show

A room's house rig is often already a show file: one made from the
room's own desk (an Eos export, say), with its fixtures patched, placed
on a plot and grouped. **New Venue…** ▸ **From a Show…** makes the venue
from it in one go:

- its fixtures come in as **House**, at their places on its plot, into
  this venue only;
- they go on **one universe** of this show, the one you keep for the
  room, each at the address it had there;
- its groups are matched to this show's by name, and you confirm each
  match;
- **this show's file is not changed** (not marked modified either).

The dialog:

1. **Name**: the room ("PMS Auditeria"). Whatever you typed in New
   Venue… is carried over.
2. **Show file**: **Browse…** to the room's .qlcc. Nothing changes yet;
   the rest of the dialog fills in.
3. **Its fixtures go on**: the universe of this show kept for the room.
   It suggests the first House slot with no tour fixture on it, else the
   first universe with nothing on it. Each line says what is on it now.
   When every universe has the show's fixtures, it says **Choose a
   universe…** and chooses none. A universe with the show's fixtures on
   it takes a tick, **Use it anyway**: while the venue is applied, that
   universe goes to the room's output instead of the show's.
4. **Output in this room**: where that universe goes in the room:
   - **USB DMX interface**: the room's DMX line through an interface
     plugged into this computer (only the ones plugged in now are
     listed);
   - **Art-Net node**: a spare node's IP address and Art-Net universe;
   - **Not yet**: nothing goes out for that universe in this room until
     you choose (the default when no USB DMX interface is plugged in);
   - **As the file had it**: what the other show sent its universe to.
     That is the network the file was made on, not the room's: the
     clash check flags it. **It really sends there**: a file made at the
     office sends the room's universe to the office's network (an
     Art-Net node on 172.18.2.0/24, say), so with the venue applied on a
     computer on that network the office rig gets the room's levels.
     Choose it only to try the file as it was.
5. **Groups**: each of its groups, with the group of this show it fills.
   A group with the same name (case aside), or a similar one
   ("1st Elect." and "1st elect"), is suggested, and waits for your tick
   in **Confirmed**; choosing a group yourself confirms it. **Make
   Venue** says how many are still to confirm. A group left **Not
   matched** fills nothing: it waits in the venue under its own name.
6. **What comes in**: how many fixtures, on which addresses ("69
   fixtures on U4 1–315"), how many groups fill and wait, anything to
   know (a fixture with no definition on this computer, fixtures from
   more than one universe, fixtures that hung on the other show's
   trusses), and **the clash check** of the venue as it would be.
7. **Make Venue** makes it and applies it. The note that follows says
   what came in, with **Undo** (the venue off the rig and removed).

A fixture that hung on one of the other show's trusses is placed where
it hung, free of any truss, with its aim and lens: this show's structure
is the one house fixtures hang on. Move it on the plot as any house
fixture if the room's rig differs.

**The venue's universe on the venue page.** **Rig and Universes…** for a
venue made this way has a **This venue's universe** box: which universe
it is and what it was made from, the **Output in this room** choice
again with **Use This Output** (on at once while the venue is applied;
a change to that universe on the Connections tab is not kept for the
venue by itself: use this, or **Keep This Patch**),
and the groups still waiting, with **Match Groups…** to match them once
this show has a group for them.

### Lining up the room

The room's file has its own plot, measured from its own grid's corner,
so its house rig would land wherever that corner happens to put it. A
venue made from a show is **lined up** instead: the room is moved so
that

- **its centre line is on the show's** (left and right), and
- **its drape is on the show's upstage line** (up and downstage).

The tour rig, its trusses, its stage targets and its aims never move:
the room is placed under them. Heights are not moved (both files measure
from the stage floor), and nothing is turned. This show's file is not
changed.

- **The show's upstage line** is a stage piece (Lighting Studio, Plot
  layers ▸ Stage ▸ **Upstage line**): on Auto, the show's own cyc.
- **The room's drape** is taken from its file: its most upstage cyc,
  traveler or scrim across its centre line, else its back wall, its deck,
  its grid. **New Venue from a Show** lines the room up by itself; **What
  comes in** says on what ("Lined up: the centre line, and the drape at
  Cyclorama 2").

The venue page (**Rig and Universes…**) has a **Room** box:

- what the room is lined up on and how far it is moved, in Settings ▸ Appearance ▸
  Units ("The room stands 10' 0" toward stage right and 6' 9" upstage
  of where its file has it"); a venue made before this says **Not lined
  up with this show**;
- **Line Up the Room**: reads the room's file again (beside the show, or
  one you choose) and lines it up. Use it for a venue made before this
  version, or after the room's file changed;
- **Drape downstage of Cyclorama 2 by**: when the show's drape hangs on a
  pipe in front of the room's cyc, how far, measured on site. The house
  rig moves with it.

A house fixture moved on the plot while the venue is applied is kept in
the room's own coordinates, so lining up again never adds one move to
another. Moving the show's upstage line (the drape found a foot further
upstage) moves every lined-up venue's house rig with it, never the tour.
A venue made by hand (house fixtures placed at the venue) has no room
file and needs no lining up: what is placed there is placed under the
show already.

**The clash check** adds two lines for such a venue:

- **Output**: its universe has no output in this room yet, or still
  sends what the other show had, or goes out this show's own output for
  that universe, or its Art-Net node is chosen but nothing on this
  computer reaches it yet (it is kept, and goes out by itself once the
  network is there; the venue page says **waiting**).
- **Slot**: a tour or rental fixture on the venue's universe.

### On site: the five checks

The numbered steps below are the whole visit. If you have ten minutes,
these five say whether the room is ready; each names the steps that do it.

1. **The datum is right.** Venue chip ▸ **Rig and Universes…** ▸
   **Room** says **Lined up** on the room's centre line and its upstage
   drape (steps 11 and 12). Measure where your drape hangs against the
   room's and type the distance in **Drape downstage of … by**; it is
   shown and typed in Settings ▸ Appearance ▸ Units (feet and inches by default).
2. **The house roles are filled.** **Roles** ▸ **Fill Roles…**: House
   Lights, Stage Wash Front, Stage Wash Top and Work each list lights, and
   **Flash** shows they are the right ones; a role the room has none of
   says **none in this room** (steps 14 to 16). These are the four
   generic House groups the board asked for (Q281 a): House FOH is Stage
   Wash Front, House Electrics and Top Lights are Stage Wash Top, House
   Lights is House Lights. They are made in your show on first use, and
   filled only for this room.
3. **The house cues work.** **House to half**, **House out**, **Stage
   up**, **Stage out**, **Work lights** each do what the step says on the
   room's lights and leave the others (steps 17 to 19). A relay circuit
   just stays on at half; note what it really does.
4. **The patch reaches the room.** The room's universe has an output (the
   USB DMX interface or an Art-Net node), the chip has no amber, the
   clash list says **No clashes**, one house light and one tour light each
   come up on their own line only (steps 2 to 6, 9 and 13).
5. **Follow-through.** Save, close and open the show: the venue and its
   roles are still there. Switch to your office venue: the show is as it
   was, and the room's lights go dark. Write down each place a step did
   not do what it says.

### On site: checklist

Take the show with its venue file beside it (the venue is in
`<show>.venues.xml`). In the room, with the USB DMX interface and the
room's DMX line:

1. Plug the USB DMX interface into the laptop and the room's DMX line
   (5-pin) into it. **Expected:** nothing on stage changes yet.
2. Open the show. **Expected:** the footer says **Venue:** and the room's name, amber
   with "· 1 clash" if the output was left at Not yet.
3. Venue chip ▸ **Rig and Universes…**. **Expected:** the **This venue's
   universe** box names the universe and says **Its output here: none**
   (or the one chosen at home).
4. **Output in this room** ▸ **USB DMX interface**, pick the interface
   in the list, **Use This Output**. **Expected:** the Output clash
   leaves the list; the chip loses its amber (if nothing else clashes);
   the Connections tab shows the interface on that universe.
5. Raise one house fixture (Simple Desk or a house group at full).
   **Expected:** that light comes up in the room, and only that one.
6. Raise one tour fixture. **Expected:** it comes up through the show's
   own Art-Net nodes, as at home; the room's lights don't move.
7. Run a cue written on a group the room's lights fill. **Expected:** the
   room's lights in that group play it.
8. **Blackout**, then the **GM** down and up. **Expected:** the room's
   lights follow both, as every light does.
9. Unplug the USB interface for five seconds and plug it back.
   **Expected:** the house lights stop while it is out and come back
   without choosing it again.
10. Note any house fixture whose place on the plot is wrong; move it on
    the plot (the venue keeps it).
11. Venue chip ▸ **Rig and Universes…** ▸ **Room**. **Expected:** it says
    **Lined up** on the room's cyc (a venue made before this version:
    **Line Up the Room** first). Measure where the show's drape hangs
    against the room's cyc; type it in **Drape downstage of … by**.
    **Expected:** on the plot the room's lights move up or downstage by
    that much; the tour's trusses and lights stay put.
12. Look from the house at a house light the plot says hangs on the
    centre line and **Flash** it. **Expected:** the light that comes up is
    on centre, and the plot draws it where it hangs against the tour's
    trusses.
13. A spare Art-Net node instead of USB: in step 4 choose **Art-Net
    node**, type its IP and Art-Net universe. **Expected:** as step 5,
    through the node.
14. Venue chip ▸ **Rig and Universes…** ▸ **Roles** ▸ **Fill Roles…**.
    **Expected:** one row per role; House Lights lists the room's house
    circuits, Stage Wash Front its FOH lights, each with why; Side and
    Back say **none in this room** if the room has none.
15. **Flash** each row that has lights. **Expected:** the lights that come
    up are that role's (the house lights, the FOH...); untick a row that
    is wrong.
16. **Fill Roles**. **Expected:** the note says what it filled and, the
    first time, that it made the role groups, the standard cues and the
    Global hits.
17. Fire the **House to half** hit. **Expected:** the house lights go to
    half over 5 s (a relay circuit just stays on); nothing on stage
    changes. **House out**: the house goes out, aisle lights stay.
18. Fire **Stage up**. **Expected:** the front and top light come up to
    full white over 3 s, the room's ColorSources included. Fire **Stage
    out**. **Expected:** the stage light and the cyc go out over 3 s; the
    house and work lights don't change.
19. Fire **Work lights**, then let it go. **Expected:** the work lights
    snap on, and off again when it is let go.

## Roles: house lights and stage light in any room

"House to half", "Stage up" and "Work lights" mean the same thing in
every room, on whichever lights the room has. A **role** is the job a
light does there; the show has eight:

| Role | What it is |
|---|---|
| **House Lights** | the audience's light |
| **Aisle** | aisle and step lights; House out leaves them on |
| **Stage Wash Front** | light on the stage from the house side: FOH, box booms, balcony rail |
| **Stage Wash Top** | down light from the overhead electrics |
| **Side** | booms, ladders, shins in the wings |
| **Back** | from upstage, toward the house |
| **Cyc** | lights on the cyc or backdrop |
| **Work** | the crew's light |

Each role is an ordinary fixture group of the show, in a **Roles**
folder, that each venue fills with its own lights, as any group is
filled (above). A cue written on the role plays on whoever fills it in
the room applied. Power relays, running lights and blues get no role:
their output rules already keep them on or leave them alone.

**Fill Roles.** With the venue applied, venue page ▸ **Roles** ▸
**Fill Roles…** (also on the note New Venue from a Show closes with).
Each role's row lists the room's lights suggested for it and why:

1. a word in the light's name, else its groups' names: House, Aisle,
   Work; FOH, Front, Box Boom; Top, Down; Side, Boom, Shin, Ladder;
   Back; Cyc. Relay, Hall, Blue, Backstage and Spare are no role;
2. a moving light is left for you to add by hand;
3. a CYC (its model) is Cyc;
4. otherwise where it hangs, with the room lined up: more than 3 ft (in
   your **Settings ▸ Appearance ▸ Units**) downstage of the curtain line is Stage
   Wash Front; over the stage and above 10 ft is Stage Wash Top; lower
   is Side.

A light on channels the room keeps (**Not ours**), an unpatched one and
one you already put in a role are never moved. **Flash** lights a row's
fixtures in the room for a moment, so you check a suggestion by looking.
Untick a row that is wrong, then **Fill Roles**: every ticked row
becomes that role's lights in this venue. **Edit…** opens the selected
role's group in the Fixture Manager to add or take out lights by hand.
**Not used** lists the room's lights in no role, each with its reason.

The first Fill Roles also makes what plays on them:

- the eight role groups (a group of yours already called "Cyc" is used
  if you say so, keeping its owner; else, or when it holds tour lights,
  the role is made beside it as "Cyc (role)" and the note says why; yours
  is never renamed or changed);
- the palettes **Full**, **50%**, **Out** and **Open White** in a
  **Roles** folder (an existing palette with exactly that value is used
  instead);
- six **standard cues**, reusable cues in the Show Tree's Library (they
  and their hits wait until the show has a production):

  | Cue | What it does | Fade |
  |---|---|---|
  | **House to half** | House Lights at 50% | 5 s |
  | **House out** | House Lights out (Aisle stays) | 5 s |
  | **House full** | House Lights and Aisle full | 5 s |
  | **Stage up** | Stage Wash Front, Stage Wash Top, Side and Back full | 3 s |
  | **Stage out** | Stage Wash Front, Stage Wash Top, Side, Back and Cyc out; house and work untouched | 3 s |
  | **Work lights** | Work full (let go: back to what the show plays) | 0 s |

- one **Global hit** per standard cue, an **override** hit at the top
  of the Show Tree, so it can be fired any time the ways any hit is: a
  VC button (Make VC Page), the pad, a key, the Control Map or the
  phone's Run page; it wins over what the show plays
  there (see [Show Tree hits](show-tree.md)).

Each layer sets the dimmer **and Open White**, so a light with no
dimmer channel (a ColorSource patched in 3-channel RGB) comes up white
at the level. Positions are never set. The cues' levels and fades are yours to
change, and so are their names: each is found by what it is, not what
it is called. A later Fill Roles adds back a standard cue you deleted,
with its hit; a hit you deleted from a cue that is still there stays
deleted, and a cue you edited is never changed.

**Relays in House Lights.** A house circuit on a relay is on or off; it
can't dim. Fill Roles sets each relay it puts in House Lights to
**Switch** for this venue (the light is the venue's, so the show is not
changed), and its note names them. A relay is a one-channel light whose
definition only says Off and On, or whose name says Relay, as an Eos
export names it ("Ch 15 Relay Linear House Lights"). With Switch, a
level of 50% and over is full on and anything less is off, so **House to
half** leaves the relays on and **House out** turns them off. To make
one dim again, apply the venue, right-click the light in the Fixture
Manager, choose **Output Rules…** and untick Switch.

Switching venues re-plans the standard cues for the new room's lights.
During the show (Operate) that waits for Design, as a venue's head turns
do: the cues go on playing on whoever fills each role, but a role that
was empty in the last room stays dark until the show is back in Design.

**A role the room lacks** is empty and its layer sends nothing. Its row
in the Show Tree says **none in PMS Auditeria**; when the venue keeps
channels for the room's own desk (**Not ours**), the House Lights row
says **call the house desk**. Show Review (VEN-11) only speaks up about
a standard cue that lights nothing at all in the room.

A role holds the room's lights only: a tour or rental light can't be
put in one, by Fill Roles or by hand, so House to half or Stage out never
touch your show's own lights or the looks you programmed.

## Seeing who owns what

- **Overlay: Owner**, on the Lighting Studio plot's bar, colours the plot: Tour blue,
  House amber, Rental violet. The tooltip says where the owner comes
  from and whose file a house fixture is in.
- The **Inventory** panel shows **[House]** or **[Rental]** beside a
  fixture that is not Tour.
- The **patch list** (**Fixtures ▸ Patch List…**, or the Lighting
  Studio's **More ▸ Print & Reports ▸ Patch List…**) has an **Owner** column once any
  fixture is not Tour, and its **Owner** filter shows only the Tour,
  House or Rental fixtures; the copy, CSV, XLSX, PDF and labels follow
  it.

## Old shows

Nothing changes in a show that never uses owners: every fixture and
group is Tour, every universe a Tour slot, and nothing extra is written.
A venue with no house rig, no patch and nothing marked not ours applies
exactly as before, and so does a venue that was never lined up: its house
rig stands where it did until **Line Up the Room**.
