/*
  Q Light Controller Plus - Unit test
  xtouchonewalk_test.cpp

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

#include <QAbstractButton>
#include <QApplication>
#include <QStatusBar>
#include <QTabWidget>
#include <QSettings>
#include <QLabel>
#include <QtTest>
#include <QDir>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "app.h"
#undef private

#include "xtouchonewalk_test.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "surfaceautopatch.h"
#include "surfaceboardlog.h"
#include "simmididevice.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "fixturegroup.h"
#include "surfacesetup.h"
#include "surfacechips.h"
#include "showcontrol.h"
#include "iopluginstub.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "qlcpalette.h"
#include "footerbar.h"
#include "deskchip.h"
#include "qlcfile.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

namespace
{
const QString kPort = QStringLiteral("X-TOUCH ONE");
const QString kOne = QStringLiteral("Behringer X-Touch One");
const quint32 kFader = 513;

/* The strip's two lines and the digits as last written, "number / name | on". */
QString screens(IOPluginStub *stub, SimMidiDevice &board)
{
    QString line[2];
    for (const auto &p : std::as_const(stub->m_showControlSent))
        for (int row = 0; row < 2; ++row)
        {
            const QByteArray head = QByteArray::fromHex(row == 1 ? "F0000066141238" : "F0000066141200");
            if (p.second.startsWith(head))
                line[row] = QString::fromLatin1(p.second.mid(head.size(), 7)).trimmed();
        }
    QString on;
    for (quint32 cc = 73; cc >= 64; --cc)
    {
        const int v = board.lamp(cc);
        const int code = v & 0x3F;
        if (v >= 0)
            on += QChar(code < 0x20 ? code + 0x40 : code);
        if (v >= 0 && (v & 0x40) != 0)
            on += QLatin1Char('.');
    }
    return QStringLiteral("%1 / %2 | %3").arg(line[0], line[1], on.trimmed());
}

QByteArray fader(int strip, int v)
{
    QByteArray m;
    m.append(char(0xE0 | (strip - 1)));
    m.append(char(0));
    m.append(char(v));
    return m;
}
}

