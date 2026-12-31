/*
  Q Light Controller Plus
  boardtransporthits.cpp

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
 * A cue's hits on the board (Show Tree mode, the cue's level; owner
 * 2026-12-24: "should hits get a fader when paged over? like so it can be
 * selected and descended on .. probably a different color strip"):
 *
 *  - After the cue's layers, a strip a hit (the cue's own, H1 first), its
 *    backlight yellow, the upper line "H1 Stab", the lower its level.
 *  - SEL picks it (SEL lit); SEL again or ▼ goes into it: the hit selected
 *    in the Show Tree, so its layers are the strips. ▲ there goes back to
 *    its cue.
 *  - The fader sets its level without firing it (a hit has a lifetime: it
 *    shows only when fired): every layer of the hit up or down together,
 *    pending (green, "*") until ENTER stores it, as a layer's ride. A
 *    hazard in the hit is left as it is.
 *  - SOLO fires it alone: the cue's own layers muted in the preview while
 *    it plays, back when it ends (or SOLO again). The preview holds the
 *    machinery and the hazards, so a hazard hit never fires past arming.
 *  - MUTE cuts it at once and, while lit, a press fires nothing.
 *
 * All of it is an edit: Design only, as the layers' strips; nothing but
 * ENTER's store is saved.
 */

#include "boardtransport.h"
#include "steadyclock.h"
#include "showtreecontroller.h"
#include "surfacelayout.h"
#include "fixturerest.h"
#include "controlmap.h"
#include "editlive.h"
#include "fixture.h"
#include "doc.h"

#include <QDateTime>

using namespace ShowTree;

namespace
{
const quint32 kNone = 0xFFFFFFFF;

bool isHitId(const ShowTreeController *st, quint32 id)
{
    const CueList *l = st != nullptr ? st->listOfCue(id) : nullptr;
    return l != nullptr && l->looks && l->cue(id) != nullptr;
}
}

QList<quint32> BoardTransport::editHits() const
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = editCue();
    if (st == nullptr || cue == kNone || isHitId(st, cue))
        return QList<quint32>();
    return st->hitsAt(HitScope::Cue, cue);
}

quint32 BoardTransport::stripHit(quint32 universe, int strip) const
{
    if (mode(universe) != ShowTree || strip < 0 || level(universe) != Level::Cue)
        return kNone;
    const int i = m_layerOffset.value(universe, 0) + strip - int(editLayers().size());
    if (i < 0)
        return kNone;
    const QList<quint32> hits = editHits();
    return i < hits.size() ? hits.at(i) : kNone;
}

QList<quint32> BoardTransport::hitFixtures(quint32 hitId) const
{
    QList<quint32> out;
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(hitId, &rc))
        return out;
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
    {
        if (rl.target.isOpaque())
            continue;
        for (quint32 fid : st->targetFixtures(rl.target))
        {
            const Fixture *f = m_doc->fixture(fid);
            // A hazard keeps its own level here (how a hazard rides a fader is its own rule).
            if (f == nullptr || out.contains(fid) || FixtureRest::isHazard(f)
                || EditLive::levelChannel(f) == QLCChannel::invalid())
                continue;
            out << fid;
        }
    }
    return out;
}

QHash<quint32, int> BoardTransport::hitStoredLevels(quint32 hitId) const
{
    QHash<quint32, int> out;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return out;
    const QList<quint32> fixtures = hitFixtures(hitId);
    if (fixtures.isEmpty())
        return out;
    const QHash<quint32, QByteArray> levels = st->cueLevels(hitId, QSet<quint32>(fixtures.begin(), fixtures.end()));
    QHash<quint32, ShowTreeController::VirtualDimmer> virtuals;
    bool virtualsRead = false;
    for (quint32 fid : fixtures)
    {
        const Fixture *f = m_doc->fixture(fid);
        const quint32 ch = EditLive::levelChannel(f);
        if (ch == EditLive::VirtualDimmer)
        {
            if (!virtualsRead)
            {
                virtuals = st->cueVirtualDimmers(hitId);
                virtualsRead = true;
            }
            out.insert(fid, virtuals.contains(fid) ? virtuals.value(fid).level : 0);
            continue;
        }
        const QByteArray b = levels.value(fid);
        out.insert(fid, int(ch) < b.size() ? int(uchar(b.at(int(ch)))) : 0);
    }
    return out;
}

int BoardTransport::hitLevel(quint32 hitId) const
{
    if (m_hitRides.contains(hitId))
        return m_hitRides.value(hitId);
    const QHash<quint32, int> levels = hitStoredLevels(hitId);
    if (levels.isEmpty())
        return -1;
    int top = 0;
    for (int v : levels)
        top = qMax(top, v);
    return top;
}

