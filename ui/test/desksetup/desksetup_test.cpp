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
#include <QtMath>
#include <QScopeGuard>
#include <QDir>

#include "desksetup_test.h"
#include "controlsurfacespanel.h"
#include "showcontrolsyncpage.h"
#include "inputoutputmanager.h"
#include "showtreecontroller.h"
#include "connectionstree.h"
#include "desksetuppanel.h"
#include "controlsurfaceswindow.h"
#include "controlsurfaceboards.h"
#include "surfacemap.h"
#include <QTabWidget>
#include <QTableWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "virtualconsole.h"
#include "showoperate.h"
#include "cuerunner.h"
#include "deskrecord.h"
#include "controlmap.h"
#include "deskchip.h"
#include "footericons.h"
#include "apputil.h"
#include "app.h"
#include "controllearndialog.h"
#include "qlcfile.h"
#include "doc.h"
#include "fixture.h"
#include "outputrulekeeper.h"
#include "showsettingsdialog.h"
#include "hazardlimitsdialog.h"
#include "lengthspinbox.h"
#include "hazardsettingspage.h"
#include "crewsettingspage.h"
#include "crewcalls.h"
#include "phoneqrsheet.h"
#include "phonesheetdialog.h"
#include <QTextDocument>
#include <memory>
#include <QDoubleSpinBox>
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "fixturerest.h"
#include "measurementunits.h"
#include "lengthspinbox.h"
#include "showwebaccess.h"
#include "networkroute.h"
#include <QPrinter>
#include <QPainter>
#include <QImage>
#include <QFile>
#include "fixturegroup.h"
#include "qlcpalette.h"
#include <QApplication>
#include <QListWidget>
#include <QMenu>
#include <QScreen>
#include <QToolButton>
#include <QScopeGuard>
#include <QShortcut>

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
    DeskSetupPanel::setReplaceAsker(nullptr);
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

/* The owner, 2026-12-22: the footer said "USB2.0-MIDI Port 1 not connected" and
   nothing said which key was on it, nor let it be taken off. */
void DeskSetup_Test::aKeyOnADeviceGoneIsNamedAndCleared()
{
    D *desk = m_doc->deskRecord();
    DeskChip chip(m_doc);
    QSignalSpy setUp(&chip, &DeskChip::setUpRequested);
    D::Binding hold;
    hold.identity = QStringLiteral("midi:USB2.0-MIDI Port 1");
    hold.device = QStringLiteral("USB2.0-MIDI Port 1");
    hold.plugin = QStringLiteral("MIDI");
    hold.channel = 60;
    hold.control = QStringLiteral("Note 60");
    QVERIFY(desk->setBinding(D::HazardHold, hold));
    QCOMPARE(desk->state(D::HazardHold), D::NotConnected);
    QCOMPARE(chip.colour(), DeskChip::Amber);
    QCOMPARE(chip.text(), QStringLiteral("Desk: Hazard hold on USB2.0-MIDI Port 1 not connected"));
    QVERIFY2(chip.toolTip().contains(QStringLiteral("▸ GO, STOP and Hazards.")), qPrintable(chip.toolTip()));
    chip.click();
    QCOMPARE(setUp.count(), 1);
    QCOMPARE(setUp.last().first().toBool(), true);
    // The show has a hazard it is for: red, before any other warning.
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    QVERIFY(m_doc->addFixture(jet));
    QTRY_COMPARE(chip.colour(), DeskChip::HazardDead);
    QCOMPARE(chip.text(), QStringLiteral("Hazard hold can't be pressed"));
    QVERIFY(!chip.isHidden());
    QVERIFY2(chip.toolTip().contains(QStringLiteral("USB2.0-MIDI Port 1 is not connected")), qPrintable(chip.toolTip()));
    chip.click();
    QCOMPARE(setUp.count(), 2);
    QCOMPARE(setUp.last().first().toBool(), true);
    // The Run tab's Hazards box says it too.
    {
        CueRunner run(m_doc, CueRunner::Full);
        QLabel *dead = run.findChild<QLabel *>(QStringLiteral("crHazardDead"));
        QVERIFY(dead != nullptr);
        QVERIFY(!dead->isHidden());
        QVERIFY2(dead->text().contains(QStringLiteral("Hazard hold can't be pressed: USB2.0-MIDI Port 1 is not connected")),
                 qPrintable(dead->text()));
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!shots.isEmpty())
        {
            QVERIFY(QDir().mkpath(shots));
            run.resize(1000, 700);
            run.show();
            ControlSurfacesWindow win(m_doc);
            win.resize(900, 560);
            win.show();
            win.showTab(ControlSurfacesWindow::HazardsTab);
            QTest::qWait(300);
            QVERIFY(run.grab().save(shots + QStringLiteral("/hazard-key-run-tab.png")));
            QVERIFY(win.grab().save(shots + QStringLiteral("/hazard-key-clear.png")));
            chip.adjustSize();
            QVERIFY(chip.grab().save(shots + QStringLiteral("/hazard-key-footer.png")));
        }
        QVERIFY(desk->clear(D::HazardHold));
        QVERIFY(dead->isHidden());
        QCOMPARE(chip.colour(), DeskChip::Hidden);
        QVERIFY(desk->setBinding(D::HazardHold, hold));
    }
    QVERIFY(m_doc->deleteFixture(jet->id()));
    QTRY_COMPARE(chip.colour(), DeskChip::Amber);
    // Two keys on it: one warning, counted.
    D::Binding kill = hold;
    kill.channel = 61;
    QVERIFY(desk->setBinding(D::HazardKill, kill));
    QCOMPARE(chip.text(), QStringLiteral("Desk: 2 keys on USB2.0-MIDI Port 1 not connected"));
    QVERIFY(desk->clear(D::HazardKill));

    // Clear, on the Hazards page: the warning goes at once, kept so in the settings.
    DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::HazardsOnly);
    panel.show();
    QPushButton *clear = panel.clearButton(D::HazardHold);
    QVERIFY(!clear->isHidden());
    QCOMPARE(clear->text(), QStringLiteral("Clear"));
    QVERIFY2(panel.clearButton(D::HazardArm)->isHidden(), "Clear offered on a key that is not set");
    clear->click();
    QVERIFY(!desk->isSet(D::HazardHold));
    QCOMPARE(chip.colour(), DeskChip::Hidden);
    QVERIFY(!D(m_doc).isSet(D::HazardHold));
    // Undo, in its place.
    QCOMPARE(clear->text(), QStringLiteral("Undo"));
    clear->click();
    QCOMPARE(desk->binding(D::HazardHold), hold);
    QCOMPARE(chip.colour(), DeskChip::Amber);
    QCOMPARE(clear->text(), QStringLiteral("Clear"));
    // Another key given that control since: no Undo that would share it.
    clear->click();
    QVERIFY(desk->setBinding(D::HazardKill, hold));
    QVERIFY(clear->isHidden());
    QVERIFY(desk->clear(D::HazardKill));
    // Nor once the page is left.
    QVERIFY(!clear->isHidden());
    panel.hide();
    panel.show();
    QVERIFY(clear->isHidden());

    // GO's warning opens Desk Roles; the show's PIN guards Clear.
    learnGo();
    QVERIFY(desk->setOn(D::Go, false));
    chip.click();
    QCOMPARE(setUp.last().first().toBool(), false);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("1234")));
    bool answer = false;
    DeskSetupPanel::setPinAsker([&answer](QWidget *, const QString &) { return answer; });
    panel.clearButton(D::Go)->click();
    QVERIFY(desk->isSet(D::Go));
    answer = true;
    panel.clearButton(D::Go)->click();
    QVERIFY(!desk->isSet(D::Go));
    QVERIFY2(desk->isLocked(), "the PIN stayed open after Clear");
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

/* Import… replaced the whole desk without a word: the show Mac's GO on its
   own board went for another computer's. It names what goes, and asks. */
void DeskSetup_Test::anImportOverASetDeskAsksFirst()
{
    learnGo();
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("other.qlcdesk"));
    DeskSetupPanel::setFileAsker([&](QWidget *, bool) { return file; });
    QStringList asked;
    bool answer = false;
    int asks = 0;
    DeskSetupPanel::setReplaceAsker([&](QWidget *, const QStringList &lines) {
        ++asks;
        asked = lines;
        return answer;
    });
    D *desk = m_doc->deskRecord();
    DeskSetupPanel panel(m_doc);
    // Another computer's: GO is somewhere else.
    const D::Binding mine = desk->binding(D::Go);
    D::Binding theirs = mine;
    theirs.identity = QStringLiteral("midi:X-Touch One");
    theirs.device = QStringLiteral("X-Touch One");
    theirs.channel = 222;
    theirs.control = QStringLiteral("Play");
    QVERIFY(desk->setBinding(D::Go, theirs));
    panel.exportButton()->click();
    // Its own file back: nothing goes, nothing is asked.
    panel.importButton()->click();
    QCOMPARE(asks, 0);
    QVERIFY(desk->setBinding(D::Go, mine));

    panel.importButton()->click();
    QCOMPARE(asks, 1);
    QCOMPARE(asked.count(), 1);
    QVERIFY2(asked.first().startsWith(D::roleName(D::Go)) && asked.first().contains(mine.device)
                 && asked.first().contains(QStringLiteral("becomes Play on X-Touch One")), qPrintable(asked.first()));
    QVERIFY2(desk->binding(D::Go) == mine, "a cancelled import replaced GO");
    answer = true;
    panel.importButton()->click();
    QCOMPARE(asks, 2);
    QVERIFY(desk->binding(D::Go) == theirs);

    // A role the file leaves out goes too, and is said.
    QVERIFY(desk->clear(D::Go));
    panel.refresh();
    QVERIFY(desk->setBinding(D::Back, mine));
    panel.importButton()->click();
    QCOMPARE(asks, 3);
    QVERIFY2(asked.first().contains(QStringLiteral("the file has none")), qPrintable(asked.join(QLatin1Char('|'))));
    // Not a desk file: said as before, nothing asked, nothing changed.
    QFile bad(file);
    QVERIFY(bad.open(QIODevice::WriteOnly | QIODevice::Truncate));
    bad.write("<Other/>");
    bad.close();
    panel.importButton()->click();
    QCOMPARE(asks, 3);
    QVERIFY(desk->binding(D::Go) == theirs);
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
    // The Programmer chip's red, lightened or darkened to read on each theme's
    // footer: still red, never pink or brown, and no neighbour's amber.
    QVERIFY2(chip.property("chipSheet").toString().contains("#e60000"), qPrintable(chip.styleSheet()));
    const QPalette before = QApplication::palette();
    auto back = qScopeGuard([before]() { QApplication::setPalette(before); });
    auto lum = [](const QColor &c) {
        auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    for (const char *page : { "#ffffff", "#1e1e1e" })                   // macOS in Light, in Dark
        for (const auto &t : App::themeChoices())
        {
            QPalette mac = before;
            mac.setColor(QPalette::Window, QColor(page));
            mac.setColor(QPalette::Base, QColor(page));
            QApplication::setPalette(App::themePalette(t.first, mac));
            FooterChips::setStyle(&chip, chip.property("chipSheet").toString());
            const QColor fill = QApplication::palette().color(QPalette::Window);
            const QColor red(chip.styleSheet().section("color: ", 1).left(7));
            const QByteArray said = QStringLiteral("%1 on %2: %3").arg(t.second, fill.name(), red.name()).toUtf8();
            QVERIFY2(red.isValid(), said.constData());
            QVERIFY2(qMin(red.hslHue(), 360 - red.hslHue()) <= 3, said.constData());
            QVERIFY2(red.hslSaturationF() >= 0.9 && red.hsvSaturationF() >= 0.5 && red.valueF() >= 0.6, said.constData());
            QVERIFY2((qMax(lum(red), lum(fill)) + 0.05) / (qMin(lum(red), lum(fill)) + 0.05) >= 4.5, said.constData());
            for (const char *amber : { "#a06000", "#d08000", "#b9770e", "#d08020" })    // the footer's, as written
                QVERIFY2(AppUtil::readableColor(QColor(amber), fill, fill).hslHue() >= 25, said.constData());
        }
    // Unplugged altogether: amber (Patch It can't help), at once.
    m_stub->m_lineNames = QStringList() << QStringLiteral("nanoKONTROL2");
    desk->rebind();
    QCOMPARE(chip.colour(), DeskChip::Amber);
    QCOMPARE(chip.text(), QStringLiteral("Desk: GO on APC MINI not connected"));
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
    ControlSurfacesWindow win(m_doc);
    DeskSetupPanel *desk = win.rolesPanel();
    QVERIFY(desk != nullptr);
    QVERIFY(win.isAncestorOf(desk));
    win.showTab(ControlSurfacesWindow::DeskRolesTab);
    QVERIFY(win.tabs()->currentWidget()->isAncestorOf(desk));   // Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards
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
        // The desk and the hazard keys moved to Control ▸ Control Surfaces….
        QCOMPARE(names, QStringList() << "Map" << "Board Options" << "Triggers and Jobs");
        // The board's map is first, and what opens.
        QCOMPARE(tabs->currentIndex(), 0);
        QCOMPARE(tabs->currentWidget()->objectName(), QStringLiteral("surfacesMapPage"));
        QVERIFY(hub.surfaceMaps()->parentWidget() == tabs->widget(0));
        // Each control is on the tab its name says.
        QVERIFY(tabs->widget(1)->isAncestorOf(hub.findChild<QLabel *>("surfaceFeedbackWhat")));
        QVERIFY(tabs->widget(2)->isAncestorOf(hub.findChild<QLabel *>("surfaceEmergencyStopWhat")));
        QVERIFY(tabs->widget(2)->isAncestorOf(hub.findChild<QLabel *>("surfaceCollisionsWhat")));
        QVERIFY(hub.findChildren<DeskSetupPanel *>().isEmpty());
        hub.showTab(QStringLiteral("surfacesJobsPage"));
        QCOMPARE(tabs->currentIndex(), 2);
    }
    // Remembered (by the page's name): the next page opens on it.
    ControlSurfacesPanel again(m_doc);
    QCOMPARE(again.tabs()->currentIndex(), 2);
    QSettings().remove(QStringLiteral("controlSurfaces"));
}

