/*
  Q Light Controller Plus
  effectinstance.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include "effectinstance.h"
#include "fadeshape.h"
#include "freerotation.h"
#include "fixturerest.h"
#include "effectruns.h"
#include "speedmasters.h"
#include "spreadlayer.h"
#include "mirrorpairs.h"
#include "wledfixture.h"
#include "colourmatch.h"
#include "aimsolver.h"
#include "matriximage.h"

#include "doc.h"
#include "scene.h"
#include "function.h"
#include "chaser.h"
#include "collection.h"
#include "chaserstep.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "channelmodifier.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "qlccapability.h"
#include "qlcfixturemode.h"
#include "qlcphysical.h"
#include "monitorproperties.h"
#include "righeads.h"
#include "floorfollow.h"
#include "fountain.h"
#include "stagetarget.h"
#include "blocking.h"
#include "scenevalue.h"
#include "universe.h"

#include "mastertimer.h"

#include <QJSValueIterator>
#include <algorithm>
#include <QVarLengthArray>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSet>
#include <QHash>
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include <QtMath>
#include <cmath>
#include <QRegularExpression>
#include <cstring>
#include <optional>
#include <algorithm>

EffectInstance::EffectInstance(Doc *doc, quint32 sceneId, quint32 effectPaletteId)
    : m_doc(doc)
    , m_sceneId(sceneId)
    , m_effectPaletteId(effectPaletteId)
{
    QLCPalette *pal = m_doc->palette(effectPaletteId);
    if (!pal)
    {
        qWarning() << "[EffectInstance] palette" << effectPaletteId << "not found";
        return;
    }

    m_scriptPath = pal->scriptPath();
    m_wledEffect = pal->wledEffect();
    m_isFollowSpot = pal->isFollowSpotEffect();

    // Load the script
    if (!m_script.load(pal->scriptPath()))
    {
        qWarning() << "[EffectInstance] failed to load script" << pal->scriptPath();
        return;
    }

    // Seed input default values from script meta
    for (const EffectScript::InputDef &d : m_script.inputDefs())
        m_inputValues[d.name] = d.defaultValue;

    // Override with palette-stored param/input values
    const QMap<QString, double> &paletteParams = pal->effectParamValues();
    for (auto it = paletteParams.constBegin(); it != paletteParams.constEnd(); ++it)
        m_paramValues[it.key()] = it.value();

    // Param renames: if a stored value lives under a former name (alias) and the
    // current name has none, carry it over. Keeps Effects/saved looks working
    // when a Generator renames a param.
    for (const EffectScript::ParamDef &d : m_script.paramDefs())
    {
        if (m_paramValues.contains(d.name))
            continue;
        for (const QString &alias : d.aliases)
        {
            if (m_paramValues.contains(alias))
            {
                m_paramValues[d.name] = m_paramValues.value(alias);
                break;
            }
        }
    }

    // Seed param defaults from script meta for anything not in palette
    for (const EffectScript::ParamDef &d : m_script.paramDefs())
    {
        if (d.type == QLatin1String("path"))
            continue;  // path params seeded from string params below
        if (d.type == QLatin1String("text") || d.type == QLatin1String("image"))
        {
            // Words, not a number: the script's own until the look says else
            m_stringParamValues[d.name] = d.defaultText;
            continue;
        }
        if (!m_paramValues.contains(d.name))
            m_paramValues[d.name] = d.defaultValue;
    }

    // Seed string/path params from palette
    const QMap<QString, QString> &strParams = pal->effectStringParams();
    for (auto it = strParams.constBegin(); it != strParams.constEnd(); ++it)
        m_stringParamValues[it.key()] = it.value();

    m_scriptRelease = m_script.onFinish() == QLatin1String("release");
    m_state = m_script.newState();
    m_elapsed.start();
    m_depthClock.start();
}

double EffectInstance::runPhase(qint64 el, int len, int runs)
{
    if (len <= 0)
        return 1.0;
    if (runs > 0 && el >= qint64(len) * runs)
        return 1.0;
    return double(el % len) / double(len);
}

void EffectInstance::setInputValue(const QString &slotName, float norm01)
{
    m_inputValues[slotName] = qBound(0.0f, norm01, 1.0f);
}

float EffectInstance::inputValue(const QString &slotName) const
{
    return m_inputValues.value(slotName, 0.5f);
}

void EffectInstance::setParamValue(const QString &name, double value)
{
    m_paramValues[name] = value;
}

void EffectInstance::setStringParamValue(const QString &name, const QString &value)
{
    m_stringParamValues[name] = value;
}

void EffectInstance::reloadParamsFromPalette(bool restart)
{
    // Live param edit (main thread): overlay the palette's current param values
    // onto the running instance WITHOUT resetting m_state, so a param change
    // (axis, note range from Learn, a slider) takes effect on the very next tick
    // while the effect keeps its phase/held-note levels. Without this the tick
    // reads m_paramValues, which was frozen at construction — the change was
    // written to the palette but never reached the live effect.
    QLCPalette *pal = m_doc->palette(m_effectPaletteId);
    if (pal == nullptr)
        return;
    /* How it runs, before and after: a Runs edit (Loop to Once, Once to
       3 times) plays the run again from its start, and so does a new speed
       for a wave (or steps) that has finished its cycles -- what the edit does is
       seen, not a frozen last frame. Not with @a restart off: whoever edits
       plays it again when the change stops. */
    const QString cyc = m_script.isOneShot() ? QString()
                      : m_script.runSteps().isValid() ? m_script.runSteps().rate : m_script.cycleParam();
    const double runsWas = m_paramValues.value(EffectRuns::runsKey(), -1.0);
    const double cycleWas = cyc.isEmpty() ? 0.0 : m_paramValues.value(cyc, 0.0);
    const QMap<QString, double> &pp = pal->effectParamValues();
    for (auto it = pp.constBegin(); it != pp.constEnd(); ++it)
        m_paramValues[it.key()] = it.value();
    // Anything the palette doesn't pin keeps its current value (already seeded to
    // the script default at construction).
    const QMap<QString, QString> &sp = pal->effectStringParams();
    for (auto it = sp.constBegin(); it != sp.constEnd(); ++it)
        m_stringParamValues[it.key()] = it.value();
    // A live override (a VC control) stays over the palette's edit.
    for (auto it = m_overrides.constBegin(); it != m_overrides.constEnd(); ++it)
        if (it.key() != spreadOverrideKey() && it.key() != hueOverrideKey())
            m_paramValues[it.key()] = it.value();
    if (restart
        && (m_paramValues.value(EffectRuns::runsKey(), -1.0) != runsWas
            || (m_oneShotDone && !cyc.isEmpty() && m_paramValues.value(cyc, 0.0) != cycleWas)))
        restartRun();
    /* An effect idling for input (canIdle()) plays the change now: Floor
       Lights to Off left a follow spot's last frame on the floor until the
       pad was touched. */
    wake();
}

void EffectInstance::startFadeOut(uint ms)
{
    m_splitRelease = false;
    m_letGoOn.clear();
    m_letGoMs = 0;
    m_waitEndMs = -1;
    m_upKeys.clear();
    if (m_depthFade)
    {
        // From where it is (part way in, if it was still coming up).
        m_depthFrom = depth();
        m_depthTo = 0.0f;
        m_depthStartMs = depthClockMs();
        m_depthMs = qMax(1u, ms);
    }
    m_fadingOut = true;
    m_fadeOutMs = qMax(1u, ms);
    m_fadeOutStartMs = nowMs();
}

void EffectInstance::startFadeOut(uint downMs, uint upMs, const QSet<quint64> &upKeys)
{
    if (!m_depthFade || upKeys.isEmpty() || upMs == downMs)
    {
        startFadeOut(upKeys.isEmpty() ? downMs : upMs);
        m_upKeys = upKeys;      // one ramp for all; depthOfShare() tells them apart
        return;
    }
    // Both from where it is now, each on its own time.
    startFadeOut(downMs);
    m_splitRelease = true;
    m_upKeys = upKeys;
    m_depthUpMs = qMax(1u, upMs);
}

void EffectInstance::letGoOn(const QHash<quint64, PaletteFade> &fades)
{
    if (!m_depthFade || !m_fadingOut || fades.isEmpty())
        return;
    if (!m_splitRelease)
        m_depthUpMs = m_depthMs;            // the rest, all on the one ramp
    m_splitRelease = true;
    m_letGoOn = fades;
    m_letGoMs = 0;
    for (const PaletteFade &f : fades)
        m_letGoMs = qMax(m_letGoMs, uint(qMax(0, f.fadeInMs)) + f.delayMs);
}

float EffectInstance::depthFor(quint32 fixtureId, quint32 channel) const
{
    if (m_splitRelease && !m_letGoOn.isEmpty())
    {
        const auto own = m_letGoOn.constFind(upKey(fixtureId, channel));
        if (own != m_letGoOn.constEnd())
        {
            const qint64 el = depthClockMs() - m_depthStartMs - qint64(own->delayMs);
            if (el < 0)
                return m_depthFrom;
            if (own->fadeInMs <= 0 || el >= own->fadeInMs)
                return 0.0f;
            return m_depthFrom * (1.0f - float(FadeShape::at(own->shape, qreal(el) / qreal(own->fadeInMs))));
        }
    }
    if (m_splitRelease && m_upKeys.contains(upKey(fixtureId, channel)))
        return upDepth();
    return depth();
}

float EffectInstance::depthOfShare(const DmxWrite &w) const
{
    if (!m_depthFade)
        return 1.0f;
    float from = 1.0f;
    const auto was = m_before.constFind(w.fixtureId);
    if (w.base > 0 && was != m_before.constEnd() && int(w.channel) < was->size())
        from = qBound(0.0f, 1.0f - float(uchar(was->at(int(w.channel)))) / float(w.base), 1.0f);
    if (!m_fadingOut)
        return from + (1.0f - from) * depth();
    const float held = from + (1.0f - from) * m_depthFrom;
    if (!m_upKeys.contains(upKey(w.fixtureId, w.channel)))
        return held;
    return m_depthFrom > 0.0f ? held * depthFor(w.fixtureId, w.channel) / m_depthFrom : 0.0f;
}

bool EffectInstance::fadeOutDone() const
{
    if (!m_fadingOut)
        return false;
    if (m_depthFade)
        return depthClockMs() - m_depthStartMs
               >= qint64(m_splitRelease ? qMax(qMax(m_depthMs, m_depthUpMs), m_letGoMs) : m_depthMs);
    return (nowMs() - m_fadeOutStartMs) >= qint64(m_fadeOutMs);
}

void EffectInstance::fadeDepthIn(uint ms, qint64 alreadyMs, bool fromZero, uint waitMs)
{
    m_depthFrom = fromZero || !m_depthFade ? 0.0f : depth();
    m_splitRelease = false;
    m_upKeys.clear();
    m_depthFade = true;
    m_depthTo = 1.0f;
    m_depthMs = ms;
    m_depthStartMs = depthClockMs() - qMax<qint64>(0, alreadyMs) + waitMs;
    m_waitEndMs = -1;
    if (waitMs > 0)
    {
        // At once, when the wait is over.
        m_depthMs = qMax(1u, ms);
        if (depthClockMs() < m_depthStartMs)
            m_waitEndMs = m_depthStartMs;
    }
    else if (ms == 0)
        m_depthFrom = 1.0f;
}

float EffectInstance::rampDepth(uint ms) const
{
    // Off the stage (the Blind view) it plays as if its cue were up.
    if (!m_depthFade || m_offStageMs >= 0)
        return 1.0f;
    if (ms == 0)
        return m_depthTo;
    const qint64 el = depthClockMs() - m_depthStartMs;
    if (el <= 0)
        return m_depthFrom;
    if (el >= qint64(ms))
        return m_depthTo;
    return m_depthFrom + (m_depthTo - m_depthFrom) * float(FadeShape::at(m_depthShape, qreal(el) / qreal(ms)));
}

float EffectInstance::depth() const
{
    return rampDepth(m_depthMs);
}

float EffectInstance::upDepth() const
{
    return rampDepth(m_depthUpMs);
}

bool EffectInstance::finishesEarlyGo() const
{
    const QLCPalette *pal = m_doc->palette(m_effectPaletteId);
    return pal != nullptr && !m_script.isOneShot() && !m_script.cycleParam().isEmpty()
           && pal->finishesEarlyGo(!endsByRuns());
}

bool EffectInstance::hasTail() const
{
    /* The scenes of one GO start one after another: the second one's start
       is the same GO, not an early one. */
    static constexpr qint64 kSameGoMs = 250;
    // One that points its heads never outlives its cue: they go to the next
    // cue's position, on its fade.
    return !m_oneShotDone && !m_fadingOut && m_lastIntentDeg.isEmpty()
           && nowMs() >= kSameGoMs && finishesEarlyGo();
}

void EffectInstance::setLeaving(quint32 sceneId, bool sure)
{
    const bool was = isTail();
    m_leaving.insert(sceneId, sure ? -1 : nowMs());
    if (was || !isTail())
        return;
    // From this frame on, not the next tick's: the cue's fade has begun.
    QMutexLocker locker(&m_mutex);
    holdLookUnderTail(m_lastResults);
}

void EffectInstance::takeDepthFrom(const EffectInstance *other)
{
    if (!other->m_depthFade)
        return;
    const qint64 left = qint64(other->m_depthMs) - (other->depthClockMs() - other->m_depthStartMs);
    fadeDepthIn(uint(qMax<qint64>(0, left)), 0, false);
    if (left > 0)
        m_depthFrom = other->depth();
}

void EffectInstance::pruneResults()
{
    const QList<quint32> ids = lookFixtureIds();
    const QSet<quint32> mine(ids.constBegin(), ids.constEnd());
    QMutexLocker locker(&m_mutex);
    m_lastResults.erase(std::remove_if(m_lastResults.begin(), m_lastResults.end(), [&mine](const DmxWrite &w) {
        return !mine.contains(w.fixtureId);
    }), m_lastResults.end());
}

bool EffectInstance::playLoopOut(QJSValue &inputs)
{
    bool ok = false;
    const double rate = isTail() && !m_script.cycleParam().isEmpty() ? paramValue(m_script.cycleParam(), &ok) : 0.0;
    if (!ok || rate <= 0.0)
    {
        m_tailCycle = -1.0;
        return false;
    }
    /* A looping head is at _time x rate + its phase, in cycles: the wave
       leaves the head with the largest phase and gets to the others later.
       The last one to have left it is cycle @last; each head plays to the
       end of that one and stays there. */
    const double now = m_tickTime * rate;
    const bool byHead = m_cellPhaseMax > 0.0 && m_script.takesHostSpread()
                        && spreadSettings(m_doc->palette(m_effectPaletteId)).isActive();
    if (m_tailCycle < 0.0)
    {
        m_tailCycle = std::ceil(now + (byHead ? m_cellPhaseMax : 0.0));
        m_cycleDone = false;
    }
    /* Just short of the end: a cycle's end is the next one's start, which
       for a falling saw is its top. */
    const double stop = m_tailCycle - 1e-6;
    if (!byHead)
    {
        if (now >= stop)
            inputs.setProperty("_time", stop / rate);
        m_cycleDone = now >= stop;
        return true;
    }
    m_cellStage.fill(CellPlaying, m_cellPhase.size());
    m_cycleDone = true;
    for (int i = 0; i < m_cellObjects.size() && i < m_cellPhase.size(); ++i)
    {
        const double at = now + m_cellPhase.at(i);
        if (at >= stop)
            m_cellStage[i] = CellEnded;
        else
            m_cycleDone = false;
        if (!m_cellObjects.at(i).isUndefined())
            m_cellObjects[i].setProperty("phase", qMin(at, stop) - now);
    }
    return true;
}

EffectRuns::Settings EffectInstance::runSettings() const
{
    EffectRuns::Settings runs = EffectRuns::resolve(m_paramValues, m_script.isOneShot(), m_scriptRelease);
    if (m_script.flies() && Flight::stays(m_paramValues))
        runs.runs = 0;
    return runs;
}

void EffectInstance::sceneStarted()
{
    // A ball that stays where it landed never ends, but is thrown again.
    if (m_script.flies() || !runSettings().loops())
        restartRun();
}

bool EffectInstance::endsByRuns() const
{
    return !runSettings().loops();
}

void EffectInstance::startFinished()
{
    const EffectRuns::Settings runs = runSettings();
    const bool byScript = runs.runs == 1 && !runs.release && runs.lengthMs <= 0 && m_script.endsWhenDone();
    m_startsFinished = !runs.loops() && !byScript;
    if (m_script.flies() && runs.loops())
        m_aheadMs = qint64(flightSettings().landS() * 1000.0) + 1000;     // there already
}

int EffectInstance::loopCycleMs() const
{
    if (endsByRuns() || m_script.cycleParam().isEmpty())
        return 0;
    bool ok = false;
    const double rate = paramValue(m_script.cycleParam(), &ok);
    // A minute at most: a wave slowed to nothing must not hold a hit up.
    return ok && rate > 0.0 ? int(qMin(1000.0 / rate, 60000.0)) : 0;
}

void EffectInstance::restartRun()
{
    if (m_fadingOut)
        return;     // its release fade runs on m_elapsed
    m_elapsed.restart();
    m_startsFinished = false;
    m_aheadMs = 0;
    m_ownMs = 0;
    m_ownLastMs = 0;
    m_oneShotDone = false;
    m_runIndex = 0;
    m_cycleStart = -1.0;
    m_cycleDone = false;
    m_stepsPlayed = 0.0;
    m_stepClock = 0;
    m_stepsDone = false;
    m_flightRun = -1;
    m_followingRun = -1;
    m_clockAssignment = -2;   // the beat count starts again too
    if (m_script.isOneShot())
        m_state = m_script.newState();
}

void EffectInstance::setOverride(const QString &name, double value)
{
    m_overrides.insert(name, value);
    if (name != spreadOverrideKey() && name != hueOverrideKey())
        m_paramValues[name] = value;
    wake();
}

bool EffectInstance::canIdle() const
{
    if (m_script.dataChannelKeys().isEmpty())
        return false;
    return !m_script.wantsFloorFollow() || FloorFollow::fromParams(m_paramValues).mode == FloorFollow::Off;
}

void EffectInstance::wake()
{
    QMutexLocker locker(&m_mutex);
    m_lastFrameEmpty = false;
}

void EffectInstance::clearOverride(const QString &name)
{
    if (m_overrides.remove(name) == 0)
        return;
    if (name == spreadOverrideKey() || name == hueOverrideKey())
        return;
    const QLCPalette *pal = m_doc->palette(m_effectPaletteId);
    if (pal != nullptr && pal->effectParamValues().contains(name))
    {
        m_paramValues[name] = pal->effectParamValues().value(name);
        return;
    }
    for (const EffectScript::ParamDef &d : m_script.paramDefs())
        if (d.name == name)
        {
            m_paramValues[name] = d.defaultValue;
            return;
        }
    // Not the look's nor the script's (the follow spot's live size): gone.
    m_paramValues.remove(name);
}

void EffectInstance::clearOverrides()
{
    const QStringList names = m_overrides.keys();
    for (const QString &n : names)
        clearOverride(n);
}

double EffectInstance::paramValue(const QString &name, bool *ok) const
{
    if (ok != nullptr)
        *ok = true;
    auto over = m_overrides.constFind(name);
    if (over != m_overrides.constEnd())
        return over.value();
    if (name == spreadOverrideKey())
        return spreadSettings(m_doc->palette(m_effectPaletteId)).amount;
    if (name == hueOverrideKey())
    {
        QList<QColor> colours;
        double dimmer = 1.0;
        lookColours(colours, dimmer);
        return colours.isEmpty() ? 0.0 : qMax(0.0, colours.first().hsvHueF());
    }
    auto it = m_paramValues.constFind(name);
    if (it != m_paramValues.constEnd())
        return it.value();
    if (ok != nullptr)
        *ok = false;
    return 0.0;
}

SpreadLayer::Settings EffectInstance::spreadSettings(const QLCPalette *pal) const
{
    SpreadLayer::Settings s = pal != nullptr ? SpreadLayer::fromParams(pal->effectParamValues())
                                             : SpreadLayer::Settings();
    if (!m_overrides.isEmpty())
    {
        auto it = m_overrides.constFind(spreadOverrideKey());
        if (it != m_overrides.constEnd())
            s.amount = it.value();
    }
    return s;
}

void EffectInstance::setDataChannels(const QHash<QString, QVariantMap> &channels)
{
    m_dataChannels = channels;
}

