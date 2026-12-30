/*
  Q Light Controller Plus
  showtreereplay.cpp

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
 * Replay (Design): play the cue in edit again from its start.
 *
 * Picking a cue in Design snaps it up: what is in edit is what shows. To see
 * it arrive -- its fades, a wave that runs once, a transition -- it has to
 * leave first. Replay puts the stage back to the end of the cue before, as
 * GO would have left it, holds that long enough to be seen, and plays the
 * cue from there.
 *
 * It is the Design preview throughout (previewParent(), the edit override,
 * the run held off stage, the machinery held): syncPreview() still starts
 * and stops everything, only what it wants differs:
 *
 *   Back     the look before, at once (Scene::setSnap()). What both cues
 *            play keeps running, as it does over a GO.
 *   Forward  the cue, with its fade in; what only the cue before played
 *            leaves over that cue's own fade out.
 *
 * Anything else that takes the preview -- another cue picked, a GO, Operate,
 * Stop -- ends it.
 */

#include <QMetaMethod>
#include <QSettings>
#include <QTimer>

#include "effectscriptrunner.h"
#include "showtreecontroller.h"
#include "collection.h"
#include "function.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
constexpr int kPollMs = 20;
/* What replays is let go of at the next tick; one that never leaves (a
   script that won't stop) must not hold the stage on the look before. */
constexpr int kBackLimitMs = 2000;
/* Past the last fade: the timer thread starts a tick or two late. */
constexpr int kSettleMs = 200;
/* A fade time with no end, or a runaway one. */
constexpr uint kLongestMs = 600000;

int timeMs(uint ms)
{
    return ms > kLongestMs ? 0 : int(ms);
}
}

QList<quint32> ShowTreeController::cueFunctions(quint32 cueId) const
{
    QList<quint32> out;
    const Cue *c = cue(cueId);
    if (c == nullptr)
        return out;
    if (isTrying() && cueId == m_tryCue)
    {
        for (quint32 fid : m_tryFunctions)
            if (m_doc->function(fid) != nullptr)
                out << fid;
        return out;
    }
    if (const Collection *coll = qobject_cast<const Collection *>(m_doc->function(c->collection)))
        for (quint32 fid : coll->functions())
            if (m_doc->function(fid) != nullptr && !out.contains(fid))
                out << fid;
    return out;
}

quint32 ShowTreeController::cueBefore(quint32 cueId) const
{
    const CueList *list = listOfCue(cueId);
    if (list == nullptr || list->looks)
        return invalidId();     // a hit comes over whatever plays
    for (int i = list->indexOf(cueId) - 1; i >= 0; --i)
    {
        const Cue &c = list->cues.at(i);
        if (c.skip)
            continue;
        // GO leaves it from its last sub-cue.
        for (const Production &p : m_productions)
            for (const CueList &sub : p.lists)
                if (sub.isSubCues() && sub.subOf == c.id)
                    for (int s = int(sub.cues.count()) - 1; s >= 0; --s)
                        if (!sub.cues.at(s).skip)
                            return sub.cues.at(s).id;
        return c.id;
    }
    return list->isSubCues() ? list->subOf : invalidId();
}

