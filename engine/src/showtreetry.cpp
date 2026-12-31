/*
  Q Light Controller Plus
  showtreetry.cpp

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
 * Try (Design): the cue in edit as a change would leave it, not recorded.
 *
 * The change is made on the tree, as part of a batch, only to be read: what
 * the cue would play is planned from it, scenes are made for what the cue
 * doesn't play already, and the batch is put back. So the tree, its history,
 * the functions a GO plays and the file are never anything but what was
 * recorded. The preview and Blind play cueFunctions(), which are those scenes
 * while something is tried.
 *
 * The scenes, and the one-off palettes the change made, are nobody's: Doc
 * leaves them out of a save (isTried()), and once let go of they go at the
 * next bake, as a generated scene no cue plays any more does.
 */

#include <QTimer>
#include <QSet>
#include <algorithm>

#include "showtreecontroller.h"
#include "collection.h"
#include "qlcpalette.h"
#include "function.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

bool ShowTreeController::tryChange(quint32 cueId, const std::function<bool()> &change, bool *same)
{
    if (same != nullptr)
        *same = false;
    // A hit plays only when it is fired, so there is nothing to see it in.
    if (cue(cueId) == nullptr || isLook(cueId) || m_doc->isLocked() || m_batchDepth > 0 || m_baking || m_readingTry)
        return false;

    const Doc::NothingToSave quiet(m_doc);
    QSet<quint32> palettes;
    for (const QLCPalette *p : m_doc->palettes())
        palettes.insert(p->id());
    const QList<quint32> before = cueFunctions(cueId);
    QList<quint32> recorded;
    if (const Collection *coll = qobject_cast<const Collection *>(m_doc->function(cue(cueId)->collection)))
        recorded = coll->functions();

    m_readingTry = true;
    beginBatch(tr("Try"));
    const bool ok = change();
    QList<quint32> plays, made;
    QHash<QString, quint32> layerScenes;
    const CueList *list = ok ? listOfCue(cueId) : nullptr;
    const int at = list == nullptr ? -1 : list->indexOf(cueId);
    if (at >= 0)
    {
        const QList<ResolvedCue> resolved = this->resolved(*list);
        const QList<ScenePlan> plans = planCue(*list, resolved, at, true);
        // What it plays already plays on: no fade again, effects keep going.
        QHash<QString, quint32> have;
        for (quint32 fid : recorded + before)
        {
            const Scene *s = qobject_cast<const Scene *>(m_doc->function(fid));
            if (s != nullptr && !s->palettes().isEmpty() && isGenerated(fid) && !have.contains(sceneSignature(s)))
                have.insert(sceneSignature(s), fid);
        }
        QHash<int, quint32> sceneAt;
        for (const ScenePlan &plan : plans)
        {
            quint32 sid = have.value(plan.signature(), Function::invalidId());
            if (sid == Function::invalidId())
            {
                Scene *scene = new Scene(m_doc);
                fillScene(scene, plan);
                scene->setName(tr("Try"));
                scene->setVisible(false);
                if (!m_doc->addFunction(scene))
                {
                    delete scene;
                    continue;
                }
                sid = scene->id();
                m_tryScenes.insert(sid);
                made << sid;
            }
            sceneAt.insert(plan.layer, sid);
            layerScenes.insert(resolved.at(at).layers.at(plan.layer).target.signature(), sid);
        }
        // Only those made here are told where their effects' lights are lit.
        QList<ScenePlan> fresh;
        for (const ScenePlan &plan : plans)
        {
            fresh << plan;
            if (!made.contains(sceneAt.value(plan.layer, Function::invalidId())))
                fresh.last().excluded.clear();
        }
        linkEffectBases(fresh, sceneAt);
        for (int k = 0; k < resolved.at(at).layers.count(); ++k)
        {
            const Target &t = resolved.at(at).layers.at(k).target;
            const quint32 fid = t.isOpaque() ? t.function : sceneAt.value(k, Function::invalidId());
            if (m_doc->function(fid) != nullptr && !plays.contains(fid))
                plays << fid;
        }
        // The cue's press guard stays: a press is never sent to try it.
        for (quint32 fid : recorded)
        {
            const Scene *s = qobject_cast<const Scene *>(m_doc->function(fid));
            if (s != nullptr && s->palettes().isEmpty() && m_generatedScenes.contains(fid) && !plays.contains(fid))
                plays << fid;
        }
    }
    endBatch(false);

    // The palettes it made and plays: one-offs that go with its scenes.
    for (const QLCPalette *p : m_doc->palettes())
        if (!palettes.contains(p->id()))
        {
            m_tryPalettes.insert(p->id());
            m_inlinePalettes.insert(p->id());
        }

    // The same scenes in another order are the same: where layers share
    // lights, which is on top is in what each scene leaves out.
    const bool nothing = at >= 0 && QSet<quint32>(plays.begin(), plays.end()) == QSet<quint32>(recorded.begin(), recorded.end());
    if (same != nullptr)
        *same = nothing;
    if (at < 0 || nothing)
    {
        // As it was: what was tried before still is.
        for (quint32 fid : std::as_const(made))
            m_generatedScenes.insert(fid);
        m_readingTry = false;
        m_sweepTimer->start();
        return false;
    }
    retireTried(plays);
    m_tryFunctions = plays;
    m_tryLayerScenes = layerScenes;
    m_tryCue = cueId;
    ++m_tryStamp;
    m_readingTry = false;
    syncPreview();
    m_sweepTimer->start();
    emit tryChanged();
    return true;
}

void ShowTreeController::dropTry()
{
    endTry(true);
}

void ShowTreeController::endTry(bool sync)
{
    if (!isTrying() || m_readingTry)
        return;
    m_tryCue = invalidId();
    m_tryFunctions.clear();
    m_tryLayerScenes.clear();
    retireTried();
    if (sync)
        syncPreview();
    m_sweepTimer->start();
    emit tryChanged();
}

void ShowTreeController::retireTried(const QList<quint32> &keep)
{
    for (quint32 fid : std::as_const(m_tryScenes))
        if (keep.contains(fid))
            m_generatedScenes.remove(fid);
        else
            m_generatedScenes.insert(fid);      // deleteUnused(), once it has stopped
}

void ShowTreeController::forgetTried(const QSet<quint32> &bakedScenes)
{
    if (m_tryScenes.isEmpty() && m_tryPalettes.isEmpty())
        return;
    // Recorded since, with the same looks: a cue's now.
    for (auto it = m_tryScenes.begin(); it != m_tryScenes.end();)
        it = bakedScenes.contains(*it) || m_doc->function(*it) == nullptr ? m_tryScenes.erase(it) : std::next(it);
    QSet<quint32> played;
    if (!m_tryPalettes.isEmpty())
        for (quint32 sid : bakedScenes)
            if (const Scene *s = qobject_cast<const Scene *>(m_doc->function(sid)))
                for (quint32 pid : s->palettes())
                    played.insert(pid);
    for (auto it = m_tryPalettes.begin(); it != m_tryPalettes.end();)
        it = played.contains(*it) || m_doc->palette(*it) == nullptr ? m_tryPalettes.erase(it) : std::next(it);
    // A scene let go of was still fading out: again, when it has.
    if (!isTrying() && !m_tryScenes.isEmpty())
        m_sweepTimer->start();
}
