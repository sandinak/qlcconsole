/*
  Q Light Controller Plus
  effectscriptrunner.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <algorithm>
#include <climits>
#include "effectscriptrunner.h"
#include "showtreecontroller.h"
#include "effectinstance.h"
#include "effectruns.h"
#include "effectscript.h"

#include "doc.h"
#include "scene.h"
#include "fixturegroup.h"
#include "collection.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "mastertimer.h"
#include "inputoutputmap.h"
#include "universe.h"
#include "outputpatch.h"
#include "outputrulekeeper.h"
#include "fadechannel.h"
#include "fixture.h"
#include "qlcfixturehead.h"
#include "qlcfixturemode.h"
#include "audiocapture.h"
#include "qlcfile.h"

#include <QCoreApplication>
#include <QDebug>
#include <QRegularExpression>

static const int TICK_INTERVAL_MS = EffectScriptRunner::kTickMs; // ~50 Hz, matches MasterTimer default
// GC one effect instance every N ticks (round-robin). At 5 (~100 ms) a rig of N
// effects has each instance collected every 5*N ticks, bounding the V4 heap
// without a synchronized stop-the-world burst.
static const int GC_EVERY_TICKS = 5;

/* An effect's fade in (@p in) or out on scene @p sc, ms (Scene::
   setPaletteFade): its own time, or (FadeFollow) the fade the scene is
   started / stopped with -- a Show Tree cue's. -1: none. */
/* A function's fade in or out as it was started (its cue's), ms. */
static int startedFade(const Function *sc, bool in, const Doc *doc)
{
    uint ms = in ? sc->overrideFadeInSpeed() : sc->overrideFadeOutSpeed();
    if (ms == Function::defaultSpeed())
        ms = in ? sc->fadeInSpeed() : sc->fadeOutSpeed();
    if (ms == Function::defaultSpeed() || ms == Function::infiniteSpeed())
        return 0;
    if (sc->overrideTempoType() == Function::Beats)
    {
        MasterTimer *timer = doc->masterTimer();
        ms = timer != nullptr ? Function::beatsToTime(ms, timer->beatTimeDuration()) : 0;
    }
    return int(qMin<uint>(ms, uint(INT_MAX)));
}

static int effectFade(const Scene *sc, quint32 paletteId, bool in, const Doc *doc)
{
    if (sc->snap())
        return 0;
    const int set = in ? sc->paletteFadeIn(paletteId) : sc->paletteFadeOut(paletteId);
    if (set != Scene::FadeFollow)
        return set;
    return startedFade(sc, in, doc);
}

/* How the effect @p paletteId's depth comes up as scene @p sc starts: over
   its fade in, on its curve, after its wait. False: it doesn't fade. */
static bool effectFadeIn(EffectInstance *inst, const Scene *sc, quint32 paletteId, qint64 alreadyMs,
                         bool fromZero, const Doc *doc)
{
    const Scene::PaletteFade set = sc->paletteFade(paletteId);
    const int in = effectFade(sc, paletteId, true, doc);
    // Design's preview shows it at once (as Scene::processValue()).
    uint wait = sc->editOverride() && !sc->playWaits() ? 0 : set.delayMs;
    if (wait > 0 && sc->overrideTempoType() == Function::Beats)
    {
        MasterTimer *timer = doc->masterTimer();
        wait = timer != nullptr ? Function::beatsToTime(int(wait), timer->beatTimeDuration()) : 0;
    }
    inst->setDepthShape(set.shape >= 0 ? set.shape : sc->inheritedFadeShape());
    if (in < 0 && wait == 0)
        return false;
    inst->fadeDepthIn(uint(qMax(0, in)), alreadyMs, fromZero, wait);
    return true;
}

/* The scene that takes over from @p gone on @p inst's fixtures: a running
   one started after it that plays any of them -- the next cue's layer that
   removed or replaced the effect. A cue's layer scene comes before any
   other (a hit fired on the same heads), then the one started last. By
   start order, not elapsed(): @p gone has stopped, and its postRun() reset
   its elapsed() before the stop reached us. Null: none (a plain stop). */
static Scene *takingOver(const Doc *doc, const Scene *gone, const EffectInstance *inst,
                         const QList<EffectInstance::DmxWrite> &writes)
{
    QSet<quint32> fixtures;
    for (const EffectInstance::DmxWrite &w : writes)
        fixtures.insert(w.fixtureId);
    if (fixtures.isEmpty())
        return nullptr;
    const ShowTreeController *tree = doc->showTree();
    Scene *best = nullptr;
    bool bestIsLayer = false;
    for (Function *f : doc->functions())
    {
        Scene *s = qobject_cast<Scene *>(f);
        if (s == nullptr || s == gone || !s->isRunning() || s->startOrder() <= gone->startOrder()
            || inst->sceneIds().contains(s->id()))
            continue;
        const bool isLayer = tree != nullptr && tree->isLayerScene(s->id());
        if (best != nullptr && (bestIsLayer && !isLayer))
            continue;
        if (best != nullptr && bestIsLayer == isLayer && s->startOrder() <= best->startOrder())
            continue;
        bool plays = false;
        for (quint32 fid : s->fixtures())
            plays = plays || fixtures.contains(fid);
        // A layer's scene plays its group (the Show Tree's).
        for (quint32 gid : s->fixtureGroups())
            if (const FixtureGroup *g = plays ? nullptr : doc->fixtureGroup(gid))
                for (quint32 fid : g->fixtureList())
                    plays = plays || fixtures.contains(fid);
        if (plays)
        {
            best = s;
            bestIsLayer = isLayer;
        }
    }
    return best;
}

EffectScriptRunner::EffectScriptRunner(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
    , m_stageBeams(doc)
    , m_tape(doc)
{
    m_cache.rescan();
    m_presetCache.rescan();

    // Drive tick() on the main thread. Use a precise timer so the effect
    // actuates promptly and doesn't stutter/lag when the GUI event loop is busy
    // (a coarse timer can drift by tens of ms under load, which reads as the
    // flicker "starting late" or freezing while the window has focus).
    connect(&m_tickTimer, &QTimer::timeout,
            this, &EffectScriptRunner::slotTick);
    m_tickTimer.setTimerType(Qt::PreciseTimer);
    m_tickTimer.setInterval(TICK_INTERVAL_MS);
    m_tickTimer.start();
    // Operate wants the full rate at once, not at the next idle tick.
    connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode) { updateTickRate(); });
    // What was tried out in Design never comes back on a show's Rewind.
    connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode) { m_tape.erase(); });
    connect(m_doc, &Doc::paletteAdded, this, [this](quint32 pid) {
        if (!m_tape.isRunning() && playsTape(m_doc->palette(pid)))
            m_tape.setRunning(true);
    });
    connect(m_doc, &Doc::loaded, this, &EffectScriptRunner::lookForTape);
    connect(m_doc, &Doc::audioCaptureRestarted, this, &EffectScriptRunner::slotAudioCaptureRestarted);

    // Destroy all JS engines before Qt's object tree tears down — QJSEngine
    // V4 GC teardown is expensive and blocks the main thread for seconds.
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
            this, &EffectScriptRunner::slotPrepareQuit);

    /* Every input value the show hears: through the one dispatch point, so
       this computer's desk controls (its STOP, GO, Back, Grand Master) never
       reach a MIDI-reactive script (InputOutputMap::setStaticControls()). */
    if (m_doc->inputOutputMap())
    {
        connect(m_doc->inputOutputMap(),
                SIGNAL(showInputValueChanged(quint32, quint32, uchar, const QString&)),
                this,
                SLOT(slotInputValueChanged(quint32, quint32, uchar, const QString&)));
    }
}

EffectScriptRunner::~EffectScriptRunner()
{
    // slotPrepareQuit() should have already cleaned up via aboutToQuit.
    // This is a safety net for cases where the runner is destroyed without
    // the application quitting (unit tests, etc.).
    slotPrepareQuit();
}

void EffectScriptRunner::slotPrepareQuit()
{
    m_tickTimer.stop();

    if (m_registered && m_doc && m_doc->masterTimer())
    {
        m_doc->masterTimer()->unregisterDMXSource(this);
        m_registered = false;
    }

    m_faders.clear(); // faders dismissed via universe destructor during shutdown

    {
        QMutexLocker locker(&m_instanceMutex);
        qDeleteAll(m_instances);
        m_instances.clear();
    }

    qDeleteAll(m_parked);
    m_parked.clear();

    QMutexLocker locker(&m_writesMutex);
    m_publishedWrites.clear();
}

// ---------------------------------------------------------------------------
// Scene lifecycle
// ---------------------------------------------------------------------------

void EffectScriptRunner::slotFunctionStarted(quint32 fid)
{
    Function *f = m_doc->function(fid);
    if (!f || f->type() != Function::SceneType)
        return;
    createInstancesForScene(fid);
}

void EffectScriptRunner::slotFunctionStopped(quint32 fid)
{
    // Deliberately NOT gated on Doc::function(fid) still resolving. From a
    // tick this slot is queued, so by the time it runs the function may already be gone from
    // the Doc (workspace cleared, or the scene deleted while running) — and an
    // early return there would strand the instance forever: it keeps ticking,
    // keeps re-asserting its last frame into an Override-priority fader, and
    // leaks a whole QJSEngine. destroyInstancesForScene() is keyed on the
    // instance's own sceneId, so it needs no Doc lookup and is a no-op for ids
    // that own no instances.
    destroyInstancesForScene(fid, true, m_doc->function(fid) != nullptr);
}

void EffectScriptRunner::slotFunctionStartedAgain(quint32 fid, quint32 sourceId)
{
    if (m_instances.isEmpty())
        return;
    Function *f = m_doc->function(fid);
    if (f == nullptr || f->type() != Function::SceneType || !f->isRunning())
        return;
    bool early = false;
    for (EffectInstance *inst : m_instances)
    {
        if (!inst->playsLive(fid) || inst->isFadingOut())
            continue;
        if (m_doc->showTree() != nullptr
            && m_doc->showTree()->effectOnlyTracked(fid, inst->effectPaletteId(), sourceId))
            continue;
        // Its wave still on its way: it runs out, and a new one starts.
        if (inst->endsByRuns() && inst->hasTail())
        {
            inst->setLeaving(fid, true);
            early = true;
        }
        else
            inst->sceneStarted();
    }
    if (early)
        createInstancesForScene(fid, true);
}

static void sceneIdsOf(const Doc *doc, quint32 fid, QList<quint32> *out, int depth = 0)
{
    const Function *f = doc->function(fid);
    if (f == nullptr || depth > 8)
        return;
    if (f->type() == Function::SceneType)
        *out << fid;
    else if (const Collection *c = qobject_cast<const Collection *>(f))
        for (quint32 child : c->functions())
            sceneIdsOf(doc, child, out, depth + 1);
}

int EffectScriptRunner::oneShotState(quint32 fid) const
{
    QList<quint32> scenes;
    sceneIdsOf(m_doc, fid, &scenes);
    int state = -1;
    for (const EffectInstance *inst : m_instances)
    {
        if (inst->isFadingOut() || !inst->endsByRuns())
            continue;
        for (quint32 s : scenes)
            if (inst->playsLive(s))
            {
                if (!inst->runDone())
                    return 0;
                state = 1;
                break;
            }
    }
    return state;
}

int EffectScriptRunner::cycleMs(quint32 fid) const
{
    QList<quint32> scenes;
    sceneIdsOf(m_doc, fid, &scenes);
    int longest = 0;
    for (const EffectInstance *inst : m_instances)
        if (!inst->isFadingOut())
            for (quint32 s : scenes)
                if (inst->playsLive(s))
                    longest = qMax(longest, inst->loopCycleMs());
    return longest;
}

bool EffectScriptRunner::hasOneShot(quint32 fid) const
{
    QList<quint32> scenes;
    sceneIdsOf(m_doc, fid, &scenes);
    for (quint32 s : std::as_const(scenes))
    {
        const Scene *scene = qobject_cast<const Scene *>(m_doc->function(s));
        if (scene == nullptr)
            continue;
        const QList<quint32> palettes = scene->palettes();
        for (quint32 pid : palettes)
        {
            const QLCPalette *p = m_doc->palette(pid);
            if (p == nullptr || p->type() != QLCPalette::Effect)
                continue;
            const QMap<QString, double> values = p->effectParamValues();
            bool oneShot = false;       // the script's own say, when the look has none
            if (!values.contains(EffectRuns::runsKey()))
            {
                const QString path = p->scriptPath();
                auto known = m_oneShotScripts.constFind(path);
                if (known == m_oneShotScripts.constEnd())
                {
                    EffectScript script;
                    known = m_oneShotScripts.insert(path, script.load(path) && script.isOneShot());
                }
                oneShot = known.value();
            }
            if (!EffectRuns::resolve(values, oneShot, false).loops())
                return true;
        }
    }
    return false;
}

