/*
  Q Light Controller Plus - qlcconsole
  crashes_test.cpp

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

/* Crashes found by driving the app with random hands (2026-12-31), each as
   the few steps a person takes to get there. On the old code the test
   program itself crashes. */

#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QMenu>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>
#include <QTreeWidgetItemIterator>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "addfixture.h"
#include "app.h"
#include "audiosettingspanel.h"
#include "fixturemanager.h"
#include "functionmanager.h"
#include "functionstreewidget.h"
#include "monitor.h"
#include "monitorgraphicsview.h"
#undef protected
#undef private

#include "crashes_test.h"
#include "chaser.h"
#include "collection.h"
#include "doc.h"
#include "fixture.h"
#include "genericfader.h"
#include "inputoutputmap.h"
#include "monitorproperties.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "scene.h"
#include "universe.h"

namespace
{
/** A whole show with one light, as the web page sends it */
QString anotherShow(const QString &beat = QString())
{
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE Workspace>\n"
                          "<Workspace xmlns=\"http://www.qlcplus.org/Workspace\" CurrentWindow=\"FixtureManager\">\n"
                          "<Creator><Name>Q Light Controller Plus</Name><Version>4.14.4</Version></Creator>\n"
                          "<Engine><InputOutputMap><Universe Name=\"Universe 1\" ID=\"0\"/>%1</InputOutputMap>"
                          "<Fixture><Manufacturer>Generic</Manufacturer><Model>Generic</Model><Mode>Generic</Mode>"
                          "<ID>7</ID><Name>From the web</Name><Universe>0</Universe><Address>40</Address>"
                          "<Channels>1</Channels></Fixture></Engine>\n</Workspace>\n")
        .arg(beat.isEmpty() ? QString() : QStringLiteral("<BeatGenerator BeatType=\"%1\" BPM=\"0\"/>").arg(beat));
}
}

void Crashes_Test::initTestCase()
{
    // Never the user's settings and files, nor a controller of this machine.
    QVERIFY(m_home.isValid() && m_plugins.isValid());
    qputenv("HOME", m_home.path().toUtf8());
    qputenv("USERPROFILE", m_home.path().toUtf8());
    qputenv("QLC_IOPLUGIN_DIR", m_plugins.path().toLocal8Bit());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_home.filePath("settings"));
}

void Crashes_Test::init()
{
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
}

void Crashes_Test::cleanup()
{
    delete m_app;
    m_app = nullptr;
}

void Crashes_Test::aShowFromTheWebUnderAnOpenWindow_data()
{
    QTest::addColumn<QString>("open");
    QTest::newRow("Fixture Properties") << "properties";
    QTest::newRow("Fixture Properties of two") << "two";
    QTest::newRow("a menu") << "menu";
    QTest::newRow("a question") << "question";
    QTest::newRow("a question from Fixture Properties") << "both";
    QTest::newRow("nothing") << "";
}

void Crashes_Test::aShowFromTheWebUnderAnOpenWindow()
{
    QFETCH(QString, open);
    Doc *doc = m_app->doc();
    QList<quint32> lights;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("Light %1").arg(i));
        f->setAddress(quint32(i * 4));
        f->setChannels(4);
        QVERIFY(doc->addFixture(f));
        lights << f->id();
    }
    m_app->showContext(QStringLiteral("Lighting Studio"));

    // As the web page's request arrives: from the event loop of what is open.
    bool sent = false;
    QTimer::singleShot(300, m_app, [this, &sent]() {
        sent = true;
        m_app->slotLoadDocFromMemory(anotherShow());
    });
    // Left open by the load, as it used to be: a person edits on, and shuts it, with a show that is gone.
    bool shutByHand = false;
    QTimer person;
    connect(&person, &QTimer::timeout, m_app, [&sent, &shutByHand]() {
        QWidget *w = QApplication::activePopupWidget();
        if (w == nullptr)
            w = QApplication::activeModalWidget();
        for (QWidget *t : QApplication::topLevelWidgets())
            if (w == nullptr && t->isVisible() && qobject_cast<QDialog *>(t) != nullptr
                && t->windowTitle().startsWith(QStringLiteral("Fixture Properties")))
                w = t;
        if (!sent || w == nullptr)
            return;
        shutByHand = true;
        for (QDoubleSpinBox *box : w->findChildren<QDoubleSpinBox *>())
            box->stepUp();
        w->close();
    });
    person.start(1500);
    if (open == "properties")
        Monitor::instance()->editFixturesProperties({ lights.first() });
    else if (open == "two")
        Monitor::instance()->editFixturesProperties(lights);
    else if (open == "both")
    {
        QTimer::singleShot(100, m_app, []() {
            QMessageBox::question(QApplication::activeWindow(), "Sure?", "Sure?", QMessageBox::Yes | QMessageBox::No);
        });
        Monitor::instance()->editFixturesProperties({ lights.first() });
    }
    else if (open == "menu")
    {
        QMenu menu(m_app);
        menu.addAction("One");
        QCOMPARE(menu.exec(QPoint(200, 200)), static_cast<QAction *>(nullptr));
    }
    else if (open == "question")
        QCOMPARE(QMessageBox::question(m_app, "Sure?", "Sure?", QMessageBox::Yes | QMessageBox::No), QMessageBox::No);

    // What was open is shut, as cancelled, with the show it was opened on...
    person.stop();
    if (!open.isEmpty())
    {
        QVERIFY(sent);
        QVERIFY(!shutByHand);
        QVERIFY(doc->fixture(lights.first()) != nullptr);
    }
    // ...and the show sent is then opened.
    QTRY_VERIFY(doc->fixture(7) != nullptr);
    QCOMPARE(doc->fixtures().size(), 1);
    QCOMPARE(doc->fixture(7)->name(), QStringLiteral("From the web"));
}

