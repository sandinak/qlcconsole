/*
  Q Light Controller Plus - Test Unit
  speedmasterspanel_test.cpp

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
#include "../common/fixtureeditor.h"
#include <QElapsedTimer>
#include <QSettings>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTreeWidget>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QSlider>
#include <QToolButton>
#include <QApplication>
#include <QDialog>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "chasereditor.h"
#undef private
#include "speedmasterspanel.h"
#define private public
#include "speedmastersfooter.h"
#undef private
#include <QMainWindow>
#include <QStatusBar>
#include "inputselectionwidget.h"
#include "controlcollisionbox.h"
#include "qlcinputsource.h"
#include "inputoutputmap.h"
#include "collectioneditor.h"
#include "speedmasters.h"
#include "collection.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

#include "speedmasterspanel_test.h"

void SpeedMastersPanel_Test::init()
{
    m_doc = new Doc(this);
}

void SpeedMastersPanel_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void SpeedMastersPanel_Test::theRowsShowTheMasters()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setName(2, "Strobes");
    sm->setBpm(2, 140);
    SpeedMastersPanel panel(m_doc);
    // Stays on screen when another app is in front (a Mac tool window).
    QVERIFY(panel.testAttribute(Qt::WA_MacAlwaysShowToolWindow));
    QCOMPARE(panel.row(2).name->text(), QString("Strobes"));
    QCOMPARE(panel.row(2).bpm->value(), 140.0);
    QVERIFY(panel.row(0).name->text().isEmpty());          // the default isn't a name
    QVERIFY(panel.row(0).tap->isEnabled());
    QVERIFY(!panel.row(0).ratio->isEnabled());
    // Master 1's list of things to follow names master 3 by its name.
    QVERIFY(panel.row(0).source->findText("Strobes") >= 0);

    panel.row(1).name->setText("Movers");
    emit panel.row(1).name->editingFinished();
    QCOMPARE(sm->name(1), QString("Movers"));
    QCOMPARE(sm->assignmentName(SpeedMasters::Master1 + 1), QString("Movers"));
}

void SpeedMastersPanel_Test::aRowFollowsAndGoesBackToItsOwn()
{
    SpeedMasters *sm = m_doc->speedMasters();
    SpeedMastersPanel panel(m_doc);
    const SpeedMastersPanel::Row &r = panel.row(1);
    r.ratio->setCurrentIndex(r.ratio->findData(2.0));
    r.source->setCurrentIndex(r.source->findData(int(SpeedMasters::MainClock)));
    QCOMPARE(sm->mode(1), SpeedMasters::Follow);
    QCOMPARE(sm->follows(1), int(SpeedMasters::MainClock));
    QCOMPARE(sm->ratio(1), 2.0);
    QVERIFY(!r.tap->isEnabled());
    QVERIFY(!r.bpm->isEnabled());
    QVERIFY(r.ratio->isEnabled());

    r.source->setCurrentIndex(r.source->findData(-1));
    QCOMPARE(sm->mode(1), SpeedMasters::Own);
    QVERIFY(r.tap->isEnabled());
}

void SpeedMastersPanel_Test::aLoopIsRefusedAndTheRowPutBack()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QVERIFY(sm->setFollow(1, 0, 1.0));
    SpeedMastersPanel panel(m_doc);
    const SpeedMastersPanel::Row &r = panel.row(0);
    r.source->setCurrentIndex(r.source->findData(1));     // 1 → 2 → 1
    QCOMPARE(sm->mode(0), SpeedMasters::Own);
    QCOMPARE(r.source->currentData().toInt(), -1);
}

void SpeedMastersPanel_Test::tapRateAndPauseReachTheMaster()
{
    SpeedMasters *sm = m_doc->speedMasters();
    SpeedMastersPanel panel(m_doc);
    const SpeedMastersPanel::Row &r = panel.row(3);
    r.rate->setValue(150);
    QCOMPARE(sm->rate(3), 1.5);
    QCOMPARE(sm->bpm(3), 180.0);
    r.pause->setChecked(true);
    QVERIFY(sm->isPaused(3));
    r.pause->setChecked(false);
    r.bpm->setValue(90);
    QCOMPARE(sm->setBpm(3), 90.0);
    // The tempo the two taps really were: a busy CI runner stretches a
    // qWait(500), and the master should follow the taps, not the plan.
    QElapsedTimer between;
    r.tap->click();
    between.start();
    QTest::qWait(500);
    r.tap->click();
    const double tapped = 60000.0 / double(between.elapsed());
    QVERIFY2(qAbs(sm->bpm(3) - tapped) < tapped * 0.05,
             qPrintable(QString("%1 for taps at %2").arg(sm->bpm(3)).arg(tapped)));
    QTRY_VERIFY(qAbs(r.bpm->value() * 1.5 - sm->bpm(3)) < 1.0);   // the panel shows it
}

void SpeedMastersPanel_Test::aChaseAndItsStepsAreGivenAMaster()
{
    Scene *a = new Scene(m_doc);
    a->setName("A");
    m_doc->addFunction(a);
    Chaser *chase = new Chaser(m_doc);
    chase->addStep(ChaserStep(a->id()));
    chase->addStep(ChaserStep(a->id()));
    m_doc->addFunction(chase);

    ChaserEditor ed(nullptr, chase, m_doc);
    QComboBox *chaseSpeed = ed.findChild<QComboBox *>("chaserSpeedMaster");
    QVERIFY(chaseSpeed != nullptr);
    chaseSpeed->setCurrentIndex(chaseSpeed->findData(SpeedMasters::Master1));
    QCOMPARE(chase->speedMaster(), int(SpeedMasters::Master1));

    QTreeWidget *tree = ed.m_tree;
    QVERIFY(tree->columnCount() >= 8);
    QTreeWidgetItem *second = tree->topLevelItem(1);
    QVERIFY(second->text(7).isEmpty());                    // as the chase
    // The Speed column's choice, as its drop-down sets it.
    const int idx = SpeedMastersPanel::choiceValues(m_doc).indexOf(SpeedMasters::MainClock);
    second->setData(7, Qt::UserRole, idx);
    second->setData(7, Qt::DisplayRole, QString("Main clock"));
    QCOMPARE(chase->steps().at(1).speedMaster, int(SpeedMasters::MainClock));
    QCOMPARE(chase->steps().at(0).speedMaster, int(SpeedMasters::Inherit));
    QCOMPARE(second->text(7), QString("Main clock"));

    // When a GO lands.
    QComboBox *goLands = ed.findChild<QComboBox *>("chaserGoQuantize");
    QVERIFY(goLands != nullptr);
    QCOMPARE(goLands->currentData().toInt(), int(Chaser::GoNow));
    goLands->setCurrentIndex(goLands->findData(int(Chaser::GoOnBar)));
    QCOMPARE(chase->goQuantize(), Chaser::GoOnBar);
}

void SpeedMastersPanel_Test::aCollectionIsGivenAMaster()
{
    Collection *col = new Collection(m_doc);
    m_doc->addFunction(col);
    CollectionEditor ed(nullptr, col, m_doc);
    QComboBox *speed = ed.findChild<QComboBox *>("collectionSpeedMaster");
    QVERIFY(speed != nullptr);
    QCOMPARE(speed->currentData().toInt(), int(SpeedMasters::Inherit));
    speed->setCurrentIndex(speed->findData(SpeedMasters::Master1 + 3));
    QCOMPARE(col->speedMaster(), int(SpeedMasters::Master1 + 3));
}

void SpeedMastersPanel_Test::theCountShowsTheMastersInUse()
{
    SpeedMasters *sm = m_doc->speedMasters();
    SpeedMastersPanel panel(m_doc);
    panel.show();
    QSpinBox *count = panel.findChild<QSpinBox *>("speedMasterCount");
    QVERIFY(count != nullptr);
    QCOMPARE(count->value(), 4);
    QVERIFY(panel.row(3).name->isVisible());
    QVERIFY(!panel.row(4).name->isVisible());

    count->setValue(8);
    QCOMPARE(sm->count(), 8);
    QVERIFY(panel.row(7).name->isVisible());
    QVERIFY(!panel.row(8).name->isVisible());
    // Any of the eight can follow another of them, the main clock or the show.
    QVERIFY(panel.row(0).source->findData(7) >= 0);
    QVERIFY(panel.row(0).source->findData(8) < 0);
    QVERIFY(panel.row(0).source->findData(int(SpeedMasters::ShowTimeline)) >= 0);
    // ...and everywhere a master is chosen offers the eight.
    QCOMPARE(SpeedMastersPanel::choiceValues(m_doc).size(), 3 + 8);

    // A typed tempo applies as it's typed.
    QDoubleSpinBox *bpm = panel.row(0).bpm;
    bpm->selectAll();
    QTest::keyClicks(bpm, "95");
    QCOMPARE(sm->setBpm(0), 95.0);

    // Back down to six: the rows go, the show remembers.
    count->setValue(6);
    QCOMPARE(sm->count(), 6);
    QVERIFY(!panel.row(6).name->isVisible());
}

/* "put the masters in the footer as a set of buttons that show the bpm ..
   and clickable opens the window" */
