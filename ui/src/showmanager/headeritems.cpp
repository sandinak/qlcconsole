/*
  Q Light Controller Plus
  headeritems.cpp

  Copyright (C) Massimo Callegari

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

#include <QPainter>
#include <QGraphicsSceneMouseEvent>

#include "headeritems.h"

/****************************************************************************
 *
 * Header item
 *
 ****************************************************************************/
ShowHeaderItem::ShowHeaderItem(int width)
    : m_width(width)
    , m_height(HEADER_HEIGHT)
    , m_timeStep(HALF_SECOND_WIDTH)
    , m_timeHit(2)
    , m_timeScale(3)
    , m_BPMValue(120)
    , m_type(Show::Time)
{
}

void ShowHeaderItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    // Shift-drag sets the transport's cycle (as a DAW's ruler); a plain
    // click moves the playhead.
    if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ShiftModifier))
    {
        m_cycleDragging = true;
        m_beforeX0 = m_cycleX0;
        m_beforeX1 = m_cycleX1;
        m_beforeOn = m_cycleOn;
        m_dragFrom = qMax<qreal>(0, event->pos().x());
        m_cycleX0 = m_cycleX1 = m_dragFrom;
        m_cycleOn = true;
        event->accept();
        update();
        return;
    }
    QGraphicsItem::mousePressEvent(event);
    emit itemClicked(event);
}

void ShowHeaderItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_cycleDragging == false)
    {
        QGraphicsItem::mouseMoveEvent(event);
        return;
    }
    const qreal x = qMax<qreal>(0, event->pos().x());
    m_cycleX0 = qMin(m_dragFrom, x);
    m_cycleX1 = qMax(m_dragFrom, x);
    update();
}

void ShowHeaderItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_cycleDragging == false)
    {
        QGraphicsItem::mouseReleaseEvent(event);
        return;
    }
    m_cycleDragging = false;
    const qreal x = qMax<qreal>(0, event->pos().x());
    const qreal x0 = qMin(m_dragFrom, x), x1 = qMax(m_dragFrom, x);
    if (x1 - x0 >= 4)            // a Shift-click is not a cycle
    {
        emit cycleDragged(x0, x1);
    }
    else
    {
        m_cycleX0 = m_beforeX0;
        m_cycleX1 = m_beforeX1;
        m_cycleOn = m_beforeOn;
    }
    update();
}

void ShowHeaderItem::setCycleBand(qreal x0, qreal x1, bool on)
{
    m_cycleX0 = x0;
    m_cycleX1 = x1;
    m_cycleOn = on;
    update();
}

QRectF ShowHeaderItem::boundingRect() const
{
    return QRectF(0, 0, m_width, m_height);
}

void ShowHeaderItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    // draw base background
    painter->setPen(QPen(QColor(100, 100, 100, 255), 1));
    painter->setBrush(QBrush(QColor(150, 150, 150, 255)));
    painter->drawRect(0, 0, m_width, 35);

    // The transport's cycle: a band along the top of the ruler (amber while
    // on, grey while off), with its A and B edges.
    if (m_cycleX1 > m_cycleX0)
    {
        const QColor band = m_cycleOn ? QColor(255, 190, 40, 200) : QColor(200, 200, 200, 150);
        painter->setPen(Qt::NoPen);
        painter->setBrush(band);
        painter->drawRect(QRectF(m_cycleX0, 0, m_cycleX1 - m_cycleX0, 6));
        painter->setPen(QPen(band.darker(140), 2));
        painter->drawLine(QPointF(m_cycleX0, 0), QPointF(m_cycleX0, 18));
        painter->drawLine(QPointF(m_cycleX1, 0), QPointF(m_cycleX1, 18));
        painter->setBrush(Qt::NoBrush);
    }

    // draw vertical timing lines and time labels
    int tmpSec = 0;
    for (int i = 0; i < m_width / m_timeStep; i++)
    {
        float xpos = ((float)i * m_timeStep) + 1;
        painter->setPen(QPen(QColor(250, 250, 250, 255), 1));
        if (i%m_timeHit == 0)
        {
            painter->drawLine(xpos, 20, xpos, 34);
            if (m_height > HEADER_HEIGHT)
            {
                painter->setPen(QPen(QColor(105, 105, 105, 255), 1));
                painter->drawLine(xpos, HEADER_HEIGHT, xpos, m_height);
            }
            painter->setPen(QPen(Qt::black, 1));
            if (m_type == Show::Time)
            {
                tmpSec = (i/2) * m_timeScale;
                if (tmpSec < 60)
                    painter->drawText(xpos - 4, 15, QString("%1s").arg(tmpSec));
                else
                {
                    int tmpMin = tmpSec / 60;
                    tmpSec = tmpSec - (tmpMin * 60);
                    // units-ok: minutes and seconds
                    painter->drawText(xpos - 4, 15, QString("%1m%2s").arg(tmpMin).arg(tmpSec));
                }
            }
            else
            {
                tmpSec++;
                painter->drawText(xpos - 4, 15, QString("%1").arg(tmpSec));
            }
        }
        else
        {
            if (m_timeStep > 5)
            {
                painter->drawLine(xpos, 25, xpos, 34);
                if (m_height > HEADER_HEIGHT)
                {
                    painter->setPen(QPen(QColor(105, 105, 105, 255), 1));
                    painter->drawLine(xpos, HEADER_HEIGHT, xpos, m_height);
                }
            }
        }
    }

}

