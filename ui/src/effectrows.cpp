/*
  Q Light Controller Plus
  effectrows.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <memory>

#include "showtreecontroller.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "spreadlayer.h"
#include "effectpresetcache.h"
#include "measurementunits.h"
#include "effectdesigner.h"
#include "effectorigin.h"
#include "speedmasters.h"
#include "effectrows.h"
#include "effectrowsboard.h"
#include "effectruns.h"
#include "paletteops.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "freerotation.h"
#include "floorfollow.h"
#include "lightcatch.h"
#include "shadowcast.h"
#include "stagepoints.h"
#include "blocking.h"
#include "palettenaming.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
QString number(double v)
{
    if (std::fabs(v - std::round(v)) < 1e-6)
        return QString::number(qint64(std::round(v)));
    QString s = QString::number(v, 'f', std::fabs(v) < 1.0 ? 3 : 2);
    while (s.endsWith(QLatin1Char('0')))
        s.chop(1);
    return s;
}

bool same(double a, double b)
{
    return std::fabs(a - b) < 1e-4;
}

/* The script's Fire / Front and Behind switch (Fire Spread's "colours"),
   as the Look Editor finds it: empty when it has none. */
QString frontBehindParam(const QList<EffectScript::ParamDef> &defs)
{
    for (const EffectScript::ParamDef &pd : defs)
        if (pd.enumValues.size() == 2 && pd.enumValues.at(1) == QLatin1String("Front and Behind"))
            return pd.name;
    return QString();
}

/* What an effect calls its two colours: Front and Behind with that switch,
   else what its script says (effect.colourNames). */
QStringList colourNamesOf(const QLCPalette *p)
{
    if (p == nullptr)
        return QStringList();
    if (!frontBehindParam(EffectOrigin::scriptParams(p->scriptPath())).isEmpty())
        return { EffectRows::tr("Front"), EffectRows::tr("Behind") };
    return EffectOrigin::scriptColourNames(p->scriptPath());
}

/* The Aim look @p layer has here (null: none). */
const QLCPalette *aimOf(Doc *doc, const ResolvedLayer &layer)
{
    const ResolvedValue pos = layer.values.value(KeyPosition);
    const QLCPalette *aim = nullptr;
    for (quint32 pid : pos.look.none ? QList<quint32>() : pos.look.palettes)
        if (const QLCPalette *a = doc->palette(pid))
            if (a->type() == QLCPalette::Aim)
                aim = a;
    return aim;
}

/* Where an effect look is resolved on a cue: what setParam() and the rest
   work on. */
struct Here
{
    const CueList *list = nullptr;
    int at = -1;
    Target target;
    ResolvedLayer layer;
    ResolvedValue value;
    bool ok = false;
};

Here resolveHere(const ShowTreeByHand &st, quint32 cueId, quint32 layerId, const Target &target, const QString &key)
{
    Here h;
    h.list = st == nullptr ? nullptr : st->listOfCue(cueId);
    const Cue *cue = st == nullptr ? nullptr : st->cue(cueId);
    if (h.list == nullptr || cue == nullptr)
        return h;
    h.target = target;
    if (layerId != invalidId())
    {
        const Layer *l = cue->layer(layerId);
        if (l == nullptr)
            return h;
        h.target = l->target;
    }
    const QList<ResolvedCue> rcs = st->resolved(*h.list);
    h.at = h.list->indexOf(cueId);
    const ResolvedLayer *rl = h.at >= 0 && h.at < rcs.count() ? rcs.at(h.at).layer(h.target) : nullptr;
    if (rl == nullptr)
        return h;
    h.layer = *rl;
    if (!key.isEmpty())
    {
        if (!rl->values.contains(key))
            return h;
        h.value = rl->values.value(key);
    }
    h.ok = true;
    return h;
}

/* Set @a look where @a h is: the cue's own look when that is where it is
   set, else the layer (made here when it is only carried in). */
bool setLookHere(const ShowTreeByHand &st, quint32 cueId, quint32 layerId, const Here &h, const Look &look)
{
    if (h.value.origin == Origin::CueLook && h.value.fromCue == cueId && isEffectKey(look.key))
        return st->setCueLook(cueId, look);
    if (layerId != invalidId())
        return st->setLayerLook(cueId, layerId, look);
    return st->setTargetLook(cueId, h.target, look);
}

/* The attribute an effect of @a key drives, as the reach checks it. */
QString attributeOf(const QString &key)
{
    const QString kind = key.mid(KeyEffectPrefix.length());
    if (kind == QLatin1String("Position"))
        return KeyPosition;
    if (kind == QLatin1String("Color") || kind == QLatin1String("Matrix"))
        return KeyColour;
    if (kind == QLatin1String("Dimmer"))
        return KeyDimmer;
    if (kind == QLatin1String("Beam"))
        return key;                     // any of zoom, focus, frost, iris
    return QString();
}
}

QLCPalette *EffectRows::effectPalette(Doc *doc, const Look &look)
{
    if (doc == nullptr || look.none)
        return nullptr;
    for (quint32 pid : look.palettes)
        if (QLCPalette *p = doc->palette(pid))
            if (p->type() == QLCPalette::Effect)
                return p;
    return nullptr;
}

QString EffectRows::paramLabel(const EffectScript::ParamDef &def)
{
    return def.displayLabel();
}

QString EffectRows::valueText(const EffectScript::ParamDef &def, double value)
{
    if (!def.enumValues.isEmpty())
        return def.enumValues.value(qBound(0, int(std::lround(value)), int(def.enumValues.size()) - 1));
    if (def.unit == QLatin1String("cm"))  // units-ok: the script parameter's unit key; the value is shown through MeasurementUnits
        return MeasurementUnits::formatLength(value * 10.0, MeasurementUnits::preferredLength());
    if (def.unit == QLatin1String("cm/s"))  // units-ok: the script parameter's unit key; the value is shown through MeasurementUnits
        return MeasurementUnits::formatSpeed(value / 100.0);
    if (def.unit == QLatin1String("%"))
        return number(value) + QStringLiteral("%");
    if (def.unit == QString(QChar(0x00B0)))     // an angle
        return number(value) + QString(QChar(0x00B0));
    // A switch the script spells out: "Reverse direction (0=fwd, 1=rev)".
    static const QRegularExpression pair(QStringLiteral("(-?\\d+)\\s*=\\s*([A-Za-z][\\w-]*)"));
    if (same(value, std::round(value)))
    {
        QRegularExpressionMatchIterator it = pair.globalMatch(def.description);
        while (it.hasNext())
        {
            const QRegularExpressionMatch m = it.next();
            if (m.captured(1).toInt() == int(std::lround(value)))
                return m.captured(2);
        }
    }
    return number(value);
}

