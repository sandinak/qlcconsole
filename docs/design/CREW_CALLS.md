# Crew calls on phones

Status: **building** on `feat/053-crew-calls` (roadmap item *phone-crew-calls*,
from board Q403). Builds on the spotter's phone
([HAZARD_WORKFLOW.md](HAZARD_WORKFLOW.md) §3-§4, H2) and the Run tab
([show-control.md](../features/show-control.md)).

## 0. In one screen

The stage manager calls more than hazards: the house curtain, the house
lights, the follow spots, the fly rail. A **crew station** is a named role
of the show ("House", "Fly rail", "Spot 1"). A cue may carry a **call** for
a station: a **standby** text ("House to half") and a **GO** text ("House
out"). The station's phone, paired by QR like a spotter's:

- shows its next calls as the cues come up in the Run's order, the nearest
  one as **STANDBY: House to half — cue 12**;
- has a big **Standing by** button: the board operator sees the
  acknowledgement on the Run tab beside the cue (*House ✓*);
- shows **GO: House out — cue 12** when that cue fires.

A missing acknowledgement **never blocks GO**: a call is not a hazard
interlock. It is only visible (*House — no ack*, *House — no phone*).

## 1. Model (engine)

- `CrewCalls` (engine/src/crewcalls.{h,cpp}, `Doc::crewCalls()`), the show's
  stations: `{id, name, token}` in the show's order, ids never reused, names
  unique (any case), at most 24. A show id (16 hex digits) is made with the
  first station, so a card of another show never pairs. Edited as a copy
  (`CrewCalls::Plan`) by Show Settings ▸ Crew and applied on Apply / OK.
- Live state, never saved: which stations have a phone answering now
  (presence, set by the web page's beats, as the spotters' H4 presence), and
  each station's acknowledgement (the cue it stood by for).
- A call is the cue's: `ShowTree::Cue::calls`, a list of
  `{station, standby, go}`, at most one per station. *This use's, like its
  number*: a reusable cue's uses each have their own. Not on a Looks
  section's hits. Edited with `ShowTreeController::setCueCall()` (an undo
  step, like every cue edit).
