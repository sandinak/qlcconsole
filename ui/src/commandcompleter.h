/*
  Q Light Controller Plus - qlcconsole
  commandcompleter.h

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

#ifndef COMMANDCOMPLETER_H
#define COMMANDCOMPLETER_H

#include <QIcon>
#include <QObject>
#include <QPointer>
#include <functional>

#include "showtreecommand.h"

class QTreeWidgetItem;
class QTreeWidget;
class QLineEdit;
class QKeyEvent;
class QFrame;
class QLabel;
class Doc;

/** @addtogroup ui_functions
 * @{
 */

/**
 * Tab in a command line, and the list it opens over the line: what may come
 * next, likeliest first, each with its icon and what it means, and under
 * them how the command goes on. The Show Tree's line and Build's use one
 * each; what fits is ShowTreeCommand::offer()'s to say.
 *
 * Tab completes the word as far as it is sure and opens the list; from then
 * on the list follows the line -- typed, or set by a click elsewhere -- until
 * it is run, emptied or Esc is pressed. Tab and ⇧Tab put the next and the
 * one before in the line, ↑ ↓ move through the list (Tab then takes the one
 * marked and goes on to the next word), a click takes one. The line always
 * says what Enter will run: nothing in the list happens by itself.
 *
 * The keyboard stays in the line; the list never takes it.
 */
class CommandCompleter final : public QObject
{
    Q_OBJECT

public:
    using ContextReader = std::function<ShowTreeCommand::Context()>;

    CommandCompleter(Doc *doc, QLineEdit *line, ShowTreeCommand *commander, const ContextReader &context,
                     QObject *parent = nullptr);
    ~CommandCompleter();

    /** A key in the line, before anything else there has it. True: it was
     *  the list's (Tab always is; ↑ ↓ Esc while the list is open). */
    bool keyPress(QKeyEvent *ev);

    bool isOpen() const;
    void close();

    /** What the list shows, and the row marked (-1: none). */
    const ShowTreeCommand::Offer &offer() const { return m_offer; }
    int current() const { return m_current; }
    /** The line under the choices: what else can be typed, or that nothing
     *  fits. */
    QString note() const;
    /** How the command goes on. */
    QString syntax() const;

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    /** What stands before the cursor (to the end of its word): it is what is
     *  completed; the rest of the line stays. */
    QString typed() const;
    void setLine(const QString &text);
    void tab(int step);
    void step(int by);
    void take(int row);
    /** The line changed other than by a choice put in it. */
    void follow();
    void show(int current);
    void place();
    QIcon icon(const ShowTreeCommand::Choice &choice) const;

private:
    Doc *m_doc;
    QPointer<QLineEdit> m_line;
    ShowTreeCommand *m_commander;
    ContextReader m_context;

    QPointer<QFrame> m_popup;           //!< a child of the line's window
    QPointer<QTreeWidget> m_list;
    QPointer<QLabel> m_note;
    QPointer<QLabel> m_syntax;

    ShowTreeCommand::Offer m_offer;
    int m_current = -1;
    /** What stood in the line before a choice was put there (Esc, or ↑ past
     *  the first, puts it back). */
    QString m_before;
    bool m_following = false;           //!< Tab was pressed: the list stays with the line
    bool m_picked = false;              //!< the row marked was moved to with ↑ ↓: Tab takes it
    bool m_setting = false;             //!< a choice is being put in the line
};

/** @} */

#endif
