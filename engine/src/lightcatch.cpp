/*
  Q Light Controller Plus
  lightcatch.cpp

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

#include "lightcatch.h"
#include "monitorproperties.h"
#include "fixturerest.h"
#include "floorfollow.h"
#include "areacover.h"
#include "aimsolver.h"
#include "righeads.h"
#include "fixture.h"
#include "doc.h"

/** A floor light's own pool: the follow spot's "a foot or two". */
static const float kFloorPool = float(FloorFollow::kDefaultRadiusM);
/** The least a light's pool is taken to be (metres): a pin spot's would
 *  need a beam dead on it. */
static const float kLeastPool = 0.15f;
/** And the most (metres): a strip with no lens throws half the room, a wide
 *  wash the whole stage, and would never be out of a beam. Those count from
 *  the middle of their light, about what a PAR covers. */
static const float kMostPool = 1.2f;
/** Someone standing, from their middle to their side (metres). */
static const float kBody = 0.3f;
/** This much over or under a floor light a beam still counts as at it
 *  (metres): the tread over a step's face, the deck by a riser. */
static const float kStepHigh = 1.0f;

QString LightCatch::sourceKey() { return QStringLiteral("catches"); }
QString LightCatch::reachKey()  { return QStringLiteral("reach"); }

bool LightCatch::catches(const Fixture *fx)
{
    return FloorFollow::cannotPoint(fx) && FixtureRest::takesStrobe(fx);
}

bool LightCatch::isLight(const Fixture *fx)
{
    return FixtureRest::takesStrobe(fx);
}

/** How wide a light's own pool is taken to be, @p along from it. */
static float poolAt(float along, float tanHalf)
{
    return qBound(kLeastPool, along * tanHalf, kMostPool);
}

LightCatch::LightCatch(Doc *doc)
    : m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
}

void LightCatch::setCells(const QVector<Cell> &cells)
{
    if (cells == m_cells)
        return;
    m_cells = cells;
    m_caught = QVector<Caught>(cells.size());
    m_some = false;
    m_placed = false;
}

float LightCatch::share(float distance, float width, float pool)
{
    const float r = qMax(0.01f, pool);
    const float in = qBound(0.0f, (r + width - distance) / r, 1.0f);
    return in * in * (3.0f - 2.0f * in);    // eased in and out, no corner to see
}

