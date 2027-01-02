/*
  Q Light Controller Plus
  levels_test.cpp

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
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QToolButton>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTabBar>
#include <QShortcut>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QXmlStreamReader>

#include "levels_test.h"
#include "levelregistry.h"
#include <QMouseEvent>
#include <QSignalSpy>
#include <QWindow>
#include "editlivechip.h"
#include "showlevel.h"
#include "showoperate.h"
#include "showfeatures.h"
#include "focusmenu.h"
#include "focusreport.h"
#include "teachingsettings.h"
#include "qlcfixturedefcache.h"
#include "showstatus.h"
#include "showreviewpanel.h"
#include "connectioneditor.h"
#include <QToolBar>
#include <QTreeWidget>
#include <QSplitter>
#include "shutterautoopen.h"
#include "mastertimer.h"
#include "systemtuning.h"
#include "qlcpalette.h"
#include <QSettings>
#include <QVBoxLayout>
#include <QFileInfo>
#include <QGroupBox>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "doc.h"
#include "fixturegroupeditor.h"
#include "helpbrowser.h"
#include "fixturegroup.h"
#include "controlmap.h"
#include "editlive.h"
#include "app.h"
#include "virtualconsole.h"
#include "showsettingsdialog.h"
#include "showtreeview.h"
#include "cuerunner.h"
#include "stagepane.h"
#include "structurestudioview.h"
#include "inputoutputmap.h"
#include "cuerunner.h"
#include "chaser.h"
#include "chaserstep.h"
#include "scene.h"
#include "moveinblackbutton.h"
#include "fixturemanager.h"
#include "monitor.h"
#include "inputoutputmanager.h"
#include "connectionstree.h"
#include "showcontrolsyncpage.h"
#include "controlsurfacespanel.h"
#include "appsettings.h"
#include "settingspage.h"
#undef private
#undef protected

namespace
{
void settle()
{
    for (int i = 0; i < 4; ++i)
    {
        QCoreApplication::processEvents();
        QTest::qWait(10);
    }
}

/* The menu bar's top-level count: each menu's own items shown, a submenu
   as one, separators not counted (WORKSPACE_LEVELS §3). */
int menuCount(App *app, QStringList *detail = nullptr)
{
    int total = 0;
    for (QAction *top : app->menuBar()->actions())
    {
        QMenu *m = top->menu();
        if (m == nullptr || !top->isVisible())
            continue;
        int n = 0;
        for (QAction *a : m->actions())
            if (!a->isSeparator() && a->isVisible())
                ++n;
        total += n;
        if (detail != nullptr)
            *detail << QStringLiteral("%1 %2").arg(m->title().remove(QLatin1Char('&'))).arg(n);
    }
    return total;
}


/* Every leaf item, counted one by one: the menu bar's menus with their
   submenus opened out, plus the Virtual Console's Add menu (it is not on the
   bar, but it is a menu of the product). Separators and hidden items do not
   count; a submenu is not itself an item. The menu count is held per level
   on this, not only on the top-level entries, because the level's own items
   sit inside View > Workspace where menuCount() does not see them. */
int leafItems(const QMenu *menu)
{
    int n = 0;
    for (QAction *a : menu->actions())
    {
        if (a->isSeparator() || !a->isVisible())
            continue;
        n += a->menu() != nullptr ? leafItems(a->menu()) : 1;
    }
    return n;
}

int itemCount(App *app)
{
    int total = 0;
    for (QAction *top : app->menuBar()->actions())
        if (top->menu() != nullptr && top->isVisible())
            total += leafItems(top->menu());
    if (VirtualConsole::instance() != nullptr && VirtualConsole::instance()->addMenu() != nullptr)
        total += leafItems(VirtualConsole::instance()->addMenu());
    return total;
}

/* The <Workspace> attribute @p name in @p path, and whether it is there. */
QString workspaceAttr(const QString &path, const QString &name, bool *present = nullptr)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("<unreadable>");
    QXmlStreamReader xml(&f);
    while (!xml.atEnd())
    {
        if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == QLatin1String("Workspace"))
        {
            if (present != nullptr)
                *present = xml.attributes().hasAttribute(name);
            return xml.attributes().value(name).toString();
        }
    }
    return QStringLiteral("<no workspace>");
}

QStringList barTabs(App *app)
{
    QStringList out;
    for (int i = 0; i < app->m_tab->count(); ++i)
        out << app->m_tab->tabBar()->tabData(i).toString();
    return out;
}

QList<QMenu *> topMenus(App *app)
{
    QList<QMenu *> out;
    for (QAction *top : app->menuBar()->actions())
        if (top->menu() != nullptr)
            out << top->menu();
    return out;
}
}

void Levels_Test::initTestCase()
{
    static QTemporaryDir home;
    QVERIFY(home.isValid());
    qputenv("HOME", home.path().toLocal8Bit());
    qputenv("USERPROFILE", home.path().toLocal8Bit());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    ShowSettingsDialog::setTestMode(true);
    m_app = new App();
    m_app->init();
    m_app->resize(1280, 800);
    m_app->showNormal();
    settle();
    /* A fresh launch with no show (train 053n review): Standard ticked in
       View ▸ Workspace, the status bar's safety controls never hidden. */
    int ticked = 0;
    for (QAction *a : m_app->m_levelActions)
        if (a->isChecked())
        {
            ++ticked;
            QCOMPARE(a->data().toInt(), int(ShowLevel::Standard));
        }
    QCOMPARE(ticked, 1);
    QVERIFY(ShowLevel::instance()->isNeverHidden(m_app->m_statusGrandMasterBox));
    QVERIFY(ShowLevel::instance()->isNeverHidden(m_app->m_statusModeLabel));
}

void Levels_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void Levels_Test::init()
{
    // A new show for each case: Standard, qlcconsole, no Teaching, no PIN.
    m_app->doc()->resetModified();
    m_app->clearDocument();
    m_app->doc()->teachingSettings()->setEnabled(false);
    m_app->doc()->operateSettings()->setPin(QString());
    ShowSettingsDialog::testAnswers().clear();
    m_app->hideViewNotice();
    QCOMPARE(m_app->workspaceView(), App::ConsoleView);
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
}

void Levels_Test::theLevelRoundTripsAndQlc4IgnoresIt()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("levels.qxw"));

    // Standard writes nothing: an untouched show's file does not change.
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    bool present = true;
    workspaceAttr(path, QStringLiteral("Level"), &present);
    QVERIFY(!present);
    QCOMPARE(workspaceAttr(path, QStringLiteral("View")), QStringLiteral("qlcconsole"));

    // Student is saved, beside the view, and read back.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QVERIFY(m_app->doc()->isModified());
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QCOMPARE(workspaceAttr(path, QStringLiteral("Level")), QStringLiteral("student"));
    m_app->clearDocument();
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Standard);
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);

    // Advanced too.
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QCOMPARE(workspaceAttr(path, QStringLiteral("Level")), QStringLiteral("advanced"));

    /* A newer build's level: opens at Standard (logged), and is written
       back as it was (the FeaturesOff rule: never fail, never drop). */
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QByteArray xml = f.readAll();
    f.close();
    xml.replace("Level=\"advanced\"", "Level=\"expert\"");
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(xml);
    f.close();
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("unknown level"));
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Standard);
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QCOMPARE(workspaceAttr(path, QStringLiteral("Level")), QStringLiteral("expert"));
    // Picking Standard there means it: the unknown value is dropped (train
    // 053n review: setLevel() returned early and wrote "expert" back).
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QVERIFY(m_app->doc()->isModified());
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    present = true;
    workspaceAttr(path, QStringLiteral("Level"), &present);
    QVERIFY(!present);
    m_app->doc()->resetModified();
}

void Levels_Test::anOldShowOpensAtStandard()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("old.qxw"));
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    // As QLC+ 4 (or a build before levels) writes it: no Level attribute.
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QByteArray xml = f.readAll();
    f.close();
    xml.replace(" Level=\"student\"", "");
    QVERIFY(!xml.contains("Level=\""));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(xml);
    f.close();

    QStringList standard;
    m_app->clearDocument();
    const int full = menuCount(m_app, &standard);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QVERIFY(menuCount(m_app) < full);
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Standard);
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QStringList after;
    QCOMPARE(menuCount(m_app, &after), full);
    QCOMPARE(after, standard);
    QVERIFY(barTabs(m_app).contains(QStringLiteral("Shows")));
    QVERIFY(m_app->m_statusLevelLabel->isHidden());
    m_app->doc()->resetModified();
}

/* Train 053n review: turning Teaching off kept the PIN-unlocked session
   level on screen while Save wrote the old saved one. */
void Levels_Test::turningTeachingOffKeepsTheLevelOnScreen()
{
    m_app->doc()->teachingSettings()->setEnabled(true);
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("2468")));
    ShowLevel::instance()->setLevel(ShowLevel::Student);
    ShowSettingsDialog::testAnswers() = { QStringLiteral("2468") };
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Advanced);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);

    ShowSettingsDialog::testAnswers() = { QStringLiteral("2468") };     // the PIN to turn it off
    {
        AppSettings dlg(m_app);
        dlg.findChild<QCheckBox *>(QStringLiteral("showSettingsTeaching"))->setChecked(false);
    }
    QVERIFY(!m_app->doc()->teachingSettings()->enabled());
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Advanced);
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("off.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QCOMPARE(workspaceAttr(path, QStringLiteral("Level")), QStringLiteral("advanced"));
    ShowSettingsDialog::testAnswers().clear();
    m_app->doc()->operateSettings()->setPin(QString());
    m_app->clearDocument();
    m_app->doc()->resetModified();
}

/* Train 053n review: a tab the level hides stayed live in a window of its
   own (the Window menu naming it "More Tabs at Standard…"). */
void Levels_Test::aLevelHiddenTabLeavesItsWindow()
{
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    settle();
    const int idx = barTabs(m_app).indexOf(QStringLiteral("Shows"));
    QVERIFY2(idx >= 0, qPrintable(barTabs(m_app).join(", ")));
    QWidget *shows = m_app->m_tab->widget(idx);
    m_app->slotDetachContext(idx);
    settle();
    auto showsWindow = [this, shows]() -> QWidget * {
        for (DetachedContext *dw : m_app->findChildren<DetachedContext *>())
            if (dw->centralWidget() == shows && dw->isVisible())
                return dw;
        return nullptr;
    };
    QVERIFY(showsWindow() != nullptr);
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Shows")));

    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    settle();
    QVERIFY2(showsWindow() == nullptr, "Shows (the Timeline) still open in its own window at Student");
    QVERIFY(!shows->isVisible());
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Shows")));

    // Back at Standard it is a tab on the bar again.
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    settle();
    QVERIFY(showsWindow() == nullptr);
    QVERIFY(barTabs(m_app).contains(QStringLiteral("Shows")));
    m_app->doc()->resetModified();
}

void Levels_Test::aTeachingShowsSavedLevelSurvivesGoingDown()
{
    // A Level 3 handout: Teaching, saved at Standard, with a PIN.
    m_app->doc()->teachingSettings()->setEnabled(true);
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("2468")));
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    m_app->doc()->resetModified();

    // The student steps down: for this session only, nothing to save.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Standard);
    QVERIFY(!m_app->doc()->isModified());
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Shows")));

    // And back up to the saved level without the PIN (no answer queued:
    // a prompt would read as Cancel).
    ShowSettingsDialog::testAnswers().clear();
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QVERIFY(!ShowLevel::instance()->hasSessionLevel());
    QVERIFY(!ShowLevel::instance()->unlocked());

    // Above it still asks.
    QVERIFY(!m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);

    // Saved while down, the copy reopens at Standard.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("handout.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    bool present = true;
    workspaceAttr(path, QStringLiteral("Level"), &present);
    QVERIFY(!present);
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QVERIFY(m_app->doc()->teachingSettings()->enabled());
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    m_app->doc()->resetModified();
}

