/*
  Q Light Controller Plus
  renderperf_test.cpp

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

#include <QtTest>
#include <QApplication>
#include <QTimer>
#include <QElapsedTimer>
#include <QScopeGuard>
#include <QDir>
#include <QMouseEvent>
#include <QFile>
#include <QTextStream>
#include <functional>
#if defined(Q_OS_UNIX)
#include <time.h>
#endif

#include "renderperf_test.h"

// The live timer and the plot are driven by hand.
#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "structurestudioview.h"
#include "monitorgraphicsview.h"
#include "monitor.h"
#include "lanternpixels.h"
#undef protected
#undef private

#include "monitorproperties.h"
#include "qlcphysical.h"
#include "systemprobe.h"
#include "rhiraster.h"
#include "zraster.h"
#include "qlcfixturedef.h"
#include "scenery.h"
#include "qlcfixturemode.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "doc.h"
#include "showbuilder.h"
#include "resource_paths.h"
#include "qlcfixturedefcache.h"
#include "rgbscriptscache.h"
#include "inputoutputmap.h"
#include "mastertimer.h"
#include "function.h"
#include "scalerig.h"
#include "hostspeed.h"
#include "../common/painttimer.h"

namespace
{
/** Measuring for tools/perf/guard.py (QLC_PERF_REPORT set); otherwise the
 *  gate, where these only have to run */
bool reporting()
{
    return !qEnvironmentVariableIsEmpty("QLC_PERF_REPORT");
}

const int kUniverses = 8;


/** The process's CPU time in ns: the view renders on a thread pool, and
 *  every thread's work is the frame's cost. Wall clock where there is no
 *  process clock. */
qint64 cpuNs(const QElapsedTimer &wall)
{
#if defined(Q_OS_UNIX) && defined(CLOCK_PROCESS_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) == 0)
        return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
    return wall.nsecsElapsed();
}

/** CPU ns per call of @a op, the best of @a batches batches of @a reps */
double nsPerOp(const std::function<void()> &op, int reps, int batches = 3)
{
    QElapsedTimer wall;
    wall.start();
    if (!reporting())                       // the gate: draw it, once
        reps = batches = 1;
    else
        op();                               // warm the caches
    double best = -1;
    for (int b = 0; b < batches; ++b)
    {
        const qint64 from = cpuNs(wall);
        for (int i = 0; i < reps; ++i)
            op();
        const double per = double(cpuNs(wall) - from) / reps;
        if (best < 0 || per < best)
            best = per;
    }
    return best;
}

/** Counts the paints a widget gets */
class PaintCounter final : public QObject
{
public:
    explicit PaintCounter(QWidget *w) : QObject(w) { w->installEventFilter(this); }
    int count = 0;

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::Paint)
            ++count;
        return false;
    }
};
}

void RenderPerf_Test::initTestCase()
{
    m_doc = new Doc(this, kUniverses);
    ShowSpec spec;
    spec.rig = ShowSpec::MixedRig;
    spec.universes = kUniverses;
    spec.scenes = spec.chasers = spec.matrices = spec.efx = spec.collections = spec.cuelists = 0;
    buildShow(m_doc, spec, INTERNAL_FIXTUREDIR, INTERNAL_SCRIPTDIR);
    QCOMPARE(int(m_doc->fixtures().size()), kUniverses * ShowSpec::mixedFixturesPerUni);
    // The cores the view spreads over: some, never more than the machine has.
    QVERIFY(SystemProbe::performanceCores() >= 1);
    QVERIFY(SystemProbe::performanceCores() <= qMax(1, QThread::idealThreadCount()));
    // The plot shows the stage the rig hangs over (metres).
    m_doc->monitorProperties()->setGridSize(QVector3D(14, 8, 14));
    changeValues(0);
}

void RenderPerf_Test::cleanupTestCase()
{
    delete m_doc;
    m_doc = nullptr;
}

/* Levels, colours and positions move; everything else stays at rest: the
   shutters open, no strobe, no gobo or prism turning -- those animate a
   view by themselves, and a still look has to be still. */
void RenderPerf_Test::changeValues(int step)
{
    QHash<quint32, QByteArray> universes;
    for (Fixture *fx : m_doc->fixtures())
    {
        QByteArray &u = universes[fx->universe()];
        if (u.isEmpty())
            u = QByteArray(512, char(0));
        const QLCFixtureMode *mode = fx->fixtureMode();
        for (quint32 c = 0; c < fx->channels(); ++c)
        {
            const QLCChannel *ch = mode != nullptr ? mode->channel(c) : nullptr;
            int v = 0;
            if (ch == nullptr || ch->group() == QLCChannel::Intensity || ch->group() == QLCChannel::Pan
                || ch->group() == QLCChannel::Tilt)
                v = int((fx->address() + c) * 37 + quint32(step) * 11) & 0xff;
            else if (ch->group() == QLCChannel::Shutter)
            {
                v = 255;
                for (const QLCCapability *cap : ch->capabilities())
                    if (cap->preset() == QLCCapability::ShutterOpen)
                    {
                        v = cap->min();
                        break;
                    }
            }
            u[int(fx->address() + c)] = char(v);
        }
    }
    for (Fixture *fx : m_doc->fixtures())
        fx->setChannelValues(universes.value(fx->universe()));
}

/* The 3D/rig view, Live on with beams, its own timer running: an idle show
   (nothing changes) draws no frame at all; a change is drawn. */
void RenderPerf_Test::anIdleRigViewDrawsNothing()
{
    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(800, 520);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    QVERIFY(v.m_liveTimer != nullptr && v.m_liveTimer->isActive());
    // Offscreen there is no graphics card to draw on: the CPU, and it says so.
    QCOMPARE(v.renderBackendLabel(), QStringLiteral("CPU"));
    // Whatever the opening needs (the first frames, the half-second caches)
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending && v.paintCount() > 0, 5000);
    QTest::qWait(700);
    const int painted = v.paintCount();
    QTest::qWait(1000);                     // 25 live ticks
    QVERIFY2(v.paintCount() == painted,
             qPrintable(QString("an idle rig drew %1 frames in a second").arg(v.paintCount() - painted)));

    changeValues(1);
    QTRY_VERIFY(v.paintCount() > painted);
    v.setLiveValues(false);
}

/* The Lighting Studio's 2D plot of the same rig: idle, its viewport gets no
   paint; a value change repaints it. */
void RenderPerf_Test::anIdlePlotDrawsNothing()
{
    QWidget parent;
    Monitor mon(&parent, m_doc);
    parent.resize(1000, 700);
    parent.show();
    QVERIFY(QTest::qWaitForWindowExposed(&parent));
    MonitorGraphicsView *gv = mon.m_graphicsView;
    QVERIFY(gv != nullptr);
    QCOMPARE(int(gv->m_fixtures.size()), int(m_doc->fixtures().size()));
    PaintCounter paints(gv->viewport());
    QTest::qWait(800);                      // the opening frames
    const int painted = paints.count;
    QTest::qWait(1000);
    QVERIFY2(paints.count == painted,
             qPrintable(QString("an idle plot drew %1 frames in a second").arg(paints.count - painted)));

    changeValues(2);
    QTRY_VERIFY(paints.count > painted);
}

/* A running show (values changing the whole time) with Live on. The frame
   budget gives the view a share of the performance cores -- all but two of
   them, about 40% of each (SystemProbe::performanceCores()) -- where it used
   to hold it to 40% of ONE core whatever the machine: a 240-fixture rig drew
   4 frames a second with most cores idle ("we have lots of CPUs .. but only
   using 1"). In Operate, where the DMX comes first, it is held to the old
   share and to 15 frames a second. When the values stop, a full-quality
   frame follows and then nothing is drawn. */
