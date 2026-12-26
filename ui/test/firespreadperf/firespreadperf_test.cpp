/*
  Q Light Controller Plus
  firespreadperf_test.cpp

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
#include <cmath>
#include <functional>
#include <QApplication>
#include <QElapsedTimer>
#include <QScopeGuard>
#include <QDir>
#if defined(Q_OS_UNIX)
#include <time.h>
#endif

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "app.h"
#include "structurestudioview.h"
#include "monitorgraphicsview.h"
#include "monitor.h"
#include "effectinstance.h"
#undef private
#undef protected
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "monitorproperties.h"
#include "effectinstance.h"
#include "effectruns.h"
#include "qlcpalette.h"
#include "scenery.h"
#include "fixture.h"
#include "scene.h"
#include "fixturegroup.h"
#include "effectscriptrunner.h"
#include "doc.h"

#include "firespreadperf_test.h"

static QStringList g_report;
#define REPORT(...) do { const QString l = QString::asprintf(__VA_ARGS__); qInfo("%s", qPrintable(l)); g_report << l; } while (0)

namespace
{
/** The process's CPU time in ns: the view renders on a thread pool, and
 *  every thread's work is the frame's cost */
qint64 cpuNs(const QElapsedTimer &wall)
{
#if defined(Q_OS_UNIX) && defined(CLOCK_PROCESS_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) == 0)
        return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
    return wall.nsecsElapsed();
}

/* The kinds of light Branson put under the fire: the steps' pixel rows,
   the wall washers on the step tops, the pixel bars, the pars. */
bool underTheFire(const Fixture *fx)
{
    const QLCFixtureDef *def = fx->fixtureDef();
    if (def == nullptr)
        return false;
    static const QStringList models {
        QStringLiteral("Step Row 64 Heads"), QStringLiteral("Wall Washer Light Bar"),
        QStringLiteral("PL- 4003 1 Bar"), QStringLiteral("60W RGB Pixel Light Bar"),
        QStringLiteral("Best Par 50") };
    return models.contains(def->model());
}

void settle(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
}
}

void FireSpreadPerf_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures"));
    m_app->clearDocument();
    /* FIRE_PERF_SHOW: a show read where it is (never copied), its Fire
       Spread on the groups FIRE_PERF_GROUPS names (comma-separated) and
       its uplights (FIRE_PERF_UPLIGHTS) measured lit and dark. */
    const QString show = qEnvironmentVariable("FIRE_PERF_SHOW", QStringLiteral(STAGE_SHOW));
    QCOMPARE(m_app->loadXML(show), QFile::NoError);
    Doc *doc = m_app->doc();
    doc->resetModified();
    // The main drape open, as the stage is looked at (no curtain fixture driving it).
    foreach (Scenery *sc, doc->monitorProperties()->sceneries())
        if (sc != nullptr && sc->hasState())
        {
            sc->setDriverFixture(Scenery::invalidId());
            sc->setState(Scenery::Open);
        }

    Scene *look = new Scene(doc);
    QVERIFY(doc->addFunction(look));
    int heads = 0, fixtures = 0;
    const QStringList groups = qEnvironmentVariable("FIRE_PERF_GROUPS").split(QLatin1Char(','), Qt::SkipEmptyParts);
    const QStringList uplights = qEnvironmentVariable("FIRE_PERF_UPLIGHTS").split(QLatin1Char(','), Qt::SkipEmptyParts);
    QSet<quint32> chosen;
    for (FixtureGroup *g : doc->fixtureGroups())
    {
        if (groups.contains(g->name()) || uplights.contains(g->name()))
            for (quint32 id : g->fixtureList())
                chosen << id;
        if (uplights.contains(g->name()))
            for (quint32 id : g->fixtureList())
                m_uplights << id;
    }
    for (Fixture *fx : doc->fixtures())
    {
        fx->setOwnChannelValues(QByteArray(int(fx->channels()), 0));
        if (groups.isEmpty() ? !underTheFire(fx) : !chosen.contains(fx->id()))
            continue;
        look->addFixture(fx->id());
        m_lookFixtures << fx->id();
        heads += fx->heads();
        ++fixtures;
    }
    QLCPalette *fire = new QLCPalette(QLCPalette::Effect, doc);
    fire->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
    // His: Edge 0.354, the default 8 s spread, looping (it keeps burning).
    fire->setEffectParamValue(QStringLiteral("edge"), 0.354);
    fire->setEffectParamValue(QStringLiteral("seed"), 327.0);
    fire->setEffectParamValue(EffectRuns::runsKey(), 0);
    QVERIFY(doc->addPalette(fire));
    look->addPalette(fire->id());
    m_fire = new EffectInstance(doc, look->id(), fire->id());
    QVERIFY2(m_fire->isValid(), qPrintable(m_fire->error()));
    // FIRE_OBJECTS=1: answers as objects, as before "Answers as numbers" (by hand, to compare).
    m_fire->m_numberAnswers = qEnvironmentVariableIsEmpty("FIRE_OBJECTS");
    REPORT("Fire Spread over %d fixtures, %d heads", fixtures, heads);
    REPORT("(%d of them uplights)", int(m_uplights.size()));
    QVERIFY(heads > 5000);
}

void FireSpreadPerf_Test::cleanupTestCase()
{
    delete m_fire;
    m_fire = nullptr;
    if (m_app != nullptr)
    {
        m_app->doc()->resetModified();
        delete m_app;
        m_app = nullptr;
    }
}