QString EffectRows::runsOnText(Doc *doc, const QString &key, const QList<Target> &targets,
                               const QStringList &fixtureTypes, bool shadow)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || targets.isEmpty())
        return QString();
    QStringList names;
    QList<quint32> fixtures, misses;
    const QString attr = attributeOf(key);
    // Free Spin runs on heads that turn endlessly, not on any pan/tilt.
    const bool spins = fixtureTypes.contains(QStringLiteral("freerotate"), Qt::CaseInsensitive);
    // Catch runs on what cannot point; the rest of the layer is what it catches.
    const bool fixed = fixtureTypes.contains(QStringLiteral("fixed"), Qt::CaseInsensitive);
    bool onlyMovers = true;
    for (const Target &t : targets)
    {
        names << st->targetLabel(t);
        for (quint32 f : st->targetFixtures(t))
            if (!fixtures.contains(f))
                fixtures << f;
        if (spins)
        {
            for (quint32 f : st->targetFixtures(t))
                if (!FreeRotation::canSpin(doc->fixture(f)) && !misses.contains(f))
                    misses << f;
        }
        else if (fixed)
        {
            const bool colour = attr == KeyColour;
            const QList<quint32> without = colour ? st->lookMisses(t, attr) : QList<quint32>();
            for (quint32 f : st->targetFixtures(t))
            {
                const Fixture *fxi = doc->fixture(f);
                if ((LightCatch::catches(fxi) && !without.contains(f)) || misses.contains(f))
                    continue;
                misses << f;
                onlyMovers = onlyMovers && fxi != nullptr && !FloorFollow::cannotPoint(fxi);
            }
        }
        else if (!attr.isEmpty())
            for (quint32 f : st->lookMisses(t, attr))
                if (!misses.contains(f))
                    misses << f;
    }
    int heads = 0;
    for (quint32 f : fixtures)
        if (const Fixture *fxi = doc->fixture(f))
            heads += qMax(1, fxi->heads());
    const int total = int(fixtures.count());
    QString count = heads > total ? tr("%1 fixtures, %2 heads").arg(total).arg(heads)
                                  : total == 1 ? tr("1 fixture") : tr("%1 fixtures").arg(total);
    QString on = names.join(QStringLiteral(" + "));
    if (!misses.isEmpty())
    {
        Target whole;
        for (const Target &t : targets)
        {
            whole.sets << t.sets;
            whole.groups << t.groups;
            whole.fixtures << t.fixtures;
        }
        QList<quint32> runs;
        for (quint32 f : fixtures)
            if (!misses.contains(f))
                runs << f;
        const bool one = misses.count() == 1;
        QString who = st->partLabel(whole, misses);
        if (who.isEmpty())
            who = one ? tr("the other one") : tr("the other %1").arg(misses.count());
        const QString some = runs.isEmpty() ? QString() : st->partLabel(whole, runs);
        /* A movement on lights that can't move: they stay in the look, so
           say that, not only what they lack. Only where moving is all it
           does; one that also fades or colours them still does that. */
        QString what;
        if (shadow)         // what can point is aimed by somebody else
            what = (one ? tr("%1 can point, so it is left alone") : tr("%1 can point, so they are left alone")).arg(who);
        else if (fixed)     // Catch: what can point is what it catches
            what = (onlyMovers ? tr("%1 can point: caught, not catching") : tr("not %1")).arg(who);
        else if (attr == KeyPosition && !spins && !runs.isEmpty())
        {
            bool moveOnly = true;
            for (const QString &type : fixtureTypes)
                for (const char *also : { "rgb", "rgbw", "color", "colorwheel", "dimmer", "strobe", "matrix" })
                    moveOnly = moveOnly && type.compare(QLatin1String(also), Qt::CaseInsensitive) != 0;
            what = moveOnly ? (one ? tr("%1 holds still and keeps the colour and level")
                                   : tr("%1 hold still and keep the colour and level")).arg(who)
                            : (one ? tr("%1 holds still") : tr("%1 hold still")).arg(who);
        }
        else
            what = QStringLiteral("%1 %2 %3").arg(who, one ? tr("has") : tr("have"),
                                                  spins ? tr("no free rotation")
                                                  : attr == KeyPosition ? tr("no pan/tilt")
                                                  : attr == KeyColour ? tr("no colour")
                                                  : isEffectKey(attr) ? tr("no beam")
                                                                      : tr("no %1").arg(keyLabel(attr).toLower()));
        if (some.isEmpty())
            count = tr("%1 of %2 fixtures (%3)").arg(runs.count()).arg(total).arg(what);
        else
        {
            on = some;
            count = runs.count() == 1 ? tr("1 fixture (%1)").arg(what)
                                      : tr("%1 fixtures (%2)").arg(runs.count()).arg(what);
        }
    }
    // Catch goes by the plot: a light with no place on it stays as if nothing came near.
    if (fixed && doc->monitorProperties() != nullptr)
    {
        Target loose;
        for (quint32 f : fixtures)
            if (!misses.contains(f) && !doc->monitorProperties()->containsFixture(f))
                loose.fixtures << f;
        if (!loose.fixtures.isEmpty() && shadow)
            count += loose.fixtures.count() == 1
                     ? tr(" · %1 is not on the plot, so it never throws the shadow").arg(st->targetLabel(loose))
                     : tr(" · %1 are not on the plot, so they never throw the shadow").arg(st->targetLabel(loose));
        else if (!loose.fixtures.isEmpty())
            count += loose.fixtures.count() == 1
                     ? tr(" · %1 is not on the plot, so it never catches").arg(st->targetLabel(loose))
                     : tr(" · %1 are not on the plot, so they never catch").arg(st->targetLabel(loose));
    }
    return QStringLiteral("%1 · %2").arg(on, count);
}

QHash<quint32, QString> EffectRows::followedTargets(Doc *doc, quint32 cueId)
{
    QHash<quint32, QString> out;
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || cueId == invalidId() || !st->resolvedCue(cueId, &rc))
        return out;
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
    {
        bool follows = false;
        for (auto it = rl.values.cbegin(); it != rl.values.cend() && !follows; ++it)
            for (quint32 pid : isEffectKey(it.key()) && !it->look.none ? it->look.palettes : QList<quint32>())
                if (const QLCPalette *p = doc->palette(pid))
                    follows = follows || p->isFollowSpotEffect();
        const QLCPalette *aim = follows ? aimOf(doc, rl) : nullptr;
        if (aim != nullptr && !out.contains(aim->stageTargetId()))
            out.insert(aim->stageTargetId(), rl.name.isEmpty() ? st->targetLabel(rl.target) : rl.name);
    }
    return out;
}

/** Under a follow spot: the effects of the cue that start from whoever it
 *  is on, "Ring (Step Bars)": they go where that person goes. */
static void onItsTargetRow(Doc *doc, const ResolvedLayer &layer, quint32 cueId, EffectRows::Row &r)
{
    r.id = QStringLiteral("goesAlong");
    r.label = EffectRows::tr("Goes with it");
    const ShowTreeByHand st = doc->showTree();
    const QLCPalette *aim = aimOf(doc, layer);
    const MonitorProperties *mp = doc->monitorProperties();
    const StageTarget *at = aim == nullptr || mp == nullptr ? nullptr : mp->stageTarget(aim->stageTargetId());
    QStringList names;
    ResolvedCue rc;
    if (at != nullptr && st->resolvedCue(cueId, &rc))
        for (const ResolvedLayer &rl : std::as_const(rc.layers))
        {
            const QLCPalette *a = aimOf(doc, rl);
            if (a == nullptr || a->stageTargetId() != at->id())
                continue;
            for (auto it = rl.values.cbegin(); it != rl.values.cend(); ++it)
                for (quint32 pid : isEffectKey(it.key()) && !it->look.none ? it->look.palettes : QList<quint32>())
                    if (const QLCPalette *p = doc->palette(pid))
                        if (EffectOrigin::scriptStartsFromTarget(p->scriptPath()))
                            names << EffectRows::tr("%1 on %2").arg(EffectOrigin::baseName(doc, p),
                                                                   rl.name.isEmpty() ? st->targetLabel(rl.target) : rl.name);
        }
    r.text = names.isEmpty() ? EffectRows::tr("— (no effect yet)") : names.join(QStringLiteral(", "));
    r.inherited = names.isEmpty();
    r.tip = at == nullptr
            ? EffectRows::tr("Effects that start from a point (Ring, Heartbeat, Fire Spread) can go with the person "
                             "this follow spot is on. Give the follow spot a target first.")
            : EffectRows::tr("The effects in this cue that start from %1, so they go where the follow spot goes. "
                             "To add one: put Ring, Heartbeat, Stomp or a spread on another layer and pick %1 in "
                             "its Starts From.").arg(at->name());
}

/** A row for the layer's Aim target, by its effect's own words (@p r's
 *  label and noTarget): the layer page picks one there ("startsFrom"). */
static void aimTargetRow(Doc *doc, const ResolvedLayer &layer, quint32 cueId, EffectRows::Row &r)
{
    r.id = QStringLiteral("startsFrom");
    const ResolvedValue pos = layer.values.value(KeyPosition);
    const QLCPalette *aim = aimOf(doc, layer);
    const MonitorProperties *mp = doc->monitorProperties();
    const StageTarget *at = aim == nullptr || mp == nullptr ? nullptr : mp->stageTarget(aim->stageTargetId());
    if (at != nullptr)
    {
        r.targetId = at->id();
        r.text = at->name();
        r.origin = pos.origin == Origin::Own ? QString() : EffectRows::tr("the layer's Aim");
    }
    else
    {
        r.text = r.noTarget;
        r.origin = EffectRows::tr("no Aim look");
    }
    r.inherited = !r.origin.isEmpty();
    // A follow spot is on them in this cue: it starts wherever they are.
    const QString spot = at == nullptr ? QString() : EffectRows::followedTargets(doc, cueId).value(at->id());
    if (!spot.isEmpty())
        r.origin += (r.origin.isEmpty() ? QString() : QStringLiteral(" · "))
                    + EffectRows::tr("moves with the follow spot (%1)").arg(spot);
}

