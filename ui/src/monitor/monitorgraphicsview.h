/*
  Q Light Controller Plus
  monitorgraphicsview.cpp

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

#ifndef MONITORGRAPHICSVIEW_H
#define MONITORGRAPHICSVIEW_H

#include <climits>
#include <QElapsedTimer>
#include "monitorproperties.h"
#include "plotstack.h"
#include "showtreecontroller.h"
#include "../qlcui_export.h"
#include <QPointer>
#include <QGraphicsView>
#include <QTimer>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <functional>
#include <QHash>
#include <QPainterPath>
#include <QList>
#include <QSet>
#include <QVector3D>

#include "fixture.h"
#include "scenery.h"
#include "function.h"
#include "structureduplicate.h"
#include "stagetarget.h"
#include "truss.h"
#include "shapehandles.h"
#include "pickmark.h"

class ContextMenu;
class StageTarget;
class MonitorFixtureItem;
class TrussItem;
class PlatformItem;
class PipeItem;
class StandItem;
class SceneryItem;
class TowerItem;
class PowerSourceItem;
class NetworkNodeItem;
class NetworkReceiverItem;
class NetworkRunItem;
class QTimer;
class TargetItem;
class QMenu;
class MonitorImageItem;
class FreeStringHandles;
struct StringAnchor;
class Doc;
namespace ContextMenus { struct RigPlace; }

/** \addtogroup ui_mon DMX Monitor
 * @{
 */

class QLC_UI_EXPORT MonitorGraphicsView final : public QGraphicsView
{
    Q_OBJECT

public:
    MonitorGraphicsView(Doc *doc, QWidget *parent = 0);
    ~MonitorGraphicsView();

    /** Read-only point-of-view for the 2D projection. Top is the fully-editable
     *  default; Front and Side are elevation views (display only). */
    enum ViewPOV { PovTop = 0, PovFront = 1, PovSide = 2 };

    /** Set the current point of view and rebuild the projection. */
    void setViewPOV(ViewPOV pov);

    /** Current point of view. */
    ViewPOV viewPOV() const { return m_pov; }

    /** True when the view is an elevation (Front/Side) — editing is disabled. */
    bool isElevation() const { return m_pov != PovTop; }

    /** Turn the plot in 90-degree steps (0..3, clockwise). A VIEW transform
     *  only: scene coordinates -- and so everything in the workspace -- are
     *  untouched, and Qt maps mouse events through the inverse so dragging and
     *  hit-testing keep working. Quarter turns preserve handedness, so a
     *  rotated plan still tells the truth about stage left/right. */
    void setViewRotation(int quarterTurns);
    void applyViewRotation();
    /** The saved plot turn (0..3). Drawn only in the plan (PovTop). */
    int  viewRotation() const { return m_savedRotation; }
    /** The turn actually on screen: the saved one in the plan, else 0. */
    int  effectiveViewRotation() const { return m_viewRotation; }

    /** The uniform zoom, independent of the rotation. Use this rather than
     *  transform().m11(), which stops being the scale once the view is turned. */
    double viewScale() const;

    /** Stage-direction labels (upstage/downstage/stage left/right) around the
     *  edge of the plot. On by default; the Rulers-style toggles can turn them
     *  off for a clean plot. */
    bool orientationLabelsVisible() const { return m_showOrientationLabels; }
    void setOrientationLabelsVisible(bool on)
    { m_showOrientationLabels = on; viewport()->update(); }

    /** True if @p t is a bar we allow the user to DRAG in the current elevation
     *  view (WYSIWYG placement). Scope: a tower crossbar (Across) shown broadside
     *  in the Front view → drag = height (Along) + horizontal (cross-shift). */
    bool elevationBarDraggable(const class Truss *t) const;

    /** True if the truss-bound fixture @p fid can be dragged in the current
     *  elevation view — it slides ALONG its truss/bar (Front view only). */
    bool elevationFixtureDraggable(quint32 fid) const;

    /** The truss a fixture is currently over, judged on screen, or nullptr.
     *
     *  Screen space on purpose: it works in every view without knowing which
     *  plane the view represents, because the truss item's own transform
     *  already carries the projection. Distance is measured perpendicular to
     *  the truss's drawn run (radially for a tower), against the same
     *  two-widths threshold the detach rule uses -- so "far enough to detach"
     *  and "close enough to attach" are the same line seen from either side,
     *  and a fixture can never be in both states at once. */
    /* Attach and detach use different radii ON PURPOSE (hysteresis): to
       attach you must drop essentially ON the bar (1 width); once bound you
       are not lost until you pull clearly away (2 widths). The band between
       is where a fixture can live NEAR a truss without the drop grabbing it
       -- without a gap, "close to but not on" was unrepresentable. forAttach
       also skips LOCKED trusses: locking a structure means "do not change
       it", and hanging a new light on it changes it; bound fixtures on a
       locked truss stay bound (the detach test never skips). */
    class TrussItem *trussUnderFixture(class MonitorFixtureItem *mfi,
                                       float widths = 2.0f,
                                       bool forAttach = false) const;

    /** Bind @p fid to @p trussItem, taking its along-position from where it
     *  was dropped. */
    /** A free fixture dropped in Front or Side: keep it where it landed
     *  (the axis not on screen as it was). */
    void persistElevationDrop(quint32 fid, MonitorFixtureItem *item);
    void attachFixtureToTrussAt(quint32 fid, class TrussItem *trussItem,
                                class MonitorFixtureItem *mfi);

    /** Same idea as trussUnderFixture(), for a Pipe (boom or crossbar) --
     *  the main plot's own attach path for one, which previously did not
     *  exist at all (only the context-menu "Mount on > Boom" action or
     *  dropping on the Stand's own Structure Studio canvas could mount a
     *  fixture on a boom). */
    class PipeItem *pipeUnderFixture(class MonitorFixtureItem *mfi,
                                     float widths = 2.0f,
                                     bool forAttach = false) const;

    /** "Stage view": hide everything except the scenic/structural features
     *  (trusses, platforms, images) so the bare stage can be seen. Fixtures,
     *  targets and power sources are hidden while on. */
    void setStageFeaturesOnly(bool on);
    bool stageFeaturesOnly() const { return m_stageOnly; }

    /** Set the graphics view size in monitor units */
    void setGridSize(QSizeF size);

    /** Get the grid size in monitor units */
    QSize gridSize() const { return m_gridSize; }

    /** The stage grid as laid out for the current point of view, in scene
     *  coordinates (unrotated). The printed plot frames this. */
    QRectF gridSceneRect() const
    { return QRectF(m_xOffset, m_yOffset, m_gridExtent.width() * m_cellPixels,
                    m_gridExtent.height() * m_cellPixels); }
    /** Scene units per millimetre of stage, for the printed scale bar. */
    double sceneUnitsPerMm() const
    { return m_unitValue > 0 ? double(m_cellPixels) / double(m_unitValue) : 0.0; }
    /** Every fixture on the plot, by fixture id. */
    const QHash<quint32, MonitorFixtureItem *> &fixtureItems() const { return m_fixtures; }

    /** A fixture's values changed while a cue plays: its item takes them at
     *  the plot's live pace instead of at every output frame. The first
     *  change after a quiet spell is drawn at once; the ones after it wait
     *  for the next live frame, at most every kLivePaceMs, longer when a
     *  frame of the plot costs more to paint (twice its paint time): the
     *  plot never takes more than about half the GUI thread. On CoupDeGras
     *  a pixel cue with the plot in front spent 73% of the GUI thread
     *  painting it at 50 frames a second (2026-12-17). */
    void paceValues(MonitorFixtureItem *item);
    static constexpr int kLivePaceMs = 40;
    /** The interval between live frames now (ms) */
    int livePaceMs() const;

    /** Set the number of sub-divisions drawn inside each grid cell */
    void setGridSubdivisions(int subdivisions);

    /** Show/hide the grid lines (the cell geometry is still computed, so item
     *  positions are unaffected). */
    void setGridVisible(bool on);
    bool gridVisible() const { return m_gridVisible; }

    /** Show/hide the teal centre axes marking the stage centre — independent
     *  of the grid toggle above. */
    void setCenterLinesVisible(bool on);
    bool centerLinesVisible() const { return m_centerLinesVisible; }

    /** Redraw the stage reference marks (MonitorProperties::stageMarks():
     *  the centre mark and line, the curtain line, the number line) where
     *  the show has them. Top view only; labelled, and in no one's way. */
    void updateStageMarks();
    /** Show or hide a stage piece (its eye, its menu's Shown): one undo
     *  step. Without a step of its own, undoing an earlier rig edit put the
     *  whole rig back as it was then and quietly hid the line again. */
    void showStagePiece(int piece, bool on);
    /** A stage piece's name as menus write it: "Curtain Line". */
    static QString stagePieceMenuName(int piece);
    /** Fill @p menu with the lines any stage has, each ticked when shown:
     *  Show > Stage Lines, on the plot and on the Rig Overview. */
    void addStageLineActions(QMenu *menu);
    /** The stage piece the plot has selected (MonitorProperties::StagePiece),
     *  or -1. */
    int selectedStagePiece() const;
    /** The plot's item for a stage piece (tests, the Layers list). */
    class StagePieceItem *stagePieceItem(int piece) const { return m_stagePieceItems.value(piece, nullptr); }
    /** The stage marks' full centre line is shown where the teal centre
     *  cross's up-and-down arm would be (Top view): that arm is not drawn. */
    bool centreLineReplacesCross() const;

    /** Get the current number of grid sub-divisions */
    int gridSubdivisions() const { return m_gridSubdivisions; }

    /** Lock/unlock the layout. When locked fixtures cannot be moved
     *  but can still be selected (rubber-band selection surface) */
    void setLayoutLocked(bool locked);

    /** Return true if the layout is currently locked */
    bool layoutLocked() const { return m_layoutLocked; }

    /** "Targets stay adjustable" (Q183): while the plot is locked, aim targets
     *  may still be dragged. Off by default: a locked plot moves nothing. */
    void setTargetsAdjustableWhenLocked(bool on);
    bool targetsAdjustableWhenLocked() const { return m_targetsAdjustableWhenLocked; }

    /** Hold @p gi for its layer's lock: drawn faded, click-through on the plot
     *  (no mouse buttons) but still selectable, so the Layers tree reaches it. */
    static void applyLayerLock(QGraphicsItem *gi, bool layerLocked);

    /** Set the snap-to-grid level (0 = off, 1 = full, 2 = 1/2, 4 = 1/4) */
    void setSnapDivisions(int divisions);

    /** Get the current snap-to-grid level */
    int snapDivisions() const { return m_snapDivisions; }

    /** Set the measure unit to use */
    void setGridMetrics(float value);

    /** Get the currently selected fixture ID.
     *  Fixture::invalidId is returned if none is selected */
    quint32 selectedFixtureID();

    /** Return a list of the fixture IDs in the current view */
    QList <quint32> fixturesID() const;

    /** Retrieve the currently selected MonitorFixtureItem.
     *  Return NULL if none */
    MonitorFixtureItem *getSelectedItem();

    /** Return all selected MonitorFixtureItems (may be empty). */
    QList<MonitorFixtureItem *> selectedFixtureItems() const;

    /** Open the modal studio-group editor (frame origin/rotation + member
     *  local offsets) for @p groupId, refreshing the map live. */
    void openStudioGroupEditor(quint32 groupId);

    /** Edit Stage Group @p groupId in the Studio: Top, Front and Side
     *  (docs/design/FIXTURESTUDIO_DESIGN.md). The first time, it is given a
     *  frame and its lights their places in it, where they stand. */
    void openStudioGroupForGroup(quint32 groupId);

    /** Stamp a saved studio template (component) onto the current fixture
     *  selection: pick a .json, bind its roles to the selected fixtures in
     *  order, and drop a placed studio group. */
    void stampStudioTemplate();

    /** Open the browsable Studio Components library. Any component can be stamped
     *  onto the current fixture selection (bound to roles in order); also the place
     *  to rename/delete/import components. Works with no selection (browse only). */
    void browseStudioComponents();

    /** Return the MonitorFixtureItem for the given fixture ID, or nullptr if not in the view. */
    MonitorFixtureItem *fixtureItemForId(quint32 fxId) const;

    /** Clear the scene selection and select just this fixture. */
    void selectFixtureExclusive(quint32 fxId);

    /** Select exactly these fixtures and scroll the first into view. */
    void selectFixtures(const QList<quint32> &ids);

    /** Select every object on the plot that can be selected right now --
     *  visible, on an unlocked layer -- fixtures, structures, scenery, targets
     *  and all. Returns how many. (Cmd/Ctrl+A on the plot.) */
    int selectAllMapItems();

    /** Set the gel color of the fixture with the given ID */
    void setFixtureGelColor(quint32 id, QColor col);

    /** Set the rotation degrees of the fixture with the given ID */
    void setFixtureRotation(quint32 id, ushort degrees);

    /** Show/hide fixtures items labels */
    void showFixturesLabels(bool visible);

    /** Re-evaluate every fixture label from the global toggle AND its layer's
     *  labels flag. Call after a layer's labels toggle changes. */
    void refreshFixtureLabels();

    /** The extent (viewport pixels, unrounded) of what is selected --
     *  fixtures, structures, scenery -- or an invalid rect if nothing is. It
     *  is each item's own geometry (itemGeometryRect()), not its paint
     *  extent: a target's name and readout, a fixture's facing arrow and
     *  halo, a truss's grab padding are not on the stage, so they are not
     *  on the ruler either. The rulers band it. */
    QRectF selectionViewportRect() const;

    /** What @p item IS on the stage, in its own coordinates: a fixture's
     *  icon, a truss's or tower's footprint, a target's mark/area/line, a
     *  platform's deck... Falls back to boundingRect() for anything else.
     *  The one place an overlay asks "where is this thing?". */
    static QRectF itemGeometryRect(const QGraphicsItem *item);

    /** Scene -> viewport pixels, unrounded. mapFromScene() rounds to whole
     *  pixels (QPoint); every overlay that has to line up with the canvas
     *  (ruler ticks, the band, the cursor mark) maps through this instead. */
    QPointF sceneToViewport(const QPointF &scene) const
    { return viewportTransform().map(scene); }

    /** The Patch view on structure @p key ("truss:1") and its @p like ones,
     *  matched to it (PatchPlanner::matchLike()). */
    void patchOthersLike(const QString &key, const QStringList &like);

    /** "Duplicate Setup to...": the dialog on structure @p key; what it
     *  asks for is then done by duplicateStructureSetup(). */
    void duplicateSetupDialog(const QString &key);
    /** Copy the fixtures on structure @p key onto @p targets
     *  (engine/src/structureduplicate.h), as one undo step. A Teaching
     *  show asks first when the patch would change (declined: nothing is
     *  done). Returns whether anything was made. */
    bool duplicateStructureSetup(const QString &key, const QStringList &targets,
                                 const StructureDuplicate::Options &options);

    /** Return the gel color of the fixture with the given ID */
    QColor fixtureGelColor(quint32 id);

    /** Add a fixture to the current view */
    void addFixture(quint32 id, QPointF pos = QPointF(0, 0));

    /** Remove the fixture with the given ID from the view
     *  If no ID is specified, the currently selected
     *  fixture will be removed (if possible)
     */
    bool removeFixture(quint32 id = Fixture::invalidId());

    /** Remove all fixtures from the current view */
    void clearFixtures();

