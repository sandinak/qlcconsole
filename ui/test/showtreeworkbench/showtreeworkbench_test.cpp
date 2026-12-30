/*
  Q Light Controller Plus - Test Unit
  showtreeworkbench_test.cpp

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

#include <QTreeWidgetItemIterator>
#include <QStackedWidget>
#include <QDataStream>
#include <QTabWidget>
#include <QToolButton>
#include <QPushButton>
#include <QTreeWidget>
#include <QDrag>
#include <QPointer>
#include <QMimeData>
#include <QSplitter>
#include <QLineEdit>
#include <QLabel>
#include <QDir>
#include <QTemporaryDir>
#include <QTabBar>
#include <QCheckBox>
#include <QScrollArea>
#include <QMenu>
#include <QTimer>
#include <QScopeGuard>
#include <QSettings>
#include <QBuffer>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QDoubleSpinBox>
#include <QShortcut>
#include <QtTest>
#include <QElapsedTimer>
#include <QThread>
#include <atomic>
#include <thread>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "programmingmanager.h"
#include "programmingoutline.h"
#include "showfeatures.h"
#include "showtreeview.h"
#include "treecuestack.h"
#include "onview.h"
#include "workbench.h"
#include "workbenchstack.h"
#include "layersfold.h"
#include "shownotespane.h"
#include "lookeditor.h"
#undef protected
#undef private

#include "functionstreewidget.h"
#include "showtreecontroller.h"
#include "showlevel.h"
#include "showcontrol.h"
#include "chaserwalker.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "fixturegroup.h"
#include "outputrulekeeper.h"
#include "mastertimer.h"
#include "fixturerest.h"
#include "capabilitybar.h"
#include "paletteops.h"
#include <QColorDialog>
#include <QApplication>
#include "qlcpalette.h"
#include "universe.h"
#include "fixture.h"
#include "chaserstep.h"
#include "chaser.h"
#include "collection.h"
#include "scene.h"
#include "../common/dragpos.h"
#include "efx.h"
#include "doc.h"

#include "showtreeworkbench_test.h"
#include "../common/cuetabs.h"

class ImportSheet;
using namespace ShowTree;

namespace
{

/* The DMX the universe would send, by stepping the timer by hand (no output
   thread, nothing goes out). */
QList<int> settle(Doc *doc, int ticks = 12)
{
    for (int i = 0; i < ticks; ++i)
    {
        doc->masterTimer()->timerTick();
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        doc->inputOutputMap()->releaseUniverses(false);
    }
    QList<int> out;
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    for (int i = 0; i < 6; ++i)
        out << int(uchar(ua.first()->preGMValues().at(i)));
    doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

QMimeData *paletteMime(quint32 pid)
{
    QMimeData *mime = new QMimeData;
    QByteArray data;
    QDataStream s(&data, QIODevice::WriteOnly);
    s << pid;
    mime->setData(FunctionsTreeWidget::paletteDragMimeType(), data);
    return mime;
}

int layerNamed(WorkbenchStack *stack, const QString &name)
{
    const QList<WorkbenchStack::Layer> ls = stack->layers();
    for (int i = 0; i < ls.size(); ++i)
        if (ls.at(i).label.trimmed() == name)
            return i;
    return -1;
}

int attributeKeyed(WorkbenchStack *stack, int layer, const QString &key)
{
    const QList<WorkbenchStack::Layer> ls = stack->layers();
    if (layer < 0 || layer >= ls.size())
        return -1;
    for (int i = 0; i < ls.at(layer).attributes.size(); ++i)
        if (ls.at(layer).attributes.at(i).key == key)
            return i;
    return -1;
}

ProgrammingOutline::Row row(int kind, quint32 scene, quint32 id)
{
    ProgrammingOutline::Row r;
    r.kind = kind;
    r.scene = scene;
    r.id = id;
    return r;
}

/* The show every slot starts from: Towers (fixtures 1-2), USTs (3-4);
   list "L", Tracking; cue 1 One: Towers Full, USTs Half; cue 2 Two:
   Towers Low -- USTs tracks in from One. */
struct Show
{
    quint32 list, c1, c2, towersLayer1, ustsLayer1, towersLayer2;
    quint32 full, half, low;
    FixtureGroup *towers, *usts;
};

Show makeShow(Doc *doc, const QList<quint32> &fixtures,
              const std::function<quint32(int, const QString &)> &dimmer)
{
    Show s;
    s.towers = new FixtureGroup(doc);
    s.towers->setName("Towers");
    doc->addFixtureGroup(s.towers);
    s.towers->assignFixture(fixtures[0]);
    s.towers->assignFixture(fixtures[1]);
    s.usts = new FixtureGroup(doc);
    s.usts->setName("USTs");
    doc->addFixtureGroup(s.usts);
    s.usts->assignFixture(fixtures[2]);
    s.usts->assignFixture(fixtures[3]);
    s.full = dimmer(255, "Full");
    s.half = dimmer(128, "Half");
    s.low = dimmer(51, "Low");

    ShowTreeController *st = doc->showTree();
    s.list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    s.c1 = st->addCue(s.list, -1, "One");
    s.c2 = st->addCue(s.list, 0, "Two");
    Target tt, ut;
    tt.groups << s.towers->id();
    ut.groups << s.usts->id();
    s.towersLayer1 = st->addLayer(s.c1, tt);
    s.ustsLayer1 = st->addLayer(s.c1, ut);
    st->setLayerLook(s.c1, s.towersLayer1, st->lookForPalette(s.full));
    st->setLayerLook(s.c1, s.ustsLayer1, st->lookForPalette(s.half));
    s.towersLayer2 = st->addLayer(s.c2, tt);
    st->setLayerLook(s.c2, s.towersLayer2, st->lookForPalette(s.low));
    st->clearUndo();
    return s;
}

QSplitter *pageSplitter(ShowTreeView *view)
{
    return view->findChild<QSplitter *>("stVSplitter");
}

}

void ShowTreeWorkbench_Test::init()
{
    ShowTreeView::forgetCueTab();     // each test starts on Edit, whatever the last left
    // The course show loads at Student; a test that fails before it can say so must
    // not leave the next one at Student too (the level is the registry on Windows).
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    // These tests look at the Workbench's own rows, which are behind one line
    // in the Show Tree (0.7): opened here, folded again by the tests of that.
    QSettings().setValue("showtree/layersOpen/workbench", true);
    QSettings().remove("showtree/layersOpen/page");
    m_doc = new Doc(this);
    m_fixtures.clear();
    for (int i = 0; i < 6; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        m_fixtures << fxi->id();
    }
    m_doc->setMode(Doc::Design);
}

void ShowTreeWorkbench_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    delete m_doc;
    m_doc = nullptr;
}

quint32 ShowTreeWorkbench_Test::dimmer(int level, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
    p->setName(name);
    p->setValue(level);
    m_doc->addPalette(p);
    return p->id();
}

#define SHOW() makeShow(m_doc, m_fixtures, [this](int l, const QString &n) { return dimmer(l, n); })

void ShowTreeWorkbench_Test::openShowsTheCue()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(!view.isWorkbenchDocked());

    QVERIFY(view.openInWorkbench(s.c2));
    QVERIFY(view.isWorkbenchDocked());
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr && bench->isVisible());
    QVERIFY(!pageSplitter(&view)->isVisible());          // in place of the page
    TreeCueStack *stack = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(stack != nullptr);
    QCOMPARE(stack->cueId(), s.c2);
    QCOMPARE(stack->title(), QString("2 Two"));
    QCOMPARE(stack->kindText(), QString("Cue"));
    QCOMPARE(bench->m_title->text(), QString("2 Two"));
    QVERIFY2(bench->m_crumb->text().contains("P › L"), qPrintable(bench->m_crumb->text()));
    QCOMPARE(bench->layersFold()->text(), QString("1 layer here, 1 tracked in ▾"));
    QVERIFY(bench->m_backBtn->isVisible());
    QCOMPARE(bench->m_backBtn->text(), QString("↩ Show Tree"));

    // Its own layer, then -- grey -- the one tracking in, each with its
    // value and where that comes from.
    const int towers = layerNamed(stack, "Towers");
    const int usts = layerNamed(stack, "USTs");
    QVERIFY(towers >= 0 && usts >= 0);
    const QList<WorkbenchStack::Layer> ls = stack->layers();
    QCOMPARE(ls.at(towers).kind, WorkbenchStack::Layer::CueLayer);
    QVERIFY(!ls.at(towers).tracked);
    QCOMPARE(ls.at(towers).layerId, s.towersLayer2);
    QCOMPARE(ls.at(towers).attributes.size(), 1);
    QCOMPARE(ls.at(towers).attributes.first().key, KeyDimmer);
    QCOMPARE(ls.at(towers).attributes.first().value, QString("Low"));
    QVERIFY(!ls.at(towers).attributes.first().inherited);
    QVERIFY(ls.at(usts).tracked);
    QVERIFY2(ls.at(usts).badge.contains("tracked from 1 One"), qPrintable(ls.at(usts).badge));
    QCOMPARE(ls.at(usts).attributes.first().value, QString("Half"));
    QVERIFY(ls.at(usts).attributes.first().inherited);
    QVERIFY2(ls.at(usts).attributes.first().origin.contains("1 One"),
             qPrintable(ls.at(usts).attributes.first().origin));

    // The rows: a layer row each, its attributes under it; carried in: grey.
    ProgrammingOutline *rows = bench->rows();
    QTreeWidgetItem *towersRow = rows->layerItem(towers);
    QTreeWidgetItem *ustsRow = rows->layerItem(usts);
    QVERIFY(towersRow != nullptr && ustsRow != nullptr);
    QCOMPARE(towersRow->data(0, ProgrammingOutline::KindRole).toInt(), int(ProgrammingOutline::CueLayerRow));
    QCOMPARE(towersRow->childCount(), 1);
    QCOMPARE(towersRow->child(0)->text(0), QString("Dimmer  Low"));
    QVERIFY(towersRow->isExpanded());
    QVERIFY(!towersRow->font(0).italic());
    QVERIFY(ustsRow->font(0).italic());
    QVERIFY(ustsRow->child(0)->font(0).italic());
    QVERIFY(ustsRow->child(0)->text(1).contains("1 One"));

    // In Design the cue plays in context: what tracks in too.
    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(st->previewedCue(), s.c2);
    QVERIFY(bench->m_ownPreview);
    QVERIFY2(bench->m_onRig->text().startsWith("▶ On the rig: 2 Two"), qPrintable(bench->m_onRig->text()));
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 128, 128 }));

    // The 2D view's highlight and the programmer's selection: the layer's.
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(towers))));
    QCOMPARE(bench->selectedFixtures(), QList<quint32>({ m_fixtures[0], m_fixtures[1] }));
    QCOMPARE(stack->layerOfFixture(m_fixtures[2]), usts);
    QCOMPARE(stack->layerOfFixture(m_fixtures[5]), -1);
}

/* Build's laptop fit gives the layer column the add bar's own natural width
   as a floor (chore/053-cleanups). DOCKED in the Show Tree the editor is the
   point and the dock asks for its panes at 17/23/60, so that floor must not
   leave the editor narrower than the layer list it sits beside -- in the dock
   the add bar may scroll, which is what ShrinkableBar is for. */
void ShowTreeWorkbench_Test::theDockedEditorIsNotStarvedByTheAddBar()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    QApplication::processEvents();

    QWidget *column = bench->findChild<QWidget *>(QStringLiteral("workbenchColumn"));
    QVERIFY(column != nullptr);
    QVERIFY(bench->m_page != nullptr);
    QVERIFY2(bench->m_page->width() >= column->width(),
             qPrintable(QString("docked at 1024: the layer column takes %1 px of the bench's %2, "
                                "leaving the editor %3")
                            .arg(column->width()).arg(bench->width()).arg(bench->m_page->width())));
}

void ShowTreeWorkbench_Test::editUndoRedo()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    const int towers = layerNamed(stack, "Towers");
    QCOMPARE(settle(m_doc).at(0), 51);

    // Half dropped on Towers (the drop the tree takes): the output at once.
    QScopedPointer<QMimeData> half(paletteMime(s.half));
    QVERIFY2(stack->dropPlanOn(towers, half.data(), false).contains("Half"),
             qPrintable(stack->dropPlanOn(towers, half.data(), false)));
    QVERIFY(stack->dropOn(towers, half.data(), false));
    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(st->cue(s.c2)->layer(s.towersLayer2)->look(KeyDimmer)->palettes, QList<quint32>({ s.half }));
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 128, 128, 128, 128 }));
    QTRY_COMPARE(bench->rows()->layerItem(towers)->child(0)->text(0), QString("Dimmer  Half"));

    // One tree step: undone, Low again; redone, Half.
    QVERIFY(st->canUndo());
    QVERIFY(st->undo());
    QCOMPARE(settle(m_doc).at(0), 51);
    QTRY_COMPARE(bench->rows()->layerItem(towers)->child(0)->text(0), QString("Dimmer  Low"));
    QVERIFY(st->redo());
    QCOMPARE(settle(m_doc).at(0), 128);
    QTRY_COMPARE(bench->rows()->layerItem(towers)->child(0)->text(0), QString("Dimmer  Half"));

    // ⌫ on the value: cleared, it tracks in from One again (Full).
    const int dim = attributeKeyed(stack, towers, KeyDimmer);
    QVERIFY(bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(towers), quint32(dim))));
    QTest::keyClick(bench->rows(), Qt::Key_Backspace);
    QVERIFY(st->cue(s.c2)->layer(s.towersLayer2)->look(KeyDimmer) == nullptr);
    QCOMPARE(settle(m_doc).at(0), 255);
    QTRY_VERIFY(bench->rows()->layerItem(towers) != nullptr
                && bench->rows()->layerItem(towers)->childCount() == 1
                && bench->rows()->layerItem(towers)->child(0)->text(0) == QString("Dimmer  Full")
                && bench->rows()->layerItem(towers)->child(0)->font(0).italic());
    QVERIFY(st->undo());
    QCOMPARE(settle(m_doc).at(0), 128);
}

/* Changelog: the docked Workbench's layer menu has the tree's Release and
   Cue mode. Each is one undo step on the shared history and moves the
   controller's state (and the rig, for the mode) -- not just the menu. */
void ShowTreeWorkbench_Test::aCuesOneOffValueIsAnUndoStep()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    PaletteOps *ops = m_doc->paletteOps();
    // Cue One's two layers with values of their own (one-offs), not
    // palettes; each set as it is made (a bake lets go of an unused one).
    const quint32 t = st->createInlinePalette(QLCPalette::Dimmer, { 51 }, "20% · 1 One Towers");
    QVERIFY(st->setLayerLook(s.c1, s.towersLayer1, st->lookForPalette(t)));
    const quint32 u = st->createInlinePalette(QLCPalette::Dimmer, { 102 }, "40% · 1 One USTs");
    QVERIFY(st->setLayerLook(s.c1, s.ustsLayer1, st->lookForPalette(u)));
    QVERIFY(m_doc->palette(t) != nullptr && m_doc->palette(u) != nullptr);
    QVERIFY(!ops->isManaged(t) && !ops->isManaged(u));
    st->clearUndo();
    ops->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c1, s.towersLayer1));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    const int towers = layerNamed(stack, "Towers");
    const int usts = layerNamed(stack, "USTs");
    QVERIFY(towers >= 0 && usts >= 0);
    const int dimT = attributeKeyed(stack, towers, KeyDimmer);
    const int dimU = attributeKeyed(stack, usts, KeyDimmer);
    QVERIFY(dimT >= 0 && dimU >= 0);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 102, 102 }));

    // The Towers level: one step, the stage follows, Undo puts both back.
    QVERIFY(bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(towers), quint32(dimT))));
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    LookEditor *look = bench->lookEditor();
    QCOMPARE(look->paletteId(), t);
    QVERIFY2(look->trialNote().contains("one-off"), qPrintable(look->trialNote()));
    QTest::mouseClick(bench->m_title, Qt::LeftButton);
    look->m_dimmerBar->setValue(180);
    look->m_dimmerBar->setValue(200);           // the same drag
    QCOMPARE(m_doc->palette(t)->intValue1(), 200);
    QVERIFY(st->canUndoShared());
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 200, 200, 102, 102 }));
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(t)->intValue1(), 51);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 102, 102 }));
    QVERIFY2(!st->canUndoShared(), "the drag was more than one step");
    QVERIFY(st->redoShared());
    QCOMPARE(m_doc->palette(t)->intValue1(), 200);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 200, 200, 102, 102 }));
    QVERIFY(st->undoShared());
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 102, 102 }));

    // Both layers' Dimmer rows: one change sets both, ONE Undo puts both back.
    QCoreApplication::processEvents();
    QVERIFY(bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(towers), quint32(dimT))));
    QTreeWidgetItem *other = bench->rows()->layerItem(usts)->child(dimU);
    QVERIFY(other != nullptr);
    other->setSelected(true);
    QCOMPARE(look->paletteId(), t);
    QCOMPARE(look->alsoEditing(), QList<quint32>({ u }));
    QVERIFY2(look->alsoNote().contains("2 Dimmer looks together"), qPrintable(look->alsoNote()));
    QTest::mouseClick(bench->m_title, Qt::LeftButton);
    look->m_dimmerBar->setValue(255);
    QCOMPARE(m_doc->palette(t)->intValue1(), 255);
    QCOMPARE(m_doc->palette(u)->intValue1(), 255);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 255, 255, 255, 255 }));
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(t)->intValue1(), 51);
    QCOMPARE(m_doc->palette(u)->intValue1(), 102);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 102, 102 }));
    QVERIFY(!st->canUndoShared());
    QVERIFY(st->redoShared());
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 255, 255, 255, 255 }));
}

void ShowTreeWorkbench_Test::theDockedLayerMenuReleasesAndSetsTheCueMode()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    const int towers = layerNamed(stack, "Towers");
    QVERIFY(towers >= 0);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(!st->canUndo());
    QVERIFY(!st->cue(s.c2)->layer(s.towersLayer2)->release);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 128, 128 }));    // USTs track in

    // Opens the layer's menu, runs @a pick on it from inside its event loop.
    auto menuDo = [&](const std::function<void(QMenu *)> &pick) {
        bool done = false;
        std::function<void()> poll;
        poll = [&]() {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr)
            {
                QTimer::singleShot(10, bench, poll);
                return;
            }
            pick(menu);
            done = true;
            menu->close();
        };
        QTimer::singleShot(10, bench, poll);
        stack->showMenu(towers, -1, bench->mapToGlobal(QPoint(40, 40)));
        return done;
    };

    // Release (leaving this cue): ticked, the layer's flag is set, in one step.
    QVERIFY(menuDo([](QMenu *menu) {
        QAction *release = menu->findChild<QAction *>("stLayerReleaseMenu");
        QVERIFY(release != nullptr && release->isCheckable() && !release->isChecked());
        release->trigger();
    }));
    QVERIFY(st->cue(s.c2)->layer(s.towersLayer2)->release);
    QVERIFY(st->canUndo());
    QVERIFY(st->undo());
    QVERIFY(!st->cue(s.c2)->layer(s.towersLayer2)->release);   // looked up again after the undo
    QVERIFY(!st->canUndo());                                     // it was the one step
    QVERIFY(st->redo());
    QVERIFY(st->cue(s.c2)->layer(s.towersLayer2)->release);

    // Cue mode ▸ Block: Two starts from nothing, so the USTs no longer track in.
    QVERIFY(st->cue(s.c2)->mode != CueMode::Block);
    QVERIFY(menuDo([](QMenu *menu) {
        QAction *sub = menu->findChild<QAction *>("cueStackMode");
        QMenu *mode = sub != nullptr ? sub->menu() : nullptr;
        if (mode == nullptr)
            for (QAction *a : menu->actions())
                if (a->menu() != nullptr && a->menu()->objectName() == QLatin1String("cueStackMode"))
                    mode = a->menu();
        QVERIFY(mode != nullptr);
        QAction *block = nullptr;
        for (QAction *a : mode->actions())
            if (a->objectName() == QStringLiteral("stCueMode%1").arg(int(CueMode::Block)))
                block = a;
        QVERIFY(block != nullptr);
        block->trigger();
    }));
    QCOMPARE(int(st->cue(s.c2)->mode), int(CueMode::Block));
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    QVERIFY(st->undo());
    QVERIFY(st->cue(s.c2)->mode != CueMode::Block);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 128, 128 }));
    QVERIFY(st->cue(s.c2)->layer(s.towersLayer2)->release);     // the Release step is still there
}

/* "click and drag is doing multi-select vs relocate on palettes under a
   layer": a cue layer's look rows drag (they don't rubber-band a
   selection); dropped on another layer they move there in one undo step,
   ⌥ copies; on their own layer the hint says why nothing moves. */
void ShowTreeWorkbench_Test::lookRowsDragToAnotherLayer()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    ShowTreeController *st = m_doc->showTree();
    const int towers = layerNamed(stack, "Towers");
    const int usts = layerNamed(stack, "USTs");
    QVERIFY(towers >= 0 && usts >= 0);
    QTreeWidgetItem *dimRow = bench->rows()->layerItem(towers)->child(attributeKeyed(stack, towers, KeyDimmer));
    QVERIFY(dimRow != nullptr);
    QVERIFY(dimRow->flags() & Qt::ItemIsDragEnabled);
    QVERIFY(bench->rows()->dragEnabled());

    QScopedPointer<QMimeData> mime(bench->rows()->mimeData({ dimRow }));
    QVERIFY(mime != nullptr && mime->hasFormat(QString::fromLatin1(WorkbenchStack::attributeMimeType())));
    QVERIFY(stack->dropPlanOn(towers, mime.data(), false).startsWith("!"));
    QVERIFY2(stack->dropPlanOn(usts, mime.data(), false).startsWith("Move"),
             qPrintable(stack->dropPlanOn(usts, mime.data(), false)));

    // Moved: USTs plays Full, Towers' own Full is gone; one undo puts both back.
    QVERIFY(stack->dropOn(usts, mime.data(), false));
    QCOMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));
    QVERIFY(st->cue(s.c1)->layer(s.towersLayer1)->look(KeyDimmer) == nullptr);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.half }));
    QCOMPARE(st->cue(s.c1)->layer(s.towersLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));

    // ⌥: a copy.
    QVERIFY(stack->dropOn(usts, mime.data(), true));
    QCOMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));
    QCOMPARE(st->cue(s.c1)->layer(s.towersLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));
}

void ShowTreeWorkbench_Test::layerRowsDragToReorder()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    ShowTreeController *st = m_doc->showTree();
    const int towers = layerNamed(stack, "Towers");
    const int usts = layerNamed(stack, "USTs");
    QVERIFY(towers >= 0 && usts >= 0 && towers < usts);
    QTreeWidgetItem *ustsRow = bench->rows()->layerItem(usts);
    QVERIFY(ustsRow->flags() & Qt::ItemIsDragEnabled);
    QScopedPointer<QMimeData> mime(bench->rows()->mimeData({ ustsRow }));
    QVERIFY(mime != nullptr && mime->hasFormat(QString::fromLatin1(WorkbenchStack::layerMimeType())));
    // Onto itself: nothing to do. Above Towers: it moves, one undo step.
    QVERIFY(stack->dropPlanOn(usts, mime.data(), false).startsWith("!"));
    QVERIFY2(stack->dropPlanOn(towers, mime.data(), false).startsWith("Move above"),
             qPrintable(stack->dropPlanOn(towers, mime.data(), false)));
    const quint32 first = st->cue(s.c1)->layers.first().id;
    QVERIFY(stack->dropOn(towers, mime.data(), false));
    QVERIFY(st->cue(s.c1)->layers.first().id != first);
    QVERIFY(st->cue(s.c1)->layers.last().id == first);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c1)->layers.first().id, first);
    // Dragged to the bottom (no row under the pointer): Towers goes last.
    QScopedPointer<QMimeData> down(bench->rows()->mimeData({ bench->rows()->layerItem(towers) }));
    QVERIFY(stack->dropOn(-1, down.data(), false));
    QVERIFY(st->cue(s.c1)->layers.last().id == first);
    QVERIFY(st->undo());
}

/* Onto a layer's row they merge, as in the tree (the owner, 2026-12-29); by
   its top or bottom edge it goes above or below it. */