/* The colour parts of light @p part, in words: "red and blue". */
static QString partText(int part)
{
    QStringList on;
    if (part & ShadowCast::Red)
        on << EffectRows::tr("red");
    if (part & ShadowCast::Green)
        on << EffectRows::tr("green");
    if (part & ShadowCast::Blue)
        on << EffectRows::tr("blue");
    return on.count() < 2 ? on.value(0) : EffectRows::tr("%1 and %2").arg(on.first(), on.last());
}

EffectRows::Row EffectRows::shadowMark(Doc *doc, const ResolvedLayer &layer, const QList<Target> &span,
                                       quint32 cueId, int what, double heightCm)
{
    Row r;
    r.id = QStringLiteral("mark");
    r.label = tr("Mark");
    r.tip = tr("Where to stand for a shadow that tall, the nearest place to where they stand now. Nearer to the "
               "light is taller, nearer to the cyc is shorter. It goes by the plot: where the lights, the cyc and "
               "the person are on it, and which way the lights point.");
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    MonitorProperties *mp = doc == nullptr ? nullptr : doc->monitorProperties();
    if (st == nullptr || mp == nullptr)
        return r;
    // Where everybody stands in this cue, whatever the plot shows now.
    const quint32 set = st->cueBlocking(cueId);
    BlockingScope scope(set == invalidId() ? mp->currentBlocking() : set);

    QList<quint32> fixtures;
    for (const Target &t : span.count() > 1 ? span : QList<Target>{ layer.target })
        for (quint32 f : st->targetFixtures(t))
            if (!fixtures.contains(f))
                fixtures << f;
    Row aim;
    aimTargetRow(doc, layer, invalidId(), aim);       // only who it is
    r.targetId = aim.targetId;
    const StageTarget *t = mp->stageTarget(r.targetId);
    const QString who = t == nullptr ? QString() : t->name();
    const QString them = who.isEmpty() ? tr("the person") : who;
    const ShadowCast::Person person = ShadowCast::personAt(mp, t);
    const float height = float(heightCm / 100.0);
    const ShadowCast::Plan plan = ShadowCast(doc).plan(fixtures, what, height, person);

    QStringList say;
    if (plan.there())
    {
        const Fixture *fx = doc->fixture(plan.lights.first().fixture);
        r.mark = plan.mark;
        const float off = std::hypot(plan.mark.x() - plan.lights.first().from.x(),
                                     plan.mark.y() - plan.lights.first().from.y());
        const bool on = plan.walk <= StagePoints::reach();
        r.canMove = person.there && !on;
        const QString where = tr("%1, %2 from %3").arg(StagePoints::placeText(mp, plan.mark, r.targetId),
                                                       ShadowCast::about(off),
                                                       fx == nullptr ? tr("the light") : fx->name());
        if (person.there && on)
            say << tr("%1 is on it: %2.").arg(them, where);
        else
            say << QStringLiteral("%1.").arg(where);
    }
    // How tall it is now, so a drag on the plot can be judged by it.
    const bool asked = plan.there() && !r.canMove;          // on the mark: as tall as asked
    if (person.there && !asked && plan.here.lands)
        say << tr("Where %1 stands now it is %2 tall.").arg(them, ShadowCast::about(plan.here.height));
    else if (person.there && !asked && !plan.lights.isEmpty() && plan.problem != ShadowCast::NoScreen)
        say << tr("Where %1 stands now there is none.").arg(them);
    if (t != nullptr && !person.there)
        say << tr("%1 is off stage in this cue.").arg(who);
    else if (t == nullptr && plan.problem != ShadowCast::NoLights && plan.problem != ShadowCast::NoScreen)
        say << tr("For someone %1 tall.").arg(ShadowCast::about(person.tall));
    say << ShadowCast::remarks(doc, plan, what, height, who);
    if (plan.lights.count() > 1)
    {
        QStringList parts;
        for (const ShadowCast::Light &l : plan.lights)
            if (const Fixture *fx = doc->fixture(l.fixture))
                parts << tr("%1 is %2").arg(fx->name(), partText(l.part));
        say << tr("%1.").arg(parts.join(QStringLiteral(", ")));
    }
    r.text = say.join(QLatin1Char(' '));
    return r;
}

