/*
  Q Light Controller Plus
  showtreeconvert.cpp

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

#include <algorithm>
#include <functional>

#include "showtreecontroller.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "cueoutput.h"
#include "collection.h"
#include "chaser.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

/* Convert to tracking… (docs/design/SHOW_TREE_DESIGN.md §7, P4). An imported list is
   Non-tracking: every cue Block, carrying its looks forward by repeating
   them or by including the cue before. Converting makes the list Tracking
   one change at a time, each kept only if every cue still plays exactly
   what it played: the same stage (ShowTree::stageOf) and the same generated
   scenes -- target, palettes, what each leaves out for another layer and
   what it lays out over -- and opaque functions. So the DMX output is
   unchanged cue by cue, by construction, and a change that would alter it
   is simply not made (the cue stays Block, the value stays). */

namespace
{
/** What a cue plays, as the bake would make it: its scenes' signatures and
    its opaque functions, order-free (in a cue that doesn't mix, each
    fixture's attribute has one writer, so the order doesn't matter). */
typedef QMap<quint32, QStringList> Plays;
}

QHash<quint64, uchar> ShowTreeController::staticCueOutput(const CueList &list, const QList<ResolvedCue> &resolved,
                                                          int index, QStringList *effects) const
{
    QHash<quint64, uchar> out;
    if (index < 0 || index >= resolved.count())
        return out;
    const ResolvedCue &rc = resolved.at(index);
    QHash<int, ScenePlan> byLayer;
    for (const ScenePlan &p : planCue(list, resolved, index))
        byLayer.insert(p.layer, p);

    auto isHtp = [this](quint32 fid, quint32 ch) {
        Fixture *fx = m_doc->fixture(fid);
        if (fx == nullptr)
            return false;
        if (fx->forcedHTPChannels().contains(int(ch)))
            return true;
        if (fx->forcedLTPChannels().contains(int(ch)))
            return false;
        const QLCChannel *c = fx->channel(ch);
        return c != nullptr && c->group() == QLCChannel::Intensity;
    };
    auto merge = [&](const QHash<quint64, uchar> &one) {
        for (auto it = one.constBegin(); it != one.constEnd(); ++it)
        {
            const quint32 fid = quint32(it.key() >> 32), ch = quint32(it.key() & 0xFFFFFFFF);
            if (out.contains(it.key()) && isHtp(fid, ch))
                out[it.key()] = qMax(out.value(it.key()), it.value());
            else
                out[it.key()] = it.value();             // LTP: the later started
        }
    };

    // In layer order, as the cue's Collection runs them.
    for (int k = 0; k < rc.layers.count(); ++k)
    {
        const ResolvedLayer &rl = rc.layers.at(k);
        if (rl.target.isOpaque())
        {
            const QHash<quint32, QHash<quint32, uchar>> o = CueOutput::compute(m_doc, rl.target.function);
            QHash<quint64, uchar> one;
            for (auto f = o.constBegin(); f != o.constEnd(); ++f)
                for (auto c = f.value().constBegin(); c != f.value().constEnd(); ++c)
                    one.insert((quint64(f.key()) << 32) | c.key(), c.value());
            merge(one);
            continue;
        }
        if (!byLayer.contains(k))
            continue;
        const ScenePlan &plan = byLayer.value(k);
        // A scene as the bake would make it, never added to the show.
        Scene scene(m_doc);
        for (quint32 g : plan.target.groups)
            scene.addFixtureGroup(g);
        for (quint32 f : plan.target.fixtures)
            scene.addFixture(f);
        for (quint32 p : plan.palettes)
            scene.addPalette(p);
        for (auto it = plan.excluded.constBegin(); it != plan.excluded.constEnd(); ++it)
            scene.setExcludedFixtures(it.key(), it.value());
        for (quint32 p : plan.palettes)
            if (plan.spanGroups.contains(p) || plan.spanFixtures.contains(p))
            {
                Scene::LayoutSpan span;
                span.groups = plan.spanGroups.value(p);
                span.fixtures = plan.spanFixtures.value(p);
                scene.setLayoutSpan(p, span);
            }
        const QList<quint32> pals = scene.palettes();
        QHash<quint64, uchar> one;
        for (quint32 pid : pals)
        {
            QLCPalette *palette = m_doc->palette(pid);
            if (palette == nullptr)
                continue;
            const QList<quint32> left = plan.excluded.value(pid);
            if (palette->type() == QLCPalette::Effect)
            {
                if (effects != nullptr)
                {
                    QList<quint32> lit = targetFixtures(plan.target);
                    QStringList on;
                    for (quint32 f : lit)
                        if (!left.contains(f))
                            on << QString::number(f);
                    *effects << QStringLiteral("%1:%2:%3|%4").arg(pid).arg(on.join(QLatin1Char(',')),
                                                                     idsToString(plan.spanGroups.value(pid)),
                                                                     idsToString(plan.spanFixtures.value(pid)));
                }
                continue;
            }
            if (QLCPalette::isEffectScoped(m_doc, pals, pid))
                continue;
            const int cOff = QLCPalette::colorSetOffset(m_doc, pals, pid);
            const QList<SceneValue> vals = palette->valuesFromFixtureGroups(m_doc, scene.fixtureGroups(), &scene, cOff)
                                           + palette->valuesFromFixtures(m_doc, scene.fixtures(), &scene, cOff);
            for (const SceneValue &sv : vals)
                if (!left.contains(sv.fxi))
                    one.insert((quint64(sv.fxi) << 32) | sv.channel, sv.value);
        }
        const int lookDim = QLCPalette::lookDimmerValue(m_doc, pals);
        for (auto it = one.begin(); it != one.end(); ++it)
            it.value() = QLCPalette::dimScaleWithoutDimmer(m_doc->fixture(quint32(it.key() >> 32)),
                                                           quint32(it.key() & 0xFFFFFFFF), it.value(), lookDim);
        merge(one);
    }
    if (effects != nullptr)
        effects->sort();
    return out;
}