void ShowTreeWorkbench_Test::aLayerRowDroppedOntoAnotherMerges()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Target other;
    other.fixtures << m_fixtures[4];
    const quint32 third = st->addLayer(s.c1, other);
    QVERIFY(st->setLayerLook(s.c1, third, st->lookForPalette(s.full)));
    // Two sets Towers on its own: a merge in One would change it.
    QVERIFY(st->removeLayer(s.c2, s.towersLayer2));
    st->clearUndo();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    ProgrammingOutline *rows = bench->rows();
    auto layerWith = [&](quint32 id) {
        const QList<WorkbenchStack::Layer> all = bench->stack()->layers();
        for (int i = 0; i < all.size(); ++i)
            if (all.at(i).layerId == id)
                return i;
        return -1;
    };
    auto rect = [&](quint32 id) { return rows->visualItemRect(rows->layerItem(layerWith(id))); };
    QString said;
    connect(rows, &ProgrammingOutline::hintChanged, this, [&said](const QString &t) { said = t; });
    auto over = [&](QMimeData *mime, const QPoint &at) {
        QDragEnterEvent enter(dragPos(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rows->viewport(), &enter);
        QDragMoveEvent move(dragPos(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rows->viewport(), &move);
        return move.isAccepted();
    };
    auto drop = [&](QMimeData *mime, const QPoint &at) {
        over(mime, at);
        QDropEvent d(QPointF(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rows->viewport(), &d);
    };
    QScopedPointer<QMimeData> mime(rows->mimeData({ rows->layerItem(layerWith(third)) }));

    // The middle of Towers' row: it lights up, and says so.
    QVERIFY2(over(mime.data(), rect(s.towersLayer1).center()), qPrintable(said));
    QVERIFY2(said.startsWith("Merge “") && said.endsWith("” into “Towers”"), qPrintable(said));
    QCOMPARE(rows->layerMark().top(), rect(s.towersLayer1).top());
    QCOMPARE(rows->layerMark().height(), rect(s.towersLayer1).height());
    // Its top edge: a line above it.
    QVERIFY(over(mime.data(), rect(s.towersLayer1).topLeft() + QPoint(60, 1)));
    QVERIFY2(said.startsWith("Move above “Towers”"), qPrintable(said));
    QCOMPARE(rows->layerMark().height(), 1);
    // USTs is at another level: refused, with the reason, no mark.
    QVERIFY(!over(mime.data(), rect(s.ustsLayer1).center()));
    QVERIFY2(said.contains("Full") && said.contains("Half"), qPrintable(said));
    QVERIFY(rows->layerMark().isNull());

    // Its bottom edge: under Towers, above the next of the cue's own.
    drop(mime.data(), rect(s.towersLayer1).bottomLeft() + QPoint(60, -1));
    QCOMPARE(st->cue(s.c1)->layers.at(1).id, third);
    QCOMPARE(st->undoSteps().count(), 1);
    QVERIFY(st->undo());
    QTRY_COMPARE(layerWith(third), 2);
    QTRY_VERIFY(rows->layerItem(2) != nullptr);
    st->clearUndo();

    // Dropped on it: one layer, in Towers' place, one undo step.
    mime.reset(rows->mimeData({ rows->layerItem(layerWith(third)) }));
    drop(mime.data(), rect(s.towersLayer1).center());
    QCOMPARE(st->cue(s.c1)->layers.count(), 2);
    QCOMPARE(st->cue(s.c1)->layers.first().id, s.towersLayer1);
    QCOMPARE(st->cue(s.c1)->layers.first().target.fixtures, other.fixtures);
    QVERIFY(rows->layerMark().isNull());
    QCOMPARE(st->undoSteps().count(), 1);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c1)->layers.count(), 3);
}

void ShowTreeWorkbench_Test::trackedRowsReadOnly()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    const int towers = layerNamed(stack, "Towers");
    const int usts = layerNamed(stack, "USTs");
    ShowTreeController *st = m_doc->showTree();
    const QString before = QString::fromUtf8(st->snapshotXml());

    // Not this cue's to take out, clear or move.
    QVERIFY(!stack->removeLayers({ usts }));
    QVERIFY(!stack->clearAttribute(usts, 0));
    QVERIFY(!stack->moveLayer(usts, towers));
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(usts))));
    QVERIFY(!bench->m_removeBtn->isEnabled());
    QTest::keyClick(bench->rows(), Qt::Key_Backspace);
    QVERIFY(bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(usts), 0)));
    QTest::keyClick(bench->rows(), Qt::Key_Backspace);
    QCOMPARE(QString::fromUtf8(st->snapshotXml()), before);
    QVERIFY(!st->canUndo());
    QVERIFY(bench->rows()->layerItem(usts)->flags() & Qt::ItemIsDropEnabled);
    QVERIFY(!(bench->rows()->layerItem(usts)->flags() & Qt::ItemIsDragEnabled));
    QVERIFY(!(bench->rows()->layerItem(usts)->flags() & Qt::ItemIsEditable));

    // A value set on it makes it the cue's own, as in the tree.
    QScopedPointer<QMimeData> low(paletteMime(s.low));
    QVERIFY(stack->dropOn(usts, low.data(), false));
    QCOMPARE(st->cue(s.c2)->layers.size(), 2);
    const int nowUsts = layerNamed(stack, "USTs");
    QVERIFY(!stack->layers().at(nowUsts).tracked);
    QCOMPARE(settle(m_doc).mid(2, 2), QList<int>({ 51, 51 }));
    // ...and now it is: removed in one step.
    QVERIFY(stack->removeLayers({ nowUsts }));
    QCOMPARE(st->cue(s.c2)->layers.size(), 1);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c2)->layers.size(), 2);
}

void ShowTreeWorkbench_Test::editorPane()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    QStackedWidget *inspector = view.findChild<QStackedWidget *>("stInspector");
    QVERIFY(inspector != nullptr);

    // Nothing selected: the cue's own page (number, mode, fades...).
    QVERIFY(bench->lentPane() != nullptr && bench->lentPane()->isAncestorOf(inspector));
    QVERIFY(bench->isAncestorOf(inspector));
    // Its notes come along, under it.
    QVERIFY(bench->lentPane()->isAncestorOf(view.notesPane()));
    QVERIFY(view.notesPane()->isVisible());
    QCOMPARE(inspector->currentWidget(), view.m_cuePage);
    QVERIFY(inspector->isVisible());

    // A layer: the tree's layer page for it, every attribute with its ⋯.
    const int towers = layerNamed(stack, "Towers");
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(towers))));
    QCOMPARE(bench->currentPage(), Workbench::FunctionPage);
    QCOMPARE(inspector->currentWidget(), view.m_layerPage);
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);         // the tree follows
    QCOMPARE(view.currentId(), s.towersLayer2);
    QVERIFY2(view.attributeRows().join("\n").contains("Dimmer | Low"), qPrintable(view.attributeRows().join("\n")));

    // A carried-in layer: its page too, from where it tracks.
    const int usts = layerNamed(stack, "USTs");
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(usts))));
    QCOMPARE(view.currentKind(), ShowTreeView::TrackedLayerNode);
    QVERIFY2(view.m_layerTitle->text().startsWith("Tracked from 1 One"), qPrintable(view.m_layerTitle->text()));

    // A value: its palette in the Look Editor at full height, on the layer.
    QVERIFY(bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(towers), 0)));
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    QCOMPARE(bench->lookEditor()->paletteId(), s.low);
    QVERIFY2(bench->lookEditor()->trialNote().contains("shared palette"), qPrintable(bench->lookEditor()->trialNote()));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);         // the tree shows its layer
    QCOMPARE(view.currentId(), s.towersLayer2);
    QVERIFY(bench->lentPane() == nullptr);
    QCOMPARE(inspector->parentWidget(), static_cast<QWidget *>(pageSplitter(&view)));   // given back
    // ✎ on the page while docked: the Workbench's Look Editor.
    view.editPalette(s.full);
    QCOMPARE(bench->lookEditor()->paletteId(), s.full);

    // W4's plug: an Effect row asks the factory (none here: nothing).
    QVERIFY(!bench->designEffect());
    int asked = 0;
    Workbench::setEffectPaneFactory([&asked](Workbench *, const Workbench::EffectRequest &req, QWidget *parent) {
        ++asked;
        QLabel *l = new QLabel(QString("designer %1/%2").arg(req.cueId).arg(req.layerId), parent);
        l->setObjectName("fakeDesigner");
        return l;
    });
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(towers))));
    QVERIFY(bench->designEffect());
    QCOMPARE(asked, 1);
    QLabel *fake = bench->findChild<QLabel *>("fakeDesigner");
    QVERIFY(fake != nullptr);
    QCOMPARE(fake->text(), QString("designer %1/%2").arg(s.c2).arg(s.towersLayer2));
    Workbench::setEffectPaneFactory(nullptr);
}

void ShowTreeWorkbench_Test::backKeepsSelection()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(s.c2));
    QVERIFY(view.openSelectionInWorkbench());
    Workbench *bench = view.dockedWorkbench();
    const int towers = layerNamed(bench->stack(), "Towers");
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(towers))));

    QVERIFY(bench->canGoBack());
    QVERIFY(bench->goBack());
    QTRY_VERIFY(!view.isWorkbenchDocked());
    QVERIFY(!bench->isVisible());
    QVERIFY(pageSplitter(&view)->isVisible());
    QStackedWidget *inspector = view.findChild<QStackedWidget *>("stInspector");
    QCOMPARE(inspector->parentWidget(), static_cast<QWidget *>(pageSplitter(&view)));
    QVERIFY(inspector->isVisible());
    // The layer the Workbench had selected, selected in the tree, its page.
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QCOMPARE(view.currentId(), s.towersLayer2);
    QCOMPARE(view.currentCueId(), s.c2);
    QCOMPARE(inspector->currentWidget(), view.m_layerPage);
    // The tree previews again.
    QCOMPARE(m_doc->showTree()->previewedCue(), s.c2);
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 128, 128 }));

    // Back from the cue itself: the cue selected.
    QVERIFY(view.openInWorkbench(s.c1));
    QVERIFY(view.closeWorkbench());
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    QCOMPARE(view.currentId(), s.c1);
    QVERIFY(!view.closeWorkbench());

    // The cue deleted while it is open: the page comes back.
    QVERIFY(view.openInWorkbench(s.c1));
    QVERIFY(m_doc->showTree()->removeCue(s.c1));
    QTRY_VERIFY(!view.isWorkbenchDocked());
    QVERIFY(pageSplitter(&view)->isVisible());
}

void ShowTreeWorkbench_Test::buildAfterHandBack()
{
    const Show s = SHOW();
    Scene *mine = new Scene(m_doc);
    mine->setName("Mine");
    m_doc->addFunction(mine);
    mine->addFixtureGroup(s.towers->id());
    mine->addPalette(s.half);
    Scene *other = new Scene(m_doc);
    other->setName("Other");
    m_doc->addFunction(other);

    QWidget window;
    window.resize(1500, 800);
    QTabWidget *tabs = new QTabWidget(&window);
    tabs->resize(1500, 800);
    ProgrammingManager *pm = new ProgrammingManager(tabs, m_doc);
    ShowTreeView *view = new ShowTreeView(tabs, m_doc);
    tabs->addTab(pm, "Build");
    tabs->addTab(view, "Show Tree");
    QPointer<ProgrammingManager> buildTab(pm);
    view->setWorkbenchLender(
        [buildTab]() -> Workbench * { return buildTab.isNull() ? nullptr : buildTab->lendWorkbench(); },
        [buildTab](Workbench *wb) { if (!buildTab.isNull()) buildTab->returnWorkbench(wb); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    pm->showFunction(mine->id());
    Workbench *bench = pm->workbench();
    QCOMPARE(bench->loadedFunction(), mine->id());

    // To the Show Tree: the cue opens in Build's very Workbench.
    tabs->setCurrentWidget(view);
    QVERIFY(view->openInWorkbench(s.c2, s.towersLayer2));
    QCOMPARE(view->dockedWorkbench(), bench);
    QVERIFY(pm->isWorkbenchLent());
    QVERIFY(view->isAncestorOf(bench));
    QVERIFY(pm->m_mainSplit->indexOf(bench) < 0);
    QVERIFY(pm->findChild<QLabel *>("workbenchLentNote") != nullptr);
    QVERIFY(qobject_cast<TreeCueStack *>(bench->stack()) != nullptr);
    QVERIFY(bench->m_stackWidget == nullptr);       // W2's walker: chasers only

    // Leaving the tab hands it back; coming back docks it again, the same
    // cue and layer.
    tabs->setCurrentWidget(pm);
    QTRY_VERIFY(!pm->isWorkbenchLent());
    QVERIFY(!view->isWorkbenchDocked());
    QCOMPARE(bench->loadedFunction(), mine->id());
    QVERIFY(pm->isAncestorOf(bench));
    QVERIFY(bench->isVisible());
    tabs->setCurrentWidget(view);
    QTRY_VERIFY(view->isWorkbenchDocked());
    QVERIFY(pm->isWorkbenchLent());
    TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(cs != nullptr && cs->cueId() == s.c2);
    QCOMPARE(bench->rows()->layerOf(bench->rows()->currentItem()), layerNamed(cs, "Towers"));

    // ↩: given back to Build, loaded as it was.
    QVERIFY(bench->goBack());
    QTRY_VERIFY(!pm->isWorkbenchLent());
    QVERIFY(pm->m_mainSplit->indexOf(bench) >= 0);
    QVERIFY(pm->findChild<QLabel *>("workbenchLentNote") == nullptr
            || pm->findChild<QLabel *>("workbenchLentNote")->parent() == nullptr);
    QCOMPARE(bench->loadedFunction(), mine->id());
    QVERIFY(!bench->canGoBack());       // no ↩ Show Tree left behind

    // Build works after: load another, edit, undo.
    tabs->setCurrentWidget(pm);
    pm->showFunction(other->id());
    QCOMPARE(bench->loadedFunction(), other->id());
    pm->showFunction(mine->id());
    QCOMPARE(bench->loadedFunction(), mine->id());
    QCOMPARE(bench->currentSceneId(), mine->id());
    QVERIFY(bench->isVisible());
    // W2's chaser walker, after the hand-back.
    Chaser *chaser = new Chaser(m_doc);
    chaser->setName("Walk");
    m_doc->addFunction(chaser);
    chaser->addStep(ChaserStep(mine->id()));
    chaser->addStep(ChaserStep(other->id()));
    pm->showFunction(chaser->id());
    QCOMPARE(bench->loadedFunction(), chaser->id());
    QVERIFY(bench->m_stackWidget != nullptr);
    QCOMPARE(QString(bench->m_stackWidget->metaObject()->className()), QString("ChaserWalker"));

    // The tree going first (the app closing) gives it back too.
    tabs->setCurrentWidget(view);
    QVERIFY(view->openInWorkbench(s.c1));
    QVERIFY(pm->isWorkbenchLent());
    delete view;
    QVERIFY(!pm->isWorkbenchLent());
    QVERIFY(pm->m_mainSplit->indexOf(bench) >= 0);
}

void ShowTreeWorkbench_Test::waysIn()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // `wb` with a number: that cue of the list selected.
    QVERIFY(view.selectNode(s.list));
    QVERIFY(!view.runCommand("wb"));                 // no cue selected
    QVERIFY(!view.isWorkbenchDocked());
    QVERIFY(view.runCommand("wb 1"));
    QVERIFY(view.isWorkbenchDocked());
    QCOMPARE(qobject_cast<TreeCueStack *>(view.dockedWorkbench()->stack())->cueId(), s.c1);
    QVERIFY(!view.runCommand("wb 9"));
    QVERIFY(view.commandMessage().contains("There is no cue 9"));

    // The tree beside it: another cue, and the Workbench follows.
    QVERIFY(view.selectNode(s.c2));
    QCOMPARE(qobject_cast<TreeCueStack *>(view.dockedWorkbench()->stack())->cueId(), s.c2);
    // ...a layer: that row.
    QVERIFY(view.selectNode(s.towersLayer2, s.c2));
    Workbench *bench = view.dockedWorkbench();
    QCOMPARE(bench->rows()->layerOf(bench->rows()->currentItem()), layerNamed(bench->stack(), "Towers"));
    QVERIFY(view.closeWorkbench());

    // `wb` on a selected layer, double-click, ✎ and the menu.
    QVERIFY(view.selectNode(s.towersLayer2, s.c2));
    QVERIFY(view.runCommand("wb"));
    QCOMPARE(view.dockedWorkbench()->rows()->layerOf(view.dockedWorkbench()->rows()->currentItem()),
             layerNamed(view.dockedWorkbench()->stack(), "Towers"));
    QVERIFY(view.closeWorkbench());
    QTreeWidgetItem *cueItem = view.findItem(s.c1, invalidId());
    QVERIFY(cueItem != nullptr);
    emit view.tree()->itemDoubleClicked(cueItem, 0);
    QVERIFY(view.isWorkbenchDocked());
    QCOMPARE(qobject_cast<TreeCueStack *>(view.dockedWorkbench()->stack())->cueId(), s.c1);
    QVERIFY(view.closeWorkbench());
    QVERIFY(view.selectNode(s.c2));
    QToolButton *pencil = view.findChild<QToolButton *>("stOpenWorkbench");
    QVERIFY(pencil != nullptr);
    pencil->click();
    QVERIFY(view.isWorkbenchDocked());
    QVERIFY(view.closeWorkbench());
    QVERIFY(view.selectNode(s.list));
    pencil->click();
    QVERIFY(!view.isWorkbenchDocked());               // a list isn't opened
    // `help wb` explains it.
    QVERIFY(view.runCommand("help wb"));
    QVERIFY(view.helpOutput().contains("Workbench"));
}

void ShowTreeWorkbench_Test::solo()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    TreeCueStack *stack = qobject_cast<TreeCueStack *>(bench->stack());
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(bench->m_soloBtn->isVisible());
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 128, 128 }));

    // Solo: only Towers plays (USTs, carried in, goes dark).
    bench->m_soloBtn->click();
    QVERIFY(bench->isSolo());
    QCOMPARE(st->previewedCue(), invalidId());
    QVERIFY(stack->soloScene() != Function::invalidId());
    QCOMPARE(stack->soloScene(), st->layerScene(s.c2, stack->targetAt(layerNamed(stack, "Towers"))));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    QVERIFY2(bench->m_onRig->text().contains("Solo: Towers"), qPrintable(bench->m_onRig->text()));

    // Another layer selected: it plays alone instead.
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF,
                                 quint32(layerNamed(stack, "USTs")))));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 128, 128 }));
    // An edit while Solo: the layer's new scene plays.
    QScopedPointer<QMimeData> full(paletteMime(s.full));
    QVERIFY(stack->dropOn(layerNamed(stack, "USTs"), full.data(), false));
    QTRY_COMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 255, 255 }));

    // Off: in context again.
    bench->m_soloBtn->click();
    QVERIFY(!bench->isSolo());
    QCOMPARE(st->previewedCue(), s.c2);
    QCOMPARE(stack->soloScene(), Function::invalidId());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 51, 51, 255, 255 }));

    // Stop / Play; Operate: nothing plays from here (the tree's rule).
    bench->m_playBtn->click();
    QCOMPARE(st->previewedCue(), invalidId());
    bench->m_playBtn->click();
    QCOMPARE(st->previewedCue(), s.c2);
    m_doc->setMode(Doc::Operate);
    QVERIFY(!bench->m_ownPreview);
    QCOMPARE(st->previewedCue(), invalidId());
    m_doc->setMode(Doc::Design);
    QCOMPARE(st->previewedCue(), s.c2);
}

void ShowTreeWorkbench_Test::soloLeavesTheCurtainAlone()
{
    // USTs are two travellers: open half way in cue 1, tracked in cue 2.
    m_doc->fixture(m_fixtures[2])->setStageLook(Fixture::CurtainLook);
    m_doc->fixture(m_fixtures[3])->setStageLook(Fixture::CurtainLook);
    const Show s = SHOW();
    OutputRuleKeeper *keeper = m_doc->outputRuleKeeper();
    keeper->rebuild();
    auto drawn = [&]() {
        QByteArray v;
        return keeper->heldForEdit(m_fixtures[2], &v) && !v.isEmpty() ? int(uchar(v.at(0))) : -1;
    };
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    // Nothing has run: the real ones are shut, and stay so throughout.
    QCOMPARE(settle(m_doc).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    QCOMPARE(drawn(), 128);
    bench->m_soloBtn->click();          // Towers alone
    QVERIFY(bench->isSolo());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    QCOMPARE(drawn(), 128);
    // The curtain's own layer: the lights go, the real one is not moved.
    TreeCueStack *stack = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF,
                                 quint32(layerNamed(stack, "USTs")))));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    QCOMPARE(drawn(), 128);
    bench->m_soloBtn->click();
    settle(m_doc, 20);
    QCOMPARE(drawn(), 128);
    // Stop: the lights go, the curtain is drawn where the cue had it.
    bench->m_playBtn->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    QCOMPARE(drawn(), 128);
}

namespace
{
/* A page's (or the docked Workbench's) button, there for the user: on
   screen and enabled. */
QString usable(QToolButton *b)
{
    if (b == nullptr)
        return QStringLiteral("missing");
    if (!b->isVisible())
        return QStringLiteral("hidden");
    if (!b->isEnabled())
        return QStringLiteral("greyed");
    return QStringLiteral("ok");
}
}

void ShowTreeWorkbench_Test::soloAndPlayStayAvailable()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const QList<int> c1All({ 255, 255, 128, 128 });
    const QList<int> c2All({ 51, 51, 128, 128 });
    const QList<int> dark({ 0, 0, 0, 0 });

    /* 1. The tree's own pages (a cue opened the usual way: a click). */
    QVERIFY(view.selectNode(s.c1));
    QToolButton *cuePlay = view.findChild<QToolButton *>("stCuePlay");
    QToolButton *cueSolo = view.findChild<QToolButton *>("stCueSolo");
    QCOMPARE(usable(cuePlay), QString("ok"));
    QCOMPARE(usable(cueSolo), QString("ok"));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);
    // Stop / Play: the whole cue.
    QCOMPARE(cuePlay->text(), QString("Stop"));
    cuePlay->click();
    QCOMPARE(st->previewedCue(), invalidId());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), dark);
    QCOMPARE(cuePlay->text(), QString("Play"));
    cuePlay->click();
    QCOMPARE(st->previewedCue(), s.c1);
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);

    // A layer: Play plays the cue, this layer in context.
    QVERIFY(view.selectNode(s.towersLayer1, s.c1));
    QToolButton *layerPlay = view.findChild<QToolButton *>("stLayerPlay");
    QToolButton *layerSolo = view.findChild<QToolButton *>("stLayerSolo");
    QCOMPARE(usable(layerPlay), QString("ok"));
    QCOMPARE(usable(layerSolo), QString("ok"));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);
    layerPlay->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), dark);
    // Stopped stays stopped from layer to layer of the cue...
    QVERIFY(view.selectNode(s.ustsLayer1, s.c1));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), dark);
    QVERIFY(view.selectNode(s.towersLayer1, s.c1));
    layerPlay->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);

    // Solo: only Towers.
    layerSolo->click();
    QVERIFY(layerSolo->isChecked());
    QCOMPARE(st->previewSoloLayer(), s.towersLayer1);
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 255, 255, 0, 0 }));
    // Another layer selected: Solo follows it (as the pad walk's does).
    QVERIFY(view.selectNode(s.ustsLayer1, s.c1));
    QCOMPARE(usable(layerSolo), QString("ok"));
    QVERIFY(layerSolo->isChecked());
    QCOMPARE(st->previewSoloLayer(), s.ustsLayer1);
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 128, 128 }));
    // The cue's page while soloed: the whole cue (no layer to solo), Solo still on.
    QVERIFY(view.selectNode(s.c1));
    QVERIFY(cueSolo->isChecked());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);
    QVERIFY(view.selectNode(s.towersLayer1, s.c1));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 255, 255, 0, 0 }));

    // Another cue: Solo drops, the new cue plays whole.
    QVERIFY(view.selectNode(s.towersLayer2, s.c2));
    QVERIFY(!layerSolo->isChecked());
    QCOMPARE(st->previewSoloLayer(), invalidId());
    QCOMPARE(usable(layerPlay), QString("ok"));
    QCOMPARE(usable(layerSolo), QString("ok"));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c2All);
    // Off by hand too.
    layerSolo->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    layerSolo->click();
    QCOMPARE(st->previewSoloLayer(), invalidId());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c2All);
    // Stop held, then another cue picked: it plays (the latest action wins).
    layerPlay->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), dark);
    QVERIFY(view.selectNode(s.c1));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);

    /* 2. The docked Workbench: the pages' pair hides (it has its own). */
    QVERIFY(view.openInWorkbench(s.c1, s.towersLayer1));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    QVERIFY(!view.findChild<QWidget *>("stLayerRig")->isVisible());
    QCOMPARE(usable(bench->m_playBtn), QString("ok"));
    QCOMPARE(usable(bench->m_soloBtn), QString("ok"));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);
    bench->m_playBtn->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), dark);
    QCOMPARE(usable(bench->m_playBtn), QString("ok"));
    bench->m_playBtn->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);
    bench->m_soloBtn->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 255, 255, 0, 0 }));
    // Another layer (picked in the tree beside it): it plays alone.
    QVERIFY(view.selectNode(s.ustsLayer1, s.c1));
    QCOMPARE(usable(bench->m_soloBtn), QString("ok"));
    QVERIFY(bench->isSolo());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 128, 128 }));
    // Another cue: Solo drops, both buttons still there.
    QVERIFY(view.selectNode(s.c2));
    QTRY_VERIFY(qobject_cast<TreeCueStack *>(bench->stack())->cueId() == s.c2);
    QVERIFY(!bench->isSolo());
    QCOMPARE(usable(bench->m_playBtn), QString("ok"));
    QCOMPARE(usable(bench->m_soloBtn), QString("ok"));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c2All);

    // ↩ Show Tree: the pages' pair is back.
    QVERIFY(view.closeWorkbench());
    QCOMPARE(usable(view.findChild<QToolButton *>(view.currentKind() == ShowTreeView::CueNode
                                                  ? "stCuePlay" : "stLayerPlay")), QString("ok"));
}

