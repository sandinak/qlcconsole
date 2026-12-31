/*
  Q Light Controller Plus - qlcconsole
  trybar_test.cpp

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
#include <QTreeWidget>
#include <QPushButton>
#include <QToolButton>
#include <QLineEdit>
#include <QLabel>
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
#include "commandterminal.h"
#include "programmercontroller.h"
#include "showtreeview.h"
#include "qlcpalette.h"
#include "showlevel.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "fixture.h"
#include "scene.h"
#include "app.h"
#include "doc.h"

#include "trybar_test.h"

using namespace ShowTree;

/* 1 has Towers red, 2 tracks it. */
void TryBar_Test::init()
{
    ShowLevel::instance()->resetForShow();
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
    for (const auto &c : { qMakePair(QString("Red"), QColor(255, 0, 0)), qMakePair(QString("Blue"), QColor(0, 0, 255)) })
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setName(c.first);
        p->setValue(QLCPalette::colorToString(c.second, QColor(Qt::black)));
        m_doc->addPalette(p);
    }
    m_st = m_doc->showTree();
    const quint32 list = m_st->addCueList(m_st->addProduction("Fall"), "Set 1", ListMode::Tracking);
    m_one = m_st->addCueNumbered(list, "1", "Verse");
    m_two = m_st->addCueNumbered(list, "2", "Chorus");
    m_view = new ShowTreeView(nullptr, m_doc);
    m_view->resize(1500, 900);
    m_view->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_view));
    QVERIFY(m_view->isCommandLineVisible());
    run("cue 1");
    run("Towers colour Red");
    run("cue 2");
    tick(5);
    QCOMPARE(towers(), QString("ff0000"));
    QVERIFY(!barShown());
}

void TryBar_Test::cleanup()
{
    delete m_view;
    tick(3);
    delete m_doc;
    ShowLevel::instance()->resetForShow();
}

QString TryBar_Test::run(const QString &line)
{
    m_view->commandLine()->setFocus();
    m_view->commandLine()->setText(line);
    QTest::keyClick(m_view->commandLine(), Qt::Key_Return);
    return m_view->commandMessage();
}

QPushButton *TryBar_Test::button(const char *name) const
{
    return m_view->findChild<QPushButton *>(name);
}

bool TryBar_Test::barShown() const
{
    return m_view->findChild<QWidget *>("stTryBar")->isVisible();
}

QString TryBar_Test::barText() const
{
    return m_view->findChild<QLabel *>("stTryText")->text();
}

QString TryBar_Test::badge() const
{
    return m_view->contextEditingBadge();
}

void TryBar_Test::tick(int times)
{
    for (int i = 0; i < times; ++i)
    {
        m_doc->masterTimer()->timerTick();
        m_doc->inputOutputMap()->claimUniverses().first()->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
        QCoreApplication::processEvents();
    }
}

QString TryBar_Test::towers() const
{
    const QByteArray out = m_doc->inputOutputMap()->claimUniverses().first()->preGMValues().mid(0, 3);
    m_doc->inputOutputMap()->releaseUniverses(false);
    return QString::fromLatin1(out.toHex());
}

void TryBar_Test::theStripSaysWhatIsTried()
{
    const QString said = run("try Towers colour Blue");
    QVERIFY2(said.contains("Not recorded"), qPrintable(said));
    tick(10);
    QCOMPARE(towers(), QString("0000ff"));
    QVERIFY(barShown());
    QVERIFY2(barText().contains("Towers colour Blue") && barText().contains("on stage")
             && barText().contains("not recorded"), qPrintable(barText()));
    QCOMPARE(badge(), QString("TRYING · NOT RECORDED"));
    // The tree has what is recorded.
    QVERIFY(m_st->cue(m_two)->layers.isEmpty());
    QVERIFY(m_view->commandLine()->text().isEmpty());
}

void TryBar_Test::keepAndLetGo()
{
    run("try Towers colour Blue");
    QTest::mouseClick(button("stTryLetGo"), Qt::LeftButton);
    QVERIFY(!m_st->isTrying() && !barShown());
    tick(10);
    QCOMPARE(towers(), QString("ff0000"));
    QCOMPARE(badge(), QString("EDITING"));

    run("try Towers colour Blue");
    QTest::mouseClick(button("stTryKeep"), Qt::LeftButton);
    QVERIFY(!m_st->isTrying() && !barShown());
    QCOMPARE(m_st->cue(m_two)->layers.count(), 1);
    tick(10);
    QCOMPARE(towers(), QString("0000ff"));
}

