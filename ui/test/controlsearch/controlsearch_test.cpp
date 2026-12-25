/*
  Q Light Controller Plus - Unit test
  controlsearch_test.cpp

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

#include <QScrollArea>
#include <QSettings>
#include <QSignalSpy>
#include <QToolButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTabBar>
#include <QShortcut>
#include <QToolBar>
#include <QLabel>
#include <QDir>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "virtualconsole.h"
#include "vcbutton.h"
#include "vcslider.h"
#include "vcframe.h"
#undef protected
#undef private

#include "controlsearch_test.h"
#include "controlsurfaceswindow.h"
#include "controlsurfaceboards.h"
#include "controlsurfacespanel.h"
#include "controlmappanel.h"
#include "inputoutputmap.h"
#include "simmididevice.h"
#include "boardtransport.h"
#include "surfacelayout.h"
#include "controlsearch.h"
#include "ioplugincache.h"
#include "fixturegroup.h"
#include "iopluginstub.h"
#include "jumpsearch.h"
#include "surfacemap.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "collection.h"
#include "qlcfile.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

namespace
{
const quint32 kXTouch = 3;                  // the board's universe, zero-based
// F1 is Sub GO and F4 Blind on this computer (its console keys); READ and WRITE are free.
const quint32 kF1 = 182, kF4 = 185, kRead = 202, kWrite = 203, kLatch = 206, kTouch = 205, kUndo = 209;

void settle()
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}

QStringList names(const QList<ControlSearch::WidgetMatch> &found)
{
    QStringList out;
    for (const ControlSearch::WidgetMatch &m : found)
        out << m.name;
    return out;
}

QString said(const QList<ControlSearch::BoardMatch> &found)
{
    QStringList out;
    for (const ControlSearch::BoardMatch &m : found)
        out << QStringLiteral("%1 = %2 [%3]").arg(m.name, m.what, m.needs);
    return out.join(QLatin1Char('\n'));
}
}

void ControlSearch_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void ControlSearch_Test::showConsole()
{
    QTabWidget *tabs = m_app->m_tab;
    for (int i = 0; i < tabs->count(); ++i)
        if (tabs->tabBar()->tabData(i).toString() == QStringLiteral("Virtual Console"))
            tabs->setCurrentIndex(i);
    settle();
}

Scene *ControlSearch_Test::scene(const QString &name, quint32 channel)
{
    Scene *s = new Scene(m_doc);
    s->setName(name);
    s->setValue(m_curtain->id(), channel, 200);
    m_doc->addFunction(s);
    return s;
}

VCButton *ControlSearch_Test::button(VCFrame *parent, const QString &caption, quint32 function, int page)
{
    VirtualConsole *vc = VirtualConsole::instance();
    VCButton *b = new VCButton(parent, m_doc);
    vc->setupWidget(b, parent);
    b->setCaption(caption);
    b->setFunction(function);
    b->setPage(page);
    if (parent->multipageMode())
        parent->addWidgetToPageMap(b);
    b->resize(QSize(90, 60));
    return b;
}

void ControlSearch_Test::init()
{
    QSettings().clear();
    m_app = new App;
    m_app->init();
    App::setPreshowOfferEnabled(false);
    m_app->setWorkspaceView(App::EverythingView, false);
    m_doc = m_app->doc();
    m_app->resize(1400, 900);

    /* U3.041 to U3.046: "Main Curtain", six channels; "Wash" at U3.100. */
    m_curtain = new Fixture(m_doc);
    m_curtain->setName(QStringLiteral("Main Curtain"));
    m_curtain->setChannels(6);
    m_curtain->setUniverse(2);
    m_curtain->setAddress(40);
    QVERIFY(m_doc->addFixture(m_curtain));

    VirtualConsole *vc = VirtualConsole::instance();
    VCFrame *top = vc->contents();
    Scene *warm = scene(QStringLiteral("Amber wash"), 0);
    m_warm = button(top, QStringLiteral("Warm"), warm->id());
    m_warm->move(QPoint(10, 10));
    m_warm->setKeySequence(QKeySequence(QStringLiteral("W")));

    m_pages = new VCFrame(top, m_doc, true);
    vc->setupWidget(m_pages, top);
    m_pages->setCaption(QStringLiteral("Rig"));
    m_pages->resize(QSize(500, 400));
    m_pages->move(QPoint(200, 60));
    m_pages->setMultipageMode(true);
    m_pages->setTotalPagesNumber(2);
    m_folded = new VCFrame(m_pages, m_doc, true);
    vc->setupWidget(m_folded, m_pages);
    m_folded->setCaption(QStringLiteral("Drapes"));
    m_folded->resize(QSize(300, 200));
    m_folded->move(QPoint(20, 60));
    m_folded->setPage(1);
    m_pages->addWidgetToPageMap(m_folded);
    /* The button plays a collection that holds the scene: found through it. */
    Scene *open = scene(QStringLiteral("Traveler open"), 4);
    Collection *both = new Collection(m_doc);
    both->setName(QStringLiteral("Act one look"));
    both->addFunction(open->id());
    m_doc->addFunction(both);
    m_out = button(m_folded, QStringLiteral("Out"), both->id());
    m_out->move(QPoint(20, 60));
    m_pages->slotSetPage(0);
    m_folded->m_collapseButton->setChecked(true);

    m_app->show();
    showConsole();
    settle();
    m_doc->resetModified();
}

