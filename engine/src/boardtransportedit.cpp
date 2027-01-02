/*
  Q Light Controller Plus - qlcconsole
  boardtransportedit.cpp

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
 * Show Tree mode (docs/design/XTOUCH_RUN_MODES.md, phase 2; the X-Touch's
 * AUDIO key): the strips are the selected cue's layers, eight a bank. The
 * fader rides the layer's level (LayerRides, CONTROL_MAP_PLACES B3), SOLO
 * is the preview's Solo, MUTE its opposite (the layer left out of the
 * preview, nothing stored; decided 2026-12-13), SEL opens the layer in the Workbench and selects
 * its fixtures, REC and ENTER store, CANCEL lets the edit go, UNDO undoes,
 * SAVE saves the show, the jog steps the selected cue on the screen (never
 * GO), the V-Pots stay the Encoder bank (the open layer's attributes, as
 * "Record into a cue from a board").
 *
 * Build mode (the X-Touch's A.INST) is the same on the Workbench's stack:
 * its layers on the strips; a Show Tree cue's own layer rides as above, a
 * scene's, a collection member's or an effect's fader has no job ("NoFdr",
 * decided 2026-12-13); SEL selects the row in the Workbench, UNDO is
 * Build's undo, SHIFT + F1 / F2 add a new scene / EFX. No jog.
 *
 * Editing is Design only: in Operate the faders, SEL, MUTE, SOLO, REC, ENTER and
 * UNDO are refused, said on the footer. Shift + STOP stays the emergency
 * stop and the master the Grand Master (neither is ever this object's).
 */

#include <tuple>
#include <QDateTime>
#include <QTimer>

#include "boardtransport.h"
#include "steadyclock.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "surfacelayout.h"
#include "boardcueedit.h"
#include "encoderbank.h"
#include "layerrides.h"
#include "editlive.h"
#include "controlmap.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
const quint32 kNone = 0xFFFFFFFF;

quint64 keyOf(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}
}

void BoardTransport::setEditHandler(const EditHandler &handler)
{
    m_edit = handler;
    refreshAll();
}

void BoardTransport::setBuildHandler(const BuildHandler &handler)
{
    m_build = handler;
    m_buildCached = false;
    m_layerOffset.clear();
    refreshAll();
}

void BoardTransport::buildChanged()
{
    m_buildCached = false;
    for (auto it = m_mode.constBegin(); it != m_mode.constEnd(); ++it)
        if (it.value() == Build)
        {
            // Fewer layers now: the bank never starts past the last one.
            const int count = int(buildLayers().size());
            for (auto o = m_layerOffset.begin(); o != m_layerOffset.end(); ++o)
                if (o.value() >= count)
                    o.value() = 0;
            queueRefresh();
            return;
        }
}

QList<BoardTransport::BuildLayer> BoardTransport::buildLayers() const
{
    if (!m_buildCached)
    {
        m_buildLayers = m_build.layers ? m_build.layers() : QList<BuildLayer>();
        m_buildCached = true;
    }
    return m_buildLayers;
}

bool BoardTransport::buildLayerOn(quint32 universe, int strip, BuildLayer *layer) const
{
    if (mode(universe) != Build || strip < 0)
        return false;
    const QList<BuildLayer> layers = buildLayers();
    const int i = m_layerOffset.value(universe, 0) + strip;
    if (i >= layers.size())
        return false;
    if (layer != nullptr)
        *layer = layers.at(i);
    return true;
}

int BoardTransport::editCount(quint32 universe) const
{
    if (level(universe) == Level::Colour)
        return int(colourParts(universe).size());   // never paged: six at most
    if (level(universe) == Level::Effect)
        return int(effectSettings(universe).size());
    if (level(universe) != Level::Cue)
        return int(openFixtures(universe).size());
    return mode(universe) == Build ? int(buildLayers().size()) : int(editLayers().size() + editHits().size() + editMoves().size());
}

quint32 BoardTransport::stripCue(quint32 universe, int strip) const
{
    if (mode(universe) != Build)
        return editCue();
    BuildLayer b;
    return buildLayerOn(universe, strip, &b) ? b.cueId : kNone;
}

QString BoardTransport::stripName(quint32 universe, int strip) const
{
    if (mode(universe) == Build)
    {
        BuildLayer b;
        return buildLayerOn(universe, strip, &b) ? b.name : QString();
    }
    const quint32 layer = stripLayer(universe, strip);
    if (layer == kNone)
    {
        // A hit of the cue, after its layers: its name (its number is on the lower line).
        const quint32 hit = stripHit(universe, strip);
        ShowTreeController *st = m_doc->showTree();
        if (hit == kNone)
            return moveName(stripMove(universe, strip));    // a target the cue moves, after its hits
        return st != nullptr ? st->hitName(hit) : QString();
    }
    return layerName(layer);
}

