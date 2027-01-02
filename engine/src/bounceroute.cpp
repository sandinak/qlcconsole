/*
  Q Light Controller Plus
  bounceroute.cpp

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
#include <functional>
#include <random>

#include "bounceroute.h"
#include "monitorproperties.h"
#include "nolightzone.h"
#include "floorfollow.h"
#include "fixturerest.h"
#include "stagebeams.h"
#include "aimsolver.h"
#include "movespeed.h"
#include "areacover.h"
#include "housearea.h"
#include "righeads.h"
#include "fixture.h"
#include "doc.h"

/** Something may stand this close in front of the other light (metres): the
 *  edge of the deck it is on, a rail. The beam is on it by then. */
static const float kAtTheLight = 0.4f;

/** Lights nearer than this to each other (metres) pass nothing anyone sees:
 *  only where there is no other way. */
static const float kShortLeg = 1.5f;

/** A leg this long (metres) is worth no more for being longer. */
static const float kLongLeg = 6.0f;

/** How many rounds go by before the route starts again. */
static const int kRounds = 6;

/** As long as any head needs to turn (bounces between its turns): with a lot
 *  of lights, more would leave the rounds no other way to go. */
static const int kRest = 12;

/** Steps looked at before a search settles for less: a bound on the work,
 *  never on the clock, so the answer is the same on any computer. */
static const int kRoundSearch = 3000;
static const int kRoundTries = 24;
static const int kRoundsSearch = 200;
static const int kRoundsTries = 20;

/** A beam is looked at every so far (metres) over the house. */
static const float kHouseStep = 0.4f;

namespace
{
/** Weighted chance, the same on every computer (the standard library's
 *  distributions are not). */
struct Dice
{
    std::mt19937 rng;
    explicit Dice(quint32 seed) : rng(seed) {}
    double next() { return double(rng()) / 4294967296.0; }
};

quint64 mix(quint64 key, float v)
{
    return key * 1099511628211ull + quint64(qint64(std::lround(double(v) * 1000.0)));
}

/** @p options (light, weight) in an order drawn by weight: likely the best
 *  first, now and then another. */
void draw(QVector<QPair<int, float>> &options, Dice &dice)
{
    // Each one's ticket: its chance to the power of one over its weight.
    for (auto &o : options)
        o.second = float(std::log(qMax(1e-12, 1.0 - dice.next())) / double(qMax(1e-4f, o.second)));
    std::stable_sort(options.begin(), options.end(),
                     [](const QPair<int, float> &a, const QPair<int, float> &b) { return a.second > b.second; });
}
}

BounceRoute::BounceRoute(Doc *doc)
    : m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
}

bool BounceRoute::passes(const Fixture *fx)
{
    return fx != nullptr && fx->fixtureMode() != nullptr
           && !FloorFollow::cannotPoint(fx) && FixtureRest::takesStrobe(fx);
}

QVector<GroupHead> BounceRoute::headsOf(const Doc *doc, const QList<quint32> &fids)
{
    QVector<GroupHead> out;
    for (quint32 fid : fids)
    {
        const Fixture *fx = doc->fixture(fid);
        if (!passes(fx))
            continue;
        const QVector<int> arms = AimSolver::arms(fx);
        if (arms.isEmpty())
            out << GroupHead(fid, -1);
        for (int arm : arms)
            out << GroupHead(fid, arm);
    }
    return out;
}

BounceRoute::Settings BounceRoute::settingsFrom(const QHash<QString, double> &params, quint32 own)
{
    Settings s;
    s.newEachRound = params.value(QStringLiteral("path"), 0.0) < 0.5;
    s.intoHouse = params.value(QStringLiteral("house"), 0.0) >= 0.5;
    const double pattern = params.value(QStringLiteral("pattern"), 0.0);
    s.seed = pattern >= 1.0 ? quint32(pattern) : own + 1000u;
    return s;
}

/*****************************************************************************
 * Which light may pass it to which
 *****************************************************************************/

/* Whether nothing on the stage is in between: but for what this light is on,
   and what the other one hangs on (a truss is all round its lights). A deck
   the other one stands on is in the way of a beam from under it. */
