/*
  Q Light Controller Plus - qlcconsole
  lightkind.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QRegularExpression>
#include <QSet>

#include "showtreecontroller.h"
#include "selectionshape.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "lightkind.h"
#include "fixture.h"
#include "doc.h"

LightKind::Traits LightKind::traits(const Fixture *fixture)
{
    Traits t;
    for (quint32 i = 0; fixture != nullptr && i < fixture->channels(); ++i)
    {
        const QLCChannel *ch = fixture->channel(i);
        if (ch == nullptr)
            continue;
        const QLCChannel::Preset preset = ch->preset();
        const QString name = ch->name().toLower();
        switch (ch->group())
        {
            case QLCChannel::Pan:
            case QLCChannel::Tilt:   t.pan = true; break;
            case QLCChannel::Gobo:
            case QLCChannel::Prism:  t.gobo = true; break;
            case QLCChannel::Colour: t.colour = true; break;
            default: break;
        }
        if (preset == QLCChannel::ShutterIrisMinToMax || preset == QLCChannel::ShutterIrisMaxToMin
            || preset == QLCChannel::ShutterIrisFine || name.contains(QLatin1String("iris"))
            || name.contains(QLatin1String("prism")) || name.contains(QLatin1String("gobo")))
            t.gobo = true;
        if (preset == QLCChannel::BeamZoomSmallBig || preset == QLCChannel::BeamZoomBigSmall
            || preset == QLCChannel::BeamZoomFine || name.contains(QLatin1String("zoom")))
            t.zoom = true;
        if (preset >= QLCChannel::IntensityRed && preset <= QLCChannel::IntensityHueFine)
            t.rgb = t.colour = true;
        // An older definition, or one made by hand: the colour, no preset.
        else if (ch->group() == QLCChannel::Intensity && ch->colour() != QLCChannel::NoColour)
            t.rgb = t.colour = true;
    }
    return t;
}

LightKind::Kind LightKind::named(const QString &text)
{
    static const QRegularExpression wash(QStringLiteral("(?<![a-z])wash(es)?(?![a-z])"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression spot(QStringLiteral("(?<![a-z])spots?(?![a-z])"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression beam(QStringLiteral("(?<![a-z])beams?(?![a-z])"),
                                         QRegularExpression::CaseInsensitiveOption);
    const bool w = text.contains(wash), s = text.contains(spot), b = text.contains(beam);
    if (int(w) + int(s) + int(b) != 1)
        return Other;
    return w ? Wash : s ? Spot : Beam;
}

LightKind::Kind LightKind::of(const Fixture *fixture)
{
    if (fixture == nullptr)
        return Other;
    switch (fixture->stageLook())
    {
        case Fixture::FollowspotLook:
        case Fixture::MovingSpotLook:
        case Fixture::EllipsoidalLook:      return Spot;
        case Fixture::MovingRoundWashLook:
        case Fixture::MovingSquareWashLook:
        case Fixture::SquareWashLook:
        case Fixture::BarWashLook:
        case Fixture::UplightWashLook:
        case Fixture::ParCanLook:
        case Fixture::FresnelLook:
        case Fixture::LedParLook:           return Wash;
        case Fixture::CycStripLook:         return Bar;
        case Fixture::LanternLook:
        case Fixture::StaffLook:            return Practical;
        case Fixture::StrobeLook:           return Strobe;
        case Fixture::LaserLook:            return Laser;
        case Fixture::CurtainLook:          return Other;
        case Fixture::AutoLook:             break;
    }
    if (fixture->fixtureDef() == nullptr)
        return Dimmer;
    switch (fixture->type())
    {
        case QLCFixtureDef::Laser:        return Laser;
        case QLCFixtureDef::Strobe:       return Strobe;
        case QLCFixtureDef::LEDBarBeams:
        case QLCFixtureDef::LEDBarPixels: return Bar;
        case QLCFixtureDef::Dimmer:       return Dimmer;
        case QLCFixtureDef::Scanner:      return Spot;
        case QLCFixtureDef::ColorChanger:
        case QLCFixtureDef::MovingHead:
        case QLCFixtureDef::Other:        break;
        default:                          return Other;     // a hazer, a fan
    }
    const Traits t = traits(fixture);
    const Kind called = named(fixture->fixtureDef()->model());
    if (t.pan)
    {
        if (t.gobo)
            return called == Beam ? Beam : Spot;
        if (called != Other)
            return called;
        return t.zoom || t.rgb ? Wash : MovingHead;
    }
    if (called == Beam)
        return Beam;
    if (fixture->type() == QLCFixtureDef::ColorChanger)
        return Wash;
    return called;
}

QString LightKind::name(Kind kind, int count)
{
    const bool one = count == 1;
    switch (kind)
    {
        case Wash:       return one ? tr("wash") : tr("washes");
        case Spot:       return one ? tr("spot") : tr("spots");
        case Beam:       return one ? tr("beam") : tr("beams");
        case MovingHead: return one ? tr("moving head") : tr("moving heads");
        case Bar:        return one ? tr("LED bar") : tr("LED bars");
        case Strobe:     return one ? tr("strobe") : tr("strobes");
        case Laser:      return one ? tr("laser") : tr("lasers");
        case Dimmer:     return one ? tr("dimmer") : tr("dimmers");
        case Practical:  return one ? tr("practical") : tr("practicals");
        case Other:      break;
    }
    return one ? tr("other fixture") : tr("other fixtures");
}

QMap<LightKind::Kind, int> LightKind::count(const Doc *doc, const QList<quint32> &fixtures)
{
    QMap<Kind, int> out;
    for (quint32 id : fixtures)
        if (const Fixture *fx = doc->fixture(id))
            ++out[of(fx)];
    return out;
}

QString LightKind::text(const QMap<Kind, int> &counts)
{
    QStringList out;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        out << QStringLiteral("%1 %2").arg(it.value()).arg(name(it.key(), it.value()));
    return out.join(QStringLiteral(", "));
}

namespace
{
/** What a target is called in the command line, each part: its sets, its
 *  groups (with the folder where two have the name), its fixtures. */
