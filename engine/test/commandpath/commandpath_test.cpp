/*
  Q Light Controller Plus
  commandpath_test.cpp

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

#include "showtreecontroller.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

#include "commandpath_test.h"

using namespace ShowTree;
using Cmd = ShowTreeCommand;

QString CommandPath_Test::tree() const
{
    QString xml;
    QXmlStreamWriter out(&xml);
    m_st->saveXML(&out);
    return xml.remove(QRegularExpression("NextId=\"\\d+\""));     // counts on through an undo
}

/* /Fall/Set 1: Preshow (0), Thriller (1), AC/DC (2), 3 with no name.
   /Fall/Set 2: Encore (1). /Spring/Songs: another Encore (1). */
void CommandPath_Test::init()
{
    m_doc = new Doc(this);
    for (const char *name : { "Towers", "Cyc" })
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(name + QStringLiteral(" 1"));
        f->setChannels(4);
        f->setAddress(m_doc->fixtures().count() * 8);
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(QColor(Qt::blue), QColor(Qt::black)));
    m_doc->addPalette(blue);
    m_st = m_doc->showTree();
    m_cmd = new ShowTreeCommand(m_doc, m_st);
    m_ctx = Cmd::Context();
    m_fall = m_st->addProduction("Fall", Numbering::ShowPartIteration);
    m_set1 = m_st->addCueList(m_fall, "Set 1", ListMode::Tracking);
    m_set2 = m_st->addCueList(m_fall, "Set 2", ListMode::Tracking);
    for (const char *n : { "0.0.1", "0.0.2", "1.0.1", "1.0.2", "1.1.3", "1.2.3", "1.2.5", "2.0.1", "2.0.7", "3.0.0", "3.0.1" })
        m_st->addCueNumbered(m_set1, n, QString());
    const QStringList songs { "Preshow", "Thriller", "AC/DC" };
    for (int i = 0; i < songs.count(); ++i)
        QVERIFY(m_st->setSectionName(m_set1, m_st->sections(m_set1).at(i), songs.at(i)));
    m_st->addCueNumbered(m_set2, "1.0.1", "Bow");
    QVERIFY(m_st->setSectionName(m_set2, m_st->sections(m_set2).first(), "Encore"));
    const quint32 spring = m_st->addProduction("Spring", Numbering::ShowPartIteration);
    const quint32 other = m_st->addCueList(spring, "Songs", ListMode::Tracking);
    m_st->addCueNumbered(other, "1.0.1", QString());
    QVERIFY(m_st->setSectionName(other, m_st->sections(other).first(), "Encore"));
    m_ctx.top = true;
}

void CommandPath_Test::cleanup()
{
    delete m_cmd;
    delete m_doc;
}

Cmd::Result CommandPath_Test::go(const QString &line)
{
    const Cmd::Result r = m_cmd->run(line, m_ctx);
    if (r.ok && !r.keepSelection)
        m_ctx = r.context;
    return r;
}

void CommandPath_Test::at(const QString &path)
{
    const Cmd::Result r = go("cd " + path);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(here(), path);
}

QString CommandPath_Test::cueHere() const
{
    const CueList *l = m_st->listOfCue(m_ctx.cue);
    return l == nullptr ? QString() : m_st->cueNumber(*l, l->indexOf(m_ctx.cue));
}

/* Thriller: Verse, Chorus and one called as a song is; AC/DC: another Chorus. */
void CommandPath_Test::nameCues()
{
    const QList<QPair<QString, QString>> names { { "1.0.2", "Verse" }, { "1.1.3", "Chorus" }, { "1.2.5", "Preshow" },
                                                 { "2.0.1", "Big Finish" }, { "2.0.7", "Chorus" } };
    for (const auto &n : names)
        QVERIFY(m_st->renameNode(cueOf(n.first), n.second));
}

quint32 CommandPath_Test::layerOn(const QString &number, const QString &group, const QString &name)
{
    Target t;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == group)
            t.groups << g->id();
    return m_st->addLayer(cueOf(number), t, name);
}

quint32 CommandPath_Test::cueOf(const QString &number) const
{
    const CueList *l = m_st->cueList(m_set1);
    const int i = indexOfNumber(*l, number);
    return i < 0 ? invalidId() : l->cues.at(i).id;
}

QStringList CommandPath_Test::numbers() const
{
    QStringList out;
    const CueList *l = m_st->cueList(m_set1);
    for (int i = 0; i < l->cues.count(); ++i)
        out << m_st->cueNumber(*l, i);
    return out;
}

QStringList CommandPath_Test::names(const QString &line) const
{
    QStringList out;
    for (const Cmd::Choice &c : m_cmd->offer(line, m_ctx).choices)
        out << c.name;
    return out;
}

QString CommandPath_Test::completed(const QString &line)
{
    return m_cmd->complete(line, m_ctx);
}

/****************************************************************************
 * The place
 ****************************************************************************/

void CommandPath_Test::thePathIsWhatIsSelected()
{
    QCOMPARE(here(), QString("/"));
    m_ctx.top = false;
    m_ctx.production = m_fall;
    QCOMPARE(here(), QString("/Fall"));
    m_ctx.list = m_set1;
    QCOMPARE(here(), QString("/Fall/Set 1"));
    m_ctx.section = "3";                            // its row: no name, its number
    QCOMPARE(here(), QString("/Fall/Set 1/3"));
    m_ctx.section = "1";
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    m_ctx.section = "77";                           // gone since
    QCOMPARE(here(), QString("/Fall/Set 1"));
    m_ctx.section.clear();
    // A cue, in its song, by the number of its row.
    m_ctx.cue = cueOf("2.0.1");
    QCOMPARE(here(), QString("/Fall/Set 1/AC/DC/2.0.1"));
    // A sub-cue has its cue's number in its own.
    QVERIFY(go("sub \"Hit\"").ok);
    QVERIFY(m_st->isSubCue(m_ctx.cue));
    QCOMPARE(here(), QString("/Fall/Set 1/AC/DC/2.0.1.S1"));

    // A hit: where it fires.
    const quint32 cues = m_st->addHit(HitScope::Cue, cueOf("1.0.2"), "Boom");
    const quint32 lists = m_st->addHit(HitScope::List, m_set2, "Clap");
    const quint32 shows = m_st->addHit(HitScope::Production, m_fall, "Blackout");
    m_ctx.list = m_st->looksSection(m_fall);
    const quint32 anywhere = m_st->addHit(HitScope::Global, invalidId(), "Whistle");
    m_ctx.cue = cues;
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2.H1"));
    m_ctx.cue = lists;
    QCOMPARE(here(), QString("/Fall/Set 2/Clap"));
    m_ctx.cue = shows;
    QCOMPARE(here(), QString("/Fall/Hits/Blackout"));
    m_ctx.cue = anywhere;
    QCOMPARE(here(), QString("/Whistle"));

    // Two songs of one name are told apart by their numbers.
    QVERIFY(m_st->setSectionName(m_set1, m_st->sections(m_set1).at(2), "Thriller"));
    m_ctx = Cmd::Context();
    m_ctx.list = m_set1;
    m_ctx.section = "2";
    QCOMPARE(here(), QString("/Fall/Set 1/2 — Thriller"));
    at(here());
}

void CommandPath_Test::layersAndSeveralRows()
{
    const quint32 towers = layerOn("1.0.2", "Towers"), cyc = layerOn("1.0.2", "Cyc", "Sky");
    const quint32 other = layerOn("1.1.3", "Towers");
    m_ctx = Cmd::Context();
    m_ctx.list = m_set1;
    auto cues = [this](const QStringList &numbers) {
        m_ctx.layer = invalidId();
        m_ctx.layers.clear();
        m_ctx.cues.clear();
        for (const QString &n : numbers)
            m_ctx.cues << cueOf(n);
        m_ctx.cue = m_ctx.cues.first();
    };
    // A layer, as its row reads.
    cues({ "1.0.2" });
    m_ctx.cues.clear();
    m_ctx.layer = towers;
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2/Towers"));
    at(here());
    QCOMPARE(m_ctx.layer, towers);
    m_ctx.layer = cyc;
    m_ctx.layers.clear();
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2/Sky"));
    // Two of them; the one two cues have.
    m_ctx.layers = { { m_ctx.cue, towers }, { m_ctx.cue, cyc } };
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2/2 layers"));
    m_ctx.layer = towers;
    m_ctx.layers = { { cueOf("1.0.2"), towers }, { cueOf("1.1.3"), other } };
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2, 1.1.3/Towers"));
    at(here());
    QCOMPARE(m_ctx.layers.count(), 2);

    // Several cues: as a line names them, which cd takes; many: how many.
    cues({ "1.0.1", "1.0.2" });
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.1, 1.0.2"));
    at(here());
    QCOMPARE(m_ctx.cues.count(), 2);
    cues({ "1.0.1", "1.0.2", "1.1.3", "1.2.5" });
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.1 thru 1.1.3, 1.2.5"));
    at(here());
    QCOMPARE(m_ctx.cues.count(), 4);
    // Of two songs: they are in the list, and so is the line.
    cues({ "1.2.5", "2.0.1" });
    QCOMPARE(here(), QString("/Fall/Set 1/1.2.5, 2.0.1"));
    QVERIFY(!m_cmd->run("skip 5", m_ctx).ok);
    cues({ "0.0.1", "1.0.1", "1.1.3", "2.0.1", "3.0.0" });
    QCOMPARE(here(), QString("/Fall/Set 1/5 cues"));
    // One up is what they are in; - is back to all of them.
    QVERIFY(go("cd ..").ok);
    QCOMPARE(here(), QString("/Fall/Set 1"));
    QVERIFY(go("cd -").ok);
    QCOMPARE(m_ctx.cues.count(), 5);
    // The words of a line act on what the prompt says.
    QVERIFY(go("cd 1.0.1 thru 1.1.3").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.1 thru 1.1.3"));
    QVERIFY(m_cmd->run("skip", m_ctx).ok);
    for (const char *n : { "1.0.1", "1.0.2", "1.1.3" })
        QVERIFY(m_st->cue(cueOf(n))->skip);
    QVERIFY(!m_st->cue(cueOf("1.2.3"))->skip);
}

void CommandPath_Test::cdGoesToACue_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("to");

    const QString set1 = "/Fall/Set 1", thriller = "/Fall/Set 1/Thriller", acdc = "/Fall/Set 1/AC/DC";
    const QString cue = thriller + "/1.0.2", towers = cue + "/Towers";
    QTest::newRow("its whole number") << set1 << "cd 1.0.2" << cue;
    QTest::newRow("from another song") << acdc << "cd 1.0.2" << cue;
    QTest::newRow("from the production") << "/Fall" << "cd 1.0.2" << cue;
    QTest::newRow("the whole path") << "/Spring" << "cd /Fall/Set 1/Thriller/1.0.2" << cue;
    QTest::newRow("the path without the song") << "/Spring" << "/Fall/Set 1/1.0.2" << cue;
    QTest::newRow("spaces around the slash") << "/" << "cd Fall / Set 1 / Thriller / 1.0.2" << cue;
    // As cue reads it there: in a song that song's, not the song of that number.
    QTest::newRow("short, in the song") << thriller << "cd 2" << cue;
    QTest::newRow("short, from a cue of it") << thriller + "/1.2.5" << "cd 2" << cue;
    QTest::newRow("short, from a layer") << towers << "cd 5" << thriller + "/1.2.5";
    QTest::newRow("its part too") << thriller << "cd 2.3" << thriller + "/1.2.3";
    QTest::newRow("short, down a path") << set1 << "cd Thriller/2" << cue;
    QTest::newRow("beside it, up and down") << cue << "cd ../2.5" << thriller + "/1.2.5";
    // No cue there ends so: the song.
    QTest::newRow("a song, from a song") << acdc << "cd 0" << "/Fall/Set 1/Preshow";
    QTest::newRow("a song, from the list") << set1 << "cd 2" << acdc;
    QTest::newRow("a song, by its path") << cue << "cd ../../2" << acdc;
    QTest::newRow("a song, by its name") << towers << "cd AC/DC" << acdc;

    QTest::newRow("a layer") << cue << "cd Towers" << towers;
    QTest::newRow("a layer, down a path") << thriller << "cd 2/towers" << towers;
    QTest::newRow("the layer beside") << towers << "cd Cyc" << cue + "/Cyc";
    QTest::newRow("up from a layer") << towers << "cd .." << cue;
    QTest::newRow("up from a cue") << cue << "cd .." << thriller;
    QTest::newRow("two up from a cue") << cue << "../.." << set1;
    QTest::newRow("a sub-cue") << cue << "cd 1.0.2.S1" << thriller + "/1.0.2.S1";
    QTest::newRow("a sub-cue, in small letters") << cue << "cd 1.0.2.s1" << thriller + "/1.0.2.S1";
    QTest::newRow("a sub-cue, as it was typed before") << cue << "cd 1.0.2.1" << thriller + "/1.0.2.S1";
    QTest::newRow("a sub-cue, by a short number") << thriller << "cd 0.2.S1" << thriller + "/1.0.2.S1";
    QTest::newRow("a hit of the cue") << cue << "cd H1" << thriller + "/1.0.2.H1";
    QTest::newRow("a hit, down a path") << set1 << "cd Thriller/1.0.2/H1" << thriller + "/1.0.2.H1";
    QTest::newRow("a hit, by its number") << acdc << "cd 1.0.2.H1" << thriller + "/1.0.2.H1";
    QTest::newRow("a hit, by its name") << cue << "cd boom" << thriller + "/1.0.2.H1";
    QTest::newRow("a list's hit") << set1 << "cd Clap" << set1 + "/Clap";
    QTest::newRow("up from a list's hit") << set1 + "/Clap" << "cd .." << set1;
    QTest::newRow("a show's hit") << "/Fall" << "cd Hits/Blackout" << "/Fall/Hits/Blackout";
    // By its name: this song's, else this list's, else any. A place comes first.
    QTest::newRow("a cue, by its name") << thriller << "cd verse" << cue;
    QTest::newRow("a cue, by its name, from a cue") << thriller + "/1.2.5" << "cd Verse" << cue;
    QTest::newRow("a cue, by its name, from a layer") << towers << "cd Big Finish" << acdc + "/2.0.1";
    QTest::newRow("its own song's of two") << acdc << "cd Chorus" << acdc + "/2.0.7";
    QTest::newRow("a cue, by its name, from the list") << set1 << "cd Verse" << cue;
    QTest::newRow("from another production") << "/Spring/Songs" << "cd Verse" << cue;
    QTest::newRow("from the top") << "/" << "cd Verse" << cue;
    QTest::newRow("a cue, by its name, down a path") << "/" << "cd Fall/Set 1/Thriller/Chorus" << thriller + "/1.1.3";
    QTest::newRow("in quotes") << set1 << "cd \"Big Finish\"" << acdc + "/2.0.1";
    QTest::newRow("and on, to its layer") << set1 << "cd Verse/Towers" << towers;
    QTest::newRow("a sub-cue, by its name") << thriller << "cd turn" << thriller + "/1.0.2.S1";
    QTest::newRow("the song, not a cue called that") << thriller << "cd Preshow" << "/Fall/Set 1/Preshow";
    QTest::newRow("that cue, down a path") << set1 << "cd Thriller/Preshow" << thriller + "/1.2.5";
    QTest::newRow("home") << towers << "cd" << set1;
    QTest::newRow("here") << towers << "cd ." << towers;
}