int FireSpreadPerf_Test::tickTo(qint64 ms, double *tickMs, double *applyMs)
{
    QElapsedTimer wall;
    wall.start();
    m_fire->setOffStageClock(ms);
    const qint64 t0 = wall.nsecsElapsed();
    m_fire->runTick();
    const QList<EffectInstance::DmxWrite> writes = m_fire->dmxWrites();
    const qint64 t1 = wall.nsecsElapsed();
    for (auto it = m_universes.begin(); it != m_universes.end(); ++it)
        it.value().fill(char(0));
    for (const EffectInstance::DmxWrite &w : writes)
    {
        QByteArray &u = m_universes[w.universeId];
        if (u.isEmpty())
            u = QByteArray(512, char(0));
        if (w.addr >= 0 && w.addr < 512)
            u[w.addr] = char(w.value);
    }
    int changed = 0;
    for (Fixture *fx : m_app->doc()->fixtures())
    {
        if (m_uplightsDark && m_uplights.contains(fx->id()))
        {
            fx->setOwnChannelValues(QByteArray(int(fx->channels()), 0));
            continue;
        }
        const auto it = m_universes.constFind(int(fx->universe()));
        if (it != m_universes.constEnd() && fx->setChannelValues(it.value()))
            ++changed;
    }
    const qint64 t2 = wall.nsecsElapsed();
    if (tickMs)
        *tickMs = (t1 - t0) / 1e6;
    if (applyMs)
        *applyMs = (t2 - t1) / 1e6;
    return changed;
}