void DeskSetup_Test::theHazardsTabIsAlwaysThere()
{
    QSettings().remove(QStringLiteral("controlSurfaces"));
    ControlSurfacesWindow hub(m_doc);
    hub.show();
    hub.showTab(ControlSurfacesWindow::HazardsTab);
    QCoreApplication::processEvents();
    DeskSetupPanel *h = hub.hazardsPanel();
    QVERIFY(!h->hazardRowsShown());
    QVERIFY(h->isVisible());
    for (D::Role r : { D::HazardHold, D::HazardArm, D::HazardKill })
        QVERIFY(h->learnButton(r)->isVisible());
    QVERIFY(h->noHazardsLine()->isVisible());
    QVERIFY(h->noHazardsLine()->text().contains("Fixtures tab"));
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
    QSettings().remove(QStringLiteral("controlSurfacesWindow"));
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr);
    QVERIFY(w != nullptr);
    QVERIFY(w->isVisible());
    QVERIFY(!w->isModal());
    QCOMPARE(w->windowTitle(), QStringLiteral("Control Surfaces"));
    QTabWidget *tabs = w->tabs();
    // With no board yet it opens on All Surfaces.
    QCOMPARE(w->boards()->place(), ControlSurfaceBoards::AllSurfaces);
    QVERIFY(tabs->isVisible());
    QCOMPARE(tabs->count(), 3);
    QCOMPARE(tabs->tabText(0), QStringLiteral("GO, STOP and Hazards"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Control Map"));
    QCOMPARE(tabs->tabText(2), QStringLiteral("Options"));
    w->showTab(ControlSurfacesWindow::DeskRolesTab);
    QVERIFY(w->rolesPanel()->exportButton()->isVisible());
    QVERIFY(w->hazardsPanel()->isVisible());        // GO, STOP and the hazard keys on one page
    // Opened again on the Hazards tab: the same window.
    QCOMPARE(ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::HazardsTab), w);
    QCOMPARE(tabs->currentIndex(), 0);
    QScrollArea *page = w->findChild<QScrollArea *>(QStringLiteral("controlSurfacesRolesScroll"));
    QVERIFY(page != nullptr);
    QVERIFY(!w->hazardsPanel()->visibleRegion().isEmpty());
    // Connections' own button opens it.
    w->close();
    QCoreApplication::processEvents();
    ControlSurfacesPanel hub(m_doc);
    hub.show();
    QVERIFY(hub.findChild<QPushButton *>("surfacesDeskSetUp") == nullptr);    // Desk Set-Up is gone
    QPushButton *b = hub.findChild<QPushButton *>("surfacesControlSurfaces");
    QVERIFY(b != nullptr);
    QCOMPARE(b->text(), QString::fromUtf8("Control Surfaces…"));
    b->click();
    ControlSurfacesWindow *again = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (ControlSurfacesWindow *d = qobject_cast<ControlSurfacesWindow *>(top))
            if (d->isVisible())
                again = d;
    QVERIFY(again != nullptr);
    again->close();
    QCoreApplication::processEvents();
    QSettings().remove(QStringLiteral("controlSurfacesWindow"));
}

void DeskSetup_Test::deskSetUpWindowShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    D *desk = m_doc->deskRecord();
    // STOP and GO set, so GO, STOP and Hazards has rows to show beside Export…/Import….
    QVERIFY(desk->learn(D::Stop));
    send(0, 200, 127);
    send(0, 200, 0);
    send(0, 200, 127);
    send(0, 200, 0);
    QVERIFY(desk->learn(D::Go));
    send(0, 202, 127);
    send(0, 202, 0);
    QTest::qWait(150);
    ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr);
    QVERIFY(w != nullptr);
    const QList<QPair<ControlSurfacesWindow::Tab, const char *>> places = {
        { ControlSurfacesWindow::BoardsTab, "boards" }, { ControlSurfacesWindow::ControlMapTab, "map" },
        { ControlSurfacesWindow::OptionsTab, "options" }, { ControlSurfacesWindow::DeskRolesTab, "roles" },
        { ControlSurfacesWindow::HazardsTab, "hazards" } };
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        // The window must fit the screen it is on (less a title bar and a dock).
        QVERIFY2(w->sizeHint().height() <= sz.height() - 100 && w->sizeHint().width() <= sz.width(),
                 qPrintable(QString("%1x%2 does not fit %3x%4").arg(w->sizeHint().width())
                                .arg(w->sizeHint().height()).arg(sz.width()).arg(sz.height())));
        w->resize(qMin(sz.width() - 100, 1100), qMin(sz.height() - 110, 760));
        for (const auto &place : places)
        {
            w->showTab(place.first);
            QCoreApplication::processEvents();
            QVERIFY(w->grab().save(out.absoluteFilePath(QString("control-surfaces-window-%1-%2x%3.png")
                                       .arg(place.second).arg(sz.width()).arg(sz.height()))));
        }
    }
    w->showTab(ControlSurfacesWindow::DeskRolesTab);
    QVERIFY(w->rolesPanel()->exportButton()->isVisibleTo(w->rolesPanel()));
    QVERIFY(w->rolesPanel()->importButton()->isVisibleTo(w->rolesPanel()));
    w->close();
    // Connections ▸ Devices ▸ Control surfaces: the mappings, with the way to the window.
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        QScrollArea scroll;
        scroll.setWidgetResizable(true);
        ControlSurfacesPanel *hub = new ControlSurfacesPanel(m_doc, nullptr, ControlSurfacesPanel::Pointer);
        scroll.setWidget(hub);
        scroll.resize(sz.width() - 240, sz.height() - 120);
        scroll.show();
        QTest::qWait(150);
        QVERIFY(scroll.grab().save(out.absoluteFilePath(QString("hub-link-%1x%2.png").arg(sz.width()).arg(sz.height()))));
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
                for (const QString &page : { QStringLiteral("surfacesOptionsPage"), QStringLiteral("surfacesJobsPage") })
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

