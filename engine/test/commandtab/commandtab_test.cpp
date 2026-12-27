/*
  Q Light Controller Plus
  commandtab_test.cpp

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

#include <QtTest>

#include "../common/resource_paths.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "showtreecontroller.h"
#include "commandform.h"
#include "fixturegroup.h"
#include "stagetarget.h"
#include "paletteops.h"
#include "qlcpalette.h"
#include "crewcalls.h"
#include "fixture.h"
#include "qlcfile.h"
#include "scene.h"
#include "doc.h"

#include "commandtab_test.h"

using namespace ShowTree;
using Cmd = ShowTreeCommand;

quint32 CommandTab_Test::palette(int type, const QString &name, const QString &value)
{
    QLCPalette *p = new QLCPalette(QLCPalette::PaletteType(type), m_doc);
    p->setName(name);
    if (!value.isEmpty())
        p->setValue(type == QLCPalette::Dimmer ? QVariant(value.toInt())
                                               : QVariant(QLCPalette::colorToString(QColor(value), QColor())));
    m_doc->addPalette(p);
    return p->id();
}

quint32 CommandTab_Test::group(const QString &name, const QList<quint32> &fixtures)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (quint32 f : fixtures)
        g->assignFixture(f);
    return g->id();
}

/* One show for every test: nothing here changes it. */
void CommandTab_Test::initTestCase()
{
    m_doc = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir));
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Chauvet", "MiN Spot RGBW");
    QVERIFY(def != nullptr);
    for (int i = 0; i < 12; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        if (i < 6)
        {
            f->setName(QString("Dim %1").arg(i + 1));
            f->setChannels(1);
        }
        else
        {
            f->setName(QString("Spot %1").arg(i - 5));
            f->setFixtureDefinition(def, def->modes().first());
        }
        f->setAddress(quint32(i * 32));
        QVERIFY(m_doc->addFixture(f));
        (i < 6 ? m_dims : m_movers) << f->id();
    }
    m_towers = group("Towers", { m_movers[0], m_movers[1] });
    m_steps = group("Steps", { m_movers[2] });
    group("USTs", { m_movers[3] });
    group("Cyc", { m_movers[4] });
    group("Truss Wash", { m_movers[5] });
    m_doc->fixtureGroup(group("House", { m_dims[0] }))->setPath("Front");
    for (const char *g : { "US", "SL", "SR" })
        group(g, { m_dims[1] });
    m_blue = palette(QLCPalette::Color, "Blue", "#0000ff");
    m_red = palette(QLCPalette::Color, "Red", "#ff0000");
    m_navy = palette(QLCPalette::Color, "Navy", "#000080");
    palette(QLCPalette::Color, "Amber", "#ffb000");
    palette(QLCPalette::Dimmer, "Full", "255");
    palette(QLCPalette::Dimmer, "Half", "128");
    palette(QLCPalette::Effect, "Sinelon");
    palette(QLCPalette::Gobo, "Breakup");
    palette(QLCPalette::Formation, "Pairs crossed");
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *edge = mp->addStageTarget();
    edge->setName("DS-Edge");
    edge->makeLine();
    mp->addStageTarget()->setName("Announcer");
    mp->addBlockingSet("Apron number");
    m_doc->crewCalls()->addStation("House");
    Scene *haze = new Scene(m_doc);
    haze->setName("Haze");
    m_doc->addFunction(haze);

    ShowTreeController *st = m_doc->showTree();
    st->aimPaletteFor(edge->id());                  // "Aim DS-Edge"
    m_ctx.production = st->addProduction("Corporate Gig");
    m_ctx.list = st->addCueList(m_ctx.production, "01-Opener", ListMode::Tracking);
    st->addCueList(m_ctx.production, "02-Finale", ListMode::Tracking);
    m_setup = st->addCueNumbered(m_ctx.list, "0.0.3", "Setup");
    m_verse = st->addCueNumbered(m_ctx.list, "1.0.1", "Verse");
    m_chorus = st->addCueNumbered(m_ctx.list, "1.0.2", "Chorus");
    st->addCueNumbered(m_ctx.list, "1.0.10", "Verse Two");
    // The song of 1.0.1, for `copy song`.
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    const QList<Section> songs = st->sections(m_ctx.list);
    QVERIFY(songs.count() > 1 && st->setSectionName(m_ctx.list, songs.at(1), "Opener"));
    m_ctx.cue = m_setup;
    m_cmd = new ShowTreeCommand(m_doc, st);
    for (const char *line : { "Steps colour Red", "Towers colour Blue dimmer Full", "USTs dimmer 45" })
        QVERIFY2(m_cmd->run(line, m_ctx).ok, line);
    m_ctx.cue = m_verse;
    QVERIFY(m_cmd->run("Cyc colour Navy", m_ctx).ok);
    // Reusables for `use`: a layer BackStage, a cue Walk-in.
    Target us;
    us.groups << m_doc->fixtureGroups().at(6)->id();
    st->makeLayerReusable(m_chorus, st->addLayer(m_chorus, us), "BackStage");
    const quint32 walk = st->addCueNumbered(m_ctx.list, "9.0.0", "Walk-in");
    st->makeCueReusable(walk);
    st->removeCue(walk);
}

