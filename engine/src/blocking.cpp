/*
  Q Light Controller Plus
  blocking.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include "blocking.h"
#include "programmercontroller.h"
#include "monitorproperties.h"
#include "followspotmover.h"
#include "stagetarget.h"
#include "inputoutputmap.h"
#include "collection.h"
#include "qlcpalette.h"
#include "scene.h"
#include "doc.h"

#include <QSet>
#include <functional>

namespace
{
thread_local bool t_scopeActive = false;
thread_local bool t_scopeRecorded = false;
thread_local quint32 t_scopeSet = 0;
thread_local bool t_defaultSet = false;
thread_local quint32 t_default = 0;
thread_local const QHash<quint32, QVector3D> *t_starts = nullptr;

bool samePlace(const QVector3D &a, const QVector3D &b)
{
    return (a - b).lengthSquared() < 0.005f * 0.005f;
}
}

void BlockingScope::setThreadDefault(quint32 set)
{
    t_defaultSet = true;
    t_default = set;
}

void BlockingScope::clearThreadDefault()
{
    t_defaultSet = false;
    t_default = 0;
}

BlockingScope::BlockingScope(quint32 set, Reads reads)
    : m_prevActive(t_scopeActive)
    , m_prevRecorded(t_scopeRecorded)
    , m_prev(t_scopeSet)
    , m_prevStarts(t_starts)
{
    t_scopeActive = true;
    t_scopeRecorded = reads == Recorded;
    t_scopeSet = set;
    t_starts = nullptr;
}

BlockingScope::BlockingScope(Doc *doc, const Collection *cue)
    : BlockingScope(cue != nullptr && cue->blocking() != UINT_MAX ? cue->blocking()
                                                                  : doc->monitorProperties()->liveBlocking(),
                    AsItPlays)
{
    // As Blocking::startCue() will.
    if (cue == nullptr)
        return;
    const MonitorProperties *mp = doc->monitorProperties();
    const quint32 set = t_scopeSet;
    const QHash<quint32, Blocking::Follow> follows = Blocking::followsIn(doc, cue);
    QSet<quint32> ids(follows.keyBegin(), follows.keyEnd());
    for (quint32 id : mp->spottedTargets())
        ids.insert(id);
    for (quint32 id : std::as_const(ids))
    {
        const StageTarget *t = mp->stageTarget(id);
        if (t == nullptr)
            continue;
        QVector3D at = t->recordedIn(set);
        const Blocking::Start start = Blocking::startOf(t, set, cue->blockingBefore(), follows.value(id));
        if (start == Blocking::Start::Shown || (start == Blocking::Start::LastFollowed && t->heldIn(set, &at)))
            m_starts.insert(id, at);
    }
    t_starts = &m_starts;
}

BlockingScope::~BlockingScope()
{
    t_scopeActive = m_prevActive;
    t_scopeRecorded = m_prevRecorded;
    t_scopeSet = m_prev;
    t_starts = m_prevStarts;
}

bool BlockingScope::startsAt(quint32 id, QVector3D &at)
{
    if (t_starts == nullptr)
        return false;
    const auto it = t_starts->constFind(id);
    if (it == t_starts->constEnd())
        return false;
    at = it.value();
    return true;
}

bool BlockingScope::active()
{
    return t_scopeActive || t_defaultSet;
}

bool BlockingScope::scoped()
{
    return t_scopeActive && t_scopeRecorded;
}

quint32 BlockingScope::current()
{
    return t_scopeActive ? t_scopeSet : t_default;
}

bool Blocking::targetDiffers(Doc *doc, quint32 targetId, quint32 a, quint32 b)
{
    if (a == b || doc == nullptr)
        return false;
    const StageTarget *t = doc->monitorProperties()->stageTarget(targetId);
    return t != nullptr && (t->isBlockedIn(a) || t->isBlockedIn(b));
}

namespace
{
/* Every running scene with an Aim look at a target @p which says yes to. */
int reaimWhere(Doc *doc, uint fadeMs, const std::function<bool(quint32)> &which)
{
    int n = 0;
    for (Function *fn : doc->functions())
    {
        Scene *s = qobject_cast<Scene *>(fn);
        if (s == nullptr || !s->isRunning())
            continue;
        for (quint32 pid : s->runtimePalettes())
        {
            const QLCPalette *pal = doc->palette(pid);
            if (pal != nullptr && pal->type() == QLCPalette::Aim && which(pal->stageTargetId()))
            {
                s->requestReaim(fadeMs);
                ++n;
                break;
            }
        }
    }
    return n;
}
}

