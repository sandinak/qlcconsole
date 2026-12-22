/*
  Q Light Controller Plus
  cuelistclip.cpp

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

#include "cuelistclip.h"
#include "showtreecontroller.h"
#include "showfunction.h"
#include "track.h"
#include "show.h"
#include "doc.h"

using namespace ShowTree;

static QString trc(const char *text)
{
    return QCoreApplication::translate("CueListClip", text);
}

quint32 CueListClip::listOfChaser(const Doc *doc, quint32 chaserId)
{
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    if (st == nullptr || chaserId == invalidId())
        return invalidId();
    quint32 listId = invalidId();
    if (st->productionOfChaser(chaserId, &listId) == invalidId())
        return invalidId();
    const CueList *l = st->cueList(listId);
    if (l == nullptr || l->looks || l->isSubCues() || l->chaser != chaserId)
        return invalidId();
    return listId;
}

qint32 CueListClip::base(const Show *show, const CueList &list)
{
    if (show == nullptr || !list.followTimecode || list.timecodeClock == TimecodeClock::Timeline)
        return 0;
    return qint32(qMin<quint32>(show->timecodeOffset(), 0x7FFFFFFF));
}

CueListClip::Layout CueListClip::layout(const Doc *doc, quint32 listId, qint32 baseMs)
{
    Layout out;
    const ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    const CueList *l = st != nullptr ? st->cueList(listId) : nullptr;
    if (l == nullptr)
        return out;
    out.list = listId;
    out.name = l->name;

    const QList<Section> secs = st->sections(listId);
    qint32 tail = kTailMs;
    qint32 lastTimed = -1;
    int open = 0;                   // the first GO cue with no timed cue after it yet
    for (int i = 0; i < l->cues.count(); ++i)
    {
        const Cue &c = l->cues.at(i);
        if (c.timecode < 0)
        {
            out.untimed++;
            GoCue g;
            g.cue = c.id;
            g.number = st->cueNumber(*l, i);
            g.name = c.name;
            g.skip = c.skip;
            g.from = lastTimed;
            // Never outside its own section, where that has a start.
            for (const Section &sec : secs)
            {
                if (sec.start < 0)
                    continue;
                const qint32 start = qMax(0, sec.start - baseMs);
                if (sec.first <= i)
                    g.from = qMax(g.from, start);
                else if (g.to < 0 || start < g.to)
                    g.to = start;
            }
            out.goCues << g;
            continue;
        }
        Tick t;
        t.cue = c.id;
        t.number = st->cueNumber(*l, i);
        t.name = c.name;
        t.ms = c.timecode - baseMs;
        t.anchor = c.tcAnchor;
        t.fromBase = c.tcFromSection;
        t.skip = c.skip;
        out.ticks << t;
        lastTimed = qMax(0, t.ms);
        for (; open < out.goCues.count(); ++open)
        {
            GoCue &g = out.goCues[open];
            g.to = g.to < 0 ? lastTimed : qMin(g.to, lastTimed);
        }
        if (out.first < 0 || t.ms < out.first)
            out.first = t.ms;
        if (t.ms >= out.last)
        {
            out.last = t.ms;
            tail = qMax<qint32>(kTailMs, qint32(qMin<uint>(c.fadeIn, 60000)));
        }
    }

    for (int s = 0; s < secs.count(); ++s)
    {
        const Section &sec = secs.at(s);
        Band b;
        b.section = s;
        b.title = sectionTitle(sec);
        b.hasStart = sec.start >= 0;
        if (b.hasStart)
            b.start = sec.start - baseMs;
        else
            for (int i = sec.first; i >= 0 && i <= sec.last && i < l->cues.count(); ++i)
                if (l->cues.at(i).timecode >= 0 && (b.start < 0 || l->cues.at(i).timecode - baseMs < b.start))
                    b.start = l->cues.at(i).timecode - baseMs;
        if (b.start < 0 && !b.hasStart)
            continue;
        out.bands << b;
        if (out.first < 0 || b.start < out.first)
            out.first = b.start;
        out.last = qMax(out.last, b.start);
    }
    if (out.first < 0)
        return out;
    out.last += tail;
    for (int i = 0; i < out.bands.count(); ++i)
        out.bands[i].end = i + 1 < out.bands.count() ? qMax(out.bands.at(i).start, out.bands.at(i + 1).start)
                                                     : out.last;
    return out;
}

ShowFunction *CueListClip::clipOf(const Show *show, quint32 chaserId, Track **track)
{
    if (show == nullptr)
        return nullptr;
    for (Track *t : show->tracks())
    {
        if (t == nullptr)
            continue;
        for (ShowFunction *sf : t->showFunctions())
            if (sf->cueTimes() && sf->functionID() == chaserId)
            {
                if (track != nullptr)
                    *track = t;
                return sf;
            }
    }
    return nullptr;
}

bool CueListClip::listensTo(const Doc *doc, quint32 chaserId, const Show *show)
{
    if (doc == nullptr)
        return true;
    bool anywhere = false;
    for (Function *f : doc->functionsByType(Function::ShowType))
    {
        if (clipOf(qobject_cast<Show *>(f), chaserId) == nullptr)
            continue;
        if (f == show)
            return true;
        anywhere = true;
    }
    return !anywhere;
}

bool CueListClip::place(Doc *doc, quint32 listId, const Show *show, quint32 dropMs, QString *said)
{
    ShowTreeController *st = doc != nullptr ? doc->showTree() : nullptr;
    const CueList *l = st != nullptr ? st->cueList(listId) : nullptr;
    if (l == nullptr)
        return false;
    const QString name = l->name;
    const quint64 before = st->undoStamp();

    if (!l->followTimecode)
    {
        st->setListTimecodeClock(listId, TimecodeClock::Timeline);
        st->setListFollowTimecode(listId, true);
    }
    l = st->cueList(listId);
    if (l == nullptr)
        return false;
    bool anyTimed = false;
    for (const Cue &c : l->cues)
        anyTimed = anyTimed || c.timecode >= 0;

    QString text;
    if (!anyTimed)
    {
        const qint32 from = qint32(qMin<quint32>(dropMs, 0x7FFFFFFF)) + base(show, *l);
        QList<quint32> cues;
        for (const Cue &c : l->cues)
            if (!c.skip)
                cues << c.id;
        for (int i = 0; i < cues.count(); ++i)
            st->setCueTimecode(cues.at(i), from + i * kSpacingMs);
        text = trc("%1: %2 cues spaced %3 s apart from %4 -- drag a tick to set a cue's time")
                   .arg(name).arg(cues.count()).arg(kSpacingMs / 1000).arg(formatTime(dropMs));
    }
    else
    {
        const Layout lay = layout(doc, listId, base(show, *l));
        text = trc("%1 sits at its cue times, %2").arg(name, formatTime(qMax(0, lay.first)));
    }
    const bool changed = st->undoStamp() != before;
    if (changed)
        st->groupStepsSince(before, trc("Place %1 on the timeline").arg(name));
    if (said != nullptr)
        *said = text;
    return changed;
}

QString CueListClip::formatTime(qint64 ms)
{
    const bool neg = ms < 0;
    const qint64 u = neg ? -ms : ms;
    const qint64 tenths = (u + 50) / 100;
    const qint64 sec = tenths / 10;
    QString t;
    if (sec >= 3600)
        t = QStringLiteral("%1:%2:%3.%4").arg(sec / 3600).arg((sec % 3600) / 60, 2, 10, QChar('0'))
                .arg(sec % 60, 2, 10, QChar('0')).arg(tenths % 10);
    else
        t = QStringLiteral("%1:%2.%3").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0')).arg(tenths % 10);
    return neg ? QStringLiteral("-") + t : t;
}
