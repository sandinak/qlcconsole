/*
  Q Light Controller Plus
  mastertimer.h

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

#ifndef MASTERTIMER_H
#define MASTERTIMER_H

#include <QAtomicInteger>
#include "qlcengine_export.h"
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QMutex>
#include <QRecursiveMutex>
#include <QList>
#include <atomic>

class MasterTimerPrivate;
class GenericFader;
class FadeChannel;
class DMXSource;
class Function;
class Universe;
class Doc;

/** @addtogroup engine Engine
 * @{
 */

class QLC_ENGINE_EXPORT MasterTimer : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(MasterTimer)

    friend class MasterTimerPrivate;

    /*************************************************************************
     * Initialization
     *************************************************************************/
public:
    /**
     * Create a new MasterTimer instance. MasterTimer takes care of running
     * functions and driving internal DMX universe dumping to output plugins.
     *
     * @param parent The parent Doc that owns the instance
     */
    MasterTimer(Doc* doc);

    /** Destroy a MasterTimer instance */
    virtual ~MasterTimer();

    /** Start the MasterTimer */
    void start();

    /** Stop the MasterTimer */
    void stop();
    /** The timer thread is running (start() and not stop()) */
    bool running() const;

    /** Driven by hand (the site's video reel records frame by frame, at
     *  show time rather than wall time): @a on stops the timer's thread
     *  and leaves the running functions be; each handTick() is then one
     *  frame, as the thread's would be. false starts the thread again. */
    void setHandDriven(bool on);
    /** One frame, while setHandDriven(true): the functions, then the
     *  universes woken to compute it on their own threads. */
    void handTick();

    /** Get the timer tick frequency in Hertz */
    static uint frequency();

    /** The frame rates the engine can run at: those whose frame is a whole
     *  number of milliseconds (tick() is in ms, and every fade adds it up;
     *  60 Hz would make each frame 16 ms and every fade 4% slow). */
    static QList<uint> frameRates();
    /** The rates Settings ▸ Advanced ▸ Engine offers (a subset of
     *  frameRates()). */
    static QList<uint> offeredFrameRates();
    /** @p hz, or the nearest of frameRates() (50 for 0). */
    static uint snapFrameRate(uint hz);
    /** This computer's frame rate (QSettings mastertimer/frequency, snapped):
     *  what the engine runs at from its next start. */
    static uint savedFrameRate();
    static void setSavedFrameRate(uint hz);
    /** Whether the timer thread asks for real-time scheduling (QSettings
     *  mastertimer/realtime, on unless turned off): from its next start. */
    static bool realtimeWanted();
    static void setRealtimeWanted(bool on);

    /** Get the length of one timer tick in milliseconds */
    static uint tick();

    /** Show time follows the wall clock: every tick is tick() ms of every
     *  fade, hold and effect, so a frame that comes @a lateNs late is
     *  followed by the ones it missed, back to back -- one more each time
     *  this says yes. Not when the tick just run left under a quarter of
     *  the period (@a tickComputeMs: catching up would hold the real-time
     *  timer on a core and fall further behind), past kMaxCatchUpNs (a
     *  computer that slept), nor more than kMaxCatchUpPerSecond frames in
     *  a second (@a state, the timer's own, at @a nowNs): then the timer
     *  starts again from now and that time is lost. */
    struct CatchUp
    {
        qint64 windowStartNs = -1;
        int frames = 0;
    };
    static bool catchesUp(CatchUp &state, qint64 nowNs, qint64 lateNs, double tickComputeMs);
    static constexpr qint64 kMaxCatchUpNs = 500000000;  // 25 frames at 50 Hz
    static constexpr int kMaxCatchUpPerSecond = 10;
    static constexpr double kCatchUpHeadroom = 0.75;   // of the period

    /** Whether the calling thread is inside a frame of the running timer
     *  (timerTick(true)), not a tick by hand: what may be left to finish
     *  off the tick (RGBMatrix::mapsAhead()) only there */
    static bool inTimerFrame();

    /** Compute time of the most recent tick, in milliseconds. This is how
     *  long the engine spent producing DMX for one tick (functions + DMX
     *  sources), i.e. the engine load against the per-tick budget (tick()).
     *  Lock-free; safe to read from the UI thread. */
    double tickComputeMs() const;

    /** Peak per-tick WALL time (ms) since the last call — reading resets the
     *  peak, so a UI poll shows the worst tick in its window.
     *
     *  Careful: this is elapsed real time, so it includes any period the timer
     *  thread was descheduled mid-tick and counts it as if it were work. Under
     *  scheduling pressure it can read many times the tick budget while the
     *  engine is nearly idle. For "how loaded is the engine" use
     *  tickCpuPeakMs(); the gap between the two is jitter, not load. */
    double tickComputePeakMs();

    /** CPU time actually consumed by the most recent tick, in milliseconds.
     *  Unlike tickComputeMs() this excludes time the thread was not running,
     *  so it is the honest answer to "how much work did the engine do".
     *  Returns 0 where the platform has no per-thread CPU clock. */
    double tickCpuMs() const;

    /** Peak per-tick CPU time (ms) since the last call — reading resets the
     *  peak. This is what a load indicator should display. */
    double tickCpuPeakMs();

    /** Frames the timer has started so far, counted against the time between
     *  them: "late" came more than half a period after it was due, "dropped"
     *  more than one and a half, so a whole frame never went out. Cumulative
     *  since the app started: whoever reads it keeps its own baseline.
     *  Lock-free; written by the timer thread only. */
    struct FrameTiming
    {
        quint64 frames = 0;
        quint64 late = 0;
        quint64 dropped = 0;
    };
    FrameTiming frameTiming() const;

    /** How the operating system schedules the timer thread. Set once each
     *  time the thread starts -- never per tick. */
    enum TimerScheduling
    {
        SchedulingUnknown = 0,  ///< the thread has not started yet
        SchedulingNormal,       ///< ordinary priority: no real-time mechanism here
        SchedulingRefused,      ///< real-time asked for, refused by the system
        SchedulingRealtime,     ///< real-time granted
        SchedulingOff           ///< real-time turned off on this computer (realtimeWanted())
    };

    /** The timer thread's scheduling, as of its last start. */
    TimerScheduling timerScheduling() const;
    /** In words, for a status line: which policy, which priority, why it was
     *  refused ("SCHED_FIFO priority 89", "refused: Operation not
     *  permitted"). Empty before the thread has started. */
    QString timerSchedulingText() const;