void CommandPath_Test::cdGoesToACue()
{
    QFETCH(QString, from);
    QFETCH(QString, line);
    QFETCH(QString, to);
    layerOn("1.0.2", "Towers");
    layerOn("1.0.2", "Cyc");
    QVERIFY(m_st->addSubCue(cueOf("1.0.2"), "Turn") != invalidId());
    m_st->addHit(HitScope::Cue, cueOf("1.0.2"), "Boom");
    m_st->addHit(HitScope::Cue, cueOf("2.0.1"), "Bang");
    m_st->addHit(HitScope::List, m_set1, "Clap");
    m_st->addHit(HitScope::Production, m_fall, "Blackout");
    nameCues();
    at(from);
    const QStringList before = numbers();
    const Cmd::Result r = go(line);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(here(), to);
    QVERIFY(r.wentTo && !r.keepSelection && !r.context.hasTypedIn);
    QCOMPARE(numbers(), before);
    // Where the prompt is said to be, a path from the top finds it.
    at("/Spring");
    at(to);
}

void CommandPath_Test::cdGoesThere_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("to");

    const QString top = "/", set1 = "/Fall/Set 1", thriller = "/Fall/Set 1/Thriller";
    QTest::newRow("down") << top << "cd Fall" << "/Fall";
    QTest::newRow("in any case") << top << "CD fall" << "/Fall";
    QTest::newRow("spaces need no quotes") << "/Fall" << "cd set 1" << set1;
    QTest::newRow("quotes are fine") << "/Fall" << "cd \"Set 1\"" << set1;
    QTest::newRow("several at once") << top << "cd Fall/Set 1/Thriller" << thriller;
    QTest::newRow("spaces around the slash") << top << "cd Fall / Set 1 / Thriller" << thriller;
    QTest::newRow("a slash at the end") << top << "cd Fall/Set 1/" << set1;
    QTest::newRow("from the top") << "/Spring" << "cd /Fall/Set 1" << set1;
    QTest::newRow("a path alone") << "/Spring" << "/Fall/Set 1" << set1;
    QTest::newRow("a song by its number") << set1 << "cd 3" << "/Fall/Set 1/3";
    QTest::newRow("a slash in a name") << set1 << "cd AC/DC" << "/Fall/Set 1/AC/DC";
    QTest::newRow("one up") << thriller << "cd .." << set1;
    QTest::newRow("two up") << thriller << "cd ../.." << "/Fall";
    QTest::newRow(".. alone") << thriller << ".." << set1;
    QTest::newRow("in a hurry") << thriller << "cd.." << set1;
    QTest::newRow("up and down") << thriller << "../Preshow" << "/Fall/Set 1/Preshow";
    QTest::newRow("past the top") << "/Fall" << "cd ../../.." << top;
    QTest::newRow("top") << thriller << "cd /" << top;
    QTest::newRow("another song from a song") << thriller << "cd Preshow" << "/Fall/Set 1/Preshow";
    QTest::newRow("another list from a song") << thriller << "cd Set 2" << "/Fall/Set 2";
    QTest::newRow("the only one called so") << "/Spring/Songs/Encore" << "cd Thriller" << thriller;
    QTest::newRow("the one here of two") << "/Fall/Set 2" << "cd Encore" << "/Fall/Set 2/Encore";
    QTest::newRow("home, from a song") << "/Fall/Set 2/Encore" << "cd" << set1;
    QTest::newRow("home, from the other") << "/Spring" << "cd ~" << "/Spring/Songs";
}

void CommandPath_Test::cdGoesThere()
{
    QFETCH(QString, from);
    QFETCH(QString, line);
    QFETCH(QString, to);
    at(from);
    const QStringList before = numbers();
    const Cmd::Result r = go(line);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(here(), to);
    // The view selects that row; nothing is made or changed.
    QVERIFY(r.wentTo && !r.keepSelection && r.context.cue == invalidId());
    QCOMPARE(r.context.top, to == "/");
    QCOMPARE(numbers(), before);
    QCOMPARE(m_st->productions().count(), 2);
}

void CommandPath_Test::aNameThatIsntThere_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("says");
    QTest::addColumn<QString>("fix");

    QTest::newRow("a slip") << "/Fall/Set 1" << "cd Thriler" << "Nothing in /Fall/Set 1 is called “Thriler”" << "cd Thriller";
    QTest::newRow("its beginning") << "/Fall/Set 1/Preshow" << "cd Thr" << "is called “Thr”" << "cd Thriller";
    QTest::newRow("in a path") << "/" << "/Fall/Sett 1" << "Nothing in /Fall is called “Sett 1”" << "cd /Fall/Set 1";
    QTest::newRow("nobody's") << "/" << "cd Winter" << "Nothing is called “Winter”" << "";
    // Two of them, neither nearer.
    QTest::newRow("two of one name") << "/" << "cd Encore" << "type /Fall/Set 2/Encore or /Spring/Songs/Encore" << "";
    QTest::newRow("no such cue") << "/Fall/Set 1" << "cd 1.0.9" << "is called “1.0.9”" << "";
    QTest::newRow("no such hit") << "/Fall/Set 1" << "cd H1" << "is called “H1”" << "";
    // As cue would: two cues it could be, and a song. Nothing is guessed.
    QTest::newRow("two cues it could be") << "/Fall/Set 1/Thriller" << "cd 3"
        << "3 could be 1.1.3 or 1.2.3 in Thriller: type 1.3 or 2.3. For song 3 type song 3." << "";
    QTest::newRow("another song's cue, down a path") << "/" << "cd /Fall/Set 1/Thriller/2.0.1" << "is called “2.0.1”" << "";
    // Two cues of a name, in neither's song: both, to type one.
    QTest::newRow("two cues of one name") << "/Fall/Set 1/Preshow" << "cd Chorus"
        << "There are 2 called “Chorus”: type /Fall/Set 1/Thriller/1.1.3 or /Fall/Set 1/AC/DC/2.0.7." << "";
    QTest::newRow("a cue's name begun") << "/Fall/Set 1/Thriller" << "cd Ver" << "is called “Ver”" << "cd Verse";
    QTest::newRow("a slip in a cue's name") << "/Fall/Set 2" << "open Big Finsh" << "is called “Big Finsh”" << "open Big Finish";
    QTest::newRow("another song's cue by name, down a path") << "/Fall/Set 1" << "cd AC/DC/Verse"
        << "Nothing in /Fall/Set 1/AC/DC is called “Verse”" << "cd /Fall/Set 1/Thriller/1.0.2";
    QTest::newRow("a layer's slip") << "/Fall/Set 1/Thriller/1.0.2" << "cd Towrs" << "is called “Towrs”" << "cd Towers";
    // In a cue, only what is in it.
    QTest::newRow("no cue in a cue") << "/Fall/Set 1" << "cd 1.0.2/1.0.1" << "is called “1.0.1”" << "";
    QTest::newRow("a layer of another cue") << "/Fall/Set 1/Thriller/1.1.3" << "cd Towers" << "Towers is tracked from 1.0.2." << "";
    QTest::newRow("no such song") << "/Fall/Set 1" << "cd 9" << "is called “9”" << "";
    QTest::newRow("ls too") << "/Fall" << "ls Set 9" << "is called “Set 9”" << "";
    QTest::newRow("pwd takes nothing") << "/Fall" << "pwd now" << "then nothing more" << "";
}

void CommandPath_Test::aNameThatIsntThere()
{
    QFETCH(QString, from);
    QFETCH(QString, line);
    QFETCH(QString, says);
    QFETCH(QString, fix);
    layerOn("1.0.2", "Towers");
    nameCues();
    at(from);
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains(says), qPrintable(r.message));
    QCOMPARE(here(), from);
    // A typo or an answer of the line's own: never a question for AI Assist.
    const Cmd::Failure f = m_cmd->classifyFailure(line, m_ctx, r.unparsed);
    QCOMPARE(int(f.kind), int(Cmd::Failure::Typo));
    if (line.contains("Set 9"))
        return;                                     // Set 1 or Set 2: no telling
    QCOMPARE(f.fix, fix);
    if (!fix.isEmpty())
        QVERIFY(go(fix).ok);
}