void FireSpreadPerf_Test::costsWhileTheFireSpreads()
{
    if (qEnvironmentVariableIsEmpty("FIRE_PERF") && qEnvironmentVariableIsEmpty("FIRE_PERF_SHOW"))
        QSKIP("the full measurement runs by hand: FIRE_PERF=1 (or FIRE_PERF_SHOW=<show>)");
    Doc *doc = m_app->doc();
    const bool moveSpeed = StructureStudioView::moveSpeed();
    StructureStudioView::setMoveSpeed(false);
    auto restore = qScopeGuard([moveSpeed]() { StructureStudioView::setMoveSpeed(moveSpeed); });

    // (a) The effect's own tick, and (c) the values reaching the fixtures.
    tickTo(0);
    double spreadTick = 0, spreadApply = 0, burnTick = 0, burnApply = 0;
    int spreadChanged = 0, burnChanged = 0, n = 0;
    for (qint64 ms = 1000; ms <= 7000; ms += 500, ++n)
    {
        double tk = 0, ap = 0;
        spreadChanged += tickTo(ms, &tk, &ap);
        spreadTick += tk;
        spreadApply += ap;
    }
    spreadTick /= n; spreadApply /= n; spreadChanged /= n;
    n = 0;
    for (qint64 ms = 12000; ms <= 15000; ms += 500, ++n)
    {
        double tk = 0, ap = 0;
        burnChanged += tickTo(ms, &tk, &ap);
        burnTick += tk;
        burnApply += ap;
    }
    burnTick /= n; burnApply /= n; burnChanged /= n;
    REPORT("effect tick: spreading %.2f ms, burning %.2f ms", spreadTick, burnTick);
    REPORT("values to fixtures (no view): spreading %.2f ms (%d fixtures changed), burning %.2f ms (%d)",
          spreadApply, spreadChanged, burnApply, burnChanged);

    // (c) with the Lighting Studio's 2D plot listening to every fixture.
    {
        // The App's own Lighting Studio (one at a time), its plot open.
        QWidget parent;
        Monitor *mon = Monitor::instance();
        QScopedPointer<Monitor> made;
        if (mon == nullptr)
        {
            made.reset(new Monitor(&parent, doc));
            mon = made.data();
        }
        QWidget *shown = mon->window();
        shown->resize(1000, 700);
        shown->show();
        QVERIFY(QTest::qWaitForWindowExposed(shown));
        QVERIFY(mon->m_graphicsView != nullptr);
        settle(200);
        double sp = 0, bu = 0;
        int k = 0;
        for (qint64 ms = 1000; ms <= 7000; ms += 1000, ++k)
        {
            double ap = 0;
            tickTo(ms, nullptr, &ap);
            sp += ap;
        }
        sp /= k;
        k = 0;
        for (qint64 ms = 12000; ms <= 15000; ms += 1000, ++k)
        {
            double ap = 0;
            tickTo(ms, nullptr, &ap);
            bu += ap;
        }
        bu /= k;
        REPORT("values to fixtures with the 2D plot open: spreading %.2f ms, burning %.2f ms", sp, bu);
    }

    // (b) A frame of the Rig Overview (45°, centre stage, beams, Live).
    StructureStudioView v(doc, StructureStudioView::StageKind, 0);
    v.setLocked(true);
    v.setLiveValues(true);
    v.setAmbient(0.0);
    v.setPlane(StructureStudioView::Angled);
    v.setStandOnCentreStage(true);
    v.resize(1440, 900);
    v.reload();
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setLiveValues(false);                 // the frames are drawn here, by hand
    settle(100);

    QElapsedTimer wall;
    wall.start();
    auto frameMs = [&](qint64 ms) {
        tickTo(ms);
        v.m_liveDirty = true;
        v.m_valueFrame = true;              // as a live value frame is drawn
        v.m_lastValueAt.start();
        const qint64 c0 = cpuNs(wall);
        const qint64 w0 = wall.nsecsElapsed();
        v.repaint();
        return QPair<double, double>((cpuNs(wall) - c0) / 1e6, (wall.nsecsElapsed() - w0) / 1e6);
    };
    for (int pass = 0; pass < (m_uplights.isEmpty() ? 2 : 3); ++pass)
    {
        const bool beams = pass != 1;
        m_uplightsDark = pass == 2;
        v.setBeams(beams);
        frameMs(500);                       // warm
        double sc = 0, sw = 0, bc = 0, bw = 0;
        int k = 0;
        for (qint64 ms = 1000; ms <= 7000; ms += 2000, ++k)
        {
            const auto f = frameMs(ms);
            sc += f.first; sw += f.second;
        }
        sc /= k; sw /= k;
        k = 0;
        for (qint64 ms = 12000; ms <= 14000; ms += 2000, ++k)
        {
            const auto f = frameMs(ms);
            bc += f.first; bw += f.second;
        }
        bc /= k; bw /= k;
        REPORT("rig overview frame, beams %s%s: spreading %.1f ms CPU (%.1f wall), burning %.1f ms CPU (%.1f wall)",
              beams ? "on" : "off", m_uplightsDark ? ", uplights dark" : "", sc, sw, bc, bw);
    }
    m_uplightsDark = false;
    v.setLiveValues(false);

    /* (a) in its parts: the script's own tick, the rest of the instance's
       tick (the heads in, the answers out), the publish, a GC. */
    {
        EffectInstance *in = m_fire;
        double cellsMs = 0, buildMs = 0, callMs = 0, parseMs = 0, gcMs = 0;
        int k = 0;
        for (qint64 ms = 1000; ms <= 7000; ms += 500, ++k)
        {
            in->setOffStageClock(ms);
            QElapsedTimer t;
            t.start();
            int cols = 1, rows = 1;
            const QList<EffectInstance::EffectCell> cells = in->effectiveCells(cols, rows);
            const qint64 a = t.nsecsElapsed();
            QJSValue fixtures = in->buildFixturesArray(cells, cols, rows);
            QJSValue inputs = in->buildInputsObject();
            QJSValue palettes = in->buildPalettesObject();
            QJSValue params = in->buildParamsObject();
            QJSValue data = in->buildDataChannelsObject();
            const qint64 b = t.nsecsElapsed();
            QJSValue result = in->m_script.callTick(fixtures, inputs, palettes, params, in->m_state, data,
                                                     in->m_numberAnswers);
            const qint64 c = t.nsecsElapsed();
            const QList<EffectInstance::DmxWrite> w = in->parseIntents(result, cells);
            const qint64 d = t.nsecsElapsed();
            in->collectGarbage();
            const qint64 e = t.nsecsElapsed();
            cellsMs += a / 1e6; buildMs += (b - a) / 1e6; callMs += (c - b) / 1e6;
            parseMs += (d - c) / 1e6; gcMs += (e - d) / 1e6;
            QVERIFY(!w.isEmpty());
        }
        REPORT("spreading tick in parts: cells %.2f, heads in %.2f, script %.2f, answers out %.2f, a GC %.2f ms",
               cellsMs / k, buildMs / k, callMs / k, parseMs / k, gcMs / k);
    }

    /* (a) as the app runs it: the look playing, the MasterTimer on its own
       thread, and the effect runner's tick -- every effect's script, then
       its writes published -- on this (the GUI) thread, where the rig view
       paints too. A 2 s spread, then the fire burning. */
    {
        QLCPalette *fast = new QLCPalette(QLCPalette::Effect, doc);
        fast->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
        fast->setEffectParamValue(QStringLiteral("edge"), 0.354);
        fast->setEffectParamValue(QStringLiteral("seed"), 327.0);
        fast->setEffectParamValue(QStringLiteral("spreadTime"), 2.0);
        fast->setEffectParamValue(EffectRuns::runsKey(), 0);
        QVERIFY(doc->addPalette(fast));
        Scene *look = new Scene(doc);
        QVERIFY(doc->addFunction(look));
        for (quint32 fid : std::as_const(m_lookFixtures))
            look->addFixture(fid);
        look->addPalette(fast->id());
        EffectScriptRunner *runner = doc->effectScriptRunner();
        QVERIFY(runner != nullptr);
        look->start(doc->masterTimer(), FunctionParent::master());
        QTRY_VERIFY_WITH_TIMEOUT(runner->instanceForPalette(fast->id()) != nullptr, 3000);
        runner->m_tickTimer.stop();         // its ticks by hand, timed
        runner->instanceForPalette(fast->id())->m_numberAnswers = m_fire->m_numberAnswers;
        QElapsedTimer run;
        run.start();
        double sp = 0, spMax = 0, bu = 0, buMax = 0;
        int spN = 0, buN = 0;
        while (run.elapsed() < 3200)
        {
            const qint64 at = run.elapsed();
            QElapsedTimer f;
            f.start();
            runner->slotTick();
            const double ms = f.nsecsElapsed() / 1e6;
            if (at > 200 && at < 1900) { sp += ms; spMax = qMax(spMax, ms); ++spN; }
            else if (at > 2500) { bu += ms; buMax = qMax(buMax, ms); ++buN; }
            while (f.elapsed() < 20)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 2);
        }
        REPORT("effect runner tick (script + publish + GC, GUI thread): spreading %.2f ms (max %.2f, %d ticks), burning %.2f ms (max %.2f, %d ticks)",
               spN ? sp / spN : 0.0, spMax, spN, buN ? bu / buN : 0.0, buMax, buN);
        runner->m_tickTimer.start();
        look->stop(FunctionParent::master());
        settle(300);
    }

    if (qEnvironmentVariableIsSet("FIRE_PERF_REPORT"))
        QFAIL(qPrintable(g_report.join(QStringLiteral(" | "))));
}

/* Before the front reaches them, Fire Spread leaves thousands of heads to
   what is under them: their answers say nothing, and reading one costs
   next to nothing -- not a head's channels looked up for each, as a burning
   head's are. Old code: an unreached head cost about half a burning one. */
