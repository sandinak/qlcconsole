/*
  Q Light Controller Plus - qlcconsole
  underpanes.h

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


#ifndef UNDERPANES_H
#define UNDERPANES_H

#include <QPointer>
#include <QObject>
#include <QList>

#include "qlcui_export.h"

class QWidget;

/** @addtogroup ui UI
 * @{
 */

/**
 * Holds a widget (the open command line) under some panes of a splitter, over
 * room they leave at their foot, with an edge on top to drag. The splitter
 * keeps its panes and their order: nothing is put in it, so the panes beside
 * these keep all their height, and a pane that is folded, hidden or lent to
 * another place is followed.
 *
 * It never takes the room a pane needs: in a window too low for the height
 * asked for it is less high, and has it back when the window has.
 */
class QLC_UI_EXPORT UnderPanes final : public QObject
{
    Q_OBJECT

public:
    /** @a held is a child of the window part the splitter is in. */
    explicit UnderPanes(QWidget *held);
    ~UnderPanes() override;

    /** Under these, as many of them as show, side by side; while none does,
     *  under @a otherwise. None at all: let go of. */
    void setPanes(const QList<QWidget *> &panes, const QList<QWidget *> &otherwise = {});
    bool isHolding() const { return !m_panes.isEmpty(); }

    /** The height asked for. held->height() is the one there is room for. */
    void setHeight(int height);
    int height() const { return m_height; }

    /** The edge on top, dragged for the height. */
    QWidget *edge() const { return m_edge; }

signals:
    /** The edge was dragged to it. */
    void dragged(int height);
    /** The edge was double-clicked. */
    void edgeDoubleClicked();

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    /** A pane, and what it had before room was taken from it. */
    struct Pane
    {
        QPointer<QWidget> widget;
        int margin = 0;
        int least = 0;
        bool second = false;    //!< only while none of the others shows
    };
    /** It is in its splitter, with a width: not lent, folded or hidden. */
    bool shows(const Pane &pane) const;
    void later();
    void place();
    /** The pane has its own foot back. */
    static void restore(const Pane &pane);
    static void setFoot(QWidget *pane, int margin);

    QWidget *m_held;
    /** The view's too, which may be gone before this is. */
    QPointer<QWidget> m_edge;
    QList<Pane> m_panes;
    /** What the panes are in: it may move with them in it. */
    QList<QPointer<QWidget>> m_around;
    int m_height = 0;
    /** Where the edge was taken: the pointer, and the height then. */
    int m_from = 0;
    int m_was = 0;
    bool m_dragging = false;
    bool m_placing = false;
    bool m_queued = false;
};

/** @} */

#endif
