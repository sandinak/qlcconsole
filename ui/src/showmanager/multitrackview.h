/*
  Q Light Controller Plus
  multitrackview.h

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

#ifndef MULTITRACKVIEW_H
#define MULTITRACKVIEW_H

#include <QGraphicsItem>
#include <QStringList>
#include <functional>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QSlider>
#include <QWidget>
#include <QMap>
#include <QColor>
#include <QFontMetricsF>
#include <climits>

#include "rgbmatrixitem.h"
#include "collectionitem.h"
#include "sceneitem.h"
#include "sequenceitem.h"
#include "headeritems.h"
#include "trackitem.h"
#include "audioitem.h"
#include "efxitem.h"
#include "videoitem.h"
#include "collection.h"
#include "chaser.h"
#include "track.h"

/** @addtogroup ui_shows
 * @{
 */

class QTimer;
class QMenu;
class QMimeData;
class QGraphicsProxyWidget;
class QRubberBand;

class MultiTrackView final : public QGraphicsView
{
    Q_OBJECT

public:
    MultiTrackView(QWidget *parent = 0);
    ~MultiTrackView();

    /** Update tracks horizontal dividers when the view changes */
    void updateTracksDividers();

    /** Set the multitrack view size in pixels */
    void setViewSize(int width, int height);

    /** Provide the section markers (start ms -> ShowMarker) to render. */
    void setMarkers(const QMap<quint32, ShowMarker> &markers);

    /** Push the show's configured length (0 = auto/fit-content) so the draggable
     *  end handle, past-end shading and content-past-end warning render. */
    void setConfiguredLength(quint32 ms);

    /** Start-key of the marker region under the given scene X, else UINT_MAX. */
    quint32 markerAt(qreal sceneX) const;

    /** Where one marker's icon and name sit in the marker lane (scene
     *  coordinates). The name is the whole label when it fits before the
     *  next marker, shortened with … when only part fits, and empty (hover
     *  shows it) when there is no room: names never overlap. */
    struct MarkerLabel
    {
        quint32 key;        ///< the marker's start (ms)
        QRectF icon;        ///< its flag (or Stop Here sign); empty when scrolled off
        QRectF label;       ///< the name's box; empty when the name is hidden
        QString text;       ///< what is drawn there (may end in …)
        bool full;          ///< the whole name is drawn
    };
    /** The lane's markers laid out at the current zoom; @p clampLeft is the
     *  scene x the frozen track-header column ends at. */
    QList<MarkerLabel> markerLabels(const QMap<quint32, ShowMarker> &markers,
                                    const QFontMetricsF &fm, qreal clampLeft) const;
    /** A marker's hover text: its name, its start and end time */
    QString markerToolTip(quint32 key) const;
    /** Start-key of the marker under the pointer in the lane (or on the
     *  ruler near one whose name is hidden), else UINT_MAX */
    quint32 hoveredMarker() const { return m_markerHoverKey; }

    /** Auto calculation of view size based on items */
    void updateViewSize();

    /*********************************************************************
     * Contents
     *********************************************************************/

    /** Update the multitrack view with the scene elements */
    void resetView();

    /** Add a new track to the view */
    void addTrack(Track *track);

    /** Add a new sequence item to the given track */
    void addSequence(Chaser *chaser, Track *track = NULL, ShowFunction *sf = NULL);

    /** Add a new audio item to the given track */
    void addAudio(Audio *audio, Track *track = NULL, ShowFunction *sf = NULL);

    /** Add a new RGB Matrix item to the given track */
    void addRGBMatrix(RGBMatrix *rgbm, Track *track = NULL, ShowFunction *sf = NULL);

    /** Add a new Collection item to the given track */
    void addCollection(Collection *collection, Track *track = NULL, ShowFunction *sf = NULL);

    /** Place a bare Scene on a track as a simple timed clip. */
    void addScene(Scene *scene, Track *track = NULL, ShowFunction *sf = NULL);

    /** Add a new EFX item to the given track */
    void addEFX(EFX *efx, Track *track = NULL, ShowFunction *sf = NULL);

    /** Add a new video item to the given track */
    void addVideo(Video *video, Track *track = NULL, ShowFunction *sf = NULL);

    /** Delete the currently selected item */
    quint32 deleteSelectedItem();

    /** Delete a specific ShowFuntion and related ShowItem from the
     *  given track */
    void deleteShowItem(Track *track, ShowFunction *sf);

