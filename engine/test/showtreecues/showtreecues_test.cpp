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
#include <QXmlStreamWriter>
#include <QRegularExpression>
#include <QBuffer>

#include "stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private

#include "showtreecues_test.h"
#include "monitorproperties.h"
#include "showtreecontroller.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "stagetarget.h"
#include "collection.h"
#include "crewcalls.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

void ShowTreeCues_Test::initTestCase()
{
    const QString resources = QStringLiteral(QLC_TEST_RESOURCE_ROOT);
    EffectScriptCache::setSystemDirectoriesOverride(resources + "effectscripts", resources + "rgbscripts");
}

void ShowTreeCues_Test::init()
{
    m_doc = new Doc(this);
    m_fixtures.clear();
    m_groups.clear();
    m_hits.clear();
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
    {
        if (!n.startsWith("hit "))
        {
            m_ctx.cues << at(n)->id;
            continue;
        }
        m_ctx.list = m_doc->showTree()->looksSection(m_ctx.production);
        m_ctx.cues << m_hits.value(n.mid(4));
    }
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
    QVERIFY(runs("dup anyway"));
    QCOMPARE(numbers(), QString("1 2 3 4 5"));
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
    const ShowTreeCommand::Result r = run("dup points");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(numbers(), QString("1 1.5 2 3"));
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

/* The cue page's settings, typed: on every cue selected or named, one undo
   step, `off` (or track) back again, and said when it is so already. */
void ShowTreeCues_Test::pageSettingsTyped_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("back");
    QTest::addColumn<std::function<bool(const Cue &)>>("has");
    typedef std::function<bool(const Cue &)> Has;
    QTest::newRow("blocking") << "blocking Apron number" << "blocking track"
                              << Has([](const Cue &c) { return c.blocking != invalidId() && c.blocking != 0; });
    QTest::newRow("blocking, quoted") << "blocking \"apron number\"" << "blocking track"
                              << Has([](const Cue &c) { return c.blocking != invalidId() && c.blocking != 0; });
    QTest::newRow("blocking default") << "blocking default" << "blocking track"
                                      << Has([](const Cue &c) { return c.blocking == 0; });
    QTest::newRow("fast") << "fast" << "fast off" << Has([](const Cue &c) { return c.fast; });
    QTest::newRow("mix") << "mix on" << "mix off" << Has([](const Cue &c) { return c.mixOverlap; });
    QTest::newRow("venuefocus") << "venuefocus" << "venuefocus off" << Has([](const Cue &c) { return c.focusCall; });
    QTest::newRow("anchor") << "anchor" << "anchor off" << Has([](const Cue &c) { return c.tcAnchor; });
}

void ShowTreeCues_Test::pageSettingsTyped()
{
    QFETCH(QString, line);
    QFETCH(QString, back);
    typedef std::function<bool(const Cue &)> Has;
    QFETCH(Has, has);
    m_doc->monitorProperties()->addBlockingSet("Apron");
    m_doc->monitorProperties()->addBlockingSet("Apron number");
    for (const char *n : { "1", "2", "3", "4" })
        cue(n);
    ShowTreeController *st = m_doc->showTree();
    select({ "2", "3" });
    const QList<quint32> selected = m_ctx.cues;
    int depth = st->undoDepth();
    QVERIFY(runs(line));
    QVERIFY(!has(*at("1")) && has(*at("2")) && has(*at("3")) && !has(*at("4")));
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(m_ctx.cues, selected);
    // So already: said, no step.
    ShowTreeCommand::Result r = run(line);
    QVERIFY2(r.ok && r.message.contains("already so"), qPrintable(r.message));
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(runs(back));
    QVERIFY(!has(*at("2")) && !has(*at("3")));
    QVERIFY(st->undo());
    QVERIFY(has(*at("2")) && has(*at("3")));
    // Named, whatever is selected.
    r = run(line + " 4");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("4"), qPrintable(r.message));
    QVERIFY(has(*at("4")));
    QVERIFY(runs(back + " 1 thru 4"));
    QVERIFY(!has(*at("2")) && !has(*at("3")) && !has(*at("4")));
}

void ShowTreeCues_Test::pageSettingsSayWhatTheyCannotDo()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1");
    select({ "1" });
    const int depth = st->undoDepth();
    auto says = [&](const QString &line, const char *what) {
        const ShowTreeCommand::Result r = run(line);
        if (r.ok || !r.message.contains(what))
            qWarning() << line << "->" << r.message;
        return !r.ok && r.message.contains(what);
    };
    QVERIFY(says("blocking Apron", "The show has none"));
    m_doc->monitorProperties()->addBlockingSet("Front rank");
    QVERIFY(says("blocking Apron", "There are: Front rank"));
    QVERIFY(says("blocking", "blocking <name>"));
    QVERIFY(says("fast 9", "no cue 9"));
    QVERIFY(says("override", "for hits"));
    QVERIFY(says("call House go \"Go\"", "no crew station"));
    const quint32 sub = st->addSubCue(at("1")->id, "One a");
    m_ctx.cue = sub;
    m_ctx.cues = { sub };
    m_ctx.list = st->listOfCue(sub)->id;
    QVERIFY(says("fast", "own cues"));
    QVERIFY(says("anchor", "own cues"));
    QVERIFY(runs("mix"));
    const quint32 hit = st->addHit(HitScope::Cue, st->listOfCue(sub)->subOf, "Stab");
    m_ctx.cue = hit;
    m_ctx.cues = { hit };
    m_ctx.list = st->listOfCue(hit)->id;
    QVERIFY(says("blocking default", "not hits"));
    QVERIFY(says("venuefocus", "not hits"));
    QVERIFY(st->undoDepth() > depth);
}

void ShowTreeCues_Test::crewCallsTyped()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 house = m_doc->crewCalls()->addStation("House");
    m_doc->crewCalls()->addStation("House lights");
    for (const char *n : { "1", "2", "3" })
        cue(n);
    select({ "2" });
    auto call = [&](const char *n, quint32 station) {
        for (const CrewCall &c : st->cueCalls(at(n)->id))
            if (c.station == station)
                return QString("%1 / %2").arg(c.standby, c.go);
        return QString("none");
    };
    const int depth = st->undoDepth();
    QVERIFY(runs("call House standby \"House to half\" go \"House half\" 1 thru 2"));
    QCOMPARE(call("1", house), QString("House to half / House half"));
    QCOMPARE(call("2", house), QString("House to half / House half"));
    QCOMPARE(call("3", house), QString("none"));
    QCOMPARE(st->undoDepth(), depth + 1);
    // One part: the other stays. Without quotes, the rest of the line.
    QVERIFY(runs("call house go House out"));
    QCOMPARE(call("2", house), QString("House to half / House out"));
    QVERIFY(runs("call House none 1"));
    QCOMPARE(call("1", house), QString("none"));
    ShowTreeCommand::Result r = run("call Fly go \"x\"");
    QVERIFY2(!r.ok && r.message.contains("There are: House, House lights"), qPrintable(r.message));
    r = run("call House lights");
    QVERIFY2(!r.ok && r.message.contains("call House lights standby"), qPrintable(r.message));
}

