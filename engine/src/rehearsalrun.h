/*
  Q Light Controller Plus
  rehearsalrun.h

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

#ifndef REHEARSALRUN_H
#define REHEARSALRUN_H

#include <QObject>
#include <QPointer>
#include <QHash>
#include <QElapsedTimer>
#include <functional>

#include "qlcengine_export.h"
#include "showcontrol.h"

class Doc;

/** @addtogroup engine Engine
 * @{
 */

/**
 * A run kept in Rehearsal mode (docs/design/REHEARSAL_MODE.md B, A): when
 * each cue of a list was GOne, ms from the run's first GO, so it can
 * become the list's calling reference (Cue::calledAt) -- what Rehearse
 * then scores a student against.
 *
 * Only in Rehearsal mode, only GO (ShowControl::cueTaken). A GO on a list
 * that was not playing starts its run afresh; a GO back to a cue already
 * kept keeps the first time. Nothing is saved until keep().
 *
 * Threads: cueTaken arrives on the thread the GO came on; it is queued
 * here, so the times are kept on this object's thread only. A GO's time is
 * read as it arrives (the clock is monotonic and thread-safe).
 */
class QLC_ENGINE_EXPORT RehearsalRun final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(RehearsalRun)

public:
    explicit RehearsalRun(Doc *doc, QObject *parent = nullptr);

    /** List @a listId's kept run: cue -> ms from its first GO */
    QHash<quint32, qint32> times(quint32 listId) const { return m_runs.value(listId).times; }
    /** How many cues list @a listId's kept run has */
    int count(quint32 listId) const { return m_runs.value(listId).times.count(); }
    /** The kept run becomes list @a listId's calling reference: one undo
     *  step. False: fewer than two cues kept (nothing to call by). */
    bool keep(quint32 listId);
    /** Forget every run kept (leaving Rehearsal mode does not) */
    void clear();

    /** Note a GO on chaser @a chaserId to step @a step from @a fromStep
     *  (-1: the list was not playing) at @a atMs on the clock (now when
     *  -1). What cueTaken is turned into; tests call it directly. */
    void noteGo(quint32 chaserId, int fromStep, int step, qint64 atMs = -1);

    /** Monotonic ms (tests swap it) */
    using Clock = std::function<qint64()>;
    void setClock(const Clock &clock) { m_clock = clock; }

signals:
    /** List @a listId's kept run changed */
    void changed(quint32 listId);

private:
    qint64 now() const { return m_clock ? m_clock() : m_elapsed.elapsed(); }

    struct Run
    {
        qint64 startedAt = -1;
        QHash<quint32, qint32> times;
    };

    QPointer<Doc> m_doc;
    QHash<quint32, Run> m_runs;
    Clock m_clock;
    QElapsedTimer m_elapsed;
};

/** @} */

#endif