void EffectInstance::runTick()
{
    // Every bail-out below must CLEAR m_lastResults, not just return: writeDMX()
    // re-applies dmxWrites() into an Override-priority fader on every tick, so a
    // stale non-empty result set would pin this effect's final frame onto the
    // output forever, with no way for the scene to reclaim those channels.
    if (!m_script.isValid())
    {
        clearResults();
        return;
    }

    // What this tick plays, for the runner to tell a starting scene.
    m_tickedScenes = sceneIds();

    // Its look's wait is over: a run that ends begins now, not while it was
    // out of sight.
    if (m_waitEndMs >= 0 && depthClockMs() >= m_waitEndMs)
    {
        m_waitEndMs = -1;
        if (!m_startsFinished)
            sceneStarted();
    }

    /* Where its target stands is what the stage has, flights and all. This
       is the main thread, whose targets are read as the PLOT shows them: a
       blocking picked there, or a GO it has not caught up with, moved the
       place an effect starts from. */
    std::optional<BlockingScope> onStage;
    if (m_offStageMs < 0)
        onStage.emplace(m_doc->monitorProperties()->liveBlocking(), BlockingScope::AsItPlays);

    // A finished one-shot is frozen: "hold" keeps the last frame already in
    // m_lastResults, "release" left it cleared. Either way, skip the whole tick.
    if (m_oneShotDone)
        return;

    // Collect the fixture ids the scene targets, filtered by the script's
    // declared fixtureTypes (e.g. ["rgb"] excludes movers, ["moving"] excludes
    // wash fixtures).  If the script declares no types, all scene fixtures are used.
    // Actuation envelope: scale intensity/colour output by the host scene's
    // fade-in ramp so the effect fires *with* the scene (ramps up as the scene
    // fades in, then holds) instead of blasting at full independent of it.
    // While releasing (the look stopped with a Fade Out time) the scene is no
    // longer running, so drive the envelope down linearly instead.
    // A depth fade (the Show Tree's effect fades) carries it in and out
    // instead: the envelope stays full, the runner writes it at its depth.
    if (m_depthFade)
        m_envelope = 1.0f;
    /* A ball of light starts at once: over a 2 s fade in, a throw of 1.1 s
       would land half lit. Its own fade in, set, is its depth's. */
    else if (m_script.flies() && !m_fadingOut)
        m_envelope = 1.0f;
    else if (m_fadingOut)
    {
        const qint64 el = nowMs() - m_fadeOutStartMs;
        m_envelope = qBound(0.0f, 1.0f - float(el) / float(m_fadeOutMs), 1.0f);
    }
    else
        // (Its scene gone and the wave finishing: up, as it was.)
        m_envelope = m_offStageMs >= 0 || m_leaving.contains(m_sceneId) ? 1.0f : sceneEnvelope();

    /* The scene's transitions: each cell's own envelope (envelopeFor()). The
       places are worked out once, the first time they are needed. */
    m_transitionIn = SceneTransition();
    m_transitionOut = SceneTransition();
    m_sceneRunning = false;
    if (Scene *sc = qobject_cast<Scene *>(m_doc->function(m_sceneId)))
    {
        m_transitionIn = sc->transitionIn();
        m_transitionOut = sc->transitionOut();
        m_sceneRunning = sc->isRunning() && m_offStageMs < 0;
        m_sceneElapsed = sc->elapsed();
        if (m_isFollowSpot)
            syncFollowBeam(sc);
        if (m_transitionIn.isActive() && !m_transitionMapInBuilt)
        {
            m_transitionMapIn = TransitionMap(m_doc, sc->transitionFixtures(), m_transitionIn.shape);
            m_transitionMapInBuilt = true;
        }
        if (m_fadingOut && m_transitionOut.isActive() && !m_transitionMapOutBuilt)
        {
            m_transitionMapOut = TransitionMap(m_doc, sc->transitionFixtures(), m_transitionOut.shape);
            m_transitionMapOutBuilt = true;
        }
    }

    // WLED fixtures in a WLED look run the effect themselves: theirs is a
    // handful of settings, not a frame.
    QList<DmxWrite> device = wledDeviceWrites();

    int gridCols = 1, gridRows = 1;
    QList<EffectCell> cells = effectiveCells(gridCols, gridRows);
    if (cells.isEmpty())
    {
        if (device.isEmpty())
            clearResults();
        else
        {
            /* Only devices: they run it, but how many times is still the
               look's (EffectRuns). Their run ends on the same clock the
               port's does -- runs × one run's length. */
            const EffectRuns::Settings runs = runSettings();
            if (!runs.loops())
            {
                m_runLenMs = resolvedDurationMs();
                if (m_startsFinished || m_runLenMs <= 0 || nowMs() >= qint64(m_runLenMs) * runs.runs)
                {
                    m_oneShotDone = true;
                    endDeviceRun(device, runs.release);
                }
            }
            QMutexLocker locker(&m_mutex);
            m_lastResults = device;
            m_lastFrameEmpty = false;
        }
        return;
    }

    // The look's Dimmer now; its base per-channel values when something
    // reads them, so an intensity flicker can modulate *around* the
    // Dimmer/Colour looks instead of overriding them.
    prepareSceneBase();

    /* How it runs (EffectRuns): a one-shot script that loops or repeats
       starts each run afresh, as it did the first. Only a run that ends
       needs its length (a plain loop never looks it up). */
    const EffectRuns::Settings runs = runSettings();
    /* A wave (its script names a cycleParam) that runs Once or N times
       plays whole cycles at its rate: it ends where the wave ends (a
       Breathe on its floor), not where a time cut it off. The run's Length
       is then the cycle's (1 / rate), not the cue's. */
    m_cycleEnd = -1.0;
    if (!runs.loops() && !m_script.isOneShot() && !m_script.cycleParam().isEmpty())
    {
        bool ok = false;
        const double rate = paramValue(m_script.cycleParam(), &ok);
        if (ok && rate > 0.0)
        {
            m_cycleRuns = runs.runs;
            /* Its cue gone: the cycles its first head has begun are played
               out on every head, and the rest are dropped. */
            if (!isTail())
                m_tailRuns = 0;
            else if (m_tailRuns == 0)
            {
                const double begun = m_delayCycles >= 0.0 ? m_delayCycles
                                     : m_cycleStart >= 0.0 ? (m_tickTime - m_cycleStart) * rate : 0.0;
                m_tailRuns = qBound(1, int(std::ceil(begun)), runs.runs);
            }
            if (m_tailRuns > 0)
                m_cycleRuns = qMin(m_cycleRuns, m_tailRuns);
            m_cycleEnd = m_cycleRuns / rate;
            m_cycleRate = rate;
        }
    }
    /* One that plays in steps (runSteps: a zip, a flash) plays that many of
       them, unless its Length is set. Left to the cue's time, or the 2 s
       that stand in for it, a Once at 2 zips a second zipped four times. */
    m_stepRuns = !runs.loops() && !m_script.isOneShot() && runs.lengthMs <= 0 && stepRate(false) > 0.0
                 ? runs.runs : 0;
    m_runLenMs = m_cycleEnd >= 0.0 || m_stepRuns > 0 || (m_script.flies() && Flight::stays(m_paramValues)) ? 0
               : (!runs.loops() || m_script.isOneShot()) ? resolvedDurationMs() : 0;
    if (m_startsFinished && m_aheadMs == 0 && m_runLenMs > 0)
        m_aheadMs = qint64(m_runLenMs) * runs.runs;
    if (m_script.isOneShot() && runs.runs != 1 && m_runLenMs > 0)
    {
        qint64 run = nowMs() / m_runLenMs;
        if (runs.runs > 0)
            run = qMin<qint64>(run, runs.runs - 1);
        if (run != m_runIndex)
        {
            m_runIndex = int(run);
            m_state = m_script.newState();
        }
    }

    QJSValue fixtures = buildFixturesArray(cells, gridCols, gridRows);
    QJSValue inputs   = buildInputsObject();
    if (m_script.wantsCaught())
        addCaught(inputs, cells);
    else if (m_script.flies())
        addFlight(inputs, cells);
    /* Whole cycles with the host's spread: each head waits at the floor,
       then plays its cycles floor to floor and holds there (phaseFull =
       _time × rate + phase is then the run's start plus the head's own
       cycles so far). The order is Loop's: looping, the head with the
       largest phase leads, so here it starts first and each other head
       waits the phase it is behind it (max - its own). Only while such a
       run plays. */
    m_cellStage.clear();
    const bool loopOut = runs.loops() && playLoopOut(inputs);
    if (m_delayCycles >= 0.0)
    {
        const double c = m_delayCycles;
        m_cellStage.fill(CellPlaying, m_cellPhase.size());
        for (int i = 0; i < m_cellObjects.size() && i < m_cellPhase.size(); ++i)
        {
            const double at = c - (m_cellPhaseMax - m_cellPhase.at(i));
            m_cellStage[i] = at <= 0.0 ? CellWaiting : at >= m_cycleRuns ? CellEnded : CellPlaying;
            if (!m_cellObjects.at(i).isUndefined())
            {
                m_cellObjects[i].setProperty("phase", qBound(0.0, at, double(m_cycleRuns)) - c);
                m_cellObjects[i].setProperty("ended", at >= m_cycleRuns - 1e-6);
            }
        }
        m_phaseDelayed = true;
    }
    else if (loopOut)
        m_phaseDelayed = true;
    else if (m_phaseDelayed)
    {
        for (int i = 0; i < m_cellObjects.size() && i < m_cellPhase.size(); ++i)
            if (!m_cellObjects.at(i).isUndefined())
            {
                m_cellObjects[i].setProperty("phase", m_cellPhase.at(i));
                m_cellObjects[i].setProperty("ended", false);
            }
        m_phaseDelayed = false;
    }
    QJSValue palettes = buildPalettesObject();
    QJSValue params   = buildParamsObject();
    QJSValue data     = buildDataChannelsObject();

    /* This host reads answers as numbers too (EFFECTSCRIPT_API.md "Answers
       as numbers"): a script with a big rig may hand them back that way. */
    QJSValue result = m_script.callTick(fixtures, inputs, palettes, params, m_state, data,
                                        /*packedAnswers=*/m_numberAnswers);
    if (!result.isArray() && !isPackedAnswer(result))
    {
        // The script threw, or returned something that isn't an intent list.
        clearResults();
        return;
    }

    /* An effect that doesn't take the look's colours (a ballyhoo, a gobo
       chase) with a Colour or Dimmer of its own under it: the host applies
       them with its output, on its heads, for as long as it plays -- they are
       that effect's ("only apply to that effect"), not the look's base.
       Put on each answer as it is read (parseIntents()). */
    OwnLook own;
    const bool hasOwn = !QLCPalette::effectUsesLookColours(m_doc->palette(m_effectPaletteId));
    if (hasOwn)
        ownLook(own.colours, own.dimmer);
    const bool applyOwn = hasOwn && (!own.colours.isEmpty() || own.dimmer >= 0.0);

    QList<DmxWrite> writes = parseIntents(result, cells, applyOwn ? &own : nullptr);
    // Laid out over other scenes' fixtures too (one effect across layers):
    // it writes those of the scenes it plays only.
    bool spans = false;
    for (quint32 sid : sceneIds())
        if (Scene *sc = qobject_cast<Scene *>(m_doc->function(sid)))
            spans = spans || !sc->layoutSpan(m_effectPaletteId).isEmpty();
    {
        if (spans)
        {
            const QList<quint32> own = lookFixtureIds();
            const QSet<quint32> mine(own.constBegin(), own.constEnd());
            writes.erase(std::remove_if(writes.begin(), writes.end(), [&mine](const DmxWrite &w) {
                return !mine.contains(w.fixtureId);
            }), writes.end());
        }
    }
    // Where this effect sits in its look: two effects on one channel, the
    // lower in the list wins (EffectScriptRunner::composeWrites()).
    if (Scene *sc = qobject_cast<Scene *>(m_doc->function(m_sceneId)))
    {
        const int layer = sc->runtimePalettes().indexOf(m_effectPaletteId);
        for (DmxWrite &w : writes)
            w.layer = layer;
    }

    // Runs that end (Once, N times; a one-shot script's own default): done
    // when the last run's time is up, or a single-run one-shot script sets
    // state.done (it can finish early). Then "release" stops driving now
    // (fixtures fall back to the base); "hold" keeps this final frame. Either
    // way the frozen flag makes the next tick a no-op (see the top of runTick).
    /* A script that ends when it is done (effect.endsWhenDone: Fire Spread
       once every head burns), run Once to Hold with its Length on auto:
       then, and not at the cue's time. Release still ends on time. */
    if (!runs.loops() && !m_oneShotDone)
    {
        const qint64 el = nowMs();
        const bool byScript = runs.runs == 1 && !runs.release && runs.lengthMs <= 0
                              && m_script.endsWhenDone();
        const bool done = (runs.runs == 1 && (m_script.isOneShot() || byScript))
                          && m_state.property("done").toBool();
        if (m_cycleEnd >= 0.0 ? m_cycleDone
            : m_stepRuns > 0 ? m_stepsDone
            : byScript ? done
            : m_runLenMs <= 0 || el >= qint64(m_runLenMs) * runs.runs || done)
        {
            m_oneShotDone = true;
            const bool letGo = runs.release && !m_endsItsHit;
            if (letGo)
                writes.clear();
            endDeviceRun(device, letGo);
        }
    }

    if (loopOut && m_cycleDone)
        m_oneShotDone = true;       // the loop's last wave is off its last head

    // --- Diagnostic: set QLC_EFFECT_DEBUG=<path> to trace note→column mapping ---
    // Logs only when the held-note set changes (not at 50 Hz). Shows the grid, the
    // held notes, and which grid COLUMNS the script actually lit — the ground
    // truth for "column 0 stays dark".
    static const QByteArray dbgPath = qgetenv("QLC_EFFECT_DEBUG");
    if (!dbgPath.isEmpty())
    {
        const QVariantMap midi = m_dataChannels.value(QStringLiteral("midi"));
        const QVariantList held = midi.value(QStringLiteral("held")).toList();
        QList<int> heldNotes;
        for (int i = 0; i < held.size(); ++i)
            if (held.at(i).toBool()) heldNotes << i;

        static QHash<const EffectInstance*, QString> lastKey;
        QString key;
        for (int n : heldNotes) key += QString::number(n) + ',';
        if (lastKey.value(this) != key)
        {
            lastKey[this] = key;
            // Which columns are lit in the raw script result?
            QSet<int> litCols;
            const int len = qMin(result.property("length").toInt(), cells.size());
            for (int i = 0; i < len; ++i)
            {
                QJSValue o = result.property(i);
                const int r = o.property("r").toInt(), g = o.property("g").toInt(),
                          b = o.property("b").toInt();
                const double dim = o.property("dimmer").toNumber();
                if (r > 0 || g > 0 || b > 0 || dim > 0.001)
                    litCols << cells.at(i).col;
            }
            QList<int> sortedCols(litCols.constBegin(), litCols.constEnd());
            std::sort(sortedCols.begin(), sortedCols.end());
            QString colStr;
            for (int c : sortedCols) colStr += QString::number(c) + ' ';

            // For two reference columns (0 = the "dark" edge, 64 = the "works"
            // edge), report which fixture/DMX the cell maps to and what the effect
            // actually WROTE there — the ground truth for "col 0 emits nothing".
            auto describeCol = [&](int wantCol) -> QString {
                for (int i = 0; i < cells.size(); ++i)
                {
                    if (cells.at(i).col != wantCol) continue;
                    const EffectCell &c = cells.at(i);
                    Fixture *fxi = m_doc->fixture(c.fixtureId);
                    if (!fxi) return QString("col%1=<no fixture %2>").arg(wantCol).arg(c.fixtureId);
                    QList<quint32> hc = fxi->head(c.head).channels();
                    int wr = 0; QString vals;
                    const int base = int(fxi->address());
                    for (const DmxWrite &w : writes)
                        if (w.fixtureId == fxi->id() &&
                            hc.contains(quint32(w.channel)))
                        { wr++; if (vals.size()<40) vals += QString("%1=%2 ").arg(w.channel).arg(w.value); }
                    // Scene BASE (non-effect Colour/Dimmer looks) for this head's
                    // first 3 channels — if this equals the strike colour, HTP
                    // merge hides the strike (same-colour-on-same-colour).
                    QString baseRGB;
                    for (int k = 0; k < qMin(3, hc.size()); ++k)
                        baseRGB += QString::number(sceneBaseValue(fxi->id(), hc.at(k), 0)) + " ";
                    return QString("col%1: fix%2 '%3' uni%4 addr%5 head%6 ch[%7..] writes=%8 {%9} base{%10}")
                        .arg(wantCol).arg(fxi->id()).arg(fxi->name().left(10))
                        .arg(fxi->universe()).arg(base).arg(c.head)
                        .arg(hc.isEmpty()?-1:int(hc.first())).arg(wr).arg(vals.trimmed())
                        .arg(baseRGB.trimmed());
                }
                return QString("col%1=<no cell>").arg(wantCol);
            };

            QFile f(QString::fromLocal8Bit(dbgPath));
            if (f.open(QIODevice::Append | QIODevice::Text))
            {
                QTextStream ts(&f);
                ts << "grid=" << gridCols << "x" << gridRows
                   << " cells=" << cells.size()
                   << " lo=" << int(m_paramValues.value("noteLow", -1))
                   << " hi=" << int(m_paramValues.value("noteHigh", -1))
                   << " axis=" << int(m_paramValues.value("axis", -1))
                   << " src=" << int(m_paramValues.value("midiSource", -1))
                   << " totalWrites=" << writes.size()
                   << " | held=[";
                for (int n : heldNotes) ts << n << ' ';
                ts << "] litCols=[" << colStr << "]\n";
                if (!heldNotes.isEmpty())
                    ts << "    " << describeCol(0) << "\n    " << describeCol(64) << "\n";
                f.close();
            }
        }
    }

    // Frame is "empty" (drives nothing) if every write is 0 — a note effect with
    // no held notes and no live ripples. The runner uses this to skip the next
    // tick until fresh input arrives (wait-for-input instead of polling at 50 Hz).
    writes += device;
    bool empty = true;
    for (const DmxWrite &w : writes)
        if (w.value != 0) { empty = false; break; }

    QMutexLocker locker(&m_mutex);
    m_lastResults = writes;
    m_lastFrameEmpty = empty;
}

void EffectInstance::clearResults()
{
    QMutexLocker locker(&m_mutex);
    m_lastResults.clear();
    m_lastFrameEmpty = true;
}

void EffectInstance::collectGarbage()
{
    if (m_script.isValid() && m_script.engine() != nullptr)
        m_script.engine()->collectGarbage();
}

