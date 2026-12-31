/*
  Q Light Controller Plus
  flight.h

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

#ifndef FLIGHT_H
#define FLIGHT_H

#include <QVector3D>
#include <QVector>
#include <QString>
#include <QList>
#include <QMap>

#include "qlcengine_export.h"

class Doc;
class Scene;
class QLCPalette;
class StageTarget;
class MonitorProperties;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Where a thrown ball of light is (the Throw effect, docs/design/THROW.md):
 * it gathers where it starts (Wind Up), flies to where it lands, a straight
 * line with the Arc on top, and is down. Worked out from the time alone,
 * never from chance, so the effect, the plot and the page agree and a
 * picture of a cue at any time is right.
 *
 * Pure but for ends() and slowestS(), which read the plot. Main thread.
 */
class QLC_ENGINE_EXPORT Flight
{
public:
    enum Stage { WindUp = 0, Flying, Landed };
    /** The effect's When It Lands. */
    enum Lands { Bursts = 0, Stays, GoesOut };

    /** The effect's settings, by its own names (throw.js). */
    struct Settings
    {
        double windUpS = 0.3;
        double flightS = 1.1;
        double trailS = 0.35;
        float sizeM = 0.6096f;      ///< 2': a light within this of the ball has all of it
        float arcM = 0.9144f;       ///< 3', at the middle of the way
        int lands = Bursts;

        double landS() const { return windUpS + flightS; }
        /** From the GO until the last light has gone back; Stays: until it
         *  is down (it never ends by itself). */
        double endS() const;
    };
    /** How long the ring of a burst runs (seconds). */
    static constexpr double burstS() { return 0.6; }

    /** The settings from the look's effect values; what it doesn't have is
     *  the script's default. @p cueS, seconds: the cue's own time, for one
     *  timed by it (it lands as that is up); 0 or less: there is none, and
     *  the Flight Time stands. A QMap or a QHash of name to value. */
    template <typename Map>
    static Settings fromParams(const Map &v, double cueS = 0.0)
    {
        return fromValues(v.value(QStringLiteral("windUp"), 0.3), v.value(QStringLiteral("flightTime"), 1.1),
                          v.value(QStringLiteral("trail"), 0.35), v.value(QStringLiteral("size"), 60.96),
                          v.value(QStringLiteral("arc"), 91.44), v.value(landsKey(), 0.0),
                          v.value(QStringLiteral("timedBy"), 0.0) >= 0.5 ? cueS : 0.0);
    }
    static QString landsKey() { return QStringLiteral("lands"); }
    /** Its light stays where it landed: it plays until its layer goes. */
    template <typename Map>
    static bool stays(const Map &v) { return int(v.value(landsKey(), 0.0) + 0.5) == Stays; }

    struct Place
    {
        QVector3D at;               ///< metres
        int stage = WindUp;
        double since = 0.0;         ///< seconds in this stage
        double way = 0.0;           ///< 0..1: how far along it is
    };
    /** Where it is @p seconds after it was thrown, from @p from to @p to. */
    static Place at(const QVector3D &from, const QVector3D &to, const Settings &s, double seconds);
    /** The way it goes, @p steps + 1 points from one end to the other. */
    static QVector<QVector3D> path(const QVector3D &from, const QVector3D &to, float arcM, int steps);

    /** Where it is thrown from and to. */
    struct Ends
    {
        QVector3D from, to;
        bool above = false;         ///< nobody throws it: it drops from above(), straight down
        bool aimed = false;         ///< @p to is a target; else centre stage
    };
    /** From @p from (null, or off stage: from above where it lands) to where
     *  an Aim at @p to points (null: centre stage), in the current blocking. */
    static Ends ends(const MonitorProperties *props, const StageTarget *from, const StageTarget *to);
    /** @p s as it flies between @p e: what falls from over where it lands
     *  goes straight down, no Arc. */
    static Settings between(const Ends &e, Settings s)
    {
        if (e.above)
            s.arcM = 0.0f;
        return s;
    }
    /** How high over where it lands one that nobody throws starts (metres). */
    static constexpr float above() { return 5.0f; }

    /** The effect's own target slot that says who throws it. */
    static QString fromSlot() { return QStringLiteral("from"); }
    /** Who throws @p effect's ball: null, nobody. */
    static StageTarget *thrower(Doc *doc, const QLCPalette *effect);
    /** What @p scene's ball lands on: its first Aim look's target. */
    static StageTarget *lander(Doc *doc, const Scene *scene);

    /** The shortest Flight Time (seconds, to a tenth) every one of
     *  @p movers can hold its beam on the ball all the way with, by the
     *  speeds the app knows its lights by (MoveSpeed), and the light that
     *  sets it. 0: none of them points at anything; never(): @p slowest can't
     *  hold it to the end however slow it goes (it can't point there, or has
     *  to turn right round on the way). */
    static double slowestS(Doc *doc, const QList<quint32> &movers, const Ends &ends, const Settings &s,
                           quint32 *slowest = nullptr);
    /** The Flight Times it is asked for. */
    static constexpr double leastS() { return 0.2; }
    static constexpr double mostS() { return 10.0; }
    static constexpr double never() { return 1000.0; }

private:
    static Settings fromValues(double windUp, double flight, double trail, double sizeCm, double arcCm,
                               double lands, double cueS);
};

/** @} */

#endif