int ShowTreeController::importDifferences(quint32 chaserId, quint32 listId, QStringList *lines,
                                          int *checked) const
{
    const CueList *list = cueList(listId);
    if (list == nullptr)
    {
        if (checked != nullptr)
            *checked = 0;
        return 0;
    }
    return importDifferences(chaserId, *list, lines, checked);
}

int ShowTreeController::importDifferences(quint32 chaserId, const CueList &theList, QStringList *lines,
                                          int *checked) const
{
    const Chaser *chaser = qobject_cast<const Chaser *>(m_doc->function(chaserId));
    const CueList *list = &theList;
    if (checked != nullptr)
        *checked = 0;
    if (chaser == nullptr)
        return 0;

    auto isHtp = [this](quint64 key) {
        Fixture *fx = m_doc->fixture(quint32(key >> 32));
        const int ch = int(key & 0xFFFFFFFF);
        if (fx == nullptr)
            return false;
        if (fx->forcedHTPChannels().contains(ch))
            return true;
        if (fx->forcedLTPChannels().contains(ch))
            return false;
        const QLCChannel *c = fx->channel(quint32(ch));
        return c != nullptr && c->group() == QLCChannel::Intensity;
    };
    // The step as the chaser runs it: a Collection starts its members in
    // order, each writing as it would alone -- HTP on intensity, else the
    // one started later.
    std::function<void(quint32, QHash<quint64, uchar> &, int)> play;
    play = [&](quint32 fid, QHash<quint64, uchar> &out, int depth) {
        const Function *f = m_doc->function(fid);
        if (f == nullptr || depth > 8)
            return;
        if (const Collection *coll = qobject_cast<const Collection *>(f))
        {
            for (quint32 m : coll->functions())
                play(m, out, depth + 1);
            return;
        }
        const QHash<quint32, QHash<quint32, uchar>> o = CueOutput::compute(m_doc, fid);
        for (auto fx = o.constBegin(); fx != o.constEnd(); ++fx)
            for (auto c = fx.value().constBegin(); c != fx.value().constEnd(); ++c)
            {
                const quint64 key = (quint64(fx.key()) << 32) | c.key();
                if (out.contains(key) && isHtp(key))
                    out[key] = qMax(out.value(key), c.value());
                else
                    out[key] = c.value();
            }
    };

    const QList<ChaserStep> steps = chaser->steps();
    const QList<ResolvedCue> resolved = resolve(*list, lineAimTest());
    int total = 0;
    for (int i = 0; i < list->cues.count() && i < steps.count(); ++i)
    {
        QHash<quint64, uchar> was;
        play(steps.at(i).fid, was, 0);
        const QHash<quint64, uchar> now = staticCueOutput(*list, resolved, i);
        // A channel only one side sets is 0 on the other (the idle rig).
        QSet<quint64> keys;
        for (auto it = was.constBegin(); it != was.constEnd(); ++it)
            keys.insert(it.key());
        for (auto it = now.constBegin(); it != now.constEnd(); ++it)
            keys.insert(it.key());
        int n = 0;
        QSet<quint32> fixtures;
        for (quint64 k : keys)
            if (was.value(k) != now.value(k))
            {
                ++n;
                fixtures.insert(quint32(k >> 32));
            }
        if (checked != nullptr)
            ++*checked;
        if (n == 0)
            continue;
        total += n;
        if (lines != nullptr)
            *lines << tr("Cue %1: %n channel(s)", "", n).arg(cueLabel(*list, i))
                      + tr(" on %n fixture(s) differ from the chaser's step.", "", int(fixtures.count()));
    }
    return total;
}