QList<EffectInstance::DmxWrite> EffectInstance::dmxWrites() const
{
    QMutexLocker locker(&m_mutex);
    return m_lastResults;
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

/* The look's master Dimmer (0..1, 1 with no Dimmer look), as the scene
   paints it: the last Dimmer palette of its own, not one scoped to an
   effect after it. A few palette reads -- not the per-channel values. */
static float lookDimmerOfScene(Doc *doc, const Scene *scene)
{
    float dim = 1.0f;
    const QList<quint32> ordered = scene->runtimePalettes();
    for (quint32 pid : ordered)
    {
        QLCPalette *p = doc->palette(pid);
        if (p == nullptr || p->type() != QLCPalette::Dimmer)
            continue;
        if (QLCPalette::isEffectScoped(doc, ordered, pid))
            continue;
        dim = qBound(0.0f, float(p->value().toDouble() / 255.0), 1.0f);
    }
    return dim;
}

void EffectInstance::prepareSceneBase()
{
    /* The values themselves wait until something reads them: an effect
       that only sets colours never does, and over 96 pixel bars working
       out every head's base was milliseconds a tick. */
    /* Last tick's, while nothing they are worked out from has changed:
       on a lit show they were a tenth of the effect's tick, the same every
       time. */
    const quint32 revision = QLCPalette::lookRevision();
    const QVector<quint32> key = sceneBaseKey();
    bool keep = m_sceneBaseBuilt
                && revision == m_sceneBaseRevision && key == m_sceneBaseKey
                && ++m_sceneBaseAge < kSceneBaseMaxAge;
    /* An Aim in the look: kept while where it points comes out the same,
       to the value (a still target: every tick; a moving one: none). */
    if (keep && !m_sceneBaseAims.isEmpty())
    {
        const QVector<QList<SceneValue>> aims = sceneBaseAims();
        keep = aims.size() == m_sceneBaseAims.size();
        for (int a = 0; keep && a < aims.size(); ++a)
        {
            const QList<SceneValue> &now = aims.at(a), &was = m_sceneBaseAims.at(a);
            keep = now.size() == was.size();
            for (int v = 0; keep && v < now.size(); ++v)
                keep = now.at(v).fxi == was.at(v).fxi && now.at(v).channel == was.at(v).channel
                       && now.at(v).value == was.at(v).value;
        }
    }
    if (!keep)
    {
        m_sceneBaseBuilt = false;
        m_sceneBaseValues.clear();
        // Read before they are worked out: a change during it shows next tick.
        m_sceneBaseRevision = revision;
        m_sceneBaseKey = key;
        m_sceneBaseAge = 0;
    }
    m_sceneBaseArmed = true;
    m_lookDimmer = 1.0f;
    m_lookDimmerOf.clear();
    /* Every scene it plays, the one it is bound to last: each fixture with
       its own scene's Dimmer. */
    for (int i = m_alsoScenes.size() - 1; i >= 0; --i)
    {
        Scene *scene = qobject_cast<Scene*>(m_doc->function(m_alsoScenes.at(i)));
        if (scene == nullptr)
            continue;
        m_lookDimmer = lookDimmerOfScene(m_doc, scene);
        for (quint32 fid : scene->writtenFixtures(m_effectPaletteId))
            m_lookDimmerOf.insert(fid, m_lookDimmer);
        m_lookDimmer = 1.0f;
    }
    Scene *scene = qobject_cast<Scene*>(m_doc->function(m_sceneId));
    if (scene == nullptr)
        return;
    m_lookDimmer = lookDimmerOfScene(m_doc, scene);
    if (!m_lookDimmerOf.isEmpty())
        for (quint32 fid : scene->writtenFixtures(m_effectPaletteId))
            m_lookDimmerOf.insert(fid, m_lookDimmer);
    /* A light whose level a child (or a lower layer) sets: that one's
       Dimmer scales the effect's colour there, not this look's. A child
       with only a Colour leaves this look's Dimmer on it. */
    QList<const Scene *> played;
    for (quint32 sid : m_alsoScenes)
        if (const Scene *also = qobject_cast<const Scene*>(m_doc->function(sid)))
            played << also;
    played << scene;
    for (const Scene *own : std::as_const(played))
    {
        const QHash<quint32, QList<quint32> > bases = own->baseScenes();
        for (auto it = bases.constBegin(); it != bases.constEnd(); ++it)
            if (const Scene *other = baseSceneFor(own, it.key(), QLCPalette::Dimmer))
            {
                if (m_lookDimmerOf.isEmpty())
                    for (quint32 fid : scene->writtenFixtures(m_effectPaletteId))
                        m_lookDimmerOf.insert(fid, m_lookDimmer);
                m_lookDimmerOf.insert(it.key(), lookDimmerOfScene(m_doc, other));
            }
    }
}

QVector<quint32> EffectInstance::sceneBaseKey() const
{
    QVector<quint32> key;
    auto add = [this, &key](quint32 sid) {
        key << sid;
        if (Scene *scene = qobject_cast<Scene*>(m_doc->function(sid)))
            key << scene->runtimePalettes();
        key << QLCPalette::invalidId();
    };
    for (int i = m_alsoScenes.size() - 1; i >= 0; --i)
        add(m_alsoScenes.at(i));
    add(m_sceneId);
    return key;
}

bool EffectInstance::pointsSomewhere(const QLCPalette *p)
{
    return p->type() == QLCPalette::Aim || p->type() == QLCPalette::Formation;
}

QList<SceneValue> EffectInstance::paletteBase(Scene *scene, QLCPalette *p, const QList<quint32> &groups,
                                              const QList<quint32> &fixtures,
                                              const QList<quint32> &orderedPalettes) const
{
    const int cOff = QLCPalette::colorSetOffset(m_doc, orderedPalettes, p->id());
    QList<SceneValue> values = p->valuesFromFixtureGroups(m_doc, groups, scene, cOff);
    values += p->valuesFromFixtures(m_doc, fixtures, scene, cOff);
    return values;
}

QVector<QList<SceneValue>> EffectInstance::sceneBaseAims() const
{
    QVector<QList<SceneValue>> aims;
    auto add = [this, &aims](quint32 sid) {
        Scene *scene = qobject_cast<Scene*>(m_doc->function(sid));
        if (scene == nullptr)
            return;
        const QList<quint32> ordered = scene->runtimePalettes();
        QList<quint32> groups, fixtures;
        bool read = false;
        for (quint32 pid : ordered)
        {
            QLCPalette *p = m_doc->palette(pid);
            if (p == nullptr || !pointsSomewhere(p) || QLCPalette::isEffectScoped(m_doc, ordered, pid))
                continue;
            if (!read)
            {
                groups = scene->fixtureGroups();
                fixtures = scene->fixtures();
                read = true;
            }
            aims << paletteBase(scene, p, groups, fixtures, ordered);
        }
    };
    for (int i = m_alsoScenes.size() - 1; i >= 0; --i)
        add(m_alsoScenes.at(i));
    add(m_sceneId);
    return aims;
}

void EffectInstance::buildSceneBaseValues() const
{
    m_sceneBaseBuilt = true;
    m_sceneBaseAims.clear();
    m_sceneBaseValues.clear();
    m_sceneBaseValues.reserve(m_sceneBaseHint);
    // Every scene it plays, the one it is bound to last.
    for (int i = m_alsoScenes.size() - 1; i >= 0; --i)
        if (Scene *scene = qobject_cast<Scene*>(m_doc->function(m_alsoScenes.at(i))))
            addSceneBaseValues(scene);
    if (Scene *scene = qobject_cast<Scene*>(m_doc->function(m_sceneId)))
        addSceneBaseValues(scene);
    m_sceneBaseHint = qMax(m_sceneBaseHint, int(m_sceneBaseValues.size()));
}

/* The scene of @p scene's cue that lights @p fid with a @p type look where
   @p scene's looks leave it out (Scene::addBaseScene): the last that is
   running and still writes it so. Null: none (the scene's own then). Per
   type: one layer may give a light its Dimmer and another its Colour. */
Scene *EffectInstance::baseSceneFor(const Scene *scene, quint32 fid, int type) const
{
    const QList<quint32> ids = scene->baseScenes(fid);
    for (int i = ids.size() - 1; i >= 0; --i)
    {
        Scene *other = qobject_cast<Scene*>(m_doc->function(ids.at(i)));
        if (other == nullptr || !other->isRunning())
            continue;
        const QList<quint32> ordered = other->runtimePalettes();
        for (quint32 pid : ordered)
        {
            const QLCPalette *p = m_doc->palette(pid);
            if (p != nullptr && p->type() == type && !QLCPalette::isEffectScoped(m_doc, ordered, pid)
                && other->writtenFixtures(pid).contains(fid))
                return other;
        }
    }
    return nullptr;
}

void EffectInstance::addSceneBaseValues(Scene *scene) const
{
    QHash<quint64, uchar> mine;
    collectSceneBase(scene, mine);
    /* A light its looks leave out for a child (or a lower layer) takes the
       base that one gives it: its own level, which the effect then scales
       (owner 2026-12-18). */
    const QHash<quint32, QList<quint32> > bases = scene->baseScenes();
    for (auto it = bases.constBegin(); it != bases.constEnd(); ++it)
    {
        // Its colour's scene first, then its level's over it.
        Scene *colour = baseSceneFor(scene, it.key(), QLCPalette::Color);
        Scene *level = baseSceneFor(scene, it.key(), QLCPalette::Dimmer);
        for (Scene *other : { colour, level })
        {
            if (other == nullptr)
                continue;
            QHash<quint64, uchar> theirs;
            collectSceneBase(other, theirs);
            for (auto t = theirs.constBegin(); t != theirs.constEnd(); ++t)
                if (quint32(t.key() >> 32) == it.key())
                    mine.insert(t.key(), t.value());
        }
    }
    if (m_sceneBaseValues.isEmpty())
        m_sceneBaseValues.swap(mine);
    else
        for (auto it = mine.constBegin(); it != mine.constEnd(); ++it)
            m_sceneBaseValues.insert(it.key(), it.value());
}

void EffectInstance::collectSceneBase(Scene *scene, QHash<quint64, uchar> &mine) const
{
    mine.reserve(m_sceneBaseHint);
    auto key = [](quint32 fid, quint32 ch) -> quint64 {
        return (quint64(fid) << 32) | ch;
    };

    // Baked scene values first.
    for (const SceneValue &sv : scene->values())
        mine[key(sv.fxi, sv.channel)] = sv.value;

    // Non-effect looks (Colour/Dimmer/…) override baked values (palette-paramount,
    // matching Scene::write). Effect palettes are skipped — that's us.
    const QList<quint32> groups = scene->fixtureGroups();
    const QList<quint32> fixtures = scene->fixtures();
    const QList<quint32> orderedPalettes = scene->runtimePalettes();
    for (quint32 pid : orderedPalettes)
    {
        QLCPalette *p = m_doc->palette(pid);
        if (p == nullptr || p->type() == QLCPalette::Effect)
            continue;
        // Colours placed AFTER an effect are the effect's own palette, not a
        // static base — the scene doesn't paint them, so they must not count as
        // this effect's base either (else the base would still wash it out).
        if (QLCPalette::isEffectScoped(m_doc, orderedPalettes, pid))
            continue;
        // (The look's master Dimmer for host-side colour scaling is read in
        //  prepareSceneBase(), which runs whether these values are needed.)
        const QList<SceneValue> values = paletteBase(scene, p, groups, fixtures, orderedPalettes);
        /* Where an Aim points follows its target and the rig: kept with the
           rest only while it comes out the same (prepareSceneBase()). */
        if (pointsSomewhere(p))
            m_sceneBaseAims << values;
        for (const SceneValue &sv : values)
            mine[key(sv.fxi, sv.channel)] = sv.value;
    }
    // As the scene paints them: a fixture with no dimmer has the look's
    // Dimmer in its colour.
    const int lookDim = QLCPalette::lookDimmerValue(m_doc, orderedPalettes);
    if (lookDim >= 0)
        for (auto it = mine.begin(); it != mine.end(); ++it)
            it.value() = QLCPalette::dimScaleWithoutDimmer(m_doc->fixture(quint32(it.key() >> 32)),
                                                           quint32(it.key() & 0xFFFFFFFF), it.value(), lookDim);
}

uchar EffectInstance::sceneBaseValue(quint32 fid, quint32 channel, uchar dflt) const
{
    ensureSceneBaseValues();
    return m_sceneBaseValues.value((quint64(fid) << 32) | channel, dflt);
}

bool EffectInstance::hasSceneBaseValue(quint32 fid, quint32 channel) const
{
    if (channel == QLCChannel::invalid())
        return false;
    ensureSceneBaseValues();
    return m_sceneBaseValues.contains((quint64(fid) << 32) | channel);
}

float EffectInstance::sceneEnvelope() const
{
    Function *f = m_doc->function(m_sceneId);
    if (f == nullptr || !f->isRunning())
        return 0.0f;

    const uint fadeIn = f->fadeInSpeed();
    // No fade-in, or a sentinel speed (default = UINT_MAX, infinite = UINT_MAX-1)
    // → full level immediately. Only a real finite fade-in ramps the envelope.
    if (fadeIn == 0 ||
        fadeIn == Function::defaultSpeed() ||
        fadeIn == Function::infiniteSpeed())
        return 1.0f;

    const quint32 el = f->elapsed();
    if (el >= fadeIn)
        return 1.0f;
    return float(el) / float(fadeIn);
}

double EffectInstance::stepRate(bool onBeat) const
{
    const EffectScript::RunSteps &steps = m_script.runSteps();
    if (!steps.isValid())
        return 0.0;
    bool ok = false;
    if (!onBeat)
    {
        const double rate = paramValue(steps.rate, &ok);
        return ok && rate > 0.0 ? rate : 0.0;
    }
    if (steps.timing.isEmpty() || steps.perBeat.isEmpty() || qRound(paramValue(steps.timing, &ok)) != 0 || !ok)
        return 0.0;
    const double division = paramValue(steps.division, &ok);
    return steps.perBeat.at(ok ? qBound(0, qRound(division), int(steps.perBeat.size()) - 1) : 0);
}

int EffectInstance::resolvedDurationMs() const
{
    // 1. Look override — a positive per-effect duration on the palette wins
    //    (L3 UI sets the reserved "__durationMs" value; persists with the look).
    if (QLCPalette *pal = m_doc->palette(m_effectPaletteId))
    {
        const int ov = int(pal->effectParamValues().value(QStringLiteral("__durationMs"), 0.0));
        // A flight is as long as it is: a length can only make it longer.
        if (m_script.flies())
            return qMax(ov, qCeil(flightSettings().endS() * 1000.0));
        if (ov > 0)
            return ov;
    }

    // 2. Cue / chase timing, per the script's syncTo.
    const int cue = cueTimeMs();
    // 3. Script default.
    return cue > 0 ? cue : m_script.naturalDurationMs();
}

int EffectInstance::cueTimeMs() const
{
    /* A step's length, once found, is kept; not found, it is looked for
       again at most four times a second (it walks every function). */
    if (m_cueLenMs > 0)
        return m_cueLenMs;
    const qint64 now = nowMs();
    if (m_cueLookedMs >= 0 && now - m_cueLookedMs < 250)
        return 0;
    m_cueLookedMs = now;
    Scene *scene = qobject_cast<Scene*>(m_doc->function(m_sceneId));
    if (scene != nullptr)
    {
        auto finite = [](uint s) {
            return s != 0 && s != Function::defaultSpeed() && s != Function::infiniteSpeed();
        };
        int found = 0;
        const QString sync = m_script.syncTo();
        if (sync == QLatin1String("entrance"))
        {
            const uint fi = scene->fadeInSpeed();
            if (finite(fi)) found = int(fi);
        }
        else if (sync == QLatin1String("exit"))
        {
            const uint fo = scene->fadeOutSpeed();
            if (finite(fo)) found = int(fo);
        }
        else // "span" → the driving chase step's duration
        {
            /* The step plays this scene, or a collection with it in (a Show
               Tree cue is a step playing its layers' collection). A step held
               until Go has no length: its fade in is the cue's time then. */
            for (Function *f : m_doc->functions())
            {
                if (f == nullptr || f->type() != Function::ChaserType || !f->isRunning())
                    continue;
                Chaser *ch = qobject_cast<Chaser*>(f);
                if (ch == nullptr)
                    continue;
                const int cur = ch->currentStepIndex();
                ChaserStep *cs = (cur >= 0) ? ch->stepAt(cur) : nullptr;
                if (cs == nullptr)
                    continue;
                bool plays = cs->fid == m_sceneId;
                if (!plays)
                    if (Collection *coll = qobject_cast<Collection *>(m_doc->function(cs->fid)))
                        plays = coll->functions().contains(m_sceneId);
                if (plays)
                {
                    const uint d = ch->currentStepDuration();
                    if (finite(d))
                        found = int(d);
                    else if (finite(cs->fadeIn))
                        found = int(cs->fadeIn);
                    break;
                }
            }
        }
        if (found > 0)
            return m_cueLenMs = found;
    }
    return 0;
}

bool EffectInstance::removeScene(quint32 sceneId)
{
    m_leaving.remove(sceneId);
    if (m_alsoScenes.removeAll(sceneId) > 0)
        return true;
    if (sceneId != m_sceneId)
        return false;
    if (!m_alsoScenes.isEmpty())
        m_sceneId = m_alsoScenes.takeFirst();
    return true;
}

/* Each scene's list, in scene order, without repeats. */
static void appendNew(QList<quint32> &out, QSet<quint32> &seen, const QList<quint32> &more)
{
    for (quint32 id : more)
        if (!seen.contains(id))
        {
            seen.insert(id);
            out << id;
        }
}

QList<quint32> EffectInstance::lookFixtureIds() const
{
    /* The scene's groups' members and its fixtures, less any a lower layer
       sets this effect's kind on itself (Scene::excludedFixtures) -- of
       every scene it plays (addScene()). */
    Scene *scene = qobject_cast<Scene*>(m_doc->function(m_sceneId));
    QList<quint32> out = scene != nullptr ? scene->writtenFixtures(m_effectPaletteId) : QList<quint32>();
    if (m_alsoScenes.isEmpty())
        return out;
    QSet<quint32> seen(out.constBegin(), out.constEnd());
    for (quint32 sid : m_alsoScenes)
        if (Scene *sc = qobject_cast<Scene*>(m_doc->function(sid)))
            appendNew(out, seen, sc->writtenFixtures(m_effectPaletteId));
    return out;
}

QList<quint32> EffectInstance::layoutFixtureIds() const
{
    /* ONE effect across several scenes (a cue-level effect over layers,
       docs/design/SHOW_TREE_DESIGN.md D10): it lays out over all of them,
       and writes those of the scenes it plays (runTick()). Otherwise the
       same as above. */
    Scene *scene = qobject_cast<Scene*>(m_doc->function(m_sceneId));
    QList<quint32> out = scene != nullptr ? scene->layoutFixtures(m_effectPaletteId) : QList<quint32>();
    if (m_alsoScenes.isEmpty())
        return out;
    QSet<quint32> seen(out.constBegin(), out.constEnd());
    for (quint32 sid : m_alsoScenes)
        if (Scene *sc = qobject_cast<Scene*>(m_doc->function(sid)))
            appendNew(out, seen, sc->layoutFixtures(m_effectPaletteId));
    return out;
}

QList<quint32> EffectInstance::effectiveFixtureIds() const
{
    return typeFiltered(lookFixtureIds());
}

QList<quint32> EffectInstance::typeFiltered(QList<quint32> fxIds) const
{
    // A WLED look's WLED fixtures run it themselves (wledDeviceWrites()).
    if (!m_wledEffect.isEmpty())
        fxIds.erase(std::remove_if(fxIds.begin(), fxIds.end(), [this](quint32 fid) {
            return WledFixture::runsEffects(m_doc->fixture(fid));
        }), fxIds.end());

    // An effect drives ONLY the fixtures/groups explicitly assigned to its look.
    // (There used to be a fallback that ran the effect on every fixture in the
    // doc when the look had no targets — convenient for authoring, but it meant
    // adding an always-on effect like Confetti immediately lit the whole rig
    // before any fixtures were chosen. No targets now means no output.)
    if (fxIds.isEmpty())
        return {};

    if (!m_typesLowerBuilt)
    {
        /* The script's kinds, lowered once: a fixtureTypes() list and a
           toLower() per kind per fixture, every tick, was pure cost. */
        m_typesLowerBuilt = true;
        for (const QString &t : m_script.fixtureTypes())
            m_typesLower << t.toLower();
    }
    const QStringList &types = m_typesLower;
    if (types.isEmpty())
        return fxIds;
    /* "floor": the floor lights under the follow spot's subject
       (FloorFollow), only while the look brings them up at all. */
    const bool wantsFloor = types.contains(QLatin1String("floor"))
        && FloorFollow::fromParams(m_paramValues).mode != FloorFollow::Off;
    auto floorLight = [this, wantsFloor](quint32 fid, Fixture *fxi) {
        if (!wantsFloor)
            return false;
        auto known = m_floorCandidate.constFind(fid);
        if (known == m_floorCandidate.constEnd() || known->first != fxi->fixtureMode())
            known = m_floorCandidate.insert(fid, qMakePair(static_cast<const void *>(fxi->fixtureMode()),
                                                           FloorFollow::cannotPoint(fxi)));
        return known->second && FloorFollow::isFloorLight(m_doc, fid);
    };

    /* "fixed": the lights that catch a beam (LightCatch::catches()): any
       light that cannot point. On its own, all of them (Catch); beside
       another kind, those of them it lets through (Color Catch). */
    if (types.contains(QLatin1String("fixed")))
    {
        fxIds.erase(std::remove_if(fxIds.begin(), fxIds.end(), [this](quint32 fid) {
            const Fixture *fxi = m_doc->fixture(fid);
            if (fxi == nullptr || fxi->fixtureMode() == nullptr)
                return true;
            auto known = m_canCatch.constFind(fid);
            if (known == m_canCatch.constEnd() || known->first != fxi->fixtureMode())
                known = m_canCatch.insert(fid, qMakePair(static_cast<const void *>(fxi->fixtureMode()),
                                                         LightCatch::catches(fxi)));
            return !known->second;
        }), fxIds.end());
        if (types.size() == 1)
            return fxIds;
    }

    /* "light": any light (LightCatch::isLight()), whether it can point or
       not: what a Throw runs on. Never a laser, a flame, a relay, a hazer
       or a curtain. */
    if (types.contains(QLatin1String("light")))
    {
        fxIds.erase(std::remove_if(fxIds.begin(), fxIds.end(), [this](quint32 fid) {
            const Fixture *fxi = m_doc->fixture(fid);
            if (fxi == nullptr || fxi->fixtureMode() == nullptr)
                return true;
            auto known = m_canCatch.constFind(fid);
            if (known == m_canCatch.constEnd() || known->first != fxi->fixtureMode())
                known = m_canCatch.insert(fid, qMakePair(static_cast<const void *>(fxi->fixtureMode()),
                                                         LightCatch::isLight(fxi)));
            return !known->second;
        }), fxIds.end());
        return fxIds;
    }

    /* "strobe": what the Strobe effect drives (FixtureRest::takesStrobe()),
       lasers only as its Lasers setting says -- a live setting, so what a
       fixture is is kept and the setting read each time. */
    if (types.contains(QLatin1String("strobe")))
    {
        const bool lasers = m_paramValues.value(QStringLiteral("lasers"), 0.0) >= 0.5;
        QList<quint32> takes;
        for (quint32 fid : fxIds)
        {
            const Fixture *fxi = m_doc->fixture(fid);
            if (fxi == nullptr || fxi->fixtureMode() == nullptr)
                continue;
            auto known = m_strobeKind.constFind(fid);
            if (known == m_strobeKind.constEnd() || known->first != fxi->fixtureMode())
                known = m_strobeKind.insert(fid, qMakePair(static_cast<const void *>(fxi->fixtureMode()),
                                                           FixtureRest::takesStrobe(fxi) ? 2
                                                           : FixtureRest::takesStrobe(fxi, true) ? 1 : 0));
            if (known->second == 2 || (known->second == 1 && lasers))
                takes << fid;
        }
        return takes;
    }

    // Filter by the script's declared capability types.
    // A fixture matches if it has at least one of the declared capabilities.
    QList<quint32> filtered;
    for (quint32 fid : fxIds)
    {
        Fixture *fxi = m_doc->fixture(fid);
        if (!fxi || !fxi->fixtureMode())
            continue;

        /* What a fixture can do follows from its MODE, so the answer is
           kept and looked at again only when the mode changes: walking
           every channel of 96 pixel bars (192 channels each) to answer the
           same question, once a tick, was milliseconds a frame. */
        const auto known = m_typeMatch.constFind(fid);
        if (known != m_typeMatch.constEnd() && known->first == fxi->fixtureMode())
        {
            if (known->second || floorLight(fid, fxi))
                filtered.append(fid);
            continue;
        }

        bool hasRGB = false, hasPT = false, hasDimmer = false, hasEmitter = false;
        bool hasShutt = false, hasColorWheel = false, hasUV = false;
        for (quint32 c = 0; c < fxi->channels(); ++c)
        {
            QLCChannel *ch = fxi->fixtureMode()->channel(c);
            if (!ch) continue;
            switch (ch->group())
            {
                case QLCChannel::Pan:
                case QLCChannel::Tilt:
                    hasPT = true; break;
                case QLCChannel::Intensity:
                    if (ch->colour() == QLCChannel::Red   ||
                        ch->colour() == QLCChannel::Green ||
                        ch->colour() == QLCChannel::Blue)
                        hasRGB = true;
                    else if (ch->colour() == QLCChannel::UV)
                        hasUV = true;
                    // A dimmer is a level channel with no colour, the rule
                    // readFixtureFacts() tells a script by (fixture.hasDimmer).
                    // A white or amber emitter is not one, but a light of
                    // only those is still a dimmer effect's to drive.
                    else if (ch->colour() == QLCChannel::NoColour)
                        hasDimmer = true;
                    else
                        hasEmitter = true;
                    break;
                case QLCChannel::Colour:
                    if (ch->colour() == QLCChannel::Red   ||
                        ch->colour() == QLCChannel::Green ||
                        ch->colour() == QLCChannel::Blue)
                        hasRGB = true;
                    else if (ch->colour() == QLCChannel::UV)
                        hasUV = true;
                    else
                        hasColorWheel = true;
                    break;
                case QLCChannel::Shutter:
                    hasShutt = true; break;
                default: break;
            }
        }

        /* No red, green and blue, but CMY mixing or a colour wheel: an RGB
           effect still colours it (parseIntents() mixes CMY, or picks the
           nearest slot). Not a pixel effect: a mover is not a pixel. */
        const bool rgbByProxy = !hasRGB && !types.contains(QLatin1String("matrix"))
                                && ColourMix::showsRgbWithoutRgb(fxi->fixtureMode());

        bool matches = false;
        for (const QString &tl : types)
        {
            // Heads that turn endlessly on pan or tilt (Free Spin).
            if (tl == QLatin1String("freerotate") && FreeRotation::canSpin(fxi)) { matches = true; break; }
            // RGB variants: rgb, rgbw, rgba, rgbwa, rgbwauv, wash, color
            if ((tl == QLatin1String("rgb")      ||
                 tl == QLatin1String("rgbw")     ||
                 tl == QLatin1String("rgba")     ||
                 tl == QLatin1String("rgbwa")    ||
                 tl == QLatin1String("rgbwauv")  ||
                 tl == QLatin1String("wash")     ||
                 tl == QLatin1String("color"))   && (hasRGB || rgbByProxy)) { matches = true; break; }
            // Moving head variants: moving, mover, movers, pantilt, spot, beam
            if ((tl == QLatin1String("moving")   ||
                 tl == QLatin1String("mover")    ||
                 tl == QLatin1String("pantilt")  ||
                 tl == QLatin1String("movers")   ||
                 tl == QLatin1String("spot")     ||
                 tl == QLatin1String("beam"))    && hasPT)         { matches = true; break; }
            if (tl == QLatin1String("dimmer")    && (hasDimmer || hasEmitter)) { matches = true; break; }
            if (tl == QLatin1String("shutter")   && hasShutt)      { matches = true; break; }
            if (tl == QLatin1String("colorwheel") && hasColorWheel){ matches = true; break; }
            if ((tl == QLatin1String("uv")       ||
                 tl == QLatin1String("uvonly"))  && hasUV)         { matches = true; break; }
            // A laser with a pattern channel: Laser Pattern Chase.
            if (tl == QLatin1String("laser")     && FixtureRest::hasLaserPatterns(fxi)) { matches = true; break; }
        }
        m_typeMatch.insert(fid, qMakePair(static_cast<const void *>(fxi->fixtureMode()), matches));
        if (matches || floorLight(fid, fxi))
            filtered.append(fid);
    }
    return filtered;
}

QList<EffectInstance::EffectCell>
EffectInstance::effectiveCells(int &gridCols, int &gridRows) const
{
    QList<EffectCell> cells;
    gridCols = 1;
    gridRows = 1;

    // What it lays out over (type-filtered): its own fixtures, or all of
    // ONE effect's across several scenes.
    const QList<quint32> fxIds = typeFiltered(layoutFixtureIds());
    if (fxIds.isEmpty())
        return cells;
    const QSet<quint32> allowed(fxIds.constBegin(), fxIds.constEnd());

    Scene *scene = qobject_cast<Scene*>(m_doc->function(m_sceneId));
    QList<quint32> grpIds = scene ? scene->layoutGroups(m_effectPaletteId) : QList<quint32>();
    if (!m_alsoScenes.isEmpty())
    {
        QSet<quint32> seen(grpIds.constBegin(), grpIds.constEnd());
        for (quint32 sid : m_alsoScenes)
            if (Scene *sc = qobject_cast<Scene*>(m_doc->function(sid)))
                appendNew(grpIds, seen, sc->layoutGroups(m_effectPaletteId));
    }

    /* A laid-out look's cells, while they are fresh: a multi-group stage
       grid (see below), or one group's head layout -- one group of 6,144
       pixel heads was laid out again 50 times a second. The same groups
       and fixtures for up to a second: a head moved in a layout shows
       within that. */
    QList<quint32> stageKey;
    stageKey << grpIds << 0xFFFFFFFFu << fxIds;
    // How the scene itself is laid out: a Stage Group's lights, on the plot.
    const FixtureGroup::PlotView sceneView = scene ? scene->plotView() : FixtureGroup::NoPlotView;
    if (sceneView != FixtureGroup::NoPlotView)
        stageKey << 0xFFFFFFFFu << quint32(sceneView);
    if ((!grpIds.isEmpty() || sceneView != FixtureGroup::NoPlotView) && stageKey == m_stageKey
        && m_stageAge.isValid() && m_stageAge.elapsed() < 1000)
    {
        gridCols = m_stageCols;
        gridRows = m_stageRows;
        return m_stageCells;
    }

    // Per-HEAD cells from the fixture-group head layouts. Every head of a
    // multi-head/pixel fixture is its own cell -- this is what lets an effect
    // address individual pixels instead of a whole fixture (RGB Matrix
    // parity); a single-head fixture is just one cell.
    struct GroupLayout
    {
        QMap<QLCPoint, GroupHead> heads;
        int width = 0, height = 0;
    };
    QList<GroupLayout> layouts;
    // One group whose grid follows the plot: seen the way it says.
    FixtureGroup::PlotView view = FixtureGroup::NoPlotView;
    for (quint32 gid : grpIds)
    {
        FixtureGroup *grp = m_doc->fixtureGroup(gid);
        if (grp == nullptr || grp->size().width() <= 0 || grp->size().height() <= 0
                           || grp->headsMap().isEmpty())
            continue;
        GroupLayout gl;
        gl.width = grp->size().width();
        gl.height = grp->size().height();
        const QMap<QLCPoint, GroupHead> heads = grp->headsMap();
        for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
            if (allowed.contains(it.value().fxi))
                gl.heads.insert(it.key(), it.value());
        if (!gl.heads.isEmpty())
        {
            layouts << gl;
            view = layouts.size() == 1 ? grp->plotView() : FixtureGroup::PlotAuto;
        }
    }

    int maxRows = 0;
    for (const GroupLayout &gl : layouts)
        maxRows = qMax(maxRows, gl.height);

    /* A Stage Group picked in a cue: its lights, in no fixture group, laid
       out as the rig stands from the side the pick says. */
    if (sceneView != FixtureGroup::NoPlotView)
    {
        QSet<quint32> inGroup;
        for (const GroupLayout &gl : layouts)
            for (const GroupHead &gh : gl.heads)
                inGroup.insert(gh.fxi);
        GroupLayout loose;
        for (quint32 fid : fxIds)
        {
            const Fixture *fxi = m_doc->fixture(fid);
            if (fxi == nullptr || inGroup.contains(fid))
                continue;
            for (int h = 0; h < qMax(1, fxi->heads()); ++h)
                loose.heads.insert(QLCPoint(loose.width++, 0), GroupHead(fid, h));
        }
        loose.height = 1;
        if (!loose.heads.isEmpty())
            layouts << loose;
        view = sceneView;
    }

    /* Two or more groups, or one whose effects follow the plot: one grid
       laid out AS THE RIG STANDS, every head at the place on stage the rig
       view paints it (RigHeads), to scale -- across is across the stage
       (stage X, smaller on the left, as the group wizard lays groups out),
       up is height, or upstage when they all stand at one height. Laid side
       by side, each group in its own layout, a sine over
       towers, the bars between them and the step tops ran down the towers,
       then the bars, then the steps, with "up" meaning something different
       in each. Heads closer together than a cell share it; heads not on the
       stage go after the rest, in a strip of their own. */
    if (layouts.size() > 1 || view != FixtureGroup::NoPlotView)
    {
        struct Spot
        {
            quint32 fid = 0;
            int head = 0;
            QVector3D at;
            bool placed = false;
        };
        QList<Spot> spots;
        QSet<quint64> seen;
        QHash<quint32, QVector<QVector3D> > headsAt;
        const MonitorProperties *mp = m_doc->monitorProperties();
        for (const GroupLayout &gl : layouts)
            for (auto it = gl.heads.constBegin(); it != gl.heads.constEnd(); ++it)
            {
                const GroupHead &gh = it.value();
                const quint64 key = (quint64(gh.fxi) << 32) | quint32(gh.head);
                if (seen.contains(key))
                    continue;
                seen.insert(key);
                Spot sp;
                sp.fid = gh.fxi;
                sp.head = gh.head;
                if (!headsAt.contains(gh.fxi))      // once per fixture; empty = not on the stage
                    headsAt.insert(gh.fxi, (mp != nullptr && !mp->fixtureRigPosition(gh.fxi).isNull())
                                           ? RigHeads::headPositions(m_doc, gh.fxi)
                                           : QVector<QVector3D>());
                const QVector<QVector3D> &hp = headsAt[gh.fxi];
                if (gh.head >= 0 && gh.head < hp.size())
                {
                    sp.at = hp.at(gh.head);
                    sp.placed = true;
                }
                spots << sp;
            }

        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
        int placed = 0;
        for (const Spot &sp : spots)
        {
            if (!sp.placed)
                continue;
            ++placed;
            x0 = qMin(x0, double(sp.at.x())); x1 = qMax(x1, double(sp.at.x()));
            y0 = qMin(y0, double(sp.at.y())); y1 = qMax(y1, double(sp.at.y()));
            z0 = qMin(z0, double(sp.at.z())); z1 = qMax(z1, double(sp.at.z()));
        }
        if (placed > 0)
        {
            const bool byHeight = view == FixtureGroup::PlotFront
                                  || (view != FixtureGroup::PlotAbove && (z1 - z0) >= (y1 - y0));
            const double v0 = byHeight ? z0 : y0, v1 = byHeight ? z1 : y1;

            /* The cell: the rig's own pixel pitch -- the median spacing of
               neighbouring heads on one fixture -- so a pixel bar keeps its
               pixels apart. Coarser only when that would be a huge grid: the
               script draws every cell, every tick. */
            QList<double> pitches;
            for (auto it = headsAt.constBegin(); it != headsAt.constEnd(); ++it)
                for (int i = 1; i < it.value().size(); ++i)
                {
                    const double dd = double((it.value().at(i) - it.value().at(i - 1)).length());
                    if (dd > 0.005)
                        pitches << dd;
                }
            double cellM = 0.1;
            if (!pitches.isEmpty())
            {
                std::sort(pitches.begin(), pitches.end());
                cellM = pitches.at(pitches.size() / 2);
            }
            const double W = x1 - x0, V = v1 - v0;
            const double maxCells = 16384.0;
            if ((W / cellM + 1.0) * (V / cellM + 1.0) > maxCells)
            {
                const double area = W * V;
                cellM = (area > 1e-6) ? qSqrt(area / maxCells) : qMax(W, V) / (maxCells - 1.0);
                // sqrt(area/n) is for a grid with no edge; round up past the +1s.
                while ((W / cellM + 1.0) * (V / cellM + 1.0) > maxCells)
                    cellM *= 1.05;
            }
            const int cols = qMax(1, int(qRound(W / cellM)) + 1);
            const int rows = qMax(1, int(qRound(V / cellM)) + 1);
            int strip = 0;
            for (const Spot &sp : spots)
            {
                if (sp.placed)
                {
                    const double v = byHeight ? sp.at.z() : sp.at.y();
                    const int col = qBound(0, int(qRound((sp.at.x() - x0) / cellM)), cols - 1);
                    /* Top first. From above the top is upstage (y = 0), as in
                       the group's own grid; PlotAuto by depth has downstage
                       on top, as several groups on a look always had. */
                    const double down = view == FixtureGroup::PlotAbove ? v - v0 : v1 - v;
                    const int row = qBound(0, int(qRound(down / cellM)), rows - 1);
                    cells.append({sp.fid, sp.head, col, row});
                }
                else
                {
                    cells.append({sp.fid, sp.head, cols + strip, 0});
                    ++strip;
                }
            }
            gridCols = cols + strip;
            gridRows = rows;
            m_stageCells = cells;
            m_stageCols = gridCols;
            m_stageRows = gridRows;
            m_stageKey = stageKey;
            m_stageAge.start();
            return cells;
        }
    }

    // One group (or nothing on the stage): side by side, left to right, so
    // two panels next to each other form ONE wide grid.
    int xOffset = 0;
    for (const GroupLayout &gl : layouts)
    {
        for (auto it = gl.heads.constBegin(); it != gl.heads.constEnd(); ++it)
            cells.append({it.value().fxi, it.value().head, xOffset + it.key().x(), it.key().y()});
        xOffset += gl.width;
    }

    if (!cells.isEmpty())
    {
        gridCols = qMax(1, xOffset);
        gridRows = qMax(1, maxRows);
        m_stageCells = cells;
        m_stageCols = gridCols;
        m_stageRows = gridRows;
        m_stageKey = stageKey;
        m_stageAge.start();
        return cells;
    }

    /* No laid-out group, but a fixture that is a grid of its own (a pixel
       box: the XL-450 is 15 x 5, by its head map or its definition's
       layout): each as its grid, side by side in fixture order, so a matrix
       effect on one loose box draws on the box and not on a 75-pixel strip.
       Fixtures of one row stay a run of their heads, as below. */
    const MonitorProperties *props = m_doc->monitorProperties();
    /* Resolving one layout builds its library key, takes two locks and
       lays out a cell for every head; a 96-bar rig asked for 96 of them,
       50 times a second. They are kept while the fixtures, their modes and
       every head layout anywhere (HeadLayoutLibrary::generation()) are the
       ones they were worked out for. */
    const quint32 layoutGen = HeadLayoutLibrary::generation();
    bool fresh = m_looseKey == fxIds && m_looseModes.size() == fxIds.size()
                 && m_looseLayoutGen == layoutGen;
    for (int i = 0; fresh && i < fxIds.size(); ++i)
    {
        const Fixture *fxi = m_doc->fixture(fxIds.at(i));
        fresh = (fxi != nullptr ? static_cast<const void *>(fxi->fixtureMode()) : nullptr)
                == m_looseModes.at(i);
    }
    if (!fresh)
    {
        m_looseLayouts.clear();
        m_looseModes.clear();
        m_looseAnyGrid = false;
        for (quint32 fid : fxIds)
        {
            Fixture *fxi = m_doc->fixture(fid);
            HeadLayout l = (fxi != nullptr && props != nullptr) ? props->headLayoutFor(fxi) : HeadLayout();
            if (fxi != nullptr && (!l.isValid() || l.cells.size() < fxi->heads()))
                l = HeadLayout();
            m_looseAnyGrid = m_looseAnyGrid || (l.isValid() && l.size.height() > 1);
            m_looseLayouts << l;
            m_looseModes << (fxi != nullptr ? static_cast<const void *>(fxi->fixtureMode()) : nullptr);
        }
        const QList<HeadLayout> &loose = m_looseLayouts;
        m_looseCells.clear();
        m_looseCols = 1;
        m_looseRows = 1;
        if (m_looseAnyGrid)
        {
            int x = 0, tallest = 1;
            for (int i = 0; i < fxIds.size(); ++i)
            {
                Fixture *fxi = m_doc->fixture(fxIds.at(i));
                if (fxi == nullptr)
                    continue;
                const HeadLayout &l = loose.at(i);
                const int nh = qMax(1, fxi->heads());
                if (!l.isValid())
                {
                    for (int h = 0; h < nh; ++h)
                        m_looseCells.append({fxIds.at(i), h, x++, 0});
                    continue;
                }
                for (int h = 0; h < nh; ++h)
                {
                    const QPoint at = l.cellOf(h);
                    m_looseCells.append({fxIds.at(i), h, x + qMax(0, at.x()), qMax(0, at.y())});
                }
                x += l.size.width();
                tallest = qMax(tallest, l.size.height());
            }
            m_looseCols = qMax(1, x);
            m_looseRows = tallest;
        }
        else
        {
            // No laid-out group → a 1-D strip of every head of the loose
            // fixtures, in fixture order.
            int col = 0;
            for (quint32 fid : fxIds)
            {
                Fixture *fxi = m_doc->fixture(fid);
                if (fxi == nullptr)
                    continue;
                const int nh = qMax(1, fxi->heads());
                for (int h = 0; h < nh; ++h)
                    m_looseCells.append({fid, h, col++, 0});
            }
            m_looseCols = qMax(1, col);
            m_looseRows = 1;
        }
        m_looseKey = fxIds;
        m_looseLayoutGen = layoutGen;
    }
    gridCols = m_looseCols;
    gridRows = m_looseRows;
    return m_looseCells;
}

bool EffectInstance::aimCentre(QVector3D *centre) const
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    Scene *sc = qobject_cast<Scene*>(m_doc->function(m_sceneId));
    if (mp == nullptr || sc == nullptr)
        return false;
    for (quint32 spid : sc->runtimePalettes())
    {
        QLCPalette *ap = m_doc->palette(spid);
        if (ap == nullptr || ap->type() != QLCPalette::Aim)
            continue;
        if (StageTarget *st = mp->stageTarget(ap->stageTargetId()))
        {
            *centre = mp->targetPosition(st);   // where it stands in this blocking
            return true;                // first Aim look wins, as for Stage Shape
        }
    }
    return false;
}

QList<EffectInstance::SpreadDot> EffectInstance::spreadPreview(QPointF *centre, bool *hasCentre) const
{
    QList<SpreadDot> dots;
    QLCPalette *pal = m_doc->palette(m_effectPaletteId);
    const MonitorProperties *mp = m_doc->monitorProperties();
    const SpreadLayer::Settings spread = spreadSettings(pal);
    int cols = 0, rows = 0;
    const QList<EffectCell> cells = effectiveCells(cols, rows);
    QVector<SpreadLayer::Point> pts;
    for (int i = 0; i < cells.size(); ++i)
    {
        SpreadLayer::Point p;
        p.order = i;
        p.col = cells.at(i).col;
        p.row = cells.at(i).row;
        p.pos = mp != nullptr ? mp->fixtureRigPosition(cells.at(i).fixtureId) : QVector3D();
        pts << p;
    }
    QVector3D c = mp != nullptr ? mp->stageCentre() : QVector3D();
    const bool hc = SpreadLayer::needsCentre(spread.axis) && aimCentre(&c);
    if (!hc && mp != nullptr)
        c = mp->stageCentre();
    const QVector<double> ph = SpreadLayer::phases(pts, spread, &c);
    for (int i = 0; i < pts.size(); ++i)
    {
        SpreadDot d;
        d.plan = QPointF(pts.at(i).pos.x(), pts.at(i).pos.y());
        d.col = pts.at(i).col;
        d.row = pts.at(i).row;
        d.phase = ph.at(i);
        dots << d;
    }
    if (centre != nullptr)
        *centre = QPointF(c.x(), c.y());
    if (hasCentre != nullptr)
        *hasCentre = hc;
    return dots;
}

QVector3D EffectInstance::headPlace(const EffectCell &cell, const FixtureFacts &f,
                                    QHash<quint32, QVector<QVector3D>> &headsAt) const
{
    if (f.pos.isNull() || m_doc->monitorProperties() == nullptr)
        return f.pos;
    if (f.heads > 1)
    {
        auto it = headsAt.find(cell.fixtureId);
        if (it == headsAt.end())
            it = headsAt.insert(cell.fixtureId, RigHeads::headPositions(m_doc, cell.fixtureId));
        return cell.head >= 0 && cell.head < it->size() ? it->at(cell.head) : f.pos;
    }
    /* Its middle: a free-placed light's position is the corner of its plot
       icon, a framed or mounted one's is already the middle, so two lights
       the same way out were not the same distance. */
    return RigHeads::fixtureCentre(m_doc, cell.fixtureId);
}

