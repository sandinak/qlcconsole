/*
  Q Light Controller Plus
  showtreebusk.cpp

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

/* Busking over the cues: Build's functions (scenes, chasers, effects on a
   board page or the Virtual Console) and the Show Tree's cues light the same
   fixtures; this reads where they meet. It never changes the Doc, except
   parkList(), which only stops a chaser the person asked to stop. */

#include "showtreecontroller.h"

#include <algorithm>

#include "fixturegroup.h"
#include "collection.h"
#include "rgbmatrix.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"
#include "efx.h"

using namespace ShowTree;

static void collectFixtures(Doc *doc, quint32 functionId, QSet<quint32> &out, QSet<quint32> &seen)
{
    if (seen.contains(functionId))
        return;
    seen.insert(functionId);
    Function *f = doc->function(functionId);
    if (f == nullptr)
        return;
    auto addGroup = [&](quint32 gid) {
        if (FixtureGroup *g = doc->fixtureGroup(gid))
            for (quint32 fid : g->fixtureList())
                out.insert(fid);
    };
    if (Scene *s = qobject_cast<Scene *>(f))
    {
        for (quint32 fid : s->fixtures())
            out.insert(fid);
        for (const SceneValue &sv : s->values())
            out.insert(sv.fxi);
        for (quint32 gid : s->fixtureGroups())
            addGroup(gid);
    }
    else if (EFX *e = qobject_cast<EFX *>(f))
    {
        for (EFXFixture *ef : e->fixtures())
            out.insert(ef->head().fxi);
    }
    else if (RGBMatrix *m = qobject_cast<RGBMatrix *>(f))
    {
        addGroup(m->fixtureGroup());
    }
    else if (Chaser *c = qobject_cast<Chaser *>(f))
    {
        for (const ChaserStep &st : c->steps())
            collectFixtures(doc, st.fid, out, seen);
    }
    else if (Collection *c = qobject_cast<Collection *>(f))
    {
        for (quint32 id : c->functions())
            collectFixtures(doc, id, out, seen);
    }
}

QSet<quint32> ShowTreeController::buskFixtures(quint32 functionId) const
{
    QSet<quint32> out, seen;
    collectFixtures(m_doc, functionId, out, seen);
    return out;
}

/** The fixtures a resolved cue puts light or values on. */
static QSet<quint32> cueFixtures(const ShowTreeController *st, const ResolvedCue &rc)
{
    QSet<quint32> out;
    for (const ResolvedLayer &layer : rc.layers)
    {
        if (layer.release || layer.isDark())
            continue;
        for (quint32 fid : st->targetFixtures(layer.target))
            out.insert(fid);
    }
    return out;
}

QList<ShowTreeController::BuskFight> ShowTreeController::buskFights(const QSet<quint32> &functions) const
{
    QList<BuskFight> out;
    QList<quint32> ordered = functions.values();
    std::sort(ordered.begin(), ordered.end());
    for (quint32 fn : ordered)
    {
        const QSet<quint32> busk = buskFixtures(fn);
        if (busk.isEmpty())
            continue;
        for (const Production &p : m_productions)
            for (const CueList &l : p.lists)
            {
                if (l.looks || l.isSubCues())
                    continue;
                const QList<ResolvedCue> rs = resolved(l);
                if (rs.count() != l.cues.count())
                    continue;
                BuskFight f;
                QSet<quint32> shared;
                for (int i = 0; i < rs.count(); ++i)
                {
                    QSet<quint32> hit = cueFixtures(this, rs.at(i));
                    hit.intersect(busk);
                    if (hit.isEmpty())
                        continue;
                    if (f.cues++ == 0)
                    {
                        f.function = fn;
                        f.listId = l.id;
                        f.cueId = l.cues.at(i).id;
                    }
                    shared.unite(hit);
                }
                if (f.cues == 0)
                    continue;
                f.fixtures = shared.values();
                std::sort(f.fixtures.begin(), f.fixtures.end());
                out << f;
            }
    }
    return out;
}

QSet<quint32> ShowTreeController::runningBuskFunctions() const
{
    QSet<quint32> own;
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
            if (l.chaser != invalidId())
                own.insert(l.chaser);
    QSet<quint32> out;
    for (Function *f : m_doc->functions())
    {
        if (f == nullptr || !f->isRunning() || !f->isVisible() || own.contains(f->id())
            || lookOfFunction(f->id()) != invalidId())
            continue;
        if (qobject_cast<Scene *>(f) || qobject_cast<Chaser *>(f) || qobject_cast<Collection *>(f)
            || qobject_cast<EFX *>(f) || qobject_cast<RGBMatrix *>(f))
            out.insert(f->id());
    }
    return out;
}

bool ShowTreeController::buskOverRunningCue(BuskFight *out) const
{
    const QSet<quint32> running = runningBuskFunctions();
    if (running.isEmpty())
        return false;
    QSet<quint32> busk;
    QList<quint32> ordered = running.values();
    std::sort(ordered.begin(), ordered.end());
    quint32 first = invalidId();
    for (quint32 fn : ordered)
    {
        const QSet<quint32> fx = buskFixtures(fn);
        if (!fx.isEmpty() && first == invalidId())
            first = fn;
        busk.unite(fx);
    }
    if (busk.isEmpty())
        return false;
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
        {
            const quint32 cue = runningCue(l.id);
            ResolvedCue rc;
            if (cue == invalidId() || !resolvedCue(cue, &rc))
                continue;
            QSet<quint32> shared = cueFixtures(this, rc);
            shared.intersect(busk);
            if (shared.isEmpty())
                continue;
            if (out != nullptr)
            {
                out->function = first;
                out->listId = l.id;
                out->cueId = cue;
                out->cues = 1;
                out->fixtures = shared.values();
                std::sort(out->fixtures.begin(), out->fixtures.end());
            }
            return true;
        }
    return false;
}

bool ShowTreeController::parkList(quint32 listId)
{
    const CueList *l = cueList(listId);
    if (l == nullptr || l->chaser == invalidId())
        return false;
    Function *f = m_doc->function(l->chaser);
    if (f == nullptr || !f->isRunning())
        return false;
    f->stop(FunctionParent::master());
    return true;
}