void RenderPerf_Test::aRunningShowStaysWithinItsShare()
{
    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(960, 600);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending && v.paintCount() > 0, 5000);
    QTest::qWait(700);

    int step = 100;
    // Three seconds of a show in @a mode: frames drawn, cores used.
    auto run = [&](Doc::Mode mode, int &frames, double &cores) {
        m_doc->setMode(mode);
        QTest::qWait(300);                  // the rate settles to the mode
        QElapsedTimer wall;
        wall.start();
        const qint64 cpu0 = cpuNs(wall);
        const int painted0 = v.paintCount();
        QTimer show;                        // the engine: new values every 40 ms
        connect(&show, &QTimer::timeout, this, [this, &step]() { changeValues(++step); });
        show.start(40);
        while (wall.elapsed() < 3000)
            QTest::qWait(20);
        show.stop();
        const double secs = wall.elapsed() / 1000.0;
        cores = double(cpuNs(wall) - cpu0) / 1e9 / secs;
        frames = v.paintCount() - painted0;
        if (mode == Doc::Design)
            m_runningNsPerSec = double(cpuNs(wall) - cpu0) / secs;
    };
    int designFrames = 0, operateFrames = 0;
    double designCores = 0, operateCores = 0;
    run(Doc::Operate, operateFrames, operateCores);
    const int operateInterval = v.m_liveTimer->interval();
    run(Doc::Design, designFrames, designCores);
    m_doc->setMode(Doc::Design);
    const int share = qMax(1, SystemProbe::performanceCores() - 2);
    qInfo("a running show: Design %d frames, %.2f cores (share %d); Operate %d frames, %.2f cores",
          designFrames, designCores, share, operateFrames, operateCores);
    QVERIFY(designFrames > 0 && operateFrames > 0);
    // Operate: never faster than its ceiling.
    QVERIFY2(operateInterval >= 1000 / StructureStudioView::operateFrameRate(),
             qPrintable(QString("Operate's live interval %1 ms").arg(operateInterval)));
#if defined(QT_NO_DEBUG) && defined(Q_OS_UNIX) // no process CPU clock elsewhere: cpuNs() is wall time there, always ~1 core. A debug build's frames and the test's own value writes swamp the budget
    QVERIFY2(operateCores < 0.75, qPrintable(QString("in Operate a running show took %1 cores").arg(operateCores)));
    QVERIFY2(designCores < 0.4 * share + 0.35,
             qPrintable(QString("a running show took %1 cores, its share is %2").arg(designCores).arg(share)));
#endif

    // A value-driven frame close on the last is drawn light, then a full one settles.
    v.m_lastValueAt.start();
    v.m_valueFrame = true;
    v.repaint();
    QVERIFY(v.m_degraded);
    QVERIFY(v.m_degradeSettle != nullptr && v.m_degradeSettle->isActive());
    QTRY_VERIFY_WITH_TIMEOUT(v.m_qualityFrame || !v.m_degraded, 3000);

    // The values stop: one full-quality frame, then still.
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_degraded && (v.m_degradeSettle == nullptr || !v.m_degradeSettle->isActive()), 5000);
    QTest::qWait(1500);
    const int settled = v.paintCount();
    QVERIFY(!v.m_degraded);
    QTest::qWait(500);
    QCOMPARE(v.paintCount(), settled);
    v.setLiveValues(false);
}

/* In Operate the pointer gets no more frames than the show: twenty moves
   in a few milliseconds over the rig paint once now and once more when the
   show's next frame is due, not twenty times. In Design every move is
   drawn at once. */
void RenderPerf_Test::operatePointerFramesWait()
{
    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(640, 400);
    v.reload();
    v.setPlane(StructureStudioView::Top);
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    auto moves = [&v]() {
        for (int i = 0; i < 20; ++i)
        {
            const QPointF at(100 + i * 5, 150);
            QMouseEvent mv(QEvent::MouseMove, at, v.mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(&v, &mv);
            QCoreApplication::processEvents();
        }
    };
    m_doc->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_doc->setMode(Doc::Design); });
    v.repaint();                            // a frame just drawn
    const int before = v.paintCount();
    moves();
    QVERIFY2(v.paintCount() - before <= 1,
             qPrintable(QString("%1 pointer frames at once in Operate").arg(v.paintCount() - before)));
    QTRY_VERIFY_WITH_TIMEOUT(v.paintCount() > before, 1000);   // the crosshair still follows
    QTRY_VERIFY(!v.m_hoverTickPending);

    m_doc->setMode(Doc::Design);
    QTest::qWait(100);
    const int designBefore = v.paintCount();
    moves();
    QVERIFY(v.paintCount() - designBefore >= 5);
}

/* A rig view closed in the middle of a running show -- the Rig Overview's
   close deletes it -- with its drawing pool, live timer and pending frames
   all in flight: twenty times, at a different point of a frame each time,
   in Design and in Operate. Nothing it left behind may run after it. */
void RenderPerf_Test::aPlayingRigViewClosesMidFrame()
{
    int step = 3000;
    QTimer show;
    connect(&show, &QTimer::timeout, this, [this, &step]() { changeValues(++step); });
    show.start(15);
    for (int i = 0; i < 20; ++i)
    {
        m_doc->setMode(i % 2 ? Doc::Operate : Doc::Design);
        QWidget *window = new QWidget;
        window->setAttribute(Qt::WA_DeleteOnClose);
        StructureStudioView *v = new StructureStudioView(m_doc, StructureStudioView::StageKind, 0, window);
        v->resize(480, 320);
        window->resize(480, 320);
        v->reload();
        v->setPlane(StructureStudioView::Angled);
        v->setBeams(true);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        v->setLiveValues(true);
        const QPointF at(100 + i * 7, 120);
        QMouseEvent mv(QEvent::MouseMove, at, v->mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(v, &mv);   // a pointer frame pending in Operate
        QTest::qWait(5 + (i * 11) % 60);
        window->close();                    // deleteLater, as the dock does
        QTest::qWait(i % 3);
    }
    show.stop();
    m_doc->setMode(Doc::Design);
    QTest::qWait(400);                      // anything left pending would fire now
    QVERIFY(true);
}

/* One heavy frame -- every beam landing again after a GO -- must not hold
   the rate down for long. It went from 40 ms to 450-780 ms and came back by
   a fifth a frame, so a show sat at 1-2 fps for seconds after each GO. */
void RenderPerf_Test::theRateRecoversAfterABurst()
{
    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(640, 400);
    v.reload();
    v.setPlane(StructureStudioView::Top);   // cheap frames
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    v.m_liveTimer->stop();
    v.m_frameMs = 600.0;                    // the burst's estimate
    v.m_liveTimer->setInterval(750);
    // The rate follows what a frame costs HERE: "cheap frames" are 20-40 ms
    // on a quiet Mac and 100 ms on a loaded Intel one (val measured 127 ms
    // between frames, 20 of its 127 ms being the frames themselves). So the
    // limits are the burst's decay (600 ms halving six times is 10 ms) plus
    // the slowest frame this run saw, never a fixed figure alone.
    qint64 slowest = 0;
    for (int i = 0; i < 6; ++i)
    {
        changeValues(900 + i);
        QElapsedTimer frame;
        frame.start();
        v.repaint();
        slowest = qMax(slowest, frame.elapsed());
    }
    const double settled = 600.0 / 64 + double(slowest);   // the most the estimate can hold
    const int limit = qMax(120, int(settled * 1.25) + 10);
    qInfo().noquote() << QString("rate after a burst: %1 ms between frames (limit %2, slowest frame %3 ms)")
                             .arg(v.m_liveTimer->interval()).arg(limit).arg(slowest);
    QVERIFY2(v.m_liveTimer->interval() < limit,
             qPrintable(QString("still %1 ms between frames six frames after a burst "
                                "(limit %2, slowest frame %3 ms)")
                        .arg(v.m_liveTimer->interval()).arg(limit).arg(slowest)));
    // One slow frame among quick ones moves the estimate by three times at most.
    QVERIFY(v.m_frameMs < qMax(100.0, settled + 10));
    QCOMPARE(StructureStudioView::nextFrameEstimate(40.0, 900.0), 40.0 * 0.8 + 120.0 * 0.2);
    QCOMPARE(StructureStudioView::nextFrameEstimate(600.0, 40.0), 320.0);
    QCOMPARE(StructureStudioView::nextFrameEstimate(0.0, 25.0), 25.0);
    v.setLiveValues(false);
}

namespace
{
/** A 6-channel moving head (pan, tilt, dimmer, RGB) with a @a beamDeg lens */
QLCFixtureDef *moverDefinition(double beamDeg)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("Head");
    def->setType(QLCFixtureDef::MovingHead);
    const char *nm[] = { "Pan", "Tilt", "Dimmer", "Red", "Green", "Blue" };
    const QLCChannel::Group gp[] = { QLCChannel::Pan, QLCChannel::Tilt,
        QLCChannel::Intensity, QLCChannel::Intensity, QLCChannel::Intensity,
        QLCChannel::Intensity };
    const QLCChannel::PrimaryColour cl[] = { QLCChannel::NoColour, QLCChannel::NoColour,
        QLCChannel::NoColour, QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue };
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("6ch");
    for (int k = 0; k < 6; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(nm[k]); ch->setGroup(gp[k]);
        if (cl[k] != QLCChannel::NoColour) ch->setColour(cl[k]);
        if (k < 2) ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch); mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setWidth(300); ph.setHeight(400); ph.setDepth(300);
    ph.setFocusPanMax(540); ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(beamDeg); ph.setLensDegreesMax(beamDeg);
    mode->setPhysical(ph);
    QLCFixtureHead hd;
    for (int k = 0; k < 6; ++k) hd.addChannel(quint32(k));
    mode->insertHead(-1, hd);
    def->addMode(mode);
    return def;
}
}

