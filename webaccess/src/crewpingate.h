/*
  Q Light Controller Plus - qlcconsole
  crewpingate.h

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

#ifndef CREWPINGATE_H
#define CREWPINGATE_H

#include <QHash>
#include <QList>
#include <QString>
#include <QtGlobal>
#include <functional>

/**
 * Wrong PINs from the crew network (Show Settings ▸ Crew ▸ Phones' network):
 * a count of its own, never the console's (WebAccessRun) nor the show
 * network's crew pages' (WebAccessCrew), so the crew network can neither
 * lock those out nor add its guesses to theirs.
 *
 * - A phone (by its IPv4 address) gets kTries wrong, then waits kLockoutMs,
 *   doubling with each lockout (up to kMaxLockoutMs).
 * - The whole crew network locks too -- new phones wait kLockoutMs, doubling
 *   likewise -- after kTries wrong within kWindowMs (a burst), or more than
 *   kTotalTries wrong within kTotalWindowMs (slow guessing from many
 *   addresses): never more guesses than the Run page allows (WebAccessRun:
 *   5, then 30 s), and the rate falls the longer it goes on. attempt() says
 *   when it trips, for the operator's alert.
 * - A phone known to be the crew's -- paired by its card (the station's or
 *   spotter's token, never its address) and has given the right PIN within
 *   kKnownMs (a show's length: a card is a secret, so it may outlast the
 *   ten quiet minutes the counts get) -- is still heard while the network waits: one device cannot
 *   keep every spotter out. Its wrong tries still count for the network.
 *   A phone already unlocked never asks.
 * - A right PIN clears its own phone's count only; counts and lockout levels
 *   lapse after kForgetMs quiet, and their entries go.
 * Times are passed in (steady ms), so a test needs no clock.
 */
class CrewPinGate
{
public:
    enum Answer { Ok, Bad, Locked };
    enum
    {
        kTries = 5,
        kLockoutMs = 30000,
        kMaxLockoutMs = 16 * 60000,
        kWindowMs = 60000,
        kTotalTries = 20,
        kTotalWindowMs = 10 * 60000,
        kForgetMs = 10 * 60000,
        kKnownMs = 4 * 3600 * 1000
    };

    /** A PIN from @p peer at @p now: @p verify runs only when it may be
     *  tried. @p pairing is the page's card (empty: not paired), the only
     *  thing that makes a phone known. @p tripped (may be null) is set when
     *  this wrong one locked the whole crew network. */
    Answer attempt(quint32 peer, const QString &pairing, qint64 now, const std::function<bool()> &verify,
                   bool *tripped = nullptr)
    {
        if (tripped != nullptr)
            *tripped = false;
        forget(now);
        Peer &p = m_peers[peer];
        p.lastAt = now;
        const bool known = !pairing.isEmpty() && m_knownGood.contains(pairing);
        if (now < p.lockedUntil)
            return Locked;
        if (now < m_netLockedUntil && !known)
            return Locked;
        if (verify())
        {
            p.failures = 0;
            if (!pairing.isEmpty())
                m_knownGood.insert(pairing, now);
            return Ok;
        }
        if (++p.failures >= kTries)
        {
            p.failures = 0;
            p.lockedUntil = now + lockout(p.level++);
            p.lastLockEnd = p.lockedUntil;
        }
        m_netFailures << now;
        m_netTotal << now;
        if (m_netFailures.count() >= kTries || m_netTotal.count() > kTotalTries)
        {
            m_netFailures.clear();
            m_netTotal.clear();
            m_netLockedUntil = qMax(m_netLockedUntil, now + lockout(m_netLevel++));
            m_netLastLockEnd = m_netLockedUntil;
            if (tripped != nullptr)
                *tripped = true;
        }
        return now < p.lockedUntil || (now < m_netLockedUntil && !known) ? Locked : Bad;
    }

    /** When the crew network's lockout ends (steady ms); 0 or past: none */
    qint64 networkLockedUntil() const { return m_netLockedUntil; }
    /** How long the lockout at @p level lasts */
    static qint64 lockout(int level)
    {
        return qMin<qint64>(qint64(kLockoutMs) << qMin(level, 10), qint64(kMaxLockoutMs));
    }
    /** Phones counted now (tests: entries lapse) */
    int peerCount() const { return int(m_peers.size()); }
    /** Cards known to be the crew's now (tests) */
    int knownCount() const { return int(m_knownGood.size()); }

private:
    struct Peer
    {
        int failures = 0;
        int level = 0;
        qint64 lockedUntil = 0;
        qint64 lastLockEnd = 0;
        qint64 lastAt = 0;
    };

    void forget(qint64 now)
    {
        // The network's wrong ones lapse after their windows; its level after a quiet spell.
        while (!m_netFailures.isEmpty() && now - m_netFailures.first() >= kWindowMs)
            m_netFailures.removeFirst();
        while (!m_netTotal.isEmpty() && now - m_netTotal.first() >= kTotalWindowMs)
            m_netTotal.removeFirst();
        if (m_netLevel > 0 && now >= m_netLockedUntil && now - m_netLastLockEnd >= kForgetMs)
            m_netLevel = 0;
        for (auto it = m_peers.begin(); it != m_peers.end();)
        {
            Peer &p = it.value();
            if (now >= p.lockedUntil && now - p.lastAt >= kForgetMs && now - p.lastLockEnd >= kForgetMs)
                it = m_peers.erase(it);
            else
                ++it;
        }
        for (auto it = m_knownGood.begin(); it != m_knownGood.end();)
        {
            if (now - it.value() >= kKnownMs)
                it = m_knownGood.erase(it);
            else
                ++it;
        }
    }

    QHash<quint32, Peer> m_peers;
    /** Cards (pairings) that gave the right PIN -> when */
    QHash<QString, qint64> m_knownGood;
    QList<qint64> m_netFailures;    ///< wrong ones within kWindowMs
    QList<qint64> m_netTotal;       ///< wrong ones within kTotalWindowMs
    qint64 m_netLockedUntil = 0;
    qint64 m_netLastLockEnd = 0;
    int m_netLevel = 0;
};

#endif
