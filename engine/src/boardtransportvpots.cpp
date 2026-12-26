/*
  Q Light Controller Plus - qlcconsole
  boardtransportvpots.cpp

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
 * Each light's V-Pot (the X-Touch spare keys plan, step 3, approved
 * 2026-12-18): inside a layer (the Layer level, a fader a light) the faders
 * are the lights' levels and each strip's V-Pot that light's attributes.
 *
 *  - Position (the default): the V-Pot turns the light's pan; a push steps
 *    it to tilt, and back.
 *  - Colour (the board's colour key, the X-Touch's AUX): its colour, part
 *    by part (red, green, blue, then white, amber, UV as it has them).
 *  - Beam (the beam key, BUSES): zoom, focus and gobo, as it has them.
 *
 * The key again (or ▲ out of the layer) puts the V-Pots back on position.
 *
 * The effect key (OUTPUTS, step 4) puts the open layer's effect on the
 * faders (the Effect level, as ▼ past the lights does) and the jog swaps
 * the effect for the next or previous one of its kind, live on stage:
 * ENTER keeps it, UNDO or CANCEL put back the one it was (each swap undoes
 * the one before, so a spin through ten effects is one step to undo).
 * At the cue's layers (owner 12-24) each strip's V-Pot turns its whole
 * layer the same way, every light by the same amount (layerVPotInput()),
 * and the colour / beam keys set what they turn there; a hazard's layer
 * and stage machinery are never turned. A turn is
 * pending as a fader's is (ENTER keeps it as the light's own, UNDO / CANCEL
 * let it go), and the strip's lower line shows the part and its value
 * ("P 42%", "G 100%"): always in Colour and Beam, for a moment after a turn
 * or push in Position (the level is the line's job there).
 */

#include <QDateTime>
#include <QTimer>
#include <algorithm>

#include "boardtransport.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "refinesession.h"
#include "surfacelayout.h"
#include "qlcfixturemode.h"
#include "boardcueedit.h"
#include "qlccapability.h"
#include "encoderbank.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "righeads.h"
#include "fixturerest.h"
#include "fixture.h"
#include "doc.h"

namespace
{
const quint32 kNone = 0xFFFFFFFF;

quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}

using Part = BoardCueEdit::LightPart;

/** The mode channel of light @p f that part @p part reads (invalid: none). */
quint32 partChannel(const Fixture *f, int part)
{
    static const int kColours[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue,
                                    QLCChannel::White, QLCChannel::Amber, QLCChannel::UV };
    const QLCFixtureMode *mode = f != nullptr ? f->fixtureMode() : nullptr;
    if (mode == nullptr)
        return QLCChannel::invalid();
    if (part == Part::Pan || part == Part::Tilt)
        return f->channelNumber(part == Part::Pan ? QLCChannel::Pan : QLCChannel::Tilt, QLCChannel::MSB, 0);
    if (part >= Part::Red && part <= Part::UV)
        return f->channelNumber(kColours[part - Part::Red], QLCChannel::MSB, 0);
    for (quint32 c = 0; c < quint32(mode->channels().size()); ++c)
    {
        const QLCChannel *ch = mode->channel(c);
        if (ch == nullptr)
            continue;
        const QLCChannel::Preset p = ch->preset();
        if (part == Part::Zoom && (p == QLCChannel::BeamZoomSmallBig || p == QLCChannel::BeamZoomBigSmall))
            return c;
        if (part == Part::Focus && (p == QLCChannel::BeamFocusNearFar || p == QLCChannel::BeamFocusFarNear))
            return c;
        if (part == Part::Gobo && ch->group() == QLCChannel::Gobo && ch->controlByte() == QLCChannel::MSB)
            return c;
    }
    return QLCChannel::invalid();
}
}

BoardTransport::VPots BoardTransport::vpotFamily(quint32 universe) const
{
    // At the cue's layers its own (a layer's V-Pot turns the whole layer, owner 12-24).
    if (level(universe) == Level::Cue)
        return VPots(m_cueVPots.value(universe, 0));
    return VPots(m_open.value(universe).vpots);
}

