/*
  Q Light Controller Plus - qlcconsole
  boardtransportlevels.cpp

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
 * Open-layer faders (docs/design/SURFACE_STATE_COLOURS.md §3, approved
 * 2026-12-16): in Show Tree mode the board's cursor keys go into the open
 * layer and back out, so the faders follow you in, with no trip to the
 * keyboard or mouse.
 *
 *  - Cue level (as before): a strip a layer of the cue, in the tree's order.
 *  - Layer level: a strip a light of the open layer, in the layer's order
 *    (its target's), the fader that light's level in this cue (pending as
 *    a V-Pot turn is, through BoardCueEdit; ENTER keeps it as that light's
 *    exception, a child layer). The V-Pots stay on the whole layer.
 *
 * ▼ goes into the open layer (the lit SEL), ▲ back to the cue's layers,
 * ◀ / ▶ the previous / next item at the level: the layer opened (the cue
 * level) or the light selected (the layer level). SEL on a light selects
 * it; the lit SEL again goes up. The assignment display says ST or LY, the
 * chip "Show Tree · Warm · lights 1-8". Another cue, another mode or the
 * layer leaving the cue goes back to the cue level. Design only, as every
 * edit from a board.
 *
 * Build mode (A.INST) goes in the same way from the Workbench row selected
 * when that row is a Show Tree cue's own layer (the Workbench docked in the
 * tree): ◀ / ▶ select the previous / next row, ▼ puts its lights on the
 * faders, ▲ comes back to the rows. A scene's or an effect's row has no
 * lights of a cue to ride, so ▼ says so (its own editor is the Workbench).
 */

#include <QDateTime>
#include <cmath>

#include "boardtransport.h"
#include "steadyclock.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "surfacelayout.h"
#include "boardcueedit.h"
#include "refinesession.h"
#include "controlmap.h"
#include "qlcchannel.h"
#include "editlive.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
const quint32 kNone = 0xFFFFFFFF;

quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}

/** The open layer as cue @p cueId resolves it (null: not in it). */
bool resolvedLayer(ShowTreeController *st, quint32 cueId, quint32 layerId, ResolvedLayer *out)
{
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(cueId, &rc))
        return false;
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
        if (rl.layerId == layerId)
        {
            *out = rl;
            return true;
        }
    return false;
}
}

BoardTransport::Level BoardTransport::level(quint32 universe) const
{
    const Mode m = mode(universe);
    if (m != ShowTree && m != Build)
        return Level::Cue;
    const auto it = m_open.constFind(universe);
    if (it == m_open.constEnd())
        return Level::Cue;
    bool still = false;
    if (m == ShowTree)
        still = it->cue == editCue() && editLayers().contains(it->layer);
    else
        for (const BuildLayer &b : buildLayers())
            still = still || (b.cueId == it->cue && b.layerId == it->layer);
    if (!still)
        return Level::Cue;
    return it->effect ? Level::Effect : it->colour ? Level::Colour : Level::Layer;
}

bool BoardTransport::levelSource(quint32 universe, quint32 *cue, quint32 *layer, QString *why) const
{
    *cue = kNone;
    *layer = kNone;
    if (mode(universe) == Build)
    {
        const int at = m_build.openLayerIndex ? m_build.openLayerIndex() : -1;
        const QList<BuildLayer> rows = buildLayers();
        if (at < 0 || at >= rows.size())
        {
            if (why != nullptr)
                *why = rows.isEmpty() ? tr("load a Show Tree cue in the Workbench first")
                                      : tr("select a row first (SEL, or ◀ / ▶)");
            return false;
        }
        if (rows.at(at).cueId == kNone)
        {
            if (why != nullptr)
                *why = tr("%1 is not a Show Tree cue's layer: its lights are edited in the Workbench")
                           .arg(rows.at(at).name);
            return false;
        }
        *cue = rows.at(at).cueId;
        *layer = rows.at(at).layerId;
        return true;
    }
    *cue = editCue();
    *layer = m_edit.openLayerId ? m_edit.openLayerId() : kNone;
    if (*cue == kNone)
    {
        if (why != nullptr)
            *why = tr("select a cue in the Show Tree first");
        return false;
    }
    if (*layer == kNone || !editLayers().contains(*layer))
    {
        if (why != nullptr)
            *why = tr("open a layer first (SEL, or ◀ / ▶)");
        return false;
    }
    return true;
}

QString BoardTransport::openLayerName(quint32 universe) const
{
    const Open o = m_open.value(universe);
    return layerName(o.layer, o.cue);
}

quint32 BoardTransport::openLayer(quint32 universe) const
{
    return level(universe) == Level::Layer ? m_open.value(universe).layer : kNone;
}

QList<quint32> BoardTransport::openFixtures(quint32 universe) const
{
    if (level(universe) == Level::Cue)
        return QList<quint32>();
    ShowTreeController *st = m_doc->showTree();
    ResolvedLayer rl;
    if (!resolvedLayer(st, m_open.value(universe).cue, m_open.value(universe).layer, &rl) || rl.target.isOpaque())
        return QList<quint32>();
    return st->targetFixtures(rl.target);
}

quint32 BoardTransport::stripFixture(quint32 universe, int strip) const
{
    if (strip < 0 || level(universe) != Level::Layer)
        return kNone;
    return openFixtures(universe).value(m_layerOffset.value(universe, 0) + strip, kNone);
}