void ControlSearch_Test::cleanup()
{
    if (m_stub != nullptr)
    {
        m_stub->m_lineNames.clear();
        m_stub->m_linesAreHardware = false;
        m_stub->m_networkDmx = true;
        m_stub->m_hasFeedback = false;
    }
    if (m_doc != nullptr)
        m_doc->resetModified();
    delete m_app;
    m_app = nullptr;
    m_doc = nullptr;
    m_stub = nullptr;
}

void ControlSearch_Test::anAddressIsReadAsTheAppWritesIt()
{
    quint32 u = 99, c = 99;
    for (const char *text : { "3.45", "3/45", "U3.045", "u3 45", "U3 ch 45", "universe 3 channel 45", " 3.045 " })
    {
        u = c = 99;
        QVERIFY2(ControlSearch::parseAddress(QLatin1String(text), &u, &c), text);
        QCOMPARE(u, 2u);
        QCOMPARE(c, 44u);
    }
    // Names and numbers that are no address: searched for as words.
    for (const char *text : { "3 45", "45", "3.0", "0.45", "3.513", "Q3.45a", "", "U3" })
        QVERIFY2(!ControlSearch::parseAddress(QLatin1String(text), &u, &c), text);
}

void ControlSearch_Test::aWidgetIsFoundByWhatItIsAndDoes()
{
    VirtualConsole *vc = VirtualConsole::instance();
    auto find = [&](const char *text) { return ControlSearch(m_doc, QString::fromUtf8(text)).widgets(vc); };

    QCOMPARE(names(find("warm")).value(0), QStringLiteral("Warm"));             // its caption
    const QList<ControlSearch::WidgetMatch> amber = find("amber");              // its scene
    QCOMPARE(names(amber), QStringList(QStringLiteral("Warm")));
    QVERIFY2(amber.first().what.contains(QStringLiteral("Amber wash")), qPrintable(amber.first().what));
    QCOMPARE(names(find("w")).value(0), QStringLiteral("Warm"));
    // In its collection; where it is, the frames round it and the page.
    const QList<ControlSearch::WidgetMatch> open = find("traveler open");
    QCOMPARE(names(open), QStringList(QStringLiteral("Out")));
    QVERIFY2(open.first().where.contains(QStringLiteral("Rig")) && open.first().where.contains(QStringLiteral("Drapes"))
                 && open.first().where.contains(QLatin1Char('2')), qPrintable(open.first().where));
    // A key no name has: only the widget it is on.
    m_warm->setKeySequence(QKeySequence(QStringLiteral("F7")));
    QCOMPARE(names(find("f7")), QStringList(QStringLiteral("Warm")));
    QVERIFY(find("nothing like it").isEmpty());
    QVERIFY(find("   ").isEmpty());
}