QString BoardTransport::hitMarker(quint32 universe, int strip) const
{
    // The upper line is the hit as the tree names it ("H1 Stab"): the lower its level.
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = stripHit(universe, strip);
    if (st == nullptr || hit == kNone)
        return QString();
    if (st->isPreviewHitMuted(hit))
        return tr("MUTE");
    /* The one the Fire Hit key fires next (owner 2026-12-26: "we might need
       to highlight which it is about to go on next drop"): its key's name in
       place of its level, which its fader still shows. A key light can't be
       dimmed in Mackie Control (off, flashing or on), and the X-Touch's
       inverted line never showed (bench XB11). */
    const QString key = st->nextHitToFire() == hit ? fireHitKeyName(universe) : QString();
    const int level = hitLevel(hit);
    if (key.isEmpty() && level < 0)
        return tr("NoDim");
    QString text = !key.isEmpty() ? key : QStringLiteral("%1%").arg(qRound(level * 100.0 / 255.0));
    if (m_hitRides.contains(hit))
        text += QLatin1Char('*');
    return text;
}

QString BoardTransport::fireHitFace(quint32 universe) const
{
    ControlMap *cm = m_doc->controlMap();
    const SurfaceLayout l = layoutOf(universe);
    if (cm == nullptr || !l.isValid())
        return QString();
    for (const ControlMap::Binding &b : cm->fireHitControls())
        if (b.universe == universe)
        {
            const QString face = l.faceHeardOn(b.channel).trimmed().toUpper();
            if (!face.isEmpty())
                return face.left(5);
        }
    return QString();
}

QString BoardTransport::fireHitKeyName(quint32 universe) const
{
    const QString face = fireHitFace(universe);
    if (!face.isEmpty())
        return face;
    ControlMap *cm = m_doc->controlMap();
    return cm != nullptr && !cm->fireHitControls().isEmpty() ? tr("NEXT") : QString();
}

QString BoardTransport::nextHitText(quint32 universe) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || !isEditMode(mode(universe)))
        return QString();
    const quint32 hit = st->nextHitToFire();
    const QString key = hit != kNone ? fireHitKeyName(universe) : QString();
    if (key.isEmpty())
        return QString();
    // A cue's hit by its number ("H2"); any other by its name, as the display can show it.
    QString which = st->hitNumber(hit);
    if (which.isEmpty())
        which = st->hitName(hit).simplified();
    return (key + QLatin1Char(' ') + which).left(10);
}

void BoardTransport::moveHitFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value)
{
    const quint32 hit = stripHit(universe, strip);
    ShowTreeController *st = m_doc->showTree();
    if (hit == kNone || st == nullptr)
        return;
    if (hitFixtures(hit).isEmpty())
    {
        const qint64 now = m_clock ? m_clock() : SteadyClock::ms();
        if (!m_noJobAt.contains(universe) || now - m_noJobAt.value(universe) >= 2000)
        {
            m_noJobAt.insert(universe, now);
            emit said(tr("%1: fader %2: %3 has no level for the fader (no dimmer or colour, or only hazards).")
                          .arg(l.shortName()).arg(strip + 1).arg(st->hitName(hit)));
        }
        return;
    }
    const bool first = !m_hitRides.contains(hit);
    if (first && hitLevel(hit) == int(value))
        return;
    m_hitRides.insert(hit, int(value));
    m_hitCue = hitsCue();
    if (first)
    {
        note(universe, tr("Fader %1: hit %2 %3 set, not fired (ENTER stores it)")
                           .arg(strip + 1).arg(st->hitNumber(hit), st->hitName(hit)));
        emit said(tr("%1: %2 %3 at %4%: set, not fired. ENTER stores it; SOLO plays it to see.")
                      .arg(l.shortName(), st->hitNumber(hit), st->hitName(hit))
                      .arg(qRound(value * 100.0 / 255.0)));
    }
    refresh(universe);
}

quint32 BoardTransport::hitsCue() const
{
    const ShowTreeController *st = m_doc->showTree();
    const quint32 cue = editCue();
    quint32 under = kNone;
    if (st != nullptr && cue != kNone && isHitId(st, cue) && st->hitScope(cue, &under) == HitScope::Cue)
        return under;
    return cue;
}

