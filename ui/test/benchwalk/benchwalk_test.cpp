/*
  Q Light Controller Plus - Test Unit
  benchwalk_test.cpp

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
#include <QContextMenuEvent>
#include <QTemporaryDir>
#include <QApplication>
#include <QToolButton>
#include <QPushButton>
#include <QTreeWidget>
#include <QTabWidget>
#include <QLineEdit>
#include <QMenuBar>
#include <QTabBar>
#include <QLabel>
#include <QMutex>
#include <QTimer>
#include <QMenu>
#include <QFile>
#include <QDir>
#include <QtTest>
#include <memory>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "showtreeview.h"
#include "workbench.h"
#undef protected
#undef private

#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "inputoutputmap.h"
#include "fixturegroup.h"
#include "showcontrol.h"
#include "qlcpalette.h"
#include "universe.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

#include "benchwalk_test.h"

using namespace ShowTree;

namespace
{

const uchar kWash = 230;            // Wash-Red's level on each wash dimmer
const uchar kSpecial = 150;         // what cue 0.0.3 Announcer puts on the special
const int kWashes = 4;              // the wash dimmers: addresses 0-3

/* Every frame the universe builds, as the output thread builds it: a dip
   that is put right a frame later is still seen. */
struct FrameWatch
{
    struct State
    {
        QMutex lock;
        QList<QByteArray> frames;
    };
    std::shared_ptr<State> state = std::make_shared<State>();
    QMetaObject::Connection conn;

    explicit FrameWatch(Universe *u)
    {
        std::shared_ptr<State> s = state;
        conn = QObject::connect(u, &Universe::universeWritten, u, [s](quint32, const QByteArray &data) {
            QMutexLocker l(&s->lock);
            s->frames << data.left(16);
        }, Qt::DirectConnection);
    }
    ~FrameWatch() { QObject::disconnect(conn); }

    /** The first frame with a wash channel under @a level, said; empty: none. */
    QString dips(uchar level, int *seen = nullptr)
    {
        QMutexLocker l(&state->lock);
        if (seen != nullptr)
            *seen = state->frames.size();
        bool on = false;
        for (int f = 0; f < state->frames.size(); ++f)
        {
            const QByteArray &d = state->frames.at(f);
            if (!on)
            {
                on = d.size() >= kWashes;
                for (int c = 0; c < kWashes && on; ++c)
                    on = uchar(d.at(c)) >= level;
                continue;
            }
            for (int c = 0; c < kWashes; ++c)
                if (c >= d.size() || uchar(d.at(c)) < level)
                {
                    QStringList v;
                    for (int i = 0; i < qMin(int(d.size()), 9); ++i)
                        v << QString::number(uchar(d.at(i)));
                    return QString("frame %1 of %2: %3").arg(f + 1).arg(state->frames.size()).arg(v.join(','));
                }
        }
        return on ? QString() : QString("never all on, in %1 frames").arg(state->frames.size());
    }
};

/* What the functions put on the first channels, as the last whole frame
   left them (appviews' outputAt(): preGMValues() is copied under the
   frame lock). */
QList<int> stage(Doc *doc)
{
    QList<int> out;
    const QList<Universe *> unis = doc->inputOutputMap()->universes();
    if (unis.isEmpty())
        return out;
    const QByteArray frame = unis.first()->preGMValues();
    for (int i = 0; i < 9 && i < frame.size(); ++i)
        out << int(uchar(frame.at(i)));
    return out;
}

bool washOn(Doc *doc)
{
    const QList<int> s = stage(doc);
    for (int c = 0; c < kWashes; ++c)
        if (c >= s.size() || s.at(c) != kWash)
            return false;
    return true;
}

QString numbers(const QList<int> &l)
{
    QStringList v;
    for (int i : l)
        v << QString::number(i);
    return v.join(',');
}

QString plain(QString text)
{
    return text.remove(QLatin1Char('&'));
}

/* The walk's pictures and notes: d10-NN-what.png after each step into
   QLC_SHOT_DIR, and d10-notes.txt -- each thing the page says, and what
   the screen showed. Nothing is saved without QLC_SHOT_DIR. */
struct Walk
{
    App *app;
    QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    int n = 0;
    QStringList notes;
    QStringList differ;

