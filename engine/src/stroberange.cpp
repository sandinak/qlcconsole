/*
  Q Light Controller Plus
  stroberange.cpp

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

#include "stroberange.h"

#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "qlcpalette.h"

uchar StrobeRange::valueFor(double hz) const
{
    const double at = hzFast > hzSlow ? qBound(0.0, (hz - hzSlow) / (hzFast - hzSlow), 1.0) : 0.0;
    return uchar(qRound(double(slow) + (double(fast) - double(slow)) * at));
}

/* The range of @p cap as a strobe speed: false when it isn't one. */
static bool speedOf(QLCCapability *cap, StrobeRange &r)
{
    if (QLCPalette::capabilityShutterIntent(cap) != QLCPalette::ShutterIntentStrobe)
        return false;
    r.slow = cap->min();
    r.fast = cap->max();
    switch (cap->preset())
    {
        case QLCCapability::StrobeSlowToFast:
            return true;
        case QLCCapability::StrobeFastToSlow:
            std::swap(r.slow, r.fast);
            return true;
        case QLCCapability::StrobeFreqRange:
        {
            const double lo = cap->resource(0).toDouble(), hi = cap->resource(1).toDouble();
            if (lo <= 0.0 && hi <= 0.0)
                return true;                // no numbers in it: as slow to fast
            r.hzSlow = qMin(lo, hi);
            r.hzFast = qMax(lo, hi);
            if (lo > hi)
                std::swap(r.slow, r.fast);
            return true;
        }
        case QLCCapability::StrobeFrequency:
        {
            const double hz = cap->resource(0).toDouble();
            if (hz <= 0.0)
                return false;
            r.hzSlow = r.hzFast = hz;
            r.slow = r.fast = cap->middle();
            return true;
        }
        case QLCCapability::Custom:
        {
            // Never tagged: its name says which way it runs, or it isn't used.
            const QString n = cap->name().toLower();
            for (const char *other : { "random", "sound", "music", "audio", "pulse", "sync", "lightning" })
                if (n.contains(QLatin1String(other)))
                    return false;
            const qsizetype s = n.indexOf(QLatin1String("slow")), f = n.indexOf(QLatin1String("fast"));
            if (s < 0 || f < 0)
                return false;
            if (f < s)
                std::swap(r.slow, r.fast);
            return true;
        }
        default:
            return false;                   // random, pulse
    }
}

QVector<StrobeRange> StrobeRange::ofMode(const QLCFixtureMode *mode)
{
    QVector<StrobeRange> out;
    if (mode == nullptr)
        return out;
    const QList<QLCChannel *> channels = mode->channels().toList();
    for (int c = 0; c < channels.size(); ++c)
    {
        const QLCChannel *ch = channels.at(c);
        if (ch == nullptr || ch->group() != QLCChannel::Shutter || ch->controlByte() != QLCChannel::MSB)
            continue;
        StrobeRange r;
        r.channel = quint32(c);
        r.steady = uchar(QLCPalette::shutterOpenValue(ch, ch->defaultValue()));
        // A plain strobe channel: 0 is the light on, the rest strobes.
        if (ch->preset() == QLCChannel::ShutterStrobeSlowFast || ch->preset() == QLCChannel::ShutterStrobeFastSlow)
        {
            r.slow = 1;
            r.fast = 255;
            if (ch->preset() == QLCChannel::ShutterStrobeFastSlow)
                std::swap(r.slow, r.fast);
            out << r;
            continue;
        }
        // No value that stops it: not ours to start.
        if (QLCPalette::channelShutterIntent(ch, r.steady) == QLCPalette::ShutterIntentStrobe
            || QLCPalette::channelShutterIntent(ch, r.steady) == QLCPalette::ShutterIntentClosed)
            continue;
        for (QLCCapability *cap : ch->capabilities())
        {
            StrobeRange one = r;
            if (speedOf(cap, one))
            {
                out << one;
                break;
            }
        }
    }
    return out;
}
