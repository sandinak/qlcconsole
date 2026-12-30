/*
  Q Light Controller Plus
  fixturerest.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QList>
#include <QRegularExpression>
#include <QTimer>

#include "inputoutputmap.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlccapability.h"
#include "fixturerest.h"
#include "effectinstance.h"
#include "outputrulekeeper.h"
#include "scenery.h"
#include "stroberange.h"
#include "fountain.h"
#include "monitorproperties.h"
#include "universe.h"
#include "genericfader.h"
#include "mastertimer.h"
#include "fixture.h"
#include "doc.h"
#include "showcontrol.h"
#include "showtreecontroller.h"
#include "programmercontroller.h"
#include "lastlookeffect.h"

bool FixtureRest::makesAtmosphere(const Fixture *fx)
{
    if (fx == nullptr || fx->fixtureDef() == nullptr)
        return false;
    switch (fx->fixtureDef()->type())
    {
        case QLCFixtureDef::Hazer:
        case QLCFixtureDef::Smoke:
        case QLCFixtureDef::Fan:
            return true;
        default:
            return false;
    }
}

bool FixtureRest::isLaser(const Fixture *fx)
{
    return fx != nullptr && fx->fixtureDef() != nullptr
        && fx->fixtureDef()->type() == QLCFixtureDef::Laser;
}

bool FixtureRest::drivesAsLaser(const Fixture *fx)
{
    if (isLaser(fx))
        return true;
    return fx != nullptr && fx->fixtureDef() != nullptr
        && fx->fixtureDef()->model().contains(QLatin1String("laser"), Qt::CaseInsensitive);
}

bool FixtureRest::hasLaserPatterns(const Fixture *fx)
{
    if (!drivesAsLaser(fx) || fx->fixtureMode() == nullptr)
        return false;
    quint32 channel = QLCChannel::invalid();
    return !EffectInstance::patternSlots(fx->fixtureMode(), channel).isEmpty();
}

bool FixtureRest::takesStrobe(const Fixture *fx, bool lasers)
{
    const QLCFixtureMode *mode = fx != nullptr ? fx->fixtureMode() : nullptr;
    if (mode == nullptr)
        return false;
    if (drivesAsLaser(fx))
        return lasers && !StrobeRange::ofMode(mode).isEmpty();
    if (behaviour(fx) != Fixture::LightBehaviour || makesAtmosphere(fx)
        || fx->outputRules().testFlag(Fixture::Switch) || Fountain::isFlame(fx))
        return false;
    for (const QLCChannel *ch : mode->channels())
        if (ch != nullptr && (ch->group() == QLCChannel::Intensity
                              || (ch->group() == QLCChannel::Colour && ch->colour() != QLCChannel::NoColour)))
            return true;
    return false;
}

bool FixtureRest::laserDarkAtZero(const Fixture *fx)
{
    if (fx == nullptr || fx->fixtureMode() == nullptr)
        return false;
    static const QRegularExpression dark(
        QStringLiteral("\\b(black ?out|closed|no beam|no light|(laser|beam|light|output) (shut )?off|shut off)\\b"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression led(QStringLiteral("\\bled"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression source(QStringLiteral("laser|colou?r|mode"), QRegularExpression::CaseInsensitiveOption);
    for (const QLCChannel *ch : fx->fixtureMode()->channels())
    {
        // Another lamp in the same housing says nothing of the laser.
        if (ch == nullptr || ch->name().contains(led) || ch->controlByte() != QLCChannel::MSB)
            continue;
        const QLCCapability *zero = ch->searchCapability(uchar(0));
        const QString says = zero != nullptr ? zero->name().trimmed() : QString();
        if (says.contains(dark) && !says.contains(led))
            return true;
        if (says.compare(QLatin1String("off"), Qt::CaseInsensitive) == 0 && ch->name().contains(source))
            return true;
        if (ch->group() == QLCChannel::Intensity)
            return true;
    }
    return false;
}

bool FixtureRest::isAtmosphereChannel(const QLCChannel *ch)
{
    if (ch == nullptr)
        return false;
    const QString n = ch->name().toLower();
    return n.contains(QLatin1String("fog")) || n.contains(QLatin1String("haze"))
        || n.contains(QLatin1String("smoke"));
}

bool FixtureRest::holdsPosition(const QLCChannel *ch)
{
    return ch != nullptr
        && (ch->group() == QLCChannel::Pan || ch->group() == QLCChannel::Tilt);
}

namespace
{
/** Whole words, lower case: "Vegas Sign" has no "gas", "Flameless
 *  candle" no "flame" (053p review). */