QString BoardTransport::vpotFamilyName(VPots family)
{
    switch (family)
    {
        case VPots::Colour: return tr("colour");
        case VPots::Beam: return tr("beam");
        case VPots::Position: break;
    }
    return tr("position");
}

QString BoardTransport::lightPartName(int part)
{
    static const char *kNames[] = { QT_TR_NOOP("Pan"), QT_TR_NOOP("Tilt"), QT_TR_NOOP("Red"), QT_TR_NOOP("Green"),
                                    QT_TR_NOOP("Blue"), QT_TR_NOOP("White"), QT_TR_NOOP("Amber"), QT_TR_NOOP("UV"),
                                    QT_TR_NOOP("Zoom"), QT_TR_NOOP("Focus"), QT_TR_NOOP("Gobo") };
    return part >= 0 && part <= Part::Gobo ? tr(kNames[part]) : QString();
}

QList<int> BoardTransport::vpotParts(quint32 fixtureId, VPots family) const
{
    const Fixture *f = m_doc->fixture(fixtureId);
    QList<int> out;
    if (f == nullptr)
        return out;
    auto has = [f](int part) { return partChannel(f, part) != QLCChannel::invalid(); };
    switch (family)
    {
        case VPots::Position:
            for (int p : { int(Part::Pan), int(Part::Tilt) })
                if (has(p))
                    out << p;
            break;
        case VPots::Colour:
            // Mixed with red, green and blue, or not at all (as the Colour level, colourParts()).
            if (has(Part::Red) && has(Part::Green) && has(Part::Blue))
                for (int p = Part::Red; p <= Part::UV; ++p)
                    if (has(p))
                        out << p;
            break;
        case VPots::Beam:
        {
            double lo = 0.0, hi = 0.0;
            if (RigHeads::hasZoomChannel(f) && RigHeads::lensRange(f, lo, hi))
                out << Part::Zoom;
            if (has(Part::Focus))
                out << Part::Focus;
            // The gobo palettes in turn (RefineSession::stepPalette()): none in the show, no gobo part.
            if (has(Part::Gobo))
                for (const QLCPalette *p : m_doc->palettes())
                    if (p->type() == QLCPalette::Gobo && m_doc->showTree() != nullptr
                        && !m_doc->showTree()->isInlinePalette(p->id()))
                    {
                        out << Part::Gobo;
                        break;
                    }
            break;
        }
    }
    return out;
}

int BoardTransport::vpotPart(quint32 universe, int strip) const
{
    if (level(universe) == Level::Cue)
    {
        // A layer's: its lights' parts, any light's.
        const QList<int> parts = layerVPotParts(universe, strip);
        if (parts.isEmpty())
            return -1;
        const quint32 layer = stripLayer(universe, strip);
        return parts.at(qMax(0, m_cueVPart.value(keyOf(universe, layer), 0)) % parts.size());
    }
    const quint32 fid = stripFixture(universe, strip);
    const QList<int> parts = vpotParts(fid, vpotFamily(universe));
    if (parts.isEmpty())
        return -1;
    const int at = m_layerOffset.value(universe, 0) + strip;
    return parts.at(qMax(0, m_open.value(universe).vpart.value(at, 0)) % parts.size());
}

int BoardTransport::vpotPartValue(quint32 universe, quint32 fixtureId, int part, quint32 cue) const
{
    if (cue == kNone)
        cue = m_open.value(universe).cue;
    if (part >= Part::Red && part <= Part::UV)
        return lightColourValue(universe, fixtureId, part - Part::Red, true, cue);
    const Fixture *f = m_doc->fixture(fixtureId);
    const quint32 ch = partChannel(f, part);
    ShowTreeController *st = m_doc->showTree();
    if (ch == QLCChannel::invalid() || st == nullptr)
        return -1;
    // Pending (what the edit sends now), else what the cue gives the light.
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    if (bce != nullptr && bce->session()->isActive() && bce->session()->cueId() == cue)
    {
        const QHash<QPair<int, int>, uchar> w = bce->session()->pendingWrites();
        const QPair<int, int> k(int(f->universe()), int(f->address() + ch));
        if (w.contains(k))
            return int(w.value(k));
    }
    const QByteArray levels = st->cueLevels(cue).value(fixtureId);
    return int(ch) < levels.size() ? int(uchar(levels.at(int(ch)))) : 0;
}

