/*
  Q Light Controller Plus
  lightsasgroup.cpp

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

#include "lightsasgroup.h"
#include "selectionshape.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "doc.h"

/** @a lights once each, in order. */
static QList<quint32> inOrder(const QList<quint32> &lights)
{
    QList<quint32> out = lights;
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

QList<quint32> LightsAsGroup::groups(const QList<quint32> &lights) const
{
    const QList<quint32> all = inOrder(lights);
    QList<const FixtureGroup *> same;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
    {
        QList<quint32> has;
        for (quint32 id : g->fixtureList())
            if (m_doc->fixture(id) != nullptr)
                has << id;
        if (!all.isEmpty() && inOrder(has) == all && SelectionShape::hasWholeLights(m_doc, g))
            same << g;
    }
    std::sort(same.begin(), same.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        const int byName = QString::localeAwareCompare(a->name(), b->name());
        return byName != 0 ? byName < 0 : a->id() < b->id();
    });
    QList<quint32> out;
    for (const FixtureGroup *g : std::as_const(same))
        out << g->id();
    return out;
}

quint32 LightsAsGroup::group(const QList<quint32> &lights) const
{
    const QList<quint32> same = groups(lights);
    if (same.count() == 1)
        return same.first();
    const quint32 meant = m_meant.value(inOrder(lights), FixtureGroup::invalidId());
    return same.contains(meant) ? meant : FixtureGroup::invalidId();
}

void LightsAsGroup::mean(const QList<quint32> &lights, quint32 group)
{
    m_meant.insert(inOrder(lights), group);
}

QString LightsAsGroup::question(int lights, int groups)
{
    return tr("These %1 lights are %2 groups. Which one?").arg(lights).arg(groups);
}

QString LightsAsGroup::whyOnce(int lights)
{
    if (m_said)
        return QString();
    m_said = true;
    return tr("These %1 lights are that group, so changes to it will follow.").arg(lights);
}
