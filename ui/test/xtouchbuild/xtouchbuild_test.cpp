/*
  Q Light Controller Plus - qlcconsole
  xtouchbuild_test.cpp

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

/* Bench NX7-NX9 (evoms, build 6627, the X-Touch on USB): A.INST said
   "Mode: Build" and lit BU, then the scribble strips were sent blank and
   SEL, SHIFT + F1 and the faders did nothing, silently. The engine's own
   test (surfacesim) hands Build mode a fake Workbench; this one is the
   whole app: the Build tab's Workbench, the Show Tree's Open in Workbench,
   and the board's MIDI in and its SysEx out. */

#include <QApplication>
#include <QFileInfo>
#include <QDialog>
#include <QMenu>
#include <QMessageBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "programmingmanager.h"
#include "workbench.h"
#include "showtreeview.h"
#undef protected
#undef private
#include "simmididevice.h"
#include "showtreecontroller.h"
#include "workbenchstack.h"
#include "treecuestack.h"
#include "boardtransport.h"
#include "ioplugincache.h"
#include "layerrides.h"
#include "controlmap.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "collection.h"
#include "qlcfile.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "xtouchbuild_test.h"

namespace
{
const QString kXTouch = QStringLiteral("X-Touch INT");
const QString kProfile = QStringLiteral("Behringer X-Touch");
const quint32 kUniverse = 3;
// The X-Touch's Mackie Control notes.
const int kAudioTracks = 64, kAudioInst = 65, kShift = 70, kF1 = 54, kUndo = 81, kCancel = 82;
const int kSel1 = 24;
// Fader 1 (pitch bend on MIDI channel 1), as a QLC+ channel.
const QString kFader1 = QStringLiteral("#513");

void settle(int ms = 0)
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    if (ms > 0)
        QTest::qWait(ms);
}

void closeDialogs()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr)
        return;
    QString text = w->windowTitle();
    if (QMessageBox *mb = qobject_cast<QMessageBox *>(w))
        text += QStringLiteral(": ") + mb->text();
    qWarning().noquote() << "[XTouchBuild] closed" << w->metaObject()->className() << text;
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}
}

