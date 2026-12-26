/*
  Q Light Controller Plus
  targettracksview.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TARGETTRACKSVIEW_H
#define TARGETTRACKSVIEW_H

#include <QWidget>
#include <QPointF>
#include <QRectF>
#include <QList>

#include "stagepoints.h"
#include "stagetarget.h"

class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Where a cue's targets go, on the stage seen from above
 * (docs/design/BLOCKING.md, "Moves in a cue"): each move's track, from where
 * the target starts to where the cue puts it. The picked one stands out, and
 * when it is this cue's own its end can be dragged: picking the row says
 * which move is meant, so there is no switch to turn on. The lights follow
 * the drag, the drop is one Show Tree step, Esc puts it back. The start, a
 * move that only tracks in, and everything in Operate only show.
 */
class TargetTracksView final : public QWidget
{
    Q_OBJECT

public:
    explicit TargetTracksView(Doc *doc, QWidget *parent = nullptr);
    ~TargetTracksView() override;

    QSize sizeHint() const override { return QSize(360, 260); }

    /** Show the moves of cue @p cueId, @p target's picked. Left alone while
     *  a drag is on. */
    void setMove(quint32 cueId, quint32 target);
    quint32 cueId() const { return m_cue; }
    quint32 picked() const { return m_picked; }

    struct Track
    {
        quint32 target = 0xFFFFFFFF;
        QString name;
        bool own = true;            ///< this cue's; else it tracks in
        bool offStage = false;      ///< it leaves: no end
        bool held = false;
        QPointF from, to;           ///< plan metres: x across, y downstage
        QPointF now;                ///< where the preview has it (a board's fader)
        QList<QPointF> lineFrom, lineTo;    ///< a line target's shape
    };
    const QList<Track> &tracks() const { return m_tracks; }
    /** The picked move's end can be dragged now. */
    bool canDrag() const;
    bool isDragging() const { return m_dragging; }
    /** Where plan point @p p is drawn (tests). */
    QPointF toScreen(const QPointF &p) const;

signals:
    /** Another track was clicked: pick it. */
    void pickRequested(quint32 target);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    bool event(QEvent *event) override;

private:
    void read();
    void fit();
    QPointF toPlan(const QPointF &p) const;
    const Track *trackAt(const QPointF &pos) const;
    const Track *pickedTrack() const;
    bool overEnd(const QPointF &pos) const;
    void endDrag(bool keep);
    /** The move with its end where it is dragged to. */
    StageTarget::Blocked dropState() const;

    Doc *m_doc;
    quint32 m_cue = 0xFFFFFFFF;
    quint32 m_picked = 0xFFFFFFFF;
    QList<Track> m_tracks;
    QRectF m_stage;
    QList<QRectF> m_platforms;
    QList<StagePoints::Point> m_points;     ///< the places a drop snaps to
    QString m_atPoint;              ///< the one the drag is on
    QList<QPointF> m_others;        ///< where the other targets stand, for reference
    QRectF m_box;                   ///< what is fitted; still while dragging

    bool m_pressed = false;         ///< on the picked move's end
    bool m_dragging = false;
    QPointF m_pressAt;              ///< on screen
    QPointF m_dragTo;               ///< plan metres
};

/** @} */

#endif // TARGETTRACKSVIEW_H