void BoardTransport::queueRefresh()
{
    if (m_refreshQueued)
        return;
    m_refreshQueued = true;
    QTimer::singleShot(0, this, [this]() {
        m_refreshQueued = false;
        refreshAll();
    });
}

void BoardTransport::ridesDropped(const QStringList &layers, const QString &reason)
{
    if (layers.isEmpty())
        return;
    QString board;
    for (auto it = m_mode.constBegin(); it != m_mode.constEnd(); ++it)
    {
        if (!isEditMode(Mode(it.value())))
            continue;
        note(it.key(), tr("Ride let go (%1): %2 back to the cue as written").arg(reason, layers.join(QStringLiteral(", "))));
        if (board.isEmpty())
            board = shortName(it.key());
    }
    if (!board.isEmpty())
        emit said(tr("%1: ride let go (%2): %3 back to the cue as written; move the fader to pick it up again.")
                      .arg(board, reason, layers.join(QStringLiteral(", "))));
}

quint32 BoardTransport::editCue() const
{
    ShowTreeController *st = m_doc->showTree();
    return st != nullptr ? st->editedCue() : kNone;
}

QList<quint32> BoardTransport::editLayers() const
{
    QList<quint32> out;
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(editCue(), &rc))
        return out;
    QList<quint32> resolved;
    /* A child layer (a light's own value kept from inside its layer, §3.5)
       stays inside its parent: ▼ reaches it there, it is no strip of its own
       (bench walk XB16, 12-21: "Washes | Wash 1 | Fronts"). */
    for (const ResolvedLayer &rl : rc.layers)
        if (rl.layerId != kNone && rl.depth == 0 && !resolved.contains(rl.layerId))
            resolved << rl.layerId;
    /* In the tree's order (bench, evoms 6711: "not in the same order as the
       layers under a cue"): the cue's own layers as the tree lists them,
       then what is carried in. The resolution has the carried-in first. */
    for (quint32 id : st->ownLayerOrder(editCue()))
        if (resolved.contains(id))
            out << id;
    for (quint32 id : std::as_const(resolved))
        if (!out.contains(id))
            out << id;
    return out;
}

quint32 BoardTransport::stripLayer(quint32 universe, int strip) const
{
    if (mode(universe) == Build)
    {
        BuildLayer b;
        return buildLayerOn(universe, strip, &b) && b.cueId != kNone ? b.layerId : kNone;
    }
    if (mode(universe) != ShowTree || strip < 0)
        return kNone;
    const QList<quint32> layers = editLayers();
    const int i = m_layerOffset.value(universe, 0) + strip;
    return i < layers.size() ? layers.at(i) : kNone;
}

QString BoardTransport::layerName(quint32 layerId, quint32 cueId) const
{
    ShowTreeController *st = m_doc->showTree();
    ResolvedCue rc;
    if (st == nullptr || !st->resolvedCue(cueId != kNone ? cueId : editCue(), &rc))
        return QString();
    for (const ResolvedLayer &rl : rc.layers)
        if (rl.layerId == layerId)
            return rl.name.isEmpty() ? st->targetLabel(rl.target) : rl.name;
    return QString();
}

bool BoardTransport::designOnly(quint32 universe, const SurfaceLayout &l, const QString &what)
{
    if (m_doc->mode() == Doc::Design)
        return false;
    // A fader sends a value a step: said once in a while, never a flood.
    const qint64 now = m_clock ? m_clock() : SteadyClock::ms();
    if (!m_refusedAt.contains(universe) || now - m_refusedAt.value(universe) >= 2000)
    {
        m_refusedAt.insert(universe, now);
        const QString name = mode(universe) == Build ? tr("Build mode") : tr("Show Tree mode");
        const QString text = tr("%1: %2 is an edit: %3 edits in Design only.").arg(l.shortName(), what, name);
        refuse(text);
        note(universe, tr("%1 refused: %2 edits in Design only").arg(what, name));
    }
    return true;
}

/*****************************************************************************
 * Input
 *****************************************************************************/

