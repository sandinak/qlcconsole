/*
  Q Light Controller Plus
  shadowcast.cpp

  Copyright (C) Branson Matheson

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

#include <QtMath>
#include <algorithm>
#include <cmath>

#include "shadowcast.h"
#include "monitorproperties.h"
#include "measurementunits.h"
#include "stagetarget.h"
#include "lightcatch.h"
#include "righeads.h"
#include "fixture.h"
#include "doc.h"

/** A beam is lit a little past its beam angle: that is where it is at half
 *  its middle, not where it stops. */
static const float kField = 1.25f;
/** A light with no lens declared: a wash, as the rig view draws one (degrees). */
static const double kNoLens = 40.0;
/** A light whose beam misses the mark is used only when no other covers it. */
static const float kMisses = 100.0f;
/** Of two that ask for the same walk, the one nearer to them (it is in front
 *  of them, so is the shadow): metres of walk a metre. */
static const float kNearer = 0.2f;
/** From the middle of a head to a shoulder (metres). */
static const float kShoulder = 0.25f;

QString ShadowCast::whatKey()   { return QStringLiteral("what"); }
QString ShadowCast::heightKey() { return QStringLiteral("height"); }

bool ShadowCast::casts(const Fixture *fx)
{
    return LightCatch::catches(fx) && !RigHeads::isLinear(fx);
}

bool ShadowCast::mixes(const Fixture *fx)
{
    return fx != nullptr && (fx->rgbChannels(0).size() >= 3 || fx->cmyChannels(0).size() >= 3);
}

ShadowCast::Person ShadowCast::personAt(const MonitorProperties *mp, const StageTarget *t)
{
    Person p;
    p.tall = StageTarget::defaultPersonHeight();
    if (mp == nullptr)
        return p;
    if (t == nullptr)
    {
        p.feet = mp->stageCentre();
        p.feet.setZ(mp->platformHeightAt(p.feet.x(), p.feet.y()));
        return p;
    }
    p.there = mp->targetOnStage(t);
    p.feet = mp->holderFeet(t);
    if (t->kind() == StageTarget::Kind::Person)
        p.tall = mp->targetFigureHeight(t);
    return p;
}

int ShadowCast::Plan::partOf(quint32 fid) const
{
    for (const Light &l : lights)
        if (l.fixture == fid)
            return l.part;
    return Dark;
}

ShadowCast::ShadowCast(Doc *doc)
    : m_doc(doc)
    , m_mp(doc != nullptr ? doc->monitorProperties() : nullptr)
{
    if (m_mp == nullptr)
        return;
    // Curtains where their fixtures have them now.
    const BeamOcclusion::Poses poses = BeamOcclusion::livePoses(doc, m_mp);
    m_sight = m_mp->occlusionModel(poses);
    for (const Scenery *sc : m_mp->sceneries())
    {
        const Scenery::Pose pose = poses.value(sc->id(), sc->staticPose());
        float lo = 1e9f, hi = -1e9f;
        for (const Scenery::Piece &pc : sc->pieces(pose))
        {
            lo = qMin(lo, pc.z0);
            hi = qMax(hi, pc.z1);
        }
        if (hi > lo)
            m_sheets << Sheet{ sc->id(), sc->kind(), lo, hi, Scenery::RayTarget(*sc, 16, &pose) };
    }
}

bool ShadowCast::source(quint32 fid, Source &s) const
{
    const Fixture *fx = m_doc->fixture(fid);
    if (!casts(fx) || !m_mp->containsFixture(fid))
        return false;
    s.fixture = fid;
    s.from = RigHeads::fixtureCentre(m_doc, fid);
    /* Standing loose on a deck it has a direction (out of the deck's middle)
       that nobody chose. Pointed by hand, by its face or by how it hangs. */
    const FixtureRigProps rp = m_mp->fixtureRigProps(fid);
    QVector3D aimed;
    s.pointed = (rp.fixedAimDirection(aimed) || rp.studioFaceChosen || rp.trussId != Truss::invalidId())
                && RigHeads::fixedThrow(m_doc, fid, s.dir);
    const double deg = RigHeads::beamAngle(fx, QByteArray());
    s.half = float(qMin(deg > 0.0 ? deg : kNoLens, 150.0) * 0.5) * kField;
    s.mounts = BeamOcclusion::ownMounts(m_mp, fid);
    return true;
}

