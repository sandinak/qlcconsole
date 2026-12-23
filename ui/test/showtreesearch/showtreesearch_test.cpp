/*
  Q Light Controller Plus - Test Unit
  showtreesearch_test.h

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
#include <QElapsedTimer>
#include <QTreeWidget>
#include <QLineEdit>
#include <QToolButton>
#include <QShortcut>
#include <QSplitter>
#include <QLabel>
#include <QDir>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "showtreeview.h"
#undef protected
#undef private

#include "showtreecontroller.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "mastertimer.h"
#include "fixture.h"
#include "doc.h"

#include "showtreesearch_test.h"

using namespace ShowTree;

namespace
{
struct Show
{
    quint32 production, list, c1, c2, c3;
    quint32 ahhsLayer, ustsLayer;
};

QLCPalette *palette(Doc *doc, const QString &name, int level)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, doc);
    p->setName(name);
    p->setValue(level);
    doc->addPalette(p);
    return p;
}

FixtureGroup *group(Doc *doc, const QString &name, const QList<quint32> &fixtures)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    doc->addFixtureGroup(g);
    for (quint32 f : fixtures)
        g->assignFixture(f);
    return g;
}

/* Production "Main Show", list "Act One"; cues 1.0.1 Opening, 1.0.2 Ahhs
   (layers "Wash": group USTs at Breathe, and Towers at Full), 0.0.11 Finale. */
Show makeShow(Doc *doc, const QList<quint32> &fixtures)
{
    Show s;
    FixtureGroup *usts = group(doc, "USTs", { fixtures[0], fixtures[1] });
    FixtureGroup *towers = group(doc, "Towers", { fixtures[2], fixtures[3] });
    QLCPalette *breathe = palette(doc, "Breathe", 120);
    QLCPalette *full = palette(doc, "Full", 255);
    ShowTreeController *st = doc->showTree();
    s.production = st->addProduction("Main Show");
    s.list = st->addCueList(s.production, "Act One", ListMode::Tracking);
    s.c1 = st->addCueNumbered(s.list, "1.0.1", "Opening");
    s.c2 = st->addCueNumbered(s.list, "1.0.2", "Ahhs");
    s.c3 = st->addCueNumbered(s.list, "0.0.11", "Finale");
    Target ut, tt;
    ut.groups << usts->id();
    tt.groups << towers->id();
    s.ustsLayer = st->addLayer(s.c2, ut);
    st->setLayerLook(s.c2, s.ustsLayer, st->lookForPalette(breathe->id()));
    s.ahhsLayer = st->addLayer(s.c2, tt);
    st->setLayerLook(s.c2, s.ahhsLayer, st->lookForPalette(full->id()));
    st->setLayerLook(s.c1, st->addLayer(s.c1, tt), st->lookForPalette(full->id()));
    st->clearUndo();
    return s;
}

QList<quint32> fixtureIds(Doc *doc)
{
    QList<quint32> ids;
    for (const Fixture *f : doc->fixtures())
        ids << f->id();
    return ids;
}

/* The rows a search leaves showing, as their first-column text. */
QStringList shown(QTreeWidget *tree)
{
    QStringList out;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        bool visible = true;
        for (QTreeWidgetItem *p = *it; p != nullptr; p = p->parent())
            visible &= !p->isHidden();
        if (visible)
            out << (*it)->text(0);
    }
    return out;
}

QStringList matches(ShowTreeView &view)
{
    QStringList out;
    for (QTreeWidgetItem *i : view.treeSearchMatches())
        out << i->text(0);
    return out;
}

bool anyStartsWith(const QStringList &l, const QString &prefix)
{
    for (const QString &s : l)
        if (s.startsWith(prefix))
            return true;
    return false;
}
}

void ShowTreeSearch_Test::init()
{
    m_doc = new Doc(this);
    for (int i = 0; i < 6; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
    }
    m_doc->setMode(Doc::Design);
}

void ShowTreeSearch_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

#define SHOW() makeShow(m_doc, fixtureIds(m_doc))

