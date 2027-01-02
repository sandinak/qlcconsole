/*
  Q Light Controller Plus
  showscale_test.cpp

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
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTimer>
#include <QScopeGuard>
#include <QDir>
#include <QJSEngine>
#include <algorithm>
#include <functional>
#include <atomic>
#include <climits>
#include <vector>
#if defined(Q_OS_MACOS)
#include <mach/mach.h>
#elif defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
#endif
#if defined(Q_OS_UNIX)
#include <unistd.h>
#include <time.h>
#endif
#include <cstdio>
#if defined(Q_OS_MACOS)
#include <malloc/malloc.h>
#elif defined(Q_OS_LINUX) && defined(__GLIBC__)
#include <malloc.h>
#endif

#include "../../../engine/test/common/stdprelude.h"
// The plugin is put in the Doc's cache by hand; the views are read inside.
#define private public
#define protected public
#include "ioplugincache.h"
#include "mastertimer.h"
#include "universe.h"
#include "app.h"
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "structurestudioview.h"
#undef protected
#undef private

#include "systemprobe.h"
#include "monitorproperties.h"
#include "scenery.h"
#include "qlcfixturedefcache.h"
#include "rgbscriptscache.h"
#include "inputoutputmap.h"
#include "chaseraction.h"
#include "qlcioplugin.h"
#include "function.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "chaser.h"
#include "doc.h"
#include "resource_paths.h"

#include "hostspeed.h"
#include "../common/painttimer.h"
#include "showscale_test.h"
#include "rgbmatrix.h"

static QStringList g_report;
#define REPORT(...) do { const QString l = QString::asprintf(__VA_ARGS__); qInfo("%s", qPrintable(l)); g_report << l; } while (0)

/* The app and the engine say a great deal at debug level (every universe
   thread starting and stopping); past QTest's 2,000 messages the report
   lines would be lost. Debug messages are dropped; the rest go on. */
static QtMessageHandler g_previousHandler = nullptr;
static void quietHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    if (type == QtDebugMsg)
        return;
    if (g_previousHandler != nullptr)
        g_previousHandler(type, context, msg);
}

/* An output with a line per universe that counts what it is given: every
   frame of every universe, from the universes' own threads. Sends nowhere. */
class CountingOutput final : public QLCIOPlugin
{
public:
    void init() override {}
    QString name() const override { return QStringLiteral("Scale Counter"); }
    int capabilities() const override { return Output; }
    QString pluginInfo() const override { return QStringLiteral("counts frames, sends nothing"); }
    QStringList outputs() override
    {
        QStringList lines;
        for (int i = 0; i < ScaleRig::kUniverses; ++i)
            lines << QStringLiteral("Count %1").arg(i + 1);
        return lines;
    }
    bool openOutput(quint32, quint32) override { return true; }
    void closeOutput(quint32, quint32) override {}
    void writeUniverse(quint32 universe, quint32, const QByteArray &, bool) override
    {
        if (universe < quint32(kMax))
            m_frames[universe].fetch_add(1, std::memory_order_relaxed);
    }

    static constexpr int kMax = 128;
    std::atomic<int> m_frames[kMax] {};
};

namespace
{
/** Resident memory in MB: the physical footprint on macOS (what Activity
 *  Monitor shows), the resident set elsewhere */
double residentMB()
{
#if defined(Q_OS_MACOS)
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS)
        return double(info.phys_footprint) / 1048576.0;
    return -1;
#elif defined(Q_OS_WIN)
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
        return double(pmc.WorkingSetSize) / 1048576.0;
    return -1;
#else
    long pages = 0, resident = 0;
    FILE *f = fopen("/proc/self/statm", "r");
    if (f != nullptr)
    {
        if (fscanf(f, "%ld %ld", &pages, &resident) != 2)
            resident = 0;
        fclose(f);
    }
    return resident > 0 ? double(resident) * double(sysconf(_SC_PAGESIZE)) / 1048576.0 : -1;
#endif
}

using HostSpeed::quantile;

void settle(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
}

/** The UI thread's longest stall: a 5 ms timer that should keep firing;
 *  any gap past its interval is time the thread was held by something */
class Stall final : public QObject
{
public:
    explicit Stall(QObject *parent = nullptr) : QObject(parent)
    {
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.setInterval(5);
        connect(&m_timer, &QTimer::timeout, this, [this]() {
            const qint64 now = m_clock.nsecsElapsed();
            if (m_last > 0)
            {
                const double gap = (now - m_last) / 1e6;
                m_gaps.push_back(gap);
                m_worst = qMax(m_worst, gap);
            }
            m_last = now;
        });
    }
    void start() { m_clock.start(); m_last = 0; m_gaps.clear(); m_worst = 0; m_timer.start(); }
    void stop() { m_timer.stop(); }
    double worst() const { return m_worst; }
    double p95() const { return quantile(m_gaps, 0.95); }

private:
    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_last = 0;
    std::vector<double> m_gaps;
    double m_worst = 0;
};

/** The MasterTimer's own measure of each frame it computes, collected on
 *  its thread as each tick ends */
struct TickSamples
{
    static constexpr int kMax = 2000;
    double wall[kMax] {};
    double cpu[kMax] {};
    std::atomic<int> n { 0 };
    std::atomic<bool> on { false };

    void record(MasterTimer *mt)
    {
        if (!on.load(std::memory_order_relaxed))
            return;
        const int i = n.load(std::memory_order_relaxed);
        if (i >= kMax)
            return;
        wall[i] = mt->tickComputeMs();
        cpu[i] = mt->tickCpuMs();
        n.store(i + 1, std::memory_order_release);
    }
    std::vector<double> walls() const { return std::vector<double>(wall, wall + n.load()); }
    std::vector<double> cpus() const { return std::vector<double>(cpu, cpu + n.load()); }
};

/* Budgets: measured on newaudio, scaled by HostSpeed::factor()
   (engine/test/common/hostspeed.h) to the machine running them. */
double g_factor = 1.0;
QString g_factorText;

void calibrate()
{
    g_factor = HostSpeed::factor(&g_factorText);
}

double slowFactor()
{
    return g_factor;
}
}

