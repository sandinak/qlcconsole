/*
  Q Light Controller Plus
  scene.cpp

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QDebug>
#include <algorithm>
#include <type_traits>
#include <QSet>
#include <cmath>
#include <QList>
#include <QFile>

#include "qlcfixturedef.h"
#include "qlccapability.h"

#include "genericfader.h"
#include "mastertimer.h"
#include "universe.h"
#include "scene.h"
#include "fadeshape.h"
#include "doc.h"
#include "effectscriptrunner.h"
#include "aimsolver.h"
#include "blocking.h"
#include "markplanner.h"
#include "wledfixture.h"
#include "qlcchannel.h"
#include "bus.h"

// Optional per-look fade override (ms), stored on the scene's <Palette> ref.
#define KXMLQLCScenePaletteFadeIn   QStringLiteral("FadeIn")
#define KXMLQLCScenePaletteFadeOut  QStringLiteral("FadeOut")
// ... and its wait before the fade in (ms) and its own curve (0.7).
#define KXMLQLCScenePaletteDelay    QStringLiteral("Delay")
#define KXMLQLCScenePaletteCurve    QStringLiteral("Curve")
// Legacy single-value attribute (fork pre-split), read as fade-in only.
#define KXMLQLCScenePaletteFadeTime QStringLiteral("FadeTime")

// Declared look scope (see Scene::LookScope) — attributes on <Function>
// itself; absent = ScopeUnset, so old workspaces round-trip unchanged.
#define KXMLQLCSceneLookScope       QStringLiteral("LookScope")
#define KXMLQLCSceneExclude         QStringLiteral("Exclude")
#define KXMLQLCSceneSpan            QStringLiteral("Span")
#define KXMLQLCScenePlot            QStringLiteral("Plot")
#define KXMLQLCScenePlotView        QStringLiteral("View")
#define KXMLQLCSceneFixtures        QStringLiteral("Fixtures")
#define KXMLQLCSceneGroups          QStringLiteral("Groups")
#define KXMLQLCSceneLookScopeGroup  QStringLiteral("LookScopeGroup")
#define KXMLQLCSceneLookScopeWholeStage QStringLiteral("WholeStage")
#define KXMLQLCSceneLookScopeGroupVal   QStringLiteral("Group")

/*****************************************************************************
 * Initialization
 *****************************************************************************/

Scene::Scene(Doc* doc)
    : Function(doc, Function::SceneType)
    , m_legacyFadeBus(Bus::invalid())
    , m_flashOverrides(false)
    , m_flashForceLTP(false)
    , m_blendFunctionID(Function::invalidId())
{
    setName(tr("New Scene"));
    registerAttribute(tr("ParentIntensity"), Multiply | Single);
    // A group the scene plays on is followed live (build.md "dynamic").
    if (doc != NULL)
        connect(doc, &Doc::fixtureGroupChanged, this, &Scene::slotFixtureGroupChanged);
}

Scene::~Scene()
{
    /* Held as a flash, or let go of a moment ago: the timer asks for its
       levels each frame until the frame after unFlash(). Not once it is gone
       (deleted, or its show shut, with the key or the pad still down), and
       what it lit goes with it. */
    MasterTimer *timer = doc() != NULL ? doc()->masterTimer() : NULL;
    if (timer != NULL)
        timer->unregisterDMXSource(this);
    dismissAllFaders();
}

QIcon Scene::getIcon() const
{
    return QIcon(":/scene.png");
}

quint32 Scene::totalDuration()
{
    return (quint32)duration();
}

/*****************************************************************************
 * Copying
 *****************************************************************************/

Function* Scene::createCopy(Doc* doc, bool addToDoc)
{
    Q_ASSERT(doc != NULL);

    Function* copy = new Scene(doc);
    if (copy->copyFrom(this) == false)
    {
        delete copy;
        copy = NULL;
    }
    if (addToDoc == true && doc->addFunction(copy) == false)
    {
        delete copy;
        copy = NULL;
    }

    return copy;
}

bool Scene::copyFrom(const Function* function)
{
    const Scene* scene = qobject_cast<const Scene*> (function);
    if (scene == NULL)
        return false;

    // Read the source's bindings through its locked accessors, then publish
    // ours under our own lock (this scene may already be running).
    const QList<quint32> srcFixtures = scene->fixtures();
    const QList<quint32> srcGroups = scene->fixtureGroups();
    const QList<quint32> srcPalettes = scene->palettes();
    const QHash<quint32, PaletteFade> srcPaletteFades = scene->paletteFades();
    const QHash<quint32, QList<quint32> > srcExcluded = scene->excludedFixtures();
    const QHash<quint32, LayoutSpan> srcSpans = scene->layoutSpans();
    const LookScope srcScope = scene->lookScope();
    setPlotView(scene->plotView());
    m_transitionIn = scene->m_transitionIn;
    m_transitionOut = scene->m_transitionOut;
    const quint32 srcScopeGroupId = scene->lookScopeGroupId();

    {
        QMutexLocker locker(&m_valueListMutex);
        m_values = scene->m_values;
    }

    m_channelGroups = scene->m_channelGroups;
    m_channelGroupsLevels = scene->m_channelGroupsLevels;

    {
        QMutexLocker locker(&m_bindingsMutex);
        m_fixtures = srcFixtures;
        m_fixtureGroups = srcGroups;
        // Share palette references — duplicate scene points at the same
        // palettes so the operator can add/remove looks independently without
        // spawning clones.
        m_palettes = srcPalettes;
        m_paletteFade = srcPaletteFades;
        m_excluded = srcExcluded;
        m_layoutSpans = srcSpans;
    }

    m_lookScope = srcScope;
    m_lookScopeGroupId = srcScopeGroupId;

    return Function::copyFrom(function);
}

/*****************************************************************************
 * Values
 *****************************************************************************/

void Scene::setValue(const SceneValue& scv, bool blind, bool checkHTP)
{
    bool valChanged = false;

    // Scoped so m_bindingsMutex is RELEASED before m_valueListMutex is taken
    // below. The lock order is valueList -> bindings (see scene.h); taking them
    // the other way round while nested would be an inversion against write().
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (!m_fixtures.contains(scv.fxi))
        {
            qWarning() << Q_FUNC_INFO << "Setting value for unknown fixture" << scv.fxi << ". Adding it.";
            m_fixtures.append(scv.fxi);
        }
    }

    {
        QMutexLocker locker(&m_valueListMutex);

        QMap<SceneValue, uchar>::iterator it = m_values.find(scv);
        if (it == m_values.end())
        {
            m_values.insert(scv, scv.value);
            valChanged = true;
        }
        else if (it.value() != scv.value)
        {
            const_cast<uchar&>(it.key().value) = scv.value;
            it.value() = scv.value;
            valChanged = true;
        }

        // if the scene is running, we must
        // update/add the changed channel
        if (blind == false && m_fadersMap.isEmpty() == false)
        {
            Fixture *fixture = doc()->fixture(scv.fxi);
            if (fixture != NULL)
            {
                quint32 universe = fixture->universe();

                FadeChannel fc(doc(), scv.fxi, scv.channel);
                fc.setStart(scv.value);
                fc.setTarget(scv.value);
                fc.setCurrent(scv.value);
                fc.setFadeTime(0);

                if (m_fadersMap.contains(universe))
                {
                    if (checkHTP == false)
                        m_fadersMap[universe]->replace(fc);
                    else
                        m_fadersMap[universe]->add(fc);
                }
            }
        }
    }

    // Only signal when something ACTUALLY changed. changed() fans out to
    // Doc::functionChanged, which the 2-D monitor turns into a full aim-line
    // rebuild (delete + recreate several QGraphicsItems per fixture per target)
    // and the function trees into a name refresh. The joystick bakes pan+tilt
    // for every selected fixture at 50 Hz, so emitting unconditionally meant
    // thousands of graphics-item churns per second for values that were often
    // identical to the ones already stored.
    if (valChanged)
    {
        emit changed(this->id());
        emit valueChanged(scv);
    }
}

void Scene::setValue(quint32 fxi, quint32 ch, uchar value)
{
    setValue(SceneValue(fxi, ch, value));
}

void Scene::unsetValue(quint32 fxi, quint32 ch)
{
    {
        QMutexLocker locker(&m_bindingsMutex);   // released before the value lock
        if (!m_fixtures.contains(fxi))
            qWarning() << Q_FUNC_INFO << "Unsetting value for unknown fixture" << fxi;
    }

    {
        QMutexLocker locker(&m_valueListMutex);
        m_values.remove(SceneValue(fxi, ch, 0));
    }

    emit changed(this->id());
}

uchar Scene::value(quint32 fxi, quint32 ch)
{
    QMutexLocker locker(&m_valueListMutex);
    return m_values.value(SceneValue(fxi, ch, 0), 0);
}

bool Scene::checkValue(SceneValue val)
{
    QMutexLocker locker(&m_valueListMutex);
    return m_values.contains(val);
}

QList <SceneValue> Scene::values() const
{
    QMutexLocker locker(&m_valueListMutex);
    return m_values.keys();
}

QList<quint32> Scene::components() const
{
    QList<quint32> ids;

    QMutexLocker locker(&m_valueListMutex);
    QMap <SceneValue, uchar>::const_iterator it = m_values.begin();
    for (; it != m_values.end(); it++)
    {
        const SceneValue& scv = it.key();
        if (ids.contains(scv.fxi) == false)
            ids.append(scv.fxi);
    }

    return ids;
}

QColor Scene::colorValue(quint32 fxi)
{
    int rVal = 0, gVal = 0, bVal = 0;
    int cVal = -1, mVal = -1, yVal = -1;
    bool found = false;
    QColor CMYcol;

    // Snapshot under the lock, then walk the copy: the doc()->fixture() lookups
    // below must not run while holding m_valueListMutex (the MasterTimer thread
    // mutates m_values concurrently via write()/setValue()).
    QMap <SceneValue, uchar> valuesCopy;
    {
        QMutexLocker locker(&m_valueListMutex);
        valuesCopy = m_values;
    }

    QMap <SceneValue, uchar>::const_iterator it = valuesCopy.begin();
    for (; it != valuesCopy.end(); it++)
    {
        const SceneValue& scv = it.key();

        if (fxi != Fixture::invalidId() && fxi != scv.fxi)
            continue;

        Fixture *fixture = doc()->fixture(scv.fxi);
        if (fixture == NULL)
            continue;

        const QLCChannel* channel = fixture->channel(scv.channel);
        if (channel == NULL)
            continue;

        if (channel->group() == QLCChannel::Intensity)
        {
            QLCChannel::PrimaryColour col = channel->colour();
            switch (col)
            {
                case QLCChannel::Red: rVal = scv.value; found = true; break;
                case QLCChannel::Green: gVal = scv.value; found = true; break;
                case QLCChannel::Blue: bVal = scv.value; found = true; break;
                case QLCChannel::Cyan: cVal = scv.value; break;
                case QLCChannel::Magenta: mVal = scv.value; break;
                case QLCChannel::Yellow: yVal = scv.value; break;
                case QLCChannel::White: rVal = gVal = bVal = scv.value; found = true; break;
                default: break;
            }
        }
        else if (channel->group() == QLCChannel::Colour)
        {
            QLCCapability *cap = channel->searchCapability(scv.value);
            if (cap &&
                (cap->presetType() == QLCCapability::SingleColor ||
                 cap->presetType() == QLCCapability::DoubleColor))
            {
                QColor col = cap->resource(0).value<QColor>();
                rVal = col.red();
                gVal = col.green();
                bVal = col.blue();
                found = true;
            }
        }

        if (cVal >= 0 && mVal >= 0 && yVal >= 0)
        {
            CMYcol.setCmyk(cVal, mVal, yVal, 0);
            rVal = CMYcol.red();
            gVal = CMYcol.green();
            bVal = CMYcol.blue();
            found = true;
        }
    }

    if (found)
        return QColor(rVal, gVal, bVal);

    return QColor();
}

