/*
  Q Light Controller Plus
  beamlanding.cpp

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

#include <QCoreApplication>
#include <QStringList>
#include <QVector2D>
#include <QMap>
#include <algorithm>
#include <cmath>

#include "beamlanding.h"
#include "monitorproperties.h"
#include "qlcfixturemode.h"
#include "stagetarget.h"
#include "aimsolver.h"
#include "righeads.h"
#include "linecurve.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "doc.h"

namespace
{
QString tr(const char *text)
{
    return QCoreApplication::translate("BeamLanding", text);
}

const QLCChannel *axisChannel(const Fixture *fx, QLCChannel::Group group, quint32 &msb, quint32 &lsb)
{
    msb = fx->channelNumber(group, QLCChannel::MSB);
    lsb = fx->channelNumber(group, QLCChannel::LSB);
    const QLCFixtureMode *mode = fx->fixtureMode();
    return (mode != nullptr && msb != QLCChannel::invalid()) ? mode->channel(msb) : nullptr;
}

/** Distance in the floor plane from @p p to a polyline, and how far along it
 *  (0..1, by length) the nearest point is. */
double distanceToLine(const QVector<QVector3D> &pts, const QVector3D &p, double &fraction)
{
    fraction = 0.0;
    if (pts.isEmpty())
        return 1e9;
    double total = 0.0;
    for (int i = 1; i < pts.size(); ++i)
        total += double(QVector3D(pts.at(i) - pts.at(i - 1)).toVector2D().length());
    double best = 1e9, run = 0.0;
    if (pts.size() == 1)
        return double((pts.first() - p).toVector2D().length());
    for (int i = 1; i < pts.size(); ++i)
    {
        const QVector2D a = pts.at(i - 1).toVector2D(), b = pts.at(i).toVector2D(), q = p.toVector2D();
        const QVector2D ab = b - a;
        const double len2 = double(QVector2D::dotProduct(ab, ab));
        double t = len2 > 1e-12 ? double(QVector2D::dotProduct(q - a, ab)) / len2 : 0.0;
        t = qBound(0.0, t, 1.0);
        const QVector2D at = a + ab * float(t);
        const double d = double((q - at).length());
        const double seg = std::sqrt(len2);
        if (d < best)
        {
            best = d;
            fraction = total > 1e-9 ? (run + t * seg) / total : 0.0;
        }
        run += seg;
    }
    return best;
}
}

bool BeamLanding::direction(Doc *doc, quint32 fixtureId, const QList<SceneValue> &values, QVector3D &dir)
{
    Fixture *fx = doc != nullptr ? doc->fixture(fixtureId) : nullptr;
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (fx == nullptr || mp == nullptr || fx->fixtureMode() == nullptr)
        return false;
    // The head's channels as the values set them; pan and tilt not set sit
    // in the middle of their range.
    QByteArray bytes(int(fx->channels()), char(0));
    quint32 msb, lsb;
    bool any = false;
    for (QLCChannel::Group g : { QLCChannel::Pan, QLCChannel::Tilt })
    {
        axisChannel(fx, g, msb, lsb);
        if (msb != QLCChannel::invalid() && msb < quint32(bytes.size()))
            bytes[int(msb)] = char(128);
    }
    for (const SceneValue &sv : values)
    {
        if (sv.fxi != fixtureId || sv.channel >= quint32(bytes.size()))
            continue;
        bytes[int(sv.channel)] = char(sv.value);
        const QLCChannel *ch = fx->fixtureMode()->channel(sv.channel);
        if (ch != nullptr && (ch->group() == QLCChannel::Pan || ch->group() == QLCChannel::Tilt))
            any = true;
    }
    if (!any)
        return false;
    return AimSolver::headDirection(fx, bytes, 0, mp->fixtureRigProps(fixtureId), dir);
}