void FireSpreadPerf_Test::anUnreachedHeadCostsNothingToRead()
{
    EffectInstance *in = m_fire;
    auto answersAt = [in](qint64 ms, QList<EffectInstance::EffectCell> &cells, QJSValue &result) {
        in->setOffStageClock(ms);
        int cols = 1, rows = 1;
        cells = in->effectiveCells(cols, rows);
        QJSValue fixtures = in->buildFixturesArray(cells, cols, rows);
        result = in->m_script.callTick(fixtures, in->buildInputsObject(), in->buildPalettesObject(),
                                       in->buildParamsObject(), in->m_state, in->buildDataChannelsObject());
    };
    auto readMs = [in](const QJSValue &result, const QList<EffectInstance::EffectCell> &cells, int *writes) {
        double best = -1;
        for (int i = 0; i < 15; ++i)
        {
            QElapsedTimer t;
            t.start();
            const QList<EffectInstance::DmxWrite> w = in->parseIntents(result, cells);
            const double ms = t.nsecsElapsed() / 1e6;
            *writes = int(w.size());
            if (best < 0 || ms < best)
                best = ms;
        }
        return best;
    };
    QList<EffectInstance::EffectCell> cells;
    QJSValue dark, burning;
    answersAt(0, cells, dark);
    int darkWrites = 0, burningWrites = 0;
    const double darkMs = readMs(dark, cells, &darkWrites);
    answersAt(12000, cells, burning);
    const double burningMs = readMs(burning, cells, &burningWrites);
    REPORT("reading %d answers: none reached %.2f ms (%d writes), all burning %.2f ms (%d writes)",
           int(cells.size()), darkMs, darkWrites, burningMs, burningWrites);
    // The point, counted rather than timed: unreached heads write almost
    // nothing. The time is only a backstop -- a ratio of two few-ms
    // timings is skewed by a busy host (0.33 against 0.25 on val and on
    // CI's macOS runner, 2026-11-24), so it asks only that they read faster.
    QVERIFY(darkWrites < burningWrites / 20);
    QVERIFY2(darkMs < burningMs,
             qPrintable(QString("the unreached heads took %1 ms to read, the burning ones %2 ms")
                            .arg(darkMs).arg(burningMs)));
}

/* This thread's CPU time, in ns (EffectInstance_Test's matrix budget
   counts the same way: a busy gate host swells wall-clock time). */
static qint64 threadCpuNs(const QElapsedTimer &wall)
{
#if defined(Q_OS_UNIX) && defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
        return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
    return wall.nsecsElapsed();
}

/* The cost CoupDeGras-0.2 showed (2026-12-17): its Fire Spread, burning
   over 23,000 channels, took 7-8 ms of every 20 ms engine tick on the GUI
   thread in an optimised build (dink), 36-39% of it, and with the 2D plot
   drawing too the thread was full. Fire Spread over this rig is the
   gate's stand-in for it: a change that makes the script or the host's
   reading of it (parseIntents(), buildFixturesArray()) slower shows here,
   and a host that writes a channel twice shows as more writes than the
   look has channels. */
void FireSpreadPerf_Test::theBurningRigFitsTheEngineTick()
{
    Doc *doc = m_app->doc();
    int channels = 0;
    for (quint32 id : m_lookFixtures)
        if (Fixture *fx = doc->fixture(id))
            channels += int(fx->channels());
    QVERIFY(channels > 0);

    m_fire->setOffStageClock(12000);
    m_fire->runTick();                      // burning everywhere
    const int writes = int(m_fire->dmxWrites().size());
    QVERIFY2(writes > channels / 4, qPrintable(QString("only %1 writes over %2 channels").arg(writes).arg(channels)));
    QVERIFY2(writes <= channels, qPrintable(QString("%1 writes a tick over %2 channels").arg(writes).arg(channels)));

#ifdef __OPTIMIZE__
    const double defaultBudget = 12.0;
#else
    const double defaultBudget = 48.0;      // x4 unoptimised, as M1380's
#endif
    const double budget = qEnvironmentVariableIsSet("QLC_FIRE_BUDGET_MS")
        ? qEnvironmentVariable("QLC_FIRE_BUDGET_MS").toDouble()
        : defaultBudget * (qEnvironmentVariableIsSet("QLC_SLOW_BUILD") ? 3.0 : 1.0);
    const int ticks = 10;
    QElapsedTimer clock;
    clock.start();
    double ms = 0;
    qint64 at = 12000;
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        const qint64 from = threadCpuNs(clock);
        for (int i = 0; i < ticks; ++i)
        {
            at += 20;
            m_fire->setOffStageClock(at);
            m_fire->runTick();
        }
        const double run = double(threadCpuNs(clock) - from) / 1e6 / ticks;
        ms = attempt == 0 ? run : qMin(ms, run);
        if (budget <= 0 || ms <= budget)
            break;
    }
    REPORT("burning: %.2f ms CPU a tick, %d writes over %d channels (budget %.0f ms)", ms, writes, channels, budget);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty())
    {
        QFile f(dir + QStringLiteral("/firespread-tick.txt"));
        if (f.open(QIODevice::Append | QIODevice::Text))
            f.write(QString::asprintf("%s: burning %.2f ms CPU a tick, %d writes over %d channels (budget %.0f ms)\n",
                                      defaultBudget > 12.0 ? "unoptimised" : "optimised", ms, writes, channels, budget).toUtf8());
    }
    if (budget > 0)
        QVERIFY2(ms <= budget, qPrintable(QString("a burning tick took %1 ms of CPU (budget %2 ms)").arg(ms, 0, 'f', 2).arg(budget)));
}

