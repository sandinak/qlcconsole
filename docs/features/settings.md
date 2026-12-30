# Settings

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

Every setting is in one window: **Settings…** (**⌘,**), in the qlcconsole
menu on a Mac and the File menu elsewhere. **File ▸ Show Settings…**
(**⇧⌘,**) opens the same window at this show's own pages.

![The Settings window at its Network page: a tree on the left with qlcconsole, This Computer and This Show; on the right, the networks this computer is on and what goes out on each](../images/settings-window.png)

## Whose setting is it?

The tree on the left has three tops. Each says who its settings belong to:

| Top | What is in it | Where it is kept |
|---|---|---|
| **qlcconsole** | How you like the app, in every show | On this computer |
| **This Computer**, with its name | What this computer is and may do, whatever show is open | On this computer. It never travels with a show |
| **This Show**, with its file's name | What this show needs, on any computer | In the show file |

A top is a page too: click it for the settings that belong to the whole of
it. Its other pages are under it, A to Z, and a page's parts are under the
page (Performance has System Check, During Operate, DMX Output and Engine).
Click a part to go straight to it. **⊞** and **⊟** above the tree unfold and
fold all of it, and one you folded by hand stays folded.

No setting is in two places. A new show that isn't saved yet has its own
pages too: they are saved with it.

In Operate you can still read this show's pages, but not change them. Two are
the exceptions, for putting something right in the middle of a show: **Show
Network**, because adding the network you are on is how held output is let go,
and **Web Pages**, for a phone that can't reach its page.

## Finding a setting

- **Search** at the top left looks in every page, at names, choices and what
  each setting does. It finds other words for a thing too: *panic*, *SSID*,
  *metric*. **Esc** ends the search.
