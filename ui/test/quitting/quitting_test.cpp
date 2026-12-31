/*
  Q Light Controller Plus - qlcconsole
  quitting_test.cpp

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

/* The app taken down with a real show in it. A fault here crashes the
   test program itself, which is what it did on ender (2026-12-30). */

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QSettings>
#include <QToolButton>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#undef protected
#undef private

#include "quitting_test.h"
#include "chaser.h"
#include "doc.h"
#include "fixture.h"
#include "functionparent.h"
#include "inputoutputmap.h"
#include "mastertimer.h"
#include "qlcfixturedef.h"
#include "qlcfixturedefcache.h"
#include "scene.h"
#include "showcontrol.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "stagemachines.h"

void Quitting_Test::initTestCase()
{
    // Never the user's settings and files, nor a controller of this machine.
    QVERIFY(m_home.isValid() && m_plugins.isValid());
    qputenv("HOME", m_home.path().toUtf8());
    qputenv("USERPROFILE", m_home.path().toUtf8());
    qputenv("QLC_IOPLUGIN_DIR", m_plugins.path().toLocal8Bit());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));
}

void Quitting_Test::init()
{
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
    makeShow();
}

void Quitting_Test::cleanup()
{
    delete m_app;       // null after quit()
    m_app = nullptr;
}

void Quitting_Test::makeShow()
{
    Doc *doc = m_app->doc();
    QVERIFY(doc->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef("Generic", "Stage Curtain");
    QVERIFY(def != nullptr && def->mode("Open + Fly") != nullptr);
    Fixture *curtain = new Fixture(doc);
    curtain->setName("Main drape curtain");
    curtain->setFixtureDefinition(def, def->mode("Open + Fly"));
    curtain->setAddress(0);
    QVERIFY(doc->addFixture(curtain));

    Scene *shut = new Scene(doc);
    shut->setName("Shut");
    shut->setValue(curtain->id(), 0, 0);
    QVERIFY(doc->addFunction(shut));
    Scene *open = new Scene(doc);
    open->setName("Curtain Open");
    open->setValue(curtain->id(), 0, 255);
    QVERIFY(doc->addFunction(open));

    ShowTreeController *tree = doc->showTree();
    m_list = tree->addCueList(tree->addProduction("Show"), "Show list");
    ShowTree::Target t;
    t.function = shut->id();
    QVERIFY(tree->addLayer(tree->addCue(m_list, -1, "Preset"), t) != ShowTree::invalidId());
    t.function = open->id();
    QVERIFY(tree->addLayer(tree->addCue(m_list, 0, "Curtain"), t) != ShowTree::invalidId());
}

void Quitting_Test::quit()
{
    m_app->doc()->resetModified();      // saved: nothing to ask
    QVERIFY(m_app->close());
    delete m_app;
    m_app = nullptr;
}

void Quitting_Test::aCurtainLeftOpen_data()
{
    QTest::addColumn<bool>("playing");
    QTest::newRow("its cue on stage") << true;
    QTest::newRow("the list stopped") << false;
}

void Quitting_Test::aCurtainLeftOpen()
{
    QFETCH(bool, playing);
    Doc *doc = m_app->doc();
    const ShowTree::CueList *list = doc->showTree()->cueList(m_list);
    QVERIFY(list != nullptr);
    Chaser *chaser = qobject_cast<Chaser *>(doc->function(list->chaser));
    QVERIFY(chaser != nullptr);
    ShowControl::Request load;
    load.command = ShowControl::Load;
    load.chaser = chaser->id();
    load.cue = doc->showTree()->cueNumber(*list, 1);
    doc->showControl()->run(load, ShowControl::RouteRunTab);
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = chaser->id();
    doc->showControl()->run(go, ShowControl::RouteRunTab);
    QTRY_VERIFY(chaser->isRunning());
    QTRY_COMPARE(doc->stageMachines()->held().size(), 1);
    if (!playing)
    {
        chaser->stop(FunctionParent::master());
        QTRY_VERIFY(!chaser->isRunning());
        QCOMPARE(doc->stageMachines()->held(), QStringList{ "Main drape curtain: open, held" });
    }
    quit();
}

void Quitting_Test::aHitLeftOn()
{
    Doc *doc = m_app->doc();
    ShowTreeController *tree = doc->showTree();
    Scene *look = new Scene(doc);
    look->setName("Curtain Half");
    look->setValue(doc->fixtures().first()->id(), 0, 128);
    QVERIFY(doc->addFunction(look));
    quint32 production = ShowTree::invalidId();
    tree->cueList(m_list, &production);
    const quint32 hit = tree->addHit(ShowTree::HitScope::Production, production, "Tease");
    QVERIFY(hit != ShowTree::invalidId());
    ShowTree::Target t;
    t.function = look->id();
    QVERIFY(tree->addLayer(hit, t) != ShowTree::invalidId());

    doc->setMode(Doc::Operate);
    m_app->showContext("Run");
    QWidget *run = m_app->findChild<QWidget *>("runTab");
    QVERIFY(run != nullptr);
    QTRY_VERIFY(run->findChild<QToolButton *>("crHit") != nullptr);
    QToolButton *button = run->findChild<QToolButton *>("crHit");
    QVERIFY(button->isEnabled());
    QTest::mouseClick(button, Qt::LeftButton);
    const Function *playing = doc->function(tree->lookFunction(hit));
    QVERIFY(playing != nullptr);
    QTRY_VERIFY(playing->isRunning());
    doc->setMode(Doc::Design);          // the app does not quit in Operate
    QTest::qWait(100);
    QVERIFY(playing->isRunning());
    quit();
}

void Quitting_Test::everyWindowOpen()
{
    for (const QPair<QString, QIcon> &tab : std::as_const(m_app->m_tabOriginals))
    {
        m_app->showContext(tab.first);
        QTest::qWait(20);
    }
    m_app->slotRigOverview();
    m_app->slotDmxMonitor();
    m_app->slotShowUnsavedChanges();
    for (const char *name : { "windowCrewCalls" })
    {
        QAction *open = m_app->findChild<QAction *>(QLatin1String(name));
        QVERIFY2(open != nullptr, name);
        open->trigger();
    }
    m_app->doc()->showTree()->previewCue(m_app->doc()->showTree()->cueList(m_list)->cues.at(1).id);
    QTest::qWait(200);
    quit();
}

QTEST_MAIN(Quitting_Test)
