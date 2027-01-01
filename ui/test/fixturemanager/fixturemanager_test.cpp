/*
  Q Light Controller Plus - Test Unit
  fixturemanager_test.cpp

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

#include <QSpinBox>
#include <QtTest>
#include <QToolButton>
#include "../common/fixtureeditor.h"
#include <QDir>
#include <QTreeWidgetItemIterator>
#include <QScrollBar>
#include <QHeaderView>
#include <QSettings>
#include <QMenu>
#include <QSignalSpy>
#include <QMenu>
#include <memory>
#include <QTimer>
#include <QMessageBox>
#include <QSplitter>
#include <QInputDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLineEdit>
#include <QMouseEvent>
#include <QMimeData>
#include <QDropEvent>
#include <functional>
#include <QTextBrowser>
#include <QAction>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "showembedding.h"

#include <QShortcut>
#include <QCheckBox>
#define KColumnName 0

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "fixturemanager.h"
#include "patchlock.h"
#include "powerdistribution.h"
#include "../common/shotdark.h"
#include "qlcchannel.h"
#include "qlcphysical.h"
#include "qlcfixturehead.h"
#include "fixturetreewidget.h"
#include "fixture.h"
#include "inputoutputmap.h"
#include "fixturegroup.h"
#include "fixturegroupeditor.h"
#include "createfixturegroup.h"
#include "patchinventorydialog.h"
#include "addfixture.h"
#include "creategroupsdialog.h"
#include "contextmenus.h"
#include "rigdelete.h"
#include "paletteops.h"
#include "showtreecontroller.h"
#include "rigmenus.h"
#include "showtreecontroller.h"
#include "outputrulekeeper.h"
#include "fixturegroupsource.h"
#include "monitorinventorypanel.h"
#include "outputrulesdialog.h"
#include "doc.h"
#include "showoperate.h"
#include "showsettingsdialog.h"
#undef private
#undef protected

#include "fixturemanager_test.h"
#include "showlevel.h"
#include "monitor.h"
#include "monitorproperties.h"
#include "mastertimer.h"
#include "universe.h"
#include "scene.h"
#include "functionparent.h"
#include <QDoubleSpinBox>

/* Schedules a zero-delay callback that runs `fill` against whatever modal
 * QDialog is open by then (via QApplication::activeModalWidget() -- called
 * BEFORE the action that opens the dialog, same as the QTimer::singleShot()
 * calls this replaces), then ALWAYS clicks its Ok button -- or closes it
 * outright if that button can't be found -- BEFORE checking whether `fill`
 * reported success.
 *
 * Why the close has to come first: a QVERIFY/QCOMPARE failure inside `fill`
 * itself returns out of `fill` early (reporting false), but if the close
 * were the LAST thing this function did, that early return would skip it
 * entirely -- and nothing else will ever close that dialog under offscreen
 * QTest, so its nested event loop blocks forever: a wrong widget lookup
 * would hang the whole test binary instead of just failing the one test
 * that made it. See qlcconsole's docs/dev/WORKFLOW-SUBTLETIES.md #7 (this shape was
 * hand-rigged at each call site here before being pulled out once). */
static void driveDialog(const std::function<bool(QWidget *)> &fill)
{
    QTimer::singleShot(0, [fill]() {
        QWidget *modal = modalOrFixtureEditor();
        const bool filled = (modal != nullptr) && fill(modal);
        QDialogButtonBox *btns = modal ? modal->findChild<QDialogButtonBox *>() : nullptr;
        QPushButton *btn = btns ? btns->button(QDialogButtonBox::Ok) : nullptr;
        if (btn != nullptr)
            btn->click();
        else if (modal != nullptr)
            modal->close();
        QVERIFY2(modal != nullptr && filled && btn != nullptr,
                 "the dialog's widgets were not where expected");
    });
}

void FixtureManager_Test::init()
{
    m_doc = new Doc(this);
}

void FixtureManager_Test::cleanup()
{
    delete m_doc;
}

/* Remap Fixtures renumbers every light: a cue's lights, a focus call and a
   hazard's spotter stayed on the old numbers. */
void FixtureManager_Test::remapIsRefusedOnAShowWithCues()
{
    // A show brought from QLC+, scenes only: it is what Remap is for.
    QVERIFY(FixtureManager::remapRefusal(m_doc).isEmpty());
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction(QStringLiteral("Show")), QStringLiteral("Main"));
    QVERIFY(FixtureManager::remapRefusal(m_doc).isEmpty());
    st->addCue(list, -1, QStringLiteral("Open"));
    FixtureManager mgr(nullptr, m_doc);
    QString said;
    QTimer::singleShot(0, [&said]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        said = box == nullptr ? QStringLiteral("no box") : box->objectName() + box->informativeText();
        if (QApplication::activeModalWidget() != nullptr)
            QApplication::activeModalWidget()->close();
    });
    mgr.slotRemap();
    QVERIFY2(said.startsWith(QStringLiteral("remapRefusal")), qPrintable(said));
    QVERIFY2(said.contains(QStringLiteral("Fixture ▸ Model & Mode in This Show…")), qPrintable(said));

    // No cue, but a hazard with a spotter: it would clear another light.
    Doc hazards(this);
    Fixture *jet = new Fixture(&hazards);
    jet->setName(QStringLiteral("CO2 jet"));
    jet->setChannels(1);
    QVERIFY(hazards.addFixture(jet));
    jet->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    OutputRuleKeeper *k = hazards.outputRuleKeeper();
    QCOMPARE(k->spottersOf(jet->id()), QList<quint32>{ OutputRuleKeeper::kBoardOperator });
    QVERIFY(FixtureManager::remapRefusal(&hazards).isEmpty());      // any hazard's own
    QVERIFY(k->setSpottersOf(jet->id(), {}));                       // never fires: nor after a remap
    QVERIFY(!FixtureManager::remapRefusal(&hazards).isEmpty());
    QVERIFY(k->setSpottersOf(jet->id(), { k->addSpotter(QStringLiteral("SL pyro")) }));
    QVERIFY(!FixtureManager::remapRefusal(&hazards).isEmpty());
}

/* "everytime I start the fixture groups are unsorted" (2026-12-23): the tab
   opens sorted by address, groups have none, so they came in the order they
   were made. */
void FixtureManager_Test::groupsAreByNameUnderTheAddressSort()
{
    QSettings().remove(QStringLiteral("listsort"));
    const QList<QPair<QString, QString> > made = {
        { "Wash", "" }, { "Apron", "" }, { "Movers", "" }, { "Zip", "Floor" }, { "Bars", "Floor" } };
    for (const auto &m : made)
    {
        FixtureGroup *grp = new FixtureGroup(m_doc);
        grp->setName(m.first);
        grp->setPath(m.second);
        QVERIFY(m_doc->addFixtureGroup(grp));
    }

    FixtureManager mgr(nullptr, m_doc);
    mgr.m_fixtures_tree->updateTree();
    QCOMPARE(mgr.m_fixtures_tree->header()->sortIndicatorSection(), 2);    // by address
    const QList<QTreeWidgetItem *> roots =
        mgr.m_fixtures_tree->findItems(QStringLiteral("Fixture Groups"), Qt::MatchExactly);
    QCOMPARE(roots.size(), 1);
    auto names = [](const QTreeWidgetItem *parent) {
        QStringList out;
        for (int i = 0; i < parent->childCount(); i++)
            out << parent->child(i)->text(0);
        return out;
    };
    QCOMPARE(names(roots.first()), QStringList({ "Apron", "Floor", "Movers", "Wash" }));
    QCOMPARE(names(roots.first()->child(1)), QStringList({ "Bars", "Zip" }));

    // The toolbar's Add Fixture to Group… list reads the same way.
    QStringList menu;
    foreach (QAction *a, mgr.m_groupMenu->actions())
        if (a->data().isValid() && !a->isSeparator() && a->data().toULongLong() != 0)
            menu << a->text();
    QCOMPARE(menu, QStringList({ "Apron", "Bars", "Movers", "Wash", "Zip" }));
}

void FixtureManager_Test::aClickedSortIsKeptForTheNextStart()
{
    QSettings().remove(QStringLiteral("listsort"));
    auto click = [](FixtureManager &mgr, int column) {
        QHeaderView *h = mgr.m_fixtures_tree->header();
        QTest::mouseClick(h->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(h->sectionViewportPosition(column) + h->sectionSize(column) / 2,
                                 h->height() / 2));
    };
    {
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(1200, 700);
        mgr.show();
        // A sort the program does is not the person's choice.
        mgr.m_fixtures_tree->sortByColumn(1, Qt::DescendingOrder);
        QVERIFY(!QSettings().contains(QStringLiteral("listsort/fixtures/column")));
        click(mgr, 0);
        QCOMPARE(mgr.m_fixtures_tree->header()->sortIndicatorSection(), 0);
    }
    Qt::SortOrder left;
    {
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(1200, 700);
        mgr.show();
        QHeaderView *h = mgr.m_fixtures_tree->header();
        QCOMPARE(h->sortIndicatorSection(), 0);
        const Qt::SortOrder was = h->sortIndicatorOrder();
        click(mgr, 0);                                        // the other way round
        left = h->sortIndicatorOrder();
        QVERIFY(left != was);
    }
    {
        FixtureManager mgr(nullptr, m_doc);
        QCOMPARE(mgr.m_fixtures_tree->header()->sortIndicatorSection(), 0);
        QCOMPARE(mgr.m_fixtures_tree->header()->sortIndicatorOrder(), left);
    }
    // A column the list does not have: the list's own sort.
    QSettings().setValue(QStringLiteral("listsort/fixtures/column"), 99);
    {
        FixtureManager mgr(nullptr, m_doc);
        QCOMPARE(mgr.m_fixtures_tree->header()->sortIndicatorSection(), 2);
    }
    QSettings().remove(QStringLiteral("listsort"));
    QVERIFY(!m_doc->isModified());                            // never the show's
}

void FixtureManager_Test::aRefusedCircuitDropSaysWhy()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Probe");
    fxi->setChannels(4);
    QVERIFY(m_doc->addFixture(fxi));
    PowerSource src;
    src.name = "Distro A";
    PowerCircuit cir;
    cir.name = "Circuit 1";
    src.circuits << cir;
    m_doc->powerDistribution()->sources() << src;

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    QLabel *note = mgr.findChild<QLabel *>("fixturesNote");
    QVERIFY(note != nullptr);
    QVERIFY(!note->isVisible());
    auto shots = [&](QWidget *w, const char *prefix) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
        {
            w->resize(sz);
            QTest::qWait(50);
            w->grab().save(QString("%1/%2-%3x%4.png").arg(dir, prefix).arg(sz.width()).arg(sz.height()));
        }
    };
    shots(&mgr, "fixtures-circuit-before");

    // A circuit that is gone: nothing moves, and it says why.
    mgr.slotFixturesDroppedOnCircuit({ fxi->id() }, 5, 0);
    QTRY_VERIFY2(note->isVisible() && note->text().contains("circuit is gone"), qPrintable(note->text()));
    shots(&mgr, "fixtures-circuit-after");
    int s = -1, c = -1;
    m_doc->powerDistribution()->circuitOf(fxi->id(), s, c);
    QCOMPARE(s, -1);

    // A drop that works says nothing.
    note->setVisible(false);
    mgr.slotFixturesDroppedOnCircuit({ fxi->id() }, 0, 0);
    QTRY_VERIFY(m_doc->powerDistribution()->sources().at(0).circuits.at(0).fixtures.contains(fxi->id()));
    QVERIFY(!note->isVisible());
}

void FixtureManager_Test::theDeleteKeyDeletesTheSelectionAskingFirst()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Probe");
    fxi->setChannels(4);
    QVERIFY(m_doc->addFixture(fxi));
    const quint32 fid = fxi->id();

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    // A key's shortcut fires in the active window only.
    mgr.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&mgr));
    QTreeWidgetItem *row = nullptr;
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, PROP_ID).isValid()
            && (*it)->data(KColumnName, PROP_ID).toString().toUInt() == fid)
            row = *it;
    QVERIFY(row != nullptr);
    mgr.m_fixtures_tree->setCurrentItem(row);
    row->setSelected(true);
    mgr.m_fixtures_tree->setFocus();
    QApplication::processEvents();
    QVERIFY2(mgr.m_removeAction->isEnabled(), "a selected fixture leaves Delete… greyed");

    // Answer the question when it shows: Cancel first, then Delete.
    QString text;
    auto answer = [&text](bool yes, bool *asked) {
        QTimer *poll = new QTimer;
        poll->setInterval(10);
        QObject::connect(poll, &QTimer::timeout, [poll, yes, asked, &text]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
            QAbstractButton *b = box == nullptr ? nullptr
                                 : yes ? box->findChild<QPushButton *>("rigDeleteYes")
                                       : box->button(QMessageBox::Cancel);
            if (b == nullptr)
                return;
            *asked = true;
            text = box->text();
            // Return must never be the way a light goes.
            QCOMPARE(box->defaultButton(), box->button(QMessageBox::Cancel));
            poll->stop();
            poll->deleteLater();
            b->click();
        });
        poll->start();
        QTimer::singleShot(5000, poll, [poll]() {
            poll->stop();
            poll->deleteLater();
            // Another question than ours: closed, so the test fails, not waits.
            if (QDialog *other = qobject_cast<QDialog *>(modalOrFixtureEditor()))
                other->reject();
        });
    };
    bool asked = false;
    answer(false, &asked);
    QTest::keyClick(mgr.m_fixtures_tree, Qt::Key_Backspace);
    QTRY_VERIFY2(asked, "⌫ on the list asked nothing");
    QCOMPARE(text, QString("Delete the fixture “Probe” from the show?"));
    QVERIFY2(m_doc->fixture(fid) != nullptr, "Cancel deleted it anyway");

    asked = false;
    answer(true, &asked);
    mgr.activateWindow();
    mgr.m_fixtures_tree->setFocus();
    QTRY_VERIFY(mgr.m_fixtures_tree->hasFocus());
    QTest::keyClick(mgr.m_fixtures_tree, Qt::Key_Delete);
    QTRY_VERIFY(asked);
    QTRY_VERIFY2(m_doc->fixture(fid) == nullptr, "Delete on the list, answered Delete, kept the fixture");
}

void FixtureManager_Test::deletingAFixtureRemovesItsRowUnderItsUniverse()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());

    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Probe");
    fxi->setChannels(4);
    QVERIFY(m_doc->addFixture(fxi));
    const quint32 fid = fxi->id();

    FixtureManager mgr(nullptr, m_doc);

    // The row must exist right after construction, nested under its
    // universe folder (Universes -> Universe N -> fixture) -- the shape
    // FixtureManager's tree always uses (ShowGroups is unconditional).
    auto findRow = [&]() -> QTreeWidgetItem * {
        QTreeWidgetItemIterator it(mgr.m_fixtures_tree);
        while (*it != nullptr)
        {
            if ((*it)->data(KColumnName, PROP_ID).isValid()
                && (*it)->data(KColumnName, PROP_ID).toString().toUInt() == fid)
                return *it;
            ++it;
        }
        return nullptr;
    };

    QVERIFY2(findRow() != nullptr, "the fixture never appeared in the tree");

    // What a real delete does: Doc::deleteFixture() emits fixtureRemoved(),
    // which FixtureManager is connected to (slotFixtureRemoved()). This
    // used to only look one level below each top-level item, which finds a
    // fixture living directly under a group folder but never one nested a
    // level further down under a universe folder.
    QVERIFY(m_doc->deleteFixture(fid));

    QVERIFY2(findRow() == nullptr,
             "the fixture's row is still in the tree after Doc::deleteFixture() "
             "-- the delete looked like it silently did nothing");
}

/* "When I click on a fixture group it's not displaying the layout of the group
   .. just jumping around in the tree." */
void FixtureManager_Test::selectingAGroupOpensItsLayoutEditor()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());

    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Member");
    fxi->setChannels(4);
    QVERIFY(m_doc->addFixture(fxi));

    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Block A");
    grp->setSize(QSize(4, 2));
    m_doc->addFixtureGroup(grp);
    grp->assignFixture(fxi->id());
    const quint32 gid = grp->id();

    FixtureManager mgr(nullptr, m_doc);

    // Find the group's row the way the manager tags it.
    QTreeWidgetItem *row = nullptr;
    QTreeWidgetItemIterator it(mgr.m_fixtures_tree);
    while (*it != nullptr)
    {
        const QVariant g = (*it)->data(KColumnName, PROP_GROUP);
        if (g.isValid() && g.toUInt() == gid) { row = *it; break; }
        ++it;
    }
    QVERIFY2(row != nullptr, "the group never got a row carrying its id");

    // Select it exactly as a click does, then let the manager react.
    /* Select it exactly as a click does. NOTE: nothing may hold `row` across
       this -- selecting a group rebuilds the tree, so the pointer dies. That
       is the bug itself: before the rebuild was deferred, this crashed. */
    mgr.m_fixtures_tree->clearSelection();
    row->setSelected(true);
    row = nullptr;

    // Let the deferred rebuild run, the way the event loop does in the app.
    QCoreApplication::processEvents();

    QVERIFY2(mgr.m_groupEditor != nullptr,
             "selecting a fixture group did not open its layout editor");

    /* And it must SURVIVE the deferred tree rebuild. fixtureGroupSelected()
       calls setShowHeads(true), whose updateTree() is deferred to the next turn
       of the event loop (rebuilding mid-click deletes the row Qt is still
       handling). Nothing in this test ran that timer before, so the window
       after it fires was never covered -- which is where the app lives. */
    QCoreApplication::processEvents();
    QVERIFY2(mgr.m_groupEditor != nullptr,
             "the group's layout editor vanished once the deferred tree rebuild ran");

    /* Created is not the same as VISIBLE. fixtureGroupSelected() restores a
       splitter state captured BEFORE the editor existed, so the pane can come
       back with zero width -- the editor is there and you cannot see it, which
       reads exactly like clicking the group doing nothing. */
    /* Measured on the SPLITTER's allotment, not the editor's width(): a widget
       only has a width once something has laid it out, which depends on the
       platform and the window manager -- it held locally and was 0 under the
       gate on all four configurations. The splitter's sizes are what the guard
       actually controls, and they are deterministic. */
    mgr.resize(1100, 700);
    mgr.m_splitter->setSizes(QList<int>() << 700 << 400);
    QCoreApplication::processEvents();
    QVERIFY2(mgr.m_splitter->sizes().value(1) > 20,
             qPrintable(QString("the layout editor's pane is %1 px wide -- invisible")
                        .arg(mgr.m_splitter->sizes().value(1))));

    /* And it must survive the pane having been COLLAPSED beforehand -- by a
       drag, or by a splitter state persisted from an earlier session. That is
       the state a fresh test never reproduces on its own, and the one where
       "clicking the group does nothing" comes from. */
    QList<int> collapsed = mgr.m_splitter->sizes();
    QVERIFY(collapsed.size() >= 2);
    collapsed[0] = collapsed.at(0) + collapsed.at(1);
    collapsed[1] = 0;
    mgr.m_splitter->setSizes(collapsed);
    QCoreApplication::processEvents();

    mgr.m_fixtures_tree->clearSelection();
    mgr.slotSelectionChanged();          // away from the group

    // Re-find the row: the rebuild replaced it, and the old pointer is dead.
    QTreeWidgetItem *again = nullptr;
    QTreeWidgetItemIterator it2(mgr.m_fixtures_tree);
    while (*it2 != nullptr)
    {
        const QVariant g = (*it2)->data(KColumnName, PROP_GROUP);
        if (g.isValid() && g.toUInt() == gid) { again = *it2; break; }
        ++it2;
    }
    QVERIFY(again != nullptr);
    again->setSelected(true);
    mgr.slotSelectionChanged();          // and back to it
    QCoreApplication::processEvents();

    QVERIFY(mgr.m_groupEditor != nullptr);
    QVERIFY2(mgr.m_splitter->sizes().value(1) > 20,
             qPrintable(QString("with the pane collapsed the editor came back in a "
                                "%1 px pane -- indistinguishable from doing nothing")
                        .arg(mgr.m_splitter->sizes().value(1))));

    // ...and the selection is still on the group afterwards, rather than the
    // tree having rebuilt underneath the click and moved it somewhere else.
    const QList<QTreeWidgetItem *> after = mgr.m_fixtures_tree->selectedItems();
    QCOMPARE(after.count(), 1);
    const QVariant still = after.first()->data(KColumnName, PROP_GROUP);
    QVERIFY2(still.isValid() && still.toUInt() == gid,
             "the selection moved off the group after clicking it");
}

