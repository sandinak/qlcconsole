/*
  Q Light Controller Plus - Unit test
  commandlights_test.cpp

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

#include <QRegularExpression>
#include <QXmlStreamWriter>
#include <QtTest>

#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "selectionshape.h"
#include "lightsasgroup.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

#include "commandlights_test.h"

using namespace ShowTree;

quint32 CommandLights_Test::group(const QString &name, const QList<quint32> &lights)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (quint32 id : lights)
        g->assignFixture(id);
    return g->id();
}

void CommandLights_Test::init()
{
    m_doc = new Doc(this);
    m_usts.clear();
    m_booms.clear();
    m_cues.clear();
    for (int i = 1; i <= 8; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(i <= 6 ? QStringLiteral("LM70 %1").arg(i) : QStringLiteral("Boom %1").arg(i - 6));
        f->setChannels(4);
        f->setAddress(i * 8);
        m_doc->addFixture(f);
        (i <= 6 ? m_usts : m_booms) << f->id();
    }
    m_group = group("USTs", m_usts);
    for (const char *name : { "Blue", "Red" })
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setName(name);
        p->setValue(QLCPalette::colorToString(QColor(QString::fromLatin1(name).toLower()), QColor(Qt::black)));
        m_doc->addPalette(p);
    }
    m_st = m_doc->showTree();
    m_cmd = new ShowTreeCommand(m_doc, m_st);
    const quint32 production = m_st->addProduction("Fall", Numbering::ShowPartIteration);
    m_list = m_st->addCueList(production, "Set 1", ListMode::Tracking);
    for (const char *n : { "1.0.1", "1.0.2", "1.0.3" })
        m_cues << m_st->addCueNumbered(m_list, n, QString());
    m_ctx = Cmd::Context();
    m_ctx.production = production;
    m_ctx.list = m_list;
    m_ctx.cue = m_cues.first();
    m_ctx.cues = { m_cues.first() };
    m_ctx.lights = m_usts;
}

void CommandLights_Test::cleanup()
{
    delete m_cmd;
    delete m_doc;
}

QStringList CommandLights_Test::layers(int n) const
{
    QStringList out;
    for (const Layer &l : m_st->cue(m_cues.at(n - 1))->layers)
    {
        SelectionShape shape;
        shape.groups = l.target.groups;
        shape.fixtures = l.target.fixtures;
        out << shape.words(m_doc);
    }
    return out;
}

QStringList CommandLights_Test::looks(int n, int at) const
{
    QStringList out;
    const Layer &l = m_st->cue(m_cues.at(n - 1))->layers.at(at);
    for (const Look &look : l.looks)
        for (quint32 pid : look.palettes)
            out << m_doc->palette(pid)->name();
    return out;
}

QString CommandLights_Test::tree() const
{
    QString xml;
    QXmlStreamWriter out(&xml);
    m_st->saveXML(&out);
    return xml.remove(QRegularExpression("NextId=\"\\d+\""));
}

void CommandLights_Test::aLookGoesOnTheLightsPicked()
{
    // Two lights of no group of their own.
    m_ctx.lights = m_booms;
    const Cmd::Result r = go("colour Blue");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString("✓ colour Blue on 2 lights"));
    QVERIFY(r.asGroup.isEmpty());
    // The cue stays selected, and one layer has it.
    QVERIFY(r.keepSelection);
    QCOMPARE(layers(1), QStringList("2 lights"));
    QCOMPARE(looks(1, 0), QStringList("Blue"));
    QVERIFY(go("full").ok);
    QVERIFY(go("dimmer 40").ok);
    QCOMPARE(layers(1).count(), 1);
    QCOMPARE(looks(1, 0).count(), 2);
    // One light, by its name.
    m_ctx.lights = { m_booms.last() };
    QCOMPARE(go("colour Red").message, QString("✓ colour Red on Boom 2"));
    // A step needs a level to start from.
    m_ctx.lights = { m_booms.first() };
    QVERIFY(!go("+10").ok);
    QCOMPARE(layers(1), QStringList({ "2 lights", "Boom 2" }));
    // Undone, it's all as it was.
    QVERIFY(m_st->undoShared());
    QCOMPARE(layers(1), QStringList("2 lights"));
}

void CommandLights_Test::otherLinesAreTheCues()
{
    QVERIFY(go("fade 3").ok);
    QVERIFY(go("rename Verse").ok || go("name Verse").ok);
    QVERIFY(m_st->cue(m_cues.first())->layers.isEmpty());
    // A line that names lights, or a cue, is about those.
    QVERIFY(go("Boom 1 colour Red").ok);
    QCOMPARE(layers(1), QStringList("Boom 1"));
    QVERIFY(go("cue 1.0.2 colour Blue").ok);
    QVERIFY(m_st->cue(m_cues.at(1))->layers.isEmpty());
    // No cue: nothing to put it in.
    m_ctx.cue = invalidId();
    m_ctx.cues.clear();
    const Cmd::Result r = go("colour Blue");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.startsWith("Select a cue first"), qPrintable(r.message));
}

void CommandLights_Test::severalCuesEach()
{
    m_ctx.cues = { m_cues.at(0), m_cues.at(2) };
    const Cmd::Result r = go("colour Blue");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.startsWith("✓ colour Blue on USTs"), qPrintable(r.message));
    QCOMPARE(layers(1), QStringList("USTs"));
    QCOMPARE(layers(2), QStringList());
}

void CommandLights_Test::lightsThatAreAGroupsGoAsThatGroup()
{
    const Cmd::Result r = go("colour Blue");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString("✓ colour Blue on USTs"));
    QCOMPARE(r.asGroup, QString("USTs"));
    QCOMPARE(r.asGroupLights, 6);
    const Target &t = m_st->cue(m_cues.first())->layers.first().target;
    QCOMPARE(t.groups, QList<quint32>({ m_group }));
    QVERIFY(t.fixtures.isEmpty());
    // Its layer is there now: the next one goes on it, with nothing to say.
    const Cmd::Result next = go("dimmer 50");
    QVERIFY(next.ok);
    QVERIFY(next.asGroup.isEmpty());
    QCOMPARE(layers(1), QStringList("USTs"));
}

void CommandLights_Test::justThoseLights()
{
    const QString before = tree();
    QVERIFY(go("colour Blue").ok);
    // The other way: one step back, and the lights alone.
    QVERIFY(m_st->undoShared());
    QCOMPARE(tree(), before);
    m_ctx.justLights = true;
    const Cmd::Result r = go("colour Blue");
    QVERIFY(r.ok);
    QVERIFY(r.asGroup.isEmpty());
    QCOMPARE(m_st->cue(m_cues.first())->layers.first().target.fixtures, m_usts);
    // Said once: their layer is what the next line finds.
    m_ctx.justLights = false;
    QVERIFY(go("dimmer 50").ok);
    QCOMPARE(m_st->cue(m_cues.first())->layers.count(), 1);
    QCOMPARE(looks(1, 0).count(), 2);
    QVERIFY(m_st->undoShared());
    QVERIFY(m_st->undoShared());
    QCOMPARE(tree(), before);
}

void CommandLights_Test::aLayerThereGetsTheChange()
{
    m_ctx.lights.clear();
    QVERIFY(go("USTs colour Red").ok);
    m_ctx.lights = m_usts;
    const Cmd::Result r = go("colour Blue");
    QVERIFY(r.ok && r.asGroup.isEmpty());
    QCOMPARE(layers(1), QStringList("USTs"));
    QCOMPARE(looks(1, 0), QStringList("Blue"));
}

void CommandLights_Test::aGroupAndMore()
{
    m_ctx.lights = m_usts + QList<quint32>({ m_booms.first() });
    const Cmd::Result r = go("colour Blue");
    QCOMPARE(r.message, QString("✓ colour Blue on USTs + 1 light"));
    QVERIFY(r.asGroup.isEmpty());
    QCOMPARE(layers(1), QStringList("USTs + 1 light"));
}

void CommandLights_Test::twoGroupsOfTheSameLights()
{
    const quint32 cyc = group("Cyc", m_usts);
    const QString before = tree();
    const Cmd::Result r = go("colour Blue");
    QVERIFY(!r.ok);
    QCOMPARE(r.question, QString("These 6 lights are 2 groups. Which one?"));
    QCOMPARE(r.choices, QStringList({ "Cyc", "USTs" }));
    QCOMPARE(tree(), before);
    // y is no answer to which one; it is asked again.
    QVERIFY(!go("y").ok);
    QVERIFY(m_cmd->isAsking());
    // Its number, or its name.
    const Cmd::Result one = go("1");
    QVERIFY2(one.ok, qPrintable(one.message));
    QVERIFY(one.answer);
    QCOMPARE(one.asGroup, QString("Cyc"));
    QCOMPARE(m_st->cue(m_cues.first())->layers.first().target.groups, QList<quint32>({ cyc }));
    // Another cue: not asked again.
    m_ctx.cue = m_cues.at(1);
    m_ctx.cues = { m_cues.at(1) };
    QVERIFY(go("colour Red").ok);
    QCOMPARE(layers(2), QStringList("Cyc"));
    // The other one's layer in a cue is what it goes on there.
    m_ctx.cue = m_cues.at(2);
    m_ctx.cues = { m_cues.at(2) };
    m_ctx.lights.clear();
    QVERIFY(go("USTs colour Red").ok);
    m_ctx.lights = m_usts;
    QVERIFY(go("dimmer 50").ok);
    QCOMPARE(layers(3), QStringList("USTs"));
}

/* A bar with RGB and white cells, in a group for each: the bars themselves
   are neither, so there's nothing to ask, and the look is on all of them. */