void ControlSearch_Test::aWidgetIsFoundByTheFixtureOrAddressItMoves()
{
    VirtualConsole *vc = VirtualConsole::instance();
    // By the fixture's name: both, for both move it.
    const QList<ControlSearch::WidgetMatch> curtain = ControlSearch(m_doc, QStringLiteral("curtain")).widgets(vc);
    QStringList both = names(curtain);
    both.sort();
    QCOMPARE(both, QStringList({ QStringLiteral("Out"), QStringLiteral("Warm") }));
    QVERIFY2(curtain.first().what.contains(QStringLiteral("Moves Main Curtain")), qPrintable(curtain.first().what));
    // By the address: only what writes that channel (U3.045 is its fifth), through the collection.
    const QList<ControlSearch::WidgetMatch> at = ControlSearch(m_doc, QStringLiteral("3.45")).widgets(vc);
    QCOMPARE(names(at), QStringList(QStringLiteral("Out")));
    QVERIFY2(at.first().what.contains(QStringLiteral("U3.045")), qPrintable(at.first().what));
    const QList<ControlSearch::WidgetMatch> first = ControlSearch(m_doc, QStringLiteral("u3 41")).widgets(vc);
    QVERIFY2(names(first) == QStringList(QStringLiteral("Warm")),
             qPrintable(first.isEmpty() ? QString() : first.last().name + QStringLiteral(": ") + first.last().what));
    QVERIFY(ControlSearch(m_doc, QStringLiteral("3.46")).widgets(vc).isEmpty());
    QVERIFY(ControlSearch(m_doc, QStringLiteral("2.45")).widgets(vc).isEmpty());

    // A slider set on that very channel comes before the button that plays it.
    VCSlider *slider = new VCSlider(vc->contents(), m_doc);
    vc->setupWidget(slider, vc->contents());
    slider->setCaption(QStringLiteral("Drape height"));
    slider->setSliderMode(VCSlider::Level);
    slider->addLevelChannel(m_curtain->id(), 4);
    QCOMPARE(names(ControlSearch(m_doc, QStringLiteral("3.45")).widgets(vc)),
             QStringList({ QStringLiteral("Drape height"), QStringLiteral("Out") }));
}

void ControlSearch_Test::pickingOneOpensItsFrameAndPage()
{
    VirtualConsole *vc = VirtualConsole::instance();
    JumpSearch *box = vc->searchBox();
    QVERIFY(box != nullptr && box->isVisible());
    QCOMPARE(m_pages->currentPage(), 0);
    QVERIFY(m_folded->isCollapsed());
    QVERIFY(!m_out->isVisible());

    box->setFocus();
    QTest::keyClicks(box, QStringLiteral("traveler"));
    QTRY_VERIFY(box->isListOpen());
    QCOMPARE(box->rows().size(), 1);
    // Looking turns no page.
    QCOMPARE(m_pages->currentPage(), 0);
    QVERIFY(m_folded->isCollapsed());

    QTest::keyClick(box, Qt::Key_Return);
    settle();
    QCOMPARE(m_pages->currentPage(), 1);
    QVERIFY(!m_folded->isCollapsed());
    QVERIFY(m_out->isVisible());
    QVERIFY(!box->isListOpen());
    QWidget *ring = vc->contents()->findChild<QWidget *>(QStringLiteral("vcFoundRing"));
    QVERIFY2(ring != nullptr && ring->isVisible(), "nothing marks the widget found");
    QVERIFY(ring->geometry().contains(QRect(m_out->mapTo(vc->contents(), QPoint(0, 0)), m_out->size())));
    QVERIFY(ring->testAttribute(Qt::WA_TransparentForMouseEvents));
    QVERIFY(vc->selectedWidgets().contains(m_out));
    // It looked: the show is as saved, and the button is as it was.
    QVERIFY(!m_doc->isModified());
    QCOMPARE(m_out->state(), VCButton::Inactive);
    // The ring goes by itself.
    QTRY_VERIFY_WITH_TIMEOUT(vc->contents()->findChild<QWidget *>(QStringLiteral("vcFoundRing")) == nullptr, 6000);

    // A widget gone since the list was made: nothing happens.
    QVERIFY(!vc->goToWidget(0xFFFFFF));
}

