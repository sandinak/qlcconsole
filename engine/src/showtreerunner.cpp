/*
  Q Light Controller Plus
  showtreerunner.cpp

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

/* What the cue runner (docs/design/SHOW_TREE_DESIGN.md §6B, P7) reads of the tree: which
   cue a chaser step is, and the "what changes" line -- computed from the
   resolved tracking, not from DMX, so it reads as the operator thinks:
   "Towers → Red, spread +5; BackStage in → Green, Intensity 45%". */

#include "chaser.h"
#include "showcontrol.h"
#include "showtreecontroller.h"
#include <QThread>
#include <QLocale>
#include <QHash>
#include <QSet>

#include "qlcpalette.h"
#include "function.h"
#include "doc.h"

using namespace ShowTree;

quint32 ShowTreeController::cueOfStep(quint32 listId, int step, int subStep) const
{
    const CueList *list = cueList(listId);
    if (list == nullptr || step < 0 || step >= list->cues.count())
        return invalidId();
    // A step is the cue at that place in tonight's running order.
    const quint32 cueId = list->cues.at(playOrderOf(listId).at(step)).id;
    if (subStep < 0)
        return cueId;
    const CueList *subs = cueList(subCueList(cueId));
    if (subs == nullptr || subStep >= subs->cues.count())
        return invalidId();
    return subs->cues.at(subStep).id;
}

void ShowTreeController::startListAt(quint32 cueId)
{
    quint32 mainCue = cueId;
    int sub = -1;
    if (isSubCue(cueId, &mainCue))
    {
        const CueList *subs = listOfCue(cueId);
        sub = subs != nullptr ? subs->indexOf(cueId) : -1;
    }
    const CueList *list = listOfCue(mainCue);
    ShowControl *sc = m_doc->showControl();
    if (list == nullptr || sc == nullptr || list->looks || list->isSubCues() || list->chaser == invalidId())
        return;
    const int step = int(playOrderOf(list->id).indexOf(list->indexOf(mainCue)));
    // Only sub-cues on Sub GO start by themselves; a chase starts with its cue.
    const Chaser *chaser = qobject_cast<const Chaser *>(m_doc->function(list->chaser));
    if (chaser == nullptr || !chaser->isSubGoStep(step))
        sub = -1;
    sc->pickPlace(list->chaser, step, sub);
}

QList<quint32> ShowTreeController::ownLayerOrder(quint32 cueId) const
{
    QList<quint32> out;
    const Cue *c = cue(cueId);
    if (c == nullptr)
        return out;
    /* As the tree builds them (ShowTreeView): a child goes under its parent
       when the parent came before it in the cue's list, otherwise at the top. */
    QHash<quint32, QList<quint32>> children;
    QList<quint32> tops;
    QSet<quint32> placed;
    for (const Layer &l : c->layers)
    {
        if (l.parent != invalidId() && placed.contains(l.parent))
            children[l.parent] << l.id;
        else
            tops << l.id;
        placed.insert(l.id);
    }
    QList<quint32> stack;
    for (int i = int(tops.size()) - 1; i >= 0; --i)
        stack << tops.at(i);
    while (!stack.isEmpty())
    {
        const quint32 id = stack.takeLast();
        out << id;
        const QList<quint32> kids = children.value(id);
        for (int i = int(kids.size()) - 1; i >= 0; --i)
            stack << kids.at(i);
    }
    return out;
}

ShowTreeController::ReadCache::ReadCache(const ShowTreeController *st)
    : m_st(st)
{
    if (m_st == nullptr)
        return;
    if (m_st->m_readCacheDepth++ == 0)
        m_st->m_readCacheThread = QThread::currentThread();
}

ShowTreeController::ReadCache::~ReadCache()
{
    if (m_st == nullptr)
        return;
    if (--m_st->m_readCacheDepth == 0)
    {
        m_st->m_readCacheThread = nullptr;
        m_st->m_readResolved.clear();
        m_st->m_readLevels.clear();
        m_st->m_readDimmers.clear();
    }
}

bool ShowTreeController::readCached() const
{
    return m_readCacheDepth > 0 && m_readCacheThread == QThread::currentThread();
}

bool ShowTreeController::resolvedCue(quint32 cueId, ResolvedCue *out) const
{
    const CueList *list = listOfCue(cueId);
    if (list == nullptr)
        return false;
    const bool cached = readCached();
    if (cached && !m_readResolved.contains(list->id))
        m_readResolved.insert(list->id, resolved(*list));
    const QList<ResolvedCue> rs = cached ? m_readResolved.value(list->id) : resolved(*list);
    const int at = list->indexOf(cueId);
    if (at < 0 || at >= rs.count())
        return false;
    *out = rs.at(at);
    return true;
}