void ShowTreeCues_Test::hitSettingsTyped()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1");
    const quint32 a = st->addHit(HitScope::Cue, at("1")->id, "Stab");
    const quint32 b = st->addHit(HitScope::Cue, at("1")->id, "Ooh");
    select({ "1" });
    QVERIFY(runs("override H1 thru H2"));
    QVERIFY(st->isOverrideHit(a) && st->isOverrideHit(b));
    m_ctx.list = st->listOfCue(a)->id;
    m_ctx.cue = b;
    m_ctx.cues = { a, b };
    QVERIFY(runs("override off"));
    QVERIFY(!st->isOverrideHit(a) && !st->isOverrideHit(b));
    // Sub GO: in turn, or skipped.
    QVERIFY(st->isHitOnSubGo(a));
    const int depth = st->undoDepth();
    QVERIFY(runs("subgo off"));
    QVERIFY(!st->isHitOnSubGo(a) && !st->isHitOnSubGo(b));
    QCOMPARE(st->undoDepth(), depth + 1);
    m_ctx.cues = { b };
    QVERIFY(runs("subgo"));
    QVERIFY(!st->isHitOnSubGo(a) && st->isHitOnSubGo(b));
    QVERIFY(!run("subgo maybe").ok);
}

void ShowTreeCues_Test::bringAndStartHereTyped()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", { "Towers dimmer Full", "Steps dimmer Full" });
    cue("2");
    cue("3");
    const QString before = plays("3");
    select({ "3" });
    int depth = st->undoDepth();
    QVERIFY(runs("bring Towers"));
    QCOMPARE(inside("3"), QString("Towers: Full"));
    QCOMPARE(inside("1"), QString("Towers: Full | Steps: Full"));
    QCOMPARE(plays("3"), before);
    QCOMPARE(st->undoDepth(), depth + 1);
    // On its own line, never inside a comparison: C++ doesn't say which half
    // of one runs first. The layer it brought is the one picked.
    const ShowTreeCommand::Result steps = run("bring Steps");
    QVERIFY2(steps.ok, qPrintable(steps.message));
    const Layer *brought = at("3")->layer(steps.layer);
    QVERIFY(brought != nullptr);
    QCOMPARE(st->targetLabel(brought->target), QString("Steps"));
    QCOMPARE(at("3")->layers.count(), 2);
    QCOMPARE(plays("3"), before);
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    // Start Here Instead: the cues before no longer have it, said.
    depth = st->undoDepth();
    // It asks first, as the menu does; n leaves it.
    ShowTreeCommand::Result asked = run("starthere Towers");
    QVERIFY2(!asked.ok && asked.question.contains("will no longer have it"), qPrintable(asked.message));
    QCOMPARE(st->undoDepth(), depth);
    QCOMPARE(inside("1"), QString("Towers: Full | Steps: Full"));
    const ShowTreeCommand::Result r = run("y");
    QVERIFY2(r.ok && r.message.contains("no longer in 1, 2"), qPrintable(r.message));
    QCOMPARE(inside("1"), QString("Steps: Full"));
    QCOMPARE(inside("3"), QString("Towers: Full"));
    QCOMPARE(plays("3"), before);
    QCOMPARE(st->undoDepth(), depth + 1);
    // Nothing carried in, no groups, several cues.
    for (const char *line : { "bring Cyc", "bring", "starthere Nowhere" })
        QVERIFY2(!run(line).ok, line);
    select({ "2", "3" });
    QVERIFY(run("bring Steps").message.contains("one cue at a time"));
}

/* A sub-cue's number (S4) and a hit's (H3) are never taken for a slip of
   another: delete 1.S4 used to offer delete 1.S1. */
void ShowTreeCues_Test::aNumberIsNeverPutRight()
{
    cue("1");
    cue("2");
    QVERIFY(m_doc->showTree()->addSubCue(at("1")->id, "Sub") != invalidId());
    select({ "1" });
    for (const char *line : { "delete 1.S4", "delete 1.0.0.S4", "delete 1.H3", "delete S4", "skip 1.S4" })
    {
        const ShowTreeCommand::Result r = run(line);
        QVERIFY2(!r.ok, line);
        const QString other = m_cmd->suggest(line, m_ctx);
        QVERIFY2(other.isEmpty(), qPrintable(other));
        QVERIFY2(!r.offer.contains("S1"), qPrintable(r.offer));
        QVERIFY2(!r.message.contains("Did you mean"), qPrintable(r.message));
    }
}

/* A grey row (a layer carried in) and a target's move: `delete` is about the
   row, never the whole cue. */
void ShowTreeCues_Test::aRowThatIsNotTheCues()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", { "Towers dimmer Full" });
    cue("2");
    select({ "2" });
    m_ctx.onRow = "Towers";
    ShowTreeCommand::Result r = run("delete");
    QVERIFY2(!r.ok && r.message.contains("untrack") && r.message.contains("delete cue"), qPrintable(r.message));
    QCOMPARE(numbers(), QString("1 2"));
    QVERIFY(run("delete cue").ok);
    QCOMPARE(numbers(), QString("1"));
    QVERIFY(st->undo());

    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *singer = mp->addStageTarget();
    singer->setName("Singer");
    auto own = [&]() {
        int n = 0;
        for (const ShowTreeController::TargetMove &m : st->cueTargetMoves(at("2")->id))
            n += m.own ? 1 : 0;
        return n;
    };
    QVERIFY(st->moveTargetTo(at("2")->id, singer->id(), QVector3D(1, 0, 1)));
    QCOMPARE(own(), 1);
    m_ctx.onRow = "Singer";
    m_ctx.moveTarget = singer->id();
    const int depth = st->undoDepth();
    r = run("delete");
    QVERIFY2(r.ok && r.message.contains("Singer"), qPrintable(r.message));
    QCOMPARE(own(), 0);
    QCOMPARE(numbers(), QString("1 2"));
    QCOMPARE(st->undoDepth(), depth + 1);
}

/* release and release off in the same words each time, and the message says
   which it is now. */
void ShowTreeCues_Test::releaseSaysWhichWay()
{
    cue("1", { "Towers dimmer Full" });
    select({ "1" });
    auto on = [this]() { return at("1")->layers.first().release; };
    ShowTreeCommand::Result r = run("release Towers off");
    QVERIFY2(r.ok && !on() && r.message.contains("Release off"), qPrintable(r.message));
    r = run("release Towers");
    QVERIFY2(r.ok && on() && r.message.contains("Release on"), qPrintable(r.message));
    r = run("release Towers on");
    QVERIFY2(r.ok && on(), qPrintable(r.message));
    r = run("release Towers");
    QVERIFY2(r.ok && !on() && r.message.contains("Release off"), qPrintable(r.message));
}

