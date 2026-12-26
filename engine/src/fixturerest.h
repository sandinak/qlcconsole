/*
  Q Light Controller Plus
  fixturerest.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef FIXTUREREST_H
#define FIXTUREREST_H

#include <QtGlobal>
#include <QString>
#include "qlcengine_export.h"
#include "qlcphysical.h"
#include "fixture.h"
#include "hazardmarks.h"

class Fixture;
class QLCChannel;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/** What a fixture's channels are when nothing drives them, and which
 *  fixtures make something other than light. Stop ALL puts every patched
 *  fixture here; Locate leaves the ones that make smoke or laser light
 *  alone (UX-70, UX-72). */
namespace FixtureRest
{
    /** A hazer, fogger or fan: it puts something in the air, not light.
     *  Its Intensity channel is its output (an Entour Faze's "Output
     *  Volume"), so it is never flashed and it stops at 0. */
    QLC_ENGINE_EXPORT bool makesAtmosphere(const Fixture *fx);

    /** A laser: never fired to find it, and off when nothing drives it. */
    QLC_ENGINE_EXPORT bool isLaser(const Fixture *fx);
    /** A laser for an effect to drive: a Laser definition, or a fixture of
     *  another type (a "laser moving head") whose model says laser. */
    QLC_ENGINE_EXPORT bool drivesAsLaser(const Fixture *fx);
    /** A laser with patterns to step: drivesAsLaser() and a pattern channel
     *  (EffectInstance::patternSlots()). A Starry Laser Sky Light has none
     *  (dimming, strobe, prism, colour macros), so a pattern chase would
     *  change nothing on it and is not offered. */
    QLC_ENGINE_EXPORT bool hasLaserPatterns(const Fixture *fx);

    /** Whether the Strobe effect drives @p fx: something that behaves as a
     *  Light and has a level or a colour to flash. Not a curtain, relay,
     *  flame, hazer or anything else that is not a light; a laser only with
     *  @p lasers, and then only one with a strobe of its own
     *  (StrobeRange::ofMode()) -- flashing its level would turn it on. */
    QLC_ENGINE_EXPORT bool takesStrobe(const Fixture *fx, bool lasers = false);
    /** Whether laser @p fx's definition says 0 on every channel is dark: a
     *  dimmer, or a range at 0 named as off ("Laser off", "Blackout"). An
     *  unarmed laser is held at 0, so one that doesn't may still fire. */
    QLC_ENGINE_EXPORT bool laserDarkAtZero(const Fixture *fx);

    /** A channel that runs a fog or haze output on any fixture (a moving
     *  head or an effect light with a fog channel): named so. */
    QLC_ENGINE_EXPORT bool isAtmosphereChannel(const QLCChannel *ch);

    /** Channel @p channel of @p fx with nothing driving it: its default
     *  (a WLED's effect settings included: Solid), and 0 -- off -- on a
     *  hazer, fogger, fan or laser and on any fog or haze channel. */
    QLC_ENGINE_EXPORT uchar restValue(const Fixture *fx, quint32 channel);

    /** A pan or tilt channel (coarse or fine): Stop ALL leaves it where
     *  it is, so no head swings to its definition's default. */
    QLC_ENGINE_EXPORT bool holdsPosition(const QLCChannel *ch);

    /** What @p fx behaves as (Fixture::Behaviour, board Q350/Q351): the
     *  LD's word for the unit (Fixture::behaviourSetting()), else
     *  defaultBehaviour() -- its type's row in the show, else the guess --
     *  and never less than what its definition declares (declaredHazard()).
     *  Read when the rig changes, a stop comes or a cue is picked, never
     *  per frame (the OutputRuleKeeper keeps what it needs). */
    QLC_ENGINE_EXPORT Fixture::Behaviour behaviour(const Fixture *fx);

    /** What @p fx behaves as when its unit says nothing (hazard workflow
     *  H3, board Q407 C): the show's row for its type
     *  (OutputRuleKeeper::hazardTypeOf()), else the definition's default
     *  (guessBehaviour()). What Fixture Properties' "Auto" shows. */
    QLC_ENGINE_EXPORT Fixture::Behaviour defaultBehaviour(const Fixture *fx);

    /** What @p fx behaves as when nobody has said, from its definition
     *  and its plot symbol: a curtain (Scenery::isCurtainFixture()), the
     *  driver of a drape on the plot, a turntable, winch, hoist or scrim
     *  is Machinery; a kabuki or a dropping scrim One-shot; a hazer,
     *  fogger, flame, CO2, confetti or spark effect -- anything gas
     *  powered -- and a laser of class 3R, 3B, 4 or Unknown a Hazard of
     *  the kind guessHazardKind() says (a silk flame is a light); a relay (the Switch output rule, or named
     *  so) and house or work lights on when not in use (the On at open
     *  rule) a Switch; the rest -- house dimmers by name too --,
     *  lasers of class 1 to 2M or none said too, a Light. */
    QLC_ENGINE_EXPORT Fixture::Behaviour guessBehaviour(const Fixture *fx);

    /** @p fx's laser class: a hazardous one wins, wherever it is said -- the
     *  unit's own label (Fixture Properties' Laser class), then its
     *  definition's (its mode's physical, else the definition's) -- so the
     *  unit can only ever raise it. A fixture of type Laser whose definition
     *  gives no class is Unknown, whatever low class the unit says (owner,
     *  2026-12-23): its definition is where a low class is said. None when
     *  nothing says. */
    QLC_ENGINE_EXPORT QLCPhysical::LaserClass laserClass(const Fixture *fx);