/* The shortcuts beams take -- landings kept from frame to frame, a moving
   curtain asked of again by itself, scenery a ray cannot reach not asked at
   all -- draw exactly the picture of every ray thrown afresh against
   everything. Twenty-four heads over a stage with a cyc, a proscenium, a
   wall and a drape its motor opens: the same pixels, the curtain still and
   moving, the heads still and moving. */
/* The mixed rig hangs every fixture a plausible height up: Z of a placed
   fixture is metres, and showbuilder.cpp once gave 6000 (mm) -- 6 km up, so
   the rig's beams landed on nothing and the `gui` perf point measured an
   empty stage. */
void RenderPerf_Test::theMixedRigHangsAtAStageHeight()
{
    MonitorProperties *props = m_doc->monitorProperties();
    int checked = 0;
    for (Fixture *fx : m_doc->fixtures())
    {
        const QVector3D p = props->fixturePosition(fx->id(), 0, 0);
        QVERIFY2(p.z() > 1.0f && p.z() < 15.0f,
                 qPrintable(QString("fixture %1 hangs at Z=%2 (metres)").arg(fx->id()).arg(double(p.z()))));
        ++checked;
    }
    QCOMPARE(checked, kUniverses * ShowSpec::mixedFixturesPerUni);
}

void RenderPerf_Test::beamShortcutsDrawTheSamePicture()
{
    const bool moveSpeedWas = StructureStudioView::s_moveSpeed;
    StructureStudioView::setMoveSpeed(false);
    auto restore = qScopeGuard([moveSpeedWas]() {
        StructureStudioView::setMoveSpeed(moveSpeedWas);
        StructureStudioView::s_referenceThrows = false;
    });

    Doc doc(this);
    MonitorProperties *props = doc.monitorProperties();
    props->setGridSize(QVector3D(14, 10, 8));
    Scenery *cyc = props->addScenery();
    cyc->setKind(Scenery::Cyclorama);
    cyc->setOriginX(7.0f); cyc->setOriginY(1.0f); cyc->setWidth(12.0f); cyc->setHeight(6.0f);
    Scenery *pros = props->addScenery();
    pros->setKind(Scenery::Proscenium);
    pros->setOriginX(7.0f); pros->setOriginY(8.5f); pros->setWidth(14.0f); pros->setHeight(7.0f);
    pros->setThickness(0.4f); pros->setOpeningWidth(11.0f); pros->setOpeningHeight(5.5f);
    Scenery *wall = props->addScenery();
    wall->setKind(Scenery::Wall);
    wall->setOriginX(4.0f); wall->setOriginY(5.0f); wall->setWidth(3.0f); wall->setHeight(1.0f);
    wall->setThickness(0.3f);
    Scenery *drape = props->addScenery();
    drape->setKind(Scenery::MainDrape);
    drape->setOriginX(7.0f); drape->setOriginY(7.0f); drape->setWidth(14.0f); drape->setHeight(6.0f);
    drape->setOpeningWidth(10.0f);
    drape->setState(Scenery::Open);

    QLCFixtureDef *curtainDef = new QLCFixtureDef();
    curtainDef->setManufacturer("Test"); curtainDef->setModel("Curtain");
    curtainDef->setType(QLCFixtureDef::Other);
    QLCFixtureMode *curtainMode = new QLCFixtureMode(curtainDef);
    curtainMode->setName("Open");
    QLCChannel *openCh = new QLCChannel();
    openCh->setName("Open");
    openCh->setGroup(QLCChannel::Maintenance);
    curtainDef->addChannel(openCh);
    curtainMode->insertChannel(openCh, 0);
    curtainDef->addMode(curtainMode);
    Fixture *motor = new Fixture(&doc);
    motor->setName("Drape motor");
    motor->setFixtureDefinition(curtainDef, curtainMode);
    motor->setAddress(500);
    QVERIFY(doc.addFixture(motor));
    drape->setDriverFixture(motor->id());
    QVERIFY(drape->isDriven());

    QLCFixtureDef *headDef = moverDefinition(18.0);
    QList<Fixture *> heads;
    for (int i = 0; i < 24; ++i)
    {
        Fixture *f = new Fixture(&doc);
        f->setName(QString("Head %1").arg(i));
        f->setFixtureDefinition(headDef, headDef->modes().first());
        f->setAddress(quint32(i * 6));
        QVERIFY(doc.addFixture(f));
        // Two rows over the stage, metres up; X/Y in mm (setFixturePosition()).
        props->setFixturePosition(f->id(), 0, 0,
                                  QVector3D(1000.0f + (i % 12) * 1100.0f, i < 12 ? 3000.0f : 7500.0f, 6.0f));
        heads << f;
    }
    auto look = [&](int step, uchar open) {
        QByteArray u(512, char(0));
        for (int i = 0; i < heads.size(); ++i)
        {
            const int a = i * 6;
            u[a] = char((i * 37 + step * 13) & 0xff);                // pan
            u[a + 1] = char(40 + ((i * 53 + step * 7) % 160));       // tilt
            u[a + 2] = char(255);
            u[a + 3] = char((i * 70) & 0xff);
            u[a + 4] = char(200);
            u[a + 5] = char((255 - i * 40) & 0xff);
        }
        u[500] = char(open);
        for (Fixture *f : heads)
            f->setChannelValues(u);
        motor->setChannelValues(u);
    };

    StructureStudioView v(&doc, StructureStudioView::StageKind, 0);
    v.resize(900, 560);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.m_gpuWanted = false;                  // the CPU's picture: exact everywhere
    v.m_supersample = 1;
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    v.m_liveTimer->stop();
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending, 5000);

    auto frame = [&](bool reference) {
        StructureStudioView::s_referenceThrows = reference;
        v.m_liveDirty = true;
        v.repaint();                        // twice: kept landings in play
        v.m_liveDirty = true;
        v.repaint();
        return v.grab().toImage();
    };
    int onScenery = 0, onDrape = 0;
    int step = 0;
    for (const uchar open : { uchar(0), uchar(90), uchar(91), uchar(200), uchar(255), uchar(255) })
    {
        look(++step, open);
        const QImage exact = frame(true);
        const QImage fast = frame(false);
        QCOMPARE(fast.size(), exact.size());
        int differ = 0;
        for (int y = 0; y < fast.height(); ++y)
            for (int x = 0; x < fast.width(); ++x)
                if (fast.pixel(x, y) != exact.pixel(x, y))
                    ++differ;
        QVERIFY2(differ == 0, qPrintable(QString("curtain at %1: %2 pixels differ").arg(open).arg(differ)));
        for (auto it = v.m_throws.constBegin(); it != v.m_throws.constEnd(); ++it)
            if (it->fullHit && it->fullSurface < 0 && it->fullSurface > -1000000)
            {
                ++onScenery;
                if (it->fullSurface == -1 - int(drape->id()))
                    ++onDrape;
            }
    }
    // The test is only worth something if beams met the scenery and the drape.
    QVERIFY2(onScenery > 100 && onDrape > 10,
             qPrintable(QString("%1 rays on scenery, %2 on the drape").arg(onScenery).arg(onDrape)));

    /* What a frame costs, the curtain and the heads moving: the display's
       budget (docs/performance.md, "The display"). Release only: a debug
       build is several times slower. */
    StructureStudioView::s_referenceThrows = false;
    QElapsedTimer clock;
    clock.start();
    const qint64 cpu0 = cpuNs(clock);
    for (int i = 0; i < 6; ++i)
    {
        look(100 + i, uchar(40 * i));
        v.m_liveDirty = true;
        v.repaint();
    }
    const double msPerFrame = double(cpuNs(clock) - cpu0) / 6 / 1e6;
    qInfo("a frame with the curtain and the heads moving: %.1f ms of CPU", msPerFrame);
