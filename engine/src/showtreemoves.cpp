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

#include <memory>
#include <algorithm>
#include <functional>

#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "qlcpalette.h"
#include "paletteops.h"
#include "stagepoints.h"
#include "blocking.h"
#include "scene.h"
#include "doc.h"

#include <QTimer>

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

    using TargetStates = QHash<quint32, StageTarget::Blocked>;

    /** Every override of blocking @a set, by target. */
    TargetStates overrides(const MonitorProperties *mp, quint32 set)
    {
        TargetStates out;
        for (const StageTarget *t : mp->stageTargets())
            if (t->isBlockedIn(set))
                out.insert(t->id(), t->blocked(set));
        return out;
    }

    struct SetChange                        // a set as it was and as it is
    {
        quint32 id;
        QString nameBefore, nameAfter;      // empty: it isn't there
        TargetStates before, after;
    };

    /** The part of a Show Tree step that changes blocking sets: undoes them
     *  (true) or puts them as the step left them. @a moved: whose lights re-aim. */
    std::function<void(bool)> setsStep(Doc *doc, const QList<SetChange> &sets, const QSet<quint32> &moved)
    {
        return [doc, sets, moved](bool undone) {
            MonitorProperties *props = doc->monitorProperties();
            if (props == nullptr)
                return;
            for (const SetChange &k : sets)
            {
                const QString name = undone ? k.nameBefore : k.nameAfter;
                const TargetStates &is = undone ? k.before : k.after;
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
            reaimAt(doc, moved);
            doc->setModified();
            props->notifyStageTargetsChanged();
        };
    }

    /** The cues of every list in the order they play: what tracks into what. */
    QList<quint32> playingOrder(const QList<Production> &ps)
    {
        QList<quint32> out;
        for (const Production &p : ps)
            for (const CueList &l : p.lists)
                if (!l.looks)
                {
                    out << l.id << l.subOf;
                    for (const Cue &c : l.cues)
                        out << c.id;
                }
        return out;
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

quint32 ShowTreeController::blockingBefore(const CueList &list, int index, const QVector<quint32> &blockings) const
{
    for (int i = index - 1; i >= 0; --i)
        if (!list.cues.at(i).skip)
            return blockings.value(i, 0);
    if (!list.isSubCues())
        return 0;
    const quint32 b = cueBlocking(list.subOf);
    return b == invalidId() ? 0 : b;
}

quint32 ShowTreeController::cueThatMoved(quint32 cueId, const StageTarget *t, const StageTarget::Blocked &state,
                                         int *n) const
{
    quint32 at = cueId;
    int back = 0;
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
        ++back;
        if (!sameTargetState(targetState(t, blockingBefore(at)), state))
            break;
    }
    if (n != nullptr)
        *n = back;
    return at == cueId ? invalidId() : at;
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
            if (!was.isEmpty())
                m.startCue = cueThatMoved(cueId, t, was, nullptr);
            own << m;
            continue;
        }
        if (m.home)
            continue;
        m.own = false;
        m.fromCue = cueThatMoved(cueId, t, now, &m.cues);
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

StageTarget::Blocked ShowTreeController::targetMoveAt(quint32 cueId, quint32 targetId, qreal fraction) const
{
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    const CueList *list = listOfCue(cueId);
    if (t == nullptr || list == nullptr || list->looks)
        return StageTarget::Blocked();
    const StageTarget::Blocked to = targetState(t, cueBlocking(cueId));
    const StageTarget::Blocked from = targetState(t, blockingBefore(cueId));
    if (fraction <= 0)
        return from;
    if (fraction >= 1)
        return to;
    StageTarget::Blocked b = to;            // the hold is the cue's
    const float f = float(fraction);
    b.offset = from.offset + (to.offset - from.offset) * f;
    b.hasOffset = b.offset.length() >= kSame;
    if (from.hasLine || to.hasLine)
    {
        const QVector<QVector3D> a = from.hasLine ? from.linePoints : t->linePoints();
        QVector<QVector3D> z = to.hasLine ? to.linePoints : t->linePoints();
        // Not point for point the same line: the cue's.
        for (int i = 0; a.size() == z.size() && i < z.size(); ++i)
            z[i] = a.at(i) + (z.at(i) - a.at(i)) * f;
        b.hasLine = true;
        b.linePoints = z;
    }
    if (from.hasFootprint || to.hasFootprint)
    {
        const QSizeF a = from.hasFootprint ? from.footprint : t->footprint();
        const QSizeF z = to.hasFootprint ? to.footprint : t->footprint();
        b.hasFootprint = true;
        b.footprint = a + (z - a) * fraction;
    }
    return b;
}

bool ShowTreeController::mayPreviewMove(quint32 cueId, const StageTarget *t) const
{
    return t != nullptr && m_doc->mode() == Doc::Design && cueId == m_previewCue
           && (m_previewState == PreviewState::Playing || m_previewState == PreviewState::Dark)
           && !sameTargetState(targetState(t, cueBlocking(cueId)), targetState(t, blockingBefore(cueId)));
}

bool ShowTreeController::setPreviewTargetMove(quint32 cueId, quint32 targetId, qreal fraction)
{
    StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    if (!mayPreviewMove(cueId, t))
        return false;
    fraction = qBound(qreal(0), fraction, qreal(1));
    if (qAbs(fraction - previewTargetMove(cueId, targetId)) < 1e-6
        && !m_partMoves.value(targetId).dragged)
        return true;
    if (fraction >= 1)
    {
        m_partMoves.remove(targetId);
        t->clearPreview();
    }
    else
    {
        m_partCue = cueId;
        PartMove part;
        part.fraction = fraction;
        m_partMoves.insert(targetId, part);
        t->setPreview(cueBlocking(cueId), targetMoveAt(cueId, targetId, fraction));
    }
    partMoved({ targetId });
    return true;
}

bool ShowTreeController::setPreviewTargetState(quint32 cueId, quint32 targetId, const StageTarget::Blocked &state)
{
    StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    if (!mayPreviewMove(cueId, t))
        return false;
    m_partCue = cueId;
    PartMove part;
    part.dragged = true;
    part.state = state;
    m_partMoves.insert(targetId, part);
    t->setPreview(cueBlocking(cueId), state);
    partMoved({ targetId });
    return true;
}

qreal ShowTreeController::previewTargetMove(quint32 cueId, quint32 targetId) const
{
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    // Moved by hand since (the stick, a drag): it no longer shows part way.
    return cueId == m_partCue && t != nullptr && t->isPreviewing() ? m_partMoves.value(targetId).fraction : 1;
}

void ShowTreeController::clearPreviewTargetMoves()
{
    m_partCue = invalidId();
    if (m_partMoves.isEmpty())
        return;
    const QList<quint32> ids = m_partMoves.keys();
    m_partMoves.clear();
    for (quint32 id : ids)
        if (StageTarget *t = m_doc->monitorProperties()->stageTarget(id))
            t->clearPreview();
    partMoved(QSet<quint32>(ids.cbegin(), ids.cend()));
}

void ShowTreeController::syncPartMoves()
{
    if (m_partMoves.isEmpty())
        return;
    if (m_doc->mode() != Doc::Design || m_partCue != m_previewCue
        || (m_previewState != PreviewState::Playing && m_previewState != PreviewState::Dark))
    {
        clearPreviewTargetMoves();
        return;
    }
    // An edit may have given the cue another set, or left it no such move.
    const quint32 set = cueBlocking(m_partCue);
    for (quint32 id : m_partMoves.keys())
    {
        StageTarget *t = m_doc->monitorProperties()->stageTarget(id);
        if (t != nullptr && t->isPreviewing()
            && !sameTargetState(targetState(t, set), targetState(t, blockingBefore(m_partCue))))
        {
            const PartMove part = m_partMoves.value(id);
            t->setPreview(set, part.dragged ? part.state : targetMoveAt(m_partCue, id, part.fraction));
            continue;
        }
        m_partMoves.remove(id);
        if (t != nullptr)
            t->clearPreview();
        partMoved({ id });
    }
}

void ShowTreeController::partMoved(const QSet<quint32> &ids)
{
    reaimAt(m_doc, ids);
    if (m_partTimer == nullptr)
    {
        m_partTimer = new QTimer(this);
        m_partTimer->setSingleShot(true);
        m_partTimer->setInterval(40);
        connect(m_partTimer, &QTimer::timeout, this, [this]() {
            if (MonitorProperties *mp = m_doc->monitorProperties())
                mp->notifyStageTargetsChanged();
        });
    }
    if (!m_partTimer->isActive())
        m_partTimer->start();
    emit previewTargetMovesChanged();
}

QSet<quint32> ShowTreeController::targetsAimedAt(quint32 cueId, quint32 layerId) const
{
    QSet<quint32> out;
    std::function<void(quint32, int)> aims = [&](quint32 fid, int depth) {
        const Function *f = m_doc->function(fid);
        if (f == nullptr || depth > 8)
            return;
        if (const Scene *s = qobject_cast<const Scene *>(f))
            for (quint32 pid : s->runtimePalettes() + s->palettes())
            {
                const QLCPalette *p = m_doc->palette(pid);
                if (p == nullptr)
                    continue;
                if (p->type() == QLCPalette::Aim)
                    out << p->stageTargetId();
                // An effect that starts from a target goes where it does.
                const QMap<QString, quint32> bound = p->effectTargetBindings();
                for (quint32 id : bound)
                    out << id;
            }
        for (quint32 part : f->components())
            aims(part, depth + 1);
    };
    bool found = false;
    for (quint32 fid : layerFunctions(cueId, layerId, &found))
        aims(fid, 0);
    return out;
}

QSet<quint32> ShowTreeController::targetsFollowedBy(quint32 cueId, quint32 layerId) const
{
    QSet<quint32> out;
    std::function<void(quint32, int)> follows = [&](quint32 fid, int depth) {
        const Function *f = m_doc->function(fid);
        if (f == nullptr || depth > 8)
            return;
        if (const Scene *s = qobject_cast<const Scene *>(f))
        {
            bool spot = false;
            QSet<quint32> aims;
            for (quint32 pid : s->runtimePalettes() + s->palettes())
                if (const QLCPalette *p = m_doc->palette(pid))
                {
                    spot |= p->isFollowSpotEffect();
                    if (p->type() == QLCPalette::Aim)
                        aims << p->stageTargetId();
                }
            if (spot)
                out += aims;
        }
        for (quint32 part : f->components())
            follows(part, depth + 1);
    };
    bool found = false;
    for (quint32 fid : layerFunctions(cueId, layerId, &found))
        follows(fid, 0);
    return out;
}

QStringList ShowTreeController::targetFollowers(quint32 cueId, quint32 targetId) const
{
    QStringList out;
    ResolvedCue rc;
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr || !resolvedCue(cueId, &rc))
        return out;
    QSet<quint32> moving { targetId };
    const quint32 set = cueBlocking(cueId);
    for (const StageTarget *t : mp->stageTargets())
        if (const StageTarget *who = mp->targetHolder(t, set); who != nullptr && who->id() == targetId)
            moving << t->id();
    QSet<quint32> seen;
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
    {
        if (rl.depth != 0 || seen.contains(rl.layerId))
            continue;
        seen << rl.layerId;
        if (targetsAimedAt(cueId, rl.layerId).intersects(moving))
            out << (rl.name.isEmpty() ? targetLabel(rl.target) : rl.name);
    }
    return out;
}