bool EffectScriptRunner::restartOneShots(quint32 fid)
{
    QList<quint32> scenes;
    sceneIdsOf(m_doc, fid, &scenes);
    bool any = false;
    for (EffectInstance *inst : m_instances)
    {
        if (inst->isFadingOut() || !inst->endsByRuns() || !inst->runDone())
            continue;
        for (quint32 s : scenes)
            if (inst->playsLive(s))
            {
                inst->sceneStarted();
                any = true;
                break;
            }
    }
    return any;
}

void EffectScriptRunner::slotFunctionRemoved(quint32 fid)
{
    // Doc::deleteFunction() emits functionStopped only for a function the
    // MasterTimer was ticking; one started outside it (or only queued) would
    // otherwise never have its effect instances torn down.
    destroyInstancesForScene(fid);
}

void EffectScriptRunner::stopAtOnce()
{
    QSet<quint32> sceneIds;
    {
        QMutexLocker locker(&m_instanceMutex);
        // Every layer each one plays in: let go of by its first alone, one
        // on two layers played on over the cue's Out time.
        for (const EffectInstance *inst : std::as_const(m_instances))
            for (quint32 sid : inst->sceneIds())
                sceneIds.insert(sid);
    }
    for (quint32 sid : std::as_const(sceneIds))
        destroyInstancesForScene(sid, false);
    // Stopped is stopped: nothing from before it can be played back.
    m_tape.erase();
}

void EffectScriptRunner::slotDocCleared()
{
    // File > New / Open: every scene is about to be deleted. Drop all
    // instances now rather than waiting for stop signals that won't arrive.
    QList<quint32> sceneIds;
    {
        QMutexLocker locker(&m_instanceMutex);
        for (const EffectInstance *inst : m_instances)
            for (quint32 sid : inst->sceneIds())
                if (!sceneIds.contains(sid))
                    sceneIds.append(sid);
    }
    for (quint32 sid : sceneIds)
        destroyInstancesForScene(sid);

    // Persistence is scoped to the workspace: a new one starts every effect
    // clean, so nothing may be carried over (and the parked engines belong to
    // palettes that are about to be destroyed).
    qDeleteAll(m_parked);
    m_parked.clear();
    m_tape.setRunning(false);
}

void EffectScriptRunner::slotPaletteRemoved(quint32 paletteId)
{
    // The look is gone — so is any engine parked under it.
    discardParked(paletteId);
}

// ---------------------------------------------------------------------------
// The show's last seconds (OutputTape)
// ---------------------------------------------------------------------------

bool EffectScriptRunner::playsTape(const QLCPalette *palette)
{
    if (palette == nullptr || palette->type() != QLCPalette::Effect || palette->scriptPath().isEmpty())
        return false;
    const QString path = palette->scriptPath();
    auto known = m_tapeScripts.constFind(path);
    if (known == m_tapeScripts.constEnd())
    {
        // Off its text, as the script list is read: no engine for a yes or no.
        static const QRegularExpression says(QStringLiteral("\\beffect\\.tape\\s*=\\s*true"));
        const bool plays = !QLCFile::isOnlineOnly(path)
                           && says.match(EffectScriptCache::source(path)).hasMatch();
        known = m_tapeScripts.insert(path, plays);
    }
    return known.value();
}

void EffectScriptRunner::lookForTape()
{
    bool wanted = false;
    const QList<QLCPalette *> palettes = m_doc->palettes();
    for (const QLCPalette *p : palettes)
        if (playsTape(p))
        {
            wanted = true;
            break;
        }
    for (const EffectInstance *inst : std::as_const(m_instances))
        wanted = wanted || inst->wantsTape();
    m_tape.setRunning(wanted);
}

void EffectScriptRunner::handTape(EffectInstance *inst)
{
    if (!inst->wantsTape())
        return;
    m_tape.setRunning(true);
    m_tape.follow();
    inst->setTape(&m_tape);
    // The heads a follow spot has now, which stay with their person.
    QSet<quint32> followed;
    for (const EffectInstance *other : std::as_const(m_instances))
        if (other->isFollowSpot() && !other->isFadingOut())
        {
            const QHash<quint32, QPointF> heads = other->lastIntentDegrees();
            for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
                followed.insert(it.key());
        }
    inst->setFollowed(followed);
}

void EffectScriptRunner::createInstancesForScene(quint32 sceneId, bool leftOnly)
{
    Scene *scene = qobject_cast<Scene*>(m_doc->function(sceneId));
    if (!scene)
        return;

    // The show's hits: a run that ends in one ends the hit (playsForHitsOnly()).
    m_hitFunctions.clear();
    if (const ShowTreeController *st = m_doc->showTree())
    {
        const QList<quint32> hits = st->allHits();
        for (quint32 h : hits)
            m_hitFunctions.insert(st->lookFunction(h));
    }

    QList<EffectInstance *> fresh;   // to draw at once, below
    for (quint32 pid : scene->palettes())
    {
        QLCPalette *pal = m_doc->palette(pid);
        if (!pal || pal->type() != QLCPalette::Effect)
            continue;

        // Already running this look (another scene in the same collection also
        // carries it, or a crossfade has both scenes live)? Leave the single
        // running engine alone — one look means one effect. If it was releasing
        // (a Fade Out started on stop), the look is back: cancel the fade and
        // rebind so it resumes seamlessly instead of dying.
        EffectInstance *existing = engineFor(pid, scene);
        const EffectInstance *before = nullptr;     // the wave this one starts over the tail of
        if (leftOnly)
        {
            // Started again while it runs: only for the waves that left.
            for (const EffectInstance *i : m_instances)
                if (i->effectPaletteId() == pid && i->isLeaving(sceneId))
                    before = i;
            if (before == nullptr || (existing != nullptr && existing->playsLive(sceneId)))
                continue;
            existing = nullptr;
        }
        const bool setHere = m_doc->showTree() == nullptr
                             || !m_doc->showTree()->effectOnlyTracked(sceneId, pid, Function::invalidId());
        if (existing != nullptr && !leftOnly && existing->finishesEarlyGo())
        {
            const QHash<quint32, qint64> gone = existing->leaving();
            if (existing->endsByRuns() && setHere)
            {
                /* The next cue's wave while this one is still on its way, or
                   done and holding for a layer that only tracks it: an
                   engine of its own, from its start. */
                bool holds = false;
                for (quint32 sid : existing->sceneIds())
                    holds = holds || (sid != sceneId && existing->playsLive(sid));
                if (existing->isTail() || existing->hasTail() || (existing->runDone() && holds))
                {
                    if (existing->playsLive(sceneId))
                        existing->setLeaving(sceneId, true);
                    before = existing;
                    existing = nullptr;
                }
            }
            else if (!gone.isEmpty())
            {
                // Tracked on (or a loop): the same wave, in its new scene.
                existing->addScene(sceneId);
                existing->clearLeaving(sceneId);
                for (auto it = gone.constBegin(); it != gone.constEnd(); ++it)
                    if (it.key() != sceneId)
                        existing->removeScene(it.key());
                fresh << existing;
                continue;
            }
        }
        if (existing != nullptr)
        {
            if (existing->isFadingOut())
            {
                existing->cancelFadeOut();
                existing->rebindToScene(sceneId);
                // Back with its live controls: its Aim looks aim for them.
                syncFollowSizesLive(existing);
                // With a depth fade: back up from where it had got to.
                if (existing->wantsBeams())
                    existing->setBefore(m_stageBeams.before(scene->writtenFixtures(pid), ShowClock::nowMs()));
                effectFadeIn(existing, scene, pid, 0, existing->wantsBeams(), m_doc);
                emit effectStarted(pid);
            }
            else
            {
                // It plays this scene's fixtures too (the same palette on
                // two layers, a cue-wide effect): each with its own base.
                existing->addScene(sceneId);
            }
            /* A new start of a scene carrying it (the next cue's copy of
               it, a hit fired again): a run that ends plays again from its
               start; a loop runs on. A scene that keeps running (a layer
               tracking through) starts nothing, so a done run stays done. */
            if (setHere)
                existing->sceneStarted();
            fresh << existing;
            continue;
        }

        EffectInstance *inst = nullptr;

        // Persistent look: adopt the parked engine if we have one, so the script
        // resumes exactly where it left off instead of restarting.
        if (pal->persistent() && m_parked.contains(pid))
        {
            inst = m_parked.take(pid);
            inst->rebindToScene(sceneId);
            /* A loop picks up mid-flight; a run that ends (Once, N times)
               plays again from its start when a cue sets it, as a running
               one does (below, sceneStarted()). A done Once parked at a
               Stop held its last frame through the next run's cue that
               sets it (his show, 2026-12-03: no breathe on the second run). */
            if (setHere)
                inst->sceneStarted();
            qDebug() << "[EffectScriptRunner] resumed persistent effect palette"
                     << pid << "in scene" << sceneId;
        }

        if (inst == nullptr)
        {
            inst = new EffectInstance(m_doc, sceneId, pid);
            /* This cue only tracks it, and nothing of it plays: Back from a
               cue that let it go, or a jump. A run that ends was over by
               then (a loop runs on): a strobe set to run once fired again
               with nobody asking. */
            if (!setHere && inst->isValid())
                inst->startFinished();
        }

        if (!inst->isValid())
        {
            qWarning() << "[EffectScriptRunner] instance invalid for palette" << pid;
            const QString why = inst->error();
            delete inst;
            noteFailure(pid, why);
            continue;
        }
        if (m_failures.remove(pid) > 0)
            emit failuresChanged();

        /* It reacts to beams: each head is followed from where it was
           before this GO sent it anywhere (keepStage()). */
        inst->setStageBeams(&m_stageBeams);
        if (inst->wantsBeams())
        {
            m_stageBeams.watch(m_stageBeams.movers(), ShowClock::nowMs());
            inst->setBefore(m_stageBeams.before(scene->writtenFixtures(pid), ShowClock::nowMs()));
        }

        // Its fade in: its depth comes up from 0 with its scene's start.
        effectFadeIn(inst, scene, pid, qint64(scene->elapsed()), true, m_doc);
        /* Over the tail of another: in from the start -- the two are one
           level on each head, and a depth coming up from 0 would show the
           look at full under its floor. */
        if (before == nullptr && inst->finishesEarlyGo())
        {
            const QList<quint32> ids = scene->writtenFixtures(pid);
            const QSet<quint32> mine(ids.constBegin(), ids.constEnd());
            for (const EffectInstance *i : m_instances)
            {
                if (i->leaving().isEmpty() || i->isFadingOut() || i->scriptPath() != inst->scriptPath())
                    continue;
                for (quint32 fid : i->lookFixtureIds())
                    if (mine.contains(fid))
                    {
                        before = i;
                        break;
                    }
            }
        }
        if (before != nullptr)
        {
            if (scene->paletteFade(pid).delayMs == 0)
                inst->takeDepthFrom(before);
            // The same look on a live control: the new wave has it too.
            if (before->effectPaletteId() == pid)
                for (auto it = before->overrides().constBegin(); it != before->overrides().constEnd(); ++it)
                    inst->setOverride(it.key(), it.value());
        }

        {
            QMutexLocker locker(&m_instanceMutex);
            m_instances.append(inst);
        }
        fresh << inst;
        emit effectStarted(pid);

        // Register DMXSource on first instance
        if (!m_registered && m_doc->masterTimer())
        {
            m_doc->masterTimer()->registerDMXSource(this);
            m_registered = true;
        }

    }

    /* Its first frame now, not on the next tick: the scene holds its
       output until its effects have drawn (Scene::holdForEffects()), so
       the sooner the better. One that failed has nothing to draw. */
    for (EffectInstance *inst : fresh)
    {
        inst->setLastSpotPositions(m_lastSpotDeg);
        inst->setDataChannels(m_dataChannels);
        handTape(inst);
        inst->runTick();
        if (!inst->isValid())
            noteFailure(inst->effectPaletteId(), inst->error());
    }
    if (!fresh.isEmpty() || !m_failures.isEmpty())
        publishWrites();
    updateAudioSubscription();
}

void EffectScriptRunner::noteFailure(quint32 effectPaletteId, const QString &why)
{
    if (m_failures.value(effectPaletteId) == why)
        return;
    m_failures.insert(effectPaletteId, why);
    emit failuresChanged();
}

