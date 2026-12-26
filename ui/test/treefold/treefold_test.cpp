/*
  Q Light Controller Plus - Test Unit
  treefold_test.cpp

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
#include <QGridLayout>
#include <QLineEdit>
#include <QSplitter>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include "bundlebrowser.h"
#include "connectionstree.h"
#include "cuechooser.h"
#include "doc.h"
#include "effectspage.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "fixturemanager.h"
#include "functionmanager.h"
#include "powerdistribution.h"
#include "powerdistributionwidget.h"
#include "programmingmanager.h"
#include "qlcpalette.h"
#include "scene.h"
#include "showmanager.h"
#include "showreviewpanel.h"
#include "showtreecontroller.h"
#include "showtreeview.h"
#include "treefold.h"

#include "treefold_test.h"

void TreeFold_Test::init()
{
    m_doc = new Doc(this);
}

void TreeFold_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

static TreeFoldButtons *buttonsOf(const QWidget *window, const QTreeView *tree)
{
    for (QWidget *w : window->findChildren<QWidget *>())
        if (TreeFoldButtons *b = dynamic_cast<TreeFoldButtons *>(w))
            if (b->tree() == tree)
                return b;
    return nullptr;
}

/* A > A1 > a, B > b */
static void fill(QTreeWidget *t)
{
    QTreeWidgetItem *a = new QTreeWidgetItem(t, { "A (2)" });
    new QTreeWidgetItem(new QTreeWidgetItem(a, { "A1" }), { "a" });
    new QTreeWidgetItem(new QTreeWidgetItem(t, { "B" }), { "b" });
}

static QTreeWidgetItem *rowNamed(const QTreeWidget *t, const QString &start)
{
    for (QTreeWidgetItemIterator it(const_cast<QTreeWidget *>(t)); *it; ++it)
        if ((*it)->text(0).startsWith(start))
            return *it;
    return nullptr;
}

static int openRows(const QTreeWidget *t)
{
    int n = 0;
    for (QTreeWidgetItemIterator it(const_cast<QTreeWidget *>(t)); *it; ++it)
        if ((*it)->childCount() > 0 && (*it)->isExpanded())
            ++n;
    return n;
}

void TreeFold_Test::theButtonsOpenAndClose()
{
    QTreeWidget tree;
    fill(&tree);
    TreeFoldButtons b(&tree, nullptr);
    QCOMPARE(b.expandButton()->text(), QString::fromUtf8("⊞"));
    QCOMPARE(b.collapseButton()->text(), QString::fromUtf8("⊟"));
    b.expandButton()->click();
    QCOMPARE(openRows(&tree), 3);
    b.collapseButton()->click();
    QCOMPARE(openRows(&tree), 0);
}

void TreeFold_Test::theButtonsAreGreyWithNothingToOpen()
{
    QTreeWidget tree;
    TreeFoldButtons b(&tree, nullptr);
    QVERIFY(!b.expandButton()->isEnabled() && !b.collapseButton()->isEnabled());
    fill(&tree);
    QTRY_VERIFY(b.expandButton()->isEnabled() && b.collapseButton()->isEnabled());
    tree.clear();
    new QTreeWidgetItem(&tree, { "flat" });
    QTRY_VERIFY(!b.expandButton()->isEnabled());
}

void TreeFold_Test::aRowAboveATreeInAnyLayout()
{
    {   // A column, one layout inside another
        QWidget w;
        QHBoxLayout *across = new QHBoxLayout(&w);
        QVBoxLayout *col = new QVBoxLayout;
        across->addLayout(col);
        QTreeWidget *tree = new QTreeWidget(&w);
        col->addWidget(tree);
        TreeFoldButtons *b = TreeFoldButtons::above(tree);
        QCOMPARE(col->indexOf(b), 0);
        QCOMPARE(col->indexOf(tree), 1);
    }
    {   // A grid cell: the holder has its row, column and span
        QWidget w;
        QGridLayout *grid = new QGridLayout(&w);
        QTreeWidget *tree = new QTreeWidget(&w);
        grid->addWidget(tree, 2, 1, 3, 2);
        TreeFoldButtons *b = TreeFoldButtons::above(tree);
        QVERIFY(tree->parentWidget() != &w && tree->parentWidget() == b->parentWidget());
        int r, c, rs, cs;
        grid->getItemPosition(grid->indexOf(tree->parentWidget()), &r, &c, &rs, &cs);
        QCOMPARE(QList<int>({ r, c, rs, cs }), QList<int>({ 2, 1, 3, 2 }));
        w.show();
        QVERIFY(tree->isVisible() && b->isVisible());
        QVERIFY(b->mapTo(&w, QPoint(0, 0)).y() < tree->mapTo(&w, QPoint(0, 0)).y());
    }
    {   // A splitter pane, hidden before and shown after
        QSplitter split;
        QTreeWidget *tree = new QTreeWidget;
        tree->setMaximumWidth(280);
        tree->setVisible(false);
        split.addWidget(tree);
        split.addWidget(new QWidget);
        TreeFoldButtons *b = TreeFoldButtons::above(tree);
        split.show();
        QVERIFY(!tree->isVisible() && !b->isVisible() && !split.widget(0)->isVisible());
        QCOMPARE(split.count(), 2);
        QCOMPARE(tree->parentWidget(), split.widget(0));
        QCOMPARE(split.widget(0)->maximumWidth(), 280);
        tree->setVisible(true);
        QVERIFY(tree->isVisible() && b->isVisible());
        tree->setVisible(false);
        QVERIFY(!split.widget(0)->isVisible());
    }
}

