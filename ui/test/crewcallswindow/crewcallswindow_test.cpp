/*
  Q Light Controller Plus - qlcconsole
  crewcallswindow_test.cpp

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
#include <QPushButton>
#include <QToolButton>
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QPointer>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QDir>

#include "showtreecontroller.h"
#include "crewcallswindow.h"
#include "crewsettingspage.h"
#include "showsettingsdialog.h"
#include "showtreemodel.h"
#include "showtreeview.h"
#include "crewcalls.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "crewcallswindow_test.h"

using namespace ShowTree;

namespace
{
/** The table as text, a row a line: "1.1|Preshow|House|House to half|House out"; a song "# 1 — Opening" */
QStringList said(const CrewCallsWindow &w)
{
    QStringList out;
    for (int r = 0; r < w.table()->rowCount(); ++r)
    {
        if (w.rows().at(r).kind == CrewCallsWindow::Song)
        {
            out << QStringLiteral("# ") + w.table()->item(r, 0)->text();
            continue;
        }
        QStringList cells;
        for (int c = 0; c < w.table()->columnCount(); ++c)
            cells << w.table()->item(r, c)->text();
        out << cells.join(QLatin1Char('|'));
    }
    return out;
}

/** The editor over a cell now (one just closed is still a child, hidden) */
QLineEdit *editor(const CrewCallsWindow &w)
{
    for (QLineEdit *line : w.table()->findChildren<QLineEdit *>(QStringLiteral("crewCallWords")))
        if (w.table()->isEditing() && line->isVisible())
            return line;
    return nullptr;
}

QMenu *stationMenu(const CrewCallsWindow &w)
{
    return w.findChild<QMenu *>(QStringLiteral("crewCallsStationMenu"));
}

QAction *item(const QMenu *menu, const QString &text)
{
    for (QAction *a : menu == nullptr ? QList<QAction *>() : menu->actions())
        if (a->text() == text)
            return a;
    return nullptr;
}

/** Return in a cell: it commits on the event loop's next turn */
void enter(const CrewCallsWindow &w)
{
    QTest::keyClick(editor(w), Qt::Key_Return);
    QCoreApplication::processEvents();
}

void settle()
{
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
}
} // namespace

void CrewCallsWindow_Test::init()
{
    m_doc = new Doc(this);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Spring Show");
    m_list = st->addCueList(prod, "Main");
    m_cues.clear();
    const QList<QPair<QString, QString>> cues = {
        { "1.1", "Preshow" }, { "1.2", "House out" }, { "2.1", "Curtain" }, { "2.2", "Finale" } };
    for (const auto &c : cues)
    {
        const quint32 id = st->addCue(m_list, int(m_cues.count()) - 1, c.second);
        QVERIFY(id != invalidId());
        Cue cue = *st->cue(id);
        cue.number = c.first;
        QVERIFY(st->setCue(cue));
        m_cues << id;
    }
    QVERIFY(st->setNumbering(prod, Numbering::ShowPartIteration));
    QCOMPARE(st->sections(m_list).count(), 2);
    QVERIFY(st->setSectionName(m_list, st->sections(m_list).first(), "Opening"));
    m_house = m_doc->crewCalls()->addStation("House");
    m_rail = m_doc->crewCalls()->addStation("Fly rail");
    QVERIFY(st->setCueCall(m_cues[0], m_house, "House to half", "House at half"));
    QVERIFY(st->setCueCall(m_cues[2], m_rail, "Main drape", "Fly it"));
    QVERIFY(st->setCueCall(m_cues[2], m_house, "House to black", QString()));
}

