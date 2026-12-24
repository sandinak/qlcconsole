/*
  Q Light Controller Plus
  fixtureeditorcheck_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QPlainTextEdit>
#include <QTableWidget>
#include <QStandardItemModel>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QMenu>
#include <QListWidget>
#include <QPushButton>
#include <QTreeWidget>
#include <QSignalSpy>
#include <QLabel>
#include <QtTest>

#define private public
#include "repairdialog.h"
#include "problemspanel.h"
#include "edithazard.h"
#undef private

#include "fixtureeditorcheck_test.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlccapability.h"
#include "qlcchannel.h"

/* The PHS Crew step file from the user library, as the fixture editor now
   opens it: where it breaks, a repair, then the next problem's repair,
   then it reads and can go to the editor. */
void FixtureEditorCheck_Test::aBrokenFileIsRepairedStepByStep()
{
    QFile f(QString(FIXTUREDEFCHECK_DATA) + "backslash-step.qxf");
    QVERIFY(f.open(QIODevice::ReadOnly));
    RepairDialog dlg(f.fileName(), f.readAll());

    // "\>" for "/>" cannot be anything else: already fixed, and said so.
    QVERIFY(!dlg.m_autoBar->isHidden());
    QVERIFY2(dlg.m_autoNote->text().contains("192"), qPrintable(dlg.m_autoNote->text()));
    QVERIFY(!dlg.xml().contains("\\>"));
    QVERIFY2(dlg.m_problem->text().contains("no modes"), qPrintable(dlg.m_problem->text()));
    QVERIFY(!dlg.m_open->isEnabled());
    QVERIFY(dlg.m_fixes->item(0)->text().contains("64 heads"));

    dlg.applyRepair(0);
    QVERIFY2(dlg.m_problem->text().contains("It reads now"), qPrintable(dlg.m_problem->text()));
    QVERIFY(dlg.m_open->isEnabled());

    QLCFixtureDef def;
    QVERIFY(def.loadXMLData(dlg.xml()));
    QCOMPARE(def.modes().first()->heads().size(), 64);
}

void FixtureEditorCheck_Test::anEditByHandIsCheckedAgain()
{
    QFile f(QString(FIXTUREDEFCHECK_DATA) + "backslash-step.qxf");
    QVERIFY(f.open(QIODevice::ReadOnly));
    RepairDialog dlg(f.fileName(), f.readAll());
    // Undo the automatic fix: back to the file as it was.
    dlg.m_autoBar->findChild<QPushButton *>()->click();
    QVERIFY(dlg.m_autoBar->isHidden());
    QVERIFY(dlg.m_problem->text().contains("Line 12"));
    // ...and fixed by hand instead: checked again as typed.
    dlg.m_text->setPlainText(dlg.m_text->toPlainText().replace("\\>", "/>"));
    QTRY_VERIFY(dlg.m_problem->text().contains("no modes"));
}

void FixtureEditorCheck_Test::theProblemsPanelCountsAndGoesToAnIssue()
{
    ProblemsPanel panel;
    FixtureDefCheck::Issue err;
    err.level = FixtureDefCheck::Issue::Error;
    err.section = FixtureDefCheck::Issue::Modes;
    err.target = "8ch";
    err.message = "Mode \"8ch\": head 2 uses channel 9, which the mode does not have.";
    FixtureDefCheck::Issue warn;
    warn.section = FixtureDefCheck::Issue::Physical;
    warn.message = "No beam angle (lens degrees): its beam is drawn at a guess.";
    panel.setIssues({ err, warn });
    QCOMPARE(panel.errorCount(), 1);
    QVERIFY(panel.m_summary->text().contains("1 error"));
    QCOMPARE(panel.m_list->topLevelItemCount(), 2);
    QVERIFY(panel.m_list->topLevelItem(0)->text(0).contains("8ch"));

    QSignalSpy spy(&panel, &ProblemsPanel::activated);
    emit panel.m_list->itemActivated(panel.m_list->topLevelItem(0), 1);
    QCOMPARE(spy.count(), 1);

    panel.setIssues({});
    QVERIFY(panel.m_summary->text().contains("No problems"));
}

/* Loads, but its mode names a channel that is not there: amber, a repair
   that guesses the name, and "Open Anyway" for opening it as it is. */