void Levels_Test::teachingSetsStudentAndThePinUnlocksForTheSession()
{
    TeachingSettings *teach = m_app->doc()->teachingSettings();
    ShowOperate *op = m_app->doc()->operateSettings();

    // Turning Teaching on (Settings ▸ Teaching) sets the Student level (Q341).
    {
        AppSettings dlg(m_app);
        dlg.findChild<QCheckBox *>(QStringLiteral("showSettingsTeaching"))->setChecked(true);
    }
    QVERIFY(teach->enabled());
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);
    QVERIFY(m_app->m_statusLevelLabel->isVisibleTo(m_app->statusBar()));
    QCOMPARE(m_app->m_statusLevelLabel->text(), QStringLiteral("STUDENT"));
    QVERIFY(op->setPin(QStringLiteral("2468")));

    // Going up asks the PIN: a wrong one changes nothing.
    ShowSettingsDialog::testAnswers() = { QStringLiteral("1111") };
    QVERIFY(!m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Shows")));
    // Cancel neither.
    ShowSettingsDialog::testAnswers().clear();
    QVERIFY(!m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);

    // The PIN: Standard for this session; the saved level stays Student.
    ShowSettingsDialog::testAnswers() = { QStringLiteral("2468") };
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);
    QVERIFY(ShowLevel::instance()->unlocked());
    QVERIFY(barTabs(m_app).contains(QStringLiteral("Shows")));
    QVERIFY(ShowSettingsDialog::testAnswers().isEmpty());

    // Asked once: Advanced, down and up again without asking.
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Advanced);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));     // going down never asks
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);

    // Never saved: the file says Student, and it reopens locked (Q342).
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("class.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QCOMPARE(workspaceAttr(path, QStringLiteral("Level")), QStringLiteral("student"));
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QVERIFY(m_app->doc()->teachingSettings()->enabled());
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    QVERIFY(!ShowLevel::instance()->unlocked());
    ShowSettingsDialog::testAnswers().clear();
    QVERIFY(!m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);

    // The Teaching chip offers the unlock, rather than a new menu item.
    ShowSettingsDialog::testAnswers() = { QStringLiteral("2468") };
    QTimer::singleShot(0, m_app, []() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *m = qobject_cast<QMenu *>(w))
                if (m->objectName() == QLatin1String("teachingMenu"))
                {
                    QAction *unlock = m->findChild<QAction *>(QStringLiteral("teachingUnlockStandard"));
                    QVERIFY(unlock != nullptr);
                    unlock->trigger();
                    m->close();
                }
    });
    m_app->showTeachingMenu();
    settle();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);

    // With no PIN, Teaching still resets to Student but asks nothing.
    m_app->clearDocument();
    {
        AppSettings dlg(m_app);
        dlg.findChild<QCheckBox *>(QStringLiteral("showSettingsTeaching"))->setChecked(true);
    }
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    ShowSettingsDialog::testAnswers().clear();
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);
    m_app->doc()->resetModified();
}

void Levels_Test::theHandoutCarriesItsLevel()
{
    QTemporaryDir dir;
    HandoutOptions options;
    QCOMPARE(options.level, int(ShowLevel::Student));       // Student by default
    options.path = dir.filePath(QStringLiteral("Lesson.qlcc"));
    QString why;
    QVERIFY2(m_app->writeStudentHandout(options, &why), qPrintable(why));
    QCOMPARE(workspaceAttr(options.path, QStringLiteral("Level")), QStringLiteral("student"));
    // The open show is left as it is.
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Standard);
    QCOMPARE(m_app->m_levelSaveOverride, -1);

    // A Level 3 handout at Standard: nothing written, so it opens at Standard.
    options.path = dir.filePath(QStringLiteral("Lesson3.qlcc"));
    options.level = ShowLevel::Standard;
    QVERIFY2(m_app->writeStudentHandout(options, &why), qPrintable(why));
    bool present = true;
    workspaceAttr(options.path, QStringLiteral("Level"), &present);
    QVERIFY(!present);

    // Opened, it is a Teaching show at its level.
    options.path = dir.filePath(QStringLiteral("Lesson1.qlcc"));
    options.level = ShowLevel::Student;
    QVERIFY2(m_app->writeStudentHandout(options, &why), qPrintable(why));
    QCOMPARE(m_app->loadXML(options.path), QFile::NoError);
    QVERIFY(m_app->doc()->teachingSettings()->enabled());
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    m_app->doc()->resetModified();
}

void Levels_Test::theMenuCountFallsOrStaysFlat()
{
    /* Origin/main 63dafbfa4 had 70 top-level entries in the qlcconsole view.
       Standard pays for the levels (Clear Hold at End and Shift-Click a Tab
       left their menus); Student falls by a quarter. Raising either number
       means changing this test, with the reason in the commit. */
    QStringList standard, student, advanced;
    /* Item by item (submenus opened, the VC's Add menu in): the same three
       levels. kBefore is origin/main 63dafbfa4's count; the level adds its
       three radio items inside View > Workspace, and Standard pays them
       back (Clear Hold at End, Shift-Click a Tab, the VC's Programmer Frame
       wizard), so it holds flat. 99 since 2026-12-03: File > Control
       Surfaces... is one item more, an exception decided Q420 (a Logic-style
       home for boards; Desk Set-Up was never in File). 100 since 2026-12-24:
       the VC's Add menu has New Hazards, the widget the owner asked for
       2026-12-23 ("shoudl show hazards in that screen and a VC widget as
       well"); at Student it is one more too, greyed with the rest of Add:
       77. Student 76 since
       2026-12-18: View > Tips is one item more, the owner's pick (both View >
       Tips and Settings ▸ Appearance ▸ Tips, docs/design/TIPS.md). 106 and 83 since 2026-12-24: six more stages in
       File > New from Template, the owner's ask ("we need more templates to
       open"); one closed submenu, as before. 107 and 84:
       Help > What Wins is one item more, asked for by the owner 2026-12-23
       ("have off the help readily available"), at every level. 108 and 85:
       Window > Crew Calls... is one item more, asked for by the owner
       2026-12-28 ("we should have a window or menu item for calls if we're
       gonna manage them .. having that buried in the cue stack makes it
       really hard to find"), at every level. */
    const int kBefore = 108;
    const int itemsAtStandard = itemCount(m_app);
    QVERIFY2(itemsAtStandard <= kBefore, qPrintable(QString::number(itemsAtStandard)));
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    const int itemsAtStudent = itemCount(m_app);
    QVERIFY2(itemsAtStudent <= 85, qPrintable(QString::number(itemsAtStudent)));
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(itemCount(m_app), itemsAtStandard);
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));

    const int atStandard = menuCount(m_app, &standard);
    // 69 since 2026-12-03: Control > Control Surfaces... (Q420's decided exception).
    // 70 since 2026-12-23: Help > What Wins, as above.
    // 71 since 2026-12-28: Window > Crew Calls..., as above.
    // 72 since 2026-12-29: File > Earlier Saves, the way back from a bad save
    // (the owner's yes to "keep the last 10", with a way in the app to open
    // one); a submenu, at every level.
    QVERIFY2(atStandard <= 72, qPrintable(standard.join(QStringLiteral(", "))));
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    const int atStudent = menuCount(m_app, &student);
    QVERIFY2(atStudent <= 55, qPrintable(student.join(QStringLiteral(", "))));
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    // Advanced adds only inside Settings and Help ▸ Troubleshooting.
    QCOMPARE(menuCount(m_app, &advanced), atStandard);
    QCOMPARE(advanced, standard);
    // The level items themselves are inside View ▸ Workspace, not on top.
    QMenu *workspace = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("viewWorkspaceMenu"));
    QVERIFY(workspace != nullptr);
    for (const char *name : { "viewLevelStudent", "viewLevelStandard", "viewLevelAdvanced" })
    {
        QAction *a = workspace->findChild<QAction *>(QString::fromLatin1(name));
        QVERIFY2(a != nullptr && workspace->actions().contains(a), name);
    }
    m_app->doc()->resetModified();
}

void Levels_Test::theFileMenuIsGroupedAndControlSurfacesIsInControl()
{
    QMenu *file = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("fileMenu"));
    QMenu *control = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("controlMenu"));
    QVERIFY(file != nullptr && control != nullptr);
    // The File menu's groups, by object name ("|" a separator), as they are in the menu.
    QStringList groups;
    QString group;
    for (QAction *a : file->actions())
    {
        if (a->isSeparator())
        {
            if (!group.isEmpty())
                groups << group;
            group.clear();
            continue;
        }
        QString name = a->menu() != nullptr ? a->menu()->objectName() : a->objectName();
        if (name.isEmpty())
            name = a->text().remove(QLatin1Char('&'));
        group += (group.isEmpty() ? QString() : QStringLiteral(",")) + name;
    }
    if (!group.isEmpty())
        groups << group;
    QVERIFY2(groups.size() >= 4, qPrintable(groups.join(QStringLiteral(" | "))));
    QVERIFY2(groups.at(0).endsWith(QStringLiteral("fileImportMenu")), qPrintable(groups.at(0)));
    QVERIFY2(groups.at(0).contains(QStringLiteral("Open Recent")), qPrintable(groups.at(0)));
    QVERIFY2(groups.at(0).indexOf(QStringLiteral("Open Recent")) < groups.at(0).indexOf(QStringLiteral("fileImportMenu")),
             qPrintable(groups.at(0)));
    QVERIFY2(groups.at(1).endsWith(QStringLiteral("fileCollectForTransfer")), qPrintable(groups.at(1)));
    QCOMPARE(groups.at(2), QStringLiteral("fileShowSettings,fileUpgradeShow"));
    QVERIFY2(groups.at(3).contains(QStringLiteral("fileQuit")), qPrintable(groups.at(3)));
    // Control Surfaces… is not File's: it is first in Control, with its line under it.
    for (QAction *a : file->actions())
        QVERIFY2(!a->text().contains(QStringLiteral("Control Sur")), qPrintable(a->text()));
    QAction *surfaces = control->actions().value(0);
    QVERIFY(surfaces != nullptr);
    QCOMPARE(surfaces->objectName(), QStringLiteral("controlSurfaces"));
    QCOMPARE(surfaces->text(), QStringLiteral("Control Sur&faces…"));
    QVERIFY(control->actions().value(1)->isSeparator());
    // Its level key is kept: folded at Student, named on Control's More line, back at Standard.
    QCOMPARE(surfaces->property("levelKey").toString(), QStringLiteral("file.controlsurfaces"));
    QVERIFY(surfaces->isVisible());
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QVERIFY(!surfaces->isVisible());
    QAction *more = ShowLevel::instance()->moreLine(control);
    QVERIFY(more != nullptr && more->isVisible());
    QString offered;
    QMetaObject::Connection c = connect(ShowLevel::instance(), &ShowLevel::switchOffered, this,
                                        [&offered](int, const QString &text) { offered = text; });
    more->trigger();
    disconnect(c);
    QVERIFY2(offered.contains(QStringLiteral("Control Surfaces…")), qPrintable(offered));
    // File's More line still offers what it folds.
    QAction *fileMore = ShowLevel::instance()->moreLine(file);
    QVERIFY(fileMore != nullptr && fileMore->isVisible());
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QVERIFY(surfaces->isVisible());
    // It opens the window, as before.
    surfaces->trigger();
    QWidget *window = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->objectName() == QLatin1String("controlSurfacesWindow") && w->isVisible())
            window = w;
    QVERIFY(window != nullptr);
    window->close();
    m_app->doc()->resetModified();
}