void CommandTab_Test::cleanupTestCase()
{
    delete m_cmd;
    delete m_doc;
}

QStringList CommandTab_Test::names(const QString &line, int most) const
{
    QStringList out;
    for (const Cmd::Choice &c : m_cmd->offer(line, m_ctx).choices.mid(0, most))
        out << c.name;
    return out;
}

QString CommandTab_Test::meaning(const QString &line, const QString &name) const
{
    for (const Cmd::Choice &c : m_cmd->offer(line, m_ctx).choices)
        if (c.name == name)
            return c.meaning;
    return QStringLiteral("(not offered)");
}

void CommandTab_Test::aFormSaysWhatComesNext_data()
{
    QTest::addColumn<QString>("form");
    QTest::addColumn<QString>("head");
    QTest::addColumn<QString>("next");              // "-": the line doesn't read

    const QString copy = "copy cue <cue> to <cue> | copy layer <groups> to <cue> [thru <cue>]";
    QTest::newRow("start") << copy << "copy " << "cue layer";
    QTest::newRow("slot") << copy << "copy cue " << "<cue>";
    QTest::newRow("then a word") << copy << "copy cue 1.0 " << "to";
    QTest::newRow("last slot") << copy << "copy cue 1.0 to " << "<cue>";
    QTest::newRow("all said") << copy << "copy cue 1.0 to 2.0" << "";
    QTest::newRow("too much") << copy << "copy cue 1.0 to 2.0 more" << "-";
    QTest::newRow("names, several") << copy << "copy layer Tops Back Row " << "to <groups>";
    QTest::newRow("names joined") << copy << "copy layer Tops + " << "<groups>";
    QTest::newRow("no such name") << copy << "copy layer Nobody " << "-";
    QTest::newRow("may be left out") << copy << "copy layer Tops to 1.0 " << "thru";
    QTest::newRow("in any case") << copy << "COPY Cue 1.0 TO " << "<cue>";
    QTest::newRow("other word") << copy << "paste " << "-";
    const QString cues = "skip [<cue> [thru <cue>]] [, <cue>…]";
    QTest::newRow("comma") << cues << "skip 1.0, " << "<cue>";
    QTest::newRow("comma again") << cues << "skip 1.0, 2.0, 3.0,4.0 thru " << "-";
    QTest::newRow("thru") << cues << "skip 1.0 " << "thru";
    const QString hold = "hold <seconds> | hold go -- then [<cue>]";
    QTest::newRow("either") << hold << "hold " << "go <seconds>";
    QTest::newRow("then, after a value") << hold << "hold 2.5 " << "<cue>";
    QTest::newRow("then, after a word") << hold << "hold go " << "<cue>";
    QTest::newRow("a value has a number") << hold << "hold on " << "-";
    const QString target = "target <groups> to <cue> | home | off stage";
    QTest::newRow("in place of the last") << target << "target Tops to " << "home off <cue>";
    QTest::newRow("two words") << target << "target Tops to off " << "stage";
    const QString mode = "mode a|b|c [list]";
    QTest::newRow("one of") << mode << "mode " << "a b c";
    QTest::newRow("after one of") << mode << "mode b " << "list";
    const QString name = "folder \"name\" [in <groups>] rename <new name>";
    QTest::newRow("a name typed") << name << "folder " << "<\"name\">";
    QTest::newRow("a name of several words") << name << "folder Song One " << "in rename";
    QTest::newRow("a name in quotes") << name << "folder \"Song in\" " << "in rename";
    QTest::newRow("looks") << "cue <cue> <attribute> <value>…" << "cue 1.0 colour " << "looks@8";
    QTest::newRow("alias") << "wb [<cue>]" << "bench " << "<cue>";
}