void Scene::clear()
{
    {
        QMutexLocker locker(&m_valueListMutex);
        m_values.clear();
    }
    QMutexLocker locker(&m_bindingsMutex);
    m_fixtures.clear();
    m_fixtureGroups.clear();
    m_palettes.clear();
    m_paletteFade.clear();
}

void Scene::resetRuntime()
{
    QMutexLocker locker(&m_valueListMutex);
    foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
    {
        if (!fader.isNull())
            fader->requestDelete();
    }
    m_fadersMap.clear();
}

void Scene::setColourOnly(bool on, const QSet<quint32> &hitScenes)
{
    QMutexLocker locker(&m_valueListMutex);
    m_colourOnly = on;
    m_colourOnlyScenes = hitScenes;
    m_unlit.clear();
}

bool Scene::isUnlit(const QList<Universe *> &ua, quint32 fixtureId) const
{
    const Fixture *f = doc()->fixture(fixtureId);
    if (f == nullptr || !f->isPatched() || QLCPalette::fixtureHasDimmer(f))
        return false;
    const QList<quint32> emitters = QLCPalette::virtualDimmerChannels(f);
    if (emitters.isEmpty() || int(f->universe()) >= ua.size())
        return false;
    return !ua.at(int(f->universe()))->isLitBy(fixtureId, emitters, m_colourOnlyScenes);
}

void Scene::requestPaletteRefresh()
{
    QMutexLocker locker(&m_valueListMutex);
    m_repaletteRequested = true;
}

void Scene::requestReaim(uint fadeMs, bool keepRunningFades)
{
    QMutexLocker locker(&m_valueListMutex);
    // Several before the next write: the slowest asked wins, and a running
    // fade is kept only if every one of them asked for that.
    m_reaimKeepFades = m_reaimRequested ? (m_reaimKeepFades && keepRunningFades) : keepRunningFades;
    m_reaimFade = m_reaimRequested ? qMax(m_reaimFade, fadeMs) : fadeMs;
    m_reaimRequested = true;
}

namespace
{
bool isPositionChannel(const Fixture *f, quint32 ch)
{
    const QLCChannel *c = f->channel(ch);
    return c != nullptr && (c->group() == QLCChannel::Pan || c->group() == QLCChannel::Tilt);
}
}

void Scene::requestReaimFromDark(uint fadeMs, const QList<Universe *> &ua)
{
    const QSet<quint32> out = fadeMs > 0 ? followLightsOut(ua) : QSet<quint32>();
    requestReaim(fadeMs);
    QMutexLocker locker(&m_valueListMutex);
    m_reaimDark = out;
}

QSet<quint32> Scene::followLightsOut(const QList<Universe *> &ua) const
{
    QSet<quint32> out;
    if (!Blocking::followOf(doc(), this).on())
        return out;
    QSet<quint32> ids = groupMembers();
    for (quint32 fid : fixtures())
        ids.insert(fid);
    for (quint32 fid : std::as_const(ids))
    {
        const Fixture *f = doc()->fixture(fid);
        if (f != nullptr && f->isPatched() && MarkPlanner::isDark(f, ua))
            out.insert(fid);
    }
    return out;
}

bool Scene::isAimUnderWay(AimUnderWay *which) const
{
    QMutexLocker locker(&m_valueListMutex);
    if (m_fadersMap.isEmpty())
        return false;
    QSet<quint32> members = groupMembers();
    for (quint32 fid : fixtures())
        members.insert(fid);
    QList<quint32> ids(members.cbegin(), members.cend());
    std::sort(ids.begin(), ids.end());          // the same one, frame after frame
    for (quint32 fid : std::as_const(ids))
    {
        Fixture *f = doc()->fixture(fid);
        const QSharedPointer<GenericFader> fader = f != nullptr ? m_fadersMap.value(f->universe())
                                                                : QSharedPointer<GenericFader>();
        if (fader.isNull())
            continue;
        QByteArray now = f->channelValues();
        QByteArray going = now;
        bool moving = false;
        for (quint32 ch = 0; ch < f->channels() && int(ch) < now.size(); ++ch)
        {
            if (!isPositionChannel(f, ch))
                continue;
            FadeChannel fc;
            const quint32 primary = FadeChannel(doc(), fid, ch).primaryChannel();
            if (!fader->fadeOf(fid, ch, primary, fc) || fc.indexOf(ch) < 0)
                continue;
            const GenericFader::RunningFade rf = GenericFader::runningFade(fc);
            moving = moving || rf.delayLeft > 0 || rf.fadeLeft > 0;
            now[int(ch)] = char(fc.current(fc.indexOf(ch)));
            going[int(ch)] = char(fc.target(fc.indexOf(ch)));
        }
        if (!moving)
            continue;
        if (which != nullptr)
        {
            which->fixture = fid;
            which->now = now;
            which->going = going;
        }
        return true;
    }
    return false;
}

/*********************************************************************
 * Channel Groups
 *********************************************************************/

void Scene::addChannelGroup(quint32 id)
{
    if (m_channelGroups.contains(id) == false)
    {
        m_channelGroups.append(id);
        m_channelGroupsLevels.append(0);
    }
}

void Scene::removeChannelGroup(quint32 id)
{
    int idx = m_channelGroups.indexOf(id);
    if (idx != -1)
    {
        m_channelGroups.removeAt(idx);
        m_channelGroupsLevels.removeAt(idx);
    }
}

void Scene::setChannelGroupLevel(quint32 id, uchar level)
{
    int idx = m_channelGroups.indexOf(id);
    if (idx >= 0 && idx < m_channelGroupsLevels.count())
        m_channelGroupsLevels[idx] = level;
}

QList<uchar> Scene::channelGroupsLevels()
{
    return m_channelGroupsLevels;
}

QList<quint32> Scene::channelGroups()
{
    return m_channelGroups;
}

/*****************************************************************************
 * Fixtures
 *****************************************************************************/

void Scene::slotFixtureRemoved(quint32 fxi_id)
{
    bool hasChanged = false;

    {
        // m_values is read by the MasterTimer thread in write()/writeDMX();
        // guard the removal so it cannot race a tick (use-after-free of the
        // QMap when a fixture is deleted while the scene is running).
        QMutexLocker locker(&m_valueListMutex);
        QMutableMapIterator <SceneValue, uchar> it(m_values);
        while (it.hasNext() == true)
        {
            SceneValue value(it.next().key());
            if (value.fxi == fxi_id)
            {
                it.remove();
                hasChanged = true;
            }
        }
    }

    if (removeFixture(fxi_id))
        hasChanged = true;

    if (hasChanged)
        emit changed(this->id());
}

/* What a scene targets and which looks it plays decide what it paints, as
   much as its channel values do -- so changing them says so, the way
   setValue() does. A look swapped on a scene ("changed to red .. no red on
   the person") left the rig view drawing the old one: nothing told it. Only
   on a real change, and outside the lock. */
void Scene::addFixture(quint32 fixtureId)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (m_fixtures.contains(fixtureId))
            return;
        m_fixtures.append(fixtureId);
    }
    emit changed(this->id());
}

bool Scene::removeFixture(quint32 fixtureId)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (!m_fixtures.removeOne(fixtureId))
            return false;
    }
    emit changed(this->id());
    return true;
}

QList<quint32> Scene::fixtures() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_fixtures;
}

/*********************************************************************
 * Fixture Groups
 *********************************************************************/

void Scene::addFixtureGroup(quint32 id)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (m_fixtureGroups.contains(id))
            return;
        m_fixtureGroups.append(id);
    }
    emit changed(this->id());
}

bool Scene::removeFixtureGroup(quint32 id)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (!m_fixtureGroups.removeOne(id))
            return false;
    }
    emit changed(this->id());
    return true;
}

QList<quint32> Scene::fixtureGroups() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_fixtureGroups;
}

/*********************************************************************
 * Look scope
 *********************************************************************/

void Scene::setLookScope(LookScope scope, quint32 groupId)
{
    QMutexLocker locker(&m_bindingsMutex);
    m_lookScope = scope;
    m_lookScopeGroupId = (scope == ScopeGroup) ? groupId : FixtureGroup::invalidId();
}

Scene::LookScope Scene::lookScope() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_lookScope;
}

quint32 Scene::lookScopeGroupId() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_lookScopeGroupId;
}

/*********************************************************************
 * Palettes
 *********************************************************************/

void Scene::addPalette(quint32 id)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (m_palettes.contains(id))
            return;
        m_palettes.append(id);
    }
    emit changed(this->id());
}

bool Scene::removePalette(quint32 id)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        m_paletteFade.remove(id);
        if (!m_palettes.removeOne(id))
            return false;
    }
    emit changed(this->id());
    return true;
}

QList<quint32> Scene::palettes() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_palettes;
}

void Scene::setTrialPalette(quint32 id)
{
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (m_trialPalette == id)
            return;
        m_trialPalette = id;
    }
    emit changed(this->id());
}

quint32 Scene::trialPalette() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_trialPalette;
}

QList<quint32> Scene::runtimePalettes() const
{
    QMutexLocker locker(&m_bindingsMutex);
    QList<quint32> out = m_palettes;
    if (m_trialPalette != QLCPalette::invalidId() && !out.contains(m_trialPalette))
    {
        QLCPalette *p = doc() != NULL ? doc()->palette(m_trialPalette) : NULL;
        if (p != NULL && p->type() != QLCPalette::Effect)
        {
            /* Tried on so it shows, by the stacking rules: a Colour as the
               look's colour 1; anything else as the lowest of the look's own,
               above the first effect -- appended, it went under an effect
               (and was the effect's) or was only colour 2. */
            int at = out.size();
            for (int i = 0; i < out.size(); ++i)
            {
                QLCPalette *q = doc()->palette(out.at(i));
                if (q != NULL && q->type() == QLCPalette::Effect)
                {
                    at = i;
                    break;
                }
            }
            out.insert(p->type() == QLCPalette::Color ? 0 : at, m_trialPalette);
        }
    }
    return out;
}

bool Scene::reorderPalettes(const QList<quint32> &orderedIds)
{
    QMutexLocker locker(&m_bindingsMutex);
    QList<quint32> reordered;
    // Take attached ids in the requested order (de-duplicated)...
    foreach (quint32 id, orderedIds)
        if (m_palettes.contains(id) && reordered.contains(id) == false)
            reordered.append(id);
    // ...then append any attached id the caller didn't mention, preserving
    // its existing relative order (defensive: callers normally pass them all).
    foreach (quint32 id, m_palettes)
        if (reordered.contains(id) == false)
            reordered.append(id);

    if (reordered == m_palettes)
        return false;
    m_palettes = reordered;
    return true;
}

