/*
  Q Light Controller Plus - Unit test
  desksetup_test.cpp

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

#include <QTemporaryDir>
#include <QMainWindow>
#include <QPushButton>
#include <QSignalSpy>
#include <QStatusBar>
#include <QCheckBox>
#include <QSettings>
#include <QLabel>
#include <QTreeWidget>
#include <QDialogButtonBox>
#include <QXmlStreamReader>
#include <QtTest>
#include <QScopeGuard>
#include <QApplication>
#include <QClipboard>
#include <QDir>

#include "desksetup_test.h"
#include "controlsurfacespanel.h"
#include "showcontrolsyncpage.h"
#include "inputoutputmanager.h"
#include "showtreecontroller.h"
#include "connectionstree.h"
#include "desksetuppanel.h"
#include "desksetupwindow.h"
#include "surfacemap.h"
#include <QTabWidget>
#include <QTableWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QScrollArea>
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "virtualconsole.h"
#include "showoperate.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "deskchip.h"
#include "controllearndialog.h"
#include "qlcfile.h"
#include "doc.h"
#include "showwebaccess.h"
#include "fixture.h"
#include "outputrulekeeper.h"

using D = DeskRecord;

void DeskSetup_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void DeskSetup_Test::init()
{
    QSettings().remove(DeskRecord::settingsGroup());
    DeskSetupPanel::setPinAsker(nullptr);
    DeskSetupPanel::setFileAsker(nullptr);
    m_doc = new Doc(this);
    new VirtualConsole(nullptr, m_doc);
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY2(!m_doc->ioPluginCache()->plugins().isEmpty(), "no I/O plugin stub in ../../../engine/test/iopluginstub");
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    m_stub->m_nameOverride = QStringLiteral("MIDI");
    m_stub->m_lineNames = QStringList() << QStringLiteral("APC MINI") << QStringLiteral("nanoKONTROL2");
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, m_stub->name(), QString(), 0));
}

void DeskSetup_Test::cleanup()
{
    DeskSetupPanel::setPinAsker(nullptr);
    DeskSetupPanel::setFileAsker(nullptr);
    delete VirtualConsole::instance();
    if (m_stub != nullptr)
    {
        m_stub->m_nameOverride.clear();
        m_stub->m_lineNames.clear();
        m_stub->m_linesAreHardware = false;
    }
    delete m_doc;
    m_doc = nullptr;
    m_stub = nullptr;
    QSettings().remove(DeskRecord::settingsGroup());
}

void DeskSetup_Test::send(quint32 universe, quint32 channel, uchar value)
{
    emit m_doc->inputOutputMap()->inputValueChanged(universe, channel, value);
    QCoreApplication::processEvents();
}

void DeskSetup_Test::learnGo()
{
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->learn(D::Go));
    send(0, 202, 127);
    send(0, 202, 0);
    QVERIFY(desk->isLive(D::Go));
}

void DeskSetup_Test::thePanelLearnsEachRole()
{
    DeskSetupPanel panel(m_doc);
    D *desk = m_doc->deskRecord();
    for (D::Role r : D::roles())
    {
        QVERIFY(panel.learnButton(r) != nullptr);
        QCOMPARE(panel.statusLabel(r)->text(), QStringLiteral("not set"));
        QVERIFY(!panel.onBox(r)->isEnabled());
    }
    QVERIFY(!panel.exportButton()->isEnabled());

    // GO: Learn…, a press: learned, and the line says on what.
    panel.learnButton(D::Go)->click();
    QVERIFY(desk->isLearning());
    QCOMPARE(panel.learnButton(D::Go)->text(), QStringLiteral("Cancel"));
    QVERIFY(panel.learnLine()->text().contains("Press the button for GO"));
    send(0, 202, 127);
    send(0, 202, 0);
    QVERIFY(!desk->isLearning());
    QVERIFY2(panel.statusLabel(D::Go)->text().startsWith("APC MINI"), qPrintable(panel.statusLabel(D::Go)->text()));
    QVERIFY(panel.statusLabel(D::Go)->text().contains("Universe 1"));
    QVERIFY(panel.learnLine()->text().startsWith("GO learned"));
    QVERIFY(panel.onBox(D::Go)->isChecked());
    QCOMPARE(panel.learnButton(D::Go)->text(), QStringLiteral("Learn…"));

    // The Grand Master on a button: refused, in words, on the panel.
    panel.learnButton(D::GrandMaster)->click();
    send(0, 203, 127);
    send(0, 203, 0);
    QVERIFY(panel.learnLine()->text().contains("The Grand Master takes a fader"));
    QVERIFY(!desk->isSet(D::GrandMaster));
    send(0, 7, 20);
    send(0, 7, 40);
    QVERIFY(desk->isSet(D::GrandMaster));

    // STOP: one press asks for the second.
    panel.learnButton(D::Stop)->click();
    send(0, 200, 127);
    send(0, 200, 0);
    QCOMPARE(panel.learnLine()->text(), QStringLiteral("Release it and press it again."));
    send(0, 200, 127);
    send(0, 200, 0);
    QVERIFY(desk->isLive(D::Stop));
    QVERIFY(panel.exportButton()->isEnabled());

    // Cancel stops a learn and keeps what was there.
    panel.learnButton(D::Back)->click();
    QVERIFY(desk->isLearning());
    panel.learnButton(D::Back)->click();
    QVERIFY(!desk->isLearning());
    QVERIFY(!desk->isSet(D::Back));
}

/* An open learn takes the next control touched, and the desk's other roles
   went quiet while it listened: it ends with the panel, or by itself. */