/* Chains the fixture-group workflow: create two groups through the real,
 * shared "New Fixture Group" dialog, open one's real layout editor by
 * selecting it in the tree, click a real cell to anchor the next paste,
 * paste the other group in as a block through the real "Add group as
 * block..." handler and its own picker dialog, then move that block as a
 * unit and check every head lands exactly where the geometry says.
 *
 * Two scope choices, both disclosed in docs/dev/WORKFLOW-SUBTLETIES.md: creating a
 * group here uses the shared CreateFixtureGroup::createFromFixtures()
 * factory rather than simulating a right-click "New Group..." on the
 * tree's folder row (menu.exec() plus the QAction dispatch it would need
 * is a lot of additional simulated-UI surface for the same real dialog
 * underneath); and "move as a unit" calls FixtureGroupEditor::
 * moveSubGroup() directly -- the exact function the right-click "Move
 * sub-group" context-menu action reaches -- rather than synthesizing the
 * internal QDrag/QDropEvent cycle a mouse drag actually goes through,
 * which risks needing a real OS-level drag session under offscreen QTest.
 */
void FixtureManager_Test::populatingAndMovingAFixtureGroupBlockThroughRealUi()
{
    // 1. Fixtures for two groups -- left unplaced so
    //    CreateFixtureGroup::suggestGrid()'s "near-square of the head
    //    count" fallback gives an exact, predictable grid: 1 fixture -> 1x1,
    //    2 fixtures -> 2x1.
    Fixture *targetFx = new Fixture(m_doc);
    targetFx->setName("Target Member"); targetFx->setChannels(1);
    QVERIFY(m_doc->addFixture(targetFx));

    Fixture *blockFxA = new Fixture(m_doc);
    blockFxA->setName("Block Member A"); blockFxA->setChannels(1);
    blockFxA->setAddress(16);
    QVERIFY(m_doc->addFixture(blockFxA));
    Fixture *blockFxB = new Fixture(m_doc);
    blockFxB->setName("Block Member B"); blockFxB->setChannels(1);
    blockFxB->setAddress(32);
    QVERIFY(m_doc->addFixture(blockFxB));

    // 2. Create the TARGET group -- the real "New Fixture Group" dialog,
    //    the same shared factory the Fixture Manager, the Programming tab
    //    and the Studio all use to create a group from a selection.
    driveDialog([](QWidget *modal) {
        CreateFixtureGroup *cfg = qobject_cast<CreateFixtureGroup *>(modal);
        if (cfg == nullptr)
            return false;
        cfg->m_nameEdit->setText("Workflow Target Group");
        return true;
    });
    FixtureGroup *targetGrp = CreateFixtureGroup::createFromFixtures(
        m_doc, QList<quint32>() << targetFx->id(), nullptr);
    QVERIFY2(targetGrp != nullptr, "createFromFixtures() returned no group");
    QCOMPARE(targetGrp->name(), QString("Workflow Target Group"));
    QCOMPARE(targetGrp->size(), QSize(1, 1));
    QCOMPARE(targetGrp->headsMap().value(QLCPoint(0, 0)).fxi, targetFx->id());
    // Grow it past its one occupied cell -- a real user would do this with
    // the editor's own width/height spin boxes; this is the same kind of
    // direct-API simplification selectingAGroupOpensItsLayoutEditor() above
    // already uses for its own group's size, done here so the paste in
    // step 6 has an uncontested empty cell to land on rather than fighting
    // over (0,0) with the fixture already there.
    targetGrp->setSize(QSize(3, 2));

    // 3. Create the SOURCE (block) group the same real way.
    driveDialog([](QWidget *modal) {
        CreateFixtureGroup *cfg = qobject_cast<CreateFixtureGroup *>(modal);
        if (cfg == nullptr)
            return false;
        cfg->m_nameEdit->setText("Workflow Block Group");
        return true;
    });
    FixtureGroup *blockGrp = CreateFixtureGroup::createFromFixtures(
        m_doc, QList<quint32>() << blockFxA->id() << blockFxB->id(), nullptr);
    QVERIFY2(blockGrp != nullptr, "createFromFixtures() returned no group");
    QCOMPARE(blockGrp->size(), QSize(2, 1));
    QCOMPARE(blockGrp->headsMap().value(QLCPoint(0, 0)).fxi, blockFxA->id());
    QCOMPARE(blockGrp->headsMap().value(QLCPoint(1, 0)).fxi, blockFxB->id());

    // 4. Open the target group's real layout editor by selecting it in the
    //    tree -- the exact path selectingAGroupOpensItsLayoutEditor() above
    //    already proves opens FixtureManager::m_groupEditor.
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1100, 700);
    mgr.m_splitter->setSizes(QList<int>() << 700 << 400);

    QTreeWidgetItem *targetRow = nullptr;
    {
        // Scoped so the iterator is destroyed (and unregistered from the
        // tree model) the moment the lookup is done, rather than sitting
        // idle-but-still-registered through the group-changed rebuild
        // later in this test -- see
        // pastingABlockOntoAnOccupiedCellOverwritesTheOccupant()'s own
        // fuller comment on why a lingering QTreeWidgetItemIterator (not
        // just a lingering raw QTreeWidgetItem* like targetRow itself)
        // is a real hazard here, not a theoretical one.
        QTreeWidgetItemIterator it(mgr.m_fixtures_tree);
        while (*it != nullptr)
        {
            const QVariant g = (*it)->data(KColumnName, PROP_GROUP);
            if (g.isValid() && g.toUInt() == targetGrp->id()) { targetRow = *it; break; }
            ++it;
        }
    }
    QVERIFY2(targetRow != nullptr, "the target group never got a row carrying its id");
    mgr.m_fixtures_tree->clearSelection();
    targetRow->setSelected(true);
    targetRow = nullptr;   // dies on the deferred rebuild -- see the test above
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    QVERIFY2(mgr.m_groupEditor != nullptr,
             "selecting the target group did not open its layout editor");

    FixtureGroupEditor *editor = mgr.m_groupEditor;
    QCoreApplication::processEvents();   // let the splitter/table settle to real geometry

    // 5. Click a real cell -- a plain press+release (never crossing the
    //    drag-distance threshold, so this can never arm startCellDrag())
    //    through the SAME eventFilter() a real click on the grid goes
    //    through, to set where the next paste anchors.
    QVERIFY2(editor->m_table != nullptr, "the layout editor has no table");
    // Column 1, not 0: column 0 already holds the target group's own
    // fixture (from creation, above) -- clicking there would still set the
    // anchor correctly, but the block would then have to paste ON TOP of
    // an already-occupied cell, which is its own separate (and untested
    // here) question. Anchoring on an empty cell keeps this test about the
    // paste-and-move mechanics, not the collision rule.
    const QPoint cellPx(editor->m_table->columnViewportPosition(1) + editor->m_table->columnWidth(1) / 2,
                        editor->m_table->rowViewportPosition(0) + editor->m_table->rowHeight(0) / 2);
    QMouseEvent press(QEvent::MouseButtonPress, cellPx, cellPx,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    editor->eventFilter(editor->m_table->viewport(), &press);
    QMouseEvent release(QEvent::MouseButtonRelease, cellPx, cellPx,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    editor->eventFilter(editor->m_table->viewport(), &release);
    QCOMPARE(editor->m_column, 1);
    QCOMPARE(editor->m_row, 0);

    // 6. Paste the block group in -- FixtureGroupEditor::slotAddGroupBlock(),
    //    the exact handler the real "Add group as block..." button calls,
    //    driving the real QInputDialog it opens to pick which group.
    driveDialog([](QWidget *modal) {
        QComboBox *combo = modal->findChild<QComboBox *>();
        if (combo == nullptr)
            return false;
        combo->setCurrentText("Workflow Block Group");
        return true;
    });
    editor->slotAddGroupBlock();

    // Anchored at (1,0): block A/B keep their own relative layout (A at the
    // block's own origin, B one cell along), tagged with the source group's
    // id, and the target group's own original member at (0,0) is untouched.
    const QMap<QLCPoint, GroupHead> afterPaste = targetGrp->headsMap();
    QCOMPARE(afterPaste.value(QLCPoint(0, 0)).fxi, targetFx->id());
    QCOMPARE(afterPaste.value(QLCPoint(1, 0)).fxi, blockFxA->id());
    QCOMPARE(afterPaste.value(QLCPoint(2, 0)).fxi, blockFxB->id());
    QCOMPARE(targetGrp->headSubGroup(QLCPoint(1, 0)), FixtureGroup::subGroupTagFor(blockGrp->id()));
    QCOMPARE(targetGrp->headSubGroup(QLCPoint(2, 0)), FixtureGroup::subGroupTagFor(blockGrp->id()));

    // 7. Move the block as a unit, by its right-click's Move Block ▸ Down.
    {
        QMenu menu;
        editor->fillCellMenu(&menu, QLCPoint(1, 0));
        QMenu *block = menu.findChild<QMenu *>("headLayoutMoveBlock");
        QVERIFY(block != nullptr);
        QCOMPARE(block->actions().at(1)->text(), QString("Down"));
        block->actions().at(1)->trigger();
    }

    const QMap<QLCPoint, GroupHead> afterMove = targetGrp->headsMap();
    QVERIFY2(afterMove.value(QLCPoint(1, 1)).fxi == blockFxA->id(),
             "moving the block by (0,1) did not carry member A to (1,1)");
    QVERIFY2(afterMove.value(QLCPoint(2, 1)).fxi == blockFxB->id(),
             "moving the block by (0,1) did not carry member B to (2,1)");
    QVERIFY2(afterMove.contains(QLCPoint(1, 0)) == false,
             "the block's old (1,0) cell is still occupied after moving away from it");
    QVERIFY2(afterMove.contains(QLCPoint(2, 0)) == false,
             "the block's old (2,0) cell is still occupied after moving away from it");
    QCOMPARE(afterMove.value(QLCPoint(0, 0)).fxi, targetFx->id());   // untouched by the move
    QCOMPARE(targetGrp->headSubGroup(QLCPoint(1, 1)), FixtureGroup::subGroupTagFor(blockGrp->id()));
    QCOMPARE(targetGrp->headSubGroup(QLCPoint(2, 1)), FixtureGroup::subGroupTagFor(blockGrp->id()));
}

void FixtureManager_Test::pastingABlockOntoAnOccupiedCellOverwritesTheOccupant()
{
    // 1. An occupant fixture for the paste's destination cell, a member the
    //    paste must leave untouched, and the source block's two fixtures.
    Fixture *targetFx = new Fixture(m_doc);
    targetFx->setName("Target Member"); targetFx->setChannels(1);
    QVERIFY(m_doc->addFixture(targetFx));

    Fixture *occupantFx = new Fixture(m_doc);
    occupantFx->setName("Occupant"); occupantFx->setChannels(1);
    occupantFx->setAddress(8);
    QVERIFY(m_doc->addFixture(occupantFx));

    Fixture *blockFxA = new Fixture(m_doc);
    blockFxA->setName("Block Member A"); blockFxA->setChannels(1);
    blockFxA->setAddress(16);
    QVERIFY(m_doc->addFixture(blockFxA));
    Fixture *blockFxB = new Fixture(m_doc);
    blockFxB->setName("Block Member B"); blockFxB->setChannels(1);
    blockFxB->setAddress(32);
    QVERIFY(m_doc->addFixture(blockFxB));

    // 2. Target group via the real "New Fixture Group" dialog, same as
    //    the sibling workflow test.
    driveDialog([](QWidget *modal) {
        CreateFixtureGroup *cfg = qobject_cast<CreateFixtureGroup *>(modal);
        if (cfg == nullptr)
            return false;
        cfg->m_nameEdit->setText("Collision Target Group");
        return true;
    });
    FixtureGroup *targetGrp = CreateFixtureGroup::createFromFixtures(
        m_doc, QList<quint32>() << targetFx->id(), nullptr);
    QVERIFY2(targetGrp != nullptr, "createFromFixtures() returned no group");
    targetGrp->setSize(QSize(3, 2));

    // Plant an occupant at (1,0) -- the cell the paste below will land on --
    // directly via the model, the same kind of direct-API simplification
    // the setSize() call above already uses for setup that isn't the part
    // under test.
    QVERIFY2(targetGrp->assignHead(QLCPoint(1, 0), GroupHead(occupantFx->id(), 0)),
             "could not plant the occupant fixture ahead of the paste");
    QCOMPARE(targetGrp->headsMap().value(QLCPoint(1, 0)).fxi, occupantFx->id());

    // 3. Source (block) group, same as the sibling workflow test.
    driveDialog([](QWidget *modal) {
        CreateFixtureGroup *cfg = qobject_cast<CreateFixtureGroup *>(modal);
        if (cfg == nullptr)
            return false;
        cfg->m_nameEdit->setText("Collision Block Group");
        return true;
    });
    FixtureGroup *blockGrp = CreateFixtureGroup::createFromFixtures(
        m_doc, QList<quint32>() << blockFxA->id() << blockFxB->id(), nullptr);
    QVERIFY2(blockGrp != nullptr, "createFromFixtures() returned no group");
    QCOMPARE(blockGrp->headsMap().value(QLCPoint(0, 0)).fxi, blockFxA->id());
    QCOMPARE(blockGrp->headsMap().value(QLCPoint(1, 0)).fxi, blockFxB->id());

    // 4. Open the target group's real layout editor by selecting it, same
    //    path selectingAGroupOpensItsLayoutEditor() proves opens it.
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1100, 700);
    mgr.m_splitter->setSizes(QList<int>() << 700 << 400);

    QTreeWidgetItem *targetRow = nullptr;
    {
        // Scoped: a QTreeWidgetItemIterator registers itself with the tree
        // model for the whole of its lifetime, not just while it's actively
        // stepping -- an idle one left alive past this point stays
        // registered through the group-changed tree rebuild below (this
        // test's whole point: pasting onto the occupant's cell removes an
        // existing tree item, not just adds new ones). An unscoped version
        // of exactly this loop segfaulted inside Qt's own
        // QTreeWidgetItemIteratorPrivate::ensureValidIterator() -- but only
        // under a Release build (undefined behaviour Debug happened not to
        // manifest; see check-all.sh's own comment on exactly this class of
        // Release-only bug, and CLAUDE.md's note on why the Release leg
        // isn't redundant). Block-scoping it so it's destroyed the moment
        // the lookup is done avoids the whole class of hazard -- the same
        // rule targetRow's own "dies on the deferred rebuild" comment below
        // already applies to a raw pointer into the tree, just for the
        // iterator instead.
        QTreeWidgetItemIterator it(mgr.m_fixtures_tree);
        while (*it != nullptr)
        {
            const QVariant g = (*it)->data(KColumnName, PROP_GROUP);
            if (g.isValid() && g.toUInt() == targetGrp->id()) { targetRow = *it; break; }
            ++it;
        }
    }
    QVERIFY2(targetRow != nullptr, "the target group never got a row carrying its id");
    mgr.m_fixtures_tree->clearSelection();
    targetRow->setSelected(true);
    targetRow = nullptr;   // dies on the deferred rebuild -- see the test above
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    QVERIFY2(mgr.m_groupEditor != nullptr,
             "selecting the target group did not open its layout editor");

    FixtureGroupEditor *editor = mgr.m_groupEditor;
    QCoreApplication::processEvents();   // let the splitter/table settle to real geometry

    // 5. Click the OCCUPIED cell (1,0) -- unlike the sibling workflow test,
    //    which deliberately anchors on an empty cell to sidestep exactly
    //    this question, this test anchors ON the occupant on purpose.
    QVERIFY2(editor->m_table != nullptr, "the layout editor has no table");
    const QPoint cellPx(editor->m_table->columnViewportPosition(1) + editor->m_table->columnWidth(1) / 2,
                        editor->m_table->rowViewportPosition(0) + editor->m_table->rowHeight(0) / 2);
    QMouseEvent press(QEvent::MouseButtonPress, cellPx, cellPx,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    editor->eventFilter(editor->m_table->viewport(), &press);
    QMouseEvent release(QEvent::MouseButtonRelease, cellPx, cellPx,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    editor->eventFilter(editor->m_table->viewport(), &release);
    QCOMPARE(editor->m_column, 1);
    QCOMPARE(editor->m_row, 0);

    // 6. Paste the block in, anchored right on top of the occupant --
    //    FixtureGroupEditor::slotAddGroupBlock(), the exact handler the
    //    real "Add group as block..." button calls.
    driveDialog([](QWidget *modal) {
        QComboBox *combo = modal->findChild<QComboBox *>();
        if (combo == nullptr)
            return false;
        combo->setCurrentText("Collision Block Group");
        return true;
    });
    editor->slotAddGroupBlock();

    // slotAddGroupBlock()'s paste loop only skips a source head that's
    // ALREADY a member of the target group somewhere
    // (`existing.contains(gh)`) -- it never checks whether the DESTINATION
    // cell is already occupied by something else. FixtureGroup::assignHead()
    // then writes `m_heads[pt] = head` unconditionally for an explicit
    // point, a plain QMap assignment that silently overwrites whatever was
    // there. So: pasting a block onto an occupied cell overwrites the
    // occupant with no warning and no refusal (docs/dev/WORKFLOW-SUBTLETIES.md #13).
    // If a future change makes assignHead() refuse or relocate on collision
    // instead, this test -- and that entry -- should be updated to match.
    const QMap<QLCPoint, GroupHead> afterPaste = targetGrp->headsMap();
    QVERIFY2(afterPaste.value(QLCPoint(1, 0)).fxi == blockFxA->id(),
             "the paste did not land block member A on the (occupied) anchor cell");
    QCOMPARE(targetGrp->headSubGroup(QLCPoint(1, 0)), FixtureGroup::subGroupTagFor(blockGrp->id()));
    QCOMPARE(afterPaste.value(QLCPoint(2, 0)).fxi, blockFxB->id());
    QCOMPARE(afterPaste.value(QLCPoint(0, 0)).fxi, targetFx->id());   // untouched

    bool occupantStillPresent = false;
    foreach (const GroupHead &gh, targetGrp->headsMap())
        if (gh.fxi == occupantFx->id())
            occupantStillPresent = true;
    QVERIFY2(occupantStillPresent == false,
             "the occupant that was at the paste's anchor cell survived the "
             "paste somewhere else in the group -- assignHead() should have "
             "overwritten it in place with no trace left behind");
}

void FixtureManager_Test::draggingASubGroupBlockMovesItThroughTheRealDropPath()
{
    // 1. Fixtures + target/source groups, paste the block in -- identical
    //    setup to populatingAndMovingAFixtureGroupBlockThroughRealUi()'s own
    //    steps 1-6 (see that test for the reasoning behind each one); what's
    //    under test here is what happens AFTER the paste: moving the pasted
    //    block by dragging it, through the real internal QDrag/QDropEvent
    //    code path, instead of that test's own moveSubGroup() call.
    Fixture *targetFx = new Fixture(m_doc);
    targetFx->setName("Target Member"); targetFx->setChannels(1);
    QVERIFY(m_doc->addFixture(targetFx));

    Fixture *blockFxA = new Fixture(m_doc);
    blockFxA->setName("Block Member A"); blockFxA->setChannels(1);
    blockFxA->setAddress(16);
    QVERIFY(m_doc->addFixture(blockFxA));
    Fixture *blockFxB = new Fixture(m_doc);
    blockFxB->setName("Block Member B"); blockFxB->setChannels(1);
    blockFxB->setAddress(32);
    QVERIFY(m_doc->addFixture(blockFxB));

    driveDialog([](QWidget *modal) {
        CreateFixtureGroup *cfg = qobject_cast<CreateFixtureGroup *>(modal);
        if (cfg == nullptr)
            return false;
        cfg->m_nameEdit->setText("Drag Target Group");
        return true;
    });
    FixtureGroup *targetGrp = CreateFixtureGroup::createFromFixtures(
        m_doc, QList<quint32>() << targetFx->id(), nullptr);
    QVERIFY2(targetGrp != nullptr, "createFromFixtures() returned no group");
    targetGrp->setSize(QSize(3, 2));

    driveDialog([](QWidget *modal) {
        CreateFixtureGroup *cfg = qobject_cast<CreateFixtureGroup *>(modal);
        if (cfg == nullptr)
            return false;
        cfg->m_nameEdit->setText("Drag Block Group");
        return true;
    });
    FixtureGroup *blockGrp = CreateFixtureGroup::createFromFixtures(
        m_doc, QList<quint32>() << blockFxA->id() << blockFxB->id(), nullptr);
    QVERIFY2(blockGrp != nullptr, "createFromFixtures() returned no group");

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1100, 700);
    mgr.m_splitter->setSizes(QList<int>() << 700 << 400);

    QTreeWidgetItem *targetRow = nullptr;
    {
        // Scoped so the iterator is destroyed (and unregistered from the
        // tree model) the moment the lookup is done, rather than sitting
        // idle-but-still-registered through the group-changed rebuild
        // later in this test -- see
        // pastingABlockOntoAnOccupiedCellOverwritesTheOccupant()'s own
        // fuller comment on why a lingering QTreeWidgetItemIterator (not
        // just a lingering raw QTreeWidgetItem* like targetRow itself)
        // is a real hazard here, not a theoretical one.
        QTreeWidgetItemIterator it(mgr.m_fixtures_tree);
        while (*it != nullptr)
        {
            const QVariant g = (*it)->data(KColumnName, PROP_GROUP);
            if (g.isValid() && g.toUInt() == targetGrp->id()) { targetRow = *it; break; }
            ++it;
        }
    }
    QVERIFY2(targetRow != nullptr, "the target group never got a row carrying its id");
    mgr.m_fixtures_tree->clearSelection();
    targetRow->setSelected(true);
    targetRow = nullptr;
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    QVERIFY2(mgr.m_groupEditor != nullptr,
             "selecting the target group did not open its layout editor");

    FixtureGroupEditor *editor = mgr.m_groupEditor;
    QCoreApplication::processEvents();

    QVERIFY2(editor->m_table != nullptr, "the layout editor has no table");
    const QPoint anchorCellPx(editor->m_table->columnViewportPosition(1) + editor->m_table->columnWidth(1) / 2,
                              editor->m_table->rowViewportPosition(0) + editor->m_table->rowHeight(0) / 2);
    QMouseEvent press(QEvent::MouseButtonPress, anchorCellPx, anchorCellPx,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    editor->eventFilter(editor->m_table->viewport(), &press);
    QMouseEvent release(QEvent::MouseButtonRelease, anchorCellPx, anchorCellPx,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    editor->eventFilter(editor->m_table->viewport(), &release);

    driveDialog([](QWidget *modal) {
        QComboBox *combo = modal->findChild<QComboBox *>();
        if (combo == nullptr)
            return false;
        combo->setCurrentText("Drag Block Group");
        return true;
    });
    editor->slotAddGroupBlock();

    QCOMPARE(targetGrp->headsMap().value(QLCPoint(1, 0)).fxi, blockFxA->id());
    QCOMPARE(targetGrp->headsMap().value(QLCPoint(2, 0)).fxi, blockFxB->id());

    // 2. Reproduce what a real press-and-drag-past-threshold on the block
    //    would have captured in startCellDrag() (m_dragCells: the occupied
    //    selected cells; m_dragAnchor: the cell the drag started on) --
    //    setting them directly here, rather than actually crossing the drag
    //    threshold and calling QDrag::exec(), is the whole point: it lets
    //    the REST of the path -- the real eventFilter() Drop branch below --
    //    run unfaked.
    editor->m_dragCells = QList<QLCPoint>() << QLCPoint(1, 0) << QLCPoint(2, 0);
    editor->m_dragAnchor = QLCPoint(1, 0);

    // The mime type is FixtureGroupEditor's own private CELLS_DRAG_MIME
    // constant (not exposed in the header); startCellDrag() sets no payload
    // bytes on it either -- the Drop handler below reads move geometry from
    // the drop position and m_dragCells/m_dragAnchor, never from the
    // QMimeData's own bytes, so an empty payload under the right format
    // string is exactly what a real internal drag would carry too.
    static const char *kCellsDragMime = "application/x-qlc-groupcells";

    // 3. Drop somewhere that COLLIDES with the target's own untouched member
    //    at (0,0): moving the block by (-1,0) would land member A exactly on
    //    top of it. canMoveHeads()'s guard must refuse this, and nothing
    //    should move -- proving the guard is actually wired into this path,
    //    not just moveHeads()'s direct callers.
    {
        const QPoint dropPx(editor->m_table->columnViewportPosition(0) + editor->m_table->columnWidth(0) / 2,
                            editor->m_table->rowViewportPosition(0) + editor->m_table->rowHeight(0) / 2);
        QMimeData mime;
        mime.setData(kCellsDragMime, QByteArray());
        QDropEvent drop(QPointF(dropPx), Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QVERIFY2(editor->eventFilter(editor->m_table->viewport(), &drop),
                 "the Drop branch did not claim a CELLS_DRAG_MIME drop");
        QTest::qWait(30);   // moveHeads() runs off a deferred QTimer::singleShot(0, ...)

        QCOMPARE(targetGrp->headsMap().value(QLCPoint(1, 0)).fxi, blockFxA->id());
        QCOMPARE(targetGrp->headsMap().value(QLCPoint(2, 0)).fxi, blockFxB->id());
        QCOMPARE(targetGrp->headsMap().value(QLCPoint(0, 0)).fxi, targetFx->id());
    }

    // 4. Drop somewhere that fits: one row down, (0,+1). This is the actual
    //    proof the path works end to end, not just that it refuses.
    {
        const QPoint dropPx(editor->m_table->columnViewportPosition(1) + editor->m_table->columnWidth(1) / 2,
                            editor->m_table->rowViewportPosition(1) + editor->m_table->rowHeight(1) / 2);
        QMimeData mime;
        mime.setData(kCellsDragMime, QByteArray());
        QDropEvent drop(QPointF(dropPx), Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QVERIFY2(editor->eventFilter(editor->m_table->viewport(), &drop),
                 "the Drop branch did not claim a CELLS_DRAG_MIME drop");
        QTest::qWait(30);

        const QMap<QLCPoint, GroupHead> afterDrag = targetGrp->headsMap();
        QVERIFY2(afterDrag.value(QLCPoint(1, 1)).fxi == blockFxA->id(),
                 "dragging the block by (0,+1) did not carry member A to (1,1)");
        QVERIFY2(afterDrag.value(QLCPoint(2, 1)).fxi == blockFxB->id(),
                 "dragging the block by (0,+1) did not carry member B to (2,1)");
        QVERIFY2(afterDrag.contains(QLCPoint(1, 0)) == false,
                 "the block's old (1,0) cell is still occupied after dragging away from it");
        QVERIFY2(afterDrag.contains(QLCPoint(2, 0)) == false,
                 "the block's old (2,0) cell is still occupied after dragging away from it");
        QCOMPARE(targetGrp->headSubGroup(QLCPoint(1, 1)), FixtureGroup::subGroupTagFor(blockGrp->id()));
        QCOMPARE(targetGrp->headSubGroup(QLCPoint(2, 1)), FixtureGroup::subGroupTagFor(blockGrp->id()));
        QCOMPARE(afterDrag.value(QLCPoint(0, 0)).fxi, targetFx->id());   // untouched by the drag
    }
}


/* Right-click @p item and return the texts of the menu it pops up. The menu's
 * exec() blocks, so a timer reads it out and closes it. */
static QStringList contextMenuTexts(FixtureManager &mgr, QTreeWidgetItem *item)
{
    QStringList texts;
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [&texts, poll]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
        {
            QTimer::singleShot(10, *poll);
            return;
        }
        /* Submenus as "Sub ▸ Item" (Fixture ▸: what it is). */
        std::function<void(QMenu *, const QString &)> flat = [&](QMenu *menu, const QString &prefix) {
            foreach (QAction *a, menu->actions())
            {
                if (a->isSeparator())
                    continue;
                texts << prefix + a->text();
                if (a->menu() != nullptr && a->menu()->objectName() == QLatin1String("ctxFixtures"))
                    flat(a->menu(), a->text() + QStringLiteral(" ▸ "));
            }
        };
        flat(m, QString());
        m->close();
    };
    QTimer::singleShot(0, *poll);
    mgr.m_fixtures_tree->setCurrentItem(item);
    mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(item).center());
    return texts;
}

static QTreeWidgetItem *rowWithRole(FixtureManager &mgr, int role)
{
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, role).isValid())
            return *it;
    return nullptr;
}

void FixtureManager_Test::rightClickOnInventoryOffersInventoryActionsNotAGenericAdd()
{
    FixtureManager mgr(nullptr, m_doc);
    QTreeWidgetItem *inv = rowWithRole(mgr, PROP_INVENTORY);
    QVERIFY2(inv != nullptr, "no Inventory root in the tree");

    const QStringList texts = contextMenuTexts(mgr, inv);
    QVERIFY2(!texts.isEmpty(), "the context menu never appeared");
    QVERIFY2(texts.contains("Add to Inventory…"), qPrintable(texts.join(" | ")));
    QVERIFY2(texts.contains("Patch Inventory…"), qPrintable(texts.join(" | ")));
    QVERIFY2(!texts.contains("Add Fixture…"),
             qPrintable("the generic Add fixture offer is still there: " + texts.join(" | ")));
    QVERIFY2(!texts.contains("Add RGB Panel…"), qPrintable(texts.join(" | ")));
}

void FixtureManager_Test::rightClickOnUniversesStillOffersAFixtureAdd()
{
    FixtureManager mgr(nullptr, m_doc);
    // The Universes root is the top-level row that is not one of the others.
    QTreeWidgetItem *uni = nullptr;
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->parent() == nullptr && (*it)->text(KColumnName) == "Universes")
            uni = *it;
    QVERIFY(uni != nullptr);

    const QStringList texts = contextMenuTexts(mgr, uni);
    QVERIFY2(texts.contains("Add Fixture…"), qPrintable(texts.join(" | ")));
    QVERIFY2(!texts.contains("Add to Inventory…"), qPrintable(texts.join(" | ")));
}

