/*
  Q Light Controller Plus
  shareddimmer.h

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

#ifndef SHAREDDIMMER_H
#define SHAREDDIMMER_H

#include <QVector>
#include <QtGlobal>

#include "qlcchannel.h"

/** @addtogroup engine_functions Functions
 * @{
 */

/**
 * A bar of pixels with one dimmer for all of them, and an effect that is part
 * way over some of its cells (an answer's "mix": a ring running along it).
 *
 * The dimmer comes up for the cells the ring is on, and every other cell
 * would show what it has by it: a cue that keeps the bar dark by its dimmer,
 * with its cells blue, lit up blue from end to end. So what a cell shows is
 * worked out as light, its dimmer times its colour: what the cue has there,
 * as much as the ring leaves of it, and the ring's own. The dimmer only ever
 * goes up, and each cell's colour is that light by the dimmer as it is then.
 *
 * Worked out as a frame is written, where what is under the effect can be
 * read: by GenericFader::write() on stage, by BlindEffects::apply() in Blind.
 */
struct SharedDimmer
{
    struct Cell
    {
        int at = 0;             //!< its channel of the fixture
        float value = 0.0f;     //!< what the effects have for it (0..255) ...
        float depth = 0.0f;     //!< ... this far over what is under them (0..1)
        float ring = 0.0f;      //!< of that, the share with the ring's own level
        float scale = 1.0f;     //!< what is under them is times this first
        bool adds = false;      //!< never under what is there (a sparkle)
    };

    quint32 fixture = 0;
    int universe = 0;
    int first = 0;              //!< where the fixture's first channel is in it
    int at = 0;                 //!< the dimmer's channel of the fixture
    float level = 0.0f;         //!< the ring's own level (0..255)
    float share = 0.0f;         //!< as far over as it is on the most of its cells
    float base = 0.0f;          //!< what another effect has the dimmer at ...
    float baseShare = 0.0f;     //!< ... this far over the cue's
    float scale = 1.0f;         //!< and what another scales the cue's by
    QVector<Cell> cells;

    /** Whether @p ch is light of a colour: more of it is brighter. Not a
     *  dimmer, a wheel, or a filter (cyan, magenta, yellow). */
    static bool isEmitter(const QLCChannel *ch)
    {
        if (ch == nullptr || (ch->group() != QLCChannel::Intensity && ch->group() != QLCChannel::Colour))
            return false;
        switch (ch->colour())
        {
        case QLCChannel::NoColour:
        case QLCChannel::Cyan:
        case QLCChannel::Magenta:
        case QLCChannel::Yellow:
            return false;
        default:
            return true;
        }
    }

    /** Each channel's value to @p put(at, value), from what is under the
     *  effects on it, @p under(at). Nothing while the dimmer is down. */
    template <typename Under, typename Put>
    void lay(const Under &under, const Put &put) const
    {
        const float was = float(under(at)) * scale * (1.0f - baseShare) + base * baseShare;
        const int now = qBound(0, qRound(qMax(was, was + (level - was) * share)), 255);
        if (now <= 0)
            return;
        for (const Cell &c : cells)
        {
            const float there = float(under(c.at)) * c.scale;
            const float own = c.adds ? qMax(c.value, there) : c.value;
            const float light = was * there * (1.0f - c.depth)
                                + own * (level * c.ring + was * (c.depth - c.ring));
            put(c.at, uchar(qBound(0, qRound(light / float(now)), 255)));
        }
        put(at, uchar(now));
    }
};

/** @} */

#endif
