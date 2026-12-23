/*
  Q Light Controller Plus - Test Unit
  plotorder_test.cpp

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
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QDropEvent>
#include <QDragEnterEvent>
#include <QPushButton>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "monitor/monitor.h"
#include "monitor/monitorgraphicsview.h"
#include "monitor/monitorlayerspanel.h"
#undef private
#undef protected

#include "monitor/monitorfixtureitem.h"
#include "monitor/platformitem.h"
#include "monitor/trussitem.h"
#include "monitorproperties.h"
#include "stageplatform.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "truss.h"
#include "hanger.h"
#include "doc.h"

#include "plotorder_test.h"
#include "contextmenus.h"

void PlotOrder_Test::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("qlcplus-test"));
    QCoreApplication::setApplicationName(QStringLiteral("plotorder_test"));
}

void PlotOrder_Test::init()
{
    m_doc = new Doc(this);
    m_props = m_doc->monitorProperties();
    m_props->setGridUnits(MonitorProperties::Meters);
    m_props->setGridSize(QVector3D(12, 6, 8));
    m_props->setLayoutLocked(false);
    m_host = new QWidget;
    m_mon = new Monitor(m_host, m_doc);
    m_view = m_mon->m_graphicsView;
    m_view->setFixedSize(1000, 700);
    m_view->grab();                 // never shown: lays the plot out at this size
    m_view->setLayoutLocked(false);
    m_panel = new MonitorLayersPanel(m_doc, m_view);
    m_panel->resize(320, 500);
}

void PlotOrder_Test::cleanup()
{
    delete m_panel;
    delete m_mon;
    delete m_host;
    delete m_doc;
    m_panel = nullptr;
    m_mon = nullptr;
    m_host = nullptr;
    m_doc = nullptr;
}

Fixture *PlotOrder_Test::light(const QString &name, double x, double y, quint32 layer)
{
    Fixture *fx = new Fixture(m_doc);
    fx->setName(name);
    fx->setChannels(1);
    fx->setAddress(quint32(m_doc->fixtures().size()));
    m_doc->addFixture(fx);
    m_view->ensureFixtureOnPlot(fx->id());
    m_props->setFixtureLayer(fx->id(), layer);
    // By its middle.
    const QPointF off = m_view->freeCentreOffsetMm(fx->id());
    put(fx->id(), x * 1000.0 - off.x(), y * 1000.0 - off.y());
    return fx;
}

void PlotOrder_Test::put(quint32 fid, double xMm, double yMm)
{
    m_props->setFixturePosition(fid, 0, 0, QVector3D(float(xMm), float(yMm), 0));
    m_view->m_fixtures.value(fid)->setRealPosition(QPointF(xMm, yMm));
    m_view->updateFixture(fid);
}

quint32 PlotOrder_Test::deck(const QString &name, double x, double y, double w, double d, double h, quint32 layer)
{
    StagePlatform *p = m_props->addPlatform();
    p->setName(name);
    p->setOriginX(float(x));
    p->setOriginY(float(y));
    p->setWidth(float(w));
    p->setDepth(float(d));
    p->setHeight(float(h));
    p->setLayerId(layer);
    m_view->updatePlatforms();
    return p->id();
}

QTreeWidgetItem *PlotOrder_Test::row(const QString &name) const
{
    for (QTreeWidgetItemIterator it(m_panel->m_tree); *it != nullptr; ++it)
        if ((*it)->text(0).startsWith(name))
            return *it;
    return nullptr;
}

void PlotOrder_Test::settle()
{
    QCoreApplication::processEvents();
    m_panel->reload();
    m_view->applyDrawOrder();
}

void PlotOrder_Test::drag(const QString &name, const QString &beside, bool below)
{
    settle();
    LayersTreeWidget *tree = m_panel->m_tree;
    QTreeWidgetItem *from = row(name), *at = row(beside);
    QVERIFY2(from != nullptr && at != nullptr, qPrintable(name + " / " + beside));
    // What LayersTreeWidget::dropEvent() does.
    tree->rememberDropLine(at, !below, below);
    emit tree->itemsDropped({ from }, tree->betweenRows(at, !below, below));
    settle();
}

void PlotOrder_Test::mouseDrag(const QString &name, const QString &onto, int part)
{
    QTreeWidget *tree = m_panel->m_tree;
    QTreeWidgetItem *from = row(name), *at = row(onto);
    QVERIFY2(from != nullptr && at != nullptr, qPrintable(name + " / " + onto));
    QWindow *win = m_panel->windowHandle();
    QVERIFY(win != nullptr);
    auto inWindow = [&](const QPoint &p) { return tree->viewport()->mapTo(m_panel, p); };
    const QRect a = tree->visualItemRect(from), b = tree->visualItemRect(at);
    QVERIFY(!a.isEmpty() && !b.isEmpty());
    // Two presses on one spot would be a double-click.
    static int nth = 0;
    const QPoint start = inWindow(QPoint(a.left() + 90 + (++nth % 4) * 15, a.center().y()));
    const int y = part == 0 ? b.top() + 1 : part == 1 ? b.center().y() : b.bottom() - 1;
    const QPoint end = inWindow(QPoint(b.left() + 30, y));
    /* The offscreen platform has no drags (QOffscreenDrag drops nothing): there
       the list gets the events a drag sends it, on the row the mouse picked.
       With a real screen (QLC_TEST_REAL_SCREEN=1) it is the drag itself. */
    if (QGuiApplication::platformName() == QLatin1String("offscreen"))
    {
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, start);
        QCOMPARE(tree->selectedItems(), QList<QTreeWidgetItem *>() << from);
        emit m_panel->m_tree->dragStarted();
        tree->setDragDropMode(QAbstractItemView::DragDrop);     // the events have no source
        QScopedPointer<QMimeData> mime(tree->model()->mimeData(tree->selectionModel()->selectedIndexes()));
        const QPointF p = tree->viewport()->mapFrom(m_panel, end);
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
        const QPointF moveAt = p;
