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
 *  - REC: Record Moves in Cue for this cue (lit while on): a drag of a
 *    target on the plot records it here, as the Lighting Studio's switch.
 *  - SEL: says where the target goes in this cue and how far it reaches.
 *
 * All of it is an edit: Design only, as the layers' strips.
 */

#include "boardtransport.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "surfacelayout.h"
#include "stagetarget.h"
#include "doc.h"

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
    return StripState::Move;
}

QString BoardTransport::moveMarker(quint32 universe, int strip) const
{
    ShowTreeController::TargetMove m;
    if (!moveOf(m_doc->showTree(), editCue(), stripMove(universe, strip), &m))
        return QString();
    if (!m.own)
        return stripMarker(StripState::Tracked, -1, m.fromCue);
    // Seven characters: where it goes.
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
    return SurfaceLamps::Dark;
}