void FireSpreadPerf_Test::theBurningRigReachesTheFadersInTime()
{
    Doc *doc = m_app->doc();
    EffectScriptRunner *runner = doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    m_fire->setOffStageClock(12000);
    m_fire->runTick();                      // burning everywhere
    const QList<EffectInstance::DmxWrite> burning = m_fire->dmxWrites();
    QVERIFY(burning.size() > 10000);

#ifdef __OPTIMIZE__
    const double defaultBudget = 4.0;
#else
    /* Unoptimised it is reported, not judged: this is container and hash
       work, which an unoptimised build slows by far more than the x4 the
       script's tick takes (23 ms on brm2's Werror leg, 2026-12-19, for 2.7
       optimised). The optimised leg holds the budget. */
    const double defaultBudget = 0.0;
#endif
    const double budget = qEnvironmentVariableIsSet("QLC_FIRE_DMX_BUDGET_MS")
        ? qEnvironmentVariable("QLC_FIRE_DMX_BUDGET_MS").toDouble()
        : defaultBudget * (qEnvironmentVariableIsSet("QLC_SLOW_BUILD") ? 3.0 : 1.0);

    /* The runner's publish of it: the instance among its own for a while
       (as a playing look's is), taken back after. */
    {
        QMutexLocker l(&runner->m_instanceMutex);
        runner->m_instances.append(m_fire);
    }
    auto takeBack = qScopeGuard([runner, this]() {
        QMutexLocker l(&runner->m_instanceMutex);
        runner->m_instances.removeAll(m_fire);
    });
    const int ticks = 10;
    QElapsedTimer clock;
    clock.start();
    double publishMs = 0;
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        const qint64 from = threadCpuNs(clock);
        for (int i = 0; i < ticks; ++i)
            runner->publishWrites();
        const double run = double(threadCpuNs(clock) - from) / 1e6 / ticks;
        publishMs = attempt == 0 ? run : qMin(publishMs, run);
    }

    /* Its writeDMX(), as the MasterTimer calls it every tick: the same
       frame each time, which it turns into fade channels again. */
    QList<Universe *> universes = doc->inputOutputMap()->claimUniverses();
    double dmxMs = 0;
    int channels = 0;
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        const qint64 from = threadCpuNs(clock);
        for (int i = 0; i < ticks; ++i)
            runner->writeDMX(doc->masterTimer(), universes);
        const double run = double(threadCpuNs(clock) - from) / 1e6 / ticks;
        dmxMs = attempt == 0 ? run : qMin(dmxMs, run);
        if (budget <= 0 || dmxMs <= budget)
            break;
    }
    for (auto it = runner->m_faders.constBegin(); it != runner->m_faders.constEnd(); ++it)
        if (!it.value().isNull())
            channels += int(it.value()->channels().size());
    // What a burning frame leaves on the faders: one fade channel a write.
    const QList<EffectInstance::DmxWrite> composed = EffectScriptRunner::composeWrites(burning);
    for (auto it = runner->m_faders.begin(); it != runner->m_faders.end(); ++it)
    {
        const int idx = it.key() & ~EffectScriptRunner::kHeldFader;
        if (!it.value().isNull() && idx >= 0 && idx < universes.size())
            universes.at(idx)->dismissFader(it.value());
    }
    runner->m_faders.clear();
    doc->inputOutputMap()->releaseUniverses(false);
    {
        QMutexLocker l(&runner->m_writesMutex);
        runner->m_publishedWrites.clear();
    }

    REPORT("burning on the engine side: publish %.2f ms (GUI), writeDMX %.2f ms CPU a tick (MasterTimer), "
           "%d writes, %d fade channels (budget %.0f ms)",
           publishMs, dmxMs, int(burning.size()), channels, budget);
    QCOMPARE(channels, int(composed.size()));
    if (budget > 0)
        QVERIFY2(dmxMs <= budget, qPrintable(QString("a burning writeDMX took %1 ms of CPU (budget %2 ms)")
                                             .arg(dmxMs, 0, 'f', 2).arg(budget)));
}