bool BounceRoute::clear(const Light &from, const Light &to, const BeamOcclusion::Model &sight) const
{
    if (sight.isEmpty())
        return true;
    const MonitorProperties *mp = m_doc->monitorProperties();
    QVector<BeamOcclusion::Exclude> mounts = BeamOcclusion::ownMounts(mp, from.head.fxi);
    for (const BeamOcclusion::Exclude &e : BeamOcclusion::ownMounts(mp, to.head.fxi))
        if (e.kind != BeamOcclusion::Platforms)
            mounts << e;
    const BeamOcclusion::Hit hit = sight.segment(from.at, to.at, mounts);
    return !hit.blocked || hit.distance >= (to.at - from.at).length() - kAtTheLight;
}

/* The beam from @p from through @p to: whether it is where people sit, up to
   head height over the floor there, or in a place that must stay dark. It
   stops at what it meets on the stage, not at the light it lands on: a beam
   is wider than a light. */
bool BounceRoute::intoHouse(const Light &from, const Light &to, const BeamOcclusion::Model &sight) const
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    const QVector3D middle = (to.at - from.at).normalized();
    /* Its middle and its four edges: the lower one is the first of a level
       beam to come down on anyone, the upper one the furthest a steep one
       reaches -- a wash on a light downstage spills past the front. */
    QVector3D up(0, 0, 1);
    up -= middle * QVector3D::dotProduct(up, middle);
    if (up.lengthSquared() < 1e-6f)
        up = QVector3D(0, 1, 0) - middle * middle.y();      // (straight up or down)
    up.normalize();
    const QVector3D side = QVector3D::crossProduct(middle, up);
    const float edge = float(from.tanHalf);
    const QVector3D rays[] = { middle, middle - up * edge, middle + up * edge, middle - side * edge,
                               middle + side * edge };

    QVector<BeamOcclusion::Exclude> mounts = BeamOcclusion::ownMounts(mp, from.head.fxi);
    mounts += BeamOcclusion::ownMounts(mp, to.head.fxi);
    const float front = mp->downstageEdgeY();
    const QList<HouseArea> &areas = mp->houseAreas();
    const QList<NoLightZone> zones = mp->noLightZones();
    const double cone = 2.0 * qRadiansToDegrees(std::atan(from.tanHalf));
    for (const QVector3D &ray : rays)
    {
        const QVector3D dir = ray.normalized();
        QVector3D end;
        bool onFloor = false;
        StageBeams::landing(m_doc, sight, from.at, dir, mounts, end, onFloor);
        const float length = (end - from.at).length();
        for (const NoLightZone &z : zones)
            if (z.applies(false, cone) && z.hitByRay(from.at, dir, double(length), nullptr, false))
                return true;
        if (m_settings.intoHouse)
            continue;
        for (float t = kHouseStep; t <= length; t += kHouseStep)
        {
            const QVector3D p = from.at + dir * t;
            if (p.y() <= front && (areas.isEmpty() || HouseGround::areaAt(areas, p.x(), p.y()) == nullptr))
                continue;
            if (p.z() < mp->groundHeightAt(p.x(), p.y()) + houseHeight())
                return true;
        }
    }
    return false;
}

BounceRoute::Leg BounceRoute::look(int i, int j, const BeamOcclusion::Model &sight) const
{
    Leg leg;
    const Light &from = m_lights.at(i), &to = m_lights.at(j);
    // (The two arms of one light are too close to pass anything on.)
    if (i == j || from.why != HasTurn || to.why != HasTurn || from.head.fxi == to.head.fxi)
        return leg;
    AimSolver::Solution way;
    if (!AimSolver::reach(m_doc, from.head, to.at, way) || !way.reachable())
        return leg;
    leg.length = (to.at - from.at).length();
    if (leg.length < 0.05f)
        return leg;
    if (!clear(from, to, sight) || intoHouse(from, to, sight))
        return leg;
    leg.open = true;
    leg.pan = way.panDeg;
    leg.tilt = way.tiltDeg;
    leg.weight = leg.length < kShortLeg ? 0.05f : 0.3f + 0.7f * qMin(1.0f, leg.length / kLongLeg);
    return leg;
}

bool BounceRoute::mayPass(int i, int j) const
{
    return i >= 0 && j >= 0 && i < m_lights.size() && j < m_lights.size() && leg(i, j).open;
}

bool BounceRoute::lights(int i, const QVector3D &point) const
{
    if (i < 0 || i >= m_lights.size() || m_lights.at(i).why != HasTurn)
        return false;
    const Light &from = m_lights.at(i);
    AimSolver::Solution way;
    if (!AimSolver::reach(m_doc, from.head, point, way) || !way.reachable())
        return false;
    const BeamOcclusion::ModelPtr sight = m_doc->monitorProperties()->occlusionModel(m_doc);
    return sight.isNull() || !AimSolver::lineOfSight(m_doc, *sight, from.head.fxi, from.at, point).blocked;
}