void CommandTab_Test::aFormSaysWhatComesNext()
{
    QFETCH(QString, form);
    QFETCH(QString, head);
    QFETCH(QString, next);
    const CommandForm f(form, form.section(' ', 0, 0), form.startsWith("wb") ? QStringList({ "bench" }) : QStringList());
    QVERIFY(f.isValid());
    auto fits = [](const QString &slot) {
        CommandForm::Slot s;
        s.listed = slot == "cue" || slot == "groups";
        s.free = slot != "groups";
        s.names = slot == "cue" ? QStringList({ "1.0", "2.0" }) : slot == "groups" ? QStringList({ "Tops", "Back", "Back Row" })
                                                                                   : QStringList();
        return s;
    };
    QString looks;
    CommandForm::Next n;
    const bool reads = f.read(head, fits, [&looks](int at) { looks = QString("looks@%1").arg(at); return true; }, &n);
    QStringList got = n.words;
    got.sort();
    n.places.sort();
    for (const QString &p : n.places)
        got << "<" + p + ">";
    if (!looks.isEmpty())
        got << looks;
    QCOMPARE(reads ? got.join(' ') : QString("-"), next);
}

/* Under the choices stands how the command goes on: the ways to say it that
   what is typed leaves open. */
void CommandTab_Test::onlyTheWaysThatStillFit()
{
    auto ways = [this](const char *line) { return m_cmd->offer(line, m_ctx).syntax; };
    const QString all = Cmd::word("hold")->syntax;
    QVERIFY(all.contains("hold go") && all.contains("<seconds>"));
    QVERIFY2(ways("hold ").contains("hold go") && ways("hold ").contains("hold <seconds>"), qPrintable(ways("hold ")));
    QVERIFY2(ways("hold go ").startsWith("hold go") && !ways("hold go ").contains("<seconds>"), qPrintable(ways("hold go ")));
    QVERIFY2(!ways("copy layer ").contains("copy cue"), qPrintable(ways("copy layer ")));
    QVERIFY2(ways("copy layer ").contains("copy layer <layer>"), qPrintable(ways("copy layer ")));
    // A look's word has one form: its own.
    QCOMPARE(ways("Towers dimmer "), Cmd::word("dimmer")->syntax);

    // Written back as it was read.
    CommandForm::Next n;
    const QString form = "fade [in|out] <seconds> [<cue> [thru <cue>]] [, <cue>…]";
    QVERIFY(CommandForm(form, "fade", {}).read("fade ", [](const QString &) { return CommandForm::Slot(); },
                                               [](int) { return false; }, &n));
    QCOMPARE(n.forms, QStringList({ form }));
}

/* A word added to the table without a form Tab can read, a slot nobody
   lists, or an example that goes another way than its form: fails here. */
