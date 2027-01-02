/*
  Q Light Controller Plus
  voicelights.h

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

#ifndef VOICELIGHTS_H
#define VOICELIGHTS_H

#include <QVector>
#include <QString>
#include <QHash>

#include "qlcengine_export.h"

/** @addtogroup engine Engine
 * @{
 */

/**
 * Who is singing, how lit that makes them, and which pointing light goes to
 * whom (the Voices effect, docs/design/VOICES.md).
 *
 * People and their mics' levels, what each light that points could do for
 * each of them, and how long it has been, in; levels and aims out. No show,
 * no clock and no network in here: its rules are tested with made-up singers.
 */
class QLC_ENGINE_EXPORT VoiceLights
{
public:
    /** When the layer comes up whole, not singer by singer. */
    enum Whole
    {
        MostSing = 0,       ///< two thirds of the mics that are heard, three at least
        EveryoneSings,      ///< all of them, two at least
        NeverWhole
    };

    struct Settings
    {
        double above = 0.45;        ///< a mic's level (0..1 of the meter's 60 dB) that is singing
        double hold = 1.0;          ///< seconds under it that are still the same phrase
        double fadeUp = 0.15;       ///< seconds, dark to lit
        double fadeDown = 0.8;
        double swell = 0.3;         ///< 0..1: how much of the light is the voice's loudness
        double spill = 0.25;        ///< this far under the loudest mic is that one's voice (15 dB)
        Whole whole = MostSing;
        int each = 2;               ///< lights that point, a singer; 0: all of them, shared out
        double idle = 0.1;          ///< 0..1 of the layer's level, while nobody it is on sings

        /** By an effect's settings (voices.js), held to what makes sense. */
        static Settings fromParams(const QHash<QString, double> &values);
        /** The share of the layer's level a light has that is @p in (0..1)
         *  on whoever sings. */
        double level(double in) const { return idle + (1.0 - idle) * qBound(0.0, in, 1.0); }
    };

    struct Person
    {
        quint32 id = 0;
        double level = 0.0;         ///< the loudest of their mics, 0..1
        bool heard = false;         ///< one of them is heard: level is news
    };

    /** A light that can point: a fixture, or one arm of it. */
    struct Mover
    {
        quint64 id = 0;
        double degreesPerSecond = 450.0;
    };
    /** One of them on one person: the angles it takes. */
    struct Reach
    {
        bool can = false;           ///< it gets there, with nothing in the way
        float pan = 0.0f, tilt = 0.0f;
    };

    /** What a light that points is doing. */
    struct Held
    {
        /** Its person's place in the people of the last step(), or -1: left
         *  to the layer's own aim. */
        int person = -1;
        double open = 1.0;          ///< 0..1: 0 while it is on its way
    };

    /** @p seconds after the last one (the first: any). @p reach has a row of
     *  people.size() for each of @p movers. */
    void step(double seconds, const Settings &settings, const QVector<Person> &people,
              const QVector<Mover> &movers, const QVector<Reach> &reach);

    /** As if just made: the next step() starts where it finds everyone. */
    void reset();

    /** 0..1: the whole layer is up: everyone sings, or no mic is heard. */
    double whole() const { return m_whole; }
    /** 0..1: how lit person @p i (of the last step()'s) is. */
    double lit(int i) const { return m_lit.value(i, 0.0); }
    bool isSinging(int i) const { return m_sings.value(i, false); }
    /** None of the mics is heard: no news, so the layer plays by itself. */
    bool noNews() const { return m_noNews; }
    const Held &held(int mover) const { return m_held.at(mover); }

    /** Seconds a light's shutter takes to be shut to the eye, on its way
     *  out of one aim; and what is added to its travel to have settled. */
    static constexpr double kCloseSeconds = 0.1;
    static constexpr double kSettleSeconds = 0.12;
    /** On its way from or to somewhere not known here (the layer's own aim). */
    static constexpr double kHomeSeconds = 0.6;

private:
    struct Voice
    {
        bool sings = false;
        double quiet = 0.0;         ///< seconds since it was last loud enough
        double lit = 0.0;
        quint64 since = 0;          ///< which one it was to begin: they are served in turn
        quint32 seen = 0;
    };
    static constexpr quint32 kNobody = 0xFFFFFFFF;
    struct Light
    {
        quint32 aimed = kNobody;    ///< who it points at, kNobody: the layer's aim
        quint32 wants = kNobody;    ///< who it is for: other than aimed, it shuts first
        double open = 1.0;
        double travel = 0.0;        ///< seconds till it is there
        quint32 seen = 0;
    };
    void hear(double seconds, const Settings &settings, const QVector<Person> &people, bool first);
    void assign(const Settings &settings, const QVector<Person> &people,
                const QVector<Mover> &movers, const QVector<Reach> &reach);
    void travel(double seconds, const QVector<Person> &people, const QVector<Mover> &movers,
                const QVector<Reach> &reach, bool first);

    QHash<quint32, Voice> m_voices;
    QHash<quint64, Light> m_lights;
    QVector<double> m_lit;
    QVector<bool> m_sings;
    QVector<Held> m_held;
    double m_whole = 0.0;
    bool m_noNews = true;
    bool m_started = false;
    quint64 m_turn = 0;             ///< Voice::since
    quint32 m_step = 0;
};

/** @} */

#endif