void XTouchBuild_Test::initTestCase()
{
    // No real plugin (and so no real board of this machine): the stub only.
    m_pluginDir = new QTemporaryDir();
    QVERIFY(m_pluginDir->isValid());
    qputenv("QLC_IOPLUGIN_DIR", m_pluginDir->path().toLocal8Bit());
    QTimer *closer = new QTimer(this);
    connect(closer, &QTimer::timeout, this, &closeDialogs);
    closer->start(50);
    m_app = new App();
    m_app->init();
    m_app->showNormal();
    m_app->resize(1440, 900);
    QDir stubDir(QStringLiteral("../../../engine/test/iopluginstub"));
    stubDir.setFilter(QDir::Files);
    stubDir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    IOPluginCache *cache = m_app->doc()->ioPluginCache();
    if (cache->plugin(QStringLiteral("I/O Plugin Stub")) == nullptr)
        cache->load(stubDir);
    m_stub = static_cast<IOPluginStub *>(cache->plugin(QStringLiteral("I/O Plugin Stub")));
    QVERIFY2(m_stub != nullptr, "the I/O plugin stub did not load");
    m_stub->m_acceptShowControl = true;
    m_stub->m_nameOverride = QStringLiteral("MIDI");   // as macOS's MIDI plugin: the bench show patches "MIDI"     // the board takes its SysEx (the strips)

    // The X-Touch on USB, its profile, its input and feedback patched on universe 4 (CoupDeGras).
    m_xt = new SimMidiDevice(m_app->doc(), m_stub, kXTouch, kUniverse, kProfile,
                             QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/Behringer-X-Touch.qxi"));
    QVERIFY2(m_xt->profile() != nullptr, "the X-Touch profile did not load");
    QVERIFY2(m_xt->plug(), qPrintable(m_xt->lastError()));
    QVERIFY(m_app->doc()->controlMap()->transport()->isBoard(kUniverse));
    makeShow();
    /* Opened from its file, as the bench opens CoupDeGras: saved, the
       workspace cleared, the file loaded (the board patched by the show). */
    QTemporaryDir showDir;
    const QString path = QDir(showDir.path()).filePath(QStringLiteral("xtouchbuild.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    settle(100);
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    settle(500);
    Doc *doc = m_app->doc();
    QVERIFY(doc->function(m_collection) != nullptr && doc->function(m_collection)->name() == QLatin1String("Both"));
    QVERIFY(doc->showTree()->cue(m_cue) != nullptr);
    QVERIFY2(doc->controlMap()->transport()->isBoard(kUniverse), "the show's X-Touch patch did not come back");
    QCOMPARE(doc->mode(), Doc::Design);
    settle(50);
}

void XTouchBuild_Test::cleanupTestCase()
{
    settle();
    if (m_app != nullptr)
    {
        m_app->doc()->setMode(Doc::Design);
        settle(50);
        m_app->doc()->resetModified();
    }
    delete m_xt;
    m_xt = nullptr;
    if (m_stub != nullptr)
    {
        m_stub->m_lineNames.clear();
        m_stub->m_linesAreHardware = false;
    }
    delete m_app;
    m_app = nullptr;
    delete m_pluginDir;
    m_pluginDir = nullptr;
}

void XTouchBuild_Test::init()
{
    // Each step starts in Cues, as the board does after a show is opened.
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    bt->setMode(kUniverse, BoardTransport::Cues);
    settle();
}

/* Two dimmers; two scenes and a collection of them (NX7); a Show Tree cue
   with two layers, Front and Back, at full (NX9). */
void XTouchBuild_Test::makeShow()
{
    Doc *doc = m_app->doc();
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("XT Dimmer");
    def->setType(QLCFixtureDef::Dimmer);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("1ch");
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setGroup(QLCChannel::Intensity);
    ch->setControlByte(QLCChannel::MSB);
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    QLCFixtureHead head;
    head.addChannel(0);
    mode->insertHead(-1, head);
    def->addMode(mode);
    QList<quint32> dimmers;
    for (int i = 0; i < 2; ++i)
    {
        Fixture *fxi = new Fixture(doc);
        fxi->setName(QString("Dimmer %1").arg(i + 1));
        fxi->setFixtureDefinition(def, mode);
        fxi->setUniverse(0);
        fxi->setAddress(quint32(i));
        doc->addFixture(fxi);
        dimmers << fxi->id();
    }

    Collection *c = new Collection(doc);
    c->setName(QStringLiteral("Both"));
    for (int i = 0; i < 2; ++i)
    {
        Scene *s = new Scene(doc);
        s->setName(i == 0 ? QStringLiteral("Red") : QStringLiteral("Blue"));
        s->setValue(dimmers.at(i), 0, 255);
        QVERIFY(doc->addFunction(s));
        QVERIFY(c->addFunction(s->id()));
    }
    QVERIFY(doc->addFunction(c));
    m_collection = c->id();

    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer);
    full->setName("Full");
    full->setValue(255);
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("Coup");
    const quint32 list = st->addCueList(prod, "Act One", ShowTree::ListMode::NonTracking);
    m_cue = st->addCue(list, -1, QStringLiteral("SHOUT"));
    ShowTree::Target front, back;
    front.fixtures = { dimmers.first() };
    back.fixtures = { dimmers.last() };
    m_front = st->addLayer(m_cue, front, "Front");
    QVERIFY(st->setLayerLook(m_cue, m_front, st->lookForPalette(full->id())));
    QVERIFY(st->setLayerLook(m_cue, st->addLayer(m_cue, back, "Back"), st->lookForPalette(full->id())));
    /* NX7-NX9 as the bench: a cue that plays the collection as a layer
       (▣ 0.0.4-SHOUT under 0.0.4), and one beside it. */
    m_playsCollection = st->addCue(list, -1, QStringLiteral("PLAYS"));
    ShowTree::Target opaque;
    opaque.function = m_collection;
    m_opaqueLayer = st->addLayer(m_playsCollection, opaque, QString());
    QVERIFY(st->setLayerLook(m_playsCollection, st->addLayer(m_playsCollection, front, "Wash"),
                             st->lookForPalette(full->id())));
    /* A tracking list: T2 has its own Front, Back carried in from T1. The
       tree lists Front, then ⤳ Back; the resolution has Back first. */
    const quint32 two = st->addCueList(prod, "Act Two", ShowTree::ListMode::Tracking);
    const quint32 t1 = st->addCue(two, -1, QStringLiteral("T1"));
    QVERIFY(st->setLayerLook(t1, st->addLayer(t1, back, "Back"), st->lookForPalette(full->id())));
    m_tracked = st->addCue(two, 0, QStringLiteral("T2"));
    m_trackedFront = st->addLayer(m_tracked, front, "Front");
    QVERIFY(st->setLayerLook(m_tracked, m_trackedFront, st->lookForPalette(full->id())));
    QVERIFY(st->setCurrentProduction(prod) || st->currentProduction() == prod);
    settle(50);
}

bool XTouchBuild_Test::key(int note)
{
    return m_xt->noteOn(1, note, 127) && m_xt->noteOn(1, note, 0);
}

/* What the scribble strips say now: the last Mackie Control strip SysEx
   sent for line @p line (0 the upper, 1 the lower), strip by strip. */
QStringList XTouchBuild_Test::stripLine(int line) const
{
    const QByteArray head = QByteArray::fromHex("F00000661412");
    for (int i = int(m_stub->m_showControlSent.size()) - 1; i >= 0; --i)
    {
        const QByteArray m = m_stub->m_showControlSent.at(i).second;
        if (!m.startsWith(head) || m.size() < 7 + 56 || uchar(m.at(6)) != (line == 0 ? 0x00 : 0x38))
            continue;
        QStringList out;
        for (int s = 0; s < 8; ++s)
            out << QString::fromLatin1(m.mid(7 + s * 7, 7)).trimmed();
        return out;
    }
    return QStringList();
}

QString XTouchBuild_Test::footer() const
{
    return m_app->statusBar()->currentMessage();
}

void XTouchBuild_Test::theStripsAreTheCollectionsScenes()
{
    ProgrammingManager *pm = ProgrammingManager::instance();
    QVERIFY(pm != nullptr);
    m_app->m_tab->setCurrentWidget(pm);
    Workbench *bench = pm->workbench();
    bench->load(m_collection);
    settle(50);
    QCOMPARE(bench->stack()->layers().size(), 2);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();

    // A.INST: Build mode, its key blinking (velocity 1), BU on the display.
    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    QCOMPARE(m_xt->lamp(quint32(128 + kAudioInst)), 1);
    QCOMPARE(m_xt->lamp(75u), int(BoardTransport::mcuSegment(QLatin1Char('B'))));
    QCOMPARE(m_xt->lamp(74u), int(BoardTransport::mcuSegment(QLatin1Char('U'))));
    // The strips name the two scenes, "--" under each (a scene's fader has no job).
    const QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Red") && names.at(1) == QLatin1String("Blue")
                 && names.at(2).isEmpty(),
             qPrintable(QStringLiteral("strips: [%1]; chip: %2; footer: %3")
                           .arg(names.join(QStringLiteral("|")), bt->chipText(kUniverse), footer())));
    const QStringList levels = stripLine(1);
    QVERIFY2(levels.size() == 8 && levels.at(0) == QLatin1String("--") && levels.at(1) == QLatin1String("--"),
             qPrintable(QStringLiteral("lower line: [%1]").arg(levels.join(QStringLiteral("|")))));
    // SEL 1 and 2 lit (a row to select), SEL 3 dark.
    QCOMPARE(m_xt->lamp(quint32(128 + kSel1)), 127);
    QCOMPARE(m_xt->lamp(quint32(128 + kSel1 + 1)), 127);
    QVERIFY(m_xt->lamp(quint32(128 + kSel1 + 2)) <= 0);

    // Fader 1: nothing rides; the footer says it has no job.
    QVERIFY(m_xt->set(kFader1, 127));
    QVERIFY(m_xt->set(kFader1, 40));
    settle();
    QVERIFY(!m_app->doc()->controlMap()->layerRides()->hasRides());
    QVERIFY2(footer().contains(QStringLiteral("no job")) && footer().contains(QStringLiteral("Red")),
             qPrintable(footer()));

    // SEL 2: row 2 selected in the Workbench, SEL 2 blinks.
    QVERIFY(key(kSel1 + 1));
    settle(50);
    QCOMPARE(bench->boardSelectedLayer(), 1);
    QCOMPARE(m_xt->lamp(quint32(128 + kSel1 + 1)), 1);
    QCOMPARE(m_xt->lamp(quint32(128 + kSel1)), 127);
}

void XTouchBuild_Test::shiftF1AddsASceneAndUndoTakesItAway()
{
    ProgrammingManager *pm = ProgrammingManager::instance();
    m_app->m_tab->setCurrentWidget(pm);
    Workbench *bench = pm->workbench();
    bench->load(m_collection);
    settle(50);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    Collection *c = qobject_cast<Collection *>(m_app->doc()->function(m_collection));
    QVERIFY(c != nullptr);
    QCOMPARE(c->functions().size(), 2);

    // SHIFT held: F1 is + Scene, lit.
    QVERIFY(m_xt->noteOn(1, kShift, 127));
    settle();
    QCOMPARE(m_xt->lamp(quint32(128 + kF1)), 127);
    QVERIFY(key(kF1));
    QVERIFY(m_xt->noteOn(1, kShift, 0));
    settle(50);
    QVERIFY2(c->functions().size() == 3, qPrintable(footer()));
    QCOMPARE(bench->stack()->layers().size(), 3);
    QCOMPARE(stripLine(0).at(2).isEmpty(), false);      // the new scene named on strip 3

    // UNDO: it goes away.
    QVERIFY(key(kUndo));
    settle(50);
    c = qobject_cast<Collection *>(m_app->doc()->function(m_collection));
    QVERIFY(c != nullptr);
    QVERIFY2(c->functions().size() == 2, qPrintable(footer()));
    QCOMPARE(bench->stack()->layers().size(), 2);
    QVERIFY2(stripLine(0).at(2).isEmpty(), qPrintable(stripLine(0).join(QStringLiteral("|"))));

    // F1 alone: this computer's console key (Sub GO), not + Scene.
    QVERIFY(!bt->owns(kUniverse, quint32(128 + kF1)));
    QVERIFY(key(kF1));
    settle(50);
    QCOMPARE(c->functions().size(), 2);
}

/* NX7 as the bench did it: the qlcconsole view has no Build tab (Q228), so a
   collection opened from anywhere (the Show Tree's Library, its ▣ Open)
   opens in the Workbench docked in the Show Tree -- Build's, lent. */
void XTouchBuild_Test::aCollectionOpenedInTheShowTreeIsOnTheStrips()
{
    QVERIFY2(m_app->workspaceView() == App::ConsoleView, "not the qlcconsole view");
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(tree != nullptr);
    QVERIFY(ProgrammingManager::openFunction(m_collection));
    settle(50);
    Workbench *bench = tree->dockedWorkbench();
    QVERIFY2(bench != nullptr, "the collection did not open in the Show Tree's Workbench");
    QCOMPARE(bench->loadedFunction(), m_collection);
    // The Workbench on screen is the one Build mode reads.
    QVERIFY(bench == ProgrammingManager::instance()->workbench());
    BoardTransport *bt = m_app->doc()->controlMap()->transport();

    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    const QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Red") && names.at(1) == QLatin1String("Blue"),
             qPrintable(QStringLiteral("strips: [%1]; chip: %2; footer: %3")
                           .arg(names.join(QStringLiteral("|")), bt->chipText(kUniverse), footer())));
    QVERIFY(key(kSel1 + 1));
    settle(50);
    QCOMPARE(bench->boardSelectedLayer(), 1);
    QCOMPARE(m_xt->lamp(quint32(128 + kSel1 + 1)), 1);
    // SHIFT + F1: a new scene, on strip 3; UNDO: gone, from the strips too.
    QVERIFY(m_xt->noteOn(1, kShift, 127));
    QVERIFY(key(kF1));
    QVERIFY(m_xt->noteOn(1, kShift, 0));
    settle(50);
    QVERIFY2(bench->stack()->layers().size() == 3, qPrintable(footer()));
    QVERIFY(!stripLine(0).at(2).isEmpty());
    QVERIFY(key(kUndo));
    settle(50);
    QCOMPARE(bench->stack()->layers().size(), 2);
    QVERIFY2(stripLine(0).at(2).isEmpty(), qPrintable(stripLine(0).join(QStringLiteral("|"))));
    QVERIFY(tree->closeWorkbench());
    settle(50);
}