#if defined(QT_NO_DEBUG) && defined(Q_OS_UNIX)
    /* 20 ms on an M4, so a slower gate machine passes and a return of every
       ray asking every piece of scenery does not. */
    const double kMovingFrameBudgetMs = 120.0;
    QVERIFY2(msPerFrame < kMovingFrameBudgetMs,
             qPrintable(QString("a moving frame cost %1 ms of CPU, the budget is %2")
                        .arg(msPerFrame).arg(kMovingFrameBudgetMs)));
#endif
    v.setLiveValues(false);
}

/* Over a GPU frame the cursor readout asks the depth under the pointer:
   one row drawn on the CPU, not the whole frame (10-13 ms on the GUI thread,
   every frame the pointer was over the rig) -- and the same depth. Needs a
   graphics card: skipped where there is none to draw on. */
void RenderPerf_Test::pickingDrawsOneRow()
{
    qputenv("QLC_RIG_GPU", "1");
    auto unset = qScopeGuard([]() { qunsetenv("QLC_RIG_GPU"); });
    if (!RhiRaster::available())
        QSKIP("no graphics card to draw on here");

    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(800, 500);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.m_gpuWanted = true;
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    QCOMPARE(v.renderBackendLabel(), QStringLiteral("GPU · %1").arg(RhiRaster::availableBackend()));
    changeValues(1500);
    v.repaint();
    QVERIFY(v.m_drewOnGpu);
    QVERIFY(v.m_pickDirty);

    // Every depth from the frame's ops, as the whole-frame pick drew it.
    ZRaster whole;
    {
        ZRaster *mine = v.m_z;
        v.m_z = &whole;
        whole.begin(v.size(), 1, Qt::transparent);
        for (const StructureStudioView::DrawOp *o : std::as_const(v.m_pickOpaque))
            v.rasterOp(*o, true, 0, INT_MAX);
        for (const StructureStudioView::DrawOp *o : std::as_const(v.m_pickSeeThrough))
            v.rasterOp(*o, false, 0, INT_MAX);
        v.m_z = mine;
    }
    int probed = 0, onSomething = 0;
    for (int y = 20; y < v.height(); y += 37)
        for (int x = 15; x < v.width(); x += 53)
        {
            const QPoint at(x, y);
            const double expected = whole.depthAt(at);
            QCOMPARE(v.pickDepth(at), expected);
            QCOMPARE(v.m_pickRow, y);
            ++probed;
            if (expected > -1e29)
                ++onSomething;
        }
    QVERIFY(probed > 50 && onSomething > 0);
}

/* "Visual artifacts in the rig view ... moving a very small distance back and
   forth when the mouse moves over it." With a show running, the values'
   frames are drawn light (no supersampling) and the crosshair's were drawn
   full, so hovering interleaved the two -- every edge rasterised a little
   differently, frame to frame. Pointer moves now keep the frame's quality and
   change nothing about the camera: the rig under the crosshair is the same
   picture, pixel for pixel. */
void RenderPerf_Test::hoveringARunningShowKeepsTheRigStill()
{
    const bool moveSpeedWas = StructureStudioView::s_moveSpeed;
    StructureStudioView::setMoveSpeed(false);   // heads snap: one value, one picture
    auto restore = qScopeGuard([moveSpeedWas]() { StructureStudioView::setMoveSpeed(moveSpeedWas); });

    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(800, 520);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.m_supersample = 2;                    // "Smooth" (not saved: no QSettings write)
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    v.m_liveTimer->stop();                  // frames by hand below
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending, 5000);
    changeValues(700);
    v.repaint();

    const double scale = v.m_scale;
    const QPointF origin = v.m_originPx;
    const double az = v.m_azimuthDeg, el = v.m_elevationDeg;
    const QRect geometry = v.geometry();

    auto hover = [&v](const QPoint &at) {
        QMouseEvent move(QEvent::MouseMove, QPointF(at), v.mapToGlobal(QPointF(at)),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&v, &move);
    };
    auto cameraHeld = [&](const QString &where) {
        QVERIFY2(v.m_scale == scale && v.m_originPx == origin && v.m_azimuthDeg == az
                 && v.m_elevationDeg == el && v.geometry() == geometry,
                 qPrintable(QString("%1: the view moved (scale %2 -> %3, origin %4,%5 -> %6,%7)")
                            .arg(where).arg(scale).arg(v.m_scale).arg(origin.x()).arg(origin.y())
                            .arg(v.m_originPx.x()).arg(v.m_originPx.y())));
    };

    // The show is running: a value frame, drawn light.
    v.m_lastValueAt.start();
    v.m_valueFrame = true;
    const QImage light = v.grab().toImage();
    QVERIFY(v.m_degraded);

    // The pointer sweeps across it; a frame for each move.
    QString firstReading;
    const QPoint last(560, 140);
    for (int i = 0; i <= 8; ++i)
    {
        const QPoint at = (i < 8) ? QPoint(120 + i * 70, 400 - i * 30) : last;
        v.m_lastValueAt.start();            // frames keep coming, as in a running show
        hover(at);
        QCOMPARE(v.m_cursorPx, QPointF(at));
        if (i < 8)
            v.repaint();
        const QString where = QString("move %1").arg(i);
        cameraHeld(where);
        if (i == 0)
            firstReading = v.cursorReadoutText(v.m_cursorPx);
        if (i < 8)
            QVERIFY2(v.m_degraded, qPrintable(where + ": a pointer frame changed the quality"));
    }
    // The readout follows the pointer all the same.
    QVERIFY(v.m_hasCursor);
    QVERIFY(v.cursorReadoutText(v.m_cursorPx) != firstReading);

    // The rig under the crosshair is the value frame's, pixel for pixel.
    const QImage hovered = v.grab().toImage();
    QVERIFY(v.m_degraded);
    QCOMPARE(hovered.size(), light.size());
    const qreal dpr = hovered.devicePixelRatio();
    int differ = 0;
    for (int y = 0; y < hovered.height(); ++y)
    {
        const double ly = y / dpr;
        if (qAbs(ly - last.y()) <= 3 || (ly >= last.y() + 6 && ly <= last.y() + 32))
            continue;                       // the crosshair's line and its readout
        for (int x = 0; x < hovered.width(); ++x)
        {
            if (qAbs(x / dpr - last.x()) <= 3)
                continue;
            if (hovered.pixel(x, y) != light.pixel(x, y))
                ++differ;
        }
    }
    QVERIFY2(differ == 0, qPrintable(QString("%1 pixels of the rig changed under the pointer").arg(differ)));

    // The values stop: the settle frame is still full quality, pointer or not.
    v.m_qualityFrame = true;
    v.m_lastValueAt.start();
    hover(QPoint(300, 300));
    v.repaint();
    QVERIFY(!v.m_degraded);
    // ...and hovering a still show draws full quality, as before.
    for (int i = 0; i < 3; ++i)
    {
        v.m_lastValueAt.start();
        hover(QPoint(200 + i * 40, 260));
        v.repaint();
        QVERIFY(!v.m_degraded);
        cameraHeld(QString("still %1").arg(i));
    }
    // The pointer leaves: the crosshair goes, the view stays.
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&v, &leave);
    v.repaint();
    QVERIFY(!v.m_hasCursor);
    cameraHeld(QStringLiteral("leave"));
    v.setLiveValues(false);
}

/* "Created a zip effect and the rig view is shimmying side to side", with the
   flame front and the lanterns running: the lanterns' own effect asked for
   full frames between the values' light ones, so the picture went back and
   forth between two renderings of the same rig. A running show is one light
   run now, whoever asks for a frame; one full frame ends it. */