void LightCatch::place(StageBeams &stage)
{
    const BeamOcclusion::Model &sight = stage.sight();
    if (m_placed && sight.signature() == m_sight)
        return;
    m_placed = true;
    m_sight = sight.signature();
    m_lights.clear();
    m_places.clear();
    m_pointers.clear();
    MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr)
        return;

    // A light's heads together, whatever order they are asked in.
    QHash<quint32, QVector<int>> of;
    QVector<quint32> order;
    for (int i = 0; i < m_cells.size(); ++i)
    {
        QVector<int> &mine = of[m_cells.at(i).fixture];
        if (mine.isEmpty())
            order << m_cells.at(i).fixture;
        mine << i;
    }
    for (quint32 fid : std::as_const(order))
    {
        const Fixture *fx = m_doc->fixture(fid);
        if (!isLight(fx) || !mp->containsFixture(fid))
            continue;
        if (!FloorFollow::cannotPoint(fx))
        {
            const QVector<int> arms = AimSolver::arms(fx);
            for (int i : of.value(fid))
                m_pointers << Pointer{ fid, int(arms.indexOf(m_cells.at(i).head)), i };
            continue;
        }
        const QVector3D centre = RigHeads::fixtureCentre(m_doc, fid);
        const bool bar = fx->heads() > 1;
        const QVector<QVector3D> heads = bar ? RigHeads::headPositions(m_doc, fid) : QVector<QVector3D>();

        Light l;
        l.fixture = fid;
        l.stands = FloorFollow::isFloorLight(m_doc, fid);
        /* A bar in the floor is a line of cells to walk along, not a light
           on something else; a single uplight there is both. */
        l.throws = !(l.stands && bar) && RigHeads::fixedThrow(m_doc, fid, l.dir);
        /* In a truss or a prop, or a lantern: it lights itself, or nothing
           says where it points. It answers over the floor under it, as a
           light standing there would. */
        const bool glows = l.glows = !l.stands && !l.throws;
        l.stands = l.stands || glows;
        l.first = int(m_places.size());
        for (int i : of.value(fid))
        {
            const int h = m_cells.at(i).head;
            Place p;
            p.at = p.head = h >= 0 && h < heads.size() ? heads.at(h) : centre;
            if (glows)
                p.at.setZ(mp->platformHeightAt(p.at.x(), p.at.y()));
            p.answer = i;
            m_places << p;
        }
        l.count = int(m_places.size()) - l.first;

        QVector3D lo = m_places.at(l.first).at, hi = lo;
        for (int k = l.first + 1; k < l.first + l.count; ++k)
        {
            const QVector3D &at = m_places.at(k).at;
            lo = QVector3D(qMin(lo.x(), at.x()), qMin(lo.y(), at.y()), qMin(lo.z(), at.z()));
            hi = QVector3D(qMax(hi.x(), at.x()), qMax(hi.y(), at.y()), qMax(hi.z(), at.z()));
        }
        const QVector3D middle = (lo + hi) * 0.5f;
        l.middle = middle;
        l.size = (hi - lo).length() * 0.5f + (l.stands ? kStepHigh : 0.0f);
        l.centre = middle;
        l.round = (hi - lo).length() * 0.5f;
        if (glows)
        {
            // Round the heads themselves, not the floor under them.
            const QVector3D &a = m_places.at(l.first).head, &b = m_places.at(l.first + l.count - 1).head;
            l.centre = (a + b) * 0.5f;
            for (int k = l.first; k < l.first + l.count; ++k)
                l.round = qMax(l.round, (m_places.at(k).head - l.centre).length());
        }

        if (l.throws || glows)
        {
            const double deg = RigHeads::beamAngle(fx, QByteArray());
            l.tanHalf = float(qTan(qDegreesToRadians((deg > 0.0 ? deg : AreaCover::defaultBeamDegrees()) * 0.5)));
        }
        if (l.throws)
        {
            QVector3D at;
            bool onFloor = false;
            StageBeams::landing(m_doc, sight, middle, l.dir, BeamOcclusion::ownMounts(mp, fid), at, onFloor);
            l.length = l.thrown = (at - middle).length();
            /* From where it is a person's height over the floor. One that
               lands on a wall, or on nothing: over the deck under there; if
               it is never that low, only where it lands counts. */
            const float floor = onFloor ? at.z() : mp->platformHeightAt(at.x(), at.y());
            const float top = floor + headHeight();
            l.from = l.length;
            if (l.dir.z() < -1e-3f)
                l.from = qBound(0.0f, (top - middle.z()) / l.dir.z(), l.length);
            else if (middle.z() <= top)
            {
                l.from = 0.0f;      // level, or up from the deck: until it is over their heads
                if (l.dir.z() > 1e-3f)
                    l.length = qMin(l.length, (top - middle.z()) / l.dir.z());
            }
            const float mid = (l.from + l.length) * 0.5f;
            const float round = (l.length - l.from) * 0.5f + l.size;
            const QVector3D thrown = middle + l.dir * mid;
            if (l.stands)
            {
                // Both: a ball round the two.
                l.size += (thrown - middle).length() * 0.5f + round;
                l.middle = (thrown + middle) * 0.5f;
            }
            else
            {
                l.middle = thrown;
                l.size = round;
            }
        }
        m_lights << l;
    }
}

void LightCatch::clear()
{
    if (!m_some)
        return;
    m_caught.fill(Caught());
    m_some = false;
}

bool LightCatch::between(const BeamOcclusion::Model &sight, QVector3D a, QVector3D b) const
{
    if (sight.isEmpty())
        return false;
    const MonitorProperties *mp = m_doc->monitorProperties();
    a.setZ(qMax(a.z(), mp->platformHeightAt(a.x(), a.y()) + 1.0f));
    b.setZ(qMax(b.z(), mp->platformHeightAt(b.x(), b.y()) + 1.0f));
    if ((b - a).lengthSquared() < 1e-4f)
        return false;
    const BeamOcclusion::Hit hit = sight.segment(a, b);
    return hit.blocked && (hit.kind & (BeamOcclusion::Drapes | BeamOcclusion::Walls)) != 0;
}

/** The nearest two points of the lines @p p + s @p u (0..@p sMax) and
 *  @p q + t @p v (@p tMin..@p tMax), u and v unit vectors. */
static void nearest(const QVector3D &p, const QVector3D &u, float sMax,
                    const QVector3D &q, const QVector3D &v, float tMin, float tMax,
                    float &s, float &t)
{
    const QVector3D w = p - q;
    const float b = QVector3D::dotProduct(u, v);
    const float d = QVector3D::dotProduct(u, w);
    const float e = QVector3D::dotProduct(v, w);
    const float den = 1.0f - b * b;
    s = den > 1e-5f ? qBound(0.0f, (b * e - d) / den, sMax) : 0.0f;
    t = qBound(tMin, b * s + e, tMax);
    s = qBound(0.0f, b * t - d, sMax);
    t = qBound(tMin, b * s + e, tMax);
}

/** share() by the distance squared: most of a wall of pixels is out of a
 *  beam's reach, and needs no square root to say so. */
static float shareAt(float squared, float width, float pool)
{
    const float reach = qMax(0.01f, pool) + width;
    return squared >= reach * reach ? 0.0f : LightCatch::share(std::sqrt(squared), width, pool);
}

