/*
  Q Light Controller Plus
  mastertimer.cpp

  Copyright (C) Heikki Junnila
                Massimo Callegari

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

#include <atomic>
#include <QDebug>
#include <QSettings>
#include <climits>
#include <time.h>
#include <QMutexLocker>
#include <QHash>
#include <cmath>
#include <utility>
#include <chrono>
#include <algorithm>

#if defined(WIN32) || defined(Q_OS_WIN)
#   include "mastertimer-win32.h"
#else
#   include <unistd.h>
#   include "mastertimer-unix.h"
#endif

#include "inputoutputmap.h"
#include "genericfader.h"
#include "mastertimer.h"
#include "dmxsource.h"
#include "effectscriptrunner.h"
#include "chaser.h"
#include "function.h"
#include "universe.h"
#include "doc.h"

#define MASTERTIMER_FREQUENCY "mastertimer/frequency"
#define MASTERTIMER_REALTIME "mastertimer/realtime"
#define LATE_TO_BEAT_THRESHOLD 25

/* Optional tick-timing instrumentation for stress testing. Enabled at runtime
 * by setting the QLC_TICKLOG environment variable (to a tick-report interval,
 * default 200). Near-zero cost when disabled: a single cached bool check. It
 * measures the wall time spent computing each tick (function writes + DMX
 * sources) and warns whenever that exceeds the tick budget, i.e. the engine
 * cannot keep up at the configured frequency. */
static bool tickLogEnabled()
{
    static int state = -1; // -1 unknown, 0 off, >0 report interval
    if (state == -1)
    {
        QByteArray v = qgetenv("QLC_TICKLOG");
        state = v.isNull() ? 0 : qMax(1, v.toInt());
        if (state == 0 && !v.isNull())
            state = 200;
    }
    return state > 0;
}
static int tickLogInterval()
{
    QByteArray v = qgetenv("QLC_TICKLOG");
    int n = v.toInt();
    return n > 0 ? n : 200;
}

/**
 * CPU time consumed by the calling thread, in nanoseconds; 0 if unavailable.
 *
 * The tick has always been timed with a QElapsedTimer, which measures elapsed
 * REAL time. If the scheduler deschedules the timer thread mid-tick, that lost
 * time is counted as engine work: one measured tick read 179 ms against a
 * 20 ms budget while the engine had actually done ~53 us of work. A load
 * indicator fed from that number reports catastrophic overload on a machine
 * whose only problem is that it is not running us. Reading the thread's own
 * CPU clock separates the two.
 *
 * CLOCK_THREAD_CPUTIME_ID is POSIX and present on both Linux and macOS
 * (10.12+), so one implementation covers every platform this fork builds for
 * except Windows, which falls back to 0 (the UI treats 0 as "unknown" and
 * keeps showing the wall figure).
 */
static quint64 threadCpuNs()
{
#if defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
        return quint64(ts.tv_sec) * 1000000000ULL + quint64(ts.tv_nsec);
#endif
    return 0;
}

/** The timer tick frequency in Hertz */
/* Set by timerTick(true) for its own duration, on the timer thread */
static thread_local bool t_inTimerFrame = false;

uint MasterTimer::s_frequency = 50;
uint MasterTimer::s_tick = 20;

/** The timer that sends frames now, or none: its frame rate is everyone's */
static std::atomic<const MasterTimer *> s_sending{nullptr};

//#define DEBUG_MASTERTIMER

#ifdef DEBUG_MASTERTIMER
quint64 ticksCount = 0;
#endif

/*****************************************************************************
 * Initialization
 *****************************************************************************/

MasterTimer::MasterTimer(Doc* doc)
    : QObject(doc)
    , m_scheduling(SchedulingUnknown)
    , d_ptr(new MasterTimerPrivate(this))
    , m_stopAllFunctions(false)
    , m_beatSourceType(None)
    , m_currentBPM(120)
    , m_beatTimeDuration(500)
    , m_beatRequested(false)
{
    m_clock.start();
    Q_ASSERT(doc != NULL);
    Q_ASSERT(d_ptr != NULL);

    m_tickComputeUs.storeRelaxed(0);
    m_tickComputePeakUs.storeRelaxed(0);
    m_tickCpuUs.storeRelaxed(0);
    m_tickCpuPeakUs.storeRelaxed(0);

    /* A rate whose frame is not a whole number of ms is put to the nearest
       one that is: tick() is in ms, so 60 Hz ran every fade 4% slow.
       Not while a show plays: a second show in memory (Remap Fixtures, a part
       of another show opened) read a rate changed in Settings "from the next
       start", and every fade ran by its tick at the old one's frames. */
    if (s_sending.load() == nullptr)
    {
        s_frequency = savedFrameRate();
        s_tick = 1000 / s_frequency;
    }
}

