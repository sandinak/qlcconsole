/*
  Q Light Controller Plus - qlcconsole
  hazardsenttoday.cpp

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

#include <QCryptographicHash>
#include <QFileInfo>
#include <QLocale>
#include <QSettings>
#include <QStringList>
#include <QTimer>

#include "hazardsenttoday.h"
#include "chaser.h"
#include "doc.h"
#include "fixture.h"
#include "fixturerest.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "outputrulekeeper.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "showtreecontroller.h"
#include "universe.h"

/** Close looks while a Burst may be short, then easy ones (a long Blackout). */
static const int kLookMs = 20;
static const int kEasyLookMs = 250;
static const int kCloseLooks = 100;
/** A crash loses at most this much. */
static const int kWriteMs = 300;

HazardSentToday::HazardSentToday(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_timer(new QTimer(this))
    , m_writeTimer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &HazardSentToday::look);
    m_writeTimer->setSingleShot(true);
    connect(m_writeTimer, &QTimer::timeout, this, &HazardSentToday::write);
}

HazardSentToday::~HazardSentToday()
{
    if (m_writeTimer->isActive())
        write();
}

QString HazardSentToday::settingsGroup()
{
    return QStringLiteral("hazardsenttoday");
}

QString HazardSentToday::group() const
{
    const QByteArray key = QCryptographicHash::hash(m_file.toUtf8(), QCryptographicHash::Sha1).toHex();
    return settingsGroup() + QLatin1Char('/') + QString::fromLatin1(key);
}

/****************************************************************************
 * What it says
 ****************************************************************************/

HazardSentToday::Entry HazardSentToday::entry(quint32 fixtureId) const
{
    Entry e = m_entries.value(fixtureId);
    if (e.patch.isEmpty() || e.patch != patchOf(fixtureId))
        return Entry();
    const QDate today = QDate::currentDate();
    if (e.at.date() != today)
    {
        e.at = QDateTime();
        e.cue.clear();
        e.mode.clear();
        e.clearedBy.clear();
    }
    if (e.skippedAt.date() != today)
    {
        e.skippedAt = QDateTime();
        e.skippedCue.clear();
        e.skippedWhy.clear();
    }
    return e;
}

QString HazardSentToday::text(quint32 fixtureId) const
{
    const Entry e = entry(fixtureId);
    const QLocale here;
    QString said = tr("Not sent today");
    if (e.at.isValid())
    {
        said = tr("Last sent %1 in %2 (%3)")
                   .arg(here.toString(e.at.time(), QLocale::ShortFormat), e.cue, e.mode);
        if (!e.clearedBy.isEmpty())
            said += tr(", cleared by %1").arg(e.clearedBy);
    }
    if (e.skippedAt.isValid())
        said += tr(" · %1 in %2 left it out: %3")
                    .arg(here.toString(e.skippedAt.time(), QLocale::ShortFormat), e.skippedCue, e.skippedWhy);
    return said;
}

QString HazardSentToday::patchOf(quint32 fixtureId) const
{
    const Fixture *fx = m_doc->fixture(fixtureId);
    if (fx == nullptr)
        return QString();
    const QString type = fx->fixtureDef() != nullptr && fx->fixtureMode() != nullptr
                             ? fx->fixtureDef()->manufacturer() + QLatin1Char('/') + fx->fixtureDef()->model()
                                   + QLatin1Char('/') + fx->fixtureMode()->name()
                             : QString();
    return QStringLiteral("%1:%2:%3:%4").arg(fx->universe()).arg(fx->address()).arg(fx->channels()).arg(type);
}

QString HazardSentToday::modeWord() const
{
    if (m_doc->mode() != Doc::Operate)
        return tr("Design");
    return m_doc->isRehearsalMode() ? tr("Rehearsal") : tr("Operate");
}

QString HazardSentToday::cueFor(quint32 fixtureId) const
{
    QStringList sets, playing;
    if (const ShowTreeController *st = m_doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
            {
                const Chaser *c = qobject_cast<const Chaser *>(m_doc->function(l.chaser));
                if (c == nullptr || !c->isRunning())
                    continue;
                const quint32 cue = st->cueOfStep(l.id, c->currentStepIndex());
                for (int i = 0; i < l.cues.size(); ++i)
                {
                    if (l.cues.at(i).id != cue)
                        continue;
                    playing << st->cueLabel(l, i);
                    if (m_doc->outputRuleKeeper()->cueSetsHazard(l.chaser, c->currentStepIndex(), fixtureId))
                        sets << playing.last();
                }
            }
    if (!sets.isEmpty())
        playing = sets;
    return playing.isEmpty() ? tr("no cue") : playing.join(QStringLiteral(", "));
}

/****************************************************************************
 * What it hears
 ****************************************************************************/

void HazardSentToday::on(const QList<quint32> &fixtures)
{
    if (fixtures.isEmpty())
        return;
    for (quint32 id : fixtures)
        m_waiting.insert(id);
    m_looks = 0;
    m_timer->start(kLookMs);
}

void HazardSentToday::look()
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    bool noted = false;
    for (auto it = m_waiting.begin(); it != m_waiting.end();)
    {
        const quint32 id = *it;
        if (!k->hazardLive(id))
        {
            it = m_waiting.erase(it);
            continue;
        }
        if (!reachesOutput(id))
        {
            ++it;
            continue;
        }
        Entry e;
        e.at = QDateTime::currentDateTime();
        e.cue = cueFor(id);
        e.mode = modeWord();
        e.clearedBy = k->spotterNames(k->spottersNow(id));
        e.patch = patchOf(id);
        m_entries.insert(id, e);
        noted = true;
        it = m_waiting.erase(it);
    }
    if (noted)
    {
        writeSoon();
        emit changed();
    }
    if (!m_waiting.isEmpty())
        m_timer->start(++m_looks < kCloseLooks ? kLookMs : kEasyLookMs);
}