void DeskSetup_Test::anOpenLearnEndsWithThePanel()
{
    D *desk = m_doc->deskRecord();
    QWidget host;
    DeskSetupPanel *panel = new DeskSetupPanel(m_doc, &host);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    // Hidden (another tab, Operate's page): the learn ends, nothing learned.
    panel->learnButton(D::Back)->click();
    QVERIFY(desk->isLearning());
    panel->hide();
    QVERIFY2(!desk->isLearning(), "a learn stayed open on a hidden panel");
    send(0, 203, 127);
    send(0, 203, 0);
    QVERIFY(!desk->isSet(D::Back));
    // Left open on screen: it ends by itself, and the panel says so.
    panel->show();
    desk->setLearnTimeoutMs(50);
    panel->learnButton(D::Back)->click();
    QCOMPARE(panel->learnButton(D::Back)->text(), QStringLiteral("Cancel"));
    QTRY_VERIFY(!desk->isLearning());
    QVERIFY2(panel->learnLine()->text().contains("nothing was pressed"), qPrintable(panel->learnLine()->text()));
    QVERIFY(!panel->learnLine()->isHidden());
    QCOMPARE(panel->learnButton(D::Back)->text(), QStringLiteral("Learn…"));
    desk->setLearnTimeoutMs(30000);
}

void DeskSetup_Test::theOnTickTurnsOneRoleOff()
{
    learnGo();
    DeskSetupPanel panel(m_doc);
    D *desk = m_doc->deskRecord();
    QVERIFY(panel.onBox(D::Go)->isEnabled());
    QVERIFY(panel.onBox(D::Go)->isChecked());
    panel.onBox(D::Go)->click();
    QCOMPARE(desk->state(D::Go), D::Off);
    QVERIFY(panel.statusLabel(D::Go)->text().contains("off on this computer"));
    QVERIFY(!m_doc->inputOutputMap()->isStaticControl(0, 202));
    panel.onBox(D::Go)->click();
    QVERIFY(desk->isLive(D::Go));
}

void DeskSetup_Test::thePinGuardsThePanel()
{
    learnGo();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    DeskSetupPanel panel(m_doc);
    D *desk = m_doc->deskRecord();
    int asked = 0;
    bool answer = false;
    DeskSetupPanel::setPinAsker([&](QWidget *, const QString &why) {
        ++asked;
        return why.contains("PIN") && answer;
    });
    // Wrong (or no) PIN: no learn, the tick stays as it was.
    panel.learnButton(D::Stop)->click();
    QCOMPARE(asked, 1);
    QVERIFY(!desk->isLearning());
    panel.onBox(D::Go)->click();
    QCOMPARE(asked, 2);
    QVERIFY(panel.onBox(D::Go)->isChecked());
    QVERIFY(desk->isLive(D::Go));
    // The PIN: the change goes through. One PIN, one change: the next asks again.
    answer = true;
    panel.onBox(D::Go)->click();
    QCOMPARE(asked, 3);
    QCOMPARE(desk->state(D::Go), D::Off);
    QVERIFY2(desk->isLocked(), "the PIN stayed open after the tick");
    panel.onBox(D::Go)->click();
    QCOMPARE(asked, 4);
    QVERIFY(desk->isLive(D::Go));

    // A learn, then another change: each asks.
    panel.learnButton(D::Stop)->click();
    QCOMPARE(asked, 5);
    QVERIFY(desk->isLearning());
    send(0, 200, 127);
    send(0, 200, 0);
    send(0, 200, 127);
    send(0, 200, 0);
    QVERIFY(desk->isSet(D::Stop));
    QVERIFY2(desk->isLocked(), "the PIN stayed open after the learn");
    answer = false;
    panel.learnButton(D::Back)->click();
    QCOMPARE(asked, 6);
    QVERIFY(!desk->isLearning());
    panel.onBox(D::Go)->click();
    QCOMPARE(asked, 7);
    QVERIFY(desk->isLive(D::Go));
    // An import cancelled at its file dialog leaves it locked.
    answer = true;
    DeskSetupPanel::setFileAsker([](QWidget *, bool) { return QString(); });
    panel.importButton()->click();
    QCOMPARE(asked, 8);
    QVERIFY2(desk->isLocked(), "a cancelled import left the PIN open");
    DeskSetupPanel::setFileAsker(nullptr);
    answer = false;
    panel.importButton()->click();
    QCOMPARE(asked, 9);
}

void DeskSetup_Test::exportAndImportFromThePanel()
{
    learnGo();
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("desk.qlcdesk"));
    DeskSetupPanel::setFileAsker([&](QWidget *, bool) { return file; });
    DeskSetupPanel panel(m_doc);
    panel.exportButton()->click();
    QVERIFY(QFile::exists(file));
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->clear(D::Go));
    QVERIFY(!desk->isSet(D::Go));
    panel.importButton()->click();
    QVERIFY(desk->isLive(D::Go));
    QVERIFY(panel.statusLabel(D::Go)->text().startsWith("APC MINI"));
}