#else
        const QPoint moveAt = p.toPoint();
#endif
        const Qt::DropActions can = Qt::CopyAction | Qt::MoveAction;
        QDragEnterEvent enter(moveAt, can, mime.data(), Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(tree->viewport(), &enter);
        QDragMoveEvent over(moveAt, can, mime.data(), Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(tree->viewport(), &over);
        QDropEvent drop(p, can, mime.data(), Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(tree->viewport(), &drop);
        tree->setDragDropMode(QAbstractItemView::InternalMove);
        emit m_panel->m_tree->dragFinished();
        settle();
        return;
    }
    // The drag runs its own loop once it starts: the rest is waiting for it.
    int step = 0;
    QTimer drive;
    connect(&drive, &QTimer::timeout, this, [&]() {
        if (step < 3)
            QTest::mouseMove(win, step == 1 ? end + QPoint(3, 0) : end);
        else
            QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, end);
        if (++step > 3)
            drive.stop();
    });
    QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, start);
    drive.start(30);
    QTest::mouseMove(win, start + QPoint(4, 6));
    QTest::mouseMove(win, start + QPoint(12, 14));
    QTRY_VERIFY(step > 3);
    QTRY_VERIFY(!m_panel->m_suppressReload);
    settle();
}

QStringList PlotOrder_Test::rowsIn(const QString &group) const
{
    QStringList out;
    QTreeWidgetItem *g = row(group);
    for (int i = 0; g != nullptr && i < g->childCount(); i++)
        out << g->child(i)->text(0).section(QStringLiteral("  "), 0, 0);
    return out;
}

double PlotOrder_Test::z(const QString &name) const
{
    for (const Fixture *fx : m_doc->fixtures())
        if (fx->name() == name)
            return m_view->m_fixtures.value(fx->id())->zValue();
    for (const StagePlatform *p : m_props->platforms())
        if (p->name() == name)
            return m_view->m_platformItems.value(p->id())->zValue();
    for (const Truss *t : m_props->trusses())
        if (t->name() == name)
            return m_view->m_trussItems.value(t->id())->zValue();
    return -1e9;
}

