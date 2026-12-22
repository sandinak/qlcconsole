/*
  Q Light Controller Plus - Test Unit
  searchkeepsselection_test.cpp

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
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include "../../../engine/test/common/stdprelude.h"
#include "fixturetreewidget.h"
#include "fixturegroupsource.h"
#include "functionstreewidget.h"
#include "programmingoutline.h"
#include "showtreeview.h"
#include "monitorlayerspanel.h"
#include "monitorproperties.h"
#include "monitorgraphicsview.h"
#include <QLineEdit>
#include "fixturegroup.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "searchkeepsselection_test.h"

void SearchKeepsSelection_Test::init()
{
    m_doc = new Doc(this);
}

void SearchKeepsSelection_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

static void showSmall(QTreeWidget *t)
{
    t->resize(300, 150);     // a few rows: the list has to scroll
    t->show();
    QCoreApplication::processEvents();
}

static QTreeWidgetItem *rowNamed(QTreeWidget *t, const QString &start)
{
    for (QTreeWidgetItemIterator it(t); *it; ++it)
        if ((*it)->text(0).startsWith(start))
            return *it;
    return nullptr;
}

/* Selected, current, every parent open, and its row inside the viewport. */
static bool stillThere(QTreeWidget *t, QTreeWidgetItem *it)
{
    if (it == nullptr || !it->isSelected() || t->currentItem() != it)
        return false;
    for (QTreeWidgetItem *p = it->parent(); p != nullptr; p = p->parent())
        if (!p->isExpanded())
            return false;
    return !it->isHidden() && t->visualItemRect(it).intersects(t->viewport()->rect());
}

void SearchKeepsSelection_Test::fixtureTreeStaysOnTheHitWhenCleared()
{
    for (int i = 0; i < 80; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Fix %1").arg(i, 2, 10, QChar('0')));
        f->setAddress(i * 4);
        f->setChannels(4);
        m_doc->addFixture(f);
    }
    FixtureTreeWidget tree(m_doc, FixtureTreeWidget::UniverseNumber);
    tree.updateTree();
    showSmall(&tree);

    tree.setTextFilter("Fix 61");
    QTreeWidgetItem *hit = rowNamed(&tree, "Fix 61");
    QVERIFY(hit != nullptr);
    tree.setCurrentItem(hit);
    QVERIFY(hit->isSelected());

    tree.setTextFilter(QString());
    QVERIFY(stillThere(&tree, hit));
}

void SearchKeepsSelection_Test::fixtureTreeStaysWhileTheSearchChanges()
{
    for (int i = 0; i < 80; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Fix %1").arg(i, 2, 10, QChar('0')));
        f->setAddress(i * 4);
        f->setChannels(4);
        m_doc->addFixture(f);
    }
    FixtureTreeWidget tree(m_doc, FixtureTreeWidget::UniverseNumber);
    tree.updateTree();
    showSmall(&tree);

    tree.setTextFilter("Fix 6");
    QTreeWidgetItem *hit = rowNamed(&tree, "Fix 61");
    tree.setCurrentItem(hit);
    tree.scrollToTop();
    // Still matches: stays selected, and in view.
    tree.setTextFilter("Fix 61");
    QVERIFY(stillThere(&tree, hit));
    // No longer matches: the tree does what it did (nothing is done to it).
    tree.setTextFilter("Fix 7");
    QVERIFY(hit->isHidden());
    QVERIFY(hit->isSelected());
}

void SearchKeepsSelection_Test::fixtureTreeKeepsAMultiSelection()
{
    for (int i = 0; i < 80; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Fix %1").arg(i, 2, 10, QChar('0')));
        f->setAddress(i * 4);
        f->setChannels(4);
        m_doc->addFixture(f);
    }
    FixtureTreeWidget tree(m_doc, FixtureTreeWidget::UniverseNumber);
    tree.setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree.updateTree();
    showSmall(&tree);

    tree.setTextFilter("Fix 6");
    QTreeWidgetItem *a = rowNamed(&tree, "Fix 62");
    QTreeWidgetItem *b = rowNamed(&tree, "Fix 65");
    QTreeWidgetItem *c = rowNamed(&tree, "Fix 68");
    QVERIFY(a && b && c);
    tree.setCurrentItem(a);
    b->setSelected(true);
    c->setSelected(true);
    tree.setCurrentItem(b, 0, QItemSelectionModel::NoUpdate);

    tree.setTextFilter(QString());
    QVERIFY(a->isSelected() && b->isSelected() && c->isSelected());
    QVERIFY(stillThere(&tree, b));
}

