/*
  Q Light Controller Plus
  showtreecommandlights.cpp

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

/* Lights that come one by one -- picked on the plot, lassoed in a rig view, or
   named in a line -- as one layer of the cue. Where they are just a group's the
   layer is the group's, so what the group gets later follows (the owner,
   2026-12-29); the line says so and offers the lights alone. */

#include <algorithm>
#include <QSet>
#include <QCoreApplication>

#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "selectionshape.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

static QString tr(const char *text)
{
    return QCoreApplication::translate("ShowTreeCommand", text);
}

static QSet<quint32> lightsOf(const Doc *doc, const FixtureGroup *group)
{
    QSet<quint32> out;
    for (quint32 id : group->fixtureList())
        if (doc->fixture(id) != nullptr)
            out << id;
    return out;
}

Target ShowTreeCommand::targetOfLights(const QList<quint32> &lights, const Context &context, Result *res)
{
    Target t;
    if (context.justLights)
    {
        t.fixtures = lights;
        return t;
    }
    const SelectionShape shape = SelectionShape::resolve(m_doc, lights);
    t.groups = shape.groups;
    t.fixtures = shape.fixtures;
    // A layer on just these lights, named one by one or as groups: that one.
    const Cue *cue = m_st->cue(context.cue);
    auto has = [cue](const Target &on) {
        return cue != nullptr
               && std::any_of(cue->layers.begin(), cue->layers.end(), [&on](const Layer &l) { return l.target == on; });
    };
    if (has(t))
        return t;
    Target own;
    if (layerOnLights(lights, context.cue, &own) != invalidId())
        return own;
    if (t.groups.count() != 1 || !t.fixtures.isEmpty())
        return t;

    // Just one group's lights, or those of more than one.
    const QSet<quint32> all(lights.begin(), lights.end());
    QList<const FixtureGroup *> same;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        if (lightsOf(m_doc, g) == all)
            same << g;
    std::sort(same.begin(), same.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        const int byName = QString::localeAwareCompare(a->name(), b->name());
        return byName != 0 ? byName < 0 : a->id() < b->id();
    });
    if (same.count() > 1)
    {
        QList<quint32> ids(all.begin(), all.end());
        std::sort(ids.begin(), ids.end());
        QStringList key;
        for (quint32 id : std::as_const(ids))
            key << QString::number(id);
        const QString of = key.join(QLatin1Char(' '));
        if (m_choice > 0 && m_choice <= same.count())
            m_groupMeant.insert(of, same.at(m_choice - 1)->id());
        const quint32 meant = m_groupMeant.value(of, FixtureGroup::invalidId());
        if (std::none_of(same.cbegin(), same.cend(), [meant](const FixtureGroup *g) { return g->id() == meant; }))
        {
            for (const FixtureGroup *g : std::as_const(same))
                res->choices << g->name();
            res->question = tr("These %1 lights are %2 groups. Which one?").arg(all.count()).arg(same.count());
            return Target();
        }
        t.groups = { meant };
    }
    if (const FixtureGroup *g = m_doc->fixtureGroup(t.groups.first()))
    {
        res->asGroup = g->name();
        res->asGroupLights = int(all.count());
    }
    return t;
}

QString ShowTreeCommand::lightsWords(const Target &target) const
{
    if (!target.sets.isEmpty())
        return m_st->targetLabel(target);
    SelectionShape shape;
    shape.groups = target.groups;
    shape.fixtures = target.fixtures;
    return shape.words(m_doc);
}

bool ShowTreeCommand::namedAsGroup(QList<Target> *targets, const Context &context, Result *res)
{
    if (context.justLights || context.build != nullptr)
        return false;
    QList<quint32> lights;
    for (const Target &t : std::as_const(*targets))
    {
        if (t.isOpaque() || !t.groups.isEmpty() || !t.sets.isEmpty())
            return false;
        for (quint32 id : t.fixtures)
            if (!lights.contains(id))
                lights << id;
    }
    if (lights.count() < 2)
        return false;
    const SelectionShape shape = SelectionShape::resolve(m_doc, lights);
    // Commas make a layer each, but for a group typed light by light.
    if (shape.groups.count() != 1 || !shape.fixtures.isEmpty())
        return false;
    if (const Cue *c = m_st->cue(context.cue))
        if (std::all_of(targets->cbegin(), targets->cend(), [c](const Target &t) {
                return std::any_of(c->layers.begin(), c->layers.end(), [&t](const Layer &l) { return l.target == t; });
            }))
            return false;
    const Target one = targetOfLights(lights, context, res);
    targets->clear();
    if (!one.isEmpty())
        *targets << one;
    return true;
}

quint32 ShowTreeCommand::layerOnLights(const QList<quint32> &lights, quint32 cue, Target *target) const
{
    const Cue *c = m_st->cue(cue);
    if (c == nullptr || lights.isEmpty())
        return invalidId();
    const QSet<quint32> all(lights.begin(), lights.end());
    for (const Layer &l : c->layers)
    {
        const QList<quint32> on = l.target.isOpaque() ? QList<quint32>() : m_st->targetFixtures(l.target);
        if (QSet<quint32>(on.begin(), on.end()) == all)
        {
            if (target != nullptr)
                *target = l.target;
            return l.id;
        }
    }
    return invalidId();
}