QString ShowTreeController::changeLine(quint32 fromCue, quint32 toCue) const
{
    ResolvedCue to, from;
    if (!resolvedCue(toCue, &to))
        return QString();
    if (fromCue != invalidId() && !resolvedCue(fromCue, &from))
        from = ResolvedCue();

    // What a layer plays, per key, as a person reads it.
    auto values = [this](const ResolvedLayer &l) {
        QList<QPair<QString, QString>> out;
        QList<Look> played = l.playedLooks();
        for (const QString &k : { KeySpread, KeyGrouping, KeyCross })
            if (l.values.contains(k) && !l.values.value(k).look.none)
                played << l.values.value(k).look;
        for (const Look &look : played)
        {
            QStringList names;
            for (quint32 pid : look.palettes)
            {
                const QLCPalette *p = m_doc->palette(pid);
                names << (p == nullptr ? tr("(missing)") : p->name());
            }
            for (quint32 pid : look.own)
                if (const QLCPalette *p = m_doc->palette(pid))
                    names << tr("own %1").arg(p->name());
            QString text = names.join(QStringLiteral(" + "));
            if (isLineParamKey(look.key))
                text = lineParamText(look.key, look.value);
            // Colour and Dimmer bare ("Red", "Intensity 45%"); the rest
            // say what they are ("gobo Breakup", "spread +5").
            if (look.key != KeyColour && look.key != KeyDimmer)
                text = keyLabel(look.key).toLower() + QLatin1Char(' ') + text;
            out << qMakePair(look.key, text);
        }
        return out;
    };
    auto label = [this](const ResolvedLayer &l) {
        return l.name.isEmpty() ? targetLabel(l.target) : l.name;
    };

    QStringList parts;
    for (const ResolvedLayer &l : to.layers)
    {
        const QList<QPair<QString, QString>> now = values(l);
        if (now.isEmpty())
            continue;
        const ResolvedLayer *was = from.layer(l.target);
        QHash<QString, QString> before;
        if (was != nullptr)
            for (const auto &kv : values(*was))
                before.insert(kv.first, kv.second);
        QStringList changed;
        for (const auto &kv : now)
            if (!before.contains(kv.first) || before.value(kv.first) != kv.second)
                changed << kv.second;
        // Turned off here: what it had that it no longer plays.
        if (was != nullptr)
            for (auto it = before.constBegin(); it != before.constEnd(); ++it)
            {
                bool still = false;
                for (const auto &kv : now)
                    still = still || kv.first == it.key();
                if (!still)
                    changed << tr("no %1").arg(keyLabel(it.key()).toLower());
            }
        if (changed.isEmpty())
            continue;
        const bool fresh = was == nullptr || values(*was).isEmpty();
        parts << (fresh ? tr("%1 in → %2") : tr("%1 → %2")).arg(label(l), changed.join(QStringLiteral(", ")));
    }
    for (const ResolvedLayer &l : from.layers)
        if (!values(l).isEmpty() && (to.layer(l.target) == nullptr || values(*to.layer(l.target)).isEmpty()))
            parts << tr("%1 out").arg(label(l));
    return parts.join(QStringLiteral("; "));
}

/* A time as the crew says it: "3 s", "0.5 s", "1 min 30 s". */
static QString crewTime(uint ms)
{
    if (ms >= 60000)
    {
        const uint secs = (ms + 500) / 1000;
        return secs % 60 == 0 ? QObject::tr("%1 min").arg(secs / 60)
                              : QObject::tr("%1 min %2 s").arg(secs / 60).arg(secs % 60);
    }
    return QObject::tr("%1 s").arg(QLocale::c().toString(ms / 1000.0, 'f', ms % 1000 == 0 ? 0 : (ms % 100 == 0 ? 1 : 2)));
}

QString ShowTreeController::goLogLine(const QString &verb, quint32 fromCue, quint32 toCue) const
{
    const CueList *list = listOfCue(toCue);
    const Cue *c = list == nullptr ? nullptr : list->cue(toCue);
    ResolvedCue to;
    if (c == nullptr || !resolvedCue(toCue, &to))
        return tr("%1 \u2192 (no such cue)").arg(verb);

    QString head = tr("%1 \u2192 cue %2").arg(verb, cueNumber(*list, list->indexOf(toCue)));
    if (!c->name.isEmpty())
        head += QStringLiteral(" '") + c->name + QLatin1Char('\'');
    QStringList timing;
    if (c->fadeIn > 0)
        timing << tr("fade in %1").arg(crewTime(c->fadeIn));
    if (c->hold != Function::infiniteSpeed())
        timing << tr("follows after %1").arg(crewTime(c->hold));
    if (!timing.isEmpty())
        head += QStringLiteral(" (") + timing.join(QStringLiteral(", ")) + QLatin1Char(')');

    QStringList parts;
    const QString change = changeLine(fromCue, toCue);
    parts << (change.isEmpty() ? tr("no change") : change);

    // Layers that carried in from earlier cues unchanged: tracked.
    QStringList tracked;
    for (const ResolvedLayer &l : to.layers)
    {
        if (l.values.isEmpty())
            continue;
        bool all = true;
        for (const ResolvedValue &v : l.values)
            all = all && v.origin == Origin::Tracked;
        if (all)
            tracked << (l.name.isEmpty() ? targetLabel(l.target) : l.name);
    }
    if (!tracked.isEmpty())
        parts << tr("%1 tracked").arg(tracked.join(QStringLiteral(", ")));
    return head + QStringLiteral(": ") + parts.join(QStringLiteral("; "));
}

QString ShowTreeController::hitLogLine(quint32 hitId) const
{
    const CueList *list = listOfCue(hitId);
    const Cue *c = list == nullptr ? nullptr : list->cue(hitId);
    if (c == nullptr)
        return tr("HIT \u2192 (no such hit)");
    QString head = tr("HIT \u2192 '%1'").arg(hitNumber(hitId).isEmpty() ? c->name : hitName(hitId));
    const QString place = hitPlace(hitId);
    if (!place.isEmpty())
        head += QStringLiteral(" (") + place + QLatin1Char(')');
    // From dark: what the hit lays over the cue playing.
    const QString what = changeLine(invalidId(), hitId);
    return head + QStringLiteral(": ") + (what.isEmpty() ? tr("no change") : what);
}
