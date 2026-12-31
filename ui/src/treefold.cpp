/*
  Q Light Controller Plus
  treefold.cpp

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

#include <QBoxLayout>
#include <QEvent>
#include <QLayout>
#include <QRegularExpression>
#include <QSplitter>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include "treefold.h"

TreeFoldButtons::TreeFoldButtons(QTreeView *tree, QWidget *parent, const Action &expand, const Action &collapse)
    : QWidget(parent)
    , m_tree(tree)
{
    QHBoxLayout *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    auto button = [this, row](const QString &sign, const QString &words, const char *name) {
        QToolButton *b = new QToolButton(this);
        b->setObjectName(QLatin1String(name));
        b->setText(sign);
        b->setAutoRaise(true);
        b->setToolTip(words);
        b->setAccessibleName(words);
        // Folds the list; edits nothing, so a locked patch leaves it be.
        b->setProperty("patchLockKeep", true);
        row->addWidget(b);
        return b;
    };
    m_expand = button(QStringLiteral("\u229E"), tr("Expand all"), "treeExpandAll");          // ⊞
    m_collapse = button(QStringLiteral("\u229F"), tr("Collapse all"), "treeCollapseAll");    // ⊟
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    connect(m_expand, &QToolButton::clicked, tree, expand ? expand : Action([tree]() { tree->expandAll(); }));
    connect(m_collapse, &QToolButton::clicked, tree, collapse ? collapse : Action([tree]() { tree->collapseAll(); }));

    // One look at the rows after a rebuild, not one a row.
    QTimer *later = new QTimer(this);
    later->setSingleShot(true);
    later->setInterval(0);
    connect(later, &QTimer::timeout, this, &TreeFoldButtons::refresh);
    auto soon = [later]() {
        if (!later->isActive())
            later->start();
    };
    const QAbstractItemModel *model = tree->model();
    connect(model, &QAbstractItemModel::rowsInserted, later, soon);
    connect(model, &QAbstractItemModel::rowsRemoved, later, soon);
    connect(model, &QAbstractItemModel::modelReset, later, soon);
    refresh();

    // Hidden by hand (a list a page leaves out): so are its buttons.
    tree->installEventFilter(this);
    if (tree->testAttribute(Qt::WA_WState_ExplicitShowHide) && tree->isHidden())
        hide();
}

TreeFoldButtons *TreeFoldButtons::above(QTreeView *tree, const Action &expand, const Action &collapse, bool below)
{
    QWidget *parent = tree->parentWidget();
    // A splitter takes any new child as a pane of its own: made without one.
    QSplitter *split = qobject_cast<QSplitter *>(parent);
    TreeFoldButtons *buttons = new TreeFoldButtons(tree, split != nullptr ? nullptr : parent, expand, collapse);

    // In a column: a row of it.
    std::function<QBoxLayout *(QLayout *)> columnOf = [&](QLayout *lay) -> QBoxLayout * {
        if (lay == nullptr)
            return nullptr;
        QBoxLayout *box = qobject_cast<QBoxLayout *>(lay);
        if (box != nullptr && box->direction() == QBoxLayout::TopToBottom && box->indexOf(tree) >= 0)
            return box;
        for (int i = 0; i < lay->count(); ++i)
            if (QBoxLayout *in = columnOf(lay->itemAt(i)->layout()))
                return in;
        return nullptr;
    };
    if (QBoxLayout *column = columnOf(parent->layout()))
    {
        column->insertWidget(column->indexOf(tree) + (below ? 1 : 0), buttons, 0, Qt::AlignLeft);
        return buttons;
    }

    // In a splitter or a grid: a holder takes the tree's place there.
    QWidget *holder = new QWidget(split != nullptr ? nullptr : parent);
    buttons->m_holder = holder;
    holder->setMaximumWidth(tree->maximumWidth());
    holder->setSizePolicy(tree->sizePolicy());
    const bool hidden = tree->testAttribute(Qt::WA_WState_ExplicitShowHide) && tree->isHidden();
    if (split != nullptr)
        split->replaceWidget(split->indexOf(tree), holder);
    else if (parent->layout() != nullptr)
        delete parent->layout()->replaceWidget(tree, holder);
    QVBoxLayout *column = new QVBoxLayout(holder);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(2);
    if (!below)
        column->addWidget(buttons, 0, Qt::AlignLeft);
    column->addWidget(tree, 1);
    if (below)
        column->addWidget(buttons, 0, Qt::AlignLeft);
    tree->setVisible(!hidden);
    buttons->setVisible(!hidden);
    holder->setVisible(!hidden);
    return buttons;
}

void TreeFoldButtons::refresh()
{
    const QAbstractItemModel *model = m_tree->model();
    bool any = false;
    if (model != nullptr && m_tree->itemsExpandable())
        for (int i = 0; i < model->rowCount() && !any; ++i)
            any = model->hasChildren(model->index(i, 0));
    m_expand->setEnabled(any);
    m_collapse->setEnabled(any);
}

bool TreeFoldButtons::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_tree && (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent))
    {
        const bool on = event->type() == QEvent::ShowToParent;
        setVisible(on);
        if (m_holder != nullptr)
            m_holder->setVisible(on);
    }
    return QWidget::eventFilter(watched, event);
}

TreeSearchRow::TreeSearchRow(QWidget *search, TreeFoldButtons *fold, QWidget *last, QWidget *parent)
    : QWidget(parent)
    , m_row(new QBoxLayout(QBoxLayout::LeftToRight, this))
    , m_find(new QHBoxLayout)
    , m_last(last)
{
    m_row->setContentsMargins(0, 0, 0, 0);
    m_row->setSpacing(2);
    m_find->setContentsMargins(0, 0, 0, 0);
    m_find->setSpacing(2);
    m_find->addWidget(search, 1);
    m_find->addWidget(fold);
    m_row->addLayout(m_find, 1);
    m_row->addWidget(last);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void TreeSearchRow::setFirst(QWidget *button)
{
    m_find->insertWidget(0, button);
}

QSize TreeSearchRow::minimumSizeHint() const
{
    // As narrow as its two lines go, whichever way it is now.
    return QSize(qMax(m_find->minimumSize().width(), m_last->minimumSizeHint().width()),
                 QWidget::minimumSizeHint().height());
}

void TreeSearchRow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    arrange();
}

bool TreeSearchRow::event(QEvent *event)
{
    const bool done = QWidget::event(event);
    if (event->type() == QEvent::LayoutRequest)     // the button's words changed
        arrange();
    return done;
}

void TreeSearchRow::arrange()
{
    const int line = m_find->minimumSize().width() + m_row->spacing() + m_last->minimumSizeHint().width();
    const QBoxLayout::Direction way = width() < line ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    if (m_row->direction() == way)
        return;
    m_row->setDirection(way);
    m_row->setAlignment(m_last, way == QBoxLayout::TopToBottom ? Qt::AlignLeft : Qt::Alignment());
    updateGeometry();
}

namespace
{
    QString rowPath(const QTreeWidgetItem *item)
    {
        static const QRegularExpression count(QStringLiteral("\\s*\\([^()]*\\d[^()]*\\)\\s*$"));
        QString path;
        for (; item != nullptr; item = item->parent())
        {
            QString name = item->text(0);
            name.remove(count);
            path.prepend(QLatin1Char('\n') + name);
        }
        return path;
    }
}

QSet<QString> TreeFold::closed(const QTreeWidget *tree)
{
    QSet<QString> rows;
    for (QTreeWidgetItemIterator it(const_cast<QTreeWidget *>(tree)); *it; ++it)
        if ((*it)->childCount() > 0 && !(*it)->isExpanded())
            rows.insert(rowPath(*it));
    return rows;
}

void TreeFold::closeAgain(QTreeWidget *tree, const QSet<QString> &rows, const QTreeWidgetItem *reveal)
{
    if (rows.isEmpty())
        return;
    QSet<const QTreeWidgetItem *> keep;
    for (const QTreeWidgetItem *p = reveal == nullptr ? nullptr : reveal->parent(); p != nullptr; p = p->parent())
        keep.insert(p);
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->childCount() > 0 && !keep.contains(*it) && rows.contains(rowPath(*it)))
            (*it)->setExpanded(false);
}