QString BeamLanding::areaAt(Doc *doc, const QVector3D &point)
{
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (mp == nullptr)
        return QString();
    const double width = double(mp->gridSize().x() * mp->gridUnitMetres());
    const double front = double(mp->downstageEdgeY());
    const double x = double(point.x()), y = double(point.y());
    if (width <= 0.0 || front <= 0.0 || x < 0.0 || x > width || y < 0.0 || y > front)
        return QString();
    const int row = qBound(0, int(y / front * 3.0), 2);      // 0 upstage .. 2 downstage
    const int col = qBound(0, int(x / width * 3.0), 2);      // 0 stage right .. 2 stage left
    if (row == 1 && col == 1)
        return tr("centre stage");
    static const char *rows[] = { "US", "CS", "DS" };
    const QString side = col == 0 ? tr("right") : col == 1 ? tr("centre") : tr("left");
    return QStringLiteral("%1 %2").arg(QLatin1String(rows[row]), side);
}

namespace
{
/* Follows a beam that leaves @p origin along @p dir to the deck and names
   where it lands. */
void follow(Doc *doc, const QVector3D &origin, const QVector3D &dir, BeamLanding::Result &r)
{
    using namespace BeamLanding;
    MonitorProperties *mp = doc->monitorProperties();
    r.origin = origin;
    r.direction = dir;
    if (dir.z() > -1e-3f)
    {
        r.kind = IntoAir;
        r.point = r.origin + dir * 10.0f;
        return;
    }
    /* Down to the ground (the stage deck, or a house floor below it), then
       once more to the deck height found there. */
    auto at = [&](float z) { return r.origin + dir * ((z - r.origin.z()) / dir.z()); };
    QVector3D p = at(0.0f);
    double tg = 0.0;
    if (!mp->houseAreas().isEmpty() && mp->groundRayHit(r.origin, dir, 1e-4, 1e6, tg))
        p = r.origin + dir * float(tg);
    const float deck = mp->platformHeightAt(p.x(), p.y());
    if (deck > p.z() + 1e-4f && deck < r.origin.z())
        p = at(deck);
    r.point = p;

    // A target it lands at: the nearest within reach.
    double best = nearTarget();
    for (const StageTarget *t : mp->stageTargets())
    {
        if (t == nullptr)
            continue;
        double fraction = -1.0, d;
        if (t->isLine())
            d = distanceToLine(mp->targetLinePoints(t), p, fraction);
        else
            d = double((mp->targetAimPoint(t).toVector2D() - p.toVector2D()).length());
        if (d < best)
        {
            best = d;
            r.target = t->id();
            r.lineFraction = t->isLine() ? fraction : -1.0;
        }
    }
    r.area = BeamLanding::areaAt(doc, p);
    if (!r.area.isEmpty() || r.target != UINT_MAX)
        r.kind = OnStage;
    else
        r.kind = (p.y() > mp->downstageEdgeY()
                  || HouseGround::areaAt(mp->houseAreas(), p.x(), p.y()) != nullptr) ? IntoAudience : OffStage;
}
}

BeamLanding::Result BeamLanding::land(Doc *doc, quint32 fixtureId, const QList<SceneValue> &values)
{
    Result r;
    r.fixture = fixtureId;
    AimSolver::Frame frame;
    if (doc == nullptr || doc->monitorProperties() == nullptr || !AimSolver::frameFor(doc, fixtureId, frame))
        return r;
    QVector3D dir;
    if (direction(doc, fixtureId, values, dir))
        follow(doc, frame.position, dir, r);
    return r;
}

BeamLanding::Result BeamLanding::landFixed(Doc *doc, quint32 fixtureId)
{
    Result r;
    r.fixture = fixtureId;
    const Fixture *fx = doc != nullptr ? doc->fixture(fixtureId) : nullptr;
    // A par, a profile, a laser. A bar or a strip is seen, not pointed.
    // One whose definition isn't on this computer stands in as a dimmer: it may
    // well be a mover.
    if (fx == nullptr || doc->monitorProperties() == nullptr || !RigHeads::isFixedUnit(fx)
        || fx->definitionUnavailable())
        return r;
    // Not a light with a beam: a hazer or a fan, a curtain, a lantern that
    // glows all round.
    const Fixture::StageLook look = fx->stageLook() != Fixture::AutoLook ? fx->stageLook() : fx->autoStageLook();
    if (look == Fixture::AutoLook || look == Fixture::CurtainLook || look == Fixture::LanternLook
        || look == Fixture::StaffLook)
        return r;
    AimSolver::Frame frame;
    QVector3D dir;
    if (AimSolver::frameFor(doc, fixtureId, frame) && RigHeads::fixedThrow(doc, fixtureId, dir))
        follow(doc, frame.position, dir, r);
    return r;
}