/* Words after the end of these were dropped and the line said ✓. */
void ShowTreeCues_Test::nothingDroppedFromTheLine()
{
    cue("1", { "Towers dimmer Full", "Steps dimmer Full" });
    cue("2");
    select({ "2" });
    const QByteArray before = saved().toUtf8();
    for (const char *line : { "release Towers 1", "untrack Towers 1", "include 1 Towers", "release Towers please" })
    {
        const ShowTreeCommand::Result r = run(line);
        QVERIFY2(!r.ok, line);
        QCOMPARE(saved().toUtf8(), before);
    }
    QVERIFY2(run("release Towers 1").message.contains("cue 1 release Towers"), qPrintable(run("release Towers 1").message));
}

/* With several cues selected: in every one of them, in one undo step. */
void ShowTreeCues_Test::layerWordsActOnEveryCueSelected()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", { "Towers dimmer Full" });
    cue("2", { "Towers dimmer Half" });
    cue("3", { "Towers dimmer Full" });
    select({ "2", "3" });
    int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("release Towers");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(!at("1")->layers.first().release);
    QVERIFY(at("2")->layers.first().release && at("3")->layers.first().release);
    QCOMPARE(st->undoDepth(), depth + 1);
    // Off where one of them was, on where the first wasn't: all the same.
    select({ "2" });
    QVERIFY(run("release Towers off").ok);
    select({ "2", "3" });
    QVERIFY(run("release Towers").ok);
    QVERIFY(at("2")->layers.first().release && at("3")->layers.first().release);

    Collection *smoke = new Collection(m_doc);
    smoke->setName("Smoke");
    m_doc->addFunction(smoke);
    depth = st->undoDepth();
    r = run("function Smoke");
    QVERIFY2(r.ok, qPrintable(r.message));
    // Set in the first; the next one has it by tracking.
    QCOMPARE(at("2")->layers.count(), 2);
    QVERIFY(plays("2").contains("Smoke") && plays("3").contains("Smoke"));
    QCOMPARE(at("1")->layers.count(), 1);
    QCOMPARE(st->undoDepth(), depth + 1);

    QVERIFY(run("release Towers off").ok);
    cue("4");
    cue("5");
    select({ "4", "5" });
    depth = st->undoDepth();
    r = run("untrack Towers");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->undoDepth(), depth + 1);
}

void ShowTreeCues_Test::oneCueWordsRefuseSeveral_data()
{
    QTest::addColumn<QString>("line");
    for (const char *line : { "name Hero", "rename Hero", "link 3", "loop 3", "include 3", "reusable \"Look\"",
                              "sub \"Late\"", "record", "add Cyc", "remove Cyc" })
        QTest::newRow(line) << line;
}

/* One cue's by nature: it said ✓ and did it in one of those selected. */
void ShowTreeCues_Test::oneCueWordsRefuseSeveral()
{
    QFETCH(QString, line);
    cue("1", { "Towers dimmer Full" });
    cue("2", { "Towers dimmer Half" });
    cue("3");
    select({ "1", "2" });
    const QString before = saved();
    const ShowTreeCommand::Result r = run(line);
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("one cue at a time, not 2"), qPrintable(r.message));
    QCOMPARE(saved(), before);
}

/* While OSC or MSC may fire cues by number, a renumber asks, as the dialog
   does. */
void ShowTreeCues_Test::renumberAsksWhileListening()
{
    cue("1");
    cue("2");
    select({ "1" });
    bool listens = true;
    m_cmd->setShowControlListens([&listens]() { return listens; });
    ShowTreeCommand::Result r = run("renumber level from 10 step 5");
    QVERIFY2(!r.ok && r.question.contains("fires cues by number"), qPrintable(r.message));
    QCOMPARE(numbers(), QString("1 2"));
    QVERIFY(run("y").ok);
    QCOMPARE(numbers(), QString("10 15"));
    QVERIFY(run("renumber level from 20 step 5 anyway").ok);
    listens = false;
    QVERIFY(run("renumber level from 30 step 5").ok);
    QCOMPARE(numbers(), QString("30 35"));
}

/* Where a cue's number goes, its name does too. */
void ShowTreeCues_Test::aCueByItsNameInEveryCommand()
{
    for (const char *n : { "1", "2", "3" })
        cue(n);
    QVERIFY(run("cue 2 rename Verse").ok);
    QVERIFY(run("cue 3 rename Chorus Two").ok);
    select({ "1" });
    QVERIFY(run("skip Verse").ok);
    QVERIFY(at("2")->skip && !at("1")->skip);
    QVERIFY(run("fade 4 Verse thru Chorus Two").ok || run("cue Verse fade 4").ok);
    QVERIFY(run("delete Chorus Two").ok);
    QCOMPARE(numbers(), QString("1 2"));
    ShowTreeCommand::Result r = run("wb Verse");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.cue, at("2")->id);
    // A name that isn't there does nothing.
    QVERIFY(!run("delete Bridge").ok);
    QCOMPARE(numbers(), QString("1 2"));
}

/* An effect of the library is typed by its name before the show has used it:
   it is made there, once, and plays. */
void ShowTreeCues_Test::anEffectOfTheLibrary()
{
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QVERIFY(runner != nullptr);
    if (runner->cache()->scriptPath("Strobe").isEmpty())
        QFAIL("the effect library isn't there");
    ShowTreeController *st = m_doc->showTree();
    cue("1");
    cue("2");
    select({ "1", "2" });
    const int palettes = int(m_doc->palettes().count());
    QVERIFY(m_cmd->complete("Towers effect Stro", m_ctx).contains("Strobe"));
    const int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("Towers effect strobe");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("new palette “Strobe”"), qPrintable(r.message));
    QCOMPARE(int(m_doc->palettes().count()), palettes + 1);
    QCOMPARE(inside("1"), QString("Towers: Strobe"));
    QCOMPARE(plays("2"), QString("Towers: Strobe"));
    const QLCPalette *p = m_doc->palette(at("1")->layers.first().looks.first().palettes.first());
    QCOMPARE(p->type(), QLCPalette::Effect);
    QCOMPARE(p->scriptPath(), runner->cache()->scriptPath("Strobe"));
    QVERIFY(!st->isInlinePalette(p->id()));
    QCOMPARE(st->undoDepth(), depth + 1);
    // The next line takes the show's.
    select({ "1" });
    QVERIFY(run("Steps effect Strobe").ok);
    QCOMPARE(int(m_doc->palettes().count()), palettes + 1);
    // A failed line makes none.
    QVERIFY(!run("Steps effect Rainbow nonsense").ok);
    QCOMPARE(int(m_doc->palettes().count()), palettes + 1);
    r = run("Steps effect Nowhere At All");
    QVERIFY2(!r.ok && r.message.contains("No effect"), qPrintable(r.message));
}