void DeskSetup_Test::theChipIsGreenAmberOrRed()
{
    DeskChip chip(m_doc);
    D *desk = m_doc->deskRecord();
    // Nothing learned: no chip.
    QCOMPARE(chip.colour(), DeskChip::Hidden);
    QVERIFY(chip.isHidden());
    learnGo();
    QCOMPARE(chip.colour(), DeskChip::Green);
    QCOMPARE(chip.text(), QStringLiteral("Desk"));
    QCOMPARE(chip.property("deskState").toString(), QStringLiteral("green"));
    // All well: the surface chips name the boards, the desk says nothing.
    QVERIFY(chip.isHidden());
    // One role off: amber, saying which.
    QVERIFY(desk->setOn(D::Go, false));
    QCOMPARE(chip.colour(), DeskChip::Amber);
    QCOMPARE(chip.text(), QStringLiteral("Desk: GO off"));
    QVERIFY(desk->setOn(D::Go, true));
    QCOMPARE(chip.colour(), DeskChip::Green);
    // The device not in this show's patch: red, with Patch It.
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, m_stub->name(), QString(), 1));
    QCOMPARE(chip.colour(), DeskChip::NotPatched);
    QCOMPARE(chip.text(), QStringLiteral("Desk not patched: Patch It"));
    QVERIFY(!chip.isHidden());
    QVERIFY(chip.toolTip().contains(QStringLiteral("APC MINI")));
    // The one warning the footer keeps for the desk (the Desk chip itself is gone): red.
    QCOMPARE(chip.property("deskState").toString(), QStringLiteral("notpatched"));
    QVERIFY2(chip.styleSheet().contains("#d32f2f"), qPrintable(chip.styleSheet()));
    // Unplugged altogether: amber (Patch It can't help), at once.
    m_stub->m_lineNames = QStringList() << QStringLiteral("nanoKONTROL2");
    desk->rebind();
    QCOMPARE(chip.colour(), DeskChip::Amber);
    QVERIFY(chip.text().contains("not connected"));
    // Plugged in again: grey with Patch It, with nothing else to refresh it.
    m_stub->m_lineNames = QStringList() << QStringLiteral("APC MINI") << QStringLiteral("nanoKONTROL2");
    desk->rebind();
    QCOMPARE(chip.colour(), DeskChip::NotPatched);
    // On a universe passing its input through to DMX: amber, Patch It can't help.
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, m_stub->name(), QString(), 0));
    m_doc->inputOutputMap()->setUniversePassthrough(1, true);
    QCOMPARE(chip.colour(), DeskChip::Amber);
    QVERIFY(chip.text().contains("passthrough"));
    m_doc->inputOutputMap()->setUniversePassthrough(1, false);
    QCOMPARE(chip.colour(), DeskChip::Green);
}

void DeskSetup_Test::patchItFromTheChipIsNamedAndUndone()
{
    learnGo();
    DeskChip chip(m_doc);
    QSignalSpy said(&chip, &DeskChip::said);
    QSignalSpy setUp(&chip, &DeskChip::setUpRequested);
    D *desk = m_doc->deskRecord();
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCOMPARE(chip.colour(), DeskChip::NotPatched);
    chip.click();
    QVERIFY(desk->isLive(D::Go));
    QCOMPARE(said.count(), 1);
    QCOMPARE(said.first().first().toString(), QStringLiteral("Patched APC MINI to Universe 1's input."));
    QCOMPARE(chip.text(), QStringLiteral("Desk: patched APC MINI · Undo"));
    QCOMPARE(setUp.count(), 0);
    // Undo, from the same chip.
    chip.click();
    QCOMPARE(desk->state(D::Go), D::NotPatched);
    QCOMPARE(said.count(), 2);
    QVERIFY(said.last().first().toString().contains("APC MINI"));
    QCOMPARE(chip.colour(), DeskChip::NotPatched);
    // Patch It again; once the Undo time is over, a click opens the page.
    chip.setUndoMs(10);
    chip.click();
    QTRY_COMPARE(chip.text(), QStringLiteral("Desk"));
    chip.click();
    QCOMPARE(setUp.count(), 1);
    QVERIFY(desk->isLive(D::Go));

    // Patch It, then another show loaded: its Undo is gone, never run on that show.
    chip.setUndoMs(15000);
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(0, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCOMPARE(chip.colour(), DeskChip::NotPatched);
    chip.click();
    QVERIFY(chip.text().endsWith(QStringLiteral("Undo")));
    const quint32 count = m_doc->inputOutputMap()->universesCount();
    emit m_doc->loaded();
    QVERIFY2(!chip.text().contains(QStringLiteral("Undo")), "the chip offered Undo in another show");
    chip.click();
    QVERIFY(desk->isLive(D::Go));
    QCOMPARE(m_doc->inputOutputMap()->universesCount(), count);
    QCOMPARE(setUp.count(), 2);
}

void DeskSetup_Test::theChipNamesWhatGoPlays()
{
    learnGo();
    DeskChip chip(m_doc);
    QVERIFY(chip.toolTip().contains("GO: the Run tab has no cue list"));
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Show"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Act 2 main"));
    m_doc->controlMap()->setRunTabList(list);
    QVERIFY2(chip.toolTip().contains(QString::fromUtf8("GO → Act 2 main")), qPrintable(chip.toolTip()));
    QVERIFY(chip.toolTip().contains("This computer's desk"));
    QVERIFY(chip.toolTip().contains("GO: APC MINI"));
}

