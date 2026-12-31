/*
  Q Light Controller
  qxwimporter.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QByteArray>
#include <QHash>
#include <QSet>

#include "qxwimporter.h"
#include "doc.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "grouphead.h"
#include "function.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "powerdistribution.h"
#include "qlcpalette.h"
#include "scene.h"
#include "scenevalue.h"
#include "chaser.h"
#include "chaserstep.h"
#include "sequence.h"
#include "collection.h"
#include "efx.h"
#include "efxfixture.h"
#include "rgbmatrix.h"
#include "script.h"
#include "show.h"
#include "track.h"
#include "showfunction.h"
#include "audio.h"
#include "video.h"

/*****************************************************************************
 * XML round-trip cloning
 *
 * Each of these takes an object living in sourceDoc, serializes it through
 * its own (already proven-correct, used for every real file save) saveXML(),
 * then re-parses that fragment into a brand new object owned by targetDoc.
 * The ID inserted is the CALLER's choice, not whatever the source XML says --
 * that's the whole point: Doc::loadXML()/Function::loader()/etc. always use
 * the embedded ID and silently drop the object if it collides, which is
 * exactly what Import must not do.
 *****************************************************************************/

static Fixture *cloneFixtureXml(Fixture *src, Doc *targetDoc)
{
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    src->saveXML(&writer);

    QXmlStreamReader reader(buf);
    reader.readNextStartElement();

    Fixture *copy = new Fixture(targetDoc);
    if (copy->loadXML(reader, targetDoc, targetDoc->fixtureDefCache()) == false)
    {
        delete copy;
        return NULL;
    }
    return copy;
}

static FixtureGroup *cloneFixtureGroupXml(FixtureGroup *src, Doc *targetDoc)
{
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    src->saveXML(&writer);

    QXmlStreamReader reader(buf);
    reader.readNextStartElement();

    FixtureGroup *copy = new FixtureGroup(targetDoc);
    if (copy->loadXML(reader) == false)
    {
        delete copy;
        return NULL;
    }
    return copy;
}

static QLCPalette *clonePaletteXml(QLCPalette *src, Doc *targetDoc)
{
    Q_UNUSED(targetDoc)
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    src->saveXML(&writer);

    QXmlStreamReader reader(buf);
    reader.readNextStartElement();

    QLCPalette *copy = new QLCPalette(src->type());
    if (copy->loadXML(reader) == false)
    {
        delete copy;
        return NULL;
    }
    return copy;
}

// Mirrors Function::loader()'s dispatch (function.cpp), but takes the ID to
// insert with as a parameter instead of reading it from the XML.
static Function *cloneFunctionXml(Function *src, Doc *targetDoc)
{
    QByteArray buf;
    QXmlStreamWriter writer(&buf);
    src->saveXML(&writer);

    QXmlStreamReader reader(buf);
    reader.readNextStartElement(); // <Function ...>

    QXmlStreamAttributes attrs = reader.attributes();
    QString name = attrs.value(KXMLQLCFunctionName).toString();
    Function::Type type = Function::stringToType(attrs.value(KXMLQLCFunctionType).toString());
    QString path;
    bool visible = true;
    Universe::BlendMode blendMode = Universe::NormalBlend;

    if (attrs.hasAttribute(KXMLQLCFunctionPath))
        path = attrs.value(KXMLQLCFunctionPath).toString();
    if (attrs.hasAttribute(KXMLQLCFunctionHidden))
        visible = false;
    if (attrs.hasAttribute(KXMLQLCFunctionBlendMode))
        blendMode = Universe::stringToBlendMode(attrs.value(KXMLQLCFunctionBlendMode).toString());

    Function *function = NULL;
    if (type == Function::SceneType)
        function = new Scene(targetDoc);
    else if (type == Function::ChaserType)
        function = new Chaser(targetDoc);
    else if (type == Function::CollectionType)
        function = new Collection(targetDoc);
    else if (type == Function::EFXType)
        function = new EFX(targetDoc);
    else if (type == Function::ScriptType)
        function = new Script(targetDoc);
    else if (type == Function::RGBMatrixType)
        function = new RGBMatrix(targetDoc);
    else if (type == Function::ShowType)
        function = new Show(targetDoc);
    else if (type == Function::SequenceType)
        function = new Sequence(targetDoc);
    else if (type == Function::AudioType)
        function = new Audio(targetDoc);
    else if (type == Function::VideoType)
        function = new Video(targetDoc);
    else
        return NULL;

    function->setName(name);
    function->setPath(path);
    function->setVisible(visible);
    function->setBlendMode(blendMode);

    if (function->loadXML(reader) == false)
    {
        delete function;
        return NULL;
    }
    return function;
}