    /** Accept audio/video files dragged from the desktop (filesDropped).
     *  Off by default: a host that doesn't handle filesDropped must not
     *  accept a drop it would silently ignore. */
    void setAcceptFileDrops(bool accept) { m_acceptFileDrops = accept; }
    bool acceptsFileDrops() const { return m_acceptFileDrops; }

    /** Lengths (ms) of the files being dragged over, once known; the drop
     *  ghost shows them end to end, else a marker. */
    void setDropGhostLengths(const QList<quint32> &lengthsMs);

    /** What a drop at viewport position @p pos would do: the snapped time
     *  and the track row (NULL = a new track). False: not on the timeline. */
    bool dropTarget(const QPoint &pos, quint32 *timeMs, Track **track) const;

    /** Hook that fills the right-click menus of the sidebar (blank space:
     *  track and item NULL; a track header: track set; an item: item set). */
    typedef std::function<void(QMenu *, Track *, ShowItem *)> MenuHook;
    void setContextMenuHook(const MenuHook &hook) { m_menuHook = hook; }
    void fillContextMenu(QMenu *menu, Track *track, ShowItem *item) const
    { if (m_menuHook) m_menuHook(menu, track, item); }
    bool hasContextMenuHook() const { return bool(m_menuHook); }
    /** The menu of the blank part of the track-header column. */
    void buildBlankSidebarMenu(QMenu *menu);
    TrackItem *trackItemFor(Track *track) const;
    /** The view a graphics item sits in. */
    static MultiTrackView *viewOf(const QGraphicsItem *item);

    /** Master read-only gate for the whole timeline (e.g. the show lock). */
    void setEditable(bool editable);
    bool isEditable() const { return m_editable; }

    /** Compact mode: size the scene to the actual track count (min 1) instead
     *  of the fixed 600px / 6-row minimum. Keeps the embedded editor from
     *  rendering unused rows and showing a scrollbar for an empty show. The
     *  full Show Manager tab leaves this off (its roomy empty canvas). */
    void setCompact(bool compact);

    /** Big centred hint drawn over the empty canvas (no show / no tracks).
     *  Empty string clears it. */
    void setEmptyMessage(const QString &msg);

    /** Recompute per-item editability from the master gate + per-track locks. */
    void updateItemsEditability();

    /** Set the given track to active state */
    void activateTrack(Track *track);

    /** Move an existing item onto another track (reassigns its ShowFunction
     *  and resolves overlaps on the destination). */
    void moveItemToTrack(ShowItem *item, Track *dest);

    /** get the selected Show item. If none, returns NULL */
    ShowItem *getSelectedItem() const;

    /** All currently-selected Show items (multi-select via Shift-click or
     *  rubber-band). */
    QList<ShowItem *> selectedItems() const;
    /** Every item on the timeline */
    QList<ShowItem *> getItems() const { return m_items; }

    /** DAW-style push: after an item is added/moved/resized, remove any
     *  overlaps on its track by butting the anchor after earlier items and
     *  rippling later items to the right. @param sf identifies the anchor. */
    void resolveCollisions(Track *track, ShowFunction *sf);

private:
    /** Core collision resolver, anchored on the given item. */
    void resolveTrackCollisions(int trackIndex, ShowItem *anchor);

    /** Retrieve the index of the given Track.
     *  If trk is NULL, this function returns the currently
     *  selected track.
     */
    int getTrackIndex(Track *trk) const;

    void setItemCommonProperties(ShowItem *item, ShowFunction *func, int trackNum);

    /*********************************************************************
     * Header
     *********************************************************************/
public:
    /** Set the type of header. Can be Time (seconds) or BPM,
     *  in various forms (4/4, 3/4) */
    void setHeaderType(Show::TimeDivision type);

    Show::TimeDivision getHeaderType() const;

    /** When BPM is selected, this function can set a precise
     *  value of time division */
    void setBPMValue(int value);

    void setSnapToGrid(bool enable);
    bool snapToGrid() const { return m_snapToGrid; }

    /** What snapping puts items on (with Snap to grid on): a bar, a beat,
     *  half or a quarter of one, of the tempo where the item lands */
    enum SnapDivision { SnapBar = 0, SnapBeat, SnapHalf, SnapQuarter };
    void setSnapDivision(SnapDivision division);
    SnapDivision snapDivision() const { return m_snapDivision; }