namespace
{
/* The answers @p in gives at @p ms: one intent a cell (@p cells). */
QJSValue answersAt(EffectInstance *in, qint64 ms, QList<EffectInstance::EffectCell> &cells)
{
    in->setOffStageClock(ms);
    int cols = 1, rows = 1;
    cells = in->effectiveCells(cols, rows);
    QJSValue fixtures = in->buildFixturesArray(cells, cols, rows);
    return in->m_script.callTick(fixtures, in->buildInputsObject(), in->buildPalettesObject(),
                                 in->buildParamsObject(), in->m_state, in->buildDataChannelsObject());
}

/* A head's brightness: its colour's sum (the fire's colour rises with its
   flame) times its dimmer; a head of level only, its dimmer. */
double brightness(const QJSValue &o)
{
    const QJSValue d = o.property("dimmer");
    double sum = 0;
    bool colour = false;
    for (const char *k : { "r", "g", "b", "w" })
    {
        const QJSValue v = o.property(k);
        if (!v.isUndefined())
        {
            colour = true;
            sum += v.toNumber();
        }
    }
    const double dim = d.isUndefined() ? 1.0 : d.toNumber();
    return colour ? sum * dim : dim * 255.0;
}

/* How alike neighbouring heads' flicker is, from @p fromMs for 20 s at 5
   frames a second: the mean correlation of their brightness over time,
   each pixel with the next of the same fixture (@p pixelR) and each
   fixture's last head with the next fixture's first (@p fixtureR).
   Independent flames average about 0; a flicker whose phase steps evenly
   with the head (a wave along the heads' order) is far from it. @p frame,
   when given, is called with each frame's answers. */
struct Likeness { double pixelR = 0, fixtureR = 0; int pixelPairs = 0, fixturePairs = 0; };
Likeness neighboursAlike(EffectInstance *in, qint64 fromMs,
                         const std::function<void(qint64, const QJSValue &,
                                                  const QList<EffectInstance::EffectCell> &)> &frame = {})
{
    QList<EffectInstance::EffectCell> cells;
    QList<QVector<double>> frames;
    for (qint64 ms = fromMs; ms < fromMs + 20000; ms += 200)
    {
        const QJSValue result = answersAt(in, ms, cells);
        QVector<double> f(cells.size());
        for (int i = 0; i < cells.size(); ++i)
            f[i] = brightness(result.property(quint32(i)));
        frames << f;
        if (frame)
            frame(ms, result, cells);
    }
    Likeness l;
    const int n = int(cells.size());
    const int T = int(frames.size());
    double pixelSum = 0, fixtureSum = 0;
    for (int i = 0; i + 1 < n; ++i)
    {
        double ma = 0, mb = 0;
        for (int t = 0; t < T; ++t) { ma += frames[t][i]; mb += frames[t][i + 1]; }
        ma /= T; mb /= T;
        double ab = 0, aa = 0, bb = 0;
        for (int t = 0; t < T; ++t)
        {
            const double a = frames[t][i] - ma, b = frames[t][i + 1] - mb;
            ab += a * b; aa += a * a; bb += b * b;
        }
        if (aa < 1e-9 || bb < 1e-9)
            continue;                           // steady (a relay): no flicker to compare
        const double r = ab / std::sqrt(aa * bb);
        if (cells.at(i).fixtureId == cells.at(i + 1).fixtureId)
        {
            pixelSum += r;
            ++l.pixelPairs;
        }
        else
        {
            fixtureSum += r;
            ++l.fixturePairs;
        }
    }
    l.pixelR = l.pixelPairs ? pixelSum / l.pixelPairs : 0;
    l.fixtureR = l.fixturePairs ? fixtureSum / l.fixturePairs : 0;
    return l;
}
}

/* Burning, Fire Spread is a fire: each head -- each pixel of a bar -- with
   its own flicker. Old code gave head i the flame seed i * 1.618, so every
   head's flicker was the one before it a fixed phase on: travelling waves
   along the heads' order, read on the Rig Overview as bands and diagonal
   stripes across the bars and the rig, never fire. Measured: how alike two
   neighbouring heads' flicker is over 20 s of burning (old code about 0.65
   for every pair; independent flames average about 0). The frames, and
   each head's values, go to QLC_SHOT_DIR when it is set. */
void FireSpreadPerf_Test::numberAnswersWriteWhatObjectsDid_data()
{
    QTest::addColumn<int>("colours");           // 0 fire, 1 or 2 look colours (Front and Behind)
    QTest::addColumn<int>("fireIntensity");     // under 100: ownLevel() on every head
    QTest::addColumn<double>("edge");
    QTest::newRow("fire") << 0 << 100 << 0.354;
    QTest::newRow("fire, its own level") << 0 << 60 << 0.354;
    QTest::newRow("fire, no edge") << 0 << 100 << 0.0;
    QTest::newRow("front, fire behind") << 1 << 100 << 0.354;
    QTest::newRow("front and behind") << 2 << 100 << 0.354;
    QTest::newRow("front and behind, its own level") << 2 << 70 << 0.354;
}

void FireSpreadPerf_Test::numberAnswersWriteWhatObjectsDid()
{
    /* Fire Spread answers as numbers to a host that reads them
       (EFFECTSCRIPT_API.md "Answers as numbers"), objects to one that
       doesn't: on the whole stage rig (pixels, white pixels, movers,
       colour wheels, relays), as it kindles, catches, flares and burns,
       the same DMX either way. */
    QFETCH(int, colours);
    QFETCH(int, fireIntensity);
    QFETCH(double, edge);
    Doc *doc = m_app->doc();
    Scene *look = new Scene(doc);
    QVERIFY(doc->addFunction(look));
    for (quint32 id : m_lookFixtures)
        look->addFixture(id);
    QList<quint32> made;
    const QColor cols[] = { QColor(0, 80, 255), QColor(200, 0, 160) };
    for (int c = 0; c < colours; ++c)
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, doc);
        p->setValue(cols[c]);
        QVERIFY(doc->addPalette(p));
        made << p->id();
    }
    QLCPalette *fire = new QLCPalette(QLCPalette::Effect, doc);
    fire->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
    fire->setEffectParamValue(QStringLiteral("edge"), edge);
    fire->setEffectParamValue(QStringLiteral("seed"), 327.0);
    fire->setEffectParamValue(QStringLiteral("colours"), colours > 0 ? 1 : 0);
    fire->setEffectParamValue(QStringLiteral("fireIntensity"), fireIntensity);
    fire->setEffectParamValue(EffectRuns::runsKey(), 0);
    QVERIFY(doc->addPalette(fire));
    made << fire->id();
    for (quint32 id : made)
        look->addPalette(id);
    auto cleanup = qScopeGuard([&]() {
        doc->deleteFunction(look->id());
        for (quint32 id : made)
            doc->deletePalette(id);
    });

    EffectInstance numbers(doc, look->id(), fire->id());
    EffectInstance objects(doc, look->id(), fire->id());
    QVERIFY2(numbers.isValid(), qPrintable(numbers.error()));
    objects.m_numberAnswers = false;

    auto key = [](const EffectInstance::DmxWrite &w) {
        return QString::asprintf("%u/%d.%d=%d r%d s%d x%.5f b%d m%d h%d", w.fixtureId, w.universeId, w.addr,
                                 int(w.value), int(w.replace), int(w.snap), double(w.scale), int(w.base),
                                 int(w.multiply), int(w.htp));
    };
    int compared = 0, lit = 0;
    size_t sum = 0;
    for (qint64 ms = 0; ms <= 13000; ms += 650)
    {
        numbers.setOffStageClock(ms);
        objects.setOffStageClock(ms);
        numbers.runTick();
        objects.runTick();
        // The answers were numbers on one side and objects on the other.
        if (ms == 0)
        {
            QVERIFY(numbers.m_state.property("_answers").isObject());
            QVERIFY(objects.m_state.property("_answers").isUndefined());
        }
        QStringList a, b;
        for (const EffectInstance::DmxWrite &w : numbers.dmxWrites())
            a << key(w);
        for (const EffectInstance::DmxWrite &w : objects.dmxWrites())
            b << key(w);
        if (a != b)
        {
            int at = 0;
            while (at < qMin(a.size(), b.size()) && a.at(at) == b.at(at))
                ++at;
            QFAIL(qPrintable(QString("at %1 ms: %2 writes as numbers, %3 as objects; first apart #%4: %5 vs %6")
                             .arg(ms).arg(a.size()).arg(b.size()).arg(at)
                             .arg(at < a.size() ? a.at(at) : QString("-"))
                             .arg(at < b.size() ? b.at(at) : QString("-"))));
        }
        compared += a.size();
        lit += a.isEmpty() ? 0 : 1;
        sum = qHash(a.join(QLatin1Char(';')), sum);
    }
    QVERIFY2(lit >= 15, qPrintable(QString("only %1 ticks wrote anything").arg(lit)));
    REPORT("%d writes the same as numbers and as objects (%zx)", compared, sum);
}

