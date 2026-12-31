/*
  Q Light Controller Plus
  flight.cpp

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
#include <cmath>

#include "flight.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "qlcpalette.h"
#include "aimsolver.h"
#include "areacover.h"
#include "movespeed.h"
#include "righeads.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

static double within(double v, double lo, double hi, double dflt)
{
    return std::isfinite(v) ? qBound(lo, v, hi) : dflt;
}

Flight::Settings Flight::fromValues(double windUp, double flight, double trail, double sizeCm, double arcCm,
                                    double lands, double cueS)
{
    Settings s;
    s.windUpS = within(windUp, 0.0, 10.0, s.windUpS);
    s.flightS = within(flight, leastS(), 60.0, s.flightS);
    s.trailS = within(trail, 0.0, 10.0, s.trailS);
    s.sizeM = float(within(sizeCm, 5.0, 1000.0, double(s.sizeM) * 100.0) / 100.0);
    s.arcM = float(within(arcCm, 0.0, 1500.0, double(s.arcM) * 100.0) / 100.0);
    s.lands = int(within(lands, 0.0, 2.0, 0.0) + 0.5);
    // It is down as the cue's time is up, its Wind Up in it.
    if (cueS > 0.0)
        s.flightS = qMax(leastS(), cueS - s.windUpS);
    return s;
}

double Flight::Settings::endS() const
{
    switch (lands)
    {
    case Stays:   return landS();
    case GoesOut: return landS() + trailS;
    default:      return landS() + burstS() + trailS;
    }
}

/** @p way (0..1) from @p from to @p to, the arc on top. */
static QVector3D along(const QVector3D &from, const QVector3D &to, float arcM, double way)
{
    const float u = float(way);
    return from + (to - from) * u + QVector3D(0.0f, 0.0f, 4.0f * arcM * u * (1.0f - u));
}

Flight::Place Flight::at(const QVector3D &from, const QVector3D &to, const Settings &s, double seconds)
{
    Place p;
    const double t = qMax(0.0, seconds);
    if (t < s.windUpS)
    {
        p.at = from;
        p.since = t;
        return p;
    }
    if (t < s.landS())
    {
        p.stage = Flying;
        p.since = t - s.windUpS;
        p.way = p.since / s.flightS;
        p.at = along(from, to, s.arcM, p.way);
        return p;
    }
    p.stage = Landed;
    p.since = t - s.landS();
    p.way = 1.0;
    p.at = to;
    return p;
}

QVector<QVector3D> Flight::path(const QVector3D &from, const QVector3D &to, float arcM, int steps)
{
    QVector<QVector3D> out;
    const int n = qMax(1, steps);
    out.reserve(n + 1);
    for (int i = 0; i <= n; ++i)
        out << along(from, to, arcM, double(i) / n);
    return out;
}

Flight::Ends Flight::ends(const MonitorProperties *props, const StageTarget *from, const StageTarget *to)
{
    Ends e;
    if (props == nullptr)
        return e;
    e.aimed = to != nullptr;
    e.to = to != nullptr ? props->targetAimPoint(to) : props->stageCentre();
    if (from != nullptr && from != to && props->targetOnStage(from))
    {
        // A staff throws from its top, a candle from its flame.
        e.from = StageTarget::isHandPropKind(from->kind()) ? props->propTop(from) : props->targetAimPoint(from);
        return e;
    }
    e.above = true;
    e.from = e.to + QVector3D(0.0f, 0.0f, above());
    return e;
}

StageTarget *Flight::thrower(Doc *doc, const QLCPalette *effect)
{
    const MonitorProperties *props = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (props == nullptr || effect == nullptr)
        return nullptr;
    return props->stageTarget(effect->effectTargetBindings().value(fromSlot(), StageTarget::invalidId()));
}

StageTarget *Flight::lander(Doc *doc, const Scene *scene)
{
    const MonitorProperties *props = doc != nullptr ? doc->monitorProperties() : nullptr;
    if (props == nullptr || scene == nullptr)
        return nullptr;
    const QList<quint32> looks = scene->runtimePalettes();
    for (quint32 pid : looks)
    {
        const QLCPalette *p = doc->palette(pid);
        if (p != nullptr && p->type() == QLCPalette::Aim)
            if (StageTarget *t = props->stageTarget(p->stageTargetId()))
                return t;               // the first Aim look, as everything that follows one
    }
    return nullptr;
}

namespace
{
/** A light's way to point at the ball, at each step of its flight. */
struct Following
{
    QVector<double> pan, tilt;      ///< degrees
    QVector<double> across;         ///< how much of a turn in pan the beam makes: none straight up or down
    QVector<double> off;            ///< how many degrees it may be out and still have the ball in its beam
    double speed = 0.0;             ///< degrees a second
    bool reaches = true;            ///< it can point at all of the way
};
}

/** Whether a light on the ball as it leaves is on it all the way, @p flightS long. */
static bool keepsUp(const Following &f, double flightS)
{
    const int n = int(f.pan.size());
    const double most = f.speed * flightS / (n - 1);     // what it turns in a step
    double pan = f.pan.first(), tilt = f.tilt.first();
    for (int i = 1; i < n; ++i)
    {
        pan += qBound(-most, f.pan.at(i) - pan, most);
        tilt += qBound(-most, f.tilt.at(i) - tilt, most);
        const double p = (f.pan.at(i) - pan) * f.across.at(i);
        const double t = f.tilt.at(i) - tilt;
        if (std::hypot(p, t) > f.off.at(i))
            return false;
    }
    return true;
}

double Flight::slowestS(Doc *doc, const QList<quint32> &movers, const Ends &ends, const Settings &settings,
                        quint32 *slowest)
{
    const Settings s = between(ends, settings);
    if (slowest != nullptr)
        *slowest = Fixture::invalidId();
    if (doc == nullptr)
        return 0.0;
    static constexpr int kSteps = 60;
    const QVector<QVector3D> way = path(ends.from, ends.to, s.arcM, kSteps);
    double worst = 0.0;
    for (quint32 fid : movers)
    {
        const Fixture *fx = doc->fixture(fid);
        AimSolver::Frame frame;
        if (fx == nullptr || !AimSolver::frameFor(doc, fid, frame))
            continue;
        Following f;
        f.speed = MoveSpeed::degreesPerSecond(fx);
        const double deg = RigHeads::beamAngle(fx, QByteArray());
        const double half = qDegreesToRadians((deg > 0.0 ? deg : AreaCover::defaultBeamDegrees()) * 0.5);
        const QVector<AimSolver::Solution> points = AimSolver::solveAlong(frame, way);
        for (int i = 0; i < way.size(); ++i)
        {
            const QVector3D &at = way.at(i);
            const AimSolver::Solution &to = points.at(i);
            f.pan << double(to.panDeg);
            f.tilt << double(to.tiltDeg);
            const QVector3D from = at - frame.position;
            const double away = qMax(0.5, double(from.length()));
            f.across << qMin(1.0, std::hypot(double(from.x()), double(from.y())) / away);
            f.off << qRadiansToDegrees(half + std::atan(double(s.sizeM) / away));
            f.reaches = f.reaches && double(-to.marginDeg) <= f.off.last();
        }
        if (f.speed <= 0.0)
            continue;
        double needs = never();
        for (double t = leastS(); f.reaches && t <= mostS() + 1e-6; t += 0.1)
            if (keepsUp(f, t))
            {
                needs = t;
                break;
            }
        if (needs > worst)
        {
            worst = needs;
            if (slowest != nullptr)
                *slowest = fid;
        }
    }
    return worst;
}