    /** The beat grid at @p ms: a beat's length and where beat 0 falls (ms),
     *  and the beats in a bar. Inside a song with its own tempo (in a BPM
     *  division) the song's, else the show's division (Time: a beat is
     *  the ruler's half second mark at this zoom, a bar the labelled one). */
    void beatGridAt(quint32 ms, double *beatMs, double *originMs, int *beatsPerBar) const;

    /** @p ms on the nearest line of the snap division there (whatever the
     *  toggle and Shift) */
    quint32 snapToDivision(quint32 ms) const;

    /** Shift held down: an edit is not snapped (Shift-drag, Shift-click) */
    static bool snapBypassed();

    /** The songs with their own tempo, from the audio items on the
     *  timeline (ShowFunction::hasTempo); the ruler and grid follow them */
    void refreshSongTempos();
    const QList<ShowSongTempo> &songTempos() const { return m_songTempos; }

    /*********************************************************************
     * Cursor
     *********************************************************************/
public:
    /** Move cursor to a given time (immediate). */
    void moveCursor(quint32 timePos);
    /** The time scale by @p steps (+ zooms in): a board's Shift + jog. */
    void stepZoom(int steps);

    /** Smooth-follow target for the playhead: a local 60Hz animator eases the
     *  cursor toward this, decoupled from the (bursty, cross-thread) engine
     *  updates, so the motion stays smooth with a touch of lag. */
    void setPlayheadTarget(quint32 timePos);
    /** Zoom in (steps > 0) or out, the time at that viewport x staying put. */
    void zoomAt(int steps, int anchorViewportX);
    /** ⌘← / ⌘→: zoomAt() about the playhead (or the middle if it is off screen). */
    void zoomKey(int steps);
    /** Centred follow on again (a play, a locate): see moveCursor(). */
    void resumeFollow();
    /** Whether the timeline scrolls to keep the playhead centred. */
    bool isFollowing() const { return m_followPlayhead; }

    /** Stop the smooth playhead animator (on playback stop). */
    void stopPlayhead();
    /** A locate (a board's seek, a marker jump): the playhead there at once,
     *  the animator's target and its eased place with it, so the next frame
     *  does not ease it back toward where the show was. */
    void locatePlayhead(quint32 timePos);

    /** Reset cursor to initial position */
    void rewindCursor();

    /** Get time in milliseconds of the current cursor position */
    quint32 getTimeFromCursor() const;
    /** The playhead's time to the ms where it was placed (a stop on a
     *  Stop Here marker), else the time its pixel reads. */
    quint32 cursorTime() const;

    /** Return position in pixel of a given time (in msec) */
    quint32 getPositionFromTime(quint32 time) const;

    /** Return the time (in msec) from a given X position */
    quint32 getTimeFromPosition(qreal pos) const;

    /** The transport's cycle band on the ruler (docs/design/TIMELINE_TRANSPORT.md):
     *  @p startMs to @p endMs, bright while @p on. endMs <= startMs: none. */
    void setCycleRange(bool on, quint32 startMs, quint32 endMs);

    /** End (ms) of the last placed item — the auto length. */
    quint32 contentEndMs() const;
    /** The show's effective end: the configured length if set, else content end. */
    quint32 effectiveEndMs() const;

    /** Snap an absolute time (ms) to the nearest grid line, section marker edge
     *  or the playhead within a small pixel threshold. Honours the Snap-to-grid
     *  toggle (returns @p timeMs unchanged when snapping is off). Used by cue
     *  editing on a chase block. */
    quint32 snapTimeMs(quint32 timeMs) const;

    /** @p timeMs moved onto the closest section marker edge within a small
     *  pixel zone (about 8 px at the current zoom), else unchanged. Doesn't
     *  depend on the Snap-to-grid toggle. The one place that reads section starts for
     *  snapping; section anchors (Q198) can replace it. @p snapped tells whether it moved. */
    quint32 snapToMarker(quint32 timeMs, bool *snapped = NULL) const;

