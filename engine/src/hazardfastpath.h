/*
  Q Light Controller Plus
  hazardfastpath.h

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

#ifndef HAZARDFASTPATH_H
#define HAZARDFASTPATH_H

#include <QtGlobal>
#include <atomic>

#include "qlcengine_export.h"

/**
 * The spotter's Hold let go of, and their Kill, as they arrive from the
 * device -- on the input plugin's own thread, before anything is queued to
 * the main thread (board Q352/Q353, the second review's item 7): a GUI busy
 * or frozen never keeps a flame or a laser out. InputPatch feeds every
 * input value here; only the two learned controls do anything, and only
 * towards safe (a press of Hold still goes the long way, DeskRecord). The
 * hazards' fire layers read the flags each frame (FaderGate).
 */
class QLC_ENGINE_EXPORT HazardFastPath
{
public:
    static constexpr quint64 kNone = ~quint64(0);
    static quint64 key(quint32 universe, quint32 channel) { return (quint64(universe) << 32) | channel; }

    /* One per show (the second review's N2): its InputOutputMap holds it,
       every Universe of that map points at it, and the show's
       OutputRuleKeeper attaches its flags while it lives. Another Doc (an
       import's scratch, Fixture Remap, the CLI) has its own. */
    std::atomic<quint64> holdKey { kNone };
    std::atomic<quint64> killKey { kNone };

    /** The keeper's flags (attach()); until then and after detach(), the
     *  path does nothing. */
    void attach(std::atomic<bool> *hold, std::atomic<bool> *armed, std::atomic<quint32> *epoch,
                std::atomic<quint32> *letGo = nullptr, std::atomic<quint32> *killGen = nullptr,
                std::atomic<quint32> *killsAsked = nullptr, void (*onKill)(void *) = nullptr,
                void *onKillContext = nullptr, std::atomic<bool> *armedAtKill = nullptr)
    {
        m_armedAtKill = armedAtKill;
        m_killsAsked = killsAsked;
        m_onKill = onKill;
        m_onKillContext = onKillContext;
        m_killGen = killGen;
        m_letGo = letGo;
        m_hold = hold;
        m_armed = armed;
        m_epoch = epoch;
        m_alive.store(true, std::memory_order_release);
    }
    /** Nothing reaches the flags after this returns: a feed in flight on a
     *  plugin's thread is waited for (the quiescence point, N4). */
    void detach();

    /** The Hold is up at the device, though the main thread may not have
     *  heard yet: a press it hears now is older than that let-go, and must
     *  not count (DeskRecord). */
    bool letGoAtDevice() const { return m_upAtDevice.load(std::memory_order_seq_cst); }
    /** The controls changed: what was read is not theirs. */
    void forgetDevice() { m_upAtDevice.store(false, std::memory_order_release); }

    /** One input value, any thread: Hold let go -> not held; Kill pressed
     *  -> not held, not armed, every grant closed. @p atOnce: from the
     *  device's own thread, as it was read (QLCIOPlugin::inputReadAtOnce()).
     *  True when it is one of the two controls. */
    bool feed(quint32 universe, quint32 channel, uchar value, bool atOnce = false)
    {
        bool ours = false;
        /* The handshake with detach() (fourth review R3): this side is
           "users++ then read alive", detach()'s is "alive = false then read
           users" -- a store followed by a load of another variable on each
           side (Dekker's pattern). Acquire/release does not order a store
           before a later load, so each side could miss the other's write: a
           feed reaching freed flags. All four are seq_cst, which does. */
        m_users.fetch_add(1, std::memory_order_seq_cst);
        if (m_alive.load(std::memory_order_seq_cst))
        {
            const quint64 k = key(universe, channel);
            const bool isHold = k == holdKey.load(std::memory_order_relaxed);
            ours = isHold || k == killKey.load(std::memory_order_relaxed);
            // A press by the slow path alone is the newest there is.
            if (isHold && (atOnce || value > 0))
                m_upAtDevice.store(value == 0, std::memory_order_seq_cst);
            if (value == 0 && isHold)
            {
                /* After m_upAtDevice, both seq_cst: a press the main thread
                   is taking right now stores its "held", then looks at
                   that (applyHazardHold()), so one of the two sees the
                   other and the let-go stands. */
                m_hold->store(false, std::memory_order_seq_cst);
                if (m_letGo != nullptr)
                    m_letGo->fetch_add(1, std::memory_order_acq_rel);
            }
            else if (value > 0 && k == killKey.load(std::memory_order_relaxed))
            {
                /* First of all, every gate shut -- the phones' too -- until
                   the main thread has let each go (a Kill asked, not yet done:
                   safety re-reviews R1, F1, F4): whoever sees anything below
                   sees this. */
                if (m_killsAsked != nullptr)
                    m_killsAsked->fetch_add(1, std::memory_order_seq_cst);
                m_hold->store(false, std::memory_order_release);
                // What was armed, for the log the main thread writes (N3).
                if (m_armed->exchange(false, std::memory_order_acq_rel) && m_armedAtKill != nullptr)
                    m_armedAtKill->store(true, std::memory_order_release);
                /* The Kill counted before the epoch moves (safety re-review
                   S2): a grant worked out after it from a step reached
                   before it -- a phone still held then -- grants nothing. */
                if (m_killGen != nullptr)
                    m_killGen->fetch_add(1, std::memory_order_acq_rel);
                if (s_testAfterKillCount != nullptr)
                    s_testAfterKillCount();
                m_epoch->fetch_add(1, std::memory_order_acq_rel);
                /* The keeper finishes it itself (F2): a Kill the slow path
                   drops (a swallowed learn press, an unplug) never leaves
                   everything shut with no word. */
                if (m_onKill != nullptr)
                    m_onKill(m_onKillContext);
            }
        }
        m_users.fetch_sub(1, std::memory_order_seq_cst);
        return ours;
    }

private:
    std::atomic<bool> *m_hold = nullptr;
    std::atomic<bool> *m_armed = nullptr;
    std::atomic<quint32> *m_epoch = nullptr;
    std::atomic<quint32> *m_letGo = nullptr;
    std::atomic<quint32> *m_killGen = nullptr;
    std::atomic<quint32> *m_killsAsked = nullptr;
    void (*m_onKill)(void *) = nullptr;
    void *m_onKillContext = nullptr;
    std::atomic<bool> *m_armedAtKill = nullptr;

public:
    /** Tests only: run on the input thread right after a Kill is counted */
    static inline void (*s_testAfterKillCount)() = nullptr;

private:
    std::atomic<bool> m_upAtDevice { false };
    std::atomic<bool> m_alive { false };
    std::atomic<int> m_users { 0 };
};

#endif
