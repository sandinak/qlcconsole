/*
  Q Light Controller Plus - Test Unit
  selectionsync_test.cpp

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
#include <QApplication>
#include <QTreeWidget>
#include <QLineEdit>
#include <QKeyEvent>
#include <QAction>
#include <QMenu>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "monitorfixtureitem.h"
#include "structurestudioview.h"
#include "pickmark.h"
#include "fixturemanager.h"
#include "showtreeview.h"
#include "treecuestack.h"
#include "workbench.h"
#include "workbenchstack.h"
#undef protected
#undef private

#include "selectionhintchip.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "programmercontroller.h"
#include "stageplatform.h"
#include "fixturetreewidget.h"
#include "selectionshape.h"
#include "selectionmenu.h"
#include "groupedits.h"
#include "cuechooser.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "fixturegroup.h"
#include "paletteops.h"
#include "collection.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "selectionsync_test.h"

using namespace ShowTree;

#define KColumnName 0

namespace
{

FixtureGroup *addGroup(Doc *doc, const QString &name, const QList<quint32> &fids)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    g->setSize(QSize(qMax(1, int(fids.size())), 1));
    doc->addFixtureGroup(g);
    for (quint32 fid : fids)
        g->assignFixture(fid);
    return g;
}

/* The texts of a menu, submenus as "Sub ▸ Item". */
QStringList menuTree(QMenu *m, const QString &prefix = QString())
{
    QStringList out;
    for (QAction *a : m->actions())
    {
        if (a->isSeparator())
            continue;
        out << prefix + a->text();
        if (a->menu() != nullptr)
            out << menuTree(a->menu(), prefix + a->text() + QStringLiteral(" ▸ "));
    }
    return out;
}

QTreeWidgetItem *fixtureRow(FixtureManager &mgr, quint32 fid)
{
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, PROP_ID).isValid() && !(*it)->data(KColumnName, PROP_HEAD).isValid()
            && !(*it)->data(KColumnName, PROP_GROUP).isValid()
            && (*it)->data(KColumnName, PROP_ID).toString().toUInt() == fid)
            return *it;
    return nullptr;
}

QTreeWidgetItem *groupRow(FixtureManager &mgr, quint32 gid)
{
    for (QTreeWidgetItemIterator it(mgr.m_fixtures_tree); *it != nullptr; ++it)
        if ((*it)->data(KColumnName, PROP_GROUP).isValid()
            && (*it)->data(KColumnName, PROP_GROUP).toUInt() == gid)
            return *it;
    return nullptr;
}

QList<quint32> sorted(QList<quint32> l)
{
    std::sort(l.begin(), l.end());
    return l;
}

/* The Lighting Studio on screen, for real clicks and lassos. */
class PlotOnScreen
{
public:
    explicit PlotOnScreen(Doc *doc)
        : monitor(&window, doc)
        , plot(monitor.m_graphicsView)
    {
        window.resize(1900, 800);
        monitor.resize(1900, 800);
        window.show();
        monitor.show();
        QCoreApplication::processEvents();
    }
    QPoint at(quint32 fid) const
    {
        // Hidden ones too: a lasso goes round where they are.
        const MonitorFixtureItem *item = plot->m_fixtures.value(fid);
        return plot->mapFromScene(item->mapRectToScene(item->iconRect()).center());
    }
    void click(const QPoint &p, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        QTest::mouseClick(plot->viewport(), Qt::LeftButton, mods, p);
    }
    void lasso(const QPoint &from, const QPoint &to, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        QWidget *vp = plot->viewport();
        QTest::mousePress(vp, Qt::LeftButton, mods, from);
        for (int i = 1; i <= 6; ++i)
        {
            const QPoint p = from + (to - from) * i / 6;
            QMouseEvent move(QEvent::MouseMove, p, vp->mapToGlobal(p), Qt::NoButton, Qt::LeftButton, mods);
            QApplication::sendEvent(vp, &move);
        }
        QTest::mouseRelease(vp, Qt::LeftButton, mods, to);
    }
    /* Round fixtures @p a to @p b of a row, clear of the ones beside them. */
    void lassoRow(quint32 a, quint32 b, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        const QPoint one = at(a), two = at(b);
        const int half = spacing() / 2;
        lasso(QPoint(one.x() - half, one.y() - 60), QPoint(two.x() + half, two.y() + 60), mods);
    }
    int spacing() const { return at(1).x() - at(0).x(); }

    QWidget window;
    Monitor monitor;
    MonitorGraphicsView *plot;
};

}

void SelectionSync_Test::init()
{
    m_doc = new Doc(this);
    m_doc->inputOutputMap()->addUniverse();
    m_fixtures.clear();
    for (int i = 0; i < 8; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Dim %1").arg(i + 1));
        f->setAddress(quint32(i));
        f->setUniverse(0);
        f->setChannels(1);
        QVERIFY(m_doc->addFixture(f));
        m_fixtures << f->id();
        // On the plot, one metre apart in a row.
        m_doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(1000.0f * (i + 1), 2000.0f, 0.0f));
    }
    m_doc->setMode(Doc::Design);
}

void SelectionSync_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    delete m_doc;
    m_doc = nullptr;
}

/****************************************************************************
 * One selection
 ****************************************************************************/

void SelectionSync_Test::studioPickWorkbenchFollowsHidden()
{
    Scene *s = new Scene(m_doc);
    s->setName("Look");
    QVERIFY(m_doc->addFunction(s));
    s->addFixture(m_fixtures[0]);

    // The Build tab not in front: its Workbench, never shown.
    Workbench wb(m_doc);
    wb.load(s->id());
    QVERIFY(!wb.isVisible());

    StructureStudioView studio(m_doc, StructureStudioView::StageKind, 0);
    const QList<quint32> pick{ m_fixtures[1], m_fixtures[2] };
    emit studio.fixturesSelected(pick);       // what a click / cmd-click emits

    QCOMPARE(m_doc->programmerSelection(), pick);
    QCOMPARE(wb.selectedFixtures(), pick);
    QCOMPARE(int(wb.currentPage()), int(Workbench::TargetPage));

    // Cleared anywhere: the Workbench lets go too.
    m_doc->clearProgrammerSelection();
    QVERIFY(wb.selectedFixtures().isEmpty());
}

