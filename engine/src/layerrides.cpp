/*
  Q Light Controller Plus
  layerrides.cpp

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

#include <QMap>

#include "layerrides.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "inputoutputmap.h"
#include "showtreemodel.h"
#include "fadechannel.h"
#include "qlcchannel.h"
#include "editlive.h"
#include "qlcpalette.h"
#include "universe.h"
#include "function.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
const quint32 kInvalid = 0xFFFFFFFF;

/** The dimmer a ride moves on @p f (invalid: none; EditLive::VirtualDimmer:
 *  its colour emitters): as Edit Live's Store writes a Dimmer look. */
quint32 dimmerOf(const Fixture *f)
{
    return EditLive::levelChannel(f);
}
}

LayerRides::LayerRides(Doc *doc, EditLive *editLive, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_editLive(editLive)
    , m_layer(doc, Universe::SimpleDesk, FadeChannel::Override, QStringLiteral("Layer rides"))
    , m_cue(kInvalid)
{
    Q_ASSERT(doc != nullptr);
    Q_ASSERT(editLive != nullptr);
    // A ride is not the show until Store: a Show-only fixture stays safe.
    m_layer.setHoldsShowOnly(true);
    connect(m_doc, &Doc::modeChanged, this, [this]() {
        drop(tr("mode switch"));
        m_cue = stageCue();
    });
    // Rehearsal to Operate: Doc::mode() was Operate all along.
    connect(m_doc, &Doc::rehearsalModeChanged, this, [this]() {
        if (m_doc->isLocked())
            drop(tr("mode switch"));
    });
    connect(m_doc, &Doc::clearing, this, [this]() {
        drop();
        m_cue = kInvalid;
    });
    if (ShowTreeController *st = m_doc->showTree())
    {
        connect(st, &ShowTreeController::hitArmingChanged, this, &LayerRides::checkCue);
        connect(st, &ShowTreeController::previewChanged, this, &LayerRides::checkCue);
        // Queued: a layer deleted or the cue cut is seen once the edit is done.
        connect(st, &ShowTreeController::changed, this, &LayerRides::treeChanged, Qt::QueuedConnection);
    }
}

LayerRides::~LayerRides()
{
    m_layer.clear();
}

void LayerRides::connectSources()
{
    if (m_sourcesConnected)
        return;
    // ALL OFF (the OutputRuleKeeper is made after the Control Map).
    if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
    {
        connect(rules, &OutputRuleKeeper::emergencyStopStruck, this, [this](quint32) { drop(tr("ALL OFF")); });
        m_sourcesConnected = true;
    }
}

/*****************************************************************************
 * The cue on stage
 *****************************************************************************/

quint32 LayerRides::stageCue() const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return kInvalid;
    if (!liveIsStage())
        return st->previewedCue();
    return m_editLive.isNull() ? kInvalid : m_editLive->liveCue();
}

bool LayerRides::liveIsStage() const
{
    if (m_doc->mode() != Doc::Design)
        return true;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return true;
    // Design: the cue previewed (dark or not) is what shows; held by a run, the run.
    const ShowTreeController::PreviewState ps = st->previewState();
    return !((ps == ShowTreeController::PreviewState::Playing || ps == ShowTreeController::PreviewState::Dark)
             && st->cue(st->previewedCue()) != nullptr);
}

qreal LayerRides::masterOf(quint32 cueId) const
{
    // The preview plays the cue's scenes, not its list: no master over it.
    return liveIsStage() && !m_editLive.isNull() ? m_editLive->listIntensityOf(cueId) : 1.0;
}

void LayerRides::checkCue()
{
    const quint32 now = stageCue();
    if (now == m_cue)
        return;
    if (m_cue != kInvalid)
        drop(now == kInvalid ? tr("stop") : liveIsStage() ? tr("GO") : tr("another cue"));
    m_cue = now;
}

QString LayerRides::layerName(quint32 layerId) const
{
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(m_cue, &rc))
        return QString();
    for (const ResolvedLayer &rl : rc.layers)
        if (rl.layerId == layerId)
            return rl.name.isEmpty() ? st->targetLabel(rl.target) : rl.name;
    return QString();
}

QList<quint32> LayerRides::layerFixtures(quint32 layerId) const
{
    QList<quint32> out;
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(stageCue(), &rc))
        return out;
    for (const ResolvedLayer &rl : rc.layers)
    {
        if (rl.layerId != layerId || rl.target.isOpaque())
            continue;
        for (quint32 fid : st->targetFixtures(rl.target))
        {
            const Fixture *f = m_doc->fixture(fid);
            if (f != nullptr && f->isPatched() && dimmerOf(f) != QLCChannel::invalid() && !out.contains(fid))
                out << fid;
        }
        break;
    }
    return out;
}