namespace
{
/* Wall time and ticks together, as a replay runs. */
QList<int> play(Doc *doc, int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
    {
        settle(doc, 1);
        QTest::qWait(10);
    }
    return settle(doc, 1).mid(0, 4);
}

QTreeWidgetItem *rowOf(ShowTreeView &view, int kind, quint32 id, quint32 cue)
{
    view.m_tree->expandAll();
    for (QTreeWidgetItemIterator it(view.m_tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind
            && (id == invalidId() || (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
            && (cue == invalidId() || (*it)->data(0, ShowTreeView::CueRole).toUInt() == cue))
            return *it;
    return nullptr;
}

/* The right-click menu's Replay, clicked. */
bool menuReplay(ShowTreeView &view, QTreeWidgetItem *row)
{
    QMenu menu;
    view.fillTreeMenu(&menu, row);
    QAction *a = menu.findChild<QAction *>("stReplay");
    const bool cue = row->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode;
    if (a == nullptr || a->text() != (cue ? "Replay" : "Replay This Layer") || !a->isEnabled())
        return false;
    a->trigger();
    return true;
}
}

void ShowTreeWorkbench_Test::replayIsOnThePagesTheMenusAndTheWorkbench()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const QList<int> c1All({ 255, 255, 128, 128 });
    const QList<int> c2All({ 51, 51, 128, 128 });
    // To its end (a busy machine takes longer), and a little on.
    auto over = [&]() {
        for (int i = 0; i < 100 && st->isReplaying(); ++i)
            play(m_doc, 50);
        return play(m_doc, 200);
    };

    /* 1. The cue's page. */
    QVERIFY(view.selectNode(s.c2));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c2All);
    QToolButton *cueReplay = view.findChild<QToolButton *>("stCueReplay");
    QCOMPARE(usable(cueReplay), QString("ok"));
    QCOMPARE(cueReplay->text(), QString("Replay"));
    cueReplay->click();
    QCOMPARE(play(m_doc, 150), c1All);
    QCOMPARE(over(), c2All);
    QVERIFY(!st->isReplaying());
    // Stopped: Replay asks for the stage, as Play does. Screens only too.
    view.findChild<QToolButton *>("stCuePlay")->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    cueReplay->click();
    QCOMPARE(play(m_doc, 150), c1All);
    QCOMPARE(over(), c2All);
    view.setPreviewScreensOnly(true);
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    cueReplay->click();
    QVERIFY(!view.previewScreensOnly());
    QCOMPARE(over(), c2All);

    /* 2. A layer's page: the whole cue all the same. */
    QVERIFY(view.selectNode(s.ustsLayer1, s.c1));
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c1All);
    QToolButton *layerReplay = view.findChild<QToolButton *>("stLayerReplay");
    QCOMPARE(usable(layerReplay), QString("ok"));
    layerReplay->click();
    QCOMPARE(play(m_doc, 150), QList<int>({ 0, 0, 0, 0 }));
    QCOMPARE(over(), c1All);
    // Soloed: that layer is all there is.
    view.findChild<QToolButton *>("stLayerSolo")->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 128, 128 }));
    layerReplay->click();
    QCOMPARE(play(m_doc, 150), QList<int>({ 0, 0, 0, 0 }));
    QCOMPARE(over(), QList<int>({ 0, 0, 128, 128 }));
    view.findChild<QToolButton *>("stLayerSolo")->click();
    QCOMPARE(over(), c1All);

    /* 3. Right-click, on a row that isn't the one selected: a cue, a
       layer, one carried in. */
    QTreeWidgetItem *row = rowOf(view, ShowTreeView::CueNode, s.c2, invalidId());
    QVERIFY(row != nullptr);
    QVERIFY(menuReplay(view, row));
    QCOMPARE(view.currentCueId(), s.c2);
    QCOMPARE(play(m_doc, 150), c1All);
    QCOMPARE(over(), c2All);
    row = rowOf(view, ShowTreeView::LayerNode, s.towersLayer1, s.c1);
    QVERIFY(row != nullptr);
    QVERIFY(menuReplay(view, row));
    QCOMPARE(play(m_doc, 150), QList<int>({ 0, 0, 128, 128 }));
    QCOMPARE(over(), c1All);
    row = rowOf(view, ShowTreeView::TrackedLayerNode, invalidId(), s.c2);
    QVERIFY(row != nullptr);
    QVERIFY(menuReplay(view, row));
    QCOMPARE(view.currentKind(), ShowTreeView::TrackedLayerNode);
    QCOMPARE(play(m_doc, 150), QList<int>({ 51, 51, 0, 0 }));
    QCOMPARE(over(), c2All);

    /* 4. Docked: the Workbench's own; Solo, that layer alone. */
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c2All);
    QCOMPARE(usable(bench->m_replayBtn), QString("ok"));
    bench->m_replayBtn->click();
    QCOMPARE(play(m_doc, 150), c1All);
    QCOMPARE(over(), c2All);
    // Its menu's too, and the whole cue from the tree beside it.
    QVERIFY(menuReplay(view, rowOf(view, ShowTreeView::CueNode, s.c2, invalidId())));
    QCOMPARE(play(m_doc, 150), c1All);
    QCOMPARE(over(), c2All);
    QVERIFY(view.selectNode(s.towersLayer2, s.c2));
    bench->m_soloBtn->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    bench->m_replayBtn->click();
    QCOMPARE(play(m_doc, 150), QList<int>({ 0, 0, 0, 0 }));
    QCOMPARE(play(m_doc, 800), QList<int>({ 51, 51, 0, 0 }));
    bench->m_soloBtn->click();
    QCOMPARE(settle(m_doc, 20).mid(0, 4), c2All);
    QVERIFY(view.closeWorkbench());

    // Its key, from the tree.
    QShortcut *key = view.findChild<QShortcut *>("stReplayKey");
    QVERIFY(key != nullptr);
    QCOMPARE(key->key(), QKeySequence("Ctrl+R"));
    emit key->activated();
    QVERIFY(st->isReplaying());
    QCOMPARE(over(), c2All);
    // A board's (Update Cue's key alone).
    QVERIFY(st->askReplay());
    QVERIFY(st->isReplaying());
    QCOMPARE(over(), c2All);
    // The key is lit for the cue last picked, so it plays that one with a
    // list selected too.
    QVERIFY(view.selectNode(st->listOfCue(s.c2)->id));
    QCOMPARE(view.currentCueId(), ShowTree::invalidId());
    QVERIFY(st->canReplay());
    QVERIFY(st->askReplay());
    QVERIFY(st->isReplaying());
    QCOMPARE(view.currentCueId(), s.c2);
    QCOMPARE(over(), c2All);

    /* 5. A new fade typed on the page replays the cue by itself, once;
       turned off in the arrow on Replay, it does not. */
    QVERIFY(view.selectNode(s.c2));
    QSignalSpy replayed(st, &ShowTreeController::replayed);
    QDoubleSpinBox *fade = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QVERIFY(fade != nullptr);
    auto type = [&](const QString &text) {
        fade->setFocus();
        fade->selectAll();
        QTest::keyClicks(fade, text, Qt::NoModifier, 60);
        QTest::keyClick(fade, Qt::Key_Return);
    };
    type("0.25");
    QCOMPARE(st->cue(s.c2)->fadeIn, 250u);
    QCOMPARE(replayed.count(), 0);
    // Half a second later; more on a busy machine, whose clock runs on
    // between two looks at the timer (GitHub's Windows, 2026-12-28).
    for (int i = 0; i < 200 && replayed.count() == 0; ++i)
        play(m_doc, 50);
    QCOMPARE(replayed.count(), 1);
    QCOMPARE(over(), c2All);
    QCOMPARE(replayed.count(), 1);
    QAction *byItself = cueReplay->menu()->findChild<QAction *>("replayAfterChange");
    QVERIFY(byItself != nullptr);
    emit cueReplay->menu()->aboutToShow();
    QVERIFY(byItself->isChecked());
    byItself->trigger();
    QVERIFY(!ShowTreeController::autoReplay());
    type("0");
    play(m_doc, ShowTreeController::kAutoReplayMs + 150);
    QCOMPARE(st->cue(s.c2)->fadeIn, 0u);
    QCOMPARE(replayed.count(), 1);
    st->setAutoReplay(true);

    /* 6. Operate: greyed, saying why, in the menu too. */
    QVERIFY(view.selectNode(s.c2));
    m_doc->setMode(Doc::Operate);
    QCOMPARE(usable(cueReplay), QString("greyed"));
    QVERIFY2(cueReplay->toolTip().contains("Operate"), qPrintable(cueReplay->toolTip()));
    QMenu menu;
    view.fillTreeMenu(&menu, rowOf(view, ShowTreeView::CueNode, s.c2, invalidId()));
    QAction *a = menu.findChild<QAction *>("stReplay");
    QVERIFY(a != nullptr && !a->isEnabled());
    m_doc->setMode(Doc::Design);
}

void ShowTreeWorkbench_Test::soloAndPlayGreyInOperate()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QVERIFY(view.selectNode(s.towersLayer1, s.c1));
    m_doc->setMode(Doc::Operate);
    for (const char *name : { "stLayerPlay", "stLayerSolo" })
    {
        QToolButton *b = view.findChild<QToolButton *>(name);
        QCOMPARE(usable(b), QString("greyed"));
        QVERIFY2(b->toolTip().contains("Operate"), qPrintable(b->toolTip()));
        b->click();                 // greyed: nothing happens
    }
    QCOMPARE(int(m_doc->showTree()->previewState()), int(ShowTreeController::PreviewState::NotDesign));
    QCOMPARE(m_doc->showTree()->previewSoloLayer(), invalidId());
    QCOMPARE(settle(m_doc, 20).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    QVERIFY(view.selectNode(s.c1));
    QCOMPARE(usable(view.findChild<QToolButton *>("stCuePlay")), QString("greyed"));
    QCOMPARE(usable(view.findChild<QToolButton *>("stCueSolo")), QString("greyed"));
    m_doc->setMode(Doc::Design);
    QCOMPARE(usable(view.findChild<QToolButton *>("stCuePlay")), QString("ok"));

    // Docked: greyed there too, not hidden.
    QVERIFY(view.openInWorkbench(s.c1, s.towersLayer1));
    Workbench *bench = view.dockedWorkbench();
    m_doc->setMode(Doc::Operate);
    QCOMPARE(usable(bench->m_playBtn), QString("greyed"));
    QCOMPARE(usable(bench->m_soloBtn), QString("greyed"));
    QVERIFY2(bench->m_playBtn->toolTip().contains("Operate"), qPrintable(bench->m_playBtn->toolTip()));
    QVERIFY2(bench->m_soloBtn->toolTip().contains("Operate"), qPrintable(bench->m_soloBtn->toolTip()));
    m_doc->setMode(Doc::Design);
    QCOMPARE(usable(bench->m_playBtn), QString("ok"));
    QCOMPARE(usable(bench->m_soloBtn), QString("ok"));
}

void ShowTreeWorkbench_Test::newHereInTheDockedWorkbench()
{
    const Show s = SHOW();
    Scene *member = new Scene(m_doc);
    member->setName("Haze");
    m_doc->addFunction(member);
    Collection *coll = new Collection(m_doc);
    coll->setName("Effects");
    m_doc->addFunction(coll);
    coll->addFunction(member->id());
    ShowTreeController *st = m_doc->showTree();
    Target ft;
    ft.function = coll->id();
    st->addLayer(s.c2, ft);
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    bench->rows()->setFocus();
    QTRY_VERIFY(bench->rows()->hasFocus());

    // A cue in the Workbench: the tree's next cue after it.
    QCOMPARE(view.newHereLabel(), QString("New Cue After 1"));
    const quint32 made = view.newHere();
    QVERIFY(st->cue(made) != nullptr);
    QCOMPARE(st->cueList(s.list)->indexOf(made), 1);
    QCOMPARE(view.currentId(), made);
    TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(cs != nullptr);
    QCOMPARE(cs->cueId(), made);                // the Workbench followed
    QVERIFY(view.isRenaming());
    QTreeWidgetItem *editing = view.tree()->currentItem();
    view.tree()->closePersistentEditor(editing, 0);
    editing->setText(0, "New");
    QCoreApplication::processEvents();          // the rename lands after the editor
    QCOMPARE(st->cue(made)->name, QString("New"));
    view.slotUndo();
    view.slotUndo();                            // the cue, one step
    QVERIFY(st->cue(made) == nullptr);
    QCOMPARE(st->cueList(s.list)->cues.count(), 2);

    // A collection opened in the docked Workbench: its + Scene.
    QVERIFY(view.openInWorkbench(s.c2));
    bench = view.dockedWorkbench();
    const int effects = layerNamed(bench->stack(), "Effects");
    QVERIFY(effects >= 0);
    emit bench->rows()->itemDoubleClicked(bench->rows()->layerItem(effects), 0);
    QCOMPARE(bench->loadedFunction(), coll->id());
    bench->rows()->setFocus();
    QTRY_VERIFY(bench->rows()->hasFocus());
    QCOMPARE(view.newHereLabel(), QString("New Scene in Effects"));
    const quint32 scene = view.newHere();
    QCOMPARE(coll->functions(), QList<quint32>({ member->id(), scene }));
    QVERIFY(st->undoShared());
    QCOMPARE(coll->functions(), QList<quint32>({ member->id() }));
}

void ShowTreeWorkbench_Test::opaqueLayersAndAddNew()
{
    const Show s = SHOW();
    Scene *raw = new Scene(m_doc);
    raw->setName("Haze");
    m_doc->addFunction(raw);
    raw->setValue(m_fixtures[5], 0, 200);
    ShowTreeController *st = m_doc->showTree();
    Target ft;
    ft.function = raw->id();
    st->addLayer(s.c2, ft);
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    const int haze = layerNamed(stack, "Haze");
    QVERIFY(haze >= 0);
    QCOMPARE(stack->layers().at(haze).kind, WorkbenchStack::Layer::FunctionLayer);
    QCOMPARE(stack->layers().at(haze).functionId, raw->id());
    QCOMPARE(settle(m_doc).at(5), 200);

    // ▣ Open (double-click): it loads in the Workbench; ↩ back to the cue.
    emit bench->rows()->itemDoubleClicked(bench->rows()->layerItem(haze), 0);
    QCOMPARE(bench->loadedFunction(), raw->id());
    QVERIFY(view.isWorkbenchDocked());
    QCOMPARE(bench->m_backBtn->text(), QString("↩ 2 Two"));
    QVERIFY(bench->goBack());
    QVERIFY(qobject_cast<TreeCueStack *>(bench->stack()) != nullptr);
    QVERIFY(view.isWorkbenchDocked());
    QCOMPARE(bench->m_backBtn->text(), QString("↩ Show Tree"));
    // The tree's layer page Open, docked: in the Workbench too.
    view.m_functionOpener = [](quint32) { return false; };
    QVERIFY(view.selectNode(st->cue(s.c2)->layers.last().id, s.c2));
    QPushButton *open = view.findChild<QPushButton *>("stLayerOpen");
    QVERIFY(open != nullptr);
    open->click();
    QCOMPARE(bench->loadedFunction(), raw->id());
    QVERIFY(bench->goBack());

    // + EFX on the selected layer's fixtures: one tree step, with the EFX.
    const int towers = layerNamed(stack = bench->stack(), "Towers");
    QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(towers))));
    QVERIFY(bench->m_addEfxBtn->isEnabled());
    const int before = m_doc->functions().size();
    bench->m_addEfxBtn->trigger();
    QCOMPARE(st->cue(s.c2)->layers.size(), 3);
    const quint32 efxId = st->cue(s.c2)->layers.last().target.function;
    EFX *efx = qobject_cast<EFX *>(m_doc->function(efxId));
    QVERIFY(efx != nullptr);
    QCOMPARE(efx->fixtures().size(), 2);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c2)->layers.size(), 2);
    QVERIFY(m_doc->function(efxId) == nullptr);
    QVERIFY(st->redo());
    QCOMPARE(st->cue(s.c2)->layers.size(), 3);
    QVERIFY(qobject_cast<EFX *>(m_doc->function(efxId)) != nullptr);
    QCOMPARE(qobject_cast<EFX *>(m_doc->function(efxId))->fixtures().size(), 2);
    QVERIFY(m_doc->functions().size() >= before);
    efx = nullptr;          // undone and redone: another object, the same id
    QTRY_VERIFY(layerNamed(bench->stack(), m_doc->function(efxId)->name()) >= 0);

    // Removing it from the cue: one step; the EFX stays in the show.
    const int efxRow = layerNamed(bench->stack(), m_doc->function(efxId)->name());
    QVERIFY(bench->stack()->removeLayers({ efxRow }));
    QCOMPARE(st->cue(s.c2)->layers.size(), 2);
    QVERIFY(m_doc->function(efxId) != nullptr);
}

/****************************************************************************
 * Pictures on real cues (not part of the run unless asked for)
 ****************************************************************************/

namespace
{
/* Esc as the user presses it: to whatever has the focus (the window's
   own focus widget when that's what it is). */
void pressEsc(QWidget *where)
{
    QWidget *w = where;
    if (w->focusProxy() != nullptr)
        w = w->focusProxy();
    QTest::keyClick(w, Qt::Key_Escape);
}

QString currentKey(QTreeWidget *rows)
{
    QTreeWidgetItem *it = rows->currentItem();
    return it == nullptr ? QString() : it->data(0, ProgrammingOutline::KeyRole).toString();
}
}

void ShowTreeWorkbench_Test::escBacksOutOfAPaletteInBuild()
{
    const Show s = SHOW();
    Scene *mine = new Scene(m_doc);
    mine->setName("Mine");
    m_doc->addFunction(mine);
    mine->addFixtureGroup(s.towers->id());
    mine->addPalette(s.half);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName("Red");
    red->setValue(QColor(Qt::red).name());
    m_doc->addPalette(red);

    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    pm.showFunction(mine->id());
    Workbench *bench = pm.workbench();
    QCOMPARE(bench->currentPage(), Workbench::ScenePage);
    // A target row selected: the page that shows, and the row, come back.
    QVERIFY(bench->selectRow(row(ProgrammingOutline::GroupRow, mine->id(), s.towers->id())));
    QCOMPARE(bench->currentPage(), Workbench::TargetPage);
    const QString selected = currentKey(bench->rows());
    QVERIFY(!selected.isEmpty());

    // Build ▸ Palettes ▸ Color: double-click Red -- the Look Editor over
    // the page, ↩ Back on it.
    pm.setSection(ProgrammingManager::PalettesSection);
    QTreeWidgetItem *redItem = pm.m_paletteTree->paletteItem(red);
    QVERIFY(redItem != nullptr);
    pm.revealPalette(red->id());
    pm.m_paletteTree->setFocus(Qt::OtherFocusReason);
    QCoreApplication::processEvents();
    emit pm.m_paletteTree->itemDoubleClicked(pm.m_paletteTree->paletteItem(red), 0);
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    QCOMPARE(bench->currentPaletteId(), red->id());
    LookEditor *look = bench->lookEditor();
    QToolButton *back = look->findChild<QToolButton *>("lookBack");
    QVERIFY(back != nullptr && back->isVisible());
    QCOMPARE(look->backText(), QString("↩ Back"));

    // An edit, made live.
    QColorDialog *picker = look->findChild<QColorDialog *>("lookColor");
    QVERIFY(picker != nullptr && picker->isVisible());
    const QString before = red->value().toString();
    picker->setCurrentColor(QColor(Qt::green));
    const QString edited = red->value().toString();
    QVERIFY(edited != before);
    QColor rgb, wauv;
    QVERIFY(QLCPalette::stringToColor(edited, rgb, wauv));
    QCOMPARE(rgb, QColor(Qt::green));
    const QString editedName = red->name();

    // Esc from the list (where the focus stays after the double-click):
    // the page that was showing, the row still selected, the edit kept.
    pm.m_paletteTree->setFocus(Qt::OtherFocusReason);
    pressEsc(pm.m_paletteTree);
    QCOMPARE(bench->currentPage(), Workbench::TargetPage);
    QCOMPARE(currentKey(bench->rows()), selected);
    QVERIFY(bench->rows()->currentItem()->isSelected());
    QCOMPARE(red->value().toString(), edited);
    QVERIFY(!back->isVisible());
    // Nothing more to back out of in Build: Esc goes on, nothing changes.
    pressEsc(bench->rows());
    QCOMPARE(bench->currentPage(), Workbench::TargetPage);
    QCOMPARE(bench->loadedFunction(), mine->id());

    // Esc inside the colour picker: the picker (a QColorDialog) used to
    // take it and hide itself -- as any embedded QColorDialog does:
    {
        QWidget host;
        QColorDialog *bare = new QColorDialog(&host);
        bare->setOptions(QColorDialog::NoButtons | QColorDialog::DontUseNativeDialog);
        bare->setWindowFlags(Qt::Widget);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        QTest::keyClick(bare, Qt::Key_Escape);
        QVERIFY(bare->isHidden());
    }
    // Now it backs out, the picker still there.
    QCoreApplication::processEvents();
    emit pm.m_paletteTree->itemDoubleClicked(pm.m_paletteTree->paletteItem(red), 0);
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    QLineEdit *hex = nullptr;
    for (QLineEdit *e : picker->findChildren<QLineEdit *>())
        if (e->isVisible())
            hex = e;
    QVERIFY(hex != nullptr);
    hex->setFocus(Qt::OtherFocusReason);
    QTest::keyClick(hex, Qt::Key_Escape);
    QCOMPARE(bench->currentPage(), Workbench::TargetPage);
    QVERIFY(!picker->isHidden());
    QCOMPARE(currentKey(bench->rows()), selected);

    // ↩ Back, clicked, does the same.
    QCoreApplication::processEvents();
    emit pm.m_paletteTree->itemDoubleClicked(pm.m_paletteTree->paletteItem(red), 0);
    QVERIFY(back->isVisible());
    back->click();
    QCOMPARE(bench->currentPage(), Workbench::TargetPage);

    // A look row of the scene's own is the rows' page: no ↩ Back, and Esc
    // there goes nowhere.
    QVERIFY(bench->selectRow(row(ProgrammingOutline::PaletteRow, mine->id(), s.half)));
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    QVERIFY(!back->isVisible());
    pressEsc(bench->rows());
    QCOMPARE(bench->currentPage(), Workbench::LookPage);

    // A rename in the palette list: Esc cancels only the rename.
    QCoreApplication::processEvents();
    emit pm.m_paletteTree->itemDoubleClicked(pm.m_paletteTree->paletteItem(red), 0);
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    pm.revealPalette(red->id());
    QCOMPARE(pm.m_paletteTree->currentItem(), pm.m_paletteTree->paletteItem(red));
    pm.m_paletteTree->setFocus(Qt::OtherFocusReason);
    QTest::keyClick(pm.m_paletteTree, Qt::Key_F2);       // rename in place
    auto renameEditor = [&pm]() -> QLineEdit * {
        for (QLineEdit *e : pm.m_paletteTree->viewport()->findChildren<QLineEdit *>())
            if (e->isVisible())
                return e;
        return nullptr;
    };
    QLineEdit *rename = renameEditor();
    QVERIFY(rename != nullptr);
    rename->setText("Not Red");
    QTest::keyClick(rename, Qt::Key_Escape);
    QTRY_VERIFY(renameEditor() == nullptr);
    QCOMPARE(red->name(), editedName);
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    QVERIFY(back->isVisible());
    pressEsc(pm.m_paletteTree);
    QCOMPARE(bench->currentPage(), Workbench::LookPage);     // back to the look row's own
    QCOMPARE(bench->currentPaletteId(), s.half);
}

