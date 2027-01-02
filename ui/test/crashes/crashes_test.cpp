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
#include <QRegularExpression>
#include <QSemaphore>
#include <QSettings>
#include <QStyledItemDelegate>
#include <QThreadPool>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "addchannelsgroup.h"
#include "addfixture.h"
#include "addrgbpanel.h"
#include "app.h"
#include "audiosettingspanel.h"
#include "channelsselection.h"
#include "dmxmonitorwindow.h"
#include "fixturegroupsource.h"
#include "fixturemanager.h"
#include "fixtureremap.h"
#include "fixturetreewidget.h"
#include "functionmanager.h"
#include "functionstreewidget.h"
#include "inputoutputmanager.h"
#include "mastertimer.h"
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "rgbmatrix.h"
#include "rgbmatrixeditor.h"
#include "monitorinventorypanel.h"
#include "playbackslider.h"
#include "simpledesk.h"
#include "simpledeskengine.h"
#include "structurestudioview.h"
#include "vcslider.h"
#include "vcxypad.h"
#include "vcxypadarea.h"
#include "vcxypadfixture.h"
#include "vcxypadproperties.h"
#include "zraster.h"
#undef protected
#undef private

#include "boardtransport.h"
#include "controlmap.h"
#include "crashes_test.h"
#include "channelsgroup.h"
#include "chaser.h"
#include "collection.h"
#include "cue.h"
#include "cuestack.h"
#include "doc.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "genericfader.h"
#include "inputoutputmap.h"
#include "monitorproperties.h"
#include "qlcchannel.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcpalette.h"
#include "scene.h"
#include "script.h"
#include "showtreecontroller.h"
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

/* UNDO on a board (BoardTransport asks openWindow()) took a light just added
   from under its own Fixture Properties: OK then wrote to it. */
void Crashes_Test::aBoardsUndoWaitsForAnOpenWindow()
{
    Doc *doc = m_app->doc();
    BoardTransport *bt = doc->controlMap()->transport();
    Fixture *f = new Fixture(doc);
    f->setChannels(4);
    QVERIFY(doc->addFixture(f));
    m_app->showContext(QStringLiteral("Lighting Studio"));
    QCOMPARE(bt->openWindow(), QString());

    QString inProperties, inMenu, inQuestion;
    QTimer::singleShot(300, m_app, [&]() {
        inProperties = bt->openWindow();
        QTimer::singleShot(100, m_app, [&]() {
            inMenu = bt->openWindow();
            QApplication::activePopupWidget()->close();
        });
        QMenu menu;
        menu.addAction("One");
        menu.exec(QPoint(200, 200));
        QTimer::singleShot(100, m_app, [&]() {
            inQuestion = bt->openWindow();
            QApplication::activeModalWidget()->close();
        });
        QMessageBox::question(m_app, QString(), "Sure?", QMessageBox::Yes | QMessageBox::No);
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible() && w->windowTitle().startsWith(QStringLiteral("Fixture Properties")))
                w->close();
    });
    Monitor::instance()->editFixturesProperties({ f->id() });
    QVERIFY2(inProperties.startsWith(QStringLiteral("Fixture Properties")), qPrintable(inProperties));
    QVERIFY(!inMenu.isEmpty() && inMenu != inProperties);
    QVERIFY(!inQuestion.isEmpty() && inQuestion != inProperties);
    QCOMPARE(bt->openWindow(), QString());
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

/** A Flash button held -- a key, or a pad that latches -- as its scene is
 *  deleted, or as another show is opened. The output timer went on asking the
 *  scene that was gone for its levels. */