void SpeedMastersPanel_Test::theFooterShowsEachMastersTempo()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setName(0, "Pars");
    sm->setBpm(0, 128);
    // The beat as the View menu sets it, whatever an earlier run saved.
    const SpeedMasterButton::BeatStyle wasStyle = SpeedMastersFooter::beatStyle();
    const SpeedMastersFooter::BeatWhen wasWhen = SpeedMastersFooter::beatWhen();
    auto restore = qScopeGuard([&]() {
        SpeedMastersFooter::setBeatStyle(wasStyle);
        SpeedMastersFooter::setBeatWhen(wasWhen);
    });
    // Out of the box a master beats only while something on it plays: one
    // blinking with nothing playing reads as something running.
    QSettings().remove(QStringLiteral("workspace/speedFooterBeatWhen"));
    QCOMPARE(SpeedMastersFooter::beatWhen(), SpeedMastersFooter::WhilePlaying);
    SpeedMastersFooter::setBeatStyle(SpeedMasterButton::Blink);
    SpeedMastersFooter footer(m_doc);
    footer.show();
    // Nothing on any master: nothing in the footer, nothing flashing.
    for (int i = 0; i < SpeedMasters::MaxCount; ++i)
        QVERIFY(!footer.button(i)->isVisible());

    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    look->setSpeedMaster(SpeedMasters::Master1);
    Scene *other = new Scene(m_doc);
    m_doc->addFunction(other);
    other->setSpeedMaster(SpeedMasters::Master1 + 1);
    QTRY_VERIFY(footer.button(0)->isVisible());      // looks are on Speed 1 and 2
    QTRY_COMPARE(footer.button(0)->text(), QString("Pars 128"));
    QVERIFY(footer.button(1)->isVisible());
    QVERIFY(!footer.button(2)->isVisible());          // the others stay out of the way
    QVERIFY(!footer.button(3)->isVisible());
    sm->setPaused(1, true);
    QTRY_COMPARE(footer.button(1)->text(), QString("Speed 2 paused"));
    other->setSpeedMaster(SpeedMasters::Inherit);
    QTRY_VERIFY(!footer.button(1)->isVisible());      // taken off: gone again

    // Nothing playing: no beat, all through two of them at 128.
    QElapsedTimer quiet;
    quiet.start();
    while (quiet.elapsed() < 1000)
    {
        QVERIFY(!footer.button(0)->isFired());
        QTest::qWait(20);
    }

    // The blink is the beat; the green level only while the rate moves.
    SpeedMastersFooter::setBeatWhen(SpeedMastersFooter::Always);
    footer.reloadBeatOptions();
    QTRY_VERIFY(footer.button(0)->isFired());
    QTRY_VERIFY(!footer.button(0)->isFired());
    QCOMPARE(footer.button(0)->levelWidth(), 0);
    sm->setRate(0, 0.5);                             // 50 %: a quarter of the bar
    QTRY_VERIFY(footer.button(0)->levelWidth() > 0);
    QVERIFY(qAbs(footer.button(0)->levelWidth() - (footer.button(0)->width() - 4) / 4) <= 1);
    QTRY_VERIFY_WITH_TIMEOUT(footer.button(0)->levelWidth() == 0
                             || !footer.button(0)->isVisible(), 4000);
    QCOMPARE(SpeedMastersFooter::buttonText("A very long name", 90, false),
             QString("A very lo%1 90").arg(QChar(0x2026)));

    footer.button(0)->click();                       // opens the window
    SpeedMastersPanel *panel = nullptr;
    foreach (QWidget *w, QApplication::topLevelWidgets())
        if (qobject_cast<SpeedMastersPanel *>(w) != nullptr && w->isVisible())
            panel = qobject_cast<SpeedMastersPanel *>(w);
    QVERIFY(panel != nullptr);
    panel->close();
}

