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

#include <QStackedWidget>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>

#include "monitorproperties.h"
#include "targettracksview.h"
#include "contextmenus.h"
#include "showtreeview.h"
#include "stagetarget.h"
#include "itemicons.h"
#include "blocking.h"
#include "stagepoints.h"
#include "doc.h"

using namespace ShowTree;

void ShowTreeView::addMoveRows(QTreeWidgetItem *cueItem, quint32 cueId, const QBrush &grey)
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    if (mp == nullptr)
        return;
    // As recorded: a board's fader or a drag may be trying it elsewhere.
    BlockingScope recorded(MonitorProperties::defaultBlocking());
    for (const ShowTreeController::TargetMove &m : m_st->cueTargetMoves(cueId))
    {
        const StageTarget *t = mp->stageTarget(m.target);
        if (t == nullptr)
            continue;
        QTreeWidgetItem *it = new QTreeWidgetItem(cueItem);
        // In the words the command line takes it in.
        const StageTarget::Blocked state = ShowTreeController::targetState(t, m.blocking);
        const QString what = m.own ? m_st->targetMoveText(m.target, state)
                             : m.offStage ? tr("Target %1 off stage").arg(t->name())
                             : m.held ? tr("Target %1 in %2").arg(t->name(), m_st->targetPlaceText(m.target, state))
                                      : tr("Target %1 at %2").arg(t->name(), m_st->targetPlaceText(m.target, state));
        it->setIcon(NameCol, ItemIcons::targetIcon(t));
        it->setText(NameCol, m.own ? what : QStringLiteral("⤳ %1").arg(what));
        QString tip;
        if (m.own)
        {
            it->setText(SetsCol, QStringLiteral("\u25cf"));
            it->setTextAlignment(SetsCol, Qt::AlignCenter);
            tip = tr("A target this cue moves: %1. The cues after it follow, until one moves it again.").arg(what)
                  + QLatin1Char('\n') + followersText(cueId, m.target);
            // A move that matters to lighting has a beam and says whose; one
            // that only changes the stage says so, quietly.
            const QStringList who = m_st->targetFollowers(cueId, m.target);
            if (!who.isEmpty())
                it->setIcon(InfoCol, ItemIcons::beamIcon());
            it->setText(LooksCol, who.isEmpty() ? tr("no lights follow") : who.join(QStringLiteral(", ")));
            it->setToolTip(LooksCol, followersText(cueId, m.target));
            if (who.isEmpty())
                it->setForeground(LooksCol, grey);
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
    BlockingScope recorded(MonitorProperties::defaultBlocking());
    for (const StageTarget *t : mp->stageTargets())
        for (const MonitorProperties::BlockingSet &b : mp->blockingSets())
        {
            const StageTarget::Blocked s = ShowTreeController::targetState(t, b.id);
            if (s.isEmpty())
                continue;
            sig += QStringLiteral("%1|%2|%3|%4|%5|%6\n").arg(t->id()).arg(b.id).arg(int(s.hold)).arg(s.holder)
                       .arg(t->name(), m_st->targetPlaceText(t->id(), s));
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
    fillMoveToMenu(menu.addMenu(ContextMenu::Edit, tr("Target %1 To").arg(t->name()), QStringLiteral("stMoveToMenu")),
                   cueId, target);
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

void ShowTreeView::fillMoveToMenu(QMenu *menu, quint32 cueId, quint32 targetId)
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp->stageTarget(targetId);
    menu->setEnabled(t != nullptr && m_doc->mode() == Doc::Design);
    if (t == nullptr)
        return;
    BlockingScope recorded(MonitorProperties::defaultBlocking());
    const quint32 set = m_st->cueBlocking(cueId);
    const StageTarget::Blocked is = ShowTreeController::targetState(t, set);
    const bool placed = is.hold == StageTarget::Hold::Unset || is.hold == StageTarget::Hold::OwnPlace;
    const StagePoints::Point now = placed ? StagePoints::at(mp, mp->targetPosition(t, set), targetId)
                                          : StagePoints::Point();
    bool marks = false;
    for (const StagePoints::Point &p : StagePoints::all(mp, targetId))
    {
        // The show's own marks first, then the areas of the stage.
        if (!p.isMark() && marks)
            menu->addSeparator();
        marks = p.isMark();
        QAction *a = menu->addAction(p.what.isEmpty() ? QString(p.name).replace(QLatin1Char('&'), QLatin1String("&&"))
                                                      : QStringLiteral("%1\t%2").arg(p.name, p.what));
        a->setData(p.name);
        a->setCheckable(true);
        a->setChecked(p.name == now.name);
        connect(a, &QAction::triggered, this, [this, cueId, targetId, at = p.pos]() {
            m_st->moveTargetTo(cueId, targetId, at);
        });
    }
}

/* A move row's page (docs/design/BLOCKING.md, "Moves in a cue"): the stage
   from above, the track, and in words what a drag of its end changes. */
QWidget *ShowTreeView::makeMovePage(QWidget *parent)
{
    m_movePage = new QWidget(parent);
    m_movePage->setObjectName(QStringLiteral("stMovePage"));
    QVBoxLayout *v = new QVBoxLayout(m_movePage);
    m_moveTitle = new QLabel(m_movePage);
    m_moveTitle->setObjectName(QStringLiteral("stMoveTitle"));
    m_moveTitle->setWordWrap(true);
    QFont bold = m_moveTitle->font();
    bold.setBold(true);
    m_moveTitle->setFont(bold);
    v->addWidget(m_moveTitle);
    m_moveText = new QLabel(m_movePage);
    m_moveText->setObjectName(QStringLiteral("stMoveText"));
    m_moveText->setWordWrap(true);
    m_moveText->setTextFormat(Qt::RichText);
    connect(m_moveText, &QLabel::linkActivated, this, &ShowTreeView::goToMove);
    v->addWidget(m_moveText);
    // Its place by name: the stage's areas and the show's marks.
    m_moveTo = new QPushButton(m_movePage);
    m_moveTo->setObjectName(QStringLiteral("stMoveTo"));
    m_moveTo->setToolTip(tr("Pick where it goes in this cue: one of the show's marks, or a stage area"));
    QMenu *points = new QMenu(m_moveTo);
    connect(points, &QMenu::aboutToShow, this, [this, points]() {
        points->clear();
        fillMoveToMenu(points, m_moveView->cueId(), m_moveView->picked());
    });
    m_moveTo->setMenu(points);
    v->addWidget(m_moveTo, 0, Qt::AlignLeft);
    m_moveView = new TargetTracksView(m_doc, m_movePage);
    m_moveView->setObjectName(QStringLiteral("stMoveTracks"));
    v->addWidget(m_moveView, 1);
    // Another track clicked: its row, so the tree says what is picked.
    connect(m_moveView, &TargetTracksView::pickRequested, this, [this](quint32 target) {
        if (QTreeWidgetItem *item = findMove(m_moveView->cueId(), target))
            m_tree->setCurrentItem(item);
    });
    connect(m_doc, &Doc::modeChanged, m_movePage, [this]() {
        if (m_moveView->cueId() != invalidId())
            m_moveText->setText(moveText(m_moveView->cueId(), m_moveView->picked()) + QLatin1Char(' ')
                                + followersText(m_moveView->cueId(), m_moveView->picked()).toHtmlEscaped());
        m_moveTo->setEnabled(m_moveView->canDrag());
    });
    return m_movePage;
}

QString ShowTreeView::moveText(quint32 cueId, quint32 targetId) const
{
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    if (t == nullptr || m_st->cue(cueId) == nullptr)
        return QString();
    const QString name = t->name().toHtmlEscaped();
    auto link = [this, targetId](quint32 cue) {
        return QStringLiteral("<a href=\"move:%1:%2\">%3</a>").arg(cue).arg(targetId)
            .arg(tr("Go to %1").arg(m_st->cueTitle(cue)).toHtmlEscaped());
    };
    for (const ShowTreeController::TargetMove &m : m_st->cueTargetMoves(cueId))
    {
        if (m.target != targetId)
            continue;
        if (!m.own)
            return tr("%1 was moved in an earlier cue and is still there. Change it where it was moved: %2.")
                .arg(name, link(m.fromCue));
        QStringList out;
        if (m.offStage)
            out << tr("%1 leaves the stage in this cue.").arg(name);
        else if (m.held)
            out << tr("%1 is in someone's hand from this cue on.").arg(name);
        else if (m_doc->mode() != Doc::Design)
            out << tr("Moves can be changed in Design.");
        else
            out << tr("Drag the end of the track to change where %1 goes: it %2.")
                       .arg(name, m_st->targetMoveReachText(cueId, { targetId }).toHtmlEscaped());
        out << (m.startCue != invalidId() ? tr("It starts where an earlier cue put it: %1.").arg(link(m.startCue))
                                          : tr("It starts from its home."));
        return out.join(QLatin1Char(' '));
    }
    return QString();
}

void ShowTreeView::showMovePage(quint32 cueId, quint32 targetId)
{
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(targetId);
    m_moveTitle->setText(tr("%1 in cue %2").arg(t != nullptr ? t->name() : QString(), m_st->cueTitle(cueId)));
    m_moveText->setText(moveText(cueId, targetId) + QLatin1Char(' ') + followersText(cueId, targetId).toHtmlEscaped());
    m_moveView->setMove(cueId, targetId);
    m_moveTo->setText(t == nullptr ? QString()
                                   : m_st->targetMoveText(
                                         targetId, ShowTreeController::targetState(t, m_st->cueBlocking(cueId))));
    m_moveTo->setEnabled(m_moveView->canDrag());
    m_pages->setCurrentWidget(m_movePage);
}

void ShowTreeView::showLayerMoves(quint32 cueId, quint32 layerId)
{
    QStringList lines;
    const MonitorProperties *mp = m_doc->monitorProperties();
    const QSet<quint32> subjects = mp == nullptr || layerId == invalidId() ? QSet<quint32>()
                                                                          : m_st->targetsFollowedBy(cueId, layerId);
    if (!subjects.isEmpty())
    {
        // As recorded: a board's fader or a drag may be trying it elsewhere.
        BlockingScope recorded(MonitorProperties::defaultBlocking());
        for (const ShowTreeController::TargetMove &m : m_st->cueTargetMoves(cueId))
        {
            const StageTarget *t = mp->stageTarget(m.target);
            // A move tracked in: it is there already, nothing swings here.
            if (t == nullptr || !m.own || !subjects.contains(m.target))
                continue;
            lines << tr("On %1, going to %2 in this cue.")
                         .arg(QStringLiteral("<a href=\"move:%1:%2\">%3</a>")
                                  .arg(cueId).arg(m.target).arg(t->name().toHtmlEscaped()),
                              m_st->targetPlaceText(m.target, ShowTreeController::targetState(t, m.blocking))
                                  .toHtmlEscaped());
        }
    }
    m_layerMoves->setVisible(!lines.isEmpty());
    m_layerMoves->setText(lines.join(QStringLiteral("<br>")));
}

QString ShowTreeView::followersText(quint32 cueId, quint32 targetId) const
{
    const QStringList who = m_st->targetFollowers(cueId, targetId);
    return who.isEmpty() ? tr("No light in this cue follows it: only the stage changes.")
                         : tr("Lights that follow it in this cue: %1.").arg(who.join(QStringLiteral(", ")));
}

void ShowTreeView::goToMove(const QString &link)
{
    const QStringList parts = link.split(QLatin1Char(':'));
    if (parts.size() != 3)
        return;
    QTreeWidgetItem *item = findMove(parts.at(1).toUInt(), parts.at(2).toUInt());
    if (item == nullptr)
        return;
    for (QTreeWidgetItem *up = item->parent(); up != nullptr; up = up->parent())
        up->setExpanded(true);
    m_tree->setCurrentItem(item);
    m_tree->scrollToItem(item);
}