void CrewCallsWindow_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void CrewCallsWindow_Test::everyCueUnderItsSong()
{
    CrewCallsWindow w(m_doc);
    w.show();
    // The list's order, a cue's calls in the stations' order, a cue with none asking for one.
    QCOMPARE(said(w), QStringList({ "# 1 — Opening",
                                    "1.1|Preshow|House|House to half|House at half",
                                    "1.2|House out|+ Call||",
                                    "# 2",
                                    "2.1|Curtain|House|House to black|",
                                    "||Fly rail|Main drape|Fly it",
                                    "2.2|Finale|+ Call||" }));
    QCOMPARE(w.findChild<QLabel *>("crewCallsSummary")->text(), QString("3 calls on 2 cues. House: 2, Fly rail: 1"));
    // One cue list: nothing to pick. Nothing to explain either.
    QVERIFY(!w.findChild<QComboBox *>("crewCallsList")->isVisible());
    QVERIFY(!w.findChild<QLabel *>("crewCallsNotice")->isVisible());

    // A skipped cue says so.
    ShowTreeController *st = m_doc->showTree();
    Cue skipped = *st->cue(m_cues[1]);
    skipped.skip = true;
    QVERIFY(st->setCue(skipped));
    settle();
    QCOMPARE(w.table()->item(2, CrewCallsWindow::ColName)->text(), QString("House out (skipped)"));

    // A second list can be picked; its cues only.
    const quint32 other = st->addCueList(st->currentProduction(), "Bows");
    const quint32 bow = st->addCue(other, -1, "Bow");
    QVERIFY(st->setCueCall(bow, m_house, "House up", QString()));
    settle();
    QComboBox *lists = w.findChild<QComboBox *>("crewCallsList");
    QVERIFY(lists->isVisible());
    QCOMPARE(lists->itemText(0), QString("Main (main)"));
    QCOMPARE(w.table()->rowCount(), 7);
    w.setListId(other);
    QCOMPARE(lists->currentText(), QString("Bows"));
    QVERIFY2(said(w).last().endsWith("|Bow|House|House up|"), qPrintable(said(w).last()));
}

void CrewCallsWindow_Test::typingIsOneUndoStep()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    const int steps = st->undoSteps().count();
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStandby);
    w.table()->editItem(w.table()->currentItem());
    QLineEdit *line = editor(w);
    QVERIFY(line != nullptr);
    QCOMPARE(line->text(), QString("House to half"));
    QCOMPARE(line->maxLength(), int(CrewCall::kMaxWords));
    line->selectAll();
    QTest::keyClicks(line, "House to  quarter ");
    // Nothing yet: a phone never shows half a word.
    QCOMPARE(st->cueCalls(m_cues[0]).first().standby, QString("House to half"));
    enter(w);
    QCOMPARE(st->cueCalls(m_cues[0]).first().standby, QString("House to quarter"));
    QCOMPARE(st->cueCalls(m_cues[0]).first().go, QString("House at half"));
    QCOMPARE(st->undoSteps().count(), steps + 1);
    settle();
    QCOMPARE(w.table()->item(1, CrewCallsWindow::ColStandby)->text(), QString("House to quarter"));
    // Return ended the typing, not the window.
    QVERIFY(w.isVisible());
    QVERIFY(st->undoShared());
    settle();
    QCOMPARE(w.table()->item(1, CrewCallsWindow::ColStandby)->text(), QString("House to half"));
    // The cue and its name are the Show Tree's.
    QVERIFY(!w.table()->item(1, CrewCallsWindow::ColCue)->flags().testFlag(Qt::ItemIsEditable));
    QVERIFY(!w.table()->item(1, CrewCallsWindow::ColName)->flags().testFlag(Qt::ItemIsEditable));
}

