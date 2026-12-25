/*
  Q Light Controller Plus
  steppedshow.h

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

#ifndef STEPPEDSHOW_H
#define STEPPEDSHOW_H

#include <QCoreApplication>
#include <QSemaphore>
#include <QTimer>
#include <QtTest>
#include <atomic>
#include <chrono>
#include <functional>
#include <thread>

#include "doc.h"
#include "effectscriptrunner.h"
#include "inputoutputmap.h"
#include "mastertimer.h"
#include "padrun.h"
#include "programmercontroller.h"
#include "showclock.h"
#include "showtreecontroller.h"
#include "universe.h"

/**
 * The show's time by hand: a step is one tick of the engine, one frame of the
 * faders, one tick of the effects and one look of the Show Tree's timers, in
 * that order and ShowClock with them. GitHub's Mac stood still in the middle
 * of runs timed on the real clock (hitruns, showplayback, 2026-12-24), and
 * those sat through every second of it.
 *
 * The tick runs on a thread of its own, as in the app: on this one, an ending
 * effect waits for the universes its own tick holds.
 */
class SteppedShow final
{
public:
    /** @p frame: with the universes claimed, after each tick's faders. */
    explicit SteppedShow(Doc *doc, const std::function<void(const QList<Universe *> &)> &frame = {})
        : m_doc(doc)
        , m_frame(frame)
    {
        ShowClock::setTestMs(m_now);
        m_thread = std::thread([this]() {
            for (;;)
            {
                m_go.acquire();
                if (m_stop)
                    return;
                m_doc->masterTimer()->timerTick();
                const QList<Universe *> unis = m_doc->inputOutputMap()->claimUniverses();
                for (Universe *u : unis)
                    u->processFaders();
                if (m_frame)
                    m_frame(unis);
                m_doc->inputOutputMap()->releaseUniverses(false);
                m_done.release();
            }
        });
    }

    ~SteppedShow()
    {
        m_stop = true;
        m_go.release();
        m_thread.join();
        ShowClock::setTestMs(-1);
    }

    qint64 now() const { return m_now; }

    void step(int count = 1)
    {
        for (int i = 0; i < count; ++i)
        {
            m_now += int(MasterTimer::tick());
            ShowClock::setTestMs(m_now);
            frame();
            QCoreApplication::processEvents();      // what started and stopped
            if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
                runner->slotTick();
            if (ShowTreeController *st = m_doc->showTree())
            {
                if (st->m_refireTimer != nullptr && st->m_refireTimer->isActive())
                    st->refireStep();
                if (st->m_releaseTimer != nullptr && st->m_releaseTimer->isActive())
                    st->releaseStep();
                if (st->m_lifeTimer != nullptr && st->m_lifeTimer->isActive())
                    st->lifeStep();
                if (st->m_replayTimer != nullptr && st->m_replayTimer->isActive())
                    st->slotReplayTick();
                if (st->m_settleTimer != nullptr && st->m_settleTimer->isActive()
                    && st->m_settleClock.elapsed() >= ShowTreeController::kAutoReplayMs)
                    st->slotSettled();
            }
            if (PadRun *pad = m_doc->programmer()->padRun(); pad != nullptr && m_now % PadRun::blinkMs() < int(MasterTimer::tick()))
                pad->letGoFinishedOneShots();
            QCoreApplication::processEvents();
        }
    }

    /** One tick and its frame alone, no time passing. */
    void frame()
    {
        m_go.release();
        m_done.acquire();
    }

    /** @p ms of show time. */
    void wait(int ms) { step((ms + int(MasterTimer::tick()) - 1) / int(MasterTimer::tick())); }

    /** Until @p over, at most @p ms of show time. */
    bool until(const std::function<bool()> &over, int ms)
    {
        for (const qint64 end = m_now + ms; !over() && m_now < end;)
            step();
        return over();
    }

    /** Run @p blocking, which waits for the engine's own thread to tick (stop
     *  all and wait, a mode change): the ticks go on by themselves meanwhile. */
    void ticking(const std::function<void()> &blocking)
    {
        std::atomic<bool> over { false };
        std::thread pump([this, &over]() {
            while (!over)
            {
                m_go.release();
                m_done.acquire();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        });
        blocking();
        over = true;
        pump.join();
    }

private:
    Doc *m_doc;
    std::function<void(const QList<Universe *> &)> m_frame;
    std::thread m_thread;
    QSemaphore m_go, m_done;
    std::atomic<bool> m_stop { false };
    qint64 m_now = 1000;
};

#endif