/* A wall-clock budget. Asserted in a Release build -- what a show runs --
   and only reported in a Debug one (the gate's Qt6 and Werror legs), whose
   unoptimised frames say nothing about the product; the work counts (every
   universe every frame, the cap, memory) are asserted in both.
   QLC_SLOW_BUILD (CI's coverage leg and its Windows runner) reports them
   too: Windows CI's four shared vCPUs ran this program in 61-64 s on a good
   day and 116 s on main b266b5aaf's (2026-12-11), and there a Rig Overview
   frame held the UI thread 1868 ms (1260 ms on 2026-12-08) where the same
   code passed two hours later -- the runner's neighbours, not the show. The
   budgets stay asserted on the gate's Release leg (scaled by HostSpeed) and
   on CI's Linux job. */
static bool budgetsAsserted()
{
#if defined(QT_NO_DEBUG)
    static const bool slow = qEnvironmentVariableIsSet("QLC_SLOW_BUILD");
    return !slow;
#else
    return false;
#endif
}
#define BUDGET(cond, msg) do { \
        if (budgetsAsserted()) { QVERIFY2(cond, msg); } \
        else if (!(cond)) qWarning("over budget (Debug or slow build, not asserted): %s", msg); \
    } while (0)

#if defined(Q_OS_UNIX) && defined(CLOCK_THREAD_CPUTIME_ID)
static constexpr bool kThreadCpuClock = true;
#else
static constexpr bool kThreadCpuClock = false;
#endif

/** This thread's CPU time in ns (wall time where there is no such clock) */
qint64 threadNs(const QElapsedTimer &wall)
{
#if defined(Q_OS_UNIX) && defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
        return qint64(ts.tv_sec) * 1000000000LL + qint64(ts.tv_nsec);
#endif
    return wall.nsecsElapsed();
}

/*****************************************************************************
 * The show
 *****************************************************************************/

void ShowScale_Test::initTestCase()
{
    g_previousHandler = qInstallMessageHandler(quietHandler);
    calibrate();
    REPORT("%s", qPrintable(g_factorText));
    QElapsedTimer t;
    t.start();
    m_app = new App();
    m_app->init();
    m_app->clearDocument();
    Doc *doc = m_app->doc();
    QDir defs(INTERNAL_FIXTUREDIR);
    defs.setFilter(QDir::Files);
    QVERIFY(doc->fixtureDefCache()->loadMap(defs));
    QVERIFY(doc->rgbScriptsCache()->load(QDir(INTERNAL_SCRIPTDIR)));

    m_output = new CountingOutput();
    doc->ioPluginCache()->m_plugins.append(m_output);   // the cache deletes it

    QString why;
    QVERIFY2(ScaleRig::build(doc, &m_rig, &why), qPrintable(why));
    QCOMPARE(int(doc->inputOutputMap()->universesCount()), ScaleRig::kUniverses);
    for (int u = 0; u < ScaleRig::kUniverses; ++u)
        QVERIFY(doc->inputOutputMap()->setOutputPatch(quint32(u), m_output->name(), QString(), quint32(u)));
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
    settle(200);
    REPORT("showscale: %d fixtures, %d channels, %d universes (%d sparse); built in %lld ms (%s)",
           int(doc->fixtures().size()), ScaleRig::channels(doc), int(doc->inputOutputMap()->universesCount()),
           ScaleRig::sparseUniverses(doc), t.elapsed(), qPrintable(m_rig.timings.join(", ")));
}

void ShowScale_Test::cleanupTestCase()
{
    // First: a crash taking the app down must not take the numbers with it.
    fprintf(stderr, "showscale summary (%s build):\n  %s\n",
#if defined(QT_NO_DEBUG)
            "Release",
#else
            "Debug",
#endif
            qPrintable(g_report.join(QStringLiteral("\n  "))));
    fflush(stderr);
    // With QLC_SHOT_DIR (the pool's --shots), the numbers come back as a file.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty() && QDir().mkpath(shots))
    {
#if defined(QT_NO_DEBUG)
        QFile out(QDir(shots).filePath(QStringLiteral("showscale-release.txt")));
#else
        QFile out(QDir(shots).filePath(QStringLiteral("showscale-debug.txt")));
#endif
        if (out.open(QIODevice::WriteOnly | QIODevice::Text))
            out.write(g_report.join(QLatin1Char('\n')).toUtf8() + '\n');
    }
    if (m_app != nullptr)
    {
        stopShow();
        m_app->doc()->resetModified();
        delete m_app;
        m_app = nullptr;
    }
}

namespace
{
QElapsedTimer g_clock;
}

void ShowScale_Test::init()
{
    if (!g_clock.isValid())
        g_clock.start();
    m_slotStart = g_clock.elapsed();
}

void ShowScale_Test::cleanup()
{
    REPORT("  (%s took %.1f s)", QTest::currentTestFunction(), (g_clock.elapsed() - m_slotStart) / 1000.0);
}

void ShowScale_Test::startShow()
{
    Doc *doc = m_app->doc();
    doc->setMode(Doc::Operate);
    MasterTimer *mt = doc->masterTimer();
    for (quint32 id : QList<quint32> { m_rig.cueChaser, m_rig.matrix, m_rig.efx } + m_rig.chasers)
    {
        Function *f = doc->function(id);
        QVERIFY(f != nullptr);
        if (!f->isRunning())
            f->start(mt, FunctionParent::master());
    }
}

void ShowScale_Test::stopShow()
{
    Doc *doc = m_app->doc();
    for (Function *f : doc->functions())
        if (f->isRunning())
            f->stop(FunctionParent::master());
    settle(200);
    doc->setMode(Doc::Design);
}

void ShowScale_Test::go()
{
    Chaser *list = qobject_cast<Chaser *>(m_app->doc()->function(m_rig.cueChaser));
    if (list == nullptr)
        return;
    ChaserAction a;
    a.m_action = ChaserNextStep;
    a.m_stepIndex = -1;
    a.m_masterIntensity = 1.0;
    a.m_stepIntensity = 1.0;
    a.m_fadeMode = Chaser::FromFunction;
    list->setAction(a);
}

/* The rig is the shape of the real show: about 260 fixtures and 26,000
   channels over 80 universes, 50 of them with one or two devices; the
   pixel bars carry most of the channels. */