float BounceRoute::turning(int a, int b, int c) const
{
    const QVector3D in = (m_lights.at(b).at - m_lights.at(a).at).normalized();
    const QVector3D out = (m_lights.at(c).at - m_lights.at(b).at).normalized();
    // Straight back along itself, or straight on: no corner to see.
    const float along = std::fabs(QVector3D::dotProduct(in, out));
    return along > 0.985f ? 0.15f : along > 0.94f ? 0.5f : 1.0f;
}

double BounceRoute::travelMs(int light, int to, int then) const
{
    const Leg &a = leg(light, to), &b = leg(light, then);
    // Pan and tilt have their own motors and run together (MoveSpeed).
    const double deg = double(qMax(std::fabs(a.pan - b.pan), std::fabs(a.tilt - b.tilt)));
    return 1000.0 * deg / qMax(1.0, m_lights.at(light).degPerSecond);
}

/*****************************************************************************
 * The rounds
 *****************************************************************************/

/* A way through every light of @p in and back to the first, or through as
   many as there is one for. */
QVector<int> BounceRoute::bestRound(const QVector<int> &in, quint32 seed) const
{
    const int n = m_lights.size();
    Dice dice(seed);
    QVector<int> best;
    double bestScore = -1e9;
    for (int t = 0; t < kRoundTries; ++t)
    {
        QVector<int> path;
        QVector<bool> used(n, false);
        int left = kRoundSearch;
        const int first = in.at(int(dice.next() * in.size()));
        // The best this try has seen that closes, whole or not.
        QVector<int> ring;
        double ringScore = -1e9;
        std::function<bool(double)> go = [&](double score) -> bool {
            const int here = path.last();
            if (path.size() >= 2 && leg(here, first).open && path.size() >= ring.size())
            {
                const double closed = score + std::log(double(leg(here, first).weight))
                                      + std::log(double(turning(path.at(path.size() - 2), here, first)))
                                      + std::log(double(turning(here, first, path.at(1))));
                if (path.size() > ring.size() || closed > ringScore)
                {
                    ring = path;
                    ringScore = closed;
                }
                if (path.size() == in.size())
                    return true;
            }
            QVector<QPair<int, float>> next;
            for (int l : in)
                if (!used.at(l) && leg(here, l).open)
                    next << qMakePair(l, leg(here, l).weight
                                         * (path.size() < 2 ? 1.0f : turning(path.at(path.size() - 2), here, l)));
            QVector<QPair<int, float>> order = next;
            draw(order, dice);
            for (const auto &o : std::as_const(order))
            {
                if (--left < 0)
                    return true;
                float weight = 1.0f;
                for (const auto &w : std::as_const(next))
                    if (w.first == o.first)
                        weight = w.second;
                path << o.first;
                used[o.first] = true;
                if (go(score + std::log(double(weight))))
                    return true;
                path.removeLast();
                used[o.first] = false;
            }
            return false;
        };
        path << first;
        used[first] = true;
        go(0.0);
        if (ring.size() > best.size() || (ring.size() == best.size() && ringScore > bestScore))
        {
            best = ring;
            bestScore = ringScore;
        }
    }
    return best;
}

/* @p count rounds through the lights of @p first, which is the first of
   them, each light waiting at least @p rest bounces for its next turn, from
   the last round to the first as well. Empty: not found.

   A round at a time, a few short looks for each: a look that took a wrong
   turn early is quicker started over than unpicked from its end. */
