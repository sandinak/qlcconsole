/*
  Q Light Controller Plus
  colourmatch.cpp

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

#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QtMath>

#include "colourmatch.h"
#include "gellibrary.h"
#include "qlcchannel.h"
#include "fixture.h"

ColourMatch::XY ColourMatch::kelvinToXy(double kelvin)
{
    // Kim et al. (2002): the Planckian locus as cubic splines.
    const double t = qBound(1667.0, kelvin, 25000.0);
    const double t2 = t * t, t3 = t2 * t;
    double x;
    if (t <= 4000.0)
        x = -0.2661239e9 / t3 - 0.2343589e6 / t2 + 0.8776956e3 / t + 0.179910;
    else
        x = -3.0258469e9 / t3 + 2.1070379e6 / t2 + 0.2226347e3 / t + 0.240390;
    const double x2 = x * x, x3 = x2 * x;
    double y;
    if (t <= 2222.0)
        y = -1.1063814 * x3 - 1.34811020 * x2 + 2.18555832 * x - 0.20219683;
    else if (t <= 4000.0)
        y = -0.9549476 * x3 - 1.37418593 * x2 + 2.09137015 * x - 0.16748867;
    else
        y = 3.0817580 * x3 - 5.87338670 * x2 + 3.75112997 * x - 0.37001483;
    XY p;
    p.x = x;
    p.y = y;
    return p;
}

int ColourMatch::xyToKelvin(const XY &xy)
{
    if (!xy.isValid() || qFuzzyCompare(xy.y, 0.1858))
        return 0;
    const double n = (xy.x - 0.3320) / (0.1858 - xy.y);
    return qRound(449.0 * n * n * n + 3525.0 * n * n + 6823.3 * n + 5520.33);
}

/* The app draws a head's RGB levels as sRGB (the Rig Overview, the
   swatches), so the red, green and blue emitters ARE the sRGB primaries
   here, at the brightness that makes D65 white at full. The other
   emitters are typical LEDs, at a brightness on the same scale. */
static const ColourMatch::XY kEmitterXy[ColourMatch::EmitterCount] =
{
    { 0.6400, 0.3300 },     // red (sRGB)
    { 0.3000, 0.6000 },     // green (sRGB)
    { 0.1500, 0.0600 },     // blue (sRGB)
    { 0.3220, 0.3320 },     // white: a 6000 K white LED
    { 0.5750, 0.4240 },     // amber, 590 nm
    { 0.4100, 0.5600 },     // lime (phosphor)
    { 0.0700, 0.5000 },     // cyan, 505 nm
    { 0.1600, 0.0150 },     // indigo, 450 nm
};
static const double kEmitterLumens[ColourMatch::EmitterCount] =
{
    0.2126, 0.7152, 0.0722,     // sRGB's own weights: R+G+B at full = 1
    1.00, 0.45, 0.90, 0.30, 0.03
};

ColourMatch::XY ColourMatch::emitterXy(Emitter e)
{
    return (e >= 0 && e < EmitterCount) ? kEmitterXy[e] : XY();
}

double ColourMatch::emitterLumens(Emitter e)
{
    return (e >= 0 && e < EmitterCount) ? kEmitterLumens[e] : 0.0;
}

static double srgbEncode(double c)
{
    c = qBound(0.0, c, 1.0);
    return c <= 0.0031308 ? 12.92 * c : 1.055 * qPow(c, 1.0 / 2.4) - 0.055;
}

static double srgbDecode(double c)
{
    return c <= 0.04045 ? c / 12.92 : qPow((c + 0.055) / 1.055, 2.4);
}

