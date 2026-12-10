/*
  Q Light Controller Plus
  monitorgraphicsview_heldprops.cpp

  Props someone holds on the plot (docs/design/BLOCKING.md, "Props someone
  holds"): a staff or a candle stands on the deck at its own place, or is
  in a person's hand, or is not on stage, in each blocking. The plot draws
  it where the one reader (MonitorProperties::targetPosition) puts it in
  the blocking it shows, hands it over when it is dropped on a person, and
  offers Held By / Give Each a Prop / Lit By on the right-click.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QTimer>
#include <cmath>
#include <QInputDialog>
#include <QMenu>

#include "monitorgraphicsview.h"
#include "monitorproperties.h"
#include "contextmenus.h"
#include "blockingview.h"
#include "stagetarget.h"
#include "targetitem.h"
#include "heldprops.h"
#include "handprops.h"
#include "doc.h"

void MonitorGraphicsView::decorateHandProp(TargetItem *ti, StageTarget *t)
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (ti == nullptr || t == nullptr || props == nullptr || m_cellPixels == 0)
        return;
    const QVector3D at = props->targetPosition(t);          // in the blocking shown
    const StageTarget *holder = props->targetHolder(t);
    const float len = t->propLength();
    /* A staff stands on the deck, in the hand that holds it; a candle is
       held up in the hand, or stands where it was put down. */
    float bottom = at.z();
    if (holder != nullptr && t->kind() == StageTarget::Kind::Staff)
        bottom = props->holderFeet(holder).z() + 0.02f;
    const QPointF tp = projectMm(at.x() * 1000.0, at.y() * 1000.0, at.z() * 1000.0);
    const QPointF feet = projectMm(at.x() * 1000.0, at.y() * 1000.0, bottom * 1000.0) - tp;
    const QPointF crown = projectMm(at.x() * 1000.0, at.y() * 1000.0, (bottom + len) * 1000.0) - tp;
    ti->setFigure(feet, crown, 1000.0 * m_cellPixels / m_unitValue, m_pov == PovSide);
    ti->setLabelShown(holder == nullptr);
    ti->setToolTip(holder != nullptr ? tr("%1, held by %2").arg(t->name(), holder->name()) : t->name());
}

bool MonitorGraphicsView::anyPropHeld() const
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr)
        return false;
    for (const StageTarget *t : props->stageTargets())
        if (props->targetHolder(t) != nullptr)
            return true;
    return false;
}

bool MonitorGraphicsView::dropHandProp(TargetItem *item, const QList<TargetItem *> &moved)
{
    MonitorProperties *props = m_doc->monitorProperties();
    StageTarget *t = item != nullptr ? item->target() : nullptr;
    if (props == nullptr || t == nullptr || moved.size() != 1 || !StageTarget::isHandPropKind(t->kind()))
        return false;
    BlockingView *bv = BlockingView::of(m_doc);
    const quint32 set = bv != nullptr ? bv->blocking() : MonitorProperties::defaultBlocking();
    const quint32 id = t->id();

    const QVector3D cur = props->targetPosition(t, set);
    const QVector3D dropMm = unprojectMm(item->pos(), cur * 1000.0f);
    QVector3D drop = dropMm / 1000.0f;
    if (std::hypot(double(drop.x() - cur.x()), double(drop.y() - cur.y())) < 0.01
        && (m_pov == PovTop || qAbs(drop.z() - cur.z()) < 0.01f))
    {
        repositionTargetItems();         // not moved: back where it is drawn
        return true;
    }

    /* Onto a person (within an arm's reach of where they stand): theirs.
       The nearest one wins; nobody near, it is put down there. */
    const StageTarget *to = nullptr;
    double best = 0.6;
    for (const StageTarget *p : props->stageTargets())
    {
        if (p == nullptr || p->kind() != StageTarget::Kind::Person)
            continue;
        const QVector3D f = props->holderFeet(p, set);
        const double d = std::hypot(double(f.x() - drop.x()), double(f.y() - drop.y()));
        if (d < best)
        {
            best = d;
            to = p;
        }
    }

    const QByteArray before = m_rigSnapshotter ? m_rigSnapshotter() : QByteArray();
    if (to != nullptr)
    {
        HeldProps::setHold(props, { id }, set, StageTarget::Hold::HeldBy, to->id());
    }
    else
    {
        drop.setZ(floorHeightAt(drop.x(), drop.y()));
        if (set == MonitorProperties::defaultBlocking() || !props->hasBlockingSet(set))
        {
            t->setPosition(drop);
            props->setTargetHold(t, MonitorProperties::defaultBlocking(), int(StageTarget::Hold::OwnPlace));
        }
        else
        {
            StageTarget::Blocked b = t->blocked(set);
            b.hasOffset = true;
            b.offset = drop - t->position();
            b.hold = StageTarget::Hold::OwnPlace;
            b.holder = UINT_MAX;
            t->setBlocked(set, b);
        }
    }
    if (!before.isEmpty())
        pushRigUndo(before);
    m_doc->setModified();
    props->notifyStageTargetsChanged();
    // The item whose release this is must live until it returns: move the
    // items now, rebuild them (readouts, visibility) after.
    repositionTargetItems();
    QTimer::singleShot(0, this, [this]() { updateTargets(); });
    return true;
}

