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

#include <QtTest>

#include "showtreecontroller.h"
#include "doc.h"

#include "commandpath_test.h"

using namespace ShowTree;
using Cmd = ShowTreeCommand;

/* /Fall/Set 1: Preshow (0), Thriller (1), AC/DC (2), 3 with no name.
   /Fall/Set 2: Encore (1). /Spring/Songs: another Encore (1). */
void CommandPath_Test::init()
{
    m_doc = new Doc(this);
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
    m_ctx.cue = cueOf("2.0.1");
    QCOMPARE(here(), QString("/Fall/Set 1/AC/DC"));

    // A sub-cue: its cue's song.
    QVERIFY(go("sub \"Hit\"").ok);
    QVERIFY(m_st->isSubCue(m_ctx.cue));
    QCOMPARE(here(), QString("/Fall/Set 1/AC/DC"));

    // A hit: where it fires.
    const quint32 cues = m_st->addHit(HitScope::Cue, cueOf("1.0.2"), "Boom");
    const quint32 lists = m_st->addHit(HitScope::List, m_set2, "Clap");
    const quint32 shows = m_st->addHit(HitScope::Production, m_fall, "Blackout");
    m_ctx.list = m_st->looksSection(m_fall);
    m_ctx.cue = cues;
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
    m_ctx.cue = lists;
    QCOMPARE(here(), QString("/Fall/Set 2"));
    m_ctx.cue = shows;
    QCOMPARE(here(), QString("/Fall/Hits"));

    // Two songs of one name are told apart by their numbers.
    QVERIFY(m_st->setSectionName(m_set1, m_st->sections(m_set1).at(2), "Thriller"));
    m_ctx = Cmd::Context();
    m_ctx.list = m_set1;
    m_ctx.section = "2";
    QCOMPARE(here(), QString("/Fall/Set 1/2 — Thriller"));
    at(here());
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
    QTest::newRow("a cue's number") << "/Fall/Set 1" << "cd 1.0.2" << "cue 1.0.2 goes to it" << "";
    QTest::newRow("a hit's number") << "/Fall/Set 1" << "cd H1" << "hit H1 goes to it" << "";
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
    // To the top, too; from a cue, back to its song.
    m_ctx = Cmd::Context();
    m_ctx.list = m_set1;
    m_ctx.cue = cueOf("1.0.2");
    at("/Spring");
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

void CommandPath_Test::lsListsAndSelectsNothing()
{
    m_ctx = Cmd::Context();
    m_ctx.production = m_fall;
    m_ctx.list = m_set1;
    m_ctx.cue = cueOf("1.0.2");
    m_st->addHit(HitScope::Cue, m_ctx.cue, "Boom <now>");

    Cmd::Result r = go("ls");
    QVERIFY(r.ok && r.keepSelection && !r.wentTo);
    QCOMPARE(r.message, QString("/Fall/Set 1/Thriller: 5 cues, 1.0.1 to 1.2.5"));
    for (const char *line : { "cue%201.0.1", "cue%201.2.5", "hit%201.0.2.H1" })
        QVERIFY2(r.help.contains(QString("href=\"ex:%1\"").arg(line)), qPrintable(r.help));
    QVERIFY(!r.help.contains("2.0.1"));             // another song's
    QVERIFY(r.help.contains("Boom &lt;now&gt;"));   // a name is a name, never markup
    QCOMPARE(cueHere(), QString("1.0.2"));

    r = go("ls ..");
    QCOMPARE(r.message, QString("/Fall/Set 1: 4 songs, 11 cues, 0.0.1 to 3.0.1"));
    QVERIFY2(r.help.contains(">AC/DC<") && r.help.contains("song 2 · 2 cues, 2.0.1 to 2.0.7"), qPrintable(r.help));
    r = go("ls -l /");
    QCOMPARE(r.message, QString("/: 2 productions"));
    QVERIFY(r.help.contains(">Fall<") && r.help.contains(">Spring<"));
    QCOMPARE(go("pwd").message, QString("/Fall/Set 1/Thriller"));
    QCOMPARE(cueHere(), QString("1.0.2"));

    // Every link in it is a line that runs.
    static const QRegularExpression link("href=\"ex:([^\"]*)\"");
    for (const char *line : { "ls", "ls ..", "ls ../..", "ls /", "ls /Fall/Hits" })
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

void CommandPath_Test::newCuesGoInTheSong()
{
    // One part so far: the number is of that part.
    at("/Fall/Set 1/AC/DC");
    Cmd::Result r = go("cue 4 \"Riff\"");
    QVERIFY2(r.ok && r.message.contains("cue 2.0.4 \"Riff\""), qPrintable(r.message));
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
    QCOMPARE(m_cmd->path(m_cmd->dirOf(m_ctx)), QString("/Fall/Set 1/Thriller"));
    QVERIFY(m_st->cueList(m_set1)->indexOf(m_ctx.cue) == m_st->cueList(m_set1)->indexOf(cueOf("1.2.5")) + 1);

    // copy and renumber: the part of the cue they are about.
    QVERIFY(go("copy 1.2.5 to 8").ok);
    QVERIFY(cueOf("1.2.8") != invalidId());
    r = go("renumber 1.1.3 to 7");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(cueOf("1.1.7") != invalidId() && cueOf("1.1.3") == invalidId());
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
    QCOMPARE(here(), QString("/Fall/Set 1/Thriller"));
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

    // Free numbers, with songs begun by hand: whole numbers, always.
    QVERIFY(m_st->setNumbering(m_fall, Numbering::Manual));
    QVERIFY(m_st->addSection(list, "By hand") != invalidId());
    m_ctx.cue = m_st->cueList(list)->cues.last().id;
    QCOMPARE(here(), QString("/Fall/Plain/By hand"));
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
    QCOMPARE(here(), QString("/Fall/Set 1/Billie Jean"));
    QCOMPARE(int(m_st->sections(m_set1).count()), count + 1);
    QVERIFY(go("song rename \"Beat It\"").ok);
    QCOMPARE(here(), QString("/Fall/Set 1/Beat It"));
    // production and list leave the song.
    QVERIFY(go("cd ../Thriller").ok && go("list \"Set 2\"").ok);
    QCOMPARE(here(), QString("/Fall/Set 2"));
    QVERIFY(go("production Spring").ok);
    QCOMPARE(here(), QString("/Spring"));
}

void CommandPath_Test::tabListsPlaces()
{
    at("/Fall/Set 1/Thriller");
    // Beside it, the next first; then beside the list, the production; up.
    QCOMPARE(names("cd "), QStringList({ "AC/DC", "3", "Preshow", "Thriller", "Set 2", "Set 1", "Spring", "Fall", "..", "/" }));
    QCOMPARE(completed("cd Pr"), QString("cd Preshow "));
    QCOMPARE(completed("cd 2"), QString("cd AC/DC "));          // by its number
    QCOMPARE(completed("cd ac/"), QString("cd AC/DC "));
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
    // What each is, and what Tab makes runs.
    const Cmd::Offer o = m_cmd->offer("cd Fall/Set 1/", m_ctx);
    QCOMPARE(o.choices.count(), 4);
    QCOMPARE(int(o.choices.at(1).kind), int(Cmd::SongChoice));
    QCOMPARE(o.choices.at(1).meaning, QString("song 1 · 5 cues, 1.0.1 to 1.2.5"));
    QCOMPARE(o.choices.at(1).shown, QString("Thriller"));           // the rest is in the line
    QCOMPARE(m_cmd->offer("cd thri", m_ctx).choices.first().shown, QString());
    for (int i = 0; i < o.choices.count(); ++i)
        QVERIFY(m_cmd->run(o.with(i), m_ctx).ok);
    QVERIFY(names("cd Fall/Set 1/Thriller/").isEmpty());
    // Clicked, after what is typed or in its place.
    QCOMPARE(m_cmd->placed("cd ", Cmd::ProductionChoice, m_fall, m_ctx), QString("cd Fall/"));
    QCOMPARE(m_cmd->placed("cd /Fall/", Cmd::ListChoice, m_set2, m_ctx), QString("cd /Fall/Set 2/"));
    QCOMPARE(m_cmd->placed("cd Spri", Cmd::ProductionChoice, m_fall, m_ctx), QString("cd Fall/"));
    QVERIFY(m_cmd->placed("cd ", Cmd::CueChoice, cueOf("1.0.1"), m_ctx).isEmpty());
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

QTEST_GUILESS_MAIN(CommandPath_Test)