QString BoardTransport::vpotValueText(quint32 universe, quint32 fixtureId, int part, quint32 cue) const
{
    const int v = vpotPartValue(universe, fixtureId, part, cue);
    if (v < 0)
        return QString();
    if (part == Part::Gobo)
    {
        // The wheel's slot by its name ("Star").
        const Fixture *f = m_doc->fixture(fixtureId);
        const QLCFixtureMode *mode = f != nullptr ? f->fixtureMode() : nullptr;
        const QLCChannel *ch = mode != nullptr ? mode->channel(partChannel(f, part)) : nullptr;
        const QLCCapability *cap = ch != nullptr ? ch->searchCapability(uchar(v)) : nullptr;
        if (cap != nullptr && !cap->name().isEmpty())
            return cap->name();
    }
    return tr("%1%").arg(qRound(v * 100.0 / 255.0));
}

QString BoardTransport::vpotPartText(quint32 universe, int strip) const
{
    const bool cueLevel = level(universe) == Level::Cue;
    quint32 fid = kNone, cue = kNone;
    const int part = vpotPart(universe, strip);
    if (cueLevel)
    {
        // A layer's: its first light with the part stands for it (a turn moves them all alike).
        cue = stripCue(universe, strip);
        for (quint32 id : layerVPotLights(universe, strip))
            if (part >= 0 && vpotParts(id, vpotFamily(universe)).contains(part))
            {
                fid = id;
                break;
            }
        if (part < 0)
            return QStringLiteral("--");
    }
    else
        fid = stripFixture(universe, strip);
    if (fid == kNone)
        return QString();
    if (part < 0)
        return QStringLiteral("--");
    // Seven characters on a Mackie strip: a short name and the value.
    static const char *kShort[] = { "P", "Ti", "R", "G", "B", "W", "A", "UV", "Z", "F", "Go" };
    const QString value = vpotValueText(universe, fid, part, cue);
    const QString name = QString::fromLatin1(kShort[part]);
    // A gobo by its slot's own name alone ("Gobo 3", "Star"): six characters is all a strip has.
    if (part == Part::Gobo && !value.isEmpty())
        return value;
    return value.isEmpty() ? name : name + QLatin1Char(' ') + value;
}

bool BoardTransport::vpotPartShown(quint32 universe, int strip) const
{
    if (level(universe) == Level::Cue)
    {
        // A layer's V-Pot: as a light's, on a layer it may turn.
        const quint32 layer = stripLayer(universe, strip);
        if (layer == kNone)
            return false;
        if (vpotFamily(universe) == VPots::Position)
        {
            const quint64 k = keyOf(universe, layer);
            const qint64 now = m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch();
            if (!m_cueVPotShownAt.contains(k) || now - m_cueVPotShownAt.value(k) >= kVPotShowMs)
                return false;
        }
        return !layerVPotLights(universe, strip).isEmpty();
    }
    if (level(universe) != Level::Layer || stripFixture(universe, strip) == kNone)
        return false;
    if (vpotFamily(universe) != VPots::Position)
        return true;
    const quint64 k = keyOf(universe, quint32(m_layerOffset.value(universe, 0) + strip));
    if (!m_vpotShownAt.contains(k))
        return false;
    const qint64 now = m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch();
    return now - m_vpotShownAt.value(k) < kVPotShowMs;
}

