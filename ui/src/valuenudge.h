/*
  Q Light Controller Plus
  valuenudge.h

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

#ifndef VALUENUDGE_H
#define VALUENUDGE_H

#include <QColor>

#include "qlcui_export.h"

/** @addtogroup ui UI
 * @{
 */

/**
 * The value popover's relative steps (B, docs/design/CUE_AT_A_GLANCE.md):
 * what a designer says at a tech -- "a touch warmer", "a bit paler", "down
 * five" -- as fixed steps on an absolute value. Each press gives a new
 * absolute colour or level, written as a one-off the way Colour… and
 * Level… write theirs: nothing here is a relative layer (STRATEGY's
 * not-built list holds).
 */
namespace ValueNudge
{
    /** How far one Warmer / Cooler press moves, in kelvin: a step along the
     *  black-body line, as an eighth of a colour-temperature gel. */
    constexpr int kKelvinStep = 300;
    /** One Paler / Deeper press: saturation, in percent of full. */
    constexpr int kSaturationStep = 10;
    /** One level press, in percent (Shift: kFineLevelStep). */
    constexpr int kLevelStep = 5;
    constexpr int kFineLevelStep = 1;

    /** The colour of a black body at @a kelvin (1000..40000), as RGB with
     *  its brightest channel at 255. */
    QLC_UI_EXPORT QColor kelvinToRgb(double kelvin);

    /** @a colour seen through @a steps warming filters (negative: cooling),
     *  each the shift of daylight (6500 K) by kKelvinStep: its hue moves
     *  toward amber (or blue), its brightest channel kept. */
    QLC_UI_EXPORT QColor warmer(const QColor &colour, int steps = 1);
    QLC_UI_EXPORT QColor cooler(const QColor &colour, int steps = 1);
    /** Saturation down (paler) or up (deeper) by kSaturationStep per step,
     *  hue and brightness kept. */
    QLC_UI_EXPORT QColor paler(const QColor &colour, int steps = 1);
    QLC_UI_EXPORT QColor deeper(const QColor &colour, int steps = 1);
    /** A level in percent moved by @a delta, held to 0..100. */
    QLC_UI_EXPORT int level(int percent, int delta);
}

/** @} */

#endif