void FixtureManager_Test::addFixtureWithInventorySelectedStagesIt()
{
    FixtureManager mgr(nullptr, m_doc);
    QTreeWidgetItem *inv = rowWithRole(mgr, PROP_INVENTORY);
    QVERIFY(inv != nullptr);
    mgr.m_fixtures_tree->setCurrentItem(inv);

    // Accept whatever dialog opens, and record which kind it was.
    bool sawInventoryDialog = false;
    QTimer::singleShot(0, [&sawInventoryDialog]() {
        QWidget *modal = modalOrFixtureEditor();
        if (modal == nullptr)
            return;
        sawInventoryDialog = modal->windowTitle().contains("Inventory");
        if (QDialogButtonBox *b = modal->findChild<QDialogButtonBox *>())
            if (QPushButton *ok = b->button(QDialogButtonBox::Ok))
            {
                ok->click();
                return;
            }
        modal->close();
    });
    mgr.addFixture();

    QVERIFY2(sawInventoryDialog, "the Add dialog was not in inventory mode");
    QCOMPARE(m_doc->fixturesCount(), 1);
    QVERIFY2(!m_doc->fixtures().first()->isPatched(), "the fixture was patched instead of staged");
}

static QTreeWidgetItem *fixtureRow(FixtureManager &mgr, quint32 fid)
{
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, PROP_ID).isValid()
            && (*it)->data(KColumnName, PROP_ID).toString().toUInt() == fid
            && !(*it)->data(KColumnName, PROP_HEAD).isValid())
            return *it;
    return nullptr;
}

void FixtureManager_Test::returnToInventoryIsOfferedForPatchedFixturesOnly()
{
    Fixture *real = new Fixture(m_doc);
    real->setName("Real");
    real->setChannels(4);
    QVERIFY(m_doc->addFixture(real));
    Fixture *staged = new Fixture(m_doc);
    staged->setName("Staged");
    staged->setChannels(4);
    staged->setPatched(false);
    QVERIFY(m_doc->addFixture(staged));

    FixtureManager mgr(nullptr, m_doc);
    QTreeWidgetItem *realRow = fixtureRow(mgr, real->id());
    QTreeWidgetItem *stagedRow = fixtureRow(mgr, staged->id());
    QVERIFY(realRow != nullptr && stagedRow != nullptr);

    QVERIFY(contextMenuTexts(mgr, realRow).contains("Return to Inventory…"));
    const QStringList st = contextMenuTexts(mgr, stagedRow);
    QVERIFY2(!st.contains("Return to Inventory…"), qPrintable(st.join(" | ")));
    QVERIFY2(st.contains("Patch…"), qPrintable(st.join(" | ")));

    /* This tab's own (testing, power) on top, then the fixture's own menu as
       everywhere, and at the bottom what takes it away, deleting it last. */
    const QStringList rt = contextMenuTexts(mgr, realRow);
    const QStringList order = { "Test && Reset", "Fixture Properties…", "Fixture", "Group", "Use in Cue", "Patch…",
                                "Select", "Rename…", "Return to Inventory…", "Delete Fixture from Show…" };
    int last = -1;
    foreach (const QString &t, order)
    {
        const int at = rt.indexOf(t);
        QVERIFY2(at > last, qPrintable(QString("%1 out of place: %2").arg(t, rt.join(" | "))));
        last = at;
    }
    const QStringList gone = { "Copy into group", "Add Fixture to Group…", "Re-address...",
                               "Remove fixture from group", "Create group from selection…" };
    for (const QString &g : gone)
        QVERIFY2(!rt.contains(g), qPrintable(QString("%1 still at the top: %2").arg(g, rt.join(" | "))));
}

void FixtureManager_Test::returningToInventoryReleasesTheAddress()
{
    Fixture *real = new Fixture(m_doc);
    real->setName("Real");
    real->setChannels(4);
    QVERIFY(m_doc->addFixture(real));
    QCOMPARE(m_doc->fixtureForAddress(0), real->id());

    FixtureManager mgr(nullptr, m_doc);
    QTimer::singleShot(0, []() {
        if (QMessageBox *mb = qobject_cast<QMessageBox *>(modalOrFixtureEditor()))
            mb->button(QMessageBox::Yes)->click();
    });
    mgr.returnToInventory(QList<quint32>() << real->id());

    QVERIFY(!real->isPatched());
    QCOMPARE(m_doc->fixtureForAddress(0), Fixture::invalidId());
    QCOMPARE(m_doc->fixturesCount(), 1);              // still in the show
    QCOMPARE(real->name(), QString("Real"));
}

void FixtureManager_Test::rightClickOnAnInventoryFolderOffersToPatchWhatIsInIt()
{
    for (int i = 0; i < 3; i++)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Dimmer %1").arg(i));
        f->setChannels(4);
        f->setPatched(false);
        QVERIFY(m_doc->addFixture(f));
    }

    FixtureManager mgr(nullptr, m_doc);
    QTreeWidgetItem *inv = rowWithRole(mgr, PROP_INVENTORY);
    QVERIFY(inv != nullptr && inv->childCount() == 1);
    QTreeWidgetItem *manuf = inv->child(0);                      // "Generic (3)"
    QCOMPARE(manuf->data(KColumnName, PROP_INVENTORY).toInt(), 2);

    const QStringList texts = contextMenuTexts(mgr, manuf);
    QVERIFY2(texts.contains("Patch 3 Fixtures…"), qPrintable(texts.join(" | ")));
    // A manufacturer's folder adds that manufacturer's fixtures.
    QVERIFY2(texts.contains("Add Generic Fixtures to Inventory…"), qPrintable(texts.join(" | ")));
    QVERIFY2(!texts.contains("Add Fixture…"), qPrintable(texts.join(" | ")));

    // A model's folder adds more of that model; the root, anything.
    QTreeWidgetItem *model = manuf->child(0);                    // "Dimmer, 4 ch (3)"
    QCOMPARE(model->data(KColumnName, PROP_INVENTORY).toInt(), 2);
    const QStringList modelTexts = contextMenuTexts(mgr, model);
    QVERIFY2(modelTexts.contains("Add More Dimmer, 4 ch to Inventory…"), qPrintable(modelTexts.join(" | ")));
    const QStringList rootTexts = contextMenuTexts(mgr, inv);
    QVERIFY2(rootTexts.contains("Add to Inventory…"), qPrintable(rootTexts.join(" | ")));
}

namespace
{
/* Call @p act with the next modal widget of type T, polling until it is up.
 * @p act must close it. */
template <class T>
void whenModal(const std::function<void(T *)> &act)
{
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [act, poll]() {
        T *w = qobject_cast<T *>(modalOrFixtureEditor());
        if (w == nullptr)
        {
            QTimer::singleShot(10, *poll);
            return;
        }
        act(w);
    };
    QTimer::singleShot(0, *poll);
}

/* Right-click @p item and pick the action titled @p text. False if the menu
 * never offered it. */
bool chooseFromContextMenu(FixtureManager &mgr, QTreeWidgetItem *item, const QString &text)
{
    bool found = false;
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [&found, text, poll]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
        {
            QTimer::singleShot(10, *poll);
            return;
        }
        foreach (QAction *a, m->actions())
            if (a->text() == text)
            {
                found = true;
                m->setActiveAction(a);
                QTest::keyClick(m, Qt::Key_Return);   // exec() only reports a real pick
                return;
            }
        /* In Fixture ▸: open the submenu, and look again in it. */
        foreach (QAction *a, m->actions())
        {
            if (a->menu() == nullptr || a->menu()->objectName() != QLatin1String("ctxFixtures"))
                continue;
            foreach (QAction *b, a->menu()->actions())
            {
                if (b->text() != text)
                    continue;
                m->setActiveAction(a);
                QTest::keyClick(m, Qt::Key_Right);
                QTimer::singleShot(10, *poll);
                return;
            }
        }
        m->close();
    };
    QTimer::singleShot(0, *poll);
    mgr.m_fixtures_tree->clearSelection();
    mgr.m_fixtures_tree->setCurrentItem(item);
    item->setSelected(true);
    mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(item).center());
    return found;
}

Fixture *stagedDimmer(Doc *doc, const QString &name)
{
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setChannels(4);
    f->setPatched(false);
    if (!doc->addFixture(f))
        return nullptr;
    return f;
}

/* A moving head whose definition says 0 for its lens and its pan/tilt range
   (what the Fixture Editor's defaults give). */
static Fixture *zeroLensMover(Doc *doc, const QString &name, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Cheapo");
    def->setModel("Mini Spot 10W");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const char *nm[] = { "Pan", "Tilt", "Dimmer" };
    const QLCChannel::Group gp[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    QLCFixtureHead hd;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(nm[k]);
        ch->setGroup(gp[k]);
        if (k < 2)
            ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        hd.addChannel(quint32(k));
    }
    QLCPhysical ph;
    ph.setWidth(200); ph.setHeight(300); ph.setDepth(200);
    mode->setPhysical(ph);
    mode->insertHead(-1, hd);
    def->addMode(mode);
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setFixtureDefinition(def, mode);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}
} // namespace

void FixtureManager_Test::choosingReturnToInventoryFromTheMenuReleasesIt()
{
    Fixture *real = new Fixture(m_doc);
    real->setName("Real");
    real->setChannels(4);
    QVERIFY(m_doc->addFixture(real));

    FixtureManager mgr(nullptr, m_doc);
    whenModal<QMessageBox>([](QMessageBox *mb) { mb->button(QMessageBox::Yes)->click(); });
    QVERIFY(chooseFromContextMenu(mgr, fixtureRow(mgr, real->id()), "Return to Inventory…"));
    QVERIFY(!real->isPatched());
    // ...and the tree now files it under the Inventory.
    QTreeWidgetItem *row = fixtureRow(mgr, real->id());
    QVERIFY(row != nullptr);
    QTreeWidgetItem *top = row;
    while (top->parent() != nullptr)
        top = top->parent();
    QVERIFY(top->data(KColumnName, PROP_INVENTORY).isValid());
}