QString PlotOrder_Test::onTopAt(double x, double y) const
{
    QGraphicsItem *it = m_view->topPickableAt(m_view->realPositionToPixels(x * 1000.0, y * 1000.0));
    if (auto *f = dynamic_cast<MonitorFixtureItem *>(it))
        return m_doc->fixture(f->fixtureID())->name();
    if (auto *p = dynamic_cast<PlatformItem *>(it))
        return p->platform()->name();
    if (auto *t = dynamic_cast<TrussItem *>(it))
        return t->truss()->name();
    return QString();
}

void PlotOrder_Test::byKindUntilOrdered()
{
    QVERIFY(m_props->listOrderDraws());
    deck("Low", 2, 2, 4, 4, 0.2, 0);
    light("L1", 4, 4, 0);
    deck("High", 3, 3, 2, 2, 0.6, 0);
    settle();
    QVERIFY(z("L1") > z("High"));
    QVERIFY(z("High") > z("Low"));
    QCOMPARE(onTopAt(4, 4), QString("L1"));
    QCOMPARE(onTopAt(3.1, 3.1), QString("High"));
    // The list reads the same way down.
    QTreeWidgetItem *layer = row("Default");
    QVERIFY(layer != nullptr);
    QVERIFY(layer->indexOfChild(row("L1")) < layer->indexOfChild(row("High")));
    QVERIFY(layer->indexOfChild(row("High")) < layer->indexOfChild(row("Low")));
    QVERIFY(!m_panel->m_orderBtn->isVisibleTo(m_panel));
}

void PlotOrder_Test::theTopLayerIsOnTop()
{
    const quint32 decks = m_props->addLayer("Decks");
    const quint32 lights = m_props->addLayer("Lights");
    deck("Stage", 2, 2, 4, 4, 0.2, decks);
    light("L1", 4, 4, lights);
    settle();
    QCOMPARE(m_panel->m_tree->topLevelItem(0)->text(0), QString("Lights"));
    QCOMPARE(onTopAt(4, 4), QString("L1"));

    drag("Decks", "Lights", false);
    QCOMPARE(m_panel->m_tree->topLevelItem(0)->text(0), QString("Decks"));
    QVERIFY(z("Stage") > z("L1"));
    QCOMPARE(onTopAt(4, 4), QString("Stage"));

    m_view->undoLastMove();
    settle();
    QCOMPARE(m_panel->m_tree->topLevelItem(0)->text(0), QString("Lights"));
    QCOMPARE(onTopAt(4, 4), QString("L1"));

    // The arrow buttons do the same.
    m_panel->selectLayerNode(decks);
    QMetaObject::invokeMethod(m_panel, "slotMoveUp");
    settle();
    QCOMPARE(onTopAt(4, 4), QString("Stage"));

    // Picked in the list, the light comes out to be taken hold of.
    m_view->selectMapItems({ qMakePair(QStringLiteral("fixture"), m_doc->fixtures().first()->id()) });
    settle();
    QCOMPARE(onTopAt(4, 4), QString("L1"));
    m_view->scene()->clearSelection();
    settle();
    QCOMPARE(onTopAt(4, 4), QString("Stage"));
}