void DeskSetup_Test::theHubShowsTheDeskFirst()
{
    ControlSurfacesPanel hub(m_doc);
    DeskSetupPanel *desk = hub.deskPanel();
    QVERIFY(desk != nullptr);
    QVERIFY(hub.isAncestorOf(desk));
    QVERIFY(hub.tabs()->widget(1)->isAncestorOf(desk));   // the Desk Roles tab
    // Who has it now names a show trigger the desk blocks (Q309).
    learnGo();
    ControlMap *cm = m_doc->controlMap();
    const quint32 prod = m_doc->showTree()->addProduction(QStringLiteral("Show"));
    const quint32 list = m_doc->showTree()->addCueList(prod, QStringLiteral("Act 1"));
    cm->setBinding({ 0, 202, ControlMap::cueListBack(list), ControlMap::Toggle });
    hub.refresh();
    const QString who = hub.status(QStringLiteral("collisions"));
    QVERIFY2(who.contains("blocked on this computer"), qPrintable(who));
    QVERIFY(who.contains("this computer's GO"));
}

void DeskSetup_Test::theHubIsTabs()
{
    QSettings().remove(QStringLiteral("controlSurfaces"));
    {
        ControlSurfacesPanel hub(m_doc);
        QTabWidget *tabs = hub.tabs();
        QStringList names;
        for (int i = 0; i < tabs->count(); ++i)
            names << tabs->tabText(i);
        QCOMPARE(names, QStringList() << "Map" << "Desk Roles" << "Hazards" << "Board Options"
                                      << "Triggers and Jobs");
        // The board's map is first, and what opens.
        QCOMPARE(tabs->currentIndex(), 0);
        QCOMPARE(tabs->currentWidget()->objectName(), QStringLiteral("surfacesMapPage"));
        QVERIFY(hub.surfaceMaps()->parentWidget() == tabs->widget(0));
        // Each control is on the tab its name says.
        QVERIFY(tabs->widget(1)->isAncestorOf(hub.deskPanel()));
        QVERIFY(tabs->widget(2)->isAncestorOf(hub.hazardsPanel()));
        QVERIFY(tabs->widget(3)->isAncestorOf(hub.findChild<QLabel *>("surfaceFeedbackWhat")));
        QVERIFY(tabs->widget(4)->isAncestorOf(hub.findChild<QLabel *>("surfaceEmergencyStopWhat")));
        QVERIFY(tabs->widget(4)->isAncestorOf(hub.findChild<QLabel *>("surfaceCollisionsWhat")));
        hub.showTab(QStringLiteral("surfacesHazardsPage"));
        QCOMPARE(tabs->currentIndex(), 2);
    }
    // Remembered: the next page opens on it.
    ControlSurfacesPanel again(m_doc);
    QCOMPARE(again.tabs()->currentIndex(), 2);
    QSettings().remove(QStringLiteral("controlSurfaces"));
}

void DeskSetup_Test::theHazardsTabIsAlwaysThere()
{
    QSettings().remove(QStringLiteral("controlSurfaces"));
    ControlSurfacesPanel hub(m_doc);
    hub.show();
    hub.showTab(QStringLiteral("surfacesHazardsPage"));
    QCoreApplication::processEvents();
    DeskSetupPanel *h = hub.hazardsPanel();
    QVERIFY(!h->hazardRowsShown());
    QVERIFY(h->isVisible());
    for (D::Role r : { D::HazardHold, D::HazardArm, D::HazardKill })
        QVERIFY(h->learnButton(r)->isVisible());
    QVERIFY(h->noHazardsLine()->isVisible());
    QVERIFY(h->noHazardsLine()->text().contains("Fixture Manager"));
    QVERIFY(h->noHazardsLine()->text().contains("Behaves as Hazard"));
    QSettings().remove(QStringLiteral("controlSurfaces"));
}

void DeskSetup_Test::theHazardsFollowAShowLoaded()
{
    // The page is built first, with no hazard; then a show loads through Doc::loadXML.
    DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::HazardsOnly);
    panel.show();
    QVERIFY(!panel.hazardRowsShown());
    QVERIFY(panel.noHazardsLine()->isVisible());
    const QByteArray xml =
        "<Engine xmlns=\"http://www.qlcplus.org/Workspace\">"
        "<Fixture><Manufacturer>Generic</Manufacturer><Model>Generic</Model><Mode>1 Channel</Mode>"
        "<ID>0</ID><Name>CO2 jet</Name><Universe>0</Universe><Address>0</Address><Channels>1</Channels>"
        "<BehavesAs>HazardBurst</BehavesAs></Fixture>"
        "<Fixture><Manufacturer>Generic</Manufacturer><Model>Generic</Model><Mode>1 Channel</Mode>"
        "<ID>1</ID><Name>Hazer</Name><Universe>0</Universe><Address>1</Address><Channels>1</Channels>"
        "<BehavesAs>HazardRunning</BehavesAs></Fixture>"
        "</Engine>";
    QXmlStreamReader reader(xml);
    QVERIFY(reader.readNextStartElement());
    QVERIFY(m_doc->loadXML(reader));
    QCoreApplication::processEvents();
    QCOMPARE(m_doc->outputRuleKeeper()->hazards().count(), 2);
    QVERIFY(panel.hazardRowsShown());
    QVERIFY(!panel.noHazardsLine()->isVisible());
    QVERIFY(panel.learnButton(D::HazardHold)->isVisible());
    // And a page built after the load shows them the same.
    DeskSetupPanel later(m_doc, nullptr, DeskSetupPanel::HazardsOnly);
    QVERIFY(later.hazardRowsShown());
}