    /** The show length (ms) an end-handle drag to @p scenePos maps to — absolute
     *  for an on-screen grab, relative-to-anchor for the off-screen edge chip. */
    quint32 computeEndDragValue(const QPointF &scenePos) const;
    /** Grow the scene so a handle at @p ms (plus headroom) stays on the canvas. */
    void ensureSceneWidthForDrag(quint32 ms);
    /** Arm/disarm edge auto-scroll from the current drag point (viewport px). */
    void updateDragAutoScroll(const QPoint &viewportPos);

private:
    /** setCycleRange(), kept to redraw the band after a zoom */
    bool m_cycleOn = false;
    quint32 m_cycleStart = 0;
    quint32 m_cycleEnd = 0;
    /** The band from the kept range at the current zoom */
    void placeCycleBand();

    QGraphicsScene *m_scene;
    QSlider *m_timeSlider;
    QGraphicsProxyWidget *m_sliderProxy = nullptr; //!< zoom slider in the frozen corner
    ShowHeaderItem *m_header;
    ShowCursorItem *m_cursor;
    QGraphicsItem * m_vdivider;
    QList <QGraphicsItem *> m_hdividers;
    QList <TrackItem *> m_tracks;
    QList <ShowItem *>m_items;
    bool m_snapToGrid;
    SnapDivision m_snapDivision = SnapBeat;
    QList<ShowSongTempo> m_songTempos;
    /** Master editable gate (false = timeline read-only) */
    bool m_editable;
    /** Size to actual track count instead of the 600px/6-row minimum. */
    bool m_compact = false;
    bool m_acceptFileDrops = false;
    QList<quint32> m_ghostLengths;
    quint32 m_ghostStart = 0;
    int m_ghostRow = -1;
    bool m_ghostOn = false;
    MenuHook m_menuHook;
    bool urlsAcceptable(const QMimeData *md) const;
    QString m_emptyMessage;    // centred hint when the canvas has no content

    QRubberBand *m_rubberBand; // marquee selection in the tracks area
    QPoint m_rubberOrigin;     // viewport-space press point for the marquee
    bool m_rubberActive;       // a marquee drag is in progress
    /** Section markers: start (ms) -> ShowMarker */
    QMap<quint32, ShowMarker> m_markers;

    /** Show length (Logic-style end handle): configured length in ms, 0 = auto
     *  (the handle rides the content end). Drag state while grabbing it. */
    quint32 m_configuredLength;
    bool    m_endDrag;
    quint32 m_endDragValue;
    /** When the end handle is grabbed via its OFF-SCREEN edge chip we drag it
     *  RELATIVE to where it was (the chip is pinned to the viewport edge, so an
     *  absolute position→time map would jump the length). Anchors for that. */
    bool    m_endDragEdge;
    quint32 m_endDragAnchorMs;
    qreal   m_endDragAnchorX;
    /** Auto-scroll while an end-handle drag is held near a horizontal edge, so
     *  the show can be extended past the viewport without repeated manual
     *  scrolling. Direction: -1 left, 0 none, +1 right. Pos = last drag point. */
    QTimer *m_dragScrollTimer;
    int     m_dragScrollDir;
    QPoint  m_dragScrollPos;

    /** Smooth playhead animator (main-thread, decoupled from engine updates) */
    QTimer *m_playheadTimer;
    double m_playheadDisplay;
    quint32 m_playheadTarget;
    int m_playheadIdleFrames;
    int m_wheelZoom = 0;        ///< wheel delta not yet worth a zoom step
    qreal m_pinch = 0;          ///< pinch not yet worth a zoom step
    bool m_followPlayhead;      ///< scroll to keep the playhead centred; a hand scroll turns it off
    bool m_followScrolling;     ///< our own scrollbar write, not the hand

    /** Marker drag state (in the lane): 0=none 1=move 2=resizeLeft 3=resizeRight */
    int m_markerDragMode;
    quint32 m_markerOrigStart; // original start key when the drag began
    quint32 m_dragStart;       // working start during drag
    quint32 m_dragEnd;         // working end during drag
    QString m_dragLabel;       // working label during drag
    QColor m_dragColor;        // working colour during drag
    qreal m_markerGrabDx;      // px between grab point and marker start (move)