void RenderPerf_Test::anEffectBesideTheValuesKeepsTheRigStill()
{
    const bool moveSpeedWas = StructureStudioView::s_moveSpeed;
    StructureStudioView::setMoveSpeed(false);
    auto restore = qScopeGuard([moveSpeedWas]() { StructureStudioView::setMoveSpeed(moveSpeedWas); });

    StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
    v.resize(800, 520);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.m_supersample = 2;
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    v.m_liveTimer->stop();                  // frames by hand below
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending, 5000);
    changeValues(900);
    v.repaint();
    const QImage full = v.grab().toImage();
    QVERIFY(!v.m_degraded);

    // A value that changes now and then: full, no light run.
    v.m_lastValueAt.invalidate();
    v.m_valueFrame = true;
    QElapsedTimer frame;
    frame.start();
    v.repaint();
    const qint64 sinceFrame = v.m_lastValueAt.nsecsElapsed();
    QVERIFY(!v.m_degraded);
    // Timed from the frame's end: a computer slow over a frame starts a run too.
    QVERIFY(sinceFrame < frame.nsecsElapsed() / 2);

    // The show runs: light from the second value frame on.
    v.m_valueFrame = true;
    const QImage light = v.grab().toImage();
    QVERIFY(v.m_degraded);
    QVERIFY(light != full);                 // what going back and forth would show

    // A lantern's effect, an edit, the camera tag, among the values' frames.
    for (int i = 0; i < 6; ++i)
    {
        if (i % 3 == 0)
            emit v.m_lanternPixels->changed();
        else if (i % 3 == 1)
            v.m_liveDirty = true;
        const QImage between = v.grab().toImage();
        QVERIFY2(v.m_degraded, qPrintable(QString("frame %1 went back to full").arg(i)));
        QVERIFY2(between == light, qPrintable(QString("frame %1: the rig moved").arg(i)));
        v.m_valueFrame = true;
        QVERIFY2(v.grab().toImage() == light, qPrintable(QString("value frame %1: the rig moved").arg(i)));
    }

    // The values moved and the lantern's request got there first: still theirs.
    v.m_lastValueAt.invalidate();
    changeValues(901);
    emit v.m_lanternPixels->changed();
    v.repaint();
    QVERIFY(v.m_degraded);
    QVERIFY2(v.m_lastValueAt.isValid(), "a frame with new values did not count as one");

    // A zip's dark gap: longer than "fast", still the same run.
    QTest::qWait(600);
    v.repaint();
    QVERIFY(v.m_degraded);
    v.m_valueFrame = true;
    v.repaint();
    QVERIFY(v.m_degraded);

    // It stops: the lantern's frames don't hold the full one back.
    QTRY_VERIFY_WITH_TIMEOUT((emit v.m_lanternPixels->changed(), v.m_qualityFrame), 5000);
    changeValues(900);
    v.m_lastValueAt.invalidate();
    v.repaint();
    QVERIFY(!v.m_degraded);
    QVERIFY(v.grab().toImage() == full);
    v.setLiveValues(false);
}

/* A gel filters the lamp: white through blue is blue, red through blue is black. */
void RenderPerf_Test::aGelFiltersTheLight()
{
    const QColor blue(0, 0, 255);
    QCOMPARE(StructureStudioView::gelled(QColor(255, 255, 255), blue), blue);
    QCOMPARE(StructureStudioView::gelled(QColor(255, 0, 0), blue), QColor(0, 0, 0));
    QCOMPARE(StructureStudioView::gelled(QColor(200, 100, 50), QColor()), QColor(200, 100, 50));
    QCOMPARE(StructureStudioView::gelled(QColor(255, 255, 255), QColor(255, 128, 0)), QColor(255, 128, 0));
}

/* The shows we run (board Q360, ui/test/showscale's rig: 260 fixtures,
   26,364 channels over 80 universes, 6,156 pixel heads -- engine/test/
   common/scalerig.h), running for real in Operate: the cue list fading,
   the RGB matrix over every pixel, the EFX on the movers, the chasers;
   the engine's own threads, and the values reaching the fixtures on this
   thread as the app hands them over (App::slotUniverseWritten). The Rig
   Overview (angled, beams, Live, stood at centre stage as the window opens
   it) and the Lighting Studio's 2D plot both open. Each paint's wall time;
   Operate's 15 fps cap held. CPU raster offscreen.
   Measured on ender (Release, 2026-11-27, 10 performance cores): the
   overview 7.6 ms a frame p95 at 10.6 fps, the plot 11.5 ms. The app's own
   Rig Overview window on the same rig (ui/test/showscale) costs 43-50 ms a
   frame on ender and newaudio -- this bare view is not yet the whole of
   what that window draws; showscale holds the app's UI-thread stall.
   Budgets: about four times the measure, scaled by HostSpeed::factor(),
   the overview's also by how many fewer performance cores than 8 this
   machine has (its frame fans out over them). Asserted in Release,
   reported in Debug. */
void RenderPerf_Test::theShowsWeRunDrawInBudget()
{
    Doc doc(this, ScaleRig::kUniverses);
    QDir defs(INTERNAL_FIXTUREDIR);
    defs.setFilter(QDir::Files);
    QVERIFY(doc.fixtureDefCache()->loadMap(defs));
    QVERIFY(doc.rgbScriptsCache()->load(QDir(INTERNAL_SCRIPTDIR)));
    ScaleRig::Built rig;
    QString why;
    QVERIFY2(ScaleRig::build(&doc, &rig, &why), qPrintable(why));
    QString factorText;
    const double f = HostSpeed::factor(&factorText);
    const double cores = f * qMax(1.0, 8.0 / qMax(1, SystemProbe::performanceCores()));

    // The values to the fixtures, on this thread, as the app does it.
    connect(doc.inputOutputMap(), &InputOutputMap::universeWritten, this,
            [&doc](quint32 idx, const QByteArray &ua) {
        for (Fixture *fx : doc.fixtures())
            if (fx->universe() == idx)
                fx->setChannelValues(ua);
    });
    doc.setMode(Doc::Operate);
    doc.inputOutputMap()->startUniverses();
    doc.masterTimer()->start();
    auto stop = qScopeGuard([&doc]() {
        for (Function *fn : doc.functions())
            if (fn->isRunning())
                fn->stop(FunctionParent::master());
        doc.masterTimer()->stop();
        doc.setMode(Doc::Design);
    });

    QWidget parent;
    Monitor mon(&parent, &doc);
    parent.resize(1000, 700);
    parent.show();
    QVERIFY(QTest::qWaitForWindowExposed(&parent));
    MonitorGraphicsView *plot = mon.m_graphicsView;
    QVERIFY(plot != nullptr);
    QCOMPARE(int(plot->m_fixtures.size()), ScaleRig::kFixtures);

    StructureStudioView overview(&doc, StructureStudioView::StageKind, 0);
    overview.resize(1100, 700);
    overview.reload();
    overview.setPlane(StructureStudioView::Angled);
    overview.setStandOnCentreStage(true);
    overview.setLocked(true);
    overview.setBeams(true);
    overview.show();
    QVERIFY(QTest::qWaitForWindowExposed(&overview));
    overview.setLiveValues(true);

    for (quint32 id : QList<quint32> { rig.cueChaser, rig.matrix, rig.efx } + rig.chasers)
        doc.function(id)->start(doc.masterTimer(), FunctionParent::master());
    QTest::qWait(1000);                     // the first cue up, the rate settled to Operate's

    PaintTimer plotPaints(plot->viewport()), overviewPaints(&overview);
    const int frames0 = overview.paintCount();
    QElapsedTimer wall;
    wall.start();
    while (wall.elapsed() < 3000)
        QTest::qWait(20);
    // CI's coverage build can be slow enough that a view hasn't drawn once in 3 s
    // (CI 46307990379): measure on until both have, 120 s only as a hang guard.
    while ((overviewPaints.ms.empty() || plotPaints.ms.empty()) && wall.elapsed() < 120000)
        QTest::qWait(20);
    const double fps = (overview.paintCount() - frames0) / (wall.elapsed() / 1000.0);
    qInfo("%s; the shows we run: overview %.1f fps (cap %d), paint p95 %.1f ms; plot %d paints, "
          "p95 %.1f ms (overview budgets x%.2f)", qPrintable(factorText), fps,
          StructureStudioView::operateFrameRate(), overviewPaints.p95(), int(plotPaints.ms.size()),
          plotPaints.p95(), cores);
    overview.setLiveValues(false);
    // With QLC_SHOT_DIR (the pool's --shots), the numbers come back as a file.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty() && QDir().mkpath(shots))
    {
#if defined(QT_NO_DEBUG)
        QFile out(QDir(shots).filePath(QStringLiteral("renderperf-showscale-release.txt")));
#else
        QFile out(QDir(shots).filePath(QStringLiteral("renderperf-showscale-debug.txt")));
#endif
        if (out.open(QIODevice::WriteOnly | QIODevice::Text))
            out.write(QString::asprintf("%s\noverview %.1f fps, paint p95 %.1f ms; plot %d paints, p95 %.1f ms; "
                                        "overview budgets x%.2f (%d performance cores)\n",
                                        qPrintable(factorText), fps, overviewPaints.p95(),
                                        int(plotPaints.ms.size()), plotPaints.p95(), cores,
                                        SystemProbe::performanceCores()).toUtf8());
    }

    QVERIFY(!overviewPaints.ms.empty() && !plotPaints.ms.empty());
    QVERIFY2(fps <= StructureStudioView::operateFrameRate() + 1.0,
             qPrintable(QString("the overview drew %1 fps in Operate").arg(fps)));
#if defined(QT_NO_DEBUG)
    QVERIFY2(overviewPaints.p95() < 30 * cores,
             qPrintable(QString("a Rig Overview frame p95 %1 ms").arg(overviewPaints.p95())));
    QVERIFY2(fps >= 2.0 / cores, qPrintable(QString("the overview drew %1 fps").arg(fps)));
    QVERIFY2(plotPaints.p95() < 40 * f, qPrintable(QString("a plot frame p95 %1 ms").arg(plotPaints.p95())));
#endif
}