void XTouchBuild_Test::aCueOpenedFromTheShowTreeIsOnTheStrips()
{
    ShowTreeView *tree = m_app->findChild<ShowTreeView *>();
    QVERIFY(tree != nullptr);
    m_app->m_tab->setCurrentWidget(tree);
    settle(50);
    QVERIFY(tree->openInWorkbench(m_cue));
    settle(50);
    Workbench *bench = tree->dockedWorkbench();
    QVERIFY(bench != nullptr);
    QVERIFY(qobject_cast<TreeCueStack *>(bench->stack()) != nullptr);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();

    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    // The strips are the cue's own layers.
    const QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Front") && names.at(1) == QLatin1String("Back"),
             qPrintable(QStringLiteral("strips: [%1]; chip: %2; footer: %3")
                           .arg(names.join(QStringLiteral("|")), bt->chipText(kUniverse), footer())));
    QCOMPARE(bt->stripLayer(kUniverse, 0), m_front);

    // Fader 1 rides the first layer: picked up at its level (full), then down.
    LayerRides *rides = m_app->doc()->controlMap()->layerRides();
    QVERIFY(m_xt->set(kFader1, 127));
    QVERIFY(m_xt->set(kFader1, 32));
    settle();
    QVERIFY2(rides->isRiding(m_front), qPrintable(footer()));
    // CANCEL lets it go.
    QVERIFY(key(kCancel));
    settle();
    QVERIFY(!rides->hasRides());
    QVERIFY(tree->closeWorkbench());
    settle(50);
}