int BoardTransport::fixtureLevel(quint32 universe, quint32 fixtureId) const
{
    const quint32 cue = m_open.value(universe).cue;
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    int pending = 0;
    if (bce != nullptr && bce->pendingFixtureLevel(fixtureId, &pending))
        return pending;
    const Fixture *f = m_doc->fixture(fixtureId);
    const quint32 ch = EditLive::levelChannel(f);
    ShowTreeController *st = m_doc->showTree();
    if (f == nullptr || ch == QLCChannel::invalid() || st == nullptr)
        return -1;
    // What the cue gives it (its exceptions too): its dimmer, else its virtual dimmer's level.
    if (ch == EditLive::VirtualDimmer)
    {
        const auto v = st->cueVirtualDimmers(cue);
        return v.contains(fixtureId) ? v.value(fixtureId).level : -1;
    }
    const QByteArray levels = st->cueLevels(cue).value(fixtureId);
    return int(ch) < levels.size() ? int(uchar(levels.at(int(ch)))) : 0;
}

BoardTransport::StripState BoardTransport::fixtureState(quint32 universe, int strip, quint32 *fromCue) const
{
    if (level(universe) == Level::Colour)
        return colourState(universe, strip, fromCue);
    if (level(universe) == Level::Effect)
    {
        const QList<EffectSetting> all = effectSettings(universe);
        const int i = m_layerOffset.value(universe, 0) + strip;
        if (strip < 0 || i >= all.size())
            return StripState::Spare;
        if (!all.at(i).tracked)
            return StripState::Own;
        if (fromCue != nullptr)
            *fromCue = all.at(i).fromCue;
        return StripState::Tracked;
    }
    const quint32 fid = stripFixture(universe, strip);
    if (fid == kNone)
        return StripState::Spare;
    if (EditLive::levelChannel(m_doc->fixture(fid)) == QLCChannel::invalid())
        return StripState::Nothing;
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    if (bce != nullptr && bce->pendingFixtureLevel(fid, nullptr))
        return StripState::Changed;
    // Anything else of it changed and not stored (its V-Pot: pan, a colour part, zoom...): green too.
    if (bce != nullptr && bce->session()->isActive() && bce->session()->cueId() == m_open.value(universe).cue)
    {
        const Fixture *f = m_doc->fixture(fid);
        const QHash<QPair<int, int>, uchar> w = bce->session()->pendingWrites();
        for (quint32 c = 0; f != nullptr && c < f->channels(); ++c)
            if (w.contains(qMakePair(int(f->universe()), int(f->address() + c))))
                return StripState::Changed;
    }
    // Its level tracked in (D15: the layer is this cue's own, its Dimmer may not be).
    ResolvedLayer rl;
    if (resolvedLayer(m_doc->showTree(), m_open.value(universe).cue, m_open.value(universe).layer, &rl))
    {
        const auto v = rl.values.constFind(KeyDimmer);
        if (v != rl.values.constEnd() && !v->look.none
            && (v->origin == Origin::Tracked || v->origin == Origin::Included))
        {
            if (fromCue != nullptr)
                *fromCue = v->fromCue;
            return StripState::Tracked;
        }
    }
    return StripState::Own;
}

QStringList BoardTransport::fixtureNames(quint32 universe, QStringList *levels) const
{
    const SurfaceLayout l = layoutOf(universe);
    QStringList names;
    if (level(universe) == Level::Colour)
    {
        // The colour's parts, as the Look Editor lists them: R G B, then W A UV.
        static const char *kParts[] = { QT_TR_NOOP("Red"), QT_TR_NOOP("Green"), QT_TR_NOOP("Blue"),
                                        QT_TR_NOOP("White"), QT_TR_NOOP("Amber"), QT_TR_NOOP("UV") };
        const QList<int> parts = colourParts(universe);
        for (int i = 0; i < l.strips().count(); ++i)
        {
            const int part = parts.value(i, -1);
            names << (part >= 0 ? tr(kParts[part]) : QString());
            if (levels == nullptr)
                continue;
            quint32 from = kNone;
            const StripState state = colourState(universe, i, &from);
            *levels << stripMarker(state, part >= 0 ? colourValue(universe, part) : -1, from);
        }
        return names;
    }
    if (level(universe) == Level::Effect)
    {
        // The effect's settings, as the layer page lists them; the lower line their values.
        const QList<EffectSetting> all = effectSettings(universe);
        const int offset = m_layerOffset.value(universe, 0);
        for (int i = 0; i < l.strips().count(); ++i)
        {
            const bool has = offset + i < all.size();
            names << (has ? all.at(offset + i).label : QString());
            if (levels == nullptr)
                continue;
            quint32 from = kNone;
            const StripState state = fixtureState(universe, i, &from);
            *levels << (state == StripState::Tracked ? stripMarker(state, -1, from)
                                                     : has ? all.at(offset + i).text : QString());
        }
        return names;
    }
    for (int i = 0; i < l.strips().count(); ++i)
    {
        const quint32 fid = stripFixture(universe, i);
        const Fixture *f = m_doc->fixture(fid);
        names << (f != nullptr ? f->name() : QString());
        if (levels == nullptr)
            continue;
        quint32 from = kNone;
        const StripState state = fixtureState(universe, i, &from);
        // Its V-Pot's part and value while that is what it turns (boardtransportvpots.cpp).
        *levels << (vpotPartShown(universe, i) ? vpotPartText(universe, i)
                                               : stripMarker(state, f != nullptr ? fixtureLevel(universe, fid) : -1, from));
    }
    return names;
}