QList<EffectRows::Row> EffectRows::rows(Doc *doc, const ResolvedLayer &layer, const QString &key,
                                        const ResolvedValue &v, const QString &carried,
                                        const QList<Target> &span, quint32 cueId)
{
    QList<Row> out;
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    const QLCPalette *p = effectPalette(doc, v.look);
    if (st == nullptr || p == nullptr)
        return out;
    const bool own = v.origin == Origin::Own;
    auto withCarried = [&carried](const QString &from) {
        if (carried.isEmpty())
            return from;
        return from.isEmpty() ? carried : QStringLiteral("%1 · %2").arg(from, carried);
    };

    // What it runs on: the groups, and how many of them can run it.
    {
        Row r;
        r.id = QStringLiteral("runsOn");
        r.label = tr("Runs on");
        QList<Target> targets;
        if (span.count() > 1)
            targets = span;
        else
            targets << layer.target;
        r.text = runsOnText(doc, key, targets, EffectOrigin::scriptFixtureTypes(p->scriptPath()),
                            EffectOrigin::scriptThrowsShadow(p->scriptPath()));
        QStringList contents;
        for (const Target &t : targets)
            contents << st->targetContents(t);
        r.tip = tr("The fixtures this effect drives here:\n%1").arg(contents.join(QLatin1Char('\n')));
        if (span.count() > 1)
            r.tip += QStringLiteral("\n") + tr("Set on the cue: one effect over these layers, in step.");
        out << r;
    }

    // What it moves.
    {
        Row r;
        r.id = QStringLiteral("moves");
        r.label = tr("Moves");
        const QString kind = key.mid(KeyEffectPrefix.length());
        r.text = kind == QLatin1String("Position") ? tr("Position (pan and tilt)")
                 : kind == QLatin1String("Color") ? tr("Colour")
                 : kind == QLatin1String("Matrix") ? tr("Colour, pixel by pixel")
                 : kind == QLatin1String("Dimmer") ? tr("Intensity")
                 : kind == QLatin1String("Beam") ? tr("Beam (zoom, focus, iris)") : QString();
        r.tip = tr("What changes on stage while this effect runs. The layer's own %1 is what it moves over.")
                .arg(kind == QLatin1String("Position") ? tr("position")
                     : kind == QLatin1String("Dimmer") ? tr("intensity") : tr("look"));
        if (!r.text.isEmpty())      // a script of no one kind: nothing to say
            out << r;
    }

    // Where it starts: a spread out from a point (Fire Spread) starts at
    // the look's Aim target, said and chosen here, not only in the help.
    if (EffectOrigin::scriptStartsFromTarget(p->scriptPath()))
    {
        Row r;
        r.label = tr("Starts from");
        r.noTarget = tr("Centre stage");
        aimTargetRow(doc, layer, cueId, r);
        r.tip = tr("The point it spreads out from: the head nearest it goes first. It is the layer's Aim look "
                   "(a target from Lighting Studio); with none it starts at centre stage. Pick a target here "
                   "and the layer is aimed there (heads with no pan/tilt only use it as the starting point). "
                   "A target that moves takes the effect along: pick the one a follow spot is on, and it starts "
                   "wherever that person is.");
        out << r;
    }
    // A follow spot: what goes along with whoever it is on.
    if (cueId != invalidId() && p->isFollowSpotEffect())
    {
        Row r;
        onItsTargetRow(doc, layer, cueId, r);
        out << r;
    }

    /* Two colours it has names for: a swatch each, the effect's own, else the
       layer's Colour. */
    auto twoColours = [&](const QStringList &colourNames, const QString &none) {
        Row r;
        r.id = QStringLiteral("frontBehind");
        r.colourNames = colourNames;
        for (quint32 pid : v.look.own)
            if (const QLCPalette *c = doc->palette(pid))
                if (c->type() == QLCPalette::Color && r.palettes.count() < 2)
                    r.palettes << pid;
        if (r.palettes.isEmpty())
        {
            const ResolvedValue col = layer.values.value(KeyColour);
            for (quint32 pid : col.look.none ? QList<quint32>() : col.look.palettes)
                if (const QLCPalette *c = doc->palette(pid))
                    if (c->type() == QLCPalette::Color && r.palettes.count() < 2)
                        r.palettes << pid;
            r.fromLayer = !r.palettes.isEmpty();
        }
        QStringList names;
        for (quint32 pid : r.palettes)
            names << doc->palette(pid)->name();
        r.text = names.isEmpty() ? none : names.join(QStringLiteral(" · "));
        if (r.fromLayer)
            r.origin = tr("the layer's Colour");
        r.inherited = !r.origin.isEmpty();
        return r;
    };

    // Its colours: its own, else the layer's Colour it plays in.
    const QString kind = key.mid(KeyEffectPrefix.length());
    if (const QStringList own2 = EffectOrigin::scriptColourNames(p->scriptPath()); own2.count() == 2)
    {
        Row r = twoColours(own2, tr("— (none: it plays white)"));
        r.label = tr("Colours");
        r.tip = tr("A colour of its own: it runs over whatever these lights are doing and leaves it as it was. "
                   "%1 is its colour, %2 the one it fades to behind. With none of its own it plays in the "
                   "layer's Colour, and that light is the effect: down where it is not. Click one to pick it.")
                .arg(own2.at(0), own2.at(1));
        out << r;
    }
    else if (!v.look.own.isEmpty() || kind == QLatin1String("Color") || kind == QLatin1String("Matrix"))
    {
        Row r;
        r.id = QStringLiteral("colours");
        r.label = tr("Colours");
        QStringList names;
        for (quint32 pid : v.look.own)
            if (const QLCPalette *c = doc->palette(pid))
                if (c->type() == QLCPalette::Color)
                    names << c->name();
        if (!names.isEmpty())
        {
            r.text = names.join(QStringLiteral(" + "));
            r.origin = withCarried(tr("its own"));
            r.inherited = !own;
            r.tip = tr("Colours that belong to this effect: they play inside it only (⋯ on the effect's row ▸ "
                       "Its Own Colour / Dimmer).");
        }
        else
        {
            const ResolvedValue col = layer.values.value(KeyColour);
            for (quint32 pid : col.look.none ? QList<quint32>() : col.look.palettes)
                if (const QLCPalette *c = doc->palette(pid))
                    names << c->name();
            r.text = names.isEmpty() ? tr("— (none: it plays white)") : names.join(QStringLiteral(" + "));
            r.origin = tr("the layer's Colour");
            r.inherited = true;
            r.tip = tr("The effect plays in the layer's Colour (colour 1, 2, … in order). Give it colours of its "
                       "own with ⋯ on the effect's row ▸ Its Own Colour / Dimmer.");
        }
        out << r;
    }

    // Where a change goes: a shared palette can change here only (it is
    // forked for this cue) or everywhere it plays; a fork can be folded
    // back into the palette it came from.
    const bool oneOff = st->isInlinePalette(p->id());
    if (!oneOff)
    {
        Row r;
        r.id = QStringLiteral("scope");
        r.label = tr("Changes");
        r.palettes << p->id();
        const QString uses = doc->paletteOps() == nullptr
                             ? QString() : PaletteOps::usageSummary(doc->paletteOps()->usage(p->id()));
        r.text = uses.isEmpty() ? tr("“%1”").arg(p->name()) : tr("“%1”, %2").arg(p->name(), uses);
        r.tip = tr("This cue: a change below is this cue's own (a copy of “%1” for this cue; the palette and "
                   "its other cues keep theirs). Everywhere: it changes “%1” itself, in every cue that plays it.")
                .arg(p->name());
        out << r;
    }
    else if (const quint32 src = forkSource(doc, p);
             src != QLCPalette::invalidId() && (own || v.origin == Origin::CueLook))
    {
        Row r;
        r.id = QStringLiteral("fork");
        r.label = tr("Forked from");
        r.palettes << src;
        const QLCPalette *sp = doc->palette(src);
        r.text = tr("“%1” · this cue's own settings").arg(sp->name());
        const QString uses = doc->paletteOps() == nullptr
                             ? QString() : PaletteOps::usageSummary(doc->paletteOps()->usage(src));
        r.tip = tr("A setting was changed here for this cue only, so it plays its own copy of “%1”. Fold back "
                   "puts these settings into “%1”%2 and this cue plays “%1” again. One undo step.")
                .arg(sp->name(), uses.isEmpty() ? QString() : tr(" (%1 play it)").arg(uses));
        out << r;
    }

    // Each of its settings, and where the value comes from.
    const QMap<QString, double> values = p->effectParamValues();
    EffectPresetCache::Preset preset;
    if (!p->effectPreset().isEmpty() && doc->effectScriptRunner() != nullptr)
        preset = doc->effectScriptRunner()->presetCache()->preset(p->effectPreset());
    const QString scriptName = EffectOrigin::baseName(doc, p);
    EffectScript::ParamDef cycleDef;
    const QString cycle = EffectOrigin::scriptCycleParam(p->scriptPath(), &cycleDef);
    const int speedMaster = int(values.value(QStringLiteral("__speedMaster"), SpeedMasters::Inherit));
    const bool perBeat = SpeedMasters::isMaster(speedMaster) || speedMaster == SpeedMasters::MainClock;
    const QString becomesOwn = oneOff && own
        ? tr("Change it here: it is this cue's own effect, so it changes here (and where this cue's value "
             "tracks on). One undo step.")
        : tr("Change it here and it becomes this cue's own: a one-off copy of “%1” for this cue -- the "
             "palette and its other cues keep theirs. One undo step. (Changes: Everywhere, above, changes "
             "the palette itself, in every cue.)").arg(p->name());
    const QList<EffectScript::ParamDef> defs = EffectOrigin::scriptParams(p->scriptPath());
    const QString switchParam = frontBehindParam(defs);
    const bool shadow = EffectOrigin::scriptThrowsShadow(p->scriptPath());
    int shadowWhat = 0;
    for (const EffectScript::ParamDef &pd : defs)
    {
        if (pd.name.startsWith(QLatin1String("__")) || pd.type == QLatin1String("path")
            || pd.type == QLatin1String("image"))
            continue;
        Row r;
        r.id = pd.name;
        r.label = paramLabel(pd);
        r.def = pd;
        if (pd.type == QLatin1String("text"))
        {
            const QString t = p->effectStringParams().contains(pd.name) ? p->effectStringParam(pd.name)
                                                                         : pd.defaultText;
            r.text = QStringLiteral("“%1”").arg(t);
            r.origin = withCarried(p->effectStringParams().contains(pd.name)
                                   ? (oneOff ? QString() : tr("from Effect “%1”").arg(p->name()))
                                   : tr("the script's default"));
            r.inherited = !r.origin.isEmpty();
            r.tip = pd.description;
            out << r;
            continue;
        }
        const bool set = values.contains(pd.name);
        const bool inPreset = preset.isValid() && preset.params.contains(pd.name);
        r.value = set ? values.value(pd.name) : inPreset ? preset.params.value(pd.name) : pd.defaultValue;
        r.text = valueText(pd, r.value);
        r.cycleRate = pd.name == cycle;
        if (perBeat && (pd.name == QLatin1String("speed") || pd.name == QLatin1String("rate")))
            r.text = tr("%1 per beat").arg(r.text);
        else if (pd.name == cycle && r.value > 0.0)
        {
            const double ownRate = values.value(QStringLiteral("__ownRate"), 1.0);
            r.text = tr("%1 · one cycle every %2 s").arg(r.text, number(1.0 / (r.value * qMax(0.0001, ownRate))));
        }
        const QString warning = pd.warning.isEmpty() ? QString()
            : pd.warningFor(doc->speedMasters()->perSecond(r.value, speedMaster,
                                                           values.value(QStringLiteral("__ownRate"), 1.0),
                                                           EffectRuns::resolve(values, false, false).runs));
        if (!warning.isEmpty())
            r.text = QStringLiteral("%1 · %2").arg(r.text, warning);
        QString from, why;
        if (inPreset && same(r.value, preset.params.value(pd.name)))
        {
            from = tr("the “%1” preset's").arg(preset.name);
            why = tr("As the “%1” preset sets it.").arg(preset.name);
        }
        else if (!set)
        {
            from = tr("the script's default");
            why = tr("Not set on this effect: %1's own default.").arg(scriptName.isEmpty() ? tr("the script")
                                                                                            : scriptName);
        }
        else if (!oneOff)
        {
            from = tr("from Effect “%1”").arg(p->name());
            why = tr("As the effect palette “%1” sets it: every cue using it plays this.").arg(p->name());
        }
        else
            why = own ? tr("This cue's own value.") : QString();
        r.origin = withCarried(from);
        r.inherited = !r.origin.isEmpty();
        if (!carried.isEmpty())
            why += QStringLiteral(" ") + tr("The effect is carried in (%1).").arg(carried);
        QString range;
        if (pd.enumValues.isEmpty() && pd.max > pd.min && pd.unit != QLatin1String("cm")  // units-ok: the script parameter's unit key; the value is shown through MeasurementUnits
            && pd.unit != QLatin1String("cm/s"))  // units-ok: the script parameter's unit key
            range = tr(" From %1 to %2.").arg(number(pd.min), number(pd.max));
        else if (pd.unit == QLatin1String("cm/s"))  // units-ok: the script parameter's unit key; shown through MeasurementUnits
            range = tr(" From %1 to %2.").arg(MeasurementUnits::formatSpeed(pd.min / 100.0),
                                              MeasurementUnits::formatSpeed(pd.max / 100.0));
        r.tip = QStringLiteral("%1.%2\n%3\n%4").arg(pd.description.isEmpty() ? pd.name : pd.description,
                                                    range, why.trimmed(), becomesOwn);
        // Decided by another of its settings (the Look Editor greys it the same).
        r.inactive = EffectScript::inactiveReason(defs, pd, values, &EffectRows::valueText);
        if (!r.inactive.isEmpty())
            r.tip = r.inactive + QStringLiteral("\n") + r.tip;
        r.editable = true;
        out << r;

        // Catch, following a person: who, right under that.
        if (pd.name == LightCatch::sourceKey() && EffectOrigin::scriptCatches(p->scriptPath())
            && int(std::lround(r.value)) == LightCatch::Person)
        {
            Row who;
            who.label = tr("Person");
            who.noTarget = tr("Nobody");
            aimTargetRow(doc, layer, cueId, who);
            who.tip = tr("Who the lights come up for: the layer's Aim look (a target from Lighting Studio, one a "
                         "follow spot moves too). With nobody picked nothing is caught. The lights here cannot "
                         "point, so picking one moves nothing.");
            out << who;
        }

        // Shadow: whose it is and where they have to stand, right under how
        // tall it should be.
        if (shadow && pd.name == ShadowCast::whatKey())
            shadowWhat = int(std::lround(r.value));
        if (shadow && pd.name == ShadowCast::heightKey())
        {
            Row who;
            who.label = tr("Person");
            who.noTarget = tr("Nobody");
            aimTargetRow(doc, layer, cueId, who);
            who.tip = tr("Whose shadow it is: the layer's Aim look (a target from Lighting Studio, one a follow "
                         "spot moves too). With nobody picked the mark is worked out for someone of a usual "
                         "height. The lights here cannot point, so picking one moves nothing.");
            out << who;
            if (cueId != invalidId())
                out << shadowMark(doc, layer, span, cueId, shadowWhat, r.value);
        }

        // Fire Spread's Front and Behind colours, right under its Colours
        // switch, whichever way it is set: no hunting for them.
        if (pd.name == switchParam)
        {
            Row fb = twoColours({ tr("Front"), tr("Behind") }, tr("— (none: plain Fire)"));
            fb.label = tr("Front / Behind");
            const bool on = r.value >= 0.5;
            fb.tip = (on ? QString() : tr("Colours is Fire now: picking a colour here puts it on Front and Behind. "))
                     + tr("Front: the colour the front snaps to as it reaches a head. Behind: the colour it "
                          "burns in after Front Width. They are the effect's own Colour looks, front first "
                          "(else the layer's Colour). Click one to pick it.");
            out << fb;
        }
    }

    // How it runs: Loop, Once, N times (the effect row's ⋯ ▸ Runs sets it).
    {
        bool oneShot = false, release = false;
        EffectOrigin::scriptRunDefaults(p->scriptPath(), &oneShot, &release);
        const EffectRuns::Settings s = EffectRuns::resolve(values, oneShot, release);
        Row r;
        r.id = QStringLiteral("runs");
        r.label = tr("Runs");
        r.text = s.loops() ? tr("Loop") : s.runs == 1 ? tr("Once") : tr("%1 times").arg(s.runs);
        if (!s.loops())
            r.text += QStringLiteral(" · ") + (s.release ? tr("then releases") : tr("then holds"));
        r.origin = withCarried(values.contains(EffectRuns::runsKey())
                               ? (oneOff ? QString() : tr("from Effect “%1”").arg(p->name()))
                               : tr("the script's default"));
        r.inherited = !r.origin.isEmpty();
        r.tip = tr("How it runs: click to choose Loop, Once or N times (the same as ⋯ on the effect's row ▸ Runs, "
                  "and the Look Editor's Timing tab).");
        out << r;
    }
    return out;
}