QColor ColourMatch::xyToRgb(const XY &xy)
{
    if (!xy.isValid())
        return QColor();
    const double X = xy.x / xy.y, Y = 1.0, Z = (1.0 - xy.x - xy.y) / xy.y;
    double r =  3.2406 * X - 1.5372 * Y - 0.4986 * Z;
    double g = -0.9689 * X + 1.8758 * Y + 0.0415 * Z;
    double b =  0.0557 * X - 0.2040 * Y + 1.0570 * Z;
    r = qMax(0.0, r);
    g = qMax(0.0, g);
    b = qMax(0.0, b);
    const double m = qMax(r, qMax(g, b));
    if (m <= 0.0)
        return QColor(Qt::black);
    return QColor(qRound(srgbEncode(r / m) * 255.0), qRound(srgbEncode(g / m) * 255.0),
                  qRound(srgbEncode(b / m) * 255.0));
}

ColourMatch::XY ColourMatch::rgbToXy(const QColor &rgb)
{
    XY p;
    if (!rgb.isValid())
        return p;
    const double r = srgbDecode(rgb.redF()), g = srgbDecode(rgb.greenF()), b = srgbDecode(rgb.blueF());
    const double X = 0.4124 * r + 0.3576 * g + 0.1805 * b;
    const double Y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    const double Z = 0.0193 * r + 0.1192 * g + 0.9505 * b;
    const double s = X + Y + Z;
    if (s <= 0.0)
        return p;
    p.x = X / s;
    p.y = Y / s;
    return p;
}

namespace
{
struct Tristim { double X = 0.0, Y = 0.0, Z = 0.0; };

Tristim emitterXyz(int e)
{
    const ColourMatch::XY p = kEmitterXy[e];
    Tristim t;
    t.Y = kEmitterLumens[e];
    t.X = p.x / p.y * t.Y;
    t.Z = (1.0 - p.x - p.y) / p.y * t.Y;
    return t;
}

/* The brightest mix of the emitters in @p idx landing exactly on @p target,
   or an empty vector when none does. A linear programme (maximise Y, two
   equalities, 0 <= level <= 1), solved by trying its vertices: at the
   optimum all but at most two levels are 0 or 1. Eight emitters at most,
   so a few thousand 2x2 solves. */
QVector<double> exactMix(const QVector<int> &idx, const ColourMatch::XY &target)
{
    const int n = idx.size();
    const double kx = target.x / target.y, kz = (1.0 - target.x - target.y) / target.y;
    QVector<double> a(n), c(n), lum(n);
    for (int i = 0; i < n; ++i)
    {
        const Tristim t = emitterXyz(idx.at(i));
        a[i] = t.X - kx * t.Y;      // sum l*a = 0: X/Y matches
        c[i] = t.Z - kz * t.Y;      // sum l*c = 0: Z/Y matches
        lum[i] = t.Y;
    }

    const double eps = 1e-9;
    QVector<double> best;
    double bestY = 1e-6;            // all dark is no match
    auto consider = [&](const QVector<double> &l)
    {
        double sa = 0.0, sc = 0.0, y = 0.0;
        for (int i = 0; i < n; ++i)
        {
            if (l.at(i) < -eps || l.at(i) > 1.0 + eps)
                return;
            sa += l.at(i) * a.at(i);
            sc += l.at(i) * c.at(i);
            y += l.at(i) * lum.at(i);
        }
        const double tol = 1e-6 * qMax(1.0, y);
        if (qAbs(sa) > tol || qAbs(sc) > tol)
            return;
        if (y > bestY + 1e-12)
        {
            bestY = y;
            best = l;
            for (double &v : best)
                v = qBound(0.0, v, 1.0);
        }
    };

    // Every pair (j, k) free, the rest at 0 or 1; and one free; and none.
    const int fixedCombos = 1 << n;
    for (int j = 0; j < n; ++j)
    {
        for (int k = j + 1; k < n; ++k)
        {
            const double det = a.at(j) * c.at(k) - a.at(k) * c.at(j);
            if (qAbs(det) < 1e-14)
                continue;
            for (int mask = 0; mask < fixedCombos; ++mask)
            {
                if ((mask >> j) & 1 || (mask >> k) & 1)
                    continue;       // j, k are free: count them once
                QVector<double> l(n, 0.0);
                double ra = 0.0, rc = 0.0;
                for (int i = 0; i < n; ++i)
                    if ((mask >> i) & 1)
                    {
                        l[i] = 1.0;
                        ra -= a.at(i);
                        rc -= c.at(i);
                    }
                l[j] = (ra * c.at(k) - a.at(k) * rc) / det;
                l[k] = (a.at(j) * rc - ra * c.at(j)) / det;
                consider(l);
            }
        }
    }
    for (int j = 0; j < n; ++j)
    {
        for (int mask = 0; mask < fixedCombos; ++mask)
        {
            if ((mask >> j) & 1)
                continue;
            QVector<double> l(n, 0.0);
            double ra = 0.0, rc = 0.0;
            for (int i = 0; i < n; ++i)
                if ((mask >> i) & 1)
                {
                    l[i] = 1.0;
                    ra -= a.at(i);
                    rc -= c.at(i);
                }
            if (qAbs(a.at(j)) > 1e-14)
                l[j] = ra / a.at(j);
            else if (qAbs(c.at(j)) > 1e-14)
                l[j] = rc / c.at(j);
            consider(l);
        }
    }
    return best;
}

QMutex s_cacheMutex;
QHash<QString, QVector<double> > s_cache;
} // namespace