void BoardTransport::moveLayerFader(quint32 universe, const SurfaceLayout &l, int strip, uchar value)
{
    if (level(universe) != Level::Cue)
    {
        moveFixtureFader(universe, l, strip, value);    // inside a layer: a fader a light
        return;
    }
    const quint32 fader = l.strips().faders.at(strip);
    const int from = motorAt(universe, fader, value);
    // The fader's own move: never sent back to its motor.
    m_sent.insert(keyOf(universe, fader), int(value));
    if (designOnly(universe, l, tr("Fader %1").arg(strip + 1)))
        return;
    const quint32 layer = stripLayer(universe, strip);
    LayerRides *rides = m_doc->controlMap() != nullptr ? m_doc->controlMap()->layerRides() : nullptr;
    if (layer == kNone && stripHit(universe, strip) != kNone)
    {
        moveHitFader(universe, l, strip, value);    // a hit's level: set, never fired
        return;
    }
    if (layer == kNone && stripMove(universe, strip) != kNone)
    {
        moveMoveFader(universe, l, strip, value);   // how far the target goes: the preview, until ENTER
        return;
    }
    if (layer == kNone && mode(universe) == Build && buildLayerOn(universe, strip, nullptr))
    {
        // A scene's, an effect's... row: the fader has no job (decided 2026-12-13); said now and then.
        const qint64 now = m_clock ? m_clock() : SteadyClock::ms();
        if (!m_noJobAt.contains(universe) || now - m_noJobAt.value(universe) >= 2000)
        {
            m_noJobAt.insert(universe, now);
            emit said(tr("%1: fader %2: %3 is not a Show Tree cue's layer: its fader has no job.")
                          .arg(l.shortName()).arg(strip + 1).arg(stripName(universe, strip)));
        }
        return;
    }
    if (layer == kNone || rides == nullptr)
        return;
    const QMetaObject::Connection c = connect(rides, &LayerRides::message, this, [this, &l](const QString &text) {
        emit said(tr("%1: %2").arg(l.shortName(), text));
    });
    bool sendBack = false;
    const bool took = rides->ride(layer, value, universe, fader, &sendBack, from);
    disconnect(c);
    if (!took && sendBack)
    {
        // A motor fader waiting: driven to the layer's level, picked up when it gets there.
        const int level = rides->level(layer);
        if (level >= 0)
        {
            sendMotor(universe, fader, level);
        }
    }
}

void BoardTransport::pressLayerStrip(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    const SurfaceLayout::Strips &s = l.strips();
    const int sel = int(s.sel.indexOf(channel));
    const int mute = int(s.mute.indexOf(channel));
    const int solo = int(s.solo.indexOf(channel));
    const int rec = int(s.rec.indexOf(channel));
    const int strip = qMax(qMax(sel, mute), qMax(solo, rec));
    const QString key = sel >= 0 ? tr("SEL %1") : mute >= 0 ? tr("MUTE %1") : solo >= 0 ? tr("SOLO %1") : tr("REC %1");
    if (sel >= 0 && typeStrip(universe, l, sel))
        return;
    // A target's strip: REC is Record Moves in Cue (boardtransportmoves.cpp).
    if (level(universe) == Level::Cue && stripLayer(universe, strip) == kNone && stripHit(universe, strip) == kNone
            && stripMove(universe, strip) != kNone)
    {
        if (!designOnly(universe, l, key.arg(strip + 1)))
            pressMoveStrip(universe, l, strip, sel >= 0 ? 0 : mute >= 0 ? 1 : solo >= 0 ? 2 : 3);
        return;
    }
    if (rec >= 0)
    {
        // REC stores what the board changed, whichever strip's.
        pressEditKey(universe, l, l.transportKey(QStringLiteral("enter")) != kNone
                                       ? l.transportKey(QStringLiteral("enter")) : channel);
        return;
    }
    if (level(universe) != Level::Cue)
    {
        pressFixtureStrip(universe, l, channel);        // inside a layer: SEL picks a light
        return;
    }
    if (designOnly(universe, l, key.arg(strip + 1)))
        return;
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = stripCue(universe, strip);
    const quint32 layer = stripLayer(universe, strip);
    if (layer == kNone && stripHit(universe, strip) != kNone)
    {
        pressHitStrip(universe, l, strip, sel >= 0 ? 0 : mute >= 0 ? 1 : 2);
        return;
    }
    if (mode(universe) == Build)
    {
        if (!buildLayerOn(universe, strip, nullptr))
        {
            const QString line = m_build.title && !m_build.title().isEmpty()
                ? tr("%1: strip %2 has no layer.").arg(l.shortName()).arg(strip + 1)
                : tr("%1: load something in the Workbench: its layers are the strips.").arg(l.shortName());
            // The Board Log has what the footer was told (bench NX7: a SEL left no line).
            note(universe, tr("%1: no layer; footer: %2").arg(key.arg(strip + 1), line));
            emit said(line);
            return;
        }
        const QString name = stripName(universe, strip);
        if (sel >= 0)
        {
            const int index = m_layerOffset.value(universe, 0) + strip;
            const bool cueLayer = layer != kNone;
            /* The lit SEL again on a cue's layer: into it, as ▼ (bench XB12,
               12-18: he expected the row's settings on the board). */
            if (cueLayer && m_build.openLayerIndex && m_build.openLayerIndex() == index)
            {
                enterLayer(universe, l);
                return;
            }
            // The row selected in the Workbench: its fixtures the selection, the V-Pots turn it.
            if (m_build.openLayer)
                m_build.openLayer(index);
            note(universe, tr("SEL %1: layer %2 selected in the Workbench").arg(strip + 1).arg(name));
            emit said(cueLayer ? tr("%1: %2 selected: the V-Pots turn it; SEL again or ▼ puts its lights on the faders.")
                                     .arg(l.shortName(), name)
                               : tr("%1: %2 selected: the V-Pots turn it; its settings are in the Workbench.")
                                     .arg(l.shortName(), name));
            refresh(universe);
            return;
        }
        if (layer == kNone)
        {
            emit said(tr("%1: %2 is not a Show Tree cue's layer: %3 has no job on it.")
                          .arg(l.shortName(), name, mute >= 0 ? tr("MUTE") : tr("SOLO")));
            return;
        }
    }
    if (st == nullptr || layer == kNone)
    {
        emit said(cue == kNone ? tr("%1: select a cue in the Show Tree: its layers are the strips.").arg(l.shortName())
                               : tr("%1: strip %2 has no layer.").arg(l.shortName()).arg(strip + 1));
        return;
    }
    const QString name = layerName(layer, cue);
    if (sel >= 0)
    {
        // Its fixtures the selection, the layer open in the Workbench.
        ResolvedCue rc;
        if (ProgrammerController *pc = m_doc->programmer())
            if (st->resolvedCue(cue, &rc))
                for (const ResolvedLayer &rl : rc.layers)
                    if (rl.layerId == layer)
                    {
                        pc->setProgrammerSelection(st->targetFixtures(rl.target));
                        break;
                    }
        m_hitPick.remove(universe);
        if (m_edit.openLayer)
            m_edit.openLayer(cue, layer);
        note(universe, tr("SEL %1: layer %2 opened").arg(strip + 1).arg(name));
        emit said(tr("%1: %2 open: the V-Pots turn it.").arg(l.shortName(), name));
    }
    else if (mute >= 0)
    {
        // The preview's Mute: the cue without that layer; again, with it.
        const bool on = !st->isPreviewMuted(cue, layer);
        st->setPreviewMute(cue, layer, on);
        note(universe, tr("MUTE %1: %2 %3").arg(strip + 1).arg(name, on ? tr("muted") : tr("not muted")));
        emit said(on ? tr("%1: the cue plays without %2 (Mute, nothing stored).").arg(l.shortName(), name)
                     : tr("%1: %2 plays again.").arg(l.shortName(), name));
    }
    else
    {
        // The preview's Solo: only that layer plays; again, the whole cue.
        const bool on = !(st->previewSoloLayer() == layer && st->previewedCue() == cue);
        st->setPreviewSolo(cue, on ? layer : kNone);
        note(universe, tr("SOLO %1: %2 %3").arg(strip + 1).arg(name, on ? tr("soloed") : tr("not soloed")));
        emit said(on ? tr("%1: only %2 plays (Solo).").arg(l.shortName(), name)
                     : tr("%1: the whole cue plays.").arg(l.shortName()));
    }
    refresh(universe);
}