void ShowTreeCues_Test::splitAndMergeTyped()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", { "Towers Steps dimmer Full" });
    select({ "1" });
    m_ctx.layer = at("1")->layers.first().id;
    int depth = st->undoDepth();
    QVERIFY(runs("split"));
    QCOMPARE(inside("1"), QString("Towers: Full | Steps: Full"));
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(runs("merge Towers, Steps"));
    QCOMPARE(at("1")->layers.count(), 1);
    QCOMPARE(at("1")->layers.first().target.groups.count(), 2);
    QCOMPARE(m_ctx.layer, at("1")->layers.first().id);
    QCOMPARE(st->undoDepth(), depth + 2);
    // Named, and the layers selected.
    QVERIFY(runs("split Towers Steps"));
    m_ctx.layers = { qMakePair(m_ctx.cue, at("1")->layers.at(0).id), qMakePair(m_ctx.cue, at("1")->layers.at(1).id) };
    QVERIFY(runs("merge"));
    QCOMPARE(at("1")->layers.count(), 1);
    // Not what they can do.
    QVERIFY(runs("split"));
    QVERIFY(!run("split Towers").ok);
    QVERIFY(run("merge Towers").message.contains("two layers or more"));
    QVERIFY(runs("Towers dimmer Half"));
    ShowTreeCommand::Result r = run("merge Towers, Steps");
    QVERIFY2(!r.ok && !r.message.isEmpty(), qPrintable(r.message));
}

void ShowTreeCues_Test::cutTidyAndReplayTyped()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", { "Towers dimmer Full" });
    cue("2", { "Steps dimmer Full" });
    cue("3");
    // Cut and paste move the layer.
    select({ "2" });
    m_ctx.cues.clear();
    m_ctx.layer = at("2")->layers.first().id;
    QVERIFY(runs("cut"));
    QCOMPARE(inside("2"), QString("Steps: Full"));
    select({ "3" });
    QVERIFY(runs("paste"));
    QCOMPARE(inside("2"), QString());
    QCOMPARE(inside("3"), QString("Steps: Full"));
    select({ "3" });
    QVERIFY(run("cut").message.contains("Cut takes layers"));
    // Tidy: what only sets again what tracks in goes, and plays the same.
    const quint32 half = m_doc->palettes().first()->id();
    Q_UNUSED(half)
    Target towers;
    towers.groups << m_groups.value("Towers");
    const Look full = *at("1")->layers.first().look(KeyDimmer);
    st->setLayerLook(at("2")->id, st->addLayer(at("2")->id, towers), full);
    const QString before = plays("2");
    const int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("tidy");
    QVERIFY2(r.ok && r.message.contains("1 repeat"), qPrintable(r.message));
    QCOMPARE(inside("2"), QString());
    QCOMPARE(plays("2"), before);
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(!run("tidy").ok);
    // Replay: the view's own; nothing in the show changes.
    QList<bool> asked;
    m_cmd->setReplayer([&asked](bool layerOnly) { asked << layerOnly; return QString(); });
    QVERIFY(runs("replay"));
    m_ctx.layer = at("3")->layers.first().id;
    QVERIFY(runs("replay"));
    QCOMPARE(asked, QList<bool>({ false, true }));
    m_cmd->setReplayer([](bool) { return QString("Nothing changes in this cue"); });
    r = run("replay");
    QVERIFY(!r.ok && r.message.contains("Nothing changes"));
    QVERIFY(!run("replay now").ok);
    QCOMPARE(st->undoDepth(), depth + 1);
}

void ShowTreeCues_Test::listAndProductionSettingsTyped()
{
    ShowTreeController *st = m_doc->showTree();
    for (const char *n : { "1", "2", "3" })
        cue(n);
    select({ "2" });
    auto says = [&](const QString &line, const char *what) {
        const ShowTreeCommand::Result r = run(line);
        if (r.ok || !r.message.contains(what))
            qWarning() << line << "->" << r.message;
        return !r.ok && r.message.contains(what);
    };
    const quint32 list = m_ctx.list;
    // Its own Mode: not the cue's, which stays the list's default.
    int depth = st->undoDepth();
    QVERIFY(runs("block list"));
    QVERIFY(st->cueList(list)->mode == ListMode::NonTracking);
    QVERIFY(at("2")->mode == CueMode::ListDefault);
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(run("block list").message.contains("already"));
    QVERIFY(runs("track list"));
    QVERIFY(st->cueList(list)->mode == ListMode::Tracking);
    QVERIFY(runs("block"));
    QVERIFY(at("2")->mode == CueMode::Block);
    // Follow the incoming timecode; the timeline's takes over, and back.
    QVERIFY(runs("timecode follow"));
    QVERIFY(st->cueList(list)->followTimecode && st->cueList(list)->timecodeClock == TimecodeClock::Incoming);
    QVERIFY(runs("timeline follow"));
    QVERIFY(st->cueList(list)->timecodeClock == TimecodeClock::Timeline);
    depth = st->undoDepth();
    QVERIFY(runs("timecode follow"));
    QVERIFY(st->cueList(list)->timecodeClock == TimecodeClock::Incoming);
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(runs("timecode follow off"));
    QVERIFY(!st->cueList(list)->followTimecode);
    QVERIFY(says("timecode follow 2", "timecode follow [off]"));
    QVERIFY(runs("timecode 00:00:10:00"));
    QCOMPARE(at("2")->timecode, 10000);
    // Notes: the list's, a song's, the cue's own words in quotes or not.
    QVERIFY(runs("note list \"Keep it dark\""));
    QCOMPARE(st->cueList(list)->note, QString("Keep it dark"));
    QVERIFY(runs("note list of props"));
    QCOMPARE(at("2")->note, QString("list of props"));
    QVERIFY(says("note song \"Cold open\"", "Select a song"));
    QVERIFY(says("numbering letters", "show.part.iteration"));
    depth = st->undoDepth();
    QVERIFY(runs("numbering show.part.iteration"));
    QVERIFY(st->numbering(m_ctx.production) == Numbering::ShowPartIteration);
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(run("numbering show.part.iteration").message.contains("already"));
    QVERIFY(runs("note song \"Cold open\""));
    QCOMPARE(st->cueList(list)->sections.count(), 1);
    QCOMPARE(st->cueList(list)->sections.first().note, QString("Cold open"));
    QVERIFY(runs("note song \"\""));
    // A production's name: the one selected, the one named; not a new one.
    QVERIFY(runs("production rename Spring Gala"));
    QCOMPARE(st->production(m_ctx.production)->name, QString("Spring Gala"));
    QVERIFY(runs("production \"Spring Gala\" rename \"Fall\""));
    QCOMPARE(st->productions().count(), 1);
    QVERIFY(says("production Winter rename Summer", "No production"));
    QVERIFY(says("production rename Fall", "already"));
    QCOMPARE(m_ctx.cue, at("2")->id);
}