    /** Support function to convert a position in millimeters
     *  to a position in pixels */
    QPointF realPositionToPixels(qreal xpos, qreal ypos) const;

    /** Project a world point (millimetres, X=stage-right, Y=upstage, Z=height)
     *  to scene pixels for the current POV. Top: (X,Y); Front: (X,Z↑);
     *  Side: (Y,Z↑). In Top view this equals realPositionToPixels(x,y). */
    QPointF projectMm(qreal xMm, qreal yMm, qreal zMm) const;

    /** Inverse of realPositionToPixels — convert scene-pixel position to
     *  millimetres (same units as MonitorProperties fixture positions). */
    QPointF pixelsToRealPosition(qreal px, qreal py);

    /** Update the position and the scale of the fixture with
     *  the given ID
     */
    void updateFixture(quint32 id);

    /** Widen the scene rect to cover every item, never narrower than the
     *  viewport. A QGraphicsView cannot scroll past its scene rect, so without
     *  this anything placed off the grid is not merely off-screen but
     *  unreachable -- unselectable, undraggable, editable only in the file. */
    void growSceneRectToItems();

    /** Whether a fixture's item should be on screen right now.
     *
     *  ONE answer, because there were three: the layer refresh, item creation
     *  and the "Fixtures on the rig" toggle each decided it separately, and the
     *  two that did not know about the toggle put hidden fixtures straight back
     *  on the next refresh. */
    bool fixtureItemShouldBeVisible(quint32 fid) const;
    /** Whether hazard @p fid's ring and tag are drawn though its item is
     *  not (behind a structure's count, or fixtures not shown) */
    bool hazardMarkedWhileHidden(quint32 fid) const;

    /** Hide a structure's own fixtures when they bury it, and say how many.
     *
     *  A vertical truss seen from ABOVE is a small square, and the fixtures on
     *  it cover the thing you are trying to click; the same truss from the
     *  front is tall and they cover almost none of it. So the decision is per
     *  STRUCTURE, per VIEW, and all-or-nothing: measure what fraction of the
     *  structure its own fixtures cover on screen, and above the threshold
     *  replace them with a count. All-or-nothing matters -- deciding fixture by
     *  fixture would make them blink in and out as things move. Zoomed in is the
     *  exception (fixturesPickableAtZoom()): each light with a spot of its own to
     *  click is drawn, and the count is of the ones still hidden.
     *
     *  With "Fixtures on the rig" unchecked the badge always appears on any
     *  structure carrying fixtures, so the rig never silently loses them. */
    void refreshFixtureCountBadges();

    /** Fraction of @p kind / @p id covered on screen by its own fixtures, 0..1.
     *  Unioned, so overlapping fixtures are not counted twice. */
    double structureCoverageByItsFixtures(const QString &kind, quint32 id,
                                          QList<quint32> *fixturesOut = nullptr,
                                          double *stackFactorOut = nullptr,
                                          QRegion *clickableOut = nullptr) const;

    /** Fixtures whose stored position lies outside the stage grid.
     *
     *  Off the grid is not off by a little: it means the fixture is nowhere the
     *  plan normally shows, contributes nothing to the show, and -- because the
     *  rig view frames itself around every fixture -- silently shrinks the
     *  whole 3-D view around empty space. Worth being told about rather than
     *  discovering in an overview that looks inexplicably zoomed out. */
    QList<quint32> fixturesOffGrid() const;

    /** Recount off-grid fixtures and emit offGridFixturesChanged() if it moved.
     *
     *  Must be called AFTER a move is persisted, which is not always where the
     *  move happens: a plan drag emits fixtureMoved and it is
     *  Monitor::slotFixtureMoved() that writes the new position, so recounting
     *  inside the view's own drag handling reads the OLD one and the warning
     *  never clears. */
    void refreshOffGridTally();

    /** Reposition every riser-mounted fixture from its platform geometry. Call
     *  after a platform is moved/resized so its mounted fixtures follow. */
    void refreshRiserFixtures();

    /** Set a background image for the view */
    void setBackgroundImage(QString filename);

    /** Set a flat background color (pass an invalid QColor to clear). */
    void setBackgroundColor(const QColor &color);

    /** Retrieve the path to the background image currently set */
    QString backgroundImage() { return m_backgroundImage; }

    /** Re-sync every fixture item's "bound to truss" flag from its rig props.
     *  Call after a truss is removed so its ex-fixtures stop behaving as bound. */
    void refreshFixtureBindings();

    /** Re-derive every child-bar truss's origin from its parent, redraw the
     *  trusses, and reposition fixtures riding on the bars. Call after a truss
     *  moves/resizes so bars (and their fixtures) follow their parent. */
    void followParentTrusses();

    /** Rebuild the truss overlay items from MonitorProperties. */
    /** Rebuild every item class from the model at the current scale.
     *
     *  updateGrid()/setGridSize()/setGridMetrics() historically re-placed only
     *  the FIXTURES, so anything else on the stage -- trusses, platforms,
     *  targets, power sources, images -- kept the pixel positions it had at the
     *  old scale until something happened to rebuild it. Changing units left
     *  the stage visibly torn, and resizing the window "fixed" it only because
     *  a resize eventually rebuilds the lot. */
    void refreshAllItems();

    /** Drop any wheel/pinch zoom back to 1:1. */
    void resetViewZoom();

    void updateTrusses();
    /** The hangers on the plot, from the trusses and towers they hang off
     *  (updateTrusses() and updatePlatforms() call it). */
    void updateHangers();

    /** Rebuild the platform overlay items from MonitorProperties. */
    /** Where a piece of scenery is drawn: a curtain driven by a fixture
     *  where its channels put it, anything else as it stands. */
    Scenery::Pose sceneryPose(const Scenery *sc) const;
    /** Q350: its curtain held on stage while a cue is picked in Design
     *  (OutputRuleKeeper::heldForEdit()): drawn marked "held while editing" */
    bool sceneryHeldForEdit(const Scenery *sc) const;
    /** Redraw one piece of scenery where it now is (its curtain moved). */
    void refreshScenery(quint32 sceneryId);
    /** Its outline in the current point of view: one polygon per stretch it
     *  hangs in; @p flown says whether it is out of sight. */
    QList<QPolygonF> sceneryParts(const Scenery *sc, const Scenery::Pose &pose, bool *flown) const;

    void updatePlatforms();

    /** Rebuild the power-source markers from the power-distribution model. */
    void updatePowerSources();

    /** Power view: tint each source marker with its circuits' colours (key
     *  "sourceIdx:circuitIdx"). Empty map restores the plain markers. */
    void setPowerSourceColors(const QHash<QString, QColor> &circuitColors);

    /** Rebuild the network-node markers (and wireless receiver markers with
     *  their dashed links) from the network-topology model. */
    void updateNetworkNodes();

    /** Show/hide the cable runs (one polyline per port, in address order) --
     *  on while the Network overlay is selected. */
    void setNetworkRunsVisible(bool on);
    bool networkRunsVisible() const { return m_showNetworkRuns; }

    /** Rebuild the run polylines now / soon (debounced: fixtures moving fire it
     *  many times a second). No-ops while the runs are hidden. */
    void updateNetworkRuns();
    void scheduleNetworkRuns();

    /** Re-aim every transmitter->receiver link at where its ends are now.
     *  Cheap, and safe mid-event, unlike a full rebuild. */
    void updateNetworkLinks();

    /** Rebuild the placeable image items from MonitorProperties (only those on
     *  the plane matching the current POV are shown). */
    void updateImages();
    /** The no-light zones and the lasers' scan windows, drawn (ZoneItem). */
    void updateNoLightZones();
    /** The zone under a scene point, or UINT_MAX. */
    quint32 zoneAt(const QPointF &scenePos) const;
    /** The zone whose outline or centre handle is under @a scenePos (a drag
     *  takes hold there; the inside of a zone grabs nothing), else UINT_MAX. */
    quint32 zoneGrabAt(const QPointF &scenePos) const;
    /** The house areas (floors of the house off the deck's height), drawn
     *  under everything else on the plot (ZoneItem::House). */
    void updateHouseAreas();
    /** The house area under a scene point, or UINT_MAX. */
    quint32 houseAreaAt(const QPointF &scenePos) const;
    /** The house area whose outline or centre handle is under @a scenePos,
     *  else UINT_MAX. */
    quint32 houseAreaGrabAt(const QPointF &scenePos) const;

    /** Inverse of projectMm() for the CURRENT point of view.
     *
     *  A drag gives back two screen numbers; which two stage axes they mean
     *  depends entirely on which way the stage is being looked at, and the
     *  third axis is not represented on screen at all -- so it is passed in
     *  unchanged rather than invented. Without this, a drop was always read as
     *  a Top-view X/Y move while the redraw projected for the actual view, so
     *  in Front or Side the marker landed somewhere other than where it was
     *  dropped and looked like it had snapped back. */
    QVector3D unprojectMm(const QPointF &px, const QVector3D &currentMm) const;

    /** Height (metres) of the top surface of the tallest SOLID platform under
     *  this stage position, or 0 for bare floor.
     *
     *  A target is a point in the room that lights are aimed at, and a person
     *  standing on a riser is a metre higher than one on the deck -- so a
     *  target dropped over a riser belongs on top of it, not buried inside it.
     *  Only solid platforms count: a stackable step is something you put ON a
     *  deck, and treating it as ground would stack heights twice. */
    float floorHeightAt(float xMetres, float yMetres) const;

    /** Rebuild the target marker items from MonitorProperties. */
    /* Q_INVOKABLE so a TargetItem can ask for a rebuild by queued call after
       deleting itself -- tearing down the item from inside its own context
       menu handler is not survivable. */
    Q_INVOKABLE void updateTargets();
    /** A light moved or was remounted: a target that follows it (Follows =
     *  "Light --") is redrawn on it once the event loop next runs, however
     *  many lights moved. True when one follows it. Called for every
     *  MonitorProperties::fixturePositionChanged() and rigPropsChanged(). */
    bool updateTargetsOnLight(quint32 fixtureId);
    /** The blocking the Studio shows changed: targets redrawn where they
     *  stand in it. */
    void blockingChanged();
    /** A move is tried part way (a board, the Show Tree): the targets only. */
    void targetsPreviewed();
    /** Stack target readouts that would print over each other (screen px). */
    void stackTargetReadouts();
    /** The names of targets at one spot, one over the other. */
    void stackTargetNames();

    /** Delete every target item and aim line, without rebuilding: for when
     *  the StageTargets they point at are about to be deleted. */
    void dropTargetItems();

    /** Delete every item that borrows a stage structure -- trusses, risers
     *  and the apron's deck, pipes, stands, scenery, towers, hangers and
     *  targets -- without rebuilding: for when those structures are about to
     *  be deleted (a new or opened show, Doc::clearing()). Each item only
     *  points at its structure, so it must not outlive it: the view reads
     *  them (refreshItemLayerState(), boundingRect()) before updateView()
     *  rebuilds them (test matrix M1). */
    void dropStructureItems();

    /** Delete the item that borrows @p structure, which is about to be
     *  deleted (MonitorProperties::structureAboutToBeDeleted()). Whoever
     *  deletes it rebuilds the view after; until then the item is gone, not
     *  pointing at freed memory (test matrix M1). */
    void dropItemFor(QObject *structure);

    /** Reposition existing TargetItems in place from their StageTarget data
     *  (no recreate) — used when the joystick moves an aim target live so the
     *  marker tracks without the churn of updateTargets(). */
    void repositionTargetItems();

    /** Put a line target's item on its centre and give it its curve and
     *  handles in this view's projection -- in place, so it is safe from
     *  inside the item's own mouse handlers. */
    void refreshLineItem(TargetItem *item);
    /** Running scenes aiming at @p targetId re-aim (positions only). */
    void reaimScenesAimingAt(quint32 targetId);
    /** One undoable edit of a line's points: record it, re-centre, tell
     *  everything that aims at it. */
    void commitLineEdit(StageTarget *t, const QVector3D &posBefore,
                        const QVector<QVector3D> &pointsBefore);
    /** The handle drag in progress. */
    struct LineDrag
    {
        quint32 targetId = 0xFFFFFFFF;
        int index = -1;
        QVector3D posBefore;              ///< target position at the start
        QVector<QVector3D> pointsBefore;  ///< its points at the start
        QVector3D startWorld;             ///< the handle, metres
        QPointF startScene;
        quint32 blocking = 0;             ///< the set it edits (0: the line itself)
        StageTarget::Blocked blockedBefore;
    } m_lineDrag;

    /** Blocking (docs/design/BLOCKING.md): the targets in the blocking the
     *  Studio shows (BlockingView), a dashed ghost at its home for each one
     *  moved in it, and a drag that writes the set, not Default. */
    QList<QGraphicsItem *> m_blockingGhosts;
    void updateBlockingGhosts();
    /** A drag of targets, by what it is for (docs/design/BLOCKING.md, "Moves
     *  in a cue"): their homes; the open cue, while Record Moves in Cue is
     *  on; a set picked by hand; or nothing until the person says which,
     *  when the open cue already moves one of @p targets. */
    enum class DragFor { Home, Cue, Set, Ask };
    DragFor dragFor(const QList<quint32> &targets) const;
    /** Where each target was dropped, metres, in the blocking shown. */
    typedef QList<QPair<quint32, QVector3D>> TargetDrops;
    TargetDrops targetDrops(const QList<class TargetItem *> &moved, quint32 set) const;
    /** Move targets to where they were dropped: in set @p set, their homes
     *  there, or in cue @p cue. One undo step each. */
    void moveTargetsInBlocking(const TargetDrops &drops, quint32 set);
    void moveTargetHomes(const TargetDrops &drops);
    void recordTargetsInCue(const TargetDrops &drops, quint32 cue);
    /** Dropped while a follow spot had them somewhere else (they are drawn
     *  there): the hand has them now, and what is written is worked out from
     *  where the show has them. */
    void landDropped(const TargetDrops &drops);
    /** Run @p change on a set standing as the blocking shown does, and
     *  record what it changed in @p cue: one step, on the plot's undo and
     *  the Show Tree's. False when nothing changed. */
    bool recordInCue(quint32 cue, const std::function<void(quint32 set)> &change, const QString &label = QString());
    /** The Show Tree's last step, on the plot's undo too. */
    void pushTreeUndo();
    /** The cue in edit when the plot shows it (Design), else invalid. */
    quint32 shownCue() const;
    /** The open cue moves these: nothing is changed, and a menu at the drop
     *  asks for the home or the cue. */
    void askWhatDragIsFor(const TargetDrops &drops);
    void askWhatChangeIsFor(const QList<quint32> &ids, const std::function<void()> &home,
                            const std::function<void(quint32 cue)> &record);
    /** Change who holds props @p ids, or put them down, where dragFor()
     *  says: @p change is run on that blocking. */
    void changeHold(const QList<quint32> &ids, const std::function<void(quint32 set)> &change);
    QPointer<QMenu> m_moveAsk;
    /** Change line @p t's points in set @p set with @p edit; one undo step. */
    void editBlockedLine(StageTarget *t, quint32 set,
                         const std::function<QVector<QVector3D>(QVector<QVector3D>)> &edit);
    /** Record line @p t with @p points in cue @p cue. */
    void recordLineInCue(StageTarget *t, const QVector<QVector3D> &points, quint32 cue);
    /** The open cue moves line @p t and nothing is recording: its points
     *  stay, and a notice says why (once a drag). */
    bool refuseLineEdit(const StageTarget *t);
    quint32 m_lineRefused = 0xFFFFFFFF;