void SelectionSync_Test::plotAndStudioSync()
{
    QWidget parent;
    Monitor mon(&parent, m_doc);
    MonitorGraphicsView *plot = mon.m_graphicsView;
    QVERIFY(plot != nullptr);
    QVERIFY(plot->m_fixtures.contains(m_fixtures[0]));
    StructureStudioView studio(m_doc, StructureStudioView::StageKind, 0);

    // A pick on the plot: the programmer's, ringed in the Studio.
    plot->m_scene->clearSelection();
    plot->m_fixtures.value(m_fixtures[0])->setSelected(true);
    mon.slotViewClicked();
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ m_fixtures[0] });
    QCOMPARE(studio.highlighted(), QList<quint32>{ m_fixtures[0] });
    QVERIFY(plot->m_fixtures.value(m_fixtures[0])->isHighlighted());

    // A pick in the Studio: ringed on the plot, the old one let go.
    emit studio.fixturesSelected({ m_fixtures[3], m_fixtures[4] });
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ m_fixtures[3], m_fixtures[4] }));
    QVERIFY(plot->m_fixtures.value(m_fixtures[3])->isHighlighted());
    QVERIFY(plot->m_fixtures.value(m_fixtures[4])->isHighlighted());
    QVERIFY(!plot->m_fixtures.value(m_fixtures[0])->isHighlighted());
    QCOMPARE(sorted(studio.highlighted()), sorted({ m_fixtures[3], m_fixtures[4] }));

    // Another Studio window opens on it as well.
    StructureStudioView overview(m_doc, StructureStudioView::StageKind, 0);
    QCOMPARE(sorted(overview.highlighted()), sorted({ m_fixtures[3], m_fixtures[4] }));
}

void SelectionSync_Test::structureEditorRingsItsOwn()
{
    // No structure 99: nothing is mounted on it, so nothing rings there.
    StructureStudioView editor(m_doc, StructureStudioView::TrussKind, 99);
    m_doc->setProgrammerSelection({ m_fixtures[0], m_fixtures[1] });
    QVERIFY(editor.highlighted().isEmpty());
}

void SelectionSync_Test::fixtureManagerPicks()
{
    FixtureGroup *g = addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1], m_fixtures[2] });
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(900, 600);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));

    QTreeWidgetItem *row = fixtureRow(mgr, m_fixtures[5]);
    QVERIFY(row != nullptr);
    mgr.m_fixtures_tree->clearSelection();
    row->setSelected(true);
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ m_fixtures[5] });

    // A group row: its fixtures (decided, can change).
    QTreeWidgetItem *grow = groupRow(mgr, g->id());
    QVERIFY(grow != nullptr);
    mgr.m_fixtures_tree->clearSelection();
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ m_fixtures[5] });   // a deselect: no pick
    grow->setSelected(true);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted(g->fixtureList()));

    // Hidden: the tree's own business (a rebuild there is no pick).
    mgr.hide();
    mgr.m_fixtures_tree->clearSelection();
    fixtureRow(mgr, m_fixtures[6])->setSelected(true);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted(g->fixtureList()));
}

void SelectionSync_Test::noSignalLoop()
{
    Scene *s = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(s));
    s->addFixture(m_fixtures[0]);
    QWidget parent;
    Monitor mon(&parent, m_doc);
    Workbench wb(m_doc);
    wb.load(s->id());
    StructureStudioView studio(m_doc, StructureStudioView::StageKind, 0);

    QSignalSpy spy(m_doc, &Doc::programmerSelectionChanged);
    emit studio.fixturesSelected({ m_fixtures[1] });
    QCOMPARE(spy.count(), 1);
    wb.selectFixtures({ m_fixtures[2] });
    QCOMPARE(spy.count(), 2);
    mon.pickFixtures({ m_fixtures[3] });
    QCOMPARE(spy.count(), 3);
    m_doc->setProgrammerSelection({ m_fixtures[3] });        // the same: nothing
    QCOMPARE(spy.count(), 3);
    QCOMPARE(wb.selectedFixtures(), QList<quint32>{ m_fixtures[3] });
}

/****************************************************************************
 * Selection ▸ New Layer from Selection / Add to Current Layer
 ****************************************************************************/

void SelectionSync_Test::newLayerFunctionStack()
{
    Scene *base = new Scene(m_doc);
    base->setName("Base");
    QVERIFY(m_doc->addFunction(base));
    Collection *c = new Collection(m_doc);
    c->setName("Look");
    QVERIFY(m_doc->addFunction(c));
    QVERIFY(c->addFunction(base->id()));
    const quint32 cid = c->id();
    const quint32 baseId = base->id();

    Workbench wb(m_doc);
    wb.load(cid);
    const QList<quint32> pick{ m_fixtures[4], m_fixtures[5] };
    QVERIFY2(wb.newLayerBlocker(pick).isEmpty(), qPrintable(wb.newLayerBlocker(pick)));
    QVERIFY(wb.newLayerFromFixtures(pick));

    Collection *col = qobject_cast<Collection *>(m_doc->function(cid));
    QCOMPARE(col->functions().size(), 2);
    const quint32 made = col->functions().last();
    Scene *n = qobject_cast<Scene *>(m_doc->function(made));
    QVERIFY(n != nullptr);
    QCOMPARE(n->fixtures(), pick);              // not one group: discrete
    QVERIFY(n->fixtureGroups().isEmpty());
    QCOMPARE(wb.currentSceneId(), made);        // selected, ready to edit
    QCOMPARE(m_doc->programmerSelection(), pick);

    // One undo takes it all back.
    QVERIFY(m_doc->paletteOps()->undo());
    col = qobject_cast<Collection *>(m_doc->function(cid));
    QCOMPARE(col->functions().size(), 1);
    QVERIFY(m_doc->function(made) == nullptr);

    // Whole groups: a layer each, on the group (it tracks it). One undo.
    FixtureGroup *sr = addGroup(m_doc, "SR Tower", { m_fixtures[0], m_fixtures[1] });
    FixtureGroup *sl = addGroup(m_doc, "SL Tower", { m_fixtures[2], m_fixtures[3] });
    QVERIFY(wb.newLayerFromFixtures({ m_fixtures[0], m_fixtures[1], m_fixtures[2], m_fixtures[3], m_fixtures[7] }));
    col = qobject_cast<Collection *>(m_doc->function(cid));
    QCOMPARE(col->functions().size(), 4);
    Scene *first = qobject_cast<Scene *>(m_doc->function(col->functions().at(1)));
    Scene *second = qobject_cast<Scene *>(m_doc->function(col->functions().at(2)));
    Scene *rest = qobject_cast<Scene *>(m_doc->function(col->functions().at(3)));
    QVERIFY(first && second && rest);
    QCOMPARE(first->fixtureGroups(), QList<quint32>{ sl->id() });      // name order on a tie
    QVERIFY(first->fixtures().isEmpty());
    QCOMPARE(second->fixtureGroups(), QList<quint32>{ sr->id() });
    QCOMPARE(rest->fixtures(), QList<quint32>{ m_fixtures[7] });
    QVERIFY(m_doc->paletteOps()->undo());
    QCOMPARE(qobject_cast<Collection *>(m_doc->function(cid))->functions().size(), 1);

    // A scene alone is one layer: no new layers there.
    Workbench alone(m_doc);
    alone.load(baseId);
    QVERIFY(!alone.newLayerBlocker(pick).isEmpty());
    QVERIFY(!alone.newLayerFromFixtures(pick));
}