QList<quint32> ShowTreeController::layersAimedAt(quint32 cueId, quint32 targetId) const
{
    QList<quint32> out;
    ResolvedCue rc;
    if (!resolvedCue(cueId, &rc))
        return out;
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
        if (rl.depth == 0 && !out.contains(rl.layerId) && targetsAimedAt(cueId, rl.layerId).contains(targetId))
            out << rl.layerId;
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
    if (mp == nullptr || list == nullptr || list->looks || !mayEdit())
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
    for (auto it = states.keyBegin(); it != states.keyEnd(); ++it)
        if (m_partMoves.remove(*it) > 0)
        {
            mp->stageTarget(*it)->clearPreview();   // recorded: that is what shows
            partMoved({ *it });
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

    QList<SetChange> kept;
    const Cue *own = cue(cueId);
    const QString stem = own->name.trimmed().isEmpty() ? cueNumber(*list, list->indexOf(cueId))
                                                       : own->name.trimmed();
    QHash<quint32, quint32> want = sets;
    for (const Group &g : std::as_const(groups))
    {
        const bool shared = std::any_of(sets.keyBegin(), sets.keyEnd(), [&](quint32 c) {
            return sets.value(c) == g.set && !g.cues.contains(c);
        });
        SetChange k;
        k.id = g.set;
        if (g.set == 0 || shared)
        {
            const TargetStates from =
                g.set == 0 ? TargetStates() : overrides(mp, g.set);
            k.id = mp->addBlockingSet(stem);
            for (auto it = from.constBegin(); it != from.constEnd(); ++it)
                mp->stageTarget(it.key())->setBlocked(k.id, it.value());
        }
        else
        {
            k.nameBefore = mp->blockingName(g.set);
            k.before = overrides(mp, g.set);
        }
        for (quint32 id : g.targets)
            mp->stageTarget(id)->setBlocked(k.id, changes.value(id));
        k.nameAfter = mp->blockingName(k.id);
        k.after = overrides(mp, k.id);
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
        text = changes.size() == 1 ? targetMoveText(changes.constBegin().key(), changes.constBegin().value())
                                   : tr("Move %1 targets in a cue").arg(changes.size());
    const QList<quint32> moved = changes.keys();
    const std::function<void(bool)> put = setsStep(m_doc, kept, QSet<quint32>(moved.cbegin(), moved.cend()));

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

StageTarget::Blocked ShowTreeController::targetStateAt(quint32 cueId, quint32 targetId, const QVector3D &at) const
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp->stageTarget(targetId);
    if (t == nullptr)
        return StageTarget::Blocked();
    const quint32 here = cueBlocking(cueId);
    StageTarget::Blocked b = targetState(t, here);
    // Where it is recorded, whatever a preview is trying.
    BlockingScope recorded(here);
    const QVector3D is = mp->targetPosition(t, here);
    QVector3D to = at;
    if (t->isLine())
        to.setZ(is.z());
    else
        to.setZ(mp->platformHeightAt(at.x(), at.y())
                + qMax(0.0f, is.z() - mp->platformHeightAt(is.x(), is.y())));
    // In a hand it stands nowhere of its own: from its home, then.
    const bool carried = b.hold == StageTarget::Hold::HeldBy || mp->targetHolder(t, here) != nullptr;
    if (carried)
    {
        to.setZ(mp->platformHeightAt(at.x(), at.y()));
        b.offset = to - t->position();
    }
    else
        b.offset = (b.hasOffset ? b.offset : QVector3D()) + (to - is);
    b.hasOffset = b.offset.length() >= kSame;
    if (!b.hasOffset)
        b.offset = QVector3D();
    b.holder = UINT_MAX;
    b.hold = StageTarget::isHandPropKind(t->kind()) ? StageTarget::Hold::OwnPlace : StageTarget::Hold::Unset;
    if (b.hold == StageTarget::Hold::OwnPlace && t->holdIn(0) == StageTarget::Hold::OwnPlace)
        b.hold = StageTarget::Hold::Unset;      // as at home
    return b;
}

bool ShowTreeController::moveTargetTo(quint32 cueId, quint32 targetId, const QVector3D &at)
{
    return m_doc->monitorProperties()->stageTarget(targetId) != nullptr
           && recordTargetMoves(cueId, { { targetId, targetStateAt(cueId, targetId, at) } });
}

bool ShowTreeController::moveTargetHome(quint32 targetId, const QVector3D &at)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *t = mp->stageTarget(targetId);
    if (t == nullptr)
        return false;
    // It keeps its height over whatever it then stands on.
    auto step = [mp, &t, at]() {
        BlockingScope home(MonitorProperties::defaultBlocking());
        const QVector3D is = mp->targetPosition(t);
        const float over = qMax(0.0f, is.z() - mp->platformHeightAt(is.x(), is.y()));
        return QVector3D(at.x(), at.y(), mp->platformHeightAt(at.x(), at.y()) + over) - is;
    };
    // (Asked once there is something to change, and nothing is held while it asks.)
    if (step().length() < kSame || !mayEdit() || (t = mp->stageTarget(targetId)) == nullptr)
        return false;
    auto home = std::make_unique<BlockingScope>(MonitorProperties::defaultBlocking());
    const QVector3D by = step();

    typedef QPair<QVector3D, QHash<quint32, StageTarget::Blocked>> Place;
    // It, and the targets a cue sends to it.
    const StagePoints::Moves here = StagePoints::movesTo(mp, targetId);
    QSet<quint32> ids { targetId };
    for (const QPair<quint32, quint32> &m : here)
        ids << m.first;
    auto places = [mp, ids]() {
        QHash<quint32, Place> out;
        for (quint32 id : ids)
            if (const StageTarget *s = mp->stageTarget(id))
                out.insert(id, qMakePair(s->position(), s->allBlocked()));
        return out;
    };
    const QByteArray before = snapshotXml();
    const QHash<quint32, Place> was = places();
    t->moveHome(t->position() + by);
    StagePoints::carry(mp, here, by);
    const QHash<quint32, Place> now = places();
    home.reset();
    pushUndo(targetMoveText(targetId, StageTarget::Blocked()), before);
    attachToLastStep([doc = m_doc, was, now, ids](bool undone) {
        MonitorProperties *props = doc->monitorProperties();
        const QHash<quint32, Place> &put = undone ? was : now;
        for (auto it = put.cbegin(); it != put.cend(); ++it)
            if (StageTarget *s = props->stageTarget(it.key()))
            {
                s->setPosition(it.value().first);
                s->setAllBlocked(it.value().second);
            }
        reaimAt(doc, ids);
        doc->setModified();
        props->notifyStageTargetsChanged();
    }, true);
    reaimAt(m_doc, ids);
    m_doc->setModified();
    mp->notifyStageTargetsChanged();
    emit changed();
    return true;
}

bool ShowTreeController::sendTargetOffStage(quint32 cueId, quint32 targetId)
{
    StageTarget::Blocked b = targetState(m_doc->monitorProperties()->stageTarget(targetId), cueBlocking(cueId));
    b.hold = StageTarget::Hold::OffStage;
    b.holder = UINT_MAX;
    return recordTargetMoves(cueId, { { targetId, b } });
}

QString ShowTreeController::targetPlaceText(quint32 targetId, const StageTarget::Blocked &state) const
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp->stageTarget(targetId);
    if (t == nullptr)
        return QString();
    if (state.hold == StageTarget::Hold::OffStage)
        return tr("off stage");
    if (state.isEmpty())
        return tr("home");
    if (state.hold == StageTarget::Hold::HeldBy)
        if (const StageTarget *who = mp->stageTarget(state.holder))
            return tr("%1's hand").arg(who->name());
    BlockingScope home(0);
    const QVector3D from = mp->targetHolder(t, 0) != nullptr ? t->position() : mp->targetPosition(t, 0);
    return StagePoints::placeText(mp, from + (state.hasOffset ? state.offset : QVector3D()), targetId);
}

