/*
  Q Light Controller Plus - Test Unit
  copycues_test.cpp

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

#include "copycues_test.h"
#include "showtreecontroller.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

/* /Fall/Set 1: song 1 in two parts, 1.2 (Alpha, Bravo, Charlie) and 1.3
   (Delta, Echo), then song 2 (Foxtrot). Set 2: Golf. */
void CopyCues_Test::init()
{
    m_doc = new Doc(this);
    for (const char *name : { "Towers", "Cyc", "AT-Spots" })
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(name + QStringLiteral(" 1"));
        f->setChannels(1);
        f->setAddress(m_doc->fixtures().count());
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    QLCPalette *half = new QLCPalette(QLCPalette::Dimmer, m_doc);
    half->setName("Half");
    half->setValue(127);
    m_doc->addPalette(half);

    ShowTreeController *st = m_doc->showTree();
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = st->addProduction("Fall", Numbering::ShowPartIteration);
    m_list = st->addCueList(m_ctx.production, "Set 1", ListMode::NonTracking);
    m_ctx.list = m_list;
    const QList<QPair<const char *, const char *>> show {
        { "1.2.1", "Alpha" }, { "1.2.2", "Bravo" }, { "1.2.3", "Charlie" }, { "1.3.1", "Delta" }, { "1.3.2", "Echo" },
        { "2.0.1", "Foxtrot" }
    };
    for (const auto &c : show)
        st->addCueNumbered(m_list, c.first, c.second);
    st->addCueNumbered(st->addCueList(m_ctx.production, "Set 2", ListMode::NonTracking), "1.0.1", "Golf");
    m_cmd = new ShowTreeCommand(m_doc, st);
    m_ctx.cue = id("Alpha");
    QVERIFY(run("Towers dimmer Half").ok);
    m_ctx.cue = invalidId();
    m_ctx.cues.clear();
    m_ctx.layer = invalidId();
}

void CopyCues_Test::cleanup()
{
    delete m_cmd;
    m_cmd = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

ShowTreeCommand::Result CopyCues_Test::run(const QString &line)
{
    const ShowTreeCommand::Result r = m_cmd->run(line, m_ctx);
    if (r.ok && r.answer == false && !r.keepSelection)
        m_ctx = r.context;
    return r;
}

quint32 CopyCues_Test::id(const QString &name) const
{
    for (const Production &p : m_doc->showTree()->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.name == name)
                    return c.id;
    return invalidId();
}

void CopyCues_Test::select(const QStringList &names)
{
    m_ctx.cues.clear();
    m_ctx.layer = invalidId();
    m_ctx.layers.clear();
    for (const QString &name : names)
        m_ctx.cues << id(name);
    m_ctx.cue = m_ctx.cues.value(0, invalidId());
}

quint32 CopyCues_Test::at(const QString &number) const
{
    const CueList *l = m_doc->showTree()->cueList(m_list);
    const int i = indexOfNumber(*l, number);
    return i < 0 ? invalidId() : l->cues.at(i).id;
}

QString CopyCues_Test::cues(const QString &from) const
{
    QStringList out;
    const CueList *l = m_doc->showTree()->cueList(m_list);
    for (int i = 0; i < l->cues.count(); ++i)
    {
        const QString number = m_doc->showTree()->cueNumber(*l, i);
        if (number.startsWith(from))
            out << number + ' ' + l->cues.at(i).name;
    }
    return out.join(", ");
}

QStringList CopyCues_Test::next(const QString &head) const
{
    const ShowTreeCommand::Offer offer = m_cmd->offer(head, m_ctx);
    QStringList out;
    for (const ShowTreeCommand::Choice &c : offer.choices)
        out << c.name;
    return offer.reads ? out : QStringList { "doesn't read" };
}

/* Each way to say which cues, with each ending. The cues' own numbers are
   1.2.1 to 1.2.3 and 1.3.1, 1.3.2. */
void CopyCues_Test::everyWayOfNamingThem_data()
{
    QTest::addColumn<QStringList>("selected");
    QTest::addColumn<QString>("cues");
    QTest::addColumn<QStringList>("are");
    const QStringList none, a { "Alpha" }, ab { "Alpha", "Bravo" }, ac { "Alpha", "Charlie" }, abc { "Alpha", "Bravo", "Charlie" };
    auto row = [](const char *name, const QStringList &selected, const QString &cues, const QStringList &are) {
        QTest::newRow(name) << selected << cues << are;
    };
    row("one", none, "1.2.1", a);
    row("one, another selected", { "Foxtrot" }, "1.2.1", a);
    row("one, with the word", none, "cue 1.2.1", a);
    row("one, by its name", none, "Alpha", a);
    row("the selected one", a, "", a);
    row("the selected one, with the word", a, "cue", a);
    row("a list", none, "1.2.1, 1.2.3", ac);
    row("a list with no comma", none, "1.2.1 1.2.3", ac);
    row("thru", none, "1.2.1 thru 1.2.2", ab);
    row("thru, with the word", none, "cue 1.2.1 thru 1.2.2", ab);
    row("a dash", none, "1.2.1-1.2.2", ab);
    row("a dash and gaps", none, "1.2.1 - 1.2.2", ab);
    row("a long dash", none, QString::fromUtf8("1.2.1–1.2.2"), ab);
    row("a longer dash", none, QString::fromUtf8("1.2.1—1.2.2"), ab);
    row("a dash and a list", none, "1.2.1-1.2.2, 1.2.3", abc);
    row("those selected", ab, "", ab);
    row("those selected, not side by side", ac, "", ac);
}

void CopyCues_Test::everyWayOfNamingThem()
{
    QFETCH(QStringList, selected);
    QFETCH(QString, cues);
    QFETCH(QStringList, are);
    ShowTreeController *st = m_doc->showTree();
    const QString before = this->cues();
    const int n = int(are.count());
    auto line = [&](const QString &verb, const QString &ending) { return QString("%1 %2 %3").arg(verb, cues, ending).simplified(); };
    // "1.3.2 Alpha, 1.3.3 Bravo", @a from the number of the first.
    auto as = [&](const QString &stem, int from) {
        QStringList out;
        for (int i = 0; i < n; ++i)
            out << QString("%1%2 %3").arg(stem).arg(from + i).arg(are.at(i));
        return out.join(", ");
    };
    auto redo = [&]() {
        QVERIFY(st->undoShared());
        QCOMPARE(this->cues(), before);
        select(selected);
    };
    const QString made = QString("1.3.1 Delta, %1, 1.3.%2 Echo").arg(as("1.3.", 2)).arg(2 + n);
    const QString points = QString("1.3.1 Delta, %1, 1.3.2 Echo").arg(as("1.3.1.", 5));

    for (const QString &verb : { QStringLiteral("copy"), QStringLiteral("dup") })
    {
        // after, with a cue in the way: y, n and Esc.
        select(selected);
        const int depth = st->undoDepth();
        ShowTreeCommand::Result r = run(line(verb, "after 1.3.1"));
        QVERIFY2(!r.ok && !r.question.isEmpty() && r.either, qPrintable(r.message));
        QCOMPARE(this->cues(), before);
        m_cmd->leaveIt(m_ctx);
        QCOMPARE(this->cues(), before);
        QCOMPARE(st->undoDepth(), depth);
        QVERIFY(!run(line(verb, "after 1.3.1")).ok);
        r = run("y");
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(this->cues("1.3."), made);
        QCOMPARE(st->undoDepth(), depth + 1);
        redo();
        QVERIFY(!run(line(verb, "after 1.3.1")).ok);
        r = run("n");
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(this->cues("1.3."), points);
        QCOMPARE(st->undoDepth(), depth + 1);
        redo();
        // Said at once, before or after, and by the cue's name.
        for (const QString &where : { QStringLiteral("after 1.3.1"), QStringLiteral("after cue 1.3.1"),
                                      QStringLiteral("before 1.3.2"), QStringLiteral("after Delta") })
        {
            r = run(line(verb, where + " anyway"));
            QVERIFY2(r.ok, qPrintable(where + ": " + r.message));
            QCOMPARE(this->cues("1.3."), made);
            redo();
            r = run(line(verb, where + " points"));
            QVERIFY2(r.ok, qPrintable(where + ": " + r.message));
            QCOMPARE(this->cues("1.3."), points);
            redo();
        }
        // Nothing in the way.
        r = run(line(verb, "after 1.3.2"));
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(this->cues("1.3."), "1.3.1 Delta, 1.3.2 Echo, " + as("1.3.", 3));
        redo();
        // to: one onto a cue asks as ever; several say what to type.
        r = run(line(verb, "to 1.3.2"));
        if (n == 1)
        {
            // Echo has nothing in it to lose; its name and number stay.
            QVERIFY2(r.ok && r.message.endsWith("1.2.1 Alpha onto 1.3.2 Echo"), qPrintable(r.message));
            QCOMPARE(int(st->cue(id("Echo"))->layers.count()), 1);
            QCOMPARE(this->cues(), before);
            redo();
        }
        else
        {
            QVERIFY2(!r.ok && r.message.contains(line(verb, "after 1.3.2").remove("cue ")), qPrintable(r.message));
            QCOMPARE(this->cues(), before);
        }
    }

    // With no ending: for paste, which has the same endings.
    select(selected);
    ShowTreeCommand::Result r = run(line("copy", QString()));
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(int(m_cmd->clipboard.cues.count()), n);
    QCOMPARE(this->cues(), before);
    r = run("paste after 1.3.1");
    QVERIFY(!r.question.isEmpty());
    QVERIFY(run("y").ok);
    QCOMPARE(this->cues("1.3."), made);
    redo();
    QVERIFY(run("paste before 1.3.2 points").ok);
    QCOMPARE(this->cues("1.3."), points);
    redo();
    select({ "Echo" });
    QVERIFY(run("paste").ok);
    QCOMPARE(this->cues("1.3."), "1.3.1 Delta, 1.3.2 Echo, " + as("1.3.", 3));
    redo();

    // Several to a number nothing has: from there on.
    if (n > 1)
    {
        QVERIFY(run(line("copy", "to 1.4.1")).ok);
        QCOMPARE(this->cues("1.4."), as("1.4.", 1));
        redo();
    }

    // move: the cues themselves.
    QVERIFY(!run(line("move", "after 1.3.1")).question.isEmpty());
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(this->cues("1.3."), made);
    QCOMPARE(int(st->cueList(m_list)->cues.count()), 6);
    redo();
    QVERIFY(run(line("move", "after 1.3.1 points")).ok);
    QCOMPARE(this->cues("1.3."), points);
    redo();
}

/* A layer goes into a cue, so before and after say so; copied, paste puts it
   in the cue selected; to takes the cue. */
void CopyCues_Test::aLayerGoesInACue()
{
    const QString before = cues();
    select({ "Alpha" });
    for (const char *line : { "copy layer Towers after 1.3.1", "copy Towers after 1.3.1", "copy layer Towers before 1.3.1" })
    {
        const ShowTreeCommand::Result r = run(line);
        QVERIFY(!r.ok);
        QVERIFY2(r.message.endsWith("copy layer Towers to 1.3.1."), qPrintable(r.message));
    }
    const quint32 layer = m_doc->showTree()->cue(m_ctx.cue)->layers.first().id;
    m_ctx.layer = layer;
    m_ctx.layers = { qMakePair(m_ctx.cue, layer) };
    ShowTreeCommand::Result r = run("copy after 1.3.1");
    QVERIFY2(!r.ok && r.message.contains("copy to 1.3.1") && r.message.contains("copy 1.2.1 after 1.3.1"), qPrintable(r.message));
    // As it says.
    QVERIFY(run("copy 1.2.1 after 1.3.1 anyway").ok);
    QVERIFY(m_doc->showTree()->undoShared());
    for (const char *line : { "copy layer Towers", "copy Towers", "copy layer" })
    {
        select({ "Alpha" });
        m_ctx.layer = layer;
        m_ctx.layers = { qMakePair(m_ctx.cue, layer) };
        r = run(line);
        QVERIFY2(r.ok && m_cmd->clipboard.layers.count() == 1 && m_cmd->clipboard.cues.isEmpty(),
                 qPrintable(QString("%1: %2").arg(line, r.message)));
    }
    // Pasted between cues: it can't be either.
    r = run("paste after 1.3.1");
    QVERIFY2(!r.ok && r.message.contains("select it, then paste"), qPrintable(r.message));
    select({ "Delta" });
    QVERIFY(run("paste").ok);
    QCOMPARE(int(m_doc->showTree()->cue(id("Delta"))->layers.count()), 1);
    select({ "Alpha" });
    QVERIFY(run("copy layer Towers to 1.3.2").ok);
    QCOMPARE(int(m_doc->showTree()->cue(id("Echo"))->layers.count()), 1);
    QCOMPARE(cues(), before);
}

void CopyCues_Test::whereThereIsRoomNothingIsAsked()
{
    ShowTreeCommand::Result r = run("copy 1.2.1-1.2.2 after 1.3.2");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 2 cues (1.2.1, 1.2.2) as new cues 1.3.3 and 1.3.4 after 1.3.2 Echo"));
    QCOMPARE(cues("2."), QString("2.0.1 Foxtrot"));
    // A gap is room too: 1.3.5 is free, and 1.3.6.
    QVERIFY(run("renumber 1.3.4 to 1.3.8").ok);
    QVERIFY(run("copy 1.2.1-1.2.2 before 1.3.8").ok);
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Echo, 1.3.3 Alpha, 1.3.4 Alpha, 1.3.5 Bravo, 1.3.8 Bravo"));
    // Several to a number that is free: that one, and on from there.
    r = run("copy 1.2.1-1.2.3 to 1.4.1");
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 3 cues (1.2.1, 1.2.2, 1.2.3) as new cues 1.4.1, 1.4.2 and 1.4.3"));
    QCOMPARE(cues("1.4."), QString("1.4.1 Alpha, 1.4.2 Bravo, 1.4.3 Charlie"));
    QCOMPARE(m_doc->showTree()->undoText(), QString("copy 1.2.1-1.2.3 to 1.4.1"));
    QVERIFY(m_doc->showTree()->undoShared());
    QCOMPARE(cues("1.4."), QString());
}

/* The owner's line: copy 1.2.1-1.2.2 after 1.3.1. The question names both
   ways; Esc (leaveIt()) is neither. */
void CopyCues_Test::yMakesRoomNTakesPointsEscDoesNothing()
{
    ShowTreeController *st = m_doc->showTree();
    const QString before = cues();
    const int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("copy 1.2.1-1.2.2 after 1.3.1");
    QVERIFY(!r.ok && r.either && m_cmd->isAsking());
    QCOMPARE(r.question, QString("Make room after 1.3.1? y: 1.3.2 becomes 1.3.4, and the copies are 1.3.2 and 1.3.3. "
                                 "n: the copies are 1.3.1.5 and 1.3.1.6, and no other cue changes."));
    r = m_cmd->leaveIt(m_ctx);
    QVERIFY(r.ok && r.answer && !m_cmd->isAsking());
    QCOMPARE(r.message, QString("Left as it was: nothing changed."));
    QVERIFY(!run("y").ok);                                  // nothing waits for it any more
    QCOMPARE(cues(), before);
    QCOMPARE(st->undoDepth(), depth);

    run("copy 1.2.1-1.2.2 after 1.3.1");
    r = run("y");
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 2 cues (1.2.1, 1.2.2) as new cues 1.3.2 and 1.3.3 after 1.3.1 Delta — "
                                          "1.3.2 is now 1.3.4"));
    QVERIFY(r.answer);
    QCOMPARE(cues(), QString("1.2.1 Alpha, 1.2.2 Bravo, 1.2.3 Charlie, 1.3.1 Delta, 1.3.2 Alpha, 1.3.3 Bravo, 1.3.4 Echo, "
                             "2.0.1 Foxtrot"));
    QCOMPARE(st->undoText(), QString("copy 1.2.1-1.2.2 after 1.3.1"));
    QVERIFY(st->undoShared());
    QCOMPARE(cues(), before);
    QCOMPARE(st->undoDepth(), depth);

    run("copy 1.2.1-1.2.2 after 1.3.1");
    r = run("n");
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 2 cues (1.2.1, 1.2.2) as new cues 1.3.1.5 and 1.3.1.6 after 1.3.1 Delta"));
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.1.5 Alpha, 1.3.1.6 Bravo, 1.3.2 Echo"));
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(st->undoShared());
    QCOMPARE(cues(), before);

    // One copy: that cue is selected, to go on with. Several stay copied from.
    select({ "Alpha" });
    r = run("copy after 1.3.1 anyway");
    QCOMPARE(st->cue(r.context.cue)->name, QString("Alpha"));
    QCOMPARE(st->cueNumber(*st->cueList(m_list), st->cueList(m_list)->indexOf(r.context.cue)), QString("1.3.2"));
    QVERIFY(r.context.cue != at("1.2.1"));
    QVERIFY(st->undoShared());
    QVERIFY(run("copy 1.2.1-1.2.2 after 1.3.1 anyway").keepSelection);
    QVERIFY(st->undoShared());
    // dup and paste select what they made.
    r = run("dup 1.2.1-1.2.2 points");
    QCOMPARE(cues("1.2."), QString("1.2.1 Alpha, 1.2.2 Bravo, 1.2.2.5 Alpha, 1.2.2.6 Bravo, 1.2.3 Charlie"));
    QCOMPARE(r.context.cues, QList<quint32>({ at("1.2.2.5"), at("1.2.2.6") }));
}