void ControlSearch_Test::typingPressesAndChangesNothing()
{
    VirtualConsole *vc = VirtualConsole::instance();
    JumpSearch *box = vc->searchBox();
    m_out->setKeySequence(QKeySequence(Qt::Key_Return));
    VCButton *space = button(vc->contents(), QStringLiteral("Bump"), m_out->function());
    space->setKeySequence(QKeySequence(Qt::Key_Space));
    m_doc->resetModified();
    m_doc->setMode(Doc::Operate);
    settle();
    // By name: the console's class is not exported from its DLL (dllsignals_test).
    QSignalSpy fired(vc, SIGNAL(keyPressed(QKeySequence)));
    QVERIFY(fired.isValid());

    // The control: with the console focused, W is the button's.
    vc->contents()->setFocus();
    QTest::keyClick(vc->contents(), Qt::Key_W);
    QCOMPARE(fired.count(), 1);
    QTRY_VERIFY(m_doc->function(m_warm->function())->isRunning());
    QTest::keyClick(vc->contents(), Qt::Key_W);
    QTRY_VERIFY(!m_doc->function(m_warm->function())->isRunning());
    fired.clear();

    box->setFocus();
    QVERIFY(box->hasFocus());
    QTest::keyClicks(box, QStringLiteral("w arm"));
    QCOMPARE(box->text(), QStringLiteral("w arm"));
    QTest::keyClick(box, Qt::Key_Return);
    box->setFocus();
    QTest::keyClick(box, Qt::Key_Down);
    QTest::keyClick(box, Qt::Key_Escape);
    settle();
    QVERIFY(box->text().isEmpty());
    QCOMPARE(fired.count(), 0);
    for (Function *f : m_doc->functions())
        QVERIFY2(!f->isRunning(), qPrintable(f->name()));

    // A key held on the console before the box took the focus: its release still gets there.
    QSignalSpy released(vc, SIGNAL(keyReleased(QKeySequence)));
    QVERIFY(released.isValid());
    vc->contents()->setFocus();
    QTest::keyPress(vc->contents(), Qt::Key_W);
    box->setFocus();
    QTest::keyRelease(box, Qt::Key_W);
    QCOMPARE(released.count(), 1);
    m_doc->setMode(Doc::Design);
}