QLCPalette *EffectRows::playing(Doc *doc, quint32 cueId, quint32 layerId, const Target &target,
                                const QString &key)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || !isEffectKey(key))
        return nullptr;
    const Here h = resolveHere(st, cueId, layerId, target, key);
    return h.ok ? effectPalette(doc, h.value.look) : nullptr;
}

bool EffectRows::setParam(Doc *doc, quint32 cueId, quint32 layerId, const Target &target, const QString &key,
                          const QString &param, double value, bool clear, Scope scope, const QString &mergeKey)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || !isEffectKey(key) || param.isEmpty())
        return false;
    const Here h = resolveHere(st, cueId, layerId, target, key);
    if (!h.ok)
        return false;
    const ResolvedValue &v = h.value;
    QLCPalette *p = effectPalette(doc, v.look);
    if (p == nullptr)
        return false;
    EffectScript::ParamDef def;
    bool known = false;
    for (const EffectScript::ParamDef &pd : EffectOrigin::scriptParams(p->scriptPath()))
        if (pd.name == param)
        {
            def = pd;
            known = true;
        }
    if (!known)
        return false;
    if (!clear && def.max > def.min && def.enumValues.isEmpty())
        value = qBound(double(def.min), value, double(def.max));
    if (!def.enumValues.isEmpty())
        value = qBound(0, int(std::lround(value)), int(def.enumValues.size()) - 1);
    const bool has = p->effectParamValues().contains(param);
    if ((clear && !has) || (!clear && has && same(p->effectParamValues().value(param), value)))
        return false;
    if (!clear && !has)
    {
        // Not set on it: what it plays is its preset's, else the script's.
        double plays = def.defaultValue;
        if (!p->effectPreset().isEmpty() && doc->effectScriptRunner() != nullptr)
        {
            const EffectPresetCache::Preset preset
                = doc->effectScriptRunner()->presetCache()->preset(p->effectPreset());
            if (preset.isValid() && preset.params.contains(param))
                plays = preset.params.value(param);
        }
        if (same(plays, value))
            return false;
    }

    const QString label = tr("%1 of %2").arg(paramLabel(def), p->name());
    auto change = [param, value, clear](QLCPalette *pp) {
        if (clear)
            pp->removeEffectParamValue(param);
        else
            pp->setEffectParamValue(param, value);
    };
    // This cue's own one-off (on the layer, or the cue's look set here),
    // or Everywhere on a shared palette: in place.
    const bool here = v.origin == Origin::Own || (v.origin == Origin::CueLook && v.fromCue == cueId);
    // (Only tried: a copy, always. The palette is the show's.)
    const bool inPlace = !st->isReadingTry() && (st->isInlinePalette(p->id()) ? here : scope == Everywhere);
    if (inPlace)
    {
        const quint32 pid = p->id();
        auto apply = [doc, pid, change]() {
            if (QLCPalette *pp = doc->palette(pid))
                change(pp);
            if (doc->effectScriptRunner() != nullptr)
                doc->effectScriptRunner()->updateEffectParams(pid);
        };
        if (doc->paletteOps() != nullptr)
            return doc->paletteOps()->effectParamStep(label, { pid }, apply, mergeKey);
        apply();
        doc->setModified();
        return true;
    }

    // A shared palette, or carried in: a one-off copy for this cue, that
    // remembers the palette it came from (to fold back into it later).
    const QString where = QStringLiteral("%1 %2").arg(st->cueLabel(*h.list, h.at),
                                                      h.layer.name.isEmpty() ? st->targetLabel(h.target)
                                                                             : h.layer.name);
    // The effect, not a fork's whole name: "Fire Spread · 2.0.3 Lanterns".
    const QString sep = QStringLiteral(" · ");
    const QString effect = st->isInlinePalette(p->id()) && p->name().contains(sep)
                           ? p->name().section(sep, 0, 0) : p->name();
    st->beginBatch(label);
    const quint32 copyId = st->createInlinePalette(QLCPalette::Effect, QVariantList(),
                                                   QStringLiteral("%1 · %2").arg(effect, where.trimmed()));
    QLCPalette *copy = doc->palette(copyId);
    bool ok = copy != nullptr;
    if (ok)
    {
        EffectDesigner::copyEffect(p, copy);
        copy->setEffectForkOf(st->isInlinePalette(p->id()) ? p->effectForkOf() : p->id());
        change(copy);
        Look nl = v.look;
        nl.palettes[nl.palettes.indexOf(p->id())] = copyId;
        ok = setLookHere(st, cueId, layerId, h, nl);
    }
    st->endBatch(ok);
    if (!ok && copy != nullptr && doc->palette(copyId) != nullptr)
        doc->deletePalette(copyId);
    return ok;
}

