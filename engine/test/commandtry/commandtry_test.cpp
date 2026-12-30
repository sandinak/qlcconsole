/*
  Q Light Controller Plus
  commandtry_test.cpp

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
#include <QXmlStreamReader>
#include <QtTest>

#include "stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#undef protected
#undef private

#include "inputoutputmap.h"
#include "showtreecontroller.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "commandtry_test.h"

using namespace ShowTree;
using Cmd = ShowTreeCommand;

/* Set 1: 1 has Towers red, 2 tracks it and has Cyc blue. */
void CommandTry_Test::init()
{
    m_doc = new Doc(this);
    for (const char *name : { "Towers", "Cyc" })
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(name + QStringLiteral(" 1"));
        QLCFixtureDef *def = f->genericRGBPanelDef(1, Fixture::RGB, false);
        f->setFixtureDefinition(def, f->genericRGBPanelMode(def, Fixture::RGB, false, 100, 100));
        f->setAddress(m_doc->fixtures().count() * 8);
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    for (const auto &c : { qMakePair(QString("Red"), QColor(255, 0, 0)), qMakePair(QString("Blue"), QColor(0, 0, 255)),
                           qMakePair(QString("Green"), QColor(0, 255, 0)) })
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setName(c.first);
        p->setValue(QLCPalette::colorToString(c.second, QColor(Qt::black)));
        m_doc->addPalette(p);
    }
    m_st = m_doc->showTree();
    m_cmd = new ShowTreeCommand(m_doc, m_st);
    m_ctx = Cmd::Context();
    m_ctx.production = m_st->addProduction("Fall");
    m_ctx.list = m_list = m_st->addCueList(m_ctx.production, "Set 1", ListMode::Tracking);
    m_one = m_st->addCueNumbered(m_list, "1", "Verse");
    m_two = m_st->addCueNumbered(m_list, "2", "Chorus");
    m_ctx.cue = m_one;
    QVERIFY(m_cmd->run("Towers colour Red", m_ctx).ok);
    m_ctx.cue = m_two;
    QVERIFY(m_cmd->run("Cyc colour Blue", m_ctx).ok);
    m_ctx = Cmd::Context();
    m_ctx.production = m_st->productions().first().id;
    m_ctx.list = m_list;
    m_ctx.cue = m_two;
    m_st->pickCue(m_two);
    tick(5);
    QCOMPARE(towers(), QString("ff0000"));
    settle();
    m_doc->resetModified();
}

void CommandTry_Test::cleanup()
{
    m_st->stopPreview();
    tick(5);
    delete m_cmd;
    delete m_doc;
}

Cmd::Result CommandTry_Test::go(const QString &line)
{
    return m_cmd->run(line, m_ctx);
}

void CommandTry_Test::tick(int times)
{
    for (int i = 0; i < times; ++i)
    {
        m_doc->masterTimer()->timerTick();
        m_doc->inputOutputMap()->claimUniverses().first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
        QCoreApplication::processEvents();
    }
}

QString CommandTry_Test::towers() const
{
    const QList<Universe *> unis = m_doc->inputOutputMap()->claimUniverses();
    const QByteArray out = unis.first()->preGMValues().mid(0, 3);
    m_doc->inputOutputMap()->releaseUniverses(false);
    return QString::fromLatin1(out.toHex());
}

QString CommandTry_Test::saved() const
{
    QString xml;
    QXmlStreamWriter out(&xml);
    m_doc->saveXML(&out);
    return xml.remove(QRegularExpression("NextId=\"\\d+\""));     // counts on, as through an undo
}

QStringList CommandTry_Test::held() const
{
    QStringList out;
    for (const Function *f : m_doc->functions())
        out << QStringLiteral("function %1").arg(f->id());
    for (const QLCPalette *p : m_doc->palettes())
        out << QStringLiteral("palette %1").arg(p->id());
    out.sort();
    return out;
}

void CommandTry_Test::settle()
{
    for (int i = 0; i < 12; ++i)
    {
        tick(3);
        m_st->bake();       // as the sweep does
    }
}

