# Shows (the timeline)

> Shortcuts are written the Mac way. On Windows and Linux ⌘ is **Ctrl** and ⌥ is **Alt** (⌘S is Ctrl+S); ⇧ is Shift.

A **Show** plays lights against time, the way an audio or video editor
lays clips on tracks: a song's cues at the moment they happen, run from
the top, from where you left off, or locked to the band's timecode. Open
it from the **Shows** tab (in the Classic QLC+ and Everything views;
**Window ▸ Shows** switches there from the qlcconsole view); the Build tab (Everything view)
can show the same timeline for the scene you're building.

## The words

| Word | What it is |
|---|---|
| **Show** | One timeline. A workspace can hold several (a show per song, say); the list at the top switches between them. ⌘H makes a new one. |
| **Track** | A row of the timeline. A track holds the items for one part of the rig — usually one scene's fixtures — and has its own name, colour, submaster and flags (below). |
| **Item** | Anything placed on a track at a time: a Sequence, a Chaser, an EFX, an RGB Matrix, an Audio or Video file. Its left edge is when it starts; its length is how long it plays. |
| **Sequence** | Steps of **one** scene's values, in order — the usual timeline item. A new step starts as a copy of the one before, so you change only what differs. It always plays forward, start to end. |
| **Chaser** | Steps that are each **any** function, in any order (forward, backward, ping-pong, random). Put one on the timeline when the steps aren't all one scene. |
| **Cue** | One step of a sequence on the timeline: when it starts, its fade in, its hold, its fade out ("fade in 2 s · hold 4 s · fade out 1 s · starts 1:12.5"). Select several to move or **Scale cue timing** together. |
| **Cursor / playhead** | The vertical line: where playback starts and where it is. The time field shows it. Click the time ruler or an empty part of a track to move it; drag across empty track space to select items. |
| **Show end** | The handle at the end of the timeline: the show's length. Drag it, or right-click it — **Fit end to content**, **End at Current Playhead**, **End at SMPTE…**, **Set Length…**. When the show reaches its end it stops there and **parks** — the last look stays up, as a base under whatever you play next — instead of running on into nothing. |
| **Time markers** | The ruler's units: time, or BPM in 4/4, 3/4 or 2/2 (with the tempo beside it). Inside a song with its own tempo the ruler counts the song's bars (see [A song's own tempo](#a-songs-own-tempo)). The transport bar's **Snap** menu (⌘G on and off) puts items on the marks. |

### A track's flags

Right-click a track's header:

- **Hold at End (stays up between cues)** — a gap between items keeps
  the last look on, rather than going dark. The held look is a base under
  everything else: anything that plays on top of it mixes with it as two
  cues would (the higher level of a dimmer shows; a position or colour
  goes to what plays), and the track's next item, or any cue that drives
  those fixtures, takes them over.
- **Solo-safe (mute-exempt)** — soloing another track doesn't mute this
  one (house light, a haze track).
- **Disable (plays nothing)** — the track plays nothing at all, whatever
  Mute, Solo or Solo-safe say, until you untick it; its name is struck
  through. Enabled again while the show plays, its items come in where
  the show is.

**Mute on a video track cuts its sound only.** The picture keeps playing
in step with the playhead, where the track's mode sends it (the Viewer,
or the audience screen in Operate), so a video kept for cue timing or
training stays useful muted. Soloing another track does the same to it.
To stop a video, **Disable** its track.
- **Priority / Role** — **Normal** (a dimmer takes the highest level of
  what plays; any other channel, the last item to write it),
  **Override** (this track wins every channel its scenes play, dimmers
  too: a lower level on it pulls a light below a Normal track or a cue at
  full; when its item ends, the levels underneath come back), or
  **Background** (yields to every other track). Parked fixtures, Focus
  mode, a flash and a highlight still beat an Override track, and the
  Grand Master and Blackout still apply to it.
- **Intensity submaster** — the track's fader scales everything on it.
  It's saved with the show, and the level you set last, before Start or
  while the show plays, is the one that plays.
- **Track Colour…**, **Rename**, **Delete Track**.

### Track modes: Build, Train, Operate

A track with a video or audio clip has a mode button on its header, under
**L** beside the fader: it reads **Build ▾**, **Train ▾** or **Operate ▾**
(click it, or right-click the header ▸ **Play Mode**; hover it for what
each does). It says where the track's video goes, whatever the app's
Design / Operate:

- **Build** -- while you build, video plays in the [Viewer](#the-viewer)
  above the tracks, like iMovie: adding a clip, dragging the playhead and
  **Play** never open the audience screen, never go full screen and never
  take the keyboard. Use it to map the song and the choreography to the
  show. A new track starts in Build.
- **Train** -- the track is being practised. Its video stays in the
  Viewer like Build, and [Rehearse](#rehearse) calls the cue lists on
  Train tracks.
- **Operate** -- the video goes to its audience screen, as set on the clip
  (right-click the clip ▸ **Screen ▸**: **Screen N**, **Fullscreen**). The audience window
  never takes the keyboard from the main window, so GO keys keep working.
  If that screen isn't connected (the projector unplugged, or the show open
  at home), the clip plays in a small window in the corner of the main
  screen instead, never full screen over the console. Plugged back in, the
  picture goes to it while the clip plays. **Before the House Opens** lists
  clips whose screen is missing.

Audio plays as it always has in every mode. A show saved before the modes
existed opens with its tracks in Operate, so it plays as it did. The mode
is saved with the show.

Before the show: going to **Operate** (or opening **Before the House
Opens**) with a video track still in Build or Train says so once above the
tabs, naming it (*Picture is in Build: its video won't reach the audience
screen. To send it there, set it to Operate on its track header*), and
Show Review lists it (**FILE-08**).

## Doing things

- **Add a track or a function** — ⌘N: a new empty track, or a scene /
  sequence / chaser / EFX / RGB matrix / audio dropped at the cursor
  (dragging one from the **Functions — drag onto a track** list works too).
  The list's **Show Tree** group, at the top, holds your productions and
  their cue lists: drag a cue list onto a track to lay its cues out there
  (see [Cue lists on a track](#cue-lists-on-a-track)).
- **Drop audio or video from Finder** — drag files onto a track and
  they land there, at the time under the cursor (snapped like the grid),
  one after another in name order, each named after its file. A ghost
  shows where they will land (as long as the audio, once it is known).
  Drop below the last track to make a new track for them. A file that
  can't be used says so under the timeline ("Can't use notes.txt: ...").
  The whole drop is one ⌘Z. The files are referenced where they are, as
  with the toolbar's audio and video buttons. **No show yet?** Drop a song
  on the empty timeline: the New Show window opens with the song's name
  filled in; **OK** makes the show, a track and the clip, **Cancel** makes
  nothing.
- **Right-click the track column** — empty space: Add Track, Add Audio,
  Add Video, Add a function, New sequence (the Edit menu's add entries). A track: those, plus Duplicate, Mute, Solo,
  Lock, Rename (in place), Colour, its flags, Move Up / Down, Delete. A
  clip: Align to Cursor, Lock Clip, Move to Track, Snap to Grid, Show in
  Functions, Duplicate, Rename, Delete, plus the Edit menu's Copy, Paste,
  Change Colour…, Start Time and Duration… and Undo. A sequence's clip has the same, with **Scale Cue
  Timing…** on top and **Delete Cue in Clip** near the end for the cues
  picked in it. With several clips picked it acts on all of them and says how
  many (**Duplicate 2 Clips**, spaced as they are); what takes one clip is
  greyed. F2 renames, Esc clears the selection
  while the timeline has the focus; ⌘D duplicates (below). A song's or a video's clip has its own
  entries on top (**Waveform ▸**, **Song Tempo…**, **Screen ▸**) and **Delete
  Clip** last: it takes the clip off the timeline (the song's file and
  function stay; ⌘Z puts it back). **⌫** (or Delete) does the same to the
  selected clips.
- **Right-click the Functions list** (left of the timeline) — a function:
  **Add to Timeline at Playhead** (on the track you picked last; its name
  is in the entry), **Add on a New Track**, **Open in Editor**. A category
  (Scene, Chaser…): **New Scene**, **New Chaser**… of that kind; empty
  space: all of them, then the Edit menu's add entries (New sequence, audio, video, Add a track). A new one is selected in the list, ready to drag or
  add.
- **New sequence on a track** — ⌘E; **Add a track** — ⌘N; **audio** and **video** — **Edit ▸ New audio** / **New video** (no keys: ⌘A is Select All and ⌘D Duplicate, as in every list). The keys work anywhere on the Shows page (⌘N adds what each tab is for; New show is ⇧⌘N). A text field keeps ⌘A for Select All.
- **Duplicate** — ⌘D (**Edit ▸ Duplicate**), anywhere on the Shows page: the selected clip again right after itself on its track (if there is room), else the selected track again, with its clips, as a new track. Greyed, and ⌘D does nothing, with neither selected. One ⌘Z takes it back.
- **Select every clip** — ⌘A (**Edit ▸ Select All**), anywhere on the Timeline page, the Functions list beside it included: every clip on every track, ready to delete or move. A text field (a name being typed) keeps ⌘A for its own text.
- **Several clips selected** (⌘A, Shift-click or a drag around them) — **⌫** (or Edit ▸ Delete) takes them all off the timeline after one question with the count ("Delete 3 clips from the timeline?"; one clip goes without asking); the tracks and the functions stay, and one ⌘Z brings them all back. **Copy** takes one clip: with several selected ⌘C copies nothing and the bar above the timeline says so; select one clip to copy it, then Paste.
- **Several songs on a track** — songs sit one after another on a lane, never over each other. A new, existing or pasted audio goes at the playhead, or right after the clip in the way (the footer says so); touching clips are fine. To fit a song into the space left by a longer one, drag the longer one's right edge in: the trimmed-off part is free again.
- **Edit an item** — double-click it (a scene clip opens its scene).
- **Time an item exactly** — ⌘T: its start and length. A sequence or
  chaser stretches its steps to fit; an EFX or RGB matrix can stretch or
  loop.
- **Lock an item** — ⌘K, so it can't be dragged by accident; **colour** —
  ⌘L; **copy / paste** — ⌘C / ⌘V (it checks the paste won't overlap or
  land on an incompatible track); **delete** — Delete (from the show only;
  Build ▸ Scenes deletes the function itself).
- **Play / stop** — the play chip, or Space: see the transport bar below.
- **Undo** — ⌘Z. It brings back a deleted timeline (**Delete show…**) too.
- **In Operate the timeline is locked** — the show is running for real, so
  clips, markers and tracks take no edits: the pointer over a clip or a
  marker is the no-entry sign, and a drag, a drop, a marker's double-click,
  the marker lane's right-click or Delete leaves everything where it was
  and the footer says *Operate: the show is locked. Switch to Design (the
  mode button, or ⌘F12) to edit.* Playing, seeking and ⌥← / ⌥→ to the
  markers still work.

## Following, scrolling and zooming

While a show plays the playhead runs from the left to the middle of the
timeline, then stays there while the timeline scrolls under it. Scroll by
hand (wheel, trackpad or the scroll bar) and the view stays where you put
it; press Play, or click the ruler to locate, and it follows again.

Zoom with ⌘← / ⌘→ (Ctrl+Left / Ctrl+Right on Windows and Linux), about
the playhead; ⌥-scroll (Alt-scroll) or a trackpad pinch zooms about the
pointer. It is the same zoom as the slider by the track names, so the
ruler, grid, snap and clips stay in step.

## The viewer

A show with a video clip on its timeline has a **Viewer** above the tracks,
like the viewer in iMovie or Final Cut: it shows the frame under the
playhead whether the show is playing, stopped or you are dragging the
playhead, so you can line cues up with the picture without playing it.

- **It opens by itself** the first time you put a video on a timeline, and
  a show that already has one opens with it. Drag the bar between it and
  the tracks to make it taller or shorter.
- **It folds away on a timeline with no video**, so the tracks have the
  room, and is back as soon as there is one. **View ▸ Video** has it there
  anyway.
- **Hide it** with the **×** on its bar, or untick **View ▸ Video** on the
  Timeline's toolbar; tick it to bring it back. A video clip's right-click ▸
  **Show in Viewer** brings it back on that clip (the playhead moves to the
  clip's start if it isn't on it already).
- **Nothing under the playhead:** the viewer says *No video under the
  playhead*. **Several videos at once:** it shows the top track's, and its
  bar says which (*rgb.mp4, on Picture, the top track's of 2 videos here*).
  Show in Viewer on a lower clip shows that one while the playhead is on it.
- **In a window of its own**, say on a second screen: the **⧉** on its bar,
  or click the viewer and choose **Window ▸ Move Viewer to Its Own Window**.
  Put it back with **↵** on its bar, **Window ▸ Put Back in Main Window ▸
  Viewer**, or by closing its window. The window comes back on the same
  screen, in the same place and size.
- **Saved with the show:** whether it is on show, its height, and its own
  window and where that is.

### The rig beside the viewer

To see the picture and what the lights do at the same moment, choose
**View ▸ Rig** on the Timeline's toolbar (or press **Rig** on the viewer's
bar). The rig's live picture (the same one the
**Rig Overview** draws) appears to the right of the video, above the tracks,
and follows the show as it plays or as you drag the playhead.

- **Make one wider:** drag the bar between them. Drag the bar under them to
  make both taller.
- **Look from another side:** **View** under the rig picks **45°**, **Top**
  or **Front**; **Fit** puts the whole rig back in the picture, and
  **Rig Overview ⇱** opens the full window with all its views.
- **A show with no video:** **View ▸ Rig** works there too, as does a
  track's right-click ▸ **Show Rig Above the Tracks**. The rig has the
  strip to itself.
- **Hide it** with the **×** under it, or untick **View ▸ Rig**. Moving the
  viewer to its own window leaves the rig in the Timeline.
- **Saved with the show:** whether it is on show, and its width.

It draws only while you can see it, so a hidden rig costs nothing.

### The View menu

**View** on the Timeline's toolbar (beside **Edit**) turns each part of the
page on or off, ticked as it is now: **Video** (the viewer), **Rig**, and
**Functions List** (the list to drag from, left of the tracks, for more
room for the tracks; kept on this computer).

On a track in **Build** or **Train** the viewer is where the video plays:
while the show plays, the clip plays in the viewer (with its sound) and no
other window opens. A clip's **Test** in its editor plays in the viewer
too, wherever the playhead is.

A video clip on the track shows thumbnails along its length, like a video
editor's timeline. They are made in the background, a few per clip, and
kept while the app runs; the timeline draws only the ones in sight.

On a track in **Operate** the viewer is a preview only. The audience's
picture is made exactly as before: while the show plays, the clip opens on
the screen chosen in its settings, full screen if it is set that way, and
closes on Stop. It never takes the keyboard. While the
clip plays, the viewer shows a copy of those same frames (a few a second),
so the file is not decoded twice, and the copying is done off the thread
that draws the audience's picture; DMX timing is not touched. Stopped or
scrubbing, the viewer decodes the frame it needs itself, muted. Hidden, it
does nothing.

## The transport bar

The transport sits on the toolbar's top row, in one panel with the clock,
as a DAW's control bar, for rehearsing a song. Its choices (the count-in,
Snap, the time division) are menu buttons that read what is set, such as
**Snap: Beat ▾**: click one for its list, the current choice ticked. They
look and work as the Rig Overview's footer does. The show on the timeline is
the same: the button beside **Show** reads its name, and its menu lists the
shows. It is always there, in every
timecode mode and at every window size: on a narrow window the row's
buttons show their icons only and the words around them get shorter
before anything else gives way. Past that, the lower-use controls fold
into a **⋯** button at the end of the transport, one step at a time, the
least used first: the **Time division** and tempo, then the **Count-in**,
then **Click** and **Snap**, then the cycle's **A** and **B**, then
**Cycle**, then **To Start**. They are the same controls, in the menu the ⋯
opens. **Play / Stop** and the clock are the last to go and never do: they
are on the bar at every width the window allows. **Cycle** and **To Start**
stay on the bar from 1280 pixels wide up. The transport is never put on a
row of its own.

**Following timecode** (the toolbar says **● FOLLOWING MTC**) the timecode
drives the show, so the transport is greyed out, each control's tip saying
why. Space, Return and C do nothing to the show then, and the footer says
"Following MTC: the timecode drives the show. Turn off Follow MTC to play
from here." Click **● FOLLOWING MTC** to turn it off. Beside it,
**Timeline 0 = 01:00:00** (for example) says which incoming timecode lines
up with the start of the timeline; click it to change that. Only on the
narrowest window does it shorten to **TC 0…**.

| Control | What it does |
|---|---|
| **Position** | Where the playhead is: **bar.beat** when the Time division is a BPM one (4/4, 3/4, 2/4), the time otherwise (the time is also in its tip). Inside a song with its own tempo it counts the song's bars from its first downbeat (the beats before it read **0.3**, **0.4**). It counts a count-in as **-2.1**, **-2.2** ... and flashes on each click. |
| **To Start** (⏮) | The playhead to the start, on a stopped (or paused) show. While the show plays it is greyed and **Return** does nothing: stop first, as in Logic. **Return** while the timeline has the focus. |
| **Play / Stop** | The play chip says what a press does: **Play** while the show is stopped, **Stop** while it plays (or counts in). Stop stops the songs with the playhead; Play runs on from the playhead. A playing show keeps playing when you go to another tab (in Design and Operate alike), and the timeline is where it plays when you come back. **Space** anywhere in the tab but a text field. **Stop** in its ▾ menu (⌘Space) is the same stop; on a stopped show it does nothing more (**To Start** goes back to 0). **Rehearse…** in the same menu plays the show as a calling practice ([Rehearse](#rehearse)). A board's play/pause pauses the songs with the playhead. |
| **Cycle** (⧓) | Plays from **A** to **B** over and over, songs and cues together, the band on the ruler showing where. The button shows the mode: its hourglass is in the accent colour while Cycle is on, dim while off. **C** while the timeline has the focus. Turned on with no range set, it takes the section the playhead is in (else four bars from it). On a control surface: give any key the job **Cycle (Timeline)** (**Control ▸ Control Surfaces…**), lit while it is on; the iCON P1-M's **LOOP** key is Cycle in its Timeline mode. |
| **A** / **B** | The cycle's start / end at the playhead. Or **drag along the cycle strip**, the thin band at the top of the ruler (or Shift-drag anywhere on it): that sets both, on the Snap division (Shift frees it), and turns Cycle on. Drag an edge of the band to move just that end. |
| **Count-in** | A menu button reading what is set (**Count-in: Off**, **Count-in: 1 bar**): Off, 1, 2 or 4 bars of clicks at the tempo before Play rolls; the first click of each bar is higher. With the playhead in a song that has its own tempo, at the song's tempo. The music comes in under the clicks, as a pre-roll: the song under the playhead plays from the length of the count before the start, so you hear it arrive, and the cues and lights start on the beat the count ends on. Near the start of the song, where there is less than a count of it before the start, what exists plays and silence fills the front. While it counts the song's sound output is open and read ahead, so it carries on at the start with no pause; each click keeps its own time, so a late one never delays the start. With the playhead between beats, the count-in first moves it to the next beat (a song's own beats inside it, in 3/4 or any meter) and Play rolls from there; a playhead on a beat starts on that beat. A Stop (the chip or Space) during the count-in cancels it and the music with it. |
| **Click** (metronome) | A click on every beat while the show plays, higher on the first of the bar; inside a song with its own tempo, on the song's beats and bars (a song in 3 accents every third). Off until you turn it on; its icon is in the accent colour while on. A board's **CLICK** key (X-Touch) sounds it too, as well as lighting its lamp. It plays a short tone through the computer's default sound output: **Settings ▸ This Computer ▸ Timeline Click** turns the sound off (the display still flashes) and sets its volume. It is a click, not an audio engine: no device choice or routing. |
| **Snap** | A menu button reading what is set (**Snap: Beat**). What a dragged or dropped item, a cue edge or the show end lands on: **Bar**, **Beat**, **1/2** or **1/4** of a beat, or **Off**. At the tempo where it lands: a song's own beats inside the song, the show's outside it. A section's edge or the playhead close by wins. **⌘G** turns it on and off. Hold **Shift** while you drag (or drop) to place an item exactly where you let go. |
| **Time division**, **BPM** | A menu button (**Time division: BPM 4/4**; on a narrow window only its value) and the tempo field: the ruler in time or in bars, and the show's tempo. The count-in and the click use the BPM (also at Time) outside any song with its own tempo. |

The cycle is not saved with the show. The timeline has no record: it
doesn't capture playback into items, so there is no record button.

## The song and its sections

A Shows timeline with an **audio** clip draws the song's waveform on the clip
and, small, in the **markers** lane above the tracks, so a section can be
placed on the song itself. It is built from the same decoders that play the
file (no separate player), once, in the background; the timeline stays
usable meanwhile. The result is kept in your user cache, keyed by the file's
path, size and date, so the next open is instant and an edited or replaced
file is read again by itself. Right-click the clip ▸ **Waveform ▸**: **Mixed** (both
channels as one, the default), **Left Channel**, **Right Channel**, **Both
Channels**, or **Hidden**. Zooming and scrolling draw only what is on
screen, so a 5-minute song stays smooth.

- **Sections (markers)** — right-click the markers lane: **Add Marker Here…**;
  drag a marker (the **↔** arrow) or its edges (the split arrow, for its length); **double-click**
  a marker to rename it in place (**Enter** keeps the name, **Esc** leaves
  it; an empty name is ignored, **Delete Marker** removes one). A drag lands
  on the **Snap** division (a bar, a beat, half or a quarter of one, as the
  clips do; hold **Shift** to place it freely). They are saved in the show
  and ⌘Z takes back each edit. A
  section's start is also where a dropped item snaps: with **Snap to grid**
  on (⌘G), an item dropped within about 8 pixels of a section's start or end
  lands exactly on it, ahead of the grid.
- **Close markers** — each marker starts with a small flag; its name sits
  beside the flag when it fits before the next marker (shortened with …
  when only part fits) and is hidden when there is no room, so names never
  run over each other. Point at a marker (or at the ruler just above its
  flag) and it lights up, and its tooltip gives the name and its start and
  end times. Zoom in (⌥-scroll or pinch) to read every name in the lane.
- **Follow Cue** — right-click a marker ▸ **Follow Cue ▸** *a clip on the
  timeline*. The marker keeps its distance from that clip's start and moves
  when the clip moves (drag it, nudge it, resize its start), so a section
  label stays with its cue. A followed marker shows its cue ticked in the
  menu; **Unbind** frees it where it is. Dragging a followed marker moves it
  and it follows from there. If the clip is placed more than once, the
  earliest one is followed. If the cue is removed from the timeline, the
  marker stays at the time it had, is unbound, and the status line says so.
  Saved with the show (older versions of the program ignore it); one ⌘Z step.
- **Click to seek** — click the ruler or an empty part of a track while the show plays: the playhead jumps there and it plays on (stopped, it only moves the playhead). In **Operate**, or with the show locked, a click alone never moves a running show (a stray click must not jump a live show): hold **⌥** (Alt) and click to jump; a click alone leaves it playing where it was, and the status line says so.
- **Go to a marker** — right-click a marker ▸ **Go to Marker**, or press
  **⌥←** / **⌥→** (Alt+Left / Alt+Right) while the timeline has the focus
  for the previous / next one. Pressed just after a marker (under half a
  second), ⌥← goes to the one before it, as in a DAW, so pressing it twice
  steps back two sections; before the first marker it goes to the start. A
  stopped show just moves its playhead; a playing one jumps and plays on. A
  board's **Rewind** / **FF** in its Timeline mode do the same.
- **Stop Here** — right-click a marker ▸ **Stop Here** (ticked when on): a
  break in the show, such as an interval or a scene change. When playback
  reaches the marker the show stops there with the playhead on it, as a
  press of Stop would (the songs, and cue lists following the timeline, stop
  too); press **Play** to carry on from the marker. The marker shows a red
  stop sign at its start and a solid line through the tracks. A count-in
  counts in from it as from any stopped playhead. Inside a running
  **Cycle** the cycle wins: a Stop Here marker between A and B is played
  over while you loop. Saved with the show, one ⌘Z step; a show from an
  older version opens with none.

### A song's own tempo

An audio file put on the timeline (the toolbar's audio button or a drop
from Finder) is listened to in the background, the way the waveform is
built: the app finds the song's **tempo map** and where its first downbeat
(bar 1, beat 1) falls, and keeps them on the clip, saved with the show. A
recording seldom holds one tempo: like a DAW's tempo track, the map follows
the beat a bar at a time across the song and puts a tempo point wherever it
moves, and the bars are counted on through each change (they never jump).
An intro with no drums has no steady beat: the map starts where the beat
comes in, and the intro is counted back on that first tempo. The clip says
what it found in its top right corner: **128 BPM**, **118–124 BPM** for a
tempo that moves, **128 BPM (set)** for one you set, or **No steady tempo**
(speech, silence, a song with no beat to follow). While the playhead is
inside the song:

- the **position** counts the song's bars, from its first downbeat;
- the **count-in** and the **click** run at its tempo there;
- the **ruler** and the grid under it mark its beats and bars (a blue strip
  along the foot of the ruler shows where), when the Time division is a BPM
  one;
- **Snap** puts items on its beats, where the tempo map puts them.

Outside any song the show's own Time division and BPM count, as before; so
does a song with no steady tempo.

A speed master set to follow the **Show timeline** (Beat ▸ Speed Masters…)
beats on the song's beats while the playhead is in it, through its tempo
map, so effects on that master keep time with the song when it speeds up
or slows down.

**Right-click the clip ▸ Song Tempo…** to check or change it:

- **Tempo** — type it. **Tap**: click it on each beat, and the tempo of
  your clicks is filled in (a pause of two seconds starts again). **½×** and
  **2×** fix a tempo found at half or double the speed you count.
- **First downbeat** — where bar 1 beat 1 is, in seconds from the start of
  the song: what the beat grid (the ruler's bars, the position, Snap) is
  counted from. Found in the audio, the line under it says where the grid
  starts and how close it lands on the song's beats (*within 5 ms*). **At
  the Playhead**: put the playhead on the first downbeat first, then press
  it. This moves the bars, never the audio: dragging the clip moves the song
  and its bars together, so to put bar 1 somewhere else in the song, set it
  here. A song whose file has **silence before its first downbeat** (a gap
  left before the song, an encoder's padding) has it skipped when the tempo
  is found: the clip's left trim is set to the first downbeat and the clip
  stays where it is, so bar 1 is the first thing heard at the clip's start;
  the line says so (*Its silent lead-in (0:00.040) is skipped*), and ⌘Z
  puts it back. A lead-in with sound in it (an intro) is never cut.
- **Beats per bar** — the song's meter: *The show's* (the Time division's),
  or 2, 3, 4 or 6. A waltz is found in 3 when its accents show it clearly
  (one strong beat, two light), and the clip then reads *… BPM · 3/4*; set it
  here when the song is in 3 and it was not heard (or for 6/8, counted in
  6). The ruler's bars, the position, the click's accent, Snap to Bar and the
  count-in follow it inside the song.
- **Find in the Audio** — listen to the song again.
- **Tempo map** — each tempo point (**From** where in the song, its
  **Tempo**, *found* or *by hand*), after a **Free** line for an intro with
  no steady beat. Pick a point and **Tempo**, **Tap** set its tempo (by
  hand); **½×** and **2×** halve or double the whole map. **Add at
  Playhead**: put the playhead where the tempo changes, press it, then type
  or tap the tempo from there on. **Remove** takes the picked point away.

A tempo or point you type, tap, halve or double is **set by hand** and wins:
the song is never listened to over it, unless you press **Find in the
Audio**, and even then the points you set stay (a point found within a beat
before to a bar after one you set gives way). Set the tempo to 0 to count
the show's tempo in the song. Each change is one ⌘Z.

How it listens: the song's loudness rises (its onsets) in four bands; every
8 seconds of the song vote for the tempo (the one whose beats, and bars,
line up with the onsets best between 50 and 220 BPM, nearer 120 when two
fit); the octave is then chosen by what is heard half way between the beats
— hi-hat eighths heard as beats make a song at 100 sound like 200, so a fast
tempo with weak off-beats is halved, and a click counted every other beat is
doubled (within 60 to 200 BPM). From the clearest 8 seconds at that tempo
the beat is followed a bar at a time to both ends, each bar's beats put on
its strongest onsets; a band a little ahead and behind the beat still
counts as steady when most bars are clear. The fewest tempo points that fit
every beat make the map (a change of less than 0.6 % is not one). Bar 1 is
the first beat of the steady part, moved only to a beat twice as loud that
the kick agrees with (a loud snare on 2 and 4 is not bar 1). A **count-in**
before the music (clicks with silence between them, "1 . 3 . | 1 2 3 4",
up to four bars) is not the song: bar 1 is the first beat after it, where
the music comes in, and the count-in sits on the same grid before it as
pickup bars — the ruler numbers them **0** and **-1**, the position reads
**0.1** … **0.4** in the bar before bar 1, and Song Tempo… says *The
count-in from 0:00.020 counts as pickup bars*. It is our own code and needs
no internet.

Markers are the timeline's own sections. The Show Tree has its own: a cue
list's section starts and **Follow timecode** (see below) are what time cues
from a clock, and a DAW's markers reach the Show Tree through MIDI import.
Joining the two, so a marker here is a section there, is planned.

### Cue lists on a track

A Show Tree cue list can sit on a track as a **cue-list clip**: its cues
laid out at their times, so you can see them against the song and move
them there. The clip is a view of the Show Tree, not a copy: the cue
times live in the Show Tree, every change on the clip changes them there,
and a change made in the Show Tree moves the clip at once.

**Putting one on.** In the side list's **Show Tree** group (above the
functions), drag a cue list onto a track (or right-click it, **Add to
Timeline at Playhead**).
- *Its cues have times*: the clip goes where the times are; the drop
  point doesn't move them. The line under the timeline says so (*Act 1
  sits at its cue times, 0:12.0*).
- *No cue has a time*: the cues get times 4 s apart from the drop point,
  as a start to drag from.
- Either way the list now **follows the timeline** (Follow timecode, from
  the Show timeline; see [Cues on the Show timeline](#cues-on-the-show-timeline)),
  unless it already follows the incoming timecode. Placing is one ⌘Z.
- A list sits on a Show once: a second drop is refused and says where it
  is. Duplicate leaves a clip out.

**What it shows.** The list's name (and *N GO-only cues* for cues with no
time) on top; a band per song section, from its start to the next (a
solid edge when the section has a start of its own, dotted when it is
just its first cue); a tick per timed cue with its number and name beside
it, such as **1.0.2 Ahhs** (a dashed tick counts from its section or an
anchor, a diamond marks an anchor cue, a grey tick is skipped). Where two
cues sit close, the name is cut short with **…** first, then only the
number shows. Hover a tick or its label for the cue's whole number and
name, its time, and what it counts from.

**Cues you fire yourself.** A cue with no time is a rounded **GO** pill,
such as **GO 1.0.3 Bows**, not a tick: the timeline never fires it, it
waits for your GO. It stands between its neighbours in cue order, so where
it sits is not a time. Where several have no room, one pill counts them
(**GO ×3**; a dot when closer still), and cues before the first timed one
are held at the clip's left edge (**◂ GO**). Hover a pill for its cues. To
have the timeline fire one, give it a time in the Show Tree (**At
timecode**).

**Changing times on the clip** (Design only; each one ⌘Z on the Shows
tab, which takes back clip changes and timeline changes in the order you
made them):
- **Drag a tick**: that cue's time.
- **Drag a section's left edge**: the section's start, and the cues timed
  from it move with it. Hold **⇧** to move every later section too.
- **Drag the clip**: the whole list moves.
- Its right edge does not stretch it: stretch a section in the Show Tree
  (**Stretch section…**).

**Playing.** The clip plays nothing by itself. When the Show plays, its
playhead is the list's clock: each timed cue fires at its time through
the same GO as the Run tab (a jump plays the cue that should be live,
untimed cues wait for GO, stopping leaves the list where it is). A list
on a Show's track follows only that Show; a list on no track follows
whichever Show plays. A list that follows the **incoming** timecode keeps
doing so, and its clip is drawn where that timecode meets this Show
(*Timeline 0 =*).

An older build shows the clip as the list's chaser block. A chaser block
of a cue list from before clips (or an older build) still plays by step
length, and the timeline refuses a cue drag, fade drag, stretch, delete or
scale on it and says "This is the cue list ‘X’ from the Show Tree — edit
its cues there". The block itself still moves and can be removed.

### Rehearse

**Rehearse** turns a laid-out Show into calling practice: the song plays,
each cue on its cue-list clips is called ahead, and you press GO on the
call. Each GO is scored **early**, **on time**, **late** or **missed**,
and a short report at the end says how each cue went. It is the same Show
and the same GO as the real thing, with nothing sent to the rig.

**Start it.** Put the playhead where you want to start (the start of the
song, usually), open the play chip's **▾** and choose **Rehearse…**. Type
your name (it goes on the report), check the scoring, and click
**Rehearse**. If the show can't be rehearsed the line under the timeline
says why: it has no cue-list clip with timed cues, it follows timecode
(Rehearse plays on the timeline's own clock: turn **Follow MIDI Time
Code** off), or the console is in Operate (rehearse in Design).

**Which cues.** A Show with **Train** tracks (a track's mode, in its
header: Build, Train or Operate) calls the cue-list clips on those tracks
only; a Show with none calls every track's clips. During a rehearsal every
video plays in the viewer, an Operate track's too.

**While it runs:**
- The Show plays from the playhead: the song and the video. A video plays
  in the **Viewer** only, never on the audience screen. The cue lists on
  its tracks do **not** run: their cues are what you call, so nothing is
  left on stage when the rehearsal ends.
- **Hazards are parked**: they are disarmed as it starts, nothing can arm
  them, no cue fires one and no spotter is called. They stay disarmed
  when it ends: arm them again on purpose.
- **Real output is held**, as Teaching mode holds it: Art-Net, sACN, OSC,
  WLED and USB outputs stay patched but send nothing, and the footer says
  "Output held — Rehearse holds real output until the rehearsal ends". A
  GO's show control out (QLab, OSC, MSC) is held too.
- A bar above the tracks calls each cue: **Standby 3.0.1 Witch Appears**
  (amber) a few seconds before, then **GO 3.0.1** (green) at its time.
  Under it: your last result (*3.0.1: Late (+0.8 s)*) and the count so far.
  Tick **Speak the calls** to hear them too (the operator voice).
- **GO** from anywhere you would GO in the show: **Space** or **Return** on
  the Shows tab, **⌘↩**, the bar's **GO** button, a board's GO, a pad, the
  phone Run page. Every one goes through the one GO path, which during a
  rehearsal scores it and does not carry it out. Back and Sub GO on a
  rehearsed list are not carried out or counted (the bar says so). ALL OFF
  and Stop work as always, and a GO that names another cue list goes to
  it as usual.
- A GO with no cue on standby (before its Standby, a double tap, after the
  last cue) is a **stray GO**, counted in the report.

**Scoring** (set in the Rehearse dialog, saved with the show):

| Setting | Default | What it means |
|---|---|---|
| **On time within** | ± 0.5 s | A GO this close to the cue's time, before or after, is on time; further off, early or late. |
| **Missed after** | 2.0 s | No GO this long after the cue's time: missed, and the next cue is called. |
| **Standby before** | 5.0 s | How long before the cue its Standby comes. A GO before the Standby is a stray GO. |
| **Speak the calls** | off | Say each Standby and GO aloud too. Greyed when the computer has no voice. |

### Rehearse a cue list

A cue list need not be on a Show to be rehearsed. On the **Run** tab,
**Rehearse…** calls the list the tab follows; in the **Show Tree**, a
list's right-click has **Rehearse…** too (it opens on the Run tab). A
three-second count-in, then each cue is called on the list's own clock,
**Standby** then **GO**, and scored as above. Output is held, the list
does not run, and the report opens at the end (or on **End Rehearse**).

**When each GO is due**, cue by cue, in this order:

1. The list's **calling times**: kept from a run in
   [Rehearsal mode](getting-started.md#rehearsal-mode) (**Keep Timing** on
   the Run tab), or typed in a cue's **Called at** (the cue page's Timing
   tab, m:ss.s from the list's first called GO). Nothing fires from them.
2. Otherwise, the cues' **timecode** (*At timecode*).
3. A cue with neither is not called. A list with no times at all says so,
   and **Rehearse…** is greyed with the reason.

Skipped cues and cues that follow the one before by themselves are never
called. Rehearse a list in Design or Rehearsal mode, not Operate.

**Run on the rig.** In [Rehearsal mode](getting-started.md#rehearsal-mode)
the start box has **Run on the rig**, ticked: each GO is scored *and*
goes out for real, so the lights follow the student. Output and show
control out (QLab, OSC, MSC) are not held, the list runs, and it stays on
stage when the rehearsal ends. Hazards stay parked until it ends. Untick
it for the held, scored-only run; in Design it is always that.

**Ending.** **End Rehearse** on the bar, **Stop**, the end of the show or
choosing another Show ends it. The show stops, output, show control out
and the keys are exactly as they were before it started, and the
**report** opens: the student, the show, the cue list, the date, the
count, and each cue with its time and result (*On time (+0.2 s)*, *Early
(-1.2 s)*, *Missed*, *Not reached* for cues after where you stopped).
**Copy** puts it on the clipboard as text; **Save CSV…** writes it for a
spreadsheet (one row per cue, the offset in seconds). The report has no
lengths in it; times are seconds.

Switching the console to Operate also ends a rehearsal at once (the show
stops and output comes back), without the report: Operate is the show for
real.

Rehearse is a classroom aid: a student can change the scoring in the
dialog. The report is only as honest as the computer it was made on.

## Following timecode

**Follow MIDI Time Code** locks the playhead to the band's MTC: it finds
the source by itself (or you pick one), follows locates and seeks, and
freezes the look when the timecode stops. "Timeline 0 = current timecode"
lines the show's zero up with wherever the clock is now. After **STOP ALL**
or **Fade and stop**, timecode that comes back doesn't start the timeline
by itself: the page says it waits for a **GO**, and it goes with the next
one (or turn **Follow MTC** off and on). The footer's
**MTC** chip says what's being followed and how healthy it is (rate,
jitter, latency); **Load**, if you turn it on (**View ▸ Footer ▸ Engine Load**),
says how much of each DMX tick the show uses.
**Connections → Devices → Show control &amp; sync** shows the same source and health
with the other outside links, and can pick the source too. The source
picked is saved with the show.

**Art-Net TimeCode** works the same way. Many DAWs, QLab add-ons and media
servers send timecode over the network as Art-Net rather than as MIDI.
Patch an Art-Net **input** on any universe (the node's interface, in
Connections), and its timecode is followed exactly as MTC is. It shows in
the source list as *Art-Net TimeCode*. The four rates are all read: film
(24), EBU (25), drop-frame (29.97) and SMPTE (30).

**LTC (audio timecode)** is the third source. Many playback rigs and
recorders print SMPTE timecode as a sound on a spare track; patch that
track to this computer's audio input and pick **Audio Input (LTC)** as the
source (the footer chip's menu, or Connections → Devices → Show control &amp;
sync). It is read from the **first channel** of the input chosen in the
audio settings (the one audio triggers use), at 24, 25, 29.97 drop-frame
and 30 fps, either polarity; the rate is found by itself. The chip then
reads **LTC** instead of MTC, and it is followed like the others: locates,
seeks, and the look freezes when the sound stops. A cable pulled or a
song restarted is caught up within three frames of the code coming back. A
click or a crackle on the cable is never taken for a time: a new place
counts once the next frame follows it.

- Feed it a line-level signal, not a microphone. A hot or distorted square
  is fine; a signal under about half a percent of full scale is taken for
  silence.
- The audio input adds a little delay (a few tens of milliseconds, one
  buffer plus a frame). Set the show's **offset** to take it out.
- Forward play only: LTC read backwards (tape rewinding) is not followed.
- On macOS the first time asks for microphone access, as audio triggers do.

### Cues at a timecode

A Show Tree **cue list** can play from the timecode instead of the GO
key: "cue 12 at 00:01:23:10". This works with every timecode source above.

1. Select the cue list in the Show Tree and tick **Follow timecode**.
2. Select a cue and type its time in **At timecode** (hh:mm:ss:ff). Or, with
   the timecode running, press **Learn** to stamp the timecode coming in
   now onto the cue.
3. As the timecode reaches a cue's time, the list goes to that cue, the
   same as a GO that names it. The Run tab shows each cue's time, and under
   the list **Timecode: cue 12 at 00:01:23:10, in 8 s** for the next one.

The rules:

- **Jump forward:** only the latest cue passed plays, not every one on the
  way.
- **Jump back:** the list is armed again. Nothing plays for the jump, and
  the cues after the new place play as the timecode reaches them. A step
  back of a quarter second or less is jitter and is ignored.
- **Dropout:** if the timecode stops, nothing plays and nothing is
  forgotten. When it returns it carries on from there.
- **First position:** locking on part-way through plays nothing already
  past, only a cue exactly there.
- **A cue with no time**, or a skipped cue, is left alone by timecode.
  GO still plays it.
- **GO by hand** between timecode cues works as always. The next timecode
  cue still plays at its time. It goes to the cue by its number, so it
  does not matter where the list was.
- **After a stop, timecode waits for you.** After **Stop List** timecode
  plays nothing on that list until you press **GO** on it. After **STOP
  ALL** or **Fade and stop** it plays nothing on any list until you press
  **GO**. The Run tab says so in bold under the list: **Timecode: cue 12 at
  00:01:23:10, waits for GO**. Ticking **Follow timecode** off and on again
  does the same as the GO. A stop made in Design or Rehearsal is forgotten
  when you enter Operate.

A show that sets no times plays as before. An older build ignores the
times and plays the list by GO.

While the show runs, Virtual Console faders and buttons can still take a
channel over live.

### Cues on the Show timeline

A cue list can also follow **this console's own Show timeline**: while a
Show plays, its playhead is the list's timecode. That is how a show hands
over between the operator and the music: a hand-cued opening, then the
song's timeline runs the cues, then hand cues again for an a cappella, then
the timeline again to the end.

1. Select the cue list in the Show Tree, tick **Follow timecode**, and set
   **Timecode from** (under it) to **Show timeline (its playhead)**. The
   other choice, **Incoming timecode**, is MTC, Art-Net TimeCode or LTC as
   above.
2. Give the cues that go with the music a time (**At timecode**, or
   **Learn** while the timeline plays: it stamps the playhead). Leave the
   hand cues without one: they wait for GO.
3. On the cue that starts the music, set **Timeline** (the cue page,
   **Timing** tab) to **Play timeline**, and pick where from: a marker or
   song of the Show (*Song 1*), or a time (*1:23*, *00:01:23:10*). Empty
   plays from the start. **The Show playing** plays the Show that plays or
   last played (else the show's only Show); pick a Show by name to play
   that one.
4. On the cue where the music hands back (the a cappella), set
   **Stop timeline**. On the cue that brings the music back, **Jump to
   marker** (*Finale*): a playing timeline moves there and plays on, a
   stopped one plays from there.

The action is done as the cue goes on, however it got there: GO, a timed
cue, a jump. **Play timeline** plays as the Shows tab's Play does, with
its **count-in** when one is set. Each change is one undo step.

The rules are the timecode's: a timed cue goes on as the playhead reaches
it, a jump forward plays only the latest cue passed, a jump back re-arms,
untimed cues wait for GO, and while the timeline is stopped the list just
waits for GO. Under the list the **Run tab** shows the hand-off:
**Timeline: Song 1 ▸ 1:23 — next timed cue 12 in 8 s** while it plays,
**Waiting for GO — the timeline is stopped** when it doesn't. After **Stop
List** the timeline plays on and the list's timed cues wait for a **GO** by
hand; playing the timeline again also lets them go. A cue's row
says what it does (*plays the timeline from Song 1*), and its page says
when it can't (*Can't play: no marker or song "Bridge" on Main*); if it
still can't when it goes on, the Run tab says why and nothing plays.

For rehearsal, as in a DAW: put **Play timeline** on the cue that starts
a song, **Jump to marker** on a cue to drop into a section, and
**Stop timeline** where you want it to stop.

On the command line (with the cue selected): `timeline play from "Song 1"`,
`timeline play "Main Show" from 1:23`, `timeline stop`, `timeline jump
Finale`, `timeline none`; `timeline follow` makes the selected list follow
the Show timeline (`timeline follow off` stops it following).

An older build ignores all of this: there the list follows the incoming
timecode, and with none coming in it plays by GO.

## See also

- [Getting started → Running the show](getting-started.md#running-the-show)
- [Keyboard and mouse → Shows](shortcuts.md#shows-timeline)
- The upstream QLC+ reference (Help → QLC+ Reference (online)) for the stock Show
  Manager in depth.