    /** Props someone holds (BLOCKING.md; monitorgraphicsview_heldprops.cpp):
     *  a staff or candle item drawn as itself, standing on the deck or in
     *  its holder's hand, hidden when not on stage in the blocking shown. */
    void decorateHandProp(class TargetItem *ti, StageTarget *t);
    /** A hand prop dropped on a person goes into their hand; dropped
     *  anywhere else it is put down there (its own place) -- in the
     *  blocking shown, one undo step. False when @p item is not a lone
     *  hand prop (the usual drop then runs). */
    bool dropHandProp(class TargetItem *item, const QList<class TargetItem *> &moved);
    /** Held By, Give Each a Prop, Lit By on a target's right-click. */
    void addHandPropItems(ContextMenu &cm, quint32 id);
    /** Not on Stage / Back on Stage in the blocking shown, and in Default
     *  Move in Blocking and Not on Stage in (BLOCKING.md, "Off the stage"). */
    void addOffStageItems(ContextMenu &cm, const QList<quint32> &targets);
    /** One undo step (TargetBlock): @p ids off stage in @p set, or back on. */
    bool setTargetsOffStage(const QList<quint32> &ids, quint32 set, bool off);
public:
    /** Record Moves in Cue on, with targets @p targets selected. False when
     *  there is no cue to record in. */
    bool startRecordingMoves(const QList<quint32> &targets);
    /** Switch the plot to blocking @p set and select target @p id there. */
    void moveTargetInBlocking(quint32 id, quint32 set);
    /** Whether any hand prop is held by someone (their items follow a move). */
    bool anyPropHeld() const;

    /** Rebuild the aim-line overlays for all selected TargetItems. */
    void updateAimLines();

    /** The follow spot at a glance: a ring on the subject it follows and a
     *  line from each of its heads, green while the stick moves it, amber
     *  while it holds, red with no stick to move it; nothing when it is off.
     *  Follows ProgrammerController::followSpotStatus(). */
    void updateFollowSpotOverlay();
    /** The overlay's items (a ring, a label, a line a head): for tests. */
    QList<QGraphicsItem *> followSpotOverlayItems() const { return m_followItems; }
    /** The blocking's "(home)" rings, links and labels: for tests. */
    QList<QGraphicsItem *> blockingGhostItems() const { return m_blockingGhosts; }
    /** Keep @p item -- a label on a backing, its text a child of it -- upright
     *  as a whole while the view is turned (refreshLabelRotations()). */
    static void keepUpright(QGraphicsItem *item);
    void clearFollowSpotOverlay();
    /** Keep the follow spot's label over its ring at the current zoom. */
    void refreshFollowSpotLabel();

    /** Rebuild the thin tether lines from a truss-bound fixture back to its
     *  anchor point on the truss centreline — shown only when the fixture is
     *  sitting off-centre (a cross offset) far enough that the binding isn't
     *  obvious from proximity alone. */
    void updateTrussAnchorLines();

    /** Recompute every item's visibility and movability from the three lock
     *  sources — the global layout lock, the item's own per-item lock, and its
     *  organizational layer's visible/locked state. Call after any layer change
     *  or global-lock toggle, and at the end of each item-rebuild path. */
    void refreshItemLayerState();

    /** Everything on the plot and in Plot Layers, "kind:id" ("group:3" for a
     *  group), as the list orders it: top first (PlotStack). */
    QStringList plotOrder() const;
    /** Draw what the list has on top on top, and so take its clicks -- in the
     *  Top view of a show whose list order draws. scheduleDrawOrder() does it
     *  once, soon, after whatever is changing the plot now. */
    void applyDrawOrder();
    void scheduleDrawOrder();
    /** Have an older show, drawn by kind until now, draw by its list,
     *  its layers in the order they were left. */
    void orderPlotByList();

    /** Assign every currently-selected map item (fixture / truss / platform /
     *  target / power source) to the given organizational layer, then refresh.
     *  Returns the number of items reassigned. */
    int setSelectedItemsLayer(quint32 layerId);

    /** True if at least one map item is currently selected on the canvas. */
    bool hasSelection() const;

    /** How many fixtures are selected (align/distribute need >= 2 / >= 3). */
    int selectedFixtureCount() const;

    /** Align the selected fixtures' XY (Top view). Modes: 0=same X (column),
     *  1=left, 2=right, 3=same Y (row), 4=top, 5=bottom. Returns count moved. */
    int alignSelectedFixtures(int mode);
    /** Evenly space the selected fixtures' centres along X (horizontal) or Y. */
    int distributeSelectedFixtures(bool horizontal);

    /** Reassign every item on layer @p fromLayerId to @p toLayerId, then
     *  refresh. Used when a layer is deleted so its members fall back to a real
     *  layer (rather than an id that a future addLayer() could re-issue). */
    void reassignLayerItems(quint32 fromLayerId, quint32 toLayerId);

    /** Group the current canvas selection (needs >= 2 items) into a new map
     *  group; returns the number of items grouped (0 if fewer than 2). Grouped
     *  items select and move together. */
    int groupSelectedItems();

    /** The outermost group of each thing selected, once each. */
    QList<quint32> selectedTopGroups() const;
    /** Delete those groups and keep what is in them, one undo step; returns
     *  the number of items let out. A locked one stays, and says why. */
    int ungroupSelectedItems();

    /** Turn the selection about the vertical by @p deg (+X toward +Y, the
     *  way everything on the plot turns), about the middle of what is
     *  selected: every item's place and its own facing, and everything
     *  mounted on what turns -- its fixtures, its hangers, what stands on a
     *  deck. One undo step. Returns how many items turned. */
    int rotateSelectedItems(double deg, const QPointF *about = nullptr);
    /** The middle that rotateSelectedItems() turns about (world metres),
     *  unless it is told another (@a about: a stage feature's own middle,
     *  when its rotate knob turns it). */
    QPointF selectionPivot() const;
    /** The plan box (world metres) round what is selected; null when
     *  nothing with a place is. */
    QRectF selectionBox() const;

    /** Dissolve a specific group by one level: its child groups and items are
     *  promoted to the group's parent. Used by the Layers-tree context menu. */
    void ungroupById(quint32 groupId);

    /** True if the current selection contains at least one grouped item. */
    bool selectionHasGroup() const;

    /** True if the current selection has >= 2 items (i.e. is groupable). */
    bool selectionGroupable() const;

    /** Create registry entries for any item groupId that lacks one (migration
     *  from the anonymous first-cut groups). Call after a workspace load. */
    void ensureGroupRegistry();

    /** Ensure a riser (platform) and the fixtures mounted on it share a map
     *  group (named after the platform); mounted fixtures are forced in. Called
     *  after the Face Editor mounts fixtures. */
    void ensurePlatformGroup(quint32 platformId);

    /** Ensure the truss and its bound fixtures share a map group: create the
     *  group (named after the truss) if needed, and pull in any bound fixtures
     *  that are still ungrouped. Leaves manually-grouped items alone. */
    void ensureTrussGroup(quint32 trussId);

    /** Ensure a tower and the fixtures mounted on it share a map group: the
     *  tower's own group if it is in one (a manual "Towers" folder, say --
     *  the Layers list then nests the fixtures under the tower's row), else a
     *  new one named after the tower and anchored to it. Pulls in mounted
     *  fixtures that are still ungrouped; leaves manually-grouped ones alone. */
    void ensureTowerGroup(quint32 towerId);

    /** The same for any structure whose mounted fixtures form its group --
     *  "tower" or "pipe" (a boom is a pipe on a stand): ensureTowerGroup() is
     *  this for a tower. */
    void ensureMountGroup(const QString &kind, quint32 id);
    /** Mount-time: ensureMountGroup(), then put @p fid in that group whatever
     *  group it was in (an explicit mount, like attachFixtureToTruss()). */
    void joinMountGroup(quint32 fid, const QString &kind, quint32 id);
    /** Take @p fid out of the structure's group if it is still that
     *  structure's OWN group (anchored to it); a manual group is left alone. */
    void leaveMountGroup(quint32 fid, const QString &kind, quint32 id);
    /** leaveMountGroup() for whatever tower or pipe @p fid is mounted on now:
     *  call it before a mount is cleared or moved. */
    void leaveMountGroupsOf(quint32 fid);

    /** Place every unplaced wireless receiver (NetworkTopology::
     *  placeReceivers()) -- near its universe's fixtures, else beside its
     *  transmitter -- and redraw. Returns how many it placed. */
    int placeWirelessReceivers();

    /** Take @p fids out of the structure @p kind / @p id ("truss", "tower",
     *  "pipe"): one MOUNTED on it is unmounted; one only filed under it -- in
     *  its group while really mounted somewhere else -- leaves its group and
     *  goes back under the structure it is actually on. */
    void takeOutOfStructure(const QList<quint32> &fids, const QString &kind, quint32 id);

    /** Symmetric to ensureTrussGroup(): if @p fid is currently a member of a
     *  group that's dedicated to @p trussId (anchorKind == "truss", anchorId
     *  == trussId — i.e. still just "the truss's own group", not something
     *  the user built out further), take it back out. Called wherever a
     *  fixture's truss binding is cleared, so an unbound fixture doesn't keep
     *  select/move-together with a truss it's no longer on. */
    void leaveDedicatedTrussGroup(quint32 fid, quint32 trussId);
    /** The tower counterpart: take @p fid out of a group anchored to
     *  @p towerId when it comes off that tower. */
    void leaveDedicatedTowerGroup(quint32 fid, quint32 towerId);
    /** An explicit tower mount: join the tower's group (ensureTowerGroup()). */
    void joinTowerGroup(quint32 fid, quint32 towerId);

    /** Select on the canvas every item under group @p gid (recursively through
     *  nested sub-groups). Used by the Layers tree when a group folder is
     *  clicked. */
    void selectItemsInGroup(quint32 gid);
    /** The same, chosen by hand: whoever follows the plot's selection does */
    void selectStageGroup(quint32 gid);

    /** The plot group Select Group picks for an item: the folder it is filed
     *  in (for a truss or riser, the one around its own parts group); 0 when
     *  it is in none. */
    quint32 selectableGroupOf(const QString &kind, quint32 id) const;
    /** Select Group: every item of selectableGroupOf(@p kind, @p id). */
    void selectGroupOf(const QString &kind, quint32 id);

    /** Select All Similar, for every kind on the plot: the items of the same
     *  kind as (@p kind, @p id) -- a fixture's model and mode, a target's
     *  kind (people: the same set), a structure's type -- itself included,
     *  in id order. */
    QList<QPair<QString, quint32> > similarObjects(const QString &kind, quint32 id) const;
    /** Select them (and in Plot layers). */
    void selectSimilarTo(const QString &kind, quint32 id);

    /** Select a single map item by kind ("fixture"/"truss"/"platform"/
     *  "target"/"power") and id. Used by the Layers tree item leaves. */
    void selectMapItem(const QString &kind, quint32 id);

    /** Select a set of map items (kind,id) on the canvas at once. Used by the
     *  Layers tree so a multi-selection there can be grouped / moved. */
    void selectMapItems(const QList<QPair<QString, quint32> > &items);

    /** Open the editor for a map item (emits the matching *DoubleClicked signal
     *  the Monitor already handles). Used by a Layers-tree double-click. */
    void requestEditItem(const QString &kind, quint32 id);

    /** Everything you can do to one item, built in ONE place.
     *
     *  The plot's right-click and the Layers list both fill their menus here,
     *  so an action on a feature cannot exist in one and be missing from the
     *  other. What only the plot does with it (footprints, mounting, locks)
     *  goes straight into @p menu, on top; the item's own menu (edit, what to
     *  build on it) into @p cm (docs/design/CONTEXT_MENUS.md).
     *  @p scenePos, when known, puts "here" actions at the click. */
    void populateItemMenu(class QMenu *menu, ContextMenu &cm, const QString &kind, quint32 id,
                          const QPointF &scenePos = QPointF());
    /** The item's removing action on its own ("Delete Truss", "Remove from
     *  View"), for a menu that has more to add before it: removing always
     *  comes last. */
    void addItemRemoval(ContextMenu &cm, const QString &kind, quint32 id);

    /** Where a menu was opened: the plot or the Layers list. The menu is the
     *  same in both; only these differ. */
    /** What is selected where the menu being built was opened (the plot's
     *  selection, or the Layers list's), for actions on "these fixtures". Set
     *  by buildItemMenu() around populateItemMenu(). */
    QList<QPair<QString, quint32> > m_menuSelection;

    struct MenuPlace
    {
        bool inList = false;                            ///< opened in the Layers list
        QList<QPair<QString, quint32> > selection;      ///< what is selected THERE
        std::function<void()> renameInPlace;            ///< the list edits its row; unset = ask
        /** Fixture groups picked in the Layers list beside fixtures: the
         *  fixture's menu takes them as groups (each a block in a new group),
         *  not as their members, as the Fixtures tab does */
        QList<quint32> fixtureGroups;
        QList<quint32> looseFixtures;                   ///< with them: the fixture rows picked
    };

    /** The plot's own way with the canon's fixture and group menu, for
     *  @p lights: for its items, and the rows of Plot Layers. */
    ContextMenus::RigPlace rigPlace(const QList<quint32> &lights);
    /** Off the plot, still in the show: one undo step. */
    void removeFixturesFromPlot(const QList<quint32> &fixtures);

    /** The WHOLE right-click menu for one item, identical in the plot and in
     *  the Layers list apart from the one action that says where it is. By
     *  the canon (docs/design/CONTEXT_MENUS.md): the plot's own on top --
     *  footprints, mounting, locks, Show in Layers / Show on Map, folders,
     *  fixture groups, layers; then the item's own menu -- a fixture's is
     *  ContextMenus::rig, a structure's or mark's Edit X…, Add ▸, Used By ▸,
     *  Rename…, Delete X last. */
    void buildItemMenu(class QMenu *menu, const QString &kind, quint32 id,
                       const MenuPlace &place, const QPointF &scenePos = QPointF());

    /** Group ▸ and Move to Plot Layer ▸ for what is selected, on a row with no
     *  single item (a layer). */
    void populateOrganiseMenu(class QMenu *menu, const QList<QPair<QString, quint32> > &objects);
    /** Move to Plot Layer ▸ alone. */
    void fillLayerMenu(class QMenu *menu, const QList<QPair<QString, quint32> > &objects);

    /** What is selected on the plot, as kind/id pairs. */
    QList<QPair<QString, quint32> > selectedMapObjects() const;
    /** Everything in Stage Group @p gid, at any level. */
    QList<QPair<QString, quint32> > objectsInGroup(quint32 gid) const;

    /** Select again what selectedMapObjects() gave before items were rebuilt. */
    void keepMapSelection(const QList<QPair<QString, quint32> > &selected);

    /** False when the rename was refused (a fixture name another fixture has). */
    bool renameItem(const QString &kind, quint32 id, const QString &name);
    /** Save network node @p nodeIndex's transport and port count as a gear
     *  model of the operator's (NetworkGearCatalog), and record it on the
     *  node. Returns the file written, or empty if it could not be. */
    QString saveNetworkNodeAsModel(quint32 nodeIndex, const QString &manufacturer,
                                   const QString &model);
    /** Take objects out of the folder they are in, leaving them where they are. */
    void removeFromFolder(const QList<QPair<QString, quint32> > &objects);