bool BoardTransport::pressEditKey(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    ControlMap *cm = m_doc->controlMap();
    LayerRides *rides = cm != nullptr ? cm->layerRides() : nullptr;
    BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    ShowTreeController *st = m_doc->showTree();
    // The jog's effect swap, not kept yet: ENTER keeps it, UNDO / CANCEL put it back.
    if (effectPickKey(universe, l, channel))
        return true;
    if (is("save"))
    {
        QString why;
        if (!m_edit.save)
            emit said(tr("%1: SAVE: the show can't be saved from here.").arg(l.shortName()));
        else if (m_edit.save(&why))
            emit said(tr("%1: the show is saved.").arg(l.shortName()));
        else
            emit said(tr("%1: not saved: %2").arg(l.shortName(), why));
        return true;
    }
    if (is("cancel"))
    {
        const bool had = (rides != nullptr && rides->hasRides()) || (bce != nullptr && bce->hasPending())
                         || !m_hitRides.isEmpty() || !m_moveRides.isEmpty();
        dropHitRides();
        dropMoveRides();
        if (rides != nullptr)
            rides->drop();
        if (bce != nullptr && bce->hasPending())
            bce->drop();
        emit said(had ? tr("%1: the edit let go: the cue plays as written.").arg(l.shortName())
                      : tr("%1: nothing to let go.").arg(l.shortName()));
        refresh(universe);
        return true;
    }
    if (is("undo"))
    {
        if (designOnly(universe, l, tr("UNDO")))
            return true;
        /* A fader moved and not stored yet is the newest change: UNDO puts it
           back first, as CANCEL does (bench XB12, 12-18: a ride in Build mode
           was not undone). The next UNDO goes to the history. */
        if ((rides != nullptr && rides->hasPending()) || (bce != nullptr && bce->hasPending()) || !m_hitRides.isEmpty() || !m_moveRides.isEmpty())
        {
            dropHitRides();
            dropMoveRides();
            if (rides != nullptr)
                rides->drop();
            if (bce != nullptr && bce->hasPending())
                bce->drop();
            note(universe, tr("UNDO: the fader change let go (not stored)"));
            emit said(tr("%1: undone: the fader change (back to the cue as written).").arg(l.shortName()));
            refresh(universe);
            return true;
        }
        /* What the step takes away may be what an open window is about: a
           light just added went from under its own Fixture Properties, and
           OK then wrote to it. Cmd-Z waits for the window too. */
        const QString open = openWindow();
        if (!open.isEmpty())
        {
            refuse(tr("%1: UNDO waits for %2: close it first.").arg(l.shortName(), open));
            note(universe, tr("UNDO refused: %1 is open").arg(open));
            return true;
        }
        if (mode(universe) == Build)
        {
            // Build's own undo (the Workbench's shared history).
            const QString what = m_build.undo ? m_build.undo() : QString();
            emit said(what.isEmpty() ? tr("%1: nothing to undo.").arg(l.shortName())
                                     : tr("%1: undone: %2").arg(l.shortName(), what));
            refresh(universe);
            return true;
        }
        if (st == nullptr || st->undoSteps().isEmpty())
        {
            emit said(tr("%1: nothing to undo.").arg(l.shortName()));
            return true;
        }
        const QString what = st->undoSteps().last().label;
        st->undo();
        emit said(tr("%1: undone: %2").arg(l.shortName(), what));
        refresh(universe);
        return true;
    }
    // ENTER, and REC on any strip: store.
    if (designOnly(universe, l, tr("Store")))
        return true;
    QStringList notes, refused;
    storeHitRides(&notes, &refused);
    storeMoveRides(&notes, &refused);
    if (rides != nullptr && rides->hasPending())
    {
        QString why;
        // SHIFT + ENTER: a tracked value into the cue it tracks from (D22's Update); ENTER: this cue.
        if (rides->store(&why, m_shift.contains(universe)))
            notes << (cm->editLive() != nullptr ? cm->editLive()->lastNote() : tr("Stored."));
        else
            refused << why;
    }
    if (bce != nullptr && bce->hasPending())
    {
        QString why;
        // SHIFT + ENTER: Update Cue (where the values come from), as a ride's.
        if (m_shift.contains(universe) ? bce->update(&why) : bce->record(&why))
            notes << (m_shift.contains(universe) ? tr("Updated where the cue's values come from.")
                                                 : tr("Recorded into the cue."));
        else
            refused << why;
    }
    // A refusal that gave no reason still says it was not stored (bench 12-21: "Store: " alone).
    for (QString &why : refused)
        if (why.trimmed().isEmpty())
            why = tr("Not stored.");
    if (notes.isEmpty() && refused.isEmpty())
    {
        /* Nothing moved: said on the footer and in the Board Log, and ENTER's
           lamp blinks once so the press is seen (bench XB18, 12-21). */
        emit said(tr("%1: nothing to store: move a fader first.").arg(l.shortName()));
        note(universe, tr("Store: nothing to store"));
        flashEnter(universe);
    }
    else
    {
        emit said(tr("%1: %2").arg(l.shortName(), (notes + refused).join(QLatin1Char(' '))));
        note(universe, tr("Store: %1").arg((notes + refused).join(QLatin1Char(' '))));
    }
    refresh(universe);
    return true;
}

