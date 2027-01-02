/*
  Q Light Controller Plus
  voicelights.cpp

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

#include <algorithm>
#include <cmath>

#include "voicelights.h"

namespace
{
/* Who sings goes on singing a little under where they began, or a level on
   the line would switch them on and off. */
constexpr double kStaysUnder = 0.05;
constexpr double kStaysInSpill = 0.08;
/* Loud: 9 dB under the top of the meter. */
constexpr double kLoud = 0.85;

/** @p now towards @p want, dark to lit in @p seconds. */
double eased(double now, double want, double step, double seconds)
{
    if (seconds <= 0.0)
        return want;
    const double by = step / seconds;
    return now < want ? qMin(want, now + by) : qMax(want, now - by);
}
}

VoiceLights::Settings VoiceLights::Settings::fromParams(const QHash<QString, double> &values)
{
    auto of = [&values](const char *key, double fallback, double least, double most) {
        const double v = values.value(QLatin1String(key), fallback);
        return std::isfinite(v) ? qBound(least, v, most) : fallback;
    };
    Settings s;
    s.above = of("above", 45.0, 1.0, 100.0) / 100.0;
    s.hold = of("hold", s.hold, 0.0, 30.0);
    s.fadeUp = of("fadeUp", s.fadeUp, 0.0, 30.0);
    s.fadeDown = of("fadeDown", s.fadeDown, 0.0, 30.0);
    s.swell = of("swell", 30.0, 0.0, 100.0) / 100.0;
    // In dB there; a mic's 0..1 is 60 of them.
    s.spill = of("spill", 15.0, 1.0, 60.0) / 60.0;
    s.whole = Whole(int(std::lround(of("whole", 0.0, 0.0, 2.0))));
    s.each = int(std::lround(of("each", 2.0, 0.0, 4.0)));
    s.idle = of("idle", 10.0, 0.0, 100.0) / 100.0;
    return s;
}

void VoiceLights::reset()
{
    *this = VoiceLights();
}

void VoiceLights::step(double seconds, const Settings &settings, const QVector<Person> &people,
                       const QVector<Mover> &movers, const QVector<Reach> &reach)
{
    const bool first = !m_started;
    m_started = true;
    ++m_step;
    const double by = std::isfinite(seconds) ? qBound(0.0, seconds, 1.0) : 0.0;
    hear(by, settings, people, first);
    const bool known = reach.size() == movers.size() * people.size();
    Q_ASSERT(known);
    m_held = QVector<Held>(movers.size());
    if (!known)
        return;
    for (const Mover &m : movers)
        m_lights[m.id].seen = m_step;
    m_lights.removeIf([this](const std::pair<const quint64 &, Light &> &l) { return l.second.seen != m_step; });
    assign(settings, people, movers, reach);
    travel(by, people, movers, reach, first);
}

void VoiceLights::hear(double seconds, const Settings &s, const QVector<Person> &people, bool first)
{
    double loudest = 0.0;
    int heard = 0;
    for (const Person &p : people)
        if (p.heard)
        {
            loudest = qMax(loudest, p.level);
            ++heard;
        }
    m_noNews = heard == 0;

    m_lit = QVector<double>(people.size(), 0.0);
    m_sings = QVector<bool>(people.size(), false);
    int singing = 0;
    for (int i = 0; i < people.size(); ++i)
    {
        const Person &p = people.at(i);
        Voice &v = m_voices[p.id];
        v.seen = m_step;
        const double line = s.above - (v.sings ? kStaysUnder : 0.0);
        const double spill = loudest - s.spill - (v.sings ? kStaysInSpill : 0.0);
        if (p.heard && p.level > 0.0 && p.level >= line && p.level >= spill)
        {
            if (!v.sings)
                v.since = ++m_turn;
            v.sings = true;
            v.quiet = 0.0;
        }
        else if (v.sings)
        {
            v.quiet += seconds;
            v.sings = v.quiet < s.hold;
        }
        double want = 0.0;
        if (v.sings)
        {
            const double loud = qBound(0.0, (p.level - s.above) / qMax(0.05, kLoud - s.above), 1.0);
            want = 1.0 - qBound(0.0, s.swell, 1.0) * (1.0 - loud);
            ++singing;
        }
        v.lit = first ? want : eased(v.lit, want, seconds, want > v.lit ? s.fadeUp : s.fadeDown);
        m_lit[i] = v.lit;
        m_sings[i] = v.sings;
    }
    m_voices.removeIf([this](const std::pair<const quint32 &, Voice &> &v) { return v.second.seen != m_step; });

    bool all = m_noNews;
    if (s.whole == MostSing)
        all = all || singing >= qMax(3, (2 * heard + 2) / 3);
    else if (s.whole == EveryoneSings)
        all = all || singing >= qMax(2, heard);
    const double want = all ? 1.0 : 0.0;
    m_whole = first ? want : eased(m_whole, want, seconds, all ? s.fadeUp : s.fadeDown);
}