void CommandPath_Test::cdBackToWhereItWas()
{
    QVERIFY(!go("cd -").ok);
    at("/Fall/Set 1/Thriller");
    at("/Spring");
    QVERIFY(go("cd -").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    QVERIFY(go("cd -").ok);
    QCOMPARE(here(), QString("/Spring"));
    // From a cue, back to it, wherever it is by then.
    m_ctx = Cmd::Context();
    m_ctx.list = m_set1;
    m_ctx.cue = cueOf("1.0.2");
    at("/Spring");
    Cmd::Context other;
    other.list = m_set1;
    QVERIFY(m_cmd->run("renumber 1.0.2 to 1.0.7", other).ok);
    QVERIFY(go("cd -").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.7"));
    // Its cue gone since: the song it was in.
    at("/Spring");
    QVERIFY(m_st->removeCue(cueOf("1.0.7")));
    QVERIFY(go("cd -").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    // song leaves from somewhere too.
    QVERIFY(go("song Preshow").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Preshow"));
    QVERIFY(go("cd -").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    // Gone since: said, and nowhere gone.
    at("/Fall/Set 2");
    at("/Spring");
    QVERIFY(m_st->removeCueList(m_set2));
    QVERIFY(!go("cd -").ok);
    QCOMPARE(here(), QString("/Spring"));
}

/* cd Towers, in a cue that only tracks Towers, went to a list of that name in
   another production; the prompt read the same, and the next cue was made there. */
void CommandPath_Test::aTrackedLayerIsNoOtherList()
{
    const quint32 autumn = m_st->addProduction("Autumn", Numbering::ShowPartIteration);
    const quint32 list = m_st->addCueList(autumn, "Towers", ListMode::Tracking);
    m_st->addCueNumbered(list, "1.0.1", QString());
    layerOn("1.0.2", "Towers");
    at("/Fall/Set 1/Thriller/1.1.3");
    for (const char *line : { "cd Towers", "cd towers", "open Towers", "ls Towers", "cd \"Towers\"" })
    {
        const Cmd::Result r = go(line);
        QVERIFY2(!r.ok, line);
        QCOMPARE(r.message, QString("Towers is tracked from 1.0.2. To go there: cd 1.0.2/Towers."));
        QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.1.3"));
        QCOMPARE(int(m_cmd->classifyFailure(line, m_ctx, r.unparsed).kind), int(Cmd::Failure::Typo));
    }
    QVERIFY(go("cd 1.0.2/Towers").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2/Towers"));
    // Its own there, the row it is in; and one it has not: the list, whole.
    layerOn("1.1.3", "Towers");
    at("/Fall/Set 1/Thriller/1.1.3");
    QVERIFY(go("cd Towers").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.1.3/Towers"));
    at("/Fall/Set 1/Thriller/1.0.1");
    Cmd::Result r = go("cd Towers");
    QVERIFY(r.ok);
    QVERIFY2(r.message.startsWith("/Autumn/Towers: "), qPrintable(r.message));
    // The next list of its own production, by its name: whole as well.
    r = go("cd /Fall/Set 1");
    QVERIFY2(r.message.startsWith("Set 1: "), qPrintable(r.message));
    r = go("cd Set 2");
    QVERIFY2(r.message.startsWith("/Fall/Set 2: "), qPrintable(r.message));
}

void CommandPath_Test::lsListsAndSelectsNothing()
{
    m_ctx = Cmd::Context();
    m_ctx.production = m_fall;
    m_ctx.list = m_set1;
    m_ctx.cue = cueOf("1.0.2");
    m_st->addHit(HitScope::Cue, m_ctx.cue, "Boom <now>");
    layerOn("1.0.1", "Cyc");
    layerOn("1.0.2", "Towers");
    QVERIFY(m_st->addSubCue(m_ctx.cue, "Turn") != invalidId());

    // The cue it is in: its layers, those carried in too, sub-cues and hits.
    Cmd::Result r = go("ls");
    QVERIFY(r.ok && r.keepSelection && !r.wentTo);
    QCOMPARE(r.message, QString("/Fall/Set 1/Thriller/1.0.2: 1 layer · 1 sub-cue · 1 hit"));
    QVERIFY2(r.help.contains(">Towers<") && r.help.contains("Cyc — sets nothing yet · from 1.0.1"), qPrintable(r.help));
    QVERIFY2(r.help.contains(">1.0.2.S1<") && r.help.contains(">1.0.2.H1<") && r.help.contains("Turn"), qPrintable(r.help));
    QCOMPARE(cueHere(), QString("1.0.2"));

    r = go("ls ..");
    QVERIFY(r.ok && r.keepSelection && !r.wentTo);
    QCOMPARE(r.message, QString("/Fall/Set 1/Thriller: 5 cues, 1.0.1 to 1.2.5"));
    for (const char *line : { "cue%201.0.1", "cue%201.2.5", "hit%201.0.2.H1" })
        QVERIFY2(r.help.contains(QString("href=\"ex:%1\"").arg(line)), qPrintable(r.help));
    QVERIFY(!r.help.contains("2.0.1"));             // another song's
    QVERIFY(r.help.contains("Boom &lt;now&gt;"));   // a name is a name, never markup
    QCOMPARE(cueHere(), QString("1.0.2"));

    r = go("ls ../..");
    QCOMPARE(r.message, QString("/Fall/Set 1: 4 songs, 11 cues, 0.0.1 to 3.0.1"));
    QVERIFY2(r.help.contains(">AC/DC<") && r.help.contains("song 2 · 2 cues, 2.0.1 to 2.0.7"), qPrintable(r.help));
    r = go("ls -l /");
    QCOMPARE(r.message, QString("/: 2 productions"));
    QVERIFY(r.help.contains(">Fall<") && r.help.contains(">Spring<"));
    QCOMPARE(go("pwd").message, QString("/Fall/Set 1/Thriller/1.0.2"));
    QCOMPARE(cueHere(), QString("1.0.2"));

    // Every link in it is a line that runs.
    static const QRegularExpression link("href=\"ex:([^\"]*)\"");
    for (const char *line : { "ls", "ls Towers", "ls ..", "ls ../..", "ls ../../..", "ls /", "ls /Fall/Hits",
                               "ls /Fall/Set 2/Encore", "ls 1.0.1 thru 1.1.3" })
    {
        const Cmd::Result list = m_cmd->run(line, m_ctx);
        QVERIFY(list.ok);
        for (auto it = link.globalMatch(list.help); it.hasNext(); )
        {
            const QString ex = QUrl::fromPercentEncoding(it.next().captured(1).toUtf8());
            const Cmd::Result one = m_cmd->run(ex, m_ctx);
            QVERIFY2(one.ok, qPrintable(ex + ": " + one.message));
        }
    }
    QCOMPARE(numbers().count(), 11);
}

/****************************************************************************
 * Cue numbers in a song
 ****************************************************************************/

void CommandPath_Test::numbersInASong_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("number");            // of the cue it is; empty: refused
    QTest::addColumn<QString>("says");

    const QString set1 = "/Fall/Set 1", thriller = set1 + "/Thriller", acdc = set1 + "/AC/DC", third = set1 + "/3";
    QTest::newRow("its part and number") << thriller << "2.3" << "1.2.3" << "1.2.3";
    QTest::newRow("its number, the only one") << thriller << "2" << "1.0.2" << "1.0.2";
    QTest::newRow("of a later part") << thriller << "5" << "1.2.5" << "";
    QTest::newRow("two of them") << thriller << "3" << "" << "3 could be 1.1.3 or 1.2.3 in Thriller: type 1.3 or 2.3.";
    QTest::newRow("the whole number") << thriller << "1.1.3" << "1.1.3" << "";
    QTest::newRow("whole, of another song") << thriller << "2.0.7" << "2.0.7" << "";
    QTest::newRow("the same number in another song") << acdc << "1" << "2.0.1" << "2.0.1";
    // 3.0.0 is "3" too, but not in this song.
    QTest::newRow("another song's, by its song") << acdc << "3" << "" << "3 is not in AC/DC but in 3.";
    QTest::newRow("its own first cue") << third << "0" << "3.0.0" << "";
    QTest::newRow("none") << thriller << "9.9" << "" << "no cue 9.9";
    // Outside a song, as it always was: the whole number.
    QTest::newRow("in the list") << set1 << "2.3" << "" << "no cue 2.3";
    QTest::newRow("in the list, whole") << set1 << "1.2.3" << "1.2.3" << "";
}

void CommandPath_Test::numbersInASong()
{
    QFETCH(QString, from);
    QFETCH(QString, typed);
    QFETCH(QString, number);
    QFETCH(QString, says);
    at(from);
    const QStringList before = numbers();
    // skip acts on a cue there is; the same number from a cue of the song.
    for (int k = 0; k < 2; ++k)
    {
        const Cmd::Result r = m_cmd->run("skip " + typed, m_ctx);
        QVERIFY2(r.ok == !number.isEmpty(), qPrintable(r.message));
        if (r.ok)
            QVERIFY(m_st->cue(cueOf(number))->skip);
        else
            QVERIFY2(r.message.contains(says), qPrintable(r.message));
        QVERIFY(!r.ok || m_cmd->run("unskip " + typed, m_ctx).ok);
        const Cmd::Dir song = m_cmd->dirOf(m_ctx);
        for (const Section &s : m_st->sections(m_set1))
            if (sectionId(s) == song.song)
                m_ctx.cue = m_st->cueList(m_set1)->cues.at(s.first).id;
    }
    if (!number.isEmpty())
    {
        // cue goes to it, and says which it was.
        const Cmd::Result r = go("cue " + typed);
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(cueHere(), number);
        QVERIFY2(r.message.contains(says), qPrintable(r.message));
    }
    QCOMPARE(numbers(), before);
}

void CommandPath_Test::aDeleteStaysInItsSong()
{
    // Song 2 has a .7, song 1 none: nothing goes.
    at("/Fall/Set 1/Thriller");
    const QStringList before = numbers();
    Cmd::Result r = go("delete 7");
    QVERIFY(!r.ok);
    QCOMPARE(numbers(), before);
    // 3 is two cues here, and 3.0.0 elsewhere: nothing goes.
    r = go("delete 3");
    QVERIFY(!r.ok && r.message.contains("type 1.3 or 2.3"));
    QCOMPARE(numbers(), before);
    // One there is: that one, and it says which.
    r = go("delete 1");
    QVERIFY2(r.ok && r.message.contains("1.0.1"), qPrintable(r.message));
    QStringList left = before;
    left.removeAll("1.0.1");
    QCOMPARE(numbers(), left);
    // The same line in the next song.
    at("/Fall/Set 1/AC/DC");
    QVERIFY(go("delete 1").ok);
    left.removeAll("2.0.1");
    QCOMPARE(numbers(), left);
}

void CommandPath_Test::theLineShownIsReadThere()
{
    // What the mouse did shows its line: typed where the prompt is by then,
    // it is the same change, whatever short numbers the song has.
    m_st->addCueNumbered(m_set1, "3.1", QString());         // the row's number: two parts
    m_st->addCueNumbered(m_set1, "3.3.1", QString());       // "3.1" too, in song 3
    m_st->addHit(HitScope::Cue, cueOf("3.1"), "Boom");
    m_ctx = Cmd::Context();
    m_ctx.list = m_set1;
    m_ctx.cue = cueOf("3.0.0");
    const quint32 changed = cueOf("3.1"), hit = m_st->hitsAt(HitScope::Cue, changed).first();
    QList<Production> before = m_st->productions();
    QVERIFY(m_st->setCuesSkipped({ changed }, true));
    const QString line = m_cmd->typedChange(before, m_ctx);
    QCOMPARE(line, QString("skip 3.1.0"));
    QVERIFY(m_st->undoShared());
    QVERIFY(!m_st->cue(changed)->skip);
    QVERIFY(!go("skip 3.1").ok);                            // which of the two
    QVERIFY(go(line).ok && m_st->cue(changed)->skip);
    // The one selected, and its hit: the prompt has the same numbers.
    m_ctx.cue = changed;
    QCOMPARE(here(), QString("/Fall/Set 1/3/3.1.0"));
    m_ctx.cue = hit;
    m_ctx.list = m_st->listOfCue(hit)->id;
    QCOMPARE(here(), QString("/Fall/Set 1/3/3.1.0.H1"));
    at(here());
    QCOMPARE(m_ctx.cue, hit);
}

void CommandPath_Test::newCuesGoInTheSong()
{
    // One part so far: the number is of that part.
    at("/Fall/Set 1/AC/DC");
    Cmd::Result r = go("cue 4 \"Riff\"");
    QVERIFY2(r.ok && r.message.contains("New cue 2.0.4 Riff"), qPrintable(r.message));
    QCOMPARE(cueHere(), QString("2.0.4"));
    QCOMPARE(m_st->cue(m_ctx.cue)->name, QString("Riff"));
    // Its part said.
    QVERIFY(go("cue 1.1").ok);
    QCOMPARE(cueHere(), QString("2.1.1"));
    // Two parts now: which one is asked, and none is made.
    const int count = int(numbers().count());
    r = go("cue 9 \"Lost\"");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("has the parts 0, 1") && r.message.contains("Type 0.9"), qPrintable(r.message));
    QCOMPARE(numbers().count(), count);
    // Another song has a cue 3 (3.0.0): neither gone to nor made.
    at("/Fall/Set 1/Preshow");
    r = go("cue 3");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("Type 3.0.0 for that one, or 0.0.3 for a new one here"), qPrintable(r.message));
    QVERIFY(go("cue 0.0.3").ok);

    // + on the song's row: at its end, as the + Cue button does.
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue + \"Out\"").ok);
    QCOMPARE(placeHere(), QString("/Fall/Set 1/Thriller"));
    QVERIFY(m_st->cueList(m_set1)->indexOf(m_ctx.cue) == m_st->cueList(m_set1)->indexOf(cueOf("1.2.5")) + 1);

    // copy and renumber: the part of the cue they are about.
    QVERIFY(go("copy 1.2.5 to 8").ok);
    QVERIFY(cueOf("1.2.8") != invalidId());
    r = go("renumber 1.1.3 to 7");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(cueOf("1.1.7") != invalidId() && cueOf("1.1.3") == invalidId());
}

/* cue + after 1.0.2 made a cue called "after 1.0.2" after the one selected. */
void CommandPath_Test::aNewCueGoesWhereItSays_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("number");
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("says");
    QTest::newRow("after") << "1.0.1" << "cue + after 1.2.5" << "1.2.6" << "" << "New cue 1.2.6, after 1.2.5 Preshow";
    QTest::newRow("no number free") << "1.2.5" << "cue + after 1.0.1" << "1.0.1.5" << "" << "New cue 1.0.1.5, after 1.0.1";
    QTest::newRow("before") << "2.0.1" << "cue + before 1.0.2" << "1.0.1.5" << "" << "New cue 1.0.1.5, before 1.0.2 Verse";
    QTest::newRow("before, a number is free") << "1.0.1" << "cue + before 2.0.7" << "2.0.2" << "" << "before 2.0.7 Chorus";
    QTest::newRow("before a song's first: in that song") << "1.0.1" << "cue + before 2.0.1" << "2.0.0" << "" << "before 2.0.1 Big Finish";
    QTest::newRow("a name before it") << "1.0.1" << "cue + Bridge after 1.2.5" << "1.2.6" << "Bridge" << "New cue 1.2.6 Bridge, after 1.2.5";
    QTest::newRow("in quotes") << "1.0.1" << "cue + \"Bridge\" after 1.2.5 block" << "1.2.6" << "Bridge" << "";
    QTest::newRow("a name behind it") << "1.0.1" << "cue + after 1.2.5 \"Bridge\" cueonly" << "1.2.6" << "Bridge" << "";
    QTest::newRow("cue, and in capitals") << "1.0.1" << "CUE + AFTER CUE 1.2.5" << "1.2.6" << "" << "";
    QTest::newRow("by a name") << "1.0.1" << "cue + Bridge before Verse" << "1.0.1.5" << "Bridge" << "before 1.0.2 Verse";
    QTest::newRow("the song's short number") << "1.0.1" << "cue + after 2.5" << "1.2.6" << "" << "after 1.2.5";
    QTest::newRow("from another list") << "/Fall/Set 2/Encore/1.0.1" << "cue + after /Fall/Set 1/Thriller/1.2.5" << "1.2.6" << "" << "";
    // Its own name, with the word in it.
    QTest::newRow("a name") << "1.2.5" << "cue + After Party" << "1.2.6" << "After Party" << "New cue 1.2.6 After Party";
    QTest::newRow("a name, in quotes") << "1.2.5" << "cue + \"after 1.0.1\"" << "1.2.6" << "after 1.0.1" << "";
    QTest::newRow("a name in quotes, with a place") << "1.0.1" << "cue + \"The day before\" after 1.2.5" << "1.2.6" << "The day before" << "";
}

void CommandPath_Test::aNewCueGoesWhereItSays()
{
    QFETCH(QString, from);
    QFETCH(QString, line);
    QFETCH(QString, number);
    QFETCH(QString, name);
    QFETCH(QString, says);
    nameCues();
    QVERIFY(go("cd " + (from.startsWith('/') ? from : "/Fall/Set 1/" + from)).ok);
    const QStringList before = numbers();
    const Cmd::Result r = go(line);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains(says), qPrintable(r.message));
    // One more, there, and no other cue has another number.
    QStringList now = numbers();
    QCOMPARE(now.count(), before.count() + 1);
    QVERIFY2(now.removeOne(number), qPrintable(numbers().join(' ')));
    QCOMPARE(now, before);
    QCOMPARE(m_ctx.cue, cueOf(number));
    QCOMPARE(m_st->cue(m_ctx.cue)->name, name);
    if (line.endsWith("block"))
        QCOMPARE(int(m_st->cue(m_ctx.cue)->mode), int(CueMode::Block));
    if (line.endsWith("cueonly"))
        QCOMPARE(int(m_st->cue(m_ctx.cue)->mode), int(CueMode::CueOnly));
    m_st->undoShared();
    QCOMPARE(numbers(), before);
}