QString BeamLanding::describe(Doc *doc, const Result &r)
{
    switch (r.kind)
    {
        case NoGeometry: return QString();
        case IntoAir: return tr("into the air");
        case IntoAudience: return tr("into the audience");
        case OffStage: return tr("off stage");
        case OnStage: break;
    }
    MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
    const StageTarget *t = (mp != nullptr && r.target != UINT_MAX) ? mp->stageTarget(r.target) : nullptr;
    if (t != nullptr)
        return QStringLiteral("≈ %1").arg(t->name());
    return r.area;
}

QString BeamLanding::summary(Doc *doc, const QList<Result> &results)
{
    // Where most land (first seen wins a tie), then each way of missing.
    QStringList order;
    QMap<QString, int> count;
    int air = 0, audience = 0, off = 0;
    for (const Result &r : results)
    {
        switch (r.kind)
        {
            case IntoAir: ++air; break;
            case IntoAudience: ++audience; break;
            case OffStage: ++off; break;
            case OnStage:
            {
                const QString d = describe(doc, r);
                if (!count.contains(d))
                    order << d;
                ++count[d];
                break;
            }
            case NoGeometry: break;
        }
    }
    QStringList parts;
    QString most;
    for (const QString &d : order)
        if (most.isEmpty() || count.value(d) > count.value(most))
            most = d;
    if (!most.isEmpty())
    {
        const int others = order.count() - 1;
        parts << (others > 0 ? tr("lands %1 (+%2 more places)").arg(most).arg(others)
                             : tr("lands %1").arg(most));
    }
    auto heads = [](int n) {
        return n == 1 ? tr("1 head") : tr("%1 heads").arg(n);
    };
    if (off > 0)
        parts << tr("%1 off stage").arg(heads(off));
    if (audience > 0)
        parts << tr("%1 into the audience").arg(heads(audience));
    if (air > 0)
        parts << tr("%1 into the air").arg(heads(air));
    return parts.join(QStringLiteral(", "));
}

/* A beam that never comes down, by where it goes: most fixed lights that do
   that are level, at the house or across the stage. */
static QString heading(const QVector3D &dir)
{
    const double x = double(dir.x()), y = double(dir.y()), z = double(dir.z());
    const double level = std::hypot(x, y);
    if (z > level)                                  // steeper than 45 degrees
        return tr("up");
    if (std::fabs(y) >= std::fabs(x))
        return y > 0.0 ? tr("over the audience") : tr("upstage");
    return x > 0.0 ? tr("across to stage left") : tr("across to stage right");
}

QString BeamLanding::places(Doc *doc, const QList<Result> &results)
{
    // Most lights first; the order they come in settles a tie.
    QStringList order;
    QMap<QString, int> count;
    for (const Result &r : results)
    {
        if (!r.valid())
            continue;
        MonitorProperties *mp = doc != nullptr ? doc->monitorProperties() : nullptr;
        const StageTarget *t = (mp != nullptr && r.kind == OnStage && r.target != UINT_MAX) ? mp->stageTarget(r.target)
                                                                                            : nullptr;
        const QString where = t != nullptr          ? tr("near %1").arg(t->name())
                              : r.kind == IntoAir ? heading(r.direction)
                                                  : describe(doc, r);
        if (!count.contains(where))
            order << where;
        ++count[where];
    }
    if (order.count() < 2)
        return order.value(0);
    std::stable_sort(order.begin(), order.end(),
                     [&count](const QString &a, const QString &b) { return count.value(a) > count.value(b); });
    QStringList parts;
    for (const QString &where : order.mid(0, 3))
        parts << QStringLiteral("%1 (%2)").arg(where).arg(count.value(where));
    const int more = order.count() - parts.count();
    if (more > 0)
        parts << (more == 1 ? tr("1 more place") : tr("%1 more places").arg(more));
    return parts.join(QStringLiteral(", "));
}
