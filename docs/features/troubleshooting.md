# Troubleshooting

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

Start with the **footer**: if it says **Not ready (N)**, click it — most
problems that stop a show (unpatched or clashing fixtures, universes going
nowhere, missing definitions, network outputs that can't send or nodes
that stopped answering, WLED devices not answering or not set up) are
listed there with a fix.

## Lights

### Why is this light on?

Right-click a fixture in the Lighting Studio plot, the Rig Overview or the
Fixture Manager, a layer row in the Show Tree, a fixture or group row in
the Workbench, or a channel on the Simple Desk ▸ **Why is this on?** — or
select a light anywhere and press **⌘I**. A small window names what sets
it now, from what the console sent on the last frame. Its **What wins over
what?** link opens [What wins](what-wins.md), the whole order on one page.

- the **top line wins**; the rest are listed top-down, the highest layer
  first, each with why it doesn't show (*lower*: on a dimmer the highest
  level wins; *under*: a later source sets it; *replaced*: an override
  above writes over it);
- a Show Tree cue and layer, and where the value came from (*tracked from
  cue 1.0.1 Verse*, *from included cue*, *back to the base cue*);
- an **override hit**, an **effect** and its depth while it fades in or
  out, **Park**, **Highlight**, **Flash**, **Quick Focus** and **Refine**,
  the **Simple Desk**, a **VC slider** or the widget that started a
  function, the programmer, a Design-mode **preview**;
- then what changes it on the way out: a **group master** and the
  **Grand Master** (or that Park or an output rule goes past them), a
  channel modifier, the input passthrough, and **Blind**, **Blackout** or
  Teaching's output hold.

**Nothing sets it, but it's not at 0** (a pan, a colour wheel): a
channel like that keeps the last value it was given. The window names
who left it there, if nothing has written it since: *Nothing sets it now:
cue 1.0.2 Chorus · layer Movers left it at 50 %, 3.0 s ago*. The
programmer, the Simple Desk and a move in black are named the same way.

**Why isn't it on?** When the light is dark — its dimmer near 0, its
shutter closed or its colour at black — the window lists why first,
under **Why it isn't on**, the reason that blocks first:

- the universe has no output, or the channel isn't ours (the venue's);
- **Blind**, **Blackout** or Teaching's output hold;
- the **Grand Master** or a **group master** at 0, the power limiter;
- what holds the dimmer at 0: **Park**, a cue whose layer was
  **released** (*Cue 1.0.2 Chorus runs, and layer StepTops was released
  leaving cue 1.0.1 Verse*), a **skipped cue** (*Cue 3 runs, and cue 2 is
  skipped tonight, so its look never played*), **Solo** (*Solo is on: only
  layer Front of cue 1 plays*), an **Operate edit** (*Cue 1 is being edited
  in Operate: the edit reaches the stage only on GO*), a source set to 0, or
  nothing at all;
- a **closed shutter** (and what closes it), a **colour at black**.

The headline gives the first of them (no output only when it's the only
one: the screens show the light without it).

**Plain sentences per group.** With **Plain words** on, the window tells
the same answer for each fixture group the light is in (two at most; a
light in no group is told on its own), in two or three sentences above the
chain:

> The Front Wash is at 70 % because cue 3 “Verse” set it, and nothing
> later changed it. The Grand Master is at full.
>
> The Backs are dark because cue 4 “Bridge” released them when the show
> left it.

The first sentence says the level and the one thing that sets it (a cue,
and the cue it tracked in from; an override hit; an effect and its depth;
Park; the Simple Desk; a slider) or, for a dark group, the first reason it
isn't on. The second names the group masters and the Grand Master when they
scale it (*The group master “Front” is at 50 % and the Grand Master is at
80 %, so it goes out at 40 %.*); a third says when Blind, Blackout or
Teaching's output hold keeps it from the rig. The lines below are the
detail and stay one click away. A group whose fixtures differ says so: *Most
of the Front Wash (4 of 6 fixtures) are at 70 % because …*, then *The other 2
differ: Par 5 is dark because …*. The sentences are read from each
fixture's intensity (or dimmer), worked out once a second while the window
is open; Plain words off, they are gone. Copy takes them with the answer.