void DeskSetup_Test::deskSetUpKeepsOnlyThisComputersKeys()
{
    DeskSetupPanel panel(m_doc, nullptr, DeskSetupPanel::HazardsOnly);
    panel.resize(900, 700);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    m_doc->addFixture(jet);
    QCoreApplication::processEvents();
    // No spotter table, no spotter box: only the keys and the way to the show's.
    QVERIFY(panel.findChild<QTableWidget *>() == nullptr);
    QVERIFY(panel.findChildren<QComboBox *>().isEmpty());
    QVERIFY(panel.learnButton(D::HazardHold)->isVisible());
    QVERIFY(panel.learnButton(D::HazardArm)->isVisible());
    QVERIFY(panel.learnButton(D::HazardKill)->isVisible());
    QLabel *head = panel.findChild<QLabel *>(QStringLiteral("deskHazardHead"));
    QVERIFY(head != nullptr && head->text().contains(QStringLiteral("this computer's keys")));
    QPushButton *open = panel.openSpottersButton();
    QVERIFY(open != nullptr && open->isVisible());
    QCOMPARE(open->text(), QStringLiteral("Open the Show's Spotters…"));
    // It opens Hazards & Crew on its Hazards tab.
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    open->click();
    ShowSettingsDialog *dlg = nullptr;
    QTRY_VERIFY((dlg = []() -> ShowSettingsDialog * {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (ShowSettingsDialog *d = qobject_cast<ShowSettingsDialog *>(w))
                if (d->isVisible())
                    return d;
        return nullptr;
    }()) != nullptr);
    QCOMPARE(dlg->tabs()->currentIndex(), int(ShowSettingsDialog::Hazards));
    QVERIFY(dlg->hazardsPage()->chip(jet->id(), OutputRuleKeeper::kBoardOperator) != nullptr);
    dlg->close();

    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (!env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        ControlSurfacesWindow *w = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::HazardsTab);
        QVERIFY(w != nullptr);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            // The window still fits the screen it is on (less a title bar and a dock).
            QVERIFY2(w->sizeHint().height() <= sz.height() - 100 && w->sizeHint().width() <= sz.width(),
                     qPrintable(QString("%1x%2 does not fit %3x%4").arg(w->sizeHint().width())
                                    .arg(w->sizeHint().height()).arg(sz.width()).arg(sz.height())));
            QCoreApplication::processEvents();
            if (QScrollArea *scroll = w->findChild<QScrollArea *>(QStringLiteral("controlSurfacesRolesScroll")))
                scroll->ensureWidgetVisible(w->hazardsPanel()->openSpottersButton());
            QCoreApplication::processEvents();
            QVERIFY(w->grab().save(out.absoluteFilePath(
                QString("desk-setup-spotters-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
        w->close();
    }
}

void DeskSetup_Test::theCrewTabNamesStationsAndShowsTheirQrs()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20"), QStringLiteral("172.18.2.10") },
                                   { QStringLiteral("172.18.2.0/24") });
    ShowWebAccess *web = m_doc->webAccess();
    CrewCalls *crew = m_doc->crewCalls();
    QVERIFY(!web->isEnabled());

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
    dlg.resize(1000, 640);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QCOMPARE(dlg.tabs()->tabText(dlg.tabs()->currentIndex()), QStringLiteral("Crew"));
    QCOMPARE(dlg.property("helpTopic").toString(), QStringLiteral("show-control.md#crew-calls"));
    CrewSettingsPage *page = dlg.crewPage();
    QVERIFY(page != nullptr);
    // No crew PIN: said in words, on the page, whatever the show's PIN.
    QVERIFY2(page->statusLabel()->text().contains(QStringLiteral("Set a crew PIN so phones can join")),
             qPrintable(page->statusLabel()->text()));
    QCOMPARE(page->setPinButton()->text(), QStringLiteral("Set Crew PIN…"));
    QVERIFY(!page->removePinButton()->isVisible());
    // Set Crew PIN… asks twice (4-8 digits), as the show's Set PIN… does.
    ShowSettingsDialog::testAnswers() << QStringLiteral("4321") << QStringLiteral("4321");
    page->setPinButton()->click();
    QVERIFY2(page->statusLabel()->text().contains(QStringLiteral("Crew PIN: set")), qPrintable(page->statusLabel()->text()));
    QCOMPARE(page->setPinButton()->text(), QStringLiteral("Change Crew PIN…"));
    QVERIFY(!m_doc->operateSettings()->hasPin());              // never the show's PIN
    QVERIFY(page->startWebButton()->isVisible());

    QVERIFY(page->addStation(QStringLiteral("House")));
    QVERIFY(page->addStation(QStringLiteral("Fly rail")));
    QVERIFY(!page->addStation(QStringLiteral("house")));          // a name once, any case
    QVERIFY(page->messageLine()->text().contains(QStringLiteral("already")));
    QCOMPARE(page->stationList()->count(), 3);                   // and the stage manager's
    QVERIFY(page->stationList()->item(0)->text().startsWith(QStringLiteral("House")));
    // In the show at once (no Apply): its QR is drawn there and then.
    QPushButton *apply = dlg.findChild<QPushButton *>(QStringLiteral("showSettingsApply"));
    QCOMPARE(crew->stations().count(), 2);
    QVERIFY(crew->checkPin(QStringLiteral("4321")));
    QVERIFY(!m_doc->operateSettings()->hasPin());
    // The first station started web access: the show network only whenever it is there (Q437).
    QVERIFY(web->isEnabled() && web->network());
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QVERIFY2(page->statusLabel()->text().contains(QStringLiteral("Reachable from the show network only (172.18.2.0/24)")),
             qPrintable(page->statusLabel()->text()));
    // Away from the rig (the house Wi-Fi only): every network, for testing, said so.
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, { QStringLiteral("172.18.2.0/24") });
    web->setStatus(ShowWebAccess::Running, QStringLiteral("http://<this computer's address>:9999/"));
    QVERIFY2(page->statusLabel()->text().contains(QStringLiteral("No show network: reachable from every network, "
                                                                  "for testing")),
             qPrintable(page->statusLabel()->text()));
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20"), QStringLiteral("172.18.2.10") },
                                   { QStringLiteral("172.18.2.0/24") });
    web->setStatus(ShowWebAccess::Off, QString());
    page->stationList()->setCurrentRow(0);
    QVERIFY(!page->qrLabel()->pixmap().isNull());
    const quint32 house = crew->stations().first().id;
    const QString link = page->stationLink(house);
    QVERIFY2(link.startsWith(QStringLiteral("http://172.18.2.10:")), qPrintable(link));
    QVERIFY(link.contains(QStringLiteral("/crew?w=")) && link.contains(QStringLiteral("&c=%1&t=").arg(house)));
    QVERIFY(page->qrCaption()->text().contains(QStringLiteral("House")));
    QVERIFY(page->stationList()->item(0)->text().contains(QStringLiteral("phone: none")));
    crew->setPhones({ house });
    QTRY_VERIFY(page->stationList()->item(0)->text().contains(QStringLiteral("phone: connected")));

    // Rename keeps the station (its id, its QR); New QR changes the card.
    const QString token = crew->plan().stations.first().token;
    QVERIFY(page->renameStation(house, QStringLiteral("House lights")));
    QVERIFY(page->reissue(house));
    // All networks chosen since: crew phones on, so the Apply moves it to the show network when there (Q437 review).
    web->setReach(ShowWebAccess::AllNetworks);
    apply->click();
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QCOMPARE(crew->stationName(house), QStringLiteral("House lights"));
    QVERIFY(crew->plan().stations.first().token != token);

    if (const QByteArray env = qgetenv("QLC_SHOT_DIR"); !env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        page->stationList()->setCurrentRow(0);
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            dlg.resize(sz.width() - 24, sz.height() - 100);
            QCoreApplication::processEvents();
            QVERIFY(dlg.grab().save(out.absoluteFilePath(
                QString("show-settings-crew-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
    }
    dlg.close();

    // Running the show: the tab reads, nothing changes.
    m_doc->setMode(Doc::Operate);
    ShowSettingsDialog ro(m_doc, nullptr, ShowSettingsDialog::Crew);
    QCOMPARE(ro.tabs()->tabText(ro.tabs()->currentIndex()), QStringLiteral("Crew"));
    QVERIFY(!ro.crewPage()->addStation(QStringLiteral("Spot 1")));
    m_doc->setMode(Doc::Design);
}

/* Hazards & Crew, grabbed at the sizes the UX review asks for, as <name>-<w>x<h>.png */
static void shootDialog(QWidget *dlg, const QString &name)
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        return;
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        dlg->resize(sz.width() - 24, sz.height() - 100);
        QCoreApplication::processEvents();
        QVERIFY(dlg->grab().save(out.absoluteFilePath(QString("%1-%2x%3.png").arg(name).arg(sz.width())
                                                          .arg(sz.height()))));
    }
}

/* Picked in Settings ▸ Web Pages (settingswindow_test); Hazards & Crew says it and uses it. */
void DeskSetup_Test::theCrewAndHazardsPagesUseThePhonesNetwork()
{
    using LA = NetworkRoute::LocalAddress;
    // The show host: the house Wi-Fi, the rig network, and the crew VLAN on a NIC of its own.
    QList<LA> list = {
        { QStringLiteral("en0"), QHostAddress(QStringLiteral("192.168.1.20")), 24 },
        { QStringLiteral("vlan0"), QHostAddress(QStringLiteral("172.18.2.10")), 24 },
        { QStringLiteral("en9"), QHostAddress(QStringLiteral("172.16.0.5")), 12 },     // overlaps the rig's network
        { QStringLiteral("en7"), QHostAddress(QStringLiteral("10.20.0.1")), 24 },
    };
    NetworkRoute::setResolverForTest([&list]() { return list; }, [](const QHostAddress &) {
        return QHostAddress(QStringLiteral("192.168.1.20"));
    });
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([this]() {
        ShowSettingsDialog::setTestMode(false);
        NetworkRoute::setResolverForTest(nullptr, nullptr);
        m_doc->inputOutputMap()->setRigNetworks(QStringList());
    });
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("172.18.2.0/24") });
    ShowWebAccess *web = m_doc->webAccess();
    // A crew station and a spotter on their phones, in the show.
    CrewCalls *crew = m_doc->crewCalls();
    CrewCalls::Plan cp = crew->plan();
    const quint32 house = cp.add(QStringLiteral("House"));
    crew->setPlan(cp);
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    m_doc->addFixture(jet);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(sl != OutputRuleKeeper::kNoSpotter);
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    web->turnOnForPhones();
    QVERIFY(web->crewNetwork().isEmpty());

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
    dlg.resize(1000, 640);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    CrewSettingsPage *page = dlg.crewPage();
    // Automatic (a show that never set one): the QRs on the show network, as before.
    QVERIFY2(page->stationLink(house).startsWith(QStringLiteral("http://172.18.2.10:")), qPrintable(page->stationLink(house)));
    // A network that overlaps the show's is refused: every console page from it would be a phone's.
    QVERIFY(!web->setCrewNetwork(QStringLiteral("172.16.0.0/12")));
    // The show network itself (or one inside it) neither: its phones would get every page.
    QVERIFY(!web->setCrewNetwork(QStringLiteral("172.18.2.0/24")));
    QVERIFY(!web->setCrewNetwork(QStringLiteral("172.18.2.0/26")));

    // Picked, with this window open: said and used at once, nothing here to apply.
    QVERIFY(web->setCrewNetwork(QStringLiteral("10.20.0.0/24")));
    QVERIFY(!page->changed());
    // The crew's QR and its caption on the crew network's address.
    page->stationList()->setCurrentRow(0);
    QVERIFY2(page->stationLink(house).startsWith(QStringLiteral("http://10.20.0.1:")), qPrintable(page->stationLink(house)));
    QVERIFY(!page->qrLabel()->pixmap().isNull());
    QVERIFY2(page->qrCaption()->text().contains(QStringLiteral("http://10.20.0.1:")), qPrintable(page->qrCaption()->text()));
    QVERIFY2(page->statusLabel()->text().contains(QStringLiteral("Phones' network: 10.20.0.0/24")),
             qPrintable(page->statusLabel()->text()));
    shootDialog(&dlg, QStringLiteral("crew-network-crew"));

    // The Hazards tab: the spotters use it too; it says where it is set, with no control of its own.
    dlg.tabs()->setCurrentIndex(ShowSettingsDialog::Hazards);
    HazardSettingsPage *hz = dlg.hazardsPage();
    QVERIFY2(hz->phonesStatus()->text().contains(QStringLiteral("Set in Settings ▸ Web Pages")), qPrintable(hz->phonesStatus()->text()));
    QVERIFY(hz->addressPicker()->isHidden());
    QVERIFY2(hz->spotterAddress().startsWith(QStringLiteral("http://10.20.0.1:")), qPrintable(hz->spotterAddress()));
    for (int i = 0; i < hz->spotterList()->count(); ++i)
        if (hz->spotterList()->item(i)->data(Qt::UserRole).toUInt() == sl)
            hz->spotterList()->setCurrentRow(i);
    QVERIFY(hz->qrLive(sl));
    QVERIFY(!hz->qrLabel()->pixmap().isNull());
    QVERIFY2(hz->qrCaption()->text().contains(QStringLiteral("http://10.20.0.1:")), qPrintable(hz->qrCaption()->text()));
    shootDialog(&dlg, QStringLiteral("crew-network-hazards"));

    // The cable out (or another computer): said plainly, and no QR for an address no phone can reach.
    list.removeLast();
    web->checkCrewNetwork();
    const QString gone = QStringLiteral("The crew network 10.20.0.0/24 is not on this computer");
    QVERIFY2(hz->phonesStatus()->text().contains(gone), qPrintable(hz->phonesStatus()->text()));
    QVERIFY(hz->spotterAddress().isEmpty());
    QVERIFY(hz->qrLabel()->pixmap().isNull());
    QVERIFY2(hz->qrCaption()->text().contains(QStringLiteral("No QR")), qPrintable(hz->qrCaption()->text()));
    // Print Sheets… prints none of them, and says why (no dead card).
    QVERIFY2(dlg.printQrCodes().contains(QStringLiteral("10.20.0.0/24 is not on this computer")),
             qPrintable(dlg.printQrCodes()));
    QVERIFY(!hz->newQrButton()->isEnabled());              // nor a new QR no phone could scan
    shootDialog(&dlg, QStringLiteral("crew-network-hazards-absent"));
    dlg.tabs()->setCurrentIndex(ShowSettingsDialog::Crew);
    QVERIFY2(page->statusLabel()->text().contains(gone), qPrintable(page->statusLabel()->text()));
    QVERIFY2(page->statusLabel()->text().contains(QStringLiteral("Pick another network in Settings ▸ Web Pages.")),
             qPrintable(page->statusLabel()->text()));
    QVERIFY(page->stationLink(house).isEmpty());
    QVERIFY(page->qrLabel()->pixmap().isNull());
    QVERIFY2(page->qrCaption()->text().contains(QStringLiteral("No QR")), qPrintable(page->qrCaption()->text()));
    QCOMPARE(web->crewNetwork(), QStringLiteral("10.20.0.0/24"));      // still the show's pick
    shootDialog(&dlg, QStringLiteral("crew-network-crew-absent"));

    // Automatic again: as before.
    QVERIFY(web->setCrewNetwork(QString()));
    QVERIFY2(page->stationLink(house).startsWith(QStringLiteral("http://172.18.2.10:")), qPrintable(page->stationLink(house)));
    const QString everyPhone = QStringLiteral("every phone on any network gets every page");
    QVERIFY2(!page->statusLabel()->text().contains(everyPhone), qPrintable(page->statusLabel()->text()));
    // Off the show network with no crew network: every network, for testing -- and every page to
    // every phone, which the tab says (with the way to keep the crew's phones to their pages).
    m_doc->inputOutputMap()->setRigNetworks({ QStringLiteral("192.0.2.0/24") });
    QVERIFY(web->testingOnAllNetworks());
    emit web->statusChanged();
    QVERIFY2(page->statusLabel()->text().contains(everyPhone), qPrintable(page->statusLabel()->text()));
    shootDialog(&dlg, QStringLiteral("crew-network-crew-everyphone"));
    dlg.close();
}