void FixtureEditorCheck_Test::aFileThatLosesPartsCanBeOpenedAnyway()
{
    const QByteArray xml(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE FixtureDefinition>\n"
        "<FixtureDefinition xmlns=\"http://www.qlcplus.org/FixtureDefinition\">\n"
        " <Manufacturer>Test</Manufacturer>\n"
        " <Model>Par</Model>\n"
        " <Type>Color Changer</Type>\n"
        " <Channel Name=\"Dimmer\" Preset=\"IntensityDimmer\"/>\n"
        " <Mode Name=\"1ch\">\n"
        "  <Channel Number=\"0\">Dimer</Channel>\n"
        " </Mode>\n"
        "</FixtureDefinition>\n");
    RepairDialog dlg("par.qxf", xml);
    QVERIFY(dlg.m_problem->text().contains("#d08a00"));      // amber: it loads
    QVERIFY(dlg.m_open->isEnabled());
    QCOMPARE(dlg.m_open->text(), QString("Open Anyway"));
    QVERIFY2(dlg.m_fixes->item(0)->text().contains("as \"Dimmer\""), qPrintable(dlg.m_fixes->item(0)->text()));
    dlg.applyRepair(0);
    QCOMPARE(dlg.m_open->text(), QString("Open in Editor"));
    QVERIFY(dlg.m_problem->text().contains("It reads now"));
}

namespace
{
void shoot(QWidget *w, const QString &name)
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    QCoreApplication::processEvents();
    w->grab().save(QDir(dir).filePath(name + QStringLiteral(".png")));
}

typedef QList<HazardMarks::Range> Ranges;
}

/* The owner's Starry laser on the Hazard tab: what is proposed locks
   nothing open by itself; 0 has to be answered; Confirm All; saved. */
void FixtureEditorCheck_Test::theHazardTabAsksAndConfirms()
{
    QLCFixtureDef def;
    QCOMPARE(def.loadXML(QStringLiteral(QLC_TEST_STARRY)), QFile::NoError);
    EditHazard tab(&def);
    tab.resize(960, 560);
    tab.show();
    QSignalSpy edited(&tab, &EditHazard::edited);

    // The bar is wide enough to drag on in the editor's window as it opens
    tab.resize(611, 689);
    tab.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tab));
    QVERIFY2(tab.m_rows.at(0).bar->width() >= 130, qPrintable(QString::number(tab.m_rows.at(0).bar->width())));
    QVERIFY(!tab.m_table->item(0, 1)->toolTip().isEmpty());
    // A laser with no class: already a hazard, and it can't be said not to be.
    QCOMPARE(tab.m_kindCombo->currentText(), QStringLiteral("Hazard — Running"));
    QVERIFY(!qobject_cast<QStandardItemModel *>(tab.m_kindCombo->model())->item(0)->isEnabled());
    QVERIFY(tab.m_classNote->text().contains(QStringLiteral("no class")));
    QCOMPARE(tab.m_table->rowCount(), 7);
    QVERIFY(tab.m_status->text().contains(QStringLiteral("every channel is locked")));
    QVERIFY2(tab.m_status->text().contains(QStringLiteral("Channels 2, 3, 4, 7")), qPrintable(tab.m_status->text()));
    // Looking changes nothing.
    QCOMPARE(edited.count(), 0);
    QVERIFY(!def.hazardMarks().isHazard());
    shoot(&tab, QStringLiteral("hazard-tab-proposed"));

    // Confirm All confirms what can be: not the four asked about.
    tab.m_confirm->click();
    QVERIFY(edited.count() > 0);
    HazardMarks m = def.hazardMarks();
    QCOMPARE(m.kind, HazardMarks::Running);
    QVERIFY(!m.canCauseOutput(QStringLiteral("Intensity"), 0));
    QVERIFY(m.canCauseOutput(QStringLiteral("Intensity"), 1));
    QVERIFY(!m.canCauseOutput(QStringLiteral("Prisim Rotation"), 255));
    QVERIFY(m.canCauseOutput(QStringLiteral("Red dimming"), 0));
    QVERIFY2(tab.m_status->text().contains(QStringLiteral("2, 3, 4, 7")), qPrintable(tab.m_status->text()));
    shoot(&tab, QStringLiteral("hazard-tab-some-confirmed"));

    // The four answered: off at 0.
    for (int i : { 1, 2, 3, 6 })
        tab.m_rows.at(i).bar->answerZero(HazardBar::ZeroOff);
    QVERIFY(tab.m_confirm->isEnabled());
    tab.m_confirm->click();
    m = def.hazardMarks();
    QVERIFY(!m.canCauseOutput(QStringLiteral("Red dimming"), 0));
    QVERIFY(!m.canCauseOutput(QStringLiteral("Channel Validity/Colors"), 50));
    QVERIFY(m.canCauseOutput(QStringLiteral("Channel Validity/Colors"), 51));
    QVERIFY(tab.m_status->text().startsWith(QStringLiteral("Confirmed")));
    QVERIFY(tab.m_alert->isHidden());
    shoot(&tab, QStringLiteral("hazard-tab-confirmed"));

    // Any change to a channel: that one is asked for again, the rest stay.
    tab.m_rows.at(4).values->setText(QStringLiteral("8-255"));
    emit tab.m_rows.at(4).values->editingFinished();
    m = def.hazardMarks();
    QVERIFY(m.canCauseOutput(QStringLiteral("Strobe"), 0));
    QVERIFY(!m.canCauseOutput(QStringLiteral("Red dimming"), 0));
    QVERIFY(m.channels.value(QStringLiteral("Strobe")).output == (Ranges { { 8, 255 } }));
    tab.m_confirm->click();

    // On at 0 and everywhere above: no off value, said in red.
    tab.m_rows.at(1).bar->answerZero(HazardBar::ZeroOn);
    QVERIFY(!tab.m_alert->isHidden());
    QVERIFY2(tab.m_alert->text().contains(QStringLiteral("Red dimming")), qPrintable(tab.m_alert->text()));
    QVERIFY(tab.m_alert->text().contains(QStringLiteral("key switch")));
    shoot(&tab, QStringLiteral("hazard-tab-no-off-value"));

    // A channel edited on its own tab: asked for again, under its new name.
    EditHazard::channelChanged(&def, QStringLiteral("Intensity"), QStringLiteral("Dimmer"));
    QVERIFY(def.hazardMarks().canCauseOutput(QStringLiteral("Dimmer"), 0));
    QVERIFY(def.hazardMarks().channels.value(QStringLiteral("Dimmer")).output == (Ranges { { 1, 255 } }));
    EditHazard::channelRemoved(&def, QStringLiteral("Dimmer"));
    QVERIFY(!def.hazardMarks().channels.contains(QStringLiteral("Dimmer")));

    // Its class: picked here, held by the Physical tab.
    QSignalSpy picked(&tab, &EditHazard::laserClassPicked);
    tab.m_classCombo->setCurrentIndex(tab.m_classCombo->findData(int(QLCPhysical::LaserClass3R)));
    QCOMPARE(picked.count(), 1);
    QCOMPARE(picked.first().first().toInt(), int(QLCPhysical::LaserClass3R));
}