void SearchKeepsSelection_Test::buildGroupsTreeStaysOnTheHitWhenCleared()
{
    for (int i = 0; i < 90; ++i)
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString("Grp %1").arg(i, 2, 10, QChar('0')));
        g->setPath(QString("Folder %1/Sub").arg(i / 30));
        m_doc->addFixtureGroup(g);
    }
    FixtureGroupSource tree(m_doc);
    tree.reload();
    showSmall(&tree);

    tree.setFilterText("Grp 72");
    QTreeWidgetItem *hit = rowNamed(&tree, "Grp 72");
    QVERIFY(hit != nullptr);
    tree.setCurrentItem(hit);

    tree.setFilterText(QString());
    hit = rowNamed(&tree, "Grp 72");
    QVERIFY(stillThere(&tree, hit));
}

void SearchKeepsSelection_Test::functionsTreeStaysOnTheHitWhenCleared()
{
    for (int i = 0; i < 90; ++i)
    {
        Scene *s = new Scene(m_doc);
        s->setName(QString("Look %1").arg(i, 2, 10, QChar('0')));
        s->setPath(QString("Folder %1").arg(i / 30));
        m_doc->addFunction(s);
    }
    FunctionsTreeWidget tree(m_doc);
    tree.updateTree();
    showSmall(&tree);

    tree.filterByText("Look 72");
    QTreeWidgetItem *hit = rowNamed(&tree, "Look 72");
    QVERIFY(hit != nullptr);
    tree.setCurrentItem(hit);

    tree.filterByText(QString());
    QVERIFY(stillThere(&tree, hit));
}

void SearchKeepsSelection_Test::outlineStaysOnTheHitWhenCleared()
{
    for (int i = 0; i < 90; ++i)
    {
        Scene *s = new Scene(m_doc);
        s->setName(QString("Look %1").arg(i, 2, 10, QChar('0')));
        s->setPath(QString("Folder %1").arg(i / 30));
        m_doc->addFunction(s);
    }
    ProgrammingOutline tree(m_doc);
    tree.rebuild();
    showSmall(&tree);

    tree.setFilterText("Look 72");
    QTreeWidgetItem *hit = rowNamed(&tree, "Look 72");
    QVERIFY(hit != nullptr);
    tree.setCurrentItem(hit);

    tree.setFilterText(QString());
    QVERIFY(stillThere(&tree, hit));
}

void SearchKeepsSelection_Test::showTreeLibraryStaysOnTheHitWhenCleared()
{
    Fixture *f = new Fixture(m_doc);
    f->setName("Spot");
    f->setChannels(4);
    m_doc->addFixture(f);
    for (int i = 0; i < 90; ++i)
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(QString("Rig %1").arg(i, 2, 10, QChar('0')));
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    ShowTreeView view(nullptr, m_doc);
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    QVERIFY(filter != nullptr);
    QTreeWidget *tree = view.library();
    view.resize(500, 400);
    view.show();
    tree->resize(300, 150);
    QCoreApplication::processEvents();

    filter->setText("Rig 72");
    QTreeWidgetItem *hit = rowNamed(tree, "Rig 72");
    QVERIFY(hit != nullptr);
    tree->setCurrentItem(hit);

    filter->clear();
    QVERIFY(stillThere(tree, hit));
}

/* A Fly layer with a closed folder of 60 pipes, above it 30 loose pipes on
   Default: enough that the list has to scroll. Returns the folder's id. */
static quint32 fillPlot(MonitorProperties *props)
{
    const quint32 fly = props->addLayer("Fly");
    const quint32 folder = props->nextGroupId();
    props->createGroup(folder, "Battens", fly, 0);
    for (int i = 0; i < 90; ++i)
    {
        Pipe *p = props->addPipe();
        p->setName(QString("Bar %1").arg(i, 2, 10, QChar('0')));
        if (i >= 30)
        {
            p->setLayerId(fly);
            p->setGroupId(folder);
        }
    }
    return folder;
}

static bool isShown(const QTreeWidgetItem *it)
{
    for (; it != nullptr; it = it->parent())
        if (it->isHidden())
            return false;
    return true;
}

