/*
  Q Light Controller Plus
  monitorimageitem.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QGraphicsSceneMouseEvent>
#include <QStyleOptionGraphicsItem>
#include <QPainter>
#include <QtMath>

#include "itemlock.h"
#include "monitorimageitem.h"
#include "monitorproperties.h"
#include "doc.h"
#include "apputil.h"

static const qreal HANDLE_SIZE = 9.0;   // corner handle size in scene px

MonitorImageItem::MonitorImageItem(Doc *doc, quint32 imageId, QGraphicsItem *parent)
    : QObject(nullptr)
    , QGraphicsItem(parent)
    , m_doc(doc)
    , m_id(imageId)
{
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    // True backdrop: sit BEHIND every stage object (platforms -1, trusses -0.5,
    // fixtures 1-2, grid lines 1-2) so a background image doesn't cover the plot.
    setZValue(-2.0);
    const MonitorProperties::MonitorImage img = m_doc->monitorProperties()->image(m_id);
    m_numberLine = img.numberLine;
    if (m_numberLine)
        setZValue(-0.7);        // laid on the deck: over it, under the rig
    else
        setSource(img.source);
}

/* A number line on the floor: a strip marked and numbered out from its
   middle, to scale, turned with the strip. The numbers are painted to scale
   too while they can be read, else over the strip at a size that can. */
void MonitorImageItem::paintNumberLine(QPainter *painter, qreal zoom) const
{
    const MonitorProperties::MonitorImage line = m_doc->monitorProperties()->image(m_id);
    const QRectF r = stripRect();
    const QColor ink(240, 210, 110);            // spike-tape yellow
    painter->fillRect(r, QColor(30, 28, 20, 190));
    if (line.width <= 0.0f)
        return;
    const qreal unitPx = qreal(line.spacing) * m_pxW / qreal(line.width);
    const int marks = line.numberLineMarks();
    const int stride = MonitorProperties::numberLineStride(unitPx * zoom);
    const bool over = numbersOverStrip();
    QFont f = painter->font();
    f.setPixelSize(qMax(1, qRound(over ? 10.0 * m_onePx : r.height() * 0.62)));
    f.setBold(true);
    painter->setFont(f);
    for (int k = -marks; k <= marks; ++k)
    {
        const qreal x = r.center().x() + k * unitPx;
        const bool numbered = (k % stride) == 0;
        QPen pen(ink, numbered ? 1.6 : 1.0);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->drawLine(QPointF(x, r.bottom()), QPointF(x, r.bottom() - r.height() * (numbered ? 0.3 : 0.18)));
        if (!numbered)
            continue;
        const QRectF at = over ? QRectF(x - 20.0 * m_onePx, r.top() - 14.0 * m_onePx, 40.0 * m_onePx, 14.0 * m_onePx)
                               : QRectF(x - r.height() * 2.0, r.top(), r.height() * 4.0, r.height() * 0.72);
        painter->drawText(at, Qt::AlignCenter, MonitorProperties::numberLineLabel(k));
    }
}

void MonitorImageItem::setSource(const QString &path)
{
    m_pixmap = path.isEmpty() ? QPixmap() : QPixmap(path);
    update();
}

void MonitorImageItem::setGeometry(float pxX, float pxY, float pxW, float pxH)
{
    prepareGeometryChange();
    m_pxW = qMax(1.0f, pxW);
    m_pxH = qMax(1.0f, pxH);
    setPos(pxX, pxY);
    // Rotate about the rectangle's centre so move/resize keep the centre stable.
    setTransformOriginPoint(m_pxW / 2.0, m_pxH / 2.0);
    update();
}

void MonitorImageItem::setImageRotation(float degrees)
{
    m_rotationDeg = degrees;
    setTransformOriginPoint(m_pxW / 2.0, m_pxH / 2.0);
    setRotation(degrees);
}

void MonitorImageItem::setMovable(bool movable)
{
    setFlag(ItemIsMovable, movable);
    setCursor(movable ? AppUtil::nativeCursorShape(Qt::SizeAllCursor) : Qt::ArrowCursor);
}

QRectF MonitorImageItem::stripRect() const
{
    return QRectF(0, 0, m_pxW, m_pxH);
}

QRectF MonitorImageItem::boundingRect() const
{
    const QRectF r = stripRect();
    return numbersOverStrip() ? r.adjusted(-20.0 * m_onePx, -14.0 * m_onePx, 20.0 * m_onePx, 0) : r;
}

QPainterPath MonitorImageItem::shape() const
{
    QPainterPath path;
    path.addRect(stripRect());      // the numbers over it are not a handle
    return path;
}

bool MonitorImageItem::numbersOverStrip() const
{
    return m_numberLine && m_pxH * 0.62 < 9.0 * m_onePx;
}

void MonitorImageItem::setScreenPixel(qreal onePx)
{
    if (!m_numberLine || qFuzzyCompare(onePx, m_onePx))
        return;
    prepareGeometryChange();
    m_onePx = onePx;
    update();
}

