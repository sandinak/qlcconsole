/*
  Q Light Controller Plus
  showtreereusable.cpp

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

#include <QDebug>
#include <algorithm>

#include "showtreecontroller.h"
#include "collection.h"
#include "qlcpalette.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

/* Reusable layers and cues (docs/design/SHOW_TREE_DESIGN.md §1, P4) and Detach of a
   cue list to a plain chaser. A use of a reusable is an ordinary layer (or
   cue) in the tree with a link (Layer::reusable, Cue::reusable): the
   resolver, the bake and every edit see plain layers. After each edit
   syncReusables() makes the uses the same again -- the one the edit changed
   gives the reusable its content -- so "edit it anywhere, everywhere" holds
   for every operation, by mouse or typed, without each knowing about it. */

/****************************************************************************
 * Helpers
 ****************************************************************************/

static Cue *findCueIn(QList<Production> &productions, quint32 cueId, CueList **listOut = nullptr)
{
    for (Production &p : productions)
        for (CueList &l : p.lists)
            if (Cue *c = l.cue(cueId))
            {
                if (listOut != nullptr)
                    *listOut = &l;
                return c;
            }
    return nullptr;
}

static QString useKey(quint32 cueId, quint32 layerId, quint32 reusableId)
{
    return QStringLiteral("%1:%2:%3").arg(cueId).arg(layerId).arg(reusableId);
}

/** A reusable cue as a cue (for its content). */
static Cue asCue(const ReusableCue &r)
{
    Cue c;
    c.name = r.name;
    c.mode = r.mode;
    c.mixOverlap = r.mixOverlap;
    c.looks = r.looks;
    c.layers = r.layers;
    return c;
}

/** @a layers with ids from @a ids by position (new ones from @a newId),
    parents mapped along; what each use keeps of its own (what it carries
    on from) from @a keep by position. */
static QList<Layer> renumbered(const QList<Layer> &layers, const QList<Layer> &keep,
                               const std::function<quint32()> &newId, bool keepTracking)
{
    QList<Layer> out = layers;
    QHash<quint32, quint32> map;
    for (int i = 0; i < out.count(); ++i)
    {
        const quint32 id = i < keep.count() ? keep.at(i).id : newId();
        map.insert(layers.at(i).id, id);
        out[i].id = id;
        if (keepTracking)
        {
            out[i].continues = i < keep.count() ? keep.at(i).continues : Target();
            out[i].continuesAlso = i < keep.count() ? keep.at(i).continuesAlso : QList<Target>();
        }
    }
    for (Layer &l : out)
        if (l.parent != invalidId())
            l.parent = map.value(l.parent, invalidId());
    return out;
}

/* An effect look's fade in / out is part of what the uses of a reusable
   share. A show saved before that (0.4.12) can have uses whose fades
   differ: each keeps its own, as saved, until they agree again (Show
   Review CUE-18 says so, and shareReusableFades() makes them one). */

/** The looks' own timing in @a looks (an effect's always), by key. */
static QString fadeSig(const QList<Look> &looks)
{
    QStringList parts;
    for (const Look &l : looks)
        if (isEffectKey(l.key) || l.hasOwnTiming())
            parts << QStringLiteral("%1=%2").arg(l.key, l.timingSignature());
    parts.sort();
    return parts.join(QLatin1Char(';'));
}

static QString cueFadeSig(const Cue &c)
{
    QStringList parts(fadeSig(c.looks));
    for (const Layer &l : c.layers)
        parts << fadeSig(l.looks);
    return parts.join(QLatin1Char('#'));
}

/** @a to's looks take the timing @a from has for the same key. */
static void keepFades(QList<Look> &to, const QList<Look> &from)
{
    for (Look &l : to)
    {
        for (const Look &f : from)
            if (f.key == l.key)
            {
                l.takeTiming(f);
                break;
            }
    }
}

/** The same for a cue's looks and its layers. A layer takes the fades of
    its own self in @a fromLayers -- the same content (fades aside), else
    the same name and target -- never of the layer at its place: a layer
    inserted, moved or deleted elsewhere must not hand one layer's fades to
    another (two Dimmer effects in one cue share a key). A layer with no
    match keeps the fades it has. */
