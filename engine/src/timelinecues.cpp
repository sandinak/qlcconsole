/*
  Q Light Controller Plus
  timelinecues.cpp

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

#include <QRegularExpression>
#include <QStringList>

#include "timelinecues.h"
#include "timecodecues.h"
#include "showtreecontroller.h"
#include "showfunction.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "chaser.h"
#include "track.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

TimelineCues::TimelineCues(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    m_clock = new TimecodeCues(doc);
    /* Starts, stops and steps are said on the MasterTimer's thread: queued,
       they arrive here on the main one, in the order they happened. */
    if (MasterTimer *mt = doc->masterTimer())
    {
        connect(mt, &MasterTimer::functionStarted, this, &TimelineCues::slotStarted, Qt::QueuedConnection);
        connect(mt, &MasterTimer::functionStopped, this, &TimelineCues::slotStopped, Qt::QueuedConnection);
    }
    // After the clock's own (it marks itself dirty first).
    if (doc->showTree() != nullptr)
        connect(doc->showTree(), &ShowTreeController::changed, this, &TimelineCues::refreshFeed);
    connect(doc, &Doc::clearing, this, [this]() {
        m_lastCue.clear();
        m_watched.clear();
        m_show.clear();
        refreshFeed();
    });
}

TimelineCues::~TimelineCues()
{
}

/****************************************************************************
 * The timeline
 ****************************************************************************/

Show *TimelineCues::show() const
{
    return m_show.data();
}

bool TimelineCues::playing() const
{
    return !m_show.isNull() && m_show->isRunning() && !m_show->stopped();
}

qint64 TimelineCues::position() const
{
    if (!playing())
        return -1;
    return qint64(m_show->runningTime());
}

bool TimelineCues::follows(quint32 chaserId) const
{
    const ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || chaserId == invalidId())
        return false;
    quint32 listId = invalidId();
    if (st->productionOfChaser(chaserId, &listId) == invalidId())
        return false;
    const CueList *l = st->cueList(listId);
    return l != nullptr && l->followTimecode && l->timecodeClock == TimecodeClock::Timeline
           && !l->looks && !l->isSubCues();
}

void TimelineCues::attach(Show *show)
{
    if (m_fed != nullptr && m_fed != show)
    {
        disconnect(m_fed, &Show::timeChanged, this, &TimelineCues::slotPlayhead);
        m_fed.clear();
        m_feeding = false;
    }
    m_show = show;
    /* It plays from where it was started (a Show's elapsed() stays there),
       or from where a cue asked it to (the Shows tab's playhead is a whole
       pixel; a count-in starts on the bar after): a cue there goes. */
    quint32 from = show->elapsed();
    if (m_pendingShow == show)
        from = qMin(from, m_pendingFrom);
    m_pendingShow.clear();
    m_clock->joinFrom(from);
    m_clock->setTimelineShow(show);
    m_clock->setTimelineStamp(show->showStamp()->load(std::memory_order_relaxed));
    // On Follow, timecode may have started it: that is no hand's go-ahead.
    if (!show->timecodeFollow() && playing())
        playedByHand();
    connectFeed(false);
}

void TimelineCues::playedByHand()
{
    ShowControl *sc = m_doc->showControl();
    const ShowTreeController *st = m_doc->showTree();
    if (sc == nullptr)
        return;
    sc->letTimecodePlay();
    if (st == nullptr)
        return;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            if (follows(l.chaser))
                sc->letTimecodePlay(l.chaser);
}

void TimelineCues::refreshFeed()
{
    connectFeed(true);
}

void TimelineCues::connectFeed(bool partWay)
{
    const bool want = !m_show.isNull() && m_show->isRunning() && m_clock->anyFollowing();
    if (want && m_fed != m_show)
    {
        if (m_fed != nullptr)
            disconnect(m_fed, &Show::timeChanged, this, &TimelineCues::slotPlayhead);
        // Joined part-way (a list set to follow it while it plays).
        if (partWay)
            m_clock->rejoin();
        m_fed = m_show;
        connect(m_show, &Show::timeChanged, this, &TimelineCues::slotPlayhead, Qt::QueuedConnection);
    }
    else if (!want && m_fed != nullptr)
    {
        disconnect(m_fed, &Show::timeChanged, this, &TimelineCues::slotPlayhead);
        m_fed.clear();
    }
    m_feeding = want;

    // The lists with a cue that acts on the timeline: their steps watched.
    const ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues() || l.chaser == invalidId() || m_watched.contains(l.chaser))
                continue;
            bool acts = false;
            for (const Cue &c : l.cues)
                acts = acts || c.timelineAction != TimelineAction::None;
            if (acts)
                if (Chaser *ch = qobject_cast<Chaser *>(m_doc->function(l.chaser)))
                    watchChaser(ch);
        }
}