void Levels_Test::onlySettingsAboutAndQuitLeaveTheirMenus()
{
    /* Build 6007 on a Mac: Show Settings… and Control Surfaces… could not be
       found. Qt's default TextHeuristicRole moves an item by its words on a
       Mac ("Settings", "Options", "Setup", "Config", "Preferences" first: to
       the app menu as Preferences, only one kept; "About", "Quit"). Every
       item of the bar has its role set, and only Settings…, About and Quit
       go to the application menu: everything else stays where it is put.
       (The native menu cannot be read offscreen; what Qt is given is held.) */
    // Each menu as it opens (Open Recent, the Window list, the footer's chips are made then).
    std::function<void(QMenu *)> open = [&](QMenu *menu) {
        emit menu->aboutToShow();
        for (QAction *a : menu->actions())
            if (a->menu() != nullptr)
                open(a->menu());
    };
    for (QMenu *menu : topMenus(m_app))
        open(menu);
    QStringList heuristic, moved;
    std::function<void(QMenu *)> walk = [&](QMenu *menu) {
        for (QAction *a : menu->actions())
        {
            if (a->menuRole() == QAction::TextHeuristicRole)
                heuristic << a->text();
            else if (a->menuRole() != QAction::NoRole)
                moved << QStringLiteral("%1=%2").arg(a->objectName()).arg(int(a->menuRole()));
            if (a->menu() != nullptr)
                walk(a->menu());
        }
    };
    for (QMenu *menu : topMenus(m_app))
        walk(menu);
    for (QAction *top : m_app->menuBar()->actions())
        QVERIFY2(top->menuRole() == QAction::NoRole, qPrintable(top->text()));
    QVERIFY2(heuristic.isEmpty(), qPrintable(heuristic.join(QStringLiteral(", "))));
    moved.sort();
    QCOMPARE(moved, QStringList({ QStringLiteral("appSettings=%1").arg(int(QAction::PreferencesRole)),
                                  QStringLiteral("fileQuit=%1").arg(int(QAction::QuitRole)),
                                  QStringLiteral("helpAbout=%1").arg(int(QAction::AboutRole)) }));

    // Show Settings… in File and Control Surfaces… first in Control, kept there.
    QMenu *file = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("fileMenu"));
    QMenu *control = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("controlMenu"));
    QVERIFY(file != nullptr && control != nullptr);
    QAction *show = m_app->findChild<QAction *>(QStringLiteral("fileShowSettings"));
    QVERIFY(show != nullptr && file->actions().contains(show));
    QCOMPARE(show->menuRole(), QAction::NoRole);
    QAction *surfaces = control->actions().value(0);
    QVERIFY(surfaces != nullptr);
    QCOMPARE(surfaces->objectName(), QStringLiteral("controlSurfaces"));
    QCOMPARE(surfaces->menuRole(), QAction::NoRole);

    // An item added later is held the same way, and a submenu's items too.
    QAction *later = file->addAction(QStringLiteral("Settings and Options"));
    QCOMPARE(later->menuRole(), QAction::NoRole);
    QMenu *sub = file->addMenu(QStringLiteral("Setup"));
    QAction *inSub = sub->addAction(QStringLiteral("Preferences"));
    QCOMPARE(sub->menuAction()->menuRole(), QAction::NoRole);
    QCOMPARE(inSub->menuRole(), QAction::NoRole);
    file->removeAction(later);
    file->removeAction(sub->menuAction());
    delete later;
    delete sub;
    m_app->doc()->resetModified();
}

void Levels_Test::upgradeThisShowShowsOnlyWithSomethingToUpgrade()
{
    QAction *upgrade = m_app->findChild<QAction *>(QStringLiteral("fileUpgradeShow"));
    QVERIFY(upgrade != nullptr);
    QCOMPARE(CueRunner::upgradeAction(), upgrade);
    // A new show: nothing to upgrade, so no Upgrade This Show… (nor on a More line).
    m_app->updateUpgradeAvailable();
    QVERIFY(!upgrade->isVisible());
    QVERIFY(!ShowLevel::isAvailable(upgrade));
    // A cue-list chaser (a step with a note) comes, as an import brings one: it is back by itself.
    Doc *doc = m_app->doc();
    Scene *scene = new Scene(doc);
    scene->setName(QStringLiteral("Top"));
    QVERIFY(doc->addFunction(scene));
    Chaser *chaser = new Chaser(doc);
    chaser->setName(QStringLiteral("Act 1"));
    ChaserStep step(scene->id());
    step.note = QStringLiteral("House to half");
    chaser->addStep(step);
    QVERIFY(doc->addFunction(chaser));
    QTRY_VERIFY(upgrade->isVisible());
    QVERIFY(ShowLevel::isAvailable(upgrade));
    // At Student it folds as before (Standard's), and File's More line names it.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QVERIFY(!upgrade->isVisible());
    QVERIFY(upgrade->property("levelFolded").toBool());
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QVERIFY(upgrade->isVisible());
    // The chaser goes: Upgrade goes with it, at every level, and no More line names it.
    QVERIFY(doc->deleteFunction(chaser->id()));
    QTRY_VERIFY(!upgrade->isVisible());
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QVERIFY(!upgrade->isVisible());
    QVERIFY(!upgrade->property("levelFolded").toBool());
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QVERIFY(!upgrade->isVisible());
    // The Run tab's empty state follows the same rule: no button, and says how to start one.
    {
        CueRunner runner(doc, CueRunner::Full);
        runner.show();
        runner.refresh();
        QVERIFY(runner.isEmptyStateShown());
        QVERIFY(!runner.upgradeButton()->isVisible());
        QLabel *why = runner.findChild<QLabel *>(QStringLiteral("crEmptyText"));
        QVERIFY(why != nullptr);
        QVERIFY2(why->text().contains(QStringLiteral("+ Production")), qPrintable(why->text()));
    }
    m_app->doc()->resetModified();
}

void Levels_Test::aStudentShowSavedOnFunctionsOpensQuietly()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("student.qxw"));
    // The Everything view has a Functions tab for the level to take away.
    m_app->chooseWorkspaceView(App::EverythingView);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QCOMPARE(m_app->workspaceView(), App::EverythingView);
    QVERIFY(m_app->levelHiddenTabs().contains(QStringLiteral("Functions")));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    // The show was last saved with the Functions tab in front (a Standard session).
    xml.replace(QRegularExpression(QStringLiteral(" CurrentWindow=\"[^\"]*\"")), QString());
    xml.replace(QStringLiteral("<Workspace "),
                QStringLiteral("<Workspace CurrentWindow=\"FunctionManager\" "));
    QVERIFY(xml.contains(QStringLiteral("CurrentWindow=\"FunctionManager\"")));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(xml.toUtf8());
    f.close();

    m_app->clearDocument();
    m_app->hideViewNotice();
    m_app->statusBar()->clearMessage();
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);
    settle();

    // Quiet: no notice line, no Switch button; the Functions tab is not on screen.
    QVERIFY(!m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY(!m_app->m_viewNoticeButton->isVisibleTo(m_app));
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Functions")));
    // The footer says why, in one line.
    const QString said = m_app->statusBar()->currentMessage();
    QVERIFY2(said.contains(QStringLiteral("Functions")) && said.contains(QStringLiteral("Standard")),
             qPrintable(said));
    m_app->doc()->resetModified();
}

void Levels_Test::aGreyedFooterChipSaysItsLevelOnItsFace()
{
    ShowLevel *level = ShowLevel::instance();
    EditLiveChip *chip = m_app->editLiveChip();
    QVERIFY(chip != nullptr);
    level->setLevel(ShowLevel::Student);
    level->apply();
    QTest::qWait(30);
    QCOMPARE(chip->chip()->text(), QStringLiteral("Edit Live \u00B7 Standard"));
    QVERIFY2(chip->chip()->toolTip().contains(QStringLiteral("Standard")), qPrintable(chip->chip()->toolTip()));

    /* Branson's path (build 4910): Operate, the chip in the footer, a real
       click on it -- through the window, as the mouse does. It was greyed
       with setEnabled(false) and took no click at all. */
    m_app->doc()->setMode(Doc::Operate);
    QTest::qWait(30);
    chip->show();                  // the board that shows it in Operate (no MIDI here)
    QTest::qWait(30);
    QVERIFY(chip->chip()->isVisible());
    QVERIFY(chip->chip()->isEnabled());
    m_app->hideViewNotice();
    QSignalSpy offered(level, &ShowLevel::switchOffered);
    QWindow *win = m_app->windowHandle();
    QVERIFY(win != nullptr);
    QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier,
                      chip->chip()->mapTo(m_app, chip->chip()->rect().center()));
    QTest::qWait(30);
    QCOMPARE(offered.count(), 1);
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("Standard")),
             qPrintable(m_app->m_viewNoticeText->text()));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Switch to Standard"));
    // The click refused the action: Edit Live stays off.
    QVERIFY(!m_app->doc()->controlMap()->editLive()->isOn());

    // Switch: the face is plain again.
    m_app->m_viewNoticeButton->click();
    QTest::qWait(30);
    QCOMPARE(chip->chip()->text(), QStringLiteral("Edit Live"));
    QVERIFY(chip->chip()->isEnabled());
    m_app->doc()->setMode(Doc::Design);
    QTest::qWait(30);
}

/* S (docs/design/STUDENT_STAGE.md): at Student the Rig Overview's picture
   sits in the Run tab beside the list and in the Show Tree under the cue
   page -- no window to find. Other levels: not there (nor drawn). */
void Levels_Test::theStageSitsBesideTheWorkAtStudent()
{
    ShowLevel *level = ShowLevel::instance();
    auto runTab = [this]() -> CueRunner * {
        for (CueRunner *r : m_app->findChildren<CueRunner *>())
            if (r->runnerSize() == CueRunner::Full)
                return r;
        return nullptr;
    };
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    QVERIFY(runTab() != nullptr);
    auto shown = [](StagePane *p) { return p != nullptr && !p->isHidden(); };
    QVERIFY(!shown(view->stagePane()));
    QVERIFY(!shown(runTab()->stagePane()));

    level->setLevel(ShowLevel::Student);
    level->apply();
    QTest::qWait(30);
    QVERIFY(shown(view->stagePane()));
    QVERIFY(shown(runTab()->stagePane()));
    StagePane *pane = runTab()->stagePane();
    // The same renderer as the Rig Overview, live, and its three controls.
    QVERIFY(pane->view() != nullptr && pane->view()->liveValues());
    QVERIFY(pane->findChild<QToolButton *>("stagePaneViewMenu") != nullptr);
    QVERIFY(pane->findChild<QToolButton *>("stagePaneFit") != nullptr);
    QVERIFY(pane->findChild<QToolButton *>("stagePanePopOut") != nullptr);
    QCOMPARE(pane->liveText(), QStringLiteral("Nothing playing"));

    // Blackout keeps the lights off the picture: said on it, with the way out.
    m_app->doc()->inputOutputMap()->setBlackout(true);
    QTest::qWait(30);
    QCOMPARE(pane->blockedText(), QStringLiteral("Not showing the lights: Blackout is on."));
    QVERIFY(!pane->findChild<QWidget *>("stagePaneBlocked")->isHidden());
    pane->findChild<QPushButton *>("stagePaneBlockedFix")->click();
    QVERIFY(!m_app->doc()->inputOutputMap()->blackout());
    QVERIFY(pane->findChild<QWidget *>("stagePaneBlocked")->isHidden());

    level->setLevel(ShowLevel::Standard);
    level->apply();
    QTest::qWait(30);
    QVERIFY(!shown(view->stagePane()));
    QVERIFY(!shown(runTab()->stagePane()));
}

void Levels_Test::aShowSavedAtStudentOpensWithItsStudentPages()
{
    /* 2026-12-20 critical pass: the level is read with changed() blocked,
       so a show saved at Student opened with Standard's cue page and no
       stage pane until the level was changed by hand. */
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("student.qxw"));
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Standard);
    QVERIFY(!view->studentCuePage());

    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCoreApplication::processEvents();
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);
    QVERIFY(view->studentCuePage());
    QVERIFY(view->stagePane() != nullptr && !view->stagePane()->isHidden());

    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QCoreApplication::processEvents();
    QVERIFY(!view->studentCuePage());
    m_app->doc()->resetModified();
}