void DeskSetup_Test::thePhonePathIsOneTick()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        PhoneQrSheet::setPrintAsker(nullptr);
        PhoneSheetDialog::setRunner(nullptr);
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    /* The host's own networks never decide what is asserted (safety review S5): this computer is on
       the show network (172.18.2.x) and on the house Wi-Fi (192.168.1.x). */
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20"), QStringLiteral("172.18.2.10") },
                                   { QStringLiteral("172.18.2.0/24") });
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    m_doc->addFixture(jet);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QCOMPARE(k->hazards().count(), 1);
    ShowWebAccess *web = m_doc->webAccess();
    QCOMPARE(web->reach(), ShowWebAccess::AllNetworks);
    QVERIFY(!web->isEnabled() && !web->network());
    QVERIFY(!m_doc->operateSettings()->hasPin());

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
    dlg.resize(1000, 640);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    HazardSettingsPage *page = dlg.hazardsPage();
    QCheckBox *tick = page->phonesCheck();
    QVERIFY(tick != nullptr);
    QCOMPARE(tick->text(), QStringLiteral("Spotters use their phones"));
    QVERIFY(!tick->isChecked());

    // No PIN and none given (Cancel): refused, said, the box back off. Never just a warning.
    tick->click();
    QVERIFY(!tick->isChecked());
    QVERIFY(!page->phones());
    QVERIFY2(page->messageLine()->text().contains(QStringLiteral("needs a PIN")),
             qPrintable(page->messageLine()->text()));
    QVERIFY(!page->setPhones(true));
    QVERIFY(!page->changed());
    // A PIN of the wrong shape is asked again, then given: the tick holds.
    ShowSettingsDialog::testAnswers() << QStringLiteral("12") << QStringLiteral("4321") << QStringLiteral("4321");
    tick->click();
    QVERIFY(tick->isChecked());
    QVERIFY(page->phones());
    QVERIFY(dlg.pinWillBeSet());
    /* In the show at once, no Apply: the PIN, the phones, web access on and
       reachable (the show network whenever it is there: the page and the
       PIN go over plain http; board Q437), each its own step. */
    QVERIFY(m_doc->operateSettings()->hasPin());
    QVERIFY(k->spotterPhones());
    QVERIFY(web->isEnabled() && web->network());
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QVERIFY(!page->changed() && !page->pending());
    QCOMPARE(dlg.liveSteps(), QStringList({ QStringLiteral("Set PIN"), QStringLiteral("Spotters use their phones") }));
    QVERIFY(!page->phonesNote()->text().contains(QStringLiteral("Pending")));
    QVERIFY(page->printButton()->isVisible() && page->printButton()->isEnabled());

    QVERIFY(page->addSpotter(QStringLiteral("SL pyro")));
    QVERIFY(page->addSpotter(QStringLiteral("SR pyro")));
    quint32 sl = OutputRuleKeeper::kNoSpotter;
    for (const OutputRuleKeeper::Spotter &p : page->plan().people)
        if (p.name == QLatin1String("SL pyro"))
            sl = p.id;
    for (int i = 0; i < page->spotterList()->count(); ++i)
        QVERIFY2(page->spotterList()->item(i)->icon().isNull(), "the list is plain names");
    QVERIFY(!page->qrLabel()->pixmap().isNull());      // SR pyro, just added: their QR works at once
    if (const QByteArray env = qgetenv("QLC_SHOT_DIR"); !env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            dlg.resize(sz.width() - 24, sz.height() - 100);
            QCoreApplication::processEvents();
            QVERIFY(dlg.grab().save(out.absoluteFilePath(
                QString("hazard-phones-pending-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
        dlg.resize(1000, 640);
    }

    // Apply (the window stays): web access on and reachable, the show-network-only choice kept.
    QPushButton *apply = dlg.findChild<QPushButton *>(QStringLiteral("showSettingsApply"));
    QVERIFY(apply != nullptr);
    apply->click();
    QVERIFY2(ShowSettingsDialog::lastRefusal().isEmpty(), qPrintable(ShowSettingsDialog::lastRefusal()));
    QVERIFY(k->spotterPhones());
    QVERIFY(m_doc->operateSettings()->hasPin());
    QVERIFY(web->isEnabled() && web->network());
    /* The tick chose the show network whenever it is there (the page and the PIN go over plain
       http), every network only while it is not (board Q437). */
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QVERIFY(!page->pending() && !page->changed());
    QVERIFY(dlg.isVisible());
    QVERIFY2(page->phonesStatus()->text().contains(QStringLiteral("Reachable from the show network only (172.18.2.0/24)")),
             qPrintable(page->phonesStatus()->text()));
    QCOMPARE(web->bindHost(), QStringLiteral("172.18.2.10"));
    // Away from the rig (the house Wi-Fi only): every network, for testing, said so.
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, { QStringLiteral("172.18.2.0/24") });
    web->setStatus(ShowWebAccess::Running, QStringLiteral("http://<this computer's address>:9999/"));
    QCOMPARE(web->bindHost(), QStringLiteral("0.0.0.0"));
    QVERIFY2(page->phonesStatus()->text().contains(QStringLiteral("No show network: reachable from every network, "
                                                                   "for testing")),
             qPrintable(page->phonesStatus()->text()));
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20"), QStringLiteral("172.18.2.10") },
                                   { QStringLiteral("172.18.2.0/24") });
    web->setStatus(ShowWebAccess::Off, QString());
    QVERIFY(page->phonesStatus()->text().contains(QStringLiteral("show network only")));
    QVERIFY(page->phonesStatus()->text().contains(QStringLiteral("PIN: set")));

    // One larger QR for the selected spotter, with its address as text under it; none for the Board operator.
    QVERIFY(page->spotterList()->item(0)->icon().isNull());
    page->spotterList()->setCurrentRow(0);
    QVERIFY(page->qrLabel()->pixmap().isNull());
    QVERIFY2(page->qrCaption()->text().contains(QStringLiteral("no QR")), qPrintable(page->qrCaption()->text()));
    for (int i = 0; i < page->spotterList()->count(); ++i)
        if (page->spotterList()->item(i)->data(Qt::UserRole).toUInt() == sl)
            page->spotterList()->setCurrentRow(i);
    const QString address = page->spotterAddress();
    QCOMPARE(address, QStringLiteral("http://172.18.2.10:%1/spotter").arg(web->port()));
    QCOMPARE(address, QStringLiteral("%1/spotter").arg(web->phoneBaseUrl()));
    QVERIFY(!page->qrLabel()->pixmap().isNull());
    QVERIFY2(page->qrCaption()->text().contains(address) && page->qrCaption()->text().contains(QStringLiteral("SL pyro")),
             qPrintable(page->qrCaption()->text()));
    QVERIFY(page->addressLabel()->text().contains(address));
    const QString token = k->spotterToken(sl);
    QCOMPARE(page->spotterLink(sl), QStringLiteral("%1?w=%2&s=%3&t=%4").arg(address, k->spotterShowId()).arg(sl).arg(token));
    // The secret is in the QR, never in the words.
    QVERIFY(!page->qrCaption()->text().contains(token) && !page->addressLabel()->text().contains(token));
    QVERIFY(!page->phonesStatus()->text().contains(token) && !page->phonesNote()->text().contains(token));
    QVERIFY(!page->qrLabel()->accessibleDescription().contains(token));
    for (int i = 0; i < page->spotterList()->count(); ++i)
        QVERIFY(!page->spotterList()->item(i)->toolTip().contains(token));
    // The button names whom it acts on.
    QCOMPARE(page->newQrButton()->text(), QStringLiteral("New QR for SL pyro"));
    // Print Sheets… ▸ QR Codes Only…: one sheet with every spotter.
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString pdf = dir.filePath(QStringLiteral("spotters.pdf"));
        int asked = 0;
        PhoneQrSheet::setPrintAsker([&](QPrinter *printer, QWidget *) {
            ++asked;
            printer->setOutputFormat(QPrinter::PdfFormat);
            printer->setOutputFileName(pdf);
            return true;
        });
        PhoneSheetDialog::setRunner([](PhoneSheetDialog *d) { d->codesButton()->click(); });
        QVERIFY(page->printButton()->isEnabled());
        page->printButton()->click();
        QCOMPARE(asked, 1);
        QFile f(pdf);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        QVERIFY2(bytes.startsWith("%PDF") && bytes.size() > 1000, "no PDF written");
        // The sheet, painted: every spotter's QR on the one page, each its own.
        QImage sheet(850, 1100, QImage::Format_RGB32);
        QPainter painter(&sheet);
        QCOMPARE(PhoneQrSheet::paintPage(&painter, sheet.rect(), dlg.qrCards(), 0), 3);     // and the stage manager's
        painter.end();
        const QRect half(0, sheet.height() / 6, sheet.width() / 2, sheet.height() / 2);
        const QRect other(sheet.width() / 2, sheet.height() / 6, sheet.width() / 2, sheet.height() / 2);
        auto darkIn = [&](const QRect &r) {
            int dark = 0;
            for (int y = r.top(); y < r.bottom(); y += 2)
                for (int x = r.left(); x < r.right(); x += 2)
                    dark += qGray(sheet.pixel(x, y)) < 100 ? 1 : 0;
            return dark;
        };
        QVERIFY2(darkIn(half) > 500 && darkIn(other) > 500, "a spotter's QR is missing from the sheet");
        bool differs = false;
        for (int y = half.top(); y < half.bottom() && !differs; y += 3)
            for (int x = 0; x < half.width() && !differs; x += 3)
                differs = sheet.pixel(half.left() + x, y) != sheet.pixel(other.left() + x, y);
        QVERIFY(differs);
    }

    // The QRs point at an address outside the show network: said in words, not colour alone (S4).
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, { QStringLiteral("172.18.2.0/24") });
    web->setReach(ShowWebAccess::AllNetworks);
    QVERIFY2(page->phonesStatus()->text().contains(QStringLiteral("WARNING: the QRs point at 192.168.1.20, which is "
                                                                   "not on the show network")),
             qPrintable(page->phonesStatus()->text()));
    QVERIFY(page->addressPicker()->toolTip().contains(QStringLiteral("warned about")));
    // No show network known at all (a USB-DMX or sACN-only rig): said in words too (SF-1).
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, QStringList());
    QVERIFY2(web->showNetworks().isEmpty(), "the test show has a rig network");
    web->setReach(ShowWebAccess::ShowNetworkOnly);      // a change of setting: the page reads it again
    web->setReach(ShowWebAccess::AllNetworks);
    QVERIFY2(page->phonesStatus()->text().contains(QStringLiteral("No show network is known: the QRs point at "
                                                                   "192.168.1.20")),
             qPrintable(page->phonesStatus()->text()));
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20"), QStringLiteral("172.18.2.10") },
                                   { QStringLiteral("172.18.2.0/24") });
    web->setReach(ShowWebAccess::ShowNetworkOnly);
    QVERIFY(!page->phonesStatus()->text().contains(QStringLiteral("WARNING")));
    QVERIFY(!page->phonesStatus()->text().contains(QStringLiteral("No show network is known")));

    // A new QR: at once, the old one stops working there and then.
    const QString oldToken = k->spotterToken(sl);
    for (int i = 0; i < page->spotterList()->count(); ++i)
        if (page->spotterList()->item(i)->data(Qt::UserRole).toUInt() == sl)
            page->spotterList()->setCurrentRow(i);
    page->newQrButton()->click();
    QVERIFY(!page->pending());
    QVERIFY(page->qrLive(sl));
    QVERIFY(!k->spotterTokenMatches(sl, oldToken));
    /* A later Apply never answers phones from every network while the show network is there (Q437
       review): All networks chosen since moves back to the show network when there, said in the footer. */
    web->setReach(ShowWebAccess::AllNetworks);
    QSignalSpy said(web, &ShowWebAccess::notice);
    apply->click();
    QCOMPARE(web->reach(), ShowWebAccess::ShowNetworkWhenThere);
    QCOMPARE(said.count(), 1);
    QVERIFY(said.first().first().toString().contains(QStringLiteral("Phones are on")));
    QVERIFY(!k->spotterTokenMatches(sl, oldToken));
    QVERIFY(k->spotterTokenMatches(sl, page->plan().people.at(page->plan().indexOf(sl)).token));
    QVERIFY(page->qrLive(sl));
    // Saved at once is not forced: the page and Show Review say the old card is back until it is saved.
    QVERIFY2(page->phonesNote()->text().contains(QStringLiteral("Save the show")), qPrintable(page->phonesNote()->text()));
    QVERIFY(k->qrRotationUnsaved());

    // The PIN cannot be taken off while phones are on.
    QString why;
    QVERIFY(!ShowSettingsDialog::removeShowPin(m_doc, nullptr, QStringList(), &why));
    QVERIFY2(why.contains(QStringLiteral("needs a PIN")), qPrintable(why));
    QVERIFY(dlg.pinWillBeSet());

    if (const QByteArray env = qgetenv("QLC_SHOT_DIR"); !env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            dlg.resize(sz.width() - 24, sz.height() - 100);
            QCoreApplication::processEvents();
            QVERIFY(dlg.grab().save(out.absoluteFilePath(
                QString("hazard-phones-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
    }

    // Unticked: the QRs go at once; web access is left as it is (it may serve other things).
    QVERIFY(page->setPhones(false));
    QVERIFY(!k->spotterPhones());
    apply->click();
    QVERIFY(web->isEnabled());
    QVERIFY(page->qrLabel()->pixmap().isNull());
}

void DeskSetup_Test::aRefusedSpotterPlanLeavesThePinAsItWas()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        ShowSettingsDialog::lastRefusal().clear();
    });
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != OutputRuleKeeper::kNoSpotter);
    QVERIFY(!m_doc->operateSettings()->hasPin());

    /* What a phone needs is in the show at once (the PIN, the phones, a
       spotter added); a refused Apply or OK after it changes none of it:
       no PIN change, no plan change, so no phone is let go. */
    for (const bool ok : { false, true })
    {
        ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        HazardSettingsPage *page = dlg.hazardsPage();
        if (!ok)
        {
            ShowSettingsDialog::testAnswers() << QStringLiteral("4321") << QStringLiteral("4321");
            page->phonesCheck()->click();
            QVERIFY(page->phones() && k->spotterPhones());
            QVERIFY(ShowPin::verify(QStringLiteral("4321"), m_doc->operateSettings()->pinHash()));
        }
        QVERIFY(page->addSpotter(ok ? QStringLiteral("Deck pyro") : QStringLiteral("SR pyro")));
        const quint32 sr = k->spotterId(ok ? QStringLiteral("Deck pyro") : QStringLiteral("SR pyro"));
        QVERIFY(sr != OutputRuleKeeper::kNoSpotter);
        // A rename waits for OK; meanwhile the show's spotters change elsewhere: this window is stale.
        QVERIFY(page->renameSpotter(sr, QStringLiteral("Rail pyro")));
        QVERIFY(k->addSpotter(ok ? QStringLiteral("Trap pyro") : QStringLiteral("FOH pyro"))
                != OutputRuleKeeper::kNoSpotter);
        const QString pin = m_doc->operateSettings()->pinHash();
        const OutputRuleKeeper::SpotterPlan before = k->spotterPlan();
        int pinChanges = 0;
        QString seen = pin;
        const QMetaObject::Connection watch = connect(m_doc->operateSettings(), &ShowOperate::settingsChanged, this,
                                                      [&]() {
            if (m_doc->operateSettings()->pinHash() != seen)
                ++pinChanges;
            seen = m_doc->operateSettings()->pinHash();
        });
        ShowSettingsDialog::lastRefusal().clear();
        if (ok)
            dlg.accept();
        else
            dlg.findChild<QPushButton *>(QStringLiteral("showSettingsApply"))->click();
        disconnect(watch);
        QVERIFY2(ShowSettingsDialog::lastRefusal().contains(QStringLiteral("changed since")),
                 qPrintable(ShowSettingsDialog::lastRefusal()));
        QVERIFY(dlg.isVisible());
        // Nothing moved: the PIN as it was, the plan as it was (no rename, nobody let go).
        QCOMPARE(pinChanges, 0);
        QCOMPARE(m_doc->operateSettings()->pinHash(), pin);
        QCOMPARE(k->spotterPlan().generation, before.generation);
        QCOMPARE(k->spotterName(sr), ok ? QStringLiteral("Deck pyro") : QStringLiteral("SR pyro"));
        dlg.close();
    }

    // Change PIN… asks for the current PIN first, then the new one is in the show at once.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("2468")));
    ShowSettingsDialog dlg2(m_doc, nullptr, ShowSettingsDialog::Hazards);
    dlg2.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg2));
    QPushButton *setPin = dlg2.hazardsPage()->setPinButton();
    QVERIFY(setPin != nullptr);
    // A wrong current PIN changes nothing.
    ShowSettingsDialog::testAnswers() << QStringLiteral("1111");
    setPin->click();
    QVERIFY(ShowPin::verify(QStringLiteral("2468"), m_doc->operateSettings()->pinHash()));
    ShowSettingsDialog::testAnswers() << QStringLiteral("2468") << QStringLiteral("1357") << QStringLiteral("1357");
    setPin->click();
    QVERIFY(ShowPin::verify(QStringLiteral("1357"), m_doc->operateSettings()->pinHash()));
    ShowSettingsDialog::testAnswers().clear();
    setPin->click();            // set here: no current PIN asked, new one cancelled
    QVERIFY(ShowPin::verify(QStringLiteral("1357"), m_doc->operateSettings()->pinHash()));
    dlg2.reject();
    // Cancel: the PIN as it was when the window opened.
    QVERIFY(ShowPin::verify(QStringLiteral("2468"), m_doc->operateSettings()->pinHash()));
    ShowSettingsDialog dlg3(m_doc, nullptr, ShowSettingsDialog::Hazards);
    ShowSettingsDialog::testAnswers() << QStringLiteral("9999");
    dlg3.hazardsPage()->setPinButton()->click();            // not set here: the current PIN is asked
    QVERIFY(ShowPin::verify(QStringLiteral("2468"), m_doc->operateSettings()->pinHash()));
    QVERIFY(dlg3.liveSteps().isEmpty());

    // A PIN set here and applied is asked for again before it changes (the window may be left open).
    ShowSettingsDialog dlg4(m_doc, nullptr, ShowSettingsDialog::Hazards);
    dlg4.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg4));
    ShowSettingsDialog::testAnswers() << QStringLiteral("2468") << QStringLiteral("8642") << QStringLiteral("8642");
    dlg4.hazardsPage()->setPinButton()->click();
    QVERIFY(ShowPin::verify(QStringLiteral("8642"), m_doc->operateSettings()->pinHash()));
    dlg4.findChild<QPushButton *>(QStringLiteral("showSettingsApply"))->click();
    QVERIFY(dlg4.liveSteps().isEmpty());
    ShowSettingsDialog::testAnswers() << QStringLiteral("0000");
    dlg4.hazardsPage()->setPinButton()->click();
    QVERIFY(ShowPin::verify(QStringLiteral("8642"), m_doc->operateSettings()->pinHash()));
    // Cancel after Apply keeps what was applied.
    dlg4.reject();
    QVERIFY(ShowPin::verify(QStringLiteral("8642"), m_doc->operateSettings()->pinHash()));
}

void DeskSetup_Test::showSettingsOpensWithinTheScreen()
{
    // On every page: no taller or wider than the screen, title bar and all (it was, 2026-12-23).
    for (const ShowSettingsDialog::Page page : { ShowSettingsDialog::Hazards, ShowSettingsDialog::Crew })
    {
        ShowSettingsDialog dlg(m_doc, nullptr, page);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        const QSize room = dlg.screen()->availableGeometry().size();
        QVERIFY2(dlg.height() <= room.height() - 40 && dlg.width() <= room.width(),
                 qPrintable(QStringLiteral("%1x%2 on %3x%4").arg(dlg.width()).arg(dlg.height())
                                .arg(room.width()).arg(room.height())));
        // Large enough to use, not the few rows a scroll area asks for.
        QVERIFY(dlg.height() >= qMin(500, room.height() - 60));
    }
}