void ShowTreeWorkbench_Test::escBacksOutOfALayoutAndAnOpenedLayer()
{
    const Show s = SHOW();
    Scene *mine = new Scene(m_doc);
    mine->setName("Mine");
    m_doc->addFunction(mine);
    mine->addFixtureGroup(s.towers->id());
    mine->addPalette(s.half);
    Scene *other = new Scene(m_doc);
    other->setName("Other");
    m_doc->addFunction(other);
    Collection *coll = new Collection(m_doc);
    coll->setName("Both");
    m_doc->addFunction(coll);
    coll->addFunction(mine->id());
    coll->addFunction(other->id());

    Workbench bench(m_doc);
    bench.resize(1200, 800);
    bench.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bench));

    // A group's layout from a scene: ← Back to it; Esc too.
    bench.load(mine->id());
    QCOMPARE(bench.currentPage(), Workbench::ScenePage);
    bench.showGroupLayout(s.towers->id());
    QCOMPARE(bench.currentPage(), Workbench::FunctionPage);
    QPushButton *groupBack = bench.findChild<QPushButton *>("workbenchGroupBack");
    QVERIFY(groupBack != nullptr && groupBack->isVisible());
    QCOMPARE(groupBack->text(), QString("← Back to Mine"));
    pressEsc(bench.m_funcEditor);
    QCOMPARE(bench.currentPage(), Workbench::ScenePage);
    QCOMPARE(bench.currentSceneId(), mine->id());

    // With no scene open before: ← Back, to the empty page.
    {
        Workbench fresh(m_doc);
        fresh.resize(1200, 800);
        fresh.show();
        QVERIFY(QTest::qWaitForWindowExposed(&fresh));
        fresh.showGroupLayout(s.towers->id());
        QPushButton *freshBack = fresh.findChild<QPushButton *>("workbenchGroupBack");
        QVERIFY(freshBack != nullptr && freshBack->isVisible());
        QCOMPARE(freshBack->text(), QString("← Back"));
        pressEsc(fresh.m_funcEditor);
        QCOMPARE(fresh.currentPage(), Workbench::EmptyPage);
        QVERIFY(freshBack->isHidden());
    }

    // ▣ Open a layer of the collection, Esc: ↩ to the collection, the row
    // selected again.
    bench.load(coll->id());
    const int otherLayer = layerNamed(bench.stack(), "Other");
    QVERIFY(otherLayer >= 0);
    QVERIFY(bench.selectRow(row(ProgrammingOutline::SceneRow, other->id(), other->id())));
    const QString selected = currentKey(bench.rows());
    bench.openSelected();
    QCOMPARE(bench.loadedFunction(), other->id());
    QVERIFY(bench.canGoBack());
    bench.rows()->setFocus(Qt::OtherFocusReason);
    pressEsc(bench.rows());
    QCOMPARE(bench.loadedFunction(), coll->id());
    QCOMPARE(currentKey(bench.rows()), selected);
    QVERIFY(!bench.canGoBack());
    // Nowhere left: Esc goes on, nothing changes.
    pressEsc(bench.rows());
    QCOMPARE(bench.loadedFunction(), coll->id());
}

void ShowTreeWorkbench_Test::escBacksOutInTheShowTree()
{
    const Show s = SHOW();
    {
        // Undocked: the Look Editor under the page; ↩ Back and Esc close it.
        ShowTreeView view(nullptr, m_doc);
        view.resize(1400, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        view.selectNode(s.towersLayer2, s.c2);
        view.editPalette(s.low);
        LookEditor *look = view.m_lookEditor;
        QVERIFY(look->isVisible());
        QCOMPARE(look->backText(), QString("↩ Back"));
        view.m_tree->setFocus(Qt::OtherFocusReason);
        pressEsc(view.m_tree);
        QVERIFY(!look->isVisible());
        QCOMPARE(view.currentId(), s.towersLayer2);
        QCOMPARE(view.currentCueId(), s.c2);
        view.editPalette(s.low);
        QVERIFY(look->isVisible());
        look->findChild<QToolButton *>("lookBack")->click();
        QVERIFY(!look->isVisible());
        // Esc with nothing open: nothing happens (no Look Editor, no undock).
        pressEsc(view.m_tree);
        QCOMPARE(view.currentId(), s.towersLayer2);
    }

    // Docked: a palette over the layer's page, then ↩ Show Tree.
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    const Workbench::Page page = bench->currentPage();
    const QString selected = currentKey(bench->rows());
    view.editPalette(s.half);
    QCOMPARE(bench->currentPage(), Workbench::LookPage);
    QCOMPARE(bench->currentPaletteId(), s.half);
    view.m_tree->setFocus(Qt::OtherFocusReason);
    pressEsc(view.m_tree);
    QCOMPARE(bench->currentPage(), page);
    QCOMPARE(currentKey(bench->rows()), selected);
    QVERIFY(view.isWorkbenchDocked());
    // Esc again, from the Workbench's rows: the page back, the layer selected.
    bench->rows()->setFocus(Qt::OtherFocusReason);
    pressEsc(bench->rows());
    QTRY_VERIFY(!view.isWorkbenchDocked());
    QVERIFY(pageSplitter(&view)->isVisible());
    QCOMPARE(view.currentId(), s.towersLayer2);
    QCOMPARE(view.currentCueId(), s.c2);
}

/* Docked: a palette opened over a layer's page goes when the tree goes to
   another cue, as the page's own does undocked. */
void ShowTreeWorkbench_Test::aPaletteClosesOnAnotherCue()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    view.editPalette(s.half);
    QCOMPARE(bench->currentPaletteId(), s.half);
    QVERIFY(view.selectNode(s.c1));
    QVERIFY(view.isWorkbenchDocked());
    QVERIFY(bench->currentPaletteId() != s.half);
    QVERIFY(bench->currentPage() != Workbench::LookPage);
    QVERIFY(view.m_lookEditor->isHidden());
}

void ShowTreeWorkbench_Test::theEditIsAllThatShowsOverARunningList()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    /* The rig views' model: each fixture's values, as App feeds them from
       what the universe sends (App::slotUniverseWritten). */
    connect(m_doc->inputOutputMap(), &InputOutputMap::universeWritten, this,
            [this](quint32 idx, const QByteArray &ua) {
                for (Fixture *fx : m_doc->fixtures())
                    if (fx->isPatched() && fx->universe() == idx)
                        fx->setChannelValues(ua);
            });
    auto rig = [this]() {
        QList<int> out;
        for (int i = 0; i < 4; ++i)
        {
            const QByteArray v = m_doc->fixture(m_fixtures[i])->channelValues();
            out << (v.isEmpty() ? 0 : int(uchar(v.at(0))));
        }
        return out;
    };
    const QList<int> dark({ 0, 0, 0, 0 });

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // GO in Design: the list runs cue One for real.
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(m_doc->showControl() != nullptr);
    m_doc->showControl()->go(chaser, 0);
    settle(m_doc, 4);
    QCoreApplication::processEvents();
    QCOMPARE(settle(m_doc, 2).mid(0, 4), QList<int>({ 255, 255, 128, 128 }));
    QCOMPARE(rig(), QList<int>({ 255, 255, 128, 128 }));

    // Cue Two picked in the tree: it is what shows (the run held off stage).
    QVERIFY(view.selectNode(s.c2));
    QCOMPARE(settle(m_doc, 2).mid(0, 4), QList<int>({ 51, 51, 128, 128 }));
    QVERIFY(st->runHeldOffStage());

    // "I disabled USTs tracking": released in One, it leaves Two -- dark on
    // the rig, and in the rig views' model, at the next frame.
    QVERIFY(st->setLayerRelease(s.c1, s.ustsLayer1, true));
    QCOMPARE(settle(m_doc, 1).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    QCOMPARE(rig(), QList<int>({ 51, 51, 0, 0 }));
    QVERIFY(chaser->isRunning());

    // An empty hit selected: Two stays up under it, not the run's look.
    QVERIFY(view.selectNode(s.c2));
    const quint32 hit = view.newHit();
    QVERIFY(hit != invalidId());
    QCOMPARE(st->previewedCue(), hit);
    QCOMPARE(st->previewUnderCue(), s.c2);
    QVERIFY2(view.previewText().contains(" is not fired: "), qPrintable(view.previewText()));
    QCOMPARE(settle(m_doc, 2).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    QCOMPARE(rig(), QList<int>({ 51, 51, 0, 0 }));
    // Solo on it, on its page: the hit alone, so nothing.
    QToolButton *pageSolo = view.findChild<QToolButton *>("stCueSolo");
    QVERIFY(pageSolo != nullptr && pageSolo->isEnabled());
    pageSolo->click();
    QVERIFY(pageSolo->isChecked());
    QCOMPARE(settle(m_doc, 2).mid(0, 4), dark);

    // Docked, the Workbench's own Solo on the hit: nothing either.
    QVERIFY(view.openInWorkbench(hit));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    bench->m_soloBtn->click();
    QVERIFY(bench->isSolo());
    QVERIFY(st->runHeldOffStage());
    QCOMPARE(settle(m_doc, 2).mid(0, 4), dark);
    QCOMPARE(rig(), dark);

    // Solo on Two's Towers layer: only it, though the run plays One there.
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    if (!bench->isSolo())
        bench->m_soloBtn->click();
    QVERIFY(bench->isSolo());
    QCOMPARE(settle(m_doc, 2).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    bench->m_soloBtn->click();
    QVERIFY(!bench->isSolo());
    QCOMPARE(settle(m_doc, 2).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));

    // Leaving the tab: the run is the stage again, as GO left it.
    view.hide();
    QVERIFY(!st->runHeldOffStage());
    QCOMPARE(settle(m_doc, 3).mid(0, 4), QList<int>({ 255, 255, 128, 128 }));
    QCOMPARE(rig(), QList<int>({ 255, 255, 128, 128 }));
    chaser->stop(FunctionParent::master());
}

/* The owner, 2026-12-23: a cue picked in the Show Tree was on view while the
   footer named the list's first cue. The camera tag names what the rig
   pictures show, in every way there is to put something there. */
void ShowTreeWorkbench_Test::theCameraTagSaysWhatIsOnView()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    auto tag = [this]() { return OnView::now(m_doc).text(); };
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    const QString one = st->cueLabel(*st->cueList(s.list), 0);
    const QString two = st->cueLabel(*st->cueList(s.list), 1);
    QVERIFY(one.contains("One") && two.contains("Two"));

    // Nothing picked, nothing running.
    QCOMPARE(tag(), QString("Nothing playing"));
    QVERIFY(OnView::whyNextIsNot(m_doc).isEmpty());

    // A cue picked: it, and the footer's Next (One) is not it.
    st->pickCue(s.c2);
    QCOMPARE(tag(), "PREVIEW \u00b7 " + two);
    QVERIFY2(OnView::whyNextIsNot(m_doc).contains(two), qPrintable(OnView::whyNextIsNot(m_doc)));
    // A hit fired over it is on the picture too.
    const quint32 fired = st->addHit(HitScope::Cue, s.c2, "Bump");
    const quint32 bumped = st->addLayer(fired, st->cue(s.c2)->layers.first().target);
    QVERIFY(st->setLayerLook(fired, bumped, st->lookForPalette(s.full)));
    Function *bump = m_doc->function(st->cue(fired)->collection);
    QVERIFY(bump != nullptr);
    bump->start(m_doc->masterTimer(), FunctionParent::master());
    settle(m_doc, 2);
    QVERIFY2(tag().startsWith("PREVIEW \u00b7 " + two + " + ") && tag().contains("Bump"), qPrintable(tag()));
    bump->stop(FunctionParent::master());
    settle(m_doc, 3);
    QCOMPARE(tag(), "PREVIEW \u00b7 " + two);
    // The very cue GO plays next: nothing to doubt.
    st->pickCue(s.c1);
    QCOMPARE(tag(), "PREVIEW \u00b7 " + one);
    QVERIFY(OnView::whyNextIsNot(m_doc).isEmpty());

    // One layer alone, and the cue without one.
    st->setPreviewSolo(s.c1, s.towersLayer1);
    QCOMPARE(tag(), "PREVIEW \u00b7 Solo: Towers in " + one);
    st->setPreviewSolo(invalidId(), invalidId());
    st->setPreviewMute(s.c1, s.ustsLayer1, true);
    QCOMPARE(tag(), "PREVIEW \u00b7 " + one + " without USTs");
    st->clearPreviewMutes();
    QCOMPARE(tag(), "PREVIEW \u00b7 " + one);

    // Blind in Design: the picture shows it, the lights don't.
    m_doc->inputOutputMap()->setOutputInhibited(true);
    QCOMPARE(tag(), "BLIND \u00b7 " + one);
    m_doc->inputOutputMap()->setOutputInhibited(false);

    // GO takes the stage; a pick takes the picture back, over the run.
    sc->go(chaser, 0);
    settle(m_doc, 4);
    QTRY_COMPARE(tag(), "LIVE \u00b7 " + one);
    QVERIFY(OnView::whyNextIsNot(m_doc).isEmpty());
    st->pickCue(s.c2);
    settle(m_doc, 2);
    QCOMPARE(tag(), "PREVIEW \u00b7 " + two);
    QVERIFY(chaser->isRunning());
    st->stopPreview();
    settle(m_doc, 2);
    QCOMPARE(tag(), "LIVE \u00b7 " + one);

    // A button's scene beside it is on the picture too.
    Scene *extra = new Scene(m_doc);
    extra->setName("Work lights");
    extra->setValue(m_fixtures[4], 0, 200);
    m_doc->addFunction(extra);
    extra->start(m_doc->masterTimer(), FunctionParent::master());
    settle(m_doc, 2);
    QCOMPARE(tag(), "LIVE \u00b7 " + one + " + Work lights");
    extra->stop(FunctionParent::master());
    chaser->stop(FunctionParent::master());
    settle(m_doc, 3);
    QCOMPARE(tag(), QString("Nothing playing"));

    // A hit picked: by its own number and name, over the cue it hangs from.
    const quint32 hit = st->addHit(HitScope::Cue, s.c2, "Stab");
    QVERIFY(hit != invalidId());
    st->pickCue(hit);
    QCOMPARE(tag(), "PREVIEW \u00b7 " + st->hitCode(hit) + " Stab over " + two);
    st->stopPreview();
    settle(m_doc, 2);

    // The Workbench's own Solo: that layer, though no cue previews.
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1400, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
        view.dockedWorkbench()->m_soloBtn->click();
        QVERIFY(view.dockedWorkbench()->isSolo());
        settle(m_doc, 4);
        QCOMPARE(tag(), QString("PREVIEW \u00b7 Solo: Towers"));
        view.dockedWorkbench()->m_soloBtn->click();
        settle(m_doc, 4);
        QCOMPARE(tag(), "PREVIEW \u00b7 " + two);
    }

    // Operate: the stage, whatever is selected; Blind there is the cue in
    // edit. The footer's Next is never in doubt.
    m_doc->setMode(Doc::Operate);
    st->previewCue(s.c2);
    settle(m_doc, 2);
    QCOMPARE(tag(), QString("LIVE \u00b7 nothing playing"));
    sc->go(chaser, 0);
    settle(m_doc, 4);
    QTRY_COMPARE(tag(), "LIVE \u00b7 " + one);
    QVERIFY(OnView::whyNextIsNot(m_doc).isEmpty());
    OnView::setBlindView(true);
    QCOMPARE(tag(), "BLIND \u00b7 " + two);
    QVERIFY(OnView::whyNextIsNot(m_doc).isEmpty());
    OnView::setBlindView(false);
    chaser->stop(FunctionParent::master());
    m_doc->setMode(Doc::Design);
}

namespace
{
/** A function that is slow to stop: Function::stop() has dropped its parent, not
 *  yet marked it stopped, and holds its lock until the tag is being asked. */
class SlowToStop final : public Function
{
public:
    explicit SlowToStop(Doc *doc) : Function(doc, Function::Undefined) {}
    Function *createCopy(Doc *, bool) override { return nullptr; }
    std::atomic<bool> stopping{false};
    std::atomic<bool> looking{false};

protected:
    void stopRequested() override
    {
        stopping = true;
        QElapsedTimer t;
        t.start();
        while (!looking && t.elapsed() < 2000)
            QThread::usleep(50);
        QThread::msleep(5);     // the look is at this function by now
    }
};

/** A function that ends by itself while the tag looks at it: as the tag asks
 *  whether it is a Timeline's show (the cast asks metaObject()), after it
 *  asked whether it was stopped. */
class EndsAtALook final : public Function
{
public:
    explicit EndsAtALook(Doc *doc) : Function(doc, Function::Undefined) {}
    Function *createCopy(Doc *, bool) override { return nullptr; }
    const QMetaObject *metaObject() const override
    {
        if (endNow)
        {
            endNow = false;
            const_cast<EndsAtALook *>(this)->stop(FunctionParent(FunctionParent::Function, id()));
        }
        return Function::metaObject();
    }
    mutable bool endNow = false;
};
}

/* A show stopping while the tag looks (train gate, 2026-12-29): the timer
   thread stopped the show's scene between "is it stopped?" and "did a parent
   start it?", and for one look the scene read as playing by itself. */
void ShowTreeWorkbench_Test::theCameraTagNeverNamesAStoppingShowsChild()
{
    SlowToStop *wash = new SlowToStop(m_doc);
    wash->setName("Wash");
    QVERIFY(m_doc->addFunction(wash));
    const FunctionParent parent(FunctionParent::Function, wash->id() + 1000);

    for (int i = 0; i < 10; ++i)
    {
        wash->stopping = false;
        wash->looking = false;
        wash->start(m_doc->masterTimer(), parent);
        settle(m_doc, 2);
        QVERIFY(wash->isRunning());
        QCOMPARE(OnView::now(m_doc).text(), QString("Nothing playing"));    // its parent's to name

        std::thread timer([wash, parent]() { wash->stop(parent); });
        while (!wash->stopping)
            QThread::usleep(50);
        wash->looking = true;
        const QString seen = OnView::now(m_doc).text();
        timer.join();
        QCOMPARE(seen, QString("Nothing playing"));
        settle(m_doc, 2);
        QVERIFY(!wash->isRunning());
    }
}

/* The same for a preview: one that ends by itself (a song, a Once effect)
   let go of its preview while the tag looked, and read as LIVE. */
void ShowTreeWorkbench_Test::theCameraTagNeverCallsAnEndingPreviewLive()
{
    EndsAtALook *strobe = new EndsAtALook(m_doc);
    strobe->setName("Strobe");
    QVERIFY(m_doc->addFunction(strobe));
    strobe->start(m_doc->masterTimer(), FunctionParent::preview(1));
    settle(m_doc, 2);
    QVERIFY(strobe->isRunning());
    QCOMPARE(OnView::now(m_doc).text(), QString("PREVIEW \u00b7 Strobe"));

    strobe->endNow = true;
    QCOMPARE(OnView::now(m_doc).text(), QString("PREVIEW \u00b7 Strobe"));
    QVERIFY(!strobe->endNow);
    QVERIFY(strobe->stopped());
    QCOMPARE(OnView::now(m_doc).text(), QString("Nothing playing"));
    settle(m_doc, 2);
    QVERIFY(!strobe->isRunning());
}

/* STOP ALL in Design with a cue open in the Workbench (thread 2026-12-23):
   the list stopping told the Workbench "changed", which previewed its cue
   again -- the first press put the Show Tree's cue on stage, and only the
   second one left it dark. One press is enough; a click on the cue (the one
   already selected too) puts it on stage again. */
void ShowTreeWorkbench_Test::stopAllStaysStoppedUntilACueIsClicked_data()
{
    QTest::addColumn<bool>("docked");
    QTest::addColumn<bool>("pickedOverTheRun");
    QTest::addColumn<bool>("fade");
    QTest::newRow("docked, GO has the stage") << true << false << false;
    QTest::newRow("docked, the cue picked over the run") << true << true << false;
    QTest::newRow("the page, GO has the stage") << false << false << false;
    QTest::newRow("the page, the cue picked over the run") << false << true << false;
    QTest::newRow("docked, Fade and stop") << true << true << true;
}

void ShowTreeWorkbench_Test::stopAllStaysStoppedUntilACueIsClicked()
{
    QFETCH(bool, docked);
    QFETCH(bool, pickedOverTheRun);
    QFETCH(bool, fade);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const QList<int> dark({ 0, 0, 0, 0 });
    const QList<int> two({ 51, 51, 128, 128 });

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(s.c2));
    if (docked)
        QVERIFY(view.openInWorkbench(s.c2));

    auto clickCue = [&view](quint32 cueId) {
        QTreeWidgetItem *item = view.findItem(cueId, 0xFFFFFFFF);
        QVERIFY(item != nullptr);
        view.m_tree->scrollToItem(item);
        const QRect r = view.m_tree->visualItemRect(item);
        QVERIFY(r.isValid());
        QTest::mouseClick(view.m_tree->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(r.left() + 20, r.center().y()));
    };
    auto frames = [this]() {
        for (int i = 0; i < 4; ++i)     // the stops land on a tick, told of on the event loop
        {
            settle(m_doc, 2);
            QCoreApplication::processEvents();
        }
        return settle(m_doc, 2).mid(0, 4);
    };

    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    m_doc->showControl()->go(chaser, 0);
    QCOMPARE(frames(), QList<int>({ 255, 255, 128, 128 }));
    if (pickedOverTheRun)
    {
        clickCue(s.c2);
        QCOMPARE(frames(), two);
        QVERIFY(chaser->isRunning());
    }

    // One press, and it stays stopped.
    if (fade)
    {
        // MasterTimer::fadeAndStopAll() waits for the timer's thread.
        m_doc->masterTimer()->start();
        FixtureRest::stopAll(m_doc, 40);
        m_doc->masterTimer()->stop();
    }
    else
    {
        QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    }
    QCOMPARE(frames(), dark);
    QVERIFY(!chaser->isRunning());
    // Looking at the tab again puts nothing back either.
    view.hide();
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(20);
    QCOMPARE(frames(), dark);

    // A click on the cue selected already: it is on stage, no list started.
    clickCue(s.c2);
    QCOMPARE(frames(), two);
    QVERIFY(!chaser->isRunning());

    // Stopped again, a click on another cue.
    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    QCOMPARE(frames(), dark);
    clickCue(s.c1);
    QCOMPARE(frames(), QList<int>({ 255, 255, 128, 128 }));

    // And GO still runs the list from there.
    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    QCOMPARE(frames(), dark);
    m_doc->showControl()->go(chaser, 1);
    QCOMPARE(frames(), two);
    QVERIFY(chaser->isRunning());

    // Operate: STOP ALL, and a click in the tree reaches no light.
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    QCOMPARE(frames(), dark);
    clickCue(s.c1);
    clickCue(s.c1);
    QCOMPARE(frames(), dark);
    view.hide();
}

/* Owner, 2026-12-23: "every time I hit stop and play it cycles to the top of
   the tree". The cue picked in the tree, or the one the list stopped on, is
   where GO starts; Shift + Back selects the first cue. */