void FireSpreadPerf_Test::theBurningRigFlickersHeadByHead()
{
    EffectInstance *in = m_fire;
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    QFile dump;
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        dump.setFileName(QDir(dir).filePath(QStringLiteral("firespread-heads.csv")));
        QVERIFY(dump.open(QIODevice::WriteOnly | QIODevice::Truncate));
        dump.write("t,fixture,model,head,r,g,b,w,dimmer\n");
    }
    auto dumpFrame = [&](qint64 ms, const QJSValue &result, const QList<EffectInstance::EffectCell> &cells) {
        if (!dump.isOpen() || (ms != 3000 && ms != 12000 && ms != 12400))
            return;
        for (int i = 0; i < cells.size(); ++i)
        {
            const QJSValue o = result.property(quint32(i));
            const Fixture *fx = m_app->doc()->fixture(cells.at(i).fixtureId);
            auto v = [&](const char *k) {
                const QJSValue x = o.property(k);
                return x.isUndefined() ? QString() : QString::number(x.toNumber());
            };
            dump.write(QStringLiteral("%1,%2,%3,%4,%5,%6,%7,%8,%9\n")
                           .arg(ms / 1000.0).arg(cells.at(i).fixtureId)
                           .arg(fx && fx->fixtureDef() ? fx->fixtureDef()->model() : QString())
                           .arg(cells.at(i).head).arg(v("r"), v("g"), v("b"), v("w"), v("dimmer"))
                           .toUtf8());
        }
    };

    // Mid-spread, for the dump; then 20 s of the rig fully burning.
    {
        QList<EffectInstance::EffectCell> cells;
        dumpFrame(3000, answersAt(in, 3000, cells), cells);
    }
    const Likeness like = neighboursAlike(in, 12000, dumpFrame);
    dump.close();
    const double pixelR = like.pixelR, fixtureR = like.fixtureR;
    REPORT("burning, neighbours alike: pixels %.2f (%d pairs), fixtures %.2f (%d pairs)",
           pixelR, like.pixelPairs, fixtureR, like.fixturePairs);
    QVERIFY(like.pixelPairs > 1000);

    // The Rig Overview, looked at from the front at 45° and from above.
    if (!dir.isEmpty())
    {
        StructureStudioView v(m_app->doc(), StructureStudioView::StageKind, 0);
        v.setLocked(true);
        v.setLiveValues(true);
        v.setAmbient(0.0);
        v.setStandOnCentreStage(true);
        v.resize(1440, 900);
        v.reload();
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        for (StructureStudioView::Plane plane : { StructureStudioView::Angled, StructureStudioView::Top })
        {
            v.setPlane(plane);
            for (qint64 ms : { qint64(3000), qint64(12000), qint64(12400) })
            {
                tickTo(ms);
                v.m_liveDirty = true;
                settle(150);                    // the live frame, drawn as it is on screen
                v.grab().toImage().save(QDir(dir).filePath(
                    QStringLiteral("firespread-%1-%2ms.png")
                        .arg(plane == StructureStudioView::Top ? QStringLiteral("top") : QStringLiteral("45"))
                        .arg(ms)));
            }
        }
        // Burning, 45°: without the light it casts, and close in (a bar's pixels resolved).
        v.setPlane(StructureStudioView::Angled);
        auto shot = [&](const QString &name) {
            tickTo(12000);
            v.m_liveDirty = true;
            settle(150);
            v.grab().toImage().save(QDir(dir).filePath(QStringLiteral("firespread-%1-12000ms.png").arg(name)));
        };
        v.setBeams(false);
        shot(QStringLiteral("45-nobeams"));
        v.setBeams(true);
        StructureStudioView::Camera cam = v.camera();
        cam.zoomed = true;
        cam.scale *= 4.0;
        v.setCamera(cam);
        shot(QStringLiteral("45-close"));
        v.setBeams(false);
        shot(QStringLiteral("45-close-nobeams"));
    }

    QVERIFY2(std::abs(pixelR) < 0.3, qPrintable(QString("neighbouring pixels flicker alike (%1): bands, not fire").arg(pixelR)));
    QVERIFY2(std::abs(fixtureR) < 0.3, qPrintable(QString("neighbouring fixtures flicker alike (%1): bands, not fire").arg(fixtureR)));
}