void CrewCallsWindow_Test::aNewCallKeepsNothingUntilItHasWords()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    const int steps = st->undoSteps().count();
    // Add Call offers the stations the cue doesn't call.
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStandby);
    QToolButton *add = w.findChild<QToolButton *>("crewCallsAdd");
    QVERIFY(add->isEnabled());
    emit add->menu()->aboutToShow();
    QVERIFY(!item(add->menu(), "House")->isEnabled());
    item(add->menu(), "Fly rail")->trigger();
    // Its row is there, being typed in; the show has nothing of it.
    QCOMPARE(said(w).at(2), QString("||Fly rail||"));
    QCOMPARE(w.table()->currentRow(), 2);
    QCOMPARE(w.table()->currentColumn(), int(CrewCallsWindow::ColStandby));
    QLineEdit *line = editor(w);
    QVERIFY(line != nullptr);
    QCOMPARE(line->placeholderText(), QString("Standby words"));
    QCOMPARE(st->undoSteps().count(), steps);
    QTest::keyClicks(line, "Stand by the drape");
    enter(w);
    settle();
    QCOMPARE(st->cueCalls(m_cues[0]).count(), 2);
    QCOMPARE(st->undoSteps().count(), steps + 1);
    QCOMPARE(said(w).at(2), QString("||Fly rail|Stand by the drape|"));
    // Both stations are called now: nothing left to add, and it says why.
    QVERIFY(!add->isEnabled());
    QVERIFY(add->toolTip().contains("Every station"));

    // Its words cleared: the call is off the cue, the row stays to type in again.
    w.table()->item(2, CrewCallsWindow::ColStandby)->setText(QString());
    settle();
    QCOMPARE(st->cueCalls(m_cues[0]).count(), 1);
    QCOMPARE(said(w).at(2), QString("||Fly rail||"));
    // Remove Call takes the row too.
    w.table()->setCurrentCell(2, CrewCallsWindow::ColGo);
    w.findChild<QPushButton *>("crewCallsRemove")->click();
    QCOMPARE(said(w).at(2), QString("1.2|House out|+ Call||"));
}

void CrewCallsWindow_Test::plusCallAsksTheStation()
{
    CrewCallsWindow w(m_doc);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const QRect cell = w.table()->visualItemRect(w.table()->item(2, CrewCallsWindow::ColStation));
    QTest::mouseClick(w.table()->viewport(), Qt::LeftButton, Qt::NoModifier, cell.center());
    QVERIFY(stationMenu(w) != nullptr);
    QCOMPARE(stationMenu(w)->actions().count(), 2);
    item(stationMenu(w), "Fly rail")->trigger();
    stationMenu(w)->close();
    QCOMPARE(said(w).at(2), QString("1.2|House out|Fly rail||"));
    QVERIFY(editor(w) != nullptr);
    QTest::keyClicks(editor(w), "Legs in");
    enter(w);
    QCOMPARE(m_doc->showTree()->cueCalls(m_cues[1]).value(0).standby, QString("Legs in"));
    QTRY_VERIFY(stationMenu(w) == nullptr);

    // Return on a cue without a call asks as well, and types where it was asked.
    settle();
    w.table()->setFocus();
    w.table()->setCurrentCell(6, CrewCallsWindow::ColGo);
    QTest::keyClick(w.table(), Qt::Key_Return);
    QVERIFY(stationMenu(w) != nullptr);
    item(stationMenu(w), "House")->trigger();
    QCOMPARE(said(w).at(6), QString("2.2|Finale|House||"));
    QCOMPARE(w.table()->currentColumn(), int(CrewCallsWindow::ColGo));
    QVERIFY(editor(w) != nullptr);
}