static void keepCueFades(QList<Look> &looks, QList<Layer> &layers, const QList<Look> &fromLooks,
                         const QList<Layer> &fromLayers)
{
    keepFades(looks, fromLooks);
    QVector<bool> used(fromLayers.count(), false);
    QVector<int> match(layers.count(), -1);
    // Same content first, for every layer, so a weaker match never takes
    // a layer another one is exactly.
    for (int i = 0; i < layers.count(); ++i)
    {
        const QString content = layerContent(layers.at(i), false);
        for (int k = 0; k < fromLayers.count(); ++k)
            if (!used.at(k) && layerContent(fromLayers.at(k), false) == content)
            {
                used[k] = true;
                match[i] = k;
                break;
            }
    }
    for (int i = 0; i < layers.count(); ++i)
    {
        if (match.at(i) >= 0)
            continue;
        const Layer &l = layers.at(i);
        for (int k = 0; k < fromLayers.count(); ++k)
        {
            const Layer &f = fromLayers.at(k);
            if (!used.at(k) && f.name == l.name && f.target.signature() == l.target.signature())
            {
                used[k] = true;
                match[i] = k;
                break;
            }
        }
    }
    for (int i = 0; i < layers.count(); ++i)
        if (match.at(i) >= 0)
            keepFades(layers[i].looks, fromLayers.at(match.at(i)).looks);
}

/** Whether every use of reusable layer @a rid in @a ps has the same effect
    fades (none: true); @a first gets the first use, in tree order. */
static bool layerUsesAgree(const QList<Production> &ps, quint32 rid, const Layer **first)
{
    *first = nullptr;
    QString sig;
    for (const Production &p : ps)
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                for (const Layer &layer : c.layers)
                {
                    if (layer.reusable != rid)
                        continue;
                    if (*first == nullptr)
                    {
                        *first = &layer;
                        sig = fadeSig(layer.looks);
                    }
                    else if (fadeSig(layer.looks) != sig)
                        return false;
                }
    return true;
}

static bool cueUsesAgree(const QList<Production> &ps, quint32 rid, const Cue **first)
{
    *first = nullptr;
    QString sig;
    for (const Production &p : ps)
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
            {
                if (c.reusable != rid)
                    continue;
                if (*first == nullptr)
                {
                    *first = &c;
                    sig = cueFadeSig(c);
                }
                else if (cueFadeSig(c) != sig)
                    return false;
            }
    return true;
}

/****************************************************************************
 * Lookups
 ****************************************************************************/

const ReusableLayer *ShowTreeController::reusableLayer(quint32 id) const
{
    for (const ReusableLayer &r : m_reusableLayers)
        if (r.id == id)
            return &r;
    return nullptr;
}

const ReusableCue *ShowTreeController::reusableCue(quint32 id) const
{
    for (const ReusableCue &r : m_reusableCues)
        if (r.id == id)
            return &r;
    return nullptr;
}

QString ShowTreeController::reusableName(quint32 id) const
{
    if (const ReusableLayer *r = reusableLayer(id))
        return r->name;
    if (const ReusableCue *r = reusableCue(id))
        return r->name;
    return QString();
}

QList<ShowTreeController::ReusableUse> ShowTreeController::reusableUses(quint32 reusableId) const
{
    QList<ReusableUse> out;
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
            for (int i = 0; i < l.cues.count(); ++i)
            {
                const Cue &c = l.cues.at(i);
                if (c.reusable == reusableId)
                {
                    ReusableUse u;
                    u.list = l.id;
                    u.cue = c.id;
                    u.label = QStringLiteral("%1 %2").arg(l.name, cueLabel(l, i));
                    out << u;
                }
                for (const Layer &layer : c.layers)
                    if (layer.reusable == reusableId)
                    {
                        ReusableUse u;
                        u.list = l.id;
                        u.cue = c.id;
                        u.layer = layer.id;
                        u.label = QStringLiteral("%1 %2").arg(l.name, cueLabel(l, i));
                        out << u;
                    }
            }
    return out;
}

/****************************************************************************
 * Keeping the uses the same
 ****************************************************************************/