void TreeFold_Test::aHiddenTreeHidesItsButtons()
{
    QWidget w;
    QVBoxLayout *col = new QVBoxLayout(&w);
    QTreeWidget *tree = new QTreeWidget(&w);
    TreeFoldButtons *b = new TreeFoldButtons(tree, &w);
    col->addWidget(b);
    col->addWidget(tree);
    w.show();
    QVERIFY(b->isVisible());
    tree->hide();
    QVERIFY(!b->isVisible());
    tree->show();
    QVERIFY(b->isVisible());
}

void TreeFold_Test::closedRowsAreClosedAgain()
{
    QTreeWidget tree;
    fill(&tree);
    tree.expandAll();
    rowNamed(&tree, "A (")->setExpanded(false);
    const QSet<QString> shut = TreeFold::closed(&tree);
    QCOMPARE(shut.size(), 1);

    tree.clear();
    fill(&tree);
    tree.topLevelItem(0)->setText(0, "A (3)");      // one more in it: the same row
    tree.expandAll();
    TreeFold::closeAgain(&tree, shut);
    QVERIFY(!tree.topLevelItem(0)->isExpanded());
    QVERIFY(tree.topLevelItem(0)->child(0)->isExpanded() && tree.topLevelItem(1)->isExpanded());

    // Not over a row that is to be seen.
    tree.expandAll();
    TreeFold::closeAgain(&tree, shut, rowNamed(&tree, "a"));
    QVERIFY(tree.topLevelItem(0)->isExpanded());
}

static void addRig(Doc *doc)
{
    Fixture *f = new Fixture(doc);
    f->setName("Spot");
    f->setChannels(4);
    doc->addFixture(f);
    for (int i = 0; i < 3; ++i)
    {
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName(QString("Rig %1").arg(i));
        doc->addFixtureGroup(g);
        g->assignFixture(f->id());
    }
    QLCPalette *p = new QLCPalette(QLCPalette::Color, doc);
    p->setName("Red");
    p->setValue(QColor(Qt::red).name());
    doc->addPalette(p);
    Scene *s = new Scene(doc);
    s->setName("Look");
    s->setPath("Looks/Act 1");
    doc->addFunction(s);
}

void TreeFold_Test::theLibraryHasThem()
{
    addRig(m_doc);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QTreeWidget *lib = view.library();
    TreeFoldButtons *b = buttonsOf(&view, lib);
    QVERIFY(b != nullptr);
    // Beside the filter, on its row.
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    QTRY_VERIFY(b->isVisible() && b->x() >= filter->geometry().right());
    QVERIFY(b->geometry().center().y() >= filter->y() && b->geometry().center().y() <= filter->geometry().bottom());

    QTRY_VERIFY(b->collapseButton()->isEnabled());
    b->collapseButton()->click();
    QCOMPARE(openRows(lib), 0);
    b->expandButton()->click();
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        QVERIFY2((*it)->childCount() == 0 || (*it)->isExpanded(), qPrintable((*it)->text(0)));
}

void TreeFold_Test::aLibraryHeadingClosedStaysClosed()
{
    addRig(m_doc);
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QTreeWidget *lib = view.library();
    QTRY_VERIFY(lib->topLevelItemCount() > 0);
    QTRY_VERIFY(buttonsOf(&view, lib)->expandButton()->isEnabled());
    buttonsOf(&view, lib)->expandButton()->click();
    QStringList headings;
    for (int i = 0; i < lib->topLevelItemCount(); ++i)
        if (lib->topLevelItem(i)->childCount() > 0)
            headings << lib->topLevelItem(i)->text(0);
    QVERIFY(!headings.isEmpty());
    buttonsOf(&view, lib)->collapseButton()->click();

    // Something new in the show: the list is built again.
    QPersistentModelIndex was(lib->model()->index(0, 0));
    QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
    p->setName("Blue");
    p->setValue(QColor(Qt::blue).name());
    m_doc->addPalette(p);
    QTRY_VERIFY(!was.isValid());
    QVERIFY(rowNamed(lib, "Blue") != nullptr);
    QCOMPARE(openRows(lib), 0);         // the ones closed, at every level

    // A filter opens what it finds, and closes it again when cleared.
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    filter->setText("Blue");
    QVERIFY(openRows(lib) > 0);
    lib->clearSelection();
    filter->clear();
    for (const QString &h : headings)
        QVERIFY2(!rowNamed(lib, h)->isExpanded(), qPrintable(h));
}