void BoardTransport::fixtureMotors(quint32 universe)
{
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    const bool colour = this->level(universe) == Level::Colour;
    const QList<int> parts = colour ? colourParts(universe) : QList<int>();
    const bool effect = this->level(universe) == Level::Effect;
    const QList<EffectSetting> settings = effect ? effectSettings(universe) : QList<EffectSetting>();
    const int offset = m_layerOffset.value(universe, 0);
    for (int i = 0; i < s.count(); ++i)
    {
        if (effect)
        {
            const quint64 ek = keyOf(universe, s.faders.at(i));
            const int at = offset + i < settings.size() ? effectPosition(settings.at(offset + i)) : 0;
            if (!m_touched.contains(ek) && m_sent.value(ek, -1) != at)
                sendMotor(universe, s.faders.at(i), at);
            continue;
        }
        const quint32 fader = s.faders.at(i);
        const quint64 fk = keyOf(universe, fader);
        if (m_touched.contains(fk))
            continue;       // never driven under a hand
        const quint32 fid = colour ? kNone : stripFixture(universe, i);
        const int level = colour ? qMax(0, parts.value(i, -1) >= 0 ? colourValue(universe, parts.at(i)) : 0)
                                 : fid != kNone ? qMax(0, fixtureLevel(universe, fid)) : 0;
        if (m_sent.value(fk, -1) != level)
        {
            sendMotor(universe, fader, level);
        }
    }
}

void BoardTransport::moveFixtureFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value)
{
    const quint32 fader = l.strips().faders.at(strip);
    const quint64 fk = keyOf(universe, fader);
    // Where the hand had it before this move (-1: its first move inside the layer).
    // Where its motor put it, when that is known (motorAt()): a quick push starts there.
    const int motor = motorAt(universe, fader, value);
    const int handBefore = motor >= 0 ? motor : m_handAt.value(fk, -1);
    m_handAt.insert(fk, int(value));
    m_sent.insert(fk, int(value));
    if (designOnly(universe, l, tr("Fader %1").arg(strip + 1)))
        return;
    if (level(universe) == Level::Effect)
    {
        moveEffectFader(universe, l, strip, value, handBefore);
        return;
    }
    const bool colour = level(universe) == Level::Colour;
    const int part = colour ? colourParts(universe).value(strip, -1) : -1;
    const quint32 fid = colour ? pickedLight(universe) : stripFixture(universe, strip);
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    if ((colour ? part < 0 : fid == kNone) || bce == nullptr)
        return;
    /* Picked up first (as a layer ride): a fader that is not where the light
       is waits until it gets there, so a light never jumps. A motor fader
       was sent the level, so its first move is there already. */
    const int now = colour ? colourValue(universe, part) : fixtureLevel(universe, fid);
    if (!m_pickedUp.contains(fk))
    {
        const bool crossed = handBefore >= 0 && ((handBefore <= now + 1 && int(value) >= now)
                                                 || (handBefore >= now - 1 && int(value) <= now));
        if (qAbs(int(value) - now) > 6 && !crossed)
        {
            const qint64 t = m_clock ? m_clock() : SteadyClock::ms();
            if (!m_noJobAt.contains(universe) || t - m_noJobAt.value(universe) >= 2000)
            {
                m_noJobAt.insert(universe, t);
                const Fixture *f = m_doc->fixture(fid);
                emit said(tr("%1: move fader %2 to %3% to pick it up.").arg(l.shortName()).arg(strip + 1)
                              .arg(qRound(now * 100.0 / 255.0)) + (f != nullptr && !colour ? QStringLiteral(" (%1)").arg(f->name()) : QString()));
                // In the Board Log too: a fader that did nothing says why (bench 12-21).
                note(universe, tr("Fader %1 waits for pick-up at %2%").arg(strip + 1).arg(qRound(now * 100.0 / 255.0)));
            }
            return;
        }
        m_pickedUp.insert(fk);
    }
    const QMetaObject::Connection c = connect(bce, &BoardCueEdit::said, this, [this, &l, universe, strip](const QString &text) {
        emit said(tr("%1: %2").arg(l.shortName(), text));
        // Once per word, not once per fader step.
        const QString line = tr("Fader %1: %2").arg(strip + 1).arg(text);
        if (m_faderNote.value(universe) != line)
        {
            m_faderNote.insert(universe, line);
            note(universe, line);
        }
    });
    if (colour)
    {
        // A new mix: the parts not moved start where their faders show them (bench 12-21).
        QList<int> shown;
        if (!bce->pendingColourPart(fid, part, nullptr))
            for (int i = 0; i < 6; ++i)
                shown << colourValue(universe, i, false);
        bce->setColourPart(fid, part, int(value), shown);
    }
    else
        bce->setFixtureLevel(fid, int(value));
    disconnect(c);
}

