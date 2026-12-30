/*
  Q Light Controller Plus
  treefold.h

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

#ifndef TREEFOLD_H
#define TREEFOLD_H

#include <QSet>
#include <QString>
#include <QWidget>

#include <functional>

class QToolButton;
class QBoxLayout;
class QHBoxLayout;
class QTreeView;
class QTreeWidget;
class QTreeWidgetItem;

/** ⊞ ⊟ Expand all / Collapse all: the same two buttons, with the same look
 *  and words, on every tree in the app (as on the Lighting Studio's Plot
 *  layers). They sit beside the tree's search field, or on a row of their
 *  own above it (above()). Greyed while no row holds another; hidden with
 *  their tree.
 *
 *  A tree that keeps its own record of what is open, or listens to its rows
 *  opening, passes its own two actions: QTreeView::expandAll() and
 *  collapseAll() emit neither expanded() nor collapsed(). */
class TreeFoldButtons final : public QWidget
{
public:
    typedef std::function<void()> Action;

    TreeFoldButtons(QTreeView *tree, QWidget *parent, const Action &expand = Action(),
                    const Action &collapse = Action());

    /** The buttons on a row above @p tree, which must already be in a
     *  layout or a splitter: the tree keeps its place in it.
     *  @p below puts the row under the tree instead */
    static TreeFoldButtons *above(QTreeView *tree, const Action &expand = Action(),
                                  const Action &collapse = Action(), bool below = false);

    QTreeView *tree() const { return m_tree; }
    QToolButton *expandButton() const { return m_expand; }
    QToolButton *collapseButton() const { return m_collapse; }

    /** Greys the buttons while there is nothing to open (done by itself
     *  when rows come and go) */
    void refresh();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QTreeView *m_tree;
    QWidget *m_holder = nullptr;    //!< above(): what holds the tree and this
    QToolButton *m_expand;
    QToolButton *m_collapse;
};

/** The row over a list: its search with the ⊞ ⊟, then one more button. In
 *  a pane too narrow for all of it that button goes on a line of its own, so
 *  the ⊞ ⊟ never hold the pane wider. */
class TreeSearchRow final : public QWidget
{
public:
    TreeSearchRow(QWidget *search, TreeFoldButtons *fold, QWidget *last, QWidget *parent);

    /** One more button, before the search. */
    void setFirst(QWidget *button);

    QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool event(QEvent *event) override;

private:
    /** On one line, or two. */
    void arrange();

    QBoxLayout *m_row;
    QHBoxLayout *m_find;
    QWidget *m_last;
};

/** What a tree that is built again on a change needs so that a row closed by
 *  hand stays closed: take closed() before clear(), give it to closeAgain()
 *  when the rows are back and opened as usual. Rows are known by their path
 *  of names, a count at the end ("Blockers (3)") left out. */
namespace TreeFold
{
    /** The rows of @p tree that hold others and are shut */
    QSet<QString> closed(const QTreeWidget *tree);

    /** Shuts the rows in @p rows again, but not one @p reveal is in */
    void closeAgain(QTreeWidget *tree, const QSet<QString> &rows, const QTreeWidgetItem *reveal = nullptr);
}

#endif