void CommandLights_Test::aGroupOfSomeOfTheirCellsIsNotThem()
{
    auto cells = [this](const QString &name, int from, int to) {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        int x = 0;
        for (quint32 id : m_booms)
            for (int h = from; h <= to; ++h)
                g->assignHead(QLCPoint(x++, 0), GroupHead(id, h));
        return g;
    };
    QCOMPARE(m_doc->fixture(m_booms.first())->heads(), 4);
    const FixtureGroup *white = cells("Boom White", 3, 3);
    const FixtureGroup *rgb = cells("Boom RGB", 0, 2);
    QVERIFY(!SelectionShape::hasWholeLights(m_doc, white));
    QVERIFY(!SelectionShape::hasWholeLights(m_doc, rgb));
    QVERIFY(m_doc->programmer()->lightsAsGroup()->groups(m_booms).isEmpty());
    QCOMPARE(SelectionShape::resolve(m_doc, m_booms).words(m_doc), QString("2 lights"));

    // Nor is a layer on the white cells one on the bars.
    m_ctx.lights.clear();
    QVERIFY(go("\"Boom White\" colour Red").ok);
    m_ctx.lights = m_booms;
    const Cmd::Result r = go("colour Blue");
    QVERIFY2(r.ok, qPrintable(r.message + r.question));
    QVERIFY(r.asGroup.isEmpty());
    QCOMPARE(layers(1), QStringList({ "Boom White", "2 lights" }));
    QCOMPARE(looks(1, 0), QStringList("Red"));

    // All their cells, in any order: the bars.
    const FixtureGroup *all = cells("Booms", 0, 3);
    QVERIFY(SelectionShape::hasWholeLights(m_doc, all));
    QCOMPARE(m_doc->programmer()->lightsAsGroup()->group(m_booms), all->id());
}