bool ShowTreeController::replay(quint32 cueId, quint32 layerId, QString *why)
{
    auto no = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    const Cue *c = cue(cueId);
    if (c == nullptr)
        return no(tr("Pick a cue, a layer or a hit to replay"));
    if (m_doc->isLocked())
        return no(tr("Replay is for editing: in Operate, GO plays the cues"));
    if (m_doc->masterTimer() == nullptr)
        return no(QString());

    /* A hit is fired, as a tap on its key fires it: over its cue, to full,
       then out by itself. (Soloed, it is up already: it goes out and comes
       in again, as a cue's layer does.) */
    if (isLook(cueId) && m_soloCue != cueId)
    {
        if (cueFunctions(cueId).isEmpty())
            return no(tr("This hit plays nothing yet"));
        if (!replayHit(cueId))
            return false;
        emit replayed(cueId, layerId);
        return true;
    }
    if (layerId == invalidId() && m_soloCue == cueId)
        layerId = m_soloLayer;      // Solo: it alone is what plays

    const QList<quint32> now = cueFunctions(cueId);
    const quint32 previous = cueBefore(cueId);
    QList<quint32> base;
    QSet<quint32> set;
    uint fadeIn = c->fadeIn, fadeOut = c->fadeOut;
    int fadeShape = c->fadeShape;

    if (layerId == invalidId())
    {
        base = cueFunctions(previous);
        for (quint32 fid : now)
            if (!base.contains(fid))
                set.insert(fid);
        if (set.isEmpty() && base.count() == now.count())
            return no(now.isEmpty() ? tr("This cue plays nothing yet")
                                    : tr("Nothing changes in this cue: every layer is carried in. "
                                         "Right-click a layer to replay it"));
    }
    else
    {
        bool found = false;
        const QSet<quint32> layer = layerFunctions(cueId, layerId, &found);
        for (quint32 fid : now)
            if (layer.contains(fid))
                set.insert(fid);
            else
                base << fid;
        if (!found || set.isEmpty())
            return no(tr("This layer plays nothing in this cue"));
        // Where each of its targets stood before: the nearest cue back
        // whose scene there is not this same one (a layer carried in
        // plays from where it was set).
        ResolvedCue rc;
        resolvedCue(cueId, &rc);
        for (const ResolvedLayer &rl : rc.layers)
        {
            const quint32 sid = rl.target.isOpaque() ? rl.target.function : layerScene(cueId, rl.target);
            if (!set.contains(sid))
                continue;
            if (rl.layerId == layerId && !rl.own)
                if (const Cue *from = cue(rl.fromCue))
                {
                    fadeIn = from->fadeIn;
                    fadeOut = from->fadeOut;
                    fadeShape = from->fadeShape;
                }
            if (rl.target.isOpaque())
                continue;
            for (quint32 before = previous; before != invalidId(); before = cueBefore(before))
            {
                const quint32 was = layerScene(before, rl.target);
                if (was == sid)
                    continue;
                if (was != Function::invalidId() && cueFunctions(before).contains(was)
                    && !base.contains(was) && !set.contains(was))
                    base << was;
                break;
            }
        }
        // Soloed, it comes in alone, from what its own lights had.
        if (m_soloLayer != invalidId() && m_soloCue == cueId)
            for (quint32 fid : now)
                base.removeAll(fid);
    }
    // Muted in the preview: not there before either.
    if (m_muteCue == cueId)
        for (quint32 muted : std::as_const(m_muteLayers))
        {
            bool found = false;
            for (quint32 fid : layerFunctions(cueId, muted, &found))
                base.removeAll(fid);
        }

    endReplay();                // pressed again: from the start
    m_previewCue = cueId;
    // A hit comes over the cue under it, up all the while (Solo: alone).
    const quint32 under = previewUnderCue();
    for (quint32 fid : cueFunctions(under))
        if (!base.contains(fid) && !set.contains(fid))
            base << fid;
    setEditedCue(cueId);
    m_previewHeld = false;      // the latest action wins, as Play
    releaseStopHold();
    m_replayCue = cueId;
    m_replayBase = base;
    m_replaySet = set;
    m_replayFadeIn = fadeIn;
    m_replayFadeOut = fadeOut;
    m_replayFadeShape = fadeShape;
    const Cue *left = cue(previous);
    m_replayBaseFadeOut = left != nullptr ? left->fadeOut : 0;
    m_replayOff = false;
    m_replayStage = ReplayStage::Back;
    m_replayClock.start();
    if (m_replayTimer == nullptr)
    {
        m_replayTimer = new QTimer(this);
        m_replayTimer->setInterval(kPollMs);
        connect(m_replayTimer, &QTimer::timeout, this, &ShowTreeController::slotReplayTick);
    }
    m_replayTimer->start();
    syncPreview();
    if (!isReplaying())
        return false;
    emit replayed(cueId, layerId);
    return true;
}