void ShowTreeCues_Test::levelsAndHitsRenumberedTyped()
{
    ShowTreeController *st = m_doc->showTree();
    for (const char *n : { "1.0.2", "1.0.5", "1.0.5.1", "1.0.9", "2.0.4" })
        cue(n);
    select({ "1.0.5" });
    int depth = st->undoDepth();
    QVERIFY(runs("renumber level"));
    QCOMPARE(numbers(), QString("1.0.1 1.0.2 1.0.2.1 1.0.3 2.0.4"));
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(run("renumber level").message.contains("already"));
    QVERIFY(runs("renumber level from 10 step 5"));
    QCOMPARE(numbers(), QString("1.0.10 1.0.15 1.0.15.1 1.0.20 2.0.4"));
    QVERIFY(run("renumber level step 0").message.contains("renumber level"));
    // A cue's hits, with the cue or one of them selected.
    const quint32 at15 = at("1.0.15")->id;
    const quint32 a = st->addHit(HitScope::Cue, at15, "Stab"), b = st->addHit(HitScope::Cue, at15, "Ooh");
    m_hits.insert("Ooh", b);
    QVERIFY(st->setHitNumber(a, 4) && st->setHitNumber(b, 7));
    QVERIFY(runs("renumber hits"));
    QCOMPARE(st->cue(a)->hitNo, 1);
    QCOMPARE(st->cue(b)->hitNo, 2);
    QVERIFY(run("renumber hits").message.contains("already"));
    QVERIFY(st->undo());
    select({ "hit Ooh" });
    QVERIFY(runs("renumber hits"));
    QCOMPARE(st->cue(b)->hitNo, 2);
    m_ctx.list = st->listOfCue(at15)->id;
    select({ "1.0.10" });
    QVERIFY(run("renumber hits").message.contains("has no hits"));
}

void ShowTreeCues_Test::hitFoldersTyped()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1");
    select({ "1" });
    QVERIFY(run("hit folder Stings").message.contains("No hits yet"));
    QVERIFY(runs("hit \"Stab\""));
    const quint32 stab = m_ctx.cue, hits = m_ctx.list;
    const int depth = st->undoDepth();
    QVERIFY(runs("hit folder Stings"));
    QCOMPARE(st->lookFolders(hits), QStringList("Stings"));
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(m_ctx.cue, stab);
    QVERIFY(run("hit folder stings").message.contains("already"));
    QVERIFY(runs("hit \"Stab\" in \"Stings\""));
    QVERIFY(runs("hit folder Stings rename \"Big Stings\""));
    QCOMPARE(st->cue(stab)->folder, QString("Big Stings"));
    QVERIFY(run("hit folder Nowhere delete").message.contains("No folder"));
    QVERIFY(runs("hit folder Big Stings delete"));
    QCOMPARE(st->cue(stab)->folder, QString());
    QVERIFY(st->lookFolders(hits).isEmpty());
    // A hit of that very name is that hit.
    QVERIFY(runs("hit \"folder one\""));
    const quint32 named = m_ctx.cue;
    QVERIFY(runs("hit \"Stab\""));
    QVERIFY(runs("hit folder one"));
    QCOMPARE(m_ctx.cue, named);
}

void ShowTreeCues_Test::tabOffersThePageSettings()
{
    m_doc->monitorProperties()->addBlockingSet("Apron number");
    m_doc->crewCalls()->addStation("House");
    cue("1");
    cue("2");
    select({ "1" });
    auto offers = [&](const QString &head) {
        QStringList out;
        return m_cmd->candidates(head, m_ctx, &out) ? out : QStringList({ "(doesn't read)" });
    };
    QCOMPARE(offers("blocking"), QStringList({ "default", "track", "Apron number" }));
    QCOMPARE(offers("blocking Apron number"), QStringList({ "1", "2" }));
    QCOMPARE(offers("blocking Apron number 1"), QStringList({ "thru" }));
    QCOMPARE(offers("blocking Nowhere"), QStringList({ "(doesn't read)" }));
    QCOMPARE(offers("fast"), QStringList({ "off", "1", "2" }));
    QCOMPARE(offers("fast off"), QStringList({ "1", "2" }));
    QCOMPARE(offers("call"), QStringList({ "House" }));
    QCOMPARE(offers("call House"), QStringList({ "standby", "go", "none" }));
    QVERIFY(offers("bring").contains("Towers"));
    QVERIFY(offers("tidy").isEmpty());
    for (const char *w : { "blocking", "fast", "mix", "anchor", "venuefocus", "call", "override", "bring",
                           "starthere", "split", "merge", "cut", "tidy", "replay" })
    {
        QVERIFY2(ShowTreeCommand::word(w) != nullptr, w);
        QVERIFY2(ShowTreeCommand::showTreeOnlyWord(w), w);
    }
}

/****************************************************************************
 * The rule the other way round (UX-92): the mouse did it, the line says it
 ****************************************************************************/

void ShowTreeCues_Test::aShow()
{
    cue("1", { "Towers dimmer Full colour Blue", "Steps colour Red" });
    for (const char *n : { "2", "3", "4", "5", "6" })
        cue(n);
    ShowTreeCommand::Context ctx = m_ctx;
    ctx.cue = at("3")->id;
    QVERIFY(m_cmd->run("Cyc dimmer Half", ctx).ok);
    m_doc->monitorProperties()->addBlockingSet("Apron number");
    m_doc->showTree()->clearUndo();
}

QString ShowTreeCues_Test::saved() const
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.setAutoFormatting(true);
    w.writeStartElement("ShowTree");
    for (const Production &p : m_doc->showTree()->productions())
        saveXML(&w, p);
    w.writeEndElement();
    static const QRegularExpression known(" (ID|Collection|Chaser|Function|Unlinked)=\"\\d+\"");
    return QString::fromUtf8(xml).remove(known);
}

QString ShowTreeCues_Test::lineFor(const Does &does, const QStringList &numbers, bool *done)
{
    ShowTreeController *st = m_doc->showTree();
    QList<Production> before;
    int steps = 0;
    const QMetaObject::Connection c = connect(st, &ShowTreeController::edited, this,
                                              [&](const QList<Production> &was) {
        before = was;
        ++steps;
    });
    *done = does(*this, st);
    disconnect(c);
    if (steps != 1)
        qWarning() << steps << "undo steps";
    select(numbers);
    return m_cmd->typedChange(before, m_ctx);
}