/* "in the windows have mapping to midi targets" */
/* UX-34 (the walker's "0 px" Main Speed buttons): a master that comes into use
   shows its button at its width at once, in the status bar that holds the
   footer, not after the bar's next layout pass. */
void SpeedMastersPanel_Test::aMasterThatComesIntoUseIsShownAtItsWidth()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setName(0, "Main Speed");
    sm->setBpm(0, 56);
    QMainWindow win;
    win.resize(900, 200);
    SpeedMastersFooter *footer = new SpeedMastersFooter(m_doc);
    win.statusBar()->addWidget(footer, 0);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QCoreApplication::processEvents();
    QVERIFY(!footer->button(0)->isVisible());

    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    look->setSpeedMaster(SpeedMasters::Master1);
    // The footer's own look-again, and its tick, with no event pass between
    // them and the check.
    footer->applyCount();
    footer->tick();
    SpeedMasterButton *b = footer->button(0);
    QVERIFY(b->isVisible());
    QCOMPARE(b->text(), QString("Main Speed 56"));
    QVERIFY2(b->width() >= b->fontMetrics().horizontalAdvance(b->text()),
             qPrintable(QStringLiteral("the button is %1 px wide, its words need %2")
                            .arg(b->width()).arg(b->fontMetrics().horizontalAdvance(b->text()))));
    QVERIFY(b->height() > 0);
    QVERIFY(footer->width() >= b->width());
}