void ShowTreeSearch_Test::matchesNumberNameAndWhatLayersHold()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.treeSearchField() != nullptr);
    QCOMPARE(view.treeSearchField()->placeholderText(), QString("Search this tree…"));

    view.setTreeSearch("1.0.2");                      // the cue number
    QCOMPARE(matches(view).size(), 1);
    QVERIFY(anyStartsWith(matches(view), "1.0.2"));
    view.setTreeSearch("0.0.11");
    QCOMPARE(matches(view).size(), 1);
    QVERIFY(anyStartsWith(matches(view), "0.0.11"));
    view.setTreeSearch("AHHS");                       // the cue name, any case
    QCOMPARE(matches(view).size(), 1);
    view.setTreeSearch("act one");                    // the cue list
    QCOMPARE(matches(view).size(), 1);
    view.setTreeSearch("main show");                  // the production
    QCOMPARE(matches(view).size(), 1);
    view.setTreeSearch("usts");                       // what a layer holds: a group
    QVERIFY(!matches(view).isEmpty());
    for (QTreeWidgetItem *i : view.treeSearchMatches())
        QCOMPARE(i->data(0, ShowTreeView::KindRole).toInt(), int(ShowTreeView::LayerNode));
    view.setTreeSearch("breathe");                    // ... a palette
    QCOMPARE(matches(view).size(), 1);
    view.setTreeSearch("opening ahhs");               // every word, in the one row
    QVERIFY(matches(view).isEmpty());
    view.setTreeSearch("zzz");
    QVERIFY(matches(view).isEmpty());
    Q_UNUSED(s)
}

void ShowTreeSearch_Test::ancestorsStayAndMatchesAreMarked()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    view.setTreeSearch("breathe");
    QTreeWidgetItem *hit = view.treeSearchMatches().value(0);
    QVERIFY(hit != nullptr);
    const QStringList rows = shown(tree);
    QVERIFY2(anyStartsWith(rows, "Main Show") || anyStartsWith(rows, "Act One"), qPrintable(rows.join("|")));
    // Its cue and list and production are showing and open.
    int levels = 0;
    for (QTreeWidgetItem *p = hit->parent(); p != nullptr; p = p->parent())
    {
        ++levels;
        QVERIFY(!p->isHidden());
        QVERIFY(p->isExpanded());
    }
    QVERIFY(levels >= 3);
    // Not the other cues.
    QVERIFY(!anyStartsWith(rows, "1.0.1"));
    QVERIFY(!anyStartsWith(rows, "0.0.11"));
    // Marked by more than colour: bold and underlined, through the delegate.
    QCOMPARE(hit->data(0, ShowTreeView::SearchMarkRole).toInt(), 2);
    // Drawn bold (through the delegate): wider than the same row unmarked.
    const QModelIndex idx = tree->indexFromItem(hit, 0);
    const int marked = tree->itemDelegate()->sizeHint(QStyleOptionViewItem(), idx).width();
    hit->setData(0, ShowTreeView::SearchMarkRole, 0);
    const int plain = tree->itemDelegate()->sizeHint(QStyleOptionViewItem(), idx).width();
    QVERIFY2(marked > plain, qPrintable(QString("%1 vs %2").arg(marked).arg(plain)));
    Q_UNUSED(s)
}

void ShowTreeSearch_Test::returnSelectsWithoutGo()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    ShowTreeController *st = m_doc->showTree();
    QLineEdit *field = view.treeSearchField();
    m_doc->resetModified();
    const quint32 picked = view.currentCueId();

    field->setFocus();
    QTest::keyClicks(field, "1.0.");                  // 1.0.1 and 1.0.2 (and their layers? no: names only)
    QTRY_VERIFY(view.treeSearchMatches().size() >= 2);   // the real debounce
    QCOMPARE(view.treeSearchAt(), 0);
    QTest::keyClick(field, Qt::Key_Down);
    QCOMPARE(view.treeSearchAt(), 1);
    QTest::keyClick(field, Qt::Key_Up);
    QTest::keyClick(field, Qt::Key_Up);               // wraps
    QCOMPARE(view.treeSearchAt(), view.treeSearchMatches().size() - 1);
    QTest::keyClick(field, Qt::Key_Down);
    QCOMPARE(view.treeSearchAt(), 0);
    QTest::keyClick(field, Qt::Key_Down);
    QCOMPARE(view.currentCueId(), picked);            // moving the mark selects nothing

    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(view.currentCueId(), s.c2);              // the second match: 1.0.2
    QVERIFY(view.tree()->hasFocus());
    QVERIFY(view.treeSearching());                    // the search stays until Esc
    QCOMPARE(st->runningCue(s.list), invalidId());    // nothing GOed
    QVERIFY(!st->canUndo());
    QVERIFY(!m_doc->isModified());
}