void ShowScale_Test::theRigHasTheShowsShape()
{
    Doc *doc = m_app->doc();
    QCOMPARE(int(doc->fixtures().size()), ScaleRig::kFixtures);
    QCOMPARE(ScaleRig::channels(doc), ScaleRig::kChannels);
    QCOMPARE(ScaleRig::sparseUniverses(doc), ScaleRig::kSparseUniverses);
    int pixelHeads = 0, pixelChannels = 0;
    for (quint32 id : m_rig.usts + m_rig.bars)
    {
        pixelHeads += doc->fixture(id)->heads();
        pixelChannels += int(doc->fixture(id)->channels());
    }
    QCOMPARE(pixelHeads, ScaleRig::kPixelHeads);
    QVERIFY(pixelChannels > ScaleRig::kChannels * 9 / 10);
    QCOMPARE(int(m_rig.movers.size()), 32);
    QCOMPARE(int(m_rig.lanterns.size()), 54);
    Chaser *list = qobject_cast<Chaser *>(doc->function(m_rig.cueChaser));
    QVERIFY(list != nullptr);
    QCOMPARE(list->stepsCount(), ScaleRig::kCues);
    QCOMPARE(int(m_rig.chasers.size()), 3);
}

/* Saved as the app saves it and opened as the app opens it (App::saveXML,
   App::loadXML): what a show this size costs at File > Save and Open.
   The rest of the test runs on the show as loaded. */
void ShowScale_Test::theShowSavesAndLoadsInTime()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("scale.qlcc"));
    QElapsedTimer t;
    t.start();
    QCOMPARE(m_app->saveXML(file), QFile::NoError);
    const double saveMs = t.nsecsElapsed() / 1e6;
    const qint64 bytes = QFileInfo(file).size();
    m_app->clearDocument();
    settle(100);
    t.restart();
    QCOMPARE(m_app->loadXML(file), QFile::NoError);
    const double loadMs = t.nsecsElapsed() / 1e6;
    settle(300);    // what the load left queued (the views catching up)
    const double settledMs = t.nsecsElapsed() / 1e6;
    Doc *doc = m_app->doc();
    REPORT("save %.0f ms (%.1f MB), load %.0f ms (%.0f ms with the views settled)",
           saveMs, bytes / 1048576.0, loadMs, settledMs - 300);

    // It came back whole, patched to the same outputs.
    QCOMPARE(int(doc->fixtures().size()), ScaleRig::kFixtures);
    QCOMPARE(ScaleRig::channels(doc), ScaleRig::kChannels);
    QCOMPARE(int(doc->inputOutputMap()->universesCount()), ScaleRig::kUniverses);
    Chaser *list = qobject_cast<Chaser *>(doc->function(m_rig.cueChaser));
    QVERIFY(list != nullptr);
    QCOMPARE(list->stepsCount(), ScaleRig::kCues);
    QVERIFY(doc->function(m_rig.matrix) != nullptr && doc->function(m_rig.efx) != nullptr);
    for (Universe *u : doc->inputOutputMap()->universes())
        QVERIFY2(u->outputPatchesCount() == 1, qPrintable(QString("universe %1 lost its output").arg(u->id() + 1)));
    m_loadedMB = residentMB();

    /* newaudio, Release: save 11 ms (0.7 MB), load 887 ms. Open is the one a
       person waits on; it has under three times its measure. */
    const double f = slowFactor();
    BUDGET(saveMs < 250 * f, qPrintable(QString("saving took %1 ms").arg(saveMs)));
    BUDGET(loadMs < 2500 * f, qPrintable(QString("loading took %1 ms").arg(loadMs)));
}

/* Each universe's frames so far, counted with nothing stopped. A frame is
   given to a universe's own thread as a queued tick, so one it has not sent
   yet is waiting there, not lost. The timer's count is read either side of
   each, since on a loaded machine whole frames go by between two reads. */
struct UniverseFrames
{
    int sent = 0;       // out of the output
    int queued = 0;     // given, not begun
    int timer0 = 0;     // the timer's frames just before the two above
    int timer1 = 0;     // ... and just after
};
static QVector<UniverseFrames> universeFrames(Doc *doc, const CountingOutput *output)
{
    QVector<UniverseFrames> all;
    const QList<Universe *> universes = doc->inputOutputMap()->universes();
    for (int u = 0; u < ScaleRig::kUniverses; ++u)
    {
        UniverseFrames f;
        f.timer0 = int(doc->masterTimer()->frameTiming().frames);
        do
        {
            f.sent = output->m_frames[u].load();
            f.queued = universes.at(u)->m_semaphore.available();
        } while (f.sent != output->m_frames[u].load());
        f.timer1 = int(doc->masterTimer()->frameTiming().frames);
        all << f;
    }
    return all;
}

/* The engine at the configured rate (MasterTimer::frequency(), 50 Hz) in
   Operate with everything running: a cue fading (a GO every second for 3 s, each
   cue 2-3 s, so always mid-crossfade), the RGB matrix over all 6,156
   pixels, the EFX on all 32 movers, three chasers. Each frame's compute
   (the timer's own measure), and each universe's frame from the tick to
   its output; and every universe goes out every frame. */
