/*
  Q Light Controller Plus
  trackitem.h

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

#ifndef TRACKITEM_H
#define TRACKITEM_H

#include <QGraphicsItem>
#include <QObject>
#include <QAction>
#include <QFont>

#include "track.h"

class QGraphicsProxyWidget;

#define TRACK_HEIGHT        80
#define TRACK_WIDTH         150

/** @addtogroup ui_functions
 * @{
 */

/**
 *
 * Track class. Clickable item which reprensents a Show Manager track
 * and informs the view the track properties change
 *
 */

class QMenu;
class TrackItem final : public QObject, public QGraphicsItem
{
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)

public:
    TrackItem(Track *track, int number);

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    /** Return pointer to the Track class associated to this item */
    Track *getTrack() const;

    /** Return the track number */
    int getTrackNumber() const;

    /** Set the track name */
    void setName(QString name);

    /** Enable/disable active state which highlights the left bar */
    void setActive(bool flag);

    /** Return if this track is active or not */
    bool isActive() const;

    /** Set mute and solo flags on/off */
    void setFlags(bool solo, bool mute);

    /** Return the mute state of the item */
    bool isMute() const;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *) override;

public:
    /** Begin editing the track name inline (embedded line edit over the title). */
    void startInlineRename();

    /** Fill @p menu with this track's right-click entries (exec'd by
     *  contextMenuEvent; split out so it can be inspected). */
    void buildContextMenu(QMenu *menu);
    bool isSolo() const { return m_isSolo; }
    bool isLockedFlag() const { return m_isLocked; }
    /** Same as clicking the header's M / S / L buttons. */
    void toggleMute();
    void toggleSolo();
    void toggleLock();

    /** The track holds a video or audio clip: its header shows the play
     *  mode picker (Build / Train / Operate, board Q444 B) */
    void setHasMedia(bool has);
    bool hasMedia() const { return m_hasMedia; }
    /** The picker's place on the header */
    QRectF playModeRegion() const { return m_modeRegion; }
    /** Set the track's play mode, as the picker does: saved with the show,
     *  and a clip playing now goes where the mode says */
    void setPlayMode(Track::PlayMode mode);
    /** The picker's menu: Build, Train, Operate (checkable, one checked) */
    void fillPlayModeMenu(QMenu *menu);
    /** What a mode does, in a line (the picker's tooltips) */
    static QString playModeTip(Track::PlayMode mode);
    /** The picker's tooltip: what each of the three modes does */
    static QString playModePickerTip();
    /** Its short label on the header */
    static QString playModeLabel(Track::PlayMode mode);

protected:
    void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;

protected slots:
    void slotTrackChanged(quint32 id);
    void slotMoveUpClicked();
    void slotMoveDownClicked();
    void slotChangeNameClicked();
    void slotDeleteTrackClicked();
    void slotNewTrackClicked();
    void slotRenameCommitted();
    void slotColorClicked();

signals:
    void itemClicked(TrackItem *);
    void itemDoubleClicked(TrackItem *);
    void itemRenamed(Track *);
    void itemSoloFlagChanged(TrackItem *, bool);
    void itemMuteFlagChanged(TrackItem *, bool);
    void itemMoveUpDown(Track *, int);
    void itemRequestDelete(Track *);
    void itemRequestNewTrack();
    void itemLockChanged(TrackItem *, bool locked);
    void itemColorChangeRequested(Track *);
    /** A per-track flag (solo-safe / hold-last / priority) changed via the menu. */
    void itemPropertiesChanged(Track *);
    /** The intensity submaster bar was dragged (0..1). */
    void itemIntensityChanged(Track *, qreal);

private:
    QString m_name;
    int m_number;
    QFont m_font;
    QFont m_btnFont;
    bool m_isActive;
    Track *m_track;
    QRectF *m_muteRegion;
    bool m_isMute;
    QRectF *m_soloRegion;
    bool m_isSolo;
    QRectF *m_lockRegion;
    bool m_isLocked;
    /** Draggable intensity-submaster bar region + drag state. */
    QRectF *m_intensityRegion;
    bool m_intensityDrag;
    bool m_hasMedia = false;
    QRectF m_modeRegion;

public:
    ~TrackItem() override;

    QAction *m_moveUp;
    QAction *m_moveDown;
    QAction *m_changeName;
    QAction *m_delete;
    QAction *m_newTrack;
    QAction *m_color;

    /** Inline name editor (embedded QLineEdit while renaming) */
    QGraphicsProxyWidget *m_nameProxy;
    /** True while the inline name editor is open (hide the painted name) */
    bool m_editing;

    /** Drag-to-reorder state (vertical drag on the track header). */
    qreal m_pressSceneY;
    qreal m_baseY;         // the item's resting y at press time
    bool  m_dragging;      // a reorder drag is in progress
    bool  m_onButtonRow;   // press landed on a solo/mute/lock button (no drag)
};

/** @} */

#endif