signals:
    void tickReady();

private:
    /** Called once by the timer thread as it starts (never per tick) */
    void setTimerScheduling(TimerScheduling scheduling, const QString &text);

    /** Execute one timer tick. MasterTimerPrivate's thread passes
     *  @a wakeUniverses: each universe computes its frame on its own
     *  thread, woken from here. A tick called by hand (the tests) leaves
     *  them asleep: its caller computes the frames itself
     *  (Universe::processFaders()), and two frames per tick would run
     *  every fade twice as fast. */
    void timerTick(bool wakeUniverses = false);

    /** The tests drive ticks by hand; a friend instead of a test-side
     *  `#define private public`, which breaks standard headers. */
    friend class SteppedShow;       // the tests' hand-stepped clock
    friend class PadRun_Test;
    friend class SystemTuning_Test;
    friend class ShowTree_Test;
    friend class SpeedMasters_Test;
    friend class PixelBoxes_Test;
    friend class SurfaceSim_Test;   // the surface simulator's (docs/dev/SURFACE_TESTS.md)
    friend class SurfacePages_Test;
    friend class XTouchOne_Test;
    friend class PadSim_Test;
    friend class PmjSim_Test;
    friend class UniverseSched_Test;  // the matrix share, ticked by hand

private:
    /** The timer tick frequency in Hertz */
    static uint s_frequency;

    /** Duration in milliseconds of a single tick */
    static uint s_tick;

    /** Compute time of the last tick in microseconds. Written on the timer
     *  thread, read on the UI thread; atomic keeps that lock-free. */
    QAtomicInteger<quint32> m_tickComputeUs;

    /** Peak per-tick compute (us) since the UI last read it (read = reset). */
    QAtomicInteger<quint32> m_tickComputePeakUs;

    /** CPU time consumed by the last tick, and the peak since the UI last read
     *  it (read = reset). Same threading contract as the wall-clock pair. */
    QAtomicInteger<quint32> m_tickCpuUs;
    QAtomicInteger<quint32> m_tickCpuPeakUs;

    /** frameTiming(). m_lastFrameNs belongs to the timer thread (0: none yet) */
    qint64 m_lastFrameNs = 0;
    std::atomic<quint64> m_framesSeen { 0 };
    std::atomic<quint64> m_framesLate { 0 };
    std::atomic<quint64> m_framesDropped { 0 };

    /** setTimerScheduling(): written by the timer thread as it starts, read
     *  by the UI whenever it asks */
    mutable QMutex m_schedulingMutex;
    TimerScheduling m_scheduling;
    QString m_schedulingText;

    /** The private reference to a MasterTimer platform dependent implementation */
    MasterTimerPrivate* d_ptr;

    /*********************************************************************
     * Functions
     *********************************************************************/