void Levels_Test::aHiddenTabIsInTheWindowMenuSwitchLine()
{
    QAction *more = m_app->m_windowMoreTabs;
    QVERIFY(more != nullptr);
    QVERIFY(!more->isVisible());
    QVERIFY(barTabs(m_app).contains(QStringLiteral("Shows")));

    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    const QStringList tabs = barTabs(m_app);
    for (const QString &t : { QStringLiteral("Build"), QStringLiteral("Functions"),
                              QStringLiteral("Simple Desk"), QStringLiteral("Shows") })
        QVERIFY2(!tabs.contains(t), qPrintable(t));
    for (const QString &t : { QStringLiteral("Connections"), QStringLiteral("Fixtures"),
                              QStringLiteral("Lighting Studio"), QStringLiteral("Show Tree"),
                              QStringLiteral("Virtual Console"), QStringLiteral("Run") })
        QVERIFY2(tabs.contains(t), qPrintable(t));

    // One line in the Window menu, naming them; their jumps are gone.
    QVERIFY(more->isVisible());
    QCOMPARE(more->text(), QString::fromUtf8("More Tabs at Standard…"));
    for (QAction *jump : m_app->m_windowJumps)
    {
        const QString label = jump->data().toString();
        QCOMPARE(jump->isVisible(), !m_app->levelHiddenTabs().contains(label));
    }
    for (const QString &t : { QStringLiteral("Build"), QStringLiteral("Simple Desk"), QStringLiteral("Timeline") })
        QVERIFY2(more->toolTip().contains(t), qPrintable(more->toolTip()));

    // It says so in the notice line, with the switch, and the switch works.
    more->trigger();
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY(m_app->m_viewNoticeText->text().contains(QStringLiteral("Simple Desk")));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Switch to Standard"));
    m_app->m_viewNoticeButton->click();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QVERIFY(barTabs(m_app).contains(QStringLiteral("Shows")));
    QVERIFY(!more->isVisible());

    // A path to a hidden tab (a link, a button) is the same notice, never a
    // silent raise.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    m_app->hideViewNotice();
    m_app->showContext(QStringLiteral("Simple Desk"));
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Simple Desk")));
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Switch to Standard"));
    m_app->showFunctions();
    QCOMPARE(m_app->workspaceView(), App::ConsoleView);
    QVERIFY(!barTabs(m_app).contains(QStringLiteral("Functions")));
    m_app->doc()->resetModified();
}

void Levels_Test::safetyControlsAreNeverHidden()
{
    const QList<QAction *> safety = {
        m_app->m_controlPanicAction, m_app->m_controlBlackoutAction, m_app->m_controlBlindAction,
        m_app->m_cueGoAction, m_app->m_cueBackAction, m_app->m_cueSubGoAction,
        m_app->m_cueSubBackAction, m_app->m_modeToggleAction };
    for (QAction *a : safety)
        QVERIFY(a != nullptr);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    // bind() refuses them, whatever key it is asked for.
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("never hidden"));
    ShowLevel::instance()->bind(m_app->m_controlPanicAction, QStringLiteral("file.import"));
    ShowLevel::instance()->apply();
    for (QAction *a : safety)
    {
        QVERIFY2(a->isVisible(), qPrintable(a->text()));
        QVERIFY2(!a->property("levelKey").isValid(), qPrintable(a->text()));
        QVERIFY2(ShowLevel::instance()->isNeverHidden(a), qPrintable(a->text()));
    }
    QVERIFY(m_app->m_controlPanicAction->isEnabled());
    // The Grand Master and the readiness footer: never bound, never hidden.
    QVERIFY(ShowLevel::instance()->isNeverHidden(m_app->m_statusGrandMasterBox));
    QVERIFY(ShowLevel::instance()->isNeverHidden(m_app->m_statusModeLabel));
    QVERIFY(!m_app->m_statusModeLabel->property("levelFolded").toBool());
    // In the Control menu at Student: the mode, Blackout, Stop All and the GO keys.
    QMenu *control = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("controlMenu"));
    QVERIFY(control != nullptr);
    for (QAction *a : safety)
        if (a != m_app->m_controlBlindAction)
            QVERIFY2(control->actions().contains(a), qPrintable(a->text()));
    m_app->doc()->resetModified();
}

void Levels_Test::everyLevelHiddenItemHasASwitchPath()
{
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    int folded = 0;
    QStringList menusWithFolds;
    for (QMenu *menu : topMenus(m_app))
    {
        QList<QAction *> mine;
        for (QAction *a : menu->actions())
            if (a->property("levelFolded").toBool())
                mine << a;
        if (mine.isEmpty())
            continue;
        folded += mine.size();
        const QString title = menu->title().remove(QLatin1Char('&'));
        menusWithFolds << title;
        // Its More line, last, in its own band.
        QAction *more = ShowLevel::instance()->moreLine(menu);
        QVERIFY2(more != nullptr && more->isVisible(), qPrintable(title));
        QCOMPARE(more->text(), QString::fromUtf8("More at Standard…"));
        QCOMPARE(menu->actions().last(), more);
        const int at = menu->actions().indexOf(more);
        // The band above it ends with a separator (or the menu is the line).
        bool bandOk = true;
        for (int i = at - 1; i >= 0; --i)
        {
            QAction *a = menu->actions().at(i);
            if (!a->isVisible())
                continue;
            bandOk = a->isSeparator();
            break;
        }
        QVERIFY2(bandOk, qPrintable(title + ": the More line is not in its own band"));
        // It names each folded item, and offers the switch.
        m_app->hideViewNotice();
        more->trigger();
        QVERIFY2(m_app->m_viewNotice->isVisibleTo(m_app), qPrintable(title));
        for (QAction *a : mine)
        {
            const QString t = a->text().remove(QLatin1Char('&'));
            QVERIFY2(m_app->m_viewNoticeText->text().contains(t),
                     qPrintable(title + ": " + t + " not named in: " + m_app->m_viewNoticeText->text()));
        }
        QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Switch to Standard"));
        // Switch, and they are back.
        m_app->m_viewNoticeButton->click();
        QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
        for (QAction *a : mine)
            QVERIFY2(a->isVisible(), qPrintable(title + ": " + a->text()));
        QVERIFY(!more->isVisible());
        QVERIFY(m_app->requestLevel(ShowLevel::Student));
    }
    QVERIFY2(folded >= 12, qPrintable(QString::number(folded)));
    for (const QString &t : { QStringLiteral("File"), QStringLiteral("View"), QStringLiteral("Fixtures"),
                              QStringLiteral("Control") })
        QVERIFY2(menusWithFolds.contains(t), qPrintable(menusWithFolds.join(QStringLiteral(", "))));

    // And a Teaching show's Switch asks the PIN first.
    m_app->doc()->teachingSettings()->setEnabled(true);
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("1357")));
    m_app->offerLevelSwitch(ShowLevel::Standard, QStringLiteral("test"));
    ShowSettingsDialog::testAnswers() = { QStringLiteral("0000") };
    m_app->m_viewNoticeButton->click();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    m_app->offerLevelSwitch(ShowLevel::Standard, QStringLiteral("test"));
    ShowSettingsDialog::testAnswers() = { QStringLiteral("1357") };
    m_app->m_viewNoticeButton->click();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    m_app->doc()->resetModified();
}

void Levels_Test::theRegistryIsWhole()
{
    // Every key bound has a row.
    for (const QString &key : ShowLevel::instance()->boundKeys())
        QVERIFY2(LevelRegistry::row(key) != nullptr, qPrintable(key));

    // Every row is bound somewhere in ui/src (a tab row names a real tab),
    // but the follow-ups (Q343's settings still to be built).
    QString all;
    QDirIterator it(QStringLiteral(UI_SRC_DIR), { QStringLiteral("*.cpp") }, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        const QString path = it.next();
        if (path.endsWith(QLatin1String("levelregistry.cpp")))
            continue;
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            all += QString::fromUtf8(f.readAll());
    }
    QVERIFY(all.size() > 100000);
    QStringList keys;
    for (const LevelRegistry::Row &r : LevelRegistry::rows())
    {
        QVERIFY2(!keys.contains(r.key), qPrintable(QStringLiteral("two rows for ") + r.key));
        keys << r.key;
        QVERIFY2(!r.words.isEmpty(), qPrintable(r.key));
        if (r.followUp)
            continue;
        if (r.treatment == ShowLevel::Tab)
        {
            QVERIFY2(App::tabKeys().contains(r.tab), qPrintable(r.key + ": " + r.tab));
            continue;
        }
        QVERIFY2(all.contains(QStringLiteral("\"%1\"").arg(r.key)),
                 qPrintable(r.key + " has a row but nothing binds it"));
    }
    // Nothing Student-level in the table: Student is everything Levels 0-2
    // use (Q340), and the table only lists what is above it.
    for (const LevelRegistry::Row &r : LevelRegistry::rows())
        QVERIFY2(r.level > ShowLevel::Student, qPrintable(r.key));
    // Standard stays today's surface but for the script editor and its
    // settings (Q343), and Connections' second page (2026-12-30).
    for (const LevelRegistry::Row &r : LevelRegistry::rows())
        if (r.level == ShowLevel::Advanced && !r.followUp)
            QVERIFY2(QStringList({ QStringLiteral("effects.script"), QStringLiteral("settings.scripts"),
                                   QStringLiteral("settings.engine"), QStringLiteral("values.rawbesidenames"),
                                   QStringLiteral("connections.universes") })
                         .contains(r.key),
                     qPrintable(r.key));
}

void Levels_Test::classicActsAsAdvancedAndStudentLeavesIt()
{
    QStringList standard;
    const int full = menuCount(m_app, &standard);
    m_app->chooseWorkspaceView(App::ClassicView);
    QCOMPARE(m_app->workspaceView(), App::ClassicView);
    QVERIFY(!ShowLevel::instance()->applies());
    QCOMPARE(ShowLevel::instance()->effectiveLevel(), ShowLevel::Advanced);

    // Student, picked in Classic: the qlcconsole view, with the way back.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QCOMPARE(m_app->workspaceView(), App::ConsoleView);
    QCOMPARE(ShowLevel::instance()->effectiveLevel(), ShowLevel::Student);
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Back to Classic QLC+"));
    QVERIFY(menuCount(m_app) < full);
    m_app->m_viewNoticeButton->click();
    QCOMPARE(m_app->workspaceView(), App::ClassicView);
    // Classic shows QLC+'s tabs in full: nothing is folded there.
    for (QMenu *menu : topMenus(m_app))
        for (QAction *a : menu->actions())
            QVERIFY2(!a->property("levelFolded").toBool(), qPrintable(a->text()));
    QVERIFY(m_app->m_statusLevelLabel->isHidden());
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);

    // Saved like that, it reopens in the qlcconsole view, at Student.
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("classic.qxw"));
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    QCOMPARE(workspaceAttr(path, QStringLiteral("View")), QStringLiteral("classic"));
    QCOMPARE(m_app->loadXML(path), QFile::NoError);
    QCOMPARE(m_app->workspaceView(), App::ConsoleView);
    QCOMPARE(ShowLevel::instance()->effectiveLevel(), ShowLevel::Student);
    QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Back to Classic QLC+"));

    // In a Teaching show, Back to Classic QLC+ asks the PIN.
    m_app->doc()->teachingSettings()->setEnabled(true);
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("8642")));
    ShowSettingsDialog::testAnswers() = { QStringLiteral("0000") };
    m_app->chooseWorkspaceView(App::ClassicView);
    QCOMPARE(m_app->workspaceView(), App::ConsoleView);
    ShowSettingsDialog::testAnswers() = { QStringLiteral("8642") };
    m_app->chooseWorkspaceView(App::ClassicView);
    QCOMPARE(m_app->workspaceView(), App::ClassicView);
    m_app->doc()->resetModified();
}