MasterTimer::~MasterTimer()
{
    if (d_ptr->isRunning() == true)
        stop();

    delete d_ptr;
    d_ptr = NULL;
}

void MasterTimer::start()
{
    Q_ASSERT(d_ptr != NULL);
    /* The thread isn't running: the time it was stopped isn't a late frame */
    m_lastFrameNs = 0;
    const MasterTimer *none = nullptr;
    s_sending.compare_exchange_strong(none, this);
    d_ptr->start();
}

bool MasterTimer::running() const
{
    return d_ptr != NULL && d_ptr->isRunning();
}

void MasterTimer::stop()
{
    Q_ASSERT(d_ptr != NULL);
    stopAllFunctions();
    d_ptr->stop();
    const MasterTimer *me = this;
    s_sending.compare_exchange_strong(me, nullptr);

    /* After the timer thread has fully stopped, clear any remaining function
     * pointers to prevent dangling references if a function slipped through
     * the stopAllFunctions/startQueue race window. (Upstream 7e2f4ae84.) */
    QMutexLocker locker(&m_functionListMutex);
    m_functionList.clear();
    m_startQueue.clear();
    m_putOff.clear();
}

void MasterTimer::timerTick(bool wakeUniverses)
{
    Doc *doc = qobject_cast<Doc*> (parent());
    Q_ASSERT(doc != NULL);

    /* frameTiming(): only a real frame, not a test's direct call */
    if (wakeUniverses)
    {
        const qint64 now = m_clock.nsecsElapsed();
        if (m_lastFrameNs != 0)
        {
            const qint64 period = 1000000000LL / qint64(s_frequency);
            const qint64 gap = now - m_lastFrameNs;
            m_framesSeen.fetch_add(1, std::memory_order_relaxed);
            if (gap > period + period / 2)
                m_framesLate.fetch_add(1, std::memory_order_relaxed);
            if (gap > period * 2 + period / 2)
                m_framesDropped.fetch_add(1, std::memory_order_relaxed);
        }
        m_lastFrameNs = now;
    }

#ifdef DEBUG_MASTERTIMER
    qDebug() << "[MasterTimer] *********** tick:" << ticksCount++ << "**********";
#endif

    bool beatNow = false;
    switch (m_beatSourceType)
    {
        case Internal:
        {
            /* A beat each time the clock crosses a whole beat -- the same
               clock the effects read, so the beat() listeners and the
               effects agree on where the beat is. (It used to be a timer of
               its own, restarted on every tempo change.) A clock pulled
               back by a tap doesn't fire the same beat twice. */
            bool fire = false;
            {
                QMutexLocker locker(&m_clockMutex);
                const qint64 index = qint64(std::floor(positionAtLocked(m_clock.nsecsElapsed())));
                if (index > m_lastBeatIndex)
                {
                    m_lastBeatIndex = index;
                    fire = true;
                }
            }
            if (fire)
            {
                beatNow = true;
                emit beat();
            }
        }
        break;
        case External:
        break;

        case None:
        default:
        break;
    }

    /* A beat requested since the last tick (requestBeat(): the external
       beat, from the input thread) is taken here, once. The flag used to be
       cleared at the end of the tick, which lost a beat that came in
       during one (TSan L4). */
    const bool requested = m_beatRequested.exchange(false, std::memory_order_acq_rel);
    m_tickBeat.store(m_beatSourceType != None && (beatNow || requested), std::memory_order_relaxed);

    QList<Universe *> universes = doc->inputOutputMap()->claimUniverses();

    struct FrameScope
    {
        explicit FrameScope(bool on) : was(t_inTimerFrame) { t_inTimerFrame = on; }
        ~FrameScope() { t_inTimerFrame = was; }
        const bool was;
    } frameScope(wakeUniverses);

    const bool tlog = tickLogEnabled();
    // Always measure the tick compute time — it is a single QElapsedTimer and
    // feeds the always-on load indicator (m_tickComputeUs). The verbose
    // per-tick logging below stays gated behind tickLogEnabled().
    QElapsedTimer computeTimer;
    computeTimer.start();
    const quint64 cpuStart = threadCpuNs();

    timerTickFunctions(universes);
    timerTickDMXSources(universes);

    const double ms = computeTimer.nsecsElapsed() / 1.0e6;
    const quint32 us = quint32(computeTimer.nsecsElapsed() / 1000);
    m_tickComputeUs.storeRelaxed(us);
    if (us > m_tickComputePeakUs.loadRelaxed())
        m_tickComputePeakUs.storeRelaxed(us);

    /* CPU actually burned by this tick. Wall minus CPU is time the thread was
       not running, i.e. scheduling jitter rather than engine load. */
    const quint64 cpuEnd = threadCpuNs();
    const quint32 cpuUs = (cpuStart && cpuEnd > cpuStart)
                          ? quint32((cpuEnd - cpuStart) / 1000) : 0;
    m_tickCpuUs.storeRelaxed(cpuUs);
    if (cpuUs > m_tickCpuPeakUs.loadRelaxed())
        m_tickCpuPeakUs.storeRelaxed(cpuUs);

    if (tlog)
    {
        // accumulate compute-time stats and warn on per-tick budget overruns
        static quint64 nTicks = 0;
        static double sumMs = 0, maxMs = 0;
        static quint64 overruns = 0;
        const double budgetMs = double(s_tick);
        nTicks++;
        sumMs += ms;
        if (ms > maxMs) maxMs = ms;
        if (ms > budgetMs)
        {
            overruns++;
            qWarning("[TICKLOG] tick compute %.2f ms > budget %.0f ms (%d running funcs, %d universes)",
                     ms, budgetMs, int(m_functionList.size()), int(universes.size()));
        }
        if ((nTicks % quint64(tickLogInterval())) == 0)
        {
            qWarning("[TICKLOG] %llu ticks: mean %.2f ms, max %.2f ms, budget %.0f ms, overruns %llu (%.1f%%)",
                     nTicks, sumMs / nTicks, maxMs, budgetMs, overruns,
                     100.0 * double(overruns) / double(nTicks));
        }
    }

    /* The universes' frame -- their faders, the fades, the zeroed
       intensities -- runs on each universe's own thread: wake it now, from
       here. It used to be woken by tickReady() queued through the GUI
       thread, so whenever that thread was busy (or, on a loaded machine,
       not scheduled) the rig froze on its last frame: a function stopped
       on time, yet its light stayed up for as long as the GUI was away.
       Ticked while the universes are still claimed, so none can be
       removed under the call. Only from the timer's own thread: see
       timerTick() in the header. */
    if (wakeUniverses)
    {
        foreach (Universe *universe, universes)
            if (universe != NULL)
                universe->tick();
    }

    doc->inputOutputMap()->releaseUniverses();

    m_tickBeat.store(false, std::memory_order_relaxed);

    //qDebug() << ">>>>>>>> MASTERTIMER TICK";
    emit tickReady();
}