void DeskSetup_Test::returnInABoxKeepsShowSettingsOpen()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
    dlg.resize(1000, 640);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    dlg.activateWindow();
    auto type = [&](const char *name, const QString &text, int key) {
        QLineEdit *box = dlg.findChild<QLineEdit *>(QString::fromLatin1(name));
        QVERIFY2(box != nullptr, name);
        box->setFocus();
        QTRY_VERIFY2(box->hasFocus(), name);
        box->selectAll();
        QTest::keyClicks(box, text);
        QTest::keyClick(box, Qt::Key(key));
        QVERIFY2(dlg.isVisible(), name);
    };
    type("hazardSpotterName", QStringLiteral("SL spotter"), Qt::Key_Return);
    QCOMPARE(k->spotterPeople().size(), 1);
    QCOMPARE(k->spotterPeople().first().name, QStringLiteral("SL spotter"));
    // Refused (taken): still open, so its reason is read.
    type("hazardSpotterName", QStringLiteral("SL spotter"), Qt::Key_Enter);
    QCOMPARE(k->spotterPeople().size(), 1);
    dlg.tabs()->setCurrentIndex(ShowSettingsDialog::Crew);
    type("crewStationName", QStringLiteral("House"), Qt::Key_Return);
    QCOMPARE(m_doc->crewCalls()->stations().size(), 1);
    // On OK itself, Return is OK.
    QDialogButtonBox *btns = dlg.findChild<QDialogButtonBox *>();
    QVERIFY(btns != nullptr);
    QPushButton *ok = btns->button(QDialogButtonBox::Ok);
    ok->setFocus();
    QTRY_VERIFY(ok->hasFocus());
    QTest::keyClick(ok, Qt::Key_Return);
    QVERIFY(!dlg.isVisible());
}

void DeskSetup_Test::aStationOrSpotterAddedHasItsQrAtOnce()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    ShowWebAccess *web = m_doc->webAccess();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(!web->isEnabled());

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
    dlg.resize(1000, 640);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    CrewSettingsPage *crewPage = dlg.crewPage();
    QVERIFY(crewPage->addStation(QStringLiteral("House")));
    // No Apply pressed: the station is the show's, its QR drawn, web access started.
    QCOMPARE(crew->stations().count(), 1);
    const quint32 house = crew->stations().first().id;
    QVERIFY(crewPage->qrLive(house));
    QVERIFY(!crewPage->qrLabel()->pixmap().isNull());
    QVERIFY(web->isEnabled() && web->network());
    QVERIFY2(crewPage->qrCaption()->text().contains(QStringLiteral("House"))
                 && crewPage->qrCaption()->text().contains(crewPage->crewAddress()),
             qPrintable(crewPage->qrCaption()->text()));
    QVERIFY(!crewPage->qrCaption()->text().contains(QStringLiteral("Apply")));
    QVERIFY(!crewPage->stationList()->item(0)->text().contains(QStringLiteral("not applied")));
    QVERIFY(!crewPage->statusLabel()->text().contains(QStringLiteral("Pending")));
    QVERIFY(!crewPage->changed());
    const QString token = crew->plan().stations.first().token;
    QVERIFY(!crewPage->qrCaption()->text().contains(token));
    QVERIFY(!crewPage->messageLine()->text().contains(token));
    // New QR and the crew PIN: at once too.
    QVERIFY(crewPage->reissue(house));
    QVERIFY(crew->plan().stations.first().token != token);
    QVERIFY(crewPage->setCrewPin(QStringLiteral("2468")));
    QVERIFY(crew->checkPin(QStringLiteral("2468")));
    QCOMPARE(dlg.liveSteps(), QStringList({ QStringLiteral("Add House"), QStringLiteral("New QR"),
                                            QStringLiteral("Set Crew PIN") }));

    // The Hazards tab: phones on (a PIN asked there and then), a spotter added, their QR at once.
    dlg.tabs()->setCurrentIndex(ShowSettingsDialog::Hazards);
    HazardSettingsPage *page = dlg.hazardsPage();
    ShowSettingsDialog::testAnswers() << QStringLiteral("4321") << QStringLiteral("4321");
    page->phonesCheck()->click();
    QVERIFY(k->spotterPhones());
    QVERIFY(page->addSpotter(QStringLiteral("Alex")));
    const quint32 alex = k->spotterId(QStringLiteral("Alex"));
    QVERIFY(alex != OutputRuleKeeper::kNoSpotter);
    QVERIFY(page->qrLive(alex));
    QVERIFY(!page->qrLabel()->pixmap().isNull());
    QVERIFY2(page->qrCaption()->text().contains(QStringLiteral("Alex")), qPrintable(page->qrCaption()->text()));
    QVERIFY(!page->qrCaption()->text().contains(QStringLiteral("applied")));
    QVERIFY(!page->phonesNote()->text().contains(QStringLiteral("Pending")));
    QVERIFY(!page->qrCaption()->text().contains(k->spotterToken(alex)));
    // Phones still need a PIN: it cannot be taken off while they are on.
    QString why;
    QVERIFY(!ShowSettingsDialog::removeShowPin(m_doc, nullptr, QStringList(), &why));
    QVERIFY2(why.contains(QStringLiteral("needs a PIN")), qPrintable(why));
    QVERIFY(m_doc->operateSettings()->hasPin());
    // OK keeps it all.
    dlg.accept();
    QCOMPARE(dlg.result(), int(QDialog::Accepted));
    QVERIFY(k->spotterPhones() && k->spotterId(QStringLiteral("Alex")) == alex);
    QCOMPARE(crew->stations().count(), 1);
}

void DeskSetup_Test::cancelTakesBackWhatWorkedAtOnce()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    ShowWebAccess *web = m_doc->webAccess();
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    // The show as it was: one station, one spotter, no PIN, no phones, web access off.
    QVERIFY(crew->addStation(QStringLiteral("House")) != 0);
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(sl != OutputRuleKeeper::kNoSpotter);
    const CrewCalls::Plan crewBefore = crew->plan();
    const QList<OutputRuleKeeper::Spotter> peopleBefore = k->spotterPeople();
    QVERIFY(!web->isEnabled() && !m_doc->operateSettings()->hasPin() && !k->spotterPhones());

    quint32 fly = 0, alex = OutputRuleKeeper::kNoSpotter;
    {
        ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        CrewSettingsPage *crewPage = dlg.crewPage();
        QVERIFY(crewPage->addStation(QStringLiteral("Fly rail")));
        fly = crew->plan().stations.last().id;
        QVERIFY(crewPage->reissue(crewBefore.stations.first().id));
        QVERIFY(crewPage->setCrewPin(QStringLiteral("2468")));
        HazardSettingsPage *page = dlg.hazardsPage();
        ShowSettingsDialog::testAnswers() << QStringLiteral("4321") << QStringLiteral("4321");
        QVERIFY(page->setPhones(true));
        QVERIFY(page->addSpotter(QStringLiteral("Alex")));
        alex = k->spotterId(QStringLiteral("Alex"));
        QVERIFY(page->reissue(sl));
        // All in the show now.
        QVERIFY(web->isEnabled() && m_doc->operateSettings()->hasPin() && k->spotterPhones());
        QCOMPARE(crew->stations().count(), 2);
        QCOMPARE(k->spotterPeople().count(), 2);
        // A phone pairs to the new station meanwhile.
        crew->setPhones({ fly });
        QVERIFY(crew->hasPhone(fly));
        QCOMPARE(dlg.liveSteps().count(), 7);

        // ⌘Z takes back the last (New QR for SL pyro): its old card works again.
        QShortcut *undo = dlg.findChild<QShortcut *>(QStringLiteral("showSettingsUndo"));
        QVERIFY(undo != nullptr && undo->key() == QKeySequence(QKeySequence::Undo));
        QVERIFY(dlg.undoLastStep());
        QCOMPARE(dlg.liveSteps().count(), 6);
        // Never silent: the tab in front says what it took back.
        QVERIFY2(crewPage->messageLine()->text().contains(QStringLiteral("Undone: New QR")),
                 qPrintable(crewPage->messageLine()->text()));
        QVERIFY(k->spotterTokenMatches(sl, peopleBefore.first().token));
        QVERIFY(k->spotterId(QStringLiteral("Alex")) == alex);

        // A rename waits for OK; Cancel drops it and takes back the rest.
        QVERIFY(crewPage->renameStation(crewBefore.stations.first().id, QStringLiteral("House lights")));
        dlg.reject();
        QCOMPARE(dlg.result(), int(QDialog::Rejected));
    }
    // Every change taken back: the stations, their tokens and the crew PIN, the spotters, the PIN,
    // the phones, web access.
    QVERIFY(crew->plan().stations == crewBefore.stations);
    QCOMPARE(crew->plan().pinHash, crewBefore.pinHash);
    QVERIFY(k->spotterPeople() == peopleBefore);
    QVERIFY(k->spotterId(QStringLiteral("Alex")) == OutputRuleKeeper::kNoSpotter);
    QVERIFY(!k->spotterPhones());
    QVERIFY(!m_doc->operateSettings()->hasPin());
    QVERIFY(!web->isEnabled() && !web->network());
    // The phone that paired to the station meanwhile is let go with it.
    QVERIFY(!crew->hasPhone(fly));
    // Ids are never reused: a station or spotter added next gets a new one.
    QVERIFY(crew->addStation(QStringLiteral("Spot 1")) > fly);
    QVERIFY(k->addSpotter(QStringLiteral("Bo")) > alex);
}

void DeskSetup_Test::theStageManagersQrIsWithTheCrews()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    CrewCalls *crew = m_doc->crewCalls();
    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    CrewSettingsPage *page = dlg.crewPage();
    QListWidget *list = page->stationList();
    // A show with no crew station has cues to call all the same: its row is the one picked.
    QCOMPARE(list->count(), 2);
    QCOMPARE(list->currentRow(), 1);
    QCOMPARE(list->item(1)->text(), QStringLiteral("Stage manager, sees every call — phone: none"));
    // Web access off: no code to a page that is not there, and nothing to print.
    QVERIFY(page->qrLabel()->pixmap().isNull());
    QVERIFY2(page->qrCaption()->text().contains(QStringLiteral("Start web access")), qPrintable(page->qrCaption()->text()));
    page->printButton()->click();
    QVERIFY2(page->messageLine()->text().contains(QStringLiteral("Nothing to print yet")), qPrintable(page->messageLine()->text()));
    page->startWebButton()->click();
    QVERIFY(!page->qrLabel()->pixmap().isNull());
    QCOMPARE(page->callsAddress(), QStringLiteral("http://172.18.2.10:%1/calls").arg(m_doc->webAccess()->port()));
    QCOMPARE(page->callsLink(), page->callsAddress());              // no station yet: no show id to say
    QCOMPARE(dlg.qrCards().count(), 1);

    // With stations it is the last row, the first station is the one picked, and its code says which show.
    const quint32 house = crew->addStation(QStringLiteral("House"));
    page->reload();
    QCOMPARE(list->count(), 2);
    QVERIFY(list->item(0)->text().startsWith(QStringLiteral("House")));
    QCOMPARE(page->callsLink(), page->callsAddress() + QStringLiteral("?w=") + crew->showId());
    list->setCurrentRow(0);
    QVERIFY(page->qrCaption()->text().contains(QStringLiteral("House")));
    page->pickStageManager();
    QCOMPARE(list->currentRow(), 1);
    QVERIFY2(page->qrCaption()->text().contains(QStringLiteral("Stage manager"))
                 && page->qrCaption()->text().contains(page->callsAddress()), qPrintable(page->qrCaption()->text()));
    QVERIFY(!page->qrCaption()->text().contains(crew->showId()));
    // No station: nothing on it to rename, remove or give a new QR.
    for (const char *name : { "crewStationRename", "crewStationRemove", "crewStationNewQr" })
        QVERIFY2(!page->findChild<QPushButton *>(QLatin1String(name))->isEnabled(), name);
    QVERIFY(!(list->item(1)->flags() & Qt::ItemIsEditable));
    // Their view there, and gone, is said, and its row stays the one picked.
    crew->setPhones({ CrewCalls::kStageManager });
    QTRY_VERIFY(list->item(1)->text().endsWith(QStringLiteral("phone: connected")));
    QVERIFY(list->item(0)->text().endsWith(QStringLiteral("phone: none")));
    QCOMPARE(list->currentRow(), 1);
    crew->setPhones({ house });
    QTRY_VERIFY(list->item(1)->text().endsWith(QStringLiteral("phone: none")));
    if (const QByteArray env = qgetenv("QLC_SHOT_DIR"); !env.isEmpty())
    {
        crew->addStation(QStringLiteral("Fly rail"));
        crew->addStation(QStringLiteral("Followspot 1"));
        page->reload();
        page->pickStageManager();
        dlg.resize(1000, 640);
        QCoreApplication::processEvents();
        QVERIFY(dlg.grab().save(QDir(QString::fromLocal8Bit(env)).absoluteFilePath(QStringLiteral("crew-stage-manager.png"))));
    }
}