ShowTreeController::ConvertPlan ShowTreeController::planConvertToTracking(quint32 listId) const
{
    ConvertPlan plan;
    const CueList *src = cueList(listId);
    if (src == nullptr)
    {
        plan.why = tr("No such cue list.");
        return plan;
    }
    if (src->looks)
    {
        plan.why = tr("Hits never track: each plays only what it has.");
        return plan;
    }
    if (src->isSubCues() || subCueListsOf(listId) > 0)
    {
        plan.why = src->isSubCues() ? tr("Sub-cues always track from the one before.")
                                    : tr("It has sub-cues: Convert reads imported lists, which have none.");
        return plan;
    }
    const LineAimTest aimTest = lineAimTest();
    quint32 next = m_nextId;

    auto plays = [&](const CueList &list) {
        Plays out;
        const QList<ResolvedCue> r = resolve(list, aimTest);
        for (int i = 0; i < r.count(); ++i)
        {
            QStringList sigs;
            for (const ScenePlan &p : planCue(list, r, i))
                sigs << p.signature();
            for (const ResolvedLayer &rl : r.at(i).layers)
                if (rl.target.isOpaque())
                    sigs << rl.target.signature();
            // A cue that mixes: order kept (LTP between its scenes).
            if (!list.cues.at(i).mixOverlap)
                sigs.sort();
            out.insert(r.at(i).cueId, sigs);
        }
        return out;
    };
    auto stages = [&](const CueList &list) {
        QMap<quint32, Stage> out;
        for (const ResolvedCue &rc : resolve(list, aimTest))
            out.insert(rc.cueId, stageOf(rc));
        return out;
    };
    Plays playsBefore = plays(*src);
    const QMap<quint32, Stage> stageBefore = stages(*src);
    auto same = [&](const CueList &list) {
        return stages(list) == stageBefore && plays(list) == playsBefore;
    };
    auto label = [&](const CueList &list, quint32 cueId) {
        return cueLabel(list, list.indexOf(cueId));
    };
    auto layerName = [this](const Layer &l) {
        return l.name.isEmpty() ? targetLabel(l.target) : l.name;
    };

    CueList work = *src;
    // Each cue's mode as it plays now, made explicit; then the list tracks.
    for (Cue &c : work.cues)
    {
        if (c.mode != CueMode::ListDefault)
            continue;
        if (c.reusable != invalidId())
        {
            plan.why = tr("Cue %1 is a use of the reusable cue %2 and plays the list's mode: give it a "
                          "mode of its own first (or Unlink it here).")
                       .arg(label(work, c.id), reusableName(c.reusable));
            return plan;
        }
        c.mode = effectiveMode(*src, c);
    }
    work.mode = ListMode::Tracking;
    if (!same(work))
    {
        plan.why = tr("The list can't be made tracking without changing what it plays.");
        return plan;
    }

    // 0. One rule for overlaps (open 13): a cue that mixes (an import keeps
    //    the chaser's highest-wins) is put on the tree's rule -- the most
    //    specific source wins, then the deeper layer, then the lower -- where
    //    its output is the same channel for channel (static values and
    //    where each effect plays). Else it stays Mix, flagged, and said.
    for (int i = 0; i < work.cues.count(); ++i)
    {
        const Cue c = work.cues.at(i);
        if (!c.mixOverlap || c.reusable != invalidId())
            continue;
        CueList cand = work;
        cand.cues[i].mixOverlap = false;
        QStringList e0, e1;
        const QHash<quint64, uchar> o0 = staticCueOutput(work, resolve(work, aimTest), i, &e0);
        const QHash<quint64, uchar> o1 = staticCueOutput(cand, resolve(cand, aimTest), i, &e1);
        if (o0 == o1 && e0 == e1 && stages(cand) == stageBefore)
        {
            work = cand;
            playsBefore.insert(c.id, plays(cand).value(c.id));
            ++plan.mixCleared;
            plan.changes << tr("%1: overlapping layers follow the one rule now (it plays the same)")
                            .arg(label(work, c.id));
            continue;
        }
        int n = 0;
        QSet<quint64> keys;
        for (auto it = o0.constBegin(); it != o0.constEnd(); ++it)
            keys.insert(it.key());
        for (auto it = o1.constBegin(); it != o1.constEnd(); ++it)
            keys.insert(it.key());
        QSet<quint32> fixtures;
        for (quint64 k : keys)
            if (o0.value(k) != o1.value(k))
            {
                ++n;
                fixtures.insert(quint32(k >> 32));
            }
        QString line = n > 0
                ? tr("%1: stays Mix — the one rule would change %n channel(s)", "", n).arg(label(work, c.id))
                  + tr(" on %n fixture(s)", "", int(fixtures.count()))
                : tr("%1: stays Mix — the one rule would change where an effect plays").arg(label(work, c.id));
        plan.mixKept << line;
        plan.changes << line;
    }

    // 1. Each Block cue tracks from the one before, where it then plays the
    //    same: an include of the cue before goes (tracking brings it), and a
    //    layer the cue before passes on but this cue doesn't light is
    //    released there (Release goes to the base cue, else dark).
    for (int i = 1; i < work.cues.count(); ++i)
    {
        const Cue &c = work.cues.at(i);
        // The cue before as it plays: past skipped ones (they pass nothing on).
        const int p = playedBefore(work, i);
        if (c.mode != CueMode::Block || c.reusable != invalidId() || p < 0)
            continue;
        const quint32 prevId = work.cues.at(p).id;
        const QList<ResolvedCue> now = resolve(work, aimTest);
        QSet<QString> lit;
        for (const ResolvedLayer &rl : now.at(i).layers)
            lit.insert(rl.target.signature());

        auto attempt = [&](bool dropInclude, QStringList *said, int *releases, bool *dropped) -> bool {
            CueList cand = work;
            Cue &cc = cand.cues[i];
            Cue &prev = cand.cues[p];
            cc.mode = CueMode::ListDefault;
            *dropped = dropInclude && cc.includes.removeAll(prevId) > 0;
            *releases = 0;
            for (const ResolvedLayer &pl : now.at(p).passOn)
            {
                if (lit.contains(pl.target.signature()))
                    continue;
                if (prev.reusable != invalidId())
                    return false;               // its layers are a reusable's
                Layer *own = nullptr;
                for (Layer &l : prev.layers)
                    if (l.target == pl.target && l.parent == invalidId())
                        own = &l;
                if (own == nullptr)
                {
                    Layer fresh;
                    fresh.id = next++;
                    fresh.target = pl.target;
                    prev.layers << fresh;
                    own = &prev.layers.last();
                }
                if (!own->release)
                {
                    own->release = true;
                    ++*releases;
                    *said << tr("%1: %2 released (%3 doesn't light it)")
                             .arg(label(cand, prevId), layerName(*own), label(cand, cc.id));
                }
            }
            if (!same(cand))
                return false;
            work = cand;
            return true;
        };

        QStringList said;
        int releases = 0;
        bool dropped = false;
        const bool includesPrev = c.includes.contains(prevId);
        bool tracks = attempt(true, &said, &releases, &dropped);
        if (!tracks && includesPrev)
        {
            said.clear();
            tracks = attempt(false, &said, &releases, &dropped);
        }
        if (tracks)
        {
            ++plan.tracking;
            plan.releases += releases;
            QString line = tr("%1: tracks from %2").arg(label(work, work.cues.at(i).id), label(work, prevId));
            if (dropped)
            {
                ++plan.includesRemoved;
                line += tr(" (its include of %1 taken out)").arg(label(work, prevId));
            }
            plan.changes << line << said;
        }
        else
        {
            ++plan.blocks;
            plan.changes << tr("%1: stays Block (tracking would change what it plays)")
                            .arg(label(work, work.cues.at(i).id));
        }
    }

    // 2. In each cue that starts from the one before: a value its own layer
    //    sets to what tracks in anyway is taken out; a layer left with
    //    nothing of its own (and no Release, no name of its own to keep) is
    //    taken out too -- each only where every cue still plays the same.
    struct Stripped { QStringList lines; int looks = 0; int layers = 0; };
    auto strip = [&](CueList &w, int i) {
        Stripped st;
        if (w.cues.at(i).reusable != invalidId())
            return st;
        const CueMode mode = effectiveMode(w, w.cues.at(i));
        if (mode != CueMode::Track && mode != CueMode::CueOnly)
            return st;
        const quint32 cueId = w.cues.at(i).id;
        for (int k = 0; k < w.cues.at(i).layers.count(); ++k)
        {
            const Layer l = w.cues.at(i).layers.at(k);
            if (l.reusable != invalidId() || l.target.isOpaque() || l.parent != invalidId()
                || !l.continues.isEmpty() || !l.continuesAlso.isEmpty())
                continue;
            bool hasChild = false;
            for (const Layer &o : w.cues.at(i).layers)
                hasChild |= o.parent == l.id;
            if (hasChild)
                continue;
            QStringList gone;
            for (const Look &look : l.looks)
            {
                CueList cand = w;
                Layer *cl = cand.cues[i].layer(l.id);
                Look empty;
                empty.key = look.key;
                cl->setLook(empty);
                if (!same(cand))
                    continue;
                w = cand;
                ++st.looks;
                gone << keyLabel(look.key);
            }
            const Layer *after = w.cues.at(i).layer(l.id);
            bool removed = false;
            if (after != nullptr && after->looks.isEmpty() && !after->release)
            {
                CueList cand = w;
                for (int m = 0; m < cand.cues.at(i).layers.count(); ++m)
                    if (cand.cues.at(i).layers.at(m).id == l.id)
                    {
                        cand.cues[i].layers.removeAt(m);
                        break;
                    }
                if (same(cand))
                {
                    w = cand;
                    removed = true;
                    ++st.layers;
                }
            }
            if (removed)
                st.lines << tr("%1: %2 — all of it tracks in, layer taken out").arg(label(w, cueId), layerName(l));
            else if (!gone.isEmpty())
                st.lines << tr("%1: %2 %3 — tracks in, taken out")
                            .arg(label(w, cueId), layerName(l), gone.join(QStringLiteral(", ")));
            if (removed)
                --k;
        }
        return st;
    };
    for (int i = 1; i < work.cues.count(); ++i)
    {
        const Stripped st = strip(work, i);
        plan.looksRemoved += st.looks;
        plan.layersRemoved += st.layers;
        plan.changes << st.lines;
    }

    // 3. Cue-only (open 18): a cue whose changes the next cue undoes --
    //    0.0.6 adds FlashWashes, 0.0.7 goes back to 0.0.5 -- is made
    //    Cue-only where that takes repetition out: the next cue then starts
    //    from what this one started from (a Block one may track), releases
    //    made for it go, and what then repeats is taken out. Kept only when
    //    every cue plays the same and the list holds less.
    auto weight = [](const CueList &l) {
        int n = 0;
        for (const Cue &c : l.cues)
        {
            n += int(c.includes.count()) + int(c.looks.count());
            for (const Layer &y : c.layers)
                n += 1 + int(y.looks.count()) + (y.release ? 1 : 0);
        }
        return n;
    };
    for (int i = 1; i + 1 < work.cues.count(); ++i)
    {
        const Cue &c = work.cues.at(i);
        if (c.reusable != invalidId() || work.cues.at(i + 1).reusable != invalidId()
            || effectiveMode(work, c) != CueMode::Track
            || c.skip || work.cues.at(i + 1).skip || work.cues.at(i - 1).skip)
            continue;
        const bool nextBlock = effectiveMode(work, work.cues.at(i + 1)) == CueMode::Block;
        CueList best;
        Stripped bestSt;
        int bestReleases = 0;
        QStringList bestNames;
        bool found = false;
        for (int variant = 0; variant < (nextBlock ? 2 : 1); ++variant)
        {
            CueList cand = work;
            cand.cues[i].mode = CueMode::CueOnly;
            if (variant == 1)
            {
                cand.cues[i + 1].mode = CueMode::ListDefault;
                cand.cues[i + 1].includes.removeAll(cand.cues.at(i - 1).id);
            }
            if (!same(cand))
                continue;
            // Releases in it: the next cue no longer starts from it.
            int dropped = 0;
            QStringList names;
            for (int k = 0; k < cand.cues.at(i).layers.count(); ++k)
            {
                if (!cand.cues.at(i).layers.at(k).release)
                    continue;
                CueList r = cand;
                r.cues[i].layers[k].release = false;
                if (same(r))
                {
                    cand = r;
                    ++dropped;
                    names << tr("%1: %2 released").arg(label(cand, cand.cues.at(i).id),
                                                        layerName(cand.cues.at(i).layers.at(k)));
                }
            }
            const Stripped st = strip(cand, i + 1);
            if (weight(cand) < weight(found ? best : work))
            {
                best = cand;
                bestSt = st;
                bestReleases = dropped;
                bestNames = names;
                found = true;
            }
        }
        if (!found)
            continue;
        // What step 1 said about what is now undone.
        for (int k = int(plan.changes.count()) - 1; k >= 0; --k)
        {
            const QString &ln = plan.changes.at(k);
            bool gone = false;
            for (const QString &n : bestNames)
                gone |= ln.startsWith(n + QLatin1Char(' '));
            if (nextBlock && ln.startsWith(label(work, work.cues.at(i + 1).id) + tr(": stays Block")))
                gone = gone || effectiveMode(best, best.cues.at(i + 1)) != CueMode::Block;
            if (gone)
                plan.changes.removeAt(k);
        }
        const bool nowTracks = nextBlock && effectiveMode(best, best.cues.at(i + 1)) != CueMode::Block;
        work = best;
        ++plan.cueOnly;
        plan.looksRemoved += bestSt.looks;
        plan.layersRemoved += bestSt.layers;
        plan.releases -= qMin(plan.releases, bestReleases);
        QString line = tr("%1: Cue-only (%2 starts from what %1 started from)")
                       .arg(label(work, work.cues.at(i).id), label(work, work.cues.at(i + 1).id));
        if (bestReleases > 0)
            line += tr(", %n release(s) no longer needed", "", bestReleases);
        plan.changes << line;
        if (nowTracks)
        {
            ++plan.tracking;
            --plan.blocks;
            plan.changes << tr("%1: tracks from %2").arg(label(work, work.cues.at(i + 1).id),
                                                         label(work, work.cues.at(i - 1).id));
        }
        plan.changes << bestSt.lines;
    }

    // The base of it all: nothing changed on stage, checked once more as a
    // whole.
    plan.ok = same(work);
    if (!plan.ok)
    {
        plan.why = tr("The converted list would play differently.");
        return plan;
    }
    // In list order, each cue's lines together (a release is said with
    // the cue it is set in).
    {
        QList<QPair<int, QString>> keyed;
        for (int k = 0; k < plan.changes.count(); ++k)
        {
            int at = int(work.cues.count());
            for (int i = 0; i < work.cues.count(); ++i)
                if (plan.changes.at(k).startsWith(cueLabel(work, i) + QLatin1Char(':')))
                    at = i;
            keyed << qMakePair(at, plan.changes.at(k));
        }
        std::stable_sort(keyed.begin(), keyed.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
            return a.first < b.first;
        });
        plan.changes.clear();
        for (const auto &k : keyed)
            plan.changes << k.second;
    }
    plan.list = work;
    if (plan.tracking == 0 && plan.looksRemoved == 0 && plan.layersRemoved == 0 && plan.mixCleared == 0
        && plan.cueOnly == 0 && src->mode == ListMode::Tracking)
    {
        plan.ok = false;
        plan.why = tr("Nothing to convert: %1 tracks already.").arg(src->name);
    }
    return plan;
}