void PlotOrder_Test::rowsInAGroupCount()
{
    const quint32 layer = m_props->addLayer("Fountains");
    const quint32 gid = m_props->nextGroupId();
    m_props->createGroup(gid, "F2", layer, 0);
    const quint32 base = deck("Base", 2, 2, 3, 3, 0.2, layer);
    const quint32 wall = deck("Wall", 2, 2, 3, 3, 0.2, layer);
    Fixture *led = light("LED", 3, 3, layer);
    m_props->platform(base)->setGroupId(gid);
    m_props->platform(wall)->setGroupId(gid);
    m_props->setFixtureGroup(led->id(), gid);
    m_props->setLayerLocked(layer, true);
    settle();
    QTreeWidgetItem *group = row("F2");
    QVERIFY(group != nullptr);
    QCOMPARE(group->childCount(), 3);
    QVERIFY(group->child(0)->text(0).startsWith("LED"));

    drag("Base", "LED", false);                     // locked: nothing moves on stage
    QVERIFY(z("Base") > z("LED"));
    QVERIFY(z("LED") > z("Wall"));
    QCOMPARE(row("F2")->indexOfChild(row("Base")), 0);
    QCOMPARE(m_props->platform(base)->groupId(), gid);

    drag("Wall", "LED", false);
    QCOMPARE(row("F2")->indexOfChild(row("Wall")), 1);
    QVERIFY(z("Base") > z("Wall"));
    QVERIFY(z("Wall") > z("LED"));
    m_view->undoLastMove();
    settle();
    QVERIFY(z("LED") > z("Wall"));
    m_view->undoLastMove();
    settle();
    QVERIFY(z("LED") > z("Base"));
}

void PlotOrder_Test::mouseDragsInAGroup_data()
{
    QTest::addColumn<bool>("framed");
    QTest::addColumn<bool>("assembly");
    QTest::addColumn<bool>("open");
    for (int i = 0; i < 6; ++i)
    {
        const bool framed = i / 2 == 1, assembly = i / 2 == 2, open = i % 2 == 1;
        QTest::newRow(qPrintable(QString("%1, F1-Leds %2").arg(framed ? "frame" : assembly ? "fountain" : "plain",
                                                              open ? "open" : "closed")))
            << framed << assembly << open;
    }
}

/* "I can't move flame above .. goes into the group even when the line is
   between the group and tw1. I can't move TW1 down .. never moves" */
