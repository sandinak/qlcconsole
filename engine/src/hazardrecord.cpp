/*
  Q Light Controller Plus - qlcconsole
  hazardrecord.cpp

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

#include <QFileInfo>
#include <QStringList>
#include <QThread>

#include "hazardrecord.h"
#include "boardlogfile.h"
#include "chaser.h"
#include "doc.h"
#include "outputrulekeeper.h"
#include "showtreecontroller.h"

static const QString kName = QStringLiteral("hazards");

HazardRecord::HazardRecord(Doc *doc, const QString &dir, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_dir(dir.isEmpty() ? defaultDir() : dir)
{
    m_thread = new QThread(this);
    m_thread->setObjectName(QStringLiteral("hazardRecord"));
    BoardLogWriter *writer = new BoardLogWriter(m_dir, BoardLogWriter::kMaxBytes, kKeep);
    writer->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, writer, [writer]() { writer->flush(); });
    connect(m_thread, &QThread::finished, writer, &QObject::deleteLater);
    connect(this, &HazardRecord::fileLine, writer, &BoardLogWriter::append, Qt::QueuedConnection);
    m_thread->start(QThread::LowPriority);
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k, &OutputRuleKeeper::hazardLogged, this, &HazardRecord::slotHazardLogged);
}

HazardRecord::~HazardRecord()
{
    m_thread->quit();
    m_thread->wait();
}

QString HazardRecord::defaultDir()
{
    const QString env = qEnvironmentVariable("QLC_HAZARDLOG_DIR");
    if (!env.isEmpty())
        return env;
    return QFileInfo(BoardLogWriter::defaultDir()).path() + QStringLiteral("/hazards");
}

void HazardRecord::setShowFile(const QString &file)
{
    const QString name = QFileInfo(file).fileName();
    if (name == m_show)
        return;
    m_show = name;
    m_showSaid = false;
}

QString HazardRecord::modeWord() const
{
    if (m_doc->mode() != Doc::Operate)
        return tr("DESIGN");
    return m_doc->isRehearsalMode() ? tr("REHEARSAL") : tr("OPERATE");
}

QString HazardRecord::cuesPlaying() const
{
    QStringList playing;
    if (const ShowTreeController *st = m_doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                const Chaser *c = qobject_cast<const Chaser *>(m_doc->function(l.chaser));
                if (c == nullptr || !c->isRunning())
                    continue;
                const quint32 cue = st->cueOfStep(l.id, c->currentStepIndex());
                for (int i = 0; i < l.cues.size(); ++i)
                    if (l.cues.at(i).id == cue)
                        playing << st->cueLabel(l, i);
            }
    return playing.isEmpty() ? tr("no cue") : playing.join(QStringLiteral(", "));
}

QString HazardRecord::recordText(const QString &line) const
{
    return QStringLiteral("%1 · %2 · %3").arg(modeWord(), cuesPlaying(), line);
}

void HazardRecord::slotHazardLogged(const QString &stamped)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();     // wall clock: the record says when
    if (!m_showSaid)
    {
        m_showSaid = true;
        emit fileLine(kName, now, tr("Show: %1").arg(m_show.isEmpty() ? tr("not saved yet") : m_show));
    }
    // The log's own "HH:mm:ss " goes: the file's date and time lead.
    emit fileLine(kName, now, recordText(stamped.mid(9)));
}