void TimelineCues::watchChaser(Chaser *chaser)
{
    const quint32 id = chaser->id();
    m_watched.insert(id);
    connect(chaser, &Chaser::currentStepChanged, this, [this, id](int step) { slotStep(id, step); },
            Qt::QueuedConnection);
    connect(chaser, &QObject::destroyed, this, [this, id]() { m_watched.remove(id); });
}

void TimelineCues::slotStarted(quint32 fid)
{
    Function *f = m_doc->function(fid);
    if (Show *show = qobject_cast<Show *>(f))
        attach(show);
    else if (Chaser *ch = qobject_cast<Chaser *>(f))
    {
        // A list's step before it was watched (a cue just given an action).
        if (!m_watched.contains(fid))
        {
            refreshFeed();
            if (m_watched.contains(fid) && ch->isRunning())
                slotStep(fid, ch->currentStepIndex());
        }
    }
}

void TimelineCues::slotStopped(quint32 fid)
{
    if (!m_show.isNull() && m_show->id() == fid)
    {
        m_clock->rejoin();
        refreshFeed();
        return;
    }
    const ShowTreeController *st = m_doc->showTree();
    quint32 listId = invalidId();
    if (st != nullptr && st->productionOfChaser(fid, &listId) != invalidId())
        m_lastCue.remove(listId);       // started again on the same cue: it acts again
}

void TimelineCues::slotPlayhead(quint32 ms)
{
    /* Queued: the show may be gone by the time it lands (a show deleted, or
       the workspace cleared, while it played). sender() is then null too, so
       it would match the null m_fed. */
    if (m_fed.isNull() || sender() != m_fed.data())
        return;
    m_clock->setTimelineStamp(m_fed->showStamp()->load(std::memory_order_relaxed));
    m_clock->feed(ms);
}

void TimelineCues::slotStep(quint32 chaserId, int step)
{
    const ShowTreeController *st = m_doc->showTree();
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(chaserId));
    if (st == nullptr || ch == nullptr || step < 0 || !ch->isRunning())
        return;
    quint32 listId = invalidId();
    if (st->productionOfChaser(chaserId, &listId) == invalidId())
        return;
    const CueList *l = st->cueList(listId);
    const ChaserStep *s = ch->stepAt(step);
    if (l == nullptr || s == nullptr || l->looks || l->isSubCues())
        return;
    // The cue at that step: its Collection, or (with sub-cues) their chaser.
    const Cue *cue = nullptr;
    for (const Cue &c : l->cues)
    {
        if (c.collection != invalidId() && c.collection == s->fid)
            cue = &c;
        else if (const CueList *subs = st->cueList(st->subCueList(c.id)))
            if (subs->chaser != invalidId() && subs->chaser == s->fid)
                cue = &c;
        if (cue != nullptr)
            break;
    }
    if (cue == nullptr || m_lastCue.value(listId, invalidId()) == cue->id)
        return;
    m_lastCue.insert(listId, cue->id);
    if (cue->timelineAction == TimelineAction::None)
        return;
    const Cue copy = *cue;          // what it does may edit the tree
    QString why;
    if (!perform(copy, &why))
    {
        const QString line = tr("Cue %1: %2").arg(st->cueNumber(*l, l->indexOf(copy.id)), why);
        if (ShowControl *sc = m_doc->showControl())
            sc->say(line, false);
        emit acted(line, false);
    }
}

/****************************************************************************
 * Places
 ****************************************************************************/

QString TimelineCues::formatTime(qint64 ms)
{
    if (ms < 0)
        ms = 0;
    const qint64 s = ms / 1000;
    if (s >= 3600)
        return QStringLiteral("%1:%2:%3").arg(s / 3600).arg((s % 3600) / 60, 2, 10, QChar('0'))
                                         .arg(s % 60, 2, 10, QChar('0'));
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
}

