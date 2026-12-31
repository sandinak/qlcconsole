/*
  Q Light Controller Plus
  boardcueedit.cpp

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

#include "boardcueedit.h"
#include "steadyclock.h"
#include "showtreecontroller.h"
#include "refinesession.h"
#include "encoderbank.h"
#include "outputrulekeeper.h"
#include "boardtransport.h"
#include "controlmap.h"
#include <QDateTime>
#include <QScopeGuard>
#include <algorithm>
#include "doc.h"

using namespace ShowTree;

BoardCueEdit::BoardCueEdit(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_openCue(invalidId())
{
    /* Into Operate the pending changes go (rule 8: a surface never edits
       while the show runs). Connected before the session is made, so it
       runs before the session's own mode handler: the session never sends
       them to a cue that is running ("quiet Refine" is the pad's, Q130). */
    if (m_doc != nullptr)
    {
        connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode mode) {
            if (mode != Doc::Operate || m_session == nullptr || !m_session->isActive())
                return;
            const int n = pendingCount();
            const QString cue = cueText(m_session->cueId());
            m_session->stop();
            if (n > 0)
                say(tr("Operate: %1 on cue %2 not recorded let go (a board edits in Design only).")
                        .arg(changes(n), cue));
            emit changed();
        });
        connect(m_doc, &Doc::clearing, this, [this]() {
            if (m_session != nullptr)
                m_session->stop();
            m_openCue = invalidId();
            m_openTarget = Target();
        });
    }
    m_session = new RefineSession(doc, this);
    // A board's edit: no blink, no dimming of the rest, no voice.
    m_session->setFlashEnabled(false);
    m_session->setLightsFeedback(false);
    connect(m_session, &RefineSession::announce, this, [this](const QString &text, int) {
        if (!m_quiet && m_doc != nullptr && m_doc->mode() == Doc::Design)
            say(text);
    });
    connect(m_session, &RefineSession::changed, this, &BoardCueEdit::changed);
    connect(m_session, &RefineSession::stopped, this, &BoardCueEdit::changed);
}

BoardCueEdit::~BoardCueEdit()
{
}

QString BoardCueEdit::changes(int n)
{
    return n == 1 ? tr("1 change") : tr("%1 changes").arg(n);
}

void BoardCueEdit::say(const QString &text)
{
    if (!text.isEmpty())
        emit said(text);
}

QString BoardCueEdit::cueText(quint32 cueId) const
{
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    const CueList *list = st != nullptr ? st->listOfCue(cueId) : nullptr;
    if (list == nullptr)
        return QString();
    return st->cueLabel(*list, list->indexOf(cueId));
}

void BoardCueEdit::setOpenLayer(quint32 cueId, const Target &target)
{
    if (cueId == m_openCue && target == m_openTarget)
        return;
    m_openCue = cueId;
    m_openTarget = target;
    /* Another cue, nothing pending: the session lets go (the next turn
       starts it there). Pending changes stay with their cue. */
    if (m_session->isActive() && !m_session->hasPending() && m_session->cueId() != cueId)
        m_session->stop();
    emit changed();
}

bool BoardCueEdit::begin(QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    if (st == nullptr)
        return false;
    if (m_doc->mode() == Doc::Operate)
        return refuse(tr("Encoders are off in Operate -- switch to Design to edit."));
    /* E9: while the emergency stop holds the show, no turn puts light back
       on the rig (the session's overrides would). */
    if (const OutputRuleKeeper *keeper = m_doc->outputRuleKeeper())
        if (keeper->emergencyStopped())
            return refuse(tr("The emergency stop holds the show: a board turns nothing until it is over."));
    if (m_openCue == invalidId() || st->cue(m_openCue) == nullptr || m_openTarget.isEmpty())
        return refuse(tr("Open a layer of a cue in the Show Tree to turn it from the board."));
    /* A pad's Focus this cue or Quick focus at work: one tool on the rig at
       a time, asked at every turn (the pad may have started since). */
    {
        QString busy;
        if (m_startGuard && !m_startGuard(&busy))
            return refuse(busy);
    }
    if (m_session->isActive() && m_session->cueId() != m_openCue)
    {
        if (m_session->hasPending())
            return refuse(tr("Cue %1 has %2 not kept: Record into Cue keeps them there, Drop lets them go.")
                              .arg(cueText(m_session->cueId()), changes(m_session->pendingCount())));
        m_session->stop();
    }
    if (!m_session->isActive())
    {
        QString no;
        m_quiet = true;
        const bool ok = m_session->start(m_openCue, invalidId(), &no);
        m_quiet = false;
        if (!ok)
            return refuse(no.isEmpty() ? tr("This cue has no layer on fixtures to turn.") : no);
    }
    quint32 id = m_session->layerIdFor(m_openTarget);
    /* The cue's layers changed since the session started (a layer added,
       a keep undone): with nothing pending, start it again on the cue as
       it is now. */
    if (id == invalidId() && !m_session->hasPending())
    {
        m_session->stop();
        QString no;
        m_quiet = true;
        const bool ok = m_session->start(m_openCue, invalidId(), &no);
        m_quiet = false;
        if (!ok)
            return refuse(no.isEmpty() ? tr("This cue has no layer on fixtures to turn.") : no);
        id = m_session->layerIdFor(m_openTarget);
    }
    const int at = m_session->layers().indexOf(id);
    if (id == invalidId() || at < 0)
        return refuse(tr("%1 can't be turned from a board: only a cue's layers on fixtures can "
                         "(not a sub-layer, not a whole function).").arg(st->targetLabel(m_openTarget)));
    if (m_session->layerIndex() != at)
        m_session->setLayerIndex(at);
    if (m_session->scope() != RefineSession::LayerScope)
        m_session->setScope(RefineSession::LayerScope);
    return true;
}