void ShowTreeController::syncReusables(const QList<Production> &before, QList<Production> &after)
{
    if (m_reusableLayers.isEmpty() && m_reusableCues.isEmpty())
        return;

    // What each use was before the edit (with its effect fades, and
    // without: for a reusable whose uses keep their own).
    QHash<QString, QString> wasLayer, wasLayerNoFades;
    QHash<quint32, QString> wasCue, wasCueNoFades;
    for (const Production &p : before)
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
            {
                if (c.reusable != invalidId())
                {
                    const QString rid = QString::number(c.reusable) + QLatin1Char('|');
                    wasCue.insert(c.id, rid + cueContent(c));
                    wasCueNoFades.insert(c.id, rid + cueContent(c, false));
                }
                for (const Layer &layer : c.layers)
                    if (layer.reusable != invalidId())
                    {
                        const QString key = useKey(c.id, layer.id, layer.reusable);
                        wasLayer.insert(key, layerContent(layer));
                        wasLayerNoFades.insert(key, layerContent(layer, false));
                    }
            }

    auto syncLayers = [&](bool adopt) {
        for (ReusableLayer &r : m_reusableLayers)
        {
            // Fades shared (the uses agreed before the edit): they are the
            // reusable's. Not (a show from before they were): each use
            // keeps its own, and only the rest is made the same.
            const Layer *firstUse = nullptr;
            const bool fades = layerUsesAgree(before, r.id, &firstUse);
            // Once, before the edit is taken: the pass after the cues' must
            // not put the fades from before the edit back.
            if (adopt && fades && firstUse != nullptr)
                keepFades(r.looks, firstUse->looks);
            const QHash<QString, QString> &was = fades ? wasLayer : wasLayerNoFades;
            Layer def;
            def.name = r.name;
            def.target = r.target;
            def.looks = r.looks;
            // The first use the edit changed (in tree order) is the new
            // content; a name taken away keeps the reusable's.
            const Layer *changed = nullptr;
            for (const Production &p : after)
                for (const CueList &l : p.lists)
                    for (const Cue &c : l.cues)
                        for (const Layer &layer : c.layers)
                        {
                            if (!adopt || changed != nullptr || layer.reusable != r.id)
                                continue;
                            const QString key = useKey(c.id, layer.id, r.id);
                            if (was.contains(key) && was.value(key) != layerContent(layer, fades)
                                && layerContent(layer, fades) != layerContent(def, fades))
                                changed = &layer;
                        }
            if (changed != nullptr)
            {
                if (!changed->name.trimmed().isEmpty())
                    r.name = changed->name;
                r.target = changed->target;
                r.looks = changed->looks;
                def.name = r.name;
                def.target = r.target;
                def.looks = r.looks;
            }
            const QString content = layerContent(def, fades);
            for (Production &p : after)
                for (CueList &l : p.lists)
                    for (Cue &c : l.cues)
                        for (Layer &layer : c.layers)
                            if (layer.reusable == r.id && layerContent(layer, fades) != content)
                            {
                                const QList<Look> own = layer.looks;
                                layer.name = r.name;
                                layer.target = r.target;
                                layer.looks = r.looks;
                                if (!fades)
                                    keepFades(layer.looks, own);
                            }
            // A reusable cue's layers may use it too.
            for (ReusableCue &rc : m_reusableCues)
                for (Layer &layer : rc.layers)
                    if (layer.reusable == r.id)
                    {
                        const QList<Look> own = layer.looks;
                        layer.name = r.name;
                        layer.target = r.target;
                        layer.looks = r.looks;
                        if (!fades)
                            keepFades(layer.looks, own);
                    }
        }
    };

    syncLayers(true);

    for (ReusableCue &r : m_reusableCues)
    {
        // As for a layer: fades shared only while the uses agree.
        const Cue *firstUse = nullptr;
        const bool fades = cueUsesAgree(before, r.id, &firstUse);
        if (fades && firstUse != nullptr)
            keepCueFades(r.looks, r.layers, firstUse->looks, firstUse->layers);
        const QHash<quint32, QString> &was = fades ? wasCue : wasCueNoFades;
        const Cue *changed = nullptr;
        for (const Production &p : after)
            for (const CueList &l : p.lists)
                for (const Cue &c : l.cues)
                {
                    if (changed != nullptr || c.reusable != r.id || !was.contains(c.id))
                        continue;
                    const QString now = QString::number(c.reusable) + QLatin1Char('|') + cueContent(c, fades);
                    if (was.value(c.id) != now && cueContent(c, fades) != cueContent(asCue(r), fades))
                        changed = &c;
                }
        if (changed != nullptr)
        {
            if (!changed->name.trimmed().isEmpty())
                r.name = changed->name;
            r.mode = changed->mode;
            r.mixOverlap = changed->mixOverlap;
            r.looks = changed->looks;
            r.layers = renumbered(changed->layers, r.layers, [this] { return newId(); }, false);
            for (Layer &layer : r.layers)
            {
                layer.continues = Target();
                layer.continuesAlso.clear();
            }
        }
        const Cue def = asCue(r);
        const QString content = cueContent(def, fades);
        for (Production &p : after)
            for (CueList &l : p.lists)
                for (Cue &c : l.cues)
                    if (c.reusable == r.id && cueContent(c, fades) != content)
                    {
                        const QList<Look> ownLooks = c.looks;
                        const QList<Layer> ownLayers = c.layers;
                        c.name = r.name;
                        c.mode = r.mode;
                        c.mixOverlap = r.mixOverlap;
                        c.looks = r.looks;
                        c.layers = renumbered(r.layers, c.layers, [this] { return newId(); }, true);
                        if (!fades)
                            keepCueFades(c.looks, c.layers, ownLooks, ownLayers);
                    }
    }

    // A reusable cue's content may hold a reusable layer: the same again.
    syncLayers(false);
}

