# Hazard marks in fixture definitions

Status: **proposed** (2026-12-23), nothing built. For 0.7. The picture of the
editor is waiting for the owner. Builds on
[HAZARD_WORKFLOW.md](HAZARD_WORKFLOW.md); replaces its per-show hazard *types*
as the source of what is a hazard.

## The owner's rules (2026-12-23)

- The definition is authoritative. Fixture Properties may only make a fixture
  *more* hazardous. The way down is to edit the definition, or a copy of it.
- A hazard is marked by channel and value range.
- "Any channel that can cause output should be tagged": intensity, laser
  colour, macro, a hazer's fan and smoke, a fogger's timer: yes. Heater,
  prism: no.
- A laser of class 3R or up is dangerous at any intensity.

Not answered yet: whether a hazard the app only *guessed* from a name can be
answered "Not a hazard". Not to be built before it is.

## The format

One block in `<FixtureDefinition>`, not an attribute on each capability: a
channel with a Preset (`IntensityMasterDimmer`) saves no capabilities at all
(`QLCChannel::saveXML()` returns early), and 0 against 1-255 is not a
capability boundary on a plain dimmer.

```xml
<Hazard Kind="HazardRunning" Source="Label on the unit">
 <Output Channel="Intensity" Min="1" Max="255"/>
 <Output Channel="Strobe" Min="10" Max="255"/>
 <NoOutput Channel="Prisim Rotation"/>
</Hazard>
```

- `Kind` is `HazardBurst` or `HazardRunning` (`Fixture::behaviourToString()`).
  An unreadable kind is a hazard of the burst kind, the stricter.
- `Output`: this channel can cause output at these values; a channel may have
  several. `NoOutput`: a person looked, and it never does.
- A channel with neither is **not reviewed: dangerous at every value**. So a
  channel added or renamed later is locked until someone looks at it, and so
  is every channel of a hazard whose definition has no block.
- A bad range (min over max, an unknown channel) is never read as safe: the
  channel it names counts as not reviewed.
- **What confirming means:** with every channel outside its Output ranges,
  nothing comes out. If a channel is Output at every value, no off value is
  known: the app says so and never claims the unit is dark.

## Reading it

`FixtureRest::defaultBehaviour()` asks, in order: the marks; the laser class
and type; the name guess. The strictest of these, and of Behaves as, wins;
Behaves as can add a hazard but not lower a declared one.

One engine call answers for a fixture, channel and value: can this cause
output? Simple Desk's lock, the disarmed hold and the rest values read it.
The off value of a channel is 0 where 0 is outside its ranges, else the lowest
value that is.

**Two copies of a definition.** A show carries its own copy of any definition
that is not stock, and that copy is used when it differs from this computer's
(`ShowEmbedding`). For hazards the stricter of the two wins, channel by channel
and value by value, and Show Review says they differ.

## Lasers with no class

`guessUncached()` makes a laser a hazard only when its class is 3R, 3B, 4 or
Unknown. No class at all is a plain light. All 52 stock definitions of type
Laser have no class, and so has the owner's.

Proposed: type Laser with no class counts as class Unknown, so a hazard. A
low-class laser (1, 1M, 2, 2M) says so in its definition and stays a light, as
today. A class set on one unit in Fixture Properties can only raise it. Stock
definitions get a class only where the maker's manual gives one; the rest stay
locked, and Show Review names them.

## Older versions

Read in the code of main and next, not run: 0.6 skips a tag it doesn't know in
`<FixtureDefinition>`, logs a line and loads the rest.

- **A show saved in 0.7:** each fixture its definition makes a hazard is saved
  with Behaves as set, which 0.6 honours. It is also marked as coming from the
  definition, so 0.7 doesn't mistake it for a choice made by hand.
- **A fixture patched new in 0.6** from a marked definition: 0.6 can't read
  the mark. It protects the unit only if its class, type or name gives it
  away. Closing that needs a small 0.6.x change that reads `Kind`.
- **A definition saved again in an older Fixture Editor** loses its marks. The
  show's own copy still has them, and the stricter wins.

## The Fixture Editor

A **Hazard** tab: what the fixture is, its laser class, where that was taken
from, and one row per channel with *Can cause output* and *At values*. Rows
start as suggestions from the channel's kind, for the author to confirm. Until
they do, nothing is written as `Output` or `NoOutput`, so everything stays
locked.

Suggested yes: intensity, colour on a laser, shutter and strobe, macro, effect,
pattern, mode, sound, smoke, fan, timer, and anything not recognised.
Suggested no: heater, prism, pan and tilt.

## First real case: Starry Laser Sky Light, 7 Channel

| Ch | Channel | Can cause output at |
|---|---|---|
| 1 | Intensity | 1-255 |
| 2-4 | Red, Green, Blue dimming | 1-255 |
| 5 | Strobe | 10-255 |
| 6 | Prisim Rotation | never |
| 7 | Channel Validity/Colors | 51-255 |

From the owner's definition, plus their word that the unit is class 3R and
dark at 0. Not tried on the unit. Their definition and show are not changed.

## Order of work

1. The format, the reading and the stricter rule, with tests, including a
   marked file read by 0.6's own loader.
2. The Hazard tab.
3. Behaves as can only add; lasers with no class; Show Review lines.
4. Simple Desk and the disarmed hold read channels and values.
5. Stock definitions from makers' manuals: lasers, flame, CO2, sparks first.