QString TimelineCues::placeAt(const Show *show, quint32 ms)
{
    if (show == nullptr)
        return QString();
    const QMap<quint32, ShowMarker> markers = show->markers();
    QString best;
    for (auto it = markers.constBegin(); it != markers.constEnd(); ++it)
        if (it.key() <= ms && (ms < it.value().end || it.value().end <= it.key()))
            best = it.value().label;            // the latest that started
    if (!best.isEmpty())
        return best;
    Doc *doc = show->doc();
    for (const Track *t : show->tracks())
        for (const ShowFunction *sf : t->showFunctions())
        {
            if (ms < sf->startTime() || doc == nullptr)
                continue;
            const Function *f = doc->function(sf->functionID());
            if (f != nullptr && f->type() == Function::AudioType && ms < sf->startTime() + sf->duration(doc))
                return f->name();
        }
    return QString();
}

bool TimelineCues::resolvePlace(const Show *show, const QString &at, quint32 *ms, QString *why)
{
    const QString text = at.trimmed();
    if (text.isEmpty())
    {
        *ms = 0;
        return true;
    }
    // A time: 83, 83.5, 1:23, 1:23.5, 1:01:23, or hh:mm:ss:ff.
    static const QRegularExpression timeLike(QStringLiteral("^[0-9]+([:.][0-9]+)*$"));
    if (timeLike.match(text).hasMatch())
    {
        const QStringList parts = text.split(QLatin1Char(':'));
        if (parts.size() == 4)
        {
            qint32 v = 0;
            if (TimecodeCues::parse(text, 30, &v))
            {
                *ms = quint32(v);
                return true;
            }
        }
        else if (parts.size() <= 3)
        {
            double total = 0;
            bool ok = true;
            for (int i = 0; i < parts.size(); ++i)
            {
                bool partOk = false;
                const double v = parts.at(i).toDouble(&partOk);
                ok = ok && partOk && v >= 0 && (i == 0 || v < 60);    // 1:75 is no time
                total = total * 60 + v;
            }
            if (ok && total * 1000.0 < double(0x7FFFFFFF))
            {
                *ms = quint32(total * 1000.0 + 0.5);
                return true;
            }
        }
        if (why != nullptr)
            *why = tr("“%1” is not a time: write 1:23, 83 or 00:01:23:10").arg(text);
        return false;
    }
    if (show == nullptr)
    {
        if (why != nullptr)
            *why = tr("no Show to find “%1” on").arg(text);
        return false;
    }
    const QMap<quint32, ShowMarker> markers = show->markers();
    for (auto it = markers.constBegin(); it != markers.constEnd(); ++it)
        if (it.value().label.trimmed().compare(text, Qt::CaseInsensitive) == 0)
        {
            *ms = it.key();
            return true;
        }
    if (Doc *doc = show->doc())
    {
        quint32 best = UINT_MAX;
        for (const Track *t : show->tracks())
            for (const ShowFunction *sf : t->showFunctions())
            {
                const Function *f = doc->function(sf->functionID());
                if (f != nullptr && f->type() == Function::AudioType
                    && f->name().trimmed().compare(text, Qt::CaseInsensitive) == 0)
                    best = qMin(best, sf->startTime());
            }
        if (best != UINT_MAX)
        {
            *ms = best;
            return true;
        }
    }
    if (why != nullptr)
        *why = tr("no marker or song “%1” on %2").arg(text, show->name());
    return false;
}

Show *TimelineCues::showFor(quint32 showId, QString *why) const
{
    if (showId != invalidId())
    {
        if (Show *s = qobject_cast<Show *>(m_doc->function(showId)))
            return s;
        if (why != nullptr)
            *why = tr("its Show is gone");
        return nullptr;
    }
    if (!m_show.isNull())
        return m_show.data();
    const QList<Function *> shows = m_doc->functionsByType(Function::ShowType);
    if (shows.count() == 1)
        return qobject_cast<Show *>(shows.first());
    if (why != nullptr)
        *why = shows.isEmpty() ? tr("there is no Show timeline") : tr("pick the Show it plays");
    return nullptr;
}

