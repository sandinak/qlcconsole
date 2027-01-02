/*
  Q Light Controller Plus
  bounceroute.h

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

#ifndef BOUNCEROUTE_H
#define BOUNCEROUTE_H

#include <QVector3D>
#include <QString>
#include <QHash>
#include <QVector>
#include <QList>

#include "qlcengine_export.h"
#include "beamocclusion.h"
#include "grouphead.h"

class Doc;
class Fixture;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The way one beam goes from light to light (the Bounce effect,
 * docs/design/BOUNCE.md): a round of moving lights, each shining on the next.
 *
 * A light may pass it to another when
 *  - its head can point there (AimSolver);
 *  - nothing on the stage is in between (BeamOcclusion), the light's own
 *    mount and what holds the other one up apart;
 *  - the beam, which goes on past the light it lands on, does not come down
 *    where the audience is (unless Settings::intoHouse), and crosses no
 *    place that must stay dark (NoLightZone).
 *
 * The round has one turn a light, and the next round is another way through
 * the same lights, or the same one again. In another way every head has to
 * turn between its turns: the round is laid out so each has as many bounces
 * as can be to do it in (Turn::rest), whatever the tempo. So the route is
 * the same at any tempo, and how fast the heads keep up is a sum
 * (quickestMs()), not a guess.
 *
 * The same lights, stage and settings give the same route, every run. Main
 * thread. Worked out once, and again only when one of them changes; a stage
 * that changes under it leaves it as it is while every leg of it is still
 * clear; when a curtain has opened and there is a way for more lights now,
 * it is worked out again once the stage stands still.
 */
class QLC_ENGINE_EXPORT BounceRoute
{
public:
    struct Settings
    {
        bool newEachRound = true;   ///< another way every round; false: the same one, no head moves
        bool intoHouse = false;     ///< a beam may come down in the house
        quint32 seed = 1;           ///< which route: another number, another way

        bool operator==(const Settings &o) const
        { return newEachRound == o.newEachRound && intoHouse == o.intoHouse && seed == o.seed; }
        bool operator!=(const Settings &o) const { return !(*this == o); }
    };

    /** The settings of an effect (its "path", "house" and "pattern"). A
     *  pattern of 0 is @p own: the effect's id, so two Bounces go two ways. */
    static Settings settingsFrom(const QHash<QString, double> &params, quint32 own);

    /** One bounce: light() shines on the light of the next turn (the last
     *  turn's, on the first one's). */
    struct Turn
    {
        int light = -1;             ///< its place in the lights handed over
        int rest = 0;               ///< bounces since its last turn began
        double travelMs = 0.0;      ///< what its head needs to get here from where that one pointed
    };

    /** Why a light has no turn. */
    enum Why
    {
        HasTurn = 0,
        NotOnPlot,                  ///< no place on the plot, so nowhere to shine on
        NoWay,                      ///< no other light it can pass to and be reached from
        TooMany                     ///< past the first mostLights()
    };

    /** A light that can pass a beam on: it points, and it is a light -- not
     *  a laser, a flame, a hazer (StageBeams::movers()' rule). */
    static bool passes(const Fixture *fx);

    /** The heads of @p fids that point on their own: one a fixture, one an
     *  arm of a fixture with arms, those that pass() only, in order. */
    static QVector<GroupHead> headsOf(const Doc *doc, const QList<quint32> &fids);

    explicit BounceRoute(Doc *doc);

    /** Work the route out for @p lights, if anything it goes by has
     *  changed. True when there is a new one. @p atOnce: nothing is on
     *  stage by it (a page that tells of it), so no route is kept because it
     *  still stands. */
    bool work(const QVector<GroupHead> &lights, const Settings &settings, bool atOnce = false);

    /** The route: it starts again after the last one. Empty with fewer than
     *  two lights that can pass it on. */
    const QVector<Turn> &turns() const { return m_turns; }
    /** How many lights have a turn: the length of a round. */
    int round() const { return m_round; }
    /** Where light @p i is (metres): what the one before it shines on. */
    QVector3D at(int i) const { return m_lights.at(i).at; }
    Why why(int i) const { return m_lights.at(i).why; }

    /** Light @p i may pass the beam to light @p j. */
    bool mayPass(int i, int j) const;

    /** Light @p i can put its beam on @p point: it reaches, and nothing is
     *  in the way (the last bounce of a run, on the layer's Aim target). */
    bool lights(int i, const QVector3D &point) const;

    /** The shortest time between two bounces (ms) at which every head is
     *  there in time, with @p held bounces up at once, by MoveSpeed. 0: at
     *  any speed, no head has to move. */
    double quickestMs(int held = 1) const;

    /** How many routes were worked out (tests: one, while nothing changes). */
    quint64 workedOut() const { return m_workedOut; }

    /** People in the house are kept out of a beam up to this far over the
     *  floor there (metres). */
    static constexpr float houseHeight() { return 2.2f; }

    /** How much slower a real head may be than MoveSpeed has it: it starts
     *  and brakes, and nobody prints its speed. What a light is given to
     *  turn in, and how fast a rig is said to keep up, go by that. */
    static constexpr double careful() { return 2.5; }

    /** As many lights as a route is worked out for: every one of them is
     *  looked at from every other. */
    static constexpr int mostLights() { return 64; }

private:
    struct Light
    {
        GroupHead head;
        QVector3D at;
        Why why = NotOnPlot;
        double tanHalf = 0.0;
        double degPerSecond = 450.0;
        quint64 key = 0;            ///< how it is rigged, to see a change
    };
    struct Leg
    {
        bool open = false;
        float pan = 0.0f, tilt = 0.0f;      ///< the head's degrees
        float length = 0.0f;
        float weight = 0.0f;                ///< how much it is worth taking
    };
    const Leg &leg(int i, int j) const { return m_legs.at(i * m_lights.size() + j); }
    Leg look(int i, int j, const BeamOcclusion::Model &sight) const;
    bool clear(const Light &from, const Light &to, const BeamOcclusion::Model &sight) const;
    bool intoHouse(const Light &from, const Light &to, const BeamOcclusion::Model &sight) const;
    /** How good going from @p a over @p b to @p c looks: a beam that comes
     *  back along itself is no bounce. */
    float turning(int a, int b, int c) const;
    double travelMs(int light, int to, int then) const;
    void lay();
    QVector<int> bestRound(const QVector<int> &in, quint32 seed) const;
    QVector<int> rounds(const QVector<int> &first, int count, int rest, quint32 seed) const;

    Doc *m_doc;
    QVector<Light> m_lights;
    QVector<Leg> m_legs;
    Settings m_settings;
    QVector<Turn> m_turns;
    int m_round = 0;
    bool m_worked = false;
    quint64 m_sight = 0;            ///< the stage it was last looked at on
    bool m_opened = false;          ///< that changed: a light with no way may have one now
    quint64 m_house = 0;            ///< the house and what must stay dark
    quint64 m_workedOut = 0;
};

/** @} */

#endif