uint MasterTimer::frequency()
{
    return s_frequency;
}

QList<uint> MasterTimer::frameRates()
{
    return { 10, 20, 25, 40, 50, 100, 125, 200, 250 };
}

QList<uint> MasterTimer::offeredFrameRates()
{
    return { 25, 40, 50, 100 };
}

uint MasterTimer::snapFrameRate(uint hz)
{
    if (hz == 0)
        return 50;
    uint best = 50;
    uint bestDiff = UINT_MAX;
    for (uint r : frameRates())
    {
        const uint diff = r > hz ? r - hz : hz - r;
        if (diff < bestDiff)
        {
            best = r;
            bestDiff = diff;
        }
    }
    return best;
}

uint MasterTimer::savedFrameRate()
{
    QSettings settings;
    const QVariant var = settings.value(MASTERTIMER_FREQUENCY);
    if (!var.isValid())
        return 50;
    const uint want = var.toUInt();
    const uint hz = snapFrameRate(want);
    if (hz != want)
        qWarning() << "MasterTimer: a frame rate of" << want << "Hz is not a whole number of ms;"
                   << "running at" << hz << "Hz";
    return hz;
}

void MasterTimer::setSavedFrameRate(uint hz)
{
    QSettings settings;
    const uint snapped = snapFrameRate(hz);
    if (snapped == 50)
        settings.remove(MASTERTIMER_FREQUENCY);     // the default: nothing kept
    else
        settings.setValue(MASTERTIMER_FREQUENCY, snapped);
}

