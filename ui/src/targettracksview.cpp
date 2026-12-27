/*
  Q Light Controller Plus
  targettracksview.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QHelpEvent>
#include <QLineF>
#include <QPainter>
#include <QToolTip>
#include <QtMath>

#include "targettracksview.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "stageplatform.h"
#include "blocking.h"
#include "doc.h"

namespace
{
const double kGrab = 12.0;          // px round a track's end
const QColor kPicked(255, 170, 40);
const QColor kOther(130, 170, 210);
const QColor kTracked(130, 132, 140);

QPointF plan(const QVector3D &v)
{
    return QPointF(double(v.x()), double(v.y()));
}

double toSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF d = b - a;
    const double len2 = d.x() * d.x() + d.y() * d.y();
    const double t = len2 <= 0.0 ? 0.0
                   : qBound(0.0, ((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / len2, 1.0);
    return QLineF(p, a + d * t).length();
}
}

TargetTracksView::TargetTracksView(Doc *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    setMinimumSize(200, 150);
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);     // Esc, during a drag
    ShowTreeController *st = m_doc->showTree();
    // A board's fader on a move, a move edited, a target moved on the plot.
    connect(st, &ShowTreeController::previewTargetMovesChanged, this, [this]() {
        if (isVisible() && !m_dragging)
            read();
    });
    connect(m_doc->monitorProperties(), &MonitorProperties::stageTargetsChanged, this, [this]() {
        if (isVisible() && !m_dragging)
            read();
    });
    connect(m_doc, &Doc::modeChanged, this, [this]() {
        endDrag(false);
        unsetCursor();
        update();
    });
}

TargetTracksView::~TargetTracksView() = default;

void TargetTracksView::setMove(quint32 cueId, quint32 target)
{
    if (m_dragging && cueId == m_cue && target == m_picked)
        return;
    endDrag(false);
    m_cue = cueId;
    m_picked = target;
    read();
}

void TargetTracksView::read()
{
    m_tracks.clear();
    m_others.clear();
    m_points = StagePoints::all(m_doc->monitorProperties(), m_picked);
    m_platforms.clear();
    m_stage = QRectF();
    ShowTreeController *st = m_doc->showTree();
    MonitorProperties *mp = m_doc->monitorProperties();
    if (st->cue(m_cue) == nullptr)
    {
        update();
        return;
    }
    const double width = double(mp->gridSize().x() * mp->gridUnitMetres());
    const double front = double(mp->downstageEdgeY());
    if (width > 0.0 && front > 0.0)
        m_stage = QRectF(0.0, 0.0, width, front);
    for (const StagePlatform *p : mp->platforms())
        m_platforms << QRectF(double(p->originX()), double(p->originY()), double(p->width()), double(p->depth()));

    const quint32 set = st->cueBlocking(m_cue);
    QSet<quint32> moved;
    auto shape = [mp](const StageTarget *t, quint32 b) {
        QList<QPointF> out;
        if (t->isLine())
            for (const QVector3D &v : mp->targetLinePoints(t, b))
                out << plan(v);
        return out;
    };
    for (const ShowTreeController::TargetMove &m : st->cueTargetMoves(m_cue))
    {
        const StageTarget *t = mp->stageTarget(m.target);
        if (t == nullptr)
            continue;
        moved << m.target;
        Track k;
        k.target = m.target;
        k.name = t->name();
        k.own = m.own;
        k.offStage = m.offStage;
        k.held = m.held;
        k.now = plan(mp->targetPosition(t, set));       // a preview shows
        {
            // As recorded, whatever the preview is trying.
            const quint32 before = st->blockingBefore(m.fromCue);
            BlockingScope recorded(set);
            k.from = plan(mp->targetPosition(t, before));
            k.to = m.offStage ? k.from : plan(mp->targetPosition(t, set));
            k.lineFrom = shape(t, before);
            k.lineTo = m.offStage ? QList<QPointF>() : shape(t, set);
        }
        if (m.offStage)
            k.now = k.to;
        m_tracks << k;
    }
    for (const StageTarget *t : mp->stageTargets())
        if (!moved.contains(t->id()) && !StagePoints::canBeMark(t) && mp->targetOnStage(t, set))
            m_others << plan(mp->targetPosition(t, set));
    fit();
    update();
}

void TargetTracksView::fit()
{
    // The whole stage, so a place reads the same from cue to cue; more when
    // a target goes off it.
    m_box = m_stage;
    auto grow = [this](const QPointF &p) {
        const QRectF r(p - QPointF(0.5, 0.5), QSizeF(1.0, 1.0));
        m_box = m_box.isValid() ? m_box.united(r) : r;
    };
    for (const Track &k : std::as_const(m_tracks))
    {
        grow(k.from);
        grow(k.to);
        for (const QPointF &p : k.lineFrom + k.lineTo)
            grow(p);
    }
    if (!m_box.isValid())
        m_box = QRectF(0, 0, 10, 6);
}

QPointF TargetTracksView::toScreen(const QPointF &p) const
{
    const QRectF area = QRectF(rect()).adjusted(12, 20, -12, -20);
    const double s = qMin(area.width() / m_box.width(), area.height() / m_box.height());
    return area.center() + (p - m_box.center()) * s;
}

QPointF TargetTracksView::toPlan(const QPointF &p) const
{
    const QRectF area = QRectF(rect()).adjusted(12, 20, -12, -20);
    const double s = qMin(area.width() / m_box.width(), area.height() / m_box.height());
    return s <= 0.0 ? m_box.center() : m_box.center() + (p - area.center()) / s;
}

const TargetTracksView::Track *TargetTracksView::pickedTrack() const
{
    for (const Track &k : m_tracks)
        if (k.target == m_picked)
            return &k;
    return nullptr;
}

bool TargetTracksView::canDrag() const
{
    const Track *k = pickedTrack();
    return k != nullptr && k->own && !k->offStage && !k->held && m_doc->mode() == Doc::Design;
}

bool TargetTracksView::overEnd(const QPointF &pos) const
{
    const Track *k = pickedTrack();
    return k != nullptr && !k->offStage && QLineF(pos, toScreen(k->to)).length() <= kGrab;
}

const TargetTracksView::Track *TargetTracksView::trackAt(const QPointF &pos) const
{
    const Track *best = nullptr;
    double least = kGrab;
    for (const Track &k : m_tracks)
    {
        const double d = toSegment(pos, toScreen(k.from), toScreen(k.to));
        // Where two cross, the picked one.
        if (d < least || (best != nullptr && k.target == m_picked && d <= least))
        {
            least = d;
            best = &k;
        }
    }
    return best;
}

/********************************************************************
 * Dragging the end
 ********************************************************************/