void ShowTreeSearch_Test::escPutsTheTreeBack()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    // The tree as it is: the production open, the list open, the cues shut.
    QTreeWidgetItem *cue2 = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == s.c2)
            cue2 = *it;
    QVERIFY(cue2 != nullptr);
    cue2->setExpanded(false);
    QVERIFY(view.selectNode(s.c1));
    cue2->setExpanded(false);
    const QString before = [&]() {
        QStringList l;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            l << QString("%1:%2").arg((*it)->text(0)).arg((*it)->isExpanded());
        return l.join('|');
    }();

    QLineEdit *field = view.treeSearchField();
    field->setFocus();
    QTest::keyClicks(field, "breathe");
    QTRY_VERIFY(view.treeSearching());
    QTRY_COMPARE(view.treeSearchMatches().size(), 1);
    QVERIFY(cue2->isExpanded());                      // opened for the match
    QVERIFY(shown(tree).size() < 8);

    QTest::keyClick(field, Qt::Key_Escape);
    QVERIFY(!view.treeSearching());
    QVERIFY(field->text().isEmpty());
    QVERIFY(!cue2->isExpanded());                     // as it was
    QCOMPARE(view.currentCueId(), s.c1);              // the selection kept
    QStringList after;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        QVERIFY(!(*it)->isHidden());
        QCOMPARE((*it)->data(0, ShowTreeView::SearchMarkRole).toInt(), 0);
        after << QString("%1:%2").arg((*it)->text(0)).arg((*it)->isExpanded());
    }
    QCOMPARE(after.join('|'), before);
    QVERIFY(!view.findChild<QLabel *>("stTreeSearchNone")->isVisible());

    // Esc in the tree does the same.
    view.setTreeSearch("opening");
    QVERIFY(view.treeSearching());
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_Escape);
    QVERIFY(!view.treeSearching());
    QVERIFY(field->text().isEmpty());
}

void ShowTreeSearch_Test::aMatchShowsWhatItHolds()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(s.production, Numbering::ShowPartIteration));   // songs
    const quint32 other = st->addCueList(s.production, "Act Two", ListMode::Tracking);
    const quint32 reprise = st->addCueNumbered(other, "2.0.1", "Reprise");
    st->addCueNumbered(other, "2.0.2", "Blackout");
    st->addCueNumbered(other, "3.0.1", "Bows");
    Section song;
    QVERIFY(st->sectionOfCue(reprise, &song));
    QVERIFY(st->setSectionName(other, song, "Firework"));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->collapseAll();

    // A list by its name: open on its cues, which are not matches themselves.
    view.setTreeSearch("act one");
    QCOMPARE(matches(view).size(), 1);
    QTreeWidgetItem *list = view.treeSearchMatches().first();
    QVERIFY(list->isExpanded());
    QStringList rows = shown(tree);
    QVERIFY2(anyStartsWith(rows, "1.0.1") && anyStartsWith(rows, "1.0.2"), qPrintable(rows.join("|")));
    QVERIFY(!anyStartsWith(rows, "2.0.1"));
    for (int i = 0; i < list->childCount(); ++i)
        QCOMPARE(list->child(i)->data(0, ShowTreeView::SearchMarkRole).toInt(), 0);

    // A song by its name: its cues, not the next song's.
    view.setTreeSearch("firework");
    QCOMPARE(matches(view).size(), 1);
    QCOMPARE(view.treeSearchMatches().first()->data(0, ShowTreeView::KindRole).toInt(),
             int(ShowTreeView::SectionNode));
    QVERIFY(view.treeSearchMatches().first()->isExpanded());
    rows = shown(tree);
    QVERIFY2(anyStartsWith(rows, "2.0.1") && anyStartsWith(rows, "2.0.2"), qPrintable(rows.join("|")));
    QVERIFY(!anyStartsWith(rows, "3.0.1"));
    QVERIFY(!anyStartsWith(rows, "1.0.1"));

    // A cue by its name: its layers are there to open, and it stays shut.
    view.setTreeSearch("ahhs");
    QCOMPARE(matches(view).size(), 1);
    QTreeWidgetItem *cue = view.treeSearchMatches().first();
    QVERIFY(cue->childCount() > 0);
    QVERIFY(!cue->isExpanded());
    for (int i = 0; i < cue->childCount(); ++i)
        QVERIFY(!cue->child(i)->isHidden());

    // The production holds everything: its name alone doesn't list it all.
    view.setTreeSearch("main show");
    QVERIFY(!anyStartsWith(shown(tree), "1.0.1"));
}