/*****************************************************************************
 * Import
 *****************************************************************************/

/**
 * Map a source 2D-map layer onto the target, creating it if absent.
 *
 * Matched by NAME, like the power sources: importing the same rig twice should
 * land on the one "House" layer, not accumulate "House", "House (2)"... Layer 0
 * is the always-present Default and maps to itself.
 *
 * Visibility/lock/labels are deliberately NOT copied. They're view state, and a
 * fixture arriving on a hidden layer looks to the user like the import silently
 * failed.
 */
static quint32 mapLayer(MonitorProperties *src, MonitorProperties *dst,
                        quint32 srcLayerId, QHash<quint32, quint32> &cache)
{
    if (srcLayerId == 0 || src == NULL || dst == NULL)
        return 0;
    if (cache.contains(srcLayerId))
        return cache.value(srcLayerId);

    // A dangling reference maps to Default, it does not invent a layer.
    // MonitorProperties::layer() resolves an unknown id TO the Default layer,
    // so without this check a fixture carrying a stale layer id would have its
    // name ("Default") matched or created here -- producing a second "Default"
    // layer alongside the real id-0 one.
    if (src->hasLayer(srcLayerId) == false)
    {
        cache.insert(srcLayerId, 0);
        return 0;
    }

    const QString name = src->layer(srcLayerId).name;
    if (name.isEmpty())
    {
        cache.insert(srcLayerId, 0);
        return 0;
    }

    quint32 mapped = 0;
    foreach (const MonitorProperties::MonitorLayer &l, dst->layers())
    {
        if (l.name == name)
        {
            mapped = l.id;
            break;
        }
    }
    if (mapped == 0)
        mapped = dst->addLayer(name);

    cache.insert(srcLayerId, mapped);
    return mapped;
}

/**
 * Map a source 2D-map group onto the target, creating it and any ancestors.
 *
 * Matched by name WITHIN THE SAME PARENT, so two different "Movers" folders
 * under different parents stay distinct. Recurses up the parent chain first so
 * a nested group lands under the right ancestry; @a depth guards against a
 * malformed file whose parent links form a cycle.
 *
 * anchorKind/anchorId are NOT carried: they point at truss/platform ids this
 * importer doesn't bring across, and an anchor naming a structure that doesn't
 * exist makes the Layers tree try to present the group AS a missing item.
 */
static quint32 mapGroup(MonitorProperties *src, MonitorProperties *dst,
                        quint32 srcGroupId, QHash<quint32, quint32> &groupCache,
                        QHash<quint32, quint32> &layerCache, int depth = 0)
{
    if (srcGroupId == 0 || src == NULL || dst == NULL || depth > 32)
        return 0;
    if (groupCache.contains(srcGroupId))
        return groupCache.value(srcGroupId);
    if (src->hasGroup(srcGroupId) == false)
        return 0;

    const MonitorProperties::MonitorGroup g = src->group(srcGroupId);
    const quint32 parent = mapGroup(src, dst, g.parentGroupId, groupCache, layerCache, depth + 1);
    const quint32 layer = mapLayer(src, dst, g.layerId, layerCache);

    quint32 mapped = 0;
    foreach (const MonitorProperties::MonitorGroup &cand, dst->groups())
    {
        if (cand.name == g.name && cand.parentGroupId == parent)
        {
            mapped = cand.id;
            break;
        }
    }
    if (mapped == 0)
    {
        mapped = dst->nextGroupId();
        dst->createGroup(mapped, g.name, layer, parent);
    }

    groupCache.insert(srcGroupId, mapped);
    return mapped;
}

