/*
  Q Light Controller Plus
  stroberange.h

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

#ifndef STROBERANGE_H
#define STROBERANGE_H

#include <QVector>

#include "qlcengine_export.h"

class QLCChannel;
class QLCFixtureMode;

/** @addtogroup engine_effects Effects
 * @{
 */

/**
 * A light's own strobe, as its definition describes it: the values that
 * strobe it, slowest to fastest, and the one that stops it.
 *
 * Whether a range strobes is QLCPalette::capabilityShutterIntent()'s to say;
 * this adds which way it runs and how fast. A definition that gives no rate
 * ("slow to fast") is taken as DefaultSlow to DefaultFast flashes a second.
 * Random, sound and pulse ranges are not a speed and don't count, nor does a
 * strobe that sits on a dimmer channel: strobing there means full level, so
 * such a light is flashed by level instead.
 */
class QLC_ENGINE_EXPORT StrobeRange
{
public:
    static constexpr double DefaultSlow = 1.0;
    static constexpr double DefaultFast = 20.0;

    quint32 channel = 0;        //!< fixture-relative
    uchar slow = 0, fast = 0;   //!< the DMX values at each end (slow > fast: it runs backwards)
    double hzSlow = DefaultSlow, hzFast = DefaultFast;
    uchar steady = 0;           //!< light on, not strobing

    /** The value for @p hz flashes a second, or the nearest end. */
    uchar valueFor(double hz) const;

    /** Every strobe channel of @p mode; empty when it has none. */
    static QVector<StrobeRange> ofMode(const QLCFixtureMode *mode);
};

/** @} */

#endif