void ShowScale_Test::theEngineKeepsItsFrame()
{
    Doc *doc = m_app->doc();
    MasterTimer *mt = doc->masterTimer();
    const double periodMs = 1000.0 / MasterTimer::frequency();
    TickSamples samples;
    QMetaObject::Connection c = connect(mt, &MasterTimer::tickReady, this,
                                        [&samples, mt]() { samples.record(mt); }, Qt::DirectConnection);
    startShow();
    settle(500);                            // the first cue up, the matrix's first maps

    for (Universe *u : doc->inputOutputMap()->universes())
        u->resetSendLatency();
    const QVector<UniverseFrames> before = universeFrames(doc, m_output);
    const MasterTimer::FrameTiming t0 = mt->frameTiming();
    QElapsedTimer window;
    window.start();
    samples.on = true;
    for (int s = 0; s < 3; ++s)
    {
        go();
        settle(1000);
    }
    samples.on = false;
    const double windowMs = window.elapsed();
    const MasterTimer::FrameTiming t1 = mt->frameTiming();
    disconnect(c);
    const QVector<UniverseFrames> after = universeFrames(doc, m_output);
    int fewest = INT_MAX, most = 0, fewestAt = -1, behind = 0, behindAt = 0;
    QString lost;
    for (int u = 0; u < ScaleRig::kUniverses; ++u)
    {
        const UniverseFrames &a = before.at(u), &b = after.at(u);
        const int sent = b.sent - a.sent;
        /* Sent, or still waiting to be: exactly the frames the timer gave it,
           but for one in hand and one being given at each end. */
        const int given = (b.sent + b.queued) - (a.sent + a.queued);
        if (given < b.timer0 - a.timer1 - 2 || given > b.timer1 - a.timer0 + 2)
            lost += QString(" U%1 has %2 of %3-%4;").arg(u + 1).arg(given)
                        .arg(b.timer0 - a.timer1).arg(b.timer1 - a.timer0);
        if (b.queued > behind)
        {
            behind = b.queued;
            behindAt = u;
        }
        if (sent < fewest)
        {
            fewest = sent;
            fewestAt = u;
        }
        most = qMax(most, sent);
    }
    // Every universe's tick-to-output time
    QVector<quint64> hist(Universe::kSendLatencyBuckets, 0);
    for (Universe *u : doc->inputOutputMap()->universes())
    {
        const QVector<quint32> h = u->sendLatencyHistogram();
        for (int i = 0; i < h.size(); ++i)
            hist[i] += h.at(i);
    }
    quint64 total = 0;
    for (quint64 n : hist)
        total += n;
    auto histQuantile = [&](double q) {
        quint64 acc = 0;
        for (int i = 0; i < hist.size(); ++i)
        {
            acc += hist.at(i);
            if (total > 0 && double(acc) >= q * double(total))
                return (i + 1) * Universe::kSendLatencyBucketUs / 1000.0;
        }
        return hist.size() * Universe::kSendLatencyBucketUs / 1000.0;
    };
    const quint64 frames = t1.frames - t0.frames, late = t1.late - t0.late, dropped = t1.dropped - t0.dropped;
    const std::vector<double> walls = samples.walls(), cpus = samples.cpus();
    REPORT("engine at %u Hz (%.0f ms): tick p50 %.2f p95 %.2f max %.2f ms wall, p95 %.2f ms CPU; "
           "%llu frames, %llu late, %llu dropped",
           MasterTimer::frequency(), periodMs, quantile(walls, 0.5), quantile(walls, 0.95),
           quantile(walls, 1.0), quantile(cpus, 0.95), frames, late, dropped);
    REPORT("matrix maps ahead: %s; late maps so far %llu",
           RGBMatrix::mapsAhead() ? "on" : "off (QLC_MAPS_AHEAD=0)", (unsigned long long)RGBMatrix::mapsLate());
    REPORT("universe frame tick-to-output p50 %.2f p95 %.2f p99 %.2f ms; sent per universe %d-%d (fewest: U%d); "
           "furthest behind at the end: U%d, by %d",
           histQuantile(0.5), histQuantile(0.95), histQuantile(0.99), fewest, most, fewestAt + 1,
           behindAt + 1, behind);

    /* The timer ran every frame it had the chance to: a frame takes its
       period, or its own time when it overran it, so the window held
       windowMs over the frames' average of those (the frames' times
       measured on the timer's thread; windowMs on this one, around the
       sampling: a stall here lengthens it, which the slack and the scaling
       below absorb) --
       150 at 50 Hz on a machine that keeps up. CI's Linux coverage build
       ran 45 in its 3 s (2026-11-28: ticks up to 584 ms, p95 287), and a
       fixed "more than 50" failed it -- the count it can run is its own.
       A timer that sat idle when it could have ticked falls short of it;
       a slow machine does not. That is wall-clock, so a budget scaled to
       the machine like its siblings (asserted in Release, as the late
       frames and the p95 below), with at least 20 frames measured for that
       p95 to read; in every build, that frames were measured at all (CI's
       coverage build measured 20 in 4.3 s, 2026-11-29). */
    double slotMs = 0;
    for (double w : walls)
        slotMs += qMax(periodMs, w);
    const double chance = walls.empty() ? 0.0 : windowMs / (slotMs / double(walls.size()));
    REPORT("  (%d frames in %.0f ms: the frames' own pace allowed %.0f)", int(walls.size()), windowMs, chance);
    QVERIFY2(!walls.empty(), "no frame measured");
#if defined(QT_NO_DEBUG)
    QVERIFY2(walls.size() >= 20,            // where the p95 below is asserted
             qPrintable(QString("only %1 frames measured").arg(walls.size())));
#endif
    BUDGET(double(walls.size()) * slowFactor() >= 0.8 * chance,
           qPrintable(QString("the timer ran %1 frames where its frames' pace allowed %2")
                      .arg(walls.size()).arg(chance)));
    /* Every universe, every frame, on any machine: none lost, none sent twice.
       The sends alone were counted against the timer's frames before, and a
       universe behind at the end read as one that had dropped them: CI's
       coverage build sent 57-89 of 88 (2026-12-23), the rest still queued. */
    QVERIFY2(lost.isEmpty(), qPrintable(QString("frames lost or sent twice:") + lost));
    // One universe behind is hidden in a p95 over all of them, so on its own
    BUDGET(behind <= 3 + int(late),
           qPrintable(QString("universe %1 ended %2 frames behind the timer").arg(behindAt + 1).arg(behind)));

    /* newaudio, Release, before maps ahead: tick p50 0.01 ms, p95 17.4 ms,
       max 17.8 ms wall, p95 1.8 ms of CPU -- the RGB matrix's script
       (Plasma over the 96 x 82 grid of every pixel) made each new map, five
       a second, on the script thread while the tick waited (~16 ms each).
       With the next map made ahead of its step (RGBMatrix::mapsAhead(),
       QLC_MAPS_AHEAD=0 for the old way), on/off/on/off on newaudio: p95
       1.71 / 17.50 / 1.76 / 17.57 ms, max 2.72 / 17.75 / 2.77 / 17.75 ms,
       no late map. The budget is now the guardrail's: the p95 under half
       the period. */
    const double f = slowFactor();
    const double p95 = quantile(walls, 0.95), worst = quantile(walls, 1.0);
    BUDGET(p95 < periodMs * 0.5 * f,
           qPrintable(QString("a frame's p95 took %1 ms of its %2").arg(p95).arg(periodMs)));
    BUDGET(worst < periodMs * 1.25 * f,
           qPrintable(QString("the slowest frame took %1 ms of its %2").arg(worst).arg(periodMs)));
    /* Only where the thread has a CPU clock: elsewhere (Windows) "CPU" is
       the wall again, and one 15.625 ms scheduler slice on CI's two-core
       runner failed it (2026-11-28/29) -- the wall's p95 above is the
       budget there. */
    if (kThreadCpuClock)
        BUDGET(quantile(cpus, 0.95) < periodMs * 0.5 * f,
               qPrintable(QString("a frame's p95 CPU was %1 ms").arg(quantile(cpus, 0.95))));
    BUDGET(double(late) <= double(frames) * (0.01 + 0.04 * (f - 1.0)),
           qPrintable(QString("%1 of %2 frames late").arg(late).arg(frames)));
    BUDGET(histQuantile(0.95) < periodMs * 0.25 * f,
           qPrintable(QString("a universe's frame p95 reached its output %1 ms after the tick").arg(histQuantile(0.95))));
}