void EffectScriptRunner::syncScene(quint32 sceneId)
{
    // Used when a running scene's palette list changes (no stop/start fired) and
    // when the Programming tab re-syncs a look the user is editing.
    //
    // The parked engines for this scene's looks are DISCARDED, not reused. This
    // is an edit, not a transition: the script, its parameters or the persistence
    // flag itself may have just changed, and adopting the parked engine would
    // silently keep running the pre-edit script. Persistence is meant to carry an
    // effect across a scene CHANGE, never across a change to the effect.
    QList<quint32> paletteIds;
    if (Scene *scene = qobject_cast<Scene*>(m_doc->function(sceneId)))
        paletteIds = scene->palettes();

    // No release fade either: a look with a Fade Out (or a scene with an
    // out-transition) kept its old engine fading, and the create below
    // took it back -- the new pick never played ("when selecting an effect
    // .. sometimes it doesn't apply on selection").
    destroyInstancesForScene(sceneId, false);

    for (quint32 pid : paletteIds)
        discardParked(pid);

    createInstancesForScene(sceneId);
}

EffectInstance *EffectScriptRunner::engineFor(quint32 paletteId, const Scene *scene) const
{
    EffectInstance *newest = nullptr, *tail = nullptr;
    int engines = 0;
    for (EffectInstance *inst : m_instances)
        if (inst->effectPaletteId() == paletteId)
        {
            if (inst->isTail())
                tail = inst->isFadingOut() || inst->runDone() ? tail : inst;
            else
            {
                newest = inst;
                ++engines;
            }
        }
    if (newest == nullptr)
        return tail;
    if (engines == 1)
        return newest;
    const QList<quint32> ids = scene->writtenFixtures(paletteId);
    const QSet<quint32> mine(ids.constBegin(), ids.constEnd());
    for (int i = int(m_instances.size()) - 1; i >= 0; --i)
    {
        EffectInstance *inst = m_instances.at(i);
        if (inst->effectPaletteId() != paletteId || inst->isTail())
            continue;
        for (quint32 fid : inst->lookFixtureIds())
            if (mine.contains(fid))
                return inst;
    }
    return newest;
}

const EffectInstance *EffectScriptRunner::newerWave(const EffectInstance *inst, const QSet<quint32> &fixtures) const
{
    for (int i = int(m_instances.size()) - 1; i >= 0 && m_instances.at(i) != inst; --i)
    {
        const EffectInstance *other = m_instances.at(i);
        if (other->isTail() || other->isFadingOut() || other->scriptPath() != inst->scriptPath())
            continue;
        for (quint32 fid : other->lookFixtureIds())
            if (fixtures.contains(fid))
                return other;
    }
    return nullptr;
}

bool EffectScriptRunner::mayFinishIn(const EffectInstance *inst, quint32 sceneId) const
{
    const Scene *gone = qobject_cast<const Scene *>(m_doc->function(sceneId));
    if (gone == nullptr)
        return false;
    const QList<quint32> ids = gone->writtenFixtures(inst->effectPaletteId());
    if (newerWave(inst, QSet<quint32>(ids.constBegin(), ids.constEnd())) != nullptr)
        return true;
    // Another look on its heads: that cue has them, on its own fade.
    if (takingOver(m_doc, gone, inst, inst->dmxWrites()) != nullptr)
        return false;
    /* Its heads left alone by a cue that came after it. None: a Stop. (A hit
       fired since is no cue: with a Show Tree, only a layer's scene is.) */
    const ShowTreeController *tree = m_doc->showTree();
    const bool ofTree = tree != nullptr && tree->isLayerScene(sceneId);
    for (const Function *f : m_doc->functions())
        if (f->type() == Function::SceneType && f != gone && f->isRunning() && f->startOrder() > gone->startOrder()
            && (!ofTree || tree->isLayerScene(f->id())))
            return true;
    return false;
}

void EffectScriptRunner::settleTails()
{
    /* A scene's stop reaches us before the next one's start: that long to
       see what took over. */
    static constexpr qint64 kTakeOverMs = 60;
    // A GO pressed over and over: the oldest waves are let go of.
    static constexpr int kMaxTails = 4;
    struct Drop
    {
        const EffectInstance *inst;
        quint32 scene;
    };
    QList<Drop> drops;
    int tails = 0;
    for (int i = int(m_instances.size()) - 1; i >= 0; --i)
    {
        EffectInstance *inst = m_instances.at(i);
        if (inst->leaving().isEmpty() || inst->isFadingOut())
            continue;
        const bool over = ++tails > kMaxTails;
        const QHash<quint32, qint64> leaving = inst->leaving();
        for (auto it = leaving.constBegin(); it != leaving.constEnd(); ++it)
        {
            if (inst->runDone() || over)
                drops << Drop { inst, it.key() };
            else if (mayFinishIn(inst, it.key()))
                inst->setLeaving(it.key(), true);
            else if (it.value() < 0 || inst->runMs() - it.value() >= kTakeOverMs)
                drops << Drop { inst, it.key() };
        }
    }
    for (const Drop &d : std::as_const(drops))
        destroyInstancesForScene(d.scene, true, false, d.inst);
}

void EffectScriptRunner::joinTails(const QList<const EffectInstance *> &insts, const QList<int> &from,
                                   QList<EffectInstance::DmxWrite> &writes, const Doc *doc)
{
    // Which come together: usually none, and then this is all it costs.
    QSet<int> joined;
    for (int a = 0; a < insts.size(); ++a)
        for (int b = a + 1; b < insts.size(); ++b)
            if (insts.at(a)->scriptPath() == insts.at(b)->scriptPath()
                && (insts.at(a)->effectPaletteId() == insts.at(b)->effectPaletteId()
                    || !insts.at(a)->leaving().isEmpty()))
                joined << a << b;
    if (joined.isEmpty())
        return;

    QHash<QString, QHash<qint64, int> > at;     // script -> (universe, address) -> index in writes
    QVector<bool> drop(writes.size(), false);
    QVector<int> of(writes.size(), 0);          // which instance's
    /* The heads (universe, address) a tail shares with a newer wave: true
       where that one has got there, and the tail's look lets go. */
    QHash<qint64, bool> reached;
    for (int n = 0; n < insts.size(); ++n)
    {
        if (!joined.contains(n))
            continue;
        QHash<qint64, int> &here = at[insts.at(n)->scriptPath()];
        const int end = n + 1 < from.size() ? from.at(n + 1) : int(writes.size());
        for (int i = from.at(n); i < end; ++i)
        {
            of[i] = n;
            EffectInstance::DmxWrite &w = writes[i];
            if (w.heldWith >= 0)
                continue;                       // with its head's own, below
            const qint64 key = (qint64(w.universeId) << 32) | quint32(w.addr);
            const auto found = here.constFind(key);
            if (found == here.constEnd())
            {
                here.insert(key, i);
                continue;
            }
            const EffectInstance::DmxWrite was = writes.at(found.value());
            const EffectInstance *older = insts.at(of.at(found.value()));
            if (older->effectPaletteId() != insts.at(n)->effectPaletteId() && older->leaving().isEmpty())
                continue;                       // two effects that both play: composeWrites()
            drop[found.value()] = true;
            here.insert(key, i);
            reached.insert(key, !w.waiting || older->isFadingOut() || was.ended);
            if (older->isFadingOut() || was.ended)
                continue;
            // A level: the brighter of the two. A colour, a zoom: the older's
            // until the newer wave gets there.
            bool level = was.scale >= 0.0f && w.scale >= 0.0f;
            if (!level && was.scale < 0.0f && w.scale < 0.0f)
            {
                const Fixture *fxi = doc->fixture(w.fixtureId);
                const QLCChannel *ch = fxi != nullptr ? fxi->channel(w.channel) : nullptr;
                level = ch != nullptr && ch->group() == QLCChannel::Intensity
                        && ch->colour() == QLCChannel::NoColour;
            }
            const bool brighter = w.multiply && was.multiply ? was.scale > w.scale : was.value > w.value;
            if (level ? !brighter : !w.waiting)
            {
                w.depth = qMax(w.depth, was.depth);
                continue;
            }
            // The older's value, for the scenes the newer plays for.
            w.value = was.value;
            w.scale = was.scale;
            w.base = was.base;
            w.multiply = was.multiply;
            w.replace = was.replace;
            w.htp = was.htp;
            w.snap = was.snap;
            w.depth = qMax(w.depth, was.depth);
        }
    }
    for (int i = 0; i < writes.size(); ++i)
    {
        EffectInstance::DmxWrite &w = writes[i];
        const auto there = w.heldWith < 0 ? reached.constEnd()
                                          : reached.constFind((qint64(w.universeId) << 32) | quint32(w.heldWith));
        if (there == reached.constEnd())
            continue;
        if (there.value())
            drop[i] = true;
        else
        {
            // Its colour until then, whatever the new look's own is.
            w.replace = true;
            w.htp = false;
        }
    }
    QList<EffectInstance::DmxWrite> kept;
    kept.reserve(writes.size());
    for (int i = 0; i < writes.size(); ++i)
        if (!drop.at(i))
            kept << writes.at(i);
    writes = kept;
}

