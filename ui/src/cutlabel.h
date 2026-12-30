/*
  Q Light Controller Plus
  cutlabel.h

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

#ifndef CUTLABEL_H
#define CUTLABEL_H

#include <QHelpEvent>
#include <QLabel>
#include <QPainter>
#include <QStyle>
#include <QToolTip>

/** @addtogroup ui UI
 * @{
 */

/**
 * A QLabel that asks for its whole text and, given less, ends in "…" with the
 * whole on hover -- never cut mid-letter. The Run tab's message row
 * (CueRunner::fitMessages()) and the window's notice line, which moves there.
 * With word wrap on it is a plain QLabel. Give it a minimum width: a QLabel's
 * own is its whole text.
 */
class CutLabel : public QLabel
{
public:
    explicit CutLabel(QWidget *parent = nullptr) : QLabel(parent) {}

    /** The text does not fit: "…" is drawn. */
    bool isCut() const
    {
        return !wordWrap() && !text().isEmpty()
               && fontMetrics().horizontalAdvance(text()) > contentsRect().width();
    }

protected:
    void paintEvent(QPaintEvent *ev) override
    {
        if (!isCut())
        {
            QLabel::paintEvent(ev);
            return;
        }
        QPainter p(this);
        drawFrame(&p);
        const QRect r = contentsRect();
        style()->drawItemText(&p, r, int(alignment()) | Qt::TextSingleLine, palette(), isEnabled(),
                              fontMetrics().elidedText(text(), Qt::ElideRight, r.width()), foregroundRole());
    }

    bool event(QEvent *ev) override
    {
        if (ev->type() == QEvent::ToolTip && isCut())
        {
            const QString more = toolTip().isEmpty() || toolTip() == text() ? QString()
                                                                            : QStringLiteral("\n\n") + toolTip();
            QToolTip::showText(static_cast<QHelpEvent *>(ev)->globalPos(), text() + more, this);
            return true;
        }
        return QLabel::event(ev);
    }
};

/** @} */

#endif