/* What the operator watches while the show runs: the Lighting Studio's
   2D plot (the tab in front) and the Rig Overview (its window, Live on),
   in Operate, where the overview is held to operateFrameRate() (15 fps).
   CPU raster offscreen. Each paint's wall time, the frames drawn, and the
   UI thread's longest stall -- the values from 80 universes arriving 50
   times a second each, the plot's items updating, the overview's frames. */
void ShowScale_Test::theStudioAndOverviewKeepUp()
{
    Doc *doc = m_app->doc();
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr);
    m_app->m_tab->setCurrentWidget(mon);
    settle(300);
    MonitorGraphicsView *plot = mon->m_graphicsView;
    QVERIFY(plot != nullptr);
    QCOMPARE(int(plot->m_fixtures.size()), ScaleRig::kFixtures);
    StructureStudioView *overview = mon->stageOverviewView(true);
    QVERIFY(overview != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(overview->isVisible(), 3000);
    QCOMPARE(overview->renderBackendLabel(), QStringLiteral("CPU"));
    QVERIFY(overview->m_liveValues);

    startShow();
    settle(1000);                           // the overview's rate settles to Operate's

    PaintTimer plotPaints(plot->viewport()), overviewPaints(overview);
    const int overviewFrames0 = overview->paintCount();
    MasterTimer *mt = doc->masterTimer();
    TickSamples samples;
    QMetaObject::Connection c = connect(mt, &MasterTimer::tickReady, this,
                                        [&samples, mt]() { samples.record(mt); }, Qt::DirectConnection);
    Stall stall;
    QElapsedTimer wall;
    wall.start();
    stall.start();
    samples.on = true;
    for (int s = 0; s < 3; ++s)
    {
        go();
        settle(1000);
    }
    samples.on = false;
    stall.stop();
    disconnect(c);
    const double secs = wall.elapsed() / 1000.0;
    const int overviewFrames = overview->paintCount() - overviewFrames0;
    const double fps = overviewFrames / secs;
    REPORT("Operate, plot + Rig Overview open: overview %.1f fps (cap %d), paint p95 %.1f max %.1f ms; "
           "plot %d paints, p95 %.1f max %.1f ms; UI thread stall p95 %.1f worst %.1f ms; "
           "engine tick p95 %.2f ms meanwhile",
           fps, StructureStudioView::operateFrameRate(), overviewPaints.p95(), overviewPaints.worst(),
           int(plotPaints.ms.size()), plotPaints.p95(), plotPaints.worst(), stall.p95(), stall.worst(),
           quantile(samples.walls(), 0.95));
    stopShow();

    QVERIFY(overviewFrames > 0);
    QVERIFY(!plotPaints.ms.empty());
    /* The plot draws a playing cue at its live pace (MonitorGraphicsView::
       paceValues()), not at every output frame: painted 50 times a second it
       took 73% of the GUI thread on CoupDeGras with a pixel cue up
       (2026-12-17). A count, asserted in every build: 25 frames a second at
       most, and a frame either side of the window. */
    const double plotFps = double(plotPaints.ms.size()) / secs;
    REPORT("  plot %.1f paints a second (live pace %d ms)", plotFps, plot->livePaceMs());
    QVERIFY2(plotFps <= 1000.0 / MonitorGraphicsView::kLivePaceMs + 2.0,
             qPrintable(QString("the plot painted %1 times a second while the show played").arg(plotFps)));
    // Operate's cap holds (a frame either side of the window's edges).
    QVERIFY2(fps <= StructureStudioView::operateFrameRate() + 1.0,
             qPrintable(QString("the overview drew %1 fps in Operate").arg(fps)));

    /* newaudio, Release: the overview drew 3.5 fps (Operate holds it to 40%
       of one core: its frame of 6,156 pixel heads costs 49 ms p95, so it
       comes every ~140 ms, not every 67); the plot's paints 1.7 ms p95; the
       UI thread's worst stall 56 ms (an overview frame); the tick as above.
       The overview's and the plot's frame budgets are RenderPerf_Test::
       theShowsWeRunDrawInBudget (ui/test/renderperf, the same rig), where
       every change to the Lighting Studio is measured; here, with the whole
       app, the UI thread's worst stall. The overview's frame fans out over
       the performance cores (newaudio's 8): a machine with fewer -- CI's two
       vCPUs held the UI thread 208-235 ms -- gets the stall's budget scaled
       by how many fewer it has. */
    const double f = slowFactor();
    const double cores = f * qMax(1.0, 8.0 / qMax(1, SystemProbe::performanceCores()));
    REPORT("  (stall budget x%.2f: %d performance cores)", cores, SystemProbe::performanceCores());
    BUDGET(stall.worst() < 120 * cores,
           qPrintable(QString("the UI thread was held %1 ms").arg(stall.worst())));
    BUDGET(quantile(samples.walls(), 0.95) < 1000.0 / MasterTimer::frequency() * f,
           qPrintable(QString("with the views drawing, a frame's p95 took %1 ms").arg(quantile(samples.walls(), 0.95))));
}

/* Where a frame's time goes (report only, the profile behind a budget):
   each part of the show alone and then all of it, 50 frames driven by hand
   on this thread -- the timer's tick (the functions' writes), the 80
   universes' frames, and the values handed to the rig views -- in this
   thread's CPU time per frame. */