bool BoardTransport::ownsVPots(quint32 universe, const SurfaceLayout &l, quint32 channel) const
{
    // The keys in Show Tree and Build mode at every level (at the cue's they go in).
    for (const char *k : { "attrColour", "attrBeam", "attrEffect" })
        if (l.transportKey(QLatin1String(k)) == channel)
            return true;
    // In the effect the jog swaps it (Build mode too, where the jog is otherwise nobody's).
    if (level(universe) == Level::Effect && channel == l.transportKey(QStringLiteral("jog")))
        return true;
    // The V-Pots inside a layer (elsewhere they stay the Encoder bank's).
    const SurfaceLayout::Strips &s = l.strips();
    if (level(universe) == Level::Layer)
        return s.vpots.contains(channel) || s.vpush.contains(channel);
    /* At the cue's layers each layer's own V-Pot (owner 12-24), and a hit's
       (it says how to reach its layers); a Build row that is no cue's
       layer leaves it to the Encoder bank. */
    if (level(universe) != Level::Cue || (mode(universe) != ShowTree && mode(universe) != Build))
        return false;
    const int v = int(s.vpots.indexOf(channel));
    const int strip = v >= 0 ? v : int(s.vpush.indexOf(channel));
    return strip >= 0 && (stripLayer(universe, strip) != kNone || stripHit(universe, strip) != kNone);
}

void BoardTransport::pressFamilyKey(quint32 universe, const SurfaceLayout &l, VPots family)
{
    const QString key = family == VPots::Colour ? QStringLiteral("attrColour") : QStringLiteral("attrBeam");
    const quint32 ch = l.transportKey(key);
    const QString face = l.indexOf(ch) >= 0 ? l.controls().at(l.indexOf(ch)).face : vpotFamilyName(family);
    if (designOnly(universe, l, face))
        return;
    /* At the cue's layers: what each layer's V-Pot turns (owner 12-24: as
       a light's inside it); from below back up to the lights. */
    if (level(universe) == Level::Cue)
    {
        const VPots to = vpotFamily(universe) == family ? VPots::Position : family;
        m_cueVPots.insert(universe, int(to));
        for (const quint64 k : m_cueVPart.keys())
            if (quint32(k >> 32) == universe)
                m_cueVPart.remove(k);
        for (const quint64 k : m_cueVPotShownAt.keys())
            if (quint32(k >> 32) == universe)
                m_cueVPotShownAt.remove(k);
        m_vpotNote.remove(universe);
        note(universe, tr("%1: the V-Pots turn each layer's %2").arg(face, vpotFamilyName(to)));
        if (to == VPots::Position)
            emit said(tr("%1: the V-Pots turn each layer's position again (push: pan / tilt).").arg(l.shortName()));
        else
            emit said(tr("%1: the V-Pots turn each layer's %2 (push: the next part). %3 again: position.")
                          .arg(l.shortName(), vpotFamilyName(to), face));
        refresh(universe);
        return;
    }
    if (level(universe) == Level::Effect)
        leaveEffect(universe, l);
    if (level(universe) == Level::Colour)
        leaveColour(universe, l);
    if (level(universe) != Level::Layer)
        return;
    Open &o = m_open[universe];
    const VPots to = VPots(o.vpots) == family ? VPots::Position : family;
    o.vpots = int(to);
    o.vpart.clear();
    for (const quint64 k : m_vpotShownAt.keys())
        if (quint32(k >> 32) == universe)
            m_vpotShownAt.remove(k);
    m_vpotNote.remove(universe);
    note(universe, tr("%1: the V-Pots turn each light's %2").arg(face, vpotFamilyName(to)));
    if (to == VPots::Position)
        emit said(tr("%1: the V-Pots turn each light's position again (push: pan / tilt).").arg(l.shortName()));
    else
        emit said(tr("%1: the V-Pots turn each light's %2 (push: the next part). %3 again: position.")
                      .arg(l.shortName(), vpotFamilyName(to), face));
    refresh(universe);
}