void ControlSearch_Test::theSearchStaysInOperate()
{
    VirtualConsole *vc = VirtualConsole::instance();
    auto tools = [vc]() {
        int n = 0;
        for (QAction *a : vc->m_toolbar->actions())
            n += a != vc->m_searchAction ? 1 : 0;
        return n;
    };
    const QList<QAction *> before = vc->m_toolbar->actions();
    QVERIFY(tools() > 0);
    vc->clearWidgetSelection();
    m_doc->setMode(Doc::Operate);
    showConsole();
    settle();
    QVERIFY(vc->searchBox()->isVisible());
    QCOMPARE(tools(), 0);

    // ⌘F goes to it from the console.
    vc->contents()->setFocus();
    QTest::keyClick(vc->contents(), Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(vc->searchBox()->hasFocus());
    // A jump in Operate selects nothing (there is nothing to edit).
    QVERIFY(vc->goToWidget(m_out->id()));
    QVERIFY(m_out->isVisible());
    QVERIFY(vc->selectedWidgets().isEmpty());

    m_doc->setMode(Doc::Design);
    settle();
    QCOMPARE(vc->m_toolbar->actions(), before);
}

bool ControlSearch_Test::plugXTouch()
{
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    for (QLCIOPlugin *p : m_doc->ioPluginCache()->plugins())
        if (IOPluginStub *stub = dynamic_cast<IOPluginStub *>(p))   // its metaobject is not exported on Windows
            m_stub = stub;
    if (m_stub == nullptr)
        return false;
    m_stub->m_lineNames.clear();
    m_stub->m_hasFeedback = true;
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("X-Touch INT"), kXTouch, QStringLiteral("Behringer X-Touch"),
                        QStringLiteral(QLC_TEST_RESOURCE_ROOT "inputprofiles/Behringer-X-Touch.qxi"));
    const bool ok = board.plug();
    settle();
    return ok && m_doc->controlMap()->transport()->isBoard(kXTouch);
}

void ControlSearch_Test::aBoardJobIsFoundWithWhatItNeeds()
{
    QVERIFY(plugXTouch());
    // The show's own trigger on F1, which is this computer's Sub GO: kept, and does nothing here.
    m_doc->controlMap()->setBinding({ kXTouch, kF1, ControlMap::function(m_warm->function()), ControlMap::Toggle });
    QString why;
    QVERIFY2(m_doc->deskRecord()->assignRole(DeskRecord::HazardHold, kXTouch, kTouch, &why), qPrintable(why));
    settle();
    SurfaceMaps maps(m_doc);
    settle();
    const QList<SurfaceMapView *> views = maps.views();
    QCOMPARE(views.size(), 1);
    auto find = [&](const char *text) { return ControlSearch(m_doc, QString::fromUtf8(text)).controls(views); };

    QList<ControlSearch::BoardMatch> found = find("blind");
    QVERIFY2(!found.isEmpty(), "Blind is on F4 and is not found");
    QVERIFY2(found.first().channel == kF4 && found.first().drawn && found.first().name == QStringLiteral("F4"),
             qPrintable(said(found)));
    // Nothing to press first.
    QVERIFY2(!found.first().needs.contains(QStringLiteral("press")), qPrintable(said(found)));

    // F1 is Sub GO in every mode: Build takes it only with SHIFT held.
    found = find("sub go");
    QVERIFY2(!found.isEmpty() && found.first().channel == kF1 && found.first().needs.isEmpty(), qPrintable(said(found)));

    found = find("hazard hold");
    QVERIFY(!found.isEmpty());
    QVERIFY2(found.first().channel == kTouch && found.first().kind == ControlOwners::Desk, qPrintable(said(found)));

    found = find("amber");
    QVERIFY2(found.size() == 1 && found.first().channel == kF1
                 && found.first().needs.contains(QStringLiteral("not on this computer: the key is Sub GO here")),
             qPrintable(said(found)));

    // The desk's STOP on this board is behind its Shift: said so.
    found = find("stop");
    const auto stop = std::find_if(found.cbegin(), found.cend(), [](const ControlSearch::BoardMatch &m) {
        return m.kind == ControlOwners::Desk && m.role == DeskRecord::Stop;
    });
    QVERIFY2(stop != found.cend(), qPrintable(said(found)));
    // In every mode, and before the Timeline's own stop on that key.
    QCOMPARE(stop->needs, QStringLiteral("hold SHIFT"));
    QVERIFY2(stop == found.cbegin(), qPrintable(said(found)));

    // A job of another mode names the mode and the key that brings it.
    found = find("undo");
    const auto undo = std::find_if(found.cbegin(), found.cend(),
                                   [](const ControlSearch::BoardMatch &m) { return m.channel == kUndo && !m.needs.isEmpty(); });
    QVERIFY2(undo != found.cend(), qPrintable(said(found)));
    QVERIFY2(undo->needs.contains(QStringLiteral("Show Tree mode: press AUDIO TRACK first")), qPrintable(undo->needs));
    QVERIFY(m_doc->controlMap()->transport()->setMode(kXTouch, BoardTransport::ShowTree));
    settle();
    // In the mode itself there is nothing to press first; STOP is as it was.
    found = find("undo");
    QVERIFY2(!found.isEmpty() && found.first().needs == QStringLiteral("Show Tree mode, on now"), qPrintable(said(found)));
    found = find("stop");
    QVERIFY2(!found.isEmpty() && found.first().needs == QStringLiteral("hold SHIFT"), qPrintable(said(found)));
    // By the key's own name, and one that has no job.
    found = find("latch");
    QVERIFY2(!found.isEmpty() && found.first().channel == kLatch, qPrintable(said(found)));
}

