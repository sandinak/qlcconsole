/*
  Q Light Controller Plus - qlcconsole
  jumpsearch.h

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

#ifndef JUMPSEARCH_H
#define JUMPSEARCH_H

#include <QKeySequence>
#include <QLineEdit>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QFrame>
#include <QTreeWidget>

#include <functional>

#include "qlcui_export.h"

class QKeyEvent;
class QTimer;

/** @addtogroup ui UI
 * @{
 */

/**
 * A search box with its matches in a list under it, for a view that has no
 * list of its own to filter (the Virtual Console, a drawn board): type, ↑ ↓
 * move through the matches, Return or a click goes to one, Esc clears it.
 *
 * It only looks. Nothing happens until a match is picked, and every key
 * pressed in it stops here: none reaches a widget's key, a trigger or a GO
 * (Space is a space). A key held down before the focus came here still gets
 * its release (strayRelease()), so a Flash is never left on.
 */
class QLC_UI_EXPORT JumpSearch final : public QLineEdit
{
    Q_OBJECT

public:
    struct Row
    {
        QString name;       //!< what it is called
        QString what;       //!< what it does, or why it matched
        QString where;      //!< where it is
    };
    /** The matches of a text, best first. */
    using Finder = std::function<QList<Row>(const QString &text)>;

    explicit JumpSearch(QWidget *parent = nullptr);
    ~JumpSearch() override;

    void setFinder(const Finder &finder) { m_finder = finder; }

    /** The matches listed now. */
    QList<Row> rows() const { return m_rows; }
    /** The match Return goes to; -1: none. */
    int currentRow() const;
    /** The list under the box (hidden while there is nothing to list). */
    QTreeWidget *list() const { return m_list; }
    bool isListOpen() const;

    /** Search @p text now, without waiting for a pause in the typing. */
    void searchFor(const QString &text);

    static constexpr int kDebounceMs = 150;
    static constexpr int kMaxRows = 200;

signals:
    /** Match @p row (of rows()) was picked. */
    void picked(int row);
    /** Esc in an empty box, or a match picked: the focus can go back. */
    void finished();
    /** A key came up that went down somewhere else. */
    void strayRelease(QKeyEvent *event);

protected:
    bool event(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void run();
    void openList();
    void closeList();
    void pick(int row);

    Finder m_finder;
    QList<Row> m_rows;
    QPointer<QFrame> m_popup;
    QPointer<QTreeWidget> m_list;
    QTimer *m_timer;
    QSet<int> m_down;       //!< the keys pressed here and not let go yet
};

/** @} */

#endif