void SelectionSync_Test::addToLayerFunctionStack()
{
    Scene *s = new Scene(m_doc);
    s->setName("Look");
    QVERIFY(m_doc->addFunction(s));
    s->addFixture(m_fixtures[0]);
    const quint32 sid = s->id();
    FixtureGroup *g = addGroup(m_doc, "Front Wash", { m_fixtures[4], m_fixtures[5] });

    Workbench wb(m_doc);
    wb.load(sid);
    QCOMPARE(wb.currentLayer(), 0);
    QVERIFY2(wb.addToLayerBlocker({ m_fixtures[2] }).isEmpty(), qPrintable(wb.addToLayerBlocker({ m_fixtures[2] })));
    QVERIFY(wb.addFixturesToCurrentLayer({ m_fixtures[2], m_fixtures[4], m_fixtures[5] }));
    Scene *after = qobject_cast<Scene *>(m_doc->function(sid));
    QCOMPARE(after->fixtures(), QList<quint32>({ m_fixtures[0], m_fixtures[2] }));
    QCOMPARE(after->fixtureGroups(), QList<quint32>{ g->id() });

    QVERIFY(m_doc->paletteOps()->undo());
    after = qobject_cast<Scene *>(m_doc->function(sid));
    QCOMPARE(after->fixtures(), QList<quint32>{ m_fixtures[0] });
    QVERIFY(after->fixtureGroups().isEmpty());

    // Nothing loaded: says why.
    Workbench empty(m_doc);
    QVERIFY(!empty.addToLayerBlocker({ m_fixtures[2] }).isEmpty());
}

void SelectionSync_Test::newLayerTreeCueStack()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "One");
    st->clearUndo();
    FixtureGroup *sr = addGroup(m_doc, "SR Tower", { m_fixtures[0], m_fixtures[1] });
    FixtureGroup *sl = addGroup(m_doc, "SL Tower", { m_fixtures[2], m_fixtures[3] });

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(cue));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr && bench->isVisible());
    QVERIFY(qobject_cast<TreeCueStack *>(bench->stack()) != nullptr);
    QCOMPARE(SelectionMenu::currentWorkbench(), bench);

    // Discrete fixtures: one layer of the cue's own on them.
    QVERIFY(bench->newLayerFromFixtures({ m_fixtures[5], m_fixtures[6] }));
    QCOMPARE(st->cue(cue)->layers.size(), 1);
    QCOMPARE(sorted(st->cue(cue)->layers.first().target.fixtures), sorted({ m_fixtures[5], m_fixtures[6] }));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(cue)->layers.size(), 0);

    // Two whole groups and a stray: a layer each, one undo step.
    QVERIFY(bench->newLayerFromFixtures({ m_fixtures[0], m_fixtures[1], m_fixtures[2], m_fixtures[3], m_fixtures[7] }));
    QCOMPARE(st->cue(cue)->layers.size(), 3);
    QList<quint32> groups;
    for (const Layer &l : st->cue(cue)->layers)
        groups << l.target.groups;
    QCOMPARE(sorted(groups), sorted({ sr->id(), sl->id() }));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(cue)->layers.size(), 0);

    // Add to Current Layer: into the layer selected.
    QVERIFY(bench->newLayerFromFixtures({ m_fixtures[5] }));
    QCOMPARE(st->cue(cue)->layers.size(), 1);
    QVERIFY2(bench->addToLayerBlocker({ m_fixtures[6] }).isEmpty(),
             qPrintable(bench->addToLayerBlocker({ m_fixtures[6] })));
    QVERIFY(bench->addFixturesToCurrentLayer({ m_fixtures[6] }));
    QCOMPARE(sorted(st->cue(cue)->layers.first().target.fixtures), sorted({ m_fixtures[5], m_fixtures[6] }));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(cue)->layers.first().target.fixtures, QList<quint32>{ m_fixtures[5] });
}

/****************************************************************************
 * The menu
 ****************************************************************************/

void SelectionSync_Test::selectionMenu()
{
    Collection *c = new Collection(m_doc);
    QVERIFY(m_doc->addFunction(c));
    const quint32 cid = c->id();
    addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1] });
    Workbench wb(m_doc);
    wb.load(cid);

    QMenu menu;
    QMenu *sub = SelectionMenu::addTo(&menu, m_doc, { m_fixtures[0], m_fixtures[1] }, &wb);
    QVERIFY(sub != nullptr);
    QCOMPARE(sub->title(), QString("Use in Cue"));
    QCOMPARE(menu.actions().size(), 1);         // one entry on the menu itself

    QAction *add = sub->findChild<QAction *>("useInCueAddToLayer");
    QVERIFY(add != nullptr && !add->isEnabled());   // an empty collection: no layer
    QVERIFY(!add->toolTip().isEmpty());
    QAction *newLayer = sub->findChild<QAction *>("useInCueNewLayer");
    QVERIFY(newLayer != nullptr && newLayer->isEnabled());
    newLayer->trigger();
    Collection *col = qobject_cast<Collection *>(m_doc->function(cid));
    QCOMPARE(col->functions().size(), 1);
    Scene *made = qobject_cast<Scene *>(m_doc->function(col->functions().first()));
    QCOMPARE(made->fixtureGroups().size(), 1);  // the group, not its fixtures

    // No Workbench anywhere: disabled, saying why.
    QMenu none;
    QMenu *nsub = SelectionMenu::addTo(&none, m_doc, { m_fixtures[3] });
    QAction *nl = nsub->findChild<QAction *>("useInCueNewLayer");
    QVERIFY(nl != nullptr && !nl->isEnabled());
    QVERIFY(!nl->toolTip().isEmpty());
}

/* A collection open in Build: a scene on the group they are, or on just those
   lights, in the same place. */
