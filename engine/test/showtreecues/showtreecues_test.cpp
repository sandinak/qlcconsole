/*
  Q Light Controller Plus - Test Unit
  showtreecues_test.cpp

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

#include <climits>
#include <QtTest>

#include "stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private

#include "showtreecues_test.h"
#include "showtreecontroller.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

void ShowTreeCues_Test::init()
{
    m_doc = new Doc(this);
    m_fixtures.clear();
    m_groups.clear();
    for (int i = 0; i < 6; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        m_fixtures << fxi->id();
    }
    group("Towers", { m_fixtures[0], m_fixtures[1] });
    group("Steps", { m_fixtures[2], m_fixtures[3] });
    group("Cyc", { m_fixtures[4] });
    palette(QLCPalette::Color, "Blue", QLCPalette::colorToString(QColor(Qt::blue), QColor(Qt::black)));
    palette(QLCPalette::Color, "Red", QLCPalette::colorToString(QColor(Qt::red), QColor(Qt::black)));
    palette(QLCPalette::Dimmer, "Full", 255);
    palette(QLCPalette::Dimmer, "Half", 127);
    ShowTreeController *st = m_doc->showTree();
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = st->addProduction("Fall");
    m_ctx.list = st->addCueList(m_ctx.production, "Act 1", ListMode::Tracking);
    m_cmd = new ShowTreeCommand(m_doc, st);
}

void ShowTreeCues_Test::cleanup()
{
    delete m_cmd;
    m_cmd = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

quint32 ShowTreeCues_Test::palette(int type, const QString &name, const QVariant &value)
{
    QLCPalette *p = new QLCPalette(QLCPalette::PaletteType(type), m_doc);
    p->setName(name);
    p->setValue(value);
    m_doc->addPalette(p);
    return p->id();
}

quint32 ShowTreeCues_Test::group(const QString &name, const QList<quint32> &fixtures)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (quint32 f : fixtures)
        g->assignFixture(f);
    m_groups.insert(name, g->id());
    return g->id();
}

quint32 ShowTreeCues_Test::cue(const QString &number, const QStringList &lines)
{
    ShowTreeCommand::Context ctx = m_ctx;
    ctx.cues.clear();
    ctx.cue = m_doc->showTree()->addCueNumbered(m_ctx.list, number, QString("Cue %1").arg(number));
    for (const QString &line : lines)
    {
        const ShowTreeCommand::Result r = m_cmd->run(line, ctx);
        if (!r.ok)
            qWarning() << number << line << "->" << r.message;
    }
    return ctx.cue;
}

const Cue *ShowTreeCues_Test::at(const QString &number) const
{
    const CueList *l = m_doc->showTree()->cueList(m_ctx.list);
    const int i = indexOfNumber(*l, number);
    return i < 0 ? nullptr : &l->cues.at(i);
}

static QString looksText(const Doc *doc, const QList<Look> &looks)
{
    QStringList out;
    for (const Look &look : looks)
        for (quint32 id : look.palettes)
            out << doc->palette(id)->name();
    out.sort();
    return out.join(", ");
}

QString ShowTreeCues_Test::inside(const QString &number) const
{
    const Cue *c = at(number);
    if (c == nullptr)
        return "no cue";
    QStringList out;
    if (!c->looks.isEmpty())
        out << QString("cue: %1").arg(looksText(m_doc, c->looks));
    for (const Layer &l : c->layers)
        out << QString("%1: %2").arg(m_doc->showTree()->targetLabel(l.target), looksText(m_doc, l.looks));
    return out.join(" | ");
}

QString ShowTreeCues_Test::plays(const QString &number) const
{
    const CueList *l = m_doc->showTree()->cueList(m_ctx.list);
    const int i = indexOfNumber(*l, number);
    if (i < 0)
        return "no cue";
    QStringList out;
    const QList<ResolvedCue> all = m_doc->showTree()->resolved(*l);
    for (const ResolvedLayer &rl : all.at(i).layers)
        out << QString("%1: %2").arg(m_doc->showTree()->targetLabel(rl.target), looksText(m_doc, rl.playedLooks()));
    out.sort();
    return out.join(" | ");
}

QString ShowTreeCues_Test::numbers() const
{
    const CueList *l = m_doc->showTree()->cueList(m_ctx.list);
    QStringList out;
    for (int i = 0; i < l->cues.count(); ++i)
        out << m_doc->showTree()->cueNumber(*l, i);
    return out.join(" ");
}

void ShowTreeCues_Test::select(const QStringList &numbers)
{
    m_ctx.cues.clear();
    m_ctx.layer = invalidId();
    m_ctx.layers.clear();
    for (const QString &n : numbers)
        m_ctx.cues << at(n)->id;
    m_ctx.cue = m_ctx.cues.last();
}

ShowTreeCommand::Result ShowTreeCues_Test::run(const QString &line)
{
    return m_cmd->run(line, m_ctx);
}

bool ShowTreeCues_Test::runs(const QString &line)
{
    const ShowTreeCommand::Result r = run(line);
    if (!r.ok)
        qWarning() << line << "->" << r.message;
    else
        m_ctx = r.context;
    return r.ok;
}

/* The rule (UX-92): the menu acts on every cue selected, so the word typed
   does too. One undo step, and those cues stay selected. */