int MonitorImageItem::cornerAt(const QPointF &pt) const
{
    const QRectF r = stripRect();
    if (QRectF(r.left(),           r.top(),            HANDLE_SIZE, HANDLE_SIZE).contains(pt)) return 1; // TL
    if (QRectF(r.right() - HANDLE_SIZE, r.top(),            HANDLE_SIZE, HANDLE_SIZE).contains(pt)) return 2; // TR
    if (QRectF(r.left(),           r.bottom() - HANDLE_SIZE, HANDLE_SIZE, HANDLE_SIZE).contains(pt)) return 3; // BL
    if (QRectF(r.right() - HANDLE_SIZE, r.bottom() - HANDLE_SIZE, HANDLE_SIZE, HANDLE_SIZE).contains(pt)) return 4; // BR
    return 0;
}

void MonitorImageItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
                             QWidget *)
{
    const QRectF r = stripRect();
    if (m_doc->monitorProperties()->image(m_id).numberLine)
        paintNumberLine(painter, QStyleOptionGraphicsItem::levelOfDetailFromTransform(painter->worldTransform()));
    else if (!m_pixmap.isNull())
        painter->drawPixmap(r.toRect(), m_pixmap);
    else
    {
        // No/broken image: an obvious placeholder so the object is still findable.
        painter->fillRect(r, QColor(60, 60, 74, 180));
        painter->setPen(QPen(QColor(180, 180, 200), 1, Qt::DashLine));
        painter->drawRect(r.adjusted(0.5, 0.5, -0.5, -0.5));
        painter->drawText(r, Qt::AlignCenter, QObject::tr("(image not found)"));
    }

    const bool locked = ItemLock::drawnLocked(this, m_doc->monitorProperties()->image(m_id).locked);
    const bool selected = option->state & QStyle::State_Selected;
    if (selected)
        painter->setPen(QPen(QColor(80, 170, 255), 2));
    else if (locked)
        painter->setPen(QPen(QColor(200, 60, 60), 1));
    else
        painter->setPen(QPen(QColor(90, 90, 100), 1));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(r.adjusted(0.5, 0.5, -0.5, -0.5));

    // Corner resize handles when selected (and not locked).
    if (selected && !locked && (flags() & ItemIsMovable))
    {
        painter->setPen(QPen(QColor(80, 170, 255), 1));
        painter->setBrush(QColor(20, 30, 45));
        const QPointF corners[4] = { r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight() };
        for (const QPointF &c : corners)
            painter->drawRect(QRectF(c.x() - (c.x() > r.center().x() ? HANDLE_SIZE : 0),
                                     c.y() - (c.y() > r.center().y() ? HANDLE_SIZE : 0),
                                     HANDLE_SIZE, HANDLE_SIZE));
    }
}

QVariant MonitorImageItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    return QGraphicsItem::itemChange(change, value);
}

void MonitorImageItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    m_resizeCorner = 0;
    m_dragMoved = false;
    if ((flags() & ItemIsMovable) && event->button() == Qt::LeftButton)
    {
        const int c = cornerAt(event->pos());
        if (c != 0)
        {
            m_resizeCorner = c;
            // Hold the CENTRE fixed while resizing (composes cleanly with the
            // rotation, which is also about the centre). With rotation about the
            // centre, the centre's scene pos = pos + (w/2, h/2).
            m_resizeCenterScene = pos() + QPointF(m_pxW / 2.0, m_pxH / 2.0);
            setSelected(true);
            event->accept();
            return;   // don't let the base handler start a move
        }
    }
    QGraphicsItem::mousePressEvent(event);
}

void MonitorImageItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    m_dragMoved = true;
    if (m_resizeCorner != 0)
    {
        // Project the cursor offset from the centre onto the image's own (rotated)
        // axes to get half-width/half-height; resize symmetrically about the centre.
        const qreal rad = qDegreesToRadians(qreal(m_rotationDeg));
        const QPointF d = event->scenePos() - m_resizeCenterScene;
        const qreal lx =  d.x() * qCos(rad) + d.y() * qSin(rad);
        const qreal ly = -d.x() * qSin(rad) + d.y() * qCos(rad);
        const qreal newW = qMax(qreal(2 * HANDLE_SIZE), 2.0 * qAbs(lx));
        const qreal newH = qMax(qreal(2 * HANDLE_SIZE), 2.0 * qAbs(ly));

        prepareGeometryChange();
        m_pxW = float(newW);
        m_pxH = float(newH);
        setPos(m_resizeCenterScene - QPointF(newW / 2.0, newH / 2.0));
        setTransformOriginPoint(newW / 2.0, newH / 2.0);   // keep rotation centred
        update();
        event->accept();
        return;
    }
    QGraphicsItem::mouseMoveEvent(event);
}

void MonitorImageItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    const bool wasResizing = (m_resizeCorner != 0);
    m_resizeCorner = 0;
    if (!wasResizing)
        QGraphicsItem::mouseReleaseEvent(event);
    if (m_dragMoved)   // a bare click (or double-click) must not store a move
        emit itemDropped(this);
}