bool BoardTransport::vpotInput(quint32 universe, const SurfaceLayout &l, quint32 channel, uchar value)
{
    if (!ownsVPots(universe, l, channel))
        return false;
    if (channel == l.transportKey(QStringLiteral("attrEffect")))
    {
        if (value > 0)
            pressEffectKey(universe, l);
        return true;
    }
    if (channel == l.transportKey(QStringLiteral("jog")))
    {
        const int steps = -EncoderBank::decode(EncoderBank::SignedBit, value);
        if (steps != 0)
            jogEffect(universe, l, steps);
        return true;
    }
    if (channel == l.transportKey(QStringLiteral("attrColour")) || channel == l.transportKey(QStringLiteral("attrBeam")))
    {
        if (value > 0)
            pressFamilyKey(universe, l, channel == l.transportKey(QStringLiteral("attrColour")) ? VPots::Colour
                                                                                               : VPots::Beam);
        return true;
    }
    const SurfaceLayout::Strips &s = l.strips();
    const int v = int(s.vpots.indexOf(channel));
    const int strip = v >= 0 ? v : int(s.vpush.indexOf(channel));
    if (v < 0 && value == 0)
        return true;        // a push's release
    int steps = 0;
    if (v >= 0 && (steps = -EncoderBank::decode(EncoderBank::SignedBit, value)) == 0)
        return true;
    if (designOnly(universe, l, tr("V-Pot %1").arg(strip + 1)))
        return true;
    if (level(universe) == Level::Cue)
        return layerVPotInput(universe, l, strip, v < 0 ? 0 : steps);
    const quint32 fid = stripFixture(universe, strip);
    const Fixture *f = m_doc->fixture(fid);
    if (f == nullptr)
    {
        emit said(tr("%1: strip %2 has no light.").arg(l.shortName()).arg(strip + 1));
        return true;
    }
    const VPots family = vpotFamily(universe);
    const QList<int> parts = vpotParts(fid, family);
    if (parts.isEmpty())
    {
        emit said(tr("%1: %2 has no %3 to turn.").arg(l.shortName(), f->name(), vpotFamilyName(family)));
        return true;
    }
    const int at = m_layerOffset.value(universe, 0) + strip;
    const qint64 now = m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch();
    m_vpotShownAt.insert(keyOf(universe, quint32(at)), now);
    if (family == VPots::Position)
        QTimer::singleShot(kVPotShowMs + 50, this, [this, universe]() { refresh(universe); });
    if (v < 0)
    {
        // A push: the next part.
        Open &o = m_open[universe];
        const int next = (qMax(0, o.vpart.value(at, 0)) + 1) % int(parts.size());
        o.vpart.insert(at, next);
        const int part = parts.at(next);
        note(universe, tr("V-Pot %1: %2 %3").arg(strip + 1).arg(f->name(), lightPartName(part)));
        emit said(tr("%1: V-Pot %2 turns %3's %4 (push: %5).")
                      .arg(l.shortName()).arg(strip + 1)
                      .arg(f->name(), lightPartName(part).toLower(),
                           lightPartName(parts.at((next + 1) % int(parts.size()))).toLower()));
        refresh(universe);
        return true;
    }
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    if (bce == nullptr)
        return true;
    const int part = vpotPart(universe, strip);
    QList<int> shown;
    if (part >= Part::Red && part <= Part::UV)
        for (int i = 0; i < 6; ++i)
            shown << qMax(0, lightColourValue(universe, fid, i, true));
    QString why;
    const int before = vpotPartValue(universe, fid, part);
    if (!bce->turnLight(fid, BoardCueEdit::LightPart(part), steps, shown, &why))
    {
        if (!why.isEmpty())
            emit said(tr("%1: %2").arg(l.shortName(), why));
        refresh(universe);
        return true;
    }
    // The Board Log: once per light and part, not every detent.
    const QString what = tr("V-Pot %1: %2 %3").arg(strip + 1).arg(f->name(), lightPartName(part));
    if (m_vpotNote.value(universe) != what)
    {
        m_vpotNote.insert(universe, what);
        note(universe, what);
    }
    const QString after = vpotValueText(universe, fid, part);
    // At the end of its travel (a zoom already at its widest): said, not a silent turn.
    if ((part == Part::Zoom || part == Part::Focus) && vpotPartValue(universe, fid, part) == before)
        emit said(tr("%1: %2 %3 %4: as far as it goes that way.").arg(l.shortName(), f->name(),
                                                                       lightPartName(part).toLower(), after));
    else
        emit said(tr("%1: %2 %3 %4.").arg(l.shortName(), f->name(), lightPartName(part).toLower(), after));
    // Once for the turn and the edit's own change, however many detents came in together.
    queueRefresh();
    return true;
}

/*****************************************************************************
 * A layer's V-Pot at the cue's layers (owner 12-24)
 *****************************************************************************/