void PlotOrder_Test::mouseDragsInAGroup()
{
    QFETCH(bool, framed);
    QFETCH(bool, assembly);
    QFETCH(bool, open);
    const quint32 layer = m_props->addLayer("Fountains");
    const quint32 f1 = m_props->nextGroupId();
    m_props->createGroup(f1, "F1", layer, 0);
    const quint32 gid = m_props->nextGroupId();
    m_props->createGroup(gid, "SR Fountain", layer, f1);
    m_props->setGroupAssembly(gid, assembly);
    QHash<QString, Fixture *> fx;
    FixtureGroup *leds = new FixtureGroup(m_doc);
    leds->setName("Leds");
    m_doc->addFixtureGroup(leds);
    int n = 0;
    for (const QString &name : { QString("L1"), QString("L2"), QString("TW1"), QString("Flame"), QString("TW2") })
    {
        fx[name] = light(name, 2 + n++, 3, layer);
        m_props->setFixtureGroup(fx[name]->id(), gid);
        if (name.startsWith("L"))
            leds->assignFixture(fx[name]->id());
    }
    const quint32 base = deck("Base", 2, 2, 6, 3, 0.2, layer);
    m_props->platform(base)->setGroupId(gid);
    m_props->setGroupHasFrame(gid, framed);
    m_props->setLayerLocked(layer, true);       // as his was
    m_panel->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_panel));
    settle();
    row("SR Fountain")->setExpanded(true);
    row("Leds")->setExpanded(open);
    settle();
    QCOMPARE(row("Leds")->isExpanded(), open);
    const QStringList had = rowsIn("SR Fountain");
    QCOMPARE(had.size(), 5);
    QCOMPARE(had.last(), QString("Base"));

    auto expect = [&](const QStringList &rows) {
        QCOMPARE(rowsIn("SR Fountain"), rows);
        QCOMPARE(leds->fixtureList().size(), 2);
        for (Fixture *f : std::as_const(fx))
            QCOMPARE(m_props->fixtureGroup(f->id()), gid);
        QCOMPARE(row("Leds")->isExpanded(), open);
    };
    // Every order of the three lights, whatever it was.
    mouseDrag("TW1", "TW2", 2);
    QCOMPARE(rowsIn("SR Fountain").indexOf("TW1"), rowsIn("SR Fountain").indexOf("TW2") + 1);
    mouseDrag("Flame", "Leds", 0);                              // above the group
    QCOMPARE(rowsIn("SR Fountain").indexOf("Flame"), rowsIn("SR Fountain").indexOf("Leds") - 1);
    mouseDrag("Leds", "Flame", 0);                              // the group itself, up
    expect({ "Leds", "Flame", "TW2", "TW1", "Base" });
    mouseDrag("TW1", "Flame", 0);                               // between the group and the flame
    expect({ "Leds", "TW1", "Flame", "TW2", "Base" });
    mouseDrag("TW1", "Flame", 2);                               // TW1 down
    expect({ "Leds", "Flame", "TW1", "TW2", "Base" });
    mouseDrag("Flame", "TW2", 2);
    expect({ "Leds", "TW1", "TW2", "Flame", "Base" });
    if (!open)
    {
        mouseDrag("Flame", "Leds", 2);                          // the line below the closed group
        expect({ "Leds", "Flame", "TW1", "TW2", "Base" });
        m_view->undoLastMove();                                 // one step
        settle();
        expect({ "Leds", "TW1", "TW2", "Flame", "Base" });
    }
    mouseDrag("Flame", "TW1", 0);                               // his: the line above TW1
    expect({ "Leds", "Flame", "TW1", "TW2", "Base" });
    // On the group's own row, no line: into it.
    mouseDrag("Flame", "Leds", 1);
    QTRY_COMPARE(leds->fixtureList().size(), 3);
    QVERIFY(leds->fixtureList().contains(fx["Flame"]->id()));
    settle();
    QCOMPARE(rowsIn("SR Fountain"), QStringList({ "Leds", "TW1", "TW2", "Base" }));
    // And out again, to a line.
    row("Leds")->setExpanded(true);
    settle();
    mouseDrag("Flame", "TW1", 2);
    QCOMPARE(leds->fixtureList().size(), 2);
    QCOMPARE(rowsIn("SR Fountain"), QStringList({ "Leds", "TW1", "Flame", "TW2", "Base" }));
    // A closed folder stays closed when it is what was dragged.
    row("SR Fountain")->setExpanded(false);
    settle();
    mouseDrag("SR Fountain", "F1", 0);
    QCOMPARE(m_props->group(gid).parentGroupId, quint32(0));
    QVERIFY(!row("SR Fountain")->isExpanded());
}

/* "moving a fixture into a group can't be undone with cmd z": every change
   to either kind of group is one ⌘Z, with the keys in the list or the plot. */