/** What a shadow is looked for on. A leg or a border is in the way of one:
 *  too narrow, or over their heads. */
static bool isScreen(int kind)
{
    return kind != Scenery::Leg && kind != Scenery::Border && kind != Scenery::Proscenium;
}

/** Whether the house sees light that arrives on this side of it: the front
 *  of anything, and the back of a cyc or a scrim, which light comes through. */
static bool houseSees(int kind, const QVector3D &normal)
{
    return kind == Scenery::Cyclorama || kind == Scenery::Scrim || normal.y() > -0.2f;
}

ShadowCast::Landing ShadowCast::land(const QVector3D &from, const QVector3D &head) const
{
    Landing out;
    const QVector3D ray = head - from;
    const float level = std::hypot(ray.x(), ray.y());
    if (level < 1e-3f)
        return out;
    const QVector3D dir = ray.normalized();
    const Sheet *on = nullptr;
    double nearest = 1e9;
    QVector3D normal;
    for (const Sheet &sh : m_sheets)
    {
        double t = 0.0;
        QVector3D n;
        if (sh.target.hit(head, dir, t, nearest, &n) && t < nearest)
        {
            nearest = t;
            normal = n;
            on = &sh;
        }
    }
    if (on != nullptr)
    {
        out.at = head + dir * float(nearest);
        out.lands = isScreen(on->kind) && houseSees(on->kind, normal)
                    && out.at.z() > m_mp->platformHeightAt(out.at.x(), out.at.y());
    }
    else
    {
        // Over the top of all of it: the tallest it goes over.
        const QVector3D plan(ray.x() / level, ray.y() / level, 0.0f);
        for (const Sheet &sh : m_sheets)
        {
            if (!isScreen(sh.kind) || (on != nullptr && sh.top <= on->top))
                continue;
            double t = 0.0;
            QVector3D n;
            const QVector3D at(head.x(), head.y(), sh.top - 0.05f);
            if (!sh.target.hit(at, plan, t, 1e9, &n) || !houseSees(sh.kind, n))
                continue;
            const float high = head.z() + ray.z() / level * float(t);
            if (high <= sh.top)
                continue;
            on = &sh;
            out.at = head + plan * float(t);
            out.at.setZ(high);
        }
        out.lands = out.overTop = on != nullptr;
    }
    if (on != nullptr)
    {
        out.height = out.at.z();
        out.screen = on->id;
        out.screenTop = on->top;
    }
    return out;
}

bool ShadowCast::clear(const Source &s, const QVector3D &head, const Landing &on) const
{
    if (m_sight.isNull() || m_sight->isEmpty())
        return true;
    // The head, not the hair: a segment that ends on nothing.
    if (m_sight->segment(s.from, head, s.mounts).blocked)
        return false;
    const BeamOcclusion::Hit past = m_sight->segment(head, on.at);
    return !past.blocked || past.id == on.screen;
}