void VoiceLights::assign(const Settings &s, const QVector<Person> &people,
                         const QVector<Mover> &movers, const QVector<Reach> &reach)
{
    const int n = int(people.size());
    QHash<quint32, int> at;
    for (int i = 0; i < n; ++i)
        at.insert(people.at(i).id, i);

    if (m_noNews)
    {
        // No news: they are the layer's.
        for (const Mover &m : movers)
            m_lights[m.id].wants = kNobody;
        return;
    }

    /* Nobody to go to any more (their mic was taken off, or they are not in
       this layer): the layer's. Out of its reach where they are now: free
       for somebody else, and it stays till then. */
    QVector<int> holds(movers.size(), -1);
    for (int m = 0; m < movers.size(); ++m)
    {
        Light &l = m_lights[movers.at(m).id];
        const int who = at.value(l.wants, -1);
        if (who < 0)
            l.wants = kNobody;
        else if (m_sings.at(who) && reach.at(m * n + who).can)
            holds[m] = who;
    }

    // Who sings, first come first served; and how many each may have.
    QVector<int> singers;
    for (int i = 0; i < n; ++i)
        if (m_sings.at(i))
            singers << i;
    if (singers.isEmpty() || movers.isEmpty())
        return;
    std::sort(singers.begin(), singers.end(), [this, &people](int a, int b) {
        return m_voices.value(people.at(a).id).since < m_voices.value(people.at(b).id).since;
    });
    QVector<int> share(n, 0), has(n, 0);
    const int fair = int(movers.size() / singers.size()), over = int(movers.size() % singers.size());
    for (int k = 0; k < singers.size(); ++k)
        share[singers.at(k)] = fair + (k < over ? 1 : 0);
    if (s.each > 0)
        for (int who : std::as_const(singers))
            share[who] = qMin(share.at(who), s.each);
    for (int who : std::as_const(holds))
        if (who >= 0)
            ++has[who];

    // The least way to go from where each one points now.
    auto way = [&](int m, int who) {
        const Light &l = m_lights[movers.at(m).id];
        const int from = at.value(l.aimed, -1);
        if (from < 0)
            return 1e6;             // from somewhere not known
        const Reach &a = reach.at(m * n + from), &b = reach.at(m * n + who);
        return double(qMax(std::fabs(a.pan - b.pan), std::fabs(a.tilt - b.tilt)));
    };
    // A round of one each, so that nobody waits while another gets a second.
    for (int round = 0; round < movers.size(); ++round)
    {
        bool some = false;
        for (int who : std::as_const(singers))
        {
            if (has.at(who) >= share.at(who))
                continue;
            int best = -1;
            bool bestFree = false;
            double bestWay = 0.0;
            for (int m = 0; m < movers.size(); ++m)
            {
                if (holds.at(m) == who || !reach.at(m * n + who).can)
                    continue;
                const bool free = holds.at(m) < 0;
                if (!free && has.at(holds.at(m)) <= share.at(holds.at(m)))
                    continue;
                const double toGo = way(m, who);
                if (best < 0 || (free && !bestFree) || (free == bestFree && toGo < bestWay))
                {
                    best = m;
                    bestFree = free;
                    bestWay = toGo;
                }
            }
            if (best < 0)
                continue;
            if (holds.at(best) >= 0)
                --has[holds.at(best)];
            holds[best] = who;
            ++has[who];
            m_lights[movers.at(best).id].wants = people.at(who).id;
            some = true;
        }
        if (!some)
            break;
    }
}

void VoiceLights::travel(double seconds, const QVector<Person> &people, const QVector<Mover> &movers,
                         const QVector<Reach> &reach, bool first)
{
    const int n = int(people.size());
    QHash<quint32, int> at;
    for (int i = 0; i < n; ++i)
        at.insert(people.at(i).id, i);
    for (int m = 0; m < movers.size(); ++m)
    {
        Light &l = m_lights[movers.at(m).id];
        if (first)
            l.open = l.wants == kNobody ? 1.0 : 0.0;    // its cue is only coming up
        double left = seconds;
        if (l.wants != l.aimed)
        {
            // Shut first, then go.
            const double shut = l.open * kCloseSeconds;
            l.open = qMax(0.0, l.open - left / kCloseSeconds);
            left = qMax(0.0, left - shut);
            if (l.open <= 0.0)
            {
                const int from = at.value(l.aimed, -1), to = at.value(l.wants, -1);
                l.travel = kHomeSeconds;
                if (from >= 0 && to >= 0)
                {
                    const Reach &a = reach.at(m * n + from), &b = reach.at(m * n + to);
                    l.travel = qMax(std::fabs(a.pan - b.pan), std::fabs(a.tilt - b.tilt))
                                   / qMax(1.0, movers.at(m).degreesPerSecond) + kSettleSeconds;
                }
                l.aimed = l.wants;
            }
        }
        if (l.wants == l.aimed)
        {
            const double wait = qMin(left, l.travel);
            l.travel -= wait;
            left -= wait;
            if (l.travel <= 1e-9)
                l.open = qMin(1.0, l.open + left / kCloseSeconds);
        }
        m_held[m].person = at.value(l.aimed, -1);
        m_held[m].open = l.open;
    }
}