void CommandPath_Test::aNewCueSaysWhyNot_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("says");
    QTest::newRow("no such cue") << "cue + after 1.0.9"
        << "There is no cue 1.0.9 to put it after. If that is its name, use quotes: cue + \"after 1.0.9\".";
    QTest::newRow("no such cue, a name") << "cue + Look before 7.0.1" << "cue + \"Look before 7.0.1\"";
    QTest::newRow("no such name") << "cue + \"Bridge\" after Nobody" << "No cue is called “Nobody”.";
    QTest::newRow("which") << "cue + after" << "After which cue? As cue + after 1.0.5.";
    QTest::newRow("several") << "cue + after 1.0.1 thru 1.1.3" << "One cue to put it after: 1.0.1 thru 1.1.3 is 3.";
    QTest::newRow("a song") << "cue + after AC/DC" << "is no cue: name the one to put it after";
    QTest::newRow("two of a name") << "cue + before Chorus" << "type 1.1.3 or 2.0.7";
    QTest::newRow("a hit") << "cue + after 1.0.1.H1" << "is a hit, and a cue goes after a cue.";
    QTest::newRow("a sub-cue") << "cue + after 1.0.1.S1" << "is a sub-cue";
    QTest::newRow("two names") << "cue + Bridge after 1.0.1 Verse" << "don't know “Verse”";
    // A number is a place: neither made nor renamed "after 1.0.1".
    QTest::newRow("a new number") << "cue 1.0.7 after 1.0.1" << "cue 1.0.7, or cue + after 1.0.1.";
    QTest::newRow("a cue there is") << "cue 1.1.3 after 1.0.1" << "move 1.1.3 after 1.0.1.";
}

void CommandPath_Test::aNewCueSaysWhyNot()
{
    QFETCH(QString, line);
    QFETCH(QString, says);
    nameCues();
    at("/Fall/Set 1/Thriller/1.0.1");
    QVERIFY(go("sub \"Push\"").ok);
    QVERIFY(m_st->addHit(HitScope::Cue, cueOf("1.0.1"), "Clap") != invalidId());
    QVERIFY(go("cd /Fall/Set 1/Preshow/0.0.1").ok);
    const QString before = tree();
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains(says), qPrintable(r.message));
    QVERIFY(r.needsQuotes);                         // said whole: no "Did you mean"
    QCOMPARE(tree(), before);
}

void CommandPath_Test::aRangeInASong()
{
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.3").ok);
    at("/Fall/Set 1/Thriller");
    auto skipped = [this]() {
        QStringList out;
        for (const Cue &c : m_st->cueList(m_set1)->cues)
            if (c.skip)
                out << c.number;
        return out;
    };
    // 3 alone could be three cues; after 1.0.1 it is the 3 of that part.
    QVERIFY(go("skip 0.1 thru 3").ok);
    QCOMPARE(skipped(), QStringList({ "1.0.1", "1.0.2", "1.0.3" }));
    QVERIFY(go("unskip 0.1 thru 0.3").ok);
    // 5 is in part 2 only: not a range that runs over the parts between.
    const Cmd::Result r = go("skip 0.1 thru 5");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("type 2.5"), qPrintable(r.message));
    QCOMPARE(skipped(), QStringList());
    QVERIFY(go("cue 0.1 thru 0.3 skip").ok);
    QCOMPARE(skipped().count(), 3);
}

void CommandPath_Test::oneLineOnePlace()
{
    // Typed in song 1: its second number is song 1's too, though the line
    // is about a cue of song 2 by then.
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("move 2.0.7 after 0.2").ok);
    const CueList *l = m_st->cueList(m_set1);
    QCOMPARE(l->indexOf(m_ctx.cue), l->indexOf(cueOf("1.0.2")) + 1);
    QVERIFY(!m_ctx.hasTypedIn);
    // cue 2.0.1 thru … on each: those cues are read once, there.
    QVERIFY(go("cue 2.0.1, 0.1 fade 3").ok);
    QCOMPARE(m_st->cue(cueOf("2.0.1"))->fadeIn, 3000u);
    QCOMPARE(m_st->cue(cueOf("1.0.1"))->fadeIn, 3000u);
    // A hit by its cue's short number.
    QVERIFY(m_st->addHit(HitScope::Cue, cueOf("1.2.5"), "Boom") != invalidId());
    at("/Fall/Set 1/Thriller");
    const Cmd::Result r = go("hit 2.5.H1");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.2.5.H1"));
}

void CommandPath_Test::hundreds()
{
    const quint32 gala = m_st->addProduction("Gala", Numbering::Hundreds);
    const quint32 list = m_st->addCueList(gala, "Numbers", ListMode::Tracking);
    for (const char *n : { "5", "6", "100", "101", "101.5", "200", "205", "212" })
        m_st->addCueNumbered(list, n, QString());
    auto is = [&](const QString &typed) {
        const Cmd::Result r = m_cmd->run("cue " + typed, m_ctx);
        const CueList *l = m_st->cueList(list);
        return r.ok ? m_st->cueNumber(*l, l->indexOf(r.context.cue)) : r.message;
    };
    at("/Gala/Numbers/200");
    QCOMPARE(is("5"), QString("205"));
    QCOMPARE(is("12"), QString("212"));
    QCOMPARE(is("101"), QString("101"));            // whole
    QCOMPARE(is("005"), QString("5"));              // song 0's, whole
    QVERIFY(is("6").contains("Type 006 for that one, or 206 for a new one here"));
    at("/Gala/Numbers/100");
    QCOMPARE(is("1.5"), QString("101.5"));
    QCOMPARE(is("7"), QString("107"));              // new, here
    at("/Gala/Numbers");
    QCOMPARE(is("5"), QString("5"));
}

void CommandPath_Test::plainListsReadAsBefore()
{
    // 1, 2, 3: each a song of one cue by the numbering. A cue selected
    // takes nothing from the others.
    const quint32 list = m_st->addCueList(m_fall, "Plain", ListMode::Tracking);
    for (const char *n : { "1", "2", "2.5", "3" })
        m_st->addCueNumbered(list, n, QString());
    m_ctx = Cmd::Context();
    m_ctx.production = m_fall;
    m_ctx.list = list;
    for (const char *from : { "1", "2.5", "3" })
        for (const char *to : { "1", "3", "2", "2.5" })
        {
            m_ctx.cue = m_st->cueList(list)->cues.at(indexOfNumber(*m_st->cueList(list), from)).id;
            QVERIFY(go(QString("cue ") + to).ok);
            QCOMPARE(cueHere(), QString(to));
        }
    QVERIFY(go("cue 7").ok);
    QCOMPARE(cueHere(), QString("7"));

    // cd takes them so too: a song of one cue has that cue in it.
    m_ctx = Cmd::Context();
    m_ctx.list = list;
    QVERIFY(go("cd 3").ok);                         // the song: the list has songs
    QCOMPARE(here(), QString("/Fall/Plain/3"));
    QVERIFY(go("cd 3").ok);
    QCOMPARE(here(), QString("/Fall/Plain/3/3"));
    QVERIFY(go("cd ../../2.5").ok);
    QCOMPARE(here(), QString("/Fall/Plain/2/2.5"));

    // Free numbers, with songs begun by hand: whole numbers, always.
    QVERIFY(m_st->setNumbering(m_fall, Numbering::Manual));
    QVERIFY(m_st->addSection(list, "By hand") != invalidId());
    m_ctx.cue = m_st->cueList(list)->cues.last().id;
    QCOMPARE(placeHere(), QString("/Fall/Plain/By hand"));
    QVERIFY(go("cue 2").ok);
    QCOMPARE(cueHere(), QString("2"));
}

/****************************************************************************
 * song, Tab, Build
 ****************************************************************************/