void ShadowCast::aimAt(const Source &s, const QVector3D &head, Aim &aim, float &tilt)
{
    tilt = 0.0f;
    if (!s.pointed)
    {
        aim = Unpointed;
        return;
    }
    const QVector3D to = (head - s.from).normalized();
    const float off = qRadiansToDegrees(std::acos(qBound(-1.0f, QVector3D::dotProduct(to, s.dir), 1.0f)));
    if (off <= s.half)
    {
        aim = Covers;
        return;
    }
    /* Pointed at them but too low, when raising it on its yoke is enough. */
    const float flat = std::hypot(s.dir.x(), s.dir.y());
    const float up = qRadiansToDegrees(std::asin(qBound(-1.0f, to.z(), 1.0f))
                                       - std::asin(qBound(-1.0f, s.dir.z(), 1.0f)));
    const float side = flat < 0.17f ? 180.0f
        : qRadiansToDegrees(std::acos(qBound(-1.0f, (s.dir.x() * to.x() + s.dir.y() * to.y())
                                             / (flat * qMax(1e-4f, std::hypot(to.x(), to.y()))), 1.0f)));
    aim = (up > 0.0f && side <= s.half) ? Short : Away;
    if (aim == Short)
        tilt = off - s.half;
}

double ShadowCast::reach(const Sheet &sheet, const QVector3D &from, const QVector3D &dir, float z)
{
    const float in = qMin(0.05f, (sheet.top - sheet.bottom) * 0.5f);
    const QVector3D at(from.x(), from.y(), qBound(sheet.bottom + in, z, sheet.top - in));
    double t = 0.0;
    return sheet.target.hit(at, dir, t) ? t : -1.0;
}

/** Of two reasons, the one that says more: the light that came nearest. */
static bool nearerMiss(ShadowCast::Problem a, ShadowCast::Problem b)
{
    return int(a) > int(b);
}

ShadowCast::Try ShadowCast::along(const Source &s, double angle, float height, const Person &who) const
{
    Try got;
    const QVector3D dir(float(std::cos(angle)), float(std::sin(angle)), 0.0f);
    const float low = s.from.z();
    auto miss = [&got](Problem why, float limit = 0.0f) {
        const bool more = got.why == why && ((why == TooTall && limit > got.limit)
                                             || (why == TooShort && limit < got.limit));
        if (!got.ok && (more || nearerMiss(why, got.why)))
        {
            got.why = why;
            got.limit = limit;
        }
    };
    for (const Sheet &sh : m_sheets)
    {
        if (!isScreen(sh.kind))
            continue;
        const double thrown = reach(sh, s.from, dir, height);
        if (thrown <= 0.0)
            continue;
        /* The floor under the mark is part of the answer: from the deck, and
           from what they stand on now, until the mark is on what it was
           worked out for. */
        QVector<float> floors{ who.feet.z(), 0.0f };
        for (int k = 0; k < floors.size() && k < 6; ++k)
        {
            const float ground = floors.at(k);
            const float head = ground + who.tall;
            const bool up = low < head;             // the shadow is taller than they are
            if (up ? height <= head : height >= head)
            {
                miss(up ? LightsBelow : LightsAbove);
                continue;
            }
            const double d = thrown * double(head - low) / double(height - low);
            const double most = thrown - nearScreen();
            // All of them on it, shoulders too, where they'd stand or as near as they can.
            const double limitAt = d < nearLight() ? nearLight() : qMax(double(nearLight()), qMin(d, most));
            const QVector3D side(-dir.y() * kShoulder, dir.x() * kShoulder, 0.0f);
            const QVector3D body = dir * float(limitAt);
            if (reach(sh, s.from, (body + side).normalized(), height) <= 0.0
                || reach(sh, s.from, (body - side).normalized(), height) <= 0.0)
            {
                miss(NoScreen);
                continue;
            }
            if (d < nearLight() || d > most || most < nearLight())
            {
                const float limit = low + float(double(head - low) * thrown / limitAt);
                miss((d < nearLight()) == up ? TooTall : TooShort, limit);
                continue;
            }
            QVector3D feet = s.from + dir * float(d);
            feet.setZ(m_mp->platformHeightAt(feet.x(), feet.y()));
            if (qAbs(feet.z() - ground) > 0.01f)
            {
                if (!std::any_of(floors.constBegin(), floors.constEnd(),
                                 [&](float f) { return qAbs(f - feet.z()) < 0.01f; }))
                    floors << feet.z();
                continue;
            }
            const QVector3D top = feet + QVector3D(0.0f, 0.0f, who.tall);
            const Landing on = land(s.from, top);
            if (!on.lands || on.screen != sh.id || qAbs(on.height - height) > 0.05f)
            {
                miss(on.screen != UINT_MAX && on.screen != sh.id ? InTheWay : NoScreen);
                continue;
            }
            if (!clear(s, top, on))
            {
                miss(InTheWay);
                continue;
            }
            Try t;
            t.ok = true;
            t.why = Fine;
            t.feet = feet;
            t.shadow = on;
            t.walk = std::hypot(feet.x() - who.feet.x(), feet.y() - who.feet.y());
            aimAt(s, top, t.aim, t.tilt);
            // On it, rather than over its top, when there is a choice.
            const bool better = !got.ok || (got.shadow.overTop && !t.shadow.overTop)
                                || (got.shadow.overTop == t.shadow.overTop && t.walk < got.walk);
            if (better)
                got = t;
        }
    }
    return got;
}