    bool m_markerFollowEnabled = false;
    bool m_markerHoverCursor = false;   ///< the marker hand / arrow is showing
    quint32 m_markerHoverKey = UINT_MAX; ///< the marker the pointer is on (drawn lit)
    /** The font the marker names are drawn in */
    QFont markerFont() const;
    /** The marker the pointer at @p scenePos points at (the lane, or the
     *  ruler next to a marker whose name is not shown in full) */
    quint32 markerHoverAt(const QPointF &scenePos) const;
    void setMarkerHover(quint32 key);
    /** Locked (Operate): a press on something an edit would grab (a clip,
     *  a marker, the END handle), waiting to see if it becomes a drag */
    bool m_lockedPress = false;
    QPoint m_lockedPressPos;
    bool m_lockedHoverCursor = false;   ///< the forbidden cursor is showing
    /** Locked: is there something under @p viewPos an edit would grab? */
    bool lockedTargetAt(const QPoint &viewPos) const;
    /** A time dragged to on the marker lane: onto the snap division when
     *  Snap is on (Shift lets go), as the clips and the playhead do */
    quint32 snapMarkerTime(quint32 ms) const;
    /** The cursor a marker under @p scenePos asks for (ArrowCursor: none) */
    Qt::CursorShape markerCursorAt(const QPointF &scenePos) const;
    /** Inline marker rename state */
    QGraphicsProxyWidget *m_markerEditProxy;
    quint32 m_markerEditKey;

    /** The show's earliest audio clip, if there is one */
    AudioItem *firstAudioItem() const;
    /** Draw its waveform in the marker lane; false when there is none */
    bool paintLaneWaveform(QPainter *painter, const QRectF &rect, qreal leftX);

protected:
    /** Paints the time-division grid behind all items so the divisions are
     *  always visible (not only when snap-to-grid is enabled). */
    void drawBackground(QPainter *painter, const QRectF &rect) override;

    /** Paints the section-marker lane (labels + drop lines) over the tracks. */
    void drawForeground(QPainter *painter, const QRectF &rect) override;

    /** Freeze the track-header column at the viewport's left edge on scroll. */
    void scrollContentsBy(int dx, int dy) override;

    /** Accept functions dragged in from a function tree and drop them onto
     *  the track row / time position under the cursor. */
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    /** ⌫ (Delete on a Mac) or Delete with items selected: deleteSelectedRequested();
     *  ⌥← / ⌥→: markerStepRequested() */
    void keyPressEvent(QKeyEvent *event) override;
    /** ⌥← / ⌥→ are the timeline's while it has the focus (not a shortcut's
     *  elsewhere in the window, e.g. a scene editor's tab keys) */
    bool event(QEvent *event) override;

    /** Right-click on an empty part of the timeline to insert a function at
     *  that track row / time position. */
    void contextMenuEvent(QContextMenuEvent *event) override;

public slots:
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *event) override;
    bool viewportEvent(QEvent *event) override;

private:
    /** Keep the track-header column, the vertical divider and the zoom slider
     *  frozen at the viewport's left edge (called on scroll + layout change). */
    void pinLeftColumn();
public:
    /** Begin an inline (embedded line-edit) rename of a marker. */
    void startMarkerEdit(quint32 key);
    /** True while a marker's name is being typed in place */
    bool markerEditActive() const { return m_markerEditProxy != NULL; }
    /** Enter / focus-out commits the name, Esc leaves it as it was */
    void finishMarkerEdit(bool commit);
    /** Offer "Follow cue" in a marker's right-click menu (the Timeline tab
     *  handles it; the Workbench's embedded timeline does not) */
    void setMarkerFollowEnabled(bool on) { m_markerFollowEnabled = on; }
    /** The clip each marker could follow, one per Function: id -> name,
     *  in timeline order */
    QList<QPair<quint32, QString> > followableCues() const;
private slots:
    void slotDragAutoScroll();
    void slotMarkerEditCommitted();

protected slots:
    void slotHeaderClicked(QGraphicsSceneMouseEvent *event);
    void slotTimeScaleChanged(int val);
    void slotTrackClicked(TrackItem *track);
    void slotTrackDoubleClicked(TrackItem *track);
    void slotTrackSoloFlagChanged(TrackItem*, bool);
    void slotTrackMuteFlagChanged(TrackItem*, bool);
    void slotTrackLockFlagChanged(TrackItem*, bool);
    void slotViewScrolled(int);
    void slotScrollAction();

    void slotItemMoved(QGraphicsSceneMouseEvent *event, ShowItem *item);
    void slotItemResized(ShowItem *item, bool leftEdge);
    void slotAlignToCursor(ShowItem *item);
    void slotAnimatePlayhead();