void CommandTab_Test::everyCommandCompletes()
{
    // Two cues: a layer carried in is `untrack`'s, one of the cue's own the others'.
    QStringList show, palettes;
    QVERIFY(m_cmd->candidates("add ", m_ctx, &show) && m_cmd->candidates("Towers colour ", m_ctx, &palettes));
    show += palettes;
    QStringList bad;
    int walked = 0;
    for (const Cmd::Word &w : Cmd::words())
    {
        for (const QString &example : w.examples)
        {
            int i = 0;
            while (i < example.length())
            {
                const QString head = example.left(i);
                const QString rest = example.mid(i);
                const bool quoted = rest.startsWith('"');
                const QString word = quoted ? rest.mid(1).section('"', 0, 0) : rest.section(' ', 0, 0).remove(',');
                // Offered: the longest name that goes on so.
                int length = 0;
                Cmd::Offer best;
                for (quint32 cue : { m_setup, m_verse })
                {
                    Cmd::Context ctx = m_ctx;
                    ctx.cue = cue;
                    if (example.startsWith("release on"))
                        ctx.layers << qMakePair(cue, m_doc->showTree()->cue(cue)->layers.first().id);
                    const Cmd::Offer o = m_cmd->offer(head, ctx);
                    if (!o.reads)
                        continue;
                    best = o;
                    for (const Cmd::Choice &c : o.choices)
                        if ((quoted ? word : rest).startsWith(c.name, Qt::CaseInsensitive)
                            && (quoted || rest.length() == c.name.length() || QString(" ,+").contains(rest.at(c.name.length()))))
                            length = qMax(length, int(c.name.length()) + (quoted ? 2 : 0));
                }
                const bool named = show.contains(word, Qt::CaseInsensitive);
                const bool number = !word.isEmpty() && word.at(0).isDigit()
                                    && std::any_of(best.choices.begin(), best.choices.end(),
                                                   [](const Cmd::Choice &c) { return c.kind == Cmd::CueChoice; });
                if (!best.reads)
                    bad << QString("%1: “%2” doesn't read, so nothing completes after it (example “%3”)")
                               .arg(w.word, head, example);
                else if (best.typeIn == "the text")
                    break;                          // all the rest is
                else if (length == 0 && word != "clear" // offered where there is a value to clear
                         && ((named && !quoted) || (best.typeIn.isEmpty() && !number)))
                    bad << QString("%1: “%2” isn't offered after “%3” (example “%4”)").arg(w.word, word, head, example);
                if (!best.reads)
                    break;
                i += length > 0 ? length : int(word.length()) + (quoted ? 2 : 0);
                while (i < example.length() && QString(" ,+").contains(example.at(i)))
                    ++i;
                ++walked;
            }
        }
    }
    QVERIFY2(bad.isEmpty(), qPrintable(bad.join('\n')));
    QVERIFY(walked > 200);
}

void CommandTab_Test::theSelectedCueComesFirst()
{
    // Cue 1.0.1: Cyc is its own; Steps, Towers and USTs are carried in.
    m_ctx.cue = m_verse;
    QStringList first = names(QString(), 4);
    std::sort(first.begin(), first.end());
    QCOMPARE(first, QStringList({ "Cyc", "Steps", "Towers", "USTs" }));
    QCOMPARE(meaning(QString(), "Cyc"), QString("Colour Navy"));
    QCOMPARE(meaning(QString(), "Towers"), QString("Colour Blue, Dimmer Full (from 0.0.3)"));
    // Then what is typed every day, before the other groups and words.
    QCOMPARE(names(QString(), 7).mid(4), QStringList({ "cue", "record", "copy" }));
    QCOMPARE(names("T", 1), QStringList({ "Towers" }));
    QVERIFY(names("T").contains("Truss Wash"));

    // Only its own where only they can go.
    QCOMPARE(names("delete layer "), QStringList({ "Cyc" }));
    QStringList carried = names("untrack ");
    std::sort(carried.begin(), carried.end());
    QCOMPARE(carried, QStringList({ "Steps", "Towers", "USTs" }));
    QCOMPARE(names("release ").count(), 4);
    QVERIFY(names("release House").isEmpty());
    // Named once is enough.
    QVERIFY(!names("release Towers, ").contains("Towers"));
}