void ShowTreeCues_Test::whatTheMouseDidHasItsLine_data()
{
    QTest::addColumn<QStringList>("selected");
    QTest::addColumn<Does>("does");
    QTest::addColumn<QString>("line");
    typedef ShowTreeCues_Test T;
    typedef ShowTreeController C;
    const QStringList run { "2", "3", "4" };
    auto ids = [](T &t, const QStringList &numbers) {
        QList<quint32> out;
        for (const QString &n : numbers)
            out << t.at(n)->id;
        return out;
    };
    auto target = [](T &t, const QString &name) {
        Target g;
        g.groups << t.m_groups.value(name);
        return g;
    };
    auto look = [](T &t, const QString &palette) {
        Look l;
        for (const QLCPalette *p : t.m_doc->palettes())
            if (p->name() == palette)
            {
                l.key = t.m_doc->showTree()->keyForPalette(p->id());
                l.palettes << p->id();
            }
        return l;
    };

    QTest::newRow("skip") << run << Does([=](T &t, C *st) { return st->setCuesSkipped(ids(t, run), true); })
                          << "skip 2 thru 4";
    QTest::newRow("one skipped") << QStringList("3") << Does([=](T &t, C *st) { return st->setCuesSkipped(ids(t, { "3" }), true); })
                                 << "skip 3";
    QTest::newRow("skip, apart") << QStringList({ "2", "5" })
                                 << Does([=](T &t, C *st) { return st->setCuesSkipped(ids(t, { "2", "5" }), true); })
                                 << "skip 2, 5";
    QTest::newRow("no black") << run << Does([=](T &t, C *st) { return st->setCuesNoMoveInBlack(ids(t, run), true); })
                              << "nomib 2 thru 4";
    QTest::newRow("needs work") << run << Does([=](T &t, C *st) { return st->setCuesNeedsWork(ids(t, run), true); })
                                << "needswork 2 thru 4";
    QTest::newRow("fast") << run << Does([=](T &t, C *st) { return st->setCuesFast(ids(t, run), true); })
                          << "fast 2 thru 4";
    QTest::newRow("venue focus") << QStringList("3")
                                 << Does([=](T &t, C *st) { return st->setCuesFocusCall(ids(t, { "3" }), true); })
                                 << "venuefocus 3";
    QTest::newRow("mix") << QStringList("3") << Does([](T &t, C *st) { return st->setCueMixOverlap(t.at("3")->id, true); })
                         << "mix 3";
    QTest::newRow("curve") << run << Does([=](T &t, C *st) { return st->setCuesFadeShape(ids(t, run), 1); })
                           << "curve smooth 2 thru 4";
    QTest::newRow("red text") << run << Does([=](T &t, C *st) { return st->setCuesColour(ids(t, run), "#112233"); })
                              << "textcolour #112233 2 thru 4";
    QTest::newRow("red list") << QStringList("3") << Does([](T &t, C *st) {
        return st->setListColour(t.m_ctx.list, textColours().first().hex);
    }) << QString("textcolour %1 list").arg(textColours().first().name.toLower());
    QTest::newRow("blocking") << run << Does([=](T &t, C *st) {
        return st->setCuesBlocking(ids(t, run), t.m_doc->monitorProperties()->blockingSets().last().id);
    }) << "blocking \"Apron number\" 2 thru 4";
    QTest::newRow("block") << QStringList("3") << Does([](T &t, C *st) { return st->setCueMode(t.at("3")->id, CueMode::Block); })
                           << "block 3";
    QTest::newRow("cue-only, several") << run << Does([=](T &t, C *st) {
        st->beginBatch("Cue mode");
        for (quint32 id : ids(t, run))
            st->setCueMode(id, CueMode::CueOnly);
        st->endBatch(true);
        return true;
    }) << "cueonly 2 thru 4";
    auto change = [](const char *number, const std::function<void(Cue &)> &how) {
        return Does([=](T &t, C *st) {
            Cue c = *t.at(number);
            how(c);
            return st->setCue(c);
        });
    };
    QTest::newRow("fade in") << QStringList("3") << change("3", [](Cue &c) { c.fadeIn = 1500; }) << "fade in 1.5 3";
    QTest::newRow("fade out") << QStringList("3") << change("3", [](Cue &c) { c.fadeOut = 250; }) << "fade out 0.25 3";
    QTest::newRow("both fades") << QStringList("3") << change("3", [](Cue &c) { c.fadeIn = c.fadeOut = 3000; }) << "fade 3 3";
    QTest::newRow("two fades") << QStringList("3") << change("3", [](Cue &c) { c.fadeIn = 1000; c.fadeOut = 4000; })
                               << "fade in 1 out 4 3";
    QTest::newRow("auto-follow") << QStringList("3") << change("3", [](Cue &c) { c.hold = 2000; }) << "hold 2 3";
    QTest::newRow("named") << QStringList("3") << change("3", [](Cue &c) { c.name = "Big chorus"; })
                           << "cue 3 rename \"Big chorus\"";
    QTest::newRow("timecode") << QStringList("3") << Does([](T &t, C *st) { return st->setCueTimecode(t.at("3")->id, 83000); })
                              << "timecode 00:01:23:00 3";
    QTest::newRow("called at") << QStringList("3") << Does([](T &t, C *st) { return st->setCueCalledAt(t.at("3")->id, 62500); })
                               << "called at 1:02.5 3";
    QTest::newRow("link") << QStringList("3") << Does([](T &t, C *st) {
        return st->setCueLink(t.at("3")->id, t.at("5")->id, Cue::LoopNone);
    }) << "link 5";
    QTest::newRow("loop") << QStringList("5") << Does([](T &t, C *st) {
        return st->setCueLink(t.at("4")->id, t.at("2")->id, 3);
    }) << "loop 2 thru 4 3";
    QTest::newRow("base") << QStringList("3") << Does([](T &t, C *st) { return st->setBaseCue(t.m_ctx.list, t.at("3")->id); })
                          << "base";
    QTest::newRow("list's black") << QStringList("3") << Does([](T &t, C *st) {
        return st->setListMoveInBlack(t.m_ctx.list, MoveInBlack::Off);
    }) << "mib off list";
    QTest::newRow("list plays on its own") << QStringList("3") << Does([](T &t, C *st) {
        return st->setListMode(t.m_ctx.list, ListMode::NonTracking);
    }) << "block list";
    QTest::newRow("list's note") << QStringList("3") << Does([](T &t, C *st) {
        return st->setListNote(t.m_ctx.list, "Keep it dark");
    }) << "note list \"Keep it dark\"";
    QTest::newRow("list follows timecode") << QStringList("3") << Does([](T &t, C *st) {
        return st->setListFollowTimecode(t.m_ctx.list, true);
    }) << "timecode follow";
    QTest::newRow("production renamed") << QStringList("3") << Does([](T &t, C *st) {
        return st->renameNode(t.m_ctx.production, "Spring Gala");
    }) << "production \"Fall\" rename \"Spring Gala\"";
    QTest::newRow("numbering") << QStringList("3") << Does([](T &t, C *st) {
        return st->setNumbering(t.m_ctx.production, Numbering::Hundreds);
    }) << "numbering hundreds";
    QTest::newRow("a first song") << QStringList("3") << Does([](T &t, C *st) {
        return st->addSection(t.m_ctx.list, "Finale") != invalidId();
    }) << "section \"Finale\"";
    QTest::newRow("list renamed") << QStringList("3") << Does([](T &t, C *st) {
        CueList l = *st->cueList(t.m_ctx.list);
        return t.m_cmd->run("list rename \"Act One\"", t.m_ctx).ok && l.name != st->cueList(l.id)->name;
    }) << "list \"Act 1\" rename \"Act One\"";

    // Looks and layers.
    QTest::newRow("a look picked") << QStringList("2") << Does([=](T &t, C *st) {
        return st->setTargetLook(t.at("2")->id, target(t, "Towers"), look(t, "Half"));
    }) << "Towers dimmer Half";
    QTest::newRow("a look changed") << QStringList("1") << Does([=](T &t, C *st) {
        return st->setLayerLook(t.at("1")->id, t.at("1")->layers.first().id, look(t, "Red"));
    }) << "Towers colour Red";
    QTest::newRow("a fader") << QStringList("1") << Does([=](T &t, C *st) {
        Look l;
        l.key = KeyDimmer;
        l.palettes << st->createInlinePalette(QLCPalette::Dimmer, { qRound(30 * 255 / 100.0) }, "30%");
        return st->setLayerLook(t.at("1")->id, t.at("1")->layers.first().id, l);
    }) << "Towers dimmer 30";
    QTest::newRow("a colour mixed") << QStringList("1") << Does([=](T &t, C *st) {
        Look l;
        l.key = KeyColour;
        l.palettes << st->createInlinePalette(QLCPalette::Color,
                                              { QLCPalette::colorToString(QColor("#33aa55"), QColor(Qt::black)) }, "Green");
        return st->setLayerLook(t.at("1")->id, t.at("1")->layers.first().id, l);
    }) << "Towers colour #33aa55";
    QTest::newRow("off here") << QStringList("1") << Does([=](T &t, C *st) {
        Look l;
        l.key = KeyDimmer;
        l.none = true;
        return st->setLayerLook(t.at("1")->id, t.at("1")->layers.first().id, l);
    }) << "Towers dimmer none";
    QTest::newRow("cleared") << QStringList("1") << Does([=](T &t, C *st) {
        Look l;
        l.key = KeyDimmer;
        return st->setLayerLook(t.at("1")->id, t.at("1")->layers.first().id, l);
    }) << "Towers dimmer clear";
    QTest::newRow("its own fade") << QStringList("1") << Does([=](T &t, C *st) {
        Look l = *t.at("1")->layers.first().look(KeyColour);
        l.fadeIn = l.fadeOut = 2000;
        l.delay = 500;
        return st->setLayerLook(t.at("1")->id, t.at("1")->layers.first().id, l);
    }) << "Towers colour fade 2 delay 0.5";
    QTest::newRow("a cue look") << QStringList("2") << Does([=](T &t, C *st) {
        return st->setCueLook(t.at("2")->id, look(t, "Blue"));
    }) << "cue look colour Blue";
    QTest::newRow("one look, several cues") << QStringList({ "2", "4" }) << Does([=](T &t, C *st) {
        // Cue 3 has the Cyc at Half between them.
        st->beginBatch("Look");
        st->setTargetLook(t.at("2")->id, target(t, "Cyc"), look(t, "Full"));
        st->setTargetLook(t.at("4")->id, target(t, "Cyc"), look(t, "Full"));
        st->endBatch(true);
        return true;
    }) << "Cyc dimmer Full";
    QTest::newRow("two layers dropped") << QStringList("4") << Does([=](T &t, C *st) {
        st->beginBatch("Drop");
        st->setTargetLook(t.at("4")->id, target(t, "Towers"), look(t, "Red"));
        st->setTargetLook(t.at("4")->id, target(t, "Cyc"), look(t, "Red"));
        st->endBatch(true);
        return true;
    }) << "Towers, Cyc colour Red";
    QTest::newRow("release") << QStringList("1") << Does([](T &t, C *st) {
        return st->setLayerRelease(t.at("1")->id, t.at("1")->layers.first().id, true);
    }) << "release Towers";
    QTest::newRow("a layer deleted") << QStringList("1") << Does([](T &t, C *st) {
        return st->removeLayer(t.at("1")->id, t.at("1")->layers.first().id);
    }) << "delete layer Towers";
    QTest::newRow("a group added") << QStringList("1") << Does([](T &t, C *st) {
        return st->addToLayer(t.at("1")->id, t.at("1")->layers.first().id, { t.m_groups.value("Cyc") }, {});
    }) << "add Cyc to Towers";

    // Cues.
    QTest::newRow("cues deleted") << QStringList("1") << Does([=](T &t, C *st) {
        st->beginBatch("Delete");
        for (quint32 id : ids(t, { "4", "5", "6" }))
            st->removeCue(id);
        st->endBatch(true);
        return true;
    }) << "delete 4 thru 6";
    QTest::newRow("dragged") << QStringList("1") << Does([](T &t, C *st) {
        return st->moveCues({ t.at("2")->id }, t.at("4")->id, true);
    }) << "move 2 after 4 points";
    QTest::newRow("two dragged") << QStringList("1") << Does([](T &t, C *st) {
        return st->moveCues({ t.at("4")->id, t.at("5")->id }, t.at("2")->id, false);
    }) << "move 4, 5 after 1 points";
    QTest::newRow("renumbered") << QStringList("1") << change("6", [](Cue &c) { c.number = "9"; }) << "renumber 6 to 9";
    QTest::newRow("a new cue") << QStringList("6") << Does([](T &t, C *st) { return st->addCue(t.m_ctx.list, 5, QString()) != 0; })
                               << "cue +";
    QTest::newRow("duplicated") << QStringList("3") << Does([](T &t, C *st) {
        return !st->pasteCues({ t.at("3")->id }, t.at("3")->id).isEmpty();
    }) << "dup points";
}

