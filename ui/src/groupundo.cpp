/*
  Q Light Controller Plus
  groupundo.cpp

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
#include <QPointer>

#include "monitor/monitor.h"
#include "fixturegroup.h"
#include "groupundo.h"
#include "doc.h"

/** Steps open now: only the outermost makes one. */
static int s_openSteps = 0;

static QByteArray groupXml(FixtureGroup *group)
{
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    group->saveXML(&w);
    return xml;
}

static QHash<quint32, QByteArray> groupsXml(Doc *doc)
{
    QHash<quint32, QByteArray> out;
    for (FixtureGroup *g : doc->fixtureGroups())
        out.insert(g->id(), groupXml(g));
    return out;
}

/** Take @a groupId from @a from to @a to. Changed since by something with no
 *  step of its own (the head layout editor): only the lights that came or
 *  went are taken back, and the rest stays. */
static void putGroup(Doc *doc, quint32 groupId, const QByteArray &from, const QByteArray &to)
{
    FixtureGroup *g = doc->fixtureGroup(groupId);
    FixtureGroup was(doc), wanted(doc);
    QXmlStreamReader f(from), t(to);
    if (g == nullptr || !f.readNextStartElement() || !was.loadXML(f) || !t.readNextStartElement()
        || !wanted.loadXML(t))
        return;
    if (groupXml(g) == from)
    {
        g->copyFrom(&wanted);
        g->notifyChanged();
        return;
    }
    const QList<quint32> had = was.fixtureList(), want = wanted.fixtureList();
    for (quint32 fid : had)
        if (!want.contains(fid))
            g->resignFixture(fid);
    for (quint32 fid : want)
        if (!had.contains(fid) && !g->fixtureList().contains(fid))
            g->assignFixture(fid);
}

GroupUndo::GroupUndo(Doc *doc)
    : m_doc(doc)
{
    if (++s_openSteps == 1)
        m_before = groupsXml(doc);
}

GroupUndo::~GroupUndo()
{
    if (m_open)
        --s_openSteps;
}

void GroupUndo::done()
{
    if (!m_open)
        return;
    m_open = false;
    if (--s_openSteps > 0)
        return;
    struct Change { quint32 id; QByteArray before, after; };
    QList<Change> changes;
    const QHash<quint32, QByteArray> now = groupsXml(m_doc);
    for (auto it = now.constBegin(); it != now.constEnd(); ++it)
        if (m_before.contains(it.key()) && m_before.value(it.key()) != it.value())
            changes << Change{ it.key(), m_before.value(it.key()), it.value() };
    Monitor *mon = Monitor::instance();
    if (changes.isEmpty() || mon == nullptr)
        return;
    const QPointer<Doc> doc(m_doc);
    auto put = [doc, changes](bool back) {
        if (doc.isNull())
            return;
        for (const Change &c : changes)
            putGroup(doc.data(), c.id, back ? c.after : c.before, back ? c.before : c.after);
        doc->setModified();
    };
    mon->pushUndoCallback([put]() { put(true); }, [put]() { put(false); });
}