void DeskSetup_Test::onePrintedSheetHoldsEveryPhone()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        PhoneQrSheet::setPrintAsker(nullptr);
        PhoneSheetDialog::setRunner(nullptr);
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    QVERIFY(crew->addStation(QStringLiteral("House")) != 0);
    QVERIFY(crew->addStation(QStringLiteral("Fly rail")) != 0);
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    QVERIFY(k->addSpotter(QStringLiteral("Alex")) != OutputRuleKeeper::kNoSpotter);
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != OutputRuleKeeper::kNoSpotter);
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    m_doc->webAccess()->setEnabled(true);
    m_doc->webAccess()->setNetwork(true);
    QStringList tokens;
    for (const CrewCalls::Station &st : crew->stations())
        tokens << st.token;
    for (const OutputRuleKeeper::Spotter &p : k->spotterPeople())
        tokens << p.token;
    tokens << crew->showId() << k->spotterShowId();

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    // On both tabs, the same sheet.
    QPushButton *crewPrint = dlg.crewPage()->printButton();
    QPushButton *hazardPrint = dlg.hazardsPage()->printButton();
    QVERIFY(crewPrint != nullptr && hazardPrint != nullptr);
    QCOMPARE(crewPrint->text(), QStringLiteral("Print Sheets…"));
    QCOMPARE(hazardPrint->text(), QStringLiteral("Print Sheets…"));
    QVERIFY(crewPrint->isVisible());
    // Every station and spotter, labelled with role and name, the address in words.
    const QList<PhoneQrSheet::Card> cards = dlg.qrCards();
    QStringList labels;
    for (const PhoneQrSheet::Card &c : cards)
    {
        labels << c.label;
        QVERIFY(!c.link.isEmpty());
        QVERIFY(c.address.startsWith(QStringLiteral("http://172.18.2.10:")));
    }
    QCOMPARE(labels, QStringList({ QStringLiteral("Crew: House"), QStringLiteral("Crew: Fly rail"),
                                   QStringLiteral("Stage manager"),
                                   QStringLiteral("Spotter: Alex"), QStringLiteral("Spotter: SL pyro") }));
    // The words drawn: every label and its address, never a token.
    QImage sheet(850, 1100, QImage::Format_RGB32);
    QStringList drawn;
    {
        QPainter painter(&sheet);
        QCOMPARE(PhoneQrSheet::paintPage(&painter, sheet.rect(), cards, 0, &drawn), 5);
    }
    for (const QString &label : labels)
        QVERIFY2(drawn.contains(label), qPrintable(label));
    QVERIFY(drawn.contains(dlg.crewPage()->crewAddress()));
    QVERIFY(drawn.contains(dlg.hazardsPage()->spotterAddress()));
    QVERIFY(drawn.contains(dlg.crewPage()->callsAddress()));
    for (const QString &t : tokens)
        for (const QString &d : drawn)
            QVERIFY2(!d.contains(t), qPrintable(d));
    // Printed from either tab (QR Codes Only…) through the print dialog (a PDF here).
    PhoneSheetDialog::setRunner([](PhoneSheetDialog *d) { d->codesButton()->click(); });
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString pdf = dir.filePath(QStringLiteral("phones.pdf"));
    int asked = 0;
    PhoneQrSheet::setPrintAsker([&](QPrinter *printer, QWidget *) {
        ++asked;
        printer->setOutputFormat(QPrinter::PdfFormat);
        printer->setOutputFileName(pdf);
        return true;
    });
    crewPrint->click();
    QCOMPARE(asked, 1);
    QVERIFY2(dlg.crewPage()->messageLine()->text().contains(QStringLiteral("Printed 5")),
             qPrintable(dlg.crewPage()->messageLine()->text()));
    QFile f(pdf);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.readAll().startsWith("%PDF"));
    hazardPrint->click();
    QCOMPARE(asked, 2);
    // More than a page holds: as many pages as it takes.
    QCOMPARE(PhoneQrSheet::pageCount(4), 1);
    QCOMPARE(PhoneQrSheet::pageCount(13), 2);
    /* No address a phone can reach (show network only, and this computer
       is not on it): said, nothing printed (dead codes). */
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20") }, { QStringLiteral("172.18.2.0/24") });
    m_doc->webAccess()->setReach(ShowWebAccess::ShowNetworkOnly);
    QVERIFY2(dlg.crewPage()->crewAddress().isEmpty(), qPrintable(dlg.crewPage()->crewAddress()));
    crewPrint->click();
    QCOMPARE(asked, 2);
    QVERIFY2(dlg.crewPage()->messageLine()->text().contains(QStringLiteral("no network address a phone can reach")),
             qPrintable(dlg.crewPage()->messageLine()->text()));
    hazardPrint->click();
    QCOMPARE(asked, 2);
    QVERIFY(dlg.hazardsPage()->messageLine()->text().contains(QStringLiteral("no network address")));
}

void DeskSetup_Test::eachPhoneUserGetsASheet()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        PhoneQrSheet::setPrintAsker(nullptr);
        PhoneSheetDialog::setRunner(nullptr);
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("172.18.2.10") }, { QStringLiteral("172.18.2.0/24") });
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    m_doc->addFixture(jet);
    CrewCalls *crew = m_doc->crewCalls();
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    const quint32 fly = crew->addStation(QStringLiteral("Fly rail"));
    const quint32 sl = k->addSpotter(QStringLiteral("SL pyro"));
    QVERIFY(k->setSpottersOf(jet->id(), { sl }));
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    m_doc->webAccess()->setEnabled(true);
    m_doc->webAccess()->setNetwork(true);
    // Sixty calls: more than a page holds.
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Dance Hysteria")), QStringLiteral("Main"));
    for (int i = 0; i < 60; ++i)
    {
        const quint32 cue = st->addCue(list, i - 1, QStringLiteral("Cue %1").arg(i + 1));
        QVERIFY(st->setCueCall(cue, fly, QString(), QStringLiteral("Drape %1").arg(i + 1)));
    }

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTemporaryDir dir;
    const QString pdf = dir.filePath(QStringLiteral("sheets.pdf"));
    int asked = 0;
    PhoneQrSheet::setPrintAsker([&](QPrinter *printer, QWidget *) {
        ++asked;
        printer->setOutputFormat(QPrinter::PdfFormat);
        printer->setOutputFileName(pdf);
        return true;
    });
    QList<PhoneSheetPage> pages;
    PhoneSheetDialog::setRunner([&](PhoneSheetDialog *d) {
        d->show();
        QCOMPARE(d->table()->rowCount(), 3);         // the fly rail, the stage manager, SL pyro
        QCOMPARE(d->table()->item(1, 0)->text(), QStringLiteral("Stage manager"));
        QVERIFY(d->table()->cellWidget(1, 3) == nullptr);       // no words of theirs to type
        // No crew PIN yet: it says why one is wanted, and sets it here.
        QVERIFY2(d->pinNote()->text().contains(QStringLiteral("No crew PIN yet")), qPrintable(d->pinNote()->text()));
        QVERIFY(!d->pinEdit()->isEnabled());
        ShowSettingsDialog::testAnswers() << QStringLiteral("2468") << QStringLiteral("2468");
        d->findChild<QPushButton *>(QStringLiteral("phoneSheetSetPin"))->click();
        QVERIFY(crew->checkPin(QStringLiteral("2468")));
        QCOMPARE(d->pinEdit()->text(), QStringLiteral("2468"));
        QVERIFY(d->printButton()->isEnabled());
        // A wrong one is not printed.
        d->pinEdit()->setText(QStringLiteral("4321"));
        QVERIFY(!d->printButton()->isEnabled());
        d->pinEdit()->setText(QStringLiteral("2468"));
        // The address, and where to print, in words.
        const QString where = d->findChild<QLabel *>(QStringLiteral("phoneSheetWhere"))->text();
        QVERIFY2(where.contains(QStringLiteral("172.18.2.10:")) && where.contains(QStringLiteral("runs the show")),
                 qPrintable(where));
        qobject_cast<QLineEdit *>(d->table()->cellWidget(0, 3))->setText(QStringLiteral("Pull the main drape"));
        if (const QByteArray env = qgetenv("QLC_SHOT_DIR"); !env.isEmpty())
        {
            QDir().mkpath(QString::fromLocal8Bit(env));
            QCoreApplication::processEvents();
            d->grab().save(QDir(QString::fromLocal8Bit(env)).absoluteFilePath(QStringLiteral("print-sheets.png")));
        }
        pages = d->chosen();
        d->printButton()->click();
    });
    dlg.crewPage()->printButton()->click();
    QCOMPARE(asked, 1);
    QVERIFY2(dlg.crewPage()->messageLine()->text().contains(QStringLiteral("a sheet for 3")),
             qPrintable(dlg.crewPage()->messageLine()->text()));
    {
        QFile f(pdf);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().startsWith("%PDF"));
    }
    QCOMPARE(pages.size(), 3);
    // The words: name, PIN, job, address, cues; never the pairing secret, never the show's PIN.
    for (const PhoneSheetPage &p : pages)
    {
        const std::unique_ptr<QTextDocument> doc(PhoneSheetPrint::document(p));
        const QString words = doc->toPlainText();
        for (const QString &want : { p.sheet.name, QStringLiteral("2468"), p.address, QStringLiteral("Dance Hysteria") })
            QVERIFY2(words.contains(want), qPrintable(want + QStringLiteral(" not in: ") + words));
        for (const QString &secret : { crew->stations().first().token, k->spotterToken(sl), crew->showId(),
                                       k->spotterShowId(), QStringLiteral("4321") })
            QVERIFY2(!words.contains(secret), qPrintable(words));
        const int count = PhoneSheetPrint::pageCount(p);
        if (p.sheet.role == PhoneSheet::StageManager)
        {
            // Theirs says what the view shows, that it only looks, and the script on paper; one page.
            QCOMPARE(p.link, dlg.crewPage()->callsLink());
            for (const char *want : { "EVERY CALL", "Coming up", "It only looks", "Auto-Lock", "Calling Script" })
                QVERIFY2(words.contains(QLatin1String(want)), qPrintable(words));
            QVERIFY(!words.contains(QStringLiteral("Your cues")) && !words.contains(QStringLiteral("Standing by.")));
            QCOMPARE(count, 1);
            if (const QByteArray env = qgetenv("QLC_SHOT_DIR"); !env.isEmpty())
            {
                QImage img(PhoneSheetPrint::kWidth * 2, (PhoneSheetPrint::kHeight + PhoneSheetPrint::kFooter) * 2,
                           QImage::Format_RGB32);
                QPainter painter(&img);
                PhoneSheetPrint::paint(&painter, img.rect(), p, 0);
                painter.end();
                img.save(QDir(QString::fromLocal8Bit(env)).absoluteFilePath(QStringLiteral("sheet-stage-manager.png")));
            }
            continue;
        }
        const bool rail = p.sheet.role == PhoneSheet::Crew;
        QVERIFY(words.contains(rail ? QStringLiteral("Pull the main drape") : QStringLiteral("KILL")));
        QVERIFY(words.contains(rail ? QStringLiteral("Drape 60") : QStringLiteral("No cue uses your hazards yet")));
        // Sixty calls run on to more pages; each page paints.
        QVERIFY2(rail ? count > 1 : count == 1, qPrintable(QString::number(count)));
        for (int i = 0; i < count; ++i)
        {
            QImage img(1700, 2200, QImage::Format_RGB32);
            img.fill(Qt::red);
            QPainter painter(&img);
            PhoneSheetPrint::paint(&painter, img.rect(), p, i);
            painter.end();
            QCOMPARE(img.pixelColor(img.width() - 2, img.height() - 2), QColor(Qt::white));
            int dark = 0;
            for (int y = 0; y < img.height(); y += 4)
                for (int x = 0; x < img.width(); x += 4)
                    dark += qGray(img.pixel(x, y)) < 100 ? 1 : 0;
            QVERIFY2(dark > 500, "an empty page");
        }
    }
    // How each kind is worked: told apart by name only when they differ.
    {
        PhoneSheetPage p = pages.last();
        auto words = [&p]() { return std::unique_ptr<QTextDocument>(PhoneSheetPrint::document(p))->toPlainText(); };
        PhoneSheet::Hazard laser, haze;
        laser.name = QStringLiteral("Laser");
        haze.name = QStringLiteral("Haze");
        p.sheet.hazards = { laser };
        QVERIFY2(words().contains(QStringLiteral("nothing to hold")) && !words().contains(QStringLiteral("HOLD")),
                 qPrintable(words()));
        QVERIFY(!words().contains(QStringLiteral("Laser: Before the cue")));
        haze.mustHold = true;
        p.sheet.hazards = { laser, haze };
        QVERIFY(words().contains(QStringLiteral("Laser: Before the cue")));
        QVERIFY2(words().contains(QStringLiteral("Haze: Before the cue"))
                     && words().contains(QStringLiteral("tap ARM, then press HOLD")), qPrintable(words()));
    }
    // The job is the show's, one step; Undo takes it back (then the PIN).
    const QString key = PhoneSheet::key(PhoneSheet::Crew, fly);
    QCOMPARE(crew->job(key), QStringLiteral("Pull the main drape"));
    QVERIFY(dlg.undoLastStep());
    QVERIFY(crew->job(key).isEmpty() && crew->hasPin());
    // Cancelled: nothing printed, nothing kept.
    PhoneSheetDialog::setRunner([](PhoneSheetDialog *d) {
        qobject_cast<QLineEdit *>(d->table()->cellWidget(0, 3))->setText(QStringLiteral("Not kept"));
        d->reject();
    });
    dlg.hazardsPage()->printButton()->click();
    QCOMPARE(asked, 1);
    QVERIFY(crew->job(key).isEmpty());
    // A crew PIN that is the show's too is never printed.
    QVERIFY(dlg.crewPage()->setCrewPin(QStringLiteral("4321")));
    PhoneSheetDialog::setRunner([](PhoneSheetDialog *d) {
        QCOMPARE(d->pinEdit()->text(), QStringLiteral("4321"));
        QVERIFY(!d->printButton()->isEnabled());
        QVERIFY(d->pinNote()->text().contains(QStringLiteral("show's PIN too")));
        // Left empty: a line to write it on.
        d->pinEdit()->clear();
        QVERIFY(d->printButton()->isEnabled());
        const std::unique_ptr<QTextDocument> doc(PhoneSheetPrint::document(d->chosen().first()));
        QVERIFY(doc->toPlainText().contains(QStringLiteral("Type the PIN: ____")));
        d->reject();
    });
    dlg.crewPage()->printButton()->click();
}