void TreeFold_Test::theShowTreeFoldsToItsSongs()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Main");
    const quint32 a = st->addCue(list, -1, "Preset");
    const quint32 b = st->addCue(list, 0, "Bows");
    st->addSection(list, "Song One", a);
    st->addSection(list, "Song Two", b);
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QTreeWidget *tree = view.findChild<QTreeWidget *>("showTree");
    if (tree == nullptr)
        for (QTreeWidget *t : view.findChildren<QTreeWidget *>())
            if (rowNamed(t, "Show") != nullptr && t != view.library())
                tree = t;
    QVERIFY(tree != nullptr);
    TreeFoldButtons *fold = buttonsOf(&view, tree);
    QVERIFY(fold != nullptr);
    tree->setCurrentItem(tree->topLevelItem(0));
    QTRY_VERIFY(fold->expandButton()->isEnabled());
    fold->expandButton()->click();
    QTreeWidgetItem *one = nullptr, *two = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        if ((*it)->text(0).contains("Song One") && (*it)->childCount() > 0) one = *it;
        if ((*it)->text(0).contains("Song Two") && (*it)->childCount() > 0) two = *it;
    }
    QVERIFY(one != nullptr && two != nullptr);
    QVERIFY(one->isExpanded() && two->isExpanded());
    fold->collapseButton()->click();
    // The songs are there to pick, their cues put away.
    QVERIFY(!one->isExpanded() && !two->isExpanded());
    QVERIFY(one->parent()->isExpanded());
}

void TreeFold_Test::aNarrowPaneTakesTwoLines()
{
    QWidget pane;
    QVBoxLayout *col = new QVBoxLayout(&pane);
    col->setContentsMargins(0, 0, 0, 0);
    QTreeWidget *tree = new QTreeWidget(&pane);
    QLineEdit *search = new QLineEdit(&pane);
    QToolButton *last = new QToolButton(&pane);
    last->setText(QStringLiteral("Needs Work"));
    TreeFoldButtons *fold = new TreeFoldButtons(tree, &pane);
    TreeSearchRow *row = new TreeSearchRow(search, fold, last, &pane);
    col->addWidget(row);
    col->addWidget(tree, 1);
    pane.resize(500, 300);
    pane.show();
    QCoreApplication::processEvents();
    QVERIFY(last->x() > fold->x() && last->y() < search->geometry().bottom());
    const int wide = search->minimumSizeHint().width() + fold->minimumSizeHint().width()
                     + last->minimumSizeHint().width();
    QVERIFY(row->minimumSizeHint().width() < wide);

    // Too narrow for all three: the button is under them, nothing is cut.
    pane.resize(row->minimumSizeHint().width(), 300);
    QTRY_VERIFY(last->y() >= search->geometry().bottom());
    QVERIFY(fold->geometry().right() < row->width() && last->geometry().right() < row->width());
    QTRY_VERIFY(row->height() >= last->geometry().bottom());

    // And back.
    pane.resize(500, 300);
    QTRY_VERIFY(last->y() < search->geometry().bottom());
}

void TreeFold_Test::everyTabsTreesHaveThem()
{
    addRig(m_doc);
    PowerSource src;
    src.name = "Wall";
    m_doc->powerDistribution()->sources() << src;
    // A cue, so Choose a Cue has a production to open.
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("Show"), "Main"), -1, "Preset");

    QList<QWidget *> windows;
    windows << new ShowTreeView(nullptr, m_doc) << new ProgrammingManager(nullptr, m_doc)
            << new FixtureManager(nullptr, m_doc) << new FunctionManager(nullptr, m_doc)
            << new ConnectionsTree(m_doc) << new PowerDistributionWidget(m_doc)
            << new ShowManager(nullptr, m_doc) << new EffectsPage(m_doc) << new ShowReviewPanel(m_doc)
            << new CueChooser(m_doc, QStringLiteral("1 fixture"));
    QCoreApplication::processEvents();
    int seen = 0;
    for (QWidget *w : windows)
    {
        for (QTreeView *t : w->findChildren<QTreeView *>())
        {
            if (qobject_cast<QTreeView *>(t->parentWidget()) != nullptr)
                continue;               // a tree's own frozen column
            bool holds = false;
            for (int r = 0; r < t->model()->rowCount(); ++r)
                holds |= t->model()->hasChildren(t->model()->index(r, 0));
            if (!holds || !t->rootIsDecorated())
                continue;
            ++seen;
            QVERIFY2(buttonsOf(w, t) != nullptr,
                     qPrintable(QStringLiteral("%1 in %2 has no ⊞ ⊟").arg(t->objectName(),
                                                                         QString(w->metaObject()->className()))));
        }
    }
    QVERIFY2(seen >= 8, qPrintable(QString::number(seen)));
    qDeleteAll(windows);
}

QTEST_MAIN(TreeFold_Test)