void ControlSearch_Test::aBoardJobIsFoundByWhatItMoves()
{
    QVERIFY(plugXTouch());
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ kXTouch, kRead, ControlMap::function(m_out->function()), ControlMap::Toggle });
    // A computer key has no drawing: found all the same.
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_K), ControlMap::function(m_warm->function()),
                     ControlMap::Toggle });
    // The console's own widgets hear the board too.
    m_warm->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(kXTouch, kWrite)));
    settle();
    SurfaceMaps maps(m_doc);
    settle();
    const QList<ControlSearch::BoardMatch> at = ControlSearch(m_doc, QStringLiteral("3.45")).controls(maps.views());
    QVERIFY2(at.size() == 1 && at.first().channel == kRead, qPrintable(said(at)));
    QVERIFY2(at.first().what.contains(QStringLiteral("U3.045")), qPrintable(said(at)));

    const QList<ControlSearch::BoardMatch> curtain = ControlSearch(m_doc, QStringLiteral("curtain")).controls(maps.views());
    QSet<quint32> on;
    bool key = false;
    for (const ControlSearch::BoardMatch &m : curtain)
    {
        if (m.universe == kXTouch)
            on.insert(m.channel);
        key = key || (m.universe == ControlMap::KeyboardUniverse && !m.drawn && m.where == QStringLiteral("Computer keyboard"));
    }
    QVERIFY2(on == QSet<quint32>({ kRead, kWrite }), qPrintable(said(curtain)));
    QVERIFY2(key, qPrintable(said(curtain)));
    // The Virtual Console's search finds the board control the button is on: WRITE.
    const QList<ControlSearch::WidgetMatch> write = ControlSearch(m_doc, QStringLiteral("WRITE")).widgets(VirtualConsole::instance());
    QCOMPARE(names(write), QStringList(QStringLiteral("Warm")));
}

void ControlSearch_Test::pickingAJobRingsItsKey()
{
    QVERIFY(plugXTouch());
    m_doc->resetModified();
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::JobsTab);
    QVERIFY(w != nullptr);
    settle();
    const int fed = int(m_stub->m_feedback.size());
    JumpSearch *box = w->searchBox();
    QVERIFY(box->isVisible());
    QVERIFY2(!box->hasFocus(), "the window opens in its search box");
    box->setFocus();
    box->searchFor(QStringLiteral("blind"));
    QVERIFY(box->isListOpen());
    QCOMPARE(w->currentTab(), ControlSurfacesWindow::OptionsTab);       // looking turns no tab
    QCOMPARE(box->rows().value(0).where, w->boards()->nameOf(kXTouch));  // as the list calls it
    QTest::keyClick(box, Qt::Key_Return);
    settle();
    QCOMPARE(w->currentTab(), ControlSurfacesWindow::BoardsTab);
    QCOMPARE(w->boards()->board(w->boards()->currentRow()).universe, kXTouch);
    QCOMPARE(w->boardTabs()->currentIndex(), 0);
    SurfaceMapView *view = w->panel()->surfaceMaps()->view(kXTouch);
    QVERIFY(view != nullptr && view->isVisible());
    QCOMPARE(view->selected(), qint64(kF4));
    QVERIFY2(w->foundLine()->text().contains(QStringLiteral("F4")) && w->foundLine()->text().contains(QStringLiteral("Blind")),
             qPrintable(w->foundLine()->text()));
    // Its key is in the part of the board on show.
    QScrollArea *scroll = w->findChild<QScrollArea *>(QStringLiteral("controlSurfacesBoardsScroll"));
    QVERIFY(scroll != nullptr);
    const QRect at(view->mapTo(scroll->viewport(), view->cellRect(kF4).topLeft()), view->cellRect(kF4).size());
    QVERIFY2(scroll->viewport()->rect().contains(at),
             qPrintable(QStringLiteral("%1,%2 of %3").arg(at.x()).arg(at.y()).arg(scroll->viewport()->height())));
    // Blind was not switched, nothing was played, the show is as saved.
    QVERIFY(!m_doc->isModified());
    QCOMPARE(int(m_stub->m_feedback.size()), fed);

    // Typing again clears what the last pick said.
    box->setFocus();
    QTest::keyClicks(box, QStringLiteral("x"));
    QVERIFY(w->foundLine()->text().isEmpty());
    w->close();
    settle();
}