void Crashes_Test::aSceneHeldAsAFlashThenDeleted()
{
    Doc *doc = m_app->doc();
    MasterTimer *timer = doc->masterTimer();
    QVERIFY(timer->running());
    auto held = [doc, timer]() {
        Fixture *f = new Fixture(doc);
        f->setChannels(1);
        if (!doc->addFixture(f))
            return static_cast<Scene *>(nullptr);
        Scene *scene = new Scene(doc);
        scene->setValue(f->id(), 0, 255);
        doc->addFunction(scene);
        scene->flash(timer, false, false);      // VCButton's, Flash
        return scene;
    };
    auto sources = [timer]() {
        QMutexLocker locker(&timer->m_dmxSourceListMutex);
        return timer->m_dmxSourceList;
    };
    Universe *universe = doc->inputOutputMap()->universes().first();

    Scene *scene = held();
    QVERIFY(scene != nullptr);
    const DMXSource *gone = scene;
    QVERIFY(sources().contains(gone));
    QTRY_COMPARE(int(universe->postGMValue(0)), 255);
    QVERIFY(doc->deleteFunction(scene->id()));
    QVERIFY(!sources().contains(gone));
    QTRY_COMPARE(int(universe->postGMValue(0)), 0);     // nothing left hanging
    QVERIFY(doc->deleteFixture(doc->fixtures().first()->id()));

    scene = held();
    QVERIFY(scene != nullptr);
    gone = scene;
    QTRY_VERIFY(!universe->faders().isEmpty());
    m_app->slotLoadDocFromMemory(anotherShow());
    QCOMPARE(doc->fixtures().first()->name(), QStringLiteral("From the web"));
    QVERIFY(!sources().contains(gone));
    QTest::qWait(100);
}

/** A Simple Desk cue list playing, then another show: the app waited for the
 *  output timer to end it, and had stopped that timer itself. (On the old
 *  code this test never ends.) */
void Crashes_Test::anotherShowWhileSimpleDeskPlays()
{
    Doc *doc = m_app->doc();
    SimpleDeskEngine *desk = SimpleDesk::instance()->m_engine;
    CueStack *stack = desk->cueStack(0);
    QVERIFY(stack != nullptr);
    Cue cue(QStringLiteral("One"));
    cue.setValue(0, 255);
    stack->appendCue(cue);
    stack->start();
    stack->nextCue();
    QTRY_VERIFY(stack->isStarted());
    QTRY_COMPARE(int(doc->inputOutputMap()->universes().first()->postGMValue(0)), 255);
    m_app->slotLoadDocFromMemory(anotherShow());
    QCOMPARE(doc->fixtures().first()->name(), QStringLiteral("From the web"));
    QTRY_COMPARE(int(doc->inputOutputMap()->universes().first()->postGMValue(0)), 0);

    // And held on its flash button, then its show is shut.
    stack = desk->cueStack(0);
    stack->appendCue(cue);
    stack->setFlashing(true);
    const DMXSource *gone = stack;
    QTRY_VERIFY(stack->isStarted());
    m_app->slotLoadDocFromMemory(anotherShow());
    QMutexLocker locker(&doc->masterTimer()->m_dmxSourceListMutex);
    QVERIFY(!doc->masterTimer()->m_dmxSourceList.contains(gone));
}

/* Simple Desk shows as many playbacks as fit. The last one selected, then a
   narrower window: its slider was gone, and the next show opened, or the next
   playback selected, reached for it. */
void Crashes_Test::aPlaybackSelectedThenANarrowerWindow()
{
    SimpleDesk *desk = SimpleDesk::instance();
    auto wide = [desk](int w) {
        QResizeEvent e(QSize(w, 700), desk->size());
        QApplication::sendEvent(desk, &e);
        QList<PlaybackSlider *> all = desk->findChildren<PlaybackSlider *>();
        std::sort(all.begin(), all.end(), [](PlaybackSlider *a, PlaybackSlider *b) {
            return a->property("playback").toUInt() < b->property("playback").toUInt();
        });
        return all;
    };
    const QList<PlaybackSlider *> many = wide(1700);
    QVERIFY(many.size() > 10);
    emit many.last()->selected();
    const QList<PlaybackSlider *> few = wide(500);
    QVERIFY(few.size() > 1 && few.size() < many.size());
    emit few.first()->selected();                       // the next one selected
    emit wide(1700).last()->selected();
    wide(20);                                           // as narrow as it gets: one stays
    m_app->slotLoadDocFromMemory(anotherShow());        // and the next show
    QVERIFY(m_app->doc()->fixture(7) != nullptr);
    QVERIFY(!desk->findChildren<PlaybackSlider *>().isEmpty());
}