/* NX9 (evoms, 6711): right-click a cue in the Show Tree, Open in Workbench:
   the cue opens in the Workbench docked there -- from nothing docked, and
   with a collection docked (NX7 / NX8 just before). */
void XTouchBuild_Test::openInWorkbenchFromTheTreesMenuOpensTheCue()
{
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(tree != nullptr);
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    auto openFromMenu = [this, tree]() -> QString {
        QTreeWidgetItem *item = tree->findItem(m_cue, ShowTree::invalidId());
        if (item == nullptr)
            return QStringLiteral("no tree item for the cue");
        QMenu menu;
        tree->fillTreeMenu(&menu, item);
        QAction *open = nullptr;
        for (QAction *a : menu.findChildren<QAction *>())
            if (a->text() == QLatin1String("Open in Workbench") && a->isEnabled())
                open = a;
        if (open == nullptr)
            return QStringLiteral("no Open in Workbench on the cue's menu");
        open->trigger();
        settle(100);
        Workbench *bench = tree->dockedWorkbench();
        TreeCueStack *cs = bench != nullptr ? qobject_cast<TreeCueStack *>(bench->stack()) : nullptr;
        if (cs == nullptr || cs->cueId() != m_cue)
            return QStringLiteral("the cue is not open in the docked Workbench (%1)")
                .arg(bench == nullptr ? QStringLiteral("nothing docked") : bench->stack() == nullptr
                     ? QStringLiteral("empty") : bench->stack()->title());
        if (!bench->isVisible() || bench->width() < 50)
            return QStringLiteral("the Workbench is docked but not seen (visible %1, %2 px wide)")
                .arg(bench->isVisible()).arg(bench->width());
        return QString();
    };
    // Nothing docked.
    QString why = openFromMenu();
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QVERIFY(tree->closeWorkbench());
    settle(50);
    // The collection docked first, as NX8 left it.
    QVERIFY(ProgrammingManager::openFunction(m_collection));
    settle(100);
    QVERIFY(tree->dockedWorkbench() != nullptr);
    why = openFromMenu();
    QVERIFY2(why.isEmpty(), qPrintable(why));
    // Build mode: the cue's layers.
    QVERIFY(key(kAudioInst));
    settle(50);
    const QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Front") && names.at(1) == QLatin1String("Back"),
             qPrintable(names.join(QStringLiteral("|"))));
    QVERIFY(tree->closeWorkbench());
    settle(50);
}