void CommandLights_Test::twoGroupsAreNotAsked()
{
    // n, or another line, leaves it.
    group("Cyc", m_usts);
    const QString before = tree();
    QVERIFY(!go("colour Blue").ok);
    QVERIFY(go("n").ok);
    QVERIFY(!m_cmd->isAsking());
    QCOMPARE(tree(), before);
    QVERIFY(!go("colour Blue").ok);
    QVERIFY(go("usts").ok);             // by its name, however it's typed
    QCOMPARE(layers(1), QStringList("USTs"));
}

/* Its groups may have the numbers of the last one's. */
void CommandLights_Test::anotherShowIsAskedAgain()
{
    group("Cyc", m_usts);
    LightsAsGroup *as = m_doc->programmer()->lightsAsGroup();
    QCOMPARE(as->groups(m_usts).count(), 2);
    QCOMPARE(as->group(m_usts), FixtureGroup::invalidId());
    as->mean(m_usts, m_group);
    // Whatever order they are picked in.
    QList<quint32> other = m_usts;
    std::reverse(other.begin(), other.end());
    QCOMPARE(as->group(other), m_group);
    // One light fewer is another pick.
    QCOMPARE(as->group(m_usts.mid(1)), FixtureGroup::invalidId());
    QVERIFY(!as->whyOnce(6).isEmpty());
    emit m_doc->clearing();
    QCOMPARE(as->group(m_usts), FixtureGroup::invalidId());
    QVERIFY(as->whyOnce(6).isEmpty());      // said in this session still
}