void EffectScriptRunner::destroyInstancesForScene(quint32 sceneId, bool release, bool mayFinish,
                                                  const EffectInstance *only)
{
    // Deadlock prevention: unregisterDMXSource acquires m_dmxSourceListMutex,
    // but the timer thread holds m_dmxSourceListMutex while calling writeDMX.
    // Collect cleanup work under the lock, then release before touching
    // MasterTimer or universes.
    bool shouldUnregister = false;
    QList<quint32> stopped, overridesGone;
    // Replay takes the scene off to play it from its start: nothing of its
    // effects fades on, and none is kept to carry on from (Scene::setSnap()).
    const Scene *snapped = qobject_cast<const Scene *>(m_doc->function(sceneId));
    const bool snap = snapped != nullptr && snapped->snap();
    if (snap)
        release = mayFinish = false;    // nor runs its wave out

    {
        QMutexLocker locker(&m_instanceMutex);
        QMutableListIterator<EffectInstance*> it(m_instances);
        while (it.hasNext())
        {
            EffectInstance *inst = it.next();
            /* Another scene it plays stopped, or the one it is bound to
               while others still play it: the effect runs on there. */
            if (only != nullptr && inst != only)
                continue;
            if (mayFinish && inst->sceneIds().contains(sceneId))
            {
                // Started again by a newer engine: that one's now.
                if (inst->isLeaving(sceneId))
                    continue;
                /* A wave still on its way: what took over decides
                   (settleTails()). A loop another scene still plays only
                   leaves this one. */
                bool others = false;
                for (quint32 sid : inst->sceneIds())
                    others = others || (sid != sceneId && inst->playsLive(sid));
                if (inst->hasTail() && (inst->endsByRuns() || !others))
                {
                    inst->setLeaving(sceneId, false);
                    continue;
                }
            }
            if (inst->sceneId() != sceneId || inst->hasOtherScenes())
            {
                if (inst->removeScene(sceneId) && only != nullptr && inst->runDone())
                    inst->pruneResults();       // its last frame is held for the rest
                continue;
            }
            const bool tail = inst->isLeaving(sceneId);
            inst->clearLeaving(sceneId);
            inst->setLetGoAsTail(tail);

            const QLCPalette *pal = m_doc->palette(inst->effectPaletteId());

            // Release fade-out: if the look sets a Fade Out time, keep the
            // instance in m_instances and let it render with a decaying envelope
            // (see runTick) instead of snapping off. slotTick reaps it when the
            // fade completes. Persistence takes precedence (parked mid-flight).
            int fadeOutMs = -1;
            Scene *sc = release ? qobject_cast<Scene*>(m_doc->function(sceneId)) : nullptr;
            if (sc != nullptr)
            {
                fadeOutMs = effectFade(sc, inst->effectPaletteId(), false, m_doc);
                // Leaving by a transition: the effect leaves by it too, cell
                // by cell (EffectInstance::envelopeFor()), so it runs on for it.
                if (sc->transitionOut().isActive() && sc->tempoType() != Function::Beats)
                    fadeOutMs = qMax(fadeOutMs, int(sc->transitionOut().time));
            }
            bool persistent = (pal != nullptr && pal->persistent() && !snap);
            // The look plays on in a newer engine: this one is not kept.
            persistent = persistent && !(tail && inst->runDone());
            for (const EffectInstance *other : std::as_const(m_instances))
                if (other != inst && other->effectPaletteId() == inst->effectPaletteId())
                    persistent = persistent && !tail;
            /* Following the cue's fades and a later cue taking over (it
               removed or replaced the effect): each channel goes like any
               level change, from where it is, on that cue's time -- its
               fade in where the level goes up without the effect (a held
               breath at its floor), its fade out where it goes down. */
            int upMs = -1;
            QSet<quint64> upKeys;
            QHash<quint64, PaletteFade> moves;
            bool movesTake = false;
            if (sc != nullptr && !persistent && !inst->isFadingOut() && inst->hasDepthFade()
                && sc->paletteFadeOut(inst->effectPaletteId()) == Scene::FadeFollow
                && !(sc->transitionOut().isActive() && sc->tempoType() != Function::Beats))
            {
                const QList<EffectInstance::DmxWrite> writes = inst->dmxWrites();
                if (Scene *next = takingOver(m_doc, sc, inst, writes))
                {
                    fadeOutMs = startedFade(next, false, m_doc);
                    upMs = startedFade(next, true, m_doc);
                    // ... and its curve.
                    inst->setDepthShape(next->inheritedFadeShape());
                    /* A head the next cue points goes there as that position
                       comes in -- its own time, wait and curve, else the
                       cue's fade in -- whichever way the channel goes, so
                       the two are one move. */
                    QHash<quint64, PaletteFade> positions;
                    if (!inst->lastIntentDegrees().isEmpty())
                    {
                        const MasterTimer *timer = m_doc->masterTimer();
                        const bool beats = next->overrideTempoType() == Function::Beats && timer != nullptr;
                        positions = next->positionFades(uint(upMs), next->inheritedFadeShape(),
                                                        beats ? timer->beatTimeDuration() : 0);
                    }
                    for (const EffectInstance::DmxWrite &w : writes)
                    {
                        if (w.snap)
                            continue;
                        const auto to = positions.constFind(EffectInstance::upKey(w.fixtureId, w.channel));
                        if (to != positions.constEnd())
                        {
                            PaletteFade fade = to.value();
                            // As Scene::processValue(), and Replay's own say.
                            if (next->snap() || (next->editOverride() && !next->playWaits()))
                                fade.delayMs = 0;
                            if (next->snap())
                                fade.fadeInMs = 0;
                            movesTake = movesTake || fade.fadeInMs > 0 || fade.delayMs > 0;
                            moves.insert(to.key(), fade);
                            continue;
                        }
                        // The level without it: the next cue's, else the
                        // look's own under it.
                        int without;
                        if (next->checkValue(SceneValue(w.fixtureId, w.channel)))
                            without = next->value(w.fixtureId, w.channel);
                        else if (tail)
                            without = 0;            // the look went with its cue
                        else if (w.scale >= 0.0f && !w.multiply)
                            without = w.base;
                        else if (sc->checkValue(SceneValue(w.fixtureId, w.channel)))
                            without = sc->value(w.fixtureId, w.channel);
                        else
                            continue;
                        if (int(w.value) < without)
                            upKeys.insert(EffectInstance::upKey(w.fixtureId, w.channel));
                    }
                    if (upKeys.isEmpty())
                        upMs = -1;
                }
            }
            /* A share of the lights' level (Catch): where nothing else keeps
               a light up, the share is held till its level is out; where
               something does, it is eased back to that
               (EffectInstance::depthOfShare()). */
            if (sc != nullptr && !persistent && !inst->isFadingOut() && inst->wantsBeams())
            {
                fadeOutMs = qMax(fadeOutMs, startedFade(sc, false, m_doc));
                if (fadeOutMs > 0)
                    fadeOutMs += 3 * TICK_INTERVAL_MS;  // the level is out first
                upKeys.clear();
                const QList<EffectInstance::DmxWrite> writes = inst->dmxWrites();
                for (Function *f : m_doc->functions())
                {
                    Scene *s = qobject_cast<Scene *>(f);
                    if (s == nullptr || s == sc || !s->isRunning())
                        continue;
                    QHash<quint64, uchar> level;
                    inst->collectSceneBase(s, level);
                    for (const EffectInstance::DmxWrite &w : writes)
                        if (w.multiply && level.value((quint64(w.fixtureId) << 32) | w.channel) > 0)
                            upKeys.insert(EffectInstance::upKey(w.fixtureId, w.channel));
                }
                upMs = upKeys.isEmpty() ? -1 : upMs >= 0 ? upMs : fadeOutMs;
            }
            if (!persistent && (qMax(fadeOutMs, upMs) > 0 || movesTake) && !inst->isFadingOut())
            {
                if (upMs >= 0)
                    inst->startFadeOut(uint(qMax(0, fadeOutMs)), uint(upMs), upKeys);
                else
                    inst->startFadeOut(uint(qMax(0, fadeOutMs)));
                inst->letGoOn(moves);
                stopped << inst->effectPaletteId();
                continue;   // leave it in m_instances, ticking + fading
            }

            it.remove();
            if (!inst->isFadingOut())
                stopped << inst->effectPaletteId();
            // A live override is for this run only: parked, it plays as stored.
            inst->clearOverrides();
            overridesGone << inst->effectPaletteId();

            // A persistent look is PARKED rather than destroyed: hold the engine
            // (and the script state inside it) so the next scene using this same
            // palette can pick the effect up mid-flight. Its writes stop
            // immediately either way — publishWrites() below only walks
            // m_instances, so a parked effect drives no DMX.
            if (persistent)
            {
                // Shouldn't happen (one look = one engine), but never leak if it does.
                delete m_parked.value(inst->effectPaletteId(), nullptr);
                m_parked.insert(inst->effectPaletteId(), inst);
            }
            else
            {
                delete inst;
            }
        }

        if (m_instances.isEmpty() && m_registered)
        {
            shouldUnregister = true;
            m_registered = false;
        }
    } // release m_instanceMutex before touching MasterTimer

    /* Its live controls went with it -- only where they did: one fading out
       still plays them, and may be brought back (cancelFadeOut). */
    for (quint32 pid : overridesGone)
        if (QLCPalette *pal = m_doc->palette(pid))
            pal->setFollowSizesBeamLive(-1);
    for (quint32 pid : stopped)
        if (!isPlaying(pid))            // else a newer wave of it plays on
            emit effectStopped(pid);

    // Republish immediately: the destroyed instances' writes are still sitting in
    // m_publishedWrites, and writeDMX() would keep asserting that dead frame until
    // the next tick republished without them.
    publishWrites();

    if (shouldUnregister)
    {
        if (m_doc->masterTimer())
            m_doc->masterTimer()->unregisterDMXSource(this);

        // Dismiss all per-universe faders so no stale values linger.
        QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
        for (auto it2 = m_faders.begin(); it2 != m_faders.end(); ++it2)
        {
            int idx = it2.key() & kUniverseMask;
            if (!it2.value().isNull() && idx >= 0 && idx < ua.size())
                ua.at(idx)->dismissFader(it2.value());
        }
        m_doc->inputOutputMap()->releaseUniverses(false);
        m_faders.clear();
        steadyStrobes(ua, QHash<int, uchar>());
    }

    updateAudioSubscription();
}

void EffectScriptRunner::updateAudioSubscription()
{
    // Does any live instance subscribe to the "audio" data channel?
    bool wantAudio = false;
    {
        QMutexLocker locker(&m_instanceMutex);
        for (EffectInstance *inst : m_instances)
        {
            if (inst->dataChannelKeys().contains(QStringLiteral("audio")))
            {
                wantAudio = true;
                break;
            }
        }
    }

    if (wantAudio == m_audioActive)
        return;

    if (wantAudio)
    {
        const QSharedPointer<AudioCapture> cap = m_doc->audioInputCapture();
        if (cap.isNull())
            return;
        connect(cap.data(), &AudioCapture::dataProcessed, this, &EffectScriptRunner::slotAudioData);
        cap->registerBandsNumber(kAudioBands);   // starts the capture thread on first use
        m_audioCapture = cap;
        m_audioActive = true;
    }
    else
    {
        const QSharedPointer<AudioCapture> cap = m_audioCapture.toStrongRef();
        if (!cap.isNull())
        {
            cap->unregisterBandsNumber(kAudioBands);
            disconnect(cap.data(), &AudioCapture::dataProcessed, this, &EffectScriptRunner::slotAudioData);
        }
        m_audioCapture.clear();
        m_audioActive = false;
        // Clear the channel so a re-subscribing effect starts from silence.
        setDataChannel(QStringLiteral("audio"), QVariantMap());
    }
}

void EffectScriptRunner::slotAudioCaptureRestarted()
{
    if (!m_audioActive)
        return;
    m_audioActive = false;          // the one it listened to is gone
    m_audioCapture.clear();
    updateAudioSubscription();
}

void EffectScriptRunner::slotAudioData(const QVector<double> &spectrumBands,
                                       double maxMagnitude, quint32 power)
{
    // Sent before the last effect that listens went, or for another's bands
    const int size = int(spectrumBands.size());
    if (!m_audioActive || size != kAudioBands)
        return;
    QVariantList bands;
    bands.reserve(size);
    double peak = 0.0;
    for (int i = 0; i < size; i++)
    {
        double b = (maxMagnitude > 0.0) ? (spectrumBands[i] / maxMagnitude) : 0.0;
        if (b < 0.0) b = 0.0; else if (b > 1.0) b = 1.0;
        bands << b;
        if (b > peak) peak = b;
    }
    // power is a 15-bit-ish signal power (matches AudioTriggerWidget's /0x7FFF).
    double level = double(power) / 32767.0;
    if (level > 1.0) level = 1.0;

    QVariantMap ad;
    ad[QStringLiteral("bands")]     = bands;   // [N] low→high, 0..1
    ad[QStringLiteral("level")]     = level;   // overall volume 0..1
    ad[QStringLiteral("peak")]      = peak;    // loudest band 0..1
    // Frequency mapping so effects can focus a Hz range: the N bands tile
    // 0..maxHz linearly, so band b covers [b*maxHz/N, (b+1)*maxHz/N].
    ad[QStringLiteral("maxHz")]     = AudioCapture::maxFrequency();
    ad[QStringLiteral("bandCount")] = size;
    setDataChannel(QStringLiteral("audio"), ad);
}

// ---------------------------------------------------------------------------
// Main-thread tick
// ---------------------------------------------------------------------------

std::function<bool()> EffectScriptRunner::s_watchedProbe;

void EffectScriptRunner::setWatchedProbe(const std::function<bool()> &probe)
{
    s_watchedProbe = probe;
}

bool EffectScriptRunner::outputsLive()
{
    if (m_outputsCheckedAt.isValid() && m_outputsCheckedAt.elapsed() < 500)
        return m_outputsLive;
    m_outputsCheckedAt.start();
    bool live = false;
    if (InputOutputMap *io = m_doc->inputOutputMap())
        for (Universe *u : io->universes())
        {
            if (u == nullptr)
                continue;
            for (int i = 0; !live && i < u->outputPatchesCount(); ++i)
            {
                const OutputPatch *op = u->outputPatch(i);
                live = op != nullptr && op->isPatched() && !op->isPending();
            }
            if (live)
                break;
        }
    m_outputsLive = live;
    return live;
}

bool EffectScriptRunner::idleNow()
{
    if (!s_watchedProbe || m_doc->mode() != Doc::Design || m_inputDirty)
        return false;
    if (outputsLive())
        return false;
    return !s_watchedProbe();
}

void EffectScriptRunner::updateTickRate()
{
    const int want = idleNow() ? kIdleTickMs : kTickMs;
    if (m_tickTimer.interval() != want)
        m_tickTimer.setInterval(want);
}

