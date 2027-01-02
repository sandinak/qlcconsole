/*
  Q Light Controller Plus
  structurestudioview.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <deque>
#include <algorithm>
#include <limits>
#include <QApplication>
#include <QPainter>
#include <QMatrix4x4>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QNativeGestureEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QContextMenuEvent>
#include <QMimeData>
#include <QDataStream>
#include <QSet>
#include <QtMath>
#include <QScopeGuard>
#include <QTimer>
#include <QDateTime>
#include <QWindow>
#include <QElapsedTimer>
#include <functional>
#include <QSettings>
#include <QThread>
#include <QSemaphore>
#include <QThreadPool>
#include <QDebug>
#include <cmath>

#include "structurestudioview.h"
#include "steadyclock.h"
#include "hazardviz.h"
#include "onview.h"
#include "outputrulekeeper.h"
#include "candleremote.h"
#include "whyonpanel.h"
#if defined(Q_OS_UNIX)
#include <time.h>
#endif
#include "focussession.h"
#include "programmercontroller.h"
#include "showtreeview.h"
#include "righeads.h"
#include "humanfigure.h"
#include "performerfill.h"
#include "rigowner.h"
#include "fixturevisualtraits.h"
#include "lanternpixels.h"
#include "fountain.h"
#include "monitorproperties.h"
#include "monitor.h"
#include "selectionhintchip.h"
#include "pipe.h"
#include "stand.h"
#include "tower.h"
#include "truss.h"
#include "stageplatform.h"
#include "showreview.h"
#include "fixture.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlcphysical.h"
#include "effectscriptrunner.h"
#include "doc.h"
#include "qlceventpos.h"
#include "scene.h"
#include "scenevalue.h"
#include "qlcpalette.h"
#include "fixturegroup.h"
#include "function.h"
#include "zraster.h"
#include "rhiraster.h"
#include "systemprobe.h"
#include "aimsolver.h"
#include "areacover.h"
#include "linecurve.h"
#include "apputil.h"
#include <QScopedValueRollback>
#include <array>
#include <QVarLengthArray>

/* The flat grey a fixture HOUSING is drawn in, before room light. Matches the
 * studio's body fill (QColor(33,33,33)) closely enough to read as the same
 * object in both windows, a shade up so it still separates from the deck. */
static const int BODY_GREY = 52;
/** m_pickRow when the CPU drew the frame: the depth of every row is there. */
static const int kPickWholeFrame = -2;

StructureStudioView::StructureStudioView(Doc *doc, Kind kind, quint32 id, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_kind(kind)
    , m_id(id)
{
    // F1: the whole rig's guide section, or mounting for a structure's editor.
    setProperty("helpTopic", kind == StageKind ? QStringLiteral("lighting-studio.md#angled--the-free-3d-view")
                                               : QStringLiteral("lighting-studio.md#mounting-a-fixture"));
    setMinimumSize(360, 320);
    s_views.insert(this);
    m_hazards = new HazardViz(doc, this);
    connect(m_hazards, &HazardViz::changed, this, [this]() {
        m_valueFrame = true;        // a moving plume: the light frame, one full one after
        update();
    });
    if (kind == StageKind)
    {
        m_onView = new OnViewTag(doc, this);
        m_onView->setFollowsOutput(m_liveValues);
        placeOnViewTag();
    }
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);   // fixtures dragged in from the source tree
    // ⌘I ("Why is this on?") opens on what is picked here.
    connect(this, &StructureStudioView::fixturesSelected, this,
            [](const QList<quint32> &ids) { WhyOnPanel::noteSelection(ids); });
    /* One selection (Q201): a click or a rubber band here is the
       programmer's selection -- the Workbench, the plot and every other
       Studio view follow it -- and the ring here follows it back, whoever
       set it. Our own write is not followed (no loop). */
    connect(this, &StructureStudioView::fixturesSelected, this, [this](const QList<quint32> &ids) {
        m_writingSelection = true;
        if (Monitor *mon = Monitor::instance())
            mon->pickFixtures(ids, true);
        else
            m_doc->programmer()->setProgrammerSelection(ids, ProgrammerController::PickedInRigView);
        m_writingSelection = false;
        // Q201: a group but for one or two (or one stray) -- offered here.
        if (m_selectionHint == nullptr)
            m_selectionHint = new SelectionHintChip(m_doc, this);
        QPoint anchor;
        if (!ids.isEmpty())
            anchor = w2s(fixtureCentre(ids.last())).toPoint();
        m_selectionHint->offer(SelectionShape::hint(m_doc, ids), anchor);
        // Ring what it is now: something that follows may have widened it
        // (the Show Tree's Workbench jumps to the fixture's whole layer).
        followProgrammerSelection();
    });
    connect(m_doc, &Doc::programmerSelectionChanged, this, [this]() {
        if (!m_writingSelection)
            followProgrammerSelection();
    });
    // The whole rig opens on what is marked now.
    if (m_kind == StageKind)
    {
        const QList<quint32> sel = m_doc->programmer()->markedSelection();
        m_highlight = QSet<quint32>(sel.begin(), sel.end());
    }
    // Q350: a curtain held while editing, or let go: drawn again.
    if (m_doc != nullptr && m_doc->outputRuleKeeper() != nullptr)
        connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::stageMachineryChanged, this, [this]() {
            m_liveDirty = true;
            update();
        });
    m_lanternPixels = new LanternPixels(doc, this);
    connect(m_lanternPixels, &LanternPixels::changed, this, QOverload<>::of(&QWidget::update));

    {
        QSettings s;
        m_supersample = qBound(1, s.value(QStringLiteral("monitor/rig/supersample"), 2).toInt(), 4);
        m_renderThreads = qMax(0, s.value(QStringLiteral("monitor/rig/threads"), 0).toInt());
        m_maxFps = qBound(10, s.value(QStringLiteral("monitor/rig/maxfps"), 30).toInt(), 120);
        m_gpuWanted = s.value(QStringLiteral("monitor/rig/gpu"), true).toBool();
    }

    /* Re-resolve the selected look when it changes underneath us.
     *
       What a scene SENDS is cached, because resolving palettes per fixture per
       frame is far too expensive -- but a cache of something the user is
       actively editing goes stale the moment they edit it. Changing a look's
       colour from white to blue left the rig view showing white, for exactly
       the same reason dragging a target left the beams pointing at where it
       used to be.
     *
       COALESCED, and for the same reason the studio coalesces its aim lines: a
       single joystick tick emits one functionChanged per fixture per channel,
       and a full re-resolve for each would be dozens of rebuilds for one
       visible change. */
    // Fixture names are drawn beside them: a rename shows at once.
    auto renamed = [this]() {
        m_pickNamesStale = true;
        update();
    };
    connect(m_doc, &Doc::fixtureChanged, this, renamed);
    // And a group's name, beside the lights picked.
    connect(m_doc, &Doc::fixtureGroupAdded, this, renamed);
    connect(m_doc, &Doc::fixtureGroupRemoved, this, renamed);
    connect(m_doc, &Doc::fixtureGroupChanged, this, renamed);
    // Auto fixtures drawn as their closest look, or not: classified per
    // frame already, so a repaint is all it takes.
    if (m_doc->monitorProperties() != nullptr)
        connect(m_doc->monitorProperties(), &MonitorProperties::autoStageLooksChanged,
                this, [this](bool) { reload(); });
    // An LED map edited: its heads move at once.
    if (m_doc->monitorProperties() != nullptr)
        connect(m_doc->monitorProperties(), &MonitorProperties::headLayoutChanged, this,
                [this](const QString &) { update(); });
    connect(m_doc, &Doc::functionChanged, this, [this](quint32 fid) {
        if (fid != m_activeSceneId || m_lookRefreshPending)
            return;
        m_lookRefreshPending = true;
        QTimer::singleShot(0, this, [this]() {
            m_lookRefreshPending = false;
            rebuildAimTargets();
            update();
        });
    });
    /* With Live on, the timer repaints only when something moved (liveTick()).
       Channel values it compares for itself; edits to the rig -- a fixture
       dragged on the 2D plot, a truss moved in the Studio, a target placed, a
       head changed in Focus mode -- arrive here and are drawn on the next
       tick, coalesced, however many of them a drag sends. */
    auto rigEdited = [this]() { m_liveDirty = true; };
    connect(m_doc, &Doc::modified, this, rigEdited);
    connect(m_doc, &Doc::modeChanged, this, rigEdited);
    // Design marks fewer than Operate (markedSelection()).
    if (m_kind == StageKind)
        connect(m_doc, &Doc::modeChanged, this, [this]() {
            if (m_highlightFollows)
                followProgrammerSelection();
        });
    if (MonitorProperties *props = m_doc->monitorProperties())
    {
        connect(props, &MonitorProperties::rigPropsChanged, this, rigEdited);
        connect(props, &MonitorProperties::stageTargetsChanged, this, rigEdited);
        // A candle lit or put out by its remote (CandleRemote).
        connect(CandleRemote::of(m_doc), &CandleRemote::changed, this, [this]() { m_liveDirty = true; update(); });
    }
    // Another light, or another mark: a frame of its own, as no value changes.
    if (m_kind == StageKind && m_doc->effectScriptRunner() != nullptr)
        connect(m_doc->effectScriptRunner(), &EffectScriptRunner::shadowsChanged, this,
                [this]() { m_liveDirty = true; update(); });
    if (FocusSession *fs = (m_doc->programmer() != nullptr) ? m_doc->programmer()->focusSession() : nullptr)
    {
        connect(fs, &FocusSession::started, this, rigEdited);
        connect(fs, &FocusSession::stopped, this, rigEdited);
        connect(fs, &FocusSession::currentChanged, this, rigEdited);
        connect(fs, &FocusSession::offsetChanged, this, rigEdited);
        connect(fs, &FocusSession::referenceChanged, this, rigEdited);
    }

    // Top plane reads best for a tower/platform footprint; a boom/truss reads
    // best in a vertical elevation. Default Front for the rest.
    m_plane = (kind == TowerKind) ? Top : Front;
}

void StructureStudioView::setPlane(Plane p)
{
    if (plane() == p)
        return;
    // Back is the Front projection from the other side (see m_fromBehind).
    m_fromBehind = (p == Back);
    m_plane = m_fromBehind ? Front : p;
    m_zoomed = false;   // re-frame: this is a deliberate view change
    refit();
    placeOnViewTag();
    update();
}

void StructureStudioView::placeOnViewTag()
{
    if (m_onView == nullptr)
        return;
    const bool rulers = m_plane != Angled;
    m_onView->setMargins(rulers ? 42 : 10, m_lightMapOn ? 64 : rulers ? 30 : 10);   // over the light map's legend
    m_onView->setVisible(m_decorations && m_onViewShown);
}

void StructureStudioView::reload()
{
    m_zoomed = false;   // re-frame: this is a deliberate view change
    rigMayHaveMoved();                  // the rig has changed: measure it again
    refit();
    update();

    /* The aim association depends on the rig's geometry and on which
       fixtures exist, so it is rebuilt with everything else. */
    rebuildAimTargets();
}

void StructureStudioView::followProgrammerSelection()
{
    const ProgrammerController *pc = m_doc->programmer();
    QList<quint32> sel = pc->markedSelection();
    if (m_kind != StageKind)
    {
        // It names and tints what is selected, wherever: but for the tree's.
        if (pc->pickPlace() != ProgrammerController::PickedInTree)
            sel = pc->programmerSelection();
        // A structure's editor rings only what is mounted on it.
        const QList<quint32> mounted = mountedFixtures();
        const QSet<quint32> here(mounted.begin(), mounted.end());
        sel.erase(std::remove_if(sel.begin(), sel.end(),
                                 [&here](quint32 fid) { return !here.contains(fid); }), sel.end());
    }
    setHighlight(sel);
    m_highlightFollows = true;
}

void StructureStudioView::setHighlight(const QList<quint32> &ids)
{
    m_highlightFollows = false;
    m_highlight = QSet<quint32>(ids.begin(), ids.end());
    m_pickNamesStale = true;
    update();
}

/* The room level at which every mark has its full colour: Dim. Below it
 * colour drains out of whatever is not light (roomInk()), to none in a
 * Blackout; Dim, House and Work light look as they always have. */
static const double kRoomColourFull = 0.30;
/* The selection's one grey in a Blackout, at 45° and in the flat views
 * alike: clear of an unselected edge (faint, roomEdge()), never a colour. */
static QColor selectionGrey() { return QColor(128, 130, 136); }

void StructureStudioView::setUnsavedMarks(const QList<quint32> &ids)
{
    const QSet<quint32> marks(ids.begin(), ids.end());
    if (marks == m_unsaved)
        return;
    m_unsaved = marks;
    update();
}

void StructureStudioView::drawUnsavedMarks(QPainter &p) const
{
    if (m_unsaved.isEmpty())
        return;
    /* Over the rig, like the stage marks: a light being focused that has
       changes not saved yet. The one being focused keeps its own ring and
       gets only the badge. */
    /* A status mark, not decoration: it keeps its colour in a Blackout (the
       invariant's exception, as a clash's red is). */
    const QColor pending(240, 200, 40);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    for (quint32 fid : m_unsaved)
    {
        if (m_doc->fixture(fid) == nullptr)
            continue;
        const QPointF c = w2s(fixtureCentre(fid));
        const double r = 14.0;
        if (!m_highlight.contains(fid))
        {
            p.setPen(QPen(pending, 2.5, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(c, r, r);
        }
        p.setPen(QPen(QColor(40, 30, 0), 1.0));
        p.setBrush(pending);
        p.drawEllipse(c + QPointF(r * 0.72, -r * 0.72), 4.5, 4.5);
    }
    p.restore();
}

void StructureStudioView::setBarHighlight(quint32 barId)
{
    m_selectedBarId = barId;
    update();
}

void StructureStudioView::setPipeBarHighlight(quint32 barId)
{
    m_selectedPipeBarId = barId;
    update();
}

/*********************************************************************
 * Projection
 *********************************************************************/

const StructureStudioView::Trig &StructureStudioView::angledTrig() const
{
    /* The camera's sines and cosines, worked out when it turns -- not for
       every point projected, which was several hundred thousand times a
       lit frame. */
    if (m_trig.az != m_azimuthDeg || m_trig.el != m_elevationDeg)
    {
        const double A = qDegreesToRadians(m_azimuthDeg);
        const double E = qDegreesToRadians(m_elevationDeg);
        m_trig = Trig{ m_azimuthDeg, m_elevationDeg, qCos(A), qSin(A), qCos(E), qSin(E) };
    }
    return m_trig;
}

QPointF StructureStudioView::project(const QVector3D &w) const
{
    switch (m_plane)
    {
    case Front: return QPointF(w.x(), w.z());
    case Side:  return QPointF(w.y(), w.z());
    case Angled:
    {
        /* Orthographic axonometric from azimuth A and elevation E.
         *
         * Derived rather than eyeballed, so it degenerates to the exact Front
         * view at A=E=0 and to the Top view at E=90 -- a projection that does
         * not agree with the flat views at their own angles would make the
         * angled look untrustworthy for judging a rig.
         *
         * The eye looks toward the origin from downstage (+Y is downstage
         * here, see the axis note in monitorproperties.cpp), lifted by E and
         * swung by A:
         *     view dir  d = (-sinA cosE, -cosA cosE, -sinE)
         *     screen right r = (cosA, -sinA, 0)        (horizontal, perp to d)
         *     screen up    u = d x r = (-sinE sinA, -sinE cosA, cosE)
         * and the in-plane coordinates are just the projections onto them. */
        const Trig &t = angledTrig();
        const double cA = t.cA, sA = t.sA, cE = t.cE, sE = t.sE;
        const double a = double(w.x()) * cA - double(w.y()) * sA;
        const double b = -double(w.x()) * sE * sA
                         - double(w.y()) * sE * cA
                         + double(w.z()) * cE;
        return QPointF(a, b);
    }
    case Top:
    default:    return QPointF(w.x(), w.y());
    }
}

void StructureStudioView::setAngledView(double azimuthDeg, double elevationDeg)
{
    // Elevation is clamped to the quarter that actually looks AT the rig: below
    // 0 you are under the stage, above 90 the view turns over.
    const double az = std::fmod(std::fmod(azimuthDeg, 360.0) + 360.0, 360.0);
    const double el = qBound(0.0, elevationDeg, 90.0);
    if (qFuzzyCompare(az, m_azimuthDeg) && qFuzzyCompare(el, m_elevationDeg))
        return;
    m_azimuthDeg = az;
    m_elevationDeg = el;
    if (m_plane == Angled)
    {
        refit();
        update();
    }
    emit angledViewChanged(m_azimuthDeg, m_elevationDeg);
}

/* The in-plane (a,b) -> screen OFFSET mapping, with the view rotation applied.
 *
 * Rotation is deliberately a VIEW transform and nothing more: it lives here, in
 * the one place world coordinates become pixels, so stored coordinates never
 * move and everything routed through w2s()/screenToPlane() -- drawing, dragging,
 * hit-testing, the rulers -- follows for free. Quarter turns only, so the
 * handedness of the plot is preserved: a rotated plan still tells the truth
 * about which side of the stage a fixture is on. (A MIRROR would not, which is
 * why "downstage at the top with stage right still on the left" is not offered
 * here -- that flips the sense of every direction on the plot.)
 *
 * Back reverses the horizontal, and that is NOT such a mirror: it is where
 * the eye really is. Standing upstage and looking downstage, stage left IS on
 * your left -- the same picture the angled view gives at 180 degrees round
 * and no height (project() there gives a = -X). Doing it here, in the one
 * mapping, rather than with a negated 'a' in project(), keeps Back's in-plane
 * coordinates identical to Front's, so every drag, pin and pick rule written
 * for Front applies to Back unchanged; and since only coordinates are mapped
 * -- the painter is never scaled by -1 -- text and icons are not mirrored. */
QPointF StructureStudioView::planeToScreenVec(const QPointF &ab) const
{
    // Top reads Y downward like a plan; every other view (including Angled)
    // has "up the screen" as its b axis.
    const double vSign = (m_plane == Top) ? 1.0 : -1.0;
    const double hSign = m_fromBehind ? -1.0 : 1.0;   // Back: seen from upstage
    const QPointF v(hSign * ab.x() * m_scale, vSign * ab.y() * m_scale);
    switch (m_rotation & 3)
    {
    case 1:  return QPointF(-v.y(),  v.x());   // 90 deg clockwise
    case 2:  return QPointF(-v.x(), -v.y());   // 180
    case 3:  return QPointF( v.y(), -v.x());   // 270
    default: return v;
    }
}

QPointF StructureStudioView::screenVecToPlane(const QPointF &vIn) const
{
    QPointF v = vIn;
    switch (m_rotation & 3)                    // the inverse turn
    {
    case 1:  v = QPointF( vIn.y(), -vIn.x()); break;
    case 2:  v = QPointF(-vIn.x(), -vIn.y()); break;
    case 3:  v = QPointF(-vIn.y(),  vIn.x()); break;
    default: break;
    }
    const double vSign = (m_plane == Top) ? 1.0 : -1.0;
    const double hSign = m_fromBehind ? -1.0 : 1.0;
    return QPointF(v.x() / (hSign * m_scale), v.y() / (vSign * m_scale));
}

QPointF StructureStudioView::w2s(const QVector3D &w) const
{
    return m_originPx + planeToScreenVec(project(w));
}

QPointF StructureStudioView::screenToPlane(const QPointF &px) const
{
    return screenVecToPlane(px - m_originPx);
}

void StructureStudioView::setAmbient(double level)
{
    const double v = qBound(0.0, level, 1.0);
    if (qFuzzyCompare(v, m_ambient))
        return;
    m_ambient = v;
    update();
}

void StructureStudioView::setHaze(double level)
{
    const double v = qBound(0.0, level, 3.0);
    if (qFuzzyCompare(v + 1.0, m_haze + 1.0))
        return;
    m_haze = v;
    update();
}

double StructureStudioView::fixtureOutput(Fixture *fx, bool *known) const
{
    /* "are we gauging the luminosity based on the actual devices" -- we were
       not: a 10-lumen WS2812 step strip threw the light of a 180 W bar, and
       ninety-six of them washed the floor white. The lumens are the light
       map's own (LightMap::fixtureLumens()): one figure for both. */
    return LightMap::fixtureLumens(fx, known) / LightMap::referenceLumens();
}

QColor StructureStudioView::gelled(const QColor &light, const QColor &gel)
{
    if (!gel.isValid() || !light.isValid())
        return light;
    return QColor(light.red() * gel.red() / 255, light.green() * gel.green() / 255,
                  light.blue() * gel.blue() / 255);
}

/** The process's CPU time in ns (every thread: the render fans out); time
 *  passed where there is no process clock. */
qint64 StructureStudioView::processCpuNs()
{
#if defined(Q_OS_UNIX) && defined(CLOCK_PROCESS_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) == 0)
        return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
    return SteadyClock::ms() * 1000000LL;
}

void StructureStudioView::setLiveValues(bool on)
{
    if (m_liveValues == on)
        return;
    m_liveValues = on;
    if (m_onView != nullptr)
        m_onView->setFollowsOutput(on);
    m_degraded = false;         // on or off, it starts at full quality

    /* Repaint on a TIMER rather than on Fixture::valuesChanged(). This view
       paints the whole rig in one go, so a per-signal repaint would redraw
       every structure and fixture once per changed fixture per DMX frame --
       hundreds of full repaints a second for a running chase. 25 Hz is past
       what anyone can see and costs at most one repaint per tick however
       busy the show is.

       And NO repaint when nothing moved: every tick used to repaint whether
       or not a value had changed, so a show left open and idle drew the whole
       rig 25 times a second for as long as the window was up -- 3.8 cores
       for 19 hours on a real show. liveTick() decides. */
    if (on)
    {
        if (m_liveTimer == nullptr)
        {
            m_liveTimer = new QTimer(this);
            connect(m_liveTimer, &QTimer::timeout, this, [this]() {
                m_timerTick = true;
                liveTick();
                m_timerTick = false;
            });
        }
        m_liveDirty = true;
        m_liveTimer->start(1000 / m_maxFps);
    }
    // (the interval re-tunes itself from the measured frame cost -- paintEvent)
    else if (m_liveTimer != nullptr)
    {
        m_liveTimer->stop();
    }
    update();
}

void StructureStudioView::setSupersample(int factor)
{
    const int f = qBound(1, factor, 4);
    if (f == m_supersample)
        return;
    m_supersample = f;
    QSettings().setValue(QStringLiteral("monitor/rig/supersample"), f);
    update();
}

void StructureStudioView::setRenderThreads(int threads)
{
    m_renderThreads = qMax(0, threads);
    QSettings().setValue(QStringLiteral("monitor/rig/threads"), m_renderThreads);
    update();
}

void StructureStudioView::setMaxFrameRate(int fps)
{
    m_maxFps = qBound(10, fps, 120);
    QSettings().setValue(QStringLiteral("monitor/rig/maxfps"), m_maxFps);
    if (m_liveTimer != nullptr)
        m_liveTimer->setInterval(1000 / m_maxFps);
}

StructureStudioView::Camera StructureStudioView::camera() const
{
    Camera c;
    c.plane = int(plane());
    c.rotation = m_rotation;
    c.azimuth = m_azimuthDeg;
    c.elevation = m_elevationDeg;
    c.zoomed = m_zoomed;
    c.scale = m_scale;
    c.origin = m_originPx;
    c.width = width();
    c.height = height();
    return c;
}

void StructureStudioView::setCamera(const Camera &c)
{
    setPlane(Plane(qBound(0, c.plane, int(Back))));
    setRotation(c.rotation);
    setAngledView(c.azimuth, c.elevation);
    if (c.zoomed && c.scale > 0.0)
    {
        // The zoom by hand: the same scale, and the same point in the middle.
        m_zoomed = true;
        m_scale = qBound(4.0, c.scale, 4000.0);
        m_originPx = c.origin;
        if (c.width > 0 && c.height > 0)
            m_originPx += QPointF((width() - c.width) / 2.0, (height() - c.height) / 2.0);
    }
    else
    {
        m_zoomed = false;
        refit();
    }
    update();
}

double StructureStudioView::nextFrameEstimate(double estimate, double ms)
{
    if (estimate <= 0.0)
        return ms;
    if (ms < estimate)
        return estimate * 0.5 + ms * 0.5;
    return estimate * 0.8 + qMin(ms, estimate * 3.0) * 0.2;
}

QString StructureStudioView::renderBackendLabel() const
{
    if (gpuActive())
        return tr("GPU · %1").arg(RhiRaster::availableBackend());
    return tr("CPU");
}

int StructureStudioView::operateFrameRate()
{
    return qBound(5, QSettings().value(QStringLiteral("monitor/rig/operatefps"), 15).toInt(), 120);
}

void StructureStudioView::setRotation(int quarterTurns)
{
    const int r = ((quarterTurns % 4) + 4) % 4;
    if (m_rotation == r)
        return;
    m_rotation = r;
    m_zoomed = false;   // re-frame: this is a deliberate view change
    refit();
    update();
}

bool StructureStudioView::dragFixtureTo(quint32 fid, const QPointF &px)
{
    /* The angled view has no honest inverse: screenToPlane() can only undo a
       projection that DROPPED an axis, and an axonometric keeps all three, so a
       screen point is a ray. Rather than pick a plausible depth and move the
       fixture somewhere the operator did not ask for, refuse -- selection still
       works, and Top/Front/Side are one click away for the actual edit. */
    if (m_plane == Angled)
        return false;

    /* A saved lock -- its layer's, the whole layout's, a free light's own --
       has to win here and not just
       at the mouse handler, or any other caller (and any other test) gets to
       ignore it too. See fixtureMovementLocked(). */
    if (fixtureMovementLocked(fid))
        return false;

    MonitorProperties *props = m_doc->monitorProperties();
    FixtureRigProps rp = props->fixtureRigProps(fid);

    // On a pipe (stand boom/bar): slide along the pipe axis → pipeOffset.
    if (rp.pipeId != Pipe::invalidId())
    {
        Pipe *b = props->pipe(rp.pipeId);
        if (b == nullptr) return false;
        const QPointF A = w2s(b->positionAt(0.0f));
        const QPointF B = w2s(b->positionAt(b->length()));
        const QPointF d = B - A;
        const double l2 = d.x() * d.x() + d.y() * d.y();
        if (l2 < 1e-6) return false;
        double u = ((px.x() - A.x()) * d.x() + (px.y() - A.y()) * d.y()) / l2;
        u = qBound(0.0, u, 1.0);
        rp.pipeOffset = float(u * b->length());
        props->setFixtureRigProps(fid, rp);
        return true;
    }

    // On a tower: Top drags U/V across the footprint; elevations pick the nearest
    // shelf (by height) and the in-plane horizontal.
    if (rp.towerId != Tower::invalidId())
    {
        Tower *t = props->tower(rp.towerId);
        if (t == nullptr) return false;
        const QPointF ab = screenToPlane(px);
        if (m_plane == Top)
        {
            const QPointF loc = t->toLocal(ab);     // in the tower's own axes
            rp.towerU = qBound(0.0f, float(loc.x() - t->originX()), t->width());
            rp.towerV = qBound(0.0f, float(loc.y() - t->originY()), t->depth());
        }
        else
        {
            if (m_plane == Front)
                rp.towerU = qBound(0.0f, float(ab.x() - t->originX()), t->width());
            else
                rp.towerV = qBound(0.0f, float(ab.x() - t->originY()), t->depth());
            /* Snap to the nearest place on the tower by height (ab.y == Z): a
               shelf, the top cap or the base. Shelves only, it used to be, so
               on a tower whose shelves stop short of its top nothing could be
               dragged up onto the cap -- the one spot a followspot goes. A
               shelf at the very top still wins the tie, being considered
               first. */
            int best = rp.towerShelf;
            int side = rp.towerMountSide;
            double bestd = 1e9;
            auto consider = [&](double z, int s, int shelf) {
                const double dd = qAbs(z - ab.y());
                if (dd < bestd) { bestd = dd; side = s; best = shelf; }
            };
            for (int i = 0; i < t->shelfCount(); ++i)
                consider(double(t->shelfHeight(i)), FixtureRigProps::TowerShelf, i);
            consider(double(t->height()), FixtureRigProps::TowerTop, rp.towerShelf);
            consider(0.0, FixtureRigProps::TowerBottom, rp.towerShelf);
            // On the cap or the base it stands, as the plot's Mount on tower does.
            if (side != FixtureRigProps::TowerShelf && side != rp.towerMountSide)
                rp.mountingType = Truss::FloorMounted;
            rp.towerMountSide = side;
            rp.towerShelf = best;
        }
        props->setFixtureRigProps(fid, rp);
        return true;
    }

    // On a platform riser face: drag across the face (U) / up-or-into it (V).
    if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId())
    {
        StagePlatform *pl = props->platform(rp.riserPlatformId);
        if (pl == nullptr) return false;
        const QPointF ab = screenToPlane(px);
        if (rp.riserFace == FixtureRigProps::RiserTop)
        {
            // Top surface: U across width (X), V into depth (Y).
            if (m_plane == Top)
            {
                const QPointF loc = pl->toLocal(ab);    // in the platform's own axes
                rp.riserU = qBound(0.0f, float(loc.x() - pl->originX()), pl->width());
                rp.riserV = qBound(0.0f, float(loc.y() - pl->originY()), pl->depth());
            }
            else if (m_plane == Front)
                rp.riserU = qBound(0.0f, float(ab.x() - pl->originX()), pl->width());
            else
                rp.riserV = qBound(0.0f, float(ab.x() - pl->originY()), pl->depth());

            /* An INSIDE fixture also has a height within the box, and an
               elevation is where you would set it. Without this the fixture
               dropped to the floor of the step and stayed there: Inside gave it
               a mountZOffset but nothing could edit one, so the only vertical
               position available was zero. On the deck there is nothing to set
               -- its height IS the deck. */
            if (rp.placement == FixtureRigProps::Inside && m_plane != Top)
            {
                const float base = props->platformBaseZ(pl->id());
                rp.mountZOffset = qBound(0.0f, float(ab.y()) - base, pl->height());
            }
        }
        else
        {
            // Front face: U across width (X), V up the face height (Z).
            if (m_plane == Front)
            {
                rp.riserU = qBound(0.0f, float(ab.x() - pl->originX()), pl->width());
                rp.riserV = qBound(0.0f, float(ab.y()), pl->height());
            }
            else if (m_plane == Side)
                rp.riserV = qBound(0.0f, float(ab.y()), pl->height());
            else   // Top
                rp.riserU = qBound(0.0f, float(pl->toLocal(ab).x() - pl->originX()), pl->width());
        }
        props->setFixtureRigProps(fid, rp);
        return true;
    }

    /* Standing ON (or inside) a platform deck.
     *
     * There was no branch for this at all: a deck-mounted fixture fell through
     * to the free-placement fallback, which writes the stored X/Y -- while
     * fixtureRigPosition()'s deck branch DERIVES its Z from the platform. So the
     * horizontal worked and the vertical silently did nothing, which is what
     * "set it to inside and still can't move it around the inside" was. */
    if (rp.onDeck())
    {
        StagePlatform *pl = props->platform(rp.deckPlatformId);
        if (pl == nullptr) return false;
        const QPointF ab = screenToPlane(px);
        const QVector3D cur = fixtureCentre(fid);

        /* The drag places the CENTRE; the store keeps the plot's corner (see
           freeCornerOffset()). Writing the centre there put the light half a
           fixture off the pointer in Top, and in Front and Side the axis the
           view can't see was re-read as a centre and stored as a corner on
           every mouse move -- it crept by half its size each time. */
        const QPointF half = freeCornerOffset(fid);
        double xMm = double(cur.x()) * 1000.0;
        double yMm = double(cur.y()) * 1000.0;
        if (m_plane == Top)        { xMm = ab.x() * 1000.0; yMm = ab.y() * 1000.0; }
        else if (m_plane == Front) { xMm = ab.x() * 1000.0; }
        else if (m_plane == Side)  { yMm = ab.x() * 1000.0; }
        else                       { return false; }        // Angled: no inverse
        const float storedZ = props->fixturePosition(fid, 0, 0).z();
        props->setFixturePosition(fid, 0, 0,
                                  QVector3D(float(xMm - half.x() * 1000.0),
                                            float(yMm - half.y() * 1000.0), storedZ));

        /* Height. Inside a step it is measured up from the platform's floor and
           clamped to its thickness; standing on the deck it is a lift above the
           deck top, which is what deckHeightOffset has always meant. */
        if (m_plane != Top)
        {
            const float base = props->platformBaseZ(pl->id());
            // The tread it is over, on steps; the deck, on a platform.
            const QVector3D at = fixtureCentre(fid);
            const float top = pl->topAt(at.x(), at.y());
            if (rp.placement == FixtureRigProps::Inside)
                rp.deckHeightOffset = qBound(0.0f, float(ab.y()) - base, top);
            else
                rp.deckHeightOffset = qMax(0.0f, float(ab.y()) - (base + top));
        }
        props->setFixtureRigProps(fid, rp);
        return true;
    }

    // On a truss: move it in the plane, resolved onto the two freedoms a truss
    // mount actually has — ALONG the run (trussOffset) and ACROSS it
    // (trussCross, the sideways nudge that keeps a fixture bound while it hangs
    // off the chord).
    //
    // Worked as a DELTA from where the fixture is now, not from the truss
    // origin: fixtureRigPosition() adds the mount-side half-width and
    // mountZOffset on top of positionAt(), and those constants cancel in a
    // difference. The off-plane world component of the target equals the
    // fixture's current one, so it contributes nothing to either dot product —
    // dragging in an elevation cannot disturb a value only the top view can
    // see, and vice versa.
    //
    // This replaces a pure project-onto-the-axis version that (a) ignored
    // trussCross entirely, so a bound fixture could never be positioned just
    // off the bar as it is really mounted, and (b) bailed out whenever the run
    // projected to a point — which is EVERY top view of a vertical truss, where
    // the fixture then could not be moved at all.
    if (rp.trussId != Truss::invalidId())
    {
        Truss *t = props->truss(rp.trussId);
        if (t == nullptr) return false;

        const QVector3D cur = fixtureCentre(fid);
        const QPointF ab = screenToPlane(px);
        QVector3D w = cur;
        if (m_plane == Top)        { w.setX(float(ab.x())); w.setY(float(ab.y())); }
        else if (m_plane == Front) { w.setX(float(ab.x())); w.setZ(float(ab.y())); }
        else                       { w.setY(float(ab.x())); w.setZ(float(ab.y())); }
        const QVector3D dw = w - cur;

        /* An ORTHONORMAL basis for the mount's three freedoms, so a drag in any
           plane resolves onto whichever of them that plane can see. The third
           axis is stored differently per truss type, because that is what the
           geometry means:

             vertical run  -- the run IS Z, so BOTH horizontals are free around
                              the tower: trussCross (X) and trussCrossY (Y).
             horizontal run -- along the run, across it in the horizontal plane
                              (trussCross), and height, which is the drop
                              (mountZOffset).

           A vertical run used to offer only X across, so a lateral drag in the
           SIDE view (horizontal screen axis = Y) resolved to zero and the
           fixture would not move at all. */
        QVector3D axis, cross, cross2;
        const bool vertical = (t->type() == Truss::Vertical);
        if (vertical)
        {
            axis   = QVector3D(0.0f, 0.0f, t->isChildBar() ? -1.0f : 1.0f);
            cross  = QVector3D(1.0f, 0.0f, 0.0f);   // -> trussCross
            cross2 = QVector3D(0.0f, 1.0f, 0.0f);   // -> trussCrossY
        }
        else
        {
            const QPointF d = t->direction();
            const double dl = std::hypot(d.x(), d.y());
            if (dl < 1e-9) return false;
            axis   = QVector3D(float(d.x() / dl), float(d.y() / dl), 0.0f);
            cross  = QVector3D(float(-d.y() / dl), float(d.x() / dl), 0.0f);
            cross2 = QVector3D(0.0f, 0.0f, 1.0f);   // -> mountZOffset (the drop)
        }

        rp.trussOffset = qBound(0.0f, rp.trussOffset + QVector3D::dotProduct(dw, axis),
                                t->length());
        // Same two-widths zone the plot uses to decide a fixture is still "on"
        // this truss: past it, it is no longer a truss mount at all.
        const float limit = qMax(0.05f, t->width() * 2.0f);
        rp.trussCross = qBound(-limit, rp.trussCross + QVector3D::dotProduct(dw, cross),
                               limit);

        const float d2 = QVector3D::dotProduct(dw, cross2);
        if (vertical)
            rp.trussCrossY = qBound(-limit, rp.trussCrossY + d2, limit);
        else
            rp.mountZOffset += d2;   // the drop: how far it hangs below the bar
        props->setFixtureRigProps(fid, rp);
        return true;
    }

    // Studio FRAME group (the old studio layout model), only once none of the
    // structural mounts above claimed it: move it freely in the current plane.
    // Set the two in-plane WORLD components from the mouse, keep the third,
    // then store back as the group-local offset.
    const quint32 fg = hasStructuralMount(rp) ? 0 : props->fixtureFrameGroup(fid);
    if (fg != 0)
    {
        const QVector3D cur = fixtureCentre(fid);
        const QPointF ab = screenToPlane(px);
        QVector3D w = cur;
        if (m_plane == Top)        { w.setX(float(ab.x())); w.setY(float(ab.y())); }
        else if (m_plane == Front) { w.setX(float(ab.x())); w.setZ(float(ab.y())); }
        else                       { w.setY(float(ab.x())); w.setZ(float(ab.y())); }
        QVector3D lp = props->worldToGroupLocal(fg, w);

        /* Normally the out-of-plane component is re-pinned to the assigned
           face, which is what keeps a surface-mounted fixture ON its face while
           you slide it about.
         *
         * But an INSIDE fixture is meant to live in the volume, and pinning is
         * precisely what stopped it: with studioMount 0 the pin is Z = the deck
         * top, so every vertical drag was overwritten with the surface height
         * and the fixture could never be positioned within the step. Clamp it
         * to the structure instead of pinning it to the skin. */
        int pinComp; double pinVal; facePin(rp.studioMount, pinComp, pinVal, rp.studioFlip);
        StagePlatform *inPl = (m_kind == PlatformKind) ? props->platform(m_id) : nullptr;
        if (rp.placement == FixtureRigProps::Inside && inPl != nullptr)
        {
            if (pinComp == 0)      lp.setX(qBound(0.0f, lp.x(), inPl->width()));
            else if (pinComp == 1) lp.setY(qBound(0.0f, lp.y(), inPl->depth()));
            else                   lp.setZ(qBound(0.0f, lp.z(), inPl->height()));
        }
        else if (pinComp == 0) lp.setX(float(pinVal));
        else if (pinComp == 1) lp.setY(float(pinVal));
        else                   lp.setZ(float(pinVal));
        rp.groupLocal = lp;
        props->setFixtureRigProps(fid, rp);
        return true;
    }

    /* FREE-PLACED: no structural mount and no studio frame group.
     *
     * This used to `return false`, so a fixture that simply sits somewhere --
     * an LED bar laid on a step, say -- could not be moved in this editor at
     * all, even though the editor lists it and lets you select it. Move it the
     * way the 2D plot does: take the two in-plane components from the mouse and
     * keep the third.
     *
     * NOTE the mixed units. setFixturePosition() stores X and Y in MILLIMETRES
     * and Z in METRES (see the free-placed branch of fixtureRigPosition, which
     * divides x/y by 1000 and passes z straight through). Writing all three in
     * metres here would move a fixture a thousand times too little. */
    const QVector3D cur = fixtureCentre(fid);   // metres
    const QPointF ab = screenToPlane(px);
    QVector3D w = cur;
    if (m_plane == Top)        { w.setX(float(ab.x())); w.setY(float(ab.y())); }
    else if (m_plane == Front) { w.setX(float(ab.x())); w.setZ(float(ab.y())); }
    else if (m_plane == Side)  { w.setY(float(ab.x())); w.setZ(float(ab.y())); }
    else                       { return false; }            // Angled: no inverse

    // w is where the CENTRE goes; the store keeps the corner (freeCornerOffset()).
    const QPointF half = freeCornerOffset(fid);
    props->setFixturePosition(fid, 0, 0,
                              QVector3D(float((w.x() - half.x()) * 1000.0),
                                        float((w.y() - half.y()) * 1000.0), w.z()));
    return true;
}

QPointF StructureStudioView::freeCornerOffset(quint32 fid) const
{
    /* A free or deck fixture's stored X/Y is the CORNER the 2D plot pins its
       icon by; fixtureCentre() (RigHeads::fixtureCentre) adds half the width
       and height to it. Whatever it adds, a drag has to take off again, so
       measure it rather than repeat the rule. Metres. */
    MonitorProperties *props = m_doc->monitorProperties();
    const QVector3D stored = props->fixturePosition(fid, 0, 0);   // X/Y mm
    const QVector3D c = fixtureCentre(fid);                       // metres
    return QPointF(double(c.x()) - double(stored.x()) / 1000.0,
                   double(c.y()) - double(stored.y()) / 1000.0);
}

bool StructureStudioView::dragBarTo(quint32 barId, const QPointF &px)
{
    if (m_plane == Angled)
        return false;                    // same "no honest inverse" as fixtures

    MonitorProperties *props = m_doc->monitorProperties();
    Truss *bar = props->truss(barId);
    if (bar == nullptr || !bar->isChildBar())
        return false;
    Truss *parent = props->truss(bar->parentTrussId());
    if (parent == nullptr)
        return false;
    /* The bar's OWN lock only -- NOT its parent's. A bar is a structural
       object in its own right, not a simple attachment like a fixture: the
       main 2D plot already treats a bar's own TrussItem::locked() as the
       whole story for whether IT drags (monitorgraphicsview.cpp's
       refreshItemLayerState(), the Trusses block), never consulting its
       parent. Locking T-1 protects T-1's own geometry; it says nothing about
       whether a bar hung on it can still be repositioned, and inheriting the
       parent's lock here made every bar on this rig's four (deliberately
       locked) main trusses permanently unmovable regardless of the bar's
       own, unlocked state. */
    if (bar->locked())
        return false;

    const QVector3D cur = bar->origin();
    const QPointF ab = screenToPlane(px);
    QVector3D w = cur;
    if (m_plane == Top)        { w.setX(float(ab.x())); w.setY(float(ab.y())); }
    else if (m_plane == Front) { w.setX(float(ab.x())); w.setZ(float(ab.y())); }
    else                       { w.setY(float(ab.x())); w.setZ(float(ab.y())); }
    const QVector3D dw = w - cur;

    // Along the PARENT's own run -- same axis convention as a fixture's own
    // trussOffset drag (structurestudioview.cpp, dragFixtureTo()'s truss
    // branch): vertical run -> Z, horizontal run -> its own direction().
    QVector3D axis;
    if (parent->type() == Truss::Vertical)
    {
        axis = QVector3D(0.0f, 0.0f, 1.0f);
    }
    else
    {
        const QPointF d = parent->direction();
        const double dl = std::hypot(d.x(), d.y());
        if (dl < 1e-9)
            return false;
        axis = QVector3D(float(d.x() / dl), float(d.y() / dl), 0.0f);
    }
    bar->setParentOffset(qBound(0.0f, bar->parentOffset() + QVector3D::dotProduct(dw, axis),
                                parent->length()));

    /* Across the run -- "more on one side than the other" (barCrossShift,
       "shift along the run (0 = centred)", see
       MonitorProperties::recomputeChildTrusses(): newOrigin = base - runVec *
       (length/2 - barCrossShift), so +runVec is +barCrossShift). Only means
       anything for a bar that actually lies across a face (Along/Across);
       one that drops straight down a face (RunDrop) has no "side" to shift
       along -- recomputeChildTrusses() never reads barCrossShift for that
       case either, so applying it there would silently do nothing anyway.
       bar->direction() is already this bar's own current world run
       direction (recomputeChildTrusses() sets it), so there is no need to
       re-derive it from barFace/barRun by hand here. */
    if (bar->barRun() != Truss::RunDrop)
    {
        const QPointF d = bar->direction();
        const double dl = std::hypot(d.x(), d.y());
        if (dl > 1e-9)
        {
            const QVector3D cross(float(d.x() / dl), float(d.y() / dl), 0.0f);
            const float span = qMax(0.05f, bar->length());
            bar->setBarCrossShift(qBound(-span, bar->barCrossShift() + QVector3D::dotProduct(dw, cross),
                                         span));
        }
    }

    props->recomputeChildTrusses();
    return true;
}

bool StructureStudioView::dragPipeBarTo(quint32 barId, const QPointF &px)
{
    if (m_plane == Angled)
        return false;                    // same "no honest inverse" as fixtures/bars

    MonitorProperties *props = m_doc->monitorProperties();
    Pipe *bar = props->pipe(barId);
    if (bar == nullptr || !bar->isBarOnPipe())
        return false;
    Pipe *parent = props->pipe(bar->parentPipeId());
    if (parent == nullptr)
        return false;
    // The crossbar's OWN lock only, same reasoning as dragBarTo() for a
    // truss bar -- a crossbar is its own structural object, not simply
    // attached to its boom.
    if (bar->locked())
        return false;

    const QVector3D cur = bar->positionAt(0.0f);   // == its own origin
    const QPointF ab = screenToPlane(px);
    QVector3D w = cur;
    if (m_plane == Top)        { w.setX(float(ab.x())); w.setY(float(ab.y())); }
    else if (m_plane == Front) { w.setX(float(ab.x())); w.setZ(float(ab.y())); }
    else                       { w.setY(float(ab.x())); w.setZ(float(ab.y())); }
    const QVector3D dw = w - cur;

    // Along the PARENT boom's own run -- same axis convention as dragBarTo().
    // Unlike a truss bar, a pipe crossbar has no cross-shift: its origin is
    // derived from parentPipeOffset alone (recomputePipeAnchors()), so this
    // is the crossbar's only degree of freedom.
    QVector3D axis;
    if (parent->isVertical())
    {
        axis = QVector3D(0.0f, 0.0f, 1.0f);
    }
    else
    {
        const double a = qDegreesToRadians(double(parent->runAngle()));
        axis = QVector3D(float(qCos(a)), float(qSin(a)), 0.0f);
    }
    bar->setParentPipeOffset(qBound(0.0f, bar->parentPipeOffset() + QVector3D::dotProduct(dw, axis),
                                    parent->length()));

    props->recomputePipeAnchors();
    return true;
}

/*********************************************************************
 * Structure gathering
 *********************************************************************/


/* StageKind draws the WHOLE rig rather than one object.
 *
 * The per-object drawing, point-gathering and fixture-listing were already
 * written and tested for the single-structure editor; they just assumed the one
 * structure the dialog was opened on. Parameterising them on (kind, id) and
 * looping is all a whole-stage overview needs -- no second renderer to keep in
 * step with the first, which is the thing that would rot. */
/* The whole-rig view shows what the Lighting Studio shows: a layer hidden
   there ("follow the viewability of the studio") is hidden here too -- not
   drawn, not framed, and not in the way of a beam. An editor shows its own
   object whatever layer it is on. */
bool StructureStudioView::layerShown(quint32 layerId) const
{
    return m_kind != StageKind || m_doc->monitorProperties()->layer(layerId).visible;
}

/* A person on the stage is part of the scene, not a marker for what a cue
   aims at: the cue scope narrows the targets drawn, never the performers
   (they came and went with whatever cue was on show). */
bool StructureStudioView::targetInScope(quint32 targetId) const
{
    // Off stage in the blocking shown (BLOCKING.md): not drawn at all.
    if (const MonitorProperties *mp = m_doc->monitorProperties())
        if (const StageTarget *t = mp->stageTarget(targetId); t != nullptr && !mp->targetOnStage(t))
            return false;
    if (m_targetScopeAll || m_targetScope.contains(targetId))
        return true;
    const MonitorProperties *props = m_doc->monitorProperties();
    return PerformerFill::isPerformer(props, props->stageTarget(targetId));
}

void StructureStudioView::setTargetScope(bool all, const QSet<quint32> &ids)
{
    if (m_targetScopeAll == all && m_targetScope == ids)
        return;
    m_targetScopeAll = all;
    m_targetScope = ids;
    update();
}

bool StructureStudioView::fixtureShown(quint32 fid) const
{
    // A curtain is drawn as its drape, not as a fixture.
    if (Scenery::isCurtainFixture(m_doc->fixture(fid)))
        return false;
    if (!layerShown(m_doc->monitorProperties()->fixtureLayer(fid)))
        return false;
    if (m_ownerFilter == OwnerAll)
        return true;
    if (m_ownerKeptValid && (!m_ownerKeptAge.isValid() || m_ownerKeptAge.elapsed() > 1000))
        m_ownerKeptValid = false;
    if (!m_ownerKeptValid)
    {
        m_ownerKept.clear();
        const QHash<quint32, RigOwner::Owner> all = RigOwner::effectiveAll(m_doc);
        for (auto it = all.constBegin(); it != all.constEnd(); ++it)
            m_ownerKept.insert(it.key(), int(it.value()));
        m_ownerKeptValid = true;
        m_ownerKeptAge.start();
    }
    const bool house = m_ownerKept.value(fid, int(RigOwner::Tour)) == int(RigOwner::House);
    return (m_ownerFilter == OwnerHouse) == house;
}

void StructureStudioView::setOwnerFilter(OwnerFilter f)
{
    if (m_ownerFilter == f)
        return;
    m_ownerFilter = f;
    m_ownerKeptValid = false;
    rigMayHaveMoved();
    update();
}

QList<QPair<StructureStudioView::Kind, quint32> > StructureStudioView::everyStructure() const
{
    MonitorProperties *props = m_doc->monitorProperties();
    QList<QPair<Kind, quint32> > out;
    foreach (Truss *t, props->trusses())
        if (t != nullptr && layerShown(t->layerId())) out << qMakePair(TrussKind, t->id());
    foreach (StagePlatform *pl, props->platforms())
    {
        if (pl != nullptr && layerShown(pl->layerId()) && !props->isHiddenApronPlatform(pl->id()))
        {
            out << qMakePair(PlatformKind, pl->id());
        }
    }
    foreach (Tower *tw, props->towers())
        if (tw != nullptr && layerShown(tw->layerId())) out << qMakePair(TowerKind, tw->id());
    foreach (Stand *st, props->stands())
        if (st != nullptr && layerShown(st->layerId())) out << qMakePair(StandKind, st->id());
    foreach (Pipe *pp, props->pipes())
        if (pp != nullptr && !pp->isBarOnPipe() && layerShown(pp->layerId()))
            out << qMakePair(PipeKind, pp->id());
    foreach (Scenery *sc, props->sceneries())
        if (sc != nullptr && layerShown(sc->layerId())) out << qMakePair(SceneryKind, sc->id());
    return out;
}

void StructureStudioView::drawStructure(QPainter &p) const
{
    if (m_plane == Angled)
        return;                       // drawn depth-sorted with the fixtures
    if (m_kind != StageKind)
    {
        drawOneStructure(p, m_kind, m_id);
        return;
    }
    typedef QPair<Kind, quint32> KindId;
    foreach (const KindId &ki, everyStructure())
        drawOneStructure(p, ki.first, ki.second);
}

/* The whole rig, in one back-to-front pass.
 *
 * Each object already sorts its OWN faces, but the objects themselves used to
 * paint in list order -- every truss, then every platform, then every tower,
 * then all the fixtures. So a step drew over a tower that was nearer the eye,
 * and a fixture behind a tower drew over it, purely because of where they sat
 * in the list. Sorting everything by depth first is what makes the overview
 * read as a solid scene rather than a pile of stickers. */
void StructureStudioView::drawRigDepthSorted(QPainter &p) const
{
    struct Item { double depth; bool isFixture; Kind kind; quint32 id; };
    QVector<Item> items;

    /* The whole rig, or just the one thing an editor is editing. Without this
       scope, opening a truss editor drew the entire stage into it. */
    typedef QPair<Kind, quint32> KindId;
    QList<KindId> structures;
    if (m_kind == StageKind)
        structures = everyStructure();
    else
        structures << qMakePair(m_kind, m_id);

    foreach (const KindId &ki, structures)
    {
        // Depth of the object's own extent, not of some arbitrary corner.
        QList<QVector3D> pts;
        collectPointsFor(pts, ki.first, ki.second);
        if (pts.isEmpty())
            continue;
        double d = 0.0;
        foreach (const QVector3D &w, pts)
            d += viewDepth(w);
        items << Item{ d / pts.size(), false, ki.first, ki.second };
    }
    foreach (quint32 fid, mountedFixtures())
        items << Item{ viewDepth(fixtureCentre(fid)), true, StageKind, fid };

    /* Deliberately NOT sorted here: ordering happens per PRIMITIVE in
       flushOps(), so a long truss and a wide deck interleave face by face
       instead of one winning outright on where its centre sits. */

    const bool nameEveryone = namesEveryone();
    p.setFont(QFont("Arial", 8));

    m_ops.clear();
    m_frameBeams.clear();
    m_beamBounds.clear();
    m_collecting = true;
    /* Structures first, as they come (they paint some of themselves straight
       away), then the fixtures -- most of a lit frame -- across the cores. */
    QVector<quint32> fids;
    for (const Item &it : std::as_const(items))
    {
        if (it.isFixture)
            fids << it.id;
        else
            drawOneStructure(p, it.kind, it.id);
    }
    drawFixturesInParallel(p, fids, nameEveryone);
    collectInsideLight(p);
    drawSocks(p);
    drawTowerFaces(p);
    if (m_kind == StageKind)
    {
        drawStageFigures(p);
        drawNumberLines(p);         // on the floor: covered like anything else there
        if (stageLinesCovered())
            drawStageMarks(p, MarksInRig);
    }
    m_collecting = false;
    flushOps(p);
}

thread_local StructureStudioView::EmitContext *StructureStudioView::s_emit = nullptr;

bool StructureStudioView::operating() const
{
    return m_doc != nullptr && m_doc->mode() == Doc::Operate;
}

int StructureStudioView::frameThreads() const
{
    if (m_renderThreads > 0)
        return m_renderThreads;
    /* The performance cores, not every core: on Apple silicon the
       efficiency cores counted too, and a frame fanned out over them waits
       for the slowest. In Operate two are left for the DMX and whatever
       else the show runs (SystemProbe::performanceCores()). */
    const int cores = SystemProbe::performanceCores();
    return operating() ? qMax(1, cores - 2) : cores;
}

QThreadPool *StructureStudioView::renderPool(int threads) const
{
    if (m_renderPool == nullptr)
    {
        m_renderPool = new QThreadPool(const_cast<StructureStudioView *>(this));
        /* Below the GUI and far below the MasterTimer (a real-time thread):
           a busy picture never takes a core the DMX needs. */
        m_renderPool->setThreadPriority(QThread::LowPriority);
    }
    if (m_renderPool->maxThreadCount() < threads)
        m_renderPool->setMaxThreadCount(threads);
    return m_renderPool;
}

void StructureStudioView::drawFixturesInParallel(QPainter &p, const QVector<quint32> &fids,
                                                 bool nameEveryone) const
{
    int threads = frameThreads();
    threads = qMin(threads, int(fids.size() / 8));      // a few: not worth the hand-off
    if (threads <= 1)
    {
        for (quint32 fid : fids)
            drawOneFixture(p, fid, nameEveryone);
        return;
    }

    /* Runs of fixtures, each gathered into a context of its own, then put back
       together in this order. A lantern, an omni light or a prop on a pixel
       path is a run of one, drawn here on the GUI thread while the others are
       drawn on the pool: its LEDs come from LanternPixels, whose effect
       scripts run on the GUI thread only. */
    struct Run { int from, to; bool here; };
    QVector<Run> runs;
    const MonitorProperties *props = m_doc->monitorProperties();
    const int perRun = qMax(4, int(fids.size() / (threads * 4)));
    for (int i = 0; i < fids.size(); )
    {
        Fixture *fx = m_doc->fixture(fids.at(i));
        bool here = false;
        if (fx != nullptr)
        {
            const FixtureVisualTraits traits = classifyFixture(fx);
            here = (traits.kind == FixtureSilhouette::Lantern || traits.omni
                    || (fx->heads() <= 1 && props->fixtureRigProps(fx->id()).pixelPath != 0));
        }
        if (here)
        {
            runs << Run{ i, i + 1, true };
            ++i;
            continue;
        }
        if (runs.isEmpty() || runs.last().here || runs.last().to - runs.last().from >= perRun)
            runs << Run{ i, i + 1, false };
        else
            runs.last().to = i + 1;
        ++i;
    }

    opticsTime();                       // starts its clock: read-only from here
    QVector<EmitContext> ctx(runs.size());
    renderPool(threads);

    QSemaphore done;
    int started = 0;
    for (int r = 0; r < runs.size(); ++r)
    {
        if (runs.at(r).here)
            continue;
        ++started;
        m_renderPool->start([&, r]() {
            s_emit = &ctx[r];
            for (int i = runs.at(r).from; i < runs.at(r).to; ++i)
                drawOneFixture(p, fids.at(i), nameEveryone);
            s_emit = nullptr;
            done.release();
        });
    }
    for (int r = 0; r < runs.size(); ++r)
    {
        if (!runs.at(r).here)
            continue;
        s_emit = &ctx[r];
        drawOneFixture(p, fids.at(runs.at(r).from), nameEveryone);
        s_emit = nullptr;
    }
    done.acquire(started);

    /* Back together. What was used of the kept landings and meshes is marked
       before anything new goes in: an insert can move what the marks point
       at. */
    for (const EmitContext &c : std::as_const(ctx))
    {
        for (const Throw *t : c.throwHits)
            if (t->frame != m_throwFrame)
            {
                const_cast<Throw *>(t)->frame = m_throwFrame;
                ++m_throwsUsed;
            }
        for (const BeamMesh *m : c.meshHits)
            const_cast<BeamMesh *>(m)->frame = m_throwFrame;
    }
    for (EmitContext &c : ctx)
    {
        m_ops.append(std::move(c.ops));
        m_frameBeams.append(c.beams);
        if (c.opticsAnimating)
            m_opticsAnimating = true;
        for (const auto &t : std::as_const(c.newThrows))
        {
            m_throws.insert(t.first, t.second);
            ++m_throwsUsed;
        }
        for (const auto &m : std::as_const(c.newMeshes))
            m_beamMeshes.insert(m.first, m.second);
    }
}

StructureStudioView::FigureFaces &StructureStudioView::figureFaces(int index, const QVector3D &foot, float tall,
                                                                   int seg, bool coarse, const QVector2D &facing) const
{
    if (index >= m_figureFaces.size())
        m_figureFaces.resize(index + 1);
    FigureFaces &f = m_figureFaces[index];
    if (f.foot != foot || f.tall != tall || f.seg != seg || f.coarse != coarse || f.facing != facing)
    {
        f = FigureFaces();
        f.facing = facing;
        f.foot = foot;
        f.tall = tall;
        f.seg = seg;
        f.coarse = coarse;
    }
    return f;
}

void StructureStudioView::drawStageFigures(QPainter &p) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    const QVector3D eye = toViewer();
    /* The room lights the body from above and in front of the stage, which is
       what gives it form; the beams add their colour on top. */
    const QVector3D roomDir = QVector3D(0.25f, 0.55f, 0.80f).normalized();
    const double roomLevel = 0.18 + 0.82 * m_ambient;

    /* Focus mode on a fixed light (Q102): a person stands where it lands,
       its head in the light, to show what the light gives. Drawn as one,
       never added to the show. */
    QList<StageTarget *> targets = props->stageTargets();
    StageTarget focusFigure(0xFFFFFFFF);
    if (FocusSession *fs = (m_doc->programmer() != nullptr) ? m_doc->programmer()->focusSession() : nullptr)
    {
        QVector3D at;
        const quint32 cur = fs->isActive() ? fs->currentFixture() : 0xFFFFFFFF;
        if (cur != 0xFFFFFFFF && fs->isFixedLight(cur) && fs->referencePoint(cur, at))
        {
            focusFigure.setKind(StageTarget::Kind::Person);
            focusFigure.setX(at.x());
            focusFigure.setY(at.y());
            focusFigure.setAimHeightOverride(FocusSession::subjectHeight());
            focusFigure.setLayerId(MonitorProperties::defaultLayerId);
            targets << &focusFigure;
        }
    }

    /* Who is drawn: every Person, and everyone on a performer line. */
    struct FigJob { QVector3D foot; float tall; QColor costume; QColor mark; bool ring; QVector2D facing; };
    QList<FigJob> jobs;

    foreach (StageTarget *t, targets)
    {
        if (t == nullptr || (t != &focusFigure && (!layerShown(t->layerId()) || !targetInScope(t->id()))))
            continue;

        /* A staff or a candle: where its blocking puts it (BLOCKING.md). */
        if (StageTarget::isHandPropKind(t->kind()))
        {
            drawHandProp(t, p);
            continue;
        }

        /* A performer line: its people, each on the deck under them -- not
           the line, which runs through their chests. No mark each: the set
           is one thing. */
        if (t->isPerformerLine())
        {
            foreach (const PerformerFill::Performer &pf, PerformerFill::people(props, t))
                jobs << FigJob{ pf.feet, pf.height, t->costumeColor(), QColor(), false, pf.facing };
            continue;
        }

        /* A line: the curve at its real heights, with a small cross at each
           handle -- the beams aimed at it land along it. */
        if (t->isLine())
        {
            const QColor mark = roomInk(t->color().isValid() ? t->color() : QColor(255, 180, 0));
            const QVector<QVector3D> world = props->targetLinePoints(t);
            const LineCurve curve(world);
            const QVector<QVector3D> &sm = curve.samples();
            for (int k = 0; k + 1 < sm.size(); ++k)
                emitLine(w2s(sm.at(k)), w2s(sm.at(k + 1)), viewDepth(sm.at(k)), viewDepth(sm.at(k + 1)),
                         mark, 2.0, p);
            const float arm = 0.08f;
            foreach (const QVector3D &h, world)
            {
                const QVector3D ax[3] = { QVector3D(arm, 0, 0), QVector3D(0, arm, 0), QVector3D(0, 0, arm) };
                for (const QVector3D &a : ax)
                    emitLine(w2s(h - a), w2s(h + a), viewDepth(h - a), viewDepth(h + a), mark, 1.5, p);
            }
            continue;
        }

        /* An Area or a drum kit: its outline on the deck, in its colour, at
           its real size -- where a beam lands relative to it is the point. */
        if (StageTarget::hasFootprintKind(t->kind())
            && props->targetFootprint(t).isEmpty() == false)
        {
            const QVector3D at = props->targetAimPoint(t, true);
            const float ground = props->platformHeightAt(at.x(), at.y()) + 0.004f;
            const QSizeF fp = props->targetFootprint(t);     // in the blocking shown
            const float hw = float(fp.width()) * 0.5f;
            const float hd = float(fp.height()) * 0.5f;
            const QColor mark = roomInk(t->color().isValid() ? t->color() : QColor(255, 180, 0));
            /* Movable gear is turned on the deck (the ] and [ keys): the house
               side is +y until it is. */
            const double rad = double(t->rotation()) * M_PI / 180.0;
            const float rc = float(std::cos(rad)), rs = float(std::sin(rad));
            auto turned = [&](float fx, float fy, float z) {
                const float dx = fx * hw, dy = fy * hd;
                return QVector3D(at.x() + dx * rc - dy * rs, at.y() + dx * rs + dy * rc, z);
            };
            const QVector3D c[4] = { turned(-1, -1, ground), turned(1, -1, ground),
                                     turned(1, 1, ground), turned(-1, 1, ground) };
            for (int k = 0; k < 4; ++k)
                emitLine(w2s(c[k]), w2s(c[(k + 1) % 4]), viewDepth(c[k]), viewDepth(c[(k + 1) % 4]),
                         mark, 2.0, p);
            if (StageTarget::isBandKind(t->kind()))
            {
                /* The instrument itself, at real size, as wire: a keyboard on
                   its X-stand, a grand with the lid up, an upright, a rack. */
                auto seg = [&](const QVector3D &a, const QVector3D &b) {
                    emitLine(w2s(a), w2s(b), viewDepth(a), viewDepth(b), mark, 1.6, p);
                };
                auto P = [&](float fx, float fy, float z) {      // fx, fy in -1..1 of the footprint
                    return turned(fx, fy, ground + z);
                };
                auto ring = [&](const QVector<QPointF> &pl, float z0, float z1, bool verticals) {
                    for (int k = 0; k < pl.size(); ++k)
                    {
                        const QPointF a = pl.at(k), b = pl.at((k + 1) % pl.size());
                        seg(P(float(a.x()), float(a.y()), z0), P(float(b.x()), float(b.y()), z0));
                        if (z1 > z0)
                            seg(P(float(a.x()), float(a.y()), z1), P(float(b.x()), float(b.y()), z1));
                        if (verticals && z1 > z0)
                            seg(P(float(a.x()), float(a.y()), z0), P(float(a.x()), float(a.y()), z1));
                    }
                };
                const QVector<QPointF> box = { QPointF(-1, -1), QPointF(1, -1), QPointF(1, 1), QPointF(-1, 1) };
                const float H = StageTarget::bodyHeight(t->kind());
                switch (t->kind())
                {
                case StageTarget::Kind::Keyboard:
                {
                    const float top = H, bot = H - 0.07f;
                    ring(box, bot, top, true);
                    for (int i = 1; i < 12; ++i)                 // the keys, on the house edge
                    {
                        const float x = -1.0f + 2.0f * i / 12.0f;
                        seg(P(x, 0.2f, top), P(x, 1.0f, top));
                    }
                    for (float sx : { -0.72f, 0.72f })           // the X-stand
                    {
                        seg(P(sx, -0.2f, bot), P(sx + 0.16f, 0.2f, 0.0f));
                        seg(P(sx, 0.2f, bot), P(sx + 0.16f, -0.2f, 0.0f));
                    }
                    break;
                }
                case StageTarget::Kind::GrandPiano:
                {
                    QVector<QPointF> plan;                        // the case, as the plot draws it
                    plan << QPointF(-1, 1) << QPointF(-1, -0.6);
                    for (int i = 1; i <= 4; ++i)                  // the rounded tail
                    {
                        const double u = i / 4.0, v = 1.0 - u;
                        plan << QPointF(v * v * -1.0 + 2 * u * v * -1.0 + u * u * -0.4,
                                        v * v * -0.6 + 2 * u * v * -1.0 + u * u * -1.0);
                    }
                    for (int i = 1; i <= 8; ++i)                  // the bent side
                    {
                        const double u = i / 8.0, v = 1.0 - u;
                        plan << QPointF(v * v * v * -0.4 + 3 * v * v * u * 0.36 + 3 * v * u * u * 0.24 + u * u * u * 1.0,
                                        v * v * v * -1.0 + 3 * v * v * u * -1.0 + 3 * v * u * u * 0.0 + u * u * u * 0.0);
                    }
                    plan << QPointF(1, 1);
                    ring(plan, 0.72f, 0.88f, false);
                    seg(P(-0.96f, 0.95f, 0.88f), P(0.96f, 0.95f, 0.88f));
                    for (const QPointF &leg : { QPointF(-0.9, 0.85), QPointF(0.9, 0.85), QPointF(-0.9, -0.5) })
                        seg(P(float(leg.x()), float(leg.y()), 0.0f), P(float(leg.x()), float(leg.y()), 0.72f));
                    /* The lid, propped up over the bass side. */
                    seg(P(-1.0f, 0.9f, 0.88f), P(-0.45f, 0.8f, 1.45f));
                    seg(P(-1.0f, -0.6f, 0.88f), P(-0.45f, -0.5f, 1.45f));
                    seg(P(-0.45f, 0.8f, 1.45f), P(-0.45f, -0.5f, 1.45f));
                    break;
                }
                case StageTarget::Kind::UprightPiano:
                    ring(box, 0.0f, H, true);
                    seg(P(-1.0f, 1.0f, 0.75f), P(1.0f, 1.0f, 0.75f));
                    for (int i = 1; i < 12; ++i)
                    {
                        const float x = -0.9f + 1.8f * i / 12.0f;
                        seg(P(x, 1.0f, 0.75f), P(x, 1.0f, 0.65f));
                    }
                    break;
                case StageTarget::Kind::Speaker:
                {
                    const float foot = 0.1f;                     // the casters lift it
                    ring(box, foot, H, true);
                    const float cx = 0.0f, cz = foot + (H - foot) * 0.55f;
                    QVector<QPointF> grille;                     // the cone, on the house face
                    for (int i = 0; i < 12; ++i)
                        grille << QPointF(cx + 0.55 * std::cos(i * M_PI / 6.0), 0.0 + 0.55 * std::sin(i * M_PI / 6.0));
                    for (int i = 0; i < grille.size(); ++i)
                    {
                        const QPointF a = grille.at(i), b = grille.at((i + 1) % grille.size());
                        seg(P(float(a.x()), 1.0f, cz + float(a.y()) * (H - foot) * 0.5f * 0.9f),
                            P(float(b.x()), 1.0f, cz + float(b.y()) * (H - foot) * 0.5f * 0.9f));
                    }
                    for (float fx : { -0.8f, 0.8f })             // four little wheels
                        for (float fy : { -0.8f, 0.8f })
                            seg(P(fx, fy, 0.0f), P(fx, fy, foot));
                    break;
                }
                case StageTarget::Kind::Rack:
                    ring(box, 0.0f, H, true);
                    for (int i = 1; i < 8; ++i)                  // rack units on the house face
                        seg(P(-0.85f, 1.0f, H * i / 8.0f), P(0.85f, 1.0f, H * i / 8.0f));
                    break;
                default:
                    break;
                }
            }
            continue;
        }

        if (t->kind() != StageTarget::Kind::Person)
            continue;
        const float tall = props->targetFigureHeight(t);
        if (tall <= 0.0f)
            continue;

        /* Stood where the aim rule stands it, so the beams meet the chest: the
           aim point less the aim height is the deck under the person. */
        const QVector3D aim = props->targetAimPoint(t, true);
        const QVector3D foot(aim.x(), aim.y(), aim.z() - props->targetAimHeight(t, true));
        const QColor mark = roomInk(t->color().isValid() ? t->color() : QColor(255, 180, 0));
        /* One of the performers faces the front of the deck it stands on
           (turned with it); any other person faces the house. */
        const QVector2D facing = PerformerFill::isPerformer(props, t)
                                     ? PerformerFill::facingAt(props, foot.x(), foot.y())
                                     : QVector2D(0.0f, 1.0f);
        jobs << FigJob{ foot, tall, t->costumeColor(), mark, true, facing };
    }

    /* What the view is, to tell when the kept faces stand: where the axes
       and the origin land on screen and how deep, and the eye. */
    QVector<double> viewKey;
    {
        const QVector3D probe[4] = { QVector3D(0, 0, 0), QVector3D(1, 0, 0), QVector3D(0, 1, 0), QVector3D(0, 0, 1) };
        for (const QVector3D &q : probe)
            viewKey << w2s(q).x() << w2s(q).y() << viewDepth(q);
        viewKey << eye.x() << eye.y() << eye.z();
    }
    if (viewKey != m_figureViewKey)
    {
        m_figureFaces.clear();
        m_figureViewKey = viewKey;
    }
    /* The beams this frame, as one number (see the light kept per figure) */
    quint64 beamsKey = 0;
    for (const FrameBeam &fb : std::as_const(m_frameBeams))
        beamsKey = qHashMulti(beamsKey, fb.apex.x(), fb.apex.y(), fb.apex.z(), fb.dir.x(), fb.dir.y(),
                              fb.dir.z(), fb.halfAngle, fb.length, fb.colour.rgb(), fb.level,
                              fb.apertured, fb.omni, fb.ax0, fb.ay0, fb.ax1, fb.ay1, fb.az);
    int jobIndex = -1;
    for (const FigJob &job : jobs)
    {
        ++jobIndex;
        const QVector3D foot = job.foot;
        const float tall = job.tall;
        const QColor mark = job.mark;

        /* Facets round the body by how big it is on screen: a choir of
           seventy across the overview is under a hundred pixels each, where
           twelve facets and every section cost far more than they show
           (Performers_Test::manyPeopleRenderCost: 70 people added 190 ms of
           CPU a frame in a debug build, 77 ms with this). */
        const double tallPx = QLineF(w2s(foot), w2s(foot + QVector3D(0.0f, 0.0f, tall))).length();
        const int SEG = tallPx < 100.0 ? 5 : (tallPx < 180.0 ? 8 : 12);
        const bool coarse = tallPx < 120.0;

        /* The target's own mark on the deck, in the target's colour: which
           target this is. The body itself is neutral, so what colour it shows
           is the light on it. */
        if (job.ring)
        {
            const int MARK_SEG = coarse ? SEG : 2 * SEG;
            const double r = 0.34 * double(tall) / 1.75;
            QVector3D prev;
            for (int k = 0; k <= MARK_SEG; ++k)
            {
                const double a = 2.0 * M_PI * k / MARK_SEG;
                const QVector3D q = foot + QVector3D(float(r * qCos(a)), float(r * qSin(a)), 0.004f);
                if (k > 0)
                    emitLine(w2s(prev), w2s(q), viewDepth(prev), viewDepth(q), mark, 2.0, p);
                prev = q;
            }
        }

        /* Exposure, the way a camera exposes for the subject. Twelve white
           heads on one chest add up to twelve times the light of one, and
           added straight the body clipped to a flat white blob -- no form, and
           no colour once every channel was full.
         *
           Measured by how bright the arriving light LOOKS, not by how many
           beams there are: a crowd of deep blue beams is not bright and adds
           up to a vivid blue body, which is right and was never the problem.
           Past about a white beam and a third of brightness it scales back, so
           white stays bright but keeps its shading. */
        const QVector3D chest = foot + QVector3D(0.0f, 0.0f, 0.72f * tall);
        double exposure = 1.0;     // worked out only when the light is shaded again
        auto exposeFor = [&]() {
            double arrivingLuma = 0.0;
            for (const FrameBeam &fb : m_frameBeams)
            {
                const double luma = 0.30 * fb.colour.redF() + 0.59 * fb.colour.greenF()
                                  + 0.11 * fb.colour.blueF();
                arrivingLuma += fb.level * beamCoverage(fb, chest) * luma * lightFactor(fb);
            }
            exposure = 1.1 / qMax(1.1, arrivingLuma);
        };

        /* Past a knee, approach full brightness instead of hitting it: what
           is lit hard stays bright without flattening into one value. */
        auto knee = [](double v) {
            const double k = 180.0;
            return (v <= k) ? v : k + 75.0 * (1.0 - qExp(-(v - k) / 75.0));
        };

        /* A costume reflects the light in its own colour: a red robe under
           a blue wash goes dark, as on stage. No costume: the neutral body,
           which shows the light as it is. */
        const QColor costume = job.costume;
        const bool dressed = costume.isValid();
        const double cr = dressed ? costume.redF() : 1.0;
        const double cg = dressed ? costume.greenF() : 1.0;
        const double cb = dressed ? costume.blueF() : 1.0;
        auto shade = [&](const QVector3D &at, const QVector3D &n) {
            const double diffuse =
                roomLevel * (0.50 + 0.50 * double(qMax(0.0f, QVector3D::dotProduct(n, roomDir))));
            double r = dressed ? 190.0 * cr * diffuse : 150.0 * diffuse;
            double g = dressed ? 190.0 * cg * diffuse : 146.0 * diffuse;
            double b = dressed ? 190.0 * cb * diffuse : 140.0 * diffuse;
            /* Every beam that passes through this part of the body and falls
               on the side facing it, added: a red spot from the front and a
               blue one from the side leave a red front and a blue side, and a
               face both reach shows the mix. */
            const QVector3D lit = beamLightAt(at, n) * float(exposure);
            r += lit.x() * cr; g += lit.y() * cg; b += lit.z() * cb;
            return QColor(qBound(0, qRound(knee(r)), 255), qBound(0, qRound(knee(g)), 255),
                          qBound(0, qRound(knee(b)), 255));
        };

        /* The body's faces -- where they fall on screen and how deep -- only
           change when the person or the view does; the light on them changes
           with the show. So the faces are kept from frame to frame and only
           shaded and queued here (seventy people at 70 ms a frame, mostly
           rebuilding rings that had not moved). */
        FigureFaces &cached = figureFaces(jobIndex, foot, tall, SEG, coarse, job.facing);
        if (!cached.built)
        {
            auto face = [&](const QVector<QVector3D> &pts, const QVector3D &normal) {
                QVector3D n = normal;
                if (n.lengthSquared() < 1e-12f)
                    return;
                n.normalize();
                if (QVector3D::dotProduct(n, eye) <= 0.0f)
                    return;                          // facing away: hidden anyway
                FigureFace f;
                QVector3D centre;
                for (const QVector3D &q : pts)
                {
                    f.poly << w2s(q);
                    const double d = viewDepth(q);
                    f.vz << d;
                    f.depth += d;
                    centre += q;
                }
                f.depth /= pts.size();
                f.centre = centre / float(pts.size());
                f.normal = n;
                cached.faces << f;
            };

            foreach (const FigureLoft &loft, humanFigureLofts())
            {
                QVector<QVector<QVector3D> > rings;
                for (int ri = 0; ri < loft.size(); ++ri)
                {
                    /* Small on screen, every other section (the ends kept): the
                       outline reads the same at a few dozen pixels. */
                    if (coarse && ri + 1 < loft.size() && ri % (tallPx < 100.0 ? 3 : 2) != 0)
                        continue;
                    const FigureRing &fr = loft.at(ri);
                    QVector<QVector3D> ring;
                    for (int s = 0; s < SEG; ++s)
                    {
                        const double a = 2.0 * M_PI * s / SEG;
                        /* Across the body along the facing's right hand,
                           front along the facing: (0,1) is the house. */
                        const float lx = (fr.cx + fr.rx * float(qCos(a))) * tall;
                        const float ly = (fr.cy + fr.ry * float(qSin(a))) * tall;
                        ring << foot + QVector3D(lx * job.facing.y() + ly * job.facing.x(),
                                                 -lx * job.facing.x() + ly * job.facing.y(),
                                                 fr.z * tall);
                    }
                    rings << ring;
                }
                for (int i = 0; i + 1 < rings.size(); ++i)
                    for (int s = 0; s < SEG; ++s)
                    {
                        const QVector3D &a = rings[i][s];
                        const QVector3D &b = rings[i][(s + 1) % SEG];
                        const QVector3D &c2 = rings[i + 1][(s + 1) % SEG];
                        const QVector3D &d = rings[i + 1][s];
                        // Counter-clockwise from above, so this points outward.
                        QVector3D n = QVector3D::crossProduct(b - a, d - a)
                                    + QVector3D::crossProduct(c2 - d, c2 - b);
                        face({ a, b, c2, d }, n);
                    }
                // Close the ends.
                if (rings.isEmpty() == false)
                {
                    QVector<QVector3D> bottom = rings.first();
                    std::reverse(bottom.begin(), bottom.end());
                    face(bottom, QVector3D(0.0f, 0.0f, -1.0f));
                    face(rings.last(), QVector3D(0.0f, 0.0f, 1.0f));
                }
            }
            cached.built = true;
        }
        /* The light on them, kept while the beams, the room and the costume
           are as they were (a still look, an edit elsewhere, the view moved
           by a pixel). */
        const quint64 lightKey = qHashMulti(0, beamsKey, roomLevel, cr, cg, cb);
        if (cached.lightKey != lightKey || cached.colours.size() != cached.faces.size())
        {
            exposeFor();
            cached.colours.resize(cached.faces.size());
            for (int i = 0; i < cached.faces.size(); ++i)
                cached.colours[i] = shade(cached.faces.at(i).centre, cached.faces.at(i).normal);
            cached.lightKey = lightKey;
        }
        for (int i = 0; i < cached.faces.size(); ++i)
        {
            const FigureFace &f = cached.faces.at(i);
            emitPoly(f.poly, f.depth, cached.colours.at(i), QColor(), 0.0, p, f.vz);
        }
    }
}

void StructureStudioView::rigMayHaveMoved()
{
    if (m_lightMapOn)
        requestLightMap();
    m_ownerKeptValid = false;
    m_floorPointsAge.invalidate();
    m_overlapAge.invalidate();
}

const QList<QVector3D> &StructureStudioView::floorPoints() const
{
    if (!m_floorPointsAge.isValid() || m_floorPointsAge.elapsed() > 500)
    {
        m_floorPoints.clear();
        collectPoints(m_floorPoints);
        m_floorPointsAge.start();
    }
    return m_floorPoints;
}

void StructureStudioView::collectPoints(QList<QVector3D> &pts) const
{
    if (m_kind != StageKind)
    {
        collectPointsFor(pts, m_kind, m_id);
        foreach (quint32 fid, mountedFixtures())
            pts << fixtureCentre(fid);
        return;
    }
    typedef QPair<Kind, quint32> KindId;
    foreach (const KindId &ki, everyStructure())
        collectPointsFor(pts, ki.first, ki.second);
    // Free-standing fixtures are part of the rig too, so the fit must frame them.
    MonitorProperties *props = m_doc->monitorProperties();
    foreach (quint32 fid, mountedFixtures())
        pts << fixtureCentre(fid);
    // The follow-spot operator, where they are drawn (setOperatorMark()).
    if (m_operatorMark.on)
        pts << QVector3D(float(m_operatorMark.floor.x()), float(m_operatorMark.floor.y()), 0.0f);
    /* And the people standing on it, feet to crown: a figure is drawn, so a
       fit that ignores it cuts off the head of anyone on a deck. */
    foreach (StageTarget *t, props->stageTargets())
    {
        if (t == nullptr || !layerShown(t->layerId()) || !targetInScope(t->id()))
            continue;
        foreach (const PerformerFill::Performer &pf, PerformerFill::people(props, t))
            pts << pf.feet << pf.feet + QVector3D(0.0f, 0.0f, pf.height);
        const float tall = props->targetFigureHeight(t);
        if (tall <= 0.0f)
            continue;
        const QVector3D aim = props->targetAimPoint(t, true);
        const float foot = aim.z() - props->targetAimHeight(t, true);
        pts << QVector3D(aim.x(), aim.y(), foot)
            << QVector3D(aim.x(), aim.y(), foot + tall);
    }
}

QList<quint32> StructureStudioView::mountedFixtures() const
{
    if (m_kind != StageKind)
        return mountedFixtures(m_kind, m_id);
    // The whole rig: everything that has a place on the plot, and is shown.
    QList<quint32> out;
    foreach (quint32 fid, m_doc->monitorProperties()->fixtureItemsID())
        if (fixtureShown(fid))
            out << fid;
    return out;
}

QList<const Pipe *> StructureStudioView::standPipes(quint32 id) const
{
    // No kind guard: the callers ask for a specific stand's pipes, and the
    // whole-rig overview needs them for stands other than the one being edited.
    QList<const Pipe *> out;
    MonitorProperties *props = m_doc->monitorProperties();
    QList<quint32> booms;
    foreach (Pipe *p, props->pipes())
        if (p->standId() == id)
        {
            out << p;
            booms << p->id();
        }
    // Crossbars hung on any of those booms.
    foreach (Pipe *p, props->pipes())
        if (p->isBarOnPipe() && booms.contains(p->parentPipeId()) && !out.contains(p))
            out << p;
    return out;
}

QList<quint32> StructureStudioView::mountedFixtures(Kind kind, quint32 id) const
{
    QList<quint32> out;
    MonitorProperties *props = m_doc->monitorProperties();

    QList<quint32> pipeIds;
    if (kind == StandKind)
    {
        foreach (const Pipe *p, standPipes(id))
            pipeIds << p->id();
    }
    else if (kind == PipeKind)
    {
        pipeIds << id;   // this pipe + any crossbars hung on it
        foreach (Pipe *p, props->pipes())
            if (p->isBarOnPipe() && p->parentPipeId() == id)
                pipeIds << p->id();
    }

    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr)
            continue;
        const FixtureRigProps &rp = props->fixtureRigProps(fx->id());
        bool on = false;
        if (kind == StandKind || kind == PipeKind)
            on = (rp.pipeId != Pipe::invalidId() && pipeIds.contains(rp.pipeId));
        else if (kind == TowerKind || kind == TrussKind)
        {
            on = (kind == TowerKind) ? (rp.towerId == id) : (rp.trussId == id);
            // ...or hung on one of its hangers.
            if (!on && rp.onHanger())
                if (const Hanger *hg = props->hanger(rp.hangerId))
                    on = hg->parentId() == id
                         && hg->parentKind() == (kind == TowerKind ? Hanger::OnTower : Hanger::OnTruss);
        }
        else if (kind == GroupKind)
            on = (props->fixtureFrameGroup(fx->id()) == id);
        else if (kind == PlatformKind)
        {
            on = (rp.riserPlatformId == id || rp.deckPlatformId == id);
            if (!on)
            {
                // Also include fixtures laid out via a studio FRAME group that is
                // anchored to this platform (the old "Studio Group" window's set),
                // so both views show the same fixtures.
                const quint32 fg = props->fixtureFrameGroup(fx->id());
                if (fg != 0)
                {
                    const MonitorProperties::MonitorGroup g = props->group(fg);
                    if (g.anchorKind == QStringLiteral("platform") && g.anchorId == id)
                        on = true;
                }
            }
        }
        if (on)
            out << fx->id();
    }
    return out;
}

void StructureStudioView::collectPointsFor(QList<QVector3D> &pts, Kind kind, quint32 id) const
{
    MonitorProperties *props = m_doc->monitorProperties();

    if (kind == StandKind)
    {
        if (Stand *s = props->stand(id))
        {
            pts << QVector3D(s->originX(), s->originY(), 0.0f);
            pts << s->topPos();
            const float br = s->baseRadius();
            pts << QVector3D(s->originX() - br, s->originY() - br, 0.0f);
            pts << QVector3D(s->originX() + br, s->originY() + br, 0.0f);
        }
        foreach (const Pipe *p, standPipes(id))
        {
            pts << p->positionAt(0.0f);
            pts << p->positionAt(p->length());
        }
    }
    else if (kind == TowerKind)
    {
        if (Tower *t = props->tower(id))
        {
            foreach (const QPointF &q, t->corners())
                pts << QVector3D(float(q.x()), float(q.y()), 0.0f)
                    << QVector3D(float(q.x()), float(q.y()), t->height());
        }
    }
    else if (kind == TrussKind)
    {
        if (Truss *t = props->truss(id))
        {
            pts << t->origin();
            pts << t->positionAt(t->length());
        }
    }
    else if (kind == PlatformKind)
    {
        if (StagePlatform *pl = props->platform(id))
        {
            foreach (const QPointF &q, pl->footprint(8))
                pts << QVector3D(float(q.x()), float(q.y()), 0.0f)
                    << QVector3D(float(q.x()), float(q.y()), pl->height());
        }
    }
    else if (kind == PipeKind)
    {
        if (Pipe *p = props->pipe(id))
        {
            pts << p->positionAt(0.0f) << p->positionAt(p->length());
            foreach (Pipe *cb, props->pipes())
                if (cb->isBarOnPipe() && cb->parentPipeId() == id)
                    pts << cb->positionAt(0.0f) << cb->positionAt(cb->length());
        }
    }
    else if (kind == GroupKind)
    {
        pts << props->group(id).origin;   // members added below
    }
    else if (kind == SceneryKind)
    {
        if (Scenery *sc = props->scenery(id))
        {
            const float lo = sc->bottom(), hi = sc->bottom() + sc->height();
            for (int i = 0; i <= 8; ++i)
                pts << sc->pointAt(-1.0 + i / 4.0, lo) << sc->pointAt(-1.0 + i / 4.0, hi);
        }
    }
    /* Only the structure's own points. Every fixture's centre was added here
       too, once for each structure the whole-rig view asked about: every
       fixture placed once a structure, every frame -- most of what drawing
       a big show cost. collectPoints() adds the fixtures, once. */
}

/* Where centre stage stands in the angled view: this far down the window. */
static const double kStageCentreDown = 0.6;

void StructureStudioView::setFocus(const QVector3D &worldCentre, double halfWidthM)
{
    m_focusOn = true;
    m_focusCentre = worldCentre;
    m_focusHalfM = qMax(0.05, halfWidthM);
    m_zoomed = false;
    refit();
    update();
}

void StructureStudioView::refit()
{
    const auto fitted = qScopeGuard([this]() { m_fitScale = m_scale; });
    if (m_focusOn)
    {
        const double half = (m_rotation & 1) ? height() / 2.0 : width() / 2.0;
        m_scale = qBound(4.0, qMax(1.0, half - 6.0) / m_focusHalfM, 4000.0);
        m_originPx = QPointF(0, 0);
        m_originPx = QPointF(width() / 2.0, height() / 2.0)
                     - planeToScreenVec(project(m_focusCentre));
        return;
    }
    QList<QVector3D> pts;
    collectPoints(pts);

    double minA = 0, maxA = 0, minB = 0, maxB = 0;
    bool first = true;
    foreach (const QVector3D &w, pts)
    {
        const QPointF ab = project(w);
        if (first) { minA = maxA = ab.x(); minB = maxB = ab.y(); first = false; }
        minA = qMin(minA, ab.x()); maxA = qMax(maxA, ab.x());
        minB = qMin(minB, ab.y()); maxB = qMax(maxB, ab.y());
    }
    if (first) { minA = maxA = minB = maxB = 0; }

    double spanA = qMax(maxA - minA, 0.6);
    double spanB = qMax(maxB - minB, 0.6);
    // An odd quarter turn puts the 'a' extent on the screen's VERTICAL axis, so
    // the fit has to compare the spans the way they will actually be laid out.
    if (m_rotation & 1)
        qSwap(spanA, spanB);
    const double margin = 42.0;
    const double availW = qMax(1.0, width()  - 2 * margin);
    const double availH = qMax(1.0, height() - 2 * margin);
    m_scale = qBound(10.0, qMin(availW / spanA, availH / spanB), 320.0);

    const double cA = (minA + maxA) / 2.0;
    const double cB = (minB + maxB) / 2.0;
    // Centre the structure by placing its middle at the widget centre: the
    // rotation is baked into planeToScreenVec(), so ask it where the centre
    // lands and subtract.
    m_originPx = QPointF(0, 0);
    m_originPx = QPointF(width() / 2.0, height() / 2.0)
                 - planeToScreenVec(QPointF(cA, cB));

    /* The angled (3D) view stands on the floor at CENTRE STAGE ("we should
       always start with centering on the floor and center stage"): that
       point sits across the middle and a little below half way down -- a rig
       stands on the floor, so the room above it is where the rig is -- and
       stays there as the view turns, so the view swings about centre stage.
       It used to centre the rig's bounding box, which floated the floor half
       a truss-height below the middle and moved it with every turn. */
    if (m_standOnCentreStage && m_plane == Angled && !first && m_doc != nullptr
        && m_doc->monitorProperties() != nullptr && (m_rotation & 1) == 0)
    {
        const QPointF anchor = project(m_doc->monitorProperties()->stageCentre());
        const QPointF at(width() / 2.0, height() * kStageCentreDown);
        // Room on each side of the anchor, and how far the rig reaches into it.
        const double left = qMax(1e-6, anchor.x() - minA), right = qMax(1e-6, maxA - anchor.x());
        const double up = qMax(1e-6, maxB - anchor.y()), down = qMax(1e-6, anchor.y() - minB);
        const double roomX = qMax(1.0, width() / 2.0 - margin);
        const double roomUp = qMax(1.0, at.y() - margin);
        const double roomDown = qMax(1.0, height() - margin - at.y());
        m_scale = qBound(10.0, qMin(qMin(roomX / left, roomX / right),
                                    qMin(roomUp / up, roomDown / down)), 320.0);
        m_originPx = QPointF(0, 0);
        m_originPx = at - planeToScreenVec(anchor);
    }
}

/*********************************************************************
 * Paint
 *********************************************************************/

void StructureStudioView::drawGrid(QPainter &p) const
{
    p.fillRect(rect(), QColor(24, 26, 32));

    // Floor line at Z=0 in the elevations; a faint origin cross in Top.
    p.setPen(QPen(QColor(70, 74, 84), 1.0));
    if (m_plane == Top)
    {
        const QPointF o = m_originPx;
        p.drawLine(QPointF(0, o.y()), QPointF(width(), o.y()));
        p.drawLine(QPointF(o.x(), 0), QPointF(o.x(), height()));
    }
    else if (m_plane == Angled)
    {
        /* At an angle the floor is a receding PLANE, not a line across the
           canvas -- a flat horizontal rule cut straight through the rig and
           read as a wall behind it. Draw a ground grid over the rig's own
           footprint so the structures have something to stand on. */
        /* The SAME grid the studio draws, not one invented from the rig's
           bounding box.
         *
           This used to size its cells as a twelfth of however wide the rig
           happened to be, so the floor was ruled in some arbitrary fraction of
           a stage and the two windows disagreed about how big a metre is. The
           studio's grid is the stage: same cell size, same extent, so a
           distance you learn to read in one window means the same in the
           other.
         *
           The spacing is uniform front to back -- this is an ORTHOGRAPHIC
           projection, measured at 51.5 px per cell at every depth. Cells look
           bigger toward the back because they are parallelograms, not because
           they are. */
        MonitorProperties *gprops = m_doc->monitorProperties();
        const double cell = (gprops->gridUnits() == MonitorProperties::Feet)
                            ? 0.3048 : 1.0;
        const QVector3D cells = gprops->gridSize();
        double x0 = 0.0, y0 = 0.0;
        double x1 = qMax(1.0, double(cells.x())) * cell;
        double y1 = qMax(1.0, double(cells.z())) * cell;

        /* ...but never smaller than what is actually rigged. A structure
           standing off the end of the declared stage still needs a floor. */
        foreach (const QVector3D &w, floorPoints())
        {
            x0 = qMin(x0, double(w.x())); x1 = qMax(x1, double(w.x()));
            y0 = qMin(y0, double(w.y())); y1 = qMax(y1, double(w.y()));
        }
        // A damaged show's piece can stand further off than there are numbers for.
        for (double *edgeAt : { &x0, &y0, &x1, &y1 })
            *edgeAt = qBound(-1.0e6, *edgeAt, 1.0e6);
        x0 = qFloor(x0 / cell) * cell;  y0 = qFloor(y0 / cell) * cell;
        x1 = qCeil(x1 / cell) * cell;   y1 = qCeil(y1 / cell) * cell;

        /* One line per cell, until that is more ink than floor -- past a few
           hundred lines the grid stops being a ruler and becomes a texture. */
        double step = cell;
        while ((x1 - x0) / step > 80.0 || (y1 - y0) / step > 80.0)
            step *= 2.0;
        QPolygonF edge;
        edge << w2s(QVector3D(float(x0), float(y0), 0)) << w2s(QVector3D(float(x1), float(y0), 0))
             << w2s(QVector3D(float(x1), float(y1), 0)) << w2s(QVector3D(float(x0), float(y1), 0));

        /* Drawn once and kept: the same floor every frame until the view or
           the rig's extent changes -- which its corners on screen say -- and
           anti-aliased lines across the whole canvas were a third of what a
           frame of a big show cost. */
        const qreal dpr = devicePixelRatioF();
        QString key = QString("%1x%2@%3/%4/").arg(width()).arg(height()).arg(dpr).arg(step);
        foreach (const QPointF &c, edge)
            key += QString("%1,%2;").arg(c.x(), 0, 'f', 2).arg(c.y(), 0, 'f', 2);
        if (key != m_floorKey || m_floorImage.isNull())
        {
            m_floorKey = key;
            m_floorImage = QImage(size() * dpr, QImage::Format_ARGB32_Premultiplied);
            m_floorImage.setDevicePixelRatio(dpr);
            m_floorImage.fill(Qt::transparent);
            QPainter fp(&m_floorImage);
            fp.setRenderHints(p.renderHints());
            fp.setPen(QPen(QColor(58, 62, 72), 1.0));
            for (double x = x0; x <= x1 + 1e-6; x += step)
                fp.drawLine(w2s(QVector3D(float(x), float(y0), 0)),
                            w2s(QVector3D(float(x), float(y1), 0)));
            for (double y = y0; y <= y1 + 1e-6; y += step)
                fp.drawLine(w2s(QVector3D(float(x0), float(y), 0)),
                            w2s(QVector3D(float(x1), float(y), 0)));
            fp.setPen(QPen(QColor(92, 96, 108), 1.4));
            fp.setBrush(Qt::NoBrush);
            fp.drawPolygon(edge);
        }
        p.drawImage(QPointF(0, 0), m_floorImage);
    }
    else
    {
        const double y0 = w2s(QVector3D(0, 0, 0)).y();
        p.setPen(QPen(QColor(90, 94, 104), 1.5));
        p.drawLine(QPointF(0, y0), QPointF(width(), y0));
        p.setPen(QColor(150, 154, 165));
        if (m_decorations)
            p.drawText(QPointF(40, y0 - 4), tr("stage deck (0)"));   // clear of the ruler
    }
}

void StructureStudioView::drawHouseAreas(QPainter &p) const
{
    if (m_doc == nullptr || m_kind != StageKind)
        return;
    const QList<HouseArea> &areas = m_doc->monitorProperties()->houseAreas();
    if (areas.isEmpty())
        return;
    p.save();
    const QColor edge(70, 120, 190);
    const QColor floorFill(52, 64, 84, 200);
    const QColor wallFill(36, 42, 54, 220);
    for (const HouseArea &a : areas)
    {
        const float x0 = a.x, x1 = a.x + a.width, y0 = a.y, y1 = a.y + a.depth;
        const float h0 = a.surfaceAt(x0, y0), h1 = a.surfaceAt(x0, y1);
        /* The walls: each edge from its floor to the ground just outside it
           (the deck, 0, or the area next door) -- the face of the stage seen
           from a lower house, a pit's sides. Asked at the edge's middle. */
        static const float eps = 0.01f;
        struct Edge { QVector3D a, b; QVector2D out; };
        const Edge edges[4] = {
            { QVector3D(x0, y0, h0), QVector3D(x1, y0, h0), QVector2D(0, -1) },
            { QVector3D(x1, y0, h0), QVector3D(x1, y1, h1), QVector2D(1, 0) },
            { QVector3D(x1, y1, h1), QVector3D(x0, y1, h1), QVector2D(0, 1) },
            { QVector3D(x0, y1, h1), QVector3D(x0, y0, h0), QVector2D(-1, 0) } };
        p.setPen(QPen(edge, 1.0));
        p.setBrush(wallFill);
        for (const Edge &e : edges)
        {
            const QVector3D mid = (e.a + e.b) / 2.0f;
            const float out = HouseGround::heightAt(areas, mid.x() + e.out.x() * eps, mid.y() + e.out.y() * eps);
            if (qAbs(out - e.a.z()) < 1e-3f && qAbs(out - e.b.z()) < 1e-3f)
                continue;               // level with the ground beside it: no wall
            QPolygonF wall;
            wall << w2s(e.a) << w2s(e.b) << w2s(QVector3D(e.b.x(), e.b.y(), out))
                 << w2s(QVector3D(e.a.x(), e.a.y(), out));
            p.drawPolygon(wall);
        }
        QPolygonF fl;
        fl << w2s(QVector3D(x0, y0, h0)) << w2s(QVector3D(x1, y0, h0))
           << w2s(QVector3D(x1, y1, h1)) << w2s(QVector3D(x0, y1, h1));
        p.setPen(QPen(edge, 1.4, Qt::DashLine));
        p.setBrush(floorFill);
        p.drawPolygon(fl);
        if (m_decorations)
        {
            p.setPen(QColor(150, 175, 215));
            const QPointF c = w2s(QVector3D((x0 + x1) / 2.0f, (y0 + y1) / 2.0f, (h0 + h1) / 2.0f));
            QString heights = MeasurementUnits::formatLength(std::round(double(h0) * 1000.0));
            if (a.kind == HouseArea::Rake)
                heights += QStringLiteral(" … ") + MeasurementUnits::formatLength(std::round(double(h1) * 1000.0));
            const QString text = QStringLiteral("%1 (%2)").arg(a.name, heights);
            const QFontMetricsF fm(p.font());
            p.drawText(c - QPointF(fm.horizontalAdvance(text) / 2.0, 0), text);
        }
    }
    p.restore();
}

void StructureStudioView::setOperatorMark(const OperatorMark &mark)
{
    const bool moved = mark.on != m_operatorMark.on || mark.floor != m_operatorMark.floor;
    m_operatorMark = mark;
    if (moved && !m_zoomed)
        refit();            // framed with the rest
    update();
}

void StructureStudioView::drawOperatorMark(QPainter &p) const
{
    if (!m_operatorMark.on)
        return;
    p.save();
    const QColor colour = roomInk(QColor(255, 196, 0));
    if (m_plane == Top || m_plane == Angled)
    {
        /* A chevron on the floor pointing the way they face, as the Lighting
           Studio plot draws it; worked out through w2s() so the plan's turn
           and the angled view's swing both carry it. */
        const QVector3D at(float(m_operatorMark.floor.x()), float(m_operatorMark.floor.y()), 0.0f);
        const double r = qDegreesToRadians(double(m_operatorMark.facing));
        const QVector3D ahead = at + QVector3D(float(std::sin(r)), float(-std::cos(r)), 0.0f);
        const QPointF px = w2s(at);
        QPointF fwd = w2s(ahead) - px;
        const double len = std::hypot(fwd.x(), fwd.y());
        fwd = len > 1e-6 ? fwd / len : QPointF(0.0, -1.0);
        const QPointF side(-fwd.y(), fwd.x());
        const double s = 16.0;
        QPolygonF chevron;
        chevron << px + fwd * s << px - fwd * (s * 0.6) + side * (s * 0.8)
                << px - fwd * (s * 0.2) << px - fwd * (s * 0.6) - side * (s * 0.8);
        p.setPen(QPen(colour, 2.0));
        p.setBrush(QColor(colour.red(), colour.green(), colour.blue(), 90));
        p.drawPolygon(chevron);
        if (!m_operatorMark.label.isEmpty())
        {
            p.setPen(colour);
            const QRectF box(px.x() - 120.0, px.y() + s + 2.0, 240.0, 18.0);
            p.drawText(box, Qt::AlignHCenter | Qt::AlignTop, m_operatorMark.label);
        }
    }
    if (!m_operatorMark.caption.isEmpty())
    {
        p.setPen(colour);
        // Clear of the plane badge on the right.
        p.drawText(rect().adjusted(10, 6, -190, 0), Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap,
                   m_operatorMark.caption);
    }
    p.restore();
}

bool StructureStudioView::stageLinesCovered() const
{
    // In plan they lie over everything, as on the plot; over a light map too.
    return m_plane == Angled && m_kind == StageKind && !s_stageLinesThrough && !m_lightMapOn;
}

void StructureStudioView::drawStageMarks(QPainter &p, MarkPass pass) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (pass != MarksInRig)
    {
        m_stageMarkLabels.clear();
        m_stageMarkRects.clear();
    }
    if (m_kind != StageKind || (m_plane != Top && m_plane != Angled) || props == nullptr
        || props->stageMarks() == MonitorProperties::NoStageMarks)
        return;

    /* Lines on the stage floor: at the height of the deck at the front of
       the stage (just upstage of the edge, so on it), all of them -- a
       reference plane, not a line that drops off a rounded apron's corners. */
    const float deckZ = props->stageFloorZ() + 0.005f;
    auto floorAt = [deckZ](double x, double y) {
        return QVector3D(float(x), float(y), deckZ);
    };
    /* Lines in the rig are lifted this far toward the eye: clear of the deck
       they lie on, and of a curtain hung on its own line. */
    const double clear = 0.03;
    double lift = clear;
    auto floorLine = [&](double ax, double ay, double bx, double by) {
        const QPointF a = w2s(floorAt(ax, ay)), b = w2s(floorAt(bx, by));
        if (pass == MarksOver)
        {
            p.drawLine(a, b);
            return;
        }
        /* The same dashes in both passes, so the faint line lies exactly
           under the one the rig covers. */
        const QPen pen = p.pen();
        QColor faint = pen.color();
        faint.setAlphaF(0.3f);
        const double len = QLineF(a, b).length();
        const double za = viewDepth(floorAt(ax, ay)) + lift, zb = viewDepth(floorAt(bx, by)) + lift;
        auto piece = [&](double from, double to) {
            const QPointF s = a + (b - a) * from, e = a + (b - a) * to;
            if (!QRectF(rect()).intersects(QRectF(s, e).normalized().adjusted(-2, -2, 2, 2)))
                return;
            if (pass == MarksInRig)
            {
                emitLine(s, e, za + (zb - za) * from, za + (zb - za) * to, pen.color(), pen.widthF(), p);
                return;
            }
            p.setPen(QPen(faint, pen.widthF(), Qt::SolidLine, Qt::FlatCap));
            p.drawLine(s, e);
        };
        const QList<qreal> dashes = pen.dashPattern();
        if (pen.style() == Qt::SolidLine || dashes.isEmpty() || len < 1.0)
            piece(0.0, 1.0);
        else
        {
            double at = 0.0;
            for (int i = 0; at < len; ++i)
            {
                const double step = qMax(1.0, double(dashes.at(i % dashes.size())) * pen.widthF());
                if (i % 2 == 0)
                    piece(at / len, qMin(1.0, (at + step) / len));
                at += step;
            }
        }
        p.setPen(pen);
    };
    QFont f = p.font();
    f.setPointSizeF(9.0);
    auto labelRect = [&](const QString &text, const QPointF &at) {
        const QFontMetricsF fm(f);
        QRectF r(0, 0, fm.horizontalAdvance(text) + 6.0, fm.height() + 2.0);
        r.moveCenter(at);
        return r;
    };
    auto label = [&](const QString &text, const QPointF &at, const QColor &c) {
        if (pass == MarksInRig)
            return;
        const QRectF r = labelRect(text, at);
        m_stageMarkLabels << text;
        m_stageMarkRects << r;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRoundedRect(r, 3.0, 3.0);
        p.setFont(f);
        p.setPen(c);
        p.drawText(r, Qt::AlignCenter, text);
        p.setBrush(Qt::NoBrush);
    };

    p.save();
    // As the plot draws them, in the room's light (roomInk()).
    const QColor centreColour = roomInk(QColor(170, 215, 255));
    const QColor curtainColour = roomInk(QColor(240, 130, 130));
    const QColor numberColour = roomInk(QColor(240, 210, 110));
    const QColor upstageColour = roomInk(QColor(150, 210, 160));  // the plot's pale green
    const double unit = props->gridUnitMetres();
    const double cx = props->stageCentre().x();
    const double dsY = props->stageFrontY();
    const double x0 = 0.0, x1 = props->gridSize().x() * unit;

    if (props->stageMarkShown(MonitorProperties::CentreLineFlag))
    {
        p.setPen(QPen(centreColour, 1.2, Qt::DashLine));
        floorLine(cx, dsY, cx, 0.0);
        label(tr("CL"), w2s(floorAt(cx, 0.0)) + QPointF(0, -10), centreColour);
    }
    if (props->stageMarkShown(MonitorProperties::CentreMarkFlag))
    {
        // A spike on the edge: a short cross-piece and the CL just in front.
        p.setPen(QPen(centreColour, 2.0));
        floorLine(cx - 0.25 * unit, dsY, cx + 0.25 * unit, dsY);
        floorLine(cx, dsY, cx, dsY - 0.5 * unit);
        /* Its CL straight over it, on centre -- unless the number line runs
           through it, whose own centre label is the CL there. */
        const bool numberHere = props->stageMarkShown(MonitorProperties::NumberLineFlag)
                                && std::fabs(props->numberLineY() - dsY) < 0.5 * unit;
        if (!numberHere)
            label(tr("CL"), w2s(floorAt(cx, dsY - 0.5 * unit)) + QPointF(0, -10), centreColour);
    }
    const QFontMetricsF fm(f);
    const double cy = props->curtainLineY();
    const double pxPerMetre = QLineF(w2s(floorAt(cx, cy)), w2s(floorAt(cx + 1.0, cy))).length();
    /* The words only while there's room for them: a small overview (under
       480 x 360, or under 18 px a metre) keeps the lines. */
    const bool roomy = pxPerMetre >= 18.0 && width() >= 480 && height() >= 360;
    /* The apron is deck now -- its own platform, drawn with the rest of the
       rig whatever marks are on (Q146) -- so only its depth is marked here:
       dimensioned beside centre, from the curtain line to its front. */
    if (props->stageMarkShown(MonitorProperties::ApronFlag) && props->apronPlatform() != nullptr)
    {
        const double y = cy;
        const double apron = props->apronDepth();
        const double front = y + apron;
        const QPointF top = w2s(floorAt(cx, y)), frontPt = w2s(floorAt(cx, front));
        if (roomy && QLineF(top, frontPt).length() >= 16.0)
        {
            const double ax = cx + 34.0 / pxPerMetre;
            const double tick = 5.0 / pxPerMetre;
            p.setPen(QPen(curtainColour, 1.0));
            floorLine(ax, y, ax, front);
            floorLine(ax - tick, y, ax + tick, y);
            floorLine(ax - tick, front, ax + tick, front);
            const QString text = tr("Apron %1").arg(MonitorProperties::formatStageDistance(float(apron)));
            const QPointF mid = (w2s(floorAt(ax, y)) + w2s(floorAt(ax, front))) / 2.0;
            /* Beside the dimension line, just off centre -- where a figure
               standing near centre has its position readout
               (drawTargetPositions()). Not on top of one: the other side of
               the line, then a line's height up or down; with no clear
               place, the line and its ticks say enough. */
            const double side = fm.horizontalAdvance(text) / 2.0 + 8.0;
            const double rise = fm.height() + 4.0;
            QList<QRectF> readouts;
            foreach (const auto &ro, targetReadouts(p.font()))
                readouts << ro.second.adjusted(-2, -2, 2, 2);
            const QList<QPointF> tries = QList<QPointF>()
                << QPointF(side, 0) << QPointF(-side, 0)
                << QPointF(side, -rise) << QPointF(-side, -rise)
                << QPointF(side, rise) << QPointF(-side, rise);
            foreach (const QPointF &off, tries)
            {
                const QRectF r = labelRect(text, mid + off);
                bool clear = true;
                foreach (const QRectF &o, readouts)
                    if (o.intersects(r))
                        clear = false;
                if (clear)
                {
                    label(text, mid + off, curtainColour);
                    break;
                }
            }
        }
    }
    if (props->stageMarkShown(MonitorProperties::CurtainLineFlag))
    {
        const double y = cy;
        p.setPen(QPen(curtainColour, 1.4, Qt::DashDotLine));
        if (const Scenery *drape = props->curtainLineScenery())
            lift = clear + double(drape->thickness());
        floorLine(x0, y, x1, y);
        lift = clear;
        const QPointF at = w2s(floorAt(x0, y));
        label(tr("Curtain line"), at + QPointF(fm.horizontalAdvance(tr("Curtain line")) / 2.0 + 6, -10),
              curtainColour);

        // The FOH electric out over the audience: how far, just above its
        // stage-left end. One that would sit on another's words is left out.
        QList<QRectF> placed;
        auto overhang = [&](const QString &name, const QVector3D &a, const QVector3D &b) {
            const float midY = (a.y() + b.y()) / 2.0f;
            if (!roomy || props->curtainLineOffset(midY) <= 0.005f)
                return;
            const QVector3D end = (a.x() >= b.x()) ? a : b;
            const QString where = props->curtainLineOffsetText(midY);
            const QString text = name.isEmpty() ? where : QStringLiteral("%1 \u00B7 %2").arg(name, where);
            const QSizeF size(fm.horizontalAdvance(text) + 6.0, fm.height() + 2.0);
            const QPointF at = w2s(end) + QPointF(-size.width() / 2.0, -12.0);
            QRectF r(QPointF(0, 0), size);
            r.moveCenter(at);
            if (!QRectF(rect()).contains(r))
                return;
            foreach (const QRectF &other, placed)
                if (other.intersects(r))
                    return;
            placed << r;
            label(text, at, curtainColour);
        };
        foreach (const Truss *t, props->trusses())
            if (t != nullptr && t->type() == Truss::Horizontal)
                overhang(t->name(), t->positionAt(0.0f), t->positionAt(t->length()));
        foreach (const Pipe *pp, props->pipes())
            if (pp != nullptr && !pp->isVertical())
                overhang(pp->name(), pp->positionAt(0.0f), pp->positionAt(pp->length()));
    }
    if (props->stageMarkShown(MonitorProperties::UpstageLineFlag))
    {
        /* The show's drape, as the plot draws it: what the tour is measured
           from up and down stage. Its words on the stage side of it. */
        const double y = props->upstageLineY();
        p.setPen(QPen(upstageColour, 1.4, Qt::DashDotDotLine));
        if (const Scenery *drape = props->upstageLineScenery())
            lift = clear + double(drape->thickness());
        floorLine(x0, y, x1, y);
        lift = clear;
        const QPointF at = w2s(floorAt(x0, y));
        label(tr("Upstage line"), at + QPointF(fm.horizontalAdvance(tr("Upstage line")) / 2.0 + 6, 10),
              upstageColour);
    }
    if (props->stageMarkShown(MonitorProperties::NumberLineFlag))
    {
        const double y = props->numberLineY();
        const int reach = props->numberLineReach();
        p.setPen(QPen(numberColour, 1.2));
        floorLine(cx - reach * unit, y, cx + reach * unit, y);
        // Numbered as often as there is room for, "CL" at centre, long ticks
        // on numbered places only: the plot's rule, mirrored about centre.
        const double unitPx = QLineF(w2s(floorAt(cx, y)), w2s(floorAt(cx + unit, y))).length();
        const int stride = MonitorProperties::numberLineStride(unitPx);
        for (int k = -reach; k <= reach; ++k)
        {
            const double x = cx + k * unit;
            const bool major = MonitorProperties::numberLineMajorTick(k, stride);
            const double t = (major ? 0.25 : 0.12) * unit;
            p.setPen(QPen(numberColour, major ? 1.6 : 1.0));
            floorLine(x, y - t, x, y + t);
            if (k % stride == 0)
                label(MonitorProperties::numberLineLabel(k), w2s(floorAt(x, y - t)) + QPointF(0, -9),
                      numberColour);
        }
        if (reach > 0)
        {
            label(tr("SR"), w2s(floorAt(cx - reach * unit, y)) + QPointF(-15, 0), numberColour);
            label(tr("SL"), w2s(floorAt(cx + reach * unit, y)) + QPointF(15, 0), numberColour);
        }
    }
    p.restore();
}

void StructureStudioView::drawNumberLines(QPainter &p) const
{
    m_numberLineLabels.clear();
    if (m_kind != StageKind || (m_plane != Top && m_plane != Angled))
        return;
    const MonitorProperties *props = m_doc->monitorProperties();
    p.save();
    const QColor ink = roomInk(QColor(240, 210, 110));     // spike-tape yellow, as on the plot
    QFont f = p.font();
    f.setPointSizeF(9.0);
    p.setFont(f);
    const QFontMetricsF fm(f);
    foreach (const MonitorProperties::MonitorImage &line, props->images())
    {
        if (!line.numberLine || !layerShown(line.layerId))
            continue;
        const double cx = line.originX + line.width / 2.0, cy = line.originY + line.height / 2.0;
        const double rad = qDegreesToRadians(double(line.rotation));
        const double c = std::cos(rad), s = std::sin(rad);
        // Along the strip and across it (+ downstage), from its middle.
        auto place = [&](double along, double over) {
            const float x = float(cx + along * c - over * s), y = float(cy + along * s + over * c);
            return QVector3D(x, y, props->platformHeightAt(x, y) + 0.01f);
        };
        /* Laid on the deck under it: in lengths, so a strip run off a deck's
           edge drops to the floor there instead of hanging in the air. */
        const double half = line.width / 2.0, deep = line.height / 2.0;
        const int lengths = qBound(1, int(std::ceil(line.width / 0.5)), 200);
        for (int i = 0; i < lengths; ++i)
        {
            const double a = -half + line.width * i / lengths, b = -half + line.width * (i + 1) / lengths;
            // Each length level at its own middle's height.
            const float z = place((a + b) / 2.0, 0.0).z();
            QPolygonF quad;
            QVector<double> zs;
            for (const QPointF &q : { QPointF(a, -deep), QPointF(b, -deep), QPointF(b, deep), QPointF(a, deep) })
            {
                QVector3D w = place(q.x(), q.y());
                w.setZ(z);
                quad << w2s(w);
                zs << viewDepth(w) + 0.02;
            }
            emitPoly(quad, zs.first(), QColor(ink.red(), ink.green(), ink.blue(), 46), QColor(), 0.0, p, zs);
        }
        const int marks = line.numberLineMarks();
        const double unitPx = QLineF(w2s(place(0.0, 0.0)), w2s(place(double(line.spacing), 0.0))).length();
        const int stride = MonitorProperties::numberLineStride(unitPx);
        for (int k = -marks; k <= marks; ++k)
        {
            const double at = k * double(line.spacing);
            const bool numbered = (k % stride) == 0;
            const QVector3D foot = place(at, deep), head = place(at, numbered ? -deep : 0.0);
            emitLine(w2s(foot), w2s(head), viewDepth(foot) + 0.03, viewDepth(head) + 0.03,
                     ink, numbered ? 1.6 : 1.0, p);
            if (!numbered)
                continue;
            const QString text = MonitorProperties::numberLineLabel(k);
            m_numberLineLabels << text;
            if (m_collecting)
            {
                emitStrokeText(w2s(head) + QPointF(0.0, -3.0), viewDepth(head) + 0.03, text, ink, p);
                continue;
            }
            p.setPen(ink);
            p.drawText(w2s(head) + QPointF(-fm.horizontalAdvance(text) / 2.0, -3.0), text);
        }
    }
    p.restore();
}

void StructureStudioView::emitStrokeText(const QPointF &at, double depth, const QString &text,
                                         const QColor &ink, QPainter &p) const
{
    /* Each character on a 4 x 8 pixel cell, y down from its top: a list of
       strokes, x y x y. A number line only ever says CL and numbers. */
    static const QHash<QChar, QVector<QPointF> > glyphs = [] {
        QHash<QChar, QVector<QPointF> > g;
        auto add = [&g](char c, std::initializer_list<QPointF> path) { g.insert(QLatin1Char(c), path); };
        add('0', { {1, 0}, {3, 0}, {4, 1.5}, {4, 6.5}, {3, 8}, {1, 8}, {0, 6.5}, {0, 1.5}, {1, 0} });
        add('1', { {0.8, 1.6}, {2.4, 0}, {2.4, 8} });
        add('2', { {0, 1.5}, {1, 0}, {3, 0}, {4, 1.5}, {4, 3}, {0, 8}, {4, 8} });
        add('3', { {0, 0}, {4, 0}, {2, 3.3}, {3.3, 3.6}, {4, 5}, {4, 6.5}, {3, 8}, {1, 8}, {0, 7} });
        add('4', { {3, 8}, {3, 0}, {0, 5.5}, {4.2, 5.5} });
        add('5', { {4, 0}, {0.4, 0}, {0, 3.6}, {3, 3.4}, {4, 4.8}, {4, 6.5}, {3, 8}, {1, 8}, {0, 7} });
        add('6', { {3.6, 0.3}, {1.5, 0.8}, {0, 4}, {0, 6.5}, {1, 8}, {3, 8}, {4, 6.5}, {4, 5}, {3, 3.6}, {1, 3.6}, {0, 4.8} });
        add('7', { {0, 0}, {4, 0}, {1.4, 8} });
        add('8', { {2, 3.7}, {0.4, 2.6}, {0.4, 1}, {1.2, 0}, {2.8, 0}, {3.6, 1}, {3.6, 2.6}, {2, 3.7},
                   {0, 5.2}, {0, 6.8}, {1, 8}, {3, 8}, {4, 6.8}, {4, 5.2}, {2, 3.7} });
        add('9', { {0.4, 7.7}, {2.5, 7.2}, {4, 4}, {4, 1.5}, {3, 0}, {1, 0}, {0, 1.5}, {0, 3}, {1, 4.4}, {3, 4.4}, {4, 3.2} });
        add('C', { {4, 1.2}, {3, 0}, {1.2, 0}, {0, 1.6}, {0, 6.4}, {1.2, 8}, {3, 8}, {4, 6.8} });
        add('L', { {0.2, 0}, {0.2, 8}, {3.8, 8} });
        return g;
    }();
    const double advance = 6.2;
    QPointF pen = at + QPointF(-(advance * text.size() - 2.2) / 2.0, -8.0);
    for (const QChar c : text)
    {
        const QVector<QPointF> path = glyphs.value(c);
        for (int i = 0; i + 1 < path.size(); ++i)
            emitLine(pen + path.at(i), pen + path.at(i + 1), depth, depth, ink, 1.2, p);
        pen.rx() += advance;
    }
}

QList<QPair<QString, QRectF> > StructureStudioView::targetReadouts(const QFont &base) const
{
    QList<QPair<QString, QRectF> > out;
    MonitorProperties *props = m_doc->monitorProperties();
    if (m_kind != StageKind || m_plane != Angled || props == nullptr || !props->targetPositionsVisible())
        return out;
    /* Where each one stands: the deck under a person or an area, the aim
       point of anything else. */
    QList<QVector3D> spots;
    foreach (StageTarget *t, props->stageTargets())
    {
        if (t == nullptr || !layerShown(t->layerId()) || !targetInScope(t->id()))
            continue;
        const bool person = t->kind() == StageTarget::Kind::Person
                            && props->targetFigureHeight(t) > 0.0f;
        const bool area = StageTarget::hasFootprintKind(t->kind())
                          && !props->targetFootprint(t).isEmpty();
        if (!person && !area && !t->isLine())
            continue;           // the overview draws nothing for it to label
        if (PerformerFill::isPerformer(props, t))
            continue;           // one of a set: seventy readouts read as none
        QVector3D at = props->targetAimPoint(t, true);
        at.setZ(props->platformHeightAt(at.x(), at.y()));
        spots << at;
    }
    if (FocusSession *fs = (m_doc->programmer() != nullptr) ? m_doc->programmer()->focusSession() : nullptr)
    {
        QVector3D at;
        const quint32 cur = fs->isActive() ? fs->currentFixture() : 0xFFFFFFFF;
        if (cur != 0xFFFFFFFF && fs->isFixedLight(cur) && fs->referencePoint(cur, at))
            spots << QVector3D(at.x(), at.y(), props->platformHeightAt(at.x(), at.y()));
    }
    if (spots.isEmpty())
        return out;

    QFont f = base;
    f.setPointSizeF(8.5);
    const QFontMetricsF fm(f);
    foreach (const QVector3D &at, spots)
    {
        const QString text = props->stagePositionText(at);
        QRectF r(0, 0, fm.horizontalAdvance(text) + 6.0, fm.height() + 2.0);
        r.moveCenter(w2s(at) + QPointF(0, fm.height()));     // just in front of the feet
        /* Two at one spot read the same: once is enough. Near one another,
           the later goes under the one it would cover, as on the plot. */
        bool said = false;
        for (bool moved = true; moved && !said; )
        {
            moved = false;
            for (const QPair<QString, QRectF> &other : std::as_const(out))
            {
                if (!r.intersects(other.second))
                    continue;
                if (other.first == text)
                {
                    said = true;
                    break;
                }
                r.moveTop(other.second.bottom() + 1.0);
                moved = true;
            }
        }
        if (!said)
            out << qMakePair(text, r);
    }
    return out;
}

void StructureStudioView::drawTargetPositions(QPainter &p) const
{
    const QList<QPair<QString, QRectF> > readouts = targetReadouts(p.font());
    m_targetReadoutsDrawn = readouts;
    if (readouts.isEmpty())
        return;

    p.save();
    QFont f = p.font();
    f.setPointSizeF(8.5);
    p.setFont(f);
    foreach (const auto &ro, readouts)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRoundedRect(ro.second, 3.0, 3.0);
        p.setPen(QColor(225, 230, 240));
        p.drawText(ro.second, Qt::AlignCenter, ro.first);
    }
    p.restore();
}

void StructureStudioView::drawPipe(QPainter &p, const Pipe *pipe) const
{
    const QPointF a = w2s(pipe->positionAt(0.0f));
    const QPointF b = w2s(pipe->positionAt(pipe->length()));
    // Same "selected/dragged reads distinctly" amber drawOneStructure() uses
    // for a truss bar -- only a crossbar (isBarOnPipe()) is ever
    // selected/dragged this way, a plain boom never is.
    const bool selected = pipe->isBarOnPipe()
                         && (pipe->id() == m_selectedPipeBarId || pipe->id() == m_dragPipeBarId);
    QColor c = selected ? QColor(255, 190, 60) : pipe->color();
    if (!c.isValid()) c = QColor(150, 200, 220);
    c = roomInk(c);
    p.setPen(QPen(c, pipe->isVertical() ? 3.0 : 2.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(a, b);
    // end caps
    p.setBrush(c.darker(120));
    p.drawEllipse(a, 2.5, 2.5);
    p.drawEllipse(b, 2.5, 2.5);
}

/* How far a world point is from the eye, for painter's-algorithm ordering.
 * Only meaningful in the Angled plane; the flat views draw in a fixed order. */
/* Each of these paints straight away in the flat views, and QUEUES when the
 * angled overview is collecting, so the drawing code below reads the same
 * either way. */
void StructureStudioView::emitPoly(const QPolygonF &poly, double depth, const QColor &fill,
                                   const QColor &pen, double penW, QPainter &p,
                                   const QVector<double> &vertexDepths,
                                   const QVector<double> &vertexAlphas) const
{
    if (m_collecting)
    {
        DrawOp o; o.kind = DrawOp::Poly; o.depth = depth; o.poly = poly;
        o.fill = fill; o.pen = pen; o.penWidth = penW;
        o.pickable = emitPickable();
        if (vertexDepths.size() == poly.size())
            o.zs = vertexDepths;
        if (vertexAlphas.size() == poly.size())
            o.alphas = vertexAlphas;
        opsOut() << std::move(o);
        return;
    }
    p.setBrush(fill.isValid() ? QBrush(fill) : QBrush(Qt::NoBrush));
    p.setPen(pen.isValid() ? QPen(pen, penW) : QPen(Qt::NoPen));
    p.drawPolygon(poly);
}

void StructureStudioView::emitLight(const QPolygonF &poly, double depth, const QColor &colour,
                                    QPainter &p, const QVector<double> &vertexDepths,
                                    const QVector<double> &vertexAlphas) const
{
    if (m_collecting)
    {
        DrawOp o; o.kind = DrawOp::Poly; o.depth = depth; o.poly = poly;
        o.fill = colour; o.light = true;
        if (vertexDepths.size() == poly.size())
            o.zs = vertexDepths;
        if (vertexAlphas.size() == poly.size())
            o.alphas = vertexAlphas;
        opsOut() << std::move(o);
        return;
    }
    // The painter path has no light buffer: layer it, as it always did.
    emitPoly(poly, depth, colour, QColor(), 0.0, p, vertexDepths, vertexAlphas);
}

void StructureStudioView::emitLightTri(const QPointF &a, const QPointF &b, const QPointF &c,
                                       double za, double zb, double zc,
                                       double aa, double ab, double ac,
                                       const QColor &colour, QPainter &p) const
{
    if (!m_collecting)
    {
        QPolygonF t;
        t << a << b << c;
        emitLight(t, (za + zb + zc) / 3.0, colour, p,
                  QVector<double>({ za, zb, zc }), QVector<double>({ aa, ab, ac }));
        return;
    }
    QVector<DrawOp> &ops = opsOut();
    if (ops.isEmpty() || !ops.last().mesh || ops.last().fill != colour)
    {
        DrawOp o; o.kind = DrawOp::Poly; o.light = true; o.mesh = true;
        o.fill = colour; o.depth = (za + zb + zc) / 3.0;
        o.poly.reserve(48); o.zs.reserve(48); o.alphas.reserve(48);
        ops << std::move(o);
    }
    DrawOp &o = ops.last();
    o.poly << a << b << c;
    o.zs << za << zb << zc;
    o.alphas << aa << ab << ac;
}

void StructureStudioView::emitLine(const QPointF &a, const QPointF &b,
                                   double za, double zb,
                                   const QColor &pen, double penW, QPainter &p) const
{
    if (m_collecting)
    {
        DrawOp o; o.kind = DrawOp::Line; o.depth = (za + zb) / 2.0;
        o.zs << za << zb;
        o.poly << a << b; o.pen = pen; o.penWidth = penW;
        opsOut() << std::move(o);
        return;
    }
    p.setPen(QPen(pen, penW));
    p.drawLine(a, b);
}

/* Many dots, one op: same depth, same colour, drawn in one state change. */
void StructureStudioView::emitDots(const QVector<QPointF> &pts, double depth, double r,
                                  const QColor &fill, QPainter &p,
                                  const QVector<double> &pointDepths) const
{
    if (pts.isEmpty())
        return;
    if (m_collecting)
    {
        DrawOp o; o.kind = DrawOp::Dot; o.depth = depth; o.radius = r;
        o.fill = fill;
        o.poly = QPolygonF(pts);
        if (pointDepths.size() == pts.size())
            o.zs = pointDepths;
        opsOut() << std::move(o);
        return;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    foreach (const QPointF &c, pts)
        p.drawEllipse(c, r, r);
}

void StructureStudioView::emitDot(const QPointF &c, double depth, double r,
                                  const QColor &fill, QPainter &p) const
{
    if (m_collecting)
    {
        DrawOp o; o.kind = DrawOp::Dot; o.depth = depth;
        o.poly << c; o.radius = r; o.fill = fill;
        opsOut() << std::move(o);
        return;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawEllipse(c, r, r);
}

void StructureStudioView::emitLabel(const QPointF &at, double depth, const QString &text,
                                    const QColor &pen, QPainter &p) const
{
    if (m_collecting)
    {
        DrawOp o; o.kind = DrawOp::Label; o.depth = depth;
        o.poly << at; o.text = text; o.pen = pen;
        opsOut() << std::move(o);
        return;
    }
    p.setPen(pen);
    p.drawText(at, text);
}

/* One queued primitive into the depth buffer. */
void StructureStudioView::rasterOp(const DrawOp &o, bool depthWrite,
                                   int rowFrom, int rowTo) const
{
    const int n = o.poly.size();
    if (n == 0 || m_z == nullptr)
        return;

    // Per-vertex depth if the emitter knew it, otherwise the primitive's own.
    QVarLengthArray<double, 32> zs(n);
    for (int i = 0; i < n; ++i)
        zs[i] = (o.zs.size() == n) ? o.zs.at(i) : o.depth;

    switch (o.kind)
    {
    case DrawOp::Poly:
        if (o.fill.isValid())
            m_z->poly(o.poly.constData(), zs.constData(), n, o.fill, depthWrite,
                      (o.alphas.size() == n) ? o.alphas.constData() : nullptr,
                      rowFrom, rowTo, o.pickable);
        if (o.pen.isValid() && n >= 2)
        {
            /* The outline, edge by edge, each carrying its own two depths. A
               deck's bright rim has to be occluded by whatever stands in front
               of it exactly as its fill is. */
            for (int i = 0; i < n; ++i)
            {
                const int k = (i + 1) % n;
                m_z->thickLine(o.poly.at(i), o.poly.at(k), zs[i], zs[k],
                               qMax(1.0, o.penWidth), o.pen, depthWrite, rowFrom, rowTo);
            }
        }
        break;

    case DrawOp::Line:
        if (n >= 2 && o.pen.isValid())
            m_z->thickLine(o.poly.at(0), o.poly.at(1), zs[0], zs[1],
                           qMax(1.0, o.penWidth), o.pen, depthWrite, rowFrom, rowTo);
        break;

    case DrawOp::Dot:
    {
        /* A pixel is a speck on a surface, so it is square and flat: at the
           couple of pixels these actually occupy, a disc and a square are the
           same speck and the square is far cheaper. */
        const double r = qMax(0.5, o.radius);
        for (int i = 0; i < n; ++i)
        {
            const QPointF c = o.poly.at(i);
            const QPointF q[4] = { QPointF(c.x() - r, c.y() - r),
                                   QPointF(c.x() + r, c.y() - r),
                                   QPointF(c.x() + r, c.y() + r),
                                   QPointF(c.x() - r, c.y() + r) };
            const double qz[4] = { zs[i], zs[i], zs[i], zs[i] };
            m_z->poly(q, qz, 4, o.fill, depthWrite, nullptr, rowFrom, rowTo);
        }
        break;
    }

    case DrawOp::Label:
    case DrawOp::Trace:
        break;          // drawn in screen space after the buffer is resolved
    }
}

void StructureStudioView::flushOps(QPainter &p) const
{
    m_lastOpCount = m_ops.size();

    if (m_useZBuffer == false)
    {
        /* The old renderer: sort whole primitives by one depth and paint back
           to front. Kept behind a switch through the changeover so the two can
           be compared on a real rig rather than argued about, and so there is
           somewhere to fall back to if the depth buffer turns out to have a
           case nobody thought of. */
        std::stable_sort(m_ops.begin(), m_ops.end(),
                         [](const DrawOp &a, const DrawOp &b) { return a.depth < b.depth; });
        QVector<SelectedName> selected;
        foreach (const DrawOp &o, m_ops)
        {
            switch (o.kind)
            {
            case DrawOp::Poly:
                p.setBrush(o.fill.isValid() ? QBrush(o.fill) : QBrush(Qt::NoBrush));
                p.setPen(o.pen.isValid() ? QPen(o.pen, o.penWidth) : QPen(Qt::NoPen));
                if (o.mesh)
                    for (int t = 0; t + 2 < o.poly.size(); t += 3)
                        p.drawPolygon(o.poly.constData() + t, 3);
                else
                    p.drawPolygon(o.poly);
                break;
            case DrawOp::Line:
                p.setPen(QPen(o.pen, o.penWidth));
                if (o.poly.size() >= 2) p.drawLine(o.poly.at(0), o.poly.at(1));
                break;
            case DrawOp::Dot:
                p.setPen(Qt::NoPen);
                p.setBrush(o.fill);
                foreach (const QPointF &c, o.poly)
                    p.drawEllipse(c, o.radius, o.radius);
                break;
            case DrawOp::Label:
                if (o.name)
                {
                    selected.prepend(SelectedName{ o.poly.boundingRect(), o.text });    // nearest first
                    break;
                }
                p.setPen(o.pen);
                if (!o.poly.isEmpty()) p.drawText(o.poly.at(0), o.text);
                break;
            case DrawOp::Trace:
                if (o.poly.size() >= 2)
                {
                    p.setPen(QPen(o.pen, o.penWidth));
                    p.drawLine(o.poly.at(0), o.poly.at(1));
                }
                break;
            }
        }
        paintSelectedNames(p, placeSelectedNames(selected));
        m_ops.clear();
        return;
    }

    /* OPAQUE GEOMETRY NEEDS NO SORT AT ALL. That is the whole reason for the
       depth buffer: which surface wins is decided per pixel, so a polygon whose
       depth varies across it can be partly in front of and partly behind
       another. One depth per primitive could never express that, and every
       artefact in this view came from pretending it could.
     *
       Translucency is the exception a depth buffer does NOT solve: blending is
       order-dependent, so beams and clear tops go last, back to front among
       themselves, depth-TESTED against the solid world but not writing depth.
       That sort is over a handful of primitives instead of all of them. */
    OpRefs opaque, translucent, labels, lights;
    opaque.reserve(m_ops.size());
    lights.reserve(m_ops.size());
    for (const DrawOp &o : std::as_const(m_ops))
    {
        if (o.kind == DrawOp::Label || o.kind == DrawOp::Trace)
        {
            labels << &o;        // annotation: screen space, after the resolve
            continue;
        }
        if (o.light)
        {
            lights << &o;        // added after the solids are in, in any order
            continue;
        }
        const bool seeThrough = (o.fill.isValid() && o.fill.alpha() < 255)
                                || (o.pen.isValid() && o.pen.alpha() < 255);
        if (seeThrough)
            translucent << &o;
        else
            opaque << &o;
    }
    std::stable_sort(translucent.begin(), translucent.end(),
                     [](const DrawOp *a, const DrawOp *b) { return a->depth < b->depth; });

    /* On the GPU when there is one (RhiRaster): the same triangles, the same
       passes, multisampled where ZRaster supersamples. What it hands back is
       what ZRaster would have -- the scene and the light -- so everything
       painted round it is unchanged. Picking then asks the CPU for depth
       alone, and only when it is asked (pickDepth()). */
    bool drawn = false;
    m_drewOnGpu = false;
    if (gpuActive())
    {
        drawn = gpuRender(p, opaque, translucent, lights);
        m_drewOnGpu = drawn;
        if (drawn)
        {
            /* Kept for picking: the ops stay where they are (a swap moves
               the lists, not what is in them), so the pointers hold. m_ops
               gets the last frame's, cleared when the next frame starts. */
            m_pickOps.swap(m_ops);
            m_pickOpaque = opaque;
            m_pickSeeThrough.clear();
            for (const DrawOp *o : std::as_const(translucent))
                if (o->pickable)
                    m_pickSeeThrough << o;
            m_pickDirty = true;
            m_pickRow = -1;
        }
    }
    if (!drawn)
    {
    m_pickDirty = false;
    m_pickRow = kPickWholeFrame;        // the CPU's frame: every row's depth
    if (m_z == nullptr)
        m_z = new ZRaster();

    /* Transparent, so the floor grid already painted underneath shows through
       wherever the rig does not cover it. */
    m_z->begin(size(), m_degraded ? 1 : m_supersample, Qt::transparent);


    /* One band of the frame: solids, then light -- after every solid is in, so
       it is stopped by what stands in front of it, and before the translucent
       surfaces, which do not stop it -- then the translucent surfaces back to
       front. Rows are supersampled; light rows are the final image's. */
    const int ss = m_z->supersample();
    /* Run on several threads at once: the lists are read as const, since a
       plain loop over them may detach (a write to the list itself). */
    auto fillBand = [&](int rowFrom, int rowTo, QRect *lit) {
        for (const DrawOp *o : std::as_const(opaque))
            rasterOp(*o, true, rowFrom, rowTo);
        const int lightFrom = rowFrom / ss;
        const int lightTo = (rowTo == INT_MAX) ? INT_MAX : rowTo / ss;
        for (const DrawOp *op : std::as_const(lights))
        {
            const DrawOp &o = *op;
            const int n = o.poly.size();
            if (n < 3 || !o.fill.isValid())
                continue;
            if (o.mesh)
            {
                for (int t = 0; t + 2 < n; t += 3)
                    m_z->light(o.poly.constData() + t, o.zs.constData() + t, 3, o.fill,
                               o.alphas.constData() + t, lightFrom, lightTo, lit);
                continue;
            }
            QVarLengthArray<double, 8> zs(n);
            for (int i = 0; i < n; ++i)
                zs[i] = (o.zs.size() == n) ? o.zs.at(i) : o.depth;
            m_z->light(o.poly.constData(), zs.constData(), n, o.fill,
                       (o.alphas.size() == n) ? o.alphas.constData() : nullptr,
                       lightFrom, lightTo, lit);
        }
        for (const DrawOp *o : std::as_const(translucent))
            rasterOp(*o, false, rowFrom, rowTo);
    };

    /* ACROSS THE CORES. The fill is most of a frame and it used one core.
       Bands of rows never share a pixel, and each band runs the same ops in
       the same order as the whole frame would, so splitting it changes the
       speed and nothing else. Band edges fall on whole final-image rows, so a
       band's light rows and its supersampled rows cover the same stripe. */
    int threads = frameThreads();
    const int rows = m_z->bufferHeight();
    threads = qBound(1, threads, qMax(1, rows / (8 * ss)));
    if (threads <= 1)
    {
        QRect lit;
        fillBand(0, INT_MAX, &lit);
        m_z->addLit(lit);
    }
    else
    {
        renderPool(threads);

        const int perBand = ((rows / threads + ss - 1) / ss) * ss;
        QVector<QRect> lit(threads);
        QRect *const litAt = lit.data();        // not lit[b] on the threads: that may detach
        QSemaphore done;
        int started = 0;
        for (int b = 0; b < threads; ++b)
        {
            const int from = b * perBand;
            if (from >= rows)
                break;
            const int to = (b == threads - 1) ? rows : qMin(rows, from + perBand);
            ++started;
            m_renderPool->start([&, b, from, to]() {
                fillBand(from, to, litAt + b);
                done.release();
            });
        }
        done.acquire(started);
        for (const QRect &r : lit)
            m_z->addLit(r);
    }
    {
        /* SCREEN, not plus: light over a dark background adds nearly in full,
           over something already bright it closes in on white without
           reaching it. Plus clipped the air behind a crowd of beams, and the
           glow in front of a lit body, straight to white. And coloured light
           on a grey surface takes it over (composeLight()): Screen alone left
           a blue cyc white with a lavender tint. */
        QImage frame = m_z->resolve();
        QPoint at;
        const QImage light = m_z->lightImage(&at);
        if (!light.isNull())
            ZRaster::composeLight(frame, light, at);
        p.drawImage(0, 0, frame);
    }
    }   // !drawn: the CPU

    /* Text last, in screen space: depth-testing a label is not meaningful.
       A name where another is already written is left out: with a whole row
       of strips or bars selected, every name went on top of the next and
       none of them could be read. Which ones are written is decided nearest
       first (a larger depth is nearer: viewDepth()), so what is left out is
       behind; everything is then painted in the order it came, the aim
       traces among it as before. A selected light's name chooses its place
       before the others and is painted over them. */
    QVector<SelectedName> selected;
    {
        const QFontMetricsF fm(p.font());
        m_labelOrder.clear();
        m_labelRects.resize(int(labels.size()));
        m_labelKeep.fill(false, int(labels.size()));
        for (int i = 0; i < int(labels.size()); ++i)
        {
            const DrawOp &o = *labels.at(i);
            if (o.kind != DrawOp::Label || o.poly.isEmpty())
                continue;
            if (o.name)
            {
                m_labelOrder << i;
                continue;
            }
            m_labelRects[i] = QRectF(o.poly.at(0).x(), o.poly.at(0).y() - fm.ascent(),
                                     fm.horizontalAdvance(o.text), fm.height());
            m_labelOrder << i;
        }
        std::stable_sort(m_labelOrder.begin(), m_labelOrder.end(),
                         [&labels](int a, int b) { return labels.at(a)->depth > labels.at(b)->depth; });
        drawPickMarks(p);       // its names choose their places before all others
        for (int i : std::as_const(m_labelOrder))
            if (labels.at(i)->name)
                selected << SelectedName{ labels.at(i)->poly.boundingRect(), labels.at(i)->text };
        selected = placeSelectedNames(selected);
        for (int i : std::as_const(m_labelOrder))
            if (!labels.at(i)->name)
                m_labelKeep[i] = claimNameSpace(m_labelRects.at(i));
    }
    for (int i = 0; i < int(labels.size()); ++i)
    {
        const DrawOp &o = *labels.at(i);
        if (o.kind == DrawOp::Trace)
        {
            if (o.poly.size() >= 2)
            {
                p.setPen(QPen(o.pen, o.penWidth));
                p.drawLine(o.poly.at(0), o.poly.at(1));
            }
            continue;
        }
        if (!m_labelKeep.at(i))
            continue;
        m_nameLabels << m_labelRects.at(i);       // what is written, where
        p.setPen(o.pen);
        p.drawText(o.poly.at(0), o.text);
    }
    paintSelectedNames(p, selected);

    if (!drawn)
        m_ops.clear();
}

StructureStudioView::~StructureStudioView()
{
    s_views.remove(this);
    if (m_lightCancel)
        m_lightCancel->store(true);    // a light map being worked out: let it go
    delete m_z;
    delete m_gpu;
}

bool StructureStudioView::gpuActive() const
{
    return m_useZBuffer && m_gpuWanted && RhiRaster::available();
}

void StructureStudioView::setGpu(bool on)
{
    if (on == m_gpuWanted)
        return;
    m_gpuWanted = on;
    QSettings().setValue(QStringLiteral("monitor/rig/gpu"), on);
    update();
}

bool StructureStudioView::gpuRender(QPainter &p, const OpRefs &opaque,
                                    const OpRefs &translucent, const OpRefs &lights) const
{
    if (m_gpu == nullptr)
        m_gpu = new RhiRaster();

    using V = RhiRaster::Vertex;
    /* A convex polygon as a fan of triangles, each corner its depth and its
       colour premultiplied by its alpha (and, faded, by its own share). */
    auto polyTo = [](QVector<V> &out, const QPointF *pts, const double *zs, int n,
                     const QColor &c, const double *alphas) {
        if (n < 3 || !c.isValid() || c.alpha() == 0)
            return;
        const QRgba64 c64 = c.rgba64();
        const float r = c64.red() / 65535.0f, g = c64.green() / 65535.0f,
                    b = c64.blue() / 65535.0f, ca = c64.alpha() / 65535.0f;
        QVarLengthArray<V, 32> corner(n);
        for (int k = 0; k < n; ++k)
        {
            const float a = ca * (alphas != nullptr ? float(qBound(0.0, alphas[k], 1.0)) : 1.0f);
            corner[k] = V{ float(pts[k].x()), float(pts[k].y()), float(zs[k]),
                           r * a, g * a, b * a, a };
        }
        const qsizetype at = out.size();
        out.resize(at + 3 * (n - 2));
        V *t = out.data() + at;
        for (int i = 1; i + 1 < n; ++i)
        {
            *t++ = corner[0];
            *t++ = corner[i];
            *t++ = corner[i + 1];
        }
    };
    // A line of finite width: a quad with depth down its length (ZRaster::thickLine).
    auto lineTo = [&polyTo](QVector<V> &out, const QPointF &a, const QPointF &b,
                            double za, double zb, double width, const QColor &c) {
        QPointF d = b - a;
        const double len = qSqrt(d.x() * d.x() + d.y() * d.y());
        if (len < 1e-6)
            return;
        d /= len;
        const QPointF nrm(-d.y() * width * 0.5, d.x() * width * 0.5);
        const QPointF q[4] = { a + nrm, b + nrm, b - nrm, a - nrm };
        const double qz[4] = { za, zb, zb, za };
        polyTo(out, q, qz, 4, c, nullptr);
    };
    // One op as rasterOp() draws it.
    auto opTo = [&](QVector<V> &out, const DrawOp &o) {
        const int n = o.poly.size();
        if (n == 0)
            return;
        QVarLengthArray<double, 32> zs(n);
        for (int i = 0; i < n; ++i)
            zs[i] = (o.zs.size() == n) ? o.zs.at(i) : o.depth;
        switch (o.kind)
        {
        case DrawOp::Poly:
            if (o.fill.isValid())
                polyTo(out, o.poly.constData(), zs.constData(), n, o.fill,
                       (o.alphas.size() == n) ? o.alphas.constData() : nullptr);
            if (o.pen.isValid() && n >= 2)
                for (int i = 0; i < n; ++i)
                {
                    const int k = (i + 1) % n;
                    lineTo(out, o.poly.at(i), o.poly.at(k), zs[i], zs[k],
                           qMax(1.0, o.penWidth), o.pen);
                }
            break;
        case DrawOp::Line:
            if (n >= 2 && o.pen.isValid())
                lineTo(out, o.poly.at(0), o.poly.at(1), zs[0], zs[1],
                       qMax(1.0, o.penWidth), o.pen);
            break;
        case DrawOp::Dot:
        {
            const double r = qMax(0.5, o.radius);
            for (int i = 0; i < n; ++i)
            {
                const QPointF c = o.poly.at(i);
                const QPointF q[4] = { QPointF(c.x() - r, c.y() - r), QPointF(c.x() + r, c.y() - r),
                                       QPointF(c.x() + r, c.y() + r), QPointF(c.x() - r, c.y() + r) };
                const double qz[4] = { zs[i], zs[i], zs[i], zs[i] };
                polyTo(out, q, qz, 4, o.fill, nullptr);
            }
            break;
        }
        case DrawOp::Label:
        case DrawOp::Trace:
            break;
        }
    };

    // Kept from frame to frame: cleared, they keep what they had room for.
    QVector<V> &solids = m_gpuSolids, &see = m_gpuSee, &light = m_gpuLight;
    solids.clear();
    see.clear();
    light.clear();
    for (const DrawOp *o : opaque)
        opTo(solids, *o);
    for (const DrawOp *o : translucent)
        opTo(see, *o);
    /* Light adds: each corner carries how much of the colour it adds, on the
       0..1-per-255 scale the light buffer keeps (ZRaster::light()). */
    for (const DrawOp *op : lights)
    {
        const DrawOp &o = *op;
        const int n = o.poly.size();
        if (n < 3 || !o.fill.isValid())
            continue;
        if (o.mesh)
        {
            for (int t = 0; t + 2 < n; t += 3)
                polyTo(light, o.poly.constData() + t, o.zs.constData() + t, 3, o.fill,
                       o.alphas.constData() + t);
            continue;
        }
        QVarLengthArray<double, 8> zs(n);
        for (int i = 0; i < n; ++i)
            zs[i] = (o.zs.size() == n) ? o.zs.at(i) : o.depth;
        polyTo(light, o.poly.constData(), zs.constData(), n, o.fill,
               (o.alphas.size() == n) ? o.alphas.constData() : nullptr);
    }

    if (!m_gpu->render(size(), m_degraded ? 1 : m_supersample, solids, see, light))
        return false;
    // Light over the frame as the CPU adds it (ZRaster::composeLight()).
    QImage frame = m_gpu->scene();
    const QImage lit = m_gpu->lightImage();
    if (!lit.isNull())
        ZRaster::composeLight(frame, lit, QPoint(0, 0));
    p.drawImage(0, 0, frame);
    return true;
}

double StructureStudioView::pickDepth(const QPoint &px) const
{
    if (!m_useZBuffer)
        return -1e30;
    if (m_pickDirty || (m_pickRow != kPickWholeFrame && px.y() != m_pickRow))
    {
        /* The GPU drew the frame: depth alone, from what it drew -- and only
           the row asked about. The whole frame was 10-13 ms on the GUI
           thread for every frame with the pointer over the rig (the cursor
           readout asks), a quarter of a frame's work on a running show. */
        if (m_z == nullptr)
            m_z = new ZRaster();
        m_z->begin(size(), 1, Qt::transparent);
        const int row = qBound(0, px.y(), qMax(0, height() - 1));
        for (const DrawOp *o : std::as_const(m_pickOpaque))
            rasterOp(*o, true, row, row + 1);
        for (const DrawOp *o : std::as_const(m_pickSeeThrough))
            rasterOp(*o, false, row, row + 1);
        m_pickDirty = false;
        m_pickRow = px.y();
    }
    return (m_z != nullptr && m_z->isValid()) ? m_z->depthAt(px) : -1e30;
}

double StructureStudioView::viewDepth(const QVector3D &w) const
{
    /* CONVENTION: a LARGER value is NEARER the eye. Painter's algorithm
       therefore draws in ASCENDING order -- smallest (farthest) first. Both
       sorts here originally ran descending while their comments said "back to
       front", so far objects painted over near ones: a step covered the tower
       standing in front of it. */
    // The view direction derived in project(): d = (-sinA cosE, -cosA cosE, -sinE).
    const Trig &t = angledTrig();
    return -(double(w.x()) * -t.sA * t.cE
             + double(w.y()) * -t.cA * t.cE
             + double(w.z()) * -t.sE);
}

/* Paint a solid box from its eight world corners.
 *
 * The flat views can draw a structure as a rectangle because one axis is
 * dropped; at an angle that same rectangle is a BILLBOARD -- it turns to face
 * the viewer however the camera swings, so a truss stayed edge-on flat and a
 * platform stayed a flat pane no matter where you stood. Projecting the real
 * corners and filling the faces back-to-front is what makes a box look like a
 * box. Faces are shaded by orientation so the form reads without any lighting
 * model: tops brightest, then the two side pairs.
 *
 * Corner order is the unit cube: 0-3 the bottom face (CCW), 4-7 the top. */
/* The six faces of a corner-8 box, shared by everything that has to reason
 * about one. */
static const int BOX_FACES[6][4] = {
    { 4, 5, 6, 7 },   // top
    { 0, 1, 2, 3 },   // bottom
    { 0, 1, 5, 4 },   // side
    { 2, 3, 7, 6 },   // side
    { 1, 2, 6, 5 },   // end
    { 3, 0, 4, 7 },   // end
};

/* The depth of the NEAREST face of a box -- what something inside it has to
 * beat to stay visible, given that each face sorts as a single value. */
double StructureStudioView::boxNearFaceDepth(const QVector3D corner[8]) const
{
    double best = -1e30;
    for (int f = 0; f < 6; ++f)
    {
        double d = 0.0;
        for (int k = 0; k < 4; ++k)
            d += viewDepth(corner[BOX_FACES[f][k]]);
        best = qMax(best, d / 4.0);
    }
    return best;
}

/* A fixture body's edge/highlight colour, readable against the dark canvas
 * regardless of how dark the fixture's own gel/body colour is.
 *
 * QColor::lighter() scales multiplicatively, which does nothing useful
 * starting from near-black -- and a black housing is exactly the fixture
 * body colour most likely to be set, since plenty of real fixtures ARE
 * black. col.lighter(150) on near-black stays near-black, and a mover
 * rendered in its own near-invisible outline was unreadable against the
 * canvas ("hard to see some fixtures on the dark background"). Adding a
 * fixed offset instead of a multiplier brightens a dark colour by a
 * meaningful, visible amount while still tracking the base colour's hue for
 * an already-bright fixture. */
static QColor fixtureEdgeColor(const QColor &base)
{
    return QColor(qMin(255, base.red() + 140),
                  qMin(255, base.green() + 140),
                  qMin(255, base.blue() + 140),
                  base.alpha());
}

QColor StructureStudioView::overlapAwareEdgeColor(quint32 fid, const QColor &base,
                                                  bool emitting, bool roomLit) const
{
    static const QColor kOverlapWarning(255, 70, 40);
    /* Below Dim (a Blackout) no clash red and no selection edge: both come
       back at Dim and above. Show Review still lists the clashes. */
    const bool blackout = m_ambient < kRoomColourFull;
    if (!blackout && m_overlappingFixtures.contains(fid))
        return kOverlapWarning;
    const QColor tint = fixtureEdgeColor(base);
    /* Selected or being dragged: the edge is the selection, not the room's --
       bright at Dim and above; below it a quieter light grey, so a whole
       selected rig in a Blackout is findable without being a bright line
       drawing of itself. */
    if (fid == m_dragFid || (!blackout && tinted(fid)))
    {
        const double k = qBound(0.0, m_ambient / kRoomColourFull, 1.0);
        const QColor soft = selectionGrey();
        auto mix = [k](int s, int t) { return qBound(0, qRound(s + (t - s) * k), 255); };
        return QColor(mix(soft.red(), tint.red()), mix(soft.green(), tint.green()),
                      mix(soft.blue(), tint.blue()), tint.alpha());
    }
    if (!roomLit)
        return tint;
    QColor e = roomEdge(tint);
    if (emitting)
        e = QColor(qMax(e.red(), base.red()), qMax(e.green(), base.green()),
                   qMax(e.blue(), base.blue()), e.alpha());
    return e;
}

/* The room's light on an edge, as drawSolidBox() puts it on a face.
 *
 * Faces were dimmed by the room and edges were not, so a blackout left every
 * deck, bar and box as a bright line drawing on the dark canvas -- the shape
 * of the rig with none of its darkness. An edge now goes the way its faces go:
 * as it is at work light, down to a faint neutral grey in a blackout. Not to
 * black: a stage-black deck's faces are darker than the canvas there, and the
 * faint edge is what keeps its shape (its own edge is grey for the same
 * reason, platformPaint()). Neutral, so no edge colour survives into a
 * blackout as a coloured outline. */
QColor StructureStudioView::roomEdge(const QColor &edge) const
{
    static const QColor kFaint(56, 58, 64);
    const double k = qBound(0.0, m_ambient, 1.0);
    auto mix = [k](int faint, int own) { return qRound(faint + (own - faint) * k); };
    return QColor(mix(kFaint.red(), edge.red()), mix(kFaint.green(), edge.green()),
                  mix(kFaint.blue(), edge.blue()), edge.alpha());
}

QColor StructureStudioView::roomInk(const QColor &c) const
{
    const double k = qBound(0.0, m_ambient / kRoomColourFull, 1.0);
    if (k >= 1.0 || !c.isValid())
        return c;
    const double l = 0.30 * c.red() + 0.59 * c.green() + 0.11 * c.blue();
    auto mix = [l, k](int v) { return qBound(0, qRound(l + (v - l) * k), 255); };
    return QColor(mix(c.red()), mix(c.green()), mix(c.blue()), c.alpha());
}

QColor StructureStudioView::selectionInk(int alpha) const
{
    const double k = qBound(0.0, m_ambient / kRoomColourFull, 1.0);
    const QColor mint(120, 220, 140), grey = selectionGrey();
    auto mix = [k](int g, int m) { return qBound(0, qRound(g + (m - g) * k), 255); };
    return QColor(mix(grey.red(), mint.red()), mix(grey.green(), mint.green()),
                  mix(grey.blue(), mint.blue()), alpha);
}

QColor StructureStudioView::selectionFill(const QColor &own, const QColor &mint) const
{
    const double k = qBound(0.0, m_ambient / kRoomColourFull, 1.0);
    auto mix = [k](int o, int m) { return qBound(0, qRound(o + (m - o) * k), 255); };
    return QColor(mix(own.red(), mint.red()), mix(own.green(), mint.green()),
                  mix(own.blue(), mint.blue()));
}

bool StructureStudioView::boomResizeLocked(const Pipe *pipe) const
{
    /* The view's own lock, and every saved one that holds the boom still:
       the plot's, its layer's, its folder's, its own and its stand's. */
    if (m_locked || pipe == nullptr)
        return true;
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr)
        return false;
    // The one this editor is of, edited anyway (setHoldsLifted()).
    auto lifted = [this](Kind kind, quint32 id) { return m_holdsLifted && m_kind == kind && m_id == id; };
    if (props->layoutLocked() && !m_holdsLifted)
        return true;
    if (pipe->locked() && !lifted(PipeKind, pipe->id()))
        return true;
    if (layerHolds(pipe->layerId()))
        return true;
    if (const Stand *st = props->stand(pipe->standId()))
    {
        if ((st->locked() && !lifted(StandKind, st->id())) || layerHolds(st->layerId()))
            return true;
    }
    return false;
}

bool StructureStudioView::layerHolds(quint32 layerId) const
{
    const MonitorProperties *props = m_doc->monitorProperties();
    if (!props->layer(layerId).locked)
        return false;
    if (!m_holdsLifted)
        return true;
    quint32 own = UINT_MAX;
    if (m_kind == StandKind)         { if (const Stand *s = props->stand(m_id)) own = s->layerId(); }
    else if (m_kind == TowerKind)    { if (const Tower *t = props->tower(m_id)) own = t->layerId(); }
    else if (m_kind == TrussKind)    { if (const Truss *t = props->truss(m_id)) own = t->layerId(); }
    else if (m_kind == PlatformKind) { if (const StagePlatform *p = props->platform(m_id)) own = p->layerId(); }
    else if (m_kind == PipeKind)     { if (const Pipe *p = props->pipe(m_id)) own = p->layerId(); }
    return own != layerId;
}

bool StructureStudioView::fixtureMovementLocked(quint32 fid) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    if (props == nullptr)
        return false;
    if (props->layoutLocked() && !m_holdsLifted)
        return true;
    if (layerHolds(props->fixtureLayer(fid)))
        return true;
    /* A feature's lock holds IT on the stage, not the lights on it: its
       editor is where those are moved. A light on nothing has its own. */
    return props->fixtureLocked(fid);
}

void StructureStudioView::drawSolidBox(QPainter &p, const QVector3D corner[8],
                                       const QColor &base, const QColor &edge,
                                       int topAlpha, bool ambientLit,
                                       double depthBias) const
{
    // A deck top or a fabric is see-through and still where the pointer is.
    QScopedValueRollback<bool> pickable(emitPickable(), true);
    const int (*faces)[4] = BOX_FACES;
    static const int shade[6] = { 118, 62, 92, 78, 100, 85 };   // % brightness

    QVector<QPair<double, int> > order;
    for (int f = 0; f < 6; ++f)
    {
        double d = 0.0;
        for (int k = 0; k < 4; ++k)
            d += viewDepth(corner[faces[f][k]]);
        order << qMakePair(d / 4.0 + depthBias, f);
    }
    /* Every face carries its OWN depth into the global queue. Sorting faces per
       box and boxes by centroid is what made a truss spanning the rig lose to a
       deck whose centre happened to be nearer, and small steps disappear behind
       big ones: a centroid does not describe where a long object overlaps. */
    foreach (const auto &o, order)
    {
        const int f = o.second;
        QPolygonF poly;
        QVector<double> vz;
        vz.reserve(4);
        for (int k = 0; k < 4; ++k)
        {
            poly << w2s(corner[faces[f][k]]);
            /* The face's REAL depth at each corner. A step face two metres wide
               spans a metre of depth off-axis; describing it with one number is
               what put half of every strip behind its own housing. */
            vz << viewDepth(corner[faces[f][k]]) + depthBias;
        }
        QColor c = base;
        c = (shade[f] >= 100) ? c.lighter(shade[f]) : c.darker(200 - shade[f]);
        // Face 0 is the top; everything else is opaque.
        c.setAlpha((f == 0) ? qBound(0, topAlpha, 255) : 255);
        if (f == 0 && topAlpha <= 0)
            continue;                          // an open frame has no top at all
        /* Scenery is lit by the ROOM, so this applies whether or not live
           output is being shown: at full work light the deck colours are as
           saturated as the workspace says, and anything less takes them down.
           Gating it on live values left a blackout showing bright red decks,
           and left the static view as vivid as a test card.
         *
         * NOT for an emitting fixture, though: its colour already IS its output,
         * and dimming a lamp by the room is backwards -- the same mistake the
         * non-box path had, fixed there and missed here, which rendered a mover
         * at full white as a near-black box. */
        if (ambientLit)
        {
            const double af = 0.18 + 0.82 * m_ambient;
            // Keep the alpha: building a QColor from three ints resets it to
            // opaque, which silently threw away a clear top's transparency.
            c = QColor(qRound(c.red() * af), qRound(c.green() * af),
                       qRound(c.blue() * af), c.alpha());
        }
        emitPoly(poly, o.first, c, edge, 1.1, p, vz);
    }
}

/* The eight corners of an axis-aligned world box. */
static void boxCorners(QVector3D out[8], float x0, float y0, float z0,
                       float x1, float y1, float z1)
{
    out[0] = QVector3D(x0, y0, z0); out[1] = QVector3D(x1, y0, z0);
    out[2] = QVector3D(x1, y1, z0); out[3] = QVector3D(x0, y1, z0);
    out[4] = QVector3D(x0, y0, z1); out[5] = QVector3D(x1, y0, z1);
    out[6] = QVector3D(x1, y1, z1); out[7] = QVector3D(x0, y1, z1);
}

/* Turn a box's corners about the vertical by what @p toWorld does to a plan
 * point -- a platform's or a tower's own facing. */
template <typename Obj>
static void turnCorners(QVector3D c[8], const Obj *o)
{
    if (o == nullptr || !o->isRotated())
        return;
    for (int i = 0; i < 8; ++i)
    {
        const QPointF w = o->toWorld(QPointF(double(c[i].x()), double(c[i].y())));
        c[i].setX(float(w.x()));
        c[i].setY(float(w.y()));
    }
}

/* A plan point of a turned platform or tower, at height @p z. */
template <typename Obj>
static QVector3D turned(const Obj *o, float x, float y, float z)
{
    const QPointF w = o->toWorld(QPointF(double(x), double(y)));
    return QVector3D(float(w.x()), float(w.y()), z);
}

/* An open lattice prism: four chords running end to end, the two end frames,
 * and diagonal bracing across each of the four sides.
 *
 * Trusses and towers are mostly AIR. Drawing them as filled boxes was wrong
 * twice over: it does not look like a truss, and it hides anything rigged
 * inside or standing behind one. Nothing here is filled, so you see through the
 * structure the way you do in the room -- and with no large opaque faces, the
 * depth-sorting artefacts that only affect big filled polygons stop mattering
 * for these at all.
 *
 * @p a and @p b are the two end frames, four corners each, in matching order:
 * a[i] connects to b[i]. */
void StructureStudioView::drawLattice(QPainter &p, const QVector3D a[4], const QVector3D b[4],
                                      const QColor &col, int bays) const
{
    const QColor chord = col.lighter(140);
    const QColor brace = col.lighter(112);

    // The four chords.
    for (int i = 0; i < 4; ++i)
        emitLine(w2s(a[i]), w2s(b[i]), viewDepth(a[i]), viewDepth(b[i]),
                 chord, 1.8, p);

    // The end frames.
    for (int i = 0; i < 4; ++i)
    {
        const int j = (i + 1) % 4;
        emitLine(w2s(a[i]), w2s(a[j]), viewDepth(a[i]), viewDepth(a[j]),
                 chord, 1.4, p);
        emitLine(w2s(b[i]), w2s(b[j]), viewDepth(b[i]), viewDepth(b[j]),
                 chord, 1.4, p);
    }

    // Bracing: a zig-zag along each side, alternating so neighbouring sides do
    // not all lean the same way -- which is what a real truss looks like.
    bays = qMax(1, bays);
    for (int side = 0; side < 4; ++side)
    {
        const int i = side, j = (side + 1) % 4;
        for (int k = 0; k < bays; ++k)
        {
            const float s0 = float(k) / bays, s1 = float(k + 1) / bays;
            const QVector3D lo0 = a[i] + (b[i] - a[i]) * s0;
            const QVector3D lo1 = a[i] + (b[i] - a[i]) * s1;
            const QVector3D hi0 = a[j] + (b[j] - a[j]) * s0;
            const QVector3D hi1 = a[j] + (b[j] - a[j]) * s1;
            const bool up = ((k + side) % 2) == 0;
            const QVector3D &p0 = up ? lo0 : hi0;
            const QVector3D &p1 = up ? hi1 : lo1;
            emitLine(w2s(p0), w2s(p1), viewDepth(p0), viewDepth(p1),
                     brace, 1.0, p);
        }
    }
}

void StructureStudioView::drawChildBars(QPainter &p, quint32 parentId) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    foreach (Truss *bar, props->trusses())
        if (bar != nullptr && bar->parentTrussId() == parentId)
            drawOneStructure(p, TrussKind, bar->id());
}

void StructureStudioView::drawHangersOn(QPainter &p, Kind kind, quint32 id) const
{
    if (kind != TrussKind && kind != TowerKind)
        return;
    MonitorProperties *props = m_doc->monitorProperties();
    const QList<Hanger *> hangers = props->hangersOn(kind == TrussKind ? Hanger::OnTruss : Hanger::OnTower, id);
    if (hangers.isEmpty())
        return;
    /* The bracket: a short clamp on the face, the arm out from it, a hook at
       its end, and the chain down from the hook -- what holds a lantern off
       the side of a tower, so the hang reads. */
    const double af = 0.45 + 0.55 * m_ambient;
    const QColor metal(qRound(165 * af), qRound(165 * af), qRound(172 * af));
    for (const Hanger *h : hangers)
    {
        const QVector3D fastened = h->fastened(), end = h->armEnd(), hook = h->hook();
        const QVector3D clampA = fastened + QVector3D(0.0f, 0.0f, 0.05f);
        const QVector3D clampB = fastened - QVector3D(0.0f, 0.0f, 0.05f);
        emitLine(w2s(clampA), w2s(clampB), viewDepth(clampA), viewDepth(clampB), metal, 4.0, p);
        if (h->arm() > 0.0f)
            emitLine(w2s(fastened), w2s(end), viewDepth(fastened), viewDepth(end), metal, 3.0, p);
        if (h->drop() > 0.0f)
        {
            // A chain: short links, not a rod.
            const int links = qMax(2, int(h->drop() / 0.04f));
            for (int i = 0; i < links; i += 2)
            {
                const QVector3D a = end + (hook - end) * float(double(i) / links);
                const QVector3D b = end + (hook - end) * float(double(i + 1) / links);
                emitLine(w2s(a), w2s(b), viewDepth(a), viewDepth(b), metal.darker(110), 1.4, p);
            }
        }
    }
}

StructureStudioView::PropPaint StructureStudioView::platformPaint(const StagePlatform *pl, bool warned)
{
    PropPaint out;
    out.fill = pl != nullptr ? pl->finish() : StagePlatform::defaultFinish();
    // A black deck's own lighter shade is lost on the dark canvas: a grey edge.
    out.edge = out.fill.lightness() < 70 ? QColor(96, 98, 106) : out.fill.lighter(165);
    if (warned)
    {
        out.outline = true;
        out.edge = QColor(0xd0, 0x8a, 0x1c);
    }
    return out;
}

StructureStudioView::PropPaint StructureStudioView::sceneryPaint(const Scenery *sc, bool warned)
{
    PropPaint out;
    out.fill = sc == nullptr ? QColor(Qt::black)
             : sc->color().isValid() ? sc->color() : Scenery::defaultColor(sc->kind());
    out.edge = out.fill.darker(118);
    if (warned)
    {
        out.outline = true;
        out.edge = QColor(0xd0, 0x8a, 0x1c);
    }
    return out;
}

bool StructureStudioView::sceneryWarned(quint32 id) const
{
    if (m_doc == nullptr || m_doc->showReview() == nullptr)
        return false;
    const QString key = QStringLiteral("scenery:%1").arg(id);
    for (const ReviewFinding &f : m_doc->showReview()->lastResult().findings)
        if (f.isOpen() && f.targets.contains(key))
            return true;
    return false;
}

void StructureStudioView::drawOneStructure(QPainter &p, Kind kind, quint32 id) const
{
    drawHangersOn(p, kind, id);
    MonitorProperties *props = m_doc->monitorProperties();
    /* A selected/dragged bar reads distinctly from an ordinary truss chord --
     * otherwise clicking one gave no feedback at all that anything had
     * happened ("when I select it .. it doesn't hilight"). Amber matches the
     * rest of this view's "something is selected/active" colour (aim traces,
     * the cursor readout), not any fixture's own colour, so it can never be
     * mistaken for the bar's actual gel. */
    const bool barSelected = (kind == TrussKind)
                            && (id == m_selectedBarId || id == m_dragBarId);
    const QColor steel = roomInk(barSelected ? QColor(255, 190, 60) : QColor(150, 154, 165));
    const QColor plate(120, 126, 140);

    // A clear steel base plate on the floor: a filled disc in Top, a low solid
    // slab (with end ticks) sitting on the floor line in the elevations.
    auto drawFloorPlate = [&](float cx, float cy, float radiusM) {
        p.setPen(QPen(plate.darker(130), 1.4));
        p.setBrush(QColor(96, 100, 114, 200));
        if (m_plane == Top)
        {
            p.drawEllipse(w2s(QVector3D(cx, cy, 0)), radiusM * m_scale, radiusM * m_scale);
        }
        else
        {
            const QPointF l = w2s(QVector3D(cx - radiusM, cy - radiusM, 0));
            const QPointF r = w2s(QVector3D(cx + radiusM, cy + radiusM, 0));
            const double y0 = l.y();
            const double th = 5.0;   // slab thickness in px
            // normalized(): in Back the -X end is on the right.
            p.drawRect(QRectF(QPointF(l.x(), y0 - th), QPointF(r.x(), y0)).normalized());
            p.setPen(QPen(plate.darker(150), 1.4));   // end ticks (feet)
            p.drawLine(l.x(), y0 - th, l.x(), y0 + 3);
            p.drawLine(r.x(), y0 - th, r.x(), y0 + 3);
        }
    };

    if (kind == StandKind)
    {
        Stand *s = props->stand(id);
        if (s == nullptr) return;
        drawFloorPlate(s->originX(), s->originY(), s->baseRadius());
        const float br = s->baseRadius();
        // Tripod LEGS so the stand reads as a stand. In an elevation two legs
        // splay from a collar (~⅓ up) to the floor edges; in Top the three feet.
        p.setPen(QPen(steel.darker(110), 1.6));
        if (m_plane == Top)
        {
            const QPointF c = w2s(QVector3D(s->originX(), s->originY(), 0));
            for (int i = 0; i < 3; ++i)
            {
                const double a = M_PI / 2.0 + i * (2.0 * M_PI / 3.0);
                p.drawLine(c, c + QPointF(qCos(a) * br * m_scale, qSin(a) * br * m_scale));
            }
        }
        else
        {
            const QVector3D collar(s->originX(), s->originY(), s->height() * 0.35f);
            p.drawLine(w2s(collar), w2s(QVector3D(s->originX() - br, s->originY() - br, 0)));
            p.drawLine(w2s(collar), w2s(QVector3D(s->originX() + br, s->originY() + br, 0)));
        }
        // The post from floor to top.
        p.setPen(QPen(steel, 2.5));
        p.drawLine(w2s(QVector3D(s->originX(), s->originY(), 0)), w2s(s->topPos()));
        // Booms/bars on it — draw a grab handle at each boom TOP (drag = resize
        // the hangable length), only while it can be dragged.
        foreach (const Pipe *pipe, standPipes(id))
        {
            drawPipe(p, pipe);
            if (pipe->isVertical() && !boomResizeLocked(pipe))
            {
                const QPointF top = w2s(pipe->positionAt(pipe->length()));
                p.setPen(QPen(roomInk(QColor(0, 190, 255)), 1.4));
                p.setBrush(roomInk(QColor(0, 190, 255, 160)));
                p.drawEllipse(top, 4.0, 4.0);
            }
        }
    }
    else if (kind == TowerKind)
    {
        Tower *t = props->tower(id);
        if (t == nullptr) return;
        float x0 = t->originX(), y0 = t->originY();
        float x1 = x0 + t->width(), y1 = y0 + t->depth();
        const float h = t->height();
        const QList<QPointF> tc = t->corners();     // turned, round from x0y0
        p.setPen(QPen(steel, 1.8));
        p.setBrush(QColor(90, 100, 120, 60));
        if (m_plane == Angled)
        {
            // A real box, so the tower keeps its footprint as the camera swings
            // instead of turning to face the viewer.
            /* A box-truss tower, drawn as one: the bottom face is the A end
               and the top face the B end, indices already matching. */
            QVector3D c[8];
            boxCorners(c, x0, y0, 0.0f, x1, y1, h);
            turnCorners(c, t);
            const QVector3D endA[4] = { c[0], c[1], c[2], c[3] };
            const QVector3D endB[4] = { c[4], c[5], c[6], c[7] };
            drawLattice(p, endA, endB, steel, qMax(1, int(h / qMax(0.3f, t->width()))));
            // Shelves read as lines across the front face.
            for (int i = 0; i < t->shelfCount(); ++i)
            {
                const float z = t->shelfHeight(i);
                const QVector3D sa = turned(t, x0, y1, z), sb = turned(t, x1, y1, z);
                emitLine(w2s(sa), w2s(sb), viewDepth(sa), viewDepth(sb),
                         steel.lighter(140), 1.6, p);
            }
        }
        else if (m_plane == Top)
        {
            QPolygonF plan;
            foreach (const QPointF &q, tc)
                plan << w2s(QVector3D(float(q.x()), float(q.y()), 0));
            p.drawPolygon(plan);
            if (t->hasFaces())
            {
                // Its faced sides, as thick edges in the panels' colour.
                QColor fc = roomInk(t->facesColour());
                if (fc.lightness() < 60)
                    fc = fc.lighter(260);           // a black facade, still seen on the dark plan
                p.setPen(QPen(fc, 4.0, Qt::SolidLine, Qt::FlatCap));
                const QPointF fl = plan.at(3), fr = plan.at(2);
                const QPointF bl = plan.at(0), br = plan.at(1);
                if (t->facesSides() & Tower::FrontSide) p.drawLine(fl, fr);
                if (t->facesSides() & Tower::BackSide)  p.drawLine(bl, br);
                if (t->facesSides() & Tower::LeftSide)  p.drawLine(fr, br);
                if (t->facesSides() & Tower::RightSide) p.drawLine(fl, bl);
                p.setPen(QPen(steel, 1.8));
            }
        }
        else
        {
            // Box outline in elevation, plus a horizontal line per shelf — each
            // labelled with its number and height so a fixture dragged onto one
            // (see dragFixtureTo()'s "snap to nearest shelf by height") can
            // actually be identified rather than just seen as an unlabelled line.
            if (t->isRotated())
            {
                // Seen flat, a turned tower is as wide as its corners reach.
                x0 = y0 = 1e9f;
                x1 = y1 = -1e9f;
                foreach (const QPointF &q, tc)
                {
                    x0 = qMin(x0, float(q.x())); x1 = qMax(x1, float(q.x()));
                    y0 = qMin(y0, float(q.y())); y1 = qMax(y1, float(q.y()));
                }
            }
            const QPointF a = w2s(QVector3D(x0, y0, 0));
            const QPointF b = w2s(QVector3D(x1, y1, h));
            p.drawRect(QRectF(a, b).normalized());
            /* Its faces, seen flat: the stretch they cover filled -- the print
               when there is one -- so the shelves and lines still read over it. */
            const int facing = (m_plane == Front) ? int(m_fromBehind ? Tower::BackSide
                                                                     : Tower::FrontSide)
                             : int(Tower::LeftSide | Tower::RightSide);
            if (t->hasFaces() && (t->facesSides() & facing))
            {
                const QRectF band = QRectF(w2s(QVector3D(x0, y0, t->facesFrom())),
                                           w2s(QVector3D(x1, y1, t->facesTo()))).normalized();
                const QImage pattern = patternImage(t->facesPattern());
                p.fillRect(band, roomInk(t->facesColour()));
                if (!pattern.isNull())
                {
                    p.save();
                    p.setOpacity(t->facesPatternOpacity());
                    p.drawImage(band, pattern);
                    p.restore();
                }
            }
            p.setPen(QPen(steel.lighter(140), 2.0));
            p.setFont(QFont("Arial", 8));
            const QFontMetricsF fm(p.font());
            for (int i = 0; i < t->shelfCount(); ++i)
            {
                const float z = t->shelfHeight(i);
                const QPointF sA = w2s(QVector3D(x0, y0, z));
                const QPointF sB = w2s(QVector3D(x1, y1, z));
                p.setPen(QPen(steel.lighter(140), 2.0));
                p.drawLine(sA, sB);
                /* On the LEFT of the tower, right-aligned against it: the
                   fixtures on a shelf are named on the right, and the two
                   used to print over each other ("text stomping on each
                   other .. shelf info on left and light info on right"). */
                p.setPen(steel.lighter(170));
                const QString label = shelfLabel(i, z);
                const double leftX = qMin(sA.x(), sB.x());
                p.drawText(QPointF(leftX - 6 - fm.horizontalAdvance(label), sA.y() - 3), label);
            }
        }
    }
    else if (kind == TrussKind)
    {
        Truss *t = props->truss(id);
        if (t == nullptr) return;
        // Base plate FIRST (under the truss) so a floor-standing vertical truss
        // reads clearly; the truss body draws on top.
        if (t->type() == Truss::Vertical && t->origin().z() <= 0.05f)
            drawFloorPlate(t->origin().x(), t->origin().y(), qMax(t->width(), 0.3f));

        if (m_plane == Angled)
        {
            /* An ORIENTED box along the run. The flat-view code below takes the
               perpendicular in SCREEN space, which is a billboard: the truss
               would keep its face turned to the viewer however the camera
               swung, so it always looked flat. Build the cross-section from
               world axes instead and it foreshortens like the solid it is. */
            const QVector3D A = t->origin();
            const QVector3D B = t->positionAt(t->length());
            QVector3D L = B - A;
            if (L.length() > 1e-6f)
            {
                L.normalize();
                // Cross-section axes: for a vertical run the section lies in
                // X/Y; otherwise it is the horizontal normal and straight up.
                QVector3D C, U;
                if (t->type() == Truss::Vertical)
                {
                    C = QVector3D(1, 0, 0);
                    U = QVector3D(0, 1, 0);
                }
                else
                {
                    const QPointF d = t->direction();
                    const double dl = std::hypot(d.x(), d.y());
                    C = (dl > 1e-9) ? QVector3D(float(-d.y() / dl), float(d.x() / dl), 0.0f)
                                    : QVector3D(0, 1, 0);
                    U = QVector3D(0, 0, 1);
                }
                const float hw = qMax(0.05f, t->width()) * 0.5f;
                const QVector3D c1 = C * hw, u1 = U * hw;
                QVector3D corner[8];
                corner[0] = A - c1 - u1; corner[1] = B - c1 - u1;
                corner[2] = B + c1 - u1; corner[3] = A + c1 - u1;
                corner[4] = A - c1 + u1; corner[5] = B - c1 + u1;
                corner[6] = B + c1 + u1; corner[7] = A + c1 + u1;
                /* Open lattice: chords and bracing, nothing filled. The two
                   end frames are (0,3,7,4) at A and (1,2,6,5) at B, in matching
                   order so chord i runs a[i] -> b[i]. */
                const QVector3D endA[4] = { corner[0], corner[3], corner[7], corner[4] };
                const QVector3D endB[4] = { corner[1], corner[2], corner[6], corner[5] };
                const int bays = qMax(1, int(t->length() / qMax(0.35f, t->width() * 2.0f)));
                drawLattice(p, endA, endB, steel, bays);
            }
            /* A bar hung on this truss is a child Truss (its own world origin
               already derived by recomputeChildTrusses()), never drawn before
               now -- present in the "Fixtures and bars" list, selectable there,
               reachable via double-click, but invisible on the very canvas that
               list sits beside, with nothing to click, drag, or even see where
               it actually sits ("still not visible .. how do you keep missing
               this"). Safe to draw right here in Angled: everything in this
               branch is deferred into m_ops for a real depth-sorted flush (see
               drawRigDepthSorted()), so draw ORDER doesn't decide what is in
               front of what -- real depth does. Flat planes are different; see
               paintEvent(), which calls drawChildBars() itself, separately,
               after fixtures. */
            drawChildBars(p, id);
            return;
        }

        const QPointF a = w2s(t->origin());
        const QPointF b = w2s(t->positionAt(t->length()));
        const double wpx = qMax(6.0, double(t->width()) * m_scale);
        const QLineF axis(a, b);

        /* Its sock, in a flat view: a band of fabric over the stretch it
           covers, glowing where the bars inside are lit. Drawn first, under
           the lattice lines, so the truss still reads through it. */
        if (t->hasSock() && axis.length() >= 4.0 && t->sockTo() - t->sockFrom() >= 0.01f)
        {
            const float from = t->sockFrom(), to = t->sockTo();
            const int segments = qBound(1, int((to - from) / 0.2f + 0.5f), 200);
            const QVector<QVector3D> glow = sockGlow(t, segments);
            const QColor fabric = roomInk(t->sockColour());     // the light on it is glow
            const QPointF dir = (b - a) / axis.length();
            const QPointF off = QPointF(-dir.y(), dir.x()) * (wpx / 2.0 + 1.0);
            p.setPen(Qt::NoPen);
            for (int k = 0; k < segments; ++k)
            {
                const QPointF s0 = w2s(t->positionAt(from + (to - from) * k / segments));
                const QPointF s1 = w2s(t->positionAt(from + (to - from) * (k + 1) / segments));
                const QVector3D g = glow.at(k);
                const double lit = qMin(1.0, double(qMax(g.x(), qMax(g.y(), g.z()))) * 1.5);
                const double room = 0.55 * (1.0 - 0.8 * lit);
                QColor c = QColor::fromRgbF(float(qMin(1.0, fabric.redF() * room + g.x())),
                                            float(qMin(1.0, fabric.greenF() * room + g.y())),
                                            float(qMin(1.0, fabric.blueF() * room + g.z())));
                c.setAlpha(210);
                p.setBrush(c);
                QPolygonF band;
                band << s0 + off << s1 + off << s1 - off << s0 - off;
                p.drawPolygon(band);
            }
        }

        if (axis.length() < 4.0)
        {
            // The run points INTO the screen (a vertical truss seen from Top):
            // draw the box-truss cross-section — a square with an X.
            const double h = wpx / 2.0;
            p.setPen(QPen(steel, 1.6));
            p.setBrush(QColor(150, 154, 165, 45));
            p.drawRect(QRectF(a.x() - h, a.y() - h, wpx, wpx));
            p.drawLine(a.x() - h, a.y() - h, a.x() + h, a.y() + h);
            p.drawLine(a.x() + h, a.y() - h, a.x() - h, a.y() + h);
        }
        else
        {
            // A real truss: two chords + diagonal webbing between them.
            const QPointF dir = (b - a) / axis.length();
            const QPointF perp(-dir.y(), dir.x());
            const QPointF off = perp * (wpx / 2.0);
            const QPointF a1 = a + off, a2 = a - off, b1 = b + off, b2 = b - off;
            p.setPen(QPen(steel, 1.6));
            p.setBrush(QColor(150, 154, 165, 30));
            QPolygonF poly; poly << a1 << b1 << b2 << a2; p.drawPolygon(poly);
            p.setPen(QPen(steel.darker(110), 1.0));   // Warren webbing
            const int n = qMax(1, int(axis.length() / qMax(10.0, wpx)));
            for (int i = 0; i < n; ++i)
            {
                const QPointF p0 = a + (b - a) * (double(i) / n);
                const QPointF p1 = a + (b - a) * (double(i + 1) / n);
                if (i % 2 == 0) p.drawLine(p0 + off, p1 - off);
                else            p.drawLine(p0 - off, p1 + off);
            }
        }
        /* Bars hung on this truss are NOT drawn here. A flat plane is plain
           painter's-algorithm (see paintEvent()): whatever paints later sits
           in front. drawStructure() -- which is what calls drawOneStructure(),
           and therefore this whole function -- runs BEFORE drawFixtures(), so
           a bar drawn at this point would always end up hidden behind any
           fixture whose icon happened to overlap it on screen ("truss visible
           .. but behind fixtures that are in the truss .. that shouldn't be
           the case"). paintEvent() calls drawChildBars() itself, separately,
           AFTER fixtures, so a bar reads on top the way something you are
           meant to click and drag has to. */
    }
    else if (kind == PlatformKind)
    {
        StagePlatform *pl = props->platform(id);
        if (pl == nullptr) return;
        const float x0 = pl->originX(), y0 = pl->originY();
        const float x1 = x0 + pl->width(), y1 = y0 + pl->depth(), h = pl->height();
        /* Its real paint (finish(): stage black unless set), not the plot's
           colour that tells decks apart on the plan -- "on the rig .. they
           should be their correct color (black for risers)". */
        const PropPaint paint = platformPaint(pl);
        /* The flat views paint it as it is, not in the room's light as the
           45° faces are: below Dim its colour drains (roomInk()). */
        QColor pc = (m_plane == Angled) ? paint.fill : roomInk(paint.fill);
        /* Solid. These were alpha 70, so decks read as panes of glass: stacked
           steps showed through each other and you could see the floor through a
           riser. Fixtures are painted after the structures, so they still show
           on top of the deck they sit on. */
        QColor fill = pc; fill.setAlpha(235);
        // Crisp edge: a dark halo under a bright outline so the outline reads on
        // the dark canvas AND where platforms overlap (stacked steps).
        const QColor halo = pc.darker(230);
        const QColor edge = (m_plane == Angled) ? paint.edge : roomInk(paint.edge);
        // Two-pass outline helper (halo first, bright edge on top).
        auto outline = [&](const QRectF &r) {
            p.setBrush(fill);
            p.setPen(QPen(halo, 3.2));
            p.drawRect(r);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(edge, 1.6));
            p.drawRect(r);
        };
        if (m_plane == Angled)
        {
            /* A deck is a solid box, not a pane -- project its real corners.
               Unless its TOP is clear or open: then you have to be able to see
               (and light) through it, because that is the entire reason for
               rigging fixtures inside a step. */
            const float b0 = props->platformBaseZ(id);
            const int topAlpha = (pl->topMaterial() == StagePlatform::SolidTop) ? 255
                               : (pl->topMaterial() == StagePlatform::ClearTop) ? 70 : 0;
            // Its edges in the room's light, as its faces are (roomEdge()).
            const QColor litEdge = roomEdge(edge);
            if (pl->hasRoundedFront())
            {
                /* A rounded front: the deck's outline stood up into its sides,
                   shaded by which way each faces, with the top over them. */
                QScopedValueRollback<bool> pickable(emitPickable(), true);
                const QList<QPointF> fp = pl->footprint(32);
                const float top = b0 + pl->height();
                const double af = 0.18 + 0.82 * m_ambient;
                auto lit = [af](QColor c) {
                    return QColor(qRound(c.red() * af), qRound(c.green() * af), qRound(c.blue() * af), c.alpha());
                };
                for (int i = 0; i < fp.size(); ++i)
                {
                    const QPointF a = fp.at(i), b = fp.at((i + 1) % fp.size());
                    const QVector3D c[4] = { QVector3D(float(a.x()), float(a.y()), b0),
                                             QVector3D(float(b.x()), float(b.y()), b0),
                                             QVector3D(float(b.x()), float(b.y()), top),
                                             QVector3D(float(a.x()), float(a.y()), top) };
                    // Outward is to the right of the way round (clockwise on the plan).
                    const double nx = b.y() - a.y(), ny = -(b.x() - a.x());
                    const double len = qSqrt(nx * nx + ny * ny);
                    const double facing = (len > 0.0) ? (0.5 * nx + 0.8 * ny) / len : 0.0;
                    // 95% facing the house down to 45% facing away, as a box's faces are.
                    const double pct = 70.0 + 25.0 * qBound(-1.0, facing, 1.0);
                    const QColor side = lit(pc.darker(qRound(10000.0 / pct)));
                    QPolygonF poly;
                    QVector<double> vz;
                    double d = 0.0;
                    for (const QVector3D &w : c)
                    {
                        poly << w2s(w);
                        vz << viewDepth(w);
                        d += vz.last();
                    }
                    emitPoly(poly, d / 4.0, side, litEdge, 1.1, p, vz);
                }
                if (topAlpha > 0)
                {
                    QColor deck = pc.lighter(118);
                    deck.setAlpha(topAlpha);
                    QPolygonF poly;
                    QVector<double> vz;
                    double d = 0.0;
                    for (const QPointF &q : fp)
                    {
                        const QVector3D w(float(q.x()), float(q.y()), top);
                        poly << w2s(w);
                        vz << viewDepth(w);
                        d += vz.last();
                    }
                    emitPoly(poly, d / fp.size(), lit(deck), litEdge, 1.1, p, vz);
                }
            }
            else
            // A flight of steps is a box per step; a platform is one.
            foreach (const StagePlatform::Block &bk, pl->blocks())
            {
                QVector3D c[8];
                boxCorners(c, bk.x0, bk.y0, b0, bk.x1, bk.y1, b0 + bk.height);
                turnCorners(c, pl);
                drawSolidBox(p, c, pc, litEdge, topAlpha);
            }
        }
        else if (pl->isPropBox())
        {
            /* A Box, flat: its top is clear -- from above, only a faint tint
               over what is inside it; side on, a thin dashed line over solid
               sides -- and its front, where its LEDs go, is marked: a heavy
               edge, or the word FRONT when it faces this view. */
            const float b0 = (m_plane == Top) ? 0.0f : props->platformBaseZ(id);
            const float top = b0 + h;
            const QList<QPointF> fp = pl->footprint(4);
            const double rr = qDegreesToRadians(double(pl->rotation()));
            const QPointF n(-qSin(rr), qCos(rr));                      // the front's way, world
            const QPointF fa = pl->toWorld(QPointF(x0, y1)), fb = pl->toWorld(QPointF(x1, y1));
            QPen frontPen(edge.lighter(130), 4.0);
            frontPen.setCapStyle(Qt::FlatCap);
            QFont lf = p.font();
            lf.setPixelSize(10);
            lf.setBold(true);
            p.setFont(lf);
            if (m_plane == Top)
            {
                QPolygonF poly;
                foreach (const QPointF &q, fp)
                    poly << w2s(QVector3D(float(q.x()), float(q.y()), 0));
                QColor glass = pc.lighter(160);
                glass.setAlpha(45);
                p.setBrush(glass);
                p.setPen(QPen(halo, 3.2));
                p.drawPolygon(poly);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(edge, 1.6));
                p.drawPolygon(poly);
                p.setPen(frontPen);
                p.drawLine(w2s(QVector3D(float(fa.x()), float(fa.y()), 0)),
                           w2s(QVector3D(float(fb.x()), float(fb.y()), 0)));
                const QPointF mid = (fa + fb) / 2.0 - n * (double(pl->depth()) * 0.18);
                p.setPen(edge.lighter(150));
                const QPointF at = w2s(QVector3D(float(mid.x()), float(mid.y()), 0));
                p.drawText(QRectF(at.x() - 30, at.y() - 7, 60, 14), Qt::AlignCenter, tr("FRONT"));
            }
            else
            {
                float ax = 1e9f, ay = 1e9f, bx = -1e9f, by = -1e9f;
                foreach (const QPointF &q, fp)
                {
                    ax = qMin(ax, float(q.x())); bx = qMax(bx, float(q.x()));
                    ay = qMin(ay, float(q.y())); by = qMax(by, float(q.y()));
                }
                const QRectF r = QRectF(w2s(QVector3D(ax, ay, b0)), w2s(QVector3D(bx, by, top))).normalized();
                // Solid sides; a thin dashed line for the clear top.
                p.setBrush(fill);
                p.setPen(QPen(halo, 3.2));
                p.drawRect(r);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(edge, 1.6));
                p.drawLine(r.topLeft(), r.bottomLeft());
                p.drawLine(r.bottomLeft(), r.bottomRight());
                p.drawLine(r.bottomRight(), r.topRight());
                p.setPen(QPen(edge.lighter(150), 1.0, Qt::DashLine));
                p.drawLine(r.topLeft(), r.topRight());
                // Toward the viewer: +Y in Front, -Y in Back, -X in Side.
                const double toViewer = (m_plane == Side) ? -n.x() : m_fromBehind ? -n.y() : n.y();
                const QPointF c = pl->centre();
                const double sx = w2s(QVector3D(float(c.x() + n.x()), float(c.y() + n.y()), b0)).x()
                                - w2s(QVector3D(float(c.x()), float(c.y()), b0)).x();
                p.setPen(frontPen);
                if (toViewer > 0.7071)
                {
                    p.drawRect(r.adjusted(3, 3, -3, -3));
                    p.setPen(edge.lighter(150));
                    p.drawText(r, Qt::AlignCenter, tr("FRONT"));
                }
                else if (toViewer > -0.7071)
                {
                    const double ex = sx > 0 ? r.right() : r.left();
                    p.drawLine(QPointF(ex, r.top()), QPointF(ex, r.bottom()));
                    p.setPen(edge.lighter(150));
                    p.drawText(QRectF(sx > 0 ? r.right() - 16 : r.left() + 2, r.top() + 2, 14, 14),
                               Qt::AlignCenter, tr("F"));
                }
            }
        }
        else if (pl->isSteps())
        {
            /* Steps, flat: every step from the base to its tread, tallest
               first. Seen from the side that IS the staircase profile; seen
               face-on the lower ones draw over the taller, leaving a line at
               each tread; in plan they are the treads. */
            const float b0 = (m_plane == Top) ? 0.0f : props->platformBaseZ(id);
            QList<StagePlatform::Block> bl = pl->blocks();
            std::sort(bl.begin(), bl.end(), [](const StagePlatform::Block &a,
                                               const StagePlatform::Block &b) {
                return a.height > b.height;
            });
            foreach (const StagePlatform::Block &bk, bl)
            {
                const QList<QPointF> cn = pl->corners(bk);
                if (m_plane == Top)
                {
                    // Each tread, turned with the flight.
                    QPolygonF poly;
                    foreach (const QPointF &q, cn)
                        poly << w2s(QVector3D(float(q.x()), float(q.y()), b0));
                    p.setBrush(fill);
                    p.setPen(QPen(halo, 3.2));
                    p.drawPolygon(poly);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(edge, 1.6));
                    p.drawPolygon(poly);
                    continue;
                }
                float ax = 1e9f, ay = 1e9f, bx = -1e9f, by = -1e9f;
                foreach (const QPointF &q, cn)
                {
                    ax = qMin(ax, float(q.x())); bx = qMax(bx, float(q.x()));
                    ay = qMin(ay, float(q.y())); by = qMax(by, float(q.y()));
                }
                outline(QRectF(w2s(QVector3D(ax, ay, b0)), w2s(QVector3D(bx, by, b0 + bk.height)))
                            .normalized());
            }
        }
        else if (m_plane == Top && (pl->hasRoundedFront() || pl->isRotated()))
        {
            QPolygonF poly;
            foreach (const QPointF &q, pl->footprint(32))
                poly << w2s(QVector3D(float(q.x()), float(q.y()), 0));
            p.setBrush(fill);
            p.setPen(QPen(halo, 3.2));
            p.drawPolygon(poly);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(edge, 1.6));
            p.drawPolygon(poly);
        }
        else if (m_plane == Top)
        {
            outline(QRectF(w2s(QVector3D(x0, y0, 0)), w2s(QVector3D(x1, y1, 0))).normalized());
        }
        else
        {
            // Riser box silhouette from its BASE (which may sit on a lower
            // platform, not the floor) up to its deck top (base + own thickness).
            // Turned, it is as wide as its outline reaches.
            float ax = x0, ay = y0, bx = x1, by = y1;
            if (pl->isRotated())
            {
                ax = ay = 1e9f;
                bx = by = -1e9f;
                foreach (const QPointF &q, pl->footprint(16))
                {
                    ax = qMin(ax, float(q.x())); bx = qMax(bx, float(q.x()));
                    ay = qMin(ay, float(q.y())); by = qMax(by, float(q.y()));
                }
            }
            const float b0  = props->platformBaseZ(id);
            const float top = b0 + h;
            const QPointF a = w2s(QVector3D(ax, ay, b0));
            const QPointF b = w2s(QVector3D(bx, by, top));
            outline(QRectF(a, b).normalized());
            p.setPen(QPen(edge.lighter(115), 1.8));   // deck line (bright, on top)
            p.drawLine(w2s(QVector3D(ax, ay, top)), w2s(QVector3D(bx, by, top)));
        }
    }
    else if (kind == SceneryKind)
    {
        /* The cloth, as a strip of panels so a bowed cyc curves and each
           panel sorts at its own depths. Lit by the room like any scenery --
           the light the rig throws on it arrives as pools on top. A wall has
           two faces, a top and its ends; a drape hangs in folds; a scrim is
           seen through. */
        Scenery *sc = props->scenery(id);
        if (sc == nullptr) return;
        const PropPaint paint = sceneryPaint(sc, sceneryWarned(sc->id()));
        QColor cloth = paint.fill;
        const double af = 0.18 + 0.82 * m_ambient;
        cloth = QColor(qRound(cloth.red() * af), qRound(cloth.green() * af), qRound(cloth.blue() * af));
        if (sc->isSeeThrough())
            cloth.setAlpha(70);
        // A warning is the outline, the cloth keeps its colour.
        // A Show Review warning is a status mark: its amber stays in a Blackout.
        const QColor seam = paint.outline ? paint.edge : sc->isSeeThrough() ? QColor() : cloth.darker(118);
        const double seamWidth = paint.outline ? 1.8 : 0.6;
        const bool folds = sc->isCloth() && sc->kind() != Scenery::Cyclorama && !sc->isSeeThrough();
        const double half = double(sc->thickness()) / 2.0;
        // About how long the line is, for how finely folds are drawn.
        double lineLen = 0.0;
        for (int i = 0; i < 32; ++i)
            lineLen += double((sc->pointAt(-1.0 + 2.0 * (i + 1) / 32, 0) - sc->pointAt(-1.0 + 2.0 * i / 32, 0)).length());

        auto quad = [&](const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d,
                        const QColor &fill) {
            QPolygonF poly;
            QVector<double> vz;
            double dsum = 0.0;
            for (const QVector3D &w : { a, b, c, d })
            {
                poly << w2s(w);
                vz << viewDepth(w);
                dsum += vz.last();
            }
            emitPoly(poly, dsum / 4.0, fill, seam, seamWidth, p, vz);
        };
        const QList<Scenery::Piece> pieces = sc->pieces(drapePose(sc));
        // Q350: held on stage while a cue is picked: what is drawn is the cue.
        if (m_liveValues && sc->isDriven() && m_doc->outputRuleKeeper() != nullptr
            && m_doc->outputRuleKeeper()->heldForEdit(sc->driverFixture()))
        {
            const QVector3D top = sc->pointAt(0.0, sc->bottom() + sc->height(), 0.0);
            emitLabel(w2s(top) + QPointF(-40.0, -4.0), viewDepth(top) - 0.01,
                      m_doc->outputRuleKeeper()->deskMovesMachine(sc->driverFixture()) ? tr("set on Simple Desk")
                                                                                      : tr("held while editing"),
                      QColor(255, 196, 80), p);
        }
        const bool gathered = sc->hasState() && (pieces.size() > 1);
        foreach (const Scenery::Piece &pc, pieces)
        {
            const QPair<double, double> sp(pc.u0, pc.u1);
            const float lo = pc.z0, hi = pc.z1;
            int n = qMax(1, int(qCeil(sc->segments() * (sp.second - sp.first) / 2.0)));
            if (folds)
            {
                // A fold every 30 cm of cloth -- tighter where it is gathered up.
                const double len = lineLen * (sp.second - sp.first) / 2.0;
                n = qMax(n, int(qCeil(len / (gathered ? 0.08 : 0.3))));
            }
            const QList<double> faces = (half > 0.0) ? QList<double>{ -half, half } : QList<double>{ 0.0 };
            for (int i = 0; i < n; ++i)
            {
                const double u0 = sp.first + (sp.second - sp.first) * i / n;
                const double u1 = sp.first + (sp.second - sp.first) * (i + 1) / n;
                const QColor fill = (folds && (i % 2)) ? cloth.darker(135) : cloth;
                foreach (double off, faces)
                    quad(sc->pointAt(u0, lo, off), sc->pointAt(u1, lo, off),
                         sc->pointAt(u1, hi, off), sc->pointAt(u0, hi, off), fill);
                if (half > 0.0)     // its top
                    quad(sc->pointAt(u0, hi, -half), sc->pointAt(u1, hi, -half),
                         sc->pointAt(u1, hi, half), sc->pointAt(u0, hi, half), cloth.lighter(112));
                if (half > 0.0 && lo > sc->bottom() + 1e-4f)     // a header's underside
                    quad(sc->pointAt(u0, lo, -half), sc->pointAt(u1, lo, -half),
                         sc->pointAt(u1, lo, half), sc->pointAt(u0, lo, half), cloth.darker(140));
            }
            if (half > 0.0)         // its ends
                for (double u : { sp.first, sp.second })
                    quad(sc->pointAt(u, lo, -half), sc->pointAt(u, lo, half),
                         sc->pointAt(u, hi, half), sc->pointAt(u, hi, -half), cloth.darker(110));
        }
    }
    else if (kind == PipeKind)
    {
        Pipe *pipe = props->pipe(id);
        if (pipe == nullptr) return;
        // The stand post underneath, if this pipe stands on one.
        if (pipe->isStandMounted())
            if (Stand *s = props->stand(pipe->standId()))
            {
                drawFloorPlate(s->originX(), s->originY(), s->baseRadius());
                p.setPen(QPen(steel, 2.0));
                p.drawLine(w2s(QVector3D(s->originX(), s->originY(), 0)), w2s(s->topPos()));
            }
        drawPipe(p, pipe);
        foreach (Pipe *cb, props->pipes())      // crossbars on this pipe
            if (cb->isBarOnPipe() && cb->parentPipeId() == id)
                drawPipe(p, cb);
    }
    else if (kind == GroupKind)
    {
        // A studio frame group: mark its local-frame origin (fixtures draw on top).
        const QPointF o = w2s(props->group(id).origin);
        p.setPen(QPen(roomInk(QColor(120, 160, 200, 160)), 1.0, Qt::DashLine));
        p.drawLine(o - QPointF(9, 0), o + QPointF(9, 0));
        p.drawLine(o - QPointF(0, 9), o + QPointF(0, 9));
    }
}

double StructureStudioView::fixtureLenM(quint32 fid) const
{
    // Real physical length (metres): declared physical width, else 0.3 m — NOT a
    // per-head guess (a 64-cell tape isn't 3 m long). Matches the old Face editor.
    Fixture *fx = m_doc->fixture(fid);
    if (fx != nullptr)
    {
        const QLCFixtureMode *mode = fx->fixtureMode();
        if (mode != nullptr && mode->physical().width() > 0)
            return mode->physical().width() / 1000.0;
    }
    return 0.3;
}

QVector3D StructureStudioView::fixtureAxisLocal(const FixtureRigProps &rp) const
{
    return RigHeads::axis(rp);
}

void StructureStudioView::fixtureFrame(const FixtureRigProps &rp,
                                       QVector3D &L, QVector3D &N, QVector3D &H) const
{
    // Shared with the engine, so an effect's grid is laid out on the same
    // faces this view paints (RigHeads).
    RigHeads::frame(rp, L, N, H);
}

QVector3D StructureStudioView::fixtureBodyUp(const FixtureRigProps &rp) const
{
    /* fixtureFrame()'s H is an AXIS. Its sign is an accident of the cross
       product: for the default front-facing plane with a fixture running along
       X it comes out (0,0,-1), pointing at the floor. A box does not care --
       it is symmetric about H either way -- but a moving head is base at one
       end and lens at the other, so the whole rig drew its movers assembled
       upside down, base in the air and head slung underneath, whatever they
       were actually rigged as. The elevations never had this: they take the
       same question to mountingType and get a real answer.
     *
       So: ask mountingType here too, and only flip a sign. Hung means the body
       hangs below what holds it; anything else means it stands on it. A
       side-arm clamp has no up or down of its own and reads as standing, which
       is what it did before and is the better of the two guesses. When H is
       horizontal there is nothing to choose and the frame is left alone. */
    QVector3D L, N, H;
    fixtureFrame(rp, L, N, H);

    /* A mover's base sits flat on the face it is mounted to.
     *
       fixtureFrame() describes a fixture lying IN a plane: for a top face
       (studioMount 0) the length runs across the deck, the depth N points up,
       and H -- the only axis left -- lies flat. That is right for a bar or a
       pixel strip laid in a step, and it is what H means here. But a moving
       head is not laid in its face, it is stood on it: taking the in-plane H as
       its up drew every mover on a deck lying on its side, arms out sideways
       and head poking along the floor. On a face that looks upward, up is the
       face's own normal. Front and side faces keep the in-plane answer. */
    if (qAbs(N.z()) > 0.7f && qAbs(H.z()) < 0.7f)
        H = N;

    /* You cannot hang from the top of something you are standing on.
     *
       mountingType defaults to TopHung, so a fixture dropped onto a deck and
       never given an orientation claims to be hanging. fixtureRigPosition()
       ignores that and rightly puts it on the platform TOP -- but seating the
       body along its own up axis then pushed it DOWNWARD from there, into the
       solid platform holding it up. Two fixtures out of eight in one rig looked
       right, and they were exactly the two someone had set to FloorMounted by
       hand.

       So where the mount is a surface with nothing above it, upright is the
       only answer the geometry allows and mountingType does not get a vote. A
       tower SHELF is excluded on purpose: you really can hang under one of
       those, which is why the option exists there at all. */
    const bool standsOnTop =
           rp.onDeck()
        || (rp.onRiser() && rp.riserFace == FixtureRigProps::RiserTop)
        || (rp.onTower() && rp.towerMountSide != FixtureRigProps::TowerShelf);

    const float want = (rp.mountingType == Truss::TopHung && standsOnTop == false)
                       ? -1.0f : 1.0f;
    if (H.z() * want < 0.0f)
        H = -H;
    return H;
}

QVector3D StructureStudioView::fixtureCentre(quint32 fid) const
{
    // The rule itself lives in fixturevisualtraits, so the properties dialog
    // and anything else that reports a position give the same answer.
    return fixtureWorldCentre(m_doc, fid);
}

bool StructureStudioView::hasStructuralMount(const FixtureRigProps &rp)
{
    return rp.trussId != Truss::invalidId() || rp.onPipe() || rp.onTower()
        || rp.onRiser() || rp.onDeck();
}

/* The bar's two ends: its centre, half its length either way along the axis
 * its body is drawn along (fixtureFrame(), fixtureBoxCorners()). That axis
 * is already in the world -- a studio frame's turn is in the fixture's own
 * yaw (turnPlatform() turns both) -- so a frame member's ends are NOT turned
 * by the frame again: that put the hit line, the plain bar drawing and the
 * rotate knob off the body by 2·l·sin(θ/2). */
QVector3D StructureStudioView::fixtureEndA(quint32 fid) const
{
    const FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(fid);
    const double half = qMax(0.05, fixtureLenM(fid) / 2.0);
    return fixtureCentre(fid) - fixtureAxisLocal(rp) * float(half);
}

QVector3D StructureStudioView::fixtureEndB(quint32 fid) const
{
    const FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(fid);
    const double half = qMax(0.05, fixtureLenM(fid) / 2.0);
    return fixtureCentre(fid) + fixtureAxisLocal(rp) * float(half);
}

void StructureStudioView::facePin(int mount, int &pinComp, double &pinVal, bool flip) const
{
    if (mount == 1)      pinComp = 1;    // Front → pin Y (depth)
    else if (mount == 2) pinComp = 0;    // Side  → pin X
    else                 pinComp = 2;    // Top   → pin Z (height)

    MonitorProperties *props = m_doc->monitorProperties();
    StagePlatform *pl = (m_kind == PlatformKind) ? props->platform(m_id) : nullptr;
    if (pl != nullptr)
    {
        pinVal = (pinComp == 1) ? pl->depth() : (pinComp == 2) ? pl->height() : 0.0;
        /* The Front plane faced the other way is the BACK face: the upstage
           edge. Without this a fixture put on the back of a deck went back to
           the front the first time it was dragged. */
        if (pinComp == 1 && flip)
            pinVal = 0.0;
        return;
    }
    // A bare group (no platform): pin to the members' AVERAGE on that component.
    double sum = 0.0; int n = 0;
    foreach (quint32 fid, mountedFixtures())
    {
        const QVector3D lp = props->fixtureRigProps(fid).groupLocal;
        sum += (pinComp == 0) ? lp.x() : (pinComp == 1) ? lp.y() : lp.z();
        ++n;
    }
    pinVal = n ? sum / n : 0.0;
}

QRectF StructureStudioView::towerFixtureBodyRect(quint32 fid) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    const QPointF c = w2s(fixtureCentre(fid));
    const double halfBase = qMax(6.0, fixtureLenM(fid) * 0.5 * m_scale);
    const double bodyH = halfBase * 1.4;
    const bool hung = (rp.mountingType == Truss::TopHung);
    // Base (full width) is always flush with the shelf line at c.y(); the body
    // extends away from it -- upward (smaller y) when sitting, downward when hung.
    const double top = hung ? c.y() : c.y() - bodyH;
    return QRectF(c.x() - halfBase, top, halfBase * 2.0, bodyH);
}

// ---------------------------------------------------------------------------
// Fixture visual classification -- so a moving-head mover, a PAR-style can
// and an LED bar actually look different on the canvas instead of every
// fixture drawing as the same generic bar-with-dots regardless of what it
// really is. Everything here reads data ALREADY present in every fixture
// definition (Type, per-channel Group/Colour/Preset, Physical dimensions) --
// no new fixture-def schema, so it applies retroactively to the whole
// existing library, not just fixtures someone hand-tags going forward.
// ---------------------------------------------------------------------------

// FixtureSilhouette / FixtureVisualTraits / classifyFixture() now live in
// fixturevisualtraits.{h,cpp}, shared with MonitorFixtureItem's 2D plan view
// so both renderers agree on what a fixture "is" from the same classifier.

/* How wide a mover unit is on screen, in total.
 *
 * The declared Physical width is the width of the WHOLE fixture, heads
 * included -- a Junman "Two Arm LED Beam" says 510 mm for the entire bar. */
double StructureStudioView::moverWidthPx(const FixtureVisualTraits &traits) const
{
    if (traits.physW > 0.0f)
        return qMax(12.0, double(traits.physW) * m_scale);
    // Nothing declared (most community/custom defs still leave Width/Height
    // at 0): a nominal per-head footprint -- roughly a compact moving
    // head's real width with a yoke (0.25 m) or a simpler focus-less
    // head (0.18 m) -- run through the SAME scale-and-floor formula the
    // declared-width branch above uses. This used to be a bare pixel
    // constant with no m_scale factor at all, so an undeclared fixture's
    // icon stayed a fixed screen size no matter how far in or out the
    // structure around it was zoomed, instead of growing/shrinking with
    // it like everything else on this canvas.
    const double perHeadPhysW = traits.hasFocus ? 0.25 : 0.18;
    return qMax(12.0, perHeadPhysW * m_scale) * qMax(1, traits.headCount);
}

/* The radius of ONE head, which is half its slice of the fixture's width.
 *
 * This used to return half the whole fixture's width and then draw every head
 * at 1.3x that, spaced 2.6x apart -- so an N-head fixture came out about 3.9*N
 * times its real size. The comment beside the drawing code already said each
 * head should sit "in its own equal slice of the fixture's width"; the
 * arithmetic just did not. The eight 3-head UST beams were drawn nearly four
 * times too big because of it. */
double StructureStudioView::moverBaseRadius(const FixtureVisualTraits &traits) const
{
    const int units = qMax(1, traits.headCount);
    return qMax(3.0, moverWidthPx(traits) / (2.0 * units));
}

/* The fixture's own box, projected into the current plane.
 *
 * A fixture is a W x H x D box in its own frame: its LONG axis (fixtureAxisLocal,
 * from studioMount + studioAngle) carries the declared Width, the plane normal of
 * that mount carries the Depth, and what is left carries the Height. Each view
 * sees two of those three, and which two depends on how the fixture is turned --
 * so the on-screen body has to be PROJECTED, not assumed.
 *
 * Without this a fixture was drawn as a line from fixtureEndA() to fixtureEndB()
 * with its across-extent taken from physH regardless of view. Two things went
 * wrong: in the SIDE view of a front-facing panel the long axis points into the
 * screen, so both ends landed on the same pixel and the fixture collapsed to a
 * dot with no body at all; and the TOP view drew it Height-tall when a plan view
 * should see its Depth.
 *
 * Returns the screen-space vectors spanning the full width (@p wPx) and height
 * (@p hPx) of the fixture, plus the axis-aligned screen box that contains the
 * whole solid including its depth. A span that points into the screen comes back
 * near zero, which is exactly right: the pixels along it then stack on top of
 * each other and the depth is what still gives the body its size. */
void StructureStudioView::fixtureBoxPx(quint32 fid, const FixtureVisualTraits &traits,
                                       QPointF &wPx, QPointF &hPx, QRectF &boxPx) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    const QPointF c = w2s(fixtureCentre(fid));

    QVector3D L, N, H;                                 // length / mount normal / the rest
    fixtureFrame(rp, L, N, H);

    const double w = (traits.physW > 0.0f) ? double(traits.physW) : qMax(0.05, fixtureLenM(fid));
    const double h = (traits.physH > 0.0f) ? double(traits.physH) : w * 0.2;
    const double d = (traits.physD > 0.0f) ? double(traits.physD) : h;

    // A world vector's screen delta: w2s() is affine, so the offset from the
    // centre is enough and the origin cancels.
    const QVector3D worldC = fixtureCentre(fid);
    auto span = [&](const QVector3D &axis, double len) {
        return w2s(worldC + axis * float(len)) - c;
    };

    wPx = span(L, w);
    hPx = span(H, h);
    const QPointF dPx = span(N, d);

    // Half-extents of the projected solid: each edge contributes its absolute
    // screen projection on each axis.
    const double halfX = 0.5 * (qAbs(wPx.x()) + qAbs(hPx.x()) + qAbs(dPx.x()));
    const double halfY = 0.5 * (qAbs(wPx.y()) + qAbs(hPx.y()) + qAbs(dPx.y()));
    boxPx = QRectF(c.x() - halfX, c.y() - halfY,
                   qMax(3.0, halfX * 2.0), qMax(3.0, halfY * 2.0));
}

/* The eight world corners of a fixture's own W x H x D box.
 *
 * fixtureBoxPx() returns the axis-aligned SCREEN rectangle that contains this,
 * which is all a flat view needs. At an angle that rectangle is a billboard: the
 * body stayed square-on to the viewer while its pixels projected properly, so a
 * bar drew as a rectangle with a diagonal strip through it, and a moving head
 * appeared to swivel to follow the camera. Projecting these corners instead
 * makes a fixture sit still in the rig as you orbit around it. */
void StructureStudioView::fixtureBoxCorners(quint32 fid, const FixtureVisualTraits &traits,
                                            QVector3D out[8]) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    const QVector3D c = fixtureCentre(fid);

    QVector3D L, N, H;
    fixtureFrame(rp, L, N, H);

    const double w = (traits.physW > 0.0f) ? double(traits.physW) : qMax(0.05, fixtureLenM(fid));
    const double h = (traits.physH > 0.0f) ? double(traits.physH) : w * 0.2;
    const double d = (traits.physD > 0.0f) ? double(traits.physD) : h;

    const QVector3D l = L * float(w * 0.5);
    const QVector3D u = H * float(h * 0.5);
    const QVector3D n = N * float(d * 0.5);

    /* A surface mount sits ON its surface, not straddling it.
     *
     * fixtureRigPosition() returns the point on the riser face or deck top that
     * the fixture is fastened to, and building the box symmetrically about that
     * point buried half of it inside the scenery and left the other half
     * floating proud -- which is what made face-mounted LED bars read as loose
     * boxes stuck on the front of a step rather than strips lying on it. Push
     * the body out along the surface normal by half its own thickness so its
     * BACK is flush with the surface. */
    /* Seat it on its surface -- along its own mount normal, whatever holds it
       up. studioMount says which plane the fixture lies in (flat, front face or
       side face), so this covers riser and deck mounts AND the free-placed
       strips that just sit on a step edge.
     *
     * NOT for a fixture rigged INSIDE something, though: a unit between a
     * truss's chords, or inside a clear-topped step firing up through it, is
     * meant to be within the volume. Pushing that onto the surface is exactly
     * the wrong answer, which is why placement is a property of its own. */
    const double seat = (rp.placement == FixtureRigProps::Inside) ? 0.0 : 0.5;
    const QVector3D c2 = c + N * float(d * seat);

    out[0] = c2 - l - u - n; out[1] = c2 + l - u - n;
    out[2] = c2 + l - u + n; out[3] = c2 - l - u + n;
    out[4] = c2 - l + u - n; out[5] = c2 + l + u - n;
    out[6] = c2 + l + u + n; out[7] = c2 - l + u + n;
}

/* A moving head as SOLID geometry: base, two yoke arms, and the head slung
 * between them, each an oriented box in the fixture's own frame.
 *
 * The flat views draw a yoke silhouette in screen space, which is why a mover
 * appeared to swivel toward the viewer at an angle. Boxes in the fixture's frame
 * keep still as the camera orbits AND keep the shape recognisable, instead of
 * the plain slab that replaced it. @p aim is the head's pointing direction in
 * world space; a null vector leaves the head in its rest position, so this is
 * ready to be driven by live pan/tilt without changing shape. */
/* How far a beam travels before it lands on something.
 *
 * The stage floor and the TOP of any platform it passes over -- which is what
 * actually catches light on a rig built out of steps. Everything else (walls,
 * performers, haze) is out of scope, so a beam that hits nothing gets a
 * sensible throw rather than running to the horizon. */
/* Does the beam land on anything at all, or is it thrown into the room? */
bool StructureStudioView::beamHitsSomething(const QVector3D &apex,
                                           const QVector3D &dir) const
{
    bool hit = false;
    beamThrow(apex, dir, &hit);
    return hit;
}

QVector<StructureStudioView::Deck> StructureStudioView::decks() const
{
    /* Each shown platform, its blocks and the height it stands at. Every ray
       of every beam asks; worked out per ray it was every platform's every
       block asking where every other platform is (platformBaseZ()), and a
       rig of step units lit up took a second a frame. So once a frame, while
       painting (m_decksValid); outside a paint, as the platforms are now. */
    if (m_decksValid)
        return m_decks;
    QVector<Deck> out;
    MonitorProperties *props = m_doc->monitorProperties();
    foreach (StagePlatform *pl, props->platforms())
    {
        // The apron hidden: still deck in the model (Q155-2), not drawn.
        if (pl == nullptr || !layerShown(pl->layerId()) || props->isHiddenApronPlatform(pl->id()))
        {
            continue;
        }
        Deck d;
        d.platform = pl;
        d.baseZ = double(props->platformBaseZ(pl->id()));
        d.blocks = pl->blocks();
        out << d;
    }
    return out;
}

bool StructureStudioView::s_lineOfSightBeams = false;
bool StructureStudioView::s_referenceThrows = false;

void StructureStudioView::setLineOfSightBeams(bool on)
{
    s_lineOfSightBeams = on;
}

bool StructureStudioView::lineOfSightBeams()
{
    return s_lineOfSightBeams;
}

bool StructureStudioView::s_stageLinesThrough = false;

void StructureStudioView::setStageLinesThrough(bool on)
{
    if (s_stageLinesThrough == on)
        return;
    s_stageLinesThrough = on;
    for (StructureStudioView *v : std::as_const(s_views))
        v->update();
}

bool StructureStudioView::stageLinesThrough()
{
    return s_stageLinesThrough;
}

quint64 StructureStudioView::throwScene() const
{
    QVector<float> f;
    // Line of sight: where beams stop moves with everything that blocks them.
    if (m_sightModel)
    {
        const quint64 sig = m_sightModel->signature();
        f << 1.0f << float(sig & 0xFFFFFF) << float((sig >> 24) & 0xFFFFFF) << float(sig >> 48);
    }
    for (const Deck &d : decks())
    {
        const StagePlatform *pl = d.platform;
        f << float(pl->id()) << pl->originX() << pl->originY() << pl->width()
          << pl->depth() << pl->rotation() << pl->frontCurve() << float(d.baseZ);
        for (const StagePlatform::Block &b : d.blocks)
            f << b.x0 << b.y0 << b.x1 << b.y1 << b.height;
    }
    MonitorProperties *props = m_doc->monitorProperties();
    // The house floors a beam comes down on.
    for (const HouseArea &a : props->houseAreas())
        f << 2.0f << float(a.id) << float(a.kind) << a.x << a.y << a.width << a.depth
          << a.height << a.backHeight;
    foreach (Scenery *sc, props->sceneries())
    {
        if (sc == nullptr || !layerShown(sc->layerId()))
            continue;
        f << float(sc->id()) << float(sc->kind()) << sc->originX() << sc->originY()
          << sc->width() << sc->height() << sc->bottom() << sc->rotation() << sc->bow()
          << float(sc->outline()) << sc->depth() << sc->thickness() << float(sc->state())
          << sc->openingWidth() << sc->openingHeight()
          << sc->doorWidth() << sc->doorHeight() << sc->doorAt();
        /* Where a driven curtain is now is not part of it: its rays are
           tested against it afresh as it moves (applyDrivenDrapes()). The
           line-of-sight model is built round the curtains, so with it on a
           move still starts again. */
        if (sc->isDriven() && m_sightModel)
        {
            const Scenery::Pose pose = drapePose(sc);
            f << float(pose.open) << float(pose.fly);
        }
    }
    return quint64(qHashBits(f.constData(), size_t(f.size()) * sizeof(float), 0x5eed))
         ^ (quint64(f.size()) << 40);
}

double StructureStudioView::beamThrow(const QVector3D &apex, const QVector3D &dir,
                                     bool *hit, QVector3D *landNormal, int *surface) const
{
    /* While painting, a ray thrown before (the same apex, the same way) at
       the same scene lands where it did: no need to ask every deck and every
       piece of scenery again. */
    if (s_referenceThrows)
        return beamThrowUncached(apex, dir, hit, landNormal, surface);
    ThrowKey key;
    if (m_decksValid)
    {
        key = ThrowKey{ { apex.x(), apex.y(), apex.z(), dir.x(), dir.y(), dir.z() } };
        auto it = m_throws.constFind(key);
        if (it != m_throws.constEnd())
        {
            /* On a drawing thread the kept landings are only read: what was
               used is marked once they all are done. */
            const Throw *kept = &it.value();
            Throw moved;
            if (kept->drapeKey != m_drapeKey)
            {
                /* A curtain has moved since: this ray against the curtains
                   only. Put back like a new landing -- on a drawing thread
                   the kept ones are only read. */
                moved = *kept;
                moved.frame = m_throwFrame;
                applyDrivenDrapes(apex, dir, moved);
                if (s_emit != nullptr)
                    s_emit->newThrows << qMakePair(key, moved);
                else
                {
                    if (kept->frame != m_throwFrame)
                        ++m_throwsUsed;
                    const_cast<Throw &>(*kept) = moved;
                }
                kept = &moved;
            }
            else if (s_emit != nullptr)
                s_emit->throwHits << kept;
            else if (kept->frame != m_throwFrame)
            {
                const_cast<Throw *>(kept)->frame = m_throwFrame;
                ++m_throwsUsed;
            }
            if (hit != nullptr)
                *hit = kept->fullHit;
            if (landNormal != nullptr)
                *landNormal = kept->fullNormal;
            if (surface != nullptr)
                *surface = kept->fullSurface;
            return kept->fullRun;
        }
    }

    if (!m_decksValid)
        return beamThrowUncached(apex, dir, hit, landNormal, surface);

    Throw t;
    t.run = beamThrowUncached(apex, dir, &t.hit, &t.normal, &t.surface, true);
    t.frame = m_throwFrame;
    applyDrivenDrapes(apex, dir, t);
    if (s_emit != nullptr)
        s_emit->newThrows << qMakePair(key, t);
    else
    {
        m_throws.insert(key, t);
        ++m_throwsUsed;
    }
    if (hit != nullptr)
        *hit = t.fullHit;
    if (landNormal != nullptr)
        *landNormal = t.fullNormal;
    if (surface != nullptr)
        *surface = t.fullSurface;
    return t.fullRun;
}

void StructureStudioView::applyDrivenDrapes(const QVector3D &apex, const QVector3D &dir, Throw &t) const
{
    // beamThrowUncached()'s limits.
    static const double MIN_THROW = 0.05;
    static const double MAX_THROW = 24.0;
    t.fullRun = t.run;
    t.fullNormal = t.normal;
    t.fullSurface = t.surface;
    t.fullHit = t.hit;
    t.drapeKey = m_drapeKey;
    if (m_drapePoses.isEmpty())
        return;
    for (const SceneryBox &box : std::as_const(m_sceneryBoxes))
    {
        if (!box.driven || !rayMayMeet(box, apex, dir, t.fullHit ? t.fullRun : MAX_THROW))
            continue;
        double d = 0.0;
        QVector3D n;
        if (box.target.hit(apex, dir, d, t.fullHit ? t.fullRun : MAX_THROW, &n) && d > MIN_THROW)
        {
            t.fullRun = d;
            t.fullNormal = n;
            t.fullSurface = -1 - int(box.sc->id());
            t.fullHit = true;
        }
    }
}

void StructureStudioView::buildSceneryBoxes() const
{
    m_sceneryBoxes.clear();
    if (m_doc == nullptr)
        return;
    foreach (Scenery *sc, m_doc->monitorProperties()->sceneries())
    {
        if (sc == nullptr || !layerShown(sc->layerId()))
            continue;
        /* Through the points Scenery::rayHit() lays its panels between, on
           both faces and the line between them, top to bottom of each piece;
           padded by the half-thickness (a wall's top is a disc of it round
           the line) and a centimetre. */
        const double half = double(sc->thickness()) / 2.0;
        const int full = (sc->segments() == 1) ? 1 : qMax(16, sc->segments());
        const Scenery::Pose pose = drapePose(sc);
        SceneryBox box{ sc, QVector3D(1e9f, 1e9f, 1e9f), QVector3D(-1e9f, -1e9f, -1e9f),
                        sc->isDriven(), true, Scenery::RayTarget(*sc, 16, &pose) };
        for (const Scenery::Piece &pc : sc->pieces(pose))
        {
            const int n = qMax(1, int(qCeil(full * (pc.u1 - pc.u0) / 2.0)));
            for (int i = 0; i <= n; ++i)
            {
                const double u = pc.u0 + (pc.u1 - pc.u0) * i / n;
                for (double off : { -half, 0.0, half })
                {
                    const QVector3D q = sc->pointAt(u, 0.0, off);
                    for (float z : { pc.z0, pc.z1 })
                    {
                        box.lo = QVector3D(qMin(box.lo.x(), q.x()), qMin(box.lo.y(), q.y()), qMin(box.lo.z(), z));
                        box.hi = QVector3D(qMax(box.hi.x(), q.x()), qMax(box.hi.y(), q.y()), qMax(box.hi.z(), z));
                        box.empty = false;
                    }
                }
            }
        }
        const float pad = float(half) + 0.01f;
        box.lo -= QVector3D(pad, pad, pad);
        box.hi += QVector3D(pad, pad, pad);
        m_sceneryBoxes << box;
    }
}

bool StructureStudioView::rayMayMeet(const SceneryBox &box, const QVector3D &apex,
                                     const QVector3D &dir, double reach)
{
    if (box.empty)
        return false;               // flown out, or all gathered away
    double t0 = 0.0, t1 = reach;
    for (int a = 0; a < 3; ++a)
    {
        const double o = double(apex[a]), dv = double(dir[a]);
        const double lo = double(box.lo[a]), hi = double(box.hi[a]);
        if (qAbs(dv) < 1e-12)
        {
            if (o < lo || o > hi)
                return false;
            continue;
        }
        double ta = (lo - o) / dv, tb = (hi - o) / dv;
        if (ta > tb)
            std::swap(ta, tb);
        t0 = qMax(t0, ta);
        t1 = qMin(t1, tb);
        if (t0 > t1)
            return false;
    }
    return true;
}


/* A platform block as something a ray runs into: a box from @p baseZ to its
 * top, in the platform's plan frame. The ray is @p o + t @p e across the plan
 * (that frame) and @p oz + t @p ez up. The distance to where it goes IN, with
 * the face it goes in by (0 top, 1 bottom, 2/3 the x0/x1 sides, 4/5 the y0/y1
 * ends); -1 when it misses, or starts inside -- a fixture rigged in a step
 * lights its way out, not into the step. */
static double rayIntoBlock(const QPointF &o, const QPointF &e, double oz, double ez,
                           const StagePlatform::Block &bk, double baseZ, int *face)
{
    const double org[3] = { o.x(), o.y(), oz };
    const double vec[3] = { e.x(), e.y(), ez };
    const double lo[3] = { double(bk.x0), double(bk.y0), baseZ };
    const double hi[3] = { double(bk.x1), double(bk.y1), baseZ + double(bk.height) };
    static const int loFace[3] = { 2, 4, 1 }, hiFace[3] = { 3, 5, 0 };
    double tIn = -1e30, tOut = 1e30;
    int in = -1;
    for (int k = 0; k < 3; ++k)
    {
        if (qAbs(vec[k]) < 1e-12)
        {
            if (org[k] < lo[k] || org[k] > hi[k])
                return -1.0;
            continue;
        }
        double t0 = (lo[k] - org[k]) / vec[k], t1 = (hi[k] - org[k]) / vec[k];
        int f = loFace[k];
        if (t0 > t1)
        {
            std::swap(t0, t1);
            f = hiFace[k];
        }
        if (t0 > tIn)
        {
            tIn = t0;
            in = f;
        }
        tOut = qMin(tOut, t1);
        if (tOut < tIn)
            return -1.0;                    // past it already
    }
    if (in < 0 || tIn <= 0.0)
        return -1.0;
    if (face != nullptr)
        *face = in;
    return tIn;
}

/* What a ray landed on, as beamThrow() names it: 0 the floor, below 0
 * scenery or a line-of-sight blocker, above 0 a platform block's face. A
 * block's top keeps the number it has always had (that is what a pool on a
 * deck is drawn and kept by); its sides are numbered above kBlockSides. */
static const int kBlockSides = 1 << 26;

/* Below this camera elevation (degrees) a rig view counts as a side or front
 * elevation for beams (StructureStudioView::seenLevel()). */
static const double kLevelViewDeg = 10.0;

static int deckSurface(quint32 platformId, int blockNo, int face)
{
    const int block = int(platformId) * 64 + blockNo;
    return (face <= 0) ? block : kBlockSides + block * 8 + face;
}

/* The platform, block (from 1) and face (0 the top) a surface names; false
 * when it is not a platform block. */
static bool deckSurfaceParts(int surface, quint32 &platformId, int &blockNo, int &face)
{
    if (surface <= 0)
        return false;
    int block = surface;
    face = 0;
    if (surface >= kBlockSides)
    {
        block = (surface - kBlockSides) / 8;
        face = (surface - kBlockSides) % 8;
    }
    platformId = quint32(block / 64);
    blockNo = block % 64;
    return blockNo > 0;
}

/* The outward normal of a block's face (rayIntoBlock()), in the world. */
static QVector3D blockFaceNormal(const StagePlatform *pl, int face)
{
    switch (face)
    {
    case 0: return QVector3D(0, 0, 1);
    case 1: return QVector3D(0, 0, -1);
    default: break;
    }
    const QPointF local[4] = { QPointF(-1, 0), QPointF(1, 0), QPointF(0, -1), QPointF(0, 1) };
    const QPointF l = local[qBound(0, face - 2, 3)];
    const QPointF w = pl->toWorld(l) - pl->toWorld(QPointF(0, 0));
    return QVector3D(float(w.x()), float(w.y()), 0.0f).normalized();
}

StructureStudioView::BeamField StructureStudioView::beamField(const QVector3D &apex, const QVector3D &d,
                                                              double halfAngle) const
{
    static const double MAX_THROW = 24.0;   // beamThrowUncached()'s
    BeamField out;
    const float cosWide = float(qCos(halfAngle + 1e-3)), sinWide = float(qSin(halfAngle + 1e-3));
    /* A box, by its middle and its three half edges: all of it past the plane
       that touches the cone on the box's side, or past where light goes? */
    auto inReach = [&](const QVector3D &centre, const QVector3D &hx, const QVector3D &hy, const QVector3D &hz) {
        const QVector3D to = centre - apex;
        const float depth = QVector3D::dotProduct(to, d);
        const float round = qAbs(QVector3D::dotProduct(hx, d)) + qAbs(QVector3D::dotProduct(hy, d))
                            + qAbs(QVector3D::dotProduct(hz, d)) + 0.02f;
        if (depth - round > float(MAX_THROW))
            return false;
        const QVector3D side = to - d * depth;
        if (side.lengthSquared() < 1e-6f)
            return true;                    // straight ahead
        const QVector3D n = side.normalized() * cosWide - d * sinWide;
        return QVector3D::dotProduct(to, n)
               <= qAbs(QVector3D::dotProduct(hx, n)) + qAbs(QVector3D::dotProduct(hy, n))
                  + qAbs(QVector3D::dotProduct(hz, n)) + 0.02f;
    };
    out.decks = decks();
    for (const Deck &deck : std::as_const(out.decks))
    {
        const StagePlatform *pl = deck.platform;
        const QPointF from = pl->toLocal(QPointF(double(apex.x()), double(apex.y())));
        const QPointF zero = pl->toWorld(QPointF(0, 0));
        const QVector3D ux(pl->toWorld(QPointF(1, 0)) - zero), uy(pl->toWorld(QPointF(0, 1)) - zero);
        int blockNo = 0;
        for (const StagePlatform::Block &bk : deck.blocks)
        {
            ++blockNo;
            const QPointF mid = pl->toWorld(QPointF((double(bk.x0) + double(bk.x1)) / 2.0,
                                                    (double(bk.y0) + double(bk.y1)) / 2.0));
            const QVector3D centre(float(mid.x()), float(mid.y()), float(deck.baseZ) + bk.height / 2.0f);
            if (inReach(centre, ux * ((bk.x1 - bk.x0) / 2.0f), uy * ((bk.y1 - bk.y0) / 2.0f),
                        QVector3D(0, 0, bk.height / 2.0f)))
                out.blocks.append(BeamField::Block{ &deck, &bk, blockNo, from });
        }
    }
    for (const SceneryBox &box : std::as_const(m_sceneryBoxes))
    {
        const QVector3D half = (box.hi - box.lo) / 2.0f;
        if (!box.empty && inReach((box.lo + box.hi) / 2.0f, QVector3D(half.x(), 0, 0),
                                  QVector3D(0, half.y(), 0), QVector3D(0, 0, half.z())))
            out.scenery.append(&box);
    }
    return out;
}

double StructureStudioView::beamThrowUncached(const QVector3D &apex, const QVector3D &dir,
                                             bool *hit, QVector3D *landNormal, int *surface,
                                             bool skipDriven, const BeamField *field) const
{
    static const double NO_HIT = 8.0;      // metres, for a beam fired into the air
    static const double MAX_THROW = 24.0;
    static const double MIN_THROW = 0.05;

    /* Distance along dir to a horizontal plane, or -1 for "does not reach it".
       Only downward beams land on anything here; one thrown level or upward
       runs off into the room. */
    auto toPlane = [&](double planeZ) -> double {
        if (dir.z() > -1e-4f)
            return -1.0;
        const double t = (planeZ - double(apex.z())) / double(dir.z());
        return (t > MIN_THROW && t <= MAX_THROW) ? t : -1.0;
    };

    double best = toPlane(0.0);            // the stage floor
    int what = 0;

    /* Platforms: each block a solid box, from the platform's base to its
       top. A beam stops at the first face it meets -- the top it comes down
       on, or the side of a riser it runs into ("the TrussW are going thru
       the platforms .. should wash on them vs thru them"). Only the tops used
       to count, so a beam thrown across the stage went in at a riser's back
       and on out of its front to the floor beyond. */
    MonitorProperties *props = m_doc->monitorProperties();
    QVector3D normal(0, 0, 1);                // the floor faces up
    /* A house below the deck: the ground is the deck where no house area
       is, a house area's floor (or the wall down to it) where one is, so a
       front light's beam lands on the audience floor, not in mid-air at
       deck height over the seats. */
    if (!props->houseAreas().isEmpty())
    {
        double tg = 0.0;
        QVector3D ng;
        best = props->groundRayHit(apex, dir, MIN_THROW, MAX_THROW, tg, &ng) ? tg : -1.0;
        if (best > 0.0)
            normal = ng;
    }
    const StagePlatform *landedOn = nullptr;
    int landedFace = 0;
    // One block, the ray from @p o along @p e in its platform's own plan frame.
    auto meetBlock = [&](const Deck &deck, const StagePlatform::Block &bk, int blockNo,
                         const QPointF &o, const QPointF &e) {
        int face = -1;
        const double t = rayIntoBlock(o, e, double(apex.z()), double(dir.z()), bk, deck.baseZ, &face);
        if (t <= MIN_THROW || t > MAX_THROW || (best > 0.0 && t >= best))
            return;
        // Off a rounded front's cut corners: asked just inside the face.
        if (deck.platform->hasRoundedFront())
        {
            const QVector3D in = apex + dir * float(t + 2e-3);
            if (!deck.platform->containsPoint(in.x(), in.y()))
                return;
        }
        best = t;
        what = deckSurface(deck.platform->id(), blockNo, face);
        landedOn = deck.platform;
        landedFace = face;
    };
    // The ray in a platform's own plan frame: it may be turned.
    auto along = [&](const Deck &deck, const QPointF &o) {
        return deck.platform->toLocal(QPointF(double(apex.x() + dir.x()), double(apex.y() + dir.y()))) - o;
    };
    if (field != nullptr)
    {
        const Deck *of = nullptr;
        QPointF e;
        for (const BeamField::Block &b : field->blocks)
        {
            if (b.deck != of)
                e = along(*b.deck, b.from);
            of = b.deck;
            meetBlock(*b.deck, *b.block, b.blockNo, b.from, e);
        }
    }
    else
    {
        const QVector<Deck> shown = decks();   // const: shares, never copies
        for (const Deck &deck : shown)
        {
            const QPointF o = deck.platform->toLocal(QPointF(double(apex.x()), double(apex.y())));
            const QPointF e = along(deck, o);
            // Each tread of a flight of steps is a block of its own height.
            int blockNo = 0;
            for (const StagePlatform::Block &bk : deck.blocks)
                meetBlock(deck, bk, ++blockNo, o, e);
        }
    }
    if (landedOn != nullptr)
        normal = blockFaceNormal(landedOn, landedFace);

    /* Scenery: a cyc or a drape stands in the way of a beam going level or
       even upward, which is exactly how a cyc is lit. */
    auto meet = [&](Scenery *sc) {
        double t = 0.0;
        QVector3D n;
        const Scenery::Pose pose = drapePose(sc);
        if (sc->rayHit(apex, dir, t, best > 0.0 ? best : MAX_THROW, 16, &n, &pose) && t > MIN_THROW)
        {
            best = t;
            normal = n;
            what = -1 - int(sc->id());
        }
    };
    if (m_decksValid && !s_referenceThrows)
    {
        // While painting: only what the ray can reach (buildSceneryBoxes()).
        auto meetBox = [&](const SceneryBox &box) {
            double t = 0.0;
            QVector3D n;
            if ((skipDriven && box.driven) || !rayMayMeet(box, apex, dir, best > 0.0 ? best : MAX_THROW))
                return;
            if (box.target.hit(apex, dir, t, best > 0.0 ? best : MAX_THROW, &n) && t > MIN_THROW)
            {
                best = t;
                normal = n;
                what = -1 - int(box.sc->id());
            }
        };
        if (field != nullptr)
        {
            for (const SceneryBox *box : field->scenery)
                meetBox(*box);
        }
        else
        {
            for (const SceneryBox &box : std::as_const(m_sceneryBoxes))
                meetBox(box);
        }
    }
    else
    {
        foreach (Scenery *sc, props->sceneries())
            if (sc != nullptr && layerShown(sc->layerId()) && !(skipDriven && sc->isDriven()))
                meet(sc);
    }

    /* Line of sight: a tower, a truss -- whatever else solid the stage
       counts -- stops it too, when the views are asked to show that.
       Platforms and scenery are found above, layer by layer, as ever. */
    BeamOcclusion::ModelPtr sight = m_decksValid ? m_sightModel : BeamOcclusion::ModelPtr();
    if (!m_decksValid && s_lineOfSightBeams)
    {
        BeamOcclusion::Poses poses;     // the curtains where this view shows them
        foreach (Scenery *sc, props->sceneries())
            if (sc != nullptr && sc->isDriven())
                poses.insert(sc->id(), drapePose(sc));
        sight = props->occlusionModel(poses);
    }
    if (sight && !sight->isEmpty())
    {
        const double reach = best > 0.0 ? best : MAX_THROW;
        const BeamOcclusion::Hit h = sight->ray(apex, dir, float(reach));
        if (h.blocked && h.kind != BeamOcclusion::Drapes && h.kind != BeamOcclusion::Walls
            && double(h.distance) > MIN_THROW && double(h.distance) < reach - 1e-3)
        {
            best = double(h.distance);
            normal = -dir.normalized();
            what = -1000000 - h.kind * 10000 - int(h.id % 10000);
        }
    }

    if (surface != nullptr)
        *surface = (best > 0.0) ? what : 0;
    if (hit != nullptr)
        *hit = (best > 0.0);
    if (landNormal != nullptr)
        *landNormal = normal;
    return (best > 0.0) ? best : NO_HIT;
}

/* The screen silhouette of a convex point set -- Andrew's monotone chain.
 *
 * A cone's outline is exactly the hull of its apex plus the ring at the far
 * end, whichever way the camera is looking at it, so there is no need to work
 * out which two ring points are the silhouette edges. */
/* A point plus whatever travels with it -- alpha, here. The hull reorders its
 * input, so anything per-vertex has to be reordered with it. */
struct HullPt
{
    QPointF p;
    double  a;
    double  z = 0.0;     ///< depth, for callers that need it carried along
};

static QVector<HullPt> convexHullWith(QVector<HullPt> pts);

/* Is @p q inside (or on) the convex outline @p poly, either way round? */
static bool pointInConvex(const QVector<HullPt> &poly, const QPointF &q)
{
    int sign = 0;
    const int n = poly.size();
    for (int i = 0; i < n; ++i)
    {
        const QPointF a = poly.at(i).p, b = poly.at((i + 1) % n).p;
        const double c = (b.x() - a.x()) * (q.y() - a.y()) - (b.y() - a.y()) * (q.x() - a.x());
        if (qAbs(c) < 1e-9)
            continue;
        const int sg = c > 0.0 ? 1 : -1;
        if (sign == 0)
            sign = sg;
        else if (sg != sign)
            return false;
    }
    return true;
}

static QVector<HullPt> convexHullWith(QVector<HullPt> pts)
{
    if (pts.size() < 3)
        return pts;
    std::sort(pts.begin(), pts.end(), [](const HullPt &a, const HullPt &b) {
        return (a.p.x() != b.p.x()) ? (a.p.x() < b.p.x()) : (a.p.y() < b.p.y());
    });
    auto cross = [](const HullPt &o, const HullPt &a, const HullPt &b) {
        return (a.p.x() - o.p.x()) * (b.p.y() - o.p.y())
             - (a.p.y() - o.p.y()) * (b.p.x() - o.p.x());
    };
    QVector<HullPt> h(2 * pts.size());
    int k = 0;
    for (int i = 0; i < pts.size(); ++i)
    {
        while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    for (int i = pts.size() - 2, t = k + 1; i >= 0; --i)
    {
        while (k >= t && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    h.resize(qMax(0, k - 1));
    return h;
}

/* A beam: the cone from a head out to whatever it lands on, plus the pool
 * where it lands.
 *
 * Translucent, and deliberately flat rather than gradient-shaded -- the draw
 * queue carries one colour per primitive, and a beam that reads as "light going
 * that way, this colour, this bright" is the whole job here. Sorted at its
 * MIDPOINT: a beam is a volume and no single depth is right for it, but its
 * middle behaves better than either end (an apex depth puts a long throw in
 * front of everything it crosses; a landing depth hides it behind its own
 * fixture). */
/* Which fixtures are aimed at which point, from the active scene's Aim
 * palettes.
 *
 * This is the same association the studio draws as dashed lines: the scene
 * names a StageTarget, and every AIMABLE fixture the scene touches is pointed
 * at it. The rig view was reading live pan/tilt DMX and nothing else, so with
 * nothing driving the rig it had nothing to show -- you could set a target,
 * watch the studio draw the lines, and see the heads in the rig view still
 * pointing wherever they were left. The target is the INTENT; show it. */
void StructureStudioView::rebuildAimTargets()
{
    m_aimTarget.clear();
    m_sceneValues.clear();
    if (m_doc == nullptr || m_activeSceneId == Function::invalidId())
        return;

    Scene *scene = qobject_cast<Scene *>(m_doc->function(m_activeSceneId));
    if (scene == nullptr)
        return;

    MonitorProperties *props = m_doc->monitorProperties();

    // Where the scene is aiming. More than one Aim palette is legal; the first
    // that resolves wins, which is what a single head can actually do.
    quint32 aimTargetId = 0xFFFFFFFF;
    QLCPalette *aimPal = nullptr;
    QColor aimColour(255, 180, 0);
    bool haveAim = false;

    /* A follow-spot scene aims at a SUBJECT, not at a mark on the floor: the
       target's XY says where the person is, and the height comes from
       aimSubjectHeight() above whatever they are standing on. QLCPalette does
       exactly this when it resolves an Aim palette, and if the two disagree the
       rig view points somewhere the rig does not. */
    // What plays: the look's palettes plus one being tried on in the editor.
    const QList<quint32> pals = scene->runtimePalettes();
    bool subjectMode = false;
    foreach (quint32 pid, pals)
    {
        QLCPalette *p2 = m_doc->palette(pid);
        if (p2 != nullptr && p2->isFollowSpotEffect())
        {
            subjectMode = true;
            break;
        }
    }
    // A palette being tried on wins, as it does on the rig (it plays last).
    QList<quint32> aimOrder = pals;
    const int trialAt = scene->palettes().contains(scene->trialPalette())
                        ? -1 : int(aimOrder.indexOf(scene->trialPalette()));
    if (trialAt > 0)
        aimOrder.move(trialAt, 0);
    foreach (quint32 pid, aimOrder)
    {
        QLCPalette *pal = m_doc->palette(pid);
        if (pal == nullptr || pal->type() != QLCPalette::Aim)
            continue;
        StageTarget *t = props->stageTarget(pal->stageTargetId());
        if (t == nullptr)
            continue;
        aimTargetId = t->id();
        aimPal = pal;
        if (t->color().isValid())
            aimColour = t->color();
        haveAim = true;
        break;
    }
    /* What the scene would SEND. A look is a design-time thing: you build it
       with a dimmer, a colour and an aim, and the rig view's job is to show you
       what it does -- whether or not a desk is currently outputting it. Waiting
       for live DMX made the whole thing conditional on a toggle that is really
       about something else ("why does it need to be live? it should work in
       design").
     *
       Resolved into channel-value arrays shaped exactly like live DMX, so
       everything downstream -- colour, level, beam, visibility -- reads it
       without knowing the difference.
     *
       Effect palettes are skipped, and so is anything an effect has taken over
       (a Colour or Dimmer palette listed AFTER an Effect feeds that effect
       rather than painting a static base), which is the same rule Scene::write
       applies. An effect's output is a running thing, not a static look, and
       guessing at it here would be worse than saying nothing. */
    /* The scene's own channel values first -- what its faders set ("push blue
       up from all the USt bars .. I don't see anything on the rig view"): a
       look built on faders, with no palette, drew nothing unless live DMX was
       flowing. Palettes go over them, as Scene::write does. */
    foreach (const SceneValue &scv, scene->values())
    {
        Fixture *fx = m_doc->fixture(scv.fxi);
        if (fx == nullptr || scv.channel >= fx->channels())
            continue;
        QByteArray &arr = m_sceneValues[scv.fxi];
        // Zero-filled: resize() leaves the new bytes as whatever was in
        // memory -- every channel the look doesn't set drew as junk (on
        // Linux, an old string's bytes lit a pixel bar grey).
        if (arr.size() < int(fx->channels()))
            arr.append(QByteArray(int(fx->channels()) - arr.size(), char(0)));
        arr[int(scv.channel)] = char(scv.value);
    }
    foreach (quint32 pid, pals)
    {
        QLCPalette *pal = m_doc->palette(pid);
        if (pal == nullptr)
            continue;
        if (pal->type() == QLCPalette::Effect || pal->type() == QLCPalette::Aim)
            continue;
        if (QLCPalette::isEffectScoped(m_doc, pals, pid))
            continue;

        const int cOff = QLCPalette::colorSetOffset(m_doc, pals, pid);
        QList<SceneValue> vals =
            pal->valuesFromFixtureGroups(m_doc, scene->fixtureGroups(), scene, cOff);
        vals += pal->valuesFromFixtures(m_doc, scene->fixtures(), scene, cOff);

        foreach (const SceneValue &scv, vals)
        {
            Fixture *fx = m_doc->fixture(scv.fxi);
            if (fx == nullptr || scv.channel >= fx->channels())
                continue;
            QByteArray &arr = m_sceneValues[scv.fxi];
            if (arr.size() < int(fx->channels()))
                arr.append(QByteArray(int(fx->channels()) - arr.size(), char(0)));
            arr[int(scv.channel)] = char(scv.value);
        }
    }

    if (haveAim == false)
        return;

    /* On a line each head has its own place along it, fixed by the look's
       spread and the heads' order -- worked out here, once; the point itself
       is read fresh per frame, so a dragged line is followed. */
    // Every arm of a multi-arm fixture its own place (AimSolver::aimMembers()).
    QHash<GroupHead, double> lineFraction;
    if (StageTarget *lt = props->stageTarget(aimTargetId))
        if (lt->isLine() && aimPal != nullptr)
            lineFraction = AimSolver::lineMemberFractions(m_doc, lt, AimSolver::aimMembers(m_doc, scene, aimPal->id()),
                                                    LineSpread::fromParams(aimPal->effectParamValues()));

    /* An area it covers: each head its own zone (AreaCover), by where they
       all hang -- worked out once, read fresh per frame from its offset.
       Pointed at the centre, every offset is none. */
    QHash<GroupHead, QPointF> areaOffset;
    if (StageTarget *at = props->stageTarget(aimTargetId))
        if (AreaCover::covers(at) && aimPal != nullptr)
            for (const AreaCover::Zone &z :
                 AreaCover::zones(m_doc, at, AimSolver::aimMembers(m_doc, scene, aimPal->id()),
                                  AreaCover::pointsAtCentre(aimPal)))
                areaOffset.insert(z.member, z.offset);

    // Everything the scene touches, directly or through a group.
    QSet<quint32> candidates;
    foreach (quint32 fid, scene->fixtures())
        candidates.insert(fid);
    foreach (quint32 gid, scene->fixtureGroups())
    {
        FixtureGroup *fg = m_doc->fixtureGroup(gid);
        if (fg == nullptr)
            continue;
        foreach (quint32 fid, fg->fixtureList())
            candidates.insert(fid);
    }

    foreach (quint32 fid, candidates)
    {
        Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr)
            continue;
        /* Only fixtures that can actually aim. A wash or a pixel panel has
           nothing to point, and an Aim palette is a no-op on it -- the studio
           makes the same check before drawing a line. */
        const bool canAim =
            fx->channelNumber(QLCChannel::Pan,  QLCChannel::MSB) != QLCChannel::invalid()
            || fx->channelNumber(QLCChannel::Tilt, QLCChannel::MSB) != QLCChannel::invalid();
        if (canAim)
        {
            AimSpec spec;
            spec.targetId = aimTargetId;
            spec.colour = aimColour;
            spec.subjectHeight = subjectMode;
            spec.lineFraction = lineFraction.value(GroupHead(fid, -1), -1.0);
            if (areaOffset.contains(GroupHead(fid, -1)))
            {
                spec.hasArea = true;
                spec.areaOffset = areaOffset.value(GroupHead(fid, -1));
            }
            QPointF armSum;
            for (int arm : AimSolver::arms(fx))
            {
                if (areaOffset.contains(GroupHead(fid, arm)))
                {
                    spec.armAreaOffsets.insert(arm, areaOffset.value(GroupHead(fid, arm)));
                    armSum += areaOffset.value(GroupHead(fid, arm));
                }
                if (spec.armFractions.size() <= arm)
                    spec.armFractions.resize(arm + 1, -1.0);
                spec.armFractions[arm] = lineFraction.value(GroupHead(fid, arm), -1.0);
                // The body's own place, for the trace: its arms' middle.
                if (spec.lineFraction < 0.0)
                    spec.lineFraction = spec.armFractions.at(arm);
                else if (spec.armFractions.at(arm) >= 0.0)
                    spec.lineFraction = (spec.lineFraction + spec.armFractions.at(arm)) / 2.0;
            }
            // The body's own trace on an area: its arms' zones' middle.
            if (!spec.hasArea && !spec.armAreaOffsets.isEmpty())
            {
                spec.hasArea = true;
                spec.areaOffset = armSum / double(spec.armAreaOffsets.size());
            }
            m_aimTarget.insert(fid, spec);
        }
    }
}

/* The point a fixture is currently aimed at, read FRESH: the target may have
 * been dragged since the cache was built. */
QVector3D StructureStudioView::moverAim(quint32 fid, int unit) const
{
    Fixture *fx = m_doc != nullptr ? m_doc->fixture(fid) : nullptr;
    if (fx == nullptr)
        return QVector3D();
    /* Focus mode's head first: where it is meant to point, which the session
       is driving it at whatever scene is selected -- and not its nudged DMX. */
    QVector3D dir;
    if (m_liveValues && focusIntentDirection(m_doc, fid, dir))
        return dir;
    // The scene's target while it is only selected; the DMX once it runs.
    const bool sceneDriving = m_liveValues && activeSceneRunning();
    QVector3D aimPt, from;
    if (!sceneDriving && aimPointFor(fid, unit, aimPt, &from))
    {
        // An arm of a multi-arm fixture from where it is: its own angle.
        const QVector3D toTarget = aimPt - from;
        if (toTarget.length() > 1e-3f)
            return toTarget.normalized();
    }
    if (m_liveValues)
    {
        /* Fixtures are drawn on several threads at once: this only READS the
           followers, which stepHeads() walked before any of them started. */
        double pan = 0.0, tilt = 0.0;
        if (s_moveSpeed)
        {
            const auto it = m_followers.constFind((quint64(fid) << 8) | quint64(unit & 0xFF));
            if (it != m_followers.constEnd() && it.value().valid)
            {
                pan = it.value().pan;
                tilt = it.value().tilt;
                return fixtureAimDirection(fx, m_doc->monitorProperties()->fixtureRigProps(fid), dir, unit,
                                           &pan, &tilt)
                           ? dir : QVector3D();
            }
        }
        if (fixtureAimDirection(fx, m_doc->monitorProperties()->fixtureRigProps(fid), dir, unit))
            return dir;
    }
    return QVector3D();
}

bool StructureStudioView::s_moveSpeed = true;

void StructureStudioView::setMoveSpeed(bool on)
{
    s_moveSpeed = on;
}

bool StructureStudioView::moveSpeed()
{
    return s_moveSpeed;
}

/* Every head as far as it can have got: the output's pan and tilt, walked
 * toward by MoveSpeed::Follower at the speed the fixture's type travels, so a
 * jump of the DMX is a move you watch (a head that nothing drives keeps
 * snapping, as before). One follower per head, stepped here once a frame
 * BEFORE the fixtures are drawn -- they are drawn on several threads, which
 * only read it (moverAim()). No allocation after a head's first frame. */
void StructureStudioView::stepHeads(qint64 nowMs)
{
    if (m_doc == nullptr || !m_liveValues || !s_moveSpeed)
    {
        if (!m_followers.isEmpty())
            m_followers.clear();
        return;
    }
    const QList<Fixture *> fixtures = m_doc->fixtures();
    for (Fixture *fx : fixtures)
    {
        if (fx == nullptr)
            continue;
        QLCFixtureMode *mode = fx->fixtureMode();
        const int heads = mode != nullptr ? mode->heads().size() : 0;
        for (int u = 0; u < heads; ++u)
        {
            double pan = 0.0, tilt = 0.0;
            if (!fixtureAimFractions(fx, u, pan, tilt))
                break;                  // not a mover: no head of it is
            MoveSpeed::Follower &f = m_followers[(quint64(fx->id()) << 8) | quint64(u & 0xFF)];
            if (f.step(fx, pan, tilt, nowMs))
                m_followersMoving = true;
        }
    }
}

bool StructureStudioView::activeSceneRunning() const
{
    const Function *f = m_doc != nullptr ? m_doc->function(m_activeSceneId) : nullptr;
    return f != nullptr && f->isRunning();
}

bool StructureStudioView::aimPointFor(quint32 fid, int unit, QVector3D &out,
                                      QVector3D *origin) const
{
    const QHash<quint32, AimSpec>::const_iterator it = m_aimTarget.constFind(fid);
    if (it == m_aimTarget.constEnd())
        return false;
    const AimSpec &spec = it.value();
    const bool arm = unit >= 0 && unit < spec.armFractions.size()
                     && AimSolver::isArm(m_doc->fixture(fid), unit);
    if (origin != nullptr)
        *origin = fixtureCentre(fid) + (arm ? AimSolver::armOffset(m_doc, fid, unit) : QVector3D());
    if (!arm)
        return aimPointFor(fid, out);

    MonitorProperties *props = m_doc->monitorProperties();
    StageTarget *t = props->stageTarget(spec.targetId);
    if (t == nullptr)
        return false;
    const GroupHead member(fid, unit);
    if (t->isLine())
        out = spec.armFractions.at(unit) >= 0.0
                ? AimSolver::linePointFor(m_doc, member, t, spec.armFractions.at(unit))
                : props->targetAimPoint(t);
    else if (spec.armAreaOffsets.contains(unit) && AreaCover::covers(t))
        out = AreaCover::pointAt(props, t, spec.armAreaOffsets.value(unit));
    else
        out = AimSolver::aimPointFor(m_doc, member, t, spec.subjectHeight);
    return true;
}

bool StructureStudioView::aimPointFor(quint32 fid, QVector3D &out) const
{
    const QHash<quint32, AimSpec>::const_iterator it = m_aimTarget.constFind(fid);
    if (it == m_aimTarget.constEnd())
        return false;

    MonitorProperties *props = m_doc->monitorProperties();
    StageTarget *t = props->stageTarget(it.value().targetId);
    if (t == nullptr)
        return false;

    /* The shared rule -- binding, kind, height and this head's beam all
       resolved in one place, so this view and QLCPalette cannot drift apart
       again. */
    if (t->isLine())
        out = it.value().lineFraction >= 0.0
                ? AimSolver::linePointFor(m_doc, fid, t, it.value().lineFraction)
                : props->targetAimPoint(t);
    else if (it.value().hasArea && AreaCover::covers(t))
        out = AreaCover::pointAt(props, t, it.value().areaOffset);
    else
        out = AimSolver::aimPointFor(m_doc, fid, t, it.value().subjectHeight);
    return true;
}

void StructureStudioView::setActiveScene(quint32 sceneId)
{
    if (m_activeSceneId == sceneId)
        return;
    m_activeSceneId = sceneId;
    rebuildAimTargets();
    update();
}

/* A dashed run from a head to the point it is aimed at.
 *
 * Dashed on purpose: this is an INTENTION, not light. A beam is what the rig is
 * emitting; this is where a look says to point, and the two want telling apart.
 * Segment by segment, because the draw queue carries no pen style.
 *
 * Drawn ON TOP rather than depth-tested, which is deliberate and was NOT the
 * first attempt. Depth-tested is physically right and practically useless: on
 * this rig the movers sit about 0.6 m up and the target about 0.4 m, so the run
 * between them skims horizontally THROUGH a stack of solid decks and almost all
 * of it is correctly hidden. An annotation is not an object in the room -- the
 * studio draws the same lines over everything, and the two views have to agree. */
void StructureStudioView::drawAimTrace(QPainter &p, const QVector3D &from,
                                      const QVector3D &to, const QColor &colour) const
{
    const QVector3D run = to - from;
    const double len = double(run.length());
    if (len < 0.05)
        return;

    QColor c = roomInk(colour);     // where it is aimed is not light
    c.setAlpha(150);

    // About a dash every 200 mm, capped so a long throw is not a thousand ops.
    const int dashes = qBound(4, int(len / 0.2), 60);
    for (int i = 0; i < dashes; ++i)
    {
        const double t0 = double(i) / dashes;
        const double t1 = t0 + (0.55 / dashes);      // gap between each
        const QVector3D a = from + run * float(t0);
        const QVector3D b = from + run * float(t1);
        if (m_collecting)
        {
            DrawOp o;
            o.kind = DrawOp::Trace;
            o.depth = (viewDepth(a) + viewDepth(b)) / 2.0;
            o.poly << w2s(a) << w2s(b);
            o.pen = c;
            o.penWidth = 1.6;
            opsOut() << o;
        }
        else
        {
            p.setPen(QPen(c, 1.6));
            p.drawLine(w2s(a), w2s(b));
        }
    }
}

void StructureStudioView::setBeams(bool on)
{
    if (m_beams == on)
        return;
    m_beams = on;
    update();
}

void StructureStudioView::drawLaserBeam(QPainter &p, const QVector3D &apex, const QVector3D &dir,
                                        const QColor &colour, double level) const
{
    // Not cut off by the unit's share of the light: a 100 lm laser is all there
    // at a third of its dimmer. What is off, the caller doesn't draw.
    if (level <= 0.0 || dir.isNull())
        return;
    const QVector3D d = dir.normalized();
    const QVector3D end = apex + d * float(beamThrow(apex, d));
    const double k = qBound(0.0, level, 1.0);
    // Laser light is saturated and hard: the colour, bright, a little white
    // at its core.
    const QColor hsv = colour.toHsv();
    const QColor core = QColor::fromHsvF(qMax(0.0, double(hsv.hsvHueF())), hsv.hsvSaturationF() * 0.85,
                                         qMin(1.0, 0.35 + 0.65 * k));
    if (m_haze > 0.05)
    {
        QColor glow = colour;
        glow.setAlphaF(qMin(0.5, 0.28 * m_haze * k));
        emitLine(w2s(apex), w2s(end), viewDepth(apex), viewDepth(end), glow, 4.0, p);
    }
    emitLine(w2s(apex), w2s(end), viewDepth(apex), viewDepth(end), core, 1.4, p);
    emitDot(w2s(end), viewDepth(end) + 0.002, 2.4, core, p);
}

void StructureStudioView::drawSilkFlame(QPainter &p, const QVector3D &base, double width,
                                        double height, double level, double seed,
                                        const QColor &lit, double litLevel) const
{
    /* Seven tongues across the silk, each a ribbon from a wide foot to a
       point, its tip swaying and its height breathing with time; drawn in
       three planes crossed at sixty degrees, so it is a flame from wherever
       it is seen. Orange outside, a shorter yellow core inside, both as
       light (they glow), fading to nothing at the tips. */
    const double t = opticsTime();
    const int TONGUES = 7, ROWS = 6;
    const double half = width / 2.0;
    auto noise = [](double x) { return 0.5 * qSin(x) + 0.3 * qSin(2.3 * x + 1.1) + 0.2 * qSin(5.1 * x + 2.7); };

    for (int plane = 0; plane < 3; ++plane)
    {
        const double a = plane * M_PI / 3.0;
        const QVector3D across(float(qCos(a)), float(qSin(a)), 0.0f);
        const QVector3D sway(float(-qSin(a)), float(qCos(a)), 0.0f);
        for (int k = 0; k < TONGUES; ++k)
        {
            const double u = (TONGUES == 1) ? 0.0 : (2.0 * k / (TONGUES - 1) - 1.0);   // -1 .. 1
            const double ph = seed + k * 1.7 + plane * 0.9;
            // Tallest in the middle; each breathing on its own.
            const double tall = height * (0.55 + 0.45 * (1.0 - u * u))
                                * (0.75 + 0.25 * noise(t * 3.1 + ph));
            const double foot = half / TONGUES * 1.6;
            for (int layer = 0; layer < 2; ++layer)
            {
                const bool core = (layer == 1);
                const double hh = core ? tall * 0.6 : tall;
                const double ww = core ? foot * 0.55 : foot;
                QColor c = core ? QColor(255, 215, 70) : QColor(255, 110, 25);
                /* The silk takes the colour of what lights it: the fountain's
                   uplights, by how bright they are. */
                if (lit.isValid() && litLevel > 0.0)
                {
                    const double m = qBound(0.0, litLevel * (core ? 0.55 : 0.85), 0.9);
                    c = QColor::fromRgbF(float(c.redF() * (1 - m) + lit.redF() * m),
                                         float(c.greenF() * (1 - m) + lit.greenF() * m),
                                         float(c.blueF() * (1 - m) + lit.blueF() * m));
                }
                c.setAlpha(qBound(0, int((core ? 230.0 : 200.0) * level), 255));
                const QVector3D root = base + across * float(u * half * 0.85);
                // The ribbon's two edges, row by row, narrowing to the tip.
                QVector<QVector3D> left, right;
                QVector<double> alpha;
                for (int r = 0; r <= ROWS; ++r)
                {
                    const double f = double(r) / ROWS;
                    const double bend = hh * 0.18 * f * f * noise(t * 2.3 + ph + f * 2.0);
                    const double flick = hh * 0.10 * f * f * noise(t * 4.7 + ph * 1.3);
                    const QVector3D mid = root + QVector3D(0.0f, 0.0f, float(hh * f))
                                          + across * float(bend) + sway * float(flick);
                    const double wd = ww * (1.0 - f) * (1.0 - 0.3 * f);
                    left << mid - across * float(wd);
                    right << mid + across * float(wd);
                    alpha << (1.0 - f) * (1.0 - f * 0.4);
                }
                for (int r = 0; r < ROWS; ++r)
                {
                    const QVector3D q[4] = { left[r], right[r], right[r + 1], left[r + 1] };
                    QPolygonF poly;
                    QVector<double> zs;
                    double zsum = 0.0;
                    for (const QVector3D &w : q)
                    {
                        poly << w2s(w);
                        zs << viewDepth(w) + 2e-4;
                        zsum += zs.last();
                    }
                    emitLight(poly, zsum / 4.0, c, p, zs,
                              QVector<double>({ alpha[r], alpha[r], alpha[r + 1], alpha[r + 1] }));
                }
            }
        }
    }
}

void StructureStudioView::drawStarField(QPainter &p, quint32 fid, const Fixture *fx,
                                        const QByteArray &vals, const QVector3D &apex,
                                        const QVector3D &dir, double halfAngleRad,
                                        const QColor &colour, double level) const
{
    // Not cut off by the unit's share of the light: a 100 lm laser is all there
    // at a third of its dimmer. What is off, the caller doesn't draw.
    if (level <= 0.0 || dir.isNull())
        return;
    const QVector3D d = dir.normalized();
    QVector3D u = QVector3D::crossProduct(d, QVector3D(0, 0, 1));
    if (u.length() < 1e-3f)
        u = QVector3D(1, 0, 0);
    u.normalize();
    const QVector3D v = QVector3D::crossProduct(d, u).normalized();

    const double rate = starTurnRate(fx, vals);
    if (rate != 0.0)
        markOpticsAnimating();
    const double turn = qDegreesToRadians(rate * opticsTime());
    const double k = qBound(0.0, level, 1.0);
    const QColor hsv = colour.toHsv();
    const QColor star = QColor::fromHsvF(qMax(0.0, double(hsv.hsvHueF())), hsv.hsvSaturationF() * 0.9,
                                         qMin(1.0, 0.35 + 0.65 * k));
    QColor ray = colour;
    ray.setAlphaF(qMin(0.3, 0.10 * m_haze * k));

    /* Spread over the disc evenly (a sunflower spiral), each nudged by a hash
       of its index so it reads as a sky, not a pattern -- and the same sky
       every frame, so it never shimmers. */
    static const int N = 260;
    const double spread = qTan(qMin(halfAngleRad, qDegreesToRadians(80.0)));
    QVector<QPointF> pts;
    QVector<double> depths;
    pts.reserve(N);
    depths.reserve(N);
    double depthSum = 0.0;
    for (int i = 0; i < N; ++i)
    {
        double j = qSin((i + 1) * 12.9898 + fid * 78.233) * 43758.5453;
        j -= qFloor(j);
        const double r = spread * qSqrt((i + 0.5) / N) * (0.85 + 0.3 * j);
        const double a = i * 2.399963 + turn + j * 0.5;
        const QVector3D rd = (d + u * float(r * qCos(a)) + v * float(r * qSin(a))).normalized();
        const QVector3D at = apex + rd * float(beamThrow(apex, rd));
        pts << w2s(at);
        const double z = viewDepth(at) + 0.002;
        depths << z;
        depthSum += z;
        if (m_haze > 0.05 && i % 3 == 0)
            emitLine(w2s(apex), w2s(at), viewDepth(apex), viewDepth(at), ray, 0.6, p);
    }
    emitDots(pts, depthSum / N, 1.6, star, p, depths);
}

void StructureStudioView::drawBeamCone(QPainter &p, const QVector3D &apex,
                                      const QVector3D &dir, double halfAngleRad,
                                      const QColor &colour, double level,
                                      double haze, const BeamOptics::Optics *optics,
                                      bool throwsShadow) const
{
    const bool gobo = optics != nullptr && !optics->mask.isNull();
    if (level <= 0.004 || dir.isNull())
        return;

    const QVector3D d = dir.normalized();
    /* Out to whatever it actually lands on -- NOT to what it is aimed at.
     *
       A target is a point in the air, not a surface. This used to end the cone
       at the subject, to stop follow-spots aimed up at chest height sailing
       eight metres on into a wash; but light does not stop where it is
       pointed ("why does the beam end on the target .. it won't in reality").
       A beam through a subject carries on to the floor, the set, or into the
       room, and fades out on its own when it meets nothing. */
    /* Did it land on something, or is it thrown into the room? A beam that
       lands keeps its strength to the surface -- a few metres of air takes
       very little out of it -- and puts a pool where it arrives. One thrown
       into the air has nothing to stop it, so it has to fade out on its own,
       or it ends in a hard disc hanging in space. */
    bool lands = false;
    QVector3D landNormal(0, 0, 1);
    int axisSurface = 0;
    const double len = beamThrow(apex, d, &lands, &landNormal, &axisSurface);

    /* A pool lies just off its surface, toward the eye -- unless it is on the
       far side of a cloth. A drape has no thickness, so a pool on its back
       (steps lighting it from upstage) lifted toward the eye sat in front of
       the cloth and showed through it. On the far side it sinks instead. */
    const Trig &tr = angledTrig();
    const QVector3D eye(float(tr.sA * tr.cE), float(tr.cA * tr.cE), float(tr.sE));
    MonitorProperties *props = m_doc->monitorProperties();
    auto poolLift = [&](int surface, const QVector3D &normal) {
        if (surface < 0 && QVector3D::dotProduct(normal, eye) < 0.0f)
        {
            const Scenery *sc = props->scenery(quint32(-1 - surface));
            if (sc != nullptr && !sc->isSeeThrough())
                return -1e-4;
        }
        return 1e-4;
    };
    const double axisLift = poolLift(axisSurface, landNormal);

    /* Brighter in a dark room, which is both true and useful: at work light you
       want to see the rig, at blackout you want to see the light. */
    const double room = 1.25 - 0.65 * m_ambient;

    /* Strictly PROPORTIONAL to the level, with no floor under it. There used
       to be a constant 22 in here, which meant a head at 3% threw a beam that
       measured 40 against a full beam's 78 -- it barely dimmed at all and then
       snapped off at zero. */
    /* Emitted as LIGHT (see ZRaster::light), which adds up and rolls off short
       of white: layered instead, stacked beams converged on their colour, and
       for white that was a solid glare ("blue worked great .. white .. does
       not .. it's too overdriven"). @p haze shares the glow of beams that
       share their air. */
    /* A gobo stops most of the light: the air carries what it lets through
       (the pool below shows WHERE). */
    /* A flood spreads the same light over far more of the room than a spot:
       its glow and its pool are that much fainter (spreadFactor()). Thirty-
       two 150-degree bars at full drew as thirty-two spots and washed the
       whole view out white. */
    const double spread = spreadFactor(halfAngleRad);
    const double baseA = 95.0 * level * room * spread * qBound(0.0, haze, 1.0) * m_haze
                         * (gobo ? qBound(0.05, optics->coverage, 1.0) : 1.0);
    const double poolA = 130.0 * level * room * spread;
    /* A gobo's pattern has to read on what it lands on ("set a gobo on a
       spot and I don't see it on the back drop").
     *
       Light is laid over the frame by Screen, which adds less the lighter
       the surface already is: on a pale cyc in house light (about 60% grey)
       a pool added well under half what it did on the dark deck, and a
       gobo -- which takes most of that light away -- was lost on the cloth
       while the same spot's gobo read on the floor. A gobo's pool on a
       piece of scenery is made stronger, by how light the cloth reads in
       this room, so its pattern stands out as it does on the deck.
     *
       Only a gobo's, and never more in all than the open beam: the gain is
       held to what the glass takes away (1 / its coverage), so a gobo pool
       puts no more light on the cloth than the same spot open did. A plain
       pool -- a wash on the cyc, several of them stacked -- is drawn as
       before: lifting those as well drove a lit cyc to a flat white
       (white "too overdriven", above). The deck and floor are dark and
       keep their strength. */
    auto poolColour = [&](int surface) {
        double gain = 1.0;
        if (gobo && surface < 0)
        {
            const Scenery *sc = props->scenery(quint32(-1 - surface));
            if (sc != nullptr && !sc->isSeeThrough())
            {
                // As drawOneStructure() lights it: its colour by the room's light.
                const QColor fill = sceneryPaint(sc).fill;
                const double lit = qMax(fill.redF(), qMax(fill.greenF(), fill.blueF()))
                                   * (0.18 + 0.82 * m_ambient);
                gain = qMin(1.0 / qMax(0.35, 1.0 - lit),
                            1.0 / qBound(0.05, optics->coverage, 1.0));
            }
        }
        QColor c = colour;
        c.setAlpha(qBound(0, int(poolA * gain), 220));
        return c;
    };

    // Where it ends: the pool's shape, and the far end of the cone's outline.
    const QVector<QVector3D> footprint = beamFootprint(apex, d, halfAngleRad, len, lands, landNormal);

    /* How its pool lands ("the XL-450s .. they're profiling as spots, not
       washes"). The beam angle is where a real beam is at half its middle's
       brightness; a wash goes on past it, fading out to its field angle, and
       a profile stops almost at it. So the pool runs out to the field edge
       -- the beam angle times fieldMult -- full in its core and fading to
       nothing at the rim, half way down at the beam angle itself. */
    const double soft = optics != nullptr ? qBound(0.0, optics->softness, 1.5) : 0.0;
    const double fieldMult = 1.0 + 0.4 * soft;
    const double coreR = qMax(0.0, 2.0 / fieldMult - 1.0);  // of the field radius
    auto poolFade = [coreR](double r) {                      // r: 0 axis .. 1 field edge
        if (r <= coreR)
            return 1.0;
        return qBound(0.0, (1.0 - r) / qMax(1e-6, 1.0 - coreR), 1.0);
    };

    /* ONE polygon, faded along its length by per-vertex alpha.
     *
       This was sixteen constant-alpha slices stacked end to end, and every seam
       between them read as a ring drawn across the beam -- "the light cone
       looks kinda weird with the multiple circles on a cone". Alpha interpolates
       across a polygon exactly as depth does, so the whole cone is one
       primitive with a smooth gradient and no seams to see. */
    QVector<HullPt> pts;
    pts.reserve(footprint.size() + 1);
    pts << HullPt{ w2s(apex), 1.0, viewDepth(apex) };

    /* Light spreads, so even a beam that lands thins out along the way; one
       going nowhere has to reach zero by the end or it terminates in mid-air. */
    const double farA = lands ? 0.65 : 0.0;

    /* Each edge of the cone ends at what IT meets first, not on the surface
       the middle of the beam lands on. Followed on to that surface, the edge
       rays of a beam whose middle met a drape ran on down through the risers
       and the stage floor to where the drape would have reached below it.
       Stopped short, a point keeps the fade it had there. */
    const bool levelLook = seenLevel();
    QVarLengthArray<BeamLanding, 64> landings;     // where its rays land, seen level
    if (levelLook && lands)
        landings.append(BeamLanding{ axisSurface, apex + d * float(len) });
    for (const QVector3D &q : footprint)
    {
        QVector3D end = q;
        double a = farA;
        const QVector3D v = q - apex;
        const double run = double(v.length());
        if (run > 1e-6)
        {
            const QVector3D ray = v / float(run);
            bool h = false;
            int s = 0;
            const double t = beamThrow(apex, ray, &h, nullptr, &s);
            if (h && t < run - 1e-3)
            {
                end = apex + ray * float(t);
                a = 1.0 - (1.0 - farA) * (t / run);
            }
            if (h && levelLook)
                landings.append(BeamLanding{ s, end });
        }
        pts << HullPt{ w2s(end), a, viewDepth(end) };
    }

    /* Does ALL of it land on the one surface its middle does? The pool used
       to be wherever the middle of the beam landed, as one oval on that
       surface: a follow-spot whose middle went just past the end of the cyc
       washed none of it, though half the beam was on the cloth ("the spots
       aren't both backwashing"). The edge of the beam is asked too; when its
       rays end on different things -- the cyc and the floor beyond, a deck
       and the floor below its edge -- the pool is laid ray by ray instead,
       each part on what it reaches. */
    const double halfA = qBound(0.005, halfAngleRad * fieldMult, 1.4);
    QVector3D side = QVector3D::crossProduct(QVector3D(0, 0, 1), d);
    if (side.length() < 1e-3f)
        side = QVector3D(1, 0, 0);
    side.normalize();
    const QVector3D up = QVector3D::crossProduct(d, side).normalized();
    auto rayAt = [&](double r, double a) {
        const QVector3D across = side * float(qCos(a)) + up * float(qSin(a));
        return (d * float(qCos(halfA * r)) + across * float(qSin(halfA * r))).normalized();
    };
    bool split = false;
    for (int i = 0; i < 16 && (!split || levelLook); ++i)
    {
        bool h = false;
        int s = 0;
        const QVector3D ray = rayAt(1.0, 2.0 * M_PI * i / 16);
        const double run = beamThrow(apex, ray, &h, nullptr, &s);
        split = split || (h != lands) || (h && s != axisSurface);
        if (h && levelLook)
            landings.append(BeamLanding{ s, apex + ray * float(run) });
    }

    /* A light of a Shadow: whoever stands in it is cut out of its pool,
       which is laid ray by ray for it, in the world. */
    QVector<FigureShadow::Part> bodies;
    if (throwsShadow)
        for (const FigureShadow::Body &b : std::as_const(m_shadowBodies))
            FigureShadow::add(apex, d, halfA, b, bodies);
    split = split || !bodies.isEmpty();
    auto litPiece = [&](const FigureShadow::Corner &a, const FigureShadow::Corner &b, const FigureShadow::Corner &c,
                        double lift, const QColor &lit) {
        const QVector<FigureShadow::Piece> pieces = FigureShadow::cut(a, b, c, apex, bodies);
        for (const FigureShadow::Piece &pc : pieces)
            for (int i = 1; i + 1 < pc.size(); ++i)
                emitLightTri(w2s(pc[0].q), w2s(pc[i].q), w2s(pc[i + 1].q), viewDepth(pc[0].q) + lift,
                             viewDepth(pc[i].q) + lift, viewDepth(pc[i + 1].q) + lift,
                             pc[0].a, pc[i].a, pc[i + 1].a, lit, p);
    };

    /* Seen level -- a side or front elevation -- a riser stands across the
       beam as a flat cut-out, and the light in the air behind it, the side
       away from the lens, is in its shadow: nothing of the cone is drawn
       there, nor over the riser itself (see levelShadows()). */
    const QVector<QPolygonF> shadows = levelLook ? levelShadows(apex, landings.constData(),
                                                                landings.size())
                                                 : QVector<QPolygonF>();

    const QVector<HullPt> hull = convexHullWith(pts);
    if (hull.size() >= 3)
    {
        /* Triangles fanned out from the lens, not one polygon.
         *
           The rasteriser fits a polygon's alpha as a PLANE through its first
           three corners. That is exact for a triangle and wrong for a cone:
           when those corners were all far-end points the fade came out flat,
           and when they straddled the lens it tilted sideways and overshot to
           solid -- which one depended only on which way the beam pointed on
           screen ("some lights are right, some are solid"). Every triangle
           here has the lens at one corner, so each one's fade is exact.
         *
           The lens is either a corner of the outline or inside it (a beam
           pointed at or away from the eye), and a fan from it covers the
           outline exactly once either way. */
        const QPointF lensPx = w2s(apex);
        int lensAt = -1;
        for (int i = 0; i < hull.size(); ++i)
            if (hull.at(i).a >= 1.0 && QLineF(hull.at(i).p, lensPx).length() < 1e-6)
            {
                lensAt = i;
                break;
            }
        QVector<HullPt> rim;
        for (int i = 1; i <= hull.size(); ++i)
        {
            const int k = (lensAt < 0) ? (i - 1) : (lensAt + i) % hull.size();
            if (k != lensAt)
                rim << hull.at(k);
        }
        // Round the far end only when the lens is inside; as a corner, the two
        // outline edges through it close the fan and must not be bridged.
        const int spans = (lensAt < 0) ? rim.size() : rim.size() - 1;

        QColor c = colour;
        c.setAlpha(qBound(0, int(baseA), 190));
        /* Each corner at its own depth. One depth for the whole beam -- its
           middle -- put a beam thrown away from the eye BEHIND the deck it
           starts on, so the first metre of it vanished. A triangle's depth is
           exactly a plane, so the lens and each far point can carry their
           real depths. The nudge toward the eye keeps a beam's far end from
           losing a tie with the surface it lands on. */
        const double lift = 2e-4;
        const double lensZ = viewDepth(apex) + lift;
        for (int i = 0; i < spans; ++i)
        {
            const HullPt &a = rim.at(i);
            const HullPt &b = rim.at((i + 1) % rim.size());
            if (shadows.isEmpty())
                emitLightTri(lensPx, a.p, b.p, lensZ, a.z + lift, b.z + lift,
                             1.0, a.a, b.a, c, p);
            else
                emitLightTriOutside(LitCorner{ lensPx, lensZ, 1.0 },
                                    LitCorner{ a.p, a.z + lift, a.a },
                                    LitCorner{ b.p, b.z + lift, b.a }, shadows, c, p);
        }
    }

    /* The pool, only where the beam actually arrives on something -- lying ON
       that surface, so each point carries its own depth: an oval a couple of
       metres long spans real depth, and one number for all of it sank the far
       end into the deck. */
    if (split)
    {
        /* A mesh of rays across the beam, each thrown to whatever it meets.
           A cell whose corners all land on the same surface is lit whole; one
           across an edge is cut along it (layPoolEdges()), so the pool stops
           at the cyc's edge or the deck's, and goes on on the next thing. A
           gobo's mask still says how much each point gets. */
        /* As fine as it shows: the cells only need to be small ON SCREEN.
           A pool a few dozen pixels across -- most of them, in a whole-rig
           view -- was 960 triangles at the finest grid, and a lit rig's
           frame was mostly these. Sized from the pool's reach on screen, a
           close-up still gets the full grid (and a gobo always does). */
        int RINGS = 16, SECTORS = 48;
        if (!gobo)
        {
            const QPointF c = w2s(apex + d * float(len));
            double reach = 0.0;
            for (const QVector3D &q : footprint)
                reach = qMax(reach, QLineF(c, w2s(q)).length());
            reach *= fieldMult;                       // out to the field edge
            RINGS = qBound(4, int(reach / 20.0), 8);
            SECTORS = qBound(16, int(2.0 * M_PI * reach / 20.0), 32);
        }
        const int N = (RINGS + 1) * SECTORS;
        QVector<QPointF> px(N);
        QVector<double> pz(N), pt(N);
        QVector<int> surf(N);
        QVector<bool> landed(N);
        /* Where the mesh lands is kept from frame to frame, like each ray
           (m_throws): a beam that hasn't moved lands where it did, and only
           its projection to the screen is asked again. A gobo's mask can
           turn: how much light each point gets is asked every frame. */
        auto fadeAt = [&](double r, double a) {
            const double rs = qMin(r, 0.985);
            return gobo ? BeamOptics::sample(optics->mask, rs * qCos(a), rs * qSin(a))
                        : poolFade(r);
        };
        const bool keep = m_decksValid && !s_referenceThrows;
        const BeamMesh *kept = nullptr;
        QVector<QVector3D> meshQ;           // where each ray landed, in the world
        QVector<PoolPoint> edge;            // the cells cut along an edge
        QSet<QPair<int, int>> poked;        // and those a corner pokes into
        BeamMeshKey key;
        if (keep)
        {
            key = BeamMeshKey{ { apex.x(), apex.y(), apex.z(), d.x(), d.y(), d.z(),
                                 float(halfA), float(coreR) }, RINGS, SECTORS };
            auto it = m_beamMeshes.constFind(key);
            if (it != m_beamMeshes.constEnd())
                kept = &it.value();
        }
        if (kept != nullptr)
        {
            // Marked as used now, or -- on a drawing thread -- once all are done.
            if (s_emit != nullptr)
                s_emit->meshHits << kept;
            else
                const_cast<BeamMesh *>(kept)->frame = m_throwFrame;
            for (int k = 0; k < N; ++k)
            {
                px[k] = w2s(kept->q.at(k));
                pz[k] = viewDepth(kept->q.at(k)) + poolLift(kept->surf.at(k), kept->normal.at(k));
            }
            surf = kept->surf;
            landed = kept->landed;
            for (int k = 0; k < N; ++k)
                pt[k] = fadeAt(double(k / SECTORS) / RINGS, 2.0 * M_PI * (k % SECTORS) / SECTORS);
            meshQ = kept->q;
            edge = kept->edge;
            poked = kept->poked;
        }
        else
        {
            /* Its rays only meet what stands in the beam, and it is the mesh
               that is kept: a moving beam's rays are never thrown twice. */
            const BeamField field = beamField(apex, d, halfA);
            const BeamField *within = keep ? &field : nullptr;
            BeamMesh fresh;
            fresh.q.resize(N);
            fresh.normal.resize(N);
            for (int ri = 0; ri <= RINGS; ++ri)
                for (int si = 0; si < SECTORS; ++si)
                {
                    const double r = double(ri) / RINGS;
                    const double a = 2.0 * M_PI * si / SECTORS;
                    const QVector3D ray = (ri == 0) ? d : rayAt(r, a);
                    bool h = false;
                    int sf = 0;
                    QVector3D nrm(0, 0, 1);
                    const double run = beamThrowUncached(apex, ray, &h, &nrm, &sf, false, within);
                    const QVector3D q = apex + ray * float(run);
                    const int k = ri * SECTORS + si;
                    fresh.q[k] = q;
                    fresh.normal[k] = nrm;
                    px[k] = w2s(q);
                    pz[k] = viewDepth(q) + poolLift(sf, nrm);
                    surf[k] = sf;
                    landed[k] = h;
                    pt[k] = fadeAt(r, a);
                }
            fresh.surf = surf;
            fresh.landed = landed;
            layPoolEdges(apex, RINGS, SECTORS, field, within, fresh);
            edge = fresh.edge;
            poked = fresh.poked;
            if (keep)
            {
                fresh.frame = m_throwFrame;
                if (s_emit != nullptr)
                    s_emit->newMeshes << qMakePair(key, fresh);
                else
                    m_beamMeshes.insert(key, fresh);
            }
            meshQ = fresh.q;
        }
        if (levelLook)
            for (int k = 0; k < N; ++k)
                if (landed[k] && pt[k] >= 0.04)
                    landings.append(BeamLanding{ surf[k], meshQ.at(k) });
        /* Each surface's own strength (poolColour()), worked out once. A
           cell lies on one surface: tri() leaves out any whose corners land
           on different ones, so its first corner's surface is all of it. */
        QVarLengthArray<QPair<int, QColor>, 4> cellCols;
        auto cellColFor = [&](int surface) {
            for (const auto &sc : cellCols)
                if (sc.first == surface)
                    return sc.second;
            cellCols.append(qMakePair(surface, poolColour(surface)));
            return cellCols.last().second;
        };
        auto tri = [&](int i, int j, int k) {
            if (!landed[i] || !landed[j] || !landed[k])
                return;
            if (surf[i] != surf[j] || surf[i] != surf[k])
                return;                                   // cut along the edge, below
            if (!poked.isEmpty() && poked.contains(qMakePair(i, k)))
                return;                                   // so is this one
            if (pt[i] < 0.04 && pt[j] < 0.04 && pt[k] < 0.04)
                return;                                   // all metal here
            if (!bodies.isEmpty())
            {
                litPiece({ meshQ.at(i), pt[i] }, { meshQ.at(j), pt[j] }, { meshQ.at(k), pt[k] },
                         pz[i] - viewDepth(meshQ.at(i)), cellColFor(surf[i]));
                return;
            }
            emitLightTri(px[i], px[j], px[k], pz[i], pz[j], pz[k],
                         pt[i], pt[j], pt[k], cellColFor(surf[i]), p);
        };
        for (int ri = 0; ri < RINGS; ++ri)
            for (int si = 0; si < SECTORS; ++si)
            {
                const int s1 = (si + 1) % SECTORS;
                const int i00 = ri * SECTORS + si, i01 = ri * SECTORS + s1;
                const int i10 = (ri + 1) * SECTORS + si, i11 = (ri + 1) * SECTORS + s1;
                if (ri > 0)
                    tri(i00, i10, i01);
                tri(i01, i10, i11);
            }
        auto fadeOf = [&](const PoolPoint &at) {
            return pt.at(at.of[0]) * double(at.part[0]) + pt.at(at.of[1]) * double(at.part[1])
                   + pt.at(at.of[2]) * double(at.part[2]);
        };
        for (int i = 0; i + 2 < edge.size(); i += 3)
        {
            const PoolPoint &a = edge.at(i), &b = edge.at(i + 1), &c = edge.at(i + 2);
            const double fa = fadeOf(a), fb = fadeOf(b), fc = fadeOf(c);
            if (fa < 0.04 && fb < 0.04 && fc < 0.04)
                continue;
            if (!bodies.isEmpty())
            {
                litPiece({ a.q, fa }, { b.q, fb }, { c.q, fc }, poolLift(a.surf, a.normal), cellColFor(a.surf));
                continue;
            }
            emitLightTri(w2s(a.q), w2s(b.q), w2s(c.q),
                         viewDepth(a.q) + poolLift(a.surf, a.normal),
                         viewDepth(b.q) + poolLift(b.surf, b.normal),
                         viewDepth(c.q) + poolLift(c.surf, c.normal),
                         fa, fb, fc, cellColFor(a.surf), p);
        }
    }
    else if (lands && gobo)
    {
        /* "set a gobo and projected on the cyc .. and it's not visible." The
           pool is the gobo's image, so it is drawn as a mesh of small cells
           on the surface, each as bright as the mask lets through at that
           point of the beam -- the same edge rays as the plain pool, at a
           fraction of the cone's angle, so it lies on the cyc or the deck
           exactly where the plain one would. */
        static const int RINGS = 16, SECTORS = 48;
        const QVector3D ln = landNormal.isNull() ? QVector3D(0, 0, 1) : landNormal.normalized();
        const double planeD = double(QVector3D::dotProduct(d * float(len), ln));
        const double maxRun = qMin(24.0, len * 4.0);
        auto landAt = [&](double r, double a) {
            const QVector3D ray = rayAt(r, a);
            double run = maxRun;
            const double approach = double(QVector3D::dotProduct(ray, ln));
            if (planeD * approach > 1e-8)
                run = qMin(maxRun, planeD / approach);
            return apex + ray * float(qMax(0.0, run));
        };
        /* The grid of landed points, ring by ring (ring 0 is the axis), each
           with how much light the mask lets through THERE. Alpha is carried
           per corner and each cell is two triangles, whose fade the
           rasteriser fits exactly -- so a gobo's edges come out smooth rather
           than stepped at the cell size. */
        const int N = (RINGS + 1) * SECTORS;
        QVector<QPointF> px(N);
        QVector<double> pz(N), pt(N);
        for (int ri = 0; ri <= RINGS; ++ri)
            for (int si = 0; si < SECTORS; ++si)
            {
                const double r = double(ri) / RINGS;
                const double a = 2.0 * M_PI * si / SECTORS;
                const QVector3D q = landAt(r, a);
                const int k = ri * SECTORS + si;
                px[k] = w2s(q);
                pz[k] = viewDepth(q) + axisLift;
                // Just inside the rim, so the outer ring isn't sampled dark.
                const double rs = qMin(r, 0.985);
                pt[k] = BeamOptics::sample(optics->mask, rs * qCos(a), rs * qSin(a));
            }
        const QColor cellCol = poolColour(axisSurface);
        auto tri = [&](int i, int j, int k) {
            if (pt[i] < 0.04 && pt[j] < 0.04 && pt[k] < 0.04)
                return;                                   // all metal here
            emitLightTri(px[i], px[j], px[k], pz[i], pz[j], pz[k],
                         pt[i], pt[j], pt[k], cellCol, p);
        };
        for (int ri = 0; ri < RINGS; ++ri)
            for (int si = 0; si < SECTORS; ++si)
            {
                const int s1 = (si + 1) % SECTORS;
                const int i00 = ri * SECTORS + si, i01 = ri * SECTORS + s1;
                const int i10 = (ri + 1) * SECTORS + si, i11 = (ri + 1) * SECTORS + s1;
                if (ri > 0)                    // ring 0 is one point: one triangle
                    tri(i00, i10, i01);
                tri(i01, i10, i11);
            }
    }
    else if (lands)
    {
        /* The core at full, then rings fading out to the field edge: a few
           triangles a ring with their alpha per corner, which the rasteriser
           fades smoothly -- far cheaper than the gobo's mesh, which a plain
           pool doesn't need. */
        const QColor poolCol = poolColour(axisSurface);
        const double fieldHalf = halfAngleRad * fieldMult;
        static const double kRings[] = { 0.0, 0.5, 1.0 };   // of the fade, core to rim
        QVector<QVector<QPointF>> ringPx;
        QVector<QVector<double>> ringZ;
        QVector<double> ringA;
        for (double f : kRings)
        {
            const double r = coreR + (1.0 - coreR) * f;
            const QVector<QVector3D> ring = (f == 0.0 && coreR >= 0.999)
                ? footprint : beamFootprint(apex, d, fieldHalf * r, len, lands, landNormal);
            QVector<QPointF> px;
            QVector<double> zs;
            for (const QVector3D &q : ring)
            {
                px << w2s(q);
                zs << viewDepth(q) + axisLift;
            }
            ringPx << px;
            ringZ << zs;
            ringA << poolFade(r);
        }
        // The core.
        {
            double sum = 0.0;
            for (double z : ringZ.first())
                sum += z;
            emitLight(QPolygonF(ringPx.first()), sum / qMax(1, ringZ.first().size()),
                      poolCol, p, ringZ.first());
        }
        // The fade, ring to ring.
        for (int k = 0; k + 1 < ringPx.size(); ++k)
        {
            const QVector<QPointF> &in = ringPx.at(k), &out = ringPx.at(k + 1);
            const QVector<double> &zi = ringZ.at(k), &zo = ringZ.at(k + 1);
            const int n = qMin(in.size(), out.size());
            for (int i = 0; i < n; ++i)
            {
                const int j = (i + 1) % n;
                emitLightTri(in[i], in[j], out[i], zi[i], zi[j], zo[i],
                             ringA[k], ringA[k], ringA[k + 1], poolCol, p);
                emitLightTri(in[j], out[j], out[i], zi[j], zo[j], zo[i],
                             ringA[k], ringA[k + 1], ringA[k + 1], poolCol, p);
            }
        }
    }

    /* Seen level, the top of a riser and the face it is lit on are edges:
       the pool on them has no area to show. The wash is drawn as a band
       just inside each edge the beam reaches, as far along it as it does. */
    if (levelLook)
    {
        /* Brighter than the pool it stands for: the whole of that pool is
           seen edge-on, packed into the band. */
        QColor bandCol = colour;
        bandCol.setAlpha(qBound(0, int(3.0 * poolA), 230));
        drawLevelWash(landings.constData(), landings.size(), bandCol, p);
    }
}

void StructureStudioView::layPoolEdges(const QVector3D &apex, int rings, int sectors,
                                       const BeamField &set, const BeamField *field,
                                       BeamMesh &mesh) const
{
    static const int NOWHERE = std::numeric_limits<int>::min();
    static const double CLOSE = 1.0 / 128.0;    // of a cell: how near an edge is found
    static const int GUESSES = 6;       // tries at an edge from the faces, then by halves
    static const int DEPTH = 2;         // cells quartered twice round a corner
    static const int MOST_RUNS = 5;     // surfaces followed along one side

    // A corner: its ray (not of unit length between two others) and landing.
    struct Node { QVector3D ray; PoolPoint at; };
    /* What a cell's side crosses, in order from its lower corner: one surface
       after another, each from its first point to its last. */
    struct Run { PoolPoint from, to; };
    // A platform block's face that ends on the way, and at which of its ends.
    struct End { int surf, end; };
    struct Side { QVarLengthArray<Run, 6> runs; QVarLengthArray<End, 4> ends; };

    const int count = mesh.q.size();
    QVector<Node> nodes(count);
    for (int k = 0; k < count; ++k)
    {
        nodes[k].ray = (mesh.q.at(k) - apex).normalized();
        nodes[k].at.q = mesh.q.at(k);
        nodes[k].at.normal = mesh.normal.at(k);
        nodes[k].at.surf = mesh.landed.at(k) ? mesh.surf.at(k) : NOWHERE;
        nodes[k].at.of[0] = k;
        nodes[k].at.part[0] = 1.0f;
    }

    // @p much of what makes @p from, added to @p at: three corners at most.
    auto addShare = [](PoolPoint &at, const PoolPoint &from, float much) {
        for (int k = 0; k < 3; ++k)
        {
            if (from.part[k] == 0.0f)
                continue;
            int to = 0;
            while (to < 2 && at.part[to] != 0.0f && at.of[to] != from.of[k])
                ++to;
            at.of[to] = from.of[k];
            at.part[to] += from.part[k] * much;
        }
    };
    auto between = [&](int i, int j, double t) {
        const PoolPoint &one = nodes.at(i).at, &other = nodes.at(j).at;
        const QVector3D dir = (nodes.at(i).ray * float(1.0 - t) + nodes.at(j).ray * float(t)).normalized();
        bool h = false;
        PoolPoint at;
        const double run = beamThrowUncached(apex, dir, &h, &at.normal, &at.surf, false, field);
        at.q = apex + dir * float(run);
        if (!h)
            at.surf = NOWHERE;
        // Its share of the cell's corners: a side's ends have three at most.
        for (int k = 0; k < 3; ++k)
        {
            at.of[k] = one.of[k];
            at.part[k] = one.part[k] * float(1.0 - t);
        }
        addShare(at, other, float(t));
        return at;
    };
    auto planeOff = [&](const PoolPoint &at) { return QVector3D::dotProduct(at.normal, at.q - apex); };
    /* A platform block's face, as the rays from the apex see it: in the
       platform's own plan frame its ends are straight. Few are asked for, over
       and over. */
    struct Face
    {
        int surf;
        bool straight;                  // a platform's, without a rounded front
        int flat;                       // the axis it faces along
        double off;                     // from the apex, along that axis
        double ends[3][2];              // from the apex too, low and high
        double ux, uy, vx, vy;          // the plan frame's two axes
    };
    QVarLengthArray<Face, 16> faces;
    auto faceOf = [&](int surface) -> const Face & {
        for (const Face &f : std::as_const(faces))
            if (f.surf == surface)
                return f;
        Face f{};
        f.surf = surface;
        StagePlatform *pl = nullptr;
        StagePlatform::Block bk{ 0, 0, 0, 0, 0 };
        double baseZ = 0.0;
        int face = 0;
        f.straight = surface != NOWHERE && deckBlock(surface, &pl, &bk, &baseZ, &face) && !pl->hasRoundedFront();
        if (f.straight)
        {
            const QPointF o = pl->toLocal(QPointF(double(apex.x()), double(apex.y())));
            const QPointF u = pl->toLocal(QPointF(double(apex.x()) + 1.0, double(apex.y()))) - o;
            const QPointF v = pl->toLocal(QPointF(double(apex.x()), double(apex.y()) + 1.0)) - o;
            f.ux = u.x();
            f.uy = u.y();
            f.vx = v.x();
            f.vy = v.y();
            f.ends[0][0] = double(bk.x0) - o.x();
            f.ends[0][1] = double(bk.x1) - o.x();
            f.ends[1][0] = double(bk.y0) - o.y();
            f.ends[1][1] = double(bk.y1) - o.y();
            f.ends[2][0] = baseZ - double(apex.z());
            f.ends[2][1] = baseZ + double(bk.height) - double(apex.z());
            // rayIntoBlock()'s faces: 0 top, 1 bottom, 2/3 the x sides, 4/5 the y ends.
            f.flat = face < 2 ? 2 : (face < 4 ? 0 : 1);
            f.off = f.ends[f.flat][face == 0 || face == 3 || face == 5 ? 1 : 0];
        }
        faces.append(f);
        return faces.last();
    };
    /* Where, from corner i (0) to corner j (1), the rays run off the end of a
       platform block's face: the place nearest @p want between @p lo and
       @p hi, or -1. @p which: the axis of its plan frame times two, one more
       for the far end. */
    auto faceEnd = [&](int surface, int i, int j, double lo, double hi, double want, int *which) {
        const Face &f = faceOf(surface);
        if (!f.straight)
            return -1.0;
        const QVector3D &ri = nodes.at(i).ray, &rj = nodes.at(j).ray;
        const double from[3] = { double(ri.x()) * f.ux + double(ri.y()) * f.vx,
                                 double(ri.x()) * f.uy + double(ri.y()) * f.vy, double(ri.z()) };
        const double last[3] = { double(rj.x()) * f.ux + double(rj.y()) * f.vx,
                                 double(rj.x()) * f.uy + double(rj.y()) * f.vy, double(rj.z()) };
        double best = -1.0;
        for (int k = 0; k < 3; ++k)
        {
            if (k == f.flat)
                continue;
            for (int upperEnd = 0; upperEnd < 2; ++upperEnd)
            {
                const double end = f.ends[k][upperEnd];
                const double g0 = from[k] * f.off - end * from[f.flat];
                const double g1 = last[k] * f.off - end * last[f.flat];
                if (qAbs(g0 - g1) < 1e-12)
                    continue;
                const double m = g0 / (g0 - g1);
                if (m >= lo && m <= hi && (best < 0.0 || qAbs(m - want) < qAbs(best - want)))
                {
                    best = qMax(0.0, m);
                    *which = k * 2 + upperEnd;
                }
            }
        }
        return best;
    };
    // Where the planes of two landings meet, from corner i to corner j, or -1.
    auto planesMeet = [&](const PoolPoint &one, const PoolPoint &other, int i, int j, double lo, double hi) {
        if (one.surf == NOWHERE || other.surf == NOWHERE)
            return -1.0;
        const QVector3D apart = other.normal * planeOff(one) - one.normal * planeOff(other);
        const double f0 = QVector3D::dotProduct(nodes.at(i).ray, apart);
        const double f1 = QVector3D::dotProduct(nodes.at(j).ray, apart);
        const double m = qAbs(f0 - f1) > 1e-9 ? f0 / (f0 - f1) : -1.0;
        return m >= lo && m <= hi ? qMax(0.0, m) : -1.0;
    };
    // Two cells share a side, and quartered ones its middle: found once.
    std::deque<Side> found;             // never moved: sides points into it
    QHash<quint64, const Side *> sides;
    QHash<quint64, int> middles;
    auto sideKey = [](int i, int j) { return (quint64(qMin(i, j)) << 32) | quint64(qMax(i, j)); };
    // From @p at, @p t of the way from corner i to j, on to @p end at @p until.
    auto follow = [&](int i, int j, PoolPoint at, double t, const PoolPoint &end, double until, Side &out) {
        while (at.surf != end.surf && out.runs.size() < MOST_RUNS)
        {
            // Where the surface it is on now gives way to the next.
            Run run{ at, at };
            PoolPoint past = end;
            double lo = t, hi = until;
            for (int tries = 0; hi - lo > CLOSE * 1.001; ++tries)
            {
                /* A face's own end, or the line where two surfaces meet, is
                   most often where it is: a ray to each side of that place
                   says so, where halving takes seven. */
                double m = (lo + hi) / 2.0;
                for (int k = 0; k < 3 && tries < GUESSES; ++k)
                {
                    int which = 0;
                    const double guess = k == 0 ? faceEnd(at.surf, i, j, lo, hi, lo, &which)
                                       : k == 1 ? faceEnd(past.surf, i, j, lo, hi, hi, &which)
                                                : planesMeet(run.to, past, i, j, lo, hi);
                    if (guess < 0.0)
                        continue;
                    if (guess - CLOSE / 2.0 > lo)
                        m = guess - CLOSE / 2.0;
                    else if (guess + CLOSE / 2.0 < hi)
                        m = guess + CLOSE / 2.0;
                    else
                        continue;
                    break;
                }
                const PoolPoint p = between(i, j, m);
                if (p.surf == at.surf)
                {
                    lo = m;
                    run.to = p;
                }
                else
                {
                    hi = m;
                    past = p;
                }
            }
            /* The last step, up to the edge itself: a hair short of it, single
               pixels stayed dark, a dotted line along the edge. Either the
               two surfaces meet there, as in a riser's inner corner, or one
               of them ends. */
            double edge = -1.0;
            for (const PoolPoint *one : { &run.to, &past })
            {
                int which = 0;
                const double m = faceEnd(one->surf, i, j, lo - 1e-3, hi + 1e-3, (lo + hi) / 2.0, &which);
                if (m < 0.0)
                    continue;
                out.ends.append(End{ one->surf, which });
                if (edge < 0.0)
                    edge = m;
            }
            if (edge < 0.0)
                edge = planesMeet(run.to, past, i, j, lo - 1e-3, hi + 1e-3);
            if (edge >= 0.0)
            {
                const QVector3D ray = nodes.at(i).ray * float(1.0 - edge) + nodes.at(j).ray * float(edge);
                for (PoolPoint *one : { &run.to, &past })
                {
                    const float toward = QVector3D::dotProduct(one->normal, ray);
                    if (one->surf != NOWHERE && qAbs(toward) > 1e-6f)
                        one->q = apex + ray * (planeOff(*one) / toward);
                }
            }
            out.runs.append(run);
            at = past;
            t = hi;
        }
        if (at.surf == end.surf)
            out.runs.append(Run{ at, end });
    };
    auto side = [&](int i, int j) -> const Side & {       // i < j
        const quint64 key = sideKey(i, j);
        auto it = sides.constFind(key);
        if (it != sides.constEnd())
            return *it.value();
        Side &out = found.emplace_back();
        follow(i, j, nodes.at(i).at, 0.0, nodes.at(j).at, 1.0, out);
        sides.insert(key, &out);
        return out;
    };
    auto middle = [&](int i, int j) {
        const quint64 key = sideKey(i, j);
        auto it = middles.constFind(key);
        if (it != middles.constEnd())
            return it.value();
        Node n;
        n.at = between(i, j, 0.5);
        n.ray = (nodes.at(i).ray + nodes.at(j).ray) / 2.0f;
        nodes.append(n);
        middles.insert(key, int(nodes.size() - 1));
        return int(nodes.size() - 1);
    };

    /* A block's corner can poke through a side whose two ends land on the same
       thing, and nothing above would look there. So each corner in the beam
       is asked for: where its three edges cross the sides round it, and
       whether something else is met between two of them. */
    QSet<quint64> poked;
    auto poke = [&](const QVector3D &corner, const QVector3D (&edges)[3], int i, int j) {
        const quint64 key = sideKey(i, j);
        if (i > j)
            std::swap(i, j);
        if (nodes.at(i).at.surf != nodes.at(j).at.surf || poked.contains(key))
            return;
        const QVector3D &ri = nodes.at(i).ray, &rj = nodes.at(j).ray;
        const QVector3D flat = QVector3D::crossProduct(ri, rj);
        const QVector3D ni = QVector3D::crossProduct(rj, flat), nj = QVector3D::crossProduct(ri, flat);
        QVarLengthArray<double, 3> at;                    // in order, the least first
        for (const QVector3D &e : edges)
        {
            const double along = QVector3D::dotProduct(flat, e);
            if (along == 0.0)
                continue;
            const double u = -double(QVector3D::dotProduct(flat, corner - apex)) / along;
            if (u < 0.0 || u > 1.0)
                continue;
            const QVector3D w = corner + e * float(u) - apex;
            const double wi = QVector3D::dotProduct(w, ni) / QVector3D::dotProduct(ri, ni);
            const double wj = QVector3D::dotProduct(w, nj) / QVector3D::dotProduct(rj, nj);
            if (!(wi > 0.0 && wj > 0.0))
                continue;
            const double m = wj / (wi + wj);
            int k = 0;
            while (k < at.size() && at[k] < m)
                ++k;
            at.insert(k, m);
        }
        for (int k = 0; k + 1 < at.size(); ++k)
        {
            if (at[k + 1] - at[k] < 1e-3)
                continue;
            const double m = (at[k] + at[k + 1]) / 2.0;
            const PoolPoint mid = between(i, j, m);
            if (mid.surf == nodes.at(i).at.surf)
                continue;
            Side out;
            follow(i, j, nodes.at(i).at, 0.0, mid, m, out);
            // The middle is no end of anything: on from there in one piece.
            const PoolPoint from = out.runs.isEmpty() ? mid : out.runs.last().from;
            Side rest;
            follow(i, j, mid, m, nodes.at(j).at, 1.0, rest);
            if (!out.runs.isEmpty() && !rest.runs.isEmpty())
            {
                out.runs.removeLast();
                rest.runs.first().from = from;
            }
            for (const Run &run : rest.runs)
                out.runs.append(run);
            for (const End &e : rest.ends)
                out.ends.append(e);
            found.push_back(out);
            sides.insert(key, &found.back());
            poked.insert(key);
            return;
        }
    };
    const QVector3D axis = nodes.at(0).ray;
    const QVector3D across = (nodes.at(rings * sectors).ray
                              - axis * QVector3D::dotProduct(nodes.at(rings * sectors).ray, axis)).normalized();
    const QVector3D up = QVector3D::crossProduct(axis, across);
    const double wide = qAcos(qBound(-1.0, double(QVector3D::dotProduct(nodes.at(rings * sectors).ray, axis)), 1.0));
    for (const BeamField::Block &b : set.blocks)
    {
        const StagePlatform *pl = b.deck->platform;
        if (pl->hasRoundedFront())
            continue;
        QVector3D at[8];
        for (int k = 0; k < 8; ++k)
        {
            const QPointF w = pl->toWorld(QPointF(double(k & 1 ? b.block->x1 : b.block->x0),
                                                  double(k & 2 ? b.block->y1 : b.block->y0)));
            at[k] = QVector3D(float(w.x()), float(w.y()),
                              float(b.deck->baseZ) + (k & 4 ? b.block->height : 0.0f));
        }
        for (int k = 0; k < 8; ++k)
        {
            const QVector3D ray = (at[k] - apex).normalized();
            const double r = qAcos(qBound(-1.0, double(QVector3D::dotProduct(ray, axis)), 1.0)) / wide;
            if (!(r < 1.0))
                continue;
            double a = qAtan2(double(QVector3D::dotProduct(ray, up)), double(QVector3D::dotProduct(ray, across)));
            if (a < 0.0)
                a += 2.0 * M_PI;
            const int ri = int(r * rings), si = int(a / (2.0 * M_PI) * sectors) % sectors, s1 = (si + 1) % sectors;
            const QVector3D edges[3] = { at[k ^ 1] - at[k], at[k ^ 2] - at[k], at[k ^ 4] - at[k] };
            const int i00 = ri * sectors + si, i01 = ri * sectors + s1;
            const int i10 = (ri + 1) * sectors + si, i11 = (ri + 1) * sectors + s1;
            if (ri > 0)
                poke(at[k], edges, i00, i01);
            poke(at[k], edges, i00, i10);
            poke(at[k], edges, i01, i11);
            poke(at[k], edges, i10, i11);
            poke(at[k], edges, i01, i10);
        }
    }

    /* The corner of a block's face in the cell between @p a, @p b and @p c:
       one whose face ends two ways on the cell's sides. */
    auto cornerIn = [&](int a, int b, int c, const QVarLengthArray<End, 12> &ends, PoolPoint &out) {
        for (int x = 0; x < ends.size(); ++x)
            for (int y = x + 1; y < ends.size(); ++y)
            {
                if (ends[x].surf != ends[y].surf || ends[x].end / 2 == ends[y].end / 2)
                    continue;
                StagePlatform *pl = nullptr;
                StagePlatform::Block bk{ 0, 0, 0, 0, 0 };
                double baseZ = 0.0;
                int face = 0;
                if (!deckBlock(ends[x].surf, &pl, &bk, &baseZ, &face))
                    continue;
                // The face's own side of the block, and the two ends.
                const int own = face == 0 ? 5 : (face == 1 ? 4 : face - 2);
                double at[3] = { 0.0, 0.0, 0.0 };
                const double bounds[6] = { double(bk.x0), double(bk.x1), double(bk.y0), double(bk.y1),
                                           baseZ, baseZ + double(bk.height) };
                for (const int side : { own, ends[x].end, ends[y].end })
                    at[side / 2] = bounds[side];
                const QPointF w = pl->toWorld(QPointF(at[0], at[1]));
                out.q = QVector3D(float(w.x()), float(w.y()), float(at[2]));
                // Its share of the three corners' rays: all of them, or it lies outside.
                const QVector3D &ra = nodes.at(a).ray, &rb = nodes.at(b).ray, &rc = nodes.at(c).ray;
                const QVector3D ray = out.q - apex;
                double pa = QVector3D::dotProduct(ray, QVector3D::crossProduct(rb, rc));
                double pb = QVector3D::dotProduct(ray, QVector3D::crossProduct(rc, ra));
                double pc = QVector3D::dotProduct(ray, QVector3D::crossProduct(ra, rb));
                const double sum = pa + pb + pc;
                if (qAbs(sum) < 1e-12)
                    continue;
                pa /= sum;
                pb /= sum;
                pc /= sum;
                if (pa < 0.0 || pb < 0.0 || pc < 0.0)
                    continue;
                const int of[3] = { a, b, c };
                const double part[3] = { pa, pb, pc };
                for (int k = 0; k < 3; ++k)
                    out.part[k] = 0.0f;
                for (int k = 0; k < 3; ++k)
                    addShare(out, nodes.at(of[k]).at, float(part[k]));
                return true;
            }
        return false;
    };

    auto cut = [&](auto &&self, int a, int b, int c, int depth) -> void {
        /* Once round the cell, what is crossed on the way. Edges are straight,
           so where a surface is met in one stretch, the points where it is
           come on and left are the corners of the part that lies on it. */
        QVarLengthArray<Run, 16> round;
        QVarLengthArray<End, 12> ends;
        const int corner[4] = { a, b, c, a };
        for (int k = 0; k < 3; ++k)
        {
            const int i = corner[k], j = corner[k + 1];
            if (nodes.at(i).at.surf == nodes.at(j).at.surf && !poked.contains(sideKey(i, j)))
            {
                round.append(Run{ nodes.at(i).at, nodes.at(j).at });
                continue;
            }
            const Side &s = side(qMin(i, j), qMax(i, j));
            const int m = s.runs.size();
            for (int r = 0; r < m; ++r)
                round.append(i < j ? s.runs.at(r) : Run{ s.runs.at(m - 1 - r).to, s.runs.at(m - 1 - r).from });
            for (const End &e : s.ends)
                ends.append(e);
        }
        // Begin where a surface begins, so each stretch is whole.
        const int n = round.size();
        int first = 0;
        while (first < n && round[first].from.surf == round[(first + n - 1) % n].to.surf)
            ++first;
        if (first == n)                                   // all on one after all
            first = 0;
        QVarLengthArray<int, 8> met;                      // each stretch's surface
        bool twice = false;
        for (int k = 0; k < n; ++k)
        {
            const int sf = round[(first + k) % n].from.surf;
            if (!met.isEmpty() && met.last() == sf)
                continue;
            twice = twice || std::find(met.begin(), met.end(), sf) != met.end();
            met.append(sf);
        }
        /* A block's corner in the cell: every part reaches in to it, or to
           where its shadow falls, and is a fan round that point. */
        PoolPoint pivot;
        const bool pivoted = !twice && met.size() <= 3 && cornerIn(a, b, c, ends, pivot);
        /* Two surfaces share one edge, and a strip between two others has
           both its edges here: those are exact. Three that meet in a point (a
           riser's corner) leave a gap round it -- smaller cells there. */
        const bool meets = met.size() > 2 && !twice;
        if (!pivoted && (meets || met.size() > 4) && depth > 0)
        {
            const int mab = middle(a, b), mbc = middle(b, c), mca = middle(c, a);
            const int quarter[4][3] = { { a, mab, mca }, { mab, b, mbc }, { mca, mbc, c }, { mab, mbc, mca } };
            for (const auto &q : quarter)
            {
                if (nodes.at(q[0]).at.surf == nodes.at(q[1]).at.surf
                    && nodes.at(q[1]).at.surf == nodes.at(q[2]).at.surf)
                {
                    if (nodes.at(q[0]).at.surf != NOWHERE)
                        mesh.edge << nodes.at(q[0]).at << nodes.at(q[1]).at << nodes.at(q[2]).at;
                }
                else
                    self(self, q[0], q[1], q[2], depth - 1);
            }
            return;
        }
        QVarLengthArray<int, 8> done;
        for (int sf : met)
        {
            if (sf == NOWHERE || std::find(done.begin(), done.end(), sf) != done.end())
                continue;
            done.append(sf);
            /* Met twice with the same thing in front of it both times, it is
               in two pieces, that thing's shadow between them. */
            bool split = false;
            for (int k = 0; k < n && std::count(met.begin(), met.end(), sf) > 1; ++k)
            {
                const PoolPoint &on = round[(first + k) % n].to, &next = round[(first + k + 1) % n].from;
                if (on.surf == sf && next.surf != sf && next.surf != NOWHERE
                    && std::count(met.begin(), met.end(), next.surf) > 1)
                    split = split || (next.q - apex).length() < (on.q - apex).length() - 1e-3f;
            }
            QVarLengthArray<PoolPoint, 16> part;
            for (int k = 0; k < n; ++k)
            {
                const Run &r = round[(first + k) % n];
                if (r.from.surf != sf)
                {
                    if (split)
                    {
                        for (int m = 1; m + 1 < part.size(); ++m)
                            mesh.edge << part[0] << part[m] << part[m + 1];
                        part.clear();
                    }
                    continue;
                }
                if (part.isEmpty() || part.last().q != r.from.q)
                    part.append(r.from);
                if (r.to.q != r.from.q)
                    part.append(r.to);
            }
            if (pivoted)
            {
                const QVector3D ray = pivot.q - apex;
                const float toward = QVector3D::dotProduct(part[0].normal, ray);
                if (qAbs(toward) > 1e-6f)
                {
                    PoolPoint hub = pivot;
                    hub.q = apex + ray * (planeOff(part[0]) / toward);
                    hub.normal = part[0].normal;
                    hub.surf = sf;
                    for (int k = 0; k + 1 < part.size(); ++k)
                        mesh.edge << hub << part[k] << part[k + 1];
                    // All round it, when the corner lies on this surface alone.
                    if (met.size() == 1)
                        mesh.edge << hub << part[part.size() - 1] << part[0];
                    continue;
                }
            }
            for (int k = 1; k + 1 < part.size(); ++k)
                mesh.edge << part[0] << part[k] << part[k + 1];
        }
    };
    auto cell = [&](int a, int b, int c) {
        const bool whole = nodes.at(a).at.surf == nodes.at(b).at.surf && nodes.at(b).at.surf == nodes.at(c).at.surf;
        const bool in = !poked.isEmpty() && (poked.contains(sideKey(a, b)) || poked.contains(sideKey(b, c))
                                             || poked.contains(sideKey(c, a)));
        if (whole && in)
            mesh.poked.insert(qMakePair(a, c));
        if (!whole || in)
            cut(cut, a, b, c, DEPTH);
    };
    for (int ri = 0; ri < rings; ++ri)
        for (int si = 0; si < sectors; ++si)
        {
            const int s1 = (si + 1) % sectors;
            const int i00 = ri * sectors + si, i01 = ri * sectors + s1;
            const int i10 = (ri + 1) * sectors + si, i11 = (ri + 1) * sectors + s1;
            if (ri > 0)
                cell(i00, i10, i01);
            cell(i01, i10, i11);
        }
}

/*********************************************************************
 * Beams seen level: risers in the way
 *********************************************************************/

bool StructureStudioView::seenLevel() const
{
    /* A side or front elevation: the eye level with the stage, so a riser
       is seen as its upright cross-section. From higher up the depth buffer
       sorts a beam against the risers well enough, and the air above a deck
       -- which a cut-out shadow would take away -- is in plain view. */
    return m_plane == Angled && m_elevationDeg <= kLevelViewDeg;
}

bool StructureStudioView::deckBlock(int surface, StagePlatform **pl, StagePlatform::Block *bk,
                                    double *baseZ, int *face) const
{
    quint32 pid = 0;
    int blockNo = 0, f = 0;
    if (!deckSurfaceParts(surface, pid, blockNo, f))
        return false;
    for (const Deck &deck : decks())
    {
        if (deck.platform == nullptr || deck.platform->id() != pid)
            continue;
        if (blockNo > deck.blocks.size())
            return false;
        *pl = deck.platform;
        *bk = deck.blocks.at(blockNo - 1);
        *baseZ = deck.baseZ;
        if (face != nullptr)
            *face = f;
        return true;
    }
    return false;
}

QVector<QPolygonF> StructureStudioView::levelShadows(const QVector3D &apex,
                                                     const BeamLanding *landings, int count) const
{
    /* Every block the beam meets, as it is seen: its outline on screen and
       everything beyond it as seen from the lens -- the corners pushed out
       along the lines from the lens, far off the screen. Both are convex, so
       the whole is the hull of the two. A lens inside a block's outline (a
       light in or in front of a step) has no "beyond" here: that block is
       left out. */
    QVector<QPolygonF> out;
    QVarLengthArray<int, 16> done;
    const QPointF lens = w2s(apex);
    const double reach = 4.0 * (width() + height());
    for (int i = 0; i < count; ++i)
    {
        const int sf = landings[i].surface;
        quint32 pid = 0;
        int blockNo = 0, face = 0;
        if (!deckSurfaceParts(sf, pid, blockNo, face))
            continue;
        const int block = int(pid) * 64 + blockNo;
        if (std::find(done.begin(), done.end(), block) != done.end())
            continue;
        done.append(block);

        StagePlatform *pl = nullptr;
        StagePlatform::Block bk{ 0, 0, 0, 0, 0 };
        double baseZ = 0.0;
        if (!deckBlock(sf, &pl, &bk, &baseZ))
            continue;
        QVector3D c[8];
        boxCorners(c, bk.x0, bk.y0, float(baseZ), bk.x1, bk.y1, float(baseZ) + bk.height);
        turnCorners(c, pl);
        QVector<HullPt> box;
        for (const QVector3D &w : c)
            box << HullPt{ w2s(w), 0.0 };
        const QVector<HullPt> outline = convexHullWith(box);
        if (outline.size() < 3 || pointInConvex(outline, lens))
            continue;
        QVector<HullPt> pts = outline;
        for (const HullPt &h : outline)
        {
            const QPointF v = h.p - lens;
            const double l = qSqrt(QPointF::dotProduct(v, v));
            if (l > 1e-6)
                pts << HullPt{ h.p + v * (reach / l), 0.0 };
        }
        QPolygonF shade;
        for (const HullPt &h : convexHullWith(pts))
            shade << h.p;
        out << shade;
    }
    return out;
}

void StructureStudioView::drawLevelWash(const BeamLanding *landings, int count,
                                        const QColor &colour, QPainter &p) const
{
    const QVector3D eye = toViewer();
    const double band = qBound(3.0, 0.06 * m_scale, 8.0);   // px into the block
    QVarLengthArray<int, 16> done;
    for (int i = 0; i < count; ++i)
    {
        const int sf = landings[i].surface;
        if (std::find(done.begin(), done.end(), sf) != done.end())
            continue;
        done.append(sf);
        StagePlatform *pl = nullptr;
        StagePlatform::Block bk{ 0, 0, 0, 0, 0 };
        double baseZ = 0.0;
        int face = 0;
        if (!deckBlock(sf, &pl, &bk, &baseZ, &face))
            continue;
        const QVector3D n = blockFaceNormal(pl, face);
        // A face turned to the eye shows its pool as it is.
        if (qAbs(QVector3D::dotProduct(n, eye)) > 0.25f)
            continue;
        if (QVector3D::dotProduct(n, eye) < -1e-3f && face != 0)
            continue;          // the far side of the block: hidden by it anyway

        // Into the block, on screen; the face runs across that.
        const QVector3D at = landings[i].at;
        QPointF in = w2s(at) - w2s(at + n * 0.1f);
        const double inLen = qSqrt(QPointF::dotProduct(in, in));
        if (inLen < 1e-6)
            continue;
        in /= inLen;
        const QPointF along(-in.y(), in.x());
        const QPointF o = w2s(at);
        double lo = 0.0, hi = 0.0;
        for (int k = i; k < count; ++k)
        {
            if (landings[k].surface != sf)
                continue;
            const double s = QPointF::dotProduct(w2s(landings[k].at) - o, along);
            lo = qMin(lo, s);
            hi = qMax(hi, s);
        }
        if (hi - lo < 1.0)
            continue;

        // On the block's nearest face: that is what shows where the band is.
        QVector3D c[8];
        boxCorners(c, bk.x0, bk.y0, float(baseZ), bk.x1, bk.y1, float(baseZ) + bk.height);
        turnCorners(c, pl);
        const double z = boxNearFaceDepth(c) + 2e-4;
        const QPointF a = o + along * lo, b = o + along * hi;
        emitLightTri(a, b, b + in * band, z, z, z, 1.0, 1.0, 0.6, colour, p);
        emitLightTri(a, b + in * band, a + in * band, z, z, z, 1.0, 0.6, 0.6, colour, p);
    }
}

/* Keep the part of a lit polygon on the inner side of a line: where
 * (point - @p q) . @p n >= 0. Depth and alpha are carried along the cut edges
 * -- both are affine across a triangle, so a cut point gets exactly what the
 * triangle had there. */
void StructureStudioView::keepInside(const LitPiece &in, const QPointF &q, const QPointF &n,
                                     LitPiece &out)
{
    out.clear();
    const int cnt = in.size();
    for (int i = 0; i < cnt; ++i)
    {
        const LitCorner &c = in[i], &d = in[(i + 1) % cnt];
        const double dc = QPointF::dotProduct(c.p - q, n);
        const double dd = QPointF::dotProduct(d.p - q, n);
        if (dc >= 0.0)
            out.append(c);
        if ((dc >= 0.0) != (dd >= 0.0))
        {
            const double t = dc / (dc - dd);
            out.append(LitCorner{ c.p + (d.p - c.p) * t, c.z + (d.z - c.z) * t,
                                  c.a + (d.a - c.a) * t });
        }
    }
}

void StructureStudioView::emitLightTriOutside(const LitCorner &a, const LitCorner &b,
                                              const LitCorner &c,
                                              const QVector<QPolygonF> &shadows,
                                              const QColor &colour, QPainter &p) const
{
    /* What is left of the triangle outside every shadow, as convex pieces:
       the part outside a convex shadow is, edge by edge, what lies beyond
       that edge but inside the ones before it. A handful of blocks and a
       handful of edges each -- a few dozen cuts a triangle. */
    typedef LitPiece Piece;
    QVector<Piece> pieces;
    {
        Piece t;
        t.append(a); t.append(b); t.append(c);
        pieces << t;
    }
    for (const QPolygonF &sh : shadows)
    {
        const int m = sh.size();
        if (m < 3)
            continue;
        // Which side of its edges is inside: the side its middle is on.
        QPointF mid(0, 0);
        for (const QPointF &q : sh)
            mid += q;
        mid /= m;
        QVector<Piece> next;
        for (const Piece &pc : std::as_const(pieces))
        {
            Piece rest = pc, beyond, keep;
            for (int k = 0; k < m && rest.size() >= 3; ++k)
            {
                const QPointF e = sh.at((k + 1) % m) - sh.at(k);
                QPointF n(-e.y(), e.x());
                if (QPointF::dotProduct(mid - sh.at(k), n) < 0.0)
                    n = -n;
                keepInside(rest, sh.at(k), -n, beyond);
                if (beyond.size() >= 3)
                    next << beyond;
                keepInside(rest, sh.at(k), n, keep);
                rest = keep;
            }
            // What is left in rest is in the shade.
        }
        pieces = next;
        if (pieces.isEmpty() || pieces.size() > 256)
            break;
    }
    for (const Piece &pc : std::as_const(pieces))
        for (int i = 1; i + 1 < pc.size(); ++i)
        {
            const QPointF e1 = pc[i].p - pc[0].p, e2 = pc[i + 1].p - pc[0].p;
            if (qAbs(e1.x() * e2.y() - e1.y() * e2.x()) < 1e-4)
                continue;                         // a sliver of no area
            emitLightTri(pc[0].p, pc[i].p, pc[i + 1].p, pc[0].z, pc[i].z, pc[i + 1].z,
                         pc[0].a, pc[i].a, pc[i + 1].a, colour, p);
        }
}

double StructureStudioView::opticsTime() const
{
    if (m_opticsTime >= 0.0)
        return m_opticsTime;
    if (!m_opticsClock.isValid())
        m_opticsClock.start();
    return m_opticsClock.elapsed() / 1000.0;
}

QVector<QVector3D> StructureStudioView::beamFootprint(const QVector3D &apex, const QVector3D &dir,
                                                     double halfAngleRad, double length,
                                                     bool lands, const QVector3D &landNormal) const
{
    /* Sixteen points round the end of a beam. It is a soft glow, and every
       point is another triangle of light to fill: 24 were indistinguishable
       and cost a third more of the frame's beam work. */
    static const int RING = 16;
    const QVector3D d = dir.normalized();
    const double half = qBound(0.005, halfAngleRad, 1.4);

    QVector3D side = QVector3D::crossProduct(QVector3D(0, 0, 1), d);
    if (side.length() < 1e-3f)
        side = QVector3D(1, 0, 0);
    side.normalize();
    const QVector3D up = QVector3D::crossProduct(d, side).normalized();

    const QVector3D axisEnd = apex + d * float(length);
    // The surface the axis landed on: through axisEnd, facing landNormal (up
    // for the floor or a deck, across the stage for a cyc).
    const QVector3D ln = landNormal.isNull() ? QVector3D(0, 0, 1) : landNormal.normalized();
    const double planeD = double(QVector3D::dotProduct(axisEnd - apex, ln));
    /* A beam arriving nearly edge-on to the deck has edge rays that run on for
       tens of metres before they come down, or never do. Cap them: past a few
       times the axis throw the pool is too faint to matter and the polygon
       would swamp the view. */
    const double maxRun = qMin(24.0, length * 4.0);

    QVector<QVector3D> out;
    out.reserve(RING);
    for (int i = 0; i < RING; ++i)
    {
        const double a = 2.0 * M_PI * i / RING;
        const QVector3D across = side * float(qCos(a)) + up * float(qSin(a));
        if (!lands)
        {
            // Nothing to land on: square across the axis, as far as it goes.
            out << axisEnd + across * float(length * qTan(half));
            continue;
        }
        /* One of the cone's edge rays, followed down to the plane the axis
           landed on. The set of them is the conic section the beam makes on
           that surface -- a circle when it arrives square, an oval stretched
           along the beam when it arrives at an angle. */
        const QVector3D ray = (d * float(qCos(half)) + across * float(qSin(half))).normalized();
        double run = maxRun;
        // Same sign as the axis's own approach: the edge ray reaches the surface.
        const double approach = double(QVector3D::dotProduct(ray, ln));
        if (planeD * approach > 1e-8)
            run = qMin(maxRun, planeD / approach);
        out << apex + ray * float(qMax(0.0, run));
    }
    return out;
}

ProjectorParts StructureStudioView::projectorFor(quint32 fid, Fixture *fx,
                                                const FixtureRigProps &rp,
                                                const FixtureVisualTraits &traits) const
{
    const QVector3D def = projectorDefaultSize();
    const float w = traits.physW > 0.0f ? traits.physW : def.x();
    const float h = traits.physH > 0.0f ? traits.physH : def.y();
    const float d = traits.physD > 0.0f ? traits.physD : def.z();
    QVector3D L, N, H;
    fixtureFrame(rp, L, N, H);
    // The yoke clamps where a mover's base would be: above it when hung.
    const QVector3D clamp = -fixtureBodyUp(rp);
    QVector3D dir;
    if (!emitDirection(fx, rp, traits, dir))
        dir = -clamp;                      // inside something: away from its clamp
    const QVector3D c = fixtureCentre(fid);
    /* Centred on its rig point on a truss or pipe, as the elevations and a
       mover have it; standing on (or hung under) a surface, the clamp is
       what touches it. */
    const bool seats = (rp.onTower() || rp.onDeck() || rp.onRiser())
                       && rp.placement != FixtureRigProps::Inside;
    ProjectorParts parts = projectorParts(c, dir, clamp, L, w, h, d, traits.beamsPerHead);
    if (seats)
    {
        const QVector3D shift = -clamp.normalized() * parts.reach;
        parts = projectorParts(c + shift, dir, clamp, L, w, h, d, traits.beamsPerHead);
    }
    return parts;
}

ProjectorParts StructureStudioView::drawProjectorSolid(QPainter &p, quint32 fid, Fixture *fx,
                                                      const FixtureRigProps &rp,
                                                      const FixtureVisualTraits &traits,
                                                      const QColor &housing, const QColor &live,
                                                      double level, bool ambientLit,
                                                      double depthBias) const
{
    const ProjectorParts parts = projectorFor(fid, fx, rp, traits);
    const QColor edge = overlapAwareEdgeColor(fid, housing);
    const QColor yoke = housing.darker(130);
    for (const SolidBoxCorners &b : parts.yoke)
        drawSolidBox(p, b.k, yoke, edge, 255, ambientLit, depthBias);
    drawSolidBox(p, parts.body.k, housing, edge, 255, ambientLit, depthBias);

    /* The window and its apertures, painted on the front: only when the
       front is toward us (behind the box they would sort through it). */
    if (viewDepth(parts.front) <= 0.0)
        return parts;
    /* Each with its depth at every corner, a hair in front of the face it
       is painted on: the depth buffer then hides exactly what the box's
       front hides, and nothing it does not. */
    auto onFace = [&](const QVector<QVector3D> &pts, double lift, const QColor &fill) {
        QPolygonF poly;
        QVector<double> vz;
        double depth = 0.0;
        for (const QVector3D &q : pts)
        {
            poly << w2s(q);
            vz << viewDepth(q) + depthBias + lift;
            depth += vz.last();
        }
        emitPoly(poly, depth / pts.size(), fill, QColor(), 0.0, p, vz);
    };
    const double k = qBound(0.0, level, 1.0);
    const double af = ambientLit ? 0.4 + 0.6 * m_ambient : 1.0;
    const QColor dark(qRound(20 * af), qRound(22 * af), qRound(28 * af));
    const QColor lc = live.isValid() ? live : QColor(Qt::white);
    // Lit, the glass takes a little of its light; the apertures all of it.
    const QColor tint = QColor::fromRgbF(float(dark.redF() + (lc.redF() - dark.redF()) * k * 0.25),
                                         float(dark.greenF() + (lc.greenF() - dark.greenF()) * k * 0.25),
                                         float(dark.blueF() + (lc.blueF() - dark.blueF()) * k * 0.25));
    onFace({ parts.window[0], parts.window[1], parts.window[2], parts.window[3] }, 0.002, tint);
    const QColor hole = (k > 0.01)
        ? QColor::fromRgbF(float(0.16 + (lc.redF() - 0.16) * k), float(0.16 + (lc.greenF() - 0.16) * k),
                           float(0.18 + (lc.blueF() - 0.18) * k))
        : QColor(46, 46, 52);
    const double rPx = double(parts.apertureRadius) * m_scale;
    for (const QVector3D &a : parts.apertures)
    {
        if (rPx < 2.0)          // a pixel or two: a dot says as much
        {
            emitDot(w2s(a), viewDepth(a) + depthBias + 0.004, qMax(0.8, rPx), hole, p);
            continue;
        }
        QVector<QVector3D> disc;
        for (int i = 0; i < 12; ++i)
        {
            const float t = float(i * M_PI / 6.0);
            disc << a + (parts.side * std::cos(t) + parts.up * std::sin(t)) * parts.apertureRadius;
        }
        onFace(disc, 0.004, hole);
    }
    return parts;
}

/* Shutter, strobe and colour temperature for a beam: false when nothing leaves
   the lens now (a closed shutter, or the dark half of a strobe flash); else
   @p live is through the CTO / CTB / CCT filter. */
static bool beamExtrasPass(const BeamExtras &ex, double seconds, QColor &live)
{
    if (ex.shutterClosed || !strobeLit(ex.strobeHz, seconds))
        return false;
    live = tintByWarmth(live, ex.warmth);
    return true;
}

void StructureStudioView::drawMoverSolid(QPainter &p, quint32 fid,
                                         const FixtureVisualTraits &traits,
                                         const QColor &col,
                                         const QVector<MoverHeadLook> &heads,
                                         bool ambientLit, double beamAngle) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    const QVector3D c = fixtureCentre(fid);

    QVector3D L, N, H;
    fixtureFrame(rp, L, N, H);
    // Base at the bottom, head on top -- which requires knowing which way up
    // the thing is rigged, not just which plane it lies in.
    H = fixtureBodyUp(rp);
    // Depth is whatever is left: when up was taken from the face normal (a
    // head standing on a deck), N would otherwise be up as well and every box
    // would collapse to a sheet.
    const QVector3D depth = QVector3D::crossProduct(L, H);
    if (depth.length() > 1e-4f)
        N = depth.normalized();

    const int units = qMax(1, traits.headCount);
    const double wTot = (traits.physW > 0.0f) ? double(traits.physW) : 0.3;
    const double h    = (traits.physH > 0.0f) ? double(traits.physH) : wTot * 0.6;
    const double d    = (traits.physD > 0.0f) ? double(traits.physD) : h;
    const double slice = wTot / units;   // one head's share of the width

    // A box from a centre and three half-extents along the local axes.
    auto box = [&](const QVector3D &mid, double hw, double hh, double hd,
                   const QVector3D &ax, const QVector3D &up, const QVector3D &no) {
        const QVector3D l = ax * float(hw), u = up * float(hh), n = no * float(hd);
        QVector3D k[8];
        k[0] = mid - l - u - n; k[1] = mid + l - u - n;
        k[2] = mid + l - u + n; k[3] = mid - l - u + n;
        k[4] = mid - l + u - n; k[5] = mid + l + u - n;
        k[6] = mid + l + u + n; k[7] = mid - l + u + n;
        drawSolidBox(p, k, col, overlapAwareEdgeColor(fid, col, !ambientLit), 255, ambientLit);
    };

    /* Stand it ON what holds it, not THROUGH it.
     *
       fixtureRigPosition() returns the point the fixture is fastened to -- the
       shelf surface, the truss chord -- and building the body symmetrically
       about that point buried the bottom half of it inside the structure, so a
       followspot set on top of a tower was drawn sunk into the tower's top bay
       ("now it's in the tower vs on top of it where I have it set in the
       editor"). The elevations never did this: towerFixtureBodyRect() has
       always put the base flush with the shelf line, which is the other half of
       the same disagreement.

       Along the BODY's own up axis, not the mount plane normal: what "down"
       means for a fixture standing on a shelf is its base, and for one hung
       under a truss it is its lens. fixtureBodyUp() already resolved which.

       Not for a fixture rigged INSIDE something, though -- between a truss's
       chords, or within a clear-topped step firing up through it. That is meant
       to be inside the volume, which is why placement is a property of its own.

       And not for a free-placed fixture either: there is no surface under it to
       stand on, and its plotted position is its CENTRE -- which is what the 2D
       plot, the hit test and every other view already agree it is. Seating one
       just shifts it half a body off the spot it was put on.

       And not on a truss or pipe. The elevations draw a mover there CENTRED
       on its rig point (and the hit test agrees), so that is where a rigger
       drags one to sit it just under the bar, and the drop (mountZOffset)
       records it. Seating it here as well hung every such head half a body
       lower in the rig view than in the truss editor, clear of the bar it is
       clamped to ("the truss editor shows the fixtures just under the cross
       member .. but the rig view shows them down a bit"). Only what the
       elevations seat is seated: a tower shelf (towerFixtureBodyRect()), a
       deck, a riser -- surfaces a body really stands on or hangs flush from. */
    const bool seatsOnSurface = rp.onTower() || rp.onDeck() || rp.onRiser();
    const double seat = (rp.placement == FixtureRigProps::Inside
                         || seatsOnSurface == false) ? 0.0 : 0.5;
    const QVector3D seated = c + H * float(h * seat);

    for (int u = 0; u < units; ++u)
    {
        const double off = (u - (units - 1) * 0.5) * slice;
        const QVector3D uc = seated + L * float(off);
        const MoverHeadLook look = heads.isEmpty() ? MoverHeadLook()
                                                   : heads.at(qMin(u, heads.size() - 1));
        const QVector3D &aim = look.aim;

        // Base: the block that bolts to the truss, at the "down" end of H.
        box(uc - H * float(h * 0.34), slice * 0.46, h * 0.16, d * 0.5, L, H, N);

        // Two arms rising from it, at the outer edges of this head's slice.
        const double armH = h * 0.30;
        const QVector3D armMid = uc - H * float(h * 0.02);
        box(armMid + L * float(slice * 0.36), slice * 0.10, armH, d * 0.22, L, H, N);
        box(armMid - L * float(slice * 0.36), slice * 0.10, armH, d * 0.22, L, H, N);

        /* The head, slung between the arms. Given an aim, build it around THAT
           direction rather than the fixture's own axes, so the head visibly
           looks where it is looking -- a box that merely shifts a little reads
           as a glitch, not as a mover pointing somewhere. */
        QVector3D headMid = uc + H * float(h * 0.10);
        if (!aim.isNull())
        {
            const QVector3D beam = aim.normalized();
            // A frame around the beam: any two axes perpendicular to it will do.
            QVector3D side = QVector3D::crossProduct(QVector3D(0, 0, 1), beam);
            if (side.length() < 1e-3f)                 // aiming straight up/down
                side = L;
            side.normalize();
            const QVector3D up = QVector3D::crossProduct(beam, side).normalized();

            headMid += beam * float(h * 0.12);
            box(headMid, slice * 0.26, h * 0.26, d * 0.26, side, beam, up);

            /* A wash's LEDs on its face ("36x18w .. I need to be able to set
               that"): the array behind its lenses, each a point of the beam's
               colour while it is lit, dark glass when it is not. Packed in a
               sunflower spiral -- even for any count, the same every frame --
               and shared out between the heads of a multi-head fixture. */
            int layout = QLCPhysical::ClusterLeds;
            const int faceLeds = RigHeads::lightLeds(m_doc, fid, 0, &layout);
            if (faceLeds > 0 && layout == QLCPhysical::FaceLeds)
            {
                const int perHead = qMax(1, faceLeds / units);
                const QVector3D face = headMid + beam * float(h * 0.26);
                const double radius = qMin(slice, d) * 0.26 * 0.9;
                const double pitch = radius * qSqrt(M_PI / perHead);
                QColor led(46, 46, 50);
                if (look.beamLevel > 0.01)
                {
                    const QColor lc = look.beamColour.isValid() ? look.beamColour : col;
                    const double k = qBound(0.0, look.beamLevel, 1.0);
                    led = QColor::fromRgbF(float(0.18 + (lc.redF() - 0.18) * k),
                                           float(0.18 + (lc.greenF() - 0.18) * k),
                                           float(0.20 + (lc.blueF() - 0.20) * k));
                }
                QVector<QPointF> dots;
                dots.reserve(perHead);
                for (int i = 0; i < perHead; ++i)
                {
                    const double rr = radius * qSqrt((i + 0.5) / perHead);
                    const double a = i * 2.399963;
                    dots << w2s(face + side * float(rr * qCos(a)) + up * float(rr * qSin(a)));
                }
                // Just in front of the face it sits on; behind the head when
                // the face is turned away.
                emitDots(dots, viewDepth(face) + 0.003, qMax(0.8, pitch * 0.36 * m_scale), led, p);
            }

            /* A colour ring round the lens: a dot per segment just inside the
               face's edge, each its segment's colour, dark glass when off.
               On the face, so it turns with pan and tilt and hides behind
               the head when the face is turned away. */
            if (!look.ring.isEmpty())
            {
                const QVector3D face = headMid + beam * float(h * 0.265);
                const double radius = qMin(slice, d) * 0.26 * 0.92;
                const int n = look.ring.size();
                const double dotPx = qMax(1.0, radius * 2.0 * M_PI / n * 0.42 * m_scale);
                for (int i = 0; i < n; ++i)
                {
                    const double a = 2.0 * M_PI * i / n;
                    const QVector3D at = face + side * float(radius * qCos(a)) + up * float(radius * qSin(a));
                    const QColor rc = look.ring.at(i);
                    const QColor dot = (rc.isValid() && rc.value() >= 16) ? rc : QColor(46, 46, 50);
                    emitDots(QVector<QPointF>{ w2s(at) }, viewDepth(face) + 0.004, dotPx, dot, p);
                }
            }

            // A stub of beam, so the direction reads at overview scale where the
            // head itself is only a few pixels across. Kept even when the full
            // cone is drawn: it is what makes an UNLIT head's aim readable.
            const QVector3D tip = headMid + beam * float(qMax(0.25, h * 1.4));
            emitLine(w2s(headMid), w2s(tip),
                     viewDepth(headMid), viewDepth(tip),
                     overlapAwareEdgeColor(fid, col, false, false), 1.4, p);

            if (m_beams && look.beamLevel > 0.01)
            {
                /* An undeclared lens has to become SOMETHING here -- a beam is
                   the point of the exercise and most definitions in the wild
                   declare 0. 14 degrees is an ordinary spot, narrow enough to
                   read as a beam rather than a wash. beamAngle comes from the
                   caller because it is a LIVE value on a zoom head. */
                const double deg = (beamAngle > 0.0 && beamAngle < 180.0)
                                   ? beamAngle : 14.0;
                /* Every emitter the head carries, in a row across its face on
                   the same axis the head box was just built along. Each is a
                   whole beam in the head's colour: three LEDs behind three
                   lenses are three shafts of light near the fixture, and only
                   merge into one further out. */
                const int beams = qMax(1, traits.beamsPerHead);
                const double pitch = (slice * 0.52) / beams;
                const QVector3D lens = headMid + beam * float(h * 0.28);
                const QColor lightColour = look.beamColour.isValid() ? look.beamColour : col;
                /* One head's beams share almost all of their air: three
                   overlapping cones at full haze read as three times the beam.
                   Each lights what it lands on in full; only the glow in the
                   air is shared out. */
                const double haze = qPow(double(beams), -0.35);
                // This head's share of what the fixture puts out.
                bool known = false;
                const double out = fixtureOutput(m_doc->fixture(fid), &known);
                const double headOutput = known ? out / qMax(1, traits.headCount) : 1.0;
                if (traits.stars)
                {
                    // A sky laser on a yoke: its star field, where the head points.
                    Fixture *sfx = m_doc->fixture(fid);
                    const double starDeg = (beamAngle > 0.0 && beamAngle < 170.0) ? beamAngle : 100.0;
                    drawStarField(p, fid, sfx, sfx != nullptr ? pictureValues(sfx) : QByteArray(),
                                  lens, beam, qDegreesToRadians(starDeg / 2.0), lightColour,
                                  look.beamLevel * headOutput);
                }
                else if (traits.laser)
                {
                    /* Laser heads: pencil beams, fanned across the lens angle --
                       beams per head of them -- from the one aperture. */
                    for (int b = 0; b < beams; ++b)
                    {
                        const double a = (beams > 1) ? qDegreesToRadians(deg) * ((b / double(beams - 1)) - 0.5)
                                                     : 0.0;
                        drawLaserBeam(p, lens, beam * float(qCos(a)) + side * float(qSin(a)),
                                      lightColour, look.beamLevel * headOutput);
                    }
                }
                else
                for (int b = 0; b < beams; ++b)
                {
                    const QVector3D apex = lens + side * float((b - (beams - 1) * 0.5) * pitch);
                    drawBeamCone(p, apex, beam, qDegreesToRadians(deg / 2.0),
                                 lightColour, look.beamLevel * headOutput, haze, &look.optics);
                    beamsOut() << FrameBeam{ apex, beam.normalized(),
                                               qDegreesToRadians(deg / 2.0),
                                               beamThrow(apex, beam.normalized()),
                                               lightColour, look.beamLevel * headOutput };
                }
            }
        }
        else
        {
            box(headMid, slice * 0.26, h * 0.22, d * 0.30, L, H, N);
        }
    }
}

/* One fixture. Split out of drawFixtures() so the whole-rig overview can
 * interleave fixtures and structures in a single depth-sorted pass -- drawing
 * all structures and then all fixtures put a step in front of a tower that was
 * actually nearer the eye. */
/* The emit-vs-room rule, in one place: a lamp is as bright as it is driven,
   and the room level only decides how visible an UNLIT one is. Both the
   fixture body and the individual pixels of a bar go through this. */
/* The neutral BODY of a fixture: the housing, not the lamp.
 *
 * The studio paints a fixture body a flat dark grey and lets its LED heads
 * carry every bit of colour. The overview used to tint the body -- and worse,
 * OUTLINE it in a lightened version -- with the fixture-wide colour. On a
 * 25 mm-tall LED tape that outline is most of the fixture on screen, so a
 * strip whose pixels were mostly dark still drew a solid pale line end to
 * end. That was the "white" in the rig view.
 *
 * Room-lit like any other object in the space, on the same curve as the
 * scenery in drawSolidBox(). */
/* The unit vector pointing from the scene TOWARD the camera.
 *
 * viewDepth() is affine and larger-is-nearer, so its gradient is exactly that
 * direction. Deriving it rather than rebuilding it from the azimuth/elevation
 * means it stays right for every plane and every rotation for free -- and
 * there is no second copy of the projection's sign conventions to get wrong. */
QVector3D StructureStudioView::toViewer() const
{
    const double d0 = viewDepth(QVector3D(0, 0, 0));
    QVector3D g(float(viewDepth(QVector3D(1, 0, 0)) - d0),
                float(viewDepth(QVector3D(0, 1, 0)) - d0),
                float(viewDepth(QVector3D(0, 0, 1)) - d0));
    if (g.length() < 1e-6f)
        return QVector3D(0.0f, 1.0f, 0.0f);
    g.normalize();
    return g;
}

/* Which way a fixture actually throws its light.
 *
 * A mover knows: it is wherever pan and tilt are pointing it. Anything else
 * emits AWAY from whatever is holding it, and the honest way to find that is
 * the vector from the host structure's centre out to the fixture -- no axis
 * convention to get backwards, which matters here because the mount-normal
 * signs in this file are not consistent with each other (see barFaceVector's
 * KNOWN INCONSISTENCY note).
 *
 * Returns false when there is no defensible answer -- a fixture rigged INSIDE
 * a step, for one, where "out" is whatever gap it is aimed through. */
double StructureStudioView::spreadFactor(double half)
{
    static const double ref = 2.0 * M_PI * (1.0 - qCos(qDegreesToRadians(20.0)));   // 40-degree cone
    const double omega = 2.0 * M_PI * (1.0 - qCos(qBound(0.001, half, M_PI_2 * 0.99)));
    return qBound(0.03, ref / omega, 1.0);
}

double StructureStudioView::lightFactor(const FrameBeam &fb)
{
    /* A lantern spreads its light over a whole sphere: a metre away a surface
       gets about half what a 40-degree spot of the same output puts on its
       subject a few metres off -- and less with the square of the distance
       (beamCoverage()). A hundred-lumen lantern lights its own bracket, not
       the stage. */
    return fb.omni ? 0.5 : spreadFactor(fb.halfAngle);
}

double StructureStudioView::beamCoverage(const FrameBeam &fb, const QVector3D &at)
{
    if (fb.omni)
    {
        const double d = qMax(0.25, double((at - fb.apex).length()));
        return d > fb.length ? 0.0 : qMin(4.0, 1.0 / (d * d));
    }
    if (fb.apertured)
    {
        /* Out through the top or not at all: the walls of the box stop
           everything else. The line from the light to the point has to rise
           through the opening. */
        if (at.z() <= fb.az || fb.apex.z() >= fb.az)
            return 0.0;
        const float s = (fb.az - fb.apex.z()) / (at.z() - fb.apex.z());
        const QVector3D q = fb.apex + (at - fb.apex) * s;
        if (q.x() < fb.ax0 || q.x() > fb.ax1 || q.y() < fb.ay0 || q.y() > fb.ay1)
            return 0.0;
    }
    const QVector3D rel = at - fb.apex;
    const double along = double(QVector3D::dotProduct(rel, fb.dir));
    if (along <= 0.0 || along > fb.length + 0.25)
        return 0.0;
    const double off = double((rel - fb.dir * float(along)).length());
    const double radius = along * qTan(fb.halfAngle);
    const double soft = qMax(0.03, radius * 0.25);
    return (off <= radius) ? 1.0
         : (off >= radius + soft) ? 0.0
         : 1.0 - (off - radius) / soft;
}

QVector3D StructureStudioView::beamLightAt(const QVector3D &at, const QVector3D &n) const
{
    /* Beams only ever join m_frameBeams during a frame (it is cleared when
       one starts), so the bounds of the ones not seen yet are added on. */
    if (m_beamBounds.size() > m_frameBeams.size())
        m_beamBounds.clear();
    for (qsizetype i = m_beamBounds.size(); i < m_frameBeams.size(); ++i)
    {
        const FrameBeam &fb = m_frameBeams.at(i);
        BeamBound b;
        if (fb.omni)
        {
            b.centre = fb.apex;
            b.reach2 = float(fb.length * fb.length);
        }
        else if (fb.halfAngle >= 1.5)
        {
            b.centre = fb.apex;                  // near flat: no telling
            b.reach2 = std::numeric_limits<float>::infinity();
        }
        else
        {
            // The cone as far as beamCoverage() reaches, soft edge included.
            const double len = fb.length + 0.25;
            const double rim = len * qTan(fb.halfAngle);
            const double r = rim + qMax(0.03, rim * 0.25);
            b.centre = fb.apex + fb.dir * float(len * 0.5);
            b.reach2 = float(len * len * 0.25 + r * r) * 1.0001f;
        }
        b.r = float(fb.colour.red());
        b.g = float(fb.colour.green());
        b.b = float(fb.colour.blue());
        b.factor = float(fb.level * 1.15 * lightFactor(fb));
        m_beamBounds << b;
    }

    QVector3D sum;
    for (qsizetype i = 0; i < m_frameBeams.size(); ++i)
    {
        const BeamBound &b = m_beamBounds.at(i);
        if ((at - b.centre).lengthSquared() > b.reach2)
            continue;
        const FrameBeam &fb = m_frameBeams.at(i);
        const double cover = beamCoverage(fb, at);
        if (cover <= 0.0)
            continue;
        /* Lambert, to where the light actually comes FROM: a surface facing
           the source takes it, one turned away does not. The beam's axis is a
           fair stand-in for a distant spot, but a light a few centimetres
           under a step is all directions at once -- the front of a shin above
           a bar fired straight up is lit only at a graze. */
        QVector3D toward = (fb.apertured || fb.omni) ? (fb.apex - at) : -fb.dir;
        if (toward.lengthSquared() < 1e-12f)
            continue;
        toward.normalize();
        const double facing = double(qMax(0.0f, QVector3D::dotProduct(n, toward)));
        const float k = b.factor * float(cover * facing);
        sum += QVector3D(b.r, b.g, b.b) * k;
    }
    return sum;
}

void StructureStudioView::collectInsideLight(QPainter &p) const
{
    if (!m_liveValues)
        return;
    MonitorProperties *props = m_doc->monitorProperties();
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr)
            continue;
        const FixtureRigProps rp = props->fixtureRigProps(fx->id());
        if (rp.placement != FixtureRigProps::Inside)
            continue;
        const quint32 plId = rp.onRiser() ? rp.riserPlatformId
                           : rp.onDeck()  ? rp.deckPlatformId
                                          : FixtureRigProps::invalidPlatformId();
        StagePlatform *pl = props->platform(plId);
        if (pl == nullptr || pl->topMaterial() == StagePlatform::SolidTop)
            continue;                    // a solid lid lets nothing out

        // The block of the platform it is in: a flight of steps has several.
        const QVector3D centre = fixtureCentre(fx->id());
        const float base = props->platformBaseZ(plId);
        StagePlatform::Block blk = pl->blocks().value(0);
        const QPointF loc = pl->toLocal(QPointF(double(centre.x()), double(centre.y())));
        foreach (const StagePlatform::Block &bk, pl->blocks())
            if (loc.x() >= bk.x0 && loc.x() <= bk.x1 && loc.y() >= bk.y0 && loc.y() <= bk.y1)
                blk = bk;
        const float topZ = base + blk.height;

        bool complete = true;
        const QByteArray vals = valuesForDrawing(fx, &complete);
        if (vals.isEmpty())
            continue;
        const FixtureVisualTraits traits = classifyFixture(fx);
        QVector3D L, N, H;
        fixtureFrame(rp, L, N, H);
        if (N.z() <= 0.05f)
            continue;                    // firing down or sideways: not out of the top
        const double declared = fixtureBeamAngle(fx, vals, traits);
        const double half = qDegreesToRadians(((declared >= 170.0) ? 150.0
                                               : (declared > 0.0) ? declared : 40.0) / 2.0);
        const double len = fixtureLenM(fx->id());

        const int heads = qMax(1, traits.headCount);
        const QSize grid = headGrid(fx, traits);
        const int cols = grid.width();
        const int rows = grid.height();
        const QVector<int> cellHead = headsByCell(fx, cols, rows, heads);
        const int master = fixtureMasterLevel(fx, vals);

        /* Per column along the bar: what is lit there, so a bar lit in
           SECTIONS shows each section's footprint, not one span from the
           first lit pixel to the last over the dark ones between. */
        QVector<double> colR(cols, 0.0), colG(cols, 0.0), colB(cols, 0.0), colL(cols, 0.0);
        QVector<int> colN(cols, 0);
        int litCount = 0;
        bool outputKnown = false;
        const double output = fixtureOutput(fx, &outputKnown);
        const double headOutput = outputKnown ? output / heads : 1.0;   // each pixel's share
        for (int cell = 0; cell < cellHead.size(); ++cell)
        {
            const int h = cellHead.at(cell);
            if (h < 0)
                continue;
            QColor c;
            uchar dim = 0;
            if (!fixtureHeadLiveState(fx, vals, h, c, dim, master) || dim <= 2)
                continue;
            const int col = cell % cols;
            const float u = float(((col + 0.5) / cols - 0.5) * len);   // along the bar
            FrameBeam fb{ centre + L * u, N, half, 10.0, c, dim / 255.0 * headOutput };
            fb.apertured = true;
            fb.ax0 = blk.x0; fb.ax1 = blk.x1; fb.ay0 = blk.y0; fb.ay1 = blk.y1; fb.az = topZ;
            beamsOut() << fb;
            /* The colour carries the level; the footprint wants hue x level. */
            const double cmax = qMax(c.redF(), qMax(c.greenF(), c.blueF()));
            if (cmax > 0.0)
            {
                const double k = (dim / 255.0) / cmax;
                colR[col] += c.redF() * k; colG[col] += c.greenF() * k; colB[col] += c.blueF() * k;
            }
            colL[col] += dim / 255.0;
            colN[col]++;
            ++litCount;
        }
        if (litCount == 0)
            continue;
        const float t = (topZ - centre.z()) / N.z();
        if (t < 0.0f)
            continue;
        QVector3D along(L.x(), L.y(), 0.0f);
        if (along.lengthSquared() < 1e-6f)
            along = QVector3D(1, 0, 0);
        along.normalize();
        const QVector3D across(-along.y(), along.x(), 0.0f);
        const float spread = qMax(float(t * qTan(half)), 0.04f);
        const float reach = spread / qMax(0.2f, N.z());           // a tipped cone lands long
        const float pitch = float(len / cols);

        /* Where the light comes through, a stretch at a time: each run of
           lit columns carried along the facing to the top, widened by the
           cone over that throw (and never narrower than the bar), clipped to
           the opening. A bar tipped upstage lights the top a little upstage
           of itself. */
        auto clip = [](const QVector<QPointF> &in, int axis, double lim, bool keepAbove) {
            QVector<QPointF> out;
            for (int i = 0; i < in.size(); ++i)
            {
                const QPointF cur = in.at(i), prev = in.at((i + in.size() - 1) % in.size());
                const double cv = axis == 0 ? cur.x() : cur.y(), pv = axis == 0 ? prev.x() : prev.y();
                const bool cin = keepAbove ? cv >= lim : cv <= lim;
                const bool pin = keepAbove ? pv >= lim : pv <= lim;
                if (cin != pin)
                    out << prev + (cur - prev) * ((lim - pv) / (cv - pv));
                if (cin)
                    out << cur;
            }
            return out;
        };
        int c0 = 0;
        while (c0 < cols)
        {
            if (colN.at(c0) == 0) { ++c0; continue; }
            int c1 = c0;
            double sr = 0, sg = 0, sb = 0, sl = 0;
            int n = 0;
            while (c1 < cols && colN.at(c1) > 0)
            {
                sr += colR.at(c1); sg += colG.at(c1); sb += colB.at(c1);
                sl += colL.at(c1); n += colN.at(c1);
                ++c1;
            }
            // Columns c0 .. c1-1 are lit: their edges along the bar.
            const float uA = float(((double(c0) / cols) - 0.5) * len);
            const float uB = float(((double(c1) / cols) - 0.5) * len);
            c0 = c1;
            const QVector3D a2 = centre + L * uA + N * t, b2 = centre + L * uB + N * t;
            const float grow = qMax(0.0f, spread - 0.5f * pitch);
            QVector<QPointF> quad = {
                QPointF(a2.x() - along.x() * grow - across.x() * reach, a2.y() - along.y() * grow - across.y() * reach),
                QPointF(b2.x() + along.x() * grow - across.x() * reach, b2.y() + along.y() * grow - across.y() * reach),
                QPointF(b2.x() + along.x() * grow + across.x() * reach, b2.y() + along.y() * grow + across.y() * reach),
                QPointF(a2.x() - along.x() * grow + across.x() * reach, a2.y() - along.y() * grow + across.y() * reach) };
            quad = clip(quad, 0, blk.x0, true);
            quad = clip(quad, 0, blk.x1, false);
            quad = clip(quad, 1, blk.y0, true);
            quad = clip(quad, 1, blk.y1, false);
            const double peak = qMax(sr, qMax(sg, sb));
            if (quad.size() < 3 || peak <= 0.0)
                continue;
            const double level = qMin(1.0, sl / n);
            QColor glow = QColor::fromRgbF(float(sr / peak), float(sg / peak), float(sb / peak))
                              .lighter(int(100 + 40 * level));
            glow.setAlpha(qBound(0, int(215 + 35 * level), 250));
            QPolygonF poly;
            QVector<double> vz;
            double depth = 0.0;
            for (const QPointF &q : quad)
            {
                const QVector3D w(float(q.x()), float(q.y()), topZ + 0.002f);
                poly << w2s(w);
                vz << viewDepth(w);
                depth += viewDepth(w) / quad.size();
            }
            emitPoly(poly, depth, glow, QColor(), 0.0, p, vz);

            /* In haze, the air over the opening glows: a sheet of lit air
               rising off the stretch, bright at the top and fading upward --
               by how bright the pixels are, not their lumens. */
            if (m_haze > 0.0)
            {
                const double haze = qMin(1.5, m_haze);
                const double room = 1.25 - 0.65 * m_ambient;
                const float rise = float(0.25 + 0.30 * haze);
                const QVector3D s0 = centre + L * uA + N * t, s1 = centre + L * uB + N * t;
                const QVector3D lift(0.0f, 0.0f, rise);
                const QVector3D sheet[4] = { QVector3D(s0.x(), s0.y(), topZ), QVector3D(s1.x(), s1.y(), topZ),
                                             QVector3D(s1.x(), s1.y(), topZ) + lift,
                                             QVector3D(s0.x(), s0.y(), topZ) + lift };
                QColor air = QColor::fromRgbF(float(sr / peak), float(sg / peak), float(sb / peak));
                air.setAlpha(qBound(0, int(120.0 * level * haze * room), 200));
                QPolygonF sp;
                QVector<double> sz;
                double sd = 0.0;
                for (const QVector3D &v : sheet)
                {
                    sp << w2s(v);
                    sz << viewDepth(v);
                    sd += viewDepth(v) / 4.0;
                }
                emitLight(sp, sd, air, p, sz, QVector<double>{ 1.0, 1.0, 0.0, 0.0 });
            }

            /* And where it lands beyond the top: a cyc upstage of the steps
               catches the upstage edge of their cones. Drawn as light, like
               a beam's pool, when beams are shown. */
            if (m_beams)
            {
                FrameBeam ap{ QVector3D(), N, half, 10.0, QColor(), 0.0 };
                ap.apertured = true;
                ap.ax0 = blk.x0; ap.ax1 = blk.x1; ap.ay0 = blk.y0; ap.ay1 = blk.y1; ap.az = topZ;
                const QVector3D ha = centre + L * uA, hb = centre + L * uB;
                const double room = 1.25 - 0.65 * m_ambient;
                QColor wash = QColor::fromRgbF(float(sr / peak), float(sg / peak), float(sb / peak));
                // The section's share of the bar's output, as for its beams.
                wash.setAlpha(qBound(0, int(130.0 * (outputKnown ? (sl / heads) * output : level) * room), 220));
                foreach (const QVector<QVector3D> &patch, keptWashOnScenery(ha, hb, N, half, ap))
                {
                    if (patch.size() < 3)
                        continue;
                    QPolygonF wp;
                    QVector<double> wz;
                    double sum = 0.0;
                    for (const QVector3D &q : patch)
                    {
                        wp << w2s(q);
                        const double z = viewDepth(q) + 1e-4;
                        wz << z;
                        sum += z;
                    }
                    emitLight(wp, sum / patch.size(), wash, p, wz);
                }
            }
        }
    }
}

QImage StructureStudioView::patternImage(const QString &path) const
{
    if (path.isEmpty())
        return QImage();
    auto it = m_patterns.constFind(path);
    if (it != m_patterns.constEnd())
        return it.value();
    QImage img(path);
    if (!img.isNull())
        img = img.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                 .convertToFormat(QImage::Format_ARGB32);
    m_patterns.insert(path, img);               // a missing file is not retried every frame
    return img;
}

void StructureStudioView::emitPatternedFace(QPainter &p, const QVector3D q[4], const QImage &img,
        const QColor &plain, double opacity,
        const std::function<QColor(const QColor &, const QVector3D &)> &shade,
        double depthBias) const
{
    // Patches about four pixels across on screen, at most what the image has.
    const double wPx = QLineF(w2s(q[0]), w2s(q[1])).length();
    const double hPx = QLineF(w2s(q[0]), w2s(q[3])).length();
    const int nu = img.isNull() ? 1 : qBound(1, int(wPx / 4.0), qMin(48, img.width()));
    const int nv = img.isNull() ? 1 : qBound(1, int(hPx / 4.0), qMin(96, img.height()));
    auto at = [&](double u, double v) {
        const QVector3D lo = q[0] + (q[1] - q[0]) * float(u);
        const QVector3D hi = q[3] + (q[2] - q[3]) * float(u);
        return lo + (hi - lo) * float(v);
    };
    for (int iu = 0; iu < nu; ++iu)
    {
        for (int iv = 0; iv < nv; ++iv)
        {
            const double u0 = double(iu) / nu, u1 = double(iu + 1) / nu;
            const double v0 = double(iv) / nv, v1 = double(iv + 1) / nv;
            const QVector3D quad[4] = { at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1) };
            const QVector3D mid = at((u0 + u1) / 2, (v0 + v1) / 2);
            QColor albedo = plain;
            if (!img.isNull())
            {
                // The image upright on the face: its top at the face's top.
                const int x = qBound(0, int((u0 + u1) / 2 * img.width()), img.width() - 1);
                const int y = qBound(0, int((1.0 - (v0 + v1) / 2) * img.height()), img.height() - 1);
                // The print over the plain colour: by its opacity, and its own alpha.
                const QColor print = img.pixelColor(x, y);
                const double a = qBound(0.0, opacity * print.alphaF(), 1.0);
                albedo = QColor::fromRgbF(float(plain.redF() * (1 - a) + print.redF() * a),
                                          float(plain.greenF() * (1 - a) + print.greenF() * a),
                                          float(plain.blueF() * (1 - a) + print.blueF() * a));
            }
            QPolygonF poly;
            QVector<double> zs;
            for (const QVector3D &v : quad)
            {
                poly << w2s(v);
                zs << viewDepth(v) + depthBias;
            }
            emitPoly(poly, viewDepth(mid) + depthBias, shade(albedo, mid), QColor(), 0.0, p, zs);
        }
    }
}

void StructureStudioView::drawTowerFaces(QPainter &p) const
{
    // A deck top or a fabric is see-through and still where the pointer is.
    QScopedValueRollback<bool> pickable(emitPickable(), true);
    if (m_plane != Angled)
        return;
    MonitorProperties *props = m_doc->monitorProperties();
    QList<Tower *> towers;
    if (m_kind == StageKind)
    {
        foreach (Tower *tw, props->towers())
            if (tw != nullptr && layerShown(tw->layerId()))
                towers << tw;
    }
    else if (m_kind == TowerKind && props->tower(m_id) != nullptr)
        towers << props->tower(m_id);
    const double af = 0.18 + 0.82 * m_ambient;

    foreach (Tower *t, towers)
    {
        if (t == nullptr || !t->hasFaces() || t->facesSides() == 0
            || t->facesTo() - t->facesFrom() < 0.01f)
            continue;
        // A hair outside the steel, so the panels cover it.
        const float pad = 0.004f;
        const float x0 = t->originX() - pad, y0 = t->originY() - pad;
        const float x1 = t->originX() + t->width() + pad, y1 = t->originY() + t->depth() + pad;
        const float z0 = t->facesFrom(), z1 = t->facesTo();
        const QImage pattern = patternImage(t->facesPattern());
        const QColor plain = t->facesColour();

        struct Side { int bit; QVector3D q[4]; QVector3D n; };
        // Each seen from outside: bottom-left, bottom-right, top-right, top-left.
        const Side sides[4] = {
            { Tower::FrontSide, { {x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1} }, { 0, 1, 0 } },
            { Tower::BackSide,  { {x1, y0, z0}, {x0, y0, z0}, {x0, y0, z1}, {x1, y0, z1} }, { 0, -1, 0 } },
            { Tower::LeftSide,  { {x1, y1, z0}, {x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1} }, { 1, 0, 0 } },
            { Tower::RightSide, { {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}, {x0, y0, z1} }, { -1, 0, 0 } } };
        const double yaw = qDegreesToRadians(double(t->rotation()));
        for (Side side : sides)
        {
            if (!(t->facesSides() & side.bit))
                continue;
            // Turned with the tower.
            for (QVector3D &q : side.q)
                q = turned(t, q.x(), q.y(), q.z());
            const QVector3D n(float(double(side.n.x()) * qCos(yaw) - double(side.n.y()) * qSin(yaw)),
                              float(double(side.n.x()) * qSin(yaw) + double(side.n.y()) * qCos(yaw)), 0.0f);
            emitPatternedFace(p, side.q, pattern, plain, t->facesPatternOpacity(),
                [&](const QColor &albedo, const QVector3D &at) {
                    // The room on it, and whatever of the rig is pointed at it.
                    const QVector3D lit = beamLightAt(at, n) / 255.0f;
                    const double r = albedo.redF() * (af * 0.9 + double(lit.x()));
                    const double g = albedo.greenF() * (af * 0.9 + double(lit.y()));
                    const double b = albedo.blueF() * (af * 0.9 + double(lit.z()));
                    return QColor::fromRgbF(float(qMin(1.0, r)), float(qMin(1.0, g)), float(qMin(1.0, b)));
                }, 0.0);
        }
    }
}

bool StructureStudioView::underSock(const FixtureRigProps &rp) const
{
    if (rp.placement != FixtureRigProps::Inside || rp.trussId == Truss::invalidId())
        return false;
    const Truss *t = m_doc->monitorProperties()->truss(rp.trussId);
    return t != nullptr && t->sockCovers(rp.trussOffset);
}

QVector<QVector3D> StructureStudioView::sockGlow(Truss *t, int segments) const
{
    QVector<QVector3D> out(qMax(1, segments));
    if (t == nullptr || !t->hasSock())
        return out;
    MonitorProperties *props = m_doc->monitorProperties();

    // The light of every bar rigged Inside under it, as points along it.
    QVector<BarLight> lights;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        const FixtureRigProps rp = props->fixtureRigProps(fx->id());
        if (rp.trussId != t->id() || !underSock(rp))
            continue;
        bool complete = true;
        const QByteArray vals = valuesForDrawing(fx, &complete);
        if (vals.isEmpty())
            continue;
        const FixtureVisualTraits traits = classifyFixture(fx);
        const QVector3D centre = fixtureCentre(fx->id());
        if (traits.headCount > 1)
            lights += barLights(fx, rp, traits, vals, centre);
        else
        {
            QColor c;
            uchar dim = 0;
            if (fixtureLiveState(fx, vals, c, dim, complete) && dim > 2)
                lights << BarLight{ centre, c, dim / 255.0 * fixtureOutput(fx), dim / 255.0 };
        }
    }
    if (lights.isEmpty())
        return out;

    /* Each stretch glows with what is near it: a lit section of a bar lights
       the fabric over it and a little either side, not the whole sock. The
       fabric's own colour filters it. */
    const QColor fabric = t->sockColour();
    const float from = t->sockFrom(), to = t->sockTo();
    for (int k = 0; k < out.size(); ++k)
    {
        const float along = from + (to - from) * (k + 0.5f) / out.size();
        const QVector3D at = t->positionAt(along);
        double r = 0.0, g = 0.0, b = 0.0;
        for (const BarLight &bl : lights)
        {
            const double d = double((bl.at - at).length());
            const double fall = 1.0 / (1.0 + (d / 0.25) * (d / 0.25));
            const double e = bl.level * fall * 2.5;
            r += bl.colour.redF() * e; g += bl.colour.greenF() * e; b += bl.colour.blueF() * e;
        }
        out[k] = QVector3D(float(qMin(1.0, r * fabric.redF())), float(qMin(1.0, g * fabric.greenF())),
                           float(qMin(1.0, b * fabric.blueF())));
    }
    return out;
}

void StructureStudioView::drawSocks(QPainter &p) const
{
    // A deck top or a fabric is see-through and still where the pointer is.
    QScopedValueRollback<bool> pickable(emitPickable(), true);
    if (m_plane != Angled)
        return;
    MonitorProperties *props = m_doc->monitorProperties();
    QList<Truss *> trusses;
    if (m_kind == StageKind)
    {
        foreach (Truss *t, props->trusses())
            if (t != nullptr && layerShown(t->layerId()))
                trusses << t;
    }
    else if (m_kind == TrussKind && props->truss(m_id) != nullptr)
        trusses << props->truss(m_id);
    const double af = 0.18 + 0.82 * m_ambient;

    foreach (Truss *t, trusses)
    {
        if (t == nullptr || !t->hasSock() || t->isChildBar() || t->sockTo() - t->sockFrom() < 0.01f)
            continue;
        // The same oriented section as the truss itself (drawOneStructure()).
        const QVector3D A = t->origin();
        QVector3D L = t->positionAt(t->length()) - A;
        if (L.length() < 1e-6f)
            continue;
        L.normalize();
        QVector3D C, U;
        if (t->type() == Truss::Vertical)
        {
            C = QVector3D(1, 0, 0);
            U = QVector3D(0, 1, 0);
        }
        else
        {
            const QPointF d = t->direction();
            const double dl = std::hypot(d.x(), d.y());
            C = (dl > 1e-9) ? QVector3D(float(-d.y() / dl), float(d.x() / dl), 0.0f) : QVector3D(0, 1, 0);
            U = QVector3D(0, 0, 1);
        }
        // A little proud of the chords: fabric stretched over them.
        const float hw = qMax(0.05f, t->width()) * 0.5f * 1.06f;
        const QVector3D c1 = C * hw, u1 = U * hw;
        const QVector3D ring[4] = { -c1 - u1, c1 - u1, c1 + u1, -c1 + u1 };

        const float from = t->sockFrom(), to = t->sockTo();
        const int segments = qBound(1, int((to - from) / 0.2f + 0.5f), 200);
        const QVector<QVector3D> glow = sockGlow(t, segments);
        const QColor fabric = t->sockColour();

        auto shade = [&](const QVector3D &g) {
            /* The room on the fabric, and what glows through it -- the glow
               taking over as it grows, so a red-lit white sock reads red,
               not pink. */
            const double lit = qMin(1.0, double(qMax(g.x(), qMax(g.y(), g.z()))) * 1.5);
            const double room = af * 0.85 * (1.0 - 0.8 * lit);
            const double r = qMin(1.0, fabric.redF() * room + g.x());
            const double gg = qMin(1.0, fabric.greenF() * room + g.y());
            const double b = qMin(1.0, fabric.blueF() * room + g.z());
            QColor c = QColor::fromRgbF(float(r), float(gg), float(b));
            c.setAlpha(232);                    // fabric: the lattice a shadow through it
            return c;
        };
        auto face = [&](const QVector3D quad[4], const QColor &fill) {
            QPolygonF poly;
            QVector<double> zs;
            QVector3D mid;
            for (int i = 0; i < 4; ++i)
            {
                poly << w2s(quad[i]);
                zs << viewDepth(quad[i]) - 2e-4;
                mid += quad[i];
            }
            emitPoly(poly, viewDepth(mid / 4.0f) - 2e-4, fill, QColor(), 0.0, p, zs);
        };
        const QImage pattern = patternImage(t->sockPattern());
        if (!pattern.isNull())
        {
            /* Printed: the image stretched along each side of the sock, the
               fabric's print where its colour was, still glowing from within
               (the glow, filtered by the print). */
            for (int f = 0; f < 4; ++f)
            {
                const QVector3D quad[4] = { t->positionAt(from) + ring[f], t->positionAt(to) + ring[f],
                                            t->positionAt(to) + ring[(f + 1) % 4],
                                            t->positionAt(from) + ring[(f + 1) % 4] };
                emitPatternedFace(p, quad, pattern, fabric, t->sockPatternOpacity(),
                    [&](const QColor &print, const QVector3D &at) {
                        const float along = QVector3D::dotProduct(at - A, L);
                        const int k = qBound(0, int((along - from) / qMax(0.01f, to - from) * segments),
                                             segments - 1);
                        const QVector3D g = glow.at(k);
                        const double lit = qMin(1.0, double(qMax(g.x(), qMax(g.y(), g.z()))) * 1.5);
                        const double room = af * 0.85 * (1.0 - 0.8 * lit);
                        // White fabric's glow is the light; a print filters it.
                        const double fr = fabric.redF() > 0 ? print.redF() / fabric.redF() : 0.0;
                        const double fg = fabric.greenF() > 0 ? print.greenF() / fabric.greenF() : 0.0;
                        const double fb = fabric.blueF() > 0 ? print.blueF() / fabric.blueF() : 0.0;
                        QColor c = QColor::fromRgbF(float(qMin(1.0, print.redF() * room + g.x() * qMin(1.0, fr))),
                                                    float(qMin(1.0, print.greenF() * room + g.y() * qMin(1.0, fg))),
                                                    float(qMin(1.0, print.blueF() * room + g.z() * qMin(1.0, fb))));
                        c.setAlpha(232);
                        return c;
                    }, -2e-4);
            }
        }
        else
        for (int k = 0; k < segments; ++k)
        {
            const QVector3D s0 = t->positionAt(from + (to - from) * k / segments);
            const QVector3D s1 = t->positionAt(from + (to - from) * (k + 1) / segments);
            const QColor fill = shade(glow.at(k));
            for (int f = 0; f < 4; ++f)
            {
                const QVector3D quad[4] = { s0 + ring[f], s1 + ring[f], s1 + ring[(f + 1) % 4],
                                            s0 + ring[(f + 1) % 4] };
                face(quad, fill);
            }
        }
        // Its ends, closed where it stops short of the truss's.
        const QVector3D e0 = t->positionAt(from), e1 = t->positionAt(to);
        const QVector3D cap0[4] = { e0 + ring[0], e0 + ring[1], e0 + ring[2], e0 + ring[3] };
        const QVector3D cap1[4] = { e1 + ring[0], e1 + ring[1], e1 + ring[2], e1 + ring[3] };
        face(cap0, shade(glow.first()));
        face(cap1, shade(glow.last()));
    }
}

QVector<StructureStudioView::Occluder> StructureStudioView::occluders() const
{
    /* What can stand between a light and the eye: opaque scenery as it hangs
       now -- a curtain as its fixture has it this frame (drapePose()); its
       open or flown part is not in its pieces(), so it stops nothing; a
       scrim is seen through -- and every block of every platform.
       Each with the box it fits in, so a light can pass over everything not
       within its reach without asking. Once a frame, while painting. */
    if (m_decksValid)
        return m_occluders;
    QVector<Occluder> out;
    MonitorProperties *props = m_doc->monitorProperties();
    foreach (Scenery *sc, props->sceneries())
    {
        if (sc == nullptr || sc->isSeeThrough() || !layerShown(sc->layerId()))
            continue;
        Occluder o;
        o.scenery = sc;
        o.pose = drapePose(sc);         // a curtain where this view draws it
        bool first = true;
        const double half = double(sc->thickness()) / 2.0;
        for (const Scenery::Piece &pc : sc->pieces(o.pose))
            for (int i = 0; i <= 32; ++i)
            {
                const double u = pc.u0 + (pc.u1 - pc.u0) * i / 32.0;
                for (double off : { -half, half })
                    for (float z : { pc.z0, pc.z1 })
                    {
                        const QVector3D w = sc->pointAt(u, double(z), off);
                        o.lo = first ? w : QVector3D(qMin(o.lo.x(), w.x()), qMin(o.lo.y(), w.y()),
                                                     qMin(o.lo.z(), w.z()));
                        o.hi = first ? w : QVector3D(qMax(o.hi.x(), w.x()), qMax(o.hi.y(), w.y()),
                                                     qMax(o.hi.z(), w.z()));
                        first = false;
                    }
            }
        if (first)
            continue;                       // nothing of it hangs anywhere
        // A bowed cloth bulges between the samples: a little to spare.
        o.lo -= QVector3D(0.05f, 0.05f, 0.05f);
        o.hi += QVector3D(0.05f, 0.05f, 0.05f);
        out << o;
    }
    for (const Deck &deck : decks())
    {
        if (deck.platform == nullptr)
            continue;
        for (const StagePlatform::Block &bk : deck.blocks)
        {
            Occluder o;
            o.platform = deck.platform;
            o.block = bk;
            o.baseZ = deck.baseZ;
            const QList<QPointF> cs = deck.platform->corners(bk);
            double x0 = cs.first().x(), x1 = x0, y0 = cs.first().y(), y1 = y0;
            for (const QPointF &c : cs)
            {
                x0 = qMin(x0, c.x()); x1 = qMax(x1, c.x());
                y0 = qMin(y0, c.y()); y1 = qMax(y1, c.y());
            }
            o.lo = QVector3D(float(x0), float(y0), float(deck.baseZ));
            o.hi = QVector3D(float(x1), float(y1), float(deck.baseZ + double(bk.height)));
            out << o;
        }
    }
    return out;
}

double StructureStudioView::opaqueTowardTheEye(const QVector3D &from, const QVector3D &eye,
                                              double maxT, quint32 hostPlatform,
                                              QVector3D *normal) const
{
    double best = maxT;
    bool hit = false;
    QVector3D bestN;
    const QPointF o2(double(from.x()), double(from.y()));
    const QVector<Occluder> all = occluders();      // const: shares, never copies
    for (const Occluder &oc : all)
    {
        // Out of reach: further from the light than it has to look.
        const double dx = qMax(0.0, qMax(double(oc.lo.x() - from.x()), double(from.x() - oc.hi.x())));
        const double dy = qMax(0.0, qMax(double(oc.lo.y() - from.y()), double(from.y() - oc.hi.y())));
        const double dz = qMax(0.0, qMax(double(oc.lo.z() - from.z()), double(from.z() - oc.hi.z())));
        if (dx * dx + dy * dy + dz * dz >= best * best)
            continue;

        if (oc.scenery != nullptr)
        {
            double t = 0.0;
            QVector3D n;
            if (oc.scenery->rayHit(from, eye, t, best, 16, &n, &oc.pose) && t > 1e-4)
            {
                best = t;
                bestN = n;
                hit = true;
            }
            continue;
        }

        /* A platform's block: a box, turned with its platform. Not the one
           the light is fixed to -- its body is drawn past that one's near
           face too (the depth bias in drawOneFixture()). */
        StagePlatform *pl = oc.platform;
        if (pl->id() == hostPlatform)
            continue;
        const StagePlatform::Block &bk = oc.block;
        const QPointF lo = pl->toLocal(o2);
        const QPointF ld = pl->toLocal(o2 + QPointF(double(eye.x()), double(eye.y()))) - lo;
        const double org[3] = { lo.x(), lo.y(), double(from.z()) };
        const double dir[3] = { ld.x(), ld.y(), double(eye.z()) };
        const double mn[3] = { double(bk.x0), double(bk.y0), oc.baseZ };
        const double mx[3] = { double(bk.x1), double(bk.y1), oc.baseZ + double(bk.height) };
        double tNear = -1e30, tFar = 1e30;
        int axis = -1;
        bool miss = false;
        for (int k = 0; k < 3 && !miss; ++k)
        {
            if (qAbs(dir[k]) < 1e-12)
            {
                miss = (org[k] < mn[k] || org[k] > mx[k]);
                continue;
            }
            double t0 = (mn[k] - org[k]) / dir[k], t1 = (mx[k] - org[k]) / dir[k];
            if (t0 > t1)
                qSwap(t0, t1);
            if (t0 > tNear) { tNear = t0; axis = k; }
            tFar = qMin(tFar, t1);
            miss = (tNear > tFar);
        }
        // Starting inside a block says nothing about what is in front.
        if (miss || axis < 0 || tNear <= 1e-4 || tNear >= best)
            continue;
        const QVector3D at = from + eye * float(tNear + 1e-3);
        if (!pl->containsPoint(at.x(), at.y()))   // off a rounded front's cut corners
            continue;
        best = tNear;
        hit = true;
        const double sgn = dir[axis] > 0.0 ? -1.0 : 1.0;   // facing back along the ray
        if (axis == 2)
            bestN = QVector3D(0.0f, 0.0f, float(sgn));
        else
        {
            const QPointF a = pl->toWorld(axis == 0 ? QPointF(1.0, 0.0) : QPointF(0.0, 1.0))
                              - pl->toWorld(QPointF(0.0, 0.0));
            bestN = QVector3D(float(a.x() * sgn), float(a.y() * sgn), 0.0f);
        }
    }
    if (normal != nullptr)
        *normal = bestN.normalized();
    return hit ? best : -1.0;
}

void StructureStudioView::drawHazeGlow(QPainter &p, const QVector<BarLight> &sources,
                                       quint32 hostPlatform) const
{
    if (sources.isEmpty() || m_haze <= 0.0)
        return;
    const double haze = qMin(1.5, m_haze);
    const double room = 1.25 - 0.65 * m_ambient;
    // Overlapping halos add up: a bar's samples share its glow.
    const double share = 1.0 / qSqrt(double(sources.size()));
    const double radius = 0.25 + 0.25 * haze;               // metres of lit air
    const int n = 20;
    // Toward the eye: viewDepth() grows by one for each metre along it.
    const Trig &tr = angledTrig();
    const QVector3D eye(float(tr.sA * tr.cE), float(tr.cA * tr.cE), float(tr.sE));
    for (const BarLight &src : sources)
    {
        const double peak = qMax(src.colour.redF(), qMax(src.colour.greenF(), src.colour.blueF()));
        if (peak <= 0.004 || src.brightness <= 0.01)
            continue;
        QColor glow = QColor::fromRgbF(float(src.colour.redF() / peak), float(src.colour.greenF() / peak),
                                       float(src.colour.blueF() / peak));
        glow.setAlpha(qBound(0, int(150.0 * src.brightness * haze * room * share), 220));
        const QPointF c = w2s(src.at);
        // Its size on screen, the same however the view turns.
        const double rPx = qMax(3.0, 0.5 * (QLineF(c, w2s(src.at + QVector3D(float(radius), 0, 0))).length()
                                            + QLineF(c, w2s(src.at + QVector3D(0, 0, float(radius)))).length()));
        // The lit air between us and it: in front of its body, not inside it.
        const double z = viewDepth(src.at) + radius;   // larger is nearer

        /* ...but not in front of what stands between us and it. Lifted a flat
           half-metre toward the eye, the glow of a row of steps a foot behind
           the closed main drape sorted in front of the drape and shone through
           it. Where something opaque is nearer than that, the glow lies just
           behind its face instead -- following the face's slant across the
           disc, so a drape seen at an angle hides all of it -- and the face
           covers it as it covers the step. Nothing in the way: as it was. */
        QVector3D faceN;
        const double t = opaqueTowardTheEye(src.at, eye, radius, hostPlatform, &faceN);
        bool onFace = false;
        double fd0 = 0.0, fgx = 0.0, fgy = 0.0;      // the face's depth across the screen
        QPointF fs0;
        if (t >= 0.0)
        {
            const QVector3D at = src.at + eye * float(t);
            QVector3D a = QVector3D::crossProduct(faceN, QVector3D(0, 0, 1));
            if (a.lengthSquared() < 1e-6f)
                a = QVector3D(1, 0, 0);
            a.normalize();
            const QVector3D b = QVector3D::crossProduct(faceN, a).normalized();
            fs0 = w2s(at);
            fd0 = viewDepth(at);
            const QPointF s1 = w2s(at + a) - fs0, s2 = w2s(at + b) - fs0;
            const double d1 = viewDepth(at + a) - fd0, d2 = viewDepth(at + b) - fd0;
            const double det = s1.x() * s2.y() - s1.y() * s2.x();
            if (qAbs(det) > 1e-9)
            {
                fgx = (d1 * s2.y() - d2 * s1.y()) / det;
                fgy = (s1.x() * d2 - s2.x() * d1) / det;
                onFace = true;
            }
        }
        const double behind = 0.02;                   // metres behind the face
        auto depthAt = [&](const QPointF &q) {
            if (t < 0.0)
                return z;
            if (!onFace)                                  // the face edge-on: its one depth
                return qMin(z, fd0 - behind);
            return qMin(z, fd0 + fgx * (q.x() - fs0.x()) + fgy * (q.y() - fs0.y()) - behind);
        };
        const double zc = depthAt(c);

        /* Laid behind a face, the disc reaches below the floor where the face
           meets it -- and the floor is not in the depth buffer, so that part
           showed as a strip of glow on the floor in front of the drape. Air
           under the floor is not lit: where the face hides the light, clip the
           disc to what is above the floor. The world height of what is drawn
           at a point of the screen at a depth is affine in the three. */
        QMatrix4x4 toWorld;
        bool clipFloor = false;
        if (t >= 0.0)
        {
            const QPointF ex = w2s(src.at + QVector3D(1, 0, 0)) - c;
            const QPointF ey = w2s(src.at + QVector3D(0, 1, 0)) - c;
            const QPointF ez = w2s(src.at + QVector3D(0, 0, 1)) - c;
            const QMatrix4x4 toScreen(float(ex.x()), float(ey.x()), float(ez.x()), 0.0f,
                                      float(ex.y()), float(ey.y()), float(ez.y()), 0.0f,
                                      eye.x(), eye.y(), eye.z(), 0.0f,
                                      0.0f, 0.0f, 0.0f, 1.0f);
            toWorld = toScreen.inverted(&clipFloor);
        }
        const double z0 = viewDepth(src.at);
        auto heightAt = [&](const QPointF &q, double zq) {
            const QVector3D dw = toWorld.map(QVector3D(float(q.x() - c.x()), float(q.y() - c.y()),
                                                       float(zq - z0)));
            return double(src.at.z()) + double(dw.z());
        };

        // A fan, bright at the source and nothing at its rim.
        QPointF prev(c.x() + rPx, c.y());
        double zPrev = depthAt(prev);
        for (int i = 0; i < n; ++i)
        {
            const double a1 = 2.0 * M_PI * (i + 1) / n;
            const QPointF next(c.x() + rPx * qCos(a1), c.y() + rPx * qSin(a1));
            const double zNext = depthAt(next);
            const QPointF vp[3] = { c, prev, next };
            const double vz[3] = { zc, zPrev, zNext };
            const double va[3] = { 1.0, 0.0, 0.0 };
            prev = next;
            zPrev = zNext;
            double vh[3] = { 1.0, 1.0, 1.0 };
            int below = 0;
            if (clipFloor)
                for (int k = 0; k < 3; ++k)
                    if ((vh[k] = heightAt(vp[k], vz[k])) < 0.0)
                        ++below;
            if (below == 0)
            {
                // One mesh for the whole fan (emitLightTri() joins them).
                emitLightTri(vp[0], vp[1], vp[2], vz[0], vz[1], vz[2], va[0], va[1], va[2], glow, p);
                continue;
            }
            if (below == 3)
                continue;
            QPointF cp[4];
            double cz[4], ca[4];
            int m = 0;
            for (int k = 0; k < 3; ++k)
            {
                const int j = (k + 1) % 3;
                if (vh[k] >= 0.0)
                {
                    cp[m] = vp[k]; cz[m] = vz[k]; ca[m] = va[k];
                    ++m;
                }
                if ((vh[k] >= 0.0) != (vh[j] >= 0.0))      // crosses the floor
                {
                    const double f = vh[k] / (vh[k] - vh[j]);
                    cp[m] = vp[k] + (vp[j] - vp[k]) * f;
                    cz[m] = vz[k] + (vz[j] - vz[k]) * f;
                    ca[m] = va[k] + (va[j] - va[k]) * f;
                    ++m;
                }
            }
            for (int k = 1; k + 1 < m; ++k)
                emitLightTri(cp[0], cp[k], cp[k + 1], cz[0], cz[k], cz[k + 1],
                             ca[0], ca[k], ca[k + 1], glow, p);
        }
    }
}

QVector<StructureStudioView::BarLight> StructureStudioView::barLights(Fixture *fx,
        const FixtureRigProps &rp, const FixtureVisualTraits &traits,
        const QByteArray &vals, const QVector3D &centre) const
{
    QVector<BarLight> out;
    const int heads = qMax(1, traits.headCount);
    const QSize grid = headGrid(fx, traits);
    const int cols = grid.width();
    const int rows = grid.height();
    const QVector<int> cellHead = headsByCell(fx, cols, rows, heads);
    const int master = fixtureMasterLevel(fx, vals);
    QVector3D L, N, H;
    fixtureFrame(rp, L, N, H);
    const double len = fixtureLenM(fx->id());

    // What is lit in each column along the bar (all its rows together).
    QVector<double> cr(cols, 0.0), cg(cols, 0.0), cb(cols, 0.0), cl(cols, 0.0);
    QVector<int> cn(cols, 0);
    for (int cell = 0; cell < cellHead.size(); ++cell)
    {
        const int h = cellHead.at(cell);
        QColor c;
        uchar dim = 0;
        if (h < 0 || !fixtureHeadLiveState(fx, vals, h, c, dim, master) || dim <= 2)
            continue;
        const int col = cell % cols;
        cr[col] += c.redF(); cg[col] += c.greenF(); cb[col] += c.blueF();
        cl[col] += dim / 255.0;
        cn[col]++;
    }
    int c0 = 0;
    while (c0 < cols)
    {
        if (cn.at(c0) == 0) { ++c0; continue; }
        int c1 = c0;
        double r = 0, g = 0, b = 0, lv = 0;
        int n = 0;
        while (c1 < cols && cn.at(c1) > 0)
        {
            r += cr.at(c1); g += cg.at(c1); b += cb.at(c1); lv += cl.at(c1); n += cn.at(c1);
            ++c1;
        }
        // Lit columns c0 .. c1-1: up to six cones spread evenly along them.
        const int span = c1 - c0;
        const int samples = qBound(1, (span + 3) / 4, 6);
        /* The section's share of the bar's light -- how lit its pixels are,
           and how many of the bar's pixels they are -- times what the bar
           puts out (fixtureOutput()), spread over its cones. */
        bool known = false;
        const double output = fixtureOutput(fx, &known);
        const double level = (known ? (lv / heads) * output : lv / n) / samples;
        const QColor colour = QColor::fromRgbF(float(qMin(1.0, r / n)), float(qMin(1.0, g / n)),
                                               float(qMin(1.0, b / n)));
        for (int k = 0; k < samples; ++k)
        {
            const double colPos = c0 + (span * (k + 0.5)) / samples;          // in columns
            const float u = float((colPos / cols - 0.5) * len);
            out << BarLight{ centre + L * u, colour, level, qMin(1.0, lv / n) };
        }
        c0 = c1;
    }
    return out;
}

QVector<QVector<QVector3D> > StructureStudioView::keptWashOnScenery(const QVector3D &a, const QVector3D &b,
                                                                    const QVector3D &dir, double half,
                                                                    const FrameBeam &aperture) const
{
    if (s_referenceThrows)
        return washOnScenery(a, b, dir, half, aperture);
    /* Kept while what it lands on is as it was: the scene (decks, scenery,
       what's shown) and the driven curtains' poses. */
    // paintEvent() has it for the frame; asked outside one, worked out here.
    const quint64 scene = m_decksValid ? m_throwScene : throwScene();
    if (scene != m_washScene || m_drapeKey != m_washDrapeKey)
    {
        m_washes.clear();
        m_washScene = scene;
        m_washDrapeKey = m_drapeKey;
    }
    const WashKey key{ { a.x(), a.y(), a.z(), b.x(), b.y(), b.z(), dir.x(), dir.y(), dir.z(),
                         float(half), aperture.ax0, aperture.ax1, aperture.ay0,
                         aperture.ay1, aperture.az } };
    auto it = m_washes.find(key);
    if (it == m_washes.end())
    {
        ++m_washesWorked;
        it = m_washes.insert(key, Wash{ washOnScenery(a, b, dir, half, aperture), 0 });
    }
    it->frame = m_throwFrame;
    return it->patches;
}

QVector<QVector<QVector3D> > StructureStudioView::washOnScenery(const QVector3D &a, const QVector3D &b,
                                                                const QVector3D &dir, double half,
                                                                const FrameBeam &aperture) const
{
    QVector<QVector<QVector3D> > out;
    MonitorProperties *props = m_doc->monitorProperties();
    // Laid out once for all the rays.
    QList<Scenery::RayTarget> sceneries;
    foreach (Scenery *sc, props->sceneries())
        if (sc != nullptr && layerShown(sc->layerId()))
        {
            const Scenery::Pose pose = drapePose(sc);
            sceneries << Scenery::RayTarget(*sc, 16, &pose);
        }
    if (sceneries.isEmpty())
        return out;

    // A ray leaves through the top, then lands on the first scenery it meets.
    auto cast = [&](const QVector3D &from, const QVector3D &d, int &which, QVector3D &at) -> bool {
        if (d.z() <= 1e-4f)
            return false;
        const float s = (aperture.az - from.z()) / d.z();
        const QVector3D q = from + d * s;
        if (q.x() < aperture.ax0 || q.x() > aperture.ax1 || q.y() < aperture.ay0 || q.y() > aperture.ay1)
            return false;
        double best = 24.0;
        which = -1;
        for (int i = 0; i < sceneries.size(); ++i)
        {
            double t = 0.0;
            if (sceneries.at(i).hit(from, d, t, best) && t > 0.05)
            {
                best = t;
                which = i;
            }
        }
        if (which < 0)
            return false;
        at = from + d * float(best);
        return true;
    };

    QVector3D u = QVector3D::crossProduct(dir, QVector3D(0, 0, 1));
    if (u.lengthSquared() < 1e-6f)
        u = QVector3D(1, 0, 0);
    u.normalize();
    const QVector3D v = QVector3D::crossProduct(dir, u).normalized();
    auto ray = [&](double r, double ang) {
        const double th = half * r;
        return (dir * float(qCos(th)) + (u * float(qCos(ang)) + v * float(qSin(ang))) * float(qSin(th))).normalized();
    };

    QHash<int, QVector<QVector3D> > hits;      // per piece of scenery
    static const int RINGS = 4, SECTORS = 32;
    const QVector3D apexes[2] = { a, b };
    for (const QVector3D &from : apexes)
    {
        // Rings out to the edge; between a hit and a miss, find the edge.
        QVector<int> lastRing(SECTORS, -2);
        for (int ri = 0; ri <= RINGS; ++ri)
        {
            const double r = double(ri) / RINGS;
            const int n = (ri == 0) ? 1 : SECTORS;
            QVector<int> ring(SECTORS, -2);
            for (int si = 0; si < n; ++si)
            {
                const double ang = 2.0 * M_PI * si / SECTORS;
                int w = -1;
                QVector3D at;
                const bool hit = cast(from, ray(r, ang), w, at);
                if (hit)
                    hits[w] << at;
                ring[si] = hit ? w : -1;
                if (ri == 0)
                    for (int k = 0; k < SECTORS; ++k) ring[k] = ring[0];
                /* Radially (from the ring inside) and around (from the
                   neighbour): where one lands and the other does not, the
                   edge of the patch -- the cyc's top, say -- lies between. */
                auto refine = [&](double r0, double a0, double r1, double a1, bool hit0) {
                    for (int it = 0; it < 6; ++it)
                    {
                        const double rm = 0.5 * (r0 + r1), am = 0.5 * (a0 + a1);
                        int wm = -1;
                        QVector3D atm;
                        if (cast(from, ray(rm, am), wm, atm) == hit0) { r0 = rm; a0 = am; }
                        else { r1 = rm; a1 = am; }
                    }
                    int wm = -1;
                    QVector3D atm;
                    const double rh = hit0 ? r0 : r1, ah = hit0 ? a0 : a1;
                    if (cast(from, ray(rh, ah), wm, atm))
                        hits[wm] << atm;
                };
                if (ri > 0)
                {
                    const bool inner = lastRing[si] >= 0;
                    if (inner != hit)
                        refine(double(ri - 1) / RINGS, ang, r, ang, inner);
                    if (si > 0 && (ring[si - 1] >= 0) != hit)
                        refine(r, 2.0 * M_PI * (si - 1) / SECTORS, r, ang, ring[si - 1] >= 0);
                    if (si == SECTORS - 1 && (ring[0] >= 0) != hit)
                        refine(r, ang, r, 2.0 * M_PI, hit);
                }
            }
            lastRing = ring;
        }
    }

    // Each piece's patch: the outline of where it was hit, on its own surface.
    for (auto it = hits.constBegin(); it != hits.constEnd(); ++it)
    {
        const QVector<QVector3D> &pts = it.value();
        if (pts.size() < 3)
            continue;
        QVector3D c;
        for (const QVector3D &q : pts) c += q;
        c /= float(pts.size());
        // In the cloth's own plane: along it horizontally, and up.
        QVector3D along = pts.first() - c;
        along.setZ(0.0f);
        for (const QVector3D &q : pts)
        {
            QVector3D d = q - c; d.setZ(0.0f);
            if (d.lengthSquared() > along.lengthSquared())
                along = d;
        }
        if (along.lengthSquared() < 1e-8f)
            along = QVector3D(1, 0, 0);
        along.normalize();
        QVector<QPair<QPointF, QVector3D> > p2;
        for (const QVector3D &q : pts)
            p2 << qMakePair(QPointF(double(QVector3D::dotProduct(q - c, along)), double(q.z() - c.z())), q);
        std::sort(p2.begin(), p2.end(), [](const QPair<QPointF, QVector3D> &l, const QPair<QPointF, QVector3D> &r) {
            return l.first.x() < r.first.x() || (l.first.x() == r.first.x() && l.first.y() < r.first.y());
        });
        auto cross = [](const QPointF &o, const QPointF &x, const QPointF &y) {
            return (x.x() - o.x()) * (y.y() - o.y()) - (x.y() - o.y()) * (y.x() - o.x());
        };
        QVector<QPair<QPointF, QVector3D> > h(2 * p2.size());
        int k = 0;
        for (int i = 0; i < p2.size(); ++i)
        {
            while (k >= 2 && cross(h[k - 2].first, h[k - 1].first, p2[i].first) <= 0) --k;
            h[k++] = p2[i];
        }
        for (int i = p2.size() - 2, t = k + 1; i >= 0; --i)
        {
            while (k >= t && cross(h[k - 2].first, h[k - 1].first, p2[i].first) <= 0) --k;
            h[k++] = p2[i];
        }
        QVector<QVector3D> patch;
        for (int i = 0; i < k - 1; ++i)
            patch << h[i].second;
        out << patch;
    }
    return out;
}

bool StructureStudioView::emitDirection(Fixture *fx, const FixtureRigProps &rp,
                                       const FixtureVisualTraits &traits,
                                       QVector3D &dir) const
{
    if (fx == nullptr)
        return false;
    if (traits.kind == FixtureSilhouette::Mover && fixtureAimDirection(fx, rp, dir))
        return true;
    /* Anything that does not aim itself: the one rule the 2D plot's
       footprint and star field use too (RigHeads::fixedThrow, RC8) -- out
       of its face, its riser or deck; down off a truss. */
    return RigHeads::fixedThrow(m_doc, fx->id(), traits.headCount,
                                traits.kind == FixtureSilhouette::Mover, dir);
}

/* How much of a fixture's OUTPUT reaches the camera, 0..1.
 *
 * Inside its declared cone, all of it. Outside, it tapers to a floor rather
 * than to nothing: a lamp pointing away from you is not invisible, you can
 * still see that it is lit. An undeclared lens (0) means no falloff at all --
 * most definitions in the wild say 0, and dimming those by viewing angle would
 * black out half a rig for no reason. */
double StructureStudioView::beamVisibility(Fixture *fx, const FixtureRigProps &rp,
                                          const FixtureVisualTraits &traits,
                                          double beamDeg) const
{
    /* Only where "the angle you are viewing from" is a real thing. viewDepth()
       is built from the azimuth/elevation camera and means nothing in the flat
       planes, whose eye direction is fixed by the plane itself; dimming a
       fixture in a Front elevation would be a surprise, not a feature. */
    if (m_plane != Angled)
        return 1.0;

    if (beamDeg <= 0.0 || beamDeg >= 360.0)
        return 1.0;
    /* A cone we assumed (the definition says 0) is a guess: it is drawn, but
       never used to dim the fixture, as an undeclared lens never was. */
    if (traits.beamAssumed)
        return 1.0;
    const double beam = beamDeg;

    QVector3D throwDir;                 // not "emit": that is a Qt keyword macro
    if (emitDirection(fx, rp, traits, throwDir) == false)
        return 1.0;

    const double cosA = double(QVector3D::dotProduct(throwDir, toViewer()));
    const double off = qAcos(qBound(-1.0, cosA, 1.0));
    const double half = qDegreesToRadians(beam / 2.0);
    // Taper over the cone's own width again, or 25 degrees, whichever is more:
    // a 10-degree spot should not snap from full to floor over five degrees.
    const double edge = qMin(M_PI, half + qMax(half, qDegreesToRadians(25.0)));

    static const double FLOOR = 0.15;
    if (off <= half)  return 1.0;
    if (off >= edge)  return FLOOR;
    return 1.0 - (1.0 - FLOOR) * ((off - half) / (edge - half));
}

QColor StructureStudioView::bodyShade() const
{
    const double af = 0.18 + 0.82 * m_ambient;
    const int v = qBound(0, qRound(BODY_GREY * af), 255);
    return QColor(v, v, v);
}

QColor StructureStudioView::shadeLive(const QColor &live, uchar dim,
                                     const QColor &unlit, double visibility) const
{
    /* Two separate things contribute, and both have to stay true: what the
       lamp is EMITTING, and how much of its BODY the room reveals. A lamp at
       full is its own colour whatever the room is doing; a lamp at zero is not
       invisible -- it is an object sitting in the space, faintly seen at
       blackout and plainly under work light.
     *
     * Cross-fading between the two is what holds both. Scaling the EMITTED
     * colour by max(emit, room) -- the previous rule -- left an RGB fixture at
     * zero as pure BLACK, since there is nothing there to scale up: black
     * times anything is still black. That is what turned every idle fixture in
     * the overview into a black rectangle. */
    /* visibility is how much of the output actually reaches the camera. As it
       falls the room takes over, which is right: what you are left looking at
       is the fixture's body, not its beam. */
    const double emit_ = qBound(0.0, dim / 255.0, 1.0) * qBound(0.0, visibility, 1.0);
    const double roomLit = 0.12 + 0.28 * m_ambient;
    auto mix = [&](int e, int u) {
        return qBound(0, qRound(e * emit_ + u * roomLit * (1.0 - emit_)), 255);
    };
    return QColor(mix(live.red(), unlit.red()),
                  mix(live.green(), unlit.green()),
                  mix(live.blue(), unlit.blue()));
}

/* One pixel of a multi-head fixture, in its own colour.
 *
 * Falls back to the fixture-wide colour when live output is off, or when the
 * head has nothing of its own to say -- so a plain bar looks exactly as it
 * did. */
QColor StructureStudioView::pixelColor(Fixture *fx, const QByteArray &values,
                                      int head, const QColor &fallback,
                                      const QColor &unlit, double visibility,
                                      int masterLevel) const
{
    if (!m_liveValues || fx == nullptr)
        return fallback;
    QColor hc = unlit;
    uchar hd = 0;
    if (fixtureHeadLiveState(fx, values, head, hc, hd, masterLevel) == false)
        return fallback;
    return shadeLive(hc, hd, unlit, visibility);
}

QRectF StructureStudioView::parBodyRect(const FixtureVisualTraits &traits, const QPointF &c) const
{
    /* Its real declared footprint when there is one, a sane default
       otherwise (most bundled defs still leave Width/Height at 0) -- in a
       stage look's proportions when it has one: a followspot long, a staff
       thin and tall. */
    double wPx = (traits.physW > 0.0f) ? qMax(8.0, double(traits.physW) * m_scale) : 10.0;
    double hPx = (traits.physH > 0.0f) ? qMax(8.0, double(traits.physH) * m_scale) : wPx * 0.85;
    if (traits.look != Fixture::AutoLook && traits.physW <= 0.0f && traits.physH <= 0.0f)
    {
        const QSizeF look = stageLookDefaultSize(traits.look, 10.0, m_plane != Top);
        wPx = look.width();
        hPx = look.height();
    }
    return QRectF(c.x() - wPx * 0.5, c.y() - hPx * 0.5, wPx, hPx);
}

void StructureStudioView::drawOneFixture(QPainter &p, quint32 fid,
                                        bool nameEveryone) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    Fixture *fx = m_doc->fixture(fid);
    const QPointF c = w2s(fixtureCentre(fid));
    const bool hi = tinted(fid);
    /* The selection's edge is drawn from Dim up; in a Blackout there is none
       (a drag keeps its own, dragBelowDim). */
    const bool hiEdge = hi && m_ambient >= kRoomColourFull;
    const bool drag = (fid == m_dragFid);
    // Its name is written by the hazards, or beside its mark (drawPickMarks()).
    const bool named = hazardNamed(fid)
                       || (picksMarked() && m_highlight.contains(fid) && m_pickNames.namesAlone(fid));
    /* Below Dim a dragged body is not lit in the drag's amber
       (selectionFill()); in the flat views its outline says it is the one
       being dragged, as a selection's does. */
    const bool dragBelowDim = drag && m_ambient < kRoomColourFull;

    QColor col = props->fixtureGelColor(fid, 0, 0);
    if (!col.isValid() || col == QColor(Qt::black))
        col = QColor(90, 160, 235);

    /* What the fixture looks like with its lamp OFF. Kept separate from the
       live colour below, because the room lights the body and the lamp lights
       itself, and a fixture at zero still has a body. */
    const QColor unlit = col;

    /* Everything below needs these, and both cost real work: classifyFixture()
       walks the definition, and liveValuesFor() is a hash lookup. Fetch each
       ONCE per fixture per frame -- classify was being run twice, and the
       values were being fetched once per HEAD, which on this rig is six
       thousand lookups a frame for no gain. */
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    const FixtureVisualTraits traits = classifyFixture(fx);
    bool valsComplete = true;
    const QByteArray vals = valuesForDrawing(fx, &valsComplete);
    const bool showingOutput = (vals.isEmpty() == false);
    /* Once per fixture, not once per head -- see fixtureMasterLevel(). */
    const int master = showingOutput ? fixtureMasterLevel(fx, vals) : -1;

    /* Live output, when the rig is actually running. The gel colour above is
       what a fixture looks like UNLIT; showing that while a show plays makes
       the overview a diagram rather than a picture of the rig.
     *
       visibility is how much of this fixture's output can reach the camera
       from where we are standing: a head with a fixed cone pointed away should
       not blaze at you. */
    /* What this fixture is throwing RIGHT NOW: a zoom head's cone is a live
       value, not a property of its definition. */
    const double beamNow = showingOutput ? fixtureBeamAngle(fx, vals, traits)
                                         : double(traits.beamMaxDeg);
    const double visibility =
        showingOutput ? beamVisibility(fx, rp, traits, beamNow) : 1.0;

    bool emitting = false;
    QColor slotCol[3];                      // a staff's Color 1/2/3 as shown
    int slotCount = 0;
    if (showingOutput)
    {
        QColor live = col;
        uchar dim = 0;
        /* The dark half of a strobe flash, and a shut shutter: the lens goes
           dark with the beam; CTO / CTB tint the lens as they do the light. */
        const BeamExtras lensEx = beamExtras(fx, vals, valsComplete);
        if (lensEx.strobeHz > 0.0)
            markOpticsAnimating();
        if (fixtureLiveState(fx, vals, live, dim, valsComplete)
            && beamExtrasPass(lensEx, opticsTime(), live))
        {
            col = shadeLive(live, dim, unlit, visibility);
            emitting = true;
            if (traits.look == Fixture::StaffLook)
            {
                QColor raw[3];
                slotCount = fixtureColourSlots(fx, vals, raw);
                for (int s = 0; s < 3; ++s)
                    if (raw[s].isValid())
                        slotCol[s] = shadeLive(raw[s], dim, unlit, visibility);
            }
        }
    }
    if (!emitting)
    {
        /* Not showing output: the fixture is just an object in the room, and
           its plot colour is not light -- below Dim it drains to grey
           (roomInk()), so a Blackout shows no colour it is not emitting. */
        const double af = 0.30 + 0.70 * m_ambient;
        col = roomInk(col);
        col = QColor(qRound(col.red() * af), qRound(col.green() * af),
                     qRound(col.blue() * af));
    }
    /* Selected or dragged: the selection's colour in the room's light. In a
       Blackout a selected body stays as dark as it is and the selection is
       its edge (overlapAwareEdgeColor()), the selection grey, never a lit
       green -- a dragged one too, never a lit amber. */
    if (drag)     col = selectionFill(col, QColor(255, 196, 64));
    else if (hi)  col = selectionFill(col);


    // Tower-shelf mount, in an elevation: a fixture resting on (or hung
    // under) a shelf isn't "a bar running along something" the way a
    // truss/pipe mount is — it's a unit sitting ON a surface, or hanging
    // FROM one, and needs to actually read as a body with real size doing
    // that, not a floating bar. Draw a sized trapezoid instead of the
    // generic bar+head-ticks: base flush with the shelf, body rising
    // above it when sitting (FloorMounted), or the SAME shape mirrored —
    // base flush with the shelf, body hanging below — when TopHung. The
    // mirroring is what makes "hung" actually look inverted rather than
    // just "the same icon, slightly lower."
    /* On a pixel path (a ring in a fountain, a wand): its LEDs where the
       path puts them, and nothing else -- no body, no beam. */
    if (m_plane == Angled && rp.pixelPath != 0 && drawPixelPath(p, fid, fx, vals, valsComplete))
        return;
    if (m_plane == Angled)
    {
        /* One rule for every fixture kind here: a solid box in its own
           orientation. The flat views' silhouettes (mover yokes, bar
           tick-marks) are drawn in SCREEN space and would swing round to
           face the camera, which is exactly what "the moving heads follow
           me" was. */
        QVector3D corner[8];
        fixtureBoxCorners(fid, traits, corner);
        // A laser's parts, once drawn: its beams leave from its apertures.
        ProjectorParts projector;
        bool haveProjector = false;

        /* A fixture rigged INSIDE a step is inside a solid box whose faces
           each sort as a single depth, so the near face covers it unless it
           happens to sit in front of that face's midpoint. Off-axis that left
           only the nearest one or two visible -- and being able to see what is
           rigged inside a clear-topped step is the entire reason for putting
           it there. Lift it just past the container's nearest face so it is
           visible from every angle, the way its own pixels are lifted past
           their housing. */
        double depthBias = 0.0;
        {
            /* Only for what is in the box or on its faces. Something standing
               on top of a deck is above it, not in it: lifted to the box's
               near face it drew through whatever stands in front of it on the
               same deck -- a fountain's flame through its walls. */
            const quint32 plId = rp.onRiser() ? rp.riserPlatformId
                               : (rp.onDeck() && rp.placement == FixtureRigProps::Inside) ? rp.deckPlatformId
                                              : FixtureRigProps::invalidPlatformId();
            if (StagePlatform *host = props->platform(plId))
            {
                /* Three layers, working outward from the step: its own faces,
                   then whatever is rigged INSIDE it, then whatever is mounted
                   ON its surface. Lifting only the inside units put them in
                   front of the LED tape on the OUTSIDE of the same step, which
                   is backwards -- from out here the tape is the nearer thing. */
                const double layer =
                    (rp.placement == FixtureRigProps::Inside) ? 1e-4 : 3e-4;
                const float hx0 = host->originX(), hy0 = host->originY();
                const float hb0 = props->platformBaseZ(plId);
                QVector3D hc[8];
                boxCorners(hc, hx0, hy0, hb0,
                           hx0 + host->width(), hy0 + host->depth(), hb0 + host->height());
                turnCorners(hc, host);
                depthBias = qMax(0.0, boxNearFaceDepth(hc) + layer
                                      - boxNearFaceDepth(corner));
            }
        }

        if (traits.kind == FixtureSilhouette::Mover)
        {
            /* Point the head where it is actually aimed, while showing live
               output. drawMoverSolid()'s aim parameter was plumbed through when
               the silhouette was built, precisely so this could arrive without
               touching the shape code. */
            /* Where this head is pointed.
             *
               The SELECTED SCENE wins. If it carries an Aim palette naming a
               target, that is where the head is being told to go, and it is
               what the studio is drawing dashed lines to -- the two views have
               to agree or the aim is unreadable.
             *
               This used to prefer live DMX, on the reasoning that the rig's
               actual output beats an intention. That is wrong in the case that
               matters: a head that nothing is driving reads as pan 0, tilt 0,
               and fixtureAimDirection() reports that perfectly happily as a
               real direction. So merely SELECTING a followspot scene left every
               head pointing downstage, because all-zero DMX is not "aimed
               there", it is "nothing is driving this" -- and the two are
               indistinguishable from the channel values alone. When the scene
               is actually running, the DMX aims at the target anyway and the
               two agree. */
            /* ...UNTIL the scene runs. Then the DMX is the truth: an effect
               that moves the heads round the target (Stage Shape, an orbit
               on an Aim look) sends them somewhere other than the target
               itself, and drawing them all converged on it hid the effect
               completely -- "if I make changes to the effect I don't see
               changes in the rig view". */
            /* One look per head. A two-arm fixture's arms pan, tilt and colour
               on their own channels, so reading the first head for both drew
               them as twins whatever the desk was doing. A scene target still
               aims every head at it. */
            const int units = qMax(1, traits.headCount);
            QVector<MoverHeadLook> looks(units);
            for (int u = 0; u < units; ++u)
                looks[u].aim = moverAim(fid, u);
            // The target, for the dashed trace below -- not once it runs.
            QVector3D aimPt;
            // Focus mode's head traces to its reference, where its beam goes.
            const bool aimed = (m_liveValues && focusIntentPoint(m_doc, fid, aimPt))
                || (!(m_liveValues && activeSceneRunning()) && aimPointFor(fid, aimPt));

            /* The beam's strength and colour are the fixture's own OUTPUT, not
               the shaded body colour.
             *
               Two things must not leak in here. Room ambient: a beam is light
               in the air, and dimming it by the work lights is backwards --
               drawBeamCone() handles the room itself, by making beams read
               STRONGER as the room goes down. And beamVisibility: that says how
               much of the lens you can see from where you are standing, which
               is the opposite question. A head pointed away from you is
               precisely when its beam is most worth drawing. */
            double beamLevel = 0.0;
            double beamFrost = 0.0;
            BeamExtras ex;
            // Read with beams off too: the LEDs on a wash's face still light.
            if (showingOutput)
            {
                ex = beamExtras(fx, vals, valsComplete);
                /* The gobo and prism it throws through are the fixture's,
                   the same for every head: worked out once, not once a
                   head (a 64-pixel bar walked its channels 64 times). */
                BeamOptics::Optics fixtureOptics;
                bool haveOptics = false;
                beamFrost = ex.frost;
                if (ex.strobeHz > 0.0)
                    markOpticsAnimating();
                for (int u = 0; u < units; ++u)
                {
                    QColor live = unlit;
                    uchar dim = 0;
                    const bool got = (units > 1)
                        ? fixtureHeadBeamState(fx, vals, u, live, dim, valsComplete)
                        : fixtureLiveState(fx, vals, live, dim, valsComplete);
                    if (got)
                    {
                        /* A gel (patch list, Gel column) filters the light:
                           the beam and lens take its colour, as a gelled
                           lamp does -- white through blue is blue. */
                        const QColor gel = m_doc->monitorProperties()->fixtureGelColor(fid, 0, 0);
                        live = gelled(live, gel);
                        if (!beamExtrasPass(ex, opticsTime(), live))
                            dim = 0;
                        looks[u].beamLevel = dim / 255.0;
                        looks[u].beamColour = live;
                        beamLevel = qMax(beamLevel, looks[u].beamLevel);
                        // The gobo and prism it throws through.
                        if (!haveOptics)
                        {
                            fixtureOptics = BeamOptics::opticsFor(fx, vals, opticsTime(), m_doc->monitorProperties());
                            haveOptics = true;
                        }
                        looks[u].optics = fixtureOptics;
                        // A gobo's picture is sharp, whatever the lens.
                        looks[u].optics.softness = looks[u].optics.mask.isNull() ? traits.edgeSoftness : 0.0;
                        looks[u].optics = BeamOptics::frosted(looks[u].optics, ex.frost);
                        if (looks[u].optics.animated)
                            markOpticsAnimating();
                    }
                }
            }
            /* Its colour ring, from the same snapshot: what the ring's
               macro channel says (off, a colour, a chase stepping round on
               the optics clock). Dark glass when output isn't shown. */
            if (traits.ringChannel >= 0)
            {
                bool chasing = false;
                QVector<QColor> ring;
                if (showingOutput)
                    ring = colourRingLive(fx, vals, opticsTime(), 16, &chasing);
                if (ring.isEmpty())
                    ring.fill(QColor(Qt::black), 16);
                looks[0].ring = ring;
                if (chasing)
                    markOpticsAnimating();
            }
            drawMoverSolid(p, fid, traits, col, looks, !showingOutput,
                           beamNow * frostWiden(beamFrost));

            /* Say where it is aimed -- but ONLY when the beam is not already
               saying it.
             *
               A lit head throws a beam, and the beam IS the answer; a dashed
               line beside it is clutter ("rig shouldn't show lines, should show
               the actual beams"). A head that is aimed but dark has nothing to
               show at all, though: at whole-rig zoom a mover is a few pixels
               across, so turning its box toward the target is invisible. That
               is the case the trace is for, and it is what the studio draws. */
            if (aimed && (!m_beams || beamLevel <= 0.01))
                drawAimTrace(p, fixtureCentre(fid), aimPt,
                             m_aimTarget.value(fid).colour);
        }
        else if (traits.projector)
        {
            /* A laser looks like one (Q172 part B): its box in a U yoke, the
               aperture window toward where it throws, lit in what it is
               sending. The housing is a neutral object in the room; the
               light is in the apertures and the beams. */
            QColor live = unlit;
            uchar dim = 0;
            const bool lit = showingOutput && fixtureLiveState(fx, vals, live, dim, valsComplete);
            const QColor housing = (drag || hi) ? col : QColor(BODY_GREY, BODY_GREY, BODY_GREY);
            projector = drawProjectorSolid(p, fid, fx, rp, traits, housing, live,
                                           lit ? dim / 255.0 : 0.0, !(drag || hi), depthBias);
            haveProjector = true;
        }
        else if (traits.headCount > 1)
        {
            // A pixel bar: neutral housing, ambient-lit like any object, with
            // the pixels below carrying the colour.
            const QColor body(BODY_GREY, BODY_GREY, BODY_GREY);
            drawSolidBox(p, corner, (drag || hi) ? col : body,
                         overlapAwareEdgeColor(fid, (drag || hi) ? col : body), 255,
                         !(drag || hi), depthBias);
        }
        else if (traits.kind == FixtureSilhouette::Lantern)
        {
            QColor live = unlit;
            uchar dim = 0;
            const bool lit = showingOutput && fixtureLiveState(fx, vals, live, dim, valsComplete);
            const double af = 0.30 + 0.70 * m_ambient;
            const QColor cage = (drag || hi) ? col
                              : QColor(qRound(70 * af), qRound(70 * af), qRound(74 * af));
            const QVector<QVector3D> ledPts =
                RigHeads::lightPoints(m_doc, fid, m_lanternPixels->deviceLeds(fx));
            LanternPixels::Frame leds;
            if (lit)
                leds = m_lanternPixels->frame(fx, vals, qMax(1, ledPts.size()), live, dim / 255.0,
                                              valsComplete);
            drawLanternSolid(p, corner, cage, live, lit ? dim / 255.0 : 0.0, depthBias,
                             ledPts, leds.leds, leds.tag, RigHeads::clearGlass(m_doc, fid));
        }
        else
            drawSolidBox(p, corner, col, overlapAwareEdgeColor(fid, col, showingOutput), 255, !showingOutput,
                         depthBias);

        /* Washes, pars and bars throw light too. Only movers did -- the whole
           beam pass lived inside drawMoverSolid -- so "mounted T1-W, set it to
           white wash, don't see any light from it" was the model saying that a
           fixture which cannot move cannot shine, which is nonsense on a stage
           where most of the light comes from things bolted in one direction.

           One cone per fixture, not one per head: a 64-pixel bar is one
           luminaire washing one area, and sixty-four cones of it would cost the
           frame everything the threading just bought. Where it points is
           emitDirection()'s answer -- down off a truss, out from the riser it
           is buried in -- which is the same vector the view already uses to
           decide how much of the lens you can see. */
        /* In haze, the air round a lit bar or par glows -- by how bright its
           pixels are, so LED strip with few lumens still shows in heavy haze
           ("with haze up and lights down for the leds I am not seeing much
           haze"). A lantern has its own halo; a mover its beam; a bar inside
           something glows where its light gets out (collectInsideLight()). */
        if (m_haze > 0.0 && showingOutput && m_plane == Angled
            && rp.placement != FixtureRigProps::Inside
            && traits.kind != FixtureSilhouette::Mover && !traits.omni && !traits.flame)
        {
            QVector<BarLight> glows;
            if (traits.headCount > 1)
                glows = barLights(fx, rp, traits, vals, fixtureCentre(fid));
            else
            {
                QColor c;
                uchar dim = 0;
                if (fixtureLiveState(fx, vals, c, dim, valsComplete) && dim > 2)
                    glows << BarLight{ fixtureCentre(fid), c, 0.0, dim / 255.0 };
            }
            drawHazeGlow(p, glows, rp.onRiser() ? rp.riserPlatformId
                                 : rp.onDeck() ? rp.deckPlatformId
                                               : FixtureRigProps::invalidPlatformId());
        }

        /* A silk flame: on or off, as its relay is -- past half on -- and when
           on, the silk rising off it in its own orange and yellow, lighting
           what is near it the same warm colour. */
        if (traits.flame)
        {
            QColor live = col;
            uchar dim = 0;
            const bool on = showingOutput && fixtureLiveState(fx, vals, live, dim, valsComplete)
                            && dim >= 128;
            if (on)
            {
                const QLCPhysical phys = (fx->fixtureMode() != nullptr) ? fx->fixtureMode()->physical()
                                                                        : QLCPhysical();
                const double w = (phys.width() > 0) ? phys.width() / 1000.0 : 0.3;
                /* The silk starts at the fountain's inner wall top (its own
                   top when it is not in one) and rises its fire height. */
                const QVector3D c = fixtureCentre(fid);
                MonitorProperties *mp = m_doc->monitorProperties();
                const float z0 = Fountain::flameBottom(m_doc, mp, fid);
                const float fh = Fountain::flameHeight(m_doc, mp, fid);
                double litLevel = 0.0;
                const QColor lit = fountainUplight(fid, &litLevel);
                drawSilkFlame(p, QVector3D(c.x(), c.y(), z0), w, fh, 1.0, double(fid) * 1.618,
                              lit, litLevel);
                FrameBeam fb{ QVector3D(c.x(), c.y(), z0 + fh * 0.3f), QVector3D(0, 0, -1), M_PI, 6.0,
                              QColor(255, 130, 35), 0.6 * fixtureOutput(fx) };
                fb.omni = true;
                beamsOut() << fb;
                markOpticsAnimating();          // it moves: keep drawing it
            }
        }
        /* All round (a lantern): no cone to draw -- its glow is drawn with its
           body -- but what it lights near it, it lights. */
        else if (traits.omni && showingOutput)
        {
            QColor live = col;
            uchar dim = 0;
            if (fixtureLiveState(fx, vals, live, dim, valsComplete) && dim > 2)
            {
                /* What its LEDs add up to, where it is built of them: an
                   effect lights the truss in what the LEDs are showing, not
                   in the look's colour 1. */
                double level = dim / 255.0;
                const int ledCount = RigHeads::lightLeds(m_doc, fid, m_lanternPixels->deviceLeds(fx));
                if (ledCount > 0)
                {
                    const LanternPixels::Frame leds =
                        m_lanternPixels->frame(fx, vals, ledCount, live, level, valsComplete);
                    double sr = 0.0, sg = 0.0, sb = 0.0;
                    foreach (const QColor &lc, leds.leds)
                    {
                        sr += lc.redF(); sg += lc.greenF(); sb += lc.blueF();
                    }
                    const double n = qMax(1, leds.leds.size());
                    const double peak = qMax(sr, qMax(sg, sb)) / n;
                    if (peak > 0.0)
                    {
                        live = QColor::fromRgbF(float(sr / n / peak), float(sg / n / peak),
                                                float(sb / n / peak));
                        level = peak;
                    }
                    else
                        level = 0.0;
                }
                FrameBeam fb{ fixtureCentre(fid), QVector3D(0, 0, -1), M_PI, 10.0, live,
                              level * fixtureOutput(fx) };
                fb.omni = true;
                beamsOut() << fb;
            }
        }
        else if (traits.kind != FixtureSilhouette::Mover && m_beams && showingOutput
                 && !underSock(rp))   // a socked bar glows through the fabric instead
        {
            QColor live = col;
            uchar dim = 0;
            QVector3D dir;
            const BeamExtras ex = beamExtras(fx, vals, valsComplete);
            if (ex.strobeHz > 0.0)
                markOpticsAnimating();
            if (fixtureLiveState(fx, vals, live, dim, valsComplete)
                && dim > 2
                && beamExtrasPass(ex, opticsTime(), live)
                && emitDirection(fx, rp, traits, dir))
            {
                /* A declared lens wins. Without one, a fixture that cannot
                   move is a wash, not a spot: 40 degrees reads as a spread of
                   light rather than the 14-degree shaft a mover falls back to. */
                const double declared = fixtureBeamAngle(fx, vals, traits);
                /* A declared flood (180: half of everything in front of it)
                   is not a cone that can be drawn; a very wide one is. */
                const double deg = (declared >= 170.0) ? 150.0
                                 : (declared > 0.0) ? declared : 40.0;
                /* A laser's light leaves its window, not the middle of its
                   box -- which, standing on a deck, is up in its yoke. */
                const QVector3D apex = (haveProjector && !projector.apertures.isEmpty())
                    ? projector.apertures.at(projector.apertures.size() / 2)
                    : fixtureCentre(fid);
                const double half = qDegreesToRadians(deg / 2.0) * frostWiden(ex.frost);
                BeamOptics::Optics optics = BeamOptics::opticsFor(fx, vals, opticsTime(), m_doc->monitorProperties());
                optics.softness = optics.mask.isNull() ? traits.edgeSoftness : 0.0;
                optics = BeamOptics::frosted(optics, ex.frost);
                if (optics.animated)
                    markOpticsAnimating();
                /* A bar of pixels is not a lamp in its middle ("the source
                   appears centred on the matrix, not using the individual
                   LEDs"): its light comes from the lit pixels, section by
                   section along it, each in its own colour. A row of cones
                   spread along each lit section shares that section's light;
                   a single head is the one cone it always was. */
                const double fixedLevel = dim / 255.0 * fixtureOutput(fx);
                /* A sky laser throws a field of stars, a laser pencil beams
                   -- not a cone of soft light. */
                const bool special = traits.stars || traits.laser;
                if (traits.stars)
                {
                    const double starDeg = (declared > 0.0 && declared < 170.0) ? declared : 100.0;
                    drawStarField(p, fid, fx, vals, apex, dir, qDegreesToRadians(starDeg / 2.0),
                                  live, fixedLevel);
                }
                else if (traits.laser)
                {
                    const int beams = qMax(1, traits.beamsPerHead);
                    QVector3D side = QVector3D::crossProduct(dir, QVector3D(0, 0, 1));
                    if (side.length() < 1e-3f)
                        side = QVector3D(1, 0, 0);
                    side.normalize();
                    for (int b = 0; b < beams; ++b)
                    {
                        const double a = (beams > 1) ? qDegreesToRadians(deg) * ((b / double(beams - 1)) - 0.5)
                                                     : 0.0;
                        drawLaserBeam(p, apex, dir.normalized() * float(qCos(a)) + side * float(qSin(a)),
                                      live, fixedLevel);
                    }
                }
                // A laser is one source, its window, however its heads split.
                const QVector<BarLight> sources = (traits.headCount > 1 && !special && !haveProjector)
                    ? barLights(fx, rp, traits, vals, apex) : QVector<BarLight>();
                if (sources.isEmpty() && !special)
                {
                    const double level = fixedLevel;
                    drawBeamCone(p, apex, dir, half, live, level, 1.0, &optics, m_shadowLights.contains(fid));
                    beamsOut() << FrameBeam{ apex, dir.normalized(), half,
                                               beamThrow(apex, dir.normalized()),
                                               live, level };
                }
                for (const BarLight &bl : sources)
                {
                    drawBeamCone(p, bl.at, dir, half, bl.colour, bl.level, 1.0, &optics,
                                 m_shadowLights.contains(fid));
                    beamsOut() << FrameBeam{ bl.at, dir.normalized(), half,
                                               beamThrow(bl.at, dir.normalized()),
                                               bl.colour, bl.level };
                }
            }
        }

        /* Pixels on the face pointing at us -- when a grid is declared AND the
           pixels are big enough to see.
         *
         * A 64-pixel Step Row is one fixture but sixty-four primitives, and
         * this rig has ninety-six of them: about 6000 of the frame's ~7800 ops
         * were dots under 2 px across. Culling those costs nothing visually --
         * at that size they merge into the body anyway -- and hands back most
         * of the frame time. */
        /* A declared grid wins; otherwise a single row of however many heads
           there are, which is what a strip actually is. The elevation path has
           always fallen back that way -- requiring a declared layout HERE left
           every multi-head bar whose definition omits <Layout> (the wall
           washers, for instance) as a blank dark housing in the angled view
           while the same fixture showed its heads in the flat views. */
        const QSize grid = headGrid(fx, traits);
        const int cols = grid.width();
        const int rows = grid.height();
        const double pxPerPixel = QLineF(w2s(corner[0]), w2s(corner[1])).length()
                                  / qMax(1, cols);
        const QVector<int> cellHead = headsByCell(fx, cols, rows, traits.headCount);
        // A laser's heads are its colours, not cells on a face (Q172).
        if (traits.headCount > 1 && !traits.projector)
        {
            /* Which of the two long faces points AT us -- a question about the
               fixture's NORMAL and nothing else.
             *
               This used to compare the (+length,+normal) corner against the
               (-length,-normal) one, mixing the length axis into the answer, so
               the choice flipped with the SIGN of the azimuth: right from house
               right, wrong from house left. viewDepth() is a pure linear form,
               so applying it to the edge vector between the two faces asks
               exactly "does the +normal side face the eye" and nothing more. */
            const bool nearSide = viewDepth(corner[2] - corner[1]) > 0.0;
            const QVector3D &f0 = nearSide ? corner[7] : corner[4];
            const QVector3D &f1 = nearSide ? corner[6] : corner[5];
            const QVector3D &b0 = nearSide ? corner[3] : corner[0];
            const QVector3D &b1 = nearSide ? corner[2] : corner[1];

            /* The pixels are PAINTED ON that face, so they have to sort WITH
               it, not against it.
             *
             * drawSolidBox() gives a face one depth -- the average of its four
             * corners -- while each dot carried its own. Off a square-on view a
             * strip's face spans a real depth range, so every dot beyond the
             * face's midpoint sorted BEHIND the housing it sits on and was
             * painted over: half of every step went blank, and the halfway line
             * slid across as the camera came round. Sharing the face's depth
             * (plus a hair, to land just in front of it and to avoid ties in an
             * unstable sort) makes a pixel and the metal it is mounted in one
             * surface, which is what they are. */
            const double faceDepth =
                (viewDepth(f0) + viewDepth(f1) + viewDepth(b0) + viewDepth(b1)) / 4.0
                + 1e-4 + depthBias;
            if (pxPerPixel >= 2.5)
            {
                /* Batched by colour. Every pixel of a strip shares one depth
                   (they are one surface), so they never sort against each
                   other -- and this rig has ninety-six 64-pixel strips, which
                   as one op each was six thousand queue entries and six
                   thousand painter state changes per frame. A solid look
                   collapses to a single op; even a confetti pattern only has a
                   handful of distinct colours. */
                QHash<QRgb, QVector<QPointF> > byColour;
                QHash<QRgb, QVector<double> > byColourZ;
                /* A LIT pixel fills its cell on the face, in its colour, so
                   a lit bar reads as lit ("hard to see they're lit at all"):
                   a 1.2 px dot per LED on a dark housing was all a full-blue
                   step row showed. Neighbours of one colour merge into one
                   shape, so a solid look is a shape per row. Unlit pixels
                   stay dots. */
                auto facePoint = [&](double fc, double fr) {
                    const QVector3D lo = b0 + (b1 - b0) * float(fc);
                    const QVector3D hi = f0 + (f1 - f0) * float(fc);
                    return lo + (hi - lo) * float(fr);
                };
                auto edgeOf = [](int i, int n) {          // cell edge i-0.5, in 0..1
                    return n > 1 ? qBound(0.0, (i - 0.5) / (n - 1), 1.0) : (i <= 0 ? 0.0 : 1.0);
                };
                for (int r = 0; r < rows; ++r)
                {
                    const double fr0 = edgeOf(r, rows), fr1 = edgeOf(r + 1, rows);
                    const float fr = (rows > 1) ? float(r) / (rows - 1) : 0.5f;
                    int runStart = -1;
                    QRgb runColour = 0;
                    auto flushRun = [&](int endExclusive) {
                        if (runStart < 0)
                            return;
                        const double fc0 = edgeOf(runStart, cols), fc1 = edgeOf(endExclusive, cols);
                        QPolygonF cell;
                        QVector<double> cz;
                        for (const QPair<double, double> &c : { qMakePair(fc0, fr0), qMakePair(fc1, fr0),
                                                               qMakePair(fc1, fr1), qMakePair(fc0, fr1) })
                        {
                            const QVector3D w = facePoint(c.first, c.second);
                            cell << w2s(w);
                            cz << viewDepth(w) + 0.001 + depthBias;
                        }
                        emitPoly(cell, faceDepth + 0.001, QColor::fromRgba(runColour), QColor(), 0.0, p, cz);
                        runStart = -1;
                    };
                    for (int cx = 0; cx < cols; ++cx)
                    {
                        const int placed = cellHead.value(r * cols + cx, -1);
                        QColor hc;
                        uchar hd = 0;
                        /* Only where the pixels ARE the face: a bar, a panel.
                           A mover's heads are its arms, which turn; painting
                           them onto its housing would leave them behind. */
                        const bool lit = placed >= 0 && m_liveValues
                                         && traits.kind != FixtureSilhouette::Mover
                                         && fixtureHeadLiveState(fx, vals, placed, hc, hd, master) && hd > 2;
                        if (lit)
                        {
                            const QRgb rgb = pixelColor(fx, vals, placed, col, unlit, visibility, master)
                                                 .lighter(135).rgba();
                            if (runStart >= 0 && rgb != runColour)
                                flushRun(cx);
                            if (runStart < 0) { runStart = cx; runColour = rgb; }
                            continue;
                        }
                        flushRun(cx);
                        if (placed < 0)
                            continue;
                        const float fc = (cols > 1) ? float(cx) / (cols - 1) : 0.5f;
                        const QVector3D lo = b0 + (b1 - b0) * fc;
                        const QVector3D hi = f0 + (f1 - f0) * fc;
                        const QVector3D at = lo + (hi - lo) * fr;
                        const QColor pxc =
                            pixelColor(fx, vals, placed, col, unlit, visibility, master).lighter(135);
                        byColour[pxc.rgba()].append(w2s(at));
                        /* Each pixel's OWN depth, plus a millimetre.
                         *
                           The millimetre is a real offset, not an ordering
                           fudge: an LED does sit slightly proud of the housing
                           it is set into, and something exactly coplanar with a
                           surface has no defined winner. That is different in
                           kind from the layering epsilons this replaces, which
                           had to grow to half the width of a step because they
                           were compensating for a depth the renderer could not
                           represent. */
                        byColourZ[pxc.rgba()].append(viewDepth(at) + 0.001 + depthBias);
                    }
                    flushRun(cols);
                }
                for (QHash<QRgb, QVector<QPointF> >::const_iterator it = byColour.constBegin();
                     it != byColour.constEnd(); ++it)
                    emitDots(it.value(), faceDepth, 1.2, QColor::fromRgba(it.key()), p,
                             byColourZ.value(it.key()));
            }
            else
            {
                /* Too small to resolve one pixel from the next -- but DROPPING
                   them, which is what culling did, turns a lit strip into a
                   dead grey bar. At a whole-rig zoom a 64-pixel step row is
                   about two screen pixels per LED, so this is the normal case,
                   not an edge case: the step fronts simply went dark until you
                   zoomed in.
                 *
                   Paint the emitting face as one band in the MEAN of the head
                   colours instead. One primitive rather than sixty-four, so the
                   frame budget the cull was protecting is still protected, and
                   at this size the pixels merge into exactly this band anyway.
                   The mean, note -- not the fixture-wide per-primary maximum,
                   which washes any mixed pattern out to near-white. */
                double sr = 0.0, sg = 0.0, sb = 0.0;
                int n = 0;
                const int step = qMax(1, traits.headCount / 16);
                for (int h = 0; h < traits.headCount; h += step)
                {
                    const QColor pxc = pixelColor(fx, vals, h, col, unlit, visibility, master);
                    sr += pxc.red(); sg += pxc.green(); sb += pxc.blue();
                    ++n;
                }
                if (n > 0)
                {
                    /* The band lies on the face, so it carries the face's own
                       depth at each corner plus the same millimetre the
                       individual pixels get. A flat depth here put half of it
                       back inside the housing at wide angles -- the merged path
                       has to be as depth-correct as the resolved one. */
                    QPolygonF band;
                    band << w2s(b0) << w2s(b1) << w2s(f1) << w2s(f0);
                    QVector<double> bandZ;
                    bandZ << viewDepth(b0) + 0.001 + depthBias
                          << viewDepth(b1) + 0.001 + depthBias
                          << viewDepth(f1) + 0.001 + depthBias
                          << viewDepth(f0) + 0.001 + depthBias;
                    emitPoly(band, faceDepth,
                             QColor(qRound(sr / n), qRound(sg / n), qRound(sb / n)),
                             QColor(), 0.0, p, bandZ);
                }
            }
        }
        if (hi && fx != nullptr && !hazardNamed(fid))
        {
            QPolygonF box;
            for (const QVector3D &w : corner)
                box << w2s(w);
            if (m_collecting)
            {
                DrawOp o; o.kind = DrawOp::Label; o.depth = viewDepth(corner[6]);
                o.poly = box; o.text = fx->name(); o.name = true;
                opsOut() << std::move(o);
            }
            else
                m_pendingSelected << SelectedName{ box.boundingRect(), fx->name() };
        }
        return;
    }

    if (rp.towerId != Tower::invalidId() && (m_plane == Front || m_plane == Side))
    {
        const bool hung = (rp.mountingType == Truss::TopHung);
        const QRectF r = towerFixtureBodyRect(fid);   // shared with hitTestFixture()
        QPainterPath bodyPath;
        if (traits.kind == FixtureSilhouette::Mover)
        {
            // Same yoke silhouette as everywhere else a Mover is drawn,
            // instead of the generic sitting/hanging trapezoid below --
            // "I should see the same figure" in the tower/truss editor.
            bodyPath = moverElevationPath(r, hung, traits.headCount);
        }
        else
        {
            const double inset = r.width() * 0.175;       // tapers toward the free end
            QPolygonF bodyPoly;
            if (!hung)   // base (full width) at the shelf line = rect bottom
                bodyPoly << r.bottomLeft() << r.bottomRight()
                         << QPointF(r.right() - inset, r.top()) << QPointF(r.left() + inset, r.top());
            else         // base (full width) at the shelf line = rect top
                bodyPoly << r.topLeft() << r.topRight()
                         << QPointF(r.right() - inset, r.bottom()) << QPointF(r.left() + inset, r.bottom());
            bodyPath.addPolygon(bodyPoly);
            bodyPath.closeSubpath();
        }
        if (hiEdge || dragBelowDim)
        {
            QPen halo(selectionInk(160)); halo.setWidth(3);
            p.setPen(halo); p.setBrush(Qt::NoBrush);
            p.drawPath(bodyPath);
        }
        p.setPen(QPen(col.darker(150), 1.4));
        p.setBrush(col);
        p.drawPath(bodyPath);
        if (fx != nullptr)
        {
            p.setPen(QColor(210, 214, 220));
            if ((nameEveryone || hi) && !named)
                drawFixtureName(p, QPointF(r.right() + 4, c.y() - 6), fx->name(), hi ? r : QRectF());
        }
        return;
    }

    const QPointF a = w2s(fixtureEndA(fid));
    const QPointF b = w2s(fixtureEndB(fid));

    if (traits.kind == FixtureSilhouette::Mover)
    {
        // A compact head unit, not a bar -- a mover isn't "a bar running
        // along something." Sized from its declared Physical width when
        // there is one, else the hasFocus heuristic (see
        // moverBaseRadius()). Top plane: a round head in a square base
        // footprint ("circles in a square"), one unit per physical head,
        // side by side (e.g. a twin-head wash bar draws as two). Front/
        // Side: the same base+yoke-arms+head silhouette as the
        // tower-shelf case above, one full unit per head, each in its
        // own equal slice of the fixture's width.
        const double baseR = moverBaseRadius(traits);
        const int units = qMax(1, traits.headCount);
        if (m_plane == Top)
        {
            const QPointF dir = b - a;
            const double dlen = qSqrt(dir.x() * dir.x() + dir.y() * dir.y());
            const QPointF unit = (dlen > 1e-6) ? dir / dlen : QPointF(1, 0);
            const double spacing = baseR * 2.0;   // == one slice
            for (int u = 0; u < units; ++u)
            {
                const double off = (u - (units - 1) * 0.5) * spacing;
                const QPointF hc = c + unit * off;
                const double half = baseR;
                const QRectF unitRect(hc.x() - half, hc.y() - half, half * 2, half * 2);
                // A moving-head stage look: its own base seen from above.
                const QPainterPath body = traits.look != Fixture::AutoLook
                                          ? stageLookBodyPath(traits.look, unitRect)
                                          : moverPlanPath(unitRect);
                if (hiEdge || dragBelowDim)
                {
                    QPen halo(selectionInk(160)); halo.setWidth(3);
                    p.setPen(halo); p.setBrush(Qt::NoBrush);
                    p.drawPath(body);
                }
                p.setPen(QPen(col.darker(150), 1.4));
                p.setBrush(col);
                p.drawPath(body);
            }
        }
        else
        {
            const double halfW = moverWidthPx(traits) * 0.5;
            const double totalH = baseR * 3.2;
            // "fixture set as underhung .. visually upright": this is the
            // generic (non-tower) Mover elevation, drawn for anything mounted
            // on a truss/pipe or free-placed. The tower-shelf branch above
            // already reads mountingType to flip the silhouette (base at the
            // top of the rect vs the bottom -- see addMoverUnit()); this one
            // hardcoded `false`, so a fixture set to Underhung on a bar
            // rendered identically to one set to On-top in every flat
            // (Front/Side) view.
            const bool hung = (rp.mountingType == Truss::TopHung);
            const QPainterPath body = moverElevationPath(
                QRectF(c.x() - halfW, c.y() - totalH * 0.5, halfW * 2, totalH), hung, units);
            if (hiEdge || dragBelowDim)
            {
                QPen halo(selectionInk(160)); halo.setWidth(3);
                p.setPen(halo); p.setBrush(Qt::NoBrush);
                p.drawPath(body);
            }
            p.setPen(QPen(col.darker(150), 1.4));
            p.setBrush(col);
            p.drawPath(body);
        }
    }
    else if (traits.kind == FixtureSilhouette::Lantern)
    {
        // A lantern: its cage as a rounded outline, the lit core inside.
        const bool practical = traits.look == Fixture::LanternLook;
        const double wPx = (traits.physW > 0.0f) ? qMax(8.0, double(traits.physW) * m_scale) : 10.0;
        const double hPx = (traits.physH > 0.0f) ? qMax(10.0, double(traits.physH) * m_scale)
                         : (practical && m_plane == Top) ? wPx : wPx * 1.5;
        const QRectF r(c.x() - wPx * 0.5, c.y() - hPx * 0.5, wPx, hPx);
        /* The Lantern stage look, a hurricane or porch lantern: r is its
           glass; its hook, cap and base (from above, its base) go round it,
           and the glass glows in it as any lantern's does. */
        if (practical)
        {
            const bool side = m_plane != Top;
            const QRectF lensIn = stageLookLensRect(Fixture::LanternLook, QRectF(0, 0, 1, 1), side);
            const double ow = wPx / lensIn.width(), oh = hPx / lensIn.height();
            const QRectF outer(r.left() - lensIn.left() * ow, r.top() - lensIn.top() * oh, ow, oh);
            p.setPen(QPen(QColor(40, 40, 44), 1.0));
            p.setBrush(QColor(72, 72, 78));
            p.drawPath(stageLookBodyPath(Fixture::LanternLook, outer, side));
        }
        if (hiEdge || dragBelowDim)
        {
            QPen halo(selectionInk(160)); halo.setWidth(3);
            p.setPen(halo); p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(-3, -3, 3, 3), wPx * 0.4, wPx * 0.4);
        }
        const QVector<QVector3D> ledPts =
            RigHeads::lightPoints(m_doc, fid, m_lanternPixels->deviceLeds(fx));
        const bool clear = RigHeads::clearGlass(m_doc, fid);
        QColor glass(40, 40, 44, 90);
        if (!clear)
        {
            /* Diffusing glass: the body glows in what is lit behind it. */
            QColor live = col;
            uchar dim = 0;
            if (showingOutput && fixtureLiveState(fx, vals, live, dim, valsComplete) && dim > 2)
            {
                const LanternPixels::Frame leds = m_lanternPixels->frame(
                    fx, vals, qMax(1, ledPts.size()), live, dim / 255.0, valsComplete);
                double sr = 0.0, sg = 0.0, sb = 0.0;
                foreach (const QColor &lc, leds.leds)
                {
                    sr += lc.redF(); sg += lc.greenF(); sb += lc.blueF();
                }
                const double n = qMax(1, leds.leds.size());
                const double peak = qMax(sr, qMax(sg, sb)) / n;
                if (peak > 0.004)
                {
                    glass = QColor::fromRgbF(float(sr / n / peak), float(sg / n / peak),
                                             float(sb / n / peak));
                    glass.setAlpha(qBound(60, int(60 + 150 * peak), 210));
                }
            }
            else
                glass = QColor(200, 196, 188, 50);           // frosted
        }
        p.setPen(QPen(QColor(90, 90, 96), 1.4));
        p.setBrush(glass);
        p.drawRoundedRect(r, wPx * 0.4, wPx * 0.4);
        p.setPen(Qt::NoPen);
        if (ledPts.isEmpty())
        {
            p.setBrush(col);
            p.drawEllipse(c, wPx * 0.28, wPx * 0.28);
        }
        else
        {
            // Built of LEDs: each in what it is showing, beads when dark.
            QColor live = col;
            uchar dim = 0;
            LanternPixels::Frame leds;
            if (showingOutput && fixtureLiveState(fx, vals, live, dim, valsComplete))
                leds = m_lanternPixels->frame(fx, vals, ledPts.size(), live, dim / 255.0,
                                              valsComplete);
            const double ledR = qMax(1.0, wPx * 0.05);
            for (int i = 0; i < ledPts.size(); ++i)
            {
                const QColor lc = leds.leds.value(i, QColor(Qt::black));
                const double peak = qMax(lc.redF(), qMax(lc.greenF(), lc.blueF()));
                QColor bead = peak > 0.004
                              ? QColor::fromRgbF(float(lc.redF() / peak), float(lc.greenF() / peak),
                                                 float(lc.blueF() / peak))
                              : QColor(96, 90, 80);
                if (!clear)
                    bead.setAlpha(peak > 0.004 ? 150 : 70);
                p.setBrush(bead);
                p.drawEllipse(w2s(ledPts.at(i)), clear ? ledR : ledR * 1.5, clear ? ledR : ledR * 1.5);
            }
            if (!leds.tag.isEmpty())
            {
                p.setPen(roomInk(QColor(230, 200, 120)));
                drawFixtureName(p, QPointF(r.right() + 4, r.bottom()), leds.tag);
                p.setPen(Qt::NoPen);
            }
        }
    }
    else if (traits.kind == FixtureSilhouette::Par)
    {
        // A can/wash unit: filled rounded rect sized from its real
        // declared physical footprint when there is one, a sane default
        // otherwise (most bundled defs still leave Width/Height at 0).
        const QRectF r = parBodyRect(traits, c);
        if (traits.look != Fixture::AutoLook)
        {
            /* The LD's stage look: a followspot's barrel, a staff's rod...
               the same shape as on the plot, in its colour. */
            const QPainterPath body = stageLookBodyPath(traits.look, r, m_plane != Top);
            if (hiEdge || dragBelowDim)
            {
                QPen halo(selectionInk(160)); halo.setWidth(3);
                p.setPen(halo); p.setBrush(Qt::NoBrush);
                p.drawRect(r.adjusted(-3, -3, 3, 3));
            }
            p.setPen(QPen(col.darker(150), 1.4));
            /* The staff shows the slots it is sent, in bands along it: Color 1,
               then 2, then 3 where it has light (the body, and its lens). */
            auto slotBrush = [&](const QRectF &area, int lighter) {
                if (slotCount < 2)
                    return QBrush(col.lighter(lighter));
                QList<QColor> bands;
                bands << (slotCol[0].isValid() ? slotCol[0] : col);   // `col` counts every channel
                for (int s = 1; s < 3; ++s)
                    if (slotCol[s].isValid())
                        bands << slotCol[s];
                const bool tall = area.height() >= area.width();
                QLinearGradient g(tall ? area.center().x() : area.left(), tall ? area.top() : area.center().y(),
                                  tall ? area.center().x() : area.right(), tall ? area.bottom() : area.center().y());
                const double n = bands.size();
                for (int i = 0; i < bands.size(); ++i)
                {
                    g.setColorAt(qMax(0.0, i / n + 0.02), bands.at(i).lighter(lighter));
                    g.setColorAt(qMin(1.0, (i + 1) / n - 0.02), bands.at(i).lighter(lighter));
                }
                return QBrush(g);
            };
            p.setBrush(slotBrush(r, 100));
            p.drawPath(body);
            const QRectF lens = stageLookLensRect(traits.look, r, m_plane != Top);
            if (lens.isValid())
            {
                p.setPen(QPen(col.darker(200), 1.0));
                p.setBrush(slotBrush(lens, 130));
                if (stageLookSquareLens(traits.look))
                    p.drawRect(lens);
                else
                    p.drawEllipse(lens);
                const QPainterPath hint = stageLookLensHint(traits.look, lens);
                if (!hint.isEmpty())
                {
                    p.setPen(QPen(QColor(0, 0, 0, 150), 0));
                    p.setBrush(QColor(0, 0, 0, stageLookLensHintAlpha(traits.look)));
                    p.drawPath(hint);
                }
            }
        }
        else
        {
            if (hiEdge || dragBelowDim)
            {
                QPen halo(selectionInk(160)); halo.setWidth(3);
                p.setPen(halo); p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-3, -3, 3, 3), 3, 3);
            }
            p.setPen(QPen(col.darker(150), 1.4));
            p.setBrush(col);
            p.drawRoundedRect(r, 2, 2);
        }
    }
    else if (traits.kind == FixtureSilhouette::Bar)
    {
        /* Draw the DEVICE, not a line.
         *
         * This used to decide between "a matrix" and "a bar" and draw the bar
         * as a bare line with dots along it, which told you where a fixture was
         * but nothing about what it is: a 1005 x 65 mm LED bar and a length of
         * rope looked identical. It also meant the flat views and the angled
         * view disagreed about the same fixture. Now every bar gets its real
         * body -- its declared footprint, projected -- with its heads laid out
         * inside, matching what the angled view draws. */
        QPointF wPx, hPx; QRectF boxPx;
        fixtureBoxPx(fid, traits, wPx, hPx, boxPx);

        /* The body's true SILHOUETTE: the convex hull of its eight corners as
           projected into this view. boxPx is the axis-aligned box that CONTAINS
           that silhouette -- right for hit-testing, wrong for drawing, because a
           fixture rolled about its length (studioTilt) then drew as a slightly
           larger upright rectangle and the roll was invisible in every flat
           view ("I don't see the tilt here .. how would I know?"). An unrolled
           fixture's hull IS its box, so nothing that was already right moves. */
        QPolygonF silhouette;
        {
            QVector3D corner[8];
            fixtureBoxCorners(fid, traits, corner);
            QVector<HullPt> pts;
            for (int k = 0; k < 8; ++k)
                pts << HullPt{ w2s(corner[k]), 0.0 };
            foreach (const HullPt &hp, convexHullWith(pts))
                silhouette << hp.p;
        }
        if (silhouette.size() < 3)
            silhouette = QPolygonF(boxPx);

        if (hiEdge || dragBelowDim)
        {
            // Outline the silhouette itself, offset outward from its centre.
            const QPointF mid = silhouette.boundingRect().center();
            QPolygonF halo;
            foreach (const QPointF &q, silhouette)
            {
                QPointF d = q - mid;
                const double len = qSqrt(d.x() * d.x() + d.y() * d.y());
                halo << (len > 1e-6 ? q + d * (3.0 / len) : q);
            }
            p.setPen(QPen(selectionInk(160), 3));
            p.setBrush(Qt::NoBrush);
            p.drawPolygon(halo);
        }

        /* The body. A pixel bar's HEADS are the light; the box around them is
           housing, so it stays neutral and lets the pixels say everything --
           the same division the studio makes. A single-head fixture is
           different: there the box IS the lamp, so it keeps its colour. */
        const bool pixelBar = (traits.headCount > 1);
        const QColor body = pixelBar ? bodyShade() : col.darker(230);
        p.setPen(Qt::NoPen);
        p.setBrush(body);
        p.drawPolygon(silhouette);

        /* An outline you can find. The rim used to be the housing grey a shade
           lighter -- grey on grey, inside a truss drawn in grey -- so a bar in
           a tower was a column of dots with no edges ("really hard to discern
           where the bars actually are"). A dark halo then a rim in the
           fixture's GEL colour -- its static colour, never the live one: the
           housing is not the lamp, and a few lit pixels in mixed colours wash
           the fixture-wide live colour out to near-white, which drew the whole
           bar as though it were lit (aMostlyDarkPixelBarDrawsNoBrightOutline).
           Held to a mid luminance: clearly above the dark canvas and the
           housing, clearly below anything that reads as light, and tinted so
           it stays apart from the structure's neutral lines. */
        QColor rim = m_doc->monitorProperties()->fixtureGelColor(fid, 0, 0);
        if (!rim.isValid() || rim.hslSaturation() < 30)
            rim = QColor(70, 110, 160);
        else
            rim = QColor::fromHsl(rim.hslHue(), qMin(200, rim.hslSaturation()), 110);
        auto luma = [](const QColor &c) { return c.red() * 0.30 + c.green() * 0.59 + c.blue() * 0.11; };
        for (int i = 0; i < 8 && luma(rim) > 80.0; ++i)
            rim = rim.darker(110);
        if (drag || hi)
            rim = rim.lighter(140);
        rim = roomInk(rim);         // a plot colour, not light: grey in a Blackout
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 150), (drag || hi) ? 3.6 : 3.0, Qt::SolidLine,
                      Qt::SquareCap, Qt::MiterJoin));
        p.drawPolygon(silhouette);
        p.setPen(QPen(rim, (drag || hi) ? 1.8 : 1.4, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        p.drawPolygon(silhouette);

        /* The heads. A declared grid wins; otherwise a single row of however
           many heads there are, which is what a strip actually is. */
        const QSize grid = headGrid(fx, traits);
        const int cols = grid.width();
        const int rows = grid.height();
        const double cellW = boxPx.width() / qMax(1, cols);
        const double cellH = boxPx.height() / qMax(1, rows);
        const double rad = qBound(0.7, qMin(cellW, cellH) * 0.40, 3.0);
        p.setPen(Qt::NoPen);
        const QVector<int> cellHead = headsByCell(fx, cols, rows, traits.headCount);
        for (int r = 0; r < rows; ++r)
        {
            const double fy = (rows > 1) ? (double(r) / (rows - 1) - 0.5) : 0.0;
            for (int cx = 0; cx < cols; ++cx)
            {
                const int placed = cellHead.value(r * cols + cx, -1);
                if (placed < 0)
                    continue;
                const double fx2 = (cols > 1) ? (double(cx) / (cols - 1) - 0.5) : 0.0;
                p.setBrush(pixelColor(fx, vals, placed, col, unlit, visibility, master));
                p.drawEllipse(c + wPx * fx2 + hPx * fy, rad, rad);
            }
        }
    }
    else
    {
        // Generic fallback -- unchanged original bar+dots rendering, for
        // any fixture Type this session didn't give a dedicated shape
        // (Laser/Hazer/Smoke/Fan/Flower/Effect/Other).
        if (hiEdge || dragBelowDim)
        {
            QPen halo(selectionInk(160)); halo.setWidth(9); halo.setCapStyle(Qt::RoundCap);
            p.setPen(halo);
            p.drawLine(a, b);
        }
        QPen body(col.darker(140)); body.setWidth((drag || hi) ? 4 : 3); body.setCapStyle(Qt::RoundCap);
        p.setPen(body);
        p.drawLine(a, b);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        for (int i = 0; i < traits.headCount; ++i)
        {
            const double t = (traits.headCount > 1) ? double(i) / (traits.headCount - 1) : 0.5;
            p.drawEllipse(a + (b - a) * t, 2.6, 2.6);
        }
    }

    if (fx != nullptr)
    {
        p.setPen(QColor(210, 214, 220));
        if ((nameEveryone || hi) && !named)
        {
            // The box it is drawn in, end to end.
            const double half = traits.kind == FixtureSilhouette::Mover
                                ? qMax(8.0, moverBaseRadius(traits) * (m_plane == Top ? 1.0 : 1.6)) : 8.0;
            const QRectF body = QRectF(a, b).normalized() | QRectF(c.x() - half, c.y() - half, half * 2, half * 2);
            drawFixtureName(p, QPointF(c.x() + 8, c.y() - 6), fx->name(), hi ? body : QRectF());
        }
    }
}

/* A fixture's name in a flat view, at @p at (its baseline), unless another
 * is already written there. */
void StructureStudioView::drawFixtureName(QPainter &p, const QPointF &at, const QString &name,
                                          const QRectF &selectedBody) const
{
    /* Written after every body (drawFixtures()): drawn as each fixture was,
       the next one's body painted over the last one's name. */
    if (!m_decorations)
        return;             // a small look-only picture carries no name labels
    if (selectedBody.isValid())
        m_pendingSelected << SelectedName{ selectedBody, name };
    else
        m_pendingNames << PendingName{ at, name, p.pen().color() };
}

void StructureStudioView::flushFixtureNames(QPainter &p) const
{
    drawPickMarks(p);
    // What is selected chooses first, and is over the rest.
    const QVector<SelectedName> selected = placeSelectedNames(m_pendingSelected);
    m_pendingSelected.clear();
    const QFontMetricsF fm(p.font());
    for (const PendingName &n : std::as_const(m_pendingNames))
    {
        const QRectF r(n.at.x(), n.at.y() - fm.ascent(), fm.horizontalAdvance(n.text), fm.height());
        // One over another can't be read: the later one is left out.
        if (!claimNameSpace(r))
            continue;
        m_nameLabels << r;                         // what is written, where
        p.setPen(n.pen);
        p.drawText(n.at, n.text);
    }
    m_pendingNames.clear();
    paintSelectedNames(p, selected);
}

/* Up to this many selected, their names are over the app's text size; past the
   second number they are under it, with less behind them: a wall of names
   hides the rig they are the names of. */
static const int kFewNames = 8;
static const int kManyNames = 24;

/* The name of a selected light is there to be read ("a small font name
   somewhat adjacent but not very readable even when zoomed"): the app's own
   text size and up, where it was 8 points whatever the screen, and larger as
   the view zooms in, by less than the rig grows so more of them find room. */
QFont StructureStudioView::selectedNameFont() const
{
    static const double kMost = 1.6;    // zoomed all the way in
    QFont f = QApplication::font();
    f.setBold(true);
    const double size = picksMarked() || m_highlight.size() <= kFewNames ? 1.25
                        : m_highlight.size() <= kManyNames ? 1.0 : 0.85;
    const double zoom = qBound(1.0, std::sqrt(m_scale / qMax(1.0, m_fitScale)), kMost);
    f.setPixelSize(qMax(9, qRound(QFontInfo(f).pixelSize() * size * zoom)));
    return f;
}

QVector<StructureStudioView::SelectedName>
StructureStudioView::placeSelectedNames(const QVector<SelectedName> &names) const
{
    QVector<SelectedName> placed;
    if (names.isEmpty())
        return placed;
    const QFontMetricsF fm(selectedNameFont());
    const QRectF view(rect());
    const double gap = 4.0;
    for (int i = 0; i < names.size(); ++i)
    {
        const QRectF &b = names.at(i).body;
        // Both ends of a long name are kept: the number is at the end.
        const QString text = fm.elidedText(names.at(i).text, Qt::ElideMiddle, fm.height() * 16.0);
        const double w = fm.horizontalAdvance(text) + 10.0, h = fm.height() + 2.0;
        const double x = b.center().x() - w / 2.0, y = b.center().y() - h / 2.0;
        const double right = b.right() + gap, left = b.left() - gap - w;
        const double above = b.top() - gap - h, below = b.bottom() + gap;
        const QPointF spots[] = { { right, y }, { x, above }, { x, below }, { left, y },
                                  { right, above }, { right, below }, { left, above }, { left, below } };
        QRectF best;
        for (const QPointF &at : spots)
        {
            const QRectF r(at, QSizeF(w, h));
            auto hits = [&r](const QRectF &o) { return o.intersects(r); };
            if (std::any_of(m_nameTaken.cbegin(), m_nameTaken.cend(), hits))
                continue;
            if (best.isNull())
                best = r;               // free, if nothing better turns up
            bool clear = view.contains(r);
            for (int k = 0; clear && k < names.size(); ++k)
                clear = k == i || !hits(names.at(k).body);
            if (clear)
            {
                best = r;
                break;
            }
        }
        const bool room = !best.isNull();
        if (!room)
            best = QRectF(spots[0], QSizeF(w, h));
        m_nameCandidates << best;
        if (!room && !names.at(i).must)
            continue;
        m_nameTaken << best;
        placed << SelectedName{ best, text };
    }
    return placed;
}

QPolygonF StructureStudioView::pickedBody(quint32 fid) const
{
    QPolygonF body;
    if (m_plane != Angled)
    {
        for (const QPolygonF &part : fixtureDrawnShape(fid).toSubpathPolygons())
            body << part;
        return body;
    }
    /* Its own box, not the head as it is aimed: the outline stays still while
       an effect moves the head. */
    QVector3D corner[8];
    fixtureBoxCorners(fid, classifyFixture(m_doc->fixture(fid)), corner);
    for (const QVector3D &w : corner)
        body << w2s(w);
    return body;
}

void StructureStudioView::drawPickMarks(QPainter &p) const
{
    if (m_highlight.isEmpty() || !picksMarked())
        return;
    const QRectF view(rect());
    QHash<quint32, QRectF> at;
    for (quint32 fid : mountedFixtures())
    {
        if (!m_highlight.contains(fid))
            continue;
        const QPolygonF body = pickedBody(fid);
        if (!body.boundingRect().intersects(view))
            continue;
        PickMark::drawOutline(p, body);
        at.insert(fid, body.boundingRect());
    }
    QVector<SelectedName> names;
    for (const PickNames::Plate &plate : m_pickNames.plates(at))
        names << SelectedName{ plate.around, plate.text, true };
    paintSelectedNames(p, placeSelectedNames(names));
}

void StructureStudioView::paintSelectedNames(QPainter &p, const QVector<SelectedName> &placed) const
{
    if (placed.isEmpty())
        return;
    p.save();
    p.setFont(selectedNameFont());
    p.setRenderHint(QPainter::Antialiasing);
    // One name for the lot isn't a wall of them, however many there are.
    const bool marked = picksMarked();
    const bool many = !marked && m_highlight.size() > kManyNames;
    QColor edge = marked ? PickMark::line() : selectionInk(150);
    if (marked)
        edge.setAlpha(170);
    for (const SelectedName &n : placed)
    {
        m_nameLabels << n.body;                    // what is written, where
        p.setPen(many ? QPen(Qt::NoPen) : QPen(edge, 1.0));
        p.setBrush(QColor(18, 20, 26, many ? 170 : 225));
        p.drawRoundedRect(n.body, 3, 3);
        p.setPen(QColor(238, 240, 244));
        p.drawText(n.body, Qt::AlignCenter, n.text);
    }
    p.restore();
}

bool StructureStudioView::claimNameSpace(const QRectF &r) const
{
    m_nameCandidates << r;
    for (const QRectF &o : std::as_const(m_nameTaken))
        if (o.intersects(r))
            return false;
    m_nameTaken << r;
    return true;
}

QSize StructureStudioView::headGrid(Fixture *fx, const FixtureVisualTraits &traits) const
{
    const int heads = qMax(1, traits.headCount);
    MonitorProperties *props = m_doc->monitorProperties();
    if (fx != nullptr && heads > 1 && props->hasHeadLayout(fx))
    {
        const HeadLayout map = props->headLayoutFor(fx);
        if (map.isValid() && map.cells.size() >= fx->heads())
            return map.size;
    }
    if (traits.layout.isValid())
        return traits.layout;
    return QSize(heads, 1);
}

QVector<int> StructureStudioView::headsByCell(Fixture *fx, int cols, int rows, int headCount) const
{
    QVector<int> out(qMax(0, cols * rows), -1);
    MonitorProperties *props = m_doc->monitorProperties();
    if (fx != nullptr && props->hasHeadLayout(fx))
    {
        const HeadLayout map = props->headLayoutFor(fx);
        if (map.size == QSize(cols, rows))
        {
            for (int h = 0; h < map.cells.size() && h < headCount; ++h)
            {
                const QPoint c = map.cellOf(h);
                if (c.x() >= 0 && c.x() < cols && c.y() >= 0 && c.y() < rows)
                    out[c.y() * cols + c.x()] = h;
            }
            return out;
        }
    }
    for (int i = 0; i < out.size() && i < headCount; ++i)
        out[i] = i;
    return out;
}

QList<quint32> StructureStudioView::fixturesInDrawOrder() const
{
    MonitorProperties *props = m_doc->monitorProperties();

    /* Depth toward the eye of a flat view, larger = nearer: Front looks
       upstage from downstage (+Y), Back downstage from upstage (-Y), Side
       looks from stage right (-X), Top looks down (+Z). The same conventions
       the angled projection degenerates to. So in Back the fixtures on a
       truss's upstage face draw last -- on top -- and win a tied pick
       (hitTestFixture() walks this same order). */
    auto depthOf = [this](const QVector3D &w) -> double {
        switch (m_plane)
        {
        case Front: return m_fromBehind ? -double(w.y()) : double(w.y());
        case Side:  return -double(w.x());
        case Top:   return double(w.z());
        default:    return viewDepth(w);
        }
    };
    auto hostOf = [](const FixtureRigProps &rp, quint32 fid) -> QString {
        if (rp.trussId != Truss::invalidId())  return QStringLiteral("truss:%1").arg(rp.trussId);
        if (rp.towerId != Tower::invalidId())  return QStringLiteral("tower:%1").arg(rp.towerId);
        if (rp.pipeId != Pipe::invalidId())    return QStringLiteral("pipe:%1").arg(rp.pipeId);
        if (rp.onRiser()) return QStringLiteral("platform:%1").arg(rp.riserPlatformId);
        if (rp.onDeck())  return QStringLiteral("platform:%1").arg(rp.deckPlatformId);
        return QStringLiteral("fixture:%1").arg(fid);
    };

    struct Entry { quint32 fid; QString host; int layer; double depth; };
    QVector<Entry> entries;
    QHash<QString, QPair<double, int> > hostDepth;   // summed depth, count
    foreach (quint32 fid, mountedFixtures())
    {
        const FixtureRigProps rp = props->fixtureRigProps(fid);
        const Entry e{ fid, hostOf(rp, fid),
                       (rp.placement == FixtureRigProps::Inside) ? 0 : 1,
                       depthOf(fixtureCentre(fid)) };
        entries << e;
        QPair<double, int> &hd = hostDepth[e.host];
        hd.first += e.depth;
        hd.second += 1;
    }

    std::stable_sort(entries.begin(), entries.end(), [&](const Entry &a, const Entry &b) {
        if (a.host != b.host)
        {
            const QPair<double, int> ha = hostDepth.value(a.host);
            const QPair<double, int> hb = hostDepth.value(b.host);
            const double da = ha.first / qMax(1, ha.second);
            const double db = hb.first / qMax(1, hb.second);
            if (da != db)
                return da < db;
            return a.host < b.host;
        }
        if (a.layer != b.layer)
            return a.layer < b.layer;
        return a.depth < b.depth;
    });

    QList<quint32> out;
    out.reserve(entries.size());
    foreach (const Entry &e, entries)
        out << e.fid;
    return out;
}

void StructureStudioView::drawFixtures(QPainter &p) const
{
    p.setFont(QFont("Arial", 8));
    /* Names are useful when a handful of fixtures are on one structure; across
       the WHOLE rig they are a wall of overlapping text that hides the thing
       you opened the overview to look at. Show them only for what is selected
       there. */
    const bool nameEveryone = namesEveryone();
    m_pendingNames.clear();
    foreach (quint32 fid, fixturesInDrawOrder())
        drawOneFixture(p, fid, nameEveryone);
    flushFixtureNames(p);
}

static qlonglong ssvTrailingNum(const QString &s)
{
    int i = s.size();
    while (i > 0 && s[i - 1].isDigit()) --i;
    if (i == s.size()) return -1;
    return s.mid(i).toLongLong();
}

void StructureStudioView::distributeOnFace(const QList<quint32> &sel)
{
    MonitorProperties *props = m_doc->monitorProperties();
    // Frame-group fixtures lay out on a face; others fall back to a param spread.
    QList<quint32> ids, other;
    foreach (quint32 fid, sel.isEmpty() ? mountedFixtures() : sel)
        (props->fixtureFrameGroup(fid) != 0 ? ids : other) << fid;

    // Name order (trailing #N, else natural).
    auto byName = [this](quint32 a, quint32 b) {
        Fixture *fa = m_doc->fixture(a), *fb = m_doc->fixture(b);
        const QString na = fa ? fa->name() : QString::number(a);
        const QString nb = fb ? fb->name() : QString::number(b);
        const qlonglong ta = ssvTrailingNum(na), tb = ssvTrailingNum(nb);
        if (ta >= 0 && tb >= 0 && ta != tb) return ta < tb;
        return na < nb;
    };
    std::sort(ids.begin(), ids.end(), byName);

    const int n = ids.size();
    if (n > 0)
    {
        StagePlatform *pl = (m_kind == PlatformKind) ? props->platform(m_id) : nullptr;
        double W = 1.0, H = 1.0;
        if (pl != nullptr)
        {
            if (m_plane == Front)     { W = pl->width(); H = pl->height(); }
            else if (m_plane == Side) { W = pl->depth(); H = pl->height(); }
            else                      { W = pl->width(); H = pl->depth();  }
        }
        const int mount = int(m_plane);
        int pinComp; double pinVal; facePin(mount, pinComp, pinVal, m_fromBehind);
        double L = 0.0;
        foreach (quint32 fid, ids) L = qMax(L, fixtureLenM(fid));
        const bool stackVertical = (double(n) * L > W + 1e-6);
        const bool topIsMaxB = (m_plane != Top);   // Z↑ in elevations; Y↓ in Top

        for (int i = 0; i < n; ++i)
        {
            double a, b;
            if (stackVertical)
            {
                a = W * 0.5;                                        // centred across width
                const double frac = topIsMaxB ? (n - i - 0.5) / n : (i + 0.5) / n;
                b = H * frac;                                       // item 0 at the top
            }
            else
            {
                // Left to right as SEEN: in Back that runs from +X to -X.
                a = m_fromBehind ? W * (n - i - 0.5) / n : W * (i + 0.5) / n;
                b = H * 0.5;                                        // centred vertically
            }
            FixtureRigProps rp = props->fixtureRigProps(ids[i]);
            rp.setStudioMount(mount);
            if (m_plane == Front)
                rp.studioFlip = m_fromBehind;   // the face being looked at
            QVector3D lp;
            if (m_plane == Front)     lp = QVector3D(float(a), 0.0f, float(b));
            else if (m_plane == Side) lp = QVector3D(0.0f, float(a), float(b));
            else                      lp = QVector3D(float(a), float(b), 0.0f);
            if (pinComp == 0)      lp.setX(float(pinVal));
            else if (pinComp == 1) lp.setY(float(pinVal));
            else                   lp.setZ(float(pinVal));
            rp.groupLocal = lp;
            props->setFixtureRigProps(ids[i], rp);
        }
    }

    /* Non-frame fixtures (riser/pipe/truss): even spread along their own
       param, one structure at a time.
     *
     * Everything on it (or nothing picked): across its whole length, as
     * before. A FEW of them ("if I select .. auto distribute"): evenly between
     * the outermost two, which stay put -- spreading three fixtures over the
     * whole truss would land them on top of the ones that were not selected. */
    std::sort(other.begin(), other.end(), byName);
    // How long the structure it rides is; -1 when it rides none of these.
    auto lengthOf = [props](const FixtureRigProps &rp) -> float {
        if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId())
        { StagePlatform *pl = props->platform(rp.riserPlatformId); return pl ? pl->width() : -1.0f; }
        if (rp.pipeId != Pipe::invalidId())
        { Pipe *p = props->pipe(rp.pipeId); return p ? p->length() : -1.0f; }
        if (rp.trussId != Truss::invalidId())
        { Truss *tt = props->truss(rp.trussId); return tt ? tt->length() : -1.0f; }
        return -1.0f;
    };
    auto value = [](const FixtureRigProps &rp) -> float {
        if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId()) return rp.riserU;
        if (rp.pipeId != Pipe::invalidId()) return rp.pipeOffset;
        return rp.trussOffset;
    };
    auto setValue = [](FixtureRigProps &rp, float v) {
        if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId()) rp.riserU = v;
        else if (rp.pipeId != Pipe::invalidId()) rp.pipeOffset = v;
        else if (rp.trussId != Truss::invalidId()) rp.trussOffset = v;
    };
    auto structureOf = [](const FixtureRigProps &rp) -> QPair<int, quint32> {
        if (rp.riserPlatformId != FixtureRigProps::invalidPlatformId()) return qMakePair(0, rp.riserPlatformId);
        if (rp.pipeId != Pipe::invalidId()) return qMakePair(1, rp.pipeId);
        return qMakePair(2, rp.trussId);
    };
    QMap<QPair<int, quint32>, QList<quint32> > byStructure;
    foreach (quint32 fid, other)
    {
        const FixtureRigProps rp = props->fixtureRigProps(fid);
        if (lengthOf(rp) >= 0.0f)
            byStructure[structureOf(rp)] << fid;
    }
    QSet<quint32> everyMounted;
    foreach (quint32 fid, mountedFixtures())
        everyMounted.insert(fid);
    for (auto it = byStructure.constBegin(); it != byStructure.constEnd(); ++it)
    {
        const QList<quint32> &on = it.value();
        const float len = lengthOf(props->fixtureRigProps(on.first()));
        int othersThere = 0;
        foreach (quint32 fid, everyMounted)
            if (!on.contains(fid) && structureOf(props->fixtureRigProps(fid)) == it.key())
                othersThere++;
        float lo = 0.0f, hi = 0.0f;
        bool between = false;
        if (!sel.isEmpty() && othersThere > 0 && on.size() >= 3)
        {
            lo = hi = value(props->fixtureRigProps(on.first()));
            foreach (quint32 fid, on)
            {
                lo = qMin(lo, value(props->fixtureRigProps(fid)));
                hi = qMax(hi, value(props->fixtureRigProps(fid)));
            }
            between = (hi - lo) > 0.01f;
        }
        /* In a LINE, too: everything but the spacing comes from the middle
           one of them. Each fixture's height and its offset across the truss
           are whatever its last drag left, a few millimetres apart, so evenly
           spaced fixtures still read as ragged ("the vertical height isn't
           quite right consistently"). The median, not the mean: an actual
           position one of them already has, and one stray does not drag the
           rest after it. */
        auto median = [&on, props](std::function<float(const FixtureRigProps &)> get) {
            QList<float> v;
            foreach (quint32 fid, on)
                v << get(props->fixtureRigProps(fid));
            std::sort(v.begin(), v.end());
            return v.at((v.size() - 1) / 2);
        };
        const float midCross  = median([](const FixtureRigProps &r) { return r.trussCross; });
        const float midCrossY = median([](const FixtureRigProps &r) { return r.trussCrossY; });
        const float midDrop   = median([](const FixtureRigProps &r) { return r.mountZOffset; });
        const float midRiserV = median([](const FixtureRigProps &r) { return r.riserV; });
        for (int i = 0; i < on.size(); ++i)
        {
            FixtureRigProps rp = props->fixtureRigProps(on[i]);
            setValue(rp, between ? lo + (hi - lo) * float(i) / float(on.size() - 1)
                                 : (i + 0.5f) / float(on.size()) * len);
            if (it.key().first == 2)            // a truss: across it, and the drop
            {
                rp.trussCross = midCross;
                rp.trussCrossY = midCrossY;
                rp.mountZOffset = midDrop;
            }
            else if (it.key().first == 0)       // a riser face: the same height up it
                rp.riserV = midRiserV;
            props->setFixtureRigProps(on[i], rp);
        }
    }

    m_doc->setModified();
    reload();
}

void StructureStudioView::setFixtureFace(quint32 fid, int face)
{
    MonitorProperties *props = m_doc->monitorProperties();
    FixtureRigProps rp = props->fixtureRigProps(fid);
    /* setStudioMount(), not the member: on a RISER the face is what the
       position is derived from, so writing the drawing plane alone would leave
       the strip drawn on one surface of the step and placed on another. */
    rp.setStudioMount(face);
    // A frame-group fixture also re-pins to the face surface; a plain (truss/
    // riser) strip just changes which plane its bar lies in.
    if (props->fixtureFrameGroup(fid) != 0)
    {
        int pinComp; double pinVal; facePin(face, pinComp, pinVal, rp.studioFlip);
        QVector3D lp = rp.groupLocal;
        if (pinComp == 0)      lp.setX(float(pinVal));
        else if (pinComp == 1) lp.setY(float(pinVal));
        else                   lp.setZ(float(pinVal));
        rp.groupLocal = lp;
    }
    props->setFixtureRigProps(fid, rp);
    m_doc->setModified();
    reload();
}

void StructureStudioView::setFixtureFacing(quint32 fid, FixtureRigProps::Face face)
{
    MonitorProperties *props = m_doc->monitorProperties();
    FixtureRigProps rp = props->fixtureRigProps(fid);
    props->setFixtureFace(rp, face);
    // A frame-group fixture also re-pins to that face of its frame.
    if (!hasStructuralMount(rp) && props->fixtureFrameGroup(fid) != 0)
    {
        int pinComp; double pinVal; facePin(rp.studioMount, pinComp, pinVal);
        /* On a platform, the SURFACE that faces that way: the top or the base,
           the downstage or upstage edge, the stage-left (x = width) or
           stage-right (x = 0) end. facePin() knows planes only, and put Side
           on x = 0 -- the stage-right end, facing stage left, into the deck. */
        if (StagePlatform *pl = (m_kind == PlatformKind) ? props->platform(m_id) : nullptr)
        {
            switch (face)
            {
            case FixtureRigProps::FaceTop:        pinVal = pl->height(); break;
            case FixtureRigProps::FaceBottom:     pinVal = 0.0; break;
            case FixtureRigProps::FaceFront:      pinVal = pl->depth(); break;
            case FixtureRigProps::FaceBack:       pinVal = 0.0; break;
            case FixtureRigProps::FaceStageLeft:  pinVal = pl->width(); break;
            case FixtureRigProps::FaceStageRight: pinVal = 0.0; break;
            }
        }
        QVector3D lp = rp.groupLocal;
        if (pinComp == 0)      lp.setX(float(pinVal));
        else if (pinComp == 1) lp.setY(float(pinVal));
        else                   lp.setZ(float(pinVal));
        rp.groupLocal = lp;
    }
    props->setFixtureRigProps(fid, rp);
    m_doc->setModified();
    reload();
}

void StructureStudioView::setFixtureAngle(quint32 fid, float deg)
{
    MonitorProperties *props = m_doc->monitorProperties();
    FixtureRigProps rp = props->fixtureRigProps(fid);
    rp.studioAngle = deg;
    props->setFixtureRigProps(fid, rp);
    m_doc->setModified();
    reload();
}

/* "when editing a fixture on a truss or bar .. can we have handles to allow for
 * rotation via mouse movement?" The Angle and Tilt spin boxes were the only way
 * to turn one, which means typing numbers and watching what happens.
 *
 * A flat view drops one world axis, so the only rotation a pointer circling a
 * point can describe without guessing is the one ABOUT that dropped axis. That
 * is studioAngle when the view looks straight at the fixture's mounting face,
 * and studioTilt when it looks down the fixture's own length -- never both in
 * the same view, since the length lies in the face. */
StructureStudioView::RotateHandle StructureStudioView::rotateHandle() const
{
    RotateHandle h;
    if (m_plane == Angled || m_locked || m_highlight.size() != 1)
        return h;
    const quint32 fid = *m_highlight.constBegin();
    Fixture *fx = m_doc->fixture(fid);
    if (fx == nullptr)      // a lock holds where it hangs, not how it is turned
        return h;

    MonitorProperties *props = m_doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    // A tower-shelf unit in an elevation is drawn as an upright body that
    // does not follow its frame at all -- a handle would turn nothing visible.
    if (rp.towerId != Tower::invalidId() && (m_plane == Front || m_plane == Side))
        return h;
    /* Only what the flat views draw WITH its orientation. A mover or a par is
       drawn square-on to the screen whatever its frame says, so turning one
       here would change a number and nothing on the canvas. */
    const FixtureVisualTraits traits = classifyFixture(fx);
    if (traits.kind != FixtureSilhouette::Bar && traits.kind != FixtureSilhouette::Generic)
        return h;

    const QVector3D viewAxis = (m_plane == Top)   ? QVector3D(0, 0, 1)
                             : (m_plane == Front) ? QVector3D(0, 1, 0)
                                                  : QVector3D(1, 0, 0);
    QVector3D L, N, H;          // as it is now, roll included
    fixtureFrame(rp, L, N, H);

    const double w = (traits.physW > 0.0f) ? double(traits.physW) : qMax(0.05, fixtureLenM(fid));
    const double ht = (traits.physH > 0.0f) ? double(traits.physH) : w * 0.2;
    const double d = (traits.physD > 0.0f) ? double(traits.physD) : ht;
    const QVector3D c = fixtureCentre(fid);
    QPointF dir;

    if (qAbs(QVector3D::dotProduct(L, viewAxis)) < 0.1f)
    {
        /* Its length lies flat in this view, so turning it here is turning it
           about the axis out of the screen -- which is studioAngle on the face
           the view is looking at. When that IS its mount face this is just the
           Angle. When it is not ("where do I grab that to rotate it .. I see no
           handles": a deck bar, laid on the Top face, seen from the Side), the
           same turn is only expressible on the view's face, so the drag moves
           it there -- with the Angle and Tilt that leave it exactly as it is,
           so the move itself changes nothing you can see. */
        h.mode = RotateHandle::Angle;
        const int view = int(m_plane);          // Top/Front/Side == studioMount 0/1/2
        if (view == rp.studioMount)
            h.value = double(rp.studioAngle);
        else
        {
            const QPointF lp = project(L);       // linear in a flat plane
            const double angle0 = qRadiansToDegrees(qAtan2(lp.y(), lp.x()));
            FixtureRigProps cand = rp;
            cand.studioMount = view;             // not setStudioMount(): see below
            cand.studioAngle = float(angle0);
            cand.studioTilt = 0.0f;
            QVector3D L0, N0, H0;
            fixtureFrame(cand, L0, N0, H0);
            // The roll that rotates N0 onto N, in studioTilt's sense
            // (signed by RigHeads::tiltSign(): + tips it up on an upright face).
            cand.studioTilt = float(qRadiansToDegrees(
                qAtan2(-double(QVector3D::dotProduct(N, H0)),
                        double(QVector3D::dotProduct(N, N0))))) * RigHeads::tiltSign(cand);
            /* Only where the face would STAY: a load repairs a deck or a
               horizontal-truss fixture left on the Front face back to Top,
               and a riser fixture to its riser's face -- which would turn it
               to something else the next time the file is opened. */
            FixtureRigProps chk = cand;
            props->repairMountPlane(chk);
            if (chk.studioMount != view)
                return RotateHandle();
            h.reframeMount = view;
            h.reframeTilt = double(cand.studioTilt);
            h.value = angle0;
        }
        // The run as it is DRAWN (a frame group's own rotation included),
        // so the knob sits on the end of the bar you can see.
        dir = w2s(fixtureEndB(fid)) - w2s(fixtureEndA(fid));
        // Constant while it spins, so the ring does not breathe under the hand.
        h.radius = 0.5 * qSqrt(w * w + ht * ht) * m_scale + 16.0;
        // fixtureAxisLocal() is (cos, sin) in every plane's own (a, b): turning
        // counter-clockwise in plane coordinates is +angle.
        h.sign = 1.0;
    }
    else if (traits.kind == FixtureSilhouette::Bar
             && qAbs(QVector3D::dotProduct(L, viewAxis)) > 0.9f)
    {
        // A Generic fixture draws as a line along its length, which a roll
        // about that length cannot change -- only a Bar body shows its tilt.
        h.mode = RotateHandle::Tilt;
        h.value = double(rp.studioTilt);
        dir = w2s(c + N) - w2s(c);   // the knob points the way it fires
        // The body is pushed out along N by its seat; this clears it at any roll.
        h.radius = qSqrt(d * d + ht * ht) * m_scale + 16.0;
        /* fixtureFrame() rolls N toward -H0 as the tilt grows. Which way round
           that is on screen depends on which end of the bar faces the viewer. */
        FixtureRigProps flat = rp;
        flat.studioTilt = 0.0f;
        QVector3D L0, N0, H0;
        fixtureFrame(flat, L0, N0, H0);
        const QPointF n0 = project(c + N0) - project(c);
        const QPointF h0 = project(c + H0) - project(c);
        const double cross = n0.x() * h0.y() - n0.y() * h0.x();
        h.sign = ((cross > 0.0) ? -1.0 : 1.0) * double(RigHeads::tiltSign(rp));
    }
    else
        return h;

    const double len = qSqrt(dir.x() * dir.x() + dir.y() * dir.y());
    if (len < 1e-6)
        return RotateHandle();
    h.fid = fid;
    h.centre = w2s(c);
    h.radius = qBound(26.0, h.radius, 600.0);
    h.knob = h.centre + dir / len * h.radius;
    return h;
}

double StructureStudioView::planeAngleAround(const QPointF &centre, const QPointF &px) const
{
    const QPointF v = screenToPlane(px) - screenToPlane(centre);
    return qRadiansToDegrees(qAtan2(v.y(), v.x()));
}

bool StructureStudioView::rotateDragTo(const QPointF &px, bool snap)
{
    if (m_rotate.mode == RotateHandle::None)
        return false;

    /* Accumulate in small wrapped steps rather than taking the pointer's
       absolute bearing: a frame group's own rotation, or a view turned a
       quarter, would otherwise make the bar jump to the cursor on the first
       move. Relative to where it was grabbed, it simply follows the hand. */
    const double now = planeAngleAround(m_rotate.centre, px);
    double step = now - m_rotateLastMouse;
    while (step > 180.0)  step -= 360.0;
    while (step < -180.0) step += 360.0;
    m_rotateLastMouse = now;
    m_rotateTurned += step;

    double v = m_rotate.value + m_rotate.sign * m_rotateTurned;
    v = snap ? qRound(v / 15.0) * 15.0 : double(qRound(v));
    while (v > 180.0)   v -= 360.0;   // the inspector's range, either angle
    while (v <= -180.0) v += 360.0;

    MonitorProperties *props = m_doc->monitorProperties();
    FixtureRigProps rp = props->fixtureRigProps(m_rotate.fid);
    float &field = (m_rotate.mode == RotateHandle::Angle) ? rp.studioAngle : rp.studioTilt;
    const bool reframe = (m_rotate.reframeMount >= 0 && rp.studioMount != m_rotate.reframeMount);
    if (!reframe && qFuzzyCompare(double(field) + 1000.0, v + 1000.0))
        return false;
    if (!m_dragged)
        emit editAboutToStart();   // snapshot for undo before the first change
    if (m_rotate.reframeMount >= 0)
    {
        // Onto the face being looked at -- see rotateHandle(). Re-applied on
        // every move, so the frame is always the one the drag started from.
        rp.studioMount = m_rotate.reframeMount;
        rp.studioTilt = float(m_rotate.reframeTilt);
    }
    field = float(v);
    props->setFixtureRigProps(m_rotate.fid, rp);
    update();
    return true;
}

void StructureStudioView::drawRotateHandle(QPainter &p) const
{
    const RotateHandle h = rotateHandle();
    if (h.mode == RotateHandle::None)
        return;
    const QColor accent = roomInk(QColor(255, 184, 64));
    const bool active = (m_rotate.mode != RotateHandle::None) || m_hoverKnob;

    p.save();
    p.setBrush(Qt::NoBrush);
    QPen ring(accent, 1.0, Qt::DashLine);
    ring.setColor(QColor(accent.red(), accent.green(), accent.blue(), active ? 220 : 140));
    p.setPen(ring);
    p.drawEllipse(h.centre, h.radius, h.radius);
    p.setPen(QPen(accent, 1.0));
    p.drawLine(h.centre, h.knob);
    p.setPen(QPen(accent.darker(220), 1.2));
    p.setBrush(accent);
    const double r = active ? 6.5 : 5.0;
    p.drawEllipse(h.knob, r, r);

    // Say what it turns, and by how much, beside the knob.
    const QString text = (h.mode == RotateHandle::Angle)
        ? tr("Angle %1°").arg(qRound(h.value))
        : tr("Tilt %1°").arg(qRound(h.value));
    QPointF out = h.knob - h.centre;
    const double ol = qSqrt(out.x() * out.x() + out.y() * out.y());
    out = (ol > 1e-6) ? out / ol : QPointF(1, 0);
    const QFontMetricsF fm(p.font());
    const double tw = fm.horizontalAdvance(text);
    QPointF at = h.knob + out * 12.0;
    if (out.x() < 0.0)
        at.rx() -= tw;               // keep the text on the outside of the ring
    at.ry() += fm.ascent() * 0.5 * (1.0 + out.y());
    p.setPen(accent);
    p.drawText(at, text);
    p.restore();
}

void StructureStudioView::putOnFace(const QList<quint32> &ids)
{
    MonitorProperties *props = m_doc->monitorProperties();
    QList<quint32> fids = ids.isEmpty() ? mountedFixtures() : ids;
    const int mount = int(m_plane);            // Top/Front/Side ↔ studioMount 0/1/2
    /* Front and Back are the two faces of one plane: which one is the side
       of it being looked at. Top and Side keep whichever way it faced, there
       being no view of the underside or of the other side to say otherwise. */
    int pinComp; double pinVal; facePin(mount, pinComp, pinVal, m_plane == Front && m_fromBehind);
    bool any = false;
    foreach (quint32 fid, fids)
    {
        const quint32 fg = props->fixtureFrameGroup(fid);
        if (fg == 0) continue;                 // only frame-group fixtures have a face
        FixtureRigProps rp = props->fixtureRigProps(fid);
        rp.setStudioMount(mount);
        if (m_plane == Front)
        {
            rp.studioFlip = m_fromBehind;      // FaceFront, or FaceBack
            rp.studioFaceChosen = true;        // a load must not repair it away
        }
        QVector3D lp = rp.groupLocal;
        if (pinComp == 0)      lp.setX(float(pinVal));
        else if (pinComp == 1) lp.setY(float(pinVal));
        else                   lp.setZ(float(pinVal));
        rp.groupLocal = lp;
        props->setFixtureRigProps(fid, rp);
        any = true;
    }
    if (any) { m_doc->setModified(); reload(); }
}

void StructureStudioView::drawDimensions(QPainter &p) const
{
    // Screen-space min/max only means a true physical width/height in a
    // plane that isn't foreshortening anything -- same reason drawRulers()
    // excludes Angled.
    if (m_plane == Angled)
        return;

    MonitorProperties *props = m_doc->monitorProperties();
    QList<QVector3D> c;   // structure-only corners (no fixtures)

    /* "when selecting a feature on the bar.truss editor .. should show the
       fixture width on the horizontal .. and the fixture height on the
       vertical like it does on the studio editor." A selected fixture takes
       over these callouts entirely -- its own real footprint (the same box
       fixtureBoxCorners() builds for the Angled 3D body) is what's actually
       useful once something specific is picked, not the whole structure it
       happens to be sitting on. */
    if (!m_highlight.isEmpty())
    {
        const quint32 fid = *m_highlight.begin();
        Fixture *fx = m_doc->fixture(fid);
        if (fx != nullptr)
        {
            const FixtureVisualTraits traits = classifyFixture(fx);
            QVector3D corner[8];
            fixtureBoxCorners(fid, traits, corner);
            for (int i = 0; i < 8; ++i) c << corner[i];
        }
    }
    else if (m_kind == PlatformKind)
    {
        if (StagePlatform *pl = props->platform(m_id))
        {
            foreach (const QPointF &q, pl->footprint(16))
                c << QVector3D(float(q.x()), float(q.y()), 0.0f) << QVector3D(float(q.x()), float(q.y()), pl->height());
        }
    }
    else if (m_kind == TowerKind)
    {
        if (Tower *t = props->tower(m_id))
        {
            foreach (const QPointF &q, t->corners())
                c << QVector3D(float(q.x()), float(q.y()), 0.0f) << QVector3D(float(q.x()), float(q.y()), t->height());
        }
    }
    else if (m_kind == StandKind)
    { if (Stand *s = props->stand(m_id)) { c << QVector3D(s->originX(), s->originY(), 0) << s->topPos();
        foreach (const Pipe *pp, standPipes(m_id)) c << pp->positionAt(0) << pp->positionAt(pp->length()); } }
    else if (m_kind == TrussKind)
    { if (Truss *t = props->truss(m_id)) c << t->origin() << t->positionAt(t->length()); }
    else if (m_kind == PipeKind)
    { if (Pipe *pp = props->pipe(m_id)) c << pp->positionAt(0) << pp->positionAt(pp->length()); }
    if (c.size() < 2) return;

    double minA = 0, maxA = 0, minB = 0, maxB = 0;   // plane-metric extents
    double sMinX = 0, sMaxX = 0, sMinY = 0, sMaxY = 0;   // screen bbox
    bool first = true;
    foreach (const QVector3D &w, c)
    {
        const QPointF ab = project(w);
        const QPointF s = w2s(w);
        if (first) { minA = maxA = ab.x(); minB = maxB = ab.y();
                     sMinX = sMaxX = s.x(); sMinY = sMaxY = s.y(); first = false; }
        minA = qMin(minA, ab.x()); maxA = qMax(maxA, ab.x());
        minB = qMin(minB, ab.y()); maxB = qMax(maxB, ab.y());
        sMinX = qMin(sMinX, s.x()); sMaxX = qMax(sMaxX, s.x());
        sMinY = qMin(sMinY, s.y()); sMaxY = qMax(sMaxY, s.y());
    }
    // Spans in metres, written in Settings > Units.
    const double wSpan = maxA - minA, hSpan = maxB - minB;

    // The bracket is drawn "just below the structure" -- but a fixture
    // mounted on it (icon + name label, drawn earlier in paintEvent()) can
    // reach further down on screen than the structure's own bbox, and the
    // fixed 18px gap below used to land the bracket line and its "N.N ft"
    // text right through the fixture and its label. Clear whichever
    // mounted fixture reaches furthest down too, not just the structure
    // itself -- budgeting for the icon's own radius plus its name label's
    // line below it, rather than re-deriving drawOneFixture()'s exact
    // (much more elaborate) drawn geometry here. Only affects WHERE the
    // line is drawn, not what it measures -- the tick marks still span
    // exactly the structure's own sMinX/sMaxX width.
    double fixtureClearY = sMaxY;
    foreach (quint32 fid, mountedFixtures())
        fixtureClearY = qMax(fixtureClearY, w2s(fixtureCentre(fid)).y() + 22.0);

    p.setPen(QPen(QColor(150, 160, 180, 200), 1.0));
    p.setFont(QFont("Arial", 8));
    // Horizontal dimension, just below the structure (and any fixture on it).
    if (wSpan > 0.01)
    {
        const double y = fixtureClearY + 18.0;
        p.drawLine(QPointF(sMinX, y), QPointF(sMaxX, y));
        p.drawLine(QPointF(sMinX, y - 4), QPointF(sMinX, y + 4));
        p.drawLine(QPointF(sMaxX, y - 4), QPointF(sMaxX, y + 4));
        const QString text = MonitorProperties::formatStageDistance(float(wSpan));
        const QRectF box(sMinX, y + 2, sMaxX - sMinX, 14);
        p.drawText(box, Qt::AlignCenter, text);
        const double tw = QFontMetricsF(p.font()).horizontalAdvance(text);
        m_callouts << QRectF(box.center().x() - tw / 2.0, box.top(), tw, box.height())
                   << QRectF(sMinX, y - 4.0, sMaxX - sMinX, 8.0);      // its line
    }
    // Vertical dimension, just left of the structure -- and left of a
    // tower's shelf labels, which are drawn on that side.
    if (hSpan > 0.01)
    {
        const double x = sMinX - 20.0 - shelfLabelsWidth();
        p.drawLine(QPointF(x, sMinY), QPointF(x, sMaxY));
        p.drawLine(QPointF(x - 4, sMinY), QPointF(x + 4, sMinY));
        p.drawLine(QPointF(x - 4, sMaxY), QPointF(x + 4, sMaxY));
        p.save();
        p.translate(x - 4, (sMinY + sMaxY) / 2.0);
        p.rotate(-90);
        const QString text = MonitorProperties::formatStageDistance(float(hSpan));
        p.drawText(QRectF(-40, -12, 80, 12), Qt::AlignCenter, text);
        p.restore();
        // Turned on its side: as tall as the text is wide.
        const double tw = QFontMetricsF(p.font()).horizontalAdvance(text);
        m_callouts << QRectF(x - 16.0, (sMinY + sMaxY) / 2.0 - tw / 2.0, 12.0, tw)
                   << QRectF(x - 4.0, sMinY, 8.0, sMaxY - sMinY);      // its line
    }
}

QString StructureStudioView::shelfLabel(int index, float height) const
{
    return tr("Shelf %1 — %2").arg(index + 1).arg(MeasurementUnits::formatMetres(double(height)));
}

double StructureStudioView::shelfLabelsWidth() const
{
    // Only where they are drawn: a tower's own editor, in an elevation.
    if (m_kind != TowerKind || m_plane == Top || m_plane == Angled)
        return 0.0;
    Tower *t = m_doc->monitorProperties()->tower(m_id);
    if (t == nullptr || t->shelfCount() == 0)
        return 0.0;
    const QFontMetricsF fm(QFont("Arial", 8));
    double w = 0.0;
    for (int i = 0; i < t->shelfCount(); ++i)
        w = qMax(w, fm.horizontalAdvance(shelfLabel(i, t->shelfHeight(i))));
    return w + 8.0;
}

QVector3D StructureStudioView::stageZero() const
{
    /* The plot's zero (MonitorGraphicsView::rulerZeroUnits()): across the
       stage from the centre line, the target readouts' CL; a ⌖ origin the
       user set wins on both axes. Depth and height from the corner and the
       floor. */
    MonitorProperties *props = m_doc->monitorProperties();
    const QPointF o = props->stageOrigin();
    if (!o.isNull())
        return QVector3D(float(o.x()), float(o.y()), 0.0f);
    return QVector3D(props->stageCentre().x(), 0.0f, 0.0f);
}

bool StructureStudioView::rulerCountsFromCentreLine() const
{
    return m_kind == StageKind && m_doc->monitorProperties()->stageOrigin().isNull()
        && !(m_rotation & 1) && (m_plane == Top || m_plane == Front);
}

double StructureStudioView::structureCentreA() const
{
    MonitorProperties *props = m_doc->monitorProperties();
    /* The whole rig: one zero with the plot and the readouts beside it,
       not the stage's corner -- three zeros in one view. */
    if (m_kind == StageKind)
    {
        const QPointF ab = project(stageZero());
        return (m_rotation & 1) ? ab.y() : ab.x();
    }
    QList<QVector3D> c;
    if (m_kind == PlatformKind)
    { if (StagePlatform *pl = props->platform(m_id)) { c << QVector3D(pl->originX(), pl->originY(), 0)
        << QVector3D(pl->originX() + pl->width(), pl->originY() + pl->depth(), pl->height()); } }
    else if (m_kind == TowerKind)
    { if (Tower *t = props->tower(m_id)) { c << QVector3D(t->originX(), t->originY(), 0)
        << QVector3D(t->originX() + t->width(), t->originY() + t->depth(), t->height()); } }
    else if (m_kind == StandKind)
    { if (Stand *s = props->stand(m_id)) c << QVector3D(s->originX(), s->originY(), 0) << s->topPos(); }
    else if (m_kind == TrussKind)
    {
        // "when selecing the bar .. should just show the bar on the rulers":
        // this editor's OWN object (m_id) is what the ruler describes by
        // default, but with a bar selected on the canvas the ruler was still
        // silently measuring the PARENT underneath it, so the centre line
        // and the width numbers described a structure that wasn't even the
        // one highlighted. Selecting a bar clears back to no selection
        // (mousePressEvent's empty-canvas/truss-body click), so "a bar is
        // selected" and "the truss itself is" are the only two states here.
        const quint32 rulerTrussId = (m_selectedBarId != Truss::invalidId())
                                     ? m_selectedBarId : m_id;
        if (Truss *t = props->truss(rulerTrussId)) c << t->origin() << t->positionAt(t->length());
    }
    else if (m_kind == PipeKind)
    { if (Pipe *pp = props->pipe(m_id)) c << pp->positionAt(0) << pp->positionAt(pp->length()); }
    else if (m_kind == GroupKind)
    { foreach (quint32 fid, mountedFixtures()) c << fixtureCentre(fid);
      if (c.isEmpty()) c << props->group(m_id).origin; }
    if (c.isEmpty()) return 0.0;
    /* Along whichever in-plane axis the horizontal ruler is measuring: an odd
       quarter turn swaps a and b on screen, and a ruler centred on the wrong
       one puts its zero somewhere off the structure. */
    const bool useB = (m_rotation & 1);
    auto comp = [useB](const QPointF &ab) { return useB ? ab.y() : ab.x(); };
    double minA = comp(project(c.first())), maxA = minA;
    foreach (const QVector3D &w, c)
    { const double a = comp(project(w)); minA = qMin(minA, a); maxA = qMax(maxA, a); }
    return (minA + maxA) / 2.0;
}

double StructureStudioView::structureTopZ() const
{
    MonitorProperties *props = m_doc->monitorProperties();
    double z = 0.0;
    if (m_kind == StandKind)
    { if (Stand *s = props->stand(m_id)) { z = s->height();
        foreach (const Pipe *pp, standPipes(m_id)) z = qMax(z, double(pp->positionAt(pp->length()).z())); } }
    else if (m_kind == TowerKind)   { if (Tower *t = props->tower(m_id)) z = t->height(); }
    else if (m_kind == PlatformKind){ if (StagePlatform *pl = props->platform(m_id)) z = pl->height(); }
    else if (m_kind == TrussKind)
    {
        // Same "whichever is actually selected" rule as structureCentreA().
        const quint32 rulerTrussId = (m_selectedBarId != Truss::invalidId())
                                     ? m_selectedBarId : m_id;
        if (Truss *t = props->truss(rulerTrussId))
            z = qMax(double(t->origin().z()), double(t->positionAt(t->length()).z()));
    }
    else if (m_kind == PipeKind)    { if (Pipe *pp = props->pipe(m_id))
        z = qMax(double(pp->positionAt(0).z()), double(pp->positionAt(pp->length()).z())); }
    else if (m_kind == GroupKind)
    { foreach (quint32 fid, mountedFixtures()) z = qMax(z, double(fixtureCentre(fid).z())); }
    return z;
}

/* A world point that varies along one of the two in-plane axes, so the rulers
 * can ask for "the axis that is vertical on screen right now" instead of
 * assuming it. Which of a/b that is depends on the view rotation. */
QVector3D StructureStudioView::axisWorldPoint(bool useB, double val) const
{
    const float v = float(val);
    if (useB)                                       // b: Top -> Y, elevations -> Z
        return (m_plane == Top) ? QVector3D(0, v, 0) : QVector3D(0, 0, v);
    return (m_plane == Side) ? QVector3D(0, v, 0)   // a: Side -> Y, else X
                             : QVector3D(v, 0, 0);
}

double StructureStudioView::rulerStepMetres()
{
    return rulerStepMetres(int(MeasurementUnits::preferredLength()));
}

double StructureStudioView::rulerStepMetres(int lengthUnit)
{
    return MeasurementUnits::isImperial(MeasurementUnits::LengthUnit(lengthUnit)) ? 0.3048 : 1.0;
}

QString StructureStudioView::rulerUnitSymbol()
{
    return MeasurementUnits::symbol(MeasurementUnits::preferredLength());
}

QString StructureStudioView::rulerTickText(int k)
{
    return rulerTickText(k, int(MeasurementUnits::preferredLength()));
}

QString StructureStudioView::rulerTickText(int k, int lengthUnit)
{
    const MeasurementUnits::LengthUnit unit = MeasurementUnits::LengthUnit(lengthUnit);
    const double v = double(k) * rulerStepMetres(lengthUnit) * 1000.0 / MeasurementUnits::mmPer(unit);
    return QString::number(qRound(v));
}

void StructureStudioView::drawRulers(QPainter &p) const
{
    /* The tick rulers measure ONE world axis along each screen edge, which only
       means anything when the view is axis-aligned. In the angled view every
       screen direction mixes two axes, so a ruler would put confident numbers
       on a distance nobody asked about. The dimension annotations below still
       work (they measure the drawn extent), and the axis tripod says which way
       is which. */
    if (m_plane == Angled)
        return;

    // Match the main-window ruler bars: dark band, 9px font, a number at every
    // sensibly-spaced unit, blue axis label, blue cursor.
    /* A tick a foot apart for feet or inches (Settings > Units), else a
       metre; the numbers and the name are in the preferred unit itself,
       as the readings beside them are (a millimetre show read "m" and
       1, 2 beside fields in mm). */
    /* Settings > Units read ONCE a frame: preferredLength() opens the
       settings store, and asking it per tick label made a plan frame half
       as dear again (2.3 -> 3.5 ms on 240 fixtures, make perf, 0.6.0). */
    const int unit = int(MeasurementUnits::preferredLength());
    const QString sfx = MeasurementUnits::symbol(MeasurementUnits::LengthUnit(unit));
    const double stepM = rulerStepMetres(unit);      // one ruler unit, in metres
    const double pxPerUnit = stepM * m_scale;        // its width in pixels
    // Choose a label interval that keeps ~34 px between numbers.
    int lblEvery = 1;
    for (int cand : { 1, 2, 5, 10, 20, 50, 100 })
        { lblEvery = cand; if (cand * pxPerUnit >= 34.0) break; }

    const QColor band(26, 26, 26), edge(60, 60, 60);
    const QColor tickCol(150, 150, 150), textCol(190, 190, 190), axisCol = roomInk(QColor(120, 160, 220));
    const double GW = 34.0, GH = 22.0;
    QFont f = p.font(); f.setPixelSize(9); p.setFont(f);

    const bool vert = (m_plane != Top);
    if (vert)
    {
        p.fillRect(QRectF(0, 0, GW, height()), band);
        p.setPen(edge); p.drawLine(QPointF(GW - 1, 0), QPointF(GW - 1, height()));
        for (int k = 0; k < 400; ++k)
        {
            const double sy = w2s(axisWorldPoint(!(m_rotation & 1), k * stepM)).y();
            if (sy < 12) break;
            if (sy > height()) continue;
            p.setPen(tickCol); p.drawLine(QPointF(GW - 6, sy), QPointF(GW - 1, sy));
            if (k % lblEvery == 0)
            {
                p.setPen(textCol);
                p.drawText(QRectF(0, sy - 8, GW - 8, 16), Qt::AlignRight | Qt::AlignVCenter, rulerTickText(k, unit));
            }
        }
        p.setPen(axisCol); p.drawText(QRectF(2, 1, GW - 2, 12), Qt::AlignLeft | Qt::AlignTop, sfx);
        const double topZ = structureTopZ();
        if (topZ > 0.01)
        {
            const double sy = w2s(axisWorldPoint(!(m_rotation & 1), topZ)).y();
            const QColor mk = roomInk(QColor(80, 170, 255));   // same blue as the main-window ruler cursor
            p.setPen(QPen(mk, 1.0));          // full-width guide line at the max height
            p.drawLine(QPointF(GW, sy), QPointF(width(), sy));
            p.setBrush(mk);
            QPolygonF tri; tri << QPointF(GW + 1, sy) << QPointF(GW + 8, sy - 4) << QPointF(GW + 8, sy + 4);
            p.drawPolygon(tri);
            const QString maxText = tr("max %1").arg(MonitorProperties::formatStageDistance(float(topZ)));
            p.drawText(QPointF(GW + 11, sy - 3), maxText);
            const QFontMetricsF fm(p.font());
            m_callouts << QRectF(GW + 11, sy - 3 - fm.ascent(), fm.horizontalAdvance(maxText), fm.height());
        }
    }

    // Width ruler (0 = structure centre; the plot's zero for the whole rig) — bottom band.
    const double centreA = structureCentreA();
    const bool fromCl = rulerCountsFromCentreLine();
    const double by = height() - GH;
    p.fillRect(QRectF(0, by, width(), GH), band);
    p.setPen(edge); p.drawLine(QPointF(0, by), QPointF(width(), by));
    /* No number under the unit's name in the corner: "1000" in a
       millimetre show ran into "↔ mm". */
    const QFontMetricsF rfm(p.font());
    const double nameRight = m_fromBehind ? 0.0
                           : GW + 3 + rfm.horizontalAdvance(QString("↔ %1").arg(sfx)) + 4;
    for (int k = -200; k <= 200; ++k)
    {
        const double aVal = centreA + k * stepM;
        const double sx = w2s(axisWorldPoint(m_rotation & 1, aVal)).x();
        if (sx < GW || sx > width() + 20) continue;
        p.setPen((k == 0) ? QPen(roomInk(QColor(0, 190, 255)), 1.2) : QPen(tickCol, 1.0));
        p.drawLine(QPointF(sx, by), QPointF(sx, by + 6));
        if (k % lblEvery != 0)
            continue;
        const QString tickText = (k == 0 && fromCl) ? QStringLiteral("CL") : rulerTickText(qAbs(k), unit);
        if (sx - rfm.horizontalAdvance(tickText) / 2.0 >= nameRight)
        {
            p.setPen((k == 0) ? roomInk(QColor(0, 190, 255)) : textCol);
            p.drawText(QRectF(sx - 16, by + 6, 32, 14), Qt::AlignHCenter | Qt::AlignVCenter, tickText);
        }
    }
    /* From behind, the numbers still count out from the structure's centre
       either way -- but the side they count toward is the other one, so the
       ruler says so rather than leave a reader assuming the Front view. */
    p.setPen(axisCol);
    if (m_fromBehind)
    {
        const QString note = tr("↔ %1 · from behind: SL ◀ ▶ SR").arg(sfx);
        const QRectF nr(GW + 3, by + 4, QFontMetricsF(p.font()).horizontalAdvance(note) + 6, 14);
        p.fillRect(nr, band);           // over the ticks it sits on, legibly
        p.drawText(nr, Qt::AlignLeft | Qt::AlignVCenter, note);
    }
    else
        p.drawText(QRectF(GW + 3, by + 4, 40, 14), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("↔ %1").arg(sfx));

    // Cursor marker (blue, like the main window) + selected-fixture marker (green).
    if (m_hasCursor)
    {
        p.setPen(QPen(roomInk(QColor(80, 170, 255)), 1.0));
        if (vert) p.drawLine(QPointF(0, m_cursorPx.y()), QPointF(GW, m_cursorPx.y()));
        p.drawLine(QPointF(m_cursorPx.x(), by), QPointF(m_cursorPx.x(), height()));
    }
    if (!m_highlight.isEmpty())
    {
        const QPointF s = w2s(fixtureCentre(*m_highlight.begin()));
        p.setPen(QPen(selectionInk(), 1.0)); p.setBrush(selectionInk());
        if (vert) { QPolygonF t; t << QPointF(GW + 1, s.y()) << QPointF(GW + 7, s.y() - 4) << QPointF(GW + 7, s.y() + 4); p.drawPolygon(t); }
        QPolygonF t2; t2 << QPointF(s.x(), by) << QPointF(s.x() - 4, by + 7) << QPointF(s.x() + 4, by + 7); p.drawPolygon(t2);
    }
}

QVector3D StructureStudioView::worldAt(const QPointF &px, int *known, bool *onSurface) const
{
    /* Screen position and depth are both affine in the world point -- the
       projection is orthographic, there is no perspective divide -- so three
       samples give the whole map, and a pixel with its depth inverts it
       exactly. */
    auto S = [this](double x, double y, double z) {
        const QVector3D w{ float(x), float(y), float(z) };
        const QPointF sp = w2s(w);
        return std::array<double, 3>{ sp.x(), sp.y(), viewDepth(w) };
    };
    const std::array<double, 3> s0 = S(0, 0, 0);
    const std::array<double, 3> e[3] = { S(1, 0, 0), S(0, 1, 0), S(0, 0, 1) };
    double m[3][3];                 // column j: how screen x, y, depth move with axis j
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i)
            m[i][j] = e[j][i] - s0[i];

    *known = 0;
    *onSurface = false;
    /* The depth buffer holds one depth per pixel, sampled at that pixel's
       CENTRE (ZRaster). Solve at the same point: the pixel the pointer is in
       (floor, not toPoint()'s rounding, which picked the neighbour half the
       time) and its centre -- not the pointer's own x, y with a depth from
       half a pixel away, which on a slope is a 0.5-1 px error in the answer. */
    const QPoint pix(qFloor(px.x()), qFloor(px.y()));
    const QPointF centre(pix.x() + 0.5, pix.y() + 0.5);
    const double depth = pickDepth(pix);
    if (depth > -1e29)
    {
        const double r[3] = { centre.x() - s0[0], centre.y() - s0[1], depth - s0[2] };
        auto det3 = [](const double a[3][3]) {
            return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
                 - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
                 + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
        };
        const double d = det3(m);
        if (qAbs(d) > 1e-12)
        {
            double w[3];
            for (int j = 0; j < 3; ++j)         // Cramer: column j replaced by r
            {
                double mj[3][3];
                for (int i = 0; i < 3; ++i)
                    for (int k = 0; k < 3; ++k)
                        mj[i][k] = (k == j) ? r[i] : m[i][k];
                w[j] = det3(mj) / d;
            }
            *known = 7;
            *onSurface = true;
            return QVector3D(float(w[0]), float(w[1]), float(w[2]));
        }
    }

    // Nothing drawn under it.
    const QPointF ab = screenToPlane(px);
    switch (m_plane)
    {
    case Top:
        *known = 1 | 2;
        return QVector3D(float(ab.x()), float(ab.y()), 0.0f);
    case Front:
        *known = 1 | 4;
        return QVector3D(float(ab.x()), 0.0f, float(ab.y()));
    case Side:
        *known = 2 | 4;
        return QVector3D(0.0f, float(ab.x()), float(ab.y()));
    default:
    {
        // At an angle: the floor (Z = 0) under the pointer.
        const double a = m[0][0], b = m[0][1], c = m[1][0], dd = m[1][1];
        const double det = a * dd - b * c;
        if (qAbs(det) < 1e-12)
            return QVector3D();
        const double rx = px.x() - s0[0], ry = px.y() - s0[1];
        *known = 7;
        return QVector3D(float((rx * dd - b * ry) / det), float((a * ry - rx * c) / det), 0.0f);
    }
    }
}

QString StructureStudioView::cursorReadoutText(const QPointF &px) const
{
    /* H across the stage (stage left +), V up/downstage (downstage +), Z the
       height above the floor -- of whatever is under the pointer ("can we
       have the crosshairs hover give H, V, and Z"). Over nothing at an angle
       it is the floor there. H and V count from the plot's zero (CL, or the
       ⌖ origin), as the Rig Overview's ruler and the target readouts do. */
    int known = 0;
    bool onSurface = false;
    const QVector3D w = worldAt(px, &known, &onSurface) - stageZero();
    // Each in Settings > Units, to the millimetre.
    auto num = [&](int bit, float v) {
        if (!(known & bit))
            return QStringLiteral("—");
        return MeasurementUnits::formatLength(std::round(double(v) * 1000.0));
    };
    QString t = QString("H %1  V %2  Z %3").arg(num(1, w.x()), num(2, w.y()), num(4, w.z()));
    if (!onSurface && m_plane == Angled && known)
        t += tr("  (floor)");
    return t;
}

void StructureStudioView::drawCursorReadout(QPainter &p) const
{
    if (!m_hasCursor) return;
    p.setPen(QPen(roomInk(QColor(0, 190, 255, 110)), 0.8, Qt::DashLine));
    p.drawLine(QPointF(0, m_cursorPx.y()), QPointF(width(), m_cursorPx.y()));
    p.drawLine(QPointF(m_cursorPx.x(), 0), QPointF(m_cursorPx.x(), height()));

    const QString t = cursorReadoutText(m_cursorPx);
    QFont f("Arial", 8);
    p.setFont(f);
    const double tw = QFontMetricsF(f).horizontalAdvance(t) + 14.0;
    QRectF r(m_cursorPx.x() + 12, m_cursorPx.y() + 10, tw, 18);
    if (r.right() > width()) r.moveLeft(m_cursorPx.x() - 12 - tw);
    p.fillRect(r, QColor(20, 22, 28, 225));
    p.setPen(QColor(200, 220, 240));
    p.drawText(r, Qt::AlignVCenter | Qt::AlignHCenter, t);
}

/* Which way is which. The plane badge names the projection but not its
   orientation, so "Side" gave no clue whether the left of the canvas was
   upstage or down -- you had to drag something and watch which way it went.

   The directions below are taken from how the app actually BEHAVES, not from
   the axis comments, because the two disagree. monitorproperties.cpp's
   barFaceVector() says "+Y = downstage (toward audience)" and maps
   FaceDownstage to (0,+1,0); the geometry headers (pipe.h, tower.h,
   stageplatform.h, stagetarget.h, stand.h, truss.h) and monitor.cpp's
   "X (stage right):" / "Y (upstage):" spin-box labels claim the opposite on
   BOTH axes. Real shows settle it: in stage-structures-demo.qxw the "SR Tower"
   sits at X=0.21 and the "SL Tower" at X=11.61, and the upstage platforms are
   at Y=1.53 with the downstage ones at Y=3.97. So +X is stage LEFT and +Y is
   DOWNSTAGE, which is also what puts the plot in the standard ground-plan
   orientation: audience at the bottom of the page, upstage at the top, stage
   right on the viewer's left.

   Screen mapping, from project() and w2s(): the horizontal screen axis always
   increases with the in-plane 'a' component, and the vertical one increases
   with 'b' EXCEPT in Top, where vSign flips it -- which is exactly what makes
   downstage read downward like a plan drawing. */
/* A little corner tripod for the angled view: the three stage axes drawn as
 * they actually project, each labelled. Edge labels would be a lie here -- in an
 * axonometric no single screen edge IS upstage, the direction runs diagonally --
 * so show the axes themselves and let them be read off. */
void StructureStudioView::drawAxisTripod(QPainter &p) const
{
    const QPointF o(width() - 66.0, height() - 62.0);
    const double len = 26.0;

    struct { QVector3D dir; const char *name; QColor col; } axes[] = {
        { QVector3D(1, 0, 0), "SL", QColor(232, 120, 120) },   // +X is stage left
        { QVector3D(0, 1, 0), "DS", QColor(120, 200, 140) },   // +Y is downstage
        { QVector3D(0, 0, 1), "up", QColor(120, 170, 235) },
    };

    QFont f = p.font(); f.setPixelSize(9); p.setFont(f);
    for (const auto &ax : axes)
    {
        // Project the axis the same way everything else is projected, so the
        // tripod always agrees with the drawing it is describing.
        QPointF v = planeToScreenVec(project(ax.dir));
        const double l = std::hypot(v.x(), v.y());
        if (l < 1e-6)
            continue;                       // dead-on into the screen
        v = QPointF(v.x() / l * len, v.y() / l * len);
        p.setPen(QPen(roomInk(ax.col), 1.4));
        p.drawLine(o, o + v);
        p.drawText(QRectF(o.x() + v.x() * 1.28 - 12, o.y() + v.y() * 1.28 - 7, 24, 14),
                   Qt::AlignCenter, QString::fromLatin1(ax.name));
    }
    p.setPen(QPen(QColor(150, 155, 165), 1.0));
    p.drawEllipse(o, 1.6, 1.6);
}

void StructureStudioView::drawOrientationLabels(QPainter &p) const
{
    if (m_plane == Angled)
    {
        drawAxisTripod(p);      // no edge of an angled view IS one direction
        return;
    }

    QString leftLbl, rightLbl, topLbl, bottomLbl;
    switch (m_plane)
    {
    case Top:                                  // a = X, b = Y (screen-down)
        leftLbl  = tr("stage right");  rightLbl  = tr("stage left");
        topLbl   = tr("upstage");      bottomLbl = tr("downstage");
        break;
    case Front:                                // a = X, b = Z (screen-up)
        leftLbl  = tr("stage right");  rightLbl  = tr("stage left");
        topLbl   = tr("up");           bottomLbl = tr("floor");
        // Back: the same plane from upstage, so the two sides change places.
        if (m_fromBehind)
            qSwap(leftLbl, rightLbl);
        break;
    case Side:                                 // a = Y, b = Z (screen-up)
        leftLbl  = tr("upstage");      rightLbl  = tr("downstage");
        topLbl   = tr("up");           bottomLbl = tr("floor");
        break;
    case Angled:                               // no flat axes to name
    case Back:                                 // never held: Back is Front + m_fromBehind
        break;
    }

    /* Follow the view rotation: after a quarter turn the edge that WAS the left
       is the top, and so on. Without this a rotated plot would still claim
       upstage was where it used to be -- worse than no label at all. */
    for (int i = 0; i < (m_rotation & 3); ++i)
    {
        const QString l = leftLbl, t = topLbl, r = rightLbl, b = bottomLbl;
        topLbl = l; rightLbl = t; bottomLbl = r; leftLbl = b;   // 90 deg clockwise
    }

    // Inside the drawing area, clear of the rulers drawn along the left edge
    // and the bottom.
    const double GW = 34.0, GH = 22.0;
    const QRectF area(GW + 4, 4, qMax(1.0, width() - GW - 8),
                      qMax(1.0, height() - GH - 8));

    QFont f = p.font(); f.setPixelSize(9); p.setFont(f);
    p.setPen(roomInk(QColor(120, 160, 220, 190)));      // the rulers' axis blue

    /* Each label in the middle of its edge -- unless a measurement is drawn
       there: the height ruler's "max H" callout, a tower's height dimension
       on its left, the width under it. When the view is framed tight around
       one structure, those land in the middle of the left edge, and the
       texts printed on top of one another ("stage right" under "max 18'",
       UX-34). Then the label slides along its edge, a line at a time, to the
       nearest place clear of all of them. */
    const QFontMetricsF fm(p.font());
    auto place = [&](const QString &text, Qt::Alignment align) {
        const QSizeF sz(fm.horizontalAdvance(text) + 2.0, fm.height());
        const bool alongY = (align & (Qt::AlignLeft | Qt::AlignRight)) != 0;
        QRectF r(QPointF(0, 0), sz);
        if (align & Qt::AlignLeft)        r.moveLeft(area.left());
        else if (align & Qt::AlignRight)  r.moveRight(area.right());
        else                              r.moveLeft(area.center().x() - sz.width() / 2.0);
        if (align & Qt::AlignTop)         r.moveTop(area.top());
        else if (align & Qt::AlignBottom) r.moveBottom(area.bottom());
        else                              r.moveTop(area.center().y() - sz.height() / 2.0);
        const QRectF home = r;
        const double step = alongY ? sz.height() + 2.0 : 24.0;
        auto clear = [this](const QRectF &c) {
            for (const QRectF &o : std::as_const(m_callouts))
                if (o.intersects(c))
                    return false;
            return true;
        };
        for (int i = 1; !clear(r) && i < 40; ++i)
        {
            // Nearest first: one step one way, then the other, then two...
            const double off = step * ((i + 1) / 2) * ((i & 1) ? 1.0 : -1.0);
            const QRectF c = alongY ? home.translated(0.0, off) : home.translated(off, 0.0);
            if (area.contains(c))
                r = c;
        }
        if (!clear(r))
            r = home;               // nowhere clear: where it always was
        p.drawText(r, Qt::AlignCenter, text);
        m_edgeLabels << r;
    };
    place(QStringLiteral("◀ ") + leftLbl, Qt::AlignVCenter | Qt::AlignLeft);
    place(rightLbl + QStringLiteral(" ▶"), Qt::AlignVCenter | Qt::AlignRight);
    place(QStringLiteral("▲ ") + topLbl, Qt::AlignHCenter | Qt::AlignTop);
    place(QStringLiteral("▼ ") + bottomLbl, Qt::AlignHCenter | Qt::AlignBottom);
}

/* The values this frame is drawn from.
 *
 * Falls back to reading the fixture directly if the snapshot has no entry --
 * a fixture added between the snapshot and the draw, say. */
/* The values this fixture is drawn from, and in what order of preference.
 *
 * LIVE OUTPUT WINS, when there is any. The scene resolution exists for design
 * with nothing running: select a look, see what it does. But while live preview
 * is on, the DMX IS that look, updating as it is edited -- and a cached
 * resolution sitting in front of it showed the colour the look had when it was
 * SELECTED, not the one being dragged around the picker. Editing a palette does
 * not announce itself as a scene change, so the cache had no way to know.
 *
 * "Any" means any non-zero channel. All zeros is not "this fixture is off", it
 * is "nothing is driving this fixture", and the two are indistinguishable from
 * the values alone -- so an undriven rig falls through to the selected look
 * rather than reading as a blackout.
 */
QByteArray StructureStudioView::valuesForDrawing(Fixture *fx, bool *complete) const
{
    if (complete != nullptr)
        *complete = true;
    if (fx == nullptr)
        return QByteArray();

    /* A hazard while the show runs: only ever what really goes out, never
       the look open in Build. */
    if (m_doc->mode() == Doc::Operate && m_hazards != nullptr && m_hazards->hazards().contains(fx->id()))
        return liveValuesFor(fx);
    if (m_liveValues)
    {
        const QByteArray live = liveValuesFor(fx);
        for (int i = 0; i < live.size(); ++i)
            if (live.at(i) != 0)
                return live;          // the whole universe: it means what it says
    }
    /* A look resolved from palettes only fills in the channels it SETS. The
       rest are zero because nothing wrote them, not because the look asked for
       zero -- which matters for any channel whose zero is meaningful, a shutter
       above all. */
    if (complete != nullptr)
        *complete = false;
    return m_sceneValues.value(fx->id());
}

Scenery::Pose StructureStudioView::computeDrapePose(const Scenery *sc) const
{
    if (sc == nullptr)
        return Scenery::Pose();
    if (m_liveValues && sc->isDriven() && m_doc != nullptr)
        if (Fixture *fx = m_doc->fixture(sc->driverFixture()))
        {
            /* Q350: held where it is while a cue is picked in Design; drawn
               where that cue puts it (MonitorGraphicsView::sceneryPose()). */
            QByteArray drawn;
            if (m_doc->outputRuleKeeper() != nullptr
                && m_doc->outputRuleKeeper()->heldForEdit(fx->id(), &drawn) && !drawn.isEmpty())
                return Scenery::poseFromValues(fx->fixtureMode(), drawn);
            return Scenery::poseFromValues(fx->fixtureMode(), fx->channelValues());
        }
    return sc->staticPose();
}

void StructureStudioView::updateDrapePoses() const
{
    m_drapePoses.clear();
    if (m_doc == nullptr)
        return;
    foreach (Scenery *sc, m_doc->monitorProperties()->sceneries())
        if (sc != nullptr && sc->isDriven())
            m_drapePoses.insert(sc->id(), computeDrapePose(sc));
}

Scenery::Pose StructureStudioView::drapePose(const Scenery *sc) const
{
    if (sc == nullptr)
        return Scenery::Pose();
    if (!sc->isDriven())
        return sc->staticPose();
    const auto it = m_drapePoses.constFind(sc->id());
    return (it != m_drapePoses.constEnd()) ? it.value() : computeDrapePose(sc);
}

QByteArray StructureStudioView::liveValuesFor(Fixture *fx) const
{
    if (fx == nullptr)
        return QByteArray();
    const QHash<quint32, QByteArray>::const_iterator it = m_liveSnapshot.constFind(fx->id());
    return (it != m_liveSnapshot.constEnd()) ? it.value() : pictureValues(fx);
}

/* What goes out -- and in Design, a hazard as its cue sets it (the real one
 * is held safe), wherever drawHazards() marks it. */
QByteArray StructureStudioView::pictureValues(Fixture *fx) const
{
    const OutputRuleKeeper *rules = m_decorations && m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr;
    return rules != nullptr ? rules->drawnValues(fx) : fx->channelValues();
}

/* One frame, one instant.
 *
 * A paint walks a hundred-odd fixtures and used to ask each one for its values
 * as it reached it, while the engine kept writing them from the MasterTimer
 * thread. Fixtures drawn early in the frame therefore showed an older moment
 * than fixtures drawn late, and the boundary moved every frame -- the rig
 * appeared to flicker in and out ACROSS the steps rather than showing one
 * coherent picture that changes.
 *
 * QByteArray is copy-on-write, so taking the whole rig's values up front costs
 * a refcount per fixture and gives every frame a single consistent instant. */
void StructureStudioView::takeShadows() const
{
    m_shadows.clear();
    m_shadowLights.clear();
    m_shadowBodies.clear();
    const EffectScriptRunner *runner = m_doc == nullptr ? nullptr : m_doc->effectScriptRunner();
    if (runner == nullptr || m_kind != StageKind)
        return;
    m_shadows = runner->shadows();
    if (m_shadows.isEmpty())
        return;
    for (const EffectInstance::Shadow &s : std::as_const(m_shadows))
        for (const ShadowCast::Light &l : s.plan.lights)
            m_shadowLights.insert(l.fixture);

    // Everybody drawStageFigures() draws, where it draws them.
    const MonitorProperties *props = m_doc->monitorProperties();
    for (const StageTarget *t : props->stageTargets())
    {
        if (t == nullptr || !layerShown(t->layerId()) || !targetInScope(t->id()))
            continue;
        if (t->isPerformerLine())
        {
            for (const PerformerFill::Performer &pf : PerformerFill::people(m_doc->monitorProperties(), t))
                m_shadowBodies << FigureShadow::Body{ pf.feet, pf.height, pf.facing };
            continue;
        }
        if (t->kind() != StageTarget::Kind::Person)
            continue;
        const QVector3D aim = props->targetAimPoint(t, true);
        const QVector3D foot(aim.x(), aim.y(), aim.z() - props->targetAimHeight(t, true));
        m_shadowBodies << FigureShadow::Body{ foot, props->targetFigureHeight(t),
                                              PerformerFill::isPerformer(m_doc->monitorProperties(), t)
                                                  ? PerformerFill::facingAt(m_doc->monitorProperties(), foot.x(), foot.y())
                                                  : QVector2D(0.0f, 1.0f) };
    }
}

void StructureStudioView::takeLiveSnapshot() const
{
    m_liveSnapshot.clear();
    if (m_doc == nullptr)
        return;
    foreach (Fixture *fx, m_doc->fixtures())
        if (fx != nullptr)
            m_liveSnapshot.insert(fx->id(), pictureValues(fx));
}

/* Which fixtures physically overlap another fixture's body: the world box
 * round each body as it is rigged (fixtureBoxCorners(), the box the 45° view
 * draws), compared box against box. Still conservative for a body turned at
 * an angle (its box is bigger than it is), which is the right side to err on
 * for a warning.
 *
 * It used to be a box made from the LARGER of width and depth, used for X
 * and Y alike, and the height for Z, whichever way the fixture was turned. A
 * bar stood on end, or a strip lying along a step, was then a square of its
 * own length on the plan: sixteen upright bars a hand apart on a truss, and
 * eight strips stacked up a step's face, all "in the same space", and the
 * whole of a real rig's steps and bar rows drawn in the warning red.
 *
 * O(fixtures^2), and placing every fixture to compare them was a quarter of
 * what a frame of a 200-fixture show cost -- for warnings that change only
 * when the rig does. So they are worked out at most twice a second (and at
 * once on reload()) rather than invalidated on whatever subset of
 * rig-geometry changes might move a fixture. */
void StructureStudioView::rebuildOverlapWarnings() const
{
    if (m_overlapAge.isValid() && m_overlapAge.elapsed() < 500)
        return;
    m_overlapAge.start();
    m_overlappingFixtures.clear();
    if (m_doc == nullptr)
        return;

    struct Box { quint32 fid; QVector3D lo, hi; };
    QVector<Box> boxes;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (fx == nullptr || fx->definitionUnavailable())
            continue;   // a stand-in's size is made up: nothing to warn about
        const FixtureVisualTraits traits = classifyFixture(fx);
        if (traits.physW <= 0.0f && traits.physH <= 0.0f && traits.physD <= 0.0f)
            continue;   // nothing declared to compare against
        QVector3D k[8];
        fixtureBoxCorners(fx->id(), traits, k);
        Box b;
        b.fid = fx->id();
        b.lo = b.hi = k[0];
        for (int i = 1; i < 8; ++i)
        {
            b.lo = QVector3D(qMin(b.lo.x(), k[i].x()), qMin(b.lo.y(), k[i].y()), qMin(b.lo.z(), k[i].z()));
            b.hi = QVector3D(qMax(b.hi.x(), k[i].x()), qMax(b.hi.y(), k[i].y()), qMax(b.hi.z(), k[i].z()));
        }
        /* At least 3 cm through on every axis: a strip of tape a couple of
           millimetres deep is still something two fixtures can share, and
           thinner than the tolerance below it could never be found in the
           same place as anything. */
        const QVector3D mid = (b.lo + b.hi) * 0.5f;
        for (int a = 0; a < 3; ++a)
        {
            if (b.hi[a] - b.lo[a] < 0.03f)
            {
                b.lo[a] = mid[a] - 0.015f;
                b.hi[a] = mid[a] + 0.015f;
            }
        }
        boxes << b;
    }

    /* A small tolerance, not zero: two bars butted end to end (or side by
     * side, the ordinary way to build a continuous run) touch at a shared
     * face. That is not "in the same space" -- only genuine penetration
     * past the touching faces is. */
    const float eps = 0.01f;
    for (int i = 0; i < boxes.size(); ++i)
    {
        for (int j = i + 1; j < boxes.size(); ++j)
        {
            const Box &a = boxes.at(i);
            const Box &b = boxes.at(j);
            const bool overlap =
                   a.lo.x() + eps < b.hi.x() && b.lo.x() + eps < a.hi.x()
                && a.lo.y() + eps < b.hi.y() && b.lo.y() + eps < a.hi.y()
                && a.lo.z() + eps < b.hi.z() && b.lo.z() + eps < a.hi.z();
            if (overlap)
            {
                m_overlappingFixtures.insert(a.fid);
                m_overlappingFixtures.insert(b.fid);
            }
        }
    }
}

QSet<StructureStudioView *> StructureStudioView::s_views;

bool StructureStudioView::anyLiveOnScreen(double *worstFrameMs)
{
    bool any = false;
    double worst = 0.0;
    for (const StructureStudioView *v : std::as_const(s_views))
    {
        if (!v->m_liveValues || !v->onScreen())
            continue;
        any = true;
        worst = qMax(worst, v->m_frameMs);
    }
    if (worstFrameMs != nullptr)
        *worstFrameMs = worst;
    return any;
}

bool StructureStudioView::onScreen() const
{
    if (!isVisible())
        return false;
    const QWidget *top = window();
    if (top == nullptr || top->isMinimized())
        return false;
    /* Behind another window, on another Space, under a full-screen app: the
       platform says it is not exposed, and a frame drawn now is never seen. */
    const QWindow *handle = top->windowHandle();
    if (handle == nullptr || !handle->isExposed())
        return false;
    return !visibleRegion().isEmpty();
}

bool StructureStudioView::liveInputsChanged() const
{
    if (m_liveDirty || m_settleFrame || m_qualityFrame || m_opticsAnimating)
        return true;
    if (m_followersMoving)
        return true;            // a head is still travelling to where the output is
    if (activeSceneRunning() != m_paintedSceneRunning)
        return true;
    if (m_doc == nullptr)
        return false;
    return m_doc->fixtures().size() != m_liveSnapshot.size() || liveValuesChanged();
}

bool StructureStudioView::liveValuesChanged() const
{
    /* Against the frame's own snapshot (takeLiveSnapshot()): a mutex and a
       compare of a few bytes per fixture, where a frame is a whole render. */
    if (m_doc == nullptr || m_liveSnapshot.isEmpty())
        return false;
    const QList<Fixture *> fixtures = m_doc->fixtures();
    for (Fixture *fx : fixtures)
    {
        if (fx == nullptr)
            continue;
        const auto it = m_liveSnapshot.constFind(fx->id());
        if (it == m_liveSnapshot.constEnd() || it.value() != pictureValues(fx))
            return true;
    }
    return false;
}

bool StructureStudioView::liveTick()
{
    if (!m_liveValues || !onScreen())
        return false;            // not on screen: nothing anyone would see
    if (!liveInputsChanged())
        return false;            // the same picture as the last frame
    if (m_lightMapOn)
        requestLightMap();       // the lights moved: the map follows, off the GUI thread
    /* The overlap warnings and the floor points are kept half a second
       (rebuildOverlapWarnings(), floorPoints()): an edit drawn within that
       gets one more frame once they have caught up -- one, not a stream. */
    if (m_liveDirty && !m_settlePending)
    {
        m_settlePending = true;
        QTimer::singleShot(600, this, [this]() {
            m_settlePending = false;
            m_settleFrame = true;
        });
    }
    /* A frame because the VALUES moved (a running show), not an edit or the
       settle: the frame budget may draw it lighter (paintEvent). */
    m_valueFrame = m_timerTick && !m_liveDirty && !m_settleFrame && !m_qualityFrame && !m_opticsAnimating;
    update();
    return true;
}

namespace
{
/** Value frames closer together than this are a running show, ms. */
constexpr int kValuesFastMs = 400;
/** How long the values are still before the rig is drawn at full quality
 *  again, ms: longer than an effect's dark gap. */
constexpr int kLightHoldMs = 1500;
}

void StructureStudioView::paintEvent(QPaintEvent *)
{
    ++m_paintCount;
    m_callouts.clear();
    m_edgeLabels.clear();
    m_nameLabels.clear();
    m_nameTaken.clear();
    m_nameCandidates.clear();
    if (m_pickNamesStale && picksMarked())
    {
        // Before the lights are drawn (across the cores): they ask who is named.
        QList<quint32> ids(m_highlight.begin(), m_highlight.end());
        std::sort(ids.begin(), ids.end());
        m_pickNames.set(m_doc, ids);
        m_pickNamesStale = false;
    }
    /* The frame budget. While values change fast (one value-driven frame
       close on another) the rig is drawn without supersampling -- a third of
       the work -- and one full-quality frame follows once they have stopped.
       Still values, edits and the settle frame draw at full quality.

       The two qualities rasterise every edge a little differently, so
       changing between them reads as the whole rig shifting. So the change
       is made once each way, never back and forth:
       - whatever else asks for a frame during a light run -- the crosshair,
         a lantern running its own effect (LanternPixels), the camera tag, an
         edit -- is drawn light too, and does not hold the full frame back;
       - a value that changes now and then does not start a light run;
       - an effect's dark gaps (a zip, a chase on the beat) do not end one:
         kLightHoldMs is longer than they are. */
    /* The values' frame whoever asked for it: a lantern's request often gets
       there first, and the live tick then finds nothing new to draw. */
    const bool valueFrame = m_valueFrame || (m_liveValues && liveValuesChanged());
    const bool closeOnLast = m_lastValueAt.isValid() && m_lastValueAt.elapsed() < kValuesFastMs;
    const bool fast = m_supersample > 1 && !m_qualityFrame
                      && (m_degraded || (valueFrame && closeOnLast));
    m_valueFrame = false;
    m_degraded = fast;
    m_qualityFrame = false;
    m_lastFrameAt.start();
    if (fast && valueFrame && m_degradeSettle == nullptr)
    {
        m_degradeSettle = new QTimer(this);
        m_degradeSettle->setSingleShot(true);
        connect(m_degradeSettle, &QTimer::timeout, this, [this]() {
            m_qualityFrame = true;
            if (!m_liveValues)
                update();           // no live tick to ask for it
        });
    }
    /* Both counted from the END of the frame: from its start, a computer
       that takes longer than kValuesFastMs over a frame never began a light
       run, and one slower still went back to full between every two. */
    const auto countFromTheEnd = qScopeGuard([this, valueFrame, fast]() {
        if (!valueFrame)
            return;
        m_lastValueAt.start();
        if (fast)
            m_degradeSettle->start(kLightHoldMs);   // restarts while values keep moving
    });
    const qint64 cpuFrom = processCpuNs();
    m_liveDirty = false;                 // this frame shows the rig as it is now
    m_followersMoving = false;           // stepping sets it again for a head still travelling
    if (!m_moveClock.isValid())
        m_moveClock.start();
    stepHeads(m_moveClock.elapsed());
    m_settleFrame = false;
    m_paintedSceneRunning = activeSceneRunning();
    // The decks every beam ray is thrown against, worked out once this frame.
    m_decksValid = false;
    m_decks = decks();
    // Before the sight model and throwScene(): where a curtain is decides
    // what a ray meets -- the curtains as this view draws them.
    updateDrapePoses();
    m_sightModel = s_lineOfSightBeams ? m_doc->monitorProperties()->occlusionModel(m_drapePoses)
                                      : BeamOcclusion::ModelPtr();
    m_occluders = occluders();     // after the poses: where each curtain is now
    {
        QVector<float> poses;
        for (auto it = m_drapePoses.constBegin(); it != m_drapePoses.constEnd(); ++it)
            poses << float(it.key()) << float(it->open) << float(it->fly);
        m_drapeKey = poses.isEmpty() ? 0
                   : quint64(qHashBits(poses.constData(), size_t(poses.size()) * sizeof(float), 0xd2a9));
        buildSceneryBoxes();
    }
    m_decksValid = true;

    /* Where rays landed last frame still stands if what they land on hasn't
       changed. Rays no longer thrown (a mover that has moved on) are let go
       once they are most of what is kept. */
    const quint64 scene = throwScene();
    if (scene != m_throwScene || m_throws.size() > kKeptThrowsMax)
    {
        m_throws.clear();
        m_beamMeshes.clear();
        m_throwScene = scene;
    }
    /* A curtain moving: the kept landings are tested against it as they are
       asked for (beamThrow()); a mesh is laid again from them. */
    if (m_drapeKey != m_meshDrapeKey)
    {
        m_beamMeshes.clear();
        m_meshDrapeKey = m_drapeKey;
    }
    ++m_throwFrame;
    m_throwsUsed = 0;
    struct DecksDone
    {
        const StructureStudioView *view;
        ~DecksDone()
        {
            view->m_decksValid = false;
            if (view->m_throws.size() > 2 * view->m_throwsUsed + 4096)
            {
                for (auto it = view->m_throws.begin(); it != view->m_throws.end(); )
                    it = (it->frame == view->m_throwFrame) ? std::next(it)
                                                           : view->m_throws.erase(it);
            }
            /* Washes not asked for this frame (a bar dark, moved or gone):
               kept until there are many, so a bar that comes on again (a hit
               fired twice) doesn't work its wash out again. */
            for (auto it = view->m_washes.begin(); view->m_washes.size() > 4096 && it != view->m_washes.end(); )
                it = (it->frame == view->m_throwFrame) ? std::next(it)
                                                       : view->m_washes.erase(it);
            // Meshes of beams not drawn this frame (moved, or gone).
            for (auto it = view->m_beamMeshes.begin(); it != view->m_beamMeshes.end(); )
                it = (it->frame == view->m_throwFrame) ? std::next(it)
                                                       : view->m_beamMeshes.erase(it);
        }
    } decksDone{ this };

    m_opticsAnimating = false;          // set again by any gobo or prism turning
    QElapsedTimer frameTimer;
    if (m_liveValues)
    {
        frameTimer.start();
        takeLiveSnapshot();
    }
    else
        m_liveSnapshot.clear();
    takeShadows();
    rebuildOverlapWarnings();

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    drawGrid(p);
    drawHouseAreas(p);     // under the rig: it stands on them
    if (m_plane == Angled)
    {
        /* Every angled view, not just the whole-rig one. The editors used to
           paint their 45-degree view with the old unsorted path, which is why a
           SOLID deck showed its own far edges through itself: nothing was
           deciding which face was in front. */
        drawRigDepthSorted(p);      // structures and fixtures interleaved
    }
    else
    {
        drawStructure(p);
        drawFixtures(p);
        // Bars hung on THIS truss, drawn last so painter's-algorithm order
        // never buries a selectable, draggable bar behind a fixture icon
        // that happens to overlap it on screen. StageKind's flat view needs
        // no equivalent call: everyStructure() already lists every bar as
        // its own top-level entry there, drawn (and thus hidden behind
        // fixtures the same as any other structure) by drawStructure() above
        // -- unchanged, existing behaviour, not this report's complaint.
        if (m_kind == TrussKind)
            drawChildBars(p, m_id);
        drawRotateHandle(p);    // on top of everything it might overlap
    }
    if (m_lightMapOn)
        drawLightMap(p);  // over the rig, under the marks: read like a plot's overlay
    if (m_plane != Angled)
        drawNumberLines(p);  // on the floor, under the reference lines
    // On top, or the rig covers them and only their labels and a faint line are.
    drawStageMarks(p, stageLinesCovered() ? MarksFaint : MarksOver);
    drawHazards(p);      // the hazards' state and effect, over the rig
    drawOperatorMark(p);
    if (m_kind == StageKind && !m_shadows.isEmpty() && m_doc->mode() == Doc::Design)
        FigureShadow::drawMarks(p, m_doc, m_shadows, roomInk(QColor(255, 196, 0)),
                                [this](const QVector3D &q) { return w2s(q); });
    drawTargetPositions(p);
    drawUnsavedMarks(p);
    /* The rulers are read over the rig, so they go over it: painted before
       the geometry, a deck or truss reaching the edge covered them. */
    if (m_decorations)
    {
        drawRulers(p);
        drawCursorReadout(p);
        drawDimensions(p);   // selected fixture's own W/H, or the structure's
    }

    // Plane badge.
    if (m_decorations)
    {
    p.setPen(QColor(160, 164, 175));
    // One entry per Plane -- adding Angled to the enum without adding it here
    // read off the end of the array.
    const char *names[] = { "Top", "Front", "Side", "45°", "Back" };
    const int idx = qBound(0, int(plane()), int(sizeof(names) / sizeof(names[0])) - 1);
    p.drawText(rect().adjusted(0, 6, -8, 0), Qt::AlignTop | Qt::AlignRight,
               (m_plane == Angled) ? tr("%1 — view only").arg(names[idx])
               : m_fromBehind      ? tr("2D — %1, looking downstage").arg(names[idx])
                                   : tr("2D — %1").arg(names[idx]));
    drawOrientationLabels(p);
    }

    /* Never ask for frames faster than we can draw them.
     *
     * A fixed 25 Hz was optimistic: measured on a 134-fixture rig the angled
     * overview took 59 ms a frame, so the timer queued repaints faster than
     * they completed and the backlog showed up as the picture stuttering --
     * reported as "just sort of blinking". Culling sub-pixel LED dots brought
     * that to ~34 ms, but a bigger rig or a slower machine would put it back.
     * Re-tune from what a frame ACTUALLY costs here (smoothed, so one slow
     * frame does not lurch the rate), leaving roughly half the budget spare. */
    if (m_liveValues && m_liveTimer != nullptr && frameTimer.isValid())
    {
        /* The budget is CPU, not wall time: the render fans out over a thread
           pool, so a 60 ms frame can cost 90 ms of processor. Asked for no
           more than about 40% of one core on a running show. */
        const double cpuMs = (processCpuNs() - cpuFrom) / 1000000.0;
        /* That was 40% of ONE core whatever the machine: a frame costing
           45 ms of processor across the pool was held to 9 fps with most
           cores idle ("we have lots of CPUs .. but only using 1"). Now a
           share of the performance cores, leaving two of them free; in
           Operate, where the DMX and the programming come first, one core's
           40% as before, and no more than operateFrameRate(). */
        const bool operate = operating();
        const int share = operate ? 1 : qMax(1, SystemProbe::performanceCores() - 2);
        const double ms = qMax(frameTimer.nsecsElapsed() / 1000000.0, cpuMs * 2.0 / share);
        /* Quick to come back down, slow to go up: the burst after a GO (every
           beam landing again) used to hold the rate at 1-2 fps for seconds
           after the frames were cheap again. One frame moves it by at most
           three times where it stood. */
        m_frameMs = nextFrameEstimate(m_frameMs, ms);
        /* At the chosen rate when frames are cheap enough to allow it, slower
           when they are not -- a quarter of the interval spare, so the event
           loop still breathes between repaints. */
        const int fps = operate ? qMin(m_maxFps, operateFrameRate()) : m_maxFps;
        const int want = int(qBound(1000.0 / fps, m_frameMs * 1.25, 1000.0));
        if (qAbs(m_liveTimer->interval() - want) > 8)
            m_liveTimer->setInterval(want);
    }

    /* A turning gobo or prism has to be seen turning. With Live on the live
       tick asks for its next frame (m_opticsAnimating, liveTick()); a second
       request from here drew a frame of its own on top. Otherwise ask for
       the next frame here, no faster than frames are being drawn. */
    const bool liveTicking = m_liveValues && m_liveTimer != nullptr;
    if (m_opticsAnimating && !liveTicking)
        opticsTickLater(int(qBound(40.0, m_frameMs * 1.25, 250.0)));
}

void StructureStudioView::opticsTickLater(int ms)
{
    if (m_opticsTickPending)
        return;
    m_opticsTickPending = true;
    QTimer::singleShot(ms, this, [this]() {
        m_opticsTickPending = false;
        if (onScreen())
            update();
        /* Covered or minimised: no frame, but look again a little later --
           coming back on screen can show the frame the window already has
           rather than paint a new one. A hidden view paints when shown. */
        else if (isVisible())
            opticsTickLater(250);
    });
}

/*********************************************************************
 * Interaction (slice 1: pan/zoom + double-click a fixture)
 *********************************************************************/

void StructureStudioView::resizeEvent(QResizeEvent *)
{
    /* A resize must not throw away a zoom the operator asked for. Re-fitting on
       every resize is right while the view is still showing the whole rig, but
       once the wheel has been used, refitting silently snaps back to the
       overview -- which reads as the zoom not working at all. Deliberate view
       changes (plane, rotation, reload) clear m_zoomed and refit as before. */
    if (m_zoomed)
    {
        update();
        return;
    }
    refit();
}

void StructureStudioView::zoomAt(const QPointF &anchor, double targetScale)
{
    const double next = qBound(4.0, targetScale, 4000.0);
    if (qFuzzyCompare(next, m_scale))
        return;
    const QPointF before = screenToPlane(anchor);
    m_scale = next;
    m_originPx += anchor - (m_originPx + planeToScreenVec(before));
    m_zoomed = true;          // refit() must not stomp a deliberate zoom
    update();
}

bool StructureStudioView::event(QEvent *e)
{
    /* Trackpad pinch: macOS delivers this as a native gesture, not a wheel
       event, and a QWidget (this is one, not a QGraphicsView) is handed
       nothing at all unless it asks -- there is no fallback translation to a
       wheelEvent() to silently catch it. Left unhandled, pinch zoom on this
       view worked only by accident, whichever way the platform happened to
       be routing it that day ("pinch to zoom .. isn't working consistently").
       Same zoomAt() anchor-at-cursor math as the scroll wheel below, driven
       by the gesture's own delta instead of a fixed step, so the two can
       never disagree with each other. */
    if (e->type() == QEvent::NativeGesture)
    {
        QNativeGestureEvent *g = static_cast<QNativeGestureEvent *>(e);
        if (g->gestureType() == Qt::ZoomNativeGesture)
        {
            // QNativeGestureEvent doesn't fit qlceventpos.h's shared template --
            // Qt5 spells the QPointF accessor localPos(), not posF() like the
            // event types that header already covers.
            zoomAt(g->position(), m_scale * (1.0 + g->value()));
            return true;
        }
    }
    return QWidget::event(e);
}

void StructureStudioView::wheelEvent(QWheelEvent *e)
{
    /* This used to set m_scale and then call refit(), which RECOMPUTES m_scale
       from the widget size -- so the zoom was thrown away on the line after it
       was set and the wheel did nothing at all. Keep the new scale, and anchor
       the zoom on the CURSOR so whatever is under the pointer stays under it
       rather than drifting away while you chase it. */
    int delta = e->angleDelta().y();
    if (delta == 0)
        delta = e->angleDelta().x();
    if (delta == 0)
    {
        e->ignore();
        return;
    }

    const QPointF anchor = e->position();
    zoomAt(anchor, m_scale * ((delta > 0) ? 1.12 : 1.0 / 1.12));
    e->accept();
}

void StructureStudioView::mousePressEvent(QMouseEvent *e)
{
    m_pressPx = e->pos();
    m_dragBegun = false;
    /* Shift-drag pans -- but Shift-click on a FIXTURE adds it to the
       selection, as Shift does in the list beside it ("I can't shift select
       multiple fixtures in the display .. but CAN select them on the list"). */
    if (e->button() == Qt::MiddleButton
        || (e->button() == Qt::LeftButton && (e->modifiers() & Qt::ShiftModifier)
            && hitTestFixture(e->pos()) == Fixture::invalidId()))
    {
        m_panning = true;
        m_panLast = e->pos();
        return;
    }
    if (m_lookOnly)
    {
        // Camera only: a press on a fixture is a pick, anywhere else it swings
        // or pans the view. Nothing is selected, dragged or cleared.
        if (e->button() == Qt::LeftButton)
        {
            m_lookPick = hitTestFixture(e->pos());
            if (m_lookPick != Fixture::invalidId())
                return;
            if (m_plane == Angled)
            {
                m_orbiting = true;
                m_orbitLast = e->pos();
                setCursor(AppUtil::nativeCursorShape(Qt::SizeAllCursor, true));
            }
            else
            {
                m_panning = true;
                m_panLast = e->pos();
                setCursor(Qt::ClosedHandCursor);
            }
        }
        return;
    }
    if (e->button() == Qt::LeftButton)
    {
        // A boom's top handle (stand view): drag it to resize — only when unlocked.
        if (!m_locked && m_kind == StandKind)
        {
            foreach (const Pipe *pipe, standPipes(m_id))
            {
                if (!pipe->isVertical() || boomResizeLocked(pipe)) continue;
                if (QLineF(w2s(pipe->positionAt(pipe->length())), e->pos()).length() <= 7.0)
                {
                    m_resizeBoom = pipe->id() + 1;
                    emit editAboutToStart();
                    setCursor(Qt::SizeVerCursor);
                    return;
                }
            }
        }
        // The selected fixture's rotation knob, ahead of the fixture itself:
        // the knob often sits over the bar it turns, or over a neighbour.
        const RotateHandle rh = rotateHandle();
        if (rh.mode != RotateHandle::None && QLineF(rh.knob, e->pos()).length() <= 9.0)
        {
            m_rotate = rh;
            m_rotateLastMouse = planeAngleAround(rh.centre, e->pos());
            m_rotateTurned = 0.0;
            m_dragFid = Fixture::invalidId();
            m_dragged = false;
            setCursor(Qt::ClosedHandCursor);
            return;
        }
        m_dragFid = hitTestFixture(e->pos());   // invalidId() if empty space
        m_dragged = false;
        /* Where the fixture's centre was, on screen, at the press: a drag moves
           it by the pointer's travel, keeping the spot you grabbed under the
           pointer, rather than jumping the centre to it. */
        if (m_dragFid != Fixture::invalidId())
        {
            m_dragPressPx = e->pos();
            m_dragFidStartPx = w2s(fixtureCentre(m_dragFid));
        }

        if (m_dragFid == Fixture::invalidId())
        {
            // Nothing on this truss to click, drag, or even see, before this
            // was wired up ("not selectable at all with mouse to move it in
            // position") -- same press-to-select-and-arm-a-drag treatment as
            // a fixture, just onto m_dragBarId instead of m_dragFid.
            m_dragBarId = hitTestBar(e->pos());
            if (m_dragBarId != UINT_MAX)
            {
                setCursor((m_locked || m_plane == Angled
                           || m_doc->monitorProperties()->truss(m_dragBarId)->locked())
                              ? Qt::ArrowCursor : Qt::ClosedHandCursor);
                setBarHighlight(m_dragBarId);
                setPipeBarHighlight(Pipe::invalidId());
                setHighlight({});   // a bar and a fixture are never selected together
                emit barSelected(m_dragBarId);
                return;
            }

            // Same press-to-select-and-arm-a-drag treatment, for a crossbar
            // hung on a Pipe instead of a Truss (a stand's boom, or a boom
            // viewed directly).
            m_dragPipeBarId = hitTestPipeBar(e->pos());
            if (m_dragPipeBarId != Pipe::invalidId())
            {
                setCursor((m_locked || m_plane == Angled
                           || m_doc->monitorProperties()->pipe(m_dragPipeBarId)->locked())
                              ? Qt::ArrowCursor : Qt::ClosedHandCursor);
                setPipeBarHighlight(m_dragPipeBarId);
                setBarHighlight(UINT_MAX);
                setHighlight({});   // a bar and a fixture are never selected together
                emit pipeBarSelected(m_dragPipeBarId);
                return;
            }

            /* Neither a fixture nor a bar: the truss's own body, or genuinely
               empty space. Whatever was selected before is stale now and
               nothing was clearing it -- the highlight stayed on screen and
               the tree/inspector kept showing the old selection with no way
               to tell it was stale, which is what actually made "click the
               truss to select just the truss" read as needing "2 or 3
               clicks" (each click that also missed left the same leftover
               state, so only a click that happened to hit something NEW
               ever visibly changed anything). Clear and say so. */
            if (!m_highlight.isEmpty() || m_selectedBarId != UINT_MAX || m_selectedPipeBarId != Pipe::invalidId())
            {
                setHighlight({});
                setBarHighlight(UINT_MAX);
                setPipeBarHighlight(Pipe::invalidId());
                emit fixtureSelected(Fixture::invalidId());
                emit fixturesSelected({});
            }

            /* Empty canvas. What a plain drag SHOULD do depends on the view:
               - Angled: swing the camera. Fixture dragging is refused there
                 anyway (no honest inverse), so the gesture is free, and
                 orbiting by hand beats reaching for a spin box when you just
                 want to see behind something.
               - Flat views: PAN. Once you have zoomed in, grabbing the canvas
                 and pulling is the obvious way to get around, and it was doing
                 nothing at all -- panning was hidden behind shift-drag and the
                 middle button, which you have to be told about.
               Pressing ON a fixture still selects it either way. */
            if (m_plane == Angled)
            {
                m_orbiting = true;
                m_orbitLast = e->pos();
                setCursor(AppUtil::nativeCursorShape(Qt::SizeAllCursor, true));
            }
            else
            {
                m_panning = true;
                m_panLast = e->pos();
                setCursor(Qt::ClosedHandCursor);
            }
            return;
        }
        if (m_dragFid != Fixture::invalidId())
        {
            setBarHighlight(UINT_MAX);   // a bar and a fixture are never selected together
            setPipeBarHighlight(Pipe::invalidId());
            m_dragGroup.clear();
            m_dragGroupStart.clear();
            m_pressedSelected = false;

            /* "select all the fixtures .. and multi-select to move them
               around": Cmd-click (Ctrl elsewhere) or Shift-click adds or
               removes one, and pressing one of several selected keeps them
               all, to drag as a group. */
            if (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))
            {
                QSet<quint32> sel = m_highlight;
                if (sel.contains(m_dragFid))
                    sel.remove(m_dragFid);
                else
                    sel.insert(m_dragFid);
                const quint32 primary = sel.contains(m_dragFid) ? m_dragFid
                                      : sel.isEmpty() ? Fixture::invalidId()
                                                      : *sel.constBegin();
                QList<quint32> ids = fixturesInDrawOrder();
                for (int i = ids.size() - 1; i >= 0; --i)
                    if (!sel.contains(ids.at(i)))
                        ids.removeAt(i);
                setHighlight(ids);
                m_dragFid = Fixture::invalidId();   // a toggle, not a drag
                emit fixtureSelected(primary);
                emit fixturesSelected(ids);
                return;
            }

            if (m_highlight.size() > 1 && m_highlight.contains(m_dragFid))
            {
                m_pressedSelected = true;
                foreach (quint32 f, fixturesInDrawOrder())
                    if (m_highlight.contains(f))
                    {
                        m_dragGroup << f;
                        m_dragGroupStart.insert(f, w2s(fixtureCentre(f)));
                    }
                m_dragPressPx = e->pos();
            }
            else
                setHighlight({ m_dragFid });
            setCursor((m_locked || m_plane == Angled || fixtureMovementLocked(m_dragFid))
                          ? Qt::ArrowCursor : Qt::ClosedHandCursor);
            emit fixtureSelected(m_dragFid);   // selection always works
            emit fixturesSelected(m_dragGroup.isEmpty() ? QList<quint32>{ m_dragFid } : m_dragGroup);
        }
    }
}

void StructureStudioView::mouseMoveEvent(QMouseEvent *e)
{
    m_cursorPx = e->pos();   // live ruler readout
    if (e->buttons() != Qt::NoButton)
        rigMayHaveMoved();   // a drag here moves things: see it at once
    m_hasCursor = true;
    if (m_orbiting)
    {
        const QPointF d = e->pos() - m_orbitLast;
        m_orbitLast = e->pos();
        // The SCENE follows the hand, not the camera: drag right and the rig
        // turns to the right, drag down and you drop toward its level.
        setAngledView(m_azimuthDeg - d.x() * 0.4, m_elevationDeg + d.y() * 0.4);
        return;
    }
    if (m_panning)
    {
        m_originPx += e->pos() - m_panLast;
        m_panLast = e->pos();
        // Same reason as the wheel: having deliberately moved the view, a later
        // refit must not silently recentre it.
        m_zoomed = true;
        update();
        return;
    }
    if (m_resizeBoom != 0)
    {
        if (Pipe *b = m_doc->monitorProperties()->pipe(m_resizeBoom - 1))
        {
            const QPointF ab = screenToPlane(e->pos());
            b->setLength(float(qMax(0.1, ab.y() - double(b->baseZ()))));  // top follows cursor height
        }
        update();
        return;
    }
    if (m_rotate.mode != RotateHandle::None)
    {
        if (rotateDragTo(e->pos(), !(e->modifiers() & Qt::AltModifier)))
            m_dragged = true;
        return;
    }
    if (e->buttons() == Qt::NoButton)
    {
        // Hovering: say the knob can be grabbed.
        const RotateHandle rh = rotateHandle();
        const bool over = rh.mode != RotateHandle::None
                          && QLineF(rh.knob, e->pos()).length() <= 9.0;
        if (over != m_hoverKnob)
        {
            m_hoverKnob = over;
            setCursor(over ? Qt::OpenHandCursor : Qt::ArrowCursor);
        }
    }
    /* A click's slip of a pixel or two (a double-click's, most of all) is not
       a drag: nothing moves until the pointer has gone the drag distance. */
    if ((m_dragFid != Fixture::invalidId() || m_dragBarId != UINT_MAX
         || m_dragPipeBarId != Pipe::invalidId()) && !m_dragBegun)
    {
        if ((e->pos() - m_pressPx).manhattanLength() < QApplication::startDragDistance())
        {
            update();
            return;
        }
        m_dragBegun = true;
    }
    if (m_dragFid != Fixture::invalidId() && !m_locked && !m_dragGroup.isEmpty())
    {
        // Together: each one keeps its offset from the pointer. One that is
        // locked (or on a locked structure) stays; the rest still go.
        const QPointF delta = QPointF(e->pos()) - m_dragPressPx;
        bool any = false;
        foreach (quint32 f, m_dragGroup)
        {
            if (fixtureMovementLocked(f))
                continue;
            if (!m_dragged && !any)
                emit editAboutToStart();   // one snapshot for the whole group
            if (dragFixtureTo(f, m_dragGroupStart.value(f) + delta))
                any = true;
        }
        if (any)
            m_dragged = true;
    }
    else if (m_dragFid != Fixture::invalidId() && !m_locked && !fixtureMovementLocked(m_dragFid))
    {
        if (!m_dragged)
            emit editAboutToStart();   // snapshot for undo before the first change
        if (dragFixtureTo(m_dragFid, m_dragFidStartPx + (QPointF(e->pos()) - m_dragPressPx)))
            m_dragged = true;
    }
    else if (m_dragBarId != UINT_MAX && !m_locked)
    {
        if (!m_dragged)
            emit editAboutToStart();
        if (dragBarTo(m_dragBarId, e->pos()))
            m_dragged = true;
    }
    else if (m_dragPipeBarId != Pipe::invalidId() && !m_locked)
    {
        if (!m_dragged)
            emit editAboutToStart();
        if (dragPipeBarTo(m_dragPipeBarId, e->pos()))
            m_dragged = true;
    }
    if (e->buttons() == Qt::NoButton)
    {
        /* In Operate the pointer gets no more frames than the show does
           (operateFrameRate()): a mouse resting on a moving rig asked for
           one per move, sixty a second. */
        const int gap = 1000 / operateFrameRate();
        if (operating() && m_lastFrameAt.isValid() && m_lastFrameAt.elapsed() < gap)
        {
            if (!m_hoverTickPending)
            {
                m_hoverTickPending = true;
                QTimer::singleShot(int(gap - m_lastFrameAt.elapsed()), this, [this]() {
                    m_hoverTickPending = false;
                    update();
                });
            }
            return;
        }
    }
    update();   // keep the ruler crosshair/readout live on hover
}

void StructureStudioView::keyPressEvent(QKeyEvent *ev)
{
    ProgrammerController *pc = m_doc->programmer();
    if (m_kind == StageKind && pc != nullptr && !operating() && !pc->markedSelection().isEmpty()
        && (pc->focusSession() == nullptr || !pc->focusSession()->isActive()))
    {
        if (ev->key() == Qt::Key_Escape && ev->modifiers() == Qt::NoModifier)
        {
            pc->clearProgrammerSelection();
            ev->accept();
            return;
        }
        if (ShowTreeView *tree = ShowTreeView::instance(); tree != nullptr && tree->takeLetter(ev))
        {
            ev->accept();
            return;
        }
    }
    QWidget::keyPressEvent(ev);
}

void StructureStudioView::leaveEvent(QEvent *)
{
    m_hasCursor = false;
    m_hoverKnob = false;
    update();
}

void StructureStudioView::mouseReleaseEvent(QMouseEvent *e)
{
    rigMayHaveMoved();
    if (m_lookOnly)
    {
        const quint32 pick = m_lookPick;
        m_lookPick = UINT_MAX;
        m_orbiting = m_panning = false;
        setCursor(Qt::ArrowCursor);
        if (pick != Fixture::invalidId() && pick != UINT_MAX && hitTestFixture(e->pos()) == pick)
            emit fixturePicked(pick);
        return;
    }
    if (m_orbiting)
    {
        m_orbiting = false;
        setCursor(Qt::ArrowCursor);
        return;
    }
    if (m_panning)
    {
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        return;
    }
    if (m_rotate.mode != RotateHandle::None)
    {
        const quint32 fid = m_rotate.fid;
        m_rotate = RotateHandle();
        setCursor(m_hoverKnob ? Qt::OpenHandCursor : Qt::ArrowCursor);
        if (m_dragged)
        {
            m_dragged = false;
            m_doc->setModified();
            emit fixtureMoved(fid);      // the plot and the tree follow
            emit fixtureSelected(fid);   // the inspector's Angle / Tilt too
        }
        update();
        return;
    }
    if (m_resizeBoom != 0)
    {
        m_resizeBoom = 0;
        setCursor(Qt::ArrowCursor);
        m_doc->setModified();
        emit structureChanged();   // refresh the 2D map's boom + fixtures
        reload();
        return;
    }
    if (m_dragFid != Fixture::invalidId())
    {
        setCursor(Qt::ArrowCursor);
        if (m_dragged)
        {
            m_doc->setModified();
            if (m_dragGroup.isEmpty())
                emit fixtureMoved(m_dragFid);
            else
            {
                foreach (quint32 f, m_dragGroup)
                    emit fixtureMoved(f);
                emit fixturesMoved(m_dragGroup);
            }
        }
        else if (m_pressedSelected)
        {
            // Clicked, not dragged, one of several: just that one now.
            setHighlight({ m_dragFid });
            emit fixtureSelected(m_dragFid);
            emit fixturesSelected({ m_dragFid });
        }
        m_dragFid = Fixture::invalidId();
        m_dragGroup.clear();
        m_dragGroupStart.clear();
        m_pressedSelected = false;
        m_dragged = false;
    }
    else if (m_dragBarId != UINT_MAX)
    {
        setCursor(Qt::ArrowCursor);
        if (m_dragged)
        {
            m_doc->setModified();
            emit barMoved(m_dragBarId);
        }
        m_dragBarId = UINT_MAX;
        m_dragged = false;
    }
    else if (m_dragPipeBarId != Pipe::invalidId())
    {
        setCursor(Qt::ArrowCursor);
        if (m_dragged)
        {
            m_doc->setModified();
            emit pipeBarMoved(m_dragPipeBarId);
        }
        m_dragPipeBarId = Pipe::invalidId();
        m_dragged = false;
    }
}

bool StructureStudioView::onRuler(const QPointF &px) const
{
    // drawRulers()'s bands: the width ruler along the bottom, the height
    // ruler down the left in the elevations. None at an angle.
    if (m_plane == Angled)
        return false;
    return px.y() >= height() - 22.0 || (m_plane != Top && px.x() < 34.0);
}

QPainterPath StructureStudioView::fixtureDrawnShape(quint32 fid, double *nearestDepth) const
{
    /* The silhouette drawOneFixture() fills for this fixture, in screen
       pixels: the same rectangles, paths and hulls, worked out the same way.
       Every pick tests this, so what you click is what you see -- the old
       per-kind guesses each disagreed with the drawing somewhere (a lantern
       picked along a 0.3 m line round a 10 px icon, a mover by one box
       round a row of units, a thick bar only near its centre line). */
    MonitorProperties *props = m_doc->monitorProperties();
    const FixtureRigProps rp = props->fixtureRigProps(fid);
    Fixture *fx = m_doc->fixture(fid);
    const FixtureVisualTraits traits = classifyFixture(fx);
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);

    if (nearestDepth != nullptr)
        *nearestDepth = -1e30;
    auto hullOfBox = [&]() {
        QVector3D corner[8];
        fixtureBoxCorners(fid, traits, corner);
        QVector<HullPt> pts;
        for (int k = 0; k < 8; ++k)
        {
            pts << HullPt{ w2s(corner[k]), 0.0 };
            if (nearestDepth != nullptr)
                *nearestDepth = qMax(*nearestDepth, viewDepth(corner[k]));
        }
        QPolygonF hull;
        foreach (const HullPt &hp, convexHullWith(pts))
            hull << hp.p;
        return hull;
    };

    if (m_plane == Angled && traits.kind == FixtureSilhouette::Mover)
    {
        /* drawMoverSolid()'s own parts, each a box: base, two arms, and the
           head turned to where it aims -- the same sizes and frame. */
        QVector3D L, N, H;
        fixtureFrame(rp, L, N, H);
        H = fixtureBodyUp(rp);
        const QVector3D depth = QVector3D::crossProduct(L, H);
        if (depth.length() > 1e-4f)
            N = depth.normalized();
        const int units = qMax(1, traits.headCount);
        const double wTot = (traits.physW > 0.0f) ? double(traits.physW) : 0.3;
        const double h = (traits.physH > 0.0f) ? double(traits.physH) : wTot * 0.6;
        const double d = (traits.physD > 0.0f) ? double(traits.physD) : h;
        const double slice = wTot / units;
        const bool seats = (rp.onTower() || rp.onDeck() || rp.onRiser())
                           && rp.placement != FixtureRigProps::Inside;
        const QVector3D seated = fixtureCentre(fid) + H * float(seats ? h * 0.5 : 0.0);
        auto addBox = [&](const QVector3D &mid, double hw, double hh, double hd,
                          const QVector3D &ax, const QVector3D &up, const QVector3D &no) {
            QVector<HullPt> pts;
            for (int k = 0; k < 8; ++k)
            {
                const QVector3D q = mid + ax * float((k & 1) ? hw : -hw) + up * float((k & 2) ? hh : -hh)
                                    + no * float((k & 4) ? hd : -hd);
                pts << HullPt{ w2s(q), 0.0 };
                if (nearestDepth != nullptr)
                    *nearestDepth = qMax(*nearestDepth, viewDepth(q));
            }
            QPolygonF hull;
            foreach (const HullPt &hp, convexHullWith(pts))
                hull << hp.p;
            if (hull.size() >= 3)
                path.addPolygon(hull);
        };
        for (int u = 0; u < units; ++u)
        {
            const QVector3D uc = seated + L * float((u - (units - 1) * 0.5) * slice);
            addBox(uc - H * float(h * 0.34), slice * 0.46, h * 0.16, d * 0.5, L, H, N);
            const QVector3D armMid = uc - H * float(h * 0.02);
            addBox(armMid + L * float(slice * 0.36), slice * 0.10, h * 0.30, d * 0.22, L, H, N);
            addBox(armMid - L * float(slice * 0.36), slice * 0.10, h * 0.30, d * 0.22, L, H, N);
            QVector3D headMid = uc + H * float(h * 0.10);
            const QVector3D aim = moverAim(fid, u);
            if (!aim.isNull())
            {
                const QVector3D beam = aim.normalized();
                QVector3D side = QVector3D::crossProduct(QVector3D(0, 0, 1), beam);
                if (side.length() < 1e-3f)
                    side = L;
                side.normalize();
                const QVector3D up = QVector3D::crossProduct(beam, side).normalized();
                headMid += beam * float(h * 0.12);
                addBox(headMid, slice * 0.26, h * 0.26, d * 0.26, side, beam, up);
            }
            else
                addBox(headMid, slice * 0.26, h * 0.22, d * 0.30, L, H, N);
        }
        return path;
    }
    if (m_plane == Angled)
    {
        // Every other kind is a solid in its own box there (drawOneFixture()).
        const QPolygonF hull = hullOfBox();
        if (hull.size() >= 3)
            path.addPolygon(hull);
        return path;
    }

    if (rp.towerId != Tower::invalidId() && (m_plane == Front || m_plane == Side))
    {
        path.addRect(towerFixtureBodyRect(fid));
        return path;
    }

    const QPointF c = w2s(fixtureCentre(fid));
    const QPointF a = w2s(fixtureEndA(fid));
    const QPointF b = w2s(fixtureEndB(fid));
    if (traits.kind == FixtureSilhouette::Mover)
    {
        const double baseR = moverBaseRadius(traits);
        const int units = qMax(1, traits.headCount);
        if (m_plane == Top)
        {
            const QPointF dir = b - a;
            const double dlen = qSqrt(dir.x() * dir.x() + dir.y() * dir.y());
            const QPointF unit = (dlen > 1e-6) ? dir / dlen : QPointF(1, 0);
            for (int u = 0; u < units; ++u)
            {
                const QPointF hc = c + unit * ((u - (units - 1) * 0.5) * baseR * 2.0);
                path.addRect(QRectF(hc.x() - baseR, hc.y() - baseR, baseR * 2, baseR * 2));
            }
        }
        else
        {
            const double halfW = moverWidthPx(traits) * 0.5;
            const double totalH = baseR * 3.2;
            path.addPath(moverElevationPath(QRectF(c.x() - halfW, c.y() - totalH * 0.5, halfW * 2, totalH),
                                            rp.mountingType == Truss::TopHung, units));
        }
    }
    else if (traits.kind == FixtureSilhouette::Lantern)
    {
        const bool practical = traits.look == Fixture::LanternLook;
        const double wPx = (traits.physW > 0.0f) ? qMax(8.0, double(traits.physW) * m_scale) : 10.0;
        const double hPx = (traits.physH > 0.0f) ? qMax(10.0, double(traits.physH) * m_scale)
                         : (practical && m_plane == Top) ? wPx : wPx * 1.5;
        const QRectF r(c.x() - wPx * 0.5, c.y() - hPx * 0.5, wPx, hPx);
        path.addRect(r);
        if (practical)
        {
            const bool side = m_plane != Top;
            const QRectF lensIn = stageLookLensRect(Fixture::LanternLook, QRectF(0, 0, 1, 1), side);
            const double ow = wPx / lensIn.width(), oh = hPx / lensIn.height();
            path.addPath(stageLookBodyPath(Fixture::LanternLook,
                                           QRectF(r.left() - lensIn.left() * ow, r.top() - lensIn.top() * oh, ow, oh),
                                           side));
        }
    }
    else if (traits.kind == FixtureSilhouette::Par)
    {
        const QRectF r = parBodyRect(traits, c);
        if (traits.look != Fixture::AutoLook)
            path.addPath(stageLookBodyPath(traits.look, r, m_plane != Top));
        else
            path.addRect(r);
    }
    else if (traits.kind == FixtureSilhouette::Bar)
    {
        const QPolygonF hull = hullOfBox();
        if (hull.size() >= 3)
            path.addPolygon(hull);
        else
        {
            QPointF wPx, hPx; QRectF boxPx;
            fixtureBoxPx(fid, traits, wPx, hPx, boxPx);
            path.addRect(boxPx);
        }
    }
    else
    {
        // The generic bar: a 3-4 px round-capped line with its head dots.
        QPainterPath line;
        line.moveTo(a);
        line.lineTo(b);
        QPainterPathStroker stroke;
        stroke.setWidth(6.0);
        stroke.setCapStyle(Qt::RoundCap);
        path.addPath(stroke.createStroke(line));
    }
    return path;
}

quint32 StructureStudioView::hitTestFixture(const QPointF &px) const
{
    /* On what is drawn (fixtureDrawnShape()), or within a few pixels of it:
       the nearest wins, and of two equally near the one drawn on top.
     *
       NOT 0 for nothing: QLC+ hands the FIRST fixture in a workspace id 0
       (Doc's m_latestFixtureId starts there), so a 0 sentinel made fixture 0
       indistinguishable from empty space -- it could never be selected,
       dragged, double-clicked or right-clicked in this editor. The real
       "no fixture" marker is Fixture::invalidId(). */
    static const double kGrab = 5.0;    // px of slack round a shape
    quint32 best = Fixture::invalidId();
    // The rulers paint over the rig (paintEvent()): a click on one is not on
    // what is under it.
    if (onRuler(px))
        return best;
    double bestD = kGrab + 1.0;
    double bestDepth = -1e30;
    // At an angle the nearest to the eye wins, and nothing hidden behind
    // something solid is picked through it (the frame's depth buffer).
    const double zAt = (m_plane == Angled) ? pickDepth(QPoint(qFloor(px.x()), qFloor(px.y()))) : -1e30;
    foreach (quint32 fid, fixturesInDrawOrder())
    {
        double nearest = -1e30;
        const QPainterPath shape = fixtureDrawnShape(fid, &nearest);
        if (shape.isEmpty())
            continue;
        double d = -1.0;
        if (shape.contains(px))
            d = 0.0;
        else
        {
            for (double m = 1.0; m <= kGrab; m += 1.0)
                if (shape.intersects(QRectF(px.x() - m, px.y() - m, 2 * m, 2 * m)))
                {
                    d = m;
                    break;
                }
        }
        if (d < 0.0)
            continue;
        double depth = 0.0;
        if (m_plane == Angled)
        {
            const FixtureVisualTraits traits = classifyFixture(m_doc->fixture(fid));
            QVector3D corner[8];
            fixtureBoxCorners(fid, traits, corner);
            const double size = (corner[6] - corner[0]).length();
            /* A unit rigged in or on a step is drawn lifted past the step's
               near face (drawOneFixture()'s depthBias), so it is seen, and
               picked, through it. */
            const FixtureRigProps rp = m_doc->monitorProperties()->fixtureRigProps(fid);
            const bool liftedOut = rp.onRiser() || (rp.onDeck() && rp.placement == FixtureRigProps::Inside);
            if (!liftedOut && zAt > -1e29 && zAt > nearest + 0.02 + 0.05 * size)
                continue;                 // something solid is nearer, here
            depth = nearest;
        }
        // <=, walking back to front: of two equally close, the one on top wins.
        if (d < bestD || (d == bestD && depth >= bestDepth))
        {
            bestD = d;
            bestDepth = depth;
            best = fid;
        }
    }
    return best;
}

quint32 StructureStudioView::hitTestBar(const QPointF &px) const
{
    if (m_kind != TrussKind)
        return UINT_MAX;                 // == Truss::invalidId(); only a truss has bars
    MonitorProperties *props = m_doc->monitorProperties();
    quint32 best = UINT_MAX; double bestD = 1e9;
    foreach (Truss *bar, props->trusses())
    {
        if (bar == nullptr || bar->parentTrussId() != m_id)
            continue;
        // Same point-to-segment test as hitTestFixture()'s Bar/Generic case:
        // nearest point on the drawn run, not just its centre or an endpoint.
        const QPointF a = w2s(bar->origin());
        const QPointF b = w2s(bar->positionAt(bar->length()));
        const QPointF ab = b - a;
        const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
        double t = (len2 > 1e-6) ? ((px.x() - a.x()) * ab.x() + (px.y() - a.y()) * ab.y()) / len2 : 0.0;
        t = qBound(0.0, t, 1.0);
        const double d = QLineF(a + ab * t, px).length();
        /* The acceptance radius has to match how WIDE this bar actually
           draws (drawOneStructure()'s TrussKind flat-view branch, same
           wpx formula) -- a flat ~9 px missed almost every click inside a
           bar's own drawn rectangle whenever it rendered wider than that
           (any real truss profile at a normal zoom), which is exactly what
           made it look undraggable ("I canNOT move it along the truss").
           A point-to-CENTRELINE distance still has to clear half that width
           to land inside the rectangle at all. */
        const double halfWidthPx = qMax(6.0, double(bar->width()) * m_scale) / 2.0 + 3.0;
        if (d <= halfWidthPx && d < bestD) { bestD = d; best = bar->id(); }
    }
    return best;
}

quint32 StructureStudioView::hitTestPipeBar(const QPointF &px) const
{
    if (m_kind != StandKind && m_kind != PipeKind)
        return Pipe::invalidId();
    MonitorProperties *props = m_doc->monitorProperties();
    quint32 best = Pipe::invalidId(); double bestD = 1e9;
    foreach (Pipe *bar, props->pipes())
    {
        if (bar == nullptr || !bar->isBarOnPipe())
            continue;
        // Only crossbars belonging to what THIS editor is showing: a
        // stand's own booms (standPipes() already includes their
        // crossbars), or, if opened directly on a boom, that boom's own.
        bool belongsHere = false;
        if (m_kind == StandKind)
            belongsHere = standPipes(m_id).contains(bar);
        else
            belongsHere = (bar->parentPipeId() == m_id);
        if (!belongsHere)
            continue;

        // Same point-to-segment test as hitTestBar().
        const QPointF a = w2s(bar->positionAt(0.0f));
        const QPointF b = w2s(bar->positionAt(bar->length()));
        const QPointF ab = b - a;
        const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
        double t = (len2 > 1e-6) ? ((px.x() - a.x()) * ab.x() + (px.y() - a.y()) * ab.y()) / len2 : 0.0;
        t = qBound(0.0, t, 1.0);
        const double d = QLineF(a + ab * t, px).length();
        // Same acceptance-radius reasoning as hitTestBar(), using the pipe's
        // own physical diameter instead of a truss's width.
        const double halfWidthPx = qMax(6.0, double(bar->diameter()) * m_scale) / 2.0 + 3.0;
        if (d <= halfWidthPx && d < bestD) { bestD = d; best = bar->id(); }
    }
    return best;
}

quint32 StructureStudioView::hitTestHanger(const QPointF &px) const
{
    MonitorProperties *props = m_doc->monitorProperties();
    quint32 best = UINT_MAX;
    double bestD = 8.0;                       // px: a hanger is drawn thin
    auto segment = [&](const QVector3D &a3, const QVector3D &b3) {
        const QPointF a = w2s(a3), b = w2s(b3), ab = b - a;
        const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
        double t = (len2 > 1e-6) ? ((px.x() - a.x()) * ab.x() + (px.y() - a.y()) * ab.y()) / len2 : 0.0;
        t = qBound(0.0, t, 1.0);
        return QLineF(a + ab * t, px).length();
    };
    foreach (const Hanger *h, props->hangers())
    {
        const bool shown = m_kind == StageKind
            || (m_kind == TrussKind && h->parentKind() == Hanger::OnTruss && h->parentId() == m_id)
            || (m_kind == TowerKind && h->parentKind() == Hanger::OnTower && h->parentId() == m_id);
        if (!shown)
            continue;
        const double d = qMin(qMin(segment(h->fastened() + QVector3D(0, 0, 0.05f),
                                           h->fastened() - QVector3D(0, 0, 0.05f)),
                                   segment(h->fastened(), h->armEnd())),
                              segment(h->armEnd(), h->hook()));
        if (d < bestD) { bestD = d; best = h->id(); }
    }
    return best;
}

void StructureStudioView::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (m_hazards != nullptr)
        m_hazards->setActive(true);
    m_lanternPixels->setActive(true);   // ask devices what they show, while seen
}

void StructureStudioView::hideEvent(QHideEvent *e)
{
    if (m_hazards != nullptr)
        m_hazards->setActive(false);       // nothing polled or drawn while hidden
    m_lanternPixels->setActive(false);
    QWidget::hideEvent(e);
}

void StructureStudioView::mouseDoubleClickEvent(QMouseEvent *e)
{
    const quint32 fid = hitTestFixture(e->pos());
    if (fid != Fixture::invalidId())
    {
        emit fixtureActivated(fid);
        return;
    }
    // Its bracket, arm or chain: the hanger itself (the lantern on it is the fixture).
    const quint32 hangerId = hitTestHanger(e->pos());
    if (hangerId != UINT_MAX)
    {
        emit hangerActivated(hangerId);
        return;
    }
    const quint32 barId = hitTestBar(e->pos());
    if (barId != UINT_MAX)
    {
        emit barActivated(barId);
        return;
    }
    const quint32 pipeBarId = hitTestPipeBar(e->pos());
    if (pipeBarId != Pipe::invalidId())
        emit pipeBarActivated(pipeBarId);
}

float StructureStudioView::offsetAlongTrussAt(quint32 trussId, const QPoint &viewPos) const
{
    Truss *t = m_doc->monitorProperties()->truss(trussId);
    if (t == nullptr)
        return -1.0f;
    const QPointF a = w2s(t->origin());
    const QPointF b = w2s(t->positionAt(t->length()));
    const QPointF ab = b - a;
    const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
    if (len2 < 16.0)                       // under 4 px long: end-on
        return -1.0f;
    const QPointF ap = QPointF(viewPos) - a;
    const double u = qBound(0.0, (ap.x() * ab.x() + ap.y() * ab.y()) / len2, 1.0);
    return float(u) * t->length();
}

void StructureStudioView::contextMenuEvent(QContextMenuEvent *e)
{
    emit canvasContextMenu(e->globalPos(), hitTestFixture(e->pos()));
}

void StructureStudioView::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasFormat(QStringLiteral("application/x-qlc-fid")))
        e->acceptProposedAction();
}

void StructureStudioView::dropEvent(QDropEvent *e)
{
    const QByteArray b = e->mimeData()->data(QStringLiteral("application/x-qlc-fid"));
    if (b.isEmpty()) return;
    QDataStream s(b);
    QList<quint32> fids;
    while (!s.atEnd()) { quint32 fid; s >> fid; if (fid) fids << fid; }
    if (fids.isEmpty()) return;
    e->acceptProposedAction();
    emit fixturesDropped(fids, qlcEventPosF(e));
}

void StructureStudioView::drawLanternSolid(QPainter &p, const QVector3D corner[8],
                                           const QColor &cage, const QColor &live,
                                           double level, double depthBias,
                                           const QVector<QVector3D> &ledPts,
                                           const QVector<QColor> &ledCols,
                                           const QString &tag, bool clearGlass) const
{
    /* Corners k and k+4 are the two ends of one vertical edge of the body
       (fixtureBoxCorners(): k+4 is +H). Which end is UP depends on the frame,
       so the caps are taken by height, not by index. */
    auto lerp = [](const QVector3D &a, const QVector3D &b, float t) { return a + (b - a) * t; };
    auto capCorners = [&](float t0, float t1, QVector3D out[8]) {
        for (int k = 0; k < 4; ++k)
        {
            out[k]     = lerp(corner[k], corner[k + 4], t0);
            out[k + 4] = lerp(corner[k], corner[k + 4], t1);
        }
    };
    QVector3D capA[8], capB[8];
    capCorners(0.0f, 0.12f, capA);          // one end
    capCorners(0.88f, 1.0f, capB);          // the other
    drawSolidBox(p, capA, cage, cage.darker(140), 255, true, depthBias);
    drawSolidBox(p, capB, cage, cage.darker(140), 255, true, depthBias);

    // Four posts between the caps, a little in from the corners.
    QVector3D centre;
    for (int i = 0; i < 8; ++i)
        centre += corner[i];
    centre /= 8.0f;
    for (int k = 0; k < 4; ++k)
    {
        const QVector3D a = lerp(lerp(corner[k], corner[k + 4], 0.12f), centre, 0.12f);
        const QVector3D b = lerp(lerp(corner[k], corner[k + 4], 0.88f), centre, 0.12f);
        emitLine(w2s(a), w2s(b), viewDepth(a) + depthBias, viewDepth(b) + depthBias,
                 cage.darker(120), 1.6, p);
    }

    /* Diffusing glass: each side pane glows in what lights it -- the LEDs
       nearest it count most, so an effect still runs round the lantern, but
       as a blur rather than as points. Dark, it is frosted. */
    if (!clearGlass)
    {
        QVector3D glass[8];
        capCorners(0.12f, 0.88f, glass);
        /* Each pane in patches, two across and three up, each lit by the
           LEDs nearest it: a block of colour running round the lantern shows
           as a soft patch moving across the glass. */
        auto glow = [&](const QVector3D &at) {
            double r = 0.0, g = 0.0, b = 0.0, wsum = 0.0;
            if (level > 0.0 && !ledPts.isEmpty())
            {
                for (int i = 0; i < ledPts.size() && i < ledCols.size(); ++i)
                {
                    const double d2 = double((ledPts.at(i) - at).lengthSquared());
                    const double wt = 1.0 / (0.0004 + d2 * d2);
                    r += ledCols.at(i).redF() * wt; g += ledCols.at(i).greenF() * wt;
                    b += ledCols.at(i).blueF() * wt; wsum += wt;
                }
                if (wsum > 0.0) { r /= wsum; g /= wsum; b /= wsum; }
            }
            else if (level > 0.0)
            {
                r = live.redF() * level; g = live.greenF() * level; b = live.blueF() * level;
            }
            const double peak = qMax(r, qMax(g, b));
            QColor pane(200, 196, 188, 60);                 // frosted, unlit
            if (peak > 0.004)
            {
                pane = QColor::fromRgbF(float(r / peak), float(g / peak), float(b / peak));
                pane.setAlpha(qBound(60, int(60 + 150 * peak), 210));
            }
            return pane;
        };
        const int across = 2, up = 3;
        for (int k = 0; k < 4; ++k)
        {
            const int k1 = (k + 1) % 4;
            const QVector3D b0 = glass[k], b1 = glass[k1], t0 = glass[k + 4], t1 = glass[k1 + 4];
            auto at = [&](double u, double v) {
                const QVector3D lo = b0 + (b1 - b0) * float(u), hi = t0 + (t1 - t0) * float(u);
                return lo + (hi - lo) * float(v);
            };
            for (int iu = 0; iu < across; ++iu)
                for (int iv = 0; iv < up; ++iv)
                {
                    const double u0 = double(iu) / across, u1 = double(iu + 1) / across;
                    const double v0 = double(iv) / up, v1 = double(iv + 1) / up;
                    const QVector3D quad[4] = { at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1) };
                    const QVector3D fc = at((u0 + u1) / 2, (v0 + v1) / 2);
                    QPolygonF poly;
                    QVector<double> zs;
                    for (const QVector3D &v : quad)
                    {
                        poly << w2s(v);
                        zs << viewDepth(v) + depthBias + 1e-4;
                    }
                    emitPoly(poly, viewDepth(fc) + depthBias + 1e-4, glow(fc), QColor(), 0.0, p, zs);
                }
        }
    }

    /* The core: the LEDs clustered in the middle, seen through the glass --
       bright in its own colour when lit, dull glass when not. Sized from the
       body, never smaller than a few pixels so a lit lantern reads at
       whole-rig zoom. */
    const double bodyPx = QLineF(w2s(corner[0]), w2s(corner[1])).length();
    const double r = qMax(2.5, bodyPx * 0.28);
    const QPointF c = w2s(centre);
    const double z = viewDepth(centre) + depthBias + 2e-4;

    /* Its LEDs, where it is built of them: each its own small light, in its
       own colour -- an effect running along the string shows as it runs. Dark,
       they are beads on the wire; the glass round them stays faint. The glow
       in the haze is what they add up to. */
    if (!ledPts.isEmpty())
    {
        const double ledR = qMax(1.2, bodyPx * 0.045);
        double sr = 0.0, sg = 0.0, sb = 0.0;
        for (int i = 0; i < ledPts.size(); ++i)
        {
            const QColor lc = (level > 0.0 && i < ledCols.size()) ? ledCols.at(i) : QColor(Qt::black);
            const double peak = qMax(lc.redF(), qMax(lc.greenF(), lc.blueF()));
            sr += lc.redF(); sg += lc.greenF(); sb += lc.blueF();
            QColor bead(96, 90, 80);
            if (peak > 0.004)
            {
                // Its own hue at full: lifting it toward white read red as pink.
                bead = QColor::fromRgbF(float(lc.redF() / peak), float(lc.greenF() / peak),
                                        float(lc.blueF() / peak));
                const double a = qBound(0.25, peak * 1.6, 1.0);
                bead.setRgbF(float(96 / 255.0 * (1 - a) + bead.redF() * a),
                             float(90 / 255.0 * (1 - a) + bead.greenF() * a),
                             float(80 / 255.0 * (1 - a) + bead.blueF() * a));
            }
            if (!clearGlass)
                bead.setAlpha(peak > 0.004 ? 150 : 70);    // a blur behind the glass
            emitDot(w2s(ledPts.at(i)), viewDepth(ledPts.at(i)) + depthBias + 3e-4,
                    clearGlass ? ledR : ledR * 1.5, bead, p);
        }
        const int n = ledPts.size();
        const QColor avg = QColor::fromRgbF(float(qMin(1.0, sr / n)), float(qMin(1.0, sg / n)),
                                            float(qMin(1.0, sb / n)));
        const double avgPeak = qMax(avg.redF(), qMax(avg.greenF(), avg.blueF()));
        if (avgPeak > 0.004 && m_haze > 0.0)
        {
            const QColor core = QColor::fromRgbF(float(avg.redF() / avgPeak), float(avg.greenF() / avgPeak),
                                                 float(avg.blueF() / avgPeak)).lighter(int(100 + 60 * avgPeak));
            for (int ring = 0; ring < 2; ++ring)
            {
                const double rr = r * (ring == 0 ? 1.9 : 3.4);
                QPolygonF disc;
                QVector<double> zs;
                for (int i = 0; i < 24; ++i)
                {
                    const double a = 2.0 * M_PI * i / 24.0;
                    disc << QPointF(c.x() + rr * qCos(a), c.y() + rr * qSin(a));
                    zs << z;
                }
                QColor halo = core;
                halo.setAlpha(qBound(0, int((ring == 0 ? 90.0 : 40.0) * avgPeak * qMin(1.5, m_haze)), 200));
                emitLight(disc, z, halo, p, zs);
            }
        }
        if (!tag.isEmpty())
            emitLabel(QPointF(c.x() + r + 4, c.y() + r + 10), z, tag, roomInk(QColor(230, 200, 120)), p);
        return;
    }

    if (level <= 0.0)
    {
        QPolygonF glass;
        for (int i = 0; i < 16; ++i)
            glass << QPointF(c.x() + r * qCos(2.0 * M_PI * i / 16.0), c.y() + r * qSin(2.0 * M_PI * i / 16.0));
        emitPoly(glass, z, QColor(120, 112, 96, 140), QColor(), 0.0, p);
        return;
    }
    QColor core = live;
    const double cmax = qMax(core.redF(), qMax(core.greenF(), core.blueF()));
    if (cmax > 0.0)
        core = QColor::fromRgbF(float(core.redF() / cmax), float(core.greenF() / cmax),
                                float(core.blueF() / cmax));
    core = core.lighter(int(100 + 60 * level));
    QPolygonF disc;
    for (int i = 0; i < 16; ++i)
        disc << QPointF(c.x() + r * qCos(2.0 * M_PI * i / 16.0), c.y() + r * qSin(2.0 * M_PI * i / 16.0));
    emitPoly(disc, z, core, QColor(), 0.0, p);

    // A halo in the haze around it: light, so it adds up and never covers.
    if (m_haze > 0.0)
    {
        for (int ring = 0; ring < 2; ++ring)
        {
            const double rr = r * (ring == 0 ? 1.9 : 3.4);
            QPolygonF disc;
            QVector<double> zs;
            for (int i = 0; i < 24; ++i)
            {
                const double a = 2.0 * M_PI * i / 24.0;
                disc << QPointF(c.x() + rr * qCos(a), c.y() + rr * qSin(a));
                zs << z;
            }
            QColor halo = core;
            halo.setAlpha(qBound(0, int((ring == 0 ? 90.0 : 40.0) * level * qMin(1.5, m_haze)), 200));
            emitLight(disc, z, halo, p, zs);
        }
    }
    if (!tag.isEmpty())
        emitLabel(QPointF(c.x() + r + 4, c.y() + r + 10), z, tag, roomInk(QColor(230, 200, 120)), p);
}


/*****************************************************************************
 * Hazards
 *****************************************************************************/

bool StructureStudioView::hazardDrawnHere(quint32 fid) const
{
    if (m_kind == StageKind)
        return m_doc->monitorProperties()->fixtureItemsID().contains(fid) && fixtureShown(fid);
    return mountedFixtures(m_kind, m_id).contains(fid);
}

/* A hazard's name is written by drawHazards(), clear of its ring. */
bool StructureStudioView::hazardNamed(quint32 fid) const
{
    return m_decorations && m_hazards != nullptr && m_hazards->active() && m_hazards->hazards().contains(fid);
}

/* A name on a dark backing, so it reads over a ring, a plume or the rig. */
static QRectF ssvBackedName(QPainter &p, const QPointF &at, const QString &text)
{
    const QFontMetricsF fm(p.font());
    const QRectF r(at.x() - 3, at.y() - fm.ascent() - 1, fm.horizontalAdvance(text) + 6, fm.height() + 2);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(18, 20, 26, 215));
    p.drawRoundedRect(r, 3, 3);
    p.setPen(QColor(225, 228, 235));
    p.drawText(at, text);
    return r;
}

void StructureStudioView::drawHazards(QPainter &p) const
{
    m_hazardDrawn.clear();
    if (!m_decorations || m_hazards == nullptr || !m_hazards->active())
        return;
    MonitorProperties *props = m_doc->monitorProperties();
    p.save();
    p.setFont(QFont("Arial", 8));
    const QList<quint32> hazards = m_hazards->hazards();
    // The angled view names no fixture by itself: with Fixture Names on, each (not a hazard) here.
    if (m_plane == Angled && m_showNames && m_kind == StageKind)
    {
        const QList<quint32> ids = m_doc->monitorProperties()->fixtureItemsID();
        for (quint32 fid : ids)
        {
            Fixture *fx = m_doc->fixture(fid);
            if (fx == nullptr || hazards.contains(fid) || !fixtureShown(fid))
                continue;
            if (tinted(fid) || (picksMarked() && m_highlight.contains(fid) && m_pickNames.namesAlone(fid)))
                continue;                       // named already, larger
            const QPointF c = w2s(fixtureCentre(fid));
            const QRectF r(c.x() + 12, c.y() - 16, 8.0 * fx->name().size() + 6, 16);
            if (claimNameSpace(r))
                m_nameLabels << ssvBackedName(p, QPointF(c.x() + 12, c.y() - 4), fx->name());
        }
    }
    for (quint32 fid : hazards)
    {
        Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr || !hazardDrawnHere(fid))
            continue;
        const QVector3D centre = fixtureCentre(fid);
        const QPointF c = w2s(centre);
        HazardViz::State s = m_hazards->state(fid);
        // The look open here, drawn though nothing plays it: no less safe.
        if (s == HazardViz::Idle && m_doc->mode() == Doc::Design)
        {
            const QByteArray look = m_sceneValues.value(fid);
            if (std::any_of(look.cbegin(), look.cend(), [](char ch) { return ch != 0; }))
                s = HazardViz::Preview;
        }
        const bool burst = m_hazards->isBurst(fid);
        // A laser's light is drawn as its beams: no haze round it.
        const bool laser = m_hazards->isLaser(fid);
        const qreal age = s == HazardViz::Preview ? HazardViz::kStillAge : m_hazards->age(fid);
        const bool effect = s == HazardViz::Firing || s == HazardViz::Preview || s == HazardViz::Dry;
        m_hazardDrawn.insert(fid, int(s) + (s == HazardViz::Firing ? 16 : 0));
        if ((effect || s == HazardViz::Skipped) && (burst || !laser))
        {
            if (m_plane == Angled)
            {
                if (burst)
                {
                    // Along the fixture's aim (up when it says none), about three metres.
                    QVector3D dir(0, 0, 1);
                    const FixtureRigProps rp = props->fixtureRigProps(fid);
                    const FixtureVisualTraits traits = classifyFixture(fx);
                    QVector3D d;
                    if (emitDirection(fx, rp, traits, d) && !d.isNull())
                        dir = d.normalized();
                    QPointF along = w2s(centre + dir * 3.0f) - c;
                    qreal len = std::hypot(along.x(), along.y());
                    if (len < 70.0)     // seen end on, or far away: still a plume
                        along = len > 0.5 ? along * (70.0 / len) : QPointF(0, -70.0);
                    len = std::hypot(along.x(), along.y());
                    // Kept on the screen: shortened until its far end (and its width) is in view.
                    QPointF tip = c + along;
                    for (int tries = 0; tries < 6 && !rect().contains(tip.toPoint()) && len > 40.0; ++tries)
                    {
                        along *= 0.8;
                        len *= 0.8;
                        tip = c + along;
                    }
                    if (effect)
                        HazardViz::drawPlume(p, c, along, age);
                    else
                        HazardViz::drawSkippedOutline(p, c, along, 0.0);
                }
                else
                {
                    const QPointF r = w2s(centre + QVector3D(1.5f, 0, 0)) - c;
                    const qreal cloud = qBound(40.0, 1.6 * std::hypot(r.x(), r.y()), 190.0);
                    if (effect)
                        HazardViz::drawHaze(p, c, cloud, age);
                    else
                        HazardViz::drawSkippedOutline(p, c, QPointF(), cloud * 0.7);
                }
            }
            else if (effect)
                HazardViz::drawMark(p, c, burst, age, 1.4);
            else
                HazardViz::drawSkippedOutline(p, c, QPointF(), 34.0);
        }
        HazardViz::drawState(p, c, s);
        const bool noSpotter = m_hazards->hasNoSpotter(fid);
        HazardViz::drawTag(p, c, s, HazardViz::kRingRadius, noSpotter);
        if (noSpotter)
            m_hazardDrawn[fid] += 32;
        if (m_highlight.contains(fid))
        {
            // As any selected light's, clear of the ring; never left out on a hazard.
            const double ring = HazardViz::kRingRadius + 4.0;
            paintSelectedNames(p, placeSelectedNames({ SelectedName{ QRectF(c.x() - ring, c.y() - ring, 2 * ring, 2 * ring),
                                                                     fx->name(), true } }));
        }
        else if (namesEveryone())
            m_nameLabels << ssvBackedName(p, QPointF(c.x() + HazardViz::kRingRadius + 8, c.y() + 4), fx->name());
    }
    p.restore();
}