    /** The layer an object is on (fixture included); @p found says whether
     *  the object exists at all (an unknown one reports layer 0). */
    quint32 objectLayerId(const QString &kind, quint32 id, bool *found = nullptr) const;
    /** Whether @p kind / @p id is held in place: its own lock or its
     *  layer's is on. */
    bool itemLocked(const QString &kind, quint32 id) const;
    /** The object's OWN lock (not its layer's). A mounted light has none. */
    bool itemOwnLocked(const QString &kind, quint32 id) const;
    /** Everything that holds @p kind / @p id still, as ItemLock::Hold
     *  flags: its own lock, the feature it is mounted on, its layer's and the
     *  plot's, each told apart (the Layers list names them). */
    int itemHolds(const QString &kind, quint32 id) const;
    /** The folder an object is directly in (fixture included), 0 for none. */
    quint32 objectGroupId(const QString &kind, quint32 id) const;
    /** Whether the object's kind has a lock of its own. */
    static bool kindHasOwnLock(const QString &kind);
    /** ...and this one: a free light does, a mounted one does not. */
    bool hasOwnLock(const QString &kind, quint32 id) const;
    /** Lock or unlock everything in a Stage Group, power and network too
     *  (MonitorProperties::setGroupLocked()), and count what is locked. */
    void setGroupLocked(quint32 gid, bool locked);
    /** What of the selection a lock holds still: its own, its layer's or the
     *  plot's. */
    QSet<QGraphicsItem *> selectedHeldItems() const;
    /** @p items less the ones a lock holds still, saying so. */
    QList<QPair<quint32, MonitorFixtureItem *> > withoutHeld(const QList<QPair<quint32, MonitorFixtureItem *> > &items);
    MonitorProperties::GroupLocks groupLocks(quint32 gid) const;
    /** The feature a light is mounted on (for a hanger, what it hangs off);
     *  false for a free light. */
    bool featureOf(quint32 fid, QString *kind, quint32 *id) const;
    /** ...and its name: a fountain's own, for its base. Empty when free. */
    QString featureName(quint32 fid) const;
    /** True when @p fid is mounted and so is not moved by a drag here. A
     *  light in a fountain drags the fountain instead. */
    bool fixtureHeldByMount(quint32 fid) const;
    /** Mount on ▸'s entries for @p mountIds: trusses, booms, hangers, towers,
     *  decks and fountains. Used by a light's menu and a fixture group's. */
    void fillMountMenu(QMenu *mountMenu, const QList<quint32> &mountIds);
    /** @p ids put on the feature @p kind @p id with @p mount, one undo step,
     *  after confirmMountMove(); several new to a boom or tower are spread
     *  along it. */
    void mountLights(const QList<quint32> &ids, const QString &kind, quint32 id,
                     const std::function<void(quint32)> &mount);
    /** Asks before lights leave the feature they are on for @p kind @p id
     *  (Move Them / Cancel). True: go ahead, or nothing to ask. */
    bool confirmMountMove(const QList<quint32> &ids, const QString &kind, quint32 id);
    /** Answers confirmMountMove() instead of the message box (tests). */
    static void setMountMoveAsker(const std::function<bool(const QString &)> &asker);
    /** Into the fountain whose base is @p baseId: where it is, or the nearest
     *  place on it. */
    void mountInFountain(quint32 fid, quint32 baseId);
    /** Do @p change to the rig as one undo step. */
    void withRigUndo(const std::function<void()> &change);
    /** The same where a function will not do (RigStep): what happens until
     *  closeRigStep() is one step, the editors it opens too. */
    QByteArray openRigStep();
    void closeRigStep(const QByteArray &before);
    /** Run @p change; whatever steps it records are undone together. */
    void asOneUndo(const std::function<void()> &change);
    /** Lock Stage Group “name” for the outermost one @p gid is in. */
    void addGroupLockAction(QMenu *menu, quint32 gid);
    /** The outermost Stage Group @p gid is in, itself included; 0: none. */
    quint32 outerStageGroup(quint32 gid) const;
    /** An Unlock, by name, for each lock that holds @p objects: their plot
     *  layers, their Stage Groups, what lights are mounted on, their own.
     *  One is an item, several are in Unlock ▸, none adds nothing.
     *  @p stages: those Stage Groups were picked, whole. @p wholeGroups: the
     *  objects are the lights of fixture groups picked whole. @p mounts: say
     *  what lights are mounted on too, and offer its editor -- a mount is no
     *  lock, they move there. */
    void addUnlocks(QMenu *menu, const QList<QPair<QString, quint32> > &objects,
                    const QList<quint32> &stages = QList<quint32>(), bool wholeGroups = false, bool mounts = false);
    /** While the whole plot is locked: a greyed line that says so. */
    void addHeldByPlot(QMenu *menu);
    /** Lock or unlock the object itself; its layer is left as it is. */
    void setItemLocked(const QString &kind, quint32 id, bool locked);
    /** Lock or unlock a layer, as one undo step. Unlocking frees everything on
     *  it, a thing locked on its own included, and says so (notice()). */
    void setLayerLocked(quint32 layerId, bool locked);
    /** Lock or unlock the layer the object is on -- everything on it. */
    void setItemLayerLocked(const QString &kind, quint32 id, bool locked);

    /** Delete an item the way its own menu does, asking first where it asks. */
    void requestDeleteItem(const QString &kind, quint32 id);

    /** Mount a fixture on a tower's top, bottom, or one of its shelves
     *  (FixtureRigProps::TowerTop / TowerBottom / TowerShelf). */
    void mountFixtureOnTower(quint32 fid, quint32 towerId, int side, int shelf = 0);
    /** Stand @p fids on the deck of @p platformId -- or, invalid, the deck
     *  under each (the nearest within half a metre when one is on or just off
     *  an edge) -- upright, any other mount cleared, moved just inside the
     *  deck when it sat on its edge. Returns how many it stood. */
    int standOnDeck(const QList<quint32> &fids, quint32 platformId);
    /** Take a light off whatever feature it is mounted on, leaving it free
     *  exactly where it is. */
    void unmountFixture(quint32 fid);

    /** Give a fixture an icon on the plot if it has none, placed where its
     *  mount puts it.
     *
     *  A fixture patched in the Fixture Manager and never dragged onto the plot
     *  has no item here. Mounting it from a structure editor only updated the
     *  item it did not have, so it was on the truss and nowhere on the plot --
     *  and the truss's count bubble, which counts the fixtures it can see,
     *  never changed. */
    void ensureFixtureOnPlot(quint32 fid);

    /** The plot layer @p kind / @p id is on; UINT_MAX when it is not drawn. */
    quint32 objectLayer(const QString &kind, quint32 id) const;

    /** Reparent a set of (kind,id) items to a layer (loose, ungrouped). */
    void reparentToLayer(const QList<QPair<QString, quint32> > &items, quint32 layerId);

    /** Reparent a set of (kind,id) items into a group (adopting its layer). */
    void reparentToGroup(const QList<QPair<QString, quint32> > &items, quint32 groupId);

    /** Move a group to be top-level under a layer (subtree layer updated). */
    void reparentGroupToLayer(quint32 groupId, quint32 layerId);

    /** Nest a group inside another group (no-op if that would form a cycle). */
    void reparentGroupToGroup(quint32 groupId, quint32 parentGroupId);

    /** Bind fixture @p fid to truss @p trussId, snapping it to the nearest point
     *  on the truss line and pulling it into the truss's group. Used by the
     *  fixture context menu and the Layers-tree drag-onto-truss (2D drop-to-bind
     *  was removed so assignment is now always explicit). */
    void attachFixtureToTruss(quint32 fid, quint32 trussId);
    void attachFixtureToPipe(quint32 fid, quint32 pipeId);
    /** Hang @p fid on hanger @p hangerId's hook. One hook: a fixture already
     *  on it comes off, staying where it was. */
    void attachFixtureToHanger(quint32 fid, quint32 hangerId);
    /** Same idea for a tower: mounts on its first shelf (or the shelf it's
     *  already on, if reattaching), centred on that shelf's footprint. No
     *  natural "along the run" position to snap to from a plain drop the way
     *  truss/pipe have, so shelf 0 / centred is the sane default -- the
     *  per-shelf right-click menu remains the way to pick a specific shelf. */
    void attachFixtureToTower(quint32 fid, quint32 towerId);

    /** Unbind fixture @p fid from its truss (leaves it where it sits). */
    void detachFixtureFromTruss(quint32 fid);

    /** Show or hide the followspot beam-position pin on the floor map.
     *  @p xMeters, @p yMeters give the floor hit in metres (stage space).
     *  Pass visible=false to hide the pin. */
    void setFollowSpotPin(bool visible, float xMeters, float yMeters);

    /** Mark a set of fixtures as picked, by ID; clears the marks before. In
     *  Design: an outline, a ring round a blue count that hides some, and
     *  their name (PickMark, PickNames). */
    void highlightFixtures(const QList<quint32> &ids);
    /** Design or Operate, a group renamed: draw the marks again. */
    void refreshPickMarks();
    /** The lights @a band (scene coordinates) touches: the ones behind a blue
     *  count and on a locked layer too -- a lock holds where a light hangs, not
     *  whether it can be picked -- but none on a hidden layer. */
    QList<quint32> lightsInBand(const QRectF &band) const;
    /** What is picked after the last click or lasso, @a before being what was
     *  before it: with Ctrl (Cmd) or Shift the rest stays, else it is only what
     *  was clicked or lassoed. */
    QList<quint32> pickAfterClick(const QList<quint32> &before);
    /** Q201: outline the fixtures the selection chip offers to add. */
    void setHintedFixtures(const QList<quint32> &ids);
    /** The last rubber band dragged, in scene coordinates (null: the last
     *  press was a click). */
    QRectF lastRubberBand() const { return m_lastBand; }
    /** Each fixture's centre on the plot (scene coordinates). */
    QHash<quint32, QPointF> fixtureCentres() const;
    /** Focus mode: mark the lights with unsaved changes (the rest unmarked). */
    void markUnsavedFixtures(const QList<quint32> &ids);
    /** Board Q133: badge the lights that need focus in this venue. */
    void markNeedsFocusFixtures(const QList<quint32> &ids);
    /** FIX-15: the lights buried in the stage (a red ring and "!"). */
    void markBuriedFixtures(const QList<quint32> &ids);
    QList<quint32> buriedFixtures() const;
    /** FIX-16: the lights on the floor whose row stands on a deck (an amber
     *  ring and a triangle). */
    void markOffRowFixtures(const QList<quint32> &ids);
    QList<quint32> offRowFixtures() const;
    /** Show only: the lights whose output is held safe while the plot
     *  draws what they would do (a dashed outline and a pause badge) */
    void markShowOnlyHeldFixtures(const QList<quint32> &ids);
    QList<quint32> showOnlyHeldFixtures() const;
    /** The lights badged so (tests). */
    QList<quint32> needsFocusFixtures() const;
    /** Focus mode's ghost (Q126): a dashed ring where the head would land
     *  with its saved calibration (@p point, metres), and @p label beside
     *  it ("+2.5° pan"); @p on false hides it. */
    void setFocusGhost(bool on, const QVector3D &point, const QString &label);
    bool hasFocusGhost() const;
    QString focusGhostLabel() const;

    /** Set the active scene whose target palette links are shown as aim lines.
     *  Pass Function::invalidId() to hide all aim lines. */
    void setActiveScene(quint32 sceneId);

    /** Item 10, "only show targets if they're in scope for the cue": draw
     *  @a all targets, or those in @a ids. A target placed here since the
     *  show opened, or selected, stays drawn either way (one you just put
     *  down never vanishes). */
    void setTargetScope(bool all, const QSet<quint32> &ids);
    bool targetInScope(quint32 targetId) const;
    /** The scenes open to edit that throw a ball of light: the way it goes
     *  is drawn (FlightPath). */
    void setThrowing(const QList<quint32> &scenes);
    /** False when the blocking shown puts the target off stage (BLOCKING.md). */
    bool targetOnStageNow(quint32 targetId) const;
    /** Another show: none of its targets is newly placed. */
    void forgetPlacedTargets() { m_knownTargets.clear(); m_placedTargets.clear(); m_targetsSeen = false; }

    /* -------------------------------------------------------------------- *
     *  Rulers / coordinate readout / settable 0,0 origin
     * -------------------------------------------------------------------- */

    /** A single ruler graduation: its position along the ruler in *viewport*
     *  pixels, the label to draw, and whether it's a major (labelled) tick. */
    struct RulerTick { qreal pixel; QString label; bool major; qreal value = 0.0; };

    /** Graduations for the top (horizontal=true) or left (horizontal=false)
     *  ruler, already mapped through the current zoom/pan to viewport pixels
     *  and offset by the stage origin. POV-aware (Top X/Y, Front X/Z, Side Y/Z). */
    QVector<RulerTick> rulerTicks(bool horizontal) const;

    /** Which scene axis runs along the top (horizontal=true) or left ruler
     *  as the view is turned: false = scene X, true = scene Y. A quarter
     *  turn swaps them. */
    bool rulerAlongSceneY(bool horizontal) const;

    /** Along the stage's width (scene X in Top and Front), with no ⌖ origin
     *  set, the rulers count from the centre line: 0 (marked CL) at centre,
     *  stage right and stage left either side, as the target readouts do. */
    bool rulerCountsFromCentreLine() const;
    /** ...and whether the top (horizontal) or left ruler is that ruler now. */
    bool rulerFromCentreLine(bool horizontal) const
    { return rulerCountsFromCentreLine() && !rulerAlongSceneY(horizontal); }
    /** Where a ruler along scene X (sceneY false) or scene Y reads 0, in grid
     *  units from the grid's corner: the centre line, else the ⌖ origin. */
    qreal rulerZeroUnits(bool sceneY) const;
    /** Is stage RIGHT on the low-pixel side (left / top) of that ruler? */
    bool stageRightFirst(bool horizontal) const;

    /** Axis short name for the current POV: horizontal → X or Y; vertical →
     *  Y or Z (height in elevation views). */
    QString axisName(bool horizontal) const;

    /** The rulers' unit, in Settings ▸ Units: its symbol ("ft", "m") when a
     *  grid cell is one of it, else what one cell is ("1 = 3' 3 3/8\""). */
    QString unitSuffix() const;

    /** Convert a viewport point to the display coordinate pair (horizontal,
     *  vertical) in the current grid units, relative to the stage origin. */
    QPointF viewportToReadout(const QPoint &vp) const;

    /** The world point (metres, stage coords) shown as 0,0 by the rulers. */
    QPointF stageOriginMetres() const;

    /** Set the stage origin (metres) and refresh the rulers/readout. */
    void setStageOriginMetres(const QPointF &metres);

    /** Enter "click to place 0,0" mode: the next left-click on the canvas sets
     *  the stage origin to that point instead of selecting. Top view only. */
    void beginPickOrigin();

    /** True while a beginPickOrigin() pick is armed. */
    bool pickingOrigin() const { return m_pickingOrigin; }

    /** Ask the rulers to repaint (grid metrics / origin / zoom changed). */
    void refreshRulers() { emit rulersChanged(); }

protected:
    /** Triggers the whole view repaint and metrics
     *  computation */
    void updateGrid();