bool MonitorGraphicsView::setTargetsOffStage(const QList<quint32> &ids, quint32 set, bool off)
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr || set == MonitorProperties::defaultBlocking() || !props->hasBlockingSet(set))
        return false;
    UndoEntry e;
    e.type = UndoEntry::TargetBlock;
    e.blockingSet = set;
    for (quint32 id : ids)
    {
        StageTarget *t = props->stageTarget(id);
        if (t == nullptr)
            continue;
        const StageTarget::Blocked before = t->blocked(set);
        props->setTargetOffStage(t, set, off);
        if (t->blocked(set).hold != before.hold)
            e.targetBlocked.insert(id, before);
    }
    if (e.targetBlocked.isEmpty())
        return false;
    pushUndo(e);                        // one step, however many were picked
    m_doc->setModified();
    props->notifyStageTargetsChanged();
    updateTargets();
    return true;
}

void MonitorGraphicsView::moveTargetInBlocking(quint32 id, quint32 set)
{
    MonitorProperties *props = m_doc->monitorProperties();
    BlockingView *bv = BlockingView::of(m_doc);
    if (props == nullptr || bv == nullptr || !props->hasBlockingSet(set))
        return;
    bv->setPick(set);                   // the plot now edits that set: a drag moves it there
    updateTargets();
    if (m_scene != nullptr)
        m_scene->clearSelection();
    if (TargetItem *ti = m_targetItems.value(id, nullptr))
        ti->setSelected(true);
}