void SearchKeepsSelection_Test::plotLayersStayOnTheHitWhenCleared()
{
    fillPlot(m_doc->monitorProperties());
    MonitorGraphicsView view(m_doc);
    MonitorLayersPanel panel(m_doc, &view);
    panel.reload();
    QTreeWidget *tree = panel.findChild<QTreeWidget *>();
    QLineEdit *search = panel.findChild<QLineEdit *>("layersSearch");
    QVERIFY(tree != nullptr && search != nullptr);
    panel.resize(320, 300);
    panel.show();
    QCoreApplication::processEvents();
    rowNamed(tree, "Default")->setExpanded(false);
    rowNamed(tree, "Battens")->setExpanded(false);

    search->setText("Bar 72");
    QTreeWidgetItem *hit = rowNamed(tree, "Bar 72");
    QVERIFY(hit != nullptr);
    QVERIFY(isShown(hit) && hit->parent()->isExpanded());
    tree->setCurrentItem(hit);

    search->clear();
    hit = rowNamed(tree, "Bar 72");
    QVERIFY(stillThere(tree, hit));
    // What was closed before the search is closed again, but for the hit's own.
    QVERIFY(!rowNamed(tree, "Default")->isExpanded());

    // Nothing picked: the tree is as it was.
    tree->clearSelection();
    rowNamed(tree, "Battens")->setExpanded(false);
    search->setText("Bar 7");
    QVERIFY(rowNamed(tree, "Battens")->isExpanded());
    search->clear();
    QVERIFY(!rowNamed(tree, "Battens")->isExpanded());
    QVERIFY(rowNamed(tree, "Fly")->isExpanded());
}

void SearchKeepsSelection_Test::plotLayersShowWhatAMatchHolds()
{
    fillPlot(m_doc->monitorProperties());
    MonitorGraphicsView view(m_doc);
    MonitorLayersPanel panel(m_doc, &view);
    panel.reload();
    QTreeWidget *tree = panel.findChild<QTreeWidget *>();
    QLineEdit *search = panel.findChild<QLineEdit *>("layersSearch");
    QVERIFY(tree != nullptr && search != nullptr);
    rowNamed(tree, "Fly")->setExpanded(false);
    rowNamed(tree, "Battens")->setExpanded(false);

    // The layer, open on its folder; the folder can be opened, and stays shut.
    search->setText("fly");
    QVERIFY(isShown(rowNamed(tree, "Battens")) && rowNamed(tree, "Fly")->isExpanded());
    QVERIFY(!rowNamed(tree, "Battens")->isExpanded());
    QVERIFY(isShown(rowNamed(tree, "Bar 72")));
    QVERIFY(!isShown(rowNamed(tree, "Bar 05")));        // on Default
    QVERIFY(!isShown(rowNamed(tree, "Default")));

    // A folder: what is in it, and the layer it is on.
    search->setText("battens");
    QVERIFY(rowNamed(tree, "Battens")->isExpanded());
    QVERIFY(isShown(rowNamed(tree, "Bar 72")));
    QVERIFY(!isShown(rowNamed(tree, "Bar 05")));

    // A rebuild keeps it so.
    panel.reload();
    QVERIFY(isShown(rowNamed(tree, "Bar 72")));
    QVERIFY(!isShown(rowNamed(tree, "Bar 05")));
}

void SearchKeepsSelection_Test::fixtureTreeShowsWhatAMatchHolds()
{
    for (const char *name : { "Fly", "Floor" })
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("%1 par").arg(name).replace("Fly", "Upper"));
        f->setAddress(m_doc->fixtures().size() * 4);
        f->setChannels(4);
        m_doc->addFixture(f);
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    FixtureTreeWidget tree(m_doc, FixtureTreeWidget::ShowGroups);
    tree.updateTree();

    QCOMPARE(tree.setTextFilter("fly"), 1);
    QTreeWidgetItem *fly = rowNamed(&tree, "Fly");
    QVERIFY(fly != nullptr && isShown(fly));
    QCOMPARE(fly->childCount(), 1);
    QVERIFY(isShown(fly->child(0)));
    QVERIFY(!isShown(rowNamed(&tree, "Floor")));
}

void SearchKeepsSelection_Test::functionsTreeShowsWhatAMatchHolds()
{
    for (int i = 0; i < 6; ++i)
    {
        Scene *s = new Scene(m_doc);
        s->setName(QString("Look %1").arg(i));
        s->setPath(i < 3 ? "Fly" : "Floor");
        m_doc->addFunction(s);
    }
    FunctionsTreeWidget tree(m_doc);
    tree.updateTree();

    tree.filterByText("fly");
    QVERIFY(isShown(rowNamed(&tree, "Look 1")) && rowNamed(&tree, "Fly")->isExpanded());
    QVERIFY(!isShown(rowNamed(&tree, "Look 4")));
}

QTEST_MAIN(SearchKeepsSelection_Test)
