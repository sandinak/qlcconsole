/*
  Q Light Controller Plus
  rehearsal.h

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

#ifndef REHEARSAL_H
#define REHEARSAL_H

#include <QObject>
#include <QPointer>
#include <QString>
#include <QList>
#include <QSet>
#include <QElapsedTimer>
#include <functional>

#include "qlcengine_export.h"
#include "showcontrol.h"
#include "teachingsettings.h"

class Doc;
class Show;
class Track;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Rehearse (board Q445 A, docs/features/shows.md "Rehearse"): a student
 * calls a laid-out Show and is scored.
 *
 * The Show plays as it always does -- its clock fires the cue lists
 * clipped on it (TimecodeCues, the one GO path), so the stage keeps step
 * with the song and the video -- while real output is held
 * (InputOutputMap::setRehearsalHold()) and show control out with it. Each
 * cue on a cue-list clip is a call: "Standby 3.0.1 Witch Appears" a few
 * seconds ahead, "GO 3.0.1" at its time. The student's own GO -- a key,
 * the Run tab, a board, a pad, the phone -- still enters through
 * ShowControl::run(); while the rehearsal runs, run() hands it here
 * (ShowControl::setRehearse()), where it is scored against the next call
 * and not carried out.
 *
 * Scoring (TeachingSettings::Rehearse): within onTimeMs of the cue's
 * time, on time; outside it, early or late; no GO by missedMs after it,
 * missed. A GO with no call on standby (before its Standby, or after
 * every call) is a stray GO, counted.
 *
 * Nothing here runs per frame: the playhead arrives as the Shows tab
 * gets it (Show::timeChanged, queued) and a GO once per press.
 */
class QLC_ENGINE_EXPORT Rehearsal final : public QObject
{
    Q_OBJECT

public:
    enum Outcome { Pending, OnTime, Early, Late, Missed, NotReached };
    Q_ENUM(Outcome)

    /** One cue to call: a tick of a cue-list clip on the Show */
    struct Call
    {
        quint32 chaser = 0xFFFFFFFF;    //!< the list's chaser (what a GO names)
        quint32 list = 0xFFFFFFFF;      //!< the Show Tree cue list
        QString listName;
        QString number;                 //!< "3.0.1"
        QString name;                   //!< "Witch Appears"
        qint32 ms = 0;                  //!< on the Show's timeline
        Outcome outcome = Pending;
        qint32 offMs = 0;               //!< the GO's time less the cue's (Early < 0)
        bool standbyCalled = false;
        bool goCalled = false;
    };

    /** Which tracks' clips are called; empty: every track's. The seam for
     *  the per-track Build / Train / Operate mode (Q444 B): a Show with
     *  Train tracks calls those (docs/design/TIMELINE_SHOWTREE.md §2.4d). */
    using TrackFilter = std::function<bool(const Track *track)>;

    /** The calls of @a show: every timed, not skipped cue of each
     *  cue-list clip on its tracks, in time order. */
    static QList<Call> callsOf(const Doc *doc, const Show *show, const TrackFilter &filter = TrackFilter());

    Rehearsal(Doc *doc, Show *show, const QString &student, QObject *parent = nullptr);
    ~Rehearsal();

    Show *show() const { return m_show.data(); }
    QString student() const { return m_student; }
    TeachingSettings::Rehearse settings() const { return m_settings; }
    /** Before begin(); the show's own (TeachingSettings) by default */
    void setSettings(const TeachingSettings::Rehearse &settings) { m_settings = settings.bounded(); }
    void setTrackFilter(const TrackFilter &filter) { m_filter = filter; }

    /** Holds real output and show control out, takes the GOs (scored, not
     *  carried out), and starts calling from @a fromMs on the timeline.
     *  Cues before it are not reached. False: nothing to call. */
    bool begin(quint32 fromMs);
    /** Ends it: what is left is missed (its time passed) or not reached,
     *  and output, show control and the GOs are exactly as before begin().
     *  Safe to call twice. */
    void end();
    bool active() const { return m_active; }

    /** The playhead (ms on the Show): Standby, GO and Missed are called */
    void position(quint32 ms);
    qint64 lastPosition() const { return m_pos; }
    /** Where the playhead is now: the last position, and the time since it
     *  came while playing (a GO between two ticks is timed to the ms). */
    qint64 now() const;

    /** A GO arriving (what ShowControl::setRehearse() is set to): true when
     *  it was taken -- scored, or refused with a reason (Back, Sub GO) --
     *  false when it is not the rehearsal's (another list's, Stop). */
    bool take(const ShowControl::Request &request, ShowControl::Route route);
    /** Score a GO at @a atMs on the timeline (now() by default) */
    void go(qint64 atMs = -1, quint32 chaser = 0xFFFFFFFF, ShowControl::Route route = ShowControl::RouteOther);

    QList<Call> calls() const { return m_calls; }
    int count(Outcome outcome) const;
    int strays() const { return m_strays; }
    /** The call on standby now (its Standby said, not yet scored); -1 */
    int current() const;
    /** The next call not yet scored; -1: none left */
    int next() const;

    /** "On time 6 · Early 1 · Late 2 · Missed 1" (and stray GOs) */
    QString summary() const;
    /** One line per cue, as said: "On time (+0.2 s)", "Early (-0.8 s)" */
    static QString outcomeText(Outcome outcome);
    QString resultText(const Call &call) const;
    /** The report: who, which show, which lists, when, then each cue */
    QString reportText() const;
    /** The same as CSV: a header block, then Cue,Name,Cue list,Time,Result,Off by (s) */
    QString reportCsv() const;
    /** "3.0.1 Witch Appears" */
    static QString cueText(const Call &call);
    /** "Standby 3.0.1 Witch Appears", "GO 3.0.1" */
    static QString standbyText(const Call &call);
    static QString goText(const Call &call);
    /** Seconds, to the tenth, signed: "+0.3 s", "-1.2 s", "0.0 s" */
    static QString offText(qint32 ms);
    QString listNames() const;

    /** The clock now() runs on, ms (monotonic; tests swap it) */
    using Clock = std::function<qint64()>;
    void setClock(const Clock &clock) { m_clock = clock; }

signals:
    void standby(int index);
    void goCalled(int index);
    void scored(int index);
    /** A GO that matched no call, or a command Rehearse does not count */
    void stray(const QString &why);
    void ended();

private:
    qint64 clockNow() const;
    void score(int index, qint64 atMs);

private:
    Doc *m_doc;
    QPointer<Show> m_show;
    QString m_student;
    TeachingSettings::Rehearse m_settings;
    TrackFilter m_filter;
    QList<Call> m_calls;
    QSet<quint32> m_chasers;
    bool m_active = false;
    qint64 m_pos = -1;
    qint64 m_posAt = 0;
    int m_strays = 0;
    QString m_started;
    Clock m_clock;
    QElapsedTimer m_elapsed;
};

/** @} */

#endif