QStringList tokensOf(const QString &text)
{
    QStringList out;
    QString cur;
    for (const QChar c : text.toLower())
    {
        if (c.isLetterOrNumber())
            cur += c;
        else if (!cur.isEmpty())
        {
            out << cur;
            cur.clear();
        }
    }
    if (!cur.isEmpty())
        out << cur;
    return out;
}

bool hasWord(const QStringList &tokens, std::initializer_list<const char *> words)
{
    for (const char *w : words)
        if (tokens.contains(QLatin1String(w)))
            return true;
    return false;
}

/** "cold spark": the words one after the other */
bool hasPhrase(const QStringList &tokens, const char *first, const char *second)
{
    for (int i = 0; i + 1 < tokens.size(); ++i)
        if (tokens.at(i) == QLatin1String(first) && tokens.at(i + 1) == QLatin1String(second))
            return true;
    return false;
}

/** A definition's model run together ("Eco2Jet", "StadiumShot III"):
 *  its words are inside it. */
bool modelHas(const Fixture *fx, std::initializer_list<const char *> parts)
{
    if (fx->fixtureDef() == nullptr)
        return false;
    const QString m = fx->fixtureDef()->model().toLower();
    for (const char *p : parts)
        if (m.contains(QLatin1String(p)))
            return true;
    return false;
}

/** The fixture's own name and its definition's manufacturer and model, as
 *  words: what a guess reads. */
QStringList wordsOf(const Fixture *fx)
{
    QString t = fx->name();
    if (fx->fixtureDef() != nullptr)
        t += QLatin1Char(' ') + fx->fixtureDef()->manufacturer() + QLatin1Char(' ') + fx->fixtureDef()->model();
    return tokensOf(t);
}

/** A gel or colour name after "flame" ("Flame Red", Lee 164): a light. */
bool flameIsAColour(const QStringList &tokens)
{
    static const char *const colours[] = { "red", "orange", "yellow", "amber", "pink", "blue", "green",
                                           "gold", "magenta", "purple", "white" };
    for (int i = 0; i + 1 < tokens.size(); ++i)
        if (tokens.at(i) == QLatin1String("flame"))
            for (const char *c : colours)
                if (tokens.at(i + 1) == QLatin1String(c))
                    return true;
    return false;
}

bool drivesScenery(const Fixture *fx)
{
    Doc *doc = qobject_cast<Doc *>(fx->parent());
    if (doc == nullptr || doc->monitorProperties() == nullptr)
        return false;
    for (const Scenery *sc : doc->monitorProperties()->sceneries())
        if (sc != nullptr && sc->driverFixture() == fx->id())
            return true;
    return false;
}
}

namespace
{
/** The unit's own label (Fixture Properties' Laser class: 1, 2, 3R, 3B, 4) */
QLCPhysical::LaserClass unitLaserClass(const Fixture *fx)
{
    if (Doc *doc = qobject_cast<Doc *>(fx->parent()))
        if (doc->monitorProperties() != nullptr)
            switch (doc->monitorProperties()->fixtureRigProps(fx->id()).laserClass)
            {
                case 1: return QLCPhysical::LaserClass1;
                case 2: return QLCPhysical::LaserClass2;
                case 3: return QLCPhysical::LaserClass3R;
                case 4: return QLCPhysical::LaserClass3B;
                case 5: return QLCPhysical::LaserClass4;
                default: break;
            }
    return QLCPhysical::NoLaserClass;
}
}

QLCPhysical::LaserClass FixtureRest::laserClass(const Fixture *fx)
{
    if (fx == nullptr)
        return QLCPhysical::NoLaserClass;
    const QLCPhysical::LaserClass unit = unitLaserClass(fx);
    if (QLCPhysical::isHazardousLaserClass(unit))
        return unit;
    QLCPhysical::LaserClass def = QLCPhysical::NoLaserClass;
    if (fx->fixtureMode() != nullptr)
        def = fx->fixtureMode()->physical().laserClass();
    else if (fx->fixtureDef() != nullptr)
        def = fx->fixtureDef()->physical().laserClass();
    if (QLCPhysical::isHazardousLaserClass(def))
        return def;
    if (def == QLCPhysical::NoLaserClass && isLaser(fx))
        return QLCPhysical::LaserClassUnknown;
    return unit != QLCPhysical::NoLaserClass ? unit : def;
}