bool ShowTreeController::askReplay(QString *why)
{
    if (m_doc->isLocked() || cue(m_editedCue) == nullptr)
    {
        if (why != nullptr)
            *why = m_doc->isLocked() ? tr("Replay is for editing: in Operate, GO plays the cues")
                                     : tr("Pick a cue, a layer or a hit to replay");
        return false;
    }
    if (!isSignalConnected(QMetaMethod::fromSignal(&ShowTreeController::replayAsked)))
        return replay(m_editedCue, invalidId(), why);
    emit replayAsked();
    return true;
}

bool ShowTreeController::canReplay() const
{
    if (m_doc->isLocked() || cue(m_editedCue) == nullptr)
        return false;
    // As replay() asks it: something comes in, or something goes.
    const QList<quint32> now = cueFunctions(m_editedCue);
    const QList<quint32> before = cueFunctions(cueBefore(m_editedCue));
    for (quint32 fid : now)
        if (!before.contains(fid))
            return true;
    return now.count() != before.count();
}

void ShowTreeController::replayWant(PreviewState state, QList<quint32> *want)
{
    if (m_replayStage == ReplayStage::None)
        return;
    if (m_previewCue != m_replayCue || (state != PreviewState::Playing && state != PreviewState::Dark))
    {
        endReplay();
        return;
    }
    if (m_replayStage == ReplayStage::Back)
    {
        want->clear();
        for (quint32 fid : std::as_const(m_replayBase))
            if (m_doc->function(fid) != nullptr)
                *want << fid;
    }
}

void ShowTreeController::startPreviewed(Function *f)
{
    Scene *s = qobject_cast<Scene *>(f);
    if (s != nullptr)
        s->setEditOverride(true);
    if (m_replayStage == ReplayStage::None || f->sources().contains(previewParent()))
    {
        f->start(m_doc->masterTimer(), previewParent());
        return;
    }
    const bool back = m_replayStage == ReplayStage::Back;
    if (s != nullptr)
    {
        s->setSnap(back);
        if (back)
            m_replaySnapped.insert(f->id());
        else
            m_replaySnapped.remove(f->id());
    }
    if (f->isRunning())
    {
        // A list running for real plays it too, held off stage: this one
        // scene, from its start again.
        f->start(m_doc->masterTimer(), previewParent());
        if (s != nullptr && !back)
        {
            s->resetRuntime();
            if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
                runner->syncScene(s->id());
        }
        return;
    }
    m_replayFaded.insert(f->id());
    f->setInheritedFadeShape(back ? 0 : m_replayFadeShape);
    if (s != nullptr)
        s->setPlayWaits(!back);
    f->start(m_doc->masterTimer(), previewParent(), 0,
             back ? 0 : m_replayFadeIn, back ? m_replayBaseFadeOut : m_replayFadeOut);
}

void ShowTreeController::stopPreviewed(Function *f)
{
    Scene *s = qobject_cast<Scene *>(f);
    // Back to plain HTP/LTP first: if the real list holds it too, it plays
    // on as the list's; if not, it fades into what's under it.
    if (s != nullptr)
        s->setEditOverride(false);
    if (m_replayStage != ReplayStage::None && f->sources().count() == 1)
    {
        // Off at once to come in again; or, the look before leaving as the
        // cue comes, over the time it was started with.
        const bool back = m_replayStage == ReplayStage::Back;
        if (back)
            f->setOverrideFadeOutSpeed(0);
        else
            f->setOverrideFadeOutSpeed(m_replayBaseFadeOut);
        if (s != nullptr)
        {
            s->setSnap(back);
            if (back)
                m_replaySnapped.insert(f->id());
            else
                m_replaySnapped.remove(f->id());
        }
    }
    f->stop(previewParent());
}