void Levels_Test::theL2RowsGreyAndSayTheirLevel()
{
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    QList<QWidget *> treeRows;
    for (QWidget *w : std::initializer_list<QWidget *>{
             view->findChild<QWidget *>(QStringLiteral("stOpenWorkbench")), view->m_listMib, view->m_cueNoMib, view->m_moveInBlack,
             view->m_cueMix, view->m_cueColour, view->m_cueTcRow, view->m_listFollowTc, view->m_prodTimecode,
             view->m_listConvert, view->m_listDetach })
        treeRows.append(w);
    for (QWidget *w : treeRows)
        QVERIFY(w != nullptr);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    for (QWidget *w : treeRows)
    {
        QVERIFY2(!w->isEnabled(), qPrintable(w->objectName()));
        QVERIFY2(w->toolTip().contains(QStringLiteral("Standard level")), qPrintable(w->objectName() + ": " + w->toolTip()));
    }
    // Something that re-enables a greyed row (a page refresh) does not win.
    view->m_cueMix->setEnabled(true);
    view->m_cueMix->setToolTip(QStringLiteral("its own words"));
    settle();
    QVERIFY(!view->m_cueMix->isEnabled());
    QVERIFY(view->m_cueMix->toolTip().contains(QStringLiteral("Standard level")));
    // What a lesson of course Levels 0-2 uses stays whole.
    for (const QString &name : { QStringLiteral("stNewProduction"), QStringLiteral("stRecord"),
                                 QStringLiteral("stNewSubCue"), QStringLiteral("stMerge") })
        if (QWidget *w = view->findChild<QWidget *>(name))
            QVERIFY2(!w->property("levelKey").isValid(), qPrintable(name));
    QVERIFY(view->m_cueBase->isEnabled() || !view->m_cueBase->property("levelKey").isValid());

    // Fixtures: the inventory and the patch list's paperwork, greyed.
    FixtureManager *fm = FixtureManager::instance();
    QVERIFY(fm != nullptr);
    for (QAction *a : { fm->m_addAction, fm->m_addInventoryAction, fm->m_patchInventoryAction,
                        fm->m_addRGBAction, fm->m_removeAction })
    {
        QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
        QVERIFY2(a->toolTip().contains(QStringLiteral("Standard level")), qPrintable(a->text()));
    }
    // The Lighting Studio's overlay box keeps Normal and Stage only, and says why.
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr);
    QStringList overlays;
    for (int i = 0; i < mon->m_overlayCombo->count(); ++i)
        overlays << mon->m_overlayCombo->itemText(i);
    QCOMPARE(overlays, QStringList({ QStringLiteral("Normal"), QStringLiteral("Stage only") }));
    QVERIFY(mon->m_overlayCombo->toolTip().contains(QStringLiteral("Standard level")));
    // Edit Focus Calls and the Venues are the teacher's; Venue Focus is a student's.
    QMenu focus;
    FocusMenu::fill(&focus, m_app->doc(), m_app, []() {});
    QAction *edit = nullptr, *venueFocus = nullptr;
    for (QAction *a : focus.actions())
    {
        if (a->objectName() == QLatin1String("focusEditCalls"))
            edit = a;
        if (a->objectName() == QLatin1String("focusVenue"))
            venueFocus = a;
    }
    QVERIFY(edit != nullptr && venueFocus != nullptr);
    QVERIFY(!edit->isEnabled());
    QVERIFY(edit->toolTip().contains(QStringLiteral("Standard level")));
    QVERIFY(!venueFocus->property("levelKey").isValid());

    // Standard: all of it back.
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    for (QWidget *w : treeRows)
        QVERIFY2(w->isEnabledTo(view), qPrintable(w->objectName()));
    QVERIFY(view->m_cueMix->isEnabled());
    QVERIFY(!view->m_cueMix->toolTip().contains(QStringLiteral("Standard level")));
    QVERIFY(fm->m_addInventoryAction->isEnabled());
    QCOMPARE(mon->m_overlayCombo->count(), 6 - (ShowFeatures::isOn(ShowFeatures::Power) ? 0 : 1));
    m_app->doc()->resetModified();
}

/* Operate's lock keeps what each control was, to put it back in Design. In a
   box the level had greyed that was "off", and it stayed off at Standard. */
void Levels_Test::operateAtStudentGreysNothingForGood()
{
    ShowControlSyncPage *sc = InputOutputManager::instance()->m_showControlPage;
    for (bool switchInOperate : { false, true })
    {
        QVERIFY(m_app->requestLevel(ShowLevel::Student));
        settle();
        m_app->doc()->setMode(Doc::Operate);
        settle();
        if (switchInOperate)
        {
            QVERIFY(m_app->requestLevel(ShowLevel::Standard));
            settle();
            // Operate still holds it.
            QVERIFY(!sc->findChild<QWidget *>(QStringLiteral("scOscEnabled"))->isEnabled());
        }
        m_app->doc()->setMode(Doc::Design);
        settle();
        QVERIFY(m_app->requestLevel(ShowLevel::Standard));
        settle();
        for (const char *name : { "scOscEnabled", "scMscEnabled", "liveInputsOn" })
            QVERIFY2(sc->findChild<QWidget *>(QLatin1String(name))->isEnabled(), name);
    }
}

void Levels_Test::theL3RowsGreyAndSayTheirLevel()
{
    const QString std = QStringLiteral("Standard level");
    InputOutputManager *io = InputOutputManager::instance();
    QVERIFY(io != nullptr);
    ConnectionsTree *ct = io->m_devicesTree;
    QVERIFY(ct != nullptr);
    ShowControlSyncPage *sc = io->m_showControlPage;
    QVERIFY(sc != nullptr);
    ControlSurfacesPanel *hub = sc->surfaces();
    QVERIFY(hub != nullptr);
    VirtualConsole *vc = VirtualConsole::instance();
    QVERIFY(vc != nullptr);
    FixtureManager *fm = FixtureManager::instance();
    QVERIFY(fm != nullptr);

    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    settle();

    // Connections: the wiring read, not changed. Rescan stays.
    QVERIFY(!ct->m_panePlaceholder->text().contains(QStringLiteral("change")));
    for (QWidget *w : std::initializer_list<QWidget *>{ ct->m_connPane, ct->m_undo, ct->m_testButton })
    {
        QVERIFY2(!w->isEnabled(), qPrintable(w->objectName()));
        QVERIFY2(w->toolTip().contains(std), qPrintable(w->objectName() + ": " + w->toolTip()));
    }
    QVERIFY(ct->m_rescan->isEnabled());
    QCOMPARE(ct->m_tree->editTriggers(), QAbstractItemView::NoEditTriggers);
    {
        QMenu *ro = ct->readOnlyMenu(nullptr);
        QAction *edit = ro->findChild<QAction *>(QStringLiteral("connectionsEditLine"));
        QVERIFY(edit != nullptr);
        QVERIFY(!edit->isEnabled());
        QVERIFY(edit->toolTip().contains(std));
        QVERIFY(ro->toolTipsVisible());
        delete ro;
    }
    // QLC+'s Universes page is Advanced's (universesIsOnlyAtAdvanced()).
    QWidget *uniPage = io->m_ioTabs->findChild<QWidget *>(QStringLiteral("ioUniversesPage"));
    QVERIFY(uniPage != nullptr);
    QVERIFY(!io->m_ioTabs->isTabVisible(io->m_ioTabs->indexOf(uniPage)));
    // Show control and web access: read, greyed.
    for (const QString &key : { QStringLiteral("osc"), QStringLiteral("msc"), QStringLiteral("out"),
                                QStringLiteral("live"), QStringLiteral("mtc"), QStringLiteral("web") })
    {
        QWidget *g = sc->m_groups.value(key);
        QVERIFY2(g != nullptr && !g->isEnabled(), qPrintable(key));
        QVERIFY2(g->toolTip().contains(std), qPrintable(key + ": " + g->toolTip()));
    }
    QVERIFY(sc->m_groups.value(QStringLiteral("surfaces"))->isEnabled());
    // The hub's rows read; every Set Up… greyed; Rescan stays.
    QVERIFY(!hub->m_buttons.isEmpty());
    for (auto it = hub->m_buttons.constBegin(); it != hub->m_buttons.constEnd(); ++it)
    {
        QVERIFY2(!it.value()->isEnabled(), qPrintable(it.key()));
        QVERIFY2(it.value()->toolTip().contains(std), qPrintable(it.key()));
    }
    if (hub->m_rescan != nullptr)
        QVERIFY(hub->m_rescan->isEnabled());

    // The Virtual Console: pressed, not built.
    for (QAction *a : { vc->m_addButtonAction, vc->m_addSliderAction, vc->m_editPropertiesAction,
                        vc->m_editDeleteAction, vc->m_bgColorAction, vc->m_functionWizardAction })
    {
        QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
        QVERIFY2(a->toolTip().contains(std), qPrintable(a->text()));
    }
    QVERIFY(!vc->m_toolsSettingsAction->isEnabled());
    {
        // The hub's Grand Master Set Up… lands in editSettings(): said, not opened.
        QSignalSpy offered(ShowLevel::instance(), &ShowLevel::switchOffered);
        vc->editSettings(nullptr, QStringLiteral("GrandMaster"));
        QCOMPARE(offered.count(), 1);
    }
    // Fixtures: making groups and the head-layout grid are Standard's.
    for (QAction *a : { fm->m_groupAction, fm->m_newGroupAction, fm->m_unGroupAction })
    {
        QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
        QVERIFY2(a->toolTip().contains(std), qPrintable(a->text()));
    }
    {
        // A group's grid, name and owner are read; its Group master is
        // ticked at Student (lesson 3.8).
        FixtureGroup *grp = new FixtureGroup(m_app->doc());
        grp->setName(QStringLiteral("L3 Lanterns"));
        QVERIFY(m_app->doc()->addFixtureGroup(grp));
        fm->fixtureGroupSelected(grp);
        QWidget *ed = fm->m_groupEditor;
        QVERIFY(ed != nullptr);
        QWidget *grid = ed->findChild<QWidget *>(QStringLiteral("m_table"));
        QVERIFY(grid != nullptr && !grid->isEnabled());
        QVERIFY(grid->toolTip().contains(std));
        QWidget *name = ed->findChild<QWidget *>(QStringLiteral("m_nameEdit"));
        QVERIFY(name != nullptr && !name->isEnabled());
        QCheckBox *master = ed->findChild<QCheckBox *>(QStringLiteral("fgMaster"));
        QVERIFY(master != nullptr);
        QVERIFY(master->isEnabled());
        master->click();
        QVERIFY(grp->hasMaster());
        master->click();
        QVERIFY(!grp->hasMaster());
        QVERIFY(m_app->doc()->deleteFixtureGroup(grp->id()));
    }

    // Settings: how the app looks and works whole; the rest read under a banner.
    {
        AppSettings dlg(m_app, m_app);
        for (const QString &id : { QStringLiteral("output"), QStringLiteral("performance"), QStringLiteral("webpages") })
        {
            QVERIFY2(ShowLevel::banner(dlg.page(id)) != nullptr, qPrintable(id));
            QVERIFY2(!ShowLevel::banner(dlg.page(id))->isHidden(), qPrintable(id));
        }
        // Auto-open shutters is still read out (lesson 1.3).
        QCheckBox *open = dlg.findChild<QCheckBox *>(QStringLiteral("settingsAutoOpenShutters"));
        QVERIFY(open != nullptr && !open->isEnabled());
        QCOMPARE(open->isChecked(), m_app->doc()->shutterAutoOpen()->isEnabled());
        QVERIFY(ShowLevel::banner(dlg.page(QStringLiteral("appearance"))) == nullptr);
        QVERIFY(dlg.findChild<QWidget *>(QStringLiteral("settingsTheme"))->isEnabled());
        QVERIFY(dlg.findChild<QWidget *>(QStringLiteral("settingsUnitsCombo"))->isEnabled());
        // The web pages are Connections' level, wherever they are set.
        QVERIFY(!dlg.findChild<QWidget *>(QStringLiteral("settingsWebPages"))->isEnabled());
        QVERIFY(!dlg.findChild<QWidget *>(QStringLiteral("settingsPhonesWifi"))->isEnabled());
        QVERIFY(dlg.findChild<QWidget *>(QStringLiteral("settingsSendOn"))->isEnabled());
    }

    // The footer's and Show Review's fixes: a hidden place says its level.
    {
        ShowStatus *ss = ShowStatus::instance();
        bool ran = false;
        const QString key = QStringLiteral("levels.testfix");
        ss->setAction(key, QStringLiteral("Patch…"), [&ran](QWidget *, const QVariantList &) { ran = true; });
        ss->setActionLevel(key, QStringLiteral("fixtures.inventory"));
        QVERIFY(!ss->actionShown(key));
        QSignalSpy offered(ShowLevel::instance(), &ShowLevel::switchOffered);
        QVERIFY(ss->runAction(key, m_app, QVariantList()));
        QVERIFY(!ran);
        QCOMPARE(offered.count(), 1);
        QCOMPARE(ShowReviewPanel::levelKeyOfJump(QStringLiteral("status:") + key),
                 QStringLiteral("fixtures.inventory"));
        QVERIFY(ShowReviewPanel::runJump(m_app, QStringLiteral("status:") + key, QVariantList()));
        QVERIFY(!ran);
        QCOMPARE(offered.count(), 2);
        // The real ones: patching from the footer is Standard's; opening
        // Connections to read the wiring is not.
        QCOMPARE(ss->actionLevel(QStringLiteral("fixtures.unpatched")), QStringLiteral("fixtures.inventory"));
        QVERIFY(ss->actionLevel(QStringLiteral("universes.nooutput")).isEmpty());

        QVERIFY(m_app->requestLevel(ShowLevel::Standard));
        QVERIFY(ss->runAction(key, m_app, QVariantList()));
        QVERIFY(ran);
        ss->setAction(key, QString(), ShowStatus::Action());
        ss->setActionLevel(key, QString());
    }
    settle();

    // Standard: all of it back.
    for (QWidget *w : std::initializer_list<QWidget *>{ ct->m_connPane, ct->m_testButton })
        QVERIFY2(w->isEnabled(), qPrintable(w->objectName()));
    QVERIFY(ct->m_tree->editTriggers() != QAbstractItemView::NoEditTriggers);
    for (const QString &key : { QStringLiteral("osc"), QStringLiteral("web") })
        QVERIFY2(sc->m_groups.value(key)->isEnabled(), qPrintable(key));
    // And in the app each has the listener it switches on.
    for (const char *name : { "scOscEnabled", "scMscEnabled", "liveInputsOn" })
        QVERIFY2(sc->findChild<QWidget *>(QLatin1String(name))->isEnabled(), name);
    // Its pages' buttons go somewhere: Set Up… on a phone or a patch comes back to Connections.
    m_app->m_tab->setCurrentIndex(m_app->m_tab->indexOf(vc));
    QVERIFY(m_app->m_tab->currentWidget() != io);
    emit io->connectionsRequested();
    QCOMPARE(m_app->m_tab->currentWidget(), static_cast<QWidget *>(io));
    QVERIFY(vc->m_toolsSettingsAction->isEnabled());
    QVERIFY(!vc->m_addButtonAction->toolTip().contains(std));
    QVERIFY(fm->m_newGroupAction->isEnabled());
    {
        // At Standard the script settings stay greyed: they are Advanced's (Q343).
        AppSettings dlg(m_app, m_app);
        QVERIFY(ShowLevel::banner(dlg.page(QStringLiteral("output")))->isHidden());
        QVERIFY(dlg.findChild<QWidget *>(QStringLiteral("settingsAutoOpenShutters"))->isEnabled());
        QVERIFY(dlg.findChild<QWidget *>(QStringLiteral("settingsWebPages"))->isEnabled());
        QVERIFY(dlg.findChild<QWidget *>(QStringLiteral("settingsPhonesWifi"))->isEnabled());
        for (const QString &name : { QStringLiteral("settingsScripts"), QStringLiteral("settingsEffects") })
        {
            QWidget *w = dlg.findChild<QWidget *>(name);
            QVERIFY2(w != nullptr && !w->isEnabled(), qPrintable(name));
            QVERIFY2(w->toolTip().contains(QStringLiteral("Advanced level")), qPrintable(name + ": " + w->toolTip()));
        }
        QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
        for (const QString &name : { QStringLiteral("settingsScripts"), QStringLiteral("settingsEffects") })
            QVERIFY2(dlg.findChild<QWidget *>(name)->isEnabled(), qPrintable(name));
    }
    m_app->doc()->resetModified();
}

