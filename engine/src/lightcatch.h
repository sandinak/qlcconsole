/*
  Q Light Controller Plus
  lightcatch.h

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

#ifndef LIGHTCATCH_H
#define LIGHTCATCH_H

#include <QByteArray>
#include <QVector3D>
#include <QVector>
#include <QHash>
#include <QList>

#include "qlcengine_export.h"
#include "beamocclusion.h"
#include "stagebeams.h"

class Doc;
class Fixture;

/** @addtogroup engine Engine
 * @{
 */

/**
 * How much of each light that cannot point is where a moving beam, or a
 * person, is now (the Catch effect, docs/design/CATCH.md): the follow
 * spot's floor lights (FloorFollow) made general -- any fixed light, and
 * beams as well as a person.
 *
 * Where a fixed light COUNTS FROM:
 *  - a light in or on the floor (FloorFollow::isFloorLight(): a step bar, an
 *    uplight) from where it stands, a bar cell by cell;
 *  - any other from its own light: the beam it throws (RigHeads::fixedThrow()
 *    and its beam angle) where it lands, and between there and a person's
 *    height over it, so it counts for a beam that crosses its light on the
 *    people in it, not only one that lands on the same boards. An uplight on
 *    the deck has both.
 *
 * The share (0..1) is 1 with the moving beam's edge at the middle of the
 * fixed light's own pool, and falls to 0 as the two come apart; times how lit
 * the beam is. A person: for a floor light, FloorFollow::level() itself; for
 * any other, how far into its light they stand. A closed drape or a wall
 * between the two is in the way.
 *
 * Main thread. Worked out for the lights near a beam only: the rest are
 * passed over a whole light at a time.
 */
class QLC_ENGINE_EXPORT LightCatch
{
public:
    /** What it catches (the effects' "catches" setting). */
    enum Source
    {
        LayerBeams = 0,     ///< the moving lights of its own layer, still or not; with none there, any
        AnyBeam,            ///< every light of the show that can point, while it moves
        Person              ///< the layer's Aim target, as the follow spot's floor lights
    };
    static QString sourceKey();     ///< "catches"
    static QString reachKey();      ///< "reach", percent

    /** A light that catches: it cannot point, and it is a light -- not a
     *  curtain, a relay, a flame, a hazer or a laser (FixtureRest::takesStrobe()). */
    static bool catches(const Fixture *fx);
    /** A light, whether it can point or not: what a Throw runs on. */
    static bool isLight(const Fixture *fx);

    /** One head of a light: (fixture, head). */
    struct Cell
    {
        quint32 fixture;
        int head;
        bool operator==(const Cell &o) const { return fixture == o.fixture && head == o.head; }
    };
    /** What one has caught. The colour is the beams', each by its share. */
    struct Caught
    {
        float level = 0.0f;
        float r = 0.0f, g = 0.0f, b = 0.0f;
        bool operator==(const Caught &o) const
        { return level == o.level && r == o.r && g == o.g && b == o.b; }
    };

    explicit LightCatch(Doc *doc);

    /** The heads to work out, in the order of the answers. */
    void setCells(const QVector<Cell> &cells);
    /** Where they are may have changed: found again at the next answer. */
    void moved() { m_placed = false; }

    /** What each head has caught of the beams of @p movers (LayerBeams with
     *  none that can point, and AnyBeam: every one in the show that moves,
     *  StageBeams::Beam::moving -- a wash parked on the stage would hold
     *  everything it covers up). */
    const QVector<Caught> &beams(StageBeams &stage, int source, const QList<quint32> &movers, double reach);
    /** What each has caught of someone standing at @p at (metres; only where
     *  on the stage counts); @p there false: nobody. */
    const QVector<Caught> &person(StageBeams &stage, bool there, const QVector3D &at, double reach);
    /** How much each answers a ball of light in the air at @p at that isn't
     *  there (Throw, docs/design/THROW.md), full within @p size of it
     *  (metres) and eased out over its own pool:
     *   - a light that can point by how far the ball is from its real beam
     *     (StageBeams), lit or not;
     *   - one in or on the floor by how far it stands from the spot under
     *     the ball, a bar cell by cell;
     *   - any other by how far the ball is from its own light, at any
     *     height, a bar cell by cell; one with no throw of its own (in a
     *     truss, a lantern) as if it faced the house.
     *  Caught::r is 1 for a head that has a place on the plot. A closed
     *  drape or a wall between the two is in the way. */
    const QVector<Caught> &point(StageBeams &stage, const QVector3D &at, float size);

    /** The share of a light whose pool is @p pool wide (its radius, metres)
     *  for something @p width wide with its middle @p distance from the
     *  pool's: 1 when its edge is on the pool's middle, 0 when they part. */
    static float share(float distance, float width, float pool);

    /** How high over the floor people are lit (metres). */
    static constexpr float headHeight() { return 1.7f; }

private:
    struct Place
    {
        QVector3D at;       ///< where it counts from: where the head is, or the floor under it
        QVector3D head;     ///< where the head is
        int answer;         ///< its place in m_caught
    };
    struct Light
    {
        quint32 fixture;
        int first, count;           ///< its heads, in m_places
        bool stands = false;        ///< counts from where it stands
        bool throws = false;        ///< counts from its own light
        QVector3D dir;              ///< where that goes
        float length = 0.0f;        ///< how far, to where it lands
        float from = 0.0f;          ///< where along it people's heights begin
        float tanHalf = 0.0f;
        QVector3D middle;           ///< a ball round all of it, to pass it over
        float size = 0.0f;
        bool glows = false;         ///< no throw of its own: over the floor under it
        QVector3D centre;           ///< a ball round its heads alone
        float round = 0.0f;
        float thrown = 0.0f;        ///< how far its light goes, to what it lands on
    };
    /** A head of a light that can point. */
    struct Pointer
    {
        quint32 fixture;
        int beam;                   ///< which of the light's beams (its arm); -1: the best of them
        int answer;
    };
    void place(StageBeams &stage);
    void clear();
    /** A closed drape or a wall is between @p a and @p b: looked for over
     *  the floor there, so the deck and the risers are not. */
    bool between(const BeamOcclusion::Model &sight, QVector3D a, QVector3D b) const;

    Doc *m_doc;
    QVector<Cell> m_cells;
    QVector<Light> m_lights;
    QVector<Place> m_places;
    QVector<Pointer> m_pointers;
    QVector<Caught> m_caught;
    QVector<QVector3D> m_colour;    ///< scratch: each head's colours, summed by share
    QVector<float> m_weight;        ///< scratch: and the shares
    bool m_placed = false;
    bool m_some = false;            ///< m_caught holds something
    quint64 m_sight = 0;            ///< the stage it was placed on
};

/** @} */

#endif