bool ShowTreeController::convertToTracking(quint32 listId, ConvertPlan *planOut)
{
    const ConvertPlan plan = planConvertToTracking(listId);
    if (planOut != nullptr)
        *planOut = plan;
    if (!plan.ok)
        return false;
    // Ids the plan gave new layers (a release on a layer only carried in).
    for (const Cue &c : plan.list.cues)
        for (const Layer &l : c.layers)
            m_nextId = qMax(m_nextId, l.id + 1);
    return edit(tr("Convert %1 to tracking").arg(plan.list.name), [&](QList<Production> &ps) {
        for (Production &p : ps)
            for (CueList &l : p.lists)
                if (l.id == listId)
                {
                    const quint32 chaser = l.chaser;
                    QHash<quint32, quint32> colls;
                    for (const Cue &c : l.cues)
                        colls.insert(c.id, c.collection);
                    l = plan.list;
                    l.chaser = chaser;
                    for (Cue &c : l.cues)
                        c.collection = colls.value(c.id, c.collection);
                    return true;
                }
        return false;
    });
}

/* The import's tracking reading (Branson, 2026-10-22): "a consistent
   collection in a collection should be interpreted as that setting in the
   first cue, and then tracking in the rest where it appears in line". A
   layer read from the same function as one the cue before puts on stage
   (DH's 0.0.0-base in every step, a scene two steps share) is set where it
   starts and tracks on; an include of what the cue before already plays
   goes too; what the cue before plays that this cue doesn't is released
   there (it leaves as the step ended); back after a gap, it is set again.
   Each cue only where every cue then plays exactly what it did -- the
   same stage and the same scenes, as Convert checks -- else it stays
   Block and repeats it, as the plain import does. */