void ShowTreeController::slotReplayTick()
{
    if (m_replayStage == ReplayStage::None)
    {
        m_replayTimer->stop();
        return;
    }
    const qint64 at = m_replayClock.elapsed();
    if (m_replayStage == ReplayStage::Forward)
    {
        if (at >= m_replayForwardMs)
        {
            endReplay();
            emit previewChanged();
        }
        return;
    }
    bool off = true;
    for (quint32 fid : std::as_const(m_replaySet))
        if (const Function *f = m_doc->function(fid))
            off = off && !(f->isRunning() && f->stopped());
    // Off for two looks running: its effects are let go of on this thread,
    // just after it stops.
    const bool settled = off && m_replayOff;
    m_replayOff = off;
    if (at < kReplayBackMs || (!settled && at < kBackLimitMs))
        return;

    int longest = qMax(timeMs(m_replayFadeIn), timeMs(m_replayBaseFadeOut));
    for (quint32 fid : cueFunctions(m_replayCue))
        if (const Scene *s = qobject_cast<const Scene *>(m_doc->function(fid)))
        {
            longest = qMax(longest, timeMs(s->transitionIn().time));
            const auto fades = s->paletteFades();
            for (const PaletteFade &pf : fades)
                longest = qMax(longest, timeMs(pf.delayMs)
                                            + (pf.fadeInMs >= 0 ? timeMs(uint(pf.fadeInMs)) : timeMs(m_replayFadeIn)));
        }
    m_replayForwardMs = longest + kSettleMs;
    m_replayStage = ReplayStage::Forward;
    m_replayClock.start();
    syncPreview();
}

void ShowTreeController::endReplay()
{
    if (m_replayStage == ReplayStage::None)
        return;
    m_replayStage = ReplayStage::None;
    m_replayTimer->stop();
    for (quint32 fid : std::as_const(m_replaySnapped))
        if (Scene *s = qobject_cast<Scene *>(m_doc->function(fid)))
            s->setSnap(false);
    // An edit from here on shows at once, and letting go snaps, as in any
    // preview: the cue's times were for the way in.
    for (quint32 fid : std::as_const(m_replayFaded))
        if (Scene *s = qobject_cast<Scene *>(m_doc->function(fid)))
            s->setPlayWaits(false);
    for (quint32 fid : std::as_const(m_replayFaded))
        if (Function *f = m_doc->function(fid))
            if (m_previewRunning.contains(fid) && f->startedOnlyByPreview())
            {
                f->setInheritedFadeShape(0);
                f->setOverrideFadeInSpeed(Function::defaultSpeed());
                f->setOverrideFadeOutSpeed(Function::defaultSpeed());
            }
    m_replaySnapped.clear();
    m_replayFaded.clear();
    m_replaySet.clear();
    m_replayBase.clear();
    m_replayCue = invalidId();
}

/*****************************************************************************
 * Refire by itself, once a change stops
 *****************************************************************************/

namespace
{
const QString kAutoReplayKey = QStringLiteral("showtree/autoReplay");
}

bool ShowTreeController::autoReplay()
{
    return QSettings().value(kAutoReplayKey, true).toBool();
}

void ShowTreeController::setAutoReplay(bool on)
{
    if (on == autoReplay())
        return;
    QSettings().setValue(kAutoReplayKey, on);
    if (!on && m_settleTimer != nullptr)
    {
        m_settleTimer->stop();
        m_settleEffects.clear();
        m_settleCue = false;
    }
    emit autoReplayChanged(on);
}

bool ShowTreeController::refiresEdits() const
{
    return !m_doc->isLocked() && autoReplay();
}

void ShowTreeController::effectEdited(quint32 paletteId)
{
    if (m_doc->isLocked())
        return;
    m_settleEffects.insert(paletteId);
    armRefire();
}

