/*
  Q Light Controller Plus
  structurestudioview.h

  Lighting Studio — structure canvas. An orthographic Top/Front/Side view of a
  single rigging STRUCTURE (a Stand + its booms/bars, a Tower + its shelves, or a
  Truss + its base plate) with the fixtures mounted on it drawn in place. Unlike
  StudioPlaneView (which works in a studio group's LOCAL frame), this projects
  WORLD coordinates, so it can show any placeable structure and everything on it.

  Projection (metres → in-plane a,b):
    - Top   : a = X (stage right +),  b = Y (upstage +, screen-down)
    - Front : a = X,                  b = Z (height, screen-up)
    - Side  : a = Y,                  b = Z (height, screen-up)
    - Back  : the Front projection seen from upstage: the same a = X, b = Z,
              with the screen's horizontal running the other way (see
              planeToScreenVec()), so stage left is on the left.

  Slice 1 is a read-only reference drawing; dragging/adding land in later slices.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef STRUCTURESTUDIOVIEW_H
#define STRUCTURESTUDIOVIEW_H

#include <QPainterPath>
#include <QWidget>
#include "../qlcui_export.h"
#include <cmath>
#include <cstring>
#include <QImage>
#include <QTransform>
#include <functional>
#include <memory>
#include <atomic>
#include <QVector2D>
#include <QVector3D>
#include <QColor>
#include <QList>
#include <QSet>
#include <QHash>
#include <QPair>
#include <QVector>
#include <QVarLengthArray>
#include <QPolygonF>
#include <climits>
#include <QElapsedTimer>
#include "movespeed.h"

#include "beamoptics.h"
#include "figureshadow.h"
#include "rhiraster.h"
#include "stageplatform.h"
#include "scenery.h"

#include "fixture.h"   // Fixture::invalidId() -- the "no fixture" marker
#include "truss.h"     // FixtureRigProps::Face
#include "beamocclusion.h"
#include "pickmark.h"
#include "lightmap.h"

class Doc;

/** \addtogroup ui_mon DMX Monitor
 * @{
 */

class QLC_UI_EXPORT StructureStudioView : public QWidget
{
    Q_OBJECT

public:
    enum Kind  { StandKind = 0, TowerKind = 1, TrussKind = 2,
                 PlatformKind = 3, PipeKind = 4, GroupKind = 5,
                 /** The WHOLE rig rather than one object: every structure and
                  *  every placed fixture, for an overview. Read-only. */
                 StageKind = 6,
                 /** A cyclorama or other scenery: a surface, drawn in the
                  *  overview, carrying no fixtures. */
                 SceneryKind = 7 };
    /** Top/Front/Side are the axis-aligned working planes -- each drops one
     *  world axis, which is exactly why a screen point can be turned back into
     *  a world one and fixtures can be DRAGGED in them.
     *
     *  Angled is an axonometric look from above and to the side. It is
     *  VIEW-ONLY: at an angle a screen point maps to a ray rather than a point,
     *  so there is no honest inverse and dragging is refused rather than
     *  silently moving the wrong thing.
     *
     *  Back is the Front elevation seen from behind, looking downstage: the
     *  same two axes (X across, Z up), with stage left on the LEFT of the
     *  screen. It is Front in every other respect -- editable, the same
     *  in-plane coordinates, the same drag/pick/face rules -- and differs only
     *  where the eye does: the horizontal screen direction (planeToScreenVec())
     *  and which side is nearer (fixturesInDrawOrder()). Numbered after Angled
     *  so the values a file or a setting may hold keep their meaning. */
    enum Plane { Top = 0, Front = 1, Side = 2, Angled = 3, Back = 4 };

    StructureStudioView(Doc *doc, Kind kind, quint32 id, QWidget *parent = nullptr);
    ~StructureStudioView() override;

    void setPlane(Plane p);
    Plane plane() const { return m_fromBehind ? Back : m_plane; }

    /** Turn the view in 90-degree steps (0..3, clockwise). A pure VIEW
     *  transform -- stored coordinates never move -- so a designer who reads a
     *  plan with downstage at the top can have it without the file changing.
     *  Quarter turns keep the handedness honest; see planeToScreenVec(). */
    void setRotation(int quarterTurns);
    int  rotation() const { return m_rotation; }

    /** Camera angles for the Angled plane, in degrees: @p azimuth swings around
     *  the stage (0 = straight from the audience, positive toward stage left),
     *  @p elevation lifts the eye above the floor (0 = a flat front elevation,
     *  90 = straight down, i.e. a plan). Defaults to 45/45. */
    void setAngledView(double azimuthDeg, double elevationDeg);
    double angledAzimuth() const { return m_azimuthDeg; }
    double angledElevation() const { return m_elevationDeg; }

    /** Everything that says where the eye is (Q212, a note's "snapshot the
     *  view"): the plane, the quarter turns, the angled camera, and the zoom
     *  and pan when set by hand (else the view fits the rig). @a width /
     *  @a height are the view's size then: restored into a view of another
     *  size, the same point stays in the middle. */
    struct Camera
    {
        int plane = Angled;
        int rotation = 0;
        double azimuth = 20.0;
        double elevation = 30.0;
        bool zoomed = false;
        double scale = 60.0;
        QPointF origin;
        int width = 0;
        int height = 0;
    };
    Camera camera() const;
    void setCamera(const Camera &camera);

    /** True when the current plane cannot be edited in (see Plane::Angled). */
    bool isViewOnly() const { return m_plane == Angled; }

    /** Show what the rig is DOING: fixture colour and brightness taken from the
     *  DMX being sent, rather than the static gel colour. Repaints are
     *  throttled -- see the timer in the implementation -- because this is one
     *  widget redrawing everything, and a busy chase across a few hundred
     *  fixtures would otherwise repaint far faster than anyone can see. */
    void setLiveValues(bool on);
    bool liveValues() const { return m_liveValues; }
    /** One tick of the live timer: asks for a repaint only when the window
     *  is on screen and something it draws has moved since the last frame
     *  (a channel value, the rig, a turning gobo). An idle show costs a
     *  comparison of each fixture's values, not a frame. True when it asked. */
    bool liveTick();
    /** Frames painted so far (paintEvent()), for the idle-repaint tests. */
    int paintCount() const { return m_paintCount; }

    /** How much light there is in the room, independent of the rig. A stage at
     *  full work-light reads very differently from a blackout with three
     *  fixtures up, and with no ambient at all the rendered colours are as
     *  vivid as a test card. 0 = blackout (only what the rig emits is visible),
     *  1 = full working light. */
    void setAmbient(double level);
    /** How much haze is in the air: scales the beams drawn IN THE AIR only --
     *  what they land on, and what they light, is the same with or without
     *  it. 0 = clean air (no visible shafts), 1 = the usual stage haze,
     *  above 1 = thick. */
    void setHaze(double level);
    /** Whose fixtures the overview draws (docs/design/VENUES.md): all, only
     *  the House rig, or only ours (Tour and Rental). Performers and the
     *  stage are not owned and stay. */
    enum OwnerFilter { OwnerAll = 0, OwnerHouse, OwnerOurs };
    void setOwnerFilter(OwnerFilter f);
    OwnerFilter ownerFilter() const { return m_ownerFilter; }
    double haze() const { return m_haze; }

    /** A fixture's light against a reference 100 W LED fixture (3500 lm), from
     *  its definition: the declared lumens, else the declared power at 35 lm/W,
     *  else 1 with @p known false -- unknown, and drawn as before: every head
     *  and every lit section at full, not sharing the fixture's light. Linear
     *  -- what adds up on a surface is light, and the rasteriser rolls a stack
     *  of it off short of white. */
    double fixtureOutput(class Fixture *fx, bool *known = nullptr) const;
    /** Draw the beams moving heads are throwing. Live output only -- an unlit
     *  rig has no beams to show. */
    void setBeams(bool on);

    /* Render fidelity and speed, remembered between sessions.
     *
     * Supersample 1 is the fastest and jagged, 2 the default, 3 and 4 sharper
     * at up to four times the fill. Threads 0 = one per core. The frame rate is
     * a ceiling for live output: the view still slows down on its own when a
     * frame costs more than the rate allows. */
    void setSupersample(int factor);
    int supersample() const { return m_supersample; }
    /** The rig drawn on the GPU (RhiRaster) when the machine has one; else,
     *  or switched off, on the CPU (ZRaster). */
    bool gpuActive() const;
    void setGpu(bool on);
    /** Did the last frame come off the GPU (rather than falling back)? */
    bool drewOnGpu() const { return m_drewOnGpu; }
    void setRenderThreads(int threads);
    int renderThreads() const { return m_renderThreads; }
    void setMaxFrameRate(int fps);
    int maxFrameRate() const { return m_maxFps; }
    /** The ceiling on the live rate in Operate, whatever maxFrameRate()
     *  says: the show comes first (setting monitor/rig/operatefps, 15). */
    static int operateFrameRate();
    /** Whether any rig view is drawing the live output on screen now, and
     *  the worst smoothed cost of a picture among them in @a worstFrameMs
     *  (SystemTuning's rig-load warning: a slow computer drawing the rig
     *  can make the DMX late). UI thread. */
    static bool anyLiveOnScreen(double *worstFrameMs = nullptr);
    /** The smoothed cost of a frame (the live rate follows it) after one
     *  that cost @a ms: down quickly, up slowly, one frame moving it by
     *  three times at most. */
    static double nextFrameEstimate(double estimate, double ms);
    /** What draws the rig now, for the operator: "GPU · Metal" (the graphics
     *  API in use), or "CPU". */
    QString renderBackendLabel() const;
    /** The threads a frame is drawn on: renderThreads() when set, else
     *  SystemProbe::performanceCores(), two fewer in Operate. */
    int frameThreads() const;
    /** The scene whose Aim palettes decide where movers are POINTED when there
     *  is no live DMX saying otherwise. The studio draws these as dashed lines;
     *  this is the same association, shown as the direction it actually means. */
    void setActiveScene(quint32 sceneId);
    /** Which stage targets are drawn (item 10, "only show targets if
     *  they're in scope for the cue"): @a all, or those in @a ids. */
    void setTargetScope(bool all, const QSet<quint32> &ids);
    bool targetInScope(quint32 targetId) const;

    /** Line of sight in the rig views: a beam stops at the first solid
     *  feature in its way -- a tower, a truss -- as it always does at
     *  platforms (top and sides) and scenery (BeamOcclusion, the kinds the
     *  stage counts). Off by default; every view shares it (Lighting Studio:
     *  Show > Line of sight). */
    static void setLineOfSightBeams(bool on);
    /** Realistic move speed (0.5): moving heads travel at the speed their
     *  type can (MoveSpeed), so a jump in the output is drawn as the move it
     *  would be, not a snap. On by default; every view shares it (Rig
     *  Overview footer: Real move speed). */
    static void setMoveSpeed(bool on);
    static bool moveSpeed();
    /** The rulers' tick spacing in metres: a foot for feet or inches
     *  (Settings > Units), else a metre */
    static double rulerStepMetres();
    /** The same for @a lengthUnit (a MeasurementUnits::LengthUnit): what a
     *  frame passes, having read Settings > Units once */
    static double rulerStepMetres(int lengthUnit);
    /** What the rulers are labelled in: Settings > Units' own unit */
    static QString rulerUnitSymbol();
    /** Tick @a k (k steps from zero) as the rulers write it, in Settings >
     *  Units' unit: a millimetre show reads 1000, 2000, never 1, 2 */
    static QString rulerTickText(int k);
    /** The same in @a lengthUnit (a MeasurementUnits::LengthUnit) */
    static QString rulerTickText(int k, int lengthUnit);
    /** Walk every head toward where the output puts it, to @a nowMs (a
     *  clock in ms; the view's own when drawing), before the fixtures are
     *  drawn. Public so a test can walk the clock. */
    void stepHeads(qint64 nowMs);
    /** Whether a head is still travelling to where the output puts it. */
    bool headsTravelling() const { return m_followersMoving; }
    static bool lineOfSightBeams();
    /** The stage lines in the angled rig views: drawn over everything, or
     *  (the default) covered by what stands in front of them, the covered
     *  part faint. Every view shares it (Rig Overview: Show > Stage Lines). */
    static void setStageLinesThrough(bool on);
    static bool stageLinesThrough();