/** The last universe can be deleted with lights in it (the app asks, and says
 *  they lose their output). Whatever plays or is opened with them then does
 *  without: each of these took a universe that was no longer in the list. */
void Crashes_Test::aUniverseDeletedWithLightsInIt()
{
    Doc *doc = m_app->doc();
    InputOutputMap *iom = doc->inputOutputMap();
    MasterTimer *timer = doc->masterTimer();
    auto light = [doc](quint32 universe) {
        Fixture *f = new Fixture(doc);
        f->setUniverse(universe);
        f->setChannels(2);
        doc->addFixture(f);
        return f->id();
    };
    const quint32 here = light(0);
    const quint32 gone = light(4);
    QCOMPARE(iom->universesCount(), 5U);
    const uint goneAt = 4 << 9;

    // Held by hand on the desk, and in a cue list of its own.
    SimpleDeskEngine *desk = SimpleDesk::instance()->m_engine;
    desk->setValue(goneAt, 200);
    Cue cue(QStringLiteral("One"));
    cue.setValue(goneAt + 1, 255);
    CueStack *stack = desk->cueStack(0);
    stack->appendCue(cue);
    // A level slider, an XY pad.
    VCSlider slider(m_app, doc);
    slider.addLevelChannel(gone, 0);
    slider.setSliderMode(VCSlider::Level);
    VCXYPad pad(m_app, doc);
    VCXYPadFixture head(doc);
    head.setHead(GroupHead(gone, 0));
    pad.appendFixture(head);
    QTRY_COMPARE(int(iom->universe(4)->postGMValue(0)), 200);

    QVERIFY(iom->removeUniverse(4));

    stack->start();
    stack->nextCue();
    slider.setLevelValue(100);
    pad.m_area->setPosition(QPointF(20, 20));
    Scene *scene = new Scene(doc);
    scene->setValue(gone, 0, 255);
    scene->setValue(here, 0, 255);
    doc->addFunction(scene);
    scene->flash(timer, false, false);
    Script *script = new Script(doc);
    script->setData(QStringLiteral("setfixture:%1 ch:0 val:100\nwait:1s").arg(gone));
    doc->addFunction(script);
    script->start(timer, FunctionParent::master());
    // Still sending: the scene's other light comes up.
    QTRY_COMPARE(int(iom->universe(0)->postGMValue(0)), 255);
    QTest::qWait(200);
    scene->unFlash(timer);
    QTRY_COMPARE(int(iom->universe(0)->postGMValue(0)), 0);
    script->stop(FunctionParent::master());
    SimpleDesk::instance()->clearContents();

    // The three dialogs that list lights by universe.
    ChannelsGroup group(doc);
    AddChannelsGroup groupDialog(m_app, doc, &group);
    ChannelsSelection channels(doc, m_app);
    FixtureRemap remap(doc, m_app);
    bool named = false;
    for (QTreeWidgetItemIterator it(channels.m_channelsTree); *it != nullptr; ++it)
        named = named || (*it)->text(0) == QStringLiteral("Universe 5");
    QVERIFY(named);
    QVERIFY(!doc->updateFixtureChannelCapabilities(gone, QList<int>() << 0, QList<int>()));
    QVERIFY(doc->updateFixtureChannelCapabilities(here, QList<int>() << 0, QList<int>()));
}

/** The XY pad's properties, Presets: the pad there moved with a light in its
 *  list that has no address. The output thread stayed on that row for good,
 *  and the app with it. */