void EffectScriptRunner::slotTick()
{
    updateTickRate();     // 5 Hz with nobody to see it (idleNow())
    bool ended = false;   // a run that ends (Once, N times) ended this tick
    // Effect scripts run in BOTH modes: live in Operate, and on the previewed
    // scene in Edit so the operator can fly the beam (joystick) while building.
    // The previewed scene is started via Function::start() in Design too, so it
    // has live instances here.  The beam position carries continuously across an
    // Edit↔Run switch via m_lastSpotDeg (followMode = "lastPosition").
    // NOTE: no lock is held across runTick(). m_instances is main-thread-only
    // (see the header) and writeDMX() no longer reads it, so the MasterTimer
    // thread cannot be blocked by script evaluation here.
    /* The "midi" data channel is rebuilt here, once per tick, not on every
       input value: it is a few thousand QVariants per input universe, and
       a busy input (16 universes of Art-Net, every channel changing, lands
       on the note range too) rebuilt it ~90,000 times a second on the GUI
       thread (pb5). Effects only read it here anyway. */
    if (m_midiDirty)
    {
        m_midiDirty = false;
        publishMidiData();
    }

    m_stageBeams.begin(ShowClock::nowMs());

    // Once a second: an effect given its script, or gone, since.
    if (++m_tapeTick % (1000 / kTickMs) == 0)
        lookForTape();
    if (m_tape.isRunning())
        m_tape.follow();

    QMutexLocker locker(&m_instanceMutex);
    bool anyTicked = false;
    for (EffectInstance *inst : m_instances)
    {
        // Wait-for-input: an input-reactive effect (midi/audio/joystick) whose
        // last frame drove nothing, with no new input since, is skipped entirely
        // — no 1024-cell JS rebuild at 50 Hz just to emit black. It keeps its
        // (empty) last writes and wakes the moment fresh input sets m_inputDirty.
        // Time-driven effects (canIdle() == false) always tick.
        if (inst->canIdle() && inst->lastFrameEmpty() && !m_inputDirty)
            continue;

        anyTicked = true;
        inst->setLastSpotPositions(m_lastSpotDeg);
        inst->setDataChannels(m_dataChannels);
        handTape(inst);
        const bool ending = !inst->runDone() && !inst->isFadingOut() && inst->endsByRuns();
        if (ending)
            inst->setEndsItsHit(playsForHitsOnly(inst));
        const bool worked = inst->isValid(), threw = !inst->tickError().isEmpty();
        inst->runTick();
        if (worked && !inst->isValid())
            noteFailure(inst->effectPaletteId(), inst->error());    // it never came to an end
        else if (!inst->tickError().isEmpty() && !threw)
            noteFailure(inst->effectPaletteId(), QStringLiteral("its script ends in an error every time: %1").arg(inst->tickError()));
        else if (threw && inst->tickError().isEmpty() && m_failures.remove(inst->effectPaletteId()) > 0)
            emit failuresChanged();                                 // it answers again
        ended = ended || (ending && inst->runDone());

        // Capture the pan/tilt the script just produced so a later scene (whose
        // followspot uses followMode = "lastPosition") can resume from where the
        // beam left off — even after this instance is destroyed on scene stop.
        const QHash<quint32, QPointF> &deg = inst->lastIntentDegrees();
        for (auto it = deg.constBegin(); it != deg.constEnd(); ++it)
            m_lastSpotDeg[it.key()] = it.value();
    }
    // Consume the input edge once every instance has had its chance to react.
    m_inputDirty = false;

    // Reap instances whose release fade-out has completed.
    bool reaped = false;
    {
        QMutableListIterator<EffectInstance*> rit(m_instances);
        while (rit.hasNext())
        {
            EffectInstance *inst = rit.next();
            if (inst->fadeOutDone())
            {
                rit.remove();
                // Gone at the end of its fade out: its live controls with it.
                if (QLCPalette *pal = m_doc->palette(inst->effectPaletteId()))
                    pal->setFollowSizesBeamLive(-1);
                delete inst;
                reaped = true;
            }
        }
    }

    // Bound the per-instance QJSEngine heap: runTick() allocates a fresh fixtures
    // array + objects every tick, which V4 only reclaims lazily, so RSS creeps up
    // over a long show. GC one instance every few ticks (round-robin, not all at
    // once) so the cost is spread and no single tick stalls. This is on the main
    // thread; writeDMX() reads m_publishedWrites, so the DMX thread never waits.
    if (!m_instances.isEmpty() && (++m_gcTick % GC_EVERY_TICKS) == 0)
    {
        m_gcCursor = (m_gcCursor + 1) % m_instances.size();
        m_instances.at(m_gcCursor)->collectGarbage();
    }
    locker.unlock();
    settleTails();

    // Nothing ticked and nothing reaped → the aggregate is unchanged; skip the
    // rebuild. A reap must republish so the removed effect's last frame is dropped.
    // An idle effect fading in or out still moves: its depth is in the writes.
    bool depthMoving = false;
    if (!anyTicked && !reaped)
        for (const EffectInstance *inst : m_instances)
            depthMoving = depthMoving || inst->depthMoving();
    if (anyTicked || reaped || depthMoving)
        publishWrites();

    // A completed fade-out may have emptied the instance list — release the
    // DMXSource + faders, mirroring destroyInstancesForScene's tail. (m_instances
    // is main-thread-only and slotTick runs on the main thread, so this read is
    // safe without the lock.)
    if (reaped && m_instances.isEmpty() && m_registered)
    {
        m_registered = false;
        if (m_doc->masterTimer())
            m_doc->masterTimer()->unregisterDMXSource(this);
        QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
        for (auto it2 = m_faders.begin(); it2 != m_faders.end(); ++it2)
        {
            int idx = it2.key() & kUniverseMask;
            if (!it2.value().isNull() && idx >= 0 && idx < ua.size())
                ua.at(idx)->dismissFader(it2.value());
        }
        m_doc->inputOutputMap()->releaseUniverses(false);
        m_faders.clear();
        steadyStrobes(ua, QHash<int, uchar>());
    }

    // Last: a hit may let go on it.
    if (ended)
        emit runsEnded();
}

bool EffectScriptRunner::playsForHitsOnly(const EffectInstance *inst) const
{
    if (m_hitFunctions.isEmpty())
        return false;
    bool any = false;
    const QList<quint32> scenes = inst->sceneIds();
    for (quint32 sid : scenes)
    {
        const Function *f = m_doc->function(sid);
        if (f == nullptr)
            continue;
        const QList<FunctionParent> sources = f->sources();
        for (const FunctionParent &p : sources)
        {
            if (p.type() != FunctionParent::Function || !m_hitFunctions.contains(p.id()))
                return false;
            any = true;
        }
    }
    return any;
}

void EffectScriptRunner::placeOverHits()
{
    QSet<quint32> on;
    for (EffectInstance *inst : std::as_const(m_instances))
    {
        bool running = false;
        int place = 0;
        const QList<quint32> scenes = inst->sceneIds();
        for (quint32 sid : scenes)
        {
            const Function *f = m_doc->function(sid);
            if (f == nullptr || !f->isRunning())
                continue;
            running = true;
            if (f->fadePriority() != int(Universe::HitOverride))
                continue;
            // The hit that plays it: all of a hit's effects share a place.
            quint32 hit = sid;
            const QList<FunctionParent> sources = f->sources();
            for (const FunctionParent &p : sources)
                if (p.type() == FunctionParent::Function)
                    hit = p.id();
            if (!m_overPlaces.contains(hit))
            {
                m_overPlace = m_overPlace % kOverPlaces + 1;
                m_overPlaces.insert(hit, m_overPlace);
            }
            on.insert(hit);
            place = qMax(place, m_overPlaces.value(hit));
        }
        // All its scenes stopped, or it is fading out: it goes from where it is.
        if (running && !inst->isFadingOut())
            inst->setOverHit(place);
    }
    // Let go of: fired again, it goes on top, as its values do.
    for (auto it = m_overPlaces.begin(); it != m_overPlaces.end();)
        it = on.contains(it.key()) ? std::next(it) : m_overPlaces.erase(it);
}

EffectInstance *EffectScriptRunner::instanceForPalette(quint32 paletteId) const
{
    QMutexLocker locker(&m_instanceMutex);
    // The newest: a wave's tail before it plays by itself.
    for (int i = int(m_instances.size()) - 1; i >= 0; --i)
        if (m_instances.at(i)->effectPaletteId() == paletteId && !m_instances.at(i)->isTail())
            return m_instances.at(i);
    return nullptr;
}

void EffectScriptRunner::updateEffectParams(quint32 paletteId)
{
    // Live param edit: overlay the palette's new values onto the running instance
    // (main thread — same thread runTick() runs on, so no lock vs. the tick). No
    // instance recreation, so the effect keeps its JS state.
    if (EffectInstance *inst = instanceForPalette(paletteId))
    {
        /* One that ends, playing only for an editor's preview, plays again
           once the change stops: until then no step of a drag restarts it. */
        const bool refires = m_doc->showTree() != nullptr && m_doc->showTree()->refiresEdits()
                             && onlyPreviewed(inst);
        inst->reloadParamsFromPalette(!refires);
        // An override held over a changed look: what it plays now.
        syncFollowSizesLive(inst);
        if (refires && inst->endsByRuns())
            m_doc->showTree()->effectEdited(paletteId);
    }
}

bool EffectScriptRunner::onlyPreviewed(const EffectInstance *inst) const
{
    bool previewed = false;
    for (quint32 sid : inst->sceneIds())
    {
        const Function *f = m_doc->function(sid);
        if (f != nullptr && f->startedOnlyByPreview())
            previewed = true;
        else if (f != nullptr && f->isRunning())
            return false;
    }
    return previewed;
}

bool EffectScriptRunner::refireForEdit(quint32 paletteId)
{
    EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr || inst->isFadingOut() || !inst->endsByRuns())
        return false;
    // Only what an editor plays: a run's own effect is not touched.
    if (!onlyPreviewed(inst))
        return false;
    inst->sceneStarted();
    return true;
}

bool EffectScriptRunner::isPlaying(quint32 paletteId) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    return inst != nullptr && !inst->isFadingOut();
}

bool EffectScriptRunner::setParamOverride(quint32 paletteId, const QString &param, double value)
{
    EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr || inst->isFadingOut())
        return false;
    inst->setOverride(param, value);
    syncFollowSizesLive(inst);
    emit overridesChanged(paletteId);
    return true;
}

void EffectScriptRunner::syncFollowSizesLive(EffectInstance *inst)
{
    /* A follow spot whose Framing or Width on Subject a live control has:
       its Aim looks aim for the size it plays (AimSolver::sceneFramesSubject). */
    if (inst == nullptr || !inst->isFollowSpot())
        return;
    QLCPalette *pal = m_doc->palette(inst->effectPaletteId());
    if (pal == nullptr)
        return;
    const QHash<QString, double> &over = inst->overrides();
    if (!over.contains(FollowSpotFraming::framingKey()) && !over.contains(FollowSpotFraming::widthKey()))
    {
        pal->setFollowSizesBeamLive(-1);
        return;
    }
    QHash<QString, double> values;
    for (const QString &k : { FollowSpotFraming::framingKey(), FollowSpotFraming::widthKey() })
        values.insert(k, inst->paramValue(k));
    pal->setFollowSizesBeamLive(FollowSpotFraming::sizesBeam(FollowSpotFraming::fromParams(values)) ? 1 : 0);
}

void EffectScriptRunner::clearParamOverride(quint32 paletteId, const QString &param)
{
    EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr || !inst->overrides().contains(param))
        return;
    inst->clearOverride(param);
    syncFollowSizesLive(inst);
    emit overridesChanged(paletteId);
}

QHash<QString, double> EffectScriptRunner::paramOverrides(quint32 paletteId) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    return inst != nullptr ? inst->overrides() : QHash<QString, double>();
}

double EffectScriptRunner::paramValue(quint32 paletteId, const QString &param, bool *ok) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr)
    {
        if (ok != nullptr)
            *ok = false;
        return 0.0;
    }
    return inst->paramValue(param, ok);
}

bool EffectScriptRunner::setFollowSpotPad(quint32 paletteId, const FollowSpotFraming::Pad &pad)
{
    EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr || inst->isFadingOut() || !inst->isFollowSpot())
        return false;
    inst->setFollowSpotPad(pad);
    return true;
}

bool EffectScriptRunner::followSpotPad(quint32 paletteId, FollowSpotFraming::Pad &pad) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr || !inst->isFollowSpot())
        return false;
    pad = inst->followSpotPad();
    return true;
}

bool EffectScriptRunner::followSpotSize(quint32 paletteId, FollowSpotFraming::Look &look,
                                        FollowSpotFraming::Pad &pad) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    if (inst == nullptr || !inst->isFollowSpot())
        return false;
    look = inst->followSpotLook();
    pad = inst->followSpotPad();
    return true;
}

QList<EffectScript::ParamDef> EffectScriptRunner::paramDefs(quint32 paletteId) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    return inst != nullptr ? inst->paramDefs() : QList<EffectScript::ParamDef>();
}

quint32 EffectScriptRunner::sceneOf(quint32 paletteId) const
{
    const EffectInstance *inst = instanceForPalette(paletteId);
    return inst != nullptr && !inst->isFadingOut() ? inst->sceneId() : Function::invalidId();
}

void EffectScriptRunner::discardParked(quint32 paletteId)
{
    delete m_parked.take(paletteId);
}

static const quint64 kAnyScene = quint64(0xFFFFFFFFu) << 32;