bool BoardCueEdit::setFixtureLevel(quint32 fixtureId, int level)
{
    QString why;
    if (!begin(&why))
    {
        say(why);
        emit changed();
        return false;
    }
    if (m_session->isTrackedLayer())
    {
        say(tr("%1 is tracked in from cue %2: store it in this cue first (ride it and ENTER), then set its lights one by one.")
                .arg(m_doc->showTree()->targetLabel(m_openTarget), cueText(m_session->trackedSource())));
        return false;
    }
    if (!m_session->pickFixture(fixtureId))
    {
        say(tr("That light is not in %1.").arg(m_doc->showTree()->targetLabel(m_openTarget)));
        return false;
    }
    const bool ok = m_session->setLevel(float(qBound(0, level, 255)));
    // The encoders stay on the whole layer.
    m_session->setScope(RefineSession::LayerScope);
    return ok;
}

bool BoardCueEdit::pendingFixtureLevel(quint32 fixtureId, int *level) const
{
    int v = 0;
    if (!m_session->isActive() || m_session->cueId() != m_openCue || !m_session->pendingLevel(fixtureId, v))
        return false;
    if (level != nullptr)
        *level = v;
    return true;
}

bool BoardCueEdit::setColourPart(quint32 fixtureId, int part, int value, const QList<int> &from)
{
    QString why;
    if (!begin(&why))
    {
        say(why);
        emit changed();
        return false;
    }
    if (fixtureId != invalidId())
    {
        if (m_session->isTrackedLayer())
        {
            say(tr("%1 is tracked in from cue %2: store it in this cue first, then set its lights one by one.")
                    .arg(m_doc->showTree()->targetLabel(m_openTarget), cueText(m_session->trackedSource())));
            return false;
        }
        if (!m_session->pickFixture(fixtureId))
        {
            say(tr("That light is not in %1.").arg(m_doc->showTree()->targetLabel(m_openTarget)));
            return false;
        }
    }
    const bool ok = m_session->setColourPart(part, value, from);
    if (fixtureId != invalidId())
        m_session->setScope(RefineSession::LayerScope);
    return ok;
}

bool BoardCueEdit::pendingColourPart(quint32 fixtureId, int part, int *value) const
{
    int v = 0;
    if (!m_session->isActive() || m_session->cueId() != m_openCue || !m_session->pendingColourPart(fixtureId, part, v))
        return false;
    if (value != nullptr)
        *value = v;
    return true;
}

bool BoardCueEdit::aim(quint32 fixtureId, float dPan, float dTilt, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (dPan == 0.0f && dTilt == 0.0f)
        return false;
    QString no;
    if (!begin(&no))
        return refuse(no);
    if (fixtureId != invalidId())
    {
        if (m_session->isTrackedLayer())
            return refuse(tr("%1 is tracked in from cue %2: store it in this cue first, then aim its lights one by one.")
                              .arg(m_doc->showTree()->targetLabel(m_openTarget), cueText(m_session->trackedSource())));
        // Fifty times a second while a stick is held: the scope's own line is not said.
        m_quiet = true;
        const bool picked = m_session->pickFixture(fixtureId);
        m_quiet = false;
        if (!picked)
            return refuse(tr("That light is not in %1.").arg(m_doc->showTree()->targetLabel(m_openTarget)));
    }
    const bool ok = m_session->nudgePosition(dPan, dTilt);
    // The encoders stay on the whole layer.
    if (fixtureId != invalidId())
    {
        m_quiet = true;
        m_session->setScope(RefineSession::LayerScope);
        m_quiet = false;
    }
    emit changed();
    return ok;
}