void Crashes_Test::theXYPadsPageWithALightNotPatched()
{
    Doc *doc = m_app->doc();
    Fixture *kept = new Fixture(doc);
    kept->setChannels(2);
    kept->setPatched(false);
    QVERIFY(doc->addFixture(kept));
    VCXYPad pad(m_app, doc);
    VCXYPadFixture head(doc);
    head.setHead(GroupHead(kept->id(), 0));
    pad.appendFixture(head);
    {
        VCXYPadProperties page(&pad, doc);
        page.m_tab->setCurrentIndex(2);
        page.m_xyArea->setPosition(QPointF(30, 40));
        QTRY_VERIFY(!page.m_xyArea->m_changed);
    }
    // The next frames go out.
    Fixture *f = new Fixture(doc);
    f->setChannels(1);
    f->setAddress(10);
    QVERIFY(doc->addFixture(f));
    Scene *scene = new Scene(doc);
    scene->setValue(f->id(), 0, 255);
    doc->addFunction(scene);
    scene->flash(doc->masterTimer(), false, false);
    QTRY_COMPARE(int(doc->inputOutputMap()->universes().first()->postGMValue(10)), 255);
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

/* Remap Fixtures: the cues on a group that changed were made again between two
   functions, and one no cue had any more was deleted under the list being gone
   through. Now once, when all is remapped. */
void Crashes_Test::remapWithACueOnAGroup_data()
{
    QTest::addColumn<bool>("mapped");
    QTest::newRow("its lights cloned and moved") << true;
    QTest::newRow("its lights left out") << false;
}

void Crashes_Test::remapWithACueOnAGroup()
{
    QFETCH(bool, mapped);
    Doc *doc = m_app->doc();
    m_app->clearDocument();
    FixtureGroup *all = new FixtureGroup(doc);
    FixtureGroup *left = new FixtureGroup(doc);
    QVERIFY(doc->addFixtureGroup(all) && doc->addFixtureGroup(left));
    for (int i = 0; i < 3; ++i)
    {
        Fixture *light = new Fixture(doc);
        light->setName(QStringLiteral("Par %1").arg(i));
        light->setChannels(1);
        light->setAddress(quint32(10 + i));
        QVERIFY(doc->addFixture(light));
        if (i > 0)
            QVERIFY(all->assignFixture(light->id()));
        if (i == 1)
            QVERIFY(left->assignFixture(light->id()));
    }
    QVERIFY(doc->deleteFixture(doc->fixtures().first()->id()));     // so a clone has another number
    for (int i = 0; i < 20; ++i)        // the show's own, to be gone through
        QVERIFY(doc->addFunction(new Scene(doc)));

    // The left light is its own layer's: the layer on them all leaves it out.
    ShowTreeController *tree = doc->showTree();
    const quint32 cue = tree->addCue(tree->addCueList(tree->addProduction("Show"), "List"), -1, "On");
    quint32 full = QLCPalette::invalidId();
    for (FixtureGroup *group : { all, left })
    {
        QLCPalette *level = new QLCPalette(QLCPalette::Dimmer, doc);
        level->setValue(group == all ? 255 : 127);
        QVERIFY(doc->addPalette(level));
        if (group == all)
            full = level->id();
        ShowTree::Target on;
        on.groups << group->id();
        QVERIFY(tree->setLayerLook(cue, tree->addLayer(cue, on), tree->lookForPalette(level->id())));
    }
    const auto leftOut = [&]() {
        for (quint32 id : doc->function(tree->cue(cue)->collection)->components())
            if (const Scene *s = qobject_cast<const Scene *>(doc->function(id)))
                if (s->fixtureGroups().contains(all->id()))
                    return s->excludedFixtures(full);
        return QList<quint32>();        // on no light: nothing to play
    };
    QTRY_COMPARE(leftOut(), left->fixtureList());
    QCOMPARE(leftOut().size(), 1);

    QTemporaryDir folder;
    FixtureRemap remap(doc, m_app);
    // A show with no file is offered no name, and OK asks for one.
    remap.m_targetProjectLabel->setText(folder.filePath(QStringLiteral("Remapped.qlcc")));
    if (mapped)
    {
        for (QTreeWidgetItemIterator it(remap.m_sourceTree); *it != nullptr; ++it)
            if ((*it)->text(0).startsWith(QStringLiteral("Par ")))
            {
                remap.m_sourceTree->clearSelection();
                (*it)->setSelected(true);
                remap.slotCloneSourceFixture();
            }
        QCOMPARE(remap.m_targetDoc->fixtures().size(), 2);
    }
    int gone = 0;
    const QMetaObject::Connection said = connect(doc, &Doc::functionRemoved, this, [&]() { ++gone; });
    remap.accept();
    QCOMPARE(gone, 0);
    QCOMPARE(left->fixtureList().size(), mapped ? 1 : 0);

    // And then, once: the cue is on what the groups have now.
    QTRY_VERIFY(gone > 0);
    QCOMPARE(leftOut(), left->fixtureList());
    disconnect(said);
    m_app->clearDocument();
}

/* "None" picked as the group in the RGB Matrix editor: the preview's dots went
   with its picture, and once more with the next pattern, or as it closed. */
void Crashes_Test::aMatrixWithItsGroupTakenAway()
{
    Doc *doc = m_app->doc();
    FixtureGroup *group = new FixtureGroup(doc);
    group->setSize(QSize(3, 1));
    for (int i = 0; i < 3; ++i)
    {
        Fixture *light = new Fixture(doc);
        light->setChannels(1);
        light->setAddress(quint32(10 + i));
        QVERIFY(doc->addFixture(light));
        group->assignHead(QLCPoint(i, 0), GroupHead(light->id(), 0));
    }
    QVERIFY(doc->addFixtureGroup(group));
    RGBMatrix *matrix = new RGBMatrix(doc);
    matrix->setAlgorithm(RGBAlgorithm::algorithm(doc, QStringLiteral("Plain Color")));
    matrix->setFixtureGroup(group->id());
    QVERIFY(doc->addFunction(matrix));
    {
        RGBMatrixEditor editor(nullptr, matrix, doc);
        QCOMPARE(int(editor.m_previewHash.size()), 3);
        const int none = editor.m_fixtureGroupCombo->findText(editor.tr("None"));
        QVERIFY(none >= 0);
        editor.slotFixtureGroupActivated(none);
        QCOMPARE(int(editor.m_previewHash.size()), 0);
        QVERIFY(!editor.m_previewTimer->isActive());
        editor.slotPatternActivated(editor.m_patternCombo->currentIndex());
        // The group again, then none, and closed.
        editor.slotFixtureGroupActivated(editor.m_fixtureGroupCombo->findData(group->id()));
        QCOMPARE(int(editor.m_previewHash.size()), 3);
        editor.slotFixtureGroupActivated(none);
    }
    m_app->clearDocument();
}

void Crashes_Test::aBigRgbPanel()
{
    m_app->showContext(QStringLiteral("Fixtures"));
    int changes = 0;
    connect(m_app->doc(), &Doc::fixtureGroupChanged, this, [&changes]() { ++changes; });
    QTimer::singleShot(0, m_app, []() {
        AddRGBPanel *panel = qobject_cast<AddRGBPanel *>(QApplication::activeModalWidget());
        if (panel == nullptr)
            return;
        panel->m_columnSpin->setValue(16);
        panel->m_rowSpin->setValue(40);
        panel->accept();
    });
    FixtureManager::instance()->slotAddRGBPanel();
    const QList<FixtureGroup *> groups = m_app->doc()->fixtureGroups();
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.first()->headList().size(), 16 * 40);
    QVERIFY2(changes >= 1 && changes < 5, qPrintable(QString::number(changes)));
}