void FixtureManager_Test::choosingAddToInventoryFromTheMenuStagesAFixture()
{
    FixtureManager mgr(nullptr, m_doc);
    QTreeWidgetItem *inv = rowWithRole(mgr, PROP_INVENTORY);
    QVERIFY(inv != nullptr);
    whenModal<AddFixture>([](AddFixture *dlg) {
        QVERIFY(dlg->inventoryMode());
        dlg->m_buttonBox->button(QDialogButtonBox::Ok)->click();
    });
    QVERIFY(chooseFromContextMenu(mgr, inv, "Add to Inventory…"));
    QCOMPARE(m_doc->fixturesCount(), 1);
    QVERIFY(!m_doc->fixtures().first()->isPatched());
}

void FixtureManager_Test::choosingPatchFromTheMenuPatchesThoseFixtures()
{
    Fixture *a = stagedDimmer(m_doc, "A");
    Fixture *b = stagedDimmer(m_doc, "B");
    QVERIFY(a && b);

    // "Patch…": just that one.
    {
        FixtureManager mgr(nullptr, m_doc);
        int rows = -1;
        whenModal<PatchInventoryDialog>([&rows](PatchInventoryDialog *dlg) {
            rows = dlg->m_table->rowCount();
            dlg->accept();
        });
        QVERIFY(chooseFromContextMenu(mgr, fixtureRow(mgr, a->id()), "Patch…"));
        QCOMPARE(rows, 1);
        QVERIFY(a->isPatched());
        QVERIFY(!b->isPatched());
    }
    // "Patch Inventory…": everything still staged.
    {
        Fixture *c = stagedDimmer(m_doc, "C");
        FixtureManager mgr(nullptr, m_doc);
        int rows = -1;
        whenModal<PatchInventoryDialog>([&rows](PatchInventoryDialog *dlg) {
            rows = dlg->m_table->rowCount();
            dlg->reject();
        });
        QVERIFY(chooseFromContextMenu(mgr, rowWithRole(mgr, PROP_INVENTORY), "Patch Inventory…"));
        QCOMPARE(rows, 2);                               // B and C
        QVERIFY(!b->isPatched() && !c->isPatched());     // cancelled
    }
}

void FixtureManager_Test::aZeroLensDefinitionSaysItsFigureIsAssumed()
{
    Fixture *f = zeroLensMover(m_doc, "Mini 1", 0);
    QVERIFY(f != nullptr);
    if (!qEnvironmentVariable("QLC_ZEROLENS_SHOTS").isEmpty())
        shotUseDarkTheme();
    FixtureManager mgr(nullptr, m_doc);
    mgr.m_fixtures_tree->setCurrentItem(fixtureRow(mgr, f->id()));
    const QString text = mgr.m_info->toPlainText();
    QVERIFY2(text.contains("15° (assumed: the definition says 0)"), qPrintable(text));
    QVERIFY2(text.contains("540° (assumed: the definition says 0)"), qPrintable(text));
    QVERIFY2(text.contains("270° (assumed: the definition says 0)"), qPrintable(text));

    const QString dir = qEnvironmentVariable("QLC_ZEROLENS_SHOTS");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        const QList<QPair<QString, QSize>> sizes = {
            { "1024x640", QSize(1024, 640) }, { "1280x800", QSize(1280, 800) },
            { "1920x1080", QSize(1920, 1080) } };
        for (const auto &sz : sizes)
        {
            mgr.resize(sz.second);
            mgr.show();
            QTest::qWait(60);
            QVERIFY(mgr.grab().save(QStringLiteral("%1/after-properties-%2.png").arg(dir, sz.first)));
        }
    }
}

void FixtureManager_Test::aNetworkFixturesInfoStatesItsConnection()
{
    Fixture *withIp = stagedDimmer(m_doc, "Fence 1");
    withIp->setConnection(Fixture::Network);
    withIp->setIPAddress("172.18.2.41");
    Fixture *noIp = stagedDimmer(m_doc, "Fence 2");
    noIp->setConnection(Fixture::Network);

    FixtureManager mgr(nullptr, m_doc);
    mgr.m_fixtures_tree->setCurrentItem(fixtureRow(mgr, withIp->id()));
    QVERIFY2(mgr.m_info->toPlainText().contains("Network, unicast to 172.18.2.41"),
             qPrintable(mgr.m_info->toPlainText()));
    mgr.m_fixtures_tree->setCurrentItem(fixtureRow(mgr, noIp->id()));
    QVERIFY2(mgr.m_info->toPlainText().contains("Network (no IP set)"), qPrintable(mgr.m_info->toPlainText()));
}

void FixtureManager_Test::theInventoryActionsFollowTheAddAction()
{
    FixtureManager mgr(nullptr, m_doc);
    mgr.m_addAction->setEnabled(false);
    QVERIFY(!mgr.m_addInventoryAction->isEnabled());
    QVERIFY(!mgr.m_patchInventoryAction->isEnabled());
    mgr.m_addAction->setEnabled(true);
    QVERIFY(mgr.m_addInventoryAction->isEnabled());
    QVERIFY(mgr.m_patchInventoryAction->isEnabled());
}

void FixtureManager_Test::editingAStagedFixtureKeepsItStaged()
{
    Fixture *f = stagedDimmer(m_doc, "Fence 1");
    FixtureManager mgr(nullptr, m_doc);
    mgr.m_fixtures_tree->setCurrentItem(fixtureRow(mgr, f->id()));

    QString title;
    whenModal<AddFixture>([&title](AddFixture *dlg) {
        title = dlg->windowTitle();
        dlg->m_connectionCombo->setCurrentIndex(dlg->m_connectionCombo->findData(
            AddFixture::connectionKey(Fixture::Network, Fixture::ArtNetTransport)));
        dlg->m_ipEdit->setText("172.18.2.41");
        // The universe/address fields are hidden placeholders; even if they
        // moved, an inventory fixture must not turn them into a claim.
        dlg->m_universeValue = 2;
        dlg->m_addressValue = 40;
        dlg->m_buttonBox->button(QDialogButtonBox::Ok)->click();
    });
    mgr.editFixtureProperties();

    QCOMPARE(title, QString("Change inventory fixture"));
    QVERIFY(!f->isPatched());
    QCOMPARE(f->connection(), Fixture::Network);
    QCOMPARE(f->ipAddress(), QString("172.18.2.41"));
    QCOMPARE(f->universe(), quint32(0));
    QCOMPARE(f->address(), quint32(0));
    QCOMPARE(m_doc->fixtureForAddress((2 << 9) | 40), Fixture::invalidId());
}

void FixtureManager_Test::deletingInventoryFixturesUpdatesTheFolderCounts()
{
    // Two models under one manufacturer, as in the Betopper/LM70 report.
    QList<Fixture *> lm70, other;
    for (int i = 0; i < 3; i++)
        lm70 << stagedDimmer(m_doc, QString("LM70 %1").arg(i + 1));
    Fixture *wide = new Fixture(m_doc);
    wide->setName("Wide 1");
    wide->setChannels(6);                              // "Dimmer, 6 ch": its own model folder
    wide->setPatched(false);
    QVERIFY(m_doc->addFixture(wide));
    // One of them is also in a fixture group, so it has two rows.
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Wash");
    grp->setSize(QSize(4, 1));
    QVERIFY(m_doc->addFixtureGroup(grp));
    grp->assignFixture(lm70.at(0)->id());

    FixtureManager mgr(nullptr, m_doc);
    // Looked up afresh each time: a delete that touches a group rebuilds the tree.
    auto inv = [&mgr]() { return rowWithRole(mgr, PROP_INVENTORY); };
    QCOMPARE(inv()->text(KColumnName), QString("Inventory (4)"));
    QCOMPARE(inv()->child(0)->text(KColumnName), QString("Generic (4)"));

    const quint32 firstId = lm70.at(0)->id();          // deleteFixture() deletes it
    QVERIFY(m_doc->deleteFixture(firstId));
    QCOMPARE(fixtureRow(mgr, firstId), nullptr);       // every row of it, group one included
    QCOMPARE(inv()->text(KColumnName), QString("Inventory (3)"));
    QCOMPARE(inv()->child(0)->text(KColumnName), QString("Generic (3)"));
    QCOMPARE(inv()->child(0)->child(0)->text(KColumnName), QString("Dimmer, 4 ch (2)"));

    // Emptying a model folder drops it...
    QVERIFY(m_doc->deleteFixture(lm70.at(1)->id()));
    QVERIFY(m_doc->deleteFixture(lm70.at(2)->id()));
    QCOMPARE(inv()->child(0)->childCount(), 1);
    QCOMPARE(inv()->child(0)->child(0)->text(KColumnName), QString("Dimmer, 6 ch (1)"));
    QCOMPARE(inv()->text(KColumnName), QString("Inventory (1)"));

    // ...and the manufacturer with it; the root stays, uncounted.
    QVERIFY(m_doc->deleteFixture(wide->id()));
    QCOMPARE(inv()->childCount(), 0);
    QCOMPARE(inv()->text(KColumnName), QString("Inventory"));
}

namespace
{
/* @p count dimmers of @p channels channels, patched one after another. */
QList<quint32> addDimmers(Doc *doc, int count, int channels, const QString &name)
{
    static quint32 nextAddress = 0;
    QList<quint32> ids;
    for (int i = 0; i < count; i++)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QString("%1 %2").arg(name).arg(i + 1));
        f->setChannels(quint32(channels));
        f->setAddress(nextAddress % 400);
        nextAddress += quint32(channels);
        if (!doc->addFixture(f))
            return QList<quint32>();
        ids << f->id();
    }
    return ids;
}

FixtureGroup *addGroup(Doc *doc, const QString &name, const QString &path,
                       const QList<quint32> &fids)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    g->setPath(path);
    g->setSize(QSize(qMax(1, int(fids.size())), 1));
    doc->addFixtureGroup(g);
    foreach (quint32 fid, fids)
        g->assignFixture(fid);
    return g;
}

QTreeWidgetItem *groupRow(FixtureManager &mgr, quint32 gid)
{
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, PROP_GROUP).isValid()
            && (*it)->data(KColumnName, PROP_GROUP).toUInt() == gid)
            return *it;
    return nullptr;
}

QSet<quint32> selectedGroups(FixtureManager &mgr)
{
    QSet<quint32> out;
    foreach (QTreeWidgetItem *it, mgr.m_fixtures_tree->selectedItems())
        if (it->data(KColumnName, PROP_GROUP).isValid())
            out.insert(it->data(KColumnName, PROP_GROUP).toUInt());
    return out;
}

QList<quint32> selectedFixtureRows(FixtureManager &mgr, QList<QTreeWidgetItem *> *rows = nullptr)
{
    QList<quint32> out;
    foreach (QTreeWidgetItem *it, mgr.m_fixtures_tree->selectedItems())
        if (it->data(KColumnName, PROP_ID).isValid() && !it->data(KColumnName, PROP_HEAD).isValid())
        {
            out << it->data(KColumnName, PROP_ID).toString().toUInt();
            if (rows)
                *rows << it;
        }
    return out;
}

/* The texts of the right-click menu, submenus as "Sub ▸ Item". */
QStringList menuTree(QMenu *m, const QString &prefix = QString())
{
    QStringList out;
    foreach (QAction *a, m->actions())
    {
        if (a->isSeparator())
            continue;
        out << prefix + a->text();
        if (a->menu() != nullptr)
            out << menuTree(a->menu(), prefix + a->text() + QStringLiteral(" ▸ "));
    }
    return out;
}

QStringList contextMenuTree(FixtureManager &mgr)
{
    QStringList texts;
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [&texts, poll]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
        {
            QTimer::singleShot(10, *poll);
            return;
        }
        texts = menuTree(m);
        m->close();
    };
    QTimer::singleShot(0, *poll);
    QTreeWidgetItem *cur = mgr.m_fixtures_tree->selectedItems().value(0);
    mgr.slotContextMenuRequested(cur ? mgr.m_fixtures_tree->visualItemRect(cur).center() : QPoint());
    return texts;
}

/* Right-click the selection and pick @p objectName, in any submenu. How many
   rows are selected after; -1: not offered. */
int pickFromMenu(FixtureManager &mgr, const QString &objectName)
{
    bool found = false;
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [&found, objectName, poll]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
        {
            QTimer::singleShot(10, *poll);
            return;
        }
        QAction *a = m->findChild<QAction *>(objectName);
        m->close();
        found = a != nullptr && a->isEnabled();
        if (found)
            a->trigger();
    };
    QTimer::singleShot(0, *poll);
    QTreeWidgetItem *cur = mgr.m_fixtures_tree->selectedItems().value(0);
    mgr.slotContextMenuRequested(cur ? mgr.m_fixtures_tree->visualItemRect(cur).center() : QPoint());
    return found ? int(mgr.m_fixtures_tree->selectedItems().size()) : -1;
}

void selectOnly(QTreeWidget *tree, const QList<QTreeWidgetItem *> &rows)
{
    const bool was = tree->blockSignals(true);
    tree->clearSelection();
    foreach (QTreeWidgetItem *r, rows)
        r->setSelected(true);
    if (!rows.isEmpty())
        tree->setCurrentItem(rows.first(), 0, QItemSelectionModel::NoUpdate);
    tree->blockSignals(was);
}
} // namespace

void FixtureManager_Test::similarFixturesAndGroupsFollowTheirRules()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> four = addDimmers(m_doc, 6, 4, "Four");
    const QList<quint32> six = addDimmers(m_doc, 3, 6, "Six");
    QCOMPARE(four.size(), 6);

    QList<quint32> pool = four + six;
    QCOMPARE(FixtureManager::similarFixtures(m_doc, { four.first() }, pool), four);
    QCOMPARE(FixtureManager::similarFixtures(m_doc, { six.last() }, pool), six);
    QCOMPARE(FixtureManager::similarFixtures(m_doc, { six.first() }, four), QList<quint32>());

    // Same make-up, same folder: alike. Another folder, or another make-up: not.
    FixtureGroup *a = addGroup(m_doc, "A", "Truss", { four[0], four[1] });
    FixtureGroup *b = addGroup(m_doc, "B", "Truss", { four[2], four[3] });
    FixtureGroup *c = addGroup(m_doc, "C", "Floor", { four[4], four[5] });
    FixtureGroup *d = addGroup(m_doc, "D", "Truss", { six[0], six[1] });
    FixtureGroup *e = addGroup(m_doc, "E", "Truss", { four[0], four[1], four[2] });
    QCOMPARE(FixtureManager::similarGroups(m_doc, { a->id() }), QList<quint32>({ a->id(), b->id() }));
    QCOMPARE(FixtureManager::similarGroups(m_doc, { c->id() }), QList<quint32>({ c->id() }));
    QCOMPARE(FixtureManager::similarGroups(m_doc, { d->id() }), QList<quint32>({ d->id() }));
    QCOMPARE(FixtureManager::similarGroups(m_doc, { e->id() }), QList<quint32>({ e->id() }));

    // Folders, parents included; the common one.
    c->setPath("Floor/Left");
    QCOMPARE(FixtureManager::groupFolders(m_doc), QStringList({ "Floor", "Floor/Left", "Truss" }));
    QCOMPARE(FixtureManager::commonGroupFolder(m_doc, { a->id(), b->id() }), QString("Truss"));
    QCOMPARE(FixtureManager::commonGroupFolder(m_doc, { a->id(), c->id() }), QString());
    QCOMPARE(FixtureManager::cleanFolderPath(" Movers / Front /"), QString("Movers/Front"));
}

void FixtureManager_Test::selectAllSimilarSelectsTheRowsAlike()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> four = addDimmers(m_doc, 6, 4, "Four");
    const QList<quint32> six = addDimmers(m_doc, 2, 6, "Six");
    QVERIFY(four.size() == 6 && six.size() == 2);
    FixtureGroup *a = addGroup(m_doc, "A", "Truss", { four[0], four[1], six[0] });
    FixtureGroup *b = addGroup(m_doc, "B", "Truss", { four[2], four[3], six[1] });
    FixtureGroup *c = addGroup(m_doc, "C", "", { four[4], four[5] });
    Q_UNUSED(c)

    FixtureManager mgr(nullptr, m_doc);

    // Groups.
    QTreeWidgetItem *ra = groupRow(mgr, a->id());
    QVERIFY(ra != nullptr);
    selectOnly(mgr.m_fixtures_tree, { ra });
    const QStringList texts = contextMenuTree(mgr);
    QVERIFY2(texts.contains("Select ▸ All Similar Groups (2)"), qPrintable(texts.join(" | ")));
    QCOMPARE(pickFromMenu(mgr, "selectAllSimilar"), 2);
    QCOMPARE(selectedGroups(mgr), QSet<quint32>({ a->id(), b->id() }));

    // A fixture in the rig: every one of its kind, once each, under its universe.
    QTreeWidgetItem *rigRow = nullptr;
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, PROP_ID).toString().toUInt() == four[0]
            && (*it)->data(KColumnName, PROP_ID).isValid()
            && (*it)->parent() != nullptr && (*it)->parent()->data(KColumnName, PROP_UNIVERSE).isValid())
            rigRow = *it;
    QVERIFY(rigRow != nullptr);
    selectOnly(mgr.m_fixtures_tree, { rigRow });
    QCOMPARE(pickFromMenu(mgr, "selectAllSimilar"), 6);
    QList<quint32> got = selectedFixtureRows(mgr);
    std::sort(got.begin(), got.end());
    QCOMPARE(got, four);

    // A fixture of group A: all in A, or A's own of its kind.
    QTreeWidgetItem *inA = nullptr;
    ra = groupRow(mgr, a->id());
    for (int i = 0; ra != nullptr && i < ra->childCount(); i++)
        if (ra->child(i)->data(KColumnName, PROP_ID).toString().toUInt() == four[1])
            inA = ra->child(i);
    QVERIFY(inA != nullptr);
    selectOnly(mgr.m_fixtures_tree, { inA });
    QCOMPARE(pickFromMenu(mgr, "selectSimilarInGroup"), 2);
    got = selectedFixtureRows(mgr);
    std::sort(got.begin(), got.end());
    QCOMPARE(got, QList<quint32>({ four[0], four[1] }));
    QCOMPARE(pickFromMenu(mgr, "selectSameFixtureGroup"), 3);
}

void FixtureManager_Test::moveToFolderMenuFilesGroups()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> four = addDimmers(m_doc, 4, 4, "Four");
    QCOMPARE(four.size(), 4);
    FixtureGroup *a = addGroup(m_doc, "A", "Truss", { four[0] });
    FixtureGroup *b = addGroup(m_doc, "B", "Truss", { four[1] });
    FixtureGroup *c = addGroup(m_doc, "C", "Floor", { four[2] });

    {
        FixtureManager mgr(nullptr, m_doc);
        selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, a->id()), groupRow(mgr, b->id()) });
        const QStringList texts = contextMenuTree(mgr);
        QVERIFY2(texts.contains("2 Groups ▸ Move to Folder ▸ Fixture Groups (no folder)"),
                 qPrintable(texts.join(" | ")));
        QVERIFY2(texts.contains("2 Groups ▸ Move to Folder ▸ Floor"), qPrintable(texts.join(" | ")));
        QVERIFY2(texts.contains("2 Groups ▸ Move to Folder ▸ New Folder…"),
                 qPrintable(texts.join(" | ")));
        QVERIFY2(texts.contains("2 Groups ▸ New Fixture Group (Light Together)…"), qPrintable(texts.join(" | ")));
    }

    QMenu sub;
    FixtureManager::fillMoveToFolderMenu(&sub, m_doc, { a->id(), b->id() });
    QAction *truss = nullptr, *floor = nullptr, *root = nullptr, *newFolder = nullptr;
    foreach (QAction *act, sub.actions())
    {
        if (act->data().toString() == "Truss") truss = act;
        if (act->data().toString() == "Floor") floor = act;
        if (act->data().typeId() == QMetaType::QString && act->data().toString().isEmpty()) root = act;
        if (act->objectName() == "newGroupFolder") newFolder = act;
    }
    QVERIFY(truss && floor && root && newFolder);
    QVERIFY2(!truss->isEnabled(), "where they all are already is offered");

    QVERIFY(FixtureManager::applyMoveToFolder(nullptr, m_doc, { a->id(), b->id() }, floor));
    QCOMPARE(a->path(), QString("Floor"));
    QCOMPARE(b->path(), QString("Floor"));
    QCOMPARE(c->path(), QString("Floor"));

    // A new folder goes inside the one they are in.
    driveDialog([](QWidget *w) {
        QLineEdit *le = w->findChild<QLineEdit *>();
        if (le == nullptr)
            return false;
        le->setText(" Front ");
        return true;
    });
    QVERIFY(FixtureManager::applyMoveToFolder(nullptr, m_doc, { a->id(), b->id() }, newFolder));
    QCOMPARE(a->path(), QString("Floor/Front"));
    QCOMPARE(b->path(), QString("Floor/Front"));

    QVERIFY(FixtureManager::applyMoveToFolder(nullptr, m_doc, { a->id() }, root));
    QCOMPARE(a->path(), QString());
    QVERIFY(m_doc->isModified());
}