QString ShowTreeController::targetMoveText(quint32 targetId, const StageTarget::Blocked &state) const
{
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    return t == nullptr ? QString() : tr("Target %1 to %2").arg(t->name(), targetPlaceText(targetId, state));
}

QStringList ShowTreeController::cuesMoving(const QList<QPair<quint32, quint32>> &moves) const
{
    QStringList out;
    if (moves.isEmpty())
        return out;
    const QHash<quint32, quint32> sets = allCueBlockings();
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
            for (int i = 0; i < l.cues.size(); ++i)
            {
                const quint32 cueId = l.cues.at(i).id;
                const quint32 set = sets.value(cueId);
                if (std::none_of(moves.cbegin(), moves.cend(), [set](const QPair<quint32, quint32> &m) {
                        return m.second == set; }))
                    continue;
                for (const TargetMove &m : cueTargetMoves(cueId))
                    if (m.own && moves.contains(qMakePair(m.target, set)))
                        out << tr("%1 in %2").arg(m_doc->monitorProperties()->stageTarget(m.target)->name(),
                                                  cueNumber(l, i));
            }
    return out;
}

bool ShowTreeController::sendTargetsHome(quint32 cueId, const QList<quint32> &ids)
{
    QHash<quint32, StageTarget::Blocked> states;
    for (quint32 id : ids)
        states.insert(id, StageTarget::Blocked());
    return recordTargetMoves(cueId, states, ids.size() == 1 ? targetMoveText(ids.first(), StageTarget::Blocked())
                                                            : tr("%1 targets to home").arg(ids.size()));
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

/* A set holds the place of every target, so a cue taken somewhere else (moved,
   copied, or with a cue before it gone) would bring the places it only
   tracked. Each cue keeps the moves that are its own; the rest is what the cue
   before it says, wherever that is now. */
std::function<void(bool)> ShowTreeController::keepTargetMoves(QList<Production> &work, const QHash<quint32, quint32> &from)
{
    MonitorProperties *mp = m_doc->monitorProperties();
    auto namesSet = [](const Cue &c) { return c.blocking != invalidId() && c.blocking != 0; };
    bool any = false;
    for (const Production &p : std::as_const(m_productions))
        for (const CueList &l : p.lists)
            any = any || (!l.looks && std::any_of(l.cues.cbegin(), l.cues.cend(), namesSet));
    if (mp == nullptr || !any || (from.isEmpty() && playingOrder(m_productions) == playingOrder(work)))
        return {};

    const QList<StageTarget *> targets = mp->stageTargets();
    auto same = [](const TargetStates &a, const TargetStates &b) {
        return a.size() == b.size() && std::all_of(a.keyBegin(), a.keyEnd(), [&](quint32 t) {
                   return b.contains(t) && sameTargetState(a.value(t), b.value(t)); });
    };
    QHash<quint32, TargetStates> known;
    auto places = [&](quint32 set) {            // who isn't at home in it
        auto it = known.find(set);
        if (it == known.end())
        {
            it = known.insert(set, TargetStates());
            for (const StageTarget *t : targets)
                if (const StageTarget::Blocked b = targetState(t, set); !b.isEmpty())
                    it->insert(t->id(), b);
        }
        return *it;
    };

    // The moves of each cue that has a set of its own, as they were.
    QHash<quint32, TargetStates> moves;
    for (const Production &p : std::as_const(m_productions))
        for (const CueList &l : p.lists)
        {
            if (l.looks)
                continue;
            const QVector<quint32> sets = listBlockings(l);
            quint32 running = l.isSubCues() ? cueBlocking(l.subOf) : 0;
            for (int i = 0; i < l.cues.count(); ++i)
            {
                const Cue &c = l.cues.at(i);
                if (namesSet(c))
                {
                    TargetStates own;
                    const TargetStates said = m_saidMoves.value(c.id);
                    for (const StageTarget *t : targets)
                    {
                        const StageTarget::Blocked here = targetState(t, sets.at(i));
                        if (!sameTargetState(here, targetState(t, running))
                            || (said.contains(t->id()) && sameTargetState(here, said.value(t->id()))))
                            own.insert(t->id(), here);
                    }
                    moves.insert(c.id, own);
                }
                if (!c.skip)
                    running = sets.at(i);
            }
        }

    // Where everyone stands in each cue now, and the cues whose set says otherwise.
    QHash<quint32, TargetStates> want;
    QList<quint32> order;
    std::function<void(const Production &, const CueList &, TargetStates)> walk =
        [&](const Production &p, const CueList &l, TargetStates running) {
        for (const Cue &c : l.cues)
        {
            TargetStates here = running;
            if (c.blocking == 0)
                here.clear();                   // Default, on purpose: everyone goes home
            else if (namesSet(c))
            {
                const TargetStates own = moves.value(from.value(c.id, c.id));
                TargetStates again;
                for (auto it = own.constBegin(); it != own.constEnd(); ++it)
                {
                    if (sameTargetState(running.value(it.key()), it.value()))
                        again.insert(it.key(), it.value());
                    if (it.value().isEmpty())
                        here.remove(it.key());
                    else
                        here.insert(it.key(), it.value());
                }
                // No move of its own: the set named again, or new here. All it says.
                if (own.isEmpty())
                    here = places(c.blocking);
                if (again.isEmpty())
                    m_saidMoves.remove(c.id);
                else
                    m_saidMoves.insert(c.id, again);
                if (!same(here, places(c.blocking)))
                {
                    want.insert(c.id, here);
                    order << c.id;
                }
            }
            for (const CueList &subs : p.lists)
                if (subs.isSubCues() && subs.subOf == c.id)
                    walk(p, subs, here);
            if (!c.skip)
                running = here;
        }
    };
    for (const Production &p : std::as_const(work))
        for (const CueList &l : p.lists)
            if (!l.looks && !l.isSubCues())
                walk(p, l, TargetStates());
    if (want.isEmpty())
        return {};

    // The set itself where every cue that plays it wants the same; else a
    // copy named after the cue. Never the one on stage: that waits for GO.
    QHash<quint32, QList<quint32>> players;
    for (const Production &p : std::as_const(work))
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (namesSet(c))
                    players[c.blocking] << c.id;
    QList<SetChange> kept;
    QHash<quint32, quint32> say;
    QSet<quint32> moved;
    for (quint32 id : std::as_const(order))
    {
        if (say.contains(id))
            continue;
        QString name;
        quint32 set = 0;
        for (const Production &p : std::as_const(work))
            for (const CueList &l : p.lists)
                if (const Cue *c = l.cue(id))
                {
                    set = c->blocking;
                    name = c->name.trimmed().isEmpty() ? cueNumber(l, l.indexOf(id)) : c->name.trimmed();
                }
        const TargetStates here = want.value(id);
        QList<quint32> alike;
        for (quint32 other : players.value(set))
            if (want.contains(other) && same(want.value(other), here))
                alike << other;
        SetChange k;
        k.id = set;
        if (alike.size() == players.value(set).size() && (m_doc->mode() == Doc::Design || mp->liveBlocking() != set))
        {
            k.nameBefore = mp->blockingName(set);
            k.before = overrides(mp, set);
        }
        else
            k.id = mp->addBlockingSet(name);
        k.nameAfter = mp->blockingName(k.id);
        k.after = here;
        for (const StageTarget *t : targets)
            if (!sameTargetState(here.value(t->id()), targetState(t, set)))
                moved << t->id();
        kept << k;
        for (quint32 other : std::as_const(alike))
            say.insert(other, k.id);
    }
    for (Production &p : work)
        for (CueList &l : p.lists)
            for (Cue &c : l.cues)
                if (say.contains(c.id))
                    c.blocking = say.value(c.id);
    return setsStep(m_doc, kept, moved);
}