void ShowHeaderItem::updateTimeStep()
{
    if (m_type > Show::Time)
        m_timeStep = ((float)(120 * HALF_SECOND_WIDTH) / (float)m_BPMValue) / (float)m_timeScale;
    else
        m_timeStep = HALF_SECOND_WIDTH;
}

void ShowHeaderItem::setTimeScale(int val)
{
    m_timeScale = val;
    updateTimeStep();
    update();
}

int ShowHeaderItem::getTimeScale() const
{
    return m_timeScale;
}

void ShowHeaderItem::setTimeDivisionType(Show::TimeDivision type)
{
    if (type >= Show::Invalid)
        return;

    m_type = type;
    if (m_type == Show::Time)
    {
        m_timeStep = HALF_SECOND_WIDTH;
        m_timeHit = 2;
    }
    else
    {
        if (m_type == Show::BPM_4_4)
            m_timeHit = 4;
        else if (m_type == Show::BPM_3_4)
            m_timeHit = 3;
        else if (m_type == Show::BPM_2_4)
            m_timeHit = 2;
    }
    updateTimeStep();
    update();
}

Show::TimeDivision ShowHeaderItem::getTimeDivisionType() const
{
    return m_type;
}

void ShowHeaderItem::setBPMValue(int value)
{
    if (value > 1)
    {
        m_BPMValue = value;
    }
    updateTimeStep();
    update();
}

int ShowHeaderItem::getHalfSecondWidth() const
{
    return HALF_SECOND_WIDTH;
}

float ShowHeaderItem::getTimeDivisionStep() const
{
    if (m_type > Show::Time && m_timeStep <= 5)
        return m_timeStep * m_timeHit;
    return m_timeStep;
}

float ShowHeaderItem::getTimeStep() const
{
    return m_timeStep;
}

int ShowHeaderItem::getTimeHit() const
{
    return m_timeHit;
}

void ShowHeaderItem::setWidth(int w)
{
    prepareGeometryChange();
    m_width = w;
}

void ShowHeaderItem::setHeight(int h)
{
    prepareGeometryChange();
    m_height = h;
}


/****************************************************************************
 *
 * Cursor item
 *
 ****************************************************************************/
ShowCursorItem::ShowCursorItem(int h)
    : m_height(h)
    , m_time(0)
{
}

void ShowCursorItem::setHeight(int height)
{
    prepareGeometryChange();
    m_height = height;
}

void ShowCursorItem::setTime(quint32 t)
{
    m_time = t;
}

void ShowCursorItem::setPastEnd(bool pastEnd)
{
    if (m_pastEnd == pastEnd)
        return;
    m_pastEnd = pastEnd;
    update();
}

quint32 ShowCursorItem::getTime() const
{
    return m_time;
}

QRectF ShowCursorItem::boundingRect() const
{
    return QRectF(-5, 0, 10, m_height);
}

void ShowCursorItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    // Parked past the show end reads as "complete" (cyan), a live playhead yellow.
    const QColor c = m_pastEnd ? QColor(120, 205, 255) : Qt::yellow;
    painter->setBrush(QBrush(c, Qt::SolidPattern));
    painter->setPen(QPen(c, 1));
    QPolygonF CursorHead;
    CursorHead.append(QPointF(-5.0, 22.0));
    CursorHead.append(QPointF(5.0, 22.0));
    CursorHead.append(QPointF(5.0, 25.0));
    CursorHead.append(QPointF(0.0, 35.0));
    CursorHead.append(QPointF(-5.0, 25.0));
    CursorHead.append(QPointF(-5.0, 22.0));
    painter->drawPolygon(CursorHead);
    painter->setPen(Qt::NoPen);
    painter->drawRect(0, 35, 1, m_height - 35);
}