quint32 EffectRows::paletteToChange(Doc *doc, quint32 cueId, quint32 layerId, const Target &target,
                                    const QString &key, Scope scope, bool *forked)
{
    if (forked != nullptr)
        *forked = false;
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || !isEffectKey(key))
        return QLCPalette::invalidId();
    const Here h = resolveHere(st, cueId, layerId, target, key);
    QLCPalette *p = h.ok ? effectPalette(doc, h.value.look) : nullptr;
    if (p == nullptr)
        return QLCPalette::invalidId();
    const bool here = h.value.origin == Origin::Own
                      || (h.value.origin == Origin::CueLook && h.value.fromCue == cueId);
    if (st->isInlinePalette(p->id()) ? here : scope == Everywhere)
        return p->id();
    // This cue's own copy, as setParam() makes it, with nothing changed yet.
    const QString where = QStringLiteral("%1 %2").arg(st->cueLabel(*h.list, h.at),
                                                      h.layer.name.isEmpty() ? st->targetLabel(h.target)
                                                                             : h.layer.name);
    const QString sep = QStringLiteral(" \u00b7 ");
    const QString effect = st->isInlinePalette(p->id()) && p->name().contains(sep)
                           ? p->name().section(sep, 0, 0) : p->name();
    st->beginBatch(tr("%1 for this cue").arg(effect));
    const quint32 copyId = st->createInlinePalette(QLCPalette::Effect, QVariantList(),
                                                   QStringLiteral("%1 · %2").arg(effect, where.trimmed()));
    QLCPalette *copy = doc->palette(copyId);
    bool ok = copy != nullptr;
    if (ok)
    {
        EffectDesigner::copyEffect(p, copy);
        copy->setEffectForkOf(st->isInlinePalette(p->id()) ? p->effectForkOf() : p->id());
        Look nl = h.value.look;
        nl.palettes[nl.palettes.indexOf(p->id())] = copyId;
        ok = setLookHere(st, cueId, layerId, h, nl);
    }
    st->endBatch(ok);
    if (!ok)
    {
        if (copy != nullptr && doc->palette(copyId) != nullptr)
            doc->deletePalette(copyId);
        return QLCPalette::invalidId();
    }
    if (forked != nullptr)
        *forked = true;
    return copyId;
}

quint32 EffectRows::forkSource(Doc *doc, const QLCPalette *p)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || p == nullptr || p->type() != QLCPalette::Effect || !st->isInlinePalette(p->id()))
        return QLCPalette::invalidId();
    const QLCPalette *src = doc->palette(p->effectForkOf());
    if (src == nullptr || src == p || src->type() != QLCPalette::Effect || st->isInlinePalette(src->id()))
        return QLCPalette::invalidId();
    return src->id();
}

QList<quint32> EffectRows::forksOf(Doc *doc, quint32 paletteId)
{
    QList<quint32> out;
    if (doc == nullptr || doc->palette(paletteId) == nullptr || doc->paletteOps() == nullptr)
        return out;
    for (const QLCPalette *p : doc->palettes())
        if (p->effectForkOf() == paletteId && forkSource(doc, p) == paletteId
            && !doc->paletteOps()->usage(p->id()).isEmpty())
            out << p->id();
    std::sort(out.begin(), out.end());
    return out;
}

bool EffectRows::canFoldBack(Doc *doc, quint32 cueId, quint32 layerId, const Target &target, const QString &key)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || !isEffectKey(key))
        return false;
    const Here h = resolveHere(st, cueId, layerId, target, key);
    if (!h.ok || !(h.value.origin == Origin::Own
                   || (h.value.origin == Origin::CueLook && h.value.fromCue == cueId)))
        return false;
    return forkSource(doc, effectPalette(doc, h.value.look)) != QLCPalette::invalidId();
}

bool EffectRows::foldBack(Doc *doc, quint32 cueId, quint32 layerId, const Target &target, const QString &key)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || !isEffectKey(key))
        return false;
    const Here h = resolveHere(st, cueId, layerId, target, key);
    if (!h.ok)
        return false;
    // Only where the fork is set: a cue it only tracks into would split.
    if (!(h.value.origin == Origin::Own || (h.value.origin == Origin::CueLook && h.value.fromCue == cueId)))
        return false;
    QLCPalette *fork = effectPalette(doc, h.value.look);
    const quint32 srcId = forkSource(doc, fork);
    QLCPalette *src = doc->palette(srcId);
    if (fork == nullptr || src == nullptr)
        return false;
    const quint32 forkId = fork->id();

    // The palette as it was and as it will be, for the step's undo / redo:
    // its settings are outside the tree, so they ride on the tree's step.
    std::shared_ptr<QLCPalette> before(new QLCPalette(QLCPalette::Effect));
    std::shared_ptr<QLCPalette> after(new QLCPalette(QLCPalette::Effect));
    EffectDesigner::copyEffect(src, before.get());
    EffectDesigner::copyEffect(fork, after.get());
    auto put = [doc, srcId](const QLCPalette *from) {
        if (QLCPalette *pp = doc->palette(srcId))
            EffectDesigner::copyEffect(from, pp);
        if (doc->effectScriptRunner() != nullptr)
            doc->effectScriptRunner()->updateEffectParams(srcId);
    };

    st->beginBatch(tr("Fold back into %1").arg(src->name()));
    put(after.get());
    st->noteChangeOutsideTree();
    Look nl = h.value.look;
    nl.palettes[nl.palettes.indexOf(forkId)] = srcId;
    const bool ok = setLookHere(st, cueId, layerId, h, nl);
    st->endBatch(ok);
    if (!ok)
    {
        put(before.get());
        return false;
    }
    st->attachToLastStep([put, before, after, doc](bool undone) {
        put(undone ? before.get() : after.get());
        doc->setModified();
    }, true);
    doc->setModified();
    return true;
}

