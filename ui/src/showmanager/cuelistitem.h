/*
  Q Light Controller Plus
  cuelistitem.h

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

#ifndef CUELISTITEM_H
#define CUELISTITEM_H

#include <QPointer>
#include <QFontMetrics>
#include <QPair>

#include "showitem.h"
#include "cuelistclip.h"

class Chaser;
class Show;
class Doc;

/** @addtogroup ui_functions
 * @{
 */

/**
 * A cue-list clip on a Show timeline track (docs/design/TIMELINE_SHOWTREE.md
 * P1): a Show Tree cue list drawn from its cue times -- a band per song
 * section, a tick per timed cue (dashed when it counts from its section or
 * an anchor, a diamond on an anchor cue, grey when skipped), a "GO" pill per
 * cue with no time, between its neighbours in cue order. It holds no
 * times of its own: it re-reads the tree whenever the tree changes, and
 * every edit made on it is a Show Tree step (one undo step each):
 *
 *  - drag a tick: that cue's time (setCueTimecode);
 *  - drag a section's left edge: its start (setSectionStart; Shift: the
 *    later sections follow);
 *  - drag the clip: the whole list moves (rippleTimecode from its top).
 *
 * Its right edge does not stretch it. The ShowRunner never plays it: the
 * list fires through TimecodeCues on the timeline's clock.
 */
class CueListItem final : public ShowItem
{
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)

public:
    CueListItem(Chaser *chaser, ShowFunction *func, Show *show);

    /** @reimp */
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    /** @reimp */
    void setTimeScale(int val) override;
    /** @reimp: a move of the clip is a move of the whole list */
    void setStartTime(quint32 time) override;
    /** @reimp: its length is its cues' (refused) */
    void setDuration(quint32 msec, bool stretch) override;
    /** @reimp */
    quint32 getDuration() const override;
    /** @reimp */
    QString functionName() const override;

    /** The cue list it shows (invalid: its chaser is no list's now). */
    quint32 listId() const { return m_layout.list; }
    const CueListClip::Layout &clipLayout() const { return m_layout; }
    /** Where cue @a cueId's tick is drawn, in the item (-1: none). */
    qreal tickX(quint32 cueId) const;
    /** Where band @a index (clipLayout().bands) starts, in the item. */
    qreal bandX(int index) const;
    /** The item's x of timeline time @a ms, and back. */
    qreal xOf(qint32 ms) const;
    qint32 msAt(qreal x) const;

    /** The gestures as the mouse ends them: tree steps. False: nothing
     *  changed (or it is read-only). */
    bool moveTick(quint32 cueId, qint32 timelineMs);
    bool moveBand(int index, qint32 timelineMs, bool laterFollow);
    bool shiftTo(qint32 timelineMs);

    /** Whether the tree step stamped @a stamp was made on a clip (the
     *  Shows tab's Undo takes those back, in order with its own). */
    static bool isTimelineStep(quint64 stamp);
    /** The tree step stamped @a stamp was made on the timeline (a list
     *  placed by a drop). */
    static void noteTimelineStep(quint64 stamp);

    /** A cue's label in @a width px: "1.0.2 Ahhs" whole if it fits, else
     *  the number and as much of the name as fits with an ellipsis, else
     *  the number alone, else nothing (the tooltip always has it whole). */
    static QString tickLabel(const QFontMetrics &fm, const QString &number,
                             const QString &name, qreal width);
    /** What is drawn beside each tick now (for the tests): the label and
     *  where, in item coordinates */
    QList<QPair<QString, QRectF>> tickLabels() const { return m_labels; }

    /** What is drawn for the cues that wait for GO: a pill each ("GO 4
     *  Bows"), or one for several where they have no room ("GO \u00d73"). */
    struct GoMarker
    {
        QString text;           //!< empty: no room for any, a bare dot
        QRectF rect;            //!< item coordinates
        QList<int> cues;        //!< indices in clipLayout().goCues
    };
    QList<GoMarker> goMarkers() const { return m_goMarkers; }

    /** The lane the bands and ticks are drawn in (item y). */
    static const int kBandTop = 18;
    static const int kBandHeight = 15;
    static const int kTickTop = 36;

public slots:
    /** Read the tree again: the span, bands and ticks. */
    void refresh();

signals:
    /** What a gesture did or why it didn't (the Shows tab's status line). */
    void said(const QString &text);

protected:
    QRectF nameRect() const override;
    bool nameSingleLine() const override { return true; }
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    bool readOnly() const;
    int tickAt(const QPointF &p) const;
    /** The tick whose drawn label is under @a p, else -1 */
    int labelAt(const QPointF &p) const;
    void layoutLabels(const QFontMetrics &fm);
    void layoutGoMarkers(const QFontMetrics &fm);
    int goMarkerAt(const QPointF &p) const;
    QString goMarkerTip(const GoMarker &marker) const;
    int bandEdgeAt(const QPointF &p) const;
    qreal pxPerMs() const;
    void stepTaken(quint64 before, const QString &text);

private:
    Doc *m_doc;
    quint32 m_chaserId;
    QPointer<Show> m_show;
    qint32 m_base = 0;
    CueListClip::Layout m_layout;
    /** Each tick's label and its place (empty text: no room) */
    QList<QPair<QString, QRectF>> m_labels;
    QList<GoMarker> m_goMarkers;
    quint32 m_start = 0;

    enum Drag { NoDrag, TickDrag, BandDrag };
    Drag m_drag = NoDrag;
    int m_dragIndex = -1;
    qreal m_dragX = 0;
};

/** @} */

#endif