    /** Event caught when the GraphicsView is resized */
    void resizeEvent(QResizeEvent *event) override;
    /** The edge labels are painted on the viewport, not in the scene: a
     *  scroll moves their pixels with the plot, so repaint them in place. */
    void scrollContentsBy(int dx, int dy) override;
    /** Scroll so the stage grid is in the middle of the view. */
    void centerOnGrid();
    /** Re-fit once the widget actually has its laid-out size.
     *
     *  updateGrid() derives m_cellPixels from this->width()/height(), and
     *  before the first layout pass those are the widget's DEFAULT size, not
     *  the size it will occupy -- so the first draw used a scale unrelated to
     *  the window and the stage came up zoomed in. Resizing "fixed" it only
     *  because that finally ran updateGrid() against real dimensions. */
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    /** The hazards' state rings and effects, over the plot (HazardViz). */
    void drawForeground(QPainter *painter, const QRectF &rect) override;

public:
    class HazardViz *hazardViz() const { return m_hazardViz; }
    /** What the camera tag takes at the plot's foot, the gaps round it too. */
    int onViewTagRoom() const;

private:
    static QList<QPair<QString, quint32> > objectsOf(const QList<QGraphicsItem *> &items);
    class HazardViz *m_hazardViz = nullptr;
    class OnViewTag *m_onView = nullptr;    //!< the camera tag (OnView::now())
    /** Viewport size the grid was last fitted to. The scale is derived from
     *  the widget's dimensions, so any size we have NOT fitted to is a scale
     *  that does not match the window -- which is what "opens zoomed in" was.
     *  Compared on every paint, because paint is the first and only moment the
     *  real, laid-out size is guaranteed to be known. */
    QSize m_fittedSize;
    /** Grid extent and unit the fit was computed FROM. The scale depends on
     *  all three -- widget size, grid size, mm-per-cell -- and the workspace
     *  supplies the last two AFTER the view first appears, so watching the
     *  widget size alone missed the case that actually happens: fitted at the
     *  default 5x5 grid, then handed the real 40x24 while the widget was still
     *  a few pixels tall, and never corrected because the size never changed
     *  again. */
    QSizeF m_fittedGrid;
    float m_fittedUnit = -1.0f;
    /** True once setGridSize() has supplied the document's own grid. Until
     *  then the view still holds its default, and painting it shows the stage
     *  at a scale that is about to change -- the visible flash at startup,
     *  because Monitor shows the view before it fills it. */
    bool m_gridAuthoritative = false;
    /** Fail-safe: if the document's grid never arrives, render anyway rather
     *  than leave the operator looking at nothing. */
    bool m_paintDeadlinePassed = false;

protected:
    void paintEvent(QPaintEvent *event) override;

    /** Scroll wheel zooms the view around the cursor. */
    void wheelEvent(QWheelEvent *event) override;

    /** Trackpad pinch-to-zoom (macOS native zoom gesture). */
    bool viewportEvent(QEvent *event) override;

    /** Shift+left-drag on empty canvas pans the view. */
    void mousePressEvent(QMouseEvent *event) override;

    /** Double-click detects fixture / truss and emits the appropriate signal. */
    void mouseDoubleClickEvent(QMouseEvent *event) override;

    /** During fixture drags, highlights any truss under the cursor. */
    void mouseMoveEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;

    /** Right-click on empty canvas emits contextMenuRequested; on items routes to them. */
    void contextMenuEvent(QContextMenuEvent *event) override;
    bool event(QEvent *e) override;

    /** Accept fixtures dragged in from the Inventory panel
     *  ("application/x-qlc-fid": a run of quint32 fixture ids). */
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

    /** Push the current snap configuration to a single fixture item */
    void applySnapToItem(MonitorFixtureItem *item);

    /** Push the current snap configuration to every fixture item */
    void applySnapToAllItems();

public:
    /** Cmd/Ctrl+Z and Cmd/Ctrl+Shift+Z in @p w are this view's undo and redo. */
    void addUndoKeys(QWidget *w);
    /** Undo the last fixture move (Cmd/Ctrl+Z). */
    void undoLastMove();
    /** Redo the last step undone, when it can be (Cmd/Ctrl+Shift+Z): a step
     *  recorded with a way forward (pushUndoCallback(undo, redo)), and every
     *  change to the rig itself (rigStep()). */
    void redoLast();
    /** True while fixtureMoved() is for a fixture the person did not place:
     *  an undo putting it back, a truss carrying it. */
    bool quietMoves() const { return m_quietMoves; }

    /** Record a stage-feature paste on the undo stack so Ctrl+Z removes the
     *  copies (and any palettes created for pasted targets, and the fixtures
     *  pasted with a truss). IDs are the newly-created ones. */
    void recordFeaturePaste(const QList<quint32> &trussIds,
                            const QList<quint32> &platformIds,
                            const QList<quint32> &targetIds,
                            const QList<quint32> &paletteIds,
                            const QList<quint32> &fixtureIds = QList<quint32>(),
                            const QList<quint32> &groupIds = QList<quint32>(),
                            const QByteArray &rigBefore = QByteArray());

    /** Record the rig as it was before an edit (a dialog's, a studio's) so
     *  one Ctrl+Z puts it back. @p before is a Monitor::rigSnapshot(). */
    void pushRigUndo(const QByteArray &before);
    /** Record an edit whose way back is @p undo (what the rig snapshot does
     *  not hold: fixtures added, universes made and patched) as one step. */
    void pushUndoCallback(const std::function<void()> &undo);
    /** The same, with @p redo to do it again after an undo (⇧⌘Z). @p redo
     *  must leave the step's own @p undo good to run again. Such a step
     *  makes or takes fixtures: it runs in Design only (in Operate Ctrl+Z
     *  leaves it on the history). */
    void pushUndoCallback(const std::function<void()> &undo, const std::function<void()> &redo);
    /** The same for a step another history has too: @p done says whether it
     *  stands. Taken back (or done again) there, it is passed over here. */
    void pushUndoCallback(const std::function<void()> &undo, const std::function<void()> &redo,
                          const std::function<bool()> &done);
    /** Forget every step, undone ones too: the show they were made in has
     *  gone (Doc::cleared), and its ids mean other things in the next. */
    void clearUndoHistory();
    /** Who puts a rig snapshot back: the Monitor, which owns the rebuild. */
    void setRigRestorer(std::function<void(const QByteArray &)> fn) { m_rigRestorer = fn; }
    /** Who takes one (Monitor::rigSnapshot()), for edits made here. */
    void setRigSnapshotter(std::function<QByteArray()> fn) { m_rigSnapshotter = fn; }
    /** Is there anything for Ctrl+Z to undo? */
    bool canUndo() const { return !m_moveUndo.isEmpty(); }
    /** Is there a step undone that Ctrl+Shift+Z can do again? */
    bool canRedo() const { return !m_moveRedo.isEmpty(); }

    /* ---- Free string anchors (PixelPath::FreeString, on the plot) ---- */
    /** Arm "click to add an anchor" for @p fid: each left click on the plan
     *  adds one after its last (the first click of a string with none of
     *  its own starts it), one undo step each, until Esc, a right-click or
     *  endAddAnchors(). Top, Front or Side. */
    void beginAddAnchors(quint32 fid);
    void endAddAnchors();
    bool addingAnchors() const { return m_addAnchorFid != UINT_MAX; }
    quint32 addingAnchorsTo() const { return m_addAnchorFid; }
    /** The handles of the free string selected (or being laid), or nullptr
     *  when none is shown. */
    FreeStringHandles *stringHandles() const;
    /** Draw them again for what is selected now. */
    void refreshStringHandles();
    /** One anchor edit, one undo step each (the handle's right-click menu). */
    void addStringAnchorAt(quint32 fid, const QPointF &scenePos);
    void insertStringAnchor(quint32 fid, int before);
    void deleteStringAnchor(quint32 fid, int index);
    void setStringAnchorPin(quint32 fid, int index, int led);
    void setStringAnchorReverse(quint32 fid, int index, bool on);
    /** Drag anchor @p index of @p fid to @p scenePos (Shift: along one axis);
     *  stringDragEnd() makes the drag one undo step. */
    void stringDragTo(quint32 fid, int index, const QPointF &scenePos, Qt::KeyboardModifiers mods);
    void stringDragEnd();
    /** The LED (1-based) nearest anchor @p index, as the string is laid now. */
    int stringLedNearAnchor(quint32 fid, int index) const;

    /** Update a fixture item's real position (mm) and reposition it on the canvas.
     *  Call this after programmatically changing a fixture's truss offset. */
    void moveFixtureTo(quint32 fid, QPointF mmPos);

    /** Run the same release logic a dragged fixture gets (attach to the truss,
     *  riser or tower under it, snap), for a fixture that has just been placed
     *  by a drop rather than dragged. */
    void finishFixtureDrop(quint32 fid);

public slots:
    void mouseReleaseEvent(QMouseEvent *e) override;

protected slots:
    /** Slot called when a MonitorFixtureItem is dropped after a drag */
    void slotFixtureMoved(MonitorFixtureItem *item);

    /** Slot called when a TrussItem is dropped after a drag */
    void slotTrussMoved(TrussItem *item);

    /** Slot called when a PlatformItem is dropped after a drag */
    void slotPlatformMoved(PlatformItem *item);
    void slotPipeMoved(PipeItem *item);
    void slotStandMoved(StandItem *item);
    void slotSceneryMoved(SceneryItem *item);
    void slotTowerMoved(TowerItem *item);

    /** Slot called when a PowerSourceItem is dropped after a drag */
    void slotPowerSourceMoved(PowerSourceItem *item);
    void slotPowerSourceLockToggled(int sourceIndex);

    /** Slot called when a NetworkNodeItem is dropped after a drag */
    void slotNetworkNodeMoved(NetworkNodeItem *item);
    void slotNetworkNodeLockToggled(int nodeIndex);

    /** Slot called when a TargetItem is dropped after a drag */
    void slotTargetMoved(TargetItem *item);

    /** Line targets (docs/design/LINE_TARGET_DESIGN.md): a handle dragged, let go, a
     *  point added or taken out. Each edit is one undo step. */
    void slotLineHandleMoved(TargetItem *item, int index, QPointF scenePos,
                             Qt::KeyboardModifiers modifiers);
    void slotLineHandleReleased(TargetItem *item, int index);
    void slotLineInsertPoint(TargetItem *item, double fraction);
    void slotLineRemovePoint(TargetItem *item, int index);

    /** Slot called when a MonitorImageItem is dropped after a drag */
    void slotImageMoved(MonitorImageItem *item);

private:
    /** Resolve a (kind,id) descriptor to its canvas item, or nullptr. */
    QGraphicsItem *itemFor(const QString &kind, quint32 id) const;

    /** Read/write the map-group id (0 = ungrouped) of a heterogeneous item. */
    quint32 itemGroupId(QGraphicsItem *gi) const;
    void setItemGroupId(QGraphicsItem *gi, quint32 gid);

    /** All canvas items whose IMMEDIATE group is the given (non-zero) id. */
    QList<QGraphicsItem *> itemsInGroup(quint32 gid) const;

    /** All canvas items under @p top, following nested sub-groups. */
    QList<QGraphicsItem *> itemsUnderGroup(quint32 top) const;

    /** Walk parentGroupId up to the outermost group containing @p g. */
    quint32 topLevelGroup(quint32 g) const;

    /** True if @p gi IS the structural item identified by @p anchorKind
     *  ("truss"/"platform") and @p anchorId, as opposed to a member merely
     *  rigged on/mounted to it. */
    bool isGroupAnchorItem(QGraphicsItem *gi, const QString &anchorKind, quint32 anchorId) const;

    /** True if group @p g is @p ancestor or nested somewhere beneath it. */
    bool groupIsUnder(quint32 g, quint32 ancestor) const;

    /** Read/write an item's layer (heterogeneous). */
    quint32 itemLayerId(QGraphicsItem *gi) const;
    void setItemLayer(QGraphicsItem *gi, quint32 layerId);

    /** Move a whole group subtree (the group, its descendant groups and all
     *  their items) onto @p layerId. */
    void setGroupSubtreeLayer(quint32 gid, quint32 layerId);

    /** Next unused map-group id (registry-authoritative once migrated). */
    quint32 nextMapGroupId() const;

    /** Count of structural items (trusses, platforms, towers) in a group — used to
     *  decide whether an auto-group is dedicated (anchorable) or a manual mix. */
    int structuralMembersOf(quint32 gid) const;

    /** A selected truss or riser brings its own parts (its dedicated group:
     *  bars, hangers, the fixtures rigged on it). Nothing else is extended:
     *  a click selects exactly what was clicked, and a plot group is picked
     *  from Plot layers or Select Group. Re-entrancy guarded. */
    void extendSelectionToGroups();

    /** The outermost group a selected item takes along when the selection is
     *  grouped or moved to a layer: all of it is selected, or the item is a
     *  structure's part. 0: the item goes on its own. */
    quint32 groupCarriedBySelection(QGraphicsItem *gi) const;

    /** The built assembly @p gi is part of (MonitorGroup::assembly); 0 if none. */
    quint32 assemblyOfItem(QGraphicsItem *gi) const;
    /** Draw @p gi faded while a lock holds it (ItemLock::FadedKey), unless it
     *  is selected. */
    static void fadeHeld(QGraphicsItem *gi);
    /** The same for everything a lock can hold: the selection changed. */
    void refreshHeldFade();
    /** Light up what a drag at @p viewPos would move, or the light there;
     *  nothing when @p over is false. */
    void updateHover(const QPoint &viewPos, bool over);
    /** What updateHover() lit up: compared, never followed (it may be gone). */
    const QGraphicsItem *m_hoverOf = nullptr;
    QPainterPath m_hoverPath;               ///< its outline, scene coordinates
    /** The assembly a double-click went into: a click on its parts picks
     *  one part until Escape or a click outside it. 0: none. */
    quint32 m_enteredAssembly = 0;
    /** The rows picked are taken as they are: no assembly added around them. */
    bool m_exactPick = false;
    void enterPickedAssembly();
    void leaveAssembly();

    /** What Select All Similar matches for (@p kind, @p id); empty: nothing. */
    QString similarKey(const QString &kind, quint32 id) const;
    /** What a menu action on (@p kind, @p id) acts on: the selection when it
     *  was right-clicked inside it, else the item alone. */
    QList<QPair<QString, quint32> > menuObjects(const QString &kind, quint32 id) const;
    /** How many things @p objects are: an assembly's parts count once. */
    int itemUnits(const QList<QPair<QString, quint32> > &objects) const;
    /** Lock Position, or Lock N Items for the selection: one undo. */
    void addLockAction(QMenu *menu, const QString &kind, quint32 id);

    /** Scene-pixel Y of the floor (Z=0) line — bottom of the grid — used as the
     *  baseline for elevation (Front/Side) views. */
    qreal floorPixelY() const;

    /** Snap a scene-pixel coordinate to the current grid/subdivision. */
    QPointF snapScenePos(const QPointF &p) const;
    /** Snapshot the real positions of the items that are about to move. */
    void captureMoveUndo();

signals:
    /** A layer was shown, hidden or locked: what the plot shows changed. */
    void layerStateChanged();

    /** Fixtures were put on the plot or taken off it, whoever did it: a drop,
     *  a paste, a show opening, undo. Once per fixture, so coalesce. */
    void plottedFixturesChanged();

    /** Something was pushed onto, or undone from, the undo stack. */
    void undoChanged();
    /** How many fixtures are sitting outside the stage grid (0 = none). */
    void offGridFixturesChanged(int count);