void DeskSetup_Test::phoneTabsShots()
{
    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (env.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    const QDir out(QString::fromLocal8Bit(env));
    QDir().mkpath(out.absolutePath());
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() {
        ShowSettingsDialog::setTestMode(false);
        ShowSettingsDialog::testAnswers().clear();
        ShowWebAccess::setTestNetworks(QStringList(), QStringList());
    });
    ShowWebAccess::setTestNetworks({ QStringLiteral("192.168.1.20"), QStringLiteral("172.18.2.10") },
                                   { QStringLiteral("172.18.2.0/24") });
    Fixture *jet = new Fixture(m_doc);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    jet->setAddress(100);
    m_doc->addFixture(jet);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    // A show with phones already in use: a PIN, two stations, a spotter on phones.
    QVERIFY(m_doc->operateSettings()->setPin(QStringLiteral("4321")));
    CrewCalls *crew = m_doc->crewCalls();
    QVERIFY(crew->setPin(QStringLiteral("2468")));
    QVERIFY(crew->addStation(QStringLiteral("House")) != 0);
    QVERIFY(crew->addStation(QStringLiteral("Fly rail")) != 0);
    QVERIFY(k->addSpotter(QStringLiteral("SL pyro")) != OutputRuleKeeper::kNoSpotter);
    OutputRuleKeeper::SpotterPlan plan = k->spotterPlan();
    plan.phones = true;
    QVERIFY(k->setSpotterPlan(plan));
    ShowWebAccess *web = m_doc->webAccess();
    web->setEnabled(true);
    web->setNetwork(true);
    web->setReach(ShowWebAccess::ShowNetworkOnly);

    const QList<QSize> sizes = { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) };
    auto shoot = [&](QDialog &dlg, const QString &name) {
        for (const QSize &sz : sizes)
        {
            dlg.resize(sz.width() - 24, sz.height() - 100);
            QCoreApplication::processEvents();
            QVERIFY(dlg.grab().save(out.absoluteFilePath(
                QStringLiteral("%1-%2x%3.png").arg(name).arg(sz.width()).arg(sz.height()))));
        }
    };
    {
        // Crew: a station just added (no Apply pressed), picked.
        ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Crew);
        dlg.resize(1000, 640);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        CrewSettingsPage *page = dlg.crewPage();
        QVERIFY(page->addStation(QStringLiteral("Spot 1")));
        page->stationList()->setCurrentRow(page->stationList()->count() - 1);
        shoot(dlg, QStringLiteral("phones-crew-added"));
        dlg.reject();
    }
    {
        // Hazards: a spotter just added (no Apply pressed), picked.
        ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
        dlg.resize(1000, 640);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        HazardSettingsPage *page = dlg.hazardsPage();
        QVERIFY(page->addSpotter(QStringLiteral("SR pyro")));
        page->spotterList()->setCurrentRow(page->spotterList()->count() - 1);
        shoot(dlg, QStringLiteral("phones-hazards-added"));
        dlg.reject();
    }
}