void TargetTracksView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
    {
        QWidget::mousePressEvent(event);
        return;
    }
    m_pressAt = event->position();
    m_pressed = false;
    if (overEnd(m_pressAt))
    {
        m_pressed = canDrag();
        return;
    }
    const Track *k = trackAt(m_pressAt);
    if (k != nullptr && k->target != m_picked)
        emit pickRequested(k->target);
}

void TargetTracksView::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    if (!m_pressed)
    {
        if (overEnd(pos) && canDrag())
            setCursor(Qt::OpenHandCursor);
        else if (const Track *k = trackAt(pos); k != nullptr && k->target != m_picked)
            setCursor(Qt::PointingHandCursor);
        else
            unsetCursor();
        return;
    }
    const Track *k = pickedTrack();
    ShowTreeController *st = m_doc->showTree();
    const StageTarget *t = m_doc->monitorProperties()->stageTarget(m_picked);
    if (k == nullptr || t == nullptr)
        return;
    if (!m_dragging)
    {
        // A click that shook a little is no move.
        if ((pos - m_pressAt).manhattanLength() < QApplication::startDragDistance())
            return;
        m_dragging = true;
        setCursor(Qt::ClosedHandCursor);
    }
    // Held on to at the edge of the picture, by the point it was picked up at.
    const QPointF at(qBound(0.0, pos.x(), double(width())), qBound(0.0, pos.y(), double(height())));
    m_dragTo = k->to + (toPlan(at) - toPlan(m_pressAt));
    // Near a mark or a stage area it goes there; Shift leaves it free.
    m_atPoint.clear();
    double least = kGrab;
    if (!(event->modifiers() & Qt::ShiftModifier))
        for (const StagePoints::Point &p : std::as_const(m_points))
            if (const double d = QLineF(toScreen(plan(p.pos)), toScreen(k->to) + (at - m_pressAt)).length(); d < least)
            {
                least = d;
                m_dragTo = plan(p.pos);
                m_atPoint = p.name;
            }
    st->setPreviewTargetState(m_cue, m_picked, dropState());    // the lights follow
    update();
}