void ShowTreeCues_Test::bareWordsActOnEveryCueSelected_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<std::function<bool(const Cue &)>>("has");
    typedef std::function<bool(const Cue &)> Has;
    QTest::newRow("skip") << "skip" << Has([](const Cue &c) { return c.skip; });
    QTest::newRow("block") << "block" << Has([](const Cue &c) { return c.mode == CueMode::Block; });
    QTest::newRow("fade 3") << "fade 3" << Has([](const Cue &c) { return c.fadeIn == 3000 && c.fadeOut == 3000; });
    QTest::newRow("fade in 2") << "fade in 2" << Has([](const Cue &c) { return c.fadeIn == 2000; });
    QTest::newRow("hold 5") << "hold 5" << Has([](const Cue &c) { return c.hold == 5000; });
    QTest::newRow("curve smooth") << "curve smooth" << Has([](const Cue &c) { return c.fadeShape != 0; });
    QTest::newRow("nomib") << "nomib" << Has([](const Cue &c) { return c.noMoveInBlack; });
    QTest::newRow("textcolour red") << "textcolour red" << Has([](const Cue &c) { return !c.colour.isEmpty(); });
    QTest::newRow("needswork") << "needswork" << Has([](const Cue &c) { return c.needsWork; });
}

void ShowTreeCues_Test::bareWordsActOnEveryCueSelected()
{
    QFETCH(QString, line);
    typedef std::function<bool(const Cue &)> Has;
    QFETCH(Has, has);
    for (const char *n : { "1", "2", "3", "4" })
        cue(n);
    select({ "2", "3" });
    const QList<quint32> selected = m_ctx.cues;
    ShowTreeController *st = m_doc->showTree();
    const int depth = st->undoDepth();
    const ShowTreeCommand::Result r = run(line);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.keepSelection, "the cues stay selected");
    QCOMPARE(r.context.cues, selected);
    for (const char *n : { "1", "2", "3", "4" })
        QCOMPARE(has(*at(n)), QString(n) == "2" || QString(n) == "3");
    QCOMPARE(st->undoDepth(), depth + 1);
    // The same with the cues named, whatever is selected.
    QVERIFY(st->undoShared());
    QVERIFY(!has(*at("2")));
    select({ "1" });
    QVERIFY(runs(QString("cue 2 thru 3 %1").arg(line)));
    for (const char *n : { "1", "2", "3", "4" })
        QCOMPARE(has(*at(n)), QString(n) == "2" || QString(n) == "3");
    QCOMPARE(m_ctx.cue, at("1")->id);
}

/* A word with one cue's text or number in it never guesses which. */
void ShowTreeCues_Test::oneCueWordsSaySo()
{
    for (const char *n : { "1", "2", "3" })
        cue(n);
    select({ "1", "2" });
    for (const char *line : { "note Bow", "renumber to 9", "timecode 00:01:00:00", "update Towers dimmer Half",
                              "cue 1 thru 3 name Verse", "cue 1 thru 3 record", "cue 1, 2 update Towers dimmer Half" })
    {
        const ShowTreeCommand::Result r = run(line);
        QVERIFY2(!r.ok && r.message.contains("one cue at a time"), qPrintable(QString("%1: %2").arg(line, r.message)));
    }
    QCOMPARE(numbers(), QString("1 2 3"));
}