bool MasterTimer::realtimeWanted()
{
    return QSettings().value(MASTERTIMER_REALTIME, true).toBool();
}

void MasterTimer::setRealtimeWanted(bool on)
{
    QSettings settings;
    if (on)
        settings.remove(MASTERTIMER_REALTIME);
    else
        settings.setValue(MASTERTIMER_REALTIME, false);
}

uint MasterTimer::tick()
{
    return s_tick;
}

bool MasterTimer::inTimerFrame()
{
    return t_inTimerFrame;
}

bool MasterTimer::catchesUp(CatchUp &state, qint64 nowNs, qint64 lateNs, double tickComputeMs)
{
    const double periodMs = 1000.0 / double(s_frequency);
    if (lateNs < 0 || lateNs > kMaxCatchUpNs || tickComputeMs >= periodMs * kCatchUpHeadroom)
        return false;
    if (state.windowStartNs < 0 || nowNs - state.windowStartNs >= 1000000000LL)
    {
        state.windowStartNs = nowNs;
        state.frames = 0;
    }
    if (state.frames >= kMaxCatchUpPerSecond)
        return false;
    state.frames++;
    return true;
}

double MasterTimer::tickComputeMs() const
{
    return m_tickComputeUs.loadRelaxed() / 1000.0;
}

double MasterTimer::tickCpuMs() const
{
    return m_tickCpuUs.loadRelaxed() / 1000.0;
}

MasterTimer::TimerScheduling MasterTimer::timerScheduling() const
{
    QMutexLocker locker(&m_schedulingMutex);
    return m_scheduling;
}

QString MasterTimer::timerSchedulingText() const
{
    QMutexLocker locker(&m_schedulingMutex);
    return m_schedulingText;
}

void MasterTimer::setTimerScheduling(TimerScheduling scheduling, const QString &text)
{
    QMutexLocker locker(&m_schedulingMutex);
    m_scheduling = scheduling;
    m_schedulingText = text;
}

MasterTimer::FrameTiming MasterTimer::frameTiming() const
{
    FrameTiming t;
    t.frames = m_framesSeen.load(std::memory_order_relaxed);
    t.late = m_framesLate.load(std::memory_order_relaxed);
    t.dropped = m_framesDropped.load(std::memory_order_relaxed);
    return t;
}

double MasterTimer::tickCpuPeakMs()
{
    return m_tickCpuPeakUs.fetchAndStoreRelaxed(0) / 1000.0;
}

double MasterTimer::tickComputePeakMs()
{
    return m_tickComputePeakUs.fetchAndStoreRelaxed(0) / 1000.0;
}

/*****************************************************************************
 * Functions
 *****************************************************************************/

void MasterTimer::startFunction(Function* function)
{
    if (function == NULL)
        return;

    QMutexLocker locker(&m_functionListMutex);
    if (m_startQueue.contains(function) == false)
        m_startQueue.append(function);
}