void CommandPath_Test::songSelectsOrMakes()
{
    at("/Fall/Set 1");
    const int count = int(m_st->sections(m_set1).count());
    for (const char *line : { "song Thriller", "song thriller", "section \"Thriller\"", "song 1" })
    {
        at("/Fall/Set 1");
        const Cmd::Result r = go(line);
        QVERIFY2(r.ok && r.wentTo, qPrintable(r.message));
        QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
        QCOMPARE(int(m_st->sections(m_set1).count()), count);
    }
    // From the production, in its main list; a number no song has makes none.
    at("/Fall");
    QVERIFY(go("song Preshow").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Preshow"));
    QVERIFY(!go("song 8").ok);
    QVERIFY(!go("song").ok);
    QCOMPARE(int(m_st->sections(m_set1).count()), count);
    // A new one, at the end, and the line is in it.
    const Cmd::Result r = go("song Billie Jean");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(placeHere(), QString("/Fall/Set 1/Billie Jean"));     // its first cue is selected
    QCOMPARE(int(m_st->sections(m_set1).count()), count + 1);
    QVERIFY(go("song rename \"Beat It\"").ok);
    QCOMPARE(placeHere(), QString("/Fall/Set 1/Beat It"));
    // production and list leave the song.
    QVERIFY(!go("cd ../Thriller").ok);              // up from the cue is its song
    QCOMPARE(m_cmd->classifyFailure("cd ../Thriller", m_ctx, false).fix, QString("cd /Fall/Set 1/Thriller"));
    QVERIFY(go("cd Thriller").ok && go("list \"Set 2\"").ok);
    QCOMPARE(here(), QString("/Fall/Set 2"));
    QVERIFY(go("production Spring").ok);
    QCOMPARE(here(), QString("/Spring"));
}

void CommandPath_Test::tabListsPlaces()
{
    at("/Fall/Set 1/Thriller");
    // Beside it, the next first; then beside the list, the production; then
    // its cues; up.
    const QStringList places { "AC/DC", "3", "Preshow", "Thriller", "Set 2", "Set 1", "Spring", "Fall" };
    QCOMPARE(names("cd "), places + QStringList({ "1.0.1", "1.0.2", "1.1.3", "1.2.3", "1.2.5", "..", "/" }));
    QCOMPARE(completed("cd Pr"), QString("cd Preshow "));
    QCOMPARE(completed("cd ac/"), QString("cd AC/DC "));
    // A number is what Enter makes of it: a cue of the song, else a song.
    QCOMPARE(completed("cd 2"), QString("cd 1.0.2 "));
    QCOMPARE(completed("cd 2.5"), QString("cd 1.2.5 "));
    QCOMPARE(completed("cd 0"), QString("cd Preshow "));
    QCOMPARE(completed("cd 3"), QString("cd 3"));               // two of them: listed
    QCOMPARE(names("cd 3").mid(0, 2), QStringList({ "1.1.3", "1.2.3" }));
    QCOMPARE(completed("cd 2.0.7"), QString("cd 2.0.7 "));      // whole, of another song
    // From a cue: the same places, its layers, then the cues after it.
    layerOn("1.1.3", "Towers");
    at("/Fall/Set 1/Thriller/1.1.3");
    QCOMPARE(names("cd "), places + QStringList({ "Towers", "1.2.3", "1.2.5", "1.0.1", "1.0.2", "1.1.3", "..", "/" }));
    QCOMPARE(completed("cd To"), QString("cd Towers "));
    QCOMPARE(names("cd ../"), QStringList({ "../1.0.1", "../1.0.2", "../1.1.3", "../1.2.3", "../1.2.5" }));
    QCOMPARE(names("cd 1.1.3/"), QStringList({ "1.1.3/Towers" }));
    QCOMPARE(int(m_cmd->offer("cd To", m_ctx).choices.first().kind), int(Cmd::LayerChoice));
    at("/Fall/Set 1");
    QCOMPARE(completed("cd 2"), QString("cd AC/DC "));          // in the list, the song
    QCOMPARE(completed("cd 1.2.5"), QString("cd 1.2.5 "));
    at("/");
    QCOMPARE(names("cd "), QStringList({ "Fall", "Spring" }));
    // One with more in it ends in a '/', and Tab goes on from there.
    QCOMPARE(completed("cd F"), QString("cd Fall/"));
    QCOMPARE(names("cd Fall/"), QStringList({ "Fall/Set 1", "Fall/Set 2" }));
    QCOMPARE(completed("cd Fall/"), QString("cd Fall/Set "));     // as far as both go
    QCOMPARE(completed("cd Fall / Set 1/Th"), QString("cd Fall/Set 1/Thriller "));
    QCOMPARE(names("cd Fall "), QStringList({ "Fall/Set 1", "Fall/Set 2" }));
    QCOMPARE(names("/"), QStringList({ "/Fall", "/Spring" }));
    QCOMPARE(completed("/F"), QString("/Fall/"));
    QCOMPARE(completed("/Fall/Set 1/A"), QString("/Fall/Set 1/AC/DC "));
    // Anywhere, by its name.
    QCOMPARE(completed("cd thri"), QString("cd /Fall/Set 1/Thriller "));
    QCOMPARE(names("ls "), names("cd "));
    // A cue by its name: its number goes in the line.
    nameCues();
    at("/Fall/Set 1/AC/DC");
    QCOMPARE(completed("cd Ver"), QString("cd 1.0.2 "));
    QCOMPARE(completed(". Ver"), QString(". 1.0.2 "));
    QCOMPARE(names("cd Cho"), QStringList({ "2.0.7", "1.1.3" }));      // this song's first
    QCOMPARE(completed("cd ../Thriller/Cho"), QString("cd ../Thriller/1.1.3 "));
    QCOMPARE(completed("cd Pr"), QString("cd Pr"));                 // the song, and the cue called so
    QCOMPARE(names("cd Pr").mid(0, 2), QStringList({ "Preshow", "1.2.5" }));
    at("/");
    // What each is, and what Tab makes runs.
    const Cmd::Offer o = m_cmd->offer("cd Fall/Set 1/", m_ctx);
    QCOMPARE(o.choices.count(), 4);
    QCOMPARE(int(o.choices.at(1).kind), int(Cmd::SongChoice));
    QCOMPARE(o.choices.at(1).meaning, QString("song 1 · 5 cues, 1.0.1 to 1.2.5"));
    QCOMPARE(o.choices.at(1).shown, QString("Thriller"));           // the rest is in the line
    QCOMPARE(m_cmd->offer("cd thri", m_ctx).choices.first().shown, QString());
    for (int i = 0; i < o.choices.count(); ++i)
        QVERIFY(m_cmd->run(o.with(i), m_ctx).ok);
    QCOMPARE(names("cd Fall/Set 1/Thriller/").mid(0, 2), QStringList({ "Fall/Set 1/Thriller/1.0.1", "Fall/Set 1/Thriller/1.0.2" }));
    // Clicked, after what is typed or in its place.
    QCOMPARE(m_cmd->placed("cd ", Cmd::ProductionChoice, m_fall, m_ctx), QString("cd Fall/"));
    QCOMPARE(m_cmd->placed("cd /Fall/", Cmd::ListChoice, m_set2, m_ctx), QString("cd /Fall/Set 2/"));
    QCOMPARE(m_cmd->placed("cd Spri", Cmd::ProductionChoice, m_fall, m_ctx), QString("cd Fall/"));
    // Any cue of the list; down a path, one that is in it.
    QCOMPARE(m_cmd->placed("cd ", Cmd::CueChoice, cueOf("1.0.1"), m_ctx), QString("cd 1.0.1 "));
    QCOMPARE(m_cmd->placed("cd /Fall/Set 1/AC/DC/", Cmd::CueChoice, cueOf("2.0.7"), m_ctx), QString("cd /Fall/Set 1/AC/DC/2.0.7 "));
    QVERIFY(m_cmd->placed("cd /Fall/Set 1/AC/DC/", Cmd::CueChoice, cueOf("1.0.1"), m_ctx).isEmpty());
}

void CommandPath_Test::tabListsTheSongsCuesFirst()
{
    at("/Fall/Set 1/AC/DC");
    QCOMPARE(names("skip ").mid(0, 3), QStringList({ "2.0.1", "2.0.7", "3.0.0" }));
    // By their short numbers, put in whole.
    QCOMPARE(completed("skip 7"), QString("skip 2.0.7 "));
    QCOMPARE(names("skip 1").first(), QString("2.0.1"));
    at("/Fall/Set 1/Thriller");
    QCOMPARE(names("skip 2.").mid(0, 2), QStringList({ "1.2.3", "1.2.5" }));
    QVERIFY(names("skip 2.").contains("2.0.7"));    // whole numbers, as ever
    QCOMPARE(completed("skip 2."), QString("skip 2."));
    QCOMPARE(completed("skip 2.5"), QString("skip 1.2.5 "));
    // thru goes on from the cue the short number is.
    QCOMPARE(names("skip 1.3 thru ").first(), QString("1.2.3"));
    // From a cue of it: that one and those after, then the song's others.
    m_ctx.cue = cueOf("1.1.3");
    QCOMPARE(names("skip ").mid(0, 6), QStringList({ "1.1.3", "1.2.3", "1.2.5", "1.0.1", "1.0.2", "2.0.1" }));
}

void CommandPath_Test::buildHasNoPath()
{
    Cmd::BuildEdit edit;
    m_ctx.build = &edit;
    for (const char *line : { "cd Fall", "ls", "pwd", "song Thriller", "/Fall" })
        QVERIFY2(!m_cmd->run(line, m_ctx).ok, line);
    QVERIFY(m_cmd->run("cd Fall", m_ctx).message.contains("Show Tree only"));
    QVERIFY(!names("").contains("cd"));
}

/* copy to … copies what the prompt ends in; copy 1.2.3 to … that cue, from
   anywhere: onto a cue, or as a new one at the end of a song or a list. */
void CommandPath_Test::copyFromWhereItIs_data()
{
    QTest::addColumn<QString>("where");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("says");          // its start; "?…": it asks
    QTest::addColumn<QString>("then");          // the path after it

    const QString thriller = "/Fall/Set 1/Thriller", cue = thriller + "/1.0.2", hit = cue + ".H1", layer = cue + "/Towers";
    // The cue the prompt is in.
    QTest::newRow("a cue, onto a cue") << cue << "copy to 1.2.5" << "?Replace 1.2.5? It has 1 layer." << "";
    QTest::newRow("a cue, its short number") << cue << "copy to 2.5" << "?Replace 1.2.5?" << "";
    QTest::newRow("a cue, to a new number") << cue << "copy to 1.2.9" << "copied 1.0.2 as new cue 1.2.9" << thriller + "/1.2.9";
    QTest::newRow("a cue, to a song") << cue << "copy to AC/DC" << "copied 1.0.2 as new cue 2.0.8 in AC/DC"
                                      << "/Fall/Set 1/AC/DC/2.0.8";
    QTest::newRow("a cue, to its own song") << cue << "copy to .." << "copied 1.0.2 as new cue 1.2.6 in Thriller" << thriller + "/1.2.6";
    QTest::newRow("a cue, to a list") << cue << "copy to Set 2" << "copied 1.0.2 as new cue 1.0.2 in /Fall/Set 2"
                                      << "/Fall/Set 2/Encore/1.0.2";
    QTest::newRow("a cue, to a list, said") << cue << "copy to list \"Set 2\"" << "copied 1.0.2 as new cue 1.0.2 in /Fall/Set 2"
                                            << "/Fall/Set 2/Encore/1.0.2";
    QTest::newRow("a cue, to an empty list") << cue << "copy to Empty" << "copied 1.0.2 as new cue 0.0.1 in /Fall/Empty"
                                             << "/Fall/Empty/0/0.0.1";
    QTest::newRow("dup is the same") << cue << "dup to Preshow" << "copied 1.0.2 as new cue 0.0.3 in Preshow" << "/Fall/Set 1/Preshow/0.0.3";
    // Its layer, its hit.
    QTest::newRow("a layer, to a cue") << layer << "copy to 1.1.3" << "copied Towers to 1.1.3" << layer;
    QTest::newRow("a layer, to a cue by name") << layer << "copy to Chorus" << "?Replace Towers in 2.0.7 Chorus?" << "";
    QTest::newRow("a layer, to a song") << layer << "copy to AC/DC" << "A layer goes in a cue" << "";
    QTest::newRow("a layer, moved to a cue by name") << layer << "move layer to Bow" << "No lights and no cue are called" << "";
    QTest::newRow("a hit, to a cue") << hit << "copy to 1.2.5" << "copied 1.0.2.H1 Boom as 1.2.5.H1 Boom" << thriller + "/1.2.5.H1";
    QTest::newRow("a hit, to a song") << hit << "copy to AC/DC" << "copied 1.0.2.H1 Boom to AC/DC" << "/Fall/Set 1/AC/DC/Boom";
    QTest::newRow("a hit, to a list") << hit << "copy to Set 2" << "copied 1.0.2.H1 Boom to /Fall/Set 2" << "/Fall/Set 2/Boom";
    QTest::newRow("a hit, to a production") << hit << "copy to Fall" << "copied 1.0.2.H1 Boom to /Fall" << "/Fall/Hits/Boom";
    // The song it is in: that, not its whole cue list.
    QTest::newRow("a song, onto a song") << thriller << "copy to AC/DC" << "?Replace the song 2 — AC/DC? It has 2 cues." << "";
    QTest::newRow("a song, by the other's number") << thriller << "copy to 2" << "?Replace the song 2 — AC/DC?" << "";
    QTest::newRow("a song, to a new one") << thriller << "copy to Finale" << "copied the song 1 — Thriller as new song 4 — Finale"
                                          << "/Fall/Set 1/Finale/4.0.1";
    QTest::newRow("a song, to a list") << thriller << "copy to Set 2" << "copied the song 1 — Thriller as new song 2 — Thriller in Set 2"
                                       << "/Fall/Set 2/Thriller/2.0.1";
    QTest::newRow("a song, to a path") << thriller << "copy to /Spring/Songs" << "copied the song 1 — Thriller as new song 2 — Thriller in Songs"
                                       << "/Spring/Songs/Thriller/2.0.1";
    QTest::newRow("a song, to a production") << thriller << "copy to /Spring" << "A song goes onto a song, or into a cue list." << "";
    // The list, the production.
    QTest::newRow("a list, onto a list") << "/Fall/Set 1" << "copy to Set 2" << "?Replace the cue list Set 2?" << "";
    QTest::newRow("a list, into a production") << "/Fall/Set 1" << "copy to Spring" << "copied the cue list Set 1 into Spring as Set 1"
                                               << "/Spring/Set 1";
    QTest::newRow("a list, to a new one") << "/Fall/Set 1" << "copy to Set 9" << "copied the cue list Set 1 as new list Set 9" << "/Fall/Set 9";
    QTest::newRow("a production") << "/Fall" << "copy to Winter" << "copied the production Fall as new production Winter" << "/Winter";
    QTest::newRow("a production, by its path") << "/Fall" << "copy to /Spring" << "?Replace the production Spring?" << "";

    // From anywhere else, by its number.
    for (const char *from : { "/Fall/Set 1", "/Fall/Set 1/AC/DC/2.0.1", "/Fall", "/" })
    {
        const QByteArray in = QByteArray(" in ") + from;
        QTest::newRow("a song" + in) << from << "copy 1.2.3 to Thriller" << "copied 1.2.3 as new cue 1.2.6 in Thriller" << thriller + "/1.2.6";
        QTest::newRow("a list" + in) << from << "copy 1.2.3 to Set 2" << "copied 1.2.3 as new cue 1.0.2 in /Fall/Set 2"
                                     << "/Fall/Set 2/Encore/1.0.2";
        QTest::newRow("a number" + in) << from << "copy 1.2.3 to 2.0.9" << "copied 1.2.3 as new cue 2.0.9" << "/Fall/Set 1/AC/DC/2.0.9";
        QTest::newRow("a name" + in) << from << "copy 1.2.3 to Chorus" << "?Replace 2.0.7 Chorus? It has 1 layer." << "";
    }
    QTest::newRow("cue, said") << "/Fall/Set 1" << "copy cue 1.2.3 to cue Chorus" << "?Replace 2.0.7 Chorus?" << "";
    QTest::newRow("a path to it") << "/Fall/Set 2/Encore" << "copy /Fall/Set 1/Thriller/1.2.3 to 1.0.9" << "copied 1.2.3 as new cue 1.0.9"
                                  << "/Fall/Set 2/Encore/1.0.9";
    QTest::newRow("a path from it") << "/Fall/Set 1" << "copy 1.2.3 to /Fall/Set 2/Encore/1.0.1" << "copied 1.2.3 onto 1.0.1 Bow"
                                    << "/Fall/Set 2/Encore/1.0.1";
    QTest::newRow("a song by its name") << "/Fall/Set 1" << "copy Thriller to Finale" << "copied the song 1 — Thriller as new song 4 — Finale"
                                        << "/Fall/Set 1/Finale/4.0.1";
    QTest::newRow("a song by its path") << "/Spring" << "copy /Fall/Set 1/Thriller to Songs"
                                        << "copied the song 1 — Thriller as new song 2 — Thriller in Songs" << "/Spring/Songs/Thriller/2.0.1";
    QTest::newRow("several, to a song") << "/Fall/Set 1" << "copy 1.0.1 thru 1.1.3 to AC/DC"
                                        << "copied 3 cues (1.0.1, 1.0.2, 1.1.3) as new cues 2.0.8 thru 2.0.10 in AC/DC" << "/Fall/Set 1";
    QTest::newRow("several, selected") << thriller + "/1.0.1 thru 1.1.3" << "copy to Preshow"
                                       << "copied 3 cues (1.0.1, 1.0.2, 1.1.3) as new cues 0.0.3 thru 0.0.5 in Preshow"
                                       << thriller + "/1.0.1 thru 1.1.3";
    QTest::newRow("several, onto one") << thriller + "/1.0.1 thru 1.1.3" << "copy to 2.0.1" << "3 cues are selected" << "";
    QTest::newRow("several, to a number that is free")
        << thriller + "/1.0.1 thru 1.1.3" << "copy to 2.0.9"
        << "copied 3 cues (1.0.1, 1.0.2, 1.1.3) as new cues 2.0.9, 2.0.10 and 2.0.11" << thriller + "/1.0.1 thru 1.1.3";
    QTest::newRow("its times") << "/Fall/Set 1" << "copy times 1.2.3 to AC/DC" << "Times go to cues" << "";

    // A name that fits several things: which. One that fits nothing.
    QTest::newRow("two songs") << "/Fall/Set 1" << "copy 1.2.3 to Encore"
                               << "There are 2 called “Encore”: type /Fall/Set 2/Encore or /Spring/Songs/Encore." << "";
    QTest::newRow("two cues") << "/Fall/Set 1" << "copy 1.2.3 to Verse" << "There are 2 called “Verse”: type 1.0.1 or 2.0.1." << "";
    QTest::newRow("this song's first") << "/Fall/Set 1/AC/DC" << "copy 1.2.3 to Verse" << "copied 1.2.3 onto 2.0.1 Verse"
                                       << "/Fall/Set 1/AC/DC/2.0.1";
    QTest::newRow("a song and a cue") << "/Fall/Set 1" << "copy 1.2.3 to Preshow" << "There are 2 called “Preshow”: type /Fall/Set 1/Preshow or 3.0.1." << "";
    QTest::newRow("a song and a cue, said") << "/Fall/Set 1" << "copy 1.2.3 to song Preshow" << "copied 1.2.3 as new cue 0.0.3 in Preshow"
                                            << "/Fall/Set 1/Preshow/0.0.3";
    QTest::newRow("a slip") << "/Fall/Set 1" << "copy 1.2.3 to Thrillr" << "Nothing is called “Thrillr”. Did you mean Thriller?" << "";
    QTest::newRow("a production, for a cue") << "/Fall/Set 1" << "copy 1.2.3 to Spring"
                                             << "Spring is a production: say which of its cue lists, to /Spring/Songs." << "";
    QTest::newRow("lights") << "/Fall/Set 1" << "copy 1.2.3 to Towers" << "Towers is lights" << "";
    QTest::newRow("no such song") << "/Fall/Set 1" << "copy 1.2.3 to song Nope" << "No song “Nope” in Set 1." << "";
    QTest::newRow("nothing there") << "/Fall/Set 1" << "copy 1.2.3 to /Fall/Set 2/Nope" << "Nothing in /Fall/Set 2 is called “Nope”." << "";
    QTest::newRow("nothing at all") << "/Fall/Set 1" << "copy 1.2.3 to bar"
                                    << "?No cue, song or cue list is called “bar”. Make it a new cue, a copy of 1.2.3 right after it?" << "";
}

void CommandPath_Test::copyFromWhereItIs()
{
    QFETCH(QString, where);
    QFETCH(QString, line);
    QFETCH(QString, says);
    QFETCH(QString, then);
    auto name = [this](const char *number, const char *name) { return m_st->renameNode(cueOf(number), name); };
    QVERIFY(name("2.0.7", "Chorus") && name("1.0.1", "Verse") && name("2.0.1", "Verse"));
    if (line.contains("Preshow") && line.startsWith("copy 1.2.3"))
        QVERIFY(name("3.0.1", "Preshow"));
    const quint32 colour = m_doc->palettes().isEmpty() ? QLCPalette::invalidId() : m_doc->palettes().first()->id();
    QVERIFY(colour != QLCPalette::invalidId());
    for (const char *n : { "1.0.2", "1.2.3", "1.2.5", "2.0.7" })
    {
        const quint32 layer = layerOn(n, "Towers");
        Look look = m_st->lookForPalette(colour);
        if (cueOf(n) == cueOf("2.0.7"))
            look.none = true;                   // another than what comes
        QVERIFY(m_st->setLayerLook(cueOf(n), layer, look));
    }
    m_st->addHit(HitScope::Cue, cueOf("1.0.2"), "Boom");
    m_st->addCueList(m_fall, "Empty", ListMode::Tracking);
    at(where);
    const QString before = tree();
    const Cmd::Result r = go(line);
    const bool asks = says.startsWith('?');
    const QString said = QString(r.message).remove("✓ ");
    QVERIFY2(said.startsWith(asks ? says.mid(1) : says), qPrintable(r.message));
    QCOMPARE(!r.question.isEmpty(), asks);
    QCOMPARE(r.ok, !then.isEmpty());
    if (r.ok)
    {
        QCOMPARE(here(), then);
        QVERIFY(tree() != before);
        QVERIFY(m_st->undo());                  // one step
    }
    QCOMPARE(tree(), before);
}

/* copy 1.2.3 to bar, nothing of that name: a slip leaves no stray cue. */
void CommandPath_Test::aCopyWithANewNameAsks()
{
    at("/Fall/Set 2");
    const int cues = int(m_st->cueList(m_set1)->cues.count());
    at("/Fall/Set 1");
    QVERIFY(!go("copy 1.2.3 to bar").question.isEmpty());
    QVERIFY(go("n").ok);
    QCOMPARE(m_st->cueList(m_set1)->cues.count(), cues);
    QVERIFY(!go("copy 1.2.3 to bar").question.isEmpty());
    const Cmd::Result r = go("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(m_st->cueList(m_set1)->cues.count(), cues + 1);
    QCOMPARE(m_st->cue(m_ctx.cue)->name, QString("bar"));
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.2.4"));
    QVERIFY(m_st->undo());                      // copied and named: one step
    QCOMPARE(m_st->cueList(m_set1)->cues.count(), cues);
    // copy 1.2.3 alone is for paste, as copy cue 1.2.3 is.
    at("/Fall/Set 1");
    QVERIFY(go("copy 1.2.3").ok);
    QVERIFY(go("cd 2.0.7").ok && go("paste").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/AC/DC/2.0.8"));
}

/* Tab after copy … to: the kinds of thing that take it. */
void CommandPath_Test::tabWhereACopyGoes()
{
    layerOn("1.0.2", "Towers");
    at("/Fall/Set 1");
    QCOMPARE(names("copy to "), QStringList({ "Set 2", "Songs", "Spring" }));
    QStringList to = names("copy 1.2.3 to ");
    QCOMPARE(to.first(), QString("0.0.1"));
    QVERIFY(!to.contains("1.2.3") && !to.contains("Set 1") && !to.contains("Spring"));
    QVERIFY(to.contains("Thriller") && to.contains("Set 2"));
    QCOMPARE(names("copy 1.2.3 to T"), QStringList({ "Thriller" }));
    QCOMPARE(completed("copy 1.2.3 to Set"), QString("copy 1.2.3 to Set 2 "));
    at("/Fall/Set 1/Thriller/1.0.2");
    to = names("copy to ");
    QCOMPARE(to.first(), QString("1.1.3"));
    QVERIFY(to.contains("AC/DC") && to.contains("Set 2") && !to.contains("Set 1"));
    at("/Fall/Set 1/Thriller/1.0.2/Towers");
    to = names("copy to ");
    QVERIFY(to.contains("1.1.3") && !to.contains("AC/DC") && !to.contains("Set 2"));
    at("/Fall/Set 1/Thriller");
    QCOMPARE(names("copy to "), QStringList({ "Preshow", "AC/DC", "Set 2", "Songs" }));
    at("/Fall");
    QCOMPARE(names("copy to "), QStringList({ "Spring" }));
}

/****************************************************************************
 * open, close
 ****************************************************************************/

void CommandPath_Test::openAndClose_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("rows");      // opened +, closed -, neither: empty
    QTest::addColumn<QString>("to");        // where the line is after
    QTest::addColumn<QString>("said");
    const QString cue = "/Fall/Set 1/Thriller/1.0.2", song = "/Fall/Set 1/Thriller";
    auto t = [](const char *name) -> QTestData & { return QTest::newRow(name); };

    // One level down, whatever the prompt ends in.
    t("a production") << "/Fall" << "open" << "+/Fall" << "/Fall" << "opened Fall: 2 cue lists and hits";
    t("a production, by a dot") << "/Fall" << "." << "+/Fall" << "/Fall" << "opened Fall: 2 cue lists and hits";
    t("a list") << "/Fall/Set 1" << "." << "+/Fall/Set 1" << "/Fall/Set 1" << "opened Set 1: 4 songs, 11 cues, 0.0.1 to 3.0.1";
    t("a song") << song << "." << "+" + song << song << "opened Thriller: 5 cues, 1.0.1 to 1.2.5";
    t("a cue") << cue << "." << "+" + cue << cue << "opened 1.0.2: 3 layers · 1 hit";
    t("only what tracks in") << song + "/1.1.3" << "open" << "+" + song + "/1.1.3" << song + "/1.1.3"
                             << "opened 1.1.3: no layers of its own · 3 carried in";
    t("an empty cue") << song + "/1.0.1" << "open" << "" << song + "/1.0.1" << "1.0.1 has nothing below it.";
    t("a layer with a child") << cue + "/Towers" << "." << "+" + cue + "/Towers" << cue + "/Towers" << "opened Towers: 1 child layer";
    t("a layer") << cue + "/Cyc" << "." << "" << cue + "/Cyc" << "Cyc has nothing below it.";
    t("the top") << "/" << "." << "+/" << "/" << "opened /: 2 productions";

    // By name or number: the line goes there.
    t("a cue from anywhere") << "/" << "open 1.0.2" << "+" + cue << cue << "opened 1.0.2: 3 layers · 1 hit";
    t("a dot and a number") << "/Fall/Set 1/AC/DC" << ". 1.0.2" << "+" + cue << cue << "opened 1.0.2: 3 layers · 1 hit";
    t("a short number") << song << "open 2" << "+" + cue << cue << "opened 1.0.2: 3 layers · 1 hit";
    t("a song by name") << "/Fall" << "OPEN thriller" << "+" + song << song << "opened Thriller: 5 cues, 1.0.1 to 1.2.5";
    t("up") << cue + "/Cyc" << "open .." << "+" + cue << cue << "opened 1.0.2: 3 layers · 1 hit";
    t("a path") << "/Spring" << "open /Fall/Set 2" << "+/Fall/Set 2" << "/Fall/Set 2" << "opened Set 2: 1 song, 1 cue, 1.0.1";
    t("nobody's name") << song << "open Finale" << "" << song << "";

    // The way back.
    t("close a cue") << cue << "close" << "-" + cue << cue << "closed 1.0.2";
    t("close from a layer") << cue + "/Cyc" << "close" << "-" + cue << cue << "closed 1.0.2";
    t("close the layer") << cue + "/Towers" << "close" << "-" + cue + "/Towers" << cue + "/Towers" << "closed Towers";
    t("close a hit's cue") << cue + ".H1" << "close 1.0.2" << "-" + cue << cue << "closed 1.0.2";
    t("close what it is in") << cue << "close Thriller" << "-" + song << song << "closed Thriller";
    t("close up") << cue << "close .." << "-" + song << song << "closed Thriller";
    t("close another") << cue << "close AC/DC" << "-/Fall/Set 1/AC/DC" << cue << "closed AC/DC";
    t("close everything") << song << "close /" << "-/" << "/" << "closed /";
}

void CommandPath_Test::openAndClose()
{
    QFETCH(QString, from);
    QFETCH(QString, line);
    QFETCH(QString, rows);
    QFETCH(QString, to);
    QFETCH(QString, said);
    const quint32 towers = layerOn("1.0.2", "Towers");
    layerOn("1.0.2", "Cyc");
    Target child;
    child.fixtures << m_doc->fixtures().first()->id();
    QVERIFY(m_st->addChildLayer(cueOf("1.0.2"), towers, child) != invalidId());
    m_st->addHit(HitScope::Cue, cueOf("1.0.2"), "Boom");
    at(from);
    const QString before = tree();
    const Cmd::Result r = go(line);
    QCOMPARE(r.ok, !said.isEmpty());
    if (!said.isEmpty())
        QCOMPARE(r.message, said);
    const QString sign = r.fold == Cmd::Result::Opened ? "+" : r.fold == Cmd::Result::Closed ? "-" : QString();
    QCOMPARE(sign.isEmpty() ? sign : sign + m_cmd->path(r.foldAt), rows);
    QCOMPARE(here(), to);
    QCOMPARE(tree(), before);               // it shows, it changes nothing
    QVERIFY(!m_st->canUndo() || m_st->undoText() != line);
    if (to != from)
    {
        QVERIFY(go("cd -").ok);
        QCOMPARE(here(), from);
    }
}

void CommandPath_Test::aDotIsNoNumber()
{
    // Two dots go up, one opens; `./` and a name go there, as in a shell.
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("./1.0.2").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2"));
    const Cmd::Result up = go("..");
    QVERIFY(up.ok && up.fold == Cmd::Result::AsItIs);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    QVERIFY(go("cd .").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    // A half-typed number is none.
    for (const char *line : { ".5", "...", ".open", "1." })
    {
        const Cmd::Result r = go(line);
        QVERIFY2(!r.ok && r.fold == Cmd::Result::AsItIs, line);
        QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    }
}

void CommandPath_Test::openIsNoStageWord()
{
    // Lights called "Close Wash" are still theirs to set.
    at("/Fall/Set 1/Thriller/1.0.2");
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Close Wash");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_doc->fixtures().first()->id());
    QVERIFY(go("close wash dimmer 50").ok);
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->layers.count(), 1);
    // A curtain is not opened by it, and the line is read as what it says.
    const Cmd::Result r = go("open the main drape slowly");
    QVERIFY(!r.ok && r.fold == Cmd::Result::AsItIs);
    QCOMPARE(m_cmd->classifyFailure("open the main drape slowly", m_ctx, r.unparsed).kind, Cmd::Failure::Language);
    // A slip in a name is a place's.
    QCOMPARE(m_cmd->suggest("open Thrillr", m_ctx), QString("open Thriller"));
}

void CommandPath_Test::tabAfterOpen()
{
    at("/Fall/Set 1");
    const QStringList places = names("cd ");
    QVERIFY(places.contains("Thriller"));
    QCOMPARE(names("open "), places);
    QCOMPARE(names("close "), places);
    QCOMPARE(names(". "), places);
    QCOMPARE(completed("open Thr"), QString("open Thriller "));
    QCOMPARE(completed(". Thr"), QString(". Thriller "));
    QCOMPARE(completed("clo"), QString("close "));
}

void CommandPath_Test::aCommandForOneCue_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("same");      // the line that does it on the selected cue
    QTest::newRow("fade") << "cue 1.0.2 fade 3" << "fade 3";
    QTest::newRow("short number") << "cue 0.2 fade 3" << "fade 3";
    QTest::newRow("two fades") << "cue 1.0.2 fade in 3 out 5" << "fade in 3 out 5";
    QTest::newRow("hold") << "cue 1.0.2 hold 4" << "hold 4";
    QTest::newRow("skip") << "cue 1.0.2 skip" << "skip";
    QTest::newRow("a mode") << "cue 1.0.2 block" << "block";
    QTest::newRow("a look on lights") << "cue 1.0.2 Towers colour Blue" << "Towers colour Blue";
    QTest::newRow("a look of the cue") << "cue 1.0.2 colour Blue" << "cue look colour Blue";
    QTest::newRow("cue look") << "cue 1.0.2 look colour Blue" << "cue look colour Blue";
    QTest::newRow("a note") << "cue 1.0.2 note Wait for the bow" << "note Wait for the bow";
    QTest::newRow("dup") << "cue 1.0.2 dup" << "dup";
    QTest::newRow("delete") << "cue 1.0.2 delete" << "delete";
    QTest::newRow("a copy") << "cue 1.0.2 copy to 1.0.9" << "copy to 1.0.9";
}

void CommandPath_Test::aCommandForOneCue()
{
    QFETCH(QString, line);
    QFETCH(QString, same);
    at("/Fall/Set 1/Thriller/1.0.2");
    // But for the ids: those go on through an undo.
    auto show = [this]() {
        static const QRegularExpression ids("(ID|Chaser|Collection)=\"\\d+\"|<Generated[^>]*>");
        return tree().remove(ids);
    };
    const QString before = show();
    for (const char *name : { "", "Verse" })
    {
        QVERIFY(m_st->renameNode(cueOf("1.0.2"), name) || *name == '\0');
        const QString named = show();
        at("/Fall/Set 1/Thriller/1.0.2");
        Cmd::Result r = go(same);
        QVERIFY2(r.ok, qPrintable(r.message));
        const QString want = show(), wantHere = here();
        QVERIFY(want != named);
        QVERIFY(m_st->undoShared());
        QCOMPARE(show(), named);
        // From another cue, which it leaves for that one.
        at("/Fall/Set 1/Thriller/1.2.3");
        r = go(line);
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(show(), want);
        QCOMPARE(here(), wantHere);
        QVERIFY(m_st->undoShared());
        QCOMPARE(show(), named);
    }
    QVERIFY(before != show());
}

void CommandPath_Test::aCueKeepsItsName_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("offer");
    QTest::newRow("another name") << "cue 1.0.2 Hero" << "cue 1.0.2 rename Hero";
    QTest::newRow("in the song's numbers") << "cue 0.2 Hero" << "cue 1.0.2 rename Hero";
    QTest::newRow("by its name") << "cue Verse Hero" << "cue 1.0.2 rename Hero";
    QTest::newRow("no command after all") << "cue 1.0.2 Fade to black" << "";
}