void Levels_Test::aGreyedMenuItemOrToolButtonAnswersAClick()
{
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QSignalSpy offered(ShowLevel::instance(), &ShowLevel::switchOffered);

    // A greyed menu item: the click is answered, the menu closes.
    ConnectionsTree *ct = InputOutputManager::instance()->m_devicesTree;
    QMenu *ro = ct->readOnlyMenu(nullptr);
    QAction *edit = ro->findChild<QAction *>(QStringLiteral("connectionsEditLine"));
    QVERIFY(edit != nullptr && !edit->isEnabled());
    ro->popup(m_app->mapToGlobal(QPoint(40, 40)));
    QVERIFY(QTest::qWaitForWindowExposed(ro));
    const QPoint at = ro->actionGeometry(edit).center();
    QTest::mouseClick(ro, Qt::LeftButton, Qt::NoModifier, at);
    settle();
    QCOMPARE(offered.count(), 1);
    QCOMPARE(offered.first().at(0).toInt(), int(ShowLevel::Standard));
    QVERIFY(offered.first().at(1).toString().contains(QStringLiteral("Standard level")));
    QVERIFY(!ro->isVisible());
    delete ro;

    // A greyed action's toolbar button: the same.
    QToolBar bar;
    QAction *a = bar.addAction(QStringLiteral("Patch"));
    ShowLevel::instance()->bind(a, QStringLiteral("connections.edit"));
    QVERIFY(!a->isEnabled());
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    QWidget *btn = bar.widgetForAction(a);
    QVERIFY(btn != nullptr && !btn->isEnabled());
    QTest::mouseClick(btn, Qt::LeftButton, Qt::NoModifier, btn->rect().center());
    settle();
    QCOMPARE(offered.count(), 2);

    // An enabled item is left to do its job.
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    bool triggered = false;
    connect(a, &QAction::triggered, this, [&triggered]() { triggered = true; });
    QTest::mouseClick(btn, Qt::LeftButton, Qt::NoModifier, btn->rect().center());
    settle();
    QVERIFY(triggered);
    QCOMPARE(offered.count(), 2);
    m_app->doc()->resetModified();
}

void Levels_Test::aGreyedPagesBannerSwitches()
{
    QWidget page;
    QVBoxLayout *lay = new QVBoxLayout(&page);
    QGroupBox *box = new QGroupBox(QStringLiteral("Box"), &page);
    QCheckBox *tick = new QCheckBox(QStringLiteral("Tick"), box);
    (new QVBoxLayout(box))->addWidget(tick);
    tick->setChecked(true);
    lay->addWidget(box);
    ShowLevel::instance()->bindPage(&page, QStringLiteral("settings.performance"));
    QWidget *banner = ShowLevel::banner(&page);
    QVERIFY(banner != nullptr);
    QCOMPARE(lay->indexOf(banner), 0);
    QVERIFY(banner->isHidden());            // Standard: no banner
    QVERIFY(box->isEnabled());

    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QVERIFY(!banner->isHidden());
    QVERIFY(!box->isEnabled());
    QVERIFY(tick->isChecked());             // read, not changed
    QLabel *text = banner->findChild<QLabel *>(QStringLiteral("levelBannerText"));
    QVERIFY(text != nullptr && text->text().contains(QStringLiteral("Standard level")));
    QPushButton *sw = banner->findChild<QPushButton *>(QStringLiteral("levelBannerSwitch"));
    QVERIFY(sw != nullptr && sw->isEnabled());
    QCOMPARE(sw->text(), QStringLiteral("Switch to Standard"));
    sw->click();
    settle();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QVERIFY(banner->isHidden());
    QVERIFY(box->isEnabled());

    // In a Teaching show (saved at Student) the banner's Switch asks the
    // PIN, as every raise does; a wrong one changes nothing.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QCOMPARE(ShowLevel::instance()->level(), ShowLevel::Student);
    m_app->doc()->teachingSettings()->setEnabled(true);
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("1234")));
    ShowSettingsDialog::testAnswers() = { QStringLiteral("0000") };
    sw->click();
    settle();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    QVERIFY(!banner->isHidden());
    m_app->doc()->resetModified();
}

/* Connections had two tabs for one job, in two sets of words, at Standard.
   QLC+'s own page is Advanced's now, and Classic QLC+'s; everything on it is
   in Devices (connectionstree_test keeps that true). */
void Levels_Test::universesIsOnlyAtAdvanced()
{
    InputOutputManager *io = InputOutputManager::instance();
    QVERIFY(io != nullptr);
    QTabWidget *tabs = io->m_ioTabs;
    auto shown = [tabs]() {
        QStringList out;
        for (int i = 0; i < tabs->count(); ++i)
            if (tabs->isTabVisible(i))
                out << tabs->tabText(i);
        return out;
    };
    const QStringList one = { QStringLiteral("Devices") };
    const QStringList two = { QStringLiteral("Devices"), QStringLiteral("Universes") };
    for (int level : { int(ShowLevel::Student), int(ShowLevel::Standard) })
    {
        QVERIFY(m_app->requestLevel(ShowLevel::Level(level)));
        QCOMPARE(shown(), one);
        // Where it went, on the tab beside which it was.
        QVERIFY2(tabs->tabToolTip(0).contains(QStringLiteral("Advanced level")), qPrintable(tabs->tabToolTip(0)));
    }
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(shown(), two);
    QVERIFY(tabs->tabToolTip(0).isEmpty());
    // Left on it, a level down goes back to Devices: never an empty page.
    tabs->setCurrentIndex(1);
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QCOMPARE(tabs->currentIndex(), 0);
    // Classic QLC+ has it, and opens there.
    m_app->chooseWorkspaceView(App::ClassicView);
    QCOMPARE(shown(), two);
    QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Universes"));
    m_app->chooseWorkspaceView(App::ConsoleView);
    QCOMPARE(shown(), one);
    QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Devices"));
    m_app->doc()->resetModified();
}

void Levels_Test::advancedAddsOnlyInsideSettingsAndHelp()
{
    // No Advanced tab, and no Advanced menu entry: Advanced's menus count
    // as Standard's (theMenuCountFallsOrStaysFlat).
    QStringList bound;
    QDirIterator it(QStringLiteral(UI_SRC_DIR), { QStringLiteral("*.cpp") }, QDir::Files,
                    QDirIterator::Subdirectories);
    QHash<QString, QString> sources;
    while (it.hasNext())
    {
        const QString path = it.next();
        if (path.endsWith(QLatin1String("levelregistry.cpp")))
            continue;
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            sources.insert(QFileInfo(path).fileName(), QString::fromUtf8(f.readAll()));
    }
    for (const LevelRegistry::Row &r : LevelRegistry::rows())
    {
        if (r.level != ShowLevel::Advanced)
            continue;
        QVERIFY2(r.treatment != ShowLevel::Tab, qPrintable(r.key));
        // QLC+'s own page beside Devices: universesIsOnlyAtAdvanced().
        if (r.key == QLatin1String("connections.universes"))
            continue;
        // The script editor moved up (Q343), the follow-ups are switch points.
        if (r.followUp || r.key == QLatin1String("effects.script"))
            continue;
        // Raw values are a line beside a name (§2.1), not a control: nothing binds it.
        if (r.key == QLatin1String("values.rawbesidenames"))
        {
            QVERIFY(!ShowLevel::instance()->boundKeys().contains(r.key));
            continue;
        }
        QStringList where;
        for (auto s = sources.constBegin(); s != sources.constEnd(); ++s)
            if (s.value().contains(QStringLiteral("\"%1\"").arg(r.key)))
                where << s.key();
        QVERIFY2(!where.isEmpty(), qPrintable(r.key));
        for (const QString &file : where)
            QVERIFY2(file.startsWith(QLatin1String("appsettings")), qPrintable(r.key + " in " + file));
        QCOMPARE(r.treatment, ShowLevel::Grey);
    }
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    const int standardMenus = menuCount(m_app);
    const QStringList standardTabs = barTabs(m_app);
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(menuCount(m_app), standardMenus);
    QCOMPARE(barTabs(m_app), standardTabs);
    m_app->doc()->resetModified();
}