void BoardTransport::flashEnter(quint32 universe)
{
    m_enterFlashAt.insert(universe, m_clock ? m_clock() : SteadyClock::ms());
    lampKeys(universe);
    QTimer::singleShot(kEnterFlashMs + 20, this, [this, universe]() { lampKeys(universe); });
}

void BoardTransport::jogCues(quint32 universe, const SurfaceLayout &l, int steps)
{
    if (isTyping() && m_typing.step)
    {
        m_typing.step(steps);
        return;
    }
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = editCue();
    const CueList *list = st != nullptr ? st->listOfCue(cue) : nullptr;
    if (list == nullptr || steps == 0)
    {
        emit said(tr("%1: select a cue in the Show Tree: the jog steps from it.").arg(l.shortName()));
        return;
    }
    const int at = list->indexOf(cue);
    quint32 to = kNone;
    if (m_shift.contains(universe))
    {
        // Shift: song to song (the head of the next / this or the previous song).
        const QList<Section> songs = st->sections(list->id);
        int now = -1;
        for (int i = 0; i < songs.size(); ++i)
            if (at >= songs.at(i).first && at <= songs.at(i).last)
                now = i;
        if (songs.isEmpty())
        {
            emit said(tr("%1: this list has no songs.").arg(l.shortName()));
            return;
        }
        int next = steps > 0 ? now + 1 : (now >= 0 && songs.at(now).first < at ? now : now - 1);
        next = qBound(0, next, int(songs.size()) - 1);
        to = songs.at(next).headCue;
    }
    else
    {
        const int i = qBound(0, at + steps, int(list->cues.size()) - 1);
        to = list->cues.at(i).id;
    }
    if (to == cue || to == kNone)
        return;
    // On the screen only: the selection moves, nothing goes live (decision 5).
    if (m_edit.showCue)
        m_edit.showCue(to);
    else
        st->pickCue(to);
    m_layerOffset.remove(universe);
    m_open.remove(universe);        // another cue: back to its layers
}

/*****************************************************************************
 * What the board shows
 *****************************************************************************/