bool EffectRows::setFrontBehind(Doc *doc, quint32 cueId, quint32 layerId, const Target &target,
                                const QString &key, int slot, const QColor &colour, Scope scope)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr || !isEffectKey(key) || slot < 0 || slot > 1 || !colour.isValid())
        return false;
    Here h = resolveHere(st, cueId, layerId, target, key);
    QLCPalette *p = h.ok ? effectPalette(doc, h.value.look) : nullptr;
    if (p == nullptr)
        return false;
    // On Front and Behind first (a colour on Fire would not show).
    const QString sw = frontBehindParam(EffectOrigin::scriptParams(p->scriptPath()));
    bool changed = false;
    const quint64 treeStamp = st->undoStamp();
    const quint64 paletteStamp = doc->paletteOps() == nullptr ? 0 : doc->paletteOps()->undoStamp();
    // This cue's own one-off, set here: switched in place, on the colour's
    // own step (one undo takes both back).
    const bool here = h.value.origin == Origin::Own
                      || (h.value.origin == Origin::CueLook && h.value.fromCue == cueId);
    QString switchHere;
    if (!sw.isEmpty() && p->effectParamValues().value(sw, 0.0) < 0.5 && st->isInlinePalette(p->id()) && here)
        switchHere = sw;
    else if (!sw.isEmpty() && p->effectParamValues().value(sw, 0.0) < 0.5)
    {
        // This cue's own, whatever the page's scope: only this cue gets the
        // colour, so the palette's other cues keep their Fire.
        Q_UNUSED(scope)
        changed = setParam(doc, cueId, layerId, target, key, sw, 1.0, false, ThisCue);
        h = resolveHere(st, cueId, layerId, target, key);
        if (!h.ok)
            return changed;
    }

    // The colours it plays now: its own, else the layer's (taken over).
    QList<quint32> colours, others;
    for (quint32 pid : h.value.look.own)
    {
        const QLCPalette *c = doc->palette(pid);
        if (c != nullptr && c->type() == QLCPalette::Color)
            colours << pid;
        else
            others << pid;
    }
    if (colours.isEmpty())
    {
        const ResolvedValue col = h.layer.values.value(KeyColour);
        for (quint32 pid : col.look.none ? QList<quint32>() : col.look.palettes)
            if (const QLCPalette *c = doc->palette(pid))
                if (c->type() == QLCPalette::Color)
                    colours << pid;
    }
    if (slot > colours.count())
        slot = colours.count();         // Behind with no Front: it is the front

    const QVariantList value = { QLCPalette::colorToString(colour, QColor(Qt::black)) };
    st->beginBatch(tr("%1 colour of the effect").arg(colourNamesOf(p).value(slot, tr("Front"))));
    const quint32 switchPid = p->id();
    const bool switchHad = p->effectParamValues().contains(switchHere);
    const double switchWas = p->effectParamValues().value(switchHere);
    auto putSwitch = [doc, switchPid, switchHere, switchHad, switchWas](bool on) {
        QLCPalette *pp = doc->palette(switchPid);
        if (pp == nullptr || switchHere.isEmpty())
            return;
        if (on)
            pp->setEffectParamValue(switchHere, 1.0);
        else if (switchHad)
            pp->setEffectParamValue(switchHere, switchWas);
        else
            pp->removeEffectParamValue(switchHere);
        if (doc->effectScriptRunner() != nullptr)
            doc->effectScriptRunner()->updateEffectParams(switchPid);
    };
    if (!switchHere.isEmpty())
    {
        putSwitch(true);
        st->noteChangeOutsideTree();
    }
    quint32 pid = st->findPalette(QLCPalette::Color, value, h.list->id);
    if (pid == QLCPalette::invalidId())
    {
        // A one-off, named as a picked colour is: "Red · 2.0.2 Ahhs Lanterns".
        const QString where = QStringLiteral("%1 %2").arg(st->cueLabel(*h.list, h.at),
                                                          h.layer.name.isEmpty() ? st->targetLabel(h.target)
                                                                                 : h.layer.name);
        pid = st->createInlinePalette(QLCPalette::Color, value, QStringLiteral("%1 · %2")
                                      .arg(PaletteNaming::colourName(colour), where.trimmed()));
    }
    bool ok = pid != QLCPalette::invalidId();
    if (ok)
    {
        if (slot < colours.count())
            colours[slot] = pid;
        else
            colours << pid;
        Look nl = h.value.look;
        nl.own = colours.mid(0, 2) + others;
        ok = setLookHere(st, cueId, layerId, h, nl);
    }
    st->endBatch(ok);
    if (!switchHere.isEmpty())
    {
        if (ok)
            st->attachToLastStep([putSwitch, doc](bool undone) {
                putSwitch(!undone);
                doc->setModified();
            }, true);
        else
            putSwitch(false);
        changed = ok;
    }
    // Switched by a fork (a tree step) and coloured: one undo step. (An
    // Everywhere switch is the palette's own step, before it.)
    const quint64 nowPalette = doc->paletteOps() == nullptr ? 0 : doc->paletteOps()->undoStamp();
    if (ok && changed && switchHere.isEmpty() && nowPalette == paletteStamp)
        st->groupStepsSince(treeStamp, slot == 0 ? tr("Front colour of the effect")
                                                 : tr("Behind colour of the effect"));
    return ok || changed;
}

bool EffectRows::setStartsFrom(Doc *doc, quint32 cueId, quint32 layerId, const Target &target,
                               quint32 stageTargetId)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (st == nullptr)
        return false;
    const Here h = resolveHere(st, cueId, layerId, target, QString());
    if (!h.ok)
        return false;
    Look look;
    if (stageTargetId != invalidId())
    {
        const quint32 aim = st->aimPaletteFor(stageTargetId);
        if (aim == QLCPalette::invalidId())
            return false;
        look = st->lookForPalette(aim);
    }
    else
    {
        look.key = KeyPosition;
        // An Aim carried in from an earlier cue is stopped here ("Off
        // here"); one set here is just taken away.
        const ResolvedValue pos = h.layer.values.value(KeyPosition);
        if (!h.layer.values.contains(KeyPosition) || pos.look.none)
            return false;
        // Only an Aim is a starting point: a pan/tilt look is left alone.
        bool aimed = false;
        for (quint32 pid : pos.look.palettes)
            if (const QLCPalette *a = doc->palette(pid))
                aimed = aimed || a->type() == QLCPalette::Aim;
        if (!aimed)
            return false;
        look.none = pos.origin != Origin::Own;
    }
    if (layerId != invalidId())
        return st->setLayerLook(cueId, layerId, look);
    return st->setTargetLook(cueId, h.target, look);
}

QList<BoardTransport::EffectSetting> EffectRowsBoard::settings(Doc *doc, quint32 cueId, quint32 layerId)
{
    QList<BoardTransport::EffectSetting> out;
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(cueId, &rc))
        return out;
    for (const ResolvedLayer &rl : rc.layers)
    {
        if (rl.layerId != layerId)
            continue;
        // The effects in the look stack's order (the layer page's), each one's settings in its order.
        QStringList keys;
        for (auto it = rl.values.constBegin(); it != rl.values.constEnd(); ++it)
            if (isEffectKey(it.key()) && !it.value().look.none)
                keys << it.key();
        std::stable_sort(keys.begin(), keys.end(), keyLessThan);
        for (const QString &key : std::as_const(keys))
        {
            const ResolvedValue &v = rl.values.value(key);
            const QList<Target> span = st->spanMembers(cueId, rl.target, key);
            for (const EffectRows::Row &r : EffectRows::rows(doc, rl, key, v, QString(), span))
            {
                if (!r.editable || !r.inactive.isEmpty())
                    continue;
                BoardTransport::EffectSetting s;
                s.key = key;
                s.param = r.id;
                s.label = r.label;
                s.text = r.text;
                s.min = r.def.min;
                s.max = r.def.max;
                s.value = r.value;
                s.choices = int(r.def.enumValues.size());
                // A rate's slow end gets the fader's travel (bench walk XB20).
                s.logScale = r.cycleRate && s.choices <= 1 && r.def.min >= 0.0 && r.def.max > 0.0;
                s.tracked = v.origin == Origin::Tracked || v.origin == Origin::Included;
                s.fromCue = v.fromCue;
                out << s;
            }
        }
        break;
    }
    return out;
}

bool EffectRowsBoard::set(Doc *doc, quint32 cueId, quint32 layerId, const QString &key,
                          const QString &param, double value)
{
    return EffectRows::setParam(doc, cueId, layerId, Target(), key, param, value, false, EffectRows::ThisCue,
                                QStringLiteral("board:%1:%2:%3:%4").arg(cueId).arg(layerId).arg(key, param));
}