QString TimelineCues::describe(const Cue &cue) const
{
    QString show;
    if (cue.timelineShow != invalidId())
        if (const Function *f = m_doc->function(cue.timelineShow))
            show = f->name();
    switch (cue.timelineAction)
    {
        case TimelineAction::Play:
            if (show.isEmpty())
                return cue.timelineAt.isEmpty() ? tr("Plays the timeline")
                                                : tr("Plays the timeline from %1").arg(cue.timelineAt);
            return cue.timelineAt.isEmpty() ? tr("Plays %1").arg(show)
                                            : tr("Plays %1 from %2").arg(show, cue.timelineAt);
        case TimelineAction::Stop:
            return tr("Stops the timeline");
        case TimelineAction::Jump:
            return tr("Jumps the timeline to %1").arg(cue.timelineAt);
        case TimelineAction::None:
            break;
    }
    return QString();
}

QString TimelineCues::handOffText(quint32 chaserId) const
{
    if (!follows(chaserId))
        return QString();
    if (!playing())
        return tr("Waiting for GO — the timeline is stopped");
    const qint64 pos = position();
    QString head = placeAt(m_show.data(), quint32(qMax<qint64>(0, pos)));
    if (head.isEmpty())
        head = m_show->name();
    QString text = tr("Timeline: %1 ▸ %2").arg(head, formatTime(pos));
    QString cue;
    qint32 at = 0;
    if (m_clock->next(chaserId, &cue, &at))
    {
        const qint64 s = (qint64(at) - pos + 999) / 1000;
        const QString wait = s >= 60 ? tr("in %1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'))
                                     : tr("in %1 s").arg(s);
        // Stopped by hand while the timeline plays on: a GO by hand first.
        const ShowControl *sc = m_doc->showControl();
        if (sc != nullptr && sc->timecodeWaits(chaserId))
            text += tr(" — cue %1 waits for GO").arg(cue);
        else
            text += tr(" — next timed cue %1 %2").arg(cue, wait);
    }
    else
        text += tr(" — no more timed cues: GO for the next");
    return text;
}

/****************************************************************************
 * Actions
 ****************************************************************************/

bool TimelineCues::perform(const Cue &cue, QString *why)
{
    QString reason;
    bool ok = false;
    switch (cue.timelineAction)
    {
        case TimelineAction::None:
            return true;
        case TimelineAction::Stop:
        {
            // Nothing playing: nothing to stop, and that is fine.
            Show *s = cue.timelineShow != invalidId() ? showFor(cue.timelineShow, &reason) : m_show.data();
            if (s != nullptr)
                stop(s);
            ok = reason.isEmpty();
            break;
        }
        case TimelineAction::Play:
        case TimelineAction::Jump:
        {
            Show *s = showFor(cue.timelineShow, &reason);
            quint32 ms = 0;
            if (s == nullptr)
                break;
            if (cue.timelineAction == TimelineAction::Jump && cue.timelineAt.trimmed().isEmpty())
            {
                reason = tr("Jump to marker names no marker");
                break;
            }
            if (!resolvePlace(s, cue.timelineAt, &ms, &reason))
                break;
            ok = cue.timelineAction == TimelineAction::Play ? play(s, ms) : jump(s, ms);
            break;
        }
    }
    if (!ok && why != nullptr)
        *why = reason;
    return ok;
}

bool TimelineCues::play(Show *show, quint32 ms)
{
    if (show == nullptr)
        return false;
    // One timeline at a time.
    if (!m_show.isNull() && m_show != show && m_show->isRunning())
        stop(m_show.data());
    if (show->isRunning() && !show->stopped())
    {
        show->seekRunning(ms);
        if (show->isPaused())
            show->setPause(false);
        return true;
    }
    if (show->isRunning())
        show->stopAndWait();            // a stop the next tick carries out: let it land
    m_pendingShow = show;
    m_pendingFrom = ms;
    if (m_player && m_player(show, qint64(ms)))
        return true;
    show->start(m_doc->masterTimer(), FunctionParent::master(), ms);
    return true;
}

bool TimelineCues::stop(Show *show)
{
    if (show == nullptr)
        show = m_show.data();
    if (show == nullptr)
        return false;
    if (m_pendingShow == show)
        m_pendingShow.clear();          // a count-in stopped: it never started from there
    // The Shows tab first: a count-in is stopped there too.
    if (m_player && m_player(show, -1))
        return true;
    if (!show->isRunning())
        return false;
    show->stop(FunctionParent::master());
    return true;
}

bool TimelineCues::jump(Show *show, quint32 ms)
{
    if (show == nullptr)
        return false;
    if (show->isRunning() && !show->stopped())
    {
        show->seekRunning(ms);
        if (show->isPaused())
            show->setPause(false);
        return true;
    }
    return play(show, ms);
}