void ShowTreeCues_Test::whatTheMouseDidHasItsLine()
{
    QFETCH(QStringList, selected);
    QFETCH(Does, does);
    QFETCH(QString, line);
    aShow();
    sameByItsLine(does, selected, line);
}

void ShowTreeCues_Test::whatTheMouseDidToSongsAndHits_data()
{
    QTest::addColumn<QStringList>("selected");
    QTest::addColumn<Does>("does");
    QTest::addColumn<QString>("line");
    typedef ShowTreeCues_Test T;
    typedef ShowTreeController C;
    const QStringList three("3"), stab("hit Stab");
    auto song = [](T &t) { return t.m_doc->showTree()->sections(t.m_doc->showTree()->listOfCue(t.at("3")->id)->id).at(2); };
    QTest::newRow("a song renamed") << three << Does([=](T &t, C *st) {
        return st->setSectionName(t.m_ctx.list, song(t), "Third");
    }) << "section rename \"Third\"";
    QTest::newRow("a song's note") << three << Does([=](T &t, C *st) {
        return st->setSectionNote(t.m_ctx.list, song(t), "Cold open");
    }) << "note song \"Cold open\"";
    QTest::newRow("a new song") << three << Does([](T &t, C *st) {
        return st->addSection(t.m_ctx.list, "Finale") != invalidId();
    }) << "section \"Finale\"";
    QTest::newRow("a hit renamed") << stab << Does([](T &t, C *st) {
        return st->renameNode(t.m_hits.value("Stab"), "Big Stab");
    }) << "name \"Big Stab\"";
    QTest::newRow("a hit in a folder") << stab << Does([](T &t, C *st) {
        return st->setLookFolder({ t.m_hits.value("Stab") }, "Stings");
    }) << "hit \"Stab\" in \"Stings\"";
    QTest::newRow("a hit in a folder with none yet") << stab << Does([](T &t, C *st) {
        return st->setLookFolder({ t.m_hits.value("Stab") }, "Empty");
    }) << "hit \"Stab\" in \"Empty\"";
    QTest::newRow("a hit out of its folder") << QStringList("hit Ooh") << Does([](T &t, C *st) {
        return st->setLookFolder({ t.m_hits.value("Ooh") }, QString());
    }) << "hit \"Ooh\" in \"\"";
    QTest::newRow("a new folder") << stab << Does([](T &t, C *st) {
        return st->addLookFolder(st->looksSection(t.m_ctx.production), "Bumps");
    }) << "hit folder \"Bumps\"";
}