    explicit Walk(App *a) : app(a)
    {
        if (!dir.isEmpty())
            QDir().mkpath(dir);
    }
    void shot(const QString &what, QWidget *w = nullptr)
    {
        QCoreApplication::processEvents();
        ++n;
        if (dir.isEmpty())
            return;
        QWidget *of = w == nullptr ? static_cast<QWidget *>(app) : w;
        of->grab().save(QDir(dir).filePath(QString("d10-%1-%2.png").arg(n, 2, 10, QLatin1Char('0')).arg(what)));
    }
    /** Step @a step: what the page says, and whether the screen agreed.
     *  True when that is as @a expected (false: a known difference). */
    bool see(int step, bool same, const QString &page, const QString &screen, bool expected = true)
    {
        const QString line = QString("step %1 %2 | page: %3 | screen: %4")
                                 .arg(step).arg(same ? "same  " : "DIFFER", page, screen);
        notes << line;
        if (!same)
            differ << line;
        qInfo().noquote() << line;
        return same == expected;
    }
    void write()
    {
        if (dir.isEmpty())
            return;
        QFile f(QDir(dir).filePath("d10-notes.txt"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write((notes.join('\n') + '\n').toUtf8());
    }
};

/* Each thing the page says, checked: as it says, or (last argument false)
   a difference known and reported, so the walk still fails if it changes. */
#define SEE(...) QVERIFY2(walk.see(__VA_ARGS__), qPrintable(walk.notes.last()))

QString tabLabel(QTabWidget *tabs, int i)
{
    return i < 0 ? QString() : tabs->tabBar()->tabData(i).toString();
}

QStringList tabLabels(QTabWidget *tabs)
{
    QStringList out;
    for (int i = 0; i < tabs->count(); ++i)
        out << tabLabel(tabs, i);
    return out;
}

/** The tab labelled @a label clicked on the tab bar with the mouse. */
bool clickTab(QTabWidget *tabs, const QString &label)
{
    for (int i = 0; i < tabs->count(); ++i)
        if (tabLabel(tabs, i) == label)
        {
            QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(i).center());
            QCoreApplication::processEvents();
            return tabLabel(tabs, tabs->currentIndex()) == label;
        }
    return false;
}

QPoint at(QWidget *w, QWidget *in)
{
    return w->mapTo(in, QPoint(0, 0));
}

/* A dialog nobody on the walk was told about: said, pictured, closed (a
   modal with nobody to answer would hang the test). */
struct DialogWatch
{
    QTimer timer;
    QStringList seen;
    bool loading = false;
    bool opening = false;       //!< the show is being opened
    Walk *walk;

    explicit DialogWatch(Walk *w) : walk(w)
    {
        timer.setInterval(100);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m == nullptr)
                return;
            QStringList text;
            for (QLabel *l : m->findChildren<QLabel *>())
                if (!l->text().isEmpty())
                    text << l->text();
            const QString said = QString("%1: %2").arg(m->windowTitle(), text.join(" / "));
            // Opening a show says how far it is while it loads ("Loading
            // workspace", "Building views"): it goes by itself.
            if (opening)
            {
                if (!loading)
                    walk->shot("loading", m);
                loading = true;
                return;
            }
            seen << said;
            walk->shot("unexpected-dialog", m);
            m->close();
        });
        timer.start();
    }
};

}

void BenchWalk_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
}