/* Only those in the way get another number, each by as little as it takes. */
void CopyCues_Test::onlyAsManyMoveAsNeeded()
{
    // 1.2.1 … 1.2.3, then a gap, 1.2.6, 1.2.7.
    ShowTreeController *st = m_doc->showTree();
    st->addCueNumbered(m_list, "1.2.6", "Golf 6");
    st->addCueNumbered(m_list, "1.2.7", "Hotel");
    ShowTreeCommand::Result r = run("copy 1.3.1 after 1.2.1 anyway");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(cues("1.2."), QString("1.2.1 Alpha, 1.2.2 Delta, 1.2.3 Bravo, 1.2.4 Charlie, 1.2.6 Golf 6, 1.2.7 Hotel"));
    QVERIFY2(r.message.endsWith(QString::fromUtf8("— 1.2.2 is now 1.2.3, 1.2.3 is now 1.2.4")), qPrintable(r.message));
    QVERIFY(st->undoShared());
    // Three: the gap takes one, and the last two go on by one.
    r = run("copy 1.2.1-1.2.3 after 1.2.1 anyway");
    QCOMPARE(cues("1.2."), QString("1.2.1 Alpha, 1.2.2 Alpha, 1.2.3 Bravo, 1.2.4 Charlie, 1.2.5 Bravo, 1.2.6 Charlie, "
                                   "1.2.7 Golf 6, 1.2.8 Hotel"));
    // Four or more are a run, with how many.
    QVERIFY2(r.message.endsWith(QString::fromUtf8("— 1.2.2 thru 1.2.7 are now 1.2.5 thru 1.2.8 (4 cues)")), qPrintable(r.message));
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Echo"));
}

/* Room is made in that part of the song: 1.2.9 goes on to 1.2.10, never
   into 1.3. */
void CopyCues_Test::neverIntoAnotherPart()
{
    m_doc->showTree()->addCueNumbered(m_list, "1.2.4", "Four");
    QVERIFY(run("copy 1.3.1-1.3.2 after 1.2.3 anyway").ok);
    QCOMPARE(cues(), QString("1.2.1 Alpha, 1.2.2 Bravo, 1.2.3 Charlie, 1.2.4 Delta, 1.2.5 Echo, 1.2.6 Four, 1.3.1 Delta, "
                             "1.3.2 Echo, 2.0.1 Foxtrot"));
    QVERIFY(m_doc->showTree()->undoShared());
    // After the last of a part: there is always room.
    QVERIFY(run("copy 1.3.1-1.3.2 after 1.2.4").ok);
    QCOMPARE(cues("1.2."), QString("1.2.1 Alpha, 1.2.2 Bravo, 1.2.3 Charlie, 1.2.4 Four, 1.2.5 Delta, 1.2.6 Echo"));
}

