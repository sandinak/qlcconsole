/*
  Q Light Controller Plus
  shadowcast.h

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

#ifndef SHADOWCAST_H
#define SHADOWCAST_H

#include <QCoreApplication>
#include <QVector3D>
#include <QString>
#include <QVector>
#include <QPair>
#include <QList>

#include "qlcengine_export.h"
#include "beamocclusion.h"
#include "scenery.h"

class MonitorProperties;
class StageTarget;
class Fixture;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * The shadow a person throws on the scenery behind them, worked out the way
 * a designer asks for it (the Shadow effect, docs/design/SHADOW.md): how tall
 * it should be in, which light throws it and where to stand out.
 *
 * A light at height L, a head at height H, d from it, and the screen D from
 * it along the same line: the top of the shadow is at L + (H - L) * D / d.
 * So the place to stand for a shadow S high is d = D * (H - L) / (S - L).
 *
 * Heights are from the stage deck, metres. Main thread.
 */
class QLC_ENGINE_EXPORT ShadowCast
{
    Q_DECLARE_TR_FUNCTIONS(ShadowCast)

public:
    /** What the shadow is (the effect's "what" setting). */
    enum What
    {
        OneGiant = 0,       ///< one light, one shadow
        InColor             ///< red, green and blue from three lights
    };
    static QString whatKey();       ///< "what"
    static QString heightKey();     ///< "height", centimetres

    /** The parts of the layer's colour a light gives. */
    enum Part { Dark = 0, Red = 1, Green = 2, Blue = 4, All = 7 };

    /** A light that can throw one: it cannot point, it is a light
     *  (LightCatch::catches()), and it isn't a strip or bar, whose light is
     *  as wide as it is. */
    static bool casts(const Fixture *fx);
    /** It mixes red, green and blue. */
    static bool mixes(const Fixture *fx);

    /** Whose shadow. */
    struct Person
    {
        bool there = false;         ///< a target of the plot; false: nobody picked
        QVector3D feet;             ///< on what they stand on
        float tall = 1.75f;
    };
    /** Target @p t as it stands in the current blocking. A target that isn't
     *  a Person (a mark) stands for someone of a usual height; nullptr:
     *  someone at the middle of the stage. */
    static Person personAt(const MonitorProperties *mp, const StageTarget *t);

    /** Whether a light's beam takes in their head at the mark. */
    enum Aim
    {
        Covers = 0,
        Unpointed,          ///< nothing on the plot says where it points
        Short,              ///< the head is over the top of the beam (Light::tilt)
        Away                ///< it points somewhere else
    };

    struct Light
    {
        quint32 fixture = UINT_MAX;
        int part = Dark;
        QVector3D from;             ///< where it is
    };

    /** A shadow on the scenery: where its top lands. */
    struct Landing
    {
        bool lands = false;
        float height = 0.0f;        ///< its top; over the scenery's own with overTop
        bool overTop = false;       ///< the head runs off the top of it
        quint32 screen = UINT_MAX;  ///< the Scenery
        float screenTop = 0.0f;
        QVector3D at;               ///< the top of the shadow, at height
    };

    enum Problem
    {
        Fine = 0,
        NoLights,           ///< none in the layer can throw one
        NoScreen,           ///< nothing on the plot for it to fall on
        LightsAbove,        ///< taller than them asked for, every light is over their head
        LightsBelow,        ///< shorter than them asked for, every light is under it
        TooTall,            ///< they would stand on the light (limit: the tallest)
        TooShort,           ///< they would stand in the scenery (limit: the shortest)
        InTheWay            ///< something stands between the light, them and the scenery
    };

    struct Plan
    {
        Problem problem = NoLights;
        /** The lights to use, the first the one the mark is for. There with a
         *  problem, too: the ones that come nearest. */
        QVector<Light> lights;
        /** Where to stand (feet), with no problem. */
        QVector3D mark;
        float walk = 0.0f;          ///< from where they stand to it
        Landing shadow;             ///< on the mark
        Landing here;               ///< where they stand now
        Aim aim = Covers;
        float tilt = 0.0f;          ///< Short: how far up to tilt it, degrees
        float limit = 0.0f;
        bool there() const { return problem == Fine; }
        /** The part light @p fid plays; Dark for one that isn't in it. */
        int partOf(quint32 fid) const;
    };

    /** The scenery as it stands now, laid out for many questions. */
    explicit ShadowCast(Doc *doc);

    /** The lights of @p fixtures and the mark for a shadow @p height high of
     *  @p who: the light that asks for the least walking. */
    Plan plan(const QList<quint32> &fixtures, int what, float height, const Person &who) const;

    /** How many plans have been worked out so far (a test: none without a
     *  Shadow). */
    static quint64 workedOut();

    /** The shadow light @p fid throws of a person @p tall standing at @p feet. */
    Landing landing(quint32 fid, const QVector3D &feet, float tall) const;

    /** What the scenery is called: its name, else its kind. */
    static QString screenName(Doc *doc, quint32 sceneryId);
    /** Why there is no mark, or what to know about it: a sentence each, in
     *  the show's units; empty when there is nothing to say. @p who: the
     *  person's name ("the Witch"); empty: nobody picked. */
    static QStringList remarks(Doc *doc, const Plan &plan, int what, float height, const QString &who);

    /** @p metres in the show's units as they are paced out: to the inch, or
     *  the centimetre. */
    static QString about(double metres);

    /** Nobody stands nearer than this to a light, or to the scenery (metres). */
    static constexpr float nearLight() { return 0.6f; }
    static constexpr float nearScreen() { return 0.3f; }
    /** Two lights nearer than this throw one shadow (metres). */
    static constexpr float apart() { return 0.3f; }

private:
    struct Sheet
    {
        quint32 id;
        int kind;
        float bottom, top;          ///< of all of it
        Scenery::RayTarget target;
    };
    struct Source
    {
        quint32 fixture;
        QVector3D from, dir;
        bool pointed = false;
        float half = 0.0f;          ///< its field's half angle, degrees
        QVector<BeamOcclusion::Exclude> mounts;
    };
    /** One place to stand, for one light. */
    struct Try
    {
        bool ok = false;
        Problem why = NoScreen;
        QVector3D feet;
        Landing shadow;
        Aim aim = Covers;
        float tilt = 0.0f;
        float walk = 0.0f;
        float limit = 0.0f;
    };

    bool source(quint32 fid, Source &s) const;
    Landing land(const QVector3D &from, const QVector3D &head) const;
    bool clear(const Source &s, const QVector3D &head, const Landing &on) const;
    static void aimAt(const Source &s, const QVector3D &head, Aim &aim, float &tilt);
    /** How far sheet @p sheet is from @p from along @p dir (on the plan),
     *  met at @p z or the nearest it has to that; -1: not that way. */
    static double reach(const Sheet &sheet, const QVector3D &from, const QVector3D &dir, float z);
    /** The nearest place to @p who for light @p s, over every way it can throw. */
    Try best(const Source &s, float height, const Person &who) const;
    /** The nearest along bearing @p angle (radians, on the floor plan). */
    Try along(const Source &s, double angle, float height, const Person &who) const;
    void addColours(const QVector<Source> &sources, int first, const QVector3D &feet, float tall, Plan &out) const;

    Doc *m_doc;
    const MonitorProperties *m_mp;
    BeamOcclusion::ModelPtr m_sight;
    QVector<Sheet> m_sheets;
};

/** @} */

#endif