const QVector<LightCatch::Caught> &LightCatch::beams(StageBeams &stage, int source,
                                                     const QList<quint32> &movers, double reach)
{
    place(stage);
    QVector<StageBeams::Beam> lit;
    const bool any = source == AnyBeam || movers.isEmpty();
    const QList<quint32> &from = any ? stage.movers() : movers;
    for (quint32 fid : from)
        for (const StageBeams::Beam &b : stage.beamsOf(fid))
            if (b.level > 0.0f && (b.moving || !any))
                lit << b;
    clear();
    if (lit.isEmpty() || m_lights.isEmpty())
        return m_caught;

    const BeamOcclusion::Model &sight = stage.sight();
    const float wide = float(qBound(0.05, reach, 10.0));
    m_colour.fill(QVector3D(), m_caught.size());
    m_weight.fill(0.0f, m_caught.size());
    for (const StageBeams::Beam &b : std::as_const(lit))
    {
        const float reachM = b.lands ? (b.at - b.origin).length() : StageBeams::reach();
        const QVector3D end = b.origin + b.dir * reachM;
        for (const Light &l : std::as_const(m_lights))
        {
            // Nowhere near it: passed over whole.
            const float along = qBound(0.0f, QVector3D::dotProduct(l.middle - b.origin, b.dir), reachM);
            const float gap = (l.middle - (b.origin + b.dir * along)).length();
            const float pool = l.throws ? poolAt(l.length, l.tanHalf) : 0.0f;
            const float most = qMax(pool, l.stands ? kFloorPool : 0.0f) * wide;
            if (gap > l.size + (along + l.size) * b.tanHalf + most)
                continue;

            int blocked = -1;       // asked once a light, when it matters
            auto inTheWay = [&](const QVector3D &from, const QVector3D &to) {
                if (blocked < 0)
                    blocked = between(sight, from, to) ? 1 : 0;
                return blocked == 1;
            };
            for (int k = l.first; k < l.first + l.count; ++k)
            {
                const Place &p = m_places.at(k);
                float best = 0.0f;
                if (l.stands)
                {
                    /* Where it stands: from the beam's middle, or from the
                       middle of where it lands (a step's bar is on the face,
                       the beam on the tread). */
                    const float s = qBound(0.0f, QVector3D::dotProduct(p.at - b.origin, b.dir), reachM);
                    float w = shareAt((p.at - (b.origin + b.dir * s)).lengthSquared(), s * b.tanHalf, kFloorPool * wide);
                    if (b.lands && w < 1.0f)
                    {
                        const float x = p.at.x() - end.x(), y = p.at.y() - end.y();
                        const float over = qMax(0.0f, std::fabs(p.at.z() - end.z()) - kStepHigh);
                        w = qMax(w, shareAt(x * x + y * y + over * over, reachM * b.tanHalf, kFloorPool * wide));
                    }
                    if (w > 0.0f && !inTheWay(b.origin + b.dir * qMax(0.0f, s - 0.6f), p.at))
                        best = w;
                }
                if (l.throws && best < 1.0f)
                {
                    /* Its own light: where the two cross, or come nearest,
                       between a person's height and where it lands; and where
                       it lands, its widest. */
                    float s = 0.0f, t = 0.0f;
                    nearest(b.origin, b.dir, reachM, p.at, l.dir, l.from, l.length, s, t);
                    for (int look = 0; look < 2; ++look)
                    {
                        if (look == 1)
                        {
                            t = l.length;
                            s = qBound(0.0f, QVector3D::dotProduct(p.at + l.dir * t - b.origin, b.dir), reachM);
                        }
                        const QVector3D mine = p.at + l.dir * t;
                        const float d = (mine - (b.origin + b.dir * s)).length();
                        const float w = share(d, s * b.tanHalf, poolAt(t, l.tanHalf) * wide);
                        if (w > best && !inTheWay(b.origin + b.dir * qMax(0.0f, s - 0.6f),
                                                  p.at + l.dir * qMax(0.0f, t - 0.3f)))
                            best = w;
                    }
                }
                if (best <= 0.0f)
                    continue;
                const float w = best * b.level;
                Caught &c = m_caught[p.answer];
                c.level = qMax(c.level, w);
                m_colour[p.answer] += QVector3D(b.r, b.g, b.b) * w;
                m_weight[p.answer] += w;
                m_some = true;
            }
        }
    }
    if (m_some)
        for (int i = 0; i < m_caught.size(); ++i)
            if (m_weight.at(i) > 0.0f)
            {
                const QVector3D c = m_colour.at(i) / m_weight.at(i);
                const float peak = qMax(1e-4f, qMax(c.x(), qMax(c.y(), c.z())));
                m_caught[i].r = c.x() / peak;
                m_caught[i].g = c.y() / peak;
                m_caught[i].b = c.z() / peak;
            }
    return m_caught;
}