/* Before the first cue of a song or a part is in that one, not the end of
   the one before. */
void CopyCues_Test::beforeTheFirstOfASong()
{
    ShowTreeCommand::Result r = run("copy 1.2.1 before 2.0.1");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(cues("2."), QString("2.0.0 Alpha, 2.0.1 Foxtrot"));
    QVERIFY(m_doc->showTree()->undoShared());
    // No room for two: they are 2.0.1 and 2.0.2, or stay out of its way.
    r = run("copy 1.2.1-1.2.2 before 2.0.1");
    QVERIFY2(r.question.startsWith("Make room before 2.0.1? y: 2.0.1 becomes 2.0."), qPrintable(r.message));
    QVERIFY(run("y").ok);
    QVERIFY2(cues("2.").contains("Alpha") && cues("2.").endsWith("Foxtrot"), qPrintable(cues("2.")));
    QCOMPARE(cues("1."), QString("1.2.1 Alpha, 1.2.2 Bravo, 1.2.3 Charlie, 1.3.1 Delta, 1.3.2 Echo"));
    QVERIFY(m_doc->showTree()->undoShared());
    // The very first cue of the list.
    QVERIFY(run("copy 2.0.1 before 1.2.1 anyway").ok);
    QVERIFY(cues().startsWith("1.2.0 Foxtrot, 1.2.1 Alpha"));
}

void CopyCues_Test::aPointCueFollowsItsCue()
{
    ShowTreeController *st = m_doc->showTree();
    st->addCueNumbered(m_list, "1.3.2.5", "Later");
    // Echo makes room, and its point cue goes with it.
    ShowTreeCommand::Result r = run("copy 1.2.1 after 1.3.1 anyway");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Alpha, 1.3.3 Echo, 1.3.3.5 Later"));
    QVERIFY2(r.message.endsWith(QString::fromUtf8("— 1.3.2 is now 1.3.3, 1.3.2.5 is now 1.3.3.5")), qPrintable(r.message));
    QVERIFY(st->undoShared());
    // After a point cue there is room: the next point.
    st->addCueNumbered(m_list, "1.3.1.5", "Point");
    r = run("copy 1.2.1 after 1.3.1.5");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.1.5 Point, 1.3.1.6 Alpha, 1.3.2 Echo, 1.3.2.5 Later"));
    QVERIFY(st->undoShared());
    r = run("copy 1.2.1 after 1.3.1 points");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.1.1 Alpha, 1.3.1.5 Point, 1.3.2 Echo, 1.3.2.5 Later"));
}

/* Other gear calls a cue's sub-cues 1.3.1.1, 1.3.1.2…: no copy takes one of
   those, and they go with their cue. */
void CopyCues_Test::pointsLeaveSubCuesTheirNumbers()
{
    ShowTreeController *st = m_doc->showTree();
    for (int i = 0; i < 6; ++i)
        QVERIFY(st->addSubCue(id("Delta"), "Sub") != invalidId());
    QVERIFY(run("copy 1.2.1-1.2.2 after 1.3.1 points").ok);
    QStringList made;
    for (const Cue &c : st->cueList(m_list)->cues)
        if (c.number.startsWith("1.3.1."))
            made << c.number;
    QCOMPARE(int(made.count()), 2);
    const CueList *subs = st->cueList(st->subCueList(id("Delta")));
    QCOMPARE(int(subs->cues.count()), 6);
    for (const Cue &sub : subs->cues)
        for (const QString &n : std::as_const(made))
            QVERIFY2(compareCueNumbers("1.3.1." + sub.number, n) != 0, qPrintable(n));
    QVERIFY(st->undoShared());
    // Its sub-cues are its own, whatever number it gets.
    QVERIFY(st->addSubCue(id("Echo"), "Under") != invalidId());
    QVERIFY(run("copy 1.2.1 after 1.3.1 anyway").ok);
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Alpha, 1.3.3 Echo"));
    QCOMPARE(int(st->cueList(st->subCueList(id("Echo")))->cues.count()), 1);
}

void CopyCues_Test::subCuesByTheirS()
{
    ShowTreeController *st = m_doc->showTree();
    for (const char *name : { "Hop", "Skip", "Jump" })
        QVERIFY(st->addSubCue(id("Delta"), name) != invalidId());
    st->clearUndo();
    auto subs = [&]() {
        QStringList out;
        const CueList *l = st->cueList(st->subCueList(id("Delta")));
        for (int i = 0; i < l->cues.count(); ++i)
            out << st->cueNumber(*l, i) + QLatin1Char(' ') + l->cues.at(i).name;
        return out.join(QStringLiteral(", "));
    };
    const QString before = subs();
    QCOMPARE(before, QString("1.3.1.S1 Hop, 1.3.1.S2 Skip, 1.3.1.S3 Jump"));

    // Out of their cue, a run by a dash too: cues of the list.
    QVERIFY(run("copy 1.3.1.S1-1.3.1.S2 after 1.2.3").ok);
    QCOMPARE(cues("1.2."), QString("1.2.1 Alpha, 1.2.2 Bravo, 1.2.3 Charlie, 1.2.4 Hop, 1.2.5 Skip"));
    QCOMPARE(subs(), before);
    QVERIFY(st->undoShared());

    // In between: the same question, their numbers in it with the S.
    ShowTreeCommand::Result r = run("copy 1.2.1 after 1.3.1.S1");
    QCOMPARE(r.question, QString("Make room after 1.3.1.S1? y: 1.3.1.S2 becomes 1.3.1.S3, 1.3.1.S3 becomes 1.3.1.S4, and the "
                                 "copy is 1.3.1.S2. n: the copy is 1.3.1.S1.5, and no other cue changes."));
    QVERIFY(run("y").ok);
    QCOMPARE(subs(), QString("1.3.1.S1 Hop, 1.3.1.S2 Alpha, 1.3.1.S3 Skip, 1.3.1.S4 Jump"));
    QVERIFY(st->undoShared());
    QVERIFY(run("move 1.3.1.S3 before 1.3.1.S1 anyway").ok);
    QCOMPARE(subs(), QString("1.3.1.S1 Jump, 1.3.1.S2 Hop, 1.3.1.S3 Skip"));
    QVERIFY(st->undoShared());
    QCOMPARE(subs(), before);
    QCOMPARE(st->undoDepth(), 0);

    QCOMPARE(run("copy 1.2.1 after 1.3.1.S9").message, QString("There is no cue 1.3.1.S9 to put them after."));
    select({ "Alpha" });
    QCOMPARE(next("copy 1.3.1.S1-1.3.1.S"), QStringList({ "1.3.1.S2", "1.3.1.S3" }));
}

/* What names a cue follows it to its new number: a link, a hit, a note, and
   the cue on standby is the same one. */
void CopyCues_Test::whatPointsAtThemFollows()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 echo = id("Echo");
    select({ "Alpha" });
    QVERIFY2(run("link 1.3.2").ok, "a link");
    const quint32 hit = st->addHit(HitScope::Cue, echo, "Stab");
    QCOMPARE(st->hitCode(hit), QString("1.3.2.H1"));
    QVERIFY(st->setCueTimecode(echo, 9000));
    st->clearUndo();
    QVERIFY(run("copy 1.2.2 after 1.3.1 anyway").ok);
    QCOMPARE(st->hitCode(hit), QString("1.3.3.H1"));
    QCOMPARE(st->cue(echo)->timecode, 9000);
    QCOMPARE(st->cue(at("1.2.1"))->link, echo);
    QCOMPARE(at("1.3.3"), echo);
    QVERIFY(st->undoShared());
    QCOMPARE(at("1.3.2"), echo);
    QCOMPARE(st->hitCode(hit), QString("1.3.2.H1"));
    QCOMPARE(st->undoDepth(), 0);
}

void CopyCues_Test::moveMakesRoomToo()
{
    ShowTreeCommand::Result r = run("move 1.2.1 after 1.3.1");
    QCOMPARE(r.question, QString("Give other cues new numbers? y: 1.3.2 becomes 1.3.3, and 1.2.1 becomes 1.3.2. "
                                 "n: 1.2.1 becomes 1.3.1.5, and no other cue changes."));
    r = run("y");
    QCOMPARE(r.message, QString::fromUtf8("✓ moved 1.2.1 Alpha after 1.3.1 Delta, as 1.3.2 — 1.3.2 is now 1.3.3"));
    QCOMPARE(cues(), QString("1.2.2 Bravo, 1.2.3 Charlie, 1.3.1 Delta, 1.3.2 Alpha, 1.3.3 Echo, 2.0.1 Foxtrot"));
    QCOMPARE(r.context.cue, id("Alpha"));
    QVERIFY(m_doc->showTree()->undoShared());
    QVERIFY(run("move 1.2.1 after 1.3.1").either);
    r = run("n");
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.1.5 Alpha, 1.3.2 Echo"));
}

/* Among its own neighbours a cue needs no new number: they trade. */
void CopyCues_Test::aMoveInOnePlaceTradesNumbers()
{
    const ShowTreeCommand::Result r = run("move 1.2.1 after 1.2.2");
    QCOMPARE(r.question, QString("Give other cues new numbers? y: 1.2.2 becomes 1.2.1, and 1.2.1 becomes 1.2.2. "
                                 "n: 1.2.1 becomes 1.2.2.5, and no other cue changes."));
    QVERIFY(run("y").ok);
    QCOMPARE(cues("1.2."), QString("1.2.1 Bravo, 1.2.2 Alpha, 1.2.3 Charlie"));
    // To the end there is room.
    QVERIFY(run("move 1.2.1 after 1.2.3").ok);
    QCOMPARE(cues("1.2."), QString("1.2.2 Alpha, 1.2.3 Charlie, 1.2.4 Bravo"));
    // Where it is already: said, nothing done.
    QCOMPARE(run("move 1.2.4 after 1.2.3").message, QString("They are there already."));
}