void MasterTimer::removeFunction(Function* function)
{
    if (function == NULL)
        return;

    /* Not in the timer at all -- the common case, Doc::clearContents()
       letting go of every function of a show: nothing to claim. */
    {
        QMutexLocker locker(&m_functionListMutex);
        if (m_startQueue.contains(function) == false && m_functionList.contains(function) == false)
            return;
    }

    // Remove the function from both the running list and the start queue under
    // the lock. timerTickFunctions() holds the same (recursive) lock while it
    // iterates m_functionList, so once this returns the timer thread is
    // guaranteed not to be ticking this function: the caller (Doc) can then
    // delete it safely, on its own thread (preserving QObject thread affinity).
    /* A running one is STOPPED first, the way a tick stops it: postRun() lets
       go of what it drives -- its faders, a chaser's steps. Taken out of the
       list without it, its faders stayed in the universes with nothing left to
       dismiss them, and the last thing it sent hung on the fixtures ("every
       time I run a function and then remove it .. the last thing sent hangs").
       The universes are claimed before the list lock, in the tick's own order. */
    /* functionStopped is emitted only AFTER the universes are released. This
       runs on the caller's (main) thread, so its main-thread listeners are
       called directly, and one of them (EffectScriptRunner, tearing down the
       last playing effect) claims the universes itself: emitted with them
       held, it blocked on the non-recursive universe mutex for good -- the UI
       froze, then the timer thread and the DMX output with it. */
    Doc *doc = qobject_cast<Doc *>(parent());
    QList<Universe *> universes;
    if (doc != nullptr)
        universes = doc->inputOutputMap()->claimUniverses();
    bool stopped = false;
    {
        QMutexLocker locker(&m_functionListMutex);
        const bool ticking = m_functionList.contains(function);
        m_startQueue.removeAll(function);
        m_putOff.removeAll(function);
        m_functionList.removeAll(function);
        if (ticking && function->isRunning())
        {
            function->stop(FunctionParent::master());
            function->postRun(this, universes);
            stopped = true;
        }
    }
    if (doc != nullptr)
        doc->inputOutputMap()->releaseUniverses();
    if (stopped)
        emit functionStopped(function->id());
}

void MasterTimer::stopAllFunctions()
{
    m_stopAllFunctions = true;

    /* Wait until all functions have been stopped -- and the queued ones
       with them. A tick stops the running functions and only then moves its
       start queue into the list, so a check between the two used to see
       none running and return; the queued function then started, and stayed
       in the list for File > New/Open to delete under it (TSan M1). Checked
       under the list's lock, so a check never lands mid-tick. With no timer
       thread nothing would take the queue: it is dropped instead. */
    for (;;)
    {
        {
            QMutexLocker locker(&m_functionListMutex);
            if (m_startQueue.isEmpty() == false && d_ptr->isRunning() == false)
                m_startQueue.clear();
            if (m_functionList.isEmpty() && m_startQueue.isEmpty())
                break;
        }
#if defined(WIN32) || defined(Q_OS_WIN)
        Sleep(10);
#else
        usleep(10000);
#endif
    }

    m_stopAllFunctions = false;
}

void MasterTimer::fadeAndStopAll(int timeout)
{
    if (timeout)
    {
        Doc *doc = qobject_cast<Doc*> (parent());
        Q_ASSERT(doc != NULL);

        QList<Universe *> universes = doc->inputOutputMap()->claimUniverses();
        foreach (Universe *universe, universes)
            universe->setFaderFadeOut(timeout);
        // No tick runs while they are claimed: the next one stops them all,
        // and none writes on what is fading in between.
        m_stopAllFunctions = true;

        doc->inputOutputMap()->releaseUniverses();
    }

    // At last, stop all functions
    stopAllFunctions();

    /* And the effects: what they had on the wire fades with the rest
       (Universe::freezeForFadeOut()). Played on over their cue's own Out
       time they came back over the fade. */
    if (timeout)
    {
        EffectScriptRunner *effects = qobject_cast<Doc *>(parent())->effectScriptRunner();
        if (effects != nullptr && effects->thread() == QThread::currentThread())
            effects->stopAtOnce();
        else if (effects != nullptr)
            QMetaObject::invokeMethod(effects, [effects]() { effects->stopAtOnce(); }, Qt::QueuedConnection);
    }
}

void MasterTimer::refreshPreviewGates()
{
    // Under the list's lock: no tick runs meanwhile (it holds it for the
    // whole tick), so the gates are worked out here as the tick would.
    QMutexLocker locker(&m_functionListMutex);
    for (int pass = 0; pass < 8; ++pass)
    {
        const quint32 gen = Function::sourcesGeneration();
        for (Function *f : std::as_const(m_functionList))
            if (f != nullptr)
                f->refreshPreviewGate();
        for (Function *f : std::as_const(m_startQueue))
            if (f != nullptr)
                f->refreshPreviewGate();
        // A gate that changed bumps the generation: its children look again.
        if (Function::sourcesGeneration() == gen)
            break;
    }
}

