/*
  Q Light Controller Plus
  grandmasterpickup.h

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

#ifndef GRANDMASTERPICKUP_H
#define GRANDMASTERPICKUP_H

#include <QtGlobal>

/** @addtogroup engine Engine
 * @{
 */

/**
 * The Grand Master fader's pick-up after a load, a replug or a wake (board
 * Q316, amending Q313; docs/design/CONTROL_SURFACES_EVAL.md risk 7). A
 * fader parked at 0 while the show sits at 100 % must not black the stage
 * out on the first brush, and a device that dumps where its controls are
 * when it comes back must not move the master at all:
 *
 *  1. For DumpMs after rearm() every value is ignored: a device's state
 *     dump, not a hand on the fader.
 *  2. Then a pull to 0 always applies at once (the GM is a safety: down
 *     is never held back).
 *  3. Otherwise, after rearm() the fader waits until it is at the master
 *     (within Threshold) or passes through it; then it follows.
 *  4. Not rearmed: it follows at once, as the GM always did.
 *  5. A touch strip jumps to the finger (the APC64's): each touch calls
 *     touchBegan(), and the strip then waits as in 3 but counting only
 *     within TouchWindow, and a jump to 0 is held back too: a brush at the
 *     bottom must not black the stage out. Once taken the finger follows
 *     everywhere, 0 included, until the next touch.
 *  6. A board with a touch sensor whose motor was sent the master: the
 *     first hand value within MotorWindow of it picks up (motorAt()).
 *
 * Times are the caller's clock in ms (DeskRecord's), so a test can step
 * them. Header only, no signals: the owner says what waiting means.
 */
class GrandMasterPickup
{
public:
    /** Values in this long after rearm() are a device's dump. */
    static constexpr qint64 DumpMs = 500;
    /** +/- on the 0..255 scale that counts as at the master. */
    static constexpr int Threshold = 4;

    /** A load, a replug or a wake at @p now: wait to pick up again. */
    void rearm(qint64 now)
    {
        m_motorAt = -1;
        m_rearmedAt = now;
        m_waiting = true;
        m_last = -1;
        m_threshold = Threshold;
        m_zeroFree = true;
    }

    /** A fader just learned for the master, last at @p last (0..255): it
     *  waits to pick up as after a load, with no dump window (what follows
     *  is a hand on it, and the hint says at once where to bring it). */
    void rearmFromHand(int last)
    {
        m_motorAt = -1;
        m_rearmedAt = -1;
        m_waiting = true;
        m_last = last;
        m_threshold = Threshold;
        m_zeroFree = true;
    }

    /** +/- on the 0..255 scale (10 %) within which a hand's first value
     *  after motorAt() counts as starting from where the motor put it. A
     *  hand on a fader parked at the master moves it a few per cent in the
     *  frame before its first value is read (a fast push: about a full
     *  travel in half a second, 4 % a 20 ms frame); 10 % leaves room for a
     *  quick hand and a busy frame, and is far short of the jump the pick-up
     *  is there to stop (a fader parked at 0 under a full master). The same
     *  window as a touch strip's touch (TouchWindow). */
    static constexpr int MotorWindow = 26;

    /** A board with a touch sensor whose motor fader was sent to the master
     *  (@p at, 0..255) on a load, a replug, a wake or a hand letting go. The
     *  board reports only what a hand does, never that the motor arrived
     *  (the FaderPort 2): a move away from the master was refused until the
     *  fader came back through it (the bench, build 5368: "the GM doesn't
     *  pick up the change till I move it again"). The next hand value is
     *  taken if it is within MotorWindow of the master -- the motor got
     *  there and the hand started from it. A value further off says it did
     *  not (a board that ignored the message, a closed line, a hand holding
     *  it elsewhere): the fader waits as ever. Nothing is taken until a
     *  hand speaks; the dump window still holds. */
    void motorAt(int at)
    {
        if (m_waiting)
            m_motorAt = at;
    }

    /** +/- on the 0..255 scale a touch strip's touch counts within (10 %). */
    static constexpr int TouchWindow = 26;

    /** A finger came down on a touch strip: the strip speaks where the
     *  finger is, not where the master is. Pick up again, near the master
     *  only, and no free pull to 0 until it has. */
    void touchBegan()
    {
        m_motorAt = -1;
        m_rearmedAt = -1;
        m_waiting = true;
        m_last = -1;
        m_threshold = TouchWindow;
        m_zeroFree = false;
    }

    /** Whether @p value, arriving at @p now while the master is at
     *  @p current (both 0..255), moves the master. */
    bool accept(int value, int current, qint64 now)
    {
        if (m_rearmedAt >= 0 && now - m_rearmedAt < DumpMs)
            return false;                       // the device's dump
        const int last = m_last;
        m_last = value;
        const int motorAt = m_motorAt;
        m_motorAt = -1;                         // the first hand value only
        if (value == 0 && m_zeroFree)
        {
            m_waiting = false;                  // down to 0: always, at once
            return true;
        }
        if (m_waiting && motorAt >= 0 && absDiff(motorAt - current) <= Threshold
            && absDiff(value - current) <= MotorWindow)
        {
            m_waiting = false;                  // from where the motor put it
            m_threshold = Threshold;
            m_zeroFree = true;
            return true;
        }
        if (!m_waiting)
            return true;
        const bool at = absDiff(value - current) <= m_threshold;
        const bool through = last >= 0 && ((last < current && value > current)
                                           || (last > current && value < current));
        if (at || through)
        {
            m_waiting = false;
            m_threshold = Threshold;            // taken: a touch strip's window ends
            m_zeroFree = true;
        }
        return !m_waiting;
    }

    /** It waits: the fader spoke after the dump and is not at the master. */
    bool waiting() const { return m_waiting; }
    /** Where the fader last said it was (-1: not since rearm()). */
    int last() const { return m_last; }
    /** Which way to move the fader to pick up: +1 up, -1 down, 0 none. */
    int direction(int current) const
    {
        if (!m_waiting || m_last < 0)
            return 0;
        return m_last < current ? 1 : -1;
    }

private:
    static int absDiff(int a) { return a < 0 ? -a : a; }
    qint64 m_rearmedAt = -1;
    int m_threshold = Threshold;
    bool m_zeroFree = true;
    bool m_waiting = false;
    int m_last = -1;
    int m_motorAt = -1;
};

/** @} */

#endif