void CrewCallsWindow_Test::oneStationTakesWordsOnEveryCue()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    w.setStation(m_rail);
    QCOMPARE(said(w), QStringList({ "# 1 — Opening",
                                    "1.1|Preshow|Fly rail||",
                                    "1.2|House out|Fly rail||",
                                    "# 2",
                                    "2.1|Curtain|Fly rail|Main drape|Fly it",
                                    "2.2|Finale|Fly rail||" }));
    QCOMPARE(w.findChild<QLabel *>("crewCallsSummary")->text(), QString("1 call on 1 cue. Fly rail: 1"));
    // Typed straight into a cue that had none.
    w.table()->item(2, CrewCallsWindow::ColGo)->setText("Legs in");
    settle();
    QCOMPARE(st->cueCalls(m_cues[1]).count(), 1);
    QCOMPARE(st->cueCalls(m_cues[1]).first().station, m_rail);
    QCOMPARE(st->cueCalls(m_cues[1]).first().go, QString("Legs in"));
    // An empty row is no call to remove.
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStandby);
    QVERIFY(!w.findChild<QPushButton *>("crewCallsRemove")->isEnabled());
    // Everyone's again: the empty rows are gone.
    w.setStation(0);
    QCOMPARE(said(w).at(1), QString("1.1|Preshow|House|House to half|House at half"));
    QCOMPARE(said(w).at(2), QString("1.2|House out|Fly rail||Legs in"));
}

void CrewCallsWindow_Test::onlyCuesWithCalls()
{
    CrewCallsWindow w(m_doc);
    w.show();
    QCheckBox *only = w.findChild<QCheckBox *>("crewCallsOnly");
    only->setChecked(true);
    QCOMPARE(said(w), QStringList({ "# 1 — Opening",
                                    "1.1|Preshow|House|House to half|House at half",
                                    "# 2",
                                    "2.1|Curtain|House|House to black|",
                                    "||Fly rail|Main drape|Fly it" }));
    w.setStation(m_rail);
    QCOMPARE(said(w), QStringList({ "# 2", "2.1|Curtain|Fly rail|Main drape|Fly it" }));
    // Nothing to show: it says so, and what to do.
    QVERIFY(m_doc->showTree()->setCueCall(m_cues[2], m_rail, QString(), QString()));
    settle();
    QCOMPARE(w.table()->rowCount(), 0);
    QLabel *notice = w.findChild<QLabel *>("crewCallsNotice");
    QVERIFY(notice->isVisible());
    QVERIFY2(notice->text().contains("No cue calls Fly rail"), qPrintable(notice->text()));
    // Opened at a cue it hides: the cue is shown.
    w.showCue(m_cues[3]);
    QVERIFY(!only->isChecked());
    QCOMPARE(w.rows().at(w.table()->currentRow()).cue, m_cues[3]);
}

void CrewCallsWindow_Test::aCallGoesToAnotherStation()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    const int steps = st->undoSteps().count();
    w.table()->setFocus();
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStation);
    QTest::keyClick(w.table(), Qt::Key_Return);
    QMenu *menu = stationMenu(w);
    QVERIFY(menu != nullptr);
    QVERIFY(item(menu, "House")->isChecked());
    item(menu, "Fly rail")->trigger();
    QCOMPARE(said(w).at(1), QString("1.1|Preshow|Fly rail|House to half|House at half"));
    QCOMPARE(st->cueCalls(m_cues[0]).count(), 1);
    QCOMPARE(st->cueCalls(m_cues[0]).first().station, m_rail);
    QCOMPARE(st->undoSteps().count(), steps + 1);
    // Never onto a station the cue calls already.
    menu->close();
    QTRY_VERIFY(stationMenu(w) == nullptr);
    w.table()->setCurrentCell(4, CrewCallsWindow::ColStation);
    QTest::keyClick(w.table(), Qt::Key_Return);
    QVERIFY(stationMenu(w) != nullptr);
    QVERIFY(!item(stationMenu(w), "Fly rail")->isEnabled());
}