/* For a script that measures from where it starts (effect.startPoint): how
   far each head stands from it on the floor and the heads nearest first, as
   two blocks of numbers. Numbers and not a property a head, because the
   start may be walking: a rig of pixels asks for thousands, fifty times a
   second. A ring that has set out keeps the block it set out with. */
void EffectInstance::measureFromStart(const QList<EffectCell> &cells, bool placesChanged)
{
    const MonitorProperties *mp = m_doc->monitorProperties();
    QVector3D at;
    const bool aimed = aimCentre(&at);
    if (!aimed)
        at = mp != nullptr ? mp->stageCentre() : QVector3D();
    m_startAimed = aimed;
    if (placesChanged || !m_startBuilt)
    {
        QHash<quint32, QVector<QVector3D>> headsAt;
        m_startPlaces.fill(QPointF(), cells.size());
        m_startHeads.clear();
        for (int i = 0; i < cells.size() && i < m_cellObjects.size(); ++i)
        {
            const auto fit = m_facts.constFind(cells.at(i).fixtureId);
            if (m_cellObjects.at(i).isUndefined() || fit == m_facts.constEnd())
                continue;
            const QVector3D p = headPlace(cells.at(i), *fit, headsAt);
            m_startPlaces[i] = QPointF(p.x(), p.y());
            m_startHeads << i;
        }
    }
    else if (at == m_startAt)
        return;
    m_startBuilt = true;
    m_startAt = at;

    QByteArray from(m_startPlaces.size() * qsizetype(sizeof(float)), '\0');
    QByteArray order(m_startHeads.size() * qsizetype(sizeof(qint32)), '\0');
    float *d = reinterpret_cast<float *>(from.data());
    qint32 *o = reinterpret_cast<qint32 *>(order.data());
    for (int i = 0; i < m_startPlaces.size(); ++i)
        d[i] = float(std::hypot(m_startPlaces.at(i).x() - double(at.x()), m_startPlaces.at(i).y() - double(at.y())));
    std::copy(m_startHeads.constBegin(), m_startHeads.constEnd(), o);
    std::sort(o, o + m_startHeads.size(), [d](qint32 a, qint32 b) { return d[a] != d[b] ? d[a] < d[b] : a < b; });
    m_startFar = m_startHeads.isEmpty() ? 0.0 : double(d[o[m_startHeads.size() - 1]]);
    m_startFrom = m_script.engine()->toScriptValue(from);
    m_startOrder = m_script.engine()->toScriptValue(order);
}

QJSValue EffectInstance::buildFixturesArray(const QList<EffectInstance::EffectCell> &cells,
                                            int gridCols, int gridRows)
{
    QJSEngine *engine = m_script.engine();
    const MonitorProperties *mp = m_doc->monitorProperties();
    QLCPalette *effectPal = m_doc->palette(m_effectPaletteId);
    ++m_factsTick;

    /* Each fixture once: its facts when it has changed, where it is now.
       The cells usually come from effectiveCells()' own store, so they
       share their buffer with the ones they were built for: that is the
       same list without comparing 6,144 of them. */
    const bool sameCells = cells.size() == m_cellsBuilt.size()
                           && (cells.constData() == m_cellsBuilt.constData()
                               || cells == m_cellsBuilt);
    bool rebuild = !sameCells || gridCols != m_cellsBuiltCols
                   || gridRows != m_cellsBuiltRows;
    bool moved = false;
    for (const EffectCell &cell : cells)
    {
        FixtureFacts &f = m_facts[cell.fixtureId];
        if (f.seen == m_factsTick)
            continue;
        f.seen = m_factsTick;
        Fixture *fxi = m_doc->fixture(cell.fixtureId);
        if (fxi == nullptr)
        {
            rebuild = rebuild || f.fixture != nullptr;
            f.fixture = nullptr;
            continue;
        }
        if (fxi != f.fixture || fxi->fixtureMode() != f.mode
            || fxi->heads() != f.heads || fxi->name() != f.name
            || uint(fxi->outputRules().toInt()) != f.rules)
        {
            rebuild = true;
            f.fixture = fxi;
            f.mode = fxi->fixtureMode();
            f.name = fxi->name();
            f.heads = fxi->heads();
            f.rules = uint(fxi->outputRules().toInt());
            readFixtureFacts(fxi, f);
        }

        // 3D rig position from MonitorProperties (0,0,0 if not set)
        const QVector3D pos = mp ? mp->fixtureRigPosition(cell.fixtureId) : QVector3D();
        if (f.posObj.isUndefined())
        {
            f.posObj = engine->newObject();
            f.pos = QVector3D(qQNaN(), 0, 0);   // so it is written below
        }
        if (pos != f.pos)
        {
            moved = true;
            f.pos = pos;
            f.posObj.setProperty("x", double(pos.x()));
            f.posObj.setProperty("y", double(pos.y()));
            f.posObj.setProperty("z", double(pos.z()));
        }
    }

    /* The cells: what does not change from tick to tick. */
    if (rebuild)
    {
        for (auto it = m_facts.begin(); it != m_facts.end(); )
        {
            if (it->seen != m_factsTick)
                it = m_facts.erase(it);
            else
                ++it;
        }
        m_cellObjects.clear();
        m_cellObjects.reserve(cells.size());
        for (const EffectCell &cell : cells)
        {
            FixtureFacts &f = m_facts[cell.fixtureId];
            // Fresh cells hold none of the aim objects yet.
            f.aimAtSet = f.sceneTargetSet = f.lastSpotSet = f.lookAimSet = false;
            if (f.fixture == nullptr)
            {
                m_cellObjects.append(QJSValue());
                continue;
            }
            QJSValue obj = engine->newObject();
            obj.setProperty("id",   int(cell.fixtureId));
            obj.setProperty("head", cell.head);
            // Its name, for a script that works by how a rig is named ("DS1 #3",
            // "CS2t1") -- a test pattern that knows each step and strip.
            obj.setProperty("name", f.name);
            obj.setProperty("heads", f.heads);
            obj.setProperty("panRange",      f.panRange);
            obj.setProperty("tiltRange",     f.tiltRange);
            obj.setProperty("hasPanTilt",    f.hasPanTilt);
            obj.setProperty("hasRGB",        f.hasRGB);
            obj.setProperty("hasColorWheel", f.hasColorWheel);
            obj.setProperty("hasDimmer",     f.hasDimmer);
            obj.setProperty("hasGobo",       f.hasGobo);
            obj.setProperty("hasShutter",    f.hasShutter);
            obj.setProperty("switches",      f.switches);
            obj.setProperty("ownStrobe",     !f.strobes.isEmpty());
            obj.setProperty("isLaser",       f.laser);
            // What THIS head emits. hasRGB is the whole fixture's: a box of
            // RGB pixel rows and white pixel rows (the XL-450's 165ch mode)
            // has it on every head, the white ones too, and a pixel effect
            // needs to know which of its heads can show a colour and which
            // only white.
            {
                bool hr = false, hg = false, hb = false, hw = false;
                const QLCFixtureMode *mode = f.fixture->fixtureMode();
                QList<quint32> chans;
                if (mode != nullptr && cell.head >= 0 && cell.head < mode->heads().size())
                    chans = mode->heads().at(cell.head).channels();
                if (chans.isEmpty())
                    for (quint32 c = 0; c < f.fixture->channels(); ++c)
                        chans << c;
                for (quint32 c : chans)
                {
                    const QLCChannel *ch = mode != nullptr ? mode->channel(c) : nullptr;
                    if (ch == nullptr || (ch->group() != QLCChannel::Intensity
                                          && ch->group() != QLCChannel::Colour))
                        continue;
                    switch (ch->colour())
                    {
                        case QLCChannel::Red:   hr = true; break;
                        case QLCChannel::Green: hg = true; break;
                        case QLCChannel::Blue:  hb = true; break;
                        case QLCChannel::White: hw = true; break;
                        default: break;
                    }
                }
                obj.setProperty("headRGB",   hr && hg && hb);
                obj.setProperty("headWhite", hw);
            }
            // The lens a zoom channel sweeps: its intent 0..1 runs lensMin..lensMax.
            obj.setProperty("hasZoom",       f.hasZoom && f.lensMax > f.lensMin);
            obj.setProperty("lensMin",       double(f.lensMin));
            obj.setProperty("lensMax",       double(f.lensMax));
            obj.setProperty("pos", f.posObj);
            // Free rotation: { pan: {reverses, band, rpm}, tilt: ... }, only
            // the axes it spins on; absent when it spins on neither.
            if (cell.head >= 0 && cell.head < f.spin.size())
            {
                QJSValue spinObj;
                for (int a = 0; a < 2; ++a)
                {
                    const FreeRotation::Spin &sp = f.spin.at(cell.head)[a];
                    if (!sp.canSpin())
                        continue;
                    if (spinObj.isUndefined())
                        spinObj = engine->newObject();
                    QJSValue ax = engine->newObject();
                    ax.setProperty("reverses", sp.reverses());
                    ax.setProperty("band", sp.band);
                    const FreeRotation::Range &r = sp.cw.hasRpm() ? sp.cw : sp.ccw;
                    if (r.hasRpm())
                    {
                        QJSValue rpm = engine->newArray(2);
                        rpm.setProperty(0, r.rpmSlow);
                        rpm.setProperty(1, r.rpmFast);
                        ax.setProperty("rpm", rpm);
                    }
                    spinObj.setProperty(a == 0 ? "pan" : "tilt", ax);
                }
                if (!spinObj.isUndefined())
                    obj.setProperty("spin", spinObj);
            }

            // grid: this HEAD's cell for pixel-style effects. col/row = cell position
            // (from the group head layout, or a 1-D strip); cols/rows = grid size.
            QJSValue gridObj = engine->newObject();
            gridObj.setProperty("col",  cell.col);
            gridObj.setProperty("row",  cell.row);
            gridObj.setProperty("cols", gridCols);
            gridObj.setProperty("rows", gridRows);
            obj.setProperty("grid", gridObj);
            obj.setProperty("aimAt", engine->newObject());
            m_cellObjects.append(obj);
        }
        m_cellsBuilt = cells;
        m_cellsBuiltCols = gridCols;
        m_cellsBuiltRows = gridRows;
        /* The cells changed, so the heads did: drop what we remember about
           fixtures that are no longer among them. Kept forever it would hold
           an answer for a deleted fixture's id, and a new fixture given that
           id back could be handed it (the mode pointer it is checked against
           can be recycled too). */
        if (m_typeMatch.size() > cells.size())
        {
            QSet<quint32> here;
            for (const EffectCell &c : cells)
                here.insert(c.fixtureId);
            for (auto it = m_typeMatch.begin(); it != m_typeMatch.end();)
            {
                if (here.contains(it.key()))
                    ++it;
                else
                    it = m_typeMatch.erase(it);
            }
        }
    }

    /* The spread layer (S3): each head's place in the cycle, as "phase" in
       cycles. Worked out again only when the cells, the settings or -- for a
       stage axis -- where things stand have changed. */
    {
        const SpreadLayer::Settings spread = spreadSettings(effectPal);
        const bool onStage = spread.axis >= SpreadLayer::StageX;
        /* Out from / around a target: the look's Aim target (the one Stage
           Shape centres on); without one, the middle of the heads. */
        // No Aim target: centre stage.
        QVector3D centre = mp != nullptr ? mp->stageCentre() : QVector3D();
        const bool hasCentre = spread.isActive() && SpreadLayer::needsCentre(spread.axis)
                               && aimCentre(&centre);
        if (!hasCentre && mp != nullptr)
            centre = mp->stageCentre();
        const bool centreMoved = hasCentre != m_spreadHadCentre || centre != m_spreadCentre;
        if (rebuild || spread != m_spreadBuilt
            || (onStage && spread.isActive() && (moved || centreMoved)))
        {
            QVector<SpreadLayer::Point> pts;
            pts.reserve(cells.size());
            for (int i = 0; i < cells.size(); ++i)
            {
                SpreadLayer::Point p;
                p.order = i;
                p.col = cells.at(i).col;
                p.row = cells.at(i).row;
                p.pos = m_facts.value(cells.at(i).fixtureId).pos;
                pts << p;
            }
            const QVector<double> ph = SpreadLayer::phases(pts, spread, &centre);
            m_spreadCentre = centre;
            m_spreadHadCentre = hasCentre;
            m_cellPhase = ph;
            m_cellPhaseMax = ph.isEmpty() ? 0.0 : *std::max_element(ph.constBegin(), ph.constEnd());
            for (int i = 0; i < m_cellObjects.size() && i < ph.size(); ++i)
                if (!m_cellObjects.at(i).isUndefined())
                    m_cellObjects[i].setProperty("phase", ph.at(i));
            m_spreadBuilt = spread;
        }
    }

    /* How far each head stands from the look's Aim target (centre stage
       without one) on the floor, for a script that spreads out from a point
       (effect.targetDistance: Fire Spread, Spell Spread). The same target
       and the same floor distance the Spread row's "out from the target"
       orders heads by, but the distance itself, so a head twice as far is
       twice as far. And where each head stands on the floor, with the
       heads' extent, for one that sweeps in from a side of the stage
       (effect.floorPlace: Spell Spread's From), and how high it hangs
       (floorZ: Mirror Ball's spots). A pixel fixture's heads
       each by their own place (RigHeads, where the rig view draws them), a
       one-head light by its middle. (The Spread row still orders by the
       stored position: its steps, and so saved waves, stay as they are.)
       Worked out again only when the cells, where things stand or the
       target change. */
    const bool wantsDist = m_script.wantsTargetDistance();
    const bool wantsFloor = m_script.wantsFloorPlace();
    if (m_script.wantsStartPoint())
        measureFromStart(cells, rebuild || moved);
    const bool wantsMirror = !m_script.mirrorPairsParam().isEmpty()
                             && m_paramValues.value(m_script.mirrorPairsParam()) >= 0.5;
    if (wantsDist || wantsFloor)
    {
        QVector3D centre = mp != nullptr ? mp->stageCentre() : QVector3D();
        const bool aimed = wantsDist && aimCentre(&centre);
        if (!aimed && mp != nullptr)
            centre = mp->stageCentre();
        if (rebuild || moved || !m_distBuilt || aimed != m_distAimed || centre != m_distCentre
            || wantsMirror != m_mirrorBuilt)
        {
            ++m_placesWorkedOut;
            QHash<quint32, QVector<QVector3D>> headsAt;
            double farthest = 0.0;
            double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0, z0 = 0.0, z1 = 0.0;
            bool any = false;
            QVector<MirrorPairs::Head> mirrorHeads;
            if (wantsMirror)
                mirrorHeads.fill(MirrorPairs::Head{ QVector3D(), 0, false }, cells.size());
            for (int i = 0; i < cells.size() && i < m_cellObjects.size(); ++i)
            {
                if (m_cellObjects.at(i).isUndefined())
                    continue;
                const EffectCell &cell = cells.at(i);
                const auto fit = m_facts.constFind(cell.fixtureId);
                if (fit == m_facts.constEnd())
                    continue;
                const QVector3D p = headPlace(cell, *fit, headsAt);
                if (wantsMirror && !p.isNull())
                {
                    // Like with like: a bar's pixel with a bar's pixel, a relay with a relay.
                    const int kind = fit->heads * 8 + (fit->switches ? 4 : 0)
                                     + (fit->hasRGB ? 2 : 0) + (fit->hasPanTilt ? 1 : 0);
                    mirrorHeads[i] = MirrorPairs::Head{ p, kind, true };
                }
                if (wantsDist)
                {
                    const double d = std::hypot(double(p.x() - centre.x()), double(p.y() - centre.y()));
                    m_cellObjects[i].setProperty("fromTarget", d);
                    farthest = qMax(farthest, d);
                }
                if (wantsFloor)
                {
                    m_cellObjects[i].setProperty("floorX", double(p.x()));
                    m_cellObjects[i].setProperty("floorY", double(p.y()));
                    m_cellObjects[i].setProperty("floorZ", double(p.z()));
                    z0 = any ? qMin(z0, double(p.z())) : double(p.z());
                    z1 = any ? qMax(z1, double(p.z())) : double(p.z());
                    x0 = any ? qMin(x0, double(p.x())) : double(p.x());
                    x1 = any ? qMax(x1, double(p.x())) : double(p.x());
                    y0 = any ? qMin(y0, double(p.y())) : double(p.y());
                    y1 = any ? qMax(y1, double(p.y())) : double(p.y());
                    any = true;
                }
            }
            if (wantsFloor)
            {
                m_floorBox = m_script.engine()->newObject();
                m_floorBox.setProperty("x0", x0);
                m_floorBox.setProperty("y0", y0);
                m_floorBox.setProperty("x1", x1);
                m_floorBox.setProperty("y1", y1);
                m_floorBox.setProperty("z0", z0);
                m_floorBox.setProperty("z1", z1);
            }
            if (wantsMirror || m_mirrorBuilt)
            {
                const QVector<int> partner = MirrorPairs::find(mirrorHeads, double(centre.x()));
                for (int i = 0; i < cells.size() && i < m_cellObjects.size(); ++i)
                    if (!m_cellObjects.at(i).isUndefined())
                        m_cellObjects[i].setProperty("mirrorOf", partner.value(i, -1));
            }
            m_mirrorBuilt = wantsMirror;
            m_distFar = farthest;
            m_distCentre = centre;
            m_distAimed = aimed;
            m_distBuilt = true;
        }
    }

    // Where they stand is where they catch from.
    if (moved && m_catch)
        m_catch->moved();

    /* The floor lights under the subject (effect.floorFollow: the follow
       spot's): each floor cell's "floorLevel", 0..1, by the look's Floor
       Lights and Floor Radius, from how much floor lies between it and the look's Aim
       target on the floor. Which cells are floor lights, and where each
       stands, found again only when the cells or where they stand change;
       the levels when the subject moves or the settings change. */
    if (m_script.wantsFloorFollow())
    {
        if (rebuild || moved || !m_floorBuilt)
        {
            for (int i : std::as_const(m_floorCells))
                if (i < m_cellObjects.size() && !m_cellObjects.at(i).isUndefined())
                    m_cellObjects[i].deleteProperty("floorLevel");
            m_floorCells.clear();
            m_floorPoints.clear();
            QHash<quint32, QVector<QPointF>> pointsOf;
            QHash<quint32, bool> floorOf;
            for (int i = 0; i < cells.size() && i < m_cellObjects.size(); ++i)
            {
                if (m_cellObjects.at(i).isUndefined())
                    continue;
                const EffectCell &cell = cells.at(i);
                auto fl = floorOf.constFind(cell.fixtureId);
                if (fl == floorOf.constEnd())
                    fl = floorOf.insert(cell.fixtureId, FloorFollow::isFloorLight(m_doc, cell.fixtureId));
                if (!fl.value())
                    continue;
                auto pts = pointsOf.find(cell.fixtureId);
                if (pts == pointsOf.end())
                    pts = pointsOf.insert(cell.fixtureId, FloorFollow::cellPoints(m_doc, cell.fixtureId));
                if (pts->isEmpty())
                    continue;
                const int h = (cell.head >= 0 && cell.head < pts->size()) ? cell.head : 0;
                m_floorCells << i;
                m_floorPoints << pts->at(h);
            }
            m_floorBuilt = true;
            m_floorMode = -1;   // the levels again, below
        }
        QVector3D subject;
        const bool aimed = aimCentre(&subject);
        const FloorFollow::Settings fs = FloorFollow::fromParams(m_paramValues);
        if (fs.mode != m_floorMode || fs.radiusM != m_floorRadius || aimed != m_floorAimed
            || (aimed && subject != m_floorSubject))
        {
            QVector<double> dist(m_floorCells.size(), -1.0);
            if (aimed)
                for (int k = 0; k < m_floorCells.size(); ++k)
                    dist[k] = std::hypot(m_floorPoints.at(k).x() - double(subject.x()),
                                         m_floorPoints.at(k).y() - double(subject.y()));
            const QVector<double> lv = FloorFollow::levels(fs, dist);
            for (int k = 0; k < m_floorCells.size(); ++k)
                m_cellObjects[m_floorCells.at(k)].setProperty("floorLevel", lv.at(k));
            m_floorMode = fs.mode;
            m_floorRadius = fs.radiusM;
            m_floorAimed = aimed;
            m_floorSubject = subject;
        }
    }

    if (m_script.playsPalettes())
        handLookPerHead(cells, rebuild);

    /* What changes as it runs, worked out once a fixture. */
    // (A ball's From is who throws it, not something to point at, and its
    //  heads aim where the ball is.)
    const bool aiming = mp && effectPal && !m_script.targetDefs().isEmpty() && !m_script.flies();
    StageTarget *sceneTarget = nullptr;
    if (mp && !m_script.flies())
    {
        // sceneTarget: the per-fixture aim toward the SCENE's own Aim look (not a
        // manual binding).  The followspot reads its target IMPLICITLY from the
        // scene this way, so it needs no followTarget slot in its menu.  Present
        // only when the scene actually carries an Aim look; the script defers to
        // the host's converged aim whenever it is present.
        if (Scene *sc = qobject_cast<Scene*>(m_doc->function(m_sceneId)))
        {
            for (quint32 spid : sc->runtimePalettes())
            {
                QLCPalette *ap = m_doc->palette(spid);
                if (ap == NULL || ap->type() != QLCPalette::Aim)
                    continue;
                sceneTarget = mp->stageTarget(ap->stageTargetId());
                if (sceneTarget != NULL)
                    break; // first Aim look wins
            }
        }
    }
    /* Keyed by member: (fixture << 32) | (arm + 1) -- every arm of a
       multi-arm fixture is aimed from where it is (AimSolver::arms()). */
    auto memberKey = [](quint32 fid, int head) { return (quint64(fid) << 32) | quint32(head + 1); };
    if (aiming || sceneTarget || !m_lastSpotIn.isEmpty())
    {
        // Line of sight: the stage's model, fetched once for every head.
        const BeamOcclusion::ModelPtr sight = (aiming || sceneTarget)
            ? mp->occlusionModel(m_doc) : BeamOcclusion::ModelPtr();
        for (auto it = m_facts.begin(); it != m_facts.end(); ++it)
        {
            const quint32 fid = it.key();
            FixtureFacts &f = it.value();
            if (f.fixture == nullptr)
                continue;
            if (!aiming && sceneTarget == nullptr)
                continue;
            /* A floor light (effect.floorFollow) has nothing to aim. */
            if (!f.hasPanTilt && m_script.wantsFloorFollow())
                continue;
            /* Each member's object is made once and changed in place, so
               the cells holding it are told once (f.aimAtSet below). The
               fixture as one (head -1), then each arm of a multi-arm one. */
            QVarLengthArray<int, 8> members;
            members.append(-1);
            for (int arm : f.arms)
                members.append(arm);
            for (int member : members)
            {
                MemberAim &ma = m_memberAims[memberKey(fid, member)];
                ma.seen = m_factsTick;
                if (aiming)
                    aimAtObject(ma.aimAt, fid, f.pos, effectPal, *sight, member);
                if (sceneTarget)
                    sceneTargetObject(ma.sceneTarget, ma.framed, fid, sceneTarget, *sight, member);
            }
        }
        // Members that are gone (a fixture dropped, its arms changed): their
        // objects with them.
        for (auto it = m_memberAims.begin(); it != m_memberAims.end(); )
        {
            if (it->seen != m_factsTick)
                it = m_memberAims.erase(it);
            else
                ++it;
        }
    }
    else if (!m_memberAims.isEmpty())
        m_memberAims.clear();

    /* lastSpot: pan/tilt (degrees) where this fixture's beam was left by the
       previous Operate-mode tick (possibly from a different scene).  Lets a
       followspot script seed followMode = "lastPosition" so the beam holds
       across scene transitions instead of snapping.  Property is absent when
       no prior position is known (e.g. first use after launch). Its object
       too is made once and changed in place. */
    for (auto it = m_facts.begin(); it != m_facts.end(); ++it)
    {
        FixtureFacts &f = it.value();
        const auto spot = f.fixture != nullptr ? m_lastSpotIn.constFind(it.key())
                                               : m_lastSpotIn.constEnd();
        if (spot != m_lastSpotIn.constEnd())
        {
            if (f.lastSpotObj.isUndefined())
                f.lastSpotObj = engine->newObject();
            f.lastSpotObj.setProperty("pan",  spot->x());
            f.lastSpotObj.setProperty("tilt", spot->y());
        }
        else
            f.lastSpotObj = QJSValue();
    }

    /* lookAim: where the look's own Aim / Pan-Tilt points this head, as
       fractions of its pan and tilt range (the scripts' own units) -- the
       centre a movement effect moves round ("should I expect the lights
       to ballyhoo over the point of target 2?"). Absent when the look
       doesn't point it. Worked out once a FIXTURE -- its channels and its
       base values are the fixture's, so every head of a pixel bar had the
       same four channel look-ups and the same answer. */
    for (auto it = m_facts.begin(); it != m_facts.end(); ++it)
    {
        FixtureFacts &f = it.value();
        f.lookAimWanted = false;
        if (f.fixture == nullptr)
            continue;
        const quint32 fid = it.key();
        const Fixture *fx = f.fixture;
        const quint32 panCh = fx->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
        const quint32 tiltCh = fx->channelNumber(QLCChannel::Tilt, QLCChannel::MSB);
        auto has = [this, fid](quint32 ch) { return hasSceneBaseValue(fid, ch); };
        if (!has(panCh) && !has(tiltCh))
            continue;
        const quint32 panFine = fx->channelNumber(QLCChannel::Pan, QLCChannel::LSB);
        const quint32 tiltFine = fx->channelNumber(QLCChannel::Tilt, QLCChannel::LSB);
        auto frac = [this, fid, fx](quint32 msb, quint32 lsb) {
            const int hi = sceneBaseValue(fid, msb, 128);
            const int lo = lsb != QLCChannel::invalid() ? sceneBaseValue(fid, lsb, 0) : 0;
            /* Over the pointing band when the channel has one (a
               two-arm beam points with 0-127): 64 is half way round,
               not a quarter. */
            const QLCChannel *ch = fx->channel(msb);
            uchar bandLo = 0, bandHi = 255;
            if (ch != nullptr && Fixture::positionBand(ch, bandLo, bandHi))
                return Fixture::positionFraction(ch, hi + lo / 256.0, lsb != QLCChannel::invalid());
            return double((hi << 8) | lo) / 65535.0;
        };
        if (f.lookAimObj.isUndefined())
            f.lookAimObj = engine->newObject();
        f.lookAimObj.setProperty("pan", has(panCh) ? frac(panCh, panFine) : 0.5);
        f.lookAimObj.setProperty("tilt", has(tiltCh) ? frac(tiltCh, tiltFine) : 0.5);
        f.lookAimWanted = true;
    }

    /* The list of cells is kept, and only put together again when the cells
       themselves changed: everything on them is already this tick's -- a
       cell is told about an aim object only when it first gets one, or
       loses it. The script is handed a COPY of the kept list, so one that
       sorts or reverses what it is given does not sort the next tick's
       (EFFECTSCRIPT_API.md). */
    // rebuild covers every change to the cells, so the kept list is the
    // right length whenever it is not set.
    const bool freshArray = rebuild || !m_cellArray.isArray();
    if (freshArray)
        m_cellArray = engine->newArray(uint(cells.size()));
    for (int i = 0; i < cells.size(); ++i)
    {
        QJSValue &obj = m_cellObjects[i];
        if (obj.isUndefined())
            continue;
        const quint32 fid = cells.at(i).fixtureId;
        FixtureFacts &f = m_facts[fid];
        if ((aiming && !f.aimAtSet) || (sceneTarget != nullptr && !f.sceneTargetSet))
        {
            const int arm = f.arms.contains(cells.at(i).head) ? cells.at(i).head : -1;
            const auto ma = m_memberAims.constFind(memberKey(fid, arm));
            if (ma != m_memberAims.constEnd())
            {
                if (aiming && !f.aimAtSet)
                    obj.setProperty("aimAt", ma->aimAt);
                if (sceneTarget != nullptr && !f.sceneTargetSet)
                    obj.setProperty("sceneTarget", ma->sceneTarget);
            }
        }
        if (sceneTarget == nullptr && f.sceneTargetSet)
            obj.deleteProperty("sceneTarget");
        if (f.lookAimWanted)
        {
            if (!f.lookAimSet)
                obj.setProperty("lookAim", f.lookAimObj);
        }
        else if (f.lookAimSet)
            obj.deleteProperty("lookAim");
        if (!f.lastSpotObj.isUndefined())
        {
            if (!f.lastSpotSet)
                obj.setProperty("lastSpot", f.lastSpotObj);
        }
        else if (f.lastSpotSet)
            obj.deleteProperty("lastSpot");
        if (freshArray)
            m_cellArray.setProperty(quint32(i), obj);
    }
    for (auto it = m_facts.begin(); it != m_facts.end(); ++it)
    {
        it->aimAtSet = aiming;
        it->sceneTargetSet = sceneTarget != nullptr;
        it->lookAimSet = it->lookAimWanted;
        it->lastSpotSet = !it->lastSpotObj.isUndefined();
    }

    // A copy, made inside the engine; a cell the fixture of which is gone
    // is a hole in the list and stays one (Array.prototype.slice keeps them).
    if (!m_sliceFn.isCallable())
        m_sliceFn = engine->evaluate(QStringLiteral("(function(a){return a.slice();})"));
    if (m_sliceFn.isCallable())
    {
        const QJSValue copy = m_sliceFn.call(QJSValueList() << m_cellArray);
        if (copy.isArray())
            return copy;
    }
    // No slice to be had (it cannot happen, but a dark rig would be the
    // price): name every place, as it was done before.
    QJSValue arr = engine->newArray(uint(cells.size()));
    for (int i = 0; i < cells.size(); ++i)
        if (!m_cellObjects.at(i).isUndefined())
            arr.setProperty(quint32(i), m_cellObjects.at(i));
    return arr;
}

