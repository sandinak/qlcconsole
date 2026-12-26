/*
  Q Light Controller Plus - qlcconsole
  jumpsearch.cpp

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

#include <QHeaderView>
#include <QKeyEvent>
#include <QTimer>
#include <QVBoxLayout>

#include "jumpsearch.h"

JumpSearch::JumpSearch(QWidget *parent)
    : QLineEdit(parent)
    , m_timer(new QTimer(this))
{
    setClearButtonEnabled(true);
    // Never by Tab or as a window's first field: a view keeps its own keys until someone clicks here or asks.
    setFocusPolicy(Qt::ClickFocus);

    m_popup = new QFrame();
    m_popup->setObjectName(QStringLiteral("jumpSearchPopup"));
    m_popup->setFrameShape(QFrame::StyledPanel);
    m_popup->setAutoFillBackground(true);
    m_popup->hide();
    QVBoxLayout *v = new QVBoxLayout(m_popup);
    v->setContentsMargins(1, 1, 1, 1);
    m_list = new QTreeWidget(m_popup);
    m_list->setObjectName(QStringLiteral("jumpSearchList"));
    m_list->setColumnCount(3);
    m_list->setHeaderHidden(true);
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setFocusPolicy(Qt::NoFocus);        // the box keeps the focus and the keys
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setAccessibleName(tr("Matches"));
    v->addWidget(m_list);

    connect(m_list, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        pick(m_list->indexOfTopLevelItem(item));
    });
    m_timer->setSingleShot(true);
    m_timer->setInterval(kDebounceMs);
    connect(m_timer, &QTimer::timeout, this, &JumpSearch::run);
    connect(this, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (!text.trimmed().isEmpty())
        {
            m_timer->start();
            return;
        }
        m_timer->stop();
        m_rows.clear();
        closeList();
    });
}

JumpSearch::~JumpSearch()
{
    // It lives in the window, not in this box; the window may have taken it already.
    delete m_popup;
}

int JumpSearch::currentRow() const
{
    if (m_list == nullptr || m_rows.isEmpty() || m_list->currentItem() == nullptr)
        return -1;
    return m_list->indexOfTopLevelItem(m_list->currentItem());
}

bool JumpSearch::isListOpen() const
{
    return m_popup != nullptr && !m_popup->isHidden();
}

void JumpSearch::searchFor(const QString &text)
{
    {
        QSignalBlocker block(this);
        setText(text);
    }
    run();
}

void JumpSearch::run()
{
    m_timer->stop();
    m_rows.clear();
    const QString query = text().trimmed();
    if (query.isEmpty() || m_finder == nullptr)
    {
        closeList();
        return;
    }
    m_rows = m_finder(query).mid(0, kMaxRows);
    openList();
}

void JumpSearch::openList()
{
    if (m_popup == nullptr || m_list == nullptr)
        return;
    m_list->clear();
    for (const Row &r : std::as_const(m_rows))
    {
        QTreeWidgetItem *item = new QTreeWidgetItem(m_list, { r.name, r.what, r.where });
        QFont bold = m_list->font();
        bold.setBold(true);
        item->setFont(0, bold);
        item->setSizeHint(0, QSize(0, fontMetrics().height() + 8));     // a row to click, not a line of text
        for (int c = 0; c < 3; ++c)
            item->setToolTip(c, item->text(c));
    }
    if (m_rows.isEmpty())
    {
        QTreeWidgetItem *none = new QTreeWidgetItem(m_list, { tr("No match for '%1'").arg(text().trimmed()) });
        none->setFlags(Qt::NoItemFlags);
        none->setFirstColumnSpanned(true);
    }
    else
        m_list->setCurrentItem(m_list->topLevelItem(0));

    // Under the box, inside its window (this box may have moved to another one).
    QWidget *win = window();
    if (m_popup->parentWidget() != win)
    {
        if (m_popup->parentWidget() != nullptr)
            m_popup->parentWidget()->removeEventFilter(this);
        m_popup->setParent(win);
        win->installEventFilter(this);
    }
    const int width = qMin(qMax(640, this->width()), win->width() - 8);
    const int rowHeight = qMax(18, m_list->sizeHintForRow(0));
    const QPoint under = mapTo(win, QPoint(0, height() + 2));
    const int room = win->height() - under.y() - 8;
    const int height = qMin(rowHeight * qBound(1, int(m_rows.size()), 12) + 6, qMax(rowHeight + 6, room));
    m_popup->setGeometry(qBound(4, under.x(), qMax(4, win->width() - width - 4)), under.y(), width, height);
    // The name takes what it needs up to a third; what it does has the rest.
    QHeaderView *h = m_list->header();
    h->setStretchLastSection(false);
    h->setMinimumSectionSize(20);
    h->setSectionResizeMode(0, QHeaderView::Interactive);
    h->setSectionResizeMode(2, QHeaderView::Interactive);
    h->setSectionResizeMode(1, QHeaderView::Stretch);
    const int inner = width - 24;
    m_list->resizeColumnToContents(0);
    m_list->resizeColumnToContents(2);
    const int name = qBound(90, h->sectionSize(0) + 8, inner / 3);
    const int where = qBound(60, h->sectionSize(2) + 8, inner * 2 / 5);
    h->resizeSection(0, name);
    h->resizeSection(2, where);
    m_popup->show();
    m_popup->raise();
}

void JumpSearch::closeList()
{
    if (m_popup != nullptr)
        m_popup->hide();
}

void JumpSearch::pick(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;
    closeList();
    emit picked(row);
    emit finished();
}

bool JumpSearch::event(QEvent *event)
{
    /* Every plain key is this box's while it has the focus, so no shortcut
       of the window's fires on one (Space is GO's in Operate). What is held
       with ⌘, ⌥ or ⌃ stays the app's. */
    if (event->type() == QEvent::ShortcutOverride)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        if ((ke->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) == 0)
        {
            ke->accept();
            return true;
        }
    }
    return QLineEdit::event(event);
}