float BoardCueEdit::accelFor(int key, bool fine)
{
    const qint64 now = m_clock ? m_clock() : SteadyClock::ms();
    if (!fine && key == m_accelSlot && now - m_accelAt < kAccelMs)
        m_accel = qMin(kMaxAccel, m_accel * 1.5f);
    else
        m_accel = 1.0f;
    m_accelSlot = key;
    m_accelAt = now;
    return m_accel;
}

bool BoardCueEdit::pickQuietly(quint32 fixtureId, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (m_session->isTrackedLayer())
        return refuse(tr("%1 is tracked in from cue %2: store it in this cue first, then set its lights one by one.")
                          .arg(m_doc->showTree()->targetLabel(m_openTarget), cueText(m_session->trackedSource())));
    m_quiet = true;
    const bool picked = m_session->pickFixture(fixtureId);
    m_quiet = false;
    if (!picked)
        return refuse(tr("That light is not in %1.").arg(m_doc->showTree()->targetLabel(m_openTarget)));
    return true;
}

bool BoardCueEdit::turnLight(quint32 fixtureId, LightPart part, int detents, const QList<int> &shownColour,
                             QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (detents == 0)
        return false;
    if (part == Pan || part == Tilt)
    {
        // As a pad's stick: the light's own position, faster turned quickly.
        const float step = float(detents) * degreeStep(false) * accelFor(1000 + int(part), false);
        const bool ok = aim(fixtureId, part == Pan ? step : 0.0f, part == Tilt ? step : 0.0f, why);
        if (ok)
            emit aimedFromBoard();
        return ok;
    }
    if (part >= Red && part <= UV)
    {
        const int index = int(part) - int(Red);
        const int now = qMax(0, shownColour.value(index, 0));
        const int to = qBound(0, now + detents * int(levelStep(false)), 255);
        if (to == now)
            return false;   // at the end already
        QString no;
        if (!begin(&no))
            return refuse(no);
        if (!pickQuietly(fixtureId, why))
            return false;
        const bool ok = m_session->setColourPart(index, to, shownColour);
        m_quiet = true;
        m_session->setScope(RefineSession::LayerScope);
        m_quiet = false;
        emit changed();
        return ok;
    }
    QString no;
    if (!begin(&no))
        return refuse(no);
    if (!pickQuietly(fixtureId, why))
        return false;
    bool ok = false;
    if (part == Zoom)
        ok = m_session->nudgeZoom(float(detents) * degreeStep(false));
    else if (part == Focus)
        ok = m_session->nudgeFocus(detents * focusStep(false));
    else if (part == Gobo)
    {
        m_session->setPage(RefineSession::GoboPage);
        for (int i = 0; i < qMin(qAbs(detents), 8); ++i)
            ok = m_session->stepPalette(detents > 0 ? 1 : -1) || ok;
    }
    m_quiet = true;
    m_session->setScope(RefineSession::LayerScope);
    m_quiet = false;
    emit changed();
    return ok;
}