QList<EffectInstance::DmxWrite> EffectScriptRunner::tapeWrites(const EffectInstance *inst) const
{
    const QList<EffectInstance::DmxWrite> all = inst->dmxWrites();
    QList<EffectInstance::DmxWrite> out;
    out.reserve(all.size());
    for (EffectInstance::DmxWrite w : all)
    {
        const float depth = m_sizeMaster * (inst->splitRelease() ? inst->depthFor(w.fixtureId, w.channel)
                                                                 : inst->depth());
        /* A wheel or a gobo is one or the other, never part way: on the way
           back to the show it changes half way there, not at the end of it. */
        if (w.snap && depth < 0.5f && inst->isFadingOut())
            continue;
        if (!w.snap)
            w.depth *= depth;
        out.append(w);
    }
    return out;
}

void EffectScriptRunner::publishWrites()
{
    QList<EffectInstance::DmxWrite> combined;
    QList<const EffectInstance *> published;
    QList<int> publishedFrom;
    QVector<QVector<SceneGate> > gateSets;
    QSet<quint64> drawn;
    /* Show only: an effect on a Show-only fixture carries the gates of the
       scenes it plays for, and writeDMX() puts it on the held fader while
       they say "not the show" (a preview, a Test, a cue left running from
       Design) -- in both modes, read each tick: no window at a mode switch.
       The rig views still get it (a held fader is kept off only live). */
    /* Against the rules as they are now: the keeper's list, or a universe
       a Show-only fixture was just marked on (before its rebuild). */
    const OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    bool anyShowOnly = rules != nullptr && rules->showOnlyFixtures().isEmpty() == false;
    if (!anyShowOnly)
        for (Universe *u : m_doc->inputOutputMap()->universes())
            if (u != nullptr && u->showOnlyChannelCount() > 0)
            {
                anyShowOnly = true;
                break;
            }
    {
        QMutexLocker locker(&m_instanceMutex);
        placeOverHits();
        for (const EffectInstance *inst : m_instances)
        {
            if (!m_offStage.isEmpty())
            {
                // Every scene it plays for held off stage: nothing drawn.
                bool held = true;
                for (quint32 sid : inst->sceneIds())
                    held = held && m_offStage.contains(sid);
                if (held)
                    continue;
            }
            const int from = int(combined.size());
            published << inst;
            publishedFrom << from;
            combined += inst->wantsTape() ? tapeWrites(inst) : inst->dmxWrites();
            if (inst->overHit() > 0)
                for (int i = from; i < int(combined.size()); ++i)
                    combined[i].over = inst->overHit();
            if (anyShowOnly)
            {
                int set = -1;
                for (int i = from; i < int(combined.size()); ++i)
                {
                    const Fixture *fx = m_doc->fixture(combined.at(i).fixtureId);
                    if (fx == nullptr || (fx->outputRules() & Fixture::ShowOnly) == 0)
                        continue;
                    if (set < 0)
                    {
                        QVector<SceneGate> gates;
                        for (quint32 sid : inst->sceneIds())
                            if (const Function *f = m_doc->function(sid))
                                gates << qMakePair(f->previewGate(), f->showStamp());
                        set = int(gateSets.size());
                        gateSets << gates;
                    }
                    combined[i].showOnly = true;
                    combined[i].gateSet = set;
                }
            }
            // Part way in or out: each write that far over what is under it.
            // The board's Effect size fader takes every effect down with it.
            if (inst->letGoAsTail())
                for (int i = from; i < int(combined.size()); ++i)
                    if (!combined.at(i).multiply)
                        combined[i].scale = -1.0f;      // its value, not a share of the look's
            const float depth = inst->depth() * m_sizeMaster;
            if (inst->wantsTape())
                ;       // tapeWrites() has each one's
            else if (inst->wantsBeams())
            {
                for (int i = from; i < int(combined.size()); ++i)
                    combined[i].depth = m_sizeMaster * combined.at(i).mix
                        * (combined.at(i).multiply ? inst->depthOfShare(combined.at(i))
                                                   : inst->depthFor(combined.at(i).fixtureId, combined.at(i).channel));
            }
            else if (inst->splitRelease())
            {
                // Let go of both ways: each channel on its own ramp.
                for (int i = from; i < int(combined.size()); ++i)
                    if (!combined.at(i).snap)
                        combined[i].depth = inst->depthFor(combined.at(i).fixtureId,
                                                           combined.at(i).channel) * m_sizeMaster
                                            * combined.at(i).mix;
            }
            else if (depth < 1.0f)
                for (int i = from; i < int(combined.size()); ++i)
                    if (!combined.at(i).snap)
                        combined[i].depth = depth * combined.at(i).mix;
            for (quint32 sid : inst->tickedScenes())
                drawn.insert((quint64(sid) << 32) | inst->effectPaletteId());
        }
        if (published.size() > 1)
            joinTails(published, publishedFrom, combined, m_doc);
        // A wheel stays where it is by itself: held only against a new one.
        combined.erase(std::remove_if(combined.begin(), combined.end(), [](const EffectInstance::DmxWrite &w) {
            return w.heldWith >= 0 && w.snap && !w.replace;
        }), combined.end());
    }
    for (auto it = m_failures.constBegin(); it != m_failures.constEnd(); ++it)
        drawn.insert(kAnyScene | it.key());

    QMutexLocker locker(&m_writesMutex);
    m_publishedWrites = combined;
    m_publishedGateSets = gateSets;
    m_drawn = drawn;
}

void EffectScriptRunner::setSizeMaster(float size)
{
    size = qBound(0.0f, size, 1.0f);
    if (size == m_sizeMaster)
        return;
    m_sizeMaster = size;
    publishWrites();        // at once, not at the next tick that draws
}

void EffectScriptRunner::setScenesOffStage(const QSet<quint32> &sceneIds)
{
    if (sceneIds == m_offStage)
        return;
    m_offStage = sceneIds;
    publishWrites();        // at once, not at the next tick that draws
}

bool EffectScriptRunner::hasDrawn(quint32 sceneId, quint32 paletteId) const
{
    QMutexLocker locker(&m_writesMutex);
    return m_drawn.contains((quint64(sceneId) << 32) | paletteId)
        || m_drawn.contains(kAnyScene | paletteId);
}

void EffectScriptRunner::setDataChannel(const QString &name, const QVariantMap &data)
{
    m_dataChannels[name] = data;
    // Fresh input (midi/audio/joystick) → wake idle input-reactive effects on the
    // next tick (see slotTick's idle skip).
    m_inputDirty = true;
}

void EffectScriptRunner::publishMidiData()
{
    // Build a per-universe view AND a merged "any-source" view. Effects read the
    // merged data.midi by default, or data.midi.universes[<n>] to lock onto one
    // device (n = the universe number shown on the Inputs/Outputs page).
    int   mergedVel[128];
    bool  mergedHeld[128];
    for (int i = 0; i < 128; i++) { mergedVel[i] = 0; mergedHeld[i] = false; }
    bool    anySustain  = false;
    int     lastNote    = -1;
    int     lastVel     = 0;
    quint32 noteOnCount = 0;
    QVariantMap universes;

    for (auto it = m_midiByUniverse.constBegin(); it != m_midiByUniverse.constEnd(); ++it)
    {
        const MidiNoteState &st = it.value();
        QVariantList vel, held;
        vel.reserve(128);
        held.reserve(128);
        for (int i = 0; i < 128; i++)
        {
            vel << int(st.velocity[i]);
            held << st.held[i];
            if (st.held[i])
            {
                mergedHeld[i] = true;
                if (int(st.velocity[i]) > mergedVel[i]) mergedVel[i] = st.velocity[i];
            }
        }
        if (st.sustain) anySustain = true;
        noteOnCount += st.noteOnCount;
        if (st.lastNote >= 0) { lastNote = st.lastNote; lastVel = st.lastVelocity; }

        QVariantMap um;
        um[QStringLiteral("velocity")]     = vel;
        um[QStringLiteral("held")]         = held;
        um[QStringLiteral("sustain")]      = st.sustain;
        um[QStringLiteral("lastNote")]     = st.lastNote;
        um[QStringLiteral("lastVelocity")] = st.lastVelocity;
        um[QStringLiteral("noteOnCount")]  = int(st.noteOnCount);
        // Key by the 1-based universe number shown on the I/O page.
        universes[QString::number(it.key() + 1)] = um;
    }

    QVariantList velocity, held;
    velocity.reserve(128);
    held.reserve(128);
    for (int i = 0; i < 128; i++) { velocity << mergedVel[i]; held << mergedHeld[i]; }

    QVariantMap md;
    md[QStringLiteral("velocity")]     = velocity;      // merged [128] 0-127
    md[QStringLiteral("held")]         = held;          // merged [128] bool
    md[QStringLiteral("sustain")]      = anySustain;
    md[QStringLiteral("lastNote")]     = lastNote;
    md[QStringLiteral("lastVelocity")] = lastVel;
    md[QStringLiteral("noteOnCount")]  = int(noteOnCount);
    md[QStringLiteral("universes")]    = universes;     // per-source states
    setDataChannel(QStringLiteral("midi"), md);
}

// ---------------------------------------------------------------------------
// Input routing
// ---------------------------------------------------------------------------

void EffectScriptRunner::slotInputValueChanged(quint32 universe, quint32 channel,
                                                uchar value, const QString &key)
{
    Q_UNUSED(key)

    // Any input event wakes idle input-reactive effects for the next tick (covers
    // bound CC/joystick inputs that don't flow through setDataChannel).
    m_inputDirty = true;

    // --- MIDI note/CC → the "midi" data channel (for note-reactive effects) ---
    // The MIDI plugin decodes notes to input channels 128-255 (note = ch-128,
    // value = velocity*2, 0 = note-off) and CCs to 0-127 (CC64 = sustain).
    // NOTE: not scoped by patch type yet — a non-MIDI input in this channel range
    // would also register; MIDI effects are opt-in via dataChannels:["midi"].
    if (channel >= 128 && channel <= 255)
    {
        MidiNoteState &st = m_midiByUniverse[universe];   // per-source state
        const int note = int(channel) - 128;
        const bool held = value > 0;
        if (held)
        {
            const uchar vel = (value == 255) ? 127 : uchar(value >> 1);
            st.velocity[note] = vel;
            if (!st.held[note])
            {
                st.noteOnCount++;
                st.lastNote = note;
                st.lastVelocity = vel;
            }
            st.held[note] = true;
        }
        else
        {
            st.held[note] = false;   // release; keep velocity as decay ref
        }
        m_midiDirty = true;
    }
    else if (channel == 64)   // CC64 sustain pedal
    {
        MidiNoteState &st = m_midiByUniverse[universe];
        const bool sus = value >= 128;        // MIDI2DMX(64) == 128
        if (sus != st.sustain)
        {
            st.sustain = sus;
            m_midiDirty = true;
        }
    }

    const float norm = value / 255.0f;

    QMutexLocker locker(&m_instanceMutex);
    for (EffectInstance *inst : m_instances)
    {
        QLCPalette *pal = m_doc->palette(inst->effectPaletteId());
        if (!pal) continue;

        const QMap<QString, QPair<quint32,quint32>> &binds = pal->effectInputBindings();
        for (auto it = binds.constBegin(); it != binds.constEnd(); ++it)
        {
            if (it.value().first == universe && it.value().second == channel)
                inst->setInputValue(it.key(), norm);
        }
    }
}

// ---------------------------------------------------------------------------
// DMXSource — timer thread
// ---------------------------------------------------------------------------