void SpeedMastersPanel_Test::aMasterFollowingTheTimelineShowsInTheFooter()
{
    SpeedMasters *sm = m_doc->speedMasters();
    QMainWindow win;
    win.resize(900, 200);
    SpeedMastersFooter *footer = new SpeedMastersFooter(m_doc);
    win.statusBar()->addWidget(footer, 0);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QCoreApplication::processEvents();
    QVERIFY(!footer->button(0)->isVisible());

    QVERIFY(sm->setFollow(0, SpeedMasters::ShowTimeline));
    footer->applyCount();
    footer->tick();
    SpeedMasterButton *b = footer->button(0);
    QVERIFY(b->isVisible());
    QVERIFY2(b->text().contains(sm->name(0).left(4)), qPrintable(b->text()));
    QVERIFY(b->width() > 0);
}

void SpeedMastersPanel_Test::aMastersInputsAreMappedInItsWindow()
{
    SpeedMasters *sm = m_doc->speedMasters();
    SpeedMastersPanel panel(m_doc);
    QCOMPARE(panel.row(0).inputs->text(), SpeedMastersPanel::inputsText(0));

    bool sawDialog = false;
    QTimer::singleShot(0, this, [&sawDialog]() {
        QDialog *dlg = qobject_cast<QDialog *>(modalOrFixtureEditor());
        QVERIFY(dlg != nullptr);
        sawDialog = dlg->objectName() == QLatin1String("speedMasterInputsDialog");
        InputSelectionWidget *rate = dlg->findChild<InputSelectionWidget *>("speedMasterInputRate");
        InputSelectionWidget *pause = dlg->findChild<InputSelectionWidget *>("speedMasterInputPause");
        QVERIFY(rate != nullptr && pause != nullptr);
        rate->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, 7)));
        pause->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, 8)));
        dlg->accept();
    });
    panel.row(0).inputs->click();
    QVERIFY(sawDialog);
    quint32 u = 99, c = 99;
    QVERIFY(sm->input(0, SpeedMasters::RateControl, &u, &c));
    QCOMPARE(u, quint32(0));
    QCOMPARE(c, quint32(7));
    QVERIFY(!sm->input(0, SpeedMasters::TapControl, nullptr, nullptr));
    QCOMPARE(panel.row(0).inputs->text(), SpeedMastersPanel::inputsText(2));

    // And the controller drives it.
    // Pick-up (Q299/Q313): the Rate fader first says where it is, near the
    // rate (1.0x = 128), and only then drives it.
    emit m_doc->inputOutputMap()->inputValueChanged(0, 7, 128);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 7, 255);
    QCOMPARE(sm->rate(0), 2.0);
    QCOMPARE(panel.row(0).rate->value(), 200);
    emit m_doc->inputOutputMap()->inputValueChanged(0, 8, 127);
    QVERIFY(sm->isPaused(0));

    // Cancel leaves them as they were.
    QTimer::singleShot(0, this, []() {
        QDialog *dlg = qobject_cast<QDialog *>(modalOrFixtureEditor());
        InputSelectionWidget *rate = dlg->findChild<InputSelectionWidget *>("speedMasterInputRate");
        rate->setInputSource(QSharedPointer<QLCInputSource>(new QLCInputSource(0, 99)));
        dlg->reject();
    });
    panel.row(0).inputs->click();
    QVERIFY(sm->input(0, SpeedMasters::RateControl, &u, &c));
    QCOMPARE(c, quint32(7));
}