void SelectionSync_Test::useInCueSaysItIsTheGroup()
{
    addGroup(m_doc, "USTs", { m_fixtures[0], m_fixtures[1], m_fixtures[2] });
    Collection *c = new Collection(m_doc);
    c->setName("Look");
    QVERIFY(m_doc->addFunction(c));
    for (int i = 5; i < 7; ++i)
    {
        Scene *s = new Scene(m_doc);
        s->addFixture(m_fixtures[i]);
        QVERIFY(m_doc->addFunction(s));
        c->addFunction(s->id());
    }
    const quint32 cid = c->id();
    auto scenes = [this, cid]() {
        QStringList out;
        for (quint32 id : qobject_cast<Collection *>(m_doc->function(cid))->functions())
            if (const Scene *s = qobject_cast<Scene *>(m_doc->function(id)))
                out << QStringLiteral("%1+%2").arg(s->fixtureGroups().count()).arg(s->fixtures().count());
        return out;
    };
    QString said, other;
    std::function<void()> undo, doOther;
    GroupEdits::setNotice([&](const QString &t, const std::function<void()> &u, const QString &o,
                              const std::function<void()> &d) { said = t; undo = u; other = o; doOther = d; });
    const auto off = qScopeGuard([]() { GroupEdits::setNotice({}); });

    Workbench wb(m_doc);
    wb.load(cid);
    wb.selectLayer(0);
    QMenu menu;
    QMenu *sub = SelectionMenu::addTo(&menu, m_doc, { m_fixtures[0], m_fixtures[1], m_fixtures[2] }, &wb);
    QAction *add = sub->findChild<QAction *>("useInCueNewLayer");
    QCOMPARE(add->toolTip(), QString("One layer on the group “USTs”, selected and ready to edit"));
    add->trigger();
    QCOMPARE(scenes(), QStringList({ "0+1", "1+0", "0+1" }));
    QCOMPARE(said, QString("New layer in Collection “Look”: USTs. These 3 lights are that group, so changes to it will follow."));
    QCOMPARE(other, QString("Use Just the 3 Lights"));
    // The Workbench shows something else by the time it's clicked.
    Scene *elsewhere = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(elsewhere));
    wb.load(elsewhere->id());
    doOther();
    QCOMPARE(scenes(), QStringList({ "0+1", "0+3", "0+1" }));
    QCOMPARE(wb.stack()->rootFunction(), elsewhere->id());
    undo();
    QCOMPARE(scenes(), QStringList({ "0+1", "0+1" }));
    // Loose lights: made, with nothing to say.
    said.clear();
    wb.load(cid);
    QMenu again;
    SelectionMenu::addTo(&again, m_doc, { m_fixtures[0], m_fixtures[1] }, &wb)
        ->findChild<QAction *>("useInCueNewLayer")->trigger();
    QCOMPARE(scenes().last(), QString("0+2"));
    QCOMPARE(said, QString());
}

/* A show has two hundred cues: a cue that isn't open is found by typing
   part of its number, name or song, and the last ones used are at hand. */
void SelectionSync_Test::useInACueThatIsNotOpen()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Spring Show");
    const quint32 list = st->addCueList(prod, "Main", ListMode::Tracking);
    QList<quint32> cues;
    for (int i = 0; i < 220; ++i)
        cues << st->addCue(list, -1, i == 120 ? QString("Moonrise") : QString("Look %1").arg(i + 1));
    st->clearUndo();
    QCOMPARE(CueChooser::cueCount(m_doc), 220);

    // Typed: only what matches is left, and Return takes it.
    CueChooser chooser(m_doc, "Use in Cue");
    QLineEdit *search = chooser.findChild<QLineEdit *>("cueChooserSearch");
    QTreeWidget *tree = chooser.findChild<QTreeWidget *>("cueChooserTree");
    QVERIFY(search != nullptr && tree != nullptr);
    search->setText("moon");
    QApplication::processEvents();
    QCOMPARE(chooser.cueId(), cues.at(120));

    // From the menu, with nothing open: a layer in that cue, one undo step.
    QVERIFY(SelectionMenu::recentCues(m_doc).isEmpty());
    QMenu menu;
    QMenu *sub = SelectionMenu::addTo(&menu, m_doc, { m_fixtures[0] });
    QAction *choose = sub->findChild<QAction *>("useInCueChoose");
    QVERIFY(choose != nullptr && choose->isEnabled());
    QTimer::singleShot(0, []() {
        QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(d != nullptr);
        d->findChild<QLineEdit *>("cueChooserSearch")->setText("moon");
        d->accept();
    });
    choose->trigger();
    QCOMPARE(st->cue(cues.at(120))->layers.size(), 1);
    QCOMPARE(st->cue(cues.at(120))->layers.first().target.fixtures, QList<quint32>{ m_fixtures[0] });

    // It is the first of Recent Cues now, by its number and name.
    QCOMPARE(SelectionMenu::recentCues(m_doc), QList<quint32>{ cues.at(120) });
    QMenu again;
    QMenu *recent = SelectionMenu::addTo(&again, m_doc, { m_fixtures[1] })->findChild<QMenu *>("useInCueRecent");
    QVERIFY(recent != nullptr);
    QVERIFY2(recent->actions().first()->text().contains("Moonrise"), qPrintable(recent->actions().first()->text()));
    recent->actions().first()->trigger();
    QCOMPARE(st->cue(cues.at(120))->layers.size(), 2);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(cues.at(120))->layers.size(), 1);

    // A cue that has gone is not offered.
    QVERIFY(st->undo());
    QVERIFY(st->removeCue(cues.at(120)));
    QVERIFY(SelectionMenu::recentCues(m_doc).isEmpty());
}

void SelectionSync_Test::plotMenu()
{
    QWidget parent;
    Monitor mon(&parent, m_doc);
    MonitorGraphicsView *plot = mon.m_graphicsView;
    MonitorGraphicsView::MenuPlace place;
    place.selection << qMakePair(QStringLiteral("fixture"), m_fixtures[0])
                    << qMakePair(QStringLiteral("fixture"), m_fixtures[1]);
    QMenu menu;
    plot->buildItemMenu(&menu, QStringLiteral("fixture"), m_fixtures[0], place, QPointF());
    const QStringList texts = menuTree(&menu);
    QVERIFY2(texts.contains("Group ▸ New Fixture Group (Light Together)…"), qPrintable(texts.join(" | ")));
    QVERIFY2(texts.contains("Group ▸ New Stage Group (Move Together)"), qPrintable(texts.join(" | ")));
    QVERIFY(menu.findChild<QMenu *>("useInCueMenu") != nullptr);
    // Select ▸ only selects.
    for (const QString &t : texts)
        if (t.startsWith("Select ▸ "))
            QVERIFY2(t.startsWith("Select ▸ All "), qPrintable(t));
    QVERIFY2(texts.contains("Move to Plot Layer ▸ New Plot Layer from Selection…"), qPrintable(texts.join(" | ")));
    QVERIFY2(!texts.contains("New Layer from Selection…"), qPrintable(texts.join(" | ")));
}

/****************************************************************************
 * Groups recognised
 ****************************************************************************/

void SelectionSync_Test::exactGroup()
{
    FixtureGroup *fw = addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1], m_fixtures[2] });
    const SelectionShape shape = SelectionShape::resolve(m_doc, { m_fixtures[2], m_fixtures[0], m_fixtures[1] });
    QCOMPARE(shape.groups, QList<quint32>{ fw->id() });
    QVERIFY(shape.fixtures.isEmpty());
    QCOMPARE(SelectionShape::label(m_doc, { m_fixtures[0], m_fixtures[1], m_fixtures[2] }),
             QString("Front Wash (3)"));

    // A partial match stays discrete.
    const SelectionShape part = SelectionShape::resolve(m_doc, { m_fixtures[0], m_fixtures[1] });
    QVERIFY(part.groups.isEmpty());
    QCOMPARE(SelectionShape::label(m_doc, { m_fixtures[0], m_fixtures[1] }), QString("2 fixtures"));
}