void Crashes_Test::anotherShowWhileALightFlashes()
{
    Doc *doc = m_app->doc();
    Fixture *f = new Fixture(doc);
    f->setUniverse(3);      // the show opened next has one universe
    f->setChannels(1);
    QVERIFY(doc->addFixture(f));
    QCOMPARE(doc->inputOutputMap()->universesCount(), 4U);
    m_app->showContext(QStringLiteral("Lighting Studio"));
    Monitor *studio = Monitor::instance();
    QVERIFY(studio != nullptr);
    studio->locateFixture(f->id());
    QCOMPARE(studio->m_locateSessions.size(), 1);
    m_app->slotLoadDocFromMemory(anotherShow());
    QCOMPARE(doc->inputOutputMap()->universesCount(), 1U);
    QVERIFY(studio->m_locateSessions.isEmpty());
    QTest::qWait(1000);
    // The next Locate starts, and lets go of its light.
    const quint32 light = doc->fixtures().first()->id();
    studio->locateFixture(light);
    QCOMPARE(doc->inputOutputMap()->universes().first()->faders().size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(studio->m_locateSessions.isEmpty(), 10000);
    QCOMPARE(doc->inputOutputMap()->universes().first()->faders().size(), 0);
}

void Crashes_Test::aLightOnThePlotMadeAGenericDimmer()
{
    Doc *doc = m_app->doc();
    QLCFixtureDef *par = new QLCFixtureDef;
    par->setManufacturer(QStringLiteral("Test Works"));
    par->setModel(QStringLiteral("Par"));
    QLCFixtureMode *mode = new QLCFixtureMode(par);
    mode->setName(QStringLiteral("Two"));
    for (const char *name : { "Red", "Green" })
    {
        QLCChannel *ch = new QLCChannel;
        ch->setName(QLatin1String(name));
        par->addChannel(ch);
        mode->insertChannel(ch, mode->channels().size());
    }
    par->addMode(mode);
    Fixture *f = new Fixture(doc);
    f->setName(QStringLiteral("Spare"));
    f->setFixtureDefinition(par, mode);
    QVERIFY(doc->addFixture(f));
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(1000, 1000, 0));
    m_app->showContext(QStringLiteral("Lighting Studio"));
    Monitor *studio = Monitor::instance();
    QVERIFY(studio != nullptr);
    studio->updateView();
    QVERIFY(studio->m_graphicsView->m_fixtures.contains(f->id()));

    // Its Properties, Generic > Generic picked, five channels, OK.
    bool picked = false;
    QTimer::singleShot(0, this, [&picked]() {
        AddFixture *dlg = qobject_cast<AddFixture *>(QApplication::activeModalWidget());
        QVERIFY(dlg != nullptr);
        for (QTreeWidgetItemIterator it(dlg->m_tree); *it != nullptr; ++it)
            if ((*it)->text(0) == QLatin1String("Generic") && (*it)->parent() != nullptr
                && (*it)->parent()->text(0) == QLatin1String("Generic"))
                dlg->m_tree->setCurrentItem(*it);
        picked = dlg->fixtureDef() == nullptr;
        dlg->m_channelsSpin->setValue(5);
        dlg->accept();
    });
    QVERIFY(FixtureManager::editDefinitionAndMode(m_app, doc, f->id()));
    QVERIFY(picked);
    QCOMPARE(f->channels(), 5U);
    QCOMPARE(f->heads(), 5);
    QCOMPARE(f->fixtureDef()->model(), QStringLiteral("Generic"));
    QCOMPARE(f->name(), QStringLiteral("Spare"));
}