/* "vs a blink can we have a bar that goes across the bug(s) in time .. a
   configurable option? No Blink, Blink, Bar" and "show action on that bug
   only when relevant .. all the time or not at all" */
/* The Inputs… window sets all three of a master's inputs on OK, so its
   pickers are asked of each other, not of the show: Move It Here from this
   master's own Rate clears the Rate picker (OK never writes it back beside
   Tap), and two pickers never take one free control. */
void SpeedMastersPanel_Test::itsPickersNeverShareAControl()
{
    SpeedMasters *sm = m_doc->speedMasters();
    InputOutputMap *iom = m_doc->inputOutputMap();
    sm->setInput(0, SpeedMasters::RateControl, 0, 70);
    SpeedMastersPanel panel(m_doc);

    bool refused = false;
    QTimer::singleShot(0, this, [&refused, iom]() {
        QDialog *dlg = qobject_cast<QDialog *>(modalOrFixtureEditor());
        QVERIFY(dlg != nullptr);
        auto done = qScopeGuard([dlg]() { dlg->accept(); });      // a failed check never hangs it
        InputSelectionWidget *tap = dlg->findChild<InputSelectionWidget *>("speedMasterInputTap");
        InputSelectionWidget *rate = dlg->findChild<InputSelectionWidget *>("speedMasterInputRate");
        tap->m_autoDetectInputButton->setChecked(true);
        emit iom->inputValueChanged(0, 70, 127);
        refused = tap->collisionBox()->isRefusing()
                  && tap->collisionBox()->text().contains("Rate (Speed Masters)");
        tap->collisionBox()->moveButton()->click();
        tap->m_autoDetectInputButton->setChecked(false);
        QVERIFY(rate->inputSource().isNull());
        QCOMPARE(tap->inputSource()->channel(), 70u);
    });
    panel.row(0).inputs->click();
    QVERIFY(refused);
    quint32 u = 99, c = 99;
    QVERIFY(sm->input(0, SpeedMasters::TapControl, &u, &c));
    QCOMPARE(c, 70u);
    QVERIFY2(!sm->input(0, SpeedMasters::RateControl, nullptr, nullptr), "Rate written back onto Tap's control");

    // Pause on a free control, then Rate on the same one: refused, naming Pause.
    refused = false;
    QTimer::singleShot(0, this, [&refused, iom]() {
        QDialog *dlg = qobject_cast<QDialog *>(modalOrFixtureEditor());
        QVERIFY(dlg != nullptr);
        auto done = qScopeGuard([dlg]() { dlg->accept(); });      // a failed check never hangs it
        InputSelectionWidget *rate = dlg->findChild<InputSelectionWidget *>("speedMasterInputRate");
        InputSelectionWidget *pause = dlg->findChild<InputSelectionWidget *>("speedMasterInputPause");
        pause->m_autoDetectInputButton->setChecked(true);
        emit iom->inputValueChanged(0, 80, 127);
        pause->m_autoDetectInputButton->setChecked(false);
        QVERIFY(!pause->collisionBox()->isRefusing());
        QCOMPARE(pause->inputSource()->channel(), 80u);
        rate->m_autoDetectInputButton->setChecked(true);
        emit iom->inputValueChanged(0, 80, 127);
        rate->m_autoDetectInputButton->setChecked(false);
        refused = rate->collisionBox()->isRefusing() && rate->collisionBox()->text().contains("Pause (Speed Masters)");
        QVERIFY(rate->inputSource().isNull());
        rate->collisionBox()->cancelButton()->click();
    });
    panel.row(0).inputs->click();
    QVERIFY(refused);
    QVERIFY(sm->input(0, SpeedMasters::PauseControl, &u, &c));
    QCOMPARE(c, 80u);
    QVERIFY(!sm->input(0, SpeedMasters::RateControl, nullptr, nullptr));
}