bool LayerRides::seed(quint32 layerId, Ride *out) const
{
    out->fixtures = layerFixtures(layerId);
    if (out->fixtures.isEmpty())
        return false;
    // Picked up at what is on stage now: the first move never jumps.
    InputOutputMap *iom = m_doc->inputOutputMap();
    QHash<quint32, QByteArray> frames;
    out->scale = masterOf(stageCue());
    QHash<quint32, ShowTreeController::VirtualDimmer> virtuals;
    bool virtualsRead = false;
    for (quint32 fid : std::as_const(out->fixtures))
    {
        const Fixture *f = m_doc->fixture(fid);
        const quint32 ch = dimmerOf(f);
        if (ch == EditLive::VirtualDimmer)
        {
            /* No dimmer: the level its look's Dimmer gives it, under the
               list master (what a dimmer at that look would show). */
            if (!virtualsRead)
            {
                if (ShowTreeController *st = m_doc->showTree())
                    virtuals = st->cueVirtualDimmers(stageCue());
                virtualsRead = true;
            }
            const auto vd = virtuals.constFind(fid);
            out->channel.insert(fid, ch);
            if (vd == virtuals.constEnd())
            {
                /* No colour of the cue's own on it. Pixels an effect alone
                   lights play at the level it works from, and a ride scales
                   that: read as 0, their strip said 0% under a moving meter
                   and the first touch put them out (bench walk 2027-01-02).
                   With no effect on it either: dark, at 0. */
                const uchar from = uchar(effectBase(layerId, out->scale));
                out->full.insert(fid, QHash<quint32, uchar>());
                out->base.insert(fid, isEffectOnEmitters(f) ? from : uchar(0));
                out->under.insert(fid, from);
                continue;
            }
            out->full.insert(fid, vd->full);
            const uchar level = uchar(qBound(0, qRound(vd->level * out->scale), 255));
            out->base.insert(fid, level);
            out->under.insert(fid, level);
            continue;
        }
        if (!frames.contains(f->universe()))
        {
            Universe *u = iom->universe(f->universe());
            frames.insert(f->universe(), u != nullptr ? u->preGMValues() : QByteArray());
        }
        const QByteArray &frame = frames[f->universe()];
        const int addr = int(f->address() + ch);
        out->channel.insert(fid, ch);
        out->base.insert(fid, addr < frame.size() ? uchar(frame.at(addr)) : uchar(0));
    }
    out->name = layerName(layerId);
    return true;
}

int LayerRides::level(quint32 layerId) const
{
    if (m_cue == stageCue() && m_rides.contains(layerId) && m_rides.value(layerId).value >= 0)
        return m_rides.value(layerId).value;
    Ride r;
    if (!seed(layerId, &r))
        return -1;
    /* Under an effect the stage is wherever its flicker is this frame, and a
       fader read again (a hit fired, any refresh) jumped there. The level the
       effect works from stays put. */
    int steady = -1;
    int top = 0;
    for (auto it = r.base.constBegin(); it != r.base.constEnd(); ++it)
    {
        int v = it.value();
        const quint32 ch = r.channel.value(it.key());
        const Fixture *f = m_doc->fixture(it.key());
        Universe *u = ch == EditLive::VirtualDimmer || f == nullptr
                      ? nullptr : m_doc->inputOutputMap()->universe(f->universe());
        if (u != nullptr && u->isEffectOn(it.key(), ch))
        {
            if (steady < 0)
                steady = effectBase(layerId, masterOf(stageCue()));
            v = steady;
        }
        top = qMax(top, v);
    }
    return top;
}

bool LayerRides::isEffectOnEmitters(const Fixture *f) const
{
    Universe *u = f != nullptr ? m_doc->inputOutputMap()->universe(f->universe()) : nullptr;
    if (u != nullptr)
        for (quint32 e : QLCPalette::virtualDimmerChannels(f))
            if (u->isEffectOn(f->id(), e))
                return true;
    return false;
}

int LayerRides::effectBase(quint32 layerId, qreal master) const
{
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st != nullptr && st->resolvedCue(stageCue(), &rc))
        for (const ResolvedLayer &rl : rc.layers)
            if (rl.layerId == layerId)
            {
                const int dim = QLCPalette::lookDimmerValue(m_doc, ShowTreeController::scenePalettes(rl));
                if (dim >= 0)
                    return qBound(0, qRound(dim * master), 255);
                break;
            }
    // No Dimmer look: an effect works from full.
    return qBound(0, qRound(255 * master), 255);
}