void ShowTreeController::trackRepeats(CueList &list, const QHash<quint32, quint32> &originIn, ImportReport &report,
                                      const std::function<quint32()> &newId) const
{
    if (list.cues.count() < 2 || list.looks || list.isSubCues())
        return;
    const LineAimTest aimTest = lineAimTest();
    QHash<quint32, quint32> origin = originIn;

    auto plays = [&](const CueList &l) {
        Plays out;
        const QList<ResolvedCue> r = resolve(l, aimTest);
        for (int i = 0; i < r.count(); ++i)
        {
            QStringList sigs;
            for (const ScenePlan &p : planCue(l, r, i))
                sigs << p.signature();
            for (const ResolvedLayer &rl : r.at(i).layers)
                if (rl.target.isOpaque())
                    sigs << rl.target.signature();
            if (!l.cues.at(i).mixOverlap)
                sigs.sort();
            out.insert(r.at(i).cueId, sigs);
        }
        return out;
    };
    auto stages = [&](const CueList &l) {
        QMap<quint32, Stage> out;
        for (const ResolvedCue &rc : resolve(l, aimTest))
            out.insert(rc.cueId, stageOf(rc));
        return out;
    };
    const QMap<quint32, Stage> stageBefore = stages(list);
    const Plays playsBefore = plays(list);
    auto same = [&](const CueList &l) {
        return stages(l) == stageBefore && plays(l) == playsBefore;
    };
    auto name = [this](quint32 fid, const Target &target) {
        const Function *f = m_doc->function(fid);
        return f != nullptr ? f->name() : targetLabel(target);
    };

    // Each cue as it plays now (Block), made explicit; the list tracks.
    CueList work = list;
    for (Cue &c : work.cues)
        if (c.mode == CueMode::ListDefault)
            c.mode = effectiveMode(list, c);
    work.mode = ListMode::Tracking;
    if (!same(work))
        return;

    // What each step put on stage, by the function each layer came from
    // (its own scenes, a nested collection's, an included step's).
    QList<QSet<quint32>> onStage;
    for (const ResolvedCue &rc : resolve(list, aimTest))
    {
        QSet<quint32> fs;
        for (const ResolvedLayer &rl : rc.layers)
            if (origin.contains(rl.layerId))
                fs.insert(origin.value(rl.layerId));
        onStage << fs;
    }

    int tracking = 0, layers = 0, includes = 0, releases = 0;
    QStringList notes;
    for (int i = 1; i < work.cues.count(); ++i)
    {
        const int p = playedBefore(work, i);
        if (p < 0 || work.cues.at(i).skip || work.cues.at(i).reusable != invalidId()
            || work.cues.at(p).reusable != invalidId())
            continue;
        const QList<ResolvedCue> now = resolve(work, aimTest);
        CueList cand = work;
        Cue &cc = cand.cues[i];
        Cue &prev = cand.cues[p];
        cc.mode = CueMode::ListDefault;

        // What repeats from the cue before: not set again, it tracks in.
        QStringList carried;
        int layersGone = 0, includesGone = 0;
        for (int k = int(cc.layers.count()) - 1; k >= 0; --k)
        {
            const Layer &l = cc.layers.at(k);
            if (!origin.contains(l.id) || !onStage.at(p).contains(origin.value(l.id)))
                continue;
            carried.prepend(name(origin.value(l.id), l.target));
            cc.layers.removeAt(k);
            ++layersGone;
        }
        for (int k = int(cc.includes.count()) - 1; k >= 0; --k)
        {
            const int x = cand.indexOf(cc.includes.at(k));
            if (x < 0 || onStage.at(x).isEmpty())
                continue;
            bool all = true;
            for (quint32 f : onStage.at(x))
                all = all && onStage.at(p).contains(f);
            if (!all)
                continue;
            carried.prepend(tr("cue %1").arg(cueLabel(cand, x)));
            cc.includes.removeAt(k);
            ++includesGone;
        }
        if (layersGone + includesGone == 0)
            continue;               // nothing repeats: it stays Block

        // What the cue before plays that this one doesn't: released there.
        QStringList released;
        for (const ResolvedLayer &pl : now.at(p).passOn)
        {
            const quint32 fid = origin.value(pl.layerId, invalidId());
            if (fid != invalidId() && onStage.at(i).contains(fid))
                continue;
            Layer *own = prev.layer(pl.layerId);
            if (own != nullptr && own->parent != invalidId())
                own = nullptr;
            if (own == nullptr)
            {
                Layer fresh;
                fresh.id = newId();
                fresh.target = pl.target;
                prev.layers << fresh;
                own = &prev.layers.last();
                if (fid != invalidId())
                    origin.insert(fresh.id, fid);
            }
            if (!own->release)
            {
                own->release = true;
                released << name(fid, pl.target);
            }
        }
        if (!same(cand))
            continue;               // it would play differently: stays Block
        work = cand;
        ++tracking;
        layers += layersGone;
        includes += includesGone;
        releases += int(released.count());
        carried.removeDuplicates();
        notes << tr("Cue %1: tracks from %2; not set again, tracks in: %3")
                 .arg(cueLabel(work, i), cueLabel(work, p), carried.join(QStringLiteral(", ")));
        if (!released.isEmpty())
            notes << tr("Cue %1: %2 released (cue %3 doesn't play it)")
                     .arg(cueLabel(work, p), released.join(QStringLiteral(", ")), cueLabel(work, i));
    }
    if (tracking == 0)
        return;
    list = work;
    report.trackingCues = tracking;
    report.trackedLayers = layers;
    report.trackedIncludes = includes;
    report.trackReleases = releases;
    report.trackNotes = notes;
}