void EffectInstance::readFixtureFacts(const Fixture *fxi, FixtureFacts &f) const
{
    f.panRange = 360.0f;
    f.tiltRange = 270.0f;
    f.lensMin = f.lensMax = 0.0f;
    f.hasPanTilt = f.hasRGB = f.hasColorWheel = f.hasDimmer = false;
    f.hasGobo = f.hasShutter = f.hasZoom = false;
    // A relay, or a silk flame (its fan is on a relay): a level between
    // none and full only chatters it.
    f.switches = fxi->outputRules().testFlag(Fixture::Switch) || Fountain::isFlame(fxi);
    f.laser = FixtureRest::drivesAsLaser(fxi);
    f.strobes = StrobeRange::ofMode(fxi->fixtureMode());
    // A channel modifier that changes these values (one that keeps a light
    // from strobing, say): its own strobe is out of reach, so by level.
    f.strobes.removeIf([fxi](const StrobeRange &r) {
        const ChannelModifier *mod = fxi->channelModifier(r.channel);
        return mod != nullptr && (mod->getValue(r.slow) != r.slow || mod->getValue(r.fast) != r.fast
                                  || mod->getValue(r.steady) != r.steady);
    });
    f.arms = AimSolver::arms(fxi);
    f.spin.clear();
    f.headChannels.clear();
    const QLCFixtureMode *mode = fxi->fixtureMode();
    if (mode == nullptr)
        return;

    /* Each head's own channels, with the whole fixture's for a head that
       has none (a single-head fixture): read here, not per head per tick --
       Fixture::head() hands back a QLCFixtureHead by value, six containers
       to take and give back, 6,144 times a tick on a step rig. */
    {
        QList<quint32> whole;
        const int nh = qMax(1, fxi->heads());
        f.headChannels.resize(nh);
        for (int h = 0; h < nh; ++h)
        {
            if (h < mode->heads().size())
                f.headChannels[h] = mode->heads().at(h).channels();
            if (!f.headChannels.at(h).isEmpty())
                continue;
            if (whole.isEmpty())
                for (quint32 c = 0; c < fxi->channels(); ++c)
                    whole << c;
            f.headChannels[h] = whole;
        }
    }

    // Free rotation, head by head: read once, here, not every tick -- and
    // only for a fixture with pan or tilt (not every pixel of a strip).
    if (mode->channelNumber(QLCChannel::Pan, QLCChannel::MSB) != QLCChannel::invalid()
        || mode->channelNumber(QLCChannel::Tilt, QLCChannel::MSB) != QLCChannel::invalid())
    {
        QVector<std::array<FreeRotation::Spin, 2>> spin(qMax(1, fxi->heads()));
        bool any = false;
        for (int h = 0; h < spin.size(); ++h)
            for (int a = 0; a < 2; ++a)
            {
                spin[h][a] = FreeRotation::find(mode, h, FreeRotation::Axis(a));
                any = any || spin[h][a].canSpin();
            }
        if (any)
            f.spin = spin;
    }

    const QLCPhysical &phy = mode->physical();
    const Fixture::EffectiveBeam eb = fxi->effectiveBeam();
    if (eb.panMax > 0)  f.panRange  = (float)eb.panMax;
    if (eb.tiltMax > 0) f.tiltRange = (float)eb.tiltMax;
    f.lensMin = float(qMin(phy.lensDegreesMin(), phy.lensDegreesMax()));
    f.lensMax = float(qMax(phy.lensDegreesMin(), phy.lensDegreesMax()));

    bool hasR = false, hasG = false, hasB = false;
    quint32 nCh = fxi->channels();
    for (quint32 c = 0; c < nCh; ++c)
    {
        QLCChannel *ch = mode->channel(c);
        if (!ch) continue;
        switch (ch->group())
        {
            case QLCChannel::Pan:
            case QLCChannel::Tilt:
                f.hasPanTilt = true; break;
            case QLCChannel::Colour:
                if (ch->colour() == QLCChannel::Red)        hasR = true;
                else if (ch->colour() == QLCChannel::Green)  hasG = true;
                else if (ch->colour() == QLCChannel::Blue)   hasB = true;
                else f.hasColorWheel = true;
                break;
            case QLCChannel::Intensity:
                // IntensityRed/Green/Blue presets land in the Intensity group
                // but carry a colour value — treat them as additive RGB channels.
                // A white, amber or UV emitter is in the group too, and is no
                // dimmer: a wash of RGB and white pixels with no dimmer was
                // told it had one, so a spread left its pixels not yet reached
                // to the look's colour ("a pixel of a bar whose one dimmer
                // serves every pixel") and they were lit from the start.
                // The rule: any Intensity channel with no colour of its own
                // is a dimmer (Fixture::hasDimmer() is narrower: the master,
                // or each head's first Intensity channel).
                if (ch->colour() == QLCChannel::Red)        hasR = true;
                else if (ch->colour() == QLCChannel::Green)  hasG = true;
                else if (ch->colour() == QLCChannel::Blue)   hasB = true;
                else if (ch->colour() == QLCChannel::NoColour) f.hasDimmer = true;
                break;
            case QLCChannel::Beam:
                if (ch->preset() == QLCChannel::BeamZoomSmallBig
                    || ch->preset() == QLCChannel::BeamZoomBigSmall)
                    f.hasZoom = true;
                break;
            case QLCChannel::Gobo:
                f.hasGobo = true; break;
            case QLCChannel::Shutter:
                f.hasShutter = true; break;
            default: break;
        }
    }
    f.hasRGB = hasR && hasG && hasB;
}

void EffectInstance::setSight(QJSValue &obj, const BeamOcclusion::Hit &hit) const
{
    obj.setProperty("blocked", hit.blocked);
    obj.setProperty("blockedBy", hit.blocked ? hit.name : QString());
    QString kind;
    switch (hit.blocked ? hit.kind : 0)
    {
        case BeamOcclusion::Drapes:    kind = QStringLiteral("drape"); break;
        case BeamOcclusion::Walls:     kind = QStringLiteral("wall"); break;
        case BeamOcclusion::Platforms: kind = QStringLiteral("platform"); break;
        case BeamOcclusion::Towers:    kind = QStringLiteral("tower"); break;
        case BeamOcclusion::Trusses:   kind = QStringLiteral("truss"); break;
        case BeamOcclusion::Pipes:     kind = QStringLiteral("pipe"); break;
        case BeamOcclusion::Stands:    kind = QStringLiteral("stand"); break;
        default: break;
    }
    obj.setProperty("blockedKind", kind);
    obj.setProperty("blockedAt", double(hit.distance));
    obj.setProperty("clearance", double(hit.clearance));
}

void EffectInstance::aimAtObject(QJSValue &aimAt, quint32 fid, const QVector3D &pos,
                                 QLCPalette *effectPal,
                                 const BeamOcclusion::Model &sight, int head)
{
    const GroupHead member(fid, head);
    // aimAt: pre-computed pan/tilt for each bound target slot. Kept from
    // tick to tick -- every slot is written again below, so none goes stale.
    if (aimAt.isUndefined())
        aimAt = m_script.engine()->newObject();
    const MonitorProperties *mp = m_doc->monitorProperties();
    const QMap<QString, quint32> &tgtBindings = effectPal->effectTargetBindings();
    for (const EffectScript::TargetDef &td : m_script.targetDefs())
    {
        quint32 tid = tgtBindings.value(td.name, StageTarget::invalidId());
        StageTarget *tgt = mp->stageTarget(tid);
        if (!tgt || pos == QVector3D())
        {
            aimAt.setProperty(td.name, m_script.engine()->newObject());
            continue;
        }
        // Follow spot: aim at the SUBJECT's body, not the target's
        // configured Z — through the shared rule, so a bound target
        // follows its structure and a Person is aimed at its own height.
        const QVector3D tgtPos = AimSolver::aimPointFor(m_doc, member, tgt, true);

        // Use the SHARED aim solver — the exact same geometry the Aim
        // palette uses in Edit — so the beam doesn't jump on Edit→Run.
        // aimAt.pan/tilt are fixture degrees; the host converts via
        // positionToValues (see parseIntents).
        AimSolver::Frame frame;
        QJSValue aimObj = m_script.engine()->newObject();
        if (AimSolver::frameFor(m_doc, member, frame))
        {
            const AimSolver::Solution sol = AimSolver::solve(frame, tgtPos);
            aimObj.setProperty("pan",  (double)sol.panDeg);
            aimObj.setProperty("tilt", (double)sol.tiltDeg);
            aimObj.setProperty("reachMargin", (double)sol.marginDeg);
            setSight(aimObj, AimSolver::lineOfSight(m_doc, sight, fid, frame.position, tgtPos));
        }
        aimAt.setProperty(td.name, aimObj);
    }
}

void EffectInstance::syncFollowBeam(Scene *sc)
{
    m_followLook = FollowSpotFraming::fromParams(m_paramValues);
    m_framed = AimSolver::sceneFramesSubject(m_doc, sc);
    const double now[7] = { double(m_followLook.framing), m_followLook.scale, m_followLook.widthCm,
                            m_followLook.beamDeg, m_followPad.scale, m_followPad.widthCm,
                            m_followPad.beamDeg };
    /* What sizes the beam changed: the heads re-aim at the beam they get.
       Starting, only when the look sizes the beam (the scene resolved its
       aim with the zoom it had before the effect wrote one); one that
       leaves the zoom alone changes nothing to re-aim for. Whatever moves
       the heads keeps going as it was (a cue's fade, a wipe's stagger, a
       manual crossfade): Scene::requestReaim(.., true). */
    const bool starting = m_beamSig[0] < 0.0;
    bool changed = false;
    for (int i = 0; i < 7; ++i)
        if (now[i] != m_beamSig[i])
        {
            m_beamSig[i] = now[i];
            changed = true;
        }
    if (changed && (!starting || FollowSpotFraming::sizesBeam(m_followLook)
                    || FollowSpotFraming::beamDeg(m_followLook, m_followPad) > 0.0))
        m_reaimTicks = 3;
    /* The heads' beams as they are now: a zoom still travelling after those
       ticks (an effect's depth fade-in, a fixture's own zoom smoothing, a
       slow tick) would leave the aim for an in-between beam. While a framed
       aim's beams still move, keep re-aiming, and once more after they stop. */
    if (m_framed)
    {
        double beams = 0.0;
        int heads = 0;
        for (auto it = m_facts.constBegin(); it != m_facts.constEnd(); ++it)
            if (Fixture *fx = m_doc->fixture(it.key()))
            {
                beams += RigHeads::beamAngle(fx, fx->channelValues());
                ++heads;
            }
        // The same lights as last tick (not the first sight of them).
        if (m_beamsNow >= 0.0 && heads == m_beamsOf && std::fabs(beams - m_beamsNow) > 1e-3)
            m_reaimTicks = qMax(m_reaimTicks, 2);
        m_beamsNow = beams;
        m_beamsOf = heads;
    }
    else
        m_beamsNow = -1.0;
    if (m_reaimTicks > 0)
    {
        --m_reaimTicks;
        // Every scene it plays in: the same look on another layer, the next
        // cue's during a crossfade (it carries on there).
        sc->requestReaim(kFollowBeamReaimMs, true);
        for (quint32 other : m_alsoScenes)
            if (Scene *also = qobject_cast<Scene *>(m_doc->function(other)))
                also->requestReaim(kFollowBeamReaimMs, true);
    }
}

void EffectInstance::sceneTargetObject(QJSValue &so, bool &framed, quint32 fid, StageTarget *st,
                                       const BeamOcclusion::Model &sight, int head)
{
    const GroupHead member(fid, head);
    const MonitorProperties *mp = m_doc->monitorProperties();
    QVector3D raw = mp->targetPosition(st);    // the blocked position (BLOCKING.md)

    // Kept from tick to tick and changed in place, so the cells holding it
    // need telling once (@p framed says whether the aim geometry below is
    // on it now, so that it can be taken off again).
    if (so.isUndefined())
    {
        so = m_script.engine()->newObject();
        framed = false;
    }
    // Raw target world location (metres) — the anchor a shape /
    // formation effect centres on.  Shared by every fixture and
    // independent of rig geometry, so it is always present.
    so.setProperty("x", double(raw.x()));
    so.setProperty("y", double(raw.y()));
    so.setProperty("z", double(raw.z()));

    // Convenience aim angles at the SUBJECT's body (not the
    // target's configured Z), present only when this fixture has
    // usable rig geometry.  The followspot defers on these.
    // reachMargin: degrees to spare before the head's pan/tilt
    // limit (negative = it cannot point there), so a script can
    // fade a head out before it sticks.
    // distance: metres from the head to that point, so a script can
    // size the beam on the subject rather than at the lens.
    // Pointed where its beam covers the subject best; sized
    // at the subject itself (its chest), so the size it asks
    // the zoom for does not move with the aim it gets.
    const QVector3D tp = AimSolver::aimPointFor(m_doc, member, st, true, m_framed);
    const QVector3D subject = mp->targetAimPoint(st, true);
    AimSolver::Frame frame;
    if (AimSolver::frameFor(m_doc, member, frame))
    {
        const AimSolver::Solution sol = AimSolver::solve(frame, tp);
        so.setProperty("pan",  double(sol.panDeg));
        so.setProperty("tilt", double(sol.tiltDeg));
        so.setProperty("reachMargin", double(sol.marginDeg));
        so.setProperty("distance", double((subject - frame.position).length()));
        // level: how flat the throw comes in (1 straight on, toward 0 from
        // overhead) -- a beam stretches down an upright body by 1 / level;
        // height: the person's own (metres), 0 for anything but a Person.
        const QVector3D toSubject = subject - frame.position;
        const double len = double(toSubject.length());
        const double level = len > 0.01 ? std::hypot(double(toSubject.x()), double(toSubject.y())) / len : 1.0;
        const double height = double(mp->targetFigureHeight(st));
        so.setProperty("level", level);
        so.setProperty("height", height);
        // The follow spot's width on this subject from this head (metres,
        // 0: none): FollowSpotFraming, the pad's size in it.
        if (m_isFollowSpot)
            so.setProperty("beamWidth", FollowSpotFraming::widthM(m_followLook, m_followPad, height, level));
        // blocked / blockedBy / clearance: whether anything solid on stage
        // stands between the head and the point it is aimed at.
        setSight(so, AimSolver::lineOfSight(m_doc, sight, fid, frame.position, tp));
        framed = true;
    }
    else if (framed)
    {
        // Its rig geometry is gone (unplaced, or its arms changed): the
        // angles go with it, rather than standing as the script last saw them.
        for (const char *key : { "pan", "tilt", "reachMargin", "distance", "level",
                                 "height", "beamWidth", "blocked", "blockedBy",
                                 "blockedKind", "blockedAt", "clearance" })
            so.deleteProperty(QLatin1String(key));
        framed = false;
    }
}

int EffectInstance::speedAssignment() const
{
    // The effect's own choice, else its look's (which may be handed down by
    // the chase step, chase or collection playing it).
    if (QLCPalette *pal = m_doc->palette(m_effectPaletteId))
    {
        const QMap<QString, double> &pp = pal->effectParamValues();
        auto it = pp.constFind(QStringLiteral("__speedMaster"));
        if (it != pp.constEnd() && int(it.value()) != SpeedMasters::Inherit)
            return int(it.value());
    }
    if (Function *f = m_doc->function(m_sceneId))
        return f->effectiveSpeedMaster();
    return SpeedMasters::Inherit;
}

QList<quint32> EffectInstance::sceneMovers(StageBeams &stage) const
{
    QSet<quint32> in;
    const QList<quint32> scenes = sceneIds();
    for (quint32 sid : scenes)
        if (const Scene *sc = qobject_cast<const Scene *>(m_doc->function(sid)))
            // Every light in it: no palette's exclusions, no palette's span.
            for (quint32 fid : sc->writtenFixtures(QLCPalette::invalidId()))
                in.insert(fid);
    QList<quint32> out;
    for (quint32 fid : stage.movers())
        if (in.contains(fid))
            out << fid;
    return out;
}

/* "_caught": a Float32Array's bytes, four numbers a head in the order of the
   fixtures -- how much it has caught (0..1) and the colour of it (0..1 each,
   at full) -- and "_dt", the seconds since the last tick. Numbers, not an
   object a head: a rig of pixels asks for thousands, fifty times a second. */
void EffectInstance::addCaught(QJSValue &inputs, const QList<EffectCell> &cells)
{
    addTickLength(inputs);
    const QVector<LightCatch::Caught> *caught = nullptr;
    if (m_stage != nullptr)
    {
        setCatchCells(cells);
        const int source = int(m_paramValues.value(LightCatch::sourceKey(), 0.0) + 0.5);
        const double reach = m_paramValues.value(LightCatch::reachKey(), 100.0) / 100.0;
        QVector3D at;
        if (source == LightCatch::Person)
        {
            const bool there = aimCentre(&at);
            caught = &m_catch->person(*m_stage, there, at, reach);
        }
        else
            caught = &m_catch->beams(*m_stage, source,
                                     source == LightCatch::AnyBeam ? QList<quint32>() : sceneMovers(*m_stage), reach);
    }
    handCaught(inputs, caught, int(cells.size()));
}

void EffectInstance::addTickLength(QJSValue &inputs)
{
    const qint64 now = nowMs();
    inputs.setProperty("_dt", m_caughtMs < 0 ? 0.0 : double(qBound(qint64(0), now - m_caughtMs, qint64(1000))) / 1000.0);
    m_caughtMs = now;
}

void EffectInstance::setCatchCells(const QList<EffectCell> &cells)
{
    if (!m_catch)
        m_catch.reset(new LightCatch(m_doc));
    QVector<LightCatch::Cell> heads;
    heads.reserve(cells.size());
    for (const EffectCell &c : cells)
        heads << LightCatch::Cell{ c.fixtureId, c.head };
    m_catch->setCells(heads);
}

void EffectInstance::handCaught(QJSValue &inputs, const QVector<LightCatch::Caught> *caught, int cells) const
{
    QByteArray out(cells * qsizetype(4 * sizeof(float)), '\0');
    if (caught != nullptr)
    {
        float *v = reinterpret_cast<float *>(out.data());
        for (const LightCatch::Caught &c : *caught)
        {
            *v++ = c.level;
            *v++ = c.r;
            *v++ = c.g;
            *v++ = c.b;
        }
    }
    inputs.setProperty("_caught", m_script.engine()->toScriptValue(out));
}

Flight::Settings EffectInstance::flightSettings() const
{
    return Flight::fromParams(m_paramValues, cueTimeMs() / 1000.0);
}

/* "_light": where the ball is (metres), "stage" 0 winding up, 1 flying, 2
   down, for "since" seconds, and "way" (0..1) along. "_caught" is Catch's
   four numbers a head: how much of it is on the ball, 1 when the head has a
   place on the plot, and two not used. */
void EffectInstance::addFlight(QJSValue &inputs, const QList<EffectCell> &cells)
{
    addTickLength(inputs);
    // Each run is a throw of its own.
    const double t = double(nowMs() - qint64(m_runLenMs) * m_runIndex) / 1000.0;
    const Flight::Settings own = flightSettings();
    const Flight::Ends now = Flight::ends(m_doc->monitorProperties(),
                                          Flight::thrower(m_doc, m_doc->palette(m_effectPaletteId)),
                                          Flight::lander(m_doc, qobject_cast<Scene *>(m_doc->function(m_sceneId))));
    if (m_flightRun == m_runIndex)
    {
        // Out of the hand: only where it lands still moves.
        m_flightEnds.to = now.to;
        m_flightEnds.aimed = now.aimed;
    }
    else
        m_flightEnds = now;
    if (t >= own.windUpS)
        m_flightRun = m_runIndex;
    m_ball = Flight::at(m_flightEnds.from, m_flightEnds.to, Flight::between(m_flightEnds, own), t);
    if (m_followingRun != m_runIndex)
    {
        m_followingRun = m_runIndex;
        m_following.clear();
    }

    QJSValue light = m_script.engine()->newObject();
    light.setProperty("x", double(m_ball.at.x()));
    light.setProperty("y", double(m_ball.at.y()));
    light.setProperty("z", double(m_ball.at.z()));
    light.setProperty("stage", m_ball.stage);
    light.setProperty("since", m_ball.since);
    light.setProperty("way", m_ball.way);
    inputs.setProperty("_light", light);

    const QVector<LightCatch::Caught> *caught = nullptr;
    if (m_stage != nullptr)
    {
        setCatchCells(cells);
        caught = &m_catch->point(*m_stage, m_ball.at, own.sizeM);
    }
    handCaught(inputs, caught, int(cells.size()));
}

bool EffectInstance::followBall(const GroupHead &member, const QVector3D &world, float &panDeg, float &tiltDeg) const
{
    AimSolver::Frame frame;
    if (!AimSolver::frameFor(m_doc, member, frame))
        return false;
    auto it = m_following.find(member);
    if (it == m_following.end())
    {
        // Which way round it starts: the one it can hold to the end of it.
        static constexpr int kSteps = 60;
        const QVector<AimSolver::Solution> all = AimSolver::solveAlong(
            frame, Flight::path(m_flightEnds.from, m_flightEnds.to,
                                Flight::between(m_flightEnds, flightSettings()).arcM, kSteps));
        const AimSolver::Solution &at = all.at(qBound(0, int(std::lround(m_ball.way * kSteps)), kSteps));
        it = m_following.insert(member, QPointF(double(at.panDeg), double(at.tiltDeg)));
    }
    const AimSolver::Solution now = AimSolver::solveNear(frame, world, float(it->x()), float(it->y()));
    panDeg = now.panDeg;
    tiltDeg = now.tiltDeg;
    *it = QPointF(double(panDeg), double(tiltDeg));
    return true;
}

QJSValue EffectInstance::buildInputsObject() const
{
    QJSValue obj = m_script.engine()->newObject();
    for (auto it = m_inputValues.constBegin(); it != m_inputValues.constEnd(); ++it)
        obj.setProperty(it.key(), (double)it.value());

    // Beat/tempo inputs from a beat clock so scripts can lock to music
    // tempo -- a SHARED clock, so every effect is on the same beat however far
    // apart they were started, and a tap or an external beat pulls them all
    // onto it (docs/design/SPEED_SPREAD_DESIGN.md, S1):
    //   _beat      — 0.0→1.0 sawtooth phase within the current beat
    //   _bpm       — current tempo (0 when there is no clock, or it's paused)
    //   _beatCount — whole beats since this instance started
    //   _beatPos   — the clock's running beat count (fraction = _beat)
    // The clock is the main one, unless the effect is on a speed master (S2).
    // ON a master, _time counts that master's BEATS, not seconds: a speed
    // param of 1 is then one cycle a beat, the effect stays locked to the
    // master's beat, follows its tap and rate, and stops when it's paused.
    double pos = 0, bpm = 0;
    const int assignment = speedAssignment();
    const bool onMaster = assignment != SpeedMasters::Free && assignment != SpeedMasters::Inherit
                          && m_doc->speedMasters()->clockFor(assignment, &pos, &bpm);
    if (!onMaster)
    {
        MasterTimer *mt = m_doc->masterTimer();
        pos = mt != nullptr ? mt->beatPosition() : 0.0;
        bpm = mt != nullptr ? mt->bpm() : 0.0;
    }
    if (assignment != m_clockAssignment)
    {
        // A different clock: count beats from where it is now.
        m_clockAssignment = assignment;
        m_startBeat = std::floor(pos);
    }
    // Off a master, _time is the effect's own: seconds at its own rate
    // (Look editor, Speed = Own speed → "Rate"), so an effect with no speed
    // setting of its own can still run faster or slower.
    double ownRate = 1.0;
    if (!onMaster)
        if (QLCPalette *pal = m_doc->palette(m_effectPaletteId))
        {
            const QMap<QString, double> &pp = pal->effectParamValues();
            auto it = pp.constFind(QStringLiteral("__ownRate"));
            if (it != pp.constEnd() && it.value() > 0)
                ownRate = it.value();
        }
    const qint64 now = nowMs();
    m_ownMs += double(now - m_ownLastMs) * ownRate;
    m_ownLastMs = now;
    double time = onMaster ? pos : m_ownMs / 1000.0;
    // The host's spread is on: read fixture.phase, not the script's own.
    QLCPalette *spreadPal = m_doc->palette(m_effectPaletteId);
    const SpreadLayer::Settings spreadNow = spreadSettings(spreadPal);
    m_delayCycles = -1.0;
    if (m_cycleEnd >= 0.0)
    {
        // Whole cycles (runTick): counted from where it started, and the
        // tick that reaches the end plays the wave exactly there. With the
        // host's spread each head starts its spread later (a delay, so it
        // plays whole cycles too): the run ends when the last one is done.
        const bool delayed = spreadNow.isActive() && m_script.takesHostSpread()
                             && m_cellPhaseMax > 0.0 && m_cycleRate > 0.0;
        const double end = delayed ? m_cycleEnd + m_cellPhaseMax / m_cycleRate : m_cycleEnd;
        if (m_cycleStart < 0.0)
            m_cycleStart = onMaster ? pos : 0.0;
        if (m_startsFinished || time - m_cycleStart >= end)
        {
            time = m_cycleStart + end;
            m_cycleDone = true;
        }
        if (delayed)
            m_delayCycles = (time - m_cycleStart) * m_cycleRate;
    }
    double beats = pos, firstBeat = m_startBeat;
    if (m_stepRuns > 0)
    {
        /* Steps (runTick): the script's clocks count from the run's start,
           so it opens on a step's first moment and not wherever the beat
           happens to be, and stop where the last step ends -- later by the
           lag of its last box when the script staggers them. */
        const bool onBeat = bpm > 0.0 && stepRate(true) > 0.0;
        const int clock = onBeat ? 2 : 1;
        const double at = onBeat ? pos : time;
        if (m_stepClock != clock)
            m_stepLast = at;
        m_stepClock = clock;
        m_stepsPlayed += qMax(0.0, at - m_stepLast) * stepRate(onBeat);
        m_stepLast = at;
        const double lag = m_state.property(QStringLiteral("__staggerLag")).toNumber();
        const double end = m_stepRuns + (lag > 0.0 ? lag : 0.0);    // (not a number: none)
        if (m_startsFinished || m_stepsPlayed >= end)
        {
            m_stepsPlayed = end;
            m_stepsDone = true;
        }
        time = m_stepsPlayed / stepRate(false);
        if (onBeat)
            beats = m_stepsPlayed / stepRate(true);
        firstBeat = 0.0;
    }
    m_tickTime = time;
    obj.setProperty("_time",      time);
    obj.setProperty("_bpm",       bpm);
    // How far _time runs in a second: beats on a master, else its own rate.
    obj.setProperty("_timeRate",  onMaster ? bpm / 60.0 : ownRate);
    obj.setProperty("_beat",      beats - std::floor(beats));
    obj.setProperty("_beatCount", int(std::floor(beats) - firstBeat));
    obj.setProperty("_beatPos",   beats);
    // How many cycles (or steps) it plays (0: it loops), the cycles it has
    // played (a speed master's _time doesn't start at 0), and whether this is
    // the frame it ends on -- the one Hold keeps: a wave is back on its floor.
    obj.setProperty("_runs",      m_cycleEnd >= 0.0 ? m_cycleRuns : m_stepRuns);
    obj.setProperty("_cycles",    m_cycleEnd >= 0.0 ? (time - m_cycleStart) * m_cycleRate : 0.0);
    obj.setProperty("_ended",     m_cycleEnd >= 0.0 && m_cycleDone);
    // Which effect this is (its palette): an effect whose pattern is its
    // own (Matrix Veins' Pattern 0) seeds it from this, so two looks'
    // effects differ while each one's preview and stage agree.
    obj.setProperty("_seed",      double(m_effectPaletteId));

    // How far in it is (its fade in / out): an effect whose output means
    // nothing part way (a spin speed) eases itself by it.
    obj.setProperty("_fade", double(m_depthFade ? depth() : m_envelope));
    obj.setProperty("_spread", spreadNow.isActive());
    obj.setProperty("_spreadAmount", spreadNow.amount);     // cycles, for effects that lay heads out by it
    if (m_script.wantsTargetDistance())
    {
        // Each head's own distance is its "fromTarget" (buildFixturesArray()).
        obj.setProperty("_fromTargetFar", m_distFar);
        obj.setProperty("_targetAimed", m_distAimed);
    }
    if (m_script.wantsStartPoint())
    {
        obj.setProperty("_startFrom", m_startFrom);
        obj.setProperty("_startOrder", m_startOrder);
        obj.setProperty("_startFar", m_startFar);
        obj.setProperty("_targetAimed", m_startAimed);
    }
    if (m_script.wantsFloorPlace() && !m_floorBox.isUndefined())
        obj.setProperty("_floorBox", m_floorBox);
    // Changes exactly when the places above do: a script keeps what it
    // works out from them (when each head is reached) until it does.
    if (m_script.wantsTargetDistance() || m_script.wantsFloorPlace())
        obj.setProperty("_placesBuilt", double(m_placesWorkedOut));
    if (m_script.wantsCueTime())
        obj.setProperty("_cueTime", resolvedDurationMs() / 1000.0);

    // One-shot lifecycle: hand the effect its window so it fits any duration.
    //   phase    — 0→1 progress through the resolved run length
    //   duration — that length in ms
    //   (each run of one that loops or repeats goes 0→1 again)
    if (m_script.isOneShot())
    {
        const EffectRuns::Settings runs = runSettings();
        const int len = m_runLenMs > 0 ? m_runLenMs : resolvedDurationMs();   // outside a tick too
        obj.setProperty("phase", runPhase(nowMs(), len, runs.runs));
        obj.setProperty("duration", double(len));
    }

    return obj;
}

