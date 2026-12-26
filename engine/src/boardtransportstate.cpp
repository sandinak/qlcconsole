/*
  Q Light Controller Plus - qlcconsole
  boardtransportstate.cpp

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

/* One state mapping for every board's strips (docs/design/
   SURFACE_STATE_COLOURS.md §2, approved 2026-12-16): BoardTransport works
   out each strip's state once -- own, tracked (and from which cue),
   changed, assigning, nothing to ride, spare -- and each layout shows it
   with what its hardware has: the X-Touch's backlight colours, and on
   every Mackie scribble strip the lower line's text markers. A new board
   only declares what it can show ("display": {"kind": "mcu", "colour":
   "xtouch"}); the mapping lives here. */

#include "boardtransport.h"
#include "fixturerest.h"
#include "programmercontroller.h"
#include "boardcueedit.h"
#include "refinesession.h"
#include "outputrulekeeper.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "surfacelayout.h"
#include "fixturegroup.h"
#include "groupmasters.h"
#include "layerrides.h"
#include "controlmap.h"
#include "editlive.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "track.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
const quint32 kNone = 0xFFFFFFFF;
}

QString BoardTransport::stripStateName(StripState s)
{
    switch (s)
    {
        case StripState::Own: return QStringLiteral("Own");
        case StripState::Tracked: return QStringLiteral("Tracked");
        case StripState::Changed: return QStringLiteral("Changed");
        case StripState::Assigning: return QStringLiteral("Assigning");
        case StripState::Nothing: return QStringLiteral("Nothing");
        case StripState::Free: return QStringLiteral("Free");
        case StripState::Muted: return QStringLiteral("Muted");
        case StripState::Hit: return QStringLiteral("Hit");
        case StripState::Hazard: return QStringLiteral("Hazard");
        case StripState::Move: return QStringLiteral("Move");
        case StripState::Spare: break;
    }
    return QStringLiteral("Spare");
}

BoardTransport::StripState BoardTransport::stripState(quint32 universe, int strip, quint32 *fromCue) const
{
    if (fromCue != nullptr)
        *fromCue = kNone;
    const SurfaceLayout l = layoutOf(universe);
    if (strip < 0 || strip >= l.strips().count())
        return StripState::Spare;
    const Mode m = mode(universe);
    if (m == Speed)
        return speedState(universe, strip);
    if (m == Timeline)
        return trackOn(universe, strip) != nullptr ? StripState::Own : StripState::Spare;
    if (m == Cues)
    {
        if (assigningStrip(universe) == strip)
            return StripState::Assigning;
        /* A strip nobody gave a group: lit, free to give one (bench 12-17: a dark
           strip didn't say so). Its group muted: red, MUTE (bench 12-17: the
           press only blinked its key). */
        const quint32 g = stripGroup(universe, strip);
        if (m_doc->fixtureGroup(g) == nullptr)
            return StripState::Free;
        const GroupMasters *gm = m_doc->groupMasters();
        return gm != nullptr && gm->isMuted(g) ? StripState::Muted : StripState::Own;
    }
    // Inside a layer: the strip's light.
    if (level(universe) != Level::Cue)
        return fixtureState(universe, strip, fromCue);
    // Show Tree and Build: the strip's layer, as the cue resolves it.
    const quint32 layer = stripLayer(universe, strip);
    if (layer == kNone && m == ShowTree)
    {
        /* A hit of the cue, after its layers: yellow (Cues' yellow, a group
           being given, is another mode's and reads "push"); green while
           its level is set and not stored; red while MUTE holds it. */
        const quint32 hit = stripHit(universe, strip);
        if (hit == kNone)
            return stripMove(universe, strip) != kNone ? moveState(universe, strip, fromCue) : StripState::Spare;
        ShowTreeController *st = m_doc->showTree();
        if (st != nullptr && st->isPreviewHitMuted(hit))
            return StripState::Muted;
        return m_hitRides.contains(hit) ? StripState::Changed : StripState::Hit;
    }
    if (layer == kNone)
        // Build: a scene's, a member's, an effect's row has no fader job ("NoFdr").
        return m == Build && buildLayerOn(universe, strip, nullptr) ? StripState::Nothing : StripState::Spare;
    LayerRides *rides = m_doc->controlMap() != nullptr ? m_doc->controlMap()->layerRides() : nullptr;
    const bool pending = rides != nullptr && rides->isPending(layer);
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(stripCue(universe, strip), &rc))
        return pending ? StripState::Changed : StripState::Spare;
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
    {
        if (rl.layerId != layer)
            continue;
        /* A layer released here still plays here (D7: it is dropped from
           what passes on, after this cue): its fader rides it as any
           other's. Owner 12-23, Build ▸ 0.0.1 Setup: strips 2-8, the
           cue's released layers, were dark, the rest lit. */
        if (rl.target.isOpaque())
            return StripState::Nothing;
        // Nothing a fader can ride: no fixture with a dimmer or colour emitters (a virtual dimmer).
        bool rideable = false, hazard = false;
        for (quint32 fid : st->targetFixtures(rl.target))
        {
            const Fixture *f = m_doc->fixture(fid);
            rideable = rideable || EditLive::levelChannel(f) != QLCChannel::invalid();
            hazard = hazard || (f != nullptr && FixtureRest::isHazard(f));
        }
        /* A hazard (owner 12-24): red, whatever else it is; its fader sets
           the level its cue will use and never fires it (an edit never
           reaches a hazard: OutputRuleKeeper). */
        if (hazard)
            return StripState::Hazard;      // set and not stored: "SAFE*"
        if (pending)
            return StripState::Changed;
        /* Its V-Pot turned and not stored (owner 12-24: a layer's V-Pot
           before it is opened): green, as a ridden fader's. */
        if (BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr)
            if (bce->session()->isActive() && bce->session()->cueId() == stripCue(universe, strip))
            {
                const QHash<QPair<int, int>, uchar> w = bce->session()->pendingWrites();
                if (!w.isEmpty())
                    for (quint32 fid : st->targetFixtures(rl.target))
                        if (const Fixture *f = m_doc->fixture(fid))
                            for (quint32 c = 0; c < f->channels(); ++c)
                                if (w.contains(qMakePair(int(f->universe()), int(f->address() + c))))
                                    return StripState::Changed;
            }
        if (!rideable)
            return StripState::Nothing;
        if (!rl.own && (rl.origin == Origin::Tracked || rl.origin == Origin::Included))
        {
            if (fromCue != nullptr)
                *fromCue = rl.fromCue;
            return StripState::Tracked;
        }
        return StripState::Own;
    }
    return pending ? StripState::Changed : StripState::Spare;
}