void ShowTreeWorkbench_Test::stopThenGoStaysOnTheCueInTheTree()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    auto run = [&](ShowControl::Command command) {
        QVERIFY(sc->execute({ command, QString(), QString(), chaser->id() }));
        for (int i = 0; i < 4; ++i)
        {
            settle(m_doc, 2);
            QCoreApplication::processEvents();
        }
    };

    // Picked, never run: GO plays it, not the first.
    QVERIFY(view.selectNode(s.c2));
    run(ShowControl::Go);
    QCOMPARE(chaser->currentStepIndex(), 1);
    run(ShowControl::Stop);
    QVERIFY(!chaser->isRunning());
    QCOMPARE(view.currentCueId(), s.c2);
    run(ShowControl::Go);
    QCOMPARE(chaser->currentStepIndex(), 1);
    QCOMPARE(view.currentCueId(), s.c2);

    // Picked while the list plays: Stop leaves the pick next.
    QVERIFY(view.selectNode(s.c1));
    run(ShowControl::Stop);
    QCOMPARE(sc->standbyStep(chaser), 0);
    QVERIFY(view.selectNode(s.c2));
    QCOMPARE(sc->standbyStep(chaser), 1);

    // A cue put in before it: the same cue is still next.
    const quint32 added = st->addCue(s.list, 0, "Between");
    QVERIFY(added != ShowTree::invalidId());
    QCOMPARE(st->cueOfStep(s.list, sc->standbyStep(chaser)), s.c2);

    run(ShowControl::ToStart);
    QCOMPARE(view.currentCueId(), s.c1);
    QCOMPARE(sc->standbyStep(chaser), 0);
    QVERIFY(!chaser->isRunning());

    // After STOP ALL it only moves: the stage stays off.
    QVERIFY(view.selectNode(s.c2));
    QVERIFY(sc->allOff(ShowControl::RouteKey));
    settle(m_doc, 4);
    run(ShowControl::ToStart);
    QCOMPARE(view.currentCueId(), s.c1);
    QCOMPARE(settle(m_doc, 4).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));

    // Operate: a pick in the tree is no place to start.
    m_doc->setMode(Doc::Operate);
    QVERIFY(view.selectNode(s.c2));
    QCOMPARE(sc->standbyStep(chaser), 0);
    view.hide();
}

/* The other two that start the cue by themselves: the preview on Auto comes
   back on stage as the list stops, and the Workbench's Solo plays its layer. */
void ShowTreeWorkbench_Test::stopAllStaysStoppedWithThePreviewOnAuto()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const QVariant was = QSettings().value(ShowTreeView::previewWhereKey());
    auto back = qScopeGuard([was]() {
        if (was.isValid())
            QSettings().setValue(ShowTreeView::previewWhereKey(), was);
        else
            QSettings().remove(ShowTreeView::previewWhereKey());
    });
    QSettings().setValue(ShowTreeView::previewWhereKey(), QStringLiteral("auto"));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(s.c2));
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    m_doc->showControl()->go(chaser, 0);
    settle(m_doc, 4);
    QCoreApplication::processEvents();
    view.refreshLiveCues();                 // the view's own timer
    QCOMPARE(settle(m_doc, 4).mid(0, 4), QList<int>({ 255, 255, 128, 128 }));
    QVERIFY(view.previewScreensOnly());

    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    settle(m_doc, 4);
    QCoreApplication::processEvents();
    view.refreshLiveCues();
    QVERIFY(!view.previewScreensOnly());
    QCOMPARE(settle(m_doc, 4).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    view.hide();
}

void ShowTreeWorkbench_Test::stopAllStaysStoppedInSolo()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    m_doc->showControl()->go(chaser, 0);
    settle(m_doc, 4);
    QCoreApplication::processEvents();
    bench->playPicked();
    bench->m_soloBtn->click();
    QVERIFY(bench->isSolo());
    QCOMPARE(settle(m_doc, 4).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));

    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    for (int i = 0; i < 4; ++i)
    {
        settle(m_doc, 2);
        QCoreApplication::processEvents();
    }
    QCOMPARE(settle(m_doc, 2).mid(0, 4), QList<int>({ 0, 0, 0, 0 }));
    QVERIFY(bench->m_onRig->text().startsWith("■ Stopped"));
    QCOMPARE(bench->m_playBtn->text(), QString("Play"));
    bench->m_playBtn->click();
    QCOMPARE(settle(m_doc, 4).mid(0, 4), QList<int>({ 51, 51, 0, 0 }));
    view.hide();
}

namespace
{
/* Ticks and the event loop, as the stops land; then what the rig gets. */
QList<int> rig(Doc *doc)
{
    for (int i = 0; i < 4; ++i)
    {
        settle(doc, 2);
        QCoreApplication::processEvents();
    }
    return settle(doc, 2).mid(0, 4);
}

void clickRow(ShowTreeView &view, quint32 id, quint32 cueId = 0xFFFFFFFF)
{
    QTreeWidgetItem *item = view.findItem(id, cueId);
    QVERIFY(item != nullptr);
    for (QTreeWidgetItem *up = item->parent(); up != nullptr; up = up->parent())
        up->setExpanded(true);
    view.m_tree->scrollToItem(item);
    const QRect r = view.m_tree->visualItemRect(item);
    QVERIFY(r.isValid());
    QTest::mouseClick(view.m_tree->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.left() + 20, r.center().y()));
}
}

void ShowTreeWorkbench_Test::screensOnlyHoldsWithTheWorkbenchOpen()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const QList<int> dark({ 0, 0, 0, 0 }), one({ 255, 255, 128, 128 }), two({ 51, 51, 128, 128 });
    ShowTreeView view(nullptr, m_doc);
    auto back = qScopeGuard([&view]() { view.setPreviewScreensOnly(false); });
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setPreviewScreensOnly(true);
    clickRow(view, s.c1);
    QCOMPARE(rig(m_doc), dark);

    // Opened in the Workbench, and the next cue clicked: the rig views go
    // with it, no light does.
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    QCOMPARE(rig(m_doc), dark);
    clickRow(view, s.c2);
    QVERIFY(view.isWorkbenchDocked());
    QCOMPARE(rig(m_doc), dark);
    QCOMPARE(st->editedCue(), s.c2);
    clickRow(view, s.towersLayer2, s.c2);
    QCOMPARE(rig(m_doc), dark);
    clickRow(view, s.c1);
    QCOMPARE(rig(m_doc), dark);
    QCOMPARE(st->editedCue(), s.c1);

    // It says so, with the page's own pair (that one is hidden).
    QToolButton *stage = bench->findChild<QToolButton *>("workbenchOnStage");
    QToolButton *screens = bench->findChild<QToolButton *>("workbenchScreensOnly");
    QVERIFY(stage != nullptr && screens != nullptr);
    QVERIFY(stage->isVisible() && screens->isVisible() && screens->isEnabled());
    QVERIFY(screens->isChecked() && !stage->isChecked());
    QCOMPARE(bench->m_onRig->text(), QString("Not on stage"));
    QCOMPARE(bench->m_playBtn->text(), QString("Play"));
    if (qEnvironmentVariableIsSet("QLC_SHOT_DIR"))
        view.grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/screens-only-docked.png");

    // An edit shows in the rig views, not on the rig.
    st->setLayerLook(s.c1, s.ustsLayer1, st->lookForPalette(s.low));
    QCOMPARE(rig(m_doc), dark);
    QVERIFY(st->undo());

    // On stage: the cue in the Workbench plays, and the next one clicked.
    stage->click();
    QVERIFY(!view.previewScreensOnly());
    QCOMPARE(rig(m_doc), one);
    clickRow(view, s.c2);
    QCOMPARE(rig(m_doc), two);
    screens->click();
    QVERIFY(view.previewScreensOnly());
    QCOMPARE(rig(m_doc), dark);

    // Play asks for the stage, as on a cue's page: the preview is On stage.
    bench->m_playBtn->click();
    QCOMPARE(rig(m_doc), two);
    QVERIFY(!view.previewScreensOnly());
    QVERIFY(stage->isChecked());

    // Closed again: the page's pair has it as it was left.
    screens->click();
    QCOMPARE(rig(m_doc), dark);
    QVERIFY(view.closeWorkbench());
    QCOMPARE(rig(m_doc), dark);
    QVERIFY(view.previewScreensOnly());
    clickRow(view, s.c1);
    QCOMPARE(rig(m_doc), dark);

    // Build's own Workbench has no such pair.
    Workbench alone(m_doc);
    alone.show();
    QVERIFY(!alone.findChild<QToolButton *>("workbenchScreensOnly")->isVisible());
    view.hide();
}

void ShowTreeWorkbench_Test::screensOnlyHoldsAfterARunAndAStopAll()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const QList<int> dark({ 0, 0, 0, 0 }), one({ 255, 255, 128, 128 }), two({ 51, 51, 128, 128 });
    ShowTreeView view(nullptr, m_doc);
    auto back = qScopeGuard([&view]() { view.setPreviewScreensOnly(false); });
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setPreviewScreensOnly(true);
    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));

    // The list runs: its look stays, whatever is clicked.
    m_doc->showControl()->go(chaser, 0);
    QCOMPARE(rig(m_doc), one);
    clickRow(view, s.c1);
    clickRow(view, s.c2);
    QCOMPARE(rig(m_doc), one);
    QVERIFY(chaser->isRunning());

    // STOP ALL, then a click: dark, and On stage is still not GO.
    QVERIFY(m_doc->showControl()->allOff(ShowControl::RouteKey));
    QCOMPARE(rig(m_doc), dark);
    clickRow(view, s.c1);
    QCOMPARE(rig(m_doc), dark);
    clickRow(view, s.c2);
    QCOMPARE(rig(m_doc), dark);

    // Replay asks for the stage, as Play does.
    bench->replayPicked();
    QVERIFY(!view.previewScreensOnly());
    for (int i = 0; i < 100 && st->isReplaying(); ++i)
        play(m_doc, 50);
    QCOMPARE(play(m_doc, 200), two);

    // Operate never previews, whichever is on.
    m_doc->setMode(Doc::Operate);
    rig(m_doc);
    clickRow(view, s.c1);
    QCOMPARE(rig(m_doc), dark);
    QVERIFY(!bench->findChild<QToolButton *>("workbenchScreensOnly")->isEnabled());
    m_doc->setMode(Doc::Design);
    view.hide();
}

void ShowTreeWorkbench_Test::screensOnlyHoldsForAnEffectAndSolo()
{
    const Show s = SHOW();
    const QList<int> dark({ 0, 0, 0, 0 });
    ShowTreeView view(nullptr, m_doc);
    auto back = qScopeGuard([&view]() { view.setPreviewScreensOnly(false); });
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setPreviewScreensOnly(true);
    QVERIFY(view.openInWorkbench(s.c2, s.towersLayer2));
    Workbench *bench = view.dockedWorkbench();
    bench->m_soloBtn->click();
    QVERIFY(bench->isSolo());
    QCOMPARE(rig(m_doc), dark);
    // Play: the layer soloed, alone.
    bench->m_playBtn->click();
    QCOMPARE(rig(m_doc), QList<int>({ 51, 51, 0, 0 }));
    bench->findChild<QToolButton *>("workbenchScreensOnly")->click();
    QCOMPARE(rig(m_doc), dark);
    bench->m_soloBtn->click();
    QVERIFY(!bench->isSolo());
    QCOMPARE(rig(m_doc), dark);
    view.hide();
}

/* Rehearsal: the show has the stage, a cue clicked never takes it (his rule
   2026-12-23, "in design only"); Play shows it. */
void ShowTreeWorkbench_Test::inRehearsalAClickStaysOffTheStage_data()
{
    QTest::addColumn<bool>("docked");
    QTest::addColumn<bool>("running");
    QTest::newRow("the page, no list running") << false << false;
    QTest::newRow("the page, the list running") << false << true;
    QTest::newRow("docked, no list running") << true << false;
    QTest::newRow("docked, the list running") << true << true;
}

void ShowTreeWorkbench_Test::inRehearsalAClickStaysOffTheStage()
{
    QFETCH(bool, docked);
    QFETCH(bool, running);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const QList<int> one({ 255, 255, 128, 128 });
    const QList<int> two({ 51, 51, 128, 128 });
    const QList<int> show = running ? one : QList<int>({ 0, 0, 0, 0 });

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto clickCue = [&view](quint32 cueId, quint32 layerId = 0xFFFFFFFF) {
        QTreeWidgetItem *item = layerId == 0xFFFFFFFF ? view.findItem(cueId, 0xFFFFFFFF)
                                                      : view.findItem(layerId, cueId);
        QVERIFY(item != nullptr);
        view.m_tree->scrollToItem(item);
        const QRect r = view.m_tree->visualItemRect(item);
        QVERIFY(r.isValid());
        QTest::mouseClick(view.m_tree->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(r.left() + 20, r.center().y()));
    };
    auto frames = [this]() {
        for (int i = 0; i < 4; ++i)
        {
            settle(m_doc, 2);
            QCoreApplication::processEvents();
        }
        return settle(m_doc, 2).mid(0, 4);
    };
    auto play = [&]() {
        QToolButton *b = docked ? view.dockedWorkbench()->m_playBtn
                                : view.findChild<QToolButton *>("stCuePlay");
        QVERIFY(b != nullptr);
        QCOMPARE(b->text(), QString("Play"));
        b->click();
    };
    if (docked)
        QVERIFY(view.openInWorkbench(s.c1));

    m_doc->setRehearsalMode(true);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    if (running)
        m_doc->showControl()->go(chaser, 0);
    QCOMPARE(frames(), show);

    clickCue(s.c2);
    QCOMPARE(frames(), show);
    clickCue(s.c2);                         // the one selected already
    QCOMPARE(frames(), show);
    clickCue(s.c1);
    QCOMPARE(frames(), show);
    clickCue(s.c2);

    // Asked for: Play shows it; the next cue clicked gives the stage back.
    play();
    QCOMPARE(frames(), two);
    clickCue(s.c1);
    QCOMPARE(frames(), show);
    clickCue(s.c2);
    QCOMPARE(frames(), show);

    // Solo waits for Play too, and a layer clicked is a click.
    if (docked)
    {
        Workbench *bench = view.dockedWorkbench();
        clickCue(s.c2, s.towersLayer2);
        bench->m_soloBtn->click();
        QVERIFY(bench->isSolo());
        QCOMPARE(frames(), show);
        play();
        QCOMPARE(frames(), QList<int>({ 51, 51, 0, 0 }));
        clickCue(s.c1);
        QCOMPARE(frames(), show);
        bench = view.dockedWorkbench();
        if (bench->isSolo())
            bench->m_soloBtn->click();
        QCOMPARE(frames(), show);
    }

    // Design: a click shows, as ever.
    m_doc->setMode(Doc::Design);
    if (chaser->isRunning())
        chaser->stop(FunctionParent::master());
    frames();
    clickCue(s.c1);
    clickCue(s.c2);
    QCOMPARE(frames(), two);
    view.hide();
}