// Make a {r,g,b} JS object from a QColor.
static QJSValue colorToJS(QJSEngine *eng, const QColor &c)
{
    QJSValue o = eng->newObject();
    o.setProperty("r", c.red());
    o.setProperty("g", c.green());
    o.setProperty("b", c.blue());
    return o;
}

QJSValue EffectInstance::buildPalettesObject() const
{
    QJSEngine *eng = m_script.engine();
    QJSValue obj = eng->newObject();

    QLCPalette *effectPal = m_doc->palette(m_effectPaletteId);
    if (!effectPal)
        return obj;

    // The LOOK is the data source: collect the scene's own Colour/Dimmer
    // palettes in precedence order (the same order the user arranges them in the
    // Looks list). Unbound script slots are auto-filled from these, so a creator
    // just assembles a look (e.g. Red then Blue) and the effect consumes it —
    // no per-script colour binding required. Explicit bindings remain optional
    // per-slot overrides. Effect palettes (including this one) are skipped.
    // Ordering paradigm: Colour palettes placed AFTER this effect in the look list
    // are "the effect's colours" (they feed the gradient and are NOT painted onto
    // the fixtures as a static base). Colours BEFORE the effect are the static
    // base and are not consumed here. If nothing follows the effect, fall back to
    // ALL colours so existing looks keep working (the base then also shows —
    // reorder colours after the effect to separate them).
    QList<QColor> lookColors;
    double lookDimmer = 1.0;
    bool   haveLookDimmer = false;
    lookColours(lookColors, lookDimmer, &haveLookDimmer);

    const QMap<QString, quint32> &bindings = effectPal->effectPaletteBindings();
    int nextLookColor = 0;   // walks lookColors as unbound Colour slots claim them

    for (const EffectScript::PaletteDef &def : m_script.paletteDefs())
    {
        quint32 pid = bindings.value(def.name, QLCPalette::invalidId());
        QLCPalette *pal = m_doc->palette(pid);
        const QString type = def.type.toLower();

        QJSValue pObj = eng->newObject();   // empty/null-ish by default

        if (pal != NULL)
        {
            // Explicit binding wins.
            if (pal->type() == QLCPalette::Color)
                pObj = colorToJS(eng, pal->colorValue());
            else if (pal->type() == QLCPalette::Dimmer)
                pObj.setProperty("dimmer", pal->value().toDouble() / 255.0);
        }
        else if (type == QLatin1String("color") && nextLookColor < lookColors.size())
        {
            // Unbound colour slot → next look colour, in order.
            pObj = colorToJS(eng, lookColors.at(nextLookColor++));
        }
        else if (type == QLatin1String("dimmer") && haveLookDimmer)
        {
            // Unbound dimmer slot → the look's master dimmer.
            pObj.setProperty("dimmer", lookDimmer);
        }

        obj.setProperty(def.name, pObj);
    }

    // Also expose the whole ordered look directly, for scripts that want more
    // colours than they declare slots for (e.g. an N-way colour spread):
    //   palettes.look.colors = [{r,g,b}, ...]   (precedence order)
    //   palettes.look.dimmer = 0..1             (master dimmer, 1.0 if none)
    QJSValue colorsArr = eng->newArray(lookColors.size());
    for (int i = 0; i < lookColors.size(); i++)
        colorsArr.setProperty(i, colorToJS(eng, lookColors.at(i)));
    QJSValue lookObj = eng->newObject();
    lookObj.setProperty("colors", colorsArr);
    lookObj.setProperty("dimmer", lookDimmer);
    /* The effect's own Dimmer (one under it), apart: the host applies the
       look's own Dimmer itself, but not an effect's that takes the look's
       colours -- its level is the script's to apply (Fire Spread's). */
    {
        QList<QColor> own;
        double ownDimmer = -1.0;
        ownLook(own, ownDimmer);
        if (ownDimmer >= 0.0)
            lookObj.setProperty("ownDimmer", ownDimmer);
        if (!own.isEmpty())
            lookObj.setProperty("ownColors", int(own.size()));
    }
    obj.setProperty("look", lookObj);

    return obj;
}

void EffectInstance::ownLook(QList<QColor> &colours, double &dimmer) const
{
    // The Colour/Dimmer palettes under this effect, before the next one.
    colours.clear();
    dimmer = -1.0;
    Scene *scene = qobject_cast<Scene *>(m_doc->function(m_sceneId));
    if (scene == nullptr)
        return;
    const QList<quint32> pals = scene->runtimePalettes();
    if (m_script.flies())
    {
        QList<QLCPalette *> of;
        ballLook(m_doc, pals, m_effectPaletteId, of, dimmer);
        for (const QLCPalette *p : std::as_const(of))
            colours << p->colorValue();
        return;
    }
    bool underThis = false;
    foreach (quint32 pid, pals)
    {
        QLCPalette *p = m_doc->palette(pid);
        if (p == nullptr)
            continue;
        if (p->type() == QLCPalette::Effect)
            underThis = (pid == m_effectPaletteId);
        else if (underThis && p->type() == QLCPalette::Color)
            colours.append(p->colorValue());
        else if (underThis && p->type() == QLCPalette::Dimmer)
            dimmer = p->value().toDouble() / 255.0;
    }
}

void EffectInstance::ballLook(const Doc *doc, const QList<quint32> &pals, quint32 effectPaletteId,
                              QList<QLCPalette *> &colours, double &dimmer)
{
    /* The look's Colours and Dimmer are the ball's wherever they stand
       (QLCPalette::effectOwnsLook()): those under it, else those over every
       effect. Another effect's own are left to that one. */
    QList<QLCPalette *> under, over;
    double underDimmer = -1.0, overDimmer = -1.0;
    bool first = true, mine = false;
    for (quint32 pid : pals)
    {
        QLCPalette *p = doc->palette(pid);
        if (p == nullptr)
            continue;
        if (p->type() == QLCPalette::Effect)
        {
            first = false;
            mine = pid == effectPaletteId;
        }
        else if (!first && !mine)
            continue;
        else if (p->type() == QLCPalette::Color)
            (mine ? under : over) << p;
        else if (p->type() == QLCPalette::Dimmer)
            (mine ? underDimmer : overDimmer) = p->value().toDouble() / 255.0;
    }
    colours = under.isEmpty() ? over : under;
    dimmer = underDimmer >= 0.0 ? underDimmer : overDimmer;
}

void EffectInstance::sceneLookColours(Doc *doc, quint32 sceneId, quint32 effectPaletteId,
                                      QList<QColor> &colours, double &dimmer, bool *haveDimmer)
{
    QList<QLCPalette *> palettes;
    sceneLookPalettes(doc, sceneId, effectPaletteId, palettes, dimmer, haveDimmer);
    colours.clear();
    for (const QLCPalette *p : std::as_const(palettes))
        colours << p->colorValue();
}

void EffectInstance::sceneLookPalettes(Doc *doc, quint32 sceneId, quint32 effectPaletteId,
                                       QList<QLCPalette *> &colours, double &dimmer, bool *haveDimmer)
{
    /* The same rule the scene paints by (QLCPalette::isEffectScoped()): the
       Colour/Dimmer under this effect are its own; with none of its own it
       takes the look's static ones -- never another effect's. Read top to
       bottom, the lowest dimmer wins. */
    QList<QLCPalette *> ownColors;     // colours under this effect, its own
    QList<QLCPalette *> baseColors;    // the look's static colours (fallback)
    double ownDimmer = -1.0, baseDimmer = -1.0;
    if (Scene *scene = qobject_cast<Scene *>(doc->function(sceneId)))
    {
        const QList<quint32> pals = scene->runtimePalettes();
        if (QLCPalette::effectOwnsLook(doc->palette(effectPaletteId)))
        {
            ballLook(doc, pals, effectPaletteId, colours, dimmer);
            if (haveDimmer != nullptr)
                *haveDimmer = dimmer >= 0.0;
            dimmer = dimmer >= 0.0 ? dimmer : 1.0;
            return;
        }
        bool underThis = false;
        foreach (quint32 pid, pals)
        {
            QLCPalette *p = doc->palette(pid);
            if (!p)
                continue;
            if (p->type() == QLCPalette::Effect)
            {
                underThis = (pid == effectPaletteId);
                continue;
            }
            if (p->type() != QLCPalette::Color && p->type() != QLCPalette::Dimmer)
                continue;
            const bool scoped = QLCPalette::isEffectScoped(doc, pals, pid);
            if (scoped && !underThis)
                continue;                       // another effect's
            if (p->type() == QLCPalette::Color)
                (scoped ? ownColors : baseColors).append(p);
            else
                (scoped ? ownDimmer : baseDimmer) = p->value().toDouble() / 255.0;
        }
    }
    colours = ownColors.isEmpty() ? baseColors : ownColors;
    const bool have = ownDimmer >= 0.0 || baseDimmer >= 0.0;
    dimmer = have ? (ownDimmer >= 0.0 ? ownDimmer : baseDimmer) : 1.0;
    if (haveDimmer != nullptr)
        *haveDimmer = have;
}

void EffectInstance::lookColours(QList<QColor> &colours, double &dimmer, bool *haveDimmer) const
{
    sceneLookColours(m_doc, m_sceneId, m_effectPaletteId, colours, dimmer, haveDimmer);
    // Colour 1's hue turned by a live override (a VC control).
    if (!m_overrides.isEmpty())
    {
        auto hue = m_overrides.constFind(hueOverrideKey());
        if (hue != m_overrides.constEnd())
        {
            const double h = qBound(0.0, hue.value(), 1.0);
            if (colours.isEmpty())
                colours << QColor::fromHsvF(h, 1.0, 1.0);
            else
            {
                const QColor c = colours.first();
                colours[0] = QColor::fromHsvF(h, c.hsvSaturationF() > 0 ? c.hsvSaturationF() : 1.0,
                                              c.valueF() > 0 ? c.valueF() : 1.0);
            }
        }
    }
}

void EffectInstance::handLookPerHead(const QList<EffectCell> &cells, bool rebuild)
{
    QList<QLCPalette *> palettes;
    double dimmer = 1.0;
    sceneLookPalettes(m_doc, m_sceneId, m_effectPaletteId, palettes, dimmer);
    /* Colour 1 with its hue turned by a control is no longer its palette:
       the plain colour lookColours() makes of it. */
    QColor turned;
    if (m_overrides.contains(hueOverrideKey()))
    {
        QList<QColor> colours;
        lookColours(colours, dimmer);
        turned = colours.value(0);
        if (palettes.isEmpty())
            palettes << nullptr;
    }

    QStringList now;
    now << (turned.isValid() ? turned.name() : QString());
    for (const QLCPalette *p : std::as_const(palettes))
        if (p != nullptr)
            now << p->strValue1() + QLatin1Char(' ') + p->colourSource();
    if (!rebuild && now == m_lookPerHead)
        return;
    m_lookPerHead = now;

    struct Colour { QColor rgb, wauv; ColourMatch::XY source; };
    QVector<Colour> colours;
    for (int k = 0; k < palettes.size(); ++k)
    {
        const QLCPalette *p = palettes.at(k);
        Colour c;
        if (k == 0 && turned.isValid())
        {
            c.rgb = turned;
            c.wauv = QColor(Qt::black);
        }
        else
        {
            c.rgb = p->rgbValue();
            c.wauv = p->wauvValue();
            if (!p->colourSource().isEmpty())
                c.source = ColourMatch::parseSource(p->colourSource());
        }
        colours << c;
    }

    QJSEngine *engine = m_script.engine();
    // The same for every head of a mode: worked out once each.
    QHash<QPair<const void *, int>, QJSValue> known;
    for (int i = 0; i < cells.size() && i < m_cellObjects.size(); ++i)
    {
        const auto facts = m_facts.constFind(cells.at(i).fixtureId);
        if (m_cellObjects.at(i).isUndefined() || facts == m_facts.constEnd() || facts->fixture == nullptr)
            continue;
        const int head = qMax(0, cells.at(i).head);
        const QPair<const void *, int> key(facts->mode, head);
        auto it = known.constFind(key);
        if (it == known.constEnd())
        {
            QJSValue look = engine->newArray(uint(colours.size()));
            for (int k = 0; k < colours.size(); ++k)
            {
                const ColourMatch::HeadColour h = ColourMatch::headColour(
                    facts->fixture, head, colours.at(k).rgb, colours.at(k).wauv, colours.at(k).source);
                QJSValue c = colorToJS(engine, QColor(h.r, h.g, h.b));
                if (h.w >= 0)
                    c.setProperty("w", h.w);
                if (h.a >= 0)
                    c.setProperty("a", h.a);
                if (h.uv >= 0)
                    c.setProperty("uv", h.uv);
                look.setProperty(uint(k), c);
            }
            it = known.insert(key, look);
        }
        m_cellObjects[i].setProperty("look", it.value());
    }
}

QList<EffectInstance::DmxWrite> EffectInstance::wledDeviceWrites() const
{
    QList<DmxWrite> out;
    if (m_wledEffect.isEmpty())
        return out;
    QList<QColor> colours;
    double dimmer = 1.0;
    lookColours(colours, dimmer);
    auto param = [this](const char *name, int fallback) {
        return qBound(0, qRound(m_paramValues.value(QLatin1String(name), fallback)), 255);
    };
    /* Its speed is the device's: the look's Speed setting, times the rate
       it runs at -- on the main clock or a speed master, the master's tempo
       over 120 BPM (its tap, rate fader and pause move it; paused, WLED's
       slowest); off one, the look's Own speed. Both were read only by the
       port's clock, which a look of WLEDs alone never runs (UX-68). */
    double speedRate = 1.0;
    {
        const int assignment = speedAssignment();
        double pos = 0, bpm = 0;
        if (assignment != SpeedMasters::Free && assignment != SpeedMasters::Inherit
            && m_doc->speedMasters()->clockFor(assignment, &pos, &bpm))
            speedRate = qMax(0.0, bpm) / SpeedMasters::ReferenceBpm;
        else if (QLCPalette *pal = m_doc->palette(m_effectPaletteId))
        {
            const QMap<QString, double> &pp = pal->effectParamValues();
            auto it = pp.constFind(QStringLiteral("__ownRate"));
            if (it != pp.constEnd() && it.value() > 0)
                speedRate = it.value();
        }
    }
    const int deviceSpeed = qBound(0, qRound(double(param("speed", 128)) * speedRate), 255);
    for (quint32 fid : lookFixtureIds())
    {
        Fixture *fx = m_doc->fixture(fid);
        if (!WledFixture::runsEffects(fx))
            continue;
        const int effect = WledFixture::effectValue(fx, m_wledEffect);
        if (effect < 0)
            continue;                       // its firmware's list lacks it
        auto put = [&](const QString &channel, int value, bool replace) {
            const int ch = WledFixture::channel(fx, channel);
            if (ch < 0)
                return;
            DmxWrite w;
            w.universeId = int(fx->universe());
            w.addr = int(fx->address()) + ch;
            w.value = uchar(qBound(0, value, 255));
            w.fixtureId = fid;
            w.channel = quint32(ch);
            w.replace = replace;
            out << w;
        };
        // Settings, not levels: they replace whatever the scene has.
        put(QStringLiteral("Effect"), effect, true);
        put(QStringLiteral("Effect Speed"), deviceSpeed, true);
        put(QStringLiteral("Effect Intensity"), param("intensity", 128), true);
        put(QStringLiteral("Palette"), param("palette", 0), true);
        // Its own freeze bit is the run's to set (endDeviceRun()), not the setting's.
        put(QStringLiteral("Effect Option"), param("option", 0) & ~WledFixture::kFreezeOption, true);
        static const char *const names[3][3] = {
            { "Red", "Green", "Blue" },
            { "Secondary Red", "Secondary Green", "Secondary Blue" },
            { "Tertiary Red", "Tertiary Green", "Tertiary Blue" } };
        for (int k = 0; k < 3; ++k)
        {
            const QColor c = colours.value(k, k == 0 ? QColor(Qt::white) : QColor(Qt::black));
            put(QLatin1String(names[k][0]), c.red(), true);
            put(QLatin1String(names[k][1]), c.green(), true);
            put(QLatin1String(names[k][2]), c.blue(), true);
        }
        // Its brightness is a level: the look's dimmer through the scene's
        // fade, merged with the scene's own (HTP).
        put(QStringLiteral("Master Dimmer"), qRound(255.0 * dimmer * double(envelopeFor(fid, -1))), false);
    }
    return out;
}

void EffectInstance::endDeviceRun(QList<DmxWrite> &device, bool release) const
{
    // Release: they let go too -- the look's own values (or what is under
    // it) come back on their channels.
    if (release)
    {
        device.clear();
        return;
    }
    /* Hold: the last settings stay. A WLED on its own API is also told to
       freeze (WledFixture::kFreezeOption), so the frame it is on stays --
       over DMX there is no such thing, and it runs on. */
    for (DmxWrite &w : device)
    {
        Fixture *fx = m_doc->fixture(w.fixtureId);
        if (WledFixture::canFreeze(fx)
            && int(w.channel) == WledFixture::channel(fx, QStringLiteral("Effect Option")))
            w.value = uchar(w.value | WledFixture::kFreezeOption);
    }
}

QString EffectInstance::error() const
{
    if (m_script.isValid())
        return QString();
    QLCPalette *pal = m_doc->palette(m_effectPaletteId);
    if (pal == nullptr)
        return QStringLiteral("the look is gone");
    if (pal->scriptPath().isEmpty())
        return QStringLiteral("no effect is chosen");
    return m_script.lastError().isEmpty() ? QStringLiteral("its script did not load")
                                          : m_script.lastError();
}

float EffectInstance::envelopeFor(quint32 fid, int head) const
{
    // Leaving by a transition: each cell goes when it reaches it.
    if (m_fadingOut && m_transitionOut.isActive())
    {
        const qint64 el = qMax<qint64>(0, nowMs() - m_fadeOutStartMs);
        return float(1.0 - m_transitionOut.progress(m_transitionMapOut.place(fid, head), uint(el)));
    }
    // Arriving by one: each cell comes when it reaches it.
    if (!m_fadingOut && m_sceneRunning && m_transitionIn.isActive() && !m_script.flies())
        return float(m_transitionIn.progress(m_transitionMapIn.place(fid, head), m_sceneElapsed));
    return m_envelope;
}

QJSValue EffectInstance::buildParamsObject() const
{
    QJSValue obj = m_script.engine()->newObject();

    // Scalar params
    for (auto it = m_paramValues.constBegin(); it != m_paramValues.constEnd(); ++it)
        obj.setProperty(it.key(), it.value());
    // The pad's beam angle for this run, over the look's.
    if (m_isFollowSpot && m_followPad.beamDeg > 0.0)
        obj.setProperty(FollowSpotFraming::beamKey(), m_followPad.beamDeg);

    // Determine which params are path-typed so we can emit JS arrays for them
    // (and which are pictures, handed over decoded)
    QSet<QString> pathParams, imageParams;
    for (const EffectScript::ParamDef &d : m_script.paramDefs())
    {
        if (d.type == QLatin1String("path"))
            pathParams.insert(d.name);
        else if (d.type == QLatin1String("image"))
            imageParams.insert(d.name);
    }

    // String/path params
    for (auto it = m_stringParamValues.constBegin(); it != m_stringParamValues.constEnd(); ++it)
    {
        if (pathParams.contains(it.key()))
        {
            // Parse [[x,y], ...] JSON → JS array of 2-element arrays
            QJsonDocument jdoc = QJsonDocument::fromJson(it.value().toUtf8());
            QJSValue arr = m_script.engine()->newArray();
            int idx = 0;
            if (jdoc.isArray())
            {
                for (const QJsonValue &v : jdoc.array())
                {
                    if (!v.isArray() || v.toArray().size() < 2) continue;
                    QJSValue pair = m_script.engine()->newArray(2);
                    pair.setProperty(0, v.toArray()[0].toDouble());
                    pair.setProperty(1, v.toArray()[1].toDouble());
                    arr.setProperty(idx++, pair);
                }
            }
            arr.setProperty("length", idx);
            obj.setProperty(it.key(), arr);
        }
        else if (imageParams.contains(it.key()))
        {
            obj.setProperty(it.key(), imageParamObject(it.key(), it.value()));
        }
        else
        {
            obj.setProperty(it.key(), it.value());
        }
    }

    return obj;
}

QJSValue EffectInstance::imageParamObject(const QString &name, const QString &value) const
{
    ImageParam &ip = m_imageParams[name];
    // The same text (usually the very same string, shared): the same object.
    if (!ip.js.isUndefined() && (ip.value.constData() == value.constData() || ip.value == value))
        return ip.js;
    ip.value = value;
    ip.js = QJSValue(QJSValue::NullValue);
    QSharedPointer<const MatrixImage::Frames> f = MatrixImage::decode(value);
    if (f.isNull())
        return ip.js;
    QJSValue o = MatrixImage::toScript(m_script.engine(), *f);
    ip.js = o;
    return ip.js;
}

QJSValue EffectInstance::buildDataChannelsObject() const
{
    QJSValue obj = m_script.engine()->newObject();
    const QStringList subscribed = m_script.dataChannelKeys();
    for (auto it = m_dataChannels.constBegin(); it != m_dataChannels.constEnd(); ++it)
    {
        if (!subscribed.isEmpty() && !subscribed.contains(it.key()))
            continue; // skip unsubscribed channels
        QJSValue chObj = m_script.engine()->newObject();
        const QVariantMap &vm = it.value();
        for (auto vit = vm.constBegin(); vit != vm.constEnd(); ++vit)
            chObj.setProperty(vit.key(), m_script.engine()->toScriptValue(vit.value()));
        obj.setProperty(it.key(), chObj);
    }
    return obj;
}

namespace IntentKey
{
/* The keys an intent may carry, each in its own place. The host reads an
   answer's own keys once into an array of these, so asking for one is an
   index and not a walk of the names the answer did have: it asks thirty
   times a head, and a step rig has 6,144 heads a tick. */
enum Key { R, G, B, W, A, UV, Dimmer, Level, Pan, Tilt, PanSpin, TiltSpin,
           AimX, AimY, AimZ, Zoom, Focus, Iris, Frost, Gobo, Pattern,
           ShutterOpen, StrobeRate, Strobe, Mix, Count };

/** @p name's place, or -1 for a key the host knows nothing of (which it
 *  ignores, as it always has). By its length and then its letters, not a
 *  hash: a million names a tick on a step rig, and hashing each one was a
 *  tenth of reading the answers (callgrind, firespreadperf). */
static int of(QStringView n)
{
    auto is = [&n](const char16_t *s) { return n == QStringView(s); };
    switch (n.size())
    {
    case 1:
        switch (n.at(0).unicode())
        {
        case u'r': return R;
        case u'g': return G;
        case u'b': return B;
        case u'w': return W;
        case u'a': return A;
        default:   return -1;
        }
    case 2:
        return is(u"uv") ? UV : -1;
    case 3:
        if (is(u"mix")) return Mix;
        return is(u"pan") ? Pan : -1;
    case 4:
        if (is(u"tilt")) return Tilt;
        if (is(u"aimX")) return AimX;
        if (is(u"aimY")) return AimY;
        if (is(u"aimZ")) return AimZ;
        if (is(u"zoom")) return Zoom;
        if (is(u"iris")) return Iris;
        if (is(u"gobo")) return Gobo;
        return -1;
    case 5:
        if (is(u"level")) return Level;
        if (is(u"focus")) return Focus;
        if (is(u"frost")) return Frost;
        return -1;
    case 6:
        if (is(u"dimmer")) return Dimmer;
        return is(u"strobe") ? Strobe : -1;
    case 7:
        if (is(u"panSpin")) return PanSpin;
        if (is(u"pattern")) return Pattern;
        return -1;
    case 8:
        return is(u"tiltSpin") ? TiltSpin : -1;
    case 10:
        return is(u"strobeRate") ? StrobeRate : -1;
    case 11:
        return is(u"shutterOpen") ? ShutterOpen : -1;
    default:
        return -1;
    }
}
}

bool EffectInstance::isPackedAnswer(const QJSValue &answer)
{
    return answer.isObject() && !answer.isArray()
           && answer.property(QStringLiteral("keys")).isArray()
           && answer.property(QStringLiteral("values")).isObject();
}