void Crashes_Test::manyLightsAtOnce()
{
    m_app->showContext(QStringLiteral("Lighting Studio"));
    MonitorInventoryPanel *waiting = Monitor::instance()->m_inventoryPanel;
    QVERIFY(waiting != nullptr);
    m_app->showContext(QStringLiteral("Programming"));
    FixtureGroupSource *groups = m_app->findChild<FixtureGroupSource *>();
    QVERIFY(groups != nullptr);
    QTest::qWait(0);
    Doc *doc = m_app->doc();
    QSignalSpy rebuilt(groups->model(), &QAbstractItemModel::modelReset);
    QSignalSpy listed(waiting->m_tree->model(), &QAbstractItemModel::modelReset);
    for (int i = 0; i < 200; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("Light %1").arg(i));
        f->setAddress(quint32(i));
        f->setChannels(1);
        QVERIFY(doc->addFixture(f));
    }
    QTRY_VERIFY(!groups->m_more.isActive());
    QVERIFY2(rebuilt.count() <= 3, qPrintable(QString::number(rebuilt.count())));
    QTRY_VERIFY(!waiting->m_reloadQueued);
    QVERIFY2(listed.count() <= 3, qPrintable(QString::number(listed.count())));
    // All there, the last one too.
    int lights = 0;
    for (QTreeWidgetItemIterator it(groups); *it != nullptr; ++it)
        lights += (*it)->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::FixtureNode;
    QCOMPARE(lights, 200);
}

