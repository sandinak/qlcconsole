/*
  Q Light Controller Plus - qlcconsole
  boardtransportmoves.cpp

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
 * A cue's target moves on the board (Show Tree mode, the cue's level; the
 * owner 2026-12-24, docs/design/BLOCKING.md "Moves in a cue"): after the
 * cue's layers and hits, a strip a target the cue moves (its own moves,
 * cyan, then those tracked in from an earlier cue, blue "T 1.1.2"), the
 * target's name on top.
 *
 *  - The fader: how far the target goes, from where it comes from (the
 *    bottom) to where the cue has it (the top), shown in the preview only
 *    (ShowTreeController::setPreviewTargetMove()); green "62%*" until
 *    ENTER records it there (one undo step), CANCEL lets it go.
 *  - MUTE: the target stays where it comes from (the preview; again: back).
 *  - SOLO: only the cue's layers aimed at it play (the others muted in the
 *    preview); again: the whole cue.
 *  - REC: Record Moves in Cue for this cue (lit while on): a drag of a
 *    target on the plot records it here, as the Lighting Studio's switch.
 *  - SEL: says where the target goes in this cue and how far it reaches.
 * A move tracked in from an earlier cue is shown (blue) but is that cue's:
 * its fader, MUTE and SOLO say so.
 *
 * All of it is an edit: Design only, as the layers' strips.
 */

#include "boardtransport.h"
#include "steadyclock.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "surfacelayout.h"
#include "stagetarget.h"
#include "doc.h"

#include <QDateTime>
#include <QtMath>

using namespace ShowTree;

namespace
{
const quint32 kNone = 0xFFFFFFFF;

/** Cue @p cue's move of target @p target (false: it has none). */
bool moveOf(const ShowTreeController *st, quint32 cue, quint32 target, ShowTreeController::TargetMove *out)
{
    if (st == nullptr || target == kNone)
        return false;
    for (const ShowTreeController::TargetMove &m : st->cueTargetMoves(cue))
        if (m.target == target)
        {
            if (out != nullptr)
                *out = m;
            return true;
        }
    return false;
}
}

QList<quint32> BoardTransport::editMoves() const
{
    QList<quint32> out;
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = editCue();
    if (st == nullptr || cue == kNone)
        return out;
    const CueList *list = st->listOfCue(cue);
    if (list == nullptr || list->looks)
        return out;     // a hit moves nothing of its own here
    for (const ShowTreeController::TargetMove &m : st->cueTargetMoves(cue))
        out << m.target;
    return out;
}

quint32 BoardTransport::stripMove(quint32 universe, int strip) const
{
    if (mode(universe) != ShowTree || strip < 0 || level(universe) != Level::Cue)
        return kNone;
    const int i = m_layerOffset.value(universe, 0) + strip - int(editLayers().size()) - int(editHits().size());
    if (i < 0)
        return kNone;
    const QList<quint32> moves = editMoves();
    return i < moves.size() ? moves.at(i) : kNone;
}

QString BoardTransport::moveName(quint32 targetId) const
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp != nullptr ? mp->stageTarget(targetId) : nullptr;
    return t != nullptr ? t->name() : QString();
}

BoardTransport::StripState BoardTransport::moveState(quint32 universe, int strip, quint32 *fromCue) const
{
    ShowTreeController::TargetMove m;
    if (!moveOf(m_doc->showTree(), editCue(), stripMove(universe, strip), &m))
        return StripState::Spare;
    if (!m.own)
    {
        if (fromCue != nullptr)
            *fromCue = m.fromCue;
        return StripState::Tracked;
    }
    if (m_moveMuted.contains(m.target))
        return StripState::Muted;
    if (m_moveRides.contains(m.target))
        return StripState::Changed;
    return StripState::Move;
}

QString BoardTransport::moveMarker(quint32 universe, int strip) const
{
    ShowTreeController::TargetMove m;
    if (!moveOf(m_doc->showTree(), editCue(), stripMove(universe, strip), &m))
        return QString();
    if (!m.own)
        return stripMarker(StripState::Tracked, -1, m.fromCue);
    if (m_moveMuted.contains(m.target))
        return tr("MUTE");
    if (m_moveRides.contains(m.target))
        return tr("%1%*").arg(qRound(m_moveRides.value(m.target) * 100.0));
    // Seven characters: where it goes ("DSC"), as the Show Tree's row says it.
    ShowTreeController *st = m_doc->showTree();
    MonitorProperties *mp = m_doc->monitorProperties();
    const StageTarget *t = mp != nullptr ? mp->stageTarget(m.target) : nullptr;
    if (st != nullptr && t != nullptr)
    {
        const QString place = st->targetPlaceText(m.target, ShowTreeController::targetState(t, st->cueBlocking(editCue())));
        if (!place.isEmpty())
            return place;
    }
    if (m.offStage)
        return tr("Off");
    if (m.held)
        return tr("Held");
    if (m.home)
        return tr("Home");
    return tr("Moves");
}