QVector<double> ColourMatch::solve(unsigned have, const XY &target)
{
    QVector<double> out(EmitterCount, 0.0);
    if (have == 0 || !target.isValid())
        return out;

    const QString key = QStringLiteral("%1:%2:%3").arg(have).arg(target.x, 0, 'f', 5).arg(target.y, 0, 'f', 5);
    {
        QMutexLocker lock(&s_cacheMutex);
        auto it = s_cache.constFind(key);
        if (it != s_cache.constEnd())
            return it.value();
    }

    QVector<int> idx;
    for (int e = 0; e < EmitterCount; ++e)
        if (have & (1u << e))
            idx << e;

    QVector<double> l = exactMix(idx, target);
    if (l.isEmpty())
    {
        /* Outside what these emitters make: move toward their own white
           (everything at full) until it is inside, keeping the hue. */
        Tristim w;
        for (int e : idx)
        {
            const Tristim t = emitterXyz(e);
            w.X += t.X;
            w.Y += t.Y;
            w.Z += t.Z;
        }
        const double s = w.X + w.Y + w.Z;
        XY white;
        white.x = w.X / s;
        white.y = w.Y / s;
        double lo = 0.0, hi = 1.0;      // share of white: hi works
        QVector<double> found = exactMix(idx, white);
        for (int step = 0; step < 18; ++step)
        {
            const double mid = (lo + hi) / 2.0;
            XY p;
            p.x = target.x + (white.x - target.x) * mid;
            p.y = target.y + (white.y - target.y) * mid;
            const QVector<double> m = exactMix(idx, p);
            if (m.isEmpty())
                lo = mid;
            else
            {
                hi = mid;
                found = m;
            }
        }
        l = found;
    }
    for (int i = 0; i < idx.size() && i < l.size(); ++i)
        out[idx.at(i)] = l.at(i);

    QMutexLocker lock(&s_cacheMutex);
    if (s_cache.size() > 4096)
        s_cache.clear();
    s_cache.insert(key, out);
    return out;
}

unsigned ColourMatch::emitterMask(const Fixture *fixture, int head)
{
    if (fixture == nullptr)
        return 0;
    unsigned mask = 0;
    if (!fixture->rgbChannelSets(head).isEmpty())
        mask |= (1u << Red) | (1u << Green) | (1u << Blue);
    auto has = [&](int colour) {
        return fixture->channelNumber(colour, QLCChannel::MSB, head) != QLCChannel::invalid();
    };
    if (has(QLCChannel::White))
        mask |= 1u << White;
    if (has(QLCChannel::Amber))
        mask |= 1u << Amber;
    if (has(QLCChannel::Lime))
        mask |= 1u << Lime;
    if (has(QLCChannel::Indigo))
        mask |= 1u << Indigo;
    if (has(QLCChannel::Cyan) && fixture->cmyChannels(head).size() != 3)
        mask |= 1u << Cyan;
    return mask;
}