void ShowTreeCues_Test::deleteTakesCuesAndLayers()
{
    const quint32 c1 = cue("1", { "Towers dimmer Full", "Steps dimmer Full" });
    for (const char *n : { "2", "3", "4" })
        cue(n);
    ShowTreeController *st = m_doc->showTree();
    select({ "2", "3" });
    QVERIFY(runs("delete"));
    QCOMPARE(numbers(), QString("1 4"));
    QCOMPARE(m_ctx.cue, at("4")->id);
    QVERIFY(st->undoShared());
    QCOMPARE(numbers(), QString("1 2 3 4"));

    // A layer of one cue and another cue, selected together: both go.
    select({ "3" });
    m_ctx.layers = { qMakePair(c1, st->cue(c1)->layers.first().id) };
    QVERIFY(runs("delete"));
    QCOMPARE(numbers(), QString("1 2 4"));
    QCOMPARE(inside("1"), QString("Steps: Full"));
    QVERIFY(st->undoShared());
    QCOMPARE(inside("1"), QString("Towers: Full | Steps: Full"));
    QCOMPARE(numbers(), QString("1 2 3 4"));
}

/* As ⌘C and ⌘D: copy, every cue selected, else every layer; dup, the cues. */
void ShowTreeCues_Test::copyTakesWhatIsSelectedAndDupItsCues()
{
    const quint32 c1 = cue("1", { "Towers dimmer Full", "Steps dimmer Full" });
    cue("2", { "Cyc colour Blue" });
    cue("3");
    ShowTreeController *st = m_doc->showTree();
    select({ "1", "2" });
    QVERIFY(runs("dup"));
    QCOMPARE(st->cueList(m_ctx.list)->cues.count(), 5);
    QVERIFY(st->undoShared());

    select({ "1", "2" });
    QVERIFY(runs("copy"));
    select({ "3" });
    QVERIFY(runs("paste"));
    QCOMPARE(st->cueList(m_ctx.list)->cues.count(), 5);
    QVERIFY(st->undoShared());

    // A layer selected: its cue (a cue has one layer on a group).
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = st->productions().first().id;
    m_ctx.list = st->productions().first().lists.first().id;
    m_ctx.cue = c1;
    m_ctx.layer = st->cue(c1)->layers.first().id;
    const ShowTreeCommand::Result r = run("dup");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->cueList(m_ctx.list)->cues.count(), 4);
    QCOMPARE(st->cueList(m_ctx.list)->indexOf(r.context.cue), 1);
    QCOMPARE(st->cue(r.context.cue)->layers.count(), 2);
    QVERIFY(st->undoShared());
    QCOMPARE(st->cueList(m_ctx.list)->cues.count(), 3);
}

void ShowTreeCues_Test::pasteGoesAfterTheLayerSelected()
{
    const quint32 c1 = cue("1", { "Towers dimmer Full", "Steps dimmer Full" });
    cue("2", { "Cyc colour Blue" });
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = at("2")->id;
    m_ctx.layer = at("2")->layers.first().id;
    QVERIFY(runs("copy"));
    m_ctx.cue = c1;
    m_ctx.layer = st->cue(c1)->layers.first().id;
    m_ctx.layers.clear();
    QVERIFY(runs("paste"));
    QCOMPARE(inside("1"), QString("Towers: Full | Cyc: Blue | Steps: Full"));
}

void ShowTreeCues_Test::aRunOfCuesIsSelected()
{
    for (const char *n : { "1", "2", "3", "4", "5" })
        cue(n);
    select({ "5" });
    const int depth = m_doc->showTree()->undoDepth();
    QVERIFY(runs("cue 2 thru 4"));
    QCOMPARE(m_ctx.cues, QList<quint32>({ at("2")->id, at("3")->id, at("4")->id }));
    QCOMPARE(m_doc->showTree()->undoDepth(), depth);
    // Then the next line acts on them, and on the ones after it.
    QVERIFY(runs("skip"));
    QVERIFY(runs("fade 2"));
    QVERIFY(at("3")->skip && at("3")->fadeIn == 2000 && !at("1")->skip && !at("5")->skip);
    QVERIFY(runs("cue 1, 3, 5"));
    QCOMPARE(m_ctx.cues.count(), 3);
    // One cue named is the one selected.
    QVERIFY(runs("cue 4"));
    QVERIFY(m_ctx.cues.isEmpty());
    QCOMPARE(m_ctx.cue, at("4")->id);
    const ShowTreeCommand::Result r = run("cue 2 thru 9");
    QVERIFY(!r.ok);
    QCOMPARE(numbers(), QString("1 2 3 4 5"));
}