void EffectScriptRunner::writeDMX(MasterTimer *timer, QList<Universe*> universes)
{
    Q_UNUSED(timer)

    // Effect scripts write in both modes — live in Operate, and on the previewed
    // scene in Edit (so the joystick can fly the beam while building).

    // Each tick's channels REPLACE the last tick's, so a channel the effect
    // stops writing (e.g. fixture removed from scene) doesn't linger. Built per
    // universe here and swapped in whole below: universes run processFaders()
    // on their own threads, and emptying the fader first left a window where
    // one could send a blank frame -- the rig flashed under a static look.
    QHash<int, QList<FadeChannel> > next;
    for (auto it = m_faders.constBegin(); it != m_faders.constEnd(); ++it)
        next[it.key()];

    // Take a copy of the last published tick and release immediately. This mutex
    // is NEVER held across script evaluation (that is the whole reason it exists
    // separately from m_instanceMutex), so this can't stall the DMX thread.
    QList<EffectInstance::DmxWrite> writes;
    QVector<QVector<SceneGate> > gateSets;
    {
        QMutexLocker locker(&m_writesMutex);
        writes = m_publishedWrites;
        gateSets = m_publishedGateSets;     // shared, not copied
    }

    /* Show only: a write on a Show-only fixture goes out only for a scene
       that is the show (its gate, read now); one whose scenes are all not
       the show -- or that has no scene at all -- goes on a fader of its own
       that holds the Show-only channels, composed apart. So does a write
       the last publish did not mark on a channel that is Show only now
       (the rule given, a fixture patched there since): the universe's own
       bits, this tick. */
    QList<EffectInstance::DmxWrite> held;
    const quint32 session = GenericFader::liveEpoch();
    bool anyShowOnly = gateSets.isEmpty() == false;
    for (int u = 0; !anyShowOnly && u < universes.size(); ++u)
        anyShowOnly = universes.at(u) != nullptr && universes.at(u)->showOnlyChannelCount() > 0;
    if (anyShowOnly)
    {
        for (int i = int(writes.size()) - 1; i >= 0; --i)
        {
            EffectInstance::DmxWrite &w = writes[i];
            bool hold;
            if (w.showOnly)
            {
                /* Held unless one of its scenes is the show; none: held. It
                   carries the latest stamp of those that are (R8-5): the
                   universe counts it on a channel only when later than that
                   channel's mark, as every writer (no trusted bypass). */
                hold = true;
                if (w.gateSet >= 0 && w.gateSet < gateSets.size())
                    for (const SceneGate &g : gateSets.at(w.gateSet))
                        if (g.first && g.second && g.first->load(std::memory_order_acquire) == false)
                        {
                            const quint32 st = g.second->load(std::memory_order_acquire);
                            if (st >= session)
                            {
                                hold = false;
                                w.stamp = qMax(w.stamp, st);
                            }
                        }
            }
            else
            {
                Universe *uni = w.universeId >= 0 && w.universeId < universes.size()
                                ? universes.at(w.universeId) : nullptr;
                hold = uni != nullptr && uni->showOnlyChannelCount() > 0
                       && w.addr >= 0 && w.addr < UNIVERSE_SIZE
                       && (uni->channelCapabilities(ushort(w.addr)) & Universe::ShowOnlyOutput);
            }
            if (hold)
            {
                // A Show-only fixture is never on the tape: marked since.
                if (!w.tape)
                    held.prepend(w);
                writes.removeAt(i);
            }
        }
    }

    /* An override hit's effects play over that hit's own values, on faders
       of their own at its priority: on the effects' usual ones the hit's
       static colour covered its own Breathe. Composed apart, a hit at a
       time; one fired later goes above, as its values do. */
    QMap<int, QList<EffectInstance::DmxWrite> > apart;      // key bits -> writes
    const auto takeOver = [&apart](QList<EffectInstance::DmxWrite> &from, int bits) {
        const auto isOver = [](const EffectInstance::DmxWrite &w) { return w.over > 0; };
        if (std::none_of(from.cbegin(), from.cend(), isOver))
            return;
        for (const EffectInstance::DmxWrite &w : std::as_const(from))
            if (w.over > 0)
                apart[(w.over << kOverShift) | bits].append(w);
        from.removeIf(isOver);
    };
    /* What plays the tape: over the other effects, so that a level of theirs
       does not scale it, on faders that say so (Universe::recordTape()). */
    const auto isTape = [](const EffectInstance::DmxWrite &w) { return w.tape; };
    if (std::any_of(writes.cbegin(), writes.cend(), isTape))
    {
        for (const EffectInstance::DmxWrite &w : std::as_const(writes))
            if (w.tape)
                apart[(w.over << kOverShift) | kTapeFader].append(w);
        writes.removeIf(isTape);
    }
    takeOver(writes, 0);
    takeOver(held, kHeldFader);

    // The bars a ring is on some cells of: theirs are worked out by the fader.
    QHash<int, QVector<SharedDimmer> > shared;              // fader key -> them
    const auto compose = [this, &shared](const QList<EffectInstance::DmxWrite> &from, int bits) {
        QVector<SharedDimmer> of;
        const QList<EffectInstance::DmxWrite> composed = composeWrites(from, m_doc, &of);
        for (const SharedDimmer &s : std::as_const(of))
            shared[s.universe | bits] << s;
        return composed;
    };
    writes = compose(writes, 0);
    QList<QPair<int, int> > parts;                          // up to here -> key bits
    parts << qMakePair(int(writes.size()), 0);
    if (held.isEmpty() == false)
    {
        writes += compose(held, kHeldFader);
        parts << qMakePair(int(writes.size()), kHeldFader);
    }
    for (auto it = apart.constBegin(); it != apart.constEnd(); ++it)
    {
        writes += compose(it.value(), it.key());
        parts << qMakePair(int(writes.size()), it.key());
    }

    // An override hit let go of: its effects' faders go with it.
    for (auto it = m_faders.begin(); it != m_faders.end();)
    {
        const int bits = it.key() & ~kUniverseMask;
        if ((bits >> kOverShift) == 0 || apart.contains(bits))
        {
            ++it;
            continue;
        }
        const int u = it.key() & kUniverseMask;
        if (!it.value().isNull() && u < universes.size() && universes.at(u) != nullptr)
            universes.at(u)->dismissFader(it.value());
        next.remove(it.key());
        it = m_faders.erase(it);
    }

    int part = 0;
    for (int i = 0; i < int(writes.size()); ++i)
    {
        while (i >= parts.at(part).first)
            ++part;
        const EffectInstance::DmxWrite &w = writes.at(i);
        if (w.universeId < 0 || w.universeId >= universes.size())
            continue;
        Universe *uni = universes.at(w.universeId);
        if (!uni)
            continue;
        const int key = w.universeId | parts.at(part).second;

        // Get or create a GenericFader for this universe. Using a fader
        // instead of uni->write() ensures that processFaders() writes our
        // values AFTER zeroIntensityChannels() has run — without this,
        // the RGB writes are wiped before they reach the DMX output.
        //
        // Priority is Override (not Auto): an effect palette is meant to
        // layer ON TOP of the scene it's attached to.  At equal (Auto)
        // priority the winner is decided by fader insertion order, which is
        // fragile across scene transitions — the scene's Aim/PanTilt palette
        // could win and the effect's pan/tilt would be silently overridden
        // (followspot couldn't move the beam).  Override guarantees the
        // effect fader is written last, so it reliably wins LTP channels
        // (pan/tilt).  HTP channels (intensity) still max regardless of
        // order, so this doesn't change colour/dimmer behaviour.
        QSharedPointer<GenericFader> &fader = m_faders[key];
        if (fader.isNull())
        {
            // On top of the Override faders too: a Show Tree preview's
            // scenes are Override, and one started after this fader was
            // made used to cover its effects (Universe::requestTopFader()).
            // An override hit's: over that hit, under one fired later.
            const bool tape = (key & kTapeFader) != 0;
            fader = ((key & ~kTapeFader) >> kOverShift) > 0 ? uni->requestFader(Universe::HitOverride)
                                                            : uni->requestTopFader(Universe::Override, tape ? 2 : 1);
            fader->setName(QStringLiteral("EffectScript"));
            fader->setPlaysTape(tape);
            fader->setDoc(m_doc);        // unpatched fixtures: shown, not sent
            // Show only: the writes are sorted by their scenes' gates above
            // -- the held fader holds; the other is stamped channel by
            // channel with its writes' scenes' stamps (below).
            fader->setHoldsShowOnly(key & kHeldFader);
            next[key];
        }

        /* The low byte of a pan goes with its high one: mixed apart on the way
           in or out, it saw-tooths. */
        if (w.fine && !next[key].isEmpty())
        {
            FadeChannel &high = next[key].last();
            if (high.fixture() == w.fixtureId && high.channelCount() == 1
                && int(high.addressInUniverse()) + 1 == w.addr)
            {
                high.addChannel(w.channel);
                high.setTarget(w.value, 1);
                high.setCurrent(w.value, 1);
                continue;
            }
        }

        FadeChannel fc(m_doc, w.fixtureId, w.channel);
        // R8-5: a Show-only write counts where its scene's stamp is later
        // than the channel's mark -- the universe's test, per channel.
        if (w.showOnly && !(key & kHeldFader) && fc.addressInUniverse() != QLCChannel::invalid())
            for (int c = 0; c < int(fc.channelCount()); ++c)
                fader->setChannelLiveEpoch(int(fc.addressInUniverse()) + c, w.stamp);
        fc.setTarget(w.value);
        fc.setCurrent(w.value);
        fc.setFadeTime(0);
        // replace=true → the effect OWNS this channel: write it verbatim
        // (bypassing the HTP merge) so it can drive the value DOWN below the
        // scene's level (e.g. a candle dimmer flicker under a lit base).
        if (w.replace)
            fc.addFlag(FadeChannel::Override);
        // A level: what is under it, times the level (FadeChannel::Mix
        // at depth 0: none of its own value). Fading in or out, the level
        // is already part way from 1 (composeWrites()).
        if (w.multiply && w.scale >= 0)
        {
            fc.addFlag(FadeChannel::Override | FadeChannel::Mix);
            fc.setMix(0.0f, w.scale);
        }
        // Fading in or out: part way from what is under it to its value.
        else if (w.depth < 1.0f)
        {
            fc.addFlag(FadeChannel::Override | FadeChannel::Mix);
            if (!w.replace && w.htp)
                fc.addFlag(FadeChannel::MixHTP);
            fc.setMix(qMax(0.0f, w.depth), w.scale >= 0 ? w.scale : 1.0f);
        }
        // Not add(): the set is rebuilt from scratch, so add()'s HTP-merge
        // branch could never fire anyway -- but its insert branch logs a
        // qDebug() line per channel. At 50 Hz over a rig's worth of channels
        // that is thousands of formatted stderr writes per second on the
        // MasterTimer thread, which on its own can blow the tick budget.
        next[key].append(fc);
    }

    for (auto it = next.constBegin(); it != next.constEnd(); ++it)
    {
        QSharedPointer<GenericFader> fader = m_faders.value(it.key());
        // One a channel (composeWrites()): in place when the set is as it was.
        if (!fader.isNull())
            fader->replaceAllDistinct(it.value(), shared.value(it.key()));
    }

    QHash<int, uchar> strobing;
    for (const EffectInstance::DmxWrite &w : std::as_const(writes))
    {
        if (w.steady < 0 || w.universeId < 0 || w.addr < 0 || w.addr >= UNIVERSE_SIZE)
            continue;
        // A level goes by itself: each frame starts it at nothing.
        if (w.tape && w.universeId < universes.size() && universes.at(w.universeId) != nullptr
            && (universes.at(w.universeId)->channelCapabilities(ushort(w.addr)) & Universe::HTP))
            continue;
        strobing.insert((w.universeId << 9) | w.addr, uchar(w.steady));
    }
    // After the faders let go, or a universe's thread could write it back.
    if (!m_strobing.isEmpty() || !strobing.isEmpty())
        steadyStrobes(universes, strobing);
}

void EffectScriptRunner::steadyStrobes(const QList<Universe*> &universes, const QHash<int, uchar> &still)
{
    /* A strobe channel is LTP: with nothing writing it, it keeps its last
       value, and the light went on strobing after the effect was gone. Put
       straight to steady; a cue that sets it writes over this the same frame. */
    for (auto it = m_strobing.constBegin(); it != m_strobing.constEnd(); ++it)
    {
        const int u = it.key() >> 9;
        if (!still.contains(it.key()) && u < universes.size() && universes.at(u) != nullptr)
            universes.at(u)->setChannelDefaultValue(ushort(it.key() & 511), it.value());
    }
    m_strobing = still;
}