void XTouchOneWalk_Test::initTestCase()
{
    // This computer's desk is kept in the settings: the test's own.
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void XTouchOneWalk_Test::theHelpsStepsWalked()
{
    App app;
    app.init();
    Doc *doc = app.doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = nullptr;
    for (QLCIOPlugin *p : doc->ioPluginCache()->plugins())
        if (IOPluginStub *s = dynamic_cast<IOPluginStub *>(p))
            stub = s;
    QVERIFY(stub != nullptr);
    stub->m_lineNames.clear();
    stub->m_showControlSent.clear();
    stub->m_hasFeedback = true;
    stub->m_acceptShowControl = true;
    stub->m_linesAreHardware = true;
    stub->m_networkDmx = false;
    InputOutputMap *iom = doc->inputOutputMap();
    iom->loadProfiles(QDir(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles"),
                           QStringLiteral("*.qxi"), QDir::Name, QDir::Files));

    // Start: a show of four cues on one light, open in the Run tab, in Design.
    Fixture *dimmer = new Fixture(doc);
    dimmer->setName(QStringLiteral("Dim"));
    dimmer->setChannels(1);
    doc->addFixture(dimmer);
    FixtureGroup *front = new FixtureGroup(doc);
    front->setName(QStringLiteral("Front"));
    doc->addFixtureGroup(front);
    front->assignFixture(dimmer->id());
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, doc);
    full->setName(QStringLiteral("Full"));
    full->setValue(255);
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    int row = -1;
    for (const char *name : { "Doors", "Chorus", "Bridge", "Bows" })
    {
        ShowTree::Target t;
        t.groups << front->id();
        const quint32 cue = st->addCue(list, row++, QString::fromLatin1(name));
        st->setLayerLook(cue, st->addLayer(cue, t), st->lookForPalette(full->id()));
    }
    const Chaser *steps = qobject_cast<const Chaser *>(doc->function(st->cueList(list)->chaser));
    QVERIFY(steps != nullptr);
    doc->controlMap()->setRunTabList(list);
    app.resize(1440, 900);
    app.show();
    app.activateWindow();
    for (int i = 0; i < app.m_tab->count(); ++i)
        if (app.m_tab->widget(i)->objectName() == QLatin1String("runTab"))
            app.m_tab->setCurrentIndex(i);

    DeskRecord *desk = doc->deskRecord();
    OutputRuleKeeper *keeper = doc->outputRuleKeeper();
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    auto shot = [&app, &shots](const char *name) {
        if (!shots.isEmpty())
            app.grab().save(QStringLiteral("%1/x-touch-one-%2.png").arg(shots, QLatin1String(name)));
    };
    // A person reads it: a label or a button that shows, with these words.
    auto reads = [&app](const QString &text) {
        for (const QLabel *l : app.findChildren<QLabel *>())
            if (l->isVisible() && l->text().contains(text))
                return true;
        for (const QAbstractButton *b : app.findChildren<QAbstractButton *>())
            if (b->isVisible() && b->text().contains(text))
                return true;
        return app.statusBar()->currentMessage().contains(text);
    };
    auto footer = [&app]() {
        // A press that did not do all it might is a problem, beside the message until it is seen.
        const FooterBar *bar = qobject_cast<const FooterBar *>(app.statusBar());
        QString words;
        for (const QLabel *l : { bar != nullptr ? bar->problemLabel() : nullptr, bar != nullptr ? bar->messageLabel() : nullptr })
            if (l != nullptr && l->isVisible())
                words += l->text() + QLatin1Char('\n');
        return words;
    };
    auto next = [steps](int step, const char *name) {
        return QStringLiteral("%1 / %2 | ").arg(steps->stepCue(step), QLatin1String(name));
    };

    QString handled;                            // what the last command did, for a failure's words
    connect(doc->showControl(), &ShowControl::commandHandled, this, [&handled](const QString &text, bool) { handled = text; });
    // Between a person's presses: past the double-GO guard, set short here (the help says to wait its second).
    doc->showControl()->setGoGuardMs(150);
    auto aMoment = [doc]() { QTest::qWait(doc->showControl()->goGuardMs() + 100); };

    // 1. Plugged in.
    SurfaceAutoPatch *ap = doc->surfaceSetup()->autoPatch();
    ap->setDelay(0);
    ap->setEnabled(true, false);
    QSignalSpy patched(ap, &SurfaceAutoPatch::autoPatched);
    stub->m_lineNames = QStringList() << kPort;
    emit stub->configurationChanged();
    QTRY_COMPARE_WITH_TIMEOUT(patched.count(), 1, 5000);
    const quint32 u = patched.first().at(0).toUInt();
    SimMidiDevice board(doc, stub, kPort, u, kOne);
    QTRY_VERIFY(reads(QStringLiteral("Behringer X-Touch One ready on universe %1").arg(u + 1)));
    SurfaceChips *chips = app.findChild<SurfaceChips *>();
    QVERIFY(chips != nullptr);
    QTRY_VERIFY(chips->chip() != nullptr && chips->chip()->text().startsWith(QStringLiteral("X-Touch One")));
    QTRY_COMPARE_WITH_TIMEOUT(screens(stub, board), next(0, "Doors"), 5000);
    QVERIFY(board.lamp(128 + 94) > 0);          // PLAY is lit
    shot("1-ready");

    // 2. PLAY, PLAY, back.
    QVERIFY(board.tap(QStringLiteral("Play")));
    QTRY_COMPARE_WITH_TIMEOUT(screens(stub, board), next(1, "Chorus") + steps->stepCue(0), 5000);
    aMoment();
    QVERIFY(board.tap(QStringLiteral("Play")));
    QTRY_COMPARE_WITH_TIMEOUT(screens(stub, board), next(2, "Bridge") + steps->stepCue(1), 5000);
    aMoment();
    QVERIFY(board.tap(QStringLiteral("Rewind")));
    QTRY_COMPARE_WITH_TIMEOUT(screens(stub, board), next(1, "Chorus") + steps->stepCue(0), 5000);
    shot("2-running");

    // 3 and 4. The fader, on its first strip, and as the keys that move it to another leave it.
    QTest::qWait(600);                          // past what a board says of itself as it comes
    int strip = 1;
    for (const char *key : { "", "Bank right", "Channel right" })
    {
        if (*key != 0)
        {
            QVERIFY(board.tap(QString::fromLatin1(key)));
            strip += 3;
        }
        iom->setGrandMasterValue(128);
        QTRY_COMPARE(board.lamp(kFader + 4096 * quint32(strip - 1)), 64);
        QVERIFY(board.noteOn(1, 103 + strip, 127));
        for (int v = 62; v >= 38; v -= 4)
        {
            QVERIFY(board.raw(fader(strip, v)));
            QTest::qWait(20);
        }
        QTRY_COMPARE(int(iom->grandMasterValue()), 76);
        QVERIFY(board.noteOn(1, 103 + strip, 0));
        QTRY_COMPARE(board.lamp(kFader + 4096 * quint32(strip - 1)), 38);   // it stays there
        QTRY_VERIFY(reads(QStringLiteral("30%")) || reads(QStringLiteral("30 %")));
        QCOMPARE(screens(stub, board), next(1, "Chorus") + steps->stepCue(0));
    }
    iom->setGrandMasterValue(255);

    // 5. Operate: STOP alone.
    doc->setMode(Doc::Operate);
    aMoment();
    QVERIFY(board.tap(QStringLiteral("Play")));
    QTRY_VERIFY2(steps->isRunning(), qPrintable(handled));
    aMoment();
    QVERIFY(board.tap(QStringLiteral("Stop")));
    QTRY_VERIFY2(!steps->isRunning(), qPrintable(handled));
    QVERIFY(!keeper->emergencyStopped());
    QTRY_VERIFY2(footer().contains(QString::fromUtf8("X-Touch One: cue list released. STOP + \xE2\x96\xB6\xE2\x96\xB6 stops everything.")),
                 qPrintable(footer()));
    shot("5-released");

    // 6. STOP + FF, then PLAY.
    aMoment();
    QVERIFY(board.tap(QStringLiteral("Play")));
    QTRY_VERIFY2(steps->isRunning(), qPrintable(handled));
    QVERIFY(board.press(QStringLiteral("Stop")));
    QVERIFY(board.press(QStringLiteral("Fast Forward")));
    QTRY_VERIFY(keeper->emergencyStopped());
    QTRY_VERIFY2(footer().contains(QStringLiteral("ALL OFF")) || footer().contains(QStringLiteral("stopped")),
                 qPrintable(footer()));
    QTRY_VERIFY(screens(stub, board).startsWith(QStringLiteral("STOPPED / ")));
    /* STOP went down first, a moment after the GO: the guard held it and said
       to press it again. Everything has stopped since, so that is gone. */
    QVERIFY2(!footer().contains(QStringLiteral("held")) && !footer().contains(QStringLiteral("released.")),
             qPrintable(footer()));
    shot("6-stopped");
    QVERIFY(board.release(QStringLiteral("Stop")));
    QVERIFY(board.release(QStringLiteral("Fast Forward")));
    QTest::qWait(600);                          // the hand is off the stop: half a second
    /* Read now, not as STOPPED came up: the list ends a tick after the stop, so
       for one look of the screen (0.1 s) it could still name the next cue. */
    QVERIFY(keeper->emergencyStopped() && !steps->isRunning());
    QVERIFY(screens(stub, board).startsWith(QStringLiteral("STOPPED / ")));
    const QString named = screens(stub, board).section(QStringLiteral(" / "), 1).section(QStringLiteral(" |"), 0, 0);
    QVERIFY(board.tap(QStringLiteral("Play")));
    QTRY_VERIFY(!keeper->emergencyStopped() && steps->isRunning());
    QCOMPARE(steps->stepCue(steps->currentStepIndex()), named);

    // 7. A finger left on PLAY.
    aMoment();
    const int before = steps->currentStepIndex();
    QVERIFY(before + 2 < steps->stepsCount());
    for (int i = 0; i < 25; ++i)
    {
        QVERIFY(board.noteOn(1, 94, 127));
        QTest::qWait(20);
    }
    QCOMPARE(steps->currentStepIndex(), before + 1);
    QVERIFY(board.noteOn(1, 94, 0));

    // 9. The cable out, with a cue on.
    QVERIFY(board.unplug());
    DeskChip *chip = app.findChild<DeskChip *>();
    QVERIFY(chip != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(chip->text(), QStringLiteral("Desk: 4 keys on X-TOUCH ONE not connected"), 5000);
    QVERIFY(chip->isVisible());
    QVERIFY(steps->isRunning());
    QCOMPARE(steps->currentStepIndex(), before + 1);
    aMoment();
    shot("9-unplugged");
    QTest::keyClick(app.m_tab->currentWidget(), Qt::Key_Space);
    QTRY_COMPARE(steps->currentStepIndex(), before + 2);

    // 10. And back.
    stub->m_showControlSent.clear();
    board.forgetLamps();
    QVERIFY(board.replug({}));
    QTRY_COMPARE_WITH_TIMEOUT(board.lamp(kFader), 127, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(!screens(stub, board).startsWith(QStringLiteral(" / ")), 8000);
    QCOMPARE(steps->currentStepIndex(), before + 2);
    QTRY_VERIFY(!chip->isVisible());
    QVERIFY(desk->isLive(DeskRecord::Go));
    shot("10-back");

    // 11. Its Board Log has the presses.
    const QString log = doc->surfaceSetup()->boardLog()->text(u);
    QVERIFY2(log.contains(QStringLiteral("(Play)")) && log.contains(QStringLiteral("(Stop)")), qPrintable(log.right(500)));

    // The keyboard's own stop, the board out of it.
    QTest::keySequence(&app, App::stopAllShortcut());
    QTRY_VERIFY(keeper->emergencyStopped());
    doc->setMode(Doc::Design);
    doc->resetModified();
    stub->m_lineNames.clear();
    stub->m_hasFeedback = false;
    stub->m_acceptShowControl = false;
    stub->m_linesAreHardware = false;
    stub->m_networkDmx = true;
}

QTEST_MAIN(XTouchOneWalk_Test)
