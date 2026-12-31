/*
  Q Light Controller Plus - qlcconsole
  underpanes.cpp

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


#include <QCoreApplication>
#include <QStyleOption>
#include <QMouseEvent>
#include <QSplitter>
#include <QPainter>
#include <QLayout>
#include <QTimer>
#include <QStyle>
#include <algorithm>

#include "underpanes.h"

UnderPanes::UnderPanes(QWidget *held)
    : QObject(held)
    , m_held(held)
    , m_edge(new QWidget(held->parentWidget()))
{
    m_edge->setObjectName(QStringLiteral("underPanesEdge"));
    m_edge->setCursor(Qt::SplitVCursor);
    m_edge->installEventFilter(this);
    m_edge->hide();
}

UnderPanes::~UnderPanes()
{
    for (const Pane &p : m_panes)
        restore(p);
    delete m_edge;
}

void UnderPanes::restore(const Pane &pane)
{
    if (pane.widget.isNull())
        return;
    setFoot(pane.widget, pane.margin);
    pane.widget->setMinimumHeight(pane.least);
}

void UnderPanes::setFoot(QWidget *pane, int margin)
{
    QMargins m = pane->contentsMargins();
    if (m.bottom() == margin)
        return;
    m.setBottom(margin);
    pane->setContentsMargins(m);
    // A splitter keeps its margins, but lays its panes out by them only when told.
    if (qobject_cast<QSplitter *>(pane) != nullptr)
    {
        QEvent again(QEvent::LayoutRequest);
        QCoreApplication::sendEvent(pane, &again);
    }
}

bool UnderPanes::shows(const Pane &pane) const
{
    return !pane.widget.isNull() && !pane.widget->isHidden() && pane.widget->width() > 0
           && qobject_cast<QSplitter *>(pane.widget->parentWidget()) != nullptr
           && m_held->parentWidget()->isAncestorOf(pane.widget);
}

void UnderPanes::setPanes(const QList<QWidget *> &panes, const QList<QWidget *> &otherwise)
{
    for (const Pane &p : m_panes)
        if (!p.widget.isNull())
        {
            p.widget->removeEventFilter(this);
            restore(p);
        }
    m_panes.clear();
    for (const QPointer<QWidget> &w : std::as_const(m_around))
        if (!w.isNull())
            w->removeEventFilter(this);
    m_around.clear();
    for (QWidget *w : panes + otherwise)
        if (w != nullptr)
        {
            m_panes << Pane { w, w->contentsMargins().bottom(), w->minimumHeight(), !panes.contains(w) };
            w->installEventFilter(this);
            for (QWidget *p = w->parentWidget(); p != nullptr && p != m_held->parentWidget(); p = p->parentWidget())
                if (!m_around.contains(p))
                {
                    m_around << p;
                    p->installEventFilter(this);
                }
        }
    if (m_panes.isEmpty())
        m_edge->hide();
    place();
}

void UnderPanes::setHeight(int height)
{
    m_height = height;
    place();
}

void UnderPanes::later()
{
    if (m_queued)
        return;
    m_queued = true;
    QTimer::singleShot(0, this, [this]() {
        m_queued = false;
        place();
    });
}

void UnderPanes::place()
{
    if (m_placing || m_panes.isEmpty())
        return;
    m_placing = true;
    QWidget *in = m_held->parentWidget();
    QRect over;                 // the panes that show, in @a in
    int need = 0;               // what the neediest of them can't do without
    const int edge = m_held->style()->pixelMetric(QStyle::PM_SplitterWidth, nullptr, m_held);
    const int least = m_held->minimumSizeHint().height();
    QList<Pane> under;
    const bool second = std::none_of(m_panes.cbegin(), m_panes.cend(), [this](const Pane &p) { return !p.second && shows(p); });
    for (const Pane &p : std::as_const(m_panes))
    {
        if (p.second != second || !shows(p))
        {
            restore(p);
            continue;
        }
        const QRect r(p.widget->mapTo(in, QPoint(0, 0)), p.widget->size());
        over = over.isNull() ? r : over.united(r);
        int own = p.widget->minimumSizeHint().height();
        // A layout may count the margin given it here as its own need.
        if (p.widget->layout() != nullptr)
            own = p.widget->layout()->minimumSize().height();
        need = qMax(need, own + p.margin);
        under << p;
    }
    if (under.isEmpty())
    {
        m_edge->hide();
        m_placing = false;
        return;
    }
    const int height = qMax(qMin(m_height, over.height() - edge - need), least);
    for (const Pane &p : under)
    {
        // The window can still be made as low as with the least of it.
        const int own = p.widget->layout() != nullptr ? p.widget->layout()->minimumSize().height()
                                                      : p.widget->minimumSizeHint().height();
        p.widget->setMinimumHeight(qMax(p.least, own + p.margin + least + edge));
        setFoot(p.widget, p.margin + height + edge);
    }
    m_held->setGeometry(over.left(), over.bottom() + 1 - height, over.width(), height);
    m_edge->setGeometry(over.left(), over.bottom() + 1 - height - edge, over.width(), edge);
    m_edge->show();
    m_edge->raise();
    m_held->raise();
    m_placing = false;
}

bool UnderPanes::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj != m_edge)
    {
        switch (ev->type())
        {
        case QEvent::Resize:
        case QEvent::Move:
            place();
            break;
        case QEvent::ShowToParent:
        case QEvent::HideToParent:
        case QEvent::ParentChange:
        case QEvent::LayoutRequest:
            later();
            break;
        default:
            break;
        }
        return QObject::eventFilter(obj, ev);
    }
    switch (ev->type())
    {
    case QEvent::Paint:
    {
        // As the splitters beside it.
        QPainter p(m_edge);
        QStyleOption opt;
        opt.initFrom(m_edge);
        opt.state &= ~QStyle::State_Horizontal;
        m_edge->style()->drawControl(QStyle::CE_Splitter, &opt, &p, m_edge);
        return true;
    }
    case QEvent::MouseButtonPress:
    {
        const QMouseEvent *me = static_cast<QMouseEvent *>(ev);
        if (me->button() != Qt::LeftButton)
            return false;
        m_dragging = true;
        m_from = me->globalPosition().toPoint().y();
        m_was = m_held->height();
        return true;
    }
    case QEvent::MouseMove:
        if (!m_dragging)
            return false;
        setHeight(m_was + m_from - static_cast<QMouseEvent *>(ev)->globalPosition().toPoint().y());
        return true;
    case QEvent::MouseButtonRelease:
        if (!m_dragging)
            return false;
        m_dragging = false;
        // What there was room for, not how far past it the pointer went.
        if (m_held->height() != m_was)
        {
            m_height = m_held->height();
            emit dragged(m_height);
        }
        return true;
    case QEvent::MouseButtonDblClick:
        m_dragging = false;
        emit edgeDoubleClicked();
        return true;
    default:
        return false;
    }
}