QVector<int> BounceRoute::rounds(const QVector<int> &first, int count, int rest, quint32 seed) const
{
    const int n = first.size(), total = n * count;
    Dice dice(seed);
    QVector<int> path = first;
    path.reserve(total);
    QVector<int> firstAt(m_lights.size(), -1), lastAt(m_lights.size(), -1);
    for (int k = 0; k < n; ++k)
        firstAt[first.at(k)] = lastAt[first.at(k)] = k;
    QHash<quint64, int> taken;                  // how often each leg was
    auto key = [](int a, int b) { return (quint64(quint32(a)) << 32) | quint32(b); };
    for (int k = 0; k + 1 < n; ++k)
        ++taken[key(first.at(k), first.at(k + 1))];

    int left = 0;
    std::function<bool(int)> go = [&](int from) -> bool {
        const int k = int(path.size()), here = path.last();
        const int still = from + n - k;         // lights this round has to go yet
        if (still == 0)
            return k < total || leg(here, first.at(0)).open;
        QVector<QPair<int, float>> next;
        for (int l : first)
        {
            if (lastAt.at(l) >= from || !leg(here, l).open || k - lastAt.at(l) < rest)
                continue;
            if (from == total - n && firstAt.at(l) + total - k < rest)
                continue;                       // too soon for its turn as it starts again
            /* Those with few ways on, first: left to the end, there is no
               way to them any more (Warnsdorff's rule for a knight's tour). */
            int on = 0;
            for (int m : first)
                on += m != l && lastAt.at(m) < from && leg(l, m).open;
            if (on == 0 && still > 1)
                continue;
            next << qMakePair(l, leg(here, l).weight * turning(path.at(k - 2), here, l)
                                 * float(std::pow(0.2, taken.value(key(here, l))))
                                 / float(still > 1 ? on * on : 1));
        }
        draw(next, dice);
        for (const auto &o : std::as_const(next))
        {
            if (--left < 0)
                return false;
            const int l = o.first, was = lastAt.at(l);
            path << l;
            lastAt[l] = k;
            ++taken[key(here, l)];
            if (go(from))
                return true;
            --taken[key(here, l)];
            lastAt[l] = was;
            path.removeLast();
        }
        return false;
    };
    for (int r = 1; r < count; ++r)
    {
        bool found = false;
        for (int t = 0; t < kRoundsTries && !found; ++t)
        {
            left = kRoundsSearch;
            found = go(r * n);
        }
        if (!found)
            return QVector<int>();
    }
    return path;
}

void BounceRoute::lay()
{
    m_turns.clear();
    m_round = 0;
    const int n = int(m_lights.size());

    /* The most lights that can all pass it on to each other, by whatever way
       round: a beam that goes to a light outside of them never comes back. */
    QVector<QVector<bool>> to(n, QVector<bool>(n, false));
    for (int s = 0; s < n; ++s)
    {
        QVector<int> open{ s };
        while (!open.isEmpty())
        {
            const int i = open.takeLast();
            for (int j = 0; j < n; ++j)
                if (leg(i, j).open && !to.at(s).at(j))
                {
                    to[s][j] = true;
                    open << j;
                }
        }
    }
    QVector<int> in;
    for (int s = 0; s < n; ++s)
    {
        QVector<int> set;
        for (int j = 0; j < n; ++j)
            if (to.at(s).at(j) && to.at(j).at(s))
                set << j;
        if (set.size() > in.size())
            in = set;
    }
    for (Light &l : m_lights)
        if (l.why == HasTurn)
            l.why = NoWay;
    if (in.size() < 2)
        return;

    const quint32 seed = m_settings.seed * 2654435761u + 1u;
    const QVector<int> first = bestRound(in, seed);
    if (first.size() < 2)
        return;
    m_round = int(first.size());
    QVector<int> path = first;
    /* Other ways round, with as long as there is for each head to turn in
       between: most of a round with a few lights, kRest bounces with many,
       and less only where no way is found. */
    if (m_settings.newEachRound && m_round > 3)
        for (int rest = qMin(kRest, m_round - qMax(1, m_round / 4)); rest >= qMax(2, qMin(kRest, m_round) / 2); --rest)
        {
            const QVector<int> more = rounds(first, kRounds, rest, seed + quint32(rest));
            if (!more.isEmpty())
            {
                path = more;
                break;
            }
        }

    const int total = int(path.size());
    m_turns.resize(total);
    for (int k = 0; k < total; ++k)
    {
        Turn &t = m_turns[k];
        t.light = path.at(k);
        m_lights[t.light].why = HasTurn;
        int back = 1;
        while (path.at((k - back + total) % total) != t.light)
            ++back;                             // (its own turn a whole route ago, at the latest)
        t.rest = back;
        const int before = (k - back + total) % total;
        t.travelMs = travelMs(t.light, path.at((before + 1) % total), path.at((k + 1) % total));
    }
}