    /** The light map (Capture-study gap 3): how much light reaches a person
     *  standing on the stage, at the show's subject height
     *  (MonitorProperties::lightMapHeight(), 5' 6"), drawn as a heat map over
     *  the stage in the Top and Angled views, with the dark spots (under
     *  lightMapDarkLux(), 10 fc) outlined. Read from the output (every lit
     *  fixture's lumens over its cone, LightMap), worked out off the GUI
     *  thread and again only when the lights or the stage change; nothing is
     *  done while it is off. Rig Overview footer: Light Map. */
    void setLightMap(bool on);
    bool lightMap() const { return m_lightMapOn; }
    /** The subject height or the dark level changed: work it out again. */
    void lightMapSettingsChanged();
    /** The last map worked out (invalid until the first is done). */
    const LightMap::Grid &lightMapGrid() const { return m_lightGrid; }
    /** Dark spots in it (LightMap::darkSpots()). */
    int lightMapDarkSpots() const { return m_lightSpots; }
    /** What the map's legend says now ("Light at 5' 6" · dark under 10 fc ·
     *  2 dark spots"; "Light map: Top or Angled view"). */
    QString lightMapCaption() const;
    /** Wait up to @p ms for the map to be up to date (tests). */
    bool waitForLightMap(int ms = 5000);
    /** What it cost: the last map's computation on its worker (ms), and the
     *  last frame's drawing of it on the GUI thread (ms). */
    double lightMapComputeMs() const { return m_lightComputeMs; }
    double lightMapPaintMs() const { return m_lightPaintMs; }
    /** The lights the map reads now: every lit fixture shown, from the
     *  output. GUI thread. */
    QVector<LightMap::Source> lightSources() const;

    /** How a prop -- a deck, a riser, a piece of scenery -- is painted in the
     *  rig views: in its own colour (a platform's finish(), stage black by
     *  default; scenery's colour, else its kind's), never a plot or warning
     *  tint. A warning on it (Show Review PWR-12: unmeant light on the cyc)
     *  is an outline in the warning colour, never a fill. */
    struct PropPaint
    {
        QColor fill;            ///< its real colour, before the room's light
        QColor edge;            ///< its outline: a readable edge, or the warning
        bool outline = false;   ///< a warning outline (edge is the warning colour)
    };
    static PropPaint platformPaint(const class StagePlatform *pl, bool warned = false);
    static PropPaint sceneryPaint(const class Scenery *sc, bool warned = false);
    /** Whether Show Review's last run has an open warning on scenery @p id. */
    bool sceneryWarned(quint32 id) const;

    /** Metres along truss @p trussId to the point nearest @p viewPos as it
     *  is drawn in this view (0 at its origin, clamped to its length); -1 when
     *  it is seen end-on here (no length on screen to pick a point along). */
    /** The hanger whose clamp, arm or chain is under @p px -- on this view's
     *  truss or tower, or any on the whole-stage view -- or UINT_MAX. */
    quint32 hitTestHanger(const QPointF &px) const;
    float offsetAlongTrussAt(quint32 trussId, const QPoint &viewPos) const;
    bool beams() const { return m_beams; }
    double ambient() const { return m_ambient; }

    /** Locked = fixtures can be selected but not dragged (like the main plot lock);
     *  unlocked = drag a selected fixture / a boom top to move it. */
    void setLocked(bool on) { m_locked = on; setCursor(Qt::ArrowCursor); }
    bool locked() const { return m_locked; }

    /** Edit Anyway in this structure's editor (EditHold): its own lock, and
     *  its layer's and the plot's, no longer hold it or the lights on it in
     *  this view. A light or a bar locked on its own stays held, and so does
     *  one on another locked layer. */
    void setHoldsLifted(bool on) { m_holdsLifted = on; update(); }

    /** Look, don't touch: the view still zooms, pans, swings and hovers, but a
     *  press moves, selects or clears nothing. A click on a fixture is only
     *  reported (fixturePicked()). Held while Fixture Properties is open, so
     *  its Cancel stays exact. */
    void setLookOnly(bool on) { m_lookOnly = on; m_lookPick = UINT_MAX; }
    bool lookOnly() const { return m_lookOnly; }

    /** Re-gather the structure + its fixtures and repaint (after external edits). */
    void reload();

    /** Fixtures currently mounted on this structure (for the side tree). */
    QList<quint32> mountedFixtures() const;
    QList<quint32> mountedFixtures(Kind kind, quint32 id) const;

    /** mountedFixtures() in the order a FLAT view paints them, back to front.
     *
     *  Grouped by the structure each is mounted on, nearer structures later;
     *  within one structure, what is rigged INSIDE it before what is on its
     *  surface, then by depth. A fixture on a truss face and one inside the
     *  same truss share a centre line, so position alone cannot say which is
     *  in front -- and whichever one is drawn on top is the one a click must
     *  pick, so hitTestFixture() walks the same list. */
    QList<quint32> fixturesInDrawOrder() const;

    /** Which head is drawn in each cell of a @p cols x @p rows LED grid, row
     *  by row (-1 = none): the model's LED map when the show or library has
     *  one of that size (an XL-450 built RGB/W/RGB/W/RGB), else head order. */
    QVector<int> headsByCell(class Fixture *fx, int cols, int rows, int headCount) const;

    /** The LED grid @p fx is drawn on: its LED map's when the show or the
     *  library has one (the LED Layout editor -- a strip laid out by hand
     *  in rows has no declared grid), else the definition's declared grid,
     *  else one row of its heads. */
    QSize headGrid(class Fixture *fx, const struct FixtureVisualTraits &traits) const;

    /** Ring-highlight a set of fixtures (driven by the tree selection). */
    void setHighlight(const QList<quint32> &ids);
    QList<quint32> highlighted() const { return m_highlight.values(); }
    /** Ring the programmer selection (Q201; a structure's editor: what of
     *  it is mounted there). */
    void followProgrammerSelection();
    /** Focus mode: mark the lights with unsaved changes (a yellow ring and
     *  badge; the ring-highlighted one keeps its own ring). */
    void setUnsavedMarks(const QList<quint32> &ids);
    QList<quint32> unsavedMarks() const { return m_unsaved.values(); }
    /** Ring-highlight a single bar (or clear it with UINT_MAX == Truss::invalidId()). */
    void setBarHighlight(quint32 barId);
    /** Same idea as setBarHighlight(), for a Pipe crossbar. */
    void setPipeBarHighlight(quint32 barId);

    /** Assign @p ids to the CURRENT view's face (Top/Front/Back/Side): set
     *  their studioMount and pin them to that face surface. Front and Back are
     *  the two faces of one plane, so they also set which way it faces
     *  (studioFlip: Back faces upstage). Empty = all mounted. */
    void putOnFace(const QList<quint32> &ids);

    /** Lay @p ids out evenly on the current face (name order). Auto-orients: if
     *  they don't fit side-by-side across the width they STACK vertically,
     *  centred, top→bottom. Empty = all mounted. */
    void distributeOnFace(const QList<quint32> &ids);

    /** Inspector edits for one fixture (frame-group only). */
    void setFixtureFace(quint32 fid, int face);     ///< studioMount + re-pin
    /** Which face it is on as a direction (Top/Bottom/Front/Back/Stage left/
     *  Stage right): plane, side, and on a truss which side of it. */
    void setFixtureFacing(quint32 fid, FixtureRigProps::Face face);
    void setFixtureAngle(quint32 fid, float deg);   ///< studioAngle (bar rotation)

    /** Position an already-mounted fixture at a screen point (drop landing). */
    bool placeFixtureAt(quint32 fid, const QPointF &px) { return dragFixtureTo(fid, px); }

signals:
    /** The camera angles changed (an orbit drag), so a dialog can follow. */
    void angledViewChanged(double azimuthDeg, double elevationDeg);

    /** A fixture on the structure was double-clicked (id passed through). */
    void fixtureActivated(quint32 fid);
    /** A click on a fixture while the view is look-only. */
    void fixturePicked(quint32 fid);
    /** A fixture on the structure was single-clicked (selection). */
    void fixtureSelected(quint32 fid);
    /** The canvas selection is now @p fids -- after fixtureSelected(), so a
     *  host syncing a list to both ends up with all of them. Cmd-click adds
     *  and removes; a plain click on one of several keeps them all. */
    void fixturesSelected(const QList<quint32> &fids);
    /** Several fixtures were dragged together (after each one's fixtureMoved()). */
    void fixturesMoved(const QList<quint32> &fids);
    /** A drag of a fixture is about to change the doc (for undo snapshotting). */
    void editAboutToStart();
    /** A fixture was dragged to a new spot on the structure (rig prop changed). */
    void fixtureMoved(quint32 fid);
    /** Fixtures were dragged in from the source tree and dropped at @p pos. */
    void fixturesDropped(const QList<quint32> &fids, const QPointF &pos);
    /** Right-click on the canvas. @p fidUnder = fixture under the cursor (0 = empty). */
    void canvasContextMenu(const QPoint &globalPos, quint32 fidUnder);
    /** Structure geometry changed on the canvas (e.g. a boom resized) — the host
     *  should refresh the 2D map. */
    void structureChanged();
    /** A new light map is up (lightMapGrid()). */
    void lightMapUpdated();

    /** A bar hung on this truss was double-clicked -- its own editor (Along
     *  truss / Face / Lock) lives elsewhere, this just says which bar. */
    void barActivated(quint32 barId);
    /** A hanger double-clicked: open its editor. */
    void hangerActivated(quint32 hangerId);
    /** A bar was single-clicked (selection, for tree-highlight sync). */
    void barSelected(quint32 barId);
    /** A bar was dragged to a new offset along its parent. */
    void barMoved(quint32 barId);