void JumpSearch::keyPressEvent(QKeyEvent *event)
{
    if (!event->isAutoRepeat())
        m_down.insert(event->key());
    switch (event->key())
    {
        case Qt::Key_Up:
        case Qt::Key_Down:
        {
            const int n = int(m_rows.size());
            if (n == 0)
                break;
            if (!isListOpen())
                openList();
            else
            {
                const int by = event->key() == Qt::Key_Down ? 1 : -1;
                m_list->setCurrentItem(m_list->topLevelItem((qMax(0, currentRow()) + by + n) % n));
            }
            break;
        }
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (m_timer->isActive())
                run();              // typed and Return at once: the matches of what is typed
            else if (!isListOpen() && !m_rows.isEmpty())
            {
                openList();         // Return again: the list back, not a jump nobody sees coming
                break;
            }
            pick(currentRow());
            break;
        case Qt::Key_Escape:
            if (text().isEmpty())
                emit finished();
            else
                clear();
            break;
        default:
            QLineEdit::keyPressEvent(event);
            break;
    }
    // Used or not, it goes no further: the view behind has keys of its own.
    event->accept();
}

void JumpSearch::keyReleaseEvent(QKeyEvent *event)
{
    if (!event->isAutoRepeat() && !m_down.remove(event->key()))
        emit strayRelease(event);
    event->accept();
}

void JumpSearch::focusInEvent(QFocusEvent *event)
{
    m_down.clear();
    QLineEdit::focusInEvent(event);
}

void JumpSearch::focusOutEvent(QFocusEvent *event)
{
    closeList();
    QLineEdit::focusOutEvent(event);
}

void JumpSearch::hideEvent(QHideEvent *event)
{
    closeList();
    QLineEdit::hideEvent(event);
}

bool JumpSearch::eventFilter(QObject *watched, QEvent *event)
{
    // The window changed size: the list would hang where the box was.
    if (event->type() == QEvent::Resize && m_popup != nullptr && watched == m_popup->parentWidget())
        closeList();
    return QLineEdit::eventFilter(watched, event);
}
