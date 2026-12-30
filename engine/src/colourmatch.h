/*
  Q Light Controller Plus
  colourmatch.h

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

#ifndef COLOURMATCH_H
#define COLOURMATCH_H

#include <QColor>
#include <QString>
#include <QVector>
#include "qlcengine_export.h"

class Fixture;

/** @addtogroup engine Engine
 * @{
 */

/**
 * Colour by chromaticity: a gel or a colour temperature as a CIE 1931 x, y
 * point, and the emitter levels that make that point on one head.
 *
 * Fixture definitions say which emitters a head has (red, green, blue,
 * white, amber, lime, cyan, indigo) but not their exact colour, so each
 * emitter kind has a typical LED's chromaticity and share of the light.
 * A match is the brightest mix of the head's own emitters that lands on
 * the point; a point outside what they can make moves toward their white
 * until it is inside. This is how a desk's gel picker works without
 * per-fixture calibration.
 */
class QLC_ENGINE_EXPORT ColourMatch
{
public:
    struct XY
    {
        double x = 0.0;
        double y = 0.0;
        bool isValid() const { return x > 0.0 && y > 0.0; }
    };

    /** The emitter kinds a match can use, in the order levels are returned. */
    enum Emitter { Red = 0, Green, Blue, White, Amber, Lime, Cyan, Indigo, EmitterCount };

    /** The point on the black-body line at @p kelvin (1667..25000; clamped),
     *  the colour a white of that temperature is. */
    static XY kelvinToXy(double kelvin);

    /** The temperature whose black-body point is nearest @p xy
     *  (McCamy), for showing "about 3200 K". */
    static int xyToKelvin(const XY &xy);

    /** The display colour of @p xy: sRGB, as bright as it can be (its
     *  largest component 255). Out-of-gamut points are clipped. */
    static QColor xyToRgb(const XY &xy);

    /** The chromaticity of an sRGB colour (black: invalid). */
    static XY rgbToXy(const QColor &rgb);

    /** The typical chromaticity and full-on brightness (relative) of an
     *  emitter kind. */
    static XY emitterXy(Emitter e);
    static double emitterLumens(Emitter e);

    /** Levels 0..1 for each emitter in @p have (a mask, bit per Emitter)
     *  that make @p target as bright as possible; EmitterCount entries,
     *  0 for the ones the head hasn't. All zero when @p have is empty. */
    static QVector<double> solve(unsigned have, const XY &target);

    /** The emitter mask of @p fixture's @p head: its first RGB set,
     *  white, amber, lime, indigo and (only with no CMY) cyan. */
    static unsigned emitterMask(const Fixture *fixture, int head);

    /** What one head shows of a Colour palette, as an effect answers for it:
     *  red, green and blue, and white, amber and UV where it has those
     *  emitters (-1: it hasn't). */
    struct HeadColour
    {
        int r = 0, g = 0, b = 0;
        int w = -1, a = -1, uv = -1;
    };
    /** @p rgb, @p wauv (invalid: white made of what the three share) and
     *  @p source (a gel or a temperature, invalid for none) on @p fixture's
     *  @p head: the levels QLCPalette::valuesFromFixtures() gives the same
     *  palette as a layer's Colour. A gel uses the emitters an answer can
     *  name, not lime, indigo or cyan. */
    static HeadColour headColour(const Fixture *fixture, int head, const QColor &rgb,
                                 const QColor &wauv, const XY &source);

    /**
     * A colour source a person types or picks: a gel code ("L201",
     * "R80", "G480", "E201", also "Lee 201", "Rosco 80", "GAM 480") or a
     * temperature ("3200K", "3200 K"). Returns its x, y, or invalid.
     * @p label gets a short name ("L201 Full C.T. Blue", "3200 K").
     */
    static XY parseSource(const QString &text, QString *canonical = nullptr, QString *label = nullptr);

    /** Whether @p text reads as a temperature ("3200K"). */
    static bool isKelvin(const QString &text, double *kelvin = nullptr);
};

/** @} */

#endif