void CommandPath_Test::aCueKeepsItsName()
{
    QFETCH(QString, line);
    QFETCH(QString, offer);
    nameCues();
    at("/Fall/Set 1/Thriller");
    const QString before = tree();
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    QCOMPARE(r.offer, offer);
    QCOMPARE(tree(), before);
    if (offer.isEmpty())
        QVERIFY2(r.message.contains("cue 1.0.2 rename \"Fade to black\""), qPrintable(r.message));
    else
    {
        QCOMPARE(r.message, QString("Cue 1.0.2 is called Verse."));
        QVERIFY(go(offer).ok);
        QCOMPARE(m_st->cue(cueOf("1.0.2"))->name, QString("Hero"));
        QVERIFY(go("cue 1.0.2 \"Fade 3\"").ok);
        QCOMPARE(m_st->cue(cueOf("1.0.2"))->name, QString("Fade 3"));
    }
}

void CommandPath_Test::aCueByItsName()
{
    nameCues();
    at("/Fall/Set 1/Thriller");
    Cmd::Result r = go("cue verse");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller/1.0.2"));
    QCOMPARE(r.message, QString("✓ cue 1.0.2 Verse"));
    r = go("cue Chorus fade 7");            // this song's
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->fadeIn, uint(7000));
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->name, QString("Chorus"));
    at("/Fall/Set 1/Preshow");              // two, neither here
    const QString before = tree();
    r = go("cue Chorus");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("cue 1.1.3 or 2.0.7"), qPrintable(r.message));
    QVERIFY(!go("cue Bridge").ok);
    QCOMPARE(tree(), before);
}