void MonitorGraphicsView::addOffStageItems(ContextMenu &cm, const QList<quint32> &targets)
{
    MonitorProperties *props = m_doc->monitorProperties();
    BlockingView *bv = BlockingView::of(m_doc);
    if (props == nullptr || bv == nullptr || targets.isEmpty())
        return;
    QList<quint32> ids;                 // a hand prop has its own Held By menu
    for (quint32 id : targets)
        if (const StageTarget *t = props->stageTarget(id); t != nullptr && !StageTarget::isHandPropKind(t->kind()))
            ids << id;
    if (ids.isEmpty())
        return;
    const quint32 set = bv->blocking();
    const quint32 first = ids.first();
    const QList<MonitorProperties::BlockingSet> sets = props->blockingSets();
    if (set != MonitorProperties::defaultBlocking() || !sets.isEmpty())
    {
        QAction *now = cm.add(ContextMenu::Kind, tr("Blocking: \u201c%1\u201d").arg(bv->blockingName()), []() {},
                              QStringLiteral("ctxBlockingNow"));
        now->setEnabled(false);
        now->setToolTip(set == 0 ? tr("The plot shows Default: where every target stands unless a blocking moves it.")
                                 : tr("The plot shows %1: a drag moves a target in this blocking only.")
                                       .arg(bv->blockingName()));
    }
    if (set != MonitorProperties::defaultBlocking())
    {
        const bool anyOn = std::any_of(ids.cbegin(), ids.cend(), [&](quint32 i) {
            const StageTarget *t = props->stageTarget(i);
            return t != nullptr && props->targetOnStage(t, set);
        });
        if (anyOn)
            cm.add(ContextMenu::Kind, tr("Not on Stage in \u201c%1\u201d").arg(bv->blockingName()),
                   [this, ids, set]() { setTargetsOffStage(ids, set, true); },
                   QStringLiteral("ctxNotOnStage"));
        else
            cm.add(ContextMenu::Kind, tr("Back on Stage"),
                   [this, ids, set]() { setTargetsOffStage(ids, set, false); },
                   QStringLiteral("ctxBackOnStage"));
        return;
    }
    /* In Default: reach a blocking without knowing the Blocking button. */
    auto newBlocking = [this, first]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("New Blocking"), tr("Name:"),
                                                   QLineEdit::Normal, QString(), &ok).trimmed();
        if (ok && !name.isEmpty())
            moveTargetInBlocking(first, BlockingView::savePositionsAs(m_doc, name, 0));
    };
    if (sets.isEmpty())
    {
        // One item is not a submenu: it stands in the menu itself.
        cm.add(ContextMenu::Kind, tr("Move in a New Blocking\u2026"), newBlocking, QStringLiteral("ctxNewBlocking"));
    }
    else
    {
        QMenu *move = cm.addMenu(ContextMenu::Kind, tr("Move in Blocking"), QStringLiteral("ctxMoveInBlocking"));
        move->setToolTip(tr("Switch the plot to a blocking and select this target: drag it to place it there."));
        for (const MonitorProperties::BlockingSet &b : sets)
        {
            const quint32 bid = b.id;
            QAction *a = move->addAction(b.name, this, [this, first, bid]() { moveTargetInBlocking(first, bid); });
            a->setObjectName(QStringLiteral("ctxMoveIn%1").arg(bid));
        }
        move->addSeparator();
        QAction *fresh = move->addAction(tr("New Blocking\u2026"), this, newBlocking);
        fresh->setObjectName(QStringLiteral("ctxNewBlocking"));
    }
    if (!sets.isEmpty())
    {
        QMenu *off = cm.addMenu(ContextMenu::Kind, tr("Not on Stage in"), QStringLiteral("ctxNotOnStageIn"));
        off->setToolTip(tr("Take this target off the stage for the cues that use a blocking."));
        for (const MonitorProperties::BlockingSet &b : sets)
        {
            const quint32 bid = b.id;
            QAction *a = off->addAction(b.name, this, [this, ids, bid]() { setTargetsOffStage(ids, bid, true); });
            a->setObjectName(QStringLiteral("ctxNotOnStageIn%1").arg(bid));
        }
    }
}

void MonitorGraphicsView::addHandPropItems(ContextMenu &cm, quint32 id)
{
    QList<quint32> targets { id };
    for (const QPair<QString, quint32> &o : menuObjects(QStringLiteral("target"), id))
        if (o.first == QLatin1String("target") && !targets.contains(o.second))
            targets << o.second;
    addOffStageItems(cm, targets);
    BlockingView *bv = BlockingView::of(m_doc);
    const quint32 set = bv != nullptr ? bv->blocking() : MonitorProperties::defaultBlocking();
    HandProps::fillMenu(cm, m_doc, targets, set, [this](const std::function<void()> &fn) {
        const QByteArray before = m_rigSnapshotter ? m_rigSnapshotter() : QByteArray();
        fn();
        if (!before.isEmpty() && (!m_rigSnapshotter || m_rigSnapshotter() != before))
            pushRigUndo(before);
        m_doc->setModified();
        m_doc->monitorProperties()->notifyStageTargetsChanged();
        updateTargets();
    });
}