void DeskSetup_Test::theShowSettingsHazardsTabGivesEachHazardItsSpotters()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() { ShowSettingsDialog::setTestMode(false); });
    quint32 address = 100;
    auto add = [&](const QString &name) {
        Fixture *f = new Fixture(m_doc);
        f->setName(name);
        f->setChannels(1);
        f->setAddress(address++);
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        return qMakePair(f, g->id());
    };
    const auto jet = add(QStringLiteral("CO2 jet"));
    const auto flame = add(QStringLiteral("Flame bar 1"));
    const auto hazer = add(QStringLiteral("Hazer USR"));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QCOMPARE(k->hazards().count(), 3);
    // A cue that fires the jet and the hazer.
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    const quint32 blast = st->addCue(list, -1, QStringLiteral("Blast"));
    for (quint32 group : { jet.second, hazer.second })
    {
        ShowTree::Target t;
        t.groups << group;
        QVERIFY(st->setTargetLook(blast, t, st->lookForPalette(full->id())));
    }
    const quint32 jetId = jet.first->id(), flameId = flame.first->id();

    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
    dlg.resize(1000, 640);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    HazardSettingsPage *page = dlg.hazardsPage();
    QCOMPARE(dlg.tabs()->currentIndex(), 0);
    QCOMPARE(dlg.tabs()->tabText(0), QStringLiteral("Hazards"));
    // Every hazard starts on the Board operator: ticked, in words.
    QToolButton *board = page->chip(jetId, OutputRuleKeeper::kBoardOperator);
    QVERIFY(board != nullptr && board->isChecked());
    QCOMPARE(board->text(), QStringLiteral("✓ Board operator"));
    QCOMPARE(page->needsLabel(jetId)->text(), QStringLiteral("Fires while all hold: Board operator"));
    QCOMPARE(page->needsLabel(hazer.first->id())->text(), QStringLiteral("On once all have armed: Board operator"));
    QCOMPARE(page->spotterList()->count(), 1);
    // Two spotters added by name (Add, or Return in the box).
    QLineEdit *name = page->findChild<QLineEdit *>(QStringLiteral("hazardSpotterName"));
    QPushButton *addButton = page->findChild<QPushButton *>(QStringLiteral("hazardSpotterAdd"));
    QVERIFY(name != nullptr && addButton != nullptr);
    QVERIFY(!addButton->isEnabled());
    name->setText(QStringLiteral("SL pyro"));
    QVERIFY(addButton->isEnabled());
    addButton->click();
    QVERIFY(name->text().isEmpty());
    QVERIFY(page->addSpotter(QStringLiteral("SR pyro")));
    QVERIFY(!page->addSpotter(QStringLiteral("sl PYRO")));          // taken
    QVERIFY(page->messageLine()->text().contains(QStringLiteral("Two spotters are called")));
    QCOMPARE(page->spotterList()->count(), 3);
    quint32 sl = OutputRuleKeeper::kNoSpotter, sr = OutputRuleKeeper::kNoSpotter;
    for (const OutputRuleKeeper::Spotter &p : page->plan().people)
        (p.name == QLatin1String("SL pyro") ? sl : sr) = p.id;
    QVERIFY(sl != OutputRuleKeeper::kNoSpotter && sr != OutputRuleKeeper::kNoSpotter);
    // Tick both on the jet: cumulative, all three must hold.
    QToolButton *slChip = page->chip(jetId, sl);
    QVERIFY(slChip != nullptr && !slChip->isChecked());
    QCOMPARE(slChip->text(), QStringLiteral("SL pyro"));
    slChip->click();
    // Laid out again (the old chip goes): ticked, in words.
    QTRY_COMPARE(page->chip(jetId, sl)->text(), QStringLiteral("✓ SL pyro"));
    QVERIFY(page->chip(jetId, sl)->isChecked());
    page->chip(jetId, sr)->click();
    QTRY_COMPARE(page->chip(jetId, sr)->text(), QStringLiteral("✓ SR pyro"));
    QTRY_COMPARE(page->needsLabel(jetId)->text(),
                 QStringLiteral("Fires while all hold: Board operator, SL pyro and SR pyro"));
    // The cue says whom it needs: the union of the lists of what it fires.
    bool said = false;
    for (int i = 0; i < page->cueList()->count(); ++i)
        said = said || page->cueList()->item(i)->text().contains(
                           QStringLiteral("needs Board operator, SL pyro and SR pyro"));
    QVERIFY(said);
    // Renamed in the list: every chip and line follows.
    QListWidgetItem *srItem = page->spotterList()->item(2);
    QCOMPARE(srItem->text(), QStringLiteral("SR pyro"));
    srItem->setText(QStringLiteral("SR flame"));
    QTRY_VERIFY(page->needsLabel(jetId)->text().contains(QStringLiteral("SR flame")));
    /* From the spotter's side: their row shows their hazards, + Hazard gives
       them another and a hazard's ✕ takes it off; the hazard's row follows. */
    auto ofSpotter = [page](quint32 spotter, quint32 fixture) {
        return page->findChild<QToolButton *>(QStringLiteral("hazardOfSpotter_%1_%2").arg(spotter).arg(fixture));
    };
    QVERIFY(ofSpotter(sl, jetId) != nullptr);
    QVERIFY(ofSpotter(sl, flameId) == nullptr);
    QToolButton *give = page->findChild<QToolButton *>(QStringLiteral("hazardAddTo%1").arg(sl));
    QVERIFY(give != nullptr && give->menu() != nullptr);
    QCOMPARE(give->menu()->actions().size(), 2);        // the flame and the hazer: not the jet, theirs already
    for (QAction *a : give->menu()->actions())
        if (a->text() == QStringLiteral("Flame bar 1"))
        {
            a->trigger();
            break;
        }
    QTRY_VERIFY(page->chip(flameId, sl)->isChecked());
    QTRY_VERIFY(ofSpotter(sl, flameId) != nullptr);
    ofSpotter(sl, flameId)->click();
    QTRY_VERIFY(!page->chip(flameId, sl)->isChecked());
    // Renamed on their row, too.
    QLineEdit *rowName = page->findChild<QLineEdit *>(QStringLiteral("hazardSpotterRowName%1").arg(sr));
    QVERIFY(rowName != nullptr);
    QCOMPARE(rowName->text(), QStringLiteral("SR flame"));
    // On a laptop's screen (1280x800) the whole page shows, unscrolled.
    dlg.resize(1100, 700);
    QCoreApplication::processEvents();
    if (QScrollArea *whole = dlg.findChild<QScrollArea *>(QStringLiteral("showSettingsHazardsScroll")))
        QTRY_VERIFY2(whole->verticalScrollBar()->maximum() == 0,
                     qPrintable(QStringLiteral("%1 px past the window").arg(whole->verticalScrollBar()->maximum())));
    // The flame left with nobody: said, in words and in bold red.
    page->chip(flameId, OutputRuleKeeper::kBoardOperator)->click();
    QTRY_COMPARE(page->needsLabel(flameId)->text(), QStringLiteral("NO SPOTTER: never fires, in any mode"));
    QVERIFY(page->problemLine()->isVisible());
    QVERIFY(page->problemLine()->text().contains(QStringLiteral("Flame bar 1 has no spotter")));
    // On a 1024x640 screen, Add, Rename and Remove are in view, unscrolled.
    dlg.resize(768, 540);
    QCoreApplication::processEvents();
    QScrollArea *tabScroll = dlg.findChild<QScrollArea *>(QStringLiteral("showSettingsHazardsScroll"));
    QVERIFY(tabScroll != nullptr);
    tabScroll->verticalScrollBar()->setValue(0);
    QCoreApplication::processEvents();
    const QRect inView = tabScroll->viewport()->rect();
    for (const char *button : { "hazardSpotterAdd", "hazardSpotterRename", "hazardSpotterRemove" })
    {
        QPushButton *b = page->findChild<QPushButton *>(QLatin1String(button));
        QVERIFY(b != nullptr);
        const QRect at(b->mapTo(tabScroll->viewport(), QPoint(0, 0)), b->size());
        QVERIFY2(inView.contains(at), qPrintable(QStringLiteral("%1 at %2,%3 %4x%5, view %6x%7").arg(QLatin1String(button))
                                                     .arg(at.x()).arg(at.y()).arg(at.width()).arg(at.height())
                                                     .arg(inView.width()).arg(inView.height())));
    }
    // Arm Once or Must Hold, on what is not a Burst; it waits for OK as the chips do.
    QVERIFY(page->findChild<QComboBox *>(QStringLiteral("hazardMustHold%1").arg(jetId)) == nullptr);
    const QString mustName = QStringLiteral("hazardMustHold%1").arg(hazer.first->id());
    QComboBox *must = page->findChild<QComboBox *>(mustName);
    QVERIFY(must != nullptr);
    QCOMPARE(must->currentText(), QStringLiteral("Arm Once"));
    must->setCurrentIndex(1);
    emit must->activated(1);
    QTRY_VERIFY(page->needsLabel(hazer.first->id())->text().contains(QStringLiteral("have armed and hold")));
    QCOMPARE(page->findChild<QComboBox *>(mustName)->currentText(), QStringLiteral("Must Hold"));
    QVERIFY(!k->mustHold(hazer.first->id()));
    /* Per mode: what each starts as, and a list of its own for Rehearsal.
       A Burst starts Dry there, anything else Live; Operate always Live. */
    using Mode = OutputRuleKeeper::ShowMode;
    using Firing = OutputRuleKeeper::Firing;
    auto firing = [page](const char *mode, quint32 id) {
        QComboBox *c = page->findChild<QComboBox *>(QStringLiteral("hazard%1Firing%2").arg(QLatin1String(mode)).arg(id));
        return c != nullptr ? c->currentText() : QString();
    };
    QCOMPARE(firing("Operate", jetId), QStringLiteral("Live"));
    QCOMPARE(firing("Rehearsal", jetId), QStringLiteral("Dry"));
    QCOMPARE(firing("Rehearsal", hazer.first->id()), QStringLiteral("Live"));
    QVERIFY(page->rehearsalChip(jetId, sl) == nullptr);
    QToolButton *own = page->findChild<QToolButton *>(QStringLiteral("hazardRehearsalOwn%1").arg(jetId));
    QVERIFY(own != nullptr);
    own->click();
    QTRY_VERIFY(page->rehearsalChip(jetId, sl) != nullptr);
    // Opened alone it is Operate's still: nothing to save.
    QVERIFY(page->plan().rehearsalLists.isEmpty());
    page->rehearsalChip(jetId, sl)->click();
    QTRY_VERIFY(!page->plan().listIn(jetId, Mode::Rehearsal).contains(sl));
    QVERIFY(page->plan().listOf(jetId).contains(sl));
    QLabel *mind = page->findChild<QLabel *>(QStringLiteral("hazardModeMind%1").arg(jetId));
    QVERIFY(mind != nullptr);
    QCOMPARE(mind->text(), QStringLiteral("In Rehearsal it doesn't wait for SL pyro."));
    QComboBox *show = page->findChild<QComboBox *>(QStringLiteral("hazardOperateFiring%1").arg(hazer.first->id()));
    QVERIFY(show != nullptr);
    show->setCurrentIndex(1);
    emit show->activated(1);
    QTRY_VERIFY(page->findChild<QLabel *>(QStringLiteral("hazardModeWrong%1").arg(hazer.first->id())) != nullptr);
    QVERIFY(page->pending() && page->changed());
    QCOMPARE(k->startsAs(hazer.first->id(), Mode::Operate), Firing::Live);
    /* The chips and the rename wait for OK; the spotters added are in the
       show at once (their QRs work as they are drawn). */
    QCOMPARE(k->spottersOf(jetId), QList<quint32>({ OutputRuleKeeper::kBoardOperator }));
    QCOMPARE(k->spotterPeople().size(), 2);
    QCOMPARE(k->spotterName(sr), QStringLiteral("SR pyro"));

    const QByteArray env = qgetenv("QLC_SHOT_DIR");
    if (!env.isEmpty())
    {
        const QDir out(QString::fromLocal8Bit(env));
        QDir().mkpath(out.absolutePath());
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            QVERIFY2(dlg.minimumSizeHint().height() <= sz.height() - 100
                         && dlg.minimumSizeHint().width() <= sz.width(),
                     qPrintable(QString("%1x%2 does not fit %3x%4").arg(dlg.minimumSizeHint().width())
                                    .arg(dlg.minimumSizeHint().height()).arg(sz.width()).arg(sz.height())));
            dlg.resize(qMin(sz.width(), qMax(dlg.minimumSizeHint().width(), sz.width() * 3 / 4)),
                       qMin(sz.height() - 100, qMax(dlg.minimumSizeHint().height(), sz.height() * 3 / 4)));
            QCoreApplication::processEvents();
            QVERIFY(dlg.grab().save(out.absoluteFilePath(
                QString("show-settings-hazards-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        }
    }

    // OK: the show's lists, by id, the rename with them.
    dlg.accept();
    QCOMPARE(k->spottersOf(jetId), QList<quint32>({ OutputRuleKeeper::kBoardOperator, sl, sr }));
    QCOMPARE(k->spotterName(sr), QStringLiteral("SR flame"));
    QVERIFY(k->spottersOf(flameId).isEmpty());
    QVERIFY(k->mustHold(hazer.first->id()));
    QCOMPARE(k->startsAs(hazer.first->id(), Mode::Operate), Firing::Dry);
    QCOMPARE(k->startsAs(jetId, Mode::Rehearsal), Firing::Dry);
    QCOMPARE(k->spotterPlan().listIn(jetId, Mode::Rehearsal), QList<quint32>({ OutputRuleKeeper::kBoardOperator, sr }));
    QCOMPARE(k->spottersForCue(blast), QList<quint32>({ OutputRuleKeeper::kBoardOperator, sl, sr }));
    QVERIFY(m_doc->isModified());

    // Running the show: it opens to read.
    m_doc->setMode(Doc::Operate);
    {
        ShowSettingsDialog ro(m_doc);
        QVERIFY(ro.hazardsPage()->isReadOnly());
        QVERIFY(!ro.hazardsPage()->chip(jetId, sl)->isEnabled());
        QVERIFY(!ro.hazardsPage()->addSpotter(QStringLiteral("LSO")));
    }
    /* Opened to read while the show ran, OK pressed after a switch to
       Design and a change elsewhere: it applies nothing (S4). */
    ShowSettingsDialog *view = new ShowSettingsDialog(m_doc, nullptr, ShowSettingsDialog::Hazards);
    QVERIFY(view->isReadOnly());
    m_doc->setMode(Doc::Design);
    QVERIFY(k->setSpottersOf(jetId, { sl }));
    view->accept();
    QCOMPARE(k->spottersOf(jetId), QList<quint32>({ sl }));
    delete view;
    /* A window with no spotter edits, OK pressed after a spotter change
       elsewhere: its other tabs apply, the spotters are left as they are
       (safety re-review, S4 nit). */
    {
        ShowSettingsDialog other(m_doc, nullptr, ShowSettingsDialog::Crew);
        QVERIFY(k->setSpottersOf(jetId, { OutputRuleKeeper::kBoardOperator, sl }));
        other.accept();
        QCOMPARE(other.result(), int(QDialog::Accepted));
        QCOMPARE(k->spottersOf(jetId), QList<quint32>({ OutputRuleKeeper::kBoardOperator, sl }));
    }
}

QTEST_MAIN(DeskSetup_Test)

/* A fixture with a one-channel definition of its own: a type a row can be made for. */
static Fixture *typedFixture(Doc *doc, const QString &name, const QString &model, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(model);
    def->setType(QLCFixtureDef::Effect);
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Output"));
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    Fixture *fx = new Fixture(doc);
    fx->setName(name);
    fx->setFixtureDefinition(def, mode);
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

void DeskSetup_Test::theHazardsPageHasNoTypesButSaysAnOldOne()
{
    ShowSettingsDialog::setTestMode(true);
    const MeasurementUnits::LengthUnit was = MeasurementUnits::preferredLength();
    auto off = qScopeGuard([was]() {
        ShowSettingsDialog::setTestMode(false);
        MeasurementUnits::setPreferredLength(was);
    });
    Fixture *laser = typedFixture(m_doc, QStringLiteral("SR beam"), QStringLiteral("Hazer Box"), 100);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    // A row an older show saved: still in force, said on its hazard's own row.
    OutputRuleKeeper::HazardType row = OutputRuleKeeper::newTypeFor(laser);
    row.kind = Fixture::HazardRunningBehaviour;
    row.needsLso = true;
    row.clearanceMm = 4572.0;
    row.notes = QStringLiteral("Permit 12, gloves");
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    QVERIFY(k->hazards().contains(laser->id()));
    for (const MeasurementUnits::LengthUnit unit : { MeasurementUnits::Feet, MeasurementUnits::Millimetres })
    {
        MeasurementUnits::setPreferredLength(unit);
        ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
        HazardSettingsPage *page = dlg.hazardsPage();
        // No list of types to fill in: the definition says it.
        QVERIFY(page->findChild<QWidget *>(QStringLiteral("hazardTypesBox")) == nullptr);
        QVERIFY(page->findChild<QWidget *>(QStringLiteral("hazardTypesFold")) == nullptr);
        const QString needs = page->needsLabel(laser->id())->text();
        QVERIFY2(needs.contains(QStringLiteral("laser safety officer")) && needs.contains(row.notes)
                     && needs.contains(MeasurementUnits::formatLength(4572.0, unit)), qPrintable(needs));
        // Nothing here to apply: OK leaves the old row as it is.
        QVERIFY(!page->changed() && !page->pending());
        dlg.accept();
        QCOMPARE(k->hazardTypes().size(), 1);
    }
    // On its fixture now: the same words.
    QVERIFY(k->moveTypeToFixtures(row.key()));
    ShowSettingsDialog dlg(m_doc, nullptr, ShowSettingsDialog::Hazards);
    const QString needs = dlg.hazardsPage()->needsLabel(laser->id())->text();
    QVERIFY2(needs.contains(QStringLiteral("laser safety officer")) && needs.contains(row.notes)
                 && needs.contains(MeasurementUnits::formatLength(4572.0)), qPrintable(needs));
}

void DeskSetup_Test::aHazardsLimitsAreEditedInFixtureProperties()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() { ShowSettingsDialog::setTestMode(false); });
    Fixture *flame = typedFixture(m_doc, QStringLiteral("SR flame"), QStringLiteral("Stage Flame"), 100);
    Fixture *flame2 = typedFixture(m_doc, QStringLiteral("SL flame"), QStringLiteral("Stage Flame"), 110);
    Fixture *hazer = typedFixture(m_doc, QStringLiteral("Hazer"), QStringLiteral("Hazer Box"), 120);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QCOMPARE(FixtureRest::behaviour(flame), Fixture::HazardBurstBehaviour);
    QCOMPARE(FixtureRest::behaviour(hazer), Fixture::HazardRunningBehaviour);
    flame2->setHazardWords(0.0, QStringLiteral("Propane"));
    QVERIFY(HazardLimitsDialog::words(m_doc, flame->id()).isEmpty());

    // One flame: a limit, no LSO field; a clearance typed in feet.
    {
        HazardLimitsDialog dlg(m_doc, { flame->id() });
        dlg.show();
        QVERIFY(dlg.limitField()->isVisible());
        QVERIFY(!dlg.lsoBox()->isVisible());
        dlg.limitField()->setValue(2.0);
        dlg.clearanceField()->setValue(4572.0);
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!shots.isEmpty())
            dlg.grab().save(QDir(shots).filePath(QStringLiteral("hazard-limits.png")));
        dlg.accept();
        QCOMPARE(dlg.result(), int(QDialog::Accepted));
    }
    QCOMPARE(k->effectiveLimitMs(flame), 2000u);
    QVERIFY2(HazardLimitsDialog::words(m_doc, flame->id()).contains(QStringLiteral("keep clear"))
                 && HazardLimitsDialog::words(m_doc, flame->id()).startsWith(QStringLiteral("cut after 2")),
             qPrintable(HazardLimitsDialog::words(m_doc, flame->id())));

    // All three: what differs reads mixed and stays; an LSO is only the hazer's.
    {
        HazardLimitsDialog dlg(m_doc, { flame->id(), flame2->id(), hazer->id() });
        dlg.show();
        QCOMPARE(dlg.limitField()->text(), QStringLiteral("mixed"));
        QCOMPARE(dlg.notesField()->placeholderText(), QStringLiteral("mixed"));
        dlg.lsoBox()->click();
        dlg.accept();
    }
    QCOMPARE(k->effectiveLimitMs(flame), 2000u);
    QCOMPARE(k->effectiveLimitMs(flame2), 0u);
    QCOMPARE(flame2->hazardNotes(), QStringLiteral("Propane"));
    QVERIFY(k->needsLsoFor(hazer));
    QVERIFY(!k->needsLsoFor(flame));

    // Stricter asks nothing; looser asks the show's PIN, and stays as it was without it.
    m_doc->operateSettings()->setPin(QStringLiteral("4321"));
    {
        HazardLimitsDialog dlg(m_doc, { flame->id() });
        dlg.limitField()->setValue(1.0);
        dlg.accept();
        QCOMPARE(k->effectiveLimitMs(flame), 1000u);
    }
    {
        HazardLimitsDialog dlg(m_doc, { flame->id() });
        dlg.limitField()->setValue(5.0);
        ShowSettingsDialog::testAnswers() << QStringLiteral("0000");
        dlg.accept();
        QCOMPARE(k->effectiveLimitMs(flame), 1000u);
        QVERIFY2(dlg.messageLine()->text().contains(QStringLiteral("PIN")), qPrintable(dlg.messageLine()->text()));
        ShowSettingsDialog::testAnswers() << QStringLiteral("4321");
        dlg.accept();
        QCOMPARE(k->effectiveLimitMs(flame), 5000u);
    }
}

void DeskSetup_Test::keptProtectionsCanBeClearedFromTheHazardRow()
{
    ShowSettingsDialog::setTestMode(true);
    auto off = qScopeGuard([]() { ShowSettingsDialog::setTestMode(false); });
    Fixture *jet = typedFixture(m_doc, QStringLiteral("SR flame"), QStringLiteral("Stage Flame"), 100);
    jet->setHazardKeep(400, true);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->hazards().contains(jet->id()));
    m_doc->operateSettings()->setPin(QStringLiteral("4321"));

    QScopedPointer<ShowSettingsDialog> dlg(new ShowSettingsDialog(m_doc, nullptr, ShowSettingsDialog::Hazards));
    dlg->show();
    HazardSettingsPage *page = dlg->hazardsPage();
    QToolButton *clear = page->clearKeptButton(jet->id());
    QVERIFY(clear != nullptr);
    QVERIFY(clear->isEnabled());
    QLabel *line = page->findChild<QLabel *>(QStringLiteral("hazardKept%1").arg(jet->id()));
    QVERIFY(line != nullptr);
    QVERIFY2(line->text().contains(QStringLiteral("Clear Kept Protections")) && line->text().contains(QStringLiteral("href")),
             qPrintable(line->text()));
    // The wrong PIN: refused, said, nothing cleared.
    ShowSettingsDialog::testAnswers() << QStringLiteral("0000");
    QVERIFY(!page->clearKept(jet->id()));
    QVERIFY(jet->hasHazardKeep());
    QVERIFY2(page->messageLine()->text().contains(QStringLiteral("PIN")), qPrintable(page->messageLine()->text()));
    // The right one: cleared, logged; one undo puts it back.
    ShowSettingsDialog::testAnswers() << QStringLiteral("4321");
    QVERIFY(page->clearKept(jet->id()));
    QVERIFY(!jet->hasHazardKeep());
    QVERIFY(k->hazardLog().join(QLatin1Char('\n')).contains(QStringLiteral("SR flame's kept protections cleared")));
    QVERIFY(page->clearKeptButton(jet->id()) == nullptr);
    QVERIFY(page->undoLastClear());
    QCOMPARE(jet->hazardKeepLimitMs(), 400u);
    QVERIFY(jet->hazardKeepLso());
    // The show gone to Operate while the PIN was asked: refused, nothing cleared.
    HazardSettingsPage::setAfterPinHook([this]() { m_doc->setMode(Doc::Operate); });
    ShowSettingsDialog::testAnswers() << QStringLiteral("4321");
    QVERIFY(!page->clearKept(jet->id()));
    HazardSettingsPage::setAfterPinHook(nullptr);
    QVERIFY(jet->hasHazardKeep());
    QVERIFY2(page->messageLine()->text().contains(QStringLiteral("changed while the PIN")),
             qPrintable(page->messageLine()->text()));
    m_doc->setMode(Doc::Design);
    dlg.reset();
    // In Operate: read only, the button greyed and a clear refused.
    m_doc->setMode(Doc::Operate);
    dlg.reset(new ShowSettingsDialog(m_doc, nullptr, ShowSettingsDialog::Hazards));
    page = dlg->hazardsPage();
    QVERIFY(page->clearKeptButton(jet->id()) != nullptr);
    QVERIFY(!page->clearKeptButton(jet->id())->isEnabled());
    QVERIFY(!page->clearKept(jet->id()));
    QVERIFY(jet->hasHazardKeep());
    m_doc->setMode(Doc::Design);
    m_doc->operateSettings()->setPin(QString());
}