void DeskSetup_Test::theDeskSetUpWindowOpens()
{
    QSettings().remove(QStringLiteral("controlSurfaces"));
    QSettings().remove(QStringLiteral("deskSetup"));
    DeskSetupWindow *w = DeskSetupWindow::open(m_doc, nullptr);
    QVERIFY(w != nullptr);
    QVERIFY(w->isVisible());
    QVERIFY(!w->isModal());
    QCOMPARE(w->windowTitle(), QStringLiteral("Desk Set-Up"));
    QTabWidget *tabs = w->panel()->tabs();
    QCOMPARE(tabs->tabText(0), QStringLiteral("Desk Roles"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Hazards"));
    QVERIFY(w->panel()->exportButton()->isVisible());
    // Opened again on the Hazards tab: the same window.
    QCOMPARE(DeskSetupWindow::open(m_doc, nullptr, true), w);
    QCOMPARE(tabs->currentIndex(), 1);
    // The hub's button opens it.
    w->close();
    QCoreApplication::processEvents();
    ControlSurfacesPanel hub(m_doc);
    hub.show();
    QPushButton *b = hub.findChild<QPushButton *>("surfacesDeskSetUp");
    QVERIFY(b != nullptr);
    b->click();
    DeskSetupWindow *again = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (DeskSetupWindow *d = qobject_cast<DeskSetupWindow *>(top))
            if (d->isVisible())
                again = d;
    QVERIFY(again != nullptr);
    again->close();
    QCoreApplication::processEvents();
    QSettings().remove(QStringLiteral("deskSetup"));
}

void DeskSetup_Test::deskSetUpWindowShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    D *desk = m_doc->deskRecord();
    // STOP and GO set, so the Desk Roles tab has rows to show beside Export…/Import….
    QVERIFY(desk->learn(D::Stop));
    send(0, 200, 127);
    send(0, 200, 0);
    send(0, 200, 127);
    send(0, 200, 0);
    QVERIFY(desk->learn(D::Go));
    send(0, 202, 127);
    send(0, 202, 0);
    QTest::qWait(150);
    DeskSetupWindow *w = DeskSetupWindow::open(m_doc, nullptr);
    QVERIFY(w != nullptr);
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        // The window must fit the screen it is on (less a title bar and a dock).
        QVERIFY2(w->sizeHint().height() <= sz.height() - 100 && w->sizeHint().width() <= sz.width(),
                 qPrintable(QString("%1x%2 does not fit %3x%4").arg(w->sizeHint().width())
                                .arg(w->sizeHint().height()).arg(sz.width()).arg(sz.height())));
        for (int tab = 0; tab < 2; ++tab)
        {
            w->panel()->tabs()->setCurrentIndex(tab);
            QCoreApplication::processEvents();
            QVERIFY(w->grab().save(out.absoluteFilePath(QString("desk-setup-window-%1-%2x%3.png")
                                       .arg(tab == 0 ? "roles" : "hazards").arg(sz.width()).arg(sz.height()))));
        }
    }
    QVERIFY(w->panel()->exportButton()->isVisibleTo(w->panel()));
    QVERIFY(w->panel()->importButton()->isVisibleTo(w->panel()));
    w->close();
    // The hub's Desk Roles tab, with Export… and Import… in view, and the Hazards tab empty.
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc);
        scroll.setWidget(hub);
        scroll.resize(sz.width() - 240, sz.height() - 120);
        scroll.show();
        QTest::qWait(150);
        for (const QString &page : { QStringLiteral("surfacesRolesPage"), QStringLiteral("surfacesHazardsPage") })
        {
            hub->showTab(page);
            QTest::qWait(150);
            if (page == QLatin1String("surfacesRolesPage"))
                scroll.ensureWidgetVisible(hub->deskPanel()->exportButton());
            QVERIFY(scroll.grab().save(out.absoluteFilePath(QString("hub-%1-%2-%3x%4.png")
                        .arg(page == QLatin1String("surfacesRolesPage") ? "roles-export-import" : "hazards-empty")
                        .arg("scrolled").arg(sz.width()).arg(sz.height()))));
        }
    }
}