int MasterTimer::runningFunctions() const
{
    // Locked: never a count from the middle of a tick (TSan M1). The lock is
    // recursive and a tick is short, so a GUI caller waits at most one tick.
    QMutexLocker locker(&m_functionListMutex);
    return m_functionList.size();
}

void MasterTimer::setFunctionCostProbe(bool on)
{
    QMutexLocker locker(&m_functionListMutex);
    m_costNs.clear();
    m_costTicks = 0;
    m_costProbe.store(on, std::memory_order_relaxed);
}

QList<MasterTimer::FunctionCost> MasterTimer::takeFunctionCosts(int top)
{
    QMutexLocker locker(&m_functionListMutex);
    QList<FunctionCost> out;
    if (m_costProbe.load(std::memory_order_relaxed) && m_costTicks > 0)
    {
        double total = 0;
        for (auto it = m_costNs.constBegin(); it != m_costNs.constEnd(); ++it)
            if (it.key() != Function::invalidId())
                total += double(it.value());
        for (auto it = m_costNs.constBegin(); it != m_costNs.constEnd(); ++it)
        {
            if (it.key() == Function::invalidId())
                continue;               // not in the Doc: nothing to open
            FunctionCost c;
            c.id = it.key();
            c.msPerTick = double(it.value()) / double(m_costTicks) / 1.0e6;
            c.share = total > 0 ? double(it.value()) / total : 0.0;
            out << c;
        }
        std::sort(out.begin(), out.end(), [](const FunctionCost &a, const FunctionCost &b)
                  { return a.msPerTick > b.msPerTick || (a.msPerTick == b.msPerTick && a.id < b.id); });
        if (top >= 0 && out.size() > top)
            out.erase(out.begin() + top, out.end());
    }
    m_costNs.clear();
    m_costTicks = 0;
    return out;
}