void ShowScale_Test::whereAFrameGoes()
{
    Doc *doc = m_app->doc();
    MasterTimer *mt = doc->masterTimer();
    mt->stop();
    doc->setMode(Doc::Operate);
    QElapsedTimer wall;
    wall.start();
    auto measure = [&](const QString &what, const QList<quint32> &ids) {
        for (quint32 id : ids)
            doc->function(id)->start(mt, FunctionParent::master());
        double tick = 0, universes = 0;
        const int frames = 50;
        for (int i = 0; i < frames + 10; ++i)
        {
            if (i == 10 && ids.contains(m_rig.cueChaser))
                go();                       // mid-crossfade for the frames counted
            const qint64 a = threadNs(wall);
            mt->timerTick();
            const qint64 b = threadNs(wall);
            for (Universe *u : doc->inputOutputMap()->universes())
                u->processFaders();         // and, through universeWritten, the rig views
            const qint64 c = threadNs(wall);
            if (i >= 10)
            {
                tick += (b - a) / 1e6;
                universes += (c - b) / 1e6;
            }
        }
        QCoreApplication::processEvents();
        REPORT("frame by hand, %s: tick %.2f ms, universes + rig views %.2f ms",
               qPrintable(what), tick / frames, universes / frames);
        for (Function *f : doc->functions())
            if (f->isRunning())
                f->stop(FunctionParent::master());
        for (int i = 0; i < 5; ++i)
        {
            mt->timerTick();
            for (Universe *u : doc->inputOutputMap()->universes())
                u->processFaders();
        }
    };
    measure("nothing running", {});
    measure("the cue list", { m_rig.cueChaser });
    measure("the RGB matrix", { m_rig.matrix });
    measure("the EFX", { m_rig.efx });
    measure("the chasers", m_rig.chasers);
    measure("everything", QList<quint32> { m_rig.cueChaser, m_rig.matrix, m_rig.efx } + m_rig.chasers);
    REPORT("profile took %.1f s", wall.elapsed() / 1000.0);
    doc->setMode(Doc::Design);
    mt->start();
}

/* The heap in use: what is allocated, not what the allocator holds on to.
   On macOS every zone's in-use blocks are walked here, each zone locked
   while it is read -- what heap(1) counts, to within a few blocks of its
   413,000 on val. malloc_zone_statistics() is not that: on macOS 26's nano
   allocator (val, 2026-11-28) its counts climbed 2,400 blocks a frame on a
   still look, from 677,000 to 3.6 million over 1,200 frames, while heap(1)
   and this walk held flat to 100 blocks; on macOS 27 the two agree.
   Linux: mallinfo2(), every arena (no block count). Elsewhere: unknown. */
struct HeapCount
{
    double mb = -1;         ///< -1: can't be asked here
    double blocks = -1;     ///< -1: not counted here
};

#if defined(Q_OS_MACOS)
namespace
{
struct HeapSum { quint64 bytes = 0, blocks = 0; };
kern_return_t inProcessReader(task_t, vm_address_t address, vm_size_t, void **ptr)
{
    *ptr = reinterpret_cast<void *>(address);
    return KERN_SUCCESS;
}
// Called with the zone locked: it must not allocate.
void sumInUse(task_t, void *context, unsigned, vm_range_t *ranges, unsigned count)
{
    HeapSum *sum = static_cast<HeapSum *>(context);
    for (unsigned i = 0; i < count; ++i)
        sum->bytes += ranges[i].size;
    sum->blocks += count;
}
}
#endif

static HeapCount heapInUse()
{
    HeapCount c;
#if defined(Q_OS_MACOS)
    vm_address_t *zones = nullptr;
    unsigned count = 0;
    if (malloc_get_all_zones(mach_task_self(), nullptr, &zones, &count) != KERN_SUCCESS)
        return c;
    HeapSum sum;
    for (unsigned i = 0; i < count; ++i)
    {
        malloc_zone_t *zone = reinterpret_cast<malloc_zone_t *>(zones[i]);
        if (zone == nullptr || zone->introspect == nullptr || zone->introspect->enumerator == nullptr)
            continue;
        zone->introspect->force_lock(zone);
        zone->introspect->enumerator(mach_task_self(), &sum, MALLOC_PTR_IN_USE_RANGE_TYPE, zones[i],
                                     inProcessReader, sumInUse);
        zone->introspect->force_unlock(zone);
    }
    c.mb = double(sum.bytes) / 1048576.0;
    c.blocks = double(sum.blocks);
#elif defined(Q_OS_LINUX) && defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 33))
    const struct mallinfo2 mi = mallinfo2();
    c.mb = double(mi.uordblks + mi.hblkhd) / 1048576.0;
#endif
    return c;
}

/* What the app keeps, in MB, without what was freed and only waits in the
   allocator to be used again. That part comes and goes in steps of 10 MB
   and more, leak or not: on macOS the system takes it back at a moment of
   its own, never when asked. Seven runs of the same minute on brm (macOS
   27.2, 2027-01-01) started at 190 to 231 MB of footprint and stepped down
   to 145 to 154, each at another second, while the heap in use ended within
   0.05 MB every time (malloc_zone_pressure_relief() gave back nothing). So
   there the heap in use is the measure. Linux gives it back when asked; its
   resident set then also has what isn't the heap's (on macOS that part held
   still at 8 MB, by vmmap). */
static double keptMB()
{
#if defined(Q_OS_MACOS)
    return heapInUse().mb;
#else
#if defined(Q_OS_LINUX) && defined(__GLIBC__)
    malloc_trim(0);
#endif
    return residentMB();
#endif
}

/* The Rig Overview on a look that holds still: the first cue going up,
   the engine stopped, so nothing moves. Its frames throw the very same
   rays, so after its first frames it keeps nothing new -- not a landing
   (m_throws), not a pool's mesh (m_beamMeshes), not heap -- frame after
   frame. A table that grows frame after frame shows here; in the show's
   minute (memoryStaysFlatOverAMinute) the landings kept for moving beams
   would hide it. A cloth hangs under each truss for it, so the beams
   below land half on the cloth and half on the floor: a pool laid ray by
   ray, whose mesh is kept (m_beamMeshes) -- whatever the first cue lights,
   the mesh table is in the test. (One look, not the open stage as well:
   on val a frame of this rig is 80 ms, and two looks took 12 s.)

   Asserted: after 10 frames (70 on Linux, see still()), 60 more keep under
   0.5 MB and 500 blocks of heap (macOS, Linux; the bytes alone on Linux). Clean code over the 60
   (2026-11-28): val (macOS 26, Qt 6.9.3) +0.000 MB, +0 blocks; newaudio
   (macOS 27, Qt 6.12.0) +0.000 MB, +0 (over 1,200 frames, -0.85 and
   +0.03 MB). A leak injected into the overview's paint, 10 KB a frame,
   kept +0.61 MB on val and +0.70 on newaudio; 200 KB a frame, +13.1 and
   +12.2. The physical footprint is reported, not asserted: it settles for
   hundreds of frames (val +4.7 MB over 1,200, pages the allocator keeps),
   which is not something kept. */
