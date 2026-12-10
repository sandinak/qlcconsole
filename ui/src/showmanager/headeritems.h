/*
  Q Light Controller Plus
  headeritems.h

  Copyright (C) Massimo Callegari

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

#ifndef HEADERITEM_H
#define HEADERITEM_H

#include <QGraphicsItem>
#include <QObject>
#include <QAction>
#include <QFont>

#include <functional>

#include "show.h"

#define HEADER_HEIGHT       35
#define HALF_SECOND_WIDTH   25

/** Height of the marker/label lane drawn between the time ruler and the
 *  tracks, and the resulting Y where tracks begin. */
#define MARKER_LANE_HEIGHT  18
#define TRACKS_TOP          (HEADER_HEIGHT + MARKER_LANE_HEIGHT)

/** @addtogroup ui_functions
 * @{
 */

/**
 *
 * Show Manager Header class. Clickable time line header
 *
 */

/** Height of the ruler's cycle strip (a drag there sets the cycle) */
static const int CYCLE_STRIP_HEIGHT = 12;

class ShowHeaderItem final : public QObject, public QGraphicsItem
{
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)

public:
    ShowHeaderItem(int width);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    void setTimeScale(int val);
    int getTimeScale() const;

    void setTimeDivisionType(Show::TimeDivision type);
    Show::TimeDivision getTimeDivisionType() const;
    void setBPMValue(int value);
    int getBPMValue() const { return m_BPMValue; }

    /** The songs with their own tempo: in a BPM division the ruler counts
     *  each one's bars from its own downbeat at its own tempo */
    void setSongTempos(const QList<ShowSongTempo> &songs);

    /** Every grid line in item pixels @p x0..@p x1 (the ruler's and the
     *  timeline's): @p fn(x, major, barLabel) where barLabel is 0 for a
     *  line without one. The show's division outside the songs, each
     *  song's own beats inside (in a BPM division). */
    void forEachGridLine(qreal x0, qreal x1,
                         const std::function<void(qreal, bool, int)> &fn) const;

    /** Pixels per millisecond at the current scale */
    double pxPerMs() const;

    int getHalfSecondWidth() const;
    float getTimeDivisionStep() const;

    /** Pixel distance between adjacent time-division bars (kept current for
     *  the timeline grid, not only computed at paint time). */
    float getTimeStep() const;

    /** How many division bars make up one labelled (major) bar. */
    int getTimeHit() const;

    void setWidth(int);
    void setHeight(int);

    /** The transport's cycle, drawn as a band across the ruler from @p x0
     *  to @p x1 (item pixels): bright while on, dim while off; none when
     *  @p x1 <= @p x0. */
    void setCycleBand(qreal x0, qreal x1, bool on);

private:
    /** Recompute m_timeStep from the current type / BPM / scale. */
    void updateTimeStep();

signals:
    void itemClicked(QGraphicsSceneMouseEvent *);
    /** Shift-drag on the ruler: the cycle from @p x0 to @p x1 (item pixels). */
    void cycleDragged(qreal x0, qreal x1);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    /** Total width of the item */
    int m_width;
    /** Total height of the item */
    int m_height;
    /** Distance in pixels between the time division bars */
    float m_timeStep;
    /** Divisor of the time division hit bar (the highest bar) */
    char m_timeHit;
    /** Scale of the time division */
    int m_timeScale;
    /** When BPM mode is active, this holds the number of BPM to display */
    int m_BPMValue;
    /** The type of time division */
    Show::TimeDivision m_type;
    /** setSongTempos() */
    QList<ShowSongTempo> m_songs;
    /** The cycle band (setCycleBand) and a Shift-drag making one */
    qreal m_cycleX0 = 0;
    qreal m_cycleX1 = 0;
    bool m_cycleOn = false;
    bool m_cycleDragging = false;
    qreal m_dragFrom = 0;
    /** The band before a Shift-drag, put back when it was only a click */
    qreal m_beforeX0 = 0;
    qreal m_beforeX1 = 0;
    bool m_beforeOn = false;
};

/**
 *
 * Show Manager Cursor class. Cursor which marks the time position in a scene
 *
 */
class ShowCursorItem final : public QGraphicsItem
{
public:
    ShowCursorItem(int h);

    void setHeight(int height);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    void setTime(quint32 t);
    quint32 getTime() const;

    /** Tint the cursor when it is parked past the show end (reads as "complete"
     *  rather than a live playhead). */
    void setPastEnd(bool pastEnd);
private:
    int m_height;
    quint32 m_time;
    bool m_pastEnd = false;
};

/** @} */

#endif