EffectInstance::PackedAnswers EffectInstance::packedAnswers(const QJSValue &answer) const
{
    PackedAnswers p;
    if (!isPackedAnswer(answer))
        return p;
    const QJSValue keys = answer.property(QStringLiteral("keys"));
    const int nKeys = keys.property(QStringLiteral("length")).toInt();
    if (nKeys <= 0 || nKeys > 64)
        return p;
    const QJSValue values = answer.property(QStringLiteral("values"));
    const QJSValue buffer = values.property(QStringLiteral("buffer"));
    // A Float64Array: 8 bytes an element (a plain Array has no buffer).
    if (values.property(QStringLiteral("BYTES_PER_ELEMENT")).toInt() != int(sizeof(double))
        || !buffer.isObject())
        return p;
    p.bytes = m_script.engine()->fromScriptValue<QByteArray>(buffer);
    // The answer's own words: whole numbers that fit, or it is no answer.
    const double at0 = values.property(QStringLiteral("byteOffset")).toNumber();
    const double many = values.property(QStringLiteral("length")).toNumber();
    if (!(at0 >= 0 && at0 <= p.bytes.size() && many >= 0 && many <= p.bytes.size()))
        return p;
    const qint64 offset = qint64(at0);
    const qint64 count = qint64(many);
    if (offset % qint64(sizeof(double)) != 0
        || offset > p.bytes.size() || count > (p.bytes.size() - offset) / qint64(sizeof(double)))
        return p;
    for (int k = 0; k < nKeys; ++k)
        p.places.append(IntentKey::of(keys.property(quint32(k)).toString()));
    p.rows = int(count / nKeys);
    const char *at = p.bytes.constData() + offset;
    if (reinterpret_cast<quintptr>(at) % alignof(double) != 0)
    {
        // Not where a double may be read from: copied once to where it may.
        p.aligned.resize(count);
        std::memcpy(p.aligned.data(), at, size_t(count) * sizeof(double));
        p.values = p.aligned.constData();
    }
    else
        p.values = reinterpret_cast<const double *>(at);
    p.valid = true;
    return p;
}

int EffectInstance::intentKeyPlace(QStringView name)
{
    return IntentKey::of(name);
}

int EffectInstance::intentKeyCount()
{
    return IntentKey::Count;
}