void BoardTransport::pressFixtureStrip(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    const SurfaceLayout::Strips &s = l.strips();
    const int sel = int(s.sel.indexOf(channel));
    const int strip = qMax(qMax(sel, int(s.mute.indexOf(channel))), int(s.solo.indexOf(channel)));
    if (designOnly(universe, l, (sel >= 0 ? tr("SEL %1") : tr("Strip %1")).arg(strip + 1)))
        return;
    if (level(universe) == Level::Colour)
    {
        emit said(tr("%1: in the colour the strips' keys have no job: ▲ goes back to the lights.").arg(l.shortName()));
        return;
    }
    if (level(universe) == Level::Effect)
    {
        emit said(tr("%1: in the effect the strips' keys have no job: ▲ goes back.").arg(l.shortName()));
        return;
    }
    const quint32 fid = stripFixture(universe, strip);
    if (sel < 0)
    {
        emit said(tr("%1: inside a layer MUTE and SOLO have no job: ▲ goes back to the cue's layers.").arg(l.shortName()));
        return;
    }
    if (fid == kNone)
    {
        emit said(tr("%1: strip %2 has no light.").arg(l.shortName()).arg(strip + 1));
        return;
    }
    // The lit SEL again: up to the cue's layers.
    const int at = m_layerOffset.value(universe, 0) + strip;
    if (m_open.value(universe).pick == at)
    {
        leaveLayer(universe, l);
        return;
    }
    pickLight(universe, l, at);
}

void BoardTransport::pickLight(quint32 universe, const SurfaceLayout &l, int index)
{
    const QList<quint32> fixtures = openFixtures(universe);
    if (index < 0 || index >= fixtures.size())
        return;
    m_open[universe].pick = index;
    const quint32 fid = fixtures.at(index);
    if (ProgrammerController *pc = m_doc->programmer())
        pc->setProgrammerSelection({ fid });
    const Fixture *f = m_doc->fixture(fid);
    const QString name = f != nullptr ? f->name() : QString();
    note(universe, tr("Light %1 of %2 selected: %3").arg(index + 1).arg(fixtures.size()).arg(name));
    emit said(tr("%1: %2 selected (light %3 of %4).").arg(l.shortName(), name).arg(index + 1).arg(fixtures.size()));
    // The picked light's strip on the board (a bank of 8 at a time); the colour's faders follow it.
    const int n = qMax(1, l.strips().count());
    const int offset = m_layerOffset.value(universe, 0);
    if (level(universe) == Level::Layer && (index < offset || index >= offset + n))
        m_layerOffset.insert(universe, (index / n) * n);
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    refresh(universe);
}

bool BoardTransport::enterLayer(quint32 universe, const SurfaceLayout &l)
{
    ShowTreeController *st = m_doc->showTree();
    quint32 cue = kNone, layer = kNone;
    ResolvedLayer rl;
    QString why;
    if (st == nullptr)
        why = tr("select a cue in the Show Tree first");
    else if (!levelSource(universe, &cue, &layer, &why))
        ;   // why says it
    else if (!resolvedLayer(st, cue, layer, &rl))
        why = tr("open a layer first (SEL, or ◀ / ▶)");
    else if (rl.target.isOpaque() || st->targetFixtures(rl.target).isEmpty())
        why = tr("%1 has no lights to put on the faders").arg(layerName(layer, cue));
    else if (!rl.own)
        why = tr("%1 is tracked in from cue %2: ride it and ENTER to make it this cue's own, then go into it")
                  .arg(layerName(layer, cue), stripMarker(StripState::Tracked, -1, rl.fromCue).mid(2));
    if (!why.isEmpty())
    {
        note(universe, tr("▼ refused: %1").arg(why));
        refuse(tr("%1: %2.").arg(l.shortName(), why));
        return true;
    }
    if (BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr)
        bce->setOpenLayer(cue, rl.target);
    Open o;
    o.cue = cue;
    o.layer = layer;
    o.cueOffset = m_layerOffset.value(universe, 0);
    m_open.insert(universe, o);
    m_layerOffset.insert(universe, 0);
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    for (const quint64 k : m_handAt.keys())
        if (quint32(k >> 32) == universe)
            m_handAt.remove(k);
    const int count = int(st->targetFixtures(rl.target).size());
    note(universe, tr("▼ into %1: its %2 lights on the faders").arg(layerName(layer, cue)).arg(count));
    emit said((mode(universe) == Build ? tr("%1: inside %2: a fader a light (%3). ▲ goes back to the Workbench's layers.")
                                       : tr("%1: inside %2: a fader a light (%3). ▲ goes back to the cue's layers."))
                  .arg(l.shortName(), layerName(layer, cue)).arg(count));
    refresh(universe);
    return true;
}

void BoardTransport::leaveLayer(quint32 universe, const SurfaceLayout &l, const QString &why)
{
    if (!m_open.contains(universe))
        return;
    endEffectPick(universe, true);
    const Open o = m_open.take(universe);
    m_layerOffset.insert(universe, o.cueOffset);
    const bool build = mode(universe) == Build;
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    for (const quint64 k : m_handAt.keys())
        if (quint32(k >> 32) == universe)
            m_handAt.remove(k);
    const QString name = layerName(o.layer, o.cue);
    const QString where = build ? tr("the Workbench's layers") : tr("the cue's layers");
    note(universe, why.isEmpty() ? tr("▲ back to %1").arg(where) : tr("Back to %1 (%2)").arg(where, why));
    if (why.isEmpty())
        emit said(tr("%1: back to %2%3.").arg(l.shortName(), where,
                                             name.isEmpty() ? QString() : tr(" (%1 open)").arg(name)));
    refresh(universe);
}