void TryBar_Test::escLetsGo()
{
    run("try Towers colour Blue");
    m_view->commandLine()->setFocus();
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QVERIFY(!m_st->isTrying() && !barShown());

    const QString said = run("try Towers colour Blue");
    QVERIFY2(m_st->isTrying(), qPrintable(said));
    m_view->tree()->setFocus();
    QTest::keyClick(m_view->tree(), Qt::Key_Escape);
    QVERIFY2(!m_st->isTrying(), qPrintable(m_view->commandMessage()));
    QVERIFY(!barShown());
    tick(10);
    QCOMPARE(towers(), QString("ff0000"));
}

void TryBar_Test::anotherCueLetsGo()
{
    run("try Towers colour Blue");
    run("cue 1");
    QVERIFY(!m_st->isTrying() && !barShown());
    run("cue 2");
    tick(10);
    QCOMPARE(towers(), QString("ff0000"));
}

void TryBar_Test::lettingGoIsSaid_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<bool>("said");
    for (const char *w : { "click", "cue 1", "cd ..", "Cyc colour Blue", "GO", "stop" })
        QTest::newRow(w) << QString(w) << true;
    for (const char *w : { "keep", "try off", "undo", "undo key" })
        QTest::newRow(w) << QString(w) << false;
}

void TryBar_Test::lettingGoIsSaid()
{
    QFETCH(QString, what);
    QFETCH(bool, said);
    run("try Towers colour Blue");
    QVERIFY(m_st->isTrying());
    if (what == "click")
        QVERIFY(m_view->selectNode(m_one));
    else if (what == "GO")
        m_st->takeStageForRun();
    else if (what == "stop")
        m_st->holdForStop();
    else if (what == "undo key")
        m_view->undoByKey(true);
    else
        run(what);
    QVERIFY(!m_st->isTrying());
    if (said)
        QTRY_VERIFY2(m_view->commandMessage().endsWith("Let go of the try on 2."), qPrintable(m_view->commandMessage()));
    else
        QTest::qWait(20);
    QCOMPARE(m_view->commandMessage().count("Let go of the try"), said ? 1 : 0);
    QVERIFY(!m_view->commandMessage().contains("keep records it"));
}

void TryBar_Test::lettingGoAndWhatChanged_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("says");
    QTest::newRow("typed") << "Towers colour Blue" << "Also changed 3 Bridge";
    QTest::newRow("by hand") << "skip" << "Or type: ";
    QTest::newRow("a try alone") << "" << "keep records it";
}

void TryBar_Test::lettingGoAndWhatChanged()
{
    QFETCH(QString, what);
    QFETCH(QString, says);
    m_st->addCueNumbered(m_st->listOfCue(m_two)->id, "3", "Bridge");
    QVERIFY(m_view->selectNode(m_two));
    QTest::qWait(20);
    run("try Cyc colour Blue");
    QTest::qWait(20);
    QVERIFY2(!m_view->commandMessage().contains("lso changed"), qPrintable(m_view->commandMessage()));
    if (what == "skip")
        m_st->setCuesSkipped({ m_two }, true);      // as the menu does
    else if (!what.isEmpty())
        run(what);
    QTest::qWait(30);
    const QString said = m_view->commandMessage();
    QVERIFY2(said.contains(says), qPrintable(said));
    if (what.isEmpty())
        return;
    QVERIFY(!m_st->isTrying());
    QVERIFY2(said.endsWith("Let go of the try on 2."), qPrintable(said));
    // It all goes with the next change.
    QVERIFY(m_st->renameNode(m_one, "Intro"));
    QTRY_VERIFY2(!m_view->commandMessage().contains("Let go"), qPrintable(m_view->commandMessage()));
}

void TryBar_Test::screensOnly()
{
    m_view->setPreviewScreensOnly(true);
    tick(10);
    const QString stage = towers();
    run("try Towers colour Blue");
    tick(10);
    QCOMPARE(towers(), stage);
    QVERIFY(barShown());
    QVERIFY2(barText().contains("on the screens only"), qPrintable(barText()));
    QCOMPARE(m_st->blindLevels(m_two).value(m_doc->fixtures().first()->id()).left(3).toHex(), QByteArray("0000ff"));
    m_view->setPreviewScreensOnly(false);
}

void TryBar_Test::afterStopOnThePage()
{
    m_view->pagePlayClicked();
    tick(30);
    QCOMPARE(towers(), QString("000000"));
    run("try Towers colour Blue");
    tick(10);
    QCOMPARE(towers(), QString("0000ff"));
}