    /** Signal emitted after fixture point -> metrics conversion */
    void fixtureMoved(quint32 id, QPointF pos);
    /** Centre the Pan on the Stage was chosen for these heads (Monitor
     *  does it: PanTurn, one undo step). */
    void centrePanRequested(const QList<quint32> &fixtureIds);
    /** Take Fitted Offsets was chosen for this head (Monitor does it:
     *  FocusFit::apply(), one undo step). */
    void takeFitRequested(quint32 fixtureId);

    /** A drag was refused because what it grabbed is held still; @p why is
     *  for the status line ("Plot locked — Edit Plot to move"). */
    void dragRefused(const QString &why);
    /** Something to tell the operator on the status line (adding anchors). */
    void notice(const QString &text);

    /** Signal emitted when a platform is moved (new origin in metres). */
    void platformMoved(quint32 id, QPointF originMetres);

    /** Signal emitted when a target is moved (new XY position in metres). */
    void targetMoved(quint32 id, QPointF posMetres);

    /** Signal emitted when the user double-clicks a target item */
    void targetDoubleClicked(quint32 tid);

    /** Signal emitted when the graphics view is clicked */
    void viewClicked(QMouseEvent *e);

    /** Signal emitted when the user double-clicks a fixture item */
    void fixtureDoubleClicked(quint32 fid);

    /** Signal emitted when the user double-clicks a truss item */
    void trussDoubleClicked(quint32 tid);

    /** Emitted from the truss context menu — Monitor confirms + removes it. */
    void trussRemoveRequested(quint32 tid);
    /** "Show in Layers": select and reveal this item's row in the Layers list. */
    void revealInLayersRequested(const QString &kind, quint32 id);
    /** Select these rows in the Layers list -- fixtures the plot hides (a
     *  pile on a truss shown as a count) can be selected only there. */
    void selectInLayersRequested(const QList<QPair<QString, quint32> > &objects);

    /** Emitted from the truss context menu / strip — add a bar hung on this
     *  truss. @p offset < 0 means "use a sensible default (mid-span)". */
    void addBarToTrussRequested(quint32 parentTrussId, float offset);

    /** Emitted from a vertical boom's context menu — hang a crossbar on it. */
    void addBarToPipeRequested(quint32 parentPipeId);

    /** Emitted from the platform context menu — Monitor confirms + removes it. */
    void platformRemoveRequested(quint32 pid);

    /** Emitted when the user double-clicks / edits an image object. */
    void imageDoubleClicked(quint32 imageId);
    /** Emitted from the image context menu — Monitor confirms + removes it. */
    void imageRemoveRequested(quint32 imageId);

    /** Signal emitted when the user double-clicks a platform item */
    void platformDoubleClicked(quint32 pid);
    void pipeDoubleClicked(quint32 pipeId);
    void hangerDoubleClicked(quint32 hangerId);
    /** A no-light zone was double-clicked / asked to be removed from its menu. */
    void zoneDoubleClicked(quint32 zoneId);
    void zoneRemoveRequested(quint32 zoneId);
    /** A zone was dragged: how far in stage metres (the axes the view shows;
     *  the other stays 0). The host moves it as one undo step. */
    void zoneMoved(quint32 zoneId, float dxMetres, float dyMetres, float dzMetres);
    /** The same three for a house area. */
    void houseAreaDoubleClicked(quint32 areaId);
    void houseAreaRemoveRequested(quint32 areaId);
    void houseAreaMoved(quint32 areaId, float dxMetres, float dyMetres, float dzMetres);
    void standDoubleClicked(quint32 standId);
    void sceneryDoubleClicked(quint32 sceneryId);
    void towerDoubleClicked(quint32 towerId);
    /** A power source was double-clicked (host opens the Power Distribution editor). */
    void powerDoubleClicked(quint32 sourceIndex);
    /** A network node was double-clicked (host opens its edit dialog). */
    void networkDoubleClicked(quint32 nodeIndex);
    /** Emitted from the network-node context menu — Monitor confirms + removes it. */
    void networkRemoveRequested(quint32 nodeIndex);
    /** Delete requests for the structural features that lacked a right-click
     *  Delete (truss/platform/image already have theirs above). */
    void pipeRemoveRequested(quint32 pipeId);
    void hangerRemoveRequested(quint32 hangerId);
    void standRemoveRequested(quint32 standId);
    void sceneryRemoveRequested(quint32 sceneryId);
    void towerRemoveRequested(quint32 towerId);
    /** Open the unified studio editor for a studio (frame) group. */
    void studioGroupEditRequested(quint32 groupId);

    /** Signal emitted when the user right-clicks empty canvas space */
    void contextMenuRequested(QPointF scenePos);
    /** "Add one of these, here": what ("fixture", "target", "person") and the
     *  scene point it was asked for. The menus live here, the adding lives in
     *  Monitor, and this is the seam. */
    void addItemRequested(const QString &what, QPointF scenePos);
    /** The footprint overlay went on or off from somewhere other than the Show
     *  menu -- a per-fixture "Show Light Footprint", say -- so the menu's own
     *  tick can follow it. */
    void projectionOverlayChanged(bool on);

    /** Emitted whenever the canvas selection changes, so the toolbar can update
     *  the enabled state of the Group / Ungroup actions. */
    void mapSelectionChanged();

    /** A stage piece was dragged, or shown, hidden or locked from its menu:
     *  what reads from it (the targets' positions, the Rig Overview) follows. */
    void stagePiecesChanged();
    /** Open a stage piece's properties (MonitorProperties::StagePiece). */
    void stagePieceDoubleClicked(int piece);

    /** Fixtures were dropped on the plot from the Inventory panel, at this
     *  scene position. The host places them (it owns layers and undo). */
    void fixturesDropped(const QList<quint32> &fixtureIds, QPointF scenePos);

    /** Emitted when the group structure changes (group / ungroup), so the
     *  Layers tree can rebuild its folders. */
    void mapStructureChanged();
    /** A group was just made by newGroupNow(): the panel puts its name in rename. */
    void groupCreated(quint32 groupId);

    /** Signal re-emitted from TrussItem: add a fixture at offset metres on truss. */
    void addFixtureToTrussRequested(quint32 trussId, float offsetMetres);

    /** Emitted whenever the ruler mapping changes (zoom, pan, resize, POV,
     *  grid metrics, origin) so the ruler widgets can repaint. */
    void rulersChanged();

    /** Emitted on mouse-move over the canvas with the live readout coordinate
     *  (horizontal, vertical) in current grid units, relative to the origin. */
    void cursorReadout(QPointF hv);

    /** Emitted after the stage origin is set via a click-to-place pick. */
    void originPicked();

private:
    /** Aim targets may move: the plot is open, or they stay adjustable. */
    bool targetsFreeOfPlotLock() const 
    { return !m_layoutLocked || m_targetsAdjustableWhenLocked || m_recordingMoves; }
    /** A rubber band passes layer-locked objects by (they're click-through). */
    void dropLayerLockedFromRubberBand();

    /** Push the captureMoveUndo() snapshot as one undo step, if anything moved. */
    void commitMoveUndo();
    /** A free fixture's icon size in mm. */
    QSizeF fixtureIconSizeMm(const MonitorFixtureItem *item) const;
    /** Slide @p fid along what it is on by @p want (mm on the plan, along one
     *  axis; how far across it goes the other way is its feature's); it stays, and is noted, when it cannot get there. */
    void slideMountedFixture(quint32 fid, const QPointF &want);
    /** Align/Distribute's undo: true (and @p rigBefore) with a mounted light. */
    bool beginAlign(const QList<QPair<quint32, MonitorFixtureItem *> > &items, QByteArray *rigBefore);
    /** Its end: undo, the notice of what stayed. Returns how many lined up. */
    int finishAlign(int count, bool mounted, const QByteArray &rigBefore);
    QStringList m_alignStayed;
    /** Store an aligned free fixture's new corner, keeping its height. */
    void storeAlignedFixture(quint32 fid, MonitorFixtureItem *item, const QRectF &iconMm);
    /** A fixture's icon as the plot draws it, in mm. */
    QRectF fixtureIconRectMm(quint32 fid, const MonitorFixtureItem *item) const;
public:
    /** mm from a free (or decked) fixture's stored corner to its centre, the
     *  point the plot centres its icon on and its light comes from
     *  (RigHeads::fixtureCentre()). Zero for a mount whose position is
     *  already its centre. */
    QPointF freeCentreOffsetMm(quint32 fid) const;
private:

    Doc *m_doc;
    QGraphicsScene *m_scene;
    class QGraphicsEllipseItem *m_focusGhost = nullptr;
    class QGraphicsSimpleTextItem *m_focusGhostLabel = nullptr;

    /** Size of the grid. How many horizontal and vertical cells */
    QSize m_gridSize;
    /** The real grid size in cells (15.24 for a 50 ft stage in metres);
     *  m_gridSize is its whole cells. */
    QSizeF m_gridExtent;

    /** Size of a grid cell in pixels */
    int m_cellPixels;

    /** X offset of the grid to keep it centered */
    qreal m_xOffset;

    /** Y offset of the grid to keep it centered */
    qreal m_yOffset;

    /** The unit used by the grid. Meters = 1000mm, Feet = 304.8mm */
    float m_unitValue;

    /** List of Fixture items represented graphically */
    QList <QGraphicsLineItem *> m_gridItems;

    /** Flag to enable/disable the grid rendering */
    bool m_gridEnabled;
    bool m_gridVisible = true;   ///< show/hide the grid LINES (geometry always computed)

    /** Teal stage-centre axes, rebuilt alongside the grid in updateGrid() but
     *  kept out of m_gridItems so their visibility is independent of the
     *  grid toggle above. */
    QGraphicsLineItem *m_centerLineV = nullptr;
    QGraphicsLineItem *m_centerLineH = nullptr;
    bool m_centerLinesVisible = true;

    /** The stage reference marks' lines, ticks and labels (updateStageMarks()).
     *  Each carries its kind in data(0): "centreMark", "centreLine",
     *  "curtainLine", "numberLine". */
    QList<QGraphicsItem *> m_stageMarkItems;
    /** The stage pieces as plot objects (MonitorProperties::StagePiece ->
     *  its item): kept, not rebuilt, so one being dragged stays itself. */
    QHash<int, class StagePieceItem *> m_stagePieceItems;
    /** The apron's own deck, drawn as a deck but picked as the apron piece. */
    PlatformItem *m_apronDeckItem = nullptr;

    /** A thing Plot Layers lists, with what draws it here (last) and what is
     *  picked over that, and its kind's own z. */
    struct PlotThing : PlotStack::Thing
    {
        double z = 0.0;
        QList<QGraphicsItem *> items;
    };
    QList<PlotThing> plotThings() const;
    bool m_drawOrderQueued = false;
    bool m_drawnByList = false;     ///< the z values are applyDrawOrder()'s
    int  m_rigUndoDepth = 0;        ///< withRigUndo() inside withRigUndo(): one step
    bool m_rigStepOpen = false;     ///< openRigStep() took a picture: rigStep() entries are in it
    PlatformItem *newPlatformItem(class StagePlatform *p);
    /** A stage piece being dragged: the rig before it, and how far the
     *  piece's line was from the pointer when it was taken hold of. */
    QByteArray m_stageDragBefore;
    /** The rig when a fixture's facing began to turn (one undo per turn). */
    QByteArray m_facingBefore;
    double m_stageDragOffset = 0.0;
    void stagePieceDragStarted(int piece, const QPointF &scenePos);
    void stagePieceDragMoved(int piece, const QPointF &scenePos);
    void stagePieceDragFinished(int piece, bool moved);
    /** Reshape and place the stage pieces' items (updateStageMarks()). */
    void updateStagePieceItems();
    void buildStagePieceMenu(class QMenu *menu, int piece, bool inList);

    /** Number of sub-divisions drawn inside each grid cell */
    int m_gridSubdivisions;

    /** Flag indicating whether the layout is locked (fixtures not movable) */
    bool m_layoutLocked;

    /** Snap-to-grid level (0 = off, 1 = full, 2 = 1/2, 4 = 1/4) */
    int m_snapDivisions;

    /** Path to the view background image */
    QString m_backgroundImage;

    QPixmap m_bgPixmap;

    QGraphicsPixmapItem *m_bgItem;

    /** Map of the rendered MonitorFixtureItem with their ID */
    QHash <quint32, MonitorFixtureItem*> m_fixtures;
    /** Hidden after being shown: the fixtures' values rest (MonitorFixtureItem::setValuesLive()) */
    bool m_valuesResting = false;
    /** paceValues(): the fixtures waiting for the next live frame, the
     *  frame's timer, and what a frame of the plot costs to paint (an
     *  average, ms) */
    QSet<quint32> m_pacedFixtures;
    QTimer *m_paceTimer = nullptr;
    double m_paintMs = 0.0;
    QRectF m_lastBand;      ///< Q201: the last rubber band (scene)

    /** Interactive truss items keyed by truss ID. */
    QHash <quint32, TrussItem*> m_trussItems;

    /** Interactive platform items keyed by platform ID. */
    QHash <quint32, PlatformItem*> m_platformItems;
    QHash <quint32, PipeItem*> m_pipeItems;
    QHash <quint32, StandItem*> m_standItems;
    QHash <quint32, SceneryItem*> m_sceneryItems;
    QHash <quint32, TowerItem*> m_towerItems;
    QHash <quint32, class HangerItem*> m_hangerItems;
    QList<class ZoneItem*> m_zoneItems;

    /** Power-source markers, indexed positionally to PowerDistribution::sources(). */
    QList <PowerSourceItem*> m_powerSourceItems;

    /** Network-node markers, indexed positionally to NetworkTopology::nodes(). */
    QList <NetworkNodeItem*> m_networkNodeItems;

    /** Wireless receiver markers, and (same index) the dashed line each one
     *  has back to its transmitter. */
    QList <NetworkReceiverItem*> m_networkReceiverItems;
    QList <QGraphicsLineItem*> m_networkLinks;

    /** Cable-run polylines, shown in the Network overlay. */
    QList <NetworkRunItem*> m_networkRunItems;
    bool m_showNetworkRuns = false;
    QTimer *m_runsTimer = nullptr;

    /** Interactive target marker items keyed by target ID. */
    QHash <quint32, TargetItem*> m_targetItems;
    bool m_targetsOnLightPending = false;   ///< updateTargetsOnLight() queued a rebuild
    bool m_targetScopeAll = true;
    QSet<quint32> m_targetScope;
    QList<quint32> m_throwing;      ///< setThrowing()
    /** Targets this view has seen (to tell a new one) and the ones placed
     *  since the show opened: drawn whatever the scope. */
    QSet<quint32> m_knownTargets;
    QSet<quint32> m_placedTargets;
    bool m_targetsSeen = false;
    /** Show or hide each target item: its layer, Stage only, the scope. */
    void refreshTargetVisibility();

    /** Placeable image items keyed by image ID. */
    QHash <quint32, MonitorImageItem*> m_imageItems;

    /** Aim-line overlays (rebuilt on selection change). */
    QList <QGraphicsLineItem*> m_aimLines;

    /** Truss-attachment tether overlays (rebuilt whenever a bound fixture or
     *  its truss moves). See updateTrussAnchorLines(). */
    QList <QGraphicsLineItem*> m_trussAnchorLines;