void CrewCallsWindow_Test::removingSeveralIsOneStep()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    const int steps = st->undoSteps().count();
    w.table()->setCurrentCell(4, CrewCallsWindow::ColStandby);
    w.table()->setRangeSelected(QTableWidgetSelectionRange(1, 0, 5, 4), true);
    QPushButton *remove = w.findChild<QPushButton *>("crewCallsRemove");
    QCOMPARE(remove->text(), QString("Remove 3 Calls"));
    remove->click();
    QCOMPARE(st->undoSteps().count(), steps + 1);
    for (quint32 cue : std::as_const(m_cues))
        QVERIFY(st->cueCalls(cue).isEmpty());
    QVERIFY(st->undoShared());
    settle();
    QCOMPARE(st->cueCalls(m_cues[0]).count(), 1);
    QCOMPARE(st->cueCalls(m_cues[2]).count(), 2);
    QCOMPARE(w.findChild<QLabel *>("crewCallsSummary")->text(), QString("3 calls on 2 cues. House: 2, Fly rail: 1"));
}

void CrewCallsWindow_Test::deleteClearsTheWordsPicked()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    w.table()->setFocus();
    // On the standby: the GO stays.
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStandby);
    QTest::keyClick(w.table(), Qt::Key_Delete);
    QCOMPARE(st->cueCalls(m_cues[0]).count(), 1);
    QCOMPARE(st->cueCalls(m_cues[0]).first().standby, QString());
    QCOMPARE(st->cueCalls(m_cues[0]).first().go, QString("House at half"));
    // On the station: the call.
    w.table()->setCurrentCell(5, CrewCallsWindow::ColStation);
    QTest::keyClick(w.table(), Qt::Key_Backspace);
    QCOMPARE(st->cueCalls(m_cues[2]).count(), 1);
    QCOMPARE(st->cueCalls(m_cues[2]).first().station, m_house);
    // On the cue: nothing.
    const int steps = st->undoSteps().count();
    w.table()->setCurrentCell(4, CrewCallsWindow::ColCue);
    QTest::keyClick(w.table(), Qt::Key_Delete);
    QCOMPARE(st->undoSteps().count(), steps);
}

void CrewCallsWindow_Test::tabGoesFromWordsToWords()
{
    CrewCallsWindow w(m_doc);
    w.show();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    w.table()->setCurrentCell(1, CrewCallsWindow::ColGo);
    w.table()->editItem(w.table()->currentItem());
    QVERIFY(editor(w) != nullptr);
    QTest::keyClicks(editor(w), "!");
    // Over the "+ Call" cue and the song's heading, to the next call.
    QTest::keyClick(editor(w), Qt::Key_Tab);
    QCOMPARE(w.table()->currentRow(), 4);
    QCOMPARE(w.table()->currentColumn(), int(CrewCallsWindow::ColStandby));
    QVERIFY(m_doc->showTree()->cueCalls(m_cues[0]).first().go.contains('!'));
    // The refresh that edit asked for waits for the typing to end.
    settle();
    QVERIFY(editor(w) != nullptr);
    QTest::keyClick(editor(w), Qt::Key_Backtab);
    QCOMPARE(w.table()->currentRow(), 1);
    QCOMPARE(w.table()->currentColumn(), int(CrewCallsWindow::ColGo));
    // Esc leaves the words as they were; again, it closes the window.
    QTest::keyClicks(editor(w), "?");
    QTest::keyClick(editor(w), Qt::Key_Escape);
    settle();
    QVERIFY(editor(w) == nullptr);
    QVERIFY(w.isVisible());
    QVERIFY(!m_doc->showTree()->cueCalls(m_cues[0]).first().go.contains('?'));
    QTest::keyClick(w.table(), Qt::Key_Escape);
    QVERIFY(!w.isVisible());
}