void CopyCues_Test::wholeNumbersAndHundreds()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 plain = st->addProduction("Plain");
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = plain;
    m_list = m_ctx.list = st->addCueList(plain, "L", ListMode::NonTracking);
    for (int i = 1; i <= 4; ++i)
        st->addCueNumbered(m_list, QString::number(i), QString("C%1").arg(i));
    ShowTreeCommand::Result r = run("copy 1-2 after 2");
    QCOMPARE(r.question, QString("Make room after 2? y: 3 becomes 5, 4 becomes 6, and the copies are 3 and 4. "
                                 "n: the copies are 2.5 and 2.6, and no other cue changes."));
    QVERIFY(run("y").ok);
    QCOMPARE(cues(), QString("1 C1, 2 C2, 3 C1, 4 C2, 5 C3, 6 C4"));
    QVERIFY(st->undoShared());
    QVERIFY(run("copy 1-2 after 2 points").ok);
    QCOMPARE(cues(), QString("1 C1, 2 C2, 2.5 C1, 2.6 C2, 3 C3, 4 C4"));

    // Hundreds: the song's own hundred.
    const quint32 hundreds = st->addProduction("Hundreds", Numbering::Hundreds);
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = hundreds;
    m_list = m_ctx.list = st->addCueList(hundreds, "L", ListMode::NonTracking);
    for (const char *n : { "101", "102", "201" })
        st->addCueNumbered(m_list, n, QString("C%1").arg(n));
    QVERIFY(run("copy 201 after 101 anyway").ok);
    QCOMPARE(cues(), QString("101 C101, 102 C201, 103 C102, 201 C201"));
    QVERIFY(run("copy 101 after 103").ok);
    QCOMPARE(cues(), QString("101 C101, 102 C201, 103 C102, 104 C101, 201 C201"));
}

/* Inside a song the last part of a number is enough, as everywhere. */
void CopyCues_Test::inASongShortNumbersAreIts()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setSectionName(m_list, st->sections(m_list).first(), "Opener"));
    select({ "Alpha" });
    QVERIFY(run("copy 2.1-2.2 after 3.1").question.startsWith("Make room after 1.3.1?"));
    // While OSC or MSC listens, that new numbers matter to it: as the window.
    QVERIFY(!run("copy 2.1-2.2 after 3.1").question.contains("Show control"));
    m_cmd->setShowControlListens([]() { return true; });
    QVERIFY(run("copy 2.1-2.2 after 3.1").question.endsWith("is listening, and fires cues by number."));
    m_cmd->setShowControlListens({});
    QVERIFY(!run("copy 2.1-2.2 after 3.1").question.isEmpty());
    QVERIFY(run("y").ok);
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Alpha, 1.3.3 Bravo, 1.3.4 Echo"));
    // Whole ones too, and another song's.
    QVERIFY(st->undoShared());
    select({ "Alpha" });
    QVERIFY(run("copy 2.1 after 2.0.1").ok);
    QCOMPARE(cues("2."), QString("2.0.1 Foxtrot, 2.0.2 Alpha"));
}

/* What the y would do is no longer what was asked (a pad, the mouse): it
   asks with the numbers of now. */
void CopyCues_Test::theQuestionIsAskedAgainIfItChanged()
{
    QVERIFY(run("copy 1.2.1 after 1.3.1").question.contains("1.3.2 becomes 1.3.3"));
    m_doc->showTree()->addCueNumbered(m_list, "1.3.3", "New");
    ShowTreeCommand::Result r = run("y");
    QVERIFY(!r.ok);
    QVERIFY2(r.question.contains("1.3.2 becomes 1.3.3, 1.3.3 becomes 1.3.4"), qPrintable(r.message));
    QVERIFY(run("y").ok);
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Alpha, 1.3.3 Echo, 1.3.4 New"));
}

/* Deleting asks in Operate, whatever it is; putting cues in asks what it asks
   in Design, once, and `anyway` and `points` answer that. */
void CopyCues_Test::inOperateItAsksOnce()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(run("copy 1.2.1").ok);
    m_doc->setMode(Doc::Operate);
    const QString before = cues();
    // The first change in Operate asks if it is meant (UX-49); no more after.
    QVERIFY(run("copy 1.2.1 after 1.3.2").question.startsWith("In Operate: change the show's cues?"));
    QCOMPARE(cues(), before);
    QVERIFY(run("y").ok);
    QVERIFY(st->undoShared());
    for (const QString &line : { QStringLiteral("copy 1.2.1"), QStringLiteral("dup 1.2.1"), QStringLiteral("paste"),
                                 QStringLiteral("move 1.2.1") })
    {
        // Room: none asked.
        ShowTreeCommand::Result r = run(line + " after 1.3.2");
        QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(line + ": " + r.message));
        QVERIFY(st->undoShared());
        // None: one question, and y is all it takes.
        r = run(line + " after 1.3.1");
        QVERIFY2(r.either && r.question.contains("1.3.2 becomes 1.3.3"), qPrintable(line + ": " + r.message));
        r = run("y");
        QVERIFY2(r.ok && r.question.isEmpty() && !m_cmd->isAsking(), qPrintable(line + ": " + r.message));
        QVERIFY(cues("1.3.").endsWith("1.3.3 Echo"));
        QVERIFY(st->undoShared());
        for (const char *end : { " after 1.3.1 anyway", " after 1.3.1 points" })
        {
            r = run(line + end);
            QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(line + end + ": " + r.message));
            QVERIFY(st->undoShared());
        }
        QCOMPARE(cues(), before);
    }
    m_doc->setMode(Doc::Design);
}

/* + Cue took the fades of the cue before it; a cue typed by its number, a new
   song's first cue and one from the script snapped. */
void CopyCues_Test::aNewCueByItsNumberFades()
{
    ShowTreeController *st = m_doc->showTree();
    select({ "Bravo" });
    QVERIFY(run("fade 3 out 4").ok);
    Cue bravo = *st->cue(id("Bravo"));
    bravo.fadeShape = 1;
    QVERIFY(st->setCue(bravo));
    auto fades = [&](const QString &name) {
        const Cue *c = st->cue(id(name));
        return c == nullptr ? QString("none") : QString("%1/%2/%3").arg(c->fadeIn).arg(c->fadeOut).arg(c->fadeShape);
    };
    QCOMPARE(fades("Bravo"), QString("3000/4000/1"));
    QVERIFY(run("cue 1.2.2.5 \"Typed\"").ok);
    QCOMPARE(fades("Typed"), QString("3000/4000/1"));
    QVERIFY(run("cue 1.2.9 \"After Charlie\"").ok);
    QCOMPARE(fades("After Charlie"), QString("0/0/0"));     // as Charlie: a snap
    QVERIFY(run("cue 0.0.1 \"First\"").ok);
    QCOMPARE(fades("First"), QString("0/0/0"));
    // A new song at the end, after the last cue there is.
    Cue last = *st->cue(id("Foxtrot"));
    last.fadeIn = 5000;
    QVERIFY(st->setCue(last));
    const quint32 song = st->addSection(m_list, "Third");
    QVERIFY(song != invalidId());
    QCOMPARE(st->cue(song)->fadeIn, 5000u);
    // One undo step, as before.
    QVERIFY(st->undo());
    QVERIFY(st->cue(song) == nullptr);
}

/* Alpha goes at 10 s and plays the timeline. A copy that did too would take
   its place on the timecode and start the song again. */
void CopyCues_Test::aCopyLeavesTheTimeAndTheTimeline()
{
    ShowTreeController *st = m_doc->showTree();
    Cue c = *st->cue(id("Alpha"));
    c.timecode = 10000;
    c.tcAnchor = true;
    c.calledAt = 7000;
    c.timelineAction = TimelineAction::Play;
    c.timelineAt = "Verse";
    c.colour = "#ff0000";
    QVERIFY(st->setCue(c));
    auto free = [&](quint32 made) {
        const Cue *n = st->cue(made);
        return n != nullptr && n->timecode == -1 && !n->tcAnchor && !n->tcFromSection && n->calledAt == -1
               && n->timelineAction == TimelineAction::None && n->timelineAt.isEmpty() && n->colour == "#ff0000";
    };
    const quint32 alpha = id("Alpha");
    QVERIFY(free(st->duplicateCue(alpha)));
    QVERIFY(free(st->pasteCues({ alpha }, id("Echo")).value(0)));
    QVERIFY(free(st->copyCueToNumber(alpha, m_list, "1.3.9")));
    QVERIFY(free(st->copyCuesInto({ alpha }, st->listOfCue(id("Golf"))->id).value(0)));
    // Onto a cue that is there: that one keeps what calls it.
    c = *st->cue(id("Delta"));
    c.timecode = 20000;
    QVERIFY(st->setCue(c));
    QVERIFY(st->copyCueOnto(alpha, { id("Delta") }));
    QCOMPARE(st->cue(id("Delta"))->timecode, 20000);
    QVERIFY(st->cue(id("Delta"))->timelineAction == TimelineAction::None);
    // The original has all of it still.
    QCOMPARE(st->cue(alpha)->timecode, 10000);
    QVERIFY(st->cue(alpha)->timelineAction == TimelineAction::Play);

    const ShowTreeCommand::Result r = run("copy 1.2.1 to 2.0.7");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("not its timecode and what it does to the Timeline"), qPrintable(r.message));
    // Nor where it goes on to.
    QVERIFY(st->setCueLink(alpha, id("Charlie"), Cue::LoopNone));
    const ShowTreeCommand::Result to = run("copy 1.2.1 to 2.0.8");
    QVERIFY2(to.ok, qPrintable(to.message));
    QVERIFY2(to.message.contains("not its link, its timecode and what it does to the Timeline"), qPrintable(to.message));
    QVERIFY(st->cue(m_ctx.cue)->link == invalidId());
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    // A copied song doesn't play the original's timeline either.
    const ShowTreeCommand::Result s = run("copy song 1 to \"Again\"");
    QVERIFY2(s.ok, qPrintable(s.message));
    QVERIFY2(s.message.endsWith("not its timecode and what it does to the Timeline"), qPrintable(s.message));
    for (const Cue &q : st->cueList(m_list)->cues)
        QVERIFY(q.id == alpha || q.timelineAction == TimelineAction::None);
}