void ShowTreeWorkbench_Test::theWorkbenchRecordsAsACue()
{
    const Show s = SHOW();
    Scene *empty = new Scene(m_doc);
    empty->setName("Empty");
    m_doc->addFunction(empty);
    Scene *mine = new Scene(m_doc);
    mine->setName("Mine");
    m_doc->addFunction(mine);
    mine->addFixtureGroup(s.towers->id());
    mine->addPalette(s.half);

    QWidget window;
    window.resize(1500, 800);
    QTabWidget *tabs = new QTabWidget(&window);
    tabs->resize(1500, 800);
    ProgrammingManager *pm = new ProgrammingManager(tabs, m_doc);
    ShowTreeView *view = new ShowTreeView(tabs, m_doc);
    tabs->addTab(pm, "Build");
    tabs->addTab(view, "Show Tree");
    QPointer<ProgrammingManager> buildTab(pm);
    view->setWorkbenchLender(
        [buildTab]() -> Workbench * { return buildTab.isNull() ? nullptr : buildTab->lendWorkbench(); },
        [buildTab](Workbench *wb) { if (!buildTab.isNull()) buildTab->returnWorkbench(wb); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    Workbench *bench = pm->workbench();
    QToolButton *line = bench->findChild<QToolButton *>("workbenchRecordPointer");
    QVERIFY2(line != nullptr, "the way to Record is not a button");
    const QString shotDir = qEnvironmentVariable("WBP_SHOTS");
    auto shoot = [&](const QString &name) {
        if (shotDir.isEmpty())
            return;
        QDir().mkpath(shotDir);
        const QList<QSize> sizes({ QSize(1100, 700), QSize(1500, 800), QSize(1900, 1000) });
        for (const QSize &sz : sizes)
        {
            window.resize(sz);
            tabs->resize(sz);
            QTest::qWait(150);
            QVERIFY(window.grab().save(QDir(shotDir).filePath(QString("%1-%2x%3.png").arg(name).arg(sz.width()).arg(sz.height()))));
        }
    };

    // Nothing worth recording: hidden (UX-23).
    tabs->setCurrentWidget(pm);
    pm->showFunction(empty->id());
    QVERIFY(!bench->recordPointerWanted());
    QVERIFY(!line->isVisible());
    shoot("hidden");

    // A look with something in it: the button.
    pm->showFunction(mine->id());
    QTRY_VERIFY(line->isVisible());
    QCOMPARE(line->text(), QString("Record as a Cue"));
    shoot("shown");

    // None selected: the new cue goes at the end of the main list, plays the
    // scene itself, and is selected in the Show Tree.
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(view->currentCueId() == invalidId());
    QTest::mouseClick(line, Qt::LeftButton);
    QCOMPARE(st->cueList(s.list)->cues.size(), 3);
    const Cue made = st->cueList(s.list)->cues.last();
    QCOMPARE(made.name, QString("Mine"));
    QCOMPARE(made.layers.size(), 1);
    QCOMPARE(made.layers.first().target.function, mine->id());
    QCOMPARE(tabs->currentWidget(), view);
    QCOMPARE(view->currentCueId(), made.id);

    // On a cue (the Workbench docked in the Show Tree) there is no button.
    QVERIFY(view->openInWorkbench(s.c2));
    QVERIFY(pm->isWorkbenchLent());
    QVERIFY(!bench->recordPointerWanted());
    QVERIFY(!line->isVisible());
}

namespace
{
/* Build and the Show Tree as tabs, a scene of 77 on the Towers and another
   one, and the two ways to Record as a Cue. */
struct RecordRig
{
    QTabWidget tabs;
    ProgrammingManager *pm;
    ShowTreeView *view;

    explicit RecordRig(Doc *doc)
    {
        tabs.resize(1500, 800);
        pm = new ProgrammingManager(&tabs, doc);
        view = new ShowTreeView(&tabs, doc);
        tabs.addTab(pm, "Build");
        tabs.addTab(view, "Show Tree");
        // As the app: Build's Workbench is lent to the Show Tree.
        QPointer<ProgrammingManager> buildTab(pm);
        view->setWorkbenchLender(
            [buildTab]() -> Workbench * { return buildTab.isNull() ? nullptr : buildTab->lendWorkbench(); },
            [buildTab](Workbench *wb) { if (!buildTab.isNull()) buildTab->returnWorkbench(wb); });
        tabs.show();
    }
    ~RecordRig() { delete view; }       // first: it gives the Workbench back

    /** The scene's right-click item, chosen, with what is loaded left so. */
    QString fromMenu(quint32 sceneId)
    {
        ProgrammingOutline *nav = pm->m_outline;
        QTreeWidgetItem *item = nav->sceneItem(sceneId);
        if (item == nullptr)
            return "no row";
        {
            QSignalBlocker quiet(nav);
            nav->clearSelection();
            item->setSelected(true);
        }
        QMenu menu;
        nav->fillContextMenu(&menu, item);
        return choose(&menu, nav);
    }

    /** The same on the scene's row in the Show Tree's Library. */
    QString fromLibrary(quint32 sceneId)
    {
        QMetaObject::invokeMethod(view, "reloadLibrary");
        QTreeWidget *lib = view->library();
        QTreeWidgetItem *item = nullptr;
        for (QTreeWidgetItemIterator it(lib); *it && item == nullptr; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibFunction
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == sceneId)
                item = *it;
        if (item == nullptr)
            return "no row in the Library";
        lib->setCurrentItem(item);
        QMenu menu;
        view->fillLibraryMenu(&menu, item);
        return choose(&menu, lib);
    }

    static QString choose(QMenu *m, QWidget *over)
    {
        QMenu &menu = *m;
        QAction *a = menu.findChild<QAction *>("ctxRecordAsCue");
        if (a == nullptr)
            return "no Record as a Cue on the scene's menu";
        if (!a->isEnabled())
            return "greyed: " + a->toolTip();
        // Open on the screen, and clicked with the mouse.
        menu.popup(over->mapToGlobal(QPoint(5, 5)));
        bool done = false;
        QObject::connect(a, &QAction::triggered, &menu, [&done]() { done = true; });
        QTest::mouseClick(&menu, Qt::LeftButton, Qt::NoModifier, menu.actionGeometry(a).center());
        return done ? QString() : "the click did not choose the item";
    }

    QString fromButton(quint32 sceneId)
    {
        if (pm->workbench()->loadedFunction() != sceneId)
            pm->showFunction(sceneId);
        QToolButton *b = pm->workbench()->findChild<QToolButton *>("workbenchRecordPointer");
        if (b == nullptr || !b->isVisible() || !b->isEnabled())
            return "no Record as a Cue button";
        QTest::mouseClick(b, Qt::LeftButton);
        return QString();
    }
};

/* The stage and the running cue, held against what they were when it was
   made, at every tick: wherever the tree, the tabs, the selection or Play
   Live say they changed (inside the click: the real timer runs in its own
   thread, so it can tick there), and after(). */
struct StageWatch
{
    Doc *doc;
    quint32 list, running;
    QList<int> stage;
    QStringList moved;
    int ticks = 0;
    int channels = 6;           //!< how many of them, from the first, are held
    bool ticking = false;
    QObject guard;

    StageWatch(Doc *d, RecordRig &rig, quint32 listId)
        : doc(d), list(listId), running(d->showTree()->runningCue(listId)), stage(settle(d))
    {
        QObject::connect(d->showTree(), &ShowTreeController::changed, &guard, [this]() { tick("tree changed"); });
        QObject::connect(rig.view->tree(), &QTreeWidget::currentItemChanged, &guard, [this]() { tick("selected"); });
        QObject::connect(&rig.tabs, &QTabWidget::currentChanged, &guard, [this]() { tick("tab changed"); });
        QObject::connect(rig.pm->workbench(), &Workbench::playLiveChanged, &guard, [this]() { tick("Play Live changed"); });
        QObject::connect(rig.pm->workbench(), &Workbench::loaded, &guard, [this]() { tick("Workbench loaded"); });
    }
    void tick(const char *when)
    {
        if (ticking)
            return;
        ticking = true;
        const QList<int> now = settle(doc, 1);
        ++ticks;
        const quint32 cue = doc->showTree()->runningCue(list);
        if (now.mid(0, channels) != stage.mid(0, channels) || cue != running)
        {
            QStringList v;
            for (int c : now)
                v << QString::number(c);
            moved << QString("%1: %2, cue %3").arg(when, v.join(',')).arg(cue);
        }
        ticking = false;
    }
    /** Well after: what was queued by the click has run. */
    QString after()
    {
        for (int i = 0; i < 50; ++i)
        {
            QCoreApplication::processEvents();
            tick("after");
        }
        return moved.mid(0, 6).join(" | ");
    }
};

Scene *liveScene(Doc *doc, quint32 fixture, const QString &name, uchar level)
{
    Scene *sc = new Scene(doc);
    sc->setName(name);
    sc->setValue(fixture, 0, level);
    doc->addFunction(sc);
    return sc;
}

Scene *towersScene(Doc *doc, const Show &s, const QString &name, quint32 palette)
{
    Scene *sc = new Scene(doc);
    sc->setName(name);
    doc->addFunction(sc);
    sc->addFixtureGroup(s.towers->id());
    sc->addPalette(palette);
    return sc;
}

QByteArray docXml(Doc *doc)
{
    QBuffer buf;
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    doc->saveXML(&w);
    return buf.data();
}

/* The saved show with the Show Tree's id counter taken out into @a next. An
   undo does not wind it back (a redo, or the next thing made, must not get
   an id that is taken), so after one it is the one thing that differs: it is
   checked on its own. */
QString withoutCounter(const QByteArray &xml, int *next)
{
    QString text = QString::fromUtf8(xml);
    const QRegularExpression counter(QStringLiteral("(<ShowTree) NextId=\"(\\d+)\""));
    const QRegularExpressionMatch m = counter.match(text);
    *next = m.hasMatch() ? m.captured(2).toInt() : -1;
    return text.replace(counter, QStringLiteral("\\1"));
}

int scenesOfTheShow(Doc *doc)
{
    int n = 0;
    for (Function *f : doc->functionsByType(Function::SceneType))
        n += doc->showTree()->isGenerated(f->id()) ? 0 : 1;
    return n;
}
}

void ShowTreeWorkbench_Test::recordAsACuePlaysTheScene_data()
{
    QTest::addColumn<bool>("menu");
    QTest::addColumn<bool>("picked");
    QTest::newRow("menu, cue selected") << true << true;
    QTest::newRow("menu, none selected") << true << false;
    QTest::newRow("button, cue selected") << false << true;
    QTest::newRow("button, none selected") << false << false;
}

/* Bench D8: from a scene's right-click (another one loaded) and from the
   Workbench's button alike: one new cue, after the selected one, that plays
   the scene itself; one undo and the show is as it was; redo; live; saved. */
void ShowTreeWorkbench_Test::recordAsACuePlaysTheScene()
{
    QFETCH(bool, menu);
    QFETCH(bool, picked);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    // On lights of its own: a function layer mixes with what tracks in.
    Scene *mine = new Scene(m_doc);
    mine->setName("Mine");
    mine->setValue(m_fixtures[4], 0, 77);
    m_doc->addFunction(mine);
    Scene *other = towersScene(m_doc, s, "Other", s.half);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    if (picked)
        QVERIFY(rig.view->selectNode(s.c1));
    rig.pm->showFunction(other->id());
    settle(m_doc);
    const QByteArray before = docXml(m_doc);
    const int scenes = scenesOfTheShow(m_doc);

    const QString why = menu ? rig.fromMenu(mine->id()) : rig.fromButton(mine->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    const int at = picked ? 1 : 2;
    QCOMPARE(st->cueList(s.list)->cues.size(), 3);
    const Cue made = st->cueList(s.list)->cues.at(at);
    QCOMPARE(made.name, QString("Mine"));
    QCOMPARE(st->cueNumber(*st->cueList(s.list), at), picked ? QString("1.5") : QString("3"));
    QCOMPARE(made.layers.size(), 1);
    QCOMPARE(made.layers.first().target.function, mine->id());
    QCOMPARE(scenesOfTheShow(m_doc), scenes);                // not a copy
    QCOMPARE(rig.tabs.currentWidget(), static_cast<QWidget *>(rig.view));
    QCOMPARE(rig.view->currentCueId(), made.id);
    QVERIFY2(rig.view->m_hint->text().contains("Mine"), qPrintable(rig.view->m_hint->text()));

    // Design previews it, as any cue selected: the scene, and what tracks in.
    QCOMPARE(st->previewedCue(), made.id);
    const QList<int> stage = settle(m_doc);
    QCOMPARE(stage.at(4), 77);
    QCOMPARE(stage.mid(0, 4), picked ? QList<int>({ 255, 255, 128, 128 }) : QList<int>({ 51, 51, 128, 128 }));
    // A tracking list: it tracks on into the cue after, as any layer does.
    if (picked)
    {
        bool tracksOn = false;
        for (const Layer &l : st->recordLayers(s.c2, ShowTreeController::RecordSource::Selected))
            tracksOn = tracksOn || l.target.function == mine->id();
        QVERIFY(tracksOn);
    }

    // The scene edited: the cue follows.
    rig.view->selectNode(s.c1);
    settle(m_doc);
    mine->setValue(m_fixtures[4], 0, 99);
    rig.view->selectNode(made.id);
    QCOMPARE(settle(m_doc).at(4), 99);
    mine->setValue(m_fixtures[4], 0, 77);

    // One undo: the show is as it was, the scene with it. Redo: the cue again.
    QVERIFY(st->undo());
    QVERIFY(st->cue(made.id) == nullptr);
    int had = 0, has = 0;
    QCOMPARE(withoutCounter(docXml(m_doc), &has), withoutCounter(before, &had));
    QCOMPARE(has, had + 2);                 // the cue's id and its layer's, not used again
    QVERIFY(m_doc->function(mine->id()) == mine);
    QVERIFY(st->redo());
    QVERIFY(st->cue(made.id) != nullptr);
    QCOMPARE(st->cue(made.id)->layers.first().target.function, mine->id());

    // Saved, and opened in another Doc: the same cue on the same scene.
    const QByteArray saved = docXml(m_doc);
    Doc again(this);
    QXmlStreamReader r(saved);
    QVERIFY(r.readNextStartElement());
    QVERIFY(again.loadXML(r, false));
    const Cue *back = again.showTree()->cue(made.id);
    QVERIFY(back != nullptr);
    QCOMPARE(back->name, QString("Mine"));
    QCOMPARE(back->layers.first().target.function, mine->id());
    QCOMPARE(again.function(mine->id())->name(), QString("Mine"));
}

void ShowTreeWorkbench_Test::recordAsACueUndone_data()
{
    QTest::addColumn<bool>("record");
    QTest::addColumn<bool>("onStage");
    QTest::newRow("Record as a Cue, previewed") << true << true;
    QTest::newRow("+ Cue, previewed") << false << true;
    QTest::newRow("Record as a Cue, not on stage") << true << false;
    QTest::newRow("+ Cue, not on stage") << false << false;
}

/* Undone, the show saves at once as it did before, ids and order included,
   previewed (Design) or not on stage (Operate): the same as for + Cue, the
   control. Only the id counter has moved on, by what was made. */
void ShowTreeWorkbench_Test::recordAsACueUndone()
{
    QFETCH(bool, record);
    QFETCH(bool, onStage);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->selectNode(s.c1));
    settle(m_doc);
    if (!onStage)
    {
        m_doc->setMode(Doc::Operate);
        m_doc->showTree()->allowOperateEdits();     // asked once, answered
    }
    settle(m_doc);
    const QByteArray before = docXml(m_doc);

    if (record)
    {
        const QString why = rig.fromLibrary(take->id());
        QVERIFY2(why.isEmpty(), qPrintable(why));
    }
    else
        QTest::mouseClick(rig.view->m_newCue, Qt::LeftButton);
    settle(m_doc);
    QCOMPARE(st->cueList(s.list)->cues.size(), 3);
    const Cue made = st->cueList(s.list)->cues.at(1);
    QCOMPARE(rig.view->currentCueId(), made.id);
    QCOMPARE(st->previewState(), onStage ? ShowTreeController::PreviewState::Playing
                                         : ShowTreeController::PreviewState::NotDesign);

    QVERIFY(st->undo());
    QVERIFY(st->cue(made.id) == nullptr);
    int had = 0, has = 0;
    const QString was = withoutCounter(before, &had);
    QCOMPARE(withoutCounter(docXml(m_doc), &has), was);
    QCOMPARE(has, had + (record ? 2 : 1));  // a cue and its layer; a cue
    // Nor does it change later, once what was previewed has stopped.
    QTest::qWait(300);                      // past the tree's 250 ms sweep
    settle(m_doc);
    QCOMPARE(withoutCounter(docXml(m_doc), &has), was);
    m_doc->setMode(Doc::Design);
}

/* A show with no cue list: the first production and list are made with the
   cue, and one undo takes them all. */
void ShowTreeWorkbench_Test::recordAsACueMakesTheFirstList()
{
    Scene *mine = new Scene(m_doc);
    mine->setName("Mine");
    mine->setValue(m_fixtures[0], 0, 77);
    m_doc->addFunction(mine);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->productions().isEmpty());
    const QByteArray before = docXml(m_doc);

    const QString why = rig.fromMenu(mine->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QCOMPARE(st->productions().size(), 1);
    QCOMPARE(st->productions().first().lists.size(), 1);
    const CueList list = st->productions().first().lists.first();
    QCOMPARE(list.name, QString("Cue list"));
    QCOMPARE(list.cues.size(), 1);
    QCOMPARE(list.cues.first().layers.first().target.function, mine->id());
    QCOMPARE(rig.view->currentCueId(), list.cues.first().id);

    QVERIFY(st->undo());
    QVERIFY(st->productions().isEmpty());
    QVERIFY(!st->canUndo());
    QCOMPARE(QString::fromUtf8(docXml(m_doc)), QString::fromUtf8(before));
}

/* Making the cue changes nothing that runs: a list running for real keeps
   the stage in Design; in Operate, Play Live goes on as Build is left. */
void ShowTreeWorkbench_Test::recordAsACueLeavesTheStage()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Scene *mine = towersScene(m_doc, s, "Mine", dimmer(77, "Seventy-seven"));
    Scene *other = towersScene(m_doc, s, "Other", s.half);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    rig.pm->showFunction(other->id());

    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    m_doc->showControl()->go(chaser, 0);
    settle(m_doc, 4);
    QCoreApplication::processEvents();
    const QList<int> running = settle(m_doc, 4).mid(0, 4);
    QCOMPARE(running, QList<int>({ 255, 255, 128, 128 }));
    QString why = rig.fromMenu(mine->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QCoreApplication::processEvents();
    QCOMPARE(settle(m_doc, 4).mid(0, 4), running);
    QVERIFY(chaser->isRunning());
    QVERIFY(!mine->isRunning());

    /* A cue picked over the run lets its hold go: the next cue shown would
       play. One just made does not, the run has the stage. */
    rig.pm->workbench()->clear();
    rig.view->selectNode(s.c2);
    QCOMPARE(settle(m_doc).mid(0, 2), QList<int>({ 51, 51 }));
    QCOMPARE(st->previewState(), ShowTreeController::PreviewState::Playing);
    rig.tabs.setCurrentWidget(rig.pm);
    QCoreApplication::processEvents();
    {
        StageWatch watch(m_doc, rig, s.list);
        QCOMPARE(watch.stage.mid(0, 4), running);
        why = rig.fromMenu(mine->id());
        QVERIFY2(why.isEmpty(), qPrintable(why));
        const QString moved = watch.after();
        QVERIFY2(moved.isEmpty(), qPrintable(moved));
        QCOMPARE(st->cue(rig.view->currentCueId())->name, QString("Mine"));
        QVERIFY(!mine->isRunning());
    }
    chaser->stop(FunctionParent::master());
    settle(m_doc, 4);

    rig.tabs.setCurrentWidget(rig.pm);
    m_doc->setMode(Doc::Operate);
    m_doc->showTree()->allowOperateEdits();
    rig.pm->showFunction(other->id());
    rig.pm->workbench()->setPlayLive(true);
    const QList<int> live = settle(m_doc).mid(0, 2);
    QCOMPARE(live, QList<int>({ 128, 128 }));
    const int cues = st->cueList(s.list)->cues.size();
    why = rig.fromMenu(mine->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QCOMPARE(st->cueList(s.list)->cues.size(), cues + 1);
    QCOMPARE(rig.tabs.currentWidget(), static_cast<QWidget *>(rig.view));
    QCOMPARE(settle(m_doc).mid(0, 2), live);
    QVERIFY(other->isRunning());
    QVERIFY(rig.pm->workbench()->m_playLive);
    rig.tabs.setCurrentWidget(rig.pm);
    rig.pm->workbench()->setPlayLive(false);         // its own way off still works
    settle(m_doc);
    QVERIFY(!other->isRunning());
    m_doc->setMode(Doc::Design);
}

void ShowTreeWorkbench_Test::recordAsACueInARunningShow_data()
{
    QTest::addColumn<bool>("menu");
    QTest::addColumn<int>("onStage");        // the cue running, 0-based
    QTest::addColumn<QString>("goTakes");    // what the next GO plays
    // The new cue goes after cue One, the one selected.
    QTest::newRow("menu, after the running cue") << true << 0 << QString("Live");
    QTest::newRow("button, after the running cue") << false << 0 << QString("Live");
    QTest::newRow("menu, before the running cue") << true << 1 << QString("Three");
    QTest::newRow("button, before the running cue") << false << 1 << QString("Three");
}

/* Operate, the list running and the Workbench's Play Live on stage with it:
   the DMX is the same at every tick from before the click to well after, the
   cue on stage stays on stage, and GO plays the right one. Ticks are taken
   inside the click too, wherever the tree, the tabs or the selection say
   they changed (the real timer runs in its own thread, so it can tick there). */
void ShowTreeWorkbench_Test::recordAsACueInARunningShow()
{
    QFETCH(bool, menu);
    QFETCH(int, onStage);
    QFETCH(QString, goTakes);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const quint32 c3 = st->addCue(s.list, 1, "Three");
    Scene *live = new Scene(m_doc);
    live->setName("Live");
    live->setValue(m_fixtures[4], 0, 77);
    m_doc->addFunction(live);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    QVERIFY(rig.view->selectNode(s.c1));

    m_doc->setMode(Doc::Operate);
    m_doc->showTree()->allowOperateEdits();
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    sc->go(chaser, onStage);
    settle(m_doc);
    rig.pm->showFunction(live->id());
    rig.pm->workbench()->setPlayLive(true);
    QCoreApplication::processEvents();
    const QList<int> stage = settle(m_doc);
    const quint32 running = onStage == 0 ? s.c1 : s.c2;
    QCOMPARE(st->runningCue(s.list), running);
    QCOMPARE(stage, onStage == 0 ? QList<int>({ 255, 255, 128, 128, 77, 0 })
                                 : QList<int>({ 51, 51, 128, 128, 77, 0 }));

    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.stage, stage);
    const QString why = menu ? rig.fromMenu(live->id()) : rig.fromButton(live->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QVERIFY2(watch.ticks >= 3, qPrintable(QString::number(watch.ticks)));
    const QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));

    const CueList *list = st->cueList(s.list);
    QCOMPARE(list->cues.size(), 4);
    QCOMPARE(list->cues.at(1).name, QString("Live"));
    QCOMPARE(list->cues.at(3).id, c3);
    QCOMPARE(rig.view->currentCueId(), list->cues.at(1).id);
    QVERIFY(chaser->isRunning());

    // What stands by, and what GO then plays.
    QCOMPARE(list->cues.at(sc->standbyStep(chaser)).name, goTakes);
    QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    settle(m_doc);
    QVERIFY(st->cue(st->runningCue(s.list)) != nullptr);
    QCOMPARE(st->cue(st->runningCue(s.list))->name, goTakes);
    chaser->stop(FunctionParent::master());
    settle(m_doc);
    m_doc->setMode(Doc::Design);
}

void ShowTreeWorkbench_Test::recordAsACueWhileDockedLive_data()
{
    QTest::addColumn<bool>("button");
    QTest::addColumn<int>("onStage");        // the cue running, 0-based
    QTest::addColumn<int>("selected");       // the new cue goes after it
    QTest::addColumn<QString>("goTakes");    // what the next GO plays
    for (bool button : { true, false })
    {
        const char *way = button ? "button" : "Library menu";
        QTest::addRow("%s, right after the running cue", way) << button << 0 << 0 << QString("Take");
        QTest::addRow("%s, before the running cue", way) << button << 1 << 0 << QString("Three");
        QTest::addRow("%s, at the end", way) << button << 1 << 2 << QString("Three");
    }
}

/* Operate, a scene open in the Workbench docked in the Show Tree (the
   qlcconsole view's way, Build is no tab there) and playing live: making a
   cue leaves it live, every tick. Then GO, and an undo with the new cue on
   stage. */
void ShowTreeWorkbench_Test::recordAsACueWhileDockedLive()
{
    QFETCH(bool, button);
    QFETCH(int, onStage);
    QFETCH(int, selected);
    QFETCH(QString, goTakes);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const quint32 c3 = st->addCue(s.list, 1, "Three");
    Scene *live = liveScene(m_doc, m_fixtures[4], button ? "Take" : "Live", 77);
    Scene *take = button ? live : liveScene(m_doc, m_fixtures[5], "Take", 33);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    Workbench *bench = rig.pm->workbench();
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->selectNode(QList<quint32>({ s.c1, s.c2, c3 }).at(selected)));

    m_doc->setMode(Doc::Operate);
    m_doc->showTree()->allowOperateEdits();
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    sc->go(chaser, onStage);
    QVERIFY(rig.view->openFunctionInWorkbench(live->id()));
    QCOMPARE(rig.view->dockedWorkbench(), bench);
    bench->setPlayLive(true);
    QCoreApplication::processEvents();
    settle(m_doc);
    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.running, onStage == 0 ? s.c1 : s.c2);
    QCOMPARE(watch.stage, onStage == 0 ? QList<int>({ 255, 255, 128, 128, 77, 0 })
                                       : QList<int>({ 51, 51, 128, 128, 77, 0 }));

    const QString why = button ? rig.fromButton(live->id()) : rig.fromLibrary(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QVERIFY(bench->playsLive());
    QCOMPARE(bench->loadedFunction(), live->id());
    const CueList *list = st->cueList(s.list);
    QCOMPARE(list->cues.size(), 4);
    const quint32 made = list->cues.at(selected + 1).id;
    QCOMPARE(st->cue(made)->name, QString("Take"));
    QCOMPARE(rig.view->currentCueId(), made);
    QVERIFY2(rig.view->m_hint->text().contains("still on"), qPrintable(rig.view->m_hint->text()));

    // Blind again; what GO plays, up to the new cue.
    bench->setPlayLive(false);
    settle(m_doc);
    QCOMPARE(list->cues.at(sc->standbyStep(chaser)).name, goTakes);
    const ShowControl::Request go = { ShowControl::Go, QString(), QString() };
    QVERIFY(sc->run(go, ShowControl::RouteKey));
    settle(m_doc);
    QCOMPARE(st->cue(st->runningCue(s.list))->name, goTakes);
    if (selected < onStage)
        return;
    if (goTakes != "Take")
    {
        QVERIFY(sc->run(go, ShowControl::RouteKey));
        settle(m_doc);
    }
    QCOMPARE(st->runningCue(s.list), made);

    // Undone with the new cue on stage: it is held until the next GO, as any
    // cue deleted there.
    const QList<int> was = settle(m_doc);
    QCOMPARE(was.at(button ? 4 : 5), button ? 77 : 33);
    QVERIFY(st->undo());
    QVERIFY(st->cue(made) == nullptr);
    for (int i = 0; i < 30; ++i)
    {
        QCoreApplication::processEvents();
        QCOMPARE(settle(m_doc, 1), was);
    }
    QVERIFY(chaser->isRunning());
    if (selected == 0)
    {
        QVERIFY(sc->run(go, ShowControl::RouteKey));
        settle(m_doc);
        QCOMPARE(st->runningCue(s.list), s.c2);
    }
    chaser->stop(FunctionParent::master());
    settle(m_doc);
    m_doc->setMode(Doc::Design);
}

void ShowTreeWorkbench_Test::recordAsACueAfterADockedCue_data()
{
    QTest::addColumn<bool>("operate");
    QTest::addColumn<bool>("button");
    QTest::newRow("Operate, Play Live, button") << true << true;
    QTest::newRow("Operate, Play Live, menu") << true << false;
    QTest::newRow("Design, a list running, button") << false << true;
    QTest::newRow("Design, a list running, menu") << false << false;
}

/* A cue was open in the docked Workbench when the Show Tree was left, so it
   would be docked again on the way back, a moment after: it must not take
   the live scene off, nor play that cue over the run, nor select it. */
void ShowTreeWorkbench_Test::recordAsACueAfterADockedCue()
{
    QFETCH(bool, operate);
    QFETCH(bool, button);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    Workbench *bench = rig.pm->workbench();
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->openInWorkbench(s.c2));
    settle(m_doc);

    if (operate)
    {
        m_doc->setMode(Doc::Operate);
        m_doc->showTree()->allowOperateEdits();     // asked once, answered
    }
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    // By its number: in Design a GO alone starts at the cue picked.
    QVERIFY(sc->run({ ShowControl::Go, st->cueNumber(*st->cueList(s.list), 0), QString() }, ShowControl::RouteKey));
    settle(m_doc);
    QCoreApplication::processEvents();
    rig.tabs.setCurrentWidget(rig.pm);
    QTRY_VERIFY(!rig.pm->isWorkbenchLent());
    rig.pm->showFunction(take->id());
    if (operate)
        bench->setPlayLive(true);
    QCoreApplication::processEvents();
    settle(m_doc);
    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.running, s.c1);
    QCOMPARE(watch.stage, QList<int>({ 255, 255, 128, 128, operate ? 77 : 0, 0 }));

    const QString why = button ? rig.fromButton(take->id()) : rig.fromMenu(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    const QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QCOMPARE(rig.tabs.currentWidget(), static_cast<QWidget *>(rig.view));
    QCOMPARE(st->cue(rig.view->currentCueId())->name, QString("Take"));
    QCOMPARE(bench->playsLive(), operate);
    if (operate)
    {
        // Build has it still, with its way off.
        rig.tabs.setCurrentWidget(rig.pm);
        bench->setPlayLive(false);
        QCOMPARE(settle(m_doc).at(4), 0);
    }
    chaser->stop(FunctionParent::master());
    settle(m_doc);
    m_doc->setMode(Doc::Design);
}

void ShowTreeWorkbench_Test::recordAsACueBesideADockedCue_data()
{
    QTest::addColumn<bool>("operate");
    QTest::addColumn<bool>("inTree");
    QTest::newRow("Design, layer clicked in the tree") << false << true;
    QTest::newRow("Design, layer clicked in the Workbench") << false << false;
    QTest::newRow("Operate, layer clicked in the tree") << true << true;
    QTest::newRow("Operate, layer clicked in the Workbench") << true << false;
}

/* The docked Workbench on a cue, a list running: Record as a Cue from the
   Library leaves both on that cue, and a click on a layer of it after is no
   pick: the run keeps the stage. An edit lands in that cue. */
void ShowTreeWorkbench_Test::recordAsACueBesideADockedCue()
{
    QFETCH(bool, operate);
    QFETCH(bool, inTree);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    Workbench *bench = rig.pm->workbench();
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->openInWorkbench(s.c2));
    settle(m_doc);
    if (operate)
    {
        m_doc->setMode(Doc::Operate);
        m_doc->showTree()->allowOperateEdits();     // asked once, answered
    }
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    // By its number: in Design a GO alone starts at the cue picked.
    QVERIFY(sc->run({ ShowControl::Go, st->cueNumber(*st->cueList(s.list), 0), QString() }, ShowControl::RouteKey));
    settle(m_doc);
    QCoreApplication::processEvents();
    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.running, s.c1);
    QCOMPARE(watch.stage, QList<int>({ 255, 255, 128, 128, 0, 0 }));

    const QString why = rig.fromLibrary(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QCOMPARE(st->cueList(s.list)->cues.last().name, QString("Take"));
    QCOMPARE(rig.view->currentCueId(), s.c2);
    QVERIFY2(rig.view->m_hint->text().contains("Still on"), qPrintable(rig.view->m_hint->text()));

    TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(cs != nullptr);
    QCOMPARE(cs->cueId(), s.c2);
    const int towers = layerNamed(cs, "Towers");
    QVERIFY(towers >= 0);
    if (inTree)
        QVERIFY(rig.view->selectNode(s.towersLayer2, s.c2));
    else
        QVERIFY(bench->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(towers))));
    moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QCOMPARE(rig.view->currentCueId(), s.c2);
    QCOMPARE(rig.view->currentId(), s.towersLayer2);
    QCOMPARE(cs->cueId(), s.c2);

    // Its level changed: in this cue, off stage, the new cue as it was.
    const QString made = QString::number(st->cueList(s.list)->cues.last().layers.size());
    QVERIFY(bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(towers), 0)));
    QCOMPARE(bench->lookEditor()->paletteId(), s.low);
    bench->lookEditor()->m_dimmerBar->setValue(60);
    QCOMPARE(m_doc->palette(s.low)->intValue1(), 60);
    QCOMPARE(QString::number(st->cueList(s.list)->cues.last().layers.size()), made);
    moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    chaser->stop(FunctionParent::master());
    settle(m_doc);
    m_doc->setMode(Doc::Design);
}

/* The docked cue deliberately previewed over the run (Play): making a cue
   leaves it on, and so does ↩ Show Tree after. */
void ShowTreeWorkbench_Test::recordAsACueKeepsAPickedPreview()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    Workbench *bench = rig.pm->workbench();
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->openInWorkbench(s.c2));
    settle(m_doc);
    ShowControl *sc = m_doc->showControl();
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    settle(m_doc);
    QCoreApplication::processEvents();
    QTest::mouseClick(bench->m_playBtn, Qt::LeftButton);
    QCoreApplication::processEvents();
    settle(m_doc);
    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.stage, QList<int>({ 51, 51, 128, 128, 0, 0 }));

    const QString why = rig.fromLibrary(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    const QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QCOMPARE(rig.view->currentCueId(), s.c2);
    watch.ticking = true;               // the preview changes hands: after, not during
    QVERIFY(rig.view->closeWorkbench());
    QCoreApplication::processEvents();
    QCOMPARE(settle(m_doc), watch.stage);
    QCOMPARE(rig.view->currentCueId(), s.c2);
    QVERIFY(chaser->isRunning());
    chaser->stop(FunctionParent::master());
    settle(m_doc);
}