void SelectionSync_Test::twoGroupsAndStray()
{
    FixtureGroup *sr = addGroup(m_doc, "SR Tower", { m_fixtures[0], m_fixtures[1], m_fixtures[2] });
    FixtureGroup *sl = addGroup(m_doc, "SL Tower", { m_fixtures[3], m_fixtures[4], m_fixtures[5] });
    const QList<quint32> both{ m_fixtures[0], m_fixtures[1], m_fixtures[2],
                               m_fixtures[3], m_fixtures[4], m_fixtures[5] };
    SelectionShape shape = SelectionShape::resolve(m_doc, both);
    QCOMPARE(shape.groups, QList<quint32>({ sl->id(), sr->id() }));   // a tie: name order
    QVERIFY(shape.fixtures.isEmpty());
    QCOMPARE(SelectionShape::label(m_doc, both), QString("SL Tower + SR Tower (6)"));

    // A group and a stray: the stray stays a fixture beside it.
    const QList<quint32> withStray{ m_fixtures[0], m_fixtures[1], m_fixtures[2], m_fixtures[7] };
    shape = SelectionShape::resolve(m_doc, withStray);
    QCOMPARE(shape.groups, QList<quint32>{ sr->id() });
    QCOMPARE(shape.fixtures, QList<quint32>{ m_fixtures[7] });
    QCOMPARE(SelectionShape::label(m_doc, withStray), QString("SR Tower + 1 fixture"));

    // A parent equal to both: the parent.
    FixtureGroup *towers = addGroup(m_doc, "Towers", both);
    shape = SelectionShape::resolve(m_doc, both);
    QCOMPARE(shape.groups, QList<quint32>{ towers->id() });
    QList<quint32> plusStray = both;
    plusStray << m_fixtures[7];
    shape = SelectionShape::resolve(m_doc, plusStray);
    QCOMPARE(shape.groups, QList<quint32>{ towers->id() });
    QCOMPARE(shape.fixtures, QList<quint32>{ m_fixtures[7] });
}

void SelectionSync_Test::mostUsedWins()
{
    FixtureGroup *a = addGroup(m_doc, "A Wash", { m_fixtures[0], m_fixtures[1] });
    FixtureGroup *b = addGroup(m_doc, "B Wash", { m_fixtures[0], m_fixtures[1] });
    QCOMPARE(SelectionShape::resolve(m_doc, { m_fixtures[0], m_fixtures[1] }).groups, QList<quint32>{ a->id() });
    // B used in a scene: B.
    Scene *s = new Scene(m_doc);
    QVERIFY(m_doc->addFunction(s));
    s->addFixtureGroup(b->id());
    QCOMPARE(SelectionShape::groupUsage(m_doc, b->id()), 1);
    QCOMPARE(SelectionShape::resolve(m_doc, { m_fixtures[0], m_fixtures[1] }).groups, QList<quint32>{ b->id() });
}

/****************************************************************************
 * Near misses
 ****************************************************************************/

void SelectionSync_Test::nearMissHints()
{
    addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1], m_fixtures[2],
                                    m_fixtures[3], m_fixtures[4], m_fixtures[5] });
    const QList<quint32> five{ m_fixtures[0], m_fixtures[1], m_fixtures[2], m_fixtures[3], m_fixtures[4] };

    // One missing: select all 6?
    SelectionShape::Hint h = SelectionShape::hint(m_doc, five);
    QCOMPARE(int(h.kind), int(SelectionShape::Hint::AddMissing));
    QCOMPARE(h.fixtures, QList<quint32>{ m_fixtures[5] });
    QCOMPARE(h.text, QString("Front Wash is 6 — select all 6?"));
    QCOMPARE(h.result.size(), 6);

    // Three of six: no offer from a click...
    const QList<quint32> three{ m_fixtures[0], m_fixtures[1], m_fixtures[2] };
    QVERIFY(SelectionShape::hint(m_doc, three).isNull());
    // ...but a band that just missed the fourth (within a third of the spacing).
    QHash<quint32, QPointF> pos;
    for (int i = 0; i < 6; ++i)
        pos.insert(m_fixtures[i], QPointF(i * 1.0, 0.0));
    h = SelectionShape::hint(m_doc, three, pos, QRectF(QPointF(-0.5, -0.5), QPointF(2.75, 0.5)));
    QCOMPARE(int(h.kind), int(SelectionShape::Hint::AddMissing));
    QVERIFY(h.nearBand);
    QCOMPARE(h.fixtures, QList<quint32>{ m_fixtures[3] });
    // A band well short of it: nothing.
    QVERIFY(SelectionShape::hint(m_doc, three, pos, QRectF(QPointF(-0.5, -0.5), QPointF(2.4, 0.5))).isNull());

    // The whole group and one stray: drop it?
    QList<quint32> stray{ m_fixtures[0], m_fixtures[1], m_fixtures[2], m_fixtures[3], m_fixtures[4],
                          m_fixtures[5], m_fixtures[7] };
    h = SelectionShape::hint(m_doc, stray);
    QCOMPARE(int(h.kind), int(SelectionShape::Hint::DropStray));
    QCOMPARE(h.fixtures, QList<quint32>{ m_fixtures[7] });
    QCOMPARE(h.result.size(), 6);

    // Exactly the group, or one fixture: nothing.
    stray.removeLast();
    QVERIFY(SelectionShape::hint(m_doc, stray).isNull());
    QVERIFY(SelectionShape::hint(m_doc, { m_fixtures[0] }).isNull());
}

void SelectionSync_Test::hintChip()
{
    addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1], m_fixtures[2] });
    QWidget host;
    host.resize(400, 300);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    SelectionHintChip chip(m_doc, &host);

    const QList<quint32> two{ m_fixtures[0], m_fixtures[1] };
    m_doc->setProgrammerSelection(two);
    chip.offer(SelectionShape::hint(m_doc, two), QPoint(20, 20));
    QVERIFY(chip.isOffering());
    QCOMPARE(chip.text(), QString("Front Wash is 3 — select all 3?"));
    QCOMPARE(m_doc->programmerSelection(), two);            // offered, not applied

    // Esc in the view: gone, the selection as it was.
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&host, &esc);
    QVERIFY(!chip.isOffering());
    QCOMPARE(m_doc->programmerSelection(), two);

    // Tab takes it.
    chip.offer(SelectionShape::hint(m_doc, two), QPoint(20, 20));
    QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
    QApplication::sendEvent(&host, &tab);
    QVERIFY(!chip.isOffering());
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ m_fixtures[0], m_fixtures[1], m_fixtures[2] }));

    // Another pick meanwhile: the offer goes, nothing changes.
    m_doc->setProgrammerSelection(two);
    chip.offer(SelectionShape::hint(m_doc, two));
    m_doc->setProgrammerSelection({ m_fixtures[6] });
    QVERIFY(!chip.isOffering());
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ m_fixtures[6] });

    // A click on it takes it.
    m_doc->setProgrammerSelection(two);
    chip.offer(SelectionShape::hint(m_doc, two));
    QTest::mouseClick(&chip, Qt::LeftButton, Qt::NoModifier, QPoint(4, 4));
    QVERIFY(!chip.isOffering());
    QCOMPARE(m_doc->programmerSelection().size(), 3);
}