QList<quint32> BoardTransport::layerVPotLights(quint32 universe, int strip, QString *why) const
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return QList<quint32>();
    };
    ShowTreeController *st = m_doc->showTree();
    const quint32 layer = stripLayer(universe, strip);
    const quint32 cue = stripCue(universe, strip);
    ShowTree::ResolvedCue rc;
    if (st == nullptr || layer == kNone || !st->resolvedCue(cue, &rc))
        return refuse(QString());
    for (const ShowTree::ResolvedLayer &rl : std::as_const(rc.layers))
    {
        if (rl.layerId != layer)
            continue;
        const QString name = layerName(layer, cue);
        if (rl.target.isOpaque())
            return refuse(tr("%1 has no lights to turn").arg(name));
        QList<quint32> out;
        bool machinery = false;
        for (quint32 fid : st->targetFixtures(rl.target))
        {
            const Fixture *f = m_doc->fixture(fid);
            if (f == nullptr)
                continue;
            // A hazard's layer: an edit never reaches it (its fader sets the level its cue uses).
            if (FixtureRest::isHazard(f))
                return refuse(tr("%1 is a hazard's layer: a V-Pot never turns it").arg(name));
            // A curtain, a lift: moved only by a run (FixtureRest::freezesOnStop()).
            if (FixtureRest::freezesOnStop(f))
            {
                machinery = true;
                continue;
            }
            out << fid;
        }
        if (out.isEmpty())
            return refuse(machinery ? tr("%1 is stage machinery: only a run moves it").arg(name)
                                    : tr("%1 has no lights to turn").arg(name));
        return out;
    }
    return refuse(QString());
}

QList<int> BoardTransport::layerVPotParts(quint32 universe, int strip) const
{
    QSet<int> have;
    const VPots family = vpotFamily(universe);
    for (quint32 fid : layerVPotLights(universe, strip))
        for (int p : vpotParts(fid, family))
            have.insert(p);
    QList<int> out(have.begin(), have.end());
    std::sort(out.begin(), out.end());
    return out;
}