HazardMarks FixtureRest::declaredHazard(const Fixture *fx)
{
    if (fx == nullptr)
        return HazardMarks();
    HazardMarks out = HazardMarks::declaredBy(fx->fixtureDef(), fx->fixtureMode());
    if (!out.isHazard() && QLCPhysical::isHazardousLaserClass(unitLaserClass(fx)))
        out.kind = HazardMarks::Running;
    return out;
}

int FixtureRest::declaredBehaviour(const Fixture *fx)
{
    switch (declaredHazard(fx).kind)
    {
        case HazardMarks::Burst:   return int(Fixture::HazardBurstBehaviour);
        case HazardMarks::Running: return int(Fixture::HazardRunningBehaviour);
        case HazardMarks::NoHazard:
        default:                   return -1;
    }
}

namespace
{
/** @p b, or what is declared when that is stricter: a Burst over a Running
 *  over anything that is no hazard. */
Fixture::Behaviour atLeast(int declared, Fixture::Behaviour b)
{
    if (declared < 0 || b == Fixture::HazardBurstBehaviour)
        return b;
    return Fixture::Behaviour(declared);
}
}

bool FixtureRest::behaviourRefused(const Fixture *fx)
{
    if (fx == nullptr || !fx->behaviourOverridden())
        return false;
    const Fixture::Behaviour set = Fixture::Behaviour(fx->behaviourSetting());
    return atLeast(declaredBehaviour(fx), set) != set;
}

bool FixtureRest::canCauseOutput(const Fixture *fx, quint32 channel, int value)
{
    if (fx == nullptr || !isHazard(fx))
        return false;
    const QLCChannel *ch = fx->channel(channel);
    return ch == nullptr || declaredHazard(fx).canCauseOutput(ch->name(), value);
}

uchar FixtureRest::hazardOffValue(const Fixture *fx, quint32 channel, bool *known)
{
    const QLCChannel *ch = fx != nullptr ? fx->channel(channel) : nullptr;
    if (ch == nullptr)
    {
        if (known != nullptr)
            *known = false;
        return 0;
    }
    return uchar(declaredHazard(fx).offValue(ch->name(), known));
}

namespace
{
Fixture::Behaviour guessUncached(const Fixture *fx);
}

Fixture::Behaviour FixtureRest::guessBehaviour(const Fixture *fx)
{
    if (fx == nullptr)
        return Fixture::LightBehaviour;
    const int kept = fx->cachedGuess();
    if (kept >= 0)
        return Fixture::Behaviour(kept);
    const Fixture::Behaviour b = guessUncached(fx);
    fx->setCachedGuess(int(b));
    return b;
}