public:
    /** Start the given function */
    /** This should be called by the function itself */
    virtual void startFunction(Function* function);

    /**
     * Remove a Function from the running list and start queue so it can be
     * safely deleted by the caller. Takes the function-list lock, which the
     * tick loop also holds while iterating, so on return the timer thread is
     * guaranteed not to be ticking the function. Does NOT delete it (the caller
     * owns it and must delete it on its own thread to keep QObject affinity).
     */
    void removeFunction(Function* function);

    /** Stop all functions. Doesn't affect registered DMX sources. */
    void stopAllFunctions();

    /** Fade all functions for a given time and then stop them all */
    void fadeAndStopAll(int timeout);

    /** Get the number of currently running functions */
    /** Show only: bring every running (and queued) function's preview
     *  gate up to date now, between two ticks (Operate starting:
     *  Function::startLiveSession()), until no gate changes */
    void refreshPreviewGates();

    int runningFunctions() const;

    /** What one running function costs the tick: the time its write()
     *  took, averaged over the ticks measured. */
    struct FunctionCost
    {
        quint32 id = 0;
        double msPerTick = 0;   //!< mean write() time per measured tick
        double share = 0;       //!< of the cost of all running functions, 0..1
    };

    /** Measure what each running function's write() costs the tick, while
     *  @a on. Off (the default) the tick pays one relaxed atomic load per
     *  tick and nothing per function; on, two steady-clock reads per
     *  function per tick, taken on the timer thread under the lock the tick
     *  already holds. Turning it on or off starts a fresh window. The
     *  footer's Load popup turns it on while it is open. */
    void setFunctionCostProbe(bool on);
    bool functionCostProbe() const { return m_costProbe.load(std::memory_order_relaxed); }

    /** The @a top costliest functions of the window since the probe was
     *  turned on or this was last called (heaviest first), and start a new
     *  window. Empty while the probe is off or nothing ran. Safe from any
     *  thread (waits at most one tick). */
    QList<FunctionCost> takeFunctionCosts(int top);

signals:
    /** Tells that the list of running functions has changed */
    void functionListChanged();

    /** Emitted when a Function is started */
    void functionStarted(quint32 id);

    /** Function @a id, already running, was started again by another
     *  source (@a sourceId: a cue's collection, a hit's): the next cue
     *  playing the same scene, a hit fired again. Emitted from the thread
     *  that started it. */
    void functionStartedAgain(quint32 id, quint32 sourceId);

    /** Emitted when a Function has just been stopped */
    void functionStopped(quint32 id);

private:
    /** Execute one timer tick for each registered Function */
    void timerTickFunctions(QList<Universe *> universes);

private:
    /** List of currently running functions and the queue of functions waiting
     *  to start. Both are guarded by m_functionListMutex. */
    QList <Function*> m_functionList;
    QList <Function*> m_startQueue;

    /** Guards m_functionList and m_startQueue. Held by timerTickFunctions() for
     *  the whole tick; recursive so Function::write() -> startFunction() (same
     *  thread) can re-lock it. */
    mutable QRecursiveMutex m_functionListMutex;

    /** The cost probe (setFunctionCostProbe()): nanoseconds of write() per
     *  function id and the ticks measured, both guarded by
     *  m_functionListMutex. */
    std::atomic<bool> m_costProbe{false};
    QHash<quint32, qint64> m_costNs;
    qint64 m_costTicks = 0;

    /** Flag for stopping all functions: set on the GUI thread, read by the
     *  tick on the MasterTimer thread. */
    std::atomic<bool> m_stopAllFunctions;

    /*************************************************************************
     * DMX Sources
     *************************************************************************/
public:
    /**
     * Register a DMXSource for additional DMX data output (sliders and
     * other directly user-controlled gadgets). Each DMXSource instance
     * can be registered exactly once.
     *
     * @param source The DMXSource to register
     */
    virtual void registerDMXSource(DMXSource *source);

    /**
     * Unregister a previously registered DMXSource. This should be called
     * in the DMXSource's destructor (at the latest).
     *
     * @param source The DMXSource to unregister
     */
    virtual void unregisterDMXSource(DMXSource *source);

private:
    /** Execute one timer tick for each registered DMXSource */
    void timerTickDMXSources(QList<Universe *> universes);

private:
    /** List of currently registered DMX sources */
    QList <DMXSource*> m_dmxSourceList;

    /** Mutex that guards access to m_dmxSourceList
     *
     * In case both m_functionListMutex and m_dmxSourceListMutex are needed,
     * always lock m_functionListMutex first!
     */
    QRecursiveMutex m_dmxSourceListMutex;

    /*************************************************************************
     * Beats generation
     *************************************************************************/