void FireSpreadPerf_Test::lightningOnTheRig()
{
    Doc *doc = m_app->doc();
    Scene *look = new Scene(doc);
    QVERIFY(doc->addFunction(look));
    for (quint32 id : m_lookFixtures)
        look->addFixture(id);
    // A violet look: the strike burns white at its core, a cold blue at its
    // edge, and dies away in the violet.
    QLCPalette *violet = new QLCPalette(QLCPalette::Color, doc);
    violet->setValue(QColor(110, 0, 255));
    QVERIFY(doc->addPalette(violet));
    look->addPalette(violet->id());
    auto lightning = [&](int mode) {
        QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
        p->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/lightning-spread.js");
        p->setEffectParamValue(QStringLiteral("mode"), mode);
        p->setEffectParamValue(QStringLiteral("spreadTime"), 0.8);
        p->setEffectParamValue(QStringLiteral("decay"), 2.5);
        p->setEffectParamValue(QStringLiteral("seed"), 3.0);
        p->setEffectParamValue(EffectRuns::runsKey(), 0);
        doc->addPalette(p);
        return p;
    };
    QLCPalette *burst = lightning(0), *generator = lightning(1);
    look->addPalette(burst->id());

    EffectInstance *fire = m_fire;
    const auto back = qScopeGuard([this, fire]() { m_fire = fire; });
    EffectInstance oneBurst(doc, look->id(), burst->id());
    QVERIFY2(oneBurst.isValid(), qPrintable(oneBurst.error()));
    m_fire = &oneBurst;

    auto lit = [](const EffectInstance &in) {
        int n = 0;
        for (const EffectInstance::DmxWrite &w : in.dmxWrites())
            n += w.value > 0 ? 1 : 0;
        return n;
    };
    tickTo(400);
    const int burning = lit(oneBurst);
    tickTo(8000);
    const int atRest = lit(oneBurst);
    REPORT("Lightning Spread, one burst: %d channels lit at 0.4 s, %d at rest (8 s)", burning, atRest);
    QVERIFY2(burning > 100, qPrintable(QString::number(burning)));
    QCOMPARE(atRest, 0);

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    StructureStudioView v(doc, StructureStudioView::StageKind, 0);
    v.setLocked(true);
    v.setLiveValues(true);
    v.setAmbient(0.0);
    v.setStandOnCentreStage(true);
    v.resize(1440, 900);
    v.reload();
    v.show();
    QVERIFY(QTest::qWaitForWindowExposed(&v));
    v.setPlane(StructureStudioView::Angled);
    auto shot = [&](qint64 ms, const QString &name) {
        tickTo(ms);
        v.m_liveDirty = true;
        settle(150);
        v.grab().toImage().save(QDir(dir).filePath(QStringLiteral("lightning-%1-%2ms.png").arg(name).arg(ms)));
    };
    for (qint64 ms : { qint64(250), qint64(500), qint64(900) })
        shot(ms, QStringLiteral("burst-45"));
    look->removePalette(burst->id());
    look->addPalette(generator->id());
    EffectInstance arcs(doc, look->id(), generator->id());
    QVERIFY2(arcs.isValid(), qPrintable(arcs.error()));
    m_fire = &arcs;
    for (qint64 ms : { qint64(2000), qint64(2150) })
        shot(ms, QStringLiteral("generator-45"));
}

/* Firelight and Candle Flicker over the same rig: each head its own flame
   too. Old code seeded head i's flicker i * 1.618 (Firelight) or
   i * 0.618 (Candle Flicker): Firelight's neighbours flickered alike
   (about 0.65), Candle Flicker's against each other (about -0.5) -- waves
   and alternating stripes along the heads' order either way, not flames. */
void FireSpreadPerf_Test::flameEffectsFlickerHeadByHead_data()
{
    QTest::addColumn<QString>("script");
    QTest::newRow("Firelight") << QStringLiteral("fire.js");
    QTest::newRow("Candle Flicker") << QStringLiteral("candle-flicker.js");
}

void FireSpreadPerf_Test::flameEffectsFlickerHeadByHead()
{
    QFETCH(QString, script);
    Doc *doc = m_app->doc();
    QLCPalette *flame = new QLCPalette(QLCPalette::Effect, doc);
    flame->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + script);
    flame->setEffectParamValue(EffectRuns::runsKey(), 0);
    QVERIFY(doc->addPalette(flame));
    Scene *look = new Scene(doc);
    QVERIFY(doc->addFunction(look));
    for (quint32 fid : std::as_const(m_lookFixtures))
        look->addFixture(fid);
    look->addPalette(flame->id());
    EffectInstance in(doc, look->id(), flame->id());
    QVERIFY2(in.isValid(), qPrintable(in.error()));
    const Likeness like = neighboursAlike(&in, 2000);
    REPORT("%s, neighbours alike: pixels %.2f (%d pairs), fixtures %.2f (%d pairs)", qPrintable(script),
           like.pixelR, like.pixelPairs, like.fixtureR, like.fixturePairs);
    QVERIFY(like.pixelPairs > 1000);
    QVERIFY2(std::abs(like.pixelR) < 0.3,
             qPrintable(QString("neighbouring pixels flicker alike (%1): stripes, not flames").arg(like.pixelR)));
    QVERIFY2(std::abs(like.fixtureR) < 0.3,
             qPrintable(QString("neighbouring fixtures flicker alike (%1): stripes, not flames").arg(like.fixtureR)));
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    FireSpreadPerf_Test test;
    return QTest::qExec(&test, argc, argv);
}