- **Point at a setting** to see what it does. On a greyed one, it says why.
- A page or a box that is greyed under a line about a
  [level](getting-started.md#levels) belongs to a higher one, and the line
  has the switch.
- **F1** opens the help for the page you are on.

## What is off its default

A setting you changed has a small **↺** at the end of its row. Point at it to
see the default, and click it to go back. The page's row on the left counts
them (*2 changed*), and **Changed Only** under the search lists every one
from every page. For this show's settings the default is how a new show
starts.

Changes apply as you make them: there is no OK or Cancel. The few that could
send light somewhere new, or that need the PIN, ask first.

## qlcconsole

On its own page:

- **When the App Starts**: **Open the last show**, and **Start new shows in
  the Classic view** ([Coming from QLC+ 4](coming-from-qlc4.md)).
- **Autosave**: **Keep a recovery copy** (each computer its own), and how
  often, from 1 to 60 minutes
  ([Starting the app](getting-started.md#starting-the-app)).
- **QLC+ 4**: copy its recent shows and preferences into qlcconsole. It is
  only there when this computer has some.

### Appearance

How the window looks.

- **Theme**: Default, Tan, Blue, QLC+ Original, Red Shift, VS Code Dark. Red
  Shift and the dark ones are kinder near a stage or an audience.
- **Toolbar style** of the tabs, the top bar and every tab's tools:
  **Automatic** (the default), **Icons and text**, **Icons only** (point at
  one for its name) or **Text only**. Automatic fits the tabs to the window:
  full names when they fit, then short names (I/O, Studio, Tree, Console,
  Desk), then icons alone. It measures again when you resize, switch the
  Workspace view, or put a tab in its own window, and Run always stays on the
  bar.
- **Stop All, Blackout, Blind and Design | Operate sit** in the top bar or in
  the status bar, beside the other show chips. The shortcuts are the same
  either way.
- **Lengths and weights in**: feet and inches (the default), inches, metres,
  centimetres or millimetres. Every length the app shows or reads follows it.
- **Always show scroll bars**: macOS normally shows them only while you
  scroll, which hides that a long list goes on past the edge. On Windows and
  Linux they are always shown and this changes nothing.
- **Colour menu sections** tints the parts of a right-click menu, and
  **Shift-click a tab to open it in a window** does what it says.
- **Footer**: how the speed masters show their beat
  ([Speed masters](effects.md#speed-masters)). Which chips the footer has is
  chosen in **View ▸ Footer**
  ([The footer, chip by chip](other-improvements.md#the-footer-chip-by-chip)).
- **Tips**: on or off, show them again, and all of them at once
  ([Tips](getting-started.md#tips)).

### Editing

- **Show Tree**: what **Record** and **Duplicate** do without asking
  ([Show Tree](show-tree.md)), and whether a cue you pick in Design plays on
  the stage or only in the rig views.
- **Command Line**: a terminal's keys for editing what you type there:
  **Emacs keys**, **vi keys**, or both at once
  ([Editing the line](show-tree.md#editing-the-line)). Then what the prompt
  shows (the last part of the path, or all of it), and how many lines the
  terminal opens to, and in which colours
  ([The line as a terminal](show-tree.md#the-line-as-a-terminal)).
- **Locate Flash**: the colour, brightness and number of flashes when you
  ask where a light is.
- **Effect script editor** (Advanced): the app's own, or your computer's
  editor for .js files.

### AI Assist

Off until you turn it on ([AI Assist](ai-assist.md)).

## This Computer

On its own page is **Timeline Click**: whether the click on the beat makes a
sound, and how loud ([Shows](shows.md)).

### Control Surfaces

The **Blackout key guard** ([A Blackout key](control-surfaces.md#a-blackout-key)),
and a button to the [Control Surfaces](control-surfaces.md) window.

### Network

**Networks** draws the networks this computer is on now, and follows them as
cables and Wi-Fi come and go. Each network has a card with whose it is, the
connection and address this computer has there, and a row for each thing that
uses it:

| The line | What it means |
|---|---|
| Green | DMX is being sent |
| Amber and broken | DMX is held: this is not one of the show's networks, or its connection is off below |
| Red, ending in a cross | DMX has no way out: the show's network isn't here, or its interface isn't working |
| Thin and gray | No DMX goes out here |

The words are on the card too, so it reads without the colors. **Click a
row** to go to the setting that decides it, and point at it for more: which
universes, and why. What is at the other end of the cable (the nodes, WLEDs
and boards) is in [Connections](connections.md), not here.

**Allow DMX on …** is there while output is held on a network you are on. It
adds that network to the show's, after asking.

**Sending DMX** says where DMX may go out, in two halves:

- **Send DMX on** has a tick for each connection of this computer: its
  Ethernet, its Wi-Fi (a VPN isn't one). All are on at first. Turn the Wi-Fi off and no show
  opened here ever puts DMX on it. It is kept on this computer.
- **The show's networks** are the show's own list, in
  [Show Network](#show-network), and are saved with it.

DMX goes out on a connection that is ticked here **and** is on one of the
show's networks. **Send Anyway…** lets it out on any network until qlcconsole
quits, but never on a connection that is off
([Only transmit on the rig network](connections.md#only-transmit-on-the-rig-network)).

**Phones' Wi-Fi** is the name and password of the Wi-Fi that phones join.
With them, every phone sheet has a second QR code, one that joins the Wi-Fi.
Point the phone at that one first, then at the page's.

- **For the network** is the one the show open now sends phones to
  ([Web Pages](#web-pages) ▸ **Phones join**). Each network keeps its own
  Wi-Fi here.
- The password stays on this computer, never in the show file, and is never
  printed in words. Whoever has the sheet can join that Wi-Fi, so a warning
  shows when the lights are on it too.
- A Wi-Fi where each person signs in with their own account can't be joined
  by a code.

### Performance

What to change on this computer for steady DMX, and why each one matters: point at a line for the reason
([Settings ▸ Performance](system-tuning.md#settings--performance)). At the
Advanced level it also has the engine's frame rate. A box that only Advanced
opens has its name in teal, on any page: point at it for what it is for.

### Updates & Security

When to look for a new version, and a hold between two dates for the run of a
show ([Software updates](updates.md)). **Let scripts run programs on this
computer** is off, and is best left off
([Security](troubleshooting.md#security)).

## This Show

On its own page is the **Double-GO guard**: how long a second GO on the same
list is held ([Two GOs at once](show-control.md#two-gos-at-once)). It is
saved with the show, so GO feels the same on every computer. A show saved
before 0.7 has none, and uses the one this computer had until you change it.

### Crew & Phones

**Allow GO from the phone Run page** (off in every show until you tick it),
the crew's stations and their PIN. **Edit…** opens the **Hazards & Crew**
window at Crew, for stations, QR codes and sheets
([Crew calls](show-control.md#crew-calls)).

### Hazards

The hazards in this show and who watches each. **Edit…** opens the **Hazards &
Crew** window at Hazards, where that is changed
([Spotters](fixture-manager.md#spotters)). Changes there are taken together on
**OK**, because a change of who holds what disarms every hazard.

### Operate & PIN

- **Open this show in Operate**: opening the show goes straight to
  Operate, ready to run, as the **-p** command-line option does.
- **Set PIN…**: a PIN of 4 to 8 digits, for phones, Teaching mode and
  unlocking the patch. **Change PIN…** and **Remove PIN…** ask for the
  current PIN first. A PIN alone never holds you in Operate.
- **Going back to Design asks for the PIN**: off until you tick it, and
  only for a show with a PIN. Leaving Operate for Design or Rehearsal
  (the mode button, the footer switch, Control ▸ Design, ⌘F12) then asks
  for the PIN, and Live Edit is off. Use it to keep a running show safe
  from a curious click at the desk: a school concert, a lobby left
  running. Shows saved before this was off by default open with it off.
  The web page's Design / Operate toggle asks for the PIN, on this
  computer, whenever the show has one.

The PIN is kept in the show file as a salted hash, not as the digits. It
stops a click, not someone who edits the show file. Keep a copy of the show
without the PIN, in case it's forgotten.

### Output

- **Open the shutter when a light is given a level**
  ([Auto-open shutters](other-improvements.md#auto-open-shutters)).
- When **"On when not in use" fixtures come on**: when you switch to Operate,
  or when the show opens ([Output rules](fixture-manager.md#output-rules)).

### Show Network

The networks this show's DMX belongs on: which of a computer's connections may
send at all is that computer's, in [Network](#network). A show patched for another network
still opens and edits here; its output waits until this computer is on one of
them, or you add the one you are on
([Only transmit on the rig network](connections.md#only-transmit-on-the-rig-network)).

### Tabs & Features

Which tabs this show has, and which features it uses. One you turn off is put
away and keeps its settings ([Views](getting-started.md#views)). Every
feature starts on but **Blocking**, which starts on only in a show that uses
it.

### Teaching

[Teaching mode](teaching.md), what the instructor lets through, and the
student handout.

### Web Pages

The pages for phones and tablets: crew, spotters, Run, and the Virtual
Console. They are the show's, so every show has its own answer: opening
another show turns them on or off as that one was saved.

- **Start web pages with this show** turns them on, now and each time this
  show opens.
- **Every page opens on** says where the Virtual Console, Simple Desk and Run
  pages can be opened from: **This computer only**, **The show's network
  only**, **The show's network, else all** or **Every network**.
- **People log in**, the **Port**, and how it stands **Now**, with the address
  ([Web access](other-improvements.md#web-access)).
- **Phones join** is the one network the crew's, the spotters' and your own
  phones are on. Every QR code opens this computer's address there, so print
  the sheets again if you change it. The list has the networks this computer
  is on now. A network the crew has to itself gives phones the crew and
  spotter pages only ([Crew calls](show-control.md#crew-calls)). It is saved
  by its address, so another computer at the same place sends phones there
  too.

The first time a show turns its web pages on here, the footer says so and who
can reach them, with **Turn Off**. It says it once for each show on each
computer, and never for one you saved here with them on. **Turn Off** changes
the show, so save it to keep them off.

The Wi-Fi's name and password are not here: they stay on this computer, in
[Network](#network).