bool BoardTransport::layerVPotInput(quint32 universe, const SurfaceLayout &l, int strip, int steps)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 layer = stripLayer(universe, strip);
    const quint32 cue = stripCue(universe, strip);
    if (layer == kNone)
    {
        // A hit: its layers are reached by going into it.
        const quint32 hit = stripHit(universe, strip);
        if (hit != kNone && st != nullptr)
            emit said(tr("%1: %2 is a hit: SEL it, then ▼, to turn its layers.").arg(l.shortName(), st->hitName(hit)));
        return true;
    }
    QString why;
    const QList<quint32> lights = layerVPotLights(universe, strip, &why);
    const QString name = layerName(layer, cue);
    if (lights.isEmpty())
    {
        if (!why.isEmpty())
            emit said(tr("%1: %2.").arg(l.shortName(), why));
        return true;
    }
    const VPots family = vpotFamily(universe);
    const QList<int> parts = layerVPotParts(universe, strip);
    if (parts.isEmpty())
    {
        emit said(tr("%1: %2 has no %3 to turn.").arg(l.shortName(), name, vpotFamilyName(family)));
        return true;
    }
    const quint64 k = keyOf(universe, layer);
    const qint64 now = m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch();
    m_cueVPotShownAt.insert(k, now);
    if (family == VPots::Position)
        QTimer::singleShot(kVPotShowMs + 50, this, [this, universe]() { refresh(universe); });
    if (steps == 0)
    {
        // A push: the next part.
        const int next = (qMax(0, m_cueVPart.value(k, 0)) + 1) % int(parts.size());
        m_cueVPart.insert(k, next);
        const int part = parts.at(next);
        note(universe, tr("V-Pot %1: %2 %3").arg(strip + 1).arg(name, lightPartName(part)));
        emit said(tr("%1: V-Pot %2 turns %3's %4 (push: %5).")
                      .arg(l.shortName()).arg(strip + 1)
                      .arg(name, lightPartName(part).toLower(),
                           lightPartName(parts.at((next + 1) % int(parts.size()))).toLower()));
        refresh(universe);
        return true;
    }
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    ShowTree::ResolvedCue rc;
    ShowTree::Target target;
    if (st != nullptr && st->resolvedCue(cue, &rc))
        for (const ShowTree::ResolvedLayer &rl : std::as_const(rc.layers))
            if (rl.layerId == layer)
                target = rl.target;
    if (bce == nullptr || target.isEmpty())
        return true;
    const int part = vpotPart(universe, strip);
    // Each light's colour as the board shows it: a turn moves each by the same amount.
    QHash<quint32, QList<int>> shown;
    if (part >= Part::Red && part <= Part::UV)
        for (quint32 fid : lights)
            if (vpotParts(fid, family).contains(part))
            {
                QList<int> six;
                for (int i = 0; i < 6; ++i)
                    six << qMax(0, lightColourValue(universe, fid, i, true, cue));
                shown.insert(fid, six);
            }
    // The first light with the part stands for the layer on the strip and in what is said.
    quint32 shownFid = kNone;
    for (quint32 fid : lights)
        if (vpotParts(fid, family).contains(part))
        {
            shownFid = fid;
            break;
        }
    const int before = shownFid != kNone ? vpotPartValue(universe, shownFid, part, cue) : -1;
    why.clear();
    if (!bce->turnLayer(cue, target, BoardCueEdit::LightPart(part), steps, shown, &why))
    {
        if (!why.isEmpty())
            emit said(tr("%1: %2").arg(l.shortName(), why));
        refresh(universe);
        return true;
    }
    const QString what = tr("V-Pot %1: %2 %3").arg(strip + 1).arg(name, lightPartName(part));
    if (m_vpotNote.value(universe) != what)
    {
        m_vpotNote.insert(universe, what);
        note(universe, what);
    }
    const QString after = shownFid != kNone ? vpotValueText(universe, shownFid, part, cue) : QString();
    if ((part == Part::Zoom || part == Part::Focus) && shownFid != kNone
            && vpotPartValue(universe, shownFid, part, cue) == before)
        emit said(tr("%1: %2 %3 %4: as far as it goes that way.").arg(l.shortName(), name,
                                                                       lightPartName(part).toLower(), after));
    else
        emit said(tr("%1: %2 %3 %4 (the whole layer).").arg(l.shortName(), name, lightPartName(part).toLower(), after));
    queueRefresh();
    return true;
}

/*****************************************************************************
 * The effect key and the jog's effect picker (step 4)
 *****************************************************************************/

bool BoardTransport::effectPickPending(quint32 universe) const
{
    const auto it = m_effectPick.constFind(universe);
    return it != m_effectPick.constEnd() && it->changed;
}

void BoardTransport::pressEffectKey(quint32 universe, const SurfaceLayout &l)
{
    const quint32 ch = l.transportKey(QStringLiteral("attrEffect"));
    const QString face = l.indexOf(ch) >= 0 ? l.controls().at(l.indexOf(ch)).face : tr("Effect");
    if (designOnly(universe, l, face))
        return;
    if (level(universe) == Level::Effect)
    {
        leaveEffect(universe, l);   // again: back up
        return;
    }
    if (level(universe) == Level::Cue)
    {
        enterLayer(universe, l);
        if (level(universe) == Level::Cue)
            return;     // refused, said
    }
    enterEffect(universe, l);
    if (level(universe) == Level::Effect)
        emit said(tr("%1: %2's effect on the faders; the jog swaps it for another (ENTER keeps it). %3 again: back.")
                      .arg(l.shortName(), openLayerName(universe), face));
}