void Scene::remapPalettes(const QHash<quint32, quint32> &map)
{
    if (map.isEmpty())
        return;
    bool changedIt = false;
    {
        QMutexLocker locker(&m_bindingsMutex);
        for (quint32 &pid : m_palettes)
        {
            const quint32 to = map.value(pid, pid);
            if (to != pid)
            {
                pid = to;
                changedIt = true;
            }
        }
        auto rekey = [&map](auto &hash) {
            std::remove_reference_t<decltype(hash)> out;
            for (auto it = hash.constBegin(); it != hash.constEnd(); ++it)
                out.insert(map.value(it.key(), it.key()), it.value());
            hash = out;
        };
        rekey(m_paletteFade);
        rekey(m_excluded);
        rekey(m_layoutSpans);
    }
    if (changedIt)
        emit changed(this->id());
}

void Scene::setPaletteFade(quint32 paletteId, int fadeInMs, int fadeOutMs)
{
    PaletteFade pf = paletteFade(paletteId);
    pf.fadeInMs = fadeInMs;
    pf.fadeOutMs = fadeOutMs;
    setPaletteFade(paletteId, pf);
}

void Scene::setPaletteFade(quint32 paletteId, const PaletteFade &fade)
{
    PaletteFade pf = fade;
    if (pf.fadeInMs < 0 && pf.fadeInMs != FadeFollow)
        pf.fadeInMs = -1;
    if (pf.fadeOutMs < 0 && pf.fadeOutMs != FadeFollow)
        pf.fadeOutMs = -1;
    pf.shape = qBound(int(FadeShape::Inherit), pf.shape, int(FadeShape::EaseOut));

    bool changedIt = false;
    {
        QMutexLocker locker(&m_bindingsMutex);
        changedIt = m_paletteFade.value(paletteId) != pf;
        if (pf.isEmpty())
            m_paletteFade.remove(paletteId);
        else
            m_paletteFade.insert(paletteId, pf);
    }

    if (changedIt)
        emit changed(this->id());
}

Scene::PaletteFade Scene::paletteFade(quint32 paletteId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_paletteFade.value(paletteId);
}

Scene::PaletteFade Scene::playedFadeIn(const PaletteFade &set, uint fadeIn, int shape)
{
    PaletteFade played;
    played.fadeInMs = set.fadeInMs >= 0 ? set.fadeInMs : int(fadeIn);
    played.delayMs = set.delayMs;
    played.shape = set.shape != FadeShape::Inherit ? set.shape : shape;
    return played;
}

int Scene::paletteFadeIn(quint32 paletteId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_paletteFade.value(paletteId).fadeInMs;
}

int Scene::paletteFadeOut(quint32 paletteId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_paletteFade.value(paletteId).fadeOutMs;
}

QHash<quint64, Scene::PaletteFade> Scene::positionFades(uint fadeIn, int shape, int beatMs) const
{
    QHash<quint64, PaletteFade> fades;
    const QHash<quint32, PaletteFade> own = paletteFades();
    const QList<quint32> pals = runtimePalettes();
    const QHash<quint32, QList<quint32> > excluded = excludedFixtures();
    for (quint32 id : pals)
    {
        QLCPalette *palette = doc()->palette(id);
        if (palette == nullptr || palette->type() == QLCPalette::Effect
            || QLCPalette::isEffectScoped(doc(), pals, id))
            continue;
        PaletteFade set = own.value(id);
        if (beatMs > 0)
        {
            if (set.fadeInMs > 0)
                set.fadeInMs = int(beatsToTime(set.fadeInMs, beatMs));
            set.delayMs = beatsToTime(int(set.delayMs), beatMs);
        }
        const PaletteFade played = playedFadeIn(set, fadeIn, shape);
        const QList<quint32> out = excluded.value(id);
        // As write() stacks them: a channel is the last look's that sets it.
        const auto take = [&](const QList<SceneValue> &values) {
            for (const SceneValue &scv : values)
            {
                const Fixture *fxi = doc()->fixture(scv.fxi);
                const QLCChannel *ch = fxi != nullptr ? fxi->channel(scv.channel) : nullptr;
                if (ch != nullptr && (ch->group() == QLCChannel::Pan || ch->group() == QLCChannel::Tilt)
                    && !out.contains(scv.fxi))
                    fades.insert((quint64(scv.fxi) << 32) | scv.channel, played);
            }
        };
        take(palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this));
        take(palette->valuesFromFixtures(doc(), fixtures(), this));
    }
    return fades;
}

QHash<quint32, Scene::PaletteFade> Scene::paletteFades() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_paletteFade;
}

/*****************************************************************************
 * What a look leaves out, and what it lays out over
 *****************************************************************************/

void Scene::setExcludedFixtures(quint32 paletteId, const QList<quint32> &fixtures)
{
    bool changedIt = false;
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (fixtures.isEmpty())
            changedIt = m_excluded.remove(paletteId) > 0;
        else if (m_excluded.value(paletteId) != fixtures)
        {
            m_excluded.insert(paletteId, fixtures);
            changedIt = true;
        }
    }
    if (changedIt)
        emit changed(this->id());
}

QList<quint32> Scene::excludedFixtures(quint32 paletteId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_excluded.value(paletteId);
}

QHash<quint32, QList<quint32> > Scene::excludedFixtures() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_excluded;
}

void Scene::addBaseScene(quint32 fixtureId, quint32 sceneId)
{
    if (sceneId == id())
        return;
    QMutexLocker locker(&m_bindingsMutex);
    QList<quint32> &list = m_baseScenes[fixtureId];
    list.removeAll(sceneId);
    list.append(sceneId);
}

QList<quint32> Scene::baseScenes(quint32 fixtureId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_baseScenes.value(fixtureId);
}

QHash<quint32, QList<quint32> > Scene::baseScenes() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_baseScenes;
}

void Scene::setLayoutSpan(quint32 paletteId, const LayoutSpan &span)
{
    bool changedIt = false;
    {
        QMutexLocker locker(&m_bindingsMutex);
        if (span.isEmpty())
            changedIt = m_layoutSpans.remove(paletteId) > 0;
        else if (!(m_layoutSpans.value(paletteId) == span))
        {
            m_layoutSpans.insert(paletteId, span);
            changedIt = true;
        }
    }
    if (changedIt)
        emit changed(this->id());
}

Scene::LayoutSpan Scene::layoutSpan(quint32 paletteId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_layoutSpans.value(paletteId);
}

QHash<quint32, Scene::LayoutSpan> Scene::layoutSpans() const
{
    QMutexLocker locker(&m_bindingsMutex);
    return m_layoutSpans;
}

/* Groups' members in their head order, then loose fixtures, once each, less
   @a out -- into @a all, cleared first. Read from the group's heads in place
   (fixtureList() builds a list and a set): the Aim tick asks for this. */
static void fixturesOf(const Doc *doc, const QList<quint32> &groups,
                       const QList<quint32> &fixtures, const QList<quint32> &out,
                       QList<quint32> &all)
{
    all.clear();
    if (doc == NULL)
        return;
    for (quint32 gid : groups)
    {
        const FixtureGroup *g = doc->fixtureGroup(gid);
        if (g == NULL)
            continue;
        const QMap<QLCPoint, GroupHead> heads = g->headsMap();
        for (const GroupHead &head : heads)
            if (!all.contains(head.fxi) && !out.contains(head.fxi))
                all << head.fxi;
    }
    for (quint32 fid : fixtures)
        if (!all.contains(fid) && !out.contains(fid))
            all << fid;
}

QList<quint32> Scene::layoutGroups(quint32 paletteId) const
{
    QMutexLocker locker(&m_bindingsMutex);
    const LayoutSpan span = m_layoutSpans.value(paletteId);
    return span.isEmpty() ? m_fixtureGroups : span.groups;
}

QList<quint32> Scene::layoutFixtures(quint32 paletteId) const
{
    QList<quint32> all;
    layoutFixtures(paletteId, all);
    return all;
}

void Scene::layoutFixtures(quint32 paletteId, QList<quint32> &into) const
{
    QList<quint32> groups, fixtures, out;
    {
        QMutexLocker locker(&m_bindingsMutex);
        const auto span = m_layoutSpans.constFind(paletteId);
        const bool own = (span == m_layoutSpans.constEnd() || span.value().isEmpty());
        groups = own ? m_fixtureGroups : span.value().groups;
        fixtures = own ? m_fixtures : span.value().fixtures;
        out = m_excluded.value(paletteId);
    }
    fixturesOf(doc(), groups, fixtures, out, into);
}

QList<quint32> Scene::writtenFixtures(quint32 paletteId) const
{
    QList<quint32> all;
    writtenFixtures(paletteId, all);
    return all;
}