void ShowTreeSearch_Test::clearingStaysOnTheSelection()
{
    const Show s = SHOW();
    ShowTreeController *st = m_doc->showTree();
    quint32 wanted = invalidId();
    for (int i = 1; i <= 120; ++i)
    {
        const quint32 id = st->addCueNumbered(s.list, QString("5.0.%1").arg(i), QString("Bar %1").arg(i));
        if (i == 100)
            wanted = id;
    }
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    view.setTreeSearch("bar 100");
    QCOMPARE(matches(view).size(), 1);
    QVERIFY(view.treeSearchOpen());
    QCOMPARE(view.currentCueId(), wanted);

    view.treeSearchField()->clear();                  // the clear button
    QVERIFY(!view.treeSearching());
    QCOMPARE(view.currentCueId(), wanted);
    QCoreApplication::processEvents();
    QTreeWidgetItem *cur = tree->currentItem();
    QVERIFY(cur != nullptr && cur->isSelected());
    QVERIFY(tree->viewport()->rect().contains(tree->visualItemRect(cur).center()));
}

void ShowTreeSearch_Test::noMatchSays()
{
    SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setTreeSearch("Qwerty");
    QLabel *none = view.findChild<QLabel *>("stTreeSearchNone");
    QVERIFY(none != nullptr);
    QVERIFY(none->isVisible());
    QCOMPARE(none->text(), QString("No match for 'Qwerty'"));
    QVERIFY(!view.treeSearchOpen());                  // Return with nothing: nothing
    view.setTreeSearch("Opening");
    QVERIFY(!none->isVisible());
}

void ShowTreeSearch_Test::aRebuildKeepsTheSearch()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setTreeSearch("ahhs");
    QCOMPARE(matches(view).size(), 1);
    view.buildTree();
    QVERIFY(view.treeSearching());
    QCOMPARE(matches(view).size(), 1);
    QVERIFY(!anyStartsWith(shown(view.tree()), "1.0.1"));
    // A cue added elsewhere: the search narrows the new tree too.
    m_doc->showTree()->addCueNumbered(s.list, "1.0.3", "More ahhs");
    view.buildTree();
    QCOMPARE(matches(view).size(), 2);
    view.clearTreeSearch();
    QVERIFY(anyStartsWith(shown(view.tree()), "1.0.1"));
}

void ShowTreeSearch_Test::worksInOperateAndChangesNothing()
{
    const Show s = SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    m_doc->setMode(Doc::Operate);
    m_doc->resetModified();
    ShowTreeController *st = m_doc->showTree();
    int functions = m_doc->functions().size();
    QLineEdit *field = view.treeSearchField();
    QVERIFY(field->isEnabled());
    field->setFocus();
    QTest::keyClicks(field, "ahhs");
    QTRY_COMPARE(view.treeSearchMatches().size(), 1);
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(view.currentCueId(), s.c2);
    QCOMPARE(st->runningCue(s.list), invalidId());
    QCOMPARE(m_doc->masterTimer()->runningFunctions(), 0);   // Operate: a selection plays nothing
    QVERIFY(!st->canUndo());
    QCOMPARE(m_doc->functions().size(), functions);
    QVERIFY(!m_doc->isModified());
    QTest::keyClick(view.tree(), Qt::Key_Escape);
    QVERIFY(!view.treeSearching());
}