    /** Same three signals as barActivated/barSelected/barMoved, for a Pipe
     *  crossbar instead of a Truss bar. */
    void pipeBarActivated(quint32 barId);
    void pipeBarSelected(quint32 barId);
    void pipeBarMoved(quint32 barId);

protected:
    bool event(QEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void leaveEvent(QEvent *) override;
    /** The whole rig: Esc lets go of the lights picked, and a letter starts a
     *  line about them in the Show Tree. */
    void keyPressEvent(QKeyEvent *) override;

private:
    QPointF project(const QVector3D &w) const;      ///< world → in-plane (a,b) metres
    QPointF w2s(const QVector3D &w) const;           ///< world → screen pixels
    QPointF screenToPlane(const QPointF &px) const;  ///< screen pixels → in-plane (a,b) metres
    /** Rescale to targetScale, keeping the plane point under `anchor` (screen
     *  pixels) fixed on screen -- the one anchor-at-cursor zoom math, shared by
     *  the scroll wheel and native trackpad pinch so the two can never drift
     *  out of step with each other. Clamped to the same [4, 4000] range either
     *  caller already enforced individually. */
    void zoomAt(const QPointF &anchor, double targetScale);
    /** Remap a dragged fixture's mount param from a screen point (edits pipe
     *  offset / tower U-V-shelf / truss offset in place). Returns true if moved. */
    bool dragFixtureTo(quint32 fid, const QPointF &px);
    /** Centre minus stored corner (metres, X/Y) of a free or deck fixture. */
    QPointF freeCornerOffset(quint32 fid) const;
    /** Same idea as dragFixtureTo(), but for a bar hung on this truss: the
     *  drag's component along the PARENT truss's own run becomes the bar's
     *  new parentOffset. Refuses on a locked parent/bar or in Angled, same
     *  reasoning as the fixture path. */
    bool dragBarTo(quint32 barId, const QPointF &px);
    /** Same idea as dragBarTo(), but for a crossbar hung on a Pipe (a boom's
     *  own bar, not a Truss's): the drag's component along the PARENT
     *  pipe's own run becomes the crossbar's new parentPipeOffset. A pipe
     *  crossbar has no cross-shift concept (recomputePipeAnchors() derives
     *  its origin from parentPipeOffset alone), so unlike dragBarTo() this
     *  is a single degree of freedom. Refuses on a locked bar or in Angled. */
    bool dragPipeBarTo(quint32 barId, const QPointF &px);
    void refit();                                    ///< scale/centre to fit everything
public:
    /** The angled view stands on the floor at centre stage -- the point it
     *  turns about, across the middle and a little below half way -- rather
     *  than centring what is there. The Rig Overview does. */
    void setStandOnCentreStage(bool on) { m_standOnCentreStage = on; refit(); update(); }
    /** Back to the whole rig in view, after a zoom or a pan by hand. */
    void fitToRig() { m_zoomed = false; refit(); update(); }
    /** Frame a small part of the rig instead of all of it: @p worldCentre in
     *  the middle of the view and @p halfWidthM metres either side of it
     *  across the screen. Kept across resizes and reload() until
     *  clearFocus() or a zoom by hand. */
    void setFocus(const QVector3D &worldCentre, double halfWidthM);
    void clearFocus() { m_focusOn = false; m_zoomed = false; refit(); update(); }
    /** The rulers, axis labels, stage-side words, plane badge, dimension
     *  lines and cursor readout: on by default. A small look-only picture
     *  (MountInSituView) turns them off. */
    void setDecorations(bool on) { m_decorations = on; placeOnViewTag(); update(); }
    bool decorations() const { return m_decorations; }
    /** Every fixture's name beside it, in any kind of view. The editors for
     *  one structure always write them; the whole-rig views (the Rig
     *  Overview) write only the selected fixtures' unless this is on. */
    void setShowNames(bool on) { if (m_showNames != on) { m_showNames = on; update(); } }
    bool showNames() const { return m_showNames; }
    /** The hazards' states and effects drawn here (a HazardViz, per view). */
    class HazardViz *hazardViz() const { return m_hazards; }
    /** What the picture shows, in its corner (the whole-stage view only). */
    class OnViewTag *onViewTag() const { return m_onView; }
    /** Off where something beside the picture says it already. */
    void setOnViewTagShown(bool on) { m_onViewShown = on; placeOnViewTag(); }
    QHash<quint32, int> hazardsDrawn() const { return m_hazardDrawn; }
    /** Where a world point is drawn, in this view's pixels. */
    QPointF worldToScreen(const QVector3D &w) const { return w2s(w); }

    /** The follow-spot operator, drawn where they stand (the Rig Overview's
     *  Operator views): a chevron the way they face on the floor, @p label
     *  under it, and @p caption across the top of the picture -- whose
     *  operator this is, so a view that looks like any other says why. */
    struct OperatorMark
    {
        bool on = false;
        QPointF floor;          ///< world metres, on the plan
        int facing = 0;         ///< degrees on the plan (FollowSpotOperator)
        QString label;          ///< "spot op · SL tower"
        QString caption;        ///< "Operator: SL tower, facing 270° · DualSense in Main Hall"
    };
    void setOperatorMark(const OperatorMark &mark);
    OperatorMark operatorMark() const { return m_operatorMark; }
private:
    OperatorMark m_operatorMark;
    void drawOperatorMark(QPainter &p) const;
    bool m_standOnCentreStage = false;
    void collectPoints(QList<QVector3D> &pts) const; ///< every point the fit should frame
    /** Whether the Lighting Studio shows layer @p layerId -- the whole-rig
     *  view hides what it hides; an editor shows its own object regardless. */
    bool layerShown(quint32 layerId) const;
    bool m_targetScopeAll = true;
    QSet<quint32> m_targetScope;
    bool fixtureShown(quint32 fid) const;
    void collectPointsFor(QList<QVector3D> &pts, Kind kind, quint32 id) const;
    /** collectPoints() for the floor grid, which a frame needs every time:
     *  measuring the whole rig was close to half of what a frame of a big
     *  show cost, for a floor that changes only when the rig does. Kept for
     *  half a second, and measured again at once on reload(). */
    const QList<QVector3D> &floorPoints() const;
    /** Measure the rig again next frame: the floor, the overlaps. */
    void rigMayHaveMoved();
public:
    /** The Studio's layers changed (layerShown()): draw again, keeping the
     *  view where it is. */
    void layersChanged() { rigMayHaveMoved(); update(); }
private:
    mutable QList<QVector3D> m_floorPoints;
    mutable QList<QRectF> m_callouts;      ///< this frame's measurement texts (drawnCallouts())
    mutable QList<QRectF> m_edgeLabels;    ///< ...and the edge labels, put clear of them
    mutable QList<QRectF> m_nameLabels;    ///< this frame's fixture names as written (drawnNameLabels())
    mutable QList<QRectF> m_nameTaken;     ///< where a name has claimed the space (claimNameSpace())
    mutable QList<QRectF> m_nameCandidates;///< every name this frame wanted to write
    mutable QVector<int> m_labelOrder;     ///< flushOps(): the labels, nearest first (kept, not reallocated)
    mutable QVector<QRectF> m_labelRects;
    mutable QVector<bool> m_labelKeep;
    mutable QImage m_floorImage;    ///< the angled floor grid, drawn once (drawGrid())
    mutable QString m_floorKey;     ///< the view it was drawn for
    mutable QElapsedTimer m_floorPointsAge;
    OwnerFilter m_ownerFilter = OwnerAll;
    /** Each fixture's effective owner, kept (RigOwner::effectiveAll) while a
     *  filter is on: rebuilt when the rig may have changed, never per frame. */
    mutable QHash<quint32, int> m_ownerKept;
    mutable bool m_ownerKeptValid = false;
    mutable QElapsedTimer m_ownerKeptAge;   ///< an owner edited elsewhere shows within a second
    /** Every structure in the workspace, for StageKind. */
    QList<QPair<Kind, quint32> > everyStructure() const;

    void drawGrid(QPainter &p) const;
    /** The house areas (floors off the deck's height): each floor and the
     *  walls down to it from the ground beside it, under the rig. */
    void drawHouseAreas(QPainter &p) const;
    /** The show's stage reference marks on the floor (the whole-stage view's
     *  Top and 45° planes): centre mark and line, curtain line, number line,
     *  lying on the deck where there is one; with the curtain line, the
     *  apron tinted and dimensioned and what hangs over the audience
     *  labelled, as the plot does. */
    /** How much of the stage's lines one pass draws: all of them over the
     *  rig; only the lines, into the depth buffer with the rig; or the lines
     *  faint, for where the rig covers them, and every label. */
    enum MarkPass { MarksOver, MarksInRig, MarksFaint };
    void drawStageMarks(QPainter &p, MarkPass pass = MarksOver) const;
    /** Whether this frame's stage lines are covered by the rig. */
    bool stageLinesCovered() const;
    /** A number in single strokes, centred over @a at: text the depth buffer
     *  can cover (a Label is painted after it, over everything). */
    void emitStrokeText(const QPointF &at, double depth, const QString &text,
                        const QColor &ink, QPainter &p) const;
    /** The number lines added to the stage, flat on the floor or deck. */
    void drawNumberLines(QPainter &p) const;
    mutable QStringList m_numberLineLabels; ///< the numbers drawNumberLines() drew last (tests)
    mutable QStringList m_stageMarkLabels;  ///< the words drawStageMarks() drew last (tests)
    mutable QList<QRectF> m_stageMarkRects; ///< and where, on screen, in the same order
    /** What drawTargetPositions() writes and where, on screen: the words
     *  and their box (@p base is the painter's font). Empty when it draws
     *  none. */
    QList<QPair<QString, QRectF> > targetReadouts(const QFont &base) const;
    mutable QList<QPair<QString, QRectF> > m_targetReadoutsDrawn;   ///< the last paint's (tests)
    /** Beside each stage figure and target the overview draws -- and Focus
     *  mode's figure where a fixed light lands -- where it is against the
     *  stage marks (MonitorProperties::stagePositionText()). */
    void drawTargetPositions(QPainter &p) const;
    void drawUnsavedMarks(QPainter &p) const;
    void drawStructure(QPainter &p) const;
    void drawOneStructure(QPainter &p, Kind kind, quint32 id) const;
    /** The hangers on truss/tower @p id: clamp, arm, chain. */
    void drawHangersOn(QPainter &p, Kind kind, quint32 id) const;
    /** Every bar hung on @p parentId, each just another drawOneStructure(Truss)
     *  call. In Angled this is called from inside drawOneStructure() itself
     *  (depth-sorted, so call order doesn't matter); in a flat plane it is
     *  called separately, AFTER fixtures, so a bar is never hidden behind one
     *  ("truss visible .. but behind fixtures .. shouldn't be the case") --
     *  flat planes are plain painter's-algorithm, last drawn wins. */
    void drawChildBars(QPainter &p, quint32 parentId) const;

    /** Distance from the eye, for back-to-front face ordering (Angled only). */
    double viewDepth(const QVector3D &w) const;

    /* ---- Depth-sorted painting (Angled overview) --------------------------
     *
     * Sorting whole OBJECTS by their centroid does not work once they are big
     * and overlapping: a truss spanning the rig has its centroid deep in the
     * middle, so a nearer-centred deck covers it even where the truss really is
     * in front, and a small step loses to a big deck outright. Every piece of
     * geometry is therefore queued as an individual primitive with its own
     * depth, and the whole queue is sorted once before anything is painted. */
    struct DrawOp
    {
        enum Kind { Poly, Line, Dot, Label, Trace };
        double    depth = 0.0;   ///< whole-primitive depth: sorting, and the
                                 ///< fallback when per-vertex depth is unknown
        /** Per-VERTEX depth, parallel to poly. Empty means "use depth for all
         *  of them", which is exactly what one-depth-per-primitive did and is
         *  still right for a dot or a label. A polygon that spans real depth
         *  must fill this in, or it cannot be resolved per pixel. */
        QVector<double> zs;
        /** Per-VERTEX alpha multiplier, parallel to poly. Empty = flat. This is
         *  what lets a beam be one polygon that fades along its length rather
         *  than a stack of slices whose seams read as rings across the light. */
        QVector<double> alphas;
        Kind      kind = Poly;
        QPolygonF poly;          ///< Poly/Line points, or Dot centre in poly[0]
        QColor    fill;          ///< invalid = unfilled
        QColor    pen;
        double    penWidth = 1.0;
        double    radius = 2.0;  ///< Dot
        QString   text;          ///< Label
        /** Label only: a selected light's name. poly is then the box the light
         *  is drawn in, and writeSelectedNames() finds the name its place. */
        bool      name = false;
        bool      light = false; ///< Poly of LIGHT: added, not layered (see ZRaster::light)
        /** Light only: poly, zs and alphas hold triangles, three corners
         *  each, all in fill -- a beam's mesh as one op (emitLightTri()). */
        bool      mesh = false;
        /** A see-through surface that is still a thing -- a deck top, a sock:
         *  what the pointer reads when it is over it (worldAt()). */
        bool      pickable = false;
    };
    /** Set while drawing structures: their see-through faces are pickable. */
    mutable bool m_emitPickable = false;
    /** The angled camera's sines and cosines, for the angles they were
     *  worked out at (angledTrig()). */
    struct Trig { double az, el, cA, sA, cE, sE; };
    mutable Trig m_trig{ qQNaN(), qQNaN(), 1.0, 0.0, 1.0, 0.0 };
    const Trig &angledTrig() const;
    mutable class ZRaster *m_z = nullptr;   ///< the depth-buffered target
    mutable class RhiRaster *m_gpu = nullptr; ///< the same, on the GPU
    /** Draw the rig on the GPU when there is one ("monitor/rig/gpu"). */
    bool     m_gpuWanted = true;
    mutable bool m_drewOnGpu = false;
    /** The triangles gpuRender() hands the GPU, kept for their room. */
    mutable QVector<RhiRaster::Vertex> m_gpuSolids, m_gpuSee, m_gpuLight;
    /** A frame's ops by how they are drawn: pointers into m_ops (or, once
     *  the GPU has drawn them, m_pickOps), so splitting them moves nothing. */
    typedef QVector<const DrawOp *> OpRefs;
    /** What the GPU drew last, for picking: depth is rasterised from these
     *  on the CPU when a pick asks (pickDepth()). The ops themselves are
     *  m_pickOps, swapped out of m_ops. */
    mutable QVector<DrawOp> m_pickOps;
    mutable OpRefs m_pickOpaque, m_pickSeeThrough;
    mutable bool m_pickDirty = false;
    mutable int m_pickRow = -1;     ///< the one row pickDepth() has drawn (GPU frames)
    bool gpuRender(QPainter &p, const OpRefs &opaque, const OpRefs &translucent,
                   const OpRefs &lights) const;
    double pickDepth(const QPoint &px) const;
    int      m_supersample = 2;   ///< a flat rasteriser has no AA of its own
    int      m_renderThreads = 0; ///< 0 = one per core
    int      m_maxFps = 30;       ///< ceiling on the live repaint rate
    mutable class QThreadPool *m_renderPool = nullptr;
    /** m_renderPool, made (low priority) and grown to @a threads */
    class QThreadPool *renderPool(int threads) const;
    bool operating() const;          ///< the show is in Operate
    bool     m_useZBuffer = true; ///< false = the old sorted-primitive painter
    mutable QVector<DrawOp> m_ops;      ///< queue, only while m_collecting
    mutable bool m_collecting = false;

    /** Paint, or queue when collecting. */
    void emitPoly(const QPolygonF &poly, double depth, const QColor &fill,
                  const QColor &pen, double penW, QPainter &p,
                  const QVector<double> &vertexDepths = QVector<double>(),
                  const QVector<double> &vertexAlphas = QVector<double>()) const;
    /** Light rather than a surface: a beam in the air or a pool where it
     *  lands, added to what is behind it instead of layered over it. */
    void emitLight(const QPolygonF &poly, double depth, const QColor &colour, QPainter &p,
                   const QVector<double> &vertexDepths,
                   const QVector<double> &vertexAlphas = QVector<double>()) const;
    /** One triangle of light, a depth and an alpha at each corner: joins the
     *  op before it when that is light of the same colour (light adds, so
     *  its order never matters), so a beam's mesh is one op, not hundreds. */
    void emitLightTri(const QPointF &a, const QPointF &b, const QPointF &c,
                      double za, double zb, double zc,
                      double aa, double ab, double ac,
                      const QColor &colour, QPainter &p) const;
    /** A line with a depth at EACH end. A truss chord spans the whole rig;
     *  describing it with one averaged depth is the same mistake a face
     *  with one depth was, and leaves webbing punching through a deck. */
    void emitLine(const QPointF &a, const QPointF &b, double za, double zb,
                  const QColor &pen, double penW, QPainter &p) const;
    /** Many dots at one depth in one colour: a strip's pixels are one
     *  surface and never sort against each other. */
    void emitDots(const QVector<QPointF> &pts, double depth, double r,
                  const QColor &fill, QPainter &p,
                  const QVector<double> &pointDepths = QVector<double>()) const;
    void emitDot(const QPointF &c, double depth, double r,
                 const QColor &fill, QPainter &p) const;
    void emitLabel(const QPointF &at, double depth, const QString &text,
                   const QColor &pen, QPainter &p) const;
    /** Sort the queue back-to-front and paint it. */
    void flushOps(QPainter &p) const;
    /** One queued primitive into the depth buffer. */
    void rasterOp(const struct DrawOp &o, bool depthWrite,
                  int rowFrom = 0, int rowTo = INT_MAX) const;

public:
    /** How many primitives the last angled frame drew. Sub-pixel LED grids are
     *  culled, so this falls sharply as you zoom out -- which is what keeps the
     *  live repaint able to keep up on a big rig. */
    int lastPrimitiveCount() const { return m_lastOpCount; }

private:
    /** Paint a solid box from its eight world corners, faces sorted by depth
     *  and shaded by orientation -- what stops a structure being a billboard
     *  that turns to face the viewer. */
    /** @p topAlpha is the opacity of the TOP face (255 = solid, 0 = omitted),
     *  so a clear-topped step shows what is rigged inside it. */
    /** Light from fixtures rigged INSIDE a platform with a clear or open top
     *  ("the figure .. should only show [colour] relative to the installed
     *  angle of the fixture in the step"): every lit head is a light of its
     *  own -- where it sits along the bar, firing along the fixture's own
     *  facing (studioTilt included), in its cone -- and it gets out only
     *  through the top. Adds them to m_frameBeams for the figures, and
     *  draws each fixture's footprint where its cone meets the top. */
    void collectInsideLight(QPainter &p) const;
    /** Each truss sock in the angled view: the fabric over its stretch of the
     *  truss, lit by the room and glowing from the LED bars rigged Inside
     *  under it. After every fixture is drawn -- it needs their light. */
    void drawSocks(QPainter &p) const;
    /** What a truss's sock gives out along it, in @p segments equal stretches
     *  from sockFrom() to sockTo(): each stretch's glow, RGB 0..1 (the
     *  fabric's colour times the light of the bars Inside near it). */
    QVector<QVector3D> sockGlow(class Truss *t, int segments) const;
    /** Each tower's faces in the angled view: opaque panels, plain or
     *  printed, lit by the room and the rig. After every fixture is drawn. */
    void drawTowerFaces(QPainter &p) const;
    /** An image to print on a face, small (a few dozen pixels a side is all a
     *  mosaic of patches needs); null when it will not load. Cached. */
    QImage patternImage(const QString &path) const;
    /** A face @p q (bottom-left, bottom-right, top-right, top-left, seen from
     *  outside) as patches: each its colour from @p img at its place on the
     *  face over @p plain -- by @p opacity, and the image's own alpha -- or
     *  @p plain where there is no image, through @p shade. Depth-sorted
     *  with everything else, so a printed face sits where it is. */
    void emitPatternedFace(QPainter &p, const QVector3D q[4], const QImage &img,
                           const QColor &plain, double opacity,
                           const std::function<QColor(const QColor &, const QVector3D &)> &shade,
                           double depthBias) const;
    /** Whether fixture @p rp is rigged Inside a truss under its sock: its
     *  light leaves through the fabric, not as a beam. */
    bool underSock(const struct FixtureRigProps &rp) const;
    void drawSolidBox(QPainter &p, const QVector3D corner[8],
                      const QColor &base, const QColor &edge,
                      int topAlpha = 255, bool ambientLit = true,
                      double depthBias = 0.0) const;
    /** An OPEN lattice prism -- chords, end frames and diagonal bracing, with
     *  nothing filled. What a truss or a box-truss tower actually looks like,
     *  and what lets you see the fixtures rigged inside one. */
    void drawLattice(QPainter &p, const QVector3D a[4], const QVector3D b[4],
                     const QColor &col, int bays) const;
    void drawPipe(QPainter &p, const class Pipe *pipe) const;
    void drawFixtures(QPainter &p) const;
    /** One fixture, so the overview can depth-sort fixtures and structures
     *  together in a single pass. */
    /** The emit-vs-room shading rule, shared by fixture bodies and pixels. */
    /** The neutral housing colour of a fixture body, room-lit. A pixel bar's
     *  light comes from its heads, not from tinting the box around them. */
    /** Every fixture's channel values as of the start of this frame, so one
     *  paint shows one instant instead of tearing across the rig. */
    void takeLiveSnapshot() const;
    /** The Shadows playing, and everybody drawn who may stand in their
     *  lights: nothing with none (docs/design/SHADOW.md). */
    void takeShadows() const;
    mutable QList<EffectInstance::Shadow> m_shadows;
    mutable QSet<quint32> m_shadowLights;
    mutable QVector<FigureShadow::Body> m_shadowBodies;
    QByteArray liveValuesFor(class Fixture *fx) const;
    /** What a fixture is DRAWN from: live output when anything is driving
     *  it, otherwise the selected look. */
    QByteArray valuesForDrawing(class Fixture *fx, bool *complete = nullptr) const;
    mutable QHash<quint32, QByteArray> m_liveSnapshot;

public:
    /** Where a curtain is drawn this frame: with Live on, a curtain driven
     *  by a fixture where that fixture's channels put it; otherwise (Live
     *  off, not driven, its fixture gone) its fixed state. */
    Scenery::Pose drapePose(const Scenery *sc) const;
private:
    /** Works out drapePose() for every driven curtain, once a frame, before
     *  anything is drawn: the drawing threads only read it. */
    void updateDrapePoses() const;
    Scenery::Pose computeDrapePose(const Scenery *sc) const;
    mutable QHash<quint32, Scenery::Pose> m_drapePoses;

    /** Fixtures whose physical body overlaps another fixture's -- rigged in
     *  the same physical space, whether that is two heads stacked on the same
     *  truss offset or a deck fixture dragged into another one's footprint.
     *  Worked out at most twice a second, and at once when the rig changes
     *  under this view (see rebuildOverlapWarnings()). */
    void rebuildOverlapWarnings() const;
    mutable QSet<quint32> m_overlappingFixtures;
    mutable QElapsedTimer m_overlapAge;   ///< when they were last worked out
    /** The edge colour a fixture body/beam-stub draws with: the usual
     *  contrast-safe tint, or a flat warning colour when it overlaps another
     *  fixture's -- unmistakable and independent of either fixture's own
     *  colour, which an overlap warning has to be to read as a warning at
     *  all rather than as an odd shade of whatever the fixture already is.
     *
     *  The usual tint is in the room's light (roomEdge()), as the body's faces
     *  are; a selected or dragged fixture's is the selection's, bright at
     *  Dim and above and a quieter light grey below it; @p emitting (its body is
     *  showing its own output) keeps the edge at least as bright as @p base,
     *  so a lit fixture still reads lit. @p roomLit false: the plain tint,
     *  for a mark that is not a surface (a mover's aim stub). */
    QColor overlapAwareEdgeColor(quint32 fid, const QColor &base,
                                 bool emitting = false, bool roomLit = true) const;
    /** An object's edge in the room's light (the 45° view): its own edge
     *  colour at work light, sinking toward a faint neutral grey as the room
     *  goes dark -- in a blackout an unlit object is a dim silhouette, not a
     *  line drawing in whatever colour its edge happens to be, yet never
     *  lost against the canvas. */
    QColor roomEdge(const QColor &edge) const;
    /** The one rule for colour in a dark room: colour is light. Anything
     *  drawn that is not a fixture's own output -- a selection, an aim
     *  trace, a target, a stage mark, a guide, a fixture's unlit body or its
     *  plot colour -- keeps its colour at Dim and above and loses it as the
     *  room goes below Dim, to a neutral grey of the same brightness in a
     *  Blackout: still readable, never a colour. A real
     *  clash's warning red is the only mark that keeps its colour. */
    QColor roomInk(const QColor &c) const;
    /** The selection's colour, in the room's light: the plot's mint at Dim
     *  and above, the one selection grey (selectionGrey()) in a Blackout --
     *  the same grey as a selected body's edge at 45°. */
    QColor selectionInk(int alpha = 255) const;
    /** What a selected (or, with the drag's amber as @p mint, a dragged)
     *  body is filled with: that colour at Dim and above, going to @p own (as it would be unselected) as the room
     *  goes dark -- in a Blackout a selection is its edge, not a lit body. */
    QColor selectionFill(const QColor &own,
                         const QColor &mint = QColor(120, 220, 140)) const;
    /** A fixture's name in a flat view, at @p at (its baseline), in the
     *  pen's colour: kept until flushFixtureNames() writes them all over
     *  the bodies, leaving out one where another is already written. A
     *  selected light gives the box it is drawn in, and its name is written
     *  larger beside that (placeSelectedNames()). */
    void drawFixtureName(QPainter &p, const QPointF &at, const QString &name,
                         const QRectF &selectedBody = QRectF()) const;
    void flushFixtureNames(QPainter &p) const;
    /** Whether a name may be written at @p r: false when another already
     *  is there (the first hit ends the search); true claims the space. */
    bool claimNameSpace(const QRectF &r) const;
    struct PendingName { QPointF at; QString text; QColor pen; };
    mutable QVector<PendingName> m_pendingNames;

    /** A selected light's name, to be written beside @p body, the box the
     *  light is drawn in; @p must writes it even where there is no room. */
    struct SelectedName { QRectF body; QString text; bool must = false; };
    mutable QVector<SelectedName> m_pendingSelected;
    /** Its font: bold, over the app's own size for a few selected, under it
     *  for a wall of them, and growing with the zoom. */
    QFont selectedNameFont() const;
    /** Finds each name a place next to its light, clear of the names already
     *  there and, where it can be, of the other selected lights; one with no
     *  room at all is left out. The first ones choose first. */
    QVector<SelectedName> placeSelectedNames(const QVector<SelectedName> &names) const;
    void paintSelectedNames(QPainter &p, const QVector<SelectedName> &placed) const;

    /** Whether picked lights are marked as on the plot (PickMark): the whole
     *  rig, in Design. A structure's own editor names and tints each, and in
     *  Operate nothing here changed. */
    bool picksMarked() const { return m_kind == StageKind && m_decorations && !operating(); }
    /** fid is picked and drawn in the selection's own colours. */
    bool tinted(quint32 fid) const { return !picksMarked() && m_highlight.contains(fid); }
    /** Outline the picked lights and write what they are called, after the
     *  whole rig: a pick behind a curtain shows too. */
    void drawPickMarks(QPainter &p) const;
    /** What a light covers on the picture, for its outline. */
    QPolygonF pickedBody(quint32 fid) const;
    /** m_highlight is what the programmer has marked, not lights shown here
     *  for another reason (the one being focused). */
    bool m_highlightFollows = true;
    mutable PickNames m_pickNames;
    mutable bool m_pickNamesStale = true;

    /** Whether fid's PERSISTED locks -- layout, its layer, its group chain, or
     *  the truss/pipe/tower/platform it is mounted on -- forbid moving it.
     *  This is separate from m_locked (this dialog's own throwaway 🔒/🔓
     *  toggle): a fixture tied to a truss that was locked in the Layers panel
     *  or the truss's own context menu used to stay draggable here regardless,
     *  because dragFixtureTo() never looked past m_locked at any of the real,
     *  saved lock state ("if I have a fixture tied to a truss and the truss
     *  is locked .. I can still move it from the studio view"). */
    bool fixtureMovementLocked(quint32 fid) const;
    /** Whether @p layerId's lock holds what is on it here: not the edited
     *  structure's own layer's once its holds are lifted. */
    bool layerHolds(quint32 layerId) const;
    /** Whether a boom's top cannot be dragged to resize it now: this view
     *  locked, or a saved lock on the boom or its stand (its own, its
     *  folder's, its layer's, the plot's). Its handle is not drawn then. */
    bool boomResizeLocked(const class Pipe *pipe) const;

    /** Unit vector from the scene toward the camera, taken from viewDepth()'s
     *  own gradient so there is no second copy of the projection to drift. */
    QVector3D toViewer() const;
    /** Which way a fixture throws its light: a mover's aim, or away from
     *  whatever is holding it. False when there is no defensible answer. */
    bool emitDirection(class Fixture *fx, const struct FixtureRigProps &rp,
                       const struct FixtureVisualTraits &traits, QVector3D &dir) const;
    /** How much of a fixture's output reaches the camera (0..1), from the
     *  definition's declared beam angle. 1.0 when the lens is undeclared. */
    double beamVisibility(class Fixture *fx, const struct FixtureRigProps &rp,
                          const struct FixtureVisualTraits &traits,
                          double beamDeg) const;

    QColor bodyShade() const;
    /** The depth of the nearest face of a corner-8 box. A face sorts as one
     *  value, so this is what anything INSIDE the box has to beat. */
    double boxNearFaceDepth(const QVector3D corner[8]) const;
    QColor shadeLive(const QColor &live, uchar dim, const QColor &unlit,
                     double visibility = 1.0) const;
    /** One head's own live colour, falling back to the fixture-wide colour. */
    QColor pixelColor(Fixture *fx, const QByteArray &values, int head,
                      const QColor &fallback, const QColor &unlit,
                      double visibility, int masterLevel = -2) const;
    /** A Par-kind fixture's body, centred on @p c: its declared footprint,
     *  else a default in its stage look's proportions. Drawing and hit-testing
     *  both use it. */
    QRectF parBodyRect(const struct FixtureVisualTraits &traits, const QPointF &c) const;
    void drawOneFixture(QPainter &p, quint32 fid, bool nameEveryone) const;
    /** The whole rig in one back-to-front pass, structures and fixtures
     *  interleaved, so nearer objects cover further ones whatever order they
     *  happen to sit in the workspace. Angled overview only. */
    void drawRigDepthSorted(QPainter &p) const;
    void drawDimensions(QPainter &p) const;
    /** "Shelf 3 — 5.91 ft": drawn left of a tower's shelf line. */
    QString shelfLabel(int index, float height) const;
    /** How far the shelf labels reach left of this tower editor's tower (0
     *  where none are drawn), so the height dimension clears them. */
    double shelfLabelsWidth() const;   ///< feature width/height labels (ft/m)
    void drawRulers(QPainter &p) const;        ///< height (0=floor) + width (0=centre) rulers
    void drawCursorReadout(QPainter &p) const; ///< crosshair + live height/offset at the pointer
public:
    /** Where in the world the pointer at @p px is, in metres. Over something
     *  drawn, the point on its visible surface (from the depth buffer -- exact
     *  in every view, the angled one too): @p known is all three. Over nothing,
     *  what the view can say: the floor under it at an angle, the two axes a
     *  flat view keeps (the third left out of @p known: bit 0 X, 1 Y, 2 Z). */
    QVector3D worldAt(const QPointF &px, int *known, bool *onSurface) const;
private:
    double structureCentreA() const;
    /** The plot's zero in the world (CL across, or the ⌖ origin), metres. */
    QVector3D stageZero() const;
    /** The Rig Overview's width ruler counts from the centre line ("CL"). */
    bool rulerCountsFromCentreLine() const;
    /** What the cursor readout says at @p px. */
    QString cursorReadoutText(const QPointF &px) const;           ///< plane-horizontal centre of the structure (metres)
    double structureTopZ() const;              ///< highest point of the structure (metres, for the max marker)
    quint32 hitTestFixture(const QPointF &px) const;
    /** A fixture's silhouette as drawn in this view, screen pixels; at an
     *  angle @p nearestDepth gets the depth of its nearest point. */
    QPainterPath fixtureDrawnShape(quint32 fid, double *nearestDepth = nullptr) const;
    /** @p px is on a ruler band (which paints over the rig). */
    bool onRuler(const QPointF &px) const;
    /** Nearest bar hung on THIS truss (Truss::invalidId() if none/not close
     *  enough), same "distance to the drawn shape" reasoning as hitTestFixture(). */
    quint32 hitTestBar(const QPointF &px) const;

    /** Nearest crossbar hung on the Pipe this editor is showing (a StandKind
     *  editor's own booms, or a PipeKind editor's own boom) -- Pipe::invalidId()
     *  if none/not close enough/wrong kind. Same shape as hitTestBar(), for
     *  a Pipe bar instead of a Truss one. */
    quint32 hitTestPipeBar(const QPointF &px) const;

    /** In-plane (a,b) -> screen offset, and back, with the view rotation
     *  applied. Every world<->pixel path goes through these two. */
    QPointF planeToScreenVec(const QPointF &ab) const;
    QPointF screenVecToPlane(const QPointF &v) const;

    /** A world point varying along the in-plane a (useB=false) or b axis, so a
     *  ruler can measure whichever one the rotation has made vertical. */
    QVector3D axisWorldPoint(bool useB, double val) const;

    /** Edge labels naming which way is which in the current plane (stage
     *  left/right, upstage/downstage, up/floor) -- the plane badge alone does
     *  not say how the projection is oriented. */
    void drawOrientationLabels(QPainter &p) const;
public:
    /** The last frame's measurements and callouts (the "max" height, the
     *  dimensions) and the edge labels drawn clear of them, in widget
     *  coordinates: what a test reads to see none is drawn over another. */
    QList<QRectF> drawnCallouts() const { return m_callouts; }
    QList<QRectF> drawnEdgeLabels() const { return m_edgeLabels; }
    /** The last frame's fixture names, where each was written (recorded as
     *  it is painted), and every name it wanted to write. */
    QList<QRectF> drawnNameLabels() const { return m_nameLabels; }
    QList<QRectF> wantedNameLabels() const { return m_nameCandidates; }
private:

    /** The three stage axes as a small labelled tripod, for the angled view
     *  where no single screen edge corresponds to one stage direction. */
    void drawAxisTripod(QPainter &p) const;

    /** The fixture's own W x H x D box projected into the current plane: the
     *  screen spans of its width and height axes, plus the axis-aligned screen
     *  box containing the whole solid (depth included). See the implementation
     *  for why a view-dependent projection is needed at all. */
    void fixtureBoxPx(quint32 fid, const struct FixtureVisualTraits &traits,
                      QPointF &wPx, QPointF &hPx, QRectF &boxPx) const;
    /** The same box in WORLD space, for the angled view: a fixture has to keep
     *  its orientation as the camera orbits, not turn to face it. */
    void fixtureBoxCorners(quint32 fid, const struct FixtureVisualTraits &traits,
                           QVector3D out[8]) const;
    /** A moving head as base + yoke arms + head, all oriented boxes, so it
     *  keeps both its shape and its bearing as the camera orbits. @p aim is
     *  the head's pointing direction (null = rest). */
    /** How far a beam travels before it lands: the floor, or the top of a
     *  platform it passes over. A sensible throw when it hits nothing.
     *  @p surface, when given, says WHICH surface: 0 the floor, positive a
     *  platform's deck (or a tread of steps), negative a piece of scenery --
     *  so the rays of one beam can tell when they land on different things. */
    double beamThrow(const QVector3D &apex, const QVector3D &dir,
                     bool *hit = nullptr, QVector3D *landNormal = nullptr,
                     int *surface = nullptr) const;
    /** Whether a beam lands on anything, or is thrown into the room. */
    bool beamHitsSomething(const QVector3D &apex, const QVector3D &dir) const;
    /** The cone from a head out to whatever it lands on, plus the pool where
     *  it lands. Translucent; sorted at its midpoint. */
    /** @p haze scales how visible the beam is in the air only -- not how
     *  much it lights what it lands on -- for beams that share their air,
     *  like the several emitters of one head. */
    /** @p optics, when given and not open, is what the gobo wheels and prism
     *  make of the beam (BeamOptics): the pool is drawn through its mask --
     *  the gobo's pattern on whatever it lands on -- and the haze in the air
     *  carries only the share of light it lets through. */
    /** A laser's beam: a bright pencil line out to whatever it lands on, a
     *  sharp dot there, and a glow along it in haze. */
    void drawLaserBeam(QPainter &p, const QVector3D &apex, const QVector3D &dir,
                       const QColor &colour, double level) const;
    /** A sky laser's star field: points of light over everything inside
     *  @p halfAngleRad of @p dir, each where its ray lands (the floor, a deck,
     *  a cyc; into the room, the throw a beam fired into the air gets),
     *  turning with the fixture's prism rotation; faint rays in haze. */
    /** A silk flame on: tongues of orange and yellow rising off @p base,
     *  @p width across and up to @p height tall, wavering with time (@p seed
     *  keeps two flames from moving together). As light, so it glows. */
    void drawSilkFlame(QPainter &p, const QVector3D &base, double width, double height,
                       double level, double seed, const QColor &lit = QColor(),
                       double litLevel = 0.0) const;
    /** What lights a fountain's flame: its fountain's lights added up (an
     *  invalid colour when none is on); @p level how strongly. */
    QColor fountainUplight(quint32 flameFid, double *level) const;
    /** A fixture on a pixel path (a ring in a fountain, a wand): its LEDs as
     *  points of light where the path puts them, a wand's staff. False when
     *  it has none (structurestudioview_pixels.cpp). */
    bool drawPixelPath(QPainter &p, quint32 fid, class Fixture *fx, const QByteArray &vals,
                       bool valsComplete) const;
    void drawStarField(QPainter &p, quint32 fid, const Fixture *fx, const QByteArray &vals,
                       const QVector3D &apex, const QVector3D &dir, double halfAngleRad,
                       const QColor &colour, double level) const;
    /** A shown platform, as beam rays meet it: its blocks and the height it
     *  stands at (decks()). */
    struct Deck
    {
        StagePlatform *platform = nullptr;
        double baseZ = 0.0;
        QList<StagePlatform::Block> blocks;
    };
    struct SceneryBox;
    /** The part of the set one beam can meet: a mesh of rays is hundreds,
     *  and most of a stage is nowhere near them. Good for the frame it was
     *  made in, for rays within the cone it was made for. */
    struct BeamField
    {
        struct Block
        {
            const Deck *deck;
            const StagePlatform::Block *block;
            int blockNo;
            QPointF from;               ///< the lamp, in the platform's plan frame
        };
        QVector<Deck> decks;            ///< keeps what the blocks point at
        QVarLengthArray<Block, 16> blocks;
        QVarLengthArray<const SceneryBox *, 8> scenery;
    };
    /** beamThrow() without the kept landings. @a skipDriven: not the
     *  curtains a fixture opens and flies (applyDrivenDrapes() adds them).
     *  @a field: the ray lies in that beam's cone, and meets nothing else. */
    double beamThrowUncached(const QVector3D &apex, const QVector3D &dir, bool *hit,
                             QVector3D *landNormal, int *surface, bool skipDriven = false,
                             const BeamField *field = nullptr) const;
    /** What stands in the cone of @p halfAngle round @p d, while painting. */
    BeamField beamField(const QVector3D &apex, const QVector3D &d, double halfAngle) const;
    QVector<Deck> decks() const;
    mutable QVector<Deck> m_decks;      ///< this frame's, while painting
    /** Something a light's haze can be hidden behind (opaqueTowardTheEye()):
     *  opaque scenery, or one block of a platform, in the box it fits in. */
    struct Occluder
    {
        const Scenery *scenery = nullptr;
        Scenery::Pose pose;                 ///< the curtain as drawn this frame
        StagePlatform *platform = nullptr;
        StagePlatform::Block block{ 0, 0, 0, 0, 0 };
        double baseZ = 0.0;
        QVector3D lo, hi;
    };
    QVector<Occluder> occluders() const;
    mutable QVector<Occluder> m_occluders;  ///< this frame's, while painting
    mutable bool m_decksValid = false;

public:
    /** One float of a cache key, as the key compares and hashes it: by
     *  value, with -0.0 the same key as +0.0 and every NaN one key (a NaN
     *  is never == itself, so it would miss and be added again every frame).
     *  Equal keys hash equal, which bytes compared with memcmp did not
     *  promise (test matrix SA4). */
    static quint32 keyBits(float f)
    {
        if (f == 0.0f)
            return 0u;
        if (std::isnan(f))
            return 0x7fc00000u;
        quint32 bits = 0;
        std::memcpy(&bits, &f, sizeof bits);
        return bits;
    }
    template <int N> static bool keysEqual(const float (&a)[N], const float (&b)[N])
    {
        for (int i = 0; i < N; ++i)
        {
            if (keyBits(a[i]) != keyBits(b[i]))
                return false;
        }
        return true;
    }
    template <int N> static size_t keysHash(const float (&a)[N], size_t seed)
    {
        quint32 bits[N];
        for (int i = 0; i < N; ++i)
            bits[i] = keyBits(a[i]);
        return qHashBits(bits, sizeof bits, seed);
    }
private:
    /** Where each ray thrown while painting landed (beamThrow()), kept from
     *  frame to frame: a par, a bar or a parked mover throws the very same
     *  rays every frame, and where they land only changes when what they
     *  can land on does (throwScene()). */
    struct ThrowKey
    {
        float v[6];
        bool operator==(const ThrowKey &o) const
        { return keysEqual(v, o.v); }
    };
    friend size_t qHash(const ThrowKey &k, size_t seed = 0)
    { return keysHash(k.v, seed); }
    struct Throw
    {
        /* Where it lands on what stays put: decks, the floor, scenery
           nothing drives. */
        double run = 0.0;
        QVector3D normal;
        int surface = 0;
        bool hit = false;
        quint32 frame = 0;              ///< the last frame that threw it
        /* And with the driven curtains where they were at drapeKey: a
           curtain opening moves only these, one curtain test per ray, where
           every ray of the rig used to be thrown again on every frame of the
           move (half a second a frame on a 210-fixture show). */
        double fullRun = 0.0;
        QVector3D fullNormal;
        int fullSurface = 0;
        bool fullHit = false;
        quint64 drapeKey = 0;
    };
    /** @a t's full landing: its static one, then the driven curtains as
     *  this frame has them (m_drapeKey). */
    void applyDrivenDrapes(const QVector3D &apex, const QVector3D &dir, Throw &t) const;
    mutable QHash<ThrowKey, Throw> m_throws;
    /** The most landings kept: past it they are let go of, all at once.
     *  Below it, rays no longer thrown stay until they are most of what is
     *  kept -- and the table keeps the room it grew to (a QHash does not
     *  shrink): its memory steps up with the rays thrown, to this cap,
     *  never with time alone (ShowScale_Test::memoryStaysFlatOverAMinute;
     *  on a still look nothing new is kept: ::theOverviewKeepsNothingNew-
     *  OnAStillLook). */
    static constexpr int kKeptThrowsMax = 400000;
    mutable quint64 m_throwScene = 0;
    mutable quint64 m_drapeKey = 0;       ///< this frame's driven curtain poses
    /** Each piece of scenery shown, with the box it stands in this frame:
     *  a ray that misses the box cannot meet it, and is not asked of it --
     *  most rays pass most scenery by, and Scenery::rayHit() is a walk of
     *  its panels (beamThrowUncached(), applyDrivenDrapes()). In the order
     *  the show lists them, as they were asked before. */
    struct SceneryBox
    {
        Scenery *sc;
        QVector3D lo, hi;
        bool driven;
        bool empty;
        Scenery::RayTarget target;      ///< its panels, as posed this frame
    };
    mutable QVector<SceneryBox> m_sceneryBoxes;
    void buildSceneryBoxes() const;
    static bool rayMayMeet(const SceneryBox &box, const QVector3D &apex, const QVector3D &dir,
                           double reach);
    mutable quint64 m_meshDrapeKey = 0;   ///< the poses the kept meshes landed on
    /** This frame's line-of-sight model, when beams stop at what is in
     *  their way (lineOfSightBeams()); null otherwise. */
    mutable BeamOcclusion::ModelPtr m_sightModel;
    static bool s_lineOfSightBeams;
    static bool s_stageLinesThrough;
    /** Tests: every ray thrown afresh against everything, no kept landings
     *  and no boxes -- the picture the shortcuts must reproduce exactly. */
    static bool s_referenceThrows;
    mutable quint32 m_throwFrame = 0;
    mutable int m_throwsUsed = 0;
    /** A split pool's mesh, as it landed (drawBeamCone()): kept while the
     *  beam and the scene stay put, so a frame only projects it. */
    struct BeamMeshKey
    {
        float v[8];             ///< apex, direction, half angle, fade core
        int rings, sectors;
        bool operator==(const BeamMeshKey &o) const
        { return rings == o.rings && sectors == o.sectors && keysEqual(v, o.v); }
    };
    friend size_t qHash(const BeamMeshKey &k, size_t seed = 0)
    { return keysHash(k.v, seed) ^ size_t(k.rings * 131 + k.sectors); }
    /** A point of light on a surface: where, the face, which, and the points
     *  of the mesh it lies between, its brightness made of theirs. */
    struct PoolPoint
    {
        QVector3D q, normal;
        int surf = 0;
        int of[3] = { 0, 0, 0 };
        float part[3] = { 0.0f, 0.0f, 0.0f };
    };
    struct BeamMesh
    {
        QVector<QVector3D> q;   ///< where each ray of the mesh landed
        QVector<QVector3D> normal;  ///< the face it landed on, facing the ray
        QVector<int> surf;
        QVector<bool> landed;
        QVector<PoolPoint> edge;    ///< layPoolEdges(): three to a triangle
        /** Cells cut there though their corners all land on one surface, by
         *  their first and last corner: not to be lit whole as well. */
        QSet<QPair<int, int>> poked;
        quint32 frame = 0;
    };
    mutable QHash<BeamMeshKey, BeamMesh> m_beamMeshes;
    /** The cells of a split pool that straddle an edge -- a riser's front, a
     *  deck's end, a cyc's -- cut along that edge, each part on the surface
     *  it lies on, into @p mesh .edge. Left out whole, they gave a pool a
     *  saw-toothed rim that crawled along the edge as the beam moved.
     *  @p set: what stands in the beam, whose corners are looked for;
     *  @p field: the same for its rays, or null to ask the whole stage. */
    void layPoolEdges(const QVector3D &apex, int rings, int sectors, const BeamField &set,
                      const BeamField *field,
                      BeamMesh &mesh) const;
    /** Where the light out of a box's top lands on the scenery
     *  (washOnScenery()), kept while the bar, the box and the scene stay
     *  put: it is in the world, not on the screen, so panning, zooming or
     *  turning the view only projects it. Worked out afresh it is a few
     *  hundred rays per lit stretch against every piece of scenery -- a
     *  second and more a frame on a show with lit steps in front of a cyc
     *  (evoms, 2026-12-17: "if I try to pan it around it delays by
     *  seconds"). Let go with the kept landings (throwScene(), m_drapeKey)
     *  and, past a few thousand, when not asked for in a frame. */
    struct WashKey
    {
        float v[15];            ///< both ends, the facing, half angle, the opening
        bool operator==(const WashKey &o) const
        { return keysEqual(v, o.v); }
    };
    friend size_t qHash(const WashKey &k, size_t seed = 0)
    { return keysHash(k.v, seed); }
    struct Wash
    {
        QVector<QVector<QVector3D> > patches;
        quint32 frame = 0;
    };
    mutable QHash<WashKey, Wash> m_washes;
    mutable quint64 m_washDrapeKey = 0;   ///< the poses the kept washes landed on
    mutable quint64 m_washScene = 0;      ///< the scene they landed on
    mutable int m_washesWorked = 0;       ///< worked out afresh, for the tests
public:
    /** How many scenery washes were worked out afresh since the view was
     *  made (tests: a pan works none out). */
    int washesWorkedOut() const { return m_washesWorked; }
private:
    /** A fingerprint of everything a beam can land on as it is shown now:
     *  the decks (where, how big, how high, their blocks), the scenery,
     *  what's hidden. A change, and the kept landings are thrown away. */
    quint64 throwScene() const;

    /** Where one ray of a beam met something, for a view seen level. */
    struct BeamLanding
    {
        int surface;            ///< as beamThrow() names it
        QVector3D at;
    };
    /** The eye level with the stage (an Angled view no more than a few
     *  degrees up): a side or front elevation, where a riser in a beam's way
     *  is seen as its upright cross-section. */
    bool seenLevel() const;
    /** The platform block a beamThrow() surface names, and which face. */
    bool deckBlock(int surface, StagePlatform **pl, StagePlatform::Block *bk,
                   double *baseZ, int *face = nullptr) const;
    /** Seen level: for each block the rays in @p landings met, its outline
     *  and all that lies beyond it from @p apex -- where the beam's air is in
     *  its shade. */
    QVector<QPolygonF> levelShadows(const QVector3D &apex, const BeamLanding *landings,
                                    int count) const;
    /** Seen level: the light on each riser top or face the rays met, as a
     *  band inside its edge, as far along it as they reach. */
    void drawLevelWash(const BeamLanding *landings, int count, const QColor &colour,
                       QPainter &p) const;
public:
    /** One corner of a triangle of light: screen point, depth, alpha. */
    struct LitCorner
    {
        QPointF p;
        double z;
        double a;
    };
private:
    typedef QVarLengthArray<LitCorner, 16> LitPiece;
    static void keepInside(const LitPiece &in, const QPointF &q, const QPointF &n,
                           LitPiece &out);
    /** emitLightTri() for what of the triangle lies outside every one of
     *  @p shadows (convex outlines, on screen). */
    void emitLightTriOutside(const LitCorner &a, const LitCorner &b, const LitCorner &c,
                             const QVector<QPolygonF> &shadows, const QColor &colour,
                             QPainter &p) const;

    void drawBeamCone(QPainter &p, const QVector3D &apex, const QVector3D &dir,
                      double halfAngleRad, const QColor &colour, double level,
                      double haze = 1.0,
                      const BeamOptics::Optics *optics = nullptr,
                      bool throwsShadow = false) const;
    /** Where a beam ends, as a ring of world points: on the surface it lands
     *  on, the cone's own edge rays cut by that surface -- a circle straight
     *  down, an oval stretched along the beam when it arrives at an angle.
     *  A beam that lands on nothing ends square across its axis at @p length. */
    QVector<QVector3D> beamFootprint(const QVector3D &apex, const QVector3D &dir,
                                     double halfAngleRad, double length,
                                     bool lands,
                                     const QVector3D &landNormal = QVector3D(0, 0, 1)) const;
    /** What one head of a mover is doing: where it points (null = rest) and
     *  the beam it throws. A two-arm fixture has two, and they differ. */
    struct MoverHeadLook
    {
        QVector3D aim;
        double beamLevel = 0.0;
        QColor beamColour;
        BeamOptics::Optics optics;   ///< gobo / prism, for the pool it throws
        /** Its colour ring round the lens, segment by segment (black:
         *  dark); empty: it has none (colourRingLive()). */
        QVector<QColor> ring;
    };
    /** Seconds on the clock gobo and prism rotation turn by; a test may pin
     *  it (m_opticsTime >= 0). Something turning keeps the view redrawing. */
    double opticsTime() const;
    mutable QElapsedTimer m_opticsClock;
    double m_opticsTime = -1.0;
    mutable bool m_opticsAnimating = false;
    bool m_opticsTickPending = false;
    /** The next frame of a turning gobo or prism with Live off, in @a ms --
     *  painted only once the view is on screen (onScreen()). */
    void opticsTickLater(int ms);
    /** The people targets stand for, as figures in the rig -- on the deck
     *  under them, chest at the aim height, facing downstage, and LIT: each
     *  face takes the colour of every beam passing through it that it faces,
     *  added up, over the room light. Only Person targets: every other kind is
     *  a point the light is aimed at, and a point has nothing to draw. */
    void drawStageFigures(QPainter &p) const;
    /** A staff or a candle (BLOCKING.md, "Props someone holds"), where its
     *  blocking puts it: on the deck, in a hand, or not drawn when off
     *  stage. structurestudioview_heldprops.cpp. */
    void drawHandProp(const class StageTarget *t, QPainter &p) const;

    /** A beam drawn this frame, kept so the figures it passes through can be
     *  lit by it. Filled by drawMoverSolid() during the depth-sorted pass,
     *  which draws fixtures before figures. */
    struct FrameBeam
    {
        QVector3D apex;
        QVector3D dir;
        double    halfAngle;
        double    length;
        QColor    colour;
        double    level;
        /** Lit from inside a box: the light leaves only through its top --
         *  the opening [ax0,ax1] x [ay0,ay1] at height az. */
        bool      apertured = false;
        /** All round (a lantern): no cone -- @c apex is the source and light
         *  falls off with distance from it (lightFactor(), beamCoverage()). */
        bool      omni = false;
        float     ax0 = 0, ay0 = 0, ax1 = 0, ay1 = 0, az = 0;
    };
    mutable QVector<FrameBeam> m_frameBeams;
    /** A sphere round each of m_frameBeams (same index), and its colour as
     *  floats: beamLightAt() passes over a beam that cannot reach a point
     *  with one distance, not the cone. Filled as it is asked for. */
    struct BeamBound { QVector3D centre; float reach2; float r, g, b; float factor; };
    mutable QVector<BeamBound> m_beamBounds;

    /* The light map (structurestudioview_lightmap.cpp). */
    void requestLightMap();
    void startLightMap();
    void lightMapDone(const LightMap::Grid &grid, quint64 key, double ms);
    void drawLightMap(QPainter &p) const;
    bool m_lightMapOn = false;
    bool m_lightBusy = false;           ///< a map is being worked out
    bool m_lightPending = false;        ///< ...and the lights changed since it started
    quint64 m_lightKey = 0;             ///< what the map in hand was worked out from
    quint64 m_lightBusyKey = 0;
    LightMap::Grid m_lightGrid;
    QImage m_lightImage;                ///< one pixel a grid point
    QPainterPath m_lightDark;           ///< the dark spots' outlines, in grid cells
    int m_lightSpots = 0;
    double m_lightComputeMs = 0.0;
    mutable double m_lightPaintMs = 0.0;
    /** What the overlay image was painted from (drawLightMap()). */
    struct LightPaintKey
    {
        qint64 image = 0;
        QTransform cells;
        QTransform world;
        qreal dpr = 1;
        int hints = 0;
        QRect box;
        bool operator==(const LightPaintKey &o) const
        {
            return image == o.image && cells == o.cells && world == o.world && dpr == o.dpr
                   && hints == o.hints && box == o.box;
        }
    };
    mutable LightPaintKey m_lightOverlayKey, m_lightSeenKey;
    mutable QImage m_lightOverlay;      ///< the map and its dark outlines as painted, for a still view
    mutable QImage m_lightLegend;       ///< the legend as painted
    mutable QString m_lightLegendKey;
    QElapsedTimer m_lightStarted;
    class QTimer *m_lightThrottle = nullptr;
    std::shared_ptr<std::atomic<bool>> m_lightCancel;

    /** What one drawing thread gathers while fixtures are drawn across the
     *  cores (drawFixturesInParallel()): its own ops and beams, in its
     *  fixtures' order, and what it found or worked out of the kept landings
     *  and meshes -- which stay read-only until every thread is done. */
    struct EmitContext
    {
        QVector<DrawOp> ops;
        QVector<FrameBeam> beams;
        bool pickable = false;
        bool opticsAnimating = false;
        QVector<const Throw *> throwHits;
        QVector<QPair<ThrowKey, Throw>> newThrows;
        QVector<const BeamMesh *> meshHits;
        QVector<QPair<BeamMeshKey, BeamMesh>> newMeshes;
    };
    /** This thread's, while it draws fixtures for drawFixturesInParallel();
     *  null on the GUI thread, where everything goes to the members. */
    static thread_local EmitContext *s_emit;
    QVector<DrawOp> &opsOut() const { return s_emit != nullptr ? s_emit->ops : m_ops; }
    QVector<FrameBeam> &beamsOut() const
    { return s_emit != nullptr ? s_emit->beams : m_frameBeams; }
    bool &emitPickable() const
    { return s_emit != nullptr ? s_emit->pickable : m_emitPickable; }
    void markOpticsAnimating() const
    {
        if (s_emit != nullptr)
            s_emit->opticsAnimating = true;
        else
            m_opticsAnimating = true;
    }
    /** The fixtures of drawRigDepthSorted(), drawn across the cores and their
     *  ops and beams put back in this order -- the frame they would have made
     *  one at a time. Lanterns and omni lights run scripts and ask devices on
     *  the GUI thread: drawn there, in their place. */
    void drawFixturesInParallel(QPainter &p, const QVector<quint32> &fids,
                                bool nameEveryone) const;
    /** How much of beam @p fb reaches @p at: 1 inside its cone, rolling off
     *  over a soft edge; 0 outside, past where it lands, or -- lit from inside
     *  a box -- unless the line from it to @p at goes out through the top. */
    static double beamCoverage(const FrameBeam &fb, const QVector3D &at);
    /** How bright a cone of half-angle @p half is relative to a 40-degree
     *  one carrying the same light: the same output over a wider solid angle
     *  is that much dimmer, in the air and where it lands. 1 for 40 degrees
     *  and narrower (spots are not made brighter); about 1/12 for a
     *  150-degree flood. */
    static double spreadFactor(double half);
    /** spreadFactor() for a beam, and for an all-round source the share of
     *  its light a surface a metre away gets (FrameBeam::omni). */
    static double lightFactor(const FrameBeam &fb);
    /** A lantern in the angled view: caps and posts of a cage round its
     *  light -- one point lit in @p live at @p level, or the LEDs at
     *  @p ledPts in @p ledCols -- seen through diffusing glass (it glows,
     *  each pane in the LEDs nearest it) or @p clearGlass (each LED seen),
     *  with a halo in the haze. */
    void drawLanternSolid(QPainter &p, const QVector3D corner[8], const QColor &cage,
                          const QColor &live, double level, double depthBias,
                          const QVector<QVector3D> &ledPts = QVector<QVector3D>(),
                          const QVector<QColor> &ledCols = QVector<QColor>(),
                          const QString &tag = QString(), bool clearGlass = false) const;
    /** The light this frame's beams put on a surface at @p at facing @p n,
     *  as RGB 0..255 sums (before exposure and the knee). */
    QVector3D beamLightAt(const QVector3D &at, const QVector3D &n) const;
    /** Where a bar of pixels' light comes from: along each lit section, up
     *  to six points spread evenly, each with the section's colour and its
     *  share of its level. Empty when nothing is lit. */
    /** A lit stretch of a source: where, its colour, its share of the
     *  fixture's OUTPUT (@c level, what reaches surfaces), and how bright its
     *  pixels are (@c brightness 0..1, colour times dimmer -- what haze shows
     *  right round it, however few lumens the fixture has). */
    struct BarLight { QVector3D at; QColor colour; double level; double brightness = 1.0; };
    /** In haze, the air right round each lit source glows: a soft halo by
     *  how bright its pixels are, not by its lumens -- faint LED strip glows
     *  without throwing beams it should not. */
    void drawHazeGlow(QPainter &p, const QVector<BarLight> &sources,
                      quint32 hostPlatform = UINT_MAX) const;
    /** How far from @p from toward the eye (@p eye, a unit vector) the first
     *  opaque thing stands -- a closed drape, a wall, a platform other than
     *  @p hostPlatform -- or -1 when nothing does within @p maxT. @p normal
     *  is the face it meets there. A scrim is seen through and does not
     *  count. */
    double opaqueTowardTheEye(const QVector3D &from, const QVector3D &eye, double maxT,
                              quint32 hostPlatform, QVector3D *normal) const;
    QVector<BarLight> barLights(class Fixture *fx, const struct FixtureRigProps &rp,
                                const struct FixtureVisualTraits &traits,
                                const QByteArray &vals, const QVector3D &centre) const;
    /** Where light from a lit stretch of a bar inside a box -- heads from
     *  @p a to @p b, firing along @p dir in a cone of @p half -- lands on the
     *  scenery after leaving through the box's top (@p aperture): the patch
     *  a cyc catches from the steps in front of it. Not where the AXIS lands:
     *  tipped 20 degrees, the axis clears a 6 m cyc while the cone's upstage
     *  edge washes its top. Points on the cloth, grouped by the piece they
     *  are on. */
    QVector<QVector<QVector3D> > washOnScenery(const QVector3D &a, const QVector3D &b,
                                               const QVector3D &dir, double half,
                                               const FrameBeam &aperture) const;
    /** washOnScenery() kept from frame to frame (m_washes) */
    QVector<QVector<QVector3D> > keptWashOnScenery(const QVector3D &a, const QVector3D &b,
                                                   const QVector3D &dir, double half,
                                                   const FrameBeam &aperture) const;
    /** @p heads holds one look per physical head; a shorter list reuses its
     *  last entry, so a single look drives every head alike. */
    void drawMoverSolid(QPainter &p, quint32 fid,
                        const struct FixtureVisualTraits &traits,
                        const QColor &col, const QVector<MoverHeadLook> &heads,
                        bool ambientLit = true, double beamAngle = 0.0) const;

    /** A laser (FixtureVisualTraits::projector) as solid parts: its box in
     *  a U yoke, the aperture window facing where it throws, its apertures
     *  lit in @p live at @p level (0: dark glass). Returns the parts, whose
     *  apertures its beams leave from. */
    struct ProjectorParts drawProjectorSolid(QPainter &p, quint32 fid, Fixture *fx,
                                             const struct FixtureRigProps &rp,
                                             const struct FixtureVisualTraits &traits,
                                             const QColor &housing, const QColor &live,
                                             double level, bool ambientLit,
                                             double depthBias) const;
    /** Where a laser's box and yoke go (projectorParts()), without drawing. */
    struct ProjectorParts projectorFor(quint32 fid, Fixture *fx, const struct FixtureRigProps &rp,
                                       const struct FixtureVisualTraits &traits) const;

    double fixtureLenM(quint32 fid) const;             ///< physical length (metres)
    /** A fixture's world CENTRE, correcting the plot's top-left anchor for
     *  positions that come straight from the stored XY. See the definition. */
    QVector3D fixtureCentre(quint32 fid) const;

    QVector3D fixtureAxisLocal(const struct FixtureRigProps &rp) const; ///< unit long axis in the frame

    /** The fixture's own orthonormal frame: @p L along its length, @p N out of
     *  the surface it is mounted on, @p H the remaining in-face axis. Three
     *  places built this by hand from the same studioMount switch. */
    void fixtureFrame(const struct FixtureRigProps &rp,
                      QVector3D &L, QVector3D &N, QVector3D &H) const;

    /** Which way is UP for a fixture's BODY -- the direction its head sits from
     *  its base. fixtureFrame()'s H is an axis, not a direction: its sign is
     *  whatever the cross product happened to produce, which is fine for the
     *  symmetric boxes most fixtures draw as and wrong for anything with a top
     *  and a bottom. Only the mover silhouette can tell the difference, and it
     *  is the one thing in the rig view that visibly has. */
    QVector3D fixtureBodyUp(const struct FixtureRigProps &rp) const;
    /** True when @p rp has a real structural mount (truss/pipe/tower/riser/
     *  deck) set. Attaching a fixture to any of these ALSO, as a side effect,
     *  usually makes it a member of that structure's own auto-created frame
     *  group (purely for Layers-tree/canvas select-together convenience) --
     *  that membership must never be treated as the fixture's actual
     *  positioning mechanism when a more specific one is already set. Used
     *  everywhere this class would otherwise check fixtureFrameGroup() first,
     *  to keep that check consistent with MonitorProperties::
     *  fixtureRigPosition()'s own precedence (structural mount wins; frame
     *  group is the fallback for a fixture with no other mount at all). */
    static bool hasStructuralMount(const struct FixtureRigProps &rp);
    QVector3D fixtureEndA(quint32 fid) const;          ///< world end A of the bar
    QVector3D fixtureEndB(quint32 fid) const;          ///< world end B of the bar
    /** Screen-space bounding rect of a tower-shelf-mounted fixture's drawn
     *  body (see drawFixtures()) in the current Front/Side plane -- the SAME
     *  geometry drawFixtures() paints, so hitTestFixture() can hit-test the
     *  shape actually on screen instead of the (irrelevant here) generic bar
     *  line. Only meaningful when the fixture is tower-shelf-mounted and
     *  m_plane is Front or Side; callers are expected to check that first. */
    QRectF towerFixtureBodyRect(quint32 fid) const;
    /** Radius (screen px) of a Mover's drawn head circle -- shared between
     *  drawFixtures() and hitTestFixture() so the hit area always matches
     *  what's on screen. Sized from the fixture's declared Physical width
     *  when there is one (most bundled/legacy defs still leave it at 0),
     *  otherwise falls back to the hasFocus heuristic (a focus/zoom channel
     *  implies a physically larger lens assembly). */
    double moverBaseRadius(const struct FixtureVisualTraits &traits) const;
    /** Total on-screen width of a mover unit (its declared Physical width). */
    double moverWidthPx(const struct FixtureVisualTraits &traits) const;
    /** The rotation handle drawn on the ONE selected fixture: a ring around
     *  its mount point with a knob to drag round it. Which angle it turns
     *  depends on the view, because a mouse can only honestly turn something
     *  about the axis pointing out of the screen:
     *    - Angle (studioAngle) when its length lies flat in the view -- the
     *      run spins about the axis out of the screen (moving it onto the
     *      viewed face first if that is not the one it is on);
     *    - Tilt (studioTilt) when looking down its length -- it rolls.
     *  None in any other view, or when it is locked, or for a body whose flat
     *  drawing ignores its orientation (movers, pars, a tower-shelf unit). */
    struct RotateHandle
    {
        enum Mode { None = 0, Angle, Tilt };
        Mode    mode = None;
        quint32 fid = Fixture::invalidId();
        QPointF centre;        ///< screen px: the pivot, the fixture's mount point
        double  radius = 0.0;  ///< screen px
        QPointF knob;          ///< screen px
        double  value = 0.0;   ///< current studioAngle / studioTilt, degrees
        /** +1 when turning the mouse counter-clockwise in PLANE coordinates
         *  increases the value, -1 when it decreases it. */
        double  sign = 1.0;
        /** >= 0: turning it means moving it onto this face (studioMount) with
         *  @c reframeTilt first -- the view is not looking at its own face. */
        int     reframeMount = -1;
        double  reframeTilt = 0.0;
    };
    RotateHandle rotateHandle() const;
    void drawRotateHandle(QPainter &p) const;
    /** Angle of @p px about @p centre in plane coordinates, degrees. */
    double planeAngleAround(const QPointF &centre, const QPointF &px) const;
    /** Turn the fixture being rotated to follow the pointer. @p snap = 15° steps (the default; Alt frees it). */
    bool rotateDragTo(const QPointF &px, bool snap);

    /** For the anchor platform: which local component the given face pins, and to
     *  what value. mount 0=Top(pin Z),1=Front(pin Y),2=Side(pin X). @p flip
     *  (studioFlip) on the Front plane is the BACK face: on a platform that is
     *  its upstage edge, y = 0, not the downstage one. */
    void facePin(int mount, int &pinComp, double &pinVal, bool flip = false) const;

    QList<const class Pipe *> standPipes(quint32 id) const;  ///< pipes on that stand

private:
    Doc     *m_doc;
    Kind     m_kind;
    quint32  m_id;
    /** The PROJECTION: Top, Front, Side or Angled. Back is kept as Front
     *  with m_fromBehind set, so every rule written for the Front elevation
     *  (which axes a drag sets, which face a pin uses, how a tower shelf is
     *  drawn) holds for Back without a second copy; plane() reports Back. */
    Plane    m_plane = Front;
    /** Looking at the Front projection from upstage (Plane::Back): the
     *  horizontal screen axis is reversed and the upstage side is nearer. */
    bool     m_fromBehind = false;
    bool     m_beams = true;   ///< draw beam cones for lit movers
    static bool s_moveSpeed;
    /** One follower per head (fixture id << 8 | unit): where it is drawn. */
    mutable QHash<quint64, MoveSpeed::Follower> m_followers;
    mutable bool m_followersMoving = false;   ///< some head is still travelling
    mutable QElapsedTimer m_moveClock;
    quint32  m_activeSceneId = 0xFFFFFFFF;
    /** The active scene is playing: its heads go where the DMX sends them. */
    bool activeSceneRunning() const;
public:
    /** Which way head @p unit of mover @p fid is drawn pointing: at the
     *  active scene's Aim target while the scene is only selected, where
     *  its pan and tilt send it once the scene runs (or with no target).
     *  Null when there is nothing to say. */
    QVector3D moverAim(quint32 fid, int unit = 0) const;
private:
    bool     m_lookRefreshPending = false;   ///< coalesces re-resolves
    /** Where a fixture is aimed, and in whose colour to say so.
     *
     *  The target's ID rather than its position, deliberately: a target gets
     *  dragged about with a mouse or a joystick, and caching where it WAS meant
     *  the rig view kept pointing there. The expensive part -- which fixtures a
     *  scene aims, and what it sends them -- is what the cache is for; a
     *  position is a hash lookup away and is read fresh every frame. */
    struct AimSpec
    {
        quint32 targetId = 0xFFFFFFFF;
        QColor  colour;
        /** A follow-spot scene aims at the SUBJECT -- deck height plus
         *  MonitorProperties::aimSubjectHeight() -- not at the target's own Z,
         *  so the beam lands on someone's chest rather than their feet. This is
         *  QLCPalette's rule; the two have to agree or Edit and the rig view
         *  point different ways. */
        bool    subjectHeight = false;
        /** On a line target: how far along it (0..1) this head lands; -1 =
         *  not a line. */
        double  lineFraction = -1.0;
        /** A multi-arm fixture on a line: each arm's own place, by head
         *  index (-1 = not one of its arms). */
        QVector<double> armFractions;
        /** On an area it covers (AreaCover): this head's zone, as its
         *  centre's offset from the area's centre -- read back fresh, so a
         *  dragged area is followed. */
        bool hasArea = false;
        QPointF areaOffset;
        /** A multi-arm fixture: each arm's own zone, by head index. */
        QHash<int, QPointF> armAreaOffsets;
    };
    /** The live world point a fixture is aimed at, or false if it aims at
     *  nothing. Resolved per frame from the target's CURRENT position. */
    bool aimPointFor(quint32 fid, QVector3D &out) const;
    /** The same for unit (head) @p unit: an arm of a multi-arm fixture
     *  (AimSolver::arms()) has its own point -- on a line its own place --
     *  and @p origin, when given, gets where the arm aims from. */
    bool aimPointFor(quint32 fid, int unit, QVector3D &out, QVector3D *origin = nullptr) const;
    /** fixture id -> the target it is aimed at, from the active scene's Aim
     *  palettes. Rebuilt when the scene or the rig changes, NOT per frame:
     *  resolving it per fixture per frame would be quadratic in the rig. */
    QHash<quint32, AimSpec> m_aimTarget;
    void rebuildAimTargets();
    /** What the selected scene would SEND, per fixture, as a channel-value
     *  array shaped exactly like live DMX -- so every colour, level and beam
     *  rule downstream reads it without knowing the difference. */
    QHash<quint32, QByteArray> m_sceneValues;
    /** A dashed run from a head to where it is aimed -- the same thing the
     *  studio draws, so the two views say it the same way. */
    void drawAimTrace(QPainter &p, const QVector3D &from, const QVector3D &to,
                      const QColor &colour) const;
    int      m_rotation = 0;   ///< view turn, 0..3 quarter turns clockwise
    /* A gentle three-quarter reads as a rigging drawing rather than a drafting
       projection: the truss body shows in three-quarter, fixtures stay legible,
       and upstage/downstage separates without a long truss sweeping steeply off
       across the frame the way a true isometric makes it. */
    double   m_azimuthDeg = 20.0;    ///< Angled plane: swing around the stage
    double   m_elevationDeg = 30.0;  ///< Angled plane: eye height above the floor
    bool     m_liveValues = false;   ///< paint DMX output instead of gel colours
    double   m_ambient = 0.62;       ///< room light, 0 = blackout .. 1 = work light
    double   m_haze = 1.0;           ///< haze in the air (setHaze())
    class QTimer *m_liveTimer = nullptr;
    /** Whether anything this view draws changed since the last frame: the
     *  live channel values against the frame's snapshot, the active scene
     *  starting or stopping, a gobo turning, or a model edit (m_liveDirty). */
    bool liveInputsChanged() const;
    /** A channel value moved since the last frame. */
    bool liveValuesChanged() const;
    /** Exposed on screen: visible, its window neither minimised nor covered
     *  (QWindow::isExposed()), and some of it not clipped away. */
    bool onScreen() const;
    bool     m_liveDirty = true;      ///< the rig or focus changed since the last frame
    bool     m_paintedSceneRunning = false;   ///< activeSceneRunning() at the last frame
    bool     m_settleFrame = false;   ///< one more frame after an edit (liveTick())
    bool     m_settlePending = false; ///< that frame is on its way
    int      m_paintCount = 0;        ///< frames painted (paintCount())
    /** What each LED of a lantern shows (its device's live view, or its
     *  look's colour). */
    class LanternPixels *m_lanternPixels = nullptr;
    mutable QHash<QString, QImage> m_patterns;   ///< patternImage() cache
    /** One face of a person, as the view lays it out (drawStageFigures()) */
    struct FigureFace { QPolygonF poly; QVector<double> vz; double depth = 0.0; QVector3D centre, normal; };
    struct FigureFaces
    {
        QVector3D foot; float tall = 0.0f; int seg = 0; bool coarse = false; bool built = false;
        QVector2D facing = QVector2D(0.0f, 1.0f);
        quint64 lightKey = 0; QVector<QColor> colours;  ///< the shading, and what it was for
        QVector<FigureFace> faces;
    };
    FigureFaces &figureFaces(int index, const QVector3D &foot, float tall, int seg, bool coarse,
                             const QVector2D &facing) const;
    mutable QVector<FigureFaces> m_figureFaces;   ///< by position in the drawn list
    mutable QVector<double> m_figureViewKey;
    bool     m_timerTick = false;    ///< liveTick() is running from the live timer
    bool     m_qualityFrame = false; ///< one full-quality frame after a light run
    bool     m_valueFrame = false;   ///< the next frame is value-driven (frame budget)
    bool     m_degraded = false;     ///< in a light run: frames are drawn without supersampling
    bool     m_hoverTickPending = false;  ///< Operate: a pointer frame waiting its turn
    QElapsedTimer m_lastFrameAt;     ///< when the last frame started
    QElapsedTimer m_lastValueAt;     ///< when the last value-driven frame ended
    class QTimer *m_degradeSettle = nullptr;  ///< the full-quality frame after values stop
    static qint64 processCpuNs();
    /** Every view there is, for anyLiveOnScreen() (UI thread) */
    static QSet<StructureStudioView *> s_views;
public:
    /** @a light seen through a @a gel (a filter: each channel scaled by the gel's) */
    static QColor gelled(const QColor &light, const QColor &gel);
private:
    double   m_frameMs = 0.0;        ///< smoothed repaint cost, for the live rate
    mutable int m_lastOpCount = 0;   ///< primitives in the last angled frame
    bool     m_lookOnly = false;     ///< see setLookOnly()
    quint32  m_lookPick = UINT_MAX;  ///< the fixture a look-only press landed on
    bool     m_focusOn = false;      ///< setFocus(): refit() frames m_focusCentre instead
    QVector3D m_focusCentre;
    double   m_focusHalfM = 1.0;
    bool     m_decorations = true;
    bool     m_showNames = false;
    class HazardViz *m_hazards = nullptr;
    class OnViewTag *m_onView = nullptr;
    bool m_onViewShown = true;
    /** The tag clear of the rulers of the flat views, and only with them. */
    void placeOnViewTag();
    /** A fixture's values as drawn: OutputRuleKeeper::drawnValues() */
    QByteArray pictureValues(Fixture *fx) const;
    /** The hazard fixtures: their state ring (yellow: the next cue fires
     *  it; red: out now) and their effect, over the rig. */
    void drawHazards(QPainter &p) const;
    /** Last frame, per hazard drawn: its state, +16 when its effect was
     *  drawn (tests: a burst is drawn only while its output is live). */
    mutable QHash<quint32, int> m_hazardDrawn;
    bool hazardDrawnHere(quint32 fid) const;
    bool hazardNamed(quint32 fid) const;
    bool namesEveryone() const { return m_decorations && (m_kind != StageKind || m_showNames); }
    bool     m_zoomed = false;       ///< zoomed or panned by hand: refit() must not stomp it
    bool     m_orbiting = false;     ///< dragging the empty canvas to swing the camera
    QPointF  m_orbitLast;

    double   m_scale = 60.0;    ///< pixels per metre
    double   m_fitScale = 60.0; ///< the scale refit() last chose: how far in m_scale is
    QPointF  m_originPx;        ///< where world (a=0,b=0) lands on screen
    bool     m_panning = false;
    QPointF  m_panLast;
    quint32  m_dragFid = Fixture::invalidId();   ///< fixture being dragged
    quint32  m_dragBarId = UINT_MAX;             ///< bar being dragged (== Truss::invalidId())
    quint32  m_dragPipeBarId = UINT_MAX;         ///< crossbar being dragged (== Pipe::invalidId())
    bool     m_dragged = false;
    /** A drag of several selected fixtures together: each keeps its offset
     *  from the pointer, so they move as one rather than piling up on it. */
    QList<quint32> m_dragGroup;
    QHash<quint32, QPointF> m_dragGroupStart;  ///< each one's screen centre at the press
    QPointF  m_dragPressPx;
    QPoint   m_pressPx;             ///< where the left button went down
    bool     m_dragBegun = false;   ///< the pointer has gone the drag distance since
    QPointF  m_dragFidStartPx;   ///< the dragged fixture's screen centre at the press
    bool     m_pressedSelected = false;  ///< pressed one of several: a click narrows to it
    RotateHandle m_rotate;          ///< handle being dragged (mode None = not rotating)
    double   m_rotateLastMouse = 0.0;   ///< pointer's plane angle at the last move
    double   m_rotateTurned = 0.0;      ///< degrees turned since the press, unwrapped
    bool     m_hoverKnob = false;       ///< pointer is over a rotation knob
    quint32  m_resizeBoom = 0; ///< +1 boom id whose top is being dragged (0 = none)
    QPointF  m_cursorPx;       ///< last pointer position (for the ruler readout)
    bool     m_hasCursor = false;
    bool     m_locked = true;   ///< movement prevented until unlocked
    bool     m_holdsLifted = false; ///< setHoldsLifted()
    QSet<quint32> m_highlight;  ///< ring-highlighted fixtures (tree selection)
    bool m_writingSelection = false;  ///< setting the programmer selection (Q201)
    class SelectionHintChip *m_selectionHint = nullptr;    ///< Q201's near-miss chip
public:
    class SelectionHintChip *selectionHint() const { return m_selectionHint; }
private:
    QSet<quint32> m_unsaved;    ///< Focus mode: lights with unsaved changes
    quint32  m_selectedBarId = UINT_MAX;  ///< highlighted bar (canvas/tree selection)
    quint32  m_selectedPipeBarId = UINT_MAX;  ///< highlighted crossbar (canvas/tree selection)
};

/** @} */

#endif // STRUCTURESTUDIOVIEW_H