/* A control on no drawing: the list that has it, on its row, whatever that
   list was filtered to. */
void ControlSearch_Test::aJobWithNoDrawingShowsItsRow()
{
    ControlMap *cm = m_doc->controlMap();
    const quint32 elsewhere = 1, note = 21;         // no board is patched there
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_J), ControlMap::function(m_out->function()),
                     ControlMap::Toggle });
    cm->setBinding({ ControlMap::KeyboardUniverse, quint32(Qt::Key_K), ControlMap::function(m_warm->function()),
                     ControlMap::Toggle });
    Scene *cold = scene(QStringLiteral("Cold wash"), 1);
    cm->setBinding({ elsewhere, note, ControlMap::function(cold->id()), ControlMap::Toggle });
    settle();
    m_doc->resetModified();
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::JobsTab);
    settle();
    auto pickedRow = [](const ControlMapPanel *list) {
        const QModelIndexList rows = list->table()->selectionModel()->selectedRows(1);
        return rows.size() == 1 ? rows.first().data().toString() : QStringLiteral("%1 rows").arg(rows.size());
    };
    w->keyboardList()->searchBox()->setText(QStringLiteral("act one"));

    w->searchBox()->setFocus();
    w->searchBox()->searchFor(QStringLiteral("amber"));
    QCOMPARE(w->searchBox()->rows().size(), 1);
    QTest::keyClick(w->searchBox(), Qt::Key_Return);
    settle();
    QCOMPARE(w->boards()->place(), ControlSurfaceBoards::ComputerKeyboard);
    QVERIFY(w->keyboardList()->isVisible());
    QVERIFY2(pickedRow(w->keyboardList()).contains(QStringLiteral("Amber wash")), qPrintable(pickedRow(w->keyboardList())));

    // A trigger on a control the window has no drawing of: its board's Key List, or the whole Control Map.
    w->searchBox()->setFocus();
    w->searchBox()->searchFor(QStringLiteral("cold"));
    QCOMPARE(w->searchBox()->rows().size(), 1);
    QTest::keyClick(w->searchBox(), Qt::Key_Return);
    settle();
    ControlMapPanel *list = w->boards()->nameOf(elsewhere).isEmpty() ? w->controlMap() : w->keyList();
    QVERIFY(list->isVisible());
    QVERIFY2(pickedRow(list).contains(QStringLiteral("Cold wash")), qPrintable(pickedRow(list)));
    QVERIFY(!m_doc->isModified());
    w->close();
    settle();
}

/* The owner, 2026-12-24: "the boards should be visible here to program w/o
   the board being present". Its jobs are found as well, in its modes too. */