void ShowTreeCues_Test::whatTheMouseDidToSongsAndHits()
{
    QFETCH(QStringList, selected);
    QFETCH(Does, does);
    QFETCH(QString, line);
    aShow();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    m_hits.insert("Stab", st->addLook(m_ctx.production, "Stab"));
    m_hits.insert("Ooh", st->addLook(m_ctx.production, "Ooh", "Big"));
    QVERIFY(st->addLookFolder(st->looksSection(m_ctx.production), "Empty"));
    st->clearUndo();
    sameByItsLine(does, selected, line);
}

void ShowTreeCues_Test::sameByItsLine(const Does &does, const QStringList &selected, const QString &line)
{
    ShowTreeController *st = m_doc->showTree();
    bool done = false;
    const QString before = saved();
    const QString typed = lineFor(does, selected, &done);
    QVERIFY(done);
    QCOMPARE(typed, line);
    // Typed, it is the same show, in one undo step.
    const QString mouse = saved();
    QVERIFY(mouse != before);
    QVERIFY(st->undoShared());
    QCOMPARE(saved(), before);
    select(selected);
    const int steps = st->undoDepth();
    QVERIFY(runs(typed));
    QCOMPARE(saved(), mouse);
    QCOMPARE(st->undoDepth(), steps + 1);
}

void ShowTreeCues_Test::noLineWhereNoneSaysItAll_data()
{
    QTest::addColumn<QStringList>("selected");
    QTest::addColumn<Does>("does");
    typedef ShowTreeCues_Test T;
    typedef ShowTreeController C;
    QTest::newRow("two things at once") << QStringList("3") << Does([](T &t, C *st) {
        Cue c = *t.at("3");
        c.skip = true;
        c.fadeIn = 2000;
        return st->setCue(c);
    });
    QTest::newRow("not alike") << QStringList({ "2", "3" }) << Does([](T &t, C *st) {
        st->beginBatch("Fades");
        Cue a = *t.at("2"), b = *t.at("3");
        a.fadeIn = 1000;
        b.fadeIn = 2000;
        const bool ok = st->setCue(a) && st->setCue(b);
        st->endBatch(true);
        return ok;
    });
    QTest::newRow("nothing types it") << QStringList("3") << Does([](T &t, C *st) {
        return st->setCuesBurstLimit({ t.at("3")->id }, 5000);
    });
    QTest::newRow("typed, it would leave out the cues that track it") << QStringList({ "2", "3" }) << Does([](T &t, C *st) {
        Target steps;
        steps.groups << t.m_groups.value("Steps");
        Look half;
        half.key = KeyDimmer;
        for (const QLCPalette *p : t.m_doc->palettes())
            if (p->name() == "Half")
                half.palettes = { p->id() };
        st->beginBatch("Look");
        const bool ok = st->setTargetLook(t.at("2")->id, steps, half) && st->setTargetLook(t.at("3")->id, steps, half);
        st->endBatch(true);
        return ok;
    });
    QTest::newRow("a look in a cue not selected") << QStringList("3") << Does([](T &t, C *st) {
        return st->removeLayer(t.at("1")->id, t.at("1")->layers.first().id);
    });
}

void ShowTreeCues_Test::noLineWhereNoneSaysItAll()
{
    QFETCH(QStringList, selected);
    QFETCH(Does, does);
    aShow();
    bool done = false;
    const QString typed = lineFor(does, selected, &done);
    QVERIFY(done);
    QCOMPARE(typed, QString());
}

void ShowTreeCues_Test::whatAnEditReachedIsNotWhatItWasMadeOn()
{
    aShow();
    ShowTreeController *st = m_doc->showTree();
    auto reached = [&](const std::function<void()> &does) {
        const QList<Production> before = st->productions();
        does();
        QStringList out;
        for (quint32 id : m_cmd->cuesReached(before, st->lastBakeChanged()))
            out << st->cueNumber(*st->listOfCue(id), st->listOfCue(id)->indexOf(id));
        return out.join(QLatin1Char(' '));
    };
    auto run = [&](const QString &line) {
        ShowTreeCommand::Context ctx = m_ctx;
        ctx.cue = at("1")->id;
        const ShowTreeCommand::Result r = m_cmd->run(line, ctx);
        QVERIFY2(r.ok, qPrintable(line + ": " + r.message));
    };
    // Cue 1's Towers track to the end of the list.
    QCOMPARE(reached([&]() { run("Towers colour Red"); }), QString("2 3 4 5 6"));
    QVERIFY(st->lastBakeChanged().contains(at("1")->id));       // it changed, and is the one edited
    // Several named in one line: 3 and 4 only track what it set in 2, so the
    // line has to say they were meant.
    QCOMPARE(reached([&]() { run("cue 2 thru 4 Towers colour Blue"); }), QString("3 4 5 6"));
    QCOMPARE(m_cmd->namedCues(), QList<quint32>({ at("2")->id, at("3")->id, at("4")->id }));
    // Nothing tracks from the last one.
    QCOMPARE(reached([&]() { run("cue 6 Towers colour Red"); }), QString());
    QVERIFY(m_cmd->namedCues().isEmpty());
    // A cue made, and one deleted, are not cues that changed.
    QCOMPARE(reached([&]() { run("cue + Extra"); }), QString());
    QCOMPARE(reached([&]() { run("delete 6"); }), QString());
    // Undone: 2 is put back, and those after it track the red again.
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QCOMPARE(reached([&]() { QVERIFY(st->undo()); }), QString("3 4 5 6"));
}

QTEST_MAIN(ShowTreeCues_Test)