bool BoardTransport::quietInPreview(quint32 cue, quint32 layer) const
{
    const ShowTreeController *st = m_doc->showTree();
    return st != nullptr
           && (st->isPreviewMuted(cue, layer)
               || (st->previewSoloLayer() != kNone && st->previewedCue() == cue && st->previewSoloLayer() != layer));
}

int BoardTransport::layerLevel(quint32 cue, quint32 layer) const
{
    const LayerRides *rides = m_doc->controlMap() != nullptr ? m_doc->controlMap()->layerRides() : nullptr;
    if (rides == nullptr)
        return -1;
    const int now = rides->level(layer);
    if (cue != m_shownCue)
    {
        m_shownCue = cue;
        m_shownLevel.clear();
    }
    /* Muted, or quiet while another layer or a hit is soloed: the fader keeps
       its place, as a muted strip's does in Cues mode. Heard again, its lights
       take a moment to come back: read at once, every strip said 0% and its
       motor went down, and stayed there under a lit layer (bench walk
       2027-01-02). So the place is kept until they are back, or the board
       has had its last look (kStageLookMs). */
    const int was = m_shownLevel.value(layer, -1);
    if (now >= 0 && now < was && !rides->riddenLayers().contains(layer)
        && (quietInPreview(cue, layer) || m_comingBack.contains(layer)))
        return was;
    m_shownLevel.insert(layer, now);
    return now;
}

QStringList BoardTransport::layerNames(quint32 universe, QStringList *levels) const
{
    if (level(universe) != Level::Cue)
        return fixtureNames(universe, levels);      // inside a layer: its lights
    const SurfaceLayout l = layoutOf(universe);
    QStringList names;
    for (int i = 0; i < l.strips().count(); ++i)
    {
        const quint32 layer = stripLayer(universe, i);
        names << stripName(universe, i);
        if (levels == nullptr)
            continue;
        const int level = layer != kNone ? layerLevel(stripCue(universe, i), layer) : -1;
        /* The strip state's marker (SURFACE_STATE_COLOURS.md §2): its level,
           "62%*" ridden and not stored, "T 0.0.3" tracked in, why there is
           nothing to ride (nothingText()), blank spare. */
        quint32 from = kNone;
        const StripState state = stripState(universe, i, &from);
        if (layer == kNone && stripHit(universe, i) != kNone)
            *levels << hitMarker(universe, i);
        else if (layer == kNone && stripMove(universe, i) != kNone)
            *levels << moveMarker(universe, i);
        // Its V-Pot's part and value while that is what it turns (boardtransportvpots.cpp).
        else if (state != StripState::Nothing && state != StripState::Hazard && vpotPartShown(universe, i))
            *levels << vpotPartText(universe, i);
        else
            *levels << (state == StripState::Nothing  ? nothingText(universe, i)
                        : state == StripState::Hazard ? hazardText(universe, i)
                                                      : stripMarker(state, level, from));
    }
    return names;
}

void BoardTransport::layerMotors(quint32 universe)
{
    if (level(universe) != Level::Cue)
    {
        fixtureMotors(universe);
        return;
    }
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    for (int i = 0; i < s.count(); ++i)
    {
        const quint32 fader = s.faders.at(i);
        const quint64 fk = keyOf(universe, fader);
        if (m_touched.contains(fk))
            continue;       // never driven under a hand
        const quint32 layer = stripLayer(universe, i);
        const quint32 hit = layer == kNone ? stripHit(universe, i) : kNone;
        const quint32 move = layer == kNone && hit == kNone ? stripMove(universe, i) : kNone;
        const int level = hit != kNone ? qMax(0, hitLevel(hit))
                          : move != kNone ? moveLevel(move)
                          : layer != kNone ? qMax(0, layerLevel(stripCue(universe, i), layer)) : 0;
        if (m_sent.value(fk, -1) != level)
        {
            sendMotor(universe, fader, level);
        }
    }
}

bool BoardTransport::ownsInShowTree(quint32 universe, const SurfaceLayout &l, quint32 channel) const
{
    const bool build = mode(universe) == Build;
    const SurfaceLayout::Strips &s = l.strips();
    // Inside a layer each light's V-Pot, and the colour / beam keys (boardtransportvpots.cpp).
    if (ownsVPots(universe, l, channel))
        return true;
    if (s.faders.contains(channel) || s.sel.contains(channel) || s.mute.contains(channel)
        || s.solo.contains(channel) || s.rec.contains(channel))
        return true;
    for (quint32 f : s.faders)
        if (l.touchOf(f) == channel)
            return true;
    for (const char *k : { "save", "undo", "cancel", "enter" })
        if (l.transportKey(QLatin1String(k)) == channel)
            return true;
    if (!build && l.transportKey(QStringLiteral("jog")) == channel)
        return true;
    // SCRUB, beside the jog: its light says whether the wheel does something here (a press says what).
    if (l.transportKey(QStringLiteral("scrub")) == channel)
    {
        const ControlMap *cm = m_doc->controlMap();
        return cm == nullptr || cm->bindingsOn(universe, channel).isEmpty();
    }
    // ▲ ▼ ◀ ▶ go in and out of a layer (boardtransportlevels.cpp); Build: of the Workbench row.
    for (const char *k : { "up", "down", "left", "right" })
            if (l.transportKey(QLatin1String(k)) == channel)
                return true;
    // Build: SHIFT + F1 / F2 (alone they stay this computer's console keys).
    if (build && m_shift.contains(universe))
        for (const char *k : { "addScene", "addEfx" })
            if (l.transportKey(QLatin1String(k)) == channel)
                return true;
    return false;
}