void TryBar_Test::anEffectSetting()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, m_doc);
    fx->setName("Phaser");
    fx->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    QVERIFY(m_doc->addPalette(fx));
    QVERIFY2(m_view->runCommand("Cyc effect Phaser"), qPrintable(m_view->commandMessage()));
    // This cue's own copy: typed for real, the next one changes it in place.
    QVERIFY2(m_view->runCommand("Cyc effect Pan cycles per second 2.5"), qPrintable(m_view->commandMessage()));
    tick(3);
    const auto saved = [this]() {
        QString xml;
        QXmlStreamWriter out(&xml);
        m_doc->saveXML(&out);
        return xml.remove(QRegularExpression("NextId=\"\\d+\""));
    };
    const QString before = saved();
    const QString said = run("try Cyc effect Pan cycles per second 0.5");
    QVERIFY2(m_st->isTrying(), qPrintable(said));
    QCOMPARE(saved(), before);
    double plays = 0;
    for (quint32 fid : m_st->cueFunctions(m_two))
        for (quint32 pid : qobject_cast<Scene *>(m_doc->function(fid))->palettes())
            if (m_doc->palette(pid)->type() == QLCPalette::Effect)
                plays = m_doc->palette(pid)->effectParamValues().value("panRate");
    QCOMPARE(plays, 0.5);
    run("try off");
    QCOMPARE(saved(), before);
}

void TryBar_Test::inTheTerminal()
{
    QWidget *bar = m_view->findChild<QWidget *>("stTryBar");
    QToolButton *opens = m_view->findChild<QToolButton *>("stTerminalOpen"), *folds = m_view->findChild<QToolButton *>("stTerminalFold");
    QTest::mouseClick(opens, Qt::LeftButton);
    CommandTerminal *terminal = m_view->findChild<CommandTerminal *>();
    QVERIFY(terminal->isOpen());
    // Lights picked too: Esc lets go of the try first, then of them.
    const QList<quint32> lights = m_doc->fixtureGroups().first()->fixtureList();
    m_doc->programmer()->setProgrammerSelection(lights, ProgrammerController::PickedOnPlot);
    for (int place : { CommandTerminal::UnderTree, CommandTerminal::UnderPage, CommandTerminal::OwnWindow })
    {
        CommandTerminal::setPlace(CommandTerminal::Place(place));
        QTest::qWait(20);
        const QString said = run("try colour Blue");
        QVERIFY2(m_st->isTrying(), qPrintable(said));
        QTest::qWait(20);
        QVERIFY(bar->isVisible() && terminal->isAncestorOf(bar));
        QCOMPARE(bar->window(), m_view->commandLine()->window());
        // All of it, over the line.
        const QRect in(bar->mapTo(terminal, QPoint(0, 0)), bar->size());
        QVERIFY(terminal->rect().contains(in) && bar->visibleRegion().boundingRect() == bar->rect());
        QVERIFY(in.bottom() < m_view->commandLine()->mapTo(terminal, QPoint(0, 0)).y());
        QVERIFY2(barText().contains("colour Blue"), qPrintable(barText()));
        QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
        QVERIFY(!m_st->isTrying() && !bar->isVisible());
        QCOMPARE(m_doc->programmer()->programmerSelection(), lights);
    }
    QTest::keyClick(m_view->commandLine(), Qt::Key_Escape);
    QVERIFY(m_doc->programmer()->programmerSelection().isEmpty());
    // Kept, it goes on the lights it was tried on.
    m_doc->programmer()->setProgrammerSelection(lights, ProgrammerController::PickedOnPlot);
    run("try colour Blue");
    m_doc->programmer()->clearProgrammerSelection();
    run("keep");
    QCOMPARE(m_st->cue(m_two)->layers.count(), 1);
    CommandTerminal::setPlace(CommandTerminal::UnderTree);
    QTest::mouseClick(folds, Qt::LeftButton);
}

void TryBar_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    qApp->setPalette(App::themePalette(App::ThemeBlue, qApp->palette()));
    m_view->resize(1280, 640);
    run("try Towers colour Blue");
    tick(10);
    QTest::qWait(60);
    QVERIFY(m_view->grab().save(dir + QStringLiteral("/trying.png")));
    m_view->findChild<QToolButton *>("stTerminalOpen")->click();
    QTest::qWait(60);
    QVERIFY(m_view->grab().save(dir + QStringLiteral("/trying-terminal.png")));
    m_view->findChild<QToolButton *>("stTerminalFold")->click();
}

/* A try changes no other cue, so it names none; kept, it says which it
   reached. */
void TryBar_Test::theOthersAreCountedOnceItIsKept()
{
    run("cue 1");
    run("try Towers colour Blue");
    QVERIFY(m_st->isTrying());
    QCoreApplication::processEvents();
    QVERIFY2(!m_view->commandMessage().contains("changed"), qPrintable(m_view->commandMessage()));
    run("keep");
    QTRY_VERIFY2(m_view->commandMessage().endsWith("Recorded: Towers colour Blue · Also changed 2 Chorus"),
                 qPrintable(m_view->commandMessage()));
    // Let go of, there is nothing to say either.
    run("try Towers colour Red");
    run("try off");
    QCoreApplication::processEvents();
    QVERIFY2(!m_view->commandMessage().contains("changed"), qPrintable(m_view->commandMessage()));
}

QTEST_MAIN(TryBar_Test)