namespace
{
/** A moving head with what the Lighting Studio small wins read: 0 Pan, 1 Tilt,
 *  2 Dimmer, 3-5 RGB, 6 Gobo wheel, 7 Shutter (0-9 closed, 10-19 open, 20-255
 *  strobe slow to fast), 8 Frost, 9 CTO. Built from old API only: the same
 *  file measures the commit before them. */
QLCFixtureDef *featureDef()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Perf");
    def->setModel("Feature head");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("10ch");
    auto add = [&](int at, const char *name, QLCChannel::Group g, QLCChannel::PrimaryColour col = QLCChannel::NoColour) {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString::fromLatin1(name));
        ch->setGroup(g);
        ch->setColour(col);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(at));
        return ch;
    };
    QLCChannel *pan = add(0, "Pan", QLCChannel::Pan); pan->setControlByte(QLCChannel::MSB);
    QLCChannel *tilt = add(1, "Tilt", QLCChannel::Tilt); tilt->setControlByte(QLCChannel::MSB);
    add(2, "Dimmer", QLCChannel::Intensity);
    add(3, "Red", QLCChannel::Intensity, QLCChannel::Red);
    add(4, "Green", QLCChannel::Intensity, QLCChannel::Green);
    add(5, "Blue", QLCChannel::Intensity, QLCChannel::Blue);
    QLCChannel *gobo = add(6, "Gobo", QLCChannel::Gobo);
    const char *slotNames[] = { "Open", "3 Spots", "Concentric", "Swirl", "Zebra" };
    for (int i = 0; i < 5; ++i)
    {
        QLCCapability *c = new QLCCapability(uchar(i * 10), uchar(i * 10 + 9), QString::fromLatin1(slotNames[i]));
        c->setPreset(QLCCapability::GoboMacro);
        gobo->addCapability(c);
    }
    QLCChannel *sh = add(7, "Shutter", QLCChannel::Shutter);
    QLCCapability *c0 = new QLCCapability(0, 9, "Closed"); c0->setPreset(QLCCapability::ShutterClose); sh->addCapability(c0);
    QLCCapability *c1 = new QLCCapability(10, 19, "Open"); c1->setPreset(QLCCapability::ShutterOpen); sh->addCapability(c1);
    QLCCapability *c2 = new QLCCapability(20, 255, "Strobe"); c2->setPreset(QLCCapability::StrobeSlowToFast); sh->addCapability(c2);
    add(8, "Frost", QLCChannel::Beam);
    add(9, "CTO", QLCChannel::Colour);
    QLCPhysical ph;
    ph.setWidth(300); ph.setHeight(400); ph.setDepth(300);
    ph.setFocusPanMax(540); ph.setFocusTiltMax(270);
    ph.setLensDegreesMin(10); ph.setLensDegreesMax(30);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    for (quint32 c = 0; c < 10; ++c)
        head.addChannel(c);
    mode->insertHead(-1, head);
    def->addMode(mode);
    return def;
}

/** @p n heads in a grid over the stage, each given @p values */
QList<Fixture *> featureRig(Doc *doc, int n, const QByteArray &values)
{
    QLCFixtureDef *def = featureDef();
    QList<Fixture *> out;
    const int cols = 20;
    for (int i = 0; i < n; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("Head %1").arg(i + 1));
        f->setFixtureDefinition(def, def->modes().first());
        f->setUniverse(quint32(i / 40));
        f->setAddress(quint32((i % 40) * 12));
        if (!doc->addFixture(f))
            continue;
        doc->monitorProperties()->setFixturePosition(
            f->id(), 0, 0, QVector3D(float(1000 + (i % cols) * 600), float(1000 + (i / cols) * 700), 5000.0f));
        f->setOwnChannelValues(values);
        out << f;
    }
    return out;
}

QByteArray featureValues(int gobo, int shutter, int frost, int cto, int dim = 255)
{
    QByteArray v(10, 0);
    v[0] = char(128); v[1] = char(200); v[2] = char(dim);
    v[3] = char(255); v[4] = char(255); v[5] = char(255);
    v[6] = char(gobo); v[7] = char(shutter); v[8] = char(frost); v[9] = char(cto);
    return v;
}

struct FrameStats { double medianMs = 0, p95Ms = 0, cpuMs = 0; };

/** @p frames repaints of @p w, @p between run before each (to dirty the frame) */
FrameStats timeFrames(QWidget *w, int frames, const std::function<void(int)> &between)
{
    QElapsedTimer wall;
    wall.start();
    QList<double> ms;
    const qint64 cpu0 = cpuNs(wall);
    for (int i = 0; i < frames; ++i)
    {
        between(i);
        QElapsedTimer one;
        one.start();
        w->repaint();
        ms << one.nsecsElapsed() / 1e6;
    }
    FrameStats s;
    s.cpuMs = double(cpuNs(wall) - cpu0) / 1e6 / frames;
    std::sort(ms.begin(), ms.end());
    s.medianMs = ms.at(ms.size() / 2);
    s.p95Ms = ms.at(qMin(int(ms.size()) - 1, int(ms.size() * 0.95)));
    return s;
}
}

/* The Studio small wins' frame costs (frost, CTO, strobe, label fields), the
   same cases on this branch and on the commit before it. A steady frost, a
   steady strobe rate and the label fields are worked out once, not per
   frame. Nothing is asserted but that they draw; tools/perf reads the report. */