ShadowCast::Try ShadowCast::best(const Source &s, float height, const Person &who) const
{
    Try got;
    double at = 0.0;
    bool any = false;
    auto look = [&](double angle) {
        const Try t = along(s, angle, height, who);
        if (!t.ok)
        {
            const bool more = got.why == t.why && ((t.why == TooTall && t.limit > got.limit)
                                                   || (t.why == TooShort && t.limit < got.limit));
            if (!got.ok && (!any || more || nearerMiss(t.why, got.why)))
                got = t;
            any = true;
            return;
        }
        auto cost = [](const Try &x) {
            return x.walk + (x.aim == Covers ? 0.0f : kMisses) + (x.shadow.overTop ? kMisses * 2.0f : 0.0f);
        };
        if (!got.ok || cost(t) < cost(got))
        {
            got = t;
            at = angle;
        }
        any = true;
    };
    // All round, then closer and closer round the best; and where it points.
    for (int i = 0; i < 60; ++i)
        look(i * M_PI / 30.0);
    look(std::atan2(who.feet.y() - s.from.y(), who.feet.x() - s.from.x()));
    if (s.pointed)
        look(std::atan2(s.dir.y(), s.dir.x()));
    if (!got.ok)
        return got;
    for (double step : { M_PI / 180.0, M_PI / 1800.0 })
    {
        const double middle = at;
        for (int i = -9; i <= 9; ++i)
            if (i != 0)
                look(middle + i * step);
    }
    return got;
}

void ShadowCast::addColours(const QVector<Source> &sources, int first, const QVector3D &feet, float tall,
                            Plan &out) const
{
    const QVector3D head = feet + QVector3D(0.0f, 0.0f, tall);
    const Source &main = sources.at(first);
    const Landing of = land(main.from, head);
    struct Other { int i; float cost; };
    QVector<Other> others;
    for (int i = 0; i < sources.size(); ++i)
    {
        const Source &s = sources.at(i);
        if (i == first || (s.from - main.from).length() < apart())
            continue;
        const Landing on = land(s.from, head);
        if (of.lands && (!on.lands || on.screen != of.screen || !clear(s, head, on)))
            continue;                       // its shadow is somewhere else
        Aim aim;
        float tilt;
        aimAt(s, head, aim, tilt);
        others << Other{ i, (s.from - main.from).length() + (aim == Covers ? 0.0f : kMisses)
                            + (of.lands ? qAbs(on.height - of.height) : 0.0f) };
    }
    std::stable_sort(others.begin(), others.end(), [](const Other &a, const Other &b) { return a.cost < b.cost; });
    QVector<int> in{ first };
    for (const Other &o : std::as_const(others))
    {
        if (in.size() == 3)
            break;
        const bool own = std::all_of(in.constBegin(), in.constEnd(), [&](int k) {
            return (sources.at(k).from - sources.at(o.i).from).length() >= apart();
        });
        if (own)
            in << o.i;
    }
    // Red, green, blue from one side to the other, so the shadows fan out.
    const QVector3D ray = feet - main.from;
    QVector<int> across = in;
    std::stable_sort(across.begin(), across.end(), [&](int a, int b) {
        auto off = [&](int k) { return sources.at(k).from.x() * -ray.y() + sources.at(k).from.y() * ray.x(); };
        return off(a) < off(b);
    });
    static const int three[] = { Red, Green, Blue }, two[] = { Red | Blue, Green };
    for (int k : std::as_const(in))
    {
        const int place = int(across.indexOf(k));
        const int part = in.size() == 3 ? three[place] : in.size() == 2 ? two[place] : int(All);
        out.lights << Light{ sources.at(k).fixture, part, sources.at(k).from };
    }
}