signals:
    /** An edit (a drag, a drop, a marker's rename, an edit menu, Delete)
     *  met the Operate lock (setEditable(false)): once per attempt, so the
     *  screen can say why nothing happened */
    void editRefused();
    /** ⌫ or Delete with items selected (not while a name is being typed) */
    void deleteSelectedRequested();
    /** The songs' tempos changed (refreshSongTempos) */
    void songTemposChanged();
    /** An audio item's Song Tempo… was chosen */
    void songTempoRequested(AudioItem *item);
    /** An audio item's song has a silent lead-in of @p ms to skip */
    void silentLeadInFound(AudioItem *item, qint32 ms);

    /** A click on the ruler or the tracks put the playhead at @p ms: a
     *  running show seeks there and plays on (in Operate, or with the show
     *  locked, only with ⌥ in @p mods: ShowManager) */
    void playheadSought(quint32 ms, Qt::KeyboardModifiers mods);
    /** A drag on the ruler's cycle strip (or Shift-drag): the cycle from @p startMs to @p endMs. */
    void cycleRangeDragged(quint32 startMs, quint32 endMs);

    /** Files were dragged onto the timeline (first time they enter): the
     *  host may work out their lengths for the ghost. */
    void filesDragEntered(const QStringList &paths);
    /** Files were dropped: paths in name order, the snapped time, and the
     *  track under the drop (NULL: below the tracks, make a new track). */
    void filesDropped(const QStringList &paths, quint32 startTime, Track *track);

    /** A function was dragged from a tree and dropped on the timeline.
     *  @param funcID the dropped function id
     *  @param startTime start time (ms) computed from the drop x position
     *  @param track the track row under the drop, or NULL to make a new track */
    void functionDropped(quint32 funcID, quint32 startTime, Track *track);

    /** Emitted when the user asks (via right-click) to insert a function at a
     *  timeline position. @param track NULL to make a new track. */
    void addAtRequested(quint32 startTime, Track *track);

    /** Emitted when the user asks to create a new (empty) track. */
    void newTrackRequested();

    /** Section-marker CRUD requests (handled by the Show Manager). */
    void markerAddRequested(quint32 time);
    void markerEditRequested(quint32 time);
    void markerDeleteRequested(quint32 time);
    void markerColorRequested(quint32 time);
    void markerSetCueListRequested(quint32 time);
    /** Stop Here on the marker at @p time turned on or off (its right-click menu) */
    void markerStopHereRequested(quint32 time, bool on);
    /** A marker double-clicked: the playhead to its start */
    void markerJumpRequested(quint32 time);
    /** Follow cue ▸ @p functionId chosen on the marker at @p time */
    void markerFollowRequested(quint32 time, quint32 functionId);
    /** Unbind chosen on the marker at @p time */
    void markerUnfollowRequested(quint32 time);
    /** ⌥← (-1) / ⌥→ (+1): the playhead to the previous / next marker */
    void markerStepRequested(int dir);
    /** Inline rename committed: set the marker's label. */
    void markerRelabelRequested(quint32 time, QString label);
    /** A marker was dragged/resized: replace oldStart with [newStart,newEnd]. */
    void markerMovedRequested(quint32 oldStart, quint32 newStart, quint32 newEnd,
                              QString label, QColor color);

    /** The show end handle was dragged / menu-set. @p configuredMs is the new
     *  length (0 = fit-to-content/auto). Host writes Show::setConfiguredDuration. */
    void showLengthChangeRequested(quint32 configuredMs);
    /** End the show at an absolute SMPTE time (ms); the ShowManager offsets it by
     *  the show's timecode start to get the timeline length. */
    void showEndAtSmpteRequested(quint32 smpteMs);

    /** Emitted when an item is dragged below the last track: the caller should
     *  (after confirming) make a new track and move the item onto it. */
    void itemDroppedBelowTracks(ShowItem *item);

    void showItemMoved(ShowItem *item, quint32 time, bool moved);
    /** An item's word for the status line (a cue-list clip's edit). */
    void itemSaid(const QString &text);
    void viewClicked(QMouseEvent * e);
    void timeChanged(quint32 msec);
    void trackClicked(Track *track);
    void trackDoubleClicked(Track *track);
    void trackMoved(Track *, int);
    void trackDelete(Track *);
    void trackModified();
    /** A track's name was edited in place */
    void trackRenamed(Track *track);
    void trackColorChangeRequested(Track *);
    void trackIntensityChanged(Track *, qreal);
};

/** @} */

#endif