bool BounceRoute::work(const QVector<GroupHead> &lights, const Settings &settings, bool atOnce)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr)
        return false;

    // Where each one is and how it is rigged.
    QVector<Light> now;
    now.reserve(lights.size());
    int count = 0;
    for (const GroupHead &head : lights)
    {
        Light l;
        l.head = head;
        const Fixture *fx = m_doc->fixture(head.fxi);
        AimSolver::Frame frame;
        const bool placed = passes(fx) && AimSolver::frameFor(m_doc, head, frame);
        if (placed && ++count > mostLights())
            l.why = TooMany;
        else if (placed)
        {
            l.why = HasTurn;
            l.at = frame.position;
            // As wide as its zoom goes: the look sets that, and may at any time.
            const double deg = RigHeads::beamAngle(fx, QByteArray());
            l.tanHalf = std::tan(qDegreesToRadians((deg > 0.0 ? deg : AreaCover::defaultBeamDegrees()) * 0.5));
            l.degPerSecond = MoveSpeed::degreesPerSecond(fx);
            quint64 key = 1469598103934665603ull;
            for (float v : { frame.position.x(), frame.position.y(), frame.position.z(), frame.panZeroDir,
                             frame.panOffsetDeg, frame.tiltOffsetDeg, frame.panMax, frame.tiltMax,
                             float(frame.panTurn), float(frame.floorMounted ? 1 : 0),
                             float(frame.panInvert ? 1 : 0), float(frame.tiltInvert ? 1 : 0),
                             float(l.tanHalf), float(l.degPerSecond) })
                key = mix(key, v);
            l.key = key;
        }
        now << l;
    }

    const BeamOcclusion::ModelPtr model = mp->occlusionModel(m_doc);
    const quint64 sight = model.isNull() ? 0 : model->signature();
    quint64 house = mix(1469598103934665603ull, mp->downstageEdgeY());
    for (const HouseArea &a : mp->houseAreas())
        for (float v : { a.x, a.y, a.width, a.depth, a.height, a.backHeight, float(a.kind) })
            house = mix(house, v);
    for (const NoLightZone &z : mp->noLightZones())
        for (float v : { z.x, z.y, z.width, z.depth, z.floorZ, z.height, float(z.kind) })
            house = mix(house, v);

    bool same = m_worked && settings == m_settings && house == m_house && now.size() == m_lights.size();
    for (int i = 0; same && i < now.size(); ++i)
        same = now.at(i).head == m_lights.at(i).head && now.at(i).key == m_lights.at(i).key;
    if (same && sight == m_sight && !m_opened)
        return false;

    const BeamOcclusion::Model none;
    const BeamOcclusion::Model &stage = model.isNull() ? none : *model;
    const bool settled = m_opened && sight == m_sight;
    if (same && !m_turns.isEmpty() && !settled && !atOnce)
    {
        /* Only what stands on the stage has changed (a curtain on its way):
           the same route, as long as nothing is in the way of it. A light it
           had no way for may have one now: looked at again once the stage
           stands still. */
        bool stands = true;
        for (int k = 0; stands && k < m_turns.size(); ++k)
            stands = clear(m_lights.at(m_turns.at(k).light),
                           m_lights.at(m_turns.at((k + 1) % m_turns.size()).light), stage);
        if (stands)
        {
            m_sight = sight;
            m_opened = std::any_of(m_lights.constBegin(), m_lights.constEnd(),
                                   [](const Light &l) { return l.why == NoWay; });
            return false;
        }
    }
    m_opened = false;

    const QVector<Light> lightsBefore = m_lights;
    const QVector<Leg> legsBefore = m_legs;
    const QVector<Turn> turnsBefore = m_turns;
    const int roundBefore = m_round;
    m_worked = true;
    m_settings = settings;
    m_lights = now;
    m_sight = sight;
    m_house = house;
    const int n = int(m_lights.size());
    m_legs.resize(n * n);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            m_legs[i * n + j] = look(i, j, stage);
    lay();
    if (same && settled && !atOnce && m_round <= roundBefore)
    {
        // No light more: the way it goes, it goes on.
        m_lights = lightsBefore;
        m_legs = legsBefore;
        m_turns = turnsBefore;
        m_round = roundBefore;
        return false;
    }
    ++m_workedOut;
    return true;
}

double BounceRoute::quickestMs(int held) const
{
    double most = 0.0;
    for (const Turn &t : m_turns)
        if (t.travelMs > 0.0)
            most = qMax(most, t.travelMs / double(qMax(1, t.rest - qMax(1, held))));
    return most;
}
