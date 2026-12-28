/*
  Q Light Controller Plus
  shrinkablebar.h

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

#ifndef SHRINKABLEBAR_H
#define SHRINKABLEBAR_H

#include <QScrollArea>
#include <QScrollBar>

/** @addtogroup ui
 * @{
 */

/**
 * A row of controls that lets its page get narrower than the row: below its
 * width it scrolls sideways (a scroll bar appears under it) instead of
 * holding the whole window wide, or being cut off on the right when the
 * window is made narrower anyway. As tall as the row, plus the scroll bar
 * while there is one.
 *
 * The scroll bar's height is in its sizeHint() only, never in its
 * minimumSizeHint(): whether it scrolls depends on its own width, and the
 * first layout passes after a bar is put in a page see a stale one (a new
 * child's 100 px). A minimum that counted the scroll bar then reached the
 * window, which grew to it for good -- a window never shrinks back
 * (6-24 px on the effect designer at 1024x640, depending on the order the
 * posted layout events ran in under load). Vertically Maximum: the layout
 * gives it its sizeHint() wherever there is room, which is everywhere the
 * page fits.
 */
class ShrinkableBar final : public QScrollArea
{
public:
    /** @a bar null: empty until setWidget(). */
    explicit ShrinkableBar(QWidget *bar, QWidget *parent = nullptr)
        : QScrollArea(parent)
    {
        if (bar != nullptr)
            setWidget(bar);
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        if (bar != nullptr)
        {
            setBackgroundRole(bar->backgroundRole());
            setAutoFillBackground(bar->autoFillBackground());
            setPalette(bar->palette());
        }
        /* The scroll bar comes and goes as the row's content changes too (a
           notice shown, a combo's text), not only on a resize: the bar's
           height follows it, or the row is squashed under the scroll bar. */
        connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, [this]() { updateGeometry(); },
                Qt::QueuedConnection);      // queued: it changes inside the parent's layout pass
    }

    QSize minimumSizeHint() const override
    {
        return QSize(120, widget() != nullptr ? widget()->sizeHint().height() : 0);
    }

    QSize sizeHint() const override
    {
        return QSize(widget() != nullptr ? widget()->sizeHint().width() : 120, barHeight());
    }

protected:
    bool event(QEvent *e) override
    {
        const bool done = QScrollArea::event(e);
        // The row asked for a new layout (a notice shown, a label longer):
        // the scroll bar may have come in, and the bar's height with it.
        if (e->type() == QEvent::LayoutRequest)
            updateGeometry();
        return done;
    }
    void resizeEvent(QResizeEvent *e) override
    {
        QScrollArea::resizeEvent(e);
        updateGeometry();       // the scroll bar comes or goes: so does its height
    }

private:
    int barHeight() const
    {
        if (widget() == nullptr)
            return 0;
        int h = widget()->sizeHint().height();
        if (horizontalScrollBar()->maximum() > 0 || widget()->minimumSizeHint().width() > width())
            h += horizontalScrollBar()->sizeHint().height();
        return h;
    }
};

/** @} */

#endif