/* NX7 then NX9 as the bench did them, through the tree's own right-click
   (its menu open, the item picked): the collection opened from the layer
   that plays it (Open “…”), then the cue: Open in Workbench. */
void XTouchBuild_Test::theCueOpensFromItsMenuAfterItsLayersCollection()
{
    ShowTreeView *tree = ShowTreeView::instance();
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    tree->closeWorkbench();
    settle(50);
    auto rightClick = [this, tree](QTreeWidgetItem *item, const QString &pick) -> QString {
        tree->m_tree->scrollToItem(item);
        settle(20);
        const QPoint pos = tree->m_tree->visualItemRect(item).center();
        QString seen;
        bool picked = false;
        QTimer::singleShot(300, this, [&]() {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr)
            {
                seen = QStringLiteral("no menu open");
                return;
            }
            QStringList texts;
            QAction *want = nullptr;
            for (QAction *a : menu->actions())
            {
                texts << QStringLiteral("%1[%2]%3").arg(a->text(), a->objectName(), a->isEnabled() ? "" : "(off)");
                if (want == nullptr && a->isEnabled() && (a->text() == pick || a->objectName() == pick))
                    want = a;
            }
            seen = texts.join(QStringLiteral(" | "));
            if (want != nullptr)
            {
                menu->setActiveAction(want);
                QTest::keyClick(menu, Qt::Key_Return);
                picked = true;
            }
            else
                menu->close();
        });
        tree->slotTreeContextMenu(pos);
        settle(200);
        return picked ? QString() : QStringLiteral("not picked: %1").arg(seen);
    };
    auto state = [this, tree]() {
        Workbench *b = tree->dockedWorkbench();
        QTreeWidgetItem *cur = tree->m_tree->currentItem();
        return QStringLiteral("docked %1; stack \"%2\"; loaded %3; visible %4 w %5; hint \"%6\"; current \"%7\"")
            .arg(b != nullptr)
            .arg(b != nullptr && b->stack() != nullptr ? b->stack()->title() : QString())
            .arg(b != nullptr ? int(b->loadedFunction()) : -1)
            .arg(b != nullptr && b->isVisible()).arg(b != nullptr ? b->width() : -1)
            .arg(tree->m_hint->text(), cur != nullptr ? cur->text(0) : QString());
    };
    QTreeWidgetItem *layer = tree->findItem(m_opaqueLayer, m_playsCollection);
    QVERIFY(layer != nullptr);
    QString why = rightClick(layer, QStringLiteral("ctxOpenFunction"));
    QVERIFY2(why.isEmpty(), qPrintable(why));
    Workbench *bench = tree->dockedWorkbench();
    QVERIFY2(bench != nullptr && bench->loadedFunction() == m_collection, qPrintable(state()));
    QVERIFY(key(kAudioInst));
    settle(50);

    QTreeWidgetItem *cue = tree->findItem(m_playsCollection, ShowTree::invalidId());
    QVERIFY(cue != nullptr);
    why = rightClick(cue, QStringLiteral("Open in Workbench"));
    QVERIFY2(why.isEmpty(), qPrintable(why));
    bench = tree->dockedWorkbench();
    TreeCueStack *cs = bench != nullptr ? qobject_cast<TreeCueStack *>(bench->stack()) : nullptr;
    QVERIFY2(cs != nullptr && cs->cueId() == m_playsCollection && bench->isVisible(), qPrintable(state()));
    const QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(1) == QLatin1String("Wash"),
             qPrintable(QStringLiteral("strips [%1]; %2").arg(names.join(QStringLiteral("|")), state())));
    QVERIFY(tree->closeWorkbench());
    settle(50);
}

