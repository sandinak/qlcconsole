/*
  Q Light Controller Plus
  showsongtempo.h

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

#ifndef SHOWSONGTEMPO_H
#define SHOWSONGTEMPO_H

#include <QtGlobal>
#include <QString>
#include <QVector>

#include "qlcengine_export.h"

/** @addtogroup engine_functions Functions
 * @{
 */

/** One point of a song's tempo map: from @p ms the song plays at @p bpm,
 *  until the next point. Set by hand (@p manual) or found in the audio. */
struct TempoPoint
{
    /** Points further than this from a song's start (about 27 hours) are
     *  none: a broken file, never a song */
    static constexpr qint32 MaxMs = 100000000;

    qint32 ms = 0;
    double bpm = 0;
    bool manual = false;

    bool operator==(const TempoPoint &o) const
    {
        return ms == o.ms && qFuzzyCompare(bpm + 1.0, o.bpm + 1.0) && manual == o.manual;
    }
    bool operator!=(const TempoPoint &o) const { return !(*this == o); }
};

/**
 * A song's tempo map, as a tempo track in a DAW: tempo points (time ->
 * BPM, each until the next) and where bar 1 beat 1 falls. The beats are
 * counted continuously across the changes (a change part way through a
 * beat makes that beat part long, part short), so the bars never jump.
 * Before the first point its tempo runs backwards (an intro, a lead-in).
 *
 * All times are in one time base (a file's own ms, or show ms once
 * shifted()). Cheap to copy (implicitly shared); safe to read from any
 * thread once made.
 */
class QLC_ENGINE_EXPORT TempoMap
{
public:
    TempoMap() {}
    /** @p points by time (sorted here; those without a tempo dropped),
     *  @p originMs bar 1 beat 1 */
    TempoMap(const QVector<TempoPoint> &points, double originMs);
    /** One tempo for the whole song */
    static TempoMap constant(double bpm, double originMs);

    bool isValid() const { return m_points.isEmpty() == false; }
    const QVector<TempoPoint> &points() const { return m_points; }
    double originMs() const { return m_origin; }

    /** Beats from bar 1 beat 1 at @p ms (negative before it) */
    double beatAt(double ms) const;
    /** The time of beat @p beat (beatAt's inverse) */
    double msAtBeat(double beat) const;
    /** The tempo at @p ms */
    double bpmAt(double ms) const;
    /** The lowest and highest tempo */
    double minBpm() const;
    double maxBpm() const;
    /** More than one tempo (by more than @p tolerance BPM) */
    bool varies(double tolerance = 0.05) const { return maxBpm() - minBpm() > tolerance; }

    /** The same map @p deltaMs later (a file's map put on the timeline) */
    TempoMap shifted(double deltaMs) const;

    /** "0:120.00;41589:121.50m" (m: set by hand), and back */
    static QString pointsToString(const QVector<TempoPoint> &points);
    static QVector<TempoPoint> pointsFromString(const QString &str);

    /** @p found points (a detection) with the hand-set ones of @p current:
     *  a hand-set point stays, and a found one from a beat before it to
     *  @p beatsPerBar beats after it gives way. */
    static QVector<TempoPoint> merged(const QVector<TempoPoint> &found,
                                      const QVector<TempoPoint> &current, int beatsPerBar);

    bool operator==(const TempoMap &o) const { return m_points == o.m_points && m_origin == o.m_origin; }
    bool operator!=(const TempoMap &o) const { return !(*this == o); }

private:
    /** Beats from the first point at @p ms (the raw count) */
    double rawAt(double ms) const;
    int segmentAt(double ms) const;

    QVector<TempoPoint> m_points;
    /** Beats from the first point at each point */
    QVector<double> m_cum;
    double m_origin = 0;
    double m_originRaw = 0;
};

/** A song on the timeline with its own tempo: the audio item's span, its
 *  main beats per minute (at bar 1), where its bar 1 beat 1 falls (show
 *  time, ms; may be before the item's start when the downbeat is
 *  negative) and its tempo map in show time (beats counted through it) */
struct ShowSongTempo
{
    quint32 start = 0;
    quint32 end = 0;
    double bpm = 0;
    double originMs = 0;
    TempoMap map;
    /** Its beats in a bar (0: the show's) */
    int beatsPerBar = 0;

    bool contains(quint32 ms) const { return ms >= start && ms < end; }

    /** Beats from bar 1 beat 1 at show time @p ms (negative before it) */
    double beatAt(double ms) const
    { return map.isValid() ? map.beatAt(ms) : (ms - originMs) * bpm / 60000.0; }
    /** The show time of beat @p beat */
    double msAtBeat(double beat) const
    { return map.isValid() ? map.msAtBeat(beat) : originMs + beat * 60000.0 / bpm; }
    /** The tempo at show time @p ms */
    double bpmAt(double ms) const { return map.isValid() ? map.bpmAt(ms) : bpm; }
    /** The length of the beat at show time @p ms */
    double beatMsAt(double ms) const
    { const double b = bpmAt(ms); return b > 0 ? 60000.0 / b : 0; }
};

/** @} */

#endif