/* The bar, with the mouse: drag an end (it snaps to the definition's own
   ranges), drag across an empty stretch, add and remove from the menu. */
void FixtureEditorCheck_Test::theHazardBarIsDragged()
{
    HazardBar bar;
    bar.resize(38 + 4 + 510, 30);       // two pixels a value
    bar.show();
    bar.setDefined({ { 0, 50 }, { 51, 64 }, { 65, 150 }, { 151, 255 } });
    HazardMarks::Channel c;
    c.reviewed = true;
    c.output << HazardMarks::Range { 100, 200 };
    bar.setChannel(c);
    QSignalSpy edited(&bar, &HazardBar::edited);
    auto x = [&bar](int value) { return QPoint(int(bar.rectOf(value, value).center().x()), 15); };
    auto drag = [&](const QPoint &from, const QPoint &to) {
        QTest::mousePress(&bar, Qt::LeftButton, Qt::NoModifier, from);
        const int step = to.x() > from.x() ? 10 : -10;
        for (int at = from.x(); qAbs(at - to.x()) > 10; at += step)
        {
            QMouseEvent move(QEvent::MouseMove, QPointF(at, 15), bar.mapToGlobal(QPointF(at, 15)),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(&bar, &move);
        }
        QMouseEvent last(QEvent::MouseMove, QPointF(to), bar.mapToGlobal(QPointF(to)), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&bar, &last);
        QTest::mouseRelease(&bar, Qt::LeftButton, Qt::NoModifier, to);
    };
    QCOMPARE(bar.valueAt(10), 0);
    QCOMPARE(bar.valueAt(x(100).x()), 100);

    // The low end, to 80: exact, and no longer confirmed.
    drag(QPoint(int(bar.rectOf(100, 200).left()), 15), x(80));
    QVERIFY(bar.channel().output == (Ranges { { 80, 200 } }));
    QVERIFY(!bar.channel().reviewed);
    QVERIFY(edited.count() > 0);
    // Near 65, where a defined range starts: on it.
    drag(QPoint(int(bar.rectOf(80, 200).left()), 15), x(67));
    QVERIFY(bar.channel().output == (Ranges { { 65, 200 } }));
    // The high end down, near 150: on it.
    drag(QPoint(int(bar.rectOf(65, 200).right()), 15), x(148));
    QVERIFY(bar.channel().output == (Ranges { { 65, 150 } }));
    // Inside a red range, a drag moves nothing.
    drag(x(90), x(120));
    QVERIFY(bar.channel().output == (Ranges { { 65, 150 } }));
    // Across a green stretch: a second range.
    drag(x(200), x(230));
    QCOMPARE(bar.channel().output.size(), 2);
    QVERIFY(bar.channel().output.at(1) == (HazardMarks::Range { 200, 230 }));
    // Dragged into the first: one.
    drag(QPoint(int(bar.rectOf(200, 230).left()), 15), x(140));
    QVERIFY(bar.channel().output == (Ranges { { 65, 230 } }));

    // The menu.
    auto run = [&bar](int value, const QString &text) {
        QMenu *menu = bar.menuFor(value);
        QAction *found = nullptr;
        for (QAction *a : menu->actions())
            if (a->text().startsWith(text))
                found = a;
        if (found != nullptr)
            found->trigger();
        delete menu;
        return found != nullptr;
    };
    QVERIFY(run(100, QStringLiteral("Remove Hazard Range")));
    QVERIFY(bar.channel().output.isEmpty());
    QVERIFY(!run(100, QStringLiteral("Remove Hazard Range")));
    QVERIFY(run(100, QStringLiteral("Add Hazard Range")));
    QVERIFY(bar.channel().output == (Ranges { { 65, 150 } }));     // the definition's own range there
    QVERIFY(run(0, QStringLiteral("On at 0")));
    QCOMPARE(bar.zero(), HazardBar::ZeroOn);
    QVERIFY(bar.channel().output == (Ranges { { 0, 150 } }));      // 0 speaks for what is up to the red
    QVERIFY(run(0, QStringLiteral("Off at 0")));
    QVERIFY(bar.channel().output == (Ranges { { 51, 150 } }));     // off for the definition's range at 0
    QCOMPARE(bar.zero(), HazardBar::ZeroOff);
    QVERIFY(run(0, QStringLiteral("Not known")));
    QCOMPARE(bar.zero(), HazardBar::ZeroUnknown);
}

void FixtureEditorCheck_Test::theHazardTabForAFogger()
{
    QLCFixtureDef def;
    def.setManufacturer(QStringLiteral("Test"));
    def.setModel(QStringLiteral("Fogger"));
    def.setType(QLCFixtureDef::Smoke);
    for (const char *name : { "Fog output", "Timer", "Heater", "Fan" })
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QLatin1String(name));
        ch->setGroup(QLCChannel::Effect);
        def.addChannel(ch);
    }
    EditHazard tab(&def);
    tab.resize(900, 460);
    tab.show();
    // Not said yet: nothing to fill in, and it can be left that way.
    QCOMPARE(tab.m_kindCombo->currentText(), QStringLiteral("Not a hazard"));
    QVERIFY(tab.m_table->isHidden());
    tab.m_kindCombo->setCurrentIndex(1);
    QCOMPARE(def.hazardMarks().kind, HazardMarks::Running);
    QVERIFY(!tab.m_table->isHidden());
    // The owner's rule: fog, timer and fan can cause output; the heater not.
    QVERIFY(tab.m_rows.at(0).output->isChecked());
    QVERIFY(tab.m_rows.at(1).output->isChecked());
    QVERIFY(!tab.m_rows.at(2).output->isChecked());
    QVERIFY(tab.m_rows.at(3).output->isChecked());
    shoot(&tab, QStringLiteral("hazard-tab-fogger"));
    // Unticked, ticked again.
    tab.m_rows.at(3).output->setChecked(false);
    QVERIFY(def.hazardMarks().channels.value(QStringLiteral("Fan")).output.isEmpty());
    QCOMPARE(tab.m_rows.at(3).values->text(), QStringLiteral("never"));
    tab.m_rows.at(3).output->setChecked(true);
    QVERIFY(!def.hazardMarks().channels.value(QStringLiteral("Fan")).output.isEmpty());
    // Typed: what can't be read changes nothing.
    QLineEdit *values = tab.m_rows.at(0).values;
    values->setText(QStringLiteral("5-20, 100-255"));
    emit values->editingFinished();
    QVERIFY(def.hazardMarks().channels.value(QStringLiteral("Fog output")).output == (Ranges { { 5, 20 }, { 100, 255 } }));
    for (const char *bad : { "", "300", "20-5", "fog" })
    {
        values->setText(QLatin1String(bad));
        emit values->editingFinished();
        QCOMPARE(values->text(), QStringLiteral("5 – 20, 100 – 255"));
    }
    // Back to not a hazard: gone from the file.
    tab.m_kindCombo->setCurrentIndex(0);
    QVERIFY(!def.hazardMarks().isHazard());
}

QTEST_MAIN(FixtureEditorCheck_Test)