    /** FollowSpot current-position pin (circle + crosshair), created lazily. */
    QGraphicsEllipseItem    *m_fsPinCircle = nullptr;
    QGraphicsLineItem       *m_fsPinH      = nullptr;
    QGraphicsLineItem       *m_fsPinV      = nullptr;
    QGraphicsSimpleTextItem *m_fsPinLabel  = nullptr;  ///< "no joystick" warning
    /** The follow-spot overlay (updateFollowSpotOverlay()). */
    QList<QGraphicsItem *> m_followItems;

    /** Scene whose palette→target links are shown as aim lines.
     *  invalidId() means no scene is active → no lines drawn. */
    quint32 m_activeSceneId = Function::invalidId();
    /** Guards against re-queueing an aim-line rebuild that is already pending
        (a joystick tick emits functionChanged once per fixture per channel). */
    bool m_aimLinesUpdatePending = false;

    /** Truss IDs that were highlighted (cursor over them) at the moment of the
     *  last mouse release.  Populated in mouseReleaseEvent, consumed in
     *  slotFixtureMoved to bind fixtures to the truss the user visually dropped
     *  them onto — more reliable than comparing fixture-centre geometry. */
    QSet<quint32> m_droppedOnTrussIds;

    /** View-coordinate mouse position at the start of the current press,
     *  recorded unconditionally in mousePressEvent. mouseReleaseEvent
     *  compares this against the release position to tell an actual drag
     *  from a bare click/select before running its cross-kind persistence
     *  sweep — otherwise every plain click would re-persist (and dirty) the
     *  current selection's positions for no reason. */
    QPoint m_pressViewPos;
    /** The press has gone the drag distance with an item under it: only then
     *  does anything move (see mouseMoveEvent()). */
    bool m_dragBegun = false;
    quint32 m_zoneDragId = UINT_MAX;    //!< the no-light zone (or house area) being dragged
    bool m_zoneDragHouse = false;       //!< m_zoneDragId is a house area
    QList<class ZoneItem*> m_houseItems;
    QPointF m_zoneDragStart;            //!< scene point where the drag took hold

    /** The press landed on something the plot holds still -- the plot is
     *  locked, or the object, its layer or its folder is. Until the release,
     *  no move reaches the scene and no drop is stored: a held object must
     *  never be snapped, pushed off a neighbour or re-read from an elevation
     *  (a locked drag once threw a riser two decks away). */
    bool m_dragRefused = false;
    /** The refusal was already said on the status line, this press. */
    bool m_dragRefusedNoted = false;
    /** The press was on an object on a locked layer: the status line names
     *  the layer lock, not the object's own. */
    bool m_pressOnLockedLayer = false;
    /** The locked light whose facing is being turned: it takes the mouse until
     *  the release, and otherwise none. */
    quint32 m_lockedTurning = UINT_MAX;
    /** The press was on a locked thing (pickAt()): the release picks it,
     *  unless it dragged -- a drag there rubber-bands, or moves what is under. */
    bool m_pressPicksLocked = false;
    static std::function<bool(const QString &)> s_mountMoveAsker;
    QString m_pressMountedOn;           ///< a mounted light was pressed: its feature
    /** Whether a drag on @p item may move it: its own movable rule. */
    static bool itemDraggable(const QGraphicsItem *item);

    /** Where a fixture is, whatever holds it: its position in the top view, the
     *  one stored (height too), its mount and its Layers group. */
    struct FixturePlace {
        QPointF real;
        QVector3D stored;
        FixtureRigProps mount;
        quint32 group = 0;
    };
    /** Where @p fid is now. */
    FixturePlace fixturePlace(quint32 fid, const MonitorFixtureItem *item) const;
    /** Put it back there. */
    void restoreFixturePlace(quint32 fid, const FixturePlace &was);
    /** Tagged undo entry — covers fixture moves, truss moves and stage-feature
     *  pastes so that Ctrl+Z replays operations in the order they were
     *  performed. */
    struct UndoEntry {
        enum Type { FixtureMove, TrussMove, PlatformMove, TargetMove,
                    /** A line target's points: (position, points) before. */
                    TargetLineEdit,
                    FeaturePaste,
                    /** Towers, stands, booms, scenery, power sources and
                     *  network nodes: (kind, id) -> old origin, metres. */
                    ItemMove,
                    /** Anything else -- a dialog, a studio edit: the whole
                     *  rig as it was (rigBefore), put back by the Monitor. */
                    RigEdit,
                    /** "Duplicate Setup to...": dupUndo puts it all back. */
                    DuplicateSetup,
                    /** Targets moved in a blocking set (BLOCKING.md): their
                     *  override in blockingSet as it was. */
                    TargetBlock,
                    /** Put back by its own function (callback). */
                    Callback } type;
        /** Entries recorded by ONE drag share a batch (0 = on its own), and
         *  one Ctrl+Z undoes the whole batch -- a Select All drag records one
         *  entry per kind it moved. */
        int batch = 0;
        QList<QPair<QString, quint32> > itemKeys;     ///< type == ItemMove
        QList<QPointF>                  itemOrigins;  ///< type == ItemMove, parallel
        QHash<quint32, FixturePlace> fixturePlaces; ///< type == FixtureMove
        QHash<quint32, QVector3D> trussOrigins;     ///< type == TrussMove
        QHash<quint32, QPointF>   platformOrigins;  ///< type == PlatformMove (metres)
        QHash<quint32, QPointF>   targetPositions;  ///< type == TargetMove (metres)
        QHash<quint32, float>     targetZ;          ///< type == TargetMove (metres)
        QHash<quint32, QPair<QVector3D, QVector<QVector3D> > > targetLines; ///< TargetLineEdit
        // type == FeaturePaste: IDs created by a paste, removed on undo.
        QList<quint32> pastedTrussIds;
        QList<quint32> pastedPlatformIds;
        QList<quint32> pastedTargetIds;
        QList<quint32> pastedPaletteIds;
        QList<quint32> pastedFixtureIds;
        QList<quint32> pastedGroupIds;      ///< fixture groups
        QByteArray rigBefore;                       ///< type == RigEdit
        std::function<void()> callback;             ///< type == Callback
        std::function<void()> redo;                 ///< does it again after the undo, optional
        std::function<bool()> done;                 ///< type == Callback, optional: whether it stands
        bool designOnly = false;                    ///< undo/redo only in Design
        bool beforeLock = false;                    ///< made before the show's patch was locked
        StructureDuplicate::Undo dupUndo;           ///< type == DuplicateSetup
        quint32 blockingSet = 0;                    ///< type == TargetBlock
        QHash<quint32, StageTarget::Blocked> targetBlocked; ///< type == TargetBlock
        QHash<quint32, QHash<quint32, StageTarget::Blocked>> targetMoves; ///< TargetMove: where cues moved it
        quint64 treeStep = 0;                       ///< a Callback that undoes this Show Tree step
    };
    bool m_patchWasLocked = false;
    std::function<void(const QByteArray &)> m_rigRestorer;
    std::function<QByteArray()> m_rigSnapshotter;
    QList<UndoEntry> m_moveUndo;
    /** Steps undone that can be done again, newest last; a new step clears it. */
    QList<UndoEntry> m_moveRedo;
    /** Undo and Redo of a step from before the patch was locked ask first;
     *  neither does anything while they do. */
    bool unlockedToGoBack(const QString &what);
    bool m_askingToGoBack = false;
    QElapsedTimer m_lastEdit;     ///< since the last step was put on the undo stack
    bool m_redoing = false;       ///< in redoLast(): a push keeps m_moveRedo
    int m_undoBatch = 0;          ///< last batch number handed out
    int m_openUndoBatch = 0;      ///< the drag in progress's batch, 0 = none
    bool m_quietMoves = false;    ///< quietMoves()
    /** Record an undo entry (in the open batch, if any), keeping the last 50. */
    void pushUndo(UndoEntry e);
    /** Put back what one entry recorded. */
    void undoOne(const UndoEntry &entry);
    /** Whether a rig snapshot (m_rigSnapshotter) holds all @p entry changed:
     *  undone, it can be done again by putting the snapshot back. */
    static bool rigStep(const UndoEntry &entry);

    /** Set by mouseDoubleClickEvent; suppresses the viewClicked emission on
     *  the paired mouseReleaseEvent so it doesn't immediately close the editor
     *  that the double-click just opened. */
    bool m_suppressNextViewClick = false;

    /** Selection snapshot taken at mousePressEvent time, before Qt's default
     *  handler clears the selection. Used by mouseDoubleClickEvent to restore
     *  a multi-selection that was active when the user double-clicked. */
    QList<QGraphicsItem *> m_savedSelection;
    bool m_targetsAdjustableWhenLocked = false;
    bool m_recordingMoves = false;      ///< Record Moves in Cue: the plot's lock holds homes, not a cue's moves

    /** Positions snapshot taken at move-start, committed to m_moveUndo on
     *  drop if anything actually moved. */
    QHash<quint32, FixturePlace> m_pendingMoveUndo;

    /** Guards extendSelectionToGroups() against the re-entrant selectionChanged
     *  it triggers while adding group-mates to the selection. */
    bool m_extendingSelection = false;
    /** "Click again": the member of a selected group a press landed on, and
     *  where -- picked out on a release that did not drag. */
    QGraphicsItem *m_clickAgainItem = nullptr;
    QPoint m_clickAgainPos;
    void clickAgainToPickOut(QGraphicsItem *item);

    /** Current point of view (Top = editable default). */
    ViewPOV m_pov = PovTop;
    bool    m_showOrientationLabels = true;   ///< edge stage-direction labels

    /** Paint the edge stage-direction labels on the viewport. */
    void drawOrientationLabels();

public:
    /** Show or hide the fixtures that are MOUNTED on a structure, so a truss or
     *  riser covered by its own fixtures can still be clicked. Free-standing
     *  fixtures always stay visible. Hidden fixtures are only undrawn, not
     *  changed. */
    void setMountedFixturesVisible(bool on);
    bool mountedFixturesVisible() const { return m_showMountedFixtures; }

    /** A fixture is hung on the truss or pipe, or stood on the deck, it is
     *  dropped over only when Shift is held as it is dropped ("this gets
     *  really complicated with features at different levels .. use a shift
     *  drag/drop"); a plain drag only moves it. attachHeld() says whether
     *  this drop attaches; setAttachOnDrop(true) makes every drop attach, as
     *  if Shift were held (tests, which cannot hold a key over a call). */
    void setAttachOnDrop(bool on) { m_attachOnDrop = on; }
    bool attachHeld() const;
    /** A fixture dropped at @p mmCentre (its centre, mm): into the fountain
     *  there (on its base or inner wall, in its group), or out of the one it
     *  was in. True when it is in a fountain now (pixelpathdecor.cpp). */
    bool dropIntoFountain(quint32 fid, const QPointF &mmCentre);
    /** The attach (green) / escape (red) borders of the fixtures being
     *  dragged, as a drop now would leave them. */
    void updateDragBorders();
    /** In the top view, mark the fixtures with a structure above them as
     *  underneath it (MonitorFixtureItem::setBeneath()). */
    void refreshBeneath();

    /** Shade, in the top view, where the SELECTED moving heads cannot aim.
     *
     *  Measured at subject height -- aimSubjectHeight() above whatever deck is
     *  there -- because that is where a follow-spot is pointed. With several
     *  heads selected, only what NONE of them can reach is shaded: the gap in
     *  coverage, not the union of every blind spot. Rebuilt whenever the
     *  selection, a mount or the stage changes, so re-rigging a head (standing
     *  on a tower vs hung under a bar) shows its effect immediately. */
    void setReachOverlayVisible(bool on);
    bool reachOverlayVisible() const { return m_reachVisible; }

    /** Draw where the SELECTED heads' beams land -- the cone cut by the floor
     *  or the deck under it, in the head's own colour. Top view only: it is a
     *  question about ground you are looking down on. */
    void setProjectionOverlayVisible(bool on);
    bool projectionOverlayVisible() const { return m_projectionVisible; }

    /** Show what a structure's count bubble stands for: draw the fixtures it
     *  hides, and stand a named tag beside the stack for each one. The
     *  fixtures themselves sit on top of each other -- "I can't select which
     *  one I want" -- so the TAG is the thing you click. Cleared by the next
     *  selection. */
    void revealBuriedFixtures(const QString &kind, quint32 id);

    /** Pick one of the fixtures a bubble revealed: it alone is selected, and
     *  it alone keeps its footprint drawn. */
    void focusRevealedFixture(quint32 fid);

    /** The fixtures a bubble is currently showing, in the order their tags are
     *  drawn, and which one is picked (-1 = none yet). */
    QList<quint32> revealedFixtures() const;

    /** Where one revealed fixture's tag sits, in scene coordinates: the click
     *  target that stands in for a fixture buried under the others. Empty when
     *  that fixture has no tag on show. */
    QRectF revealTagRect(quint32 fid) const;
    qint64 revealedFocus() const { return m_revealFocus; }

    /** Draw where ONE fixture's light lands, independently of the selection --
     *  the per-fixture entry behind "Show Light Footprint". */
    void setFixtureFootprintShown(quint32 fid, bool on);
    bool fixtureFootprintShown(quint32 fid) const { return m_footprintFixtures.contains(fid); }

    /** The same, for every fixture a structure carries. */
    void setStructureFootprintsShown(const QString &kind, quint32 id, bool on);
    bool structureFootprintsShown(const QString &kind, quint32 id) const;

    /** And for any set of heads at all -- a folder in the Layers list, a
     *  selection, whatever asked. */
    void setFootprintsShown(const QList<quint32> &fids, bool on);
    bool footprintsShown(const QList<quint32> &fids) const;

    /** The fixtures filed under a Layers folder or studio group. */
    QList<quint32> fixturesInGroup(quint32 gid) const;

    /** Where a fixture's beam lands RIGHT NOW, in scene pixels (top view): its
     *  cone's edge rays followed down to the floor or the deck they meet. Empty
     *  when nothing lands -- a head pointed level or up, or a fixture with no
     *  declared beam at all. */
    QPolygonF fixtureProjection(quint32 fid) const;

    /** Which way fixture @a fid throws its light now: its pan and tilt when
     *  it has them, else the rule the 3D views use (RigHeads::fixedThrow) --
     *  out of a chosen face, a riser or a deck, down off a truss. False when
     *  there is no answer (rigged Inside). */
    bool throwDirection(quint32 fid, QVector3D &dir) const;

    /** RC8: what lit lasers and star lasers throw, on the Top plot -- each
     *  star where it lands (the floor, a deck, the cyc's line), laser
     *  beams as pencil lines out to theirs -- for every LIT one, not just
     *  the selection, in its live colour and level. Show ▸ Laser & star
     *  output; on by default. */
    void setEmissionOverlayVisible(bool on);
    bool emissionOverlayVisible() const { return m_emissionVisible; }
    /** Where @a fid's stars or beams land now, world metres (x, y); empty
     *  when it is dark or draws none. For the tests. */
    QVector<QPointF> emissionLandings(quint32 fid) const { return m_emissionLandings.value(fid); }
    /** The colour they are drawn in. */
    QColor emissionColour(quint32 fid) const { return m_emissionColours.value(fid); }
    /** Rebuild them now (they follow the live values about 15 times a
     *  second). */
    void rebuildEmissionOverlay();

