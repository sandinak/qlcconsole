/*
  Q Light Controller Plus
  boardtransporttyping.cpp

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

/*
 * SELECT and the jog into a half-typed command (UX-92, "Type it or click
 * it"): while the window's command line has text and the keyboard, a strip's
 * SEL puts what the strip is in the line -- Cues: its group; Show Tree and
 * Build: its layer, its hit or, inside a layer, its light -- and Show Tree
 * mode's jog steps the cue number in it. The line's own rules say what fits
 * (CommandClicks, ui); a SEL that fits is lit, any other dark. With nothing
 * typed every key is as it was.
 */

#include "surfacelayout.h"
#include "boardtransport.h"

namespace
{
const quint32 kNone = 0xFFFFFFFF;
}

bool BoardTransport::StripItem::isEmpty() const
{
    return group == kNone && layer == kNone && hit == kNone && light == kNone && row < 0;
}

BoardTransport::StripItem BoardTransport::stripItem(quint32 universe, int strip) const
{
    StripItem item;
    if (strip < 0)
        return item;
    if (mode(universe) == Cues)
    {
        item.group = stripGroup(universe, strip);
        return item;
    }
    if (!isEditMode(mode(universe)))
        return item;            // a track, a speed: no command names one
    if (level(universe) == Level::Layer)
    {
        item.light = stripFixture(universe, strip);
        return item;
    }
    if (level(universe) != Level::Cue)
        return item;
    item.layer = stripLayer(universe, strip);
    if (item.layer != kNone)
        item.cue = stripCue(universe, strip);
    else if (stripHit(universe, strip) != kNone)
        item.hit = stripHit(universe, strip);
    else if (mode(universe) == Build && buildLayerOn(universe, strip, nullptr))
        item.row = m_layerOffset.value(universe, 0) + strip;
    return item;
}

void BoardTransport::setTypingHandler(const TypingHandler &handler)
{
    m_typing = handler;
    m_wasTyping = false;
    refreshAll();
}

void BoardTransport::typingChanged()
{
    const bool now = isTyping();
    if (now || m_wasTyping)
        queueRefresh();
    m_wasTyping = now;
}

bool BoardTransport::typeItem(const StripItem &item, const QString &board, QString *line)
{
    if (!isTyping() || !m_typing.put || item.isEmpty())
        return false;
    const QString now = m_typing.put(item);
    if (line != nullptr)
        *line = now;
    emit said(tr("%1: %2").arg(board, now));
    return true;
}

bool BoardTransport::typeStrip(quint32 universe, const SurfaceLayout &l, int strip)
{
    QString line;
    if (!isTyping() || !typeItem(stripItem(universe, strip), l.shortName(), &line))
        return false;
    note(universe, tr("SEL %1: into the command line; it says: %2").arg(strip + 1).arg(line));
    return true;
}