void CommandTry_Test::shownAndNotRecorded_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("rgb");
    QTest::newRow("a palette") << "Towers colour Blue" << "0000ff";
    QTest::newRow("a one-off") << "Towers colour #102030" << "102030";
    QTest::newRow("a layer it has, off") << "Towers colour none" << "000000";
    QTest::newRow("a tracked layer gone") << "untrack Towers" << "000000";
    QTest::newRow("nothing tracks in") << "block" << "000000";
    QTest::newRow("as it is") << "Towers colour Red" << "ff0000";
}

void CommandTry_Test::shownAndNotRecorded()
{
    QFETCH(QString, line);
    QFETCH(QString, rgb);
    const QString before = saved();
    const QStringList had = held();
    const int undo = m_st->undoDepth();
    const QList<quint32> recorded = m_st->cueFunctions(m_two);
    QSignalSpy spy(m_st, &ShowTreeController::tryChanged);

    const Cmd::Result r = go("try " + line);
    if (rgb == "ff0000")
    {
        // The same looks: there is nothing to see, and it says so.
        QVERIFY2(!r.ok && !m_st->isTrying(), qPrintable(QDebug::toString(recorded) + QDebug::toString(m_st->cueFunctions(m_two)) + r.message));
        QVERIFY2(r.message.contains("plays so already"), qPrintable(r.message));
    }
    else
    {
        QVERIFY2(r.ok && r.tried, qPrintable(r.message));
        QVERIFY2(r.message.contains("Not recorded"), qPrintable(r.message));
        QCOMPARE(m_cmd->triedText(), line);
        QCOMPARE(m_st->triedCue(), m_two);
        QVERIFY(spy.count() > 0);
        QVERIFY(m_st->cueFunctions(m_two) != recorded);
    }
    tick(10);
    QCOMPARE(towers(), rgb);
    QCOMPARE(saved(), before);
    QVERIFY(!m_doc->isModified());
    QCOMPARE(m_st->undoDepth(), undo);

    go("try off");
    QVERIFY(!m_st->isTrying());
    QCOMPARE(m_cmd->triedText(), QString());
    tick(10);
    QCOMPARE(towers(), QString("ff0000"));
    settle();
    QCOMPARE(m_st->cueFunctions(m_two), recorded);
    QCOMPARE(held(), had);
    QCOMPARE(saved(), before);
    QVERIFY(!m_doc->isModified());
    QCOMPARE(m_st->undoDepth(), undo);
}

void CommandTry_Test::letGoBy_data()
{
    QTest::addColumn<QString>("what");
    for (const char *w : { "undo", "shared undo", "another cue", "an edit", "an edit elsewhere", "GO", "stop", "operate" })
        QTest::newRow(w) << QString(w);
}

void CommandTry_Test::letGoBy()
{
    QFETCH(QString, what);
    const QStringList had = held();
    const int undo = m_st->undoDepth();
    QVERIFY(go("try Towers colour #102030").ok);
    tick(10);
    QCOMPARE(towers(), QString("102030"));

    bool edited = false;
    if (what == "undo")
        QVERIFY(go("undo").ok);
    else if (what == "shared undo")
    {
        QVERIFY(m_st->canUndoShared());
        QCOMPARE(m_st->sharedUndoText(), QString("Try"));
        QVERIFY(m_st->undoShared());
    }
    else if (what == "another cue")
        m_st->pickCue(m_one);
    else if (what == "an edit")
    {
        edited = true;
        QVERIFY(go("Cyc colour Green").ok);
    }
    else if (what == "an edit elsewhere")
    {
        edited = true;
        QVERIFY(m_st->renameNode(m_one, "Intro"));
    }
    else if (what == "GO")
        m_st->takeStageForRun();
    else if (what == "stop")
        m_st->holdForStop();
    else
        m_doc->setMode(Doc::Operate);
    QVERIFY(!m_st->isTrying());
    QCOMPARE(m_cmd->triedText(), QString());
    QCOMPARE(m_st->undoDepth(), undo + (edited ? 1 : 0));
    settle();
    QVERIFY(towers() != QString("102030"));
    if (!edited)
    {
        QCOMPARE(held(), had);
        QVERIFY(!m_doc->isModified());
    }
    const Cmd::Result r = go("keep");       // too late
    QVERIFY(!r.ok);
    QCOMPARE(m_st->undoDepth(), undo + (edited ? 1 : 0));
}