void CopyCues_Test::dressAlpha()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 alpha = id("Alpha");
    const quint32 one = st->addSubCue(alpha, "One");
    QVERIFY(st->addSubCue(alpha, "Two") != invalidId());
    QVERIFY(st->addSubCue(id("Bravo"), "Three") != invalidId());
    QVERIFY(st->addHit(HitScope::Cue, alpha, "Clap") != invalidId());
    QVERIFY(st->addHit(HitScope::Cue, one, "Zing") != invalidId());
    for (const QPair<quint32, QString> &light : { qMakePair(one, QString("Cyc")), qMakePair(id("Clap"), QString("AT-Spots")) })
    {
        m_ctx.cue = light.first;
        m_ctx.list = st->listOfCue(light.first)->id;
        const ShowTreeCommand::Result r = run(light.second + " dimmer Half");
        QVERIFY2(r.ok, qPrintable(r.message));
    }
    Cue two = *st->cue(id("Two"));
    two.follow = true;
    two.wait = 700;
    two.fadeIn = 1200;
    QVERIFY(st->setCue(two));
    QCOMPARE(under(alpha), QString("One [H1 Zing], Two | H1 Clap"));
    m_ctx.list = m_list;
    m_ctx.cue = invalidId();
    m_ctx.layer = invalidId();
}

QString CopyCues_Test::under(quint32 cue) const
{
    const ShowTreeController *st = m_doc->showTree();
    auto hits = [&](quint32 at) {
        QStringList out;
        for (quint32 h : st->hitsAt(HitScope::Cue, at))
            out << st->hitName(h);
        return out.join(", ");
    };
    QStringList subs;
    if (const CueList *l = st->cueList(st->subCueList(cue)))
        for (const Cue &c : l->cues)
            subs << c.name + (hits(c.id).isEmpty() ? QString() : " [" + hits(c.id) + "]");
    return subs.join(", ") + (hits(cue).isEmpty() ? QString() : " | " + hits(cue));
}

/* A sub-cue has no sub-cues of its own (one level), and a hit has neither:
   there, and only there, a copy says what it leaves. */
void CopyCues_Test::whatIsLeftBehindIsSaid()
{
    ShowTreeController *st = m_doc->showTree();
    dressAlpha();
    const quint32 delta = id("Delta"), sub = st->addSubCue(delta, "Under Delta");
    ShowTreeCommand::Result r = run("copy 1.2.1 after 1.3.1.S1");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("not its 2 sub-cues"), qPrintable(r.message));
    QVERIFY2(!r.message.contains("its hit"), qPrintable(r.message));
    const CueList *under1 = st->cueList(st->subCueList(delta));
    QCOMPARE(under1->cues.count(), 2);
    QCOMPARE(under(under1->cues.at(1).id), QString(" | H1 Clap"));
    QVERIFY(st->undo());

    // Onto a sub-cue; the hit it has already is there once.
    r = run("copy 1.2.1 to 1.3.1.S1");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("not its 2 sub-cues"), qPrintable(r.message));
    QCOMPARE(under(sub), QString(" | H1 Clap"));
    QVERIFY(st->undo());

    // As a hit.
    const quint32 stab = st->addHit(HitScope::Production, m_ctx.production, "Stab");
    const QList<quint32> made = st->pasteCues({ id("Alpha") }, stab);
    QCOMPARE(made.count(), 1);
    QVERIFY(st->isLook(made.first()));
    QCOMPARE(under(made.first()), QString());
    QCOMPARE(m_cmd->leftBehind({ id("Alpha") }, made.first()), QString("not its 2 sub-cues and its hit"));
    QVERIFY(st->undo());
    // Moved, nothing stays behind.
    r = run("move 1.2.1 after 1.3.2");
    QVERIFY(r.ok && !r.message.contains("not it"));
    QCOMPARE(under(id("Alpha")), QString("One [H1 Zing], Two | H1 Clap"));
}

void CopyCues_Test::aCopyBringsItsSubCuesAndHits_data()
{
    QTest::addColumn<QStringList>("picked");
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("copies");
    const QStringList none, one { "Alpha" }, two { "Alpha", "Bravo" };
    QTest::newRow("after a cue") << none << "copy 1.2.1 after 1.3.2" << 1;
    QTest::newRow("as points") << none << "copy 1.2.1 after 1.3.1 points" << 1;
    QTest::newRow("making room") << none << "copy 1.2.1 before 1.2.1 anyway" << 1;
    QTest::newRow("to a number") << none << "copy 1.2.1 to 1.3.7" << 1;
    QTest::newRow("to two numbers") << none << "copy 1.2.1 to 1.3.7 1.3.8" << 2;
    QTest::newRow("to a name") << none << "copy 1.2.1 to \"Set 2\"" << 1;
    QTest::newRow("a run after a cue") << none << "copy 1.2.1 thru 1.2.2 after 1.3.2" << 1;
    QTest::newRow("a run to a number") << none << "copy 1.2.1 thru 1.2.2 to 1.3.5" << 1;
    QTest::newRow("a run to a list") << none << "copy 1.2.1 thru 1.2.2 to \"Set 2\"" << 1;
    QTest::newRow("dup") << one << "dup points" << 1;
    QTest::newRow("dup two") << two << "dup points" << 1;
    QTest::newRow("dup before a cue") << one << "dup before 1.3.1 anyway" << 1;
    QTest::newRow("paste") << two << "paste" << 1;
}

void CopyCues_Test::aCopyBringsItsSubCuesAndHits()
{
    QFETCH(QStringList, picked);
    QFETCH(QString, line);
    QFETCH(int, copies);
    ShowTreeController *st = m_doc->showTree();
    dressAlpha();
    const quint32 alpha = id("Alpha"), one = id("One"), clap = id("Clap");
    const Cue subWas = *st->cue(one), clapWas = *st->cue(clap);
    const QString is = under(alpha), bravo = under(id("Bravo"));
    auto called = [&](const QString &name) {
        QList<quint32> out;
        for (const Production &p : st->productions())
            for (const CueList &l : p.lists)
                for (const Cue &c : l.cues)
                    if (c.name == name)
                        out << c.id;
        return out;
    };
    if (!picked.isEmpty())
        select(picked);
    if (line == "paste")
    {
        QVERIFY(run("copy").ok);
        select({ "Echo" });
    }
    const int depth = st->undoDepth();
    const ShowTreeCommand::Result r = run(line);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(!r.message.contains("not it") && !r.message.contains("not their"), qPrintable(r.message));
    QCOMPARE(st->undoDepth(), depth + 1);

    QCOMPARE(int(called("Alpha").count()), copies + 1);
    for (const char *name : { "One", "Two", "Clap", "Zing" })
        QCOMPARE(int(called(name).count()), copies + 1);
    for (quint32 a : called("Alpha"))
        QCOMPARE(under(a), is);
    for (quint32 b : called("Bravo"))
        QCOMPARE(under(b), bravo);
    for (quint32 c : called("Two"))
        QVERIFY(st->cue(c)->follow && st->cue(c)->wait == 700 && st->cue(c)->fadeIn == 1200);
    // Copies of their own: the original's layers aren't theirs.
    for (quint32 c : called("Clap"))
    {
        QCOMPARE(int(st->cue(c)->layers.count()), 1);
        QVERIFY(c == clap || st->cue(c)->layers.first().id != clapWas.layers.first().id);
    }
    const quint32 copy = called("One").last() == one ? called("One").first() : called("One").last();
    QVERIFY(st->removeLayer(copy, st->cue(copy)->layers.first().id));
    QCOMPARE(int(st->cue(one)->layers.count()), int(subWas.layers.count()));
    QVERIFY(st->undo());
    // One step, there and back.
    QVERIFY(st->undo());
    QCOMPARE(int(called("One").count()), 1);
    QCOMPARE(int(called("Clap").count()), 1);
    QCOMPARE(under(alpha), is);
    QVERIFY(st->redo());
    QCOMPARE(int(called("Zing").count()), copies + 1);
}

/* Onto a cue that is there: the question says what goes and what stays, and
   the same copy again doesn't make its hits twice. */
void CopyCues_Test::ontoACueItsSubCuesAndHitsToo()
{
    ShowTreeController *st = m_doc->showTree();
    dressAlpha();
    const quint32 alpha = id("Alpha"), delta = id("Delta");
    const quint32 x = st->addSubCue(delta, "X"), y = st->addSubCue(delta, "Y"), z = st->addSubCue(delta, "Z");
    const quint32 boom = st->addHit(HitScope::Cue, delta, "Boom"), clap = st->addHit(HitScope::Cue, delta, "clap");
    QVERIFY(st->setHitNumber(clap, 5));
    const quint32 plays = st->cue(clap)->collection, subPlays = st->cue(x)->collection;
    const quint32 list = st->subCueList(delta);
    QCOMPARE(under(delta), QString("X, Y, Z | H1 Boom, H5 clap"));

    ShowTreeCommand::Result r = run("copy 1.2.1 to 1.3.1");
    QCOMPARE(r.question, QString("Replace 1.3.1 Delta? It has 3 sub-cues and the hit H5 clap. "
                                 "It keeps its number, name and other hit."));
    QCOMPARE(under(delta), QString("X, Y, Z | H1 Boom, H5 clap"));
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(under(delta), QString("One [H1 Zing], Two | H1 Boom, H5 Clap"));
    // What was there by the same number and name is the same to what fires it.
    QCOMPARE(st->subCueList(delta), list);
    QCOMPARE(st->cue(x)->name, QString("One"));
    QCOMPARE(st->cue(x)->collection, subPlays);
    QCOMPARE(st->cue(y)->name, QString("Two"));
    QVERIFY(st->cue(z) == nullptr);
    QCOMPARE(st->cue(clap)->collection, plays);
    QCOMPARE(int(st->cue(clap)->layers.count()), 1);
    QVERIFY(st->cue(boom) != nullptr);
    QCOMPARE(under(alpha), QString("One [H1 Zing], Two | H1 Clap"));
    // Again: the same, not twice.
    QVERIFY(run("copy 1.2.1 to 1.3.1 anyway").ok);
    QCOMPARE(under(delta), QString("One [H1 Zing], Two | H1 Boom, H5 Clap"));
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QCOMPARE(under(delta), QString("X, Y, Z | H1 Boom, H5 clap"));

    // A cue without any: Delta's stay, and the question says so.
    select({ "Echo" });
    QVERIFY(run("Towers dimmer Half").ok);
    select({ "Delta" });
    QVERIFY(run("Towers dimmer Half").ok);
    r = run("copy 1.3.2 to 1.3.1");
    QCOMPARE(r.question, QString("Replace 1.3.1 Delta? It has 1 layer. It keeps its number, name, 3 sub-cues and 2 hits."));
    QVERIFY(run("y").ok);
    QCOMPARE(under(delta), QString("X, Y, Z | H1 Boom, H5 clap"));

    // Onto two at once, one of them with nothing.
    r = run("copy 1.2.1 to 1.3.1 1.3.2 anyway");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(under(delta), QString("One [H1 Zing], Two | H1 Boom, H5 Clap"));
    QCOMPARE(under(id("Echo")), QString("One [H1 Zing], Two | H1 Clap"));
}