void CommandTab_Test::attributesFollowLights()
{
    m_ctx.cue = m_verse;
    const Cmd::Offer o = m_cmd->offer("Towers ", m_ctx);
    QCOMPARE(o.choices.at(0).name, QString("colour"));
    QCOMPARE(o.choices.at(0).kind, Cmd::AttributeChoice);
    QCOMPARE(o.choices.at(0).meaning, QString("now Blue"));
    QCOMPARE(o.choices.at(1).name, QString("dimmer"));
    QVERIFY(o.word != nullptr && o.word->word == "layer");      // how the line goes on
    // One it has a value for already comes later; one the lights haven't, last.
    const QStringList after = names("Towers colour Blue ");
    QCOMPARE(after.first(), QString("dimmer"));
    QVERIFY(after.indexOf("colour") > after.indexOf("position"));
    QCOMPARE(meaning("House ", "colour"), QString("these lights have none"));
    QCOMPARE(names("House ", 1), QStringList({ "dimmer" }));
    // "c" after lights is colour, though a group begins so too.
    QCOMPARE(m_cmd->complete("Towers c", m_ctx), QString("Towers colour "));
    QCOMPARE(m_cmd->complete("Towers cy", m_ctx), QString("Towers Cyc "));
    // What it takes that no list has.
    QCOMPARE(m_cmd->offer("Towers dimmer ", m_ctx).typeIn, QString("a level, 0 to 100"));
}

void CommandTab_Test::palettesPickedLatelyComeFirst()
{
    m_ctx.cue = m_verse;
    m_ctx.recentPalettes.clear();
    // Those this cue list uses, then the rest; none and clear last.
    QStringList c = names("Towers colour ");
    QCOMPARE(c.mid(0, 4), QStringList({ "Blue", "Navy", "Red", "Amber" }));
    QCOMPARE(meaning("Towers colour ", "Blue"), QString("on it now · #0000ff"));
    QCOMPARE(c.last(), QString("none"));                    // carried in: nothing of its own to clear
    m_ctx.recentPalettes = { m_red, m_navy };
    c = names("Towers colour ");
    QCOMPARE(c.mid(0, 4), QStringList({ "Red", "Navy", "Blue", "Amber" }));
    m_ctx.recentPalettes.clear();
    // Of the kind asked for only.
    QVERIFY(!names("Towers dimmer ").contains("Blue"));
    QCOMPARE(meaning("Towers dimmer ", "Half"), QString("50%"));
}

void CommandTab_Test::cuesInOrderWithTheirNames()
{
    // From the selected one on, as the list has them: not 1.0.10 before 1.0.2.
    m_ctx.cue = m_verse;
    QCOMPARE(names("fade 3 "), QStringList({ "1.0.1", "1.0.2", "1.0.10", "0.0.3" }));
    QVERIFY(meaning("fade 3 ", "1.0.2").startsWith("Chorus"));
    QVERIFY(meaning("fade 3 ", "1.0.1").endsWith("selected"));
    // To a later one.
    QCOMPARE(names("fade 3 1.0.1 thru "), QStringList({ "1.0.2", "1.0.10" }));
    // By its name.
    QCOMPARE(names("cue verse"), QStringList({ "1.0.1", "1.0.10" }));
    QCOMPARE(m_cmd->complete("cue chor", m_ctx), QString("cue 1.0.2 "));
    QCOMPARE(m_cmd->offer("cue ", m_ctx).typeIn, QString("a new cue's number"));
}

void CommandTab_Test::aLookForWhatIsSelected()
{
    m_ctx.cue = m_setup;
    QStringList next;
    QVERIFY(!m_cmd->candidates("colour ", m_ctx, &next));   // nothing selected: not a line
    const Cue *cue = m_doc->showTree()->cue(m_setup);
    for (const Layer &l : cue->layers)
        if (l.target.groups.contains(m_towers))
            m_ctx.layers << qMakePair(m_setup, l.id);
    QCOMPARE(m_ctx.layers.count(), 1);
    QCOMPARE(names(QString(), 2), QStringList({ "colour", "dimmer" }));
    QCOMPARE(meaning(QString(), "colour"), QString("now Blue"));
    QCOMPARE(m_cmd->complete("colour Na", m_ctx), QString("colour Navy "));
    QCOMPARE(m_cmd->complete("colour Navy dim", m_ctx), QString("colour Navy dimmer "));
    QVERIFY(names("release ").contains("on"));
    m_ctx.layers.clear();
    QVERIFY(!names("release ").contains("on"));

    // Build: the scene loaded; no cue words, no none.
    Cmd::BuildEdit edit;
    m_ctx.build = &edit;
    QCOMPARE(names(QString(), 2), QStringList({ "colour", "dimmer" }));
    QCOMPARE(m_cmd->complete("colour Na", m_ctx), QString("colour Navy "));
    QVERIFY(!names(QString()).contains("record"));
    QVERIFY(!names("Towers colour ").contains("none"));
    m_ctx.build = nullptr;
    m_ctx.cue = m_verse;
}