void BenchWalk_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void BenchWalk_Test::d10RecordAsACueFromTheLibraryInOperate()
{
    Walk walk(m_app);
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    QVERIFY(tabs != nullptr);
    auto front = [tabs]() { return tabLabel(tabs, tabs->currentIndex()); };

    /* The show, as CoupDeGras-0.2 has it where the step goes: a few wash
       dimmers and a special; Wash-Red in Washes; Production Show with
       0.0.1 Setup, 0.0.2 Preshow, 0.0.3 Announcer (the special up). */
    m_app->clearDocument();
    Doc *doc = m_app->doc();
    QList<quint32> washes;
    for (int i = 0; i < kWashes; ++i)
    {
        Fixture *fx = new Fixture(doc);
        fx->setName(QString("Wash %1").arg(i + 1));
        fx->setUniverse(0);
        fx->setAddress(quint32(i));
        fx->setChannels(1);
        QVERIFY(doc->addFixture(fx));
        washes << fx->id();
    }
    Fixture *special = new Fixture(doc);
    special->setName("Announcer Special");
    special->setUniverse(0);
    special->setAddress(8);
    special->setChannels(1);
    QVERIFY(doc->addFixture(special));

    Scene *washRed = new Scene(doc);
    washRed->setName("Wash-Red");
    washRed->setPath("Washes");
    for (quint32 id : washes)
        washRed->setValue(id, 0, kWash);
    QVERIFY(doc->addFunction(washRed));
    Scene *washBlue = new Scene(doc);
    washBlue->setName("Wash-Blue");
    washBlue->setPath("Washes");
    for (quint32 id : washes)
        washBlue->setValue(id, 0, 90);
    QVERIFY(doc->addFunction(washBlue));

    FixtureGroup *specials = new FixtureGroup(doc);
    specials->setName("Specials");
    doc->addFixtureGroup(specials);
    specials->assignFixture(special->id());
    QLCPalette *up = new QLCPalette(QLCPalette::Dimmer, doc);
    up->setName("Special Up");
    up->setValue(int(kSpecial));
    doc->addPalette(up);

    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("CoupDeGras", Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(prod, "Production Show", ListMode::Tracking);
    QList<quint32> cues;
    const QStringList names = { "Setup", "Preshow", "Announcer" };
    for (int i = 0; i < names.size(); ++i)
    {
        cues << st->addCue(list, i - 1, names.at(i));
        Cue c = *st->cue(cues.last());
        const QString number = QString("0.0.%1").arg(i + 1);
        if (c.number != number)
        {
            c.number = number;
            QString why;
            QVERIFY2(st->setCue(c, &why), qPrintable(why));
        }
    }
    const quint32 announcer = cues.at(2);
    Target t;
    t.groups << specials->id();
    const quint32 layer = st->addLayer(announcer, t);
    QVERIFY(st->setLayerLook(announcer, layer, st->lookForPalette(up->id())));
    st->clearUndo();
    for (int i = 0; i < 3; ++i)
        QCOMPARE(st->cueNumber(*st->cueList(list), i), QString("0.0.%1").arg(i + 1));
    doc->showControl()->setMainCueList(st->cueList(list)->chaser);

    // Saved in the Everything view, as the real one is.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = tmp.filePath("CoupDeGras-bench.qxw");
    m_app->setWorkspaceView(App::EverythingView);
    QCOMPARE(m_app->saveXML(path), QFile::NoError);
    m_app->clearDocument();
    QCOMPARE(m_app->workspaceView(), App::ConsoleView);     // a new show
    doc = m_app->doc();

    /* ---- 1. Open the show: the Everything view, with a Build tab ---- */
    // File ▸ Open Recent ▸ the show: the app's own open path.
    m_app->updateFileOpenMenu(path);
    QAction *recent = nullptr;
    for (QAction *a : m_app->m_fileOpenMenu->actions())
        if (a->text() == path)
            recent = a;
    QVERIFY2(recent != nullptr, "the show is not in File ▸ Open Recent");
    dialogs.opening = true;
    recent->trigger();
    dialogs.opening = false;
    QTRY_VERIFY(doc->showTree()->cueList(list) != nullptr);
    st = doc->showTree();
    Scene *wr = nullptr;
    for (Function *f : doc->functions())
        if (f->name() == "Wash-Red")
            wr = qobject_cast<Scene *>(f);
    QVERIFY(wr != nullptr);
    SEE(1, wr->path().endsWith("Washes"), "(the scene Wash-Red in the folder Washes)", "its folder: " + wr->path());
    SEE(1, m_app->workspaceView() == App::EverythingView && tabLabels(tabs).contains("Build"),
             "saved in the Everything view, which has a Build tab",
             QString("view %1, tabs %2, in front: %3")
                 .arg(int(m_app->workspaceView())).arg(tabLabels(tabs).join(", "), front()));
    walk.shot("opened-everything");

    /* ---- 2. View ▸ Workspace ▸ qlcconsole: the Build tab goes ---- */
    QAction *toConsole = m_app->menuBar()->findChild<QAction *>("viewWorkspaceConsole");
    QVERIFY(toConsole != nullptr);
    QString where;
    for (QObject *o : toConsole->associatedObjects())
        if (QMenu *m = qobject_cast<QMenu *>(o))
        {
            where = plain(m->title());
            for (QObject *p : m->menuAction()->associatedObjects())
                if (QMenu *pm = qobject_cast<QMenu *>(p))
                    where = plain(pm->title()) + " ▸ " + where;
        }
    SEE(2, where == "View ▸ Workspace" && plain(toConsole->text()) == "qlcconsole",
             "View ▸ Workspace ▸ qlcconsole", where + " ▸ " + plain(toConsole->text()));
    toConsole->trigger();
    QCoreApplication::processEvents();
    SEE(2, m_app->workspaceView() == App::ConsoleView && !tabLabels(tabs).contains("Build"),
             "the Build tab goes away",
             QString("tabs %1, in front: %2").arg(tabLabels(tabs).join(", "), front()));
    walk.shot("view-qlcconsole");

    /* ---- 3. The Show Tree tab: click cue 0.0.3 Announcer in Production Show ---- */
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    // The page does not say to click the Show Tree tab: Connections, where
    // the show was saved, is still in front after step 2.
    SEE(3, front() == "Show Tree", "in the Show Tree tab (not said how to get there)",
        QString("%1 is in front after step 2: the Show Tree tab clicked").arg(front()), false);
    QCOMPARE(front(), QString("Connections"));
    QVERIFY(clickTab(tabs, "Show Tree"));
    QTreeWidget *tree = view->tree();
    QTreeWidgetItem *cueRow = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == announcer)
            cueRow = *it;
    QVERIFY2(cueRow != nullptr, "no row for 0.0.3 Announcer in the tree");
    QStringList up_;
    for (QTreeWidgetItem *p = cueRow->parent(); p != nullptr; p = p->parent())
        up_.prepend(p->text(0));
    SEE(3, cueRow->text(0).contains("0.0.3") && cueRow->text(0).contains("Announcer")
                    && up_.join(" ▸ ").contains("Production Show"),
             "the cue 0.0.3 Announcer in the cue list Production Show",
             QString("row \"%1\" under %2").arg(cueRow->text(0), up_.join(" ▸ ")));
    if (cueRow->parent() != nullptr)
        cueRow->parent()->setExpanded(true);
    tree->scrollToItem(cueRow);
    QCoreApplication::processEvents();
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(cueRow).center());
    QTRY_COMPARE(view->currentCueId(), announcer);
    walk.shot("announcer-selected");

    /* ---- 4. Operate with the Design/Operate button at the top right ---- */
    QToolButton *mode = m_app->findChild<QToolButton *>("modeToggle");
    QVERIFY(mode != nullptr && mode->isVisible());
    const QPoint modeAt = at(mode, m_app);
    SEE(4, modeAt.x() > m_app->width() / 2 && modeAt.y() < 120,
             "the Design/Operate button at the top right",
             QString("\"%1\" at %2,%3 of a %4x%5 window").arg(plain(mode->text())).arg(modeAt.x()).arg(modeAt.y())
                 .arg(m_app->width()).arg(m_app->height()));
    QTest::mouseClick(mode, Qt::LeftButton);
    QCoreApplication::processEvents();
    // Before the House Opens, when the show still offers it first.
    QPushButton *goOperate = nullptr;
    for (QWidget *w : QApplication::allWidgets())
        if (w->objectName() == "preshowGoOperate" && w->isVisible())
            goOperate = qobject_cast<QPushButton *>(w);
    // Not on the page: a show that has not turned it off offers Before
    // the House Opens first; its Go to Operate goes on.
    SEE(4, goOperate == nullptr, "Operate: the app goes to Operate",
        "Before the House Opens comes up first; its Go to Operate pressed", false);
    QVERIFY(doc->mode() == Doc::Design);
    walk.shot("before-the-house-opens", goOperate->window());
    QTest::mouseClick(goOperate, Qt::LeftButton);
    QTRY_COMPARE(doc->mode(), Doc::Operate);
    QCoreApplication::processEvents();
    SEE(4, front() == "Run", "the app jumps to the Run tab", QString("%1 is in front").arg(front()));
    walk.shot("operate-run-tab");
    QVERIFY(clickTab(tabs, "Show Tree"));
    SEE(4, view->currentCueId() == announcer, "(the Show Tree tab clicked again: Announcer still selected)",
             view->currentCueId() == announcer ? QString("0.0.3 Announcer still selected")
                                               : QString("selected: %1").arg(view->currentCueId()));
    walk.shot("operate-show-tree");

    /* ---- 5. Filter the Library: Wash-Red; right-click ▸ Open in Workbench ---- */
    QLineEdit *filter = view->findChild<QLineEdit *>("stLibraryFilter");
    QVERIFY(filter != nullptr && filter->isVisible());
    const QPoint filterAt = at(filter, m_app);
    SEE(5, filter->placeholderText() == "Filter the Library" && filterAt.x() < m_app->width() / 3,
             "the box \"Filter the Library\" at the top left",
             QString("\"%1\" at %2,%3").arg(filter->placeholderText()).arg(filterAt.x()).arg(filterAt.y()));
    QTest::mouseClick(filter, Qt::LeftButton);
    QTest::keyClicks(filter, "Wash-Red");
    QCOMPARE(filter->text(), QString("Wash-Red"));
    QTreeWidget *lib = view->library();
    QTreeWidgetItem *row = nullptr;
    auto findRow = [&]() {
        row = nullptr;
        for (QTreeWidgetItemIterator it(lib); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibFunction
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == wr->id() && !(*it)->isHidden())
                row = *it;
        return row != nullptr;
    };
    QTRY_VERIFY(findRow());
    QStringList shown, rowPath;
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
    {
        bool hidden = false;
        for (QTreeWidgetItem *p = *it; p != nullptr && !hidden; p = p->parent())
            hidden = p->isHidden();
        if (!hidden && (*it)->childCount() == 0)
            shown << (*it)->text(0);
    }
    for (QTreeWidgetItem *p = row->parent(); p != nullptr; p = p->parent())
        rowPath.prepend(p->text(0));
    SEE(5, rowPath.join(" ▸ ") == "All ▸ Functions", "the scene Wash-Red under All ▸ Functions",
             QString("\"%1\" under %2; the rows the filter leaves: %3")
                 .arg(row->text(0), rowPath.join(" ▸ "), shown.join(", ")));
    for (QTreeWidgetItem *p = row->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    lib->scrollToItem(row);
    QCoreApplication::processEvents();
    walk.shot("library-filtered");

    // The right-click, as a hand does it: the menu the Library builds, and
    // Open in Workbench, found by its words, clicked.
    QStringList offered;
    bool chosen = false;
    QTimer driver;
    driver.setInterval(20);
    connect(&driver, &QTimer::timeout, this, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        driver.stop();
        QAction *open = nullptr;
        for (QAction *a : menu->actions())
        {
            if (a->isSeparator())
                continue;
            offered << plain(a->text());
            if (plain(a->text()) == "Open in Workbench")
                open = a;
        }
        walk.shot("library-menu", menu);
        if (open == nullptr || !open->isEnabled())
        {
            menu->close();
            return;
        }
        QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(open).center());
        chosen = true;
    });
    driver.start();
    QWidget *vp = lib->viewport();
    const QPoint rc = lib->visualItemRect(row).center();
    QTest::mousePress(vp, Qt::RightButton, Qt::NoModifier, rc);
    QContextMenuEvent ev(QContextMenuEvent::Mouse, rc, vp->mapToGlobal(rc));
    QApplication::sendEvent(vp, &ev);
    QTest::mouseRelease(vp, Qt::RightButton, Qt::NoModifier, rc);
    driver.stop();
    QVERIFY2(chosen, qPrintable("no Open in Workbench on the menu: " + offered.join(" | ")));
    SEE(5, true, "right-click ▸ Open in Workbench", "the menu: " + offered.join(" | "));

    /* ---- 6. Wash-Red docked right of the cue list, "↩ Show Tree" above ---- */
    Workbench *bench = nullptr;
    QTRY_VERIFY((bench = view->dockedWorkbench()) != nullptr && bench->loadedFunction() == wr->id());
    QCoreApplication::processEvents();
    QLabel *title = bench->findChild<QLabel *>("workbenchTitle");
    QToolButton *back = bench->findChild<QToolButton *>("workbenchBack");
    QVERIFY(title != nullptr && back != nullptr);
    SEE(6, title->text() == "Wash-Red" && title->font().pointSizeF() > QApplication::font().pointSizeF(),
             "Wash-Red in large letters", QString("title \"%1\", %2 pt").arg(title->text()).arg(title->font().pointSizeF()));
    SEE(6, back->isVisible() && back->text() == "↩ Show Tree" && at(back, bench).y() < at(title, bench).y(),
             "a \"↩ Show Tree\" button above it",
             QString("\"%1\"%2, %3 the title").arg(back->text(), back->isVisible() ? "" : " (hidden)",
                                                   at(back, bench).y() < at(title, bench).y() ? "above" : "not above"));
    const int treeRight = at(tree, m_app).x() + tree->width();
    SEE(6, tree->isVisible() && at(bench, m_app).x() >= treeRight - 2,
             "the scene opens to the right of the cue list",
             QString("cue list %1 (x %2-%3), Workbench from x %4").arg(tree->isVisible() ? "in view" : "hidden")
                 .arg(at(tree, m_app).x()).arg(treeRight).arg(at(bench, m_app).x()));
    SEE(6, front() == "Show Tree", "(still the Show Tree tab)", QString("%1 is in front").arg(front()));
    walk.shot("wash-red-docked");

    /* ---- 7. Play Live: Back to Blind, the wash on ---- */
    QToolButton *play = bench->findChild<QToolButton *>("workbenchPlay");
    QVERIFY(play != nullptr);
    SEE(7, play->isVisible() && play->isEnabled() && play->text() == "Play Live", "Press Play Live",
             QString("\"%1\"%2").arg(play->text(), play->isEnabled() ? "" : " (greyed)"));
    SEE(7, !washOn(doc), "(before: the wash is not on)", "stage " + numbers(stage(doc)));
    FrameWatch frames(doc->inputOutputMap()->universes().first());
    QTest::mouseClick(play, Qt::LeftButton);
    QTRY_VERIFY(washOn(doc));
    SEE(7, play->text() == "Back to Blind" && bench->playsLive(), "it changes to Back to Blind, and the wash comes on",
             QString("\"%1\", stage %2").arg(play->text(), numbers(stage(doc))));
    walk.shot("play-live");

    /* ---- 8. Record as a Cue, just below ---- */
    QToolButton *record = bench->findChild<QToolButton *>("workbenchRecordPointer");
    QVERIFY(record != nullptr);
    SEE(8, record->isVisible() && record->isEnabled() && record->text() == "Record as a Cue"
                    && at(record, bench).y() > at(play, bench).y(),
             "Record as a Cue, just below",
             QString("\"%1\"%2%3, %4 Play").arg(record->text(), record->isVisible() ? "" : " (hidden)",
                                              record->isEnabled() ? "" : " (greyed)",
                                              at(record, bench).y() > at(play, bench).y() ? "below" : "not below"));
    const int before = st->cueList(list)->cues.size();
    QTest::qWait(100);
    QTest::mouseClick(record, Qt::LeftButton);
    QTest::qWait(1000);         // the stage, well after the click
    walk.shot("recorded");

    /* ---- 9. Pass: no dip, still Back to Blind, Wash-Red after Announcer ---- */
    int seen = 0;
    const QString dip = frames.dips(kWash, &seen);
    SEE(9, dip.isEmpty() && washOn(doc), "the wash stays on with no dip",
             dip.isEmpty() ? QString("%1 frames from Play Live to 1 s after Record, none under %2 once on; stage %3")
                                 .arg(seen).arg(kWash).arg(numbers(stage(doc)))
                           : "a dip: " + dip);
    SEE(9, play->text() == "Back to Blind" && bench->playsLive(), "the button still says Back to Blind",
             QString("\"%1\"").arg(play->text()));
    const CueList *l = st->cueList(list);
    QStringList order;
    for (int i = 0; i < l->cues.size(); ++i)
        order << st->cueNumber(*l, i) + " " + l->cues.at(i).name;
    const int a = l->indexOf(announcer);
    SEE(9, l->cues.size() == before + 1 && a >= 0 && a + 1 < l->cues.size()
                    && l->cues.at(a + 1).name == "Wash-Red",
             "a new Wash-Red cue right after 0.0.3 Announcer", "Production Show: " + order.join(", "));
    QCOMPARE(st->cueNumber(*l, a + 1), QString("0.0.4"));
    QVERIFY2(seen > 0, "no frame seen: the watch saw nothing");
    QCOMPARE(front(), QString("Show Tree"));
    QCOMPARE(st->cue(view->currentCueId())->name, QString("Wash-Red"));
    QCOMPARE(bench->loadedFunction(), wr->id());
    const quint32 cur = view->currentCueId();
    SEE(9, true, "(where the app is after Record)",
             QString("%1 in front; selected cue: %2; Workbench holds %3")
                 .arg(front(), st->cue(cur) == nullptr ? QString("none") : st->cue(cur)->name,
                      doc->function(bench->loadedFunction()) == nullptr
                          ? QString("nothing") : doc->function(bench->loadedFunction())->name()));
    walk.shot("pass");

    SEE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)",
             dialogs.seen.isEmpty() ? QString("none; only the show's own progress while it opened")
                                    : dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();           // no pictures of the tidying up

    // Back as it was.
    QTest::mouseClick(play, Qt::LeftButton);
    m_app->slotModeDesign();
    QTest::qWait(200);
    m_app->clearDocument();
}

QTEST_MAIN(BenchWalk_Test)