/* A song or a list copied has its cues' hits; it had their sub-cues only. */
void CopyCues_Test::aCopiedSongOrListBringsItsCuesHits()
{
    ShowTreeController *st = m_doc->showTree();
    dressAlpha();
    const QString is = under(id("Alpha"));
    auto inList = [&](quint32 list, const QString &name) {
        for (const Cue &c : st->cueList(list)->cues)
            if (c.name == name && c.id != id("Alpha"))
                return c.id;
        return invalidId();
    };
    ShowTreeCommand::Result r = run("copy song 1 to \"Again\"");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(!r.message.contains("not it"), qPrintable(r.message));
    const quint32 again = inList(m_list, "Alpha");
    QCOMPARE(under(again), is);
    // The song's own hit stays, and it can't read as one of its cues'.
    const QString song = sectionId(st->sections(m_list).first());
    QVERIFY(st->addHit(HitScope::Section, m_list, "Smoke", song) != invalidId());
    QVERIFY(st->setCueLink(id("Echo"), id("Foxtrot"), Cue::LoopNone));
    r = run("copy song 1 to \"More\"");
    QVERIFY2(r.message.endsWith("not the song's own hit and the link out of it"), qPrintable(r.message));
    QCOMPARE(under(inList(m_list, "Alpha")), is);
    QCOMPARE(st->hitsAt(HitScope::Section, m_list, sectionId(st->sections(m_list).last())).count(), 0);
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    // Onto that song: its Clap is the copy's, not a second one.
    QVERIFY(st->removeLayer(id("Clap"), st->cue(id("Clap"))->layers.first().id));
    r = run("copy song 1 to song 3");
    QVERIFY2(r.question.contains("It has 5 cues, 3 sub-cues and the hit H1 Clap."), qPrintable(r.message));
    QVERIFY(run("y").ok);
    const quint32 now = inList(m_list, "Alpha");
    QVERIFY(now != again);
    QCOMPARE(st->hitsAt(HitScope::Cue, now).count(), 1);
    QCOMPARE(int(st->cue(st->hitsAt(HitScope::Cue, now).first())->layers.count()), 0);
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->undo());

    // A list, beside itself; the list's own hit stays, and the line says so.
    QVERIFY(st->addHit(HitScope::List, m_list, "Fog") != invalidId());
    QVERIFY(st->addHit(HitScope::Section, m_list, "Smoke", song) != invalidId());
    r = run("copy list \"Set 1\" to \"Try Out\"");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.endsWith("not the list's own hit and its songs' own hit"), qPrintable(r.message));
    QCOMPARE(under(inList(m_ctx.list, "Alpha")), is);
    // Into a production with no hits yet; and onto a list there.
    const quint32 spring = st->addProduction("Spring", Numbering::ShowPartIteration);
    QVERIFY(st->production(spring)->looks() == nullptr);
    const quint32 there = st->pasteCueList(m_list, spring, true);
    QVERIFY(st->production(spring)->looks() != nullptr);
    QCOMPARE(under(inList(there, "Alpha")), is);
    QCOMPARE(int(st->production(spring)->looks()->cues.count()), 2);
    QVERIFY(st->copyCueListOnto(m_list, there));
    QCOMPARE(under(inList(there, "Alpha")), is);
    QCOMPARE(st->hitsAt(HitScope::Cue, inList(there, "Alpha")).count(), 1);
    // A cue into another production: its hits are in that one's.
    const quint32 fresh = st->addProduction("Summer", Numbering::ShowPartIteration);
    const quint32 summer = st->addCueList(fresh, "Main", ListMode::NonTracking);
    const QList<quint32> made = st->copyCuesInto({ id("Alpha") }, summer);
    QCOMPARE(made.count(), 1);
    QCOMPARE(under(made.first()), is);
    QCOMPARE(int(st->production(fresh)->looks()->cues.count()), 2);
}

/* The copy of a hit is a hit of its own: its cue's number for it, and no
   button that fires the original fires it. */
void CopyCues_Test::whatFiresACopiedHitIsItsOwn()
{
    ShowTreeController *st = m_doc->showTree();
    dressAlpha();
    const quint32 clap = id("Clap"), plays = st->lookFunction(clap);
    QVERIFY(plays != invalidId());
    QVERIFY(st->setHitsOnSubGo({ clap }, false));
    const quint32 copy = st->duplicateCue(id("Alpha"));
    const quint32 made = st->hitsAt(HitScope::Cue, copy).value(0);
    QVERIFY(made != clap);
    QVERIFY(st->lookFunction(made) != invalidId());
    QVERIFY(st->lookFunction(made) != plays);
    QCOMPARE(st->lookFunction(clap), plays);
    QVERIFY(!st->isHitOnSubGo(made));                   // as it was chosen there
    QCOMPARE(st->hitCode(made), st->cueNumber(*st->cueList(m_list), st->cueList(m_list)->indexOf(copy)) + ".H1");
}

/* A run picked in the tree with one of its cues open has that cue's hit and
   sub-cues picked too. Copied, they were three cues GO played. */
void CopyCues_Test::aCueWithItsOwnRowsIsOneCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 alpha = id("Alpha");
    const quint32 sub = st->addSubCue(alpha, "One");
    const quint32 hit = st->addHit(HitScope::Cue, alpha, "Clap");
    QCOMPARE(st->cuesToCopy({ alpha, sub, hit, id("Bravo") }), (QList<quint32> { alpha, id("Bravo") }));
    // By themselves they were picked on purpose.
    QCOMPARE(st->cuesToCopy({ sub }), QList<quint32> { sub });
    QCOMPARE(st->cuesToCopy({ hit, id("Bravo") }), (QList<quint32> { hit, id("Bravo") }));
    // A hit at a sub-cue comes with the cue too.
    const quint32 deep = st->addHit(HitScope::Cue, sub, "Zing");
    QCOMPARE(st->cuesToCopy({ alpha, deep }), QList<quint32> { alpha });

    const int was = int(st->cueList(m_list)->cues.count());
    for (const char *line : { "dup points", "copy after 1.3.2", "copy to 1.3.7" })
    {
        select({ "Alpha", "One", "Clap", "Bravo" });
        const ShowTreeCommand::Result r = run(line);
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(int(st->cueList(m_list)->cues.count()), was + 2);
        QVERIFY(st->undo());
    }
    select({ "Alpha", "One", "Clap" });
    QVERIFY(run("copy").ok);
    select({ "Echo" });
    QVERIFY(run("paste").ok);
    QCOMPARE(int(st->cueList(m_list)->cues.count()), was + 1);
    // Moved, the cue takes them along, as ever.
    select({ "Alpha", "One", "Clap" });
    const ShowTreeCommand::Result r = run("move after 2.0.1");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->cueList(st->subCueList(alpha))->cues.count(), 1);
}

void CopyCues_Test::aCopiedListDoesNotFollowTimecodeToo()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setListFollowTimecode(m_list, true));
    const quint32 made = st->duplicateCueList(m_list);
    QVERIFY(st->cueList(m_list)->followTimecode);
    QVERIFY(!st->cueList(made)->followTimecode);
    const ShowTreeCommand::Result r = run("copy list \"Set 1\" to \"Try Out\"");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY2(r.message.contains("it doesn't follow timecode, Set 1 does"), qPrintable(r.message));
    // In another production only one of them runs: it follows there.
    const quint32 spring = st->addProduction("Spring", Numbering::ShowPartIteration);
    QVERIFY(st->cueList(st->pasteCueList(m_list, spring, true))->followTimecode);
}

/* A note put on a layer went "(deleted)", and the next save dropped it, when
   the layer moved to another cue. */
void CopyCues_Test::aLayersNoteGoesWithIt()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 alpha = id("Alpha"), bravo = id("Bravo"), delta = id("Delta");
    const quint32 layer = st->cue(alpha)->layers.first().id;
    const quint32 note = st->addNote(NoteKind::Layer, layer, "Gel is torn", NoteView(), alpha);
    QVERIFY(note != invalidId());
    auto on = [&]() { return st->noteTargetLabel(*st->note(note)); };
    QCOMPARE(on(), QString("Layer Towers (cue 1.2.1 Alpha)"));

    QCOMPARE(st->moveLayers({ { alpha, layer } }, bravo).size(), 1);
    QCOMPARE(on(), QString("Layer Towers (cue 1.2.2 Bravo)"));
    QVERIFY(st->undo());
    QCOMPARE(on(), QString("Layer Towers (cue 1.2.1 Alpha)"));
    QVERIFY(st->redo());
    QCOMPARE(on(), QString("Layer Towers (cue 1.2.2 Bravo)"));

    // Typed; onto the layer on the same lights there; the cues swapped.
    ShowTreeCommand::Result r = run("move layer Towers from 1.2.2 to 1.3.1");
    if (!r.ok)
    {
        m_ctx.cue = bravo;
        r = run("move layer Towers to 1.3.1");
    }
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(on(), QString("Layer Towers (cue 1.3.1 Delta)"));
    m_ctx.cue = alpha;
    m_ctx.layer = invalidId();
    QVERIFY(run("Towers dimmer Half").ok);
    QCOMPARE(st->moveLayers({ { delta, st->note(note)->target } }, alpha).size(), 1);
    QCOMPARE(on(), QString("Layer Towers (cue 1.2.1 Alpha)"));
    QVERIFY(st->swapCues(alpha, bravo));
    QCOMPARE(on(), QString("Layer Towers (cue 1.2.2 Alpha)"));
    // Two layers made one: the note is on that one.
    m_ctx.cue = st->note(note)->cue;
    QVERIFY(run("Cyc dimmer Half").ok);
    const Cue *c = st->cue(m_ctx.cue);
    QCOMPARE(c->layers.count(), 2);
    QString why;
    const quint32 cyc = c->layers.at(1).id, towers = c->layers.at(0).id;
    const quint32 merged = st->mergeLayers(m_ctx.cue, { cyc, towers }, &why);
    QVERIFY2(merged != invalidId(), qPrintable(why));
    QCOMPARE(st->note(note)->target, merged);
    QVERIFY(st->cue(st->note(note)->cue)->layer(merged) != nullptr);
    // Dropped onto the other in the tree: the one dropped on is the one that stays.
    QVERIFY(st->undo());
    QCOMPARE(st->note(note)->target, towers);
    QCOMPARE(st->mergeLayersInto(m_ctx.cue, cyc, { towers }, &why), cyc);
    QCOMPARE(st->note(note)->target, cyc);
}