/****************************************************************************
 * Make reusable, uses, Unlink here
 ****************************************************************************/

quint32 ShowTreeController::makeLayerReusable(quint32 cueId, quint32 layerId, const QString &name, QString *why)
{
    auto no = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return invalidId();
    };
    const Cue *c = cue(cueId);
    const Layer *l = c == nullptr ? nullptr : c->layer(layerId);
    if (l == nullptr)
        return no(tr("No such layer."));
    if (l->reusable != invalidId())
        return no(tr("%1 is reusable already.").arg(reusableName(l->reusable)));
    if (l->parent != invalidId())
        return no(tr("A child layer is part of its parent: make the parent reusable."));
    if (c->reusable != invalidId())
        return no(tr("This cue is a use of the reusable cue %1: its layers are the reusable's.")
                  .arg(reusableName(c->reusable)));
    QString n = name.trimmed();
    if (n.isEmpty())
        n = l->name.isEmpty() ? targetLabel(l->target) : l->name;
    const quint32 id = newId();
    const bool ok = edit(tr("Make %1 reusable").arg(n), [&](QList<Production> &ps) {
        Cue *cc = findCueIn(ps, cueId);
        Layer *layer = cc == nullptr ? nullptr : cc->layer(layerId);
        if (layer == nullptr)
            return false;
        layer->name = n;
        layer->reusable = id;
        ReusableLayer r;
        r.id = id;
        r.name = n;
        r.target = layer->target;
        r.looks = layer->looks;
        m_reusableLayers << r;
        return true;
    });
    return ok ? id : invalidId();
}

quint32 ShowTreeController::makeCueReusable(quint32 cueId, const QString &name, QString *why)
{
    auto no = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return invalidId();
    };
    const CueList *list = listOfCue(cueId);
    const Cue *c = cue(cueId);
    if (c == nullptr)
        return no(tr("No such cue."));
    if (c->reusable != invalidId())
        return no(tr("%1 is reusable already.").arg(reusableName(c->reusable)));
    QString n = name.trimmed();
    if (n.isEmpty())
        n = c->name.isEmpty() ? cueLabel(*list, list->indexOf(cueId)) : c->name;
    const quint32 id = newId();
    const bool ok = edit(tr("Make cue %1 reusable").arg(n), [&](QList<Production> &ps) {
        Cue *cc = findCueIn(ps, cueId);
        if (cc == nullptr)
            return false;
        cc->name = n;
        cc->reusable = id;
        ReusableCue r;
        r.id = id;
        r.name = n;
        r.mode = cc->mode;
        r.mixOverlap = cc->mixOverlap;
        r.looks = cc->looks;
        r.layers = renumbered(cc->layers, QList<Layer>(), [this] { return newId(); }, false);
        for (Layer &layer : r.layers)
        {
            layer.continues = Target();
            layer.continuesAlso.clear();
        }
        r.note = cc->note;
        r.fadeIn = cc->fadeIn;
        r.fadeOut = cc->fadeOut;
        r.fadeShape = cc->fadeShape;
        r.hold = cc->hold;
        m_reusableCues << r;
        return true;
    });
    return ok ? id : invalidId();
}