void BoardTransport::checkOpenLevel(quint32 universe)
{
    // Another cue, another mode, the layer gone: back to the cue's layers, said in the Board Log.
    if (m_open.contains(universe) && level(universe) == Level::Cue)
    {
        endEffectPick(universe, true);
        const Open o = m_open.take(universe);
        m_layerOffset.insert(universe, mode(universe) == Build || o.cue == editCue() ? o.cueOffset : 0);
        note(universe, tr("Back to the cue's layers (the cue or its layers changed)"));
    }
}

void BoardTransport::checkBank(quint32 universe)
{
    /* On the second bank a cue with fewer layers was picked: all eight strips
       went blank, as if the board had died, until BANK ◀ (bench walk
       2027-01-02). Build mode does the same in buildChanged(). */
    const int at = m_layerOffset.value(universe, 0);
    if (at == 0 || mode(universe) != ShowTree || level(universe) != Level::Cue)
        return;
    const int count = editCount(universe);
    if (count == 0 || at < count)       // nothing picked yet: a board back after a power cycle keeps its bank
        return;
    m_layerOffset.insert(universe, 0);
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    note(universe, tr("Bank: back to the first (this cue has %1)").arg(count));
}

bool BoardTransport::pressNavKey(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    const bool up = is("up"), down = is("down"), left = is("left"), right = is("right");
    const bool build = mode(universe) == Build;
    if ((mode(universe) != ShowTree && !build) || !(up || down || left || right))
        return false;
    const QString face = up ? QStringLiteral("▲") : down ? QStringLiteral("▼") : left ? QStringLiteral("◀")
                                                                                 : QStringLiteral("▶");
    if (designOnly(universe, l, face))
        return true;
    const bool inside = level(universe) != Level::Cue;
    if (up)
    {
        if (level(universe) == Level::Effect)
            leaveEffect(universe, l);
        else if (level(universe) == Level::Colour)
            leaveColour(universe, l);
        else if (inside)
            leaveLayer(universe, l);
        else if (!build && leaveHit(universe, l))
            ;   // inside a hit: back to its cue
        else
            emit said(build ? tr("%1: already at the Workbench's layers (▼ goes into the selected one).").arg(l.shortName())
                            : tr("%1: already at the cue's layers (▼ goes into the open one).").arg(l.shortName()));
        return true;
    }
    if (down)
    {
        // Deeper a level each ▼: the lights, their colour, the layer's effect.
        const bool hasColour = !colourParts(universe, true).isEmpty();
        const bool hasEffect = !effectSettings(universe, true).isEmpty();
        if (level(universe) == Level::Effect)
            emit said(tr("%1: already in the effect (▲ goes back).").arg(l.shortName()));
        else if (level(universe) == Level::Colour)
        {
            if (hasEffect)
                enterEffect(universe, l);
            else
                emit said(tr("%1: already in the colour (▲ goes back to the lights).").arg(l.shortName()));
        }
        else if (inside && !hasColour && hasEffect)
            enterEffect(universe, l);
        else if (inside)
            enterColour(universe, l);
        else if (!build && m_hitPick.contains(universe) && editHits().contains(m_hitPick.value(universe)))
            enterHit(universe, l, m_hitPick.value(universe));
        else
            enterLayer(universe, l);
        return true;
    }
    const int dir = right ? 1 : -1;
    if (inside)
    {
        const int count = int(openFixtures(universe).size());
        const int at = m_open.value(universe).pick;
        const int next = at < 0 ? (dir > 0 ? 0 : count - 1) : at + dir;
        if (next < 0 || next >= count)
        {
            emit said(tr("%1: no more lights that way.").arg(l.shortName()));
            return true;
        }
        pickLight(universe, l, next);
        return true;
    }
    if (build)
    {
        // The Workbench's rows: the previous / next one selected, as SEL does.
        const int count = int(buildLayers().size());
        const int at = m_build.openLayerIndex ? m_build.openLayerIndex() : -1;
        const int next = at < 0 ? (dir > 0 ? 0 : count - 1) : at + dir;
        if (next < 0 || next >= count)
        {
            emit said(count == 0 ? tr("%1: load something in the Workbench: its layers are the strips.").arg(l.shortName())
                                 : tr("%1: no more layers that way.").arg(l.shortName()));
            return true;
        }
        if (m_build.openLayer)
            m_build.openLayer(next);
        const int n = qMax(1, l.strips().count());
        const int offset = m_layerOffset.value(universe, 0);
        if (next < offset || next >= offset + n)
            m_layerOffset.insert(universe, (next / n) * n);
        const QString name = buildLayers().value(next).name;
        note(universe, tr("Layer %1 selected in the Workbench").arg(name));
        emit said(tr("%1: %2 selected: ▼ puts its lights on the faders.").arg(l.shortName(), name));
        refresh(universe);
        return true;
    }
    // The cue's layers: the previous / next one opened, as SEL does.
    const QList<quint32> layers = editLayers();
    const quint32 open = m_edit.openLayerId ? m_edit.openLayerId() : kNone;
    const int at = int(layers.indexOf(open));
    const int next = at < 0 ? (dir > 0 ? 0 : int(layers.size()) - 1) : at + dir;
    if (next < 0 || next >= layers.size())
    {
        emit said(layers.isEmpty() ? tr("%1: this cue has no layers.").arg(l.shortName())
                                   : tr("%1: no more layers that way.").arg(l.shortName()));
        return true;
    }
    openLayerOf(universe, l, layers.at(next));
    return true;
}