/* Repeats (F4, the 2026-12-05 workflow evaluation): in his DanceHysteria-0.6
   most looks set a value to exactly what tracks in -- a duplicate restates
   everything, and a value picked again "to be sure" stays. Each one stops a
   later change to the cue that set it at this cue. They are marked
   "= tracked" in the tree and on the layer page, and Tidy Repeats takes
   them out where every cue then plays exactly as it did. */
QHash<quint32, QStringList> ShowTreeController::repeatedLooks(const CueList &list, const QList<ResolvedCue> &resolved,
                                                              int index) const
{
    QHash<quint32, QStringList> out;
    if (list.looks || index <= 0 || index >= list.cues.count() || index >= resolved.count())
        return out;
    const Cue &cue = list.cues.at(index);
    if (cue.reusable != invalidId())
        return out;
    const CueMode mode = effectiveMode(list, cue);
    if (mode != CueMode::Track && mode != CueMode::CueOnly)
        return out;
    // A cue that includes others starts from more than what tracks in
    // (the includes merge in first): not read here.
    if (!cue.includes.isEmpty())
        return out;
    const int p = playedBefore(list, index);
    if (p < 0 || p >= resolved.count())
        return out;
    const QList<ResolvedLayer> &in = resolved.at(p).passOn;
    // A key the cue's own looks set reaches its layers: without the layer's
    // own value there, the cue's would play instead of what tracks in.
    QSet<QString> cueKeys;
    for (const Look &l : cue.looks)
        cueKeys.insert(l.key);
    // What tracks in, by target (the first, as ResolvedCue::layer()).
    QHash<QString, const ResolvedLayer *> bySig;
    for (const ResolvedLayer &rl : in)
    {
        const QString sig = rl.target.signature();
        if (!bySig.contains(sig))
            bySig.insert(sig, &rl);
    }
    // Two own layers on one target: the second starts from the first, not
    // from what tracks in -- neither is read.
    QHash<QString, int> ownSigs;
    for (const Layer &layer : cue.layers)
        ownSigs[layer.target.signature()] += 1;
    for (const Layer &layer : cue.layers)
    {
        if (layer.reusable != invalidId() || layer.target.isOpaque() || layer.looks.isEmpty()
            || layer.parent != invalidId() || !layer.continuesAlso.isEmpty())
            continue;
        const QString own = layer.target.signature();
        if (ownSigs.value(own) > 1)
            continue;
        // As the resolver takes it: its own target first, then what it
        // carries on from.
        const ResolvedLayer *carried = bySig.value(own, nullptr);
        if (carried == nullptr && !layer.continues.isEmpty())
            carried = bySig.value(layer.continues.signature(), nullptr);
        if (carried == nullptr)
            continue;
        QStringList keys;
        for (const Look &look : layer.looks)
        {
            if (cueKeys.contains(look.key))
                continue;
            auto it = carried->values.constFind(look.key);
            if (it == carried->values.constEnd())
                continue;
            // One effect / one formation with other layers (D10, D17): the
            // layer's own is its own, not the same thing.
            if (it.value().span != invalidId() || it.value().formation != invalidId())
                continue;
            if (it.value().look == look)
                keys << look.key;
        }
        if (!keys.isEmpty())
            out.insert(layer.id, keys);
    }
    return out;
}