quint32 ShowTreeController::addReusableCue(const ReusableCue &def)
{
    if (def.name.trimmed().isEmpty())
        return invalidId();
    ReusableCue r = def;
    r.id = newId();
    r.name = def.name.trimmed();
    r.layers = renumbered(def.layers, QList<Layer>(), [this] { return newId(); }, false);
    const bool ok = edit(tr("New reusable cue %1").arg(r.name), [&](QList<Production> &) {
        m_reusableCues << r;
        return true;
    });
    return ok ? r.id : invalidId();
}

quint32 ShowTreeController::insertReusableLayer(quint32 cueId, quint32 reusableId)
{
    const ReusableLayer *r = reusableLayer(reusableId);
    const Cue *c = cue(cueId);
    if (r == nullptr || c == nullptr)
        return invalidId();
    const ReusableLayer def = *r;
    const quint32 id = newId();
    const bool ok = edit(tr("Use %1").arg(def.name), [&](QList<Production> &ps) {
        Cue *cc = findCueIn(ps, cueId);
        if (cc == nullptr)
            return false;
        Layer l;
        l.id = id;
        l.name = def.name;
        l.target = def.target;
        l.looks = def.looks;
        l.reusable = def.id;
        cc->layers << l;
        return true;
    });
    return ok ? id : invalidId();
}

quint32 ShowTreeController::insertReusableCue(quint32 listId, int afterIndex, quint32 reusableId)
{
    const ReusableCue *r = reusableCue(reusableId);
    const CueList *list = cueList(listId);
    if (r == nullptr || list == nullptr)
        return invalidId();
    const ReusableCue def = *r;
    const quint32 id = newId();
    const bool ok = edit(tr("Use cue %1").arg(def.name), [&](QList<Production> &ps) {
        CueList *l = nullptr;
        for (Production &p : ps)
            if (CueList *have = p.list(listId))
                l = have;
        if (l == nullptr)
            return false;
        Cue c;
        c.id = id;
        c.name = def.name;
        c.number = numberForInsert(*l, afterIndex, takenNumbers(ps, *l));
        c.note = def.note;
        c.fadeIn = def.fadeIn;
        c.fadeOut = def.fadeOut;
        c.fadeShape = def.fadeShape;
        c.hold = def.hold;
        c.mode = def.mode;
        c.mixOverlap = def.mixOverlap;
        c.looks = def.looks;
        c.layers = renumbered(def.layers, QList<Layer>(), [this] { return newId(); }, true);
        c.reusable = def.id;
        l->cues.insert(qBound(0, afterIndex + 1, int(l->cues.count())), c);
        return true;
    });
    return ok ? id : invalidId();
}

bool ShowTreeController::unlinkLayer(quint32 cueId, quint32 layerId)
{
    const Cue *c = cue(cueId);
    const Layer *l = c == nullptr ? nullptr : c->layer(layerId);
    if (l == nullptr || l->reusable == invalidId())
        return false;
    return edit(tr("Unlink %1 here").arg(reusableName(l->reusable)), [&](QList<Production> &ps) {
        Cue *cc = findCueIn(ps, cueId);
        Layer *layer = cc == nullptr ? nullptr : cc->layer(layerId);
        if (layer == nullptr || layer->reusable == invalidId())
            return false;
        layer->unlinkedFrom = reusableName(layer->reusable);
        layer->reusable = invalidId();
        return true;
    });
}

bool ShowTreeController::unlinkCue(quint32 cueId)
{
    const Cue *c = cue(cueId);
    if (c == nullptr || c->reusable == invalidId())
        return false;
    return edit(tr("Unlink cue %1 here").arg(reusableName(c->reusable)), [&](QList<Production> &ps) {
        Cue *cc = findCueIn(ps, cueId);
        if (cc == nullptr || cc->reusable == invalidId())
            return false;
        cc->unlinkedFrom = reusableName(cc->reusable);
        cc->reusable = invalidId();
        return true;
    });
}

bool ShowTreeController::renameReusable(quint32 reusableId, const QString &name)
{
    const QString n = name.trimmed();
    if (n.isEmpty() || reusableName(reusableId).isEmpty() || reusableName(reusableId) == n)
        return false;
    return edit(tr("Rename %1").arg(reusableName(reusableId)), [&](QList<Production> &) {
        // The uses take it from the reusable (syncReusables).
        for (ReusableLayer &r : m_reusableLayers)
            if (r.id == reusableId)
                r.name = n;
        for (ReusableCue &r : m_reusableCues)
            if (r.id == reusableId)
                r.name = n;
        return true;
    });
}