namespace
{
/** From its name, its type and the plot */
Fixture::Behaviour guessFromName(const Fixture *fx)
{
    using namespace FixtureRest;
    // Scenery: the plot's word for it first, then what it is called.
    if (Scenery::isCurtainFixture(fx) || drivesScenery(fx))
        return Fixture::MachineryBehaviour;
    const QStringList names = wordsOf(fx);
    const QLCFixtureDef *def = fx->fixtureDef();
    const bool generic = def == nullptr || def->manufacturer() == KXMLFixtureGeneric;

    /* A light by its name or its definition ("Backdrop curtain wash", a
       moving head): never Machinery or a One-shot by name alone. A generic
       dimmer says nothing of what it feeds (a kabuki on a relay channel). */
    const bool lit = (!generic && fx->fixtureMode() != nullptr && fx->fixtureMode()->physical().emitsLight())
                     || hasWord(names, { "wash", "spot", "par", "pars", "light", "lights", "led", "lamp",
                                         "fresnel", "profile", "cyc", "strip", "beam", "flood", "pc" });
    if (!lit)
    {
        if (hasWord(names, { "kabuki" })
            || (hasWord(names, { "drop", "release" }) && hasWord(names, { "scrim", "curtain", "drape" })))
            return Fixture::OneShotBehaviour;
        if (hasWord(names, { "turntable", "revolve", "winch", "hoist", "scrim", "drape", "curtain" }))
            return Fixture::MachineryBehaviour;
    }

    // Something in the air, a flame or a gas: a hazard.
    if (def != nullptr && (def->type() == QLCFixtureDef::Hazer || def->type() == QLCFixtureDef::Smoke))
        return guessHazardKind(fx);
    if (QLCPhysical::isHazardousLaserClass(laserClass(fx)))
        return guessHazardKind(fx);
    // A special-effects maker's (MagicFX: confetti, CO2, flame), not its fan.
    if (def != nullptr && hasWord(tokensOf(def->manufacturer()), { "magicfx" })
        && def->type() != QLCFixtureDef::Fan)
        return guessHazardKind(fx);
    if (modelHas(fx, { "co2", "confetti", "streamer", "sparkular", "pyro" }))
        return guessHazardKind(fx);
    const bool silk = hasWord(names, { "silk" })
                      || (fx->fixtureMode() != nullptr
                          && fx->fixtureMode()->physical().emission() == QLCPhysical::FlameEmission);
    if (hasWord(names, { "co2", "confetti", "streamer", "streamers", "sparkular", "pyro", "pyrotechnic",
                         "pyrotechnics", "fog", "fogger", "foggers", "haze", "hazer", "hazers", "smoke",
                         "propane", "gas", "cannon", "cannons" })
        || hasPhrase(names, "cold", "spark") || hasPhrase(names, "spark", "machine")
        || (hasWord(names, { "flame", "flames", "flamethrower" }) && !silk && !flameIsAColour(names)))
        return guessHazardKind(fx);

    // A relay, house lights: a switch.
    const Fixture::OutputRules rules = fx->outputRules();
    if ((rules & Fixture::Switch) || (rules & Fixture::OnAtOpen) || hasWord(names, { "relay" }))
        return Fixture::SwitchBehaviour;
    return Fixture::LightBehaviour;
}

Fixture::Behaviour guessUncached(const Fixture *fx)
{
    const Fixture::Behaviour guess = guessFromName(fx);
    const int declared = FixtureRest::declaredBehaviour(fx);
    if (declared < 0)
        return guess;
    /* Its own marks say which kind it is. A laser class, or the other copy
       of the definition, only says it is at least a Running one: a Burst by
       its name stays the stricter Burst. */
    const bool marked = fx->fixtureDef() != nullptr && fx->fixtureDef()->hazardMarks().isHazard();
    return marked ? Fixture::Behaviour(declared) : atLeast(declared, guess);
}
}

Fixture::Behaviour FixtureRest::guessHazardKind(const Fixture *fx)
{
    if (fx == nullptr)
        return Fixture::HazardBurstBehaviour;
    /* A burst first: a CO2 jet is a "Smoke" definition (MagicFX's Eco2Jet),
       confetti an "Effect". */
    const QStringList names = wordsOf(fx);
    if (modelHas(fx, { "co2", "confetti", "flame", "spark", "pyro", "stadium", "streamer", "blaster", "cannon" })
        || hasWord(names, { "co2", "confetti", "flame", "flames", "sparkular", "pyro", "cannon", "streamer" }))
        return Fixture::HazardBurstBehaviour;
    // Something that runs: in the air (fog, haze), or a beam (a laser).
    const QLCFixtureDef *def = fx->fixtureDef();
    if (def != nullptr && (def->type() == QLCFixtureDef::Hazer || def->type() == QLCFixtureDef::Smoke
                           || def->type() == QLCFixtureDef::Laser))
        return Fixture::HazardRunningBehaviour;
    if (laserClass(fx) != QLCPhysical::NoLaserClass)
        return Fixture::HazardRunningBehaviour;
    if (hasWord(names, { "fog", "fogger", "haze", "hazer", "smoke", "laser", "lasers" })
        || modelHas(fx, { "fog", "haze", "smoke", "laser" }))
        return Fixture::HazardRunningBehaviour;
    // A flame, a CO2 jet, confetti, a spark machine, pyro -- or unknown:
    // the deadman, the stricter of the two.
    return Fixture::HazardBurstBehaviour;
}

Fixture::Behaviour FixtureRest::defaultBehaviour(const Fixture *fx)
{
    if (fx == nullptr)
        return Fixture::LightBehaviour;
    /* H3 (board Q407 C): the show's row for its type wins over what the
       definition says; with no row, the definition's default (the guess). */
    if (Doc *doc = qobject_cast<Doc *>(fx->parent()))
        if (const OutputRuleKeeper *k = doc->outputRuleKeeper())
        {
            OutputRuleKeeper::HazardType t;
            if (k->hazardTypeOf(fx, &t) && Fixture::isHazardBehaviour(t.kind))
                return atLeast(declaredBehaviour(fx), Fixture::Behaviour(t.kind));
        }
    return guessBehaviour(fx);
}

