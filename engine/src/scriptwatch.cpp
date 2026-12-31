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
        m_watched.insert(who, Watched { engine, allowedMs, false });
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
                w.leftMs -= kLookMs;
                if (w.leftMs > 0)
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
        int leftMs = 0;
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