ColourMatch::HeadColour ColourMatch::headColour(const Fixture *fixture, int head, const QColor &rgb,
                                                const QColor &wauv, const XY &source)
{
    HeadColour out;
    out.r = rgb.red();
    out.g = rgb.green();
    out.b = rgb.blue();
    if (fixture == nullptr)
        return out;
    auto has = [&](int colour) {
        return fixture->channelNumber(colour, QLCChannel::MSB, head) != QLCChannel::invalid();
    };
    const bool white = has(QLCChannel::White), amber = has(QLCChannel::Amber), uv = has(QLCChannel::UV);
    const bool mixes = !fixture->rgbChannelSets(head).isEmpty();

    if (source.isValid())
    {
        const unsigned mask = emitterMask(fixture, head)
            & ((1u << Red) | (1u << Green) | (1u << Blue) | (1u << White) | (1u << Amber));
        if (qPopulationCount(mask) >= 2)
        {
            const QVector<double> levels = solve(mask, source);
            auto level = [&levels](Emitter e) { return qRound(qBound(0.0, levels.value(e), 1.0) * 255.0); };
            if (mixes)
            {
                out.r = level(Red);
                out.g = level(Green);
                out.b = level(Blue);
            }
            if (white)
                out.w = level(White);
            if (amber)
                out.a = level(Amber);
            if (uv)
                out.uv = 0;
            return out;
        }
    }

    const int shared = qMin(rgb.red(), qMin(rgb.green(), rgb.blue()));
    const int own = wauv.isValid() ? wauv.red() : shared;
    const bool filters = fixture->cmyChannels(head).size() == 3;
    if (white)
    {
        // White only (a pixel box's white pixels): the white in the colour.
        out.w = mixes || filters ? own : qMax(own, shared);
        if (mixes)
        {
            // What the white emits comes out of the three, not on top of them.
            out.r = qMax(0, out.r - own);
            out.g = qMax(0, out.g - own);
            out.b = qMax(0, out.b - own);
        }
    }
    else if (filters)
    {
        // A white of the white LED alone is this head's filters out.
        out.r = qMax(out.r, own);
        out.g = qMax(out.g, own);
        out.b = qMax(out.b, own);
    }
    if (amber)
        out.a = wauv.isValid() ? wauv.green() : 0;
    if (uv)
        out.uv = wauv.isValid() ? wauv.blue() : 0;
    return out;
}

bool ColourMatch::isKelvin(const QString &text, double *kelvin)
{
    static const QRegularExpression re(QStringLiteral("^\\s*(\\d{4,5})\\s*[kK]\\s*$"));
    const QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch())
        return false;
    const double k = m.captured(1).toDouble();
    if (k < 1667.0 || k > 25000.0)
        return false;
    if (kelvin != nullptr)
        *kelvin = k;
    return true;
}

ColourMatch::XY ColourMatch::parseSource(const QString &text, QString *canonical, QString *label)
{
    double k = 0.0;
    if (isKelvin(text, &k))
    {
        if (canonical != nullptr)
            *canonical = QStringLiteral("%1K").arg(qRound(k));
        if (label != nullptr)
            *label = QStringLiteral("%1 K").arg(qRound(k));
        return kelvinToXy(k);
    }
    const GelLibrary::Gel g = GelLibrary::find(text);
    if (!g.isValid())
        return XY();
    if (canonical != nullptr)
        *canonical = g.code;
    if (label != nullptr)
        *label = g.label();
    XY p;
    p.x = g.x;
    p.y = g.y;
    return p;
}