void TargetTracksView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        endDrag(true);
    QWidget::mouseReleaseEvent(event);
}

StageTarget::Blocked TargetTracksView::dropState() const
{
    return m_doc->showTree()->targetStateAt(m_cue, m_picked, QVector3D(float(m_dragTo.x()), float(m_dragTo.y()), 0));
}

void TargetTracksView::endDrag(bool keep)
{
    const bool was = m_dragging;
    m_dragging = m_pressed = false;
    if (!was)
        return;
    unsetCursor();
    ShowTreeController *st = m_doc->showTree();
    const Track *k = pickedTrack();
    if (keep && k != nullptr && m_doc->mode() == Doc::Design && st->cue(m_cue) != nullptr)
    {
        st->recordTargetMoves(m_cue, { { m_picked, dropState() } });
    }
    st->clearPreviewTargetMoves();
    read();
}

void TargetTracksView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && (m_dragging || m_pressed))
    {
        endDrag(false);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void TargetTracksView::hideEvent(QHideEvent *event)
{
    endDrag(false);
    QWidget::hideEvent(event);
}

/********************************************************************
 * Drawing
 ********************************************************************/

bool TargetTracksView::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip)
    {
        const QPointF pos = static_cast<QHelpEvent *>(event)->pos();
        const Track *k = trackAt(pos);
        QString text;
        if (k != nullptr && k->target != m_picked)
            text = tr("%1. Click to pick its move.").arg(k->name);
        else if (overEnd(pos))
            text = canDrag() ? tr("Drag to change where %1 goes in this cue. It snaps to a mark or a stage area; hold Shift to put it anywhere. Esc while dragging puts it back.")
                                   .arg(k != nullptr ? k->name : QString())
                 : m_doc->mode() != Doc::Design ? tr("Moves can be changed in Design")
                                                : tr("Moved in an earlier cue: change it there");
        else if (k != nullptr && QLineF(pos, toScreen(k->from)).length() <= kGrab)
            text = tr("Where %1 comes from").arg(k->name);
        if (text.isEmpty())
            QToolTip::hideText();
        else
            QToolTip::showText(static_cast<QHelpEvent *>(event)->globalPos(), text, this);
        return true;
    }
    return QWidget::event(event);
}

