/*
  Q Light Controller Plus
  showtreemoves.cpp

  A target's move, recorded in a cue (docs/design/BLOCKING.md, "Moves in a
  cue"). Where the targets stand is kept in blocking sets, which several
  cues can share; here a cue is read and edited one target at a time, as a
  layer is: what it moves itself, what tracks in, and an edit that changes
  that cue and the ones it tracks into, never a cue before it.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <functional>

#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "qlcpalette.h"
#include "paletteops.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
    // Nearer than this is where it was: a drag there and back is no move.
    const float kSame = 0.005f;

    bool samePoints(const QVector<QVector3D> &a, const QVector<QVector3D> &b)
    {
        if (a.size() != b.size())
            return false;
        for (int i = 0; i < a.size(); ++i)
            if ((a.at(i) - b.at(i)).length() >= kSame)
                return false;
        return true;
    }

    bool sameSize(const QSizeF &a, const QSizeF &b)
    {
        return qAbs(a.width() - b.width()) < double(kSame) && qAbs(a.height() - b.height()) < double(kSame);
    }

    void reaimAt(Doc *doc, const QSet<quint32> &targets)
    {
        for (Function *f : doc->functionsByType(Function::SceneType))
        {
            Scene *s = qobject_cast<Scene *>(f);
            if (s == nullptr || !s->isRunning())
                continue;
            for (quint32 pid : s->runtimePalettes())
            {
                const QLCPalette *p = doc->palette(pid);
                if (p != nullptr && p->type() == QLCPalette::Aim && targets.contains(p->stageTargetId()))
                {
                    s->requestReaim();
                    break;
                }
            }
        }
    }
}

bool ShowTreeController::setRecordingMoves(bool on)
{
    quint32 want = invalidId();
    if (on)
    {
        const CueList *list = m_doc->mode() == Doc::Design ? listOfCue(editedCue()) : nullptr;
        if (list == nullptr || list->looks)
            return false;               // no cue to record in
        want = editedCue();
    }
    if (want == m_movesCue)
        return true;
    m_movesCue = want;
    emit recordingMovesChanged();
    return true;
}

StageTarget::Blocked ShowTreeController::targetState(const StageTarget *t, quint32 set)
{
    StageTarget::Blocked b;
    if (t == nullptr || set == 0 || set == invalidId())
        return b;
    b = t->blocked(set);
    if (b.hasOffset && b.offset.length() < kSame)
        b.hasOffset = false;
    if (b.hasLine && samePoints(b.linePoints, t->linePoints()))
        b.hasLine = false;
    if (b.hasFootprint && sameSize(b.footprint, t->footprint()))
        b.hasFootprint = false;
    if (StageTarget::isHandPropKind(t->kind()))
    {
        quint32 who = UINT_MAX, home = UINT_MAX;
        const StageTarget::Hold here = t->holdIn(set, &who);
        if (here == t->holdIn(0, &home) && who == home)
            b.hold = StageTarget::Hold::Unset;
    }
    else if (b.hold != StageTarget::Hold::OffStage)
        b.hold = StageTarget::Hold::Unset;
    if (!b.hasOffset)
        b.offset = QVector3D();
    if (!b.hasLine)
        b.linePoints.clear();
    if (!b.hasFootprint)
        b.footprint = QSizeF();
    if (b.hold != StageTarget::Hold::HeldBy)
        b.holder = UINT_MAX;
    return b;
}

bool ShowTreeController::sameTargetState(const StageTarget::Blocked &a, const StageTarget::Blocked &b)
{
    return a.hold == b.hold && (a.hold != StageTarget::Hold::HeldBy || a.holder == b.holder)
           && ((a.hasOffset ? a.offset : QVector3D()) - (b.hasOffset ? b.offset : QVector3D())).length() < kSame
           && a.hasLine == b.hasLine && (!a.hasLine || samePoints(a.linePoints, b.linePoints))
           && a.hasFootprint == b.hasFootprint && (!a.hasFootprint || sameSize(a.footprint, b.footprint));
}

QHash<quint32, quint32> ShowTreeController::allCueBlockings() const
{
    QHash<quint32, quint32> out;
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
        {
            if (l.looks)
                continue;
            const QVector<quint32> sets = listBlockings(l);
            for (int i = 0; i < l.cues.count(); ++i)
                out.insert(l.cues.at(i).id, sets.at(i));
        }
    return out;
}

quint32 ShowTreeController::blockingBefore(quint32 cueId) const
{
    const CueList *list = listOfCue(cueId);
    if (list == nullptr || list->looks)
        return 0;
    for (int i = list->indexOf(cueId) - 1; i >= 0; --i)
        if (!list->cues.at(i).skip)
            return cueBlocking(list->cues.at(i).id);
    if (!list->isSubCues())
        return 0;
    const quint32 b = cueBlocking(list->subOf);
    return b == invalidId() ? 0 : b;
}

QList<ShowTreeController::TargetMove> ShowTreeController::cueTargetMoves(quint32 cueId) const
{
    QList<TargetMove> own, tracked;
    const MonitorProperties *mp = m_doc->monitorProperties();
    const CueList *list = listOfCue(cueId);
    if (mp == nullptr || list == nullptr || list->looks)
        return own;
    const quint32 here = cueBlocking(cueId);
    const quint32 before = blockingBefore(cueId);
    if (here == 0 && before == 0)
        return own;                     // what most cues are: nothing to walk

    QList<StageTarget *> targets = mp->stageTargets();
    std::sort(targets.begin(), targets.end(), [](const StageTarget *a, const StageTarget *b) {
        const int c = a->name().localeAwareCompare(b->name());
        return c != 0 ? c < 0 : a->id() < b->id();
    });
    for (const StageTarget *t : std::as_const(targets))
    {
        const StageTarget::Blocked now = targetState(t, here);
        const StageTarget::Blocked was = targetState(t, before);
        TargetMove m;
        m.target = t->id();
        m.blocking = here;
        m.home = now.isEmpty();
        m.offStage = now.hold == StageTarget::Hold::OffStage;
        m.held = now.hold == StageTarget::Hold::HeldBy;
        if (!sameTargetState(now, was))
        {
            m.fromCue = cueId;
            own << m;
            continue;
        }
        if (m.home)
            continue;
        // Back to the cue that put it there.
        m.own = false;
        quint32 at = cueId;
        int n = 0;
        for (int guard = 0; guard < 100000; ++guard)
        {
            const CueList *l = listOfCue(at);
            quint32 prev = invalidId();
            for (int i = l->indexOf(at) - 1; i >= 0 && prev == invalidId(); --i)
                if (!l->cues.at(i).skip)
                    prev = l->cues.at(i).id;
            if (prev == invalidId() && l->isSubCues() && listOfCue(l->subOf) != nullptr)
                prev = l->subOf;
            if (prev == invalidId())
                break;
            at = prev;
            ++n;
            if (!sameTargetState(targetState(t, blockingBefore(at)), now))
                break;
        }
        m.fromCue = at;
        m.cues = n;
        tracked << m;
    }
    return own + tracked;
}

QList<quint32> ShowTreeController::targetMoveReach(quint32 cueId, quint32 targetId) const
{
    QList<quint32> out;
    const CueList *list = listOfCue(cueId);
    if (list == nullptr || list->looks)
        return out;
    const MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = targetId == invalidId() ? nullptr : mp->stageTarget(targetId);
    const QHash<quint32, quint32> sets = allCueBlockings();
    const StageTarget::Blocked was = targetState(t, sets.value(cueId));

    // Whether what is recorded tracks into @c c, which has its own say.
    auto takes = [&](const Cue &c) {
        if (c.blocking == invalidId())
            return true;
        if (c.blocking == 0)
            return false;               // Default, on purpose: everyone goes home
        return t == nullptr || sameTargetState(targetState(t, c.blocking), was);
    };
    std::function<void(quint32, int)> into = [&](quint32 parent, int depth) {
        const CueList *subs = depth > 8 ? nullptr : cueList(subCueList(parent));
        if (subs == nullptr)
            return;
        for (const Cue &c : subs->cues)
        {
            const bool in = takes(c);
            if (in)
                out << c.id;
            else if (!c.skip)
                break;
        }
    };
    out << cueId;
    into(cueId, 0);
    const int at = list->indexOf(cueId);
    if (list->cues.at(at).skip)
        return out;                     // a skipped cue passes nothing on
    for (int i = at + 1; i < list->cues.count(); ++i)
    {
        const Cue &c = list->cues.at(i);
        if (takes(c))
        {
            out << c.id;
            into(c.id, 0);
        }
        else if (!c.skip)
            break;
    }
    return out;
}

QString ShowTreeController::cueTitle(quint32 cueId) const
{
    const CueList *list = listOfCue(cueId);
    return list == nullptr ? QString() : cueLabel(*list, list->indexOf(cueId));
}

QString ShowTreeController::targetMoveReachText(quint32 cueId, const QList<quint32> &targets) const
{
    QList<quint32> cues;
    for (quint32 t : targets.isEmpty() ? QList<quint32>{ invalidId() } : targets)
    {
        // One reach is the start of the other: both go on from the same cue.
        const QList<quint32> r = targetMoveReach(cueId, t);
        if (r.size() > cues.size())
            cues = r;
    }
    if (cues.size() < 2)
        return tr("changes only this cue");
    // The last one by its number, not a sub-cue inside it.
    quint32 last = cues.last();
    const CueList *l = listOfCue(last);
    if (l->isSubCues() && cues.contains(l->subOf))
        last = l->subOf;
    l = listOfCue(last);
    const CueList *first = listOfCue(cueId);
    if (last == cueId)
        return cues.size() == 2 ? tr("changes this cue and its sub-cue")
                                : tr("changes this cue and its %1 sub-cues").arg(cues.size() - 1);
    return tr("changes %1 cues, %2 to %3").arg(cues.size()).arg(cueNumber(*first, first->indexOf(cueId)),
                                                               cueNumber(*l, l->indexOf(last)));
}

bool ShowTreeController::recordTargetMoves(quint32 cueId, const QHash<quint32, StageTarget::Blocked> &states,
                                           const QString &label)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const CueList *list = listOfCue(cueId);
    if (mp == nullptr || list == nullptr || list->looks)
        return false;
    const QHash<quint32, quint32> sets = allCueBlockings();
    const quint32 here = sets.value(cueId);

    // Which cues change, and what in each.
    QHash<quint32, StageTarget::Blocked> changes;
    QHash<quint32, QList<quint32>> inCue;       // cue -> the targets that change there
    QList<quint32> order;
    QList<quint32> ids = states.keys();
    std::sort(ids.begin(), ids.end());
    for (quint32 id : std::as_const(ids))
    {
        const StageTarget *t = mp->stageTarget(id);
        if (t == nullptr || sameTargetState(targetState(t, here), states.value(id)))
            continue;
        changes.insert(id, states.value(id));
        for (quint32 c : targetMoveReach(cueId, id))
        {
            if (!inCue.contains(c))
                order << c;
            inCue[c] << id;
        }
    }
    if (changes.isEmpty())
        return false;

    /* Cues that share a set and change alike keep sharing one: the set
       itself when nobody else plays it, else a copy named after the cue. */
    struct Group { quint32 set; QList<quint32> targets; QList<quint32> cues; };
    QList<Group> groups;
    for (quint32 c : std::as_const(order))
    {
        const quint32 set = sets.value(c);
        auto g = std::find_if(groups.begin(), groups.end(), [&](const Group &x) {
            return x.set == set && x.targets == inCue.value(c);
        });
        if (g == groups.end())
            groups << Group{ set, inCue.value(c), { c } };
        else
            g->cues << c;
    }

    struct Kept                                 // a set as it was and as it is
    {
        quint32 id;
        QString nameBefore, nameAfter;          // empty: it isn't there
        QHash<quint32, StageTarget::Blocked> before, after;
    };
    QList<Kept> kept;
    auto overrides = [mp](quint32 set) {
        QHash<quint32, StageTarget::Blocked> out;
        for (const StageTarget *t : mp->stageTargets())
            if (t->isBlockedIn(set))
                out.insert(t->id(), t->blocked(set));
        return out;
    };
    const Cue *own = cue(cueId);
    const QString stem = own->name.trimmed().isEmpty() ? cueNumber(*list, list->indexOf(cueId))
                                                       : own->name.trimmed();
    QHash<quint32, quint32> want = sets;
    for (const Group &g : std::as_const(groups))
    {
        const bool shared = std::any_of(sets.keyBegin(), sets.keyEnd(), [&](quint32 c) {
            return sets.value(c) == g.set && !g.cues.contains(c);
        });
        Kept k;
        k.id = g.set;
        if (g.set == 0 || shared)
        {
            const QHash<quint32, StageTarget::Blocked> from =
                g.set == 0 ? QHash<quint32, StageTarget::Blocked>() : overrides(g.set);
            k.id = mp->addBlockingSet(stem);
            for (auto it = from.constBegin(); it != from.constEnd(); ++it)
                mp->stageTarget(it.key())->setBlocked(k.id, it.value());
        }
        else
        {
            k.nameBefore = mp->blockingName(g.set);
            k.before = overrides(g.set);
        }
        for (quint32 id : g.targets)
            mp->stageTarget(id)->setBlocked(k.id, changes.value(id));
        k.nameAfter = mp->blockingName(k.id);
        k.after = overrides(k.id);
        kept << k;
        for (quint32 c : g.cues)
            want.insert(c, k.id);
    }

    /* Nothing left that this cue moves: it tracks again, as a cue whose last
       layer went does. Its set, saying what the cue before says and played by
       no other cue, then has no use. */
    const quint32 before = blockingBefore(cueId);
    const quint32 mine = want.value(cueId);
    const QList<StageTarget *> all = mp->stageTargets();
    if (std::all_of(all.cbegin(), all.cend(), [&](const StageTarget *t) {
            return sameTargetState(targetState(t, mine), targetState(t, before)); }))
    {
        for (quint32 c : std::as_const(order))
            if (want.value(c) == mine)
                want.insert(c, before);
        const bool played = std::any_of(want.cbegin(), want.cend(), [mine](quint32 s) { return s == mine; });
        for (int i = kept.size() - 1; i >= 0 && mine != before && !played; --i)
            if (kept.at(i).id == mine)
            {
                mp->removeBlockingSet(mine);
                kept[i].nameAfter.clear();
                kept[i].after.clear();
                if (kept.at(i).nameBefore.isEmpty())
                    kept.removeAt(i);       // made and gone in this step
            }
    }

    // What each cue has to say for itself to play that.
    QHash<quint32, quint32> say;
    for (const Production &p : std::as_const(m_productions))
        for (const CueList &l : p.lists)
        {
            if (l.looks)
                continue;
            quint32 running = l.isSubCues() ? want.value(l.subOf) : 0;
            for (const Cue &c : l.cues)
            {
                const quint32 w = want.value(c.id);
                quint32 b = c.blocking;
                if (c.id == cueId)
                    b = w == running ? invalidId() : w;
                else if (b != invalidId() || w != running)
                    b = w;
                if (b != c.blocking)
                    say.insert(c.id, b);
                if (!c.skip)
                    running = w;
            }
        }

    QString text = label;
    if (text.isEmpty())
        text = changes.size() == 1 ? tr("Move %1 in a cue").arg(mp->stageTarget(changes.keys().first())->name())
                                   : tr("Move %1 targets in a cue").arg(changes.size());
    Doc *doc = m_doc;
    const QList<quint32> moved = changes.keys();
    auto put = [doc, kept, moved](bool undone) {
        MonitorProperties *props = doc->monitorProperties();
        if (props == nullptr)
            return;
        for (const Kept &k : kept)
        {
            const QString name = undone ? k.nameBefore : k.nameAfter;
            const QHash<quint32, StageTarget::Blocked> &is = undone ? k.before : k.after;
            if (name.isEmpty())
            {
                props->removeBlockingSet(k.id);
                continue;
            }
            if (!props->hasBlockingSet(k.id))
                props->restoreBlockingSet(k.id, name);
            for (StageTarget *t : props->stageTargets())
                t->setBlocked(k.id, is.value(t->id()));
        }
        reaimAt(doc, QSet<quint32>(moved.cbegin(), moved.cend()));
        doc->setModified();
        props->notifyStageTargetsChanged();
    };

    if (!say.isEmpty())
    {
        edit(text, [&say](QList<Production> &ps) {
            for (Production &p : ps)
                for (CueList &l : p.lists)
                    for (Cue &c : l.cues)
                        if (say.contains(c.id))
                            c.blocking = say.value(c.id);
            return true;
        });
    }
    else if (m_batchDepth == 0)
        pushUndo(text, snapshotXml());      // only the set changed: a step of its own
    if (m_batchDepth > 0)
    {
        m_batchGroups << put;
        m_batchChanged = true;
    }
    else
        attachToLastStep(put, true);        // the set is there before a cue needs it
    reaimAt(m_doc, QSet<quint32>(moved.cbegin(), moved.cend()));
    m_doc->setModified();
    mp->notifyStageTargetsChanged();
    if (say.isEmpty() && m_batchDepth == 0)
        emit changed();
    return true;
}

bool ShowTreeController::sendTargetsHome(quint32 cueId, const QList<quint32> &ids)
{
    QHash<quint32, StageTarget::Blocked> states;
    for (quint32 id : ids)
        states.insert(id, StageTarget::Blocked());
    const StageTarget *t = ids.size() == 1 ? m_doc->monitorProperties()->stageTarget(ids.first()) : nullptr;
    return recordTargetMoves(cueId, states, t != nullptr ? tr("Send %1 home").arg(t->name())
                                                         : tr("Send %1 targets home").arg(ids.size()));
}

bool ShowTreeController::deleteTargetMoves(quint32 cueId, const QList<quint32> &ids)
{
    const quint32 before = blockingBefore(cueId);
    QHash<quint32, StageTarget::Blocked> states;
    for (quint32 id : ids)
        states.insert(id, targetState(m_doc->monitorProperties()->stageTarget(id), before));
    const StageTarget *t = ids.size() == 1 ? m_doc->monitorProperties()->stageTarget(ids.first()) : nullptr;
    return recordTargetMoves(cueId, states, t != nullptr ? tr("Delete %1's move").arg(t->name())
                                                         : tr("Delete %1 target moves").arg(ids.size()));
}