void DeskSetup_Test::deskShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    // A desk: STOP and GO on the APC (patched), the GM on the nanoKONTROL (not in this show).
    D *desk = m_doc->deskRecord();
    QVERIFY(desk->learn(D::Stop));
    send(0, 200, 127);
    send(0, 200, 0);
    send(0, 200, 127);
    send(0, 200, 0);
    learnGo();
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, m_stub->name(), QString(), 1));
    QVERIFY(desk->learn(D::GrandMaster));
    send(1, 7, 30);
    send(1, 7, 60);
    QVERIFY(m_doc->inputOutputMap()->setInputPatch(1, KInputNone, QString(), QLCIOPlugin::invalidLine()));
    QCOMPARE(desk->state(D::GrandMaster), D::NotPatched);

    InputOutputManager mgr(nullptr, m_doc);
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlSection(QStringLiteral("surfaces"));
        QCoreApplication::processEvents();
        QVERIFY(mgr.grab().save(out.absoluteFilePath(QString("desk-surfaces-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    mgr.hide();

    // The footer: the chip grey (not patched), with Patch It, at the right of a status bar.
    QMainWindow win;
    DeskChip *chip = new DeskChip(m_doc, &win);
    QLabel *mode = new QLabel(QStringLiteral("DESIGN"), &win);
    win.statusBar()->addPermanentWidget(chip);
    win.statusBar()->addPermanentWidget(mode);
    win.setCentralWidget(new QWidget(&win));
    for (const QSize &sz : sizes)
    {
        win.resize(sz);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QCoreApplication::processEvents();
        QCOMPARE(chip->colour(), DeskChip::NotPatched);
        QVERIFY(chip->isVisible());
        QVERIFY(win.grab().save(out.absoluteFilePath(QString("desk-footer-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    win.hide();

    /* Amber: the GM's box patched on a universe passing its input through
       to DMX (the panel's row says why); green: passthrough off, all live. */
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->setUniversePassthrough(1, true);
    QVERIFY(iom->setInputPatch(1, m_stub->name(), QString(), 1));
    QVERIFY(desk->isOnPassthrough(D::GrandMaster));
    QCOMPARE(chip->colour(), DeskChip::Amber);
    QVERIFY(chip->text().contains("passthrough"));
    for (const QSize &sz : sizes)
    {
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlSection(QStringLiteral("surfaces"));
        QCoreApplication::processEvents();
        QVERIFY(mgr.grab().save(out.absoluteFilePath(
            QString("desk-surfaces-passthrough-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    mgr.hide();
    for (const QSize &sz : sizes)
    {
        win.resize(sz);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QCoreApplication::processEvents();
        QCOMPARE(chip->colour(), DeskChip::Amber);
        QVERIFY(win.grab().save(out.absoluteFilePath(
            QString("desk-footer-amber-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    iom->setUniversePassthrough(1, false);
    QVERIFY(desk->isLive(D::GrandMaster));
    QCOMPARE(chip->colour(), DeskChip::Green);
    for (const QSize &sz : sizes)
    {
        win.resize(sz);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QCoreApplication::processEvents();
        QCOMPARE(chip->colour(), DeskChip::Green);
        QVERIFY(win.grab().save(out.absoluteFilePath(
            QString("desk-footer-green-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
    for (const QSize &sz : sizes)
    {
        mgr.resize(sz);
        mgr.show();
        QVERIFY(QTest::qWaitForWindowExposed(&mgr));
        mgr.showShowControlSection(QStringLiteral("surfaces"));
        QCoreApplication::processEvents();
        QVERIFY(mgr.grab().save(out.absoluteFilePath(
            QString("desk-surfaces-live-%1x%2.png").arg(sz.width()).arg(sz.height()))));
    }
}

/* Assign to Control… (phase A): the list shows this computer's GO as this
   computer's, greyed, before anything is pressed; a press of it selects
   the row, can't be taken, and fires nothing (no GO, not even a refusal). */
void DeskSetup_Test::assignShowsTheDeskAsThisComputers()
{
    learnGo();
    send(0, 202, 0);
    D *desk = m_doc->deskRecord();
    ShowTreeController *st = m_doc->showTree();
    st->addProduction("Show");
    const quint32 hit = st->addHit(ShowTree::HitScope::Global, ShowTree::invalidId(), "Stab");
    QVERIFY(hit != ShowTree::invalidId());
    QSignalSpy fired(desk, &DeskRecord::fired);
    QSignalSpy refused(desk, &DeskRecord::refused);
    {
        ControlLearnDialog d(m_doc, ControlMap::hit(hit));
        d.show();
        QTreeWidgetItem *row = d.rowOf(0, 202);
        QVERIFY(row != nullptr);
        QVERIFY2(row->text(1).contains("this computer's GO") && row->text(1).contains("can't be taken"),
                 qPrintable(row->text(1)));
        send(0, 202, 127);
        QCOMPARE(d.selectedChannel(), 202u);
        QVERIFY(!d.hasControl());
        QVERIFY(!d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->isEnabled());
        QCOMPARE(fired.count(), 0);
        QCOMPARE(refused.count(), 0);
        send(0, 202, 0);
        d.reject();
    }
    // Closed: the desk's GO is a GO again (here: the Run tab has no list, said).
    send(0, 202, 127);
    send(0, 202, 0);
    QCOMPARE(fired.count() + refused.count(), 1);
}

void DeskSetup_Test::theSpottersControlsAreSetHere()
{
    // A device on a cable (the Hold and the Arm refuse the network).
    m_stub->m_linesAreHardware = true;
    DeskSetupPanel panel(m_doc);
    D *desk = m_doc->deskRecord();
    QVERIFY(!panel.hazardRowsShown());
    // The Hazards tab is always there; with no hazard it says so.
    QVERIFY(!panel.learnButton(D::HazardHold)->isHidden());
    QVERIFY(!panel.noHazardsLine()->isHidden());
    // A hazard in the show: the rows show.
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    QVERIFY(m_doc->addFixture(jet));
    QCoreApplication::processEvents();
    QVERIFY(panel.hazardRowsShown());
    QVERIFY(panel.noHazardsLine()->isHidden());
    QVERIFY(!panel.learnButton(D::HazardHold)->isHidden());
    QCOMPARE(panel.statusLabel(D::HazardHold)->text(), QStringLiteral("not set"));

    // GO on the APC; Hazard hold on GO's button: refused, said.
    learnGo();
    panel.learnButton(D::HazardHold)->click();
    QVERIFY(desk->isLearning());
    send(0, 202, 127);
    send(0, 202, 0);
    QVERIFY(!desk->isSet(D::HazardHold));
    QVERIFY2(panel.learnLine()->text().contains(QStringLiteral("GO")), qPrintable(panel.learnLine()->text()));
    // A computer key: refused, said.
    QTest::keyClick(&panel, Qt::Key_H);
    QVERIFY2(panel.learnLine()->text().contains(QStringLiteral("keyboard")), qPrintable(panel.learnLine()->text()));
    // A tap: refused (the Hold is learned from a press held); then a
    // button of its own held about a second: learned. On GO's device, so
    // the panel says so.
    send(0, 210, 127);
    send(0, 210, 0);
    QVERIFY(!desk->isSet(D::HazardHold));
    QVERIFY2(panel.learnLine()->text().contains(QStringLiteral("about a second")), qPrintable(panel.learnLine()->text()));
    send(0, 210, 127);
    QTest::qWait(1100);
    send(0, 210, 0);
    QVERIFY(desk->isSet(D::HazardHold));
    QVERIFY(panel.hazardNote()->isVisibleTo(&panel));
    QVERIFY(panel.hazardNote()->text().contains(QStringLiteral("APC MINI")));

    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (!env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        InputOutputManager mgr(nullptr, m_doc);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            mgr.resize(sz);
            mgr.show();
            QVERIFY(QTest::qWaitForWindowExposed(&mgr));
            mgr.showShowControlSection(QStringLiteral("surfaces"));
            QCoreApplication::processEvents();
            QVERIFY(mgr.grab().save(out.absoluteFilePath(
                QString("hazards-desk-%1x%2.png").arg(sz.width()).arg(sz.height()))));
            if (ControlSurfacesPanel *hub = mgr.findChild<ControlSurfacesPanel *>())
                for (const QString &page : { QStringLiteral("surfacesRolesPage"), QStringLiteral("surfacesHazardsPage"),
                                             QStringLiteral("surfacesOptionsPage"), QStringLiteral("surfacesJobsPage") })
                {
                    hub->showTab(page);
                    QCoreApplication::processEvents();
                    QVERIFY(mgr.grab().save(out.absoluteFilePath(
                        QString("hub-%1-%2x%3.png").arg(page).arg(sz.width()).arg(sz.height()))));
                }
        }
        mgr.hide();
    }
}

void DeskSetup_Test::eachHazardIsGivenItsSpotterHere()
{
    DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::HazardsOnly);
    panel.resize(900, 700);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    QTableWidget *table = panel.spotterTable();
    QVERIFY(table != nullptr);
    // No Burst hazard: nothing to give.
    QVERIFY(!table->isVisible());
    quint32 address = 100;
    auto add = [&](const QString &name) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setAddress(address++);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *jet = add(QStringLiteral("CO2 jet"));
    Fixture *flame = add(QStringLiteral("Flame bar 1"));
    add(QStringLiteral("Hazer USR"));
    QCoreApplication::processEvents();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QCOMPARE(k->hazards().count(), 3);
    QVERIFY(table->isVisible());
    // The two Bursts, not the hazer; each on this desk's Hazard hold.
    QCOMPARE(table->rowCount(), 3);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("CO2 jet"));
    QCOMPARE(table->item(1, 0)->text(), QStringLiteral("Flame bar 1"));
    // A visible last row says how to add a spotter (UX review).
    QVERIFY(table->item(2, 0)->text().contains(QStringLiteral("Add a spotter")));
    QCOMPARE(table->columnSpan(2, 0), 2);
    auto box = [&](const Fixture *f) {
        return panel.findChild<QComboBox *>(QStringLiteral("deskSpotter%1").arg(f->id()));
    };
    QVERIFY(box(jet) != nullptr && box(flame) != nullptr);
    QCOMPARE(box(jet)->currentText(), DeskSetupPanel::deskHoldText());
    // A name typed gives the jet its spotter.
    box(jet)->setEditText(QStringLiteral("SL pyro"));
    emit box(jet)->lineEdit()->editingFinished();
    QCoreApplication::processEvents();
    QCOMPARE(k->spotterOf(jet->id()), QStringLiteral("SL pyro"));
    QVERIFY(m_doc->isModified());
    // Laid out again: every list offers SL pyro now.
    QTRY_VERIFY(box(flame) != nullptr && box(flame)->findText(QStringLiteral("SL pyro")) >= 0);
    QCOMPARE(box(jet)->currentText(), QStringLiteral("SL pyro"));
    box(flame)->setEditText(QStringLiteral("SR pyro"));
    emit box(flame)->lineEdit()->editingFinished();
    QCoreApplication::processEvents();
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro"), QStringLiteral("SR pyro") }));
    // The Run tab's words: whose phone it is.
    QCOMPARE(k->holdNameFor(flame->id()), QStringLiteral("the SR pyro phone"));

    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (!env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        DeskSetupWindow *w = DeskSetupWindow::open(m_doc, nullptr, true);
        QVERIFY(w != nullptr);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            // The window still fits the screen it is on (less a title bar and a dock).
            QVERIFY2(w->sizeHint().height() <= sz.height() - 100 && w->sizeHint().width() <= sz.width(),
                     qPrintable(QString("%1x%2 does not fit %3x%4").arg(w->sizeHint().width())
                                    .arg(w->sizeHint().height()).arg(sz.width()).arg(sz.height())));
            QCoreApplication::processEvents();
            // The Hazards tab scrolls in this window: the spotters in view.
            if (QScrollArea *scroll = w->findChild<QScrollArea *>(QStringLiteral("deskHazardsScroll")))
                scroll->ensureWidgetVisible(w->panel()->spotterTable());
            QCoreApplication::processEvents();
            QVERIFY(w->grab().save(out.absoluteFilePath(
                QString("desk-setup-spotters-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
        w->close();
    }

    // Back to this desk's Hazard hold: the spotter is gone with its last hazard.
    QTRY_VERIFY(box(flame) != nullptr);
    box(flame)->setCurrentIndex(0);
    emit box(flame)->activated(0);
    QCoreApplication::processEvents();
    QVERIFY(k->spotterOf(flame->id()).isEmpty());
    QCOMPARE(k->spotters(), QStringList({ QStringLiteral("SL pyro") }));
}

void DeskSetup_Test::thePhonesLineTurnsWebAccessOnHere()
{
    QStringList went;
    DeskSetupPanel::setNavigator([&went](const QString &where) { went << where; });
    auto guard = qScopeGuard([]() { DeskSetupPanel::setNavigator(nullptr); });
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    QVERIFY(m_doc->addFixture(jet));
    DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::HazardsOnly);
    panel.resize(1000, 900);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    QCoreApplication::processEvents();
    ShowWebAccess *web = m_doc->webAccess();
    QVERIFY(web != nullptr);
    QVERIFY(!web->isEnabled());
    QLabel *line = panel.findChild<QLabel *>(QStringLiteral("deskSpotterWeb"));
    QPushButton *on = panel.findChild<QPushButton *>(QStringLiteral("deskSpotterWebOn"));
    QPushButton *copy = panel.findChild<QPushButton *>(QStringLiteral("deskSpotterWebCopy"));
    QLabel *pin = panel.findChild<QLabel *>(QStringLiteral("deskSpotterPin"));
    QPushButton *setPin = panel.findChild<QPushButton *>(QStringLiteral("deskSpotterSetPin"));
    QPushButton *settings = panel.findChild<QPushButton *>(QStringLiteral("deskSpotterWebSettings"));
    QVERIFY(line && on && copy && pin && setPin && settings);
    QVERIFY(panel.phonesBox()->isVisible());
    // Off: said, with the button that turns it on.
    QVERIFY2(line->text().contains(QStringLiteral("web access is OFF")), qPrintable(line->text()));
    QVERIFY(on->isVisible());
    QCOMPARE(on->text(), QStringLiteral("Turn On Web Access"));
    QVERIFY(!copy->isVisible());
    QVERIFY(pin->text().startsWith(QStringLiteral("No PIN: anyone on the Wi-Fi can hold")));
    QCOMPARE(setPin->text(), QStringLiteral("Set PIN…"));

    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    auto shots = [&](const QString &what) {
        if (env.isEmpty())
            return;
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        ControlSurfacesPanel hub(m_doc);
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        scroll.setWidget(&hub);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            scroll.resize(sz.width() - 240, sz.height() - 120);
            scroll.show();
            hub.showTab(QStringLiteral("surfacesHazardsPage"));
            QTest::qWait(100);
            if (QWidget *phones = hub.hazardsPanel()->phonesBox())
                scroll.ensureWidgetVisible(phones);
            QCoreApplication::processEvents();
            QVERIFY(scroll.grab().save(out.absoluteFilePath(
                QString("hazards-phones-%1-%2x%3.png").arg(what).arg(sz.width()).arg(sz.height()))));
        }
        scroll.takeWidget();
    };
    shots(QStringLiteral("off"));

    // Turned on here: the show's own setting, reachable from the network.
    on->click();
    QCoreApplication::processEvents();
    QVERIFY(web->isEnabled());
    QVERIFY(web->network());
    QVERIFY(!on->isVisible());
    const QStringList urls = DeskSetupPanel::phoneAddresses(m_doc, web->port(), QStringLiteral("spotter"));
    for (const QString &u : urls)
    {
        QVERIFY2(u.startsWith(QStringLiteral("http://")) && u.endsWith(QStringLiteral(":%1/spotter").arg(web->port())),
                 qPrintable(u));
        QVERIFY(!u.contains(QStringLiteral("127.0.0.1")));
    }
    if (urls.isEmpty())
    {
        // A build host with no network: said so, nothing to copy.
        QVERIFY2(line->text().contains(QStringLiteral("no network")), qPrintable(line->text()));
        QVERIFY(!copy->isVisible());
    }
    else
    {
        QVERIFY2(line->text().contains(urls.first()), qPrintable(line->text()));
        QVERIFY(line->text().contains(QStringLiteral("Phones open")));
        QVERIFY(copy->isVisible());
        copy->click();
        QCOMPARE(QApplication::clipboard()->text(), urls.first());
        QLabel *qr = panel.findChild<QLabel *>(QStringLiteral("deskSpotterQr"));
        QVERIFY(qr != nullptr && qr->isVisible());
        QCOMPARE(qr->property("qrUrl").toString(), urls.first());
    }
    // The PIN: set, said.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    QCoreApplication::processEvents();
    QVERIFY(pin->text().startsWith(QStringLiteral("PIN set")));
    QCOMPARE(setPin->text(), QStringLiteral("Change PIN…"));
    shots(QStringLiteral("on"));
    // Where to go for each.
    setPin->click();
    settings->click();
    QCOMPARE(went, QStringList({ QStringLiteral("pin"), QStringLiteral("web") }));
    // Off again from Connections: the line follows (one source of truth).
    web->setEnabled(false);
    QCoreApplication::processEvents();
    QVERIFY(line->text().contains(QStringLiteral("web access is OFF")));
    QVERIFY(on->isVisible());
}

QTEST_MAIN(DeskSetup_Test)