/* The strips in the order the tree lists a cue's layers (evoms 6711: "not
   in the same order as the layers under a scene"): its own, then what is
   carried in -- in Build mode (the cue in the Workbench) and Show Tree mode. */
void XTouchBuild_Test::theStripsGoInTheTreesOrder()
{
    ShowTreeView *tree = ShowTreeView::instance();
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    QTreeWidgetItem *item = tree->findItem(m_tracked, ShowTree::invalidId());
    QVERIFY(item != nullptr);
    QStringList shown;
    for (int i = 0; i < item->childCount(); ++i)
        shown << item->child(i)->text(0);
    QCOMPARE(shown, (QStringList{ QStringLiteral("Front"), QStringLiteral("⤳ Back") }));
    BoardTransport *bt = m_app->doc()->controlMap()->transport();

    // Build: T2 in the Workbench; its rows, and the strips, as the tree.
    QVERIFY(tree->openInWorkbench(m_tracked));
    settle(100);
    QVERIFY(key(kAudioInst));
    settle(50);
    QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Front") && names.at(1) == QLatin1String("Back"),
             qPrintable(QStringLiteral("Build: [%1]").arg(names.join(QStringLiteral("|")))));
    QCOMPARE(bt->stripLayer(kUniverse, 0), m_trackedFront);
    QVERIFY(tree->closeWorkbench());
    settle(50);

    // Show Tree mode: T2 the edited cue.
    m_app->doc()->showTree()->markEdited(m_tracked);
    QVERIFY(key(kAudioTracks));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::ShowTree);
    names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Front") && names.at(1) == QLatin1String("Back"),
             qPrintable(QStringLiteral("Show Tree: [%1]").arg(names.join(QStringLiteral("|")))));
    QCOMPARE(bt->stripLayer(kUniverse, 0), m_trackedFront);
}