void Crashes_Test::anotherShowWhileTheBeatIsFromTheAudioInput()
{
    Doc *doc = m_app->doc();
    InputOutputMap *map = doc->inputOutputMap();
    map->setBeatGeneratorType(InputOutputMap::Audio);
    QVERIFY(!doc->existingAudioInputCapture().isNull());
    // One that takes its beat there too: it listens, as the first did.
    m_app->slotLoadDocFromMemory(anotherShow(QStringLiteral("Audio")));
    QCOMPARE(map->beatGeneratorType(), InputOutputMap::Audio);
    QVERIFY(!doc->existingAudioInputCapture().isNull());
    // Another audio input chosen in Settings: it goes on with that one.
    AudioSettingsPanel settings(doc);
    settings.changed();
    QCOMPARE(map->beatGeneratorType(), InputOutputMap::Audio);
    QVERIFY(!doc->existingAudioInputCapture().isNull());
    QVERIFY(map->audioInputBlockMs() > 0);
    // One with its own beat, and one that says nothing of it.
    m_app->slotLoadDocFromMemory(anotherShow(QStringLiteral("Internal")));
    QCOMPARE(map->beatGeneratorType(), InputOutputMap::Internal);
    map->setBeatGeneratorType(InputOutputMap::Audio);
    m_app->slotLoadDocFromMemory(anotherShow());
    QCOMPARE(map->beatGeneratorType(), InputOutputMap::Disabled);
    QVERIFY(doc->existingAudioInputCapture().isNull());
    // And the app is shut with it on (cleanup()).
    map->setBeatGeneratorType(InputOutputMap::Audio);
}

void Crashes_Test::aNewFunctionWithAnotherKindsHeadingSelected_data()
{
    QTest::addColumn<QString>("selected");
    QTest::addColumn<QString>("folder");
    QTest::newRow("the chasers' heading") << "Chaser/" << "";
    QTest::newRow("a folder of chasers") << "Chaser/Songs" << "Songs";
    QTest::newRow("a scene in a folder") << "" << "Acts";
}

void Crashes_Test::aNewFunctionWithAnotherKindsHeadingSelected()
{
    QFETCH(QString, selected);
    QFETCH(QString, folder);
    Doc *doc = m_app->doc();
    Chaser *chaser = new Chaser(doc);
    chaser->setName("Chase");
    chaser->setPath("Songs");
    QVERIFY(doc->addFunction(chaser));
    Scene *scene = new Scene(doc);
    scene->setName("Look");
    scene->setPath("Acts");
    QVERIFY(doc->addFunction(scene));

    FunctionManager *manager = FunctionManager::instance();
    QVERIFY(manager != nullptr);
    FunctionsTreeWidget *tree = manager->m_tree;
    QTreeWidgetItem *row = selected.isEmpty() ? tree->functionItem(scene) : tree->m_foldersMap.value(selected);
    QVERIFY(row != nullptr);
    const struct { void (FunctionManager::*add)(); Function::Type type; } adds[] = {
        { &FunctionManager::slotAddCollection, Function::CollectionType },
        { &FunctionManager::slotAddEFX, Function::EFXType },
        { &FunctionManager::slotAddRGBMatrix, Function::RGBMatrixType },
    };
    for (const auto &a : adds)
    {
        tree->clearSelection();
        row->setSelected(true);
        const QList<Function *> before = doc->functions();
        (manager->*a.add)();
        Function *made = nullptr;
        for (Function *f : doc->functions())
            if (!before.contains(f))
                made = f;
        QVERIFY(made != nullptr);
        QCOMPARE(made->type(), a.type);
        QCOMPARE(made->path(true), folder);
        QVERIFY(tree->functionItem(made) != nullptr);
    }

    // A show saved by a build that kept such a path opens too.
    Collection *stray = new Collection(doc);
    stray->setPath("Chaser/");
    QVERIFY(doc->addFunction(stray));
    QVERIFY(tree->functionItem(stray) != nullptr);
}

QTEST_MAIN(Crashes_Test)