void ControlSearch_Test::aBoardNotPluggedInIsFoundToo()
{
    QVERIFY(plugXTouch());
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::JobsTab);
    settle();
    const QString plugged = w->boards()->nameOf(kXTouch);
    QVERIFY(!plugged.isEmpty());
    SimMidiDevice board(m_doc, m_stub, QStringLiteral("X-Touch INT"), kXTouch, QStringLiteral("Behringer X-Touch"),
                        QStringLiteral(QLC_TEST_RESOURCE_ROOT "inputprofiles/Behringer-X-Touch.qxi"));
    QVERIFY(board.unplug());
    QTRY_VERIFY2(w->boards()->nameOf(kXTouch).startsWith(plugged) && w->boards()->nameOf(kXTouch) != plugged,
                 qPrintable(w->boards()->nameOf(kXTouch)));
    settle();
    w->searchBox()->setFocus();
    w->searchBox()->searchFor(QStringLiteral("undo"));
    QVERIFY(!w->searchBox()->rows().isEmpty());
    QCOMPARE(w->searchBox()->rows().first().where, w->boards()->nameOf(kXTouch));
    QVERIFY2(w->searchBox()->rows().first().what.contains(QStringLiteral("press AUDIO TRACK first")),
             qPrintable(w->searchBox()->rows().first().what));
    QTest::keyClick(w->searchBox(), Qt::Key_Return);
    settle();
    QCOMPARE(w->currentTab(), ControlSurfacesWindow::BoardsTab);
    SurfaceMapView *view = w->panel()->surfaceMaps()->view(kXTouch);
    QVERIFY(view != nullptr && view->isVisible());
    QCOMPARE(view->selected(), qint64(kUndo));
    w->close();
    settle();
}

void ControlSearch_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(dir);
    VirtualConsole *vc = VirtualConsole::instance();
    m_out->setCaption(QStringLiteral("Curtain Out"));
    button(vc->contents(), QStringLiteral("House Half"), Function::invalidId())->move(QPoint(10, 90));
    button(vc->contents(), QStringLiteral("Preset"), Function::invalidId())->move(QPoint(10, 170));
    settle();
    auto save = [&dir](QWidget *w, const char *name) {
        settle();
        QVERIFY(w->grab().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png")));
    };
    save(m_app, "vc-before-search");
    vc->searchBox()->setFocus();
    vc->searchBox()->searchFor(QStringLiteral("curtain"));
    save(m_app, "vc-search-curtain");
    vc->searchBox()->searchFor(QStringLiteral("3.45"));
    save(m_app, "vc-search-address");
    QTest::keyClick(vc->searchBox(), Qt::Key_Return);
    save(m_app, "vc-found");
    m_doc->setMode(Doc::Operate);
    showConsole();
    vc->searchBox()->searchFor(QStringLiteral("curtain"));
    save(m_app, "vc-search-operate");
    vc->searchBox()->clear();
    m_doc->setMode(Doc::Design);

    QVERIFY(plugXTouch());
    m_doc->controlMap()->setBinding({ kXTouch, kRead, ControlMap::function(m_out->function()), ControlMap::Toggle });
    m_doc->deskRecord()->assignRole(DeskRecord::HazardHold, kXTouch, kTouch);
    settle();
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    w->resize(1300, 900);
    settle();
    w->searchBox()->setFocus();
    w->searchBox()->searchFor(QStringLiteral("undo"));
    save(w, "boards-search-undo");
    w->searchBox()->searchFor(QStringLiteral("stop"));
    save(w, "boards-search-stop");
    w->searchBox()->searchFor(QStringLiteral("blind"));
    save(w, "boards-search-blind");
    QTest::keyClick(w->searchBox(), Qt::Key_Return);
    save(w, "boards-found-blind");
    w->searchBox()->searchFor(QStringLiteral("curtain"));
    save(w, "boards-search-curtain");
    w->close();
    settle();
}

QTEST_MAIN(ControlSearch_Test)