void ShowTreeWorkbench_Test::recordAsACueBesideADockedScene_data()
{
    QTest::addColumn<bool>("played");
    QTest::newRow("held by the GO") << false;
    QTest::newRow("played over the run") << true;
}

/* The same on a scene, in Design with a list running: the scene stays in the
   Workbench, the new cue is selected, the stage is as it was. */
void ShowTreeWorkbench_Test::recordAsACueBesideADockedScene()
{
    QFETCH(bool, played);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    Workbench *bench = rig.pm->workbench();
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->openFunctionInWorkbench(take->id()));
    settle(m_doc);
    ShowControl *sc = m_doc->showControl();
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
    settle(m_doc);
    QCoreApplication::processEvents();
    if (played)
        QTest::mouseClick(bench->m_playBtn, Qt::LeftButton);
    QCoreApplication::processEvents();
    settle(m_doc);
    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.stage.at(4), played ? 77 : 0);

    const QString why = rig.fromButton(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    const QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QCOMPARE(st->cue(rig.view->currentCueId())->name, QString("Take"));
    QCOMPARE(bench->loadedFunction(), take->id());
    chaser->stop(FunctionParent::master());
    settle(m_doc);
}

void ShowTreeWorkbench_Test::recordAsACueThenCarryOn_data()
{
    QTest::addColumn<QString>("then");
    for (const char *then : { "another cue", "GO", "tabs", "Play Live off", "undo", "edit" })
        QTest::newRow(then) << QString(then);
}

/* Operate: the new cue selected in the tree, the docked Workbench still live
   on its scene. What is done next does what it says, and no more: the list's
   own lights and cue are watched all through, the scene's after. */
void ShowTreeWorkbench_Test::recordAsACueThenCarryOn()
{
    QFETCH(QString, then);
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const quint32 level = dimmer(77, "Seventy-seven");
    Scene *live = new Scene(m_doc);
    live->setName("Live");
    live->addFixture(m_fixtures[4]);
    live->addPalette(level);
    m_doc->addFunction(live);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    Workbench *bench = rig.pm->workbench();
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->selectNode(s.c1));
    m_doc->setMode(Doc::Operate);
    m_doc->showTree()->allowOperateEdits();
    ShowControl *sc = m_doc->showControl();
    sc->setGoGuardMs(0);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(s.list)->chaser));
    QVERIFY(chaser != nullptr);
    sc->setMainCueList(chaser->id());
    sc->go(chaser, 0);
    QVERIFY(rig.view->openFunctionInWorkbench(live->id()));
    bench->setPlayLive(true);
    QCoreApplication::processEvents();
    settle(m_doc);
    StageWatch watch(m_doc, rig, s.list);
    QCOMPARE(watch.stage, QList<int>({ 255, 255, 128, 128, 77, 0 }));
    const QString why = rig.fromButton(live->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QString moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    const quint32 made = rig.view->currentCueId();
    QCOMPARE(st->cue(made)->name, QString("Live"));

    if (then == "GO")
    {
        // The list moves on; the scene stays live beside it.
        watch.ticking = true;
        QVERIFY(sc->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey));
        QCOMPARE(settle(m_doc), watch.stage);       // the new cue: One's lights, and the scene's
        QCOMPARE(st->runningCue(s.list), made);
        QVERIFY(bench->playsLive());
        QCOMPARE(bench->loadedFunction(), live->id());
        chaser->stop(FunctionParent::master());
        settle(m_doc);
        m_doc->setMode(Doc::Design);
        return;
    }
    watch.channels = then == "undo" ? 6 : 4;
    int scene = 77;
    if (then == "another cue")
    {
        // Opens that cue, so the scene goes, as on any click there.
        QVERIFY(rig.view->selectNode(s.c2));
        TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
        QVERIFY(cs != nullptr);
        QCOMPARE(cs->cueId(), s.c2);
        scene = 0;
    }
    else if (then == "tabs")
    {
        // Leaving the tab ends Play Live, as ever; coming back plays nothing.
        rig.tabs.setCurrentWidget(rig.pm);
        QCoreApplication::processEvents();
        rig.tabs.setCurrentWidget(rig.view);
        QCoreApplication::processEvents();
        QCOMPARE(rig.view->currentCueId(), made);
        scene = 0;
    }
    else if (then == "Play Live off")
    {
        bench->setPlayLive(false);
        QCOMPARE(rig.view->currentCueId(), made);
        QCOMPARE(bench->loadedFunction(), live->id());
        scene = 0;
    }
    else if (then == "undo")
    {
        QVERIFY(st->undoShared());
        QVERIFY(st->cue(made) == nullptr);
        QCOMPARE(bench->loadedFunction(), live->id());
    }
    else
    {
        // In the scene the Workbench shows, live; the cue keeps its one layer.
        bench->editPalette(level);
        QCOMPARE(bench->lookEditor()->paletteId(), level);
        bench->lookEditor()->m_dimmerBar->setValue(99);
        QCOMPARE(m_doc->palette(level)->intValue1(), 99);
        QCOMPARE(bench->loadedFunction(), live->id());
        QCOMPARE(st->cue(made)->layers.size(), 1);
        QVERIFY(st->cue(made)->layers.first().looks.isEmpty());
        scene = 99;
    }
    moved = watch.after();
    QVERIFY2(moved.isEmpty(), qPrintable(moved));
    QCOMPARE(settle(m_doc).at(4), scene);
    QCOMPARE(bench->playsLive(), scene != 0);
    chaser->stop(FunctionParent::master());
    settle(m_doc);
    m_doc->setMode(Doc::Design);
}

/* Docked on a scene in Design with nothing running, the Workbench opens the
   new cue, as any cue selected. */
void ShowTreeWorkbench_Test::recordAsACueOpensInTheDockedWorkbench()
{
    const Show s = SHOW();
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));
    rig.tabs.setCurrentWidget(rig.view);
    QVERIFY(rig.view->openFunctionInWorkbench(take->id()));
    const QString why = rig.fromButton(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QCoreApplication::processEvents();
    const quint32 made = m_doc->showTree()->cueList(s.list)->cues.last().id;
    QCOMPARE(rig.view->currentCueId(), made);
    TreeCueStack *cs = qobject_cast<TreeCueStack *>(rig.pm->workbench()->stack());
    QVERIFY(cs != nullptr);
    QCOMPARE(cs->cueId(), made);
    QCOMPARE(settle(m_doc).at(4), 77);
    QVERIFY(!rig.view->m_hint->text().contains("still on"));
}

/* A cue list or a song section selected: the new cue goes at its end, as New
   (here) makes one; not in the main list. */
void ShowTreeWorkbench_Test::recordAsACueGoesInTheSelectedList()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->productions().first().id;
    const quint32 other = st->addCueList(prod, "Second", ListMode::Tracking);
    st->addCue(other, -1, "Alone");
    const quint32 songs = st->addProduction("Dance");
    const quint32 set = st->addCueList(songs, "Set", ListMode::Tracking);
    QVERIFY(st->setNumbering(songs, ShowTree::Numbering::ShowPartIteration));
    st->renameNode(st->addSection(set, "Entrance"), "In");
    st->addCue(set, 1, "A");
    st->renameNode(st->addSection(set, "Finale"), "Out");
    st->addCue(set, 3, "B");
    Scene *take = liveScene(m_doc, m_fixtures[4], "Take", 77);
    RecordRig rig(m_doc);
    QVERIFY(QTest::qWaitForWindowExposed(&rig.tabs));

    QVERIFY(rig.view->selectNode(other));
    QString why = rig.fromMenu(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    QCOMPARE(st->cueList(s.list)->cues.size(), 2);
    QCOMPARE(st->cueList(other)->cues.size(), 2);
    QCOMPARE(st->cueList(other)->cues.last().name, QString("Take"));

    QTreeWidgetItem *song = nullptr;
    for (QTreeWidgetItemIterator it(rig.view->tree()); *it && song == nullptr; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::SectionNode
            && (*it)->text(0).contains("Entrance"))
            song = *it;
    QVERIFY(song != nullptr);
    rig.view->tree()->setCurrentItem(song);
    QStringList names;
    for (const Cue &c : st->cueList(set)->cues)
        names << c.name;
    const int a = names.indexOf("A");
    QVERIFY(a >= 0);
    rig.tabs.setCurrentWidget(rig.pm);
    why = rig.fromMenu(take->id());
    QVERIFY2(why.isEmpty(), qPrintable(why));
    names.insert(a + 1, "Take");
    QStringList now;
    for (const Cue &c : st->cueList(set)->cues)
        now << c.name;
    QCOMPARE(now, names);
}

void ShowTreeWorkbench_Test::shots()
{
    const QString out = qEnvironmentVariable("W3_SHOTS");
    const QString show06 = qEnvironmentVariable("W3_SHOW_06");
    const QString show01 = qEnvironmentVariable("W3_SHOW_01");
    if (out.isEmpty() || show06.isEmpty())
        QSKIP("set W3_SHOTS, W3_SHOW_06 (and W3_SHOW_01) to take the pictures");
    QDir().mkpath(out);

    App *app = new App();
    app->init();
    app->resize(1680, 1000);
    app->showNormal();
    QVERIFY(QTest::qWaitForWindowExposed(app));
    auto settleApp = [](int ms = 300) { QTest::qWait(ms); };
    auto toTree = [app, &settleApp]() {
        ShowTreeView *v = ShowTreeView::instance();
        QWidget *w = v;
        while (w != nullptr && app->m_tab->indexOf(w) < 0)
            w = w->parentWidget();
        if (w != nullptr)
            app->m_tab->setCurrentWidget(w);
        settleApp();
        return v;
    };
    auto shoot = [app, &out, &settleApp](const QString &name) {
        settleApp(500);
        QVERIFY(app->grab().save(QDir(out).filePath(name)));
        qInfo().noquote() << "[W3SHOT]" << QDir(out).filePath(name);
    };

    // DanceHysteria-0.6: its Show Tree list, a cue with layers tracking in.
    app->clearDocument();
    QCOMPARE(app->loadXML(show06), QFile::NoError);
    app->doc()->setMode(Doc::Design);
    settleApp(800);
    ShowTreeView *view = toTree();
    ShowTreeController *st = app->doc()->showTree();
    quint32 pick = invalidId(), layer = invalidId();
    int bestCarried = -1;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            const QList<ResolvedCue> rcs = st->resolved(l);
            for (int i = 0; i < l.cues.size() && i < rcs.size(); ++i)
            {
                int carried = 0;
                for (const ResolvedLayer &rl : rcs.at(i).layers)
                    carried += rl.own ? 0 : 1;
                if (!l.cues.at(i).layers.isEmpty() && carried > bestCarried)
                {
                    bestCarried = carried;
                    pick = l.cues.at(i).id;
                    layer = l.cues.at(i).layers.first().id;
                    for (const Layer &own : l.cues.at(i).layers)
                        if (!own.target.isOpaque() && !own.looks.isEmpty())
                        {
                            layer = own.id;
                            break;
                        }
                }
            }
        }
    QVERIFY2(pick != invalidId(), "no cue with layers in the show");
    QVERIFY(view->openInWorkbench(pick, layer));
    Workbench *bench = view->dockedWorkbench();
    bench->rows()->expandAll();
    shoot("w3-cue-in-workbench.png");
    // A value: its palette in the Look Editor at full height.
    {
        TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
        const int li = cs->indexOfLayer(layer);
        if (li >= 0 && !cs->layers().at(li).attributes.isEmpty())
        {
            int ai = 0;
            for (int i = 0; i < cs->layers().at(li).attributes.size(); ++i)
                if (cs->layers().at(li).attributes.at(i).key == KeyColour)
                    ai = i;
            bench->selectRow(row(ProgrammingOutline::AttributeRow, quint32(li), quint32(ai)));
            shoot("w3-value-in-look-editor.png");
        }
    }
    QVERIFY(view->closeWorkbench());
    shoot("w3-back-in-tree.png");

    // DanceHysteria-0.1, "Full Show" imported: a real imported cue.
    if (!show01.isEmpty())
    {
        app->clearDocument();
        QCOMPARE(app->loadXML(show01), QFile::NoError);
        app->doc()->setMode(Doc::Design);
        settleApp(800);
        view = toTree();
        quint32 chaser = invalidId();
        for (Function *f : app->doc()->functions())
            if (f->type() == Function::ChaserType && f->name() == QLatin1String("Full Show"))
                chaser = f->id();
        QVERIFY2(chaser != invalidId(), "no Full Show chaser");
        view->setSheetRunner([](ImportSheet *) {});
        view->importChaser(chaser, false);
        st = app->doc()->showTree();
        quint32 cue = invalidId();
        for (const Production &p : st->productions())
            for (const CueList &l : p.lists)
                for (const Cue &c : l.cues)
                    if (cue == invalidId() && c.name.contains("Announcer", Qt::CaseInsensitive))
                        cue = c.id;
        if (cue == invalidId())
            for (const Production &p : st->productions())
                for (const CueList &l : p.lists)
                    if (l.cues.size() > 3 && cue == invalidId())
                        cue = l.cues.at(3).id;
        QVERIFY(cue != invalidId());
        QVERIFY(view->openInWorkbench(cue));
        view->dockedWorkbench()->rows()->expandAll();
        shoot("w3-imported-cue.png");
        // Solo on its first own layer.
        TreeCueStack *cs = qobject_cast<TreeCueStack *>(view->dockedWorkbench()->stack());
        for (int i = 0; i < cs->layers().size(); ++i)
            if (!cs->layers().at(i).tracked && cs->layers().at(i).kind == WorkbenchStack::Layer::CueLayer)
            {
                view->dockedWorkbench()->selectRow(row(ProgrammingOutline::CueLayerRow, 0xFFFFFFFF, quint32(i)));
                break;
            }
        view->dockedWorkbench()->setSolo(true);
        shoot("w3-imported-cue-solo.png");
        view->dockedWorkbench()->setSolo(false);
        view->closeWorkbench();
    }

    app->doc()->resetModified();
    delete app;
}

/* A real busy cue, in the docked Workbench, at the three sizes a screen is:
   the pane is listed (qInfo "[WBPANE]": every visible control by name) and, with
   QLC_SHOT_DIR, shot. The show is a copy in a temporary folder. */
void ShowTreeWorkbench_Test::aBusyCourseCueAtThreeSizes()
{
    const QString src = QStringLiteral(COURSE_DIR "/shows/lesson-3-9-finish.qlcc");
    QVERIFY2(QFileInfo::exists(src), qPrintable(src));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath(QStringLiteral("show.qlcc"));
    QVERIFY(QFile::copy(src, path));
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
        QDir().mkpath(shots);

    App *app = new App();
    app->init();
    app->resize(1440, 900);
    app->showNormal();
    QVERIFY(QTest::qWaitForWindowExposed(app));
    QCOMPARE(app->loadXML(path), QFile::NoError);
    app->doc()->setMode(Doc::Design);
    QTest::qWait(600);
    ShowTreeView *view = ShowTreeView::instance();
    QWidget *w = view;
    while (w != nullptr && app->m_tab->indexOf(w) < 0)
        w = w->parentWidget();
    QVERIFY(w != nullptr);
    app->m_tab->setCurrentWidget(w);

    // The cue that carries the most in.
    ShowTreeController *st = app->doc()->showTree();
    quint32 pick = invalidId();
    int most = -1;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            const QList<ResolvedCue> rcs = st->resolved(l);
            for (int i = 0; i < l.cues.size() && i < rcs.size(); ++i)
            {
                int carried = 0;
                for (const ResolvedLayer &rl : rcs.at(i).layers)
                    carried += rl.own ? 0 : 1;
                if (carried > most)
                {
                    most = carried;
                    pick = l.cues.at(i).id;
                }
            }
        }
    QVERIFY(pick != invalidId());
    qInfo().noquote() << "[WBPANE] cue" << pick << "carries" << most << "layers";

    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &sz : sizes)
    {
        app->resize(sz);
        QTest::qWait(300);
        QVERIFY(view->openInWorkbench(pick));
        QTest::qWait(300);
        Workbench *bench = view->dockedWorkbench();
        QVERIFY(bench != nullptr);
        // Beside the tree the layers are one line: the page has the width.
        bench->layersFold()->setOpen(false);
        QTest::qWait(150);
        QVERIFY(bench->layersFold()->isVisible());
        QVERIFY(!bench->rows()->isVisible());
        QWidget *cuePage = view->findChild<QWidget *>("stInspector");
        QVERIFY(cuePage != nullptr && cuePage->isVisible());
        QVERIFY2(cuePage->width() > bench->width() * 9 / 10,
                 qPrintable(QStringLiteral("the page has %1 of %2").arg(cuePage->width()).arg(bench->width())));
        if (!shots.isEmpty())
            QVERIFY(app->grab().save(QDir(shots).filePath(
                QStringLiteral("cue-workbench-folded-%1x%2.png").arg(sz.width()).arg(sz.height()))));
        // Opened, as a click on it does.
        bench->layersFold()->setOpen(true);
        QTest::qWait(150);
        bench->rows()->expandAll();
        QStringList seen;
        for (QWidget *c : bench->findChildren<QWidget *>())
            if (!c->objectName().isEmpty() && c->isVisibleTo(bench) && c->isVisible())
                seen << c->objectName();
        qInfo().noquote() << "[WBPANE]" << sz.width() << "x" << sz.height() << seen.join(QLatin1Char(' '));
        const QString tag = QStringLiteral("%1x%2").arg(sz.width()).arg(sz.height());
        if (!shots.isEmpty())
            QVERIFY(app->grab().save(QDir(shots).filePath(QStringLiteral("cue-workbench-%1.png").arg(tag))));
        // Each tab of the cue page; the header and the rows stay in every one.
        QVERIFY(view->cueTabsShown());
        for (int t = 0; t < ShowTreeView::CueTabCount; ++t)
        {
            qInfo().noquote() << "[WBPANE]" << tag << "tab" << t;
            view->showCueTab(ShowTreeView::CueTab(t));
            QTest::qWait(150);
            QVERIFY(bench->findChild<QWidget *>("workbenchHeader")->isVisible());
            QVERIFY(bench->rows()->isVisible());
            if (t == ShowTreeView::CueTrackingTab)
            {
                // Nothing clipped: the list is as tall as its wrapped text needs.
                QLabel *tracked = view->findChild<QLabel *>("stCueTracked");
                if (tracked != nullptr && tracked->isVisible())
                    // The wrapped label's row settles on the layout pass after the tab
                    // shows (Windows' font metrics make it a later one): wait for it.
                    QTRY_VERIFY2_WITH_TIMEOUT(tracked->height() >= tracked->heightForWidth(tracked->width()),
                                              qPrintable(QStringLiteral("%1: %2 < %3 at width %4").arg(tag)
                                                         .arg(tracked->height()).arg(tracked->heightForWidth(tracked->width()))
                                                         .arg(tracked->width())), 3000);
            }
            if (!shots.isEmpty())
                QVERIFY(app->grab().save(QDir(shots).filePath(
                    QStringLiteral("cue-workbench-tab%1-%2.png").arg(t).arg(tag))));
        }
        qInfo().noquote() << "[WBPANE]" << tag << "closing";
        view->showCueTab(ShowTreeView::CueEditTab);
        QVERIFY(view->closeWorkbench());
        qInfo().noquote() << "[WBPANE]" << tag << "closed";
        if (!shots.isEmpty())
        {
            // The Library beside the tree, open and folded away.
            for (bool folded : { false, true })
            {
                view->setLibraryFolded(folded);
                QTest::qWait(150);
                QVERIFY(app->grab().save(QDir(shots).filePath(QStringLiteral("library-%1-%2.png")
                    .arg(folded ? QStringLiteral("folded") : QStringLiteral("open"), tag))));
            }
            view->setLibraryFolded(false);
            QTest::qWait(100);
        }
    }
    app->doc()->resetModified();
    qInfo().noquote() << "[WBPANE] deleting the app";
    delete app;
    qInfo().noquote() << "[WBPANE] app deleted";
}

/* Tab the cue page in the docked Workbench (Edit | Tracking | Timing):
   header and layer rows stay put, every control the page had is one tab click
   away -- found by its objectName -- and the tree's own page shows them all. */
void ShowTreeWorkbench_Test::theCuePageIsTabbedInTheWorkbench()
{
    // An App made by a test before this one started a show without Blocking.
    ShowFeatures::instance()->setOn(ShowFeatures::Blocking, true);
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // The tree's own page, no Workbench: the same tabs (Branson, build 4910:
    // "fail, no tabs at all" -- he edits a cue on the tree's page too).
    QVERIFY(view.selectNode(s.c2));
    QVERIFY(view.cueTabsShown());
    QVERIFY(view.findChild<QTabBar *>("stCueTabs")->isVisibleTo(&view));
    view.showCueTab(ShowTreeView::CueEditTab);
    QVERIFY(view.findChild<QWidget *>("stCueNumber")->isVisibleTo(&view));
    // Fades and "Next cue plays on" are on the Edit tab (F9), not the Timing one.
    QVERIFY(view.findChild<QWidget *>("stCueFadeIn")->isVisibleTo(&view));
    QVERIFY(!view.findChild<QWidget *>("stCueSkip")->isVisibleTo(&view));
    view.showCueTab(ShowTreeView::CueTimingTab);
    QVERIFY(view.findChild<QWidget *>("stCueSkip")->isVisibleTo(&view));
    QVERIFY(!view.findChild<QWidget *>("stCueFadeIn")->isVisibleTo(&view));
    QVERIFY(!view.findChild<QWidget *>("stCueNumber")->isVisibleTo(&view));
    view.showCueTab(ShowTreeView::CueEditTab);
    // The tree's own page, tabbed, at three sizes (UX review).
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
        {
            view.resize(sz);
            for (int t : { int(ShowTreeView::CueEditTab), int(ShowTreeView::CueTimingTab) })
            {
                view.showCueTab(ShowTreeView::CueTab(t));
                QTest::qWait(150);
                QVERIFY(view.grab().save(QDir(shots).filePath(
                    QStringLiteral("cue-tree-tab%1-%2x%3.png").arg(t).arg(sz.width()).arg(sz.height()))));
            }
        }
        view.resize(1024, 640);
        view.showCueTab(ShowTreeView::CueEditTab);
        QTest::qWait(100);
    }

    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    QTabBar *tabs = view.findChild<QTabBar *>("stCueTabs");
    QVERIFY(tabs != nullptr);
    QVERIFY(view.cueTabsShown());
    QVERIFY(tabs->isVisibleTo(&view));
    // The header and the layer rows are not in a tab.
    QVERIFY(bench->findChild<QWidget *>("workbenchHeader")->isVisibleTo(bench));
    QVERIFY(bench->rows()->isVisibleTo(bench));
    QVERIFY(!tabs->isAncestorOf(bench->rows()) && !bench->rows()->isAncestorOf(tabs));

    const QMap<ShowTreeView::CueTab, QStringList> byTab = {
        { ShowTreeView::CueEditTab, { "stCueNumber", "stCueName", "stCueColour", "stCueFadeIn", "stCueFadeOut",
                                      "stCueCurve", "stCueFollowRow", "stCueCallsEdit", "stCueBlocking" } },
        { ShowTreeView::CueTrackingTab, { "stCueMode", "stCueBase", "stCueMix", "stCueIncludes",
                                          "stIncludeAdd", "stCueTracked" } },
        { ShowTreeView::CueTimingTab, { "stCueTimecode", "stCueSkip",
                                        "stCueFast", "stCueNoMib" } },
    };
    // Along the bottom of every tab (0.7, the owner: "we can keep notes in the
    // bottom across all tabs").
    const QStringList always = { "stCueNote", "stCueNeedsWork", "stNoteInput", "stNoteAdd" };
    // Edit's Tune it rows (text colour, blocking) are behind More Cue
    // Settings at Standard (the depth plan, D1): opened, as a person would.
    view.setCueMoreOpen(true);
    for (auto it = byTab.cbegin(); it != byTab.cend(); ++it)
    {
        // One click on the tab, and everything it holds is there...
        const int index = int(it.key());
        QVERIFY(!tabs->isTabVisible(index) == false);
        QTest::mouseClick(tabs, Qt::LeftButton, Qt::NoModifier, tabs->tabRect(index).center());
        QCOMPARE(view.cueTab(), it.key());
        for (const QString &name : it.value())
        {
            QWidget *w = view.findChild<QWidget *>(name);
            QVERIFY2(w != nullptr, qPrintable(name));
            QVERIFY2(w->isVisibleTo(&view), qPrintable(name + " not shown on its tab"));
        }
        for (const QString &name : always)
        {
            QWidget *w = view.findChild<QWidget *>(name);
            QVERIFY2(w != nullptr, qPrintable(name));
            QVERIFY2(w->isVisibleTo(&view), qPrintable(name + " is not under this tab"));
            QVERIFY2(w->mapTo(&view, QPoint()).y() > tabs->mapTo(&view, QPoint(0, tabs->height())).y(), qPrintable(name));
        }
        // ...and what the other tabs hold is not.
        for (auto other = byTab.cbegin(); other != byTab.cend(); ++other)
            if (other.key() != it.key())
                for (const QString &name : other.value())
                    QVERIFY2(!view.findChild<QWidget *>(name)->isVisibleTo(&view), qPrintable(name));
        // The rows beside it are still the cue's.
        QVERIFY(bench->rows()->isVisibleTo(bench));
    }

    // What needs a look says so in its tab: the carried-in layers count.
    QVERIFY2(tabs->tabText(int(ShowTreeView::CueTrackingTab)).contains(QStringLiteral("Tracking · ")),
             qPrintable(tabs->tabText(int(ShowTreeView::CueTrackingTab))));
    // No tab for the notes: they are under all three, Needs work with them.
    QCOMPARE(tabs->count(), int(ShowTreeView::CueTabCount));
    QCheckBox *needsWork = view.findChild<QCheckBox *>("stCueNeedsWork");
    QVERIFY(needsWork != nullptr && !needsWork->isChecked());
    QVERIFY(m_doc->showTree()->setCuesNeedsWork({ s.c2 }, true));
    QTRY_VERIFY(needsWork->isChecked());

    // The last tab is remembered, for the session: close, open again.
    view.showCueTab(ShowTreeView::CueTimingTab);
    QVERIFY(view.closeWorkbench());
    // Back on the tree's own page: still tabbed, on the same tab.
    QVERIFY(view.cueTabsShown());
    QCOMPARE(view.cueTab(), ShowTreeView::CueTimingTab);
    QVERIFY(view.findChild<QWidget *>("stCueSkip")->isVisibleTo(&view));
    QVERIFY(view.openInWorkbench(s.c2));
    QCOMPARE(view.cueTab(), ShowTreeView::CueTimingTab);
    QVERIFY(view.findChild<QWidget *>("stCueSkip")->isVisibleTo(&view));
    // Another cue, same tab.
    QVERIFY(view.selectNode(s.c1));
    QVERIFY(view.findChild<QWidget *>("stCueSkip")->isVisibleTo(&view));
    view.showCueTab(ShowTreeView::CueEditTab);     // leave the next test its default
}

