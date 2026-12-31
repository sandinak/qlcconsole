/*
  Q Light Controller Plus
  wrappedrow.h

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

#ifndef WRAPPEDROW_H
#define WRAPPEDROW_H

#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QHeaderView>

/** @addtogroup ui UI
 * @{
 */

/** A row as tall as its text wrapped to its column: a tree asks for the
 *  height without a width, so a long line lost its end to an ellipsis (Show
 *  Review's "How to fix", Show readiness' advice). The text wraps in
 *  @p column, and in a heading over the whole width. */
class WrappedRow final : public QStyledItemDelegate
{
public:
    /** On @p tree from here on: its rows wrap, and again at another width. */
    static void on(QTreeWidget *tree, int column)
    {
        WrappedRow *wrapped = new WrappedRow(tree, column);
        tree->setWordWrap(true);
        tree->setItemDelegate(wrapped);
        QObject::connect(tree->header(), &QHeaderView::sectionResized, wrapped, [wrapped](int resized) {
            if (resized == wrapped->m_column)
                emit wrapped->sizeHintChanged(QModelIndex());   // the tree lays out again, later
        });
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem o(option);
        // No height: Qt takes it as no width.
        if (index.column() == 0 && (m_column == 0 || m_tree->isFirstColumnSpanned(index.row(), index.parent())))
        {
            // The whole width, less where it is indented to.
            int depth = 1;
            for (QModelIndex p = index.parent(); p.isValid(); p = p.parent())
                ++depth;
            const int width = m_column == 0 ? m_tree->columnWidth(0) : m_tree->viewport()->width();
            o.rect = QRect(0, 0, width - depth * m_tree->indentation(), 10000);
        }
        else if (index.column() == m_column)
        {
            o.rect = QRect(0, 0, m_tree->columnWidth(m_column), 10000);
        }
        return QStyledItemDelegate::sizeHint(o, index);
    }

private:
    WrappedRow(QTreeWidget *tree, int column)
        : QStyledItemDelegate(tree), m_tree(tree), m_column(column) { }

    QTreeWidget *m_tree;
    int m_column;
};

/** @} */

#endif