void ShowTreeSearch_Test::findGoesToTheSearchFromTheTree()
{
    SHOW();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->setFocus();
    QTRY_VERIFY(view.tree()->hasFocus());
    QTest::keySequence(&view, QKeySequence::Find);
    QTRY_VERIFY(view.treeSearchField()->hasFocus());
    // From the Library, its own filter.
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    QVERIFY(filter != nullptr);
    view.library()->setFocus();
    QTRY_VERIFY(view.library()->hasFocus());
    QTest::keySequence(&view, QKeySequence::Find);
    QTRY_VERIFY(filter->hasFocus());
}

void ShowTreeSearch_Test::aBigShowFiltersFast()
{
    ShowTreeController *st = m_doc->showTree();
    const QList<quint32> ids = fixtureIds(m_doc);
    FixtureGroup *usts = group(m_doc, "USTs", { ids[0] });
    FixtureGroup *towers = group(m_doc, "Towers", { ids[1] });
    QLCPalette *breathe = palette(m_doc, "Breathe", 120);
    const quint32 list = st->addCueList(st->addProduction("Big"), "Long", ListMode::Tracking);
    for (int i = 1; i <= 500; ++i)
    {
        const quint32 c = st->addCueNumbered(list, QString("%1.0.%2").arg(i / 50 + 1).arg(i), QString("Cue %1").arg(i));
        Target t;
        t.groups << (i % 7 == 0 ? usts : towers)->id();
        st->setLayerLook(c, st->addLayer(c, t), st->lookForPalette(breathe->id()));
    }
    st->clearUndo();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QElapsedTimer t;
    int worst = 0;
    for (const QString &q : { QString("cue 4"), QString("usts"), QString("3.0.1"), QString("breathe"), QString("zzz"), QString() })
    {
        t.start();
        view.setTreeSearch(q);
        worst = qMax(worst, int(t.elapsed()));
    }
    qInfo().noquote() << "[SEARCH] 500 cues, worst filter ms:" << worst;
    QVERIFY2(worst < 100, qPrintable(QString::number(worst)));
    view.setTreeSearch("usts");
    QCOMPARE(view.treeSearchMatches().size(), 71);     // every 7th of 500
    QVERIFY(!m_doc->showTree()->canUndo());
}

/* The cue numbers in view, top to bottom: rows not hidden, all open above them. */
static QStringList cuesInView(ShowTreeView &view)
{
    QStringList out;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && !view.tree()->visualItemRect(*it).isEmpty())
            out << (*it)->text(0).section(QLatin1Char(' '), 0, 0);
    return out;
}

#define NEEDSWORK_VIEW() \
    ShowTreeController *st = m_doc->showTree(); \
    ShowTreeView view(nullptr, m_doc); \
    view.resize(1440, 900); \
    view.show(); \
    QVERIFY(QTest::qWaitForWindowExposed(&view)); \
    QToolButton *filter = view.findChild<QToolButton *>("stNeedsWorkFilter"); \
    QWidget *bar = view.findChild<QWidget *>("stNeedsWorkBar"); \
    QLabel *label = view.findChild<QLabel *>("stNeedsWorkLabel"); \
    QVERIFY(filter != nullptr && bar != nullptr && label != nullptr)

void ShowTreeSearch_Test::needsWorkListsOnlyTaggedCues()
{
    const Show s = SHOW();
    const quint32 other = m_doc->showTree()->addCueList(s.production, "Act Two", ListMode::Tracking);
    m_doc->showTree()->addCueNumbered(other, "2.0.1", "Opener");
    NEEDSWORK_VIEW();
    const QStringList all = cuesInView(view);
    QCOMPARE(all.size(), 4);
    QVERIFY(st->setCuesNeedsWork({ s.c2, s.c3 }, true));
    QVERIFY2(filter->text().contains("2"), qPrintable(filter->text()));
    QVERIFY(!bar->isVisible());
    const int steps = st->undoText().size();
    m_doc->resetModified();

    QTest::mouseClick(filter, Qt::LeftButton);
    QStringList now = cuesInView(view);
    now.sort();
    QCOMPARE(now, QStringList({ "0.0.11", "1.0.2" }));
    const QStringList rows = shown(view.tree());
    QVERIFY(anyStartsWith(rows, "Act One"));           // where they live stays
    QVERIFY(!anyStartsWith(rows, "Act Two"));          // nothing to do in it
    QVERIFY(bar->isVisible());
    QVERIFY2(label->text().contains("2 left"), qPrintable(label->text()));
    QVERIFY(!m_doc->isModified());                     // it only looks
    QCOMPARE(int(st->undoText().size()), steps);

    QTest::mouseClick(view.findChild<QToolButton *>("stNeedsWorkShowAll"), Qt::LeftButton);
    QCOMPARE(cuesInView(view), all);
    QVERIFY(!bar->isVisible());
    QVERIFY(!filter->isChecked());
}