void SelectionSync_Test::plotBandOutlinesMiss()
{
    addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1], m_fixtures[2],
                                    m_fixtures[3], m_fixtures[4], m_fixtures[5] });
    PlotOnScreen s(m_doc);
    MonitorGraphicsView *plot = s.plot;
    Monitor &mon = s.monitor;

    // A lasso round the first three, its edge just short of the fourth.
    const QPoint a = s.at(m_fixtures[0]), d = s.at(m_fixtures[3]);
    const int body = plot->mapFromScene(plot->m_fixtures.value(m_fixtures[3])->mapRectToScene(
                                            plot->m_fixtures.value(m_fixtures[3])->iconRect())).boundingRect().width();
    QVERIFY(s.spacing() > 2 * body);
    s.lasso(QPoint(a.x() - s.spacing() / 2, a.y() - 60), QPoint(d.x() - body / 2 - 8, d.y() + 60));
    QCOMPARE(m_doc->programmerSelection().size(), 3);           // never changed by itself
    QVERIFY(mon.selectionHint() != nullptr && mon.selectionHint()->isOffering());
    QVERIFY(mon.selectionHint()->hint().nearBand);
    QVERIFY(plot->m_fixtures.value(m_fixtures[3])->isHinted());   // the miss, outlined
    QVERIFY(!plot->m_fixtures.value(m_fixtures[4])->isHinted());

    mon.selectionHint()->dismiss();
    QVERIFY(!plot->m_fixtures.value(m_fixtures[3])->isHinted());
    QCOMPARE(m_doc->programmerSelection().size(), 3);
}

/****************************************************************************
 * Picking on the plot, and how a pick is marked
 ****************************************************************************/

namespace
{

QStringList texts(const QList<PickNames::Plate> &plates)
{
    QStringList out;
    for (const PickNames::Plate &p : plates)
        out << p.text;
    return out;
}

/* How many pixels of @p img in @p box are within a few steps of @p c. */
int pixelsOf(const QImage &img, const QRect &box, const QColor &c)
{
    int n = 0;
    const QRect in = box.intersected(img.rect());
    for (int y = in.top(); y <= in.bottom(); ++y)
        for (int x = in.left(); x <= in.right(); ++x)
        {
            const QColor p = img.pixelColor(x, y);
            if (qAbs(p.red() - c.red()) < 16 && qAbs(p.green() - c.green()) < 16 && qAbs(p.blue() - c.blue()) < 16)
                ++n;
        }
    return n;
}

}

void SelectionSync_Test::aCtrlClickPicksAtOnce()
{
    PlotOnScreen s(m_doc);
    const QList<quint32> &f = m_fixtures;
    s.click(s.at(f[0]));
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ f[0] });
    // Each one with its own click: it was picked by the click after it.
    s.click(s.at(f[1]), Qt::ControlModifier);
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ f[0], f[1] }));
    s.click(s.at(f[2]), Qt::ControlModifier);
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ f[0], f[1], f[2] }));
    s.click(s.at(f[1]), Qt::ControlModifier);
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ f[0], f[2] }));

    // Lights picked in the rig view stay with a Ctrl-click, and one of them clicked goes.
    m_doc->programmer()->setProgrammerSelection({ f[4], f[5] }, ProgrammerController::PickedInRigView);
    s.click(s.at(f[7]), Qt::ControlModifier);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ f[4], f[5], f[7] }));
    s.click(s.at(f[4]), Qt::ControlModifier);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ f[5], f[7] }));

    // What the tree or a list selected isn't marked: the click is all there is.
    m_doc->programmer()->setProgrammerSelection({ f[4], f[5] }, ProgrammerController::PickedInTree);
    s.plot->scene()->clearSelection();
    s.click(s.at(f[7]), Qt::ControlModifier);
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ f[7] });

    // A plain click is just that light.
    s.click(s.at(f[6]));
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ f[6] });
}

void SelectionSync_Test::aLassoPicksEveryLightInIt()
{
    MonitorProperties *props = m_doc->monitorProperties();
    const QList<quint32> &f = m_fixtures;
    // The third and fourth on a locked layer, the fifth on a hidden one.
    const quint32 held = props->addLayer("Held"), hidden = props->addLayer("Hidden");
    props->setFixtureLayer(f[2], held);
    props->setFixtureLayer(f[3], held);
    props->setLayerLocked(held, true);
    props->setFixtureLayer(f[4], hidden);
    props->setLayerVisible(hidden, false);
    // The last two on a deck, with "Fixtures on the rig" off: a count stands for them.
    StagePlatform *deck = props->addPlatform();
    deck->setOriginX(6.5f); deck->setOriginY(1.5f);
    deck->setWidth(2.0f); deck->setDepth(1.0f);
    for (quint32 fid : { f[6], f[7] })
    {
        FixtureRigProps rp;
        rp.deckPlatformId = deck->id();
        props->setFixtureRigProps(fid, rp);
    }

    PlotOnScreen s(m_doc);
    s.plot->setMountedFixturesVisible(false);
    s.plot->refreshItemLayerState();
    const QString key = QStringLiteral("platform:%1").arg(deck->id());
    QVERIFY(s.plot->m_countBadges.contains(key));
    QVERIFY(!s.plot->m_fixtures.value(f[6])->isVisible());

    s.lassoRow(f[0], f[7]);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ f[0], f[1], f[2], f[3], f[5], f[6], f[7] }));
    // The layer's lock still holds where they hang: a drag would not take them.
    QVERIFY(!s.plot->m_fixtures.value(f[2])->isSelected());
    QVERIFY(s.plot->m_fixtures.value(f[0])->isSelected());

    // A second one takes its place; with Ctrl it adds.
    s.lassoRow(f[0], f[1]);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ f[0], f[1] }));
    s.lassoRow(f[2], f[3], Qt::ControlModifier);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ f[0], f[1], f[2], f[3] }));
    // One already in it stays in it.
    s.lassoRow(f[3], f[5], Qt::ControlModifier);
    QCOMPARE(sorted(m_doc->programmerSelection()), sorted({ f[0], f[1], f[2], f[3], f[5] }));
}