bool BoardCueEdit::turnLayer(quint32 cueId, const ShowTree::Target &target, LightPart part, int detents,
                             const QHash<quint32, QList<int>> &shownColour, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (detents == 0 || target.isEmpty())
        return false;
    // The strip's layer for this turn; the one open from the tree again after it.
    const quint32 wasCue = m_openCue;
    const ShowTree::Target wasTarget = m_openTarget;
    m_openCue = cueId;
    m_openTarget = target;
    const auto back = qScopeGuard([this, wasCue, wasTarget]() {
        m_openCue = wasCue;
        m_openTarget = wasTarget;
        emit changed();
    });
    QString no;
    if (part >= Red && part <= UV)
    {
        const int index = int(part) - int(Red);
        // Each light's step from where it shows; the lights already at the end stay there.
        QList<quint32> lights;
        for (auto it = shownColour.constBegin(); it != shownColour.constEnd(); ++it)
            if (it.value().value(index, -1) >= 0)
                lights << it.key();
        std::sort(lights.begin(), lights.end());
        if (lights.isEmpty())
            return refuse(tr("No colour mixing here."));
        bool same = true;
        for (quint32 fid : std::as_const(lights))
            same = same && shownColour.value(fid) == shownColour.value(lights.first());
        auto stepped = [&shownColour, index, detents](quint32 fid) {
            return qBound(0, shownColour.value(fid).value(index) + detents * int(levelStep(false)), 255);
        };
        bool moves = false;
        for (quint32 fid : std::as_const(lights))
            moves = moves || stepped(fid) != shownColour.value(fid).value(index);
        if (!moves)
            return false;   // at the end already
        if (!begin(&no))
            return refuse(no);
        if (same)
            return m_session->setColourPart(index, stepped(lights.first()), shownColour.value(lights.first()));
        // Mixed colours: each light's own, by the same amount.
        bool ok = false;
        for (quint32 fid : std::as_const(lights))
        {
            if (!pickQuietly(fid, why))
                break;
            ok = m_session->setColourPart(index, stepped(fid), shownColour.value(fid)) || ok;
        }
        m_quiet = true;
        m_session->setScope(RefineSession::LayerScope);
        m_quiet = false;
        return ok;
    }
    if (!begin(&no))
        return refuse(no);
    if (part == Pan || part == Tilt)
    {
        const float step = float(detents) * degreeStep(false) * accelFor(1100 + int(part), false);
        const bool ok = m_session->nudgePosition(part == Pan ? step : 0.0f, part == Tilt ? step : 0.0f);
        // An aimed layer: the session says why (as a pad's stick).
        if (ok)
            emit aimedFromBoard();
        return ok;
    }
    if (part == Zoom)
        return m_session->nudgeZoom(float(detents) * degreeStep(false));
    if (part == Focus)
        return m_session->nudgeFocus(detents * focusStep(false));
    if (part == Gobo)
    {
        m_session->setPage(RefineSession::GoboPage);
        bool ok = false;
        for (int i = 0; i < qMin(qAbs(detents), 8); ++i)
            ok = m_session->stepPalette(detents > 0 ? 1 : -1) || ok;
        return ok;
    }
    return false;
}

bool BoardCueEdit::turn(int bank, int slot, int detents, bool fine)
{
    if (detents == 0)
        return false;
    QString why;
    if (!begin(&why))
    {
        say(why);
        emit changed();
        return false;
    }
    const float d = float(detents);
    bool ok = false;
    auto notHere = [this, bank, slot]() {
        say(tr("%1 is not turned on a cue layer from a board: Intensity, Pan, Tilt, Zoom, Focus, "
               "and the colour and gobo palettes are.").arg(EncoderBank::slotName(bank, slot)));
        return false;
    };
    auto steps = [this, detents](RefineSession::Page page) {
        m_session->setPage(page);
        const int n = qBound(-8, detents, 8);
        bool any = false;
        for (int i = 0; i < qAbs(n); ++i)
            any = m_session->stepPalette(n > 0 ? 1 : -1) || any;
        return any;
    };
    switch (bank)
    {
        case EncoderBank::IntensityBank:
            ok = slot == 0 ? m_session->nudgeLevel(d * levelStep(fine)) : notHere();
            break;
        case EncoderBank::ColourBank:
            ok = steps(RefineSession::ColourPage);
            break;
        case EncoderBank::PositionBank:
        {
            if (slot != 0 && slot != 1)
            {
                ok = notHere();
                break;
            }
            /* Without a game pad the V-Pots aim (spare-keys plan step 2b):
               turned quickly they speed up, up to kMaxAccel, so a light
               crosses the stage in a few turns and still lands to a degree. */
            const float step = d * degreeStep(fine) * accelFor(bank * 16 + slot, fine);
            const float dPan = slot == 0 ? step : 0.0f, dTilt = slot == 1 ? step : 0.0f;
            // The light picked on a board inside the layer, as a pad aims it.
            quint32 picked = invalidId();
            const BoardTransport *bt = m_doc->controlMap() != nullptr ? m_doc->controlMap()->transport() : nullptr;
            if (bt != nullptr && bt->aimTarget(&picked) && picked != invalidId())
            {
                QString no;
                ok = aim(picked, dPan, dTilt, &no);
                if (!ok && !no.isEmpty())
                    say(no);
            }
            else
                ok = m_session->nudgePosition(dPan, dTilt);
            break;
        }
        case EncoderBank::BeamBank:
            if (slot == 0)
                ok = m_session->nudgeZoom(d * degreeStep(fine));
            else if (slot == 1)
                ok = m_session->nudgeFocus(detents * focusStep(fine));
            else
                ok = notHere();
            break;
        case EncoderBank::GoboBank:
            ok = slot == 0 ? steps(RefineSession::GoboPage) : notHere();
            break;
        default:
            break;
    }
    emit changed();
    return ok;
}