Fixture::Behaviour FixtureRest::behaviour(const Fixture *fx)
{
    if (fx == nullptr)
        return Fixture::LightBehaviour;
    /* The unit's own word first, then its type's row, then the definition's
       -- and never less than the definition declares: the unit can only be
       made more hazardous (owner, 2026-12-23). */
    const int set = fx->behaviourSetting();
    return set >= 0 ? atLeast(declaredBehaviour(fx), Fixture::Behaviour(set)) : defaultBehaviour(fx);
}

bool FixtureRest::isHazard(const Fixture *fx)
{
    return Fixture::isHazardBehaviour(int(behaviour(fx)));
}

bool FixtureRest::freezesOnStop(const Fixture *fx)
{
    if (fx == nullptr)
        return false;
    const Fixture::Behaviour b = behaviour(fx);
    return b == Fixture::MachineryBehaviour || b == Fixture::OneShotBehaviour
        || b == Fixture::SwitchBehaviour;
}

bool FixtureRest::holdsPosition(const Doc *doc, quint32 fixtureId, quint32 channel)
{
    const Fixture *fx = doc != nullptr ? doc->fixture(fixtureId) : nullptr;
    return fx != nullptr && holdsPosition(fx->channel(channel));
}

bool FixtureRest::holdsPositionAt(const Doc *doc, quint32 universeAddress)
{
    if (doc == nullptr)
        return false;
    const Fixture *fx = doc->fixture(doc->fixtureForAddress(universeAddress));
    if (fx == nullptr || universeAddress < fx->universeAddress())
        return false;
    return holdsPosition(fx->channel(universeAddress - fx->universeAddress()));
}

namespace
{
/** restValue() with whether @p fx is a hazard, and its marks, worked out once
 *  (a stop walks every channel of every fixture). */
uchar restValueOf(const Fixture *fx, quint32 channel, bool off, const HazardMarks &marks)
{
    const QLCChannel *ch = fx != nullptr ? fx->channel(channel) : nullptr;
    if (ch == nullptr)
        return 0;
    if (off && marks.isHazard())
        return uchar(marks.offValue(ch->name()));
    if (off || FixtureRest::isAtmosphereChannel(ch))
        return 0;
    return ch->defaultValue();
}

bool restsOff(const Fixture *fx)
{
    return FixtureRest::makesAtmosphere(fx) || FixtureRest::isLaser(fx) || FixtureRest::isHazard(fx);
}
}

uchar FixtureRest::restValue(const Fixture *fx, quint32 channel)
{
    const bool off = fx != nullptr && restsOff(fx);
    return restValueOf(fx, channel, off, off ? declaredHazard(fx) : HazardMarks());
}

int FixtureRest::putAllAtRest(Doc *doc)
{
    if (doc == nullptr)
        return 0;
    /* Not claimed: setChannelDefaultValue() takes each universe's frame
       lock, as a patch does, so a value lands between two frames. */
    const QList<Universe *> unis = doc->inputOutputMap()->universes();
    int written = 0;
    for (Fixture *fx : doc->fixtures())
    {
        if (fx == nullptr || !fx->isPatched())
            continue;
        // A curtain, a relay, a drop stays where it is: its rest is a move.
        if (freezesOnStop(fx))
            continue;
        const quint32 base = fx->universeAddress();
        const bool off = restsOff(fx);
        const HazardMarks marks = off ? declaredHazard(fx) : HazardMarks();
        for (quint32 i = 0; i < fx->channels(); ++i)
        {
            const quint32 abs = base + i;
            const int uni = int(abs >> 9);
            if (uni >= unis.size() || unis.at(uni) == nullptr)
                break;
            /* Pan and tilt stay where they are: a definition's default is
               usually 0, one end of travel, and a panic button must not
               swing every head across the stage. */
            if (holdsPosition(fx->channel(i)))
                continue;
            unis.at(uni)->setChannelDefaultValue(ushort(abs & 511), restValueOf(fx, i, off, marks));
            ++written;
        }
    }
    return written;
}