void CrewCallsWindow_Test::aHandMovedMachinesCallsShow()
{
    Fixture *drape = new Fixture(m_doc);
    drape->setName("Traveller");
    drape->setAddress(0);
    drape->setUniverse(0);
    drape->setChannels(1);
    drape->setStageLook(Fixture::CurtainLook);
    QVERIFY(m_doc->addFixture(drape));
    Scene *open = new Scene(m_doc);
    open->setName("Traveller open");
    open->setValue(drape->id(), 0, 255);
    QVERIFY(m_doc->addFunction(open));
    ShowTreeController *st = m_doc->showTree();
    Target layer;
    layer.function = open->id();
    QVERIFY(st->addLayer(m_cues[1], layer) != invalidId());
    drape->setMovedByPerson(true, m_rail);
    CrewCalls *crew = m_doc->crewCalls();
    QCOMPARE(crew->callsOnPaper(m_cues[1]).count(), 1);

    CrewCallsWindow w(m_doc);
    w.show();
    const QString words = "Traveller: pull open";
    QCOMPARE(said(w).at(2), QString("1.2|House out|Fly rail|%1|%1").arg(words));
    QCOMPARE(w.rows().at(2).kind, CrewCallsWindow::Made);
    // The cue makes it: not typed over, not removed, and it says why.
    QVERIFY(!w.table()->item(2, CrewCallsWindow::ColStandby)->flags().testFlag(Qt::ItemIsEditable));
    QVERIFY(w.table()->item(2, CrewCallsWindow::ColStandby)->toolTip().contains("Called by itself"));
    w.table()->setCurrentCell(2, CrewCallsWindow::ColStandby);
    QPushButton *remove = w.findChild<QPushButton *>("crewCallsRemove");
    QVERIFY(!remove->isEnabled());
    QVERIFY(remove->toolTip().contains("by itself"));
    QVERIFY(w.findChild<QLabel *>("crewCallsSummary")->text().startsWith("4 calls on 3 cues."));
    // A typed call that names it says it already, as on the phone.
    QVERIFY(st->setCueCall(m_cues[1], m_rail, "Traveller, slowly", QString()));
    settle();
    QCOMPARE(said(w).at(2), QString("1.2|House out|Fly rail|Traveller, slowly|"));
    QCOMPARE(said(w).at(3), QString("# 2"));
    // Any other words stand beside it.
    QVERIFY(st->setCueCall(m_cues[1], m_rail, "Cyc strip", QString()));
    settle();
    QCOMPARE(said(w).at(3), QString("||Fly rail|%1|%1").arg(words));
    // Nobody pulls it: that shows too.
    drape->setMovedByPerson(true, 0);
    QVERIFY(st->setCueCall(m_cues[1], m_rail, QString(), QString()));
    settle();
    QCOMPARE(said(w).at(2), QString("1.2|House out|No station|%1|%1").arg(words));
}

void CrewCallsWindow_Test::operateOnlyShows()
{
    CrewCallsWindow w(m_doc);
    w.show();
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStandby);
    QToolButton *add = w.findChild<QToolButton *>("crewCallsAdd");
    QPushButton *remove = w.findChild<QPushButton *>("crewCallsRemove");
    QVERIFY(add->isEnabled());
    QVERIFY(remove->isEnabled());
    const int steps = m_doc->showTree()->undoSteps().count();
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(w.findChild<QLabel *>("crewCallsNotice")->isVisible());
    QVERIFY(!w.table()->item(1, CrewCallsWindow::ColStandby)->flags().testFlag(Qt::ItemIsEditable));
    QCOMPARE(w.table()->item(1, CrewCallsWindow::ColStandby)->text(), QString("House to half"));
    QCOMPARE(w.table()->item(2, CrewCallsWindow::ColStation)->text(), QString());
    QVERIFY(!add->isEnabled());
    QVERIFY(!remove->isEnabled());
    QVERIFY(remove->toolTip().contains("Operate"));
    w.table()->setFocus();
    QTest::keyClick(w.table(), Qt::Key_Delete);
    w.addCall({ m_cues[1] }, m_house);
    w.removeSelected();
    QCOMPARE(m_doc->showTree()->undoSteps().count(), steps);
    QCOMPARE(m_doc->showTree()->cueCalls(m_cues[0]).count(), 1);
    // A rehearsal is for changing them.
    m_doc->setRehearsalMode(true);
    settle();
    QVERIFY(w.table()->item(1, CrewCallsWindow::ColStandby)->flags().testFlag(Qt::ItemIsEditable));
    QVERIFY(!w.findChild<QLabel *>("crewCallsNotice")->isVisible());
    m_doc->setMode(Doc::Design);
}