namespace
{
/* One effect the board's jog can swap to: an engine script, or one of its
   presets (the Look Editor's effect list, its kind only). */
struct BoardChoice
{
    QString name;
    QString script;     ///< the script's name (EffectScriptCache)
    bool preset = false;
};

/* The layer's first effect (the look-stack order) on cue @a cueId. */
bool firstEffect(Doc *doc, quint32 cueId, quint32 layerId, Here *here, QLCPalette **palette)
{
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || layerId == invalidId() || !st->resolvedCue(cueId, &rc))
        return false;
    for (const ResolvedLayer &rl : rc.layers)
    {
        if (rl.layerId != layerId)
            continue;
        QStringList keys;
        for (auto it = rl.values.constBegin(); it != rl.values.constEnd(); ++it)
            if (isEffectKey(it.key()) && !it.value().look.none)
                keys << it.key();
        std::stable_sort(keys.begin(), keys.end(), keyLessThan);
        for (const QString &key : std::as_const(keys))
        {
            const Here h = resolveHere(st, cueId, layerId, Target(), key);
            QLCPalette *p = h.ok ? EffectRows::effectPalette(doc, h.value.look) : nullptr;
            if (p == nullptr)
                continue;
            *here = h;
            *palette = p;
            return true;
        }
        break;
    }
    return false;
}

QList<BoardChoice> boardChoices(Doc *doc, const QLCPalette *p, int *current)
{
    QList<BoardChoice> out;
    if (current != nullptr)
        *current = -1;
    EffectScriptRunner *runner = doc == nullptr ? nullptr : doc->effectScriptRunner();
    const ShowTreeByHand st = doc == nullptr ? nullptr : doc->showTree();
    if (runner == nullptr || st == nullptr || p == nullptr || !p->wledEffect().isEmpty() || p->scriptPath().isEmpty())
        return out;
    EffectScriptCache *scache = runner->cache();
    const QString kind = st->effectKind(p);
    QStringList scripts;
    for (const QString &n : scache->scriptNames())
    {
        const EffectScriptCache::ScriptMeta m = scache->scriptMeta(n);
        const QString k = EffectScriptCache::categoryForTypes(m.fixtureTypes);
        // Never the test patterns (Grid Probe...): a jog must not land a show on one.
        if (!m.hidden && EffectScriptCache::browserTab(m) != QLatin1String("Tests")
            && (k.isEmpty() ? QStringLiteral("Other") : k) == kind)
            scripts << n;
    }
    std::sort(scripts.begin(), scripts.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    QList<EffectPresetCache::Preset> presets = runner->presetCache()->presets();
    std::sort(presets.begin(), presets.end(), [](const EffectPresetCache::Preset &a, const EffectPresetCache::Preset &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    for (const QString &n : std::as_const(scripts))
    {
        const QString path = scache->scriptPath(n);
        const QString base = EffectScriptCache::portableName(path);
        BoardChoice c;
        c.name = n;
        c.script = n;
        if (current != nullptr && *current < 0 && p->effectPreset().isEmpty() && path == p->scriptPath())
            *current = int(out.size());
        out << c;
        for (const EffectPresetCache::Preset &pr : std::as_const(presets))
        {
            if (pr.script != base)
                continue;
            BoardChoice pc;
            pc.name = pr.name;
            pc.script = n;
            pc.preset = true;
            if (current != nullptr && *current < 0 && p->effectPreset() == pr.name)
                *current = int(out.size());
            out << pc;
        }
    }
    return out;
}

/* Palette @a p made to run @a c: as the Look Editor's effect list does it
   (LookEditor::slotEffectScriptChanged()): the settings both effects have
   carried over, a preset's own values winning, and what the look keeps
   time with and how it spreads kept. */
void stampChoice(Doc *doc, QLCPalette *p, const BoardChoice &c)
{
    EffectScriptRunner *runner = doc->effectScriptRunner();
    const QMap<QString, double> prevParams = p->effectParamValues();
    const QMap<QString, QString> prevStr = p->effectStringParams();
    const QString path = runner->cache()->scriptPath(c.script);
    p->setScriptPath(path);
    p->setEffectPreset(c.preset ? c.name : QString());
    p->setWledEffect(QString());
    p->clearEffectParamValues();
    EffectScript ns;
    if (!path.isEmpty() && ns.load(path))
        for (const EffectScript::ParamDef &d : ns.paramDefs())
        {
            bool have = prevParams.contains(d.name);
            double v = have ? prevParams.value(d.name) : 0.0;
            if (!have)
                for (const QString &a : d.aliases)
                    if (prevParams.contains(a))
                    {
                        v = prevParams.value(a);
                        have = true;
                        break;
                    }
            if (have)
            {
                if (!d.enumValues.isEmpty())
                    v = qBound(0.0, v, double(d.enumValues.size() - 1));
                else if (d.type != QLatin1String("path"))
                    v = qBound(double(d.min), v, double(d.max));
                p->setEffectParamValue(d.name, v);
            }
            if (prevStr.contains(d.name))
                p->setEffectStringParam(d.name, prevStr.value(d.name));
        }
    if (c.preset)
    {
        const EffectPresetCache::Preset pr = runner->presetCache()->preset(c.name);
        for (auto it = pr.params.constBegin(); it != pr.params.constEnd(); ++it)
            p->setEffectParamValue(it.key(), it.value());
        for (auto it = pr.strings.constBegin(); it != pr.strings.constEnd(); ++it)
            p->setEffectStringParam(it.key(), it.value());
    }
    for (auto it = prevParams.constBegin(); it != prevParams.constEnd(); ++it)
    {
        const bool lookLevel = it.key() == QLatin1String("__speedMaster") || it.key() == QLatin1String("__ownRate")
                               || it.key().startsWith(SpreadLayer::paramName(""));
        if (lookLevel && !p->effectParamValues().contains(it.key()))
            p->setEffectParamValue(it.key(), it.value());
    }
    p->clearEffectInputBindings();
}
}

QStringList EffectRowsBoard::choices(Doc *doc, quint32 cueId, quint32 layerId, int *current)
{
    QStringList out;
    if (current != nullptr)
        *current = -1;
    Here h;
    QLCPalette *p = nullptr;
    if (!firstEffect(doc, cueId, layerId, &h, &p))
        return out;
    for (const BoardChoice &c : boardChoices(doc, p, current))
        out << c.name;
    return out;
}

bool EffectRowsBoard::choose(Doc *doc, quint32 cueId, quint32 layerId, int index)
{
    Here h;
    QLCPalette *p = nullptr;
    if (!firstEffect(doc, cueId, layerId, &h, &p))
        return false;
    int current = -1;
    const QList<BoardChoice> all = boardChoices(doc, p, &current);
    if (index < 0 || index >= all.size() || index == current)
        return false;
    const BoardChoice &c = all.at(index);
    const ShowTreeByHand st = doc->showTree();
    /* Always a copy for this cue, so one Show Tree step undoes it whole
       (the script too), and the effect it was plays on wherever else it
       does; a one-off of this cue's own that is left unused goes. */
    const QString where = QStringLiteral("%1 %2").arg(st->cueLabel(*h.list, h.at),
                                                      h.layer.name.isEmpty() ? st->targetLabel(h.target)
                                                                             : h.layer.name);
    st->beginBatch(QCoreApplication::translate("EffectRowsBoard", "Effect: %1").arg(c.name));
    const quint32 copyId = st->createInlinePalette(QLCPalette::Effect, QVariantList(),
                                                   QStringLiteral("%1 · %2").arg(c.name, where.trimmed()));
    QLCPalette *copy = doc->palette(copyId);
    bool ok = copy != nullptr;
    if (ok)
    {
        EffectDesigner::copyEffect(p, copy);
        copy->setEffectForkOf(QLCPalette::invalidId());     // another effect: nothing to fold back into
        stampChoice(doc, copy, c);
        Look nl = h.value.look;
        nl.palettes[nl.palettes.indexOf(p->id())] = copyId;
        ok = setLookHere(st, cueId, layerId, h, nl);
    }
    st->endBatch(ok);
    if (!ok && copy != nullptr && doc->palette(copyId) != nullptr)
        doc->deletePalette(copyId);
    return ok;
}

QString EffectRowsBoard::effectName(Doc *doc, quint32 cueId, quint32 layerId)
{
    Here h;
    QLCPalette *p = nullptr;
    if (!firstEffect(doc, cueId, layerId, &h, &p))
        return QString();
    const QString sep = QStringLiteral(" · ");
    return doc->showTree()->isInlinePalette(p->id()) && p->name().contains(sep) ? p->name().section(sep, 0, 0)
                                                                                 : p->name();
}