void MasterTimer::timerTickFunctions(QList<Universe *> universes)
{
    // Hold the function-list lock for the whole tick. The mutex is recursive so
    // that Function::write() -> MasterTimer::startFunction() (same thread)
    // re-locks safely; it makes m_functionList iteration here mutually exclusive
    // with structural changes from other threads (removeFunction()), so a
    // Function can no longer be deleted out from under this loop.
    QMutexLocker locker(&m_functionListMutex);

    // List of m_functionList indices that should be removed at the end of this
    // function. The functions at the indices have been stopped.
    QList<int> removeList;

    bool functionListHasChanged = false;
    bool stoppedAFunction = true;
    bool firstIteration = true;

    /* The cost probe is read once per tick: off, this is the whole price. */
    const bool probe = m_costProbe.load(std::memory_order_relaxed);
    auto timedWrite = [&](Function *f)
    {
        if (!probe)
        {
            f->write(this, universes);
            return;
        }
        const auto t0 = std::chrono::steady_clock::now();
        f->write(this, universes);
        m_costNs[f->id()] += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                 std::chrono::steady_clock::now() - t0).count();
    };
    if (probe)
        m_costTicks++;

    while (stoppedAFunction)
    {
        stoppedAFunction = false;
        removeList.clear();

        for (int i = 0; i < m_functionList.size(); i++)
        {
            Function* function = m_functionList.at(i);

            if (function != NULL)
            {
                /* Run the function unless it's supposed to be stopped */
                // Show only: the faders it makes follow what started it.
                function->refreshPreviewGate();
                GenericFader::CreationScope faderScope(&function->previewGate(), &function->showStamp(), function->id(),
                                                        &function->rehearsalGate());
                if (function->stopped() == false && m_stopAllFunctions == false)
                {
                    /* One whose new start was put off to this frame, or that
                       was stopped and started again since the last one, is
                       started below, from its start. Written here too, where
                       it had got to, a script at its last line ended the new
                       run before it began. Not so a cue list: the GO that
                       starts it again is spent here, on the run it was given
                       to, and a Hazard hold with it (HazardArming_Test::
                       aGoDuringFadeAndStopStillFires). */
                    const bool startsBelow = m_putOff.contains(function)
                        || (m_startQueue.contains(function) && qobject_cast<Chaser *>(function) == nullptr);
                    if (firstIteration && !startsBelow)
                        timedWrite(function);
                }
                else
                {
                    // Clear function's parentList
                    if (m_stopAllFunctions)
                        function->stop(FunctionParent::master());
                    /* Function should be stopped instead */
                    function->postRun(this, universes);
                    //qDebug() << "[MasterTimer] Add function (ID: " << function->id() << ") to remove list ";
                    removeList << i; // Don't remove the item from the list just yet.
                    functionListHasChanged = true;
                    stoppedAFunction = true;

                    emit functionStopped(function->id());
                }
            }
        }

        // Remove functions that need to be removed AFTER all functions have been run
        // for this round. This is done separately to prevent a case when a function
        // is first removed and then another is added (chaser, for example), keeping the
        // list's size the same, thus preventing the last added function from being run
        // on this round. The indices in removeList are automatically sorted because the
        // list is iterated with an int above from 0 to size, so iterating the removeList
        // backwards here will always remove the correct indices.
        QListIterator <int> it(removeList);
        it.toBack();
        while (it.hasPrevious() == true)
            m_functionList.removeAt(it.previous());

        firstIteration = false;
    }

    // Start queued functions. The recursive lock is already held; write() below
    // may call startFunction() (which re-locks on this thread) — that is fine.
    /* A function may start again within its tick (a look a cue let go and a
       hit took up at once), and what started it counts on that. Two Scripts
       that start each other would keep this loop, and so the output, for
       ever: past kMostStarts a start waits for the next tick -- or, stopping
       everything, is dropped. */
    static const int kMostStarts = 8;
    QHash<Function*, int> startsNow;
    m_putOff.clear();
    while (m_startQueue.size() > 0)
    {
        QList<Function*> startQueue(m_startQueue);
        m_startQueue.clear();

        foreach (Function* f, startQueue)
        {
            if (++startsNow[f] > kMostStarts)
            {
                if (m_stopAllFunctions)
                    f->stop(FunctionParent::master());
                else if (m_putOff.contains(f) == false)
                    m_putOff.append(f);
                continue;
            }
            f->refreshPreviewGate();
            GenericFader::CreationScope faderScope(&f->previewGate(), &f->showStamp(), f->id(),
                                                    &f->rehearsalGate());
            if (m_functionList.contains(f))
            {
                // Started again while running: from where start() put it.
                f->restartInPlace(this, universes);
            }
            else
            {
                m_functionList.append(f);
                functionListHasChanged = true;
            }
            f->preRun(this);
            timedWrite(f);
            emit functionStarted(f->id());
        }
    }
    m_startQueue = m_putOff;

    if (functionListHasChanged)
        emit functionListChanged();
}

/****************************************************************************
 * DMX Sources
 ****************************************************************************/

void MasterTimer::registerDMXSource(DMXSource *source)
{
    Q_ASSERT(source != NULL);

    QMutexLocker lock(&m_dmxSourceListMutex);
    if (m_dmxSourceList.contains(source) == false)
        m_dmxSourceList.append(source);
}

void MasterTimer::unregisterDMXSource(DMXSource *source)
{
    Q_ASSERT(source != NULL);

    QMutexLocker lock(&m_dmxSourceListMutex);
    m_dmxSourceList.removeAll(source);
}

void MasterTimer::timerTickDMXSources(QList<Universe *> universes)
{
    /* Lock before accessing the DMX sources list. */
    QMutexLocker lock(&m_dmxSourceListMutex);

    foreach (DMXSource *source, m_dmxSourceList)
    {
        Q_ASSERT(source != NULL);

#ifdef DEBUG_MASTERTIMER
        qDebug() << "[MasterTimer] ticking DMX source" << i;
#endif

        /* Get DMX data from the source */
        source->writeDMX(this, universes);
    }
}

/*************************************************************************
 * Beats generation
 *************************************************************************/

