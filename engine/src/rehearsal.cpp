/*
  Q Light Controller Plus
  rehearsal.cpp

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

#include <QDateTime>
#include <QStringList>
#include <QThread>
#include <algorithm>

#include "rehearsal.h"
#include "cuelistclip.h"
#include "showtreecontroller.h"
#include "inputoutputmap.h"
#include "showfunction.h"
#include "chaser.h"
#include "track.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

QList<Rehearsal::Call> Rehearsal::callsOf(const Doc *doc, const Show *show, const TrackFilter &filter)
{
    QList<Call> out;
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (st == nullptr || show == nullptr)
        return out;
    for (Track *t : show->tracks())
    {
        if (t == nullptr || (filter && !filter(t)))
            continue;
        for (ShowFunction *sf : t->showFunctions())
        {
            if (sf == nullptr || !sf->cueTimes())
                continue;
            const quint32 listId = CueListClip::listOfChaser(doc, sf->functionID());
            const CueList *l = st->cueList(listId);
            if (l == nullptr)
                continue;
            const CueListClip::Layout lay = CueListClip::layout(doc, listId, CueListClip::base(show, *l));
            for (const CueListClip::Tick &tick : lay.ticks)
            {
                if (tick.skip || tick.ms < 0)
                    continue;
                Call c;
                c.chaser = sf->functionID();
                c.list = listId;
                c.listName = l->name;
                c.number = tick.number;
                c.name = tick.name;
                c.ms = tick.ms;
                out << c;
            }
        }
    }
    // In time order; a tie keeps the track order.
    std::stable_sort(out.begin(), out.end(), [](const Call &a, const Call &b) { return a.ms < b.ms; });
    return out;
}

Rehearsal::Rehearsal(Doc *doc, Show *show, const QString &student, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_show(show)
    , m_student(student.trimmed())
{
    if (doc != nullptr && doc->teachingSettings() != nullptr)
        m_settings = doc->teachingSettings()->rehearse();
    m_elapsed.start();
}

Rehearsal::~Rehearsal()
{
    end();
}

qint64 Rehearsal::clockNow() const
{
    return m_clock ? m_clock() : m_elapsed.elapsed();
}

bool Rehearsal::begin(quint32 fromMs)
{
    if (m_active)
        return true;
    m_calls = callsOf(m_doc, m_show, m_filter);
    if (m_calls.isEmpty())
        return false;
    m_chasers.clear();
    for (Call &c : m_calls)
    {
        m_chasers.insert(c.chaser);
        if (c.ms < qint64(fromMs))
            c.outcome = NotReached;
    }
    m_strays = 0;
    m_pos = fromMs;
    m_posAt = clockNow();
    m_started = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm"));
    m_active = true;

    if (m_doc != nullptr)
    {
        if (m_doc->inputOutputMap() != nullptr)
            m_doc->inputOutputMap()->setRehearsalHold(true);
        if (m_doc->showControl() != nullptr)
        {
            QPointer<Rehearsal> self(this);
            m_doc->showControl()->setRehearse([self](const ShowControl::Request &r, ShowControl::Route route) {
                return !self.isNull() && self->take(r, route);
            });
        }
    }
    return true;
}

void Rehearsal::end()
{
    if (!m_active)
        return;
    m_active = false;
    for (Call &c : m_calls)
        if (c.outcome == Pending)
            c.outcome = c.ms <= m_pos ? Missed : NotReached;
    if (m_doc != nullptr)
    {
        if (m_doc->showControl() != nullptr)
            m_doc->showControl()->setRehearse(ShowControl::Rehearse());
        if (m_doc->inputOutputMap() != nullptr)
            m_doc->inputOutputMap()->setRehearsalHold(false);
    }
    emit ended();
}

void Rehearsal::position(quint32 ms)
{
    if (!m_active)
        return;
    m_pos = ms;
    m_posAt = clockNow();
    for (int i = 0; i < m_calls.count(); ++i)
    {
        Call &c = m_calls[i];
        if (c.outcome != Pending)
            continue;
        if (qint64(ms) > qint64(c.ms) + m_settings.missedMs)
        {
            c.outcome = Missed;
            emit scored(i);
            continue;
        }
        if (!c.standbyCalled && qint64(ms) >= qint64(c.ms) - m_settings.standbyMs)
        {
            c.standbyCalled = true;
            emit standby(i);
        }
        if (!c.goCalled && qint64(ms) >= c.ms)
        {
            c.goCalled = true;
            emit goCalled(i);
        }
    }
}

qint64 Rehearsal::now() const
{
    if (m_pos < 0)
        return -1;
    const bool playing = !m_show.isNull() && !m_show->stopped() && !m_show->isPaused();
    if (!playing)
        return m_pos;
    // Never more than a few ticks ahead of the last position.
    const qint64 since = clockNow() - m_posAt;
    return m_pos + (since < 0 ? 0 : since > 250 ? 250 : since);
}

bool Rehearsal::take(const ShowControl::Request &request, ShowControl::Route route)
{
    if (!m_active || QThread::currentThread() != thread())
    {
        // A GO arriving on a plugin's thread: timed now, scored here.
        if (m_active && request.command == ShowControl::Go)
        {
            const qint64 at = now();
            QPointer<Rehearsal> self(this);
            QMetaObject::invokeMethod(this, [self, at, request, route]() {
                if (!self.isNull())
                    self->go(at, request.chaser, route);
            }, Qt::QueuedConnection);
            return true;
        }
        return false;
    }
    if (!ShowControl::takesStage(request.command))
        return false;       // Stop, Pause, Load...: as always

    // Which list: by chaser, by number, else the main one (any call).
    quint32 chaser = request.chaser;
    if (chaser == 0xFFFFFFFF && !request.list.trimmed().isEmpty() && m_doc != nullptr
        && m_doc->showControl() != nullptr)
    {
        const Chaser *c = m_doc->showControl()->cueList(request.list);
        chaser = c != nullptr ? c->id() : 0xFFFFFFFE;
    }
    if (chaser != 0xFFFFFFFF && !m_chasers.contains(chaser))
        return false;       // another list's: not this rehearsal's

    if (request.command != ShowControl::Go)
    {
        ++m_strays;
        emit stray(tr("%1 is not counted in a rehearsal: only GO is")
                       .arg(ShowControl::commandName(request.command)));
        return true;
    }
    go(-1, chaser, route);
    return true;
}

void Rehearsal::go(qint64 atMs, quint32 chaser, ShowControl::Route route)
{
    Q_UNUSED(route)
    if (!m_active)
        return;
    const qint64 at = atMs >= 0 ? atMs : now();
    for (int i = 0; i < m_calls.count(); ++i)
    {
        const Call &c = m_calls.at(i);
        if (c.outcome != Pending)
            continue;
        if (chaser != 0xFFFFFFFF && c.chaser != chaser)
            continue;
        if (at > qint64(c.ms) + m_settings.missedMs)
            continue;       // missed already; the next tick says so
        if (at < qint64(c.ms) - m_settings.standbyMs)
            break;          // nothing on standby yet
        score(i, at);
        return;
    }
    ++m_strays;
    emit stray(tr("GO with no cue on standby"));
}

void Rehearsal::score(int index, qint64 atMs)
{
    Call &c = m_calls[index];
    c.offMs = qint32(atMs - c.ms);
    if (qAbs(c.offMs) <= m_settings.onTimeMs)
        c.outcome = OnTime;
    else
        c.outcome = c.offMs < 0 ? Early : Late;
    c.standbyCalled = true;
    emit scored(index);
}

int Rehearsal::count(Outcome outcome) const
{
    int n = 0;
    for (const Call &c : m_calls)
        if (c.outcome == outcome)
            ++n;
    return n;
}

int Rehearsal::current() const
{
    for (int i = 0; i < m_calls.count(); ++i)
        if (m_calls.at(i).outcome == Pending && m_calls.at(i).standbyCalled)
            return i;
    return -1;
}

int Rehearsal::next() const
{
    for (int i = 0; i < m_calls.count(); ++i)
        if (m_calls.at(i).outcome == Pending)
            return i;
    return -1;
}

QString Rehearsal::outcomeText(Outcome outcome)
{
    switch (outcome)
    {
        case OnTime: return tr("On time");
        case Early: return tr("Early");
        case Late: return tr("Late");
        case Missed: return tr("Missed");
        case NotReached: return tr("Not reached");
        case Pending:
        default: return tr("Waiting");
    }
}

QString Rehearsal::offText(qint32 ms)
{
    const qint32 tenths = (qAbs(ms) + 50) / 100;
    const QString n = QStringLiteral("%1.%2").arg(tenths / 10).arg(tenths % 10);
    if (tenths == 0)
        return tr("%1 s").arg(n);
    return tr("%1%2 s").arg(ms < 0 ? QStringLiteral("-") : QStringLiteral("+"), n);
}

QString Rehearsal::resultText(const Call &call) const
{
    if (call.outcome == OnTime || call.outcome == Early || call.outcome == Late)
        return tr("%1 (%2)").arg(outcomeText(call.outcome), offText(call.offMs));
    return outcomeText(call.outcome);
}

QString Rehearsal::cueText(const Call &call)
{
    return call.name.isEmpty() ? call.number : tr("%1 %2").arg(call.number, call.name);
}

QString Rehearsal::standbyText(const Call &call)
{
    return tr("Standby %1").arg(cueText(call));
}

QString Rehearsal::goText(const Call &call)
{
    return tr("GO %1").arg(call.number);
}

QString Rehearsal::summary() const
{
    QStringList parts;
    parts << tr("On time %1").arg(count(OnTime)) << tr("Early %1").arg(count(Early))
          << tr("Late %1").arg(count(Late)) << tr("Missed %1").arg(count(Missed));
    if (m_strays > 0)
        parts << tr("Stray GOs %1").arg(m_strays);
    return parts.join(QStringLiteral(" · "));
}

QString Rehearsal::listNames() const
{
    QStringList names;
    for (const Call &c : m_calls)
        if (!names.contains(c.listName))
            names << c.listName;
    return names.join(QStringLiteral(", "));
}

QString Rehearsal::reportText() const
{
    QStringList lines;
    lines << tr("Rehearsal report");
    lines << tr("Student: %1").arg(m_student.isEmpty() ? tr("(not named)") : m_student);
    lines << tr("Show: %1").arg(m_show.isNull() ? QString() : m_show->name());
    lines << tr("Cue list: %1").arg(listNames());
    lines << tr("When: %1").arg(m_started);
    lines << tr("On time within %1").arg(offText(m_settings.onTimeMs).remove(QLatin1Char('+')));
    lines << summary();
    lines << QString();
    for (const Call &c : m_calls)
        lines << tr("%1\t%2\t%3\t%4").arg(c.number, c.name, CueListClip::formatTime(c.ms), resultText(c));
    return lines.join(QLatin1Char('\n'));
}

static QString csvField(const QString &text)
{
    if (!text.contains(QLatin1Char(',')) && !text.contains(QLatin1Char('"')) && !text.contains(QLatin1Char('\n')))
        return text;
    QString t = text;
    t.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + t + QLatin1Char('"');
}

QString Rehearsal::reportCsv() const
{
    QStringList rows;
    rows << QStringLiteral("Student,%1").arg(csvField(m_student));
    rows << QStringLiteral("Show,%1").arg(csvField(m_show.isNull() ? QString() : m_show->name()));
    rows << QStringLiteral("Cue list,%1").arg(csvField(listNames()));
    rows << QStringLiteral("When,%1").arg(csvField(m_started));
    rows << QStringLiteral("On time within (s),%1").arg(QString::number(m_settings.onTimeMs / 1000.0, 'f', 1));
    rows << QStringLiteral("Summary,%1").arg(csvField(summary()));
    rows << QString();
    rows << QStringLiteral("Cue,Name,Cue list,Time,Result,Off by (s)");
    for (const Call &c : m_calls)
    {
        const bool timed = c.outcome == OnTime || c.outcome == Early || c.outcome == Late;
        rows << QStringList({ csvField(c.number), csvField(c.name), csvField(c.listName),
                              CueListClip::formatTime(c.ms), csvField(outcomeText(c.outcome)),
                              timed ? QString::number(c.offMs / 1000.0, 'f', 2) : QString() })
                    .join(QLatin1Char(','));
    }
    return rows.join(QLatin1Char('\n')) + QLatin1Char('\n');
}