void Scene::writtenFixtures(quint32 paletteId, QList<quint32> &into) const
{
    QList<quint32> groups, fixtures, out;
    {
        QMutexLocker locker(&m_bindingsMutex);
        groups = m_fixtureGroups;
        fixtures = m_fixtures;
        out = m_excluded.value(paletteId);
    }
    fixturesOf(doc(), groups, fixtures, out, into);
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool Scene::saveXML(QXmlStreamWriter *doc) const
{
    Q_ASSERT(doc != NULL);

    /* Function tag */
    doc->writeStartElement(KXMLQLCFunction);

    /* Common attributes */
    saveXMLCommon(doc);

    /* Declared look scope (see Scene::LookScope) — must be written here,
     *  while <Function> still only has attributes: saveXMLTempoType()/
     *  saveXMLSpeed() below write CHILD ELEMENTS, after which
     *  QXmlStreamWriter can no longer accept new attributes on <Function>. */
    if (m_lookScope == ScopeWholeStage)
    {
        doc->writeAttribute(KXMLQLCSceneLookScope, KXMLQLCSceneLookScopeWholeStage);
    }
    else if (m_lookScope == ScopeGroup)
    {
        doc->writeAttribute(KXMLQLCSceneLookScope, KXMLQLCSceneLookScopeGroupVal);
        doc->writeAttribute(KXMLQLCSceneLookScopeGroup, QString::number(m_lookScopeGroupId));
    }

    /* Tempo type */
    saveXMLTempoType(doc);

    /* Speed */
    saveXMLSpeed(doc);

    /* Transitions in and out (only when set) */
    m_transitionIn.saveXML(doc, QStringLiteral("In"));
    m_transitionOut.saveXML(doc, QStringLiteral("Out"));

    /* Channel groups */
    if (m_channelGroups.count() > 0)
    {
        QString chanGroupsIDs;
        for (int i = 0; i < m_channelGroups.size(); ++i)
        {
            if (chanGroupsIDs.isEmpty() == false)
                chanGroupsIDs.append(QString(","));
            int id = m_channelGroups.at(i);
            int val = m_channelGroupsLevels.at(i);
            chanGroupsIDs.append(QString("%1,%2").arg(id).arg(val));
        }
        doc->writeTextElement(KXMLQLCSceneChannelGroupsValues, chanGroupsIDs);
    }

    /* Scene contents */
    // make a copy of the Scene values cause we need to empty it in the process.
    // Snapshot under the lock: the MasterTimer thread mutates m_values via
    // write()/setValue() while the GUI thread serialises.
    QList<SceneValue> values;
    {
        QMutexLocker locker(&m_valueListMutex);
        values = m_values.keys();
    }

    // loop through the Scene Fixtures in the order they've been added
    // (locked copies: the MasterTimer thread reads these lists too)
    foreach (quint32 fxId, fixtures())
    {
        QStringList currFixValues;
        bool found = false;

        // look for the values that match the current Fixture ID
        for (int j = 0; j < values.count(); j++)
        {
            SceneValue scv = values.at(j);
            if (scv.fxi != fxId)
            {
                if (found == true)
                    break;
                else
                    continue;
            }

            found = true;
            currFixValues.append(QString::number(scv.channel));
            // IMPORTANT: if a Scene is hidden, so used as a container by some Sequences,
            // it must be saved with values set to zero
            currFixValues.append(QString::number(isVisible() ? scv.value : 0));
            values.removeAt(j);
            j--;
        }

        saveXMLFixtureValues(doc, fxId, currFixValues);
    }

    /* Save referenced Fixture Groups */
    foreach (quint32 groupId, fixtureGroups())
    {
        doc->writeStartElement(KXMLQLCFixtureGroup);
        doc->writeAttribute(KXMLQLCFixtureGroupID, QString::number(groupId));
        doc->writeEndElement();
    }

    /* Save referenced Palettes (+ optional per-look fade in/out overrides) */
    const QHash<quint32, PaletteFade> savedFades = paletteFades();
    foreach (quint32 pId, palettes())
    {
        doc->writeStartElement(KXMLQLCPalette);
        doc->writeAttribute(KXMLQLCPaletteID, QString::number(pId));
        const PaletteFade pf = savedFades.value(pId);
        // FadeFollow is written as it is: an older build reads it as none.
        if (pf.fadeInMs >= 0 || pf.fadeInMs == FadeFollow)
            doc->writeAttribute(KXMLQLCScenePaletteFadeIn, QString::number(pf.fadeInMs));
        if (pf.fadeOutMs >= 0 || pf.fadeOutMs == FadeFollow)
            doc->writeAttribute(KXMLQLCScenePaletteFadeOut, QString::number(pf.fadeOutMs));
        if (pf.delayMs > 0)
            doc->writeAttribute(KXMLQLCScenePaletteDelay, QString::number(pf.delayMs));
        if (pf.shape != FadeShape::Inherit)
            doc->writeAttribute(KXMLQLCScenePaletteCurve, FadeShape::toString(pf.shape));
        doc->writeEndElement();
    }

    /* What a look leaves out and lays out over (generated by the Show
       Tree; an older build skips them). Sorted, so a save is stable. */
    const QHash<quint32, QList<quint32> > excl = excludedFixtures();
    QList<quint32> exclIds = excl.keys();
    std::sort(exclIds.begin(), exclIds.end());
    foreach (quint32 pId, exclIds)
    {
        QStringList ids;
        foreach (quint32 fid, excl.value(pId))
            ids << QString::number(fid);
        doc->writeStartElement(KXMLQLCSceneExclude);
        doc->writeAttribute(KXMLQLCPalette, QString::number(pId));
        doc->writeAttribute(KXMLQLCSceneFixtures, ids.join(","));
        doc->writeEndElement();
    }
    if (plotView() != FixtureGroup::NoPlotView)
    {
        doc->writeStartElement(KXMLQLCScenePlot);
        doc->writeAttribute(KXMLQLCScenePlotView, FixtureGroup::plotViewToString(plotView()));
        doc->writeEndElement();
    }
    const QHash<quint32, LayoutSpan> spans = layoutSpans();
    QList<quint32> spanIds = spans.keys();
    std::sort(spanIds.begin(), spanIds.end());
    foreach (quint32 pId, spanIds)
    {
        QStringList groups, fixtures;
        foreach (quint32 gid, spans.value(pId).groups)
            groups << QString::number(gid);
        foreach (quint32 fid, spans.value(pId).fixtures)
            fixtures << QString::number(fid);
        doc->writeStartElement(KXMLQLCSceneSpan);
        doc->writeAttribute(KXMLQLCPalette, QString::number(pId));
        if (!groups.isEmpty())
            doc->writeAttribute(KXMLQLCSceneGroups, groups.join(","));
        if (!fixtures.isEmpty())
            doc->writeAttribute(KXMLQLCSceneFixtures, fixtures.join(","));
        doc->writeEndElement();
    }

    /* End the <Function> tag */
    doc->writeEndElement();

    return true;
}

bool Scene::saveXMLFixtureValues(QXmlStreamWriter* doc, quint32 fixtureID, QStringList const& values)
{
    doc->writeStartElement(KXMLQLCFixtureValues);
    doc->writeAttribute(KXMLQLCFixtureID, QString::number(fixtureID));
    if (values.size() > 0)
        doc->writeCharacters(values.join(","));
    doc->writeEndElement();
    return true;
}

bool Scene::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCFunction)
    {
        qWarning() << Q_FUNC_INFO << "Function node not found";
        return false;
    }

    if (root.attributes().value(KXMLQLCFunctionType).toString() != typeToString(Function::SceneType))
    {
        qWarning() << Q_FUNC_INFO << "Function is not a scene";
        return false;
    }

    /* Declared look scope (see Scene::LookScope); absent = ScopeUnset,
     * already the default. */
    {
        const QXmlStreamAttributes fnAttrs = root.attributes();
        const QString scopeStr = fnAttrs.value(KXMLQLCSceneLookScope).toString();
        if (scopeStr == KXMLQLCSceneLookScopeWholeStage)
        {
            setLookScope(ScopeWholeStage);
        }
        else if (scopeStr == KXMLQLCSceneLookScopeGroupVal)
        {
            const quint32 gid = fnAttrs.value(KXMLQLCSceneLookScopeGroup).toString().toUInt();
            setLookScope(ScopeGroup, gid);
        }
    }

    /* Load scene contents */
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCBus)
        {
            m_legacyFadeBus = root.readElementText().toUInt();
        }
        else if (root.name() == KXMLQLCFunctionSpeed)
        {
            loadXMLSpeed(root);
        }
        else if (root.name() == KXMLQLCFunctionTempoType)
        {
            loadXMLTempoType(root);
        }
        else if (root.name() == KXMLQLCSceneChannelGroups)
        {
            QString chGrpIDs = root.readElementText();
            if (chGrpIDs.isEmpty() == false)
            {
                QStringList grpArray = chGrpIDs.split(",");
                foreach (QString grp, grpArray)
                {
                    m_channelGroups.append(grp.toUInt());
                    m_channelGroupsLevels.append(0);
                }
            }
        }
        else if (root.name() == KXMLQLCSceneChannelGroupsValues)
        {
            QString chGrpIDs = root.readElementText();
            if (chGrpIDs.isEmpty() == false)
            {
                QStringList grpArray = chGrpIDs.split(",");
                for (int i = 0; i + 1 < grpArray.count(); i+=2)
                {
                    m_channelGroups.append(grpArray.at(i).toUInt());
                    m_channelGroupsLevels.append(grpArray.at(i + 1).toUInt());
                }
            }
        }
        /* "old" style XML */
        else if (root.name() == KXMLQLCFunctionValue)
        {
            /* Channel value */
            SceneValue scv;
            if (scv.loadXML(root) == true)
                setValue(scv);
        }
        /* "new" style XML */
        else if (root.name() == KXMLQLCFixtureValues)
        {
            quint32 fxi = root.attributes().value(KXMLQLCFixtureID).toString().toUInt();
            addFixture(fxi);
            QString strvals = root.readElementText();
            if (strvals.isEmpty() == false)
            {
                QStringList varray = strvals.split(",");
                for (int i = 0; i + 1 < varray.count(); i+=2)
                {
                    SceneValue scv;
                    scv.fxi = fxi;
                    scv.channel = QString(varray.at(i)).toUInt();
                    scv.value = uchar(QString(varray.at(i + 1)).toInt());
                    setValue(scv);
                }
            }
        }
        else if (root.name() == KXMLQLCFixtureGroup)
        {
            quint32 id = root.attributes().value(KXMLQLCFixtureGroupID).toString().toUInt();
            addFixtureGroup(id);
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCPalette)
        {
            quint32 id = root.attributes().value(KXMLQLCPaletteID).toString().toUInt();
            addPalette(id);
            const QXmlStreamAttributes attrs = root.attributes();
            PaletteFade pf;
            int &fadeIn = pf.fadeInMs, &fadeOut = pf.fadeOutMs;
            if (attrs.hasAttribute(KXMLQLCScenePaletteFadeIn))
                fadeIn = attrs.value(KXMLQLCScenePaletteFadeIn).toString().toInt();
            else if (attrs.hasAttribute(KXMLQLCScenePaletteFadeTime)) // legacy single value
                fadeIn = attrs.value(KXMLQLCScenePaletteFadeTime).toString().toInt();
            if (attrs.hasAttribute(KXMLQLCScenePaletteFadeOut))
                fadeOut = attrs.value(KXMLQLCScenePaletteFadeOut).toString().toInt();
            pf.delayMs = attrs.value(KXMLQLCScenePaletteDelay).toString().toUInt();
            pf.shape = FadeShape::fromString(attrs.value(KXMLQLCScenePaletteCurve).toString(), FadeShape::Inherit);
            if (!pf.isEmpty())
                setPaletteFade(id, pf);
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCSceneExclude || root.name() == KXMLQLCSceneSpan)
        {
            const QXmlStreamAttributes attrs = root.attributes();
            const quint32 pId = attrs.value(KXMLQLCPalette).toString().toUInt();
            auto ids = [&attrs](const QString &name) {
                QList<quint32> out;
                foreach (const QString &part, attrs.value(name).toString().split(",", Qt::SkipEmptyParts))
                    out << part.trimmed().toUInt();
                return out;
            };
            if (root.name() == KXMLQLCSceneExclude)
                setExcludedFixtures(pId, ids(KXMLQLCSceneFixtures));
            else
            {
                LayoutSpan span;
                span.groups = ids(KXMLQLCSceneGroups);
                span.fixtures = ids(KXMLQLCSceneFixtures);
                setLayoutSpan(pId, span);
            }
            root.skipCurrentElement();
        }
        else if (root.name() == KXMLQLCScenePlot)
        {
            setPlotView(FixtureGroup::stringToPlotView(root.attributes().value(KXMLQLCScenePlotView).toString()));
            root.skipCurrentElement();
        }
        else if (root.name() == QLatin1String("Transition"))
        {
            SceneTransition t;
            QString kind;
            t.loadXML(root, kind);
            if (kind == QLatin1String("Out"))
                m_transitionOut = t;
            else
                m_transitionIn = t;
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown scene tag:" << root.name();
            root.skipCurrentElement();
        }
    }

    return true;
}

void Scene::postLoad()
{
    // Map legacy bus speed to fixed speed values
    if (m_legacyFadeBus != Bus::invalid())
    {
        quint32 value = Bus::instance()->value(m_legacyFadeBus);
        setFadeInSpeed((value / MasterTimer::frequency()) * 1000);
        setFadeOutSpeed((value / MasterTimer::frequency()) * 1000);
    }

    // Remove such fixtures and channels that don't exist
    QMutableMapIterator <SceneValue, uchar> it(m_values);
    while (it.hasNext() == true)
    {
        SceneValue value(it.next().key());
        Fixture* fxi = doc()->fixture(value.fxi);
        if (fxi == NULL || fxi->channel(value.channel) == NULL)
            it.remove();
    }

    /* ...and looks (palettes) the file doesn't have: a later palette given
       the same id would join this scene unasked. Doc::deletePalette() does
       this for a palette deleted in the app; this is for a file that was
       saved, edited or merged without one. Ported from upstream cfb5138d.
       Quietly, as above: no changed(), the show isn't edited by opening it. */
    QList<quint32> gone;
    {
        QMutexLocker locker(&m_bindingsMutex);
        QMutableListIterator<quint32> pit(m_palettes);
        while (pit.hasNext())
        {
            const quint32 pid = pit.next();
            if (doc()->palette(pid) == NULL)
            {
                pit.remove();
                m_paletteFade.remove(pid);
                gone << pid;
            }
        }
    }
    if (gone.isEmpty() == false)
        qWarning() << "[Scene]" << name() << "refers to looks that are not in the file, dropped:" << gone;
}