void PlotOrder_Test::oneUndoPerGroupChange()
{
    const quint32 a = m_props->nextGroupId();
    m_props->createGroup(a, "Side A", 0, 0);
    const quint32 b = m_props->nextGroupId();
    m_props->createGroup(b, "Side B", 0, 0);
    FixtureGroup *leds = new FixtureGroup(m_doc), *tops = new FixtureGroup(m_doc);
    leds->setName("Leds");
    tops->setName("Tops");
    m_doc->addFixtureGroup(leds);
    m_doc->addFixtureGroup(tops);
    Fixture *l1 = light("L1", 2, 3, 0), *l2 = light("L2", 3, 3, 0), *l3 = light("L3", 4, 3, 0),
            *flame = light("Flame", 5, 3, 0), *t1 = light("T1", 7, 3, 0);
    for (Fixture *f : { l1, l2, l3, flame })
        m_props->setFixtureGroup(f->id(), a);
    m_props->setFixtureGroup(t1->id(), b);
    for (Fixture *f : { l1, l2, l3 })
        leds->assignFixture(f->id());
    tops->assignFixture(t1->id());
    m_panel->show();
    m_panel->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_panel));
    settle();
    m_view->clearUndoHistory();

    auto state = [&]() {
        settle();
        QStringList out;
        for (Fixture *f : { l1, l2, l3, flame, t1 })
            out << QString("%1 %2 %3 %4").arg(f->name()).arg(m_props->fixtureGroup(f->id()))
                       .arg(leds->fixtureList().contains(f->id())).arg(tops->fixtureList().contains(f->id()));
        out << QString::number(m_props->group(a).parentGroupId) << QString::number(m_props->group(b).parentGroupId);
        for (QTreeWidgetItemIterator it(m_panel->m_tree); *it != nullptr; ++it)
            out << (*it)->text(0);
        return out;
    };
    auto drop = [&](const QString &what, const QString &where, const std::function<bool()> &done) {
        const QStringList was = state();
        QTreeWidgetItem *from = row(what), *on = row(where);
        QVERIFY(from != nullptr && on != nullptr);
        m_panel->m_tree->setFocus();
        emit m_panel->m_tree->dragStarted();
        emit m_panel->m_tree->itemsDropped({ from }, on);
        emit m_panel->m_tree->dragFinished();
        settle();
        QVERIFY(done());
        QTest::keySequence(m_panel->m_tree, QKeySequence::Undo);
        QCOMPARE(state(), was);
        QVERIFY(!m_view->canUndo());
    };
    // Into a fixture group, from one to another, and out of one into a Stage Group.
    drop("Flame", "Leds", [&]() { return leds->fixtureList().contains(flame->id()); });
    drop("L1", "Tops", [&]() { return tops->fixtureList().contains(l1->id()); });
    drop("L1", "Side B", [&]() {
        return !leds->fixtureList().contains(l1->id()) && m_props->fixtureGroup(l1->id()) == b; });
    // Out of a Stage Group, between two, a whole fixture group, and one into another.
    drop("Flame", "Default", [&]() { return m_props->fixtureGroup(flame->id()) == 0; });
    drop("Flame", "Side B", [&]() { return m_props->fixtureGroup(flame->id()) == b; });
    drop("Leds", "Side B", [&]() {
        return m_props->fixtureGroup(l3->id()) == b && leds->fixtureList().size() == 3; });
    drop("Side B", "Side A", [&]() { return m_props->group(b).parentGroupId == a; });

    // From a menu, with the keys on the plot; and done again.
    const QStringList was = state();
    QVERIFY(ContextMenus::removeFromFixtureGroup(m_doc, leds, { l1->id(), l2->id() }, nullptr));
    const QStringList without = state();
    QCOMPARE(leds->fixtureList(), QList<quint32>({ l3->id() }));
    m_mon->activateWindow();
    m_view->undoLastMove();
    QCOMPARE(state(), was);
    m_panel->activateWindow();
    QTest::keySequence(m_panel->m_tree, QKeySequence::Redo);
    QCOMPARE(state(), without);
    QTest::keySequence(m_panel->m_tree, QKeySequence::Undo);
    QCOMPARE(state(), was);
}

void PlotOrder_Test::aLineBetweenRowsNeverMounts()
{
    Truss *t = m_props->addTruss();
    t->setName("T-1");
    t->setOrigin(QVector3D(1, 1, 3));
    t->setLength(4);
    m_view->updateTrusses();
    Fixture *a = light("Loose", 8, 5, 0);
    drag("Loose", "T-1", true);
    QCOMPARE(m_props->fixtureRigProps(a->id()).trussId, Truss::invalidId());
    QVERIFY(row("Default")->indexOfChild(row("Loose")) > row("Default")->indexOfChild(row("T-1")));
}