void ShowTreeCues_Test::aRunOfCuesTakesACommand()
{
    for (const char *n : { "1", "2", "3", "4" })
        cue(n);
    select({ "1" });
    QVERIFY(runs("cue 2 thru 3 delete"));
    QCOMPARE(numbers(), QString("1 4"));
    QCOMPARE(m_ctx.cue, at("1")->id);
    QVERIFY(m_doc->showTree()->undoShared());
    QVERIFY(runs("cue 2, 4 copy"));
    QCOMPARE(m_cmd->clipboard.cues, QList<quint32>({ at("2")->id, at("4")->id }));
}

/* The one that saves typing a line per cue: a look on a group in each of
   the cues, set only where the cue before doesn't track it in already. */
void ShowTreeCues_Test::aLookOnARunOfCues()
{
    cue("1", { "Towers dimmer Full" });
    cue("2");
    cue("3", { "Steps dimmer Full" });
    cue("4", { "Towers dimmer Full" });
    cue("5", { "Towers dimmer Full" });
    select({ "1" });
    ShowTreeController *st = m_doc->showTree();
    const int depth = st->undoDepth();
    const ShowTreeCommand::Result r = run("cue 2 thru 4 Towers dimmer Half");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(inside("1"), QString("Towers: Full"));
    QCOMPARE(inside("2"), QString("Towers: Half"));
    QCOMPARE(inside("3"), QString("Steps: Full"));      // it tracks it from 2
    QCOMPARE(inside("4"), QString("Towers: Half"));     // its own value changed
    QCOMPARE(inside("5"), QString("Towers: Full"));
    for (const char *n : { "2", "3", "4" })
        QVERIFY2(plays(n).contains("Towers: Half"), qPrintable(plays(n)));
    QVERIFY2(r.message.contains("in 3 cues, 2 thru 4"), qPrintable(r.message));
    QVERIFY2(r.message.contains("set in 2, 4, the others track it"), qPrintable(r.message));
    QVERIFY2(!r.message.contains("tracks on"), qPrintable(r.message));
    QVERIFY2(r.keepSelection && r.context.cue == at("1")->id, "what was selected stays");
    QVERIFY(st->undoShared());
    QCOMPARE(inside("2"), QString());
    QCOMPARE(inside("4"), QString("Towers: Full"));

    // A level makes its palette once; the cue look, and a value taken away.
    QVERIFY(runs("cue 2 thru 4 Towers dimmer 30"));
    QCOMPARE(inside("4"), inside("2"));
    QVERIFY(runs("cue 2, 4 look colour Blue"));
    QVERIFY(inside("2").contains("cue: Blue") && !inside("4").contains("cue: Blue"));   // 4 tracks it
    QVERIFY2(plays("4").contains("Blue"), qPrintable(plays("4")));
    QVERIFY(runs("cue 2, 4 colour Red"));
    QVERIFY(inside("2").contains("cue: Red") && plays("4").contains("Red"));
    QVERIFY(runs("cue 4 thru 5 Towers dimmer clear"));
    QVERIFY2(at("5")->layers.isEmpty() || inside("5") == "Towers: ", qPrintable(inside("5")));
}

void ShowTreeCues_Test::aLookOnARunTracksOn()
{
    for (const char *n : { "1", "2", "3", "4" })
        cue(n);
    select({ "1" });
    const ShowTreeCommand::Result r = run("cue 1 thru 3 Towers dimmer Half");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("it tracks on into 4"), qPrintable(r.message));
    QCOMPARE(inside("2"), QString());
    QCOMPARE(plays("4"), QString("Towers: Half"));
}

void ShowTreeCues_Test::aLookOnARunFailsWhole()
{
    cue("1");
    cue("2");
    select({ "1" });
    const int depth = m_doc->showTree()->undoDepth();
    QVERIFY(!run("cue 1 thru 2 Towers dimmer Nope").ok);
    QVERIFY(!run("cue 1 thru 2 Towerz dimmer Half").ok);
    QVERIFY(!run("cue 1 thru 7 Towers dimmer Half").ok);
    QCOMPARE(inside("1") + inside("2"), QString());
    QCOMPARE(m_doc->showTree()->undoDepth(), depth);
}