void ShowScale_Test::theOverviewKeepsNothingNewOnAStillLook()
{
    Doc *doc = m_app->doc();
    MasterTimer *mt = doc->masterTimer();
    MonitorProperties *props = doc->monitorProperties();
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr);
    StructureStudioView *overview = mon->stageOverviewView(true);
    QVERIFY(overview != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(overview->isVisible(), 3000);
    QElapsedTimer took;
    took.start();
    doc->setMode(Doc::Operate);
    Function *list = doc->function(m_rig.cueChaser);
    QVERIFY(list != nullptr);
    // A cloth straight under each truss: the beams' pools split on them.
    QList<quint32> cloths;
    for (float y : { 7.0f, 11.0f, 2.0f })
    {
        Scenery *cloth = props->addScenery();
        cloth->setKind(Scenery::Cyclorama);
        cloth->setOriginX(10.5f);
        cloth->setOriginY(y);
        cloth->setWidth(22.0f);
        cloth->setHeight(4.0f);
        cloths << cloth->id();
    }
    /* The look up before the overview draws it, the engine ticked by hand
       (the frames are ours): the first cue's fade (2 s) and the movers'
       travel, every universe's frame and the values to the rig views as the
       app hands them over. It used to run on the timer while the test drew,
       and on the coverage build a frame whose values move throws every ray
       again (32 s on the Linux build host, ~75 s on a slow CI runner) and
       the values reach the fixtures only between frames: no frame had the
       cue lit before the 180 s guard ran out ("no pool split after 413 s
       (0 landings)", CI 46330376679 and both of 053y's runs; the same SHA
       passed on a faster runner). */
    mt->stop();
    /* Put back however this returns (a failure returns early): the timer
       running, the list stopped, the cloths gone -- or the next test's
       mt->stop() waits for a tick that never comes (whereAFrameGoes timed
       out after this one failed). */
    auto restore = qScopeGuard([&]() {
        mt->start();
        list->stop(FunctionParent::master());
        for (quint32 id : std::as_const(cloths))
            props->removeScenery(id);
        settle(200);
        doc->setMode(Doc::Design);
    });
    list->start(mt, FunctionParent::master());
    const int perSecond = int(MasterTimer::frequency());
    for (int i = 0; i < 4 * perSecond; ++i)
    {
        /* The universes' threads not woken (false): each frame is this
           thread's alone, its values handed to the fixtures as it ends. Both
           threads making frames, a universe only says what changed, and an
           older frame's word could land after the newer one's and stay: the
           coverage build's fixtures read all zero over a lit universe. */
        mt->timerTick(false);
        for (Universe *u : doc->inputOutputMap()->universes())
            u->processFaders();
    }
    QCoreApplication::processEvents();
    // The cue is on the fixtures the overview reads, before it draws.
    {
        FixtureGroup *wash = doc->fixtureGroup(m_rig.washGroup);
        QVERIFY(wash != nullptr && !wash->fixtureList().isEmpty());
        Fixture *head = doc->fixture(wash->fixtureList().first());
        QVERIFY(head != nullptr);
        int lit = 0;
        for (char v : head->channelValues())
            lit += uchar(v);
        QVERIFY2(lit > 0, qPrintable(head->name() + QStringLiteral(": the cue's values never reached it")));
    }
    auto frame = [overview]() {
        overview->repaint();
        QCoreApplication::processEvents();
    };
    /* Then frames until the beams' pools split on the cloths: the heads
       the overview draws travel to where the values put them over a frame
       or two. Counted in frames, not seconds. */
    int framesUp = 0;
    while (overview->m_beamMeshes.isEmpty() && framesUp < 10)
    {
        frame();
        ++framesUp;
    }
    QVERIFY2(!overview->m_beamMeshes.isEmpty(),
             qPrintable(QStringLiteral("no pool split after %1 frames (%2 landings)")
                        .arg(framesUp).arg(overview->m_throws.size())));
    REPORT("still look: the cue up by hand, the pools split on the cloths after %d frame(s)", framesUp);
    /* Then until the look is still: the heads have arrived and the view is
       back at full quality. While heads travel it draws light (no
       supersampling), and goes back 1.5 s after they stop: on a slow build
       that landed inside the measured frames, and the full-size buffers,
       8 MB, read as something kept (Debug gate, 2026-12-25). A few frames
       in a row, as the first one after the cue still starts such a run. */
    QElapsedTimer settling;
    settling.start();
    int framesSettling = 0;
    for (int calm = 0; calm < 3 && settling.elapsed() < 60000; ++framesSettling)
    {
        frame();
        calm = overview->m_degraded || overview->liveInputsChanged() ? 0 : calm + 1;
    }
    REPORT("still look: heads arrived, full quality after %d more frame(s)", framesSettling);
    QVERIFY2(!overview->m_degraded, "the still look never went back to full quality");
    const int warmUp = 10, measured = 60;
    struct Look { qsizetype throws = 0, meshes = 0, throwsAfter = 0, meshesAfter = 0; HeapCount from, to;
                  double fpFrom = 0, fpTo = 0; };
    auto still = [&]() {
        Look l;
        /* Where heap blocks aren't counted (Linux: mallinfo2's bytes alone)
           the arenas settle once over the first ~70 frames: +0.52 MB in
           frames 10-70, then +0.013, -0.001, -0.001, +0.001 MB in the next
           four windows of 60 (buildhost, 2026-11-29). So one more window
           first there; a leak still grows every window. */
        const int warm = heapInUse().blocks < 0 ? warmUp + measured : warmUp;
        for (int i = 0; i < warm; ++i)
            frame();
        l.throws = overview->m_throws.size();
        l.meshes = overview->m_beamMeshes.size();
        l.fpFrom = residentMB();
        l.from = heapInUse();
        for (int i = 0; i < measured; ++i)
            frame();
        l.to = heapInUse();
        l.fpTo = residentMB();
        l.throwsAfter = overview->m_throws.size();
        l.meshesAfter = overview->m_beamMeshes.size();
        return l;
    };
    auto report = [&](const char *what, const Look &look) {
        REPORT("still look, Rig Overview, %s: %lld landings, %lld meshes kept; over %d frames after %d: "
               "heap %+.3f MB, %+.0f blocks; footprint %+.2f MB (reported)", what,
               (long long)look.throwsAfter, (long long)look.meshesAfter, measured, warmUp,
               look.to.mb - look.from.mb, look.from.blocks >= 0 ? look.to.blocks - look.from.blocks : 0.0,
               look.fpTo - look.fpFrom);
    };
    const Look look = still();
    report("cloths under the trusses", look);
    REPORT("  (%.1f s)", took.elapsed() / 1000.0);

    QVERIFY2(!overview->m_degraded, "the quality changed while it was measured");
    QVERIFY(look.throws > 0);                  // it does throw rays: the test means something
    QVERIFY2(look.meshes > 0, "the cloths split no pool: the mesh table is not being tested");
    QCOMPARE(look.throwsAfter, look.throws);    // and keeps no landing new
    QCOMPARE(look.meshesAfter, look.meshes);    // nor a mesh
    if (look.from.mb >= 0)
        QVERIFY2(look.to.mb - look.from.mb < 0.5,
                 qPrintable(QString("a still look kept %1 MB of heap over %2 frames")
                            .arg(look.to.mb - look.from.mb, 0, 'f', 3).arg(measured)));
    if (look.from.blocks >= 0)
        QVERIFY2(look.to.blocks - look.from.blocks < 500,
                 qPrintable(QString("a still look kept %1 heap blocks over %2 frames")
                            .arg(look.to.blocks - look.from.blocks).arg(measured)));
}