void CrewCallsWindow_Test::theStageManagersViewIsAButtonAway()
{
    CrewCallsWindow w(m_doc);
    w.show();
    QPushButton *b = w.findChild<QPushButton *>("crewCallsManager");
    QVERIFY(b != nullptr && b->isVisible());
    QCOMPARE(b->text(), QString("Stage Manager's View…"));
    // Running the show is when they need it: it opens in Operate too, on their row.
    m_doc->setMode(Doc::Operate);
    settle();
    QVERIFY(b->isEnabled());
    b->click();
    ShowSettingsDialog *d = w.findChild<ShowSettingsDialog *>();
    QVERIFY(d != nullptr);
    QListWidget *list = d->crewPage()->stationList();
    QVERIFY2(list->currentItem()->text().startsWith("Stage manager"), qPrintable(list->currentItem()->text()));
    d->close();
    m_doc->setMode(Doc::Design);
}

void CrewCallsWindow_Test::anEmptyShowSaysWhatToDo()
{
    CrewCalls *crew = m_doc->crewCalls();
    QVERIFY(crew->removeStation(m_house));
    QVERIFY(crew->removeStation(m_rail));
    CrewCallsWindow w(m_doc);
    w.show();
    QLabel *notice = w.findChild<QLabel *>("crewCallsNotice");
    QVERIFY(notice->isVisible());
    QVERIFY2(notice->text().contains("Crew Stations…"), qPrintable(notice->text()));
    QVERIFY(!w.table()->isVisible());
    QVERIFY(w.findChild<QPushButton *>("crewCallsStations")->isEnabled());
    QVERIFY(!w.findChild<QToolButton *>("crewCallsAdd")->isEnabled());
    // Named: the cues are there, with no reopening.
    crew->addStation("Spot 1");
    settle();
    QVERIFY(w.table()->isVisible());
    QVERIFY(!notice->isVisible());
    QCOMPARE(said(w).at(1), QString("1.1|Preshow|+ Call||"));

    Doc bare(this);
    bare.crewCalls()->addStation("House");
    CrewCallsWindow none(&bare);
    none.show();
    QVERIFY(none.findChild<QLabel *>("crewCallsNotice")->text().contains("no cues"));
    QVERIFY(!none.table()->isVisible());
}

void CrewCallsWindow_Test::editsElsewhereShowAndTheCellStays()
{
    ShowTreeController *st = m_doc->showTree();
    CrewCallsWindow w(m_doc);
    w.show();
    w.table()->setCurrentCell(5, CrewCallsWindow::ColGo);
    // A call given to an earlier cue moves the rows; the cell is still that call's.
    QVERIFY(st->setCueCall(m_cues[0], m_rail, "Legs in", QString()));
    settle();
    QCOMPARE(w.table()->rowCount(), 8);
    QCOMPARE(w.table()->currentRow(), 6);
    QCOMPARE(w.table()->currentColumn(), int(CrewCallsWindow::ColGo));
    QCOMPARE(w.table()->currentItem()->text(), QString("Fly it"));
    // One changed while a cell is typed in waits for it, and loses nothing.
    w.table()->editItem(w.table()->currentItem());
    editor(w)->setText("Fly it out");
    QVERIFY(st->setCueCall(m_cues[0], m_rail, QString(), QString()));
    settle();
    QVERIFY(editor(w) != nullptr);
    QCOMPARE(w.table()->rowCount(), 8);
    enter(w);
    settle();
    QCOMPARE(w.table()->rowCount(), 7);
    QCOMPARE(st->cueCalls(m_cues[2]).first().go, QString("Fly it out"));
    // A station renamed shows its new name.
    CrewPlan plan = m_doc->crewCalls()->plan();
    QVERIFY(plan.rename(m_rail, "Rail"));
    m_doc->crewCalls()->setPlan(plan);
    settle();
    QCOMPARE(w.table()->item(5, CrewCallsWindow::ColStation)->text(), QString("Rail"));
}