void SelectionSync_Test::aCountSaysHowManyArePicked()
{
    auto pick = [this](const QList<quint32> &ids) {
        m_doc->programmer()->setProgrammerSelection(ids, ProgrammerController::PickedOnPlot);
    };
    MonitorProperties *props = m_doc->monitorProperties();
    StagePlatform *deck = props->addPlatform();
    deck->setOriginX(4.5f); deck->setOriginY(1.5f);
    deck->setWidth(4.0f); deck->setDepth(1.0f);
    for (int i = 4; i < 8; ++i)
    {
        FixtureRigProps rp;
        rp.deckPlatformId = deck->id();
        props->setFixtureRigProps(m_fixtures[i], rp);
    }
    PlotOnScreen s(m_doc);
    s.plot->setMountedFixturesVisible(false);
    QGraphicsItemGroup *badge = s.plot->m_countBadges.value(QStringLiteral("platform:%1").arg(deck->id()));
    QVERIFY(badge != nullptr);
    auto *number = dynamic_cast<QGraphicsSimpleTextItem *>(badge->childItems().value(1));
    QVERIFY(number != nullptr);
    /* White pixels just outside the count: its ring. */
    auto ring = [&]() {
        const QImage img = s.plot->viewport()->grab().toImage();
        const QPoint c = s.plot->mapFromScene(badge->scenePos());
        const auto *disc = dynamic_cast<const QGraphicsEllipseItem *>(badge->childItems().value(0));
        const int r = qRound(disc->rect().width() / 2.0) + 4;
        int n = 0;
        for (int x : { c.x() - r, c.x() + r })
            n += pixelsOf(img, QRect(x - 1, c.y() - 1, 3, 3), PickMark::line());
        return n;
    };
    QCOMPARE(number->text(), QString("4"));
    QCOMPARE(ring(), 0);

    pick({ m_fixtures[4], m_fixtures[5], m_fixtures[6] });
    QCOMPARE(number->text(), QString("3/4"));
    QVERIFY(ring() >= 6);
    pick({ m_fixtures[4], m_fixtures[5], m_fixtures[6], m_fixtures[7] });
    QCOMPARE(number->text(), QString("4"));
    QVERIFY(ring() >= 6);
    // A light that is not behind it: nothing.
    pick({ m_fixtures[0] });
    QCOMPARE(number->text(), QString("4"));
    QCOMPARE(ring(), 0);

    // Design only.
    pick({ m_fixtures[4] });
    QCOMPARE(number->text(), QString("1/4"));
    m_doc->setMode(Doc::Operate);
    QCOMPARE(number->text(), QString("4"));
    QCOMPARE(ring(), 0);
    m_doc->setMode(Doc::Design);
    QCOMPARE(number->text(), QString("1/4"));
}

void SelectionSync_Test::thePlotMarksAPickInDesignOnly()
{
    PlotOnScreen s(m_doc);
    auto coloured = [&](const QColor &c) {
        const QImage img = s.plot->viewport()->grab().toImage();
        const QPoint p = s.at(m_fixtures[2]);
        const QRect box = s.plot->mapFromScene(s.plot->m_fixtures.value(m_fixtures[2])->sceneBoundingRect())
                              .boundingRect();
        return pixelsOf(img, box.united(QRect(p, QSize(1, 1))), c);
    };
    const QColor orange(255, 140, 0);
    const int white = coloured(PickMark::line());
    QCOMPARE(coloured(orange), 0);

    // Picked in the rig view: the plot's own mark.
    m_doc->programmer()->setProgrammerSelection({ m_fixtures[2] }, ProgrammerController::PickedInRigView);
    QVERIFY2(coloured(PickMark::line()) > white + 40, qPrintable(QString::number(coloured(PickMark::line()))));
    QCOMPARE(coloured(orange), 0);

    m_doc->setMode(Doc::Operate);
    QVERIFY(coloured(orange) > 40);
    m_doc->setMode(Doc::Design);
    m_doc->clearProgrammerSelection();
    QCOMPARE(coloured(PickMark::line()), white);
}

/* The owner, 2026-12-30, of a layer gone to by typing: "I didn't select anything
   in the rig view?" and "prob no outline .. just when selecting in the rig". */
void SelectionSync_Test::onlyAPickInAViewIsMarked()
{
    addGroup(m_doc, "Front Wash", { m_fixtures[0], m_fixtures[1], m_fixtures[2] });
    const QList<quint32> wash{ m_fixtures[0], m_fixtures[1], m_fixtures[2] };
    ProgrammerController *pc = m_doc->programmer();
    PlotOnScreen s(m_doc);
    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    auto marked = [&]() {
        QList<quint32> on;
        for (quint32 fid : std::as_const(m_fixtures))
            if (s.plot->m_fixtures.value(fid)->isHighlighted())
                on << fid;
        return on == sorted(rig.highlighted()) ? on : QList<quint32>{ Fixture::invalidId() };
    };

    // A layer in the tree, a list, a board: selected, and nothing drawn on the rig.
    pc->setProgrammerSelection(wash, ProgrammerController::PickedInTree);
    QCOMPARE(m_doc->programmerSelection(), wash);
    QCOMPARE(marked(), QList<quint32>());
    m_doc->setProgrammerSelection({ m_fixtures[5] });
    QCOMPARE(marked(), QList<quint32>());
    QVERIFY(StructureStudioView(m_doc, StructureStudioView::StageKind, 0).highlighted().isEmpty());

    // The same lights picked on the plot: marked in both; by the tree again: not.
    pc->setProgrammerSelection(wash, ProgrammerController::PickedInTree);
    s.lassoRow(m_fixtures[0], m_fixtures[2]);
    QCOMPARE(marked(), wash);
    pc->setProgrammerSelection(wash, ProgrammerController::PickedInTree);
    QCOMPARE(marked(), QList<quint32>());
    emit rig.fixturesSelected({ m_fixtures[3] });
    QCOMPARE(marked(), QList<quint32>{ m_fixtures[3] });

    // The rest of a group, by the chip that offers it: picked there too.
    s.lassoRow(m_fixtures[0], m_fixtures[1]);
    QVERIFY(s.monitor.selectionHint() != nullptr && s.monitor.selectionHint()->isOffering());
    QVERIFY(s.monitor.selectionHint()->accept());
    QCOMPARE(marked(), wash);

    // Operate: whoever steers the lights sees theirs, not the tree's.
    m_doc->setProgrammerSelection({ m_fixtures[5] });
    QCOMPARE(marked(), QList<quint32>());
    m_doc->setMode(Doc::Operate);
    QCOMPARE(marked(), QList<quint32>{ m_fixtures[5] });
    pc->setProgrammerSelection(wash, ProgrammerController::PickedInTree);
    QCOMPARE(marked(), QList<quint32>());
    m_doc->setProgrammerSelection({ m_fixtures[5] });
    m_doc->setMode(Doc::Design);
    QCOMPARE(marked(), QList<quint32>());

    // The light being focused, or one Show Status shows, stays marked.
    s.monitor.highlightFixtures({ m_fixtures[6] });
    rig.setHighlight({ m_fixtures[6] });
    m_doc->setMode(Doc::Operate);
    QCOMPARE(marked(), QList<quint32>{ m_fixtures[6] });
    m_doc->setMode(Doc::Design);
    QCOMPARE(marked(), QList<quint32>{ m_fixtures[6] });
}