void BoardTransport::openLayerOf(quint32 universe, const SurfaceLayout &l, quint32 layer)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = editCue();
    ResolvedLayer rl;
    if (ProgrammerController *pc = m_doc->programmer())
        if (resolvedLayer(st, cue, layer, &rl))
            pc->setProgrammerSelection(st->targetFixtures(rl.target));
    if (m_edit.openLayer)
        m_edit.openLayer(cue, layer);
    // The opened layer's strip on the board.
    const int index = int(editLayers().indexOf(layer));
    const int n = qMax(1, l.strips().count());
    const int offset = m_layerOffset.value(universe, 0);
    if (index >= 0 && (index < offset || index >= offset + n))
        m_layerOffset.insert(universe, (index / n) * n);
    note(universe, tr("Layer %1 opened").arg(layerName(layer)));
    emit said(tr("%1: %2 open: ▼ puts its lights on the faders.").arg(l.shortName(), layerName(layer)));
    refresh(universe);
}

SurfaceLamps::State BoardTransport::navLamp(quint32 universe, const SurfaceLayout &l, quint32 channel) const
{
    using L = SurfaceLamps;
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    const bool build = mode(universe) == Build;
    if (m_doc->mode() != Doc::Design || (mode(universe) != ShowTree && !build))
        return L::Dark;
    const bool inside = level(universe) != Level::Cue;
    if (is("up"))
        return inside ? L::Live : L::Dark;
    if (is("down"))
    {
        const bool hasEffect = inside && !effectSettings(universe, true).isEmpty();
        if (level(universe) == Level::Effect)
            return L::Dark;
        if (level(universe) == Level::Colour)
            return hasEffect ? L::Live : L::Dark;
        if (inside)
            return colourParts(universe, true).isEmpty() && !hasEffect ? L::Dark : L::Live;
        // Lit when ▼ would go in: an own layer of lights open.
        ShowTreeController *st = m_doc->showTree();
        quint32 cue = kNone, layer = kNone;
        ResolvedLayer rl;
        return st != nullptr && levelSource(universe, &cue, &layer) && resolvedLayer(st, cue, layer, &rl) && rl.own
                       && !rl.target.isOpaque() && !st->targetFixtures(rl.target).isEmpty()
                   ? L::Live : L::Dark;
    }
    const int dir = is("right") ? 1 : is("left") ? -1 : 0;
    if (dir == 0)
        return L::Dark;
    int count = 0, at = -1;
    if (inside)
    {
        count = int(openFixtures(universe).size());
        at = m_open.value(universe).pick;
    }
    else if (build)
    {
        count = int(buildLayers().size());
        at = m_build.openLayerIndex ? m_build.openLayerIndex() : -1;
    }
    else
    {
        const QList<quint32> layers = editLayers();
        count = int(layers.size());
        at = int(layers.indexOf(m_edit.openLayerId ? m_edit.openLayerId() : kNone));
    }
    const int next = at < 0 ? (dir > 0 ? 0 : count - 1) : at + dir;
    return next >= 0 && next < count ? L::Live : L::Dark;
}

SurfaceLamps::State BoardTransport::fixtureKeyLamp(quint32 universe, const SurfaceLayout &l, quint32 channel) const
{
    using L = SurfaceLamps;
    const SurfaceLayout::Strips &s = l.strips();
    const int sel = int(s.sel.indexOf(channel));
    if (sel < 0 || stripFixture(universe, sel) == kNone)
        return L::Dark;     // the Colour level too: its strips' keys have no job     // MUTE, SOLO: no job inside a layer; REC is the store's (editLamp())
    return m_open.value(universe).pick == m_layerOffset.value(universe, 0) + sel ? L::Engaged : L::Live;
}

quint32 BoardTransport::pickedLight(quint32 universe) const
{
    if (level(universe) == Level::Cue)
        return kNone;
    return openFixtures(universe).value(m_open.value(universe).pick, kNone);
}

bool BoardTransport::aimTarget(quint32 *fixtureId) const
{
    for (auto it = m_open.constBegin(); it != m_open.constEnd(); ++it)
        if (level(it.key()) != Level::Cue)
        {
            if (fixtureId != nullptr)
                *fixtureId = pickedLight(it.key());
            return true;
        }
    return false;
}

QList<quint32> BoardTransport::colourFixtures(quint32 universe) const
{
    const quint32 picked = pickedLight(universe);
    return picked != kNone ? QList<quint32>{ picked } : openFixtures(universe);
}