void BoardTransport::pressMoveStrip(quint32 universe, const SurfaceLayout &l, int strip, int key)
{
    ShowTreeController *st = m_doc->showTree();
    ShowTreeController::TargetMove m;
    if (st == nullptr || !moveOf(m_doc->showTree(), editCue(), stripMove(universe, strip), &m))
        return;
    const QString name = moveName(m.target);
    const quint32 cue = editCue();
    if (key == 3)       // REC: Record Moves in Cue
    {
        const bool on = !(st->isRecordingMoves() && st->movesCue() == cue);
        if (!st->setRecordingMoves(on))
        {
            emit said(tr("%1: moves can't be recorded here: pick a cue of a list in Design.").arg(l.shortName()));
            return;
        }
        note(universe, tr("REC %1: Record Moves in Cue %2").arg(strip + 1).arg(on ? tr("on") : tr("off")));
        emit said(on ? tr("%1: recording moves in %2: drag a target on the plot to move it in this cue (%3). "
                          "REC again to stop.").arg(l.shortName(), st->cueTitle(cue), st->targetMoveReachText(cue))
                     : tr("%1: no longer recording moves in %2.").arg(l.shortName(), st->cueTitle(cue)));
        refresh(universe);
        return;
    }
    if (key == 1 || key == 2)
    {
        if (!m.own)
        {
            emit said(tr("%1: %2 is moved by %3: its MUTE and SOLO are there.").arg(l.shortName(), name,
                                                                                    st->cueTitle(m.fromCue)));
            return;
        }
        if (key == 1)   // MUTE: stays where it comes from
        {
            const bool on = !m_moveMuted.contains(m.target);
            m_moveCue = cue;
            if (on)
                m_moveMuted.insert(m.target);
            else
                m_moveMuted.remove(m.target);
            const qreal f = on ? 0.0 : m_moveRides.value(m.target, 1.0);
            if (!st->setPreviewTargetMove(cue, m.target, f))
            {
                m_moveMuted.remove(m.target);
                emit said(tr("%1: %2 can't be shown elsewhere here: the cue isn't previewed in Design.")
                              .arg(l.shortName(), name));
                refresh(universe);
                return;
            }
            note(universe, tr("MUTE %1: target %2 %3").arg(strip + 1).arg(name, on ? tr("muted") : tr("not muted")));
            emit said(on ? tr("%1: %2 stays where it comes from (Mute, nothing stored).").arg(l.shortName(), name)
                         : tr("%1: %2 moves again.").arg(l.shortName(), name));
        }
        else            // SOLO: only the lights aimed at it
        {
            if (m_moveSolo.target == m.target && m_moveSolo.cue == cue)
            {
                endMoveSolo();
                note(universe, tr("SOLO %1: target %2 not soloed").arg(strip + 1).arg(name));
                emit said(tr("%1: the whole cue plays.").arg(l.shortName()));
            }
            else
            {
                endMoveSolo();
                const QList<quint32> aimed = st->layersAimedAt(cue, m.target);
                if (aimed.isEmpty())
                {
                    emit said(tr("%1: no layer of this cue is aimed at %2.").arg(l.shortName(), name));
                    refresh(universe);
                    return;
                }
                MoveSolo so;
                so.cue = cue;
                so.target = m.target;
                for (quint32 layer : editLayers())
                    if (!aimed.contains(layer) && !st->isPreviewMuted(cue, layer))
                    {
                        st->setPreviewMute(cue, layer, true);
                        so.muted << layer;
                    }
                m_moveSolo = so;
                note(universe, tr("SOLO %1: the lights aimed at %2").arg(strip + 1).arg(name));
                emit said(tr("%1: only the lights aimed at %2 play (Solo).").arg(l.shortName(), name));
            }
        }
        refresh(universe);
        return;
    }
    if (key == 0)       // SEL
    {
        const QString where = m.own ? tr("moves in this cue (%1)").arg(st->targetMoveReachText(cue, { m.target }))
                                    : tr("tracks in from %1").arg(st->cueTitle(m.fromCue));
        note(universe, tr("SEL %1: target %2").arg(strip + 1).arg(name));
        emit said(tr("%1: %2 %3.").arg(l.shortName(), name, where));
        return;
    }
}

SurfaceLamps::State BoardTransport::moveKeyLamp(quint32 universe, int strip, int key) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || stripMove(universe, strip) == kNone)
        return SurfaceLamps::Dark;
    if (key == 3)
        return st->isRecordingMoves() && st->movesCue() == editCue() ? SurfaceLamps::Engaged : SurfaceLamps::Live;
    if (key == 0)
        return SurfaceLamps::Live;
    ShowTreeController::TargetMove m;
    if (!moveOf(st, editCue(), stripMove(universe, strip), &m) || !m.own)
        return SurfaceLamps::Dark;
    if (key == 1)
        return m_moveMuted.contains(m.target) ? SurfaceLamps::Engaged : SurfaceLamps::Live;
    return m_moveSolo.target == m.target && m_moveSolo.cue == editCue() ? SurfaceLamps::Engaged : SurfaceLamps::Live;
}