void ShowTreeSearch_Test::aClearedCueStaysUntilTheFilterGoesOff()
{
    const Show s = SHOW();
    NEEDSWORK_VIEW();
    QVERIFY(st->setCuesNeedsWork({ s.c1, s.c2 }, true));
    filter->click();
    const QStringList both = cuesInView(view);
    QCOMPARE(both.size(), 2);
    QVERIFY(view.selectNode(s.c1));
    QVERIFY(st->setCuesNeedsWork({ s.c1 }, false));
    QCOMPARE(cuesInView(view), both);
    QCOMPARE(view.currentCueId(), s.c1);
    QVERIFY2(label->text().contains("1 left"), qPrintable(label->text()));
    QVERIFY(st->setCuesNeedsWork({ s.c2 }, false));    // the last one: still there, still said
    QCOMPARE(cuesInView(view), both);
    QVERIFY2(label->text().contains("none left"), qPrintable(label->text()));
    QVERIFY(filter->isEnabled());                      // the way out
    QVERIFY(st->undo());
    filter->click();
    filter->click();
    QCOMPARE(cuesInView(view), QStringList({ "1.0.2" }));
}

void ShowTreeSearch_Test::aTaggedSubCueOpensItsCue()
{
    const Show s = SHOW();
    m_doc->showTree()->addSubCue(s.c1, "First");
    const quint32 sub = m_doc->showTree()->addSubCue(s.c1, "Flash");
    NEEDSWORK_VIEW();
    QVERIFY(st->setCuesNeedsWork({ sub }, true));
    filter->click();
    QCOMPARE(cuesInView(view).size(), 2);              // its cue, as where it is, and itself
    QVERIFY(view.selectNode(s.c1));
    view.needsWorkMove(1);
    QCOMPARE(view.currentCueId(), sub);
}

void ShowTreeSearch_Test::needsWorkStepsThroughTheCues()
{
    const Show s = SHOW();
    NEEDSWORK_VIEW();
    QVERIFY(st->setCuesNeedsWork({ s.c1, s.c2 }, true));
    filter->click();
    QToolButton *next = view.findChild<QToolButton *>("stNeedsWorkNext");
    QToolButton *previous = view.findChild<QToolButton *>("stNeedsWorkPrevious");
    QVERIFY(view.selectNode(s.c1));
    next->click();
    QCOMPARE(view.currentCueId(), s.c2);
    next->click();                                     // round the end
    QCOMPARE(view.currentCueId(), s.c1);
    previous->click();
    QCOMPARE(view.currentCueId(), s.c2);
    // From a layer of a cue: its neighbours, not the cue itself.
    QVERIFY(view.selectNode(s.ustsLayer, s.c2));
    previous->click();
    QCOMPARE(view.currentCueId(), s.c1);
    // One cleared is passed over.
    QVERIFY(st->setCuesNeedsWork({ s.c2 }, false));
    next->click();
    QCOMPARE(view.currentCueId(), s.c1);
    QCOMPARE(st->runningCue(s.list), invalidId());
}