public:
    enum BeatsSourceType
    {
        None,       //! MasterTimer won't bother to perform any beat generation
        Internal,   //! MasterTimer will be the beat generator
        External    //! Beats requests will come from an external source,
                    //! like MIDI beat clock or AudioInput BPM detection
    };

    /** Set the type of source for beats generation. */
    void setBeatSourceType(BeatsSourceType type);

    /** Get the current type of beat generation source */
    BeatsSourceType beatSourceType() const;

    /** Requests a $bpm number to be generated by MasterTimer if m_beatSourceType is "Internal",
     *  otherwise informs MasterTimer about how many $bpm have been detected by an external generator */
    void requestBpmNumber(int bpm);

    /** Get the current number of BPM under MasterTimer control */
    int bpmNumber() const;

    /** Get the duration of a beat in milliseconds */
    int beatTimeDuration() const;

    /** Get the time in milliseconds to the next beat */
    int timeToNextBeat() const;

    /** Get a positive or negative time offset in milliseconds that
     *  indicates how close the current timer tick is from a beat.
     *
     *  Example: a Scene with 1 beat fade in, at 120BPM (= 500ms)
     *  If the Scene is started 60ms after a beat, then this method returns 60,
     *  so the fade in should be 440ms long.
     *  If the Scene is started 380ms after a beat, then this method returns -120,
     *  so the fade in should be 620ms long.
     */
    int nextBeatTimeOffset() const;

    /** Return true if the current tick is also a beat, otherwise false */
    bool isBeat() const;

    /** Request MasterTimer to generate a beat. This is typically used by
     *  external beat detectors/generators. Note that this is a request, and
     *  not an immediate beat generation, since MasterTimer still works with ticks
     *  so the requested beat will happen in the worst case after a s_tick time, so typically 20ms
     *  unless otherwise specified by MASTERTIMER_FREQUENCY.
     *  This is quite safe cause even 300bpm should happen every 200ms. */
    void requestBeat();

    /*********************************************************************
     * The beat clock
     *
     * One running count of beats every effect reads, so two effects on the
     * same tempo are on the same beat whenever each was started. It runs at
     * bpm() whatever the beat source; a beat source (Internal fires beat()
     * on each whole beat, External re-aligns it on each beat it sends) and
     * the tap only steer it. See docs/design/SPEED_SPREAD_DESIGN.md, S1.
     *********************************************************************/
public:
    /** Beats since the clock started: whole part counts beats, the fraction
     *  is where in the beat we are. Continuous across tempo changes; safe to
     *  read from any thread. */
    double beatPosition() const;

    /** The tempo, fractional (bpmNumber() is the same, rounded). */
    double bpm() const;
    /** Set the tempo; the beat position carries on from where it is. Values
     *  outside 1..999 are ignored. */
    void setBpm(double bpm);

    /** Put a beat on now: move the clock's phase @p pull of the way (0..1)
     *  to the nearest whole beat. 1 snaps (a tap); less nudges (an external
     *  beat source, so a steady clock with jitter doesn't jolt the lights). */
    void alignBeat(double pull = 1.0);

    /** Tap tempo: the tempo from the average of the last four taps (a pause
     *  of two seconds starts over), and the beat on this tap. A first tap
     *  only sets the phase. Returns the tempo afterwards. */
    double tap();

private:
    /** Beat position at @p ns on m_clock. Caller holds m_clockMutex. */
    double positionAtLocked(qint64 ns) const;

    mutable QMutex m_clockMutex;
    QElapsedTimer m_clock;
    qint64 m_anchorNs = 0;          //!< m_clock time of the anchor
    double m_anchorBeats = 0;       //!< beat position at the anchor
    double m_bpm = 120;
    qint64 m_lastBeatIndex = 0;     //!< the whole beat Internal last fired
    QList<qint64> m_taps;           //!< recent taps, m_clock ns

signals:
    void bpmNumberChanged(int bpm);
    void beat();

private:
    /** The current type of beat source */
    BeatsSourceType m_beatSourceType;
    /** The current number of beats per minute emitted by a generator */
    int m_currentBPM;
    /** The duration of a beat in milliseconds according to m_currentBPM */
    int m_beatTimeDuration;
    /** A beat requested for the next tick (requestBeat(), any thread) */
    std::atomic<bool> m_beatRequested;
    /** This tick's beat, what isBeat() says while the tick runs */
    std::atomic<bool> m_tickBeat{false};
};

/** @} */

#endif