void ShowTreeCues_Test::aLookOnTheCuesSelected()
{
    cue("1");
    cue("2", { "Towers dimmer Full" });
    cue("3");
    select({ "1", "2" });
    QVERIFY(runs("Towers dimmer Half"));
    QCOMPARE(inside("1"), QString("Towers: Half"));
    QCOMPARE(inside("2"), QString("Towers: Half"));
    QCOMPARE(m_ctx.cues.count(), 2);
    QVERIFY(runs("cue look colour Blue"));
    QVERIFY(inside("1").contains("cue: Blue"));
    // An attribute alone, a cue selected: the cue's look, as a palette dropped on it.
    select({ "3" });
    QVERIFY(runs("colour Red"));
    QCOMPARE(inside("3"), QString("cue: Red"));
    // A group whose name starts as an attribute does is still the group.
    FixtureGroup *dim2 = new FixtureGroup(m_doc);
    dim2->setName("Dim 2");
    dim2->assignFixture(m_doc->fixtures().first()->id());
    m_doc->addFixtureGroup(dim2);
    QVERIFY(runs("Dim 2 colour Blue"));
    QCOMPARE(inside("3"), QString("cue: Red | Dim 2: Blue"));
    QVERIFY(runs("cue 2 thru 3 Dim 2 colour Red"));
    QCOMPARE(inside("3"), QString("cue: Red | Dim 2: Red"));
}

void ShowTreeCues_Test::updateChangesItWhereItWasSet()
{
    cue("1", { "Towers dimmer Full colour Blue", "Steps colour Blue" });
    cue("2");
    cue("3", { "Steps dimmer Full" });
    select({ "3" });
    ShowTreeController *st = m_doc->showTree();
    const int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("update Towers dimmer Half");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("changed in 1"), qPrintable(r.message));
    QCOMPARE(inside("1"), QString("Towers: Blue, Half | Steps: Blue"));
    QCOMPARE(inside("3"), QString("Steps: Full"));
    QVERIFY(plays("2").contains("Towers: Blue, Half"));
    QCOMPARE(r.context.cue, at("3")->id);
    QCOMPARE(st->undoDepth(), depth + 1);
    // Two values, two groups, one step.
    QVERIFY(runs("update Towers, Steps colour Red"));
    QCOMPARE(inside("1"), QString("Towers: Half, Red | Steps: Red"));
    QCOMPARE(st->undoDepth(), depth + 2);
    // This cue's own value: changed here.
    QVERIFY(runs("update Steps dimmer Half"));
    QCOMPARE(inside("3"), QString("Steps: Half"));
    // A layer selected: no need to name it.
    m_ctx.layer = at("3")->layers.first().id;
    m_ctx.cues.clear();
    QVERIFY(runs("update colour Blue"));
    QCOMPARE(inside("1"), QString("Towers: Half, Red | Steps: Blue"));
    // Off from there on.
    QVERIFY(runs("update Towers dimmer none"));
    QVERIFY(at("1")->layers.first().look(KeyDimmer)->none);
}

void ShowTreeCues_Test::tabGoesOnAfterThem()
{
    for (const char *n : { "1", "2", "3" })
        cue(n);
    select({ "1" });
    auto next = [this](const QString &head) {
        QStringList out;
        return m_cmd->candidates(head, m_ctx, &out) ? out : QStringList("doesn't read");
    };
    QVERIFY(next("cue 1 thru ").contains("3"));
    QVERIFY(next("cue 1, ").contains("3"));
    QVERIFY(next("cue 1 thru 3 ").contains("Towers") && next("cue 1 thru 3 ").contains("skip"));
    QVERIFY(!next("cue 1 thru 3 ").contains("record"));
    QVERIFY(next("cue 1 thru 3 Towers dimmer ").contains("Half"));
    QVERIFY(next("cue 1 thru 3 colour ").contains("Blue"));
    QVERIFY(next("update ").contains("Towers"));
    QVERIFY(next("update Towers dimmer ").contains("Half"));
    QVERIFY(next("update dimmer ").contains("Half"));
}

void ShowTreeCues_Test::updateSaysWhatItCannotDo()
{
    cue("1", { "Towers dimmer Full" });
    cue("2");
    select({ "2" });
    const int depth = m_doc->showTree()->undoDepth();
    for (const char *line : { "update", "update Towers", "update Cyc dimmer Half", "update Towers dimmer Half fade 3",
                              "update dimmer Half" })
    {
        const ShowTreeCommand::Result r = run(line);
        QVERIFY2(!r.ok && !r.message.isEmpty(), line);
        QCOMPARE(inside("1"), QString("Towers: Full"));
        QCOMPARE(inside("2"), QString());
        QCOMPARE(m_doc->showTree()->undoDepth(), depth);
    }
}

QTEST_MAIN(ShowTreeCues_Test)