bool ShowTreeController::reusableFadesShared(quint32 reusableId) const
{
    const Layer *firstLayer = nullptr;
    const Cue *firstCue = nullptr;
    if (reusableLayer(reusableId) != nullptr)
        return layerUsesAgree(m_productions, reusableId, &firstLayer);
    if (reusableCue(reusableId) != nullptr)
        return cueUsesAgree(m_productions, reusableId, &firstCue);
    return true;
}

bool ShowTreeController::shareReusableFades(quint32 reusableId)
{
    if (reusableFadesShared(reusableId))
        return false;
    const QString name = reusableName(reusableId);
    return edit(tr("Share the fades of %1").arg(name), [&](QList<Production> &work) {
        // Every use (and the reusable) takes the first use's, tree order.
        const Layer *firstLayer = nullptr;
        const Cue *firstCue = nullptr;
        if (reusableLayer(reusableId) != nullptr)
        {
            layerUsesAgree(work, reusableId, &firstLayer);
            if (firstLayer == nullptr)
                return false;
            const QList<Look> from = firstLayer->looks;
            for (ReusableLayer &r : m_reusableLayers)
                if (r.id == reusableId)
                    keepFades(r.looks, from);
            for (Production &p : work)
                for (CueList &l : p.lists)
                    for (Cue &c : l.cues)
                        for (Layer &layer : c.layers)
                            if (layer.reusable == reusableId)
                                keepFades(layer.looks, from);
            for (ReusableCue &rc : m_reusableCues)
                for (Layer &layer : rc.layers)
                    if (layer.reusable == reusableId)
                        keepFades(layer.looks, from);
            return true;
        }
        cueUsesAgree(work, reusableId, &firstCue);
        if (firstCue == nullptr)
            return false;
        const QList<Look> looks = firstCue->looks;
        const QList<Layer> layers = firstCue->layers;
        for (ReusableCue &r : m_reusableCues)
            if (r.id == reusableId)
                keepCueFades(r.looks, r.layers, looks, layers);
        for (Production &p : work)
            for (CueList &l : p.lists)
                for (Cue &c : l.cues)
                    if (c.reusable == reusableId)
                        keepCueFades(c.looks, c.layers, looks, layers);
        return true;
    });
}

bool ShowTreeController::removeReusable(quint32 reusableId, bool unlinkUses, QString *why)
{
    const QString name = reusableName(reusableId);
    if (name.isEmpty())
        return false;
    const QList<ReusableUse> uses = reusableUses(reusableId);
    // A reusable cue holding it counts as a use too.
    QStringList inCues;
    for (const ReusableCue &rc : m_reusableCues)
        for (const Layer &l : rc.layers)
            if (l.reusable == reusableId && !inCues.contains(rc.name))
                inCues << rc.name;
    if ((!uses.isEmpty() || !inCues.isEmpty()) && !unlinkUses)
    {
        if (why != nullptr)
        {
            QStringList where;
            for (const ReusableUse &u : uses)
                where << u.label;
            for (const QString &rc : inCues)
                where << tr("reusable cue %1").arg(rc);
            *why = tr("%1 is used in %2: %3.").arg(name).arg(where.count())
                   .arg(where.mid(0, 6).join(QStringLiteral(", ")) + (where.count() > 6 ? QStringLiteral(", …") : QString()));
        }
        return false;
    }
    return edit(tr("Delete %1").arg(name), [&](QList<Production> &ps) {
        for (Production &p : ps)
            for (CueList &l : p.lists)
                for (Cue &c : l.cues)
                {
                    if (c.reusable == reusableId)
                    {
                        c.unlinkedFrom = name;
                        c.reusable = invalidId();
                    }
                    for (Layer &layer : c.layers)
                        if (layer.reusable == reusableId)
                        {
                            layer.unlinkedFrom = name;
                            layer.reusable = invalidId();
                        }
                }
        for (ReusableCue &rc : m_reusableCues)
            for (Layer &layer : rc.layers)
                if (layer.reusable == reusableId)
                    layer.reusable = invalidId();
        for (int i = m_reusableLayers.count() - 1; i >= 0; --i)
            if (m_reusableLayers.at(i).id == reusableId)
                m_reusableLayers.removeAt(i);
        for (int i = m_reusableCues.count() - 1; i >= 0; --i)
            if (m_reusableCues.at(i).id == reusableId)
                m_reusableCues.removeAt(i);
        return true;
    });
}