void PlotOrder_Test::everyKindKeepsItsOwnHeight()
{
    m_props->setListOrderDraws(false);          // as each item is made
    deck("Deck", 1, 1, 2, 2, 0.3, 0);
    light("L1", 9, 5, 0);
    Truss *t = m_props->addTruss();
    t->setLength(4);
    m_props->addPipe();
    m_props->addStand();
    m_props->addScenery();
    m_props->addTower();
    m_props->addStageTarget();
    m_props->addNumberLine(1);
    m_props->addHanger(Hanger::OnTruss, t->id());
    for (MonitorGraphicsView::ViewPOV pov : { MonitorGraphicsView::PovTop, MonitorGraphicsView::PovFront })
    {
        m_view->setViewPOV(pov);
        m_view->refreshAllItems();
        settle();
        QSet<QString> kinds;
        for (const auto &thing : m_view->plotThings())
        {
            QVERIFY2(qAbs(thing.items.last()->zValue() - thing.z) < 1e-9,
                     qPrintable(QString("%1: %2, not %3").arg(thing.kind).arg(thing.items.last()->zValue()).arg(thing.z)));
            kinds << thing.kind;
        }
        if (pov == MonitorGraphicsView::PovTop)
            QCOMPARE(kinds, QSet<QString>({ "platform", "fixture", "truss", "pipe", "stand", "scenery", "tower",
                                            "target", "image", "hanger" }));
    }
}

void PlotOrder_Test::onlyWhatIsCoveredGoesUnder()
{
    const quint32 lights = m_props->addLayer("Lights");
    const quint32 decks = m_props->addLayer("Decks");         // a new layer: on top
    deck("Stage", 2, 2, 3, 3, 0.2, decks);
    light("Under", 3.5, 3.5, lights);
    light("Clear", 9, 6, lights);
    settle();
    QCOMPARE(z("Stage"), -1.0);                      // still under the grid and the aim lines
    QVERIFY(z("Under") < z("Stage"));
    QCOMPARE(z("Clear"), 2.0);

    // Dragged clear of the deck it comes back out.
    const quint32 id = m_doc->fixtures().first()->id();
    put(id, 9000, 3000);
    settle();
    QCOMPARE(z("Under"), 2.0);
}

void PlotOrder_Test::frontAndSideKeepTheirOwn()
{
    const quint32 lights = m_props->addLayer("Lights");
    const quint32 decks = m_props->addLayer("Decks");
    deck("Stage", 2, 2, 3, 3, 0.2, decks);
    light("L1", 3.5, 3.5, lights);
    settle();
    QVERIFY(z("L1") < z("Stage"));
    m_view->setViewPOV(MonitorGraphicsView::PovFront);
    settle();
    QVERIFY(z("L1") > z("Stage"));
    m_view->setViewPOV(MonitorGraphicsView::PovTop);
    settle();
    QVERIFY(z("L1") < z("Stage"));
}

static QByteArray saved(const MonitorProperties *props, const Doc *doc)
{
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.writeStartDocument();
    props->saveXML(&w, doc, false);
    w.writeEndDocument();
    return out;
}

static bool load(MonitorProperties *props, const Doc *doc, const QByteArray &xml)
{
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    return props->loadXML(r, doc);
}

void PlotOrder_Test::anOlderShowLooksTheSameUntilOrdered()
{
    // Its layers from the floor up, as his show has them.
    m_props->setListOrderDraws(false);
    const quint32 house = m_props->addLayer("House");
    const quint32 lights = m_props->addLayer("Lights");
    const quint32 people = m_props->addLayer("People");
    m_props->setLayersOrder({ house, lights, people, 0 });
    deck("Stage", 2, 2, 4, 4, 0.2, house);
    light("L1", 4, 4, lights);
    settle();
    QVERIFY(z("L1") > z("Stage"));
    QVERIFY(m_panel->m_orderBtn->isVisibleTo(m_panel));
    QVERIFY(!saved(m_props, m_doc).contains("DrawOrder"));
    QCOMPARE(m_panel->m_tree->topLevelItem(0)->text(0), QString("House"));

    m_panel->m_orderBtn->click();
    settle();
    QVERIFY(m_props->listOrderDraws());
    QVERIFY(!m_panel->m_orderBtn->isVisibleTo(m_panel));
    QVERIFY(z("Stage") > z("L1"));                       // House was left on top
    QCOMPARE(m_panel->m_tree->topLevelItem(0)->text(0), QString("House"));

    m_view->undoLastMove();
    settle();
    QVERIFY(!m_props->listOrderDraws());
    QVERIFY(z("L1") > z("Stage"));
    QVERIFY(m_panel->m_orderBtn->isVisibleTo(m_panel));

    // A drag starts it too, and lands where it was dropped.
    drag("House", "People", false);
    QVERIFY(m_props->listOrderDraws());
    QVERIFY(m_panel->rowOfLayer(house) + 1 == m_panel->rowOfLayer(people));
    QCOMPARE(m_panel->rowOfLayer(lights), 0);
    QCOMPARE(onTopAt(4, 4), QString("L1"));
}