void CommandTry_Test::keepRecordsIt()
{
    const QString before = saved();
    const int undo = m_st->undoDepth();
    QVERIFY(go("try Towers colour Blue").ok);
    QVERIFY(go("try Cyc colour #102030").ok);
    tick(10);
    const Cmd::Result r = go("keep");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(!m_st->isTrying());
    QVERIFY(m_doc->isModified());
    QCOMPARE(m_st->undoDepth(), undo + 1);
    tick(10);
    QCOMPARE(towers(), QString("0000ff"));
    settle();
    QCOMPARE(towers(), QString("0000ff"));
    const QString kept = saved();
    QVERIFY(kept != before);
    // What it plays is saved: no scene or palette the file doesn't have.
    for (quint32 fid : m_st->cueFunctions(m_two))
    {
        QVERIFY(!m_st->isTried(fid));
        for (quint32 pid : qobject_cast<Scene *>(m_doc->function(fid))->palettes())
            QVERIFY(!m_st->isTriedPalette(pid));
    }
    QVERIFY(m_st->undo());
    settle();
    QCOMPARE(towers(), QString("ff0000"));

    // As if typed without try.
    QVERIFY(go("Towers colour Blue").ok && go("Cyc colour #102030").ok);
    const ResolvedCue typed = m_st->resolved(*m_st->cueList(m_list)).at(1);
    QCOMPARE(typed.layers.count(), 2);
    QVERIFY(!go("keep").ok);
}

void CommandTry_Test::triesAddUp()
{
    QVERIFY(go("try Towers colour Blue").ok);
    const Cmd::Result r = go("try Cyc colour Green");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(m_cmd->triedText(), QString("Towers colour Blue, Cyc colour Green"));
    tick(10);
    QCOMPARE(towers(), QString("0000ff"));
    const QHash<quint32, QByteArray> levels = m_st->blindLevels(m_two);
    QCOMPARE(levels.value(m_doc->fixtures().at(0)->id()).left(3).toHex(), QByteArray("0000ff"));
    QCOMPARE(levels.value(m_doc->fixtures().at(1)->id()).left(3).toHex(), QByteArray("00ff00"));
    // Again on the same lights: the last one.
    QVERIFY(go("try Towers colour Green").ok);
    tick(10);
    QCOMPARE(towers(), QString("00ff00"));
    // Back to what is recorded, all of it: said, and still trying the rest.
    QVERIFY(!go("try nonsense at all").ok);
    QVERIFY(m_st->isTrying());
    QCOMPARE(m_cmd->triedText().count("colour"), 3);
}

void CommandTry_Test::refused_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("says");
    QTest::newRow("nothing") << "try" << "try, then a change";
    QTest::newRow("a slip") << "try Towers colr Blue" << "colour";
    QTest::newRow("another cue") << "try cue 1 Towers colour Blue" << "Go to the other one";
    QTest::newRow("a name") << "try rename Outro" << "nothing to try";
    QTest::newRow("a time") << "try fade 3" << "nothing to try";
    QTest::newRow("a palette") << "try palette colour Pink #ff00aa" << "nothing to try";
    QTest::newRow("the cue") << "try delete" << "nothing to try";
    QTest::newRow("undo") << "try undo" << "nothing to try";
    QTest::newRow("a new cue") << "try record" << "nothing to try";
    QTest::newRow("a try") << "try try Towers colour Blue" << "nothing to try";
    QTest::newRow("Operate") << "try Towers colour Green" << "Design";
    QTest::newRow("no cue") << "try Towers colour Green" << "Select a cue";
    QTest::newRow("a hit") << "try Towers colour Green" << "hit";
}

void CommandTry_Test::refused()
{
    QFETCH(QString, line);
    QFETCH(QString, says);
    const QByteArray row = QTest::currentDataTag();
    if (row == "a hit")
        m_ctx.cue = m_st->addLook(m_ctx.production, "Flash");
    const bool lets = row == "Operate" || row == "no cue" || row == "a hit";
    if (!lets)
        QVERIFY(go("try Towers colour Blue").ok);
    if (row == "Operate")
        m_doc->setMode(Doc::Operate);
    if (row == "no cue")
        m_ctx.cue = invalidId();
    settle();
    const QString before = saved();
    const int undo = m_st->undoDepth();
    const Cmd::Result r = go(line);
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains(says), qPrintable(r.message));
    QCOMPARE(saved(), before);
    QCOMPARE(m_st->undoDepth(), undo);
    QCOMPARE(m_st->isTrying(), !lets);
    if (!lets)
    {
        QCOMPARE(m_cmd->triedText(), QString("Towers colour Blue"));
        tick(10);
        QCOMPARE(towers(), QString("0000ff"));
    }
}