bool BoardTransport::pressBuildKey(quint32 universe, const SurfaceLayout &l, quint32 channel)
{
    const bool efx = channel == l.transportKey(QStringLiteral("addEfx"));
    if (!efx && channel != l.transportKey(QStringLiteral("addScene")))
        return false;
    if (!m_shift.contains(universe))
        return false;       // F1 / F2 alone: the console keys'
    const QString what = efx ? tr("+ EFX") : tr("+ Scene");
    if (designOnly(universe, l, what))
        return true;
    QString why;
    if (m_build.addNew && m_build.addNew(efx, &why))
    {
        note(universe, tr("%1: a new layer in the Workbench").arg(what));
        emit said(tr("%1: %2: a new layer in the Workbench.").arg(l.shortName(), what));
    }
    else
    {
        if (!m_build.addNew)
            why = tr("the Workbench isn't open");
        // Said in the Board Log too (bench NX8: SHIFT + F1 left no line).
        note(universe, tr("%1 refused: %2").arg(what, why.isEmpty() ? tr("nothing added") : why));
        const QString text = tr("%1: %2: %3").arg(l.shortName(), what, why.isEmpty() ? tr("nothing added") : why);
        refuse(text);
    }
    refresh(universe);
    return true;
}

QString BoardTransport::editJobWords(const SurfaceLayout &l, quint32 channel, Mode in, bool brief) const
{
    const SurfaceLayout::Strips &s = l.strips();
    auto say = [brief](const QString &shortWords, const QString &longWords) { return brief ? shortWords : longWords; };
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    const QList<std::tuple<const QList<quint32> *, QString, QString>> keys = {
        { &s.faders, tr("Layer %1"), tr("Layer %1 level (ride)") }, { &s.sel, tr("Open %1"), tr("Open layer %1") },
        { &s.mute, tr("Mute %1"), tr("Mute layer %1 in the preview") },
        { &s.solo, tr("Solo %1"), tr("Solo layer %1") }, { &s.rec, tr("Store"), tr("Store the edit") } };
    for (const auto &k : keys)
    {
        const int i = int(std::get<0>(k)->indexOf(channel));
        if (i >= 0)
        {
            const QString words = say(std::get<1>(k), std::get<2>(k));
            return words.contains(QLatin1String("%1")) ? words.arg(i + 1) : words;      // REC's names no strip
        }
    }
    if (in == Build && is("addScene"))
        return say(tr("+ Scene"), tr("SHIFT: a new scene layer in the Workbench"));
    if (in == Build && is("addEfx"))
        return say(tr("+ EFX"), tr("SHIFT: a new EFX layer in the Workbench"));
    if (is("attrColour"))
        return say(tr("Colour"), tr("Inside a layer: each light's V-Pot turns its colour, part by part (again: position)"));
    if (is("attrEffect"))
        return say(tr("Effect"), tr("The open layer's effect on the faders; the jog swaps it for another (again: back)"));
    if (is("attrBeam"))
        return say(tr("Beam"), tr("Inside a layer: each light's V-Pot turns its zoom, focus and gobo (again: position)"));
    if (in == Build && is("jog"))
        return QString();
    if (is("jog"))
        return say(tr("Cues"), tr("Cue to cue on the screen (Shift: songs)"));
    if (is("down"))
        return say(tr("Into"), tr("Into the open layer: a fader a light"));
    if (is("up"))
        return say(tr("Out"), in == Build ? tr("Back to the Workbench's layers") : tr("Back to the cue's layers"));
    if (is("left") || is("right"))
        return say(is("left") ? tr("Prev") : tr("Next"),
                   is("left") ? tr("The previous layer (inside one: light)") : tr("The next layer (inside one: light)"));
    if (is("save"))
        return say(tr("Save"), tr("Save the show"));
    if (is("undo"))
        return say(tr("Undo"), tr("Undo"));
    if (is("cancel"))
        return say(tr("Let go"), tr("Let the edit go"));
    if (in != Build && is("enter"))
        return say(tr("Store"), tr("Store the edit"));
    if (is("enter"))
        return say(tr("Store"), tr("Store the edit"));
    return QString();
}