void CopyCues_Test::aDashIsThru_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("same");
    // The last range is each command's; cues 1.2.1 to 1.2.3.
    const QList<QPair<const char *, const char *>> lines {
        { "cue 1.2.1~1.2.3 skip", "cue 1.2.1 thru 1.2.3 skip" },
        { "skip 1.2.1~1.2.2, 1.3.1", "skip 1.2.1 thru 1.2.2, 1.3.1" },
        { "fade 3 1.2.1~1.2.3", "fade 3 1.2.1 thru 1.2.3" },
        { "delete 1.2.1~1.2.2", "delete 1.2.1 thru 1.2.2" },
        { "copy layer Towers from 1.2.1 to 1.2.2~1.2.3", "copy layer Towers from 1.2.1 to 1.2.2 thru 1.2.3" },
        { "cue 1.2.1~1.2.3", "cue 1.2.1 thru 1.2.3" },
        { "move 1.2.1~1.2.2 after 1.2.3", "move 1.2.1 thru 1.2.2 after 1.2.3" },
        { "replace Half with Full 1.2.1~1.2.2", "replace Half with Full 1.2.1 thru 1.2.2" },
        { "needswork 1.2.1~1.2.3", "needswork 1.2.1 thru 1.2.3" },
        { "loop 1.2.1~1.2.3", "loop 1.2.1 thru 1.2.3" },
    };
    const QList<QPair<const char *, QString>> dashes {
        { "-", "-" }, { "spaced", " - " }, { "en", QString(QChar(0x2013)) }, { "em", QString(QChar(0x2014)) },
        { "two", "--" }, { "minus", QString(QChar(0x2212)) }
    };
    for (const auto &line : lines)
        for (const auto &dash : dashes)
            QTest::addRow("%s, %s", line.second, dash.first) << QString(line.first).replace('~', dash.second) << QString(line.second);
}

/* The same show, or the same answer, as with the word. */
void CopyCues_Test::aDashIsThru()
{
    QFETCH(QString, typed);
    QFETCH(QString, same);
    ShowTreeController *st = m_doc->showTree();
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);
    // Each cue's number, and what the lines above change.
    auto state = [&]() {
        QStringList out;
        for (const Cue &c : st->cueList(m_list)->cues)
        {
            QStringList layers;
            for (const Layer &l : c.layers)
                for (const Look &look : l.looks)
                    for (quint32 pid : look.palettes)
                        layers << m_doc->palette(pid)->name();
            out << QString("%1 %2 fade %3 skip %4 work %5 loop %6 [%7]").arg(c.number, c.name).arg(c.fadeIn).arg(c.skip)
                       .arg(c.needsWork).arg(c.loop).arg(layers.join(' '));
        }
        return out.join('\n');
    };
    const QString before = state();
    const ShowTreeCommand::Result thru = run(same);
    const QString after = state();
    const ShowTreeCommand::Context there = m_ctx;
    if (after != before)
        QVERIFY(st->undoShared());
    QCOMPARE(state(), before);
    select({});
    const ShowTreeCommand::Result dash = run(typed);
    QCOMPARE(dash.ok, thru.ok);
    QCOMPARE(dash.message, thru.message);
    QCOMPARE(state(), after);
    QCOMPARE(m_ctx.cues, there.cues);
    QVERIFY2(thru.ok, qPrintable(thru.message));
}

/* AT-Spots, T1-CW, 01-Opener: names. */
void CopyCues_Test::aDashInANameStays()
{
    for (const char *name : { "AT-Spots", "F-T Washes", "T1-CW", "01-Opener", "1.2.1-CW", "2024-12-29" })
        QCOMPARE(ShowTreeCommand::dashAsThru(name), QString(name));
    QCOMPARE(ShowTreeCommand::dashAsThru("1.2.1-1.2.4, 2.1"), QString("1.2.1 thru 1.2.4, 2.1"));
    // A group's name with one in it, in a line with cues.
    select({ "Alpha" });
    QVERIFY(run("AT-Spots dimmer Half").ok);
    QCOMPARE(int(m_doc->showTree()->cue(id("Alpha"))->layers.count()), 2);
    QVERIFY(run("copy layer AT-Spots to 1.2.2-1.2.3").ok);
    QCOMPARE(int(m_doc->showTree()->cue(id("Charlie"))->layers.count()), 1);
    // A number each side: "Truss 1-2" is the lights called so, first.
    FixtureGroup *truss = new FixtureGroup(m_doc);
    truss->setName("Truss 1-2");
    m_doc->addFixtureGroup(truss);
    truss->assignFixture(m_doc->fixtures().first()->id());
    select({ "Foxtrot" });
    QVERIFY(run("Truss 1-2 dimmer Half").ok);
    QCOMPARE(int(m_doc->showTree()->cue(id("Foxtrot"))->layers.count()), 1);
    QVERIFY(run("copy Truss 1-2 to 1.3.2").ok);
    QCOMPARE(int(m_doc->showTree()->cue(id("Echo"))->layers.count()), 1);
    QVERIFY(next("Truss 1-").contains("Truss 1-2") && next("copy layer Truss 1-").contains("Truss 1-2"));
    // A cue's own name.
    QVERIFY(run("cue 1.4.1 \"01-Opener\"").ok);
    QVERIFY(id("01-Opener") != invalidId());
    QVERIFY(run("copy 01-Opener after 1.3.1 anyway").ok);
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 01-Opener, 1.3.3 Echo"));
    QVERIFY(run("cue 1.5.1 \"Act 1-2 change\"").ok);
    QVERIFY(run("copy Act 1-2 change after 1.3.1 anyway").ok);
    QCOMPARE(cues("1.3."), QString("1.3.1 Delta, 1.3.2 Act 1-2 change, 1.3.3 01-Opener, 1.3.4 Echo"));
}

/* What can't be done says what to type; nothing changes. */
void CopyCues_Test::whatCannotBeSaysWhatToType_data()
{
    QTest::addColumn<QStringList>("selected");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("says");
    const QStringList none, a { "Alpha" }, ab { "Alpha", "Bravo" };
    auto row = [](const QStringList &selected, const char *line, const char *says) {
        QTest::newRow(qPrintable(QString("%1%2").arg(line, selected.isEmpty() ? "" : ", selected"))) << selected << QString(line)
                                                                                                    << QString::fromUtf8(says);
    };
    row(none, "copy 1.2.9 after 1.3.1", "There is no cue 1.2.9 in “Set 1”.");
    row(none, "copy 1.2.1 thru 1.2.9", "There is no cue 1.2.9 in “Set 1”.");
    row(none, "copy 1.2.1-1.2.9 after 1.3.1", "There is no cue 1.2.9 in “Set 1”.");
    row(none, "copy thru 1.2.2", "thru goes between two cues: copy 1.2.1 thru 2.0.1.");
    row(none, "copy 1.2.1 thru after 1.3.1", "thru goes between two cues: copy 1.2.1 thru 2.0.1.");
    row(none, "copy 1.2.1- after 1.3.1", "thru goes between two cues: copy 1.2.1 thru 2.0.1.");
    row(none, "copy 1.2.1 after", "After which cue? As copy 1.2.1 after 1.0.5.");
    row(a, "copy before", "Before which cue? As copy before 1.0.5.");
    row(none, "copy after 1.3.1", "Select a cue first, or name it: copy 1.0.2 after 1.3.1.");
    row(none, "copy 1.2.1 after 1.9.9", "There is no cue 1.9.9 to put them after.");
    row(none, "copy 1.2.1 after Zulu", "No cue is called “Zulu”. By its number: copy 1.2.1 after 1.0.5.");
    row(none, "copy Zulu after 1.3.1", "No cue is called “Zulu”: copy 1.0.2 after 1.3.1.");
    row(none, "copy 1.2.1 after 1.3.1-1.3.2", "One cue to put them after: 1.3.1-1.3.2 is 2.");
    row(none, "copy 1.2.1 after Set 2", "Set 2 is no cue: copy … to Set 2 puts them at its end, or name a cue, after 1.0.5.");
    row(none, "copy Set 2 after 1.3.1",
        "Set 2 is a cue list: copy list Set 2 to \"New Name\". For some of its cues: select them, copy, then paste after 1.3.1 here.");
    row(none, "copy Fall after 1.3.1", "Fall is a production: copy production Fall to \"New Name\".");
    row(none, "copy times 1.2.1 after 1.3.1", "Times go onto cues there are: copy times 1.2.1 to 1.3.1.");
    row(none, "copy 1.2.1 thru 1.2.2 to 1.3.1",
        "One cue at a time goes onto a cue: copy 1.2.1 to 1.3.1. Several go in between: copy 1.2.1 thru 1.2.2 after 1.3.1.");
    row(ab, "copy to 1.3.1", "2 cues are selected, and one goes onto a cue: copy 1.2.1 to 1.3.1. All of them go in between: "
                             "copy after 1.3.1.");
    row(none, "copy 1.2.1-1.2.2 to 1.2.0", "1.2.1 Alpha is in the way: 2 cues from 1.2.0 on would be 1.2.0 and 1.2.1. "
                                           "In between: copy 1.2.1-1.2.2 before 1.2.1.");
    row(none, "copy 1.2.1-1.2.2 to Encore", "No song or cue list is called “Encore”. Several cues go to one of those, or in "
                                            "between others: copy 1.2.1-1.2.2 after 2.0.1.");
    row(none, "copy 1.2.1 to 1.3.2 after 1.3.1", "to or after, not both: copy 1.2.1 to 1.3.2, or copy 1.2.1 after 1.3.1.");
    row(none, "copy 1.2.1, Towers", "Don't know “1.2.1, Towers”. For paste: copy 1.0.2, copy 1.0.2 thru 1.0.4, copy layer Towers. "
                                    "Or say where: copy 1.0.2 after 1.0.5.");
    row(none, "copy", "Select a cue first, or name it: copy 1.0.2.");
    row(none, "dup", "Select a cue first, or name it: dup 1.0.2 after 1.0.5.");
    row(none, "paste", "Nothing copied yet: copy 1.0.2, then paste after 1.0.5.");
    row(none, "paste after 1.3.1", "Nothing copied yet: copy 1.0.2, then paste after 1.3.1.");
    row(none, "move 1.2.1 to 1.3.1", "move 1.2.1 before 1.3.1, or after 1.3.1. For another number: renumber 1.2.1 to 1.3.1.");
    row(none, "move 1.3.1 after 1.3.1", "1.3.1 Delta is one of the cues to move.");
    row(none, "move 1.2.1", "move 1.0.3 after 1.0.7, move 1.0.3 thru 1.0.5 before 1.0.2 · move layer Towers to 1.0.5");
}

