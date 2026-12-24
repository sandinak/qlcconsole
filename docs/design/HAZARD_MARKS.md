# Hazard marks in fixture definitions

Status: **approved and built for 0.7** (2026-12-23, the owner: "Build it, lock
unclassed lasers"). Builds on [HAZARD_WORKFLOW.md](HAZARD_WORKFLOW.md);
replaces its per-show hazard *types* as the source of what is a hazard.
Help: [fixture-manager.md](../features/fixture-manager.md), "Marking what is
dangerous".

## The owner's rules (2026-12-23)

- The definition is authoritative. Fixture Properties may only make a fixture
  *more* hazardous. The way down is to edit the definition, or a copy of it.
- A hazard is marked by channel and value range.
- "Any channel that can cause output should be tagged": intensity, laser
  colour, macro, a hazer's fan and smoke, a fogger's timer: yes. Heater,
  prism: no.
- A laser of class 3R or up is dangerous at any intensity.
- A laser whose definition gives no class is a hazard.
- The ranges are dragged on a bar; a right-click adds a second one; whether 0
  is off is shown on its own.

Not answered: whether a hazard the app only *guessed* from a name can be
answered "Not a hazard". Not built.

## The format

One block in `<FixtureDefinition>`, after `<Physical>`, not an attribute on
each capability: a channel with a Preset (`IntensityMasterDimmer`) saves no
capabilities at all (`QLCChannel::saveXML()` returns early), and 0 against
1-255 is not a capability boundary on a plain dimmer.

```xml
<Hazard Kind="HazardRunning" Source="Label on the unit">
 <Channel Name="Strobe" Reviewed="true"><Output Min="10" Max="255"/></Channel>
 <Channel Name="Red dimming" Zero="Unknown"><Output Min="1" Max="255"/></Channel>
 <Channel Name="Prisim Rotation" Reviewed="true"/>
</Hazard>
```

- `Kind` is `HazardBurst` or `HazardRunning` (`Fixture::behaviourToString()`).
  One that can't be read is a Burst, the stricter.
- `Output`: the channel can cause output at these values; several are fine,
  none means never.
- `Reviewed="true"`: a person confirmed it. `Zero="Unknown"`: nobody has said
  whether it is off at 0, so it can't be confirmed.
- **Dangerous at every value**: a channel with no entry, not reviewed, unknown
  at 0, named twice, or with a range that can't be read. So a channel added or
  renamed is locked until someone looks at it.
- **What confirming means:** with every channel outside its Output ranges,
  nothing comes out.

## Reading it

`HazardMarks::declaredBy()` is what a definition declares: its marks, and at
least a Running hazard for a laser of class 3R, 3B, 4, Unknown or none.
`FixtureRest::declaredHazard()` adds a hazardous class set on the unit.
`FixtureRest::behaviour()` is never less than that, whatever Behaves as or a
type's row says; a setting that is less is kept, not followed, and listed
(`behaviourRefused()`, FIX-21). A guess from a name still counts where nothing
is declared.

Two calls answer by channel: `FixtureRest::canCauseOutput(fx, channel, value)`
and `hazardOffValue(fx, channel, &known)`. The off value is 0 where 0 is not
dangerous, else the lowest value that isn't, else 0 with `known` false. The
safe layer (`OutputRuleKeeper::applyHazards()`), a stop and the universes'
rest values send it. A cue that sets a hazard out is all zeros; where zeros are
not off, the safe layer keeps the channels, not the cue.

What *holds* a disarmed hazard is still the whole fixture, every channel of it:
letting go of the channels that can't cause output is the next step, with
Simple Desk's lock.

**Once a hazard, a hazard** still holds in an open show (HAZARD_WORKFLOW.md):
a definition edited so that it no longer says so leaves the units already
patched set to Hazard by hand, until someone sets them to something else.

**Two copies of a definition.** A show carries its own copy of any definition
that isn't bundled, and that copy is used when it differs from this computer's
(`ShowEmbedding`). For hazards the stricter of the two wins, channel by channel
and value by value (`QLCFixtureDef::otherCopyHazard()`, never saved), until one
of them is taken for both.

## Older versions

0.6 skips a tag it doesn't know in `<FixtureDefinition>`, logs a line and loads
the rest. Run on 2026-12-23 with the published 0.6.1 (Linux): a show with a
marked definition inside and its two lasers saved as below opens, and its
`--review` lists both as Running hazards that never fire unarmed. The same show
without them says nothing of the lasers.

- **A show saved in 0.7:** each fixture its definition makes a hazard is saved
  as `<BehavesAs From="Definition">HazardRunning</BehavesAs>`. 0.6 reads the
  value; 0.7 sees where it came from and doesn't take it for a choice made by
  hand, unless the definition it finds no longer says so: then it stays a
  hazard, set by hand.
- **A fixture patched new in 0.6** from a marked definition: 0.6 can't read
  the mark. It protects the unit only if its class, type or name gives it
  away. Closing that needs a small 0.6.x change that reads `Kind`.
- **A definition saved again in an older Fixture Editor** loses its marks. The
  show's own copy still has them, and the stricter wins.

## The Fixture Editor

The **Hazard** tab (`fixtureeditor/edithazard.*`) starts every row as a
suggestion (`HazardMarks::suggestion()`), never confirmed. Off at 0 is
suggested only for a dimmer preset, a closed shutter, or a range at 0 named as
off. "No function" is not: on some lasers the beam is on there. The question at
0 is about the whole of the definition's range there.

## First real case: Starry Laser Sky Light, 7 Channel

| Ch | Channel | Suggested: can cause output at | Off at 0? |
|---|---|---|---|
| 1 | Intensity | 1-255 | yes, a dimmer |
| 2-4 | Red, Green, Blue dimming | 1-255 | asked |
| 5 | Strobe | 10-255 | yes, "No strobe" |
| 6 | Prisim Rotation | never | |
| 7 | Channel Validity/Colors | 51-255 | asked: 0-50 is "CH1-CH5 channel is valid" |

The owner's word is that the unit is class 3R and dark at 0. Not tried on the
unit. Their definition and show are not changed by any of this.

## Left

1. Simple Desk and the disarmed hold by channel and value (after PR 132).
2. Bundled definitions from makers' manuals: lasers, flame, CO2, sparks first.
   A class or a mark only where the manual gives one.
3. Once no show carries a `<HazardType>` row any more, the code that reads and
   applies one (`OutputRuleKeeper::hazardTypes()`) can go.

## The old hazard types

Show Settings ▸ Hazards no longer has the list (0.7). Rows in an older show are
read, saved and followed as before, so opening one changes nothing. FIX-29 moves
a row onto its fixtures on request, one at a time: the kind (when the unit would
otherwise come out looser), the shorter Burst limit, the LSO, the farther
clearance and the notes, in every venue's copy too (`moveTypeToFixtures()`).
New ones are set per unit, in Fixture Properties ▸ Edit Limits…
(`OutputRuleKeeper::setUnitLimits()`).