QList<EffectInstance::DmxWrite> EffectScriptRunner::composeWrites(const QList<EffectInstance::DmxWrite> &unordered,
                                                                  const Doc *doc, QVector<SharedDimmer> *shared)
{
    // In the look's order, top to bottom: what comes later is lower in the
    // list, and wins.
    const auto byLayer = [](const EffectInstance::DmxWrite &a, const EffectInstance::DmxWrite &b) {
        return a.layer < b.layer;
    };
    /* Usually one effect, or several already in their layers' order: then
       there is nothing to sort, and a sort of a burning rig's 24,000
       writes, every tick, was a fifth of the engine's side of it. */
    QList<EffectInstance::DmxWrite> sorted;
    const bool inOrder = std::is_sorted(unordered.cbegin(), unordered.cend(), byLayer);
    if (!inOrder)
    {
        sorted = unordered;
        std::stable_sort(sorted.begin(), sorted.end(), byLayer);
    }
    const QList<EffectInstance::DmxWrite> &writes = inOrder ? unordered : sorted;
    // What several effects write to one channel, layered as a desk does: a
    // colour sets it (the last effect's, if two do; the highest, if both only
    // add), and a dimmer on a no-dimmer head then scales whatever is there --
    // the effects' colour, else the look's own.
    /* (universe, address) -> index in composed: a flat table over the
       universes written, not a hash -- a lookup a write, 24,000 a tick.
       A write outside a universe's 512 (none should be) or far universes
       go by the hash. */
    int topUniverse = -1;
    for (const auto &w : writes)
        topUniverse = qMax(topUniverse, w.universeId);
    const bool flat = topUniverse >= 0 && topUniverse < 1024;
    QVector<int> table(flat ? (topUniverse + 1) * UNIVERSE_SIZE : 0, -1);
    QHash<qint64, int> at;                 // the rest; indices stored one up (0: none)
    QList<EffectInstance::DmxWrite> composed;
    QList<float> mul;
    QList<bool> haveSet;
    /* What is under a channel is scaled by this too: the levels of an effect
       above one that goes over it part way (DmxWrite::mixed), which scale
       what that one goes over, and not that one. */
    QHash<int, float> under;
    /* The dimmers of @p shared: the ring's level on each, and what the other
       effects on it leave under that. */
    QHash<int, int> sharedAt;              // index in composed -> in shared
    QVector<int> dimmers;                  // and back
    composed.reserve(writes.size());
    mul.reserve(writes.size());
    haveSet.reserve(writes.size());
    for (const auto &w : writes)
    {
        const bool inTable = flat && w.universeId >= 0 && w.addr >= 0 && w.addr < UNIVERSE_SIZE;
        int *slot = inTable ? &table[w.universeId * UNIVERSE_SIZE + w.addr]
                            : &at[(qint64(w.universeId) << 32) | quint32(w.addr)];
        const int found = inTable ? *slot : *slot - 1;
        /* An effect fading in or out (depth < 1): a dimmer scales by as
           much of itself as it is in, and the channel goes as far over
           what is under it as the most of them is in; colours that set
           it, each that far over the one before. All at depth 1: as
           before, to the bit. */
        const bool partial = w.depth < 1.0f;
        const float wScale = w.scale < 0 ? 1.0f
                             : partial ? 1.0f + (w.scale - 1.0f) * w.depth : w.scale;
        if (found < 0)
        {
            *slot = int(composed.size()) + (inTable ? 0 : 1);
            composed << w;
            // From here on, how much of it is a ring's.
            composed.last().mix = w.mixed ? w.depth : 0.0f;
            mul << wScale;
            haveSet << (w.scale < 0);
            if (w.shared && shared != nullptr)
            {
                SharedDimmer s;
                s.level = w.value;
                s.share = w.depth;
                sharedAt.insert(int(composed.size()) - 1, int(shared->size()));
                dimmers << int(composed.size()) - 1;
                shared->append(s);
            }
            continue;
        }
        const int i = found;
        EffectInstance::DmxWrite &c = composed[i];
        if (shared != nullptr && (w.shared || !sharedAt.isEmpty()))
        {
            const int known = sharedAt.value(i, -1);
            if (w.shared && known < 0)
            {
                SharedDimmer s;
                s.level = w.value;
                s.share = w.depth;
                if (!haveSet.at(i) && c.multiply)
                    s.scale = mul.at(i);
                else
                {
                    s.base = (haveSet.at(i) ? c.value : c.base) * mul.at(i);
                    s.baseShare = c.depth;
                }
                sharedAt.insert(i, int(shared->size()));
                dimmers << i;
                shared->append(s);
            }
            else if (known >= 0)
            {
                SharedDimmer &s = (*shared)[known];
                if (w.shared)
                {
                    // Another ring on it: that far over the first.
                    const float a = 1.0f - (1.0f - s.share) * (1.0f - w.depth);
                    if (a > 0.0f)
                        s.level = (s.level * s.share * (1.0f - w.depth) + w.value * w.depth) / a;
                    s.share = a;
                }
                else
                {
                    // Under it, whatever its place in the list (as below).
                    const bool sets = w.scale < 0;
                    if (sets || (!w.multiply && s.baseShare <= 0.0f))
                    {
                        const float a = 1.0f - (1.0f - s.baseShare) * (1.0f - w.depth);
                        if (a > 0.0f)
                            s.base = (s.base * s.baseShare * (1.0f - w.depth)
                                      + (sets ? w.value : w.base) * w.depth) / a;
                        s.baseShare = a;
                    }
                    s.level *= wScale;
                    s.base *= wScale;
                    s.scale *= wScale;
                }
            }
        }
        if (w.mixed && !haveSet.at(i))
        {
            // Over levels alone: over what they leave there.
            if (c.multiply)
            {
                under.insert(i, mul.at(i));
                c.value = w.value;
                c.depth = w.depth;
            }
            else
            {
                const float was = c.base * mul.at(i);
                const float a = 1.0f - (1.0f - c.depth) * (1.0f - w.depth);
                c.value = a <= 0.0f ? c.value
                        : uchar(qBound(0, qRound((was * c.depth * (1.0f - w.depth) + w.value * w.depth) / a), 255));
                c.depth = a;
            }
            mul[i] = 1.0f;
            c.replace = true;
            c.htp = c.multiply = false;
            c.mixed = true;
            c.mix = w.depth;
            haveSet[i] = true;
        }
        else if (c.mixed && w.scale >= 0)
        {
            /* A level under it in the list: of what is there with it over
               it. One that sets its own base (a Breathe's dimmer) has that
               under it instead. */
            if (!w.multiply)
            {
                const float a = 1.0f - (1.0f - c.depth) * (1.0f - w.depth);
                c.value = a <= 0.0f ? c.value
                        : uchar(qBound(0, qRound((c.value * c.depth + w.base * w.depth * (1.0f - c.depth)) / a), 255));
                c.depth = a;
            }
            mul[i] *= wScale;
        }
        else if (w.scale >= 0)
        {
            mul[i] *= wScale;
            /* A level with a dimmer on a head with none (Spotlight Chase
               over a Candle): both scale what is under it, whichever comes
               first in the list -- the dimmer's own base (full when the look
               sets none) would have made it full white, or dark, by order. */
            c.multiply = c.multiply || w.multiply;
            if (!haveSet.at(i))
                c.base = w.base;
            if (partial || c.depth < 1.0f)
                c.depth = qMax(c.depth, w.depth);
        }
        else if (haveSet.at(i) && c.htp && w.htp)
        {
            c.value = qMax(c.value, w.value);  // both only add: the higher
            if (partial || c.depth < 1.0f)
                c.depth = qMax(c.depth, w.depth);
        }
        else
        {
            // The lower in the list sets it -- a pan, a wheel slot, a colour
            // that owns its head -- whatever was above.
            if ((partial || c.depth < 1.0f) && haveSet.at(i))
            {
                const float a = 1.0f - (1.0f - c.depth) * (1.0f - w.depth);
                const float v = (float(c.value) * c.depth * (1.0f - w.depth) + float(w.value) * w.depth) / a;
                c.value = uchar(qBound(0, qRound(v), 255));
                c.depth = a;
            }
            else
            {
                c.value = w.value;
                if (partial || c.depth < 1.0f)
                    c.depth = qMax(c.depth, w.depth);
            }
            c.replace = c.replace || w.replace;
            c.mixed = c.mixed || w.mixed;
            c.mix = w.mixed ? 1.0f - (1.0f - c.mix) * (1.0f - w.depth) : c.mix * (1.0f - w.depth);
            c.htp = c.htp && w.htp;
            c.multiply = false;             // a value set: scaled, not what is under
            haveSet[i] = true;
        }
    }
    for (int i = 0; i < composed.size(); ++i)
    {
        EffectInstance::DmxWrite &c = composed[i];
        // Only levels on it: what is under it, times them all.
        if (c.multiply && !haveSet.at(i))
        {
            c.scale = mul.at(i);
            c.value = uchar(qBound(0, qRound(c.base * mul.at(i)), 255));
            continue;
        }
        // Part way: what is under it is scaled by the dimmers too.
        if (c.depth < 1.0f)
            c.scale = mul.at(i) * under.value(i, 1.0f);
        if (mul.at(i) == 1.0f && haveSet.at(i))
            continue;
        const int from = haveSet.at(i) ? c.value : c.base;
        c.value = uchar(qBound(0, qRound(from * mul.at(i)), 255));
        c.replace = true;
    }
    if (shared != nullptr && !shared->isEmpty() && doc != nullptr)
        fillCells(composed, dimmers, doc, *shared);
    return composed;
}

void EffectScriptRunner::fillCells(QList<EffectInstance::DmxWrite> &composed, const QVector<int> &dimmers,
                                   const Doc *doc, QVector<SharedDimmer> &shared)
{
    // What the effects write on each of those fixtures, by channel.
    QHash<quint32, int> of;                 // fixture -> its place in shared
    QVector<QVector<int> > written(shared.size());
    for (int s = 0; s < int(shared.size()); ++s)
    {
        const EffectInstance::DmxWrite &d = composed.at(dimmers.at(s));
        const Fixture *fxi = doc->fixture(d.fixtureId);
        shared[s].fixture = d.fixtureId;
        shared[s].universe = d.universeId;
        shared[s].first = d.addr - int(d.channel);
        shared[s].at = int(d.channel);
        of.insert(d.fixtureId, s);
        written[s].fill(-1, fxi != nullptr ? int(fxi->channels()) : 0);
    }
    quint32 last = Fixture::invalidId();
    int lastAt = -1;
    const int count = int(composed.size());
    for (int i = 0; i < count; ++i)
    {
        const EffectInstance::DmxWrite &w = composed.at(i);
        if (w.fixtureId != last)
        {
            last = w.fixtureId;
            lastAt = of.value(last, -1);
        }
        if (lastAt >= 0 && int(w.channel) < int(written.at(lastAt).size()))
            written[lastAt][int(w.channel)] = i;
    }

    for (int s = 0; s < int(shared.size()); ++s)
    {
        const EffectInstance::DmxWrite dimmer = composed.at(dimmers.at(s));
        Fixture *fxi = doc->fixture(dimmer.fixtureId);
        // (One with no address is shown, not sent: nothing under it to read.)
        const QLCFixtureMode *mode = fxi != nullptr && fxi->isPatched() ? fxi->fixtureMode() : nullptr;
        if (mode == nullptr)
            continue;
        const QList<int> forcedHTP = fxi->forcedHTPChannels(), forcedLTP = fxi->forcedLTPChannels();
        const QVector<QLCFixtureHead> heads = mode->heads();
        for (const QLCFixtureHead &head : heads)
            for (quint32 c : head.channels())
            {
                const QLCChannel *ch = mode->channel(c);
                if (c == dimmer.channel || int(c) >= int(written.at(s).size()) || !SharedDimmer::isEmitter(ch))
                    continue;
                const bool htp = forcedHTP.contains(int(c))
                    || (ch->group() == QLCChannel::Intensity && !forcedLTP.contains(int(c)));
                SharedDimmer::Cell cell;
                cell.at = int(c);
                const int at = written.at(s).at(int(c));
                written[s][int(c)] = -2;            // in two heads: once
                if (at >= 0)
                {
                    const EffectInstance::DmxWrite &w = composed.at(at);
                    if (!htp && !w.mixed)
                        continue;           // it keeps its last value: nothing under it to read
                    if (w.scale >= 0.0f)
                        cell.scale = w.scale;
                    if (!w.multiply)
                    {
                        cell.value = w.value;
                        cell.depth = w.depth;
                        cell.ring = w.mixed ? qMin(w.mix, w.depth) : 0.0f;
                        cell.adds = !w.replace && htp;
                    }
                }
                else if (at == -1 && htp)
                {
                    /* No effect is on it: what is under it, and the fader's
                       too, or a Fade and Stop would fade the dimmer of a
                       ring over the cue's own colour. */
                    EffectInstance::DmxWrite w = dimmer;
                    w.channel = c;
                    w.addr = shared.at(s).first + int(c);
                    w.value = w.base = 0;
                    w.replace = w.multiply = true;
                    w.scale = w.depth = 1.0f;
                    w.mixed = w.shared = false;
                    composed << w;
                }
                else
                    continue;
                shared[s].cells << cell;
            }
    }
    shared.removeIf([](const SharedDimmer &bar) { return bar.cells.isEmpty(); });
}

QHash<quint32, QString> EffectScriptRunner::failures() const
{
    return m_failures;
}