QHash<QString, QList<qint64>> ShowTreeController::cueTimes(quint32 cueId) const
{
    QHash<QString, QList<qint64>> times;
    const Cue *c = cue(cueId);
    if (c == nullptr)
        return times;
    times.insert(QString(), { qint64(c->fadeIn), qint64(c->fadeOut), qint64(c->fadeShape) });
    ResolvedCue rc;
    if (!resolvedCue(cueId, &rc))
        return times;
    // By layer and palette: a look added, or changed for another, is an
    // edit that shows at once, not a new time.
    for (const ResolvedLayer &rl : std::as_const(rc.layers))
    {
        const QList<ShowTree::Look> looks = rl.playedLooks();
        for (const ShowTree::Look &look : looks)
            for (quint32 pid : look.palettes)
                times.insert(QStringLiteral("%1/%2").arg(rl.target.signature()).arg(pid),
                             { qint64(look.fadeIn), qint64(look.fadeOut), qint64(look.delay),
                               qint64(look.fadeShape) });
    }
    return times;
}

void ShowTreeController::checkCueTimes()
{
    const bool same = m_timesCue == m_previewCue;
    if (same && m_previewCue == invalidId())
        return;
    const QHash<QString, QList<qint64>> now = cueTimes(m_previewCue);
    if (same)
    {
        for (auto it = now.constBegin(); it != now.constEnd(); ++it)
        {
            const auto was = m_times.constFind(it.key());
            if (was != m_times.constEnd() && was.value() != it.value())
            {
                m_settleCue = true;
                armRefire();
                break;
            }
        }
    }
    else
    {
        m_settleCue = false;
        m_timesCue = m_previewCue;
    }
    m_times = now;
    /* A hit in edit is not on stage: a layer or a look of it added, changed
       or taken away is shown by firing it, once the change stops. */
    QString signature;
    ResolvedCue rc;
    if (previewsUnfiredHit() && resolvedCue(m_previewCue, &rc))
        for (const ResolvedLayer &rl : std::as_const(rc.layers))
        {
            signature += rl.target.signature() + QLatin1Char(':');
            const QList<ShowTree::Look> looks = rl.playedLooks();
            for (const ShowTree::Look &look : looks)
                for (quint32 pid : look.palettes)
                    signature += QStringLiteral("%1=%2,").arg(look.key).arg(pid);
        }
    if (same && signature != m_hitSignature && !signature.isEmpty())
    {
        m_settleCue = true;
        armRefire();
    }
    m_hitSignature = signature;
}

void ShowTreeController::armRefire()
{
    if (!autoReplay())
    {
        m_settleEffects.clear();
        m_settleCue = false;
        return;
    }
    if (m_settleTimer == nullptr)
    {
        m_settleTimer = new QTimer(this);
        m_settleTimer->setSingleShot(true);
        connect(m_settleTimer, &QTimer::timeout, this, &ShowTreeController::slotSettled);
    }
    m_settleClock.start();
    m_settleTimer->start(kAutoReplayMs);    // again at every step of a drag: one refire
}

void ShowTreeController::slotSettled()
{
    // The half second is the show's: a timer that came early waits the rest.
    const qint64 left = kAutoReplayMs - m_settleClock.elapsed();
    if (left > 0)
    {
        m_settleTimer->start(int(left));
        return;
    }
    m_settleTimer->stop();
    const QSet<quint32> effects = m_settleEffects;
    const bool times = m_settleCue;
    m_settleEffects.clear();
    m_settleCue = false;
    if (m_doc->isLocked())
        return;
    // STOP ALL, or the show has the stage in Rehearsal: an edit alone brings
    // nothing back, only a pick, Play or Replay.
    if (m_stopHeld || (m_previewHeld && picksStayOffStage()))
        return;
    if (times && (m_previewState == PreviewState::Playing || previewsUnfiredHit()) && replay(m_previewCue))
        return;                 // its effects play from their start too
    // An effect of the hit in edit: it is not on, so it is fired to show it.
    if (previewsUnfiredHit())
        for (quint32 fid : cueFunctions(m_previewCue))
            if (const Scene *s = qobject_cast<const Scene *>(m_doc->function(fid)))
                for (quint32 pid : s->palettes())
                    if (effects.contains(pid))
                    {
                        replay(m_previewCue);
                        return;
                    }
    if (EffectScriptRunner *runner = m_doc->effectScriptRunner())
        for (quint32 pid : effects)
            runner->refireForEdit(pid);
}