void BoardTransport::jogEffect(quint32 universe, const SurfaceLayout &l, int steps)
{
    if (designOnly(universe, l, tr("The jog")))
        return;
    ShowTreeController *st = m_doc->showTree();
    const Open o = m_open.value(universe);
    if (st == nullptr || !m_edit.effectChoices || !m_edit.chooseEffect)
        return;
    auto it = m_effectPick.find(universe);
    // Anything else changed the tree since its swap: that swap stays, a new pick starts.
    if (it != m_effectPick.end()
        && (it->cue != o.cue || it->layer != o.layer || (it->changed && st->undoStamp() != it->stamp)))
    {
        m_effectPick.erase(it);
        it = m_effectPick.end();
    }
    int current = -1;
    QStringList names;
    if (it != m_effectPick.end() && it->changed)
    {
        // The list is the effect it started as's (the swaps keep its kind).
        st->undoTo(it->depth);
        it->changed = false;
    }
    names = m_edit.effectChoices(o.cue, o.layer, &current);
    if (names.size() < 2)
    {
        m_effectPick.remove(universe);
        emit said(names.isEmpty() ? tr("%1: no other effect to swap %2's for.").arg(l.shortName(), openLayerName(universe))
                                  : tr("%1: %2 is the only effect of its kind.").arg(l.shortName(), names.first()));
        refresh(universe);
        return;
    }
    if (it == m_effectPick.end())
    {
        EffectPick p;
        p.cue = o.cue;
        p.layer = o.layer;
        p.depth = st->undoDepth();
        p.start = current;
        p.at = current;
        // The effect as the show names it (Breathe), else its script's name.
        p.startName = m_edit.effectName ? m_edit.effectName(o.cue, o.layer) : QString();
        if (p.startName.isEmpty())
            p.startName = names.value(current);
        it = m_effectPick.insert(universe, p);
    }
    // Taken again before a swap: what was done since the last one is not the jog's to undo.
    if (!it->changed)
        it->depth = st->undoDepth();
    const int n = int(names.size());
    const int from = it->at < 0 ? (steps > 0 ? -1 : 0) : it->at;
    it->at = ((from + steps) % n + n) % n;
    const QString name = names.at(it->at);
    if (it->at == it->start)
    {
        note(universe, tr("Jog: back to %1").arg(name));
        emit said(tr("%1: %2 again, as the cue has it.").arg(l.shortName(), name));
    }
    else if (m_edit.chooseEffect(o.cue, o.layer, it->at))
    {
        it->changed = true;
        it->stamp = st->undoStamp();
        note(universe, tr("Jog: the effect swapped for %1 (%2 of %3)").arg(name).arg(it->at + 1).arg(n));
        emit said(tr("%1: %2 (%3 of %4) on stage: ENTER keeps it, UNDO puts %5 back.")
                      .arg(l.shortName(), name).arg(it->at + 1).arg(n)
                      .arg(it->startName.isEmpty() ? tr("the one before") : it->startName));
    }
    else
        emit said(tr("%1: %2 can't play here.").arg(l.shortName(), name));
    // Its settings are the new effect's: the faders from the bottom again.
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    refresh(universe);
}

bool BoardTransport::effectPickKey(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    if (!effectPickPending(universe))
        return false;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || st->undoStamp() != m_effectPick.value(universe).stamp)
    {
        // Something else was done since its swap: the keys are their usual selves.
        m_effectPick.remove(universe);
        return false;
    }
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    if (!is("enter") && !is("undo") && !is("cancel") && !l.strips().rec.contains(channel))
        return false;
    const EffectPick p = m_effectPick.value(universe);
    const bool keep = !is("undo") && !is("cancel");
    endEffectPick(universe, keep);
    const QStringList names = m_edit.effectChoices ? m_edit.effectChoices(p.cue, p.layer, nullptr) : QStringList();
    if (keep)
    {
        note(universe, tr("Store: the effect kept as %1").arg(names.value(p.at)));
        emit said(tr("%1: %2 kept in the cue (UNDO takes it back).").arg(l.shortName(), names.value(p.at)));
    }
    else
    {
        note(universe, tr("%1: the effect put back (%2)").arg(is("undo") ? tr("UNDO") : tr("CANCEL"), p.startName));
        emit said(tr("%1: %2 back, as the cue had it.").arg(l.shortName(), p.startName));
    }
    refresh(universe);
    return true;
}

void BoardTransport::endEffectPick(quint32 universe, bool keep)
{
    if (!m_effectPick.contains(universe))
        return;
    const EffectPick p = m_effectPick.take(universe);
    ShowTreeController *st = m_doc->showTree();
    // Put back only its own swap (nothing else done since).
    if (!keep && p.changed && st != nullptr && st->undoStamp() == p.stamp)
        st->undoTo(p.depth);
}
