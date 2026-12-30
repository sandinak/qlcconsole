/*
  Q Light Controller Plus
  fixturegroupusage.cpp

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

#include <QSet>
#include <algorithm>

#include "fixturegroupusage.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "focuscalls.h"
#include "groupmasters.h"
#include "controlmap.h"
#include "monitorproperties.h"
#include "fixturegroup.h"
#include "rgbmatrix.h"
#include "stagetarget.h"
#include "scenery.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

FixtureGroupUsage::FixtureGroupUsage(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    auto stale = [this]() { invalidate(); };
    // modified() covers every edit that marks the show changed; the rest
    // are the ones that can change a reference without it (a load, an undo).
    connect(doc, &Doc::modified, this, stale);
    connect(doc, &Doc::functionAdded, this, stale);
    connect(doc, &Doc::functionRemoved, this, stale);
    connect(doc, &Doc::functionChanged, this, stale);
    connect(doc, &Doc::fixtureGroupAdded, this, stale);
    connect(doc, &Doc::fixtureGroupRemoved, this, stale);
    connect(doc, &Doc::fixtureGroupChanged, this, stale);
    if (ShowTreeController *st = doc->showTree())
        connect(st, &ShowTreeController::changed, this, stale);
    if (ControlMap *cm = doc->controlMap())
        connect(cm, &ControlMap::bindingsChanged, this, stale);
    if (ProgrammerController *pc = doc->programmer())
        if (FocusCalls *fc = pc->focusCalls())
            connect(fc, &FocusCalls::changed, this, stale);
    if (GroupMasters *gm = doc->groupMasters())
        connect(gm, &GroupMasters::changed, this, stale);
}

QList<FixtureGroupUsage::Use> FixtureGroupUsage::cues(const QList<quint32> &groupIds) const
{
    QList<quint32> all = groupIds;
    for (int i = 0; i < all.count(); ++i)
        for (const FixtureGroup *g : m_doc->fixtureGroups())
            if (g->follows().contains(all.at(i)) && !all.contains(g->id()))
                all << g->id();
    QList<Use> out;
    QSet<quint32> seen;
    for (quint32 gid : std::as_const(all))
        for (const Use &u : uses(gid))
        {
            if (u.kind != CueUse || seen.contains(u.id))
                continue;
            seen.insert(u.id);
            Use cue = u;
            if (!u.plain.isEmpty())
                cue.name = u.plain;
            out << cue;
        }
    return out;
}

QString FixtureGroupUsage::kindName(Kind kind)
{
    switch (kind)
    {
        case SceneUse: return tr("Scenes");
        case EffectUse: return tr("Effects");
        case CueUse: return tr("Show Tree cues");
        case LookUse: return tr("Looks");
        case SetUse: return tr("Old sets");
        case MasterUse: return tr("Group master");
        case SurfaceUse: return tr("Control surface");
        case VirtualConsoleUse: return tr("Virtual Console");
        case FocusUse: return tr("Focus calls");
        case ParentUse: return tr("In groups");
        case StageUse: return tr("Stage Groups");
        case KindCount: break;
    }
    return QString();
}

void FixtureGroupUsage::invalidate()
{
    if (m_dirty)
        return;
    m_dirty = true;
    emit changed();
}

void FixtureGroupUsage::addSource(QObject *owner, const Source &fn)
{
    m_sources.append({ QPointer<QObject>(owner), fn });
    invalidate();
}

int FixtureGroupUsage::count(quint32 groupId) const
{
    if (m_dirty)
        rebuild();
    return m_uses.value(groupId).size();
}

QList<FixtureGroupUsage::Use> FixtureGroupUsage::uses(quint32 groupId) const
{
    if (m_dirty)
        rebuild();
    return m_uses.value(groupId);
}

bool FixtureGroupUsage::isNamed(quint32 groupId) const
{
    if (m_dirty)
        rebuild();
    return m_named.contains(groupId);
}

QList<FixtureGroupUsage::Use> FixtureGroupUsage::fixtureCues(const QList<quint32> &fixtureIds) const
{
    if (m_dirty)
        rebuild();
    QList<Use> out;
    QSet<quint32> seen;
    for (quint32 fid : fixtureIds)
        for (const Use &u : m_fixtureCues.value(fid))
            if (!seen.contains(u.id))
            {
                seen.insert(u.id);
                out << u;
            }
    QList<quint32> groups;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
    {
        const QList<quint32> lights = g->fixtureList();
        if (std::any_of(fixtureIds.begin(), fixtureIds.end(), [&](quint32 fid) { return lights.contains(fid); }))
            groups << g->id();
    }
    for (const Use &u : cues(groups))
        if (!seen.contains(u.id))
        {
            seen.insert(u.id);
            out << u;
        }
    return out;
}

QSet<quint32> FixtureGroupUsage::namedFixtures() const
{
    if (m_dirty)
        rebuild();
    return m_namedFixtures;
}

void FixtureGroupUsage::rebuild() const
{
    m_uses.clear();
    m_named.clear();
    m_fixtureCues.clear();
    m_namedFixtures.clear();
    ++m_builds;
    QList<QPair<quint32, Use>> all;
    auto add = [&all](quint32 group, Kind kind, quint32 id, const QString &name, quint32 list = 0xFFFFFFFF,
                      const QString &plain = QString()) {
        Use u;
        u.kind = kind;
        u.id = id;
        u.list = list;
        u.name = name;
        u.plain = plain;
        all.append({ group, u });
    };
    const quint32 none = FixtureGroup::invalidId();

    // Scenes and RGB Matrices: a group once per function, hidden ones (the
    // Show Tree's layer scenes) left to their layer.
    for (Function *f : m_doc->functions())
    {
        if (f == nullptr)
            continue;
        if (const Scene *s = qobject_cast<Scene *>(f))
            for (quint32 fid : s->fixtures())
                m_namedFixtures.insert(fid);
        if (!f->isVisible())
        {
            if (const Scene *s = qobject_cast<Scene *>(f))
                for (quint32 g : s->fixtureGroups())
                    m_named.insert(g);
            else if (const RGBMatrix *m = qobject_cast<RGBMatrix *>(f))
                m_named.insert(m->fixtureGroup());
            continue;
        }
        if (const Scene *s = qobject_cast<Scene *>(f))
        {
            QSet<quint32> seen;
            for (quint32 g : s->fixtureGroups())
                seen.insert(g);
            if (s->lookScope() == Scene::ScopeGroup && s->lookScopeGroupId() != none)
                seen.insert(s->lookScopeGroupId());
            for (quint32 g : seen)
                add(g, SceneUse, s->id(), s->name());
        }
        else if (const RGBMatrix *m = qobject_cast<RGBMatrix *>(f))
        {
            if (m->fixtureGroup() != none)
                add(m->fixtureGroup(), EffectUse, m->id(), m->name());
        }
    }

    // The Show Tree: a layer on the group, directly or through a set.
    if (const ShowTreeController *st = m_doc->showTree())
    {
        QHash<quint32, const ShowTree::GroupSet *> sets;
        for (const ShowTree::GroupSet &set : st->groupSets())
        {
            sets.insert(set.id, &set);
            for (quint32 g : set.groups)
                add(g, SetUse, set.id, set.name);
            for (quint32 fid : set.fixtures)
                m_namedFixtures.insert(fid);
        }
        auto nameTarget = [this](const ShowTree::Target &t) {
            for (quint32 g : t.groups)
                m_named.insert(g);
            for (quint32 fid : t.fixtures)
                m_namedFixtures.insert(fid);
        };
        for (const ShowTree::ReusableLayer &r : st->reusableLayers())
            nameTarget(r.target);
        for (const ShowTree::ReusableCue &r : st->reusableCues())
            for (const ShowTree::Layer &layer : r.layers)
                nameTarget(layer.target);
        for (const ShowTree::Production &p : st->productions())
            for (const ShowTree::CueList &list : p.lists)
                for (int ci = 0; ci < list.cues.size(); ++ci)
                {
                    const ShowTree::Cue &cue = list.cues.at(ci);
                    QString label;
                    if (list.looks)
                        label = cue.name.isEmpty() ? tr("Look %1").arg(ci + 1) : cue.name;
                    else
                    {
                        // A sub-cue: in its cue's list, by its whole number.
                        const QString number = st->cueNumber(list, ci);
                        const ShowTree::CueList *up = list.isSubCues() ? st->listOfCue(list.subOf) : nullptr;
                        const QString in = up == nullptr ? list.name : up->name;
                        label = cue.name.isEmpty() ? tr("%1 · %2").arg(in, number)
                                                   : tr("%1 · %2 %3").arg(in, number, cue.name);
                    }
                    QHash<quint32, QString> byLayer;    // group -> layers it is on in this cue
                    QSet<quint32> picked;               // fixtures a layer is on by themselves
                    for (const ShowTree::Layer &layer : cue.layers)
                    {
                        for (quint32 fid : layer.target.fixtures)
                            picked.insert(fid);
                        for (quint32 sid : layer.target.sets)
                            if (const ShowTree::GroupSet *set = sets.value(sid))
                                for (quint32 fid : set->fixtures)
                                    picked.insert(fid);
                        QSet<quint32> mine(layer.target.groups.begin(), layer.target.groups.end());
                        for (quint32 sid : layer.target.sets)
                            if (const ShowTree::GroupSet *set = sets.value(sid))
                                for (quint32 g : set->groups)
                                    mine.insert(g);
                        for (quint32 g : mine)
                            byLayer[g] += (byLayer.contains(g) ? QStringLiteral(", ") : QString())
                                          + (layer.name.isEmpty() ? tr("layer %1").arg(layer.id) : layer.name);
                    }
                    for (quint32 fid : std::as_const(picked))
                    {
                        Use u;
                        u.kind = list.looks ? LookUse : CueUse;
                        u.id = cue.id;
                        u.list = list.id;
                        u.name = u.plain = label;
                        m_namedFixtures.insert(fid);
                        if (u.kind == CueUse)
                            m_fixtureCues[fid].append(u);
                    }
                    for (auto it = byLayer.constBegin(); it != byLayer.constEnd(); ++it)
                        add(it.key(), list.looks ? LookUse : CueUse, cue.id,
                            tr("%1 (%2)").arg(label, it.value()), list.id, label);
                }
    }

    // Masters, surfaces, focus calls.
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->hasMaster())
            add(g->id(), MasterUse, g->id(), tr("Master at %1").arg(g->masterLevel()));
    if (const ControlMap *cm = m_doc->controlMap())
        for (const ControlMap::Binding &b : cm->bindings())
            if (b.target.type == ControlMap::GroupLevelTarget || b.target.type == ControlMap::FlashGroupTarget)
                add(b.target.id, SurfaceUse, b.target.id,
                    tr("%1, universe %2 control %3")
                        .arg(b.target.type == ControlMap::GroupLevelTarget ? tr("Fader") : tr("Flash"))
                        .arg(b.universe + 1).arg(b.channel + 1));
    if (ProgrammerController *pc = m_doc->programmer())
        if (const FocusCalls *fc = pc->focusCalls())
        {
            const QList<FocusCall> calls = fc->calls();
            for (int i = 0; i < calls.size(); ++i)
            {
                const QString name = calls.at(i).name.isEmpty() ? tr("Call %1").arg(i + 1) : calls.at(i).name;
                for (quint32 g : QSet<quint32>(calls.at(i).groups.begin(), calls.at(i).groups.end()))
                    add(g, FocusUse, quint32(i), name);
                for (quint32 fid : calls.at(i).fixtures)
                    m_namedFixtures.insert(fid);
            }
        }

    // A group holding another as a sub-group (its heads are tagged with it).
    for (const FixtureGroup *parent : m_doc->fixtureGroups())
    {
        QSet<quint32> tags;
        const QMap<QLCPoint, quint32> map = parent->headSubGroupMap();
        for (auto it = map.constBegin(); it != map.constEnd(); ++it)
            if (it.value() != 0)
                tags.insert(it.value());
        for (quint32 tag : tags)
            if (tag >= 1 && tag - 1 != parent->id())
                add(tag - 1, ParentUse, parent->id(), parent->name());
    }

    // Stage Groups bound to a group.
    if (MonitorProperties *mp = m_doc->monitorProperties())
        for (const MonitorProperties::MonitorGroup &mg : mp->groups())
            if (mg.boundFxGroup != 0)
                add(mg.boundFxGroup, StageUse, mg.id, mg.name);

    // What a fixture drives on the stage: a curtain, a candle.
    if (MonitorProperties *mp = m_doc->monitorProperties())
    {
        for (const Scenery *s : mp->sceneries())
            if (s->driverFixture() != Fixture::invalidId())
                m_namedFixtures.insert(s->driverFixture());
        for (const StageTarget *t : mp->stageTargets())
            if (t->litBy() != Fixture::invalidId())
                m_namedFixtures.insert(t->litBy());
    }

    for (const SourceEntry &src : m_sources)
        if (!src.owner.isNull())
            src.fn(all);

    // Only groups that exist; by kind, then name.
    for (const auto &pr : all)
        m_named.insert(pr.first);
    for (const auto &pr : all)
        if (m_doc->fixtureGroup(pr.first) != nullptr)
            m_uses[pr.first].append(pr.second);
    for (auto it = m_uses.begin(); it != m_uses.end(); ++it)
        std::stable_sort(it.value().begin(), it.value().end(), [](const Use &a, const Use &b) {
            return a.kind != b.kind ? a.kind < b.kind : a.name.localeAwareCompare(b.name) < 0;
        });
    m_dirty = false;
}
