/*
  Q Light Controller Plus - qlcconsole
  surfacelamps.cpp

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

#include <climits>

#include "surfacelamps.h"

#include "doc.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "qlcinputchannel.h"
#include "qlcinputprofile.h"
#include "surfacelayout.h"

namespace
{
/* The MIDI plugin halves what it is sent: a 7-bit velocity goes out doubled. */
uchar wireOf(int velocity)
{
    if (velocity <= 0)
        return 0;
    return velocity >= 127 ? UCHAR_MAX : uchar(velocity * 2);
}

bool isRgb(const SurfaceLayout &layout, quint32 channel)
{
    const int i = layout.isValid() ? layout.indexOf(channel) : -1;
    return i >= 0 && layout.controls().at(i).lamp == SurfaceLayout::Rgb;
}

quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}
}

/*****************************************************************************
 * SurfaceLamps
 *****************************************************************************/

int SurfaceLamps::hueIndex(Hue hue, bool dim)
{
    /* The 128-colour table of the APCs and the Launchpads: each hue's full
       entry, and two on, its dim one (21 green, 23 dim green). White's dim
       entry is the grey below it. */
    switch (hue)
    {
        case Go:      return dim ? 23 : 21;
        case Back:    return dim ? 11 : 9;
        case Stop:    return dim ? 7 : 5;
        case Shift:   return dim ? 1 : 3;
        case Neutral: break;
    }
    return dim ? 47 : 45;
}

SurfaceLamps::Wire SurfaceLamps::wire(const SurfaceLayout &layout, quint32 channel, State state, Hue hue)
{
    Wire w;
    if (state == Dark)
        return w;
    const SurfaceLayout::LampLevels lv = layout.isValid() ? layout.lampLevels(channel) : SurfaceLayout::LampLevels();
    if (!lv.given)
    {
        // The app's levels before the lamp rule: dim 15, lit 127 (as velocities).
        w.value = state == Live ? 30 : UCHAR_MAX;
        return w;
    }
    if (isRgb(layout, channel))
    {
        // Velocity is the colour; the channel the brightness (or, the APC40 mkII, a dim colour).
        const bool dimLive = state == Live;
        w.value = wireOf(hueIndex(hue, dimLive && lv.dimColour));
        w.midiChannel = dimLive && !lv.dimColour ? lv.liveChannel : lv.engagedChannel;
        return w;
    }
    switch (state)
    {
        case Live:
            w.value = wireOf(lv.live);
            w.midiChannel = lv.liveChannel;
            break;
        case Engaged:
            w.value = wireOf(lv.engaged);
            w.midiChannel = lv.engagedChannel;
            break;
        case On:
        case Dark:
            w.value = wireOf(lv.on);
            w.midiChannel = lv.engagedChannel;
            break;
    }
    return w;
}

SurfaceLamps::State SurfaceLamps::stateOf(const SurfaceLayout &layout, quint32 channel, uchar value,
                                          const QVariant &params)
{
    if (value == 0)
        return Dark;
    const SurfaceLayout::LampLevels lv = layout.isValid() ? layout.lampLevels(channel) : SurfaceLayout::LampLevels();
    if (!lv.given)
        return value >= 128 ? Engaged : Live;
    const int velocity = value >= UCHAR_MAX ? 127 : value / 2;
    if (isRgb(layout, channel))
    {
        if (lv.dimColour)
        {
            for (Hue h : { Neutral, Go, Back, Stop, Shift })
                if (velocity == hueIndex(h, true))
                    return Live;
            return Engaged;
        }
        bool ok = false;
        const int ch = params.toInt(&ok);
        return ok && params.isValid() && ch == lv.liveChannel && lv.liveChannel != lv.engagedChannel ? Live : Engaged;
    }
    if (velocity == lv.engaged && lv.engaged != lv.live)
        return Engaged;
    if (velocity == lv.live)
        return Live;
    return velocity >= 64 ? Engaged : Live;
}

uchar SurfaceLamps::shownValue(const SurfaceLayout &layout, quint32 channel, uchar value, const QVariant &params)
{
    if (!layout.isValid() || !layout.lampLevels(channel).given)
        return value;
    const State state = stateOf(layout, channel, value, params);
    if (state == Dark)
        return 0;
    if (isRgb(layout, channel))
    {
        // A colour: a live one by its brightness channel is drawn as its hue's dim colour.
        if (state == Engaged || layout.lampLevels(channel).dimColour)
            return value;
        const int velocity = value >= UCHAR_MAX ? 127 : value / 2;
        for (Hue h : { Neutral, Go, Back, Stop, Shift })
            if (velocity == hueIndex(h, false))
                return wireOf(hueIndex(h, true));
        return value;
    }
    return state == Live ? 90 : UCHAR_MAX;
}

QString SurfaceLamps::stateName(State state)
{
    switch (state)
    {
        case Dark:    return QStringLiteral("dark");
        case Live:    return QStringLiteral("live");
        case Engaged: return QStringLiteral("engaged");
        case On:      return QStringLiteral("on");
    }
    return QString();
}

bool SurfaceLamps::canDim(const SurfaceLayout &layout, quint32 channel)
{
    const SurfaceLayout::LampLevels lv = layout.isValid() ? layout.lampLevels(channel) : SurfaceLayout::LampLevels();
    return !lv.given || lv.dims;
}

/*****************************************************************************
 * SurfaceLampWriter
 *****************************************************************************/

SurfaceLampWriter::SurfaceLampWriter(Doc *doc)
    : m_doc(doc)
{
}

bool SurfaceLampWriter::set(quint32 universe, quint32 channel, SurfaceLamps::State state,
                            SurfaceLamps::Hue hue, bool force)
{
    if (channel == 0xFFFFFFFF || m_doc == nullptr)
        return false;
    const quint64 k = keyOf(universe, channel);
    const int code = int(state) | (int(hue) << 8);
    if (!force && m_sent.value(k, -1) == code)
        return false;       // nothing changed: nothing on the wire
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (iom == nullptr)
        return false;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip != nullptr ? ip->profileName() : QString());
    const SurfaceLamps::Wire w = SurfaceLamps::wire(layout, channel, state, hue);
    QVariant params;
    if (w.midiChannel >= 0)
        params = QVariant(w.midiChannel);
    else if (ip != nullptr && ip->profile() != nullptr)
    {
        // The profile's own parameters for the control (a MIDI note's channel), as the Control Map's.
        QLCInputChannel *ich = ip->profile()->channel(channel);
        if (ich != nullptr)
            params = ip->profile()->channelExtraParams(ich);
    }
    if (!iom->sendFeedBack(universe, channel, w.value, params))
        return false;       // no feedback line, or a setup holds the board's lights: tried again later
    m_sent.insert(k, code);
    ++m_messages;
    return true;
}

SurfaceLamps::State SurfaceLampWriter::sent(quint32 universe, quint32 channel) const
{
    return SurfaceLamps::State(m_sent.value(keyOf(universe, channel), 0) & 0xFF);
}

bool SurfaceLampWriter::hasSent(quint32 universe, quint32 channel) const
{
    return m_sent.contains(keyOf(universe, channel));
}

void SurfaceLampWriter::forget(quint32 universe)
{
    for (auto it = m_sent.begin(); it != m_sent.end();)
    {
        if (quint32(it.key() >> 32) == universe)
            it = m_sent.erase(it);
        else
            ++it;
    }
}

void SurfaceLampWriter::forget(quint32 universe, quint32 channel)
{
    m_sent.remove(keyOf(universe, channel));
}