QHash<quint32, quint32> QxwImporter::groupIdsIn(Doc *doc, const QList<quint32> &theirs)
{
    QHash<quint32, quint32> ids;
    QSet<quint32> given;
    // Free: no group has it, and nothing still names one that was deleted.
    for (quint32 id : theirs)
        if (doc->isFixtureGroupIdFree(id))
        {
            ids.insert(id, id);
            given.insert(id);
        }
    quint32 next = 0;
    for (quint32 id : theirs)
    {
        if (ids.contains(id))
            continue;
        while (given.contains(next) || !doc->isFixtureGroupIdFree(next))
            ++next;
        ids.insert(id, next);
        given.insert(next);
    }
    return ids;
}

QxwImportResult QxwImporter::import(Doc *sourceDoc, Doc *targetDoc,
                                     const QList<quint32> &fixtureIds,
                                     const QList<quint32> &fixtureGroupIds,
                                     const QList<quint32> &functionIds,
                                     const QList<quint32> &paletteIds)
{
    /* N2 (outputpatch.h, review 16 F2): one marking scope for an imported show's fixtures --
       all Show only before a non-network output is held. */
    InputOutputMap::ShowOnlyMarks showOnlyMarks(targetDoc != nullptr ? targetDoc->inputOutputMap() : nullptr);
    QxwImportResult result;
    if (sourceDoc == NULL || targetDoc == NULL)
        return result;

    /*** 1. Expand the selection to its full dependency closure ***/
    QSet<quint32> allFixtures;
    QSet<quint32> allFunctions;
    QSet<quint32> allGroups;

    foreach (quint32 id, fixtureIds)
        allFixtures.insert(id);
    foreach (quint32 id, fixtureGroupIds)
        allGroups.insert(id);

    foreach (quint32 fid, functionIds)
    {
        foreach (quint32 mid, sourceDoc->functionFunctions(fid))
            allFunctions.insert(mid);
        foreach (quint32 fxi, sourceDoc->functionFixtures(fid))
            allFixtures.insert(fxi);
    }

    // Any RGBMatrix among the functions needs its FixtureGroup along too --
    // components()/functionFixtures() already resolve it to real fixture
    // IDs, but the group ID itself (and hence the group's own identity /
    // head layout) isn't referenced by that walk.
    foreach (quint32 fid, allFunctions)
    {
        RGBMatrix *rgb = qobject_cast<RGBMatrix *>(sourceDoc->function(fid));
        if (rgb != NULL && rgb->fixtureGroup() != FixtureGroup::invalidId())
            allGroups.insert(rgb->fixtureGroup());
    }

    // A Scene applies palettes by ID, so an imported Scene needs them too or it
    // lands referring to palettes that don't exist in the target.
    QSet<quint32> allPalettes;
    foreach (quint32 pid, paletteIds)
        allPalettes.insert(pid);
    foreach (quint32 fid, allFunctions)
    {
        Scene *sc = qobject_cast<Scene *>(sourceDoc->function(fid));
        if (sc != NULL)
        {
            foreach (quint32 pid, sc->palettes())
                allPalettes.insert(pid);
            // What it plays its looks on, and over: its groups and fixtures
            // (a look-only scene has no values to find them by), its
            // scope's group, each look's layout span.
            foreach (quint32 gid, sc->fixtureGroups())
                allGroups.insert(gid);
            foreach (quint32 fxi, sc->fixtures())
                allFixtures.insert(fxi);
            if (sc->lookScope() == Scene::ScopeGroup)
                allGroups.insert(sc->lookScopeGroupId());
            const QHash<quint32, Scene::LayoutSpan> spans = sc->layoutSpans();
            for (auto it = spans.constBegin(); it != spans.constEnd(); ++it)
            {
                foreach (quint32 gid, it.value().groups)
                    allGroups.insert(gid);
                foreach (quint32 fxi, it.value().fixtures)
                    allFixtures.insert(fxi);
            }
        }
    }
    // An effect palette plays the palettes bound to its slots: they come too
    // (and theirs), or the copy plays whatever has those ids here.
    {
        QList<quint32> todo = allPalettes.values();
        while (!todo.isEmpty())
        {
            const QLCPalette *p = sourceDoc->palette(todo.takeLast());
            if (p == NULL)
                continue;
            const QMap<QString, quint32> bound = p->effectPaletteBindings();
            for (auto it = bound.constBegin(); it != bound.constEnd(); ++it)
                if (!allPalettes.contains(it.value()) && sourceDoc->palette(it.value()) != NULL)
                {
                    allPalettes.insert(it.value());
                    todo << it.value();
                }
        }
    }

    // Any selected/depended-on FixtureGroup pulls in its own member fixtures.
    foreach (quint32 gid, allGroups)
    {
        FixtureGroup *grp = sourceDoc->fixtureGroup(gid);
        if (grp != NULL)
        {
            foreach (quint32 fxi, grp->fixtureList())
                allFixtures.insert(fxi);
        }
    }

    /*** 2. Clone fixtures. Doc::addFixture() auto-allocates a fresh ID
     *      when passed invalidId(), so the collision decision and the
     *      actual ID assignment happen together here -- keep the source ID
     *      when it's free in the target Doc, otherwise let addFixture()
     *      pick one and read back whatever it picked. Also relocates to a
     *      free DMX address if the original one is already occupied. ***/
    QHash<quint32, quint32> fixtureMap;
    QHash<quint32, quint32> functionMap;
    QHash<quint32, quint32> groupMap;
    QHash<quint32, quint32> paletteMap;

    foreach (quint32 oldId, allFixtures)
    {
        Fixture *src = sourceDoc->fixture(oldId);
        if (src == NULL)
            continue;

        Fixture *copy = cloneFixtureXml(src, targetDoc);
        if (copy == NULL)
        {
            result.warnings << QObject::tr("Skipped fixture \"%1\": could not be read.").arg(src->name());
            continue;
        }

        // Fixture names are unique: one already in the show is numbered on.
        const QString unique = targetDoc->uniqueFixtureName(copy->name());
        if (unique != copy->name())
        {
            result.warnings << QObject::tr("Fixture \"%1\" imported as \"%2\": the show already has a \"%1\".")
                                .arg(copy->name(), unique);
            copy->setName(unique);
        }

        bool collides = (targetDoc->fixture(oldId) != NULL);
        quint32 requestedId = collides ? Fixture::invalidId() : oldId;
        if (targetDoc->addFixture(copy, requestedId) == false)
        {
            // Only ID collisions were pre-checked above; a failure here
            // means the original DMX address overlaps something already
            // patched in the target -- find it a new home in the same
            // universe.
            quint32 freeAddr = targetDoc->findFreeAddress(copy->universe(), copy->channels());
            bool relocated = false;
            if (freeAddr != UINT_MAX)
            {
                copy->setAddress(freeAddr);
                relocated = targetDoc->addFixture(copy, requestedId);
            }
            if (relocated == false)
            {
                result.warnings << QObject::tr("Skipped fixture \"%1\": no free DMX address in universe %2.")
                                    .arg(src->name()).arg(copy->universe() + 1);
                delete copy;
                continue;
            }
            result.fixturesRelocated++;
        }
        if (collides == true)
            result.idsRemapped++;
        fixtureMap.insert(oldId, copy->id());
        result.fixturesImported++;
    }

    /*** 3. Clone fixture groups, remapping each head's fixture ID to match
     *      what fixtures actually got imported as. ***/
    const QHash<quint32, quint32> groupIds = groupIdsIn(targetDoc, allGroups.values());
    foreach (quint32 oldId, allGroups)
    {
        FixtureGroup *src = sourceDoc->fixtureGroup(oldId);
        if (src == NULL)
            continue;

        FixtureGroup *copy = cloneFixtureGroupXml(src, targetDoc);
        if (copy == NULL)
        {
            result.warnings << QObject::tr("Skipped fixture group \"%1\": could not be read.").arg(src->name());
            continue;
        }

        copy->renumber(fixtureMap, groupIds);
        if (targetDoc->addFixtureGroup(copy, groupIds.value(oldId)) == false)
        {
            result.warnings << QObject::tr("Skipped fixture group \"%1\": could not be placed.").arg(src->name());
            delete copy;
            continue;
        }
        if (copy->id() != oldId)
            result.idsRemapped++;
        groupMap.insert(oldId, copy->id());
        result.fixtureGroupsImported++;
    }

    /*** 3b. Clone palettes, in their own ID space. What a palette refers
     *       to -- the palettes an effect's slots are bound to, the stage
     *       target an Aim or an effect's target slot aims at -- is fixed up
     *       just below; the Scenes that reference them in step 5. ***/
    foreach (quint32 oldId, allPalettes)
    {
        QLCPalette *src = sourceDoc->palette(oldId);
        if (src == NULL)
            continue;

        QLCPalette *copy = clonePaletteXml(src, targetDoc);
        if (copy == NULL)
        {
            result.warnings << QObject::tr("Skipped palette \"%1\": could not be read.").arg(src->name());
            continue;
        }

        bool collides = (targetDoc->palette(oldId) != NULL);
        if (targetDoc->addPalette(copy, collides ? QLCPalette::invalidId() : oldId) == false)
        {
            result.warnings << QObject::tr("Skipped palette \"%1\": could not be placed.").arg(src->name());
            delete copy;
            continue;
        }
        if (collides == true)
            result.idsRemapped++;
        paletteMap.insert(oldId, copy->id());
        result.palettesImported++;
    }

    // A copy points at the copies, never at whatever has the source's ids
    // here (UX-69). Stage targets aren't imported: one of the same name
    // here is the one it aims at, else it aims at nothing and says so.
    {
        MonitorProperties *srcMon = sourceDoc->monitorProperties();
        MonitorProperties *dstMon = targetDoc->monitorProperties();
        auto mapTarget = [&](quint32 srcTarget, const QLCPalette *copy) -> quint32 {
            if (srcTarget == StageTarget::invalidId())
                return srcTarget;
            const StageTarget *t = srcMon != NULL ? srcMon->stageTarget(srcTarget) : NULL;
            if (t != NULL && dstMon != NULL)
            {
                foreach (StageTarget *have, dstMon->stageTargets())
                {
                    if (have->name() == t->name())
                        return have->id();
                }
            }
            result.warnings << QObject::tr("Look \"%1\" aims at \"%2\", which this show doesn't have: "
                                           "pick its target again.")
                                .arg(copy->name(), t != NULL ? t->name() : QObject::tr("a stage target"));
            return StageTarget::invalidId();
        };
        for (auto it = paletteMap.constBegin(); it != paletteMap.constEnd(); ++it)
        {
            QLCPalette *copy = targetDoc->palette(it.value());
            if (copy == NULL)
                continue;
            const QMap<QString, quint32> bound = copy->effectPaletteBindings();
            for (auto b = bound.constBegin(); b != bound.constEnd(); ++b)
            {
                if (paletteMap.contains(b.value()))
                    copy->setEffectPaletteBinding(b.key(), paletteMap.value(b.value()));
                else
                    copy->clearEffectPaletteBinding(b.key());
            }
            const QMap<QString, quint32> targets = copy->effectTargetBindings();
            for (auto b = targets.constBegin(); b != targets.constEnd(); ++b)
            {
                const quint32 to = mapTarget(b.value(), copy);
                if (to == StageTarget::invalidId())
                    copy->clearEffectTargetBinding(b.key());
                else
                    copy->setEffectTargetBinding(b.key(), to);
            }
            copy->setStageTargetId(mapTarget(copy->stageTargetId(), copy));
        }
    }

    /*** 3c. Carry each imported fixture's 2D-map placement and power feed.
     *
     *  Both are keyed by fixture id, so they follow fixtureMap. Neither is a
     *  function, so neither is reachable from the function walk above -- an
     *  imported fixture used to land unplaced and unpatched. ***/
    // Named for the 2D map specifically: groupMap above is the FixtureGroup
    // id space, which is a different thing entirely.
    QHash<quint32, quint32> monLayerMap;   //!< source 2D layer id -> target
    QHash<quint32, quint32> monGroupMap;   //!< source 2D group id -> target
    MonitorProperties *srcMon = sourceDoc->monitorProperties();
    MonitorProperties *dstMon = targetDoc->monitorProperties();
    const int layersBefore = (dstMon != NULL) ? dstMon->layers().size() : 0;
    const int monGroupsBefore = (dstMon != NULL) ? dstMon->groups().size() : 0;
    PowerDistribution *srcPower = sourceDoc->powerDistribution();
    PowerDistribution *dstPower = targetDoc->powerDistribution();

    for (auto it = fixtureMap.constBegin(); it != fixtureMap.constEnd(); ++it)
    {
        const quint32 oldFid = it.key();
        const quint32 newFid = it.value();

        /* --- 2D map placement ------------------------------------------- */
        if (srcMon != NULL && dstMon != NULL && srcMon->containsFixture(oldFid))
        {
            FixturePreviewItem item = srcMon->fixtureProperties(oldFid);

            // Layer and group ids are the SOURCE's own id spaces, so they have
            // to be translated, never copied: an untranslated id points at a
            // layer/group that doesn't exist here, and
            // MonitorProperties::ensureGroup() CREATES a group for any unknown
            // id handed to it -- the target would sprout phantom "Group N"
            // entries on next load.
            item.m_baseItem.m_layerId =
                mapLayer(srcMon, dstMon, item.m_baseItem.m_layerId, monLayerMap);
            item.m_baseItem.m_groupId =
                mapGroup(srcMon, dstMon, item.m_baseItem.m_groupId, monGroupMap, monLayerMap);
            for (auto sub = item.m_subItems.begin(); sub != item.m_subItems.end(); ++sub)
            {
                sub->m_layerId = mapLayer(srcMon, dstMon, sub->m_layerId, monLayerMap);
                sub->m_groupId = mapGroup(srcMon, dstMon, sub->m_groupId, monGroupMap, monLayerMap);
            }

            dstMon->setFixtureProperties(newFid, item);
            result.fixturesPlaced++;
        }

        /* --- power feed --------------------------------------------------- */
        if (srcPower == NULL || dstPower == NULL)
            continue;

        int srcSrcIdx = -1, srcCirIdx = -1;
        const QList<PowerSource> &srcSources = srcPower->sources();
        for (int si = 0; si < srcSources.size() && srcSrcIdx < 0; si++)
        {
            for (int ci = 0; ci < srcSources.at(si).circuits.size(); ci++)
            {
                if (srcSources.at(si).circuits.at(ci).fixtures.contains(oldFid))
                {
                    srcSrcIdx = si;
                    srcCirIdx = ci;
                    break;
                }
            }
        }
        if (srcSrcIdx < 0)
            continue;   // not patched for power in the source workspace

        const PowerSource &sSrc = srcSources.at(srcSrcIdx);
        const PowerCircuit &sCir = sSrc.circuits.at(srcCirIdx);

        // Match an existing source/circuit by name before creating one -- a
        // rig imported twice should land on the same distro, not a duplicate.
        QList<PowerSource> &dstSources = dstPower->sources();
        int dSrcIdx = -1;
        for (int si = 0; si < dstSources.size(); si++)
        {
            if (dstSources.at(si).name == sSrc.name)
            {
                dSrcIdx = si;
                break;
            }
        }
        if (dSrcIdx < 0)
        {
            PowerSource copy;
            copy.name = sSrc.name;
            copy.type = sSrc.type;
            copy.voltage = sSrc.voltage;
            copy.connector = sSrc.connector;
            // Deliberately NOT copying placed/posX/posY: those are venue-fixed
            // (see the comment on PowerSource), so they belong to the target's
            // own stage plot, not the imported show's.
            dstSources.append(copy);
            dSrcIdx = dstSources.size() - 1;
            result.powerSourcesCreated++;
        }

        int dCirIdx = -1;
        for (int ci = 0; ci < dstSources[dSrcIdx].circuits.size(); ci++)
        {
            if (dstSources[dSrcIdx].circuits.at(ci).name == sCir.name)
            {
                dCirIdx = ci;
                break;
            }
        }
        if (dCirIdx < 0)
        {
            PowerCircuit copy;
            copy.name = sCir.name;
            copy.voltage = sCir.voltage;
            copy.ratedAmps = sCir.ratedAmps;
            copy.deratePercent = sCir.deratePercent;
            copy.demandPercent = sCir.demandPercent;
            copy.connector = sCir.connector;
            dstSources[dSrcIdx].circuits.append(copy);
            dCirIdx = dstSources[dSrcIdx].circuits.size() - 1;
        }

        dstPower->assignFixture(newFid, dSrcIdx, dCirIdx);
        result.fixturesPowerPatched++;
    }

    if (dstMon != NULL)
    {
        result.layersCreated = dstMon->layers().size() - layersBefore;
        result.mapGroupsCreated = dstMon->groups().size() - monGroupsBefore;
    }

    /*** 4. Clone every function (IDs only -- cross-references still point
     *      at the SOURCE file's original IDs at this point) ***/
    foreach (quint32 oldId, allFunctions)
    {
        Function *src = sourceDoc->function(oldId);
        if (src == NULL)
            continue;

        Function *copy = cloneFunctionXml(src, targetDoc);
        if (copy == NULL)
        {
            result.warnings << QObject::tr("Skipped function \"%1\": could not be read.").arg(src->name());
            continue;
        }

        bool collides = (targetDoc->function(oldId) != NULL);
        if (targetDoc->addFunction(copy, collides ? Function::invalidId() : oldId) == false)
        {
            result.warnings << QObject::tr("Skipped function \"%1\": could not be placed.").arg(src->name());
            delete copy;
            continue;
        }
        if (collides == true)
            result.idsRemapped++;
        functionMap.insert(oldId, copy->id());
        result.functionMap.insert(oldId, copy->id());
        result.functionsImported++;
    }

    /*** 5. Rewrite every cross-reference inside the newly-cloned functions
     *      to point at the imported (possibly remapped) IDs, per type ***/
    foreach (quint32 oldId, allFunctions)
    {
        quint32 newId = functionMap.value(oldId, oldId);
        Function *f = targetDoc->function(newId);
        if (f == NULL)
            continue;

        switch (f->type())
        {
        case Function::SceneType:
        {
            Scene *scene = qobject_cast<Scene *>(f);
            QList<SceneValue> values = scene->values();
            // Capture BEFORE clear(): it wipes the fixtures, groups,
            // m_palettes and m_paletteFade along with the values.
            const QList<quint32> oldFixtures = scene->fixtures();
            const QList<quint32> oldGroups = scene->fixtureGroups();
            const QList<quint32> oldPalettes = scene->palettes();
            const QHash<quint32, Scene::PaletteFade> oldFades = scene->paletteFades();
            const QHash<quint32, QList<quint32> > oldExcluded = scene->excludedFixtures();
            const QHash<quint32, Scene::LayoutSpan> oldSpans = scene->layoutSpans();
            auto fixturesOf = [&fixtureMap](const QList<quint32> &ids) {
                QList<quint32> out;
                foreach (quint32 fxi, ids)
                    out << fixtureMap.value(fxi, fxi);
                return out;
            };
            auto groupsOf = [&groupMap](const QList<quint32> &ids) {
                QList<quint32> out;
                foreach (quint32 gid, ids)
                    out << groupMap.value(gid, gid);
                return out;
            };
            scene->clear();
            foreach (quint32 fxi, fixturesOf(oldFixtures))
                scene->addFixture(fxi);
            foreach (quint32 gid, groupsOf(oldGroups))
                scene->addFixtureGroup(gid);
            if (scene->lookScope() == Scene::ScopeGroup)
                scene->setLookScope(Scene::ScopeGroup,
                                    groupMap.value(scene->lookScopeGroupId(), scene->lookScopeGroupId()));
            foreach (const SceneValue &scv, values)
            {
                SceneValue remapped(fixtureMap.value(scv.fxi, scv.fxi), scv.channel, scv.value);
                scene->setValue(remapped);
            }
            // What each look leaves out and lays out over: the imported
            // fixtures and groups, under the imported look.
            for (auto it = oldExcluded.constBegin(); it != oldExcluded.constEnd(); ++it)
                scene->setExcludedFixtures(it.key(), QList<quint32>());
            for (auto it = oldSpans.constBegin(); it != oldSpans.constEnd(); ++it)
                scene->setLayoutSpan(it.key(), Scene::LayoutSpan());
            for (auto it = oldExcluded.constBegin(); it != oldExcluded.constEnd(); ++it)
                scene->setExcludedFixtures(paletteMap.value(it.key(), it.key()), fixturesOf(it.value()));
            for (auto it = oldSpans.constBegin(); it != oldSpans.constEnd(); ++it)
            {
                Scene::LayoutSpan span;
                span.groups = groupsOf(it.value().groups);
                span.fixtures = fixturesOf(it.value().fixtures);
                scene->setLayoutSpan(paletteMap.value(it.key(), it.key()), span);
            }

            // Palette references, and the per-palette fade overrides keyed by
            // the same ids. Re-added in the captured order because order is
            // precedence: later entries override earlier ones.
            foreach (quint32 pid, oldPalettes)
                scene->addPalette(paletteMap.value(pid, pid));
            for (auto it = oldFades.constBegin(); it != oldFades.constEnd(); ++it)
                scene->setPaletteFade(paletteMap.value(it.key(), it.key()), it.value());
            break;
        }
        case Function::EFXType:
        {
            EFX *efx = qobject_cast<EFX *>(f);
            foreach (EFXFixture *ef, efx->fixtures())
            {
                const GroupHead &h = ef->head();
                if (fixtureMap.contains(h.fxi))
                    ef->setHead(GroupHead(fixtureMap.value(h.fxi), h.head));
            }
            break;
        }
        case Function::RGBMatrixType:
        {
            RGBMatrix *rgb = qobject_cast<RGBMatrix *>(f);
            quint32 grp = rgb->fixtureGroup();
            if (groupMap.contains(grp))
                rgb->setFixtureGroup(groupMap.value(grp));
            break;
        }
        case Function::ChaserType:
        case Function::SequenceType:
        {
            Chaser *chaser = qobject_cast<Chaser *>(f);
            // A Sequence plays its own bound scene: the imported one.
            if (Sequence *seq = qobject_cast<Sequence *>(f))
                if (functionMap.contains(seq->boundSceneID()))
                    seq->setBoundSceneID(functionMap.value(seq->boundSceneID()));
            QList<ChaserStep> steps = chaser->steps();
            for (int i = 0; i < steps.size(); i++)
            {
                if (functionMap.contains(steps.at(i).fid))
                {
                    ChaserStep step = steps.at(i);
                    step.fid = functionMap.value(step.fid);
                    chaser->replaceStep(step, i);
                }
            }
            break;
        }
        case Function::CollectionType:
        {
            /* All at once, in order. One at a time, a remap that chains
               (1 to 2, 2 to 3) removed the member just moved onto 2, and
               the collection lost it; a remapped member also moved last. */
            Collection *coll = qobject_cast<Collection *>(f);
            const QList<quint32> members = coll->components();
            foreach (quint32 memberId, members)
                coll->removeFunction(memberId);
            foreach (quint32 memberId, members)
                coll->addFunction(functionMap.value(memberId, memberId));
            break;
        }
        case Function::ShowType:
        {
            Show *show = qobject_cast<Show *>(f);
            foreach (Track *track, show->tracks())
            {
                quint32 sceneId = track->getSceneID();
                if (functionMap.contains(sceneId))
                    track->setSceneID(functionMap.value(sceneId));

                foreach (ShowFunction *sf, track->showFunctions())
                {
                    if (functionMap.contains(sf->functionID()))
                        sf->setFunctionID(functionMap.value(sf->functionID()));
                }
            }
            break;
        }
        default:
            // Script/Audio/Video: no fixture/function ID fields to rewrite
            // (Script may reference IDs as literal numbers in its text --
            // not safely rewritable; imported verbatim, same as upstream
            // QLC+'s own copy/paste does).
            break;
        }
    }

    return result;
}