int ShowTreeController::repeatedLookCount(quint32 listId) const
{
    const CueList *list = cueList(listId);
    if (list == nullptr || list->looks)
        return 0;
    const QList<ResolvedCue> r = resolved(*list);
    int n = 0;
    for (int i = 1; i < list->cues.count(); ++i)
    {
        const QHash<quint32, QStringList> marks = repeatedLooks(*list, r, i);
        for (auto it = marks.constBegin(); it != marks.constEnd(); ++it)
            n += int(it.value().count());
    }
    return n;
}

bool ShowTreeController::copyOnlyRepeats(quint32 cueId) const
{
    const CueList *list = listOfCue(cueId);
    if (list == nullptr || list->looks || list->isSubCues() || list->mode != ListMode::Tracking)
        return false;
    const int idx = list->indexOf(cueId);
    if (idx < 0)
        return false;
    const Cue &cue = list->cues.at(idx);
    if (cue.reusable != invalidId() || cue.skip)
        return false;
    // Something of its own a copy would set again.
    bool sets = !cue.looks.isEmpty();
    for (const Layer &l : cue.layers)
        sets = sets || (l.reusable == invalidId() && !l.looks.isEmpty());
    if (!sets)
        return false;
    // + Cue after it must play what it plays (not after a Cue-only cue or
    // one that releases: what tracks on is not what it shows).
    CueList probe = *list;
    Cue fresh;
    fresh.id = 0xFFFFFFF0;
    while (probe.cue(fresh.id) != nullptr)
        --fresh.id;
    probe.cues.insert(idx + 1, fresh);
    const QList<ResolvedCue> r = resolved(probe);
    return idx + 1 < r.count() && stageOf(r.at(idx)) == stageOf(r.at(idx + 1));
}