bool HazardSentToday::reachesOutput(quint32 fixtureId) const
{
    const Fixture *fx = m_doc->fixture(fixtureId);
    InputOutputMap *io = m_doc->inputOutputMap();
    if (fx == nullptr || io == nullptr || io->outputInhibited())
        return false;
    const Universe *u = io->universe(fx->universe());
    if (u == nullptr)
        return false;
    bool goesOut = false;
    for (int i = 0; i < u->outputPatchesCount(); ++i)
    {
        const OutputPatch *op = u->outputPatch(i);
        goesOut = goesOut || (op != nullptr && op->isPatched() && !op->blackout());
    }
    if (!goesOut)
        return false;
    for (quint32 ch = 0; ch < fx->channels(); ++ch)
    {
        const int address = int(fx->address() + ch);
        if (!u->isNotOurs(address) && int(u->settledPostGMValue(address)) != FixtureRest::hazardOffValue(fx, ch))
            return true;
    }
    return false;
}

void HazardSentToday::skipped(quint32 fixtureId, const QString &why)
{
    Entry e = entry(fixtureId);         // today's, of this very unit
    e.patch = patchOf(fixtureId);
    e.skippedAt = QDateTime::currentDateTime();
    e.skippedCue = cueFor(fixtureId);
    e.skippedWhy = why;
    m_entries.insert(fixtureId, e);
    writeSoon();
    emit changed();
}

void HazardSentToday::clear()
{
    if (m_writeTimer->isActive())
        write();
    m_timer->stop();
    m_waiting.clear();
    m_entries.clear();
    m_file.clear();
    emit changed();
}

/****************************************************************************
 * Kept through a restart
 ****************************************************************************/

void HazardSentToday::setShowFile(const QString &file)
{
    const QString path = file.isEmpty() ? QString() : QFileInfo(file).absoluteFilePath();
    if (path == m_file)
        return;
    m_file = path;
    if (m_file.isEmpty())
        return;
    // What this session knows wins (a show saved under a new name keeps it).
    QSettings settings;
    settings.beginGroup(group());
    const QStringList ids = settings.childGroups();
    for (const QString &id : ids)
    {
        bool ok = false;
        const quint32 fid = id.toUInt(&ok);
        if (!ok || m_entries.contains(fid))
            continue;
        settings.beginGroup(id);
        Entry e;
        e.at = QDateTime::fromString(settings.value(QStringLiteral("at")).toString(), Qt::ISODate);
        e.cue = settings.value(QStringLiteral("cue")).toString();
        e.mode = settings.value(QStringLiteral("mode")).toString();
        e.clearedBy = settings.value(QStringLiteral("clearedBy")).toString();
        e.skippedAt = QDateTime::fromString(settings.value(QStringLiteral("skippedAt")).toString(), Qt::ISODate);
        e.skippedCue = settings.value(QStringLiteral("skippedCue")).toString();
        e.skippedWhy = settings.value(QStringLiteral("skippedWhy")).toString();
        e.patch = settings.value(QStringLiteral("patch")).toString();
        settings.endGroup();
        m_entries.insert(fid, e);
    }
    settings.endGroup();
    if (!m_entries.isEmpty())
        writeSoon();
    emit changed();
}

void HazardSentToday::writeSoon()
{
    if (!m_file.isEmpty() && !m_writeTimer->isActive())
        m_writeTimer->start(kWriteMs);
}

void HazardSentToday::write()
{
    m_writeTimer->stop();
    if (m_file.isEmpty())
        return;
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    QSettings settings;
    // Another day's go, every show's.
    settings.beginGroup(settingsGroup());
    const QStringList shows = settings.childGroups();
    for (const QString &show : shows)
        if (settings.value(show + QStringLiteral("/day")).toString() != today)
            settings.remove(show);
    settings.endGroup();
    settings.remove(group());
    settings.beginGroup(group());
    settings.setValue(QStringLiteral("day"), today);
    for (auto it = m_entries.constBegin(); it != m_entries.constEnd(); ++it)
    {
        // As it is (the show may be half gone already): entry() checks the unit.
        const Entry &e = it.value();
        if (e.at.date() != QDate::currentDate() && e.skippedAt.date() != QDate::currentDate())
            continue;
        settings.beginGroup(QString::number(it.key()));
        settings.setValue(QStringLiteral("at"), e.at.toString(Qt::ISODate));
        settings.setValue(QStringLiteral("cue"), e.cue);
        settings.setValue(QStringLiteral("mode"), e.mode);
        settings.setValue(QStringLiteral("clearedBy"), e.clearedBy);
        settings.setValue(QStringLiteral("skippedAt"), e.skippedAt.toString(Qt::ISODate));
        settings.setValue(QStringLiteral("skippedCue"), e.skippedCue);
        settings.setValue(QStringLiteral("skippedWhy"), e.skippedWhy);
        settings.setValue(QStringLiteral("patch"), e.patch);
        settings.endGroup();
    }
    settings.endGroup();
    settings.sync();
}