/****************************************************************************
 * Detach a cue list to a plain chaser
 ****************************************************************************/

bool ShowTreeController::usedOutsideTree(quint32 id)
{
    const QList<quint32> usage = m_doc->getUsage(id);
    for (int i = 0; i + 1 < usage.count(); i += 2)
        if (!isGenerated(usage.at(i)))
            return true;
    return false;
}

void ShowTreeController::handOver(quint32 id)
{
    handOverOnly(id);
    releaseOneOffs(QList<quint32>{ id }, m_productions);
}

void ShowTreeController::handOverOnly(quint32 id)
{
    Function *f = m_doc->function(id);
    m_generatedScenes.remove(id);
    m_generatedCollections.remove(id);
    m_generatedChasers.remove(id);
    m_generatedLabels.remove(id);
    m_detachedLists.insert(id);
    if (f != nullptr && f->type() != Function::ChaserType)
        f->setVisible(true);
    // The show's own chaser from here on: it ends as any does.
    if (Chaser *chaser = qobject_cast<Chaser *>(f))
        chaser->setHoldsAtEnd(false);
}

void ShowTreeController::releaseOneOffs(const QList<quint32> &ids, const QList<Production> &after)
{
    // What the tree still plays once they have gone: its looks (as @a after
    // has them) and the scenes it still generates.
    QSet<quint32> treeUses;
    auto addLooks = [&treeUses](const QList<Look> &looks) {
        for (const Look &l : looks)
        {
            for (quint32 pid : l.palettes)
                treeUses.insert(pid);
            for (quint32 pid : l.own)
                treeUses.insert(pid);
        }
    };
    for (const Production &p : after)
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
            {
                addLooks(c.looks);
                for (const Layer &layer : c.layers)
                    addLooks(layer.looks);
            }
    for (const ReusableLayer &r : m_reusableLayers)
        addLooks(r.looks);
    for (const ReusableCue &r : m_reusableCues)
    {
        addLooks(r.looks);
        for (const Layer &layer : r.layers)
            addLooks(layer.looks);
    }
    for (quint32 sid : m_generatedScenes)
        if (const Scene *s = qobject_cast<const Scene *>(m_doc->function(sid)))
            for (quint32 pid : s->palettes())
                treeUses.insert(pid);

    // One-off values they play are the show's palettes now, under their
    // names: the very ones when the tree no longer plays them, else copies
    // (UX-69), so editing the detached cue's look leaves the tree's alone.
    // Scenes handed over together share a copy, as they shared the one-off.
    QHash<quint32, quint32> made;
    for (quint32 id : ids)
    {
        Scene *s = qobject_cast<Scene *>(m_doc->function(id));
        if (s == nullptr)
            continue;
        QHash<quint32, quint32> remap;
        for (quint32 pid : s->palettes())
        {
            if (!m_inlinePalettes.contains(pid))
                continue;
            if (treeUses.contains(pid))
            {
                const quint32 copy = cloneOneOff(pid, made);
                if (copy != pid)
                    remap.insert(pid, copy);
            }
        }
        s->remapPalettes(remap);
        for (quint32 pid : s->palettes())
            if (m_inlinePalettes.remove(pid))
                m_madeReusable.insert(pid);
    }
    // An effect copied with its bound one-offs: those are the show's too.
    for (quint32 copy : made)
        if (m_inlinePalettes.remove(copy))
            m_madeReusable.insert(copy);
}

void ShowTreeController::copySharedScenes(quint32 collectionId, QList<quint32> *made)
{
    Collection *coll = qobject_cast<Collection *>(m_doc->function(collectionId));
    if (coll == nullptr)
        return;
    QList<quint32> fids = coll->functions();
    bool changed = false;
    for (int k = 0; k < fids.count(); ++k)
    {
        Function *f = m_doc->function(fids.at(k));
        // Still the tree's: another list plays it (else it went with this one).
        if (f == nullptr || !m_generatedScenes.contains(fids.at(k)))
            continue;
        Function *copy = f->createCopy(m_doc, true);
        if (copy == nullptr)
            continue;
        copy->setName(f->name());
        copy->setPath(f->path(true));
        fids[k] = copy->id();
        changed = true;
        if (made != nullptr)
            *made << copy->id();
    }
    if (!changed)
        return;
    for (quint32 fid : coll->functions())
        coll->removeFunction(fid);
    for (quint32 fid : fids)
        coll->addFunction(fid);
}

