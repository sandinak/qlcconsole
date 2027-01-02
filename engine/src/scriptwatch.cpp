/*
  Q Light Controller Plus - qlcconsole fork
  scriptwatch.cpp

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

#include <QCoreApplication>
#include <QHash>
#include <QJSEngine>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QWaitCondition>
#include <atomic>
#include <ctime>

#if defined(Q_OS_WIN)
#   ifndef NOMINMAX
#       define NOMINMAX
#   endif
#   include <windows.h>
#else
#   include <pthread.h>
#   if defined(Q_OS_DARWIN)
#       include <mach/mach.h>
#   endif
#endif

#include "scriptwatch.h"

namespace
{
std::atomic<double> s_patience { 1.0 };

/** How often the watching thread looks. */
const int kLookMs = 100;
/** Looks with nothing to watch before it sleeps until there is: an effect
 *  that plays calls its script 50 times a second, and none of those wakes
 *  it. */
const int kIdleLooks = 50;
/** Held up (its thread waits for a processor, or for memory), a script has
 *  this many times its allowance before it is stopped all the same: a busy
 *  computer is no reason to stop a good one. */
const int kHeldUpTimes = 5;

#if defined(Q_OS_WIN)
using ThreadId = DWORD;
ThreadId thisThread() { return GetCurrentThreadId(); }
#else
using ThreadId = pthread_t;
ThreadId thisThread() { return pthread_self(); }
#endif

/** How long a thread has run on a processor so far, in milliseconds; below 0
 *  when the system can't say. The thread must be there (ScriptWatch's is: it
 *  is in the call that is watched). */
qint64 ranMs(ThreadId thread)
{
#if defined(Q_OS_WIN)
    const HANDLE handle = OpenThread(THREAD_QUERY_INFORMATION, FALSE, thread);
    if (handle == nullptr)
        return -1;
    FILETIME made, ended, kernel, user;
    const bool ok = GetThreadTimes(handle, &made, &ended, &kernel, &user) != 0;
    CloseHandle(handle);
    const auto ticks = [](const FILETIME &t) { return (qint64(t.dwHighDateTime) << 32) + qint64(t.dwLowDateTime); };
    return ok ? (ticks(kernel) + ticks(user)) / 10000 : -1;
#elif defined(Q_OS_DARWIN)
    thread_basic_info_data_t info;
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    if (thread_info(pthread_mach_thread_np(thread), THREAD_BASIC_INFO, reinterpret_cast<thread_info_t>(&info), &count)
        != KERN_SUCCESS)
        return -1;
    return (qint64(info.user_time.seconds) + info.system_time.seconds) * 1000
           + (qint64(info.user_time.microseconds) + info.system_time.microseconds) / 1000;
#else
    clockid_t its;
    timespec t;
    if (pthread_getcpuclockid(thread, &its) != 0 || clock_gettime(its, &t) != 0)
        return -1;
    return qint64(t.tv_sec) * 1000 + t.tv_nsec / 1000000;
#endif
}

class Watcher final : public QThread
{
public:
    Watcher()
    {
        setObjectName(QStringLiteral("ScriptWatch"));
    }

    ~Watcher() override
    {
        {
            QMutexLocker locker(&m_mutex);
            m_quit = true;
            m_wake.wakeAll();
        }
        wait();
    }

    void watch(const ScriptWatch *who, QJSEngine *engine, int allowedMs)
    {
        QMutexLocker locker(&m_mutex);
        m_watched.insert(who, Watched { engine, thisThread(), allowedMs });
        if (!isRunning())
            start();
        else if (m_asleep)
            m_wake.wakeAll();
    }

    /** Before its engine runs anything more */
    void done(const ScriptWatch *who)
    {
        QMutexLocker locker(&m_mutex);
        const Watched w = m_watched.take(who);
        if (w.stopped)
            w.engine->setInterrupted(false);
    }

    bool stopped(const ScriptWatch *who)
    {
        QMutexLocker locker(&m_mutex);
        return m_watched.value(who).stopped;
    }

protected:
    void run() override
    {
        QMutexLocker locker(&m_mutex);
        int idle = 0;
        while (!m_quit)
        {
            m_asleep = idle >= kIdleLooks;
            if (m_asleep)
                m_wake.wait(&m_mutex);
            else
                m_wake.wait(&m_mutex, kLookMs);
            if (m_asleep)
            {
                m_asleep = false;
                idle = 0;
                continue;       // what woke it starts from here
            }
            idle = m_watched.isEmpty() ? idle + 1 : 0;
            for (Watched &w : m_watched)
            {
                if (w.stopped)
                    continue;
                w.sinceMs += kLookMs;
                const qint64 ran = ranMs(w.thread);
                if (w.ranBefore < 0)
                    w.ranBefore = ran;      // the first look at it, soon after it began
                if (w.sinceMs < w.allowedMs)
                    continue;
                if (ran >= 0 && ran - w.ranBefore < w.allowedMs - kLookMs && w.sinceMs < w.allowedMs * kHeldUpTimes)
                    continue;
                w.stopped = true;
                w.engine->setInterrupted(true);     // may be called from any thread
            }
        }
    }

private:
    struct Watched
    {
        QJSEngine *engine = nullptr;
        ThreadId thread {};         // it runs here
        int allowedMs = 0;
        int sinceMs = 0;            // of the watching thread's own looks
        qint64 ranBefore = -1;      // ranMs() at the first look
        bool stopped = false;
    };

    QMutex m_mutex;
    QWaitCondition m_wake;
    QHash<const ScriptWatch *, Watched> m_watched;
    bool m_asleep = false;
    bool m_quit = false;
};

/* Ended with the application, not with the library: a thread that is still
   there then may be cut off holding the lock (Windows). */
Watcher *s_watcher = nullptr;
QMutex s_watcherMutex;

void endWatcher()
{
    QMutexLocker locker(&s_watcherMutex);
    delete s_watcher;
    s_watcher = nullptr;
}

Watcher *watcher()
{
    QMutexLocker locker(&s_watcherMutex);
    if (s_watcher == nullptr && QCoreApplication::instance() != nullptr && !QCoreApplication::closingDown())
    {
        s_watcher = new Watcher;
        qAddPostRoutine(endWatcher);
    }
    return s_watcher;
}
}

void ScriptWatch::setPatience(double factor)
{
    s_patience.store(factor);
}

ScriptWatch::ScriptWatch(QJSEngine *engine, int allowedMs)
    : m_engine(engine)
    , m_allowedMs(allowedMs)
{
    Watcher *w = m_engine != nullptr ? watcher() : nullptr;
    if (w != nullptr)
        w->watch(this, m_engine, int(m_allowedMs * s_patience.load(std::memory_order_relaxed)));
    else
        m_engine = nullptr;     // nothing watches it
}

ScriptWatch::~ScriptWatch()
{
    Watcher *w = m_engine != nullptr ? watcher() : nullptr;
    if (w != nullptr)
        w->done(this);
}

bool ScriptWatch::stopped() const
{
    Watcher *w = m_engine != nullptr ? watcher() : nullptr;
    return w != nullptr && w->stopped(this);
}

QString ScriptWatch::why() const
{
    return QCoreApplication::translate("ScriptWatch", "it ran for %1 seconds without coming to an end, so it was "
                                                      "stopped").arg(m_allowedMs / 1000);
}