void SpeedMastersPanel_Test::theBeatIsABlinkABarOrNothingAlwaysOrWhilePlaying()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setBpm(0, 120);
    Scene *look = new Scene(m_doc);
    m_doc->addFunction(look);
    look->setSpeedMaster(SpeedMasters::Master1);
    const SpeedMasterButton::BeatStyle wasStyle = SpeedMastersFooter::beatStyle();
    const SpeedMastersFooter::BeatWhen wasWhen = SpeedMastersFooter::beatWhen();
    auto restore = qScopeGuard([&]() {
        SpeedMastersFooter::setBeatStyle(wasStyle);
        SpeedMastersFooter::setBeatWhen(wasWhen);
    });
    SpeedMastersFooter footer(m_doc);
    footer.show();
    SpeedMasterButton *b = footer.button(0);
    QTRY_VERIFY(b->isVisible());

    // A bar across each beat: it grows through the beat; no blink.
    SpeedMastersFooter::setBeatStyle(SpeedMasterButton::Bar);
    SpeedMastersFooter::setBeatWhen(SpeedMastersFooter::Always);
    footer.reloadBeatOptions();
    int least = INT_MAX, most = 0;
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < 700)                       // more than a beat at 120
    {
        QTest::qWait(20);
        least = qMin(least, b->beatBarWidth());
        most = qMax(most, b->beatBarWidth());
        QVERIFY(!b->isFired());
    }
    QVERIFY2(most > b->width() / 2 && least < b->width() / 4,
             qPrintable(QString("the bar went from %1 to %2 px").arg(least).arg(most)));

    // No beat: neither.
    SpeedMastersFooter::setBeatStyle(SpeedMasterButton::NoBeat);
    footer.reloadBeatOptions();
    QTest::qWait(100);                              // the next frames repaint without it
    for (int k = 0; k < 30; ++k)
    {
        QTest::qWait(20);
        QVERIFY(!b->isFired() && b->beatBarWidth() == 0);
    }

    // Blink, but only while something on it plays: nothing until the look runs.
    SpeedMastersFooter::setBeatStyle(SpeedMasterButton::Blink);
    SpeedMastersFooter::setBeatWhen(SpeedMastersFooter::WhilePlaying);
    footer.reloadBeatOptions();
    QTest::qWait(600);
    for (int k = 0; k < 30; ++k)
    {
        QTest::qWait(20);
        QVERIFY(!b->isFired());
    }
    look->m_running = true;                         // as preRun() marks it
    QTRY_VERIFY_WITH_TIMEOUT(b->isFired(), 2000);
    look->m_running = false;
}

/* "when I set something on the speed masters .. and then double click on
   the icon it resets those" */