void Levels_Test::theEngineSettingsAreAdvancedAndApplyFromTheNextStart()
{
    // Only whole-ms frames: 60 Hz would be 16 ms and every fade 4% slow.
    QCOMPARE(MasterTimer::snapFrameRate(0), 50u);
    QCOMPARE(MasterTimer::snapFrameRate(50), 50u);
    QCOMPARE(MasterTimer::snapFrameRate(60), 50u);
    QCOMPARE(MasterTimer::snapFrameRate(44), 40u);
    QCOMPARE(MasterTimer::snapFrameRate(30), 25u);
    QCOMPARE(MasterTimer::snapFrameRate(1000), 250u);
    for (uint hz : MasterTimer::frameRates())
        QCOMPARE(1000 % hz, 0u);
    for (uint hz : MasterTimer::offeredFrameRates())
        QVERIFY(MasterTimer::frameRates().contains(hz));
    QSettings().setValue(QStringLiteral("mastertimer/frequency"), 60);
    QCOMPARE(MasterTimer::savedFrameRate(), 50u);
    QSettings().remove(QStringLiteral("mastertimer/frequency"));

    QCOMPARE(MasterTimer::savedFrameRate(), 50u);
    QVERIFY(MasterTimer::realtimeWanted());
    {
        // Standard: the box is greyed, says Advanced, and writes nothing.
        AppSettings dlg(m_app, m_app);
        QWidget *engine = dlg.page(QStringLiteral("performance"))->findChild<QWidget *>(QStringLiteral("settingsEngine"));
        QVERIFY(engine != nullptr);
        QVERIFY(!engine->isEnabled());
        QVERIFY(engine->toolTip().contains(QStringLiteral("Advanced level")));
        QComboBox *rate = dlg.findChild<QComboBox *>(QStringLiteral("settingsFrameRate"));
        QVERIFY(rate != nullptr);
        rate->setCurrentIndex(rate->findData(100u));
        QCOMPARE(MasterTimer::savedFrameRate(), 50u);
        QCOMPARE(rate->currentData().toUInt(), 50u);
    }
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    {
        AppSettings dlg(m_app, m_app);
        QWidget *engine = dlg.findChild<QWidget *>(QStringLiteral("settingsEngine"));
        QVERIFY(engine->isEnabled());
        // Its help link lands on the heading.
        QCOMPARE(engine->property("helpTopic").toString().section(QLatin1Char('#'), 1),
                 HelpBrowser::headingSlug(QStringLiteral("The engine (Advanced level)")));
        QComboBox *rate = dlg.findChild<QComboBox *>(QStringLiteral("settingsFrameRate"));
        QComboBox *priority = dlg.findChild<QComboBox *>(QStringLiteral("settingsTimerPriority"));
        QCOMPARE(rate->currentData().toUInt(), 50u);
        rate->setCurrentIndex(rate->findData(100u));
        priority->setCurrentIndex(priority->findData(false));
    }
    QCOMPARE(MasterTimer::savedFrameRate(), 100u);
    QVERIFY(!MasterTimer::realtimeWanted());
    // From the next start: the running engine keeps its frame.
    QCOMPARE(MasterTimer::frequency(), 50u);
    const QString diag = SystemTuning::engineDiagnostics(m_app->doc());
    QVERIFY2(diag.contains(QStringLiteral("Frame rate: 50 Hz")), qPrintable(diag));
    QVERIFY2(diag.contains(QStringLiteral("100 Hz from the next start")), qPrintable(diag));
    QVERIFY2(diag.contains(QStringLiteral("Real-time timer thread: turned off")), qPrintable(diag));
    QVERIFY2(diag.contains(QStringLiteral("Universes: %1").arg(m_app->doc()->inputOutputMap()->universesCount())),
             qPrintable(diag));

    // Back to the defaults: nothing kept in the settings.
    MasterTimer::setSavedFrameRate(50);
    MasterTimer::setRealtimeWanted(true);
    QVERIFY(!QSettings().contains(QStringLiteral("mastertimer/frequency")));
    QVERIFY(!QSettings().contains(QStringLiteral("mastertimer/realtime")));
    m_app->doc()->resetModified();
}

void Levels_Test::rawValuesShowBesideNamesAtAdvanced()
{
    QLCPalette *dim = new QLCPalette(QLCPalette::Dimmer);
    dim->setName(QStringLiteral("Half"));
    dim->setValue(128);
    QVERIFY(m_app->doc()->addPalette(dim));
    QLCPalette *col = new QLCPalette(QLCPalette::Color);
    col->setName(QStringLiteral("Amber"));
    col->setValue(QLCPalette::colorToString(QColor(255, 136, 0), QColor(Qt::black)));
    QVERIFY(m_app->doc()->addPalette(col));
    QCOMPARE(ShowTreeView::rawPaletteText(dim), QStringLiteral("DMX 128"));
    QCOMPARE(ShowTreeView::rawPaletteText(col), QStringLiteral("#FF8800"));

    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    ShowTree::Look look;
    look.key = QStringLiteral("Dimmer");
    look.palettes = { dim->id() };
    QVERIFY(view->rawLookText(look).isEmpty());             // Standard: names only
    QVERIFY(m_app->requestLevel(ShowLevel::Advanced));
    QCOMPARE(view->rawLookText(look), QStringLiteral("DMX 128"));
    look.palettes = { dim->id(), col->id() };
    QCOMPARE(view->rawLookText(look), QStringLiteral("DMX 128 + #FF8800"));
    look.none = true;
    QVERIFY(view->rawLookText(look).isEmpty());
    m_app->doc()->resetModified();
}

void Levels_Test::aHiddenItemReachedByCommandOrShortcutAnswersOnScreen()
{
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    for (const QString &word : { QStringLiteral("wb"), QStringLiteral("workbench"), QStringLiteral("mib on"),
                                 QStringLiteral("nomib"), QStringLiteral("detach"),
                                 QStringLiteral("textcolour red") })
    {
        m_app->hideViewNotice();
        QVERIFY2(!view->runCommand(word), qPrintable(word));
        QVERIFY2(view->commandMessage().contains(QStringLiteral("Standard-level command")),
                 qPrintable(word + ": " + view->commandMessage()));
        QVERIFY2(m_app->m_viewNotice->isVisibleTo(m_app), qPrintable(word));
        QVERIFY2(m_app->m_viewNoticeText->text().contains(QStringLiteral("Standard-level command")),
                 qPrintable(m_app->m_viewNoticeText->text()));
        QCOMPARE(m_app->m_viewNoticeButton->text(), QStringLiteral("Switch to Standard"));
    }
    // The double-click and the ✎ button answer the same way.
    m_app->hideViewNotice();
    QVERIFY(!view->openSelectionInWorkbench());
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY(m_app->m_viewNoticeText->text().contains(QStringLiteral("Workbench")));
    // Switch, and the word is the command's again.
    m_app->m_viewNoticeButton->click();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    m_app->hideViewNotice();
    view->runCommand(QStringLiteral("mib"));        // says the list's setting, changes nothing
    QVERIFY(!view->commandMessage().contains(QStringLiteral("Standard-level command")));
    QVERIFY(!m_app->m_viewNotice->isVisibleTo(m_app));

    // A shortcut of a folded or greyed action answers, never nothing (UX-28).
    QAction *act = new QAction(QStringLiteral("Test item"), m_app);
    act->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Shift+J")));
    m_app->addAction(act);
    ShowLevel::instance()->bind(act, QStringLiteral("file.import"));
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    m_app->hideViewNotice();
    QShortcut *answer = nullptr;
    for (QShortcut *s : m_app->findChildren<QShortcut *>())
        if (s->property("levelAnswerFor").value<QObject *>() == act)
            answer = s;
    QVERIFY(answer != nullptr);
    QVERIFY(answer->isEnabled());
    QCOMPARE(answer->key(), QKeySequence(QStringLiteral("Ctrl+Alt+Shift+J")));
    emit answer->activated();
    QVERIFY(m_app->m_viewNotice->isVisibleTo(m_app));
    QVERIFY(m_app->m_viewNoticeText->text().contains(QStringLiteral("Standard level")));
    // At Standard the action has its shortcut back and the answer stands down.
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    QVERIFY(!answer->isEnabled());
    delete act;
    m_app->doc()->resetModified();
}

void Levels_Test::theFocusReportsTeachingLineNamesTheLevel()
{
    m_app->doc()->teachingSettings()->setEnabled(true);
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    QString html = FocusReport::html(m_app->doc(), QStringLiteral("Test Hall"), QStringLiteral("Show"));
    QVERIFY2(html.contains(QStringLiteral("Student level")), qPrintable(html.left(1500)));
    QVERIFY(m_app->doc()->operateSettings()->setPin(QStringLiteral("1357")));
    ShowSettingsDialog::testAnswers() = { QStringLiteral("1357") };
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    html = FocusReport::html(m_app->doc(), QStringLiteral("Test Hall"), QStringLiteral("Show"));
    QVERIFY(html.contains(QStringLiteral("Standard level")));
    QVERIFY(!html.contains(QStringLiteral("Student level")));
    // Not a Teaching show: no Teaching line, so no level in it.
    m_app->doc()->teachingSettings()->setEnabled(false);
    html = FocusReport::html(m_app->doc(), QStringLiteral("Test Hall"), QStringLiteral("Show"));
    QVERIFY(!html.contains(QStringLiteral("Standard level")));
    m_app->doc()->resetModified();
}

namespace
{
QString readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

/* What a lesson's student page and handout name, per registry row (the
   words a hidden row's place is called in the course text). */
const QMultiMap<QString, QString> &coursePhrases()
{
    static const QMultiMap<QString, QString> map = {
        { QStringLiteral("showtree.workbench"), QStringLiteral("Workbench") },
        { QStringLiteral("showtree.mib"), QStringLiteral("Move in Black") },
        { QStringLiteral("showtree.mib"), QStringLiteral("Don't move in black") },
        { QStringLiteral("showtree.cue.mix"), QStringLiteral("Overlapping layers") },
        { QStringLiteral("showtree.cue.textcolour"), QStringLiteral("Text colour") },
        { QStringLiteral("showtree.timecode"), QStringLiteral("At timecode") },
        { QStringLiteral("showtree.timecode"), QStringLiteral("Follow timecode") },
        { QStringLiteral("showtree.focuscue"), QStringLiteral("Focus This Cue") },
        { QStringLiteral("showtree.focuscue"), QStringLiteral("venue focus cue") },
        { QStringLiteral("showtree.reuse"), QStringLiteral("Convert to Tracking") },
        { QStringLiteral("showtree.reuse"), QStringLiteral("Detach to Plain") },
        { QStringLiteral("fixtures.inventory"), QStringLiteral("Patch Inventory") },
        { QStringLiteral("fixtures.inventory"), QStringLiteral("Add to Inventory") },
        { QStringLiteral("fixtures.inventory"), QStringLiteral("Add Fixture") },
        { QStringLiteral("fixtures.tools"), QStringLiteral("Print Labels") },
        { QStringLiteral("fixtures.tools"), QStringLiteral("Patch List") },
        { QStringLiteral("fixtures.tools"), QStringLiteral("Fixture Editor") },
        { QStringLiteral("fixtures.tools"), QStringLiteral("Fixture Definitions") },
        { QStringLiteral("fixtures.rules"), QStringLiteral("Plot Symbol") },
        { QStringLiteral("fixtures.rules"), QStringLiteral("Definition & Mode") },
        { QStringLiteral("studio.venues"), QStringLiteral("Edit Focus Calls") },
        { QStringLiteral("studio.structures"), QStringLiteral("Add Here") },
        { QStringLiteral("studio.structures"), QStringLiteral("Add Scenery") },
        { QStringLiteral("studio.structures"), QStringLiteral("Add Truss") },
        { QStringLiteral("studio.structures"), QStringLiteral("Add Platform") },
        { QStringLiteral("tab.build"), QStringLiteral("Build tab") },
        { QStringLiteral("tab.simpledesk"), QStringLiteral("Simple Desk") },
        { QStringLiteral("tab.functions"), QStringLiteral("Functions tab") },
    };
    return map;
}

/* What the lessons that open @a fileName say: a lesson-L-N-... file's own
   lesson, and every lesson whose student page downloads it (files: in its
   front matter; the classroom show serves several). Student page and
   handout together, by lesson folder. */
QMap<QString, QString> lessonTexts(const QString &fileName)
{
    QMap<QString, QString> out;
    static const QRegularExpression own(QStringLiteral("^lesson-(\\d)-(\\d)-"));
    static const QRegularExpression files(QStringLiteral("^files: *\\[([^\\]]*)\\]"),
                                          QRegularExpression::MultilineOption);
    const QRegularExpressionMatch m = own.match(fileName);
    const QDir course(QStringLiteral(COURSE_DIR));
    for (const QString &level : course.entryList({ QStringLiteral("level-*") }, QDir::Dirs))
        for (const QString &lesson : QDir(course.filePath(level)).entryList({ QStringLiteral("lesson-*") }, QDir::Dirs))
        {
            const QString dir = course.filePath(level + QLatin1Char('/') + lesson);
            const QString page = readFile(dir + QStringLiteral("/student.md"));
            QStringList named = files.match(page).captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (QString &n : named)
                n = n.trimmed();
            const bool mine = m.hasMatch() && level == QStringLiteral("level-") + m.captured(1)
                              && lesson == QStringLiteral("lesson-0") + m.captured(2);
            if (mine || named.contains(fileName))
                out.insert(level + QLatin1Char('/') + lesson, page + readFile(dir + QStringLiteral("/handout.md")));
        }
    return out;
}
}

