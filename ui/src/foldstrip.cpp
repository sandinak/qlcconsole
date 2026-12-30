/*
  Q Light Controller Plus
  foldstrip.cpp

  Copyright (C) Branson Matheson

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

#include <QStyleOptionFocusRect>
#include <QPainterPath>
#include <QPainter>
#include <QEvent>

#include "foldstrip.h"

FoldStrip::FoldStrip(const QString &name, bool folds, QWidget *parent)
    : QAbstractButton(parent)
    , m_folds(folds)
{
    if (!folds)
        setText(name);      // the open pane says what it is
    setFocusPolicy(Qt::TabFocus);       // a click leaves the keyboard where it is
    setAttribute(Qt::WA_Hover);
    // Folds a pane; edits nothing, so a locked patch leaves it be.
    setProperty("patchLockKeep", true);
    setSideways(true);
}

void FoldStrip::setSideways(bool sideways)
{
    m_sideways = sideways;
    if (m_folds)
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    else if (sideways)
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    else
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    updateGeometry();
    update();
}

int FoldStrip::box() const
{
    return qMax(20, fontMetrics().height() + 4);
}

QSize FoldStrip::sizeHint() const
{
    if (m_folds)
        return QSize(box(), box());
    const int words = fontMetrics().horizontalAdvance(text()) + 12;
    return m_sideways ? QSize(box(), box() + words) : QSize(box() + words, box());
}

bool FoldStrip::event(QEvent *event)
{
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
        updateGeometry();
    return QAbstractButton::event(event);
}

void FoldStrip::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor ink = palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText);

    // Folded, it is a thing to click: a face of its own. Open, only the arrow.
    if (!m_folds || underMouse() || isDown())
    {
        QColor face = ink;
        face.setAlphaF(isDown() ? 0.28f : underMouse() ? 0.18f : 0.08f);
        p.setPen(Qt::NoPen);
        p.setBrush(face);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
    }

    // The way the pane goes: ‹ and › beside the tree, ⌄ and ⌃ under a list.
    const qreal b = box(), reach = b / 6.0;
    QPainterPath arrow;
    arrow.moveTo(reach / 2, -reach);
    arrow.lineTo(-reach / 2, 0);
    arrow.lineTo(reach / 2, reach);
    p.save();
    p.translate(b / 2, b / 2);
    p.rotate((m_folds ? 0 : 180) + (m_sideways ? 0 : -90));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(arrow);
    p.restore();

    if (!m_folds)
    {
        p.setPen(ink);
        if (m_sideways)
        {
            // Read from the bottom up, starting under the arrow.
            p.save();
            p.rotate(-90);
            p.drawText(QRect(-height(), 0, height() - box() - 4, width()), Qt::AlignRight | Qt::AlignVCenter, text());
            p.restore();
        }
        else
            p.drawText(QRect(box() + 2, 0, width() - box() - 2, height()), Qt::AlignLeft | Qt::AlignVCenter, text());
    }

    if (hasFocus())
    {
        QStyleOptionFocusRect focus;
        focus.initFrom(this);
        focus.rect = rect().adjusted(1, 1, -1, -1);
        style()->drawPrimitive(QStyle::PE_FrameFocusRect, &focus, &p, this);
    }
}