void FixtureManager_Test::createGroupFromSelectionStartsInTheCurrentFolder()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> four = addDimmers(m_doc, 4, 4, "Four");
    QCOMPARE(four.size(), 4);
    FixtureGroup *a = addGroup(m_doc, "A", "Truss/Top", { four[0], four[1] });
    FixtureGroup *b = addGroup(m_doc, "B", "Truss/Top", { four[2], four[3] });
    const int before = m_doc->fixtureGroups().size();

    FixtureManager mgr(nullptr, m_doc);
    QString seen;
    whenModal<CreateGroupsDialog>([&seen](CreateGroupsDialog *dlg) {
        seen = dlg->m_folderEdit->text();
        dlg->accept();
    });
    const QList<FixtureGroup *> made = mgr.createGroupsFromSelection({}, { a->id(), b->id() }, "Truss/Top");
    QCOMPARE(seen, QString("Truss/Top"));
    QCOMPARE(m_doc->fixtureGroups().size(), before + 1);
    QCOMPARE(made.size(), 1);
    QCOMPARE(made.first()->path(), QString("Truss/Top"));
}

void FixtureManager_Test::theGroupSubmenuMakesANewGroup()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> four = addDimmers(m_doc, 4, 4, "Four");
    QCOMPARE(four.size(), 4);
    // The shared menu's words (GroupMenu), the same on every tab.
    const QString create = GroupMenu::newFixtureGroupText();
    const QString item = QStringLiteral("Group ▸ ") + create;
    QVERIFY(m_doc->fixtureGroups().isEmpty());

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(900, 600);
    mgr.show();
    auto rows = [&mgr](const QList<quint32> &ids) {
        QList<QTreeWidgetItem *> out;
        for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
            if ((*it)->data(KColumnName, PROP_ID).isValid()
                && !(*it)->data(KColumnName, PROP_HEAD).isValid()
                && ids.contains((*it)->data(KColumnName, PROP_ID).toUInt())
                && (*it)->parent() != nullptr
                && (*it)->parent()->data(KColumnName, PROP_UNIVERSE).isValid())
                out << *it;
        return out;
    };
    // The first thing @p menu (Group ▸, or the groups' own submenu) does,
    // under the groups the lights are in.
    auto firstInGroup = [](const QStringList &texts, const QString &menu = QStringLiteral("Group")) {
        for (const QString &t : texts)
            if (t.startsWith(menu + QStringLiteral(" ▸ ")) && !t.startsWith(menu + QStringLiteral(" ▸ In ")))
                return t;
        return QString();
    };

    // No groups in the show yet: one fixture, then several.
    QCOMPARE(rows(four).size(), 4);
    selectOnly(mgr.m_fixtures_tree, rows({ four[0] }));
    QCOMPARE(firstInGroup(contextMenuTree(mgr)), item);
    selectOnly(mgr.m_fixtures_tree, rows({ four[0], four[1] }));
    QCOMPARE(firstInGroup(contextMenuTree(mgr)), item);

    // Picked by keyboard in the open menu: both fixtures are in the new group.
    whenModal<CreateGroupsDialog>([](CreateGroupsDialog *dlg) { dlg->accept(); });
    QTimer::singleShot(0, &mgr, [&mgr]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        QMenu *sub = menu->findChild<QMenu *>(QStringLiteral("ctxGroup"));
        QAction *a = nullptr;
        for (QAction *it : sub != nullptr ? sub->actions() : QList<QAction *>())
            if (it->text() == GroupMenu::newFixtureGroupText())
                a = it;
        if (a == nullptr)
        {
            menu->close();
            return;
        }
        menu->setActiveAction(sub->menuAction());
        sub->setActiveAction(a);
        QTest::keyClick(sub, Qt::Key_Return);
    });
    mgr.slotContextMenuRequested(
        mgr.m_fixtures_tree->visualItemRect(rows({ four[0] }).first()).center());
    QCOMPARE(m_doc->fixtureGroups().size(), 1);
    QList<quint32> in = m_doc->fixtureGroups().first()->fixtureList();
    std::sort(in.begin(), in.end());
    QCOMPARE(in, QList<quint32>({ four[0], four[1] }));

    // With groups in the show it still comes first, above Add to Group.
    FixtureGroup *a = m_doc->fixtureGroups().first();
    FixtureGroup *b = addGroup(m_doc, "B", "", { four[2], four[3] });
    mgr.updateView();
    selectOnly(mgr.m_fixtures_tree, rows(four));
    QStringList texts = contextMenuTree(mgr);
    QCOMPARE(firstInGroup(texts), item);
    QVERIFY2(texts.contains("Group ▸ Add to Fixture Group ▸ B (2 of 4)"), qPrintable(texts.join(" | ")));

    // Two groups: a new one of both. One group alone makes one too.
    selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, a->id()), groupRow(mgr, b->id()) });
    QCOMPARE(firstInGroup(contextMenuTree(mgr), "2 Groups"), QString("2 Groups ▸ ") + create);
    selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, b->id()) });
    QCOMPARE(firstInGroup(contextMenuTree(mgr), "Fixture Group “B”"), QString("Fixture Group “B” ▸ ") + create);
}

void FixtureManager_Test::groupToolsOnARealShow()
{
    QString show = qEnvironmentVariable("FM_DH_SHOW");
    if (show.isEmpty())
        show = QString::fromUtf8(FM_DH_SHOW);
    if (!QFileInfo::exists(show))
        QSKIP("DanceHysteria-0.6 is not here (set FM_DH_SHOW)");

    // Read a copy: the show itself is never touched.
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("show.qlcc"));
    QVERIFY(QFile::copy(show, copy));
    m_doc->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures"));
    m_doc->setWorkspacePath(dir.path());
    if (m_doc->showEmbedding()->readWorkspace(copy))
        m_doc->showEmbedding()->apply(dir.path());
    QFile file(copy);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&file);
    bool loaded = false;
    while (!r.atEnd() && !loaded)
        if (r.readNextStartElement() && r.name() == QLatin1String("Engine"))
            loaded = m_doc->loadXML(r, false);
    QVERIFY(loaded);
    QVERIFY2(m_doc->fixtureGroups().size() >= 40, "not the show with the groups");

    auto byName = [this](const QString &n) -> FixtureGroup * {
        foreach (FixtureGroup *g, m_doc->fixtureGroups())
            if (g->name() == n)
                return g;
        return nullptr;
    };
    FixtureGroup *ds1t = byName("DS1t");
    FixtureGroup *ds1f = byName("DS1f");
    QVERIFY(ds1t && ds1f);

    // The truss tops alike: all of them, none of the faces.
    const QList<quint32> tops = FixtureManager::similarGroups(m_doc, { ds1t->id() });
    QStringList topNames;
    foreach (quint32 gid, tops)
        topNames << m_doc->fixtureGroup(gid)->name();
    QVERIFY2(tops.size() >= 4, qPrintable(topNames.join(", ")));
    QVERIFY2(!topNames.contains("DS1f") && !topNames.contains("DS1t RGB"), qPrintable(topNames.join(", ")));

    {
        FixtureManager mgr(nullptr, m_doc);
        selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, ds1t->id()) });
        QCOMPARE(pickFromMenu(mgr, "selectAllSimilar"), int(tops.size()));
        QCOMPARE(selectedGroups(mgr), QSet<quint32>(tops.begin(), tops.end()));

        // ...into a new folder, through the menu's own handler.
        QMenu sub;
        FixtureManager::fillMoveToFolderMenu(&sub, m_doc, tops);
        QAction *nf = sub.findChild<QAction *>("newGroupFolder");
        QVERIFY(nf != nullptr);
        driveDialog([](QWidget *w) {
            QLineEdit *le = w->findChild<QLineEdit *>();
            if (le == nullptr)
                return false;
            le->setText("Truss tops");
            return true;
        });
        QVERIFY(FixtureManager::applyMoveToFolder(&mgr, m_doc, tops, nf));
        mgr.updateView();
        foreach (quint32 gid, tops)
            QCOMPARE(m_doc->fixtureGroup(gid)->path(), QString("Truss tops"));
        QVERIFY(groupRow(mgr, ds1t->id())->parent()->data(KColumnName, PROP_FOLDER).toString()
                == QString("Truss tops"));
        // Alike still: they moved together.
        QCOMPARE(FixtureManager::similarGroups(m_doc, { ds1t->id() }).size(), tops.size());
    }

    // Build's Groups & fixtures: the same rule.
    FixtureGroupSource src(m_doc);
    src.reload();
    QTreeWidgetItem *srcRow = src.groupItemById(ds1t->id());
    QVERIFY(srcRow != nullptr);
    auto pickInBuild = [&src](QTreeWidgetItem *row, const char *what) {
        src.clearSelection();
        row->setSelected(true);
        QMenu menu;
        src.fillContextMenu(&menu, row);
        QAction *act = menu.findChild<QAction *>(what);
        if (act != nullptr)
            act->trigger();
        return int(src.selectedItems().size());
    };
    QCOMPARE(pickInBuild(srcRow, "selectAllSimilar"), int(tops.size()));
    QSet<quint32> srcSel;
    foreach (QTreeWidgetItem *it, src.selectedItems())
        if (it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::GroupNode)
            srcSel.insert(it->data(0, FixtureGroupSource::IdRole).toUInt());
    QCOMPARE(srcSel, QSet<quint32>(tops.begin(), tops.end()));

    // A fixture picked: every one of its kind, once each.
    const quint32 light = ds1t->fixtureList().first();
    QTreeWidgetItem *leaf = srcRow->child(0);
    QVERIFY(leaf != nullptr);
    QList<quint32> rig;
    foreach (Fixture *f, m_doc->fixtures())
        rig << f->id();
    const int n = pickInBuild(leaf, "selectAllSimilar");
    QCOMPARE(n, int(FixtureManager::similarFixtures(m_doc, { light }, rig).size()));
}

namespace
{
Scene *sceneOnGroup(Doc *doc, const QString &name, quint32 gid)
{
    Scene *s = new Scene(doc);
    s->setName(name);
    s->addFixtureGroup(gid);
    doc->addFunction(s);
    return s;
}

const QString kUnusedDash = QString::fromUtf8("\xe2\x80\x94");
}

void FixtureManager_Test::theUsedColumnCountsWhereAGroupIsUsed()
{
    const QList<quint32> fids = addDimmers(m_doc, 4, 1, "Dim");
    FixtureGroup *front = addGroup(m_doc, "Front", "Movers", fids.mid(0, 2));
    FixtureGroup *idle = addGroup(m_doc, "Idle", "Movers", fids.mid(2, 2));
    sceneOnGroup(m_doc, "Wash", front->id());
    sceneOnGroup(m_doc, "Warm", front->id());
    front->setMaster(true);

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    const int col = mgr.m_fixtures_tree->usesColumn();
    QVERIFY(col > 0);
    QCOMPARE(mgr.m_fixtures_tree->headerItem()->text(col), QString("Used"));
    QVERIFY(!mgr.m_fixtures_tree->isColumnHidden(col));

    QTreeWidgetItem *rf = groupRow(mgr, front->id());
    QTreeWidgetItem *ri = groupRow(mgr, idle->id());
    QVERIFY(rf != nullptr && ri != nullptr);
    QCOMPARE(rf->text(col), QString("3"));          // two scenes and its master
    QCOMPARE(ri->text(col), kUnusedDash);           // nothing: a dash, not "0"
    // Unused reads dim: the placeholder colour, not the text's.
    QCOMPARE(ri->foreground(col).color(), mgr.m_fixtures_tree->palette().placeholderText().color());
    QCOMPARE(rf->foreground(col).color(), mgr.m_fixtures_tree->palette().text().color());
    QVERIFY(ri->toolTip(col).contains("Not used anywhere"));
    // A fixture row has no count.
    QTreeWidgetItem *fx = rf->child(0);
    QVERIFY(fx != nullptr);
    QVERIFY(fx->text(col).isEmpty());
}

/* "perhaps a count that when you mouse over you can see the list ?"
   (2026-12-23). */
void FixtureManager_Test::theGroupsColumnCountsTheGroupsALightIsIn()
{
    const QList<quint32> fids = addDimmers(m_doc, 3, 1, "Dim");
    addGroup(m_doc, "Front", QString(), fids.mid(0, 2));
    addGroup(m_doc, "All", QString(), fids.mid(0, 1));
    MonitorProperties *props = m_doc->monitorProperties();
    props->createGroup(901, "Band", MonitorProperties::defaultLayerId);
    props->setFixtureGroup(fids.at(0), 901);

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    FixtureTreeWidget *tree = mgr.m_fixtures_tree;
    const int col = tree->groupsColumn();
    QVERIFY(col > 0);
    QCOMPARE(tree->headerItem()->text(col), QString("Groups"));
    auto text = [&](quint32 fid, bool tip = false) {
        for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it)
            if ((*it)->data(0, PROP_ID).isValid() && (*it)->data(0, PROP_ID).toUInt() == fid)
                return tip ? (*it)->toolTip(col) : (*it)->text(col);
        return QString();
    };
    QCOMPARE(text(fids.at(0)), QString("3"));
    QCOMPARE(text(fids.at(0), true), QString("In 3 groups:\n  All\n  Front\n  Band (Stage Group)"));
    QCOMPARE(text(fids.at(1)), QString("1"));
    QCOMPARE(text(fids.at(2)), kUnusedDash);
    // Sorted by it: every row still has its own count.
    tree->sortByColumn(col, Qt::DescendingOrder);
    // It keeps up, with a group of either kind.
    addGroup(m_doc, "Late", QString(), fids);
    QTRY_COMPARE(text(fids.at(2)), QString("1"));
    QCOMPARE(text(fids.at(0)), QString("4"));
    props->setFixtureGroup(fids.at(2), 901);
    QTRY_COMPARE(text(fids.at(2)), QString("2"));
}

void FixtureManager_Test::theUsedColumnTooltipListsByKind()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 1, "Dim");
    FixtureGroup *g = addGroup(m_doc, "Front", "Movers", fids);
    for (int i = 1; i <= 12; ++i)
        sceneOnGroup(m_doc, QString("Scene %1").arg(i, 2, 10, QLatin1Char('0')), g->id());
    g->setMaster(true);

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    const int col = mgr.m_fixtures_tree->usesColumn();
    QTreeWidgetItem *row = groupRow(mgr, g->id());
    QVERIFY(row != nullptr);
    QCOMPARE(row->text(col), QString("13"));
    const QString tip = row->toolTip(col);
    QVERIFY2(tip.contains("Scenes (12)"), qPrintable(tip));
    QVERIFY(tip.contains("Scene 01"));
    QVERIFY(tip.contains("Scene 10"));
    QVERIFY(!tip.contains("Scene 11"));             // ten, then the rest as a number
    QVERIFY2(tip.contains("and 3 more"), qPrintable(tip));

    // A double-click on the count lists them all, by kind.
    int scenes = -1, kinds = -1;
    QTimer::singleShot(0, [&]() {
        QWidget *modal = QApplication::activeModalWidget();
        QVERIFY(modal != nullptr);
        QTreeWidget *list = modal->findChild<QTreeWidget *>("groupUsesList");
        QVERIFY(list != nullptr);
        kinds = list->topLevelItemCount();
        scenes = list->topLevelItem(0)->childCount();
        modal->close();
    });
    emit mgr.m_fixtures_tree->itemDoubleClicked(row, col);
    QCOMPARE(kinds, 2);                             // Scenes, Group master
    QCOMPARE(scenes, 12);
}

/* Bench R6.2 / R6.3 (build 6432), word for word: the Used tooltip's first
   line, an unused group's tooltip, and the window's title and heading. */
void FixtureManager_Test::benchTheUsedTooltipAndWindowSayTheirWords()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 1, "Dim");
    FixtureGroup *g = addGroup(m_doc, "Front", "Movers", fids);
    FixtureGroup *idle = addGroup(m_doc, "Idle", "Movers", addDimmers(m_doc, 1, 1, "Spare"));
    sceneOnGroup(m_doc, QString("Scene A"), g->id());
    sceneOnGroup(m_doc, QString("Scene B"), g->id());

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    const int col = mgr.m_fixtures_tree->usesColumn();
    QTreeWidgetItem *row = groupRow(mgr, g->id());
    QVERIFY(row != nullptr);
    QCOMPARE(row->text(col), QString("2"));
    QVERIFY2(row->toolTip(col).startsWith("Used in 2 place(s)\nScenes (2)"), qPrintable(row->toolTip(col)));
    QTreeWidgetItem *idleRow = groupRow(mgr, idle->id());
    QVERIFY(idleRow != nullptr);
    QCOMPARE(idleRow->toolTip(col), QString("Not used anywhere in the show"));

    QString title, heading;
    auto grab = [&]() {
        QWidget *modal = QApplication::activeModalWidget();
        if (modal == nullptr)
            return;
        title = modal->windowTitle();
        for (QLabel *l : modal->findChildren<QLabel *>())
            if (heading.isEmpty() && !l->text().isEmpty())
                heading = l->text();
        modal->close();
    };
    QTimer::singleShot(0, grab);
    emit mgr.m_fixtures_tree->itemDoubleClicked(row, col);
    QCOMPARE(title, QString("Where Front is used"));
    QCOMPARE(heading, QString("Used in 2 place(s):"));
    title.clear();
    heading.clear();
    QTimer::singleShot(0, grab);
    emit mgr.m_fixtures_tree->itemDoubleClicked(idleRow, col);
    QCOMPARE(title, QString("Where Idle is used"));
    QCOMPARE(heading, QString("Not used anywhere in the show."));
}

void FixtureManager_Test::theUsedColumnFollowsADeletedScene()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 1, "Dim");
    FixtureGroup *g = addGroup(m_doc, "Front", "Movers", fids);
    Scene *a = sceneOnGroup(m_doc, "A", g->id());
    sceneOnGroup(m_doc, "B", g->id());

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    const int col = mgr.m_fixtures_tree->usesColumn();
    QCOMPARE(groupRow(mgr, g->id())->text(col), QString("2"));
    QVERIFY(m_doc->deleteFunction(a->id()));
    QTRY_COMPARE(groupRow(mgr, g->id())->text(col), QString("1"));
    // A scene added meanwhile shows too.
    sceneOnGroup(m_doc, "C", g->id());
    QTRY_COMPARE(groupRow(mgr, g->id())->text(col), QString("2"));
    // And while the tab is hidden the row is brought up to date as it shows.
    mgr.hide();
    sceneOnGroup(m_doc, "D", g->id());
    QTest::qWait(300);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    QTRY_COMPARE(groupRow(mgr, g->id())->text(col), QString("3"));
}