SurfaceLamps::State BoardTransport::editLamp(quint32 universe, quint32 channel) const
{
    using L = SurfaceLamps;
    const SurfaceLayout l = layoutOf(universe);
    const SurfaceLayout::Strips &s = l.strips();
    auto is = [&l, channel](const char *k) { return channel == l.transportKey(QLatin1String(k)); };
    const bool design = m_doc->mode() == Doc::Design;
    ShowTreeController *st = m_doc->showTree();
    LayerRides *rides = m_doc->controlMap() != nullptr ? m_doc->controlMap()->layerRides() : nullptr;
    const BoardCueEdit *bce = m_doc->programmer() != nullptr ? m_doc->programmer()->boardCueEdit() : nullptr;
    const bool pending = (rides != nullptr && rides->hasPending()) || (bce != nullptr && bce->hasPending())
                         || !m_hitRides.isEmpty() || !m_moveRides.isEmpty();
    const bool build = mode(universe) == Build;
    if (is("jog"))
        return L::Dark;
    if (is("scrub"))
        return jogActs(universe) ? L::Live : L::Dark;
    if (build && (is("addScene") || is("addEfx")))
        return design && m_build.addNew && m_build.title && !m_build.title().isEmpty() ? L::Live : L::Dark;
    if (is("save"))
        return m_edit.save ? L::Live : L::Dark;
    if (is("cancel"))
        return (rides != nullptr && rides->hasRides()) || (bce != nullptr && bce->hasPending())
                       || effectPickPending(universe) || !m_hitRides.isEmpty() || !m_moveRides.isEmpty()
                   ? L::Live : L::Dark;
    // A fader change not stored yet: UNDO puts it back first (the jog's effect swap too).
    if (is("undo") && design && (pending || effectPickPending(universe)))
        return L::Live;
    if (is("undo") && build)
        return design && m_build.undoText && !m_build.undoText().isEmpty() ? L::Live : L::Dark;
    if (is("undo"))
        return design && st != nullptr && !st->undoSteps().isEmpty() ? L::Live : L::Dark;
    if (is("enter"))
    {
        if (design && (pending || effectPickPending(universe)))
            return L::Engaged;
        // ENTER with nothing to store: lit for a moment (flashEnter()).
        const qint64 t = m_clock ? m_clock() : SteadyClock::ms();
        return m_enterFlashAt.contains(universe) && t - m_enterFlashAt.value(universe) < kEnterFlashMs
                   ? L::On : L::Dark;
    }
    for (const char *k : { "up", "down", "left", "right" })
        if (is(k))
            return navLamp(universe, l, channel);
    if (!design)
        return L::Dark;     // the strips' edits are refused in Operate
    // The colour / beam keys: engaged while the V-Pots turn that (boardtransportvpots.cpp).
    if (is("attrEffect"))
        return level(universe) == Level::Effect ? L::Engaged : L::Live;
    if (is("attrColour") || is("attrBeam"))
        return (level(universe) == Level::Layer || level(universe) == Level::Cue)
                       && vpotFamily(universe) == (is("attrColour") ? VPots::Colour : VPots::Beam)
                   ? L::Engaged : L::Live;
    if (level(universe) != Level::Cue && !s.rec.contains(channel))
        return fixtureKeyLamp(universe, l, channel);
    for (const QList<quint32> *keys : { &s.sel, &s.mute, &s.solo, &s.rec })
    {
        const int strip = int(keys->indexOf(channel));
        if (strip < 0)
            continue;
        const quint32 layer = stripLayer(universe, strip);
        if (layer == kNone && keys != &s.rec && stripHit(universe, strip) != kNone)
            return hitKeyLamp(universe, strip, keys == &s.sel ? 0 : keys == &s.mute ? 1 : 2);
        if (layer == kNone && stripHit(universe, strip) == kNone && stripMove(universe, strip) != kNone)
            return moveKeyLamp(universe, strip, keys == &s.sel ? 0 : keys == &s.mute ? 1 : keys == &s.solo ? 2 : 3);
        if (build && keys == &s.sel)
        {
            if (!buildLayerOn(universe, strip, nullptr))
                return L::Dark;
            return m_build.openLayerIndex && m_build.openLayerIndex() == m_layerOffset.value(universe, 0) + strip
                       ? L::Engaged : L::Live;
        }
        if (layer == kNone)
            return L::Dark;
        const quint32 cue = stripCue(universe, strip);
        if (keys == &s.sel)
            return m_edit.openLayerId && m_edit.openLayerId() == layer ? L::Engaged : L::Live;
        if (keys == &s.mute)
            return st != nullptr && st->isPreviewMuted(cue, layer) ? L::Engaged : L::Live;
        if (keys == &s.solo)
            return st != nullptr && st->previewSoloLayer() == layer && st->previewedCue() == cue ? L::Engaged
                                                                                                 : L::Live;
        if (!pending)
            return L::Dark;
        return rides != nullptr && rides->isRiding(layer) ? L::Engaged : L::Live;
    }
    return L::Dark;
}