void ShowTreeSearch_Test::needsWorkAndASearchTogether()
{
    const Show s = SHOW();
    NEEDSWORK_VIEW();
    QVERIFY(st->setCuesNeedsWork({ s.c1, s.c2 }, true));
    filter->click();
    view.setTreeSearch("ahhs");
    QCOMPARE(cuesInView(view), QStringList({ "1.0.2" }));
    QCOMPARE(matches(view).size(), 1);
    view.setTreeSearch("finale");                      // there, but not tagged
    QVERIFY(cuesInView(view).isEmpty());
    QVERIFY(matches(view).isEmpty());
    QVERIFY(view.findChild<QLabel *>("stTreeSearchNone")->isVisible());
    view.setTreeSearch("act one");                     // a list by name: its tagged cues
    QCOMPARE(cuesInView(view).size(), 2);
    view.treeSearchField()->setFocus();
    QTest::keyClick(view.treeSearchField(), Qt::Key_Escape);
    QVERIFY(view.treeSearchField()->text().isEmpty());
    QVERIFY(view.isNeedsWorkOnly());
    QCOMPARE(cuesInView(view).size(), 2);
    QTest::keyClick(view.tree(), Qt::Key_Escape);      // Esc backs out of other things: not of this
    QVERIFY(view.isNeedsWorkOnly());
    filter->click();
    QCOMPARE(cuesInView(view).size(), 3);
}

void ShowTreeSearch_Test::aCueSelectedFromElsewhereIsInView()
{
    const Show s = SHOW();
    NEEDSWORK_VIEW();
    QVERIFY(st->setCuesNeedsWork({ s.c2 }, true));
    QVERIFY(view.selectNode(s.c1));
    filter->click();
    QCOMPARE(cuesInView(view), QStringList({ "1.0.2" }));      // not what happened to be selected
    view.buildTree();
    QCOMPARE(cuesInView(view), QStringList({ "1.0.2" }));
    const quint32 added = st->addCueNumbered(s.list, "1.0.5", "New one");
    QVERIFY(view.selectNode(added));
    QVERIFY2(cuesInView(view).contains("1.0.5"), qPrintable(cuesInView(view).join("|")));
    QVERIFY(!cuesInView(view).contains("1.0.1"));
    view.buildTree();
    QVERIFY(cuesInView(view).contains("1.0.5"));
}

void ShowTreeSearch_Test::needsWorkWithNoneAndInAnotherShow()
{
    const Show s = SHOW();
    NEEDSWORK_VIEW();
    QVERIFY(!filter->isEnabled());
    QVERIFY2(filter->toolTip().contains("Tick Needs work"), qPrintable(filter->toolTip()));
    QVERIFY(st->setCuesNeedsWork({ s.c2 }, true));
    QVERIFY(filter->isEnabled());
    filter->click();
    QVERIFY(view.isNeedsWorkOnly());
    m_doc->clearContents();
    QVERIFY(!view.isNeedsWorkOnly());
    QVERIFY(!bar->isVisible());
}

void ShowTreeSearch_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(dir);
    const Show s = SHOW();
    Q_UNUSED(s)
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        view.resize(sz);
        QTest::qWait(250);
        const QString tag = QString("%1x%2").arg(sz.width()).arg(sz.height());
        view.clearTreeSearch();
        QTest::qWait(100);
        QVERIFY(view.grab().save(QDir(dir).filePath("search-empty-" + tag + ".png")));
        view.setTreeSearch("1.0.");
        view.treeSearchMove(1);
        QTest::qWait(100);
        QVERIFY(view.grab().save(QDir(dir).filePath("search-cues-" + tag + ".png")));
        view.setTreeSearch("usts");
        QTest::qWait(100);
        QVERIFY(view.grab().save(QDir(dir).filePath("search-layers-" + tag + ".png")));
        view.setTreeSearch("Qwerty");
        QTest::qWait(100);
        QVERIFY(view.grab().save(QDir(dir).filePath("search-none-" + tag + ".png")));
        view.clearTreeSearch();
        m_doc->showTree()->setCuesNeedsWork({ s.c2, s.c3 }, true);
        QTest::qWait(100);
        QVERIFY(view.grab().save(QDir(dir).filePath("needswork-off-" + tag + ".png")));
        view.setNeedsWorkOnly(true);
        view.selectNode(s.c2);
        QTest::qWait(100);
        QVERIFY(view.grab().save(QDir(dir).filePath("needswork-on-" + tag + ".png")));
        view.setNeedsWorkOnly(false);
        // The field fits at the smallest size.
        QVERIFY(view.treeSearchField()->geometry().right() <= view.tree()->parentWidget()->width());
        view.clearTreeSearch();
    }
}

QTEST_MAIN(ShowTreeSearch_Test)