void BoardTransport::moveMoveFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value)
{
    ShowTreeController *st = m_doc->showTree();
    ShowTreeController::TargetMove m;
    const quint32 cue = editCue();
    if (st == nullptr || !moveOf(st, cue, stripMove(universe, strip), &m))
        return;
    const QString name = moveName(m.target);
    const qint64 now = m_clock ? m_clock() : SteadyClock::ms();
    auto sayOnce = [this, universe, now](const QString &text) {
        // A fader sends a value a step: said now and then, never a flood.
        if (!m_noJobAt.contains(universe) || now - m_noJobAt.value(universe) >= 2000)
        {
            m_noJobAt.insert(universe, now);
            emit said(text);
        }
    };
    if (!m.own)
    {
        sayOnce(tr("%1: %2 is moved by %3: record a move here first (REC, then drag it on the plot).")
                    .arg(l.shortName(), name, st->cueTitle(m.fromCue)));
        return;
    }
    const qreal f = qBound(0.0, value / 255.0, 1.0);
    m_moveCue = cue;
    m_moveMuted.remove(m.target);
    const bool had = m_moveRides.contains(m.target);
    m_moveRides.insert(m.target, f);
    if (!st->setPreviewTargetMove(cue, m.target, f))
    {
        if (!had)
            m_moveRides.remove(m.target);
        sayOnce(tr("%1: %2 can't be shown part way here: the cue isn't previewed in Design.").arg(l.shortName(), name));
        return;
    }
    if (!had)
        note(universe, tr("Fader %1: target %2 part way").arg(strip + 1).arg(name));
    queueRefresh();
}

int BoardTransport::moveLevel(quint32 targetId) const
{
    if (m_moveMuted.contains(targetId))
        return 0;
    if (m_moveRides.contains(targetId))
        return qRound(m_moveRides.value(targetId) * 255.0);
    ShowTreeController *st = m_doc->showTree();
    return st != nullptr ? qRound(qBound(0.0, st->previewTargetMove(editCue(), targetId), 1.0) * 255.0) : 255;
}

bool BoardTransport::storeMoveRides(QStringList *notes, QStringList *refused)
{
    ShowTreeController *st = m_doc->showTree();
    if (m_moveRides.isEmpty() || st == nullptr)
        return false;
    const QHash<quint32, qreal> rides = m_moveRides;
    const quint32 cue = m_moveCue;
    m_moveRides.clear();
    for (auto it = rides.constBegin(); it != rides.constEnd(); ++it)
    {
        const StageTarget::Blocked at = st->targetMoveAt(cue, it.key(), it.value());
        const QString name = moveName(it.key());
        if (st->recordTargetMoves(cue, { { it.key(), at } }))
            *notes << tr("%1 recorded in %2.").arg(st->targetMoveText(it.key(), at), st->cueTitle(cue));
        else
            *refused << tr("%1: not recorded.").arg(name);
    }
    return true;
}

void BoardTransport::dropMoveRides()
{
    ShowTreeController *st = m_doc->showTree();
    const bool had = !m_moveRides.isEmpty() || !m_moveMuted.isEmpty();
    m_moveRides.clear();
    m_moveMuted.clear();
    if (had && st != nullptr)
        st->clearPreviewTargetMoves();
}

void BoardTransport::followMovePreview()
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return;
    // Another cue: what the board tried there lets go (the preview already has).
    if (m_moveCue != kNone && (m_moveCue != editCue() || st->previewedCue() != m_moveCue))
    {
        m_moveRides.clear();
        m_moveMuted.clear();
        m_moveCue = kNone;
    }
    if (m_moveSolo.target != kNone && (st->previewedCue() != m_moveSolo.cue || editCue() != m_moveSolo.cue))
        m_moveSolo = MoveSolo();    // the preview's mutes went with the cue
    // The preview let go by itself (recorded, the target moved, a run): so does the board.
    for (const quint32 t : m_moveRides.keys())
        if (!m_moveMuted.contains(t) && qAbs(st->previewTargetMove(m_moveCue, t) - m_moveRides.value(t)) > 0.001)
            m_moveRides.remove(t);
    for (const quint32 t : m_moveMuted.values())
        if (st->previewTargetMove(m_moveCue, t) > 0.001)
            m_moveMuted.remove(t);
}

void BoardTransport::endMoveSolo()
{
    const MoveSolo so = m_moveSolo;
    m_moveSolo = MoveSolo();
    ShowTreeController *st = m_doc->showTree();
    if (so.target == kNone || st == nullptr || st->previewMuteCue() != so.cue)
        return;
    for (quint32 layer : so.muted)
        st->setPreviewMute(so.cue, layer, false);
}