static quint64 s_workedOut = 0;

quint64 ShadowCast::workedOut()
{
    return s_workedOut;
}

ShadowCast::Plan ShadowCast::plan(const QList<quint32> &fixtures, int what, float height, const Person &who) const
{
    ++s_workedOut;
    Plan out;
    if (m_mp == nullptr)
        return out;
    QVector<Source> sources;
    bool colour = false;
    for (quint32 fid : fixtures)
    {
        Source s;
        if (source(fid, s))
        {
            sources << s;
            colour = colour || mixes(m_doc->fixture(fid));
        }
    }
    if (sources.isEmpty())
        return out;
    colour = colour && what == InColor;
    if (colour)
        sources.erase(std::remove_if(sources.begin(), sources.end(), [this](const Source &s) {
            return !mixes(m_doc->fixture(s.fixture));
        }), sources.end());

    int first = -1;
    float least = 0.0f;
    Try mark;
    out.problem = NoScreen;
    for (int i = 0; i < sources.size(); ++i)
    {
        const Source &s = sources.at(i);
        const Try t = best(s, height, who);
        if (!t.ok)
        {
            const bool more = out.problem == t.why && ((t.why == TooTall && t.limit > out.limit)
                                                       || (t.why == TooShort && t.limit < out.limit));
            if (first < 0 && (more || nearerMiss(t.why, out.problem)))
            {
                out.problem = t.why;
                out.limit = t.limit;
            }
            continue;
        }
        const float cost = t.walk + kNearer * std::hypot(s.from.x() - who.feet.x(), s.from.y() - who.feet.y())
                           + (t.aim == Covers ? 0.0f : kMisses) + (t.shadow.overTop ? kMisses * 2.0f : 0.0f);
        if (first < 0 || cost < least)
        {
            first = i;
            least = cost;
            mark = t;
        }
    }
    if (first >= 0)
    {
        out.problem = Fine;
        out.limit = 0.0f;
        out.mark = mark.feet;
        out.walk = mark.walk;
        out.shadow = mark.shadow;
        out.aim = mark.aim;
        out.tilt = mark.tilt;
    }
    else
    {
        // No mark: still one light, the one that faces them best.
        const QVector3D chest = who.feet + QVector3D(0.0f, 0.0f, who.tall * 0.8f);
        for (int i = 0; i < sources.size(); ++i)
        {
            const Source &s = sources.at(i);
            const QVector3D to = chest - s.from;
            const float off = !s.pointed ? 45.0f
                : qRadiansToDegrees(std::acos(qBound(-1.0f, QVector3D::dotProduct(to.normalized(), s.dir), 1.0f)));
            const float cost = off + 2.0f * to.length();
            if (first < 0 || cost < least)
            {
                first = i;
                least = cost;
            }
        }
    }
    const QVector3D feet = out.there() ? out.mark : who.feet;
    if (colour)
        addColours(sources, first, feet, who.tall, out);
    else
        out.lights << Light{ sources.at(first).fixture, All, sources.at(first).from };
    out.here = landing(sources.at(first).fixture, who.feet, who.tall);
    return out;
}