void ShowTreeController::applyDetachedLists()
{
    if (!m_snapshotHasDetachedLists)
        return;
    QList<quint32> ids = m_detachedLists.values();
    std::sort(ids.begin(), ids.end());
    for (quint32 id : ids)
    {
        if (m_snapshotDetachedLists.contains(id))
            continue;
        // Undo past the detach: the tree's again, as it was.
        m_detachedLists.remove(id);
        Function *f = m_doc->function(id);
        if (f == nullptr)
            continue;
        if (f->type() == Function::ChaserType)
            m_generatedChasers.insert(id);
        else if (f->type() == Function::CollectionType)
            m_generatedCollections.insert(id);
        else if (f->type() == Function::SceneType)
            m_generatedScenes.insert(id);
        if (f->type() != Function::ChaserType)
            f->setVisible(false);
    }
    QList<quint32> again = m_snapshotDetachedLists.values();
    std::sort(again.begin(), again.end());
    QList<quint32> collections;
    QList<quint32> handed;
    for (quint32 id : again)
        if (!m_detachedLists.contains(id) && m_doc->function(id) != nullptr)
        {
            handOverOnly(id);
            handed << id;
            if (m_doc->function(id)->type() == Function::CollectionType)
                collections << id;
        }
    // Redo: what another list plays is copied again (the copies an undo
    // took back were swept as unused).
    for (quint32 id : collections)
    {
        QList<quint32> made;
        copySharedScenes(id, &made);
        for (quint32 c : made)
        {
            handOverOnly(c);
            handed << c;
        }
    }
    releaseOneOffs(handed, m_productions);
}

quint32 ShowTreeController::detachList(quint32 listId)
{
    const CueList *list = cueList(listId);
    if (list == nullptr || list->looks || list->isSubCues() || subCueListsOf(listId) > 0
        || !m_generatedChasers.contains(list->chaser) || m_doc->function(list->chaser) == nullptr)
        return Function::invalidId();
    const quint32 chaserId = list->chaser;

    // What goes with it: the chaser, its cues' collections, and the scenes
    // only this list plays.
    QSet<quint32> otherScenes;
    for (const Production &p : m_productions)
        for (const CueList &l : p.lists)
        {
            if (l.id == listId)
                continue;
            for (const Cue &c : l.cues)
                if (const Collection *coll = qobject_cast<const Collection *>(m_doc->function(c.collection)))
                    for (quint32 fid : coll->functions())
                        otherScenes.insert(fid);
        }
    QList<quint32> going { chaserId };
    for (const Cue &c : list->cues)
    {
        const Collection *coll = qobject_cast<const Collection *>(m_doc->function(c.collection));
        if (coll == nullptr || !m_generatedCollections.contains(c.collection))
            continue;
        going << c.collection;
        for (quint32 fid : coll->functions())
            if (m_generatedScenes.contains(fid) && !otherScenes.contains(fid) && !going.contains(fid))
                going << fid;
    }
    const QString name = list->name;

    const bool ok = edit(tr("Detach %1 to a plain chaser").arg(name), [&](QList<Production> &ps) {
        for (Production &p : ps)
            for (int i = 0; i < p.lists.count(); ++i)
                if (p.lists.at(i).id == listId)
                {
                    // Handed over before the bake below would find them unused.
                    for (quint32 id : going)
                        handOverOnly(id);
                    // A scene another list still plays: copied (open 19),
                    // so the chaser is all its own from the start.
                    QList<quint32> made;
                    for (quint32 id : going)
                        if (m_doc->function(id) != nullptr
                            && m_doc->function(id)->type() == Function::CollectionType)
                            copySharedScenes(id, &made);
                    for (quint32 id : made)
                        handOverOnly(id);
                    p.lists.removeAt(i);
                    // Their one-offs: the chaser's own, copied where the
                    // rest of the tree still plays them (UX-69).
                    releaseOneOffs(going + made, ps);
                    return true;
                }
        return false;
    });
    return ok ? chaserId : Function::invalidId();
}