void CommandPath_Test::operateAsksFirst_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("asks");
    QTest::newRow("a cue") << "delete 1.0.1" << "In Operate: delete cue 1.0.1?";
    QTest::newRow("after its number") << "cue 1.0.1 delete" << "In Operate: delete cue 1.0.1?";
    QTest::newRow("several") << "delete 0.0.1 thru 1.0.1" << "In Operate: delete 3 cues, 0.0.1 thru 1.0.1?";
    QTest::newRow("the range first") << "cue 0.0.1 thru 1.0.1 delete" << "In Operate: delete 3 cues, 0.0.1 thru 1.0.1?";
    QTest::newRow("a layer") << "delete layer Towers" << "In Operate: delete the layer Towers of 1.0.2?";
    QTest::newRow("GO's production") << "production Spring current" << "In Operate: make Spring the current production, which GO plays?";
    QTest::newRow("no production") << "production none"
                                   << "In Operate: have no current production, so GO plays the show's main cue list?";
    QTest::newRow("a palette") << "palette Blue delete" << "In Operate: delete the palette Blue?";
}

void CommandPath_Test::operateAsksFirst()
{
    QFETCH(QString, line);
    QFETCH(QString, asks);
    QVERIFY(m_st->setCurrentProduction(m_fall));
    layerOn("1.0.2", "Towers");
    at("/Fall/Set 1/Thriller/1.0.2");
    m_doc->setMode(Doc::Operate);
    auto state = [this]() {
        return tree() + QString::number(m_st->currentProduction()) + QString::number(m_doc->palettes().count());
    };
    const QString before = state();
    Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    QCOMPARE(r.question, asks);
    QCOMPARE(state(), before);
    QVERIFY(go("n").ok);
    QCOMPARE(state(), before);
    QVERIFY(!go("y").ok);                   // no more question to answer
    QCOMPARE(state(), before);
    QVERIFY(!go(line).ok);
    r = go("y");
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message));
    const QString after = state();
    QVERIFY(after != before);
    m_doc->setMode(Doc::Design);
    // In Design at once; and with `anyway` in Operate.
    for (const Doc::Mode mode : { Doc::Design, Doc::Operate })
    {
        cleanup();
        init();
        QVERIFY(m_st->setCurrentProduction(m_fall));
        layerOn("1.0.2", "Towers");
        at("/Fall/Set 1/Thriller/1.0.2");
        m_doc->setMode(mode);
        r = go(mode == Doc::Operate ? line + " anyway" : line);
        QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message));
        QCOMPARE(m_doc->palettes().count(), line.startsWith("palette") ? 0 : 1);
        m_doc->setMode(Doc::Design);
    }
}

void CommandPath_Test::whatIsNewIsSaid()
{
    at("/Fall/Set 1/Thriller/1.0.2");
    const QList<QPair<QString, QString>> lines {
        { "cue 1.0.22", "✓ New cue 1.0.22" }, { "cue 0.23 Bridge", "✓ New cue 1.0.23 Bridge" }, { "cue + Out", "✓ New cue 1.0.24 Out" },
        { "song Billie Jean", "✓ New song Billie Jean." }, { "list Encores", "✓ New cue list Encores." },
        { "production Summer", "✓ New production Summer." } };
    for (const auto &l : lines)
    {
        const Cmd::Result r = go(l.first);
        QVERIFY2(r.ok, qPrintable(l.first + ": " + r.message));
        QCOMPARE(r.message, l.second);
    }
    // Going to one there is, is not news.
    for (const char *line : { "list Encores", "production Fall" })
        QVERIFY(!go(line).message.contains("New"));
    QVERIFY(!go("cue 1.0.2").message.contains("New"));
}

void CommandPath_Test::aSlipOfANameAsks_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("asks");
    QTest::newRow("song") << "song Thriler" << "There is a song Thriller. Make a new one called Thriler?";
    QTest::newRow("section") << "section Preshw" << "There is a section Preshow. Make a new one called Preshw?";
    QTest::newRow("list, no space") << "list Set1" << "There is a cue list Set 1. Make a new one called Set1?";
    QTest::newRow("production") << "production Fal" << "There is a production Fall. Make a new one called Fal?";
    QTest::newRow("another number") << "list Set 3" << "";
    QTest::newRow("another name") << "song Billie Jean" << "";
    QTest::newRow("in quotes, meant") << "song \"Thriler\"" << "";
}

void CommandPath_Test::aSlipOfANameAsks()
{
    QFETCH(QString, line);
    QFETCH(QString, asks);
    at("/Fall/Set 1");
    const QString before = tree();
    Cmd::Result r = go(line);
    QCOMPARE(r.question, asks);
    QCOMPARE(r.ok, asks.isEmpty());
    if (!asks.isEmpty())
    {
        QCOMPARE(tree(), before);
        QVERIFY(go("n").ok);
        QCOMPARE(tree(), before);
        QVERIFY(!go(line).ok);
        r = go("y");
    }
    QVERIFY2(r.ok && r.message.contains("New "), qPrintable(r.message));
    QVERIFY(tree() != before);
}

void CommandPath_Test::renameAloneKeepsTheName()
{
    nameCues();
    for (const char *place : { "/Fall/Set 1/Thriller/1.0.2", "/Fall/Set 1/Thriller" })
        for (const char *line : { "rename", "name" })
        {
            at(place);
            const QString before = tree();
            const Cmd::Result r = go(line);
            QVERIFY(!r.ok);
            QVERIFY2(r.message.contains(QString("%1 \"\"").arg(line)), qPrintable(r.message));
            QCOMPARE(tree(), before);
        }
    at("/Fall/Set 1/Thriller/1.0.2");
    QVERIFY(go("rename \"\"").ok);
    QVERIFY(m_st->cue(cueOf("1.0.2"))->name.isEmpty());
}

void CommandPath_Test::undoSeveral()
{
    at("/Fall/Set 1/Thriller/1.0.2");
    QStringList was { tree() };
    for (const char *line : { "fade 1", "fade 2", "fade 3" })
    {
        QVERIFY(go(line).ok);
        was << tree();
    }
    for (const char *line : { "undo Towers", "undo 0", "undo -1", "undo 2 3" })
    {
        QVERIFY(!go(line).ok);
        QCOMPARE(tree(), was.last());
    }
    Cmd::Result r = go("undo 2");
    QVERIFY(r.ok);
    QCOMPARE(r.message, QString("Undid 2 changes: fade 3, fade 2"));
    QCOMPARE(tree(), was.at(1));
    QVERIFY(go("redo 2").ok);
    QCOMPARE(tree(), was.last());
    QVERIFY(go("undo").ok);
    QCOMPARE(tree(), was.at(2));
    r = go("undo 1000");
    QVERIFY(r.ok && r.message.endsWith("There is nothing more to undo."));
    QVERIFY(!go("undo 2").ok);
}

void CommandPath_Test::twoTimesOrACue()
{
    at("/Fall/Set 1/Thriller/1.0.2");
    const QString before = tree();
    Cmd::Result r = go("fade 3 5");             // 1.2.5, or out in 5?
    QVERIFY(!r.ok);
    QCOMPARE(r.message, QString("For two times: fade in 3 out 5. For cue 1.2.5: fade 3 1.2.5."));
    QVERIFY(!go("fade 3 4").ok);                // no cue ends in 4
    QCOMPARE(tree(), before);
    QVERIFY(go("fade 3 1.2.5").ok);
    QCOMPARE(m_st->cue(cueOf("1.2.5"))->fadeIn, uint(3000));
    QVERIFY(go("fade in 3 out 5").ok);
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->fadeOut, uint(5000));
}

void CommandPath_Test::aTimeHasAnEnd()
{
    at("/Fall/Set 1/Thriller/1.0.2");
    const QString before = tree();
    for (const char *line : { "fade nan", "fade 1e300", "fade 99999999999", "fade in 3 out inf", "hold nan", "hold 3000000", "follow -inf" })
    {
        QVERIFY2(!go(line).ok, line);
        QCOMPARE(tree(), before);
    }
    QVERIFY(go("hold inf").ok);         // till GO
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->hold, Function::infiniteSpeed());
    QVERIFY(go("hold 80000").ok);
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->hold, uint(80000000));
}

void CommandPath_Test::whatIsWrongIsSaid_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("message");
    QTest::addColumn<QString>("fix");
    QTest::newRow("a look's delay") << "delay 2" << "delay goes right after a look: Towers colour Blue delay 1" << "";
    QTest::newRow("a level") << "Towers dimmer 150" << "A level is 0 to 100, not 150." << "";
    QTest::newRow("a level, in percent") << "Towers dimmer 101%" << "A level is 0 to 100, not 101%." << "";
    QTest::newRow("no word") << "zzyzx" << "Don't know “zzyzx”. Type help for every word." << "";
    QTest::newRow("nearly a word") << "skipp" << "Don't know “skipp”. Did you mean “skip”? (help skip) Type help for every word." << "skip";
    QTest::newRow("off") << "Towers off" << "" << "Towers out";
    QTest::newRow("a palette alone") << "Towers blue" << "" << "Towers colour Blue";
    QTest::newRow("dim stays dim") << "Towers dim 50 col blu" << "" << "Towers dim 50 colour Blue";
    QTest::newRow("palette, and more") << "palette Blue delete now" << "palette <name> delete [anyway] -- then nothing more" << "";
}

void CommandPath_Test::whatIsWrongIsSaid()
{
    QFETCH(QString, line);
    QFETCH(QString, message);
    QFETCH(QString, fix);
    at("/Fall/Set 1/Thriller/1.0.2");
    const QString before = tree();
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    if (!message.isEmpty())
        QCOMPARE(r.message, message);
    QCOMPARE(m_cmd->suggest(line, m_ctx), fix);
    QCOMPARE(tree(), before);
    QCOMPARE(m_doc->palettes().count(), 1);
}

/****************************************************************************
 * Words of other systems
 ****************************************************************************/

int CommandPath_Test::levelOf(const QString &number, const QString &group) const
{
    Target t;
    for (const FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == group)
            t.groups << g->id();
    const CueList *l = m_st->cueList(m_set1);
    const ResolvedCue cue = m_st->resolved(*l).at(indexOfNumber(*l, number));
    const ResolvedLayer *layer = cue.layer(t);
    const Look look = layer == nullptr ? Look() : layer->values.value(KeyDimmer).look;
    const QLCPalette *p = look.palettes.isEmpty() ? nullptr : m_doc->palette(look.palettes.first());
    return p == nullptr ? -1 : qRound(p->intValue1() * 100.0 / 255.0);
}

void CommandPath_Test::levelsAsOnOtherDesks_data()
{
    QTest::addColumn<QStringList>("lines");
    QTest::addColumn<int>("level");
    auto row = [](const char *name, const QStringList &lines, int level) { QTest::newRow(name) << lines << level; };
    row("at", { "Towers at 50" }, 50);
    row("at one figure is that percent", { "Towers at 5" }, 5);
    row("@", { "Towers @ 40" }, 40);
    row("@ against it", { "Towers @40" }, 40);
    row("full", { "Towers full" }, 100);
    row("at full", { "Towers at full" }, 100);
    row("dimmer full", { "Towers dimmer full" }, 100);
    row("out", { "Towers out" }, 0);
    row("capitals", { "Towers Full" }, 100);
    row("a layer selected", { "Towers dimmer 20", "at 60" }, 60);
    row("a layer selected, full", { "Towers dimmer 20", "full" }, 100);
    row("up", { "Towers dimmer 50", "Towers +10" }, 60);
    row("down", { "Towers dimmer 50", "Towers -10" }, 40);
    row("up, with at", { "Towers dimmer 50", "Towers at +10" }, 60);
    row("up, the layer selected", { "Towers dimmer 50", "+10" }, 60);
    row("no more than full", { "Towers dimmer 95", "Towers +10" }, 100);
    row("no less than out", { "Towers dimmer 5", "Towers -10" }, 0);
    row("by a cue's number", { "Towers dimmer 50", "cue 1.0.2 Towers at 30" }, 30);
    row("with more after it", { "Towers full colour Blue" }, 100);
    row("and the fade", { "Towers at 50 fade 3/5" }, 50);
}