void CommandLights_Test::namedOneByOne()
{
    m_ctx.lights.clear();
    const QString all = "LM70 1, LM70 2, LM70 3, LM70 4, LM70 5, LM70 6";
    const Cmd::Result r = go(all + " colour Blue");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString("✓ colour Blue on USTs"));
    QCOMPARE(r.asGroup, QString("USTs"));
    QCOMPARE(layers(1), QStringList("USTs"));
    // Joined into one layer, the same.
    QVERIFY(m_st->undoShared());
    QCOMPARE(go(QString(all).replace(",", "") + " dimmer 50").asGroup, QString("USTs"));
    // Some of them stay as they are typed: a layer each.
    QVERIFY(m_st->undoShared());
    const Cmd::Result some = go("LM70 1, LM70 2 colour Blue");
    QVERIFY(some.ok && some.asGroup.isEmpty());
    QCOMPARE(layers(1), QStringList({ "LM70 1", "LM70 2" }));
}

void CommandLights_Test::namedOneByOneAsTheyAre()
{
    m_ctx.lights.clear();
    const QString all = "LM70 1, LM70 2, LM70 3, LM70 4, LM70 5, LM70 6";
    m_ctx.justLights = true;
    const Cmd::Result r = go(all + " colour Blue");
    QVERIFY(r.ok && r.asGroup.isEmpty());
    QCOMPARE(layers(1).count(), 6);
    // Six layers there: the next line is theirs, not a seventh's.
    m_ctx.justLights = false;
    QVERIFY(go(all + " dimmer 50").asGroup.isEmpty());
    QCOMPARE(layers(1).count(), 6);
}

void CommandLights_Test::release()
{
    QVERIFY(go("colour Blue").ok);
    const Cmd::Result r = go("release");
    QCOMPARE(r.message, QString("✓ release on USTs"));
    QVERIFY(m_st->cue(m_cues.first())->layers.first().release);
    QVERIFY(go("release off").ok);
    QVERIFY(!m_st->cue(m_cues.first())->layers.first().release);
    QCOMPARE(layers(1), QStringList("USTs"));
}

void CommandLights_Test::deleteAsksWhich()
{
    QVERIFY(go("colour Blue").ok);
    m_ctx.lights = m_booms;
    QVERIFY(go("colour Red").ok);
    m_ctx.lights = m_usts;
    const Cmd::Result r = go("delete");
    QVERIFY(!r.ok);
    QCOMPARE(r.question, QString("Delete 1.0.1, or only its layer on USTs?"));
    QCOMPARE(r.choices, QStringList({ "cue 1.0.1", "the layer" }));
    QCOMPARE(layers(1), QStringList({ "USTs", "2 lights" }));
    QVERIFY(go("2").ok);
    QCOMPARE(layers(1), QStringList("2 lights"));
    // Said in the line, it isn't asked.
    m_ctx.lights = m_booms;
    QVERIFY(go("delete layer").ok);
    QCOMPARE(layers(1), QStringList());
    // The cue.
    QVERIFY(go("colour Red").ok);
    QVERIFY(!go("delete").ok);
    QVERIFY(go("1").ok);
    QVERIFY(m_st->cue(m_cues.first()) == nullptr);
}

void CommandLights_Test::deleteWithNoLayer()
{
    const Cmd::Result r = go("delete");
    QCOMPARE(r.question, QString("1.0.1 has no layer on USTs. Delete all of 1.0.1?"));
    QVERIFY(r.choices.isEmpty());
    QVERIFY(go("n").ok);
    QVERIFY(m_st->cue(m_cues.first()) != nullptr);
    QCOMPARE(go("delete layer").message, QString("There is no layer on USTs in 1.0.1."));
    QVERIFY(!go("delete").ok);
    QVERIFY(go("y").ok);
    QVERIFY(m_st->cue(m_cues.first()) == nullptr);
    // delete cue has only one meaning.
    m_ctx.cue = m_cues.at(1);
    m_ctx.cues = { m_cues.at(1) };
    QVERIFY(go("delete cue").ok);
    QVERIFY(m_st->cue(m_cues.at(1)) == nullptr);
}

void CommandLights_Test::deselect()
{
    const QString before = tree();
    for (const char *word : { "deselect", "Unpick" })
    {
        const Cmd::Result r = go(word);
        QVERIFY(r.ok && r.letGo && r.keepSelection);
        QCOMPARE(r.message, QString("✓ let go of USTs"));
    }
    m_ctx.lights.clear();
    QVERIFY(!go("deselect").ok);
    QCOMPARE(tree(), before);
}

QTEST_GUILESS_MAIN(CommandLights_Test)