void RenderPerf_Test::studioFeatureFrames()
{
    // Many frames to measure (the perf guard, or a pool run with --shots, which
    // brings the table back as studio-feature-frames.txt); the gate draws a few.
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    const int frames = (reporting() || !shotDir.isEmpty()) ? 40 : 3;
    QList<QPair<QString, double>> results;
    auto record = [&results](const QString &name, const FrameStats &s) {
        results << qMakePair(name + QStringLiteral("_median_ms"), s.medianMs)
                << qMakePair(name + QStringLiteral("_p95_ms"), s.p95Ms)
                << qMakePair(name + QStringLiteral("_cpu_ms"), s.cpuMs);
    };

    // 30 movers with a gobo, frost and CTO at mid values (the old code ignores
    // the last two: that is the comparison). The first value is wobbled so
    // every frame has something to draw.
    {
        Doc doc(nullptr, 2);
        doc.monitorProperties()->setGridSize(QVector3D(14, 8, 14));
        const QList<Fixture *> rig = featureRig(&doc, 30, featureValues(15, 15, 128, 128));
        StructureStudioView v(&doc, StructureStudioView::StageKind, 0);
        v.resize(1100, 700);
        v.reload();
        v.setPlane(StructureStudioView::Angled);
        v.setBeams(true);
        v.setLiveValues(true);
        v.m_liveTimer->stop();
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        auto wobble = [&](int i) {
            for (Fixture *f : rig)
                f->setOwnChannelValues(featureValues(15, 15, 128, 128, 250 + (i & 1) * 5));
        };
        v.repaint();
        record(QStringLiteral("studio_30_movers_gobo_frost_cto"), timeFrames(&v, frames, wobble));

        // 10 of them strobing at a mid rate.
        auto strobing = [&](int i) {
            int n = 0;
            for (Fixture *f : rig)
                f->setOwnChannelValues(featureValues(15, n++ < 10 ? 140 : 15, 128, 128, 250 + (i & 1) * 5));
        };
        v.m_opticsTime = -1.0;
        record(QStringLiteral("studio_10_of_30_strobing"), timeFrames(&v, frames, strobing));
        v.setLiveValues(false);
    }

    // 260 fixtures, the plot with every label field on.
    {
        Doc doc(nullptr, 8);
        doc.setMode(Doc::Design);
        doc.monitorProperties()->setGridSize(QVector3D(14, 8, 14));
        const QList<Fixture *> rig = featureRig(&doc, 260, featureValues(15, 15, 0, 0));
        QWidget parent;
        Monitor mon(&parent, &doc);
        parent.resize(1200, 800);
        parent.show();
        QVERIFY(QTest::qWaitForWindowExposed(&parent));
        MonitorGraphicsView *gv = mon.m_graphicsView;
        for (Fixture *f : rig)
            gv->addFixture(f->id(), QPointF(doc.monitorProperties()->fixturePosition(f->id(), 0, 0).x(),
                                            doc.monitorProperties()->fixturePosition(f->id(), 0, 0).y()));
        gv->showFixturesLabels(true);
        QCoreApplication::processEvents();
        auto dirty = [&](int i) {
            for (Fixture *f : rig)
                f->setOwnChannelValues(featureValues(15, 15, 0, 0, 250 + (i & 1) * 5));
            QCoreApplication::processEvents();
        };
        record(QStringLiteral("plot_260_labels_name"), timeFrames(gv->viewport(), frames, dirty));
#ifdef STUDIO_LABEL_FIELDS
        for (int i = 0; i < int(rig.size()); ++i)
        {
            doc.monitorProperties()->setFixtureUnit(rig.at(i)->id(), i + 1);
            doc.monitorProperties()->setFixtureChannel(rig.at(i)->id(), 100 + i);
        }
        doc.monitorProperties()->setLabelFields(255);
        gv->refreshFixtureLabels();
        QCoreApplication::processEvents();
        record(QStringLiteral("plot_260_labels_all_fields"), timeFrames(gv->viewport(), frames, dirty));
#endif
    }

    QStringList table;
    for (const auto &r : results)
        table << QString("%1 %2").arg(r.first, -44).arg(r.second, 10, 'f', 2);
    qInfo().noquote() << "Studio feature frames (ms, process CPU per frame):\n  " + table.join("\n  ");
    if (!shotDir.isEmpty())
    {
        QDir().mkpath(shotDir);
        QFile t(QDir(shotDir).filePath(QStringLiteral("studio-feature-frames.txt")));
        if (t.open(QIODevice::WriteOnly | QIODevice::Text))
            t.write(table.join("\n").toUtf8() + "\n");
    }
    const QString report = qEnvironmentVariable("QLC_PERF_REPORT");
    if (!report.isEmpty())
    {
        QFile f(report);
        QVERIFY2(f.open(QIODevice::Append | QIODevice::Text), qPrintable(report));
        QTextStream out(&f);
        for (const auto &r : results)
            out << r.first << "," << QString::number(r.second, 'f', 3) << "\n";
    }
}

/* Frost and CTO at steady values, the shutter open and no strobe: a still rig
   draws nothing on the live tick -- the strobe's repaint is for strobing
   fixtures only. And one strobing fixture does ask for frames. */
void RenderPerf_Test::anIdleRigWithFrostAndNoStrobeDrawsNothing()
{
    Doc doc(nullptr, 2);
    doc.monitorProperties()->setGridSize(QVector3D(14, 8, 14));
    const QList<Fixture *> rig = featureRig(&doc, 12, featureValues(15, 15, 128, 128));
    StructureStudioView v(&doc, StructureStudioView::StageKind, 0);
    v.resize(900, 600);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.setLiveValues(true);
    v.m_liveTimer->stop();
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.repaint();
    v.repaint();
    QVERIFY2(!v.liveTick(), "a still rig with frost and CTO asked for a frame");
    QVERIFY(!v.m_opticsAnimating);
#ifdef STUDIO_LABEL_FIELDS
    rig.first()->setOwnChannelValues(featureValues(15, 140, 128, 128));     // strobing
    v.repaint();
    QVERIFY(v.m_opticsAnimating);
#endif
}

/* Where a gobo's pool lands is kept while the beam stays put, and its rays are
   asked only of what stands in the beam: the picture is the same, to the
   pixel, as with every ray thrown afresh at everything -- the heads moving,
   still, and still with another gobo turned in. */
void RenderPerf_Test::keptGoboPoolsDrawTheSamePicture()
{
    Doc doc(nullptr, 2);
    MonitorProperties *props = doc.monitorProperties();
    props->setGridSize(QVector3D(14, 8, 14));
    // Risers, one of them turned, a flight of steps, and a cyc behind.
    struct { float x, y, w, d, h, turn; } decks[] = { { 1.0f, 1.0f, 4.0f, 2.0f, 0.4f, 0.0f },
                                                      { 5.0f, 1.0f, 4.0f, 2.0f, 0.8f, 0.0f },
                                                      { 9.5f, 2.0f, 3.0f, 2.0f, 0.6f, 30.0f } };
    for (const auto &k : decks)
    {
        StagePlatform *p = props->addPlatform();
        p->setOriginX(k.x); p->setOriginY(k.y);
        p->setWidth(k.w); p->setDepth(k.d); p->setHeight(k.h); p->setRotation(k.turn);
    }
    StagePlatform *steps = props->addPlatform();
    steps->setSteps(4, 0.2f, 0.35f, 2.0f);
    steps->setOriginX(5.0f); steps->setOriginY(3.2f);
    Scenery *cyc = props->addScenery();
    cyc->setOriginX(7.0f); cyc->setOriginY(0.4f); cyc->setWidth(12.0f); cyc->setHeight(5.0f);

    const QList<Fixture *> rig = featureRig(&doc, 12, featureValues(15, 15, 0, 0));
    for (int i = 0; i < rig.size(); ++i)
        props->setFixturePosition(rig.at(i)->id(), 0, 0,
                                  QVector3D(float(1500 + (i % 6) * 2000), i < 6 ? 2500.0f : 4500.0f, 5.0f));
    auto look = [&](int step, int gobo) {
        for (int i = 0; i < rig.size(); ++i)
        {
            QByteArray v = featureValues(gobo, 15, 0, 0);
            v[0] = char((i * 37 + step * 13) & 0xff);
            v[1] = char(90 + ((i * 23 + step * 7) % 76));
            rig.at(i)->setOwnChannelValues(v);
        }
    };

    StructureStudioView v(&doc, StructureStudioView::StageKind, 0);
    v.resize(900, 560);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setBeams(true);
    v.m_gpuWanted = false;                  // the CPU's picture: exact everywhere
    v.m_supersample = 1;
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    v.m_liveTimer->stop();
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending, 5000);

    const bool moveSpeedWas = StructureStudioView::s_moveSpeed;
    StructureStudioView::setMoveSpeed(false);       // there at once
    auto restore = qScopeGuard([moveSpeedWas]() {
        StructureStudioView::setMoveSpeed(moveSpeedWas);
        StructureStudioView::s_referenceThrows = false;
    });
    auto frame = [&](bool reference) {
        StructureStudioView::s_referenceThrows = reference;
        v.m_liveDirty = true;
        v.repaint();
        return v.grab().toImage();
    };
    int kept = 0, cut = 0;
    QStringList wrong;
    struct { int step, gobo; } looks[] = { { 0, 15 }, { 0, 15 }, { 0, 25 }, { 1, 25 }, { 2, 45 }, { 2, 35 }, { 3, 5 } };
    QList<QImage> fast;                     // in a row, so what is kept is used
    for (const auto &l : looks)
    {
        look(l.step, l.gobo);
        fast << frame(false);
        for (const auto &m : std::as_const(v.m_beamMeshes))
        {
            kept += l.gobo != 5;
            cut += int(m.edge.size());
        }
    }
    for (int i = 0; i < fast.size(); ++i)
    {
        look(looks[i].step, looks[i].gobo);
        if (frame(true) != fast.at(i))
            wrong << QString::number(i);
    }
    v.setLiveValues(false);
    QVERIFY2(wrong.isEmpty(), qPrintable("looks drawn otherwise: " + wrong.join(", ")));
    QVERIFY2(fast.at(1) != fast.at(2), "another gobo, the same picture");
    QVERIFY2(kept > 20 && cut > 1000, qPrintable(QString("%1 meshes, %2 corners cut").arg(kept).arg(cut)));
}