void CrewCallsWindow_Test::theCuePageOpensItAtItsCue()
{
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(view.selectNode(m_cues[2]));
    settle();
    QCOMPARE(view.findChild<QLabel *>("stCueCalls")->text(), QString("Fly rail, House"));
    QPushButton *calls = view.findChild<QPushButton *>("stCueCallsEdit");
    QVERIFY(calls != nullptr);
    calls->click();
    QPointer<CrewCallsWindow> w = view.findChild<CrewCallsWindow *>();
    QVERIFY(w != nullptr);
    QVERIFY(w->isVisible());
    // Beside the Show Tree, never over it.
    QVERIFY(!w->isModal());
    QCOMPARE(w->rows().at(w->table()->currentRow()).cue, m_cues[2]);
    // Another cue's Calls…: the same window, there.
    QVERIFY(view.selectNode(m_cues[0]));
    settle();
    calls->click();
    QCOMPARE(view.findChildren<CrewCallsWindow *>().count(), 1);
    QCOMPARE(w->rows().at(w->table()->currentRow()).cue, m_cues[0]);
    // The cue page follows what is typed there.
    w->table()->setCurrentCell(w->table()->currentRow(), CrewCallsWindow::ColStation);
    QTest::keyClick(w->table(), Qt::Key_Delete);
    settle();
    QTRY_COMPARE(view.findChild<QLabel *>("stCueCalls")->text(), QString("none"));
    // Double-clicked, a cue is shown in the Show Tree.
    QCOMPARE(view.currentCueId(), m_cues[0]);
    QVERIFY(QTest::qWaitForWindowExposed(w));
    const QRect cell = w->table()->visualItemRect(w->table()->item(4, CrewCallsWindow::ColName));
    QTest::mouseClick(w->table()->viewport(), Qt::LeftButton, Qt::NoModifier, cell.center());
    QTest::mouseDClick(w->table()->viewport(), Qt::LeftButton, Qt::NoModifier, cell.center());
    QCOMPARE(view.currentCueId(), m_cues[2]);
    w->close();
}

/* Shots for review (QLC_SHOT_DIR): the window filled, one station's, empty,
   and at its smallest. */
void CrewCallsWindow_Test::picturesForReview()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    ShowTreeController *st = m_doc->showTree();
    CrewCalls *crew = m_doc->crewCalls();
    const quint32 spot = crew->addStation("Spot 1");
    QVERIFY(st->setCueCall(m_cues[0], spot, "Spot 1 on the MC, stage left", "Spot 1 go"));
    QVERIFY(st->setCueCall(m_cues[3], m_rail, "Main drape in", "Drape in"));
    CrewCallsWindow w(m_doc);
    w.show();
    w.table()->setCurrentCell(1, CrewCallsWindow::ColStandby);
    settle();
    QVERIFY(w.grab().save(QDir(dir).filePath("crew-calls.png")));
    w.setStation(m_rail);
    settle();
    QVERIFY(w.grab().save(QDir(dir).filePath("crew-calls-one-station.png")));
    w.setStation(0);
    w.resize(w.minimumSizeHint());
    settle();
    QVERIFY(w.grab().save(QDir(dir).filePath("crew-calls-small.png")));
    for (const CrewCalls::Station &s : crew->stations())
        crew->removeStation(s.id);
    w.resize(900, 520);
    settle();
    QVERIFY(w.grab().save(QDir(dir).filePath("crew-calls-no-stations.png")));
}

QTEST_MAIN(CrewCallsWindow_Test)