void SelectionSync_Test::escLetsGoOfEveryPick()
{
    PlotOnScreen s(m_doc);
    s.plot->setFocus();
    s.click(s.at(m_fixtures[0]));
    QTest::keyClick(s.plot, Qt::Key_Escape);
    QVERIFY(m_doc->programmerSelection().isEmpty());
    QVERIFY(s.plot->selectedFixtureItems().isEmpty());
    // Picked in the rig view: marked here, so let go here too.
    ProgrammerController *pc = m_doc->programmer();
    pc->setProgrammerSelection({ m_fixtures[3] }, ProgrammerController::PickedInRigView);
    QTest::keyClick(s.plot, Qt::Key_Escape);
    QVERIFY(m_doc->programmerSelection().isEmpty());
    // The tree's isn't, and stays.
    pc->setProgrammerSelection({ m_fixtures[3] }, ProgrammerController::PickedInTree);
    QTest::keyClick(s.plot, Qt::Key_Escape);
    QCOMPARE(m_doc->programmerSelection(), QList<quint32>{ m_fixtures[3] });
}

void SelectionSync_Test::whereAPickWasMade()
{
    ProgrammerController *pc = m_doc->programmer();
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedElsewhere));
    PlotOnScreen s(m_doc);
    s.click(s.at(m_fixtures[0]));
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedOnPlot));
    // What follows the pick sets the same lights: still the plot's.
    m_doc->setProgrammerSelection({ m_fixtures[0] });
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedOnPlot));

    StructureStudioView rig(m_doc, StructureStudioView::StageKind, 0);
    QSignalSpy spy(m_doc, &Doc::programmerSelectionChanged);
    emit rig.fixturesSelected({ m_fixtures[0] });               // the same light, picked there
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedInRigView));
    QCOMPARE(spy.count(), 1);

    m_doc->setProgrammerSelection({ m_fixtures[1] });           // a board, a menu
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedElsewhere));
    s.click(s.at(m_fixtures[2]));
    pc->addToProgrammerSelection({ m_fixtures[3] });
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedElsewhere));
    s.click(s.at(m_fixtures[2]));
    m_doc->clearProgrammerSelection();
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedElsewhere));
}

void SelectionSync_Test::aPickInWords()
{
    const QList<quint32> &f = m_fixtures;
    auto words = [this](const QList<quint32> &ids) { return SelectionShape::resolve(m_doc, ids).words(m_doc); };
    QCOMPARE(words({}), QString());
    QCOMPARE(words({ f[2] }), QString("Dim 3"));
    QCOMPARE(words({ f[2], f[3] }), QString("2 lights"));

    FixtureGroup *usts = addGroup(m_doc, "USTs", { f[0], f[1], f[2] });
    addGroup(m_doc, "Towers", { f[3], f[4] });
    addGroup(m_doc, "Booms", { f[5], f[6] });
    QCOMPARE(words({ f[0], f[1], f[2] }), QString("USTs"));
    QCOMPARE(words({ f[0], f[1], f[2], f[7] }), QString("USTs + 1 light"));
    QCOMPARE(words({ f[0], f[1], f[2], f[3], f[5] }), QString("USTs + 2 lights"));
    QCOMPARE(words({ f[0], f[1], f[2], f[3], f[4] }).split(" + ").size(), 2);
    // Three groups say less than how many lights they are.
    QCOMPARE(words({ f[0], f[1], f[2], f[3], f[4], f[5], f[6] }), QString("7 lights"));

    // Beside the lights: a group once, with how many, and per part when apart.
    PickNames names;
    const QRectF here(100, 100, 20, 20);
    names.set(m_doc, { f[0], f[1], f[2] });
    QCOMPARE(texts(names.plates({ { f[0], here }, { f[1], here.translated(60, 0) }, { f[2], here.translated(120, 0) } })),
             QStringList{ QString::fromUtf8("USTs · 3") });
    QStringList apart = texts(names.plates({ { f[0], here }, { f[1], here.translated(60, 0) },
                                             { f[2], here.translated(900, 0) } }));
    apart.sort();
    QCOMPARE(apart, QStringList({ QString::fromUtf8("USTs · 1 of 3"), QString::fromUtf8("USTs · 2 of 3") }));
    QVERIFY(!names.namesAlone(f[0]));
    QVERIFY(names.plates({}).isEmpty());
    // A few loose lights, each its own.
    names.set(m_doc, { f[0], f[3] });
    QCOMPARE(texts(names.plates({ { f[0], here }, { f[3], here.translated(60, 0) } })),
             QStringList({ "Dim 1", "Dim 4" }));
    QVERIFY(names.namesAlone(f[3]));
    // Mixed: one name for all of it.
    names.set(m_doc, { f[0], f[1], f[2], f[7] });
    QCOMPARE(texts(names.plates({ { f[0], here }, { f[7], here.translated(900, 0) } })),
             QStringList{ "USTs + 1 light" });

    // Renamed while picked: the plot says the new name.
    PlotOnScreen s(m_doc);
    m_doc->programmer()->setProgrammerSelection({ f[0], f[1], f[2] }, ProgrammerController::PickedOnPlot);
    s.plot->viewport()->grab();
    usts->setName("Upstage");
    s.plot->viewport()->grab();
    QCOMPARE(s.plot->m_pickNames.m_group, QString("Upstage"));
}

void SelectionSync_Test::theMenuOnAPickedLightIsForAllOfThem()
{
    MonitorProperties *props = m_doc->monitorProperties();
    const quint32 held = props->addLayer("Held");
    props->setFixtureLayer(m_fixtures[1], held);
    props->setLayerLocked(held, true);
    PlotOnScreen s(m_doc);
    s.lassoRow(m_fixtures[0], m_fixtures[2]);
    QCOMPARE(m_doc->programmerSelection().size(), 3);

    auto says = [&](quint32 fid) {
        QMenu menu;
        s.plot->buildItemMenu(&menu, QStringLiteral("fixture"), fid, MonitorGraphicsView::MenuPlace());
        return menuTree(&menu).join('\n');
    };
    QVERIFY2(says(m_fixtures[0]).contains("3 "), qPrintable(says(m_fixtures[0])));
    QVERIFY2(!says(m_fixtures[6]).contains("3 "), qPrintable(says(m_fixtures[6])));
    // Not for lights only the tree has selected: nothing on the plot says so.
    const QList<quint32> lights = m_doc->programmerSelection();
    s.plot->scene()->clearSelection();
    m_doc->programmer()->setProgrammerSelection(lights, ProgrammerController::PickedInTree);
    QVERIFY2(!says(m_fixtures[0]).contains("3 "), qPrintable(says(m_fixtures[0])));
}

QTEST_MAIN(SelectionSync_Test)