/****************************************************************************
 * Flashing
 ****************************************************************************/

void Scene::flash(MasterTimer *timer, bool shouldOverride, bool forceLTP)
{
    if (flashing() == true)
        return;

    m_flashOverrides = shouldOverride;
    m_flashForceLTP = forceLTP;
    /* Show only (R7-5): a flash is a hand on a button (a VC button in
       Flash, pressed by a person, its key or its input -- or what an armed
       audio bar presses: its StampScope). Its faders take that stamp. */
    m_flashStamp.store(GenericFader::stampEpoch(), std::memory_order_relaxed);

    Q_ASSERT(timer != NULL);
    Function::flash(timer, shouldOverride, forceLTP);
    timer->registerDMXSource(this);
}

void Scene::unFlash(MasterTimer *timer)
{
    if (flashing() == false)
        return;

    Q_ASSERT(timer != NULL);
    Function::unFlash(timer);
}

/* What a flash puts out: the baked values, then each look's palettes on
   top, a channel taking the last value set for it -- the order write()
   builds a running scene's channels in. A flash read m_values only, so a
   scene made of looks (most of ours) flashed nothing, or only its leftover
   baked values (ported from upstream 260f516c, onto this fork's palettes:
   Effect looks and the colour/dimmer looks feeding them are the effect
   runner's, a lower layer's fixtures stay out, and a look's Dimmer dims a
   fixture with no dimmer of its own). Caller holds m_valueListMutex. */
QList<SceneValue> Scene::flashValuesLocked() const
{
    QList<SceneValue> out;
    QHash<quint64, int> at;
    auto put = [&out, &at](const SceneValue &scv) {
        const quint64 k = (quint64(scv.fxi) << 32) | scv.channel;
        auto it = at.constFind(k);
        if (it == at.constEnd())
        {
            at.insert(k, out.size());
            out << scv;
        }
        else
            out[it.value()] = scv;
    };

    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
        put(it.key());

    if (doc() == NULL)
        return out;

    const QList<quint32> pals = runtimePalettes();
    const QHash<quint32, QList<quint32> > excluded = excludedFixtures();
    for (quint32 paletteID : pals)
    {
        QLCPalette *palette = doc()->palette(paletteID);
        if (palette == NULL || palette->type() == QLCPalette::Effect)
            continue;
        if (QLCPalette::isEffectScoped(doc(), pals, paletteID))
            continue;

        const int cOff = QLCPalette::colorSetOffset(doc(), pals, paletteID);
        const QList<quint32> outList = excluded.value(paletteID);
        const QSet<quint32> skip(outList.constBegin(), outList.constEnd());
        const QList<SceneValue> fromGroups =
                palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this, cOff);
        for (const SceneValue &scv : fromGroups)
            if (!skip.contains(scv.fxi))
                put(scv);
        const QList<SceneValue> fromFixtures =
                palette->valuesFromFixtures(doc(), fixtures(), this, cOff);
        for (const SceneValue &scv : fromFixtures)
            if (!skip.contains(scv.fxi))
                put(scv);
    }

    const int lookDim = QLCPalette::lookDimmerValue(doc(), pals);
    for (SceneValue &scv : out)
        scv.value = QLCPalette::dimScaleWithoutDimmer(doc()->fixture(scv.fxi), scv.channel,
                                                      scv.value, lookDim);
    return out;
}

void Scene::writeDMX(MasterTimer *timer, QList<Universe *> ua)
{
    Q_ASSERT(timer != NULL);

    if (flashing() == true)
    {
        if (m_fadersMap.isEmpty())
        {
            // Keep HTP and LTP channels up. Flash is more or less a forceful intervention
            // so enforce all values that the user has chosen to flash.
            // Lock m_values: it may be mutated by slotFixtureRemoved() on the
            // edit thread while this runs on the MasterTimer thread.
            QMutexLocker locker(&m_valueListMutex);
            const QList<SceneValue> values = flashValuesLocked();
            for (const SceneValue &sv : values)
            {
                FadeChannel fc(doc(), sv.fxi, sv.channel);
                quint32 universe = fc.universe();
                // Universe::invalid() too, or one deleted with lights in it
                if (universe >= quint32(ua.count()))
                    continue;

                QSharedPointer<GenericFader> fader = m_fadersMap.value(universe, QSharedPointer<GenericFader>());
                if (fader.isNull())
                {
                    fader = ua[universe]->requestFader(m_flashOverrides ? Universe::Flashing : Universe::Auto);

                    fader->adjustIntensity(getAttributeValue(Intensity));
                    fader->setBlendMode(blendMode());
                    fader->setName(name());
                    fader->setParentFunctionID(id());
                    m_fadersMap[universe] = fader;
                }
                fader->setLiveEpoch(m_flashStamp.load(std::memory_order_relaxed));

                if (m_flashForceLTP)
                    fc.addFlag(FadeChannel::ForceLTP);
                fc.setTarget(sv.value);
                fc.addFlag(FadeChannel::Flashing);
                fader->add(fc);
            }
        }
    }
    else
    {
        handleFadersEnd(timer);
        timer->unregisterDMXSource(this);
    }
}

/****************************************************************************
 * Running
 ****************************************************************************/

void Scene::processValue(MasterTimer *timer, QList<Universe*> ua, const PaletteFade &fade, SceneValue &scv)
{
    const uint fadeIn = uint(fade.fadeInMs);
    Fixture *fixture = doc()->fixture(scv.fxi);

    if (fixture == NULL)
        return;

    int universeIndex = floor((fixture->universeAddress() + scv.channel) / 512);
    if (universeIndex >= ua.count())
        return;

    Universe *universe = ua.at(universeIndex);

    QSharedPointer<GenericFader> fader = m_fadersMap.value(universe->id(), QSharedPointer<GenericFader>());
    if (fader.isNull())
    {
        // fadePriority() is normally Auto; the Show timeline lowers it to
        // Background so a Virtual Console action (Auto) overrides this scene on
        // the channels it touches (Operate-mode VC-vs-timeline arbitration).
        fader = universe->requestFader(Universe::FaderPriority(editFaderPriority()));
        fader->adjustIntensity(getAttributeValue(Intensity));
        fader->setBlendMode(blendMode());
        fader->setName(name());
        fader->setParentFunctionID(id());
        fader->setParentIntensity(getAttributeValue(ParentIntensity));
        fader->setHandleSecondary(true);
        if (m_hitOverrideApplied)
        {
            // An override hit (Collection::setHitOverride): the fader mixes
            // over what plays, intensity too, coming in over the fade in.
            uint in = overrideFadeInSpeed() == defaultSpeed() ? fadeInSpeed() : overrideFadeInSpeed();
            if (tempoType() == Beats)
                in = beatsToTime(in, timer->beatTimeDuration());
            fader->startOverrideMix(in == infiniteSpeed() ? 0 : in, inheritedFadeShape());
        }
        m_fadersMap[universe->id()] = fader;
    }

    GenericFader::ChannelRef fc = fader->getChannelFader(doc(), universe, scv.fxi, scv.channel);
    int chIndex = fc->channelIndex(scv.channel);
    // Being let go of (its fixture left the group) and back again: kept.
    if (fc->flags() & FadeChannel::Release)
        fc->removeFlag(FadeChannel::Release | FadeChannel::SetTarget | FadeChannel::AutoRemove);

    /** If a blend Function has been set, check if this channel needs to
     *  be blended from a previous value. If so, mark it for crossfade
     *  and set its current value */
    if (blendFunctionID() != Function::invalidId())
    {
        // blendScene != this is REQUIRED, not just sensible: write() already holds
        // this scene's m_valueListMutex, and checkValue()/value() below re-lock it.
        // A self-referential blend (blendFunctionID == our own id, e.g. set by a
        // stray programmer action) would therefore self-deadlock the non-recursive
        // mutex and wedge the whole MasterTimer tick. A scene cannot crossfade from
        // itself anyway, so skip it.
        Scene *blendScene = qobject_cast<Scene *>(doc()->function(blendFunctionID()));
        if (blendScene != NULL && blendScene != this && blendScene->checkValue(scv))
        {
            fc->addFlag(FadeChannel::CrossFade);
            fc->setCurrent(blendScene->value(scv.fxi, scv.channel), chIndex);
            qDebug() << "----- BLEND from Scene" << blendScene->name()
                     << ", fixture:" << scv.fxi << ", channel:" << scv.channel << ", value:" << fc->current();
        }
    }
    else
    {
        //qDebug() << "Scene" << name() << "add channel" << scv.channel << "from" << fc->current(chIndex) << "to" << scv.value;
    }

    fc->setStart(fc->current(chIndex), chIndex);
    fc->setTarget(scv.value, chIndex);
    if (m_editOverrideApplied)
        fc->addFlag(FadeChannel::Override | FadeChannel::EditOverride);

    if (fc->canFade() == false)
    {
        fc->setFadeTime(0);
    }
    else
    {
        if (tempoType() == Beats)
        {
            int fadeInTime = beatsToTime(fadeIn, timer->beatTimeDuration());
            const int beatOffset = (m_passBeatOffset != INT_MIN)
                    ? m_passBeatOffset : timer->nextBeatTimeOffset();

            if (fadeInTime - beatOffset > 0)
                fc->setFadeTime(fadeInTime - beatOffset);
            else
                fc->setFadeTime(fadeInTime);
        }
        else
        {
            fc->setFadeTime(fadeIn);
        }
    }

    /* Its look's own wait before it starts (0 for most). Not in Design's
       preview: it shows what the cue ends up as, not its way there --
       but for a Replay, which is the way there. */
    const uint delayMs = m_editOverride && !m_playWaits ? 0 : fade.delayMs;
    const uint wait = tempoType() == Beats ? beatsToTime(int(delayMs), timer->beatTimeDuration()) : delayMs;
    fc->setDelay(wait);

    /* Arriving by a transition: this head when the transition reaches it,
       over its share of the time -- in place of the fade. */
    if (m_applyTransitionIn)
    {
        uint delay = 0, headFade = 0;
        m_transitionIn.timing(m_transitionMapIn.placeForChannel(fixture, scv.channel), delay, headFade);
        fc->setFadeTime(fc->canFade() ? headFade : 0);
        fc->setDelay(wait + delay);
    }
    fc->setFadeShape(fade.shape);

    // An override hit's channels are its values at once: its fader's mix
    // is the fade (from what plays under it, not from 0).
    if (m_hitOverrideApplied)
    {
        fc->setFadeTime(0);
        fc->setDelay(0);
    }
    if (m_snap || (m_startDark.contains(scv.fxi) && isPositionChannel(fixture, scv.channel)))
    {
        fc->setFadeTime(0);
        fc->setDelay(0);
    }
}

void Scene::slotFixtureGroupChanged(quint32 id)
{
    Q_UNUSED(id)
    if (!isRunning())
        return;
    QMutexLocker locker(&m_valueListMutex);
    m_regroupRequested = true;
}

QSet<quint32> Scene::groupMembers() const
{
    QSet<quint32> ids;
    foreach (quint32 gid, fixtureGroups())
    {
        FixtureGroup *grp = doc()->fixtureGroup(gid);
        if (grp == NULL)
            continue;
        foreach (quint32 fid, grp->fixtureList())
            ids.insert(fid);
    }
    return ids;
}