void CommandTry_Test::aLightCalledTry()
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Try");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_doc->fixtures().first()->id());
    const int undo = m_st->undoDepth();
    QVERIFY(go("Try colour Blue").ok);
    QVERIFY(!m_st->isTrying());
    QCOMPARE(m_st->undoDepth(), undo + 1);
    // In this show the word is those lights' name: Towers and Try.
    QVERIFY(m_cmd->offer("Try colour ", m_ctx).reads);
}

void CommandTry_Test::recordWhileTrying()
{
    QVERIFY(go("try Towers colour Blue").ok);
    const Cmd::Result r = go("record");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("keep records it"), qPrintable(r.message));
    QVERIFY(m_st->isTrying());
    QCOMPARE(m_st->cueList(m_list)->cues.count(), 2);
}

void CommandTry_Test::aQuestionInATry()
{
    // Nothing is recorded, so nothing a delete asks is asked; keep neither.
    m_ctx.cue = m_one;
    m_st->pickCue(m_one);
    const QString line = "delete layer";
    m_ctx.layer = m_st->cue(m_one)->layers.first().id;
    m_ctx.layers = { qMakePair(m_one, m_ctx.layer) };
    const Cmd::Result r = go("try " + line);
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(r.question.isEmpty() && !m_cmd->isAsking());
    tick(10);
    QCOMPARE(m_st->cue(m_one)->layers.count(), 1);
    QVERIFY(m_st->cueFunctions(m_one).isEmpty());
    QVERIFY(go("keep").ok);
    QVERIFY(m_st->cue(m_one)->layers.isEmpty());
}

void CommandTry_Test::withLightsPicked()
{
    QCOMPARE(m_st->cue(m_two)->layers.count(), 1);
    m_ctx.lights = m_doc->fixtureGroups().last()->fixtureList();
    // Released after this cue: there is nothing to see of it in this one.
    Cmd::Result r = go("try release");
    QVERIFY2(!r.ok && !m_st->isTrying() && r.message.contains("changes nothing you would see"), qPrintable(r.message));
    r = go("try delete");
    QVERIFY2(r.ok && r.tried && r.question.isEmpty(), qPrintable(r.message));
    QCOMPARE(m_cmd->triedText(), QString("delete layer"));
    QCOMPARE(m_st->cue(m_two)->layers.count(), 1);
    r = go("keep");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(m_st->cue(m_two) != nullptr && m_st->cue(m_two)->layers.isEmpty());
    // None on them now.
    r = go("try delete");
    QVERIFY2(!r.ok && r.message.contains("no layer on"), qPrintable(r.message));
}

void CommandTry_Test::tab()
{
    const auto names = [this](const QString &line) {
        QStringList out;
        for (const Cmd::Choice &c : m_cmd->offer(line, m_ctx).choices)
            out << c.name;
        return out;
    };
    QVERIFY(names("tr").contains("try"));
    const QStringList after = names("try ");
    QVERIFY2(after.contains("Towers") && after.contains("off"), qPrintable(after.join(", ")));
    QCOMPARE(names("try Towers colour "), names("Towers colour "));
    QStringList options;
    QCOMPARE(m_cmd->complete("try Towers colour Bl", m_ctx, &options).trimmed(), QString("try Towers colour Blue"));
}

void CommandTry_Test::openedAgain()
{
    const QString before = saved();
    QVERIFY(go("try Towers colour #102030").ok);
    QCOMPARE(saved(), before);
    QVERIFY(!before.contains("102030"));
    // A new show: nothing of it is there.
    m_doc->clearContents();
    QVERIFY(!m_st->isTrying());
    m_st = m_doc->showTree();
    QVERIFY(m_doc->functions().isEmpty());
}

QTEST_MAIN(CommandTry_Test)