    /** Which kind of Hazard @p fx is when nobody has said (board Q352,
     *  Q353): fog, haze, smoke -- a hazer or smoke machine by its
     *  definition -- and a laser are Running (armed, then on until the
     *  Kill); flame, CO2, confetti, cannons, sparkulars, pyro and anything
     *  else Burst (out only while the Hold is held). */
    QLC_ENGINE_EXPORT Fixture::Behaviour guessHazardKind(const Fixture *fx);

    /** What @p fx's definition declares dangerous (HazardMarks::declaredBy():
     *  its marks, its laser class, the stricter of a show's copy and this
     *  computer's), or a hazardous laser class set on the unit. Never a
     *  guess from a name. behaviour() is at least this: nothing set on the
     *  unit lowers it (owner, 2026-12-23: "FD is authoritative"). */
    QLC_ENGINE_EXPORT HazardMarks declaredHazard(const Fixture *fx);

    /** declaredHazard()'s kind as a behaviour; -1 when it declares none */
    QLC_ENGINE_EXPORT int declaredBehaviour(const Fixture *fx);

    /** Behaves as was set on the unit to something its definition doesn't
     *  allow (a declared hazard as a Light): it is not followed, and Show
     *  Review says so. */
    QLC_ENGINE_EXPORT bool behaviourRefused(const Fixture *fx);

    /** Whether channel @p channel of @p fx at @p value can cause output.
     *  False for a fixture that is no hazard; true for a hazard's channel
     *  nobody has reviewed, and for any channel of one only guessed or set
     *  by hand. The one question Simple Desk, a hold and a test ask. */
    QLC_ENGINE_EXPORT bool canCauseOutput(const Fixture *fx, quint32 channel, int value);

    /** What to send channel @p channel of hazard @p fx to turn it off: 0, or
     *  the lowest value its definition says is off when 0 is not. @p known
     *  false (and 0) when its definition gives none. */
    QLC_ENGINE_EXPORT uchar hazardOffValue(const Fixture *fx, quint32 channel, bool *known = nullptr);

    /** Behaves as a Hazard, either kind: never fired by an edit or a
     *  preview, and by a run only as the spotter lets it (Q352/Q353:
     *  OutputRuleKeeper's hazard arming); off the moment a stop comes. */
    QLC_ENGINE_EXPORT bool isHazard(const Fixture *fx);

    /** Stage machinery, a one-shot or a switch (behaviour()): it moves
     *  only when a run plays it (GO, Back, a jump, in Design or Operate).
     *  Held where it is while a cue is picked in Design
     *  (OutputRuleKeeper::holdMachineryForEdit()), and a stop -- Stop ALL,
     *  Fade and stop, the emergency stop -- freezes every channel of it
     *  where it is (OutputRuleKeeper::holdStageMachinery()) until the next
     *  GO; putAllAtRest() leaves it. The one predicate both read. */
    QLC_ENGINE_EXPORT bool freezesOnStop(const Fixture *fx);

    /** holdsPosition() for channel @p channel of fixture @p fixtureId:
     *  what a stop that lets go of a held level (the Simple Desk's, a VC
     *  slider's) keeps, so no head swings. False for no such fixture. */
    QLC_ENGINE_EXPORT bool holdsPosition(const Doc *doc, quint32 fixtureId, quint32 channel);

    /** holdsPosition() for the patched channel at @p universeAddress
     *  (universe << 9 | address). False where nothing is patched. */
    QLC_ENGINE_EXPORT bool holdsPositionAt(const Doc *doc, quint32 universeAddress);

    /** Every patched fixture's channels to their rest value, in the
     *  universes, for whatever no longer drives them: fog and haze off,
     *  effects stopped, gobos and colour wheels back to open; pan and tilt
     *  are left where they are (holdsPosition()), and stage machinery
     *  (freezesOnStop()) is left whole. What plays
     *  still drives its own channels the next frame. Returns how many
     *  channels were written. */
    QLC_ENGINE_EXPORT int putAllAtRest(Doc *doc);

    /** What Stop ALL and the emergency stop do once they have stopped the
     *  functions (both through here, so the two cannot drift apart): every
     *  fixture put at rest now (putAllAtRest()), and again when the last fade
     *  out is over -- only when nothing has started since. On the main
     *  thread (the fixture list's); it takes each universe's frame lock as a
     *  patch does and never waits for the MasterTimer. */
    QLC_ENGINE_EXPORT void restAfterStop(Doc *doc);

    /** A stop of everything: what holds lights up with nothing playing goes
     *  too, over @p fadeMs -- Highlight, and a timeline's look (Hold at
     *  end). A curtain that look holds stays held: the stop's own hold
     *  (OutputRuleKeeper::holdStageMachinery(), called first) goes at the
     *  next GO, and one on a relay would drop there. Park stays: it is there
     *  to outlast a stop. Main thread. */
    QLC_ENGINE_EXPORT void letGoOfHolds(Doc *doc, uint fadeMs = 0);

    /** Q326, every stop (Stop ALL timed or not, the emergency stop): each
     *  Show-only pan and tilt channel (holdsPosition()) held at what went
     *  out there last (Universe::holdShowOnlyPositions()), so no Show-only
     *  head moves; the next write there that counts drives it again. Safe
     *  from any thread. */
    QLC_ENGINE_EXPORT void holdShowOnlyHeads(Doc *doc);

    /** Stop ALL: every function stops (over @p fadeMs, 0 at once) and,
     *  once they have, every fixture is put at rest (putAllAtRest()), so a
     *  fog machine stops pumping and a gobo or WLED effect stops running.
     *  At once, and again when the last fade out is over -- only when
     *  nothing has started since. */
    QLC_ENGINE_EXPORT void stopAll(Doc *doc, int fadeMs = 0);
}

/** @} */

#endif