void Scene::followGroupMembers(MasterTimer *timer, QList<Universe *> ua)
{
    m_regroupRequested = false;
    const QSet<quint32> now = groupMembers();
    if (now == m_groupMembers)
        return;
    // A fixture the scene names itself is played either way.
    QSet<quint32> direct;
    foreach (quint32 fid, fixtures())
        direct.insert(fid);
    const QSet<quint32> left = m_groupMembers - now - direct;
    const QSet<quint32> joined = now - m_groupMembers - direct;
    m_groupMembers = now;

    /* Who left: let go as the scene stopping would -- over its fade-out,
       or at once. A value the scene holds for the fixture itself stays. */
    if (!left.isEmpty())
    {
        uint fadeOut = overrideFadeOutSpeed() == defaultSpeed() ? fadeOutSpeed() : overrideFadeOutSpeed();
        if (tempoType() == Beats)
            fadeOut = beatsToTime(fadeOut, timer->beatTimeDuration());
        QSet<quint64> baked;
        for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
            baked.insert((quint64(it.key().fxi) << 32) | it.key().channel);
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (fader.isNull())
                continue;
            fader->release([&left, &baked](const FadeChannel &fc) {
                return left.contains(fc.fixture())
                       && !baked.contains((quint64(fc.fixture()) << 32) | fc.channel());
            }, fadeOut);
        }
        foreach (quint32 fid, left)
            m_sightDimmed.remove(fid);
    }

    /* Who joined: the looks, by the build's rules (each channel the last
       look's), fading in over each look's fade-in. */
    if (joined.isEmpty())
        return;
    const uint fadeIn = overrideFadeInSpeed() == defaultSpeed() ? fadeInSpeed() : overrideFadeInSpeed();
    const int shape = inheritedFadeShape();
    QList<QPair<SceneValue, PaletteFade> > stack;
    QHash<quint64, int> stackAt;
    const QHash<quint32, PaletteFade> paletteFadeMap = paletteFades();
    const QList<quint32> pals = runtimePalettes();
    const QHash<quint32, QList<quint32> > excluded = excludedFixtures();
    foreach (quint32 paletteID, pals)
    {
        QLCPalette *palette = doc()->palette(paletteID);
        if (palette == NULL || palette->type() == QLCPalette::Effect)
            continue;
        if (QLCPalette::isEffectScoped(doc(), pals, paletteID))
            continue;
        const PaletteFade pFade = playedFadeIn(paletteFadeMap.value(paletteID), fadeIn, shape);
        const int cOff = QLCPalette::colorSetOffset(doc(), pals, paletteID);
        const QList<quint32> outList = excluded.value(paletteID);
        foreach (SceneValue scv, palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this, cOff))
        {
            if (!joined.contains(scv.fxi) || outList.contains(scv.fxi))
                continue;
            const quint64 k = (quint64(scv.fxi) << 32) | scv.channel;
            auto at = stackAt.constFind(k);
            if (at == stackAt.constEnd())
            {
                stackAt.insert(k, stack.size());
                stack << qMakePair(scv, pFade);
            }
            else
                stack[at.value()] = qMakePair(scv, pFade);
        }
    }
    const int lookDim = QLCPalette::lookDimmerValue(doc(), pals);
    m_passBeatOffset = (tempoType() == Beats) ? timer->nextBeatTimeOffset() : INT_MIN;
    for (int i = 0; i < stack.size(); ++i)
    {
        SceneValue &scv = stack[i].first;
        scv.value = QLCPalette::dimScaleWithoutDimmer(doc()->fixture(scv.fxi), scv.channel,
                                                      scv.value, lookDim);
        processValue(timer, ua, stack.at(i).second, scv);
    }
    m_passBeatOffset = INT_MIN;
}

QList<quint32> Scene::transitionFixtures() const
{
    QList<quint32> ids;
    foreach (quint32 gid, fixtureGroups())
    {
        if (FixtureGroup *grp = doc()->fixtureGroup(gid))
        {
            foreach (quint32 fid, grp->fixtureList())
            {
                if (!ids.contains(fid))
                    ids << fid;
            }
        }
    }
    foreach (quint32 fid, fixtures())
        if (!ids.contains(fid))
            ids << fid;
    return ids;
}

void Scene::handleFadersEnd(MasterTimer *timer)
{
    if (m_snap)
    {
        {
            QMutexLocker locker(&m_valueListMutex);
            dismissAllFaders();
            m_fadersMap.clear();
            m_editOverrideApplied = false;
            m_hitOverrideApplied = false;
        }
        setBlendFunctionID(Function::invalidId());
        return;
    }

    uint fadeout = overrideFadeOutSpeed() == defaultSpeed() ? fadeOutSpeed() : overrideFadeOutSpeed();
    if (tempoType() == Beats)
        fadeout = beatsToTime(fadeout, timer->beatTimeDuration());

    // Per-look fade-OUT overrides: resolve each palette that carries an explicit
    // fade-out into the channels it drives (keyed by channelHash), so those
    // channels release over their own time while the rest use the scene fade-out.
    // Lets a look "pulse" (e.g. snap in, release slow).
    // Its own curve goes the same way.
    const int shape = inheritedFadeShape();
    QHash<quint32, int> channelShape;
    QHash<quint32, uint> channelFadeOut;
    // One of them on a channel, not only on a look: a Dimmer look's own fade
    // drives nothing on lights with no dimmer channel (they stayed lit for
    // good, a fader told to fade out over no time and nothing else).
    bool anyPositiveOverride = false;
    const QHash<quint32, PaletteFade> paletteFadeMap = paletteFades();
    for (QHash<quint32, PaletteFade>::const_iterator pit = paletteFadeMap.constBegin();
         pit != paletteFadeMap.constEnd(); ++pit)
    {
        const int outMs = pit.value().fadeOutMs;
        const int outShape = pit.value().shape;
        if (outMs < 0 && outShape == FadeShape::Inherit)
            continue;
        QLCPalette *palette = doc()->palette(pit.key());
        if (palette == NULL || palette->type() == QLCPalette::Effect)
            continue;
        if (QLCPalette::isEffectScoped(doc(), palettes(), pit.key()))
            continue;  // effect-scoped colour is not painted, so no fade-out for it
        uint t = uint(qMax(0, outMs));
        if (tempoType() == Beats)
            t = beatsToTime(t, timer->beatTimeDuration());
        const int cOff = QLCPalette::colorSetOffset(doc(), palettes(), pit.key());
        QList<SceneValue> vals = palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this, cOff);
        vals += palette->valuesFromFixtures(doc(), fixtures(), this, cOff);
        const QList<quint32> out = excludedFixtures(pit.key());
        foreach (const SceneValue &scv, vals)
        {
            if (out.contains(scv.fxi))
                continue;
            const quint32 hash = GenericFader::channelHash(scv.fxi, scv.channel);
            if (outMs >= 0)
            {
                channelFadeOut.insert(hash, t);
                anyPositiveOverride = anyPositiveOverride || t > 0;
            }
            if (outShape != FadeShape::Inherit)
                channelShape.insert(hash, outShape);
        }
    }

    /* If no fade out is needed at all, dismiss all the requested faders.
     * Otherwise, set the faders to fade out (honouring per-look overrides) and
     * let Universe dismiss them when done. */
    // Guard m_fadersMap against resetRuntime()/adjustAttribute() etc. on the GUI
    // thread. Lock scope ends before setBlendFunctionID() below, which re-locks.
    {
        QMutexLocker locker(&m_valueListMutex);
        /* Let go of by the edit as it stops: the fade-out runs HTP again, so
           an intensity fades into what plays underneath rather than forcing
           it down to zero. (The fader keeps its place: an LTP channel fades
           to the value under it.) */
        if (m_editOverrideApplied && !m_editOverride)
        {
            foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
                if (!fader.isNull())
                    fader->setChannelsFlag(FadeChannel::Override | FadeChannel::EditOverride, false);
            m_editOverrideApplied = false;
        }
        if (m_hitOverrideApplied)
        {
            /* An override hit let go of: each channel back to what plays
               under it (each frame's), over the fade out. */
            foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
                if (!fader.isNull())
                    fader->releaseOverrideMix(fadeout, shape);
            m_hitOverrideApplied = false;
        }
        else if (m_transitionOut.isActive() && tempoType() != Beats)
        {
            /* Leaving by a transition: every channel fades out, each head
               when the transition reaches it, over its share of the time. */
            const TransitionMap map(doc(), transitionFixtures(), m_transitionOut.shape);
            const SceneTransition out = m_transitionOut;
            Doc *d = doc();
            foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
            {
                if (fader.isNull())
                    continue;
                fader->setFadeOut(true, out.time);
                fader->setChannelTimings([&map, &out, d](const FadeChannel &fc, uint &fade, uint &delay) {
                    out.timing(map.placeForChannel(d->fixture(fc.fixture()), fc.channel()), delay, fade);
                    return true;
                });
                fader->setFadeShapes(shape, channelShape);
            }
        }
        else if (fadeout == 0 && anyPositiveOverride == false)
        {
            dismissAllFaders();
        }
        else if (channelFadeOut.isEmpty())
        {
            foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
            {
                if (fader.isNull())
                    continue;
                fader->setFadeOut(true, fadeout, shape);
                if (!channelShape.isEmpty())
                    fader->setFadeShapes(shape, channelShape);
            }
        }
        else
        {
            foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
            {
                if (fader.isNull())
                    continue;
                fader->setFadeOut(true, fadeout, channelFadeOut);
                fader->setFadeShapes(shape, channelShape);
            }
        }

        m_fadersMap.clear();
    }

    // autonomously reset a blend function if set
    setBlendFunctionID(Function::invalidId());
}

/* The channels a head blocked from its target is dimmed by: its dimmers --
   the master and any head dimmer -- or, with none, everything that makes its
   light (a colour-mixing head with no dimmer of its own). */
static QList<quint32> sightDimChannels(const Fixture *fixture)
{
    QList<quint32> dimmers, emitters;
    if (fixture == NULL)
        return dimmers;
    for (quint32 c = 0; c < fixture->channels(); ++c)
    {
        const QLCChannel *ch = fixture->channel(c);
        if (ch == NULL || ch->group() != QLCChannel::Intensity)
            continue;
        if (ch->colour() == QLCChannel::NoColour)
            dimmers << c;
        else
            emitters << c;
    }
    return dimmers.isEmpty() ? emitters : dimmers;
}

/* How long a head blocked from its target takes to go out, and to come back. */
static const uint SIGHT_FADE_MS = 400;

void Scene::fadeChannelTo(QList<Universe *> ua, quint32 fxi, quint32 channel, uchar value, uint ms)
{
    Fixture *fixture = doc()->fixture(fxi);
    if (fixture == NULL)
        return;
    const int universeIndex = int(floor((fixture->universeAddress() + channel) / 512));
    if (universeIndex < 0 || universeIndex >= ua.count())
        return;
    Universe *universe = ua.at(universeIndex);
    QSharedPointer<GenericFader> fader = m_fadersMap.value(universe->id(), QSharedPointer<GenericFader>());
    if (fader.isNull())
        return;     // nothing of this scene's on that universe to take down
    GenericFader::ChannelRef fc = fader->getChannelFader(doc(), universe, fxi, channel);
    const int chIndex = fc->channelIndex(channel);
    fc->setStart(fc->current(chIndex), chIndex);
    fc->setTarget(value, chIndex);
    fc->setFadeTime(fc->canFade() ? ms : 0);
    fc->setElapsed(0);
    fc->setReady(false);
}