void Crashes_Test::theRigIsDrawnWhileSongsAreRead()
{
    /* The Timeline reads its songs on the global pool, seconds each. Here
       every thread of it is busy until the light is on the picture. */
    QThreadPool *pool = QThreadPool::globalInstance();
    QSemaphore begun, over;
    std::atomic<int> gaveUp{0};
    const int songs = pool->maxThreadCount();
    for (int i = 0; i < songs; ++i)
        pool->start([&]() {
            begun.release();
            if (!over.tryAcquire(1, 3000))
                ++gaveUp;
        });
    begun.acquire(songs);
    QImage frame(900, 600, QImage::Format_ARGB32_Premultiplied);
    frame.fill(qRgb(0, 0, 0));
    QImage light(frame.size(), frame.format());
    light.fill(qRgb(0, 0, 50));
    ZRaster::composeLight(frame, light, QPoint(0, 0));
    over.release(songs);
    pool->waitForDone();
    QCOMPARE(gaveUp.load(), 0);
    for (int y = 0; y < frame.height(); y += 7)
        QCOMPARE(frame.pixel(450, y), qRgb(0, 0, 50));
}

namespace
{
/** How many cells' sizes were asked for */
class SizeCounter final : public QStyledItemDelegate
{
public:
    mutable int asked = 0;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        ++asked;
        return QStyledItemDelegate::sizeHint(option, index);
    }
};
}

void Crashes_Test::expandAllInABigFixtureList()
{
    const int count = 100;
    Doc *doc = m_app->doc();
    for (int i = 0; i < count; ++i)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("Light %1").arg(i));
        f->setAddress(quint32(i));
        f->setChannels(1);
        QVERIFY(doc->addFixture(f));
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName(QStringLiteral("Group %1").arg(i));
        g->assignFixture(f->id());
        QVERIFY(doc->addFixtureGroup(g));
    }
    m_app->showContext(QStringLiteral("Fixtures"));
    QTreeWidget *list = FixtureManager::instance()->m_fixtures_tree;
    list->collapseAll();
    QTest::qWait(50);
    SizeCounter counter;
    list->setItemDelegate(&counter);
    list->expandAll();
    QTRY_VERIFY(!list->property("columnsFitSoon").toBool());
    const int rows = 2 * count + 20;        // the groups, their lights and the folders
    QVERIFY2(counter.asked <= 6 * rows * list->columnCount(), qPrintable(QString::number(counter.asked)));
    // And they do fit.
    QVERIFY(list->columnWidth(0) >= static_cast<QAbstractItemView *>(list)->sizeHintForColumn(0));
    list->setItemDelegate(nullptr);
}

