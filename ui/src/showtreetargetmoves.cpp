/*
  Q Light Controller Plus
  showtreetargetmoves.cpp

  A cue's target moves in the Show Tree (docs/design/BLOCKING.md, "Moves in
  a cue"): a row under the cue for each target it moves, and a grey one for
  each move that tracks in, as its layers are; and what those rows can do.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QTreeWidget>

#include "monitorproperties.h"
#include "contextmenus.h"
#include "showtreeview.h"
#include "stagetarget.h"
#include "itemicons.h"
#include "doc.h"

using namespace ShowTree;

void ShowTreeView::addMoveRows(QTreeWidgetItem *cueItem, quint32 cueId, const QBrush &grey)
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr)
        return;
    for (const ShowTreeController::TargetMove &m : m_st->cueTargetMoves(cueId))
    {
        const StageTarget *t = mp->stageTarget(m.target);
        if (t == nullptr)
            continue;
        QTreeWidgetItem *it = new QTreeWidgetItem(cueItem);
        const StageTarget *holder = m.held ? mp->targetHolder(t, m.blocking) : nullptr;
        QString what;
        if (m.offStage)
            what = m.own ? tr("%1, goes off stage") : tr("%1, off stage");
        else if (m.home)
            what = tr("%1, goes home");
        else if (holder != nullptr)
            what = tr("%1, held by %2").arg(QStringLiteral("%1"), holder->name());
        else
            what = (m.own ? tr("%1, moves to %2") : tr("%1, at %2"))
                       .arg(QStringLiteral("%1"), mp->stagePositionText(mp->targetPosition(t, m.blocking)));
        what = what.arg(t->name());
        it->setIcon(NameCol, ItemIcons::targetIcon(t));
        it->setText(NameCol, m.own ? what : QStringLiteral("⤳ %1").arg(what));
        QString tip;
        if (m.own)
        {
            it->setText(SetsCol, QStringLiteral("\u25cf"));
            it->setTextAlignment(SetsCol, Qt::AlignCenter);
            tip = tr("A target this cue moves: %1. The cues after it follow, until one moves it again.").arg(what);
        }
        else
        {
            const CueList *from = m_st->listOfCue(m.fromCue);
            const QString num = from == nullptr ? QString() : m_st->cueNumber(*from, from->indexOf(m.fromCue));
            it->setText(InfoCol, from != nullptr && from->isSubCues() ? tr("↳ %1").arg(num) : num);
            it->setText(TracksCol, tr("⤳ %1").arg(m.cues));
            it->setTextAlignment(TracksCol, Qt::AlignCenter);
            tip = tr("%1: moved in %2, and still there in this cue.").arg(what, m_st->cueTitle(m.fromCue));
            for (int c = NameCol; c < TreeColumnCount; ++c)
                it->setForeground(c, grey);
        }
        tip += QLatin1Char('\n') + tr("Double-click to move it on the plot in this cue.");
        for (int c : { int(NameCol), int(InfoCol), int(TracksCol) })
            it->setToolTip(c, tip);
        it->setData(NameCol, SearchHoldsRole, t->name());
        it->setData(NameCol, KindRole, MoveNode);
        it->setData(NameCol, IdRole, invalidId());
        it->setData(NameCol, CueRole, cueId);
        it->setData(NameCol, TargetRole, m.target);
        it->setData(NameCol, OwnMoveRole, m.own);
    }
}

QString ShowTreeView::movesSignature() const
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    QString sig;
    if (mp == nullptr)
        return sig;
    for (const StageTarget *t : mp->stageTargets())
        for (const MonitorProperties::BlockingSet &b : mp->blockingSets())
        {
            const StageTarget::Blocked s = ShowTreeController::targetState(t, b.id);
            if (s.isEmpty())
                continue;
            sig += QStringLiteral("%1|%2|%3|%4|%5|%6\n").arg(t->id()).arg(b.id).arg(int(s.hold)).arg(s.holder)
                       .arg(t->name(), mp->stagePositionText(mp->targetPosition(t, b.id)));
        }
    return sig;
}

QTreeWidgetItem *ShowTreeView::findMove(quint32 cueId, quint32 targetId) const
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        if ((*it)->data(0, KindRole).toInt() == MoveNode && (*it)->data(0, CueRole).toUInt() == cueId
            && (*it)->data(0, TargetRole).toUInt() == targetId)
            return *it;
    return nullptr;
}

QList<quint32> ShowTreeView::selectedMoves(quint32 cueId, bool ownOnly) const
{
    QList<quint32> out;
    for (const QTreeWidgetItem *item : m_tree->selectedItems())
        if (item->data(0, KindRole).toInt() == MoveNode && item->data(0, CueRole).toUInt() == cueId
            && (!ownOnly || item->data(0, OwnMoveRole).toBool()))
            out << item->data(0, TargetRole).toUInt();
    return out;
}

void ShowTreeView::fillMoveMenu(ContextMenu &menu, QTreeWidgetItem *item)
{
    const quint32 cueId = item->data(0, CueRole).toUInt();
    const quint32 target = item->data(0, TargetRole).toUInt();
    const MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp != nullptr ? mp->stageTarget(target) : nullptr;
    if (t == nullptr)
        return;
    menu.add(ContextMenu::Edit, tr("Move on the Plot…"), [this, cueId, target]() {
        emit moveOnPlot(cueId, target);
    }, QStringLiteral("stMoveOnPlot"))
        ->setToolTip(tr("Opens the Lighting Studio with Record Moves in Cue on: drag it to where it goes in this cue"));
    const QList<quint32> all = selectedMoves(cueId, false);
    QAction *home = menu.add(ContextMenu::Edit, tr("Send Home in This Cue"), [this, cueId, all]() {
        m_st->sendTargetsHome(cueId, all);
    }, QStringLiteral("stSendHome"));
    home->setToolTip(tr("Back to its home from this cue on. The cues before it keep the move."));
    home->setEnabled(!ShowTreeController::targetState(t, m_st->cueBlocking(cueId)).isEmpty());
    const QList<quint32> own = selectedMoves(cueId, true);
    if (!own.isEmpty())
        menu.add(ContextMenu::Remove, own.size() > 1 ? tr("Delete %1 Moves").arg(own.size()) : tr("Delete Move"),
                 [this, cueId, own]() {
            if (m_st->deleteTargetMoves(cueId, own))
                emit deletedByHand();
        }, QStringLiteral("stDeleteMove"))
            ->setToolTip(tr("This cue no longer moves it: it stays where the cue before has it"));
}