void MasterTimer::setBeatSourceType(MasterTimer::BeatsSourceType type)
{
    if (type == m_beatSourceType)
        return;

    // Count beats from here: switching Internal on mid-beat fires the next
    // whole beat, not a burst of every beat since the clock started.
    {
        QMutexLocker locker(&m_clockMutex);
        m_lastBeatIndex = qint64(std::floor(positionAtLocked(m_clock.nsecsElapsed())));
    }
    m_beatSourceType = type;
}

MasterTimer::BeatsSourceType MasterTimer::beatSourceType() const
{
    return m_beatSourceType;
}

void MasterTimer::requestBpmNumber(int bpm)
{
    if (bpm <= 0 || double(bpm) == this->bpm())
        return;
    setBpm(bpm);
}

int MasterTimer::bpmNumber() const
{
    return m_currentBPM;
}

int MasterTimer::beatTimeDuration() const
{
    return m_beatTimeDuration;
}

int MasterTimer::timeToNextBeat() const
{
    const double pos = beatPosition();
    double toNext = std::ceil(pos) - pos;
    if (toNext <= 0)
        toNext = 1.0;               // on the beat: the next one is a beat away
    return qRound(toNext * 60000.0 / bpm());
}

int MasterTimer::nextBeatTimeOffset() const
{
    // get the time offset to the next beat
    int toNext = timeToNextBeat();
    // get the percentage of beat time passed
    int beatPercentage = (100 * toNext) / m_beatTimeDuration;

    // if a Function has been started within the first LATE_TO_BEAT_THRESHOLD %
    // of a beat, then it means it is "late" but there's
    // no need to wait a whole beat
    if (beatPercentage <= LATE_TO_BEAT_THRESHOLD)
        return toNext;

    // otherwise we're running early, so we should wait the
    // whole remaining time
    return -toNext;
}

bool MasterTimer::isBeat() const
{
    return m_tickBeat.load(std::memory_order_relaxed);
}

void MasterTimer::requestBeat()
{
    // forceful request of a beat, processed at
    // the next timerTick call
    m_beatRequested.store(true, std::memory_order_release);
    // An external source says the beat is now: pull the clock towards it.
    alignBeat(0.5);
}

/*************************************************************************
 * The beat clock
 *************************************************************************/

double MasterTimer::positionAtLocked(qint64 ns) const
{
    return m_anchorBeats + double(ns - m_anchorNs) / 1e9 * m_bpm / 60.0;
}

double MasterTimer::beatPosition() const
{
    QMutexLocker locker(&m_clockMutex);
    return positionAtLocked(m_clock.nsecsElapsed());
}

double MasterTimer::bpm() const
{
    QMutexLocker locker(&m_clockMutex);
    return m_bpm;
}

void MasterTimer::setBpm(double bpm)
{
    if (!(bpm >= 1.0 && bpm <= MaxBpm))
        return;
    int rounded;
    {
        QMutexLocker locker(&m_clockMutex);
        if (bpm == m_bpm)
            return;
        const qint64 now = m_clock.nsecsElapsed();
        m_anchorBeats = positionAtLocked(now);
        m_anchorNs = now;
        m_bpm = bpm;
        rounded = qRound(bpm);
    }
    m_beatTimeDuration = qRound(60000.0 / bpm);
    if (rounded != m_currentBPM)
    {
        m_currentBPM = rounded;
        emit bpmNumberChanged(rounded);
    }
}

void MasterTimer::alignBeat(double pull)
{
    QMutexLocker locker(&m_clockMutex);
    const qint64 now = m_clock.nsecsElapsed();
    const double pos = positionAtLocked(now);
    m_anchorBeats = pos + (std::round(pos) - pos) * qBound(0.0, pull, 1.0);
    m_anchorNs = now;
}

double MasterTimer::tap()
{
    const qint64 now = m_clock.nsecsElapsed();
    if (!m_taps.isEmpty() && now - m_taps.last() > 2000000000LL)
        m_taps.clear();
    m_taps << now;
    while (m_taps.size() > 5)       // four intervals
        m_taps.removeFirst();

    if (m_taps.size() >= 2)
    {
        const double avgNs = double(m_taps.last() - m_taps.first()) / (m_taps.size() - 1);
        setBpm(60e9 / avgNs);
    }
    alignBeat(1.0);
    return bpm();
}