void CommandTab_Test::aNameByAnyWordOrASlip()
{
    m_ctx.cue = m_verse;
    QCOMPARE(names("wash"), QStringList({ "Truss Wash" }));
    QCOMPARE(m_cmd->complete("wash", m_ctx), QString("Truss Wash "));
    QCOMPARE(names("twoers"), QStringList({ "Towers" }));   // two keys the wrong way round
    QCOMPARE(m_cmd->complete("Towers colour nvay", m_ctx), QString("Towers colour Navy "));
    // A group is found by its folder; by its own name it is there once.
    QCOMPARE(names("Fron"), QStringList({ "Front/House" }));
    QCOMPARE(names("Hous"), QStringList({ "House" }));
    // What is typed right is never "put right".
    QVERIFY(names("xyzzy").isEmpty());
    QCOMPARE(m_cmd->complete("xyzzy", m_ctx), QString("xyzzy"));
    // The word is over: what comes next, not a name that goes on from it.
    QVERIFY(names("undo ").isEmpty());
}

void CommandTab_Test::tabGoesRoundBothWays()
{
    m_ctx.cue = m_verse;
    QStringList options;
    int current = -2;
    QCOMPARE(m_cmd->tab("record ", m_ctx, &options, &current), QString("record "));
    QCOMPARE(options, QStringList({ "selected", "running", "lit" }));
    QCOMPARE(current, -1);
    QCOMPARE(m_cmd->tab("record ", m_ctx, &options, &current), QString("record selected"));
    QCOMPARE(m_cmd->tab("record selected", m_ctx, &options, &current), QString("record running"));
    QCOMPARE(m_cmd->tab("record running", m_ctx, &options, &current, -1), QString("record selected"));
    QCOMPARE(m_cmd->tab("record selected", m_ctx, &options, &current, -1), QString("record lit"));
    QCOMPARE(current, 2);
    QCOMPARE(m_cmd->tabOffer().choices.at(2).meaning, QString("Everything lit now, as a new cue"));
}

void CommandTab_Test::aClickPutsItsNameIn()
{
    m_ctx.cue = m_verse;
    QCOMPARE(m_cmd->placed("fade 3 ", Cmd::CueChoice, m_chorus, m_ctx), QString("fade 3 1.0.2 "));
    QCOMPARE(m_cmd->placed("fade 3", Cmd::CueChoice, m_chorus, m_ctx), QString("fade 3 1.0.2 "));
    // In place of the word half typed.
    QCOMPARE(m_cmd->placed("fade 3 1.0.1 thru 1.", Cmd::CueChoice, m_chorus, m_ctx), QString("fade 3 1.0.1 thru 1.0.2 "));
    QCOMPARE(m_cmd->placed("Towers colour ", Cmd::PaletteChoice, m_blue, m_ctx), QString("Towers colour Blue "));
    QCOMPARE(m_cmd->placed("Towers ", Cmd::GroupChoice, m_steps, m_ctx), QString("Towers Steps "));
    QCOMPARE(m_cmd->placed("in", Cmd::CueChoice, m_chorus, m_ctx), QString());
    // It can't stand there: nothing.
    QCOMPARE(m_cmd->placed("Towers dimmer ", Cmd::PaletteChoice, m_blue, m_ctx), QString());
    QCOMPARE(m_cmd->placed("fade 3 1.0.1 thru ", Cmd::CueChoice, m_setup, m_ctx), QString());
    QCOMPARE(m_cmd->placed("fade 3 ", Cmd::GroupChoice, m_towers, m_ctx), QString());
    QCOMPARE(m_cmd->placed("record ", Cmd::CueChoice, m_chorus, m_ctx), QString());
}

QTEST_GUILESS_MAIN(CommandTab_Test)