void BoardTransport::dropHitRides(const QString &reason)
{
    if (m_hitRides.isEmpty())
        return;
    const QHash<quint32, int> rides = m_hitRides;
    m_hitRides.clear();
    m_hitCue = kNone;
    if (reason.isEmpty())
        return;
    const ShowTreeController *st = m_doc->showTree();
    QStringList names;
    for (auto it = rides.constBegin(); it != rides.constEnd(); ++it)
        if (isHitId(st, it.key()) && hitLevel(it.key()) != it.value())
            names << (st->hitNumber(it.key()) + QLatin1Char(' ') + st->hitName(it.key())).trimmed();
    names.sort();
    ridesDropped(names, reason);
}

void BoardTransport::followHitRides()
{
    /* 0.7 review E4 (12-29): a level tried on a hit's fader stayed set when
       the selection moved on, and the next ENTER, in another cue, wrote it. */
    if (!m_hitRides.isEmpty() && hitsCue() != m_hitCue)
        dropHitRides(tr("another cue"));
}

bool BoardTransport::storeHitRides(QStringList *notes, QStringList *refused)
{
    if (m_hitRides.isEmpty())
        return false;
    ShowTreeController *st = m_doc->showTree();
    EditLive *live = m_doc->controlMap() != nullptr ? m_doc->controlMap()->editLive() : nullptr;
    const QHash<quint32, int> rides = m_hitRides;
    m_hitRides.clear();
    m_hitCue = kNone;
    for (auto it = rides.constBegin(); it != rides.constEnd(); ++it)
    {
        const quint32 hit = it.key();
        const QHash<quint32, int> was = hitStoredLevels(hit);
        int top = 0;
        for (int v : was)
            top = qMax(top, v);
        /* Every light of the hit up or down together: kept in proportion
           (a light at half the top stays at half), from 0 each to the
           fader's level. */
        QList<EditLive::RideLevel> levels;
        ResolvedCue rc;
        if (st != nullptr && st->resolvedCue(hit, &rc))
            for (const ResolvedLayer &rl : std::as_const(rc.layers))
                for (quint32 fid : st->targetFixtures(rl.target))
                {
                    if (!was.contains(fid))
                        continue;
                    bool done = false;
                    for (const EditLive::RideLevel &r : std::as_const(levels))
                        done = done || r.fixture == fid;
                    if (done)
                        continue;
                    EditLive::RideLevel r;
                    r.fixture = fid;
                    r.layer = rl.layerId;
                    r.from = uchar(was.value(fid));
                    r.to = uchar(top > 0 ? qBound(0, qRound(was.value(fid) * double(it.value()) / top), 255)
                                         : it.value());
                    levels << r;
                }
        QString why;
        const QString name = st != nullptr ? st->hitNumber(hit) + QLatin1Char(' ') + st->hitName(hit) : QString();
        if (live != nullptr && !levels.isEmpty() && live->storeRide(hit, levels, &why, true))
            *notes << tr("%1 stored at %2%.").arg(name.trimmed()).arg(qRound(it.value() * 100.0 / 255.0));
        else
            *refused << (why.isEmpty() ? tr("%1 not stored.").arg(name.trimmed()) : why);
    }
    return true;
}

void BoardTransport::pressHitStrip(quint32 universe, const SurfaceLayout &l, int strip, int key)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = stripHit(universe, strip);
    if (st == nullptr || hit == kNone)
        return;
    const QString name = (st->hitNumber(hit) + QLatin1Char(' ') + st->hitName(hit)).trimmed();
    if (key == 0)       // SEL
    {
        if (m_hitPick.value(universe, kNone) == hit)
        {
            enterHit(universe, l, hit);
            return;
        }
        m_hitPick.insert(universe, hit);
        note(universe, tr("SEL %1: hit %2 picked").arg(strip + 1).arg(name));
        emit said(tr("%1: %2 picked: SEL again or ▼ goes into it, SOLO plays it alone, the fader sets its level.")
                      .arg(l.shortName(), name));
    }
    else if (key == 1)  // MUTE
    {
        const bool on = !st->isPreviewHitMuted(hit);
        st->setPreviewHitMuted(hit, on);
        if (on && m_hitSolo.hit == hit)
            endHitSolo();
        note(universe, tr("MUTE %1: hit %2 %3").arg(strip + 1).arg(name, on ? tr("muted") : tr("not muted")));
        emit said(on ? tr("%1: %2 cut, and it won't fire while MUTE is lit (nothing stored).").arg(l.shortName(), name)
                     : tr("%1: %2 fires again.").arg(l.shortName(), name));
    }
    else                // SOLO
    {
        if (m_hitSolo.hit == hit)
        {
            endHitSolo();
            note(universe, tr("SOLO %1: hit %2 not soloed").arg(strip + 1).arg(name));
            emit said(tr("%1: the whole cue plays.").arg(l.shortName()));
        }
        else if (st->isPreviewHitMuted(hit))
            emit said(tr("%1: %2 is muted: MUTE again first.").arg(l.shortName(), name));
        else
        {
            endHitSolo();
            const quint32 cue = editCue();
            HitSolo s;
            s.cue = cue;
            s.hit = hit;
            for (quint32 layer : editLayers())
                if (!st->isPreviewMuted(cue, layer))
                {
                    st->setPreviewMute(cue, layer, true);
                    s.muted << layer;
                }
            m_hitSolo = s;
            if (!st->fireHitOverPreview(hit))
            {
                endHitSolo();
                emit said(tr("%1: %2 can't play here: the cue isn't previewed.").arg(l.shortName(), name));
                return;
            }
            note(universe, tr("SOLO %1: hit %2 alone").arg(strip + 1).arg(name));
            emit said(tr("%1: %2 plays alone; the cue comes back when it ends (SOLO again: now).")
                          .arg(l.shortName(), name));
        }
    }
    refresh(universe);
}