/* Where a tall riser's side meets the lower top beside it, the light on the
   two met but for a hair: single pixels between them stayed dark, a dotted
   line down the corner. */
void RenderPerf_Test::aPoolLeavesNoSeamInARisersCorner()
{
    Doc doc(nullptr, 2);
    MonitorProperties *props = doc.monitorProperties();
    props->setGridSize(QVector3D(8, 6, 6));
    struct { float x, h; } decks[] = { { 1.0f, 1.0f }, { 4.0f, 0.4f } };
    for (const auto &k : decks)
    {
        StagePlatform *p = props->addPlatform();
        p->setOriginX(k.x); p->setOriginY(1.0f);
        p->setWidth(3.0f); p->setDepth(3.0f); p->setHeight(k.h);
    }
    // Over the low riser: a head for the corner and one for the back edge, in turn.
    const QList<Fixture *> rig = featureRig(&doc, 2, featureValues(5, 15, 0, 0));
    props->setFixturePosition(rig.at(0)->id(), 0, 0, QVector3D(4600.0f, 2400.0f, 5.0f));
    props->setFixturePosition(rig.at(1)->id(), 0, 0, QVector3D(5400.0f, 1000.0f, 5.0f));

    StructureStudioView v(&doc, StructureStudioView::StageKind, 0);
    v.resize(1100, 700);
    v.reload();
    v.setPlane(StructureStudioView::Angled);
    v.setAngledView(30.0, 40.0);            // the tall one's side faces the eye
    v.setBeams(true);
    v.setHaze(0.0);
    v.m_gpuWanted = false;
    v.m_supersample = 1;
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(true);
    v.m_liveTimer->stop();
    QTRY_VERIFY_WITH_TIMEOUT(!v.m_settlePending, 5000);
    const bool moveSpeedWas = StructureStudioView::s_moveSpeed;
    StructureStudioView::setMoveSpeed(false);       // there at once
    auto restore = qScopeGuard([moveSpeedWas]() { StructureStudioView::setMoveSpeed(moveSpeedWas); });

    // The corner, and the back edge of the low riser with the lit floor behind.
    const QPair<QVector3D, QVector3D> lines[] = {
        { QVector3D(4.0f, 1.2f, 0.4f), QVector3D(4.0f, 3.8f, 0.4f) },
        { QVector3D(4.2f, 1.0f, 0.4f), QVector3D(6.8f, 1.0f, 0.4f) } };
    int asked[2] = { 0, 0 }, dark[2] = { 0, 0 };
    for (int step = 0; step < 80; ++step)
    {
        QByteArray values = featureValues(5, 15, 0, 0);
        values[0] = char(step * 3);
        values[1] = char(124 + step / 2 % 8);
        rig.at(step % 2)->setOwnChannelValues(values);
        rig.at(1 - step % 2)->setOwnChannelValues(featureValues(5, 15, 0, 0, 0));
        v.m_liveDirty = true;
        const QImage img = v.grab().toImage();
        const qreal dpr = img.devicePixelRatio();
        for (int l = 0; l < 2; ++l)
        {
            const QPointF from = v.w2s(lines[l].first) * dpr, to = v.w2s(lines[l].second) * dpr;
            const QPointF along = (to - from) / QLineF(from, to).length();
            // Across the edge, by the screen's axis it runs less along.
            const QPoint over = qAbs(along.x()) > qAbs(along.y()) ? QPoint(0, 1) : QPoint(1, 0);
            const int n = int(QLineF(from, to).length()) * 2;
            for (int i = 0; i <= n; ++i)
            {
                // Lit on either side: is it dark between?
                const QPoint at = (from + (to - from) * i / n).toPoint();
                const int least = qMin(qGreen(img.pixel(at - over * 4)), qGreen(img.pixel(at + over * 4)));
                if (least < 90)
                    continue;
                ++asked[l];
                int here = 255;
                for (int k = -2; k <= 2; ++k)
                    here = qMin(here, qGreen(img.pixel(at + over * k)));
                dark[l] += here < least - 25;
            }
        }
    }
    v.setLiveValues(false);
    const QString said = QString("%1 of %2 points in the corner and %3 of %4 on the back edge are darker than both sides")
                         .arg(dark[0]).arg(asked[0]).arg(dark[1]).arg(asked[1]);
    QVERIFY2(asked[0] > 1000 && asked[1] > 1000, qPrintable(said));
    QVERIFY2(dark[0] == 0 && dark[1] == 0, qPrintable(said));
}

/* Nothing asserted (see the class comment). QLC_PERF_REPS scales the
   frames (default 1: a quick pass for the gate). */
void RenderPerf_Test::cpuPerFrame()
{
    const int scale = qMax(1, qEnvironmentVariableIntValue("QLC_PERF_REPS"));
    QList<QPair<QString, double>> results;
    int step = 10;

    {
        StructureStudioView v(m_doc, StructureStudioView::StageKind, 0);
        v.resize(960, 600);
        v.reload();
        v.setPlane(StructureStudioView::Angled);
        v.setBeams(true);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.setLiveValues(true);
        v.m_liveTimer->stop();              // frames by hand below
        QCoreApplication::processEvents();

        // 1. An idle live tick: nothing changed, nothing drawn -- what an
        //    open rig view costs a show that stands still, 25 times a second.
        v.repaint();
        QVERIFY(!v.liveTick());
        results << qMakePair(QStringLiteral("gui_studio_idle_tick_240fx"),
                             nsPerOp([&v]() { v.liveTick(); }, 200 * scale));

        // 2. The angled view with beams, every fixture changed: a frame of
        //    a busy show.
        const int painted = v.paintCount();
        results << qMakePair(QStringLiteral("gui_studio_angled_frame_240fx"), nsPerOp([this, &v, &step]() {
            changeValues(++step);
            v.repaint();
        }, 3 * scale));
        QVERIFY(v.paintCount() > painted);

        // 3. The same rig in plan.
        v.setPlane(StructureStudioView::Top);
        v.repaint();
        results << qMakePair(QStringLiteral("gui_studio_plan_frame_240fx"), nsPerOp([this, &v, &step]() {
            changeValues(++step);
            v.repaint();
        }, 3 * scale));
        v.setLiveValues(false);
    }

    // 4. The Lighting Studio's 2D plot: every fixture changed, a frame.
    {
        QWidget parent;
        Monitor mon(&parent, m_doc);
        parent.resize(1000, 700);
        parent.show();
        QVERIFY(QTest::qWaitForWindowExposed(&parent));
        MonitorGraphicsView *gv = mon.m_graphicsView;
        QCoreApplication::processEvents();
        results << qMakePair(QStringLiteral("gui_plot2d_frame_240fx"), nsPerOp([this, gv, &step]() {
            changeValues(++step);
            QCoreApplication::processEvents();
            gv->viewport()->repaint();
        }, 5 * scale));
    }

    if (m_runningNsPerSec > 0)
        results << qMakePair(QStringLiteral("gui_studio_running_show_cpu_per_s_240fx"), m_runningNsPerSec);

    QStringList table;
    for (const auto &r : results)
        table << QString("%1 %2 ns").arg(r.first, -30).arg(r.second, 12, 'f', 0);
    qInfo().noquote() << "Drawing the rig, process CPU per frame (best batch):\n  " + table.join("\n  ");

    const QString report = qEnvironmentVariable("QLC_PERF_REPORT");
    if (!report.isEmpty())
    {
        QFile f(report);
        QVERIFY2(f.open(QIODevice::Append | QIODevice::Text), qPrintable(report));
        QTextStream out(&f);
        for (const auto &r : results)
            out << r.first << "," << QString::number(r.second, 'f', 1) << "\n";
    }
}

QTEST_MAIN(RenderPerf_Test)
