/*
  Q Light Controller Plus
  commandclicks.h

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

#ifndef COMMANDCLICKS_H
#define COMMANDCLICKS_H

#include <QPersistentModelIndex>
#include <QObject>
#include <QPointer>
#include <QPointF>
#include <QSet>
#include <functional>

#include "showtreecommand.h"
#include "boardtransport.h"
#include "qlcui_export.h"

class QTreeWidgetItem;
class QTreeWidget;
class QMouseEvent;
class QLineEdit;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Clicks into a half-typed command (UX-92): while a command line has text and
 * the keyboard, a click on a cue, a layer, a group or a palette puts its name
 * in the line instead of selecting it, and so do SELECT and the jog of a
 * board (BoardTransport::TypingHandler). With nothing typed, everything works
 * as it does without this.
 *
 * ⇧-click makes a range of it (`thru`), ⌘-click adds one (`,`); a click
 * straight after a click takes the first one's place. What can't stand there
 * is drawn faint, and clicked it says what does. A drag, a double-click, a
 * right-click and the arrow of a row do what they always did. Design only: in
 * Operate a click must never wait for a line.
 */
class QLC_UI_EXPORT CommandClicks final : public QObject
{
    Q_OBJECT

public:
    typedef ShowTreeCommand::Choice Choice;
    /** What a click on a row means, the likeliest way first; each way is one
     *  thing or several to put in one after the other (a layer's groups).
     *  Empty: the row is nothing a line names. */
    typedef QList<QList<Choice>> Ways;
    /** One thing, one way. */
    static Ways way(ShowTreeCommand::ChoiceKind kind, quint32 id, const QString &name = QString());
    /** The groups, sets and lights of @a target, one after the other. */
    QList<Choice> lightsOf(const ShowTree::Target &target) const;
    /** Layer @a layerId (invalid: carried in unnamed) of cue @a cueId, on
     *  @a target: the layer, else its lights, else its cue. */
    Ways layerWays(quint32 cueId, quint32 layerId, const ShowTree::Target &target) const;
    /** Function @a id: itself, else the groups of a scene. */
    Ways functionWays(quint32 id) const;
    /** What a board's strip is. A row of the Workbench's own is the
     *  caller's (functionWays()). */
    Ways stripWays(const BoardTransport::StripItem &item) const;
    typedef std::function<Ways(const QTreeWidgetItem *)> RowReader;
    /** The press is on a button of the row's own, not on the row. */
    typedef std::function<bool(QTreeWidgetItem *, const QPoint &)> RowButton;
    typedef std::function<ShowTreeCommand::Context()> ContextReader;

    CommandClicks(Doc *doc, QLineEdit *line, const ShowTreeCommand *commander, const ContextReader &context,
                  QObject *parent = nullptr);

    /** The clicks on @a tree's rows. After any filter of the owner's on its
     *  viewport: the last one installed has a click first. */
    void watch(QTreeWidget *tree, const RowReader &reader, const RowButton &button = RowButton());

    /** Asked first: true while what is in the line isn't half typed after all
     *  (it ran, and was refused). refresh() when that changes. */
    void setIdle(const std::function<bool()> &idle) { m_idle = idle; }

    /** A command is half typed: the line has text it can go on from, and the
     *  keyboard. */
    bool isActive() const;
    /** isActive(), and the row can't go there next: drawn faint. */
    bool isFaint(const QTreeWidget *tree, const QTreeWidgetItem *item) const;
    /** One of @a ways can go there next. */
    bool fits(const Ways &ways) const;

    /** Put in the line what was clicked, or say why not. False: no command is
     *  half typed, nothing done. */
    bool put(const Ways &ways, Qt::KeyboardModifiers mods = Qt::NoModifier);
    /** A board's jog: the cue the line ends with, @a by cues on (or, where it
     *  ends with none, that many on from the selected one). */
    bool step(int by);
    /** The line as the last put() or step() left it, or why it couldn't. */
    QString said() const { return m_said; }

public slots:
    /** What the line would be read against changed (another cue selected). */
    void refresh();

signals:
    /** It can't stand there: "This needs a cue. Esc stops." */
    void refused(const QString &why);
    /** Something went in the line. */
    void typed();
    /** The line, or whether one is half typed, changed. */
    void changed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /** Over a tree's rows: those that can't go in the line, faded. */
    class Veil;
    struct Tree
    {
        QPointer<QTreeWidget> tree;
        RowReader reader;
        RowButton button;
        QPointer<QWidget> veil;
    };
    const Tree *treeOf(const QObject *viewport) const;
    bool onButton(const Tree &t, const QPoint &pos) const;
    /** @a line with the first of @a ways that can go on from it; empty: none. */
    QString with(const QString &line, const Ways &ways, int *kind = nullptr) const;
    QString withOne(const QString &line, const Choice &what) const;
    void setLine(const QString &text, const QString &from, int kind);
    /** What can stand there, in words: "a cue or a layer". */
    QString wanted() const;
    /** A cue number in the selected list: its cue (invalid: none). */
    quint32 cueAt(const QString &number) const;
    void read() const;
    void refuse();
    static QString keyOf(const Choice &choice);
    /** Clicks of one sort take each other's place: lights, cues… */
    static int sort(int kind);

    Doc *m_doc;
    QPointer<QLineEdit> m_line;
    const ShowTreeCommand *m_commander;
    ContextReader m_context;
    std::function<bool()> m_idle;
    QList<Tree> m_trees;

    bool m_leaving = false;         //!< a press is taking the keyboard: it is this one's to give back
    bool m_wasActive = false;
    mutable bool m_known = false;   //!< the six below are for the line as it is
    mutable bool m_reads = false;
    mutable bool m_attributes = false;
    mutable bool m_layers = false;  //!< a layer of the selected cue can go there
    mutable quint32 m_cue = 0xFFFFFFFF;     //!< the selected cue
    mutable QSet<QString> m_fits;
    mutable QSet<QString> m_adds;   //!< goes in with ⌘ (after a comma) or ⇧: its row isn't faded

    // The press being looked at: a click, or a drag that begins.
    QPointer<QWidget> m_pressed;
    QPersistentModelIndex m_row;
    QPointF m_pos, m_global;
    Qt::KeyboardModifiers m_mods;
    bool m_replaying = false;

    // The last thing put in: a click straight after it takes its place.
    QString m_after;                //!< the line as it left it
    QString m_from;                 //!< the line it was put in
    QString m_open;                 //!< with ⇧: up to `thru`
    QString m_typed;                //!< the line before it, as typed (a double-click puts it back)
    int m_sort = -1;
    QString m_said;
};

/** @} */

#endif