QList<quint32> LayerRides::riddenLayers() const
{
    QList<quint32> out;
    for (quint32 id : m_order)
        if (m_rides.value(id).value >= 0)
            out << id;
    return out;
}

bool LayerRides::hasRides() const
{
    return !riddenLayers().isEmpty();
}

bool LayerRides::isPending(quint32 layerId) const
{
    const auto it = m_rides.constFind(layerId);
    if (it == m_rides.constEnd() || it->value < 0)
        return false;
    for (uchar b : it->base)
        if (int(b) != it->value)
            return true;
    return false;
}

bool LayerRides::hasPending() const
{
    for (const Ride &r : m_rides)
    {
        if (r.value < 0)
            continue;
        for (uchar b : r.base)
            if (int(b) != r.value)
                return true;
    }
    return false;
}

/*****************************************************************************
 * Riding
 *****************************************************************************/

bool LayerRides::ride(quint32 layerId, uchar value, quint32 universe, quint32 channel, bool *sendBack,
                      int faderAt)
{
    if (sendBack != nullptr)
        *sendBack = false;
    connectSources();
    checkCue();
    if (m_cue == kInvalid)
    {
        emit message(m_doc->mode() == Doc::Design ? tr("Select a cue to ride its layers.")
                                                  : tr("No cue is running: a layer ride needs a cue on stage."));
        return false;
    }
    if (!m_rides.contains(layerId))
    {
        Ride r;
        if (!seed(layerId, &r))
        {
            const QString name = layerName(layerId);
            emit message(name.isEmpty() ? tr("That layer is not in this cue.")
                                        : tr("%1 has no dimmer to ride.").arg(name));
            return false;
        }
        m_rides.insert(layerId, r);
        connectMaster();
    }
    Ride &r = m_rides[layerId];
    // Pick-up (Q299): a fader waits until it meets the level the layer plays.
    if (universe != UINT_MAX)
    {
        int current = r.value;
        if (current < 0)
            current = level(layerId);       // where its motor was sent
        FaderPickup &pick = m_pickups[(quint64(universe) << 32) | channel];
        pick.setSource(universe, channel);
        pick.setFact(m_doc->inputOutputMap()->faderFact(universe, channel));
        if (faderAt >= 0)
            pick.setLast(faderAt);      // its first report is a move from there, not where it stood
        if (!pick.accept(value, current, sendBack))
        {
            emit message(FaderPickup::hintText(r.name, qRound(current * 100.0 / 255.0)));
            return false;
        }
    }
    if (r.value == int(value))
        return true;
    r.value = value;
    if (!m_order.contains(layerId))
        m_order << layerId;
    push();
    emit changed();
    return true;
}

void LayerRides::connectMaster()
{
    if (!m_masterConnections.isEmpty() || !liveIsStage())
        return;
    ShowTreeController *st = m_doc->showTree();
    quint32 cue = m_cue;
    for (int depth = 0; depth < 2 && st != nullptr && cue != kInvalid; ++depth)
    {
        const CueList *list = st->listOfCue(cue);
        if (list == nullptr)
            break;
        // A list master moved: the rides follow it, as Edit Live's trims do.
        if (Function *chaser = m_doc->function(list->chaser))
            m_masterConnections << connect(chaser, &Function::attributeChanged, this, [this](int, qreal) { push(); });
        quint32 parent = kInvalid;
        cue = st->isSubCue(cue, &parent) ? parent : kInvalid;
    }
}

void LayerRides::push()
{
    const qreal now = masterOf(m_cue);
    // A fixture two layers ride: the one moved last.
    QMap<quint64, OutputLayer::Level> byChannel;
    for (quint32 id : std::as_const(m_order))
    {
        const Ride &r = m_rides.value(id);
        if (r.value < 0)
            continue;
        const int out = qBound(0, qRound(r.scale > 0.0 ? r.value * now / r.scale : r.value * now), 255);
        for (quint32 fid : r.fixtures)
        {
            const quint32 ch = r.channel.value(fid);
            if (ch == EditLive::VirtualDimmer)
            {
                const Fixture *f = m_doc->fixture(fid);
                const int base = r.under.value(fid);
                for (quint32 e : QLCPalette::virtualDimmerChannels(f))
                {
                    OutputLayer::Level l { fid, e, 0 };
                    if (base > 0)
                    {
                        /* What is on its emitters, times the ride over the
                           level it was picked up at: a colour effect keeps
                           moving, and a list master moved after is in both. */
                        l.scale = float(r.value) / float(base);
                    }
                    else
                    {
                        // From black there is nothing to scale: the cue's colour at the ride.
                        l.value = uchar(qBound(0, qRound(r.full.value(fid).value(e) * out / 255.0), 255));
                    }
                    byChannel.insert((quint64(fid) << 32) | e, l);
                }
                continue;
            }
            byChannel.insert((quint64(fid) << 32) | ch, OutputLayer::Level { fid, ch, uchar(out) });
        }
    }
    m_layer.set(byChannel.values());
}

