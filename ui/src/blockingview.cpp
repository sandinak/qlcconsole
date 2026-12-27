/*
  Q Light Controller Plus
  blockingview.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include "blockingview.h"
#include "showtreecontroller.h"
#include "showfeatures.h"
#include "monitorproperties.h"
#include "blocking.h"
#include "stagetarget.h"
#include "doc.h"

BlockingView *BlockingView::of(Doc *doc)
{
    if (doc == nullptr)
        return nullptr;
    if (BlockingView *v = doc->findChild<BlockingView *>(QString(), Qt::FindDirectChildrenOnly))
        return v;
    return new BlockingView(doc);
}

BlockingView::BlockingView(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    MonitorProperties *mp = doc->monitorProperties();
    connect(mp, &MonitorProperties::blockingSetsChanged, this, &BlockingView::refresh);
    connect(mp, &MonitorProperties::liveBlockingChanged, this, &BlockingView::refresh, Qt::QueuedConnection);
    connect(doc, &Doc::modeChanged, this, [this]() {
        if (m_doc->mode() != Doc::Design && editsSet())
            m_pick = followCue();
        refresh();
    });
    if (ShowTreeController *st = doc->showTree())
    {
        /* A set picked by hand is for the job at hand: with another cue
           picked, or in Operate, the plot shows the cue again, so a set left
           on yesterday never takes a drag today. */
        connect(st, &ShowTreeController::editedCueChanged, this, [this, st]() {
            if (st->editedCue() != ShowTree::invalidId() && editsSet())
                m_pick = followCue();
            refresh();
        });
        connect(st, &ShowTreeController::recordingMovesChanged, this, &BlockingView::refresh);
        connect(st, &ShowTreeController::changed, this, &BlockingView::refresh);
    }
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &BlockingView::refresh);
    refresh();
}

BlockingView::~BlockingView()
{
    // The views it set the main thread's blocking for are going.
    BlockingScope::clearThreadDefault();
}

void BlockingView::setPick(quint32 pick)
{
    if (pick != followCue() && pick != 0 && !m_doc->monitorProperties()->hasBlockingSet(pick))
        pick = followCue();
    if (pick == m_pick)
        return;
    m_pick = pick;
    if (pick != followCue() && movesCue() != ShowTree::invalidId())
        m_doc->showTree()->setRecordingMoves(false);    // one or the other
    refresh();
}

quint32 BlockingView::movesCue() const
{
    const ShowTreeController *st = m_doc->showTree();
    return st != nullptr ? st->movesCue() : ShowTree::invalidId();
}

void BlockingView::done()
{
    if (movesCue() != ShowTree::invalidId())
        m_doc->showTree()->setRecordingMoves(false);
    if (editsSet())
        setPick(followCue());
}

void BlockingView::setSelectedTargets(const QList<quint32> &ids)
{
    if (ids == m_selected)
        return;
    m_selected = ids;
    if (movesCue() != ShowTree::invalidId())
        refresh();
}

QString BlockingView::makeBanner() const
{
    const ShowTreeController *st = m_doc->showTree();
    if (const quint32 cue = movesCue(); cue != ShowTree::invalidId())
        return tr("RECORDING MOVES IN %1: %2").arg(st->cueTitle(cue), st->targetMoveReachText(cue, m_selected));
    if (!editsSet())
        return QString();
    int n = 0;
    if (st != nullptr)
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
                for (const ShowTree::Cue &c : l.cues)
                    if (!l.looks && st->cueBlocking(c.id) == m_blocking)
                        ++n;
    return n == 0 ? tr("Moving targets in: %1").arg(m_name)
         : n == 1 ? tr("Moving targets in: %1, for the cue that uses it").arg(m_name)
                  : tr("Moving targets in: %1, for all %2 cues that use it").arg(m_name).arg(n);
}

void BlockingView::refresh()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    if (m_pick != followCue() && m_pick != 0 && !mp->hasBlockingSet(m_pick))
        m_pick = followCue();       // the set was removed
    if (movesCue() != ShowTree::invalidId())
        m_pick = followCue();       // the plot shows the cue it records in
    if (!ShowFeatures::isOn(ShowFeatures::Blocking))
        m_pick = followCue();       // no button to see or change a pick by
    quint32 b = m_pick;
    if (b == followCue())
    {
        b = mp->liveBlocking();
        ShowTreeController *st = m_doc->showTree();
        if (m_doc->mode() == Doc::Design && st != nullptr && st->editedCue() != ShowTree::invalidId())
        {
            const quint32 c = st->cueBlocking(st->editedCue());
            if (c != ShowTree::invalidId())
                b = c;
        }
    }
    if (b != 0 && !mp->hasBlockingSet(b))
        b = 0;
    BlockingScope::setThreadDefault(b);
    const QString name = mp->blockingName(b);
    const bool moved = b != m_blocking;
    const bool renamed = name != m_name;
    m_blocking = b;
    m_name = name;
    const QString banner = makeBanner();
    if (!moved && !renamed && banner == m_banner)
        return;
    m_banner = banner;
    emit changed();
    // Everything that draws or checks targets (the rig view, the look
    // panel's reach) redraws them where they now stand.
    if (moved)
        mp->notifyStageTargetsChanged();
}

QString BlockingView::blockingName() const
{
    return m_name;
}

quint32 BlockingView::savePositionsAs(Doc *doc, const QString &name, quint32 from)
{
    MonitorProperties *mp = doc->monitorProperties();
    const quint32 id = mp->addBlockingSet(name);
    if (from != 0 && mp->hasBlockingSet(from))
        for (StageTarget *t : mp->stageTargets())
            if (t->isBlockedIn(from))
                t->setBlocked(id, t->blocked(from));
    doc->setModified();
    return id;
}

bool BlockingView::usedByShow(Doc *doc)
{
    if (doc == nullptr)
        return false;
    if (const MonitorProperties *mp = doc->monitorProperties(); mp != nullptr && !mp->blockingSets().isEmpty())
        return true;
    if (const ShowTreeController *st = doc->showTree())
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &l : p.lists)
                for (const ShowTree::Cue &c : l.cues)
                    if (!l.looks && c.blocking != ShowTree::invalidId())
                        return true;
    return false;
}

QString BlockingView::saveActionText()
{
    return tr("Save Positions as Blocking\u2026");
}