/* Beside the Show Tree a Workbench on a cue does not list its layers again
   (0.7, the owner, 2026-12-28: "why do we list layers .. it's literally in the
   show tree next to it?"): one line says how many and where from, the bench
   takes the page's place and width, and a click on the line has the rows as
   before, remembered. */
void ShowTreeWorkbench_Test::theLayersAreOneLineBesideTheTree()
{
    QSettings().remove("showtree/layersOpen/workbench");      // a computer that never opened it
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(s.c2));
    QCoreApplication::processEvents();
    QStackedWidget *pages = view.findChild<QStackedWidget *>("stInspector");
    QVERIFY(pages != nullptr);
    const int pageLeft = pages->mapTo(&view, QPoint()).x();
    const int treeWidth = view.m_tree->width();

    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    LayersFold *line = bench->layersFold();
    QTRY_VERIFY(line->isVisible());
    QVERIFY(!line->isOpen());
    QCOMPARE(line->text(), QString("1 layer here, 1 tracked in ▸"));
    QCOMPARE(line->accessibleName(), QString("Layers, folded: 1 layer here, 1 tracked in"));
    QVERIFY(bench->rowsFolded());
    QVERIFY(!bench->rows()->isVisible());
    // Where the page stood, as wide, and the tree keeps its width.
    QCoreApplication::processEvents();
    QCOMPARE(view.m_tree->width(), treeWidth);
    QVERIFY2(qAbs(pages->mapTo(&view, QPoint()).x() - pageLeft) <= 8,
             qPrintable(QString("the page went from %1 to %2").arg(pageLeft).arg(pages->mapTo(&view, QPoint()).x())));
    // ↩ Show Tree and what it is open on are still said.
    QVERIFY(bench->m_backBtn->isVisible());
    QVERIFY2(bench->m_dockBand->text().contains("2 Two"), qPrintable(bench->m_dockBand->text()));
    // Adding is not listing: + Scene and + Effect are on the line meanwhile.
    QToolButton *addEffect = bench->findChild<QToolButton *>("workbenchAddEffect");
    QToolButton *addScene = bench->findChild<QToolButton *>("workbenchAddScene");
    QVERIFY(addEffect->isVisible() && addScene->isVisible());
    QVERIFY(addEffect->isEnabled());
    QCOMPARE(addEffect->mapTo(bench, QPoint()).y(), line->mapTo(bench, QPoint()).y());
    QVERIFY(addScene->mapTo(bench, QPoint()).x() > line->mapTo(bench, QPoint(line->width() - 1, 0)).x());
    // The page's own list is not a second place for them.
    QVERIFY(!view.cueLayerList()->isVisibleTo(&view));
    QVERIFY(!view.findChild<QWidget *>("stCueLayersFold")->isVisibleTo(&view));

    // Hidden, the rows still follow the cue: a layer more, counted.
    Target floor;
    floor.fixtures << m_fixtures[4];
    QVERIFY(m_doc->showTree()->addLayer(s.c2, floor) != invalidId());
    QTRY_COMPARE(line->text(), QString("2 layers here, 1 tracked in ▸"));
    QTRY_COMPARE(bench->rows()->topLevelItemCount(), 3);

    // One click has the rows, as before; the next cue and the next Workbench
    // open the same way.
    QTest::mouseClick(line, Qt::LeftButton);
    QTRY_VERIFY(bench->rows()->isVisible());
    QVERIFY(!bench->rowsFolded());
    QCOMPARE(line->text(), QString("2 layers here, 1 tracked in ▾"));
    QVERIFY(QSettings().value("showtree/layersOpen/workbench").toBool());
    QVERIFY(bench->rows()->layerItem(layerNamed(bench->stack(), "USTs")) != nullptr);
    // ...and back under the rows, first on their bar, in the same order.
    QWidget *bar = bench->findChild<QWidget *>("workbenchAddBar");
    QVERIFY(bar->isAncestorOf(addScene) && bar->isAncestorOf(addEffect));
    QCoreApplication::processEvents();
    QVERIFY(addScene->x() < addEffect->x());
    QVERIFY(addEffect->x() < bench->findChild<QToolButton *>("workbenchUp")->x());
    QTest::mouseClick(line, Qt::LeftButton);
    QTRY_VERIFY(!bench->rows()->isVisible());
    QVERIFY(view.openInWorkbench(s.c1));
    QTRY_COMPARE(line->text(), QString("2 layers here ▸"));
    QVERIFY(!bench->rows()->isVisible());

    // Closed, everything is back where it was.
    QVERIFY(view.closeWorkbench());
    QCoreApplication::processEvents();
    QCOMPARE(view.m_tree->width(), treeWidth);
    QVERIFY(view.findChild<QWidget *>("stCueLayersFold")->isVisibleTo(&view));
}

/* With the rows folded the tree is where a layer is picked: Solo and the pane
   follow the tree, and picking the cue lets the layer go again (else Solo
   plays a layer nobody sees selected). */
void ShowTreeWorkbench_Test::theFoldedWorkbenchFollowsTheTreesPick()
{
    QSettings().remove("showtree/layersOpen/workbench");
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr && bench->rowsFolded());

    QVERIFY(view.selectNode(s.towersLayer1, s.c1));
    QTRY_COMPARE(bench->selectedLayer(), layerNamed(bench->stack(), "Towers"));
    QStackedWidget *pages = view.findChild<QStackedWidget *>("stInspector");
    QCOMPARE(pages->currentWidget(), view.m_layerPage);
    QVERIFY(pages->isVisible());

    QVERIFY(view.selectNode(s.c1));
    QTRY_COMPARE(bench->selectedLayer(), -1);
    QVERIFY(pages->isVisible());
    QVERIFY(view.findChild<QWidget *>("stCueNumber")->isVisibleTo(&view));
}

/* The Tracking tab's count changes while the tabs are off screen (the list's
   page is up): the tab is as wide as its new title, not cut off ("racking ·",
   0.6.0). */
void ShowTreeWorkbench_Test::aCountThatChangesOffScreenFitsItsTab()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTabBar *tabs = view.findChild<QTabBar *>("stCueTabs");
    QVERIFY(tabs != nullptr);

    QVERIFY(view.selectNode(s.c1));                      // nothing carried in
    QTest::qWait(50);
    QVERIFY(tabs->isVisible());
    QCOMPARE(tabs->tabText(ShowTreeView::CueTrackingTab), QStringLiteral("Tracking"));
    const int plain = tabs->tabRect(ShowTreeView::CueTrackingTab).width();

    QVERIFY(view.selectNode(s.list));
    QTest::qWait(50);
    QVERIFY(!tabs->isVisible());

    QVERIFY(view.selectNode(s.c2));                      // the USTs carry in
    QTest::qWait(50);
    QVERIFY(tabs->isVisible());
    QCOMPARE(tabs->tabText(ShowTreeView::CueTrackingTab), QStringLiteral("Tracking · 1"));
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        QVERIFY(view.grab().save(QDir(shots).filePath(QStringLiteral("cue-tabs-count.png"))));
    }
    const QRect laidOut = tabs->tabRect(ShowTreeView::CueTrackingTab);
    QVERIFY2(laidOut.width() > plain, qPrintable(QString("%1 <= %2").arg(laidOut.width()).arg(plain)));
    // The same as a layout made from scratch.
    tabs->setTabText(ShowTreeView::CueTrackingTab, tabs->tabText(ShowTreeView::CueTrackingTab));
    QCOMPARE(laidOut, tabs->tabRect(ShowTreeView::CueTrackingTab));
}

/* The tracked list wraps under itself: at 1024x640 nothing in it is clipped. */
void ShowTreeWorkbench_Test::theTrackedListWrapsAtASmallSize()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c2));
    view.showCueTab(ShowTreeView::CueTrackingTab);
    QTest::qWait(100);
    QLabel *tracked = view.findChild<QLabel *>("stCueTracked");
    QVERIFY(clickCueTabOf(&view, tracked));
    QVERIFY(tracked != nullptr && tracked->isVisibleTo(&view));
    QVERIFY(tracked->wordWrap());
    // Wide as the pane lets it, never wider, and tall enough for every line.
    QWidget *page = view.findChild<QWidget *>("stCuePage");
    QVERIFY(tracked->width() <= page->width());
    QVERIFY2(tracked->height() >= tracked->heightForWidth(tracked->width()),
             qPrintable(QString("%1 < %2").arg(tracked->height()).arg(tracked->heightForWidth(tracked->width()))));
    QVERIFY2(tracked->text().contains(QStringLiteral("USTs")), qPrintable(tracked->text()));
    view.showCueTab(ShowTreeView::CueEditTab);
}

/* Branson, 2026-11-27: "I see the indicators, but when I open the Workbench on
   the group it only does the last one." Three layers selected in the tree and
   opened in the Workbench are three selected there: a level changed reaches
   all three, and Undo puts all three back in one step. */
void ShowTreeWorkbench_Test::openingSeveralSelectedLayersEditsThemAll()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    FixtureGroup *third = new FixtureGroup(m_doc);
    third->setName("Rail");
    m_doc->addFixtureGroup(third);
    third->assignFixture(m_fixtures[4]);
    Target rt;
    rt.groups << third->id();
    const quint32 railLayer = st->addLayer(s.c1, rt);
    QVERIFY(st->setLayerLook(s.c1, railLayer, st->lookForPalette(s.low)));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    // Three layer rows of the cue, selected in the tree.
    const QList<quint32> layers = { s.towersLayer1, s.ustsLayer1, railLayer };
    QVERIFY(view.selectNode(layers.at(0), s.c1));
    for (quint32 id : layers)
    {
        QTreeWidgetItem *item = view.findItem(id, s.c1);
        QVERIFY(item != nullptr);
        item->setSelected(true);
    }
    QCOMPARE(view.selectedLayerRefs().size(), 3);
    QVERIFY2(view.currentCueId() == s.c1 && view.currentKind() == ShowTreeView::LayerNode,
             qPrintable(QString("cue %1 kind %2").arg(view.currentCueId()).arg(int(view.currentKind()))));
    QVERIFY(ShowLevel::shown(QStringLiteral("showtree.workbench")));
    QVERIFY(view.openSelectionInWorkbench());
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    QCoreApplication::processEvents();

    // All three are selected in the Workbench's rows and in the tree.
    int selectedLayers = 0;
    for (const ProgrammingOutline::Row &r : bench->rows()->selectedRows())
        selectedLayers += r.kind == ProgrammingOutline::CueLayerRow ? 1 : 0;
    QCOMPARE(selectedLayers, 3);
    QCOMPARE(view.selectedLayerRefs().size(), 3);
    QCOMPARE(view.multiLayers().size(), 3);

    // A level changed there is all three, in one undo step.
    const quint32 cur = view.currentId();
    QVERIFY(view.applyLook(s.c1, cur, Target(), st->lookForPalette(s.full)));
    for (quint32 id : layers)
    {
        const Layer *l = st->cue(s.c1)->layer(id);
        QVERIFY(l != nullptr && !l->looks.isEmpty());
        QCOMPARE(l->looks.first().palettes.value(0), s.full);
    }
    QVERIFY(st->undo());
    const quint32 want[] = { s.full, s.half, s.low };
    for (int i = 0; i < 3; ++i)
        QCOMPARE(st->cue(s.c1)->layer(layers.at(i))->looks.first().palettes.value(0), want[i]);
    QVERIFY(!st->canUndo());
}

QTEST_MAIN(ShowTreeWorkbench_Test)

/* 0.4 changelog: drag a cue layer's look row onto another layer in the
   docked Workbench. The real press-and-drag (QTest mouse events on the
   rows), not mimeData: it used to only select. Drag moves, Alt copies,
   each one undo step. */
void ShowTreeWorkbench_Test::aRealMouseDragMovesALookRowAndAltCopiesIt()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    ShowTreeController *st = m_doc->showTree();
    ProgrammingOutline *rows = bench->rows();
    const int towers = layerNamed(stack, "Towers");
    const int usts = layerNamed(stack, "USTs");
    QVERIFY(towers >= 0 && usts >= 0);
    rows->expandAll();
    QTreeWidgetItem *dimRow = bench->rows()->layerItem(towers)->child(attributeKeyed(stack, towers, KeyDimmer));
    QVERIFY(dimRow != nullptr);
    QVERIFY(bench->rows()->layerItem(usts) != nullptr);

    // The press-and-drag a hand makes, as window-system mouse events (the
    // button held, as the platform delivers it): a click selects the row,
    // then a press and moves past the start distance make the view start a
    // QDrag (seen as the QDrag it creates on the rows; it used to only
    // select). The offscreen platform has no pointer to carry a drop across
    // windows, so the drop is sent to the rows as drag events carrying what
    // the selected row drags.
    struct DragSpy : QObject
    {
        int drags = 0;
        bool eventFilter(QObject *, QEvent *e) override
        {
            // At ChildAdded the QDrag is still only a QObject being built: look again from the loop.
            if (e->type() == QEvent::ChildAdded)
            {
                QPointer<QObject> c = static_cast<QChildEvent *>(e)->child();
                QTimer::singleShot(0, this, [this, c]() { if (qobject_cast<QDrag *>(c.data()) != nullptr) ++drags; });
            }
            return false;
        }
    } spy;
    qApp->installEventFilter(&spy);
    QWidget *vp = rows->viewport();
    QWindow *win = view.windowHandle();
    QVERIFY(win != nullptr);
    auto inWindow = [&](const QPoint &p) { return vp->mapTo(view.window(), p); };
    struct Unspy { QObject *s; ~Unspy() { qApp->removeEventFilter(s); } } unspy{ &spy };
    auto drag = [&](Qt::KeyboardModifiers mods) {
        dimRow = rows->layerItem(towers)->child(attributeKeyed(stack, towers, KeyDimmer));
        QVERIFY(dimRow != nullptr);
        const QPoint from = inWindow(rows->visualItemRect(dimRow).center());
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, from);
        // The click schedules the rows' debounced rebuild (120 ms), which swaps
        // every item: pressing before it lands, or letting it land mid-drag,
        // loses the row. Let it finish -- no fixed wait, a loaded host overruns it.
        QCoreApplication::processEvents();
        QTRY_VERIFY_WITH_TIMEOUT([&]() {
            for (QTimer *tm : rows->findChildren<QTimer *>())
                if (tm->isActive())
                    return false;
            return true;
        }(), 10000);
        QCoreApplication::processEvents();
        dimRow = rows->layerItem(towers)->child(attributeKeyed(stack, towers, KeyDimmer));
        QVERIFY(dimRow != nullptr);
        if (!dimRow->isSelected())          // the rebuild may have dropped the click's selection
            rows->setCurrentItem(dimRow);
        const QPoint at = inWindow(rows->visualItemRect(dimRow).center());
        const int before = spy.drags;
        QTest::mousePress(win, Qt::LeftButton, mods, at);
        QTest::mouseMove(win, at + QPoint(5, 8), 10);
        QTest::mouseMove(win, at + QPoint(20, 16), 10);
        QTest::mouseMove(win, at + QPoint(40, 30), 10);
        QTest::mouseRelease(win, Qt::LeftButton, mods, at + QPoint(40, 30), 10);
        QVERIFY2(spy.drags > before, "pressing a look row and moving starts a drag");
        // What that selected row drags, dropped on the USTs layer.
        QVERIFY(rows->currentItem() != nullptr);
        QScopedPointer<QMimeData> carried(rows->mimeData(rows->selectedItems()));
        QVERIFY(carried != nullptr && carried->hasFormat(QString::fromLatin1(WorkbenchStack::attributeMimeType())));
        const QPoint to = rows->visualItemRect(rows->layerItem(layerNamed(stack, "USTs"))).center();
        QDragEnterEvent enter(dragPos(to), Qt::MoveAction | Qt::CopyAction, carried.data(), Qt::LeftButton, mods);
        QApplication::sendEvent(vp, &enter);
        QDragMoveEvent move(dragPos(to), Qt::MoveAction | Qt::CopyAction, carried.data(), Qt::LeftButton, mods);
        QApplication::sendEvent(vp, &move);
        QDropEvent drop(QPointF(to), Qt::MoveAction | Qt::CopyAction, carried.data(), Qt::LeftButton, mods);
        QApplication::sendEvent(vp, &drop);
    };

    // A drag moves it: USTs plays Full, Towers' own is gone; one undo step.
    drag(Qt::NoModifier);
    QCOMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));
    QVERIFY(st->cue(s.c1)->layer(s.towersLayer1)->look(KeyDimmer) == nullptr);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.half }));
    QCOMPARE(st->cue(s.c1)->layer(s.towersLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));

    // Alt held: a copy; Towers keeps its own, one undo step.
    QTRY_VERIFY(bench->rows()->layerItem(towers) != nullptr);
    rows->expandAll();
    dimRow = bench->rows()->layerItem(towers)->child(attributeKeyed(stack, towers, KeyDimmer));
    QVERIFY(dimRow != nullptr);
    drag(Qt::AltModifier);
    QTRY_COMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));
    QCOMPARE(st->cue(s.c1)->layer(s.towersLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.full }));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(s.c1)->layer(s.ustsLayer1)->look(KeyDimmer)->palettes, QList<quint32>({ s.half }));
}

/* 0.4 changelog: a scene played as it is (a square layer) can be released --
   Release is on its layer menu in the docked Workbench, it stops tracking
   into the next cue, in one undo step. */
void ShowTreeWorkbench_Test::aFunctionLayerCanBeReleasedFromTheDockedWorkbench()
{
    const Show s = SHOW();
    Scene *haze = new Scene(m_doc);
    haze->setName("Haze");
    m_doc->addFunction(haze);
    haze->setValue(m_fixtures[5], 0, 200);
    ShowTreeController *st = m_doc->showTree();
    Target ft;
    ft.function = haze->id();
    const quint32 hazeLayer = st->addLayer(s.c2, ft);
    const quint32 c3 = st->addCue(s.list, 1, "Three");
    st->clearUndo();
    QVERIFY(!st->cue(s.c2)->layer(hazeLayer)->release);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    // Cue Three, on its own: the haze tracks in from Two.
    QVERIFY(view.openInWorkbench(c3));
    QCOMPARE(settle(m_doc).at(5), 200);

    QVERIFY(view.openInWorkbench(s.c2));
    Workbench *bench = view.dockedWorkbench();
    WorkbenchStack *stack = bench->stack();
    const int row = layerNamed(stack, "Haze");
    QVERIFY(row >= 0);
    QCOMPARE(stack->layers().at(row).kind, WorkbenchStack::Layer::FunctionLayer);
    bool done = false;
    std::function<void()> poll;
    poll = [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
        {
            QTimer::singleShot(10, bench, poll);
            return;
        }
        QAction *release = menu->findChild<QAction *>("stLayerReleaseMenu");
        QVERIFY(release != nullptr && release->isCheckable() && !release->isChecked());
        release->trigger();
        done = true;
        menu->close();
    };
    QTimer::singleShot(10, bench, poll);
    stack->showMenu(row, -1, bench->mapToGlobal(QPoint(40, 40)));
    QVERIFY(done);
    QVERIFY(st->cue(s.c2)->layer(hazeLayer)->release);

    // Released: Three no longer carries the haze; one undo step takes it back.
    QVERIFY(view.openInWorkbench(c3));
    QCOMPARE(settle(m_doc).at(5), 0);
    QVERIFY(st->undo());
    QVERIFY(!st->cue(s.c2)->layer(hazeLayer)->release);
    QVERIFY(!st->canUndo());
    QVERIFY(view.openInWorkbench(c3));
    QCOMPARE(settle(m_doc).at(5), 200);
}

/* 0.4 changelog: a cue time typed and not yet left is what GO plays. In the
   docked Workbench's step header (a list's chaser walked step by step): a
   hold typed with no Return, the focus still in the field, then GO from
   elsewhere (ShowControl, as a key / OSC / VC does) -- the step has it. */
void ShowTreeWorkbench_Test::aHoldTypedInTheStepHeaderIsWhatGoPlays()
{
    const Show s = SHOW();
    Scene *one = new Scene(m_doc);
    one->setName("One look");
    m_doc->addFunction(one);
    Scene *two = new Scene(m_doc);
    two->setName("Two look");
    m_doc->addFunction(two);
    Chaser *chaser = new Chaser(m_doc);
    chaser->setName("Walk");
    chaser->setFadeInMode(Chaser::PerStep);
    chaser->setDurationMode(Chaser::PerStep);
    m_doc->addFunction(chaser);
    chaser->addStep(ChaserStep(one->id()));
    chaser->addStep(ChaserStep(two->id()));
    const quint32 chaserId = chaser->id();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QVERIFY(view.openInWorkbench(s.c1));
    Workbench *bench = view.dockedWorkbench();
    bench->open(chaserId);
    QCOMPARE(bench->loadedFunction(), chaserId);
    ChaserWalker *walker = qobject_cast<ChaserWalker *>(bench->m_stackWidget.data());
    QVERIFY(walker != nullptr);
    QLineEdit *hold = walker->findChild<QLineEdit *>("walkerHold");
    QVERIFY(hold != nullptr);
    QTRY_VERIFY(hold->isVisible() && hold->isEnabled());
    const uint before = chaser->steps().first().hold;

    hold->setFocus();
    QTRY_VERIFY(hold->hasFocus());
    hold->selectAll();
    QTest::keyClicks(hold, "7s");
    QVERIFY(hold->hasFocus());                         // not left, no Return
    QCOMPARE(chaser->steps().first().hold, before);

    // GO from elsewhere (a key, OSC, the VC): the step has the typed hold.
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = chaserId;
    QVERIFY(m_doc->showControl()->execute(go));
    QCOMPARE(qobject_cast<Chaser *>(m_doc->function(chaserId))->steps().first().hold, 7000u);
}
