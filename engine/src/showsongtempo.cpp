/*
  Q Light Controller Plus
  showsongtempo.cpp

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

#include <QStringList>

#include <algorithm>
#include <climits>
#include <cmath>

#include "showsongtempo.h"

TempoMap::TempoMap(const QVector<TempoPoint> &points, double originMs)
    : m_origin(originMs)
{
    for (const TempoPoint &p : points)
        if (p.bpm > 0 && p.bpm < 1000 && qAbs(qint64(p.ms)) <= TempoPoint::MaxMs)
            m_points.append(p);
    std::stable_sort(m_points.begin(), m_points.end(),
                     [](const TempoPoint &a, const TempoPoint &b) { return a.ms < b.ms; });
    // Two at one time: the later in the list (a hand-set one is put last)
    for (int i = m_points.count() - 1; i > 0; i--)
        if (m_points[i - 1].ms == m_points[i].ms)
            m_points.remove(i - 1);
    m_cum.resize(m_points.count());
    double beats = 0;
    for (int i = 0; i < m_points.count(); i++)
    {
        if (i > 0)
            beats += (double(m_points[i].ms) - double(m_points[i - 1].ms)) * m_points[i - 1].bpm / 60000.0;
        m_cum[i] = beats;
    }
    m_originRaw = m_points.isEmpty() ? 0 : rawAt(m_origin);
}

TempoMap TempoMap::constant(double bpm, double originMs)
{
    TempoPoint p;
    p.ms = qint32(std::lround(originMs));
    p.bpm = bpm;
    return TempoMap(QVector<TempoPoint>() << p, originMs);
}

int TempoMap::segmentAt(double ms) const
{
    // The last point at or before ms; the first one before them all.
    int lo = 0, hi = m_points.count() - 1;
    while (lo < hi)
    {
        const int mid = (lo + hi + 1) / 2;
        if (double(m_points[mid].ms) <= ms)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

double TempoMap::rawAt(double ms) const
{
    const int i = segmentAt(ms);
    return m_cum[i] + (ms - double(m_points[i].ms)) * m_points[i].bpm / 60000.0;
}

double TempoMap::beatAt(double ms) const
{
    if (m_points.isEmpty())
        return 0;
    return rawAt(ms) - m_originRaw;
}

double TempoMap::msAtBeat(double beat) const
{
    if (m_points.isEmpty())
        return 0;
    const double raw = beat + m_originRaw;
    int lo = 0, hi = m_points.count() - 1;
    while (lo < hi)
    {
        const int mid = (lo + hi + 1) / 2;
        if (m_cum[mid] <= raw)
            lo = mid;
        else
            hi = mid - 1;
    }
    return double(m_points[lo].ms) + (raw - m_cum[lo]) * 60000.0 / m_points[lo].bpm;
}

double TempoMap::bpmAt(double ms) const
{
    return m_points.isEmpty() ? 0 : m_points[segmentAt(ms)].bpm;
}

double TempoMap::minBpm() const
{
    double v = 0;
    for (const TempoPoint &p : m_points)
        v = (v == 0) ? p.bpm : std::min(v, p.bpm);
    return v;
}

double TempoMap::maxBpm() const
{
    double v = 0;
    for (const TempoPoint &p : m_points)
        v = std::max(v, p.bpm);
    return v;
}

TempoMap TempoMap::shifted(double deltaMs) const
{
    // In 64 bits: a point the shift takes out of range is dropped
    QVector<TempoPoint> pts;
    const qint64 d = qint64(std::llround(deltaMs));
    for (TempoPoint p : m_points)
    {
        const qint64 ms = qint64(p.ms) + d;
        if (ms < -qint64(INT_MAX) || ms > qint64(INT_MAX))
            continue;
        p.ms = qint32(ms);
        pts.append(p);
    }
    return TempoMap(pts, m_origin + deltaMs);
}

QString TempoMap::pointsToString(const QVector<TempoPoint> &points)
{
    QStringList parts;
    for (const TempoPoint &p : points)
        parts << QStringLiteral("%1:%2%3").arg(p.ms).arg(p.bpm, 0, 'f', 2)
                                           .arg(p.manual ? QStringLiteral("m") : QString());   // units-ok: "m" marks a point set by hand, not metres
    return parts.join(QLatin1Char(';'));
}

QVector<TempoPoint> TempoMap::pointsFromString(const QString &str)
{
    QVector<TempoPoint> points;
    const QStringList parts = str.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &part : parts)
    {
        const int colon = part.indexOf(QLatin1Char(':'));
        if (colon <= 0)
            continue;
        QString value = part.mid(colon + 1).trimmed();
        TempoPoint p;
        if (value.endsWith(QLatin1Char('m')))
        {
            p.manual = true;
            value.chop(1);
        }
        bool okMs = false, okBpm = false;
        p.ms = part.left(colon).trimmed().toInt(&okMs);
        p.bpm = value.toDouble(&okBpm);
        if (okMs && okBpm && p.bpm > 0 && p.bpm < 1000 && qAbs(qint64(p.ms)) <= TempoPoint::MaxMs)
            points.append(p);
    }
    return points;
}

QVector<TempoPoint> TempoMap::merged(const QVector<TempoPoint> &found,
                                     const QVector<TempoPoint> &current, int beatsPerBar)
{
    QVector<TempoPoint> manual;
    for (const TempoPoint &p : current)
        if (p.manual && p.bpm > 0)
            manual.append(p);
    QVector<TempoPoint> out;
    for (const TempoPoint &f : found)
    {
        bool yields = false;
        for (const TempoPoint &m : manual)
        {
            const double beatMs = 60000.0 / m.bpm;
            if (f.ms >= m.ms - beatMs && f.ms <= m.ms + double(qMax(1, beatsPerBar)) * beatMs)
                yields = true;
        }
        if (yields == false)
        {
            TempoPoint p = f;
            p.manual = false;
            out.append(p);
        }
    }
    out += manual;
    std::stable_sort(out.begin(), out.end(),
                     [](const TempoPoint &a, const TempoPoint &b) { return a.ms < b.ms; });
    return out;
}