void Levels_Test::everyLessonOpensAtItsLevelAndItsStepsAreReachable()
{
    QVERIFY(m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    const QStringList files = QDir(QStringLiteral(COURSE_DIR "/shows"))
                                  .entryList({ QStringLiteral("*.qlcc") }, QDir::Files, QDir::Name);
    QVERIFY(files.size() >= 25);
    int opened = 0;
    for (const QString &name : files)
    {
        const QString path = QStringLiteral(COURSE_DIR "/shows/") + name;
        const bool standard = name.startsWith(QLatin1String("lesson-3-5-")) || name.startsWith(QLatin1String("lesson-3-6-"))
                              || name == QLatin1String("ShowChoir-Classroom.qlcc");
        // Saved at its lesson's level: Student in the file, Standard writing nothing.
        bool present = false;
        const QString saved = workspaceAttr(path, QStringLiteral("Level"), &present);
        if (standard)
            QVERIFY2(!present, qPrintable(name + " should be at Standard (no Level)"));
        else
            QVERIFY2(present && saved == QLatin1String("student"), qPrintable(name + " should be at Student: " + saved));

        m_app->doc()->resetModified();
        m_app->clearDocument();
        QCOMPARE(m_app->loadXML(path), QFile::NoError);
        m_app->doc()->resetModified();
        settle();
        QCOMPARE(ShowLevel::instance()->chosenLevel(), standard ? ShowLevel::Standard : ShowLevel::Student);
        ++opened;

        // No lesson that opens it names anything the level hides, or the
        // scramble practice, which only a Teaching show lists.
        const QMap<QString, QString> lessons = lessonTexts(name);
        if (name == QLatin1String("ShowChoir-Classroom.qlcc"))
            QVERIFY2(lessons.size() >= 5, qPrintable(lessons.keys().join(QLatin1Char(' '))));
        for (auto l = lessons.cbegin(); l != lessons.cend(); ++l)
        {
            for (auto it = coursePhrases().cbegin(); it != coursePhrases().cend(); ++it)
                if (!ShowLevel::shown(it.key()))
                    QVERIFY2(!l.value().contains(it.value()),
                             qPrintable(QStringLiteral("%1 opens %2: it names \"%3\", hidden at Student (%4)")
                                        .arg(l.key(), name, it.value(), it.key())));
            if (l.value().contains(QStringLiteral("Practice (scramble)")))
                QVERIFY2(m_app->doc()->teachingSettings()->enabled(),
                         qPrintable(QStringLiteral("%1 opens %2: the scramble practice needs Teaching mode")
                                    .arg(l.key(), name)));
        }
    }
    QVERIFY(opened >= 25);

    // What 3.5 and 3.6 teach is there at their level: the cue's timecode row,
    // Focus This Cue, the venue focus cue, and the teacher's focus calls.
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(m_app->loadXML(QStringLiteral(COURSE_DIR "/shows/lesson-3-5-start.qlcc")) == QFile::NoError);
    settle();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Standard);
    QVERIFY(view->m_cueTcRow->isEnabled());
    QVERIFY(view->m_listFollowTc->isEnabled());
    {
        // Both in the cue page's Focus menu.
        const QList<ShowTree::CueList> lists = m_app->doc()->showTree()->productions().first().lists;
        QVERIFY(!lists.isEmpty() && !lists.first().cues.isEmpty());
        QVERIFY(view->selectNode(lists.first().cues.first().id));
        QMenu focus;
        view->fillCueFocusMenu(&focus);
        for (const char *name : { "stCueFocusThis", "stCueFocusVenueCue" })
        {
            const QAction *a = focus.findChild<QAction *>(name);
            QVERIFY2(a != nullptr, name);
            QVERIFY2(!a->toolTip().contains(QStringLiteral("Standard level")), qPrintable(a->toolTip()));
        }
    }
    QVERIFY(ShowLevel::shown(QStringLiteral("studio.venues")));
    // And Level 0-2's Show Tree work is untouched at Student.
    QCOMPARE(m_app->loadXML(QStringLiteral(COURSE_DIR "/shows/lesson-2-5-start.qlcc")), QFile::NoError);
    settle();
    QCOMPARE(ShowLevel::instance()->chosenLevel(), ShowLevel::Student);
    for (const QString &name : { QStringLiteral("stNewProduction"), QStringLiteral("stNewCueList"),
                                 QStringLiteral("stRecord"), QStringLiteral("stNewSubCue"), QStringLiteral("stUndo") })
        if (QWidget *w = view->findChild<QWidget *>(name))
            QVERIFY2(!w->property("levelKey").isValid(), qPrintable(name));
    m_app->doc()->resetModified();
}

void Levels_Test::levelShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    QVERIFY(m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    QCOMPARE(m_app->loadXML(QStringLiteral(COURSE_DIR "/shows/lesson-2-5-start.qlcc")), QFile::NoError);
    m_app->doc()->resetModified();
    const QSize was = m_app->size();
    const struct { ShowLevel::Level level; const char *name; } levels[] = {
        { ShowLevel::Student, "student" }, { ShowLevel::Standard, "standard" }, { ShowLevel::Advanced, "advanced" } };
    for (const auto &l : levels)
    {
        QVERIFY(m_app->requestLevel(l.level));
        m_app->showContext(QStringLiteral("Show Tree"));
        // A cue selected, so its page (the rows L2 greys) is on show.
        {
            quint32 firstCue = ShowTree::invalidId();
            for (const ShowTree::Production &prod : m_app->doc()->showTree()->productions())
                for (const ShowTree::CueList &list : prod.lists)
                    if (firstCue == ShowTree::invalidId() && !list.cues.isEmpty())
                        firstCue = list.cues.first().id;
            if (firstCue != ShowTree::invalidId() && ShowTreeView::instance() != nullptr)
                ShowTreeView::instance()->selectNode(firstCue);
        }
        for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            m_app->resize(size);
            settle();
            QTest::qWait(60);
            settle();
            QVERIFY(m_app->grab().save(QStringLiteral("%1/level-%2-%3x%4.png")
                                       .arg(dir, QString::fromLatin1(l.name)).arg(size.width()).arg(size.height())));
        }
        // L2: the Fixtures tab and the Lighting Studio, where the rows grey;
        // L3: Connections and the Virtual Console.
        for (const QString &ctx : { QStringLiteral("Fixtures"), QStringLiteral("Lighting Studio"),
                                    QStringLiteral("Connections"), QStringLiteral("Virtual Console") })
        {
            m_app->showContext(ctx);
            for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
            {
                m_app->resize(size);
                settle();
                QTest::qWait(60);
                settle();
                QVERIFY(m_app->grab().save(QStringLiteral("%1/level-%2-%3-%4x%5.png")
                                           .arg(dir, QString::fromLatin1(l.name), QString(ctx).remove(QLatin1Char(' ')).toLower())
                                           .arg(size.width()).arg(size.height())));
            }
        }
        m_app->showContext(QStringLiteral("Show Tree"));
        // L3: Settings ▸ Output and Performance (the banner, the Engine box).
        {
            AppSettings dlg(m_app, m_app);
            dlg.resize(900, 700);
            for (const QString &page : { QStringLiteral("output"), QStringLiteral("performance") })
            {
                dlg.showPage(page);
                dlg.show();
                settle();
                QTest::qWait(60);
                settle();
                QVERIFY(dlg.grab().save(QStringLiteral("%1/level-%2-settings-%3.png")
                                        .arg(dir, QString::fromLatin1(l.name), page)));
            }
            dlg.reject();
        }
        // The menus as each level has them.
        for (QMenu *menu : topMenus(m_app))
        {
            const QString title = menu->title().remove(QLatin1Char('&')).toLower();
            if (title != QLatin1String("file") && title != QLatin1String("control")
                && title != QLatin1String("window") && title != QLatin1String("fixtures")
                && title != QLatin1String("view"))
                continue;
            menu->adjustSize();
            menu->ensurePolished();
            QVERIFY(menu->grab().save(QStringLiteral("%1/level-%2-menu-%3.png")
                                      .arg(dir, QString::fromLatin1(l.name), title)));
        }
    }
    // The notice a More line raises, at Student, and a Teaching show's footer.
    QVERIFY(m_app->requestLevel(ShowLevel::Student));
    m_app->resize(1440, 900);
    settle();
    QMenu *file = m_app->menuBar()->findChild<QMenu *>(QStringLiteral("fileMenu"));
    QVERIFY(file != nullptr);
    ShowLevel::instance()->moreLine(file)->trigger();
    settle();
    QVERIFY(m_app->grab().save(QStringLiteral("%1/level-student-notice-1440x900.png").arg(dir)));
    m_app->doc()->teachingSettings()->setEnabled(true);
    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        m_app->resize(size);
        settle();
        QTest::qWait(60);
        settle();
        QVERIFY(m_app->grab().save(QStringLiteral("%1/level-student-teaching-%2x%3.png")
                                   .arg(dir).arg(size.width()).arg(size.height())));
    }
    m_app->doc()->teachingSettings()->setEnabled(false);
    m_app->resize(was);
    m_app->doc()->resetModified();
}

void Levels_Test::fileAndControlMenuShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    QVERIFY(m_app->requestLevel(ShowLevel::Standard));
    const QSize was = m_app->size();
    for (const QSize &size : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        m_app->resize(size);
        settle();
        for (const char *name : { "fileMenu", "controlMenu" })
        {
            QMenu *menu = m_app->menuBar()->findChild<QMenu *>(QString::fromLatin1(name));
            QVERIFY2(menu != nullptr, name);
            menu->adjustSize();
            menu->ensurePolished();
            QVERIFY(menu->grab().save(QStringLiteral("%1/menu-%2-%3x%4.png")
                                      .arg(dir, QString::fromLatin1(name)).arg(size.width()).arg(size.height())));
        }
    }
    m_app->resize(was);
}

QTEST_MAIN(Levels_Test)