bool BoardTransport::stripSelected(quint32 universe, int strip) const
{
    const SurfaceLayout l = layoutOf(universe);
    const QList<quint32> &sel = l.strips().sel;
    if (strip < 0 || strip >= sel.size() || sel.at(strip) == kNone)
        return false;
    return keyLamp(universe, sel.at(strip)) == SurfaceLamps::Engaged;
}

QString BoardTransport::stripMarker(StripState s, int level, quint32 fromCue) const
{
    const QString value = level >= 0 ? tr("%1%").arg(qRound(level * 100.0 / 255.0)) : QString();
    switch (s)
    {
        case StripState::Own: return value;
        case StripState::Changed: return value + QLatin1Char('*');
        case StripState::Assigning: return tr("push");
        case StripState::Muted: return tr("MUTE");
        case StripState::Hit: return value;
        case StripState::Hazard: return tr("SAFE");
        case StripState::Move: break;
        case StripState::Free: break;
        case StripState::Nothing: return tr("NoDim");
        case StripState::Tracked:
        {
            // "T 0.0.3": the cue the value comes from (7 characters on a Mackie strip).
            ShowTreeController *st = m_doc->showTree();
            const CueList *list = st != nullptr ? st->listOfCue(fromCue) : nullptr;
            const QString number = list != nullptr ? st->cueNumber(*list, list->indexOf(fromCue)) : QString();
            return number.isEmpty() ? QStringLiteral("T") : QStringLiteral("T %1").arg(number);
        }
        case StripState::Spare: break;
    }
    return QString();
}

QString BoardTransport::hazardText(quint32 universe, int strip) const
{
    const quint32 layer = stripLayer(universe, strip);
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap() != nullptr ? m_doc->controlMap()->layerRides() : nullptr;
    const QString star = rides != nullptr && layer != kNone && rides->isPending(layer) ? QStringLiteral("*") : QString();
    const OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    ResolvedCue rc;
    if (m_doc->mode() != Doc::Design && keeper != nullptr && st != nullptr && st->resolvedCue(stripCue(universe, strip), &rc))
        for (const ResolvedLayer &rl : std::as_const(rc.layers))
            if (rl.layerId == layer)
                for (quint32 fid : st->targetFixtures(rl.target))
                    if (keeper->hazardLive(fid))
                        return tr("ACTIVE") + star;
    return tr("SAFE") + star;
}

QString BoardTransport::nothingText(quint32 universe, int strip) const
{
    if (level(universe) == Level::Cue && stripLayer(universe, strip) == kNone)
        return tr("NoFdr");
    return tr("NoDim");
}

uchar BoardTransport::xtouchColour(StripState s, bool selected)
{
    uchar c = 0;
    switch (s)
    {
        case StripState::Own: c = 7; break;         // white
        case StripState::Tracked: c = 4; break;     // blue
        case StripState::Changed: c = 2; break;     // green
        case StripState::Assigning: c = 3; break;   // yellow
        case StripState::Nothing: c = 5; break;     // magenta: a layer is here, not its fader's (off read as broken, 12-22)
        case StripState::Free: c = 6; break;        // cyan: free to give a group
        case StripState::Muted: c = 1; break;       // red: its group dark
        case StripState::Hit: c = 3; break;         // yellow: a hit of the cue (Show Tree)
        case StripState::Hazard: c = 1; break;      // red: a hazard's layer (SAFE / ACTIVE below)
        case StripState::Move: c = 6; break;        // cyan: a target the cue moves (Show Tree)
        case StripState::Spare: c = 0; break;       // off
    }
    /* The selected strip is marked on its lower line (">"), not here: the
       inverting bit (0x20) does nothing on his X-Touch's firmware (bench
       XB11, 12-18). */
    Q_UNUSED(selected)
    return c;
}

uchar BoardTransport::xtouchPartColour(int part)
{
    // The X-Touch's seven backlights: red, green, blue, white, amber as yellow, UV as magenta.
    static const uchar kParts[] = { 1, 2, 4, 7, 3, 5 };
    return part >= 0 && part < 6 ? kParts[part] : 0;
}

QByteArray BoardTransport::xtouchStripColours(const QList<uchar> &colours)
{
    QByteArray m = QByteArray::fromHex("F000006614") + char(0x72);
    for (int i = 0; i < 8; ++i)
        m.append(char(i < colours.size() ? (colours.at(i) & 0x7F) : 0));
    m.append(char(0xF7));
    return m;
}