void PlotOrder_Test::theOrderIsSaved()
{
    deck("Stage", 2, 2, 4, 4, 0.2, 0);
    light("L1", 4, 4, 0);
    drag("Stage", "L1", false);
    QVERIFY(z("Stage") > z("L1"));
    const QStringList order = m_props->drawOrder();
    QVERIFY(!order.isEmpty());
    const QByteArray xml = saved(m_props, m_doc);
    QVERIFY(xml.contains("<DrawOrder>"));
    QVERIFY(load(m_props, m_doc, xml));
    QCOMPARE(m_props->drawOrder(), order);
    QVERIFY(m_props->listOrderDraws());

    // Without it, a show from before.
    QByteArray old = xml;
    const int from = int(old.indexOf("<DrawOrder>"));
    old.remove(from, int(old.indexOf("</DrawOrder>")) + 12 - from);
    QVERIFY(load(m_props, m_doc, old));
    QVERIFY(!m_props->listOrderDraws());
    QVERIFY(m_props->drawOrder().isEmpty());
}

void PlotOrder_Test::whatIsAddedLater()
{
    deck("Stage", 2, 2, 4, 4, 0.2, 0);
    deck("Riser", 3, 3, 2, 2, 0.6, 0);
    light("L1", 4, 4, 0);
    drag("Stage", "Riser", false);
    QVERIFY(z("Stage") > z("Riser"));
    QVERIFY(z("L1") > z("Stage"));
    light("L2", 2.5, 2.5, 0);
    deck("Mat", 3, 3, 2, 2, 0.01, 0);
    settle();
    QVERIFY(z("L2") > z("Stage"));
    QVERIFY(z("L1") > z("Mat"));
    const quint32 fresh = m_props->addLayer("Extras");
    QCOMPARE(m_props->layers().first().id, fresh);
}

void PlotOrder_Test::pictures()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    const quint32 layer = m_props->addLayer("Fountains");
    const quint32 gid = m_props->nextGroupId();
    m_props->createGroup(gid, "F2-SL Fountain", layer, 0);
    const quint32 base = deck("Fountain base", 4, 2, 4, 4, 0.3, layer);
    m_props->platform(base)->setColor(QColor(150, 130, 90));
    m_props->platform(base)->setGroupId(gid);
    for (int i = 0; i < 6; i++)
        m_props->setFixtureGroup(light(QString("F2-L%1").arg(i + 1), 4.7 + 0.52 * i, 4 + 1.2 * qSin(i * 0.62), layer)->id(), gid);
    settle();
    auto shoot = [&](const QString &name) {
        settle();
        m_panel->m_tree->expandAll();
        QWidget both;
        both.resize(1200, 640);
        QHBoxLayout h(&both);
        QLabel left, right;
        m_panel->resize(320, 600);
        left.setPixmap(m_panel->grab());
        right.setPixmap(m_view->grab());
        h.addWidget(&left);
        h.addWidget(&right);
        both.adjustSize();
        QVERIFY(both.grab().save(dir + "/" + name + ".png"));
    };
    shoot("plot-order-lights-on-top");
    drag("Fountain base", "F2-L1", false);
    shoot("plot-order-base-on-top");
    drag("Fountain base", "F2-L4", false);
    shoot("plot-order-base-between");
}

QTEST_MAIN(PlotOrder_Test)