**Act from a line** (Design mode): select a Park line ▸ **Unpark**, a
Simple Desk line ▸ **Release the desk channel**, a move in black ▸ **Let
go of the move in black**, a running function's line ▸ **Stop the
function**. In Operate the window only explains.

**Follow selection** (off; the window remembers it) moves the open window
to the light you select next in the plot, the Rig Overview, the Fixture
Manager or the Workbench, so you can click along a row and read each
answer.

Click a line to go to the cue and layer in the Show Tree, the function,
the Simple Desk, the Virtual Console or the group in the Fixture Manager.
**Copy** puts the answer on the clipboard as text. **Plain words** leaves
out HTP and LTP and adds the **plain sentences** below (next section); it's
on by default in a Teaching show. The channel box
picks another channel of the fixture. A **≈** line means the answer is an estimate: it was read
between frames, or a blend mode can only be approximated.

The window asks again four times a second while it's open; closed, it
costs the show nothing. Who let go of a channel is noted only when it
happens, never per frame.

**Nothing comes out of a universe, or only part of a rig lights.**
Connections → tick **By universe**: every universe with where it goes.
One reading "not patched" has no output — select it and pick where it goes
in the settings beside the list (or double-click its Output cell). An
Output in red with a ⚠ can't be reached now: hover it for why. Select a universe to see the channels it is actually
sending: if the values are there, the problem is downstream (node, cable,
the fixture's address); if not, it's the look or the patch.

**An output or node is reported in trouble** ("not reachable", "stopped
answering", "DMX output short", "not outputting DMX" — in the footer and in
red on the universe's row in Connections). "Not reachable": check the
console's own cable and network settings, and that the address is right.
"Stopped answering": the node is off, unplugged, or its switch port is down.
"Short" / "not outputting": the DMX run from that node port — cable,
connectors, terminator, a failed fixture. Each clears by itself once fixed
(sends after 30 s working, nodes after two answered polls, ports after 10 s
clean). See
[When an output is in trouble](connections.md#when-an-output-is-in-trouble).

**Universes say "not present — kept, will reconnect" after opening a
show**, and the footer *Off the show's network (…): 37 universes are waiting
for it*. The show was patched to a network this computer isn't on (a laptop
away from the show VLAN, typically). Nothing is wrong and nothing is lost:
the patches are kept and saved unchanged, and reconnect by themselves when
any interface on that network appears — no re-patching. If the computer
*is* on that network, check that the interface has an address on it. See
[Patches follow the network](connections.md#patches-follow-the-network).

**The footer says "Output held — not on the rig network".** This computer
isn't on any of the networks the show's output belongs on, so its Art-Net,
sACN, OSC and WLED output is held — kept, and nothing sent — rather than
put on whatever network it is on. The footer names the show's networks and
where this computer is connected. Join the show network and it resumes by
itself; if it *is* on the show network, click the footer and check the
show's rig networks in **Settings ▸ Show Network**. If the footer says **"Send
DMX is off for its connection"**, turn that connection back on in **Settings ▸
Network ▸ Send DMX on**. See
[Only transmit on the rig network](connections.md#only-transmit-on-the-rig-network).

**A new Art-Net node doesn't show up, or shows amber "set its IP".** It's
still on its factory address (2.x.x.x, 10.x.x.x, its maker's default) or
self-assigned (169.254.x.x), not on your network. Press **Rescan**; if it
appears, right-click it → **Set Node IP Address…**. If it doesn't, or the
dialog says it can't be sent to, give this computer a temporary address on
the node's network first. See
[Setting up a new Art-Net node](connections.md#setting-up-a-new-art-net-node).

**A look stays on the fixtures after its function is removed.** Fixed — a
function deleted while it runs now lets go of its channels. On an older
build, stop the function before deleting it.

**A light stays on through Blackout, or the Grand Master doesn't dim
it.** It has [output rules](fixture-manager.md#output-rules) — a house or
work light, a power relay (an Eos import sets them on its special
circuits). Its icon carries a small amber badge; right-click it →
**Output Rules…** to see or change them. A relay that comes on by itself
is **On when not in use**: when it does is **Settings ▸
Output**.

**A colour/effect on a group lights fixtures outside it.** A look on a
fixture group sets only that group's own heads (a group of the colour
heads of a bar with white heads leaves the white ones alone).

**An effect reads backwards or upside down** (Text, Step Test Pattern, a
pixel chase). The strips count from the other end: use the effect's
**mirror** (and **flip**) setting, or reorder the group's head layout.

**The output stutters.** The footer's **Load** (turn it on in Settings ▸
Appearance) shows how much of each 20 ms tick the show uses. Heavy pixel effects on many universes, or a
debug build, can fill it — run a release build, and see
[Keeping it quick](getting-started.md#keeping-it-quick).

**A fixture draws more than its circuit allows.** Give it a maximum draw:
Fixture Properties → **Max draw** → **Measure…**, then **Copy to Same
Fixtures…**. See
[A fixture's maximum draw](other-improvements.md#a-fixtures-maximum-draw).

## The Lighting Studio and the Rig Overview

**A fixture floats above a deck, or sinks into it, in Front view.**
Either it isn't on the deck (it's free-standing at some height — Fixture
Properties says "Mounted on: free / on the floor" and shows its Z), or its
**Face** is stale. Select it (or the whole row) → right-click → **Mount on
→ Deck → The deck under each**: it stands on the deck's top, upright.

**Dropping a fixture hung it on the wrong thing.** A plain drag only moves
a fixture now; hanging it takes **Shift** as you drop, and a fixture at
one height isn't offered a truss at another. To undo a wrong mount:
right-click → **Unmount from "…"**, or ⌘Z.

**A low fixture looks like it's on top of a truss in the Top view.** It's
drawn on top so you can click it; one with a structure well above it is
drawn **faded and dashed**. Check its height in Front or Side.

**Lanterns on hangers draw as dark squares.** A hanger fixture kept the
face of what it hung on before; it is straightened when the show loads
(and when it's hung) on this build. Re-open the show.

**Something is missing from the Rig Overview.** Its layer is hidden — check
the overview's **Plot Layers** menu (or the Lighting Studio's Plot layers panel; it is
the same switch).

**The Rig Overview is slow.** Make sure its **GPU** box is ticked, then
**Quality: Fast**, hide layers you don't need, and use a release build.

**Light shows through a closed curtain.** Lights just behind a closed
drape used to glow through it (their haze glow and the pools of light on
the back of the cloth); this build hides them. If a light still shows,
check the drape is closed where the light is — an open or flown part
hides nothing — and that it isn't a scrim, which is see-through.

**The Rig Overview draws wrongly** — garbled beams, missing structures,
black patches. Untick its **GPU** box: it draws on the processor instead,
and a graphics driver can't get it wrong. See [Keeping it quick](getting-started.md#keeping-it-quick).

**I can't click a truss for the fixtures on it.** Show → untick
**Fixtures on the Rig** to hide mounted fixtures while placing structures;
a crowded structure shows a blue count in place of its fixtures. Zoom in
(Shift and the wheel, or pinch) and each one with room to click is drawn;
double-click the count to name the ones still hidden.

## Focusing

**The controller does nothing in Quick focus or Venue focus.** Look at
the top of the panel. With **Use: Keyboard** chosen the pad is ignored on
purpose: click **Use the Controller**. If the panel names another pad,
that pad pressed Start first and has the tools: leave and start again
from the pad you want. If the title says **HOLDING**, every light is
held: click both sticks (or press H). **Controller paused:** says why
(see [Working in the background](lighting-studio.md#working-in-the-background)).
A pad that isn't connected at all puts the tool on the keyboard, and it
says so.

**The laptop says nothing.** Check **Feedback** isn't **Lights only**
(warnings are spoken whatever it says). On a Mac, check **Voice to:** in
the Venue Focus dialog: a chosen output that's gone (a pad asleep, a
headset interface unplugged) shows *(not connected)*, and the voice
falls back to the computer's own output and says so on its first line.
On Linux the voice needs `spd-say`.

**The light being focused doesn't change on the rig.** The voice and
the panel say why: Blackout is on, the Grand Master is at zero, or the
light's universe has no output. Fix that and step to the light again.
See [Telling the operator](focus-calls.md#telling-the-operator-where-they-are).

## Files and fixtures

**A fixture definition won't load.** The footer lists it; **Repair in
Fixture Editor…** opens it at the line that breaks, with fixes it has
tried. Definitions you made live in the **Fixtures** folder of your user
folder: `~/Library/Application Support/qlcconsole` on a Mac,
`%USERPROFILE%\qlcconsole` on Windows, `~/.qlcconsole` on Linux (your own
effect scripts, RGB scripts and LED maps are in **EffectScripts**,
**RGBScripts** and **HeadLayouts** beside it).

**A show opened from the terminal came up empty.** Pass it with **-o**
(`qlcconsole -o show.qlcc`); a bare file name isn't opened, and saving then
can overwrite it.

**The app stopped without saving.** A show never saved is offered back
at the next launch. A saved show is offered when you open it: its
recovery copy, *Show*.qlcc.*computer*.autosave, is beside it, so
the app asks **Recover the unsaved changes from** *time*?. **Recover** opens the
unsaved work as the show; check it and **Save**. **Open the Saved Show**
keeps the copy as *Show*.qlcc.autosave-*date-time*: to look at it later,
**File ▸ Open**, choose **All Files**, open it, then **File ▸ Save As…**
over the show's own name.

**"…without what was saved in the show at** *time*?**"** The show was saved
after this unsaved work began, usually on another computer, so neither has
everything. **Open the Saved Show** is the safe answer: it keeps the
unsaved work beside the show, to look at as above. **"Recover the changes** *name*
**has not saved"** is another computer's unsaved work: if qlcconsole is
still open there, save it there instead.

**The laptop crashed mid-show.** Start qlcconsole again and open the
same show (**Open the last show** in Settings opens it for you; if it asks
**Recover the unsaved changes from** *time*?, **Recover**). Nothing plays
while it starts. A line at the top says where the show was: **Go to
Operate** goes to the **Run** tab, which asks *The show was at cue 2.3.1
(Main) when it stopped. Load it?* **Load as Standby** puts that
cue on standby without changing the stage; the next **GO** plays it. See
[After a crash](show-control.md#after-a-crash). No offer? The show was
closed normally, never saved, or ran in Design: LOAD the cue yourself
(click it in the Run tab), then GO.

**An RGB matrix runs nothing, and the footer says its effect isn't
installed.** The show uses a matrix script this computer doesn't have. It
won't run here, but saving keeps it as it was, so it plays again on a
computer that has the script. Put the script in **RGBScripts** in your
user folder, or open the show from a .qlcc that carries it.

**The footer says an effect "ran for 2 seconds without coming to an end"
or that its script "ends in an error every time".** The script has a fault, and
the effect plays nothing. The rest of the show goes on. Put another effect
on the look, or, for a script of your own, correct it and save it: it is
tried again the next time the look plays.

**"… (line N of the show file) can't be read and is left out."** One
function or group in the file is damaged, or is of a kind this release
doesn't know. The rest of the show is open. Saving takes that one out of the
file, so keep a copy first if you may need it (**File ▸ Save As**, or
**Earlier Saves**).

**"This show file is damaged or incomplete (line N)."** The file ends
early or breaks at that line: a copy cut short, a disk that filled up
while saving, a hand edit. Everything before that line is open; what came
after it is missing, and the footer keeps the message until you close the
show. The file itself is left as it is: **Save** asks for a new name
(it offers *show (recovered)*), so a plain Save can't replace the whole
show with the part that was read. Look at **File ▸ Earlier Saves** first:
the saves before it are there. If the message says who spots the hazards
is missing too, none of them fires until you set that again in **Settings ▸
Hazards**. (Then a backup, the `.autosave` beside it, a
copy on another computer.) To replace the original anyway, pick its name in
the Save dialog.

**I saved something I shouldn't have.** **File ▸ Earlier Saves** has the last
10 saves before this one, and the last save of each day before those, with
when each was made and how many cues it has.
Choose one: it opens as the show, and nothing is replaced until you **Save**.
See [Show files](getting-started.md#show-files).

**A fixture is unpatched, and the footer says it names a universe this
show can't have.** Its universe in the file is past the limit (1024
universes), negative or not a number, so it opens unpatched rather than
adding universes up to it. Patch it again in the Fixture Manager.

**A fixture is unpatched, and the footer says it has more channels than
a universe holds.** Its mode in the file takes more than 512 channels, so
no address fits it in one universe; it opens unpatched rather than
writing past the end of the universe. Pick a smaller mode, or check the
definition: a mode that size is usually a damaged or mistyped file.

**A show from another computer is missing fixtures.** Save it there as a
**.qlcc**: it then carries every definition and script of its own (or use
**File ▸ Collect for Transfer…** for a folder with them beside it). A .qxw
doesn't; its definitions come from this computer's library or show cache,
and the footer offers to find a missing one. See
[Opening a show on another computer](fixture-manager.md#opening-a-show-on-another-computer).

**The footer says items in this show differ from this computer's.** The
show is using its own copy, so nothing has changed under the rig.
**Review…** says which looks newer and whether this computer's copy would
work in its place; pick **Use This Computer's**, **Keep the Show's** or
**Install the Show's** for each.

**A fixture looks wrong or shows nothing after its definition was
updated** (a laser with no stars, a bar with the wrong heads). The show
still uses the copy of the definition it carries, not the one you just
fixed on this computer: a show never switches by itself. The plot's
tooltip on that fixture says *Definition: the show's copy — this computer
has a newer one* (or *a different one*), and the line at the top said so
when the show opened.
Footer ▸ **Review…** ▸ select it ▸ **Use This Computer's**, then save: the
show then carries the new copy.

## Finding things

**A tab is missing.** The show's workspace view hides it: **View ▸
Workspace** picks **Classic QLC+**, **qlcconsole** or **Everything**, and
the view is saved with the show (an old QLC+ show opens in Classic QLC+,
without the Show Tree or the Lighting Studio; Build is in Everything only). Choosing a hidden
tab from **Window** shows it anyway, switching to Everything with a line
to go back. See [Views](getting-started.md#views).

**⌘Z did nothing.** Undo works in the **Show Tree**, **Build** (Everything view),
**Fixtures** and the **Lighting Studio** so far (Fixtures and the Studio
share the rig's history: patching, properties, renames, plot symbols,
output rules); adding or deleting fixtures and editing groups aren't undone
yet; on other tabs **Edit ▸ Undo** reads *Nothing
to undo on this tab* and is greyed. The menu always undoes the tab in
front, never another tab's step. On **Connections** it is that tab's own
⌘Z, **Undo Patch Change** (one step, asked first, no redo).

**Where did the Functions tab go?** The qlcconsole view has none; the
Classic QLC+ and Everything views show it. **Window ▸ Functions** opens it,
switching to Everything with a line above the tabs to go back. New
functions of every type, the Function Wizard and the startup function are
also on Build's **+ Scene ▾** and the outline's right-click
([Coming from the Functions window](build.md#coming-from-the-functions-window)).

**A Show Tree cue changed its number.** A cue's number is its place in
the list: dragging a cue renumbers it for where it lands, and typing a new
number moves it. Adding a cue never renumbers the others. ⌘Z puts it
back; see [Reordering and numbering](show-tree.md#reordering-and-numbering).

**Esc didn't stop anything.** Plain Esc backs out of an editor (a palette,
a group's layout, the effect bench, the Workbench docked in the Show
Tree) to what was showing before. **Stop All** is **⌘⇧Esc (Ctrl+Shift+Backspace on Windows and Linux)**
([Keyboard and mouse](shortcuts.md)).

**A shortcut does nothing.** Check [Keyboard and mouse](shortcuts.md):
some keys only work in one view (the Virtual Console's add-widget keys
only in its Design mode, ⌘1 … ⌘9 for a new function only in Build ▸
Scenes).

**Help** — F1 opens the help for whatever you're looking at.

## The window

**The window grew but its contents didn't** (the old picture in the
top-left corner, blank beyond it), most often after a tab was moved into its
own window. The app watches for it: when the window and its contents
disagree on their size, it puts the contents back to the window's size and
redraws all of it, and notes the time. It also checks that the main
window's own layout followed the resize. The tabs and the status bar can
stay at their old size when a drag of a window's panel or toolbar never
finished; moving the Rig Overview by its title bar did this before RC8.
When that happens, the app ends the drag, puts the layout back, lays it
out to the window's size and notes it. If you still see it, first try
switching tabs and back, and minimising and restoring the window; then use
**Help ▸ Troubleshooting ▸ Copy Layout Report** while it is wrong, and paste
the report into your bug report. It lists, as text: the Qt version and
platform; each screen and its pixel ratio; for the main window and every
tab moved into its own window, the window's size as the system sees it
against the size of what is drawn in it, the central area, the tabs, the
page in front, its splitters and plot views; whether the main window's
layout follows the window (and the size it was last laid out at); and
each self-heal this session. Say also how you made the window bigger: dragging a corner,
double-clicking the title bar, full screen, Window ▸ Fill, or moving it to
another display.

**A Show Tree pane is missing.** The page (the editor column to the right
of the tree) came back at no width when its split had been saved while the
Workbench was docked there. That saved split is no longer used: the
default split comes back, and a split you change while the Workbench is
docked isn't kept (closing the Workbench puts it back as it was).

## Reporting a bug

**Help ▸ Troubleshooting ▸ Report a Bug…** opens a short form: a title,
**What happened?**, **What did you expect?** and, if you can, the steps
that make it happen. Below them, **Details that will be included** shows
exactly what goes with it, each part with its own box: the app's version
and build (and the QLC+ version it is based on), the operating system and
processor, the Qt version, the current view, the show's size as counts
only (fixtures, groups, universes, functions), and the names of the I/O
plugins in use. Two parts start unticked: the layout report (the same text
as **Copy Layout Report**, for a window that misbehaves) and the last lines
of the log (only there when qlcconsole was started with `--log`; read them
before you tick it). You can edit the details before sending.

Never included: the show's name or path, fixture and group names, your
user name or home folder (written as `~`), IP addresses and passwords.
Those are taken out of the details even if you type them there.

**Open in GitHub** opens the project's bug form in your browser with all of
it filled in; you check it and press **Submit** there. qlcconsole itself
sends nothing. Filing needs a GitHub account. A report too long for a link
opens cut short, with the whole of it on your clipboard: paste it into the
issue. Without an account, or offline, **Copy Report** puts the whole
report on the clipboard to send another way.

## Security

**The web page doesn't open on a tablet.** Web pages are the show's setting,
so with another show open they may be off: look in **Settings ▸ Web Pages** at
**Start web pages with this show**, at **Every page opens on** (this computer
only, until you change it) and at **Now**. Started with **-w**, web access
listens on this computer only unless **--web-bind** says otherwise (for
example `-wa --web-bind 0.0.0.0`), and the tablet can change the show only
with **-wa** and an account. See
[Web access](other-improvements.md#web-access).

**The web page says 401 Unauthorized.** It was started with **-wa**: log
in with an account. With no account yet, open the page on this computer
and create the first admin under **Configuration ▸ Users**.

**The web page says 403 Forbidden.** The browser isn't on this computer
and the app was started with **-w** alone (look, don't touch), or the
request came from a page on another site.

**The footer says a script did not run a program.** A Script's
`systemcommand` line is skipped unless **Settings ▸ Updates & Security ▸ Let
scripts run programs on this computer** is on, and always for a show loaded over web
access. Turn it on only for shows you trust. A Script inside what Build or
the Show Tree previews never runs: preview plays looks, not scripts; run
it from the Virtual Console or a cue.

**An OSC controller stopped reaching the console.** OSC input now listens
on the interface its universe is patched to, not on every network: patch
the OSC input to the interface the controller sends to (127.0.0.1 for an
app on this computer).

**A name in a CSV opens with an apostrophe.** The patch list, focus report
and network report put an apostrophe before a cell that starts with `=`,
`+`, `-` or `@` (and isn't a number), so a spreadsheet shows it as text
instead of running it as a formula. XLSX files keep such names as text.
