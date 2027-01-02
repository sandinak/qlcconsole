/*
  Q Light Controller Plus
  showtreeview_test.cpp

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

#include <QFormLayout>
#include <QProxyStyle>
#include <QScrollArea>
#include <QGridLayout>
#include "../common/fixtureeditor.h"
#include <QPainter>
#include <QDir>
#include <QTreeWidgetItemIterator>
#include <QDoubleSpinBox>
#include <QMenu>
#include <QTimer>
#include <QDialog>
#include <QSettings>
#include <QApplication>
#include <QRadioButton>
#include <QDataStream>
#include <QTreeWidget>
#include <QDropEvent>
#include <QSignalSpy>
#include <QComboBox>
#include <QLineEdit>
#include <QShortcut>
#include <QLabel>
#include <QCheckBox>
#include <QToolTip>
#include <QHelpEvent>
#include <QWheelEvent>
#include <QToolButton>
#include <QFormLayout>
#include <QTabBar>
#include <QToolBar>
#include <QSplitter>
#include <QHeaderView>
#include <QScrollBar>
#include <QTextBrowser>
#include <QTabWidget>
#include <QListWidget>
#include <QToolButton>
#include <QMimeData>
#include <QXmlStreamReader>
#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "../../../engine/test/common/stdprelude.h"
#include "commandterminal.h"
#include "fadeshape.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "programmercontroller.h"
#include "boardcueedit.h"
#include "encoderbank.h"
#include "controlmap.h"
#include "universe.h"
#include "programmingmanager.h"
#include "workbench.h"
#include "treecuestack.h"
#undef protected
#undef private
#ifdef QLC_AI_ASSIST
#include "heldmodel.h"
#include "aiassist.h"
#endif
#include "functionliveeditdialog.h"
#include "fadetimespin.h"
#include "effectrunsmenu.h"
#include "effectscriptrunner.h"
#include "effectpresetcache.h"
#include "functionmanager.h"
#include "chasereditor.h"
#include "noteedit.h"
#include <QInputDialog>
#include <QWidgetAction>
#include <QPointer>
#include <QSpinBox>
#include <QMessageBox>
#include <QPushButton>
#include <QScopeGuard>
#include <QBuffer>
#include <QStackedWidget>
#include <QRegularExpression>
#include <QStyleOptionToolButton>

#include <QTemporaryDir>
#include <memory>
#include "showembedding.h"
#include "fixturemanager.h"
#include "showtreecontroller.h"
#include "showcontrol.h"
#include "blindstyle.h"
#include "onview.h"
#include "timecodesource.h"
#include "paletteops.h"
#include "virtualconsole.h"
#include "vcbutton.h"
#include "vccuelist.h"
#include "vcspeeddial.h"
#include "vcspeeddialfunction.h"
#include "vcclock.h"
#include "showconverter.h"
#include "importsheet.h"
#include "programmingoutline.h"
#include "sceneeditor.h"
#include "efxeditor.h"
#include "efx.h"
#include "vcframe.h"
#include "inputoutputmap.h"
#include "chaseraction.h"
#include "functionstreewidget.h"
#include "fixturegroupsource.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "qlcfixturehead.h"
#include "qlcchannel.h"
#include "qlcfixturemode.h"
#include "itemicons.h"
#include "valuenudge.h"
#include "statecolours.h"
#include "showtreeview.h"
#include "layersfold.h"
#include "shownotespane.h"
#include "showfeatures.h"
#include "fieldrow.h"
#include "showlevel.h"
#include "morefold.h"
#include <QColorDialog>
#include "stagecolourpicker.h"
#include "callingscriptview.h"
#include "showcontrollistener.h"
#include "moveinblackbutton.h"
#include "programmercontroller.h"
#include "linespreadpreview.h"
#include "lineplanview.h"
#include "lineformation.h"
#include "monitorproperties.h"
#include "blockingview.h"
#include "stagetarget.h"
#include "measurementunits.h"
#include "shadowcast.h"
#include "scenery.h"
#include "targettracksview.h"
#include "contextmenus.h"
#include "qlcphysical.h"
#include "lookeditor.h"
#include "effectbrowser.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "fixturegroup.h"
#include "outputrulekeeper.h"
#include "qlcpalette.h"
#include "effectrows.h"
#include "effecttyped.h"
#include "effectrowsboard.h"
#include <QElapsedTimer>
#include "effectruns.h"
#include "effectparamslider.h"
#include "collection.h"
#include "chaserstep.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

#include "timecodecues.h"
#include "cuerunner.h"
#include "timelinecues.h"
#include "show.h"
#include "timecodesource.h"
#include "showtreeview_test.h"
#include "../common/cuetabs.h"
#include "../common/dragpos.h"

using namespace ShowTree;

/* The Show Tree tab (docs/design/SHOW_TREE_DESIGN.md §6): the tree, the layer rows with
   inherited values greyed and their source, drops and their hints, one-off
   values in Recent, undo, the Library filter, import. Offscreen. */

void ShowTreeView_Test::init()
{
    ShowTreeView::forgetCueTab();     // each test starts on Edit, whatever the last left
    // ...with the layers folded to their line, as on a computer that never opened it.
    QSettings().remove("showtree/layersOpen/page");
    QSettings().remove("showtree/layersOpen/workbench");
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
}

void ShowTreeView_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    delete m_doc;
    m_doc = nullptr;
}

quint32 ShowTreeView_Test::dimmer(int level, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Dimmer, m_doc);
    p->setName(name);
    p->setValue(level);
    m_doc->addPalette(p);
    return p->id();
}

quint32 ShowTreeView_Test::colour(const QColor &c, const QString &name)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
    p->setName(name);
    p->setValue(QLCPalette::colorToString(c, QColor(Qt::black)));
    m_doc->addPalette(p);
    return p->id();
}

FixtureGroup *ShowTreeView_Test::group(const QString &name, int from, int count)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (int i = from; i < from + count; ++i)
        g->assignFixture(m_fixtures[i]);
    return g;
}

static QStringList treeText(QTreeWidget *tree)
{
    QStringList out;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        int depth = 0;
        for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
            ++depth;
        QString line = QString(depth * 2, QLatin1Char(' ')) + (*it)->text(0);
        // The info column as it reads, each flag column by its header (Q104).
        QStringList cols;
        // The Looks column (A) and the times have their own tests: the one
        // repeats the layer's looks, the others are on every cue.
        for (int c = 1; c < tree->columnCount(); ++c)
            if (c != ShowTreeView::LooksCol && c != ShowTreeView::FadeInCol && c != ShowTreeView::HoldCol
                && c != ShowTreeView::FadeOutCol && !(*it)->text(c).isEmpty())
                cols << (c == ShowTreeView::InfoCol ? (*it)->text(c)
                                                    : tree->headerItem()->text(c) + " " + (*it)->text(c));
        if (!cols.isEmpty())
            line += QStringLiteral(" [%1]").arg(cols.join(", "));
        out << line;
    }
    return out;
}

static QString rowFor(const QStringList &rows, const QString &label)
{
    for (const QString &r : rows)
        if (r.startsWith(label + " |"))
            return r;
    return QString();
}

void ShowTreeView_Test::aThemeChangeBuildsTheTreeOnce()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main", ListMode::Tracking);
    st->addCue(list, -1, "One");
    ShowTreeView view(nullptr, m_doc);
    QTest::qWait(50);
    const QStringList text = treeText(view.tree());
    // buildTree() patches the rows (no model reset): its own count.
    const int before = view.m_buildCount;
    for (int change = 1; change <= 2; ++change)
    {
        for (QEvent::Type type : { QEvent::PaletteChange, QEvent::StyleChange, QEvent::PaletteChange })
        {
            QEvent e(type);
            QCoreApplication::sendEvent(&view, &e);
        }
        QTest::qWait(50);
        QCOMPARE(view.m_buildCount - before, change);
    }
    QCOMPARE(treeText(view.tree()), text);
}

void ShowTreeView_Test::theTreeShowsProductionsListsCuesAndLayers()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("DanceHysteria");
    const quint32 list = st->addCueList(prod, "01-Everybody Scream", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "PreCurtain");
    Target t;
    t.groups << towers->id();
    st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    const QStringList text = treeText(view.tree());
    // The only production (Q75): current as it was made, GO plays its one
    // list, and neither "current" nor "main" is shown -- nothing to choose.
    QCOMPARE(st->currentProduction(), prod);
    QCOMPARE(text, QStringList({ QString::fromUtf8("DanceHysteria"),
                                 QString::fromUtf8("  01-Everybody Scream [M B]"),
                                 "    1.0.0 PreCurtain", "      Towers" }));
    auto switcherShown = [&view]() {
        QComboBox *combo = view.findChild<QComboBox *>("stProduction");
        return combo != nullptr && combo->isVisibleTo(&view);
    };
    QVERIFY(!switcherShown());
    // A second production brings current, main and the switcher back.
    const quint32 prod2 = st->addProduction("Spring");
    st->addCueList(prod2, "Opener", ListMode::Tracking);
    QVERIFY(treeText(view.tree()).contains(QString::fromUtf8("DanceHysteria [\u25B6 current]")));
    QVERIFY(treeText(view.tree()).contains(QString::fromUtf8("  01-Everybody Scream [main, M B]")));
    QVERIFY(switcherShown());
    QVERIFY(st->removeProduction(prod2));
    QVERIFY(!switcherShown());

    // An edit elsewhere shows at once.
    st->addCue(list, 0, "Verse");
    QVERIFY(treeText(view.tree()).contains("    1.0.1 Verse"));

    QVERIFY(view.selectNode(c1));
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    QCOMPARE(view.currentCueId(), c1);
}

void ShowTreeView_Test::levelButtonsFoldAShowToItsSongs()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "Show", ListMode::Tracking);
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    st->renameNode(st->addSection(list, "Entrance"), "In");
    const quint32 a = st->addCue(list, 1, "A");
    st->renameNode(st->addSection(list, "Finale"), "Out");
    const quint32 b = st->addCue(list, 3, "B");
    Target t;
    st->addLayer(a, t);

    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 600);
    view.show();
    QTreeWidget *tree = view.tree();
    auto find = [tree](int kind, const QString &name) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind && (*it)->text(0).contains(name))
                return *it;
        return nullptr;
    };
    QTreeWidgetItem *show = find(ShowTreeView::ListNode, "Show");
    QTreeWidgetItem *prodRow = find(ShowTreeView::ProductionNode, "Dance");
    QTreeWidgetItem *song = find(ShowTreeView::SectionNode, "Entrance");
    QTreeWidgetItem *cueA = find(ShowTreeView::CueNode, "A");
    QTreeWidgetItem *cueB = find(ShowTreeView::CueNode, "B");
    QVERIFY(show && prodRow && song && cueA && cueB);
    auto shown = [](QTreeWidgetItem *item) {
        for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
            if (!p->isExpanded())
                return false;
        return true;
    };
    // The buttons are on Production and Show rows only, never a cue's.
    tree->setCurrentItem(show);
    QVERIFY(!view.levelButtonRect(show, 0).isEmpty() && !view.levelButtonRect(show, 1).isEmpty());
    QVERIFY(!view.levelButtonRect(prodRow, 0).isEmpty());
    QVERIFY(view.levelButtonRect(cueA, 0).isEmpty() && view.levelButtonRect(cueA, 1).isEmpty());
    QVERIFY(view.levelButtonRect(song, 0).isEmpty());
    // A click on the button folds it, as the mouse would.
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, view.levelButtonRect(show, 0).center());
    QVERIFY(shown(song) && !shown(cueA));
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, view.levelButtonRect(show, 1).center());
    QVERIFY(shown(cueA));
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
        if (!shotDir.isEmpty())
            view.grab().save(shotDir + "/level-buttons.png");
    }

    view.foldLevel(show, false);
    QVERIFY(shown(song));
    QVERIFY(!shown(cueA) && !shown(cueB));
    view.foldLevel(show, true);
    QVERIFY(shown(cueA) && shown(cueB));
    // The Production fold: its Show stays open, the songs show, cues fold.
    view.foldLevel(prodRow, false);
    QVERIFY(prodRow->isExpanded() && show->isExpanded() && shown(song) && !shown(cueA));

    // The selected cue stays reachable after a fold.
    view.foldLevel(prodRow, true);
    tree->setCurrentItem(cueA);
    view.foldLevel(show, false);
    QVERIFY(shown(cueA));
    QVERIFY(!shown(cueB));
    QVERIFY(tree->visualItemRect(cueA).isValid());

    view.foldLevel(show, true);
    QVERIFY(shown(cueB));
    Q_UNUSED(b);
}

void ShowTreeView_Test::inspectorCheckBoxesExplainThemselves()
{
    ShowTreeView view(nullptr, m_doc);
    int seen = 0;
    for (QCheckBox *box : view.findChildren<QCheckBox *>())
    {
        const QString name = box->objectName();
        if (!name.startsWith("stCue") && !name.startsWith("stList") && !name.startsWith("stHit")
            && !name.startsWith("stLayer"))
            continue;
        ++seen;
        QVERIFY2(!box->toolTip().isEmpty(), qPrintable(name + ": no tooltip"));
        QVERIFY2(box->toolTip().length() < 200, qPrintable(name + ": tooltip too long"));
    }
    QVERIFY(seen >= 8);
    QCheckBox *base = view.findChild<QCheckBox *>("stCueBase");
    QVERIFY(base != nullptr);
    QVERIFY(base->toolTip().contains("release", Qt::CaseInsensitive));
}

void ShowTreeView_Test::cueInspectorNeverScrollsSideways()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "Opening", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Entrance");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cue));
    QApplication::processEvents();
    QScrollArea *scroll = qobject_cast<QScrollArea *>(view.m_cuePage);
    QVERIFY(scroll != nullptr);
    QVERIFY2(scroll->widget()->minimumSizeHint().width() <= scroll->viewport()->width(),
             qPrintable(QString("the cue page needs %1 px, has %2")
                        .arg(scroll->widget()->minimumSizeHint().width()).arg(scroll->viewport()->width())));
    QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
}

void ShowTreeView_Test::formLabelsFollowTheirFieldsTooltip()
{
    ShowTreeView view(nullptr, m_doc);
    QFormLayout *form = view.m_cueForm;
    QWidget *field = nullptr, *label = nullptr;
    for (int r = 0; r < form->rowCount() && field == nullptr; ++r)
    {
        QLayoutItem *lab = form->itemAt(r, QFormLayout::LabelRole);
        QLayoutItem *fld = form->itemAt(r, QFormLayout::FieldRole);
        if (lab && lab->widget() && fld && fld->widget() && !fld->widget()->toolTip().isEmpty()
            && !qobject_cast<QCheckBox *>(fld->widget()))
        {
            field = fld->widget();
            label = lab->widget();
        }
    }
    QVERIFY(field != nullptr);
    QCOMPARE(label->toolTip(), field->toolTip());
    field->setToolTip("Blocked: no calls to run");
    QCOMPARE(label->toolTip(), QString("Blocked: no calls to run"));
}

void ShowTreeView_Test::levelButtonsNeverCoverTheFlags()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "Show", ListMode::Tracking);
    st->addCue(list, -1, "A");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QTest::qWait(50);
    QTreeWidget *tree = view.tree();
    QTreeWidgetItem *show = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::ListNode)
            show = *it;
    QVERIFY(show != nullptr);
    // Flags and badges in every column beside the name.
    for (int col = 1; col < tree->columnCount(); ++col)
        show->setText(col, "B");
    tree->setCurrentItem(show);
    QTest::mouseMove(tree->viewport(), tree->visualItemRect(show).center());
    QApplication::processEvents();
    const QRect button = view.levelButtonRect(show, 0).united(view.levelButtonRect(show, 1));
    QVERIFY(!button.isEmpty());
    for (int col = 1; col < tree->columnCount(); ++col)
    {
        if (tree->isColumnHidden(col))
            continue;
        const QRect cell = tree->visualRect(tree->indexFromItem(show, col));
        QVERIFY2(!cell.intersects(button), qPrintable(QString("column %1").arg(col)));
    }
    // The name keeps clear of them too.
    QVERIFY(tree->visualItemRect(show).right() >= button.right());
}

void ShowTreeView_Test::shotsHoveredShowRowAndTooltip()
{
    const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
    if (shotDir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "01-Opening Number", ListMode::Tracking);
    st->addCue(list, -1, "Curtain");
    st->addCue(list, -1, "Entrance");
    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &size : sizes)
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(size);
        view.show();
        QTest::qWait(50);
        QTreeWidget *tree = view.tree();
        QTreeWidgetItem *show = nullptr, *cue = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
        {
            const int kind = (*it)->data(0, ShowTreeView::KindRole).toInt();
            if (kind == ShowTreeView::ListNode)
                show = *it;
            else if (kind == ShowTreeView::CueNode && cue == nullptr)
                cue = *it;
        }
        QVERIFY(show && cue);
        const QString tag = QString("%1x%2").arg(size.width()).arg(size.height());
        tree->setCurrentItem(show);
        QTest::mouseMove(tree->viewport(), tree->visualItemRect(show).center());
        QApplication::processEvents();
        view.grab().save(shotDir + "/show-row-hover-" + tag + ".png");
        {
            // A button's tooltip showing.
            const QRect songs = view.levelButtonRect(show, 0);
            if (!songs.isEmpty())
            {
                const QPoint at = songs.center();
                QHelpEvent help(QEvent::ToolTip, at, tree->viewport()->mapToGlobal(at));
                QApplication::sendEvent(tree->viewport(), &help);
                QApplication::processEvents();
                view.grab().save(shotDir + "/show-row-button-tooltip-" + tag + ".png");
                for (QWidget *w : QApplication::topLevelWidgets())
                    if (w->isVisible() && QLatin1String(w->metaObject()->className()) == QLatin1String("QTipLabel"))
                        w->grab().save(shotDir + "/show-row-button-tip-" + tag + ".png");
                QToolTip::hideText();
            }
        }
        tree->setCurrentItem(cue);
        QApplication::processEvents();
        QCheckBox *base = view.findChild<QCheckBox *>("stCueBase");
        QVERIFY(base != nullptr);
        QHelpEvent help(QEvent::ToolTip, QPoint(10, base->height() / 2), base->mapToGlobal(QPoint(10, base->height() / 2)));
        QApplication::sendEvent(base, &help);
        QApplication::processEvents();
        view.grab().save(shotDir + "/cue-inspector-" + tag + ".png");
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible() && QLatin1String(w->metaObject()->className()) == QLatin1String("QTipLabel"))
                w->grab().save(shotDir + "/base-cue-tooltip-" + tag + ".png");
        QToolTip::hideText();
    }
}

void ShowTreeView_Test::newHereMakesTheNextThing()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    // The new row is renaming in place: type a name and commit it.
    auto name = [&](const QString &text) {
        QVERIFY(view.isRenaming());
        QTreeWidgetItem *editing = view.tree()->currentItem();
        view.tree()->closePersistentEditor(editing, 0);
        editing->setText(0, text);
        QVERIFY(!view.isRenaming());
        QCoreApplication::processEvents();      // the rename lands after the editor
    };

    // Nothing yet: a production. One step (the name is another).
    view.tree()->setFocus();
    QCOMPARE(view.newHereLabel(), QString("New Production"));
    quint32 prod = view.newHere();
    QVERIFY(st->production(prod) != nullptr);
    QCOMPARE(view.currentKind(), ShowTreeView::ProductionNode);
    name("Gig");
    QCOMPARE(st->production(prod)->name, QString("Gig"));
    view.slotUndo();
    QCOMPARE(st->production(prod)->name, QString("Show"));
    view.slotUndo();
    QVERIFY(st->productions().isEmpty());
    prod = view.newHere();
    name("Gig");

    // A production: a cue list in it (also with nothing selected).
    QCOMPARE(view.newHereLabel(), QString("New Cue List in Gig"));
    view.tree()->setCurrentItem(nullptr);
    QCOMPARE(view.newHereLabel(), QString("New Cue List in Gig"));
    QVERIFY(view.selectNode(prod));
    const quint32 list = view.newHere();
    QVERIFY(st->cueList(list) != nullptr);
    QCOMPARE(st->cueList(list)->mode, ListMode::Tracking);
    QCOMPARE(view.currentKind(), ShowTreeView::ListNode);
    name("01-Opener");

    // A cue list: a cue at its end.
    QCOMPARE(view.newHereLabel(), QString("New Cue in 01-Opener"));
    const quint32 c1 = view.newHere();
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    QCOMPARE(view.currentId(), c1);
    name("Preset");
    QCOMPARE(st->cue(c1)->name, QString("Preset"));
    const CueList *l = st->cueList(list);
    QCOMPARE(st->cueNumber(*l, 0), QString("1.0.0"));

    // A cue: the next cue after it, numbered as + Cue numbers it.
    QCOMPARE(view.newHereLabel(), QString("New Cue After 1.0.0"));
    const quint32 c2 = view.newHere();
    l = st->cueList(list);
    QCOMPARE(l->indexOf(c2), 1);
    QCOMPARE(st->cueNumber(*l, 1), QString("1.0.1"));
    name("Walk-in");
    // Back on the first: between them, as + Cue makes one there.
    QVERIFY(view.selectNode(c1));
    const quint32 between = view.newHere();
    l = st->cueList(list);
    QCOMPARE(l->indexOf(between), 1);
    QCOMPARE(l->indexOf(c2), 2);
    const QString betweenNumber = st->cueNumber(*l, 1);
    QVERIFY(betweenNumber != "1.0.0" && betweenNumber != "1.0.1");
    name("Point");
    view.slotUndo();
    view.slotUndo();                            // the cue, one step
    QVERIFY(st->cue(between) == nullptr);
    QCOMPARE(st->cueList(list)->cues.count(), 2);

    // Wherever the focus is, a cue: in the Library with groups picked there,
    // or with a layer selected (+ Layer, or Return in the Library, is a layer).
    Target t;
    t.groups << towers->id();
    const quint32 own = st->addLayer(c1, t);
    QTest::qWait(10);
    QVERIFY(view.selectNode(own, c1));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup)
            (*it)->setSelected(true);
    view.library()->setFocus();
    QTRY_VERIFY(view.library()->hasFocus());
    QCOMPARE(view.newHereLabel(), QString("New Cue After 1.0.0"));
    const quint32 fromLayer = view.newHere();
    QCOMPARE(st->cueList(list)->indexOf(fromLayer), 1);
    QCOMPARE(st->cue(c1)->layers.count(), 1);

    // Again while that one's name is still being typed: the name is kept,
    // then the next cue is made after it.
    QVERIFY(view.isRenaming());
    QLineEdit *typing = nullptr;
    for (QLineEdit *e : view.tree()->viewport()->findChildren<QLineEdit *>())
        if (e->isVisible())
            typing = e;
    QVERIFY(typing != nullptr);
    QTRY_VERIFY(typing->hasFocus());
    typing->selectAll();
    QTest::keyClicks(typing, "Bridge");
    const int count = st->cueList(list)->cues.count();
    view.newHere();
    QTRY_COMPARE(st->cueList(list)->cues.count(), count + 1);
    QCOMPARE(st->cue(fromLayer)->name, QString("Bridge"));
    QCOMPARE(view.currentId(), st->cueList(list)->cues.at(2).id);
    name("Next");

    // The name field of the cue's page, typed in and not left yet: kept, on
    // the cue it is about.
    QVERIFY(view.selectNode(c1));
    QLineEdit *field = view.findChild<QLineEdit *>("stCueName");
    QVERIFY(field != nullptr);
    field->setFocus();
    QTRY_VERIFY(field->hasFocus());
    field->selectAll();
    QTest::keyClicks(field, "Doors");
    const quint32 afterField = view.newHere();
    QVERIFY(st->cue(afterField) != nullptr);
    QCOMPARE(st->cue(c1)->name, QString("Doors"));
    name("After doors");

    // A sub-cue: the next main cue after its cue, as + Cue makes it.
    const quint32 sub = st->addSubCue(c1, "Flash");
    QVERIFY(sub != invalidId());
    QVERIFY(view.selectNode(sub));
    view.tree()->setFocus();
    QCOMPARE(view.newHereLabel(), QString("New Cue After 1.0.0"));
    const quint32 afterSub = view.newHere();
    QCOMPARE(st->cueList(list)->indexOf(afterSub), 1);
    name("After");

    // A look: the next look.
    const quint32 look = st->addLook(prod, "Hit");
    QVERIFY(view.selectNode(look));
    QCOMPARE(view.newHereLabel(), QString("New Hit"));
    const quint32 look2 = view.newHere();
    QVERIFY(st->isLook(look2));
}

void ShowTreeView_Test::trackedLayersShowGreyWithWhereTheyCameFrom()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t1, t2;
    t1.groups << towers->id();
    t2.groups << usts->id();
    st->setLayerLook(c1, st->addLayer(c1, t1), st->lookForPalette(blue));
    st->addLayer(c2, t2);

    ShowTreeView view(nullptr, m_doc);
    const QStringList text = treeText(view.tree());
    // The row says where by the cue's number; the tooltip says the rest.
    // T: how long it has tracked (Q222), the first cue since 1.
    QVERIFY2(text.contains("      ⤳ Towers [1, T ⤳ 1]"), qPrintable(text.join("\n")));
    QVERIFY2(text.contains("    2 Two [S 1, T 1]"), qPrintable(text.join("\n")));

    // Selecting the tracked row shows it, read from where it was set.
    QTreeWidgetItem *tracked = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode)
            tracked = *it;
    QVERIFY(tracked != nullptr);
    view.tree()->setCurrentItem(tracked);
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Blue | tracked from 1 One"));

    // A palette set on it there makes it cue 2's own layer -- one undo step.
    const quint32 red = colour(Qt::red, "Red");
    QVERIFY(view.dropPalettes(c2, invalidId(), { red }, t1));
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    QCOMPARE(st->cue(c2)->layers.last().target, t1);
    QCOMPARE(st->cue(c2)->layers.last().looks.first().palettes, QList<quint32>({ red }));
    QVERIFY(st->cue(c2)->looks.isEmpty());          // not a cue look
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QVERIFY(view.selectNode(c2));
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
}

static QTreeWidgetItem *libraryItem(QTreeWidget *lib, const QString &text);

void ShowTreeView_Test::groupsDroppedOnACueBecomeLayers()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    // Several groups dropped together: one layer on all of them.
    QVERIFY(view.dropTargets(c1, { towers->id(), usts->id() }, {}));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.groups, QList<quint32>({ towers->id(), usts->id() }));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);      // the new layer is selected
    QCOMPARE(view.tree()->currentItem()->text(0), QString("Towers + USTs"));
    // ⌥: one layer per group, as it was.
    QVERIFY(view.dropTargets(c1, { towers->id(), usts->id() }, {}, true));
    QCOMPARE(st->cue(c1)->layers.count(), 3);
    QVERIFY(view.dropTargets(c1, {}, { m_fixtures[4], m_fixtures[5] }));
    QCOMPARE(st->cue(c1)->layers.count(), 4);
    QCOMPARE(st->cue(c1)->layers.last().target.fixtures.count(), 2);
    QVERIFY(view.recentItems().first().startsWith("USTs"));
}

void ShowTreeView_Test::aFixtureInNoGroupIsInTheLibraryAndMakesALayer()
{
    group("Towers", 0, 2);                       // Dim 1 and 2 are in a group
    // A staged fixture (inventory, no address) is in no group either, but is not listed.
    Fixture *staged = new Fixture(m_doc);
    staged->setName("Staged 1");
    staged->setChannels(1);
    staged->setPatched(false);
    QVERIFY(m_doc->addFixture(staged));
    ShowTreeView view(nullptr, m_doc);
    QTreeWidgetItem *loose = libraryItem(view.library(), "Not in a Group");
    QVERIFY(loose != nullptr);
    QStringList rows;
    for (int i = 0; i < loose->childCount(); ++i)
        rows << loose->child(i)->text(0);
    QCOMPARE(rows, QStringList({ "Dim 3", "Dim 4", "Dim 5", "Dim 6" }));

    // The filter finds one by name.
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    filter->setText("dim 5");
    QVERIFY(!loose->child(2)->isHidden());
    QVERIFY(loose->child(0)->isHidden());
    filter->setText(QString());

    // Dropped on a cue it is a layer on just that fixture.
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    QCOMPARE(loose->child(2)->data(0, ShowTreeView::KindRole).toInt(), int(ShowTreeView::LibFixture));
    const quint32 fid = loose->child(2)->data(0, ShowTreeView::IdRole).toUInt();
    QVERIFY(view.dropTargets(c1, {}, { fid }));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.fixtures, QList<quint32>({ fid }));

    // Put in a group, it leaves the list.
    group("Rest", 2, 4);
    QCoreApplication::processEvents();
    QVERIFY(libraryItem(view.library(), "Not in a Group") == nullptr);
}

void ShowTreeView_Test::aGroupedFixtureIsUnderItsGroupAndMakesALayer()
{
    group("Towers", 0, 2);                       // Dim 1 and 2
    m_doc->fixture(m_fixtures[1])->setName("Wand");
    ShowTreeView view(nullptr, m_doc);
    QTreeWidgetItem *towers = libraryItem(view.library(), "Towers (2)");
    QVERIFY(towers != nullptr);
    QStringList rows;
    for (int i = 0; i < towers->childCount(); ++i)
    {
        QCOMPARE(towers->child(i)->data(0, ShowTreeView::KindRole).toInt(), int(ShowTreeView::LibFixture));
        rows << towers->child(i)->text(0);
    }
    QCOMPARE(rows, QStringList({ "Dim 1", "Wand" }));
    QVERIFY(!towers->isExpanded());

    // The filter finds it inside its group, and opens the group to it.
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    filter->setText("wand");
    QVERIFY(!towers->isHidden());
    QVERIFY(towers->isExpanded());
    QVERIFY(!towers->child(1)->isHidden());
    QVERIFY(towers->child(0)->isHidden());
    filter->setText(QString());
    // Found by the group's own name, the group stays shut.
    towers = libraryItem(view.library(), "Towers (2)");
    towers->setExpanded(false);
    filter->setText("towers");
    QVERIFY(!towers->isHidden());
    QVERIFY(!towers->isExpanded());
    filter->setText(QString());

    // Dropped on a cue it is a layer on just that fixture.
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 fid = libraryItem(view.library(), "Wand")->data(0, ShowTreeView::IdRole).toUInt();
    QCOMPARE(fid, m_fixtures[1]);
    QVERIFY(view.dropTargets(c1, {}, { fid }));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.fixtures, QList<quint32>({ fid }));
    QVERIFY(st->cue(c1)->layers.first().target.groups.isEmpty());
}

void ShowTreeView_Test::libraryFixturesShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    group("Towers", 0, 2);
    group("Spots", 2, 2);
    ShowTreeView view(nullptr, m_doc);
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("Demo"), "Main", ListMode::Tracking), -1, "Opening");
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QDir().mkpath(dir);
    QTreeWidgetItem *all = libraryItem(view.library(), "All");
    QTreeWidgetItem *loose = libraryItem(view.library(), "Not in a Group");
    QVERIFY(all != nullptr && loose != nullptr);
    all->setExpanded(true);
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
    {
        view.resize(sz);
        for (const bool before : { true, false })
        {
            loose->setHidden(before);       // "before": the section as it was, absent
            loose->setExpanded(!before);
            QTest::qWait(50);
            QVERIFY(view.grab().save(QString("%1/library-%2-%3x%4.png").arg(dir, before ? "before" : "after")
                                         .arg(sz.width()).arg(sz.height())));
        }
    }
}

void ShowTreeView_Test::groupsDroppedOnALayerJoinIt()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *spots = group("Spots", 4, 2);
    const quint32 d50 = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(d50));

    ShowTreeView view(nullptr, m_doc);
    auto groupMime = [](QList<quint32> ids) {
        QMimeData *mime = new QMimeData();
        QByteArray data;
        QDataStream s(&data, QIODevice::WriteOnly);
        for (quint32 id : ids)
            s << id;
        mime->setData(FixtureGroupSource::fixtureGroupMimeType(), data);
        return mime;
    };
    QScopedPointer<QMimeData> one(groupMime({ usts->id() }));
    QScopedPointer<QMimeData> two(groupMime({ usts->id(), spots->id() }));

    // The hint says which will happen before the drop.
    QCOMPARE(view.dropHint(c1, invalidId(), one.data()), QString("a new layer on USTs in 1 One"));
    QCOMPARE(view.dropHint(c1, invalidId(), two.data()),
             QString("one layer on USTs + Spots in 1 One (⌥: a layer for each group)"));
    QCOMPARE(view.dropHint(c1, invalidId(), two.data(), true),
             QString("2 new layers in 1 One, one for each group"));
    QVERIFY(view.acceptsDrop(c1, l1, one.data()));
    QCOMPARE(view.dropHint(c1, l1, two.data()), QString("add USTs + Spots to layer Towers in 1 One"));

    // Dropped on the layer: it lights all three, one layer, one scene.
    QVERIFY(view.dropTargetsOnLayer(c1, l1, { usts->id(), spots->id() }, {}));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.groups.count(), 3);
    const Collection *coll = qobject_cast<const Collection *>(m_doc->function(st->cue(c1)->collection));
    QCOMPARE(coll->functions().count(), 1);
    const Scene *scene = qobject_cast<const Scene *>(m_doc->function(coll->functions().first()));
    QCOMPARE(scene->fixtureGroups().count(), 3);
    QCOMPARE(view.currentId(), l1);
    QVERIFY(st->undoText().startsWith("Add USTs, Spots to layer"));
    // Undo deletes that scene (nothing plays it then): keep its id only.
    const quint32 sceneId = scene->id();

    // Undo, and it is Towers alone again.
    view.slotUndo();
    QCOMPARE(st->cue(c1)->layers.first().target.groups, QList<quint32>({ towers->id() }));

    // An opaque layer takes no groups.
    Target fn;
    fn.function = sceneId;
    const quint32 opaque = st->addLayer(c1, fn);
    QVERIFY(!view.acceptsDrop(c1, opaque, one.data()));
}

void ShowTreeView_Test::aPaletteOnTheCueIsACueLookAndTheHintSaysWhatItReaches()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 red = colour(Qt::red, "Red");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t1, t2;
    t1.groups << towers->id();
    t2.groups << usts->id();
    st->addLayer(c1, t1);
    const quint32 l2 = st->addLayer(c1, t2);
    st->setLayerLook(c1, l2, st->lookForPalette(red));

    ShowTreeView view(nullptr, m_doc);
    QMimeData mime;
    QByteArray data;
    QDataStream s(&data, QIODevice::WriteOnly);
    s << blue;
    mime.setData(FunctionsTreeWidget::paletteDragMimeType(), data);
    QVERIFY(view.acceptsDrop(c1, invalidId(), &mime));
    QCOMPARE(view.dropHint(c1, invalidId(), &mime), QString("Blue → cue look on 1 One: reaches 1 of 2 layers"));
    QVERIFY(view.dropHint(c1, l2, &mime).startsWith("Blue → layer USTs"));

    QVERIFY(view.dropPalettes(c1, invalidId(), { blue }));
    QCOMPARE(st->cue(c1)->looks.count(), 1);
    QCOMPARE(st->cue(c1)->looks.first().palettes, QList<quint32>({ blue }));

    // Groups go on a cue (a new layer) and on a layer (they join it).
    QMimeData groups;
    QByteArray g;
    QDataStream gs(&g, QIODevice::WriteOnly);
    gs << towers->id();
    groups.setData(FixtureGroupSource::fixtureGroupMimeType(), g);
    QVERIFY(view.acceptsDrop(c1, invalidId(), &groups));
    QVERIFY(view.acceptsDrop(c1, l2, &groups));
}

void ShowTreeView_Test::aHazardsCueAndLayerNameItsSpotters()
{
    FixtureGroup *lasers = group("Lasers", 0, 1);
    FixtureGroup *wash = group("Wash", 1, 1);
    Fixture *laser = m_doc->fixture(lasers->fixtureList().first());
    laser->setName(QStringLiteral("SL-LASER"));
    laser->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QCOMPARE(k->hazards(), QList<quint32>({ laser->id() }));
    const quint32 one = k->addSpotter(QStringLiteral("Spotter 1"));
    const quint32 two = k->addSpotter(QStringLiteral("Spotter 2"));
    QVERIFY(k->setSpottersOf(laser->id(), { one, two }));
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 plain = st->addCue(list, -1, "Wash only");
    const quint32 fires = st->addCue(list, 0, "Lasers on");
    Target w, l;
    w.groups << wash->id();
    l.groups << lasers->id();
    const quint32 washLayer = st->addLayer(plain, w);
    st->setLayerLook(plain, washLayer, st->lookForPalette(full));
    const quint32 laserLayer = st->addLayer(fires, l);
    st->setLayerLook(fires, laserLayer, st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    auto flags = [&view](quint32 node, quint32 cue) {
        if (!view.selectNode(node, cue) || view.tree()->currentItem() == nullptr)
            return QStringLiteral("?");
        return view.tree()->currentItem()->text(ShowTreeView::FlagsCol);
    };
    auto tip = [&view]() { return view.tree()->currentItem()->toolTip(ShowTreeView::FlagsCol); };
    // The layer and its cue both say whom the laser needs; the wash says nothing.
    QCOMPARE(flags(laserLayer, fires), QStringLiteral("H Spotter 1 + Spotter 2"));
    QVERIFY2(tip().contains(QStringLiteral("SL-LASER is a hazard: it stays off until armed by Spotter 1")), qPrintable(tip()));
    QCOMPARE(flags(fires, fires), QStringLiteral("H Spotter 1 + Spotter 2"));
    QVERIFY(!flags(plain, plain).contains(QStringLiteral("H ")));
    QVERIFY(!flags(washLayer, plain).contains(QStringLiteral("H ")));
    // Nobody left: said there too, once the lists change.
    QVERIFY(k->setSpottersOf(laser->id(), {}));
    QTRY_COMPARE(flags(fires, fires), QStringLiteral("H no spotter"));
    QCOMPARE(flags(laserLayer, fires), QStringLiteral("H no spotter"));
    QVERIFY2(tip().contains(QStringLiteral("never fires")), qPrintable(tip()));
}

/* What no light in the open layer can do, as the page's ⓘ says it. */
static QString lacksText(const ShowTreeView &view)
{
    const QToolButton *info = view.findChild<QToolButton *>("stLayerInfo");
    if (info == nullptr)
        return QStringLiteral("(no ⓘ)");
    for (const QString &line : info->toolTip().split(QLatin1Char('\n')))
        if (line.startsWith("These lights have no ") || line.startsWith("This light has no "))
            return line;
    return QString();
}

/* The bar names the cue and the layer. The line under it is only for what the
   bar doesn't say: nothing on the cue's own layer, where a carried-in one
   comes from -- a sub-cue's too, whose layers come from the main list -- and
   whose child a layer is. */
void ShowTreeView_Test::theLayerPageSaysOnlyWhatTheBarDoesNot()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One"), c2 = st->addCue(list, 0, "Two");
    const quint32 sub = st->addSubCue(c2, "Stomp");
    Target t, half;
    t.groups << towers->id();
    half.fixtures << towers->fixtureList().first();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));

    ShowTreeView view(nullptr, m_doc);
    QLabel *title = view.findChild<QLabel *>("stLayerTitle");
    QLabel *reuse = view.findChild<QLabel *>("stLayerReuse");
    QVERIFY(title != nullptr && reuse != nullptr);
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY2(title->isHidden() && title->text().isEmpty(), qPrintable(title->text()));
    QCOMPARE(view.reuseLineText(), QString("Make Reusable…"));
    QVERIFY(reuse->toolTip().contains("several cues"));

    for (quint32 cue : { c2, sub })
    {
        QVERIFY(view.selectTracked(cue, t.signature()));
        QVERIFY(!title->isHidden());
        QCOMPARE(title->text(), QString("Tracked from 1 One"));
        QVERIFY(title->toolTip().contains("Drop a palette"));
        QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Blue | tracked from 1 One"));
    }

    const quint32 child = st->addChildLayer(c1, l1, half);
    QVERIFY(child != invalidId());
    QVERIFY(view.selectNode(child, c1));
    QVERIFY(!title->isHidden());
    QCOMPARE(title->text(), QString("A child layer of Towers"));
    // It can't be made reusable: no line for that, and no gap where it was.
    QVERIFY(reuse->isHidden());
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(!reuse->isHidden());
}

void ShowTreeView_Test::layerRowsShowOwnAndInheritedValues()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 full = dimmer(255, "Full");
    const quint32 d45 = dimmer(115, "45%");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << towers->id();
    st->setCueLook(c1, st->lookForPalette(blue));
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(full));
    const quint32 l2 = st->addLayer(c2, t);
    st->setLayerLook(c2, l2, st->lookForPalette(d45));

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(l1, c1));
    QStringList rows = view.attributeRows();
    QCOMPARE(rowFor(rows, "Colour"), QString("Colour | Blue | from cue 1 One"));
    QCOMPARE(rowFor(rows, "Dimmer"), QString("Dimmer | Full | "));
    // Dimmers: what they haven't got is no row, and no line either: the ⓘ says it.
    const QString lacking("These lights have no pan, tilt, gobo, zoom, focus, frost or iris.");
    QCOMPARE(rowFor(rows, "Position"), QString());
    QVERIFY2(!rows.join('\n').contains("have no"), qPrintable(rows.join('\n')));
    QCOMPARE(lacksText(view), lacking);

    QVERIFY(view.selectNode(l2, c2));
    rows = view.attributeRows();
    QCOMPARE(rowFor(rows, "Colour"), QString("Colour | Blue | tracked from 1 One"));
    QCOMPARE(rowFor(rows, "Dimmer"), QString("Dimmer | 45% | "));
    QCOMPARE(rowFor(rows, "Gobo"), QString());
    QCOMPARE(lacksText(view), lacking);
}

/* UX-87: strobing is an effect. No list offers a Strobe palette to make; one
   an older show has is still listed, edited and played. */
void ShowTreeView_Test::noStrobePaletteToMake()
{
    QLCPalette *old = new QLCPalette(QLCPalette::Strobe, m_doc);
    old->setName("Strobe 40%");
    old->setValue(0.4f);
    m_doc->addPalette(old);
    ShowTreeView view(nullptr, m_doc);
    QMenu menu;
    view.fillNewPaletteMenu(&menu, QString());
    QStringList names;
    for (const QAction *a : menu.actions())
        names << a->text();
    QVERIFY2(!names.contains("Strobe"), qPrintable(names.join(", ")));
    QVERIFY(names.contains("Effect") && names.contains("Colour"));
    bool listed = false;
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
        listed = listed || (*it)->text(0).startsWith("Strobe 40%");
    QVERIFY(listed);
}

void ShowTreeView_Test::beamRowsSayWhatTheyApplyTo()
{
    QVERIFY(m_doc->fixtureDefCache()->load(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/Clay_Paky")));
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Clay Paky", "Sharpy");
    QVERIFY(def != nullptr);
    Fixture *spot = new Fixture(m_doc);
    spot->setName("Sharpy");
    spot->setFixtureDefinition(def, def->modes().first());
    spot->setAddress(100);
    m_doc->addFixture(spot);
    FixtureGroup *mixed = group("AT-All", 0, 2);
    mixed->assignFixture(spot->id());

    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << mixed->id();
    const quint32 l1 = st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(l1, c1));
    QLabel *gobo = view.findChild<QLabel *>("stRow:" + KeyGobo);
    QVERIFY(gobo != nullptr);
    bool found = false;
    for (QLabel *l : view.findChildren<QLabel *>())
        if (l->text() == "Sharpy only")
            found = true;
    QVERIFY(found);
}

void ShowTreeView_Test::goboLooksMatchByNamePerType()
{
    for (const char *dir : { "Chauvet", "Contest", "Clay_Paky" })
        QVERIFY(m_doc->fixtureDefCache()->load(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/" + dir)));
    auto spot = [this](const QString &make, const QString &model, quint32 address) {
        QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef(make, model);
        Fixture *f = new Fixture(m_doc);
        f->setName(model);
        f->setFixtureDefinition(def, def->modes().first());
        f->setAddress(address);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *chauvet = spot("Chauvet", "MiN Spot RGBW", 100);
    Fixture *contest = spot("Contest", "PSC-930", 200);
    Fixture *sharpy = spot("Clay Paky", "Sharpy", 300);
    FixtureGroup *mixed = group("AT-All", 0, 1);
    for (Fixture *f : { chauvet, contest, sharpy })
        mixed->assignFixture(f->id());

    // A gobo look made the old way: one DMX value (Chauvet's Dots).
    QLCPalette *gobo = new QLCPalette(QLCPalette::Gobo, m_doc);
    gobo->setName("Dots");
    gobo->setValue(10);
    m_doc->addPalette(gobo);

    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << mixed->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(gobo->id())));

    ShowTreeView view(nullptr, m_doc);
    auto reachText = [&view]() {
        // The rows of an earlier page go later: let them go first.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QLabel *l = view.findChild<QLabel *>("stReach:" + KeyGobo);
        return l == nullptr ? QString() : l->text();
    };
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(reachText(), QString("all but Dim 1"));          // every gobo channel

    // Pick Dots on the Chauvet's wheel in the Look Editor: the look is
    // named for it, and the Contest finds its own Dots by that name.
    view.editPalette(gobo->id());
    LookEditor *ed = view.lookEditor();
    QComboBox *source = ed->findChild<QComboBox *>("singleSourceCombo");
    QComboBox *caps = ed->findChild<QComboBox *>("singleCapabilityCombo");
    QVERIFY(source != nullptr && caps != nullptr);
    int ci = -1;
    for (int i = 0; i < source->count(); ++i)
        if (source->itemText(i).contains("MiN Spot"))
            ci = i;
    QVERIFY(ci >= 0);
    source->setCurrentIndex(ci);
    QMetaObject::invokeMethod(source, "activated", Q_ARG(int, ci));
    const int dots = caps->findText("Dots");
    QVERIFY(dots >= 0);
    caps->setCurrentIndex(dots);
    QMetaObject::invokeMethod(caps, "activated", Q_ARG(int, dots));
    QCOMPARE(gobo->goboName(), QString("Dots"));
    QCOMPARE(gobo->goboValues().value("Chauvet/MiN Spot RGBW"), 71);
    QCOMPARE(gobo->goboValueFor(contest), 24);
    QCOMPARE(gobo->goboValueFor(sharpy), -1);
    QLineEdit *name = ed->findChild<QLineEdit *>("goboNameEdit");
    QCOMPARE(name->text(), QString("Dots"));
    const QString matches = ed->findChild<QLabel *>("goboMatches")->text();
    QVERIFY2(matches.contains("PSC-930: Dots (by name)"), qPrintable(matches));
    QVERIFY2(matches.contains("Sharpy: no gobo of that name"), qPrintable(matches));

    // The row counts it now: the Sharpy (and the dimmer) ignore it.
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(reachText(), QString("2 of 4 lights"));

    // Typing a name the Sharpy has: it plays it, the others keep their pick
    // or find it too.
    name->setText("Gobo 3");
    QMetaObject::invokeMethod(name, "editingFinished");
    QCOMPARE(gobo->goboName(), QString("Gobo 3"));
    QCOMPARE(gobo->goboValueFor(sharpy), (12 + 15) / 2);
    QCOMPARE(gobo->goboValueFor(chauvet), 71);                 // picked for its type

    // Looser (Branson 2026-10-17): a plural finds the singular...
    name->setText("Turbines");
    QMetaObject::invokeMethod(name, "editingFinished");
    QCOMPARE(int(gobo->resolveGobo(contest).how), int(QLCPalette::GoboSingular));
    QVERIFY(gobo->goboValueFor(contest) >= 0);
    QVERIFY2(ed->findChild<QLabel *>("goboMatches")->text().contains("PSC-930: Turbine (by name, singular/plural)"),
             qPrintable(ed->findChild<QLabel *>("goboMatches")->text()));

    // ...but a name that fits several slots on a type isn't guessed: that
    // type ignores it, the row says it's ambiguous and offers the pick.
    name->setText("Shake");
    QMetaObject::invokeMethod(name, "editingFinished");
    QCOMPARE(int(gobo->resolveGobo(contest).how), int(QLCPalette::GoboAmbiguous));
    QCOMPARE(gobo->goboValueFor(contest), -1);
    QCOMPARE(gobo->goboValueFor(sharpy), -1);
    QCOMPARE(gobo->goboValueFor(chauvet), 71);
    QVERIFY2(ed->findChild<QLabel *>("goboMatches")->text().contains("PSC-930: ambiguous (Dot Shake / Dots Shake"),
             qPrintable(ed->findChild<QLabel *>("goboMatches")->text()));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY2(reachText().startsWith("MiN Spot RGBW only — ambiguous"), qPrintable(reachText()));
    QLabel *reach = view.findChild<QLabel *>("stReach:" + KeyGobo);
    QVERIFY(reach->text().contains("<a href=\"pick\">"));
    QVERIFY2(reach->toolTip().contains("PSC-930: Dot Shake / Dots Shake"), qPrintable(reach->toolTip()));
    QVERIFY(reach->toolTip().contains("Sharpy: "));
    const QStringList amb = st->lookAmbiguities(t, *st->cue(c1)->layer(l1)->look(KeyGobo));
    QCOMPARE(amb.count(), 2);                                   // one line a type
    emit reach->linkActivated("pick");                          // the per-type pick
    QCOMPARE(view.lookEditor()->paletteId(), gobo->id());
}

void ShowTreeView_Test::oneOffValuesGoToRecentNotAll()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.setOneOffDimmer(c1, l1, 30));
    const Look *look = st->cue(c1)->layer(l1)->look(KeyDimmer);
    QVERIFY(look != nullptr);
    const quint32 pid = look->palettes.first();
    QVERIFY(st->isInlinePalette(pid));
    QCOMPARE(m_doc->palette(pid)->value().toInt(), 77);
    QCOMPARE(m_doc->palette(pid)->name(), QString("30% · 1 One Towers"));
    QVERIFY(view.recentItems().first().startsWith("30% · 1 One Towers"));

    // Not in All.
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
    {
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::LibPalette)
            continue;
        if ((*it)->parent() != nullptr && (*it)->parent()->parent() == nullptr)
            continue;   // directly under a section: Recent or Pinned
        QVERIFY((*it)->data(0, ShowTreeView::IdRole).toUInt() != pid);
    }

    QVERIFY(view.setOneOffColour(c1, invalidId(), QColor(0x33, 0xaa, 0x55)));
    const Look *cueColour = st->cue(c1)->look(KeyColour);
    QVERIFY(cueColour != nullptr);
    QCOMPARE(m_doc->palette(cueColour->palettes.first())->rgbValue(), QColor(0x33, 0xaa, 0x55));
}

void ShowTreeView_Test::noneAndClear()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    st->setCueLook(c1, st->lookForPalette(blue));
    const quint32 l1 = st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.setAttributeNone(c1, l1, KeyColour));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Colour none | "));
    QVERIFY(view.clearAttribute(c1, l1, KeyColour));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Blue | from cue 1 One"));
}

void ShowTreeView_Test::cueFieldsEditTheCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(c1));
    QLineEdit *name = view.findChild<QLineEdit *>("stCueName");
    QVERIFY(name != nullptr);
    QCOMPARE(name->text(), QString("One"));
    name->setText("Opener");
    emit name->editingFinished();
    QCOMPARE(st->cue(c1)->name, QString("Opener"));
    QComboBox *mode = view.findChild<QComboBox *>("stCueMode");
    mode->setCurrentIndex(mode->findData(int(CueMode::CueOnly)));
    emit mode->activated(mode->currentIndex());
    QCOMPARE(st->cue(c1)->mode, CueMode::CueOnly);

    // The collection it plays is renamed with it.
    const Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(c1)->collection));
    QCOMPARE(coll->name(), QString("1-Opener"));

    // The note opens up while typed in: Shift+Return a new line, Return
    // commits (one undo step), Esc puts it back.
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    NoteEdit *note = view.findChild<NoteEdit *>("stCueNote");
    QVERIFY(note != nullptr);
    QVERIFY(note->isVisibleTo(&view));       // along the bottom, whichever tab is up
    const int closed = note->height();
    note->setFocus(Qt::MouseFocusReason);
    QVERIFY(note->isExpanded());
    QTest::keyClicks(note, "House to half");
    QTest::keyClick(note, Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClicks(note, "then out");
    QVERIFY(note->height() > closed);
    QCOMPARE(st->cue(c1)->note, QString());
    QTest::keyClick(note, Qt::Key_Return);
    QCOMPARE(st->cue(c1)->note, QString("House to half\nthen out"));
    QCOMPARE(note->height(), closed);
    note->setFocus(Qt::MouseFocusReason);
    QTest::keyClicks(note, " nope");
    QTest::keyClick(note, Qt::Key_Escape);
    QCOMPARE(note->text(), QString("House to half\nthen out"));
    QCOMPARE(st->cue(c1)->note, QString("House to half\nthen out"));
    view.slotUndo();
    QCOMPARE(st->cue(c1)->note, QString());
}

void ShowTreeView_Test::undoAndRedoFromTheView()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    ShowTreeView view(nullptr, m_doc);
    st->addCue(list, -1, "One");
    QCOMPARE(st->cueList(list)->cues.count(), 1);
    view.slotUndo();
    QCOMPARE(st->cueList(list)->cues.count(), 0);
    QVERIFY(!treeText(view.tree()).contains("    1 One"));
    view.slotRedo();
    QCOMPARE(st->cueList(list)->cues.count(), 1);
    QVERIFY(treeText(view.tree()).contains("    1 One"));
}

void ShowTreeView_Test::theLibraryFilters()
{
    group("Towers", 0, 2);
    group("USTs", 2, 2);
    colour(Qt::blue, "Blue");
    ShowTreeView view(nullptr, m_doc);
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    QVERIFY(filter != nullptr);
    filter->setText("tow");
    QStringList visible;
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
    {
        const int kind = (*it)->data(0, ShowTreeView::KindRole).toInt();
        // A group's fixtures are rows under it, shut while the group matched
        // by its own name stays shut: not on screen.
        const QTreeWidgetItem *parent = (*it)->parent();
        const bool inShutGroup = parent != nullptr && !parent->isExpanded()
                                 && parent->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup;
        if (!(*it)->isHidden() && !inShutGroup && kind != ShowTreeView::LibSection && kind != ShowTreeView::LibFolder)
            visible << (*it)->text(0);
    }
    QCOMPARE(visible, QStringList({ "Towers (2)" }));
    filter->clear();
    int groups = 0;
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
        if (!(*it)->isHidden() && (*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup)
            ++groups;
    QCOMPARE(groups, 2);
}

static QTreeWidgetItem *libraryItem(QTreeWidget *lib, const QString &text)
{
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if ((*it)->text(0) == text)
            return *it;
    return nullptr;
}

void ShowTreeView_Test::theLibraryShowsGroupsInTheirFolders()
{
    group("Towers", 0, 1);
    group("AT-Spots", 1, 1)->setPath("Movers/Front");
    group("AT-Wash", 2, 1)->setPath("Movers/Back");
    group("Truss", 3, 1)->setPath("Movers");
    group("Floor", 4, 1)->setPath("Practicals");
    ShowTreeView view(nullptr, m_doc);
    QTreeWidget *lib = view.library();

    // Nested as in the Fixture Manager: folders first, then groups.
    QTreeWidgetItem *groups = libraryItem(lib, "Fixture Groups");
    QVERIFY(groups != nullptr);
    QStringList top;
    for (int i = 0; i < groups->childCount(); ++i)
        top << groups->child(i)->text(0);
    QCOMPARE(top, QStringList({ "Movers", "Practicals", "Towers (1)" }));
    QTreeWidgetItem *movers = groups->child(0);
    QStringList inMovers;
    for (int i = 0; i < movers->childCount(); ++i)
        inMovers << movers->child(i)->text(0);
    QCOMPARE(inMovers, QStringList({ "Back", "Front", "Truss (1)" }));
    QTreeWidgetItem *front = movers->child(1);
    QCOMPARE(front->child(0)->text(0), QString("AT-Spots (1)"));
    QCOMPARE(front->data(0, ShowTreeView::PathRole).toString(), QString("Groups/Movers/Front"));

    // An open folder stays open when the Library rebuilds (a group added).
    groups->setExpanded(true);
    movers->setExpanded(true);
    front->setExpanded(true);
    group("Spare", 5, 1);
    QCoreApplication::processEvents();
    QVERIFY(libraryItem(lib, "Spare (1)") != nullptr);
    QVERIFY(libraryItem(lib, "Front")->isExpanded());
    QVERIFY(!libraryItem(lib, "Back")->isExpanded());

    // The filter finds a group at any depth, and opens the way to it...
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    filter->setText("wash");
    QStringList visible;
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if (!(*it)->isHidden() && (*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup)
            visible << (*it)->text(0);
    QCOMPARE(visible, QStringList({ "AT-Wash (1)" }));
    QVERIFY(libraryItem(lib, "Back")->isExpanded());
    // ...a folder's name shows what is in it...
    filter->setText("movers");
    visible.clear();
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if (!(*it)->isHidden() && (*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup)
            visible << (*it)->text(0);
    QCOMPARE(visible, QStringList({ "AT-Wash (1)", "AT-Spots (1)", "Truss (1)" }));
    // ...and clearing it puts the folders back as they were.
    filter->clear();
    QVERIFY(libraryItem(lib, "Front")->isExpanded());
    QVERIFY(!libraryItem(lib, "Back")->isExpanded());
    QVERIFY(!libraryItem(lib, "Practicals")->isExpanded());
}

void ShowTreeView_Test::importingAChaserSelectsTheNewList()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *s = new Scene(m_doc);
    s->setName("Towers-Full");
    s->addFixtureGroup(towers->id());
    s->addPalette(full);
    m_doc->addFunction(s);
    Collection *c = new Collection(m_doc);
    c->setName("0.0.1-Open");
    m_doc->addFunction(c);
    c->addFunction(s->id());
    Chaser *chaser = new Chaser(m_doc);
    chaser->setName("Full Show");
    m_doc->addFunction(chaser);
    chaser->addStep(ChaserStep(c->id()));

    ShowTreeView view(nullptr, m_doc);
    view.importChaser(chaser->id(), false);
    QCOMPARE(view.currentKind(), ShowTreeView::ListNode);
    // An imported chaser step follows on by itself (hold 0): the row says so (↧).
    QVERIFY(!treeText(view.tree()).filter(QRegularExpression("^    0\\.0\\.1 Open( \\[|$)")).isEmpty());
    QVERIFY(treeText(view.tree()).contains("      Towers"));
}

void ShowTreeView_Test::inlinePalettesStayOutOfThePaletteTree()
{
    colour(Qt::blue, "Blue");
    const quint32 pid = m_doc->showTree()->createInlinePalette(QLCPalette::Dimmer, { 10 }, "4% · somewhere");
    FunctionsTreeWidget tree(m_doc);
    tree.updateTree();
    bool blue = false;
    for (QTreeWidgetItemIterator it(&tree); *it; ++it)
    {
        QVERIFY((*it)->text(0) != "4% · somewhere");
        if ((*it)->text(0) == "Blue")
            blue = true;
    }
    QVERIFY(blue);
    QVERIFY(tree.addPalette(pid) == nullptr);
}

void ShowTreeView_Test::dropsOnTheTreeWidget()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1000, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QTreeWidgetItem *cueItem = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode)
            cueItem = *it;
    QVERIFY(cueItem != nullptr);
    tree->scrollToItem(cueItem);
    const QPoint at = tree->visualItemRect(cueItem).center();

    QMimeData *mime = new QMimeData();
    QByteArray g;
    QDataStream gs(&g, QIODevice::WriteOnly);
    gs << towers->id();
    mime->setData(FixtureGroupSource::fixtureGroupMimeType(), g);
    QDragEnterEvent enter(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &enter);
    QDragMoveEvent move(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &move);
    QVERIFY(move.isAccepted());
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QCOMPARE(hint->text(), QString("a new layer on Towers in 1 One"));
    QDropEvent drop(at, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &drop);
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(hint->text(), QString());
    delete mime;

    // Two groups with ⌥ held: the hint says a layer each, and so it is.
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *spots = group("Spots", 4, 2);
    QMimeData *two = new QMimeData();
    QByteArray g2;
    QDataStream gs2(&g2, QIODevice::WriteOnly);
    gs2 << usts->id() << spots->id();
    two->setData(FixtureGroupSource::fixtureGroupMimeType(), g2);
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode)
            cueItem = *it;
    tree->doItemsLayout();
    tree->scrollToItem(cueItem);
    const QPoint at2 = tree->visualItemRect(cueItem).center();
    QDragEnterEvent enter2(dragPos(at2), Qt::CopyAction, two, Qt::LeftButton, Qt::AltModifier);
    QCoreApplication::sendEvent(tree->viewport(), &enter2);
    QDragMoveEvent altMove(dragPos(at2), Qt::CopyAction, two, Qt::LeftButton, Qt::AltModifier);
    QCoreApplication::sendEvent(tree->viewport(), &altMove);
    QCOMPARE(hint->text(), QString("2 new layers in 1 One, one for each group"));
    QDropEvent altDrop(at2, Qt::CopyAction, two, Qt::LeftButton, Qt::AltModifier);
    QCoreApplication::sendEvent(tree->viewport(), &altDrop);
    QCOMPARE(st->cue(c1)->layers.count(), 3);

    // ...and onto a layer row: it joins that layer.
    QTreeWidgetItem *layerItem = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
            && (*it)->text(0) == "Towers")
            layerItem = *it;
    QVERIFY(layerItem != nullptr);
    tree->doItemsLayout();
    tree->scrollToItem(layerItem);
    const QPoint at3 = tree->visualItemRect(layerItem).center();
    QDragEnterEvent enter3(dragPos(at3), Qt::CopyAction, two, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &enter3);
    QDragMoveEvent onLayer(dragPos(at3), Qt::CopyAction, two, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &onLayer);
    QVERIFY(onLayer.isAccepted());
    QCOMPARE(hint->text(), QString("add USTs + Spots to layer Towers in 1 One"));
    QDropEvent layerDrop(at3, Qt::CopyAction, two, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &layerDrop);
    QCOMPARE(st->cue(c1)->layers.count(), 3);
    QCOMPARE(st->cue(c1)->layers.first().target.groups.count(), 3);
    delete two;
}

void ShowTreeView_Test::anEffectGetsLooksOfItsOwn()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 red = colour(Qt::red, "Red");
    const quint32 blue = colour(Qt::blue, "Blue");
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, m_doc);
    fx->setName("Confetti");
    m_doc->addPalette(fx);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { blue, fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    QVERIFY(isEffectKey(key));
    QVERIFY(view.setEffectOwn(c1, l1, key, { red }));

    // The scene plays the base, then the effect with its own Red.
    const Collection *coll = qobject_cast<Collection *>(m_doc->function(st->cue(c1)->collection));
    const Scene *scene = qobject_cast<Scene *>(m_doc->function(coll->functions().first()));
    QCOMPARE(scene->palettes(), QList<quint32>({ blue, fx->id(), red }));
    QVERIFY(QLCPalette::isEffectScoped(m_doc, scene->palettes(), red));
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(rowFor(view.attributeRows(), keyLabel(key)).contains("Confetti in Red"));

    // Its fades, from its row: the cue's by default, its own, or at once.
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->fadeIn, int(Look::FadeFollowCue));
    QCOMPARE(scene->paletteFadeIn(fx->id()), Scene::FadeFollow);
    QVERIFY(view.setEffectFades(c1, l1, key, 800, 2500));
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->fadeIn, 800);
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->fadeOut, 2500);
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->own, QList<quint32>({ red }));   // kept
    const Scene *timed = qobject_cast<Scene *>(m_doc->function(
        qobject_cast<Collection *>(m_doc->function(st->cue(c1)->collection))->functions().first()));
    QCOMPARE(timed->paletteFadeIn(fx->id()), 800);
    QCOMPARE(timed->paletteFadeOut(fx->id()), 2500);
    QVERIFY(!view.setEffectFades(c1, l1, key, 800, 2500));          // no change: no edit
    QVERIFY(view.setEffectFades(c1, l1, key, Look::FadeSnap, Look::FadeSnap));
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->fadeOut, int(Look::FadeSnap));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->fadeOut, 2500);
    QVERIFY(!view.setEffectFades(c1, l1, KeyColour, 0, 0));           // not an effect
    scene = qobject_cast<Scene *>(m_doc->function(
        qobject_cast<Collection *>(m_doc->function(st->cue(c1)->collection))->functions().first()));

    // Move a cue (dragged onto another): the list's order and its chaser follow.
    const quint32 c2 = st->addCue(list, 0, "Two");
    QCOMPARE(view.cueDropHint(c2, c1, false), QString("Move 2 Two before 1 One, as 0.5"));
    QVERIFY(view.dropCue(c2, c1, false));
    QCOMPARE(st->cueList(list)->cues.first().id, c2);
    const Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QCOMPARE(chaser->steps().first().fid, st->cue(c2)->collection);
    // With Alt: an include.
    QCOMPARE(view.cueDropHint(c2, c1, true), QString("1 One includes 0.5 Two"));
    QVERIFY(view.dropCue(c2, c1, true));
    QCOMPARE(st->cue(c1)->includes, QList<quint32>({ c2 }));
    QVERIFY(!view.dropCue(c2, c2, false));
}

void ShowTreeView_Test::anEffectRowSaysOneOffAndHowItRuns()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    const quint32 pid = st->createInlinePalette(QLCPalette::Effect, QVariantList(), "Confetti · One Towers");
    QVERIFY(pid != QLCPalette::invalidId());

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { pid }));
    const QString key = st->keyForPalette(pid);
    QVERIFY(isEffectKey(key));
    QVERIFY(view.selectNode(l1, c1));
    QLabel *row = view.findChild<QLabel *>(QStringLiteral("stRow:%1").arg(key));
    QVERIFY(row != nullptr);
    QVERIFY2(row->text().contains("<i>one-off</i>"), qPrintable(row->text()));
    QVERIFY(view.findChild<QLabel *>(QStringLiteral("stReuse:%1").arg(key)) != nullptr);

    // Its ⋯: Runs ▸ Once, then At the end ▸ Release.
    auto choose = [&](const char *action) {
        QTimer driver;
        driver.setInterval(20);
        bool done = false;
        connect(&driver, &QTimer::timeout, this, [&]() {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr)
                return;
            driver.stop();
            QMenu *runs = menu->findChild<QMenu *>("effectRunsMenu");
            QAction *a = runs == nullptr ? nullptr : runs->findChild<QAction *>(action);
            menu->close();
            if (a != nullptr && a->isEnabled())
                a->trigger();
            done = true;
        });
        driver.start();
        QVERIFY(view.selectNode(l1, c1));
        QToolButton *more = view.findChild<QToolButton *>(QStringLiteral("stMore:%1").arg(key));
        QVERIFY(more != nullptr);
        more->click();
        QTRY_VERIFY(done);
    };
    choose("effectRunsOnce");
    QCOMPARE(m_doc->palette(pid)->effectParamValues().value("__runs"), 1.0);
    choose("effectAtEndRelease");
    QCOMPARE(m_doc->palette(pid)->effectParamValues().value("__atEnd"), 1.0);
    choose("effectRunsLoop");
    QCOMPARE(m_doc->palette(pid)->effectParamValues().value("__runs"), 0.0);
}

/* Bench R9.2 / R8.1 (build 6432), R9.2 UNCONFIRMED there: the effect row's
   ⋯ on the cue page is where "Fade In / Out" is, offering "With the Cue's
   Fades", "At Once" and "Own Times…" (the current one ticked), beside
   "Runs: …". At Once is kept, and back again. */
void ShowTreeView_Test::benchTheEffectRowsMoreMenuOffersFadeInOut()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Third Ahhs");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    const quint32 pid = st->createInlinePalette(QLCPalette::Effect, QVariantList(), "Breathe · Third Ahhs Towers");
    QVERIFY(pid != QLCPalette::invalidId());
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { pid }));
    const QString key = st->keyForPalette(pid);

    struct Seen { QString runs; QString fades; QStringList items; QStringList ticked; };
    auto openMore = [&](const QString &pick) {
        Seen seen;
        QTimer driver;
        driver.setInterval(20);
        bool done = false;
        connect(&driver, &QTimer::timeout, this, [&]() {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr)
                return;
            driver.stop();
            if (QMenu *runs = menu->findChild<QMenu *>("effectRunsMenu"))
                seen.runs = runs->title();
            QAction *chosen = nullptr;
            if (QMenu *fades = menu->findChild<QMenu *>("stEffectFades"))
            {
                seen.fades = fades->title();
                for (QAction *a : fades->actions())
                {
                    seen.items << a->text();
                    if (a->isChecked())
                        seen.ticked << a->text();
                    if (a->text() == pick)
                        chosen = a;
                }
            }
            menu->close();
            if (chosen != nullptr)
                chosen->trigger();
            done = true;
        });
        driver.start();
        view.selectNode(l1, c1);
        QToolButton *more = view.findChild<QToolButton *>(QStringLiteral("stMore:%1").arg(key));
        if (more != nullptr)
            more->click();
        for (int i = 0; i < 200 && !done; ++i)
            QTest::qWait(10);
        return seen;
    };
    Seen s = openMore(QString());
    QVERIFY2(s.runs.startsWith("Runs: "), qPrintable(s.runs));
    QCOMPARE(s.fades, QString("Fade In / Out"));
    QCOMPARE(s.items, QStringList() << QString("With the Cue's Fades") << QString("At Once")
                                    << QString::fromUtf8("Own Times\u2026") << QString()
                                    << QString::fromUtf8("Delay\u2026") << QString("Fade Curve"));
    QCOMPARE(s.ticked, QStringList() << QString("With the Cue's Fades"));
    openMore("At Once");
    s = openMore(QString());
    QCOMPARE(s.ticked, QStringList() << QString("At Once"));
    openMore("With the Cue's Fades");
    s = openMore(QString());
    QCOMPARE(s.ticked, QStringList() << QString("With the Cue's Fades"));
}

/* The Runs info row of an effect is clickable: it offers Loop / Once / N
   times, and choosing Once sets it (one undo step). */
void ShowTreeView_Test::theRunsRowOffersLoopOnceNTimes()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    const quint32 pid = st->createInlinePalette(QLCPalette::Effect, QVariantList(), "Confetti · One Towers");
    QVERIFY(pid != QLCPalette::invalidId());
    ShowTreeView view(nullptr, m_doc);
    view.resize(900, 700);
    view.show();
    QVERIFY(view.dropPalettes(c1, l1, { pid }));
    const QString key = st->keyForPalette(pid);
    QVERIFY(view.selectNode(l1, c1));
    QLabel *row = view.findChild<QLabel *>(QStringLiteral("stRow:%1/runs").arg(key));
    QVERIFY(row != nullptr);
    QVERIFY2(row->toolTip().contains("click"), qPrintable(row->toolTip()));
    QVERIFY(!m_doc->palette(pid)->effectParamValues().contains("__runs"));

    QStringList offered;
    QTimer driver;
    driver.setInterval(20);
    bool done = false;
    connect(&driver, &QTimer::timeout, this, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver.stop();
        for (const char *n : { "effectRunsLoop", "effectRunsOnce", "effectRunsTimes" })
            if (menu->findChild<QAction *>(n))
                offered << n;
        QAction *once = menu->findChild<QAction *>("effectRunsOnce");
        menu->close();
        if (once != nullptr)
            once->trigger();
        done = true;
    });
    driver.start();
    QTest::mouseClick(row, Qt::LeftButton);
    QTRY_VERIFY(done);
    QVERIFY2(offered.contains("effectRunsLoop") && offered.contains("effectRunsOnce"), qPrintable(offered.join(",")));
    QCOMPARE(m_doc->palette(pid)->effectParamValues().value("__runs"), 1.0);
    view.slotUndo();                                    // one step
    QVERIFY(!m_doc->palette(pid)->effectParamValues().contains("__runs"));
}

/* Reordering and numbering (docs/features/show-tree.md): a list's order is
   its numbers' order. */
void ShowTreeView_Test::cuesReorderAndRenumber()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    const quint32 c4 = st->addCue(list, 2, "Four");
    auto numbers = [st, list]() {
        QStringList out;
        const CueList *l = st->cueList(list);
        for (int i = 0; i < l->cues.count(); ++i)
            out << st->cueNumber(*l, i);
        return out;
    };
    ShowTreeView view(nullptr, m_doc);

    // Typed in the cue's Number: it moves to its place, still selected.
    QVERIFY(view.selectNode(c1));
    QLineEdit *number = view.findChild<QLineEdit *>("stCueNumber");
    number->setText("3.5");
    emit number->editingFinished();
    QCOMPARE(numbers(), QStringList({ "2", "3", "3.5", "4" }));
    QCOMPARE(view.currentCueId(), c1);
    QCOMPARE(number->text(), QString("3.5"));
    QVERIFY(st->undo());
    QCOMPARE(numbers(), QStringList({ "1", "2", "3", "4" }));

    // Inline, as the row reads: "2.5 Fog" -- number and name, one step.
    QVERIFY(view.renameCue(c4, "2.5", "Fog"));
    QCOMPARE(st->cueList(list)->cues.at(2).id, c4);
    QCOMPARE(st->cue(c4)->name, QString("Fog"));
    QCOMPARE(view.currentCueId(), c4);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c4)->name, QString("Four"));
    QCOMPARE(st->cue(c4)->number, QString("4"));

    // Dragged: before or after a row, numbered for its new place; the
    // hint says the number first.
    bool refused = true;
    QCOMPARE(view.cuesDropHint({ c4 }, c2, true, &refused), QString("Move 4 Four after 2 Two, as 2.5"));
    QVERIFY(!refused);
    QVERIFY(view.dropCues({ c4 }, c2, true));
    QCOMPARE(numbers(), QStringList({ "1", "2", "2.5", "3" }));
    QCOMPARE(view.currentCueId(), c4);
    // A block keeps its order and stays selected.
    QCOMPARE(view.cuesDropHint({ c1, c2 }, c3, true), QString("Move 2 cues after 3 Three, as 4, 5"));
    QVERIFY(view.dropCues({ c2, c1 }, c3, true));
    QCOMPARE(numbers(), QStringList({ "2.5", "3", "4", "5" }));
    QCOMPARE(st->cueList(list)->cues.at(2).id, c1);
    QCOMPARE(view.selectedCues().count(), 2);
    QVERIFY(st->undo());
    QCOMPARE(numbers(), QStringList({ "1", "2", "2.5", "3" }));

    // No room: refused, and the hint says so.
    Cue three = *st->cue(c3);
    three.number = "2.5.0.0.1";
    QVERIFY(st->setCue(three));
    QString why;
    const QString hint = view.cuesDropHint({ c1 }, c4, true, &refused);
    QVERIFY(refused);
    QVERIFY(hint.contains("Renumber this level"));
    QVERIFY(!view.dropCues({ c1 }, c4, true, &why));
    QCOMPARE(why, hint);

    // Renumber this level (no dialog here), from 1 in twos: 1, 3; the point
    // cues under 2 follow it (2.5 -> 3.5).
    QVERIFY(!view.renumberLevel(c2, 1, 1, false));          // so already
    QVERIFY(view.renumberLevel(c2, 1, 2, false));
    QCOMPARE(numbers(), QStringList({ "1", "3", "3.5", "3.5.0.0.1" }));
    QCOMPARE(st->undoText(), QString("Renumber this level"));
    QVERIFY(st->undo());
    QCOMPARE(numbers(), QStringList({ "1", "2", "2.5", "2.5.0.0.1" }));
}

void ShowTreeView_Test::theLookEditorEditsARowsPalette()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QCOMPARE(view.editedPalette(), QLCPalette::invalidId());   // hidden until asked
    QVERIFY(view.selectNode(l1, c1));
    view.editPalette(full);
    QCOMPARE(view.editedPalette(), full);

    // An edit there tells every scene playing that palette; nothing re-bakes.
    const quint32 scene = qobject_cast<Collection *>(m_doc->function(st->cue(c1)->collection))->functions().first();
    QSignalSpy changed(m_doc, SIGNAL(functionChanged(quint32)));
    const int functions = m_doc->functions().count();
    m_doc->palette(full)->setValue(128);
    emit view.lookEditor()->paletteChanged(full);
    bool told = false;
    for (const QList<QVariant> &args : changed)
        if (args.first().toUInt() == scene)
            told = true;
    QVERIFY(told);
    QCOMPARE(m_doc->functions().count(), functions);
    QVERIFY(!st->canRedo());
}

/* QLC_SHOWTREE_SHOW=<a COPY of a show> QLC_SHOWTREE_SHOT=<png>: load it,
   import its first chaser and picture the tab -- a look at the real thing,
   offscreen. Skipped without the variables. */
void ShowTreeView_Test::selectingACuePreviewsItOnTheRig()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 d50 = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t1, t2;
    t1.groups << towers->id();
    t2.groups << usts->id();
    st->setLayerLook(c1, st->addLayer(c1, t1), st->lookForPalette(d50));
    const quint32 l2 = st->addLayer(c2, t2);
    st->setLayerLook(c2, l2, st->lookForPalette(d50));

    ShowTreeView view(nullptr, m_doc);
    // Off screen (another tab): selecting plays nothing.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(st->previewedCue(), invalidId());

    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QCOMPARE(st->previewedCue(), c1);           // shown: the selected cue plays
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Playing));
    QCOMPARE(view.previewText(), QString("▶ On the rig: 1 One"));
    // The toolbar carries no "On the rig" line any more: the footer chip says it.
    QVERIFY(view.findChild<QLabel *>("stPreview") == nullptr);
    QVERIFY(!st->previewFunctions().isEmpty());

    // A layer in another cue plays that cue.
    QVERIFY(view.selectNode(l2, c2));
    QCOMPARE(st->previewedCue(), c2);
    // The list itself, or nothing: no preview.
    QVERIFY(view.selectNode(list));
    QCOMPARE(st->previewedCue(), invalidId());
    QVERIFY(view.previewText().isEmpty());

    // Leaving the tab stops it; coming back brings it back.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(st->previewedCue(), c1);
    view.hide();
    QCOMPARE(st->previewedCue(), invalidId());
    QVERIFY(st->previewFunctions().isEmpty());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QCOMPARE(st->previewedCue(), c1);

    // Live: blind. Selecting doesn't touch the stage, and the header says so.
    m_doc->setMode(Doc::Operate);
    QVERIFY(st->previewFunctions().isEmpty());
    QVERIFY(view.selectNode(c2));
    QVERIFY(st->previewFunctions().isEmpty());
    QVERIFY(view.previewText().startsWith("Operate: changes to this cue"));
    m_doc->setMode(Doc::Design);
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Playing));
    view.hide();
}

/* The DMX the universe would send, by stepping the timer by hand (no output
   thread, nothing goes out). */
static QHash<quint32, uchar> settleDmx(Doc *doc, int ticks = 10)
{
    for (int i = 0; i < ticks; ++i)
    {
        doc->masterTimer()->timerTick();
        QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
        ua.first()->processFaders();
        doc->inputOutputMap()->releaseUniverses(false);
    }
    QHash<quint32, uchar> out;
    QList<Universe *> ua = doc->inputOutputMap()->claimUniverses();
    for (int i = 0; i < 6; ++i)
        out.insert(quint32(i), uchar(ua.first()->preGMValues().at(i)));
    doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

static void goList(Doc *doc, Chaser *c)
{
    ChaserAction action;
    action.m_action = ChaserNextStep;
    action.m_stepIndex = -1;
    action.m_masterIntensity = 1.0;
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    c->setAction(action);
    if (!c->isRunning())
        c->start(doc->masterTimer(), FunctionParent::master());
}

/* Branson 2026-10-17: in Design whatever is in edit is visible, also while
   its own list runs for real; in Perform the running list owns the stage. */
void ShowTreeView_Test::inDesignTheEditShowsOverItsRunningList()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 d50 = dimmer(127, "Half");
    const quint32 d100 = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Full Show", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(d100));
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(chaser != nullptr);

    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // The cue picked plays (LIVE_BLIND.md: the latest action wins).
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Playing));

    // The list runs cue One at full, for real.
    goList(m_doc, chaser);
    QCOMPARE(int(settleDmx(m_doc)[0]), 255);
    QCoreApplication::processEvents();     // its start reaches the Show Tree

    // RC8: the list started, so the preview is off stage -- Held, with
    // Play beside the line; the same selection refreshed keeps it so.
    st->previewCue(c1);                 // what the view does on a refresh
    QCOMPARE(st->previewedCue(), c1);
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Held));
    QCOMPARE(view.previewText(), QString("■ Held — Full Show running. Play to preview 1 One instead."));
    QToolButton *play = view.findChild<QToolButton *>("stPreviewPlay");
    QVERIFY(play != nullptr);
    // On the bar (its action shown; a narrow window may put it in the
    // bar's overflow).
    auto playShown = [play]() {
        QToolBar *bar = qobject_cast<QToolBar *>(play->parentWidget());
        if (bar == nullptr)
            return false;
        for (QAction *a : bar->actions())
            if (bar->widgetForAction(a) == play)
                return a->isVisible();
        return false;
    };
    QVERIFY(playShown());
    QCOMPARE(int(settleDmx(m_doc)[0]), 255);

    // Design, Play: the cue previews over the run, and an edit DOWN shows
    // (HTP stacking alone would keep the running 255).
    play->click();
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Playing));
    QVERIFY(!playShown());
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(d50)));
    QCoreApplication::processEvents();
    QCOMPARE(view.previewText(), QString("▶ On the rig: 1 One (Full Show runs on, unseen)"));
    QHash<quint32, uchar> v = settleDmx(m_doc);
    QCOMPARE(int(v[0]), 127);
    QCOMPARE(int(v[1]), 127);
    QVERIFY(chaser->isRunning());

    // Stopping the preview (select the list): the running cue is back.
    QVERIFY(view.selectNode(list));
    QCOMPARE(st->previewedCue(), invalidId());
    v = settleDmx(m_doc);
    QCOMPARE(int(v[0]), 255);
    QVERIFY(chaser->isRunning());
    // ...and so it is on leaving the tab.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(int(settleDmx(m_doc)[0]), 127);
    view.hide();
    QCOMPARE(int(settleDmx(m_doc)[0]), 255);
    QVERIFY(chaser->isRunning());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // Perform (Live): the running list owns the stage; no preview, and an
    // edit lands on GO.
    chaser->stop(FunctionParent::master());
    settleDmx(m_doc);
    m_doc->setMode(Doc::Operate);
    goList(m_doc, chaser);
    QCOMPARE(int(settleDmx(m_doc)[0]), 127);     // cue One, as edited
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::NotDesign));
    QVERIFY(st->previewFunctions().isEmpty());
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(d100)));
    QCOMPARE(int(settleDmx(m_doc)[0]), 127);     // blind until GO
    QVERIFY(view.previewText().startsWith("Operate: changes to this cue"));
    m_doc->setMode(Doc::Design);
    view.hide();
}

/****************************************************************************
 * P2: tracking in the tab
 ****************************************************************************/

namespace
{
Target groupTarget(quint32 g)
{
    Target t;
    t.groups << g;
    return t;
}

QTreeWidgetItem *trackedRow(QTreeWidget *tree, quint32 cueId, const QString &text)
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
            && (*it)->data(0, ShowTreeView::CueRole).toUInt() == cueId && (*it)->text(0).contains(text))
            return *it;
    return nullptr;
}
}


/* LIVE_BLIND.md, Design: "if I select something in the tree editor it
   should be that look .. if I hit go .. it should be that look ..
   consistently" -- the latest action wins, a click on the cue already
   selected included. Operate: only the run is live; a tree edit is blind
   (and its line blue). */
void ShowTreeView_Test::theLatestActionWinsAndOperateIsBlind()
{
    FixtureGroup *a = group("A", 0, 1);
    FixtureGroup *b = group("B", 1, 1);
    FixtureGroup *c = group("C", 2, 1);
    const quint32 d100 = dimmer(255, "Full");
    const quint32 d50 = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Run", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    QList<quint32> layers;
    for (const QPair<quint32, FixtureGroup *> &cg : QList<QPair<quint32, FixtureGroup *> >
             { { c1, a }, { c2, b }, { c3, c } })
    {
        Target t;
        t.groups << cg.second->id();
        const quint32 l = st->addLayer(cg.first, t);
        layers << l;
        st->setLayerLook(cg.first, l, st->lookForPalette(d100));
    }
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(chaser != nullptr);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    auto lit = [this]() {
        const QHash<quint32, uchar> v = settleDmx(m_doc);
        return QList<int>{ int(v[0]), int(v[1]), int(v[2]) };
    };
    auto goCue = [&](int index) {
        ShowControl::Request r;
        r.command = ShowControl::Go;
        r.chaser = chaser->id();
        r.cue = st->cueNumber(*st->cueList(list), index);
        QVERIFY(m_doc->showControl()->execute(r));
        settleDmx(m_doc, 2);                 // the run starts on a tick...
        QCoreApplication::processEvents();   // ...and the Show Tree hears of it
    };
    auto clickCue = [&](quint32 cue) {
        QTreeWidgetItem *it = nullptr;
        for (QTreeWidgetItemIterator i(tree); *i && it == nullptr; ++i)
            if ((*i)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*i)->data(0, ShowTreeView::IdRole).toUInt() == cue)
                it = *i;
        QVERIFY(it != nullptr);
        tree->scrollToItem(it);
        QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(it).center());
        QCoreApplication::processEvents();
    };

    // Select: that look.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(lit(), (QList<int>{ 255, 0, 0 }));
    // GO (cue Two): that look -- the run's, the selection held.
    goCue(1);
    QCOMPARE(lit(), (QList<int>{ 0, 255, 0 }));
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Held));
    // A click on the cue still selected: that look again -- only it, the
    // run going on unseen (what is in edit is all that shows).
    clickCue(c1);
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Playing));
    QCOMPARE(lit(), (QList<int>{ 255, 0, 0 }));
    // GO again: the run's only.
    goCue(1);
    QCOMPARE(lit(), (QList<int>{ 0, 255, 0 }));
    // Another cue selected: that one, alone.
    QVERIFY(view.selectNode(c3));
    QCOMPARE(lit(), (QList<int>{ 0, 0, 255 }));
    // GO: the run's.
    goCue(0);
    QCOMPARE(lit(), (QList<int>{ 255, 0, 0 }));
    QVERIFY(!view.previewText().startsWith("Live"));

    // Operate: only the run is live. Selecting and editing a cue in the
    // tree changes nothing on stage, and the line says so in blue.
    m_doc->setMode(Doc::Operate);
    goCue(1);
    QCOMPARE(lit(), (QList<int>{ 0, 255, 0 }));
    QVERIFY(view.selectNode(c3));
    QVERIFY(st->setLayerLook(c3, layers.at(2), st->lookForPalette(d50)));
    clickCue(c3);
    QCOMPARE(lit(), (QList<int>{ 0, 255, 0 }));
    QVERIFY(view.previewText().startsWith("Operate: changes to this cue"));
    QCOMPARE(st->editedCue(), c3);
    // ...until GO plays it, as edited.
    goCue(2);
    QCOMPARE(lit(), (QList<int>{ 0, 0, 127 }));

    chaser->stop(FunctionParent::master());
    m_doc->setMode(Doc::Design);
    view.hide();
}

void ShowTreeView_Test::trackingControlsOnTheListAndCuePages()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(list));
    QComboBox *mode = view.findChild<QComboBox *>("stListMode");
    QComboBox *base = view.findChild<QComboBox *>("stListBase");
    QVERIFY(mode != nullptr && base != nullptr);
    QCOMPARE(base->count(), 3);                     // none + two cues
    QCOMPARE(base->currentIndex(), 0);

    // Tracking: cue 2 now carries Towers on, greyed in the tree.
    mode->setCurrentIndex(1);
    emit mode->activated(1);
    QCOMPARE(st->cueList(list)->mode, ListMode::Tracking);
    QVERIFY(trackedRow(view.tree(), c2, "Towers") != nullptr);
    QVERIFY(treeText(view.tree()).contains(QString::fromUtf8("  L [M \u21e2]")));   // one production (Q75)

    // The base from the list page...
    base->setCurrentIndex(1);
    emit base->activated(1);
    QCOMPARE(st->cueList(list)->baseCue, c1);
    QVERIFY(treeText(view.tree()).contains("    1 One [S 1, F base]"));
    // ...and from the cue page's check box.
    QVERIFY(view.selectNode(c2));
    QCheckBox *isBase = view.findChild<QCheckBox *>("stCueBase");
    QVERIFY(!isBase->isChecked());
    isBase->setChecked(true);
    QCOMPARE(st->cueList(list)->baseCue, c2);
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.findChild<QCheckBox *>("stCueBase")->isChecked());
    view.findChild<QCheckBox *>("stCueBase")->setChecked(false);
    QCOMPARE(st->cueList(list)->baseCue, invalidId());

    // Cue mode: Block -- nothing tracked into it; the tree says so.
    QVERIFY(view.selectNode(c2));
    QComboBox *cueMode = view.findChild<QComboBox *>("stCueMode");
    cueMode->setCurrentIndex(cueMode->findData(int(CueMode::Block)));
    emit cueMode->activated(cueMode->currentIndex());
    QCOMPARE(st->cue(c2)->mode, CueMode::Block);
    QVERIFY(trackedRow(view.tree(), c2, "Towers") == nullptr);
    QVERIFY(treeText(view.tree()).contains("    2 Two [M B]"));
}

void ShowTreeView_Test::includesAddMoveRemoveAndNoLoops()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(full));
    st->setLayerLook(c2, st->addLayer(c2, groupTarget(usts->id())), st->lookForPalette(full));
    QVERIFY(st->setCueMode(c3, CueMode::Block));

    ShowTreeView view(nullptr, m_doc);
    // ⌥-drag of a cue onto another includes it -- not when it would loop.
    QCOMPARE(view.cueDropHint(c1, c3, true), QString("3 Three includes 1 One"));
    QVERIFY(view.dropCue(c1, c3, true));
    QVERIFY(view.cueDropHint(c1, c3, true).isEmpty());      // already
    QVERIFY(view.cueDropHint(c3, c1, true).isEmpty());      // 3 plays 1: a loop
    QVERIFY(!view.dropCue(c3, c1, true));
    QVERIFY(view.cueDropHint(c2, c1, true).isEmpty());      // 2 tracks from 1
    QVERIFY(st->addInclude(c3, c2));

    QVERIFY(view.selectNode(c3));
    QCOMPARE(view.includeItems(), QStringList({ "1 One", "2 Two" }));
    QListWidget *incs = view.findChild<QListWidget *>("stCueIncludes");
    QToolButton *up = view.findChild<QToolButton *>("stIncludeUp");
    QToolButton *down = view.findChild<QToolButton *>("stIncludeDown");
    QToolButton *remove = view.findChild<QToolButton *>("stIncludeRemove");
    QVERIFY(!remove->isEnabled());
    incs->setCurrentRow(1);
    QVERIFY(up->isEnabled());
    QVERIFY(!down->isEnabled());
    up->click();
    QCOMPARE(st->cue(c3)->includes, QList<quint32>({ c2, c1 }));
    QCOMPARE(view.includeItems(), QStringList({ "2 Two", "1 One" }));
    QCOMPARE(incs->currentRow(), 0);                        // the moved one stays selected
    remove->click();
    QCOMPARE(st->cue(c3)->includes, QList<quint32>({ c1 }));
    QCOMPARE(view.includeItems(), QStringList({ "1 One" }));
    // The included cue's layer shows in it, greyed with where it came from.
    QVERIFY(trackedRow(view.tree(), c3, "Towers") != nullptr);
    QCOMPARE(trackedRow(view.tree(), c3, "Towers")->text(1), QString("⊕ 1"));
    QVERIFY(trackedRow(view.tree(), c3, "Towers")->toolTip(1).contains("included from 1 One"));
}

void ShowTreeView_Test::nextCueReceivesSaysWhatPassesOn()
{
    FixtureGroup *at = group("AT-Spots", 0, 1);
    FixtureGroup *bs = group("BackStage", 1, 2);
    FixtureGroup *fx = group("Wash", 3, 1);
    const quint32 base = dimmer(60, "Base");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c0 = st->addCue(list, -1, "base");
    const quint32 c1 = st->addCue(list, 0, "One");
    const quint32 c2 = st->addCue(list, 1, "Two");
    const quint32 c3 = st->addCue(list, 2, "Three");
    st->setLayerLook(c0, st->addLayer(c0, groupTarget(at->id())), st->lookForPalette(base));
    const quint32 al = st->addLayer(c1, groupTarget(at->id()));
    st->setLayerLook(c1, al, st->lookForPalette(full));
    st->setLayerRelease(c1, al, true);
    const quint32 bl = st->addLayer(c1, groupTarget(bs->id()));
    st->setLayerLook(c1, bl, st->lookForPalette(full));
    const quint32 wl = st->addLayer(c1, groupTarget(fx->id()));
    st->setLayerLook(c1, wl, st->lookForPalette(full));
    st->setLayerRelease(c1, wl, true);
    QVERIFY(st->setBaseCue(list, c0));

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(c1));
    const QString next = view.nextCueText();
    QVERIFY2(next.contains("AT-Spots (Base) — back to the base"), qPrintable(next));
    QVERIFY2(next.contains("BackStage (Full)"), qPrintable(next));
    QVERIFY2(next.contains("Wash — released, dark"), qPrintable(next));

    QVERIFY(st->setCueMode(c2, CueMode::CueOnly));
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.nextCueText().startsWith("what this cue started from (it is cue-only)"));
    QVERIFY(st->setCueMode(c3, CueMode::Block));
    QVERIFY(view.selectNode(c2));
    QCOMPARE(view.nextCueText(), QString("nothing: 4 Three is a Block cue"));
    QVERIFY(view.selectNode(c3));
    QCOMPARE(view.nextCueText(), QString("— (the last cue)"));
}

void ShowTreeView_Test::aCarriedInLayerCanBeReleased()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    view.tree()->setCurrentItem(trackedRow(view.tree(), c2, "Towers"));
    QCheckBox *release = view.findChild<QCheckBox *>("stLayerRelease");
    QVERIFY(!release->isHidden());
    release->setChecked(true);
    // Cue 2's own now, released; the selection moved onto it; cue 3 dark.
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QVERIFY(st->cue(c2)->layers.first().release);
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QCOMPARE(view.currentId(), st->cue(c2)->layers.first().id);
    QCOMPARE(rowFor(view.attributeRows(), "Dimmer"), QString("Dimmer | Full | tracked from 1 One"));
    QVERIFY(trackedRow(view.tree(), c3, "Towers") == nullptr);
    QCOMPARE(st->undoText(), QString("Release layer"));
}

void ShowTreeView_Test::updateCueWhereATrackedValueWasSet()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    // The picker of a tracked value names where it was set (D22).
    QCOMPARE(view.updateSourceLabel(c2, groupTarget(towers->id()), KeyDimmer), QString("1 One"));
    QVERIFY(view.updateSourceLabel(c1, groupTarget(towers->id()), KeyDimmer).isEmpty());
    QVERIFY(view.updateSourceLabel(c2, groupTarget(towers->id()), KeyColour).isEmpty());

    // Updating there: cue 2 still tracks it, with the new value.
    view.tree()->setCurrentItem(trackedRow(view.tree(), c2, "Towers"));
    QVERIFY(st->updateSource(c2, groupTarget(towers->id()), st->lookForPalette(half)));
    QCOMPARE(rowFor(view.attributeRows(), "Dimmer"), QString("Dimmer | Half | tracked from 1 One"));
    QVERIFY(st->cue(c2)->layers.isEmpty());
}

void ShowTreeView_Test::recordAsNewCueFromTheHeader()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(full));
    st->setLayerLook(c2, st->addLayer(c2, groupTarget(usts->id())), st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    QToolButton *record = view.findChild<QToolButton *>("stRecord");
    QVERIFY(view.selectNode(list));
    QVERIFY(!record->isEnabled());
    QVERIFY(view.selectNode(c2));
    QVERIFY(record->isEnabled());
    record->click();
    const CueList *l = st->cueList(list);
    QCOMPARE(l->cues.count(), 3);
    const Cue &rec = l->cues.at(2);
    QCOMPARE(view.currentId(), rec.id);
    QCOMPARE(rec.number, QString("3"));
    QCOMPARE(rec.mode, CueMode::Block);
    QCOMPARE(rec.layers.count(), 2);                 // Towers (tracked) and USTs, now its own
    QVERIFY(treeText(view.tree()).contains("    3 Two (recorded) [S 2, M B]"));
    // What changed on stage: only the new cue, and the top bar lists none.
    QCOMPARE(st->lastBakeChanged(), QList<quint32>({ rec.id }));
    QCOMPARE(view.findChild<QLabel *>("stDropHint")->text(), QString());
}

void ShowTreeView_Test::theLibraryShowsWhatTheListUses()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 a = st->addCueList(prod, "A", ListMode::NonTracking);
    const quint32 b = st->addCueList(prod, "B", ListMode::NonTracking);
    const quint32 a1 = st->addCue(a, -1, "One");
    const quint32 a2 = st->addCue(a, 0, "Two");
    const quint32 b1 = st->addCue(b, -1, "Other");
    st->setLayerLook(a1, st->addLayer(a1, groupTarget(towers->id())), st->lookForPalette(full));
    st->setLayerLook(a2, st->addLayer(a2, groupTarget(towers->id())), st->lookForPalette(half));
    st->setLayerLook(a2, st->addLayer(a2, groupTarget(usts->id())), st->lookForPalette(full));
    st->setLayerLook(b1, st->addLayer(b1, groupTarget(usts->id())), st->lookForPalette(half));

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.inListItems().isEmpty());          // no list selected: no section
    QVERIFY(view.selectNode(a2));
    QTest::qWait(0);
    QCoreApplication::processEvents();
    QCOMPARE(view.inListItems(), QStringList({ "Towers (2) ×2", "Full ×2", "USTs (2) ×1", "Half ×1" }));
    QVERIFY(view.selectNode(b1));
    QCoreApplication::processEvents();
    QCOMPARE(view.inListItems(), QStringList({ "USTs (2) ×1", "Half ×1" }));
    // An edit counts at once.
    st->setLayerLook(b1, st->addLayer(b1, groupTarget(towers->id())), st->lookForPalette(half));
    QCoreApplication::processEvents();
    // ... with the rows where they were until another cue is picked.
    QCOMPARE(view.inListItems(), QStringList({ "USTs (2) ×1", "Half ×2", "Towers (2) ×1" }));
    // The filter narrows it too.
    view.findChild<QLineEdit *>("stLibraryFilter")->setText("Tow");
    bool shown = false;
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
        if ((*it)->text(0) == "Towers (2) ×1" && !(*it)->isHidden() && (*it)->parent()->data(0, ShowTreeView::IdRole).toUInt() == 3)
            shown = true;
    QVERIFY(shown);
}

/* The Library's "In this song": what the song section the selection is in
   uses, above "In this cue list"; it follows the selection to another song and
   is absent outside one. */
void ShowTreeView_Test::theLibraryShowsWhatTheSongUses()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "A", ListMode::Tracking);
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    const quint32 s1 = st->addSection(list, "Entrance");
    st->renameNode(s1, "Entrance a");
    const quint32 s1b = st->addCue(list, 0, "Entrance b");
    const quint32 s2 = st->addSection(list, "Finale");
    st->setLayerLook(s1, st->addLayer(s1, groupTarget(towers->id())), st->lookForPalette(full));
    st->setLayerLook(s1b, st->addLayer(s1b, groupTarget(towers->id())), st->lookForPalette(full));
    st->setLayerLook(s2, st->addLayer(s2, groupTarget(usts->id())), st->lookForPalette(half));

    ShowTreeView view(nullptr, m_doc);
    QString header;
    QVERIFY(view.inSongItems(&header).isEmpty());   // nothing selected
    QVERIFY(header.isEmpty());
    QVERIFY(view.selectNode(list));                 // a list is in no song
    QCoreApplication::processEvents();
    QVERIFY(view.inSongItems(&header).isEmpty());
    QVERIFY(header.isEmpty());

    QVERIFY(view.selectNode(s1b));
    QCoreApplication::processEvents();
    QCOMPARE(view.inSongItems(&header), QStringList({ "Towers (2) ×2", "Full ×2" }));
    QVERIFY(header.startsWith("In this song"));
    QVERIFY(header.contains("Entrance"));
    // Above "In this cue list", which still counts both songs.
    QCOMPARE(view.inListItems(), QStringList({ "Towers (2) ×2", "Full ×2", "USTs (2) ×1", "Half ×1" }));
    QStringList heads;
    for (int i = 0; i < view.library()->topLevelItemCount(); ++i)
        heads << view.library()->topLevelItem(i)->text(0);
    QVERIFY(heads.indexOf(header) >= 0 && heads.indexOf(header) < heads.indexOf("In this cue list"));

    // Another cue in the same song: no rebuild needed; another song: it follows.
    QVERIFY(view.selectNode(s1));
    QCoreApplication::processEvents();
    QCOMPARE(view.inSongItems(), QStringList({ "Towers (2) ×2", "Full ×2" }));
    QVERIFY(view.selectNode(s2));
    QCoreApplication::processEvents();
    QCOMPARE(view.inSongItems(&header), QStringList({ "USTs (2) ×1", "Half ×1" }));
    QVERIFY(header.contains("Finale"));
    // An edit in the song counts at once.
    st->setLayerLook(s2, st->addLayer(s2, groupTarget(towers->id())), st->lookForPalette(half));
    QCoreApplication::processEvents();
    // ... and the rows stay where they were until another cue is picked.
    QCOMPARE(view.inSongItems(), QStringList({ "USTs (2) ×1", "Half ×2", "Towers (2) ×1" }));
    QVERIFY(view.selectNode(s1));
    QVERIFY(view.selectNode(s2));
    QCoreApplication::processEvents();
    QCOMPARE(view.inSongItems(), QStringList({ "Half ×2", "Towers (2) ×1", "USTs (2) ×1" }));
}

/* Rows re-sorted at every drop and jumped under the mouse: dragging from the
   Library, onto one cue after another, leaves them where they are, and in the
   same place in the view. Another cue picked puts them in order. */
void ShowTreeView_Test::theLibraryStaysPutWhileDragging()
{
    QList<FixtureGroup *> groups;
    for (int i = 0; i < 30; ++i)
        groups << group(QStringLiteral("Group %1").arg(i, 2, 10, QChar('0')), i % 6, 1);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "A", ListMode::Tracking);
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    // Filled first: a new song's empty cue gives its place to the next one added.
    const quint32 c1 = st->addSection(list, "Song");
    for (int i = 0; i < 12; ++i)
        st->addLayer(c1, groupTarget(groups.at(i)->id()));
    st->setLayerLook(c1, st->cue(c1)->layers.first().id, st->lookForPalette(full));
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    QVERIFY(c1 != c2 && c2 != c3);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1300, 420);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    auto names = [](const QStringList &rows) {
        QStringList out;
        for (const QString &r : rows)
            out << r.section(QStringLiteral(" ×"), 0, 0);
        return out;
    };
    const QStringList before = names(view.inSongItems());
    const QStringList listBefore = names(view.inListItems());
    QCOMPARE(before.count(), 13);
    QTreeWidget *lib = view.library();
    auto songRow = [&](const QString &name) -> QTreeWidgetItem * {
        for (int i = 0; i < lib->topLevelItemCount(); ++i)
            if (lib->topLevelItem(i)->text(0).startsWith("In this song"))
                for (int k = 0; k < lib->topLevelItem(i)->childCount(); ++k)
                    if (lib->topLevelItem(i)->child(k)->text(0).startsWith(name))
                        return lib->topLevelItem(i)->child(k);
        return nullptr;
    };
    auto drag = [&](const QString &name, quint32 onto) {
        QTreeWidgetItem *row = songRow(name);
        if (row == nullptr)
            return false;
        lib->clearSelection();
        lib->setCurrentItem(row);
        row->setSelected(true);
        lib->scrollToItem(row, QAbstractItemView::PositionAtCenter);
        const int y = lib->visualItemRect(row).top();
        QScopedPointer<QMimeData> mime(view.librarySelectionMime());
        if (!view.dropMime(onto, ShowTree::invalidId(), mime.data()))
            return false;
        QCoreApplication::processEvents();
        row = songRow(name);
        if (row == nullptr || qAbs(lib->visualItemRect(row).top() - y) >= lib->visualItemRect(row).height())
        {
            qWarning() << name << "was at" << y << "and is at" << (row != nullptr ? lib->visualItemRect(row).top() : -1);
            return false;
        }
        return true;
    };
    // The last one three times over: first by use, and still last here.
    QVERIFY(drag("Group 11", c2));
    QCOMPARE(names(view.inSongItems()), before);
    QVERIFY(drag("Group 11", c3));                  // another cue: the drop picks it, nobody did
    QCOMPARE(names(view.inSongItems()), before);
    QCOMPARE(names(view.inListItems()), listBefore);
    QVERIFY(view.inSongItems().last().endsWith("×3") || view.inSongItems().contains("Group 11 (1) ×3"));
    QVERIFY(drag("Group 07", c2));
    QCOMPARE(names(view.inSongItems()), before);

    // A cue picked: most used first again.
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QCOMPARE(names(view.inSongItems()).first(), QString("Group 11 (1)"));
    QCOMPARE(view.recentItems().first(), QString("Group 07 (1)"));
}

void ShowTreeView_Test::theCommandLine()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    colour(Qt::blue, "Blue");
    dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");

    ShowTreeView view(nullptr, m_doc);
    // Always there, at the bottom; no toggle. It never takes the keyboard on
    // its own: : in the tree does, or a letter, and Esc goes back.
    QVERIFY(view.isCommandLineVisible());
    QVERIFY(view.findChild<QToolButton *>("stCommandToggle") == nullptr);
    QCOMPARE(view.commandLine()->focusPolicy(), Qt::ClickFocus);
    QVERIFY(view.commandLine()->placeholderText().contains("Towers colour Blue"));
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    // Below the tree and the pages.
    QVERIFY(view.commandLine()->mapTo(&view, QPoint(0, 0)).y()
            >= view.tree()->mapTo(&view, QPoint(0, 0)).y() + view.tree()->height());
    view.activateWindow();
    view.tree()->setFocus();
    QVERIFY(!view.commandLine()->hasFocus());
    QTest::keyClick(view.tree(), Qt::Key_Colon, Qt::ShiftModifier);
    QVERIFY(view.commandLine()->hasFocus() || !view.isActiveWindow());
    QTest::keyClick(view.commandLine(), Qt::Key_Escape);
    QVERIFY(view.tree()->hasFocus() || !view.isActiveWindow());

    QVERIFY(view.selectNode(prod));
    QVERIFY(view.runCommand("list \"01-Opener\""));
    QCOMPARE(view.currentKind(), ShowTreeView::ListNode);
    QVERIFY(view.runCommand("cue + \"base\" block"));
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    const quint32 c1 = view.currentId();
    QCOMPARE(st->cue(c1)->number, QString("1.0.0"));
    QCOMPARE(st->cue(c1)->mode, CueMode::Block);

    // Groups and looks: the layer it set is selected.
    QVERIFY(view.runCommand("Towers colour Blue dimmer Full"));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Blue | "));
    QVERIFY(view.commandMessage().startsWith("✓"));

    // A mistake says so and changes nothing.
    QVERIFY(!view.runCommand("Towers colour Mauve"));
    QVERIFY(view.commandMessage().contains("Mauve"));

    // Typed, with Tab and Enter, in the line itself.
    QLineEdit *line = view.commandLine();
    view.focusCommandLine();                    // as a click (or :) does
    line->setText("cue + \"Verse\"");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(line->text().isEmpty());
    const quint32 c2 = view.currentCueId();
    QVERIFY(c2 != c1);
    line->setText("Tow");
    QTest::keyClick(line, Qt::Key_Tab);
    QCOMPARE(line->text(), QString("Towers "));
    QVERIFY(line->hasFocus() || !view.isActiveWindow());       // Tab didn't move on
    QTest::keyClicks(line, "dimmer 40");
    QTest::keyClick(line, Qt::Key_Return);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    // A level typed: a named palette (none played 40 %), not a one-off.
    const quint32 d40 = st->cue(c2)->layers.first().look(KeyDimmer)->palettes.first();
    QVERIFY(!st->isInlinePalette(d40));
    QCOMPARE(m_doc->palette(d40)->name(), QString("Dimmer 40%"));
    // ⌥↑ recalls.
    QTest::keyClick(line, Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(line->text(), QString("Towers dimmer 40"));
    QTest::keyClick(line, Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(line->text(), QString("cue + \"Verse\""));
    QTest::keyClick(line, Qt::Key_Down, Qt::AltModifier);
    QTest::keyClick(line, Qt::Key_Down, Qt::AltModifier);
    QVERIFY(line->text().isEmpty());

    // Tab: the list over the line; again, the next match marked in it. Its
    // keys are ui/test/commandlist's; here, that the tab gives them to it.
    line->setText("record ");
    QTest::keyClick(line, Qt::Key_Tab);
    QTreeWidget *list = view.window()->findChild<QTreeWidget *>("commandListRows");
    QVERIFY(list != nullptr && list->isVisible());
    QCOMPARE(list->topLevelItem(0)->text(0), QString("selected"));
    QTest::keyClick(line, Qt::Key_Tab);
    QCOMPARE(line->text(), QString("record selected"));
    QTest::keyClick(line, Qt::Key_Tab);
    QCOMPARE(line->text(), QString("record running"));
    QVERIFY(list->currentItem() != nullptr && list->currentItem()->isSelected());
    QCOMPARE(list->currentItem()->text(0), QString("running"));
    // ↑ is the list's while it is open, Esc closes it first: then as before.
    QTest::keyClick(line, Qt::Key_Up);
    QCOMPARE(line->text(), QString("record selected"));
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(line->text(), QString("record "));
    QVERIFY(!list->isVisible() && (line->hasFocus() || !view.isActiveWindow()));
    // With a layer selected a line may start with an attribute.
    QVERIFY(view.selectNode(st->cue(c2)->layers.first().id, c2));
    line->setText("col");
    QTest::keyClick(line, Qt::Key_Tab);
    QCOMPARE(line->text(), QString("colour "));
    QVERIFY2(!list->findItems("Blue", Qt::MatchExactly).isEmpty(), "colours for the layer selected");
    line->clear();
    QVERIFY(!list->isVisible());
    QVERIFY(view.selectNode(c2));

    // undo: the whole last command.
    QVERIFY(view.runCommand("undo"));
    QVERIFY(st->cue(c2)->layers.isEmpty());
    Q_UNUSED(towers)
    view.hide();
}

/* Branson, 2026-10-17: a cue with one layer on two RGB pixel-bar groups,
   Colour Blue and Dimmer 19%, selected in Design -- "the truss bars aren't
   blue on the Rig Overview". The engine side, end to end: the preview runs
   the cue's scene and every head of both groups goes out blue at 19% (the
   Dimmer look scales the colour of a fixture with no dimmer channel); the
   Rig Overview's half is in monitor_test (it counted that 19% twice). In
   Operate nothing reaches the stage and the header doesn't claim it does. */
void ShowTreeView_Test::aDimmedColourOnPixelBarsReachesTheUniverse()
{
    // An RGB pixel bar with no dimmer channel: 4 heads, R G B each.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("RGB Bar 4");
    def->setType(QLCFixtureDef::LEDBarPixels);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("12ch");
    for (int h = 0; h < 4; ++h)
    {
        const QLCChannel::PrimaryColour cols[3] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue };
        QLCFixtureHead head;
        for (int k = 0; k < 3; ++k)
        {
            QLCChannel *ch = new QLCChannel();
            ch->setName(QString("%1-%2").arg(h + 1).arg(k));
            ch->setGroup(QLCChannel::Intensity);
            ch->setColour(cols[k]);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(h * 3 + k));
            head.addChannel(quint32(h * 3 + k));
        }
        mode->insertHead(-1, head);
    }
    def->addMode(mode);
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(def));
    QList<Fixture *> bars;
    for (int i = 0; i < 3; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Bar %1").arg(i + 1));
        fxi->setFixtureDefinition(def, mode);
        fxi->setUniverse(0);
        fxi->setAddress(quint32(100 + i * 12));
        QVERIFY(m_doc->addFixture(fxi));
        bars << fxi;
    }
    FixtureGroup *trussC = new FixtureGroup(m_doc);
    trussC->setName("TrussC-RGB");
    m_doc->addFixtureGroup(trussC);
    trussC->assignFixture(bars[0]->id());
    FixtureGroup *trussW = new FixtureGroup(m_doc);
    trussW->setName("T TrussW-RGB");
    m_doc->addFixtureGroup(trussW);
    trussW->assignFixture(bars[1]->id());
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 base = dimmer(48, "Base");

    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "00-preshow", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Setup");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1000, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    // Both groups dropped together: one layer, then its looks.
    QVERIFY(view.dropTargets(c1, { trussC->id(), trussW->id() }, {}));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    const quint32 layer = st->cue(c1)->layers.first().id;
    QVERIFY(view.dropPalettes(c1, layer, { blue }));
    QVERIFY(view.dropPalettes(c1, layer, { base }));
    QVERIFY(view.selectNode(c1));
    QVERIFY2(view.previewText().startsWith("▶ On the rig: ") && view.previewText().endsWith("Setup"),
             qPrintable(view.previewText()));

    auto rgb = [this](Fixture *f, int head) {
        for (int i = 0; i < 10; ++i)
        {
            m_doc->masterTimer()->timerTick();
            QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
            ua.first()->processFaders();
            m_doc->inputOutputMap()->releaseUniverses(false);
        }
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        const QByteArray v = *ua.first()->postGMValues();
        m_doc->inputOutputMap()->releaseUniverses(false);
        const int at = int(f->address()) + head * 3;
        return QColor(uchar(v.at(at)), uchar(v.at(at + 1)), uchar(v.at(at + 2)));
    };
    // Blue at 19% (48/255) on every head of both groups; the third bar dark.
    for (int b = 0; b < 2; ++b)
        for (int h = 0; h < 4; ++h)
        {
            const QColor c = rgb(bars[b], h);
            QVERIFY2(c.red() == 0 && c.green() <= 1 && qAbs(c.blue() - 48) <= 1,
                     qPrintable(QString("bar %1 head %2: %3").arg(b + 1).arg(h).arg(c.name())));
        }
    QCOMPARE(rgb(bars[2], 0), QColor(0, 0, 0));

    // An edit shows at once: Dimmer cleared, full blue.
    QVERIFY(view.clearAttribute(c1, layer, KeyDimmer));
    QCOMPARE(rgb(bars[1], 3).blue(), 255);

    // Operate: blind. The header says so, and nothing new reaches the stage.
    m_doc->setMode(Doc::Operate);
    QVERIFY(view.previewText().startsWith("Operate: changes to this cue"));
    QVERIFY(!view.previewText().contains("On the rig"));
    QCOMPARE(rgb(bars[0], 0), QColor(0, 0, 0));
    m_doc->setMode(Doc::Design);
    QCOMPARE(rgb(bars[0], 0).blue(), 255);
    view.hide();
}

static QMimeData *idsMime(const char *type, const QList<quint32> &ids)
{
    QMimeData *mime = new QMimeData();
    QByteArray data;
    QDataStream ds(&data, QIODevice::WriteOnly);
    for (quint32 id : ids)
        ds << id;
    mime->setData(QLatin1String(type), data);
    return mime;
}

/* Drag over @a w at @a at, then let go: the hint while over it, and whether
   the move was taken. */
static QString dragAndDrop(QWidget *w, const QPoint &at, QMimeData *mime, QLabel *hint,
                           Qt::KeyboardModifiers mods = Qt::NoModifier, bool *accepted = nullptr)
{
    QDragEnterEvent enter(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(w, &enter);
    QDragMoveEvent move(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(w, &move);
    if (accepted != nullptr)
        *accepted = move.isAccepted();
    const QString said = hint->text();
    QDropEvent drop(at, Qt::CopyAction, mime, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(w, &drop);
    delete mime;
    return said;
}

/* The cue page, off every row and field: its left margin, at the bottom. */
static QPoint barePage(const QWidget *page)
{
    const QPoint at(3, page->height() - 3);
    return page->childAt(at) == nullptr ? at : QPoint(-1, -1);
}

/* Branson, 2026-10-17: "When I have a cue loaded I should be able to just
   drag to the main window and it adds layers -- and onto a layer to add to
   it." The cue page takes every drop the tree does: groups on the page are
   one new layer (⌥: one each), on a layer's row join it (a carried-in
   layer is brought into the cue), palettes are cue looks or the row's
   layer's, functions play as they are. The cue stays selected. */
void ShowTreeView_Test::dropsOnTheCuePage()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    FixtureGroup *usts = group("USTs", 1, 1);
    FixtureGroup *spots = group("Spots", 2, 1);
    FixtureGroup *floor = group("Floor", 3, 1);
    FixtureGroup *side = group("Side", 4, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 red = colour(Qt::red, "Red");
    Scene *fn = new Scene(m_doc);
    fn->setName("Haze look");
    m_doc->addFunction(fn);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 bare = st->addCue(st->addCueList(prod, "Bare"), -1, "Nothing");
    Target tt;
    tt.groups << towers->id();
    st->setLayerLook(c1, st->addLayer(c1, tt), st->lookForPalette(blue));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QWidget *page = view.findChild<QWidget *>("stCuePage");
    QLabel *none = view.findChild<QLabel *>("stCueNoLayers");
    QVERIFY(page != nullptr && none != nullptr);

    // A cue with nothing in it, its own or carried in, says what to do, once:
    // no drop box (2026-12-27, "I don't think we need the target space").
    QVERIFY(view.selectNode(bare));
    QVERIFY(none->isVisible());
    QCOMPARE(none->text(), QString("No layers yet. Drag groups or fixtures here."));
    QVERIFY(!view.cueLayerList()->isVisible());

    // Cue Two: Towers carried in, a grey row of its own, and no such line.
    // The rows are behind the one line of them, opened here.
    QVERIFY(view.selectNode(c2));
    QVERIFY(!none->isVisible());
    QVERIFY(!view.cueLayerList()->isVisible());
    QVERIFY(clickCueTabOf(&view, view.cueLayerList()));
    QVERIFY(view.cueLayerList()->isVisible());
    QCOMPARE(view.cueLayerItems(), QStringList({ "⤳ Towers   Blue · tracked from 1 One" }));

    // Two groups on the page: ONE layer, the hint says so, the cue stays.
    const QPoint onPage = barePage(page);
    QVERIFY(onPage.x() >= 0);
    bool taken = false;
    {
        // The page lights up while the drag is over it, and only then.
        const QImage plain = page->grab().toImage();
        QScopedPointer<QMimeData> mime(idsMime(FixtureGroupSource::fixtureGroupMimeType(), { usts->id() }));
        QDragEnterEvent over(dragPos(onPage), Qt::CopyAction, mime.data(), Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(page, &over);
        const QImage lit = page->grab().toImage();
        QVERIFY(lit.pixel(page->width() / 2, page->height() - 4) != plain.pixel(page->width() / 2, page->height() - 4));
        QDragLeaveEvent left;
        QCoreApplication::sendEvent(page, &left);
        QCOMPARE(page->grab().toImage(), plain);
    }
    QCOMPARE(dragAndDrop(page, onPage, idsMime(FixtureGroupSource::fixtureGroupMimeType(),
                                               { usts->id(), spots->id() }), hint, Qt::NoModifier, &taken),
             QString("one layer on USTs + Spots in 2 Two (⌥: a layer for each group)"));
    QVERIFY(taken);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(st->cue(c2)->layers.first().target.groups.count(), 2);
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    QCOMPARE(view.currentId(), c2);
    QCOMPARE(st->previewedCue(), c2);           // Design: the rig shows it
    QCOMPARE(hint->text(), QString());

    // ⌥: one layer each.
    QCOMPARE(dragAndDrop(page, onPage, idsMime(FixtureGroupSource::fixtureGroupMimeType(),
                                               { floor->id(), side->id() }), hint, Qt::AltModifier),
             QString("2 new layers in 2 Two, one for each group"));
    QCOMPARE(st->cue(c2)->layers.count(), 3);
    st->undo();
    QCOMPARE(st->cue(c2)->layers.count(), 1);

    // Onto the USTs + Spots row: added to that layer.
    QListWidget *rows = view.cueLayerList();
    QCOMPARE(rows->count(), 2);
    auto rowAt = [rows](const QString &start) {
        for (int i = 0; i < rows->count(); ++i)
            if (rows->item(i)->text().startsWith(start))
                return rows->visualItemRect(rows->item(i)).center();
        return QPoint(-1, -1);
    };
    const quint32 both = st->cue(c2)->layers.first().id;
    QCOMPARE(dragAndDrop(rows->viewport(), rowAt("USTs + Spots"),
                         idsMime(FixtureGroupSource::fixtureGroupMimeType(), { floor->id() }), hint),
             QString("add Floor to layer USTs + Spots in 2 Two"));
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(st->cue(c2)->layer(both)->target.groups.count(), 3);
    QCOMPARE(view.currentId(), c2);

    // A palette on the row: that layer's look.
    QVERIFY(dragAndDrop(rows->viewport(), rowAt("USTs + Spots + Floor"),
                        idsMime(FunctionsTreeWidget::paletteDragMimeType(), { red }), hint)
            .startsWith("Red → layer USTs + Spots + Floor in 2 Two"));
    QVERIFY(st->cue(c2)->layer(both)->look(KeyColour) != nullptr);

    // Onto the carried-in Towers row: brought into the cue with Side added,
    // its Blue kept -- one undo step.
    QCOMPARE(dragAndDrop(rows->viewport(), rowAt("⤳ Towers"),
                         idsMime(FixtureGroupSource::fixtureGroupMimeType(), { side->id() }), hint),
             QString("add Side to layer Towers in 2 Two (brings it into this cue)"));
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    Target ts;
    ts.groups << towers->id() << side->id();
    {
        const CueList *l = st->cueList(list);
        const QList<ResolvedCue> rc = resolve(*l);
        const ResolvedLayer *rl = rc.at(1).layer(ts);
        QVERIFY(rl != nullptr && rl->own);
        QVERIFY(rl->values.contains(KeyColour));
        QCOMPARE(rl->values.value(KeyColour).look.palettes, QList<quint32>({ blue }));
    }
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QVERIFY(view.cueLayerItems().contains("⤳ Towers   Blue · tracked from 1 One"));

    // A palette on the page: a cue look.
    QVERIFY(dragAndDrop(page, onPage, idsMime(FunctionsTreeWidget::paletteDragMimeType(), { red }), hint)
            .startsWith("Red → cue look on 2 Two"));
    QVERIFY(st->cue(c2)->look(KeyColour) != nullptr);

    // A function on the page: played as it is.
    QCOMPARE(dragAndDrop(page, onPage, idsMime(FunctionsTreeWidget::functionDragMimeType(), { fn->id() }), hint),
             QString("played as it is in 2 Two"));
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    QVERIFY(st->cue(c2)->layers.last().target.isOpaque());

    // A click on a row opens that layer.
    QTest::mouseClick(rows->viewport(), Qt::LeftButton, Qt::NoModifier, rowAt("USTs + Spots"));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QCOMPARE(view.currentId(), both);
    view.hide();
}

/* wfaudit 2026-11-03: a drop that is refused, or would change nothing,
   says why in the drop hint -- while over the spot and after letting go --
   never just a no-drop cursor or a drop that quietly does nothing. */
void ShowTreeView_Test::refusedDropsSayWhy()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    FixtureGroup *usts = group("USTs", 1, 1);
    Scene *fn = new Scene(m_doc);
    fn->setName("Haze look");
    m_doc->addFunction(fn);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target tt;
    tt.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, tt);
    Target ft;
    ft.function = fn->id();
    const quint32 opaque = st->addLayer(c1, ft);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr);

    QScopedPointer<QMimeData> towersMime(idsMime(FixtureGroupSource::fixtureGroupMimeType(), { towers->id() }));
    QScopedPointer<QMimeData> ustsMime(idsMime(FixtureGroupSource::fixtureGroupMimeType(), { usts->id() }));
    QScopedPointer<QMimeData> fnMime(idsMime(FunctionsTreeWidget::functionDragMimeType(), { fn->id() }));

    // The reasons, in words.
    QCOMPARE(view.dropRefusal(c1, l1, towersMime.data()),
             QString("✕ Towers is already in layer Towers (⇧: a child layer on part of it)"));
    QCOMPARE(view.dropRefusal(c1, l1, fnMime.data()),
             QString("✕ A function goes on the cue, not on a layer: drop it on the cue's row"));
    QVERIFY(view.dropRefusal(c1, opaque, ustsMime.data()).startsWith("✕ Layer Haze look plays a function"));
    QCOMPARE(view.dropRefusal(invalidId(), invalidId(), ustsMime.data()),
             QString("✕ Drop it on a cue or one of its layers"));
    // What would do something has no refusal.
    QVERIFY(view.dropRefusal(c1, l1, ustsMime.data()).isEmpty());
    QVERIFY(view.dropRefusal(c1, invalidId(), towersMime.data()).isEmpty());

    // A drop that does nothing returns false and leaves the reason.
    QVERIFY(!view.dropMime(c1, l1, towersMime.data()));
    QVERIFY(view.lastDropFailure().contains("already in layer Towers"));
    QCOMPARE(st->cue(c1)->layers.count(), 2);

    // On the cue page: the Towers row refuses Towers and says so, while over
    // it and after the drop; no second Towers layer appears.
    QVERIFY(view.selectNode(c1));
    QListWidget *rows = view.cueLayerList();
    QVERIFY(clickCueTabOf(&view, rows));
    QPoint onTowers(-1, -1);
    for (int i = 0; i < rows->count(); ++i)
        if (rows->item(i)->text().contains("Towers"))
            onTowers = rows->visualItemRect(rows->item(i)).center();
    QVERIFY(onTowers.x() >= 0);
    bool taken = true;
    const QString said = dragAndDrop(rows->viewport(), onTowers,
                                     idsMime(FixtureGroupSource::fixtureGroupMimeType(), { towers->id() }),
                                     hint, Qt::NoModifier, &taken);
    Q_UNUSED(taken)     // taken as nothing (IgnoreAction), so the page doesn't make it a new layer
    QVERIFY2(said.contains("already in layer Towers"), qPrintable(said));
    QVERIFY2(hint->text().contains("already in layer Towers"), qPrintable(hint->text()));
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    view.hide();
}

/* wfaudit 2026-11-03: with several cues or layers selected, a right-click
   offers what acts on all of them, labelled with how many -- never an item
   that silently does just the clicked one. */
void ShowTreeView_Test::severalSelectedMenusActOnAll()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    FixtureGroup *usts = group("USTs", 1, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    Target ta, tb;
    ta.groups << towers->id();
    tb.groups << usts->id();
    const quint32 la = st->addLayer(c1, ta);
    const quint32 lb = st->addLayer(c1, tb);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto names = [](QMenu *m) {
        QStringList out;
        for (QAction *a : m->findChildren<QAction *>())
            out << a->objectName();
        return out;
    };
    auto text = [](QMenu *m, const char *name) {
        QAction *a = m->findChild<QAction *>(name);
        return a == nullptr ? QString() : a->text();
    };

    // Two layers selected.
    QVERIFY(view.selectNode(la, c1));
    QTreeWidgetItem *rowA = view.tree()->currentItem();
    QVERIFY(view.selectNode(lb, c1));
    rowA->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, rowA);
        QCOMPARE(text(&menu, "stDeleteLayer"), QString("Delete 2 Layers"));
        QCOMPARE(text(&menu, "stDuplicateLayer"), QString("Duplicate the Cue"));
        QCOMPARE(text(&menu, "stCopyLayer"), QString("Copy 2 Layers"));
        const QStringList all = names(&menu);
        for (const char *single : { "stRenameLayer", "stMakeLayerReusable", "stDesignEffectLayer", "stRefineLayer",
                                    "stDetachLayer", "stSplitLayer" })
            QVERIFY2(!all.contains(single), single);
        QVERIFY(all.contains("stSeveralLayers") || menu.findChild<QMenu *>("stSeveralLayers") != nullptr);
    }
    // One layer: its own full menu, as before.
    view.tree()->clearSelection();
    QVERIFY(view.selectNode(la, c1));
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.tree()->currentItem());
        QCOMPARE(text(&menu, "stDeleteLayer"), QString("Delete Layer"));
        QVERIFY(names(&menu).contains("stRenameLayer"));
    }

    // Two cues selected (One and Two): Move Down moves both, past Three.
    view.tree()->clearSelection();
    QVERIFY(view.selectNode(c1));
    QTreeWidgetItem *cueOne = view.tree()->currentItem();
    QVERIFY(view.selectNode(c2));
    cueOne->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, cueOne);
        QCOMPARE(text(&menu, "stDeleteCue"), QString("Delete 2 Cues"));
        QCOMPARE(text(&menu, "stDuplicateCue"), QString("Duplicate 2 Cues"));
        QVERIFY(!names(&menu).contains("stRecordAsNew"));
        QVERIFY(!names(&menu).contains("stCopyToLook"));
        QAction *down = menu.findChild<QAction *>("stMoveCueDown");
        QVERIFY(down != nullptr && down->isEnabled());
        QCOMPARE(down->text(), QString("Move 2 Cues Down"));
        down->trigger();
    }
    const CueList *l = st->cueList(list);
    QCOMPARE(l->cues.first().id, c3);
    QCOMPARE(l->indexOf(c1), 1);
    QCOMPARE(l->indexOf(c2), 2);
    view.hide();
}

/* The layer page: several groups dropped on it all join the layer; on a
   carried-in layer's page they bring it into the cue. The tree takes the
   same on a carried-in row. */
void ShowTreeView_Test::dropsOnTheLayerPage()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    FixtureGroup *usts = group("USTs", 1, 1);
    FixtureGroup *spots = group("Spots", 2, 1);
    FixtureGroup *floor = group("Floor", 3, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    Target tt;
    tt.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, tt);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QWidget *page = view.findChild<QWidget *>("stLayerPage");

    // Own layer: both groups join it.
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(dragAndDrop(page, QPoint(20, 20), idsMime(FixtureGroupSource::fixtureGroupMimeType(),
                                                        { usts->id(), spots->id() }), hint),
             QString("add USTs + Spots to layer Towers in 1 One"));
    QCOMPARE(st->cue(c1)->layer(l1)->target.groups.count(), 3);

    // Carried into Two: the drop brings it in, with Floor.
    Target all3;
    all3.groups << towers->id() << usts->id() << spots->id();
    QVERIFY(view.selectTracked(c2, all3.signature()));
    QCOMPARE(view.currentKind(), ShowTreeView::TrackedLayerNode);
    QCOMPARE(dragAndDrop(page, QPoint(20, 20), idsMime(FixtureGroupSource::fixtureGroupMimeType(),
                                                        { floor->id() }), hint),
             QString("add Floor to layer Towers + USTs + Spots in 2 Two (brings it into this cue)"));
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(st->cue(c2)->layers.first().target.groups.count(), 4);
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);

    // The tree: a carried-in row in Three takes groups too.
    QTreeWidget *tree = view.tree();
    QTreeWidgetItem *carried = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
            && (*it)->data(0, ShowTreeView::CueRole).toUInt() == c3)
            carried = *it;
    QVERIFY(carried != nullptr);
    tree->scrollToItem(carried);
    const QPoint at = tree->visualItemRect(carried).center();
    const Target was = view.carriedTarget(c3, carried->data(0, ShowTreeView::TargetRole).toString());
    QVERIFY(!was.isEmpty());
    FixtureGroup *side = group("Side", 4, 1);
    bool taken = false;
    QVERIFY(dragAndDrop(tree->viewport(), at, idsMime(FixtureGroupSource::fixtureGroupMimeType(), { side->id() }),
                        hint, Qt::NoModifier, &taken).endsWith("(brings it into this cue)"));
    QVERIFY(taken);
    QCOMPARE(st->cue(c3)->layers.count(), 1);
    QCOMPARE(st->cue(c3)->layers.first().target.groups.count(), 5);
    view.hide();
}

/* Bench, by hand (QLC_SHOWTREE_SYNTH=1): a made-up show the size of a real
   one -- 160 pars in 16 groups, 6 curtains, a tracking list of 200 cues of a
   few layers each -- timed: picking each cue (the engine, then the page),
   a rename, its undo and redo. Nothing asserted. */
/* Picking a cue in the tree was a pick (ShowTreeController::pickCue) and
   then a preview of the same cue (syncPreview): the curtains held where
   the list leaves them were worked out twice, half of a pick on CoupDeGras
   (2026-12-18). Six cues, the curtains set in the first: picking the last
   walks back once. */
void ShowTreeView_Test::aPickInTheTreeWorksTheCurtainsOutOnce()
{
    m_doc->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures"));
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Generic", "Stage Curtain");
    QVERIFY(def != nullptr);
    Fixture *curtain = new Fixture(m_doc);
    curtain->setName("Curtain");
    curtain->setFixtureDefinition(def, def->mode("Open + Fly"));
    curtain->setUniverse(1);
    curtain->setAddress(0);
    QVERIFY(m_doc->addFixture(curtain));
    Scene *open = new Scene(m_doc);
    open->setName("Open");
    open->setValue(curtain->id(), 0, 200);
    QVERIFY(m_doc->addFunction(open));
    FixtureGroup *g = group("Front", 0, 3);
    const quint32 half = dimmer(128, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    QList<quint32> cues;
    for (int i = 0; i < 6; ++i)
        cues << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    Target t;
    t.function = open->id();
    QVERIFY(st->addLayer(cues.first(), t) != ShowTree::invalidId());
    // A later cue lets the curtain layer go: the walk back goes to the first.
    QVERIFY(st->setTargetRelease(cues.at(1), t, true));
    Target front;
    front.groups << g->id();
    for (quint32 c : cues)
        QVERIFY(st->setTargetLook(c, front, st->lookForPalette(half)));
    m_doc->outputRuleKeeper()->rebuild();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cues.first()));
    QCoreApplication::processEvents();
    const int before = st->cueLevelsWorkedOut();
    QVERIFY(view.selectNode(cues.last()));
    QCoreApplication::processEvents();
    QCOMPARE(st->previewedCue(), cues.last());
    const int worked = st->cueLevelsWorkedOut() - before;
    // One walk back over the six (the cue page may ask once more about the
    // hazards); a pick and a preview were two.
    QVERIFY2(worked >= cues.size() && worked <= cues.size() + 2,
             qPrintable(QString("picking the last of %1 cues worked %2 out").arg(cues.size()).arg(worked)));
    view.hide();
}

/* Each cue row's tooltip (what tracks in, what the next cue receives)
   resolved the whole list again, twice a row: on CoupDeGras most of an
   undo went to rebuilding the tree that way (2026-12-18). A rebuild now
   resolves each list once; the tooltips read the same. */
void ShowTreeView_Test::aRebuildResolvesEachListOnce()
{
    FixtureGroup *a = group("A", 0, 3);
    FixtureGroup *b = group("B", 3, 3);
    const quint32 half = dimmer(128, "Half"), full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    QList<quint32> cues;
    for (int i = 0; i < 12; ++i)
    {
        cues << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
        Target t;
        t.groups << (i % 2 ? a : b)->id();
        QVERIFY(st->setTargetLook(cues.last(), t, st->lookForPalette(i % 3 ? half : full)));
    }
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QCoreApplication::processEvents();
    auto tips = [&view]() {
        QStringList out;
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            out << (*it)->toolTip(0) + QLatin1Char('|') + (*it)->toolTip(ShowTreeView::FlagsCol);
        return out;
    };
    const QStringList was = tips();
    QVERIFY(was.join(QString()).contains(QStringLiteral("Next cue receives")));
    QVERIFY(was.join(QString()).contains(QStringLiteral("Tracked in")));
    const int before = st->listsResolved();
    view.reload();
    const int resolves = st->listsResolved() - before;
    QVERIFY2(resolves <= 3, qPrintable(QString("a rebuild of 12 cues resolved the list %1 times").arg(resolves)));
    QCOMPARE(tips(), was);
    view.hide();
}

/* Every row: how deep, then all its text and data (QTreeWidgetItem::write())
   and flags, as bytes. Open and selected are the view's, not the row's. */
static QList<QByteArray> rowDump(QTreeWidget *tree)
{
    QList<QByteArray> out;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        QByteArray bytes;
        QDataStream s(&bytes, QIODevice::WriteOnly);
        int depth = 0;
        for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
            ++depth;
        s << depth;
        (*it)->write(s);
        s << int((*it)->flags()) << (*it)->isFirstColumnSpanned();
        out << bytes;
    }
    return out;
}

/* Keyboard fuzz test, 2026-12-30: held a moment too long, a key repeats, and
   every repeat was one more copy of the cue. */
void ShowTreeView_Test::aHeldKeyEditsOnce()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    for (int i = 0; i < 8; ++i)
        st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    ShowTreeView view(nullptr, m_doc);
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });
    view.setDuplicateAsker([](const QString &, bool *) { return ShowTreeView::DuplicateCopy; });
    view.resize(1200, 800);
    view.show();
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    auto cues = [&]() { return int(st->cueList(list)->cues.size()); };
    auto hold = [&](Qt::Key key, Qt::KeyboardModifiers mods) {
        QTest::simulateEvent(view.tree(), true, key, mods, QString(), false);
        for (int i = 0; i < 4; ++i)
            QTest::simulateEvent(view.tree(), true, key, mods, QString(), true);
        QTest::simulateEvent(view.tree(), false, key, mods, QString(), false);
    };

    // The last cue: a copy after it needs no room made.
    QVERIFY(view.selectNode(st->cueList(list)->cues.last().id));
    view.tree()->setFocus();
    QVERIFY(view.tree()->hasFocus());
    QTest::keyClick(view.tree(), Qt::Key_C, Qt::ControlModifier);
    hold(Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(cues(), 9);
    QVERIFY(view.selectNode(st->cueList(list)->cues.last().id));
    view.tree()->setFocus();
    hold(Qt::Key_Delete, Qt::NoModifier);
    QCOMPARE(cues(), 8);
    QVERIFY(view.selectNode(st->cueList(list)->cues.last().id));
    view.tree()->setFocus();
    hold(Qt::Key_D, Qt::ControlModifier);
    QCOMPARE(cues(), 9);
}

/* Keyboard fuzz test, 2026-12-30: Delete in Operate asks, but with its yes
   under Return and Space: the next GO took the cue out of the running show. */
void ShowTreeView_Test::whileTheShowRunsTheQuestionDefaultsToCancel()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    for (int i = 0; i < 3; ++i)
        st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    m_doc->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_doc->setMode(Doc::Design); });

    int asked = 0;
    auto row = [&view](ShowTreeView::NodeKind kind) {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind)
                return *it;
        return static_cast<QTreeWidgetItem *>(nullptr);
    };
    for (ShowTreeView::NodeKind kind : { ShowTreeView::CueNode, ShowTreeView::ListNode, ShowTreeView::ProductionNode })
    for (Qt::Key key : { Qt::Key_Space, Qt::Key_Return })
    {
        QVERIFY(row(kind) != nullptr);
        view.tree()->clearSelection();
        view.tree()->setCurrentItem(row(kind));
        QCOMPARE(view.currentKind(), kind);
        QTimer::singleShot(0, this, [&asked, key]() {
            QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box == nullptr)
                return;
            ++asked;
            QTest::keyClick(QApplication::focusWidget() != nullptr ? QApplication::focusWidget() : box, key);
            if (box->isVisible())
                box->reject();
        });
        view.slotDelete();
        QVERIFY(st->cueList(list) != nullptr);
        QCOMPARE(st->cueList(list)->cues.size(), 3);
    }
    QCOMPARE(asked, 6);
}

/* A board's jog moves the tree's selection while a question is open: yes
   then took the move of the cue the jog was on, or nothing. */
void ShowTreeView_Test::aQuestionIsAboutTheRowItNamed()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main", ShowTree::ListMode::Tracking);
    QList<quint32> cues;
    for (int i = 0; i < 3; ++i)
        cues << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    StageTarget *who = m_doc->monitorProperties()->addStageTarget();
    const quint32 target = who->id();
    QVERIFY(st->moveTargetTo(cues[0], target, QVector3D(1, 1, 0)));
    QVERIFY(st->moveTargetTo(cues[2], target, QVector3D(3, 1, 0)));
    Target light;
    light.fixtures << 7;
    const quint32 layer = st->addLayer(cues[0], light, "Wash");
    QVERIFY(layer != ShowTree::invalidId());

    ShowTreeView view(nullptr, m_doc);
    view.show();
    view.tree()->expandAll();
    m_doc->setMode(Doc::Operate);
    auto design = qScopeGuard([this]() { m_doc->setMode(Doc::Design); });
    auto rowUnder = [&view](quint32 cue, ShowTreeView::NodeKind kind) {
        QTreeWidgetItem *found = nullptr;
        for (QTreeWidgetItemIterator it(view.tree()); *it && found == nullptr; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind)
            {
                view.tree()->setCurrentItem(*it);
                if (view.currentCueId() == cue)
                    found = *it;
            }
        return found;
    };
    auto moves = [st, target](quint32 cue) {
        for (const ShowTreeController::TargetMove &m : st->cueTargetMoves(cue))
            if (m.target == target)
                return m.own;
        return false;
    };
    QVERIFY(moves(cues[0]) && moves(cues[2]));

    // The jog goes on to the last cue's own move before the yes
    int asked = 0;
    view.setConfirm([&](const QString &, const QString &text, const QString &) {
        ++asked;
        return text.contains("delete") && rowUnder(cues[2], ShowTreeView::MoveNode) != nullptr;
    });
    QVERIFY(rowUnder(cues[0], ShowTreeView::MoveNode) != nullptr);
    view.slotDelete();
    QCOMPARE(asked, 1);
    QVERIFY(!moves(cues[0]));
    QVERIFY(moves(cues[2]));

    // A layer the same
    m_doc->setMode(Doc::Design);        // one question lasts until Design
    m_doc->setMode(Doc::Operate);
    QVERIFY(rowUnder(cues[0], ShowTreeView::LayerNode) != nullptr);
    view.slotDelete();
    QCOMPARE(asked, 2);
    QCOMPARE(int(st->cue(cues[0])->layers.count()), 0);
}

/* A rebuild cleared the view and filled it again: every edit, undo and
   redo laid out and painted the whole tree, most of an undo on CoupDeGras
   once the rest was fast (2026-12-19). Now it is built off the view and
   patched in: a row that stays is the same row (its open state and place
   kept), and the tree reads exactly as one built afresh -- after a rename,
   a look changed early in a tracking list, a cue added and removed, and
   their undos and redos. */
/* Patching the rows deletes the removed cue's row in place, and the view
   then made the next cue current and selected, unseen by the page: a
   second Delete (a key repeat) took a cue nobody picked (review of the
   row patching, 2026-12-19). As when the tree was built afresh, nothing
   is left selected. */
void ShowTreeView_Test::aDeletedCueLeavesNothingSelected()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    QList<quint32> cues;
    for (int i = 0; i < 6; ++i)
        cues << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QVERIFY(view.selectNode(cues.at(2)));
    view.slotDelete();
    QCOMPARE(st->cueList(list)->cues.size(), 5);
    QVERIFY(view.tree()->selectedItems().isEmpty());
    QVERIFY(view.currentKind() != ShowTreeView::CueNode);
    view.slotDelete();                       // the key again: nothing to delete
    QCOMPARE(st->cueList(list)->cues.size(), 5);

    // Two at once, the same.
    QVERIFY(view.selectNode(cues.at(3)));
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == cues.at(4))
            (*it)->setSelected(true);
    QCOMPARE(view.tree()->selectedItems().size(), 2);
    view.slotDelete();
    QCOMPARE(st->cueList(list)->cues.size(), 3);
    QVERIFY(view.tree()->selectedItems().isEmpty());
    view.slotDelete();
    QCOMPARE(st->cueList(list)->cues.size(), 3);

    // A kept cue that was selected is selected again, and only it.
    QVERIFY(view.selectNode(cues.at(0)));
    st->addCue(list, 2, "New");
    QCOMPARE(view.currentId(), cues.at(0));
    QCOMPARE(view.tree()->selectedItems().size(), 1);
    view.hide();
}

void ShowTreeView_Test::anEditPatchesTheRowsItChanged()
{
    FixtureGroup *a = group("A", 0, 3);
    FixtureGroup *b = group("B", 3, 3);
    const quint32 half = dimmer(128, "Half"), full = dimmer(255, "Full");
    const quint32 red = colour(Qt::red, "Red");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    QList<quint32> cues;
    for (int i = 0; i < 10; ++i)
    {
        cues << st->addCue(list, i - 1, QString("Cue %1").arg(i + 1));
        Target t;
        t.groups << (i % 2 ? a : b)->id();
        QVERIFY(st->setTargetLook(cues.last(), t, st->lookForPalette(i % 3 ? half : full)));
    }
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QVERIFY(view.selectNode(cues.at(6)));
    QCoreApplication::processEvents();

    auto rowOf = [&view](quint32 id) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
                return *it;
        return nullptr;
    };
    auto readsAfresh = [this, &view]() {
        ShowTreeView again(nullptr, m_doc);
        return rowDump(view.tree()) == rowDump(again.tree());
    };
    QVERIFY(readsAfresh());

    QHash<quint32, QTreeWidgetItem *> rows;
    for (quint32 id : cues)
        rows.insert(id, rowOf(id));
    QVERIFY(st->renameNode(cues.at(4), "Renamed"));
    QCoreApplication::processEvents();
    for (quint32 id : cues)
        QCOMPARE(rowOf(id), rows.value(id));            // the same rows, not new ones
    QVERIFY(rowOf(cues.at(4))->text(0).contains("Renamed"));
    QVERIFY(rowOf(cues.at(4))->isExpanded());           // open as it was
    QCOMPARE(view.currentCueId(), cues.at(6));          // still selected
    QVERIFY(readsAfresh());

    // A look early in a tracking list: what tracks on changes below it.
    Target ta;
    ta.groups << a->id();
    QVERIFY(st->setTargetLook(cues.at(1), ta, st->lookForPalette(red)));
    QCoreApplication::processEvents();
    QCOMPARE(rowOf(cues.at(8)), rows.value(cues.at(8)));
    QVERIFY(readsAfresh());

    const quint32 added = st->addCue(list, 2, "Added");
    QCoreApplication::processEvents();
    QVERIFY(rowOf(added) != nullptr);
    QVERIFY(readsAfresh());
    QVERIFY(st->removeCue(cues.at(7)));
    QCoreApplication::processEvents();
    QVERIFY(rowOf(cues.at(7)) == nullptr);
    QVERIFY(readsAfresh());

    for (int i = 0; i < 4; ++i)
    {
        QVERIFY(st->undo());
        QCoreApplication::processEvents();
        QVERIFY2(readsAfresh(), qPrintable(QString("after undo %1").arg(i + 1)));
    }
    QCOMPARE(rowOf(cues.at(2)), rows.value(cues.at(2)));
    QVERIFY(rowOf(cues.at(4))->text(0).contains("Cue 5"));
    for (int i = 0; i < 4; ++i)
    {
        QVERIFY(st->redo());
        QCoreApplication::processEvents();
        QVERIFY2(readsAfresh(), qPrintable(QString("after redo %1").arg(i + 1)));
    }
    view.hide();
}

static QTreeWidgetItem *rowOf(QTreeWidget *tree, quint32 id);

/* Only a row with rows under it is opened on a rebuild. An empty Hits
   folder, or a list with no cues yet, must still count as open: hits
   dropped on the folder and the list's first cue show (review of the
   rebuild speed-up, 2026-12-19). */
void ShowTreeView_Test::anEmptyFolderOrListOpensForWhatIsAdded()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Later");
    const quint32 wash = st->addLook(prod, "Wash");
    const quint32 strobe = st->addLook(prod, "Strobe");
    const quint32 section = st->looksSection(prod);
    QVERIFY(st->addLookFolder(section, "Ballads"));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->setCurrentItem(nullptr);
    view.reload();
    auto folderRow = [&view]() -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LookFolderNode)
                return *it;
        return nullptr;
    };
    QVERIFY(folderRow() != nullptr);
    QCOMPARE(folderRow()->childCount(), 0);

    QVERIFY(st->setLookFolder({ wash, strobe }, "Ballads"));
    QVERIFY(folderRow() != nullptr);
    QCOMPARE(folderRow()->childCount(), 2);
    QVERIFY(folderRow()->isExpanded());

    QVERIFY(rowOf(view.tree(), list) != nullptr);
    QCOMPARE(rowOf(view.tree(), list)->childCount(), 0);
    st->addCue(list, -1, "First");
    QCOMPARE(rowOf(view.tree(), list)->childCount(), 1);
    QVERIFY(rowOf(view.tree(), list)->isExpanded());
    // Closed by hand, it stays closed.
    folderRow()->setExpanded(false);
    view.reload();
    QVERIFY(!folderRow()->isExpanded());
    view.hide();
}

void ShowTreeView_Test::aBigTreesPickAndUndoBench()
{
    if (qEnvironmentVariable("QLC_SHOWTREE_SYNTH").isEmpty())
        QSKIP("set QLC_SHOWTREE_SYNTH=1 to time a made-up big show");
    struct Stat { QList<double> ms; void add(double v) { ms << v; }
        QString text() const { if (ms.isEmpty()) return "none"; QList<double> s = ms; std::sort(s.begin(), s.end());
            double sum = 0; for (double v : s) sum += v;
            return QString("n %1 mean %2 p50 %3 p95 %4 max %5 ms").arg(s.size()).arg(sum / s.size(), 0, 'f', 2)
                .arg(s.at(s.size() / 2), 0, 'f', 2).arg(s.at(qMin(int(s.size()) - 1, int(s.size() * 0.95))), 0, 'f', 2)
                .arg(s.last(), 0, 'f', 2); } };
    m_doc->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures"));
    QLCFixtureDef *par = m_doc->fixtureDefCache()->fixtureDef("Generic", "Generic RGB");
    QLCFixtureDef *curtainDef = m_doc->fixtureDefCache()->fixtureDef("Generic", "Stage Curtain");
    QVERIFY(par != nullptr && curtainDef != nullptr);
    QList<quint32> pars;
    for (int i = 0; i < 160; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Par %1").arg(i + 1));
        f->setFixtureDefinition(par, par->modes().first());
        f->setUniverse(quint32(1 + i / 100));
        f->setAddress(quint32((i % 100) * 4));
        QVERIFY(m_doc->addFixture(f));
        pars << f->id();
    }
    QList<quint32> curtains;
    for (int i = 0; i < 6; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Curtain %1").arg(i + 1));
        f->setFixtureDefinition(curtainDef, curtainDef->mode("Open + Fly"));
        f->setUniverse(3);
        f->setAddress(quint32(i * 4));
        QVERIFY(m_doc->addFixture(f));
        curtains << f->id();
    }
    QList<quint32> groups;
    for (int g = 0; g < 16; ++g)
    {
        FixtureGroup *grp = new FixtureGroup(m_doc);
        grp->setName(QString("Group %1").arg(g + 1));
        m_doc->addFixtureGroup(grp);
        for (int i = 0; i < 10; ++i)
            grp->assignFixture(pars.at(g * 10 + i));
        groups << grp->id();
    }
    QList<quint32> colours, dimmers;
    for (int i = 0; i < 12; ++i)
        colours << colour(QColor::fromHsv(i * 30, 255, 255), QString("Colour %1").arg(i + 1));
    for (int i = 0; i < 5; ++i)
        dimmers << dimmer(50 + i * 50, QString("Level %1").arg(i + 1));
    Scene *open = new Scene(m_doc);
    open->setName("Curtains");
    for (quint32 c : curtains)
        open->setValue(c, 0, 200);
    QVERIFY(m_doc->addFunction(open));

    ShowTreeController *st = m_doc->showTree();
    st->beginBatch("bench");
    const quint32 listId = st->addCueList(st->addProduction("Show"), "Show list");
    QList<quint32> cues;
    quint32 seed = 7;
    auto rnd = [&seed](int n) { seed = seed * 1103515245u + 12345u; return int((seed >> 8) % quint32(n)); };
    for (int i = 0; i < 200; ++i)
    {
        const quint32 cue = st->addCue(listId, i - 1, QString("Cue %1").arg(i + 1));
        cues << cue;
        if (i == 0 || i % 40 == 0)
        {
            Target t;
            t.function = open->id();
            st->addLayer(cue, t);
        }
        const int layers = 3 + rnd(3);
        for (int k = 0; k < layers; ++k)
        {
            Target t;
            t.groups << groups.at(rnd(groups.size()));
            const quint32 layer = st->addLayer(cue, t);
            st->setLayerLook(cue, layer, st->lookForPalette(colours.at(rnd(colours.size()))));
            st->setLayerLook(cue, layer, st->lookForPalette(dimmers.at(rnd(dimmers.size()))));
        }
    }
    st->endBatch(true);
    m_doc->outputRuleKeeper()->rebuild();
    QCOMPARE(m_doc->mode(), Doc::Design);

    Stat engine;
    for (int pass = 0; pass < 2; ++pass)
        for (quint32 id : cues)
        {
            QElapsedTimer t;
            t.start();
            st->pickCue(id);
            engine.add(t.nsecsElapsed() / 1e6);
        }
    qInfo("engine pickCue: %s", qPrintable(engine.text()));
    QElapsedTimer t0;
    t0.start();
    int worked = st->cueLevelsWorkedOut();
    st->pickCue(cues.first());
    st->pickCue(cues.last());
    qInfo("pick last after first: %.2f ms, %d cues worked out", t0.nsecsElapsed() / 1e6,
          st->cueLevelsWorkedOut() - worked);

    {
        Stat eu;
        QVERIFY(st->renameNode(cues.at(5), QString("engine bench")));
        for (int i = 0; i < 10; ++i)
        {
            QElapsedTimer t;
            t.start();
            QVERIFY(i % 2 ? st->redo() : st->undo());
            QCoreApplication::processEvents();
            eu.add(t.nsecsElapsed() / 1e6);
        }
        qInfo("engine undo/redo (no page): %s", qPrintable(eu.text()));
    }
    ShowTreeView view(nullptr, m_doc);
    view.resize(1500, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QCoreApplication::processEvents();
    Stat sel;
    for (quint32 id : cues)
    {
        QElapsedTimer t;
        t.start();
        view.selectNode(id);
        QCoreApplication::processEvents();
        sel.add(t.nsecsElapsed() / 1e6);
    }
    qInfo("page select each cue: %s", qPrintable(sel.text()));
    Stat ren, und, red;
    for (int i = 0; i < 10; ++i)
    {
        const quint32 id = cues.at(i * cues.size() / 10);
        view.selectNode(id);
        QCoreApplication::processEvents();
        QElapsedTimer t;
        t.start();
        QVERIFY(st->renameNode(id, QString("bench %1").arg(i)));
        QCoreApplication::processEvents();
        ren.add(t.nsecsElapsed() / 1e6);
    }
    Stat und0, bld;
    for (int i = 0; i < 10; ++i)
    {
        QElapsedTimer t;
        t.start();
        QVERIFY(st->undo());
        und0.add(t.nsecsElapsed() / 1e6);
        QCoreApplication::processEvents();
        und.add(t.nsecsElapsed() / 1e6);
    }
    for (int i = 0; i < 5; ++i)
    {
        QElapsedTimer t;
        t.start();
        view.reload();
        bld.add(t.nsecsElapsed() / 1e6);
    }
    qInfo("undo call only (signals included): %s", qPrintable(und0.text()));
    qInfo("page reload: %s", qPrintable(bld.text()));
    for (int i = 0; i < 10; ++i)
    {
        QElapsedTimer t;
        t.start();
        QVERIFY(st->redo());
        QCoreApplication::processEvents();
        red.add(t.nsecsElapsed() / 1e6);
    }
    qInfo("rename: %s", qPrintable(ren.text()));
    qInfo("undo: %s", qPrintable(und.text()));
    qInfo("redo: %s", qPrintable(red.text()));
    const int reps = qEnvironmentVariableIntValue("QLC_SHOWTREE_SYNTH_LOOP");
    for (int i = 0; i < reps; ++i)
    {
        view.selectNode(cues.at(i % cues.size()));
        QCoreApplication::processEvents();
        if (i % 2) st->redo(); else st->undo();
        QCoreApplication::processEvents();
    }
    view.hide();
}

void ShowTreeView_Test::pictureOfARealShow()
{
    const QString path = qEnvironmentVariable("QLC_SHOWTREE_SHOW");
    const QString shot = qEnvironmentVariable("QLC_SHOWTREE_SHOT");
    if (path.isEmpty() || shot.isEmpty())
        QSKIP("set QLC_SHOWTREE_SHOW and QLC_SHOWTREE_SHOT to picture a real show");

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&file);
    bool loaded = false;
    while (!r.atEnd() && !loaded)
        if (r.readNextStartElement() && r.name() == QLatin1String("Engine"))
            loaded = m_doc->loadXML(r, false);
    QVERIFY(loaded);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1500, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    quint32 chaser = Function::invalidId();
    for (Function *f : m_doc->functions())
        if (f->type() == Function::ChaserType && f->name() == qEnvironmentVariable("QLC_SHOWTREE_CHASER", "Full Show"))
            chaser = f->id();
    QVERIFY(chaser != Function::invalidId());
    view.importChaser(chaser, false);
    const CueList *list = nullptr;
    for (const Production &p : m_doc->showTree()->productions())
        for (const CueList &l : p.lists)
            list = &l;
    QVERIFY(list != nullptr);
    // QLC_SHOWTREE_TRACKING=1: the list made Tracking (on the copy in
    // memory), the command line shown.
    const bool tracking = !qEnvironmentVariableIsEmpty("QLC_SHOWTREE_TRACKING");
    if (tracking)
    {
        m_doc->showTree()->setListMode(list->id, ListMode::Tracking);
        // An edit replaces the tree: read the list again.
        for (const Production &p : m_doc->showTree()->productions())
            for (const CueList &l : p.lists)
                list = &l;
    }
    const int index = qMin(2, int(list->cues.count()) - 1);
    const Cue &cue = list->cues.at(index);
    if (!cue.layers.isEmpty())
    {
        view.selectNode(cue.layers.first().id, cue.id);
        if (!cue.layers.first().looks.isEmpty())
            view.editPalette(cue.layers.first().looks.first().palettes.value(0));
    }
    else
        view.selectNode(cue.id);
    QTest::qWait(50);
    QVERIFY(view.grab().save(shot));
    view.selectNode(cue.id);
    QTest::qWait(50);
    QVERIFY(view.grab().save(QString(shot).replace(".png", "-cue.png")));
}

/* A picture of a real show's tree with its tracking expanded:
   QLC_TRACKTREE_SHOW (a .qlcc, read only) and QLC_TRACKTREE_SHOT (a .png).
   The tree pane is kept at its default share of a 1280-wide tab, every cue
   open, the second cue selected -- what tracks into it is what shows. */
void ShowTreeView_Test::pictureOfTrackingInTheTree()
{
    const QString path = qEnvironmentVariable("QLC_TRACKTREE_SHOW");
    const QString shot = qEnvironmentVariable("QLC_TRACKTREE_SHOT");
    if (path.isEmpty() || shot.isEmpty())
        QSKIP("set QLC_TRACKTREE_SHOW and QLC_TRACKTREE_SHOT to picture a show's tracking");

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&file);
    bool loaded = false;
    while (!r.atEnd() && !loaded)
        if (r.readNextStartElement() && r.name() == QLatin1String("Engine"))
            loaded = m_doc->loadXML(r, false);
    QVERIFY(loaded);

    // QLC_TRACKTREE_LONG=1: (in memory) nothing released, every cue's
    // layers carried on -- a long list of what tracks in.
    if (!qEnvironmentVariableIsEmpty("QLC_TRACKTREE_LONG"))
    {
        ShowTreeController *st = m_doc->showTree();
        QList<QPair<quint32, quint32>> released;
        for (const Production &p : st->productions())
            for (const CueList &l : p.lists)
                for (const Cue &c : l.cues)
                    for (const Layer &y : c.layers)
                        if (y.release)
                            released << qMakePair(c.id, y.id);
        for (const auto &r : released)
            QVERIFY(st->setLayerRelease(r.first, r.second, false));
    }
    QSettings().remove(QStringLiteral("showtree/splitter2"));
    QSettings().remove(QStringLiteral("showtree/badgeColumn2"));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 760);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const CueList *list = nullptr;
    for (const Production &p : m_doc->showTree()->productions())
        for (const CueList &l : p.lists)
            if (list == nullptr && l.cues.count() > 1)
                list = &l;
    QVERIFY(list != nullptr);
    view.selectNode(list->cues.at(1).id);
    view.tree()->expandAll();
    QTest::qWait(50);
    QVERIFY(view.grab().save(shot));
    QVERIFY(view.tree()->grab().save(QString(shot).replace(".png", "-tree.png")));
    // The cue row's tooltip, as text beside the picture.
    QFile tip(QString(shot).replace(".png", "-tooltip.txt"));
    QVERIFY(tip.open(QIODevice::WriteOnly));
    tip.write(view.cueTrackingTip(list->cues.at(1).id).toUtf8());
}

/****************************************************************************
 * P2 answers (2026-10-17)
 ****************************************************************************/

/* Record asks which stage when the choices differ; "Don't ask again" (or
   Settings → Show Tree) sets the default per mode, which the command line
   uses too; a word on the command line overrides it. */
void ShowTreeView_Test::recordAsksWhenTheChoicesDiffer()
{
    QSettings settings;
    const QVariant wasDesign = settings.value(ShowTreeView::recordSettingKey(false));
    const QVariant wasPerform = settings.value(ShowTreeView::recordSettingKey(true));
    settings.remove(ShowTreeView::recordSettingKey(false));
    settings.remove(ShowTreeView::recordSettingKey(true));
    QCOMPARE(ShowTreeView::recordSetting(false), QString("ask"));

    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(full));
    st->setLayerLook(c2, st->addLayer(c2, groupTarget(usts->id())), st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    QList<QList<ShowTreeView::RecordSource>> asked;
    ShowTreeView::RecordSource answer = ShowTreeView::RecordSource::Running;
    bool remember = false;
    view.setRecordAsker([&](const QList<ShowTreeView::RecordSource> &choices, ShowTreeView::RecordSource *chosen,
                            bool *dontAsk) {
        asked << choices;
        *chosen = answer;
        *dontAsk = remember;
        return true;
    });
    QToolButton *record = view.findChild<QToolButton *>("stRecord");

    // Nothing running: one choice, no question.
    QVERIFY(view.selectNode(c2));
    record->click();
    QVERIFY(asked.isEmpty());
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QCOMPARE(st->cueList(list)->cues.at(2).name, QString("Two (recorded)"));
    QVERIFY(st->undo());

    // The list runs cue One: asked, the selected and the running cue.
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    goList(m_doc, chaser);
    settleDmx(m_doc, 3);
    QVERIFY(view.selectNode(c2));
    record->click();
    QCOMPARE(asked.count(), 1);
    QCOMPARE(asked.first(), QList<ShowTreeView::RecordSource>({ ShowTreeView::RecordSource::Selected,
                                                                ShowTreeView::RecordSource::Running }));
    QCOMPARE(st->cueList(list)->cues.at(2).name, QString("One (recorded)"));
    QCOMPARE(view.currentId(), st->cueList(list)->cues.at(2).id);
    QVERIFY(st->undo());

    // "Don't ask again": the Design default is written, and used.
    remember = true;
    QVERIFY(view.selectNode(c2));
    record->click();
    QCOMPARE(asked.count(), 2);
    QCOMPARE(ShowTreeView::recordSetting(false), QString("running"));
    QCOMPARE(ShowTreeView::recordSetting(true), QString("ask"));        // Perform's is its own
    QVERIFY(st->undo());
    QVERIFY(view.selectNode(c2));
    record->click();
    QCOMPARE(asked.count(), 2);                                         // not asked
    QCOMPARE(st->cueList(list)->cues.at(2).name, QString("One (recorded)"));
    QVERIFY(st->undo());

    // The command line uses the same setting; a word overrides it.
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.runCommand("record"));
    QCOMPARE(asked.count(), 2);
    QCOMPARE(st->cue(view.currentCueId())->name, QString("One (recorded)"));
    QVERIFY(view.runCommand("undo"));
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.runCommand("record selected"));
    QCOMPARE(st->cue(view.currentCueId())->name, QString("Two (recorded)"));
    QVERIFY(view.runCommand("undo"));

    // Operate: its own setting -- still Ask.
    chaser->stop(FunctionParent::master());
    settleDmx(m_doc, 3);
    m_doc->setMode(Doc::Operate);
    st->allowOperateEdits();            // its own question: CommandPrompt_Test
    goList(m_doc, chaser);
    settleDmx(m_doc, 3);
    QVERIFY(view.selectNode(c2));
    record->click();
    QCOMPARE(asked.count(), 3);
    QCOMPARE(ShowTreeView::recordSetting(true), QString("running"));
    QVERIFY(st->undo());

    // The dialog itself: the choices as radio buttons, Perform's preselected
    // the running cue; Cancel records nothing.
    settings.remove(ShowTreeView::recordSettingKey(true));
    view.setRecordAsker(ShowTreeView::RecordAsker());
    QStringList seen;
    bool preRunning = false;
    QTimer::singleShot(0, [&]() {
        QWidget *dlg = modalOrFixtureEditor();
        if (dlg == nullptr || dlg->objectName() != "stRecordDialog")
            return;
        for (QRadioButton *rb : dlg->findChildren<QRadioButton *>())
            seen << rb->objectName();
        if (QRadioButton *rb = dlg->findChild<QRadioButton *>("stRecord:running"))
            preRunning = rb->isChecked();
        QVERIFY(dlg->findChild<QCheckBox *>("stRecordDontAsk") != nullptr);
        static_cast<QDialog *>(dlg)->reject();
    });
    QVERIFY(view.selectNode(c2));
    record->click();
    QCOMPARE(seen, QStringList({ "stRecord:selected", "stRecord:running" }));
    QVERIFY(preRunning);
    QCOMPARE(st->cueList(list)->cues.count(), 2);

    chaser->stop(FunctionParent::master());
    m_doc->setMode(Doc::Design);
    for (bool perform : { false, true })
    {
        const QVariant was = perform ? wasPerform : wasDesign;
        if (was.isValid())
            settings.setValue(ShowTreeView::recordSettingKey(perform), was);
        else
            settings.remove(ShowTreeView::recordSettingKey(perform));
    }
}

/* Several groups: ONE layer by default, a layer each as the explicit
   alternative -- dropped, from + Layer, or typed. */
void ShowTreeView_Test::severalGroupsOneLayerOrEach()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    // Both groups selected in the Library (a Library rebuild clears it).
    auto selectGroups = [&view]() {
        view.library()->clearSelection();
        for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup)
                (*it)->setSelected(true);
    };
    QVERIFY(view.selectNode(c1));
    selectGroups();
    QToolButton *add = view.findChild<QToolButton *>("stAddLayer");
    QVERIFY(add->menu() != nullptr);
    QCOMPARE(add->menu()->actions().count(), 2);
    QVERIFY(add->toolTip().contains("ONE layer"));

    QVERIFY(view.addLayersFromLibrary(false));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.groups.count(), 2);
    QVERIFY(view.selectNode(c1));
    selectGroups();
    QVERIFY(view.addLayersFromLibrary(true));
    QCOMPARE(st->cue(c1)->layers.count(), 3);

    // The drop hint says which.
    QMimeData mime;
    QByteArray data;
    {
        QDataStream ds(&data, QIODevice::WriteOnly);
        ds << towers->id() << usts->id();
    }
    mime.setData(FixtureGroupSource::fixtureGroupMimeType(), data);
    QVERIFY(view.dropHint(c1, invalidId(), &mime).contains("⌥: a layer for each group"));
    QVERIFY(view.dropHint(c1, invalidId(), &mime, true).contains("one for each group"));

    // Split from the tree: one per group; then merge the two selected.
    const quint32 both = st->cue(c1)->layers.first().id;
    QString why;
    QVERIFY2(view.splitLayer(c1, both, &why), qPrintable(why));
    QCOMPARE(st->cue(c1)->layers.count(), 4);
    view.tree()->clearSelection();
    QList<quint32> want;
    for (const Layer &l : st->cue(c1)->layers)
        if (l.target.groups == QList<quint32>({ towers->id() }))
        {
            want << l.id;
            break;
        }
    for (const Layer &l : st->cue(c1)->layers)
        if (l.target.groups == QList<quint32>({ usts->id() }))
        {
            want << l.id;
            break;
        }
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
            && want.contains((*it)->data(0, ShowTreeView::IdRole).toUInt()))
            (*it)->setSelected(true);
    quint32 cue = invalidId();
    const QList<quint32> sel = view.selectedLayers(&cue);
    QCOMPARE(cue, c1);
    QCOMPARE(QSet<quint32>(sel.begin(), sel.end()), QSet<quint32>(want.begin(), want.end()));
    const quint32 merged = view.mergeLayers(cue, sel, &why);
    QVERIFY2(merged != invalidId(), qPrintable(why));
    QCOMPARE(st->cue(c1)->layers.count(), 3);
    QCOMPARE(view.currentId(), merged);
}

/* A value picked reuses the palette playing exactly it; else a one-off with
   "Make reusable" right on its row -- one click names and files it. */
void ShowTreeView_Test::aPickedValueReusesAPalette()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 i30 = dimmer(77, "Intensity 30%");
    m_doc->palette(i30)->setPath("Palettes/Dimmer");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.setOneOffDimmer(c1, l1, 30));
    QCOMPARE(st->cue(c1)->layer(l1)->look(KeyDimmer)->palettes, QList<quint32>({ i30 }));
    QCOMPARE(view.recentPalettes().first(), i30);

    // 31 %: none plays it -- a one-off, with Make reusable by it.
    QVERIFY(view.setOneOffDimmer(c1, l1, 31));
    const quint32 pid = st->cue(c1)->layer(l1)->look(KeyDimmer)->palettes.first();
    QVERIFY(st->isInlinePalette(pid));
    QVERIFY(view.selectNode(l1, c1));
    QLabel *reuse = view.findChild<QLabel *>("stReuse:Dimmer");
    QVERIFY(reuse != nullptr);
    QVERIFY(reuse->toolTip().contains("Intensity 31%"));
    emit reuse->linkActivated("reuse");
    QVERIFY(!st->isInlinePalette(pid));
    QCOMPARE(m_doc->palette(pid)->name(), QString("Intensity 31%"));
    QCOMPARE(m_doc->palette(pid)->path(), QString("Palettes/Dimmer"));
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(view.findChild<QLabel *>("stReuse:Dimmer") == nullptr
            || !view.findChild<QLabel *>("stReuse:Dimmer")->isVisibleTo(&view));
}

/* Closes every modal box that opens while it lives, noting its object name
   and text: the tests never wait on a dialog. @a answer may fill one in and
   accept it instead (return true). */
class ModalCloser final : public QObject
{
public:
    explicit ModalCloser(std::function<bool(QWidget *)> answer = nullptr)
        : m_answer(answer)
    {
        connect(&m_timer, &QTimer::timeout, this, [this]() {
            QWidget *w = modalOrFixtureEditor();
            if (w == nullptr)
                w = QApplication::activePopupWidget();
            if (w == nullptr)
                return;
            if (QMessageBox *mb = qobject_cast<QMessageBox *>(w))
                seen << QStringLiteral("%1|%2|%3").arg(mb->objectName(), mb->text(), mb->informativeText());
            else
                seen << w->objectName();
            if (m_answer && m_answer(w))
                return;
            if (QDialog *d = qobject_cast<QDialog *>(w))
                d->reject();
            else
                w->close();
        });
        m_timer.start(20);
    }
    QStringList seen;

private:
    QTimer m_timer;
    std::function<bool(QWidget *)> m_answer;
};

static QTreeWidgetItem *rowOf(QTreeWidget *tree, int kind, quint32 id, quint32 cueId = invalidId())
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id
            && (cueId == invalidId() || (*it)->data(0, ShowTreeView::CueRole).toUInt() == cueId))
            return *it;
    return nullptr;
}

/* + Layer with a Library folder highlighted said to select a group, as if
   nothing was; an empty show was sent to Upgrade This Show… with no chaser
   to upgrade and no such button. */
void ShowTreeView_Test::theEmptyPagesSayWhatCanBeDone()
{
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(st->productions().isEmpty());
    view.updateInspector();
    QVERIFY2(view.m_emptyPage->text().contains("+ Production"), qPrintable(view.m_emptyPage->text()));
    QVERIFY2(!view.m_emptyPage->text().contains("Upgrade"), qPrintable(view.m_emptyPage->text()));

    FixtureGroup *towers = group("Towers", 0, 2);
    towers->setPath("Rig");
    const quint32 cue = st->addCue(st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking), -1, "One");
    QVERIFY(view.selectNode(cue));
    QTreeWidgetItem *row = nullptr;
    QTRY_VERIFY((row = rowOf(view.library(), ShowTreeView::LibGroup, towers->id())) != nullptr
                && row->parent()->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibFolder);
    view.library()->clearSelection();
    view.library()->setCurrentItem(row->parent());
    QString said;
    QTimer::singleShot(0, this, [&said]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        {
            said = box->text();
            box->close();
        }
    });
    QVERIFY(!view.addLayersFromLibrary(false));
    QVERIFY2(said.contains("is a folder"), qPrintable(said));
}

/* A click on a tree row as the mouse does it, with @a mods (⌘ is Control
   to Qt). */
static void clickRow(QTreeWidget *tree, QTreeWidgetItem *item, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QVERIFY(item != nullptr);
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    tree->scrollToItem(item);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, mods, tree->visualItemRect(item).center());
}

/* Merge layers by mouse: ⌘-click and ⇧-click select several layers of one
   cue; the header's Merge and the context menu's take them. The page, the
   preview and the rest still follow the row clicked last. */
void ShowTreeView_Test::mergeLayersBySelectingThem()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 red = colour(Qt::red, "Red");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target both;
    both.groups = { towers->id(), usts->id() };
    const quint32 l1 = st->addLayer(c1, both);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));
    QList<quint32> made;
    QVERIFY(st->splitLayer(c1, l1, &made));
    QCOMPARE(made.count(), 2);
    const quint32 c2Layer = st->addLayer(c2, groupTarget(towers->id()));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QToolButton *merge = view.findChild<QToolButton *>("stMerge");
    QVERIFY(merge != nullptr);
    QVERIFY(tree->selectionMode() == QAbstractItemView::ExtendedSelection);

    // One click: one row; Merge has nothing to take.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, made[0], c1));
    QCOMPARE(tree->selectedItems().count(), 1);
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QVERIFY(!merge->isEnabled());

    // ⌘-click the other: both selected, the page shows the one clicked.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, made[1], c1), Qt::ControlModifier);
    QCOMPARE(tree->selectedItems().count(), 2);
    QCOMPARE(view.currentId(), made[1]);
    QCOMPARE(view.currentCueId(), c1);
    QCOMPARE(view.findChild<QStackedWidget *>("stInspector")->currentWidget()->objectName(),
             QString("stLayerPage"));
    QVERIFY(merge->isEnabled());
    QCOMPARE(st->previewedCue(), c1);

    // The context menu offers it too, enabled.
    {
        bool sawMerge = false, enabled = false;
        ModalCloser closer([&](QWidget *w) {
            if (QMenu *m = qobject_cast<QMenu *>(w))
                for (QAction *a : m->actions())
                    if (a->objectName() == QLatin1String("stMergeLayers"))
                    {
                        sawMerge = true;
                        enabled = a->isEnabled();
                    }
            return false;
        });
        QTreeWidgetItem *row = rowOf(tree, ShowTreeView::LayerNode, made[1], c1);
        QMetaObject::invokeMethod(&view, "slotTreeContextMenu",
                                  Q_ARG(QPoint, tree->visualItemRect(row).center()));
        QVERIFY(sawMerge);
        QVERIFY(enabled);
        QCOMPARE(tree->selectedItems().count(), 2);   // the right-click kept the selection
    }

    // A layer of another cue in it: not mergeable.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, c2Layer, c2), Qt::ControlModifier);
    QCOMPARE(tree->selectedItems().count(), 3);
    QVERIFY(!merge->isEnabled());
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, c2Layer, c2), Qt::ControlModifier);
    QVERIFY(merge->isEnabled());

    // Merge: one layer again, selected; one undo step.
    const QString undoBefore = st->undoText();
    merge->click();
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.groups.count(), 2);
    QCOMPARE(view.currentId(), st->cue(c1)->layers.first().id);
    QCOMPARE(tree->selectedItems().count(), 1);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    QCOMPARE(st->undoText(), undoBefore);

    // ⇧-click selects the range; a merge that would change a look is
    // refused with the reason.
    QVERIFY(st->setLayerLook(c1, made[1], st->lookForPalette(red)));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, made[0], c1));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, made[1], c1), Qt::ShiftModifier);
    QCOMPARE(tree->selectedItems().count(), 2);
    QVERIFY(merge->isEnabled());
    {
        ModalCloser closer;
        merge->click();
        QCOMPARE(closer.seen.count(), 1);
        QVERIFY2(closer.seen.first().contains("Colour"), qPrintable(closer.seen.first()));
    }
    QCOMPARE(st->cue(c1)->layers.count(), 2);
}

/* Several rows selected: Delete takes the cues and layers in one undo step
   (a list or production only on its own); several cues dragged together
   are refused, said in the hint. */
void ShowTreeView_Test::severalRowsSelectedDeleteAndDrag()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    const quint32 lt = st->addLayer(c1, groupTarget(towers->id()));
    const quint32 lu = st->addLayer(c1, groupTarget(usts->id()));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    // Two layers and a cue: one step.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lt, c1));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lu, c1), Qt::ControlModifier);
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c3), Qt::ControlModifier);
    QCOMPARE(tree->selectedItems().count(), 3);
    view.findChild<QToolButton *>("stDelete")->click();
    QVERIFY(st->cue(c1)->layers.isEmpty());
    QVERIFY(st->cue(c3) == nullptr);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    QVERIFY(st->cue(c3) != nullptr);

    // A list among them: refused, said, nothing gone.
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c2));
    clickRow(tree, rowOf(tree, ShowTreeView::ListNode, list), Qt::ControlModifier);
    {
        ModalCloser closer;
        view.findChild<QToolButton *>("stDelete")->click();
        QCOMPARE(closer.seen.count(), 1);
        QVERIFY(closer.seen.first().contains("on its own"));
    }
    QVERIFY(st->cueList(list) != nullptr && st->cue(c2) != nullptr);

    // Two cues dragged with Alt (include) onto a third: refused, and the
    // hint says why.
    QMimeData *mime = new QMimeData();
    QByteArray data;
    {
        QDataStream ds(&data, QIODevice::WriteOnly);
        ds << c1 << c2;
    }
    mime->setData(ShowTreeView::cueMimeType(), data);
    QTreeWidgetItem *onto = rowOf(tree, ShowTreeView::CueNode, c3);
    tree->scrollToItem(onto);
    const QRect rect = tree->visualItemRect(onto);
    const QPoint at(rect.center().x(), rect.top() + rect.height() * 3 / 4);     // its lower half: after it
    {
        QDragEnterEvent enter(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, Qt::AltModifier);
        QCoreApplication::sendEvent(tree->viewport(), &enter);
        QDragMoveEvent move(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, Qt::AltModifier);
        QCoreApplication::sendEvent(tree->viewport(), &move);
        QVERIFY(!move.isAccepted());
        QVERIFY(view.findChild<QLabel *>("stDropHint")->text().contains("one cue at a time"));
        QDropEvent drop(at, Qt::MoveAction, mime, Qt::LeftButton, Qt::AltModifier);
        QCoreApplication::sendEvent(tree->viewport(), &drop);
        QCOMPARE(st->cueList(list)->indexOf(c1), 0);
        QCOMPARE(st->cueList(list)->indexOf(c2), 1);
        QCOMPARE(st->cueList(list)->indexOf(c3), 2);
        QVERIFY(st->cue(c3)->includes.isEmpty());
    }

    // Without Alt they move as a block after it, renumbered; the hint says
    // where and as what first.
    const QString c3Number = st->cue(c3)->number;
    QDragEnterEvent enter(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &enter);
    QDragMoveEvent move(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &move);
    QVERIFY(move.isAccepted());
    QVERIFY(view.findChild<QLabel *>("stDropHint")->text().startsWith("Move 2 cues after"));
    QDropEvent drop(at, Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &drop);
    QCOMPARE(st->cueList(list)->indexOf(c3), 0);
    QCOMPARE(st->cueList(list)->indexOf(c1), 1);
    QCOMPARE(st->cueList(list)->indexOf(c2), 2);
    QCOMPARE(st->cue(c3)->number, c3Number);
    QVERIFY(compareCueNumbers(st->cue(c1)->number, c3Number) > 0);
    QVERIFY(compareCueNumbers(st->cue(c2)->number, st->cue(c1)->number) > 0);
    QVERIFY(st->undo());
    // Onto a cue (dropCue): before it moving up, as the drag's upper half.
    QCOMPARE(view.cueDropHint(c3, c1, false), view.cuesDropHint({ c3 }, c1, false));
    delete mime;
}

/* One rule: a new list is Tracking, by mouse (+ Cue list) and typed; an
   imported one Non-tracking (D12). */
void ShowTreeView_Test::aNewCueListIsTracking()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(prod));
    {
        ModalCloser closer([](QWidget *w) {
            QInputDialog *d = qobject_cast<QInputDialog *>(w);
            if (d == nullptr)
                return false;
            d->setTextValue("01-Opener");
            d->accept();
            return true;
        });
        view.findChild<QToolButton *>("stNewList")->click();
    }
    QCOMPARE(view.currentKind(), ShowTreeView::ListNode);
    const CueList *mouse = st->cueList(view.currentId());
    QVERIFY(mouse != nullptr);
    QCOMPARE(mouse->name, QString("01-Opener"));
    QVERIFY(mouse->mode == ListMode::Tracking);
    QCOMPARE(view.findChild<QComboBox *>("stListMode")->currentIndex(), 1);

    QVERIFY(view.runCommand("list \"02-Typed\""));
    QCOMPARE(view.currentKind(), ShowTreeView::ListNode);
    QVERIFY(st->cueList(view.currentId())->mode == ListMode::Tracking);

    Chaser *chaser = new Chaser(m_doc);
    chaser->setName("Old");
    m_doc->addFunction(chaser);
    view.importChaser(chaser->id(), false);
    QVERIFY(st->cueList(view.currentId()) != nullptr);
    QVERIFY(st->cueList(view.currentId())->mode == ListMode::NonTracking);
}

/* D13: a generated function is edited in the Show Tree. Its chaser opens
   locked (steps and name; its playback settings and testing stay), with
   Show in Show Tree; deleting, renaming or adding to it elsewhere is
   refused with the same words; a layer's scene can be detached. */
void ShowTreeView_Test::generatedFunctionsAreLockedElsewhere()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));
    const quint32 chaserId = st->cueList(list)->chaser;
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(chaserId));
    QVERIFY(chaser != nullptr && chaser->isVisible());
    const quint32 collId = st->cue(c1)->collection;
    const Collection *coll = qobject_cast<const Collection *>(m_doc->function(collId));
    QVERIFY(coll != nullptr && coll->functions().count() == 1);
    const quint32 sceneId = coll->functions().first();
    Scene *plain = new Scene(m_doc);
    plain->setName("Plain");
    m_doc->addFunction(plain);
    const QString locked = ShowTreeController::lockedText();

    ShowTreeView view(nullptr, m_doc);
    QCOMPARE(ShowTreeView::instance(), &view);

    // Function Manager: the chaser's row isn't renamed in place; its editor
    // opens locked; Delete is refused.
    {
        FunctionManager fm(nullptr, m_doc);
        FunctionsTreeWidget *ftree = fm.findChild<FunctionsTreeWidget *>();
        QVERIFY(ftree != nullptr);
        QTreeWidgetItem *row = ftree->functionItem(chaser);
        QVERIFY(row != nullptr);
        QVERIFY(!(row->flags() & Qt::ItemIsEditable));
        QVERIFY(row->toolTip(0).contains(locked));
        QVERIFY(QMetaObject::invokeMethod(&fm, "slotTreeItemDoubleClicked", Q_ARG(QTreeWidgetItem *, row)));
        ChaserEditor *ed = fm.findChild<ChaserEditor *>();
        QVERIFY(ed != nullptr);
        QVERIFY(ed->isLocked());
        QVERIFY(!ed->m_add->isEnabled());
        QVERIFY(!ed->m_remove->isEnabled());
        QVERIFY(!ed->m_raise->isEnabled());
        QVERIFY(ed->m_nameEdit->isReadOnly());
        QVERIFY(ed->m_tree->editTriggers() == QAbstractItemView::NoEditTriggers);
        QVERIFY(ed->m_singleShot->isEnabled() && ed->m_loop->isEnabled());   // run order: the user's
        QVERIFY(ed->m_testPlayButton->isEnabled());                           // it still plays
        QLabel *text = ed->findChild<QLabel *>("stLockedText");
        QVERIFY(text != nullptr && text->text().contains(locked.toHtmlEscaped()));
        QPushButton *reveal = ed->findChild<QPushButton *>("stLockedReveal");
        QVERIFY(reveal != nullptr && reveal->isEnabled());
        reveal->click();
        QCOMPARE(view.currentKind(), ShowTreeView::ListNode);
        QCOMPARE(view.currentId(), list);

        ftree->clearSelection();
        row = ftree->functionItem(chaser);
        row->setSelected(true);
        ModalCloser closer;
        QVERIFY(QMetaObject::invokeMethod(&fm, "slotDelete"));
        QCOMPARE(closer.seen.count(), 1);
        QVERIFY(closer.seen.first().startsWith("stLockedMessage|" + locked));
        QVERIFY(m_doc->function(chaserId) != nullptr);
    }

    // The Programming tab: the same editor, locked; delete and add-to
    // refused.
    {
        ProgrammingManager pm(nullptr, m_doc);
        pm.showFunction(chaserId);
        ChaserEditor *ed = pm.findChild<ChaserEditor *>();
        QVERIFY(ed != nullptr && ed->isLocked());
        ModalCloser closer;
        pm.deleteFunctions({ chaserId });
        QVERIFY(m_doc->function(chaserId) != nullptr);
        // (Adding to a collection was the old function tree's; the outline
        // holds scenes only, docs/design/PROGRAMMING_REDESIGN.md P1.)
        QCOMPARE(closer.seen.count(), 1);
        // A plain function is deleted as ever.
        pm.deleteFunctions({ plain->id() });
    }

    // A VC widget's live edit: locked too.
    {
        FunctionLiveEditDialog dlg(m_doc, chaserId, nullptr);
        ChaserEditor *ed = dlg.findChild<ChaserEditor *>();
        QVERIFY(ed != nullptr && ed->isLocked());
    }

    // A layer's scene: its bar offers Detach, which makes a plain scene the
    // layer then plays as it is -- one undo step.
    quint32 detached = Function::invalidId();
    QWidget *bar = ShowTreeView::lockedBanner(nullptr, m_doc, sceneId, [&](quint32 sid) { detached = sid; });
    QPushButton *detach = bar->findChild<QPushButton *>("stLockedDetach");
    QVERIFY(detach != nullptr);
    detach->click();
    QVERIFY(detached != Function::invalidId());
    QVERIFY(!st->isGenerated(detached));
    QCOMPARE(st->cue(c1)->layer(l1)->target.function, detached);
    delete bar;
    QVERIFY(st->undo());
    QVERIFY(m_doc->function(detached) == nullptr);
    QCOMPARE(st->cue(c1)->layer(l1)->target.groups, QList<quint32>({ towers->id() }));
    // A chaser has no Detach.
    bar = ShowTreeView::lockedBanner(nullptr, m_doc, chaserId, [](quint32) {});
    QVERIFY(bar->findChild<QPushButton *>("stLockedDetach") == nullptr);
    delete bar;
}

/* The tree's state as an undo must give it back: the productions (a
   remade cue's Collection id aside), every palette and whether it is a
   one-off, and every function the tree didn't make. */
static QString treeState(Doc *doc)
{
    ShowTreeController *st = doc->showTree();
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    w.writeStartDocument();
    w.writeStartElement("S");
    for (const GroupSet &gs : st->groupSets())
        ShowTree::saveXML(&w, gs);
    for (const ReusableLayer &r : st->reusableLayers())
        ShowTree::saveXML(&w, r);
    for (const ReusableCue &r : st->reusableCues())
        ShowTree::saveXML(&w, r);
    for (const Production &p : st->productions())
        ShowTree::saveXML(&w, p);
    w.writeEndElement();
    w.writeEndDocument();
    QString out = QString::fromUtf8(xml);
    out.remove(QRegularExpression(QStringLiteral(" Collection=\"\\d+\"")));
    QList<quint32> pids;
    for (const QLCPalette *p : doc->palettes())
        pids << p->id();
    std::sort(pids.begin(), pids.end());
    for (quint32 id : pids)
    {
        const QLCPalette *p = doc->palette(id);
        out += QStringLiteral("\nP %1 %2 %3 %4 %5").arg(id).arg(p->name(), p->path())
               .arg(st->isInlinePalette(id)).arg(p->values().count() > 0 ? p->values().first().toString() : QString());
    }
    QList<quint32> fids;
    for (const Function *f : doc->functions())
        if (!st->isGenerated(f->id()))
            fids << f->id();
    std::sort(fids.begin(), fids.end());
    for (quint32 id : fids)
        out += QStringLiteral("\nF %1 %2 %3").arg(id).arg(doc->function(id)->name(), doc->function(id)->path());
    for (FixtureGroup *g : doc->fixtureGroups())        // by id
        out += QStringLiteral("\nG ") + QString::fromUtf8(ShowTreeController::groupXml(g));
    return out;
}

/* D22: every action in the tab is one undo step -- one undo gives back the
   state before it exactly, and redo the state after. Walked by the mouse
   (drops, pickers, clicks) and by typed commands. */
void ShowTreeView_Test::everyActionIsOneUndoStep()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *pars = group("Pars", 4, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 i45 = dimmer(115, "Intensity 45%");
    m_doc->palette(i45)->setPath("Palettes/Dimmer");
    Scene *haze = new Scene(m_doc);
    haze->setName("Haze");
    haze->setValue(m_fixtures[5], 0, 100);
    m_doc->addFunction(haze);
    Scene *smoke = new Scene(m_doc);
    smoke->setName("Smoke");
    smoke->setValue(m_fixtures[4], 0, 50);
    m_doc->addFunction(smoke);
    // A chaser of a scene of groups to import.
    Scene *look = new Scene(m_doc);
    look->setName("Look");
    look->addFixtureGroup(pars->id());
    look->addPalette(i45);
    m_doc->addFunction(look);
    Collection *step = new Collection(m_doc);
    step->setName("0.0.1-Step");
    step->addFunction(look->id());
    m_doc->addFunction(step);
    Chaser *old = new Chaser(m_doc);
    old->setName("Old");
    m_doc->addFunction(old);
    old->addStep(ChaserStep(step->id()));

    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L");     // Tracking
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setRecordAsker([](const QList<ShowTreeController::RecordSource> &, ShowTreeController::RecordSource *chosen,
                           bool *) {
        *chosen = ShowTreeController::RecordSource::Selected;
        return true;
    });

    // Nothing here asks; were it to, the test says so rather than waits.
    ModalCloser closer;
    int walked = 0;
    auto oneStep = [&](const char *what, const std::function<bool()> &action) -> bool {
        const QString before = treeState(m_doc);
        if (!action())
        {
            qWarning() << what << "did nothing";
            return false;
        }
        const QString after = treeState(m_doc);
        if (after == before)
        {
            qWarning() << what << "changed nothing";
            return false;
        }
        if (!st->undo() || treeState(m_doc) != before)
        {
            qWarning() << what << ": one undo didn't give back the state before it";
            return false;
        }
        if (!st->redo() || treeState(m_doc) != after)
        {
            qWarning() << what << ": redo didn't give back the state after it";
            return false;
        }
        ++walked;
        return true;
    };
    auto layerOn = [&](quint32 cue, quint32 g) -> quint32 {
        for (const Layer &l : st->cue(cue)->layers)
            if (l.target.groups.contains(g))
                return l.id;
        return invalidId();
    };

    // Drops
    QVERIFY(oneStep("a drop of two groups", [&] { return view.dropTargets(c1, { towers->id(), usts->id() }, {}); }));
    const quint32 both = layerOn(c1, towers->id());
    QVERIFY(oneStep("a colour and a dimmer dropped together", [&] {
        return view.dropPalettes(c1, both, { blue, i45 });
    }));
    QVERIFY(oneStep("Split", [&] { return view.splitLayer(c1, both); }));
    QVERIFY(oneStep("Merge, by selecting", [&] {
        view.tree()->clearSelection();
        clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::LayerNode, layerOn(c1, towers->id()), c1));
        clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::LayerNode, layerOn(c1, usts->id()), c1),
                 Qt::ControlModifier);
        view.findChild<QToolButton *>("stMerge")->click();
        return st->cue(c1)->layers.count() == 1;
    }));
    const quint32 merged = layerOn(c1, towers->id());
    QVERIFY(oneStep("an ⌥-drop: a layer each", [&] {
        return view.dropTargets(c2, { pars->id() }, { m_fixtures[0] }, true);
    }));
    QVERIFY(oneStep("two functions dropped together", [&] {
        return view.dropFunctions(c1, { haze->id(), smoke->id() });
    }));
    QVERIFY(oneStep("groups dropped on a layer", [&] {
        return view.dropTargetsOnLayer(c1, merged, { pars->id() }, {});
    }));
    QVERIFY(oneStep("a fixture dropped on a carried-in layer", [&] {
        const Target carried = st->cue(c1)->layer(merged)->target;
        return view.dropTargetsOnTracked(c2, carried, {}, { m_fixtures[5] });
    }));
    QVERIFY(oneStep("a palette dropped on a cue (a cue look)", [&] {
        return view.dropPalettes(c2, invalidId(), { blue });
    }));
    // The ⋯ pickers
    QVERIFY(oneStep("Level… to a one-off", [&] { return view.setOneOffDimmer(c1, merged, 31); }));
    QVERIFY(oneStep("Make reusable, the row's link", [&] {
        view.selectNode(merged, c1);
        QLabel *reuse = view.findChild<QLabel *>("stReuse:Dimmer");
        if (reuse == nullptr)
            return false;
        emit reuse->linkActivated("reuse");
        return true;
    }));
    QVERIFY(oneStep("Colour… to a one-off", [&] { return view.setOneOffColour(c1, merged, QColor(1, 2, 3)); }));
    QVERIFY(oneStep("Make reusable…, named by hand", [&] {
        const quint32 pid = st->cue(c1)->layer(merged)->look(KeyColour)->palettes.first();
        return st->makeReusable(pid, "Mine", "Palettes/Mine");
    }));
    QVERIFY(oneStep("Level… reusing a palette", [&] { return view.setOneOffDimmer(c1, merged, 45); }));
    QVERIFY(oneStep("None (off here)", [&] { return view.setAttributeNone(c1, merged, KeyColour); }));
    QVERIFY(oneStep("Clear (inherit)", [&] { return view.clearAttribute(c1, merged, KeyColour); }));
    // The pages and the context menu
    QVERIFY(oneStep("the cue's name", [&] {
        view.selectNode(c2);
        QLineEdit *name = view.findChild<QLineEdit *>("stCueName");
        name->setText("Second");
        emit name->editingFinished();
        return st->cue(c2)->name == QLatin1String("Second");
    }));
    QVERIFY(oneStep("the cue's mode", [&] { return st->setCueMode(c2, CueMode::Block); }));
    QVERIFY(oneStep("the list's mode", [&] {
        view.selectNode(list);
        QComboBox *mode = view.findChild<QComboBox *>("stListMode");
        mode->setCurrentIndex(0);
        emit mode->activated(0);    // as a pick from the list does
        return st->cueList(list)->mode == ListMode::NonTracking;
    }));
    QVERIFY(oneStep("the base cue", [&] { return st->setBaseCue(list, c1); }));
    QVERIFY(oneStep("Release", [&] {
        view.selectNode(merged, c1);
        view.findChild<QCheckBox *>("stLayerRelease")->click();
        return st->cue(c1)->layer(merged)->release;
    }));
    QVERIFY(oneStep("an include", [&] { return st->addInclude(c2, c1); }));
    QVERIFY(oneStep("a cue dropped on another (moved)", [&] { return view.dropCue(c2, c1, false); }));
    QVERIFY(oneStep("+ Cue", [&] {
        view.selectNode(c1);
        view.findChild<QToolButton *>("stNewCue")->click();
        return st->cueList(list)->cues.count() == 3;
    }));
    QVERIFY(oneStep("Record", [&] { return view.recordFrom(c1) != invalidId(); }));
    QVERIFY(oneStep("Duplicate cue", [&] { return st->duplicateCue(c1) != invalidId(); }));
    QVERIFY(oneStep("Rename a layer", [&] { return st->renameNode(merged, "Front"); }));
    QVERIFY(oneStep("Detach to Plain Scene", [&] {
        return st->detachLayer(c2, layerOn(c2, pars->id())) != Function::invalidId();
    }));
    QVERIFY(oneStep("Delete a layer", [&] {
        if (!view.selectNode(merged, c1))
            return false;
        view.findChild<QToolButton *>("stDelete")->click();
        return st->cue(c1)->layer(merged) == nullptr;
    }));
    QVERIFY(oneStep("Delete several rows", [&] {
        view.tree()->clearSelection();
        clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::CueNode, c1));
        clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::CueNode, c2), Qt::ControlModifier);
        view.findChild<QToolButton *>("stDelete")->click();
        return st->cue(c1) == nullptr && st->cue(c2) == nullptr;
    }));
    QVERIFY(oneStep("+ Production", [&] { return st->addProduction("Q") != invalidId(); }));
    QVERIFY(oneStep("Import chaser", [&] {
        view.importChaser(old->id(), false);
        return st->productions().count() == 3;
    }));
    // Typed: each command one step.
    QVERIFY(view.selectNode(list));
    for (const char *line : { "cue + \"Typed\"", "Towers colour Blue dimmer 45", "Towers USTs dimmer 45",
                              "Pars, USTs colour Blue", "cue look colour Blue", "block", "base",
                              "release Towers", "function Haze, Smoke", "Towers dimmer none",
                              "Towers dimmer clear", "dup", "record selected", "cue + \"Again\"" })
        QVERIFY2(oneStep(line, [&] {
                     // Undo and redo leave the selection where they find it:
                     // back on the list's last cue, as a user would be.
                     view.selectNode(st->cueList(list)->cues.last().id);
                     return view.runCommand(QString::fromUtf8(line));
                 }),
                 qPrintable(QStringLiteral("%1: %2").arg(QString::fromUtf8(line), view.commandMessage())));
    const QString include = QStringLiteral("include %1").arg(st->cueList(list)->cues.first().number);
    QVERIFY2(oneStep("include", [&] {
                 view.selectNode(st->cueList(list)->cues.last().id);
                 return view.runCommand(include);
             }), qPrintable(include + ": " + view.commandMessage()));
    // P3: group sets, child layers, rename in place, overlap.
    quint32 wings = invalidId();
    QVERIFY(oneStep("Make set", [&] {
        wings = st->addGroupSet("Wings", { towers->id(), usts->id() });
        return wings != invalidId();
    }));
    QVERIFY(oneStep("a set's members", [&] { return st->setGroupSetMembers(wings, { towers->id() }); }));
    QVERIFY(oneStep("rename a set", [&] { return st->renameGroupSet(wings, "Wing"); }));
    const quint32 last = st->cueList(list)->cues.last().id;
    QVERIFY(oneStep("a set dropped on a cue", [&] { return view.dropTargets(last, {}, {}, false, { wings }); }));
    QVERIFY(oneStep("a set ⌥-dropped: a layer per member", [&] {
        return view.dropTargets(last, {}, {}, true, { wings });
    }));
    quint32 big = invalidId();
    QVERIFY(oneStep("a layer for children", [&] {
        big = st->addLayer(last, Target { { pars->id() }, {}, {}, 0xFFFFFFFF });
        return big != invalidId();
    }));
    QVERIFY(oneStep("a child layer by ⇧-drop", [&] {
        return view.dropChildLayers(last, big, {}, { m_fixtures[4] });
    }));
    QVERIFY(oneStep("overlap: mix", [&] { return st->setCueMixOverlap(last, true); }));
    QVERIFY(oneStep("rename in place (Return)", [&] {
        view.selectNode(big, last);
        view.tree()->setFocus();
        QTest::keyClick(view.tree(), Qt::Key_Return);
        QLineEdit *editor = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        if (editor == nullptr)
            return false;
        editor->clear();
        QTest::keyClicks(editor, "Floor wash");
        QTest::keyClick(editor, Qt::Key_Return);
        // The rename lands once the editor has let go of the row.
        return QTest::qWaitFor([&] { return st->cue(last)->layer(big)->name == QLatin1String("Floor wash"); }, 3000);
    }));
    for (const char *line : { "set \"Sides\" Towers Pars", "Sides dimmer 45", "Dim 2 in Towers dimmer 45",
                              "name \"Typed\"" })
        QVERIFY2(oneStep(line, [&] {
                     view.selectNode(st->cueList(list)->cues.last().id);
                     return view.runCommand(QString::fromUtf8(line));
                 }),
                 qPrintable(QStringLiteral("%1: %2").arg(QString::fromUtf8(line), view.commandMessage())));
    // P4: reusables, Detach a list, Convert to tracking.
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });
    const quint32 lastCue = st->cueList(list)->cues.last().id;
    quint32 reusable = invalidId();
    QVERIFY(oneStep("Make a layer reusable", [&] {
        reusable = st->makeLayerReusable(lastCue, big, "Floor");
        return reusable != invalidId();
    }));
    QVERIFY(oneStep("a reusable dropped on a cue (a use)", [&] {
        return view.dropReusables(st->cueList(list)->cues.first().id, { reusable });
    }));
    QVERIFY(oneStep("an edit to one use (all of them)", [&] {
        return view.dropPalettes(lastCue, big, { blue });
    }));
    QVERIFY(oneStep("rename a reusable", [&] { return st->renameReusable(reusable, "Floor 2"); }));
    QVERIFY(oneStep("Unlink here", [&] { return st->unlinkLayer(lastCue, big); }));
    QVERIFY(oneStep("delete a reusable in use (asks)", [&] { return view.deleteReusable(reusable); }));
    quint32 rcue = invalidId();
    QVERIFY(oneStep("Make a cue reusable", [&] {
        rcue = st->makeCueReusable(lastCue, "State");
        return rcue != invalidId();
    }));
    QVERIFY(oneStep("a reusable cue dropped on a cue (a cue after it)", [&] {
        return view.dropReusables(st->cueList(list)->cues.first().id, { rcue });
    }));
    // Typed, on the list's first cue (a plain one) and the use after it.
    for (const char *line : { "reusable \"Typed state\"", "use State", "unlink" })
        QVERIFY2(oneStep(line, [&] {
                     const bool second = QByteArray(line) == "unlink";
                     view.selectNode(st->cueList(list)->cues.at(second ? 1 : 0).id);
                     return view.runCommand(QString::fromUtf8(line));
                 }),
                 qPrintable(QStringLiteral("%1: %2").arg(QString::fromUtf8(line), view.commandMessage())));
    const quint32 imported = st->productions().at(2).lists.first().id;
    QVERIFY(oneStep("Convert to tracking", [&] { return view.convertListToTracking(imported); }));
    QVERIFY(oneStep("Detach to plain chaser", [&] { return view.detachListToChaser(imported); }));
    QVERIFY(walked >= 70);
}

/****************************************************************************
 * P3 (2026-10-17): group sets, child layers, renaming in place
 ****************************************************************************/

/* §1 "Make set": groups selected in the Library made into a named set,
   shown under All → Group sets, dragged like a group (one layer on the
   set; ⌥ a layer per member), and usable by name on the command line. */
void ShowTreeView_Test::groupSetsInTheLibrary()
{
    FixtureGroup *sl = group("SL", 0, 2);
    FixtureGroup *sr = group("SR", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    QTreeWidgetItem *a = libraryItem(lib, "SL (2)");
    QTreeWidgetItem *b = libraryItem(lib, "SR (2)");
    QVERIFY(a != nullptr && b != nullptr);
    // An older show's set: listed with the fixture groups, marked.
    const quint32 towers = st->addGroupSet("Towers", { sl->id(), sr->id() });
    QVERIFY(towers != invalidId());
    QCOMPARE(st->groupSet(towers)->groups, QList<quint32>({ sl->id(), sr->id() }));
    QTRY_VERIFY(libraryItem(lib, "Towers (old set: SL + SR)") != nullptr);
    bool inAll = false;
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if ((*it)->text(0) == "Towers (old set: SL + SR)" && (*it)->parent()->text(0) == "Fixture Groups")
            inAll = true;
    QVERIFY(inAll);
    QVERIFY(st->undo());
    QVERIFY(st->groupSets().isEmpty());
    QVERIFY(st->redo());

    // Dropped on the cue page: one layer on the set.
    QVERIFY(view.selectNode(c1));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QWidget *page = view.findChild<QWidget *>("stCuePage");
    const QPoint onPage = barePage(page);
    QVERIFY(onPage.x() >= 0);
    QCOMPARE(dragAndDrop(page, onPage, idsMime(ShowTreeView::setMimeType(), { towers }), hint),
             QString("one layer on Towers in 1 One (⌥: a layer for each group)"));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layers.first().target.sets, QList<quint32>({ towers }));
    QVERIFY(treeText(view.tree()).join("\n").contains("Towers"));
    // ⌥: a layer per member, one undo step.
    QVERIFY(view.selectNode(c2));
    QCOMPARE(dragAndDrop(page, onPage, idsMime(ShowTreeView::setMimeType(), { towers }), hint, Qt::AltModifier),
             QString("2 new layers in 2 Two, one for each group"));
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    QCOMPARE(st->cue(c2)->layers.at(1).target.groups, QList<quint32>({ sr->id() }));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c2)->layers.count(), 0);

    // The command line: a fixture group of groups, made there, in one undo step.
    QVERIFY(view.selectNode(c2));
    QVERIFY2(view.runCommand("set \"Wings\" SL SR"), qPrintable(view.commandMessage()));
    QCOMPARE(st->groupSets().count(), 1);
    QCOMPARE(m_doc->fixtureGroups().count(), 3);
    QVERIFY2(view.runCommand("Wings dimmer 50"), qPrintable(view.commandMessage()));
    QCOMPARE(st->cue(c2)->layers.first().target.groups.count(), 1);
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QCOMPARE(m_doc->fixtureGroups().count(), 2);
    QVERIFY(st->redo());
    QCOMPARE(m_doc->fixtureGroups().count(), 3);
    QVERIFY(st->redo());
    QCOMPARE(m_doc->fixtureGroup(st->cue(c2)->layers.first().target.groups.first())->name(), QString("Wings"));
}

/* The Library lists the plot's Stage Groups with lights in them under a
   heading of their own, nested as they are there; one dropped on a cue is a
   layer on its lights. No heading for a show with none. */
void ShowTreeView_Test::stageGroupsInTheLibrary()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue = st->addCue(st->addCueList(st->addProduction("P"), "L"), -1, "One");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    QVERIFY(libraryItem(lib, "Fixture Groups") != nullptr || m_doc->fixtureGroups().isEmpty());
    QVERIFY(libraryItem(lib, "Stage Groups") == nullptr);

    MonitorProperties *mp = m_doc->monitorProperties();
    mp->createGroup(5, "Fountain SR", 0, 0);
    mp->createGroup(6, "Jets", 0, 5);
    mp->createGroup(7, "Drapes", 0, 0);         // no lights
    mp->setFixtureGroup(m_fixtures[0], 5);
    mp->setFixtureGroup(m_fixtures[1], 6);
    mp->setFixtureGroup(m_fixtures[2], 5);
    m_doc->fixture(m_fixtures[2])->setBehaviourSetting(Fixture::HazardBurstBehaviour);
    QTRY_VERIFY(rowOf(lib, ShowTreeView::LibStage, 5) != nullptr);
    QTreeWidgetItem *row = rowOf(lib, ShowTreeView::LibStage, 5);
    QCOMPARE(row->parent()->text(0), QString("Stage Groups"));
    QVERIFY(rowOf(lib, ShowTreeView::LibStage, 6)->parent() == row);
    QVERIFY(rowOf(lib, ShowTreeView::LibStage, 7) == nullptr);
    QVERIFY2(row->toolTip(0).contains(m_doc->fixture(m_fixtures[2])->name()), qPrintable(row->toolTip(0)));

    QVERIFY(view.selectNode(cue));
    lib->clearSelection();
    for (QTreeWidgetItem *p = row->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    row->setSelected(true);
    QVERIFY(view.addLayersFromLibrary(false));
    QCOMPARE(st->cue(cue)->layers.count(), 1);
    QCOMPARE(st->targetFixtures(st->cue(cue)->layers.first().target), m_fixtures.mid(0, 2));
    QCOMPARE(st->targetLabel(st->cue(cue)->layers.first().target), QString("Fountain SR"));

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        FixtureGroup *sl = group("SL", 3, 1), *sr = group("SR", 4, 1);
        st->addGroupSet("Towers", { sl->id(), sr->id() });
        QTest::qWait(400);
        lib->collapseAll();
        libraryItem(lib, "All")->setExpanded(true);
        libraryItem(lib, "Fixture Groups")->setExpanded(true);
        libraryItem(lib, "Stage Groups")->setExpanded(true);
        rowOf(lib, ShowTreeView::LibStage, 5)->setExpanded(true);
        lib->setMinimumWidth(300);
        QTest::qWait(100);
        QVERIFY(lib->grab().save(shots + "/library-two-kinds.png"));
    }
}

/* An older show's set becomes a fixture group that keeps up with its groups,
   in the cue that used it; a layer of separate picks becomes one group, one
   that is there already offered first. The lights and looks stay. */
void ShowTreeView_Test::anOldSetAndALayerBecomeAFixtureGroup()
{
    FixtureGroup *sl = group("SL", 0, 2);
    FixtureGroup *sr = group("SR", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One"), c2 = st->addCue(list, 0, "Two");
    const quint32 set = st->addGroupSet("Towers", { sl->id(), sr->id() });
    Target t;
    t.sets << set;
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(dimmer(255, "Full"))));
    ShowTreeView view(nullptr, m_doc);

    QVERIFY(view.convertSet(set));          // nothing runs across it: nothing to ask
    QVERIFY(st->groupSet(set) == nullptr);
    const Target now = st->cue(c1)->layers.first().target;
    QCOMPARE(now.groups.count(), 1);
    FixtureGroup *towers = m_doc->fixtureGroup(now.groups.first());
    QCOMPARE(towers->name(), QString("Towers"));
    QCOMPARE(towers->follows(), QList<quint32>({ sl->id(), sr->id() }));
    QCOMPARE(int(towers->plotView()), int(FixtureGroup::PlotAuto));
    QCOMPARE(st->cue(c1)->layers.first().looks.count(), 1);

    // SL + SR picked apart in Two: Towers has exactly these lights.
    Target two;
    two.groups << sl->id() << sr->id();
    const quint32 l2 = st->addLayer(c2, two);
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(colour(Qt::red, "Red"))));
    {
        ModalCloser closer([](QWidget *w) {
            QMessageBox *box = qobject_cast<QMessageBox *>(w);
            if (box == nullptr || !box->text().contains("Towers"))
                return false;
            box->defaultButton()->click();
            return true;
        });
        QVERIFY(view.collapseLayer(c2, l2));
    }
    QCOMPARE(st->cue(c2)->layers.first().target.groups, QList<quint32>({ towers->id() }));
    QCOMPARE(st->cue(c2)->layers.first().looks.count(), 1);
    QCOMPARE(m_doc->fixtureGroups().count(), 3);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c2)->layers.first().target, two);

    // With a loose light too there is none like it: made, in the window.
    two.fixtures << m_fixtures[4];
    QVERIFY(st->setLayerTarget(c2, l2, two, "test"));
    {
        ModalCloser closer([](QWidget *w) {
            QDialog *d = qobject_cast<QDialog *>(w);
            if (d == nullptr)
                return false;
            d->accept();
            return true;
        });
        QVERIFY(view.collapseLayer(c2, l2));
    }
    QCOMPARE(m_doc->fixtureGroups().count(), 4);
    QVERIFY(st->undo());                    // one step: the layer, and the group made for it
    QCOMPARE(m_doc->fixtureGroups().count(), 3);
    QCOMPARE(st->cue(c2)->layers.first().target, two);
    QVERIFY(st->redo());
    QCOMPARE(m_doc->fixtureGroups().count(), 4);
    const Target one = st->cue(c2)->layers.first().target;
    QCOMPARE(one.groups.count(), 1);
    QVERIFY(one.fixtures.isEmpty());
    const QList<quint32> lit = st->targetFixtures(one);
    QCOMPARE(QSet<quint32>(lit.begin(), lit.end()),
             QSet<quint32>(m_fixtures.begin(), m_fixtures.begin() + 5));
}

/* §3.5 by mouse: ⇧-drop a group that is part of a layer onto it -- a child
   layer, nested under it in the tree; its page shows what the parent
   lights grey ("from Steps (parent)"); a group that isn't part of it is
   refused, and the hint says why. */
void ShowTreeView_Test::childLayersByMouse()
{
    FixtureGroup *steps = group("Steps", 0, 3);
    FixtureGroup *us = group("US", 1, 1);
    FixtureGroup *floor = group("Floor", 4, 1);
    const quint32 full = dimmer(255, "Full");
    const quint32 red = colour(Qt::red, "Red");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << steps->id();
    const quint32 parent = st->addLayer(c1, t);
    st->setLayerLook(c1, parent, st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QTreeWidget *tree = view.tree();
    QVERIFY(view.selectNode(parent, c1));
    QTreeWidgetItem *row = rowOf(tree, ShowTreeView::LayerNode, parent, c1);
    tree->scrollToItem(row);
    const QPoint at = tree->visualItemRect(row).center();

    // Not part of Steps: refused, the hint says so.
    bool taken = true;
    QCOMPARE(dragAndDrop(tree->viewport(), at, idsMime(FixtureGroupSource::fixtureGroupMimeType(), { floor->id() }),
                         hint, Qt::ShiftModifier, &taken),
             QString("Floor isn't part of Steps: a child layer is on part of its parent"));
    QCOMPARE(st->cue(c1)->layers.count(), 1);

    // US is: a child layer, under Steps's row.
    row = rowOf(tree, ShowTreeView::LayerNode, parent, c1);
    QCOMPARE(dragAndDrop(tree->viewport(), tree->visualItemRect(row).center(),
                         idsMime(FixtureGroupSource::fixtureGroupMimeType(), { us->id() }), hint, Qt::ShiftModifier),
             QString("a child layer on US under Steps in 1 One: it sets only what it sets"));
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    const quint32 child = st->cue(c1)->layers.at(1).id;
    QCOMPARE(st->cue(c1)->layers.at(1).parent, parent);
    QTreeWidgetItem *childRow = rowOf(tree, ShowTreeView::LayerNode, child, c1);
    QVERIFY(childRow != nullptr);
    QCOMPARE(childRow->parent(), rowOf(tree, ShowTreeView::LayerNode, parent, c1));
    // Without ⇧ the same group joins the layer, as before.
    QCOMPARE(view.dropHint(c1, parent, idsMime(FixtureGroupSource::fixtureGroupMimeType(), { us->id() })),
             QString("add US to layer Steps in 1 One (⇧: a child layer on it)"));

    // Its page: what it sets, and what its parent lights for it, grey.
    st->setLayerLook(c1, child, st->lookForPalette(red));
    QVERIFY(view.selectNode(child, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Red | "));
    QCOMPARE(rowFor(view.attributeRows(), "Dimmer"), QString("Dimmer | Full | from Steps (parent)"));
    // The cue page lists it under its parent.
    QVERIFY(view.selectNode(c1));
    QVERIFY2(view.cueLayerItems().join("|").contains(QString::fromUtf8("   ↳ US")),
             qPrintable(view.cueLayerItems().join("|")));
    // The command line: US in Steps.
    QVERIFY2(view.runCommand("US in Steps dimmer 50"), qPrintable(view.commandMessage()));
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    QVERIFY(st->cue(c1)->layers.at(1).look(KeyDimmer) != nullptr);

    // Overlap: the cue page's check box.
    QVERIFY(view.selectNode(c1));
    QCheckBox *mix = view.findChild<QCheckBox *>("stCueMix");
    QVERIFY(mix != nullptr && !mix->isChecked());
    mix->click();
    QVERIFY(st->cue(c1)->mixOverlap);
    QVERIFY(st->undo());
    QVERIFY(!st->cue(c1)->mixOverlap);
}

/* Branson (2026-10-17): a layer's name is its own, renamed as in the
   Programming tab -- Return or F2 on the row, Return commits, Esc cancels,
   empty goes back to its groups' name; one undo step; it stays the same
   layer (tracking unchanged). A cue's name, not its number; a list's. */
void ShowTreeView_Test::renameInPlace()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << towers->id();
    const quint32 layer = st->addLayer(c1, t);
    st->setLayerLook(c1, layer, st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    auto rename = [&](int key, const QString &text, int finish) {
        tree->setFocus();
        QTest::keyClick(tree, Qt::Key(key));
        QTRY_VERIFY(view.isRenaming());
        QLineEdit *editor = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        QVERIFY(editor != nullptr);
        editor->clear();
        QTest::keyClicks(editor, text);
        QTest::keyClick(editor, Qt::Key(finish));
        QTRY_VERIFY(!view.isRenaming());
        QTest::qWait(100);
    };

    QVERIFY(view.selectNode(layer, c1));
    const int steps = st->canUndo() ? 1 : 0;
    Q_UNUSED(steps)
    const QString undoBefore = st->undoText();
    rename(Qt::Key_Return, "Hero", Qt::Key_Return);
    QTRY_COMPARE(st->cue(c1)->layer(layer)->name, QString("Hero"));
    QCOMPARE(st->undoText(), QString("Rename"));
    QVERIFY(st->cue(c1)->layer(layer)->target == t);
    // Still the same layer: tracked into Two under its new name.
    const QList<ResolvedCue> r = st->resolved(*st->cueList(list));
    QCOMPARE(r.at(1).layers.first().name, QString("Hero"));
    QCOMPARE(int(r.at(1).layers.first().origin), int(Origin::Tracked));
    QVERIFY(treeText(tree).join("\n").contains("Hero"));
    QVERIFY(st->undo());
    QVERIFY(st->cue(c1)->layer(layer)->name.isEmpty());
    QCOMPARE(st->undoText(), undoBefore);
    QVERIFY(st->redo());

    // Esc: nothing changes.
    QVERIFY(view.selectNode(layer, c1));
    rename(Qt::Key_F2, "Nope", Qt::Key_Escape);
    QCOMPARE(st->cue(c1)->layer(layer)->name, QString("Hero"));
    QTRY_VERIFY(treeText(tree).join("\n").contains("Hero"));

    // Empty: back to its groups' name.
    QVERIFY(view.selectNode(layer, c1));
    rename(Qt::Key_Return, "", Qt::Key_Return);
    QTRY_VERIFY(st->cue(c1)->layer(layer)->name.isEmpty());

    // A cue: its name, the number stays.
    QVERIFY(view.selectNode(c2));
    rename(Qt::Key_Return, "Verse", Qt::Key_Return);
    QTRY_COMPARE(st->cue(c2)->name, QString("Verse"));
    QCOMPARE(st->cue(c2)->number, QString("2"));
    // A cue list.
    QVERIFY(view.selectNode(list));
    rename(Qt::Key_F2, "Opener", Qt::Key_Return);
    QTRY_COMPARE(st->cueList(list)->name, QString("Opener"));

    // The command line names the selected layer.
    QVERIFY(view.selectNode(layer, c1));
    QVERIFY2(view.runCommand("name \"Lead\""), qPrintable(view.commandMessage()));
    QCOMPARE(st->cue(c1)->layer(layer)->name, QString("Lead"));
    QVERIFY2(view.runCommand("name \"\""), qPrintable(view.commandMessage()));
    QVERIFY(st->cue(c1)->layer(layer)->name.isEmpty());
}

namespace
{
Fixture *placedSpot(Doc *doc, const QString &name, double x)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Spot " + name);
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("2ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt };
    for (int k = 0; k < 2; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(k == 0 ? "Pan" : "Tilt");
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    QLCFixtureHead head;
    head.addChannel(0);
    head.addChannel(1);
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *fxi = new Fixture(doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(quint32(100 + doc->fixtures().size() * 2));
    if (!doc->addFixture(fxi))
        return nullptr;
    doc->monitorProperties()->setFixturePosition(fxi->id(), 0, 0, QVector3D(float(x * 1000.0), 0, 6));
    return fxi;
}
}

void ShowTreeView_Test::whatNoLightHasFoldsAndWhatIsSetStays()
{
    FixtureGroup *pars = group("Pars", 0, 3);
    Fixture *spot = placedSpot(m_doc, "Spot 1", 2);
    auto make = [this](QLCPalette::PaletteType type, const QString &name, int value) {
        QLCPalette *p = new QLCPalette(type, m_doc);
        p->setName(name);
        p->setValue(value);
        m_doc->addPalette(p);
        return p->id();
    };
    const quint32 stars = make(QLCPalette::Gobo, "Stars", 10), open = make(QLCPalette::Shutter, "Open", 0);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One"), c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(l1, c1));
    // No Shutter row either (UX-87), and nothing said of it: nobody asked.
    QCOMPARE(view.attributeRows(), QStringList({ "Dimmer | — | ", "Effect | — | " }));
    // What they lack is on the ⓘ and the Contains line's hover, not on the page.
    const QString all("These lights have no colour mixing, pan, tilt, gobo, zoom, focus, frost or iris.");
    QCOMPARE(lacksText(view), all);
    QVERIFY(view.findChild<QLabel *>("stLayerContents")->toolTip().contains(all));
    QToolButton *info = view.findChild<QToolButton *>("stLayerInfo");
    QVERIFY(info != nullptr);
    QVERIFY2(info->toolTip().contains(all) && info->toolTip().contains("Drop a palette"), qPrintable(info->toolTip()));
    QVERIFY(view.findChild<QLabel *>("stLacking") == nullptr);

    // Set anyway, or tracked in: its row is there, says so, and clears it.
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(stars)));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(open)));
    auto reach = [&view](const QString &key) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QLabel *l = view.findChild<QLabel *>("stReach:" + key);
        return l == nullptr ? QString("(no row)") : l->text();
    };
    QVERIFY(view.selectNode(c1) && view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Gobo"), QString("Gobo | Stars | "));
    QCOMPARE(rowFor(view.attributeRows(), "Shutter"), QString("Shutter | Open | "));
    QCOMPARE(reach(KeyGobo), QString("no gobo"));
    QCOMPARE(lacksText(view), QString("These lights have no colour mixing, pan, tilt, zoom, focus, frost or iris."));
    QVERIFY(view.selectTracked(c2, t.signature()));
    QVERIFY(rowFor(view.attributeRows(), "Gobo").contains("tracked from 1 One"));
    QVERIFY(rowFor(view.attributeRows(), "Shutter").contains("tracked from 1 One"));
    for (const QString &key : { KeyGobo, KeyShutter })
    {
        Look none;                  // Clear (inherit)
        none.key = key;
        QVERIFY(st->setLayerLook(c1, l1, none));
    }
    QVERIFY(view.selectNode(c1) && view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Gobo"), QString());
    QCOMPARE(rowFor(view.attributeRows(), "Shutter"), QString());

    // One light that has it and the row is back, saying whose it is.
    QVERIFY(st->addToLayer(c1, l1, {}, { spot->id() }));
    QVERIFY(view.selectNode(c1) && view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Position"), QString("Position | — | "));
    QCOMPARE(reach(KeyPosition), QString("Spot 1 only"));
    QCOMPARE(lacksText(view), QString("These lights have no colour mixing, gobo, zoom, focus, frost or iris."));

    /* A light whose definition isn't on this computer stands in as a dimmer:
       what it has isn't known, so nothing is said to be missing. */
    Fixture *lost = new Fixture(m_doc);
    QXmlStreamReader xml(QString("<Fixture><Manufacturer>Nobody</Manufacturer><Model>Lost Spot</Model><Mode>18 Channel</Mode>"
                                 "<ID>500</ID><Name>Lost</Name><Universe>0</Universe><Address>300</Address>"
                                 "<Channels>18</Channels></Fixture>"));
    xml.readNextStartElement();
    QVERIFY(lost->loadXML(xml, m_doc, m_doc->fixtureDefCache()));
    QVERIFY(m_doc->addFixture(lost, lost->id()));
    QVERIFY(lost->definitionUnavailable());
    Target one;
    one.fixtures << lost->id();
    const quint32 l2 = st->addLayer(c1, one);
    QVERIFY(view.selectNode(l2, c1));
    const QStringList rows = view.attributeRows();
    QCOMPARE(rowFor(rows, "Gobo"), QString("Gobo | — | "));
    QCOMPARE(rowFor(rows, "Position"), QString("Position | — | "));
    QCOMPARE(reach(KeyGobo), QString("definition missing"));
    QCOMPARE(lacksText(view), QString());
    // Beside dimmers: they fold, and the page says whose definition is missing.
    QVERIFY(st->addToLayer(c1, l2, { pars->id() }, {}));
    QVERIFY(view.selectNode(c1) && view.selectNode(l2, c1));
    QCOMPARE(view.attributeRows().last(), QString(" | Definition missing: Lost | "));
    QCOMPARE(lacksText(view), QString("These lights have no colour mixing, pan, tilt, gobo, zoom, focus, "
                                      "frost or iris. Not counting Lost: its definition is missing."));
}

void ShowTreeView_Test::fixedLightsSayWhereTheyPoint()
{
    // Two pars hung on the middle of the stage, beside a light that moves.
    FixtureGroup *pars = group("Pars", 0, 2);
    MonitorProperties *mp = m_doc->monitorProperties();
    mp->setGridSize(QVector3D(12, 6, 9));
    for (int i = 0; i < 2; ++i)
    {
        mp->setFixturePosition(m_fixtures[i], 0, 0, QVector3D(6000, 3000, 5.0f));
        FixtureRigProps rp = mp->fixtureRigProps(m_fixtures[i]);
        rp.fixedAim = true;
        rp.aimDown = 90.0f;
        mp->setFixtureRigProps(m_fixtures[i], rp);
    }
    Fixture *spot = placedSpot(m_doc, "Spot 1", 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Position"), QString("Position | Fixed: both point centre stage. | "));
    // Nothing to set: no ✎ or ⋯ on it, and what they lack no longer says pan.
    QVERIFY(view.findChild<QToolButton *>("stMore:" + KeyPosition) == nullptr);
    QCOMPARE(lacksText(view), QString("These lights have no colour mixing, gobo, zoom, focus, frost or iris."));
    // By name: on Windows a pointer to its signal taken here isn't the library's.
    QSignalSpy spy(&view, SIGNAL(showOnPlot(QList<quint32>)));
    QVERIFY(spy.isValid());
    QLabel *line = view.findChild<QLabel *>("stFixed");
    QVERIFY(line != nullptr && line->text().contains("Show on the Plot"));
    emit line->linkActivated("plot");
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().value<QList<quint32>>(), m_fixtures.mid(0, 2));

    // Beside a light that moves: its row to set, and where the others point.
    QVERIFY(st->addToLayer(c1, l1, {}, { spot->id() }));
    QVERIFY(view.selectNode(c1) && view.selectNode(l1, c1));
    const QStringList rows = view.attributeRows();
    const int at = int(rows.indexOf("Position | — | "));
    QVERIFY2(at >= 0, qPrintable(rows.join("\n")));
    QCOMPARE(rows.value(at + 1), QString(" | Pars are fixed: centre stage. | "));

    // The same with several layers selected, one of each.
    Target t2;
    t2.fixtures << spot->id();
    QVERIFY(st->removeFixtureFromLayer(c1, l1, spot->id()));
    const quint32 l2 = st->addLayer(c1, t2);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->clearSelection();
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, l1, c1));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, l2, c1), Qt::ControlModifier);
    QCOMPARE(view.multiLayers().count(), 2);
    const QStringList both = view.attributeRows();
    QVERIFY2(both.contains(" | Pars are fixed: centre stage. | "), qPrintable(both.join("\n")));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QStringList said;
    for (const QLabel *l : view.findChild<QWidget *>("stLayerPage")->findChildren<QLabel *>())
        said << l->text();
    QVERIFY2(said.contains("Spot 1 only"), qPrintable(said.join("\n")));
}

void ShowTreeView_Test::formationRowsSayWhereTheyComeFrom()
{
    QList<Fixture *> spots { placedSpot(m_doc, "L1", -4), placedSpot(m_doc, "R1", 4) };
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    for (Fixture *f : spots)
        all->assignFixture(f->id());
    StageTarget *edge = m_doc->monitorProperties()->addStageTarget();
    edge->setName("DS-Edge");
    edge->setPosition(QVector3D(0, 3, 0));
    edge->setLinePoints({ QVector3D(-5, 0, 0), QVector3D(5, 0, 0) });
    edge->makeLine();
    StageTarget *mark = m_doc->monitorProperties()->addStageTarget();
    mark->setName("Mark");
    mark->setPosition(QVector3D(0, 3, 0));
    const quint32 form = m_doc->paletteOps()->create(QLCPalette::Formation, QString(), "Pairs crossed",
                                                     QVariantList(), [](QLCPalette *p) {
                                                         p->setFormationValue(QLCPalette::FormationGroup, 2);
                                                     });
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(st->aimPaletteFor(edge->id()))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    // Dropped on the layer, as any palette.
    QVERIFY(view.dropPalettes(c1, l1, { form }));
    QVERIFY(view.selectNode(l1, c1));
    QLabel *group = view.findChild<QLabel *>(QStringLiteral("stRow:%1").arg(KeyGrouping));
    QVERIFY(group != nullptr);
    QVERIFY2(group->text().contains(QString::fromUtf8("Pairs — from Formation “Pairs crossed”")),
             qPrintable(group->text()));
    QLabel *formRow = view.findChild<QLabel *>(QStringLiteral("stRow:%1").arg(KeyFormation));
    QVERIFY(formRow != nullptr);
    QVERIFY2(formRow->text().contains("Pairs crossed (pairs)"), qPrintable(formRow->text()));
    QVERIFY(formRow->toolTip().isEmpty());

    // Aimed at a point instead: the Formation stays, does nothing, says so.
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(st->aimPaletteFor(mark->id()))));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    formRow = view.findChild<QLabel *>(QStringLiteral("stRow:%1").arg(KeyFormation));
    QVERIFY(formRow != nullptr);
    QVERIFY2(formRow->text().contains("does nothing here"), qPrintable(formRow->text()));
    QVERIFY(formRow->toolTip().contains("isn't aimed at a line"));
}

void ShowTreeView_Test::saveAsFormationIsOnTheRowMenuAndGreyedWhenNothingIsSet()
{
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    all->assignFixture(placedSpot(m_doc, "L1", -4)->id());
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);

    auto saveAction = [&](const QString &key) {
        QMenu menu;
        view.lineParamMenu(&menu, c1, l1, Target(), key);
        QAction *a = nullptr;
        for (QAction *x : menu.actions())
            if (x->objectName() == QLatin1String("stSaveAsFormation"))
                a = x;
        return a == nullptr ? QStringLiteral("missing") : a->isEnabled() ? QStringLiteral("on") : QStringLiteral("grey");
    };
    // On every row's menu; greyed with nothing set.
    for (const QString &key : { KeySpread, KeyGrouping, KeyCross })
        QCOMPARE(saveAction(key), QStringLiteral("grey"));
    QVERIFY(st->setLayerLook(c1, l1, ShowTreeController::lineParamLook(KeyGrouping, "pairs")));
    QCOMPARE(saveAction(KeyCross), QStringLiteral("on"));
    QCOMPARE(saveAction(KeyFormation), QStringLiteral("on"));
}

void ShowTreeView_Test::planViewOfAnAreaAim()
{
    // Three spots over a 6 x 3 m area (AREA_COVER.md): a zone each, a gap left.
    QList<Fixture *> spots { placedSpot(m_doc, "W1", 1.5), placedSpot(m_doc, "W2", 3.5),
                             placedSpot(m_doc, "W3", 5.5) };
    StageTarget *area = m_doc->monitorProperties()->addStageTarget();
    area->setName("Chorus");
    area->setKind(StageTarget::Kind::Area);
    area->setPosition(QVector3D(3.5f, 4.0f, 0.0f));
    area->setFootprint(QSizeF(6.0, 3.0));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "Chorus");
    Target t;
    for (Fixture *f : spots)
        t.fixtures << f->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(st->aimPaletteFor(area->id()))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    LinePlanView *plan = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(plan != nullptr);
    QVERIFY(plan->isArea());
    QCOMPARE(plan->beams().count(), 3);
    QCOMPARE(plan->coverage().zones.count(), 3);
    // Stage right light, stage right zone.
    QVERIFY(plan->beams().at(0).to.x() < plan->beams().at(1).to.x());
    QVERIFY(plan->beams().at(1).to.x() < plan->beams().at(2).to.x());
    QVERIFY(plan->coverage().fraction < 0.9);
    QVERIFY2(plan->caption().startsWith("Covers ") && plan->caption().contains("of Chorus")
             && (plan->caption().contains("gap") || plan->caption().contains("dark")),
             qPrintable(plan->caption()));
    QLabel *covers = view.findChild<QLabel *>("stAreaCover");
    QVERIFY(covers != nullptr);
    QCOMPARE(covers->text(), plan->caption());
    QVERIFY(covers->toolTip().contains("its own part"));
    plan->resize(420, 260);
    QVERIFY(!plan->grab().isNull());
    QVERIFY(plan->gapsDrawn() > 0);
    // Q213: the legend names the hatches that are on the plan.
    QVERIFY(plan->legendShowsDeck() || plan->legendShowsHeads());
    QCOMPARE(plan->legendShowsDeck(), !plan->coverage().deckGapRects().isEmpty());
    QCOMPARE(plan->legendShowsHeads(), !plan->coverage().headGapRects().isEmpty());
    // The pop-out shows the plan alone: an area has no order strip.
    view.openLinePlanWindow();
    QVERIFY(view.linePlanWindow() != nullptr);
    QVERIFY(view.linePlanWindow()->plan()->isArea());
    QVERIFY(!view.linePlanWindow()->strip()->isVisible());
    view.linePlanWindow()->close();

    // Point at the centre on the look: the page says every light is at its centre.
    QLCPalette *aim = m_doc->palette(st->aimPaletteFor(area->id()));
    QVERIFY(aim != nullptr);
    AreaCover::setPointsAtCentre(aim, true);
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    covers = view.findChild<QLabel *>("stAreaCover");
    QVERIFY(covers != nullptr);
    QVERIFY2(covers->toolTip().contains("every light at its centre"), qPrintable(covers->toolTip()));
    QVERIFY2(covers->text().contains("every light at its centre"), qPrintable(covers->text()));
    plan = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(plan != nullptr && plan->coverage().centre);
}

void ShowTreeView_Test::planViewOfAStoredPosition()
{
    QList<Fixture *> left { placedSpot(m_doc, "U1", 2), placedSpot(m_doc, "U2", 3) };
    QList<Fixture *> right { placedSpot(m_doc, "U3", 6), placedSpot(m_doc, "U4", 7) };
    FixtureGroup *gl = new FixtureGroup(m_doc), *gr = new FixtureGroup(m_doc);
    gl->setName("USTs-L");
    gr->setName("USTs-R");
    m_doc->addFixtureGroup(gl);
    m_doc->addFixtureGroup(gr);
    for (Fixture *f : left)
        gl->assignFixture(f->id());
    for (Fixture *f : right)
        gr->assignFixture(f->id());
    const quint32 pid = m_doc->paletteOps()->create(QLCPalette::PanTilt, QString(), "UST-0", QVariantList(),
                                                    [](QLCPalette *p) { p->setValue(270, 210); });
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "Setup");
    Target t;
    t.groups << gl->id() << gr->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(pid)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    LinePlanView *plan = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(plan != nullptr);
    QVERIFY(plan->formation().isRawPosition());
    QCOMPARE(plan->beams().count(), 4);
    // Two groups, two colours.
    QCOMPARE(plan->beams().first().colour, LineFormation::groupColour(0));
    QCOMPARE(plan->beams().last().colour, LineFormation::groupColour(1));
    QLabel *lands = view.findChild<QLabel *>("stPositionLanding");
    QVERIFY(lands != nullptr);
    // Only where they land: the value's name is on the row above.
    QVERIFY2(!lands->text().contains("UST-0"), qPrintable(lands->text()));
    const QString summary = plan->formation().landingSummary();
    QVERIFY(!summary.isEmpty());
    QCOMPARE(lands->text(), summary.at(0).toUpper() + summary.mid(1));
    plan->resize(320, 200);
    QVERIFY(!plan->grab().isNull());
    // It pops out like a line aim's.
    view.openLinePlanWindow();
    QVERIFY(view.linePlanWindow() != nullptr);
    QCOMPARE(view.linePlanWindow()->plan()->beams().count(), 4);
    view.linePlanWindow()->close();

    // A position with no pan or tilt in it: one line says so, with no empty
    // plan pushing the rows below off the page.
    QLCPalette *none = new QLCPalette(QLCPalette::PanTilt, m_doc);
    none->setName("Nothing stored");
    QVERIFY(m_doc->addPalette(none));
    const quint32 c2 = st->addCue(list, -1, "Empty");
    const quint32 l2 = st->addLayer(c2, t);
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(none->id())));
    QVERIFY(view.selectNode(l2, c2));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    lands = view.findChild<QLabel *>("stPositionLanding");
    QVERIFY(lands != nullptr);
    QCOMPARE(lands->text(), QString("No pan or tilt stored for these lights."));
    QVERIFY(view.linePlan() == nullptr);
}

/* D19 / open 14: the plan view under a line aim's order strip -- the line
   from above, each light's beam to its point, and the previous cue's
   points as rings; it follows Spread at once. Rendered offscreen. */
void ShowTreeView_Test::planViewOfALineAim()
{
    QList<Fixture *> spots { placedSpot(m_doc, "L1", -4), placedSpot(m_doc, "L2", -1),
                             placedSpot(m_doc, "R1", 2), placedSpot(m_doc, "R2", 4) };
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    for (Fixture *f : spots)
        all->assignFixture(f->id());
    StageTarget *edge = m_doc->monitorProperties()->addStageTarget();
    edge->setName("DS-Edge");
    edge->setPosition(QVector3D(0, 3, 0));
    edge->setLinePoints({ QVector3D(-5, 0, 0), QVector3D(5, 0, 0) });
    edge->makeLine();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "Wide");
    const quint32 c2 = st->addCue(list, 0, "Tight");
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(st->aimPaletteFor(edge->id()))));
    QVERIFY(st->setLayerLook(c1, l1, ShowTreeController::lineParamLook(KeySpread, "5")));
    // Cue 2: the same lights, Spread 0 (all to the centre) -- tracked aim.
    const quint32 l2 = st->addLayer(c2, t);
    QVERIFY(st->setLayerLook(c2, l2, ShowTreeController::lineParamLook(KeySpread, "0")));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // Cue 1: four beams, no cue before it, no rings.
    QVERIFY(view.selectNode(l1, c1));
    LinePlanView *planView = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(planView != nullptr);
    QCOMPARE(planView->beams().count(), 4);
    QVERIFY(!planView->line().isEmpty());
    QStringList order;
    for (const LinePlanView::Beam &b : planView->beams())
    {
        order << b.name;
        QVERIFY(!b.hasPrevious);
    }
    QCOMPARE(order, QStringList({ "L1", "L2", "R1", "R2" }));
    const double wide = planView->beams().last().to.x() - planView->beams().first().to.x();
    QVERIFY2(wide > 5.0, qPrintable(QString::number(wide)));

    // Cue 2: Spread 0 puts every light on one point; the rings are cue 1's.
    QVERIFY(view.selectNode(l2, c2));
    planView = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(planView != nullptr);
    QCOMPARE(planView->beams().count(), 4);
    for (const LinePlanView::Beam &b : planView->beams())
    {
        QVERIFY(b.hasPrevious);
        QVERIFY(qAbs(b.to.x() - planView->beams().first().to.x()) < 0.01);
    }
    QVERIFY(planView->beams().last().previous.x() - planView->beams().first().previous.x() > 5.0);

    // Live: Spread changed in cue 2, the plan follows.
    QVERIFY(view.setLineParam(c2, l2, KeySpread, "3"));
    QVERIFY(view.selectNode(l2, c2));
    planView = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(planView->beams().last().to.x() - planView->beams().first().to.x() > 0.5);

    // Rendered offscreen: the line (amber), the points, the rings drawn.
    planView->resize(320, 200);
    const QImage img = planView->grab().toImage();
    int amber = 0, ring = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
        {
            const QColor px = img.pixelColor(x, y);
            if (px.red() > 200 && px.green() > 140 && px.blue() < 140)
                ++amber;
            if (px.blue() > 200 && px.red() < 180 && px.green() > 140)
                ++ring;
        }
    QVERIFY2(amber > 100, qPrintable(QString::number(amber)));
    QVERIFY2(ring > 10, qPrintable(QString::number(ring)));
    if (qEnvironmentVariableIsSet("QLC_SHOWTREE_SHOT"))
        img.save(qEnvironmentVariable("QLC_SHOWTREE_SHOT") + "-plan.png");
}

/* The pop-out: the strip and plan in a window of their own, fed by the
   same update path as the embedded ones -- it follows Spread, the
   selection, says so (dimmed) when there is no line aim, keeps its
   geometry, is one at a time, and survives the cue being deleted. */
void ShowTreeView_Test::planPopOutWindow()
{
    QSettings().remove(LinePlanWindow::geometryKey());
    QList<Fixture *> spots { placedSpot(m_doc, "L1", -4), placedSpot(m_doc, "L2", -1),
                             placedSpot(m_doc, "R1", 2), placedSpot(m_doc, "R2", 4) };
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    for (Fixture *f : spots)
        all->assignFixture(f->id());
    StageTarget *edge = m_doc->monitorProperties()->addStageTarget();
    edge->setName("DS-Edge");
    edge->setPosition(QVector3D(0, 3, 0));
    edge->setLinePoints({ QVector3D(-5, 0, 0), QVector3D(5, 0, 0) });
    edge->makeLine();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "Wide");
    const quint32 c2 = st->addCue(list, 0, "Plain");
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(st->aimPaletteFor(edge->id()))));
    QVERIFY(st->setLayerLook(c1, l1, ShowTreeController::lineParamLook(KeySpread, "5")));
    Target other;   // a layer with no line aim
    other.fixtures << spots.first()->id();
    const quint32 l2 = st->addLayer(c2, other);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(view.linePlanWindow() == nullptr);

    // The embedded plan's button opens it; one at a time.
    LinePlanView *embedded = qobject_cast<LinePlanView *>(view.linePlan());
    QVERIFY(embedded != nullptr);
    QToolButton *btn = embedded->findChild<QToolButton *>("linePlanPopOut");
    QVERIFY(btn != nullptr);
    btn->click();
    LinePlanWindow *win = view.linePlanWindow();
    QVERIFY(win != nullptr);
    QVERIFY(win->isVisible());
    QVERIFY(!win->isModal());
    qobject_cast<LinePlanView *>(view.linePlan())->findChild<QToolButton *>("linePlanPopOut")->click();
    QCOMPARE(view.linePlanWindow(), win);
    QCOMPARE(win->plan()->beams().count(), 4);
    QVERIFY(!win->plan()->isDimmed());
    QVERIFY(!win->plan()->findChild<QToolButton *>("linePlanPopOut")->isVisibleTo(win));

    // Scaled to its size, the same beams as the embedded view.
    win->resize(1000, 800);
    QTest::qWait(10);
    QVERIFY(win->plan()->drawScale() > 2.0);
    QVERIFY(win->strip()->drawScale() > 1.5);
    QCOMPARE(qobject_cast<LinePlanView *>(view.linePlan())->drawScale(), 1.0);
    auto sameBeams = [&]() {
        LinePlanView *e = qobject_cast<LinePlanView *>(view.linePlan());
        if (e == nullptr || e->beams().count() != win->plan()->beams().count())
            return false;
        for (int i = 0; i < e->beams().count(); ++i)
        {
            const LinePlanView::Beam &a = e->beams().at(i), &b = win->plan()->beams().at(i);
            if (a.name != b.name || a.number != b.number || a.to != b.to || a.from != b.from)
                return false;
        }
        return true;
    };
    QVERIFY(sameBeams());
    const double wide = win->plan()->beams().last().to.x() - win->plan()->beams().first().to.x();
    QVERIFY(wide > 5.0);

    // Spread changed through the controller: the window re-lays out.
    QVERIFY(view.setLineParam(c1, l1, KeySpread, "1"));
    QVERIFY(win->plan()->beams().last().to.x() - win->plan()->beams().first().to.x() < wide - 1.0);
    QVERIFY(sameBeams());
    QCOMPARE(win->strip()->dots().count(), 4);
    // Undo comes back through the same path.
    st->undo();
    QVERIFY(win->plan()->beams().last().to.x() - win->plan()->beams().first().to.x() > wide - 0.5);

    // Selection with no line aim: dimmed, the last plan kept, and it says so.
    const int kept = win->plan()->beams().count();
    QVERIFY(view.selectNode(l2, c2));
    QVERIFY(win->plan()->isDimmed());
    QVERIFY(win->strip()->isDimmed());
    QCOMPARE(win->plan()->beams().count(), kept);
    QVERIFY(!win->message().isEmpty());
    // Back to the line aim: live again.
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(!win->plan()->isDimmed());
    QVERIFY(win->message().isEmpty());

    // The cue is deleted while it is open: nothing breaks, it dims.
    QVERIFY(st->removeCue(c1));
    QVERIFY(view.linePlanWindow() == win);
    QVERIFY(win->plan()->isDimmed());
    QVERIFY(win->plan()->grab().width() > 0);

    // Esc closes it; reopening restores size and place.
    /* Within the screen: restoreGeometry() fits a window onto it (offscreen
       at QT_SCALE_FACTOR=2 the screen is 400x400). */
    const QRect avail = win->screen()->availableGeometry();
    win->move(avail.topLeft() + QPoint(qMin(120, avail.width() / 10), qMin(90, avail.height() / 10)));
    win->resize(QSize(730, 610).boundedTo(avail.size() * 3 / 4).expandedTo(win->minimumSizeHint()));
    const QRect geo = win->geometry();
    QTest::keyClick(win, Qt::Key_Escape);
    QTRY_VERIFY(view.linePlanWindow() == nullptr);
    QVERIFY(QSettings().contains(LinePlanWindow::geometryKey()));
    view.openLinePlanWindow();
    LinePlanWindow *again = view.linePlanWindow();
    QVERIFY(again != nullptr);
    QCOMPARE(again->size(), geo.size());
    again->close();
    QSettings().remove(LinePlanWindow::geometryKey());
}

/* The pop-out's order strip names the lights over where they hang, as its
   plan does at that size; the strip in the layer page (1x) stays numbers
   only. A name with no room is cut short in the middle, never overlapping. */
void ShowTreeView_Test::thePopOutStripNamesItsLights()
{
    QSettings().remove(LinePlanWindow::geometryKey());
    QList<Fixture *> spots { placedSpot(m_doc, "L1", -4), placedSpot(m_doc, "L2", -1),
                             placedSpot(m_doc, "R1", 2), placedSpot(m_doc, "R2", 4) };
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    for (Fixture *f : spots)
        all->assignFixture(f->id());
    StageTarget *edge = m_doc->monitorProperties()->addStageTarget();
    edge->setName("DS-Edge");
    edge->setPosition(QVector3D(0, 3, 0));
    edge->setLinePoints({ QVector3D(-5, 0, 0), QVector3D(5, 0, 0) });
    edge->makeLine();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "Wide");
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(st->aimPaletteFor(edge->id()))));
    QVERIFY(st->setLayerLook(c1, l1, ShowTreeController::lineParamLook(KeySpread, "5")));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    view.openLinePlanWindow();
    LinePlanWindow *win = view.linePlanWindow();
    QVERIFY(win != nullptr);
    win->resize(1000, 800);
    QTest::qWait(10);
    QVERIFY(win->strip()->drawScale() >= 1.6);
    QCOMPARE(win->strip()->dots().count(), 4);
    win->strip()->grab();
    QCOMPARE(win->strip()->namesDrawn(), QStringList({ "L1", "L2", "R1", "R2" }));

    // The layer page's own strip, at its small size: numbers only.
    for (LineSpreadPreview *strip : view.findChildren<LineSpreadPreview *>())
        if (strip != win->strip() && strip->isVisible() && strip->drawScale() < 1.6)
        {
            strip->grab();
            QVERIFY(strip->namesDrawn().isEmpty());
        }

    // Long names in a narrow window: cut short, never wider than their room.
    spots.at(1)->setName("Downstage left of centre special number two");
    spots.at(2)->setName("Downstage right of centre special number three");
    QVERIFY(view.selectNode(l1, c1));
    win->resize(420, 340);
    QTest::qWait(10);
    if (win->strip()->drawScale() >= 1.6)
    {
        win->strip()->grab();
        for (const QString &n : win->strip()->namesDrawn())
            QVERIFY2(n.size() < 40, qPrintable(n));
    }
    QSettings().remove(LinePlanWindow::geometryKey());
}

/* A target added in the Lighting Studio shows in Library > All > Targets with
   no reload: the Studio adds it (its default name), names and places it, and
   tells the lists. Rename, kind and delete follow the same way. */
void ShowTreeView_Test::theLibraryFollowsTargetsAddedInTheStudio()
{
    MonitorProperties *props = m_doc->monitorProperties();
    ShowTreeView view(nullptr, m_doc);   // never shown: a hidden tab follows too
    QVERIFY(libraryItem(view.library(), "Targets") == nullptr);

    // The same sequence as Monitor::addTarget().
    StageTarget *mark = props->addStageTarget();
    mark->setName("Centre");
    mark->setPosition(QVector3D(0, 3, 0));
    props->notifyStageTargetsChanged();
    QTRY_VERIFY(libraryItem(view.library(), "Targets") != nullptr);
    QTRY_VERIFY(libraryItem(view.library(), "Centre") != nullptr);

    // A line and a person (Kind::Person) are offered too.
    StageTarget *edge = props->addStageTarget();
    edge->makeLine();
    edge->setName("DS-Edge");
    props->notifyStageTargetsChanged();
    StageTarget *who = props->addStageTarget();
    who->setKind(StageTarget::Kind::Person);
    who->setName("Singer");
    props->notifyStageTargetsChanged();
    QTRY_VERIFY(libraryItem(view.library(), "DS-Edge (line)") != nullptr);
    QTRY_VERIFY(libraryItem(view.library(), "Singer") != nullptr);

    // Rename.
    mark->setName("Downstage");
    props->notifyStageTargetsChanged();
    QTRY_VERIFY(libraryItem(view.library(), "Downstage") != nullptr);
    QVERIFY(libraryItem(view.library(), "Centre") == nullptr);

    // Delete.
    props->removeStageTarget(who->id());
    QTRY_VERIFY(libraryItem(view.library(), "Singer") == nullptr);
    QVERIFY(libraryItem(view.library(), "Downstage") != nullptr);
}

/* §3B in the tab: Library → Targets; a line dropped on the cue is one
   formation over its layers (the rows say so, the order strip numbers the
   lights across both by where they hang); Spread / Grouping / Cross rows
   under Position, set from ⋯, the cue's Line ⋯ and the command line. */
void ShowTreeView_Test::lineAimsInTheTab()
{
    Fixture *l1 = placedSpot(m_doc, "L1", -4), *l2 = placedSpot(m_doc, "L2", -1);
    Fixture *r1 = placedSpot(m_doc, "R1", 2), *r2 = placedSpot(m_doc, "R2", 4);
    FixtureGroup *left = new FixtureGroup(m_doc);
    left->setName("Left");
    m_doc->addFixtureGroup(left);
    left->assignFixture(l1->id());
    left->assignFixture(l2->id());
    FixtureGroup *right = new FixtureGroup(m_doc);
    right->setName("Right");
    m_doc->addFixtureGroup(right);
    right->assignFixture(r1->id());
    right->assignFixture(r2->id());
    StageTarget *edge = m_doc->monitorProperties()->addStageTarget();
    edge->setName("DS-Edge");
    edge->setPosition(QVector3D(0, 3, 0));
    edge->setLinePoints({ QVector3D(-5, 0, 0), QVector3D(5, 0, 0) });
    edge->makeLine();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    Target tl, tr;
    tl.groups << left->id();
    tr.groups << right->id();
    const quint32 ll = st->addLayer(c1, tl);
    st->addLayer(c1, tr);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTRY_VERIFY(libraryItem(view.library(), "DS-Edge (line)") != nullptr);
    QVERIFY(view.selectNode(c1));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QWidget *page = view.findChild<QWidget *>("stCuePage");
    const QPoint onPage = barePage(page);
    QVERIFY(onPage.x() >= 0);
    QCOMPARE(dragAndDrop(page, onPage, idsMime(ShowTreeView::targetMimeType(), { edge->id() }), hint),
             QString("Aim at DS-Edge → cue look on 1 One: one formation over its layers"));
    QVERIFY(st->cue(c1)->look(KeyPosition) != nullptr);

    QVERIFY(view.selectNode(ll, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Position"),
             QString("Position | Aim DS-Edge | from cue 1 One · one formation with Right"));
    QCOMPARE(rowFor(view.attributeRows(), "Spread"), QString("Spread | +5 | the Aim look's"));
    QCOMPARE(rowFor(view.attributeRows(), "Grouping"), QString("Grouping | Each light | the Aim look's"));
    LineSpreadPreview *strip = qobject_cast<LineSpreadPreview *>(view.lineStrip());
    QVERIFY(strip != nullptr);
    QStringList names;
    for (const LineSpreadPreview::Dot &d : strip->dots())
        names << d.name;
    QCOMPARE(names, QStringList({ "L1", "L2", "R1", "R2" }));

    // The cue's Spread (Line ⋯): reaches both, as one.
    QVERIFY(view.setLineParam(c1, invalidId(), KeySpread, "0"));
    QVERIFY(view.selectNode(ll, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Spread"), QString("Spread | 0 | from cue 1 One"));
    // Its own Grouping: it leaves the formation.
    QVERIFY(view.setLineParam(c1, ll, KeyGrouping, "pairs"));
    QCOMPARE(rowFor(view.attributeRows(), "Grouping"), QString("Grouping | Pairs | "));
    QVERIFY(!rowFor(view.attributeRows(), "Position").contains("one formation"));
    QVERIFY(st->undo());
    // Typed.
    QVERIFY2(view.runCommand("Right spread -5 group pairs cross mirror"), qPrintable(view.commandMessage()));
    const Layer *rl = nullptr;
    for (const Layer &l : st->cue(c1)->layers)
        if (l.target == tr)
            rl = &l;
    QVERIFY(rl != nullptr);
    QCOMPARE(rl->look(KeySpread)->value, QString("-5"));
    QCOMPARE(rl->look(KeyGrouping)->value, QString("pairs"));
    QCOMPARE(rl->look(KeyCross)->value, QString("mirror"));
    QVERIFY2(view.runCommand("Left aim DS-Edge"), qPrintable(view.commandMessage()));
    QVERIFY(!view.runCommand("Left spread 9"));
    QVERIFY(view.commandMessage().contains("spread -5"));
}

/* ⌘C / ⌘V / ⌘D in the tree: cues (as a run, after the selected cue) and
   layers (into the selected cue), one undo step each; the command line's
   own ⌘C / ⌘V are left alone. `help` shows over the command line, Esc
   closes it, a click on an example puts it in the line. */
void ShowTreeView_Test::copyPasteAndHelp()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    const quint32 c2 = st->addCueNumbered(list, "2", "Two");
    Target t;
    t.groups << towers->id();
    st->setLayerLook(c1, st->addLayer(c1, t), st->lookForPalette(full));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QVERIFY(view.selectNode(c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Copy);
    QVERIFY(view.selectNode(c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QCOMPARE(st->cueList(list)->cues.last().number, QString("3"));
    QCOMPARE(st->cueList(list)->cues.last().name, QString("One"));
    QCOMPARE(view.currentId(), st->cueList(list)->cues.last().id);
    QVERIFY(st->undo());
    QCOMPARE(st->cueList(list)->cues.count(), 2);
    // ⌘D: right after, as a point cue between 1 and 2 (in a tracking list
    // it offers + Cue first: Duplicate answered; then which gives way, 2 or
    // the copy: the copy).
    QSettings().remove(ShowTreeView::duplicateSettingKey());
    view.setDuplicateAsker([](const QString &, bool *) { return ShowTreeView::DuplicateCopy; });
    view.setRoomAsker([](const ShowTreeCommand::Room &) { return ShowTreeView::RoomPoints; });
    QVERIFY(view.selectNode(c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(st->cueList(list)->cues.at(1).number, QString("1.5"));
    // A layer copied, pasted into another cue.
    const quint32 layer = st->cue(c1)->layers.first().id;
    QVERIFY(view.selectNode(layer, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Copy);
    QVERIFY(view.selectNode(c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QVERIFY(st->cue(c2)->layers.first().target == t);

    // The command line keeps its own copy and paste.
    QLineEdit *line = view.commandLine();
    line->setFocus();
    line->setText("Towers dimmer");
    line->selectAll();
    const int cues = int(st->cueList(list)->cues.count());
    QTest::keySequence(line, QKeySequence::Copy);
    QTest::keySequence(line, QKeySequence::Paste);
    QCOMPARE(int(st->cueList(list)->cues.count()), cues);
    QCOMPARE(st->cue(c2)->layers.count(), 1);

    // help: shown, Esc closes it; an example clicked goes in the line.
    QVERIFY(!view.isHelpShown());
    QVERIFY(view.runCommand("help"));
    QVERIFY(view.isHelpShown());
    QVERIFY(view.helpOutput().contains("Record and copy"));
    QVERIFY(view.runCommand("help paste"));
    QVERIFY2(view.helpOutput().contains("after the selected cue"), qPrintable(view.helpOutput()));
    QTextBrowser *out = view.findChild<QTextBrowser *>("stCommandHelp");
    emit out->anchorClicked(QUrl("ex:" + QString::fromUtf8(QUrl::toPercentEncoding("Towers dimmer 45"))));
    QCOMPARE(line->text(), QString("Towers dimmer 45"));
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(!view.isHelpShown());
    // A misspelling says what was meant.
    QVERIFY(!view.runCommand("recrod"));
    QVERIFY2(view.commandMessage().contains("record"), qPrintable(view.commandMessage()));
}

/* Branson (2026-10-17): Library | Tree | Editor, the Look Editor under the
   editor; a drop below the tree's last row is a new layer in the selected
   cue; and adding without dragging -- Return / double-click in the Library
   acts on the tree's selection, ⌘F or / goes to the filter, Return there
   adds the first match. One undo step each; the hint says what Return does. */
/* A split saved while the Workbench was docked in the Show Tree (four panes,
   the hidden page's at 0) brought the page back at no width on the next
   start. Such a state is dropped; and a split moved while docked is not
   saved at all -- closing the Workbench puts the split back as it was. */
void ShowTreeView_Test::aSplitSavedWhileDockedDoesNotHideThePage()
{
    // The user's own showtree/splitter2: 127 | 171 | 0 | 1162.
    const QByteArray users = QByteArray::fromBase64("AAAA/wAAAAEAAAAEAAAAfwAAAKsAAAAAAAAEigH/////AQAAAAEA");
    QSettings().setValue("showtree/splitter2", users);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1400, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QSplitter *split = view.findChild<QSplitter *>("stSplitter");
        QSplitter *page = view.findChild<QSplitter *>("stVSplitter");
        QVERIFY(split != nullptr && page != nullptr);
        QCOMPARE(split->count(), 3);
        QVERIFY2(page->width() > 200, qPrintable(QString("the page came back %1 px wide").arg(page->width())));
        QVERIFY2(!QSettings().contains("showtree/splitter2"), "the four-pane state was kept");

        // Docked: moving the split saves nothing.
        QVERIFY(view.openInWorkbench(c1));
        QVERIFY(view.isWorkbenchDocked());
        QCOMPARE(split->count(), 4);
        emit split->splitterMoved(300, 1);
        QVERIFY2(!QSettings().contains("showtree/splitter2"), "a split was saved with the Workbench docked");
        QVERIFY(view.closeWorkbench());
        QVERIFY(page->isVisible() && page->width() > 200);
        // Back to the page: a move is saved, three panes, the page showing.
        emit split->splitterMoved(300, 1);
        const QByteArray saved = QSettings().value("showtree/splitter2").toByteArray();
        QVERIFY(!saved.isEmpty());
        QDataStream in(saved);
        in.setVersion(QDataStream::Qt_5_0);
        qint32 marker = 0, version = 0;
        QList<int> sizes;
        in >> marker >> version >> sizes;
        QCOMPARE(sizes.size(), 3);
        QVERIFY(sizes.at(2) > 0);
    }
    // A good three-pane state is still restored.
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1400, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(QSettings().contains("showtree/splitter2"));
        QVERIFY(view.findChild<QSplitter *>("stVSplitter")->width() > 200);
    }
    QSettings().remove("showtree/splitter2");
}

void ShowTreeView_Test::libraryTreeEditorAndAddingWithoutDragging()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    group("Floor", 4, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QSplitter *split = view.findChild<QSplitter *>("stSplitter");
    QVERIFY(split != nullptr && split->count() == 3);
    QVERIFY(split->widget(0)->isAncestorOf(view.library()));
    QCOMPARE(split->widget(1)->objectName(), QString("stTreePane"));     // the search field and the tree
    QSplitter *editorCol = qobject_cast<QSplitter *>(split->widget(2));
    QVERIFY(editorCol != nullptr);
    QVERIFY(editorCol->isAncestorOf(view.lookEditor()));
    QVERIFY(editorCol->isAncestorOf(view.findChild<QWidget *>("stInspector")));

    // Below the last row: a new layer in the selected cue.
    QTreeWidget *tree = view.tree();
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(view.selectNode(c1));
    const QPoint below(20, tree->viewport()->height() - 5);
    QVERIFY(tree->itemAt(below) == nullptr);
    QCOMPARE(dragAndDrop(tree->viewport(), below, idsMime(FixtureGroupSource::fixtureGroupMimeType(), { towers->id() }),
                         hint), QString("New layer in 1 One: Towers"));
    QCOMPARE(st->cue(c1)->layers.count(), 1);

    // Return in the Library, a cue selected: a new layer, the cue stays.
    QVERIFY(view.selectNode(c1));
    QTreeWidget *lib = view.library();
    lib->clearSelection();
    QTreeWidgetItem *u = nullptr;
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if ((*it)->text(0) == "USTs (2)" && (*it)->parent()->text(0) == "Fixture Groups")
            u = *it;
    QVERIFY(u != nullptr);
    u->setSelected(true);
    lib->setCurrentItem(u);
    QCOMPARE(view.libraryReturnHint(), QString("Return: a new layer on USTs in 1 One"));
    lib->setFocus();
    QTest::keyClick(lib, Qt::Key_Return);
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    QCOMPARE(st->undoText(), QString("Add layer"));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layers.count(), 1);

    // A layer selected: double-click a palette -> that layer's look; a
    // group -> added to it.
    const quint32 layer = st->cue(c1)->layers.first().id;
    QVERIFY(view.selectNode(layer, c1));
    lib->clearSelection();
    QTreeWidgetItem *b = libraryItem(lib, "Blue");
    QVERIFY(b != nullptr);
    b->setSelected(true);
    emit lib->itemDoubleClicked(b, 0);
    QVERIFY(st->cue(c1)->layer(layer)->look(KeyColour) != nullptr);
    QVERIFY(view.selectNode(layer, c1));
    lib->clearSelection();
    u = nullptr;                                // the Library was rebuilt
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if ((*it)->text(0) == "USTs (2)" && (*it)->parent()->text(0) == "Fixture Groups")
            u = *it;
    QVERIFY(u != nullptr);
    u->setSelected(true);
    QVERIFY(view.applyLibrarySelection());
    QCOMPARE(st->cue(c1)->layer(layer)->target.groups, QList<quint32>({ towers->id(), usts->id() }));
    Q_UNUSED(blue)

    // Keyboard only: ⌘F, type, Return -- the first match, as a new layer.
    QVERIFY(view.selectNode(c1));
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_Slash);
    QLineEdit *filter = view.findChild<QLineEdit *>("stLibraryFilter");
    QTRY_VERIFY(filter->hasFocus());
    QTest::keyClicks(filter, "Floo");
    lib->clearSelection();
    QTest::keyClick(filter, Qt::Key_Return);
    QCOMPARE(st->cue(c1)->layers.count(), 2);
    QVERIFY(st->cue(c1)->layers.last().target.groups.count() == 1);
    // ⌘F from the Library is its filter; from the tree it is the tree's own
    // search (ShowTreeSearch_Test::findGoesToTheSearchFromTheTree).
    lib->setFocus();
    QTRY_VERIFY(lib->hasFocus());
    QTest::keySequence(&view, QKeySequence::Find);
    QTRY_VERIFY(filter->hasFocus());
}

/* Branson (2026-10-17): a named layer still shows what is in it -- in the
   tree after its name (whole in the tooltip), on the cue page, and on its
   page as "Contains:" with each group a link (to the Library) and a ✕ to
   take it out. Its name works on the command line and completes. */
void ShowTreeView_Test::namedLayersShowWhatTheyHold()
{
    FixtureGroup *a = group("TrussC", 0, 2);
    FixtureGroup *b = group("TrussW", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    Target t;
    t.groups << a->id() << b->id();
    const quint32 layer = st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidgetItem *row = rowOf(view.tree(), ShowTreeView::LayerNode, layer, c1);
    QCOMPARE(row->text(0), QString("TrussC + TrussW"));       // unnamed: its groups
    QVERIFY(st->renameNode(layer, "Truss wash"));
    row = rowOf(view.tree(), ShowTreeView::LayerNode, layer, c1);
    QCOMPARE(row->text(0), QString("Truss wash"));           // the short name only
    QVERIFY2(row->toolTip(0).startsWith("TrussC (2) · TrussW (2) — 4 fixture(s)"), qPrintable(row->toolTip(0)));
    QVERIFY(view.selectNode(c1));
    QCOMPARE(view.cueLayerItems().first(),
             QString("Truss wash\n    TrussC (2) · TrussW (2) — 4 fixture(s)"));

    QVERIFY(view.selectNode(layer, c1));
    QCOMPARE(view.layerContentsText(), QString("Contains: TrussC (2) ✕ · TrussW (2) ✕ — 4 fixture(s)"));
    QLabel *contents = view.findChild<QLabel *>("stLayerContents");
    emit contents->linkActivated(QString("show:g:%1").arg(b->id()));
    QVERIFY(view.library()->currentItem() != nullptr);
    QCOMPARE(view.library()->currentItem()->data(0, ShowTreeView::IdRole).toUInt(), b->id());
    emit contents->linkActivated(QString("rm:g:%1").arg(a->id()));
    QCOMPARE(st->cue(c1)->layer(layer)->target.groups, QList<quint32>({ b->id() }));
    QCOMPARE(st->cue(c1)->layer(layer)->name, QString("Truss wash"));
    QVERIFY(view.selectNode(layer, c1));
    QCOMPARE(view.layerContentsText(), QString("Contains: TrussW (2)"));   // the last: no ✕
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(layer)->target.groups.count(), 2);

    // Its name on the command line, and Tab.
    QVERIFY(view.selectNode(c1));
    QVERIFY2(view.runCommand("Truss wash dimmer Full"), qPrintable(view.commandMessage()));
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(st->cue(c1)->layer(layer)->look(KeyDimmer)->palettes, QList<quint32>({ full }));
    QLineEdit *line = view.commandLine();
    line->setFocus();
    line->setText("Truss w");
    QTest::keyClick(line, Qt::Key_Tab);
    QCOMPARE(line->text(), QString("Truss wash "));
    // The command line says what a selected layer holds.
    QVERIFY(view.selectNode(layer, c1));
    QVERIFY2(line->placeholderText().contains("TrussC (2) · TrussW (2)"), qPrintable(line->placeholderText()));
}

/* Branson (2026-10-17): several layers selected are edited together -- the
   page says how many, Release is ticked / unticked / part-ticked and a click
   sets it on all, a value set (dropped, picked) goes on all in one undo
   step, a row shows the value they share or "mixed"; the command line acts
   on them; across cues too. */
void ShowTreeView_Test::editSeveralLayersAtOnce()
{
    FixtureGroup *a = group("A", 0, 1);
    FixtureGroup *b = group("B", 1, 1);
    FixtureGroup *c = group("C", 2, 1);
    FixtureGroup *d = group("D", 3, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 red = colour(Qt::red, "Red");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    const quint32 c2 = st->addCueNumbered(list, "2", "Two");
    auto layerOn = [&](quint32 cue, FixtureGroup *g) {
        Target t;
        t.groups << g->id();
        return st->addLayer(cue, t);
    };
    const quint32 la = layerOn(c1, a), lb = layerOn(c1, b), lc = layerOn(c1, c), ld = layerOn(c2, d);
    st->setLayerRelease(c1, la, true);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    view.tree()->clearSelection();
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, la, c1));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lb, c1), Qt::ControlModifier);
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lc, c1), Qt::ControlModifier);
    QCOMPARE(view.multiLayers().count(), 3);
    QLabel *title = view.findChild<QWidget *>("stLayerPage")->findChildren<QLabel *>().first();
    QCOMPARE(title->text(), QString("3 layers in cue 1 One — edited together"));
    QCOMPARE(view.layerContentsText(), QString("A · B · C — 3 fixture(s)"));
    // What no light in any of them has is on the ⓘ, as on one layer's page.
    QCOMPARE(rowFor(view.attributeRows(), "Dimmer"), QString("Dimmer | — | "));
    QCOMPARE(rowFor(view.attributeRows(), "Gobo"), QString());
    QCOMPARE(lacksText(view), QString("These lights have no colour mixing, pan, tilt, gobo, zoom, focus, frost or iris."));

    // Release: part-ticked; a click releases all; again, carries all.
    QCheckBox *release = view.findChild<QCheckBox *>("stLayerRelease");
    QCOMPARE(release->checkState(), Qt::PartiallyChecked);
    release->click();
    QVERIFY(st->cue(c1)->layer(lb)->release && st->cue(c1)->layer(lc)->release);
    QCOMPARE(st->undoText(), QString("Release 3 layers"));
    QCOMPARE(view.multiLayers().count(), 3);            // still edited together
    QCOMPARE(release->checkState(), Qt::Checked);
    release->click();
    QVERIFY(!st->cue(c1)->layer(la)->release && !st->cue(c1)->layer(lc)->release);

    // A colour on all three, one undo step; the row shows it.
    QVERIFY(view.dropPalettes(c1, view.currentId(), { blue }));
    for (quint32 l : { la, lb, lc })
        QCOMPARE(st->cue(c1)->layer(l)->look(KeyColour)->palettes, QList<quint32>({ blue }));
    QCOMPARE(st->undoText(), QString("Set Colour on 3 layers"));
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | Blue | "));
    QVERIFY(st->undo());
    QVERIFY(st->cue(c1)->layer(lb)->look(KeyColour) == nullptr);
    QVERIFY(st->redo());
    // One different: "mixed".
    QVERIFY(st->setLayerLook(c1, lb, st->lookForPalette(red)));
    QCOMPARE(rowFor(view.attributeRows(), "Colour"), QString("Colour | mixed | "));
    // None on all from the row.
    QVERIFY(view.setAttributeNone(c1, view.currentId(), KeyColour));
    QVERIFY(st->cue(c1)->layer(la)->look(KeyColour)->none && st->cue(c1)->layer(lb)->look(KeyColour)->none);

    // The command line: an attribute first acts on the selection.
    QVERIFY2(view.runCommand("dimmer 45"), qPrintable(view.commandMessage()));
    for (quint32 l : { la, lb, lc })
        QVERIFY(st->cue(c1)->layer(l)->look(KeyDimmer) != nullptr);
    QVERIFY(st->undo());
    QVERIFY(st->cue(c1)->layer(la)->look(KeyDimmer) == nullptr);
    QVERIFY(st->redo());
    QVERIFY2(view.runCommand("release on"), qPrintable(view.commandMessage()));
    QVERIFY(st->cue(c1)->layer(lc)->release);

    // Across cues.
    view.tree()->clearSelection();
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, la, c1));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, ld, c2), Qt::ControlModifier);
    QCOMPARE(view.multiLayers().count(), 2);
    QCOMPARE(view.findChild<QWidget *>("stLayerPage")->findChildren<QLabel *>().first()->text(),
             QString("2 layers in 2 cues — edited together"));
    QVERIFY(view.dropPalettes(c2, ld, { red }));
    QCOMPARE(st->cue(c1)->layer(la)->look(KeyColour)->palettes, QList<quint32>({ red }));
    QCOMPARE(st->cue(c2)->layer(ld)->look(KeyColour)->palettes, QList<quint32>({ red }));
    QVERIFY(view.setReleaseOnSelected(true));
    QVERIFY(st->cue(c2)->layer(ld)->release);
}

/****************************************************************************
 * P4 (2026-10-17): reusable layers and cues, Detach a list, Convert
 ****************************************************************************/

/* Make reusable: the tree marks a use ⟲ (and how many), the page says so
   with Used by and Unlink here, the Library lists it under All → Reusable,
   and a drop of it on a cue is a use there -- an edit to one is an edit to
   all. Delete asks while it is used. */
void ShowTreeView_Test::reusablesInTheTreeAndTheLibrary()
{
    FixtureGroup *bs = group("BackStage", 0, 2);
    FixtureGroup *steps = group("Steps", 2, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 l1 = st->addLayer(c1, Target { { bs->id() }, {}, {}, 0xFFFFFFFF });
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));
    const quint32 other = st->addCueList(prod, "Other");
    const quint32 o1 = st->addCue(other, -1, "Walk-in");
    QVERIFY(st->setLayerLook(o1, st->addLayer(o1, Target { { steps->id() }, {}, {}, 0xFFFFFFFF }),
                             st->lookForPalette(full)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QStringList asked;
    view.setConfirm([&asked](const QString &title, const QString &text, const QString &) {
        asked << title + ": " + text;
        return true;
    });

    // Before: the page offers it.
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(view.reuseLineText().contains("Make Reusable…"));
    QVERIFY(libraryItem(view.library(), "(none yet: right-click a layer or a cue → Make reusable…)") != nullptr);
    const quint32 rid = st->makeLayerReusable(c1, l1, "Back Wash");
    QVERIFY(rid != invalidId());
    QTRY_VERIFY(treeText(view.tree()).join("\n").contains("⟲ Back Wash"));
    QTRY_VERIFY(libraryItem(view.library(), "⟲ Back Wash — layer, used in 1") != nullptr);
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY2(view.reuseLineText().contains("Reusable layer Back Wash — used in 1"), qPrintable(view.reuseLineText()));

    // Dragged onto the other list's cue page: a use there, said before.
    QVERIFY(view.selectNode(o1));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QWidget *page = view.findChild<QWidget *>("stCuePage");
    QCOMPARE(dragAndDrop(page, barePage(page),
                         idsMime(ShowTreeView::reusableMimeType(), { rid }), hint),
             QString("⟲ Back Wash → a layer in 1 Walk-in, linked: an edit to it is an edit to every use"));
    QCOMPARE(st->reusableUses(rid).count(), 2);
    QTRY_VERIFY(libraryItem(view.library(), "⟲ Back Wash — layer, used in 2") != nullptr);
    const quint32 use = st->cue(o1)->layers.last().id;
    // An edit there (a palette dropped on its row) reaches list L's.
    QVERIFY(view.dropPalettes(o1, use, { full }));
    QCOMPARE(st->cue(c1)->layer(l1)->look(KeyDimmer)->palettes, QList<quint32>({ full }));
    // Used by: both cues.
    const QStringList usedBy = view.reusableUsedBy(rid);
    QCOMPARE(usedBy, QStringList({ "L 1 One", "Other 1 Walk-in" }));

    // A cue made reusable and used in L after cue 2, from the Library (Return).
    const quint32 rc = st->makeCueReusable(o1);
    QVERIFY(rc != invalidId());
    QVERIFY(view.selectNode(c2));
    QTRY_VERIFY(libraryItem(view.library(), "⟲ Walk-in — cue, used in 1") != nullptr);
    view.library()->clearSelection();
    libraryItem(view.library(), "⟲ Walk-in — cue, used in 1")->setSelected(true);
    QVERIFY(view.applyLibrarySelection());
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    const quint32 c3 = st->cueList(list)->cues.last().id;
    QCOMPARE(st->cue(c3)->reusable, rc);
    QCOMPARE(view.currentId(), c3);
    QVERIFY(treeText(view.tree()).join("\n").contains("⟲ 3 Walk-in"));
    QVERIFY(view.reuseLineText().contains("Reusable cue Walk-in — used in 2"));

    // Unlink here, from the page's link: L's use stays as it is, unlinked.
    QLabel *line = view.findChild<QLabel *>("stCueReuse");
    emit line->linkActivated("unlink");
    QCOMPARE(st->cue(c3)->reusable, invalidId());
    QCOMPARE(st->reusableUses(rc).count(), 1);
    // No badge; the row's tooltip says where it came from (open 20).
    QTRY_VERIFY(rowOf(view.tree(), ShowTreeView::CueNode, c3) != nullptr);
    QVERIFY(!rowOf(view.tree(), ShowTreeView::CueNode, c3)->text(0).startsWith("⟲"));
    QVERIFY2(rowOf(view.tree(), ShowTreeView::CueNode, c3)->toolTip(0).startsWith("Unlinked from Walk-in"),
             qPrintable(rowOf(view.tree(), ShowTreeView::CueNode, c3)->toolTip(0)));
    QCOMPARE(st->cue(c3)->unlinkedFrom, QString("Walk-in"));

    // Delete while used: asked, then the uses are plain copies.
    QVERIFY(view.deleteReusable(rid));
    QCOMPARE(asked.count(), 1);
    // L 1, Other 1, L 3 (a copy of Walk-in, its layer still a use) and the reusable cue Walk-in
    QVERIFY2(asked.first().contains("used in 4 place"), qPrintable(asked.first()));
    QVERIFY(st->reusableLayer(rid) == nullptr);
    QCOMPARE(st->cue(c1)->layer(l1)->reusable, invalidId());
    QVERIFY(rowOf(view.tree(), ShowTreeView::LayerNode, l1, c1)->toolTip(0).startsWith("Unlinked from "));
    view.setConfirm([](const QString &, const QString &, const QString &) { return false; });
    QVERIFY(!view.deleteReusable(rc));               // cancelled
    QVERIFY(st->reusableCue(rc) != nullptr);
}

/* The calling script is one click from a cue list's page (it was four levels
   down: More, Cue Sheet, Calling Script); an empty list offers to start from
   one. Not on a sub-cue list's page. */
void ShowTreeView_Test::theCallingScriptIsOnTheListPage()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "Show", ListMode::Tracking);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(list));
    QPushButton *script = view.findChild<QPushButton *>("stListCallingScript");
    QVERIFY(script != nullptr);
    QVERIFY(script->isVisibleTo(&view));
    QVERIFY2(script->text().startsWith("Start from a Script"), qPrintable(script->text()));
    QVERIFY(view.findChild<CallingScriptView *>() == nullptr);
    script->click();
    CallingScriptView *window = view.findChild<CallingScriptView *>();
    QVERIFY(window != nullptr);
    QVERIFY(window->isVisible());
    QCOMPARE(window->productionId(), prod);
    window->hide();
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    auto shots = [&](const QString &tag) {
        if (shotDir.isEmpty())
            return;
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
        {
            view.resize(sz);
            QTest::qWait(250);
            view.grab().save(QStringLiteral("%1/list-page-%2-%3x%4.png").arg(shotDir, tag).arg(sz.width()).arg(sz.height()));
        }
    };
    view.resize(1024, 640);
    QTest::qWait(250);
    QVERIFY2(!view.findChild<QScrollArea *>("stListScroll")->horizontalScrollBar()->isVisible(),
             "the empty list's page scrolls sideways");
    shots(QStringLiteral("empty"));

    // A list with a cue offers the script itself.
    st->addCue(list, 1, "A");
    QVERIFY(view.selectNode(list));
    QVERIFY(script->isVisibleTo(&view));
    QCOMPARE(script->text(), QStringLiteral("Calling Script…"));
    shots(QStringLiteral("cue"));

    // At the smallest window the description is whole (the page scrolls
    // instead of squeezing it, cut top and bottom).
    view.resize(1024, 640);
    QTest::qWait(250);
    QLabel *info = view.findChild<QLabel *>("stListInfo");
    QVERIFY(info != nullptr && info->isVisible() && !info->text().isEmpty());
    QScrollArea *listScroll = view.findChild<QScrollArea *>("stListScroll");
    QVERIFY(listScroll != nullptr);
    QVERIFY2(!listScroll->horizontalScrollBar()->isVisible(), "the list page scrolls sideways");
    QVERIFY2(info->height() >= info->heightForWidth(info->width()),
             qPrintable(QString("description %1 high, needs %2").arg(info->height()).arg(info->heightForWidth(info->width()))));
}

/* The list page's Convert to tracking… shows the plan and converts in one
   step; Detach to plain chaser… asks and hands the chaser over. */
void ShowTreeView_Test::convertAndDetachFromTheListPage()
{
    FixtureGroup *a = group("A", 0, 1);
    FixtureGroup *b = group("B", 1, 1);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    Scene *sa = new Scene(m_doc);
    sa->setName("A-Full");
    sa->addFixtureGroup(a->id());
    sa->addPalette(full);
    m_doc->addFunction(sa);
    Scene *sb = new Scene(m_doc);
    sb->setName("B-Half");
    sb->addFixtureGroup(b->id());
    sb->addPalette(half);
    m_doc->addFunction(sb);
    Collection *one = new Collection(m_doc);
    one->setName("0.0.1-One");
    m_doc->addFunction(one);
    one->addFunction(sa->id());
    Collection *two = new Collection(m_doc);
    two->setName("0.0.2-Two");
    m_doc->addFunction(two);
    // A copy of A-Full, not A-Full itself: the import tracks only what the
    // steps share (the same function); Convert reads the values.
    Scene *sa2 = new Scene(m_doc);
    sa2->setName("A-Full 2");
    sa2->addFixtureGroup(a->id());
    sa2->addPalette(full);
    m_doc->addFunction(sa2);
    two->addFunction(sa2->id());
    two->addFunction(sb->id());
    Chaser *chaser = new Chaser(m_doc);
    chaser->setName("Song");
    m_doc->addFunction(chaser);
    chaser->addStep(ChaserStep(one->id()));
    chaser->addStep(ChaserStep(two->id()));

    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.importChaser(chaser->id(), false);
    const quint32 listId = st->productions().last().lists.first().id;
    QVERIFY(view.selectNode(listId));
    QPushButton *convert = view.findChild<QPushButton *>("stListConvert");
    QPushButton *detach = view.findChild<QPushButton *>("stListDetach");
    QVERIFY(convert != nullptr && detach != nullptr);
    QVERIFY(convert->isEnabled());

    QString details;
    view.setConfirm([&details](const QString &, const QString &, const QString &d) {
        details = d;
        return true;
    });
    convert->click();
    QVERIFY2(details.contains("0.0.2 Two: tracks from 0.0.1 One"), qPrintable(details));
    QVERIFY2(details.contains("all of it tracks in, layer taken out"), qPrintable(details));
    QCOMPARE(st->cueList(listId)->mode, ListMode::Tracking);
    QCOMPARE(st->cueList(listId)->cues.at(1).layers.count(), 1);
    QVERIFY(view.findChild<QLabel *>("stDropHint")->text().contains("tracks now"));
    // Again: nothing more to convert, said.
    convert->click();
    QVERIFY(view.findChild<QLabel *>("stDropHint")->text().contains("Nothing to convert"));
    QCOMPARE(st->cueList(listId)->mode, ListMode::Tracking);

    const quint32 chaserId = st->cueList(listId)->chaser;
    detach->click();
    QVERIFY(st->cueList(listId) == nullptr);
    QVERIFY(!st->isGenerated(chaserId));
    QVERIFY(m_doc->function(chaserId) != nullptr);
    QVERIFY(st->undo());
    QVERIFY(st->cueList(listId) != nullptr);
    QVERIFY(st->isGenerated(chaserId));
}

/* F4 (workflow evaluation 2026-12-05): a value set again to exactly what
   tracks in reads "= tracked" in the tree and on the layer page; Tidy
   Repeats on the list page says how many, shows the plan and takes them out
   in one undo step. */
void ShowTreeView_Test::tidyRepeatsFromTheListPage()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *back = group("Back", 2, 1);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Song");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 first = st->addLayer(c1, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c1, first, st->lookForPalette(full)));
    const quint32 again = st->addLayer(c2, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c2, again, st->lookForPalette(full)));
    const quint32 backLayer = st->addLayer(c2, groupTarget(back->id()));
    QVERIFY(st->setLayerLook(c2, backLayer, st->lookForPalette(half)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    auto layerRow = [&](quint32 cueId, quint32 layerId) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
                && (*it)->data(0, ShowTreeView::CueRole).toUInt() == cueId
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == layerId)
                return *it;
        return nullptr;
    };
    // The tree: Two's Towers says so; its Back (new here) and One's don't.
    QVERIFY(layerRow(c2, again) != nullptr && layerRow(c2, backLayer) != nullptr && layerRow(c1, first) != nullptr);
    QCOMPARE(layerRow(c2, again)->text(ShowTreeView::InfoCol), QString("= tracked"));
    QVERIFY(layerRow(c2, again)->toolTip(ShowTreeView::InfoCol).contains("Tidy Repeats"));
    // At the smallest window the text is whole, not "= tr…" (UX-36).
    view.resize(1024, 640);
    for (int i = 0; i < 5; ++i)
        QCoreApplication::processEvents();
    QVERIFY2(view.tree()->header()->sectionSize(ShowTreeView::InfoCol)
                 >= view.tree()->fontMetrics().horizontalAdvance(layerRow(c2, again)->text(ShowTreeView::InfoCol)),
             "the info column cuts \"= tracked\"");
    QVERIFY(layerRow(c2, backLayer)->text(ShowTreeView::InfoCol).isEmpty());
    QVERIFY(layerRow(c1, first)->text(ShowTreeView::InfoCol).isEmpty());

    // The layer page: the value, "= tracked from" the cue it comes from
    // (the rows a page had before go later: the one shown).
    auto shownRow = [&view]() -> QLabel * {
        // New rows show from the event loop (QLayout), old ones are hidden.
        for (int i = 0; i < 3; ++i)
            QCoreApplication::processEvents();
        for (QLabel *l : view.findChildren<QLabel *>("stRow:Dimmer"))
            if (l->isVisible())
                return l;
        return nullptr;
    };
    QVERIFY(view.selectNode(again, c2));
    QLabel *value = shownRow();
    QVERIFY(value != nullptr);
    QVERIFY2(value->text().contains("= tracked from " + st->cueNumber(*st->cueList(list), 0)), qPrintable(value->text()));
    QVERIFY(value->toolTip().contains("Tidy Repeats"));
    QVERIFY(view.selectNode(first, c1));
    value = shownRow();
    QVERIFY(value != nullptr);
    QVERIFY2(!value->text().contains("= tracked"), qPrintable(value->text()));

    // The list page: how many, then the plan, then one step.
    QVERIFY(view.selectNode(list));
    QPushButton *tidy = view.findChild<QPushButton *>("stListTidy");
    QVERIFY(tidy != nullptr);
    QVERIFY(tidy->isVisible());
    QVERIFY(tidy->isEnabled());
    QVERIFY2(tidy->toolTip().contains("1 value"), qPrintable(tidy->toolTip()));
    QString text, details;
    view.setConfirm([&](const QString &, const QString &t, const QString &d) {
        text = t;
        details = d;
        return true;
    });
    tidy->click();
    QVERIFY2(text.contains("Every cue plays exactly as it does now"), qPrintable(text));
    QVERIFY2(details.contains("tracks in, taken out"), qPrintable(details));
    QCOMPARE(st->repeatedLookCount(list), 0);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(st->cue(c2)->layers.first().id, backLayer);
    QVERIFY(view.findChild<QLabel *>("stDropHint")->text().contains("tidied"));
    QVERIFY(view.selectNode(list));
    QVERIFY(!tidy->isEnabled());
    // One undo step.
    QVERIFY(st->undo());
    QCOMPARE(st->repeatedLookCount(list), 1);
    QCOMPARE(st->cue(c2)->layers.count(), 2);
}

/* F4: Duplicate (⌘D, the cue's menu) on a cue of a tracking list offers
   + Cue: a new cue after it that tracks (plays the same, follows later
   changes); Duplicate still makes the copy; "Don't ask again" answers next
   time. Elsewhere (Non-tracking, a layer) Duplicate as ever. */
void ShowTreeView_Test::duplicateInATrackingListOffersAddCue()
{
    QSettings().remove(ShowTreeView::duplicateSettingKey());
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    int asked = 0;
    QString question;
    ShowTreeView::DuplicateChoice answer = ShowTreeView::DuplicateAddCue;
    bool remember = false;
    view.setDuplicateAsker([&](const QString &t, bool *dontAsk) {
        ++asked;
        question = t;
        *dontAsk = remember;
        return answer;
    });
    // Where there is a cue right after, a copy goes on a point number.
    view.setRoomAsker([](const ShowTreeCommand::Room &) { return ShowTreeView::RoomPoints; });
    auto count = [&](quint32 id) { return int(st->cueList(id)->cues.count()); };

    // ⌘D: asked; + Cue tracks from it, sets nothing again, plays the same.
    QTreeWidget *tree = view.tree();
    QVERIFY(view.selectNode(c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(asked, 1);
    QVERIFY2(question.contains("+ Cue") && question.contains("tracking list"), qPrintable(question));
    QCOMPARE(count(list), 2);
    QVERIFY(st->cueList(list)->cues.at(1).layers.isEmpty());
    QCOMPARE(st->repeatedLookCount(list), 0);
    {
        const QList<ResolvedCue> r = st->resolved(*st->cueList(list));
        QVERIFY(stageOf(r.at(1)) == stageOf(r.at(0)));
    }
    QVERIFY2(view.findChild<QLabel *>("stDropHint")->text().contains("tracks from"),
             qPrintable(view.findChild<QLabel *>("stDropHint")->text()));

    // Duplicate chosen: the copy, which sets it all again.
    answer = ShowTreeView::DuplicateCopy;
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.duplicateOrAddCue());
    QCOMPARE(asked, 2);
    QCOMPARE(count(list), 3);
    QCOMPARE(st->repeatedLookCount(list), 1);
    // Cancel: nothing.
    answer = ShowTreeView::DuplicateCancel;
    QVERIFY(view.selectNode(c1));
    QVERIFY(!view.duplicateOrAddCue());
    QCOMPARE(count(list), 3);
    // Don't ask again: the setting answers from then on.
    answer = ShowTreeView::DuplicateAddCue;
    remember = true;
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.duplicateOrAddCue());
    QCOMPARE(count(list), 4);
    QCOMPARE(ShowTreeView::duplicateSetting(), QString("cue"));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.duplicateOrAddCue());
    QCOMPARE(asked, 4);
    QCOMPARE(count(list), 5);
    QSettings().remove(ShowTreeView::duplicateSettingKey());

    // A layer: its cue, asked the same.
    remember = false;
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(view.duplicateOrAddCue());
    QCOMPARE(asked, 5);
    QCOMPARE(count(list), 6);
    // Typed: the copy, no window whatever the setting, and the line says what tracks.
    QLineEdit *command = view.findChild<QLineEdit *>("stCommand");
    QVERIFY(command != nullptr);
    answer = ShowTreeView::DuplicateCancel;
    int cuesNow = count(list);
    for (const QString &setting : { QString(), QStringLiteral("cue"), QStringLiteral("copy") })
        for (const bool layer : { false, true })
        {
            if (setting.isEmpty())
                QSettings().remove(ShowTreeView::duplicateSettingKey());
            else
                QSettings().setValue(ShowTreeView::duplicateSettingKey(), setting);
            QVERIFY(layer ? view.selectNode(l1, c1) : view.selectNode(c1));
            command->setText("dup anyway");
            QTest::keyClick(command, Qt::Key_Return);
            QCOMPARE(asked, 5);
            QVERIFY2(count(list) == ++cuesNow, qPrintable(view.commandMessage()));
            QCOMPARE(int(st->cueList(list)->cues.at(1).layers.count()), 1);
            QVERIFY2(view.commandMessage().startsWith("✓")
                         && view.commandMessage().contains("cue + makes one that tracks instead"),
                     qPrintable(view.commandMessage()));
        }
    QSettings().remove(ShowTreeView::duplicateSettingKey());
    // With nothing after it there is no question at all: the bare word does it.
    const quint32 last = st->cueList(list)->cues.last().id;
    QVERIFY(st->setLayerLook(last, st->addLayer(last, groupTarget(towers->id())), st->lookForPalette(full)));
    QVERIFY(view.selectNode(last));
    command->setText("dup");
    QTest::keyClick(command, Qt::Key_Return);
    QCOMPARE(asked, 5);
    QCOMPARE(count(list), ++cuesNow);
    QCOMPARE(int(st->cueList(list)->cues.last().layers.count()), 1);
    QCOMPARE(command->text(), QString());

    asked = 4;

    // A Non-tracking list (an import): Duplicate as ever, not asked.
    const quint32 plain = st->addCueList(prod, "Imported", ListMode::NonTracking);
    const quint32 p1 = st->addCue(plain, -1, "P1");
    QVERIFY(st->setLayerLook(p1, st->addLayer(p1, groupTarget(towers->id())), st->lookForPalette(full)));
    QVERIFY(view.selectNode(p1));
    QVERIFY(view.duplicateOrAddCue());
    QCOMPARE(asked, 4);
    QCOMPARE(count(plain), 2);
    QCOMPARE(st->cueList(plain)->cues.at(1).layers.count(), 1);
}

/* The menu's Duplicate on a layer said "Pasted 1 layer" and changed nothing:
   a cue has one layer on a group. Now it, ⌘D and `dup` all copy the cue. */
void ShowTreeView_Test::duplicateOnALayerIsItsCue()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    const std::function<void()> ways[] = {
        [&]() {
            QMenu menu;
            view.fillTreeMenu(&menu, view.tree()->currentItem());
            QAction *dup = menu.findChild<QAction *>("stDuplicateLayer");
            QVERIFY(dup != nullptr);
            QCOMPARE(dup->text(), QString("Duplicate the Cue"));
            dup->trigger();
        },
        [&]() { QTest::keySequence(view.tree(), QKeySequence(Qt::CTRL | Qt::Key_D)); },
        [&]() { QVERIFY(view.runCommand("dup")); },
    };
    for (const std::function<void()> &way : ways)
    {
        QVERIFY(view.selectNode(l1, c1));
        const int depth = st->undoDepth();
        way();
        QCOMPARE(st->cueList(list)->cues.count(), 2);
        QCOMPARE(st->cueList(list)->cues.at(1).layers.count(), 1);
        QCOMPARE(st->cue(c1)->layers.count(), 1);
        QCOMPARE(view.currentCueId(), st->cueList(list)->cues.at(1).id);
        QCOMPARE(st->undoDepth(), depth + 1);
        QVERIFY(st->undoShared());
    }
}

/* UX-92: the cues selected in the tree are what a typed word acts on, as
   they are what the menu acts on; a run of cues typed selects them. */
void ShowTreeView_Test::cuesSelectedTakeTheTypedLine()
{
    group("Towers", 0, 1);
    dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> cues;
    for (int i = 0; i < 5; ++i)
        cues << st->addCueNumbered(list, QString::number(i + 1), QString("Cue %1").arg(i + 1));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto selected = [&]() {
        QList<quint32> out;
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->isSelected())
                out << (*it)->data(0, ShowTreeView::IdRole).toUInt();
        return out;
    };

    clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::CueNode, cues.at(1)));
    clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::CueNode, cues.at(2)), Qt::ControlModifier);
    QVERIFY2(view.runCommand("skip"), qPrintable(view.commandMessage()));
    QVERIFY(st->cue(cues.at(1))->skip && st->cue(cues.at(2))->skip && !st->cue(cues.at(3))->skip);
    QCOMPARE(selected(), cues.mid(1, 2));
    // Undo and what follows: still those two.
    QVERIFY(view.runCommand("unskip"));
    QVERIFY(!st->cue(cues.at(1))->skip && !st->cue(cues.at(2))->skip);
    QCOMPARE(selected(), cues.mid(1, 2));

    // Named: selected in the tree, for the next line and for the menu.
    QVERIFY(view.runCommand("cue 2 thru 4"));
    QCOMPARE(selected(), cues.mid(1, 3));
    QVERIFY(view.runCommand("Towers dimmer Half"));
    QCOMPARE(st->cue(cues.at(1))->layers.count(), 1);
    QCOMPARE(st->cue(cues.at(3))->layers.count(), 0);       // it tracks it
    QCOMPARE(selected(), cues.mid(1, 3));
    // In a cue not selected: the selection stays.
    QVERIFY(view.runCommand("cue 1, 5 fade 2"));
    QCOMPARE(st->cue(cues.at(4))->fadeIn, 2000u);
    QCOMPARE(st->cue(cues.at(2))->fadeIn, 0u);
    QCOMPARE(selected(), cues.mid(1, 3));
    QVERIFY(view.runCommand("delete"));
    QCOMPARE(st->cueList(list)->cues.count(), 2);
}

/* UX-34: the layer page (with a "Blue = tracked from 1" row, which wraps)
   must not make the window taller than a 640 px screen: the inspector
   scrolls instead. It was 808 at 1024x640 (777 before). */
void ShowTreeView_Test::layerPageFitsAShortScreen()
{
    FixtureGroup *steps = group("Steps", 0, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance Hysteria"), "Everybody Scream");
    const quint32 c1 = st->addCue(list, -1, "Curtain");
    const quint32 c2 = st->addCue(list, 0, "Ahhs");
    const quint32 s1 = st->addLayer(c1, groupTarget(steps->id()));
    st->setLayerLook(c1, s1, st->lookForPalette(blue));
    st->setLayerLook(c1, s1, st->lookForPalette(full));
    const quint32 s2 = st->addLayer(c2, groupTarget(steps->id()));
    st->setLayerLook(c2, s2, st->lookForPalette(blue));
    st->setLayerLook(c2, s2, st->lookForPalette(full));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    for (const quint32 cue : { c1, c2 })
    {
        QVERIFY(view.selectNode(cue));
        QVERIFY(view.selectNode(cue == c1 ? s1 : s2, cue));
        for (int i = 0; i < 5; ++i)
            QCoreApplication::processEvents();
        QString why = QString("window wants %1 px tall; inspector wants %2").arg(view.minimumSizeHint().height())
                          .arg(view.m_pages->minimumSizeHint().height());
        for (QWidget *a = view.m_pages; a != nullptr && a->parentWidget() != nullptr; a = a->parentWidget())
            why += QString("; %1 %2").arg(a->metaObject()->className()).arg(a->minimumSizeHint().height());
        for (int i = 0; i < view.m_pages->count(); ++i)
            why += QString("; page%1 %2").arg(i).arg(view.m_pages->widget(i)->minimumSizeHint().height());
        for (QWidget *c : view.m_layerPage->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            why += QString("; L:%1/%2 %3").arg(c->metaObject()->className(), c->objectName()).arg(c->minimumSizeHint().height());
        QVERIFY2(view.minimumSizeHint().height() <= 640, qPrintable(why));
    }
}

/* Pictures of a cue that sets a value again to what tracks in: its layer
   page, the tree, and the list page, at three sizes, when QLC_SHOT_DIR is
   set (prefix QLC_SHOT_PREFIX, "after" by default). Only what the tab had
   before too, so the same test pictures the old build. */
void ShowTreeView_Test::trackedRepeatsShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    FixtureGroup *steps = group("Steps", 0, 2);
    FixtureGroup *tops = group("StepTops", 2, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 low = dimmer(60, "60%");
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 amber = colour(QColor(255, 160, 0), "Amber");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance Hysteria"), "Everybody Scream");
    const quint32 c1 = st->addCue(list, -1, "Curtain");
    const quint32 c2 = st->addCue(list, 0, "Ahhs");
    const quint32 c3 = st->addCue(list, 1, "Lanterns");
    const quint32 s1 = st->addLayer(c1, groupTarget(steps->id()));
    st->setLayerLook(c1, s1, st->lookForPalette(blue));
    st->setLayerLook(c1, s1, st->lookForPalette(full));
    // Ahhs: Steps set again (as ⌘D leaves it), StepTops new.
    const quint32 s2 = st->addLayer(c2, groupTarget(steps->id()));
    st->setLayerLook(c2, s2, st->lookForPalette(blue));
    st->setLayerLook(c2, s2, st->lookForPalette(full));
    const quint32 t2 = st->addLayer(c2, groupTarget(tops->id()));
    st->setLayerLook(c2, t2, st->lookForPalette(amber));
    st->setLayerLook(c2, t2, st->lookForPalette(low));
    // Lanterns: Steps' colour again, its level changed.
    const quint32 s3 = st->addLayer(c3, groupTarget(steps->id()));
    st->setLayerLook(c3, s3, st->lookForPalette(blue));
    st->setLayerLook(c3, s3, st->lookForPalette(low));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const QList<QPair<QSize, QString>> sizes = { { QSize(1024, 640), "1024x640" },
                                                 { QSize(1280, 800), "1280x800" },
                                                 { QSize(1470, 956), "1470x956" } };
    auto shoot = [&](const QString &what, const std::function<bool()> &select) {
        for (const auto &size : sizes)
        {
            view.resize(size.first);
            QVERIFY(select());
            view.tree()->expandAll();
            for (int i = 0; i < 5; ++i)
                QCoreApplication::processEvents();
            QVERIFY(view.grab().save(QString("%1/%2-%3-%4.png").arg(dir, prefix, what, size.second)));
        }
    };
    shoot("layer-page", [&]() { return view.selectNode(s2, c2); });
    shoot("layer-page-partial", [&]() { return view.selectNode(s3, c3); });
    shoot("list-page", [&]() { return view.selectNode(list); });
}

/****************************************************************************
 * R2: palettes in the Library (docs/design/PROGRAMMING_ROLE_DESIGN.md §4.2, P-D8)
 ****************************************************************************/

namespace
{
/* A Virtual Console for one test, gone however the test ends. */
struct ScopedVc
{
    explicit ScopedVc(Doc *doc) { new VirtualConsole(nullptr, doc); }
    ~ScopedVc() { delete VirtualConsole::instance(); }
};

/* The tree's state and the palette folders (an empty folder is PaletteOps'
   alone). */
QString paletteState(Doc *doc)
{
    return treeState(doc) + QStringLiteral("\nfolders ") + doc->paletteOps()->folders().join(QLatin1Char('|'));
}
}

/* "creating an effect in Build doesn't update the list in the Show Tree":
   an EFX or RGB Matrix made, renamed or deleted elsewhere is in the
   Library at once; so is a named effect palette. */
void ShowTreeView_Test::anEffectMadeInBuildIsInTheLibraryAtOnce()
{
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(libraryItem(view.library(), "Sweep") == nullptr);

    EFX *efx = new EFX(m_doc);
    QVERIFY(m_doc->addFunction(efx));
    efx->setName("Sweep");                  // as Build's + New ▾ does: added, then named
    QTRY_VERIFY(libraryItem(view.library(), "Sweep") != nullptr);
    efx->setName("Big Sweep");
    QTRY_VERIFY(libraryItem(view.library(), "Big Sweep") != nullptr);
    QVERIFY(m_doc->deleteFunction(efx->id()));
    QTRY_VERIFY(libraryItem(view.library(), "Big Sweep") == nullptr);

    QLCPalette *ripple = new QLCPalette(QLCPalette::Effect, m_doc);
    ripple->setName("Ripple");
    m_doc->addPalette(ripple);
    QTRY_VERIFY(libraryItem(view.library(), "Ripple") != nullptr);
}

/* "when editing the name in the Show Tree with Enter, it should
   default-select the WORDS, not the CUE# and WORDS". */
void ShowTreeView_Test::renameSelectsTheWords()
{
    QCOMPARE(ShowTreeView::wordsStart("1.2.0 Chorus"), 6);
    QCOMPARE(ShowTreeView::wordsStart("01-02.03-Chorus"), 9);
    QCOMPARE(ShowTreeView::wordsStart("Chorus"), 0);
    QCOMPARE(ShowTreeView::wordsStart("2.5"), 0);

    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Songs");
    const quint32 c1 = st->addCueNumbered(list, "1.2.0", "Chorus");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QVERIFY(view.selectNode(c1));
    view.tree()->setFocus();
    QTest::keyClick(view.tree(), Qt::Key_Return);
    QLineEdit *ed = nullptr;
    QTRY_VERIFY((ed = view.tree()->viewport()->findChild<QLineEdit *>()) != nullptr);
    QCOMPARE(ed->text(), QString("1.2.0 Chorus"));
    QTRY_COMPARE(ed->selectedText(), QString("Chorus"));
    QTest::keyClick(ed, Qt::Key_Escape);

    // No number: all of it (a list).
    QVERIFY(view.selectNode(list));
    view.tree()->setFocus();
    QTest::keyClick(view.tree(), Qt::Key_Return);
    auto songsEditor = [&view]() -> QLineEdit * {
        for (QLineEdit *e : view.tree()->viewport()->findChildren<QLineEdit *>())
            if (e->text() == QString("Songs"))
                return e;
        return nullptr;
    };
    QTRY_VERIFY((ed = songsEditor()) != nullptr);
    QTRY_COMPARE(ed->selectedText(), QString("Songs"));
    QTest::keyClick(ed, Qt::Key_Escape);
}

/* "when I enter on a cue it should only select the name (or empty space if
   not named yet) and require backspace or click to select the id". */
void ShowTreeView_Test::renameLeavesAnUnnamedCuesNumber()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Songs");
    const quint32 numbered = st->addCueNumbered(list, "2.5", "");
    const quint32 digits = st->addCueNumbered(list, "3", "2nd Verse");
    const quint32 plain = st->addCue(list, -1, "");
    const QString own = st->cue(plain)->number;     // the number it was given
    QVERIFY(!own.isEmpty());
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));

    auto open = [&view](quint32 id, int key, const QString &text) -> QLineEdit * {
        if (!view.selectNode(id))
            return nullptr;
        view.tree()->setFocus();
        QTest::keyClick(view.tree(), Qt::Key(key));
        QTest::qWait(50);                   // the late re-select has run too
        for (QLineEdit *e : view.tree()->viewport()->findChildren<QLineEdit *>())
            if (e->isVisible() && e->text() == text)
                return e;
        return nullptr;
    };

    for (int key : { int(Qt::Key_Return), int(Qt::Key_Enter), int(Qt::Key_F2) })
    {
        QLineEdit *ed = open(numbered, key, "2.5 ");
        QVERIFY(ed != nullptr);
        QCOMPARE(ed->selectedText(), QString());
        QCOMPARE(ed->cursorPosition(), 4);
        // Return again changes nothing: still no name, the same number.
        QTest::keyClick(ed, Qt::Key_Return);
        QTest::qWait(50);
        QCOMPARE(st->cue(numbered)->number, QString("2.5"));
        QCOMPARE(st->cue(numbered)->name, QString());
    }

    // Typing names it; the number stays.
    QLineEdit *ed = open(numbered, Qt::Key_Return, "2.5 ");
    QVERIFY(ed != nullptr);
    QTest::keyClicks(ed, "Fog");
    QTest::keyClick(ed, Qt::Key_Return);
    QTRY_COMPARE(st->cue(numbered)->name, QString("Fog"));
    QCOMPARE(st->cue(numbered)->number, QString("2.5"));

    // Named now: only the name. Backspace takes it, the next ones reach the number.
    ed = open(numbered, Qt::Key_Return, "2.5 Fog");
    QVERIFY(ed != nullptr);
    QCOMPARE(ed->selectedText(), QString("Fog"));
    QTest::keyClick(ed, Qt::Key_Backspace);
    QCOMPARE(ed->text(), QString("2.5 "));
    QTest::keyClick(ed, Qt::Key_Backspace);
    QTest::keyClick(ed, Qt::Key_Backspace);
    QCOMPARE(ed->text(), QString("2."));
    QTest::keyClicks(ed, "6 Fog");
    QTest::keyClick(ed, Qt::Key_Return);
    QTRY_COMPARE(st->cue(numbered)->number, QString("2.6"));
    QCOMPARE(st->cue(numbered)->name, QString("Fog"));

    // A name that starts with a digit is all name.
    ed = open(digits, Qt::Key_Return, "3 2nd Verse");
    QVERIFY(ed != nullptr);
    QCOMPARE(ed->selectedText(), QString("2nd Verse"));
    QTest::keyClick(ed, Qt::Key_Escape);
    QTest::qWait(50);                       // Esc redraws the tree a moment later

    // A cue just added, numbered by the app.
    ed = open(plain, Qt::Key_Return, own + ' ');
    QVERIFY(ed != nullptr);
    QCOMPARE(ed->selectedText(), QString());
    QTest::keyClicks(ed, "Haze");
    QTest::keyClick(ed, Qt::Key_Return);
    QTRY_COMPARE(st->cue(plain)->name, QString("Haze"));
    QCOMPARE(st->cue(plain)->number, own);
}

void ShowTreeView_Test::palettesInTheLibrary()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 full = dimmer(255, "Full");
    // An older show's layout (the type the first folder) as loading reads it.
    m_doc->palette(blue)->setPath(QLCPalette::migrateLegacyPath("Palettes/Color/01-Song/", QLCPalette::Color));
    m_doc->palette(full)->setPath("Palettes/01-Song/");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    QVERIFY(st->setLayerLook(c1, st->addLayer(c1, Target { { towers->id() }, {}, {}, 0xFFFFFFFF }),
                             st->lookForPalette(blue)));

    QSettings().remove("showtree/libraryPalettesByType");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.paletteGroupByType());
    // By type, the folder under each type -- read the same both ways.
    QCOMPARE(view.libraryPaletteRows(), QStringList({ "Colour", "  01-Song/", "    Blue", "Dimmer", "  01-Song/",
                                                      "    Full" }));
    // Folders first: one folder, any type in it.
    view.setPaletteGroupByType(false);
    QCOMPARE(view.libraryPaletteRows(), QStringList({ "01-Song/", "  Blue", "  Full" }));

    // + Palette, in the folder selected: made, selected, in the Look Editor,
    // Used by: nothing yet.
    QTreeWidgetItem *song = libraryItem(view.library(), "01-Song");
    QVERIFY(song != nullptr);
    view.library()->setCurrentItem(song, 0, QItemSelectionModel::ClearAndSelect);
    QCOMPARE(view.libraryPaletteFolder(), QString("01-Song"));
    QToolButton *plus = view.findChild<QToolButton *>("stNewPalette");
    QVERIFY(plus != nullptr && plus->menu() != nullptr);
    const quint32 amber = view.newPaletteFromLibrary(QLCPalette::Color);
    QVERIFY(amber != QLCPalette::invalidId());
    QCOMPARE(m_doc->palette(amber)->name(), QString("New Color"));
    QCOMPARE(m_doc->palette(amber)->path(), QString("Palettes/01-Song/"));
    QCOMPARE(view.editedPalette(), amber);
    QCOMPARE(view.library()->currentItem()->data(0, ShowTreeView::IdRole).toUInt(), amber);
    QCOMPARE(view.usedByText(), QString("Used by: nothing yet"));

    // F2: rename in place.
    QVERIFY(view.startLibraryRename());
    QVERIFY(view.isLibraryRenaming());
    QTreeWidgetItem *editing = view.library()->currentItem();
    view.library()->closePersistentEditor(editing, 0);
    editing->setText(0, "Amber");
    QTRY_COMPARE(m_doc->palette(amber)->name(), QString("Amber"));
    QTRY_VERIFY(view.libraryPaletteRows().contains("  Amber"));

    // New folder; drag (drop) Blue and Amber into it; rename it; delete it.
    view.library()->setCurrentItem(libraryItem(view.library(), "Palettes"), 0, QItemSelectionModel::ClearAndSelect);
    QVERIFY(view.newPaletteFolder("Hits"));
    QVERIFY(m_doc->paletteOps()->folders().contains("Hits"));
    QVERIFY(view.libraryPaletteRows().contains("Hits/"));
    QVERIFY(view.dropPalettesOnFolder({ blue, amber }, "Hits"));
    QCOMPARE(PaletteOps::folderOf(m_doc->palette(blue)), QString("Hits"));
    QCOMPARE(view.libraryPaletteRows(), QStringList({ "01-Song/", "  Full", "Hits/", "  Amber", "  Blue" }));
    view.library()->setCurrentItem(libraryItem(view.library(), "Hits"), 0, QItemSelectionModel::ClearAndSelect);
    QVERIFY(view.startLibraryRename());
    editing = view.library()->currentItem();
    view.library()->closePersistentEditor(editing, 0);
    editing->setText(0, "Stabs");
    QTRY_COMPARE(PaletteOps::folderOf(m_doc->palette(blue)), QString("Stabs"));
    QStringList asked;
    view.setConfirm([&asked](const QString &title, const QString &text, const QString &) {
        asked << title + ": " + text;
        return true;
    });
    QTRY_VERIFY(libraryItem(view.library(), "Stabs") != nullptr);
    view.library()->clearSelection();
    view.library()->setCurrentItem(libraryItem(view.library(), "Stabs"), 0, QItemSelectionModel::ClearAndSelect);
    QVERIFY(view.deleteLibrarySelection());
    QCOMPARE(asked.count(), 1);
    QVERIFY2(asked.first().contains("move up"), qPrintable(asked.first()));
    QCOMPARE(PaletteOps::folderOf(m_doc->palette(blue)), QString());

    // Used by on the Look Editor line: the cue, by number and layer.
    view.editPalette(blue);
    QCOMPARE(view.usedByText(), QString("Used by: 1 cue(s) — which"));
    // Undo (the shared history) puts the folder back.
    view.findChild<QToolButton *>("stUndo")->click();
    QCOMPARE(PaletteOps::folderOf(m_doc->palette(blue)), QString("Stabs"));
    // Back to by type (remembered).
    view.setPaletteGroupByType(true);
    QVERIFY(QSettings().value("showtree/libraryPalettesByType").toBool());
    QVERIFY(view.libraryPaletteRows().contains("Colour"));
    // One-off values never show in All (D21) and aren't managed here.
    const quint32 inl = st->createInlinePalette(QLCPalette::Dimmer, { 10 }, "4% · 1 Towers");
    for (const QString &row : view.libraryPaletteRows())
        QVERIFY(!row.contains("4% · 1 Towers"));
    QVERIFY(!m_doc->paletteOps()->isManaged(inl));
}

void ShowTreeView_Test::aPaletteDeletedFromTheLibraryComesBackWithUndo()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    Scene *old = new Scene(m_doc);
    old->setName("Old Busk");
    old->addFixtureGroup(towers->id());
    old->addPalette(blue);
    m_doc->addFunction(old);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L");
    const quint32 c1 = st->addCueNumbered(list, "1.0.0", "One");
    const quint32 l1 = st->addLayer(c1, Target { { towers->id() }, {}, {}, 0xFFFFFFFF });
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));
    ScopedVc vc(m_doc);
    VCButton *btn = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    VirtualConsole::instance()->placeWidget(btn, VirtualConsole::instance()->contents());
    btn->setCaption("Busk");
    btn->setFunction(old->id());

    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QStringList asked;
        bool answer = false;
        view.setConfirm([&](const QString &title, const QString &text, const QString &) {
            asked << title + ": " + text;
            return answer;
        });
        view.library()->clearSelection();
        QTreeWidgetItem *row = nullptr;
        for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibPalette
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == blue)
                row = *it;
        QVERIFY(row != nullptr);
        view.library()->setCurrentItem(row);
        row->setSelected(true);
        // Asked, naming the cue (not its generated scene), the scene and the
        // VC button firing that scene. Cancelled: nothing goes.
        QVERIFY(!view.deleteLibrarySelection());
        QCOMPARE(asked.count(), 1);
        QVERIFY2(asked.first().contains("Cue 1.0.0 One in L — Towers"), qPrintable(asked.first()));
        QVERIFY2(asked.first().contains("Scene “Old Busk” — look 1"), qPrintable(asked.first()));
        QVERIFY2(asked.first().contains("VC button “Busk”"), qPrintable(asked.first()));
        QVERIFY(!asked.first().contains(" · Towers"));                 // no generated scene name
        QVERIFY(m_doc->palette(blue) != nullptr);
        // It says the uses go with it, and Undo brings them back (open 26).
        QVERIFY2(asked.first().contains("lose it"), qPrintable(asked.first()));
        QVERIFY2(asked.first().contains("Undo brings it back, and every use with it"), qPrintable(asked.first()));
        QVERIFY(!asked.first().contains("(missing)"));
        // ⌫ in the Library, answered yes: gone, and so is the cue's Colour
        // -- unset, not (missing), not None.
        answer = true;
        QTest::keyClick(view.library(), Qt::Key_Backspace);
        QVERIFY(m_doc->palette(blue) == nullptr);
        QVERIFY(old->palettes().isEmpty());
        QVERIFY(st->cue(c1)->layer(l1)->looks.isEmpty());
        QVERIFY(view.selectNode(l1, c1));
        QVERIFY(!rowFor(view.attributeRows(), "Colour").contains("(missing)"));
        QVERIFY(!rowFor(view.attributeRows(), "Colour").contains("Blue"));
        QCOMPARE(st->sharedUndoText(), QString("Delete Blue"));      // one step
        // Undo: back, with its id, in the scene, and the cue plays it.
        view.findChild<QToolButton *>("stUndo")->click();
        QVERIFY(m_doc->palette(blue) != nullptr);
        QCOMPARE(old->palettes(), QList<quint32>({ blue }));
        QVERIFY(view.selectNode(l1, c1));
        QVERIFY(rowFor(view.attributeRows(), "Colour").contains("Blue"));
        QCOMPARE(st->cue(c1)->layer(l1)->looks.first().palettes, QList<quint32>({ blue }));
        // Redo deletes it again, and its use.
        view.findChild<QToolButton *>("stRedo")->click();
        QVERIFY(m_doc->palette(blue) == nullptr);
        QVERIFY(st->cue(c1)->layer(l1)->looks.isEmpty());
    }
}

/* One action, one undo step (D22) for the Library's palette operations,
   on the history the tab shares with the tree -- and with the Programming
   tab's palette operations (P-D14). */
void ShowTreeView_Test::paletteStepsAreOneUndoStepAndSharedWithProgramming()
{
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    st->addProduction("P");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });
    int walked = 0;
    auto oneStep = [&](const char *what, const std::function<bool()> &action) -> bool {
        const QString before = paletteState(m_doc);
        if (!action())
        {
            qWarning() << what << "did nothing";
            return false;
        }
        const QString after = paletteState(m_doc);
        if (after == before)
        {
            qWarning() << what << "changed nothing";
            return false;
        }
        if (!st->undoShared() || paletteState(m_doc) != before)
        {
            qWarning() << what << ": one undo didn't give back the state before it";
            return false;
        }
        if (!st->redoShared() || paletteState(m_doc) != after)
        {
            qWarning() << what << ": redo didn't give back the state after it";
            return false;
        }
        ++walked;
        return true;
    };
    quint32 made = QLCPalette::invalidId();
    QVERIFY(oneStep("+ Palette", [&] {
        made = view.newPaletteFromLibrary(QLCPalette::Dimmer);
        return made != QLCPalette::invalidId();
    }));
    QVERIFY(oneStep("New folder", [&] {
        view.library()->setCurrentItem(libraryItem(view.library(), "Palettes"));
        return view.newPaletteFolder("Levels");
    }));
    QVERIFY(oneStep("a drop on a folder", [&] { return view.dropPalettesOnFolder({ blue }, "Levels"); }));
    QVERIFY(oneStep("Duplicate", [&] {
        return m_doc->paletteOps()->duplicate(blue) != QLCPalette::invalidId();
    }));
    QVERIFY(oneStep("Delete", [&] {
        view.reload();
        view.library()->clearSelection();
        for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibPalette
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == blue)
            {
                view.library()->setCurrentItem(*it);
                (*it)->setSelected(true);
            }
        return view.deleteLibrarySelection();
    }));
    QVERIFY(oneStep("palette typed", [&] { return view.runCommand("palette colour \"Amber\" #ffb000"); }));
    QVERIFY(oneStep("palette folder typed", [&] { return view.runCommand("palette folder \"Spare\""); }));
    QCOMPARE(walked, 7);

    // The Programming tab's New palette is a step of the same history: the
    // Show Tree's Undo takes it back.
    {
        ProgrammingManager mgr(nullptr, m_doc);
        const int before = m_doc->palettes().count();
        mgr.createPalette(QLCPalette::Gobo);
        QCOMPARE(m_doc->palettes().count(), before + 1);
        view.findChild<QToolButton *>("stUndo")->click();
        QCOMPARE(m_doc->palettes().count(), before);
        QVERIFY(view.findChild<QToolButton *>("stRedo")->toolTip().startsWith("Redo New Gobo palette"));
    }
}

/* Open 22: Make VC page again updates the frame it made -- a button for
   a new look, the button of a look deleted taken away, a button the user
   moved or resized and a widget of their own left as they are; the frame
   deleted on the console, a new one. */
void ShowTreeView_Test::makeVcPageUpdatesItsFrame()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 a = st->addLook(prod, "Hit A", "Hits");
    const quint32 b = st->addLook(prod, "Hit B", "Hits");
    const quint32 section = st->looksSection(prod);
    ScopedVc vc(m_doc);
    VirtualConsole *console = VirtualConsole::instance();
    auto framesCalled = [console](const QString &caption) {
        QList<VCFrame *> out;
        for (VCFrame *f : console->contents()->findChildren<VCFrame *>())
            if (f->caption() == caption)
                out << f;
        return out;
    };
    auto buttonFor = [](VCFrame *f, quint32 fid) -> VCButton * {
        for (VCButton *btn : f->findChildren<VCButton *>())
            if (btn->function() == fid && !btn->property("stGoing").toBool())
                return btn;
        return nullptr;
    };

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QString msg;
    QVERIFY(view.makeVcPage(section, "Hits", &msg));
    QCOMPARE(framesCalled("Hits — Hits").count(), 1);
    VCFrame *frame = framesCalled("Hits — Hits").first();
    QCOMPARE(st->lookVcFrame(section, "Hits"), frame->id());

    // The user moves and resizes A's button and adds a widget of their own.
    VCButton *ba = buttonFor(frame, st->lookFunction(a));
    QVERIFY(ba != nullptr);
    ba->move(QPoint(100, 45));
    ba->resize(QSize(120, 50));
    const QRect userPlace = ba->geometry();
    VCButton *own = new VCButton(frame, m_doc);
    console->placeWidget(own, frame);
    own->setCaption("My Strobe");
    own->move(QPoint(5, 36));                   // where a new look's button would go first
    own->resize(QSize(80, 80));

    // A look added, one deleted; Make VC page again.
    const quint32 c = st->addLook(prod, "Hit C", "Hits");
    const quint32 bFid = st->lookFunction(b);
    QVERIFY(buttonFor(frame, bFid) != nullptr);
    QVERIFY(st->removeCue(b));
    QVERIFY(view.makeVcPage(section, "Hits", &msg));
    QVERIFY2(msg.contains("1 button(s) added, 1 taken away"), qPrintable(msg));
    QCOMPARE(framesCalled("Hits — Hits").count(), 1);       // the same frame
    QCOMPARE(framesCalled("Hits — Hits").first(), frame);
    QCOMPARE(ba->geometry(), userPlace);                     // left as the user put it
    QVERIFY(buttonFor(frame, st->lookFunction(c)) != nullptr);
    QVERIFY(!buttonFor(frame, st->lookFunction(c))->geometry().intersects(own->geometry()));
    QCoreApplication::processEvents(QEventLoop::AllEvents);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    int ownLeft = 0, gone = 0;
    for (VCButton *btn : frame->findChildren<VCButton *>())
    {
        ownLeft += btn->caption() == "My Strobe";
        gone += btn->caption() == "Hit B";
    }
    QCOMPARE(ownLeft, 1);
    QCOMPARE(gone, 0);
    // Nothing new: up to date.
    QVERIFY(view.makeVcPage(section, "Hits", &msg));
    QVERIFY2(msg.contains("up to date"), qPrintable(msg));

    // The frame deleted on the console: a new one.
    console->removeWidget(frame);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(view.makeVcPage(section, "Hits", &msg));
    QCOMPARE(framesCalled("Hits — Hits").count(), 1);
    QVERIFY(st->lookVcFrame(section, "Hits") != invalidId());
    QCOMPARE(framesCalled("Hits — Hits").first()->findChildren<VCButton *>().count(), 2);
}

/* The owner, 2026-12-23: "it's reporting 4 hits here? there's only one on
   this cue". A Hits row's page, its count and Make VC Page are the hits that
   live there; a page made before keeps the button of a cue's hit. */
void ShowTreeView_Test::aHitsRowIsItsOwnHitsOnly()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "Main");
    const quint32 cue = st->addCueNumbered(list, "1.1.2", "Drop");
    const quint32 ofProd = st->addHit(HitScope::Production, prod, "Testing");
    const quint32 ofCue = st->addHit(HitScope::Cue, cue);
    const quint32 ofCue2 = st->addHit(HitScope::Cue, cue, "Slam");
    const quint32 ofList = st->addHit(HitScope::List, list, "Under");
    const quint32 global = st->addHit(HitScope::Global, prod, "Anywhere");
    const quint32 section = st->looksSection(prod);
    ScopedVc vc(m_doc);
    auto captions = [](const QString &frame) {
        QStringList out;
        for (VCFrame *f : VirtualConsole::instance()->contents()->findChildren<VCFrame *>())
            if (f->caption() == frame)
                for (VCButton *b : f->findChildren<VCButton *>())
                    if (!b->property("stGoing").toBool())
                        out << b->caption();
        out.sort();
        return out;
    };

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *info = view.findChild<QLabel *>("stListInfo");
    QPushButton *page = view.findChild<QPushButton *>("stMakeVcPage");
    QVERIFY(info != nullptr && page != nullptr);
    auto pickHits = [&view](HitScope scope) {
        view.tree()->setCurrentItem(nullptr);
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::HitsNode
                && (*it)->data(0, ShowTreeView::ScopeRole).toInt() == int(scope))
            {
                view.tree()->setCurrentItem(*it);
                return true;
            }
        return false;
    };

    // Everywhere's row: its one.
    QVERIFY(pickHits(HitScope::Global));
    QVERIFY2(info->text().startsWith("1 hit") && info->text().contains("Anywhere"), qPrintable(info->text()));
    QVERIFY(!info->text().contains("Testing"));
    page->click();
    QCOMPARE(captions("Hits — everywhere"), QStringList({ "Anywhere" }));

    // The production's: its one, not the cue's, the list's or everywhere's.
    QVERIFY(view.selectNode(section));
    QVERIFY2(info->text().startsWith("1 hit") && info->text().contains("Testing"), qPrintable(info->text()));
    for (const char *other : { "Slam", "H1", "Under", "Anywhere" })
        QVERIFY2(!info->text().contains(other), qPrintable(info->text()));
    page->click();
    QCOMPARE(captions("Hits — P"), QStringList({ "Testing" }));

    // A cue's hit: that cue's two.
    QString msg;
    QVERIFY(view.makeVcPage(section, QString(), &msg, view.hitPlaceFor(ofCue)));
    QCOMPARE(captions("Hits — 1.1.2 Drop"), QStringList({ "1.1.2.H1", "1.1.2.H2 Slam" }));
    // Again: up to date, in the same frame.
    QVERIFY(view.makeVcPage(section, QString(), &msg, view.hitPlaceFor(ofCue2)));
    QVERIFY2(msg.contains("up to date"), qPrintable(msg));
    QVERIFY(view.makeVcPage(section, QString(), &msg, view.hitPlaceFor(ofList)));
    QCOMPARE(captions("Hits — Main"), QStringList({ "Under" }));

    // A hit on the production's page moved under the cue: its button stays there.
    QVERIFY(st->setHitScope({ ofProd }, HitScope::Cue, cue));
    const quint32 more = st->addHit(HitScope::Production, prod, "More");
    QVERIFY(more != invalidId());
    QVERIFY(view.makeVcPage(section, QString(), &msg));
    QCOMPARE(captions("Hits — P"), QStringList({ "More", "Testing" }));
    Q_UNUSED(global)
}

/****************************************************************************
 * R3: the Looks section (docs/design/PROGRAMMING_ROLE_DESIGN.md §4.1, P-D5..P-D7)
 ****************************************************************************/

/* Scoped hits (Q154): + Hit makes a hit where it is to fire -- for the
   selected cue, list or production, or (on empty space) for everywhere;
   a cue's and a list's hits are rows straight under it; a hit dragged to another
   place lives there (⌥ copies); its page says when it fires. */
static QTreeWidgetItem *rowOf(QTreeWidget *tree, quint32 id)
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::IdRole).toUInt() == id
            && (*it)->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::HitsNode
            && (*it)->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::LayerNode
            && (*it)->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::TrackedLayerNode)
            return *it;
    return nullptr;
}

/* His Hit 4's page (2026-12-23): When, Sub GO and Cue looks were cut off top
   and bottom. And a hit has a Hold, on its page alone: a cue has none there. */
void ShowTreeView_Test::theHitPageHasAHoldAndShowsItsLinesWhole()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Coup De Gras"), "Production Show");
    const quint32 cue = st->addCue(list, -1, "Solo Start");
    const quint32 hit = st->addHit(HitScope::Cue, cue, "Hit 4");
    // As a Mac lays a form out: its fields stay at the size they ask for.
    class MacForms final : public QProxyStyle
    {
    public:
        int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                      QStyleHintReturn *data) const override
        {
            return hint == SH_FormLayoutFieldGrowthPolicy ? int(QFormLayout::FieldsStayAtSizeHint)
                                                          : QProxyStyle::styleHint(hint, option, widget, data);
        }
    };
    const QString style = QApplication::style()->name();
    QApplication::setStyle(new MacForms);
    auto styleBack = qScopeGuard([style]() { QApplication::setStyle(style); });
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QVERIFY(view.selectNode(cue));
    QDoubleSpinBox *hold = view.findChild<QDoubleSpinBox *>("stCueHold");
    QVERIFY(hold != nullptr && !hold->isVisibleTo(&view));
    QVERIFY(view.selectNode(hit));
    QVERIFY(clickCueTabOf(&view, hold));
    QVERIFY(hold->isVisibleTo(&view));
    QCOMPARE(hold->value(), 0.0);
    QCOMPARE(hold->text(), QString("0.00 s"));
    // Not set is no change: leaving the box makes no undo step.
    const int steps = st->undoSteps().size();
    emit hold->editingFinished();
    QCOMPARE(st->undoSteps().size(), steps);
    hold->setValue(1.5);
    emit hold->editingFinished();
    QCOMPARE(st->cue(hit)->hold, 1500u);
    // The cue still waits for GO.
    QVERIFY(view.selectNode(cue));
    QCOMPARE(st->cue(cue)->hold, Function::infiniteSpeed());
    QCOMPARE(hold->value(), -1.0);
    QVERIFY(view.selectNode(hit));
    QCOMPARE(hold->value(), 1.5);

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    for (int width : { 1000, 1200, 1500, 1900, 1100 })
    {
        view.resize(width, 800);
        QTest::qWait(60);
        for (const char *name : { "stHitWhen", "stCueSubGo", "stCueLooks", "stLookFiredBy", "stCueReuse" })
        {
            const QLabel *l = view.findChild<QLabel *>(name);
            QVERIFY2(l != nullptr, name);
            if (!l->isVisibleTo(&view))
                continue;
            const QString size = QString("%1 at %2: %3 px for %4").arg(name).arg(width).arg(l->height())
                                     .arg(l->heightForWidth(l->width()));
            QVERIFY2(l->height() >= l->heightForWidth(l->width()), qPrintable(size));
            // And its row does not cut it.
            QVERIFY2(l->parentWidget()->rect().contains(l->geometry()), qPrintable(size));
        }
        if (!shots.isEmpty())
            view.grab().save(QString("%1/hitpage-%2.png").arg(shots).arg(width));
    }
}

void ShowTreeView_Test::hitsLiveUnderTheirPlace()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("DanceHysteria");
    const quint32 list = st->addCueList(prod, "Full Show");
    const quint32 one = st->addCue(list, -1, "One");
    const quint32 two = st->addCue(list, 0, "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // + Hit for this cue: straight under the cue, by its number.
    QVERIFY(view.selectNode(one));
    const quint32 strobe = view.newHit();
    QVERIFY(strobe != invalidId());
    quint32 at = invalidId();
    QCOMPARE(st->hitScope(strobe, &at), HitScope::Cue);
    QCOMPARE(at, one);
    QTreeWidgetItem *row = rowOf(view.tree(), strobe);
    QVERIFY(row != nullptr);
    QCOMPARE(row->parent(), rowOf(view.tree(), one));
    QCOMPARE(row->text(0), st->cueNumber(*st->cueList(list), 0) + ".H1");
    // Its page says when.
    QVERIFY(view.selectNode(strobe));
    QLabel *when = view.findChild<QLabel *>("stHitWhen");
    QVERIFY(clickCueTabOf(&view, when));
    QVERIFY(when->isVisibleTo(&view));
    QVERIFY2(when->text().startsWith("While it is live"), qPrintable(when->text()));
    QVERIFY(when->text().contains("not armed now"));
    // + Hit on the bar, with that hit selected: another for the same cue, the next number.
    QVERIFY(view.selectNode(strobe));
    QToolButton *plus = view.findChild<QToolButton *>("stNewCue");
    QCOMPARE(plus->text(), QString("+ Hit"));
    plus->click();
    const quint32 second = view.currentCueId();
    QVERIFY(second != strobe);
    QCOMPARE(st->hitScope(second, &at), HitScope::Cue);
    QCOMPARE(at, one);
    QCOMPARE(rowOf(view.tree(), second)->text(0), st->cueNumber(*st->cueList(list), 0) + ".H2");
    // After the cue's sub-cues, never among them.
    const quint32 sub = st->addSubCue(one, "Sub");
    QVERIFY(sub != invalidId());
    {
        QTreeWidgetItem *cueRow = rowOf(view.tree(), one);
        QVERIFY(cueRow->indexOfChild(rowOf(view.tree(), sub)) < cueRow->indexOfChild(rowOf(view.tree(), strobe)));
        for (int i = 0; i < cueRow->childCount(); ++i)
            QVERIFY(cueRow->child(i)->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::HitsNode);
    }
    QVERIFY(st->undo());

    // For the list, for the production, for everywhere.
    QVERIFY(view.selectNode(list));
    const quint32 red = view.newHit();
    QCOMPARE(st->hitScope(red, &at), HitScope::List);
    QCOMPARE(rowOf(view.tree(), red)->parent(), rowOf(view.tree(), list));
    QVERIFY(view.selectNode(prod));
    const quint32 wash = view.newHit();
    QCOMPARE(st->hitScope(wash), HitScope::Production);
    QCOMPARE(rowOf(view.tree(), wash)->parent(), rowOf(view.tree(), st->looksSection(prod)));
    view.tree()->setCurrentItem(nullptr);
    const quint32 black = view.newHit(true);
    QCOMPARE(st->hitScope(black), HitScope::Global);
    QTreeWidgetItem *top = view.tree()->topLevelItem(view.tree()->topLevelItemCount() - 1);
    QCOMPARE(top->data(0, ShowTreeView::KindRole).toInt(), int(ShowTreeView::HitsNode));
    QCOMPARE(rowOf(view.tree(), black)->parent(), top);

    // Dragged onto cue Two: it lives there now; one undo step.
    QString hint;
    QVERIFY(view.dropHitsAt({ wash }, rowOf(view.tree(), two), false, false, &hint));
    QVERIFY2(hint.contains("while cue"), qPrintable(hint));
    QVERIFY(view.dropHitsAt({ wash }, rowOf(view.tree(), two), false, true, &hint));
    QCOMPARE(st->hitScope(wash, &at), HitScope::Cue);
    QCOMPARE(at, two);
    QCOMPARE(rowOf(view.tree(), wash)->parent(), rowOf(view.tree(), two));
    QVERIFY(st->undo());
    QCOMPARE(st->hitScope(wash), HitScope::Production);
    // ⌥: a copy for the list; the hit stays.
    QVERIFY(view.dropHitsAt({ wash }, rowOf(view.tree(), list), true, true, &hint));
    QCOMPARE(st->hitScope(wash), HitScope::Production);
    QCOMPARE(st->hitsAt(HitScope::List, list).count(), 2);
    // Onto a hit of another place: that place. Onto its own: a reorder.
    QVERIFY(view.dropHitsAt({ black }, rowOf(view.tree(), strobe), false, true, &hint));
    QCOMPARE(st->hitScope(black, &at), HitScope::Cue);
    QCOMPARE(at, one);
    QVERIFY(!view.dropHitsAt({ second }, rowOf(view.tree(), strobe), false, false, &hint));
    // Cues are not hits: not this drop.
    QVERIFY(!view.dropHitsAt({ two }, rowOf(view.tree(), list), false, false, &hint));
    // A hit row drags as a hit, its layer row as a layer (lyr): each keeps
    // its own drop.
    {
        const quint32 hl = st->addLayer(strobe, groupTarget(group("Towers", 0, 2)->id()));
        Q_UNUSED(hl);
        QTreeWidgetItem *hitRow = rowOf(view.tree(), strobe);
        QTreeWidgetItem *layerRow = nullptr;
        for (int i = 0; i < hitRow->childCount(); ++i)
            if (hitRow->child(i)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode)
                layerRow = hitRow->child(i);
        QVERIFY(layerRow != nullptr);
        // The tree model asks the tree's mimeData() for the rows dragged.
        auto mimeOf = [&](QTreeWidgetItem *row) {
            view.tree()->setCurrentItem(row, 0, QItemSelectionModel::ClearAndSelect);
            QModelIndexList at;
            for (const QModelIndex &i : view.tree()->selectionModel()->selectedIndexes())
                if (i.column() == 0)
                    at << i;
            return view.tree()->model()->mimeData(at);
        };
        QScopedPointer<QMimeData> hm(mimeOf(hitRow));
        QVERIFY(hm->hasFormat(ShowTreeView::cueMimeType()));
        layerRow = nullptr;
        for (int i = 0; i < rowOf(view.tree(), strobe)->childCount(); ++i)
            if (rowOf(view.tree(), strobe)->child(i)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode)
                layerRow = rowOf(view.tree(), strobe)->child(i);
        QScopedPointer<QMimeData> lm(mimeOf(layerRow));
        QVERIFY(lm->hasFormat(ShowTreeView::layerMimeType()));
        QVERIFY(!lm->hasFormat(ShowTreeView::cueMimeType()));
    }

    // The cue deleted: its hits move up to the production's Hits.
    QVERIFY(st->removeCue(one));
    QCOMPARE(st->hitScope(strobe), HitScope::Production);
    QCOMPARE(rowOf(view.tree(), strobe)->parent(), rowOf(view.tree(), st->looksSection(prod)));
}

/* Songs off (ShowTree::songPlaces()): a song hit a file has stands for its
   cue list here. + Hit beside it makes a hit of that list; a hit dragged
   onto it moves to that list, and the hint says so; a copy of it is a hit
   of the list, said once; a move that can't be made always says why. */
void ShowTreeView_Test::aSongHitStandsForItsList()
{
    if (ShowTree::songPlaces())
        QSKIP("song places are on in this build");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("DanceHysteria");
    const quint32 list = st->addCueList(prod, "Full Show");
    st->addCue(list, -1, "One");
    const quint32 song = st->addHit(HitScope::List, list, "Song stab");
    QVERIFY(song != invalidId());
    // As a later build's file has it: in song 1.
    Cue c = *st->cue(song);
    c.scope = HitScope::Section;
    c.scopeKey = "1";
    QVERIFY(st->setCue(c));
    const quint32 wash = st->addHit(HitScope::Production, prod, "Wash");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *hintLine = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hintLine != nullptr);

    // + Hit with the song hit selected: a hit of its list (not nothing).
    QVERIFY(view.selectNode(song));
    const quint32 made = view.newHit();
    QVERIFY(made != invalidId());
    quint32 at = invalidId();
    QCOMPARE(st->hitScope(made, &at), HitScope::List);
    QCOMPARE(at, list);

    // Dragged onto it: its list, said as the list.
    QString hint;
    QVERIFY(view.dropHitsAt({ wash }, rowOf(view.tree(), song), false, false, &hint));
    QVERIFY2(hint.contains("while cue list Full Show runs") && !hint.contains("song"), qPrintable(hint));
    QVERIFY(view.dropHitsAt({ wash }, rowOf(view.tree(), song), false, true, &hint));
    QCOMPARE(st->hitScope(wash, &at), HitScope::List);
    QCOMPARE(at, list);
    QCOMPARE(st->hitScope(song), HitScope::Section);       // it stays as it came

    // A move to a song: refused, with a reason.
    QString why;
    QVERIFY(!st->setHitScope({ wash }, HitScope::Section, list, &why, "1"));
    QVERIFY2(!why.isEmpty() && why.contains("later build"), qPrintable(why));

    // Duplicated (⌘D): a hit of its list, said once on the hint line.
    QVERIFY(view.selectNode(song));
    const int before = st->hitsAt(HitScope::List, list).count();
    QVERIFY(view.duplicateSelection());
    QCOMPARE(st->hitsAt(HitScope::List, list).count(), before + 1);
    QVERIFY2(hintLine->text().contains("later build") && hintLine->text().contains("cue list"),
             qPrintable(hintLine->text()));
    // A list hit duplicated next: the hint is its own, not the song note left over.
    QVERIFY(view.selectNode(made));
    QVERIFY(view.duplicateSelection());
    QVERIFY2(!hintLine->text().contains("later build") && hintLine->text().contains("Duplicated 1 hit"),
             qPrintable(hintLine->text()));
}

void ShowTreeView_Test::looksSectionInTheTree()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("DanceHysteria");
    const quint32 list = st->addCueList(prod, "Full Show");
    st->addCue(list, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // + Look on the production: the section and the look, one step.
    QVERIFY(view.selectNode(prod));
    const quint32 hit = view.newLook();
    QVERIFY(hit != invalidId());
    QVERIFY(st->isLook(hit));
    QCOMPARE(view.currentId(), hit);
    QCOMPARE(view.findChild<QToolButton *>("stNewCue")->text(), QString("+ Hit"));
    // Named on its page; groups dropped on it make a layer, as on a cue.
    QLineEdit *name = view.findChild<QLineEdit *>("stCueName");
    name->setText("Hit 1");
    emit name->editingFinished();
    QCOMPARE(st->cue(hit)->name, QString("Hit 1"));
    QVERIFY(view.dropTargets(hit, { towers->id() }, {}));
    const quint32 layer = st->cue(hit)->layers.first().id;
    QVERIFY(view.dropPalettes(hit, layer, { full }));
    QVERIFY(treeText(view.tree()).contains("  Hits [busking]"));
    QVERIFY(treeText(view.tree()).contains("    Hit 1"));
    // A look's page: no number, mode, includes or timing; who fires it.
    QVERIFY(view.selectNode(hit));
    QVERIFY(!view.findChild<QLineEdit *>("stCueNumber")->isVisibleTo(&view));
    QVERIFY(!view.findChild<QComboBox *>("stCueMode")->isVisibleTo(&view));
    QLabel *fired = view.findChild<QLabel *>("stLookFiredBy");
    QVERIFY(fired->isVisibleTo(&view));
    QVERIFY(fired->text().contains("no VC button yet"));
    // Its fade in / out (Q180), not a hold: typed, then the page moves on.
    QDoubleSpinBox *hitIn = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QDoubleSpinBox *hitOut = view.findChild<QDoubleSpinBox *>("stCueFadeOut");
    QVERIFY(clickCueTabOf(&view, hitIn));
    QVERIFY(hitIn->isVisibleTo(&view));
    QVERIFY(clickCueTabOf(&view, hitOut));
    QVERIFY(hitOut->isVisibleTo(&view));
    QVERIFY(view.findChild<QDoubleSpinBox *>("stCueHold")->isVisibleTo(&view));
    hitIn->setValue(1.5);
    hitOut->setValue(3);
    QVERIFY(view.selectNode(st->cueList(list)->cues.first().id));
    QCOMPARE(st->cue(hit)->fadeIn, 1500u);
    QCOMPARE(st->cue(hit)->fadeOut, 3000u);
    QCOMPARE(qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection))->hitFadeIn(), 1500u);
    QVERIFY(view.selectNode(hit));
    QCOMPARE(hitIn->value(), 1.5);
    QVERIFY(fired->text().contains("Make VC Page"));
    // 0.4: Override on its page, "override" on its row; one undo step.
    QCheckBox *over = view.findChild<QCheckBox *>("stHitOverride");
    QVERIFY(over != nullptr);
    QVERIFY(clickCueTabOf(&view, over));
    QVERIFY(over->isVisibleTo(&view));
    QVERIFY(!over->isChecked());
    over->setChecked(true);
    QVERIFY(st->isOverrideHit(hit));
    QVERIFY(qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection))->hitOverride());
    QVERIFY(rowOf(view.tree(), hit)->text(ShowTreeView::FlagsCol).contains("override"));
    QVERIFY(st->undo());
    QVERIFY(!st->isOverrideHit(hit));
    QVERIFY(!rowOf(view.tree(), hit)->text(ShowTreeView::FlagsCol).contains("override"));
    QVERIFY(view.selectNode(hit));
    QVERIFY(!over->isChecked());
    QVERIFY(st->redo());
    QVERIFY(view.selectNode(hit));
    QVERIFY(over->isChecked());
    QVERIFY(st->setHitsOverride({ hit }, false));
    // Its layer page has no Release (a look never passes anything on).
    QVERIFY(view.selectNode(layer, hit));
    QVERIFY(!view.findChild<QCheckBox *>("stLayerRelease")->isVisibleTo(&view));
    // Selected in Design, it is not on until it is fired; Solo shows it.
    QCOMPARE(st->previewedCue(), hit);
    QCOMPARE(int(settleDmx(m_doc)[0]), 0);
    st->setPreviewSolo(hit, invalidId());
    QCOMPARE(int(settleDmx(m_doc)[0]), 255);
    st->setPreviewSolo(invalidId(), invalidId());
    // A cue's page still has them all.
    QVERIFY(view.selectNode(st->cueList(list)->cues.first().id));
    QVERIFY(view.findChild<QLineEdit *>("stCueNumber")->isVisibleTo(&view));
    QVERIFY(!fired->isVisibleTo(&view));
    QVERIFY(!view.findChild<QCheckBox *>("stHitOverride")->isVisibleTo(&view));

    // Folders: new one on the section, a look dragged (dropped) onto it,
    // renamed in place, deleted (its hits move up).
    const quint32 section = st->looksSection(prod);
    QVERIFY(view.selectNode(section));
    QVERIFY(st->addLookFolder(section, "Hits"));
    QTreeWidgetItem *folderRow = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LookFolderNode)
            folderRow = *it;
    QVERIFY(folderRow != nullptr);
    QCOMPARE(view.lookFolderDropHint({ hit }, section, "Hits"), QString("Hit 1 → Hits"));
    QCOMPARE(view.lookFolderDropHint({ st->cueList(list)->cues.first().id }, section, "Hits"), QString());
    QVERIFY(view.dropLooksOnFolder({ hit }, section, "Hits"));
    QVERIFY(treeText(view.tree()).contains("      Hit 1"));            // under Looks › Hits
    view.tree()->setCurrentItem(nullptr);
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LookFolderNode)
            view.tree()->setCurrentItem(*it);
    QCOMPARE(view.currentLookFolder(), QString("Hits"));
    QVERIFY(view.findChild<QPushButton *>("stMakeVcPage")->isVisibleTo(&view));
    QVERIFY(!view.findChild<QComboBox *>("stListMode")->isVisibleTo(&view));
    // + Look in the folder.
    const quint32 hit2 = view.newLook();
    QCOMPARE(st->cue(hit2)->folder, QString("Hits"));
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LookFolderNode)
            view.tree()->setCurrentItem(*it);
    QVERIFY(view.startRename());
    QTreeWidgetItem *editing = view.tree()->currentItem();
    view.tree()->closePersistentEditor(editing, 0);
    editing->setText(0, "Stabs");
    QTRY_COMPARE(st->cue(hit)->folder, QString("Stabs"));
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LookFolderNode)
            view.tree()->setCurrentItem(*it);
    view.slotDelete();
    QCOMPARE(st->cue(hit)->folder, QString());
    QCOMPARE(st->cue(hit2)->folder, QString());
    QVERIFY(st->lookFolders(section).isEmpty());
    // The section can't be renamed; its looks can.
    QVERIFY(view.selectNode(section));
    QVERIFY(!view.startRename());
    // Copy to look: a cue's stage frozen as a look.
    const quint32 one = st->cueList(list)->cues.first().id;
    QVERIFY(view.dropTargets(one, { towers->id() }, {}));
    QVERIFY(view.dropPalettes(one, st->cue(one)->layers.first().id, { full }));
    const quint32 copied = st->copyCueToLook(st->cueList(list)->cues.first().id);
    QVERIFY(st->isLook(copied));
    QCOMPARE(st->cue(copied)->name, QString("One"));
    QCOMPARE(st->cue(copied)->layers.count(), 1);
}

void ShowTreeView_Test::makeVcPageAndAdoptAsLook()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 red = colour(Qt::red, "Red");
    const quint32 full = dimmer(255, "Full");
    Scene *old = new Scene(m_doc);
    old->setName("Old Busk");
    old->addFixtureGroup(towers->id());
    old->addPalette(full);
    m_doc->addFunction(old);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 a = st->addLook(prod, "Red Hit", "Hits");
    QVERIFY(st->setLayerLook(a, st->addLayer(a, Target { { towers->id() }, {}, {}, 0xFFFFFFFF }),
                             st->lookForPalette(red)));
    const quint32 b = st->addLook(prod, "Blackout", "Hits");
    const quint32 c = st->addLook(prod, "Wash");
    const quint32 section = st->looksSection(prod);
    ScopedVc vc(m_doc);
    VCButton *busk = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    VirtualConsole::instance()->placeWidget(busk, VirtualConsole::instance()->contents());
    busk->setCaption("Busk");
    busk->setFunction(old->id());

    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        bool repoint = true;
        view.setConfirm([&](const QString &, const QString &, const QString &) { return repoint; });

        // Make VC page for the Hits folder: a frame, a Toggle button each.
        QString msg;
        QVERIFY(view.makeVcPage(section, "Hits", &msg));
        QVERIFY2(msg.contains("2 button"), qPrintable(msg));
        VCFrame *frame = nullptr;
        for (VCFrame *f : VirtualConsole::instance()->contents()->findChildren<VCFrame *>())
            if (f->caption() == "Hits — Hits")
                frame = f;
        QVERIFY(frame != nullptr);
        const QList<VCButton *> buttons = frame->findChildren<VCButton *>();
        QCOMPARE(buttons.count(), 2);
        QMap<QString, VCButton *> byCaption;
        for (VCButton *btn : buttons)
            byCaption.insert(btn->caption(), btn);
        QCOMPARE(byCaption.keys(), QStringList({ "Blackout", "Red Hit" }));
        QCOMPARE(byCaption.value("Red Hit")->function(), st->lookFunction(a));
        QCOMPARE(byCaption.value("Blackout")->function(), st->lookFunction(b));
        QCOMPARE(byCaption.value("Red Hit")->action(), VCButton::Toggle);
        QCOMPARE(byCaption.value("Red Hit")->backgroundColor(), QColor(Qt::red));
        // The look says who fires it; the tree shows it.
        QCOMPARE(view.lookFiredBy(a), QStringList({ "VC button “Red Hit”" }));
        QVERIFY(treeText(view.tree()).join("\n").contains("Red Hit [F VC ×1]"));
        // Pressed: it plays (red on the RGB-less dimmers is nothing, so a
        // look playing Full shows it).
        QVERIFY(st->setLayerLook(a, st->cue(a)->layers.first().id, st->lookForPalette(full)));
        QCOMPARE(byCaption.value("Red Hit")->function(), st->lookFunction(a));   // the same Collection
        // All looks: the section.
        QVERIFY(view.makeVcPage(section, QString(), &msg));
        QVERIFY2(msg.contains("3 button"), qPrintable(msg));
        Q_UNUSED(c)

        // Adopt as look: the scene's groups and palettes a layer; the VC
        // button firing it re-pointed (asked).
        QVERIFY(view.selectNode(section));
        const quint32 adopted = view.adoptAsLook(old->id());
        QVERIFY(adopted != invalidId());
        QCOMPARE(st->cue(adopted)->name, QString("Old Busk"));
        QCOMPARE(st->cue(adopted)->layers.first().looks.first().palettes, QList<quint32>({ full }));
        QCOMPARE(busk->function(), st->lookFunction(adopted));
        QVERIFY(m_doc->function(old->id()) != nullptr);
        // Not re-pointed when declined.
        busk->setFunction(old->id());
        repoint = false;
        const quint32 again = view.adoptAsLook(old->id());
        QVERIFY(again != invalidId());
        QCOMPARE(busk->function(), old->id());
        // The function picker sees the look by its name (visible, in its folder).
        Function *coll = m_doc->function(st->lookFunction(a));
        QVERIFY(coll->isVisible());
        QCOMPARE(coll->name(), QString("Red Hit"));
    }
}

void ShowTreeView_Test::looksAreOneUndoStepAndTyped()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    dimmer(255, "Full");
    Scene *old = new Scene(m_doc);
    old->setName("Old Busk");
    old->addFixtureGroup(towers->id());
    m_doc->addFunction(old);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });
    int walked = 0;
    auto oneStep = [&](const char *what, const std::function<bool()> &action) -> bool {
        const QString before = paletteState(m_doc);
        if (!action())
        {
            qWarning() << what << "did nothing";
            return false;
        }
        const QString after = paletteState(m_doc);
        if (after == before)
        {
            qWarning() << what << "changed nothing";
            return false;
        }
        if (!st->undoShared() || paletteState(m_doc) != before)
        {
            qWarning() << what << ": one undo didn't give back the state before it";
            return false;
        }
        if (!st->redoShared() || paletteState(m_doc) != after)
        {
            qWarning() << what << ": redo didn't give back the state after it";
            return false;
        }
        ++walked;
        return true;
    };
    QVERIFY(view.selectNode(prod));
    QVERIFY(oneStep("+ Look (and the section)", [&] { return view.newLook() != invalidId(); }));
    const quint32 section = st->looksSection(prod);
    const quint32 first = st->cueList(section)->cues.first().id;
    QVERIFY(oneStep("a group dropped on a look", [&] { return view.dropTargets(first, { towers->id() }, {}); }));
    QVERIFY(oneStep("New folder", [&] { return st->addLookFolder(section, "Hits"); }));
    QVERIFY(oneStep("a look onto a folder", [&] { return view.dropLooksOnFolder({ first }, section, "Hits"); }));
    QVERIFY(oneStep("Adopt as look", [&] { return view.adoptAsLook(old->id()) != invalidId(); }));
    QVERIFY(view.selectNode(prod));
    QVERIFY(oneStep("look typed", [&] { return view.runCommand("look \"Hit 2\" in \"Hits\""); }));
    // (undo + redo of the step before left the selection elsewhere)
    for (const Cue &c : st->cueList(section)->cues)
        if (c.name == "Hit 2")
            QVERIFY(view.selectNode(c.id));
    QVERIFY(oneStep("its layer typed", [&] { return view.runCommand("Towers dimmer Full"); }));
    QVERIFY(oneStep("adopt typed", [&] { return view.runCommand("adopt \"Old Busk\""); }));
    QCOMPARE(walked, 8);
    // vcpage with no Virtual Console: said, nothing made.
    QVERIFY(!view.runCommand("vcpage"));
    QVERIFY(view.commandMessage().contains("No Virtual Console"));
}

/* P5: the header's switcher sets the current production (what GO plays),
   the tree marks it and its main list, the production page sets its main
   list and timecode source (each one undo step), the context menu offers
   Make current / Make main list. */
void ShowTreeView_Test::theProductionSwitcherAndPage()
{
    FixtureGroup *a = group("A", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 pa = st->addProduction("Dance");
    const quint32 la = st->addCueList(pa, "Full Show");
    const quint32 ca = st->addCue(la, -1, "One");
    Target t;
    t.groups << a->id();
    st->setLayerLook(ca, st->addLayer(ca, t), st->lookForPalette(full));
    const quint32 pb = st->addProduction("Corporate");
    const quint32 lb = st->addCueList(pb, "Keynote");
    st->addCue(lb, -1, "Walk-in");
    const quint32 lb2 = st->addCueList(pb, "Awards");
    st->addCue(lb2, -1, "Fanfare");
    // The first was made current as it was made: start from none.
    QCOMPARE(st->currentProduction(), pa);
    QVERIFY(st->setCurrentProduction(invalidId()));

    ShowTreeView view(nullptr, m_doc);
    QComboBox *sw = view.findChild<QComboBox *>("stProduction");
    QVERIFY(sw != nullptr);
    QCOMPARE(sw, view.productionSwitcher());
    QCOMPARE(sw->count(), 3);                       // none + two
    QCOMPARE(sw->currentIndex(), 0);

    // Choose Corporate: current, GO plays its first list.
    const int at = sw->findData(pb);
    sw->setCurrentIndex(at);
    emit sw->activated(at);
    QCOMPARE(st->currentProduction(), pb);
    QCOMPARE(m_doc->showControl()->mainCueList(), st->cueList(lb)->chaser);
    QTreeWidget *tree = view.tree();
    QTreeWidgetItem *prow = nullptr, *mainRow = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::ProductionNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == pb)
            prow = *it;
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::ListNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == lb)
            mainRow = *it;
    }
    QVERIFY(prow != nullptr && mainRow != nullptr);
    QVERIFY(prow->text(1).contains("current"));
    QVERIFY(mainRow->text(1).contains("main"));

    // The production page.
    QVERIFY(view.selectNode(pb));
    QCOMPARE(view.findChild<QStackedWidget *>("stInspector")->currentWidget(),
             view.findChild<QPushButton *>("stProdCurrent")->parentWidget());
    QVERIFY(view.findChild<QPushButton *>("stProdCurrent")->text().contains("Current"));
    QComboBox *mainList = view.findChild<QComboBox *>("stProdMainList");
    QCOMPARE(mainList->count(), 2);
    const int awards = mainList->findData(lb2);
    mainList->setCurrentIndex(awards);
    emit mainList->activated(awards);
    QCOMPARE(st->mainList(pb), lb2);
    QCOMPARE(m_doc->showControl()->mainCueList(), st->cueList(lb2)->chaser);
    QCOMPARE(st->undoText(), QString("Main list"));

    QComboBox *tc = view.findChild<QComboBox *>("stProdTimecode");
    QCOMPARE(tc->itemData(0).toInt(), -2);          // the show's setting first
    const int any = tc->findData(-1);
    tc->setCurrentIndex(any);
    emit tc->activated(any);
    QCOMPARE(st->production(pb)->timecode, -1);
    QCOMPARE(m_doc->timecodeSource()->effectiveUniverse(), -1);
    QVERIFY(st->undo());
    QCOMPARE(st->production(pb)->timecode, -2);

    // Make current from the page; the switcher follows.
    QVERIFY(view.selectNode(pa));
    view.findChild<QPushButton *>("stProdCurrent")->click();
    QCOMPARE(st->currentProduction(), pa);
    QCOMPARE(sw->currentData().toUInt(), pa);

    // The context menu of a list of the other production offers Play on GO.
    {
        QStringList names;
        ModalCloser closer([&](QWidget *w) {
            if (QMenu *m = qobject_cast<QMenu *>(w))
                for (QAction *act : m->actions())
                    if (act->objectName() == QLatin1String("stPlayOnGo"))
                    {
                        names << act->objectName();
                        m->close();
                        act->trigger();
                        return true;
                    }
            return false;
        });
        QVERIFY(view.selectNode(lb));
        QTreeWidgetItem *row = tree->currentItem();
        QMetaObject::invokeMethod(&view, "slotTreeContextMenu",
                                  Q_ARG(QPoint, tree->visualItemRect(row).center()));
        QCOMPARE(names, QStringList({ "stPlayOnGo" }));
    }
    QCOMPARE(st->currentProduction(), pb);
    QCOMPARE(st->mainList(pb), lb);
    QCOMPARE(sw->currentData().toUInt(), pb);

    // Typed.
    QVERIFY(view.runCommand("production none"));
    QCOMPARE(st->currentProduction(), invalidId());
    QCOMPARE(sw->currentIndex(), 0);
}

/* P6 (§3C): a cue's sub-cues sit under it in the tree (↳ 2.S1 · with GO,
   Sub GO, auto 0.5s), each a cue page of its own with Advance instead of a
   mode; + Sub-cue (header, context menu, the cue page's link) is one undo
   step each; what tracks from a sub-cue says "from sub-cue 2.S1"; Design
   previews the selected sub-cue's full state. */
/* A hit has its own icon -- a bolt -- on its row and on the Hits rows over
   it: not a layer's (what it lights), not a cue's or a sub-cue's. */
void ShowTreeView_Test::eachRowKindHasItsOwnIcon()
{
    FixtureGroup *a = group("A", 0, 1);
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 sub = st->addSubCue(c1, "Flash");
    const quint32 hit = st->addLook(prod, "Strike", "Hits");
    Target ta;
    ta.groups << a->id();
    st->setTargetLook(c1, ta, st->lookForPalette(half));
    QVERIFY(sub != invalidId() && hit != invalidId());

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto image = [](const QTreeWidgetItem *item) {
        return item == nullptr ? QImage() : item->icon(0).pixmap(16, 16).toImage();
    };
    const QImage bolt = ItemIcons::hitIcon().pixmap(16, 16).toImage();
    QVERIFY(!bolt.isNull());
    QTreeWidgetItem *hitRow = rowOf(view.tree(), ShowTreeView::CueNode, hit);
    QTreeWidgetItem *cueRow = rowOf(view.tree(), ShowTreeView::CueNode, c1);
    QTreeWidgetItem *subRow = rowOf(view.tree(), ShowTreeView::CueNode, sub);
    QTreeWidgetItem *layerRow = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode)
            layerRow = *it;
    QVERIFY(hitRow != nullptr && cueRow != nullptr && subRow != nullptr && layerRow != nullptr);
    QCOMPARE(image(hitRow), bolt);
    QVERIFY(!layerRow->icon(0).isNull());
    QVERIFY(image(layerRow) != image(hitRow));
    QVERIFY(image(cueRow) != image(hitRow));
    QVERIFY(image(subRow) != image(hitRow));
    QVERIFY(image(layerRow) != image(cueRow));
    // The Hits row over it wears the same bolt.
    QTreeWidgetItem *hitsNode = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::HitsNode)
            hitsNode = *it;
    if (hitsNode != nullptr)
        QCOMPARE(image(hitsNode), bolt);
}

/* A hit's right-click menu, undo texts: it says Hit, never Layer or Cue. */
void ShowTreeView_Test::aHitsMenuNamesAHit()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 hit = st->addLook(prod, "Strike", "Hits");
    const quint32 hit2 = st->addLook(prod, "Blinder", "Hits");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto menuTexts = [&](bool two) {
        QStringList texts;
        ModalCloser closer([&](QWidget *w) {
            QMenu *m = qobject_cast<QMenu *>(w);
            if (m == nullptr)
                return false;
            for (QAction *act : m->actions())
                texts << act->text();
            const QString dir = qEnvironmentVariable("QLC_HIT_SHOTS");
            if (!dir.isEmpty())
                m->grab().save(QString("%1/after-hit-menu%2.png").arg(dir, two ? "-2" : ""));
            m->close();
            return true;
        });
        view.tree()->expandAll();
        QTreeWidgetItem *row = rowOf(view.tree(), ShowTreeView::CueNode, hit);
        view.tree()->clearSelection();
        clickRow(view.tree(), row);
        if (two)
            clickRow(view.tree(), rowOf(view.tree(), ShowTreeView::CueNode, hit2), Qt::ControlModifier);
        QMetaObject::invokeMethod(&view, "slotTreeContextMenu",
                                  Q_ARG(QPoint, view.tree()->visualItemRect(row).center()));
        return texts;
    };
    for (bool two : { false })
    {
        const QStringList texts = menuTexts(two);
        QVERIFY(!texts.isEmpty());
        QStringList named;          // the "+ New" entries are the tree's own, not the hit's
        for (const QString &t : texts)
            if (!t.startsWith("+"))
                named << t;
        const QString all = named.join(" | ");
        QVERIFY2(all.contains("Hit"), qPrintable(all));
        QVERIFY2(!all.contains("Layer", Qt::CaseInsensitive), qPrintable(all));
        QVERIFY2(!all.contains("Cue", Qt::CaseInsensitive), qPrintable(all));
        QVERIFY2(all.contains(two ? "Delete 2 Hits" : "Delete Hit"), qPrintable(all));
        QVERIFY2(all.contains(two ? "Duplicate 2 Hits" : "Duplicate Hit"), qPrintable(all));
        if (!two)
            QVERIFY2(all.contains("Rename Hit"), qPrintable(all));
    }
    // The undo steps name a hit too.
    QVERIFY(st->removeCue(hit2));
    QCOMPARE(st->undoText(), QString("Delete hit"));
}

void ShowTreeView_Test::subCuesInTheTree()
{
    FixtureGroup *a = group("A", 0, 1);
    FixtureGroup *b = group("B", 1, 1);
    const quint32 half = dimmer(127, "Half");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance");
    const quint32 list = st->addCueList(prod, "Song");
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target ta, tb;
    ta.groups << a->id();
    tb.groups << b->id();
    st->setTargetLook(c1, ta, st->lookForPalette(half));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    ModalCloser closer;

    // + Sub-cue with cue 1 selected: 1.1, one undo step.
    QVERIFY(view.selectNode(c1));
    QToolButton *plus = view.findChild<QToolButton *>("stNewSubCue");
    QVERIFY(plus != nullptr && plus->isEnabled());
    const QString before = treeState(m_doc);
    plus->click();
    const quint32 s1 = view.currentId();
    QVERIFY(st->isSubCue(s1));
    QCOMPARE(st->undoText(), QString("New sub-cue"));
    QVERIFY(st->undo());
    QCOMPARE(treeState(m_doc), before);
    QVERIFY(st->redo());
    QVERIFY(view.selectNode(s1));
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
    // Its row: under cue 1, "↳ 1.S1", on Sub GO (0.7: GO plays cue 1 itself).
    QTreeWidgetItem *row = view.tree()->currentItem();
    QCOMPARE(row->parent()->data(0, ShowTreeView::IdRole).toUInt(), c1);
    QVERIFY(row->text(0).startsWith(QString::fromUtf8("↳ 1.S1")));
    QVERIFY2(row->text(1).contains("Sub GO") && !row->text(1).contains("with GO"), qPrintable(row->text(1)));

    // Another from the selected sub-cue: after it.
    plus->click();
    const quint32 s2 = view.currentId();
    QVERIFY(s2 != s1 && st->isSubCue(s2));
    const CueList *subs = st->cueList(st->subCueList(c1));
    QCOMPARE(subs->cues.count(), 2);
    QCOMPARE(subs->cues.at(1).id, s2);
    QVERIFY(st->setTargetLook(s1, tb, st->lookForPalette(full)));

    // The page: Advance (not mode / base / hold); Auto-follow is one step.
    QVERIFY(view.selectNode(s2));
    QComboBox *adv = view.findChild<QComboBox *>("stSubCueAdvance");
    QVERIFY(clickCueTabOf(&view, adv));
    QVERIFY(adv->isVisibleTo(&view));
    QVERIFY(!view.findChild<QComboBox *>("stCueMode")->isVisibleTo(&view));
    QDoubleSpinBox *wait = view.findChild<QDoubleSpinBox *>("stSubCueWait");
    wait->setValue(0.5);
    adv->setCurrentIndex(1);
    emit adv->activated(1);
    QVERIFY(st->cue(s2)->follow);
    QCOMPARE(st->cue(s2)->wait, 500u);
    QCOMPARE(st->undoText(), QString("Auto-follow"));
    QTreeWidgetItem *r2 = view.tree()->currentItem();
    QVERIFY(r2->text(1).contains("auto 0.5s"));
    // What 1.S2 carries from 1.S1: "from sub-cue 1.S1"; from cue 1: tracked.
    bool fromSub = false, fromCue = false;
    for (int i = 0; i < r2->childCount(); ++i)
    {
        fromSub = fromSub || (r2->child(i)->text(1) == QString("↳ 1.S1")
                              && r2->child(i)->toolTip(1).contains("from sub-cue 1.S1"));
        fromCue = fromCue || (r2->child(i)->text(1) == QString("1")
                              && r2->child(i)->toolTip(1).contains("tracked from 1 One"));
    }
    QVERIFY(fromSub);
    QVERIFY(fromCue);

    // A main cue's page lists its sub-cues; + Cue from a sub-cue makes a
    // main cue after its cue.
    QVERIFY(view.selectNode(c1));
    QLabel *line = view.findChild<QLabel *>("stCueSubCues");
    QVERIFY(clickCueTabOf(&view, line));
    QVERIFY(line->isVisibleTo(&view));
    QVERIFY(line->text().contains("1.S1"));
    QVERIFY(view.selectNode(s2));
    view.findChild<QToolButton *>("stNewCue")->click();
    const quint32 made = view.currentId();
    QVERIFY(!st->isSubCue(made));
    QCOMPARE(st->listOfCue(made)->id, list);
    QCOMPARE(st->cueList(list)->indexOf(made), 1);
    QCOMPARE(st->cueList(list)->indexOf(c2), 2);

    // Design: selecting a sub-cue previews its full state (A from cue 1, B).
    m_doc->setMode(Doc::Design);
    QVERIFY(view.selectNode(s1));
    QCOMPARE(st->previewedCue(), s1);
    const QHash<quint32, uchar> dmx = settleDmx(m_doc);
    QCOMPARE(int(dmx.value(0)), 127);
    QCOMPARE(int(dmx.value(1)), 255);
    m_doc->setMode(Doc::Operate);
    st->allowOperateEdits();

    // Typed, and help.
    QVERIFY(view.runCommand("sub \"Strobe\" subgo"));
    QCOMPARE(st->cueList(st->subCueList(c1))->cues.count(), 3);
    QVERIFY(view.runCommand("help sub"));
    view.hide();
}

/****************************************************************************
 * Tracking in the tree: a badge, details on hover (2026-10-21)
 ****************************************************************************/

namespace
{
QTreeWidgetItem *cueRow(QTreeWidget *tree, quint32 cueId)
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == cueId)
            return *it;
    return nullptr;
}
}

/* Branson: "when the tree starts printing details of what's being tracked
   it overflows over the tree so you can't read everything about the
   layers". A cue row counts what it sets (●), releases (○) and what
   tracks in (⤳); a carried-in row says only its cue's number; the rest is
   in the tooltip and on the cue page. However long the names, the layer
   names keep their column. */
void ShowTreeView_Test::trackingIsABadgeWithDetailsOnHover()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *spots = group("Spots", 4, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const QString longName = QString("Opening with every wash, spot and UST in the rig set by hand for the long "
                                     "walk-in before the house opens");
    const quint32 c1 = st->addCue(list, -1, longName);
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    const quint32 t1 = st->addLayer(c1, groupTarget(towers->id()));
    st->setLayerLook(c1, t1, st->lookForPalette(blue));
    st->setLayerLook(c1, t1, st->lookForPalette(half));
    st->setLayerLook(c1, st->addLayer(c1, groupTarget(spots->id())), st->lookForPalette(half));
    st->setLayerLook(c2, st->addLayer(c2, groupTarget(usts->id())), st->lookForPalette(half));
    const quint32 rel = st->addLayer(c2, groupTarget(spots->id()));
    QVERIFY(st->setLayerRelease(c2, rel, true));
    QVERIFY(st->setCueMode(c3, CueMode::Block));

    QSettings().remove("showtree/splitter2");
    QSettings().remove("showtree/badgeColumn2");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 500);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QTest::qWait(20);

    // The kinds: set here (S), released (R), tracked in (T), a Block cue (M: B).
    // Q104: a column each, headed by what it is.
    QCOMPARE(cueRow(view.tree(), c1)->text(ShowTreeView::SetsCol), QString("2"));
    QCOMPARE(cueRow(view.tree(), c2)->text(ShowTreeView::SetsCol), QString("1"));
    QCOMPARE(cueRow(view.tree(), c2)->text(ShowTreeView::ReleasesCol), QString("1"));
    QCOMPARE(cueRow(view.tree(), c2)->text(ShowTreeView::TracksCol), QString("1"));
    QCOMPARE(cueRow(view.tree(), c3)->text(ShowTreeView::ModeCol), QString("B"));
    QVERIFY(cueRow(view.tree(), c3)->text(ShowTreeView::TracksCol).isEmpty());
    QCOMPARE(view.tree()->headerItem()->text(ShowTreeView::TracksCol), QString("T"));
    QVERIFY(cueRow(view.tree(), c3)->toolTip(1).contains("Mode B (Block)"));
    QTreeWidgetItem *carried = trackedRow(view.tree(), c2, "Towers");
    QVERIFY(carried != nullptr);
    QCOMPARE(carried->text(0), QString("⤳ Towers"));
    QCOMPARE(carried->text(1), QString("1"));
    bool released = false;
    for (int i = 0; i < cueRow(view.tree(), c2)->childCount(); ++i)
        released = released || cueRow(view.tree(), c2)->child(i)->text(ShowTreeView::ReleasesCol) == QString("\u25cf");
    QVERIFY(released);

    // On hover: the group, each attribute's value, and the cue it came from.
    const QString rowTip = carried->toolTip(1);
    QVERIFY2(rowTip.startsWith(QString("⤳ Towers — tracked from 1 %1").arg(longName)), qPrintable(rowTip));
    QVERIFY2(rowTip.contains("    Colour: Blue"), qPrintable(rowTip));
    QVERIFY2(rowTip.contains("    Dimmer: Half"), qPrintable(rowTip));
    const QString cueTip = cueRow(view.tree(), c2)->toolTip(1);
    QVERIFY2(cueTip.contains("Tracked in (1):\n⤳ Towers — tracked from 1 "), qPrintable(cueTip));
    QVERIFY2(cueTip.contains("Sets (1): USTs\nReleases (1): Spots"), qPrintable(cueTip));
    for (const QString &old : { QString("●"), QString("○"), QString("⊘") })
        QVERIFY2(!cueTip.contains(old), qPrintable(cueTip));
    QVERIFY2(cueTip.contains("Next cue receives:\n    nothing: 3 Three is a Block cue"), qPrintable(cueTip));
    QCOMPARE(cueRow(view.tree(), c2)->toolTip(0), cueTip);      // the row's name too
    QCOMPARE(view.cueTrackingTip(c2), cueTip);

    // The cue page lists it in full.
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.cueTrackedText().contains("⤳ Towers — tracked from 1 "));
    QVERIFY(view.cueTrackedText().contains("    Dimmer: Half"));
    QLabel *page = view.findChild<QLabel *>("stCueTracked");
    QVERIFY(clickCueTabOf(&view, page));
    QVERIFY(page != nullptr && page->isVisibleTo(&view));
    QVERIFY(page->text().contains("Colour: Blue"));

    // However long the text, the names keep their column: the badge
    // column stays narrow, nothing runs past the pane, and every layer's
    // name fits beside it (a long cue name ends in "…" within its own).
    QTreeWidget *tree = view.tree();
    const int room = tree->viewport()->width();
    int flagCols = 0;
    for (int c = ShowTreeView::SetsCol; c < ShowTreeView::TreeColumnCount; ++c)
        if (!tree->header()->isSectionHidden(c))
            flagCols += tree->header()->sectionSize(c);
    QVERIFY(tree->header()->sectionSize(0) >= (room - flagCols) * 3 / 5 - 1);
    QVERIFY(tree->header()->sectionSize(0) + tree->header()->sectionSize(1) + flagCols <= room);
    QVERIFY(!tree->horizontalScrollBar()->isVisible());
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        const QRect name = tree->visualItemRect(*it).intersected(
            QRect(tree->header()->sectionViewportPosition(0), 0, tree->header()->sectionSize(0), 1 << 20));
        const QRect badge = tree->visualItemRect(*it).intersected(
            QRect(tree->header()->sectionViewportPosition(1), 0, tree->header()->sectionSize(1), 1 << 20));
        QVERIFY(!name.intersects(badge));
        const int kind = (*it)->data(0, ShowTreeView::KindRole).toInt();
        if (kind == ShowTreeView::LayerNode || kind == ShowTreeView::TrackedLayerNode)
            QVERIFY2(tree->fontMetrics().horizontalAdvance((*it)->text(0)) < name.width() - tree->indentation(),
                     qPrintable((*it)->text(0)));
        // The badge text fits its column, or ends in "…" there: never wider.
        QVERIFY(tree->header()->sectionSize(1) < room / 2);
    }
    QVERIFY(tree->fontMetrics().horizontalAdvance(cueRow(tree, c1)->text(0)) > tree->header()->sectionSize(0));
    QCOMPARE(tree->textElideMode(), Qt::ElideRight);
    view.hide();
}

/* The Library | Tree | Editor splitter is remembered; so is the tree's
   badge column, set by dragging the line between its columns, and kept as
   the pane is resized (the names take the change). */
void ShowTreeView_Test::theTreeColumnsResizeAndAreRemembered()
{
    QSettings settings;
    settings.remove("showtree/badgeColumn2");
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("P"), "L", ListMode::Tracking), -1, "One");
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1600, 500);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QSplitter *split = view.findChild<QSplitter *>("stSplitter");
        QVERIFY(split != nullptr && split->widget(1)->isAncestorOf(view.tree()));
        QVERIFY(!split->widget(1)->isHidden());
        QHeaderView *header = view.tree()->header();
        QCOMPARE(header->sectionResizeMode(0), QHeaderView::Interactive);
        QCOMPARE(header->sectionResizeMode(1), QHeaderView::Interactive);

        // Dragging the line between the first two columns (a user resize);
        // the flag columns (Q104) keep their width.
        int flags = 0;
        for (int c = ShowTreeView::SetsCol; c < ShowTreeView::TreeColumnCount; ++c)
            flags += header->sectionSize(c);
        const int room = view.tree()->viewport()->width();
        header->resizeSection(0, room - flags - 70);
        QCOMPARE(view.badgeColumnWidth(), 70);
        QCOMPARE(settings.value("showtree/badgeColumn2").toInt(), 70);
        QCOMPARE(header->sectionSize(1), 70);

        // A wider pane: the names take it, the badges keep their width.
        QList<int> sizes = split->sizes();
        sizes[1] += 120;
        sizes[2] -= 120;
        split->setSizes(sizes);
        QTest::qWait(20);
        QCOMPARE(header->sectionSize(1), 70);
        int flagsNow = 0;           // a wider pane can give the flag columns their full width
        for (int c = ShowTreeView::SetsCol; c < ShowTreeView::TreeColumnCount; ++c)
            flagsNow += header->sectionSize(c);
        QCOMPARE(header->sectionSize(0), view.tree()->viewport()->width() - flagsNow - 70);
        view.hide();
    }
    // A new view (the next start): as it was left.
    ShowTreeView again(nullptr, m_doc);
    again.resize(1600, 500);
    again.show();
    QVERIFY(QTest::qWaitForWindowExposed(&again));
    QCOMPARE(again.badgeColumnWidth(), 70);
    QCOMPARE(again.tree()->header()->sectionSize(1), 70);
    again.hide();
    settings.remove("showtree/badgeColumn2");
}

/****************************************************************************
 * Skipped cues (2026-10-21)
 ****************************************************************************/

/* Right-click @a row (selected as a click would leave it) and trigger the
   action named @a name, in a submenu too. Its text then ("" not offered);
   @a enabled / @a checked as it was offered. */
static QString contextAction(ShowTreeView &view, QTreeWidgetItem *row, const QString &name,
                             bool *checked = nullptr, bool *enabled = nullptr, QString *toolTip = nullptr)
{
    QString seen;
    ModalCloser closer([&](QWidget *w) {
        QMenu *m = qobject_cast<QMenu *>(w);
        if (m == nullptr)
            return false;
        for (QAction *act : m->findChildren<QAction *>())
            if (act->objectName() == name)
            {
                seen = act->text();
                if (checked != nullptr)
                    *checked = act->isChecked();
                if (enabled != nullptr)
                    *enabled = act->isEnabled();
                if (toolTip != nullptr)
                    *toolTip = act->toolTip();
                m->close();
                if (act->isEnabled())
                    act->trigger();
                return true;
            }
        m->close();
        return true;
    });
    QTreeWidget *tree = view.tree();
    QMetaObject::invokeMethod(&view, "slotTreeContextMenu", Q_ARG(QPoint, tree->visualItemRect(row).center()));
    return seen;
}

/* The grey row's two place items: Bring Into This Cue keeps every cue the
   same and the layer in this cue; Start Here Instead asks first, naming the
   cues that will no longer have the layer, and moves the start here. */
void ShowTreeView_Test::aCarriedInLayerCanBeBroughInOrStartHere()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Verse");
    const quint32 c2 = st->addCue(list, 0, "Chorus");
    const quint32 c3 = st->addCue(list, 1, "Bridge");
    const quint32 c4 = st->addCue(list, 2, "Out");
    Target tt;
    tt.groups << towers->id();
    Target tu;
    tu.groups << usts->id();
    const quint32 l1 = st->addLayer(c1, tt);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));
    QVERIFY(st->setTargetLook(c2, tu, st->lookForPalette(half)));
    QVERIFY(st->setTargetLook(c4, tu, st->lookForPalette(full)));
    st->clearUndo();
    const CueList before = *st->cueList(list);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    auto greyRow = [&](quint32 cue) -> QTreeWidgetItem * {
        tree->expandAll();
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
                && (*it)->data(0, ShowTreeView::CueRole).toUInt() == cue
                && (*it)->data(0, ShowTreeView::TargetRole).toString() == tt.signature())
                return *it;
        return nullptr;
    };

    // The sentence names the cues that lose it.
    QVERIFY(greyRow(c3) != nullptr);
    QCOMPARE(view.startHereSentence(c3, tt), QString("1 Verse and 2 Chorus will no longer have Towers"));

    // Cancel: nothing happens.
    auto startHere = [&](QMessageBox::StandardButton answer, QString *seen = nullptr) {
        QMenu menu;
        view.fillTreeMenu(&menu, greyRow(c3));
        QAction *act = menu.findChild<QAction *>("stStartHere");
        QVERIFY(act != nullptr);
        QCOMPARE(act->text(), QString("Start Here Instead"));
        QVERIFY(act->isEnabled());
        ModalCloser closer([answer](QWidget *w) {
            QMessageBox *mb = qobject_cast<QMessageBox *>(w);
            if (mb == nullptr)
                return false;
            mb->button(answer)->click();
            return true;
        });
        act->trigger();
        if (seen != nullptr)
            *seen = closer.seen.join("\n");
    };
    {
        QString seen;
        startHere(QMessageBox::Cancel, &seen);
        QVERIFY2(seen.contains("will no longer have Towers"), qPrintable(seen));
    }
    QVERIFY(!st->canUndo());
    QVERIFY(!stageDiffers(before, *st->cueList(list)));

    // Bring Into This Cue: the row becomes the cue's own, and nothing plays differently.
    bool enabled = false;
    QCOMPARE(contextAction(view, greyRow(c3), "stBringIntoCue", nullptr, &enabled), QString("Bring Into This Cue"));
    QVERIFY(enabled);
    QCOMPARE(st->cue(c3)->layers.count(), 1);
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QVERIFY(!stageDiffers(before, *st->cueList(list)));
    QVERIFY(st->undoText().startsWith("Bring"));
    QVERIFY(st->undo());
    QVERIFY(st->cue(c3)->layers.isEmpty());

    // Start Here Instead, confirmed.
    startHere(QMessageBox::Ok);
    QVERIFY(st->cue(c1)->layers.isEmpty());
    QVERIFY(st->cue(c2)->layer(st->cue(c2)->layers.first().id)->target == tu);   // 2 keeps its own USTs
    QCOMPARE(st->cue(c3)->layers.count(), 1);
    QVERIFY(st->cue(c3)->layers.first().target == tt);
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QVERIFY(st->undoText().startsWith("Start"));
    QVERIFY(st->undo());
    QVERIFY(!stageDiffers(before, *st->cueList(list)));
    QCOMPARE(st->cue(c1)->layers.count(), 1);

    // Refused with the reason: a Cue-only cue can't start a layer.
    QVERIFY(st->setCueMode(c3, CueMode::CueOnly));
    st->clearUndo();
    bool offered = true;
    contextAction(view, greyRow(c3), "stStartHere", nullptr, &offered);
    QVERIFY(!offered);
    QVERIFY(st->startHerePlan(c3, tt).why.contains("Cue-only"));
}

/* 0.4: "need a function to convert subcues to inline cues ... and vice
   versa". A cue's right-click ▸ Make Sub-cue of <the cue before>, a sub-cue's
   ▸ Make Main Cue (was Make Inline Cue); one undo step each, said in the
   hint line, greyed in Operate. */
void ShowTreeView_Test::subCuesAndInlineCuesFromTheMenu()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 3; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->setLayerLook(c[1], st->addLayer(c[1], groupTarget(towers->id())), st->lookForPalette(half));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr);
    tree->expandAll();

    // The first cue has no cue before it: nothing offered.
    QVERIFY(view.selectNode(c[0]));
    QCOMPARE(contextAction(view, cueRow(tree, c[0]), "stMakeSubCueMenu"), QString());

    // Greyed in Operate.
    m_doc->setMode(Doc::Operate);
    bool enabled = true;
    QVERIFY(view.selectNode(c[1]));
    QCOMPARE(contextAction(view, cueRow(tree, c[1]), "stMakeSubCueMenu", nullptr, &enabled),
             QString("Make Sub-cue of 1"));
    QVERIFY(!enabled);
    QVERIFY(!st->isSubCue(c[1]));
    m_doc->setMode(Doc::Design);

    tree->expandAll();
    QVERIFY(view.selectNode(c[1]));
    QCOMPARE(contextAction(view, cueRow(tree, c[1]), "stMakeSubCueMenu"), QString("Make Sub-cue of 1"));
    quint32 parent = invalidId();
    QVERIFY(st->isSubCue(c[1], &parent));
    QCOMPARE(parent, c[0]);
    QCOMPARE(st->undoText(), QString("Make sub-cue"));
    QVERIFY2(hint->text().contains("is a sub-cue of 1"), qPrintable(hint->text()));

    tree->expandAll();
    QTreeWidgetItem *row = cueRow(tree, c[1]);
    QVERIFY(row != nullptr);
    QVERIFY(view.selectNode(c[1]));
    QCOMPARE(contextAction(view, row, "stMakeMainCueMenu"), QString("Make Main Cue"));
    QVERIFY(!st->isSubCue(c[1]));
    QCOMPARE(st->undoText(), QString("Make main cue"));
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QVERIFY2(hint->text().contains("is a cue now"), qPrintable(hint->text()));
    QVERIFY(st->undo());
    QVERIFY(st->isSubCue(c[1]));
    QVERIFY(st->undo());
    QVERIFY(!st->isSubCue(c[1]));
}

/* 2026-11-12: "select cues in the tree and convert to subcues under the
   first one and the corollary .. select subcues and move to main cues".
   Several cues ▸ Make Sub-cues of <the first>, sub-cues ▸ Make Main Cues;
   ⌘] / ⌘[ the same; one undo step each; a mixed selection greyed, saying
   why. */
void ShowTreeView_Test::selectedCuesBecomeSubCuesOfTheFirstAndBack()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 5; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->setLayerLook(c[2], st->addLayer(c[2], groupTarget(towers->id())), st->lookForPalette(half));
    st->clearUndo();
    auto order = [st, list]() {
        QList<quint32> out;
        for (const Cue &cue : st->cueList(list)->cues)
            out << cue.id;
        return out;
    };

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr);
    auto select = [&](const QList<quint32> &ids) {
        tree->expandAll();
        QVERIFY(view.selectNode(ids.first()));
        for (quint32 id : ids)
            cueRow(tree, id)->setSelected(true);
    };

    // Cues 2, 3 and 4 selected (right-click on 3): 3 and 4 go under 2.
    select({ c[2], c[1], c[3] });
    QCOMPARE(contextAction(view, cueRow(tree, c[2]), "stMakeSubCueMenu"), QString("Make Sub-cues of 2"));
    quint32 parent = invalidId();
    QVERIFY(st->isSubCue(c[2], &parent));
    QCOMPARE(parent, c[1]);
    QVERIFY(st->isSubCue(c[3], &parent));
    QCOMPARE(parent, c[1]);
    QVERIFY(!st->isSubCue(c[1]));
    QCOMPARE(order(), QList<quint32>({ c[0], c[1], c[4] }));
    const CueList *subs = st->cueList(st->subCueList(c[1]));
    QVERIFY(subs != nullptr);
    QCOMPARE(subs->cues.last().id, c[3]);
    QCOMPARE(subs->indexOf(c[2]) + 1, subs->indexOf(c[3]));
    QCOMPARE(st->undoText(), QString("Make sub-cues"));
    QVERIFY2(hint->text().contains("sub-cues of 2"), qPrintable(hint->text()));
    // One undo step: back exactly.
    QVERIFY(st->undo());
    QCOMPARE(order(), c);
    QCOMPARE(st->subCueList(c[1]), invalidId());

    // ⌘] does the same.
    select({ c[1], c[2], c[3] });
    QShortcut *in = view.findChild<QShortcut *>("stMakeSubCuesKey");
    QShortcut *out = view.findChild<QShortcut *>("stMakeMainCuesKey");
    QVERIFY(in != nullptr && out != nullptr);
    QCOMPARE(in->key(), QKeySequence(Qt::CTRL | Qt::Key_BracketRight));
    QCOMPARE(out->key(), QKeySequence(Qt::CTRL | Qt::Key_BracketLeft));
    // ⌘[ on cues: nothing, the hint says what it is for.
    emit out->activated();
    QCOMPARE(order(), c);
    QVERIFY2(hint->text().contains("select sub-cues"), qPrintable(hint->text()));
    emit in->activated();
    QCOMPARE(order(), QList<quint32>({ c[0], c[1], c[4] }));

    // A cue and a sub-cue selected: greyed, saying why.
    tree->expandAll();
    select({ c[4], c[2] });
    bool enabled = true;
    QString tip;
    QCOMPARE(contextAction(view, cueRow(tree, c[4]), "stMakeSubCueMenu", nullptr, &enabled, &tip),
             QString("Make Sub-cue of 2"));
    QVERIFY(!enabled);
    QVERIFY2(tip.contains("only sub-cues"), qPrintable(tip));
    QCOMPARE(order(), QList<quint32>({ c[0], c[1], c[4] }));

    // Sub-cues 2.x of 3 (c[2]) and 4 (c[3]): Make Main Cues, after 2, in order.
    select({ c[3], c[2] });
    QCOMPARE(contextAction(view, cueRow(tree, c[3]), "stMakeMainCueMenu"), QString("Make Main Cues"));
    QVERIFY(!st->isSubCue(c[2]));
    QVERIFY(!st->isSubCue(c[3]));
    const QList<quint32> now = order();
    QCOMPARE(now.mid(0, 2), QList<quint32>({ c[0], c[1] }));
    QVERIFY(now.indexOf(c[2]) == 2 && now.indexOf(c[3]) == 3);
    QCOMPARE(now.last(), c[4]);
    QCOMPARE(st->undoText(), QString("Make main cues"));
    QVERIFY(st->undo());
    QVERIFY(st->isSubCue(c[2]) && st->isSubCue(c[3]));

    // ⌘[ on one sub-cue: only it moves; the other stays.
    select({ c[2] });
    emit out->activated();
    QVERIFY(!st->isSubCue(c[2]));
    QVERIFY(st->isSubCue(c[3], &parent));
    QCOMPARE(parent, c[1]);

    // Sub-cues of two different cues: greyed, saying why.
    QVERIFY(st->undo());
    const quint32 other = st->addSubCue(c[4], "Other");
    tree->expandAll();
    select({ c[2], other });
    QCOMPARE(contextAction(view, cueRow(tree, c[2]), "stMakeMainCueMenu", nullptr, &enabled, &tip),
             QString("Make Main Cues"));
    QVERIFY(!enabled);
    QVERIFY2(tip.contains("one cue"), qPrintable(tip));

    // Operate: greyed, saying why; the key does nothing.
    m_doc->setMode(Doc::Operate);
    select({ c[2] });
    QCOMPARE(contextAction(view, cueRow(tree, c[2]), "stMakeMainCueMenu", nullptr, &enabled, &tip),
             QString("Make Main Cue"));
    QVERIFY(!enabled);
    QVERIFY2(tip.contains("Design"), qPrintable(tip));
    emit out->activated();
    QVERIFY(st->isSubCue(c[2]));
    m_doc->setMode(Doc::Design);
}

/* Before/after pictures of Make Sub-cues / Make Main Cues: the menu and the
   tree after each, at three sizes, when QLC_SHOT_DIR is set (prefix
   QLC_SHOT_PREFIX, "after" by default). Uses only what the menu had before
   too (the older item names), so the same test pictures the old build. */
void ShowTreeView_Test::subCueConversionShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 half = dimmer(127, "Half");
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance"), "Song", ListMode::Tracking);
    const QStringList names { "Preshow", "Verse", "Hit", "Sweep", "Chorus" };
    QList<quint32> c;
    for (int i = 0; i < names.count(); ++i)
        c << st->addCue(list, i - 1, names.at(i));
    st->setLayerLook(c[1], st->addLayer(c[1], groupTarget(towers->id())), st->lookForPalette(half));
    st->setLayerLook(c[2], st->addLayer(c[2], groupTarget(usts->id())), st->lookForPalette(blue));
    st->setLayerLook(c[3], st->addLayer(c[3], groupTarget(towers->id())), st->lookForPalette(blue));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    const QList<QPair<QSize, QString>> sizes = { { QSize(1024, 640), "1024x640" },
                                                 { QSize(1440, 900), "1440x900" },
                                                 { QSize(1920, 1080), "1920x1080" } };
    const QStringList items { "stMakeSubCueMenu", "stMakeMainCueMenu", "stMakeInlineCueMenu" };
    auto select = [&](const QList<quint32> &ids) {
        tree->expandAll();
        QVERIFY(view.selectNode(ids.first()));
        for (quint32 id : ids)
            cueRow(tree, id)->setSelected(true);
    };
    // The view at each size; with @a menuOn, its right-click menu open on
    // that cue's row (drawn in), its conversion item triggered at the last.
    auto shoot = [&](const QString &state, quint32 menuOn, bool trigger) {
        for (int k = 0; k < sizes.count(); ++k)
        {
            view.resize(sizes.at(k).first);
            for (int i = 0; i < 5; ++i)
                QCoreApplication::processEvents();
            tree->expandAll();
            QPixmap shot = view.grab();
            if (menuOn != invalidId())
            {
                QTreeWidgetItem *row = cueRow(tree, menuOn);
                QPoint at = tree->viewport()->mapTo(&view, tree->visualItemRect(row).center());
                QPixmap menuShot;
                QAction *convert = nullptr;
                ModalCloser closer([&](QWidget *w) {
                    QMenu *m = qobject_cast<QMenu *>(w);
                    if (m == nullptr)
                        return false;
                    for (QAction *act : m->findChildren<QAction *>())
                        if (items.contains(act->objectName()))
                        {
                            m->setActiveAction(act);
                            convert = act;
                        }
                    QCoreApplication::processEvents();
                    menuShot = m->grab();
                    m->close();
                    if (trigger && k + 1 == sizes.count() && convert != nullptr && convert->isEnabled())
                        convert->trigger();
                    return true;
                });
                QMetaObject::invokeMethod(&view, "slotTreeContextMenu",
                                          Q_ARG(QPoint, tree->visualItemRect(row).center()));
                QPainter p(&shot);
                if (at.y() + menuShot.height() > shot.height())
                    at.setY(qMax(0, shot.height() - menuShot.height()));
                if (at.x() + menuShot.width() > shot.width())
                    at.setX(qMax(0, shot.width() - menuShot.width()));
                p.drawPixmap(at, menuShot);
            }
            QVERIFY(shot.save(QStringLiteral("%1/%2-%3-%4.png").arg(dir, prefix, state, sizes.at(k).second)));
        }
    };

    select({ c[1], c[2], c[3] });
    shoot("1-cues-selected-menu", c[2], true);
    select({ c[1] });
    shoot("2-tree-after-make-sub-cues", invalidId(), false);
    select({ c[3], c[2] });
    shoot("3-sub-cues-selected-menu", c[2], true);
    select({ c[2] });
    shoot("4-tree-after-make-main-cues", invalidId(), false);
}

/* Branson: "in the show-tree we need a way to disable cues inline and skip
   them" -- then (2026-10-29) "skipping cues should be a right click menu off
   of a selected cue or set of cues ... the checkbox is overmuch". The menu's
   Skip cue / Unskip cue, ⌘/, the cue page's Skip and the command line --
   each one undo step, on every selected cue; a skipped cue greyed, struck
   through and marked, its layers greyed, and what the next cue receives
   said past it. No tick on the rows. */
void ShowTreeView_Test::skipCuesInTheTree()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 4; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->setLayerLook(c[0], st->addLayer(c[0], groupTarget(towers->id())), st->lookForPalette(blue));
    st->setLayerLook(c[1], st->addLayer(c[1], groupTarget(usts->id())), st->lookForPalette(half));
    st->setLayerLook(c[2], st->addLayer(c[2], groupTarget(towers->id())), st->lookForPalette(half));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    // No cue row has a tick, and none is marked.
    for (quint32 id : c)
    {
        QTreeWidgetItem *row = cueRow(tree, id);
        QVERIFY(row != nullptr);
        QVERIFY(!row->data(0, Qt::CheckStateRole).isValid());
        QVERIFY(row->icon(0).isNull());
    }

    // Right-click ▸ Skip cue: skipped, one undo step.
    QVERIFY(view.selectNode(c[1]));
    QCOMPARE(contextAction(view, cueRow(tree, c[1]), "stSkipCue"), QString("Skip Cue"));
    QVERIFY(st->isCueSkipped(c[1]));
    QCOMPARE(st->undoText(), QString("Skip cue"));
    tree->expandAll();
    QTreeWidgetItem *row = cueRow(tree, c[1]);
    QVERIFY(!row->data(0, Qt::CheckStateRole).isValid());
    QVERIFY(!row->icon(0).isNull());                    // the skip mark
    QVERIFY(cueRow(tree, c[0])->icon(0).isNull());
    QVERIFY(row->text(ShowTreeView::FlagsCol).startsWith("skip"));
    QVERIFY(row->font(0).strikeOut());
    QVERIFY(row->toolTip(0).contains("Right-click"));
    const QColor skipGrey = row->foreground(0).color();
    QVERIFY(skipGrey != tree->palette().color(QPalette::Text));
    QVERIFY(row->toolTip(0).startsWith("Skipped: GO passes over it"));
    QVERIFY(row->toolTip(1).startsWith("Skipped: GO passes over it"));
    QVERIFY(row->childCount() > 0);
    for (int k = 0; k < row->childCount(); ++k)
        QCOMPARE(row->child(k)->foreground(0).color(), skipGrey);
    QVERIFY(!cueRow(tree, c[0])->font(0).strikeOut());
    // What the next cue receives -- and the cue before, past it.
    QVERIFY2(view.nextCueText(c[0]).startsWith("(3 C3, past the skipped) "), qPrintable(view.nextCueText(c[0])));
    QVERIFY2(view.nextCueText(c[1]).contains("nothing of this cue (skipped): what 1 C1 passes on"),
             qPrintable(view.nextCueText(c[1])));
    QVERIFY(view.cueTrackingTip(c[1]).contains("Skipped: below is what a jump to it plays"));
    // 3 tracks from 1, not from 2: the USTs never come in.
    QVERIFY(trackedRow(tree, c[2], "USTs") == nullptr);
    QVERIFY(st->undo());
    QVERIFY(!st->isCueSkipped(c[1]));
    tree->expandAll();
    QVERIFY(trackedRow(tree, c[2], "USTs") != nullptr);

    // Several selected, the menu on one of them: all of them, one step.
    tree->clearSelection();
    cueRow(tree, c[1])->setSelected(true);
    cueRow(tree, c[2])->setSelected(true);
    QCOMPARE(contextAction(view, cueRow(tree, c[2]), "stSkipCue"), QString("Skip Cue (2 Cues)"));
    QVERIFY(st->isCueSkipped(c[1]) && st->isCueSkipped(c[2]));
    QCOMPARE(st->undoText(), QString("Skip 2 cues"));
    // Every one skipped: the menu puts them back, one step.
    tree->clearSelection();
    cueRow(tree, c[1])->setSelected(true);
    cueRow(tree, c[2])->setSelected(true);
    QCOMPARE(contextAction(view, cueRow(tree, c[1]), "stSkipCue"), QString("Unskip Cue (2 Cues)"));
    QVERIFY(!st->isCueSkipped(c[1]) && !st->isCueSkipped(c[2]));
    QCOMPARE(st->undoText(), QString("Unskip 2 cues"));
    // One of them skipped: Skip (as ⌘/ does).
    QVERIFY(st->setCuesSkipped({ c[1] }, true));
    tree->clearSelection();
    cueRow(tree, c[1])->setSelected(true);
    cueRow(tree, c[2])->setSelected(true);
    QCOMPARE(contextAction(view, cueRow(tree, c[1]), "stSkipCue"), QString("Skip Cue (2 Cues)"));
    QVERIFY(st->isCueSkipped(c[1]) && st->isCueSkipped(c[2]));

    // ⌘/ on the selection: every one skipped already -- put back.
    tree->setFocus();
    tree->clearSelection();
    cueRow(tree, c[1])->setSelected(true);
    cueRow(tree, c[2])->setSelected(true);
    QTest::keyClick(tree, Qt::Key_Slash, Qt::ControlModifier);
    QVERIFY(!st->isCueSkipped(c[1]) && !st->isCueSkipped(c[2]));
    QCOMPARE(st->undoText(), QString("Unskip 2 cues"));
    // ... one of them not: all skipped.
    tree->clearSelection();
    cueRow(tree, c[0])->setSelected(true);
    cueRow(tree, c[3])->setSelected(true);
    QVERIFY(st->setCuesSkipped({ c[3] }, true));
    tree->clearSelection();
    cueRow(tree, c[0])->setSelected(true);
    cueRow(tree, c[3])->setSelected(true);
    QTest::keyClick(tree, Qt::Key_Slash, Qt::ControlModifier);
    QVERIFY(st->isCueSkipped(c[0]) && st->isCueSkipped(c[3]));
    QVERIFY(view.setCuesSkipped({ c[0], c[3] }, false));
    // A plain / still goes to the Library's filter.
    QVERIFY(view.selectNode(c[0]));
    QTest::keyClick(tree, Qt::Key_Slash);
    QVERIFY(!st->isCueSkipped(c[0]));

    // Right-click: Skip cue, then Unskip cue.
    for (const bool skipped : { false, true })
    {
        QVERIFY(view.selectNode(c[2]));
        QCOMPARE(contextAction(view, cueRow(tree, c[2]), "stSkipCue"),
                 skipped ? QString("Unskip Cue") : QString("Skip Cue"));
        QCOMPARE(st->isCueSkipped(c[2]), !skipped);
    }

    // The cue page's Skip.
    QVERIFY(view.selectNode(c[3]));
    QCheckBox *skipBox = view.findChild<QCheckBox *>("stCueSkip");
    QVERIFY(clickCueTabOf(&view, skipBox));
    QVERIFY(skipBox != nullptr && skipBox->isVisibleTo(&view));
    QVERIFY(!skipBox->isChecked());
    skipBox->setChecked(true);
    QVERIFY(st->isCueSkipped(c[3]));
    QVERIFY(view.selectNode(c[3]));
    QVERIFY(view.findChild<QCheckBox *>("stCueSkip")->isChecked());
    QVERIFY(st->undo());

    // The command line.
    QVERIFY(view.runCommand("skip 2 thru 3"));
    QVERIFY(st->isCueSkipped(c[1]) && st->isCueSkipped(c[2]));
    QCOMPARE(st->undoText(), QString("skip 2 thru 3"));
    QVERIFY(view.commandMessage().contains("skipped 2 cues"));
    QVERIFY(view.runCommand("unskip 2, 3"));
    QVERIFY(!st->isCueSkipped(c[1]) && !st->isCueSkipped(c[2]));

    // Picked, a skipped cue still plays (the preview says so).
    QVERIFY(st->setCuesSkipped({ c[1] }, true));
    QVERIFY(view.selectNode(c[1]));
    QTest::qWait(20);
    QVERIFY2(view.previewText().contains("skipped"), qPrintable(view.previewText()));

    // A busking look has no tick: it is fired, not GOne through.
    const quint32 look = st->addLook(st->productions().first().id, "Hit");
    QVERIFY(look != invalidId());
    QTreeWidgetItem *lookRow = cueRow(tree, look);
    QVERIFY(lookRow != nullptr);
    QVERIFY(!lookRow->data(0, Qt::CheckStateRole).isValid());
    view.hide();
}

/* Branson, 2026-10-29: "the second column in show tree says Tracking; it
   could be a flagged column to save space". A list's mode is a flag in M
   (⇢ tracking, B non-tracking) with its words on hover; the info column
   keeps only what it has to say (main, MIB). */
void ShowTreeView_Test::listModeIsAFlag()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 tracking = st->addCueList(prod, "T", ListMode::Tracking);
    const quint32 plain = st->addCueList(prod, "N", ListMode::NonTracking);
    st->addCue(tracking, -1, "One");
    st->addCue(plain, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1000, 500);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QTreeWidgetItem *t = rowOf(tree, ShowTreeView::ListNode, tracking);
    QTreeWidgetItem *n = rowOf(tree, ShowTreeView::ListNode, plain);
    QVERIFY(t != nullptr && n != nullptr);
    QCOMPARE(t->text(ShowTreeView::ModeCol), QString::fromUtf8("⇢"));
    QCOMPARE(n->text(ShowTreeView::ModeCol), QString("B"));
    for (QTreeWidgetItem *row : { t, n })
        QVERIFY2(!row->text(ShowTreeView::InfoCol).contains("racking"), qPrintable(row->text(ShowTreeView::InfoCol)));
    QVERIFY(t->toolTip(ShowTreeView::ModeCol).startsWith("Tracking list"));
    QVERIFY(n->toolTip(ShowTreeView::ModeCol).startsWith("Non-tracking list"));
    // Said on the name too: the M column can be hidden.
    QVERIFY(t->toolTip(0).startsWith("Tracking list"));
    QVERIFY(tree->headerItem()->toolTip(ShowTreeView::ModeCol).contains("A list:"));
    // Two lists: "main" says which one GO plays, short.
    QCOMPARE(t->text(ShowTreeView::InfoCol), QString("main"));
    QVERIFY(n->text(ShowTreeView::InfoCol).isEmpty());
    // Its mode changed: the flag with it.
    QVERIFY(st->setListMode(plain, ListMode::Tracking));
    QCOMPARE(rowOf(tree, ShowTreeView::ListNode, plain)->text(ShowTreeView::ModeCol), QString::fromUtf8("⇢"));
    // The info column starts narrower than "Tracking · main" was.
    QVERIFY(tree->columnWidth(ShowTreeView::InfoCol)
            < tree->fontMetrics().horizontalAdvance(QString::fromUtf8("Tracking · main  ▸ MIB")));
    view.hide();
}

/* Branson, 2026-10-29: "how do I release a scene on a cue, I don't seem to
   be able to make it non tracking". A layer that plays a scene as it is (▣,
   + Scene) releases as any other: the page's Release, the tree's and the
   Workbench's layer menus, on its own layer or the one carried in -- and
   the cue after plays without it. */
void ShowTreeView_Test::releaseAFunctionLayer()
{
    Scene *fn = new Scene(m_doc);
    fn->setName("Haze look");
    m_doc->addFunction(fn);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    Target ft;
    ft.function = fn->id();
    const quint32 l1 = st->addLayer(c1, ft);
    QVERIFY(l1 != invalidId());
    st->clearUndo();
    auto plays = [&](quint32 cue) {
        const Collection *coll = qobject_cast<const Collection *>(m_doc->function(st->cue(cue)->collection));
        return coll != nullptr && coll->functions().contains(fn->id());
    };
    auto onStage = [&](int at) {
        return resolve(*st->cueList(list)).at(at).layer(ft) != nullptr;
    };
    QVERIFY(onStage(0) && onStage(1) && onStage(2));
    QVERIFY(plays(c1) && plays(c2) && plays(c3));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();

    // Its own layer: the page's Release is there, and works.
    QVERIFY(view.selectNode(l1, c1));
    QCheckBox *release = view.findChild<QCheckBox *>("stLayerRelease");
    QVERIFY(release != nullptr);
    QVERIFY(release->isVisibleTo(&view));
    release->setChecked(true);
    QVERIFY(st->cue(c1)->layer(l1)->release);
    QCOMPARE(st->undoText(), QString("Release layer"));
    QVERIFY(onStage(0) && !onStage(1) && !onStage(2));
    QVERIFY(plays(c1) && !plays(c2) && !plays(c3));
    QVERIFY(st->undo());
    QVERIFY(onStage(2));

    // The tree's menu on the carried-in row in 2: 2 is the last cue it plays.
    tree->expandAll();
    QTreeWidgetItem *carried = rowOf(tree, ShowTreeView::TrackedLayerNode, l1, c2);
    QVERIFY(carried != nullptr);
    bool checked = true;
    QCOMPARE(contextAction(view, carried, "stLayerReleaseMenu", &checked), QString("Release After This Cue"));
    QVERIFY(!checked);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QVERIFY(st->cue(c2)->layers.first().release);
    QVERIFY(st->cue(c2)->layers.first().target.isOpaque());
    QVERIFY(onStage(1) && !onStage(2));
    QVERIFY(plays(c2) && !plays(c3));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);   // the new own layer, selected
    // ... and off again, from its own row's menu.
    tree->expandAll();
    const quint32 l2 = st->cue(c2)->layers.first().id;
    QCOMPARE(contextAction(view, rowOf(tree, ShowTreeView::LayerNode, l2, c2), "stLayerReleaseMenu", &checked),
             QString("Release After This Cue"));
    QVERIFY(checked);
    QVERIFY(!st->cue(c2)->layer(l2)->release);
    QVERIFY(onStage(2));
    // Both undone: 2 holds nothing of its own again.
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QVERIFY(st->cue(c2)->layers.isEmpty());

    // The Workbench's layer menu (the cue's stack): Release on the ▣ row.
    {
        TreeCueStack stack(m_doc, &view, c1);
        int at = -1;
        const QList<WorkbenchStack::Layer> ls = stack.layers();
        for (int i = 0; i < ls.size(); ++i)
            if (ls.at(i).layerId == l1)
                at = i;
        QVERIFY(at >= 0);
        QString seen;
        ModalCloser closer([&](QWidget *w) {
            QMenu *m = qobject_cast<QMenu *>(w);
            if (m == nullptr)
                return false;
            QAction *a = m->findChild<QAction *>("stLayerReleaseMenu");
            seen = a != nullptr ? a->text() : QString("(none)");
            m->close();
            if (a != nullptr)
                a->trigger();
            return true;
        });
        QVERIFY(stack.showMenu(at, -1, QPoint(10, 10)));
        QCOMPARE(seen, QString("Release After This Cue"));
        QVERIFY(st->cue(c1)->layer(l1)->release);
        QVERIFY(!onStage(1));
    }
    view.hide();
}

/* The same ask: a cue's Mode (Track / Block / Cue-only) from the tree's cue
   menu, on the selected cues in one step, and from the Workbench's layer
   menu -- on a cue whose layer plays a scene as it is. */
void ShowTreeView_Test::cueModeFromTheMenus()
{
    Scene *fn = new Scene(m_doc);
    fn->setName("Haze look");
    m_doc->addFunction(fn);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    Target ft;
    ft.function = fn->id();
    const quint32 l1 = st->addLayer(c1, ft);
    st->clearUndo();
    auto onStage = [&](int at) {
        return resolve(*st->cueList(list)).at(at).layer(ft) != nullptr;
    };
    QVERIFY(onStage(1) && onStage(2));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();

    // Cue-only on 1: the scene plays in 1 and goes with it.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(contextAction(view, rowOf(tree, ShowTreeView::CueNode, c1), "stCueMode3"), QString("Cue-only"));
    QCOMPARE(st->cue(c1)->mode, CueMode::CueOnly);
    QVERIFY(onStage(0) && !onStage(1) && !onStage(2));
    QCOMPARE(rowOf(tree, ShowTreeView::CueNode, c1)->text(ShowTreeView::ModeCol), QString("C"));
    bool checked = false;
    QCOMPARE(contextAction(view, rowOf(tree, ShowTreeView::CueNode, c1), "stCueMode3", &checked), QString("Cue-only"));
    QVERIFY(checked);
    QVERIFY(st->undo());
    QVERIFY(onStage(2));

    // Block on 2 and 3 together: one step; neither starts from 1.
    tree->clearSelection();
    rowOf(tree, ShowTreeView::CueNode, c2)->setSelected(true);
    rowOf(tree, ShowTreeView::CueNode, c3)->setSelected(true);
    QCOMPARE(contextAction(view, rowOf(tree, ShowTreeView::CueNode, c3), "stCueMode2"), QString("Block"));
    QCOMPARE(st->cue(c2)->mode, CueMode::Block);
    QCOMPARE(st->cue(c3)->mode, CueMode::Block);
    QCOMPARE(st->undoText(), QString("Cue mode (2 cues)"));
    QVERIFY(onStage(0) && !onStage(1) && !onStage(2));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c2)->mode, CueMode::ListDefault);
    QCOMPARE(st->cue(c3)->mode, CueMode::ListDefault);

    // The Workbench's layer menu: Cue mode ▸ Cue-only, for its cue.
    {
        TreeCueStack stack(m_doc, &view, c1);
        int at = -1;
        const QList<WorkbenchStack::Layer> ls = stack.layers();
        for (int i = 0; i < ls.size(); ++i)
            if (ls.at(i).layerId == l1)
                at = i;
        QVERIFY(at >= 0);
        bool offered = false;
        ModalCloser closer([&](QWidget *w) {
            QMenu *m = qobject_cast<QMenu *>(w);
            if (m == nullptr)
                return false;
            offered = m->findChild<QMenu *>("cueStackMode") != nullptr;
            QAction *a = m->findChild<QAction *>("stCueMode3");
            m->close();
            if (a != nullptr)
                a->trigger();
            return true;
        });
        QVERIFY(stack.showMenu(at, -1, QPoint(10, 10)));
        QVERIFY(offered);
        QCOMPARE(st->cue(c1)->mode, CueMode::CueOnly);
        QVERIFY(!onStage(1));
    }
    view.hide();
}

/* A real show (read only) with cues skipped: the tree, and the skipped
   cue's row tooltip as text beside it. */
void ShowTreeView_Test::pictureOfSkippedCues()
{
    const QString path = qEnvironmentVariable("QLC_SKIPCUE_SHOW");
    const QString shot = qEnvironmentVariable("QLC_SKIPCUE_SHOT");
    if (path.isEmpty() || shot.isEmpty())
        QSKIP("set QLC_SKIPCUE_SHOW and QLC_SKIPCUE_SHOT to picture a show with cues skipped");

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&file);
    bool loaded = false;
    while (!r.atEnd() && !loaded)
        if (r.readNextStartElement() && r.name() == QLatin1String("Engine"))
            loaded = m_doc->loadXML(r, false);
    QVERIFY(loaded);
    ShowTreeController *st = m_doc->showTree();
    auto longest = [st]() {
        const CueList *list = nullptr;
        for (const Production &p : st->productions())
            for (const CueList &l : p.lists)
                if (!l.looks && !l.isSubCues() && (list == nullptr || l.cues.count() > list->cues.count()))
                    list = &l;
        return list;
    };
    const CueList *list = longest();
    if (list == nullptr || list->cues.count() < 6)
    {
        // Too short a tree: the show's chaser (QLC_SKIPCUE_CHASER, else
        // "Full Show") imported and made Tracking, as Convert would.
        for (Function *f : m_doc->functions())
            if (f->type() == Function::ChaserType && !st->isGenerated(f->id())
                && f->name() == qEnvironmentVariable("QLC_SKIPCUE_CHASER", "Full Show"))
            {
                const ShowTreeController::ImportReport rep = st->importChaser(f->id());
                ShowTreeController::ConvertPlan plan = st->planConvertToTracking(rep.list);
                if (plan.ok)
                    st->convertToTracking(rep.list, &plan);
                else
                    st->setListMode(rep.list, ListMode::Tracking);
                break;
            }
        list = longest();
    }
    QVERIFY(list != nullptr && list->cues.count() >= 6);
    const quint32 listId = list->id;
    const quint32 one = list->cues.at(1).id, two = list->cues.at(2).id;
    const quint32 three = list->cues.at(3).id, four = list->cues.at(4).id;
    QVERIFY(st->setCuesSkipped({ two }, true));
    QVERIFY(st->setCuesSkipped({ four }, true));
    list = st->cueList(listId);

    QSettings().remove(QStringLiteral("showtree/splitter2"));
    QSettings().remove(QStringLiteral("showtree/badgeColumn2"));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 760);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->collapseAll();
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() != ShowTreeView::CueNode)
            (*it)->setExpanded(true);
    cueRow(view.tree(), two)->setExpanded(true);
    view.selectNode(one);
    QTest::qWait(50);
    QVERIFY(view.grab().save(shot));
    QVERIFY(view.tree()->grab().save(QString(shot).replace(".png", "-tree.png")));
    view.selectNode(two);
    QTest::qWait(50);
    QVERIFY(view.grab().save(QString(shot).replace(".png", "-cue.png")));
    QFile tip(QString(shot).replace(".png", "-tooltip.txt"));
    QVERIFY(tip.open(QIODevice::WriteOnly));
    tip.write(cueRow(view.tree(), two)->toolTip(0).toUtf8());
    tip.write("\n\n---- next cue receives, from the cue before ----\n");
    tip.write(view.nextCueText(one).toUtf8());
    tip.write("\n");
    tip.write(view.nextCueText(three).toUtf8());
    view.hide();
}

/****************************************************************************
 * W0: seam fixes
 ****************************************************************************/

namespace
{
/* An old show's shape: a raw scene in two steps, an EFX beside it in one,
   a scene of groups and palettes in the other. */
Chaser *oldShow(Doc *doc, quint32 towers, quint32 full, Scene **hazeOut, EFX **efxOut)
{
    Scene *haze = new Scene(doc);
    haze->setName("Haze");
    haze->setValue(0, 0, 90);
    doc->addFunction(haze);
    EFX *efx = new EFX(doc);
    efx->setName("SC Circle 1");
    doc->addFunction(efx);
    Scene *tw = new Scene(doc);
    tw->setName("Towers-Full");
    tw->addFixtureGroup(towers);
    tw->addPalette(full);
    doc->addFunction(tw);
    Collection *one = new Collection(doc);
    one->setName("0.0.1-Open");
    doc->addFunction(one);
    one->addFunction(haze->id());
    one->addFunction(efx->id());
    Collection *two = new Collection(doc);
    two->setName("0.0.2-Towers");
    doc->addFunction(two);
    two->addFunction(haze->id());
    two->addFunction(tw->id());
    Chaser *chaser = new Chaser(doc);
    chaser->setName("Full Show");
    chaser->setDurationMode(Chaser::PerStep);
    doc->addFunction(chaser);
    chaser->addStep(ChaserStep(one->id(), 0, Function::infiniteSpeed(), 0));
    chaser->addStep(ChaserStep(two->id(), 0, Function::infiniteSpeed(), 0));
    *hazeOut = haze;
    *efxOut = efx;
    return chaser;
}

QTreeWidgetItem *layerRow(QTreeWidget *tree, const QString &text)
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
            && (*it)->text(0).contains(text))
            return *it;
    return nullptr;
}

QString w0Shot(const QString &name)
{
    const QString dir = qEnvironmentVariable("QLC_W0_SHOTS");
    return dir.isEmpty() ? QString() : dir + QLatin1Char('/') + name;
}
}

/* An opaque layer (a raw scene, an EFX, ...) opens its function in its own
   editor: from the row's menu, a double-click, and its page. A layer of
   groups and palettes doesn't (it is edited on the page). */
void ShowTreeView_Test::openAnOpaqueLayer()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), full, &haze, &efx);

    ShowTreeView view(nullptr, m_doc);
    QList<quint32> opened;
    view.setFunctionOpener([&opened](quint32 fid) {
        opened << fid;
        return true;
    });
    view.resize(1100, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.importChaser(chaser->id(), false);
    view.tree()->expandAll();

    QTreeWidgetItem *hazeRow = layerRow(view.tree(), "Haze");
    QTreeWidgetItem *efxRow = layerRow(view.tree(), "SC Circle 1");
    QTreeWidgetItem *towersRow = layerRow(view.tree(), "Towers");
    QVERIFY(hazeRow != nullptr && efxRow != nullptr && towersRow != nullptr);
    QCOMPARE(view.openableFunction(hazeRow), haze->id());
    QCOMPARE(view.openableFunction(efxRow), efx->id());
    QCOMPARE(view.openableFunction(towersRow), Function::invalidId());
    QCOMPARE(view.openableFunction(nullptr), Function::invalidId());

    // Double-click (W3): the layer in the Workbench, docked here -- the
    // EFX's own editor in its pane, ▣ Open loads it there.
    emit view.tree()->itemDoubleClicked(efxRow, 0);
    QVERIFY(view.isWorkbenchDocked());
    QCOMPARE(view.dockedWorkbench()->currentPage(), Workbench::FunctionPage);
    QVERIFY(opened.isEmpty());
    QVERIFY(view.closeWorkbench());
    efxRow = layerRow(view.tree(), "SC Circle 1");
    towersRow = layerRow(view.tree(), "Towers");
    emit view.tree()->itemDoubleClicked(towersRow, 0);
    QVERIFY(view.isWorkbenchDocked());
    QVERIFY(opened.isEmpty());
    QVERIFY(view.closeWorkbench());
    view.tree()->expandAll();
    hazeRow = layerRow(view.tree(), "Haze");
    efxRow = layerRow(view.tree(), "SC Circle 1");
    towersRow = layerRow(view.tree(), "Towers");

    // The row's menu: Open first.
    {
        QStringList actions;
        ModalCloser closer([&actions](QWidget *w) {
            QMenu *menu = qobject_cast<QMenu *>(w);
            if (menu == nullptr)
                return false;
            for (QAction *a : menu->actions())
                actions << a->objectName() + QLatin1Char('|') + a->text();
            for (QAction *a : menu->actions())
                if (a->objectName() == "stOpenFunction")
                {
                    menu->close();
                    a->trigger();
                    return true;
                }
            return false;
        });
        view.tree()->scrollToItem(hazeRow);
        const QPoint pos = view.tree()->visualItemRect(hazeRow).center();
        QVERIFY(QMetaObject::invokeMethod(&view, "slotTreeContextMenu", Q_ARG(QPoint, pos)));
        // The tree's own (+ Cue, ...) on top; the layer's own menu opens with it.
        const int sep = actions.indexOf(QString("|"));
        QVERIFY2(sep > 0 && actions.value(sep + 1) == QString("stOpenFunction|Open “Haze”…"),
                 qPrintable(actions.join(", ")));
        QCOMPARE(opened, QList<quint32>({ haze->id() }));
    }

    // The layer's page: Open, and where else it plays.
    const CueList *list = nullptr;
    for (const Production &p : m_doc->showTree()->productions())
        for (const CueList &l : p.lists)
            list = &l;
    QVERIFY(list != nullptr);
    const Cue &cue = list->cues.first();
    quint32 hazeLayer = invalidId();
    for (const Layer &l : cue.layers)
        if (l.target.function == haze->id())
            hazeLayer = l.id;
    QVERIFY(view.selectNode(hazeLayer, cue.id));
    QPushButton *open = view.findChild<QPushButton *>("stLayerOpen");
    QVERIFY(open != nullptr && open->isVisible());
    QCOMPARE(open->text(), QString("Open “Haze”"));
    QLabel *note = view.findChild<QLabel *>("stLayerOpenNote");
    QVERIFY(note != nullptr);
    // Set in 0.0.1 only: 0.0.2 tracks it in (the import's tracking reading).
    QVERIFY2(!note->text().contains("cue 0.0.2 Towers"), qPrintable(note->text()));
    QVERIFY2(note->text().contains("collection “0.0.1-Open”"), qPrintable(note->text()));
    QVERIFY(view.alsoIn(efx->id(), cue.id).contains("collection “0.0.1-Open”"));
    if (!w0Shot("layer-open.png").isEmpty())
        QVERIFY(view.grab().save(w0Shot("layer-open.png")));
    open->click();
    QCOMPARE(opened.last(), haze->id());

    // A layer of groups and palettes: no Open on its page.
    const Cue &two = list->cues.at(1);
    for (const Layer &l : two.layers)
        if (!l.target.isOpaque())
            QVERIFY(view.selectNode(l.id, two.id));
    QTest::qWait(10);
    QPushButton *gone = view.findChild<QPushButton *>("stLayerOpen");
    QVERIFY(gone == nullptr || !gone->isVisible());
    view.hide();
}

/* Open with no stand-in (board Q32, the Functions window retired): the
   Workbench -- the one docked in the tree when it is (↩ back to the cue),
   Build's otherwise; opening one from elsewhere brings the docked one home. */
void ShowTreeView_Test::openLandsInTheWorkbench()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), full, &haze, &efx);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1100, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.importChaser(chaser->id(), false);

    QVERIFY(!view.openFunction(haze->id()));        // no Build tab
    {
        ProgrammingManager build(nullptr, m_doc);
        QPointer<ProgrammingManager> guard(&build);
        view.setWorkbenchLender(
            [guard]() -> Workbench * { return guard.isNull() ? nullptr : guard->lendWorkbench(); },
            [guard](Workbench *wb) { if (!guard.isNull()) guard->returnWorkbench(wb); });

        // Nothing docked: Build's Workbench, with the function's own editor.
        QVERIFY(view.openFunction(efx->id()));
        QCOMPARE(build.workbench()->loadedFunction(), efx->id());
        QVERIFY(build.workbench()->findChild<EFXEditor *>() != nullptr);
        QVERIFY(!view.openFunction(Function::invalidId()));

        // Docked on a cue: it loads there, ↩ back to the cue.
        const CueList *list = nullptr;
        for (const Production &p : m_doc->showTree()->productions())
            for (const CueList &l : p.lists)
                list = &l;
        QVERIFY(list != nullptr);
        const quint32 cueId = list->cues.first().id;
        QVERIFY(view.openInWorkbench(cueId));
        QVERIFY(build.isWorkbenchLent());
        Workbench *bench = view.dockedWorkbench();
        QCOMPARE(bench, build.workbench());
        QVERIFY(view.openFunction(haze->id()));
        QCOMPARE(bench->loadedFunction(), haze->id());
        QVERIFY(bench->canGoBack());
        if (!w0Shot("open-in-docked-workbench.png").isEmpty())
            QVERIFY(view.grab().save(w0Shot("open-in-docked-workbench.png")));
        QVERIFY(bench->goBack());
        QVERIFY(qobject_cast<TreeCueStack *>(bench->stack()) != nullptr);

        // Opened from outside the tree: the Workbench goes home to Build.
        QVERIFY(ProgrammingManager::openFunction(efx->id()));
        QVERIFY(!view.isWorkbenchDocked());
        QVERIFY(!build.isWorkbenchLent());
        QCOMPARE(build.workbench()->loadedFunction(), efx->id());
        view.setWorkbenchLender(nullptr, nullptr);
    }
    view.hide();
}

/* Import chaser… shows a sheet: plays the same?, what each step became,
   what plays as it is and why -- and offers (ticked) to fire the list from
   what fires the chaser now: VC buttons, a VC Cue List, the main cue list
   and its cue-list number. One undo step with the import. */
void ShowTreeView_Test::theImportSheetReadsAndRepoints()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), full, &haze, &efx);
    chaser->setCueListNumber("3");
    m_doc->showControl()->setMainCueList(chaser->id());
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCButton *go = new VCButton(contents, m_doc);
    VirtualConsole::instance()->placeWidget(go, contents);
    go->setCaption("Show");
    go->setFunction(chaser->id());
    VCButton *other = new VCButton(contents, m_doc);
    VirtualConsole::instance()->placeWidget(other, contents);
    other->setCaption("Haze");
    other->setFunction(haze->id());
    VCCueList *cues = new VCCueList(contents, m_doc);
    VirtualConsole::instance()->placeWidget(cues, contents);
    cues->setCaption("Cues");
    cues->setChaser(chaser->id());

    ShowTreeView view(nullptr, m_doc);
    QString text;
    bool ticked = false;
    view.setSheetRunner([&](ImportSheet *sheet) {
        text = sheet->text();
        ticked = sheet->repointBox()->isChecked() && !sheet->repointBox()->isHidden();
        sheet->resize(680, 640);
        sheet->show();
        QVERIFY(QTest::qWaitForWindowExposed(sheet));
        if (!w0Shot("import-sheet.png").isEmpty())
            QVERIFY(sheet->grab().save(w0Shot("import-sheet.png")));
        sheet->findChild<QPushButton *>("stImportDone")->click();
    });
    view.importChaser(chaser->id());
    QVERIFY(ticked);
    for (const QString &want : { QString("Imported “Full Show”"), QString("Plays the same"),
                                 QString("0 channels differ"), QString("What each step became"),
                                 QString("Played as they are, and why"), QString("Haze: has channel values of its own (×2)"),
                                 QString("SC Circle 1"), QString("4 place(s)") })
        QVERIFY2(text.contains(want), qPrintable(want + " not in:\n" + text));

    ShowTreeController *st = m_doc->showTree();
    const CueList *list = nullptr;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            list = &l;
    QVERIFY(list != nullptr);
    const quint32 listChaser = list->chaser;
    Chaser *generated = qobject_cast<Chaser *>(m_doc->function(listChaser));
    QVERIFY(generated != nullptr);
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(other->function(), haze->id());          // not the chaser's: left alone
    QCOMPARE(cues->chaserID(), listChaser);
    QCOMPARE(m_doc->showControl()->mainCueList(), listChaser);
    QCOMPARE(generated->cueListNumber(), QString("3"));
    QCOMPARE(chaser->cueListNumber(), QString());

    // One undo step: all of it back on the chaser...
    QVERIFY(st->undo());
    QVERIFY(st->productions().isEmpty());
    QCOMPARE(go->function(), chaser->id());
    QCOMPARE(cues->chaserID(), chaser->id());
    QCOMPARE(m_doc->showControl()->mainCueList(), chaser->id());
    QCOMPARE(chaser->cueListNumber(), QString("3"));
    // ...and redone, on the list again.
    QVERIFY(st->redo());
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(cues->chaserID(), listChaser);
    QCOMPARE(m_doc->showControl()->mainCueList(), listChaser);
    QCOMPARE(qobject_cast<Chaser *>(m_doc->function(listChaser))->cueListNumber(), QString("3"));
    QCOMPARE(chaser->cueListNumber(), QString());
}

/* Unticked, the VC stays on the chaser; Undo import takes the import back;
   nothing firing the chaser: no offer. */
void ShowTreeView_Test::theImportSheetCanUndoOrLeaveVcAlone()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), full, &haze, &efx);
    ShowTreeController *st = m_doc->showTree();

    // Nothing fires it: no offer.
    {
        ShowTreeView view(nullptr, m_doc);
        bool offered = true;
        view.setSheetRunner([&offered](ImportSheet *sheet) {
            offered = !sheet->repointBox()->isHidden();
            QVERIFY(sheet->findChild<QLabel *>("stImportRepointNone") != nullptr);
            QVERIFY(!sheet->repoint());
            sheet->accept();
        });
        view.importChaser(chaser->id());
        QVERIFY(!offered);
        QCOMPARE(st->productions().count(), 1);
        QVERIFY(st->undo());
    }

    ScopedVc vc(m_doc);
    VCButton *go = new VCButton(VirtualConsole::instance()->contents(), m_doc);
    VirtualConsole::instance()->placeWidget(go, VirtualConsole::instance()->contents());
    go->setFunction(chaser->id());

    // Unticked.
    {
        ShowTreeView view(nullptr, m_doc);
        view.setSheetRunner([](ImportSheet *sheet) {
            sheet->repointBox()->setChecked(false);
            sheet->accept();
        });
        view.importChaser(chaser->id());
        QCOMPARE(st->productions().count(), 1);
        QCOMPARE(go->function(), chaser->id());
        QVERIFY(st->undo());
    }
    // Undo import.
    {
        ShowTreeView view(nullptr, m_doc);
        view.setSheetRunner([](ImportSheet *sheet) {
            sheet->findChild<QPushButton *>("stImportUndo")->click();
            QVERIFY(sheet->undoAsked());
            QVERIFY(!sheet->repoint());
        });
        view.importChaser(chaser->id());
        QVERIFY(st->productions().isEmpty());
        QCOMPARE(go->function(), chaser->id());
    }
}

/* Build's Send to Show Tree… on a chaser: the chaser row's right-click
   (Undo import here) and the Workbench's header button, which runs the
   Import in place through the sheet; "Done, show it in the Show Tree"
   goes to the new list's tab. What repeats from step to step (Haze) is
   set once and tracks (the sheet says so). */
void ShowTreeView_Test::sendToShowTreeFromBuild()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), full, &haze, &efx);
    ShowTreeController *st = m_doc->showTree();

    QTabWidget tabs;
    ProgrammingManager *mgr = new ProgrammingManager(&tabs, m_doc);
    ShowTreeView *view = new ShowTreeView(&tabs, m_doc);
    tabs.addTab(mgr, "Build");
    tabs.addTab(view, "Show Tree");
    tabs.resize(1400, 900);
    tabs.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tabs));
    QCOMPARE(tabs.currentWidget(), mgr);
    mgr->setSection(ProgrammingManager::ScenesSection);
    mgr->showFunction(chaser->id());

    // The chaser row's right-click: Send to Show Tree…, then Undo import.
    ProgrammingOutline *nav = nullptr;
    for (ProgrammingOutline *o : mgr->findChildren<ProgrammingOutline *>())
        if (o->mode() == ProgrammingOutline::Navigator)
            nav = o;
    QVERIFY(nav != nullptr);
    ProgrammingOutline::Row row;
    row.kind = ProgrammingOutline::FunctionRow;
    row.id = row.scene = chaser->id();
    QTreeWidgetItem *item = nav->itemFor(row);
    QVERIFY(item != nullptr);
    nav->scrollToItem(item);
    QStringList actions;
    bool closed = false;
    // The one door (Q76): Upgrade This Show… with just this chaser ticked
    // and nothing captured. Closed without upgrading, nothing changes.
    view->setConverterRunner([&](ShowConverter *dialog) {
        QCOMPARE(dialog->mode(), ShowConverter::Upgrade);
        QCOMPARE(dialog->chosen(), QList<quint32>({ chaser->id() }));
        QVERIFY(dialog->chosenScenes().isEmpty());
        closed = true;
    });
    QTimer driver;
    driver.setInterval(20);
    connect(&driver, &QTimer::timeout, this, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver.stop();
        for (QAction *a : menu->actions())
            actions << a->objectName();
        QAction *send = menu->findChild<QAction *>("ctxSendToShowTree");
        menu->close();
        if (send != nullptr && send->isEnabled())
            send->trigger();
    });
    driver.start();
    emit nav->customContextMenuRequested(nav->visualItemRect(item).center());
    QTRY_VERIFY(closed);
    QVERIFY2(actions.contains("ctxSendToShowTree"), qPrintable(actions.join(", ")));
    QVERIFY(st->productions().isEmpty());
    QCOMPARE(tabs.currentWidget(), mgr);

    // The Workbench's header button: upgraded, the Show Tree comes forward.
    mgr->showFunction(chaser->id());
    QToolButton *send = mgr->findChild<QToolButton *>("workbenchSendToTree");
    QVERIFY(send != nullptr);
    QVERIFY(send->isVisible());
    QString text;
    view->setConverterRunner([&](ShowConverter *dialog) {
        QCOMPARE(dialog->chosen(), QList<quint32>({ chaser->id() }));
        QVERIFY(dialog->inPlace());
        text = dialog->convert().join('\n');
    });
    send->click();
    for (const QString &want : { QString("0 channels differ") })
        QVERIFY2(text.contains(want), qPrintable(want + " not in:\n" + text));
    QCOMPARE(st->productions().count(), 1);
    const CueList *list = &st->productions().first().lists.first();
    QVERIFY(list->inPlace);
    QCOMPARE(list->mode, ListMode::Tracking);
    QVERIFY(chaser->path(true).startsWith("Imported/"));
    QCOMPARE(tabs.currentWidget(), view);
    // Sent: not offered again.
    QVERIFY(!st->whyNotSend(chaser->id()).isEmpty());
    QVERIFY(send->isHidden());
}

/****************************************************************************
 * W5: the bridge
 ****************************************************************************/

namespace
{
/** A looping strobe of raw scenes: an effect chaser. */
Chaser *strobe(Doc *doc)
{
    Scene *on = new Scene(doc);
    on->setName("Strobe on");
    on->setValue(3, 0, 255);
    doc->addFunction(on);
    Scene *off = new Scene(doc);
    off->setName("Strobe off");
    off->setValue(3, 0, 0);
    doc->addFunction(off);
    Chaser *c = new Chaser(doc);
    c->setName("Strobe");
    c->setRunOrder(Function::Loop);
    c->setDurationMode(Chaser::Common);
    c->setDuration(100);
    doc->addFunction(c);
    c->addStep(ChaserStep(on->id()));
    c->addStep(ChaserStep(off->id()));
    return c;
}
}

/* An old show (chasers, no tree) says so once, at the top of the tab; it
   never converts on its own, ✕ puts it away, and a tree hides it. */
void ShowTreeView_Test::anOldShowOpensWithABanner()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    strobe(m_doc);
    ShowTreeView view(nullptr, m_doc);
    view.updateBridgeBanner();
    QVERIFY(!view.bridgeBanner()->isHidden());
    const QString text = view.bridgeBanner()->findChild<QLabel *>("stBridgeText")->text();
    QVERIFY2(text.contains("1 chaser(s) that work like cue lists (Full Show)"), qPrintable(text));
    QVERIFY(!text.contains("Strobe"));
    QVERIFY(m_doc->showTree()->productions().isEmpty());     // nothing converted

    view.bridgeBanner()->findChild<QToolButton *>("stBridgeDismiss")->click();
    QVERIFY(view.bridgeBanner()->isHidden());
    emit m_doc->loaded();                                     // another show: asks again
    QVERIFY(!view.bridgeBanner()->isHidden());
    m_doc->showTree()->importChaser(chaser->id());            // a tree: never
    QVERIFY(view.bridgeBanner()->isHidden());
}

/* The converter: the cue list ticked with its plan and check, the effect
   chaser not offered; Convert imports in place -- originals filed, VC
   (buttons, Cue Lists, speed dials, clocks) and show control on the list
   -- one undo step a chaser. */
void ShowTreeView_Test::theConverterImportsCueListsInPlace()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    Chaser *fx = strobe(m_doc);
    m_doc->showControl()->setMainCueList(chaser->id());
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCButton *go = new VCButton(contents, m_doc);
    VirtualConsole::instance()->placeWidget(go, contents);
    go->setFunction(chaser->id());
    VCButton *flash = new VCButton(contents, m_doc);
    VirtualConsole::instance()->placeWidget(flash, contents);
    flash->setFunction(fx->id());
    VCSpeedDial *dial = new VCSpeedDial(contents, m_doc);
    VirtualConsole::instance()->placeWidget(dial, contents);
    dial->setCaption("Tempo");
    dial->setFunctions({ VCSpeedDialFunction(chaser->id()), VCSpeedDialFunction(fx->id()) });
    VCClock *clock = new VCClock(contents, m_doc);
    VirtualConsole::instance()->placeWidget(clock, contents);
    clock->setCaption("Doors");
    VCClockSchedule sch;
    sch.setFunction(chaser->id());
    sch.setTime(QDateTime(QDate(2026, 1, 1), QTime(19, 30)));
    clock->addSchedule(sch);

    ShowTreeView view(nullptr, m_doc);
    QString text;
    QStringList results;
    view.setConverterRunner([&](ShowConverter *c) {
        text = c->text();
        QCOMPARE(c->chosen(), QList<quint32>({ chaser->id() }));
        QVERIFY(c->inPlace());
        c->resize(900, 700);
        c->show();
        QVERIFY(QTest::qWaitForWindowExposed(c));
        if (!w0Shot("show-converter.png").isEmpty())
            QVERIFY(c->grab().save(w0Shot("show-converter.png")));
        results = c->convert();
        QVERIFY(c->chosen().isEmpty());          // Full Show is converted: no longer offered
    });
    view.openConverter();
    for (const QString &want : { QString("[x] Full Show | Cue list — waits for GO on 2 of 2"),
                                 QString("✓ 0 channels differ"), QString("Strobe | Effect — loops"),
                                 QString("stays a function"), QString("What each step became") })
        QVERIFY2(text.contains(want), qPrintable(want + " not in:\n" + text));
    QVERIFY2(results.join("\n").contains("original(s) filed under Imported/Full Show (originals)"),
             qPrintable(results.join("\n")));

    ShowTreeController *st = m_doc->showTree();
    QCOMPARE(st->productions().count(), 1);
    const CueList *list = &st->productions().first().lists.first();
    const quint32 listChaser = list->chaser;
    QVERIFY(list->inPlace);
    QCOMPARE(list->source, chaser->id());
    QCOMPARE(chaser->path(true), QString("Imported/Full Show (originals)"));
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(flash->function(), fx->id());
    QCOMPARE(dial->functions().at(0).functionId, listChaser);
    QCOMPARE(dial->functions().at(1).functionId, fx->id());
    QCOMPARE(clock->schedules().first().function(), listChaser);
    QCOMPARE(m_doc->showControl()->mainCueList(), listChaser);

    // One undo step: all of it back.
    QVERIFY(st->undo());
    QVERIFY(st->productions().isEmpty());
    QCOMPARE(chaser->path(true), QString());
    QCOMPARE(go->function(), chaser->id());
    QCOMPARE(dial->functions().at(0).functionId, chaser->id());
    QCOMPARE(clock->schedules().first().function(), chaser->id());
    QCOMPARE(m_doc->showControl()->mainCueList(), chaser->id());
    QVERIFY(st->redo());
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(dial->functions().at(0).functionId, listChaser);
}

/* Q141: an original Import in place keeps for Restore original, which the
   list doesn't play, opens view only under its own banner -- not "Made by
   the Show Tree" -- naming the cue to edit, with Show in Show Tree going
   there; a scene the list plays as it is opens to edit as ever; what the
   tree made keeps its words. The Functions tab, its tooltips, Build. */
void ShowTreeView_Test::originalsOpenViewOnlyElsewhere()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    Scene *tw = nullptr;
    for (Function *f : m_doc->functions())
        if (f->name() == "Towers-Full")
            tw = qobject_cast<Scene *>(f);
    QVERIFY(tw != nullptr);
    ShowTreeController *st = m_doc->showTree();
    const ShowTreeController::ImportReport rep = st->importInPlace(chaser->id());
    const CueList *list = st->cueList(rep.list);
    QVERIFY(list != nullptr && list->cues.count() == 2);
    quint32 cueId = invalidId();
    QCOMPARE(st->originalFor(tw->id(), &cueId), rep.list);
    QCOMPARE(cueId, list->cues[1].id);
    QCOMPARE(st->originalFor(haze->id()), invalidId());      // played as it is
    quint32 made = invalidId();
    const Collection *cue1 = qobject_cast<const Collection *>(m_doc->function(list->cues[1].collection));
    QVERIFY(cue1 != nullptr);
    for (quint32 fid : cue1->functions())
        if (st->isGenerated(fid) && qobject_cast<Scene *>(m_doc->function(fid)) != nullptr)
            made = fid;
    QVERIFY(made != invalidId());
    m_doc->function(made)->setVisible(true);                  // listed, as an Eos import's are
    const QString original = ShowTreeController::originalText();
    const QString locked = ShowTreeController::lockedText();
    const QString edit = QString("edit cue %1 there").arg(st->cueLabel(*list, 1));

    ShowTreeView view(nullptr, m_doc);
    {
        FunctionManager fm(nullptr, m_doc);
        FunctionsTreeWidget *ftree = fm.findChild<FunctionsTreeWidget *>();
        QVERIFY(ftree != nullptr);
        auto open = [&](Function *f) {
            QTreeWidgetItem *row = ftree->functionItem(f);
            if (row == nullptr)
                return static_cast<SceneEditor *>(nullptr);
            QMetaObject::invokeMethod(&fm, "slotTreeItemDoubleClicked", Q_ARG(QTreeWidgetItem *, row));
            // The editor before goes later: gone now.
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            return fm.findChild<SceneEditor *>();
        };

        // The original: greyed under its banner, which names the cue.
        QTreeWidgetItem *row = ftree->functionItem(tw);
        QVERIFY(row != nullptr);
        QVERIFY(row->toolTip(0).startsWith(original));
        QVERIFY(row->toolTip(0).contains(edit));
        QVERIFY(!row->toolTip(0).contains(locked));
        SceneEditor *ed = open(tw);
        QVERIFY(ed != nullptr);
        QVERIFY(!ed->isEnabled());
        QList<QLabel *> texts = fm.findChildren<QLabel *>("stLockedText");
        QCOMPARE(texts.count(), 1);
        QVERIFY(texts.first()->text().contains(original.toHtmlEscaped()));
        QVERIFY(texts.first()->text().contains(edit));
        QVERIFY(!texts.first()->text().contains(locked.toHtmlEscaped()));
        QVERIFY(fm.findChild<QPushButton *>("stLockedDetach") == nullptr);
        QPushButton *reveal = fm.findChild<QPushButton *>("stLockedReveal");
        QVERIFY(reveal != nullptr && reveal->isEnabled());
        reveal->click();
        QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
        QCOMPARE(view.currentId(), list->cues[1].id);

        // Its chaser too, naming the list.
        QMetaObject::invokeMethod(&fm, "slotTreeItemDoubleClicked",
                                  Q_ARG(QTreeWidgetItem *, ftree->functionItem(chaser)));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        ChaserEditor *ced = fm.findChild<ChaserEditor *>();
        QVERIFY(ced != nullptr && !ced->isEnabled());
        texts = fm.findChildren<QLabel *>("stLockedText");
        QCOMPARE(texts.count(), 1);
        QVERIFY(texts.first()->text().contains(original.toHtmlEscaped()));
        QVERIFY(texts.first()->text().contains("edit it there"));

        // Played as it is: the user's scene, to edit.
        row = ftree->functionItem(haze);
        QVERIFY(row != nullptr && !row->toolTip(0).contains(original) && !row->toolTip(0).contains(locked));
        ed = open(haze);
        QVERIFY(ed != nullptr && ed->isEnabled());

        // What the tree made: its own words.
        row = ftree->functionItem(m_doc->function(made));
        QVERIFY(row != nullptr && row->toolTip(0).startsWith(locked));
        ed = open(m_doc->function(made));
        QVERIFY(ed != nullptr && !ed->isEnabled());
        texts = fm.findChildren<QLabel *>("stLockedText");
        QCOMPARE(texts.count(), 1);
        QVERIFY(texts.first()->text().contains(locked.toHtmlEscaped()));
        QVERIFY(!texts.first()->text().contains(original.toHtmlEscaped()));
    }

    // Build: the Workbench says the same, greyed; Send to Show Tree too.
    {
        FunctionStack fs(m_doc, tw->id());
        QVERIFY(fs.readOnlyReason().startsWith(original));
        FunctionStack plain(m_doc, haze->id());
        QVERIFY(plain.readOnlyReason().isEmpty());
        FunctionStack gen(m_doc, made);
        QVERIFY(gen.readOnlyReason().startsWith("Made by the Show Tree"));

        ProgrammingManager pm(nullptr, m_doc);
        Workbench *wb = pm.workbench();
        wb->load(tw->id());
        QVERIFY(wb->m_lockedBanner != nullptr);
        QLabel *text = wb->m_lockedBanner->findChild<QLabel *>("stLockedText");
        QVERIFY(text != nullptr && text->text().contains(original.toHtmlEscaped()) && text->text().contains(edit));
        QVERIFY(!wb->m_page->isEnabled());
        // Refine edits what is loaded: not offered on an original.
        QVERIFY(wb->m_refineBtn->isHidden());
        QVERIFY(!wb->openRefine());
        wb->load(haze->id());
        QVERIFY(wb->m_lockedBanner == nullptr);
        QVERIFY(wb->m_page->isEnabled());
        QVERIFY(!wb->m_refineBtn->isHidden());
    }
    QVERIFY(st->whyNotSend(chaser->id()).startsWith("Upgraded already"));
}

/* Restore original: asks, then the list goes, the originals come back and
   what fired the list fires the chaser -- one undo step, both ways. */
void ShowTreeView_Test::restoreOriginalPointsVcBack()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCButton *go = new VCButton(contents, m_doc);
    VirtualConsole::instance()->placeWidget(go, contents);
    go->setFunction(chaser->id());
    VCCueList *cues = new VCCueList(contents, m_doc);
    VirtualConsole::instance()->placeWidget(cues, contents);
    cues->setChaser(chaser->id());

    ShowTreeView view(nullptr, m_doc);
    QStringList asked;
    view.setConfirm([&asked](const QString &title, const QString &text, const QString &) {
        asked << title + ": " + text;
        return true;
    });
    view.importInPlace(chaser->id());
    ShowTreeController *st = m_doc->showTree();
    const quint32 listId = st->productions().first().lists.first().id;
    const quint32 listChaser = st->cueList(listId)->chaser;
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(cues->chaserID(), listChaser);

    QVERIFY(view.restoreOriginal(listId));
    QVERIFY2(asked.join("\n").contains("Restore original: Restore “Full Show”?"), qPrintable(asked.join("\n")));
    QVERIFY(st->productions().isEmpty());
    QVERIFY(m_doc->function(listChaser) == nullptr);
    QCOMPARE(go->function(), chaser->id());
    QCOMPARE(cues->chaserID(), chaser->id());
    QCOMPARE(chaser->path(true), QString());

    QVERIFY(st->undo());                    // back in place
    QVERIFY(st->cueList(listId) != nullptr);
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(cues->chaserID(), listChaser);
    QCOMPARE(chaser->path(true), QString("Imported/Full Show (originals)"));
    QVERIFY(st->redo());                    // restored again
    QCOMPARE(go->function(), chaser->id());
    QCOMPARE(cues->chaserID(), chaser->id());
}

/* A ▣ raw scene's row: Capture into palettes… on its page and its menu;
   the plan asked, then the layers in every cue that plays it. */
void ShowTreeView_Test::captureFromTheOpaqueRow()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1100, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QString details;
    view.setConfirm([&details](const QString &, const QString &, const QString &d) {
        details = d;
        return true;
    });
    view.importChaser(chaser->id(), false);
    view.tree()->expandAll();
    QTreeWidgetItem *hazeRow = layerRow(view.tree(), "Haze");
    QVERIFY(hazeRow != nullptr);
    view.tree()->setCurrentItem(hazeRow);
    QPushButton *cap = view.findChild<QPushButton *>("stLayerCapture");
    QVERIFY(cap != nullptr);
    QVERIFY(cap->isEnabled());
    cap->click();
    QVERIFY2(details.contains("Dimmer"), qPrintable(details));
    QVERIFY2(details.contains("Where: Full Show 0.0.1 Open"), qPrintable(details));
    QVERIFY(!details.contains("0.0.2 Towers"));     // it tracks in there
    const CueList &list = m_doc->showTree()->productions().first().lists.first();
    for (const Cue &c : list.cues)
        for (const Layer &l : c.layers)
            QVERIFY(l.target.function != haze->id());
    QVERIFY(m_doc->function(haze->id()) != nullptr);          // kept
    QVERIFY(m_doc->showTree()->undo());
    view.tree()->expandAll();
    QVERIFY(layerRow(view.tree(), "Haze") != nullptr);
}

/* Upgrade this show in Operate, and no to "change the show's cues?": the
   window says what was not done, and nothing was. So with a scene captured
   into palettes, and with a production made. */
void ShowTreeView_Test::upgradeRefusedInOperateChangesNothing()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    int refused = 0;
    view.setConfirm([&](const QString &title, const QString &, const QString &) {
        if (title != QLatin1String("Operate"))
            return true;
        ++refused;
        return false;
    });
    QString said;
    view.setConverterRunner([&](ShowConverter *c) {
        c->setChosen(chaser->id(), true);
        said = c->convert().join(QLatin1Char('\n'));
    });
    auto things = [this]() {
        return QList<qsizetype>{ m_doc->functions().size(), m_doc->palettes().size(), m_doc->showTree()->productions().size() };
    };
    auto design = qScopeGuard([this]() { m_doc->setMode(Doc::Design); });

    const QList<qsizetype> before = things();
    m_doc->setMode(Doc::Operate);
    QVERIFY(view.openUpgrade().isEmpty());
    QCOMPARE(refused, 1);
    QVERIFY2(said.contains(ShowTreeController::operateEditsRefused()), qPrintable(said));
    QCOMPARE(things(), before);
    QVERIFY(!st->canUndo());
    QCoreApplication::processEvents();              // the no holds for one click
    QCOMPARE(ShowTreeByHand(st)->addProduction("Spring"), invalidId());
    QCOMPARE(refused, 2);

    m_doc->setMode(Doc::Design);
    QCOMPARE(view.openUpgrade().size(), 1);
    const QList<qsizetype> upgraded = things();
    const quint64 last = st->undoStamp();
    ShowTreeController::CapturePlan plan;
    m_doc->setMode(Doc::Operate);
    QCoreApplication::processEvents();
    QVERIFY(!ShowTreeByHand(st)->captureIntoPalettes(haze->id(), &plan));
    QCOMPARE(refused, 3);
    QCOMPARE(plan.why, ShowTreeController::operateEditsRefused());
    QCOMPARE(things(), upgraded);
    QCOMPARE(st->undoStamp(), last);
}

/* Upgrade this show (§3.7, the File menu and the banner): every chaser and
   collection with its plan, raw scenes offered for Capture into palettes
   once their list is ticked; Upgrade is one undo step; Restore original
   from the same dialog. */
void ShowTreeView_Test::upgradeThisShow()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    Chaser *fx = strobe(m_doc);
    Collection *loose = new Collection(m_doc);
    loose->setName("Busk Haze");
    m_doc->addFunction(loose);
    loose->addFunction(haze->id());
    ScopedVc vc(m_doc);
    VCFrame *contents = VirtualConsole::instance()->contents();
    VCButton *go = new VCButton(contents, m_doc);
    VirtualConsole::instance()->placeWidget(go, contents);
    go->setFunction(chaser->id());
    ShowTreeController *st = m_doc->showTree();

    ShowTreeView view(nullptr, m_doc);
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });
    view.updateBridgeBanner();
    QPushButton *bannerButton = view.bridgeBanner()->findChild<QPushButton *>("stBridgeUpgrade");
    QVERIFY(bannerButton != nullptr);
    QCOMPARE(bannerButton->text(), QString("Upgrade This Show…"));

    QString planText, untickedText, afterText;
    QStringList results;
    quint32 listId = ShowTree::invalidId();
    int opened = 0;
    view.setConverterRunner([&](ShowConverter *c) {
        ++opened;
        QCOMPARE(c->mode(), ShowConverter::Upgrade);
        QCOMPARE(c->windowTitle(), QString("Upgrade this show"));
        QCOMPARE(c->chosen(), QList<quint32>({ chaser->id() }));
        QVERIFY(c->chosenScenes().isEmpty());        // capture is never ticked for you
        QVERIFY(st->productions().isEmpty());        // nothing changed by opening it
        // Haze is offered: Full Show's list would play it raw.
        bool hazeOffered = false;
        for (const ShowConverter::CaptureRow &r : c->captureRows())
            if (r.scene == haze->id())
                hazeOffered = !r.plan.layers.isEmpty() && r.chasers.contains(chaser->id()) && !r.inTree;
        QVERIFY(hazeOffered);
        c->setChosen(chaser->id(), false);
        untickedText = c->text();
        c->setChosen(chaser->id(), true);
        c->setCaptureChosen(haze->id(), true);
        QCOMPARE(c->chosenScenes(), QList<quint32>({ haze->id() }));
        planText = c->text();
        c->resize(1000, 720);
        c->show();
        QVERIFY(QTest::qWaitForWindowExposed(c));
        if (!w0Shot("upgrade-show.png").isEmpty())
        {
            QVERIFY(c->grab().save(w0Shot("upgrade-show.png")));
            c->pages()->setCurrentIndex(1);
            QVERIFY(c->grab().save(w0Shot("upgrade-capture.png")));
            c->pages()->setCurrentIndex(0);
        }
        results = c->convert();
        afterText = c->text();
        QVERIFY(c->chosen().isEmpty());
        QCOMPARE(c->convertedLists().count(), 1);
        listId = c->convertedLists().first();
        if (!w0Shot("upgrade-done.png").isEmpty())
            QVERIFY(c->grab().save(w0Shot("upgrade-done.png")));
    });
    bannerButton->click();
    QCOMPARE(opened, 1);

    for (const QString &want : { QString("[x] Full Show | Cue list — waits for GO on 2 of 2"),
                                 QString("cue list: 2 cue(s)"), QString("✓ 0 channels differ"),
                                 QString("Strobe | Effect — loops"), QString("kept as a function"),
                                 QString("0.0.1-Open | Collection — 2 function(s) | read into the cues of Full Show"),
                                 QString("Busk Haze | Collection — 1 function(s) | leave alone: plays as it is"),
                                 QString("[x] Haze | Full Show (once converted)") })
        QVERIFY2(planText.contains(want), qPrintable(want + " not in:\n" + planText));
    for (const QString &want : { QString("[ ] Full Show"), QString("leave alone: plays as it is"),
                                 QString("( ) Haze") })
        QVERIFY2(untickedText.contains(want), qPrintable(want + " not in:\n" + untickedText));
    const QString all = results.join("\n");
    QVERIFY2(all.contains("Full Show: a cue list of 2 cue(s); plays the same (0 channels differ)."), qPrintable(all));
    // Haze is set in 0.0.1 and tracks into 0.0.2 (the import's tracking
    // reading): captured where it is set, the capture tracks in with it.
    QVERIFY2(all.contains("Haze: captured into palettes in 1 cue(s), 0 channels differ."), qPrintable(all));
    QVERIFY2(afterText.contains("Full Show | Upgraded already: cue list Full Show (Restore original puts the "
                                "chaser back). | [Restore Original…]"), qPrintable(afterText));
    QVERIFY2(afterText.contains("takes the whole upgrade back as one step"), qPrintable(afterText));

    const CueList *list = st->cueList(listId);
    QVERIFY(list != nullptr && list->inPlace);
    const quint32 listChaser = list->chaser;
    QCOMPARE(go->function(), listChaser);
    for (const Cue &c : list->cues)
        for (const Layer &l : c.layers)
            QVERIFY(l.target.function != haze->id());          // captured
    QCOMPARE(fx->path(true), QString());                       // the effect left as it is
    QCOMPARE(loose->path(true), QString());

    // One undo step for the lot, both ways.
    QCOMPARE(st->undoText(), QString("Upgrade this show"));
    QVERIFY(st->undo());
    QVERIFY(st->productions().isEmpty());
    QVERIFY(!st->canUndo());
    QCOMPARE(go->function(), chaser->id());
    QCOMPARE(chaser->path(true), QString());
    QVERIFY(st->redo());
    QCOMPARE(go->function(), listChaser);
    QCOMPARE(chaser->path(true), QString("Imported/Full Show (originals)"));

    // Restore original from the same dialog (File ▸ Upgrade this show…).
    bool restored = false;
    view.setConverterRunner([&](ShowConverter *c) {
        QCOMPARE(c->convertedLists(), QList<quint32>({ listId }));
        restored = c->restore(listId);
        QVERIFY(c->convertedLists().isEmpty());
        QCOMPARE(c->chosen(), QList<quint32>({ chaser->id() }));   // offered again
    });
    view.openUpgrade();
    QVERIFY(restored);
    QVERIFY(st->productions().isEmpty());
    QCOMPARE(go->function(), chaser->id());
    QCOMPARE(chaser->path(true), QString());
    QVERIFY(st->undo());                                       // the restore
    QCOMPARE(go->function(), listChaser);
    QVERIFY(st->undo());                                       // the upgrade
    QVERIFY(st->productions().isEmpty());
    QCOMPARE(go->function(), chaser->id());
}

/* Upgrade This Show… on a show upgraded already (PMS Stage, 2026-10-24):
   File ▸ Upgrade This Show… still opens, the upgraded chaser greyed with
   why and Restore original… on its row, the Show Tree's own chaser counted,
   not listed, and "nothing left to upgrade" said. The header's button stays
   hidden (Q90). */
void ShowTreeView_Test::upgradeListsWhatIsUpgradedAlready()
{
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    int asked = 0;
    view.setConfirm([&asked](const QString &, const QString &, const QString &) {
        ++asked;
        return true;
    });

    // A show with no chaser at all: it opens and says so.
    QString emptyNote;
    int opened = 0;
    view.setConverterRunner([&](ShowConverter *c) {
        ++opened;
        emptyNote = c->note();
        QVERIFY(!c->convertButton()->isEnabled());
    });
    view.openUpgrade();
    QCOMPARE(opened, 1);
    QCOMPARE(emptyNote, QString("Nothing to upgrade: no chaser of this show works as a cue list."));

    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = nullptr;
    EFX *efx = nullptr;
    Chaser *chaser = oldShow(m_doc, towers->id(), dimmer(255, "Full"), &haze, &efx);
    view.setConverterRunner([&](ShowConverter *c) {
        QCOMPARE(c->chosen(), QList<quint32>({ chaser->id() }));
        QVERIFY(c->note().isEmpty());              // something to upgrade: nothing to say
        c->convert();
    });
    view.openUpgrade();
    const quint32 listId = st->importedInto(chaser->id());
    QVERIFY(listId != ShowTree::invalidId());
    const quint32 listChaser = st->cueList(listId)->chaser;
    QVERIFY(st->isGenerated(listChaser));
    QVERIFY(st->convertibleChasers().isEmpty());
    QCOMPARE(st->whyNotSend(listChaser),
             QString("Made by the Show Tree: it plays the cue list %1.").arg(chaser->name()));

    // The header's button: hidden, nothing to convert (Q90).
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.updateBridgeBanner();
    QToolButton *header = view.findChild<QToolButton *>("stUpgradeShow");
    QVERIFY(header != nullptr);
    QTRY_VERIFY(!header->isVisible());

    // The dialog (as File ▸ Upgrade This Show… opens it): greyed, why, the
    // row's Restore original…
    QString text;
    bool restoredInDialog = false;
    view.setConverterRunner([&](ShowConverter *c) {
        ++opened;
        text = c->text();
        QVERIFY(c->chosen().isEmpty());
        QVERIFY(!c->convertButton()->isEnabled());
        QCOMPARE(c->convertedLists(), QList<quint32>({ listId }));
        QPushButton *restore = c->restoreButton(listId);
        QVERIFY(restore != nullptr);
        QVERIFY(restore->isEnabled());
        QCOMPARE(restore->text(), QString("Restore Original…"));
        c->resize(900, 600);
        c->show();
        QVERIFY(QTest::qWaitForWindowExposed(c));
        if (!w0Shot("upgrade-nothing-left.png").isEmpty())
            QVERIFY(c->grab().save(w0Shot("upgrade-nothing-left.png")));
        restore->click();                           // queued: the table is rebuilt
        QTRY_VERIFY(c->convertedLists().isEmpty());
        restoredInDialog = true;
        QCOMPARE(c->chosen(), QList<quint32>({ chaser->id() }));   // offered again
        QVERIFY(c->note().isEmpty());
        QVERIFY(c->convertButton()->isEnabled());
        c->hide();
    });
    view.openUpgrade();
    QCOMPARE(opened, 2);
    const QString name = chaser->name();
    for (const QString &want : { QString("    %1 | Upgraded already: cue list %1 (Restore original puts the chaser "
                                         "back). | [Restore Original…]").arg(name),
                                 QString("Nothing left to upgrade: every cue-list chaser of this show is a Show "
                                         "Tree cue list already. Restore Original… on its row puts one back."),
                                 QString("1 chaser(s) belong to the Show Tree's own cue lists, and aren't listed.") })
        QVERIFY2(text.contains(want), qPrintable(want + " not in:\n" + text));
    // The Show Tree's own chaser (the same name) isn't a row.
    QVERIFY2(text.count("    " + name + " | ") == 1 && !text.contains("] " + name + " | "), qPrintable(text));

    // Restore original, as it always does: asked, done, one undo step.
    QVERIFY(restoredInDialog);
    QCOMPARE(asked, 1);
    QVERIFY(st->productions().isEmpty());
    QCOMPARE(chaser->path(true), QString());
    QVERIFY(st->undo());
    QCOMPARE(st->importedInto(chaser->id()), listId);
}

/* Library group rows, right-click (2026-10-22): Select all similar -- the
   groups like these selected, ready for Make set (offered right after) --
   and Move to folder ▸ / New Folder…, the Fixture Manager's own rules. */
void ShowTreeView_Test::libraryGroupToolsSelectSimilarAndMove()
{
    FixtureGroup *sl = group("SL", 0, 2);
    FixtureGroup *sr = group("SR", 2, 2);
    FixtureGroup *mid = group("Mid", 4, 1);
    sl->setPath("Towers");
    sr->setPath("Towers");
    mid->setPath("Towers");
    FixtureGroup *other = group("Other", 4, 2);   // alike, but not in Towers
    ShowTreeController *st = m_doc->showTree();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    auto selectedGroups = [lib]() {
        QSet<quint32> out;
        for (QTreeWidgetItem *it : lib->selectedItems())
            if (it->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup)
                out.insert(it->data(0, ShowTreeView::IdRole).toUInt());
        return out;
    };
    QTreeWidgetItem *a = rowOf(lib, ShowTreeView::LibGroup, sl->id());
    QVERIFY(a != nullptr);
    lib->clearSelection();
    for (QTreeWidgetItem *p = a->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    lib->scrollToItem(a);
    a->setSelected(true);

    // Through the menu: Select all similar, a group from them, then
    // Move to folder.
    QStringList names;
    QTimer driver;
    driver.setInterval(20);
    connect(&driver, &QTimer::timeout, this, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver.stop();
        for (QAction *act : menu->actions())
            if (!act->isSeparator())
                names << (act->menu() != nullptr ? act->menu()->objectName() : act->objectName());
        QAction *similar = menu->findChild<QAction *>("selectAllSimilar");
        menu->close();
        if (similar != nullptr)
            similar->trigger();
    });
    driver.start();
    emit lib->customContextMenuRequested(lib->visualItemRect(a).center());
    QTRY_VERIFY(!driver.isActive());
    // No Make Set…: a set is a fixture group now (Fixture Group “SL” ▸).
    QVERIFY2(!names.contains("stMakeSet") && names.contains("ctxGroupItself") && names.contains("ctxSelect"),
             qPrintable(names.join(", ")));
    // Output Rules… for the groups' members (relays, house lights).
    QVERIFY2(names.contains("outputRulesAction"), qPrintable(names.join(", ")));
    QTRY_COMPARE(selectedGroups(), QSet<quint32>({ sl->id(), sr->id() }));
    QVERIFY(view.findChild<QLabel *>("stDropHint")->text().contains("New Fixture Group"));
    QVERIFY(!selectedGroups().contains(mid->id()) && !selectedGroups().contains(other->id()));

    // ...and the set from them.
    const quint32 towers = st->addGroupSet("Towers", view.selectedLibraryGroups());
    QVERIFY(towers != invalidId());
    QCOMPARE(QSet<quint32>(st->groupSet(towers)->groups.begin(), st->groupSet(towers)->groups.end()),
             QSet<quint32>({ sl->id(), sr->id() }));

    // Move to folder ▸ New Folder…: inside the one they are in, still selected.
    QTest::qWait(50);   // the Library reloads with the new set
    lib->clearSelection();
    rowOf(lib, ShowTreeView::LibGroup, sl->id())->setSelected(true);
    rowOf(lib, ShowTreeView::LibGroup, sr->id())->setSelected(true);
    QTreeWidgetItem *b = rowOf(lib, ShowTreeView::LibGroup, sr->id());
    for (QTreeWidgetItem *p = b->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    lib->scrollToItem(b);
    QStringList folders;
    std::unique_ptr<ModalCloser> closer;   // the New Folder… name, once the menu is gone
    QTimer driver2;
    driver2.setInterval(20);
    connect(&driver2, &QTimer::timeout, this, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver2.stop();
        QMenu *move = menu->findChild<QMenu *>("ctxMoveToFolder");
        QAction *nf = move == nullptr ? nullptr : move->findChild<QAction *>("newGroupFolder");
        if (move != nullptr)
            for (QAction *act : move->actions())
                folders << act->text().trimmed();
        menu->close();
        closer.reset(new ModalCloser([](QWidget *w) {
            QInputDialog *d = qobject_cast<QInputDialog *>(w);
            if (d == nullptr)
                return false;
            d->setTextValue("Pair");
            d->accept();
            return true;
        }));
        if (nf != nullptr)
            nf->trigger();
    });
    driver2.start();
    emit lib->customContextMenuRequested(lib->visualItemRect(b).center());
    QTRY_VERIFY2(sl->path() == QString("Towers/Pair"), qPrintable(sl->path() + " / " + folders.join(", ")));
    QCOMPARE(sr->path(), QString("Towers/Pair"));
    QCOMPARE(mid->path(), QString("Towers"));
    QVERIFY2(folders.contains("Towers") && folders.contains("Fixture Groups (no folder)"),
             qPrintable(folders.join(", ")));
    QCOMPARE(selectedGroups(), QSet<quint32>({ sl->id(), sr->id() }));
    QTreeWidgetItem *moved = rowOf(lib, ShowTreeView::LibGroup, sl->id());
    QCOMPARE(moved->parent()->text(0), QString("Pair"));
    QCOMPARE(moved->parent()->parent()->text(0), QString("Towers"));

    // The API, to no folder: they go to the Groups heading.
    QCOMPARE(view.moveLibraryGroupsToFolder(QString()), 2);
    QCOMPARE(sl->path(), QString());
    QCOMPARE(selectedGroups(), QSet<quint32>({ sl->id(), sr->id() }));
    QCOMPARE(view.moveLibraryGroupsToFolder(QString()), 0);
}

/* The same on DanceHysteria-0.6 (a copy): DS1t's like, all the truss
   tops, made a set and filed together. Skipped when the show is not here. */
void ShowTreeView_Test::libraryGroupToolsOnARealShow()
{
    QString show = qEnvironmentVariable("QLC_SHOWTREE_DH_SHOW");
    if (show.isEmpty())
        show = QString::fromUtf8(QLC_SHOWTREE_DH_SHOW);
    if (!QFileInfo::exists(show))
        QSKIP("DanceHysteria-0.6 is not here (set QLC_SHOWTREE_DH_SHOW)");
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("show.qlcc"));
    QVERIFY(QFile::copy(show, copy));
    delete m_doc;
    m_doc = new Doc(this);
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
    FixtureGroup *ds1t = nullptr;
    for (FixtureGroup *g : m_doc->fixtureGroups())
        if (g->name() == "DS1t")
            ds1t = g;
    QVERIFY(ds1t != nullptr);
    const QList<quint32> tops = FixtureManager::similarGroups(m_doc, { ds1t->id() });
    QVERIFY(tops.size() >= 4);

    ShowTreeView view(nullptr, m_doc);
    QTreeWidget *lib = view.library();
    QTreeWidgetItem *row = rowOf(lib, ShowTreeView::LibGroup, ds1t->id());
    QVERIFY(row != nullptr);
    lib->clearSelection();
    row->setSelected(true);
    // Select ▸ All Similar Groups, as a right-click offers it.
    auto pickSimilar = [&view, lib]() {
        QMenu menu;
        view.fillLibraryMenu(&menu, lib->selectedItems().first());
        QAction *similar = menu.findChild<QAction *>("selectAllSimilar");
        if (similar != nullptr)
            similar->trigger();
        return int(view.selectedLibraryGroups().size());
    };
    QCOMPARE(pickSimilar(), int(tops.size()));
    const quint32 set = m_doc->showTree()->addGroupSet("Truss tops", view.selectedLibraryGroups());
    QVERIFY(set != invalidId());
    QCOMPARE(QSet<quint32>(m_doc->showTree()->groupSet(set)->groups.begin(),
                           m_doc->showTree()->groupSet(set)->groups.end()),
             QSet<quint32>(tops.begin(), tops.end()));
    // Made, the Library reloads: select them again to file them.
    QTest::qWait(50);
    row = rowOf(lib, ShowTreeView::LibGroup, ds1t->id());
    lib->clearSelection();
    row->setSelected(true);
    QCOMPARE(pickSimilar(), int(tops.size()));
    QCOMPARE(view.moveLibraryGroupsToFolder("Truss tops"), int(tops.size()));
    for (quint32 gid : tops)
        QCOMPARE(m_doc->fixtureGroup(gid)->path(), QString("Truss tops"));
    QCOMPARE(pickSimilar(), int(tops.size()));   // alike still
}

void ShowTreeView_Test::cuesAtATimecodeAreSetOnTheCueAndListPages()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 2; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();

    // The list's page: Follow timecode.
    QVERIFY(view.selectNode(list));
    QCheckBox *follow = view.findChild<QCheckBox *>("stListFollowTimecode");
    QVERIFY(follow != nullptr && follow->isVisibleTo(&view));
    QVERIFY(!follow->isChecked());
    follow->setChecked(true);
    QVERIFY(st->cueList(list)->followTimecode);
    QVERIFY(st->undo());
    QVERIFY(!st->cueList(list)->followTimecode);

    // The cue's page: the time, typed; a bad one refused; cleared.
    QVERIFY(view.selectNode(c[1]));
    QLineEdit *tc = view.findChild<QLineEdit *>("stCueTimecode");
    QVERIFY(clickCueTabOf(&view, tc));
    QVERIFY(tc != nullptr && tc->isVisibleTo(&view));
    QVERIFY(tc->text().isEmpty());
    tc->setText("00:01:23:10");
    QMetaObject::invokeMethod(tc, "editingFinished");
    QCOMPARE(TimecodeCues::format(st->cue(c[1])->timecode, 30), QString("00:01:23:10"));
    tc->setText("nonsense");
    QMetaObject::invokeMethod(tc, "editingFinished");
    QCOMPARE(TimecodeCues::format(st->cue(c[1])->timecode, 30), QString("00:01:23:10"));   // unchanged
    tc->setText(QString());
    QMetaObject::invokeMethod(tc, "editingFinished");
    QCOMPARE(st->cue(c[1])->timecode, -1);

    // Learn stamps the timecode coming in now.
    QPushButton *learn = view.findChild<QPushButton *>("stCueTimecodeLearn");
    QVERIFY(learn != nullptr && !learn->isEnabled());           // none coming in
    m_doc->timecodeSource()->updateTimeCode(0, 5000, 30);
    QVERIFY(view.selectNode(c[0]));
    QVERIFY(view.selectNode(c[1]));
    QVERIFY(learn->isEnabled());
    learn->click();
    QCOMPARE(st->cue(c[1])->timecode, 5000);
}

/* The Show timeline on the pages: the list's Timecode from (shown once it
   follows timecode), a cue's Timeline row (Play / Stop / Jump to marker,
   which Show, where -- one undo step each, and said on the page when it
   can't), and Learn taking the playhead. */
void ShowTreeView_Test::theShowTimelineIsPickedOnTheListAndCuePages()
{
    ShowTreeController *st = m_doc->showTree();
    Show *show = new Show(m_doc);
    show->setName("Main");
    show->setConfiguredDuration(120000);
    show->setMarker(5000, 60000, "Song 1");
    m_doc->addFunction(show);
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 2; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();

    // The list page: Timecode from only once it follows timecode.
    QVERIFY(view.selectNode(list));
    QComboBox *from = view.findChild<QComboBox *>("stListTimecodeFrom");
    QVERIFY(from != nullptr);
    QVERIFY(!from->isVisibleTo(&view));
    view.findChild<QCheckBox *>("stListFollowTimecode")->setChecked(true);
    QVERIFY(view.selectNode(c[0]));
    QVERIFY(view.selectNode(list));
    QVERIFY(from->isVisibleTo(&view));
    QCOMPARE(from->currentIndex(), 0);
    from->setCurrentIndex(1);
    emit from->activated(1);
    QCOMPARE(int(st->cueList(list)->timecodeClock), int(TimecodeClock::Timeline));
    QVERIFY(st->undo());
    QCOMPARE(int(st->cueList(list)->timecodeClock), int(TimecodeClock::Incoming));
    QVERIFY(st->setListTimecodeClock(list, TimecodeClock::Timeline));

    // The cue page: Play timeline from Song 1, one step; a place that isn't there said.
    QVERIFY(view.selectNode(c[1]));
    QComboBox *action = view.findChild<QComboBox *>("stCueTimeline");
    QComboBox *at = view.findChild<QComboBox *>("stCueTimelineAt");
    QLabel *note = view.findChild<QLabel *>("stCueTimelineNote");
    QVERIFY(action != nullptr && at != nullptr && note != nullptr);
    QVERIFY(clickCueTabOf(&view, action));
    QVERIFY(action->isVisibleTo(&view));
    QVERIFY(!at->isVisibleTo(&view));                   // Nothing: no place to pick
    action->setCurrentIndex(action->findData(int(TimelineAction::Play)));
    emit action->activated(action->currentIndex());
    QCOMPARE(int(st->cue(c[1])->timelineAction), int(TimelineAction::Play));
    QVERIFY(at->isVisibleTo(&view));
    QVERIFY(at->findText("Song 1") >= 0);               // the Show's markers offered
    at->setEditText("Song 1");
    emit at->activated(0);
    QCOMPARE(st->cue(c[1])->timelineAt, QString("Song 1"));
    QVERIFY2(note->text().contains("Song 1") && note->text().contains("0:05"), qPrintable(note->text()));
    at->setEditText("Bridge");
    emit at->activated(0);
    QVERIFY2(note->isVisibleTo(&view) && note->text().startsWith("Can't play"), qPrintable(note->text()));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c[1])->timelineAt, QString("Song 1"));
    action->setCurrentIndex(action->findData(int(TimelineAction::Stop)));
    emit action->activated(action->currentIndex());
    QCOMPARE(int(st->cue(c[1])->timelineAction), int(TimelineAction::Stop));
    QVERIFY(!at->isVisibleTo(&view));

    // Learn: the timeline's playhead, only while it plays.
    QLineEdit *tc = view.findChild<QLineEdit *>("stCueTimecode");
    QVERIFY(clickCueTabOf(&view, tc));
    QPushButton *learn = view.findChild<QPushButton *>("stCueTimecodeLearn");
    QVERIFY(learn != nullptr && !learn->isEnabled());
    m_doc->timecodeSource()->updateTimeCode(0, 99000, 30);          // incoming timecode: not this list's
    QVERIFY(view.selectNode(c[0]));
    QVERIFY(view.selectNode(c[1]));
    QVERIFY(!learn->isEnabled());
    QVERIFY(m_doc->timelineCues()->play(show, 7000));
    for (int i = 0; i < 10; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QApplication::processEvents();
    }
    QVERIFY(m_doc->timelineCues()->playing());
    QVERIFY(view.selectNode(c[0]));
    QVERIFY(view.selectNode(c[1]));
    QVERIFY(learn->isEnabled());
    learn->click();
    QVERIFY2(st->cue(c[1])->timecode >= 7000 && st->cue(c[1])->timecode < 8000,
             qPrintable(QString::number(st->cue(c[1])->timecode)));
    show->stop(FunctionParent::master());
    m_doc->masterTimer()->timerTick();
    QApplication::processEvents();
}

/* UX shots of the timeline hand-off (docs/features/shows.md "Cues on the
   Show timeline"): the list page's Timecode from, a cue's Timeline row, and
   the Run tab while the timeline plays and once it has stopped. Written to
   run on a build without them too (the "before" shots): what isn't there
   is left out. */
void ShowTreeView_Test::shotsTimelineHandOff()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(dir);
    ShowTreeController *st = m_doc->showTree();
    Show *show = new Show(m_doc);
    show->setName("Dance Hysteria");
    show->setConfiguredDuration(300000);
    show->setMarker(5000, 120000, "Song 1");
    show->setMarker(120000, 150000, "A cappella");
    show->setMarker(150000, 300000, "Finale");
    m_doc->addFunction(show);
    const quint32 prod = st->addProduction("Dance Hysteria");
    const quint32 list = st->addCueList(prod, "Main", ListMode::Tracking);
    st->setCurrentProduction(prod);
    QList<quint32> c;
    const QStringList names { "House to half", "Preshow", "Curtain", "Song 1", "Verse", "Chorus", "A cappella",
                              "Solo", "Finale" };
    for (int i = 0; i < names.size(); ++i)
        c << st->addCue(list, i - 1, names.at(i));
    st->setListFollowTimecode(list, true);
    st->setCueTimecode(c[4], 20000);
    st->setCueTimecode(c[5], 60000);
    st->setCueTimecode(c[6], 120000);

    const QList<QSize> sizes = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    bool set = false;
    for (const QSize &size : sizes)
    {
        const QString tag = QString("%1x%2").arg(size.width()).arg(size.height());
        ShowTreeView view(nullptr, m_doc);
        view.resize(size);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        view.tree()->expandAll();
        QVERIFY(view.selectNode(list));
        if (QComboBox *from = view.findChild<QComboBox *>("stListTimecodeFrom"); from != nullptr && !set)
        {
            from->setCurrentIndex(1);
            emit from->activated(1);
        }
        QApplication::processEvents();
        view.grab().save(QString("%1/timeline-list-page-%2.png").arg(dir, tag));
        QVERIFY(view.selectNode(c[3]));
        QLineEdit *tc = view.findChild<QLineEdit *>("stCueTimecode");
        QVERIFY(clickCueTabOf(&view, tc));
        if (QComboBox *action = view.findChild<QComboBox *>("stCueTimeline"); action != nullptr && !set)
        {
            action->setCurrentIndex(1);
            emit action->activated(1);
            if (QComboBox *at = view.findChild<QComboBox *>("stCueTimelineAt"))
            {
                at->setEditText("Song 1");
                emit at->activated(0);
            }
        }
        QApplication::processEvents();
        view.grab().save(QString("%1/timeline-cue-page-%2.png").arg(dir, tag));
        set = true;
    }
    // The Run tab: stopped (waiting for GO), then with the timeline playing.
    CueRunner runner(m_doc, CueRunner::Full);
    runner.show();
    QVERIFY(QTest::qWaitForWindowExposed(&runner));
    auto shoot = [&](const QString &name) {
        for (const QSize &size : sizes)
        {
            runner.resize(size);
            runner.refresh();
            QTest::qWait(30);
            runner.grab().save(QString("%1/%2-%3x%4.png").arg(dir, name).arg(size.width()).arg(size.height()));
        }
    };
    shoot("timeline-runtab-waiting");
    show->start(m_doc->masterTimer(), FunctionParent::master(), 8000);
    for (int i = 0; i < 60; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QApplication::processEvents();
    }
    shoot("timeline-runtab-playing");
    show->stop(FunctionParent::master());
    m_doc->masterTimer()->timerTick();
    QApplication::processEvents();
}

void ShowTreeView_Test::needsWorkInTheTree()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main");
    const quint32 c0 = st->addCue(list, -1, "One");
    const quint32 c1 = st->addCue(list, 0, "Two");
    ShowTree::Cue noted = *st->cue(c1);
    noted.note = "Movers too slow into the chorus";
    QVERIFY(st->setCue(noted));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    QTreeWidget *tree = view.tree();

    // The cue page's Needs work: one undo step, flagged on the row with the note.
    QVERIFY(view.selectNode(c1));
    QCheckBox *nw = view.findChild<QCheckBox *>("stCueNeedsWork");
    QVERIFY(nw != nullptr && nw->isVisibleTo(&view));
    QVERIFY(!nw->isChecked());
    nw->setChecked(true);
    QVERIFY(st->isCueNeedsWork(c1));
    QCOMPARE(st->undoText(), QString("Mark cue Needs work"));
    tree->expandAll();
    QVERIFY(cueRow(tree, c1)->text(ShowTreeView::FlagsCol).contains("needs work"));
    QVERIFY(cueRow(tree, c1)->toolTip(ShowTreeView::FlagsCol).contains("Movers too slow"));
    QVERIFY(!cueRow(tree, c0)->text(ShowTreeView::FlagsCol).contains("needs work"));

    // Set elsewhere (the pad): the page follows.
    QVERIFY(st->setCuesNeedsWork({ c0 }, true));
    QVERIFY(view.selectNode(c0));
    QVERIFY(view.findChild<QCheckBox *>("stCueNeedsWork")->isChecked());
    QVERIFY(st->undo());
    QVERIFY(!st->isCueNeedsWork(c0));
}

/* "visual indication somewhere ... of followspot enable and activity": a cue
   (and its layer) with a follow spot says "follow spot" under Flags, lit while it
   follows, in the warning colour when no stick can move it. */
void ShowTreeView_Test::followSpotFlagInTheTree()
{
    FixtureGroup *spots = group("AT-Spots", 0, 2);
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setName("Follow SPot");
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    QVERIFY(m_doc->addPalette(follow));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main");
    const quint32 c0 = st->addCue(list, -1, "Music Start");
    const quint32 c1 = st->addCue(list, 0, "Solo Start");
    Target t;
    t.groups << spots->id();
    const quint32 layer = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, layer, st->lookForPalette(follow->id())));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    QTreeWidgetItem *cue = cueRow(tree, c1);
    QVERIFY(cue != nullptr);
    QVERIFY(cue->text(ShowTreeView::FlagsCol).split(", ").contains("follow spot"));
    QVERIFY(cue->toolTip(ShowTreeView::FlagsCol).contains("Follow spot"));
    QVERIFY(!cueRow(tree, c0)->text(ShowTreeView::FlagsCol).contains("follow spot"));
    QTreeWidgetItem *layerRow = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == layer)
            layerRow = *it;
    QVERIFY(layerRow != nullptr);
    QVERIFY(layerRow->text(ShowTreeView::FlagsCol).contains("follow spot"));

    // Not following: plain.
    auto lit = [](QTreeWidgetItem *row) {
        return row->data(ShowTreeView::FlagsCol, ShowTreeView::LitPiecesRole).toStringList().contains("follow spot");
    };
    auto warned = [](QTreeWidgetItem *row) {
        return row->data(ShowTreeView::FlagsCol, ShowTreeView::WarnPiecesRole).toStringList().contains("follow spot");
    };
    QVERIFY(!lit(cue) && !warned(cue));

    // The cue open (picked): its follow spot following lights the badge.
    st->pickCue(c1);
    QCOMPARE(st->editedCue(), c1);
    using Status = ProgrammerController::FollowSpotStatus;
    ProgrammerController *pc = m_doc->programmer();
    auto set = [&](Status::State state) {
        Status s;
        s.state = state;
        s.paletteId = follow->id();
        s.sceneId = 1;
        pc->m_followStatus = s;
        emit pc->followSpotStatusChanged();
        cue = cueRow(tree, c1);
    };
    set(Status::Moving);
    QVERIFY(lit(cue) && !warned(cue));
    set(Status::Holding);
    QVERIFY(lit(cue));
    // No stick: nothing can move it -- the warning colour.
    set(Status::NoStick);
    QVERIFY(!lit(cue) && warned(cue));
    // Another follow spot, or none: plain again.
    set(Status::Off);
    QVERIFY(!lit(cue) && !warned(cue));
    const QList<QPair<QString, QColor>> pieces = ShowTreeView::flagPieces(
        tree->indexFromItem(cue, ShowTreeView::FlagsCol), Qt::gray);
    QVERIFY(!pieces.isEmpty());
    set(Status::Moving);
    bool green = false;
    for (const auto &p : ShowTreeView::flagPieces(tree->indexFromItem(cue, ShowTreeView::FlagsCol), Qt::gray))
        if (p.first == "follow spot")
            green = p.second == ShowTreeView::litColour();
    QVERIFY(green);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        view.resize(1280, 760);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QCoreApplication::processEvents();
        view.grab().save(shots + "/show-tree-follow-spot.png");
    }
    pc->m_followStatus = Status();
    st->stopPreview();
}

/* UX-68 in the Show Tree: a follow spot's rows that its Framing decides --
   Width on Subject, Beam Angle -- read greyed in the layer's effect rows,
   saying why, as the Look Editor shows them. QLC_FSPOT_ST_SHOTS=<dir>: the
   rows at three window sizes. */
void ShowTreeView_Test::followSpotRowsTheFramingDecidesAreGreyed()
{
    FixtureGroup *spots = group("AT-Spots", 0, 2);
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setName("Follow Spot");
    follow->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/followspot.js");
    follow->setEffectParamValue("framing", 2);      // Waist Up
    QVERIFY(m_doc->addPalette(follow));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main");
    const quint32 c1 = st->addCue(list, -1, "Solo");
    Target t;
    t.groups << spots->id();
    const quint32 layer = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, layer, st->lookForPalette(follow->id())));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(view.selectNode(layer, c1));
    QCoreApplication::processEvents();
    auto row = [&](const QString &param) -> QLabel * {
        for (QLabel *l : view.findChildren<QLabel *>())
            if (l->objectName().startsWith("stRow:") && l->objectName().endsWith("/" + param) && l->isVisibleTo(&view))
                return l;
        return nullptr;
    };
    const QString shots = qEnvironmentVariable("QLC_FSPOT_ST_SHOTS");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
        {
            view.resize(sz);
            QTest::qWait(200);
            QLabel *any = row("topSpeed");
            if (any != nullptr)
                for (QWidget *p = any->parentWidget(); p != nullptr; p = p->parentWidget())
                    if (QScrollArea *area = qobject_cast<QScrollArea *>(p))
                    {
                        area->ensureWidgetVisible(any, 20, 120);
                        break;
                    }
            QTest::qWait(100);
            view.grab().save(QString("%1/st-effect-rows-%2x%3.png").arg(shots).arg(sz.width()).arg(sz.height()));
        }
        view.resize(1280, 800);
    }
    QLabel *width = row("sizeOnSubject"), *angle = row("beamAngle"), *size = row("framingSize");
    QVERIFY(width != nullptr && angle != nullptr && size != nullptr);
    QVERIFY(!width->isEnabled() && !angle->isEnabled() && size->isEnabled());
    QVERIFY2(width->toolTip().startsWith("Set by Framing: Waist Up"), qPrintable(width->toolTip()));
    QVERIFY2(width->text().contains("Set by Framing: Waist Up"), qPrintable(width->text()));
    QVERIFY2(angle->toolTip().startsWith("Set by Framing: Waist Up"), qPrintable(angle->toolTip()));
    bool listed = false;
    for (const QString &r : view.attributeRows())
        listed = listed || (r.startsWith("Width on Subject |") && r.endsWith("Set by Framing: Waist Up"));
    QVERIFY2(listed, qPrintable(view.attributeRows().join("\n")));

    // Custom: the width counts again, the Framing Size doesn't.
    follow->setEffectParamValue("framing", 0);
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(layer, c1));
    QCoreApplication::processEvents();
    width = row("sizeOnSubject");
    size = row("framingSize");
    QVERIFY(width != nullptr && size != nullptr);
    QVERIFY(width->isEnabled() && !size->isEnabled());
    QVERIFY2(size->toolTip().startsWith("Not used with Framing: Custom"), qPrintable(size->toolTip()));
}

/* Blocking (Q211, docs/design/BLOCKING.md) on the cue page: Tracks (...),
   Default and the show's sets; picking one sets the cue's, the cue after
   tracks it, the tree flags where it changes; New... makes a set and uses
   it from this cue on. */
void ShowTreeView_Test::theCuePagePicksTheBlocking()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 3; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();

    QVERIFY(view.selectNode(c[1]));
    QComboBox *combo = view.findChild<QComboBox *>("stCueBlocking");
    QVERIFY(clickCueTabOf(&view, combo));
    QVERIFY(combo != nullptr && combo->isVisibleTo(&view));
    QCOMPARE(combo->count(), 3);
    QCOMPARE(combo->itemText(0), QString("Tracks (Default)"));
    QCOMPARE(combo->itemText(1), QString("Default"));
    QCOMPARE(combo->itemText(2), QString("Apron number"));
    QCOMPARE(combo->currentIndex(), 0);

    combo->setCurrentIndex(2);
    QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, 2));
    QCOMPARE(st->cueOwnBlocking(c[1]), apron);
    QCOMPARE(st->cueBlocking(c[2]), apron);
    QCOMPARE(st->undoText(), QString("Set cue blocking"));
    tree->expandAll();
    QVERIFY2(cueRow(tree, c[1])->text(ShowTreeView::FlagsCol).contains("blocking: Apron number"),
             qPrintable(cueRow(tree, c[1])->text(ShowTreeView::FlagsCol)));
    QVERIFY(!cueRow(tree, c[2])->text(ShowTreeView::FlagsCol).contains("blocking"));
    QVERIFY(!cueRow(tree, c[0])->text(ShowTreeView::FlagsCol).contains("blocking"));

    // The cue after says what it tracks.
    QVERIFY(view.selectNode(c[2]));
    combo = view.findChild<QComboBox *>("stCueBlocking");
    QCOMPARE(combo->itemText(0), QString("Tracks (Apron number)"));
    QCOMPARE(combo->currentIndex(), 0);
    QVERIFY(view.findChild<QPushButton *>("stCueBlockingRename")->isEnabled());

    // A set renamed reads its new name.
    QVERIFY(mp->renameBlockingSet(apron, "Apron"));
    QCOMPARE(combo->itemText(0), QString("Tracks (Apron)"));

    // New...: a set from where they stand now, used from this cue on.
    StageTarget *rank = mp->addStageTarget();
    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(0, 1.5f, 0);
    rank->setBlocked(apron, b);
    {
        ModalCloser closer([](QWidget *w) {
            QInputDialog *d = qobject_cast<QInputDialog *>(w);
            if (d == nullptr)
                return false;
            d->setTextValue("Finale");
            d->accept();
            return true;
        });
        QTest::mouseClick(view.findChild<QPushButton *>("stCueBlockingNew"), Qt::LeftButton);
    }
    const quint32 finale = st->cueOwnBlocking(c[2]);
    QVERIFY(finale != apron && mp->hasBlockingSet(finale));
    QCOMPARE(mp->blockingName(finale), QString("Finale"));
    QVERIFY(rank->isBlockedIn(finale));             // a copy of Apron's places
    QCOMPARE(view.findChild<QComboBox *>("stCueBlocking")->currentText(), QString("Finale"));

    QVERIFY(st->undo());
    QCOMPARE(st->cueBlocking(c[2]), apron);
    QVERIFY(st->undo());
    QCOMPARE(st->cueOwnBlocking(c[1]), ShowTree::invalidId());
}

/* A cue's right-click ▸ Blocking: the cue page's row, from the tree. Tracks
   (...), Default, each set with the current one ticked; several selected
   cues are one step; New Blocking from Positions Now... makes a set and
   uses it. */
void ShowTreeView_Test::theCueRightClickPicksTheBlocking()
{
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron number");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 4; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    QVERIFY(st->setCuesBlocking({ c[0] }, apron));
    st->clearUndo();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto actionOf = [](QMenu &m, const QString &name) -> QAction * {
        for (QAction *a : m.actions())
            if (a->objectName() == name)
                return a;
        return nullptr;
    };
    {
        QMenu menu;
        view.cueBlockingMenu(&menu, { c[1] });
        QAction *tracks = actionOf(menu, "stCueBlockingTracks");
        QVERIFY(tracks != nullptr);
        QCOMPARE(tracks->text(), QString("Tracks (Apron number)"));
        QVERIFY(tracks->isChecked());                       // it sets nothing of its own
        QVERIFY(actionOf(menu, "stCueBlockingDefault") != nullptr);
        QAction *set = actionOf(menu, QString("stCueBlockingSet%1").arg(apron));
        QVERIFY(set != nullptr && !set->isChecked());
        QVERIFY(actionOf(menu, "stCueBlockingNewMenu") != nullptr);
    }
    QMenu menu;
    view.cueBlockingMenu(&menu, { c[1], c[2] });
    QAction *def = actionOf(menu, "stCueBlockingDefault");
    QVERIFY(def != nullptr);
    def->trigger();
    QCOMPARE(st->cueOwnBlocking(c[1]), quint32(0));
    QCOMPARE(st->cueOwnBlocking(c[2]), quint32(0));
    QCOMPARE(st->cueBlocking(c[3]), quint32(0));            // the one after tracks it
    QVERIFY(st->undo());                                    // both in one step
    QCOMPARE(st->cueOwnBlocking(c[1]), ShowTree::invalidId());
    QCOMPARE(st->cueOwnBlocking(c[2]), ShowTree::invalidId());
    // Ticked: the set the cue has.
    QMenu again;
    view.cueBlockingMenu(&again, { c[0] });
    QVERIFY(actionOf(again, QString("stCueBlockingSet%1").arg(apron))->isChecked());

    // The same value as the cue page's row.
    QMenu pick;
    view.cueBlockingMenu(&pick, { c[1] });
    actionOf(pick, QString("stCueBlockingSet%1").arg(apron))->trigger();
    QCOMPARE(st->cueOwnBlocking(c[1]), apron);
    QCOMPARE(st->undoText(), QString("Set cue blocking"));

    {
        ModalCloser closer([](QWidget *w) {
            QInputDialog *d = qobject_cast<QInputDialog *>(w);
            if (d == nullptr)
                return false;
            d->setTextValue("Finale");
            d->accept();
            return true;
        });
        QMenu fresh;
        view.cueBlockingMenu(&fresh, { c[2], c[3] });
        actionOf(fresh, "stCueBlockingNewMenu")->trigger();
    }
    const quint32 finale = st->cueOwnBlocking(c[2]);
    QVERIFY(mp->hasBlockingSet(finale) && mp->blockingName(finale) == "Finale");
    QCOMPARE(st->cueOwnBlocking(c[3]), finale);
}

/* Blocking is a per-cue staging choice: its row is on the Edit tab, where the
   cue page opens, not behind Tracking. */
void ShowTreeView_Test::theBlockingRowIsOnTheEditTab()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c = st->addCue(list, -1, "C1");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.showCueTab(ShowTreeView::CueEditTab);
    QVERIFY(view.selectNode(c));
    QWidget *row = view.findChild<QWidget *>("stCueBlocking");
    QVERIFY(row != nullptr);
    // Standard: Edit's Tune it rows are behind More Cue Settings (D1).
    QVERIFY(clickCueTabOf(&view, row));
    QVERIFY(row->isVisibleTo(&view));
    view.showCueTab(ShowTreeView::CueTrackingTab);
    QVERIFY(!row->isVisibleTo(&view));
}

/* The Library's row @a text under heading @a heading (nullptr if not there). */
static QTreeWidgetItem *libraryRowUnder(QTreeWidget *lib, const QString &heading, const QString &text)
{
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
        if ((*it)->text(0) == text && (*it)->parent() != nullptr && (*it)->parent()->text(0) == heading)
            return *it;
    return nullptr;
}

/* What dragging Library row @a row carries. */
static QMimeData *libraryDrag(ShowTreeView &view, QTreeWidgetItem *row)
{
    view.library()->clearSelection();
    row->setSelected(true);
    return view.librarySelectionMime();
}

void ShowTreeView_Test::theLibraryOffersFormationsAndBlocking()
{
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    all->assignFixture(placedSpot(m_doc, "L1", -4)->id());
    all->assignFixture(placedSpot(m_doc, "R1", 4)->id());
    const quint32 form = m_doc->paletteOps()->create(QLCPalette::Formation, QString(), "Pairs crossed",
                                                     QVariantList(), [](QLCPalette *p) {
                                                         p->setFormationValue(QLCPalette::FormationGroup, 2);
                                                     });
    MonitorProperties *mp = m_doc->monitorProperties();
    const quint32 apron = mp->addBlockingSet("Apron");
    const quint32 finale = mp->addBlockingSet("Finale");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 4; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c[0], t);
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    lib->expandAll();

    // A Formation has its own heading, not Effects.
    QTreeWidgetItem *formRow = libraryRowUnder(lib, "Formation", "Pairs crossed");
    QVERIFY2(formRow != nullptr, "no Pairs crossed under Library ▸ Palettes ▸ Formation");
    QVERIFY(libraryRowUnder(lib, "Effects", "Pairs crossed") == nullptr);
    QCOMPARE(formRow->data(0, ShowTreeView::KindRole).toInt(), int(ShowTreeView::LibPalette));

    // Dropped on a layer, and on a cue: their formation, as ⋯ ▸ Formation.
    QScopedPointer<QMimeData> fm(libraryDrag(view, formRow));
    QVERIFY(!fm.isNull());
    QVERIFY(view.dropMime(c[0], l1, fm.data()));
    const Look *ll = st->cue(c[0])->layer(l1)->look(KeyFormation);
    QVERIFY(ll != nullptr && ll->palettes == QList<quint32>({ form }));
    QVERIFY(view.dropMime(c[1], ShowTree::invalidId(), fm.data()));
    const Look *cl = st->cue(c[1])->look(KeyFormation);
    QVERIFY(cl != nullptr && cl->palettes == QList<quint32>({ form }));

    // Blocking: Default and each set.
    QTreeWidgetItem *blocking = libraryItem(lib, "Blocking");
    QVERIFY2(blocking != nullptr, "no Library ▸ All ▸ Blocking");
    QCOMPARE(blocking->childCount(), 3);
    QCOMPARE(blocking->child(0)->text(0), QString("Default"));
    QCOMPARE(blocking->child(1)->text(0), QString("Apron"));
    QCOMPARE(blocking->child(2)->text(0), QString("Finale"));

    // Dropped on one of two selected cues: both, and the cue after tracks.
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    tree->clearSelection();
    cueRow(tree, c[1])->setSelected(true);
    cueRow(tree, c[2])->setSelected(true);
    QScopedPointer<QMimeData> bm(libraryDrag(view, libraryRowUnder(lib, "Blocking", "Apron")));
    QVERIFY(!bm.isNull());
    QVERIFY(view.acceptsDrop(c[1], ShowTree::invalidId(), bm.data(), Target()));
    QVERIFY2(view.dropHint(c[1], ShowTree::invalidId(), bm.data()).contains("2 selected cues"),
             qPrintable(view.dropHint(c[1], ShowTree::invalidId(), bm.data())));
    QVERIFY(view.dropMime(c[1], ShowTree::invalidId(), bm.data()));
    QCOMPARE(st->cueOwnBlocking(c[1]), apron);
    QCOMPARE(st->cueOwnBlocking(c[2]), apron);
    QCOMPARE(st->cueOwnBlocking(c[3]), ShowTree::invalidId());
    QCOMPARE(st->cueBlocking(c[3]), apron);
    QCOMPARE(st->cueBlocking(c[0]), quint32(MonitorProperties::defaultBlocking()));
    QCOMPARE(st->undoText(), QString("Set blocking of 2 cues"));
    // Again: nothing changes, and the drop says so.
    QVERIFY(view.dropRefusal(c[1], ShowTree::invalidId(), bm.data(), Target()).contains("Already"));

    // On a cue not selected: only that one.
    tree->clearSelection();
    QScopedPointer<QMimeData> fin(libraryDrag(view, libraryRowUnder(lib, "Blocking", "Finale")));
    QVERIFY(view.dropMime(c[3], ShowTree::invalidId(), fin.data()));
    QCOMPARE(st->cueOwnBlocking(c[3]), finale);
    QCOMPARE(st->cueOwnBlocking(c[2]), apron);
    // Default, as the cue page's Default.
    QScopedPointer<QMimeData> def(libraryDrag(view, libraryRowUnder(lib, "Blocking", "Default")));
    QVERIFY(view.dropMime(c[2], ShowTree::invalidId(), def.data()));
    QCOMPARE(st->cueOwnBlocking(c[2]), quint32(MonitorProperties::defaultBlocking()));
    QCOMPARE(st->cueOwnBlocking(c[1]), apron);
}

void ShowTreeView_Test::aFormationDroppedOnSelectedCuesSetsThemAll()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 pid = m_doc->paletteOps()->create(QLCPalette::Formation, QString(), "Pairs", QVariantList(),
                                                    [](QLCPalette *p) { p->setFormationValue(QLCPalette::FormationGroup, 2); });
    QVERIFY(pid != QLCPalette::invalidId());
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    QList<quint32> c;
    for (const char *name : { "One", "Two", "Three" })
        c << st->addCue(list, -1, name);
    auto formationOf = [&](quint32 cue) {
        for (const Look &l : st->cue(cue)->looks)
            if (l.key == KeyFormation)
                return true;
        return false;
    };

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    tree->clearSelection();
    cueRow(tree, c[0])->setSelected(true);
    cueRow(tree, c[1])->setSelected(true);
    QScopedPointer<QMimeData> m(libraryDrag(view, libraryRowUnder(lib, "Formation", "Pairs")));
    QVERIFY(!m.isNull());
    QVERIFY2(view.dropHint(c[0], ShowTree::invalidId(), m.data()).contains("2 selected cues"),
             qPrintable(view.dropHint(c[0], ShowTree::invalidId(), m.data())));
    QVERIFY(view.dropMime(c[0], ShowTree::invalidId(), m.data()));
    QVERIFY(formationOf(c[0]));
    QVERIFY(formationOf(c[1]));
    QVERIFY(!formationOf(c[2]));
    QCOMPARE(st->undoText(), QString("Set Formation on 2 cues"));
    QVERIFY(st->undo());
    QVERIFY(!formationOf(c[0]));
    QVERIFY(!formationOf(c[1]));

    // On a cue outside the selection: only that one.
    QVERIFY(view.dropMime(c[2], ShowTree::invalidId(), m.data()));
    QVERIFY(formationOf(c[2]));
    QVERIFY(!formationOf(c[0]));
}

/* UX-36: at the view's smallest size the Library was ~90 px wide and its
   headings read "Ungrou.", "For..", a Blocking only "…". */
void ShowTreeView_Test::theLibrarysNamesAreWholeAtTheSmallestSize()
{
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("Demo"), "Main", ListMode::Tracking), -1, "Opening");
    QVERIFY(m_doc->paletteOps()->create(QLCPalette::Formation, QString(), "Pairs", QVariantList(),
                                        [](QLCPalette *p) { p->setFormationValue(QLCPalette::FormationGroup, 2); })
            != QLCPalette::invalidId());
    ShowTreeView view(nullptr, m_doc);
    view.resize(view.minimumSizeHint());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    lib->expandAll();
    QTest::qWait(50);
    const int room = lib->viewport()->width();
    int checked = 0;
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
    {
        QTreeWidgetItem *item = *it;
        // The headings: rows with rows under them, at most two levels in.
        if (item->childCount() == 0 || (item->parent() != nullptr && item->parent()->parent() != nullptr))
            continue;
        const QRect r = lib->visualItemRect(item);
        const int icon = item->icon(0).isNull() ? 0 : lib->iconSize().width() + 4;
        const int need = r.left() + icon + lib->fontMetrics().horizontalAdvance(item->text(0)) + 8;
        QVERIFY2(need <= room, qPrintable(QString("\"%1\" needs %2 px of %3").arg(item->text(0)).arg(need).arg(room)));
        ++checked;
    }
    QVERIFY(checked >= 5);
}

void ShowTreeView_Test::theBlockingButtonDoesNotSayFormation()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 c1 = st->addCue(st->addCueList(st->addProduction("P"), "L"), -1, "One");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QPushButton *b = view.findChild<QPushButton *>(QStringLiteral("stCueBlockingNew"));
    QVERIFY(b != nullptr);
    QVERIFY2(!b->toolTip().contains("formation", Qt::CaseInsensitive), qPrintable(b->toolTip()));
}

void ShowTreeView_Test::theLibraryShowsNewFormationsAndBlockings()
{
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    m_doc->addFixtureGroup(all);
    all->assignFixture(placedSpot(m_doc, "L1", -4)->id());
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << all->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, ShowTreeController::lineParamLook(KeyGrouping, "pairs")));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();

    // Save as Formation…: under Formation, no refresh.
    QVERIFY(st->saveAsFormation(c1, l1, "Pairs") != QLCPalette::invalidId());
    QTRY_VERIFY(libraryRowUnder(lib, "Formation", "Pairs") != nullptr);

    // Save Positions as Blocking…: under Blocking, no refresh; a rename too.
    const quint32 encore = BlockingView::savePositionsAs(m_doc, "Encore", MonitorProperties::defaultBlocking());
    QVERIFY(m_doc->monitorProperties()->hasBlockingSet(encore));
    QTRY_VERIFY(libraryRowUnder(lib, "Blocking", "Encore") != nullptr);
    QVERIFY(m_doc->monitorProperties()->renameBlockingSet(encore, "Bows"));
    QTRY_VERIFY(libraryRowUnder(lib, "Blocking", "Bows") != nullptr);
    QVERIFY(libraryRowUnder(lib, "Blocking", "Encore") == nullptr);
}

void ShowTreeView_Test::libraryFormationBlockingShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    group("Towers", 0, 2);
    dimmer(127, "Half");
    m_doc->paletteOps()->create(QLCPalette::Formation, QString(), "Pairs crossed", QVariantList(), [](QLCPalette *p) {
        p->setFormationValue(QLCPalette::FormationGroup, 2);
    });
    MonitorProperties *mp = m_doc->monitorProperties();
    mp->addBlockingSet("Apron number");
    mp->addBlockingSet("Finale");
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("Demo"), "Main", ListMode::Tracking), -1, "Opening");
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QDir().mkpath(dir);
    QTreeWidget *lib = view.library();
    QTest::qWait(50);
    for (const QString &open : QStringList{ "All", "Blocking", "Palettes", "Formation", "Dimmer" })
        if (QTreeWidgetItem *it = libraryItem(lib, open))
            it->setExpanded(true);
    for (const auto &sz : QList<QPair<QString, QSize>> { { "min", QSize(1024, 640) },
                                                         { "laptop", QSize(1280, 800) },
                                                         { "wide", QSize(1920, 1080) } })
    {
        view.resize(sz.second);
        QTest::qWait(100);
        QVERIFY(view.grab().save(QString("%1/library-%2.png").arg(dir, sz.first)));
        QVERIFY(lib->grab().save(QString("%1/library-%2-pane.png").arg(dir, sz.first)));
    }
}

void ShowTreeView_Test::moveInBlackPerListAndCueInTheTree()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    ProgrammerController *pc = m_doc->programmer();
    QVERIFY(pc != nullptr);
    pc->setAutoMoveInBlack(true);
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 3; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->setLayerLook(c[0], st->addLayer(c[0], groupTarget(towers->id())), st->lookForPalette(half));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    auto listRow = [tree, list]() -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::ListNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == list)
                return *it;
        return nullptr;
    };
    auto trigger = [](QMenu *menu, const QString &name) {
        for (QAction *a : menu->actions())
            if (a->objectName() == name)
            {
                a->trigger();
                return true;
            }
        return false;
    };
    QVERIFY(!listRow()->text(1).contains("MIB"));
    QVERIFY(!cueRow(tree, c[1])->text(ShowTreeView::FlagsCol).contains("MIB"));

    // The list's page: Move in black, "Use show's (On)".
    tree->setCurrentItem(listRow());
    QComboBox *listMib = view.findChild<QComboBox *>("stListMib");
    QVERIFY(listMib != nullptr && listMib->isVisibleTo(&view));
    QCOMPARE(listMib->currentText(), QString("Use show's (On)"));
    listMib->setCurrentIndex(2);
    QMetaObject::invokeMethod(listMib, "activated", Q_ARG(int, 2));
    QCOMPARE(st->listMoveInBlack(list), MoveInBlack::Off);
    QCOMPARE(st->undoText(), QString("Move in black: Off"));
    tree->expandAll();
    QVERIFY2(listRow()->text(1).contains("⊘ MIB"), qPrintable(listRow()->text(1)));
    QVERIFY(listRow()->toolTip(1).contains("Move in black Off for this list"));
    QVERIFY(st->undo());
    QCOMPARE(st->listMoveInBlack(list), MoveInBlack::Show);

    // Right-click ▸ Move in black ▸ On, with the show's off: badged.
    pc->setAutoMoveInBlack(false);
    {
        QMenu menu;
        view.listMibMenu(&menu, list);
        QCOMPARE(menu.actions().first()->text(), QString("Use show's (Off)"));
        QVERIFY(menu.actions().first()->isChecked());
        QVERIFY(trigger(&menu, "stListMibOn"));
    }
    QCOMPARE(st->listMoveInBlack(list), MoveInBlack::On);
    tree->expandAll();
    QVERIFY2(listRow()->text(1).contains("▸ MIB"), qPrintable(listRow()->text(1)));
    // The show's turned on: the list says what the show says -- no badge.
    pc->setAutoMoveInBlack(true);
    tree->expandAll();
    QVERIFY(!listRow()->text(1).contains("MIB"));

    // The cue page's "Don't move in black into this cue": badged on the row.
    QVERIFY(view.selectNode(c[1]));
    QCheckBox *noMib = view.findChild<QCheckBox *>("stCueNoMib");
    QVERIFY(clickCueTabOf(&view, noMib));
    QVERIFY(noMib != nullptr && noMib->isVisibleTo(&view));
    QVERIFY(!noMib->isChecked());
    noMib->setChecked(true);
    QVERIFY(st->isCueNoMoveInBlack(c[1]));
    QCOMPARE(st->undoText(), QString("Don't move in black into cue"));
    tree->expandAll();
    QVERIFY(cueRow(tree, c[1])->text(ShowTreeView::FlagsCol).contains("no MIB"));
    QVERIFY(cueRow(tree, c[1])->toolTip(1).contains("Don't move in black into this cue"));
    QVERIFY(!cueRow(tree, c[0])->text(ShowTreeView::FlagsCol).contains("MIB"));
    QVERIFY(view.selectNode(c[1]));
    QVERIFY(view.findChild<QCheckBox *>("stCueNoMib")->isChecked());

    // The MIB button: still the show's, its tooltip names the overrides.
    MoveInBlackButton *mib = view.moveInBlackButton();
    QVERIFY(mib != nullptr);
    QVERIFY(mib->isChecked());
    QVERIFY2(mib->toolTip().contains("overridden by 1 cue list set On or Off and 1 cue marked"),
             qPrintable(mib->toolTip()));
    QVERIFY(st->undo());
    QVERIFY(!st->isCueNoMoveInBlack(c[1]));

    // Right-click a cue: the checkbox action, both ways.
    for (const bool was : { false, true })
    {
        bool seen = false, checked = false;
        ModalCloser closer([&](QWidget *w) {
            if (QMenu *m = qobject_cast<QMenu *>(w))
                for (QAction *act : m->findChildren<QAction *>())
                    if (act->objectName() == QLatin1String("stCueNoMib"))
                    {
                        seen = true;
                        checked = act->isChecked();
                        m->close();
                        act->trigger();
                        return true;
                    }
            return false;
        });
        QVERIFY(view.selectNode(c[2]));
        QTreeWidgetItem *r = cueRow(tree, c[2]);
        QMetaObject::invokeMethod(&view, "slotTreeContextMenu", Q_ARG(QPoint, tree->visualItemRect(r).center()));
        QVERIFY(seen);
        QCOMPARE(checked, was);
        QCOMPARE(st->isCueNoMoveInBlack(c[2]), !was);
    }

    // The command line: mib off list, mib show list, nomib / allowmib.
    QVERIFY(view.selectNode(c[0]));
    QVERIFY(view.runCommand("mib off list"));
    QCOMPARE(st->listMoveInBlack(list), MoveInBlack::Off);
    QVERIFY2(view.commandMessage().contains("move in black Off"), qPrintable(view.commandMessage()));
    QVERIFY(view.runCommand("mib show list"));
    QCOMPARE(st->listMoveInBlack(list), MoveInBlack::Show);
    QVERIFY(view.runCommand("nomib 1 thru 2"));
    QVERIFY(st->isCueNoMoveInBlack(c[0]) && st->isCueNoMoveInBlack(c[1]));
    QCOMPARE(st->undoText(), QString("nomib 1 thru 2"));
    QVERIFY(view.runCommand("allowmib 1, 2"));
    QVERIFY(!st->isCueNoMoveInBlack(c[0]) && !st->isCueNoMoveInBlack(c[1]));
    QVERIFY(!view.runCommand("mib sideways"));

    pc->setAutoMoveInBlack(false);
}

/* Branson: "for cuelist, and cues can we save a color for the text in the
   list as an option per cuelist or cue?" Colour ▸ on a list or cues (one
   undo step), the pages' Text colour buttons, the rows in their colour (a
   cue's own over its list's, a sub-cue its cue's; skipped stays grey), and
   the docked Workbench's header. */
void ShowTreeView_Test::textColoursInTheTreePagesAndWorkbench()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    QList<quint32> c;
    for (int i = 0; i < 4; ++i)
        c << st->addCue(list, i - 1, QString("C%1").arg(i + 1));
    st->setLayerLook(c[0], st->addLayer(c[0], groupTarget(towers->id())), st->lookForPalette(half));
    const quint32 sub = st->addSubCue(c[1], "Hit");
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    auto listRow = [tree, list]() -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::ListNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == list)
                return *it;
        return nullptr;
    };
    auto trigger = [](QMenu *menu, const QString &name) {
        for (QAction *a : menu->actions())
            if (a->objectName() == name)
            {
                a->trigger();
                return true;
            }
        return false;
    };
    const QColor themeText = cueRow(tree, c[0])->foreground(0).color();

    // The list: Colour ▸ Blue. Its row and every cue row without one.
    {
        QMenu menu;
        view.colourMenu(&menu, {}, list);
        QVERIFY(trigger(&menu, "stColourBlue"));
    }
    QCOMPARE(st->listColour(list), QString("#1e88e5"));
    QCOMPARE(st->undoText(), QString("Cue list colour"));
    tree->expandAll();
    const QColor blue = view.treeTextColour("#1e88e5");
    QVERIFY(blue.isValid() && blue != themeText);
    QCOMPARE(listRow()->foreground(0).color(), blue);
    for (quint32 id : c)
        QCOMPARE(cueRow(tree, id)->foreground(0).color(), blue);
    QCOMPARE(cueRow(tree, sub)->foreground(0).color(), blue);

    // The list's page: its Text colour button says Blue.
    tree->setCurrentItem(listRow());
    QToolButton *listButton = view.findChild<QToolButton *>("stListColour");
    QVERIFY(listButton != nullptr && listButton->isVisibleTo(&view));
    QCOMPARE(listButton->text(), QString("Blue"));

    // A cue's page: None (the list's: Blue); from its button's menu, Red.
    QVERIFY(view.selectNode(c[1]));
    QToolButton *cueButton = view.findChild<QToolButton *>("stCueColour");
    QVERIFY(clickCueTabOf(&view, cueButton));
    QVERIFY(cueButton != nullptr && cueButton->isVisibleTo(&view));
    QCOMPARE(cueButton->text(), QString("None (the list's: Blue)"));
    QMenu *menu = cueButton->menu();
    QVERIFY(menu != nullptr);
    emit menu->aboutToShow();
    QAction *none = menu->findChild<QAction *>("stColourNone");
    QVERIFY(none != nullptr && none->isChecked());
    QCOMPARE(none->text(), QString("None (the list's: Blue)"));
    QVERIFY(trigger(menu, "stColourRed"));
    QCOMPARE(st->cueColour(c[1]), QString("#e53935"));
    QCOMPARE(st->undoText(), QString("Cue colour"));
    QTRY_COMPARE(cueButton->text(), QString("Red"));
    tree->expandAll();
    const QColor red = view.treeTextColour("#e53935");
    QCOMPARE(cueRow(tree, c[1])->foreground(0).color(), red);
    QCOMPARE(cueRow(tree, sub)->foreground(0).color(), red);   // a sub-cue: its cue's
    QCOMPARE(cueRow(tree, c[2])->foreground(0).color(), blue);
    emit menu->aboutToShow();
    QVERIFY(menu->findChild<QAction *>("stColourRed")->isChecked());

    // Several selected, from the row's Colour ▸: one step for them all.
    tree->clearSelection();
    cueRow(tree, c[2])->setSelected(true);
    cueRow(tree, c[3])->setSelected(true);
    {
        QMenu several;
        view.colourMenu(&several, view.selectedCues());
        QVERIFY(trigger(&several, "stColourGreen"));
    }
    QCOMPARE(st->undoText(), QString("Colour of 2 cues"));
    QCOMPARE(st->cueColour(c[2]), QString("#43a047"));
    QCOMPARE(st->cueColour(c[3]), QString("#43a047"));
    QVERIFY(st->undo());
    QCOMPARE(st->cueColour(c[2]), QString("#1e88e5"));
    QCOMPARE(st->cueColour(c[3]), QString("#1e88e5"));
    tree->expandAll();
    QCOMPARE(cueRow(tree, c[3])->foreground(0).color(), blue);

    // Skipped: its grey wins over its colour.
    QVERIFY(view.setCuesSkipped({ c[1] }, true));
    tree->expandAll();
    QVERIFY(cueRow(tree, c[1])->foreground(0).color() != red);
    QVERIFY(view.setCuesSkipped({ c[1] }, false));

    // The docked Workbench: its header in the cue's colour.
    QVERIFY(view.selectNode(c[1]));
    QVERIFY(view.openSelectionInWorkbench());
    QLabel *title = view.dockedWorkbench()->findChild<QLabel *>("workbenchTitle");
    QVERIFY(title != nullptr);
    const QColor onHeader = readableOn(QColor("#e53935"), title->palette().color(QPalette::Window));
    QVERIFY2(title->styleSheet().contains(onHeader.name()), qPrintable(title->styleSheet()));
    QVERIFY(st->setCuesColour({ c[1] }, QString()));
    QTRY_VERIFY2(title->styleSheet().contains(QColor(readableOn(QColor("#1e88e5"),
                                                                 title->palette().color(QPalette::Window))).name()),
                 qPrintable(title->styleSheet()));

    const QString dir = qEnvironmentVariable("QLC_CUECOLOUR_SHOTS");
    if (!dir.isEmpty())
    {
        QVERIFY(st->setCuesColour({ c[0] }, "Orange"));
        QVERIFY(st->setCuesColour({ c[2] }, "Purple"));
        QVERIFY(st->setCuesColour({ c[1] }, "Red"));
        view.dockedWorkbench()->goBack();
        QTest::qWait(50);
        QVERIFY(view.selectNode(c[1]));
        tree->expandAll();
        QTest::qWait(50);
        QVERIFY(view.grab().save(dir + "/showtree.png"));
    }
}

/* Q59 (UX review problem 3): the command line stays, its three lines of
   syntax don't -- not even on an empty show. ? typed first in the line, the
   ? button beside it, or F1 in the line shows them; the choice is kept. */
/* AI_ASSIST.md section 4 (P0): every command-line line goes through the
   Operation Registry. Its read-only questions answer in the help pane and
   leave the selection; the grammar is unchanged; AI Assist off, "? words"
   is still help and no AI button shows. */
void ShowTreeView_Test::commandLineAsksTheRegistry()
{
    QSettings().remove(QStringLiteral("ai/enabled"));
    Fixture *a = new Fixture(m_doc);
    a->setName("Par A");
    a->setChannels(4);
    a->setUniverse(1);
    a->setAddress(100);
    QVERIFY(m_doc->addFixture(a));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.runCommand("fixtures"));
    QVERIFY(view.isHelpShown());
    QVERIFY2(view.helpOutput().contains("Par A"), qPrintable(view.helpOutput()));
    QVERIFY(view.runCommand("conflicts"));
    QVERIFY(view.helpOutput().contains("No two fixtures share a channel"));
    QCOMPARE(view.commandMessage(), QString("No address conflicts"));
    QVERIFY(!view.runCommand("conflicts now"));
    QVERIFY(view.commandMessage().startsWith("conflicts:"));
    QVERIFY(view.runCommand("help"));
    QVERIFY(view.helpOutput().contains("Questions"));
    QVERIFY(view.runCommand("? spread"));                 // still the grammar's help
    QVERIFY(view.findChild<QToolButton *>("stAiButton") == nullptr);   // one line: no button
    QVERIFY(!view.commandLine()->placeholderText().contains("AI Assist"));   // off: no chrome
}

/* Another show, or an earlier save of this one: what the line said was about
   the show before, and y there no longer does what that one was asked. */
void ShowTreeView_Test::aPaletteUndoneClosesItsPage()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Fall"), "Act 1", ListMode::NonTracking);
    const quint32 one = st->addCueNumbered(list, "1", "One");
    const quint32 two = st->addCueNumbered(list, "2", "Two");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(one));

    QVERIFY2(view.runCommand("palette dimmer \"Zed\" 33"), qPrintable(view.commandMessage()));
    const quint32 zed = view.editedPalette();
    QVERIFY(m_doc->palette(zed) != nullptr);
    QCOMPARE(m_doc->palette(zed)->name(), QString("Zed"));
    // A change to it undone: still there, so still open.
    QVERIFY(m_doc->paletteOps()->rename(zed, "Zod"));
    QVERIFY(st->undoShared());
    QTest::qWait(20);
    QCOMPARE(view.editedPalette(), zed);

    // Its making undone, from inside its page: closed, and the keys are the tree's.
    view.lookEditor()->findChild<QLineEdit *>()->setFocus();
    QVERIFY(st->undoShared());
    QVERIFY(m_doc->palette(zed) == nullptr);
    QTRY_COMPARE(view.editedPalette(), QLCPalette::invalidId());
    QVERIFY(view.lookEditor()->isHidden());
    QVERIFY(view.lookEditor()->paletteId() != zed);
    QTreeWidget *tree = view.findChild<QTreeWidget *>("stTree");
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(tree));
    QVERIFY(view.selectNode(two));
    QVERIFY(view.lookEditor()->isHidden());
}

/* Opened at a cue, a palette's page closes on the way to another one: by a
   click, the arrows, a typed cue or a hit. Not for another layer of that cue,
   nor a list. */
void ShowTreeView_Test::aPalettesPageClosesOnAnotherCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 fall = st->addProduction("Fall");
    const quint32 list = st->addCueList(fall, "Act 1", ListMode::NonTracking);
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    const quint32 one = st->addCueNumbered(list, "1", "One");
    const quint32 two = st->addCueNumbered(list, "2", "Two");
    const quint32 hit = st->addLook(fall, "Slam");
    const quint32 onTowers = st->addLayer(one, groupTarget(towers->id()));
    const quint32 onUsts = st->addLayer(one, groupTarget(usts->id()));
    QVERIFY(st->setLayerLook(one, onTowers, st->lookForPalette(full)));
    QVERIFY(st->setLayerLook(one, onUsts, st->lookForPalette(full)));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.findChild<QTreeWidget *>("stTree");

    // Within the cue it was opened at, it stays: its layers, the cue itself.
    QVERIFY(view.selectNode(onTowers, one));
    view.editPalette(full);
    QVERIFY(view.selectNode(onUsts, one));
    QCOMPARE(view.editedPalette(), full);
    QVERIFY(view.selectNode(one));
    QCOMPARE(view.editedPalette(), full);
    // A list is no cue, and back to the same one is no other.
    QVERIFY(view.selectNode(list));
    QCOMPARE(view.editedPalette(), full);
    QVERIFY(view.selectNode(one));
    view.reload();
    QCOMPARE(view.editedPalette(), full);

    // Another cue: closed, with what was set in it kept.
    m_doc->palette(full)->setValue(128);
    QVERIFY(view.selectNode(two));
    QCOMPARE(view.editedPalette(), QLCPalette::invalidId());
    QVERIFY(view.lookEditor()->isHidden());
    QCOMPARE(m_doc->palette(full)->value().toInt(), 128);
    // And it doesn't come back with the cue.
    QVERIFY(view.selectNode(one));
    QVERIFY(view.lookEditor()->isHidden());

    // Opened again there, it is that cue's: the arrows close it too.
    QVERIFY(view.selectNode(two));
    view.editPalette(full);
    QCOMPARE(view.editedPalette(), full);
    tree->setFocus();
    for (int i = 0; i < 10 && (view.currentCueId() == two || view.currentCueId() == ShowTree::invalidId()); i++)
        QTest::keyClick(tree, Qt::Key_Up);
    QCOMPARE(view.currentCueId(), one);
    QVERIFY(view.lookEditor()->isHidden());

    // A typed cue, and a hit.
    view.editPalette(full);
    QVERIFY2(view.runCommand("cue 2"), qPrintable(view.commandMessage()));
    QCOMPARE(view.currentCueId(), two);
    QVERIFY(view.lookEditor()->isHidden());
    view.editPalette(full);
    QVERIFY(view.selectNode(hit));
    QVERIFY(view.lookEditor()->isHidden());

    // Moved with the keyboard inside the page (a board's Next): the tree has it.
    QVERIFY(view.selectNode(one));
    view.editPalette(full);
    QWidget *in = view.lookEditor()->findChild<QLineEdit *>();
    QVERIFY(in != nullptr);
    in->setFocus();
    QVERIFY(view.lookEditor()->isAncestorOf(QApplication::focusWidget()));
    QVERIFY(view.selectNode(two));
    QVERIFY(view.lookEditor()->isHidden());
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(tree));

    // Opened with a list selected: the cue gone to next has its page to itself.
    QVERIFY(view.selectNode(list));
    view.editPalette(full);
    QCOMPARE(view.editedPalette(), full);
    QVERIFY(view.selectNode(one));
    QVERIFY(view.lookEditor()->isHidden());
}

void ShowTreeView_Test::anAnswerGoesWhenTheSelectionMovesOn()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Fall"), "Act 1", ListMode::NonTracking);
    QList<quint32> cues;
    for (const char *number : { "1", "2", "3" })
    {
        cues << st->addCueNumbered(list, number, QString("Cue %1").arg(number));
        FixtureGroup *lights = group(QString("Lights %1").arg(number), number[0] - '1', 1);
        QVERIFY(st->setLayerLook(cues.last(), st->addLayer(cues.last(), groupTarget(lights->id())),
                                 st->lookForPalette(dimmer(255, QString("Full %1").arg(number)))));
    }
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.findChild<QTreeWidget *>("stTree");
    QVERIFY(view.selectNode(cues[0]));

    // An answer about cue 1, then a click on cue 2: it is not about that one.
    QVERIFY2(view.runCommand("fade 3"), qPrintable(view.commandMessage()));
    QVERIFY(!view.commandMessage().isEmpty());
    QTest::qWait(20);
    QVERIFY(!view.commandMessage().isEmpty());
    QVERIFY(view.selectNode(cues[1]));
    QCOMPARE(view.commandMessage(), QString());

    // The arrows too.
    QVERIFY(view.runCommand("fade 4"));
    QVERIFY(!view.commandMessage().isEmpty());
    QTest::keyClick(tree, Qt::Key_Down);
    QVERIFY(view.currentCueId() != cues[1] || view.currentKind() != ShowTreeView::CueNode);
    QCOMPARE(view.commandMessage(), QString());

    // The line's own move: its answer stands there, about where it went.
    QVERIFY(view.runCommand("cue 9"));
    const QString said = view.commandMessage();
    QVERIFY2(said.contains("New cue"), qPrintable(said));
    QTest::qWait(20);
    QCOMPARE(view.commandMessage(), said);
    view.reload();                              // the tree built again, the same cue selected
    QCOMPARE(view.commandMessage(), said);
    QVERIFY(view.selectNode(cues[0]));
    QCOMPARE(view.commandMessage(), QString());

    // A question still waits for its y or n, and can be read.
    view.runCommand("copy cue 1 to 2");
    QVERIFY(view.isCommandAsking());
    const QString question = view.commandMessage();
    QVERIFY(view.selectNode(cues[2]));
    QCOMPARE(view.commandMessage(), question);
    view.runCommand("n");
}

void ShowTreeView_Test::anotherShowDropsTheLinesAnswerAndItsQuestion()
{
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    QLineEdit *line = view.commandLine();
    // Cue 1 with a layer and cue 2 with another: the same ids each time, as in two saves of one show.
    auto show = [&]() {
        for (int i = 0; m_doc->fixtures().size() < m_fixtures.size(); ++i)
        {
            Fixture *fxi = new Fixture(m_doc);
            fxi->setAddress(quint32(i));
            fxi->setChannels(1);
            QVERIFY(m_doc->addFixture(fxi, m_fixtures.at(i)));
        }
        const quint32 list = st->addCueList(st->addProduction("Fall"), "Act 1", ListMode::NonTracking);
        for (const char *number : { "1", "2" })
        {
            const quint32 cue = st->addCueNumbered(list, number, QString("Cue %1").arg(number));
            FixtureGroup *lights = group(QString("Lights %1").arg(number), number[0] == '1' ? 0 : 2, 1);
            QVERIFY(st->setLayerLook(cue, st->addLayer(cue, groupTarget(lights->id())),
                                     st->lookForPalette(dimmer(255, QString("Full %1").arg(number)))));
        }
        view.reload();
        QVERIFY(view.selectNode(st->cueList(list)->cues.first().id));
    };

    show();
    QVERIFY2(view.runCommand("cue 5"), qPrintable(view.commandMessage()));
    QVERIFY(view.commandMessage().contains("New cue"));
    m_doc->clearContents();
    QCOMPARE(view.commandMessage(), QString());

    show();
    view.runCommand("copy cue 1 to 2");
    QVERIFY2(view.isCommandAsking(), qPrintable(view.commandMessage()));
    QCOMPARE(line->placeholderText(), QString("y or n"));
    m_doc->clearContents();
    QCOMPARE(view.commandMessage(), QString());
    QVERIFY(!view.isCommandAsking());
    QVERIFY(line->placeholderText().startsWith("Type a command"));
    show();
    const int depth = st->undoDepth();
    view.runCommand("y");
    QCOMPARE(st->undoDepth(), depth);

    // An error goes too, and a page it answered with.
    QVERIFY(!view.runCommand("cue 1 to nowhere"));
    QVERIFY(!view.commandMessage().isEmpty());
    QVERIFY(view.runCommand("groups"));
    QVERIFY(view.isHelpShown());
    m_doc->clearContents();
    QCOMPARE(view.commandMessage(), QString());
    QVERIFY(!view.isHelpShown());
}

/* `copy cue … to …` on a cue that has something asks in the line: nothing
   runs until y; n, Esc or another line leaves it as it was. What only makes
   something new doesn't ask. */
void ShowTreeView_Test::aCopyOverSomethingAsksInTheLine()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *steps = group("Steps", 2, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Fall");
    const quint32 list = st->addCueList(prod, "Act 1", ListMode::NonTracking);
    const quint32 c1 = st->addCueNumbered(list, "1", "Opener");
    QVERIFY(st->setLayerLook(c1, st->addLayer(c1, groupTarget(towers->id())), st->lookForPalette(blue)));
    const quint32 c2 = st->addCueNumbered(list, "2", "Verse");
    QVERIFY(st->setLayerLook(c2, st->addLayer(c2, groupTarget(steps->id())), st->lookForPalette(full)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QLineEdit *line = view.commandLine();
    const QString plain = line->placeholderText();
    const int depth = st->undoDepth();
    auto type = [&](const QString &text) {
        line->setText(text);
        QTest::keyClick(line, Qt::Key_Return);
    };

    // It asks, in the line's own message, and the line is empty for the answer.
    type("copy cue 1 to 2");
    QVERIFY2(view.isCommandAsking(), qPrintable(view.commandMessage()));
    QVERIFY2(view.commandMessage().contains("Verse") && view.commandMessage().contains("y"),
             qPrintable(view.commandMessage()));
    QVERIFY(line->text().isEmpty());
    QCOMPARE(line->placeholderText(), QString("y or n"));
    QCOMPARE(st->undoDepth(), depth);
    const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
    if (!shotDir.isEmpty())
    {
        QTest::qWait(50);       // the message's own height
        view.grab().save(QDir(shotDir).filePath("copy-cue-asks.png"));
    }

    // Tab has nothing to complete now, and doesn't wipe the question away.
    const QString question = view.commandMessage();
    QTest::keyClick(line, Qt::Key_Tab);
    QVERIFY(view.isCommandAsking() && line->text().isEmpty());
    QCOMPARE(view.commandMessage(), question);

    // n: nothing changed, and the line is as it was.
    type("n");
    QVERIFY(!view.isCommandAsking());
    QCOMPARE(line->placeholderText(), plain);
    QCOMPARE(st->undoDepth(), depth);
    QVERIFY(st->cue(c2)->layer(st->cue(c2)->layers.first().id)->target == groupTarget(steps->id()));

    // Esc is a no too, and doesn't leave the line.
    type("copy cue 1 to 2");
    QVERIFY(view.isCommandAsking());
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(!view.isCommandAsking());
    QCOMPARE(st->undoDepth(), depth);
    QCOMPARE(line->placeholderText(), plain);

    // Another line: the question is gone, and a y after it does nothing.
    type("copy cue 1 to 2");
    type("cue 1");
    QVERIFY(!view.isCommandAsking());
    QCOMPARE(line->placeholderText(), plain);
    QVERIFY(!view.runCommand("y"));
    QCOMPARE(st->undoDepth(), depth);

    // y: done, one undo step, and the copy is what is selected.
    line->clear();
    type("copy cue 1 to 2");
    type("y");
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QVERIFY(st->cue(c2)->layers.first().target == groupTarget(towers->id()));
    QCOMPARE(st->cue(c2)->name, QString("Verse"));          // it keeps its own name
    QCOMPARE(view.currentId(), c2);
    // ⌥↑ brings the command back, not the y.
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Up, Qt::AltModifier);
    QCOMPARE(line->text(), QString("copy cue 1 to 2"));
    line->clear();
    QVERIFY(st->undo());
    QVERIFY(st->cue(c2)->layers.first().target == groupTarget(steps->id()));

    // `anyway`, and a number no cue has: no question.
    QVERIFY(view.runCommand("copy cue 1 to 2 anyway"));
    QVERIFY(view.runCommand("copy cue 1 to 3"));
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QCOMPARE(view.currentId(), st->cueList(list)->cues.last().id);
    // Two cues trade places: the row stays, what it holds is the other's.
    QVERIFY(view.runCommand("cue 1"));
    QVERIFY2(view.tree()->currentItem()->text(0).contains("Opener"), qPrintable(view.tree()->currentItem()->text(0)));
    QVERIFY2(view.runCommand("swap 1 2"), qPrintable(view.commandMessage()));
    QVERIFY2(view.tree()->currentItem()->text(0).startsWith("1")
                 && view.tree()->currentItem()->text(0).contains("Verse"),
             qPrintable(view.tree()->currentItem()->text(0)));
    // A layer moved: the cue it is in now is selected, with it.
    QVERIFY2(view.runCommand("cue 3") && view.runCommand("Steps colour Blue") && view.runCommand("move layer Steps to 1"),
             qPrintable(view.commandMessage()));
    QCOMPARE(st->cueList(list)->cues.first().layers.count(), 2);
    QCOMPARE(view.currentCueId(), st->cueList(list)->cues.first().id);
    // A production copied to a new name is selected.
    QVERIFY(view.runCommand("copy production \"Fall\" to \"Spring\""));
    QVERIFY(st->production(view.currentId()) != nullptr);
    QCOMPARE(st->production(view.currentId())->name, QString("Spring"));
}

/* Copy Colour to Cues… on a look's row: what `copy Towers colour to 2 thru 3`
   does, with the same question, and the line you could have typed after. */
void ShowTreeView_Test::copyLookToCuesFromTheMenu()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *steps = group("Steps", 2, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 red = colour(Qt::red, "Red");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const Target tgt = groupTarget(towers->id());
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    const quint32 l1 = st->addLayer(c1, tgt);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));
    const quint32 s1 = st->addLayer(c1, groupTarget(steps->id()));
    QVERIFY(st->setLayerLook(c1, s1, st->lookForPalette(red)));
    const quint32 c2 = st->addCueNumbered(list, "2", "Two");
    const quint32 c3 = st->addCueNumbered(list, "3", "Three");
    QVERIFY(st->setLayerLook(c3, st->addLayer(c3, tgt), st->lookForPalette(red)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    QStringList asked;
    bool yes = false;
    view.setConfirm([&](const QString &title, const QString &text, const QString &) {
        asked << title + ": " + text;
        return yes;
    });
    auto item = [&](QMenu *menu) -> QAction * {
        for (QAction *a : menu->actions())
            if (a->objectName() == "stCopyLookTo")
                return a;
        return nullptr;
    };
    auto ask = [&](const QString &key, const QString &cues) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QMenu menu;
        view.fillAttributeMenu(&menu, c1, l1, tgt, tgt, key);
        QAction *a = item(&menu);
        if (a == nullptr || !a->isEnabled())
            return false;
        a->trigger();
        QLineEdit *to = view.findChild<QLineEdit *>("stPickerCues");
        if (to == nullptr)
            return false;
        to->setText(cues);
        view.findChild<QPushButton *>("stPickerApply")->click();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return true;
    };

    // Not set here: greyed, and says why.
    {
        QMenu menu;
        view.fillAttributeMenu(&menu, c1, l1, tgt, tgt, KeyDimmer);
        QVERIFY(item(&menu) != nullptr);
        QCOMPARE(item(&menu)->text(), QString("Copy Dimmer to Cues…"));
        QVERIFY(!item(&menu)->isEnabled());
        QVERIFY(item(&menu)->toolTip().contains("isn't set here"));
    }

    // Cue 2 has nothing there: no question. The line you could have typed.
    int depth = st->undoDepth();
    QVERIFY(ask(KeyColour, "2"));
    QVERIFY2(asked.isEmpty(), qPrintable(asked.join('\n')));
    const QLabel *no = view.findChild<QLabel *>("stPickerCuesWhy");
    QVERIFY2(st->undoDepth() == depth + 1, qPrintable(no != nullptr ? no->text() : QString()));
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(st->cue(c2)->layers.first().look(KeyColour)->palettes, QList<quint32>({ blue }));
    QCOMPARE(view.typedLine(), QString("copy Towers colour to 2"));

    // Cue 3 is red: it asks; Cancel leaves it, Replace replaces it, in one step.
    depth = st->undoDepth();
    QVERIFY(ask(KeyColour, "2 thru 3"));
    QCOMPARE(asked.count(), 1);
    QVERIFY2(asked.first().startsWith("Copy Colour to Cues: "), qPrintable(asked.first()));
    QCOMPARE(st->undoDepth(), depth);
    QVERIFY(!view.isCommandAsking());
    yes = true;
    QVERIFY(ask(KeyColour, "2-3"));             // a dash between two numbers is thru
    QCOMPARE(asked.count(), 2);
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(st->cue(c3)->layers.first().look(KeyColour)->palettes, QList<quint32>({ blue }));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c3)->layers.first().look(KeyColour)->palettes, QList<quint32>({ red }));

    // No such cue: nothing runs, the strip comes back with what was typed and why.
    depth = st->undoDepth();
    QVERIFY(ask(KeyColour, "Towers"));
    QCOMPARE(st->undoDepth(), depth);
    QLineEdit *to = view.findChild<QLineEdit *>("stPickerCues");
    QVERIFY(to != nullptr);
    QCOMPARE(to->text(), QString("Towers"));
    QVERIFY(!view.findChild<QLabel *>("stPickerCuesWhy")->text().isEmpty());
    const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
    if (!shotDir.isEmpty())
        view.grab().save(QDir(shotDir).filePath("copy-look-to-cues.png"));
    view.findChild<QPushButton *>("stPickerCancel")->click();
    QCOMPARE(st->undoDepth(), depth);
}

/* One command line (AI_ASSIST.md section 7): a command runs as typed; a typo
   puts the corrected command in the line (nothing runs; Enter runs it, Esc
   puts back what was typed); plain words with AI Assist off say where to
   turn it on, and in Operate say AI Assist is Design's and ask no one. */
void ShowTreeView_Test::oneCommandLineSpellChecksAndHintsAtAi()
{
    QSettings().setValue(QStringLiteral("ai/enabled"), false);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLineEdit *line = view.commandLine();
    QVERIFY(line != nullptr);

    // It parses: runs, exactly as before.
    QVERIFY(view.runCommand("help"));
    QVERIFY(view.isHelpShown());

    // A typo: the corrected line is put in the line, and nothing ran.
    line->setText("hlep");
    QVERIFY(!view.runCommand("hlep"));
    QCOMPARE(line->text(), QStringLiteral("help"));
    QVERIFY2(view.commandMessage().contains("Did you mean"), qPrintable(view.commandMessage()));
    QVERIFY(view.commandMessage().contains("help"));
    // Esc puts back what was typed.
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Escape);
    QCOMPARE(line->text(), QStringLiteral("hlep"));
    QVERIFY(view.commandMessage().isEmpty());
    // Enter on the suggestion runs it.
    QVERIFY(!view.runCommand("hlep"));
    QCOMPARE(line->text(), QStringLiteral("help"));
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(line->text().isEmpty());
    QVERIFY(view.isHelpShown());

    // Plain words, AI Assist off in Settings: the way to turn it on. Built
    // without it, nothing is said of it: there is no such page in Settings.
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    QVERIFY(view.selectNode(st->addCue(list, -1, "One")));
    QVERIFY(!view.runCommand("please make everything blue"));
#ifdef QLC_AI_ASSIST
    QVERIFY2(view.commandMessage().contains("Settings ▸ AI Assist"), qPrintable(view.commandMessage()));
#else
    QVERIFY(!view.commandMessage().isEmpty());
    QVERIFY2(!view.commandMessage().contains("AI Assist"), qPrintable(view.commandMessage()));
#endif
    // One word of nonsense: just the parser's answer.
    QVERIFY(!view.runCommand("xyzzy"));
    QVERIFY(!view.commandMessage().contains("Settings"));
    // Operate: nothing is asked, and the line says AI Assist is Design's
    // (not a silent fail).
    m_doc->setMode(Doc::Operate);
    QVERIFY(!view.runCommand("please make everything blue"));
#ifdef QLC_AI_ASSIST
    QVERIFY2(view.commandMessage().contains("Design mode"), qPrintable(view.commandMessage()));
#else
    QVERIFY(!view.commandMessage().isEmpty());
    QVERIFY2(!view.commandMessage().contains("AI Assist"), qPrintable(view.commandMessage()));
#endif
    QVERIFY(!view.commandMessage().contains("Asking"));
    m_doc->setMode(Doc::Design);
    QVERIFY(!view.commandLine()->placeholderText().contains("AI Assist"));
}

/* The owner, 2026-12-29: "all the error from the ai work didn't go away".
   An answer in words goes with the next command that runs, with another
   selection, with Esc; one that fails leaves it to be read. */
void ShowTreeView_Test::anAiAnswerGoesWhenYouMoveOn()
{
#ifndef QLC_AI_ASSIST
    QSKIP("built without AI Assist");
#else
    HeldModel model;
    model.replies << QByteArray("{\"choices\":[{\"message\":{\"role\":\"assistant\","
                                "\"content\":\"I need more information.\"}}]}");
    QSettings().setValue(QStringLiteral("ai/enabled"), true);
    QSettings().setValue(QStringLiteral("ai/provider"), QStringLiteral("ollama"));
    QSettings().setValue(QStringLiteral("ai/endpoint"), model.endpoint());
    QSettings().setValue(QStringLiteral("ai/model"), QStringLiteral("test-model"));
    AiAssist ai(m_doc);
    ai.settingsChanged();
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Towers");
    m_doc->addFixtureGroup(g);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 one = st->addCue(list, -1, "One");
    const quint32 two = st->addCue(list, 0, "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(one));
    QLineEdit *line = view.commandLine();
    auto answer = [&view]() {
        for (QTextBrowser *b : view.findChildren<QTextBrowser *>())
            if (b->isVisible() && b->toPlainText().contains("I need more information."))
                return true;
        return false;
    };
    auto ask = [&]() {
        view.runCommand("? make all the washes in this cue blue");
        return QTest::qWaitFor(answer, 5000);
    };

    QVERIFY(ask());
    QVERIFY(!view.runCommand("Towers dimmer"));          // it didn't run
    QVERIFY(ask());
    QVERIFY(view.runCommand("Towers dimmer 50"));
    QVERIFY(!answer());
    QVERIFY(!view.commandMessage().contains("AI Assist"));

    QVERIFY(view.selectNode(one));
    QVERIFY(ask());
    QVERIFY(view.selectNode(two));
    QTRY_VERIFY(!answer());
    QVERIFY2(!view.commandMessage().contains("AI Assist"), qPrintable(view.commandMessage()));

    QVERIFY(ask());
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(!answer());
    QVERIFY2(!view.commandMessage().contains("AI Assist"), qPrintable(view.commandMessage()));

    // Opened as a terminal, all four are over the line, each under its question. The next goes there
    // too, except by its Close, which takes it away.
    CommandTerminal *terminal = view.findChild<CommandTerminal *>();
    auto kept = [terminal]() { return terminal->recordText().count("I need more information."); };
    QCOMPARE(kept(), 4);
    terminal->findChild<QToolButton *>("stTerminalOpen")->click();
    QVERIFY(terminal->isOpen());
    auto askIt = [&]() {
        view.runCommand("? make all the washes in this cue blue");
        return QTest::qWaitFor([terminal]() { return !terminal->help()->isHidden()
                                              && terminal->help()->toPlainText().contains("I need more information."); }, 5000);
    };
    QVERIFY(askIt());
    QCOMPARE(kept(), 4);
    QVERIFY(view.selectNode(one));
    QTRY_VERIFY(terminal->help()->isHidden());
    QCOMPARE(kept(), 5);
    QVERIFY(askIt());
    emit terminal->help()->anchorClicked(QUrl(QStringLiteral("ai:close")));
    QVERIFY(terminal->help()->isHidden());
    QCOMPARE(kept(), 5);
    QVERIFY2(!view.commandMessage().contains("AI Assist"), qPrintable(view.commandMessage()));
    terminal->findChild<QToolButton *>("stTerminalFold")->click();
#endif
}

/* Commands go on while AI Assist works, and what it proposes waits under them
   ("when running ai commands can I keep typing for other commands?": the
   owner, 2026-12-30). */
void ShowTreeView_Test::aProposalWaitsUnderYourCommands()
{
#ifndef QLC_AI_ASSIST
    QSKIP("built without AI Assist");
#else
    HeldModel model;
    model.replies = {
        QByteArray(R"({"choices":[{"message":{"role":"assistant","content":"","tool_calls":[{"id":"c1","type":"function",)"
                   R"("function":{"name":"set_look","arguments":"{\"targets\":[\"Towers\"],\"looks\":[{\"attribute\":\"colour\",\"value\":\"Blue\"}]}"}}]}}]})"),
        QByteArray(R"({"choices":[{"message":{"role":"assistant","content":"Towers blue."}}]})") };
    model.delayMs = 300;
    QSettings().setValue(QStringLiteral("ai/enabled"), true);
    QSettings().setValue(QStringLiteral("ai/provider"), QStringLiteral("ollama"));
    QSettings().setValue(QStringLiteral("ai/endpoint"), model.endpoint());
    QSettings().setValue(QStringLiteral("ai/model"), QStringLiteral("test-model"));
    AiAssist ai(m_doc);
    ai.settingsChanged();
    for (const char *name : { "Towers", "Steps" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        m_doc->addFixtureGroup(g);
        Fixture *fx = new Fixture(m_doc);
        fx->setName(QString("%1 1").arg(name));
        fx->setChannels(4);
        fx->setAddress(m_doc->fixturesCount() * 10);
        m_doc->addFixture(fx);
        g->assignFixture(fx->id());
    }
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(QColor(Qt::blue), QColor(Qt::black)));
    m_doc->addPalette(blue);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 one = st->addCue(list, -1, "One"), two = st->addCue(list, 0, "Two");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLineEdit *line = view.commandLine();
    auto paneSays = [&view](const char *words) {
        for (const QTextBrowser *b : view.findChildren<QTextBrowser *>())
            if (b->isVisible() && b->toPlainText().contains(QLatin1String(words)))
                return true;
        return false;
    };

    // Asked for cue 1; then they go to cue 2 and work there.
    QVERIFY(view.selectNode(one));
    QVERIFY(view.runCommand("? towers blue"));
    QVERIFY(view.selectNode(two));
    QVERIFY(view.runCommand("Steps dimmer 50"));
    QVERIFY(ai.isBusy());
    QCOMPARE(st->cue(two)->layers.count(), 1);
    // Half a line typed as it comes, and Return on their own command.
    line->setText("Steps dimmer 3");
    QTRY_VERIFY_WITH_TIMEOUT(ai.hasProposal(), 5000);
    QCOMPARE(line->text(), QStringLiteral("Steps dimmer 3"));
    line->setText("Steps dimmer 30");
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Return);
    QCOMPARE(line->text(), QString());
    QVERIFY(ai.hasProposal());
    QVERIFY(paneSays("Proposed changes to cue 1 One"));
    QCOMPARE(st->cue(one)->layers.count(), 0);

    // A command's help stands in its place: Return shows it again first.
    QVERIFY(view.runCommand("help"));
    QVERIFY(ai.hasProposal());
    if (!paneSays("Proposed changes to cue 1 One"))
        QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(paneSays("Proposed changes to cue 1 One"));
    QCOMPARE(st->cue(one)->layers.count(), 0);

    // Return on the empty line: on cue 1, where it was asked.
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(!ai.hasProposal());
    QCOMPARE(st->cue(one)->layers.count(), 1);
    QCOMPARE(st->cue(two)->layers.count(), 1);
    QCOMPARE(view.currentCueId(), one);
#endif
}

/* 0.4.1: a failed line is a typo or plain words (ShowTreeCommand::
   classifyFailure()), not both in turn: a typo gets "Did you mean" and asks
   no one; plain words -- also a line that starts as a command and goes on
   in words -- go to AI Assist (Design, on), and the line shows it is busy
   until the answer, Esc or a newer line. In Operate plain words ask no one
   and say AI Assist is Design's. */
void ShowTreeView_Test::oneCommandLineTypoOrLanguage()
{
#ifndef QLC_AI_ASSIST
    QSKIP("built without AI Assist");
#else
    HeldModel model;
    QSettings().setValue(QStringLiteral("ai/enabled"), true);
    QSettings().setValue(QStringLiteral("ai/provider"), QStringLiteral("ollama"));
    QSettings().setValue(QStringLiteral("ai/endpoint"), model.endpoint());
    QSettings().setValue(QStringLiteral("ai/model"), QStringLiteral("test-model"));
    AiAssist ai(m_doc);
    ai.settingsChanged();

    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Towers");
    m_doc->addFixtureGroup(g);
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(QColor(Qt::blue), QColor(Qt::black)));
    m_doc->addPalette(blue);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 cue = st->addCue(list, -1, "One");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cue));
    QLineEdit *line = view.commandLine();
    QAction *spinner = view.findChild<QAction *>("aiBusySpinner");
    QVERIFY(spinner != nullptr);
    QVERIFY2(line->placeholderText().contains("plain words"),
             qPrintable(QString("%1 | available %2 instance %3").arg(line->placeholderText()).arg(ai.isAvailable())
                            .arg(AiAssist::instance() == &ai)));

    // A typo: the fix in the line, nobody asked.
    QVERIFY(!view.runCommand("towrs colour blu"));
    QCOMPARE(line->text(), QStringLiteral("Towers colour Blue"));
    QVERIFY2(view.commandMessage().contains("Did you mean"), qPrintable(view.commandMessage()));
    QTest::qWait(50);
    QCOMPARE(model.requests, 0);
    line->clear();

    // Plain words: asked, and the line is busy.
    QVERIFY(view.runCommand("make the towers blue for the chorus"));
    QVERIFY2(view.commandMessage().startsWith("Asking AI Assist (test-model)"), qPrintable(view.commandMessage()));
    QVERIFY(line->actions().contains(spinner));
    QTRY_COMPARE_WITH_TIMEOUT(model.requests, 1, 3000);
    // Half a command, then words: asked too (it replaces the one in flight).
    QVERIFY(view.runCommand("Towers colour the nice blue please"));
    QTRY_COMPARE_WITH_TIMEOUT(model.requests, 2, 3000);
    QVERIFY(line->actions().contains(spinner));
    // A command typed meanwhile runs, and the spinner keeps turning.
    QVERIFY(view.runCommand("Towers colour Blue"));
    QCOMPARE(st->cue(cue)->layers.count(), 1);
    QVERIFY(line->actions().contains(spinner));
    // Esc cancels: not busy any more.
    line->setFocus();
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(!line->actions().contains(spinner));
    QVERIFY2(view.commandMessage().contains("Cancelled"), qPrintable(view.commandMessage()));

    // Operate: plain words ask no one and say so; a typo still gets its fix.
    m_doc->setMode(Doc::Operate);
    QTest::qWait(100);
    const int before = model.requests;
    QVERIFY(!view.runCommand("make the towers blue for the chorus"));
    QVERIFY2(view.commandMessage().contains("AI Assist takes plain words in Design mode only"),
             qPrintable(view.commandMessage()));
    QVERIFY(!line->actions().contains(spinner));
    QVERIFY(!view.runCommand("towrs colour blu"));
    QVERIFY(view.commandMessage().contains("Did you mean"));
    QTest::qWait(50);
    QCOMPARE(model.requests, before);
    m_doc->setMode(Doc::Design);
    line->clear();

    // QLC_SHOT_DIR: the line at three sizes -- a typo's fix, plain words
    // with AI Assist working (seconds showing), and the answer.
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        for (const QSize &size : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
        {
            const QString tag = QString("%1x%2").arg(size.width()).arg(size.height());
            view.resize(size);
            QTest::qWait(100);
            QVERIFY(!view.runCommand("towrs colour blu"));
            QTest::qWait(50);
            view.grab().save(shots + "/showtree-typo-didyoumean-" + tag + ".png");
            line->clear();
            model.replies.clear();
            QVERIFY(view.runCommand("make the towers blue for the chorus"));
            QTest::qWait(2300);
            view.grab().save(shots + "/showtree-language-busy-" + tag + ".png");
            line->setFocus();
            QTest::keyClick(line, Qt::Key_Escape);
            model.replies = { QJsonDocument(QJsonObject { { "choices", QJsonArray { QJsonObject { { "message",
                QJsonObject { { "role", "assistant" }, { "content",
                    "To make the Towers blue in the chorus: select the chorus cue, then type Towers colour Blue." } } } } } } })
                                  .toJson() };
            QVERIFY(view.runCommand("make the towers blue for the chorus"));
            QTRY_VERIFY_WITH_TIMEOUT(!line->actions().contains(spinner), 5000);
            QTest::qWait(50);
            view.grab().save(shots + "/showtree-language-answered-" + tag + ".png");
            model.replies.clear();
        }
    }

    // AI Assist off: plain words say how to turn it on.
    QSettings().setValue(QStringLiteral("ai/enabled"), false);
    ai.settingsChanged();
    const int off = model.requests;
    QVERIFY(!view.runCommand("make the towers blue for the chorus"));
    QVERIFY2(view.commandMessage().contains("Settings ▸ AI Assist"), qPrintable(view.commandMessage()));
    QTest::qWait(50);
    QCOMPARE(model.requests, off);

    for (const char *k : { "ai/enabled", "ai/provider", "ai/endpoint", "ai/model" })
        QSettings().remove(QString::fromLatin1(k));
#endif
}

/* By hand only (QLC_AI_LIVE_OLLAMA=http://127.0.0.1:11434, QLC_AI_LIVE_MODEL
   optional): the real ShowTreeView against a real model -- five lines in
   plain words and five typos, typed as the operator would, and what each
   did. Nothing is asserted about the model's words. */
void ShowTreeView_Test::liveOllamaTypoOrLanguage()
{
#ifndef QLC_AI_ASSIST
    QSKIP("built without AI Assist");
#else
    const QString endpoint = qEnvironmentVariable("QLC_AI_LIVE_OLLAMA");
    if (endpoint.isEmpty())
        QSKIP("by hand: QLC_AI_LIVE_OLLAMA=http://127.0.0.1:11434");
    QSettings().setValue(QStringLiteral("ai/enabled"), true);
    QSettings().setValue(QStringLiteral("ai/provider"), QStringLiteral("ollama"));
    QSettings().setValue(QStringLiteral("ai/endpoint"), endpoint);
    QSettings().setValue(QStringLiteral("ai/model"),
                         qEnvironmentVariable("QLC_AI_LIVE_MODEL", QStringLiteral("qwen3.6:35b-a3b-mtp-q4_K_M")));
    QSettings().setValue(QStringLiteral("ai/timeoutSec"), 240);
    AiAssist ai(m_doc);
    ai.settingsChanged();
    const QList<quint32> fixtures = m_fixtures;
    const QStringList groups { "Towers", "Steps", "FOH 3", "Cyc", "Movers", "Tops" };
    for (int i = 0; i < groups.count(); ++i)
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(groups.at(i));
        g->assignFixture(fixtures.at(i));
        m_doc->addFixtureGroup(g);
    }
    const QStringList colours { "Blue", "Red", "Amber" };
    for (const QString &c : colours)
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Color, m_doc);
        p->setName(c);
        p->setValue(QLCPalette::colorToString(QColor(c == "Blue" ? Qt::blue : c == "Red" ? Qt::red : Qt::yellow),
                                              QColor(Qt::black)));
        m_doc->addPalette(p);
    }
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 cue = st->addCue(list, -1, "Verse");
    st->addCue(list, -1, "Chorus");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cue));
    QLineEdit *line = view.commandLine();
    QAction *spinner = view.findChild<QAction *>("aiBusySpinner");
    QTextBrowser *pane = view.findChild<QTextBrowser *>("stCommandHelp");

    const QStringList lines { "make the towers blue for the chorus", "fade everything out over 5 seconds",
                              "why is FOH 3 on", "add a cue after 1 with the cyc in red",
                              "Towers colour the nice blue please", "towrs colour blu", "relase Towers",
                              "dimer 50", "go 2", "Steps colour Bleu" };
    for (const QString &l : lines)
    {
        // Typed and Enter, as the operator does (the line clears when sent).
        line->setText(l);
        line->setFocus();
        QElapsedTimer t;
        t.start();
        QTest::keyClick(line, Qt::Key_Return);
        const bool sent = line->text().isEmpty();
        const bool busy = line->actions().contains(spinner);
        const QString first = view.commandMessage();
        if (busy)
            QTRY_VERIFY_WITH_TIMEOUT(!line->actions().contains(spinner), 250000);
        QString answer = pane != nullptr && pane->isVisible() ? pane->toPlainText().simplified() : QString();
        qInfo().noquote() << QString("\nLINE  %1\n  sent=%2 busy=%3 took=%4 s\n  first: %5\n  then:  %6\n  line:  %7\n  pane:  %8")
                                 .arg(l).arg(sent).arg(busy).arg(t.elapsed() / 1000.0, 0, 'f', 1)
                                 .arg(first, view.commandMessage(), line->text(), answer.left(400));
        QTest::keyClick(line, Qt::Key_Escape);        // drop a proposal, or put back what was typed
        line->clear();
    }
    for (const char *k : { "ai/enabled", "ai/provider", "ai/endpoint", "ai/model", "ai/timeoutSec" })
        QSettings().remove(QString::fromLatin1(k));
#endif
}

void ShowTreeView_Test::commandHelpIsThereWhenAskedFor()
{
    // Open the last time, the summary of the words that was under the line.
    QSettings().setValue(QStringLiteral("showtree/commandSyntax"), true);
    const auto back = qScopeGuard([]() { QSettings().remove(QStringLiteral("showtree/commandSyntax")); });
    ShowTreeView view(nullptr, m_doc);       // an empty show
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QLineEdit *line = view.commandLine();
    QToolButton *button = view.findChild<QToolButton *>("stCommandHelpButton");
    QTextBrowser *help = view.findChild<QTextBrowser *>("stCommandHelp");
    QLabel *said = view.findChild<QLabel *>("stCommandMessage");
    QVERIFY(line != nullptr && button != nullptr && help != nullptr && said != nullptr);
    // Nothing under the line, and nothing over it until there is something to say.
    QVERIFY(view.findChild<QLabel *>("stCommandHint") == nullptr);
    auto top = [&view](const QWidget *w) { return w->mapTo(&view, QPoint(0, 0)).y(); };
    QVERIFY(view.height() - top(line) - line->height() < 12);
    QVERIFY(!view.isHelpShown() && !button->isChecked());
    QCOMPARE(said->height(), 0);
    // The empty show's page: the way in, not "select".
    QVERIFY(view.findChild<QStackedWidget *>("stInspector") != nullptr);
    QLabel *empty = qobject_cast<QLabel *>(view.findChild<QStackedWidget *>("stInspector")->currentWidget());
    QVERIFY(empty != nullptr);
    QVERIFY2(empty->text().startsWith("Start with + Production"), qPrintable(empty->text()));

    // The button: every word, and again: gone. The keyboard stays where it was.
    line->setFocus();
    QTRY_VERIFY(line->hasFocus());
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(view.isHelpShown() && button->isChecked());
    QVERIFY2(view.helpOutput().contains("release"), qPrintable(view.helpOutput()));
    QVERIFY(line->hasFocus());
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(!view.isHelpShown() && !button->isChecked());
    // F1 in the line, there and back. The line keeps its text.
    line->setText("Towers");
    QTest::keyClick(line, Qt::Key_F1);
    QVERIFY(view.isHelpShown() && button->isChecked());
    QCOMPARE(line->text(), QString("Towers"));
    QTest::keyClick(line, Qt::Key_F1);
    QVERIFY(!view.isHelpShown());
    // ? typed later in a command: just a character.
    QTest::keyClicks(line, "?");
    QVERIFY(!view.isHelpShown());
    // Typed first: the help. Esc closes it, and the button says so.
    line->clear();
    QTest::keyClicks(line, "?");
    QVERIFY(view.isHelpShown());
    QCOMPARE(line->text(), QString("?"));
    QTest::keyClick(line, Qt::Key_Escape);
    QVERIFY(!view.isHelpShown() && !button->isChecked());
    // `help fade` shows it too, for one word.
    line->setText("help fade");
    QTest::keyClick(line, Qt::Key_Return);
    QVERIFY(view.isHelpShown() && button->isChecked());
    view.setHelpShown(false);

    // An answer has a row of its own over the line, all the bar's width; the
    // line doesn't move for it.
    const int at = top(line);
    QVERIFY(!view.runCommand("opne 0.0.1"));
    QTRY_VERIFY(said->height() > 0);
    QVERIFY(top(said) + said->height() <= top(line));
    QVERIFY2(said->width() > view.width() * 9 / 10, qPrintable(QString::number(said->width())));
    QCOMPARE(top(line), at);
}

/* Q60 (UX review problem 8): a time typed on the cue page is kept when the
   focus leaves the field -- not only on Return. Clicking another cue in the
   tree, Tab, or the page moving on applies it to the cue it was typed for;
   Esc in the field puts it back. */
void ShowTreeView_Test::typedTimesAreKeptWhenFocusLeaves()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    const quint32 c2 = st->addCueNumbered(list, "2", "Two");
    const quint32 c3 = st->addCueNumbered(list, "3", "Three");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QTreeWidget *tree = view.tree();
    QDoubleSpinBox *fadeIn = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QDoubleSpinBox *fadeOut = view.findChild<QDoubleSpinBox *>("stCueFadeOut");
    // The hold is set on the Edit tab as "Next cue plays on": Auto-follow after N s.
    QDoubleSpinBox *hold = view.findChild<QDoubleSpinBox *>("stCueFollowSecs");
    QComboBox *followMode = view.findChild<QComboBox *>("stCueFollowMode");
    QVERIFY(fadeIn != nullptr && fadeOut != nullptr && hold != nullptr && followMode != nullptr);
    auto clickCue = [&](quint32 cue) {
        QTreeWidgetItem *it = nullptr;
        for (QTreeWidgetItemIterator i(tree); *i && it == nullptr; ++i)
            if ((*i)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*i)->data(0, ShowTreeView::IdRole).toUInt() == cue)
                it = *i;
        QVERIFY(it != nullptr);
        const QRect r = tree->visualItemRect(it);
        QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
    };
    auto typeIn = [&](QDoubleSpinBox *box, const QString &text) {
        QVERIFY(clickCueTabOf(&view, box));
        box->setFocus();
        QTRY_VERIFY(box->hasFocus());
        box->selectAll();
        QTest::keyClicks(box, text);
    };

    // Fade in typed, no Return, then a click on another cue: kept, on the
    // cue it was typed for; the page shows the new cue with its own.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(view.currentCueId(), c1);
    typeIn(fadeIn, "3");
    clickCue(c2);
    QCOMPARE(st->cue(c1)->fadeIn, 3000u);
    QCOMPARE(st->cue(c2)->fadeIn, 0u);
    QCOMPARE(view.currentCueId(), c2);
    QCOMPARE(fadeIn->value(), 0.0);
    // Hold then Fade out, Tab between: both kept.
    followMode->setCurrentIndex(1);
    emit followMode->activated(1);
    QCOMPARE(st->cue(c2)->hold, 0u);
    typeIn(hold, "2");
    QTest::keyClick(hold, Qt::Key_Tab);
    QCOMPARE(st->cue(c2)->hold, 2000u);
    typeIn(fadeOut, "4");
    clickCue(c3);
    QCOMPARE(st->cue(c2)->fadeOut, 4000u);
    QCOMPARE(st->cue(c3)->fadeOut, 0u);
    // The page moving on with no click (the keyboard, a command, the
    // Workbench): kept too.
    typeIn(fadeIn, "1.5");
    QVERIFY(view.selectNode(c1));
    QCOMPARE(st->cue(c3)->fadeIn, 1500u);
    QCOMPARE(st->cue(c1)->fadeIn, 3000u);
    // Stepped with the arrow keys, then a click away: kept.
    fadeOut->setFocus();
    QTRY_VERIFY(fadeOut->hasFocus());
    QTest::keyClick(fadeOut, Qt::Key_Up);
    clickCue(c2);
    QCOMPARE(st->cue(c1)->fadeOut, 1000u);
    // Each one undo step, as on Return.
    QVERIFY(st->canUndo());
    // Return still applies at once.
    typeIn(fadeIn, "5");
    QTest::keyClick(fadeIn, Qt::Key_Return);
    QCOMPARE(st->cue(c2)->fadeIn, 5000u);
    // Esc puts it back: nothing applied, not even when the focus goes.
    typeIn(fadeIn, "9");
    QTest::keyClick(fadeIn, Qt::Key_Escape);
    QCOMPARE(fadeIn->value(), 5.0);
    QCOMPARE(st->cue(c2)->fadeIn, 5000u);
    clickCue(c3);
    QCOMPARE(st->cue(c2)->fadeIn, 5000u);
    QCOMPARE(st->cue(c3)->fadeIn, 1500u);
    // Esc with nothing typed: the tab's own Esc, as before (no revert).
    QCOMPARE(view.currentCueId(), c3);
    fadeIn->setFocus();
    QTest::keyClick(fadeIn, Qt::Key_Escape);
    QCOMPARE(st->cue(c3)->hold, Function::infiniteSpeed());
}

/* "when testing a cue timing it doesn't always apply until you move away
   and come back": a time typed or stepped, with the focus still in the
   field, is what GO plays -- committed before the run takes the stage. */
void ShowTreeView_Test::aTimeNotYetLeftIsWhatGoPlays()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    st->addCueNumbered(list, "2", "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QDoubleSpinBox *fadeIn = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QDoubleSpinBox *hold = view.findChild<QDoubleSpinBox *>("stCueFollowSecs");
    QComboBox *followMode = view.findChild<QComboBox *>("stCueFollowMode");
    QVERIFY(fadeIn != nullptr && hold != nullptr && followMode != nullptr);
    QVERIFY(view.selectNode(c1));

    // Typed, no Return, the focus still there: GO.
    QVERIFY(clickCueTabOf(&view, fadeIn));
    fadeIn->setFocus();
    QTRY_VERIFY(fadeIn->hasFocus());
    fadeIn->selectAll();
    QTest::keyClicks(fadeIn, "2.5");
    QVERIFY(fadeIn->hasFocus());
    QCOMPARE(st->cue(c1)->fadeIn, 0u);
    const quint32 chaserId = st->cueList(list)->chaser;
    ShowControl::Request go;
    go.command = ShowControl::Go;
    go.chaser = chaserId;
    go.cue = QStringLiteral("1");
    QVERIFY(m_doc->showControl()->execute(go));
    QCOMPARE(st->cue(c1)->fadeIn, 2500u);
    const Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(chaserId));
    QVERIFY(chaser != nullptr);
    QCOMPARE(chaser->steps().first().fadeIn, 2500u);

    // Stepped with the arrow keys, then Play: applied too.
    m_doc->function(chaserId)->stop(FunctionParent::master());
    followMode->setCurrentIndex(1);
    emit followMode->activated(1);
    hold->setFocus();
    QTRY_VERIFY(hold->hasFocus());
    hold->selectAll();
    QTest::keyClicks(hold, "3");
    QToolButton *play = view.findChild<QToolButton *>("stPreviewPlay");
    QVERIFY(play != nullptr);
    play->click();
    QCOMPARE(st->cue(c1)->hold, 3000u);
}

void ShowTreeView_Test::aTimeTakesEitherDecimalMark()
{
    const QLocale german(QLocale::German, QLocale::Germany);
    QCOMPARE(german.decimalPoint(), QString(","));
    QCOMPARE(german.groupSeparator(), QString("."));

    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QVERIFY(view.selectNode(c1));
    QDoubleSpinBox *fadeIn = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QDoubleSpinBox *fadeOut = view.findChild<QDoubleSpinBox *>("stCueFadeOut");
    QVERIFY(fadeIn != nullptr && fadeOut != nullptr);
    auto typeIn = [&](QDoubleSpinBox *box, const QString &text) {
        QVERIFY(clickCueTabOf(&view, box));
        box->setFocus();
        QTRY_VERIFY(box->hasFocus());
        box->selectAll();
        QTest::keyClicks(box, text);
        QTest::keyClick(box, Qt::Key_Return);
    };

    for (const QLocale &loc : { german, QLocale(QLocale::English, QLocale::UnitedStates), QLocale::c() })
    {
        fadeIn->setLocale(loc);
        fadeOut->setLocale(loc);
        typeIn(fadeIn, "1.5");
        QCOMPARE(st->cue(c1)->fadeIn, 1500u);
        typeIn(fadeOut, "2,25");
        QCOMPARE(st->cue(c1)->fadeOut, 2250u);
        // Shown with the mark this language writes.
        QVERIFY2(fadeIn->text().startsWith(QStringLiteral("1") + loc.decimalPoint() + QStringLiteral("5")),
                 qPrintable(fadeIn->text()));
        typeIn(fadeIn, "3");
        QCOMPARE(st->cue(c1)->fadeIn, 3000u);
    }

    // The fade fields everywhere else (a scene's, a look's) the same.
    FadeTimeSpin spin(nullptr, QStringLiteral("scene"));
    spin.setLocale(german);
    spin.setMs(0);
    for (const QString &typed : { QStringLiteral("1.5"), QStringLiteral("1,5") })
    {
        spin.setMs(0);
        spin.selectAll();
        QTest::keyClicks(&spin, typed);
        spin.interpretText();
        QCOMPARE(spin.ms(), 1500);
        QCOMPARE(spin.QAbstractSpinBox::text(), QStringLiteral("1,50 s"));
    }
    // Its word for the default is left alone.
    spin.setMs(-1);
    QCOMPARE(spin.QAbstractSpinBox::text(), QStringLiteral("scene"));
    QCOMPARE(spin.ms(), -1);
    QCOMPARE(SecondsSpinBox::withDecimalPoint(QStringLiteral("1,5"), QLocale::c()), QStringLiteral("1.5"));
    QCOMPARE(SecondsSpinBox::withDecimalPoint(QStringLiteral("1.5"), german), QStringLiteral("1,5"));
}

void ShowTreeView_Test::theHeaderFoldsUnderMore()
{
    ShowTreeView view(nullptr, m_doc);
    view.resize(1600, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QToolButton *more = view.findChild<QToolButton *>("stMore");
    QVERIFY(more != nullptr && more->menu() != nullptr);
    QStringList names;
    for (QAction *a : more->menu()->actions())
        names << a->text();
    QCOMPARE(names, QStringList({ "+ Production", "+ Sub-cue", "+ Hit", "Merge", "Cue Sheet…" }));
    QVERIFY(!view.findChild<QToolButton *>("stNewSubCue")->isVisible());
    QVERIFY(!view.findChild<QToolButton *>("stMerge")->isVisible());

    // An empty show: + Production on the bar as well.
    QToolButton *prod = view.findChild<QToolButton *>("stNewProduction");
    QVERIFY(m_doc->showTree()->productions().isEmpty());
    QVERIFY(prod->isVisible());
    m_doc->showTree()->addProduction("Spring Show");
    QTRY_VERIFY(!prod->isVisible());     // the tree follows the controller
    // The menu still offers it.
    QVERIFY(more->menu()->actions().first()->isEnabled());

    // Q90: a show made here has nothing to upgrade, its lists' own chasers
    // included.
    QToolButton *upgrade = view.findChild<QToolButton *>("stUpgradeShow");
    QVERIFY(upgrade != nullptr);
    m_doc->showTree()->addCueList(m_doc->showTree()->productions().first().id, "01-Everybody Scream");
    QTest::qWait(50);
    QTRY_VERIFY(!upgrade->isVisible());
    // ... and a chaser of the show's own brings it back while it's there.
    Chaser *old = new Chaser(m_doc);
    old->setName("Old cues");
    QVERIFY(m_doc->addFunction(old));
    QTRY_VERIFY(upgrade->isVisible());
    QVERIFY(m_doc->deleteFunction(old->id()));
    QTRY_VERIFY(!upgrade->isVisible());
}

/* Q93: a cue's right-click keeps what acts on a selection. Duplicate (⌘D)
   is there once, not also "Duplicate cue"; the base cue and Include cue
   are on the cue's page; Mode is one submenu (Branson, 2026-10-29: "I
   don't seem to be able to make it non tracking"); + Production only on
   a production or empty space. */
void ShowTreeView_Test::aCuesRightClickIsShort()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L");
    const quint32 c1 = st->addCue(list, -1, "One");
    st->addCue(list, 0, "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    auto menuOn = [&](const QPoint &pos) {
        QStringList texts;
        ModalCloser closer([&](QWidget *w) {
            if (QMenu *m = qobject_cast<QMenu *>(w))
            {
                for (QAction *a : m->actions())
                    if (!a->isSeparator())
                        texts << a->text();
                m->close();
                return true;
            }
            return false;
        });
        QMetaObject::invokeMethod(&view, "slotTreeContextMenu", Q_ARG(QPoint, pos));
        return texts;
    };

    QVERIFY(view.selectNode(c1));
    const QStringList cue = menuOn(tree->visualItemRect(cueRow(tree, c1)).center());
    QVERIFY2(!cue.isEmpty(), "no menu on a cue");
    QVERIFY2(cue.contains("Duplicate"), qPrintable(cue.join(" | ")));
    QVERIFY2(cue.contains("Skip, Blocking && Mode"), qPrintable(cue.join(" | ")));
    for (const char *gone : { "Duplicate cue", "Make the base cue", "Not the base cue",
                              "Include cue", "Track", "Block", "Cue-only", "+ Production…" })
        QVERIFY2(!cue.contains(QString::fromUtf8(gone)), gone);

    // Empty space: + Production.
    const QStringList empty = menuOn(QPoint(10, tree->viewport()->height() - 5));
    QVERIFY2(empty.contains(QString::fromUtf8("+ Production…")), qPrintable(empty.join(" | ")));
}

/* CHANGELOG 0.2.2 (Q75), "One production, nothing to choose": no Current,
   switcher or "· main" with a single production, and GO plays its list. */
void ShowTreeView_Test::oneProductionHasNothingToChooseAndGoPlaysIt()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    st->setLayerLook(c1, st->addLayer(c1, t), st->lookForPalette(full));
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(chaser != nullptr);

    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QPushButton *current = view.findChild<QPushButton *>("stProdCurrent");
    QVERIFY(current != nullptr);
    QVERIFY(view.selectNode(prod));
    QVERIFY(!current->isVisible());
    for (const QString &row : treeText(view.tree()))
        QVERIFY2(!row.contains("current") && !row.contains(QString::fromUtf8("· main")), qPrintable(row));

    // GO (show control's, as ⌘↩ and the Run tab send it): its list plays.
    view.selectNode(list);                                  // no preview of the cue
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    const QHash<quint32, uchar> v = settleDmx(m_doc);         // the timer, stepped by hand
    QVERIFY(chaser->isRunning());
    QCOMPARE(int(v[0]), 255);
    QCOMPARE(int(v[1]), 255);
    chaser->stop(FunctionParent::master());
    settleDmx(m_doc);

    // A second production: Current is back on the page.
    const quint32 prod2 = st->addProduction("Spring");
    st->addCueList(prod2, "Opener", ListMode::Tracking);
    QVERIFY(view.selectNode(prod));
    QVERIFY(current->isVisible());
    view.hide();
}

/* CHANGELOG 0.2.2: "Renumber this level… numbers a level ... and asks first
   while OSC/MSC is listening". */
void ShowTreeView_Test::renumberThisLevelAsksFirstWhileShowControlListens()
{
    const bool oscWas = ShowControlListener::oscEnabled(), mscWas = ShowControlListener::mscEnabled();
    const int portWas = ShowControlListener::oscPort(), deviceWas = ShowControlListener::mscDeviceId();
    auto restore = qScopeGuard([=]() { ShowControlListener::setSettings(oscWas, portWas, mscWas, deviceWas); });
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    st->addCue(list, 0, "Two");
    st->addCue(list, 1, "Three");
    auto numbers = [st, list]() {
        QStringList out;
        const CueList *l = st->cueList(list);
        for (int i = 0; i < l->cues.count(); ++i)
            out << st->cueNumber(*l, i);
        return out;
    };
    const QStringList before = numbers();
    QCOMPARE(before, QStringList({ "1", "2", "3" }));
    ShowTreeView view(nullptr, m_doc);

    // The dialog: from 10 in tens, OK; the question after it: @a yes.
    auto answer = [](bool yes) {
        return [yes](QWidget *w) {
            if (QMessageBox *mb = qobject_cast<QMessageBox *>(w))
            {
                mb->button(yes ? QMessageBox::Yes : QMessageBox::No)->click();
                return true;
            }
            QSpinBox *from = w->findChild<QSpinBox *>("stRenumberStart");
            QSpinBox *by = w->findChild<QSpinBox *>("stRenumberStep");
            QDialog *dlg = qobject_cast<QDialog *>(w);
            if (from == nullptr || by == nullptr || dlg == nullptr)
                return false;
            from->setValue(10);
            by->setValue(10);
            dlg->accept();
            return true;
        };
    };

    // OSC on: asked, and No changes nothing (not even an undo step).
    ShowControlListener::setSettings(true, portWas, false, deviceWas);
    const QString undoBefore = st->undoText();
    {
        ModalCloser no(answer(false));
        QVERIFY(!view.renumberLevel(c1));
        QCOMPARE(no.seen.count(), 2);
        QVERIFY2(no.seen.last().contains("Show control (OSC / MSC) is listening"), qPrintable(no.seen.last()));
        QVERIFY2(no.seen.last().contains(QString::fromUtf8("1 → 10")), qPrintable(no.seen.last()));
    }
    QCOMPARE(numbers(), before);
    QCOMPARE(st->undoText(), undoBefore);

    // MSC on: asked too; Yes renumbers.
    ShowControlListener::setSettings(false, portWas, true, deviceWas);
    {
        ModalCloser yes(answer(true));
        QVERIFY(view.renumberLevel(c1));
        QCOMPARE(yes.seen.count(), 2);
    }
    QCOMPARE(numbers(), QStringList({ "10", "20", "30" }));
    QVERIFY(st->undo());

    // Nothing listening: the dialog only.
    ShowControlListener::setSettings(false, portWas, false, deviceWas);
    {
        ModalCloser quiet(answer(true));
        QVERIFY(view.renumberLevel(c1));
        QCOMPARE(quiet.seen.count(), 1);
    }
    QCOMPARE(numbers(), QStringList({ "10", "20", "30" }));
}

/* Renumber Song… (2026-11-12): a song row's right-click, and a cue's when
   the selection is every cue of one song; its dialog renumbers each part
   1, 2, 3… in one undo step. */
void ShowTreeView_Test::renumberSongFromTheSongMenu()
{
    const bool oscWas = ShowControlListener::oscEnabled(), mscWas = ShowControlListener::mscEnabled();
    const int portWas = ShowControlListener::oscPort(), deviceWas = ShowControlListener::mscDeviceId();
    auto restore = qScopeGuard([=]() { ShowControlListener::setSettings(oscWas, portWas, mscWas, deviceWas); });
    ShowControlListener::setSettings(false, portWas, false, deviceWas);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "Show", ListMode::Tracking);
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::ShowPartIteration));
    st->addSection(list, "Preshow");                                // 0.0.1
    const quint32 a = st->addSection(list, "Entrance");             // 1.0.1
    st->renameNode(a, "A");
    const quint32 b = st->addCue(list, 1, "B");                     // 1.0.2
    const quint32 c = st->addCue(list, 2, "C");                     // 1.0.3
    st->addSection(list, "Finale");                                 // 2.0.1
    Cue cb = *st->cue(b);
    cb.number = "1.0.5";
    QVERIFY(st->setCue(cb));
    Cue cc = *st->cue(c);
    cc.number = "1.0.9";
    QVERIFY(st->setCue(cc));
    auto numbers = [st, list]() {
        QStringList out;
        const CueList *l = st->cueList(list);
        for (int i = 0; i < l->cues.count(); ++i)
            out << st->cueNumber(*l, i);
        return out;
    };
    QCOMPARE(numbers(), QStringList({ "0.0.1", "1.0.1", "1.0.5", "1.0.9", "2.0.1" }));

    ShowTreeView view(nullptr, m_doc);
    QTreeWidgetItem *songRow = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::SectionNode
            && (*it)->text(0).contains("Entrance"))
            songRow = *it;
    QVERIFY(songRow != nullptr);
    view.tree()->setCurrentItem(songRow);

    // The song row: Renumber Song…, and no Renumber This Level… beside it.
    {
        QMenu menu;
        view.fillTreeMenu(&menu, songRow);
        QAction *item = menu.findChild<QAction *>("stRenumberSong");
        QVERIFY(item != nullptr && item->isEnabled());
        QCOMPARE(item->text(), QString::fromUtf8("Renumber Song…"));
        QVERIFY(menu.findChild<QAction *>("stRenumberLevel") == nullptr);
        const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
        if (!shotDir.isEmpty())
        {
            menu.ensurePolished();
            menu.adjustSize();
            menu.grab().save(shotDir + "/song-menu-after.png");
            item->setVisible(false);                    // the menu before
            menu.adjustSize();
            menu.grab().save(shotDir + "/song-menu-before.png");
            item->setVisible(true);
        }

        // Its dialog lists the changes; OK renumbers.
        ModalCloser ok([shotDir](QWidget *w) {
            QDialog *dlg = qobject_cast<QDialog *>(w);
            QLabel *preview = w->findChild<QLabel *>("stRenumberPreview");
            if (dlg == nullptr || preview == nullptr || w->findChild<QCheckBox *>("stRenumberWholePoints") == nullptr)
                return false;
            if (!preview->text().contains(QString::fromUtf8("1.0.5 → 1.0.2  B")))
                return false;                                   // old → new, then the cue's name
            if (!preview->text().contains(QString::fromUtf8("1.0.9 → 1.0.3  C")))
                return false;
            if (!shotDir.isEmpty())
                dlg->grab().save(shotDir + "/renumber-song-dialog-after.png");
            dlg->accept();
            return true;
        });
        item->trigger();
        QCOMPARE(ok.seen.count(), 1);
    }
    QCOMPARE(numbers(), QStringList({ "0.0.1", "1.0.1", "1.0.2", "1.0.3", "2.0.1" }));
    QCOMPARE(st->undoText(), QString("Renumber song"));
    QVERIFY(st->undo());
    QCOMPARE(numbers(), QStringList({ "0.0.1", "1.0.1", "1.0.5", "1.0.9", "2.0.1" }));

    // Every cue of the song selected: the cue menu has it too; two of its
    // three cues: not.
    view.tree()->clearSelection();
    QVERIFY(view.selectNode(a));
    QTreeWidgetItem *rowA = view.tree()->currentItem();
    QVERIFY(view.selectNode(c));
    QTreeWidgetItem *rowC = view.tree()->currentItem();
    rowA->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, rowC);
        QVERIFY(menu.findChild<QAction *>("stRenumberSong") == nullptr);
    }
    QVERIFY(view.selectNode(b));
    QTreeWidgetItem *rowB = view.tree()->currentItem();
    rowA->setSelected(true);
    rowC->setSelected(true);
    QCOMPARE(view.selectedCues().count(), 3);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, rowB);
        QVERIFY(menu.findChild<QAction *>("stRenumberSong") != nullptr);
    }
    // Without the dialog (from 10 in tens).
    ShowTree::Section song;
    quint32 songList = ShowTree::invalidId();
    QVERIFY(view.cuesAreOneSong({ a, b, c }, &songList, &song));
    QCOMPARE(songList, list);
    QVERIFY(view.renumberSong(list, song, 10, 10, true, false));
    QCOMPARE(numbers(), QStringList({ "0.0.1", "1.0.10", "1.0.20", "1.0.30", "2.0.1" }));

    // Manual numbering: greyed, saying why.
    QVERIFY(st->setNumbering(prod, ShowTree::Numbering::Manual));
    QVERIFY(st->addSection(list, "By hand", a) == a);
    QCoreApplication::processEvents();
    songRow = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::SectionNode)
            songRow = *it;
    QVERIFY(songRow != nullptr);
    view.tree()->setCurrentItem(songRow);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, songRow);
        QAction *item = menu.findChild<QAction *>("stRenumberSong");
        QVERIFY(item != nullptr && !item->isEnabled());
        QVERIFY(item->toolTip().contains("Manual"));
    }
}

/* CHANGELOG [0.2.2] "One word per idea, part 2": the busking Looks are now
   Hits -- "+ Hit, the Hits section, Adopt as a hit, Copy to a hit". A cue's
   right-click says Copy to a hit, a Library scene's says Adopt as a hit,
   neither says "look", and each one makes a hit. */
void ShowTreeView_Test::theHitMenusSayHit()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    Scene *old = new Scene(m_doc);
    old->setName("Old Busk");
    old->addFixtureGroup(towers->id());
    old->addPalette(full);
    m_doc->addFunction(old);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::Tracking);
    const quint32 one = st->addCue(list, -1, "One");
    QVERIFY(st->setLayerLook(one, st->addLayer(one, groupTarget(towers->id())), st->lookForPalette(full)));
    auto hits = [st, prod]() {
        QList<quint32> out;
        if (const CueList *l = st->cueList(st->looksSection(prod)))
            for (const Cue &c : l->cues)
                out << c.id;
        return out;
    };

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });

    // Right-click: the action with @p name, its text read and triggered.
    auto viaMenu = [](const char *slot, QObject *target, const QPoint &pos, const QString &name) {
        QString text;
        QStringList all;
        ModalCloser closer([&](QWidget *w) {
            QMenu *menu = qobject_cast<QMenu *>(w);
            if (menu == nullptr)
                return false;
            for (QAction *a : menu->actions())
                all << a->text();
            for (QAction *a : menu->actions())
                if (a->objectName() == name)
                {
                    text = a->text();
                    menu->close();
                    a->trigger();
                    return true;
                }
            menu->close();
            return true;
        });
        QMetaObject::invokeMethod(target, slot, Q_ARG(QPoint, pos));
        return text.isEmpty() ? QStringLiteral("(none of: %1)").arg(all.join(" | ")) : text;
    };

    // A cue: Copy to a hit.
    view.tree()->expandAll();
    QTreeWidgetItem *row = cueRow(view.tree(), one);
    QVERIFY(row != nullptr);
    view.tree()->scrollToItem(row);
    QVERIFY(view.selectNode(one));
    const QList<quint32> before = hits();
    const QString copy = viaMenu("slotTreeContextMenu", &view,
                                 view.tree()->visualItemRect(row).center(), "stCopyToLook");
    QCOMPARE(copy, QString("Copy to a Hit"));
    QVERIFY(!copy.contains("look", Qt::CaseInsensitive));
    const QList<quint32> afterCopy = hits();
    QCOMPARE(afterCopy.count(), before.count() + 1);
    QCOMPARE(st->cue(afterCopy.last())->name, QString("One"));

    // A scene in the Library: Adopt as a hit.
    QTreeWidgetItem *sceneRow = nullptr;
    for (QTreeWidgetItemIterator it(view.library()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibFunction
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == old->id())
            sceneRow = *it;
    QVERIFY(sceneRow != nullptr);
    for (QTreeWidgetItem *p = sceneRow->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    view.library()->scrollToItem(sceneRow);
    const QString adopt = viaMenu("slotLibraryContextMenu", &view,
                                  view.library()->visualItemRect(sceneRow).center(), "stAdoptAsLook");
    QCOMPARE(adopt, QString("Adopt as a Hit"));
    QVERIFY(!adopt.contains("look", Qt::CaseInsensitive));
    const QList<quint32> afterAdopt = hits();
    QCOMPARE(afterAdopt.count(), afterCopy.count() + 1);
    QCOMPARE(st->cue(afterAdopt.last())->name, QString("Old Busk"));
}

/* CHANGELOG [0.2.2] Move in black: the show's switch is the Show Tree's MIB
   button, "MIB · n while pre-positioning". A running chaser whose next step
   lights a dark mover, the show's MIB on: the button reads "MIB · 1"; off,
   nothing pre-positioned, plain "MIB". */
void ShowTreeView_Test::theMibButtonCountsWhatItPrePositions()
{
    // A mover: Pan and a master Dimmer.
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test"); def->setModel("MIB Mover");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    for (const auto &c : { qMakePair(QString("Pan"), QLCChannel::Pan),
                           qMakePair(QString("Dimmer"), QLCChannel::Intensity) })
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(c.first);
        ch->setGroup(c.second);
        def->addChannel(ch);
        mode->insertChannel(ch, def->channels().size() - 1);
    }
    mode->cacheHeads();
    def->addMode(mode);
    Fixture *mover = new Fixture(m_doc);
    mover->setFixtureDefinition(def, mode);
    mover->setUniverse(0);
    mover->setAddress(100);
    m_doc->addFixture(mover);

    // A chaser on its first (empty) step; the next lights the mover.
    Scene *current = new Scene(m_doc);
    current->setName("Current");
    m_doc->addFunction(current);
    Scene *next = new Scene(m_doc);
    next->setName("Next");
    next->setValue(mover->id(), 1, 200);
    next->setValue(mover->id(), 0, 128);
    m_doc->addFunction(next);
    Chaser *chaser = new Chaser(m_doc);
    chaser->setDuration(MasterTimer::tick() * 10);
    chaser->addStep(current->id());
    chaser->addStep(next->id());
    m_doc->addFunction(chaser);
    MasterTimer timer(m_doc);
    chaser->start(&timer, FunctionParent::master());
    timer.timerTick();
    QCOMPARE(chaser->currentStepIndex(), 0);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    MoveInBlackButton *mib = view.moveInBlackButton();
    QVERIFY(mib != nullptr);
    ProgrammerController *pc = m_doc->programmer();
    pc->setMoveInBlackDarkGapMs(0);         // any lead time will do
    QCOMPARE(mib->text(), QString("MIB"));

    mib->click();                           // the show's MIB on
    QVERIFY(pc->isAutoMoveInBlack());
    QCOMPARE(mib->text(), QString::fromUtf8("MIB · 1"));
    QVERIFY2(mib->toolTip().contains("Pre-positioning 1 head"), qPrintable(mib->toolTip()));

    mib->click();                           // off: let go
    QVERIFY(!pc->isAutoMoveInBlack());
    QCOMPARE(mib->text(), QString("MIB"));

    chaser->stop(FunctionParent::master());
    timer.timerTick();
}

/* CHANGELOG [0.2.2] "The Show Tree's flags in columns" (Q104): S, T, R, M
   and F, "each header naming itself on hover ... Right-click the header to
   hide any; in a narrow pane they fold away before the names do." */
void ShowTreeView_Test::theFlagColumnsNameThemselvesHideAndFold()
{
    QSettings().remove("showtree/hiddenColumns");
    auto settingsBack = qScopeGuard([] { QSettings().remove("showtree/hiddenColumns"); });
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("P"), "L", ListMode::Tracking), -1, "A cue with a long enough name");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1600, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QHeaderView *header = tree->header();
    QSplitter *split = view.findChild<QSplitter *>("stSplitter");
    QVERIFY(split != nullptr && split->widget(1)->isAncestorOf(tree));
    split->setSizes({ 150, 1000, 450 });
    QTRY_VERIFY(tree->viewport()->width() > 900);

    // On hover: what the header view shows is the model's tooltip.
    const struct { int col; const char *starts; } names[] = {
        { ShowTreeView::SetsCol, "S — Sets." }, { ShowTreeView::TracksCol, "T — Tracks in." },
        { ShowTreeView::ReleasesCol, "R — Releases." }, { ShowTreeView::ModeCol, "M — Mode." },
        { ShowTreeView::FlagsCol, "F — Flags." } };
    for (const auto &n : names)
    {
        const QString tip = tree->model()->headerData(n.col, Qt::Horizontal, Qt::ToolTipRole).toString();
        QVERIFY2(tip.startsWith(QString::fromUtf8(n.starts)), qPrintable(tip));
        QVERIFY2(!header->isSectionHidden(n.col),       // a wide pane: all of them
                 qPrintable(QString("column %1 hidden at %2 px").arg(n.col).arg(tree->viewport()->width())));
    }

    // Right-click the header, untick "S — Sets": that column goes, and
    // stays gone in the next view.
    auto headerMenu = [&](const QString &entry, QStringList *seen) {
        ModalCloser closer([&](QWidget *w) {
            QMenu *menu = qobject_cast<QMenu *>(w);
            if (menu == nullptr)
                return false;
            for (QAction *a : menu->actions())
                *seen << a->text();
            for (QAction *a : menu->actions())
                if (a->text() == entry)
                {
                    menu->close();
                    a->trigger();
                    return true;
                }
            menu->close();
            return true;
        });
        emit header->customContextMenuRequested(QPoint(header->sectionViewportPosition(ShowTreeView::SetsCol) + 2,
                                                       header->height() / 2));
    };
    QStringList seen;
    headerMenu(QString::fromUtf8("S — Sets"), &seen);
    QCOMPARE(seen.count(), ShowTreeView::TreeColumnCount - ShowTreeView::SetsCol);
    QVERIFY2(seen.contains(QString::fromUtf8("F — Flags")), qPrintable(seen.join(" | ")));
    QVERIFY(header->isSectionHidden(ShowTreeView::SetsCol));
    QVERIFY(!header->isSectionHidden(ShowTreeView::TracksCol));
    {
        ShowTreeView again(nullptr, m_doc);
        again.resize(1600, 600);
        again.show();
        QVERIFY(QTest::qWaitForWindowExposed(&again));
        QVERIFY(again.tree()->header()->isSectionHidden(ShowTreeView::SetsCol));
    }
    seen.clear();
    headerMenu(QString::fromUtf8("S — Sets"), &seen);        // ticked again: back
    QVERIFY(!header->isSectionHidden(ShowTreeView::SetsCol));

    // A narrow tree pane: flag columns fold away, the names keep the room.
    QList<int> sizes = split->sizes();
    const int all = sizes.value(0) + sizes.value(1) + sizes.value(2);
    sizes[1] = 300;
    sizes[0] = (all - 300) / 2;
    sizes[2] = all - 300 - sizes[0];
    split->setSizes(sizes);
    QTRY_VERIFY(tree->viewport()->width() <= 320);
    int hidden = 0;
    for (int c = ShowTreeView::SetsCol; c < ShowTreeView::TreeColumnCount; ++c)
        if (header->isSectionHidden(c))
            ++hidden;
    QVERIFY2(hidden > 0, "every flag column still shown in a 300 px pane");
    const int room = tree->viewport()->width();
    QVERIFY2(header->sectionSize(ShowTreeView::NameCol) >= room / 2,
             qPrintable(QString("names %1 of %2").arg(header->sectionSize(ShowTreeView::NameCol)).arg(room)));
    // Wide again: they are all back.
    split->setSizes({ 150, 1000, 450 });
    QTRY_VERIFY(tree->viewport()->width() > 900);
    for (int c = ShowTreeView::SetsCol; c < ShowTreeView::TreeColumnCount; ++c)
        QVERIFY2(!header->isSectionHidden(c), qPrintable(QString::number(c)));
}

/* A board records into a cue (control-surfaces.md, Record into a cue from a
   board): with a layer open, the page says what the encoders turn and what
   waits, Drop lets it go, Record into Cue keeps it; off the layer page the
   encoders turn nothing here; in Operate the line says so. QLC_SHOT_DIR:
   the page at three sizes with changes waiting. */
void ShowTreeView_Test::theLayerPageSaysWhatTheBoardsEncodersTurn()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(half)));
    st->clearUndo();

    EncoderBank *enc = m_doc->controlMap()->encoderBank();
    EncoderBank::Device dev;
    dev.name = "Encoders";
    dev.encoders = 16;
    enc->setDevice(dev);
    QVERIFY(enc->isEnabled());
    enc->setBank(EncoderBank::IntensityBank);
    BoardCueEdit *edit = m_doc->programmer()->boardCueEdit();
    QVERIFY(edit != nullptr);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QTRY_VERIFY(view.boardEditBar() != nullptr && view.boardEditBar()->isVisible());
    QVERIFY2(view.boardEditLineText().startsWith("Encoders — "), qPrintable(view.boardEditLineText()));
    QVERIFY2(view.boardEditLineText().contains("layer Towers"), qPrintable(view.boardEditLineText()));
    QVERIFY(!view.boardEditDropButton()->isVisible());

    // A turn: pending, said on the page, Drop offered; the show unchanged.
    emit enc->adjusted(EncoderBank::IntensityBank, 0, 4, false);
    QTRY_VERIFY(edit->hasPending());
    QVERIFY2(view.boardEditLineText().contains("not kept"), qPrintable(view.boardEditLineText()));
    QVERIFY(view.boardEditDropButton()->isVisible());
    QVERIFY(!st->canUndo());

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
        {
            view.resize(sz);
            QTest::qWait(100);
            QVERIFY(view.grab().save(QString("%1/board-record-layer-%2x%3.png")
                                         .arg(shots).arg(sz.width()).arg(sz.height())));
        }
    }

    // Drop: the stage back to the cue, nothing kept.
    QTest::mouseClick(view.boardEditDropButton(), Qt::LeftButton);
    QVERIFY(!edit->hasPending());
    QTRY_VERIFY(!view.boardEditDropButton()->isVisible());
    QVERIFY(!st->canUndo());

    // Turn again and Record into Cue: one Show Tree step.
    emit enc->adjusted(EncoderBank::IntensityBank, 0, 4, false);
    QTRY_VERIFY(edit->hasPending());
    QVERIFY(edit->record());
    QVERIFY(!edit->hasPending());
    QVERIFY(st->canUndo());
    QVERIFY2(view.boardEditLineText().contains("Recorded"), qPrintable(view.boardEditLineText()));

    // Another page (the cue): the encoders turn no layer here.
    QVERIFY(view.selectNode(c1));
    QTRY_COMPARE(edit->openCue(), invalidId());
    emit enc->adjusted(EncoderBank::IntensityBank, 0, 4, false);
    QVERIFY(!edit->hasPending());

    // Operate: the layer page says the encoders are off.
    QVERIFY(view.selectNode(l1, c1));
    QTRY_COMPARE(edit->openCue(), c1);
    m_doc->setMode(Doc::Operate);
    QTRY_VERIFY2(view.boardEditLineText().contains("off in Operate"), qPrintable(view.boardEditLineText()));
    emit enc->adjusted(EncoderBank::IntensityBank, 0, 4, false);
    QVERIFY(!edit->hasPending());
    m_doc->setMode(Doc::Design);
}

/* Per-look delay and fade curve (0.7): any look's row has Fade In / Out ▸
   with them, the row says what it has, and the cue's own Fade curve is on
   its page behind the fold at Standard, counted when set. */
void ShowTreeView_Test::aLooksDelayAndCurveFromItsMenu()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Verse");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName("Red");
    red->setValue(QLCPalette::colorToString(QColor(Qt::red), QColor(Qt::black)));
    QVERIFY(m_doc->addPalette(red));
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.dropPalettes(c1, l1, { red->id() }));
    auto look = [&]() { return *st->cue(c1)->layer(l1)->look(KeyColour); };

    // The menu, as its row's button opens it.
    auto curve = [&](const QString &pick) {
        QMenu menu;
        view.addLookTiming(&menu, c1, l1, KeyColour, Target());
        QMenu *fades = menu.findChild<QMenu *>("stLookFades");
        QMenu *curves = menu.findChild<QMenu *>("stLookCurve");
        QString ticked;
        QAction *chosen = nullptr;
        if (fades == nullptr || curves == nullptr)
            return QString("no menu");
        for (QAction *a : curves->actions())
        {
            if (a->isChecked())
                ticked += a->text();
            if (a->text() == pick)
                chosen = a;
            // Its shape beside its name (the owner, 2026-12-27).
            if (a->icon().name() != ItemIcons::fadeCurveIcon(curves->actions().indexOf(a) - 1).name())
                return "no shape: " + a->text();
        }
        if (chosen != nullptr)
            chosen->trigger();
        return ticked;
    };
    QCOMPARE(curve("Smooth"), QString("The Cue's"));
    QCOMPARE(look().fadeShape, int(FadeShape::SCurve));
    QCOMPARE(curve(QString()), QString("Smooth"));

    // Its times and its delay leave the rest alone; one undo step each.
    Look timed = look();
    timed.delay = 1500;
    QVERIFY(view.setLookTiming(c1, l1, KeyColour, timed));
    QVERIFY(!view.setLookTiming(c1, l1, KeyColour, timed));                 // no change: no edit
    QCOMPARE(look().fadeShape, int(FadeShape::SCurve));
    QCOMPARE(view.timingText(look()), QString("delay 1.5s, Smooth"));
    QVERIFY(st->undo());
    QCOMPARE(look().delay, 0u);
    QCOMPARE(look().fadeShape, int(FadeShape::SCurve));

    // The cue's own, on its page.
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QComboBox *box = view.findChild<QComboBox *>("stCueCurve");
    QToolButton *more = view.findChild<QToolButton *>("stCueMore");
    QVERIFY(box && more);
    QVERIFY(!box->isVisibleTo(&view));                                      // Tune it: folded at Standard
    QCOMPARE(box->currentText(), QString("Straight"));
    for (int i = 0; i < box->count(); ++i)
        QCOMPARE(box->itemIcon(i).name(), ItemIcons::fadeCurveIcon(box->itemData(i).toInt()).name());
    view.setCueMoreOpen(true);
    QVERIFY(box->isVisibleTo(&view));
    box->setCurrentIndex(box->findText("Ease out"));
    emit box->activated(box->currentIndex());
    QCOMPARE(st->cue(c1)->fadeShape, int(FadeShape::EaseOut));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QVERIFY(view.cueRowSet(box));
    if (!qEnvironmentVariableIsEmpty("QLC_SHOT_DIR"))
        view.grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + "/fade-curve-cue-page.png");
    view.setCueMoreOpen(false);
    QVERIFY2(more->text().contains("(1)"), qPrintable(more->text()));
    QVERIFY(view.resetCueRow(box));
    QCOMPARE(st->cue(c1)->fadeShape, int(FadeShape::Linear));
}

/* A cue's target moves in the tree (docs/design/BLOCKING.md, "Moves in a
   cue"): its own as a row under it, the ones that track in grey with the cue
   they come from; Send Home, Delete and Move on the Plot from the row. */
void ShowTreeView_Test::targetMovesAreRowsUnderTheirCues()
{
    ShowTreeController *st = m_doc->showTree();
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *ann = mp->addStageTarget();
    ann->setName("Announcer");
    ann->setPosition(QVector3D(2, 3, 0));
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ShowTree::ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    const quint32 c4 = st->addCue(list, 2, "Four");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(view.findMove(c2, ann->id()) == nullptr);

    StageTarget::Blocked b;
    b.hasOffset = true;
    b.offset = QVector3D(3, 0, 0);
    QVERIFY(st->recordTargetMoves(c2, { { ann->id(), b } }));
    const quint32 set = st->cueBlocking(c2);
    auto place = [&]() { return mp->stagePositionText(mp->targetPosition(ann, set)); };
    QTRY_VERIFY(view.findMove(c2, ann->id()) != nullptr);
    QVERIFY(view.findMove(c1, ann->id()) == nullptr);
    QTreeWidgetItem *own = view.findMove(c2, ann->id());
    QCOMPARE(own->text(ShowTreeView::NameCol), QString("Target Announcer to %1").arg(place()));
    QCOMPARE(own->text(ShowTreeView::SetsCol), QString::fromUtf8("\u25cf"));
    QTreeWidgetItem *tracked = view.findMove(c4, ann->id());
    QVERIFY(tracked != nullptr);
    QCOMPARE(tracked->text(ShowTreeView::NameCol), QString::fromUtf8("\u2933 Target Announcer at %1").arg(place()));
    QCOMPARE(tracked->text(ShowTreeView::InfoCol), QString("2"));
    QCOMPARE(tracked->text(ShowTreeView::TracksCol), QString::fromUtf8("\u2933 2"));
    QVERIFY(tracked->foreground(ShowTreeView::NameCol) != own->foreground(ShowTreeView::NameCol));

    if (const QString dir = qEnvironmentVariable("QLC_SHOT_DIR"); !dir.isEmpty())
    {
        view.m_tree->expandAll();
        QTest::qWait(100);
        QVERIFY(view.grab().save(dir + "/moves-tree.png"));
    }

    // Selected, it is its cue; a tracked one has nothing here to delete.
    view.m_tree->setCurrentItem(tracked);
    QCOMPARE(view.currentCueId(), c4);
    QVERIFY(!view.m_delete->isEnabled());

    // Moved on the plot: the rows follow.
    b.offset = QVector3D(5, 0, 0);
    QVERIFY(st->recordTargetMoves(c2, { { ann->id(), b } }));
    QTRY_VERIFY(view.findMove(c2, ann->id())->text(ShowTreeView::NameCol).endsWith(place()));

    auto run = [&](quint32 cue, const char *name) {
        QTreeWidgetItem *item = view.findMove(cue, ann->id());
        view.m_tree->setCurrentItem(item);
        QMenu menu;
        view.fillTreeMenu(&menu, item);
        QVERIFY(ContextMenu::checkCanon(&menu).isEmpty());
        QAction *a = menu.findChild<QAction *>(name);
        QVERIFY2(a != nullptr && a->isEnabled(), name);
        a->trigger();
    };
    // By name: the class isn't exported, and on Windows a pointer to its signal
    // taken here isn't the library's.
    QSignalSpy plot(&view, SIGNAL(moveOnPlot(quint32,quint32)));
    QVERIFY(plot.isValid());
    run(c3, "stMoveOnPlot");
    QCOMPARE(plot.count(), 1);
    QCOMPARE(plot.first().at(0).toUInt(), c3);
    QCOMPARE(plot.first().at(1).toUInt(), ann->id());

    // Home from cue 3 on: cue 2 keeps it, 4 has nothing to say.
    run(c3, "stSendHome");
    QTRY_VERIFY(view.findMove(c3, ann->id()) != nullptr
                && view.findMove(c3, ann->id())->text(0) == QString("Target Announcer to home"));
    QVERIFY(view.findMove(c2, ann->id()) != nullptr && view.findMove(c4, ann->id()) == nullptr);

    // Deleted with the button: it tracks again, and the row stays selected.
    view.m_tree->setCurrentItem(view.findMove(c3, ann->id()));
    QVERIFY(view.m_delete->isEnabled());
    view.slotDelete();
    QTRY_VERIFY(view.findMove(c4, ann->id()) != nullptr);
    QVERIFY(!view.findMove(c3, ann->id())->data(0, ShowTreeView::OwnMoveRole).toBool());
    run(c2, "stDeleteMove");
    QTRY_VERIFY(view.findMove(c2, ann->id()) == nullptr);
    QVERIFY(view.findMove(c4, ann->id()) == nullptr);
    QVERIFY(st->undo());
    QTRY_VERIFY(view.findMove(c2, ann->id()) != nullptr);
}

/* A move row's page: the stage from above, its track, and the end dragged
   to change where the target goes. One step a drag; a move that tracks in,
   and Operate, only show. The row says whose lights follow it; a follow
   spot's layer says where its subject goes, and no other layer does. */
void ShowTreeView_Test::aMovesTrackIsDrawnAndDragged()
{
    ShowTreeController *st = m_doc->showTree();
    MonitorProperties *mp = m_doc->monitorProperties();
    mp->setGridUnits(MonitorProperties::Meters);
    mp->setGridSize(QVector3D(12, 5, 9));
    auto target = [mp](const char *name, StageTarget::Kind kind, float x, float y) {
        StageTarget *t = mp->addStageTarget();
        t->setName(name);
        t->setKind(kind);
        t->setPosition(QVector3D(x, y, 0));
        return t;
    };
    StageTarget *ann = target("Announcer", StageTarget::Kind::Person, 1.5, 7.5);
    StageTarget *singer = target("Singer", StageTarget::Kind::Person, 11, 1.5);
    StageTarget *podium = target("Podium", StageTarget::Kind::None, 8, 6);
    FixtureGroup *towers = group("Towers", 0, 2);
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim, m_doc);
    aim->setName("At the announcer");
    aim->setStageTargetId(ann->id());
    m_doc->addPalette(aim);
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ShowTree::ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    ShowTree::Target lights;
    lights.groups << towers->id();
    const quint32 layer = st->addLayer(c2, lights);
    QVERIFY(st->setLayerLook(c2, layer, st->lookForPalette(aim->id())));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(st->moveTargetTo(c2, ann->id(), QVector3D(5, 4, 0)));
    QVERIFY(st->moveTargetTo(c2, singer->id(), QVector3D(9, 3, 0)));
    QTRY_VERIFY(view.findMove(c2, ann->id()) != nullptr);
    view.m_tree->expandAll();
    auto shot = [&](const char *name) {
        if (const QString dir = qEnvironmentVariable("QLC_SHOT_DIR"); !dir.isEmpty())
        {
            QTest::qWait(300);    // the tree follows a little later
            QVERIFY(view.grab().save(dir + QLatin1Char('/') + QLatin1String(name)));
        }
    };

    // The row: its page.
    view.m_tree->setCurrentItem(view.findMove(c2, ann->id()));
    TargetTracksView *track = view.findChild<TargetTracksView *>("stMoveTracks");
    QVERIFY(track != nullptr && track->isVisible() && track->canDrag());
    QCOMPARE(track->tracks().size(), 2);
    QLabel *words = view.findChild<QLabel *>("stMoveText");
    QVERIFY2(words->text().contains("changes 2 cues, 2 to 3"), qPrintable(words->text()));
    shot("move-page.png");

    // Its end dragged, free: the preview follows, the drop is one step.
    auto end = [&]() {
        for (const TargetTracksView::Track &k : track->tracks())
            if (k.target == ann->id())
                return k.to;
        return QPointF();
    };
    auto where = [&](quint32 cue) { return mp->targetPosition(ann, st->cueBlocking(cue)); };
    const int depth = st->undoDepth();
    auto drag = [&](const QPointF &to, bool drop) {
        const QPoint a = track->toScreen(end()).toPoint(), z = track->toScreen(to).toPoint();
        QTest::mousePress(track, Qt::LeftButton, {}, a);
        QTest::mouseMove(track, (a + z) / 2);
        QTest::mouseMove(track, z);
        if (drop)
            QTest::mouseRelease(track, Qt::LeftButton, {}, z);
    };
    drag(QPointF(5, 6), false);
    QVERIFY(track->isDragging() && ann->isPreviewing());
    QCOMPARE(st->undoDepth(), depth);
    QVERIFY(qAbs(where(c2).y() - 6.0f) < 0.1f);
    QTest::keyClick(track, Qt::Key_Escape);
    QVERIFY(!track->isDragging() && !ann->isPreviewing());
    QTest::mouseRelease(track, Qt::LeftButton, {}, track->toScreen(QPointF(5, 6)).toPoint());
    QCOMPARE(st->undoDepth(), depth);
    QVERIFY(qAbs(where(c2).y() - 4.0f) < 0.01f);
    drag(QPointF(5, 6), true);
    QCOMPARE(st->undoDepth(), depth + 1);
    QVERIFY(qAbs(where(c3).y() - 6.0f) < 0.1f);         // it tracks
    QCOMPARE(where(c1), ann->position());
    // Near a mark, it is at the mark, and the row says so.
    drag(QPointF(7.9, 5.95), false);
    shot("move-drag.png");
    QTest::mouseRelease(track, Qt::LeftButton, {}, track->toScreen(QPointF(7.9, 5.95)).toPoint());
    QCOMPARE(where(c2).x(), podium->x());
    QTRY_COMPARE(view.findMove(c2, ann->id())->text(0), QString("Target Announcer to Podium"));
    QCOMPARE(view.m_tree->currentItem(), view.findMove(c2, ann->id()));
    QCOMPARE(view.findMove(c3, ann->id())->text(0), QString::fromUtf8("\u2933 Target Announcer at Podium"));
    shot("move-podium.png");
    QVERIFY(st->undo() && st->undo());
    QVERIFY(qAbs(where(c2).y() - 4.0f) < 0.01f);

    // By name, from the row's menu.
    {
        QMenu menu;
        QTreeWidgetItem *item = view.findMove(c2, ann->id());
        QVERIFY(item != nullptr);
        view.m_tree->setCurrentItem(item);
        view.fillTreeMenu(&menu, item);
        QVERIFY(ContextMenu::checkCanon(&menu).isEmpty());
        QMenu *to = menu.findChild<QMenu *>("stMoveToMenu");
        QVERIFY(to != nullptr);
        QCOMPARE(to->title(), QString("Target Announcer To"));
        QAction *dsc = nullptr;
        for (QAction *a : to->actions())
            if (a->data().toString() == "DSC")
                dsc = a;
        QVERIFY(dsc != nullptr && !dsc->isChecked());
        dsc->trigger();
        QTRY_COMPARE(view.findMove(c2, ann->id())->text(0), QString("Target Announcer to DSC"));
        QVERIFY(st->undo());
    }

    // Another track clicked: its row.
    QTRY_VERIFY(view.findMove(c2, singer->id()) != nullptr);
    view.m_tree->setCurrentItem(view.findMove(c2, ann->id()));
    QTest::mouseClick(track, Qt::LeftButton, {}, track->toScreen(QPointF(10, 2.25)).toPoint());
    QCOMPARE(view.m_tree->currentItem(), view.findMove(c2, singer->id()));

    // Tracked in: it shows, says where to change it, and doesn't move.
    view.m_tree->setCurrentItem(view.findMove(c3, ann->id()));
    QVERIFY(!track->canDrag());
    QVERIFY2(words->text().contains(QString("move:%1:%2").arg(c2).arg(ann->id())), qPrintable(words->text()));
    const int steps = st->undoDepth();
    drag(QPointF(3, 3), true);
    QCOMPARE(st->undoDepth(), steps);
    shot("move-tracked.png");
    view.goToMove(QString("move:%1:%2").arg(c2).arg(ann->id()));
    QCOMPARE(view.m_tree->currentItem(), view.findMove(c2, ann->id()));
    QVERIFY(track->canDrag());

    // Whose lights follow it: the Announcer's row names the layer, the
    // Singer's says none does.
    QTreeWidgetItem *lit = view.findMove(c2, ann->id()), *stage = view.findMove(c2, singer->id());
    QVERIFY(lit != nullptr && stage != nullptr);
    QCOMPARE(lit->text(ShowTreeView::LooksCol), st->targetFollowers(c2, ann->id()).join(", "));
    QCOMPARE(st->targetFollowers(c2, ann->id()), QStringList() << st->targetLabel(lights));
    QVERIFY(!lit->icon(ShowTreeView::InfoCol).isNull());
    QCOMPARE(stage->text(ShowTreeView::LooksCol), QString("no lights follow"));
    QVERIFY(stage->icon(ShowTreeView::InfoCol).isNull());
    QVERIFY2(words->text().contains("Lights that follow it in this cue: "), qPrintable(words->text()));

    // The layer lit at it says nothing of the move: it is the target's.
    QTreeWidgetItem *row = view.findItem(layer, c2);
    QVERIFY(row != nullptr);
    view.m_tree->setCurrentItem(row);
    QLabel *onLayer = view.findChild<QLabel *>("stLayerMoves");
    QVERIFY(onLayer != nullptr && !onLayer->isVisible());
    QVERIFY(!track->isVisible());
    shot("move-layer.png");

    // A follow spot does: who it is on, and where they go. Not the Singer.
    QLCPalette *follow = new QLCPalette(QLCPalette::Effect, m_doc);
    follow->setName("Followspot");
    follow->setScriptPath("followspot.js");
    m_doc->addPalette(follow);
    FixtureGroup *front = group("Front Spot", 2, 1);
    ShowTree::Target spot;
    spot.groups << front->id();
    const quint32 spotLayer = st->addLayer(c2, spot);
    QVERIFY(st->setLayerLook(c2, spotLayer, st->lookForPalette(aim->id())));
    QVERIFY(st->setLayerLook(c2, spotLayer, st->lookForPalette(follow->id())));
    QTRY_VERIFY(view.findItem(spotLayer, c2) != nullptr);
    QTRY_COMPARE(view.findMove(c2, ann->id())->text(ShowTreeView::LooksCol).split(", ").size(), 2);
    view.m_tree->setCurrentItem(view.findItem(spotLayer, c2));
    QVERIFY(onLayer->isVisible());
    QVERIFY2(onLayer->text().startsWith(QString("On <a href=\"move:%1:%2\">Announcer</a>, going to ")
                                            .arg(c2).arg(ann->id())), qPrintable(onLayer->text()));
    QVERIFY(!onLayer->text().contains("Singer"));
    shot("move-followspot.png");
    emit onLayer->linkActivated(QString("move:%1:%2").arg(c2).arg(ann->id()));
    QCOMPARE(view.m_tree->currentItem(), view.findMove(c2, ann->id()));
    QVERIFY(track->isVisible());
    shot("move-row-lights.png");
    // Tracked in, the subject doesn't move in this cue: no line.
    QVERIFY(st->targetsFollowedBy(c3, spotLayer).contains(ann->id()));
    if (QTreeWidgetItem *tracked = view.findItem(spotLayer, c3))
    {
        view.m_tree->setCurrentItem(tracked);
        QVERIFY(!onLayer->isVisible());
    }
    row = view.findItem(layer, c2);

    // In the Workbench docked in the tab: the same pages, in its editor.
    {
        ProgrammingManager build(nullptr, m_doc);
        QPointer<ProgrammingManager> guard(&build);
        view.setWorkbenchLender(
            [guard]() -> Workbench * { return guard.isNull() ? nullptr : guard->lendWorkbench(); },
            [guard](Workbench *wb) { if (!guard.isNull()) guard->returnWorkbench(wb); });
        view.m_tree->setCurrentItem(row);
        QVERIFY(view.openInWorkbench(c2));
        view.m_tree->setCurrentItem(view.findMove(c2, ann->id()));
        QTRY_VERIFY(track->isVisible() && track->canDrag());
        QVERIFY(view.dockedWorkbench()->isAncestorOf(track));
        QCOMPARE(track->picked(), ann->id());
        QCOMPARE(view.m_tree->currentItem(), view.findMove(c2, ann->id()));
        shot("move-workbench.png");
        const int was = st->undoDepth();
        drag(QPointF(4, 5), true);
        QCOMPARE(st->undoDepth(), was + 1);
        QTRY_VERIFY(!track->isHidden() && track->isVisible() && track->picked() == ann->id());
        view.m_tree->setCurrentItem(view.findItem(spotLayer, c2));
        QTRY_VERIFY(onLayer->isVisible());
        QVERIFY(view.dockedWorkbench()->isAncestorOf(onLayer) && !track->isVisible());
        shot("move-workbench-followspot.png");
        view.closeWorkbench();
        view.setWorkbenchLender(nullptr, nullptr);
    }

    // Operate: a drop asks, and nothing on stage follows the drag.
    view.m_tree->setCurrentItem(view.findMove(c2, ann->id()));
    m_doc->setMode(Doc::Operate);
    QVERIFY(track->canDrag());
    int asked = 0;
    bool yes = false;
    view.setConfirm([&](const QString &, const QString &, const QString &) { ++asked; return yes; });
    const int before = st->undoDepth();
    drag(QPointF(2, 5), false);
    QVERIFY(track->isDragging() && !ann->isPreviewing());
    QTest::mouseRelease(track, Qt::LeftButton, {}, track->toScreen(QPointF(2, 5)).toPoint());
    QCOMPARE(asked, 1);
    QCOMPARE(st->undoDepth(), before);
    QCoreApplication::processEvents();
    yes = true;
    drag(QPointF(2, 5), true);
    QCOMPARE(asked, 2);
    QCOMPARE(st->undoDepth(), before + 1);
    m_doc->setMode(Doc::Design);
}

QTEST_MAIN(ShowTreeView_Test)

void ShowTreeView_Test::pickersDockInTheWindow()
{
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QWidget *strip = view.findChild<QWidget *>("stDockedPicker");
    QVERIFY(strip != nullptr);
    QVERIFY(!view.dockedPickerOpen());

    // Return applies; the editor lives inside the view, not a window.
    int applied = 0;
    QSpinBox *spin = new QSpinBox;
    view.openDockedPicker(QStringLiteral("Dimmer level"), spin, spin, [&applied]() { ++applied; });
    QVERIFY(view.dockedPickerOpen());
    QVERIFY(strip->isVisible());
    QVERIFY(!spin->isWindow());
    QCOMPARE(spin->window(), static_cast<QWidget *>(&view));
    QCOMPARE(view.findChild<QLabel *>("stPickerTitle")->text(), QString("Dimmer level"));
    QTRY_VERIFY(spin->hasFocus());
    QTest::keyClick(spin, Qt::Key_Return);
    QCOMPARE(applied, 1);
    QVERIFY(!view.dockedPickerOpen());

    // Esc just closes.
    QSpinBox *spin2 = new QSpinBox;
    view.openDockedPicker(QStringLiteral("Dimmer level"), spin2, spin2, [&applied]() { ++applied; });
    QTRY_VERIFY(spin2->hasFocus());
    QTest::keyClick(spin2, Qt::Key_Escape);
    QCOMPARE(applied, 1);
    QVERIFY(!view.dockedPickerOpen());

    // One at a time: a second replaces the first; Cancel applies nothing.
    QSpinBox *first = new QSpinBox;
    view.openDockedPicker(QStringLiteral("One"), first, first, [&applied]() { applied += 10; });
    QPointer<QSpinBox> gone(first);
    QSpinBox *second = new QSpinBox;
    view.openDockedPicker(QStringLiteral("Two"), second, second, [&applied]() { applied += 100; });
    QTRY_VERIFY(gone.isNull());
    view.findChild<QPushButton *>("stPickerCancel")->click();
    QCOMPARE(applied, 1);
    QVERIFY(!view.dockedPickerOpen());

    // Apply runs the newest only.
    QSpinBox *third = new QSpinBox;
    view.openDockedPicker(QStringLiteral("Three"), third, third, [&applied]() { applied += 1000; });
    view.findChild<QPushButton *>("stPickerApply")->click();
    QCOMPARE(applied, 1001);
}

/* In, Hold and Out: every cue's fades between Mode and Flags, 0 said too; a
   hold on a hit only, a cue's auto-follow staying the arrow in Flags. They
   follow an edit and an undo, hide from the header, and fold together
   before the names give way. QLC_SHOT_DIR: the tree with them. */
void ShowTreeView_Test::theTimesHaveColumns()
{
    QSettings().remove("showtree/hiddenColumns");
    QSettings().remove("showtree/badgeColumn2");
    auto settingsBack = qScopeGuard([] { QSettings().remove("showtree/hiddenColumns"); });
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::Tracking);
    auto timed = [&](quint32 list, const QString &name, uint in, uint out, int hold) {
        const quint32 id = st->addCue(list, -1, name);
        Cue cue = *st->cue(id);
        cue.fadeIn = in;
        cue.fadeOut = out;
        if (hold >= 0)
            cue.hold = uint(hold);
        return st->setCue(cue) ? id : invalidId();
    };
    const quint32 opening = timed(list, "Announcer", 2000, 0, -1);
    st->addLayer(opening, groupTarget(towers->id()));
    const quint32 stomp = timed(list, "STOMP", 0, 800, 200);
    const quint32 hit = timed(st->addLooksSection(prod), "Ahhh", 0, 1250, 2500);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1500, 600);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QHeaderView *header = tree->header();
    QSplitter *split = view.findChild<QSplitter *>("stSplitter");
    QVERIFY(split != nullptr);
    split->setSizes({ 150, 900, 450 });
    QTRY_VERIFY(tree->viewport()->width() > 800);
    tree->expandAll();

    QCOMPARE(tree->headerItem()->text(ShowTreeView::InfoCol), QString("Info"));
    const QList<int> order { ShowTreeView::ModeCol, ShowTreeView::FadeInCol, ShowTreeView::HoldCol,
                             ShowTreeView::FadeOutCol, ShowTreeView::FlagsCol };
    for (int i = 0; i < order.count(); ++i)
    {
        QVERIFY(!header->isSectionHidden(order.at(i)));
        QCOMPARE(header->visualIndex(order.at(i)), header->visualIndex(ShowTreeView::ModeCol) + i);
    }
    auto times = [&](quint32 id) {
        const QTreeWidgetItem *row = rowOf(tree, ShowTreeView::CueNode, id);
        return row == nullptr ? QString("no row")
                              : QStringList({ row->text(ShowTreeView::FadeInCol), row->text(ShowTreeView::HoldCol),
                                              row->text(ShowTreeView::FadeOutCol) }).join("|");
    };
    QCOMPARE(times(opening), QString("2||0"));
    QCOMPARE(times(stomp), QString("0||0.8"));
    QCOMPARE(rowOf(tree, ShowTreeView::CueNode, stomp)->text(ShowTreeView::FlagsCol), QString::fromUtf8("↧ 0.2 s"));
    QCOMPARE(times(hit), QString("0|2.5|1.25"));

    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shotDir.isEmpty())
        QVERIFY(view.grab().save(shotDir + "/showtree-times.png"));

    Cue cue = *st->cue(opening);
    cue.fadeIn = 3500;
    QVERIFY(st->setCue(cue));
    QTRY_COMPARE(times(opening), QString("3.5||0"));
    QVERIFY(st->undo());
    QTRY_COMPARE(times(opening), QString("2||0"));

    // A narrow pane: the three go together, and the names keep the room.
    split->setSizes({ 600, 300, 600 });
    QTRY_VERIFY(tree->viewport()->width() <= 420);
    for (int c : { int(ShowTreeView::FadeInCol), int(ShowTreeView::HoldCol), int(ShowTreeView::FadeOutCol) })
        QVERIFY(header->isSectionHidden(c));
}

/* UX eval F3: the Colour and Level pickers open at what the layer plays now
   (not white / 100%), show each change on the layer at once as one undo step,
   Cancel puts it back, and Apply keeps it without filing a second palette
   for the same value. */
/* Highlight, Flash and Park work on the layer picked in the tree, own or
   tracked, as the page beside it says; they stayed on whatever was picked
   last on the plot or in the Workbench. */
void ShowTreeView_Test::highlightFollowsTheLayerPicked()
{
    FixtureGroup *a = group("Towers", 0, 2);
    FixtureGroup *b = group("Wash", 2, 2);
    FixtureGroup *haze = group("Haze", 4, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 blue = colour(Qt::blue, "Blue");
    const quint32 la = st->addLayer(c1, groupTarget(a->id()));
    QVERIFY(st->setLayerLook(c1, la, st->lookForPalette(blue)));
    const quint32 lb = st->addLayer(c2, groupTarget(b->id()));
    QVERIFY(st->setLayerLook(c2, lb, st->lookForPalette(blue)));
    const quint32 lh = st->addLayer(c2, groupTarget(haze->id()));
    ProgrammerController *pc = m_doc->programmer();

    ShowTreeView view(nullptr, m_doc);
    view.tree()->expandAll();
    pc->setProgrammerSelection(b->fixtureList());   // picked on the plot
    QVERIFY(view.selectNode(la, c1));
    QCOMPARE(pc->programmerSelection(), a->fixtureList());
    QCOMPARE(int(pc->pickPlace()), int(ProgrammerController::PickedInTree));

    // Highlight left on moves with it.
    pc->setHighlightActive(true);
    QVERIFY(view.selectNode(lb, c2));
    QCOMPARE(pc->programmerSelection(), b->fixtureList());
    QVERIFY(pc->isHighlightActive());

    // A tracked row is its layer's lights too.
    QTreeWidgetItem *carried = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode)
            carried = *it;
    QVERIFY(carried != nullptr);
    view.tree()->setCurrentItem(carried);
    QCOMPARE(pc->programmerSelection(), a->fixtureList());

    // A cue leaves the selection alone, and so does a rebuild of the tree
    // after lights were picked by hand.
    QVERIFY(view.selectNode(c1));
    QCOMPARE(pc->programmerSelection(), a->fixtureList());
    QVERIFY(view.selectNode(lb, c2));
    pc->setProgrammerSelection(a->fixtureList());
    QVERIFY(st->renameNode(c1, "Renamed"));
    QCoreApplication::processEvents();
    QCOMPARE(pc->programmerSelection(), a->fixtureList());

    // Never into a hazard: Highlight goes off.
    for (quint32 fid : haze->fixtureList())
        m_doc->fixture(fid)->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    QVERIFY(pc->isHighlightActive());
    QVERIFY(view.selectNode(lh, c2));
    QVERIFY(!pc->isHighlightActive());
    QCOMPARE(pc->programmerSelection(), haze->fixtureList());

    // In a run the selection belongs to whoever steers the lights.
    m_doc->setMode(Doc::Operate);
    QVERIFY(view.selectNode(la, c1));
    QCOMPARE(pc->programmerSelection(), haze->fixtureList());
    m_doc->setMode(Doc::Design);
}

/* A Colour and no Dimmer: the lights stay dark, and nothing said so. */
void ShowTreeView_Test::aColourWithNoLevelSaysItStaysDark()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *all = group("All", 0, 4);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(colour(Qt::blue, "Blue"))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto darkChip = [&view](int kind, quint32 cue) {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind
                && (*it)->data(0, ShowTreeView::CueRole).toUInt() == cue)
                for (const QVariant &v : (*it)->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList())
                    if (v.toMap().value("kind").toString() == QLatin1String("dark"))
                        return true;
        return false;
    };
    // Its row, the cue it tracks into, and the page's Dimmer row.
    QVERIFY(darkChip(ShowTreeView::LayerNode, c1));
    QVERIFY(darkChip(ShowTreeView::TrackedLayerNode, c2));
    QVERIFY(view.selectNode(l1, c1));
    auto dimmerRow = [&view]() {
        QLabel *l = view.findChild<QLabel *>("stRow:Dimmer");
        return l != nullptr ? l->text() : QString();
    };
    QVERIFY2(dimmerRow().contains("no level"), qPrintable(dimmerRow()));

    // The chip opens the level strip, ready to light it.
    QVERIFY(view.openValuePopover(rowOf(view.tree(), ShowTreeView::LayerNode, l1, c1), KeyDimmer));

    // Another layer of the cue lights them: nothing to say.
    const quint32 l2 = st->addLayer(c1, groupTarget(all->id()));
    QVERIFY(st->setLayerLook(c1, l2, st->lookForPalette(dimmer(128, "Half"))));
    QTRY_VERIFY(!darkChip(ShowTreeView::LayerNode, c1));
    QVERIFY(!darkChip(ShowTreeView::TrackedLayerNode, c2));
    QVERIFY(st->removeLayer(c1, l2));
    QTRY_VERIFY(darkChip(ShowTreeView::LayerNode, c1));

    // A level of its own, and Out is one: somebody chose it.
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(dimmer(0, "Out"))));
    QTRY_VERIFY(!darkChip(ShowTreeView::LayerNode, c1));
}

/* An effect showed nowhere in the Looks column, so a cue whose only change
   was one read as the cue before it. */
void ShowTreeView_Test::theLooksColumnShowsEffects()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, m_doc);
    fx->setName(QString::fromUtf8("Confetti · 1.0.2 Two"));     // a one-off's name
    m_doc->addPalette(fx);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 c3 = st->addCue(list, 1, "Three");
    const Target tgt = groupTarget(towers->id());
    const quint32 l1 = st->addLayer(c1, tgt);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(colour(Qt::blue, "Blue"))));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(dimmer(255, "Full"))));
    const quint32 l2 = st->addLayer(c2, tgt);
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(fx->id())));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto effectOn = [&view](int kind, quint32 cue) {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        {
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() != kind
                || (*it)->data(0, kind == ShowTreeView::CueNode ? ShowTreeView::IdRole
                                                               : ShowTreeView::CueRole).toUInt() != cue)
                continue;
            for (const QVariant &v : (*it)->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList())
                if (v.toMap().value("kind").toString() == QLatin1String("effect"))
                    return v.toMap().value("text").toString();
        }
        return QString();
    };
    QCOMPARE(effectOn(ShowTreeView::LayerNode, c2), QString("fx Confetti"));
    QCOMPARE(effectOn(ShowTreeView::TrackedLayerNode, c3), QString("fx Confetti"));
    QCOMPARE(effectOn(ShowTreeView::CueNode, c2), QString("fx Confetti"));
    QCOMPARE(effectOn(ShowTreeView::CueNode, c1), QString());
    QVERIFY(rowOf(view.tree(), ShowTreeView::CueNode, c2)->toolTip(ShowTreeView::LooksCol).contains("fx Confetti"));
    QCOMPARE(effectOn(ShowTreeView::LayerNode, c1), QString());

    // Narrow: it shortens to "fx" before the colour's name or the level goes.
    const QFontMetrics fm{QFont()};
    const QVariantList chips = rowOf(view.tree(), ShowTreeView::LayerNode, l2, c2)
                                   ->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList();
    const int narrow = 60 + fm.horizontalAdvance("Blue") + fm.horizontalAdvance("Full") + fm.horizontalAdvance("fx");
    QStringList drawn;
    for (const auto &c : ShowTreeView::layoutLookChips(QRect(0, 0, narrow, 20), chips, fm))
        drawn << c.second.value("drawn").toString();
    QCOMPARE(drawn, QStringList({ "Blue", "Full", "fx" }));
}

/* A (docs/design/CUE_AT_A_GLANCE.md): the Looks column says what each
   layer sets -- a swatch and name, the level, the position -- and what a
   tracked row carries in, greyed. */
void ShowTreeView_Test::theLooksColumnShowsEachLayersLooks()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const Target tgt = groupTarget(towers->id());
    const quint32 l1 = st->addLayer(c1, tgt);
    const quint32 blue = colour(QColor("#2040ff"), "Blue");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(dimmer(128, "Half"))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QCOMPARE(view.tree()->headerItem()->text(ShowTreeView::LooksCol), QString("Looks"));
    QVERIFY(!view.tree()->isColumnHidden(ShowTreeView::LooksCol));

    QTreeWidgetItem *layer = rowOf(view.tree(), ShowTreeView::LayerNode, l1, c1);
    QVERIFY(layer != nullptr);
    const QVariantList chips = layer->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList();
    QCOMPARE(chips.count(), 2);
    QCOMPARE(chips.at(0).toMap().value("kind").toString(), QString("colour"));
    QCOMPARE(chips.at(0).toMap().value("colour").value<QColor>(), QColor("#2040ff"));
    QCOMPARE(chips.at(0).toMap().value("text").toString(), QString("Blue"));
    QCOMPARE(chips.at(1).toMap().value("text").toString(), QString("50%"));
    QVERIFY(!chips.at(0).toMap().value("tracked").toBool());
    QCOMPARE(layer->text(ShowTreeView::LooksCol), QString::fromUtf8("Blue · 50%"));

    // The cue row: its colours as swatches.
    QTreeWidgetItem *cue1 = rowOf(view.tree(), ShowTreeView::CueNode, c1);
    QVERIFY(cue1 != nullptr);
    QCOMPARE(cue1->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList().count(), 1);

    // Cue 2 carries it in: the same chips, tracked.
    QTreeWidgetItem *carried = nullptr;
    for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
            && (*it)->data(0, ShowTreeView::CueRole).toUInt() == c2)
            carried = *it;
    QVERIFY(carried != nullptr);
    const QVariantList tracked = carried->data(ShowTreeView::LooksCol, ShowTreeView::LooksRole).toList();
    QCOMPARE(tracked.count(), 2);
    QVERIFY(tracked.at(0).toMap().value("tracked").toBool());
}

void ShowTreeView_Test::lookChipsFoldFromTheRight()
{
    QFont f;
    const QFontMetrics fm(f);
    const QVariantList chips = {
        QVariantMap({ { "kind", "colour" }, { "text", "Deep Lavender" }, { "colour", QColor("#8060ff") } }),
        QVariantMap({ { "kind", "colour" }, { "text", QString() }, { "colour", QColor("#ff8000") } }),
        QVariantMap({ { "kind", "level" }, { "text", "Full" } }),
        QVariantMap({ { "kind", "position" }, { "text", QString::fromUtf8("◎ Down centre") } }),
    };
    // Room for all: every chip, swatches first.
    QList<QPair<QRect, QVariantMap>> laid = ShowTreeView::layoutLookChips(QRect(0, 0, 600, 20), chips, fm);
    QCOMPARE(laid.count(), 4);
    QCOMPARE(laid.at(0).second.value("drawn").toString().isEmpty(), true);
    QCOMPARE(laid.at(1).second.value("drawn").toString(), QString("Deep Lavender"));
    for (int i = 1; i < laid.count(); ++i)
        QVERIFY(laid.at(i).first.left() >= laid.at(i - 1).first.right());
    QVERIFY(laid.last().first.right() <= 600);

    // Narrow: the position goes first, then the level; the swatches stay.
    const int narrow = 12 * 2 + 6 + fm.horizontalAdvance("Full") + 30;
    laid = ShowTreeView::layoutLookChips(QRect(0, 0, narrow, 20), chips, fm);
    QStringList kinds;
    for (const auto &c : laid)
        kinds << c.second.value("kind").toString();
    QVERIFY2(!kinds.contains("position"), qPrintable(kinds.join(",")));
    QCOMPARE(kinds.count("colour"), 2);
    laid = ShowTreeView::layoutLookChips(QRect(0, 0, 40, 20), chips, fm);
    kinds.clear();
    for (const auto &c : laid)
        kinds << c.second.value("kind").toString();
    QCOMPARE(kinds, QStringList({ "colour", "colour" }));
}

void ShowTreeView_Test::theCuesHitsAreButtonsHeldToPlay()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(100, "Low"))));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(dimmer(50, "Lower"))));
    const quint32 h1 = st->addHit(ShowTree::HitScope::Cue, c1, "Ahhh");
    const quint32 h2 = st->addHit(ShowTree::HitScope::Cue, c1, QString());
    st->setLayerLook(h1, st->addLayer(h1, tgt), st->lookForPalette(dimmer(255, "Full")));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto button = [&view](quint32 hit) -> QToolButton * {
        for (QToolButton *b : view.findChildren<QToolButton *>(QStringLiteral("stHit%1").arg(hit)))
            if (b->isVisible())
                return b;
        return nullptr;
    };
    view.tree()->setCurrentItem(rowOf(view.tree(), ShowTreeView::CueNode, c1));
    QTRY_VERIFY(button(h1) != nullptr);
    QVERIFY(button(h2) != nullptr);
    QVERIFY2(button(h1)->text().endsWith("H1 Ahhh"), qPrintable(button(h1)->text()));
    QVERIFY2(button(h2)->text().endsWith("H2"), qPrintable(button(h2)->text()));
    settleDmx(m_doc);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    const Function *f = m_doc->function(st->lookFunction(h1));
    QVERIFY(f != nullptr);
    QTest::mousePress(button(h1), Qt::LeftButton);
    settleDmx(m_doc);
    QVERIFY(f->isRunning());
    QVERIFY(f->startedOnlyByPreview());
    QVERIFY(!button(h1)->styleSheet().isEmpty());       // it says it is on
    if (!shots.isEmpty())
        view.grab().save(shots + QStringLiteral("/hit-buttons.png"));
    QTest::mouseRelease(button(h1), Qt::LeftButton);
    QTRY_VERIFY((settleDmx(m_doc), !f->isRunning()));
    QTRY_VERIFY(button(h1)->styleSheet().isEmpty());
    // A cue with none shows no row.
    view.tree()->setCurrentItem(rowOf(view.tree(), ShowTreeView::CueNode, c2));
    QTRY_VERIFY(button(h1) == nullptr);
    QVERIFY(button(h2) == nullptr);
}

/* The owner on the X-Touch, 2026-12-26: "we might need to hilight which it
   is about to go on next drop". With a key given Fire Hit, the HITS button
   of the one it fires next has GO's next outline and its tip names the key;
   a press of the key moves it on. With no key that has the job, none is. */
void ShowTreeView_Test::theHitFireHitTakesNextIsOutlined()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    ControlMap *cm = m_doc->controlMap();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(100, "Low"))));
    const quint32 h1 = st->addHit(ShowTree::HitScope::Cue, c1, "Ahhh");
    const quint32 h2 = st->addHit(ShowTree::HitScope::Cue, c1, "Ooh");
    st->setLayerLook(h1, st->addLayer(h1, tgt), st->lookForPalette(dimmer(255, "Full")));
    st->setLayerLook(h2, st->addLayer(h2, tgt), st->lookForPalette(dimmer(200, "Most")));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto button = [&view](quint32 hit) -> QToolButton * {
        for (QToolButton *b : view.findChildren<QToolButton *>(QStringLiteral("stHit%1").arg(hit)))
            if (b->isVisible())
                return b;
        return nullptr;
    };
    view.tree()->setCurrentItem(rowOf(view.tree(), ShowTreeView::CueNode, c1));
    st->pickCue(c1);
    settleDmx(m_doc);
    QTRY_VERIFY(button(h1) != nullptr && button(h2) != nullptr);
    const QString outline = StateColours::outlineStyle(StateColours::Standby, 2);
    const QString plainTip = button(h1)->toolTip();
    // No key has Fire Hit: neither is marked.
    QVERIFY(cm->fireHitControls().isEmpty());
    QVERIFY(!button(h1)->styleSheet().contains(outline));
    QVERIFY(!button(h2)->styleSheet().contains(outline));

    // A key given Fire Hit: H1 is next, at once.
    cm->setBinding(ControlMap::Binding(0, 7, ControlMap::job(ControlMap::FireHitTarget), ControlMap::Momentary));
    QCOMPARE(st->nextHitToFire(), h1);
    QVERIFY2(button(h1)->styleSheet().contains(outline), qPrintable(button(h1)->styleSheet()));
    QVERIFY(!button(h2)->styleSheet().contains(outline));
    QVERIFY2(button(h1)->toolTip().startsWith(ShowTreeView::tr("%1 fires this hit next.").arg(ShowTreeView::tr("Fire Hit"))),
             qPrintable(button(h1)->toolTip()));
    QVERIFY(button(h1)->toolTip().endsWith(plainTip));
    QCOMPARE(button(h2)->toolTip().contains(ShowTreeView::tr("fires this hit next")), false);
    // The key pressed: H1 fires, the outline moves to H2.
    cm->handleInput(0, 7, 255);
    settleDmx(m_doc);
    QCOMPARE(st->nextHitToFire(), h2);
    QVERIFY(!button(h1)->styleSheet().contains(outline));
    QVERIFY2(button(h2)->styleSheet().contains(outline), qPrintable(button(h2)->styleSheet()));
    QCOMPARE(button(h1)->toolTip(), plainTip);
    if (!qEnvironmentVariable("QLC_SHOT_DIR").isEmpty())
        view.grab().save(qEnvironmentVariable("QLC_SHOT_DIR") + QStringLiteral("/hit-buttons-next.png"));
    cm->handleInput(0, 7, 0);
    // The key's job taken away: none marked.
    QVERIFY(cm->removeBinding(ControlMap::job(ControlMap::FireHitTarget)));
    QVERIFY(!button(h1)->styleSheet().contains(outline));
    QVERIFY(!button(h2)->styleSheet().contains(outline));
}

void ShowTreeView_Test::theLiveCueHasABar()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(255, "Full"))));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(dimmer(128, "Half"))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.refreshLiveCues();
    QVERIFY(view.liveCues().isEmpty());

    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    settleDmx(m_doc);
    view.refreshLiveCues();
    QVERIFY(view.isLiveCue(c1));
    QVERIFY(!view.isLiveCue(c2));
    // The bar is painted at the row's left edge, Live's fill.
    QTreeWidgetItem *row = rowOf(view.tree(), ShowTreeView::CueNode, c1);
    QVERIFY(row != nullptr);
    view.tree()->scrollToItem(row);
    QCoreApplication::processEvents();
    const QRect rect = view.tree()->visualItemRect(row);
    const QImage shot = view.tree()->viewport()->grab().toImage();
    const QColor edge = shot.pixelColor(1, rect.center().y());
    QCOMPARE(edge.rgb(), StateColours::fill(StateColours::Live).rgb());

    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, QString(), QString() }));
    settleDmx(m_doc);
    view.refreshLiveCues();
    QVERIFY(view.isLiveCue(c2));
    QVERIFY(!view.isLiveCue(c1));
    // The live bar follows on its own, four times a second, while the tab shows.
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(ch != nullptr);
    ch->stop(FunctionParent::master());
    settleDmx(m_doc);
    QTRY_VERIFY_WITH_TIMEOUT(view.liveCues().isEmpty(), 2000);
    // A hit fired over the cue in edit (dink, 2026-12-23: "I see no indication it did"): its row too, at once.
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, c1, "Ahhh");
    QVERIFY(st->setTargetLook(hit, tgt, st->lookForPalette(dimmer(200, "Hit"))));
    st->pickCue(c1);
    settleDmx(m_doc);
    view.refreshLiveCues();
    QVERIFY(!view.isLiveCue(hit));
    QVERIFY(st->fireHitOverPreview(hit));
    settleDmx(m_doc);
    view.refreshLiveCues();
    QVERIFY(view.isLiveCue(hit));
    m_doc->function(st->lookFunction(hit))->stop(FunctionParent::controlMap());
    settleDmx(m_doc);
    QTRY_VERIFY_WITH_TIMEOUT(!view.isLiveCue(hit), 2000);
}

/* B: a click on a Looks chip opens a value popover with what a designer
   says at a tech -- warmer, paler, down five -- and where it applies:
   this cue only (the next cue keeps what it had), from here on, or a
   shared palette everywhere. Never Everywhere by default. */
void ShowTreeView_Test::theValuePopoverNudgesThisCueOnly()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    st->addCue(list, 0, "Two");
    st->addCue(list, 1, "Three");
    const Target tgt = groupTarget(towers->id());
    const quint32 l1 = st->addLayer(c1, tgt);
    const quint32 white = colour(QColor("#ffffff"), "Open White");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(white)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QTreeWidgetItem *layer = rowOf(view.tree(), ShowTreeView::LayerNode, l1, c1);
    QVERIFY(layer != nullptr);
    QVERIFY(view.openValuePopover(layer, KeyColour));
    QVERIFY(view.dockedPickerOpen());
    QCOMPARE(view.popoverColour(), QColor("#ffffff"));
    QCOMPARE(view.popoverScope(), int(ShowTreeView::ScopeThisCue));
    // Used once: no Everywhere. It tracks on to cue 3: From here on is offered.
    QVERIFY(!view.popoverOffersEverywhere());
    QVERIFY2(view.popoverScopeText(ShowTreeView::ScopeFromHere).contains("3"),
             qPrintable(view.popoverScopeText(ShowTreeView::ScopeFromHere)));
    QVERIFY(view.findChild<QPushButton *>("stNudge_warmer") != nullptr);

    view.nudgePopover("warmer");
    view.nudgePopover("warmer");
    const QColor warm = view.popoverColour();
    QCOMPARE(warm.rgb(), ValueNudge::warmer(QColor("#ffffff"), 2).rgb());
    // Reset is back where it opened; then warm again.
    view.nudgePopover("reset");
    QCOMPARE(view.popoverColour(), QColor("#ffffff"));
    view.nudgePopover("warmer");
    view.nudgePopover("warmer");

    const int depth = st->undoDepth();
    view.applyDockedPicker();
    QCOMPARE(st->undoDepth(), depth + 1);
    // Cue 1 is warmer; the palette and cue 2 keep the white.
    const CueList *cl = st->cueList(list);
    const QList<ResolvedCue> r = st->resolved(*cl);
    const QLCPalette *now = m_doc->palette(r.at(0).layer(tgt)->values.value(KeyColour).look.palettes.first());
    QVERIFY(now != nullptr);
    QCOMPARE(now->rgbValue().rgb(), warm.rgb());
    QCOMPARE(m_doc->palette(white)->rgbValue(), QColor("#ffffff"));
    QCOMPARE(r.at(1).layer(tgt)->values.value(KeyColour).look.palettes.first(), white);
    QCOMPARE(r.at(2).layer(tgt)->values.value(KeyColour).look.palettes.first(), white);
    // One undo puts it all back.
    QVERIFY(st->undo());
    QCOMPARE(st->resolved(*st->cueList(list)).at(0).layer(tgt)->values.value(KeyColour).look.palettes.first(), white);
}

void ShowTreeView_Test::theValuePopoverChangesASharedPaletteEverywhere()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *floor = group("Floor", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 half = dimmer(128, "Half");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(half)));
    const quint32 l2 = st->addLayer(c2, groupTarget(floor->id()));
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(half)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.tree()->expandAll();
    QVERIFY(view.openValuePopover(rowOf(view.tree(), ShowTreeView::LayerNode, l1, c1), KeyDimmer));
    QCOMPARE(view.popoverLevel(), 50);
    QVERIFY(view.popoverOffersEverywhere());
    QCOMPARE(view.popoverScope(), int(ShowTreeView::ScopeThisCue));
    view.nudgePopover("up");
    view.nudgePopover("up", true);
    QCOMPARE(view.popoverLevel(), 56);
    view.setPopoverScope(ShowTreeView::ScopeEverywhere);
    view.applyDockedPicker();
    // The palette itself: both cues play it.
    QCOMPARE(m_doc->palette(half)->value().toInt(), qRound(56 * 255.0 / 100.0));
    QCOMPARE(st->cue(c1)->layer(l1)->look(KeyDimmer)->palettes.first(), half);
    QCOMPARE(st->cue(c2)->layer(l2)->look(KeyDimmer)->palettes.first(), half);

    // Opened again: This cue only, never Everywhere remembered.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(view.openValuePopover(rowOf(view.tree(), ShowTreeView::LayerNode, l2, c2), KeyDimmer));
    QCOMPARE(view.popoverScope(), int(ShowTreeView::ScopeThisCue));
    view.closeDockedPicker();
}

void ShowTreeView_Test::aRenamedCueIsRenamedInTheContextBar()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Opening");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cue));
    QLabel *name = view.contextBar("stCue")->findChild<QLabel *>("stCueEditName");
    QLabel *kind = view.contextBar("stCue")->findChild<QLabel *>("stCueEditKind");
    QVERIFY(name != nullptr && kind != nullptr);
    QVERIFY2(name->text().contains("Opening"), qPrintable(name->text()));

    // Typed, as in the review.
    QVERIFY(view.runCommand("rename \"House Out\""));
    QVERIFY2(name->text().contains("House Out"), qPrintable(name->text()));
    // On the page, and its time.
    view.m_cueName->setText("Fanfare");
    emit view.m_cueName->editingFinished();
    QVERIFY2(name->text().contains("Fanfare"), qPrintable(name->text()));
    QVERIFY(view.runCommand("fade 4"));
    QVERIFY2(kind->text().contains("4s"), qPrintable(kind->text()));
    // A new number; and undo has the names back.
    QVERIFY(view.runCommand("renumber to 7"));
    QVERIFY2(name->text().contains("7"), qPrintable(name->text()));
    while (st->cue(cue)->name != "Opening")
        QVERIFY(st->undo());
    QVERIFY2(name->text().contains("Opening"), qPrintable(name->text()));

    // Docked in the Workbench: its title too.
    QVERIFY(view.openInWorkbench(cue));
    QVERIFY(st->renameNode(cue, "Overture"));
    QCoreApplication::processEvents();
    QVERIFY2(view.dockedWorkbench()->m_title->text().contains("Overture"),
             qPrintable(view.dockedWorkbench()->m_title->text()));
}

/* C: one context bar at the top of the cue page -- EDITING (green: on
   stage; grey: not; amber: held by a GO; blue: only while Blind is on), the cue whole, what it is, ⓘ,
   PREVIEW On stage | Screens only, Play, Solo -- and a STAGE line only while
   the stage shows something else. */
void ShowTreeView_Test::aPageAtRestIsNotLaidOutAgain()
{
    /* The bar on top of a cue's and a layer's page asked for a new layout each
       time it was laid out: with one picked, the app was never done, and kept
       a processor busy for as long as it was (2026-12-31). */
    struct Counter final : public QObject
    {
        QHash<QObject *, int> layouts;
        bool eventFilter(QObject *o, QEvent *e) override
        {
            if (e->type() == QEvent::LayoutRequest)
                ++layouts[o];
            return false;
        }
    } counter;
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Opening");
    const quint32 layer = st->addLayer(cue, groupTarget(towers->id()));
    QVERIFY(st->setTargetLook(cue, groupTarget(towers->id()), st->lookForPalette(dimmer(255, "Full"))));
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    for (quint32 node : { cue, layer })
        for (int width : { 1500, 1000, 700 })       // the bar on one row, on two and on three
        {
            view.resize(width, 700);
            QVERIFY(view.selectNode(node));
            QTest::qWait(100);
            counter.layouts.clear();
            qApp->installEventFilter(&counter);
            QTest::qWait(60);
            qApp->removeEventFilter(&counter);
            for (auto it = counter.layouts.cbegin(); it != counter.layouts.cend(); ++it)
                QVERIFY2(it.value() <= 5, qPrintable(QString("%1 laid out %2 times in 60 ms, %3 px wide")
                                                         .arg(it.key()->objectName()).arg(it.value()).arg(width)));
        }
}

void ShowTreeView_Test::theContextBarSaysWhatIsInEditAndOnStage()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Opening");
    const quint32 c2 = st->addCue(list, 0, "Ballad");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(255, "Full"))));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(dimmer(128, "Half"))));
    Cue *ballad = const_cast<Cue *>(st->cue(c2));
    ballad->fadeIn = 3000;
    ballad->fadeOut = 2000;

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c2));
    QCoreApplication::processEvents();
    QWidget *bar = view.contextBar("stCue");
    QVERIFY(bar != nullptr && bar->isVisible());
    QLabel *editing = bar->findChild<QLabel *>("stCueEditing");
    QLabel *name = bar->findChild<QLabel *>("stCueEditName");
    QLabel *kind = bar->findChild<QLabel *>("stCueEditKind");
    QToolButton *stage = bar->findChild<QToolButton *>("stCueStage");
    QVERIFY(editing && name && kind && stage);
    QVERIFY2(name->text().contains("Ballad"), qPrintable(name->text()));
    QVERIFY2(kind->text().startsWith(QString::fromUtf8("CUE · ")), qPrintable(kind->text()));
    QVERIFY2(kind->text().contains(QString::fromUtf8("↑3s ↓2s")), qPrintable(kind->text()));
    QVERIFY(kind->text().endsWith("hold GO"));
    // Design, on stage: green, no STAGE line.
    QCOMPARE(view.contextEditingRole(), int(StateColours::Live));
    QVERIFY(editing->styleSheet().contains(StateColours::fill(StateColours::Live).name()));
    QVERIFY(stage->isHidden());
    // The Play / Solo pair is in it; on a page this narrow it takes two
    // short rows at most (one where both halves fit). The wrap is queued
    // (BarWrap, after the page's own layout pass), so it settles a moment on.
    QVERIFY(bar->findChild<QToolButton *>("stCuePlay") != nullptr);
    QTRY_VERIFY(bar->findChild<QWidget *>("stCueContext")->height() <= 2 * 32 + 4);
    QVERIFY(bar->findChild<QToolButton *>("stCueFocusMenu") != nullptr);
    QVERIFY(view.contextInfoText().contains("In Main"));

    // GO plays the run: it holds the stage (amber), and STAGE names its cue.
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, st->cueNumber(*st->listOfCue(c1), 0), QString() }));
    settleDmx(m_doc);
    view.refreshLiveCues();
    QTRY_COMPARE(view.contextEditingRole(), int(StateColours::Warn));
    QTRY_VERIFY(stage->isVisible());
    QVERIFY2(stage->text().contains("Opening") && stage->text().contains("Main"), qPrintable(stage->text()));
    // Clicking it selects the live cue.
    stage->click();
    QCOMPARE(view.currentCueId(), c1);

    // Operate: not on stage, said in words. Not Blind: that is a button.
    m_doc->setMode(Doc::Operate);
    QVERIFY(view.selectNode(c2));
    QCoreApplication::processEvents();
    QTRY_COMPARE(view.contextEditingRole(), int(StateColours::Muted));
    QCOMPARE(editing->text(), QString::fromUtf8("EDITING · NOT ON STAGE"));
    QVERIFY(!bar->findChild<QToolButton *>("stCueScreensOnly")->isEnabled());
    m_doc->setMode(Doc::Design);
}

/* "says editing in blind .. but not in blind mode?" (2026-12-25): BLIND, and
   its blue, only while Blind is on -- in Operate, in Design, on the badge,
   the header's line and the docked Workbench. */
void ShowTreeView_Test::blindIsSaidOnlyWhileBlindIsOn()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Opening");
    const quint32 c2 = st->addCue(list, 0, "Ballad");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(255, "Full"))));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(dimmer(128, "Half"))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *editing = view.contextBar("stCue")->findChild<QLabel *>("stCueEditing");
    QVERIFY(editing != nullptr);
    const QString blue = StateColours::fill(StateColours::Blind).name();
    auto saysBlind = [&]() {
        return editing->text().contains("BLIND") || editing->styleSheet().contains(blue)
               || view.previewText().contains("blind", Qt::CaseInsensitive);
    };

    // Design: previewing, stopped, and with Blind on (the rig is muted).
    QVERIFY(view.selectNode(c2));
    QCoreApplication::processEvents();
    QVERIFY2(!saysBlind(), qPrintable(editing->text()));
    view.contextBar("stCue")->findChild<QToolButton *>("stCuePlay")->click();
    QCOMPARE(editing->text(), QString::fromUtf8("EDITING · NOT ON STAGE"));
    QVERIFY(!saysBlind());
    m_doc->inputOutputMap()->setOutputInhibited(true);
    QCOMPARE(editing->text(), QString::fromUtf8("EDITING · BLIND"));
    QVERIFY(editing->styleSheet().contains(blue));
    m_doc->inputOutputMap()->setOutputInhibited(false);
    QVERIFY(!saysBlind());

    // Operate, another cue live: his picture.
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, st->cueNumber(*st->cueList(list), 0), QString() }));
    settleDmx(m_doc);
    QVERIFY(view.selectNode(c2));
    view.refreshLiveCues();
    QTRY_COMPARE(st->runningCue(list), c1);
    view.blindChanged();
    QCOMPARE(editing->text(), QString::fromUtf8("EDITING · NOT ON STAGE"));
    QVERIFY2(!saysBlind(), qPrintable(view.previewText()));
    // The live cue itself in edit.
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QCOMPARE(editing->text(), QString::fromUtf8("EDITING · SHOWS ON NEXT GO"));
    // The Blind view on: now it says so; off: not any more.
    OnView::setBlindView(true);
    view.blindChanged();
    QCOMPARE(editing->text(), QString::fromUtf8("EDITING · BLIND"));
    QVERIFY(view.previewText().startsWith("Blind"));
    OnView::setBlindView(false);
    view.blindChanged();
    QVERIFY(!saysBlind());

    // The docked Workbench, the same.
    QVERIFY(view.openInWorkbench(c2, invalidId()));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    QLabel *band = bench->findChild<QLabel *>("workbenchDockBand");
    QVERIFY(band != nullptr);
    QLabel *line = bench->m_onRig;
    auto benchSaysBlind = [&]() {
        return line->text().contains("blind", Qt::CaseInsensitive)
               || line->styleSheet().contains(BlindStyle::colour()) || band->styleSheet().contains(blue);
    };
    QVERIFY2(line->text().startsWith("Not on stage"), qPrintable(line->text()));
    QVERIFY(!benchSaysBlind());
    OnView::setBlindView(true);
    bench->blindChanged();
    QVERIFY(band->styleSheet().contains(blue));
    QVERIFY(benchSaysBlind());
    OnView::setBlindView(false);
    bench->blindChanged();
    QVERIFY(!benchSaysBlind());
    m_doc->setMode(Doc::Design);
}

/* What an edit in Operate does to the stage, by what is edited. */
void ShowTreeView_Test::whatAnEditInOperateReaches()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Setup");
    const quint32 c2 = st->addCue(list, 0, "Verse 2");
    const Target tgt = groupTarget(towers->id());
    const quint32 shared = dimmer(200, "Shared");
    const quint32 other = dimmer(90, "Other");
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(shared)));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(shared)));
    const quint32 l1 = st->cue(c1)->layers.first().id, l2 = st->cue(c2)->layers.first().id;
    ShowTreeView view(nullptr, m_doc);
    m_doc->setMode(Doc::Operate);
    QVERIFY(m_doc->showControl()->execute({ ShowControl::Go, st->cueNumber(*st->cueList(list), 0), QString() }));
    QCOMPARE(int(settleDmx(m_doc)[0]), 200);

    // Another cue's layer, and the live cue's own: both wait for a GO.
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(other)));
    QCOMPARE(int(settleDmx(m_doc)[0]), 200);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(other)));
    QCOMPARE(int(settleDmx(m_doc)[0]), 200);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(shared)));
    // Changing it everywhere is offered with its price said on the choice.
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(shared)));
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.openValuePopover(rowOf(view.tree(), ShowTreeView::LayerNode, l2, c2), KeyDimmer));
    QVERIFY2(view.popoverScopeText(ShowTreeView::ScopeEverywhere).endsWith("changes the stage now"),
             qPrintable(view.popoverScopeText(ShowTreeView::ScopeEverywhere)));
    view.closeDockedPicker();
    // The palette itself, which the live cue plays: at once. The help and the
    // tooltips say so; change them with this.
    m_doc->palette(shared)->setValue(120);
    view.paletteEdited(shared, true);
    QCOMPARE(int(settleDmx(m_doc)[0]), 120);
    m_doc->setMode(Doc::Design);
}

/* "CUE · List default · ↑2s ↓0s · hold GO" cut off top and bottom beside a
   cue's name (his Mac, 2026-12-25): every line of both shows, at any width. */
void ShowTreeView_Test::theContextBarNeverCutsItsText()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    st->addCue(list, -1, "Opening");
    const quint32 c2 = st->addCue(list, 0, "Verse 2");
    // A wider font too: buildhost's took a line more than CI's (2026-12-25).
    const QFont plain = QApplication::font();
    auto restore = qScopeGuard([plain]() { QApplication::setFont(plain); });
    for (int wider : { 0, 8, 15 })
    {
    QFont f = plain;
    f.setStretch(100 + wider);
    QApplication::setFont(f);
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c2));
    QWidget *bar = view.contextBar("stCue");
    QLabel *name = bar->findChild<QLabel *>("stCueEditName");
    QLabel *kind = bar->findChild<QLabel *>("stCueEditKind");
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    for (int mode = 0; mode < 2; ++mode)
    {
        m_doc->setMode(mode == 0 ? Doc::Design : Doc::Operate);
        for (int width : { 900, 1100, 1250, 1400, 1600, 1900 })
        {
            view.resize(width, 800);
            QTest::qWait(30);
            for (QLabel *l : { name, kind })
                QTRY_VERIFY2(l->height() >= l->heightForWidth(l->width())
                                 && l->visibleRegion().boundingRect().height() >= l->heightForWidth(l->width()),
                             qPrintable(QString("%1 at %2: %3 x %4, wants %5").arg(l->text()).arg(width)
                                            .arg(l->width()).arg(l->height()).arg(l->heightForWidth(l->width()))));
            // Its text, not the label: beside a taller badge or button the
            // label is stretched to the row (Windows, 32 px for one line).
            const int kindText = kind->heightForWidth(kind->width());
            QVERIFY2(kindText <= 2 * kind->fontMetrics().lineSpacing() + 4,
                     qPrintable(QString("%1, font +%2%: %3 px tall, %4 wide, name %5 wide").arg(width).arg(wider)
                                    .arg(kindText).arg(kind->width()).arg(name->width())));
            if (!shots.isEmpty() && wider == 0)
                view.grab().save(QString("%1/context-%2-%3.png").arg(shots, mode == 0 ? "design" : "operate").arg(width));
        }
    }
    m_doc->setMode(Doc::Design);

    // The MIB button: the arrow never sits on its letters, lit or not.
    MoveInBlackButton *mib = view.moveInBlackButton();
    for (bool on : { false, true })
    {
        mib->setChecked(on);
        QStyleOptionToolButton opt;
        opt.initFrom(mib);
        opt.subControls = QStyle::SC_ToolButton | QStyle::SC_ToolButtonMenu;
        opt.features = QStyleOptionToolButton::MenuButtonPopup;
        const int arrow = mib->style()->subControlRect(QStyle::CC_ToolButton, &opt, QStyle::SC_ToolButtonMenu, mib).width();
        QVERIFY2(mib->width() >= mib->fontMetrics().horizontalAdvance(mib->text()) + 2 * arrow,
                 qPrintable(QString("%1 px, arrow %2").arg(mib->width()).arg(arrow)));
    }
    }
}

void ShowTreeView_Test::screensOnlyKeepsTheStage()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(255, "Full"))));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(dimmer(128, "Half"))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QCOMPARE(st->previewedCue(), c1);
    QCOMPARE(int(settleDmx(m_doc)[0]), 255);

    QToolButton *screens = view.contextBar("stCue")->findChild<QToolButton *>("stCueScreensOnly");
    screens->click();
    QVERIFY(view.previewScreensOnly());
    QCOMPARE(int(settleDmx(m_doc)[0]), 0);
    QCOMPARE(view.contextEditingRole(), int(StateColours::Muted));
    QCOMPARE(view.contextEditingBadge(), QString::fromUtf8("EDITING · SCREENS ONLY"));
    // A pick now goes to the rig views (Blind) only.
    QVERIFY(view.selectNode(c2));
    QCoreApplication::processEvents();
    QCOMPARE(st->editedCue(), c2);
    QCOMPARE(int(settleDmx(m_doc)[0]), 0);
    // Play puts it on stage, and the choice back to On stage.
    view.contextBar("stCue")->findChild<QToolButton *>("stCuePlay")->click();
    QVERIFY(!view.previewScreensOnly());
    QCOMPARE(int(settleDmx(m_doc)[0]), 128);
    QVERIFY(view.contextBar("stCue")->findChild<QToolButton *>("stCueOnStage")->isChecked());
}

void ShowTreeView_Test::previewInDesignIsASettingThatCanFollowTheRun()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const Target tgt = groupTarget(towers->id());
    QVERIFY(st->setTargetLook(c1, tgt, st->lookForPalette(dimmer(255, "Full"))));
    QVERIFY(st->setTargetLook(c2, tgt, st->lookForPalette(dimmer(128, "Half"))));

    QSettings().remove(ShowTreeView::previewWhereKey());
    QCOMPARE(ShowTreeView::previewWhereSetting(), QStringLiteral("stage"));     // today's behaviour
    QSettings().setValue(ShowTreeView::previewWhereKey(), QStringLiteral("bogus"));
    QCOMPARE(ShowTreeView::previewWhereSetting(), QStringLiteral("stage"));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QVERIFY(!view.previewScreensOnly());

    // Screens only, from Settings: the open Show Tree follows at once.
    ShowTreeView::setPreviewWhereSetting(QStringLiteral("screens"));
    QVERIFY(view.previewScreensOnly());
    QVERIFY(view.contextBar("stCue")->findChild<QToolButton *>("stCueScreensOnly")->isChecked());
    ShowTreeView::setPreviewWhereSetting(QStringLiteral("stage"));
    QVERIFY(!view.previewScreensOnly());

    // While a list runs: nothing running, On stage.
    ShowTreeView::setPreviewWhereSetting(QStringLiteral("auto"));
    QVERIFY(!view.previewScreensOnly());
    view.applyPreviewWhere(false);
    QVERIFY(!view.previewScreensOnly());

    // A list starts for real: Screens only.
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(chaser != nullptr);
    chaser->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    QVERIFY(!st->listsRunning().isEmpty());
    view.applyPreviewWhere(false);
    QVERIFY(view.previewScreensOnly());
    QVERIFY(view.contextBar("stCue")->findChild<QToolButton *>("stCueScreensOnly")->isChecked());

    // A click on the bar holds while the run goes on...
    view.contextBar("stCue")->findChild<QToolButton *>("stCueOnStage")->click();
    QVERIFY(!view.previewScreensOnly());
    view.applyPreviewWhere(false);
    QVERIFY(!view.previewScreensOnly());

    // ...until the run stops: On stage again (and Screens only at the next start).
    chaser->stop(FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QCoreApplication::processEvents();
    QVERIFY(st->listsRunning().isEmpty());
    view.contextBar("stCue")->findChild<QToolButton *>("stCueScreensOnly")->click();
    QVERIFY(view.previewScreensOnly());
    view.applyPreviewWhere(false);
    QVERIFY(!view.previewScreensOnly());

    QSettings().remove(ShowTreeView::previewWhereKey());
    view.setPreviewScreensOnly(false);
}

void ShowTreeView_Test::pickersOpenAtTheLayersValueShowLiveAndCancelReverts()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const Target tgt = groupTarget(towers->id());
    const quint32 l1 = st->addLayer(c1, tgt);
    const quint32 blue = st->createInlinePalette(QLCPalette::Color, { "#0000ff" }, "Blue-ish · 1 Towers");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(blue)));
    // (made after the first edit: an edit drops the one-offs nothing plays yet)
    const quint32 level = st->createInlinePalette(QLCPalette::Dimmer, { 128 }, "50% · 1 Towers");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(level)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto choose = [&](const QString &key, const QString &text) {
        // The picker a Cancel or Apply closed goes at the next event loop turn.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QMenu menu;
        view.fillAttributeMenu(&menu, c1, l1, tgt, tgt, key);
        for (QAction *a : menu.actions())
            if (a->text() == text)
            {
                a->trigger();
                return true;
            }
        return false;
    };
    auto colourOf = [&]() { return m_doc->palette(st->cue(c1)->layer(l1)->look(KeyColour)->palettes.first()); };
    auto levelOf = [&]() { return m_doc->palette(st->cue(c1)->layer(l1)->look(KeyDimmer)->palettes.first()); };
    const int depth = st->undoDepth();
    {
        QVariantList early;
        QVERIFY2(view.currentValues(c1, tgt, KeyDimmer, &early), "dimmer not found before any picker");
        QVERIFY2(view.currentValues(c1, tgt, KeyColour, &early), "colour not found before any picker");
    }

    // Colour: opens on the layer's blue, with the stage swatches.
    QVERIFY(choose(KeyColour, "Colour…"));
    QColorDialog *picker = view.findChild<QColorDialog *>("stPickerColour");
    QVERIFY(picker != nullptr);
    QCOMPARE(picker->currentColor().rgb(), QColor("#0000ff").rgb());
    QVERIFY(picker->findChild<StageColourPicker *>() != nullptr);
    // Live: the layer plays the colour before Apply; a second change is still one step.
    picker->setCurrentColor(QColor("#ff0000"));
    QCOMPARE(colourOf()->value().toString().left(7), QString("#ff0000"));
    picker->setCurrentColor(QColor("#00ff00"));
    QCOMPARE(colourOf()->value().toString().left(7), QString("#00ff00"));
    QCOMPARE(st->undoDepth(), depth + 1);
    // Cancel: back to blue, no step, no stray palette.
    view.findChild<QPushButton *>("stPickerCancel")->click();
    QCOMPARE(colourOf()->value().toString().left(7), QString("#0000ff"));
    QCOMPARE(st->undoDepth(), depth);

    // Level: opens at 50%, not 100%.
    {
        QVariantList have;
        const Layer *ly = st->cue(c1)->layer(l1);
        QVERIFY2(view.currentValues(c1, tgt, KeyDimmer, &have),
                 qPrintable(QStringLiteral("dimmer not found after the colour Cancel: look %1, palettes %2, doc has %3")
                            .arg(ly->look(KeyDimmer) != nullptr).arg(ly->look(KeyDimmer) ? ly->look(KeyDimmer)->palettes.count() : -1)
                            .arg(ly->look(KeyDimmer) && !ly->look(KeyDimmer)->palettes.isEmpty()
                                 ? m_doc->palette(ly->look(KeyDimmer)->palettes.first()) != nullptr : -1)));
        QVERIFY2(!have.isEmpty() && have.first().toInt() == 128, qPrintable(QString::number(have.value(0).toInt())));
    }
    QVERIFY(choose(KeyDimmer, "Level…"));
    QSpinBox *spin = view.findChild<QSpinBox *>("stPickerLevel");
    QVERIFY(spin != nullptr);
    QCOMPARE(spin->value(), 50);
    spin->setValue(60);
    QCOMPARE(levelOf()->values().first().toInt(), qRound(60 * 255.0 / 100.0));
    view.findChild<QPushButton *>("stPickerCancel")->click();
    QCOMPARE(levelOf()->values().first().toInt(), 128);
    QCOMPARE(st->undoDepth(), depth);

    // Apply keeps it: one step; applying the same again files nothing new.
    QVERIFY(choose(KeyDimmer, "Level…"));
    spin = view.findChild<QSpinBox *>("stPickerLevel");
    spin->setValue(60);
    spin->setValue(61);
    spin->setValue(60);
    view.findChild<QPushButton *>("stPickerApply")->click();
    QCOMPARE(levelOf()->values().first().toInt(), qRound(60 * 255.0 / 100.0));
    QCOMPARE(st->undoDepth(), depth + 1);
    const int palettes = m_doc->palettes().count();
    QVERIFY(choose(KeyDimmer, "Level…"));
    spin = view.findChild<QSpinBox *>("stPickerLevel");
    QCOMPARE(spin->value(), 60);
    view.findChild<QPushButton *>("stPickerApply")->click();
    QCOMPARE(m_doc->palettes().count(), palettes);
    QCOMPARE(st->undoDepth(), depth + 1);
    // One undo takes the whole pick back.
    QVERIFY(st->undo());
    QCOMPARE(levelOf()->values().first().toInt(), 128);
}

/* A layer with no level (or colour) yet: the picker opens at 100% (white),
   and Apply with nothing moved set nothing, so the lights stayed dark. */
void ShowTreeView_Test::aPickerSetsWhatItShowsWhenThereIsNoneYet()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "One");
    const Target tgt = groupTarget(towers->id());
    const quint32 layer = st->addLayer(cue, tgt);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto choose = [&](const QString &key, const QString &text) {
        // The picker the last button closed goes at the next event loop turn.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QMenu menu;
        view.fillAttributeMenu(&menu, cue, layer, tgt, tgt, key);
        for (QAction *a : menu.actions())
            if (a->text() == text)
            {
                a->trigger();
                return true;
            }
        return false;
    };
    auto look = [&](const QString &key) { return st->cue(cue)->layer(layer)->look(key); };
    auto press = [&view](const char *name) { view.findChild<QPushButton *>(QLatin1String(name))->click(); };
    int depth = st->undoDepth();

    // Opened and cancelled: nothing set.
    QVERIFY(choose(KeyDimmer, "Level…"));
    QCOMPARE(view.findChild<QSpinBox *>("stPickerLevel")->value(), 100);
    press("stPickerCancel");
    QVERIFY(look(KeyDimmer) == nullptr);
    QCOMPARE(st->undoDepth(), depth);

    // Moved and back to 100: the stage shows the 100; Cancel takes it away.
    QVERIFY(choose(KeyDimmer, "Level…"));
    view.findChild<QSpinBox *>("stPickerLevel")->setValue(40);
    view.findChild<QSpinBox *>("stPickerLevel")->setValue(100);
    QVERIFY(look(KeyDimmer) != nullptr);
    QCOMPARE(m_doc->palette(look(KeyDimmer)->palettes.first())->value().toInt(), 255);
    press("stPickerCancel");
    QVERIFY(look(KeyDimmer) == nullptr);

    // Applied as it opened: 100%, one undo step.
    QVERIFY(choose(KeyDimmer, "Level…"));
    press("stPickerApply");
    QVERIFY2(look(KeyDimmer) != nullptr, "Apply at 100% set nothing");
    QCOMPARE(m_doc->palette(look(KeyDimmer)->palettes.first())->value().toInt(), 255);
    QCOMPARE(st->undoDepth(), depth + 1);

    // A colour the same way: the white it opens on.
    depth = st->undoDepth();
    QVERIFY(choose(KeyColour, "Colour…"));
    press("stPickerApply");
    QVERIFY2(look(KeyColour) != nullptr, "Apply on white set nothing");
    QCOMPARE(m_doc->palette(look(KeyColour)->palettes.first())->value().toString().left(7), QString("#ffffff"));
    QCOMPARE(st->undoDepth(), depth + 1);

    // Set now, so opening and applying it again changes nothing.
    QVERIFY(choose(KeyDimmer, "Level…"));
    press("stPickerApply");
    QCOMPARE(st->undoDepth(), depth + 1);
}

void ShowTreeView_Test::aSecondNewEffectPaletteStartsAfresh()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    LookEditor *ed = view.lookEditor();
    auto browser = [&view]() -> EffectBrowser * {
        for (EffectBrowser *b : view.findChildren<EffectBrowser *>())
            if (b->isVisible())
                return b;
        return nullptr;
    };
    // As a person does: type the name, click the row, Done.
    auto pick = [&](const QString &name) {
        EffectBrowser *b = browser();
        if (b == nullptr)
            return false;
        b->search()->setFocus();
        b->search()->selectAll();
        QTest::keyClicks(b->search(), name);
        QApplication::processEvents();
        for (int i = 0; i < b->list()->count(); ++i)
            if (b->list()->item(i)->text() == name)
            {
                const QRect r = b->list()->visualItemRect(b->list()->item(i));
                QTest::mouseClick(b->list()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
                QApplication::processEvents();
                view.findChild<QPushButton *>("effectPickerDone")->click();
                return true;
            }
        return false;
    };

    const quint32 first = view.newPaletteFromLibrary(QLCPalette::Effect);
    QTRY_VERIFY(ed->effectPickerOpen());
    QVERIFY(pick("Color Chase"));
    QCOMPARE(m_doc->palette(first)->name(), QString("Color Chase"));

    // The second, made while the editor shows the first.
    const quint32 second = view.newPaletteFromLibrary(QLCPalette::Effect);
    QLCPalette *p = m_doc->palette(second);
    QTRY_VERIFY(ed->effectPickerOpen());
    QCOMPARE(p->name(), QString("New Effect"));
    QVERIFY(p->scriptPath().isEmpty());
    QVERIFY(pick("Sparkle"));
    QCOMPARE(p->name(), QString("Sparkle"));
    QCOMPARE(m_doc->palette(first)->name(), QString("Color Chase"));

    // A third with the editor closed first (↩ Back, Esc): the picker opens
    // by itself all the same.
    QTest::keyClick(&view, Qt::Key_Escape);
    QTRY_VERIFY(!ed->isVisible());
    const quint32 third = view.newPaletteFromLibrary(QLCPalette::Effect);
    QTRY_VERIFY(ed->effectPickerOpen());
    QCOMPARE(m_doc->palette(third)->name(), QString("New Effect"));
    QVERIFY(pick("Rainbow"));
    QCOMPARE(m_doc->palette(third)->name(), QString("Rainbow"));
}

/* ------------------------------------------------------------------ */
/* 0.3.1 (lyr): moving layers                                          */
/* ------------------------------------------------------------------ */

static QStringList layerTargets(const ShowTreeController *st, quint32 cue, ShowTreeView_Test *)
{
    QStringList out;
    for (const Layer &l : st->cue(cue)->layers)
        out << st->targetLabel(l.target);
    return out;
}

/* Branson (build 2593): "can't cut/paste a layer from places". ⌘X marks the
   layers, ⌘V on a cue moves them there -- one undo step for the pair; several
   selected layers go together; a reusable layer stays the same reusable. */
void ShowTreeView_Test::cutAndPasteMovesLayersInOneUndoStep()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *floor = group("Floor", 3, 1);
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target tt, tu, tf;
    tt.groups << towers->id();
    tu.groups << usts->id();
    tf.groups << floor->id();
    const quint32 lt = st->addLayer(c1, tt);
    const quint32 lu = st->addLayer(c1, tu);
    st->addLayer(c2, tf);
    st->setLayerLook(c1, lt, st->lookForPalette(blue));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    // Cut one layer of One, paste on cue Two: it is Two's now (looks and all).
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lt, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Cut);
    QCOMPARE(st->cue(c1)->layers.count(), 2);               // cut alone takes nothing away
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "Towers" }));
    QVERIFY(st->cue(c2)->layer(lt) != nullptr);             // the same layer: id kept
    QVERIFY(st->cue(c2)->layer(lt)->look(KeyColour) != nullptr);
    // The clipboard is spent: a second paste does nothing.
    QTest::keySequence(tree, QKeySequence::Paste);
    // One undo puts it all back; redo moves it again.
    QVERIFY(st->undo());
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs" }));
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor" }));
    QVERIFY(st->redo());
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "USTs" }));
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "Towers" }));
    QVERIFY(st->undo());

    // Several selected layers move together, in their order.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lt, c1));
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lu, c1), Qt::ControlModifier);
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Cut);
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QVERIFY(st->cue(c1)->layers.isEmpty());
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "Towers", "USTs" }));
    QVERIFY(st->undo());
    QCOMPARE(int(st->cue(c1)->layers.count()), 2);

    // Copy and paste still copy: the original stays.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lu, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Copy);
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QCOMPARE(int(st->cue(c1)->layers.count()), 2);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "USTs" }));
    QVERIFY(st->undo());

    // A reusable layer pastes as the same reusable.
    const quint32 reusable = st->makeLayerReusable(c1, lu, "Back wash");
    QVERIFY(reusable != invalidId());
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lu, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Cut);
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QVERIFY(st->cue(c2)->layer(lu) != nullptr);
    QCOMPARE(st->cue(c2)->layer(lu)->reusable, reusable);
    QCOMPARE(st->reusableUses(reusable).count(), 1);

    // Cut takes layers only: cues are dragged, or copied.
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c1));
    tree->setFocus();
    QVERIFY(!view.cutSelection());
}

/* Paste on a layer's row puts the layers after it; within a cue it is a
   reorder (Cut + Paste) -- and onto its own children's parent it stays whole. */
void ShowTreeView_Test::pasteOnALayerGoesAfterIt()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *floor = group("Floor", 3, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target tt, tu, tf;
    tt.groups << towers->id();
    tu.groups << usts->id();
    tf.groups << floor->id();
    const quint32 lt = st->addLayer(c1, tt);
    const quint32 lu = st->addLayer(c1, tu);
    const quint32 lf = st->addLayer(c1, tf);
    const quint32 other = st->addLayer(c2, tt);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();

    // Reorder: cut Floor, paste on Towers' row: Towers, Floor, USTs.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lf, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Cut);
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lt, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "Floor", "USTs" }));
    QCOMPARE(st->cue(c1)->layers.at(1).id, lf);             // the same layer, not a copy
    QVERIFY(st->undo());
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs", "Floor" }));
    QVERIFY(st->redo());
    QVERIFY(st->undo());

    // Into another cue, after a layer of it: copy pastes after it too.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lu, c1));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Copy);
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, other, c2));
    tree->setFocus();
    QTest::keySequence(tree, QKeySequence::Paste);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Towers", "USTs" }));
    QCOMPARE(int(st->cue(c1)->layers.count()), 3);
    QVERIFY(st->undo());

    // The engine: first place, and a child stays under its parent.
    const QList<QPair<quint32, quint32>> one { qMakePair(c1, lf) };
    QVERIFY(!st->moveLayers(one, c1, ShowTreeController::layerFirst).isEmpty());
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Floor", "Towers", "USTs" }));
    QVERIFY(st->undo());
    QString why;
    const quint32 child = st->addLayer(c1, tu);             // same target as USTs: sets there
    Q_UNUSED(child);
    // A layer cannot be moved after itself.
    QVERIFY(st->moveLayers(one, c1, lf, &why).isEmpty());
    QVERIFY(!why.isEmpty());
}

/* Dragging a layer row moves it (⌥ copies), onto a cue, a layer row (its
   upper half: before it), another cue's layer; a line shows the place. */
void ShowTreeView_Test::aDragMovesLayersAndAltCopiesThem()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *floor = group("Floor", 3, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 hit = st->addLook(prod, "Stab", "Hits");
    Target tt, tu, tf;
    tt.groups << towers->id();
    tu.groups << usts->id();
    tf.groups << floor->id();
    const quint32 lt = st->addLayer(c1, tt);
    const quint32 lu = st->addLayer(c1, tu);
    const quint32 lf = st->addLayer(c2, tf);
    st->setLayerRelease(c1, lu, true);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        (*it)->setExpanded(true);

    auto mimeOf = [](const QList<QPair<quint32, quint32>> &refs) {
        QMimeData *mime = new QMimeData();
        QByteArray data;
        QDataStream ds(&data, QIODevice::WriteOnly);
        for (const auto &r : refs)
            ds << r.first << r.second;
        mime->setData(ShowTreeView::layerMimeType(), data);
        return mime;
    };
    auto dragOnto = [&](QMimeData *mime, QTreeWidgetItem *row, double frac, Qt::KeyboardModifiers mods,
                        bool drop, bool *accepted = nullptr) {
        tree->scrollToItem(row);
        const QRect r = tree->visualItemRect(row);
        const QPoint at(r.center().x(), r.top() + int(r.height() * frac));
        QDragEnterEvent enter(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(tree->viewport(), &enter);
        QDragMoveEvent move(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(tree->viewport(), &move);
        if (accepted != nullptr)
            *accepted = move.isAccepted();
        if (drop)
        {
            QDropEvent d(dragPos(at), Qt::MoveAction, mime, Qt::LeftButton, mods);
            QCoreApplication::sendEvent(tree->viewport(), &d);
        }
    };

    // A drag over a layer row's lower half: accepted, says what, and a line.
    QMimeData *m1 = mimeOf({ qMakePair(c1, lt) });
    bool ok = false;
    dragOnto(m1, rowOf(tree, ShowTreeView::LayerNode, lf, c2), 0.8, Qt::NoModifier, false, &ok);
    QVERIFY(ok);
    QVERIFY2(hint->text().startsWith("Move “Towers” into"), qPrintable(hint->text()));
    QVERIFY(!view.dropIndicator().isNull());
    QVERIFY(view.dropIndicator().height() <= 2);            // a line between rows
    QCOMPARE(view.dropIndicator().top(), tree->visualItemRect(rowOf(tree, ShowTreeView::LayerNode, lf, c2)).bottom() + 1);
    // Alt: copy.
    dragOnto(m1, rowOf(tree, ShowTreeView::LayerNode, lf, c2), 0.8, Qt::AltModifier, false, &ok);
    QVERIFY(ok);
    QVERIFY2(hint->text().startsWith("Copy “Towers” into"), qPrintable(hint->text()));
    // Over the cue row: a frame round it.
    dragOnto(m1, rowOf(tree, ShowTreeView::CueNode, c2), 0.5, Qt::NoModifier, false, &ok);
    QVERIFY(ok);
    QVERIFY(view.dropIndicator().height() > 4);
    // Over a list row: nowhere.
    QTreeWidgetItem *listRow = rowOf(tree, ShowTreeView::ListNode, list);
    QVERIFY(listRow != nullptr);
    dragOnto(m1, listRow, 0.5, Qt::NoModifier, false, &ok);
    QVERIFY(!ok);
    QVERIFY(view.dropIndicator().isNull());

    // Drop: moved after Floor in Two. One undo step.
    dragOnto(m1, rowOf(tree, ShowTreeView::LayerNode, lf, c2), 0.8, Qt::NoModifier, true);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "USTs" }));
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "Towers" }));
    QVERIFY(view.dropIndicator().isNull());
    QVERIFY(st->undo());
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs" }));
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor" }));
    delete m1;

    // Upper half of the first layer: first place; reorders within the cue.
    QMimeData *m2 = mimeOf({ qMakePair(c1, lu) });
    dragOnto(m2, rowOf(tree, ShowTreeView::LayerNode, lt, c1), 0.2, Qt::NoModifier, true);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "USTs", "Towers" }));
    QVERIFY(st->undo());
    // Onto itself: nothing to do, nothing taken.
    dragOnto(m2, rowOf(tree, ShowTreeView::LayerNode, lu, c1), 0.8, Qt::NoModifier, true);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs" }));
    delete m2;

    // ⌥-drag copies: the original stays, an undo step.
    QMimeData *m3 = mimeOf({ qMakePair(c1, lt) });
    dragOnto(m3, rowOf(tree, ShowTreeView::CueNode, c2), 0.5, Qt::AltModifier, true);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs" }));
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "Towers" }));
    QVERIFY(st->undo());
    delete m3;

    // Two layers together, onto a hit: both move; the hit has no Release.
    QMimeData *m4 = mimeOf({ qMakePair(c1, lt), qMakePair(c1, lu) });
    dragOnto(m4, rowOf(tree, ShowTreeView::CueNode, hit), 0.5, Qt::NoModifier, false, &ok);
    QVERIFY(ok);
    QVERIFY2(hint->text().contains("2 layers into"), qPrintable(hint->text()));
    QVERIFY2(hint->text().contains("no Release"), qPrintable(hint->text()));
    dragOnto(m4, rowOf(tree, ShowTreeView::CueNode, hit), 0.5, Qt::NoModifier, true);
    QVERIFY(st->cue(c1)->layers.isEmpty());
    QCOMPARE(layerTargets(st, hit, this), QStringList({ "Towers", "USTs" }));
    for (const Layer &l : st->cue(hit)->layers)
        QVERIFY(!l.release);
    QVERIFY(st->undo());
    QVERIFY(st->cue(c1)->layer(lu)->release);               // undo brings Release back
    delete m4;
}

/* Why a drag only selected: a layer row carried no data, so Qt never began
   the drag. It carries (cue, layer) now -- the selected ones, together --
   and a press and release in place still only selects. */
void ShowTreeView_Test::aLayerRowIsDraggableAndAClickOnlySelects()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target tt, tu;
    tt.groups << towers->id();
    tu.groups << usts->id();
    const quint32 lt = st->addLayer(c1, tt);
    const quint32 lu = st->addLayer(c1, tu);

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QTreeWidgetItem *row = rowOf(tree, ShowTreeView::LayerNode, lt, c1);
    QVERIFY(row != nullptr);
    QVERIFY(row->flags() & Qt::ItemIsDragEnabled);

    // A press and release without moving: selected, nothing moved.
    clickRow(tree, row);
    QCOMPARE(view.currentId(), lt);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs" }));
    // A small wobble (inside the platform's start distance) is a click too.
    QTreeWidgetItem *row2 = rowOf(tree, ShowTreeView::LayerNode, lu, c1);
    const QPoint p = tree->visualItemRect(row2).center();
    QTest::mousePress(tree->viewport(), Qt::LeftButton, Qt::NoModifier, p);
    QTest::mouseMove(tree->viewport(), p + QPoint(1, 1));
    QTest::mouseRelease(tree->viewport(), Qt::LeftButton, Qt::NoModifier, p + QPoint(1, 1));
    QCOMPARE(view.currentId(), lu);
    QCOMPARE(layerTargets(st, c1, this), QStringList({ "Towers", "USTs" }));

    // What a real drag carries: the selected layers.
    clickRow(tree, row);
    clickRow(tree, row2, Qt::ControlModifier);
    QMimeData *mime = view.selectionDragMime();
    QVERIFY(mime != nullptr);
    QVERIFY(mime->hasFormat(ShowTreeView::layerMimeType()));
    const QList<ShowTreeView::LayerRef> refs = ShowTreeView::layersFromMime(mime);
    QCOMPARE(refs.count(), 2);
    QCOMPARE(refs.first(), qMakePair(c1, lt));
    delete mime;
}

/* A hit never tracks: its layers have no Release. */
void ShowTreeView_Test::layersIntoAHitLoseTheirRelease()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 hit = st->addLook(prod, "Stab", "Hits");
    Target tt;
    tt.groups << towers->id();
    const quint32 lt = st->addLayer(c1, tt);
    QVERIFY(st->setLayerRelease(c1, lt, true));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, lt, c1));
    QVERIFY(view.copySelection());
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, hit));
    QVERIFY(view.pasteClipboard());
    QCOMPARE(st->cue(hit)->layers.count(), 1);
    QVERIFY(!st->cue(hit)->layers.first().release);
    QVERIFY(st->cue(c1)->layer(lt)->release);               // the original keeps its own
    // And back into a cue (cut): Release stays off, as it was in the hit.
    clickRow(tree, rowOf(tree, ShowTreeView::LayerNode, st->cue(hit)->layers.first().id, hit));
    QVERIFY(view.cutSelection());
    clickRow(tree, rowOf(tree, ShowTreeView::CueNode, c1));
    QVERIFY(view.pasteClipboard());
    QVERIFY(st->cue(hit)->layers.isEmpty());
}

/* efn: Runs on a Show Tree effect row is an undo step, shared palette or the
   tree's own one-off. */
void ShowTreeView_Test::effectRunsIsAnUndoStep()
{
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, m_doc);
    fx->setName("Confetti");
    m_doc->addPalette(fx);
    ShowTreeController *st = m_doc->showTree();
    const quint32 own = st->createInlinePalette(QLCPalette::Effect, QVariantList(), "Confetti · One Towers");
    QVERIFY(own != QLCPalette::invalidId());
    ShowTreeView view(nullptr, m_doc);

    for (quint32 pid : { fx->id(), own })
    {
        QLCPalette *p = m_doc->palette(pid);
        QVERIFY(p != nullptr);
        QVERIFY(!p->effectParamValues().contains(EffectRuns::runsKey()));
        EffectRunsMenu::apply(m_doc, { pid }, 3);
        QCOMPARE(p->effectParamValues().value(EffectRuns::runsKey(), -1), 3.0);
        QVERIFY(m_doc->paletteOps()->canUndo());
        view.slotUndo();
        QVERIFY2(!p->effectParamValues().contains(EffectRuns::runsKey()), "undo takes Runs back");
        view.slotRedo();
        QCOMPARE(p->effectParamValues().value(EffectRuns::runsKey(), -1), 3.0);
        view.slotUndo();
        // At the end and Length are steps too.
        EffectRunsMenu::apply(m_doc, { pid }, 1, 1);
        QCOMPARE(p->effectParamValues().value(EffectRuns::atEndKey(), -1), 1.0);
        view.slotUndo();
        QVERIFY(!p->effectParamValues().contains(EffectRuns::atEndKey()));
    }
    // Both at once (a layer's palettes): one step.
    EffectRunsMenu::apply(m_doc, { fx->id(), own }, 0);
    view.slotUndo();
    QVERIFY(!m_doc->palette(fx->id())->effectParamValues().contains(EffectRuns::runsKey()));
    QVERIFY(!m_doc->palette(own)->effectParamValues().contains(EffectRuns::runsKey()));
}

/* The command line's `release` takes a ▣ function layer, by its function's
   name, as it does a group. */
void ShowTreeView_Test::releaseTakesAFunctionLayer()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    Scene *haze = new Scene(m_doc);
    haze->setName("Haze look");
    m_doc->addFunction(haze);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target fn, tt;
    fn.function = haze->id();
    tt.groups << towers->id();
    const quint32 lf = st->addLayer(c1, fn);
    const quint32 lt = st->addLayer(c1, tt);

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(c1));
    QVERIFY2(view.runCommand("release Haze look"), qPrintable(view.commandMessage()));
    QVERIFY(st->cue(c1)->layer(lf)->release);
    QVERIFY(!st->cue(c1)->layer(lt)->release);
    QVERIFY(view.runCommand("release Haze look"));            // toggles, as for a group
    QVERIFY(!st->cue(c1)->layer(lf)->release);
    QVERIFY(view.runCommand("release Towers"));
    QVERIFY(st->cue(c1)->layer(lt)->release);
    QVERIFY(!st->cue(c1)->layer(lf)->release);
    QVERIFY(!view.runCommand("release Nothing here"));
    QCOMPARE(int(st->cue(c1)->layers.count()), 2);
}

/* 0.4 changelog: Show Tree hits fade in and out. The hit page's Fade in /
   Fade out boxes set the hit's fades (one undo step, saved), and a hit
   copied and pasted keeps them. */
/* Workflow evaluation F9 / F12: a cue's fades and "Next cue plays on" (GO, or
   Auto-follow after N s) are on its Edit tab, the tree marks an auto-follow,
   and a command error goes on the next selection instead of staying red. */
void ShowTreeView_Test::theEditTabHasFadesAndTheNextCueRow()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 c1 = st->addCueNumbered(list, "1", "One");
    const quint32 c2 = st->addCueNumbered(list, "2", "Two");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    view.showCueTab(ShowTreeView::CueEditTab);
    QDoubleSpinBox *fadeIn = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QDoubleSpinBox *fadeOut = view.findChild<QDoubleSpinBox *>("stCueFadeOut");
    QWidget *row = view.findChild<QWidget *>("stCueFollowRow");
    QComboBox *mode = view.findChild<QComboBox *>("stCueFollowMode");
    QDoubleSpinBox *secs = view.findChild<QDoubleSpinBox *>("stCueFollowSecs");
    QVERIFY(fadeIn && fadeOut && row && mode && secs);
    QVERIFY(fadeIn->isVisibleTo(&view) && fadeOut->isVisibleTo(&view) && row->isVisibleTo(&view));
    QVERIFY(!view.findChild<QDoubleSpinBox *>("stCueHold")->isVisibleTo(&view));
    QCOMPARE(mode->currentData().toInt(), 0);                  // GO
    QVERIFY(!secs->isEnabled());

    // Auto-follow after 2 s writes the cue's hold; the tree marks it.
    mode->setCurrentIndex(1);
    emit mode->activated(1);
    QVERIFY(secs->isEnabled());
    QCOMPARE(st->cue(c1)->hold, 0u);
    secs->setValue(2);
    secs->setFocus();
    emit secs->editingFinished();
    QCOMPARE(st->cue(c1)->hold, 2000u);
    QVERIFY(rowOf(view.tree(), c1)->text(ShowTreeView::FlagsCol).contains(QStringLiteral("↧")));
    QVERIFY(!rowOf(view.tree(), c2)->text(ShowTreeView::FlagsCol).contains(QStringLiteral("↧")));
    // The page shows it again on coming back to the cue.
    QVERIFY(view.selectNode(c2));
    QCOMPARE(mode->currentData().toInt(), 0);
    QVERIFY(view.selectNode(c1));
    QCOMPARE(mode->currentData().toInt(), 1);
    QCOMPARE(secs->value(), 2.0);
    // Back to GO.
    mode->setCurrentIndex(0);
    emit mode->activated(0);
    QCOMPARE(st->cue(c1)->hold, Function::infiniteSpeed());
    QVERIFY(!rowOf(view.tree(), c1)->text(ShowTreeView::FlagsCol).contains(QStringLiteral("↧")));

    // A command error stands until the next selection.
    QVERIFY(!view.runCommand("blorp"));
    QVERIFY(!view.commandMessage().isEmpty());
    QVERIFY(view.selectNode(c2));
    QVERIFY2(view.commandMessage().isEmpty(), qPrintable(view.commandMessage()));
    // ...or 8 s on its own.
    QVERIFY(!view.runCommand("blorp"));
    QVERIFY(!view.commandMessage().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(view.commandMessage().isEmpty(), 10000);
}

void ShowTreeView_Test::theHitPageFadeBoxesSetTheHitsFades()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 hit = st->addLook(prod, "Stab", "Hits");

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&view));
    QVERIFY(view.selectNode(hit));
    QDoubleSpinBox *in = view.findChild<QDoubleSpinBox *>("stCueFadeIn");
    QDoubleSpinBox *out = view.findChild<QDoubleSpinBox *>("stCueFadeOut");
    QVERIFY(clickCueTabOf(&view, in));
    QVERIFY(in->isVisibleTo(&view) && out->isVisibleTo(&view));
    const QString before = treeState(m_doc);

    // Typed in both boxes, then Tab out: committed together.
    in->setFocus();
    QTRY_VERIFY(in->hasFocus());
    in->selectAll();
    QTest::keyClicks(in, "1.5");
    QTest::keyClick(in, Qt::Key_Tab);
    out->setFocus();
    QTRY_VERIFY(out->hasFocus());
    out->selectAll();
    QTest::keyClicks(out, "3");
    QTest::keyClick(out, Qt::Key_Return);
    QCOMPARE(st->cue(hit)->fadeIn, 1500u);
    QCOMPARE(st->cue(hit)->fadeOut, 3000u);
    Collection *col = qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection));
    QVERIFY(col != nullptr);
    QCOMPARE(col->hitFadeIn(), 1500u);
    QCOMPARE(col->hitFadeOut(), 3000u);

    // Saved: the production's XML carries both.
    auto xmlOf = [&]() {
        QByteArray xml;
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buffer);
        for (const Production &p : st->productions())
            ShowTree::saveXML(&w, p);
        return QString::fromUtf8(xml);
    };
    QVERIFY2(xmlOf().contains("1500") && xmlOf().contains("3000"), qPrintable(xmlOf()));

    // A copy pasted next to it keeps the fades.
    const QList<quint32> hitsBefore = st->allHits();
    QTreeWidgetItem *row = nullptr;
    for (QTreeWidgetItemIterator i(view.tree()); *i && row == nullptr; ++i)
        if ((*i)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && (*i)->data(0, ShowTreeView::IdRole).toUInt() == hit)
            row = *i;
    QVERIFY(row != nullptr);
    QTest::mouseClick(view.tree()->viewport(), Qt::LeftButton, Qt::NoModifier, view.tree()->visualItemRect(row).center());
    QVERIFY(view.copySelection());
    QVERIFY(view.pasteClipboard());
    QList<quint32> added = st->allHits();
    for (quint32 id : hitsBefore)
        added.removeAll(id);
    QCOMPARE(int(added.count()), 1);
    QCOMPARE(st->cue(added.first())->fadeIn, 1500u);
    QCOMPARE(st->cue(added.first())->fadeOut, 3000u);
    QVERIFY(st->undo());                                   // the paste
    QCOMPARE(int(st->allHits().count()), int(hitsBefore.count()));

    // Each box is one undo step, and its collection follows.
    QVERIFY(st->undo());
    QCOMPARE(st->cue(hit)->fadeOut, 0u);
    QCOMPARE(st->cue(hit)->fadeIn, 1500u);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(hit)->fadeIn, 0u);
    QCOMPARE(qobject_cast<Collection *>(m_doc->function(st->cue(hit)->collection))->hitFadeIn(), 0u);
    QCOMPARE(treeState(m_doc), before);
}

/* fix/042 (a real show): Duplicate (the key) on a cue, then a layer pasted
   into the copy, give the copy its own one-off values -- an edit to the copy's colour leaves the
   original as it was, released or not. */
void ShowTreeView_Test::duplicateGivesTheCopyItsOwnOneOffValues()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    const quint32 red = st->createInlinePalette(QLCPalette::Color, { "#ff0000" }, "Red-ish · 1 Towers");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(red)));
    QVERIFY(st->setTargetRelease(c1, groupTarget(towers->id()), true));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QVERIFY(view.selectNode(c1));
    QVERIFY(view.duplicateSelection());
    const CueList *l = st->cueList(list);
    QCOMPARE(l->cues.count(), 2);
    const Cue &copy = l->cues.at(1);
    const quint32 copyId = copy.id;
    QVERIFY(copyId != c1);
    const quint32 own = copy.layers.first().look(KeyColour)->palettes.first();
    QVERIFY(own != red);
    QVERIFY(st->isInlinePalette(own));
    m_doc->palette(own)->setValue(QString("#0000ff"));
    QCOMPARE(m_doc->palette(red)->value().toString(), QString("#ff0000"));

    // A layer copied from the first cue and pasted into the copy (⌘C, ⌘V):
    // the pasted look's one-off is the copy's own too.
    QVERIFY(view.selectNode(l1, c1));
    QVERIFY(view.copySelection());
    QVERIFY(view.selectNode(copyId));
    QVERIFY(view.pasteClipboard());
    const quint32 pasted = st->cue(copyId)->layers.first().look(KeyColour)->palettes.first();
    QVERIFY(pasted != red);
    QVERIFY(st->isInlinePalette(pasted));
    QCOMPARE(m_doc->palette(pasted)->value().toString(), QString("#ff0000"));
    QCOMPARE(st->cue(c1)->layer(l1)->look(KeyColour)->palettes.first(), red);
}

/* A cue copied in the tree brings its sub-cues and hits (owner 2026-12-29);
   what stays, its time, the hint says. With the cue open and its rows in the
   run picked, they were pasted as cues GO plays (0.7 review). */
void ShowTreeView_Test::copiesInTheTreeSayWhatStaysBehind()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 one = st->addCue(list, -1, "One"), two = st->addCue(list, 0, "Two");
    const quint32 s1 = st->addSubCue(one, "Sub one"), s2 = st->addSubCue(one, "Sub two");
    const quint32 hit = st->addHit(HitScope::Cue, one, "Clap");
    Cue timed = *st->cue(one);
    timed.timecode = 10000;
    QVERIFY(st->setCue(timed));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setRoomAsker([](const ShowTreeCommand::Room &) { return ShowTreeView::RoomMake; });
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr);
    auto cues = [&]() { return int(st->cueList(list)->cues.count()); };
    auto brought = [&](quint32 cue) {
        const CueList *subs = st->cueList(st->subCueList(cue));
        return subs != nullptr && subs->cues.count() == 2 && st->hitsAt(HitScope::Cue, cue).count() == 1;
    };

    QVERIFY(view.selectNode(one));
    QVERIFY(view.duplicateSelection());
    QCOMPARE(cues(), 3);
    QVERIFY2(hint->text().endsWith("not its timecode"), qPrintable(hint->text()));
    QVERIFY(brought(view.currentCueId()) && view.currentCueId() != one);
    QVERIFY(st->undo());

    // The run from cue one, opened, to cue two.
    view.tree()->expandAll();
    QVERIFY(view.selectNode(one));
    for (quint32 id : { s1, s2, hit, two })
    {
        QTreeWidgetItem *row = rowOf(view.tree(), id);
        QVERIFY(row != nullptr);
        row->setSelected(true);
    }
    QCOMPARE(view.tree()->selectedItems().count(), 5);
    QVERIFY(view.copySelection());
    QVERIFY2(hint->text().contains("Copied 2 cue(s)"), qPrintable(hint->text()));
    QVERIFY(view.selectNode(two));
    QVERIFY(view.pasteClipboard());
    QCOMPARE(cues(), 4);
    QVERIFY2(hint->text().endsWith("not their timecode"), qPrintable(hint->text()));
    QVERIFY(brought(st->cueList(list)->cues.at(2).id));
    QVERIFY(brought(one));

    // A list that follows timecode, copied beside itself.
    QVERIFY(st->setListFollowTimecode(list, true));
    QVERIFY(view.selectNode(list));
    QVERIFY(view.duplicateSelection());
    QVERIFY2(hint->text().contains("it doesn't follow timecode, L does"), qPrintable(hint->text()));
}

/* UX-69: a copy is a copy. Detach to Plain Scene (the layer's right-click)
   copies what the layer plays now, the colour tracked in from cue 1 too:
   the plain scene plays its own copy of that one-off, so editing either
   leaves the other alone. Undo takes the plain scene away and leaves cue 1
   as it was. */
void ShowTreeView_Test::aDetachedLayersSceneHasItsOwnLooks()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    const quint32 red = st->createInlinePalette(QLCPalette::Color, { "#ff0000" }, "Red-ish · 1 Towers");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(red)));
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 l2 = st->addLayer(c2, groupTarget(towers->id()));
    QVERIFY(st->setLayerLook(c2, l2, st->lookForPalette(full)));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    QVERIFY(view.selectNode(l2, c2));
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.tree()->currentItem());
        QAction *detach = menu.findChild<QAction *>("stDetachLayer");
        QVERIFY(detach != nullptr);
        detach->trigger();
    }
    const quint32 sid = st->cue(c2)->layer(l2)->target.function;
    Scene *plain = qobject_cast<Scene *>(m_doc->function(sid));
    QVERIFY(plain != nullptr);
    QVERIFY(!st->isGenerated(sid));
    QVERIFY(plain->palettes().contains(full));                   // a named palette stays shared
    QVERIFY(!plain->palettes().contains(red));
    quint32 own = invalidId();
    for (quint32 pid : plain->palettes())
        if (m_doc->palette(pid) != nullptr && m_doc->palette(pid)->type() == QLCPalette::Color)
            own = pid;
    QVERIFY(own != invalidId());
    QCOMPARE(m_doc->palette(own)->value().toString(), QString("#ff0000"));

    // Editing the copy leaves the original alone, and the other way round.
    m_doc->palette(own)->setValue(QString("#0000ff"));
    QCOMPARE(m_doc->palette(red)->value().toString(), QString("#ff0000"));
    m_doc->palette(red)->setValue(QString("#00ff00"));
    QCOMPARE(m_doc->palette(own)->value().toString(), QString("#0000ff"));
    QCOMPARE(st->cue(c1)->layer(l1)->look(KeyColour)->palettes.first(), red);

    QVERIFY(st->undo());
    QVERIFY(m_doc->function(sid) == nullptr);
    QCOMPARE(st->cue(c2)->layer(l2)->target.groups, QList<quint32>({ towers->id() }));
    QCOMPARE(st->cue(c1)->layer(l1)->look(KeyColour)->palettes.first(), red);
}

/* UX-69: two lists play one reusable layer, so one generated scene. Detach
   to Plain Chaser (the list's right-click) on one: its chaser plays its own
   copy of the reusable's one-off, now a palette of the show's; the other
   list keeps the one-off, still a one-off. Editing the chaser's leaves the
   other list's look alone. */
void ShowTreeView_Test::aListDetachedToAChaserLeavesTheOtherListsLooksAlone()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 la = st->addCueList(prod, "A", ListMode::Tracking);
    const quint32 a1 = st->addCue(la, -1, "One");
    const quint32 al = st->addLayer(a1, groupTarget(towers->id()));
    const quint32 red = st->createInlinePalette(QLCPalette::Color, { "#ff0000" }, "Red-ish · 1 Towers");
    QVERIFY(st->setLayerLook(a1, al, st->lookForPalette(red)));
    const quint32 rid = st->makeLayerReusable(a1, al, "Warm towers");
    QVERIFY(rid != invalidId());
    const quint32 lb = st->addCueList(prod, "B", ListMode::Tracking);
    const quint32 b1 = st->addCue(lb, -1, "One");
    QVERIFY(st->insertReusableLayer(b1, rid) != invalidId());
    QVERIFY(st->isInlinePalette(red));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.setConfirm([](const QString &, const QString &, const QString &) { return true; });

    const quint32 chaserId = st->cueList(la)->chaser;
    QVERIFY(view.selectNode(la));
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.tree()->currentItem());
        QAction *detach = menu.findChild<QAction *>("stDetachList");
        QVERIFY(detach != nullptr);
        detach->trigger();
    }
    QVERIFY(st->cueList(la) == nullptr);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(chaserId));
    QVERIFY(chaser != nullptr && !st->isGenerated(chaserId));
    const Collection *cue = qobject_cast<const Collection *>(m_doc->function(chaser->steps().first().fid));
    QVERIFY(cue != nullptr);
    quint32 own = invalidId();
    for (quint32 fid : cue->functions())
        if (const Scene *s = qobject_cast<const Scene *>(m_doc->function(fid)))
        {
            QVERIFY(!st->isGenerated(fid));
            for (quint32 pid : s->palettes())
                own = pid;
        }
    QVERIFY(own != invalidId());
    QVERIFY(own != red);
    QVERIFY(!st->isInlinePalette(own));                          // the show's palette now
    QVERIFY(st->isInlinePalette(red));                           // still list B's one-off
    QCOMPARE(m_doc->palette(own)->value().toString(), QString("#ff0000"));

    // Editing the copy leaves the original alone.
    m_doc->palette(own)->setValue(QString("#0000ff"));
    QCOMPARE(m_doc->palette(red)->value().toString(), QString("#ff0000"));
    QCOMPARE(st->cueList(lb)->cues.first().layers.first().look(KeyColour)->palettes.first(), red);

    // One undo step: the list is back, and its one-off with it.
    QVERIFY(st->undo());
    QVERIFY(st->cueList(la) != nullptr);
    QVERIFY(st->isGenerated(chaserId));
    QVERIFY(st->isInlinePalette(red));
}

/* UX-69, and a clone you can see: Function Manager ▸ Clone on a cue list's
   chaser makes a plain chaser of the show's own -- its cues' collections
   and scenes plain copies, each scene playing its own copy of the cue's
   one-off. A clone of a hidden generated scene is listed (not hidden, not
   generated). Editing the copy leaves the original alone. */
void ShowTreeView_Test::cloningACueListsChaserMakesAPlainChaserOfItsOwn()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));
    const quint32 red = st->createInlinePalette(QLCPalette::Color, { "#ff0000" }, "Red-ish · 1 Towers");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(red)));
    const quint32 chaserId = st->cueList(list)->chaser;
    const quint32 collId = st->cue(c1)->collection;
    quint32 sceneId = invalidId();
    for (quint32 fid : qobject_cast<Collection *>(m_doc->function(collId))->functions())
        sceneId = fid;
    QVERIFY(st->isGenerated(sceneId));
    QVERIFY(!m_doc->function(sceneId)->isVisible());

    FunctionManager fm(nullptr, m_doc);
    FunctionsTreeWidget *ftree = fm.findChild<FunctionsTreeWidget *>();
    QVERIFY(ftree != nullptr);
    const bool wasShown = fm.showTreeFunctionsShown();
    auto restore = qScopeGuard([&fm, wasShown]() { fm.setShowTreeFunctionsShown(wasShown); });
    QAction *showOwn = fm.findChild<QAction *>("fmShowTreeFunctions");
    QAction *duplicate = nullptr;                               // Clone: "Duplicate" on its menu
    for (QAction *a : fm.findChildren<QAction *>())
        if (a->text() == FunctionManager::tr("D&uplicate"))
            duplicate = a;
    QVERIFY(showOwn != nullptr && duplicate != nullptr);
    showOwn->setChecked(true);                                  // the Show Tree's own, listed
    auto cloneRow = [&](quint32 fid) {
        QList<quint32> before;
        for (Function *f : m_doc->functions())
            before << f->id();
        ftree->clearSelection();
        QTreeWidgetItem *row = ftree->functionItem(m_doc->function(fid));
        if (row == nullptr)
            return QList<quint32>();
        row->setSelected(true);
        ftree->setCurrentItem(row);
        if (!duplicate->isEnabled())
            return QList<quint32>();
        duplicate->trigger();
        QList<quint32> made;
        for (Function *f : m_doc->functions())
            if (!before.contains(f->id()))
                made << f->id();
        std::sort(made.begin(), made.end());
        return made;
    };

    // The chaser: a plain chaser, a plain collection, a plain scene.
    const QList<quint32> made = cloneRow(chaserId);
    QCOMPARE(int(made.count()), 3);
    Chaser *copy = nullptr;
    for (quint32 fid : made)
    {
        QVERIFY(!st->isGenerated(fid));
        QVERIFY(m_doc->function(fid)->isVisible());
        if (Chaser *c = qobject_cast<Chaser *>(m_doc->function(fid)))
            copy = c;
    }
    QVERIFY(copy != nullptr);
    const quint32 stepId = copy->steps().first().fid;
    QVERIFY(stepId != collId && made.contains(stepId));
    const quint32 sceneCopy = qobject_cast<Collection *>(m_doc->function(stepId))->functions().first();
    QVERIFY(sceneCopy != sceneId && made.contains(sceneCopy));
    const quint32 own = qobject_cast<Scene *>(m_doc->function(sceneCopy))->palettes().first();
    QVERIFY(own != red);
    QCOMPARE(m_doc->palette(own)->value().toString(), QString("#ff0000"));

    // Editing the copy leaves the original alone; the tree's rebake leaves
    // the copy alone.
    m_doc->palette(own)->setValue(QString("#0000ff"));
    QCOMPARE(m_doc->palette(red)->value().toString(), QString("#ff0000"));
    const quint32 green = st->createInlinePalette(QLCPalette::Color, { "#00ff00" }, "Green-ish · 1 Towers");
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(green)));
    QCOMPARE(copy->steps().first().fid, stepId);
    QCOMPARE(qobject_cast<Collection *>(m_doc->function(stepId))->functions().first(), sceneCopy);
    QCOMPARE(qobject_cast<Scene *>(m_doc->function(sceneCopy))->palettes(), QList<quint32>({ own }));
    QCOMPARE(m_doc->palette(own)->value().toString(), QString("#0000ff"));
    for (quint32 fid : qobject_cast<Collection *>(m_doc->function(st->cue(c1)->collection))->functions())
        sceneId = fid;                                          // the cue's scene now

    // The hidden scene: its clone is listed, the show's own.
    const QList<quint32> one = cloneRow(sceneId);
    QCOMPARE(int(one.count()), 1);
    QVERIFY(m_doc->function(one.first())->isVisible());
    QVERIFY(!st->isGenerated(one.first()));
    QVERIFY(ftree->functionItem(m_doc->function(one.first())) != nullptr);
    QVERIFY(!qobject_cast<Scene *>(m_doc->function(one.first()))->palettes().contains(green));
}

/* Q215: a cue list, a production and a reusable cue have Copy / Paste /
   Duplicate in their menus and on the keys, one undo step each. */
void ShowTreeView_Test::listsProductionsAndReusableCuesDuplicateCopyAndPaste()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 prod2 = st->addProduction("Q");
    const quint32 list = st->addCueList(prod, "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    st->addCue(list, 0, "Two");
    const quint32 rc = st->makeCueReusable(c1, "State");
    QVERIFY(rc != invalidId());

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto names = [](QMenu *m) {
        QStringList out;
        for (QAction *a : m->findChildren<QAction *>())
            out << a->objectName();
        return out;
    };

    // The menus have the three, before Delete.
    QVERIFY(view.selectNode(list));
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.tree()->currentItem());
        const QStringList all = names(&menu);
        QVERIFY(all.contains("stCopyList") && all.contains("stPasteList") && all.contains("stDuplicateList"));
        QVERIFY(all.indexOf("stDuplicateList") < all.indexOf("stDeleteList"));
        QVERIFY(!menu.findChild<QAction *>("stPasteList")->isEnabled());      // nothing copied yet
    }
    // Duplicate (the key's verb): "L (copy)" beside it; one undo step.
    QVERIFY(view.duplicateSelection());
    QCOMPARE(st->production(prod)->lists.count(), 2);
    QCOMPARE(st->production(prod)->lists.last().name, QString("L (copy)"));
    QCOMPARE(view.tree()->currentItem()->data(0, ShowTreeView::IdRole).toUInt(), st->production(prod)->lists.last().id);
    QVERIFY(st->undo());
    QCOMPARE(st->production(prod)->lists.count(), 1);

    // Copy the list, select the other production, Paste: into it, as named.
    QVERIFY(view.selectNode(list));
    QVERIFY(view.copySelection());
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.tree()->currentItem());
        QVERIFY(menu.findChild<QAction *>("stPasteList")->isEnabled());
    }
    QVERIFY(view.selectNode(prod2));
    QVERIFY(view.pasteClipboard());
    QCOMPARE(st->production(prod2)->lists.count(), 1);
    QCOMPARE(st->production(prod2)->lists.first().name, QString("L"));
    QCOMPARE(st->production(prod2)->lists.first().cues.count(), 2);
    QVERIFY(st->undo());
    QCOMPARE(st->production(prod2)->lists.count(), 0);

    // A production: Copy, Paste at the top level; Duplicate leaves the clipboard.
    QVERIFY(view.selectNode(prod));
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.tree()->currentItem());
        const QStringList all = names(&menu);
        QVERIFY(all.contains("stCopyProduction") && all.contains("stPasteProduction")
                && all.contains("stDuplicateProduction"));
    }
    QVERIFY(view.copySelection());
    QVERIFY(view.pasteClipboard());
    QCOMPARE(st->productions().count(), 3);
    QCOMPARE(st->productions().last().name, QString("P (copy)"));
    QCOMPARE(st->productions().last().lists.first().cues.count(), 2);
    QVERIFY(st->undo());
    QCOMPARE(st->productions().count(), 2);
    QVERIFY(view.selectNode(prod));
    QVERIFY(view.duplicateSelection());
    QCOMPARE(st->productions().count(), 3);

    // A reusable cue in the Library: Duplicate / Copy + Paste make a copy.
    QMetaObject::invokeMethod(&view, "reloadLibrary");
    QTreeWidgetItem *row = rowOf(view.library(), ShowTreeView::LibReusable, rc);
    QVERIFY(row != nullptr);
    view.library()->setCurrentItem(row);
    {
        QMenu menu;
        view.fillLibraryMenu(&menu, row);
        const QStringList all = names(&menu);
        QVERIFY(all.contains("stCopyReusable") && all.contains("stPasteReusable")
                && all.contains("stDuplicateReusable"));
    }
    QVERIFY(view.duplicateLibraryReusable());
    QCOMPARE(st->reusableCues().count(), 2);
    row = rowOf(view.library(), ShowTreeView::LibReusable, rc);          // the Library was rebuilt
    QVERIFY(row != nullptr);
    view.library()->setCurrentItem(row);
    QVERIFY(view.copyLibraryReusable());
    QVERIFY(view.pasteReusableCue());
    QCOMPARE(st->reusableCues().count(), 3);
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QCOMPARE(st->reusableCues().count(), 1);
}

/* ⌘D on the Library's palettes, as Build's palette list has it: one
   selected, a copy that opens to edit; two, both copied in one undo step
   on the shared history. */
void ShowTreeView_Test::libraryPalettesDuplicateOnCmdD()
{
    const quint32 half = m_doc->paletteOps()->create(QLCPalette::Dimmer, QString(), "Half");
    const quint32 full = m_doc->paletteOps()->create(QLCPalette::Dimmer, QString(), "Full");
    QVERIFY(m_doc->palette(half) != nullptr && m_doc->palette(full) != nullptr);
    ShowTreeController *st = m_doc->showTree();
    const int before = m_doc->palettes().count();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QMetaObject::invokeMethod(&view, "reloadLibrary");
    QTreeWidget *lib = view.library();
    view.selectLibraryPalette(half);
    QTreeWidgetItem *row = lib->currentItem();
    QVERIFY(row != nullptr);
    QCOMPARE(row->data(0, ShowTreeView::IdRole).toUInt(), half);
    lib->setFocus();
    QTest::keySequence(lib, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(m_doc->palettes().count(), before + 1);
    QLCPalette *copy = nullptr;
    for (QLCPalette *p : m_doc->palettes())
        if (p->id() != half && p->id() != full && p->type() == QLCPalette::Dimmer)
            copy = p;
    QVERIFY(copy != nullptr);
    QVERIFY2(copy->name().startsWith("Half"), qPrintable(copy->name()));
    // The copy is what the Library selects now.
    QVERIFY(lib->currentItem() != nullptr);
    QCOMPARE(lib->currentItem()->data(0, ShowTreeView::IdRole).toUInt(), copy->id());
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
    shots(&view, "library-palette-duplicated");
    QVERIFY(st->canUndoShared());
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palettes().count(), before);

    // Two selected: both copied, one ⌘Z takes both.
    QMetaObject::invokeMethod(&view, "reloadLibrary");
    view.selectLibraryPalette(half);
    view.selectLibraryPalette(full);
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
    {
        QTreeWidgetItem *top = *it;
        while (top->parent() != nullptr)
            top = top->parent();
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibPalette
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == half && top->data(0, ShowTreeView::IdRole).toUInt() == 2)
            (*it)->setSelected(true);
    }
    lib->setFocus();
    QTest::keySequence(lib, QKeySequence(Qt::CTRL | Qt::Key_D));
    QCOMPARE(m_doc->palettes().count(), before + 2);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palettes().count(), before);
}

void ShowTreeView_Test::releaseSaysWhenItAlsoChangesOtherUses()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target tt;
    tt.groups << towers->id();
    Target tu;
    tu.groups << usts->id();
    const quint32 l1 = st->addLayer(c1, tt);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));
    const quint32 l2 = st->addLayer(c1, tu);
    QVERIFY(st->setLayerLook(c1, l2, st->lookForPalette(full)));
    const quint32 rc = st->makeCueReusable(c1, "State");
    QVERIFY(rc != invalidId());
    QVERIFY(st->insertReusableCue(list, 0, rc) != invalidId());
    st->clearUndo();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    QTreeWidgetItem *r1 = rowOf(tree, ShowTreeView::LayerNode, l1, c1);
    QTreeWidgetItem *r2 = rowOf(tree, ShowTreeView::LayerNode, l2, c1);
    QVERIFY(r1 && r2);
    // One layer.
    tree->clearSelection();
    r1->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, r1);
        QAction *rel = menu.findChild<QAction *>("stLayerReleaseMenu");
        QVERIFY(rel != nullptr);
        QVERIFY2(rel->text().contains("other use"), qPrintable(rel->text()));
    }
    // Several.
    r2->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, r1);
        QAction *rel = menu.findChild<QAction *>("stLayerReleaseMenu");
        QVERIFY(rel != nullptr);
        QVERIFY2(rel->text().contains("other use"), qPrintable(rel->text()));
    }
    view.hide();
}

/* Several layers selected -- grey rows across cues, or a mix with a layer
   set in its own cue -- take Release and Untrack as one undo step; a mix
   turns Untrack off and says why, and Release says how many already are. */
void ShowTreeView_Test::severalLayersReleaseAndUntrackTogether()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Verse");
    const quint32 c2 = st->addCue(list, 0, "Chorus");
    const quint32 c3 = st->addCue(list, 1, "Bridge");
    const quint32 c4 = st->addCue(list, 2, "Out");
    Target tt;
    tt.groups << towers->id();
    Target tu;
    tu.groups << usts->id();
    const quint32 l1 = st->addLayer(c1, tt);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));
    const quint32 lu = st->addLayer(c1, tu);
    QVERIFY(st->setLayerLook(c1, lu, st->lookForPalette(full)));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    auto greyRow = [&](quint32 cue, const Target &t) -> QTreeWidgetItem * {
        tree->expandAll();
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
                && (*it)->data(0, ShowTreeView::CueRole).toUInt() == cue
                && (*it)->data(0, ShowTreeView::TargetRole).toString() == t.signature())
                return *it;
        return nullptr;
    };

    // Three grey rows, two cues: Untrack takes them all, one undo step.
    tree->clearSelection();
    QTreeWidgetItem *a = greyRow(c3, tt), *b = greyRow(c3, tu), *d = greyRow(c4, tt);
    QVERIFY(a && b && d);
    a->setSelected(true);
    b->setSelected(true);
    d->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, b);
        QAction *un = menu.findChild<QAction *>("stUntrackLayer");
        QVERIFY(un != nullptr && un->isEnabled());
        QCOMPARE(un->text(), QString("Untrack From This Cue (3 Layers)"));
        un->trigger();
    }
    QVERIFY(greyRow(c3, tt) == nullptr && greyRow(c3, tu) == nullptr && greyRow(c4, tt) == nullptr);
    QVERIFY(st->undo());
    QVERIFY(!st->canUndo());
    QVERIFY(greyRow(c3, tt) != nullptr && greyRow(c3, tu) != nullptr && greyRow(c4, tt) != nullptr);

    // A mix: a grey row and a layer set in its own cue. Release acts on
    // both; Untrack is off, and says why.
    const quint32 own = st->addLayer(c4, tu);
    QVERIFY(st->setLayerLook(c4, own, st->lookForPalette(full)));
    st->clearUndo();
    tree->clearSelection();
    QTreeWidgetItem *grey = greyRow(c3, tt);
    QTreeWidgetItem *ownRow = rowOf(tree, ShowTreeView::LayerNode, own, c4);
    QVERIFY(grey && ownRow);
    grey->setSelected(true);
    ownRow->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, grey);
        QAction *un = menu.findChild<QAction *>("stUntrackLayer");
        QVERIFY(un != nullptr);
        QVERIFY(!un->isEnabled());
        QVERIFY2(un->toolTip().contains("set in their own cue"), qPrintable(un->toolTip()));
        QAction *rel = menu.findChild<QAction *>("stLayerReleaseMenu");
        QVERIFY(rel != nullptr);
        QVERIFY2(rel->text().contains("(2 Layers)"), qPrintable(rel->text()));
        QVERIFY(!rel->isChecked());
        const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
        if (!shotDir.isEmpty())
        {
            menu.ensurePolished();
            menu.adjustSize();
            menu.grab().save(shotDir + "/several-layers-mixed-menu.png");
        }
        rel->trigger();
    }
    QVERIFY(st->cue(c4)->layer(own)->release);
    QVERIFY(greyRow(c3, tt) == nullptr);                    // 3 holds it itself now, released
    QVERIFY(st->undo());
    QVERIFY(!st->canUndo());
    QVERIFY(!st->cue(c4)->layer(own)->release);
    Q_UNUSED(c2);
    view.hide();
}

/* Q222: a grey row's menu ends the layer two ways -- Release After This Cue
   (it plays here, then lets go) and Untrack From This Cue (the cue it comes
   from gets the Release) -- with Go to its cue; T says how long it has
   tracked. A layer's own row has Release only. */
void ShowTreeView_Test::releaseAndUntrackOnTheGreyRow()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Verse");
    const quint32 c2 = st->addCue(list, 0, "Chorus");
    const quint32 c3 = st->addCue(list, 1, "Bridge");
    const quint32 c4 = st->addCue(list, 2, "Out");
    Target tt;
    tt.groups << towers->id();
    Target tu;
    tu.groups << usts->id();
    const quint32 l1 = st->addLayer(c1, tt);
    QVERIFY(st->setLayerLook(c1, l1, st->lookForPalette(full)));
    const quint32 lu = st->addLayer(c1, tu);
    QVERIFY(st->setLayerLook(c1, lu, st->lookForPalette(full)));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    auto greyRow = [&](quint32 cue, const Target &t) -> QTreeWidgetItem * {
        tree->expandAll();
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
                && (*it)->data(0, ShowTreeView::CueRole).toUInt() == cue
                && (*it)->data(0, ShowTreeView::TargetRole).toString() == t.signature())
                return *it;
        return nullptr;
    };

    // T: "⤳ 2" in the third cue, the span on hover.
    QTreeWidgetItem *grey = greyRow(c3, tt);
    QVERIFY(grey != nullptr);
    QCOMPARE(grey->text(ShowTreeView::TracksCol), QString("⤳ 2"));
    QCOMPARE(grey->toolTip(ShowTreeView::TracksCol), QString("Set in 1 Verse · tracking 2 cues"));
    QCOMPARE(greyRow(c4, tt)->text(ShowTreeView::TracksCol), QString("⤳ 3"));

    // The menu: Release, Untrack and Go to on top, in that order.
    {
        QMenu menu;
        view.fillTreeMenu(&menu, grey);
        QAction *rel = menu.findChild<QAction *>("stLayerReleaseMenu");
        QAction *un = menu.findChild<QAction *>("stUntrackLayer");
        QAction *go = menu.findChild<QAction *>("stGoToOrigin");
        QVERIFY(rel != nullptr && un != nullptr && go != nullptr);
        QCOMPARE(rel->text(), QString("Release After This Cue"));
        QCOMPARE(un->text(), QString("Untrack From This Cue"));
        QCOMPARE(go->text(), QString("Go to 1 Verse"));     // the number and the name, as the T tooltip
        QVERIFY(un->isEnabled());
        QVERIFY2(un->toolTip().contains("2 Chorus gets the Release"), qPrintable(un->toolTip()));
        const QByteArray shotDir = qgetenv("QLC_SHOT_DIR");
        if (!shotDir.isEmpty())
        {
            menu.ensurePolished();
            menu.adjustSize();
            menu.grab().save(QString::fromLocal8Bit(shotDir) + "/greyrow-menu-after.png");
            const QString was = go->text();
            go->setText(QStringLiteral("Go to 1"));       // the wording before
            menu.adjustSize();
            menu.grab().save(QString::fromLocal8Bit(shotDir) + "/greyrow-menu-before.png");
            go->setText(was);
        }
        const QList<QAction *> acts = menu.actions();
        QVERIFY(acts.indexOf(rel) < acts.indexOf(un) && acts.indexOf(un) < acts.indexOf(go));
        QVERIFY(acts.indexOf(go) < acts.indexOf(menu.findChild<QAction *>("stBringIntoCue")));
        // Go to: the cue that set it, selected.
        go->trigger();
        QCOMPARE(view.currentKind(), ShowTreeView::CueNode);
        QCOMPARE(view.currentId(), c1);
    }
    // Untrack: 2 gets the Release; 3 and 4 start without Towers. One step.
    QCOMPARE(contextAction(view, greyRow(c3, tt), "stUntrackLayer"), QString("Untrack From This Cue"));
    QVERIFY(st->cue(c2)->layers.count() == 1 && st->cue(c2)->layers.first().release);
    QVERIFY(greyRow(c3, tt) == nullptr && greyRow(c4, tt) == nullptr);
    QVERIFY(greyRow(c2, tt) == nullptr);               // 2's own now, with the R dot
    {
        QTreeWidgetItem *own = rowOf(tree, ShowTreeView::LayerNode, st->cue(c2)->layers.first().id, c2);
        QVERIFY(own != nullptr);
        QCOMPARE(own->toolTip(ShowTreeView::ReleasesCol),
                 QString("Release: it ends after 2 (released before 3)"));
        // The layer's own row: Release only, no Untrack, no Go to.
        QMenu menu;
        view.fillTreeMenu(&menu, own);
        QVERIFY(menu.findChild<QAction *>("stLayerReleaseMenu") != nullptr);
        QVERIFY(menu.findChild<QAction *>("stUntrackLayer") == nullptr);
        QVERIFY(menu.findChild<QAction *>("stGoToOrigin") == nullptr);
    }
    QVERIFY(st->undo());
    QVERIFY(!st->canUndo());
    // Release ahead: the span says where it ends.
    QVERIFY(st->setTargetRelease(c4, tt, true));
    QCOMPARE(greyRow(c3, tt)->toolTip(ShowTreeView::TracksCol),
             QString("Set in 1 Verse · tracking 2 cues · ends after 4"));
    QVERIFY(st->undo());

    // Two grey rows selected (Towers and USTs in 3): both, one step.
    tree->clearSelection();
    greyRow(c3, tt)->setSelected(true);
    greyRow(c3, tu)->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, greyRow(c3, tu));
        QAction *un = menu.findChild<QAction *>("stUntrackLayer");
        QVERIFY(un != nullptr);
        QCOMPARE(un->text(), QString("Untrack From This Cue (2 Layers)"));
        un->trigger();
    }
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    QVERIFY(greyRow(c3, tt) == nullptr && greyRow(c3, tu) == nullptr);
    QVERIFY(st->undo());
    QVERIFY(!st->canUndo());

    // In the first cue after the one that set it, Untrack has nowhere to
    // go but the setting cue: 1 gets the Release, 2 starts without it.
    QCOMPARE(contextAction(view, greyRow(c2, tt), "stUntrackLayer"), QString("Untrack From This Cue"));
    QVERIFY(st->cue(c1)->layer(l1)->release);
    QVERIFY(st->undo());
    view.hide();
}

/****************************************************************************
 * 0.4.1 fxrows: an effect's rows on the layer page
 ****************************************************************************/

namespace
{
Fixture *rgbPar(Doc *doc, const QString &name)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("RGB Par");
    def->setType(QLCFixtureDef::ColorChanger);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const QLCChannel::PrimaryColour cols[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue };
    QLCFixtureHead head;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(k == 0 ? "Red" : k == 1 ? "Green" : "Blue");
        ch->setGroup(QLCChannel::Intensity);
        ch->setColour(cols[k]);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    mode->insertHead(-1, head);
    def->addMode(mode);
    Fixture *fxi = new Fixture(doc);
    fxi->setName(name);
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(quint32(200 + doc->fixtures().size() * 3));
    return doc->addFixture(fxi) ? fxi : nullptr;
}

QLCPalette *scriptEffect(Doc *doc, const QString &name, const QString &script)
{
    QLCPalette *fx = new QLCPalette(QLCPalette::Effect, doc);
    fx->setName(name);
    fx->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/" + script);
    doc->addPalette(fx);
    return fx;
}
}

void ShowTreeView_Test::anEffectShowsWhatItRunsOnAndWhereEachValueComesFrom()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    group("Pars", 0, 2);
    Fixture *s1 = placedSpot(m_doc, "S1", -2), *s2 = placedSpot(m_doc, "S2", 2);
    FixtureGroup *towers = new FixtureGroup(m_doc);
    towers->setName("Towers");
    m_doc->addFixtureGroup(towers);
    for (quint32 id : { m_fixtures[0], m_fixtures[1], s1->id(), s2->id() })
        towers->assignFixture(id);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);

    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    QCOMPARE(key, effectKey("Position"));
    QVERIFY(view.selectNode(l1, c1));
    const QStringList rows = view.attributeRows();
    // Its own rows, right under its own (as Spread / Grouping under Position).
    const int at = rows.indexOf(rowFor(rows, keyLabel(key)));
    QVERIFY2(at >= 0, qPrintable(rows.join("\n")));
    QCOMPARE(rows.value(at + 1), QString("Runs on | S1 + S2 · 2 fixtures (Pars hold still and keep the colour and level) | "));
    QCOMPARE(rows.value(at + 2), QString("Moves | Position (pan and tilt) | "));
    // The palette's value, and the script's default where it sets none.
    QCOMPARE(rowFor(rows, "Pan cycles per second"), QString("Pan cycles per second | 1 | from Effect “Phaser”"));
    QCOMPARE(rowFor(rows, "Tilt cycles per second"),
             QString("Tilt cycles per second | 0.5 | the script's default"));
    QCOMPARE(rowFor(rows, "Runs"), QString("Runs | Loop | the script's default"));
    // Grey and italic, with the tooltip saying where and what an edit does.
    QLabel *tilt = view.findChild<QLabel *>(QString("stRow:%1/tiltRate").arg(key));
    QVERIFY(tilt != nullptr);
    QVERIFY(tilt->font().italic());
    QVERIFY(tilt->toolTip().contains("becomes this cue's own"));
    QVERIFY(view.findChild<QToolButton *>(QString("stMore:%1/tiltRate").arg(key)) != nullptr);

    // Carried into cue 2: the same values, and from where.
    QVERIFY(view.selectTracked(c2, t.signature()));
    QCOMPARE(rowFor(view.attributeRows(), "Pan cycles per second"),
             QString("Pan cycles per second | 1 | from Effect “Phaser” · tracked from 1 One"));
    QCOMPARE(rowFor(view.attributeRows(), "Runs on"),
             QString("Runs on | S1 + S2 · 2 fixtures (Pars hold still and keep the colour and level) | "));
}

void ShowTreeView_Test::anEffectSettingSetHereBecomesThisCuesOwn()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);

    // In cue 2 (carried in), the palette's value: set here, it is cue 2's
    // own -- a one-off copy; the palette and cue 1 keep theirs.
    const int stepsBefore = st->undoSteps().count();
    QVERIFY(view.setEffectParam(c2, invalidId(), key, "panRate", 2.0, t));
    QCOMPARE(st->undoSteps().count(), stepsBefore + 1);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    const Layer *own = &st->cue(c2)->layers.first();
    const quint32 copy = own->look(key)->palettes.value(0);
    QVERIFY(copy != fxId);
    QVERIFY(st->isInlinePalette(copy));
    QCOMPARE(m_doc->palette(copy)->effectParamValues().value("panRate"), 2.0);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QVERIFY(view.selectNode(own->id, c2));
    QCOMPARE(rowFor(view.attributeRows(), "Pan cycles per second"), QString("Pan cycles per second | 2 | "));
    QLabel *pan = view.findChild<QLabel *>(QString("stRow:%1/panRate").arg(key));
    QVERIFY(pan != nullptr && !pan->font().italic());
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Pan cycles per second"),
             QString("Pan cycles per second | 1 | from Effect “Phaser”"));

    // Its own one-off now: set again, in place, one step on the shared history.
    const quint32 ownId = st->cue(c2)->layers.first().id;
    QVERIFY(view.setEffectParam(c2, ownId, key, "panRate", 3.0));
    QCOMPARE(st->cue(c2)->layers.first().look(key)->palettes.value(0), copy);
    QCOMPARE(m_doc->palette(copy)->effectParamValues().value("panRate"), 3.0);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(copy)->effectParamValues().value("panRate"), 2.0);
    // ...and the copy itself: one more undo, and cue 2 carries cue 1's again.
    QVERIFY(st->undoShared());
    QVERIFY(st->cue(c2)->layers.isEmpty());
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QVERIFY(st->redoShared());
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(m_doc->palette(st->cue(c2)->layers.first().look(key)->palettes.value(0))
                 ->effectParamValues().value("panRate"), 2.0);

    // Back to its default: the script's again. A shared palette's own
    // layer (cue 1) forks too; Release is untouched.
    QVERIFY(view.clearEffectParam(c1, l1, key, "panRate"));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Pan cycles per second"),
             QString("Pan cycles per second | 0.5 | the script's default"));
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QVERIFY(!st->cue(c1)->layer(l1)->release);
    // Nothing to change: no step.
    const int steps = st->undoSteps().count();
    QVERIFY(!view.clearEffectParam(c1, l1, key, "panRate"));
    QCOMPARE(st->undoSteps().count(), steps);
    QVERIFY(!view.setEffectParam(c1, l1, key, "noSuchParam", 1.0));
}

void ShowTreeView_Test::anEffectSettingFromABoardIsThisCuesOwn()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);

    // The settings as the page lists them; Pan cycles per second among them, its value.
    const QList<BoardTransport::EffectSetting> all = EffectRowsBoard::settings(m_doc, c1, l1);
    QVERIFY(!all.isEmpty());
    int pan = -1;
    for (int i = 0; i < all.size(); ++i)
        if (all.at(i).param == QLatin1String("panRate"))
            pan = i;
    QVERIFY(pan >= 0);
    QCOMPARE(all.at(pan).key, key);
    QCOMPARE(all.at(pan).label, QString("Pan cycles per second"));
    QCOMPARE(all.at(pan).value, 1.0);
    QVERIFY(!all.at(pan).tracked);
    QVERIFY(EffectRowsBoard::settings(m_doc, c1, invalidId()).isEmpty());

    // A fader's gesture: the shared effect forked for cue 1 (a tree step),
    // then the moves merge into one step on the shared history.
    QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "panRate", 2.0));
    const quint32 copy = st->cue(c1)->layer(l1)->look(key)->palettes.value(0);
    QVERIFY(copy != fxId);
    QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "panRate", 2.5));
    QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "panRate", 3.0));
    QCOMPARE(m_doc->palette(copy)->effectParamValues().value("panRate"), 3.0);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(copy)->effectParamValues().value("panRate"), 2.0);
    QCOMPARE(EffectRowsBoard::settings(m_doc, c1, l1).value(pan).value, 2.0);
}

/* A board's fader on an effect's setting (his bench, 2026-12-23: "the edit
   section for an effect blinks as if repaint"): the rows on the layer page
   follow it where they are -- the page is not rebuilt at every step. */
void ShowTreeView_Test::aBoardsFaderMovesTheEffectRowsInPlace()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 900);
    view.show();
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);
    QVERIFY(view.selectNode(l1, c1));

    // The first move makes this cue's own copy: another effect, a new page.
    QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "panRate", 1.5));
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QPointer<EffectParamSlider> pan = view.findChild<EffectParamSlider *>(QString("stLive:%1/panRate").arg(key));
    QPointer<EffectParamSlider> tilt = view.findChild<EffectParamSlider *>(QString("stLive:%1/tiltRate").arg(key));
    QPointer<QLabel> text = view.findChild<QLabel *>(QString("stRow:%1/panRate").arg(key));
    QPointer<QToolButton> more = view.findChild<QToolButton *>(QString("stMore:%1/panRate").arg(key));
    QVERIFY(!pan.isNull() && !tilt.isNull() && !text.isNull() && !more.isNull());
    const quint32 copy = st->cue(c1)->layer(l1)->look(key)->palettes.value(0);
    const double tiltWas = tilt->valueAt(tilt->value());
    const int undos = m_doc->paletteOps()->undoSteps().count();

    // The rest of the gesture: the same widgets, at the new value, kept once.
    for (int i = 1; i <= 20; ++i)
    {
        QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "panRate", 1.5 + i * 0.05));
        QCoreApplication::processEvents();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY2(!pan.isNull() && !text.isNull() && !more.isNull(),
                 qPrintable(QString("the page was rebuilt at step %1").arg(i)));
    }
    QVERIFY(qAbs(pan->valueAt(pan->value()) - 2.5) < 0.01);
    QVERIFY(!pan->previewing());
    QCOMPARE(tilt->valueAt(tilt->value()), tiltWas);
    QVERIFY2(text->text().startsWith("2.5"), qPrintable(text->text()));
    QCOMPARE(more->property("now").toDouble(), 2.5);
    QCOMPARE(rowFor(view.attributeRows(), "Pan cycles per second"), QString("Pan cycles per second | 2.5 | "));
    QCOMPARE(m_doc->palette(copy)->effectParamValues().value("panRate"), 2.5);
    QCOMPARE(m_doc->paletteOps()->undoSteps().count(), undos + 1);

    // One not set before: its row says it is this cue's own now, in place.
    QPointer<QLabel> tiltText = view.findChild<QLabel *>(QString("stRow:%1/tiltRate").arg(key));
    QVERIFY(!tiltText.isNull() && tiltText->font().italic());
    QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "tiltRate", 1.25));
    QVERIFY(!tiltText.isNull() && !tiltText->font().italic());
    QVERIFY(tiltText->text().startsWith("1.25"));
    QVERIFY(qAbs(tilt->valueAt(tilt->value()) - 1.25) < 0.01);

    // Undo is no gesture: the page as it now is.
    QVERIFY(st->undoShared());
    QCoreApplication::processEvents();
    QVERIFY(rowFor(view.attributeRows(), "Tilt cycles per second").endsWith("the script's default"));
}

void ShowTreeView_Test::aBoardsFaderReplaysItsEffectOnceItStops()
{
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    runner->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Wave", "dimmer-phaser.js");
    fx->setEffectParamValue("rate", 2.0);
    fx->setEffectParamValue(EffectRuns::runsKey(), 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    // On its own thread, as in the app: an effect's stop claims the universes.
    m_doc->masterTimer()->start();
    auto off = qScopeGuard([this]() { m_doc->masterTimer()->stop(); });
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    st->pickCue(c1);
    QCOMPARE(int(st->previewState()), int(ShowTreeController::PreviewState::Playing));

    // How often it starts over in @a ms: 0 it runs, 1 it is over.
    int was = -1;
    auto starts = [&](int ms) {
        int n = 0;
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < ms)
        {
            QTest::qWait(10);
            const int now = runner->oneShotState(st->cue(c1)->collection);
            n += now == 0 && was != 0 ? 1 : 0;
            was = now;
        }
        return n;
    };
    auto playOut = [&]() {
        for (int i = 0; i < 80 && was != 1; ++i)
            starts(50);
        return was == 1;
    };
    starts(50);
    QVERIFY(playOut());
    // The first move makes this cue its own copy, which plays as it comes in.
    QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "rate", 2.1));
    starts(ShowTreeController::kAutoReplayMs + 200);
    QVERIFY(playOut());

    // A long push: nothing while it moves, once when it stops.
    for (int i = 0; i < 12; ++i)
    {
        QVERIFY(EffectRowsBoard::set(m_doc, c1, l1, key, "rate", 2.2 + i * 0.1));
        QCOMPARE(starts(80), 0);
    }
    QCOMPARE(starts(ShowTreeController::kAutoReplayMs + 200), 1);
    QVERIFY(playOut());
    QCOMPARE(starts(ShowTreeController::kAutoReplayMs + 200), 0);
}

/* Spare-keys plan step 4: the X-Touch's jog on the Effect level swaps the
   layer's effect for another of its kind (a pan / tilt effect: the pan /
   tilt effects and their presets), as a copy for this cue that keeps what
   the look keeps time with; one step, undone whole. */
void ShowTreeView_Test::theBoardsJogSwapsALayersEffectForAnotherOfItsKind()
{
    EffectScriptCache *scache = m_doc->effectScriptRunner()->cache();
    scache->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    fx->setEffectParamValue("__ownRate", 2.0);
    const quint32 fxId = fx->id();
    const QString phaserPath = fx->scriptPath();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, -1, "Two");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);
    QCOMPARE(key, effectKey("Position"));

    // Its kind's effects, by name; the Phaser the one it plays.
    int current = -1;
    const QStringList names = EffectRowsBoard::choices(m_doc, c1, l1, &current);
    QVERIFY2(names.size() > 2, qPrintable(names.join(", ")));
    QVERIFY(current >= 0);
    QCOMPARE(scache->scriptPath(names.at(current)), phaserPath);
    for (const QString &n : names)
    {
        const QString path = scache->scriptPath(n);
        if (path.isEmpty())
            continue;   // a preset: its script is listed above it
        QCOMPARE(EffectScriptCache::categoryForTypes(scache->scriptMeta(n).fixtureTypes), QString("Position"));
        // Never a test pattern (bench walk 12-22: the jog kept Grid Probe in a cue).
        QVERIFY2(EffectScriptCache::browserTab(scache->scriptMeta(n)) != QString("Tests"), qPrintable(n));
    }
    QVERIFY(EffectRowsBoard::choices(m_doc, c1, invalidId()).isEmpty());
    /* A dimmer effect's list never has the test patterns, though they are
       dimmer effects too (bench walk 12-22: the jog kept Grid Probe in a cue). */
    {
        QLCPalette *chase = scriptEffect(m_doc, "Dimmer Phaser", "dimmer-phaser.js");
        const quint32 l2 = st->addLayer(c2, t);
        QVERIFY(view.dropPalettes(c2, l2, { chase->id() }));
        QString probe;
        for (const QString &n : scache->scriptNames())
            if (scache->scriptPath(n).endsWith("grid-probe.js"))
                probe = n;
        QVERIFY(!probe.isEmpty());
        QCOMPARE(EffectScriptCache::categoryForTypes(scache->scriptMeta(probe).fixtureTypes),
                 st->effectKind(chase));
        const QStringList dimmers = EffectRowsBoard::choices(m_doc, c2, l2);
        QVERIFY(dimmers.size() > 1);
        QVERIFY2(!dimmers.contains(probe), qPrintable(dimmers.join(", ")));
        QVERIFY(st->undo());
        QVERIFY(st->undo());
    }
    QVERIFY(!EffectRowsBoard::choose(m_doc, c1, l1, current));     // the one it plays: nothing to do
    QCOMPARE(EffectRowsBoard::effectName(m_doc, c1, l1), QString("Phaser"));

    // The next: a copy for cue 1 runs it, the shared Phaser untouched; one step.
    int next = (current + 1) % int(names.size());
    while (scache->scriptPath(names.at(next)).isEmpty())
        next = (next + 1) % int(names.size());
    const int depth = st->undoDepth();
    QVERIFY(EffectRowsBoard::choose(m_doc, c1, l1, next));
    QCOMPARE(st->undoDepth(), depth + 1);
    const quint32 copy1 = st->cue(c1)->layer(l1)->look(key)->palettes.value(0);
    QVERIFY(copy1 != fxId);
    QCOMPARE(m_doc->palette(copy1)->scriptPath(), scache->scriptPath(names.at(next)));
    QCOMPARE(m_doc->palette(copy1)->effectParamValues().value("__ownRate"), 2.0);
    QCOMPARE(m_doc->palette(fxId)->scriptPath(), phaserPath);
    QVERIFY(m_doc->palette(copy1)->name().startsWith(names.at(next)));
    int now = -1;
    EffectRowsBoard::choices(m_doc, c1, l1, &now);
    QCOMPARE(now, next);
    // Named as the show names it: the effect, not the copy's place.
    QCOMPARE(EffectRowsBoard::effectName(m_doc, c1, l1), names.at(next));
    // Cue 2 carries the swap (tracked), its own nothing.
    QVERIFY(st->cue(c2)->layers.isEmpty());

    // Again to another: copy 1 is left unused; undo brings it back whole.
    int other = (next + 1) % int(names.size());
    while (scache->scriptPath(names.at(other)).isEmpty() || other == current)
        other = (other + 1) % int(names.size());
    QVERIFY(EffectRowsBoard::choose(m_doc, c1, l1, other));
    QVERIFY(st->cue(c1)->layer(l1)->look(key)->palettes.value(0) != copy1);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), copy1);
    QVERIFY(m_doc->palette(copy1) != nullptr);
    QCOMPARE(m_doc->palette(copy1)->scriptPath(), scache->scriptPath(names.at(next)));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), fxId);
}

/* F8 (workflow evaluation 2026-12-05): a shared effect's setting can go
   to this cue only (forked, as before) or Everywhere -- the palette itself,
   every cue playing it -- chosen on the layer page, one undo step. */
void ShowTreeView_Test::anEffectSettingGoesEverywhereWhenAsked()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    const quint32 l2 = st->addLayer(c2, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    QVERIFY(view.dropPalettes(c2, l2, { fxId }));
    const QString key = st->keyForPalette(fxId);

    // The page says where a change goes: This cue, by default.
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Changes"), QString("Changes | This cue | “Phaser”, %1").arg(PaletteOps::usageSummary(m_doc->paletteOps()->usage(fxId))));
    QToolButton *here = view.findChild<QToolButton *>(QString("stEffectScope:%1/thisCue").arg(key));
    QToolButton *all = view.findChild<QToolButton *>(QString("stEffectScope:%1/everywhere").arg(key));
    QVERIFY(here != nullptr && all != nullptr);
    QVERIFY(here->isChecked() && !all->isChecked());

    // Everywhere: the palette itself changes, nothing is forked, one step.
    all->click();
    QCOMPARE(rowFor(view.attributeRows(), "Changes"), QString("Changes | Everywhere | “Phaser”, %1").arg(PaletteOps::usageSummary(m_doc->paletteOps()->usage(fxId))));
    const int treeSteps = st->undoSteps().count();
    QVERIFY(view.setEffectParam(c1, l1, key, "panRate", 2.0));
    QCOMPARE(st->undoSteps().count(), treeSteps);
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), fxId);
    QCOMPARE(st->cue(c2)->layer(l2)->look(key)->palettes.value(0), fxId);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 2.0);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);

    // Kept for that palette as the page is rebuilt; back to This cue forks.
    QVERIFY(view.selectNode(l2, c2));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);      // the last page's rows gone
    all = view.findChild<QToolButton *>(QString("stEffectScope:%1/everywhere").arg(key));
    QVERIFY(all != nullptr && all->isChecked());
    view.findChild<QToolButton *>(QString("stEffectScope:%1/thisCue").arg(key))->click();
    QVERIFY(view.setEffectParam(c2, l2, key, "panRate", 3.0));
    const quint32 fork = st->cue(c2)->layer(l2)->look(key)->palettes.value(0);
    QVERIFY(fork != fxId && st->isInlinePalette(fork));
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    // A one-off of the cue's own has no choice to make.
    QVERIFY(view.selectNode(l2, c2));
    QVERIFY(rowFor(view.attributeRows(), "Changes").isEmpty());
}

/* The layer page's setting rows are live, as the designer's are: the effect
   follows the handle, and letting go keeps it (one undo step); a page
   rebuilt mid-move puts the effect back as it was. */
void ShowTreeView_Test::anEffectSliderPlaysLiveAndKeepsOnLetGo()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);
    QVERIFY(view.selectNode(l1, c1));
    EffectParamSlider *slider = view.findChild<EffectParamSlider *>(QString("stLive:%1/panRate").arg(key));
    QVERIFY2(slider != nullptr, "no live slider on the setting's row");
    QVERIFY(slider->isEnabled());
    QCOMPARE(slider->valueAt(slider->value()), 1.0);

    // Scrolling the page over it (no focus) never sets it.
    {
        const int was = slider->value();
        QWheelEvent wheel(QPointF(5, 5), slider->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(slider, &wheel);
        QCOMPARE(slider->value(), was);
        QVERIFY(!slider->previewing());
    }

    // Moving (This cue): a copy for this cue is made as it starts (its one
    // undo step) and plays the move at once; the shared palette -- and its
    // other cues -- never follow. The page stays under the handle.
    const int treeSteps = st->undoSteps().count();
    const quint64 paletteStamp = m_doc->paletteOps()->undoStamp();
    QPointer<EffectParamSlider> held(slider);
    slider->setSliderDown(true);
    slider->setValue(slider->positionOf(4.0));
    QVERIFY(slider->previewing());
    const quint32 fork = st->cue(c1)->layer(l1)->look(key)->palettes.value(0);
    QVERIFY(fork != fxId && st->isInlinePalette(fork));
    QCOMPARE(slider->paletteId(), fork);
    QCOMPARE(m_doc->palette(fork)->effectParamValues().value("panRate"), slider->valueAt(slider->value()));
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QCOMPARE(st->undoSteps().count(), treeSteps + 1);
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY2(!held.isNull(), "the page was rebuilt under the handle");
    QLabel *text = view.findChild<QLabel *>(QString("stRow:%1/panRate").arg(key));
    QVERIFY(text != nullptr && text->text().startsWith(EffectRows::valueText(EffectScript::ParamDef(),
                                                                              slider->valueAt(slider->value()))));

    // Let go: kept on that copy, no second step; the page catches up.
    const double kept = slider->valueAt(slider->value());
    slider->setSliderDown(false);
    QCoreApplication::processEvents();
    QCOMPARE(st->undoSteps().count(), treeSteps + 1);
    QCOMPARE(m_doc->paletteOps()->undoStamp(), paletteStamp);
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), fork);
    QCOMPARE(m_doc->palette(fork)->effectParamValues().value("panRate"), kept);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QTRY_VERIFY(held.isNull());

    // Its own copy now: a move changes it in place, and when the page goes
    // mid-move (another node picked) the move is kept, not lost.
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);      // the last page's rows gone
    QPointer<EffectParamSlider> again = view.findChild<EffectParamSlider *>(QString("stLive:%1/panRate").arg(key));
    QVERIFY(again != nullptr);
    const quint32 own = st->cue(c1)->layer(l1)->look(key)->palettes.value(0);
    again->setSliderDown(true);
    again->setValue(again->positionOf(0.2));
    QCOMPARE(again->paletteId(), own);
    const double moved = again->valueAt(again->value());
    QVERIFY(std::fabs(moved - kept) > 0.1);
    Target other;
    other.groups << group("Wash", 2, 2)->id();
    const quint32 lw = st->addLayer(c1, other);
    QVERIFY(view.selectNode(lw, c1));       // another layer's page
    QTRY_VERIFY(again.isNull());
    QTRY_COMPARE(m_doc->palette(own)->effectParamValues().value("panRate"), moved);

    // Undo: the move, (the layer added,) then the copy itself -- the cue plays the palette
    // again; redo brings the copy back with the value it was let go at.
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(own)->effectParamValues().value("panRate"), kept);
    QVERIFY(st->undoShared());              // the Wash layer
    QVERIFY(st->undoShared());
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), fxId);
    QVERIFY(st->redoShared());
    QCOMPARE(m_doc->palette(st->cue(c1)->layer(l1)->look(key)->palettes.value(0))
                 ->effectParamValues().value("panRate"), kept);
}

/* An effect's rows, typed (UX-92): in the cue it is this cue's own copy, one
   undo step however many settings the line has; on the palette, every cue. */
void ShowTreeView_Test::anEffectsSettingsTyped()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(c1));
    QVERIFY2(view.runCommand("Pars effect Phaser"), qPrintable(view.commandMessage()));
    const QString key = st->keyForPalette(fxId);
    auto value = [&](quint32 cue, const char *param) {
        QString text;
        for (const EffectRows::Row &r : EffectRows::rows(m_doc, st->resolved(*st->cueList(list))
                                                                     .at(st->cueList(list)->indexOf(cue)).layers.first(),
                                                         key,
                                                         st->resolved(*st->cueList(list))
                                                             .at(st->cueList(list)->indexOf(cue)).layers.first()
                                                             .values.value(key),
                                                         QString(), {}))
            if (r.id == QLatin1String(param))
                return r.value;
        return -1.0;
    };
    QCOMPARE(value(c1, "panRate"), 1.0);

    // In cue 2, where it only tracks in: two settings, one step, this cue's.
    QVERIFY(view.selectNode(c2));
    const int steps = st->undoSteps().count();
    const quint64 stamp = m_doc->paletteOps()->undoStamp();
    QVERIFY2(view.runCommand("Pars effect Pan cycles per second 2.5 Tilt cycles per second 0.5"),
             qPrintable(view.commandMessage()));
    QCOMPARE(value(c2, "panRate"), 2.5);
    QCOMPARE(value(c2, "tiltRate"), 0.5);
    QCOMPARE(value(c1, "panRate"), 1.0);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QCOMPARE(st->undoSteps().count(), steps + 1);
    QCOMPARE(m_doc->paletteOps()->undoStamp(), stamp);
    QVERIFY(st->undoShared());
    QCOMPARE(value(c2, "panRate"), 1.0);
    QVERIFY(st->redoShared());
    QCOMPARE(value(c2, "panRate"), 2.5);
    // Named as it plays: its other settings stay.
    QVERIFY(view.selectNode(c2));
    QVERIFY2(view.runCommand("Pars effect Phaser Pan cycles per second 3"), qPrintable(view.commandMessage()));
    QCOMPARE(value(c2, "panRate"), 3.0);
    QCOMPARE(value(c2, "tiltRate"), 0.5);

    // The palette's own: wherever it plays, said.
    QVERIFY2(view.runCommand("palette Phaser Pan cycles per second 2 runs once"), qPrintable(view.commandMessage()));
    QVERIFY2(view.commandMessage().contains("wherever it plays"), qPrintable(view.commandMessage()));
    QCOMPARE(value(c1, "panRate"), 2.0);
    QCOMPARE(EffectRunsMenu::settings(m_doc->palette(fxId)).runs, 1);
    QCOMPARE(value(c2, "panRate"), 3.0);

    // Out of its range, not one it has: said, nothing changed.
    const int now = st->undoSteps().count();
    QVERIFY(!view.runCommand("Pars effect Pan cycles per second 900"));
    QVERIFY2(view.commandMessage().contains("from"), qPrintable(view.commandMessage()));
    QVERIFY(!view.runCommand("palette Phaser wobble 2"));
    QVERIFY2(view.commandMessage().contains("no setting “wobble”"), qPrintable(view.commandMessage()));
    QCOMPARE(st->undoSteps().count(), now);
    // Tab: its rows' names after effect.
    ShowTreeCommand command(m_doc, st);
    command.setEffectSettings(EffectTyped::settings(m_doc));
    QStringList next;
    QVERIFY(command.candidates("Pars effect", view.commandContext(), &next));
    QVERIFY(next.contains("Phaser") && next.contains("Pan cycles per second"));
}

/* `effect speed 2`, as the help has it, was no setting of Breathe ("Cycles per
   second") nor of a candle ("Flicker rate"): "Did you mean spread?". */
void ShowTreeView_Test::anEffectsSpeedTyped_data()
{
    QTest::addColumn<QString>("script");
    QTest::addColumn<QString>("param");         // what `speed` sets; empty: it has none
    QTest::newRow("its own word") << "sweep.js" << "speed";
    QTest::newRow("cycles per second") << "dimmer-phaser.js" << "rate";
    QTest::newRow("flicker rate") << "candle-flicker.js" << "rate";
    QTest::newRow("none") << "confetti.js" << "";
}

void ShowTreeView_Test::anEffectsSpeedTyped()
{
    QFETCH(QString, script);
    QFETCH(QString, param);
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    group("Pars", 0, 2);
    const quint32 fxId = scriptEffect(m_doc, "Breathe", script)->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "One");
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.selectNode(cue));
    QVERIFY2(view.runCommand("Pars effect Breathe"), qPrintable(view.commandMessage()));
    const QString key = st->keyForPalette(fxId);
    const QStringList has = EffectTyped::settings(m_doc).names(fxId);
    QCOMPARE(has.filter(QRegularExpression("^speed$", QRegularExpression::CaseInsensitiveOption)).count(), param.isEmpty() ? 0 : 1);
    const bool ran = view.runCommand("Pars effect speed 1.5");
    QCOMPARE(ran, !param.isEmpty());
    if (ran)
    {
        const Cue *c = st->cue(cue);
        const quint32 plays = c->layers.first().look(key)->palettes.value(0);
        QCOMPARE(m_doc->palette(plays)->effectParamValues().value(param), 1.5);
        QVERIFY2(view.runCommand("palette Breathe speed 0.5"), qPrintable(view.commandMessage()));
        QCOMPARE(m_doc->palette(fxId)->effectParamValues().value(param), 0.5);
    }
    // One it hasn't: which it has, all of them.
    for (const QString &line : { QString("Pars effect Breathe wobble 2"), QString("palette Breathe wobble 2"),
                                 QString("Pars effect wobble 2") })
    {
        QVERIFY(!view.runCommand(line));
        // On a layer "Colour source" and "Fade speed" would read as its looks.
        for (const QString &name : has)
            if (line.startsWith("palette") || !(name.startsWith("Colour") || name.startsWith("Fade")))
                QVERIFY2(view.commandMessage().contains(name), qPrintable(line + ": " + view.commandMessage()));
        QVERIFY2(!view.commandMessage().contains("Did you mean"), qPrintable(view.commandMessage()));
    }
}

/* A cue that changed a setting for itself plays a fork that remembers its
   palette: the page offers to fold it back (its settings become the
   palette's, the cue plays the palette again: one undo step), and the
   palette's Used By counts it. */
void ShowTreeView_Test::anEffectForkFoldsBackIntoItsPalette()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);

    QVERIFY(view.setEffectParam(c2, invalidId(), key, "panRate", 2.5, t));
    const quint32 l2 = st->cue(c2)->layers.first().id;
    const quint32 fork = st->cue(c2)->layer(l2)->look(key)->palettes.value(0);
    QCOMPARE(m_doc->palette(fork)->effectForkOf(), fxId);
    QCOMPARE(EffectRows::forkSource(m_doc, m_doc->palette(fork)), fxId);
    QCOMPARE(EffectRows::forksOf(m_doc, fxId), QList<quint32>({ fork }));
    // Saved and read back with the show (and an undo step): it still knows.
    {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        m_doc->palette(fork)->saveXML(&w);
        buf.close();
        QVERIFY(buf.data().contains("<EffectForkOf>"));
        QXmlStreamReader r(buf.data());
        r.readNextStartElement();
        QLCPalette back(QLCPalette::Undefined, m_doc);
        QVERIFY(back.loadXML(r));
        QCOMPARE(back.effectForkOf(), fxId);
    }

    QVERIFY(view.selectNode(l2, c2));
    QCOMPARE(rowFor(view.attributeRows(), "Forked from"),
             QString("Forked from | “Phaser” · this cue's own settings | "));
    QLabel *fold = view.findChild<QLabel *>(QString("stEffectFoldBack:%1").arg(key));
    QVERIFY(fold != nullptr && fold->text().contains("Fold back into “Phaser”"));

    // Folded back: the palette plays cue 2's settings, cue 2 plays it.
    const int steps = st->undoSteps().count();
    emit fold->linkActivated("fold");
    QTRY_COMPARE(st->cue(c2)->layer(l2)->look(key)->palettes.value(0), fxId);
    QCOMPARE(st->undoSteps().count(), steps + 1);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 2.5);
    QVERIFY(EffectRows::forksOf(m_doc, fxId).isEmpty());

    // One undo: the fork and the palette's own value, both back.
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    const quint32 back = st->cue(c2)->layer(l2)->look(key)->palettes.value(0);
    QCOMPARE(back, fork);
    QCOMPARE(m_doc->palette(fork)->effectParamValues().value("panRate"), 2.5);
    // Brought back by the undo, it finds its script again (its settings
    // show, it plays): not left on the saved portable name.
    QVERIFY2(m_doc->palette(fork)->scriptPath().endsWith("pantilt-phaser.js"),
             qPrintable(m_doc->palette(fork)->scriptPath()));
    QVERIFY(view.selectNode(c2));
    QVERIFY(view.selectNode(l2, c2));
    QCOMPARE(rowFor(view.attributeRows(), "Pan cycles per second"), QString("Pan cycles per second | 2.5 | "));
    QVERIFY(st->redoShared());
    QCOMPARE(st->cue(c2)->layer(l2)->look(key)->palettes.value(0), fxId);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 2.5);
}

/* A one-off effect made reusable is named by the effect and the group it
   runs on ("Fire Spread Lanterns"), not "Effect" or its one-off name. */
void ShowTreeView_Test::aReusedEffectIsNamedByEffectAndGroup()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *lanterns = group("Lanterns", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Ahhs");
    const quint32 c2 = st->addCue(list, 0, "Oohs");
    Target t;
    t.groups << lanterns->id();
    const quint32 l1 = st->addLayer(c1, t);
    const quint32 l2 = st->addLayer(c2, t);
    auto oneOff = [&](quint32 cue, quint32 layer, const QString &where) {
        const quint32 pid = st->createInlinePalette(QLCPalette::Effect, QVariantList(),
                                                    QString("Fire Spread · %1").arg(where));
        m_doc->palette(pid)->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/fire-spread.js");
        Look look = st->lookForPalette(pid);
        if (!st->setLayerLook(cue, layer, look))
            return QLCPalette::invalidId();
        return pid;
    };
    const quint32 a = oneOff(c1, l1, "1 Ahhs Lanterns");
    const quint32 b = oneOff(c2, l2, "2 Oohs Lanterns");
    QVERIFY(a != QLCPalette::invalidId() && b != QLCPalette::invalidId());
    QCOMPARE(st->suggestEffectName(a), QString("Fire Spread Lanterns"));
    QVERIFY(st->makeReusable(a));
    QCOMPARE(m_doc->palette(a)->name(), QString("Fire Spread Lanterns"));
    QVERIFY(st->makeReusable(QList<quint32>({ b })));
    QCOMPARE(m_doc->palette(b)->name(), QString("Fire Spread Lanterns 2"));
    // Not an effect: no effect name.
    QVERIFY(st->suggestEffectName(colour(Qt::red, "Red")).isEmpty());
}

/* Fire Spread on the layer page: its Front and Behind colours are always
   there (no switching Colours first), and where it starts from is said and
   picked (the layer's Aim target). */
void ShowTreeView_Test::aFireSpreadShowsItsColoursAndWhereItStarts()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *lanterns = group("Lanterns", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Fire Spread", "fire-spread.js");
    const quint32 fxId = fx->id();
    StageTarget *mark = m_doc->monitorProperties()->addStageTarget();
    mark->setName("DSL Mark");
    mark->setPosition(QVector3D(-3, 2, 0));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Ahhs");
    Target t;
    t.groups << lanterns->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);
    QVERIFY(view.selectNode(l1, c1));
    QStringList rows = view.attributeRows();
    QCOMPARE(rowFor(rows, "Front / Behind"), QString("Front / Behind | — (none: plain Fire) | "));
    QCOMPARE(rowFor(rows, "Starts from"), QString("Starts from | Centre stage | no Aim look"));
    QPushButton *front = view.findChild<QPushButton *>(QString("stEffectFront:%1").arg(key));
    QPushButton *behind = view.findChild<QPushButton *>(QString("stEffectBehind:%1").arg(key));
    QVERIFY(front != nullptr && behind != nullptr);
    QVERIFY(front->isEnabled() && !behind->isEnabled());
    QComboBox *from = view.findChild<QComboBox *>(QString("stEffectStartsFrom:%1").arg(key));
    QVERIFY(from != nullptr);
    QCOMPARE(from->currentText(), QString("Centre stage"));
    QVERIFY(from->findText("DSL Mark") > 0);

    // The Front colour, picked on Fire: this cue's own Front and Behind,
    // and the colour under the effect -- one undo step.
    const int steps = st->undoSteps().count();
    QVERIFY(EffectRows::setFrontBehind(m_doc, c1, l1, Target(), key, 0, QColor("#8000ff")));
    QCOMPARE(st->undoSteps().count(), steps + 1);
    const Look *look = st->cue(c1)->layer(l1)->look(key);
    QVERIFY(look != nullptr);
    const QLCPalette *played = m_doc->palette(look->palettes.value(0));
    QCOMPARE(played->effectParamValues().value("colours"), 1.0);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("colours", 0.0), 0.0);
    QCOMPARE(look->own.count(), 1);
    QCOMPARE(m_doc->palette(look->own.first())->colorValue(), QColor("#8000ff"));

    // Behind: the second.
    QVERIFY(EffectRows::setFrontBehind(m_doc, c1, l1, Target(), key, 1, QColor("#ff8000")));
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->own.count(), 2);
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);      // the last page's rows gone
    QVERIFY2(rowFor(view.attributeRows(), "Front / Behind").startsWith("Front / Behind | "),
             qPrintable(view.attributeRows().join("\n")));
    QVERIFY(!rowFor(view.attributeRows(), "Front / Behind").contains("none"));
    QTRY_VERIFY([&]() {
        for (QPushButton *b : view.findChildren<QPushButton *>(QString("stEffectBehind:%1").arg(key)))
            if (b->isEnabled() && b->property("colour").toString() == QString("#ff8000"))
                return true;
        return false;
    }());

    // Starts from the mark: the layer aims there.
    QVERIFY(EffectRows::setStartsFrom(m_doc, c1, l1, Target(), mark->id()));
    const Look *pos = st->cue(c1)->layer(l1)->look(KeyPosition);
    QVERIFY(pos != nullptr && !pos->palettes.isEmpty());
    QCOMPARE(m_doc->palette(pos->palettes.first())->stageTargetId(), mark->id());
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Starts from"), QString("Starts from | DSL Mark | "));
    // Lights that can't move to it: its row says the effect uses it, not "no position".
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const QLabel *reach = view.findChild<QLabel *>("stReach:" + KeyPosition);
    QVERIFY(reach != nullptr);
    QCOMPARE(reach->text(), QString("used by the effect"));
    QVERIFY2(reach->toolTip().contains("goes by this target"), qPrintable(reach->toolTip()));
    // ...and back to centre stage.
    QVERIFY(EffectRows::setStartsFrom(m_doc, c1, l1, Target(), invalidId()));
    QVERIFY(st->cue(c1)->layer(l1)->look(KeyPosition) == nullptr);
    // Centre stage again: nothing to change, no step.
    QVERIFY(!EffectRows::setStartsFrom(m_doc, c1, l1, Target(), invalidId()));

    // Undone back past the Front (one step with its switch): the layer
    // plays the shared palette again, with no colours of its own.
    for (int i = 0; i < 8 && st->cue(c1)->layer(l1)->look(key)->palettes.value(0) != fxId; ++i)
        QVERIFY(st->undoShared());
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), fxId);
    QVERIFY(st->cue(c1)->layer(l1)->look(key)->own.isEmpty());
}

/* Ring on the layer page: it starts from the layer's target, and when a
   follow spot is on that target in the same cue the page says that the two go
   together, on the ring's layer and on the spot's. Its two colours are always
   there, by its own names. With QLC_SHOT_DIR: the page as it looks. */
void ShowTreeView_Test::aRingStartsWhereTheFollowSpotIs()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *steps = group("Steps", 0, 4);
    Fixture *s1 = placedSpot(m_doc, "S1", -2), *s2 = placedSpot(m_doc, "S2", 2);
    FixtureGroup *spots = new FixtureGroup(m_doc);
    spots->setName("Spots");
    m_doc->addFixtureGroup(spots);
    spots->assignFixture(s1->id());
    spots->assignFixture(s2->id());
    // Heartbeat as the list gives it: Ring with that preset's settings.
    EffectPresetCache *presets = m_doc->effectScriptRunner()->presetCache();
    presets->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectpresets"));
    QLCPalette *ring = scriptEffect(m_doc, "Heartbeat", "ring.js");
    const EffectPresetCache::Preset beat = presets->preset("Heartbeat");
    QVERIFY(!beat.params.isEmpty());
    ring->setEffectPreset(beat.name);
    for (auto it = beat.params.constBegin(); it != beat.params.constEnd(); ++it)
        ring->setEffectParamValue(it.key(), it.value());
    QLCPalette *follow = scriptEffect(m_doc, "Followspot", "followspot.js");
    QVERIFY(follow->isFollowSpotEffect());
    MonitorProperties *mp = m_doc->monitorProperties();
    StageTarget *witch = mp->addStageTarget();
    witch->setName("Witch");
    witch->setPosition(QVector3D(2, 3, 0));
    StageTarget *mark = mp->addStageTarget();
    mark->setName("Mark");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Witch casts");
    Target on;
    on.groups << spots->id();
    const quint32 l1 = st->addLayer(c1, on);
    on.groups = { steps->id() };
    const quint32 l2 = st->addLayer(c1, on);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { follow->id() }));
    QVERIFY(view.dropPalettes(c1, l2, { ring->id() }));
    const QString key = st->keyForPalette(ring->id());
    QVERIFY(view.selectNode(l2, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Starts from"), QString("Starts from | Centre stage | no Aim look"));
    // One Colours row, a swatch for each of its colours by its own names.
    QCOMPARE(view.attributeRows().filter("Colours | ").count(), 1);
    QCOMPARE(rowFor(view.attributeRows(), "Colours"), QString("Colours | — (none: it plays white) | "));
    QPushButton *first = view.findChild<QPushButton *>(QString("stEffectFront:%1").arg(key));
    QPushButton *second = view.findChild<QPushButton *>(QString("stEffectBehind:%1").arg(key));
    QVERIFY(first != nullptr && second != nullptr);
    QCOMPARE(first->text(), QString("+ Ring"));
    QCOMPARE(second->text(), QString("+ Tail"));
    QVERIFY(first->isEnabled() && !second->isEnabled());

    // The spot on the Witch: the list says so, and so does the row once the
    // ring starts there.
    QVERIFY(EffectRows::setStartsFrom(m_doc, c1, l1, Target(), witch->id()));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l2, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QComboBox *from = view.findChild<QComboBox *>(QString("stEffectStartsFrom:%1").arg(key));
    QVERIFY(from != nullptr);
    QVERIFY(from->findText("Witch (follow spot)") > 0);
    QVERIFY(from->findText("Mark") > 0);
    QVERIFY(EffectRows::setStartsFrom(m_doc, c1, l2, Target(), mark->id()));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l2, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Starts from"), QString("Starts from | Mark | "));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Goes with it"), QString("Goes with it | — (no effect yet) | "));
    QVERIFY(EffectRows::setStartsFrom(m_doc, c1, l2, Target(), witch->id()));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l2, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Starts from"),
             QString("Starts from | Witch | moves with the follow spot (Spots)"));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Goes with it"), QString("Goes with it | Heartbeat on Steps | "));

    // A ring's colour, and one undo step that says which.
    const int undos = st->undoSteps().count();
    QVERIFY(EffectRows::setFrontBehind(m_doc, c1, l2, Target(), key, 0, QColor("#ff2020")));
    QCOMPARE(st->undoSteps().count(), undos + 1);
    QVERIFY(EffectRows::setFrontBehind(m_doc, c1, l2, Target(), key, 1, QColor("#8000ff")));
    QCOMPARE(st->cue(c1)->layer(l2)->look(key)->own.count(), 2);

    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shotDir.isEmpty())
    {
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 860), QSize(1470, 956) })
        {
            view.resize(sz);
            for (quint32 layer : { l2, l1 })
            {
                QVERIFY(view.selectNode(layer, c1));
                QTest::qWait(300);
                view.grab().save(QStringLiteral("%1/ring-%2-%3x%4.png").arg(shotDir, layer == l2 ? "layer" : "spot")
                                 .arg(sz.width()).arg(sz.height()));
            }
        }
    }
}

/* Catch on the layer page: a layer with a spot and pars says it runs on the
   pars, and that the spot is what they catch; A Person brings a row that
   says who, picked there (the layer's Aim target). */
void ShowTreeView_Test::aCatchSaysWhoItCatchesAndWhatItRunsOn()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    // A spot beside them on the layer.
    QLCFixtureDef *def = new QLCFixtureDef;
    def->setManufacturer("Test");
    def->setModel("Spot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Mode");
    const QList<QPair<QString, QLCChannel::Group> > chans = {
        { "Pan", QLCChannel::Pan }, { "Tilt", QLCChannel::Tilt }, { "Dimmer", QLCChannel::Intensity } };
    for (int i = 0; i < chans.size(); ++i)
    {
        QLCChannel *ch = new QLCChannel;
        ch->setName(chans.at(i).first);
        ch->setGroup(chans.at(i).second);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, i);
    }
    def->addMode(mode);
    Fixture *spot = new Fixture(m_doc);
    spot->setName("Spot");
    spot->setFixtureDefinition(def, mode);
    spot->setAddress(400);
    QVERIFY(m_doc->addFixture(spot));

    QLCPalette *fx = scriptEffect(m_doc, "Catch", "catch.js");
    StageTarget *singer = m_doc->monitorProperties()->addStageTarget();
    singer->setName("Singer");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Sweep");
    Target t;
    t.groups << pars->id();
    t.fixtures << spot->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    QVERIFY(view.selectNode(l1, c1));
    QString runsOn = EffectRows::runsOnText(m_doc, key, { t }, QStringList("fixed"));
    QVERIFY2(runsOn.startsWith("Pars · 2 fixtures (Spot can point: caught, not catching)"), qPrintable(runsOn));
    // It goes by the plot: said of a light that has no place there.
    QVERIFY2(runsOn.contains("not on the plot"), qPrintable(runsOn));
    for (quint32 f : pars->fixtureList())
        m_doc->monitorProperties()->setFixturePosition(f, 0, 0, QVector3D(1, 1, 3));
    runsOn = EffectRows::runsOnText(m_doc, key, { t }, QStringList("fixed"));
    QVERIFY2(!runsOn.contains("not on the plot"), qPrintable(runsOn));
    // The beams of the layer: nobody to pick.
    QVERIFY(rowFor(view.attributeRows(), "Catches").contains("Beams in This Layer"));
    QVERIFY(rowFor(view.attributeRows(), "Person").isEmpty());

    fx->setEffectParamValue("catches", 2.0);
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Person"), QString("Person | Nobody | no Aim look"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QComboBox *who = view.findChild<QComboBox *>(QString("stEffectStartsFrom:%1").arg(key));
    QVERIFY(who != nullptr);
    QCOMPARE(who->currentText(), QString("Nobody"));
    QVERIFY(who->findText("Centre stage") < 0);
    QVERIFY(who->findText("Singer") > 0);
    QVERIFY(EffectRows::setStartsFrom(m_doc, c1, l1, Target(), singer->id()));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Person"), QString("Person | Singer | "));

    // The person is the layer's Aim: pars alone don't move to it, and the row
    // says the effect uses it, so nobody clears it for having "no position".
    QVERIFY(st->removeFixtureFromLayer(c1, l1, spot->id()));
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const QLabel *reach = view.findChild<QLabel *>("stReach:" + KeyPosition);
    QVERIFY(reach != nullptr);
    QCOMPARE(reach->text(), QString("used by the effect"));
}

/* Shadow on the layer page: who it is, the mark to stand on, how tall it is
   where they stand now, and Move ... There, which puts them on it in this cue
   (one undo); the words follow a drag on the plot and the height's slider. */
void ShowTreeView_Test::aShadowGivesTheMarkToStandOn()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    const MeasurementUnits::LengthUnit was = MeasurementUnits::preferredLength();
    MeasurementUnits::setPreferredLength(MeasurementUnits::Metres);
    const auto units = qScopeGuard([was]() { MeasurementUnits::setPreferredLength(was); });
    MonitorProperties *mp = m_doc->monitorProperties();
    // A cyc 7 m high, two pars on the floor 6 m from it, pointing up it.
    Scenery *cyc = mp->addScenery();
    cyc->setKind(Scenery::Cyclorama);
    cyc->setName("Cyc");
    cyc->setOriginX(0.0f);
    cyc->setOriginY(0.0f);
    cyc->setWidth(12.0f);
    cyc->setHeight(7.0f);
    FixtureGroup *pars = group("Floor Pars", 0, 2);
    const QList<quint32> lights = pars->fixtureList();
    for (int i = 0; i < 2; ++i)
    {
        mp->setFixturePosition(lights.at(i), 0, 0, QVector3D(i * 2000 - 1000, 6000, 0.2f));
        FixtureRigProps rp = mp->fixtureRigProps(lights.at(i));
        rp.fixedAim = true;
        rp.panZeroDir = 180.0f;
        rp.aimDown = -25.0f;
        mp->setFixtureRigProps(lights.at(i), rp);
    }
    StageTarget *ada = mp->addStageTarget();
    ada->setName("Ada");
    ada->setKind(StageTarget::Kind::Person);
    ada->setPersonHeight(1.75f);
    ada->setX(-1.0f);
    ada->setY(1.0f);

    QLCPalette *fx = scriptEffect(m_doc, "Shadow", "shadow.js");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Before"), c2 = st->addCue(list, 0, "Shadow");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c2, t);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 860);
    QVERIFY(view.dropPalettes(c2, l1, { fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    auto page = [&]() {
        QVERIFY(view.selectNode(c2));
        QVERIFY(view.selectNode(l1, c2));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    auto mark = [&]() { return rowFor(view.attributeRows(), "Mark"); };
    auto button = [&]() { return view.findChild<QPushButton *>(QString("stEffectMarkMove:%1").arg(key)); };
    page();
    // Nobody picked: worked out for somebody, and nobody to move.
    QCOMPARE(rowFor(view.attributeRows(), "Person"), QString("Person | Nobody | no Aim look"));
    QVERIFY2(mark().contains("For someone 1.75 m tall."), qPrintable(mark()));
    QVERIFY(button() != nullptr && button()->isHidden());

    QVERIFY(EffectRows::setStartsFrom(m_doc, c2, l1, Target(), ada->id()));
    page();
    QCOMPARE(rowFor(view.attributeRows(), "Person"), QString("Person | Ada | "));
    // Which light, how far from it, and what it is now.
    const QList<quint32> ids = lights;
    const ShadowCast::Plan plan = ShadowCast(m_doc).plan(ids, 0, 4.88f, ShadowCast::personAt(mp, ada));
    QVERIFY(plan.there());
    QVERIFY2(mark().contains("from " + m_doc->fixture(plan.lights.first().fixture)->name()), qPrintable(mark()));
    QVERIFY2(mark().contains("Where Ada stands now it is " + ShadowCast::about(plan.here.height) + " tall."),
             qPrintable(mark()));
    QCOMPARE(button()->text(), QString("Move Ada There"));
    QVERIFY(!button()->isHidden());
    if (const QString dir = qEnvironmentVariable("QLC_SHOT_DIR"); !dir.isEmpty())
    {
        // In feet, as the app shows it out of the box.
        MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        page();
        QVERIFY(QDir().mkpath(dir) && view.grab().save(QDir(dir).filePath("layer-page.png")));
        MeasurementUnits::setPreferredLength(MeasurementUnits::Metres);
        page();
    }

    // Dragged on the plot: the page says so where it is.
    const QPointer<QLabel> says = view.findChild<QLabel *>(QString("stEffectMark:%1").arg(key));
    QVERIFY(says != nullptr);
    const QString before = says->text();
    ada->setY(2.0f);
    mp->notifyStageTargetsChanged();
    QTRY_VERIFY(!says.isNull() && says->text() != before);
    QVERIFY(mark().contains(says->text()));

    // Another height, while the slider moves: before it lets go.
    EffectParamSlider *slider = view.findChild<EffectParamSlider *>(QString("stLive:%1/height").arg(key));
    QVERIFY(slider != nullptr);
    const QString first = says->text();
    slider->setValue(slider->positionOf(400.0));
    QVERIFY(slider->previewing());
    QVERIFY(!says.isNull() && says->text() != first);
    view.slotUndo();
    QTest::qWait(700);
    page();

    // Onto it, in this cue: the cue before keeps her where she was.
    ShowFeatures::instance()->setOn(ShowFeatures::Blocking, true);
    page();
    const ShadowCast::Plan from = ShadowCast(m_doc).plan(ids, 0, 4.88f, ShadowCast::personAt(mp, ada));
    QTest::mouseClick(button(), Qt::LeftButton);
    QCoreApplication::processEvents();
    QVERIFY((mp->targetPosition(ada, st->cueBlocking(c2)) - from.mark).length() < 0.01f);
    QVERIFY((mp->targetPosition(ada, st->cueBlocking(c1)) - QVector3D(-1, 2, 0)).length() < 0.01f);
    page();
    QVERIFY2(mark().contains("Ada is on it"), qPrintable(mark()));
    QVERIFY(button() == nullptr || button()->isHidden());
    QVERIFY(st->undoShared());
    QVERIFY((mp->targetPosition(ada, st->cueBlocking(c2)) - QVector3D(-1, 2, 0)).length() < 0.01f);

    // A show without Blocking: she stands there in every cue. One undo too.
    ShowFeatures::instance()->setOn(ShowFeatures::Blocking, false);
    page();
    QVERIFY2(button()->toolTip().contains("doesn't use Blocking"), qPrintable(button()->toolTip()));
    QTest::mouseClick(button(), Qt::LeftButton);
    QCoreApplication::processEvents();
    QVERIFY((ada->position() - from.mark).length() < 0.01f);
    QCOMPARE(st->cueBlocking(c2), MonitorProperties::defaultBlocking());
    QVERIFY(st->undoShared());
    QVERIFY((ada->position() - QVector3D(-1, 2, 0)).length() < 0.01f);
    // While the show runs it asks first, as every edit of the tree does.
    int asked = 0;
    st->setOperateEditAsker([&asked]() { ++asked; return false; });
    m_doc->setMode(Doc::Operate);
    page();
    QTest::mouseClick(button(), Qt::LeftButton);
    QCoreApplication::processEvents();
    QCOMPARE(asked, 1);
    QVERIFY((ada->position() - QVector3D(-1, 2, 0)).length() < 0.01f);
    m_doc->setMode(Doc::Design);
    page();
    QVERIFY(st->redoShared());
    QVERIFY((ada->position() - from.mark).length() < 0.01f);
    ShowFeatures::instance()->reset();

    // Nothing to throw it on: the reason, and no button.
    mp->removeScenery(cyc->id());
    page();
    QVERIFY2(mark().contains("no cyc, wall or drape"), qPrintable(mark()));
    QVERIFY(button() != nullptr && button()->isHidden());

    // What can point is left alone, not "caught".
    const QString runsOn = EffectRows::runsOnText(m_doc, key, { t }, QStringList("fixed"), true);
    QVERIFY2(runsOn.startsWith("Floor Pars · 2 fixtures"), qPrintable(runsOn));
}

/* Review fixes (F8): an undo pressed while a slider's move still settles
   takes that move back (it is not re-applied after); a fork carried into a
   later cue offers no fold back there (only where it is set); a colour
   picked on Fire for the cue's own one-off is one step with its switch. */
void ShowTreeView_Test::anEffectRowEditUndoesAsOneStep()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    fx->setEffectParamValue("panRate", 1.0);
    const quint32 fxId = fx->id();
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fxId }));
    const QString key = st->keyForPalette(fxId);

    // A key press (no drag): a copy plays the move; Undo before it settles.
    QVERIFY(view.selectNode(l1, c1));
    QPointer<EffectParamSlider> slider = view.findChild<EffectParamSlider *>(QString("stLive:%1/panRate").arg(key));
    QVERIFY(slider != nullptr);
    slider->setValue(slider->positionOf(3.0));
    QVERIFY(slider->previewing());
    QVERIFY(st->cue(c1)->layer(l1)->look(key)->palettes.value(0) != fxId);
    view.slotUndo();
    QTest::qWait(700);                      // past the settle
    QCoreApplication::processEvents();
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes.value(0), fxId);
    QCOMPARE(m_doc->palette(fxId)->effectParamValues().value("panRate"), 1.0);
    QVERIFY2(st->canRedoShared(), "the undone move was made again");

    // Forked in cue 1, carried into cue 2: fold back only in cue 1.
    QVERIFY(view.setEffectParam(c1, l1, key, "panRate", 2.0));
    QVERIFY(EffectRows::canFoldBack(m_doc, c1, l1, Target(), key));
    QVERIFY(!EffectRows::canFoldBack(m_doc, c2, invalidId(), t, key));
    QVERIFY(!EffectRows::foldBack(m_doc, c2, invalidId(), t, key));

    // Fire Spread, already this cue's own one-off (a setting changed here):
    // a Front colour picked on Fire is one undo step with its switch.
    FixtureGroup *lanterns = group("Lanterns", 2, 2);
    QLCPalette *fire = scriptEffect(m_doc, "Fire Spread", "fire-spread.js");
    const quint32 fireId = fire->id();
    Target lt;
    lt.groups << lanterns->id();
    const quint32 l3 = st->addLayer(c1, lt);
    QVERIFY(view.dropPalettes(c1, l3, { fireId }));
    const QString fkey = st->keyForPalette(fireId);
    QVERIFY(view.setEffectParam(c1, l3, fkey, "flare", 0.7));
    const quint32 own = st->cue(c1)->layer(l3)->look(fkey)->palettes.value(0);
    QVERIFY(own != fireId && st->isInlinePalette(own));
    QCOMPARE(m_doc->palette(own)->effectParamValues().value("colours", 0.0), 0.0);
    QVERIFY(EffectRows::setFrontBehind(m_doc, c1, l3, Target(), fkey, 0, QColor("#8000ff")));
    QCOMPARE(m_doc->palette(own)->effectParamValues().value("colours"), 1.0);
    QCOMPARE(st->cue(c1)->layer(l3)->look(fkey)->own.count(), 1);
    QVERIFY(st->undoShared());
    QCOMPARE(st->cue(c1)->layer(l3)->look(fkey)->palettes.value(0), own);
    QVERIFY(st->cue(c1)->layer(l3)->look(fkey)->own.isEmpty());
    QCOMPARE(m_doc->palette(own)->effectParamValues().value("colours", 0.0), 0.0);
    QVERIFY(st->redoShared());
    QCOMPARE(m_doc->palette(own)->effectParamValues().value("colours"), 1.0);
    QCOMPARE(st->cue(c1)->layer(l3)->look(fkey)->own.count(), 1);
}

/* Fire Spread's layer page (scope, live sliders, Front / Behind, Starts
   from) at three sizes: never a sideways scroll, in every run (the gate
   too); with QLC_SHOT_DIR it also saves the pictures. */
void ShowTreeView_Test::effectRowLiveShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *lanterns = group("Lanterns", 0, 2);
    QLCPalette *fx = scriptEffect(m_doc, "Fire Spread", "fire-spread.js");
    StageTarget *mark = m_doc->monitorProperties()->addStageTarget();
    mark->setName("DSL Mark");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance Hysteria"), "Show", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Ahhs");
    const quint32 c2 = st->addCue(list, 0, "Oohs");
    Target t;
    t.groups << lanterns->id();
    const quint32 l1 = st->addLayer(c1, t);
    const quint32 l2 = st->addLayer(c2, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
    QVERIFY(view.dropPalettes(c2, l2, { fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    QVERIFY(EffectRows::setFrontBehind(m_doc, c2, l2, Target(), key, 0, QColor("#8000ff")));
    QVERIFY(EffectRows::setFrontBehind(m_doc, c2, l2, Target(), key, 1, QColor("#ff3000")));
    QVERIFY(EffectRows::setStartsFrom(m_doc, c2, l2, Target(), mark->id()));
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    if (!dir.isEmpty())
        QDir().mkpath(dir);
    const QString tag = qEnvironmentVariable("QLC_SHOT_TAG", "after");
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
    {
        view.resize(sz);
        for (const auto &shot : { qMakePair(qMakePair(c1, l1), QString("fire-spread-shared")),
                                  qMakePair(qMakePair(c2, l2), QString("fire-spread-fork")) })
        {
            QVERIFY(view.selectNode(shot.first.second, shot.first.first));
            QTest::qWait(50);
            QList<QWidget *> fxRows;
            for (QWidget *w : view.findChildren<QWidget *>())
                if ((w->objectName().startsWith("stRow:Effect.") || w->objectName().startsWith("stEffect"))
                    && w->isVisible())
                    fxRows << w;
            if (!fxRows.isEmpty())
                for (QScrollArea *sa : view.findChildren<QScrollArea *>())
                    if (sa->widget() != nullptr && sa->widget()->isAncestorOf(fxRows.first()))
                    {
                        // The effect's row at the top: its value, its link and
                        // the settings under it in the picture.
                        int top = fxRows.first()->mapTo(sa->widget(), QPoint(0, 0)).y();
                        for (QWidget *w : fxRows)
                            top = qMin(top, w->mapTo(sa->widget(), QPoint(0, 0)).y());
                        sa->verticalScrollBar()->setValue(top - 10);
                    }
            QTest::qWait(50);
            QVERIFY2(!fxRows.isEmpty(), qPrintable(shot.second + " shows no effect rows"));
            if (!dir.isEmpty())
                QVERIFY(view.grab().save(QString("%1/%2-%3-%4x%5.png").arg(dir, tag, shot.second)
                                             .arg(sz.width()).arg(sz.height())));
            /* The forked effect's value reads in a few lines, not a word or
               two a line beside "Make reusable" (UX-34, 1024 px: 11 lines).
               Said in the font's own measure, not a line count: Windows'
               font is wider, and the same value at the same 1024 px takes
               4 lines at its row's full width there (172 px), 3 elsewhere. */
            if (QWidget *cell = view.findChild<QWidget *>("stValueCell:" + key))
            {
                QLabel *reuse = cell->findChild<QLabel *>("stReuse:" + key);
                QLabel *value = nullptr;
                for (QLabel *l : cell->findChildren<QLabel *>())
                    if (l != reuse)
                        value = l;
                QVERIFY(reuse != nullptr && value != nullptr);
                const QFontMetrics fm = value->fontMetrics();
                const int lines = qRound(double(value->height()) / fm.lineSpacing());
                const bool beside = reuse->x() >= value->geometry().right();
                const QString what = QString("%1 at %2: the value takes %3 lines, %4 px wide (cell %5 px, "
                                             "%6 px a character, link %7)")
                                         .arg(shot.second).arg(sz.width()).arg(lines).arg(value->width())
                                         .arg(cell->width()).arg(fm.averageCharWidth())
                                         .arg(beside ? "beside" : "under");
                // Beside its link only while it fits in two lines there, or
                // going over it would not save a line (Windows' font: 3 at
                // 173 px and 3 at the row's whole 260)...
                QVERIFY2(!beside || lines <= 2 || value->heightForWidth(cell->width()) >= value->height(),
                         qPrintable(what));
                // ...else the link goes under it and it has the row's whole width,
                QVERIFY2(beside || value->width() == cell->width(), qPrintable(what));
                // and the row is wide enough for a phrase a line, not a word or two.
                QVERIFY2(cell->width() >= 20 * fm.averageCharWidth(), qPrintable(what));
                // No more lines than its text needs at that width.
                QVERIFY2(value->height() <= value->heightForWidth(value->width()) + 2, qPrintable(what));
                // Its link stays whole and never sits on the value's text.
                QVERIFY(reuse->width() >= reuse->sizeHint().width());
                QVERIFY(!reuse->geometry().intersects(value->geometry()));
            }
            else
            {
                QVERIFY2(shot.second != "fire-spread-fork", "the fork's value has no Make reusable");
            }
            // A long one-off name is elided, not a sideways scroll (UX-34).
            for (QScrollArea *sa : view.findChildren<QScrollArea *>())
                if (!fxRows.isEmpty() && sa->widget() != nullptr && sa->widget()->isAncestorOf(fxRows.first()))
                {
                    QString diag;
                    if (sa->horizontalScrollBar()->isVisible())
                    {
                        // What is wider than the page can show: each widget
                        // whose right edge passes the viewport, outermost first.
                        const int room = sa->viewport()->width();
                        diag += QString("\n%1 viewport=%2 content min=%3 w=%4").arg(sa->objectName()).arg(room)
                                    .arg(sa->widget()->minimumSizeHint().width()).arg(sa->widget()->width());
                        // The grid's columns, and what sets each one's minimum.
                        if (QGridLayout *g = qobject_cast<QGridLayout *>(sa->widget()->layout()))
                            for (int c = 0; c < g->columnCount(); ++c)
                            {
                                int widest = 0;
                                QString who;
                                for (int i = 0; i < g->count(); ++i)
                                {
                                    int r, col, rs, cs;
                                    g->getItemPosition(i, &r, &col, &rs, &cs);
                                    QWidget *w = g->itemAt(i)->widget();
                                    if (col != c || w == nullptr || !w->isVisible())
                                        continue;
                                    const int m = qMax(w->minimumSizeHint().width(), w->minimumWidth());
                                    if (m > widest)
                                    {
                                        widest = m;
                                        QLabel *l = qobject_cast<QLabel *>(w);
                                        who = QString("%1 \"%2\" span %3 %4").arg(w->metaObject()->className(),
                                                  w->objectName()).arg(cs).arg(l ? l->text().left(40) : QString());
                                    }
                                }
                                diag += QString("\ncol %1 w=%2 widest min=%3 %4").arg(c)
                                            .arg(g->cellRect(0, c).width()).arg(widest).arg(who);
                            }
                    }
                    QVERIFY2(!sa->horizontalScrollBar()->isVisible(),
                             qPrintable(QString("%1 at %2 scrolls sideways%3").arg(shot.second).arg(sz.width()).arg(diag)));
                }
        }
    }
}

void ShowTreeView_Test::aColourChaseShowsItsColoursAndACueEffectItsLayers()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *left = new FixtureGroup(m_doc), *right = new FixtureGroup(m_doc);
    left->setName("Left");
    right->setName("Right");
    m_doc->addFixtureGroup(left);
    m_doc->addFixtureGroup(right);
    for (int i = 0; i < 4; ++i)
        (i < 2 ? left : right)->assignFixture(rgbPar(m_doc, QString("Par %1").arg(i + 1))->id());
    const quint32 red = colour(Qt::red, "Red");
    QLCPalette *fx = scriptEffect(m_doc, "Chase", "color-chase.js");
    fx->setEffectParamValue("reverse", 1.0);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target tl, tr;
    tl.groups << left->id();
    tr.groups << right->id();
    const quint32 ll = st->addLayer(c1, tl);
    st->addLayer(c1, tr);
    st->setLayerLook(c1, ll, st->lookForPalette(red));

    ShowTreeView view(nullptr, m_doc);
    // On the cue: one effect over both layers (D10).
    QVERIFY(view.dropPalettes(c1, invalidId(), { fx->id() }));
    const QString key = st->keyForPalette(fx->id());
    QCOMPARE(key, effectKey("Color"));
    QVERIFY(view.selectNode(ll, c1));
    const QStringList rows = view.attributeRows();
    QCOMPARE(rowFor(rows, "Runs on"), QString("Runs on | Left + Right · 4 fixtures | "));
    QCOMPARE(rowFor(rows, "Moves"), QString("Moves | Colour | "));
    QCOMPARE(rowFor(rows, "Colours"), QString("Colours | Red | the layer's Colour"));
    // Set on the cue: each value says so, after where it comes from.
    QCOMPARE(rowFor(rows, "Chase speed"), QString("Chase speed | 3 | the script's default · from cue 1 One"));
    // A switch by its own words.
    QCOMPARE(rowFor(rows, "Reverse direction"),
             QString("Reverse direction | rev | from Effect “Chase” · from cue 1 One"));
    // The cue page names where it runs, too.
    QVERIFY(view.selectNode(c1));
    QLabel *looks = view.findChild<QLabel *>("stCueLooks");
    QVERIFY(looks != nullptr);
    QVERIFY2(looks->text().contains("runs on Left + Right · 4 fixtures"), qPrintable(looks->text()));

    // Set on the cue's one effect: it stays one, on the cue.
    QVERIFY(view.setEffectParam(c1, ll, key, "speed", 6.0));
    QVERIFY(st->cue(c1)->look(key) != nullptr);
    QVERIFY(st->cue(c1)->layer(ll)->look(key) == nullptr);
    QVERIFY(view.selectNode(ll, c1));
    QCOMPARE(rowFor(view.attributeRows(), "Chase speed"), QString("Chase speed | 6 | from cue 1 One"));
    QVERIFY(rowFor(view.attributeRows(), keyLabel(key)).contains("one effect with Right"));
}

/* Free Spin on a group of beams that turn endlessly and a par: it says how
   many it runs on and what the rest lack, and its settings in words. */
static FixtureGroup *freeSpinBeams(Doc *doc, QList<quint32> *ids = nullptr)
{
    auto load = [doc](const QString &qxf, const QString &mode, const QString &name, quint32 addr) {
        QLCFixtureDef *def = new QLCFixtureDef();
        if (def->loadXML(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures/" + qxf) != QFile::NoError)
        {
            delete def;
            return quint32(Fixture::invalidId());
        }
        doc->fixtureDefCache()->addFixtureDef(def);
        Fixture *f = new Fixture(doc);
        f->setFixtureDefinition(def, def->mode(mode));
        f->setName(name);
        f->setUniverse(3);
        f->setAddress(addr);
        doc->addFixture(f);
        return f->id();
    };
    FixtureGroup *beams = new FixtureGroup(doc);
    beams->setName("Beams");
    doc->addFixtureGroup(beams);
    const quint32 a = load("Cameo/Cameo-Movo-Beam-100.qxf", "15 Channel", "Movo 1", 0);
    const quint32 b = load("Cameo/Cameo-Movo-Beam-100.qxf", "15 Channel", "Movo 2", 20);
    const quint32 c = load("Junman/Junman-2-Head.qxf", "16 Channel", "Twin", 40);
    const quint32 d = rgbPar(doc, "Par 1")->id();
    for (quint32 id : { a, b, c, d })
    {
        beams->assignFixture(id);
        if (ids != nullptr)
            *ids << id;
    }
    return beams;
}

void ShowTreeView_Test::aFreeSpinSaysWhichHeadsCanTurn()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *beams = freeSpinBeams(m_doc);
    QLCPalette *fx = scriptEffect(m_doc, "Spin", "free-spin.js");
    fx->setEffectParamValue("direction", 3.0);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << beams->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
    QCOMPARE(st->keyForPalette(fx->id()), effectKey("Position"));
    QVERIFY(view.selectNode(l1, c1));
    const QStringList rows = view.attributeRows();
    QCOMPARE(rowFor(rows, "Runs on"),
             QString("Runs on | Beams · 3 of 4 fixtures (Par 1 has no free rotation) | "));
    QCOMPARE(rowFor(rows, "Direction"), QString("Direction | Bounce | from Effect “Spin”"));
    QCOMPARE(rowFor(rows, "Axis"), QString("Axis | Pan | the script's default"));
    QCOMPARE(rowFor(rows, "When it stops"),
             QString("When it stops | Return to the look's position | the script's default"));
}

/* Free Spin's Speed is a percentage of what each head can do: its row
   says "%", not a bare number, at the default and at the ends of its range
   (where the description's "1 = slowest" must not take over). */
void ShowTreeView_Test::aFreeSpinsSpeedReadsAsAPercent()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *beams = freeSpinBeams(m_doc);
    QLCPalette *fx = scriptEffect(m_doc, "Spin", "free-spin.js");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << beams->id();
    const quint32 l1 = st->addLayer(c1, t);
    {
        ShowTreeView view(nullptr, m_doc);
        QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
        QVERIFY(view.selectNode(l1, c1));
        QCOMPARE(rowFor(view.attributeRows(), "Speed"), QString("Speed | 30% | the script's default"));
    }
    for (const double v : { 60.0, 1.0, 100.0 })
    {
        fx->setEffectParamValue("speed", v);
        ShowTreeView view(nullptr, m_doc);
        QVERIFY(view.selectNode(l1, c1));
        QCOMPARE(rowFor(view.attributeRows(), "Speed"),
                 QString("Speed | %1% | from Effect “Spin”").arg(int(v)));
    }
}

void ShowTreeView_Test::freeSpinShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *beams = freeSpinBeams(m_doc);
    QLCPalette *fx = scriptEffect(m_doc, "Spin", "free-spin.js");
    fx->setEffectParamValue("direction", 3.0);
    fx->setEffectParamValue("speed", 60.0);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Demo"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Opening");
    Target t;
    t.groups << beams->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, l1, { fx->id() }));
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QDir().mkpath(dir);
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
    {
        view.resize(sz);
        QVERIFY(view.selectNode(l1, c1));
        QTest::qWait(50);
        QList<QLabel *> fxRows;
        for (QLabel *l : view.findChildren<QLabel *>())
            if (l->objectName().startsWith("stRow:Effect.") && l->isVisible())
                fxRows << l;
        if (!fxRows.isEmpty())
            for (QScrollArea *sa : view.findChildren<QScrollArea *>())
                if (sa->widget() != nullptr && sa->widget()->isAncestorOf(fxRows.first()))
                {
                    sa->ensureWidgetVisible(fxRows.last());
                    sa->ensureWidgetVisible(fxRows.first(), 50, 10);
                }
        QTest::qWait(50);
        QVERIFY(view.grab().save(QString("%1/showtree-free-spin-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height())));
    }
}

void ShowTreeView_Test::effectRowsShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    // A mixed group: four movers and four pars, and a colour chase on pars.
    FixtureGroup *towers = new FixtureGroup(m_doc), *wash = new FixtureGroup(m_doc), *pars = new FixtureGroup(m_doc);
    towers->setName("Towers");
    wash->setName("Wash");
    pars->setName("Pars");
    for (FixtureGroup *g : { towers, wash, pars })
        m_doc->addFixtureGroup(g);
    for (int i = 0; i < 4; ++i)
    {
        const quint32 s = placedSpot(m_doc, QString("Spot %1").arg(i + 1), i * 2 - 3)->id();
        towers->assignFixture(s);
        const quint32 p = rgbPar(m_doc, QString("Par %1").arg(i + 1))->id();
        towers->assignFixture(p);
        pars->assignFixture(p);
        wash->assignFixture(rgbPar(m_doc, QString("Wash %1").arg(i + 1))->id());
    }
    const quint32 red = colour(Qt::red, "Red");
    const quint32 blue = colour(Qt::blue, "Blue");
    QLCPalette *ph = scriptEffect(m_doc, "Phaser", "pantilt-phaser.js");
    ph->setEffectParamValue("panRate", 1.0);
    QLCPalette *ch = scriptEffect(m_doc, "Chase", "color-chase.js");
    ch->setEffectParamValue("speed", 6.0);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Demo"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Opening");
    Target tt, tw;
    tt.groups << towers->id();
    tw.groups << wash->id();
    const quint32 lt = st->addLayer(c1, tt);
    const quint32 lw = st->addLayer(c1, tw);
    ShowTreeView view(nullptr, m_doc);
    QVERIFY(view.dropPalettes(c1, lt, { ph->id() }));
    QVERIFY(view.dropPalettes(c1, lw, { red, ch->id() }));
    QVERIFY(view.setEffectOwn(c1, lw, st->keyForPalette(ch->id()), { blue }));
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QDir().mkpath(dir);
    const QString tag = qEnvironmentVariable("QLC_SHOT_TAG", "after");
    for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
    {
        view.resize(sz);
        for (const auto &shot : { qMakePair(lt, QString("movement-mixed")), qMakePair(lw, QString("colour-chase")) })
        {
            QVERIFY(view.selectNode(shot.first, c1));
            QTest::qWait(50);
            // The effect's rows in view (its row, or before this change the
            // last row of the page).
            QList<QLabel *> fxRows;
            for (QLabel *l : view.findChildren<QLabel *>())
                if (l->objectName().startsWith("stRow:Effect.") && l->isVisible())
                    fxRows << l;
            if (!fxRows.isEmpty())
                for (QScrollArea *sa : view.findChildren<QScrollArea *>())
                    if (sa->widget() != nullptr && sa->widget()->isAncestorOf(fxRows.first()))
                    {
                        sa->ensureWidgetVisible(fxRows.last());
                        sa->ensureWidgetVisible(fxRows.first(), 50, 10);
                    }
            QTest::qWait(50);
        }
    }
}

/* The depth plan, D2: what More Cue Settings counts is what this cue sets
   under it, away from the default; such a row's label is marked (●) and
   Reset to Default puts it back, one undo step. */
void ShowTreeView_Test::theFoldCountsWhatTheCueSets()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Pose");
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QToolButton *more = view.findChild<QToolButton *>("stCueMore");
    QWidget *colour = view.findChild<QWidget *>("stCueColour");
    QVERIFY(more && colour);
    QLabel *label = view.cueRowLabel(colour);
    QVERIFY(label != nullptr);
    QCOMPARE(label->text(), QString("Text colour"));
    QCOMPARE(more->text(), QStringLiteral("More Cue Settings ▸"));
    QVERIFY(!view.cueRowSet(colour));
    QVERIFY(!label->text().contains(QStringLiteral("●")));

    // A text colour set: counted on the closed fold, marked on its row.
    st->clearUndo();
    QVERIFY(st->setCuesColour({ c1 }, QStringLiteral("#ff0000")));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QVERIFY(view.cueRowSet(colour));
    QCOMPARE(more->text(), QStringLiteral("More Cue Settings (1) ▸"));
    QVERIFY2(label->text().endsWith(QStringLiteral("●")), qPrintable(label->text()));

    // Reset to Default: back to none, one undo step; undo brings it back.
    QVERIFY(view.resetCueRow(colour));
    QVERIFY(st->cue(c1)->colour.isEmpty());
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QVERIFY(!view.cueRowSet(colour));
    QCOMPARE(more->text(), QStringLiteral("More Cue Settings ▸"));
    QVERIFY(!label->text().contains(QStringLiteral("●")));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->colour, QStringLiteral("#ff0000"));
    // Nothing set can't be reset.
    QVERIFY(st->setCuesColour({ c1 }, QString()));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QVERIFY(!view.resetCueRow(colour));
}

/* Link and Loop (docs/design/CUE_LINK_LOOP.md): the Then row makes a loop
   until GO in one pick, a link and a loop N times with one more, names the
   cue that would stop it, and is folded and counted at Standard. */
void ShowTreeView_Test::cuePageThenRow()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    QList<quint32> cues;
    for (const char *name : { "Dusk", "Sunset", "Night", "Opener", "Verse" })
        cues << st->addCueNumbered(list, QString::number(cues.count() + 1), name);
    for (int i : { 0, 1 })
    {
        Cue c = *st->cue(cues[i]);
        c.hold = 20000;
        QVERIFY(st->setCue(c));
    }

    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cues[2]));
    view.showCueTab(ShowTreeView::CueEditTab);
    QCoreApplication::processEvents();
    QToolButton *more = view.findChild<QToolButton *>("stCueMore");
    QWidget *row = view.findChild<QWidget *>("stCueThenRow");
    QComboBox *then = view.findChild<QComboBox *>("stCueThen");
    QComboBox *which = view.findChild<QComboBox *>("stCueThenCue");
    QSpinBox *times = view.findChild<QSpinBox *>("stCueThenTimes");
    QLabel *hint = view.findChild<QLabel *>("stCueThenHint");
    QVERIFY(more && row && then && which && times && hint);
    QVERIFY(!row->isVisibleTo(&view));                  // Standard: folded
    view.setCueMoreOpen(true);
    QVERIFY(row->isVisibleTo(&view));
    QCOMPARE(then->currentText(), QString("Next cue"));
    QVERIFY(!which->isVisibleTo(&view) && !times->isVisibleTo(&view) && !hint->isVisibleTo(&view));

    auto pick = [](QComboBox *box, int index) {
        box->setCurrentIndex(index);
        emit box->activated(index);
        QCoreApplication::processEvents();
    };
    // Loop: until GO, from the first of the cues that run on into this one.
    pick(then, 2);
    QCOMPARE(st->cue(cues[2])->link, cues[0]);
    QCOMPARE(st->cue(cues[2])->loop, int(Cue::LoopUntilGo));
    QVERIFY(which->isVisibleTo(&view) && times->isVisibleTo(&view));
    QCOMPARE(which->count(), 2);                        // only cues before it
    QCOMPARE(times->text(), QString("until GO"));
    QVERIFY(view.cueRowSet(row));
    view.setCueMoreOpen(false);
    QCOMPARE(more->text(), QStringLiteral("More Cue Settings (1) ▸"));
    view.setCueMoreOpen(true);
    // This cue still waits for GO: said, until it follows on.
    QVERIFY(hint->isVisibleTo(&view));
    QVERIFY2(hint->text().contains("3"), qPrintable(hint->text()));
    QTreeWidgetItem *item = rowOf(view.tree(), cues[2]);
    QVERIFY(item != nullptr);
    QVERIFY2(item->text(ShowTreeView::FlagsCol).contains(QStringLiteral("↺ from 1 until GO")),
             qPrintable(item->text(ShowTreeView::FlagsCol)));
    const QString shotDir = QString::fromLocal8Bit(qgetenv("QLC_SHOT_DIR"));
    if (!shotDir.isEmpty())
        view.grab().save(shotDir + "/cue-then-loop.png");
    Cue c = *st->cue(cues[2]);
    c.hold = 20000;
    QVERIFY(st->setCue(c));
    QCoreApplication::processEvents();
    QVERIFY(!hint->isVisibleTo(&view));

    // From another cue, three times.
    pick(which, 1);
    QCOMPARE(st->cue(cues[2])->link, cues[1]);
    times->setValue(3);
    QCOMPARE(st->cue(cues[2])->loop, 3);
    // A link: any other cue of the list.
    pick(then, 1);
    QVERIFY(st->cue(cues[2])->isLink());
    QCOMPARE(which->count(), 4);
    QVERIFY(!times->isVisibleTo(&view));
    pick(which, which->findData(cues[4]));
    QCOMPARE(st->cue(cues[2])->link, cues[4]);
    QVERIFY(rowOf(view.tree(), cues[2])->text(ShowTreeView::FlagsCol).contains(QStringLiteral("→ 5")));

    // Another cue's page shows its own; back, this one's.
    QVERIFY(view.selectNode(cues[3]));
    QCOMPARE(then->currentText(), QString("Next cue"));
    QVERIFY(view.selectNode(cues[2]));
    QCOMPARE(then->currentText(), QString("Go to cue"));
    QVERIFY(view.resetCueRow(row));
    QCOMPARE(st->cue(cues[2])->link, invalidId());
    // The first cue has nothing before it to loop from.
    QVERIFY(view.selectNode(cues[0]));
    pick(then, 2);
    QCOMPARE(st->cue(cues[0])->link, invalidId());
    QCOMPARE(then->currentText(), QString("Next cue"));

    ShowLevel::instance()->setLevel(ShowLevel::Advanced);
    ShowLevel::instance()->apply();
    QCoreApplication::processEvents();
    QVERIFY(row->isVisibleTo(&view));
}

/* Redesign B (docs/design/STUDENT_CUE_PAGE.md): at Student the cue page's
   Edit tab is the cue's number and name, its fades, what plays the next cue,
   its lights and its looks; everything else is behind one closed "More Cue
   Settings" row, Timing's rows with it (the tab folds). The depth plan (D1,
   2026-12-19): Standard folds Edit's Tune it rows the same way, with Timing
   kept as its own tab; Advanced folds nothing. The order is one order at
   every level (docs/design/CUE_PAGE_ROWS.md). */
void ShowTreeView_Test::theStudentCuePageIsNameLightsTiming()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Pose");
    QVERIFY(st->setTargetLook(c1, groupTarget(towers->id()), st->lookForPalette(dimmer(255, "Full"))));

    ShowLevel *level = ShowLevel::instance();
    level->setLevel(ShowLevel::Advanced);
    ShowTreeView::forgetCueTab();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QCoreApplication::processEvents();
    QVERIFY(!view.studentCuePage());
    QVERIFY(!view.foldedCuePage());

    QWidget *number = view.findChild<QWidget *>("stCueNumber");
    QWidget *name = view.findChild<QWidget *>("stCueName");
    QWidget *layers = view.findChild<QWidget *>("stCueLayers");
    QWidget *fadeIn = view.findChild<QWidget *>("stCueFadeIn");
    QWidget *colour = view.findChild<QWidget *>("stCueColour");
    QWidget *skip = view.findChild<QWidget *>("stCueSkip");
    QToolButton *more = view.findChild<QToolButton *>("stCueMore");
    QTabBar *tabs = view.findChild<QTabBar *>("stCueTabs");
    QVERIFY(number && name && layers && fadeIn && colour && skip && more && tabs);
    QFormLayout *form = view.m_cueForm;
    QVERIFY(form != nullptr);
    auto rowOf = [form](QWidget *w) {
        // A widget's row, or the row of the box it sits in.
        for (; w != nullptr; w = w->parentWidget())
        {
            int row = -1;
            QFormLayout::ItemRole role;
            form->getWidgetPosition(w, &row, &role);
            if (row >= 0)
                return row;
        }
        return -1;
    };
    const QList<int> builtRows = { rowOf(number), rowOf(name), rowOf(colour), rowOf(fadeIn), rowOf(more), rowOf(layers) };
    // Number, name and text colour are one row, the fades the next, and Layers
    // after the settings; More is not there, Timing is a tab.
    QCOMPARE(rowOf(name), rowOf(number));
    QCOMPARE(rowOf(colour), rowOf(number));
    QVERIFY(rowOf(name) < rowOf(fadeIn));
    QVERIFY(rowOf(fadeIn) < rowOf(more));
    QVERIFY(rowOf(more) < rowOf(layers));
    QVERIFY(more->isHidden());
    QVERIFY(tabs->isTabVisible(ShowTreeView::CueTimingTab));

    level->setLevel(ShowLevel::Student);
    level->apply();
    QCoreApplication::processEvents();
    QVERIFY(view.studentCuePage());
    view.showCueTab(ShowTreeView::CueEditTab);
    // Each row where it was: nothing moves for a person who moves up a level.
    const auto rowsNow = [&]() {
        return QList<int>{ rowOf(number), rowOf(name), rowOf(colour), rowOf(fadeIn), rowOf(more), rowOf(layers) };
    };
    QCOMPARE(rowsNow(), builtRows);
    QVERIFY(layers->isVisibleTo(&view));
    QVERIFY(fadeIn->isVisibleTo(&view));
    // Closed: the settings no lesson uses are out of the way, counted.
    QVERIFY(more->isVisibleTo(&view));
    // Nothing set on this cue under it (D2): no number.
    QCOMPARE(more->text(), QStringLiteral("More Cue Settings ▸"));
    QVERIFY(!colour->isVisibleTo(&view));
    QVERIFY(!skip->isVisibleTo(&view));
    // Timing is folded into Edit: its tab is gone, Edit · Tracking.
    QVERIFY(!tabs->isTabVisible(ShowTreeView::CueTimingTab));
    QCOMPARE(view.cueTabOf(skip), int(ShowTreeView::CueEditTab));
    // Open: they're there, each in its own row; greyed ones say which level
    // has them.
    more->click();
    QVERIFY(colour->isVisibleTo(&view));
    QVERIFY(skip->isVisibleTo(&view));
    QVERIFY2(more->text().startsWith(QStringLiteral("More Cue Settings")), qPrintable(more->text()));
    QWidget *why = view.findChild<QWidget *>("stCueMoreLevel");
    QVERIFY(why != nullptr);
    QCOMPARE(why->isVisibleTo(&view), !colour->isEnabled());
    // Another cue keeps it open for the session; closing puts them away.
    more->click();
    QVERIFY(!colour->isVisibleTo(&view));
    // An action that wants the Timing tab opens the fold on Edit.
    view.showCueTab(ShowTreeView::CueTimingTab);
    QCOMPARE(view.cueTab(), ShowTreeView::CueEditTab);
    QVERIFY(skip->isVisibleTo(&view));
    view.setCueMoreOpen(false);

    // Standard: the same order and fold on Edit, but Timing stays a tab,
    // its rows open there.
    level->setLevel(ShowLevel::Standard);
    level->apply();
    QCoreApplication::processEvents();
    QVERIFY(!view.studentCuePage());
    QVERIFY(view.foldedCuePage());
    view.showCueTab(ShowTreeView::CueEditTab);
    QCOMPARE(rowsNow(), builtRows);
    QVERIFY(more->isVisibleTo(&view));
    QVERIFY(!colour->isVisibleTo(&view));
    QVERIFY(tabs->isTabVisible(ShowTreeView::CueTimingTab));
    QCOMPARE(view.cueTabOf(skip), int(ShowTreeView::CueTimingTab));
    view.showCueTab(ShowTreeView::CueTimingTab);
    QCOMPARE(view.cueTab(), ShowTreeView::CueTimingTab);
    QVERIFY(skip->isVisibleTo(&view));
    view.showCueTab(ShowTreeView::CueEditTab);
    more->click();
    QVERIFY(colour->isVisibleTo(&view));
    view.setCueMoreOpen(false);

    // Advanced: the page as it was built, row for row, nothing folded.
    level->setLevel(ShowLevel::Advanced);
    level->apply();
    QCoreApplication::processEvents();
    QVERIFY(!view.foldedCuePage());
    QCOMPARE(rowsNow(), builtRows);
    QVERIFY(more->isHidden());
    QVERIFY(tabs->isTabVisible(ShowTreeView::CueTimingTab));
    view.showCueTab(ShowTreeView::CueEditTab);
    QVERIFY(colour->isVisibleTo(&view));
    level->setLevel(ShowLevel::Standard);
    ShowTreeView::forgetCueTab();
}

/* The cue page's Edit tab is rows of fields that wrap (0.7, the owner,
   2026-12-27: "organize things in horizontal rows more and still preserve
   usability given the change in dimensions of the window"): at every window
   size and level, More open or not, nothing is cut, nothing lies over
   anything else, a name stands beside its field, and the page never scrolls
   sideways. With QLC_SHOT_DIR, pictures of each. */
void ShowTreeView_Test::theCuePageFitsWholeAtEverySizeAndLevel()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Spring Show");
    const quint32 list = st->addCueList(prod, "Main", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Pose");
    const quint32 c2 = st->addCue(list, 0, "The Second Verse, Everybody on the Steps");
    const quint32 hit = st->addHit(HitScope::Cue, c2, "Scream");
    QVERIFY(st->setTargetLook(c1, groupTarget(towers->id()), st->lookForPalette(dimmer(255, "Full"))));
    QVERIFY(st->setTargetLook(c2, groupTarget(usts->id()), st->lookForPalette(dimmer(128, "Half"))));
    QVERIFY(m_doc->monitorProperties()->addBlockingSet("Apron number, everybody down front") != 0);

    ShowLevel *level = ShowLevel::instance();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    auto back = qScopeGuard([&]() {
        view.setCueMoreOpen(false);
        level->setLevel(ShowLevel::Standard);
        level->apply();
        ShowTreeView::forgetCueTab();
    });
    QScrollArea *scroll = qobject_cast<QScrollArea *>(view.m_cuePage);
    QVERIFY(scroll != nullptr);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    const QMap<int, QString> levels = { { ShowLevel::Student, "student" }, { ShowLevel::Standard, "standard" },
                                        { ShowLevel::Advanced, "advanced" } };
    int looked = 0;
    for (auto l = levels.cbegin(); l != levels.cend(); ++l)
    {
        level->setLevel(ShowLevel::Level(l.key()));
        level->apply();
        for (const quint32 cue : { c2, hit })
            for (const bool open : { false, true })
                for (const QSize &size : { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) })
                {
                    view.resize(size);
                    QVERIFY(view.selectNode(cue));
                    view.showCueTab(ShowTreeView::CueEditTab);
                    view.setCueMoreOpen(open);
                    /* A row that wraps says so once it has its width, and the
                       notes under the page then take their height: each is a
                       pass of its own. Judge the page when a pass moves no
                       row, not however far a busy machine got in 20 ms. */
                    const auto rowsNow = [&]() {
                        QList<QRect> at;
                        for (const FieldRow *row : view.m_cuePage->findChildren<FieldRow *>())
                            if (row->isVisibleTo(&view))
                                at << QRect(row->mapTo(scroll->widget(), QPoint(0, 0)), row->size());
                        return at;
                    };
                    QTest::qWait(20);
                    QList<QRect> was;
                    for (int still = 0, i = 0; still < 3 && i < 200; ++i)
                    {
                        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
                        const QList<QRect> now = rowsNow();
                        still = now == was ? still + 1 : 0;
                        was = now;
                        QTest::qWait(1);
                    }
                    const QString at = QString("%1%2, %3, %4 wide: ").arg(l.value(), open ? " with More open" : "",
                                                                         cue == hit ? "a hit" : "a cue")
                                           .arg(size.width());
                    QVERIFY2(scroll->horizontalScrollBar()->maximum() == 0, qPrintable(at + "it scrolls sideways"));
                    QList<QRect> areas;
                    for (const char *name : { "stCueAreaCue", "stCueAreaCueing", "stCueAreaFades",
                                              "stCueAreaLinks", "stCueAreaBlocking" })
                    {
                        const FieldRow *row = view.findChild<FieldRow *>(name);
                        QVERIFY2(row != nullptr, name);
                        if (!row->isVisibleTo(&view))
                            continue;
                        QList<QRect> used;
                        QWidget *before = nullptr;
                        for (QWidget *f : row->fields())
                        {
                            if (!f->isVisibleTo(&view))
                                continue;
                            ++looked;
                            const QString what = at + (f->objectName().isEmpty() ? QString(name) : f->objectName());
                            QRect all = f->geometry();
                            QVERIFY2(f->width() >= f->minimumSizeHint().width() && !all.isEmpty(),
                                     qPrintable(what + " is squeezed"));
                            if (const QLabel *words = qobject_cast<QLabel *>(f))
                                QVERIFY2(!words->wordWrap() || words->height() >= words->heightForWidth(words->width()),
                                         qPrintable(what + " is cut off"));
                            if (const QLabel *n = row->labelOf(f))
                            {
                                QVERIFY2(n->isVisibleTo(&view) && n->width() >= n->sizeHint().width(),
                                         qPrintable(what + ": its name is cut"));
                                QVERIFY2(n->geometry().right() < all.left() && n->y() < all.bottom()
                                         && all.top() < n->geometry().bottom(), qPrintable(what + " is not by its name"));
                                all = all.united(n->geometry());
                            }
                            QVERIFY2(row->rect().contains(all), qPrintable(what + " runs out of its row"));
                            for (const QRect &r : std::as_const(used))
                                QVERIFY2(!r.intersects(all), qPrintable(what + " lies over another field"));
                            used << all;
                            // Reading order: along the line, then down.
                            QVERIFY2(before == nullptr || f->y() > before->geometry().bottom() || f->x() > before->x(),
                                     qPrintable(what + " is out of order"));
                            before = f;
                        }
                        const QRect here(row->mapTo(scroll->widget(), QPoint(0, 0)), row->size());
                        for (const QRect &r : std::as_const(areas))
                            QVERIFY2(!r.intersects(here) && here.top() > r.bottom(),
                                     qPrintable(at + name + " lies over the row above it"));
                        areas << here;
                    }
                    QVERIFY2(areas.count() >= (cue == hit ? 3 : 3), qPrintable(at + "rows are missing"));
                    if (!shots.isEmpty())
                    {
                        QDir().mkpath(shots);
                        QVERIFY(view.grab().save(QString("%1/cue-rows-%2-%3%4-%5x%6.png")
                                                     .arg(shots, cue == hit ? "hit" : "cue", l.value(),
                                                          open ? "-more" : "")
                                                     .arg(size.width()).arg(size.height())));
                    }
                }
    }
    QVERIFY2(looked > 200, qPrintable(QString::number(looked)));
}

/* What only Advanced shows unfolded has a teal name, and hovering it says
   what it is for (the owner, 2026-12-27: "we should note what is advanced in
   the view ... can we have a mouseover?", then "adv seems a bit much .. can
   we use color to denote ?"). The rest is plain. */
void ShowTreeView_Test::theCuePageSaysWhatIsAdvanced()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 c = st->addCue(st->addCueList(st->addProduction("P"), "L", ListMode::Tracking), -1, "One");
    ShowLevel::instance()->setLevel(ShowLevel::Advanced);
    auto back = qScopeGuard([]() { ShowLevel::instance()->setLevel(ShowLevel::Standard); });
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c));

    const QColor teal = StateColours::text(StateColours::Advanced);
    auto nameOf = [&view](const char *field) { return view.cueRowLabel(view.findChild<QWidget *>(field)); };
    for (const char *field : { "stCueColour", "stCueCurve", "stCueThenRow", "stCueSubGoRow", "stCueAreaLinks" })
    {
        const QLabel *name = nameOf(field);
        QVERIFY2(name != nullptr, field);
        QVERIFY2(AdvancedMark::isMarked(name), field);
        QCOMPARE(name->palette().color(QPalette::WindowText).name(), teal.name());
        QVERIFY2(name->toolTip().startsWith("Advanced: "), qPrintable(name->toolTip()));
        QVERIFY2(name->toolTip().contains("Workspace"), qPrintable(name->toolTip()));
        QVERIFY2(name->accessibleName().endsWith(", Advanced"), qPrintable(name->accessibleName()));
        QVERIFY2(!name->text().contains("ADV"), qPrintable(name->text()));      // the colour is enough
    }
    for (const char *field : { "stCueNumber", "stCueName", "stCueFadeIn", "stCueFadeOut", "stCueFollowRow",
                               "stCueAreaBlocking", "stCueAreaCue", "stCueAreaFades" })
    {
        const QLabel *name = nameOf(field);
        QVERIFY2(name != nullptr, field);
        QVERIFY2(!AdvancedMark::isMarked(name), field);
        QVERIFY2(!name->toolTip().startsWith("Advanced"), field);
    }
    // Only the name: the control keeps the page's colours.
    QVERIFY(view.findChild<QWidget *>("stCueCurve")->palette().color(QPalette::Text) != teal);
    // The button that folds them away wears it too, and says what it opens.
    QToolButton *more = view.findChild<QToolButton *>("stCueMore");
    QVERIFY(AdvancedMark::isMarked(more));
    QVERIFY2(more->toolTip().startsWith("Advanced: "), qPrintable(more->toolTip()));
}

/* What belongs together is together (0.7, the owner, 2026-12-28: "things that
   should be together together.. like cue and cueing"): which cue it is, what
   happens at it and whom it calls, then how it gets there, then who fires it;
   what it plays comes after, under one faint line. */
void ShowTreeView_Test::theCuePageKeepsLikeWithLike()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 c = st->addCue(st->addCueList(st->addProduction("P"), "L", ListMode::Tracking), -1, "One");
    QVERIFY(st->setTargetLook(c, groupTarget(towers->id()), st->lookForPalette(dimmer(255, "Full"))));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c));
    QCoreApplication::processEvents();

    QWidget *page = view.findChild<QWidget *>("stCuePage");
    QVERIFY(page != nullptr);
    int above = -1;
    for (const char *name : { "stCueAreaCue", "stCueAreaCueing", "stCueAreaFades", "stCueMore", "stCueAreaBlocking",
                              "stCueLayersFold", "stCueLooks" })
    {
        QWidget *w = view.findChild<QWidget *>(name);
        QVERIFY2(w != nullptr, name);
        QVERIFY2(w->isVisibleTo(&view), name);
        const int y = w->mapTo(&view, QPoint()).y();
        QVERIFY2(y > above, name);
        above = y;
    }
    // Whom it calls is with what happens at it.
    FieldRow *cueing = view.findChild<FieldRow *>("stCueAreaCueing");
    QWidget *calls = view.findChild<QWidget *>("stCueCallsRow");
    QVERIFY(cueing != nullptr && calls != nullptr);
    QVERIFY(cueing->fields().contains(calls));
    QVERIFY(calls->isVisibleTo(&view));
    QVERIFY(view.findChild<QPushButton *>("stCueCallsEdit")->isVisibleTo(&view));
    QCOMPARE(view.cueTabOf(calls), int(ShowTreeView::CueEditTab));

    // One line across, between how it runs and what it plays.
    QWidget *blocking = view.findChild<QWidget *>("stCueAreaBlocking");
    QWidget *lines = blocking->parentWidget();
    const QImage shot = lines->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const qreal dpr = shot.devicePixelRatio();
    const int inset = lines->layout()->contentsMargins().left();
    QList<int> across;
    for (int y = 1; y < shot.height() - 1; ++y)
    {
        const QRgb here = shot.pixel(int(inset * dpr) + 1, y);
        if (here == shot.pixel(int(inset * dpr) + 1, y - 1))
            continue;
        bool whole = true;
        for (int x = int(inset * dpr) + 1; whole && x < int((lines->width() - inset - 1) * dpr); ++x)
            whole = shot.pixel(x, y) == here;
        if (whole && here != lines->palette().color(QPalette::Window).rgb())
            across << int(y / dpr);
    }
    QVERIFY2(across.count() == 1, qPrintable(QString::number(across.count())));
    QVERIFY(across.first() < blocking->y());
    QVERIFY(across.first() > view.findChild<QWidget *>("stCueMore")->geometry().bottom());
}

/* The tree beside the page has every layer (0.7, the owner, 2026-12-28: "why
   do we list layers .. it's literally in the show tree next to it?"): the
   page says how many and where from on one line, which opens the list and
   stays as it was left. At Student it starts open: the list spells out each
   layer's values, which is how the lessons read a cue. */
void ShowTreeView_Test::theCuePagesLayersAreOneLine()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *floor = group("Floor", 4, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("P");
    const quint32 list = st->addCueList(prod, "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 bare = st->addCue(st->addCueList(prod, "Bare"), -1, "Nothing");
    const quint32 full = dimmer(255, "Full");
    QVERIFY(st->setTargetLook(c1, groupTarget(towers->id()), st->lookForPalette(full)));
    QVERIFY(st->setTargetLook(c1, groupTarget(usts->id()), st->lookForPalette(full)));
    QVERIFY(st->setTargetLook(c2, groupTarget(floor->id()), st->lookForPalette(full)));

    ShowLevel *level = ShowLevel::instance();
    auto back = qScopeGuard([level]() {
        level->setLevel(ShowLevel::Standard);
        level->apply();
        QSettings().remove("showtree/layersOpen/page");
        ShowTreeView::forgetCueTab();
    });
    level->setLevel(ShowLevel::Standard);
    level->apply();
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1400, 900);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        LayersFold *line = view.findChild<LayersFold *>("stCueLayersFold");
        QVERIFY(line != nullptr);
        QVERIFY(view.selectNode(c1));
        QTRY_VERIFY(line->isVisible());
        QCOMPARE(line->text(), QString("2 layers here ▸"));
        QVERIFY(!view.cueLayerList()->isVisible());
        QVERIFY(view.selectNode(c2));
        QCOMPARE(line->text(), QString("1 layer here, 2 tracked in ▸"));
        QCOMPARE(line->accessibleName(), QString("Layers, folded: 1 layer here, 2 tracked in"));
        // The rows it stands for are kept: what a drop or the tree asks of them holds.
        QCOMPARE(view.cueLayerItems().count(), 3);
        // Nothing in it at all: the one grey line, and no fold over nothing.
        QVERIFY(view.selectNode(bare));
        QVERIFY(!line->isVisible());
        QVERIFY(view.findChild<QLabel *>("stCueNoLayers")->isVisible());

        QVERIFY(view.selectNode(c2));
        QTest::mouseClick(line, Qt::LeftButton);
        QTRY_VERIFY(view.cueLayerList()->isVisible());
        QCOMPARE(line->text(), QString("1 layer here, 2 tracked in ▾"));
        QCOMPARE(line->accessibleName(), QString("Layers, open: 1 layer here, 2 tracked in"));
        QVERIFY(view.selectNode(c1));
        QVERIFY(view.cueLayerList()->isVisible());
    }
    {
        // The next time the app is started: as it was left.
        ShowTreeView view(nullptr, m_doc);
        view.resize(1400, 900);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(view.selectNode(c1));
        QTRY_VERIFY(view.cueLayerList()->isVisible());
    }
    QSettings().remove("showtree/layersOpen/page");
    level->setLevel(ShowLevel::Student);
    level->apply();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QTRY_VERIFY(view.cueLayerList()->isVisible());
    // A click at Student counts as anybody's.
    QTest::mouseClick(view.findChild<LayersFold *>("stCueLayersFold"), Qt::LeftButton);
    QTRY_VERIFY(!view.cueLayerList()->isVisible());
    level->setLevel(ShowLevel::Advanced);
    level->apply();
    QCoreApplication::processEvents();
    QVERIFY(!view.cueLayerList()->isVisible());
}

/* The words of the line: what is there and only that. */
void ShowTreeView_Test::theLayersLineCountsWhereTheyComeFrom()
{
    ShowTree::ResolvedCue cue;
    auto layer = [&cue](bool own, ShowTree::Origin origin) {
        ShowTree::ResolvedLayer l;
        l.own = own;
        l.origin = origin;
        cue.layers << l;
    };
    QCOMPARE(LayersFold::textOf(LayersFold::countsOf(0, cue)), QString("No layers yet"));
    layer(true, ShowTree::Origin::Own);
    // Its own come from the cue: one that lights nothing yet is a row in the tree too.
    QCOMPARE(LayersFold::textOf(LayersFold::countsOf(3, cue)), QString("3 layers here"));
    layer(false, ShowTree::Origin::Tracked);
    layer(false, ShowTree::Origin::Tracked);
    QCOMPARE(LayersFold::textOf(LayersFold::countsOf(1, cue)), QString("1 layer here, 2 tracked in"));
    layer(false, ShowTree::Origin::Included);
    layer(false, ShowTree::Origin::Base);
    QCOMPARE(LayersFold::textOf(LayersFold::countsOf(1, cue)),
             QString("1 layer here, 2 tracked in, 1 included, 1 from the base cue"));
    QCOMPARE(LayersFold::textOf(LayersFold::countsOf(0, cue)),
             QString("2 tracked in, 1 included, 1 from the base cue"));
}

/* Notes are along the bottom of the page on every tab (0.7, the owner: "we can
   keep notes in the bottom across all tabs"): the cue's own note and Needs
   work with the notes left on it, once each, and no tab for them. */
void ShowTreeView_Test::notesAreAlongTheBottomOfEveryTab()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    ShowTree::Cue noted = *st->cue(c1);
    noted.note = "Movers up slowly";
    QVERIFY(st->setCue(noted));
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));

    QTabBar *tabs = view.findChild<QTabBar *>("stCueTabs");
    QVERIFY(tabs != nullptr);
    QStringList words;
    for (int i = 0; i < tabs->count(); ++i)
        words << tabs->tabText(i).section(QStringLiteral(" · "), 0, 0);
    QCOMPARE(words, QStringList({ "Edit", "Tracking", "Timing" }));
    QScrollArea *page = qobject_cast<QScrollArea *>(view.m_cuePage);
    QVERIFY(page != nullptr);
    for (int t = 0; t < ShowTreeView::CueTabCount; ++t)
    {
        QTest::mouseClick(tabs, Qt::LeftButton, Qt::NoModifier, tabs->tabRect(t).center());
        QCOMPARE(int(view.cueTab()), t);
        for (const char *name : { "stCueNote", "stCueNeedsWork", "stNoteInput", "stNoteAdd" })
        {
            QWidget *w = view.findChild<QWidget *>(name);
            QVERIFY2(w != nullptr, name);
            QVERIFY2(w->isVisible() && !w->visibleRegion().isEmpty(), name);
            QVERIFY2(w->mapTo(&view, QPoint()).y() >= page->mapTo(&view, QPoint(0, page->height())).y(), name);
        }
        QCOMPARE(view.findChild<NoteEdit *>("stCueNote")->text(), QString("Movers up slowly"));
    }
    // The cue's own note is that field, not an entry in the list as well.
    ShowNotesPane *pane = view.notesPane();
    QVERIFY(pane->shownNotes().isEmpty());
    QVERIFY(pane->addNote("Half reads hot") != invalidId());
    QCOMPARE(pane->shownNotes().count(), 1);

    // Typed on the Timing tab, it is the cue's note.
    NoteEdit *note = view.findChild<NoteEdit *>("stCueNote");
    QVERIFY(view.selectNode(c2));
    QCOMPARE(note->text(), QString());
    note->setFocus(Qt::MouseFocusReason);
    QTest::keyClicks(note, "Wait for the curtain");
    QTest::keyClick(note, Qt::Key_Return);
    QCOMPARE(st->cue(c2)->note, QString("Wait for the curtain"));

    // A list has no such field: only its notes.
    QVERIFY(view.selectNode(list));
    QVERIFY(!note->isVisible());
    QVERIFY(view.findChild<QWidget *>("stNoteInput")->isVisible());
}

/* Tracked in takes the room its words need and no more: it kept the height it
   had when the page was narrow (or its words many), which left a hole down
   the middle of the Tracking tab. */
void ShowTreeView_Test::trackedInTakesOnlyTheRoomItNeeds()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "The very first cue, with a name that has to wrap");
    const quint32 full = dimmer(255, "Full");
    for (int i = 0; i < 6; ++i)
        QVERIFY(st->setTargetLook(c1, groupTarget(group(QString("Group number %1 of the rig").arg(i), i, 1)->id()),
                                  st->lookForPalette(full)));
    const quint32 c2 = st->addCue(list, 0, "Two");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c2));
    view.showCueTab(ShowTreeView::CueTrackingTab);
    QLabel *tracked = view.findChild<QLabel *>("stCueTracked");
    QVERIFY(tracked != nullptr);
    QTRY_VERIFY(tracked->isVisible() && tracked->height() > 0);
    QTest::qWait(50);
    const int narrow = tracked->height();
    view.resize(1920, 1000);
    QTest::qWait(50);
    // What a label of these words needs at this width, asked of a fresh one.
    QLabel fresh;
    fresh.setFont(tracked->font());
    fresh.setTextFormat(tracked->textFormat());
    fresh.setWordWrap(true);
    fresh.setMargin(tracked->margin());
    fresh.setIndent(tracked->indent());
    fresh.setText(tracked->text());
    const int need = fresh.heightForWidth(tracked->width());
    QVERIFY2(need < narrow, qPrintable(QString("%1 wide needs %2, narrow had %3").arg(tracked->width()).arg(need).arg(narrow)));
    QTRY_VERIFY2(tracked->height() <= need + 2, qPrintable(QString("%1 tall, needs %2").arg(tracked->height()).arg(need)));
    QVERIFY(tracked->height() >= need);
}

/* The cue page's Layers list is put in order by dragging, as the tree is
   (the owner, 2026-12-27: "did we solve the reordering part of the layers"):
   a line says where it lands, the cue stays open, one undo step; let go where
   it was, nothing happens. ⌥ copies. A carried-in layer has no place there. */
void ShowTreeView_Test::theCuePagesLayersAreReorderedByDragging()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *floor = group("Floor", 4, 1);
    FixtureGroup *side = group("Side", 5, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    QVERIFY(st->setTargetLook(c1, groupTarget(side->id()), st->lookForPalette(dimmer(200, "Side level"))));
    const quint32 lt = st->addLayer(c2, groupTarget(towers->id()));
    st->addLayer(c2, groupTarget(usts->id()));
    const quint32 lf = st->addLayer(c2, groupTarget(floor->id()));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c2));
    QListWidget *rows = view.cueLayerList();
    QVERIFY(clickCueTabOf(&view, rows));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    auto rowRect = [rows](const QString &start) {
        for (int i = 0; i < rows->count(); ++i)
            if (rows->item(i)->text().startsWith(start))
                return rows->visualItemRect(rows->item(i));
        return QRect();
    };
    auto mimeOf = [](quint32 cue, quint32 layer) {
        QMimeData *mime = new QMimeData();
        QByteArray data;
        QDataStream ds(&data, QIODevice::WriteOnly);
        ds << cue << layer;
        mime->setData(ShowTreeView::layerMimeType(), data);
        return mime;
    };
    auto over = [&](QMimeData *mime, const QPoint &at) {
        QDragEnterEvent enter(dragPos(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rows->viewport(), &enter);
        QDragMoveEvent move(dragPos(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(rows->viewport(), &move);
        return move.dropAction();
    };
    QVERIFY(rowRect("Towers").isValid() && rowRect("USTs").isValid() && rowRect("Floor").isValid());
    QVERIFY(rowRect("⤳ Side").isValid());

    // Floor over Towers' upper half: a line on top of it, and it says so.
    const QPoint top = rowRect("Towers").topLeft() + QPoint(40, 2);
    {
        QScopedPointer<QMimeData> mime(mimeOf(c2, lf));
        QCOMPARE(over(mime.data(), top), Qt::MoveAction);
        QCOMPARE(view.cueLayerDropLine(), rowRect("Towers").top());
        QCOMPARE(hint->text(), QString("Move “Floor” above “Towers”"));
        // Over USTs' lower half: under it.
        over(mime.data(), rowRect("USTs").bottomLeft() + QPoint(40, -2));
        QCOMPARE(view.cueLayerDropLine(), rowRect("USTs").bottom() + 1);
        QCOMPARE(hint->text(), QString("Move “Floor” below “USTs”"));
        QDragLeaveEvent leave;
        QCoreApplication::sendEvent(rows->viewport(), &leave);
        QCOMPARE(view.cueLayerDropLine(), -1);
    }
    dragAndDrop(rows->viewport(), top, mimeOf(c2, lf), hint);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Floor", "Towers", "USTs" }));
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);        // the cue stays open
    QCOMPARE(view.currentId(), c2);
    QCOMPARE(view.cueLayerDropLine(), -1);
    QTRY_VERIFY(rowRect("Floor").top() < rowRect("Towers").top());
    QCOMPARE(st->undoSteps().count(), 1);
    QVERIFY(st->undo());
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Towers", "USTs", "Floor" }));
    QTRY_VERIFY(rowRect("Floor").top() > rowRect("USTs").top());

    // Below everything: last, the one that wins.
    dragAndDrop(rows->viewport(), QPoint(40, rows->viewport()->height() - 1), mimeOf(c2, lt), hint);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "USTs", "Floor", "Towers" }));
    QVERIFY(st->undo());
    QTRY_VERIFY(rowRect("Towers").top() < rowRect("USTs").top());

    // Let go where it was: no step to undo.
    st->clearUndo();
    dragAndDrop(rows->viewport(), top, mimeOf(c2, lt), hint);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Towers", "USTs", "Floor" }));
    QCOMPARE(st->undoSteps().count(), 0);
}

/* The owner, 2026-12-29: "just tried to drag a layer onto a layer .. the
   reordering worked .. but dropping in a layer didn't hilight or combine
   them". On a layer's row, clear of its edges, the row lights up and the two
   merge, in the tree and in the cue page's list, one undo step; by an edge it
   is still the order. A merge that can't be made says why, and moves nothing. */
void ShowTreeView_Test::aLayerDroppedOntoALayerMerges()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    FixtureGroup *floor = group("Floor", 4, 1);
    FixtureGroup *side = group("Side", 5, 1);
    const quint32 full = dimmer(255, "Full");
    const quint32 half = dimmer(127, "Half");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    QVERIFY(st->setTargetLook(c1, groupTarget(side->id()), st->lookForPalette(half)));
    const quint32 lt = st->addLayer(c2, groupTarget(towers->id()));
    const quint32 lu = st->addLayer(c2, groupTarget(usts->id()));
    const quint32 lf = st->addLayer(c2, groupTarget(floor->id()));
    QVERIFY(st->setLayerLook(c2, lt, st->lookForPalette(full)));
    QVERIFY(st->setLayerLook(c2, lu, st->lookForPalette(half)));
    QVERIFY(st->setLayerLook(c2, lf, st->lookForPalette(full)));
    st->clearUndo();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    auto mimeOf = [c2](const QList<quint32> &layers) {
        QMimeData *mime = new QMimeData();
        QByteArray data;
        QDataStream ds(&data, QIODevice::WriteOnly);
        for (quint32 l : layers)
            ds << c2 << l;
        mime->setData(ShowTreeView::layerMimeType(), data);
        return mime;
    };
    auto over = [](QWidget *vp, QMimeData *mime, const QPoint &at, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        QDragEnterEvent enter(dragPos(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(vp, &enter);
        QDragMoveEvent move(dragPos(at), Qt::MoveAction | Qt::CopyAction, mime, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(vp, &move);
        return move.isAccepted() && move.dropAction() != Qt::IgnoreAction;
    };
    auto leave = [](QWidget *vp) {
        QDragLeaveEvent e;
        QCoreApplication::sendEvent(vp, &e);
    };
    auto shot = [&view](const char *name) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!dir.isEmpty())
            view.grab().save(QDir(dir).filePath(QString::fromLatin1(name)));
    };

    // In the tree. Floor over the middle of Towers: that row lights up.
    QVERIFY(view.selectNode(c2));
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        (*it)->setExpanded(true);
    auto treeRow = [&](quint32 layer) { return tree->visualItemRect(rowOf(tree, ShowTreeView::LayerNode, layer, c2)); };
    {
        QScopedPointer<QMimeData> mime(mimeOf({ lf }));
        const QRect r = treeRow(lt);
        QVERIFY(over(tree->viewport(), mime.data(), r.center()));
        QCOMPARE(hint->text(), QString("Merge “Floor” into “Towers”"));
        QCOMPARE(view.dropIndicator().top(), r.top());
        QCOMPARE(view.dropIndicator().height(), r.height());
        shot("merge-tree.png");
        // By its top and bottom edge: a line, and the order.
        QVERIFY(over(tree->viewport(), mime.data(), QPoint(r.center().x(), r.top() + 1)));
        QCOMPARE(hint->text(), QString("Move “Floor” above “Towers”"));
        QVERIFY(view.dropIndicator().height() <= 2);
        QVERIFY(over(tree->viewport(), mime.data(), QPoint(r.center().x(), r.bottom() - 1)));
        QCOMPARE(hint->text(), QString("Move “Floor” below “Towers”"));
        QVERIFY(view.dropIndicator().height() <= 2);
        // ⌥ copies it there, as before.
        QVERIFY(over(tree->viewport(), mime.data(), r.center(), Qt::AltModifier));
        QVERIFY2(hint->text().startsWith("Copy “Floor” into"), qPrintable(hint->text()));

        // USTs is at another level: it can't, and says what they disagree on.
        QVERIFY(!over(tree->viewport(), mime.data(), treeRow(lu).center()));
        QVERIFY(view.dropIndicator().isNull());
        QVERIFY2(hint->text().contains("Full") && hint->text().contains("Half"), qPrintable(hint->text()));
        shot("refused-tree.png");
        // Onto one carried in from cue One: not here.
        QTreeWidgetItem *carried = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
                && (*it)->data(0, ShowTreeView::CueRole).toUInt() == c2)
                carried = *it;
        QVERIFY(carried != nullptr);
        QVERIFY(!over(tree->viewport(), mime.data(), tree->visualItemRect(carried).center()));
        QVERIFY2(hint->text().contains("carried in"), qPrintable(hint->text()));
        leave(tree->viewport());
    }
    // Let go there all the same: nothing moves.
    dragAndDrop(tree->viewport(), treeRow(lu).center(), mimeOf({ lf }), hint);
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Towers", "USTs", "Floor" }));
    QCOMPARE(st->undoSteps().count(), 0);

    // Dropped: one layer where Towers was, selected, one undo step.
    dragAndDrop(tree->viewport(), treeRow(lt).center(), mimeOf({ lf }), hint);
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    QCOMPARE(st->cue(c2)->layers.first().id, lt);
    QCOMPARE(st->cue(c2)->layers.first().target.groups, QList<quint32>({ towers->id(), floor->id() }));
    QCOMPARE(view.currentId(), lt);
    QVERIFY(view.dropIndicator().isNull());
    QVERIFY2(hint->text().startsWith("Merged into one layer"), qPrintable(hint->text()));
    QCOMPARE(st->undoSteps().count(), 1);
    QVERIFY(st->undo());
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Towers", "USTs", "Floor" }));
    st->clearUndo();

    // The cue page's Layers list: the same.
    QVERIFY(view.selectNode(c2));
    QListWidget *rows = view.cueLayerList();
    QVERIFY(clickCueTabOf(&view, rows));
    auto rowAt = [rows](const QString &start) {
        for (int i = 0; i < rows->count(); ++i)
            if (rows->item(i)->text().startsWith(start))
                return i;
        return -1;
    };
    auto rowRect = [&](const QString &start) { return rows->visualItemRect(rows->item(rowAt(start))); };
    QVERIFY(rowAt("Towers") >= 0 && rowAt("USTs") >= 0 && rowAt("Floor") >= 0 && rowAt("⤳ Side") >= 0);
    {
        QScopedPointer<QMimeData> mime(mimeOf({ lf }));
        QVERIFY(over(rows->viewport(), mime.data(), rowRect("Towers").center()));
        QCOMPARE(hint->text(), QString("Merge “Floor” into “Towers”"));
        QCOMPARE(view.cueLayerDropRow(), rowAt("Towers"));
        QCOMPARE(view.cueLayerDropLine(), -1);
        QVERIFY(rows->item(rowAt("Towers"))->background().style() != Qt::NoBrush);
        shot("merge-page.png");
        // An edge: the line, and nothing lit.
        QVERIFY(over(rows->viewport(), mime.data(), rowRect("Towers").topLeft() + QPoint(40, 1)));
        QCOMPARE(view.cueLayerDropRow(), -1);
        QCOMPARE(view.cueLayerDropLine(), rowRect("Towers").top());
        QVERIFY(!over(rows->viewport(), mime.data(), rowRect("USTs").center()));
        QCOMPARE(view.cueLayerDropRow(), -1);
        QCOMPARE(view.cueLayerDropLine(), -1);
        QVERIFY2(hint->text().contains("Full") && hint->text().contains("Half"), qPrintable(hint->text()));
        QVERIFY(!over(rows->viewport(), mime.data(), rowRect("⤳ Side").center()));
        QVERIFY2(hint->text().contains("carried in"), qPrintable(hint->text()));
        leave(rows->viewport());
        QCOMPARE(view.cueLayerDropRow(), -1);
    }
    dragAndDrop(rows->viewport(), rowRect("USTs").center(), mimeOf({ lf }), hint);
    QCOMPARE(st->undoSteps().count(), 0);
    dragAndDrop(rows->viewport(), rowRect("Towers").center(), mimeOf({ lf }), hint);
    QCOMPARE(st->cue(c2)->layers.count(), 2);
    QCOMPARE(st->cue(c2)->layers.first().target.groups, QList<quint32>({ towers->id(), floor->id() }));
    QCOMPARE(view.currentKind(), ShowTreeView::CueNode);        // the cue stays open
    QCOMPARE(view.currentId(), c2);
    QCOMPARE(st->undoSteps().count(), 1);
    QVERIFY(st->undo());
    QCOMPARE(layerTargets(st, c2, this), QStringList({ "Towers", "USTs", "Floor" }));

    // Two at once, once they agree.
    QVERIFY(st->setLayerLook(c2, lu, st->lookForPalette(full)));
    dragAndDrop(tree->viewport(), treeRow(lt).center(), mimeOf({ lu, lf }), hint);
    QCOMPARE(st->cue(c2)->layers.count(), 1);
    QCOMPARE(st->cue(c2)->layers.first().target.groups.count(), 3);
}

/* What a drag will land on lights up (the owner, 2026-12-27: "would be good
   to highlight the target when we get to it .. so we know what's happening"):
   groups, palettes and functions from the Library over a cue's or a layer's
   row in the tree, and a line where dragged cues go. */
void ShowTreeView_Test::aDragLightsUpWhatItLandsOn()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    FixtureGroup *usts = group("USTs", 2, 2);
    const quint32 full = dimmer(255, "Full");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    const quint32 l1 = st->addLayer(c1, groupTarget(towers->id()));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *tree = view.tree();
    tree->expandAll();
    QVERIFY(view.selectNode(c1));
    QVERIFY(view.dropIndicator().isNull());

    QScopedPointer<QMimeData> groups(idsMime(FixtureGroupSource::fixtureGroupMimeType(), { usts->id() }));
    QScopedPointer<QMimeData> same(idsMime(FixtureGroupSource::fixtureGroupMimeType(), { towers->id() }));
    QScopedPointer<QMimeData> level(idsMime(FunctionsTreeWidget::paletteDragMimeType(), { full }));
    auto over = [&](QMimeData *mime, const QPoint &at) {
        QDragEnterEvent enter(dragPos(at), Qt::CopyAction | Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(tree->viewport(), &enter);
        QDragMoveEvent move(dragPos(at), Qt::CopyAction | Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(tree->viewport(), &move);
        return move.isAccepted();
    };
    auto rect = [&](ShowTreeView::NodeKind kind, quint32 id, quint32 cue = ShowTree::invalidId()) {
        QTreeWidgetItem *item = kind == ShowTreeView::CueNode ? rowOf(tree, id) : rowOf(tree, kind, id, cue);
        const QRect r = tree->visualItemRect(item);
        return QRect(0, r.top(), tree->viewport()->width(), r.height());
    };
    const QRect cue2 = rect(ShowTreeView::CueNode, c2), layer = rect(ShowTreeView::LayerNode, l1, c1);

    // A group over a cue: its row, and it is seen.
    const QImage plain = tree->viewport()->grab().toImage();
    QVERIFY(over(groups.data(), cue2.center()));
    QCOMPARE(view.dropIndicator(), cue2);
    const QImage lit = tree->viewport()->grab().toImage();
    const QPoint inside(cue2.right() - 20, cue2.center().y()), above(cue2.right() - 20, layer.center().y());
    QVERIFY(lit.pixel(inside) != plain.pixel(inside));
    QCOMPARE(lit.pixel(above), plain.pixel(above));
    // ... over a layer: that one; a palette the same.
    QVERIFY(over(groups.data(), layer.center()));
    QCOMPARE(view.dropIndicator(), layer);
    QVERIFY(over(level.data(), layer.center()));
    QCOMPARE(view.dropIndicator(), layer);
    // Refused (it is in that layer already): nothing lights up.
    QVERIFY(!over(same.data(), layer.center()));
    QVERIFY(view.dropIndicator().isNull());
    // Below the last row it goes to the selected cue: that row.
    QVERIFY(over(groups.data(), QPoint(40, tree->viewport()->height() - 4)));
    QCOMPARE(view.dropIndicator(), rect(ShowTreeView::CueNode, c1));
    // Gone: nothing.
    QDragLeaveEvent leave;
    QCoreApplication::sendEvent(tree->viewport(), &leave);
    QVERIFY(view.dropIndicator().isNull());
    QCOMPARE(tree->viewport()->grab().toImage(), plain);

    // A cue dragged: a line where it goes, under all that is under the cue.
    QScopedPointer<QMimeData> cue(idsMime(ShowTreeView::cueMimeType(), { c2 }));
    const QRect cue1 = rect(ShowTreeView::CueNode, c1);
    QVERIFY(over(cue.data(), QPoint(cue1.center().x(), cue1.top() + 1)));
    QVERIFY(view.dropIndicator().height() <= 2);
    QCOMPARE(view.dropIndicator().top(), cue1.top());
    QScopedPointer<QMimeData> first(idsMime(ShowTreeView::cueMimeType(), { c1 }));
    QVERIFY(over(first.data(), QPoint(cue2.center().x(), cue2.bottom() - 1)));
    QVERIFY(view.dropIndicator().height() <= 2);
    QVERIFY(view.dropIndicator().top() > cue2.bottom());
}

/* Blocking off for the show (View ▸ Workspace ▸ Custom…; the owner,
   2026-12-27: "if someone doesn't need it it doesn't need to appear"): the
   cue page's row, the right-click's Blocking, the tree's badge and the
   Library's folder are away. A cue that has one keeps it, and on again it is
   all back. */
void ShowTreeView_Test::blockingOffIsAwayButStillPlays()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 apron = m_doc->monitorProperties()->addBlockingSet("Apron number");
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    st->addCue(list, 0, "Two");
    QVERIFY(st->setCuesBlocking({ c1 }, apron));
    st->clearUndo();
    ShowFeatures *sf = ShowFeatures::instance();
    sf->reset();
    auto back = qScopeGuard([sf]() { sf->reset(); });

    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));
    QTreeWidget *tree = view.tree();
    auto menuTexts = [&]() {
        QStringList texts;
        ModalCloser closer([&](QWidget *w) {
            QMenu *m = qobject_cast<QMenu *>(w);
            if (m == nullptr)
                return false;
            for (const QMenu *sub : QList<QMenu *>({ m }) + m->findChildren<QMenu *>())
                for (QAction *a : sub->actions())
                    texts << a->text();
            m->close();
            return true;
        });
        QMetaObject::invokeMethod(&view, "slotTreeContextMenu",
                                  Q_ARG(QPoint, tree->visualItemRect(cueRow(tree, c1)).center()));
        return texts;
    };
    QWidget *row = view.findChild<QWidget *>("stCueAreaBlocking");
    QVERIFY(row != nullptr);
    auto shown = [&]() {
        QStringList out;
        if (row->isVisibleTo(&view))
            out << "row";
        if (view.cueRowLabel(row)->isVisibleTo(&view))
            out << "heading";
        if (cueRow(tree, c1)->text(ShowTreeView::FlagsCol).contains("blocking"))
            out << "badge";
        if (libraryItem(view.library(), "Blocking") != nullptr)
            out << "folder";
        if (!menuTexts().filter("Blocking").isEmpty())
            out << "menu";
        return out;
    };
    const QStringList all = { "row", "heading", "badge", "folder", "menu" };
    QTRY_COMPARE(shown(), all);

    sf->setOn(ShowFeatures::Blocking, false);
    QTRY_COMPARE(shown(), QStringList());
    // Hidden, never stopped: the cue has its set, and nothing was edited.
    QCOMPARE(st->cueOwnBlocking(c1), apron);
    QCOMPARE(st->cueBlocking(st->cueList(list)->cues.at(1).id), apron);
    QVERIFY(st->undoSteps().isEmpty());
    // Another cue and back, and at Advanced: still away.
    QVERIFY(view.selectNode(st->cueList(list)->cues.at(1).id));
    QVERIFY(view.selectNode(c1));
    QCOMPARE(shown(), QStringList());
    // Typed: it says where to turn it on, and changes nothing.
    QVERIFY(!view.runCommand("blocking default"));
    QVERIFY2(view.commandMessage().contains(QStringLiteral("Workspace ▸ Custom…")), qPrintable(view.commandMessage()));
    QCOMPARE(st->cueOwnBlocking(c1), apron);

    sf->setOn(ShowFeatures::Blocking, true);
    QTRY_COMPARE(shown(), all);
    QVERIFY2(view.runCommand("blocking default"), qPrintable(view.commandMessage()));
    QCOMPARE(st->cueOwnBlocking(c1), MonitorProperties::defaultBlocking());
}

/* The bar over the cue and layer pages: its buttons, on a line of their own
   when the window is narrow, start at the left edge under EDITING (the owner,
   2026-12-27: "why are the buttons at the top right justified .. seems off"). */
void ShowTreeView_Test::theBarsButtonsStartAtTheLeftOnALineOfTheirOwn()
{
    FixtureGroup *towers = group("Towers", 0, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "Main", ListMode::Tracking);
    const quint32 c = st->addCue(list, -1, "The Second Verse, Everybody on the Steps");
    const quint32 l = st->addLayer(c, groupTarget(towers->id()));
    ShowTreeView view(nullptr, m_doc);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    int wrapped = 0;
    for (const bool layer : { false, true })
    {
        QVERIFY(layer ? view.selectNode(l, c) : view.selectNode(c));
        const QString id = layer ? "stLayer" : "stCue";
        QWidget *bar = view.contextBar(id);
        QVERIFY(bar != nullptr);
        QWidget *editing = bar->findChild<QWidget *>(id + "Editing");
        QVERIFY(editing != nullptr);
        for (int width : { 1000, 1100, 1280, 1500, 1900 })
        {
            view.resize(width, 800);
            QTest::qWait(40);
            const QPoint origin = editing->mapTo(bar, QPoint(0, 0));
            // Each line that has a button, below the first: where it starts,
            // with the button or the word before it (PREVIEW).
            QMap<int, int> leftOf;
            QSet<int> lines;
            for (QWidget *w : bar->findChildren<QWidget *>())
            {
                const bool button = qobject_cast<QAbstractButton *>(w) != nullptr;
                if (!w->isVisible() || (!button && qobject_cast<QLabel *>(w) == nullptr))
                    continue;
                const QPoint at = w->mapTo(bar, QPoint(0, 0));
                const int line = (at.y() + w->height() / 2 - origin.y()) / 26;
                leftOf[line] = qMin(leftOf.value(line, bar->width()), at.x());
                if (button)
                    lines << line;
            }
            for (auto it = leftOf.cbegin(); it != leftOf.cend(); ++it)
            {
                if (it.key() < 1 || !lines.contains(it.key()))
                    continue;
                ++wrapped;
                QVERIFY2(it.value() <= origin.x() + 4,
                         qPrintable(QString("%1 at %2 px: a line of buttons starts at %3 of %4")
                                        .arg(id).arg(width).arg(it.value()).arg(bar->width())));
            }
        }
    }
    QVERIFY2(wrapped >= 2, "no size wrapped the buttons: nothing was looked at");
}

/* Bench walk XB14 (12-20, next a42408ab4): a board's ▶ onto a layer carried
   into the cue opened nothing (the handler looked for the cue's own layer),
   and with that row selected the board read no layer open ("open a layer
   first"). Opened from the board it is selected under its cue and read
   back as the layer the board lists. */
void ShowTreeView_Test::aBoardOpensALayerCarriedIntoTheCue()
{
    FixtureGroup *towers = group("Towers", 0, 1);
    FixtureGroup *podium = group("Podium", 1, 1);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    const quint32 c2 = st->addCue(list, 0, "Two");
    Target washes;
    washes.groups << towers->id();
    const quint32 carried = st->addLayer(c1, washes);
    QVERIFY(st->setLayerLook(c1, carried, st->lookForPalette(dimmer(200, "Washes"))));
    Target pod;
    pod.groups << podium->id();
    const quint32 own = st->addLayer(c2, pod);
    QVERIFY(st->setLayerLook(c2, own, st->lookForPalette(dimmer(100, "Podium"))));

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // The cue's own layer, as before.
    QVERIFY(view.openLayerForBoard(c2, own));
    QCOMPARE(view.currentKind(), ShowTreeView::LayerNode);
    QCOMPARE(view.boardOpenLayer(), own);
    // The layer carried in from One: selected under Two, read back by its id.
    QVERIFY(view.openLayerForBoard(c2, carried));
    QCOMPARE(view.currentKind(), ShowTreeView::TrackedLayerNode);
    QCOMPARE(view.boardOpenLayer(), carried);
    QCOMPARE(view.tree()->currentItem()->data(0, ShowTreeView::CueRole).toUInt(), c2);
    // The cue itself selected: no layer open.
    QVERIFY(view.selectNode(c2));
    QCOMPARE(view.boardOpenLayer(), ShowTree::invalidId());
}


/* G2 Step Between: two colour palettes selected in the Library, right-click
   Step Between, and the layer selected in the tree steps between them (a
   one-off Palette Steps effect, the colours its own, one undo step). A
   second colour dropped on a layer with one offers the same. The effect's
   Tune settings (Fade, Order, Direction) wait under More Effect Settings at
   Standard, counted when set; Advanced shows them. */
void ShowTreeView_Test::stepBetweenFromTheLibraryAndTheDropOffer()
{
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    FixtureGroup *pars = group("Pars", 0, 2);
    const quint32 red = colour(Qt::red, "Red");
    const quint32 blue = colour(Qt::blue, "Blue");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << pars->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowLevel::instance()->setLevel(ShowLevel::Standard);
    auto restore = qScopeGuard([]() {
        MoreFold::setSessionOpen(QStringLiteral("effectTune"), false);
        ShowLevel::instance()->setLevel(ShowLevel::Standard);
    });
    ShowTreeView view(nullptr, m_doc);
    view.resize(1280, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));
    st->clearUndo();

    // The Library: both selected, Step Between on the menu, chosen.
    QMetaObject::invokeMethod(&view, "reloadLibrary");
    QTreeWidgetItem *r1 = rowOf(view.library(), ShowTreeView::LibPalette, red);
    QTreeWidgetItem *r2 = rowOf(view.library(), ShowTreeView::LibPalette, blue);
    QVERIFY(r1 != nullptr && r2 != nullptr);
    view.library()->setCurrentItem(r1);
    r1->setSelected(true);
    r2->setSelected(true);
    QAction *step = nullptr;
    QMenu menu;
    view.fillLibraryMenu(&menu, r1);
    for (QAction *a : menu.findChildren<QAction *>())
        if (a->objectName() == QLatin1String("stStepBetween"))
            step = a;
    QVERIFY2(step != nullptr, "no Step Between for two colour palettes");
    step->trigger();
    const QString key = effectKey(QStringLiteral("Color"));
    const Look *fx = st->cue(c1)->layer(l1)->look(key);
    QVERIFY(fx != nullptr && fx->palettes.count() == 1);
    QCOMPARE(fx->own, QList<quint32>({ red, blue }));
    QVERIFY(m_doc->palette(fx->palettes.first())->scriptPath().endsWith("palette-steps.js"));
    QCOMPARE(st->undoSteps().count(), 1);

    // One colour selected: no Step Between.
    r2->setSelected(false);
    {
        QMenu one;
        view.fillLibraryMenu(&one, r1);
        for (QAction *a : one.findChildren<QAction *>())
            QVERIFY(a->objectName() != QLatin1String("stStepBetween"));
    }

    // The layer page: How, Step Time, Spread shown; the Tune ones folded.
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QToolButton *fold = view.findChild<QToolButton *>(QString("stEffectMore:%1").arg(key));
    QVERIFY2(fold != nullptr, "no More Effect Settings fold at Standard");
    QCOMPARE(fold->text(), QStringLiteral("More Effect Settings ▸"));
    QVERIFY(view.findChild<QComboBox *>(QString("stLive:%1/how").arg(key)) != nullptr);
    QVERIFY(view.findChild<QWidget *>(QString("stLive:%1/stepTime").arg(key)) != nullptr);
    QVERIFY(view.findChild<QComboBox *>(QString("stLive:%1/order").arg(key)) == nullptr);
    // A Tune setting set: counted on the closed fold.
    QVERIFY(view.setEffectParam(c1, l1, key, "order", 1));
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    fold = view.findChild<QToolButton *>(QString("stEffectMore:%1").arg(key));
    QVERIFY(fold != nullptr);
    QCOMPARE(fold->text(), QStringLiteral("More Effect Settings (1) ▸"));
    // Opened: the Tune rows are there, and stay open for the session.
    fold->click();
    QTRY_VERIFY(view.findChild<QComboBox *>(QString("stLive:%1/order").arg(key)) != nullptr);
    QVERIFY(MoreFold::sessionOpen(QStringLiteral("effectTune")));
    // Advanced: no fold, every row.
    MoreFold::setSessionOpen(QStringLiteral("effectTune"), false);
    ShowLevel::instance()->setLevel(ShowLevel::Advanced);
    QVERIFY(view.selectNode(l1, c1));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(view.findChild<QToolButton *>(QString("stEffectMore:%1").arg(key)) == nullptr);
    QVERIFY(view.findChild<QComboBox *>(QString("stLive:%1/order").arg(key)) != nullptr);

    // The drop offer: Red on a layer, then Blue -- offered, and taken.
    const quint32 c2 = st->addCue(list, -1, "Two");
    const quint32 l2 = st->addLayer(c2, t);
    QVERIFY(view.dropPalettes(c2, l2, { red }));
    QVERIFY(view.stepOffer().isEmpty());
    QScopedPointer<QMimeData> mime(idsMime(FunctionsTreeWidget::paletteDragMimeType(), { blue }));
    QVERIFY(view.dropMime(c2, l2, mime.data()));
    QCOMPARE(view.stepOffer(), QList<quint32>({ red, blue }));
    QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr && hint->text().contains("step:offer"));
    QVERIFY(view.takeStepOffer());
    fx = st->cue(c2)->layer(l2)->look(key);
    QVERIFY(fx != nullptr);
    QCOMPARE(fx->own, QList<quint32>({ red, blue }));
    QVERIFY(view.stepOffer().isEmpty());
    QVERIFY(!view.takeStepOffer());                     // once
}