bool BoardCueEdit::keep(bool atSource, QString *why)
{
    const QString what = atSource ? tr("Update Cue") : tr("Record into Cue");
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (m_doc == nullptr || m_doc->showTree() == nullptr)
        return false;
    if (m_doc->mode() == Doc::Operate)
        return refuse(tr("%1 is off in Operate: a board never edits the show while it runs. Switch to "
                         "Design.").arg(what));
    if (!hasPending())
        return refuse(tr("%1: nothing to keep. Open a layer of a cue in the Show Tree and turn the "
                         "encoders first.").arg(what));
    const quint32 cue = m_session->cueId();
    const bool tracked = m_session->isTrackedLayer();
    const quint32 source = tracked ? m_session->trackedSource() : invalidId();
    const int n = m_session->pendingCount();
    QString no;
    m_quiet = true;
    const bool ok = atSource ? m_session->keepAtSource(&no) : m_session->keep(&no);
    m_quiet = false;
    emit changed();
    if (!ok)
    {
        /* A reusable layer or cue: the session waits for the same key
           again (its own wording names the pad's A; a board has none). */
        if (m_session->hasWarningPending())
        {
            const QStringList users = m_session->sharedUsers();
            const QString where = users.size() == 1
                ? users.first()
                : tr("%1 and %2 more").arg(users.value(0)).arg(users.size() - 1);
            return refuse(tr("This layer is reusable: it is also used in %1. Press %2 again to change it "
                             "there too, or Drop.").arg(where, what));
        }
        return refuse(no.isEmpty() ? tr("%1: the Show Tree did not take the change.").arg(what) : no);
    }
    QString text;
    if (!atSource)
        text = tr("Recorded %1 into cue %2.").arg(changes(n), cueText(cue));
    else if (tracked && source != invalidId())
        text = tr("Updated cue %1: %2 kept where they track from, so they carry on from there.")
                   .arg(cueText(source), changes(n));
    else
        text = tr("Updated cue %1: %2 kept in its own layer.").arg(cueText(cue), changes(n));
    say(text);
    return true;
}

bool BoardCueEdit::record(QString *why)
{
    return keep(false, why);
}

bool BoardCueEdit::update(QString *why)
{
    return keep(true, why);
}

void BoardCueEdit::drop()
{
    if (!m_session->isActive())
        return;
    const int n = pendingCount();
    const QString cue = cueText(m_session->cueId());
    m_session->revert();
    m_session->stop();
    if (n > 0)
        say(tr("Dropped %1: the stage is back to cue %2.").arg(changes(n), cue));
    emit changed();
}

void BoardCueEdit::endForStop()
{
    if (!m_session->isActive())
        return;
    m_session->revert();
    m_session->stop();
    emit changed();
}

bool BoardCueEdit::hasPending() const
{
    return m_session->isActive() && m_session->hasPending();
}

int BoardCueEdit::pendingCount() const
{
    return hasPending() ? m_session->pendingCount() : 0;
}

quint32 BoardCueEdit::pendingCue() const
{
    return hasPending() ? m_session->cueId() : invalidId();
}

QString BoardCueEdit::line() const
{
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    if (st == nullptr)
        return QString();
    const int n = pendingCount();
    const quint32 pending = pendingCue();
    if (m_doc->mode() == Doc::Operate)
        return m_openCue != invalidId() ? tr("off in Operate (switch to Design to edit)") : QString();
    if (pending != invalidId() && pending != m_openCue)
        return tr("%1 on cue %2 not kept · Record into Cue keeps them there, Drop lets them go")
            .arg(changes(n), cueText(pending));
    if (m_openCue == invalidId() || st->cue(m_openCue) == nullptr || m_openTarget.isEmpty())
        return QString();
    QString layer = st->targetLabel(m_openTarget);
    if (const Cue *c = st->cue(m_openCue))
        for (const Layer &l : c->layers)
            if (l.target == m_openTarget && !l.name.isEmpty())
                layer = l.name;
    QString out = tr("cue %1 · layer %2").arg(cueText(m_openCue), layer);
    if (n > 0)
        out += tr(" · %1 not kept: Record into Cue keeps them").arg(changes(n));
    return out;
}