void FixtureManager_Test::usedColumnShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    shotUseDarkTheme();
    const QList<quint32> fids = addDimmers(m_doc, 8, 1, "Dim");
    FixtureGroup *front = addGroup(m_doc, "Front Wash", "Movers", fids.mid(0, 2));
    addGroup(m_doc, "Back Wash", "Movers", fids.mid(2, 2));
    FixtureGroup *spots = addGroup(m_doc, "Spots", "Specials", fids.mid(4, 2));
    addGroup(m_doc, "Old Test Group", "Specials", fids.mid(6, 2));
    for (int i = 1; i <= 4; ++i)
        sceneOnGroup(m_doc, QString("Front %1").arg(i), front->id());
    sceneOnGroup(m_doc, "Spot Look", spots->id());
    spots->setMaster(true);

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    mgr.m_fixtures_tree->expandAll();
    QDir().mkpath(dir);
    const QString name = qEnvironmentVariable("QLC_SHOT_NAME", "fixtures-used");
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        mgr.resize(sz);
        QTest::qWait(60);
        mgr.grab().save(QString("%1/%2-%3x%4.png").arg(dir, name).arg(sz.width()).arg(sz.height()));
    }
}

/* ⌘N in Fixtures is a fixture, whatever row is selected; not in Operate. */
void FixtureManager_Test::newHereIsAddFixture()
{
    const QList<quint32> fids = addDimmers(m_doc, 3, 1, "Dim");
    FixtureGroup *front = addGroup(m_doc, "Front", "Movers", fids.mid(0, 2));
    FixtureManager mgr(nullptr, m_doc);
    // Shown beside Add Fixture…; the key itself is the app's.
    QCOMPARE(mgr.m_addAction->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_N));
    QCOMPARE(mgr.m_addAction->shortcutContext(), Qt::WidgetShortcut);
    QCOMPARE(mgr.newHereLabel(), QString::fromUtf8("New Fixture\u2026"));
    mgr.m_fixtures_tree->setCurrentItem(groupRow(mgr, front->id()));
    QCOMPARE(mgr.newHereLabel(), QString::fromUtf8("New Fixture\u2026"));
    // It is Add Fixture… itself (without its dialog here).
    mgr.m_addAction->disconnect(&mgr);
    QSignalSpy add(mgr.m_addAction, &QAction::triggered);
    mgr.newHere();
    QCOMPARE(add.count(), 1);
    mgr.m_addAction->setEnabled(false);
    QCOMPARE(mgr.newHereLabel(), QString());
}

/* Duplicate, a new group and a group renamed in its editor: each one step
   on the rig's history (⌘Z on Fixtures), and ⇧⌘Z does it again. */
/* Groups sit under Fixture Groups and its folders, never at the top, where
   the row used to be looked for: it stayed, and clicking it showed the page
   of the group open before (review of 0.7, 2026-12-29). */
void FixtureManager_Test::deletingAGroupRemovesItsRow()
{
    const QList<quint32> fids = addDimmers(m_doc, 4, 1, "Wash");
    FixtureGroup *front = addGroup(m_doc, "Front", "Movers/Truss", { fids[0], fids[1] });
    FixtureGroup *back = addGroup(m_doc, "Back", QString(), { fids[2], fids[3] });
    FixtureManager mgr(nullptr, m_doc);
    for (quint32 gid : { front->id(), back->id() })
    {
        QTreeWidgetItem *row = groupRow(mgr, gid);
        QVERIFY(row != nullptr);
        mgr.m_fixtures_tree->setCurrentItem(row);
        row->setSelected(true);
        QVERIFY(mgr.m_groupEditor != nullptr);
        QVERIFY(m_doc->deleteFixtureGroup(gid));
        QCOMPARE(groupRow(mgr, gid), nullptr);
        QVERIFY(mgr.m_groupEditor == nullptr || mgr.m_groupEditorId != gid);
    }
    // The lights are still there.
    for (quint32 fid : fids)
        QVERIFY(mgr.m_fixtures_tree->fixtureItem(fid) != nullptr);
}

void FixtureManager_Test::theDeleteQuestionNamesWhatUsesIt()
{
    const QList<quint32> fids = addDimmers(m_doc, 3, 1, "Tower");
    FixtureGroup *towers = addGroup(m_doc, "Towers", QString(), fids);
    FixtureGroup *spare = addGroup(m_doc, "Spare", QString(), { fids[0] });
    ShowTreeController *st = m_doc->showTree();
    const quint32 pid = st->addProduction("Show");
    const quint32 cue = st->addCue(st->addCueList(pid, QStringLiteral("Main")), -1, "Sunrise");
    ShowTree::Target on;
    on.groups << towers->id();
    QVERIFY(st->addLayer(cue, on) != ShowTree::invalidId());

    QCOMPARE(RigDelete::question(m_doc, {}, { towers->id() }), QString("Delete the fixture group “Towers”?"));
    const QString group = RigDelete::details(m_doc, {}, { towers->id() });
    QVERIFY2(group.contains("Sunrise") && group.contains("Its fixtures stay in the show.")
             && group.contains("Undo brings it back."), qPrintable(group));

    // A light is in the cue by its group.
    QCOMPARE(RigDelete::question(m_doc, { fids[1] }, {}), QString("Delete the fixture “Tower 2” from the show?"));
    const QString light = RigDelete::details(m_doc, { fids[1] }, {});
    QVERIFY2(light.contains("Sunrise"), qPrintable(light));

    QCOMPARE(RigDelete::question(m_doc, fids, { towers->id(), spare->id() }),
             QString("Delete 2 fixture groups and 3 fixtures from the show?"));
    const QString both = RigDelete::details(m_doc, fids, { towers->id(), spare->id() });
    QVERIFY2(both.contains("Towers, Spare") && both.contains("Tower 1, Tower 2, Tower 3")
             && both.contains("Undo brings them back."), qPrintable(both));

    const QString unused = RigDelete::details(m_doc, {}, { spare->id() });
    QVERIFY2(unused.contains("No cue uses it."), qPrintable(unused));
}

void FixtureManager_Test::deletingIsOneUndoStepOnBothHistories()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 1, "Tower");
    const quint32 fid = fids.first();
    FixtureGroup *towers = addGroup(m_doc, "Towers", "Movers", fids);
    const quint32 gid = towers->id();
    Scene *scene = new Scene(m_doc);
    scene->setValue(fid, 0, 200);
    m_doc->addFunction(scene);

    QWidget parent;
    Monitor mon(&parent, m_doc);
    FixtureManager mgr(nullptr, m_doc);
    m_doc->monitorProperties()->setFixturePosition(fid, 0, 0, QVector3D(1000, 2000, 0));
    mon.refreshFixturesOnPlot();
    const QByteArray rig = mon.rigSnapshot();
    const quint32 address = m_doc->fixture(fid)->address();

    auto whole = [&]() {
        QVERIFY(m_doc->fixture(fid) != nullptr);
        QCOMPARE(m_doc->fixture(fid)->address(), address);
        QVERIFY(m_doc->fixtureGroup(gid) != nullptr);
        QCOMPARE(m_doc->fixtureGroup(gid)->fixtureList().size(), 2);
        QCOMPARE(int(scene->value(fid, 0)), 200);
        QCOMPARE(mon.rigSnapshot(), rig);
        QVERIFY(groupRow(mgr, gid) != nullptr);
    };
    auto gone = [&]() {
        QVERIFY(m_doc->fixture(fid) == nullptr);
        QVERIFY(m_doc->fixtureGroup(gid) == nullptr);
        QVERIFY(groupRow(mgr, gid) == nullptr);
        QCOMPARE(scene->values().size(), 0);
    };

    // On Fixtures and in the Lighting Studio.
    QVERIFY(RigDelete::run(m_doc, { fid }, { gid }));
    gone();
    if (QTest::currentTestFailed())
        return;
    QVERIFY(mon.canUndo());
    mon.undo();
    whole();
    if (QTest::currentTestFailed())
        return;
    QVERIFY2(!m_doc->paletteOps()->canUndo(), "undone on Fixtures, it is still a step in the Show Tree");
    mon.redo();
    gone();
    if (QTest::currentTestFailed())
        return;
    mon.undo();
    whole();
    if (QTest::currentTestFailed())
        return;

    // In the Show Tree and Build: the rig's history knows it is done with.
    QVERIFY(RigDelete::run(m_doc, { fid }, { gid }));
    QVERIFY(m_doc->paletteOps()->canUndo());
    m_doc->paletteOps()->undo();
    whole();
    if (QTest::currentTestFailed())
        return;
    mon.undo();
    whole();
    if (QTest::currentTestFailed())
        return;
    m_doc->paletteOps()->redo();
    gone();
    if (QTest::currentTestFailed())
        return;
    m_doc->paletteOps()->undo();
    whole();
}

void FixtureManager_Test::returnToInventoryIsAnUndoStep()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 3, "Wash");
    const quint32 address = m_doc->fixture(fids[1])->address();
    QWidget parent;
    Monitor mon(&parent, m_doc);
    FixtureManager mgr(nullptr, m_doc);
    QTimer::singleShot(0, []() {
        QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
        QVERIFY(box != nullptr && box->button(QMessageBox::Yes) != nullptr);
        box->button(QMessageBox::Yes)->click();
    });
    mgr.returnToInventory(fids);
    QVERIFY(!m_doc->fixture(fids[0])->isPatched() && !m_doc->fixture(fids[1])->isPatched());
    QVERIFY(mon.canUndo());
    mon.undo();
    QVERIFY(m_doc->fixture(fids[0])->isPatched() && m_doc->fixture(fids[1])->isPatched());
    QCOMPARE(m_doc->fixture(fids[1])->address(), address);
}

void FixtureManager_Test::duplicateNewGroupAndRenameAreUndoSteps()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 1, "Wash");
    FixtureGroup *front = addGroup(m_doc, "Front", "Movers", fids);
    const int fixturesBefore = m_doc->fixtures().count();
    const int groupsBefore = m_doc->fixtureGroups().count();

    QWidget parent;
    Monitor mon(&parent, m_doc);
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    QVERIFY(!mon.canUndo());
    QShortcut *redoKey = mgr.findChild<QShortcut *>("fmRedo");
    QVERIFY(redoKey != nullptr);
    QCOMPARE(redoKey->key(), QKeySequence(QKeySequence::Redo));

    auto shots = [](QWidget *w, const QString &prefix) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        const QSize was = w->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            w->resize(sz);
            QTest::qWait(50);
            w->grab().save(QString("%1/%2-%3x%4.png").arg(dir, prefix).arg(sz.width()).arg(sz.height()));
        }
        w->resize(was);
        QTest::qWait(20);
    };

    // Duplicate a fixture and the group: one step takes both copies away.
    const QList<quint32> made = mgr.duplicate({ fids.first() }, { front->id() });
    QCOMPARE(made.size(), 1);
    shots(&mgr, "fixtures-undo-duplicated");
    const quint32 copy = made.first();
    const QString copyName = m_doc->fixture(copy)->name();
    QCOMPARE(m_doc->fixtures().count(), fixturesBefore + 1);
    QCOMPARE(m_doc->fixtureGroups().count(), groupsBefore + 1);
    quint32 groupCopy = FixtureGroup::invalidId();
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->id() != front->id())
            groupCopy = g->id();
    QVERIFY(groupCopy != FixtureGroup::invalidId());
    QVERIFY(mon.canUndo());
    mon.undo();
    QCOMPARE(m_doc->fixtures().count(), fixturesBefore);
    QCOMPARE(m_doc->fixtureGroups().count(), groupsBefore);
    QVERIFY(m_doc->fixture(copy) == nullptr);
    QVERIFY(mgr.m_fixtures_tree->fixtureItem(copy) == nullptr);
    shots(&mgr, "fixtures-undo-undone");
    // ⇧⌘Z: back, the same fixture and group (ids, name, path).
    QVERIFY(mon.canRedo());
    mon.redo();
    QVERIFY(m_doc->fixture(copy) != nullptr);
    QCOMPARE(m_doc->fixture(copy)->name(), copyName);
    QVERIFY(!m_doc->fixture(copy)->isPatched());
    QVERIFY(m_doc->fixtureGroup(groupCopy) != nullptr);
    QCOMPARE(m_doc->fixtureGroup(groupCopy)->path(), QString("Movers"));
    QCOMPARE(m_doc->fixtureGroup(groupCopy)->fixtureList().size(), fids.size());
    QVERIFY(mgr.m_fixtures_tree->fixtureItem(copy) != nullptr);
    shots(&mgr, "fixtures-undo-redone");
    QVERIFY(!mon.canRedo());
    mon.undo();
    QCOMPARE(m_doc->fixtures().count(), fixturesBefore);
    QCOMPARE(m_doc->fixtureGroups().count(), groupsBefore);

    // A new group, as New Group… makes it: one step, done again by redo.
    FixtureGroup *fresh = new FixtureGroup(m_doc);
    fresh->setName("New Group");
    fresh->setSize(QSize(4, 4));
    fresh->setPath("Movers");
    QVERIFY(m_doc->addFixtureGroup(fresh));
    const quint32 gid = fresh->id();
    FixtureManager::recordMade(m_doc, QList<quint32>(), { gid });
    mgr.updateView();
    QTreeWidgetItem *row = groupRow(mgr, gid);
    QVERIFY(row != nullptr);
    mgr.m_fixtures_tree->clearSelection();
    mgr.m_fixtures_tree->setCurrentItem(row);
    // Its name typed in the editor and the field left: a step of its own.
    QVERIFY(mgr.m_groupEditor != nullptr);
    QLineEdit *name = mgr.m_groupEditor->findChild<QLineEdit *>("m_nameEdit");
    QVERIFY(name != nullptr);
    name->selectAll();
    QTest::keyClicks(name, "Truss");
    QCOMPARE(m_doc->fixtureGroup(gid)->name(), QString("Truss"));
    QTest::keyClick(name, Qt::Key_Return);
    mon.undo();                                    // the rename
    QVERIFY(m_doc->fixtureGroup(gid) != nullptr);
    QCOMPARE(m_doc->fixtureGroup(gid)->name(), QString("New Group"));
    mon.undo();                                    // the group
    QVERIFY(m_doc->fixtureGroup(gid) == nullptr);
    QCOMPARE(m_doc->fixtureGroups().count(), groupsBefore);
    mon.redo();                                    // the group again
    QVERIFY(m_doc->fixtureGroup(gid) != nullptr);
    QCOMPARE(m_doc->fixtureGroup(gid)->name(), QString("New Group"));
    QCOMPARE(m_doc->fixtureGroup(gid)->path(), QString("Movers"));
    mon.redo();                                    // and its name
    QCOMPARE(m_doc->fixtureGroup(gid)->name(), QString("Truss"));
    QVERIFY(!mon.canRedo());

    // A new edit after an undo: nothing left to redo.
    mon.undo();
    QVERIFY(mon.canRedo());
    FixtureManager::recordGroupRename(m_doc, front->id(), front->name());   // unchanged: no step
    QVERIFY(mon.canRedo());
    front->setName("Back");
    FixtureManager::recordGroupRename(m_doc, front->id(), "Front");
    QVERIFY(!mon.canRedo());
    mon.undo();
    QCOMPARE(front->name(), QString("Front"));
}

/* Train 053n review: a duplicate's undo did nothing in Operate but was used
   up (moved to redo), so the copies could no longer be undone; and the rig's
   history outlived the show, so ⌘Z or ⇧⌘Z in the next show deleted or put
   back fixtures by the old show's ids. */
void FixtureManager_Test::rigHistoryWaitsForDesignAndEndsWithTheShow()
{
    const QList<quint32> fids = addDimmers(m_doc, 2, 1, "Wash");
    const int fixturesBefore = m_doc->fixtures().count();

    QWidget parent;
    Monitor mon(&parent, m_doc);
    FixtureManager mgr(nullptr, m_doc);

    const QList<quint32> made = mgr.duplicate({ fids.first() }, {});
    QCOMPARE(made.size(), 1);
    QVERIFY(mon.canUndo());

    // Operate: ⌘Z leaves the step where it is.
    m_doc->setMode(Doc::Operate);
    mon.undo();
    QVERIFY(m_doc->fixture(made.first()) != nullptr);
    QVERIFY(mon.canUndo());
    QVERIFY(!mon.canRedo());
    m_doc->setMode(Doc::Design);
    mon.undo();
    QVERIFY(m_doc->fixture(made.first()) == nullptr);
    QCOMPARE(m_doc->fixtures().count(), fixturesBefore);
    QVERIFY(mon.canRedo());
    // ⇧⌘Z waits for Design too.
    m_doc->setMode(Doc::Operate);
    mon.redo();
    QVERIFY(m_doc->fixture(made.first()) == nullptr);
    QVERIFY(mon.canRedo());
    m_doc->setMode(Doc::Design);
    mon.redo();
    QVERIFY(m_doc->fixture(made.first()) != nullptr);

    // A new show: nothing of the old one to undo or redo.
    mon.undo();
    QVERIFY(mon.canRedo());
    m_doc->clearContents();
    QVERIFY(!mon.canUndo());
    QVERIFY(!mon.canRedo());
    const QList<quint32> next = addDimmers(m_doc, 2, 1, "Spot");
    QVERIFY(!next.isEmpty());
    mon.redo();
    QCOMPARE(m_doc->fixtures().count(), next.size());
    mon.undo();
    QCOMPARE(m_doc->fixtures().count(), next.size());
}

void FixtureManager_Test::outputRulesForFixturesAndGroups()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> three = addDimmers(m_doc, 3, 1, "Circuit");
    QCOMPARE(three.size(), 3);
    FixtureGroup *house = addGroup(m_doc, "House", QString(), { three[0], three[1] });
    m_doc->fixture(three[0])->setOutputRules(Fixture::Switch);

    // A group's members, mixed: Switch partly checked and left as each has
    // it; Blackout ticked for all.
    {
        OutputRulesDialog dlg(m_doc, OutputRulesDialog::collect(m_doc, { house->id() }, {}));
        QCheckBox *sw = dlg.box(Fixture::Switch);
        QCheckBox *bo = dlg.box(Fixture::ExemptBlackout);
        QVERIFY(sw != nullptr && bo != nullptr);
        QCOMPARE(sw->checkState(), Qt::PartiallyChecked);
        QCOMPARE(bo->checkState(), Qt::Unchecked);
        bo->setChecked(true);
        QVERIFY(dlg.apply());
        QCOMPARE(m_doc->fixture(three[0])->outputRules(), Fixture::Switch | Fixture::ExemptBlackout);
        QCOMPARE(m_doc->fixture(three[1])->outputRules(), Fixture::OutputRules(Fixture::ExemptBlackout));
        QCOMPARE(m_doc->fixture(three[2])->outputRules(), Fixture::OutputRules());
    }
    {
        OutputRulesDialog dlg(m_doc, OutputRulesDialog::collect(m_doc, { house->id() }, {}));
        QCOMPARE(dlg.box(Fixture::ExemptBlackout)->checkState(), Qt::Checked);
        dlg.box(Fixture::Switch)->setCheckState(Qt::Checked);
        QVERIFY(dlg.apply());
        QVERIFY(m_doc->fixture(three[1])->outputRules() & Fixture::Switch);
        QVERIFY(dlg.apply() == false);      // nothing more to change
    }

    // The Fixture Manager offers it for a fixture and for a group, and the
    // fixture's row says what it has.
    FixtureManager mgr(nullptr, m_doc);
    selectOnly(mgr.m_fixtures_tree, { fixtureRow(mgr, three[2]) });
    QVERIFY2(contextMenuTree(mgr).contains("Output Rules…"), "offered for a fixture");
    selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, house->id()) });
    QVERIFY2(contextMenuTree(mgr).contains("Output Rules…"), "offered for a group");

    driveDialog([](QWidget *w) {
        QCheckBox *gm = w->findChild<QCheckBox *>("outputRuleGrandMaster");
        if (gm == nullptr)
            return false;
        gm->setChecked(true);
        return true;
    });
    QVERIFY(OutputRulesDialog::edit(nullptr, m_doc, {}, { three[2] }));
    QCOMPARE(m_doc->fixture(three[2])->outputRules(), Fixture::OutputRules(Fixture::ExemptGrandMaster));
    mgr.updateView();
    QTreeWidgetItem *row = fixtureRow(mgr, three[2]);
    QVERIFY(row != nullptr);
    QVERIFY2(row->toolTip(KColumnName).contains("Grand Master"), qPrintable(row->toolTip(KColumnName)));
    QVERIFY(fixtureRow(mgr, three[0])->toolTip(KColumnName).contains("Blackout"));

    // Build's Groups & fixtures offers it too.
    FixtureGroupSource src(m_doc);
    src.reload();
    QTreeWidgetItem *grp = src.groupItemById(house->id());
    QVERIFY(grp != nullptr);
    src.clearSelection();
    grp->setSelected(true);
    QStringList texts;
    QTimer::singleShot(0, [&texts]() {
        if (QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
        {
            foreach (QAction *a, m->actions())
                texts << a->text();
            m->close();
        }
    });
    src.slotContextMenu(src.visualItemRect(grp).center());
    QVERIFY2(texts.contains("Output Rules…"), qPrintable(texts.join(" | ")));
}