QStringList partNames(const Doc *doc, const ShowTree::Target &target)
{
    QStringList out;
    for (quint32 id : target.sets)
        if (const ShowTree::GroupSet *set = doc->showTree()->groupSet(id))
            out << set->name;
    for (quint32 id : target.groups)
    {
        const FixtureGroup *group = doc->fixtureGroup(id);
        if (group == nullptr)
            continue;
        bool first = true;
        for (const FixtureGroup *g : doc->fixtureGroups())
            if (g->name().compare(group->name(), Qt::CaseInsensitive) == 0)
            {
                first = g == group;         // the name alone is the first one's
                break;
            }
        QString name = group->name();
        if (!first && !group->path().isEmpty())
            name = group->path() + (group->path().endsWith(QLatin1Char('/')) ? QString() : QStringLiteral("/")) + name;
        out << name;
    }
    for (quint32 id : target.fixtures)
        if (const Fixture *fx = doc->fixture(id))
            out << fx->name();
    return out;
}

/** Whether the command line reads @a name as cue @a cue's layer of that
 *  name: no group, set, plot group or fixture has it, nor another layer. */
bool namesOneLayer(const Doc *doc, const ShowTree::Cue &cue, const QString &name)
{
    auto same = [&name](const QString &other) { return other.trimmed().compare(name.trimmed(), Qt::CaseInsensitive) == 0; };
    int layers = 0;
    for (const ShowTree::Layer &l : cue.layers)
        layers += same(l.name) ? 1 : 0;
    if (layers != 1)
        return false;
    for (const FixtureGroup *g : doc->fixtureGroups())
        if (same(g->name()))
            return false;
    for (const ShowTree::GroupSet &s : doc->showTree()->groupSets())
        if (same(s.name))
            return false;
    for (const Fixture *fx : doc->fixtures())
        if (same(fx->name()))
            return false;
    return true;
}
}

QStringList LightKind::targetNames(const Doc *doc, const QList<quint32> &lights)
{
    const SelectionShape shape = SelectionShape::resolve(doc, lights);
    return partNames(doc, ShowTree::Target { shape.groups, shape.fixtures, {} });
}

QList<LightKind::Layer> LightKind::cueLayers(const Doc *doc, quint32 cueId)
{
    QList<Layer> out;
    ShowTreeController *st = doc->showTree();
    const ShowTree::Cue *cue = st != nullptr ? st->cue(cueId) : nullptr;
    ShowTree::ResolvedCue resolved;
    if (cue == nullptr || !st->resolvedCue(cueId, &resolved))
        return out;
    for (const ShowTree::ResolvedLayer &r : resolved.layers)
    {
        if (r.isDark())
            continue;
        Layer layer;
        layer.id = r.layerId;
        layer.own = r.own;
        layer.fromCue = r.fromCue;
        layer.contents = st->targetLabel(r.target);
        layer.label = r.name.isEmpty() ? layer.contents : r.name;
        for (const ShowTree::Look &look : r.playedLooks())
        {
            QStringList values;
            for (quint32 id : look.palettes)
                if (const QLCPalette *p = doc->palette(id))
                    values << p->name();
            if (!look.value.isEmpty())
                values << look.value;
            const QString key = ShowTree::keyLabel(look.key), what = values.join(QStringLiteral(" + "));
            // "Dimmer 50%" says what it is by itself.
            layer.looks << (what.startsWith(key, Qt::CaseInsensitive) ? what : QStringLiteral("%1 %2").arg(key, what).trimmed());
        }
        if (r.target.isOpaque())
        {
            out << layer;
            continue;
        }
        const QStringList names = partNames(doc, r.target);
        layer.targets = r.own && !r.name.isEmpty() && namesOneLayer(doc, *cue, r.name) ? QStringList(r.name) : names;
        layer.fixtures = st->targetFixtures(r.target);
        layer.lights = count(doc, layer.fixtures);

        // What it is called says what the LD means by it; with nothing said,
        // what its lights are.
        layer.kind = named(r.name);
        if (layer.kind == Other && !names.isEmpty())
        {
            layer.kind = named(names.first());
            for (const QString &n : names)
                if (named(n) != layer.kind)
                    layer.kind = Other;
        }
        if (layer.kind == Other && layer.lights.count() == 1)
            layer.kind = layer.lights.firstKey();
        else if (layer.kind == Other)
        {
            // Mixed: its groups of one kind, and the lights of the others.
            auto add = [&layer](Kind kind, const QString &name) {
                if (!layer.parts[kind].contains(name))
                    layer.parts[kind] << name;
            };
            QList<quint32> loose = r.target.fixtures;
            for (quint32 id : r.target.sets)
                for (quint32 fx : st->targetFixtures(ShowTree::Target { {}, {}, { id } }))
                    loose << fx;
            for (quint32 id : r.target.groups)
            {
                const FixtureGroup *group = doc->fixtureGroup(id);
                if (group == nullptr)
                    continue;
                const QMap<Kind, int> kinds = count(doc, group->fixtureList());
                const Kind said = named(group->name());
                if (said != Other || kinds.count() == 1)
                    add(said != Other ? said : kinds.firstKey(), partNames(doc, ShowTree::Target { { id }, {}, {} }).value(0));
                else
                    loose << group->fixtureList();
            }
            for (quint32 id : loose)
                if (const Fixture *fx = doc->fixture(id))
                    add(of(fx), fx->name());
        }
        out << layer;
    }
    return out;
}