/* A collection opened in the Show Tree's Workbench, the tab left and come
   back to: the Workbench has it again, and Build mode's strips name its
   scenes (it came back empty: only a cue was reopened, never a function,
   and the strips went blank). */
void XTouchBuild_Test::aCollectionComesBackWithTheShowTreeTab()
{
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(tree != nullptr);
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    QVERIFY(ProgrammingManager::openFunction(m_collection));
    settle(100);
    QVERIFY(tree->dockedWorkbench() != nullptr);
    QCOMPARE(tree->dockedWorkbench()->loadedFunction(), m_collection);

    // Another tab, then the Show Tree again.
    QWidget *run = m_app->findChild<QWidget *>(QStringLiteral("runTab"));
    QVERIFY(run != nullptr && m_app->m_tab->indexOf(run) >= 0);
    m_app->m_tab->setCurrentWidget(run);
    settle(100);
    QVERIFY(!tree->isVisible());
    m_app->m_tab->setCurrentWidget(tree);
    settle(100);
    Workbench *bench = tree->dockedWorkbench();
    QVERIFY2(bench != nullptr, "the Workbench did not come back docked");
    QCOMPARE(bench->loadedFunction(), m_collection);

    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    const QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && names.at(0) == QLatin1String("Red") && names.at(1) == QLatin1String("Blue"),
             qPrintable(QStringLiteral("strips: [%1]; chip: %2").arg(names.join(QStringLiteral("|")),
                                                                     bt->chipText(kUniverse))));
    QVERIFY(tree->closeWorkbench());
    settle(50);
}

/* The bench's own case (NX7, NX8 on evoms): Build mode with nothing in the
   Workbench. The strips are blank and nothing can be done -- said on the
   footer and in the Board Log, the bench's record (it had no line for a
   SEL, a SHIFT + F1 or A.INST again). */
void XTouchBuild_Test::nothingInTheWorkbenchIsSaidInTheBoardLog()
{
    Workbench *bench = ProgrammingManager::instance()->workbench();
    bench->clear();
    settle(50);
    QVERIFY(bench->stack() == nullptr);
    BoardTransport *bt = m_app->doc()->controlMap()->transport();
    auto logged = [this]() { return m_app->doc()->surfaceSetup()->boardLog()->text(kUniverse); };
    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    QCOMPARE(bt->chipText(kUniverse), QStringLiteral("X-Touch: Build · nothing in the Workbench"));
    // A.INST again: the chip, in the footer and the log.
    QVERIFY(key(kAudioInst));
    settle();
    QVERIFY2(footer().contains(QStringLiteral("nothing in the Workbench")), qPrintable(footer()));
    QVERIFY2(logged().contains(QStringLiteral("again: X-Touch: Build · nothing in the Workbench")),
             qPrintable(logged().right(600)));
    // SEL 2: no layer.
    QVERIFY(key(kSel1 + 1));
    settle();
    QVERIFY2(footer().contains(QStringLiteral("load something in the Workbench")), qPrintable(footer()));
    QVERIFY2(logged().contains(QStringLiteral("SEL 2: no layer")), qPrintable(logged().right(600)));
    // SHIFT + F1: refused, why.
    QVERIFY(m_xt->noteOn(1, kShift, 127));
    QVERIFY(key(kF1));
    QVERIFY(m_xt->noteOn(1, kShift, 0));
    settle();
    QVERIFY2(logged().contains(QStringLiteral("+ Scene refused: nothing is loaded in the Workbench")),
             qPrintable(logged().right(600)));
}