/* 0.5.1: a 95-universe, 2,800-fixture show never finished opening on
   Windows. Each list that follows the show rebuilt itself once per fixture
   (or group) the load added -- Build's Groups & fixtures and the plot's
   Inventory on every fixtureAdded, the Fixture Manager's tree re-sorting the
   whole tree for every fixture row -- O(n^2). Counted, not timed: a show
   read rebuilds each of them a bounded number of times, however big. */
void FixtureManager_Test::aShowLoadBuildsEachListOnce()
{
    const int universes = 4;
    const int perUniverse = 40;
    const int fixtures = universes * perUniverse;

    QByteArray xml;
    {
        Doc src(this);
        for (int u = 0; u < universes; u++)
            QVERIFY(src.inputOutputMap()->addUniverse());
        QList<quint32> ids;
        for (int i = 0; i < fixtures; i++)
        {
            Fixture *fxi = new Fixture(&src);
            fxi->setName(QString("Par %1").arg(i + 1, 3, 10, QChar('0')));
            fxi->setChannels(4);
            fxi->setUniverse(quint32(i / perUniverse));
            // Patched back to front: the list's order is its sort, not the file's.
            fxi->setAddress(quint32((perUniverse - 1 - i % perUniverse) * 4));
            QVERIFY(src.addFixture(fxi));
            ids << fxi->id();
        }
        for (int g = 0; g < 8; g++)
        {
            FixtureGroup *grp = new FixtureGroup(&src);
            grp->setName(QString("Group %1").arg(g));
            QVERIFY(src.addFixtureGroup(grp));
            for (int i = g; i < fixtures; i += 8)
                grp->assignFixture(ids.at(i));
        }
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        QVERIFY(src.saveXML(&w));
        w.writeEndDocument();
    }

    // Before the lists: they tell of themselves as they go, too.
    int groupRebuilds = 0, inventoryRebuilds = 0, managerSorts = 0;
    FixtureManager mgr(nullptr, m_doc);
    FixtureGroupSource groups(m_doc);
    MonitorInventoryPanel inventory(m_doc, nullptr);

    connect(groups.model(), &QAbstractItemModel::modelReset, this, [&]() { groupRebuilds++; });
    connect(inventory.m_tree->model(), &QAbstractItemModel::modelReset,
            this, [&]() { inventoryRebuilds++; });
    connect(mgr.m_fixtures_tree->model(), &QAbstractItemModel::layoutChanged,
            this, [&]() { managerSorts++; });

    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(m_doc->loadXML(r));
    QCoreApplication::processEvents();

    QCOMPARE(m_doc->fixtures().size(), fixtures);
    QCOMPARE(m_doc->fixtureGroups().size(), 8);
    // Old code: one each per fixture (and per group): 160+.
    QVERIFY2(groupRebuilds <= 2, qPrintable(QString::number(groupRebuilds)));
    QVERIFY2(inventoryRebuilds <= 2, qPrintable(QString::number(inventoryRebuilds)));
    QVERIFY2(managerSorts <= 4, qPrintable(QString::number(managerSorts)));

    // And each list shows the whole show once it is read.
    int groupRows = 0;
    for (QTreeWidgetItemIterator it(&groups); *it; ++it)
        if ((*it)->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::GroupNode)
            groupRows++;
    QCOMPARE(groupRows, 8);
    QCOMPARE(mgr.m_fixtures_tree->fixturesCount(), fixtures);
    // Sorted by address, as before: universe 1's rows run Par 040 .. Par 001.
    QTreeWidgetItem *uni1 = nullptr;
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it; ++it)
        if ((*it)->data(KColumnName, PROP_UNIVERSE).isValid()
            && (*it)->data(KColumnName, PROP_UNIVERSE).toUInt() == 0)
            uni1 = *it;
    QVERIFY(uni1 != nullptr);
    QCOMPARE(uni1->childCount(), perUniverse);
    QCOMPARE(uni1->child(0)->text(KColumnName), QString("Par 040"));
    QCOMPARE(uni1->child(perUniverse - 1)->text(KColumnName), QString("Par 001"));
}

void FixtureManager_Test::theGroupMenuKeepsOneActionPerGroup()
{
    for (int i = 0; i < 3; i++)
    {
        FixtureGroup *grp = new FixtureGroup(m_doc);
        grp->setName(QString("Group %1").arg(i));
        QVERIFY(m_doc->addFixtureGroup(grp));
    }
    FixtureManager mgr(nullptr, m_doc);
    mgr.updateGroupMenu();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(mgr.m_groupMenu != nullptr);
    // New Fixture Group from Selection…, a separator and the three groups
    const int perRefresh = 3 + 2;
    QCOMPARE(mgr.m_groupMenu->actions().size(), perRefresh);
    QCOMPARE(mgr.m_groupMenu->actions().first()->text(), ContextMenus::createGroupFromSelectionText());
    // the menu's own menuAction() is a child too: count what a refresh adds
    const qsizetype once = mgr.m_groupMenu->findChildren<QAction *>(Qt::FindDirectChildrenOnly).size();
    for (int i = 0; i < 5; i++)
        mgr.updateGroupMenu();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCOMPARE(mgr.m_groupMenu->actions().size(), perRefresh);
    QCOMPARE(mgr.m_groupMenu->findChildren<QAction *>(Qt::FindDirectChildrenOnly).size(), once);
}

void FixtureManager_Test::returnInAGroupsSizeIsNoEdit()
{
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Bars");
    grp->setSize(QSize(4, 2));
    QVERIFY(m_doc->addFixtureGroup(grp));
    FixtureGroupEditor ed(grp, m_doc, nullptr);
    ed.show();
    m_doc->resetModified();

    for (QSpinBox *box : { ed.m_xSpin, ed.m_ySpin })
        QTest::keyClick(box, Qt::Key_Return);
    QVERIFY(!m_doc->isModified());
    QCOMPARE(grp->size(), QSize(4, 2));

    ed.m_xSpin->selectAll();
    QTest::keyClicks(ed.m_xSpin, "5");
    QTest::keyClick(ed.m_ySpin, Qt::Key_Up);
    QCOMPARE(grp->size(), QSize(5, 3));
    QVERIFY(m_doc->isModified());
}

QTEST_MAIN(FixtureManager_Test)

namespace
{
/* A definition of its own with a .qxf, in @p doc's cache (which owns it), and
 * @p count fixtures on it. */
QList<quint32> addFixturesOfDef(Doc *doc, const QString &model, int count)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(model);
    def->setType(QLCFixtureDef::MovingHead);
    def->setDefinitionSourceFile(QStringLiteral("/nonexistent/Test-%1.qxf").arg(model));
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("1ch"));
    QLCChannel *ch = new QLCChannel();
    ch->setName(QStringLiteral("Dimmer"));
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);

    QList<quint32> ids;
    for (int i = 0; i < count; i++)
    {
        Fixture *f = new Fixture(doc);
        f->setName(QStringLiteral("%1 %2").arg(model).arg(i + 1));
        f->setFixtureDefinition(def, mode);
        f->setAddress(quint32(400 + doc->fixtures().size()));
        if (!doc->addFixture(f))
            return QList<quint32>();
        ids << f->id();
    }
    return ids;
}
} // namespace

void FixtureManager_Test::editDefinitionForFixturesSharingOne()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> spots = addFixturesOfDef(m_doc, "Spot", 2);
    const QList<quint32> washes = addFixturesOfDef(m_doc, "Wash", 1);
    QCOMPARE(spots.size(), 2);
    QCOMPARE(washes.size(), 1);
    FixtureGroup *spotGroup = addGroup(m_doc, "Spots", QString(), spots);
    FixtureGroup *mixedGroup = addGroup(m_doc, "Mixed", QString(), { spots[0], washes[0] });

    QCOMPARE(FixtureManager::sharedDefinitionSourceFile(m_doc, spots),
             QStringLiteral("/nonexistent/Test-Spot.qxf"));
    int defs = 0;
    QVERIFY(FixtureManager::sharedDefinitionSourceFile(m_doc, { spots[0], washes[0] }, &defs).isEmpty());
    QCOMPARE(defs, 2);

    FixtureManager mgr(nullptr, m_doc);
    // Offered where they share one, greyed with the reason where they don't.
    struct Seen { bool enabled = false; QString tip; };
    auto look = [&mgr]() {
        Seen out;
        QTimer poll;
        poll.setInterval(10);
        QObject::connect(&poll, &QTimer::timeout, [&]() {
            QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (m == nullptr)
                return;
            poll.stop();
            if (QAction *a = m->findChild<QAction *>("editFixtureDefinitionAction"))
                out = Seen { a->isEnabled(), a->toolTip() };
            m->close();
        });
        poll.start();
        mgr.slotContextMenuRequested(
            mgr.m_fixtures_tree->visualItemRect(mgr.m_fixtures_tree->selectedItems().first()).center());
        return out;
    };

    selectOnly(mgr.m_fixtures_tree, { fixtureRow(mgr, spots[0]) });
    QVERIFY(look().enabled);
    selectOnly(mgr.m_fixtures_tree, { fixtureRow(mgr, spots[0]), fixtureRow(mgr, spots[1]) });
    QVERIFY(look().enabled);
    selectOnly(mgr.m_fixtures_tree, { fixtureRow(mgr, spots[0]), fixtureRow(mgr, washes[0]) });
    QVERIFY(!look().enabled);
    QCOMPARE(look().tip, QString("Select fixtures of one type: these are 2 types"));

    // A group's lights the same.
    selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, spotGroup->id()) });
    QVERIFY(look().enabled);
    selectOnly(mgr.m_fixtures_tree, { groupRow(mgr, mixedGroup->id()) });
    QVERIFY(!look().enabled);
}

void FixtureManager_Test::stageLookIsOfferedInOperate()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> two = addDimmers(m_doc, 2, 1, "Look");
    QCOMPARE(two.size(), 2);
    FixtureManager mgr(nullptr, m_doc);
    m_doc->setMode(Doc::Operate);
    selectOnly(mgr.m_fixtures_tree, { fixtureRow(mgr, two[0]), fixtureRow(mgr, two[1]) });
    const QStringList texts = contextMenuTree(mgr);
    m_doc->setMode(Doc::Design);
    QVERIFY2(texts.contains("2 Fixtures ▸ Plot Symbol"), qPrintable(texts.join(" | ")));
    QVERIFY2(!texts.filter(QStringLiteral("2 Fixtures ▸ Plot Symbol ▸ ")).isEmpty(), qPrintable(texts.join(" | ")));
}

void FixtureManager_Test::stageLookMenuHasAScenerySectionWithCurtain()
{
    const QList<quint32> one = addDimmers(m_doc, 1, 1, "Relay");
    QCOMPARE(one.size(), 1);
    Fixture *fx = m_doc->fixture(one.first());
    QVERIFY(fx != nullptr);

    QMenu menu;
    FixtureManager::fillStageLookMenu(&menu, m_doc, one);
    // Its own section, last, after the practicals.
    const QList<QAction *> acts = menu.actions();
    int scenery = -1, curtain = -1, practicals = -1;
    for (int i = 0; i < acts.size(); ++i)
    {
        if (acts.at(i)->isSeparator() && acts.at(i)->text() == "Scenery")
            scenery = i;
        if (acts.at(i)->isSeparator() && acts.at(i)->text() == "Practicals")
            practicals = i;
        if (acts.at(i)->objectName() == "stageLook_Curtain")
            curtain = i;
    }
    QVERIFY(practicals >= 0);
    QVERIFY(scenery > practicals);
    QCOMPARE(curtain, scenery + 1);
    QCOMPARE(curtain, int(acts.size()) - 1);
    QCOMPARE(acts.at(curtain)->text(), QString("Curtain"));
    QVERIFY(!acts.at(curtain)->icon().isNull());
    // A dimmer's Auto is not a curtain.
    QVERIFY2(!acts.first()->text().contains("Curtain"), qPrintable(acts.first()->text()));

    acts.at(curtain)->trigger();
    QCOMPARE(fx->stageLook(), Fixture::CurtainLook);
    QMenu again;
    FixtureManager::fillStageLookMenu(&again, m_doc, one);
    QAction *checked = again.findChild<QAction *>("stageLook_Curtain");
    QVERIFY(checked != nullptr && checked->isChecked());
    // Still "Auto (...)" what it would be unmarked.
    QVERIFY2(!again.actions().first()->text().contains("Curtain"),
             qPrintable(again.actions().first()->text()));
    fx->setStageLook(Fixture::AutoLook);
}

void FixtureManager_Test::toolbarPropertiesEditsEverySelectedFixture()
{
    QVERIFY(m_doc->inputOutputMap()->addUniverse());
    const QList<quint32> two = addDimmers(m_doc, 2, 1, "Front");
    QCOMPARE(two.size(), 2);
    MonitorProperties *props = m_doc->monitorProperties();
    props->setFixturePosition(two[0], 0, 0, QVector3D(3000, 3000, 0));
    props->setFixturePosition(two[1], 0, 0, QVector3D(5000, 3000, 0));
    QWidget parent;
    Monitor mon(&parent, m_doc);                // as the app has it, a tab of its own
    QCOMPARE(Monitor::instance(), &mon);
    FixtureManager mgr(nullptr, m_doc);
    selectOnly(mgr.m_fixtures_tree, { fixtureRow(mgr, two[0]), fixtureRow(mgr, two[1]) });
    mgr.slotSelectionChanged();
    QVERIFY(mgr.m_propertiesAction->isEnabled());

    QString title;
    bool found = false;
    QTimer::singleShot(0, [&]() {
        QWidget *modal = modalOrFixtureEditor();
        if (modal == nullptr)
            return;
        title = modal->windowTitle();
        QDoubleSpinBox *down = modal->findChild<QDoubleSpinBox *>("fixtureAimDown");
        found = down != nullptr;
        if (down != nullptr)
            down->setValue(30.0);
        QDialogButtonBox *btns = modal->findChild<QDialogButtonBox *>();
        QPushButton *ok = btns != nullptr ? btns->button(QDialogButtonBox::Ok) : nullptr;
        if (ok != nullptr)
            ok->click();
        else
            modal->close();
    });
    mgr.m_propertiesAction->trigger();
    QVERIFY2(title.contains("2 fixtures"), qPrintable(title));
    QVERIFY(found);
    QCOMPARE(props->fixtureRigProps(two[0]).aimDown, 30.0f);
    QCOMPARE(props->fixtureRigProps(two[1]).aimDown, 30.0f);
    QVERIFY(props->fixtureRigProps(two[0]).fixedAim && props->fixtureRigProps(two[1]).fixedAim);
}

void FixtureManager_Test::plotSymbolInOperateChangesOnlyThePicture()
{
    const QList<quint32> one = addDimmers(m_doc, 1, 1, "Practical");
    QCOMPARE(one.size(), 1);
    Fixture *fx = m_doc->fixture(one.first());
    QVERIFY(fx != nullptr);
    m_doc->monitorProperties()->setFixturePosition(fx->id(), 0, 0, QVector3D(3000, 3000, 0));
    QWidget parent;
    Monitor mon(&parent, m_doc);
    QVERIFY(!mon.canUndo());

    // The show playing: a scene holding the practical at 200.
    Scene *scene = new Scene(m_doc);
    scene->addFixture(fx->id());
    scene->setValue(SceneValue(fx->id(), 0, 200));
    QVERIFY(m_doc->addFunction(scene));
    m_doc->setMode(Doc::Operate);
    scene->start(m_doc->masterTimer(), FunctionParent::master());
    auto output = [this]() {
        for (int i = 0; i < 3; ++i)
            m_doc->masterTimer()->timerTick();
        QList<Universe *> unis = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : unis)
            u->processFaders();
        const QByteArray out = unis.first()->preGMValues().left(512);
        m_doc->inputOutputMap()->releaseUniverses(false);
        return out;
    };
    const QByteArray before = output();
    QCOMPARE(uchar(before.at(int(fx->address()))), uchar(200));

    QMenu menu;
    FixtureManager::fillStageLookMenu(&menu, m_doc, one);
    QAction *lantern = menu.findChild<QAction *>("stageLook_Lantern");
    QVERIFY(lantern != nullptr);
    lantern->trigger();
    QCOMPARE(fx->stageLook(), Fixture::LanternLook);
    QCOMPARE(m_doc->mode(), Doc::Operate);               // still playing the show
    QVERIFY(scene->isRunning());
    QCOMPARE(output(), before);                          // and its output untouched
    // A change to the plot: one Ctrl+Z step there puts the picture back.
    QVERIFY(mon.canUndo());
    mon.undo();
    QCOMPARE(fx->stageLook(), Fixture::AutoLook);
    QCOMPARE(output(), before);

    scene->stop(FunctionParent::master());
    m_doc->masterTimer()->timerTick();
    m_doc->setMode(Doc::Design);
}

namespace
{
/* The tree's top-level rows and whether each is open. */
QList<bool> openRows(FixtureManager &mgr)
{
    QList<bool> out;
    for (int i = 0; i < mgr.m_fixtures_tree->topLevelItemCount(); i++)
        out << mgr.m_fixtures_tree->topLevelItem(i)->isExpanded();
    return out;
}

QString viewState(FixtureManager &mgr, QTreeWidgetItem *it)
{
    const QRect r = it != nullptr ? mgr.m_fixtures_tree->visualItemRect(it) : QRect();
    return QString("rect %1,%2 %3x%4 viewport h %5 scroll %6/%7")
        .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())
        .arg(mgr.m_fixtures_tree->viewport()->height())
        .arg(mgr.m_fixtures_tree->verticalScrollBar()->value())
        .arg(mgr.m_fixtures_tree->verticalScrollBar()->maximum())
        + QString(" rows %1 open %2")
              .arg([&mgr]() { int n = 0; for (QTreeWidgetItemIterator i(mgr.m_fixtures_tree); *i; ++i) n++; return n; }())
              .arg([&mgr]() { QStringList o; for (bool b : openRows(mgr)) o << (b ? "1" : "0"); return o.join(""); }());
}

bool inView(FixtureManager &mgr, QTreeWidgetItem *it)
{
    if (it == nullptr)
        return false;
    const QRect r = mgr.m_fixtures_tree->visualItemRect(it);
    return !r.isEmpty() && mgr.m_fixtures_tree->viewport()->rect().intersects(r)
           && r.top() >= 0 && r.bottom() <= mgr.m_fixtures_tree->viewport()->height();
}

quint32 currentFixtureId(FixtureManager &mgr)
{
    QTreeWidgetItem *c = mgr.m_fixtures_tree->currentItem();
    return c != nullptr && c->data(KColumnName, PROP_ID).isValid()
           ? c->data(KColumnName, PROP_ID).toUInt() : Fixture::invalidId();
}
}

/* A tree of 60 fixtures scrolled to the middle: ⌘D, ⌘Z and ⇧⌘Z leave the
   scroll where it was (a row at most), the copy / the original is current and
   in view, and a folder closed stays closed. */