void CopyCues_Test::whatCannotBeSaysWhatToType()
{
    QFETCH(QStringList, selected);
    QFETCH(QString, line);
    QFETCH(QString, says);
    select(selected);
    const QString before = cues();
    const int depth = m_doc->showTree()->undoDepth();
    const ShowTreeCommand::Result r = run(line);
    QCOMPARE(r.message, says);
    QVERIFY(!r.ok && r.question.isEmpty());
    QCOMPARE(cues(), before);
    QCOMPARE(m_doc->showTree()->undoDepth(), depth);
}

void CopyCues_Test::tabOffersWhereAndWhatEachWayDoes()
{
    select({ "Alpha" });
    const QStringList copy = next("copy ");
    QVERIFY2(copy.contains("to") && copy.contains("before") && copy.contains("after"), qPrintable(copy.join(' ')));
    for (const char *head : { "copy 1.2.1 ", "copy 1.2.1 thru 1.2.2 ", "copy 1.2.1, 1.2.3 ", "dup 1.2.1 " })
        for (const char *way : { "to", "before", "after" })
            QVERIFY2(next(head).contains(way), qPrintable(QString("%1: %2").arg(head, next(head).join(' '))));
    // Where: each cue of the list, the copied one too; move leaves it out.
    QCOMPARE(next("copy 1.2.1 after "), QStringList({ "1.2.1", "1.2.2", "1.2.3", "1.3.1", "1.3.2", "2.0.1" }));
    QCOMPARE(next("copy after "), QStringList({ "1.2.2", "1.2.3", "1.3.1", "1.3.2", "2.0.1" }));
    QCOMPARE(next("move 1.2.1 after "), QStringList({ "1.2.2", "1.2.3", "1.3.1", "1.3.2", "2.0.1" }));
    // With no room: what each answer does, with its numbers.
    ShowTreeCommand::Offer o = m_cmd->offer("copy 1.2.1-1.2.2 after 1.3.1 ", m_ctx);
    QCOMPARE(int(o.choices.count()), 2);
    QCOMPARE(o.choices.at(0).name, QString("anyway"));
    QCOMPARE(o.choices.at(0).meaning, QString("1.3.2 becomes 1.3.4"));
    QCOMPARE(o.choices.at(1).name, QString("points"));
    QCOMPARE(o.choices.at(1).meaning, QString("Numbered 1.3.1.5 and 1.3.1.6; no other cue changes"));
    // With room there is nothing to choose.
    QCOMPARE(next("copy 1.2.1 after 1.3.2 "), QStringList());
    QCOMPARE(next("dup "), QStringList({ "cue", "before", "after", "to", "1.2.1", "1.2.2", "1.2.3", "1.3.1", "1.3.2", "2.0.1",
                                         "anyway", "points" }));
    // paste: only with cues to put there.
    QVERIFY(!next("paste ").contains("after"));
    QVERIFY(run("copy 1.2.1").ok);
    QCOMPARE(next("paste "), QStringList({ "before", "after", "anyway", "points" }));
    // Not for a layer or a hit: neither goes between cues.
    m_ctx.layer = m_doc->showTree()->cue(m_ctx.cue)->layers.first().id;
    QVERIFY(!next("copy ").contains("after") && next("copy ").contains("to"));
    QVERIFY(!next("copy layer Towers ").contains("after"));
}

void CopyCues_Test::tabAfterADash()
{
    // The one after it, and the line stays as it was typed.
    ShowTreeCommand::Offer o = m_cmd->offer("copy 1.2.1-", m_ctx);
    QCOMPARE(o.choices.first().name, QString("1.2.2"));
    QCOMPARE(o.with(0), QString("copy 1.2.1-1.2.2"));
    o = m_cmd->offer("copy 1.2.1-1.2.", m_ctx);
    QCOMPARE(int(o.choices.count()), 2);
    QCOMPARE(o.with(1), QString("copy 1.2.1-1.2.3"));
    QCOMPARE(m_cmd->offer("copy 1.2.1-1.2.2 af", m_ctx).with(0), QString("copy 1.2.1-1.2.2 after"));
    o = m_cmd->offer(QString::fromUtf8("fade 3 1.2.1–"), m_ctx);
    QCOMPARE(o.with(0), QString::fromUtf8("fade 3 1.2.1–1.2.2"));
    // A cue clicked in the tree goes after the dash.
    QCOMPARE(m_cmd->placed("copy 1.2.1-", ShowTreeCommand::CueChoice, id("Charlie"), m_ctx), QString("copy 1.2.1-1.2.3 "));
    // A name with one in it is still found.
    QVERIFY(next("AT-").contains("AT-Spots"));
}

void CopyCues_Test::dupSaysCuePlusTracks_data()
{
    QTest::addColumn<QStringList>("selected");
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("copy");
    QTest::addColumn<bool>("said");
    const QStringList red("Red"), blue("Blue"), bare("Bare");
    QTest::newRow("points") << red << "" << "dup points" << "1.0.1.5" << true;
    QTest::newRow("room made") << red << "" << "dup anyway" << "1.0.2" << true;
    QTest::newRow("nothing after it") << blue << "" << "dup" << "1.0.3" << true;
    QTest::newRow("a cue that sets nothing") << bare << "" << "dup" << "1.0.4" << false;
    QTest::newRow("a cue-only cue") << red << "cueonly" << "dup points" << "1.0.1.5" << false;
    QTest::newRow("two cues") << red + blue << "" << "dup points" << "1.0.2.5" << false;
    QTest::newRow("put somewhere") << red << "" << "dup after 1.0.3" << "1.0.4" << false;
    QTest::newRow("a list that doesn't track") << red << "non-tracking" << "dup points" << "1.0.1.5" << false;
}

void CopyCues_Test::dupSaysCuePlusTracks()
{
    QFETCH(QStringList, selected);
    QFETCH(QString, before);
    QFETCH(QString, line);
    QFETCH(QString, copy);
    QFETCH(bool, said);
    ShowTreeController *st = m_doc->showTree();
    m_list = st->addCueList(m_ctx.production, "Track", ListMode::Tracking);
    m_ctx.list = m_list;
    st->addCueNumbered(m_list, "1.0.1", "Red");
    st->addCueNumbered(m_list, "1.0.2", "Blue");
    if (line != "dup" || selected.first() != "Blue")
        st->addCueNumbered(m_list, "1.0.3", "Bare");
    select({ "Red" });
    QVERIFY(run("Towers dimmer Half").ok);
    select({ "Blue" });
    QVERIFY(run("Towers dimmer 90").ok);
    select(selected);
    if (before == "cueonly")
        QVERIFY(run(before).ok);
    else if (!before.isEmpty())
        QVERIFY(st->setListMode(m_list, ListMode::NonTracking));

    const int count = int(st->cueList(m_list)->cues.count());
    const ShowTreeCommand::Result r = run(line);
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message));
    QCOMPARE(int(st->cueList(m_list)->cues.count()), count + int(selected.count()));
    const quint32 made = at(copy);
    QVERIFY2(made != invalidId(), qPrintable(cues()));
    QVERIFY2(r.message.contains("cue + makes one that tracks instead") == said, qPrintable(r.message));
    if (!said)
        return;
    // It is the copy: the value set again.
    QCOMPARE(int(st->cue(made)->layers.count()), 1);
    QCOMPARE(st->repeatedLookCount(m_list), 1);
    // And cue + is what it says.
    QVERIFY(st->undo());
    QCOMPARE(int(st->cueList(m_list)->cues.count()), count);
    select(selected);
    const ShowTreeCommand::Result plus = run("cue +");
    QVERIFY2(plus.ok, qPrintable(plus.message));
    const CueList *l = st->cueList(m_list);
    QCOMPARE(int(l->cues.count()), count + 1);
    QCOMPARE(st->repeatedLookCount(m_list), 0);
    const int now = l->indexOf(plus.context.cue);
    QCOMPARE(now, l->indexOf(id(selected.first())) + 1);
    QVERIFY(l->cues.at(now).layers.isEmpty());
    const QList<ResolvedCue> played = st->resolved(*l);
    QVERIFY(stageOf(played.at(now)) == stageOf(played.at(now - 1)));
}

QTEST_MAIN(CopyCues_Test)