void SpeedMastersPanel_Test::doubleClickingAMasterChangesNothing()
{
    SpeedMasters *sm = m_doc->speedMasters();
    sm->setCount(6);
    for (int i = 0; i < 6; ++i)
    {
        Scene *look = new Scene(m_doc);
        m_doc->addFunction(look);
        look->setSpeedMaster(SpeedMasters::Master1 + i);
    }
    const SpeedMasterButton::BeatStyle wasStyle = SpeedMastersFooter::beatStyle();
    const SpeedMastersFooter::BeatWhen wasWhen = SpeedMastersFooter::beatWhen();
    auto restore = qScopeGuard([&]() {
        SpeedMastersFooter::setBeatStyle(wasStyle);
        SpeedMastersFooter::setBeatWhen(wasWhen);
    });
    SpeedMastersFooter::setBeatStyle(SpeedMasterButton::Bar);
    SpeedMastersFooter::setBeatWhen(SpeedMastersFooter::Always);

    sm->setName(0, "Pars");
    sm->setBpm(0, 133.5);
    sm->setRate(0, 1.25);
    QVERIFY(sm->setFollow(1, 0, 2.0));
    sm->setBpm(2, 97);
    sm->setPaused(2, true);
    sm->setInput(3, SpeedMasters::TapControl, 1, 42);
    for (int i = 0; i < 4; ++i)
        sm->tap(4);
    sm->setBpm(5, 87.25);           // more decimals than the panel shows

    auto state = [sm]() {
        QStringList s;
        s << QString::number(sm->count());
        for (int i = 0; i < sm->count(); ++i)
        {
            quint32 u = 0, ch = 0;
            const bool in = sm->input(i, SpeedMasters::TapControl, &u, &ch);
            s << QString("%1|%2|%3|%4|%5|%6|%7|%8|%9")
                 .arg(sm->name(i)).arg(int(sm->mode(i))).arg(sm->follows(i)).arg(sm->ratio(i))
                 .arg(sm->setBpm(i), 0, 'f', 6).arg(sm->rate(i)).arg(sm->isPaused(i))
                 .arg(in).arg(QString("%1/%2").arg(u).arg(ch));
        }
        s << QString::number(int(SpeedMastersFooter::beatStyle()))
          << QString::number(int(SpeedMastersFooter::beatWhen()));
        return s;
    };
    const QStringList before = state();
    m_doc->resetModified();
    // A real double click: press, release, the double-click press, release
    // (QTest::mouseDClick alone never releases, so a button never clicks).
    auto doubleClick = [](QWidget *w) {
        QTest::mouseClick(w, Qt::LeftButton);
        QTest::mouseDClick(w, Qt::LeftButton);
        QTest::mouseRelease(w, Qt::LeftButton);
    };

    QWidget win;
    SpeedMastersFooter *footer = new SpeedMastersFooter(m_doc, &win);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTRY_VERIFY(footer->button(5)->isVisible());

    auto findPanel = []() -> SpeedMastersPanel * {
        foreach (QWidget *w, QApplication::topLevelWidgets())
            if (qobject_cast<SpeedMastersPanel *>(w) != nullptr && w->isVisible())
                return qobject_cast<SpeedMastersPanel *>(w);
        return nullptr;
    };
    for (int i = 0; i < 6; ++i)
    {
        QSignalSpy clicks(footer->button(i), &QToolButton::clicked);
        doubleClick(footer->button(i));
        QTest::qWait(100);
        QCOMPARE(clicks.count(), 2);
        QCOMPARE(state(), before);
    }
    SpeedMastersPanel *panel = findPanel();
    QVERIFY(panel != nullptr);
    for (int i = 0; i < 6; ++i)
    {
        const SpeedMastersPanel::Row &r = panel->row(i);
        for (QWidget *w : { (QWidget *)r.light, (QWidget *)r.name, (QWidget *)r.bpm, (QWidget *)r.rateText })
        {
            doubleClick(w);
            QTest::qWait(50);
            QCOMPARE(state(), before);
        }
    }
    // Moving on from a field without changing it changes nothing either.
    for (int i = 0; i < 6; ++i)
    {
        panel->row(i).bpm->setFocus();
        panel->row(i).name->setFocus();
        QTest::qWait(20);
        QCOMPARE(state(), before);
    }
    QTest::qWait(600);              // the lights and the footer tick
    QCOMPARE(state(), before);
    QVERIFY(!m_doc->isModified());  // nothing was changed, so nothing to save

    /* The window goes with the main window, a name field still focused:
       losing focus as it goes said "edited" into a panel already gone (a
       Qt assertion; a crash without one). */
    panel->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(panel));
    panel->row(1).name->setFocus();
    QTRY_VERIFY(panel->row(1).name->hasFocus());
    QTest::keyClicks(panel->row(1).name, "Movers");
    QCOMPARE(sm->name(1), QString("Speed 2"));      // not until it's left
    delete panel;
    QCOMPARE(sm->name(1), QString("Movers"));         // ... or the window goes
}

QTEST_MAIN(SpeedMastersPanel_Test)