    /** Every part of the stage this head can put light on: the deck and the
     *  platform tops, sampled, keeping the points its pan and tilt can actually
     *  reach. This is what "show me its footprint" means for a head that moves
     *  -- the instantaneous cone answers "where is it pointed", which is a
     *  different question and a much smaller shape. Null when the fixture
     *  cannot move (its cone IS its coverage) or cannot reach anything.
     *
     *  @param cellMetres  size of one sample square, for scaling the image. */
    QImage fixtureCoverage(quint32 fid, double *cellMetres) const;

private:
    void scheduleReachOverlay();
    void rebuildReachOverlay();
    void rebuildProjectionOverlay();
    void rebuildRevealTags();
    void clearRevealState();
    bool m_projectionVisible = false;
    QSet<quint32> m_revealedFixtures;      ///< shown despite being buried
    QList<quint32> m_revealOrder;          ///< the same, in tag order
    QString m_revealKind;                  ///< the structure whose bubble did it
    quint32 m_revealId = 0;
    qint64 m_revealFocus = -1;             ///< picked fixture, -1 = none (id 0 is real)
    QSet<quint32> m_footprintFixtures;     ///< asked for by name, not by selection
    bool m_settingRevealSelection = false;
    QList<class QGraphicsItem *> m_revealTags;
    QList<class QGraphicsPathItem *> m_projectionItems;
    // RC8: the lasers' and star lasers' output (setEmissionOverlayVisible()).
    bool m_emissionVisible = true;
    QTimer *m_emissionTimer = nullptr;
    QList<class QGraphicsPathItem *> m_emissionItems;
    QHash<quint32, QVector<QPointF> > m_emissionLandings;
    QHash<quint32, QColor> m_emissionColours;
    QString m_emissionSignature;           ///< what was drawn: unchanged, no redraw
    QList<quint32> m_emissiveFixtures;     ///< the lasers and star lasers in the show
    bool m_emissiveStale = true;
    QList<class QGraphicsPixmapItem *> m_coverageItems;
    class QGraphicsPixmapItem *m_reachItem = nullptr;
    bool m_reachVisible = false;
    bool m_reachUpdatePending = false;

    bool m_showMountedFixtures = true;
    bool m_attachOnDrop = false;        ///< setAttachOnDrop()
    int  m_viewRotation = 0;   ///< plot turn on screen, 0..3 quarter turns clockwise (0 off the plan)
    int  m_savedRotation = 0;  ///< the saved plot turn; applies to the plan only

    /** Counter-rotate every text item so labels stay upright while turned. */
    void refreshLabelRotations();
    /** Tell every fixture item the view's zoom and turn (setViewHint()). */
    void refreshFixtureViewHints();

    /** True while an update*() method is deleting+recreating items. Guards
     *  extendSelectionToGroups from dynamic_cast-ing half-deleted items when
     *  QGraphicsScene::removeItem fires selectionChanged mid-teardown. */
    bool m_itemsRebuilding = false;
    int  m_offGridCount = -1;      ///< last emitted off-grid tally (-1 = never)

    /** Fixtures hidden because they bury the structure they are mounted on.
     *  Consulted by fixtureItemShouldBeVisible(); rebuilt per view change. */
    QSet<quint32> m_buriedByOwnFixtures;
    /** Count badges, keyed "kind:id". */
    QHash<QString, class QGraphicsItemGroup *> m_countBadges;
    /** The lights each of them stands for. */
    QHash<QString, QList<quint32> > m_countedFixtures;
    /** The number on @p key's badge: "17", or "3/4" when some are picked. */
    void writeCount(const QString &key);

    /** The picked lights (highlightFixtures()), and what they are called:
     *  looked up again when m_pickNamesStale. */
    QSet<quint32> m_picked;
    PickNames m_pickNames;
    bool m_pickNamesStale = true;
    /** Where the last frame's rings and names were: once they move, all of
     *  the plot is drawn again. */
    QList<QRectF> m_pickPlaces;
    /** The rings round the counts that hide picked lights, and the names. */
    void drawPickMarks(QPainter *painter);
    bool picksMarked() const;

    /** The lights the plot's own selection takes in: the selected ones and,
     *  with @a counted, those behind the count of a structure selected with
     *  its parts (hidden, they can't be selected themselves). */
    QList<quint32> lightsSelected(bool counted) const;
    /** The groups a selected item brings whole: a structure's own parts, a
     *  built assembly. */
    QSet<quint32> groupsSelectedWhole() const;
    /** At the last press: lightsSelected(), and whether it was with Ctrl or
     *  Shift. */
    QList<quint32> m_pressLights;
    bool m_pressAdds = false;
    /** Whether @p viewPos (viewport pixels) is on @p badge's disc as drawn. */
    bool countBadgeHit(class QGraphicsItemGroup *badge, const QPoint &viewPos) const;

    /** Above this fraction, a structure's fixtures are replaced by a count. */
    static constexpr double kBuryThreshold = 0.40;

    /** Zoomed in at least this far (1 = the whole stage), those with room to
     *  be clicked are drawn after all. */
    static constexpr double kShowLightsZoom = 1.5;
    /** Which of @p fids, on a structure that takes clicks over @p structure
     *  (screen pixels), can each be clicked at this zoom. */
    QSet<quint32> fixturesPickableAtZoom(const QList<quint32> &fids,
                                         const QRegion &structure) const;
    /** The zoom changed: recount soon, if it could matter. */
    void scheduleCountsForZoom();
    QSet<quint32> m_shownByZoom;        ///< crowded, but drawn at this zoom
    bool m_anyCrowded = false;          ///< a structure is over kBuryThreshold
    bool m_keptWhileSelected = false;   ///< one is drawn only as it is selected
    bool m_zoomCountsPending = false;
    double m_countsZoom = 1.0;          ///< the zoom the counts were made at

    /** ...or this many fixtures deep on the same footprint. Eight strips up a
     *  step's face land on ONE spot from above: their union is a single strip,
     *  so coverage alone can never speak for them, while their summed area is
     *  13x that. Piled up they are unreadable individually anyway, which is the
     *  same reason for replacing them with a count. */
    static constexpr double kStackFactor = 2.0;

    /** True while a "click to place 0,0" pick is armed (beginPickOrigin). */
    bool m_pickingOrigin = false;

    /** Free string anchors: the handles (made once, hidden when unused), the
     *  string being laid, a handle drag in progress, the rig before it. */
    FreeStringHandles *m_stringHandles = nullptr;
    quint32 m_addAnchorFid = UINT_MAX;
    quint32 m_stringDragFid = UINT_MAX;
    int m_stringDragIndex = -1;
    bool m_stringDragMoved = false;
    QPointF m_stringDragStartScene;
    QByteArray m_stringDragBefore;
    bool m_stringCursor = false;
    bool m_swallowContextMenu = false;
    QElapsedTimer m_lastAnchorAdd;     ///< a click that placed an anchor, and where
    QPoint m_lastAnchorAddPos;
    /** A press on the plot that is the free string's: placing an anchor,
     *  or a handle grabbed. True when it took it. */
    bool stringPress(QMouseEvent *event);
    /** The free string's anchors to edit: its own, or the default ones it
     *  is drawn with until it has some (they become its own). */
    QVector<StringAnchor> editableAnchors(quint32 fid) const;
    /** Set them, redraw, and (with @p before) record one undo step. */
    void putAnchors(quint32 fid, const QVector<StringAnchor> &anchors, const QByteArray &before);
    /** The handle under @p scenePos of the free string shown, or -1. */
    int stringHandleAt(const QPointF &scenePos) const;
    /** May its anchors be moved now (plot and layer locks, Top/Front/Side)? */
    bool stringEditable(quint32 fid) const;
    /** The right-click menu of handle @p index. */
    void stringHandleMenu(int index, const QPoint &globalPos);

    /* Stretch and rotate handles (shapehandles.h): on a platform, a truss
       or a piece of scenery selected on its own, from above, a box at each
       end and side and a knob to turn it; on a group, the knob alone. Shown
       only while nothing holds the selection still (itemHolds()). One drag
       is one undo step. */
    ShapeHandles *m_shapeHandles = nullptr;
    StageShape::Handle m_shapeDragHandle = StageShape::NoHandle;
    StageShape m_shapeDragStart;        ///< the shape at the press
    StageShape m_shapeDragNow;          ///< what the drag makes it
    double m_shapeLastAngle = 0.0;      ///< the pointer's angle at the last move
    double m_shapeTurned = 0.0;         ///< degrees turned since the press, unwrapped
    bool m_shapeDragMoved = false;
    bool m_shapeSwinging = false;       ///< a line's end dragged: it can turn about the other end
    bool m_shapeCaught = false;         ///< the swung end sits on another end
    QVector<QPointF> m_shapeOtherEnds;  ///< plan metres: the ends a swung end snaps to
    bool m_shapeCursor = false;
    bool m_shapeRefreshPending = false;  ///< a look again after a rebuild is on its way
public:
    /** The handles shown now, or null. */
    ShapeHandles *shapeHandles() const;
    /** What the handles stand for: the one stage feature selected (its
     *  footprint, with ends and sides that stretch), a whole selection of
     *  several (kind "selection": its box, turned only), or invalid when
     *  there are none -- nothing selected that turns, an elevation, Operate,
     *  or something in the selection held still by its own lock, its
     *  folder's, its layer's or the plot's. @a why gets the reason, and
     *  @a held the one structure selected when only a lock stops it. */
    StageShape shapeTarget(QString *why = nullptr, StageShape *held = nullptr) const;
    /** Show, move or hide the handles for the selection as it is now. */
    void refreshShapeHandles();
    /** The readout while a handle is dragged, in Settings' unit: the size
     *  it will be, or the angle it will face. */
    QString shapeReadout(const StageShape &s, bool turning) const;
    /** The lock line under a selected structure that a lock holds still,
     *  or empty. */
    QString shapeHeldReason() const;
    /** The hover tip of the handle under viewport point @p viewPos: what a
     *  drag on it does and its keys; empty off the handles. */
    QString shapeHandleTip(const QPoint &viewPos) const;
private:
    /** Plan metres: every other line's ends and every deck's corners, for a
     *  swung end to snap to. */
    QVector<QPointF> shapeSnapEnds(const StageShape &except) const;
    /** A press on a handle: the drag is the handle's. True when it took it. */
    bool shapePress(QMouseEvent *event);
    void shapeDragTo(const QPointF &scenePos, Qt::KeyboardModifiers mods);
    void shapeDragEnd(Qt::KeyboardModifiers mods);
    /** The angle the knob, dragged by @p turned degrees, leaves it at:
     *  15-degree steps of where it faces (of the turn, for a selection),
     *  unless @p free (Alt held). */
    double shapeTurnTarget(double turned, bool free) const;
    /** Metres a stretch rounds to: the plot's Snap step, 0 with Alt held. */
    double shapeSnapStep(Qt::KeyboardModifiers mods) const;
    /** World metres to the plot's scene, and back, from above. */
    QPointF planToScene(const QPointF &m) const;
    QPointF sceneToPlan(const QPointF &sp) const;
    QPolygonF planToScene(const QPolygonF &poly) const;

public:
    /* Group ▸ (docs/features/lighting-studio.md "Grouping stage features"):
       the plot's own groups -- folders in Plot layers -- from a right-click
       on the plot, an object, or a Studio canvas. */
    /** Fill @p menu (the Group submenu) for @p objects: GroupMenu's, as
     *  everywhere, with Ctrl+G on the one it makes. What a locked group,
     *  layer or plot stops is greyed with the reason. */
    void fillGroupMenu(class QMenu *menu, const QList<QPair<QString, quint32> > &objects);
    /** Why @p objects can't go in a Stage Group together, or empty: lights
     *  in different Stage Groups or on different features would be pulled
     *  out of their places. Whole Stage Groups, and features, nest. */
    QString placesDiffer(const QList<QPair<QString, quint32> > &objects) const;
    /** Ctrl+G: what Group ▸ offers first. A new Stage Group, or for lights
     *  in different places the New Fixture Group window. */
    void groupNow(const QList<QPair<QString, quint32> > &objects);
    /** The New Fixture Group window on the lights among @p objects. */
    void newFixtureGroupFrom(const QList<QPair<QString, quint32> > &objects);
    /** A light joined or left a Stage Group that cues use: change them, keep
     *  their old lights, or take the plot change back
     *  (ShowTreeController::setStageAsker()). */
    ShowTreeController::StageAnswer askStageChange(const QList<ShowTreeController::StageChange> &changes);
    /** Why @p objects cannot be regrouped now (the plot, or one of their
     *  layers or folders, locked), or empty. */
    QString groupingBlocked(const QList<QPair<QString, quint32> > &objects) const;
    /** Why @p objects cannot go into group @p gid (it, a folder above it or
     *  its layer locked), or empty. */
    QString groupTargetBlocked(quint32 gid) const;
    /** The layer @p objects are on (the most of them; the active one when
     *  none is known). */
    quint32 objectsLayer(const QList<QPair<QString, quint32> > &objects) const;
    /** The groups @p objects can be added to: on their layer, not an
     *  assembly, not one under what is being moved. */
    QList<quint32> groupsToAddTo(const QList<QPair<QString, quint32> > &objects) const;
    /** Put @p objects in a new group named @p name; its id, or 0. A
     *  structure goes with what is on it, a folder chosen whole nests
     *  whole. One undo step. */
    quint32 newGroupFrom(const QList<QPair<QString, quint32> > &objects, const QString &name);
    /** newGroupFrom() with an automatic name, no dialog (Ctrl+G, Group ▸ New
     *  Group); emits groupCreated() so Plot layers can rename it in place. */
    quint32 newGroupNow(const QList<QPair<QString, quint32> > &objects);
    /** A new group where group @p gid is, with that one in it, whole; its id,
     *  or 0. One undo step; emits groupCreated(). */
    quint32 newGroupAround(quint32 gid);
    /** Add @p objects to group @p gid; how many moved. One undo step. */
    int addToGroup(const QList<QPair<QString, quint32> > &objects, quint32 gid);
    /** Take @p objects out of the group they are in (one level out, on the
     *  same layer); how many moved. One undo step. */
    int removeFromGroup(const QList<QPair<QString, quint32> > &objects);
    /** Take the group @p gid, whole, out of the group it is in (one level out). */
    bool moveGroupOut(quint32 gid);
    /** The group @p kind / @p id is filed in, as Plot layers shows it. */
    quint32 filedGroupOf(const QString &kind, quint32 id) const;
private:
    /** addToGroup() without the undo step or the redraw. */
    int fileInGroup(const QList<QPair<QString, quint32> > &objects, quint32 gid);

    /** "Stage view" — hide fixtures/targets/power, keep only stage features. */
    bool m_stageOnly = false;

    /** Topmost item at a scene point, skipping ghosted (locked, faint) fixtures
     *  so a double-click pick reaches the structure beneath one. */
    QGraphicsItem *topPickableAt(const QPointF &scenePos) const;

    /** What a click, a double-click or a right-click at a scene point means:
     *  topPickableAt()'s, or the locked thing drawn over it -- a lock keeps a
     *  thing from moving, not from being picked. Something unlocked under a
     *  locked thing still wins when it is the smaller of the two (a light
     *  under a locked truss, not the deck under a locked step), and a
     *  no-light zone or a house area on bare plot wins over a locked one. */
    QGraphicsItem *pickAt(const QPointF &scenePos) const;
    /** @p top (a top-level item) takes no click of its own: its layer is
     *  locked, or it is a light with its own lock. */
    static bool heldFromClicks(const QGraphicsItem *top);

    /** Origin offset (in current grid units) for the horizontal / vertical
     *  ruler axes, given the current POV. */
    qreal originUnitsH() const;
    qreal originUnitsV() const;
};

/** @} */

#endif // MONITORGRAPHICSVIEW_H
