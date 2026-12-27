/*
  Q Light Controller Plus
  valuenudge.cpp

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

#include <QtMath>

#include "valuenudge.h"

namespace ValueNudge
{

QColor kelvinToRgb(double kelvin)
{
    /* Tanner Helland's fit of the CIE 1964 black-body colours: good to a
       few percent from 1000 K to 40000 K, which is all a step needs. */
    const double t = qBound(1000.0, kelvin, 40000.0) / 100.0;
    double r, g, b;
    if (t <= 66)
    {
        r = 255;
        g = 99.4708025861 * qLn(t) - 161.1195681661;
    }
    else
    {
        r = 329.698727446 * qPow(t - 60, -0.1332047592);
        g = 288.1221695283 * qPow(t - 60, -0.0755148492);
    }
    if (t >= 66)
        b = 255;
    else if (t <= 19)
        b = 0;
    else
        b = 138.5177312231 * qLn(t - 10) - 305.0447927307;
    auto clamp = [](double v) { return qBound(0, int(qRound(v)), 255); };
    return QColor(clamp(r), clamp(g), clamp(b));
}

namespace
{
QColor filtered(const QColor &colour, int steps)
{
    if (steps == 0 || !colour.isValid())
        return colour;
    /* The filter a step is: daylight moved by kKelvinStep, over daylight,
       channel by channel -- a gel. Stacked for several steps. Cooler is
       the same gel the other way (its inverse), so Warmer then Cooler
       comes back to where it was. */
    const int shift = qAbs(steps) * kKelvinStep;
    const QColor from = kelvinToRgb(steps > 0 ? 6500 : 6500 - shift);
    const QColor to = kelvinToRgb(steps > 0 ? 6500 - shift : 6500);
    double r = colour.redF() * (to.redF() / qMax(1e-6, from.redF()));
    double g = colour.greenF() * (to.greenF() / qMax(1e-6, from.greenF()));
    double b = colour.blueF() * (to.blueF() / qMax(1e-6, from.blueF()));
    // A white or a pure blue warmed must still move: start from a trace of each.
    const double floor = 0.02;
    if (steps > 0)
    {
        r = qMax(r, floor);
        g = qMax(g, floor);
    }
    else
        b = qMax(b, floor);
    // The brightest channel kept where it was: a filter that doesn't dim.
    const double peakWas = qMax(colour.redF(), qMax(colour.greenF(), colour.blueF()));
    const double peak = qMax(r, qMax(g, b));
    const double k = peak > 0 ? peakWas / peak : 0;
    return QColor::fromRgbF(float(qBound(0.0, r * k, 1.0)), float(qBound(0.0, g * k, 1.0)),
                            float(qBound(0.0, b * k, 1.0)));
}

QColor saturated(const QColor &colour, int steps)
{
    if (steps == 0 || !colour.isValid())
        return colour;
    float h, s, v, a;
    colour.toHsv().getHsvF(&h, &s, &v, &a);
    s = qBound(0.0f, s + steps * kSaturationStep / 100.0f, 1.0f);
    if (h < 0)          // a grey has no hue: deeper has nothing to deepen
        h = 0;
    return QColor::fromHsvF(h, s, v, a).toRgb();
}
} // namespace

QColor warmer(const QColor &colour, int steps)
{
    return filtered(colour, steps);
}

QColor cooler(const QColor &colour, int steps)
{
    return filtered(colour, -steps);
}

QColor paler(const QColor &colour, int steps)
{
    return saturated(colour, -steps);
}

QColor deeper(const QColor &colour, int steps)
{
    return saturated(colour, steps);
}

int level(int percent, int delta)
{
    return qBound(0, percent + delta, 100);
}

} // namespace ValueNudge