void Scene::updateSightDim(QList<Universe *> ua)
{
    AimSolver::blockedDimmedFixtures(doc(), this, m_sightBlocked);
    /* The same heads as last tick -- nearly every tick: nothing to fade, and
       nothing built to find that out. */
    bool same = (m_sightBlocked.size() == m_sightDimmed.size());
    for (int i = 0; same && i < m_sightBlocked.size(); ++i)
        same = m_sightDimmed.contains(m_sightBlocked.at(i));
    if (same)
        return;
    const QSet<quint32> now(m_sightBlocked.constBegin(), m_sightBlocked.constEnd());

    const QSet<quint32> going = now - m_sightDimmed;
    const QSet<quint32> coming = m_sightDimmed - now;
    m_sightDimmed = now;

    foreach (quint32 fid, going)
        foreach (quint32 ch, sightDimChannels(doc()->fixture(fid)))
            fadeChannelTo(ua, fid, ch, 0, SIGHT_FADE_MS);

    if (coming.isEmpty())
        return;

    /* Clear again: back to what the look gives it -- resolved as the full
       build does (baked values, then each look in order, the last wins). */
    QHash<quint64, uchar> want;
    auto keyOf = [](quint32 fxi, quint32 ch) { return (quint64(fxi) << 32) | ch; };
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
        if (coming.contains(it.key().fxi))
            want.insert(keyOf(it.key().fxi, it.key().channel), it.key().value);
    const QList<quint32> pals = runtimePalettes();
    foreach (quint32 paletteID, pals)
    {
        QLCPalette *palette = doc()->palette(paletteID);
        if (palette == NULL || palette->type() == QLCPalette::Effect
            || QLCPalette::isEffectScoped(doc(), pals, paletteID))
            continue;
        const int cOff = QLCPalette::colorSetOffset(doc(), pals, paletteID);
        QList<SceneValue> vals = palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this, cOff);
        vals += palette->valuesFromFixtures(doc(), fixtures(), this, cOff);
        foreach (const SceneValue &scv, vals)
            if (coming.contains(scv.fxi))
                want.insert(keyOf(scv.fxi, scv.channel), scv.value);
    }
    const int lookDim = QLCPalette::lookDimmerValue(doc(), pals);
    foreach (quint32 fid, coming)
    {
        Fixture *fixture = doc()->fixture(fid);
        foreach (quint32 ch, sightDimChannels(fixture))
        {
            const uchar v = QLCPalette::dimScaleWithoutDimmer(fixture, ch,
                                                              want.value(keyOf(fid, ch), 0), lookDim);
            fadeChannelTo(ua, fid, ch, v, SIGHT_FADE_MS);
        }
    }
}

void Scene::write(MasterTimer *timer, QList<Universe*> ua)
{
    //qDebug() << Q_FUNC_INFO << elapsed();

    bool empty = false;
    {
        // Both lists are mutated by the GUI thread; read them under their locks
        // rather than bare (this runs on the MasterTimer thread).
        QMutexLocker vLocker(&m_valueListMutex);
        const bool noValues = m_values.isEmpty();
        vLocker.unlock();
        QMutexLocker bLocker(&m_bindingsMutex);
        empty = noValues && m_palettes.isEmpty()
                && m_trialPalette == QLCPalette::invalidId();
    }

    if (empty)
    {
        qDebug() << "[Scene] write: SELF-STOPPING" << id() << name() << "(no values or palettes)";
        stop(FunctionParent::master());
        return;
    }

    if (m_raiseWrites.load(std::memory_order_relaxed) > 0)
    {
        --m_raiseWrites;
        raiseFaders(ua);
    }

    // Hold m_valueListMutex across the whole faders-map build, not just the
    // m_values loop: resetRuntime() (UI thread) clears m_fadersMap under the
    // same lock, so the isEmpty() check + (re)build here must be guarded too
    // or the two threads race on the map (crash). processValue() doesn't take
    // this lock, so a single locker here is safe (no recursive deadlock).
    {
        QMutexLocker locker(&m_valueListMutex);
        if (m_fadersMap.isEmpty())
        {
            m_editOverrideApplied = overrideWanted();
            m_hitOverrideApplied = fadePriority() == int(Universe::HitOverride);
            // full build already resolves positions and palette values
            m_reaimRequested = false;
            m_reaimDark.clear();
            m_repaletteRequested = false;
            m_regroupRequested = false;
            m_groupMembers = groupMembers();
            uint fadeIn = overrideFadeInSpeed() == defaultSpeed() ? fadeInSpeed() : overrideFadeInSpeed();
            // Arriving by a transition: where each head falls in it.
            m_applyTransitionIn = m_transitionIn.isActive() && tempoType() != Beats;
            m_transitionMapIn = m_applyTransitionIn
                ? TransitionMap(doc(), transitionFixtures(), m_transitionIn.shape) : TransitionMap();

            // Baked values first, then palettes — so an applied look (palette)
            // is PARAMOUNT and overrides any leftover baked value on the same
            // channel (processValue applied later wins). The Programming tab
            // also strips baked values a palette covers when it's applied, so
            // conflicts are rare; this is the runtime safety net.
            /* Read top to bottom, the lowest wins: baked values, then each
               look in the list order, each channel taking the LAST value set
               for it -- resolved here, so the fader is handed one value a
               channel and never merges two looks highest-wins (Blue then Red
               was magenta; two Pan/Tilt looks kept the bigger pan). */
            const int shape = inheritedFadeShape();
            // The scene's own fade: what no look times itself.
            const PaletteFade sceneFade = playedFadeIn(PaletteFade(), fadeIn, shape);
            QList<QPair<SceneValue, PaletteFade> > stack;
            QHash<quint64, int> stackAt;
            auto put = [&stack, &stackAt](const SceneValue &scv, const PaletteFade &fade) {
                const quint64 k = (quint64(scv.fxi) << 32) | scv.channel;
                auto at = stackAt.constFind(k);
                if (at == stackAt.constEnd())
                {
                    stackAt.insert(k, stack.size());
                    stack << qMakePair(scv, fade);
                }
                else
                    stack[at.value()] = qMakePair(scv, fade);
            };
            /* A WLED in effect mode: its effect settings are LTP and would
               latch on the last effect sent (a colour cue after a Fireworks
               Starburst kept the bursts). Under everything this scene sets,
               they are at rest -- their defaults, Solid -- so a look that sets only a colour
               shows it solid, and an effect that lets go (Release) leaves
               Solid. They snap: an effect number part way is another effect. */
            {
                QList<quint32> on = fixtures();
                for (quint32 gid : fixtureGroups())
                    if (FixtureGroup *g = doc()->fixtureGroup(gid))
                        on << g->fixtureList();
                for (quint32 fid : std::as_const(on))
                {
                    const QList<QPair<int, int> > rest = WledFixture::settingsAtRest(doc()->fixture(fid));
                    for (const QPair<int, int> &r : rest)
                        put(SceneValue(fid, quint32(r.first), uchar(r.second)), playedFadeIn(PaletteFade(), 0, shape));
                }
            }
            QMapIterator <SceneValue, uchar> it(m_values);
            while (it.hasNext() == true)
            {
                SceneValue scv(it.next().key());
                put(scv, sceneFade);
            }

            // Per-look fade-IN overrides: a palette with its own explicit fade-in
            // uses it for its channels only; the rest fall back to the step/scene
            // fadeIn. Lets colour snap while movers glide within one cue.
            const QHash<quint32, PaletteFade> paletteFadeMap = paletteFades();
            // The look's palettes plus one being tried on (setTrialPalette).
            const QList<quint32> pals = runtimePalettes();
            // Fixtures a look leaves out (a lower layer sets it there):
            // read once, under m_bindingsMutex (m_valueListMutex -> it).
            const QHash<quint32, QList<quint32> > excluded = excludedFixtures();

            foreach (quint32 paletteID, pals)
            {
                QLCPalette *palette = doc()->palette(paletteID);
                if (palette == NULL)
                    continue;
                if (palette->type() == QLCPalette::Effect)
                    continue; // EffectScriptRunner handles these as a DMXSource
                // A Colour/Dimmer palette AFTER an Effect in the list belongs to
                // the effect (feeds its colours), so it is NOT painted as a static
                // base — see QLCPalette::isEffectScoped.
                if (QLCPalette::isEffectScoped(doc(), pals, paletteID))
                    continue;

                const PaletteFade pFade = playedFadeIn(paletteFadeMap.value(paletteID), fadeIn, shape);
                const int cOff = QLCPalette::colorSetOffset(doc(), pals, paletteID);

                const QList<quint32> outList = excluded.value(paletteID);
                const QSet<quint32> out(outList.constBegin(), outList.constEnd());
                foreach (SceneValue scv, palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this, cOff))
                    if (!out.contains(scv.fxi))
                        put(scv, pFade);

                foreach (SceneValue scv, palette->valuesFromFixtures(doc(), fixtures(), this, cOff))
                    if (!out.contains(scv.fxi))
                        put(scv, pFade);
            }
            // A fixture with no dimmer of its own: the look's Dimmer dims its
            // colour (as it does an effect's colour on it).
            const int lookDim = QLCPalette::lookDimmerValue(doc(), pals);
            // Line of sight: an Aim look that dims the heads that cannot see
            // its target starts them out (only when one asks for it).
            m_sightDimmed.clear();
            AimSolver::blockedDimmedFixtures(doc(), this, m_sightBlocked);
            for (quint32 fid : m_sightBlocked)
                m_sightDimmed.insert(fid);
            QHash<quint32, QList<quint32> > sightChannels;
            foreach (quint32 fid, m_sightDimmed)
                sightChannels.insert(fid, sightDimChannels(doc()->fixture(fid)));
            // every channel of this start fades to the same beat
            m_passBeatOffset = (tempoType() == Beats) ? timer->nextBeatTimeOffset() : INT_MIN;
            m_unlit.clear();
            // A follow spot's light that is out comes up on its subject; one
            // that is lit goes there from where it is, over the fade.
            m_startDark = followLightsOut(ua);
            QHash<quint32, bool> unlit;     // setColourOnly(): asked once a light
            for (int i = 0; i < stack.size(); ++i)
            {
                SceneValue &scv = stack[i].first;
                scv.value = QLCPalette::dimScaleWithoutDimmer(doc()->fixture(scv.fxi), scv.channel,
                                                              scv.value, lookDim);
                if (sightChannels.value(scv.fxi).contains(scv.channel))
                    scv.value = 0;
                if (m_colourOnly && !unlit.contains(scv.fxi))
                    unlit.insert(scv.fxi, isUnlit(ua, scv.fxi));
                if (unlit.value(scv.fxi, false))
                    m_unlit[scv.fxi] << stack.at(i);
                else
                    processValue(timer, ua, stack.at(i).second, scv);
            }
            m_passBeatOffset = INT_MIN;
            m_startDark.clear();
            m_applyTransitionIn = false;   // the start only, not a later re-aim

            // Its effects draw on the event loop: hold until they have
            // (the runner hears the Doc's own timer only).
            m_effectsToDraw.clear();
            if (doc()->effectScriptRunner() != nullptr && timer == doc()->masterTimer())
                for (quint32 pid : pals)
                    if (QLCPalette *p = doc()->palette(pid))
                        if (p->type() == QLCPalette::Effect)
                            m_effectsToDraw << pid;
            if (!m_effectsToDraw.isEmpty())
                doc()->effectScriptRunner()->keepStage(ua);
            m_effectHoldFrom = elapsed();
        }
        else
        {
            applyEditOverride(ua);
            if (m_regroupRequested)
                followGroupMembers(timer, ua);
            // A colour with no intensity: on the lights lit since (a GO under a held hit).
            for (auto it = m_unlit.begin(); it != m_unlit.end(); )
            {
                if (isUnlit(ua, it.key()))
                {
                    ++it;
                    continue;
                }
                for (auto &v : it.value())
                    processValue(timer, ua, v.second, v.first);
                it = m_unlit.erase(it);
            }
        }

        if (m_reaimRequested || m_repaletteRequested)
        {
            // Re-resolve palettes into the EXISTING faders (replace channels in
            // place, 0-time) instead of tearing the fader map down and rebuilding
            // it. A rebuild restarts the scene's fade-in, which the user sees as
            // the whole rig blinking — and while a slider is being dragged that
            // would happen on EVERY tick.
            //
            //   reaim     — a target moved: touch position palettes ONLY, so the
            //               dimmer/colour faders are left strictly alone.
            //   repalette — the programmer edited a palette's value: refresh every
            //               palette, since any type may have changed.
            const bool positionsOnly = !m_repaletteRequested;
            const uint reaimFade = positionsOnly ? m_reaimFade : 0;
            const bool keepFades = positionsOnly && m_reaimKeepFades;
            m_reaimRequested = false;
            m_repaletteRequested = false;
            m_reaimFade = 0;
            m_reaimKeepFades = false;
            const QSet<quint32> fromDark = m_reaimDark;
            m_reaimDark.clear();

            const int lookDim = QLCPalette::lookDimmerValue(doc(), runtimePalettes());
            auto replaceOne = [&](const SceneValue &scv) {
                Fixture *fixture = doc()->fixture(scv.fxi);
                if (fixture == NULL) return;
                if (m_unlit.contains(scv.fxi)) return;      // no intensity: still dark
                quint32 universe = fixture->universe();
                if (!m_fadersMap.contains(universe)) return;
                uchar v = QLCPalette::dimScaleWithoutDimmer(fixture, scv.channel, scv.value, lookDim);
                // A head dimmed for want of line of sight stays down.
                if (m_sightDimmed.contains(scv.fxi) && sightDimChannels(fixture).contains(scv.channel))
                    v = 0;
                FadeChannel fc(doc(), scv.fxi, scv.channel);
                /* A fine channel goes in its coarse one's fade, as the start
                   has it: a fade that took the two together for the coarse
                   one swung the head right round on its way. */
                FadeChannel was;
                const bool held = m_fadersMap[universe]->fadeOf(scv.fxi, scv.channel, fc.primaryChannel(), was);
                GenericFader::RunningFade rf;
                if (held)
                {
                    int part = was.indexOf(scv.channel);
                    if (part < 0)
                    {
                        was.addChannel(scv.channel);
                        part = was.channelCount() - 1;
                        was.setStart(v, part);
                        was.setCurrent(v, part);
                    }
                    rf = GenericFader::runningFade(was);
                    was.setTarget(v, part);
                    const int flags = part == 0 ? fc.flags() : was.flags() & ~FadeChannel::CrossFade;
                    fc = was;
                    fc.setFlags(flags);
                    fc.setElapsed(0);
                    fc.setReady(false);
                }
                const quint32 to = held ? was.target() : v;
                /* A blocking change moves the heads over the cue's fade in,
                   from where they are now (BLOCKING.md). */
                const bool running = reaimFade > 0 && held && !fromDark.contains(scv.fxi);
                quint32 from = running ? rf.current : to;
                quint32 current = from;
                uint fade = from == to ? 0 : reaimFade, delay = 0;
                int shape = inheritedFadeShape();
                /* The follow spot's beam-size re-aim (requestReaim(..., true)):
                   whatever moves the heads now keeps going as it was -- a
                   fade its time left, a transition's head its wait, a manual
                   crossfade its morph -- only toward the new aim. */
                if (running && keepFades)
                {
                    if (rf.crossFade)
                    {
                        from = rf.start;
                        fade = 0;
                        fc.addFlag(FadeChannel::CrossFade);
                    }
                    else if (rf.delayLeft > 0 || rf.fadeLeft > 0)
                    {
                        delay = rf.delayLeft;
                        fade = rf.fadeLeft;
                        // Not begun: its curve whole. Under way: straight
                        // from here -- easing off again at each re-aim, it
                        // would crawl and then jump.
                        shape = rf.delayLeft > 0 ? rf.shape : int(FadeShape::Linear);
                    }
                }
                fc.setStart(from);
                fc.setTarget(to);
                fc.setCurrent(current);
                fc.setFadeTime(fade);
                fc.setDelay(delay);         // after: setFadeTime() clears it
                fc.setFadeShape(shape);     // ... and this
                if (m_editOverrideApplied)
                    fc.addFlag(FadeChannel::Override | FadeChannel::EditOverride);
                m_fadersMap[universe]->replace(fc);
            };

            const QList<quint32> pals = runtimePalettes();
            const QHash<quint32, QList<quint32> > excluded = excludedFixtures();
            foreach (quint32 paletteID, pals)
            {
                QLCPalette *palette = doc()->palette(paletteID);
                if (palette == NULL) continue;
                if (palette->type() == QLCPalette::Effect)
                    continue;  // EffectScriptRunner owns these
                if (QLCPalette::isEffectScoped(doc(), pals, paletteID))
                    continue;  // effect-scoped colour, not a static base
                if (positionsOnly &&
                    palette->type() != QLCPalette::Aim &&
                    palette->type() != QLCPalette::PanTilt) continue;

                const int cOff = QLCPalette::colorSetOffset(doc(), pals, paletteID);
                const QList<quint32> outList = excluded.value(paletteID);
                const QSet<quint32> out(outList.constBegin(), outList.constEnd());
                foreach (SceneValue scv, palette->valuesFromFixtureGroups(doc(), fixtureGroups(), this, cOff))
                    if (!out.contains(scv.fxi))
                        replaceOne(scv);
                foreach (SceneValue scv, palette->valuesFromFixtures(doc(), fixtures(), this, cOff))
                    if (!out.contains(scv.fxi))
                        replaceOne(scv);
            }
        }

        /* Line of sight, every tick: a drape closing, a target walking behind
           a wall. Nothing to do -- and no work -- unless an Aim look in the
           scene has "Dim lights that can't see the target" on. */
        if (!m_fadersMap.isEmpty())
            updateSightDim(ua);

        if (!m_effectsToDraw.isEmpty())
            holdForEffects();
    }

    if (isPaused() == false)
    {
        incrementElapsed();
        if (timer->isBeat() && tempoType() == Beats)
            incrementElapsedBeats();
    }
}