QList<int> BoardTransport::colourParts(quint32 universe, bool anyLevel) const
{
    QList<int> out;
    if (!anyLevel && level(universe) != Level::Colour)
        return out;
    // The parts as the lights have them, in the Look Editor's order: R G B, then W A UV.
    static const int kTypes[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue,
                                  QLCChannel::White, QLCChannel::Amber, QLCChannel::UV };
    for (int part = 0; part < 6; ++part)
        for (quint32 fid : colourFixtures(universe))
        {
            const Fixture *f = m_doc->fixture(fid);
            if (f != nullptr && f->channelNumber(kTypes[part], QLCChannel::MSB, 0) != QLCChannel::invalid())
            {
                out << part;
                break;
            }
        }
    // Mixed with red, green and blue, or not at all (a white-only light has no colour to mix).
    return out.contains(0) && out.contains(1) && out.contains(2) ? out : QList<int>();
}

int BoardTransport::colourValue(quint32 universe, int part, bool withPending) const
{
    // What the first light with that part has.
    for (quint32 fid : colourFixtures(universe))
    {
        const int v = lightColourValue(universe, fid, part, withPending);
        if (v >= 0)
            return v;
    }
    return -1;
}

int BoardTransport::lightColourValue(quint32 universe, quint32 fid, int part, bool withPending, quint32 cue) const
{
    static const int kTypes[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue,
                                  QLCChannel::White, QLCChannel::Amber, QLCChannel::UV };
    if (part < 0 || part > 5)
        return -1;
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    ShowTreeController *st = m_doc->showTree();
    int pending = 0;
    if (cue == kNone)
        cue = m_open.value(universe).cue;
    // A cue's layer turned before it is opened (its V-Pot): the edit's own, whichever layer is open.
    else if (withPending && bce != nullptr && bce->session()->isActive() && bce->session()->cueId() == cue
             && bce->session()->pendingColourPart(fid, part, pending))
        return pending;
    if (withPending && bce != nullptr && bce->pendingColourPart(fid, part, &pending))
        return pending;
    const Fixture *f = m_doc->fixture(fid);
    const quint32 ch = f != nullptr ? f->channelNumber(kTypes[part], QLCChannel::MSB, 0) : QLCChannel::invalid();
    if (ch == QLCChannel::invalid() || st == nullptr)
        return -1;
    /* A light with no dimmer: its colour as the look holds it, before
       its virtual dimmer scales it (CO is the colour, LY its level;
       bench 12-21: the faders showed the dimmed output, and a touch
       mixed from the look's colour, jumping Red and Blue). */
    if (EditLive::levelChannel(f) == EditLive::VirtualDimmer)
    {
        const auto v = st->cueVirtualDimmers(cue);
        if (v.contains(fid))
            return int(v.value(fid).full.value(ch, 0));
    }
    // What the cue gives the light (its exception too).
    const QByteArray levels = st->cueLevels(cue).value(fid);
    return int(ch) < levels.size() ? int(uchar(levels.at(int(ch)))) : 0;
}

BoardTransport::StripState BoardTransport::colourState(quint32 universe, int strip, quint32 *fromCue) const
{
    const int part = colourParts(universe).value(strip, -1);
    if (part < 0)
        return StripState::Spare;
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    // Changed: this part's mix differs from what the cue gives (the mix holds every part).
    const int cue = colourValue(universe, part, false);
    for (quint32 fid : colourFixtures(universe))
    {
        int pending = 0;
        if (bce != nullptr && bce->pendingColourPart(fid, part, &pending) && pending != cue)
            return StripState::Changed;
    }
    ResolvedLayer rl;
    if (resolvedLayer(m_doc->showTree(), m_open.value(universe).cue, m_open.value(universe).layer, &rl))
    {
        const auto v = rl.values.constFind(KeyColour);
        if (v != rl.values.constEnd() && !v->look.none
            && (v->origin == Origin::Tracked || v->origin == Origin::Included))
        {
            if (fromCue != nullptr)
                *fromCue = v->fromCue;
            return StripState::Tracked;
        }
    }
    return StripState::Own;
}

void BoardTransport::enterColour(quint32 universe, const SurfaceLayout &l)
{
    if (colourParts(universe, true).isEmpty())
    {
        emit said(tr("%1: no colour to mix here (no red, green and blue).").arg(l.shortName()));
        return;
    }
    m_open[universe].colour = true;
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    for (const quint64 k : m_handAt.keys())
        if (quint32(k >> 32) == universe)
            m_handAt.remove(k);
    const quint32 fid = pickedLight(universe);
    const QString what = fid != kNone && m_doc->fixture(fid) != nullptr ? m_doc->fixture(fid)->name()
                                                                         : openLayerName(universe);
    note(universe, tr("▼ into the colour of %1").arg(what));
    emit said(tr("%1: %2's colour on the faders, part by part. ▲ goes back to the lights.").arg(l.shortName(), what));
    refresh(universe);
}

void BoardTransport::leaveColour(quint32 universe, const SurfaceLayout &l)
{
    m_open[universe].colour = false;
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    for (const quint64 k : m_handAt.keys())
        if (quint32(k >> 32) == universe)
            m_handAt.remove(k);
    note(universe, tr("▲ back to the lights"));
    emit said(tr("%1: back to %2's lights.").arg(l.shortName(), openLayerName(universe)));
    refresh(universe);
}

/*****************************************************************************
 * The Effect level: the open layer's effect settings on the faders
 *****************************************************************************/