void FixtureManager_Test::duplicateAndUndoKeepTheViewAndSelectTheRow()
{
    /* Sixty staged fixtures: the copy of one lands beside it (a copy is
       unpatched, so it goes to the Inventory, where the original is). */
    QList<quint32> fids;
    for (int i = 0; i < 60; i++)
        fids << stagedDimmer(m_doc, QString("Par %1").arg(i, 2, 10, QChar('0')))->id();
    FixtureGroup *grp = addGroup(m_doc, "Front", "", fids.mid(0, 2));
    Q_UNUSED(grp);

    QWidget parent;
    Monitor mon(&parent, m_doc);
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(700, 420);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    FixtureTreeWidget *tree = mgr.m_fixtures_tree;
    // Every row open, so the 60 fixtures are rows; but one shut that a rebuild
    // would open by default.
    tree->expandAll();
    tree->doItemsLayout();
    QTreeWidgetItem *grpRoot = tree->topLevelItem(0);
    QVERIFY(grpRoot != nullptr);
    grpRoot->setExpanded(false);

    const quint32 orig = fids.at(30);
    QTreeWidgetItem *row = mgr.m_fixtures_tree->fixtureItem(orig);
    QVERIFY(row != nullptr);
    tree->clearSelection();
    tree->setCurrentItem(row);
    row->setSelected(true);
    tree->scrollToItem(row, QAbstractItemView::PositionAtCenter);
    QCoreApplication::processEvents();
    const int scrolled = tree->verticalScrollBar()->value();
    QVERIFY(scrolled > 0);
    QVERIFY(tree->visualItemRect(row).height() > 0);
    // One row, in the scroll bar's own unit (rows per item, else pixels).
    const int rowH = tree->verticalScrollMode() == QAbstractItemView::ScrollPerItem
                         ? 1 : tree->visualItemRect(row).height();
    // A real long list: far more rows than the view shows.
    QVERIFY2(tree->verticalScrollBar()->maximum() > 20 * rowH, qPrintable(viewState(mgr, row)));
    const QList<bool> open = openRows(mgr);
    auto steady = [&](const char *what) {
        QVERIFY2(qAbs(tree->verticalScrollBar()->value() - scrolled) <= rowH,
                 qPrintable(QString("%1: was %2, %3").arg(what).arg(scrolled).arg(viewState(mgr, tree->currentItem()))));
        QCOMPARE(openRows(mgr), open);
    };

    mgr.duplicateSelection();
    QCoreApplication::processEvents();
    const quint32 copy = currentFixtureId(mgr);
    QVERIFY(copy != orig && copy != Fixture::invalidId());
    QVERIFY(m_doc->fixture(copy) != nullptr);
    QVERIFY2(inView(mgr, tree->currentItem()), qPrintable(viewState(mgr, tree->currentItem())));
    steady("scroll after duplicate");

    mon.undo();
    QCoreApplication::processEvents();
    QVERIFY(m_doc->fixture(copy) == nullptr);
    QCOMPARE(currentFixtureId(mgr), orig);
    QVERIFY2(inView(mgr, tree->currentItem()), qPrintable(viewState(mgr, tree->currentItem())));
    steady("scroll after undo");

    mon.redo();
    QCoreApplication::processEvents();
    QCOMPARE(currentFixtureId(mgr), copy);      // the re-created one
    QVERIFY2(inView(mgr, tree->currentItem()), qPrintable(viewState(mgr, tree->currentItem())));
    steady("scroll after redo");
}

/* A group renamed, then undone: the group is current and in view, and the
   rebuild-free path leaves expansion alone. */
void FixtureManager_Test::renameUndoSelectsTheGroupAndKeepsExpansion()
{
    const QList<quint32> fids = addDimmers(m_doc, 60, 1, "Par");
    stagedDimmer(m_doc, "Staged");
    FixtureGroup *grp = addGroup(m_doc, "Front", "", fids.mid(0, 2));

    QWidget parent;
    Monitor mon(&parent, m_doc);
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(700, 420);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    FixtureTreeWidget *tree = mgr.m_fixtures_tree;

    QTreeWidgetItem *lowRow = tree->fixtureItem(fids.at(55));
    QVERIFY(lowRow != nullptr);
    tree->scrollToItem(lowRow, QAbstractItemView::PositionAtBottom);
    QCoreApplication::processEvents();
    const QList<bool> open = openRows(mgr);

    const QString before = grp->name();
    grp->setName("Back");
    FixtureManager::recordGroupRename(m_doc, grp->id(), before);
    mon.undo();
    QCoreApplication::processEvents();
    QCOMPARE(grp->name(), before);
    QTreeWidgetItem *cur = tree->currentItem();
    QVERIFY(cur != nullptr);
    QCOMPARE(cur->data(KColumnName, PROP_GROUP).toUInt(), grp->id());
    QVERIFY2(inView(mgr, cur), qPrintable(viewState(mgr, cur)));
    QCOMPARE(openRows(mgr), open);
    mon.redo();
    QCoreApplication::processEvents();
    QCOMPARE(grp->name(), QString("Back"));
    QCOMPARE(tree->currentItem()->data(KColumnName, PROP_GROUP).toUInt(), grp->id());
    QVERIFY2(inView(mgr, tree->currentItem()), qPrintable(viewState(mgr, tree->currentItem())));
}

void FixtureManager_Test::whatIsPickedSaysWhatToDoNext()
{
    QList<Fixture *> dims;
    for (int i = 0; i < 8; ++i)
        dims << stagedDimmer(m_doc, QString("Dimmer %1").arg(i + 1));
    addDimmers(m_doc, 2, 1, "Par");

    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1100, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    auto page = [&mgr]() { return mgr.findChild<QWidget *>("fixturesPicked"); };
    auto button = [&page](const char *name) {
        return page() != nullptr ? page()->findChild<QPushButton *>(name) : nullptr;
    };
    auto says = [&page]() {
        QStringList words;
        for (QLabel *l : page()->findChildren<QLabel *>())
            words << l->text();
        return words.join('|');
    };
    QTreeWidget *tree = mgr.m_fixtures_tree;

    // The model's folder in the Inventory: one row, eight lights.
    QTreeWidgetItem *model = rowWithRole(mgr, PROP_INVENTORY)->child(0)->child(0);
    tree->clearSelection();
    tree->setCurrentItem(model);
    QVERIFY(page() != nullptr && page()->isVisible());
    QVERIFY2(says().contains("8 × Dimmer, 4 ch"), qPrintable(says()));
    QVERIFY2(says().contains("No address yet: they wait in the Inventory."), qPrintable(says()));
    QPushButton *patch = button("pickedPatch");
    QVERIFY(patch != nullptr && patch->isVisible() && patch->isEnabled());
    // The very words of the menu.
    QCOMPARE(patch->text(), QString("Patch 8 Fixtures…"));
    QVERIFY(contextMenuTexts(mgr, model).contains(patch->text()));
    tree->setCurrentItem(model);
    QVERIFY(button("pickedPlace") != nullptr && button("pickedShow") == nullptr);
    QVERIFY(button("pickedGroup") != nullptr);

    // Pressed: those eight, and once they have addresses the page says that.
    int rows = -1;
    whenModal<PatchInventoryDialog>([&rows](PatchInventoryDialog *dlg) {
        rows = dlg->m_table->rowCount();
        dlg->accept();
    });
    button("pickedPatch")->click();
    QTRY_COMPARE(rows, 8);
    QTRY_VERIFY(dims.last()->isPatched());

    // Two fixtures by their own rows, one of them on the plot.
    m_doc->monitorProperties()->setFixturePosition(dims.at(0)->id(), 0, 0, QVector3D(1000, 1000, 0));
    tree->clearSelection();
    fixtureRow(mgr, dims.at(0)->id())->setSelected(true);
    fixtureRow(mgr, dims.at(1)->id())->setSelected(true);
    QTRY_VERIFY(page() != nullptr && says().contains("2 × Dimmer, 4 ch"));
    QVERIFY2(!says().contains("No address yet"), qPrintable(says()));
    QVERIFY(button("pickedShow") != nullptr && button("pickedPlace") == nullptr);
    if (!qEnvironmentVariable("QLC_SHOT_DIR").isEmpty())
        mgr.grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/fixtures-picked.png");

    // Operate: what changes the patch is greyed and says why; looking isn't.
    m_doc->setMode(Doc::Operate);
    QVERIFY(button("pickedPatch") != nullptr && !button("pickedPatch")->isEnabled());
    QCOMPARE(button("pickedPatch")->toolTip(), PatchLock::sentence());
    QVERIFY(!button("pickedGroup")->isEnabled());
    QVERIFY(button("pickedShow")->isEnabled());
    m_doc->setMode(Doc::Design);
    QVERIFY(button("pickedPatch")->isEnabled() && button("pickedGroup")->isEnabled());

    // Another kind beside them: how many of each, the count set off from the
    // model's name, which can begin with a number.
    for (Fixture *fx : m_doc->fixtures())
        if (fx->name().startsWith("Par"))
        {
            fixtureRow(mgr, fx->id())->setSelected(true);
            break;
        }
    QTRY_VERIFY(page() != nullptr && says().contains("3 fixtures"));
    QVERIFY2(says().contains("2 × Dimmer, 4 ch, 1 × "), qPrintable(says()));

    // One fixture: its own page, as before. None: what to pick.
    tree->clearSelection();
    tree->setCurrentItem(fixtureRow(mgr, dims.at(0)->id()));
    QVERIFY(page() == nullptr);
    tree->clearSelection();
    QVERIFY(page() == nullptr);
    QVERIFY(mgr.m_info != nullptr && mgr.m_info->toPlainText().contains("Nothing selected"));
}

void FixtureManager_Test::aGreyedAddSaysWhy()
{
    FixtureManager mgr(nullptr, m_doc);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    QToolButton *add = mgr.findChild<QToolButton *>("fixturesAdd");
    QVERIFY(add != nullptr && add->isEnabled());
    QCOMPARE(add->toolTip(), QString("Add fixtures to the show"));

    ShowLevel *level = ShowLevel::instance();
    const ShowLevel::Level was = level->level();
    auto back = qScopeGuard([level, was]() { level->setLevel(was); level->apply(); });
    level->setLevel(ShowLevel::Student);
    level->apply();
    QVERIFY(!add->isEnabled());
    QVERIFY2(add->toolTip().contains("Standard level") && add->toolTip().contains("View"), qPrintable(add->toolTip()));
    level->setLevel(was);
    level->apply();
    QVERIFY(add->isEnabled());
    QCOMPARE(add->toolTip(), QString("Add fixtures to the show"));

    m_doc->setMode(Doc::Operate);
    QVERIFY(!add->isEnabled());
    QCOMPARE(add->toolTip(), PatchLock::sentence());
    m_doc->setMode(Doc::Design);
    QVERIFY(add->isEnabled());
    QCOMPARE(add->toolTip(), QString("Add fixtures to the show"));
}

void FixtureManager_Test::operateLocksTheFixturesTab()
{
    addDimmers(m_doc, 3, 1, "Par");
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(900, 600);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    PatchLock *lock = PatchLock::of(&mgr);
    QVERIFY(lock != nullptr);
    const QString tip = PatchLock::sentence();
    QCOMPARE(tip, QString("Operate: the patch is locked. Design to change it"));

    // Design: no bar, nothing greyed by the lock.
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    QVERIFY(mgr.m_addAction->isEnabled());
    QVERIFY(mgr.m_addAction->toolTip() != tip);

    auto shots = [](QWidget *w, const QString &prefix) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        const QSize was = w->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            w->resize(sz);
            QTest::qWait(50);
            w->grab().save(QString("%1/%2-%3x%4.png").arg(dir, prefix).arg(sz.width()).arg(sz.height()));
        }
        w->resize(was);
        QTest::qWait(20);
    };
    shots(&mgr, "fixtures-design");
    m_doc->setMode(Doc::Operate);
    shots(&mgr, "fixtures-operate-locked");
    QVERIFY(lock->bar()->isVisibleTo(&mgr));
    QVERIFY(lock->bar()->findChild<QLabel *>("patchLockText")->text().contains(tip));
    for (QAction *a : { mgr.m_addAction, mgr.m_removeAction, mgr.m_propertiesAction })
    {
        QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
        QCOMPARE(a->toolTip(), tip);
    }
    QCOMPARE(mgr.m_fixtures_tree->editTriggers(), QAbstractItemView::NoEditTriggers);
    QVERIFY(mgr.m_fixtures_tree->dragDropMode() == QAbstractItemView::NoDragDrop);
    // Reading stays: the search box and Locate.
    QVERIFY(mgr.m_fixturesSearch->isEnabled());
    // A menu opened on the page: the editing items grey, the reading ones stay.
    QMenu menu(&mgr);
    QAction *rename = menu.addAction("Rename Fixture");
    QAction *collapse = menu.addAction("Collapse All");
    menu.show();
    QVERIFY(QTest::qWaitForWindowExposed(&menu));
    QVERIFY(!rename->isEnabled());
    QCOMPARE(rename->toolTip(), tip);
    QVERIFY(collapse->isEnabled());
    menu.close();

    // The Design button: asks for Design (App does the mode switch, PIN and all).
    QSignalSpy spy(lock, &PatchLock::designRequested);
    QTest::mouseClick(lock->designButton(), Qt::LeftButton);
    QCOMPARE(spy.count(), 1);

    // Rehearsal holds the patch too, and says Rehearsal, on the bar and the
    // greyed buttons; Operate again says Operate.
    QLabel *text = lock->bar()->findChild<QLabel *>("patchLockText");
    const QString rehearsal("Rehearsal: the patch is locked. Design to change it");
    m_doc->setRehearsalMode(true);
    QVERIFY(lock->bar()->isVisibleTo(&mgr));
    QVERIFY2(text->text().contains(rehearsal), qPrintable(text->text()));
    QVERIFY(!mgr.m_addAction->isEnabled());
    QCOMPARE(mgr.m_addAction->toolTip(), rehearsal);
    m_doc->setRehearsalMode(false);
    QVERIFY(text->text().contains(tip));
    QCOMPARE(mgr.m_addAction->toolTip(), tip);

    // The bar's text is light on its brown under a style sheet too (the app
    // has one): it was the light theme's black.
    mgr.setStyleSheet("QTreeWidget { padding: 0; }");
    QVERIFY(text->palette().color(QPalette::WindowText).lightness() > 200);

    m_doc->setMode(Doc::Design);
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    QVERIFY(mgr.m_addAction->isEnabled());
    QVERIFY(mgr.m_addAction->toolTip() != tip);
    QVERIFY(mgr.m_fixtures_tree->editTriggers() != QAbstractItemView::NoEditTriggers
            || mgr.m_fixtures_tree->dragDropMode() != QAbstractItemView::NoDragDrop);
}

/* The show's connections and fixtures locked (his ask 2026-12-22): in Design
   too, until Unlock; looking and checking stay, and no key, menu or
   selection gets round it. */
void FixtureManager_Test::theShowsLockHoldsInDesign()
{
    addDimmers(m_doc, 3, 1, "Par");
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(1000, 600);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    PatchLock *lock = PatchLock::of(&mgr);
    QVERIFY(lock != nullptr);
    ShowOperate *op = m_doc->operateSettings();
    const QString tip = PatchLock::showSentence();
    const quint32 first = m_doc->fixtures().first()->id();
    auto shots = [](QWidget *w, const QString &prefix) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        const QSize was = w->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900) })
        {
            w->resize(sz);
            QTest::qWait(50);
            w->grab().save(QString("%1/%2-%3x%4.png").arg(dir, prefix).arg(sz.width()).arg(sz.height()));
        }
        w->resize(was);
        QTest::qWait(20);
    };

    // Unlocked: Lock is on the toolbar, no bar.
    QVERIFY(lock->lockAction()->isVisible());
    QToolButton *button = mgr.findChild<QToolButton *>("fixturesLock");
    QVERIFY(button != nullptr && button->isVisibleTo(&mgr));
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    mgr.m_fixtures_tree->setCurrentItem(mgr.m_fixtures_tree->fixtureItem(first));
    QVERIFY(mgr.m_removeAction->isEnabled());
    shots(&mgr, "fixtures-unlocked");

    // Operate and back, not locked: what only Operate greys is back too.
    QVERIFY(mgr.m_propertiesAction->isEnabled());
    m_doc->setMode(Doc::Operate);
    QVERIFY(!mgr.m_propertiesAction->isEnabled());
    m_doc->setMode(Doc::Design);
    QVERIFY(mgr.m_propertiesAction->isEnabled());
    QVERIFY(mgr.m_propertiesAction->toolTip() != PatchLock::sentence());

    button->click();
    QVERIFY(op->lockPatch());
    QTRY_VERIFY(!button->isVisibleTo(&mgr));
    QVERIFY(m_doc->isModified());
    shots(&mgr, "fixtures-show-locked");
    QCOMPARE(m_doc->mode(), Doc::Design);
    QVERIFY(lock->bar()->isVisibleTo(&mgr));
    QVERIFY(lock->bar()->findChild<QLabel *>("patchLockText")->text().contains(tip));
    QVERIFY(lock->unlockButton()->isVisibleTo(&mgr));
    QVERIFY(!lock->designButton()->isVisibleTo(&mgr));
    QVERIFY(!lock->lockAction()->isVisible());
    QVERIFY(!mgr.m_addAction->isEnabled());
    QCOMPARE(mgr.m_addAction->toolTip(), tip);
    QVERIFY(!mgr.m_removeAction->isEnabled());
    QCOMPARE(mgr.m_fixtures_tree->editTriggers(), QAbstractItemView::NoEditTriggers);

    // Picking another fixture turns its page's actions on again: not the edits.
    mgr.m_fixtures_tree->setCurrentItem(nullptr);
    mgr.m_fixtures_tree->clearSelection();
    mgr.m_fixtures_tree->setCurrentItem(mgr.m_fixtures_tree->fixtureItem(m_doc->fixtures().last()->id()));
    QVERIFY(!mgr.m_removeAction->isEnabled());
    QVERIFY(!mgr.m_addAction->isEnabled());
    // Looking stays: Fixture Properties and the search box.
    QVERIFY(mgr.m_propertiesAction->isEnabled());
    QVERIFY(mgr.m_fixturesSearch->isEnabled());

    // Return and F2 rename nothing.
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
    {
        mgr.m_fixtures_tree->setCurrentItem(*it);
        QTest::keyClick(mgr.m_fixtures_tree, Qt::Key_F2);
        QVERIFY(mgr.m_fixtures_tree->findChild<QLineEdit *>() == nullptr);
    }

    // The paths past the greyed controls ask, and "no" changes nothing.
    ShowSettingsDialog::setTestMode(true);
    auto back = qScopeGuard([]() {
        ShowSettingsDialog::testAnswers().clear();
        ShowSettingsDialog::setTestMode(false);
    });
    int &asked = ShowSettingsDialog::patchQuestions();
    asked = 0;
    ShowSettingsDialog::testAnswers() = { "no" };
    QVERIFY(mgr.duplicate({ first }, {}).isEmpty());
    QCOMPARE(asked, 1);
    QCOMPARE(m_doc->fixtures().count(), 3);
    QVERIFY(op->lockPatch());

    // Unlock: everything is back, and stays until locked again.
    QTest::mouseClick(lock->unlockButton(), Qt::LeftButton);
    QVERIFY(!op->lockPatch());
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    QVERIFY(lock->lockAction()->isVisible());
    QVERIFY(mgr.m_addAction->isEnabled());
    QVERIFY(mgr.m_addAction->toolTip() != tip);
    QVERIFY(mgr.m_fixtures_tree->editTriggers() != QAbstractItemView::NoEditTriggers
            || mgr.m_fixtures_tree->dragDropMode() != QAbstractItemView::NoDragDrop);
    mgr.m_fixtures_tree->setCurrentItem(nullptr);
    mgr.m_fixtures_tree->setCurrentItem(mgr.m_fixtures_tree->fixtureItem(first));
    QVERIFY(mgr.m_removeAction->isEnabled());

    // Operate while the show is locked: Operate's bar; back in Design the show's.
    op->setLockPatch(true);
    m_doc->setMode(Doc::Operate);
    QVERIFY(lock->designButton()->isVisibleTo(&mgr));
    QVERIFY(!lock->unlockButton()->isVisibleTo(&mgr));
    QCOMPARE(mgr.m_addAction->toolTip(), PatchLock::sentence());
    QVERIFY(!mgr.m_propertiesAction->isEnabled());
    m_doc->setMode(Doc::Design);
    QVERIFY(lock->unlockButton()->isVisibleTo(&mgr));
    QVERIFY(!mgr.m_addAction->isEnabled());
    QCOMPARE(mgr.m_addAction->toolTip(), tip);
}