/* The bench's own show, where the host has it (XTOUCHBUILD_SHOW, through
   GATE_ENV): CoupDeGras opened from a copy, its collection 0.0.4-SHOUT
   (three scenes) opened as NX7 did, then cue 0.0.4 opened in the
   Workbench (NX9). Its X-Touch INT is patched on universe 4 by the show. */
void XTouchBuild_Test::theBenchShowIsOnTheStrips()
{
    const QString show = qEnvironmentVariable("XTOUCHBUILD_SHOW");
    if (show.isEmpty() || !QFileInfo::exists(show))
        QSKIP("no XTOUCHBUILD_SHOW here");
    QTemporaryDir fresh;
    const QString copy = QDir(fresh.path()).filePath(QFileInfo(show).fileName());
    QVERIFY(QFile::copy(show, copy));
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
    m_app->clearDocument();
    settle(100);
    QCOMPARE(m_app->loadXML(copy), QFile::NoError);
    settle(1500);
    Doc *doc = m_app->doc();
    BoardTransport *bt = doc->controlMap()->transport();
    QVERIFY2(bt->isBoard(kUniverse), "the show's X-Touch is not a board here");
    bt->setMode(kUniverse, BoardTransport::Cues);
    settle();
    quint32 shout = Function::invalidId();
    for (Function *f : doc->functions())
        if (f->name() == QLatin1String("0.0.4-SHOUT") && f->type() == Function::CollectionType)
            shout = f->id();
    QVERIFY(shout != Function::invalidId());
    ShowTreeView *tree = ShowTreeView::instance();
    QVERIFY(ProgrammingManager::openFunction(shout));
    settle(100);
    Workbench *bench = tree->dockedWorkbench();
    QVERIFY2(bench != nullptr && bench->loadedFunction() == shout, "0.0.4-SHOUT is not open in the Workbench");
    const int n = int(bench->stack()->layers().size());
    QVERIFY(n >= 2);
    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    QStringList names = stripLine(0);
    QVERIFY2(names.size() == 8 && !names.at(0).isEmpty() && !names.at(n - 1).isEmpty(),
             qPrintable(QStringLiteral("strips: [%1]; chip: %2; footer: %3")
                           .arg(names.join(QStringLiteral("|")), bt->chipText(kUniverse), footer())));
    QVERIFY(tree->closeWorkbench());
    settle(50);

    // NX9: cue 0.0.4 opened in the Workbench, A.INST: its own layers.
    QVERIFY(key(kAudioTracks));
    settle(50);
    quint32 cue = ShowTree::invalidId();
    for (const ShowTree::Production &p : doc->showTree()->productions())
        for (const ShowTree::CueList &l : p.lists)
            for (const ShowTree::Cue &c : l.cues)
                if (c.number == QLatin1String("0.0.4") && cue == ShowTree::invalidId())
                    cue = c.id;
    QVERIFY(cue != ShowTree::invalidId());
    QVERIFY(tree->openInWorkbench(cue));
    settle(100);
    bench = tree->dockedWorkbench();
    QVERIFY(bench != nullptr);
    const int layers = int(bench->stack()->layers().size());
    QVERIFY(key(kAudioInst));
    settle(50);
    QCOMPARE(bt->mode(kUniverse), BoardTransport::Build);
    names = stripLine(0);
    QVERIFY2(layers == 0 || (names.size() == 8 && !names.at(0).isEmpty()),
             qPrintable(QStringLiteral("%1 layer(s); strips: [%2]; chip: %3")
                           .arg(layers).arg(names.join(QStringLiteral("|")), bt->chipText(kUniverse))));
    QVERIFY(tree->closeWorkbench());
    settle(50);
}

int main(int argc, char **argv)
{
    // A home of its own: nothing touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    XTouchBuild_Test test;
    return QTest::qExec(&test, argc, argv);
}