namespace
{
class BoxCounter final : public QObject
{
public:
    int boxes = 0;

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        boxes += e->type() == QEvent::ChildAdded ? 1 : 0;
        return false;
    }
};
}

void Crashes_Test::aBigShowWithTheDmxMonitorOpen()
{
    const int lights = 120;
    QString xml = anotherShow();
    QString more;
    for (int i = 0; i < lights - 1; ++i)
        more += QStringLiteral("<Fixture><Manufacturer>Generic</Manufacturer><Model>Generic</Model><Mode>Generic</Mode>"
                               "<ID>%1</ID><Name>Light %1</Name><Universe>0</Universe><Address>%2</Address>"
                               "<Channels>1</Channels></Fixture>").arg(100 + i).arg(60 + i);
    xml.replace(QStringLiteral("</Engine>"), more + QStringLiteral("</Engine>"));

    m_app->slotDmxMonitor();
    DmxMonitorWindow *window = m_app->findChild<DmxMonitorWindow *>("dmxMonitorWindow");
    QVERIFY(window != nullptr && window->isVisible());
    BoxCounter counter;
    window->m_canvas->installEventFilter(&counter);
    m_app->slotLoadDocFromMemory(xml);
    QTRY_COMPARE(window->shownFixtures().size(), lights);
    QVERIFY2(counter.boxes <= 3 * lights, qPrintable(QString::number(counter.boxes)));
    // And as the show goes: none is left on a fixture that is not there.
    m_app->clearDocument();
    QVERIFY(window->shownFixtures().isEmpty());
}

/* A damaged show's truss, a hundred thousand kilometres off: the floor the rig
   view rules under everything was more squares than there are numbers for. */
void Crashes_Test::aPieceFarOffTheStage()
{
    MonitorProperties *mp = m_app->doc()->monitorProperties();
    Truss *truss = mp->addTruss();
    truss->setLength(3.0f);
    for (float farSide : { 1.0e8f, -1.0e8f, std::numeric_limits<float>::infinity() })
    {
        truss->setOrigin(QVector3D(farSide, 2.0f, 4.0f));
        StructureStudioView view(m_app->doc(), StructureStudioView::StageKind, 0);
        view.setPlane(StructureStudioView::Angled);
        view.resize(400, 300);
        QVERIFY(!view.grab().isNull());
    }
    m_app->clearDocument();
}

/* Connections, a late universe selected, then a show with fewer: as each new
   one came, the rows of the last show went, and an editor was made for each. */
void Crashes_Test::aShowWithFewerUniversesUnderConnections()
{
    InputOutputMap *iom = m_app->doc()->inputOutputMap();
    while (iom->universesCount() < 6)
        QVERIFY(iom->addUniverse());
    InputOutputManager *manager = InputOutputManager::instance();
    QVERIFY(manager != nullptr);
    QCOMPARE(manager->m_list->count(), 6);
    manager->selectUniverse(5);
    QCOMPARE(int(manager->m_editorUniverse), 5);

    QTest::failOnWarning(QRegularExpression(QStringLiteral("out of bounds")));
    iom->removeAllUniverses();
    QVERIFY(iom->addUniverse());                    // as a show is read
    QVERIFY(iom->addUniverse());
    QCOMPARE(manager->m_list->count(), 2);
    QVERIFY(iom->addUniverse(4));                   // and those before it, to fill the gap
    QCOMPARE(manager->m_list->count(), 5);
    for (int i = 0; i < 5; ++i)
        QCOMPARE(manager->m_list->item(i)->data(Qt::UserRole).toInt(), i);
    emit m_app->doc()->loaded();
    QVERIFY(manager->currentUniverse() < 5);
    QCOMPARE(manager->m_editorUniverse, manager->currentUniverse());
    m_app->clearDocument();
}

QTEST_MAIN(Crashes_Test)