ShadowCast::Landing ShadowCast::landing(quint32 fid, const QVector3D &feet, float tall) const
{
    Source s;
    if (m_mp == nullptr || !source(fid, s))
        return Landing();
    const QVector3D head = feet + QVector3D(0.0f, 0.0f, tall);
    if (std::hypot(head.x() - s.from.x(), head.y() - s.from.y()) < 0.1f)
        return Landing();
    const Landing on = land(s.from, head);
    return on.lands && clear(s, head, on) ? on : Landing();
}

QString ShadowCast::screenName(Doc *doc, quint32 sceneryId)
{
    const Scenery *sc = doc != nullptr && doc->monitorProperties() != nullptr
                        ? doc->monitorProperties()->scenery(sceneryId) : nullptr;
    if (sc == nullptr)
        return QString();
    return sc->name().isEmpty() ? Scenery::kindName(sc->kind()) : sc->name();
}

QString ShadowCast::about(double metres)
{
    const MeasurementUnits::LengthUnit unit = MeasurementUnits::preferredLength();
    const bool feet = unit == MeasurementUnits::Feet || unit == MeasurementUnits::Inches;
    const double step = feet ? 25.4 : 10.0;
    return MeasurementUnits::formatLength(std::round(metres * 1000.0 / step) * step, unit);
}

QStringList ShadowCast::remarks(Doc *doc, const Plan &plan, int what, float height, const QString &who)
{
    QStringList out;
    const QString them = who.isEmpty() ? tr("the person") : who;
    auto name = [doc](quint32 fid) {
        const Fixture *fx = doc != nullptr ? doc->fixture(fid) : nullptr;
        return fx != nullptr ? fx->name() : QString();
    };
    const QString asked = about(height);
    switch (plan.problem)
    {
    case Fine:
        break;
    case NoLights:
        out << tr("No light in this layer can throw one. It takes a light that doesn't move and isn't a bar: a par on the floor, for one.");
        return out;
    case NoScreen:
        out << tr("There is no cyc, wall or drape on the plot behind %1, so there is no mark to work out.").arg(them);
        break;
    case LightsAbove:
        out << tr("Every light here is higher than %1's head, so their shadow is shorter than they are. For %2, add one on the floor.")
                   .arg(them, asked);
        break;
    case LightsBelow:
        out << tr("Every light here is lower than %1's head, so their shadow is always taller than they are.").arg(them);
        break;
    case TooTall:
        // Rounded the way that still works when it is typed in.
        out << tr("The tallest these lights can make it is %1.").arg(about(plan.limit - 0.0127));
        break;
    case TooShort:
        out << tr("The shortest these lights can make it is %1.").arg(about(plan.limit + 0.0127));
        break;
    case InTheWay:
        out << tr("Something on the stage is in the way of every light here.");
        break;
    }
    const QString light = plan.lights.isEmpty() ? QString() : name(plan.lights.first().fixture);
    if (plan.there())
    {
        if (plan.shadow.overTop)
            out << tr("The head runs off the top of %1, which is %2 high.")
                       .arg(screenName(doc, plan.shadow.screen), about(plan.shadow.screenTop));
        if (plan.aim == Short)
            out << tr("The head is over the top of %1's beam: tilt it up about %2°.")
                       .arg(light).arg(qMax(1, int(std::ceil(plan.tilt))));
        else if (plan.aim == Away)
            out << tr("%1 points somewhere else on the plot: point it at the mark.").arg(light);
        else if (plan.aim == Unpointed)
            out << tr("%1 isn't pointed on the plot: point it at the mark.").arg(light);
    }
    if (what == InColor && plan.lights.size() == 1)
        out << (mixes(doc != nullptr ? doc->fixture(plan.lights.first().fixture) : nullptr)
                    ? tr("Colour takes two or three colour lights side by side. There is one, so it is one shadow.")
                    : tr("Colour takes lights that mix red, green and blue. There are none, so it is one shadow."));
    else if (what == InColor && plan.lights.size() == 2)
        out << tr("Two colour lights, so two shadows: a third light makes it three.");
    return out;
}