QList<uchar> EffectInstance::patternSlots(const QLCFixtureMode *mode, quint32 &channel)
{
    QList<uchar> out;
    if (mode == nullptr)
        return out;
    /* The pattern channel: one named for its patterns, else a gobo wheel
       (some laser definitions file their patterns as gobos). */
    static const QRegularExpression named(QStringLiteral("pattern|graphic|figure|shape"),
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression notOne(QStringLiteral("\\b(off|blackout|blank|no pattern|sound|music|audio|auto|random)\\b"),
                                           QRegularExpression::CaseInsensitiveOption);
    const QList<QLCChannel *> chans = mode->channels();
    int pick = -1;
    for (int c = 0; c < chans.size() && pick < 0; ++c)
        if (chans.at(c) != nullptr && named.match(chans.at(c)->name()).hasMatch())
            pick = c;
    for (int c = 0; c < chans.size() && pick < 0; ++c)
        if (chans.at(c) != nullptr && chans.at(c)->group() == QLCChannel::Gobo
            && chans.at(c)->preset() == QLCChannel::GoboWheel)
            pick = c;
    if (pick < 0)
        return out;
    for (QLCCapability *cap : chans.at(pick)->capabilities())
    {
        if (cap->preset() == QLCCapability::GoboShakeMacro || cap->preset() == QLCCapability::GoboMacro
            || notOne.match(cap->name()).hasMatch())
            continue;
        out << cap->middle();
    }
    channel = quint32(pick);
    return out;
}

QList<EffectInstance::DmxWrite>
EffectInstance::parseIntents(const QJSValue &intents,
                              const QList<EffectInstance::EffectCell> &cells,
                              const OwnLook *own) const
{
    QList<DmxWrite> writes;
    /* As many as the LAST tick made: a step rig's 18,000 writes grown from
       nothing is a megabyte of copying a tick, and a high-water mark would
       claim that much again on every dark tick. */
    writes.reserve(m_writeHint);
    m_lastIntentDeg.clear();

    /* The places an answer's keys go, made ONCE for the tick and only the
       places the last answer used put back: a fresh row of them a head cost
       an unreached head more than reading it (firespreadperf). Each held as
       its number (what every reader below asks of it), not as a handle on
       the script's value. */
    IntentValue said[IntentKey::Count];
    QVarLengthArray<int, 12> saidPlaces;
    auto put = [&said, &saidPlaces](int place, double v) {
        if (!said[place].set)
            saidPlaces.append(place);
        said[place].set = true;
        said[place].v = v;
    };

    /* Answers as numbers (EFFECTSCRIPT_API.md "Answers as numbers"): one
       Float64Array, a row a head, a column a key, NaN for a key a head does
       not give. Read as one block of memory, not an object a head. */
    const PackedAnswers packed = packedAnswers(intents);
    const int stride = packed.places.size();

    int len = packed.valid ? qMin(packed.rows, int(cells.size()))
                           : qMin(intents.property("length").toInt(), cells.size());
    /* A wave that starts head after head (runTick()): what is written for a
       head it has not reached says so -- the tail of the wave before it keeps
       that head till then (EffectScriptRunner::publishWrites()). */
    int stamped = 0;
    auto stampStage = [&](int cell) {
        const char stage = cell >= 0 && cell < m_cellStage.size() ? m_cellStage.at(cell) : char(CellPlaying);
        if (stage != CellPlaying)
            for (int k = stamped; k < writes.size(); ++k)
            {
                writes[k].waiting = stage == CellWaiting;
                writes[k].ended = stage == CellEnded;
            }
        stamped = int(writes.size());
    };
    for (int i = 0; i < len; ++i)
    {
        stampStage(i - 1);
        for (int place : saidPlaces)
            said[place] = IntentValue();
        saidPlaces.clear();
        bool anyKey = false;
        if (packed.valid)
        {
            const double *row = packed.values + qsizetype(i) * stride;
            for (int k = 0; k < stride; ++k)
            {
                if (std::isnan(row[k]))
                    continue;
                anyKey = true;
                if (packed.places.at(k) >= 0)
                    put(packed.places.at(k), row[k]);
            }
        }
        else
        {
            QJSValue intent = intents.property(i);
            if (!intent.isObject())
                continue;
            /* Its own keys, read once into their places: asking each answer
               for every key it might have, head after head, was most of what
               reading them cost -- an answer usually has three. */
            QJSValueIterator kit(intent);
            while (kit.hasNext())
            {
                kit.next();
                anyKey = true;
                const int place = IntentKey::of(kit.name());
                if (place < 0)
                    continue;
                const QJSValue v = kit.value();
                if (!v.isUndefined())
                    put(place, v.toNumber());
                else if (said[place].set)
                    said[place] = IntentValue();     // said twice, the last undefined
            }
        }
        /* The effect's own Colour and Dimmer (an effect that doesn't take
           the look's colours: a ballyhoo, a gobo chase), on every answer
           that doesn't give its own (runTick() works them out). */
        if (own != nullptr)
        {
            if (!own->colours.isEmpty() && !said[IntentKey::R].set
                && !said[IntentKey::G].set && !said[IntentKey::B].set)
            {
                /* A "level" brightens and dims what is on the head; with
                   the effect's own colour put on it here, that colour IS
                   what is on it: scaled by the level, which then goes (a
                   level beside a colour is not read, and the head stayed
                   at full: a follow spot's floor light, a chase). */
                double lv = 1.0;
                if (said[IntentKey::Level].set && !said[IntentKey::Dimmer].set)
                {
                    lv = qBound(0.0, said[IntentKey::Level].v, 1.0);
                    said[IntentKey::Level] = IntentValue();
                }
                const QColor &c = own->colours.first();
                put(IntentKey::R, qRound(c.red() * lv));
                put(IntentKey::G, qRound(c.green() * lv));
                put(IntentKey::B, qRound(c.blue() * lv));
                anyKey = true;
            }
            /* Catch's answer is a share of the light's level: of the
               effect's own Dimmer too. */
            if (own->dimmer >= 0.0 && m_script.wantsCaught()
                && (said[IntentKey::Dimmer].set || said[IntentKey::Level].set))
            {
                const int place = said[IntentKey::Dimmer].set ? IntentKey::Dimmer : IntentKey::Level;
                put(place, qBound(0.0, said[place].v, 1.0) * own->dimmer);
            }
            else if (own->dimmer >= 0.0 && !said[IntentKey::Dimmer].set)
            {
                put(IntentKey::Dimmer, own->dimmer);
                anyKey = true;
            }
        }
        /* An answer that says nothing (Fire Spread's head the front has not
           reached: left to what is under it) writes nothing: nothing below
           reads a key it does not have. Asking the head for its channels
           first was most of a spread's reading while thousands waited. */
        if (!anyKey)
            continue;
        auto iv = [&said](int key) -> const IntentValue & { return said[key]; };

        const EffectCell &cell = cells.at(i);
        quint32 fid  = cell.fixtureId;
        int     head = cell.head;
        /* This cell's, by the transition. An answer that goes over what is
           under it by a share takes that share down with it (layOver()),
           not its own light: that would go dark on its way out. */
        const float out = envelopeFor(fid, head);
        const bool flies = m_script.flies();
        const float envelope = flies ? 1.0f : out;
        /* The fixture and its facts as buildFixturesArray() read them: the
           same cells, so the same fixture, and not a Doc look-up a head. */
        const auto facts = m_facts.constFind(fid);
        Fixture *fxi = facts != m_facts.constEnd() ? facts->fixture : m_doc->fixture(fid);
        /* Unpatched fixtures too: their channels are inert (no address, no
           DMX), and what the effect would do goes to the fixture for the rig
           view -- a look on the inventory can be seen before it is patched. */
        if (!fxi || !fxi->fixtureMode())
            continue;
        // The set of channels this CELL owns: just this head's channels for a
        // multi-head/pixel fixture, or the whole fixture for a single-head one.
        // Colour + colour-scaled-dimmer writes target only these, so a pixel
        // effect lights individual pixels instead of the entire fixture.
        // Read off the mode once a fixture (FixtureFacts::headChannels).
        const bool haveHeadChannels = facts != m_facts.constEnd()
                                      && head >= 0 && head < facts->headChannels.size();
        QList<quint32> ownChannels;
        if (!haveHeadChannels)
        {
            const QVector<QLCFixtureHead> &mh = fxi->fixtureMode()->heads();
            if (head >= 0 && head < mh.size())
                ownChannels = mh.at(head).channels();
            if (ownChannels.isEmpty())
                for (quint32 c = 0; c < fxi->channels(); ++c) ownChannels << c;
        }
        const QList<quint32> &headChannels =
            haveHeadChannels ? facts->headChannels.at(head) : ownChannels;

        /* "mix": this answer is only that far over what is under it, 0 none
           of it and 1 all (a ring that comes over a wash and goes again).
           Its dimmer is then a level of its own, not a share of the look's:
           what it goes over has the look's. */
        const IntentValue &mixVal = iv(IntentKey::Mix);
        const bool mixed = !mixVal.isUndefined();
        const float mix = mixed ? qBound(0.0f, float(mixVal.toNumber()), 1.0f) : 1.0f;
        const int mixFrom = int(writes.size());

        /* Its mode, address and id once a cell: a head's answer asks for
           each of them a dozen times and more, and a step rig has 6,144. */
        const QLCFixtureMode *mode = fxi->fixtureMode();
        const int addrBase = int(fxi->address());
        const quint32 fxid = fxi->id();
        int uniIdx = (int)fxi->universe();

        // Track the pan/tilt degrees this fixture is driven to so the runner can
        // persist them for followMode = "lastPosition" handoff between scenes.
        QPointF spotDeg;
        bool spotPan = false, spotTilt = false;

        // Resolve pan/tilt degrees from either a world-space aim intent
        // (aimX/aimY/aimZ, absolute metres) solved per-fixture by the shared
        // AimSolver — the same geometry the Aim palette uses, so a beam points
        // the same way in Edit and Run — or from explicit pan/tilt degrees.
        // Explicit angles win when both are present.
        bool  havePan = false, haveTilt = false;
        float panDeg  = 0.0f,  tiltDeg  = 0.0f;
        /* An arm of a multi-arm fixture is its own cell and points on its
           own: solved from where it is, written to its own pan and tilt.
           Written to every head, the last arm's answer moved them all.
           Its arms are in its facts (AimSolver::arms(), read once). */
        const int armHead = (facts != m_facts.constEnd() ? facts->arms.contains(head)
                                                         : AimSolver::isArm(fxi, head)) ? head : -1;

        const IntentValue &axVal = iv(IntentKey::AimX);
        const IntentValue &ayVal = iv(IntentKey::AimY);
        if (!axVal.isUndefined() && !ayVal.isUndefined())
        {
            float az = iv(IntentKey::AimZ).isUndefined()
                       ? 0.0f : (float)iv(IntentKey::AimZ).toNumber();
            QVector3D world((float)axVal.toNumber(), (float)ayVal.toNumber(), az);
            float pd = 0.0f, td = 0.0f;
            const GroupHead member(fid, armHead);
            if (flies ? followBall(member, world, pd, td) : AimSolver::aimDegrees(m_doc, member, world, pd, td))
            {
                panDeg = pd; tiltDeg = td;
                havePan = true; haveTilt = true;
            }
        }

        const IntentValue &panVal = iv(IntentKey::Pan);
        if (!panVal.isUndefined())  { panDeg  = (float)panVal.toNumber();  havePan  = true; }
        const IntentValue &tiltVal = iv(IntentKey::Tilt);
        if (!tiltVal.isUndefined()) { tiltDeg = (float)tiltVal.toNumber(); haveTilt = true; }

        /* Free rotation: "clockwise at 40%" as this head's own DMX
           (FreeRotation) -- a channel of its own, or a band on the pan
           channel, which then spins instead of pointing. Written whole:
           part way to what is under it is another speed, or a position. */
        for (int a = 0; a < 2; ++a)
        {
            const IntentValue &sv = iv(a == 0 ? IntentKey::PanSpin : IntentKey::TiltSpin);
            if (sv.isUndefined())
                continue;
            const auto facts = m_facts.constFind(fid);
            if (facts == m_facts.constEnd() || head < 0 || head >= facts->spin.size())
                continue;
            const FreeRotation::Spin &sp = facts->spin.at(head)[a];
            const int v = sp.value(sv.toNumber());
            if (v < 0)
                continue;                   // a band stopping: it points instead
            if (sp.band)
            {
                // It spins rather than points: no position on that channel.
                if (a == 0) havePan = false;
                else haveTilt = false;
            }
            DmxWrite w{uniIdx, addrBase + (int)sp.channel, uchar(v), fxid, sp.channel};
            w.snap = true;
            writes.append(w);
        }

        // Pan
        if (havePan)
        {
            spotDeg.setX(panDeg); spotPan = true;
            const QList<SceneValue> svs = fxi->positionToValues(QLCChannel::Pan, panDeg, false, armHead);
            for (const SceneValue &sv : svs)
                writes.append({uniIdx, addrBase + (int)sv.channel, sv.value, fxid, sv.channel});
        }

        // Tilt
        if (haveTilt)
        {
            spotDeg.setY(tiltDeg); spotTilt = true;
            const QList<SceneValue> svs = fxi->positionToValues(QLCChannel::Tilt, tiltDeg, false, armHead);
            for (const SceneValue &sv : svs)
                writes.append({uniIdx, addrBase + (int)sv.channel, sv.value, fxid, sv.channel});
        }

        if (spotPan || spotTilt)
        {
            // Preserve the untouched axis from any prior known position so a
            // pan-only or tilt-only intent doesn't zero the other axis.
            QPointF prev = m_lastIntentDeg.value(fid, m_lastSpotIn.value(fid));
            if (spotPan)  prev.setX(spotDeg.x());
            if (spotTilt) prev.setY(spotDeg.y());
            m_lastIntentDeg[fid] = prev;
        }

        // Dimmer — treated as an intensity *multiplier* (0..1) on the fixture's
        // scene-assigned brightness, NOT an absolute level.  This lets a candle
        // (or any intensity effect) flicker AROUND the base a Dimmer/Colour look
        // sets, keeping the look's colour, and works on any fixture:
        //   • master-dimmer fixtures  → scale the master intensity channel
        //   • colour-only fixtures    → scale the scene's R/G/B (its colour)
        // Written REPLACE so the effect can dip the value BELOW the scene base
        // (HTP could only push it up).  Per-fixture phase (script `spread`) makes
        // fixtures flicker independently rather than in unison.
        const IntentValue &dimVal = iv(IntentKey::Dimmer);
        /* Catch's is a share of whatever level the light has, as "level" is:
           it fades with its cue by itself (depthOfShare()). Where the look
           sets that level, and it can be read there (see "level" below);
           else a dimmer like any other's. */
        auto ofItsLevel = [this, fxi, fid](quint32 c) {
            if (!m_script.wantsCaught() || !hasSceneBaseValue(fid, c))
                return false;
            const QLCChannel *ch = fxi->channel(c);
            return fxi->forcedHTPChannels().contains(int(c))
                   || (ch != nullptr && ch->group() == QLCChannel::Intensity
                       && !fxi->forcedLTPChannels().contains(int(c)));
        };
        // An intent that brings its own colour (a rainbow's hue) and a dimmer
        // on a fixture with no master dimmer: the dimmer dims THAT colour.
        // Scaling the emitters from the look's base instead put every one --
        // white too -- at full under the hue, and a rainbow came out white.
        const bool carriesColour = !iv(IntentKey::R).isUndefined() || !iv(IntentKey::G).isUndefined()
                                || !iv(IntentKey::B).isUndefined() || !iv(IntentKey::W).isUndefined();
        /* A script that plays the look's palettes says what colour the head
           is, black too (a Black step is dark, a white-LED one is no red):
           never "nothing, leave the head to the look". */
        const bool saysBlack = m_script.playsPalettes() || flies;
        float ownColourMul = 1.0f;
        if (!dimVal.isUndefined())
        {
            const float mul = qBound(0.0f, (float)dimVal.toNumber(), 1.0f) * envelope;
            quint32 miCh = fxi->masterIntensityChannel();
            /* No master dimmer, but this head has a dimmer of its own (a mover
               whose definition puts its Dimmer in its head): that is the
               dimmer ("breathe isn't applying to this set"). */
            if (miCh == QLCChannel::invalid())
            {
                const quint32 hd = fxi->channelNumber(QLCChannel::Intensity, QLCChannel::MSB, head);
                const QLCChannel *hc = hd != QLCChannel::invalid() ? fxi->channel(hd) : nullptr;
                if (hc != nullptr && hc->colour() == QLCChannel::NoColour)
                    miCh = hd;
            }
            if (miCh != QLCChannel::invalid())
            {
                // Base from the scene's Dimmer look; full if the scene sets none.
                // A scale, not a set: two dimmer effects on it multiply.
                const uchar base = mixed ? fxi->levelCeiling(miCh)
                                         : sceneBaseValue(fid, miCh, fxi->levelCeiling(miCh));
                const uchar out  = (uchar)qBound(0, (int)qRound(base * mul), 255);
                writes.append({uniIdx, addrBase + (int)miCh,
                               out, fxid, miCh, /*replace=*/true, mul, base});
                writes.last().multiply = ofItsLevel(miCh);
            }
            else if (carriesColour)
            {
                ownColourMul = qBound(0.0f, (float)dimVal.toNumber(), 1.0f);
            }
            else if (mode != nullptr)
            {
                // No master dimmer: dim by scaling THIS head's colour channels.
                for (quint32 c : headChannels)
                {
                    QLCChannel *ch = mode->channel(c);
                    if (ch == nullptr) continue;
                    // Only channels that actually EMIT a colour can stand in for a
                    // dimmer. A colour-WHEEL channel is in the Colour group but its
                    // value is a wheel POSITION (colour() == NoColour) — scaling it
                    // by the dimmer multiplier does not dim anything, it spins the
                    // wheel to an arbitrary slot at flicker rate.
                    const bool isEmitter =
                        (ch->group() == QLCChannel::Intensity ||
                         ch->group() == QLCChannel::Colour) &&
                        ch->colour() != QLCChannel::NoColour;
                    if (!isEmitter) continue;
                    // Default to full so a fixture with no Colour look still
                    // flickers (user choice) rather than staying dark.
                    const uchar base = sceneBaseValue(fid, c, fxi->levelCeiling(c));
                    const uchar out = (uchar)qBound(0, (int)qRound(base * mul), 255);
                    writes.append({uniIdx, addrBase + (int)c,
                                   out, fxid, c, /*replace=*/true, mul, base});
                    writes.last().multiply = ofItsLevel(c);
                }
            }
        }

        /* "level": brighten and dim what is already on this head -- the
           colour the cue or a layer under the effect gives it -- on a head
           with no dimmer (Spotlight Chase with no colour of its own). Each
           emitter is what is under it times the level, never more: an
           emitter the cue has at 0 stays at 0, and no white is added. The
           look's own colour counts as under it too. Not with a dimmer or a
           colour in the same intent. */
        {
            const IntentValue &levelVal = iv(IntentKey::Level);
            if (!levelVal.isUndefined() && dimVal.isUndefined() && !carriesColour
                && mode != nullptr)
            {
                const float level = qBound(0.0f, (float)levelVal.toNumber(), 1.0f);
                const float mul = 1.0f + (level - 1.0f) * envelope;   // none of it while it isn't on
                const QList<int> forcedHTP = fxi->forcedHTPChannels();
                const QList<int> forcedLTP = fxi->forcedLTPChannels();
                for (quint32 c : headChannels)
                {
                    const QLCChannel *ch = mode->channel(c);
                    if (ch == nullptr)
                        continue;
                    const bool isEmitter = (ch->group() == QLCChannel::Intensity
                                            || ch->group() == QLCChannel::Colour)
                                           && ch->colour() != QLCChannel::NoColour;
                    if (!isEmitter)
                        continue;
                    /* What is under it is only there to read on an HTP
                       channel: the universe starts those from 0 each tick.
                       An LTP one (a Colour-group emitter, or one forced LTP)
                       keeps its last value, the effect's own once nothing
                       under it writes it -- times the level each tick, it
                       would run down to 0 and stay there. There the look's
                       own value is scaled, as a dimmer does; with none, it
                       is left as it is. */
                    const bool htp = forcedHTP.contains(int(c))
                        || (ch->group() == QLCChannel::Intensity && !forcedLTP.contains(int(c)));
                    if (!htp && !hasSceneBaseValue(fid, c))
                        continue;
                    const uchar base = sceneBaseValue(fid, c, 0);
                    DmxWrite w{uniIdx, addrBase + (int)c,
                               (uchar)qBound(0, (int)qRound(base * mul), 255), fxid, c,
                               /*replace=*/true, mul, base};
                    w.multiply = htp;
                    writes.append(w);
                }
            }
        }

        // RGB colour channels (additive mixing fixtures)
        int colourWritesBefore = writes.size();
        // Respect the look's master Dimmer on colour output, but ONLY for fixtures
        // with no master intensity channel — dimmered fixtures already carry the
        // look Dimmer on that channel (via the scene base), so scaling colour too
        // would double-dim them.
        const float lookColorMul = flies ? 1.0f :      // (the script's own: palettes.look.ownDimmer)
            (!mixed && fxi->masterIntensityChannel() == QLCChannel::invalid())
                ? (m_lookDimmerOf.isEmpty() ? m_lookDimmer : m_lookDimmerOf.value(fid, m_lookDimmer)) : 1.0f;
        // Write DMX @value onto every channel carrying primary @colour.
        // Returns true if the fixture actually has such an emitter.
        // An intent with a colour in it OWNS its head's colour: written over
        // the look's static colour, not merged highest-wins with it (cyan
        // under a rainbow turned every hue pastel), zeros and all. One that's
        // all black writes nothing and leaves the head to the look.
        // Only while it's on: an effect whose look has stopped (envelope 0)
        // must not hold its heads black over whatever plays there next.
        const bool ownsColour = carriesColour && envelope > 0.0f
            && (saysBlack || iv(IntentKey::R).toInt() > 0 || iv(IntentKey::G).toInt() > 0 || iv(IntentKey::B).toInt() > 0 || iv(IntentKey::W).toInt() > 0);
        auto writeEmitter = [&](QLCChannel::PrimaryColour colour, uchar dmxValRaw) -> bool {
            // Scale colour output by the scene's actuation envelope (so the effect
            // ramps in/holds with the scene) and by the look's master Dimmer.
            const uchar level = (uchar)qBound(0, (int)qRound(dmxValRaw * envelope * lookColorMul * ownColourMul), 255);
            bool matched = false;
            // Only THIS head's channels — so a pixel effect colours one pixel, not
            // the whole (multi-head) fixture.
            for (quint32 c : headChannels)
            {
                if (mode == nullptr) break;
                QLCChannel *ch = mode->channel(c);
                if (ch == nullptr) continue;
                // Accept both Colour-group and Intensity-group (IntensityRed/Green/Blue
                // presets) channels — the fixture definition preset determines which
                // group they land in, but both carry a meaningful colour value.
                bool isColourCh = (ch->colour() == colour) &&
                                  (ch->group() == QLCChannel::Colour ||
                                   ch->group() == QLCChannel::Intensity);
                if (isColourCh)
                {
                    // Under its strobe, where the two share the channel.
                    const uchar dmxVal = fxi->levelToValue(c, level);
                    // Skip zero-value colour writes: they're HTP-merged (replace=false)
                    // so max(base,0) leaves the base untouched — writing them just
                    // churns the fader and, more importantly, keeps an idle frame
                    // looking "busy". Dropping them lets a note effect with nothing
                    // lit produce an EMPTY frame, which the runner uses to idle.
                    if (ownsColour)
                        writes.append({uniIdx, addrBase + (int)c, dmxVal, fxid, c,
                                       /*replace=*/true});
                    else if (dmxVal != 0)
                    {
                        DmxWrite w{uniIdx, addrBase + (int)c, dmxVal, fxid, c};
                        w.htp = true;
                        writes.append(w);
                    }
                    matched = true;   // the emitter exists regardless of this value
                }
            }
            return matched;
        };
        auto writeColour = [&](int prop, QLCChannel::PrimaryColour colour) -> bool {
            const IntentValue &v = iv(prop);
            if (v.isUndefined()) return true; // nothing requested — not a "miss"
            uchar dmxVal = (uchar)qBound(0, v.toInt(), 255);
            return writeEmitter(colour, dmxVal);
        };
        // Map an emitter intent the fixture lacks onto its RGB(W) channels,
        // approximating the missing emitter's hue (per-primary scale 0..1).
        // Also drives White (wMix): RGB intensity is HTP, so if the look's base
        // colour already saturates R/G the boost would be masked — White usually
        // has headroom, so it carries the visible pulse while R/G add the hue.
        auto writeAsRGB = [&](int prop,
                              float rMix, float gMix, float bMix, float wMix) {
            const IntentValue &v = iv(prop);
            if (v.isUndefined()) return;
            uchar amount = (uchar)qBound(0, v.toInt(), 255);
            writeEmitter(QLCChannel::Red,   (uchar)qBound(0, (int)qRound(amount * rMix), 255));
            writeEmitter(QLCChannel::Green, (uchar)qBound(0, (int)qRound(amount * gMix), 255));
            writeEmitter(QLCChannel::Blue,  (uchar)qBound(0, (int)qRound(amount * bMix), 255));
            writeEmitter(QLCChannel::White, (uchar)qBound(0, (int)qRound(amount * wMix), 255));
        };
        /* Whether this head has a red, green or blue emitter for the colour
           asked for: none, and the colour goes to CMY or a wheel below. */
        bool rgbEmitter = writeColour(IntentKey::R, QLCChannel::Red) && !iv(IntentKey::R).isUndefined();
        rgbEmitter = (writeColour(IntentKey::G, QLCChannel::Green) && !iv(IntentKey::G).isUndefined()) || rgbEmitter;
        rgbEmitter = (writeColour(IntentKey::B, QLCChannel::Blue) && !iv(IntentKey::B).isUndefined()) || rgbEmitter;
        // White/Amber/UV: use the discrete emitter if present, otherwise adapt
        // the intent onto RGB(W) so it still works on fixtures that lack it.
        if (!writeColour(IntentKey::W, QLCChannel::White))
            writeAsRGB(IntentKey::W, 1.0f, 1.0f, 1.0f, 0.0f);
        // A colour that says nothing of white means none: the look's white
        // mustn't wash it out on an RGBW head.
        if (ownsColour && iv(IntentKey::W).isUndefined())
            writeEmitter(QLCChannel::White, 0);
        if (!writeColour(IntentKey::A, QLCChannel::Amber))
        {
            // Fixture has no discrete amber emitter.  A colour-only warmth pulse
            // (white/RGB) is HTP-merged, so against a lit scene it can only push
            // channels UP a little and never dim — far too subtle to read as a
            // candle.  Instead express the amber pulse as a BRIGHTNESS flicker on
            // the master dimmer, written with REPLACE semantics so it drives the
            // full range (incl. downward) and the scene's warm colour flickers.
            const IntentValue &av = iv(IntentKey::A);
            quint32 miCh = fxi->masterIntensityChannel();
            if (!av.isUndefined() && miCh != QLCChannel::invalid())
            {
                uchar amt = (uchar)qBound(0, (int)qRound(av.toInt() * envelope), 255);
                writes.append({uniIdx, addrBase + (int)miCh,
                               fxi->levelToValue(miCh, amt),
                               fxid, miCh, /*replace=*/true});
            }
            else
            {
                // No master dimmer either — fall back to the additive colour mix.
                writeAsRGB(IntentKey::A, 1.0f, 0.494f, 0.0f, 1.0f);
            }
        }
        writeColour(IntentKey::UV, QLCChannel::UV);             // no meaningful RGB approximation

        bool hasColorIntent = !iv(IntentKey::R).isUndefined()
                           || !iv(IntentKey::G).isUndefined()
                           || !iv(IntentKey::B).isUndefined();

        /* CMY mixing: r/g/b asked for and no red, green or blue emitter on
           this head, so its cyan, magenta and yellow filters make it
           (cyan = 255 - red, and so on). Subtractive, so the effect's own
           fade takes the filters OUT (open white at 0), and they are
           written whole, not merged highest-wins: more cyan is less red.
           Black says nothing of a colour, and leaves the head to the look,
           as a wheel does; the dimmer makes it dark. Coarse channels only:
           a fine channel would take a coarse value. */
        bool cmyMixed = false;
        if (hasColorIntent && !rgbEmitter && mode != nullptr)
        {
            const int tR = qBound(0, iv(IntentKey::R).toInt(), 255);
            const int tG = qBound(0, iv(IntentKey::G).toInt(), 255);
            const int tB = qBound(0, iv(IntentKey::B).toInt(), 255);
            const bool lit = (saysBlack || (tR | tG | tB) != 0) && envelope > 0.0f;
            for (quint32 c : headChannels)
            {
                const QLCChannel *ch = mode->channel(c);
                if (ch == nullptr || ch->controlByte() != QLCChannel::MSB
                    || (ch->group() != QLCChannel::Intensity && ch->group() != QLCChannel::Colour))
                    continue;
                int filter;
                switch (ch->colour())
                {
                    case QLCChannel::Cyan:    filter = 255 - tR; break;
                    case QLCChannel::Magenta: filter = 255 - tG; break;
                    case QLCChannel::Yellow:  filter = 255 - tB; break;
                    default: continue;
                }
                cmyMixed = true;    // the filter is there, whatever this frame says
                if (lit)
                    writes.append({uniIdx, addrBase + (int)c,
                                   (uchar)qBound(0, (int)qRound(filter * envelope), 255),
                                   fxid, c, /*replace=*/true});
            }
        }

        /* Colour-wheel fallback: r/g/b asked for, no additive RGB nor CMY
           written: the slot nearest the colour. The slots come from the
           definition, read once a fixture mode (m_wheelSlots), not every
           frame. A slot is a place on the wheel, not a level: written
           whole (snap), so the wheel steps from one to the next instead of
           running through the slots between on a fade. */
        if (hasColorIntent && !cmyMixed && writes.size() == colourWritesBefore)
        {
            int tR = qBound(0, iv(IntentKey::R).toInt(), 255);
            int tG = qBound(0, iv(IntentKey::G).toInt(), 255);
            int tB = qBound(0, iv(IntentKey::B).toInt(), 255);
            // A wheel has a colour, not a level: match the hue at full, so a
            // breathing blue stays on the blue slot instead of hopping to
            // whichever slot is nearest a darker blue. Black: leave the wheel.
            const int top = qMax(tR, qMax(tG, tB));
            if (top > 0 && mode != nullptr)
            {
                tR = tR * 255 / top;
                tG = tG * 255 / top;
                tB = tB * 255 / top;
                auto known = m_wheelSlots.find(fid);
                if (known == m_wheelSlots.end() || known->first != static_cast<const void *>(mode))
                    known = m_wheelSlots.insert(fid, qMakePair(static_cast<const void *>(mode),
                                                               ColourMix::wheels(mode)));
                for (const ColourMix::Wheel &wh : known->second)
                {
                    if (wh.channel >= fxi->channels())
                        continue;
                    const int best = ColourMix::nearest(wh, tR, tG, tB);
                    if (best < 0)
                        continue;
                    DmxWrite w{uniIdx, addrBase + (int)wh.channel, wh.slotList.at(best).dmx, fxid, wh.channel};
                    w.snap = true;
                    writes.append(w);
                }
            }
        }

        // Shutter channel: "shutterOpen" (0=closed, 1=open) or
        // "strobeRate" (0..1 normalized within the fixture's strobe capability range).
        const IntentValue &shutterOpenVal = iv(IntentKey::ShutterOpen);
        const IntentValue &strobeRateVal = iv(IntentKey::StrobeRate);
        if (!shutterOpenVal.isUndefined() || !strobeRateVal.isUndefined())
        {
            quint32 nCh = fxi->channels();
            for (quint32 c = 0; c < nCh; ++c)
            {
                if (mode == nullptr) break;
                QLCChannel *ch = mode->channel(c);
                if (!ch || ch->group() != QLCChannel::Shutter)
                    continue;

                uchar dmxVal = 0;
                bool found   = false;

                if (!strobeRateVal.isUndefined())
                {
                    // Map 0..1 rate onto the first ShutterStrobeSlowFast (or
                    // ShutterStrobeFastSlow) capability range we find.
                    double rate = qBound(0.0, strobeRateVal.toNumber(), 1.0);
                    for (QLCCapability *cap : ch->capabilities())
                    {
                        if (cap->preset() == QLCCapability::StrobeSlowToFast)
                        {
                            dmxVal = (uchar)(cap->min() + rate * (cap->max() - cap->min()));
                            found  = true; break;
                        }
                        if (cap->preset() == QLCCapability::StrobeFastToSlow)
                        {
                            dmxVal = (uchar)(cap->max() - rate * (cap->max() - cap->min()));
                            found  = true; break;
                        }
                    }
                }
                else
                {
                    // shutterOpen: 1 = open, 0 = closed — find the matching
                    // capability by QLCCapability preset type.
                    bool wantOpen = shutterOpenVal.toNumber() > 0.5;
                    QLCCapability::Preset want = wantOpen
                        ? QLCCapability::ShutterOpen : QLCCapability::ShutterClose;
                    for (QLCCapability *cap : ch->capabilities())
                    {
                        if (cap->preset() == want)
                        {
                            dmxVal = cap->middle();
                            found  = true; break;
                        }
                    }
                    // Fallback: name-based search if presets aren't tagged.
                    if (!found)
                    {
                        QString target = wantOpen ? "open" : "clos";
                        for (QLCCapability *cap : ch->capabilities())
                        {
                            if (cap->name().toLower().contains(target))
                            {
                                dmxVal = cap->middle();
                                found  = true; break;
                            }
                        }
                    }
                }

                if (found)
                    writes.append({uniIdx, addrBase + (int)c, dmxVal, fxid, c});
            }
        }

        /* strobe  Hz  -- the light's own strobe at that many flashes a second,
           as near as its definition says (StrobeRange). Written whole: part
           way to what is under it is another speed. A strobe channel inside
           another head is that head's. */
        const IntentValue &strobeV = iv(IntentKey::Strobe);
        if (!strobeV.isUndefined() && strobeV.toNumber() > 0.0 && envelope > 0.0f && mode != nullptr)
        {
            const QVector<StrobeRange> ranges = facts != m_facts.constEnd() ? facts->strobes
                                                                            : StrobeRange::ofMode(mode);
            for (const StrobeRange &r : ranges)
            {
                if (!headChannels.contains(r.channel) && mode->headForChannel(r.channel) >= 0)
                    continue;
                DmxWrite w{uniIdx, addrBase + (int)r.channel, r.valueFor(strobeV.toNumber()), fxid, r.channel,
                           /*replace=*/true};
                w.snap = true;
                w.steady = r.steady;
                writes.append(w);
            }
        }

        // Beam, iris, zoom, gobo intents.
        //   focus  0..1  — BeamFocusNearFar (or FarNear inverted)
        //   frost  0..1  — Beam-group Custom channel named "frost"
        //   zoom   0..1  — BeamZoomSmallBig (or BigSmall inverted)
        //   iris   0..1  — ShutterIrisMinToMax (or MaxToMin inverted); in Shutter group
        //   gobo   int   — 0-based index into the GoboWheel's non-shake capabilities
        const IntentValue &focusV = iv(IntentKey::Focus);
        const IntentValue &frostV = iv(IntentKey::Frost);
        const IntentValue &zoomV = iv(IntentKey::Zoom);
        const IntentValue &irisV = iv(IntentKey::Iris);
        const IntentValue &goboV = iv(IntentKey::Gobo);

        bool hasBeamIntent = !focusV.isUndefined() || !frostV.isUndefined()
                          || !zoomV.isUndefined()  || !irisV.isUndefined()
                          || !goboV.isUndefined();
        if (hasBeamIntent)
        {
            quint32 nCh = fxi->channels();
            for (quint32 c = 0; c < nCh; ++c)
            {
                if (mode == nullptr) break;
                QLCChannel *ch = mode->channel(c);
                if (!ch) continue;

                QLCChannel::Group   grp = ch->group();
                QLCChannel::Preset  pst = ch->preset();

                if (grp == QLCChannel::Beam)
                {
                    if (!focusV.isUndefined())
                    {
                        uchar v = (uchar)qBound(0, (int)(focusV.toNumber() * 255), 255);
                        if (pst == QLCChannel::BeamFocusNearFar)
                            writes.append({uniIdx, addrBase+(int)c, v, fxid, c});
                        else if (pst == QLCChannel::BeamFocusFarNear)
                            writes.append({uniIdx, addrBase+(int)c, (uchar)(255-v), fxid, c});
                    }
                    if (!frostV.isUndefined() && pst == QLCChannel::Custom
                        && ch->name().contains("frost", Qt::CaseInsensitive))
                    {
                        uchar v = (uchar)qBound(0, (int)(frostV.toNumber() * 255), 255);
                        writes.append({uniIdx, addrBase+(int)c, v, fxid, c});
                    }
                    if (!zoomV.isUndefined())
                    {
                        uchar v = (uchar)qBound(0, (int)(zoomV.toNumber() * 255), 255);
                        if (pst == QLCChannel::BeamZoomSmallBig)
                            writes.append({uniIdx, addrBase+(int)c, v, fxid, c});
                        else if (pst == QLCChannel::BeamZoomBigSmall)
                            writes.append({uniIdx, addrBase+(int)c, (uchar)(255-v), fxid, c});
                    }
                }
                else if (grp == QLCChannel::Shutter && !irisV.isUndefined())
                {
                    uchar v = (uchar)qBound(0, (int)(irisV.toNumber() * 255), 255);
                    if (pst == QLCChannel::ShutterIrisMinToMax)
                        writes.append({uniIdx, addrBase+(int)c, v, fxid, c});
                    else if (pst == QLCChannel::ShutterIrisMaxToMin)
                        writes.append({uniIdx, addrBase+(int)c, (uchar)(255-v), fxid, c});
                }
                else if (grp == QLCChannel::Gobo && !goboV.isUndefined()
                         && pst == QLCChannel::GoboWheel)
                {
                    int wantIdx = qBound(0, (int)goboV.toNumber(), 255);
                    int gIdx    = 0;
                    for (QLCCapability *cap : ch->capabilities())
                    {
                        // Skip shake/macro entries; only count selectable slots.
                        if (cap->preset() == QLCCapability::GoboShakeMacro
                            || cap->preset() == QLCCapability::GoboMacro)
                            continue;
                        if (gIdx == wantIdx)
                        {
                            writes.append({uniIdx, addrBase+(int)c, cap->middle(), fxid, c});
                            break;
                        }
                        ++gIdx;
                    }
                }
            }
        }

        /* pattern  int  -- a laser's pattern: the index-th selectable pattern
           on its pattern channel (patternSlots()). Only the pattern: what
           turns the laser on stays with the scene and the hazard hold. */
        const IntentValue &patternV = iv(IntentKey::Pattern);
        if (!patternV.isUndefined() && mode != nullptr)
        {
            quint32 pc = 0;
            const QList<uchar> values = patternSlots(mode, pc);
            if (!values.isEmpty())
            {
                const int n = values.size();
                const int want = ((int(std::floor(patternV.toNumber())) % n) + n) % n;
                writes.append({uniIdx, addrBase + (int)pc, values.at(want), fxid, pc});
            }
        }

        if (flies)
            layOver(writes, mixFrom, fxi, head, headChannels, mix * out,
                    dimVal.isUndefined() ? 1.0f : qBound(0.0f, float(dimVal.toNumber()), 1.0f));
        else if (mixed)
            mixOver(writes, mixFrom, mix, fxi, headChannels);
    }
    if (m_script.flies())
        darkenRest(writes);

    /* A master dimmer is the fixture's, not a head's: each head of a two-arm
       beam sends its own level to the one channel. Those are one effect's
       heads, so the brightest takes it -- as scales they went on to multiply
       (EffectScriptRunner::composeWrites(), right for two EFFECTS on one
       dimmer), and confetti's lit arm times its dark one left it black. */
    stampStage(len - 1);
    QHash<qint64, int> scaled;              // (universe, address) -> index in writes
    for (int i = 0; i < writes.size(); )
    {
        const DmxWrite &w = writes.at(i);
        if (w.scale < 0)
        {
            ++i;
            continue;
        }
        const qint64 key = (qint64(w.universeId) << 32) | quint32(w.addr);
        auto it = scaled.constFind(key);
        if (it == scaled.constEnd())
        {
            scaled.insert(key, i);
            ++i;
            continue;
        }
        DmxWrite &kept = writes[it.value()];
        // One dimmer for a bar of pixels: as far in as the most of them is.
        kept.mix = kept.depth = qMax(kept.mix, w.mix);
        if (w.scale > kept.scale)
        {
            kept.scale = w.scale;
            kept.value = w.value;
        }
        kept.waiting = kept.waiting && w.waiting;
        kept.ended = kept.ended && w.ended;
        writes.removeAt(i);
    }

    // A value now, not a share of the look's (its heads are together above).
    for (DmxWrite &w : writes)
        if (w.mixed)
            w.scale = -1.0f;
    letGoOfMixed(writes);

    if (isTail())
        holdLookUnderTail(writes);

    m_writeHint = int(writes.size());
    return writes;
}

/** Whether what a fader puts on @p channel is worked out from what is under
    it afresh each frame: an LTP one keeps the last value written. */
static bool startsFromUnder(Fixture *fxi, const QLCChannel *ch, quint32 channel)
{
    return fxi->forcedHTPChannels().contains(int(channel))
           || (ch->group() == QLCChannel::Intensity && !fxi->forcedLTPChannels().contains(int(channel)));
}

static bool isEmitter(const QLCChannel *ch)
{
    if (ch == nullptr || (ch->group() != QLCChannel::Intensity && ch->group() != QLCChannel::Colour))
        return false;
    switch (ch->colour())
    {
    case QLCChannel::NoColour:
    case QLCChannel::Cyan:
    case QLCChannel::Magenta:
    case QLCChannel::Yellow:
        return false;       // a dimmer, a wheel, a filter
    default:
        return true;
    }
}

float EffectInstance::underLevel(const Fixture *fxi, quint32 dimmer) const
{
    Under &u = m_under[fxi->id()];
    // Read while the ball was not on it: from then on the output is ours.
    if (u.tick == 0 || u.tick + 1 < m_factsTick)
    {
        QByteArray values;
        u.level = m_stage != nullptr && m_stage->valuesOf(fxi, values) && int(dimmer) < values.size()
                  ? qMin(1.0f, float(uchar(values.at(int(dimmer)))) / float(qMax(uchar(1), fxi->levelCeiling(dimmer))))
                  : 0.0f;
    }
    u.tick = m_factsTick;
    return u.level;
}

void EffectInstance::layOver(QList<DmxWrite> &writes, int first, Fixture *fxi, int head,
                             const QList<quint32> &channels, float share, float level) const
{
    static constexpr float kDark = 0.02f;           // a dimmer this far up or less is down
    static constexpr float kSoftStart = 0.12f;      // a light's colour changes over this much of the way
    const QLCFixtureMode *mode = fxi->fixtureMode();
    // Where it points is not a matter of how far.
    const auto points = [mode](const DmxWrite &w) {
        const QLCChannel *ch = mode->channel(w.channel);
        return ch != nullptr && (ch->group() == QLCChannel::Pan || ch->group() == QLCChannel::Tilt);
    };
    if (share <= 0.0f)
    {
        writes.erase(std::remove_if(writes.begin() + first, writes.end(),
                                    [&points](const DmxWrite &w) { return !points(w); }), writes.end());
        return;
    }

    quint32 dimmer = fxi->masterIntensityChannel();
    if (dimmer == QLCChannel::invalid())
    {
        const quint32 own = fxi->channelNumber(QLCChannel::Intensity, QLCChannel::MSB, head);
        const QLCChannel *ch = own != QLCChannel::invalid() ? fxi->channel(own) : nullptr;
        if (ch != nullptr && ch->colour() == QLCChannel::NoColour)
            dimmer = own;
    }
    const bool dimmed = dimmer != QLCChannel::invalid();
    const float under = dimmed ? underLevel(fxi, dimmer) : 1.0f;
    bool colours = false;
    for (quint32 c : channels)
        colours = colours || isEmitter(mode->channel(c));
    /* A bar whose cells share one dimmer. It was down: it is up now, and
       each cell says how bright it is in its colour (the rest are written
       dark: darkenRest()). It was up: it stays, and the cells go over what
       they show by their own share. */
    const bool bar = dimmed && fxi->heads() > 1 && colours && !channels.contains(dimmer);
    const bool raised = bar && (under <= kDark || AimSolver::isArm(fxi, head));
    if (raised)
        m_barLit[fxi->id()].insert(head);

    /* How far its colour goes: with the dimmer part way, so that the light
       of the two together is that share of each. */
    float colour = share, mul = 1.0f;
    if (raised)
    {
        colour = 1.0f;
        mul = share * level;
    }
    else if (bar)
        mul = qMin(1.0f, level / qMax(under, kDark));
    else if (dimmed)
    {
        const float mine = share * qMax(level, 0.05f);
        colour = under <= 0.0f ? 1.0f : mine / (mine + under * (1.0f - share));
        colour *= qMin(1.0f, share / kSoftStart);
    }

    QVarLengthArray<quint32, 16> said;
    for (int i = first; i < writes.size(); )
    {
        DmxWrite &w = writes[i];
        const QLCChannel *ch = mode->channel(w.channel);
        if (ch == nullptr || points(w))
        {
            ++i;
            continue;
        }
        if (w.snap)
        {
            // A wheel is on one color or the other.
            if (share < 0.5f && under > kDark)
                writes.removeAt(i);
            else
                ++i;
            continue;
        }
        said.append(w.channel);
        w.replace = true;
        w.htp = false;
        w.multiply = false;
        w.scale = -1.0f;
        w.mixed = true;
        if (w.channel == dimmer)
        {
            if (bar && !raised)
            {
                writes.removeAt(i);
                continue;
            }
            w.value = fxi->levelToValue(dimmer, uchar(qRound(255.0f * (raised ? 1.0f : level))));
            w.mix = raised ? 1.0f : share;
        }
        else if (isEmitter(ch))
        {
            // (With no dimmer its value has the level in it already.)
            if (!dimmed && !startsFromUnder(fxi, ch, w.channel))
            {
                w.value = uchar(qRound(float(w.value) * share));
                m_mixedLast.insert(upKey(w.fixtureId, w.channel), qMakePair(w, 0));
            }
            else
            {
                w.value = uchar(qRound(float(w.value) * mul));
                w.mix = startsFromUnder(fxi, ch, w.channel) ? colour : 1.0f;
            }
        }
        else
            w.mix = colour;         // a filter
        w.depth = w.mix;
        ++i;
    }
    // An amber or a UV under it goes out as the ball's color comes.
    if (!said.isEmpty())
        for (quint32 c : channels)
        {
            const QLCChannel *ch = mode->channel(c);
            if (!isEmitter(ch) || said.contains(c))
                continue;
            DmxWrite w{ int(fxi->universe()), int(fxi->address()) + int(c), 0, fxi->id(), c, /*replace=*/true };
            w.mixed = true;
            w.mix = w.depth = startsFromUnder(fxi, ch, c) ? colour : 1.0f;
            writes.append(w);
        }
}

void EffectInstance::darkenRest(QList<DmxWrite> &writes) const
{
    for (auto it = m_barLit.constBegin(); it != m_barLit.constEnd(); ++it)
    {
        const auto facts = m_facts.constFind(it.key());
        const Fixture *fxi = facts != m_facts.constEnd() ? facts->fixture : nullptr;
        if (fxi == nullptr || fxi->fixtureMode() == nullptr)
            continue;
        for (int h = 0; h < facts->headChannels.size(); ++h)
        {
            if (it->contains(h))
                continue;
            for (quint32 c : facts->headChannels.at(h))
                if (isEmitter(fxi->fixtureMode()->channel(c)))
                    writes.append({ int(fxi->universe()), int(fxi->address()) + int(c), 0, fxi->id(), c,
                                    /*replace=*/true });
        }
    }
    m_barLit.clear();
    /* One write a channel: heads that share one (the arms of a two-arm
       beam, a bar's cells) take the brightest. */
    QHash<quint64, int> at;
    at.reserve(writes.size());
    QList<DmxWrite> one;
    one.reserve(writes.size());
    for (const DmxWrite &w : std::as_const(writes))
    {
        const quint64 key = upKey(w.fixtureId, w.channel);
        const auto found = at.constFind(key);
        if (found == at.constEnd())
        {
            at.insert(key, int(one.size()));
            one << w;
            continue;
        }
        DmxWrite &kept = one[found.value()];
        if (w.value > kept.value)
            kept = w;
    }
    writes = one;
}

/** A head's writes from @p from on, only @p mix (0..1) over what is under
 *  them. A place on a wheel or a speed means nothing part way: those stay
 *  whole, at 0 too (a wheel turned in the dark, before its light comes up).
 *  The colour of a light with a dimmer leads its level a little, so one that
 *  was dark comes up in that colour and not on its way to it. */
void EffectInstance::mixOver(QList<DmxWrite> &writes, int from, float mix, Fixture *fxi,
                             const QList<quint32> &headChannels) const
{
    bool dims = false;
    for (int k = from; k < writes.size(); ++k)
        dims = dims || writes.at(k).scale >= 0.0f;
    const float lead = dims ? 1.0f - (1.0f - mix) * (1.0f - mix) : mix;
    const QList<int> forcedHTP = fxi->forcedHTPChannels(), forcedLTP = fxi->forcedLTPChannels();
    for (int k = int(writes.size()) - 1; k >= from; --k)
    {
        DmxWrite &w = writes[k];
        if (w.snap)
            continue;
        if (mix <= 0.0f)
        {
            writes.removeAt(k);
            continue;
        }
        const float m = w.scale >= 0.0f ? mix : lead;
        /* What is under it can only be read on a channel that starts each
           frame from 0 (HTP), or one this look sets. Any other keeps its
           last value -- this effect's own -- and could never come down: it
           goes by its share of the value, over nothing. */
        const QLCChannel *ch = fxi->channel(w.channel);
        const bool htp = forcedHTP.contains(int(w.channel))
            || (ch != nullptr && ch->group() == QLCChannel::Intensity && !forcedLTP.contains(int(w.channel)));
        if (!htp && headChannels.contains(w.channel) && !hasSceneBaseValue(w.fixtureId, w.channel))
        {
            w.value = uchar(qBound(0, qRound(w.value * m), 255));
            w.scale = -1.0f;
            m_mixedLast.insert(upKey(w.fixtureId, w.channel), qMakePair(w, 0));
            continue;
        }
        w.mixed = true;
        w.mix = w.depth = m;
    }
}

/** Channels mixOver() scaled from nothing keep their last value once the
 *  answer is gone: put out, for long enough that a frame has it. */
void EffectInstance::letGoOfMixed(QList<DmxWrite> &writes) const
{
    static constexpr int kTicks = 10;
    for (auto it = m_mixedLast.begin(); it != m_mixedLast.end();)
    {
        if (it->second++ > 0)           // 0: written this tick
        {
            DmxWrite off = it->first;
            off.value = 0;
            writes.append(off);
        }
        it = it->second > kTicks ? m_mixedLast.erase(it) : std::next(it);
    }
}

void EffectInstance::holdLookUnderTail(QList<DmxWrite> &writes) const
{
    const auto lights = [](const QLCChannel *ch) {
        return ch != nullptr && (ch->group() == QLCChannel::Intensity || ch->group() == QLCChannel::Colour);
    };
    const auto key = [](quint32 fid, quint32 channel) { return (quint64(fid) << 32) | channel; };
    QSet<quint64> done;
    for (const DmxWrite &w : std::as_const(writes))
        done.insert(key(w.fixtureId, w.channel));
    /* What a fixture has to hold, by head (-1: the fixture's own), worked out
       once: a panel's hundreds of writes each looked through all its channels,
       and those through all its heads. Held once each, so taken as they go. */
    struct Rest
    {
        QHash<quint32, int> headOf;
        QHash<int, QList<quint32> > look;
    };
    QHash<quint32, Rest> rests;
    const int own = int(writes.size());
    for (int i = 0; i < own; ++i)
    {
        const DmxWrite w = writes.at(i);
        const Fixture *fxi = m_doc->fixture(w.fixtureId);
        const QLCFixtureMode *mode = fxi != nullptr ? fxi->fixtureMode() : nullptr;
        if (mode == nullptr || !lights(fxi->channel(w.channel)))
            continue;
        auto rest = rests.find(w.fixtureId);
        if (rest == rests.end())
        {
            rest = rests.insert(w.fixtureId, Rest());
            const QVector<QLCFixtureHead> heads = mode->heads();
            for (int h = int(heads.size()) - 1; h >= 0; --h)    // the first head it is on, last
                for (quint32 c : heads.at(h).channels())
                    rest->headOf.insert(c, h);
            for (quint32 c = 0; c < fxi->channels(); ++c)
                if (lights(fxi->channel(c)) && hasSceneBaseValue(w.fixtureId, c)
                    && !done.contains(key(w.fixtureId, c)))
                    rest->look[rest->headOf.value(c, -1)] << c;
        }
        if (rest->look.isEmpty())
            continue;
        // Its head's, and the fixture's own; a master dimmer's, every head's.
        const int head = rest->headOf.value(w.channel, -1);
        QList<quint32> hold = rest->look.take(head);
        if (head >= 0)
            hold += rest->look.take(-1);
        else
        {
            for (const QList<quint32> &of : std::as_const(rest->look))
                hold += of;
            rest->look.clear();
        }
        for (quint32 c : std::as_const(hold))
        {
            const QLCChannel *ch = fxi->channel(c);
            DmxWrite held { w.universeId, w.addr - int(w.channel) + int(c),
                            sceneBaseValue(w.fixtureId, c, 0), w.fixtureId, c };
            held.htp = true;                // over a cue that lights it: the brighter
            // A wheel's slot means nothing part way.
            held.snap = ch->group() == QLCChannel::Colour && ch->colour() == QLCChannel::NoColour;
            held.waiting = w.waiting;
            held.ended = w.ended;
            held.heldWith = w.addr;
            writes.append(held);
        }
    }
}

QStringList EffectInstance::scriptFixtureTypes() const
{
    return m_script.fixtureTypes();
}