- `CrewCalls::upcoming(station, max)` walks the list GO plays
  (`PadRun::playedList`, the Run tab's pick, else the main list) from its
  standby step (else the step after the one on, else the first), in the
  Run's order -- skipped cues left out -- and returns the calls for that
  station. `CrewCalls::onNow(station)`: the call of the cue on now.
- A call whose station was removed is kept (so an undo of the removal
  brings it back whole) but shown nowhere.

## 2. XML (older-build safe)

Under `<Engine>`, only when the show has a station:

```xml
<CrewStations Next="3" Show="0f3a9c2e7b1d4a60">
  <Station Id="1" Name="House" Token="<32 hex>"/>
  <Station Id="2" Name="Fly rail" Token="<32 hex>"/>
</CrewStations>
```

On a cue, a child element per call:

```xml
<Cue ID="12" Name="Preshow" ...>
  <Call Station="1" Standby="House to half" Go="House out"/>
  <Layer .../>
</Cue>
```

An older build warns "Unknown engine tag" and skips `<CrewStations>`, and its
cue reader skips any child it does not know: the show opens and plays as
before, without calls. Saving there drops them (as every newer element).

## 3. The phone page (`/crew`)

One self-contained page like `/spotter`, text only through `textContent`.
QR: `/crew?w=<show>&c=<id>&t=<token>`; the page keeps it for the tab and
sends `QLC+CREW|pair|show|id|token`. There is no pick by name: only a QR
pairs a phone to a station.

| State | When | What it shows |
|---|---|---|
| SCAN | not paired (or the QR is not this show's now) | "Scan your station's QR" |
| LOCKED | the crew PIN not given, or none set | the PIN box only; the console sends `{locked:true}` and nothing else (not the mode, not whether the card paired) |
| NO CALL | nothing for this station at the next cue | the next calls coming, "cue 14: House to full" |
| STANDBY | the next cue GO plays has a call for it | amber **STANDBY**, the text, the cue, **Standing by** |
| STOOD BY | the same, acknowledged | the button says **STANDING BY ✓**; any cue taken (GO, Back, a jump), a stop or another next cue clears every ack, so a cue come round again wants a fresh one |
| GO | the cue on now has a call, for 5 s after it fired | green **GO**, the GO text |
| NO LINK | no word from the console for 1.5 s | red banner, the rest dimmed as *last known* |

**The crew PIN** (his decision, 2026-12-04): the crew have their own PIN, set
on the Crew tab (**Set Crew PIN…**, the General tab's pattern), saved hashed
as `PinHash=` on `CrewStations`. `QLC+CREW|pin|…` (answered
`CREW|pin|ok|bad|locked`; 5 wrong in a row, none taken for 30 s) unlocks
that crew page alone: never `m_runUnlocked` (GO, stop, grand master,
masters); the show's PIN (`QLC+RUN|pin`) never
unlocks a crew page. No crew PIN set: every crew page stays locked and the
tab says *Set a crew PIN so phones can join*. A change locks every crew page
again.

Call words are cut at 200 characters (a phone's screen, not a script).

Messages: `QLC+CREW|hello`, `pair|…`, `beat` (every 250 ms, answered
`CREW|alive`), `ack|<cue id>`; replies `CREW|state|<json>`,
`CREW|pairack|ok|bad`, `CREW|ackack|ok|needpin|nocall`, and `QLC+CREW|pin|…`
for the crew PIN (below). An ack names the cue it stood by for, so an ack sent just as
the standby moved never lands on the next cue.

*Since 2026-12-24 (0.7)* it also lets a spotter's phone in: only one paired
by that spotter's QR, with *Spotters use their phones* on, and that page
alone (`WebAccessSpotter::crewPinOpens()`). A printed sheet carries it, and
the show's PIN on a sheet would hand every student GO and Design.

### Calls a hand-moved machine makes

Machinery set to **Moved by: a person** (`Fixture::isMovedByPerson()`,
`<MovedBy Station="1">Person</MovedBy>` in its `<Fixture>`) makes its own
calls: `StageMachines::handMoves()` finds the cues that move it, and
`CrewCalls::callsOf()` / `upcoming()` / `onNow()` add them to the typed ones.
Nothing is written on the cue. A move called at its GO stays on the station's
phone (`moves` in the state, each with its fixture and a serial) until
`QLC+CREW|done|<fixture>|<serial>`, answered `CREW|doneack|ok|needpin|nocall`;
the Run tab has the same Done. The serial is the call's own, so a late Done
never lands on a newer call. Until then the curtain is "called open", never
"open"; GO does not wait. Live only, like the acks.

### The stage manager's view (`/calls`, 0.7)

The owner, 2026-12-28: "would be useful for the SM to have a visual set of
calls and cues as they come up .. like a phone interface or ipad interface";
built as drawn (his pick the same day). `WebAccessCalls`
(webaccess/src/webaccesscalls.{h,cpp}, the page in webaccesscallspage.cpp)
says what is on, next and coming; `WebAccessCrew` decides who may see it and
when, as for a station's phone. Choices:

- *It only looks.* The page sends who it is, the PIN and its heartbeat. No GO:
  the operator's hand is on that, and a tablet passed around backstage is no
  place for it. No answering for a station either: a **Standing by** the stage
  manager could press would no longer mean that the station did.
- *The crew PIN, and no secret of its own.* What it shows is what the crew's
  phones show, all of them together. So the QR is `/calls?w=<show id>`, the
  address works typed, nothing new is saved in the show, and a lost card means
  a new PIN. The show id only makes it a known page to the PIN count (§3).
- *One line an answer, in words.* `st` picks the colour, the word says it: no
  meaning is in the colour alone. A station with no phone is waited for like
  any other (*call it on headset*): nobody has said they are ready.
- *Hazards with the calls*, by spotter: the stage manager waits for them too.
  The words are the Run tab's (`WebAccessCalls::hazardRow()`) and the colours
  the spotter's phone's: armed is yellow, green is only what can't fire. What a
  sub-cue fires is with its cue, by the sub-cue's number.
- *Two messages.* `CREW|state|` as the show runs; `CREW|book|` (the script and
  every cue) when a page opens and once the show has been left alone 700 ms
  after a change, because it reads every cue.
- *How long the cue has been on* comes as an age in ms, counted on by the page:
  the tablet's clock is not the console's.
- An iPad on its side has the script or every cue beside the calls; upright,
  under them; a phone has the calls alone.

Messages: `QLC+CREW|calls|<show id>` (empty: typed by hand) in place of
`pair`; replies `CREW|state|{calls:true, on, next, later, …}` and
`CREW|book|{script, cues}`, both in webaccesscalls.h. Their presence is
`CrewCalls::hasPhone(kStageManager)`.

## 4. The console

- **Show Settings ▸ Crew** (a tab of the dialog the spotters live in; no
  menu item, no top-level tab): the stations list (*Name — phone:
  connected / no phone*), Add / Rename / Remove / New QR, the selected
  station's QR and the address it opens, **Set Crew PIN…** / **Remove Crew
  PIN**, and status lines (web access, crew PIN, show network). **Start web access**
  when it is off. Read-only in Operate (the QRs still show). The last row is
  the stage manager's view: not a station, so its QR is all it has. The Crew
  Calls window's **Stage Manager's View…** opens the tab there.
- **Window ▸ Crew Calls…** (`ui/src/crewcallswindow.{h,cpp}`, 0.7; the
  owner, 2026-12-28: "we should have a window or menu item for calls if we're
  gonna manage them.. having that buried in the cue stack makes it really
  hard to find"): every call of a cue list in one table, a row per call (cue,
  name, station, standby, GO) under the list's songs, typed in place. The
  menu item is one more, which UX-44 wants a reason for: the calls had no
  way in but a cue's page, one cue at a time. Choices:
  - *A row per call, not a column per station.* Three stations are six
    columns of words; most cells would be empty. Picking one station
    (**Calls for**) gives the other reading: every cue with a row for that
    station's words.
  - *Not a dialog with OK.* Not modal, one per window, each edit one undo
    step; it follows edits made elsewhere, but never under a cell being
    typed in.
  - *A call without words is only in the window.* `setCueCalls()` keeps none,
    so a new call is a draft until it has some, and one whose words are
    cleared is a draft again.
  - Calls a hand-moved machine makes (§3) show among the typed ones, muted
    (`CrewCalls::movesOnPaper()`), and one nobody is called for says **No
    station**.
  - Read-only while the show runs (`Doc::isLocked()`); Rehearsal edits. It
    has no live state: who stood by is the Run tab's.
- **The cue page** (Show Tree): **Calls** in the **Cueing** row (Edit tab), *House, Fly rail* or
  *none*, and **Calls…**: the same window, at that cue.
- **The Run tab**: a **Calls** column (shown when the show has stations).
  Each cue lists its stations; on the NEXT cue each says *✓* (standing by),
  *no ack* or *no phone*; an ack lasts only while its cue is NEXT.
- **The cue sheet**: each cue's calls in its Notes cell
  (`Call House: standby House to half · GO House out`), and on paper a
  **Calls by station** table per station, in running order.

## 5. What it reuses from H2

| H2 (spotters) | Crew calls |
|---|---|
| per-show people with id + token, show id | per-show stations, the same shape (own list) |
| QR with show id + id + token, `pair` | the same, `c=` for the station |
| the show's PIN via `QLC+RUN|pin` | not reused: the crew's own PIN, `QLC+CREW|pin` |
| beats every `kSpotterBeatMs`, presence `PresenceMs` | the same numbers, the same rule |
| `ShowWebAccess::phoneBaseUrl()`, show-network checks | the same address and warnings |
| `QrEncoder` | the same |

Not reused: the hold, the lease, ARM and KILL. A call fires nothing.

## 6. Ready check (0.7)

The owner, 2026-12-23: *"we might want a ping 'are you ready' button or
something as people get into position"*. One press on Run asks every crew
station and every named hazard spotter; competitions give about five
minutes to test the whole show, so nobody is asked one at a time.

- `ReadyCheck` (engine/src/readycheck.{h,cpp}, `Doc::readyCheck()`): on or
  off, a round number, and an answer per person. People are read from
  `CrewCalls` and `OutputRuleKeeper` each time, never copied. Presence is
  theirs too. Live only, never saved.
- An answer names its round, so a tap for the last check never answers this
  one. It needs the PIN, as *Standing by* and a hold do.
- An answer lasts while the phone is there (`Left` at once when it goes,
  kept over a `kBlinkMs` blink). A tick by hand lasts until it is taken back.
- Messages: `QLC+CREW|place|<round>` answered `CREW|placeack|ok|needpin|over`,
  `QLC+SPOT|place|<round>` answered `SPOT|placeack|ok|needpin|over|nospotter`;
  the pages' state has `check {round, in}` while one is on.
- The phones' question is laid over the header and the empty call box:
  nothing under it moves, so a finger on its way to ARM or KILL lands there.
  On a spotter's page that is while it reads nothing or SAFE; under ARMED,
  WAITING, LOCKED OUT, FIRES FOR REAL or DRY RUN it lies over the list of
  hazards instead, so those words stay in view. Hidden during any other call
  and during a hold.
- Words and colour: **in place**, a tick on the theme's highlight (blue).
  READY, ARMED, STANDBY and SAFE are hazards' and cues' words, green, amber,
  yellow and red theirs. *Phone gone* alone is amber, as a dropped phone is.
- `ReadyCheckPanel` (ui/src/readycheckpanel.*) is self-contained;
  `setListShown(false)` keeps the button and the line for a layout with rows
  of its own.
- It never holds GO, and it arms nothing.

## 7. Left for later

- A station hearing a call from a cue list other than the one GO plays.
- Renewing the stations' tokens on Save As (a crew card of a copy shows the
  copy's calls; it can fire nothing).