/*****************************************************************************
 * Store and drop
 *****************************************************************************/

bool LayerRides::store(QString *why, bool atSource)
{
    checkCue();
    if (!hasPending())
    {
        if (why != nullptr)
            *why = tr("Nothing to store.");
        return false;
    }
    QList<EditLive::RideLevel> levels;
    for (quint32 id : std::as_const(m_order))
    {
        const Ride &r = m_rides.value(id);
        if (r.value < 0)
            continue;
        for (quint32 fid : r.fixtures)
        {
            EditLive::RideLevel l;
            l.fixture = fid;
            l.layer = id;
            l.from = r.base.value(fid);
            l.to = uchar(r.value);
            l.scale = r.scale;
            levels << l;
        }
    }
    if (m_editLive.isNull() || !m_editLive->storeRide(m_cue, levels, why, !atSource))
        return false;
    // Stored: held on stage until the cue changes, not pending any more.
    for (Ride &r : m_rides)
        if (r.value >= 0)
            for (quint32 fid : r.fixtures)
                r.base.insert(fid, uchar(r.value));
    // In Design the preview plays the stored look now: never scaled twice.
    if (reseatVirtual())
        push();
    emit stored(m_editLive->lastNote());
    emit changed();
    return true;
}

void LayerRides::drop(const QString &reason)
{
    if (m_rides.isEmpty() && m_pickups.isEmpty())
        return;
    QStringList moved;
    for (quint32 id : std::as_const(m_order))
    {
        const Ride &r = m_rides.value(id);
        bool off = false;
        for (uchar b : r.base)
            off = off || (r.value >= 0 && int(b) != r.value);
        if (off)
            moved << r.name;
    }
    const bool had = hasRides();
    m_layer.clear();
    for (const QMetaObject::Connection &c : std::as_const(m_masterConnections))
        disconnect(c);
    m_masterConnections.clear();
    m_rides.clear();
    m_order.clear();
    // A held fader is not followed until it is picked up again.
    m_pickups.clear();
    if (!moved.isEmpty() && !reason.isEmpty())
        emit dropped(moved, reason);
    if (had)
        emit changed();
}

void LayerRides::forgetFaders(quint32 universe)
{
    for (const quint64 k : m_pickups.keys())
        if (quint32(k >> 32) == universe)
            m_pickups.remove(k);
}

void LayerRides::treeChanged()
{
    if (m_rides.isEmpty())
        return;
    // A ridden layer that left the cue (deleted, released, retargeted) lets go.
    QList<quint32> gone;
    for (auto it = m_rides.constBegin(); it != m_rides.constEnd(); ++it)
        if (layerFixtures(it.key()) != it.value().fixtures)
            gone << it.key();
    for (quint32 id : std::as_const(gone))
    {
        m_rides.remove(id);
        m_order.removeAll(id);
    }
    // The preview plays an edit at once: what is under a virtual dimmer too.
    const bool reseated = reseatVirtual();
    if (gone.isEmpty() && !reseated)
        return;
    push();
    if (!gone.isEmpty())
        emit changed();
}

bool LayerRides::reseatVirtual()
{
    /* Only the Design preview: it plays an edit of the cue at once (the
       running cue in Operate plays it from its next GO), so the level under
       a virtual dimmer ride is the look's as it is now. */
    if (liveIsStage() || m_cue == kInvalid)
        return false;
    QHash<quint32, ShowTreeController::VirtualDimmer> virtuals;
    bool read = false, moved = false;
    for (auto ride = m_rides.begin(); ride != m_rides.end(); ++ride)
    {
        Ride &r = ride.value();
        int from = -1;
        for (auto it = r.under.begin(); it != r.under.end(); ++it)
        {
            if (!read)
            {
                if (ShowTreeController *st = m_doc->showTree())
                    virtuals = st->cueVirtualDimmers(m_cue);
                read = true;
            }
            const auto vd = virtuals.constFind(it.key());
            if (vd == virtuals.constEnd() && from < 0)
                from = effectBase(ride.key(), r.scale);     // as seed()
            const uchar now = uchar(vd != virtuals.constEnd() ? qBound(0, qRound(vd->level * r.scale), 255) : from);
            if (vd != virtuals.constEnd())
                r.full.insert(it.key(), vd->full);
            if (now != it.value())
            {
                it.value() = now;
                moved = true;
            }
        }
    }
    return moved;
}