ShowTreeController::TidyPlan ShowTreeController::planTidyRepeats(quint32 listId) const
{
    TidyPlan plan;
    const CueList *src = cueList(listId);
    if (src == nullptr)
    {
        plan.why = tr("No such cue list.");
        return plan;
    }
    if (src->looks)
    {
        plan.why = tr("Hits never track: each plays only what it has.");
        return plan;
    }

    // What every cue plays, as Convert to tracking reads it: the stage and
    // the generated scenes (with this show's formations, as the bake) --
    // and the sub-cues under its cues, which start from what their cue
    // puts on stage. One resolve of the list per look.
    QList<const CueList *> subs;
    for (const Production &prod : m_productions)
        for (const CueList &l : prod.lists)
            if (l.isSubCues() && src->indexOf(l.subOf) >= 0)
                subs << &l;
    const LineAimTest aimTest = lineAimTest();
    const FormationRows formations = formationRows();
    struct Played
    {
        QMap<quint32, Stage> stages;
        Plays plays;
        bool operator==(const Played &o) const { return stages == o.stages && plays == o.plays; }
    };
    auto read = [&](Played &out, const CueList &list, const QList<ResolvedCue> &r) {
        for (int i = 0; i < r.count(); ++i)
        {
            out.stages.insert(r.at(i).cueId, stageOf(r.at(i)));
            QStringList sigs;
            for (const ScenePlan &p : planCue(list, r, i))
                sigs << p.signature();
            for (const ResolvedLayer &rl : r.at(i).layers)
                if (rl.target.isOpaque())
                    sigs << rl.target.signature();
            if (!list.cues.at(i).mixOverlap)
                sigs.sort();
            out.plays.insert(r.at(i).cueId, sigs);
        }
    };
    auto playedOf = [&](const CueList &list) {
        Played out;
        const QList<ResolvedCue> r = resolved(list);
        read(out, list, r);
        for (const CueList *sub : subs)
        {
            const int at = list.indexOf(sub->subOf);
            if (at < 0 || at >= r.count())
                continue;
            const QList<ResolvedLayer> start = r.at(at).layers;
            read(out, *sub, resolve(*sub, aimTest, &start, formations));
        }
        return out;
    };
    const Played before = playedOf(*src);
    auto same = [&](const CueList &list) { return playedOf(list) == before; };
    auto layerName = [this](const Layer &l) {
        return l.name.isEmpty() ? targetLabel(l.target) : l.name;
    };
    // A layer left with nothing of its own that may go: nothing else of its
    // own to keep (a name, a Release, a child, what it carries on from,
    // "I meant it", where it was unlinked from).
    auto mayGo = [](const Cue &cue, const Layer &l) {
        if (!l.looks.isEmpty() || l.release || !l.name.isEmpty() || l.parent != invalidId()
            || !l.continues.isEmpty() || !l.continuesAlso.isEmpty() || !l.meantOnScenery.isEmpty()
            || !l.meantBy.isEmpty() || !l.meantNote.isEmpty() || !l.unlinkedFrom.isEmpty())
            return false;
        for (const Layer &o : cue.layers)
            if (o.parent == l.id)
                return false;
        return true;
    };
    auto removeLayer = [](Cue &cue, quint32 layerId) {
        for (int m = 0; m < cue.layers.count(); ++m)
            if (cue.layers.at(m).id == layerId)
            {
                cue.layers.removeAt(m);
                return;
            }
    };

    CueList work = *src;
    for (int i = 1; i < work.cues.count(); ++i)
    {
        const QHash<quint32, QStringList> marks = repeatedLooks(work, resolved(work), i);
        if (marks.isEmpty())
            continue;
        const QString label = cueLabel(work, i);
        const QList<Layer> layers = work.cues.at(i).layers;
        QHash<quint32, QStringList> gone, kept;
        QSet<quint32> removed;

        // All of this cue's at once first: the usual case, one check.
        {
            CueList cand = work;
            Cue &cc = cand.cues[i];
            for (auto it = marks.constBegin(); it != marks.constEnd(); ++it)
                if (Layer *cl = cc.layer(it.key()))
                    for (const QString &key : it.value())
                    {
                        Look empty;
                        empty.key = key;
                        cl->setLook(empty);
                    }
            QSet<quint32> emptied;
            for (const Layer &l : layers)
                if (marks.contains(l.id))
                    if (const Layer *after = cc.layer(l.id))
                        if (mayGo(cc, *after))
                            emptied.insert(l.id);
            CueList withLayers = cand;
            for (quint32 id : emptied)
                removeLayer(withLayers.cues[i], id);
            if (same(withLayers))
            {
                work = withLayers;
                removed = emptied;
                gone = marks;
            }
            else if (same(cand))
            {
                work = cand;
                gone = marks;
            }
        }
        // Else one at a time, each kept only where it plays the same.
        if (gone.isEmpty())
        {
            for (const Layer &l : layers)
            {
                if (!marks.contains(l.id))
                    continue;
                for (const QString &key : marks.value(l.id))
                {
                    CueList cand = work;
                    Layer *cl = cand.cues[i].layer(l.id);
                    if (cl == nullptr)
                        continue;
                    Look empty;
                    empty.key = key;
                    cl->setLook(empty);
                    if (same(cand))
                    {
                        work = cand;
                        gone[l.id] << key;
                    }
                    else
                    {
                        kept[l.id] << key;
                    }
                }
                const Layer *after = work.cues.at(i).layer(l.id);
                if (gone.contains(l.id) && after != nullptr && mayGo(work.cues.at(i), *after))
                {
                    CueList cand = work;
                    removeLayer(cand.cues[i], l.id);
                    if (same(cand))
                    {
                        work = cand;
                        removed.insert(l.id);
                    }
                }
            }
        }
        // Said in the cue's layer order.
        auto names = [](const QStringList &keys) {
            QStringList out;
            for (const QString &k : keys)
                out << keyLabel(k);
            return out.join(QStringLiteral(", "));
        };
        for (const Layer &l : layers)
        {
            if (kept.contains(l.id))
                plan.kept << tr("%1: %2 %3 — kept: taking it out would change what plays")
                             .arg(label, layerName(l), names(kept.value(l.id)));
            if (!gone.contains(l.id))
                continue;
            plan.looksRemoved += int(gone.value(l.id).count());
            if (removed.contains(l.id))
                ++plan.layersRemoved;
            plan.changes << (removed.contains(l.id)
                             ? tr("%1: %2 %3 — tracks in, taken out (the layer had nothing else, so it goes too)")
                             : tr("%1: %2 %3 — tracks in, taken out"))
                            .arg(label, layerName(l), names(gone.value(l.id)));
        }
        if (!gone.isEmpty())
            ++plan.cues;
    }

    if (plan.looksRemoved == 0)
    {
        plan.why = !plan.kept.isEmpty()
                ? tr("Nothing to tidy in %1: taking out any value set again to what tracks in would change "
                     "what plays.").arg(src->name)
                : src->mode == ListMode::Tracking || src->isSubCues()
                  ? tr("Nothing to tidy in %1: no cue sets a value again to what tracks in.").arg(src->name)
                  : tr("Nothing to tidy in %1: it is Non-tracking, so nothing tracks in. Convert to Tracking… "
                       "takes out what repeats as it converts.").arg(src->name);
        return plan;
    }
    // The whole, once more.
    if (!same(work))
    {
        plan.why = tr("The tidied list would play differently.");
        return plan;
    }
    plan.ok = true;
    plan.list = work;
    return plan;
}

bool ShowTreeController::tidyRepeats(quint32 listId, TidyPlan *planOut)
{
    const TidyPlan plan = planTidyRepeats(listId);
    if (planOut != nullptr)
        *planOut = plan;
    if (!plan.ok)
        return false;
    return edit(tr("Tidy repeats in %1").arg(plan.list.name), [&](QList<Production> &ps) {
        for (Production &p : ps)
            for (CueList &l : p.lists)
                if (l.id == listId)
                {
                    // Only the cues' layers change: the rest of the list (its
                    // chaser, the cues' collections, anything set meanwhile)
                    // stays as it is.
                    for (Cue &c : l.cues)
                        if (const Cue *after = plan.list.cue(c.id))
                            c.layers = after->layers;
                    return true;
                }
        return false;
    });
}
