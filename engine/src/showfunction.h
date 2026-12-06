/*
  Q Light Controller Plus
  showfunction.h

  Copyright (c) Massimo Callegari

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

#ifndef SHOWFUNCTION_H
#define SHOWFUNCTION_H

#include <atomic>
#include <climits>
#include <QColor>

#include "function.h"
#include "showsongtempo.h"

class QXmlStreamReader;
class Doc;

/** @addtogroup engine_functions Functions
 * @{
 */

#define KXMLShowFunction QStringLiteral("ShowFunction")
#define KXMLShowFunctionUid QStringLiteral("UID")
#define KXMLShowFunctionTrackId QStringLiteral("TrackID")

class QLC_ENGINE_EXPORT ShowFunction final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(ShowFunction)

    Q_PROPERTY(int id READ id CONSTANT)
    Q_PROPERTY(int functionID READ functionID WRITE setFunctionID NOTIFY functionIDChanged)
    Q_PROPERTY(int startTime READ startTime WRITE setStartTime NOTIFY startTimeChanged)
    Q_PROPERTY(int duration READ duration WRITE setDuration NOTIFY durationChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(bool locked READ isLocked WRITE setLocked NOTIFY lockedChanged)

public:
    ShowFunction(quint32 id, QObject *parent = 0);
    virtual ~ShowFunction() {}

    /** Get the ShowFunction unique identifier in a Show */
    quint32 id() const;

    /** Get/Set the Function ID this class represents */
    void setFunctionID(quint32 id);
    quint32 functionID() const;

    /** Get/Set the Function start time over a Show timeline */
    void setStartTime(quint32 time);
    quint32 startTime() const;

    /** Get/Set this item duration, not necessarily corresponding
     *  to the original Function duration */
    void setDuration(quint32 duration);
    quint32 duration() const;
    quint32 duration(const Doc *doc) const;

    /** An audio clip's left-edge trim: how many ms of the file are skipped,
     *  so the clip plays from this point of the file (0: from its start).
     *  The clip's start on the timeline is where that point sounds. */
    void setSourceOffset(quint32 ms);
    quint32 sourceOffset() const { return m_sourceOffset; }

    /** Get/Set the color of the item when rendered in the Show Manager */
    void setColor(QColor color);
    QColor color() const;

    static QColor defaultColor(Function::Type type);

    /** Get/Set the lock state of this ShowFunction */
    void setLocked(bool locked);
    bool isLocked() const;

    /** A cue-list clip (docs/design/TIMELINE_SHOWTREE.md P1): the item
     *  is a view of a Show Tree cue list's times, not a block that plays.
     *  The ShowRunner never starts its function (the list's chaser), and
     *  the chaser lockstep never touches it: the list fires through
     *  TimecodeCues and the one GO path. Saved as CueTimes="1", which an
     *  older build ignores (there it is the chaser block it was). Read on
     *  the MasterTimer's thread, so atomic. */
    void setCueTimes(bool on) { m_cueTimes.store(on, std::memory_order_relaxed); }
    bool cueTimes() const { return m_cueTimes.load(std::memory_order_relaxed); }

    /** Get/Set the intensity attribute override ID to
     *  control a Function intensity */
    int intensityOverrideId() const;
    void setIntensityOverrideId(int id);

    /** A song's tempo (an audio item): where it came from. Unknown: never
     *  looked at; None: looked at, no steady tempo (the show's own is used);
     *  Detected: found in the audio; Manual: typed or tapped, which wins
     *  over a later detection. */
    enum TempoSource { TempoUnknown = 0, TempoNone, TempoDetected, TempoManual };

    /** The song's beats per minute (0: none) and its first downbeat, in ms
     *  of the FILE (its time 0 is sourceOffset() before the clip's start), and
     *  where they came from */
    void setTempo(double bpm, qint32 downbeatMs, TempoSource source);
    double tempoBpm() const { return m_tempoBpm; }
    qint32 downbeatMs() const { return m_downbeatMs; }
    TempoSource tempoSource() const { return m_tempoSource; }
    /** A tempo the timeline can count in (detected or set, BPM > 0) */
    bool hasTempo() const;
    /** The song's tempo map (Q400): tempo points in ms from the file's
     *  start, each until the next (empty: setTempo's one tempo all through),
     *  and where its steady beat starts (an intro before it has none: 0, all
     *  of it). Cleared with the tempo (setTempo(0, ...)). */
    void setTempoMap(const QVector<TempoPoint> &points, qint32 steadyFromMs = 0);
    const QVector<TempoPoint> &tempoPoints() const { return m_tempoPoints; }
    qint32 tempoSteadyFromMs() const { return m_tempoSteadyFrom; }
    /** The map the timeline counts in, in the file's time: its points (or
     *  the one tempo) from the first downbeat; invalid without a tempo */
    TempoMap tempoMap() const;
    /** The song tempo of @p other (a copy of an item keeps its tempo) */
    void copyTempoFrom(const ShowFunction *other);
    /** The song's beats in a bar (its meter: 3 for a waltz, 4 ...), found
     *  or set with its tempo; 0: the show's (its Time division) */
    void setBeatsPerBar(int beats);
    int beatsPerBar() const { return m_beatsPerBar; }

signals:
    void functionIDChanged();
    void startTimeChanged();
    void sourceOffsetChanged();
    void durationChanged();
    void colorChanged();
    void lockedChanged();
    void tempoChanged();

private:
    /** ID of this class to uniquely identify it within a Show */
    quint32 m_id;

    /** ID of the QLC+ Function this class represents */
    quint32 m_functionId;

    /** Start time of the Function in milliseconds */
    quint32 m_startTime;

    /** Duration of the Function in milliseconds */
    quint32 m_duration;

    /** Milliseconds of an audio file skipped at the left (trim) */
    quint32 m_sourceOffset = 0;

    /** Background color to be used when displaying the Function in
     *  the Show Manager */
    QColor m_color;

    /** Flag to indicate if this function is locked in the Show Manager timeline */
    bool m_locked;

    /** setCueTimes() */
    std::atomic<bool> m_cueTimes { false };

    /** Intensity attribute override ID */
    int m_intensityOverrideId;

    /** The song's tempo (setTempo) */
    double m_tempoBpm;
    qint32 m_downbeatMs;
    TempoSource m_tempoSource;
    QVector<TempoPoint> m_tempoPoints;
    qint32 m_tempoSteadyFrom;
    int m_beatsPerBar = 0;

    /************************************************************************
     * Load & Save
     ***********************************************************************/
public:
    /** Load ShowFunction contents from $root */
    bool loadXML(QXmlStreamReader &root);

    /** Save ShowFunction contents to $doc */
    bool saveXML(QXmlStreamWriter *doc, quint32 trackId = UINT_MAX) const;
};

/** @} */

#endif // SHOWFUNCTION_H