namespace
{
/** A fader still on its way out (a scene's fade out, a Fade and stop). */
bool anyFadingOut(Doc *doc)
{
    for (Universe *u : doc->inputOutputMap()->universes())
    {
        if (u == nullptr)
            continue;
        for (const QSharedPointer<GenericFader> &f : u->faders())
            if (!f.isNull() && f->isFadingOut())
                return true;
    }
    return false;
}

/** Something started since the stop: a function running with a source. One the
 *  stop asked to end has none, and is only waiting for the timer's next tick
 *  (on a busy machine that can be a while). */
bool anyStartedSince(Doc *doc)
{
    for (const Function *f : doc->functions())
        if (f != nullptr && f->isRunning() && !f->sources().isEmpty())
            return true;
    return false;
}

/** At rest again once the last fade out is over -- a fading fader still
 *  writes the value it is leaving -- unless a cue started in the meantime:
 *  it owns the stage again. Gives up after @p triesLeft looks. */
void restWhenFadedOut(Doc *doc, int triesLeft)
{
    QTimer::singleShot(4 * int(MasterTimer::tick()), doc, [doc, triesLeft]() {
        const bool running = doc->masterTimer()->runningFunctions() > 0;
        if (running && anyStartedSince(doc))
            return;
        if ((running || anyFadingOut(doc)) && triesLeft > 0)
        {
            restWhenFadedOut(doc, triesLeft - 1);
            return;
        }
        // Move in black still holds the next cue's colours and gobos until it
        // looks again: written after the rest, they stayed up.
        if (doc->programmer() != nullptr)
            doc->programmer()->letGoOfMoveInBlack();
        FixtureRest::putAllAtRest(doc);
    });
}
}

void FixtureRest::holdShowOnlyHeads(Doc *doc)
{
    if (doc == nullptr || doc->inputOutputMap() == nullptr)
        return;
    // The universes' own snapshot: safe from the thread a stop comes on.
    for (Universe *u : doc->inputOutputMap()->universesSnapshot())
        if (u != nullptr && u->showOnlyChannelCount() > 0)
            u->holdShowOnlyPositions();
}

void FixtureRest::stopAll(Doc *doc, int fadeMs)
{
    if (doc == nullptr)
        return;
    /* Q326: timed or at once, a Show-only head stays where it is -- held
       before anything stops, so a fade out fades its pan and tilt to where
       they are (nothing) while the rest fades to safe. */
    holdShowOnlyHeads(doc);
    // And every curtain where it is, mid-move too, before its cue lets go.
    if (OutputRuleKeeper *rules = doc->outputRuleKeeper())
        rules->holdStageMachinery();
    // A timeline this ends takes no look to hold.
    if (OutputRuleKeeper *rules = doc->outputRuleKeeper())
        rules->noteStopAll();
    // Design and Rehearsal: each cue list keeps its place, as with Stop.
    if (doc->showControl() != nullptr)
        doc->showControl()->keepPlaces();
    // What holds lights up with nothing playing goes with the rest, over the
    // same fade.
    letGoOfHolds(doc, uint(qMax(0, fadeMs)));
    MasterTimer *mt = doc->masterTimer();
    // Both return once every function has stopped; their faders may still
    // be fading out (a scene's own fade out, or this one).
    if (fadeMs <= 0)
        mt->stopAllFunctions();
    else
        mt->fadeAndStopAll(fadeMs);
    // Again: a timeline that ended by itself in between.
    letGoOfHolds(doc, uint(qMax(0, fadeMs)));
    // The Show Tree's cue in edit stays off too, until it is asked for.
    if (doc->showTree() != nullptr)
        doc->showTree()->holdForStop();
    // Said as Stop All's is: the Run tab offers the cue it stopped, and
    // timecode waits for a GO by hand.
    if (doc->showControl() != nullptr)
        doc->showControl()->noteFadedAndStopped();
    restAfterStop(doc);
}

void FixtureRest::letGoOfHolds(Doc *doc, uint fadeMs)
{
    if (doc == nullptr)
        return;
    if (doc->programmer() != nullptr)
        doc->programmer()->setHighlightActive(false, fadeMs);
    if (doc->lastLook() != nullptr)
        doc->lastLook()->keepOnly(doc->outputRuleKeeper() != nullptr
                                      ? doc->outputRuleKeeper()->stageMachineryHeldIds() : QSet<quint32>(),
                                  fadeMs);
}

void FixtureRest::restAfterStop(Doc *doc)
{
    if (doc == nullptr)
        return;
    /* At rest now: a fade out that has not started yet fades to the rest
       values (it fades an LTP channel to what is under it). And again once
       the fades are over, for one that had already started. Looked at for
       up to a minute and a half (a 60 s scene fade out). */
    putAllAtRest(doc);
    restWhenFadedOut(doc, 90000 / (4 * int(MasterTimer::tick())));
}