/* A minute of the show (3,000 frames at 50 Hz), driven frame by frame so
   it takes the time the work does, not a minute: the timer's tick, every
   universe's frame, the values to the rig views as the app hands them
   over, a GO every two seconds. Resident memory after it against the show
   loaded; and no growth over the second half (sampled every 5 s).

   The Rig Overview is closed for it. What it keeps from frame to frame --
   where each beam's rays landed (StructureStudioView::m_throws) -- grows
   with the rays a moving show has it throw, up to its cap, and keeps the
   room it grew to (a QHash does not shrink): it steps up 5-30 MB at a
   time, whenever the beams the show lights and moves have thrown more rays
   than it has room for. When that falls in the second half is the show's
   order and the machine's pace, not a leak: GitHub's macOS runner
   (2026-11-28) stepped up 7 MB at 35 s; on newaudio, over 300 s, the
   table grew to 43 MB by 145 s and then held; with the overview closed
   the same 300 s were flat to 0.3 MB. What the overview must not do --
   keep anything new frame after frame -- is theOverviewKeepsNothingNew-
   OnAStillLook's, where it can be told from a cache filling; here the
   rest of the app (the engine, the scripts, the 2D plot drawing) is held
   to flat. */
void ShowScale_Test::memoryStaysFlatOverAMinute()
{
    Doc *doc = m_app->doc();
    MasterTimer *mt = doc->masterTimer();
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr);
    StructureStudioView *overview = mon->stageOverviewView(false);
    QVERIFY(overview != nullptr);           // open since theStudioAndOverviewKeepUp
    overview->window()->close();
    m_app->m_tab->setCurrentWidget(mon);    // the plot draws on
    settle(200);
    mt->stop();                             // the frames are ours now
    startShow();
    const int perSecond = int(MasterTimer::frequency());
    QElapsedTimer wall;
    wall.start();
    QList<double> samples, kept;
    /* A Debug build (the gate's Qt6 and Werror legs) takes 20 ms a frame
       by hand, a minute of the show a minute of the gate: it runs 20 s of
       the show; Release (the gate's Release leg, CI) the whole minute. */
#if defined(QT_NO_DEBUG)
    const int seconds = 60;
#else
    const int seconds = 20;
#endif
    for (int s = 0; s < seconds; ++s)
    {
        if (s % 2 == 0)
            go();
        for (int i = 0; i < perSecond; ++i)
        {
            mt->timerTick();
            for (Universe *u : doc->inputOutputMap()->universes())
                u->processFaders();
        }
        QCoreApplication::processEvents();
        if (s % 5 == 4)
        {
            samples << residentMB();
            kept << keptMB();
        }
    }
    const double wallS = wall.elapsed() / 1000.0;
    stopShow();
    mt->start();
    QVERIFY(m_loadedMB > 0 && !samples.isEmpty());
    const double growth = samples.last() - m_loadedMB;
    /* A trend, not noise: the second half's peak against the first half's.
       A leak makes each peak higher than the last. Freed memory isn't in it
       (keptMB()): it comes and goes in steps (dink: 248, 236, 221, 227 MB),
       and once it only came (brm, 2027-01-01: 216, then 231 and 244 MB in
       the last quarter minute). */
    double firstPeak = 0, secondPeak = 0;
    for (int i = 0; i < kept.size(); ++i)
    {
        double &peak = i < kept.size() / 2 ? firstPeak : secondPeak;
        peak = qMax(peak, kept.at(i));
    }
    const double secondHalf = secondPeak - firstPeak;
    QStringList at, keptAt;
    for (double mb : samples)
        at << QString::number(mb, 'f', 1);
    for (double mb : kept)
        keptAt << QString::number(mb, 'f', 1);
    REPORT("memory: %.1f MB loaded; every 5 s of the show: %s MB, growth %.1f MB; kept, without what was freed: "
           "%s MB, second half's peak %+.1f MB (%d s of show in %.1f s)", m_loadedMB, qPrintable(at.join(' ')), growth,
           qPrintable(keptAt.join(' ')), secondHalf, seconds, wallS);

    /* newaudio (macOS physical footprint): 124 MB loaded, 205 MB after the
       first 5 s of the show (the views' buffers, the scripts, the faders made
       once), then flat -- 0.4 MB over the second half in Release, 0.2 in
       Debug; ender +114 MB; Linux CI (resident set) 176 -> 308 MB, +132.
       Asserted in every build: memory is a count, not a clock. */
    QVERIFY2(growth < 200, qPrintable(QString("a minute of the show grew memory %1 MB").arg(growth)));
    QVERIFY2(secondHalf < 5, qPrintable(QString("memory still growing: %1 MB over the second half").arg(secondHalf)));
}

QTEST_MAIN(ShowScale_Test)