void TargetTracksView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(30, 32, 38));     // as every plan (LinePlanView)
    QFont f = p.font();
    f.setPointSizeF(qMax(8.0, f.pointSizeF() * 0.85));
    p.setFont(f);
    const QFontMetricsF fm(f);
    p.setPen(QColor(150, 150, 160));
    p.drawText(rect().adjusted(6, 3, -6, -3), Qt::AlignTop | Qt::AlignLeft, tr("Plan (top)"));
    p.drawText(rect().adjusted(6, 3, -6, -3), Qt::AlignBottom | Qt::AlignHCenter, tr("Audience"));

    auto box = [this](const QRectF &r) { return QRectF(toScreen(r.topLeft()), toScreen(r.bottomRight())); };
    if (m_stage.isValid())
    {
        p.setPen(QPen(QColor(90, 92, 100), 1.0, Qt::DashLine));
        p.setBrush(QColor(40, 42, 50));
        p.drawRect(box(m_stage));
    }
    p.setBrush(QColor(52, 54, 63));
    p.setPen(QPen(QColor(90, 92, 100), 1.0));
    for (const QRectF &r : m_platforms)
        p.drawRect(box(r));
    p.setPen(QPen(QColor(105, 107, 116), 1.0));
    for (const QPointF &o : m_others)
    {
        const QPointF c = toScreen(o);
        p.drawLine(c - QPointF(3, 0), c + QPointF(3, 0));
        p.drawLine(c - QPointF(0, 3), c + QPointF(0, 3));
    }

    // The places it can go to by name: the show's marks, and faint, the areas.
    for (const StagePoints::Point &pt : std::as_const(m_points))
    {
        const QPointF c = toScreen(plan(pt.pos));
        const bool on = m_dragging && pt.name == m_atPoint;
        p.setPen(QPen(on ? kPicked : pt.isMark() ? QColor(165, 168, 178) : QColor(98, 101, 112), on ? 2.0 : 1.0));
        p.drawLine(c - QPointF(3, 0), c + QPointF(3, 0));
        p.drawLine(c - QPointF(0, 3), c + QPointF(0, 3));
        p.drawText(QRectF(c.x() - 60, c.y() + 4, 120, fm.height()), Qt::AlignHCenter | Qt::AlignTop, pt.name);
    }

    const MonitorProperties *mp = m_doc->monitorProperties();
    QList<QRectF> taken;
    auto draw = [&](const Track &k, bool picked) {
        const QColor col = !k.own ? (picked ? QColor(200, 202, 210) : kTracked) : picked ? kPicked : kOther;
        const QPointF end = picked && m_dragging ? m_dragTo : k.to;
        const QPointF a = toScreen(k.from), z = toScreen(end);
        const double r = picked ? 6.0 : 4.0;
        QPen pen(col, picked ? 2.5 : 1.5);
        if (!k.own)
            pen.setStyle(Qt::DashLine);

        p.setBrush(Qt::NoBrush);
        for (const bool to : { false, true })
        {
            QPolygonF poly;
            for (const QPointF &pt : to ? k.lineTo : k.lineFrom)
                poly << toScreen(to ? pt + (end - k.to) : pt);
            p.setPen(QPen(QColor(col.red(), col.green(), col.blue(), 150), 1.0, to ? Qt::SolidLine : Qt::DotLine));
            p.drawPolyline(poly);
        }

        // From a hollow ring, to a filled dot, an arrowhead at its edge.
        p.setPen(QPen(col, 1.5));
        p.drawEllipse(a, r, r);
        const QLineF line(a, z);
        if (k.offStage)
        {
            p.drawLine(a - QPointF(r, r), a + QPointF(r, r));
            p.drawLine(a - QPointF(r, -r), a + QPointF(r, -r));
        }
        else
        {
            if (line.length() > 2 * r + 8)
            {
                const QPointF u = (z - a) / line.length(), n(-u.y(), u.x());
                const QPointF tip = z - u * r;
                p.setPen(pen);
                p.drawLine(a + u * r, tip - u * 7);
                p.setPen(Qt::NoPen);
                p.setBrush(col);
                p.drawPolygon(QPolygonF() << tip << tip - u * 9 + n * 4.5 << tip - u * 9 - n * 4.5);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(col);
            p.drawEllipse(z, r, r);
            if (picked && canDrag())
            {
                p.setPen(QPen(QColor(255, 255, 255, 220), 1.5));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(z, r + 3, r + 3);
            }
            // A board's fader has it part way.
            if (!m_dragging && QLineF(k.now, k.to).length() > 0.02)
            {
                p.setPen(QPen(Qt::white, 1.5));
                p.setBrush(QColor(255, 255, 255, 90));
                p.drawEllipse(toScreen(k.now), 4, 4);
            }
        }

        QString text = k.offStage ? tr("%1, off stage").arg(k.name) : k.name;
        if (picked && m_dragging)
            text += QStringLiteral("  ") + (m_atPoint.isEmpty()
                ? mp->stagePositionText(QVector3D(float(end.x()), float(end.y()), 0)) : m_atPoint);
        QRectF at(z + QPointF(r + 7, -fm.height() / 2), QSizeF(fm.horizontalAdvance(text) + 2, fm.height()));
        if (at.right() > width() - 4)
            at.moveRight(z.x() - r - 7);
        if (at.left() < 4)
            at.moveLeft(4);
        for (int guard = 0; guard < 12; ++guard)
        {
            bool hit = false;
            for (const QRectF &o : std::as_const(taken))
                hit |= o.intersects(at);
            if (!hit)
                break;
            at.translate(0, fm.height());
        }
        taken << at;
        p.setPen(picked ? QColor(255, 255, 255) : col.lighter(115));
        p.drawText(at, Qt::AlignVCenter | Qt::AlignLeft, text);
    };
    // The picked one names itself first and is drawn last, on top.
    const Track *mine = pickedTrack();
    if (mine != nullptr)
        taken << QRectF(toScreen(m_dragging ? m_dragTo : mine->to) + QPointF(13, -fm.height() / 2),
                        QSizeF(fm.horizontalAdvance(mine->name), fm.height()));
    for (const Track &k : std::as_const(m_tracks))
        if (&k != mine)
            draw(k, false);
    if (mine != nullptr)
    {
        taken.clear();
        draw(*mine, true);
    }
}