QList<BoardTransport::EffectSetting> BoardTransport::effectSettings(quint32 universe, bool anyLevel) const
{
    if (level(universe) == Level::Cue || (!anyLevel && level(universe) != Level::Effect) || !m_edit.effectSettings)
        return QList<EffectSetting>();
    const Open o = m_open.value(universe);
    return m_edit.effectSettings(o.cue, o.layer);
}

namespace
{
/* A log fader's slowest step above its bottom: the minimum, or a
   thousandth of the top when the minimum is 0 (stopped). */
double logFloor(const BoardTransport::EffectSetting &s)
{
    return s.min > 0.0 ? s.min : s.max / 1000.0;
}
}

int BoardTransport::effectPosition(const EffectSetting &s)
{
    if (s.choices > 1)
        return qBound(0, qRound(s.value * 255.0 / (s.choices - 1)), 255);
    if (s.max <= s.min)
        return 0;
    if (s.logScale && s.min >= 0.0 && s.max > 0.0)
    {
        const double lo = logFloor(s);
        if (s.value <= s.min || s.value <= 0.0)
            return 0;
        if (s.value <= lo)
            return 1;
        return qBound(1, qRound(255.0 * std::log(s.value / lo) / std::log(s.max / lo)), 255);
    }
    return qBound(0, qRound((s.value - s.min) * 255.0 / (s.max - s.min)), 255);
}

double BoardTransport::effectValueAt(const EffectSetting &s, int position)
{
    const double at = qBound(0, position, 255) / 255.0;
    if (s.choices > 1)
        return double(qRound(at * (s.choices - 1)));
    if (s.logScale && s.min >= 0.0 && s.max > s.min)
    {
        if (position <= 0)
            return s.min;
        const double lo = logFloor(s);
        return qBound(s.min, lo * std::pow(s.max / lo, at), s.max);
    }
    return s.min + at * (s.max - s.min);
}

void BoardTransport::moveEffectFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value, int handBefore)
{
    const quint32 fader = l.strips().faders.at(strip);
    const quint64 fk = keyOf(universe, fader);
    const QList<EffectSetting> all = effectSettings(universe);
    const int i = m_layerOffset.value(universe, 0) + strip;
    if (i >= all.size() || !m_edit.setEffectSetting)
        return;
    const EffectSetting &set = all.at(i);
    // A setting moved on the jog's new effect: that effect is kept, as ENTER would.
    endEffectPick(universe, true);
    // Picked up first, as a light's fader: the setting never jumps.
    const int now = effectPosition(set);
    if (!m_pickedUp.contains(fk))
    {
        const bool crossed = handBefore >= 0 && ((handBefore <= now + 1 && int(value) >= now)
                                                 || (handBefore >= now - 1 && int(value) <= now));
        if (qAbs(int(value) - now) > 6 && !crossed)
        {
            const qint64 t = m_clock ? m_clock() : SteadyClock::ms();
            if (!m_noJobAt.contains(universe) || t - m_noJobAt.value(universe) >= 2000)
            {
                m_noJobAt.insert(universe, t);
                emit said(tr("%1: move fader %2 to where %3 is (%4) to pick it up.")
                              .arg(l.shortName()).arg(strip + 1).arg(set.label, set.text));
            }
            return;
        }
        m_pickedUp.insert(fk);
    }
    const double to = effectValueAt(set, int(value));
    const Open o = m_open.value(universe);
    if (m_edit.setEffectSetting(o.cue, o.layer, set.key, set.param, to))
        note(universe, tr("%1 set from fader %2").arg(set.label).arg(strip + 1));
    refresh(universe);
}

void BoardTransport::enterEffect(quint32 universe, const SurfaceLayout &l)
{
    const int count = int(effectSettings(universe, true).size());
    if (count == 0)
    {
        emit said(tr("%1: no effect on this layer.").arg(l.shortName()));
        return;
    }
    Open &o = m_open[universe];
    o.effect = true;
    o.lightOffset = m_layerOffset.value(universe, 0);
    m_layerOffset.insert(universe, 0);
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    for (const quint64 k : m_handAt.keys())
        if (quint32(k >> 32) == universe)
            m_handAt.remove(k);
    note(universe, tr("▼ into the effect of %1: %2 settings").arg(openLayerName(universe)).arg(count));
    emit said(tr("%1: %2's effect on the faders, setting by setting (a change is this cue's own). ▲ goes back.")
                  .arg(l.shortName(), openLayerName(universe)));
    refresh(universe);
}

void BoardTransport::leaveEffect(quint32 universe, const SurfaceLayout &l)
{
    endEffectPick(universe, true);      // the jog's swap stays (UNDO still takes it back)
    Open &o = m_open[universe];
    o.effect = false;
    m_layerOffset.insert(universe, o.lightOffset);
    for (const quint64 k : m_pickedUp.values())
        if (quint32(k >> 32) == universe)
            m_pickedUp.remove(k);
    for (const quint64 k : m_handAt.keys())
        if (quint32(k >> 32) == universe)
            m_handAt.remove(k);
    note(universe, tr("▲ back from the effect"));
    emit said(o.colour ? tr("%1: back to %2's colour.").arg(l.shortName(), openLayerName(universe))
                       : tr("%1: back to %2's lights.").arg(l.shortName(), openLayerName(universe)));
    refresh(universe);
}