void CommandPath_Test::levelsAsOnOtherDesks()
{
    QFETCH(QStringList, lines);
    QFETCH(int, level);
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    for (const QString &line : lines)
    {
        const Cmd::Result r = go(line);
        QVERIFY2(r.ok, qPrintable(line + ": " + r.message));
        if (m_st->cue(m_ctx.cue)->layers.count() == 1)      // as the tab does: the layer just set
            m_ctx.layers = { { m_ctx.cue, m_st->cue(m_ctx.cue)->layers.first().id } };
    }
    QCOMPARE(levelOf("1.0.2", "Towers"), level);
}

void CommandPath_Test::aNamedLevelWins()
{
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(230);
    m_doc->addPalette(full);
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    QVERIFY(go("Towers full").ok);
    QCOMPARE(levelOf("1.0.2", "Towers"), 90);
}

/* Up by 10 over a range: each cue by its own 10, a cue that tracks too. */
void CommandPath_Test::levelsUpOverARange()
{
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    QVERIFY(go("Towers dimmer 50").ok);
    QVERIFY(go("cue 1.2.3").ok);
    QVERIFY(go("Towers dimmer 70").ok);
    QVERIFY(go("cue 1.0.2").ok);
    const Cmd::Result r = go("cue 1.0.2 thru 1.2.5 Towers +10");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(levelOf("1.0.2", "Towers"), 60);
    QCOMPARE(levelOf("1.1.3", "Towers"), 60);
    QCOMPARE(levelOf("1.2.3", "Towers"), 80);
    QCOMPARE(levelOf("1.2.5", "Towers"), 80);
    QVERIFY(go("undo").ok);
    QCOMPARE(levelOf("1.0.2", "Towers"), 50);
    QCOMPARE(levelOf("1.2.5", "Towers"), 70);
}

void CommandPath_Test::noLevelToChange_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("says");
    QTest::newRow("no level there") << "Cyc +10" << "has no level in this cue to change by +10";
    QTest::newRow("which lights") << "full" << "Say which lights: Towers full.";
    QTest::newRow("over 100") << "Towers at 150" << "A level is 0 to 100, not 150.";
    QTest::newRow("update") << "update Towers dimmer +10" << "type the level";
}

void CommandPath_Test::noLevelToChange()
{
    QFETCH(QString, line);
    QFETCH(QString, says);
    layerOn("1.0.2", "Cyc");
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    const QString before = tree();
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains(says), qPrintable(r.message));
    QCOMPARE(tree(), before);
}

/* "at" in a name is a word of the name. */
void CommandPath_Test::atInAName()
{
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    QVERIFY(go("cue 1.0.2 Meet at 8").ok);
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->name, QString("Meet at 8"));
}

void CommandPath_Test::inAndOutWithASlash()
{
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    const Cmd::Result r = go("fade 3/5.5");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->fadeIn, uint(3000));
    QCOMPARE(m_st->cue(cueOf("1.0.2"))->fadeOut, uint(5500));
    QVERIFY(go("cue 1.1.3 fade 2/4").ok);
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->fadeIn, uint(2000));
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->fadeOut, uint(4000));
    QVERIFY(go("cue 1.0.2").ok);
    QVERIFY(go("Towers at 50 fade 1/2").ok);
    const Look *look = m_st->cue(cueOf("1.0.2"))->layers.first().look(KeyDimmer);
    QVERIFY(look != nullptr);
    QCOMPARE(look->fadeIn, 1000);
    QCOMPARE(look->fadeOut, 2000);
}

/* On a cue with no name, words that read as a command are one: a sub-cue's
   number and two times end it as a cue's number does. */
void CommandPath_Test::aNumberThatEndsACommand()
{
    QVERIFY(m_st->addSubCue(cueOf("1.0.2"), "Turn") != invalidId());
    at("/Fall/Set 1/Thriller");
    // Read as the command, not taken as the cue's name (a link to a sub-cue is
    // refused, which is the command's answer).
    Cmd::Result r = go("cue 1.1.3 link 1.0.2.S1");
    QVERIFY2(!r.ok && r.message.contains("links or loops"), qPrintable(r.message));
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->name, QString());
    r = go("cue 1.1.3 fade 3/5");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->name, QString());
    QCOMPARE(m_st->cue(cueOf("1.1.3"))->fadeOut, uint(5000));
    // The sub-cue takes one too, and keeps its name.
    r = go("cue 1.0.2.S1 fade 2/4");
    QVERIFY2(r.ok, qPrintable(r.message));
    const Cue *turn = m_st->cue(m_ctx.cue);
    QVERIFY(turn != nullptr);
    QCOMPARE(turn->name, QString("Turn"));
    QCOMPARE(turn->fadeIn, uint(2000));
    r = go("cue 1.0.2.S1 Spin");
    QVERIFY(!r.ok);
    QCOMPARE(r.offer, QString("cue 1.0.2.S1 rename Spin"));
}

/* In Operate a paste with no room asks its own question, once; anyway: none.
   Only what deletes or changes what GO plays has Operate's. */
void CommandPath_Test::aPasteInOperateAsksOnce()
{
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.1 \"One\"").ok && go("cue 1.0.2 \"Two\"").ok && go("cue 1.0.3 \"Three\"").ok);
    QVERIFY(go("cue 1.0.1").ok);
    QVERIFY(go("copy").ok);
    m_doc->setMode(Doc::Operate);
    m_st->allowOperateEdits();
    QVERIFY(go("cue 1.0.2").ok);
    const int cues = int(m_st->cueList(m_set1)->cues.count());
    Cmd::Result r = go("paste");
    QVERIFY2(!r.question.isEmpty() && !r.question.contains("In Operate"), qPrintable(r.question));
    r = go("y");
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message + r.question));
    QCOMPARE(int(m_st->cueList(m_set1)->cues.count()), cues + 1);
    QVERIFY(go("undo").ok);
    QVERIFY(go("cue 1.0.2").ok);
    r = go("paste anyway");
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message + r.question));
    QCOMPARE(int(m_st->cueList(m_set1)->cues.count()), cues + 1);
    m_doc->setMode(Doc::Design);
}

void CommandPath_Test::editsInOperateAskOnce_data()
{
    QTest::addColumn<QString>("line");
    for (const char *line : { "fade 3", "Towers colour Blue", "skip", "name Hero", "cue 1.0.22", "cue + Out", "song Billie Jean",
                              "move 1.0.1 after 1.1.3", "renumber to 1.0.9", "release Towers", "note Wait", "track", "undo",
                              "cue 1.0.1 fade 3", "cue 1.0.1 thru 1.0.2 skip", "palette Blue rename Navy", "ls", "cue 1.0.1",
                              "cd ..", "help" })
        QTest::newRow(line) << line;
}

/* Typed in Operate, a change to a cue asks first and does nothing until y; a
   line that only looks, or goes somewhere, never asks. */
void CommandPath_Test::editsInOperateAskOnce()
{
    QFETCH(QString, line);
    const bool edits = !QStringList({ "palette Blue rename Navy", "ls", "cue 1.0.1", "cd ..", "help" }).contains(line);
    layerOn("1.0.2", "Towers");
    at("/Fall/Set 1/Thriller/1.0.2");
    m_doc->setMode(Doc::Operate);
    auto state = [this]() { return m_st->undoDepth(); };
    const QString before = tree();
    const int depth = state(), palettes = int(m_doc->palettes().count());
    Cmd::Result r = go(line);
    if (!edits)
    {
        QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message));
        return;
    }
    QVERIFY(!r.ok);
    QCOMPARE(r.question, QString("In Operate: change the show's cues? A change reaches the stage on its cue's next GO. "
                                 "Asked once, until you leave Operate."));
    QCOMPARE(tree(), before);
    QCOMPARE(state(), depth);
    QCOMPARE(int(m_doc->palettes().count()), palettes);
    QVERIFY(go("n").ok);
    QCOMPARE(state(), depth);
    QVERIFY(!go(line).question.isEmpty());
    r = go("y");
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message + r.question));
    QVERIFY(state() != depth);
}

/* One yes, to this question or to a delete's own, is enough until Operate is
   left. Rehearsal and Design don't ask. */
void CommandPath_Test::oneYesIsForAllOfOperate()
{
    layerOn("1.0.2", "Towers");
    at("/Fall/Set 1/Thriller/1.0.2");
    m_doc->setMode(Doc::Operate);
    QVERIFY(!go("fade 3").question.isEmpty());
    QVERIFY(go("y").ok);
    QVERIFY(go("fade 4").ok && go("skip").ok && go("undo").ok);
    // A delete goes on asking, about what it deletes.
    QCOMPARE(go("delete 1.0.1").question, QString("In Operate: delete cue 1.0.1?"));
    QVERIFY(go("n").ok);
    // Left, and in again: asked again; a delete's yes is a yes to this.
    m_doc->setMode(Doc::Design);
    QVERIFY(go("fade 5").ok);
    m_doc->setMode(Doc::Operate);
    QVERIFY(!go("fade 6").question.isEmpty());
    QVERIFY(!go("delete 1.0.1").question.isEmpty());
    QVERIFY(go("y").ok);
    QVERIFY(go("fade 6").ok);
    m_doc->setMode(Doc::Design);
    // Rehearsal: editing is open.
    m_doc->setRehearsalMode(true);
    QVERIFY(m_doc->mode() == Doc::Operate);
    QVERIFY(go("fade 7").ok);
    QVERIFY(go("delete 0.0.1").ok);
    m_doc->setMode(Doc::Design);
    // What isn't typed or done by hand is never held up.
    m_doc->setMode(Doc::Operate);
    int asked = 0;
    m_st->setOperateEditAsker([&asked]() { ++asked; return false; });
    const quint32 cue = m_ctx.cue;
    QVERIFY(m_st->setCuesSkipped({ cue }, true));
    QCOMPARE(asked, 0);
    ShowTreeByHand hand(m_st);
    QVERIFY(!hand->setCuesSkipped({ cue }, false));
    QVERIFY(!hand->setCuesSkipped({ cue }, false));     // the same click: one question
    QCOMPARE(asked, 1);
    QVERIFY(hand->isCueSkipped(cue));
    {
        const ShowTreeController::NeverAsk board(m_st);
        QVERIFY(hand->setCuesSkipped({ cue }, false));
    }
    QCoreApplication::processEvents();
    m_st->setOperateEditAsker([&asked]() { ++asked; return true; });
    QVERIFY(hand->setCuesSkipped({ cue }, true));
    QVERIFY(hand->setCuesSkipped({ cue }, false));
    QCOMPARE(asked, 2);
    // Nothing to change: nothing to ask.
    m_doc->setMode(Doc::Design);
    m_doc->setMode(Doc::Operate);
    QVERIFY(!hand->setCuesSkipped({ cue }, false));
    QCOMPARE(asked, 2);
    m_doc->setMode(Doc::Design);
}

void CommandPath_Test::wordsOfOtherSystems_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("offer");
    auto row = [](const char *line, const char *offer) { QTest::newRow(line) << line << offer; };
    row("time 3", "fade 3");
    row("time 3/5", "fade 3/5");
    row("label Hero", "rename Hero");
    row("label cue 1.1.3 Hero", "cue 1.1.3 rename Hero");
    row("cue 1.1.3 time 3", "cue 1.1.3 fade 3");
    row("cue 1.1.3 label Hero", "cue 1.1.3 rename Hero");
    row("rm 1.1.3", "delete 1.1.3");
    row("rm -rf 1.1.3", "delete 1.1.3");
    row("del", "delete");
    row("erase 1.1.3 thru 1.2.3", "delete 1.1.3 thru 1.2.3");
    row("cp 1.0.2 1.0.9", "copy 1.0.2 to 1.0.9");
    row("mv 1.0.2 1.1.3", "move 1.0.2 after 1.1.3");
    row("dir", "ls");
    row("goto 1.1.3", "cue 1.1.3");
    row("jump 1.1.3", "cue 1.1.3");
    row("go 1.1.3", "cue 1.1.3");
    row("goto Preshow", "cd Preshow");
}

void CommandPath_Test::wordsOfOtherSystems()
{
    QFETCH(QString, line);
    QFETCH(QString, offer);
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    const QString before = tree();
    const Cmd::Result r = go(line);
    QVERIFY2(!r.ok && r.question.isEmpty(), qPrintable(r.message));
    QCOMPARE(r.offer, offer);
    QCOMPARE(tree(), before);
    const Cmd::Result ours = go(offer);
    QVERIFY2(ours.ok, qPrintable(ours.message));
}

void CommandPath_Test::playIsNotTyped_data()
{
    QTest::addColumn<QString>("line");
    for (const char *line : { "go", "stop", "stop all", "back", "blackout" })
        QTest::newRow(line) << line;
}

void CommandPath_Test::playIsNotTyped()
{
    QFETCH(QString, line);
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok && r.offer.isEmpty());
    QVERIFY2(r.message.startsWith("What plays is run with its button or key"), qPrintable(r.message));
}

/* The show's own names come first. */
void CommandPath_Test::aNameBeforeAnotherSystemsWord()
{
    m_doc->fixtureGroups().first()->setName("Back");
    at("/Fall/Set 1/Thriller");
    QVERIFY(go("cue 1.0.2").ok);
    const Cmd::Result r = go("Back at 50");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(levelOf("1.0.2", "Back"), 50);
}

void CommandPath_Test::aSelectedCueThatIsGone_data()
{
    QTest::addColumn<QString>("line");
    for (const char *line : { "dup", "dup before 1.0.1", "copy to 1.0.9", "copy after 1.0.1", "move after 1.0.1", "copy" })
        QTest::newRow(line) << QString(line);
}

void CommandPath_Test::aSelectedCueThatIsGone()
{
    QFETCH(QString, line);
    at("/Fall/Set 1/Thriller");
    m_ctx.cue = cueOf("1.1.3");
    m_ctx.cues = { cueOf("1.0.2"), m_ctx.cue };
    for (quint32 id : QList<quint32>(m_ctx.cues))
        QVERIFY(m_st->removeCue(id));
    const QStringList before = numbers();
    const Cmd::Result r = go(line);
    QVERIFY2(!r.ok, qPrintable(r.message));
    QVERIFY(!r.message.isEmpty());
    QCOMPARE(numbers(), before);
}

QTEST_GUILESS_MAIN(CommandPath_Test)
