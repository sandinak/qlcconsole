/*
  Q Light Controller Plus
  rehearsalrun.cpp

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

#include <QCoreApplication>
#include <QThread>

#include "rehearsalrun.h"
#include "showtreecontroller.h"
#include "cuelistclip.h"
#include "doc.h"

RehearsalRun::RehearsalRun(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    m_elapsed.start();
    if (doc == nullptr || doc->showControl() == nullptr)
        return;
    // Timed where the GO arrives, kept here (queued).
    connect(doc->showControl(), &ShowControl::cueTaken, this,
            [this](ShowControl::Command command, quint32 chaserId, int fromStep, int, int step, int sub) {
                if (command != ShowControl::Go || sub >= 0)
                    return;
                const qint64 at = now();
                QMetaObject::invokeMethod(this, [this, chaserId, fromStep, step, at]() {
                    noteGo(chaserId, fromStep, step, at);
                }, Qt::QueuedConnection);
            }, Qt::DirectConnection);
}

void RehearsalRun::noteGo(quint32 chaserId, int fromStep, int step, qint64 atMs)
{
    if (m_doc.isNull() || !m_doc->isRehearsalMode() || step < 0)
        return;
    const ShowTreeController *st = m_doc->showTree();
    const quint32 listId = CueListClip::listOfChaser(m_doc, chaserId);
    if (st == nullptr || st->cueList(listId) == nullptr)
        return;
    const quint32 cueId = st->cueOfStep(listId, step);
    if (cueId == 0xFFFFFFFF)
        return;
    const qint64 at = atMs >= 0 ? atMs : now();
    Run &run = m_runs[listId];
    if (fromStep < 0 || run.startedAt < 0)
    {
        // The list was not playing: a run of its own begins here.
        run.startedAt = at;
        run.times.clear();
    }
    if (!run.times.contains(cueId))
        run.times.insert(cueId, qint32(qMax<qint64>(0, at - run.startedAt)));
    emit changed(listId);
}

bool RehearsalRun::keep(quint32 listId)
{
    if (m_doc.isNull() || count(listId) < 2)
        return false;
    return m_doc->showTree()->setListCalledAt(listId, times(listId),
                                              tr("Keep this run's timing"));
}

void RehearsalRun::clear()
{
    const QList<quint32> lists = m_runs.keys();
    m_runs.clear();
    for (quint32 l : lists)
        emit changed(l);
}