void BoardTransport::followHitSolo()
{
    ShowTreeController *st = m_doc->showTree();
    if (m_hitSolo.hit == kNone || st == nullptr)
        return;
    // Started, not yet ticked: in firedHits() until it ends.
    if (st->previewedCue() != m_hitSolo.cue
        || (!st->isHitRunning(m_hitSolo.hit) && !st->firedHits().contains(m_hitSolo.hit)))
        endHitSolo();
}

void BoardTransport::endHitSolo()
{
    const HitSolo s = m_hitSolo;
    m_hitSolo = HitSolo();
    ShowTreeController *st = m_doc->showTree();
    if (s.hit == kNone || st == nullptr)
        return;
    st->cutHit(s.hit);
    if (st->previewMuteCue() == s.cue)
        for (quint32 layer : s.muted)
            st->setPreviewMute(s.cue, layer, false);
}

bool BoardTransport::enterHit(quint32 universe, const SurfaceLayout &l, quint32 hitId)
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || hitId == kNone)
        return false;
    m_hitPick.remove(universe);
    const QString name = (st->hitNumber(hitId) + QLatin1Char(' ') + st->hitName(hitId)).trimmed();
    if (!m_edit.showCue)
    {
        emit said(tr("%1: open the Show Tree to go into %2.").arg(l.shortName(), name));
        return true;
    }
    m_layerOffset.insert(universe, 0);
    m_edit.showCue(hitId);
    note(universe, tr("▼ into hit %1: its layers on the strips").arg(name));
    emit said(tr("%1: inside %2: its layers on the strips (not fired). ▲ goes back to its cue.")
                  .arg(l.shortName(), name));
    refresh(universe);
    return true;
}

bool BoardTransport::leaveHit(quint32 universe, const SurfaceLayout &l)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = editCue();
    if (st == nullptr || cue == kNone || !isHitId(st, cue))
        return false;
    quint32 under = kNone;
    if (st->hitScope(cue, &under) != HitScope::Cue || under == kNone || !m_edit.showCue)
        return false;
    // Back on the cue's strips with the hit's strip in view.
    ResolvedCue rc;
    int layers = 0;
    if (st->resolvedCue(under, &rc))
    {
        QList<quint32> seen;
        for (const ResolvedLayer &rl : std::as_const(rc.layers))
            if (rl.layerId != kNone && rl.depth == 0 && !seen.contains(rl.layerId))
                seen << rl.layerId;
        layers = int(seen.size());
    }
    const int at = layers + int(st->hitsAt(HitScope::Cue, under).indexOf(cue));
    const int count = l.strips().count();
    m_layerOffset.insert(universe, count > 0 ? (at / count) * count : 0);
    m_edit.showCue(under);
    m_hitPick.insert(universe, cue);
    note(universe, tr("▲ back to the cue's layers from hit %1").arg(st->hitName(cue)));
    emit said(tr("%1: back to the cue's layers (%2 picked).").arg(l.shortName(), st->hitName(cue)));
    refresh(universe);
    return true;
}

SurfaceLamps::State BoardTransport::hitKeyLamp(quint32 universe, int strip, int key) const
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 hit = stripHit(universe, strip);
    if (st == nullptr || hit == kNone)
        return SurfaceLamps::Dark;
    if (key == 0)
        return m_hitPick.value(universe, kNone) == hit ? SurfaceLamps::Engaged : SurfaceLamps::Live;
    if (key == 1)
        return st->isPreviewHitMuted(hit) ? SurfaceLamps::Engaged : SurfaceLamps::Live;
    return m_hitSolo.hit == hit ? SurfaceLamps::Engaged : SurfaceLamps::Live;
}