int Blocking::reaimRunning(Doc *doc, quint32 from, quint32 to, uint fadeMs)
{
    if (doc == nullptr || from == to)
        return 0;
    return reaimWhere(doc, fadeMs, [&](quint32 id) { return targetDiffers(doc, id, from, to); });
}

int Blocking::reaimRunningAt(Doc *doc, const QList<quint32> &targets, uint fadeMs)
{
    if (doc == nullptr || targets.isEmpty())
        return 0;
    return reaimWhere(doc, fadeMs, [&](quint32 id) { return targets.contains(id); });
}

Blocking::Follow Blocking::followOf(const Doc *doc, const Scene *scene)
{
    Follow f;
    if (scene == nullptr)
        return f;
    const QLCPalette *look = nullptr;
    for (quint32 pid : scene->palettes())
    {
        const QLCPalette *p = doc->palette(pid);
        if (p == nullptr)
            continue;
        if (look == nullptr && p->isFollowSpotEffect())
            look = p;
        else if (p->type() == QLCPalette::Aim)
            f.target = p->stageTargetId();
    }
    if (look == nullptr)
        return Follow();
    f.snaps = look->effectParamValues().value(QStringLiteral("followMode"), 0.0) >= 0.5;
    return f;
}

QHash<quint32, Blocking::Follow> Blocking::followsIn(const Doc *doc, const Collection *cue)
{
    QHash<quint32, Follow> out;
    for (quint32 fid : cue->functions())
    {
        const Follow f = followOf(doc, qobject_cast<const Scene *>(doc->function(fid)));
        if (f.on() && !out.contains(f.target))
            out.insert(f.target, f);
    }
    return out;
}

Blocking::Start Blocking::startOf(const StageTarget *target, quint32 set, quint32 before, const Follow &follow)
{
    if (before != UINT_MAX && !samePlace(target->recordedIn(before), target->recordedIn(set)))
        return Start::Shown;
    if (!follow.on() || (target->isFollowed() && target->isFlownIn(set)))
        return Start::Stays;
    return follow.snaps ? Start::Shown : Start::LastFollowed;
}

void Blocking::startCue(Doc *doc, const Collection *cue, uint fadeMs)
{
    MonitorProperties *mp = doc->monitorProperties();
    const quint32 was = mp->liveBlocking();
    const QHash<quint32, Follow> follows = followsIn(doc, cue);

    // The follow spots that stay up from the cue before, and where they are.
    struct Up { Scene *scene; const StageTarget *target; QVector3D at; };
    QList<Up> up;
    if (!follows.isEmpty())
        for (quint32 fid : cue->functions())
        {
            Scene *scene = qobject_cast<Scene *>(doc->function(fid));
            Follow f = followOf(doc, scene);
            if (f.on())
                doc->programmer()->followSpotMover()->cueStarts(f.target, scene);
            if (scene == nullptr || !scene->isRunning())
                f = Follow();
            if (const StageTarget *t = f.on() ? mp->stageTarget(f.target) : nullptr)
                up << Up{ scene, t, t->positionIn(was) };
        }

    if (cue->blocking() != UINT_MAX)
        mp->setLiveBlocking(cue->blocking(), fadeMs);
    const quint32 live = mp->liveBlocking();

    QSet<quint32> ids(follows.keyBegin(), follows.keyEnd());
    for (quint32 id : mp->spottedTargets())
        ids.insert(id);
    QList<quint32> moved;
    for (quint32 id : std::as_const(ids))
    {
        StageTarget *t = mp->stageTarget(id);
        if (t == nullptr)
        {
            mp->dropSpotted(id);
            continue;
        }
        const QVector3D at = t->positionIn(live);
        switch (startOf(t, live, cue->blockingBefore(), follows.value(id)))
        {
            case Start::Shown: t->forget(); break;
            case Start::LastFollowed: t->takeBack(live); break;
            case Start::Stays: t->landIfMovedIn(live); break;
        }
        if (!samePlace(at, t->positionIn(live)))
            moved << id;
    }

    /* The lights on them: the ones already on go over the cue's fade, from
       where they are; a dark one is there when it comes up. Asked for here,
       before this frame lights anything. */
    for (const Up &u : std::as_const(up))
        if (!samePlace(u.at, u.target->positionIn(live)))
            u.scene->requestReaimFromDark(fadeMs, doc->inputOutputMap()->universes());
    if (!moved.isEmpty())
        mp->sayTargetsStarted(moved, fadeMs);
}