/* The longest a scene waits for its effects' first frame: the event loop
   that draws them is a frame or two behind the start, more when it's busy;
   one that stalls longer than this shows the look bare, as before. */
static const quint32 kEffectHoldMs = 250;

void Scene::holdForEffects()
{
    // m_valueListMutex held (write())
    bool drawn = elapsed() - m_effectHoldFrom >= kEffectHoldMs;
    if (!drawn)
    {
        const EffectScriptRunner *runner = doc()->effectScriptRunner();
        drawn = true;
        for (quint32 pid : m_effectsToDraw)
            if (runner != nullptr && !runner->hasDrawn(id(), pid))
            {
                drawn = false;
                break;
            }
    }
    if (drawn)
        m_effectsToDraw.clear();
    for (auto it = m_fadersMap.constBegin(); it != m_fadersMap.constEnd(); ++it)
        if (!it.value().isNull() && it.value()->isEnabled() != drawn)
            it.value()->setEnabled(drawn);
}

void Scene::setEditOverride(bool on)
{
    m_editOverride = on;
}

bool Scene::editOverride() const
{
    return m_editOverride;
}

int Scene::editFaderPriority() const
{
    const int own = fadePriority();
    return m_editOverrideApplied ? qMax(own, int(Universe::Override)) : own;
}

bool Scene::overrideWanted() const
{
    // An edit preview, or a Show timeline track set to Override
    // (ShowRunner::startChild lends it Universe::Override; it goes back to
    // Auto when the scene stops): either way the scene wins every channel it
    // touches, intensity too.
    return m_editOverride || fadePriority() == int(Universe::Override);
}

void Scene::applyEditOverride(QList<Universe *> ua)
{
    const bool want = overrideWanted();
    if (want == m_editOverrideApplied)
        return;
    m_editOverrideApplied = want;
    const Universe::FaderPriority priority = Universe::FaderPriority(editFaderPriority());
    for (auto it = m_fadersMap.constBegin(); it != m_fadersMap.constEnd(); ++it)
    {
        if (it.value().isNull())
            continue;
        if (it.key() < quint32(ua.count()) && ua.at(int(it.key())) != nullptr)
            ua.at(int(it.key()))->requestFaderPriority(it.value(), priority);
        it.value()->setChannelsFlag(FadeChannel::Override | FadeChannel::EditOverride, want);
    }
}

void Scene::raiseFaders(QList<Universe *> ua)
{
    QMutexLocker locker(&m_valueListMutex);
    for (auto it = m_fadersMap.constBegin(); it != m_fadersMap.constEnd(); ++it)
    {
        if (it.value().isNull() || it.value()->isFadingOut())
            continue;
        if (it.key() < quint32(ua.count()) && ua.at(int(it.key())) != nullptr)
            ua.at(int(it.key()))->requestFaderPriority(it.value(),
                                                       Universe::FaderPriority(it.value()->priority()));
    }
}

void Scene::postRun(MasterTimer* timer, QList<Universe *> ua)
{
    qDebug() << "[Scene] postRun:" << id() << name();
    handleFadersEnd(timer);
    setColourOnly(false);

    Function::postRun(timer, ua);
}

void Scene::setPause(bool enable)
{
    if (!isRunning())
        return;

    {
        QMutexLocker locker(&m_valueListMutex);
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->setPaused(enable);
        }
    }
    Function::setPause(enable);
}

/****************************************************************************
 * Intensity
 ****************************************************************************/

int Scene::adjustAttribute(qreal fraction, int attributeId)
{
    int attrIndex = Function::adjustAttribute(fraction, attributeId);

    if (attrIndex == Intensity)
    {
        QMutexLocker locker(&m_valueListMutex);
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->adjustIntensity(getAttributeValue(Function::Intensity));
        }
    }
    else if (attrIndex == ParentIntensity)
    {
        QMutexLocker locker(&m_valueListMutex);
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->setParentIntensity(getAttributeValue(ParentIntensity));
        }
    }

    return attrIndex;
}

/*************************************************************************
 * Blend mode
 *************************************************************************/

void Scene::setBlendMode(Universe::BlendMode mode)
{
    if (mode == blendMode())
        return;

    qDebug() << "Scene" << name() << "blend mode set to" << Universe::blendModeToString(mode);

    {
        QMutexLocker locker(&m_valueListMutex);
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->setBlendMode(mode);
        }
    }

    Function::setBlendMode(mode);
}

quint32 Scene::blendFunctionID() const
{
    return m_blendFunctionID;
}

void Scene::setBlendFunctionID(quint32 fid)
{
    // A scene cannot crossfade from itself; treat a self-reference as "no blend"
    // so write() never hits the self-deadlock guarded against in processValue().
    if (fid == id())
        fid = Function::invalidId();

    m_blendFunctionID = fid;
    if (isRunning() && fid == Function::invalidId())
    {
        QMutexLocker locker(&m_valueListMutex);
        foreach (QSharedPointer<GenericFader> fader, m_fadersMap)
        {
            if (!fader.isNull())
                fader->resetCrossfade();
        }
    }
}