const QVector<LightCatch::Caught> &LightCatch::person(StageBeams &stage, bool there, const QVector3D &at,
                                                      double reach)
{
    place(stage);
    clear();
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (!there || mp == nullptr)
        return m_caught;
    const float wide = float(qBound(0.05, reach, 10.0));
    const float floor = mp->platformHeightAt(at.x(), at.y());
    const QVector3D foot(at.x(), at.y(), floor);
    for (const Light &l : std::as_const(m_lights))
        for (int k = l.first; k < l.first + l.count; ++k)
        {
            const Place &p = m_places.at(k);
            float best = 0.0f;
            // As the follow spot's floor lights: over the floor, whatever the height.
            if (l.stands)
                best = float(FloorFollow::level(std::hypot(double(p.at.x() - at.x()), double(p.at.y() - at.y())),
                                                FloorFollow::kDefaultRadiusM * double(wide)));
            if (l.throws)
                // Any part of them: their feet, their middle, their face.
                for (float high : { 0.2f, 0.9f, 1.5f })
                {
                    const QVector3D body = foot + QVector3D(0.0f, 0.0f, high);
                    const float t = QVector3D::dotProduct(body - p.at, l.dir);
                    if (t <= 0.0f || t > l.length + kBody)
                        continue;   // behind it, or past what its light lands on
                    const float d = (body - (p.at + l.dir * t)).length();
                    best = qMax(best, share(d, kBody, poolAt(t, l.tanHalf) * wide));
                }
            if (best <= 0.0f)
                continue;
            m_caught[p.answer].level = best;
            m_some = true;
        }
    return m_caught;
}

const QVector<LightCatch::Caught> &LightCatch::point(StageBeams &stage, const QVector3D &at, float size)
{
    place(stage);
    clear();
    const BeamOcclusion::Model &sight = stage.sight();
    const float wide = qMax(0.05f, size);
    // Straight at the house: what a light with no throw of its own shows it.
    static const QVector3D kHouse(0.0f, 1.0f, 0.0f);
    for (const Light &l : std::as_const(m_lights))
    {
        for (int k = l.first; k < l.first + l.count; ++k)
            m_caught[m_places.at(k).answer].r = 1.0f;
        m_some = true;

        // Nowhere near it: passed over whole.
        const bool floor = l.stands && !l.glows;
        const QVector3D dir = l.glows ? kHouse : l.dir;
        const float reach = l.glows ? StageBeams::reach() : l.thrown + wide;
        const QVector3D from = at - l.centre;
        const bool nearUnder = floor && std::hypot(from.x(), from.y()) < l.round + wide + kFloorPool;
        const float along = qBound(0.0f, QVector3D::dotProduct(from, dir), reach);
        const bool nearLight = (l.throws || l.glows)
                               && (from - dir * along).length() < l.round + wide + kMostPool;
        if (!nearUnder && !nearLight)
            continue;

        int blocked = -1;       // asked once a light, when it matters
        for (int k = l.first; k < l.first + l.count; ++k)
        {
            const Place &p = m_places.at(k);
            float best = 0.0f;
            if (nearUnder)
            {
                const float x = p.head.x() - at.x(), y = p.head.y() - at.y();
                best = shareAt(x * x + y * y, wide, kFloorPool);
            }
            if (nearLight && best < 1.0f)
            {
                const QVector3D to = at - p.head;
                const float s = qBound(0.0f, QVector3D::dotProduct(to, dir), reach);
                best = qMax(best, shareAt((to - dir * s).lengthSquared(), wide, poolAt(s, l.tanHalf)));
            }
            if (best <= 0.0f)
                continue;
            if (blocked < 0)
                blocked = between(sight, at, p.head) ? 1 : 0;
            if (blocked == 0)
                m_caught[p.answer].level = best;
        }
    }
    for (const Pointer &p : std::as_const(m_pointers))
    {
        const QVector<StageBeams::Beam> &beams = stage.beamsOf(p.fixture);
        Caught &c = m_caught[p.answer];
        if (beams.isEmpty())
            continue;
        c.r = 1.0f;
        m_some = true;
        for (int i = 0; i < beams.size(); ++i)
        {
            if (p.beam >= 0 && p.beam < beams.size() && p.beam != i)
                continue;
            const StageBeams::Beam &b = beams.at(i);
            const float s = QVector3D::dotProduct(at - b.origin, b.dir);
            if (s <= 0.0f)
                continue;           // behind it
            const float w = shareAt((at - b.origin - b.dir * s).lengthSquared(), qMax(kLeastPool, s * b.tanHalf), wide);
            if (w > c.level && !between(sight, b.origin, at))
                c.level = w;
        }
    }
    return m_caught;
}
