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
#include <QDialogButtonBox>
#include <QAbstractItemView>
#include <QStatusBar>
#include <QCheckBox>
#include <QComboBox>
#include <QSlider>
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
#include <QFileInfo>
#include <QElapsedTimer>
#include <QtTest>
#include <memory>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "showtreeview.h"
#include "workbench.h"
#include "fixturemanager.h"
#undef protected
#undef private

#include "simmididevice.h"
#include "iopluginstub.h"
#include "ioplugincache.h"
#include "blackoutkeyguard.h"
#include "fixturetreewidget.h"
#include "outputpatch.h"
#include "fixturerest.h"
#include "controlmap.h"
#include "deskrecord.h"
#include "cuerunner.h"
#include "deskchip.h"
#include "mastertimer.h"
#include "mainbar.h"
#include "controlsurfaceswindow.h"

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

/* The pointer, moved onto a point of a widget the way a hand's mouse moves:
   through the window system, so Qt knows where the cursor is. A widget
   click alone (QTest::mouseClick on a QWidget) never tells Qt where the
   cursor is, and QMenu reads that place when it opens to ignore a click
   that comes before the pointer has moved. With no place ever set, Qt's
   sum overflows an int and the answer depends on the compiler: on the
   Linux gate (gcc, x86_64) the menu took the click for "not moved" and
   closed without running the item; on the Macs (clang, arm64) it ran it.
   Before a right-click and before a click on a menu item, the walk moves
   the pointer there first, as a hand does. */
void pointTo(QWidget *w, const QPoint &pos)
{
    QWindow *win = w->window()->windowHandle();
    if (win != nullptr)
        QTest::mouseMove(win, win->mapFromGlobal(w->mapToGlobal(pos)));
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
    QString tag;                //!< the pictures' and notes' prefix: d10, s1...

    explicit Walk(App *a, const QString &prefix = QStringLiteral("d10")) : app(a), tag(prefix)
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
        of->grab().save(QDir(dir).filePath(QString("%1-%2-%3.png").arg(tag).arg(n, 2, 10, QLatin1Char('0')).arg(what)));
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
    ~Walk() { write(); }
    void write()
    {
        if (dir.isEmpty())
            return;
        QFile f(QDir(dir).filePath(tag + "-notes.txt"));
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
    bool paused = false;        //!< a dialog the step names is up: left to the step
    bool loading = false;
    bool opening = false;       //!< the show is being opened
    Walk *walk;

    explicit DialogWatch(Walk *w) : walk(w)
    {
        timer.setInterval(100);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m == nullptr || paused)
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


/* ---- The bench walks after D10: one small show, the real show's names ---- */

#define NOTE(...) walk.see(__VA_ARGS__)

const QStringList kFountains = { "Fountain 25", "Fountain 26", "SL Fountain Fire", "SR Fountain Relay" };
const int kFountainAt = 10;         // the fountains: addresses 10-13 (DMX 11-14)

struct BenchShow
{
    quint32 list = 0;
    QList<quint32> cues;            // 0.0.1 Setup .. 0.0.5 Bows
    QList<quint32> fountains;       // kFountains, in order
};

/* Production Show: 0.0.1 Setup, 0.0.2 Preshow, 0.0.3 Announcer (the special
   at 150), 0.0.4 Fountains (the four fountain channels at full), 0.0.5 Bows. */
void buildBenchShow(Doc *doc, BenchShow *show)
{
    for (int i = 0; i < kWashes; ++i)
    {
        Fixture *fx = new Fixture(doc);
        fx->setName(QString("Wash %1").arg(i + 1));
        fx->setUniverse(0);
        fx->setAddress(quint32(i));
        fx->setChannels(1);
        QVERIFY(doc->addFixture(fx));
    }
    Fixture *special = new Fixture(doc);
    special->setName("Announcer Special");
    special->setUniverse(0);
    special->setAddress(8);
    special->setChannels(1);
    QVERIFY(doc->addFixture(special));
    for (int i = 0; i < kFountains.size(); ++i)
    {
        Fixture *fx = new Fixture(doc);
        fx->setName(kFountains.at(i));
        fx->setUniverse(0);
        fx->setAddress(quint32(kFountainAt + i));
        fx->setChannels(1);
        QVERIFY(doc->addFixture(fx));
        show->fountains << fx->id();
    }
    FixtureGroup *specials = new FixtureGroup(doc);
    specials->setName("Specials");
    doc->addFixtureGroup(specials);
    specials->assignFixture(special->id());
    FixtureGroup *fountains = new FixtureGroup(doc);
    fountains->setName("Fountains");
    doc->addFixtureGroup(fountains);
    for (quint32 id : show->fountains)
        fountains->assignFixture(id);
    QLCPalette *up = new QLCPalette(QLCPalette::Dimmer, doc);
    up->setName("Special Up");
    up->setValue(int(kSpecial));
    doc->addPalette(up);
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, doc);
    full->setName("Fountains On");
    full->setValue(255);
    doc->addPalette(full);

    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("CoupDeGras", Numbering::ShowPartIteration);
    show->list = st->addCueList(prod, "Production Show", ListMode::Tracking);
    const QStringList names = { "Setup", "Preshow", "Announcer", "Fountains", "Bows" };
    for (int i = 0; i < names.size(); ++i)
    {
        show->cues << st->addCue(show->list, i - 1, names.at(i));
        Cue c = *st->cue(show->cues.last());
        const QString number = QString("0.0.%1").arg(i + 1);
        if (c.number != number)
        {
            c.number = number;
            QString why;
            QVERIFY2(st->setCue(c, &why), qPrintable(why));
        }
    }
    Target t;
    t.groups << specials->id();
    quint32 layer = st->addLayer(show->cues.at(2), t);
    QVERIFY(st->setLayerLook(show->cues.at(2), layer, st->lookForPalette(up->id())));
    Target f;
    f.groups << fountains->id();
    layer = st->addLayer(show->cues.at(3), f);
    QVERIFY(st->setLayerLook(show->cues.at(3), layer, st->lookForPalette(full->id())));
    st->clearUndo();
    for (int i = 0; i < names.size(); ++i)
        QCOMPARE(st->cueNumber(*st->cueList(show->list), i), QString("0.0.%1").arg(i + 1));
    doc->showControl()->setMainCueList(st->cueList(show->list)->chaser);
    /* The show's rig network is this computer's loopback: any network
       output resolved to a real interface is held, never sent (the plugins
       keep their polls to it too). */
    doc->inputOutputMap()->setRigNetworks({ QStringLiteral("127.0.0.0/8") });
}

/* The show saved (in the qlcconsole view, as the bench runs it) and opened
   again with File ▸ Open Recent, the app's own open path. */
void saveAndOpen(App *app, DialogWatch *dialogs, const QString &path, quint32 list)
{
    app->setWorkspaceView(App::ConsoleView);
    QCOMPARE(app->saveXML(path), QFile::NoError);
    app->clearDocument();
    app->updateFileOpenMenu(path);
    QAction *recent = nullptr;
    for (QAction *a : app->m_fileOpenMenu->actions())
        if (a->text() == path)
            recent = a;
    QVERIFY2(recent != nullptr, "the show is not in File ▸ Open Recent");
    dialogs->opening = true;
    recent->trigger();
    dialogs->opening = false;
    QTRY_VERIFY(app->doc()->showTree()->cueList(list) != nullptr);
    QCoreApplication::processEvents();
}

QWidget *tabPage(QTabWidget *tabs, const QString &label)
{
    for (int i = 0; i < tabs->count(); ++i)
        if (tabLabel(tabs, i) == label)
            return tabs->widget(i);
    return nullptr;
}

QString modeName(Doc *doc)
{
    return doc->mode() == Doc::Operate ? QStringLiteral("Operate") : QStringLiteral("Design");
}

/** Where the app is: the mode, the tab in front, a dialog up. */
QString where(App *app)
{
    QWidget *m = QApplication::activeModalWidget();
    return QString("mode %1 (the mode button reads \"%2\"), the %3 tab in front, %4")
        .arg(modeName(app->doc()),
             app->findChild<QToolButton *>("modeToggle") != nullptr
                 ? plain(app->findChild<QToolButton *>("modeToggle")->text()) : QString("?"),
             tabLabel(app->m_tab, app->m_tab->currentIndex()),
             m == nullptr ? QString("no dialog open") : QString("dialog \"%1\" open").arg(m->windowTitle()));
}

QPushButton *visibleButton(const QString &name)
{
    for (QWidget *w : QApplication::allWidgets())
        if (w->objectName() == name && w->isVisible())
            if (QPushButton *b = qobject_cast<QPushButton *>(w))
                return b;
    return nullptr;
}

/** Operate with the mode button, as a hand does it: Before the House
 *  Opens, when it comes, answered with its Go to Operate. */
void enterOperate(App *app, Walk *walk, DialogWatch *dialogs, int step)
{
    QToolButton *mode = app->findChild<QToolButton *>("modeToggle");
    QVERIFY(mode != nullptr && mode->isVisible());
    const QString said = plain(mode->text());
    dialogs->paused = true;
    QTest::mouseClick(mode, Qt::LeftButton);
    QCoreApplication::processEvents();
    QPushButton *go = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(app->doc()->mode() == Doc::Operate || (go = visibleButton("preshowGoOperate")) != nullptr,
                             3000);
    if (go != nullptr)
    {
        walk->see(step, true, QString("(the mode button \"%1\" clicked)").arg(said),
                  QString("Before the House Opens came up (\"%1\"); its \"%2\" clicked")
                      .arg(go->window()->windowTitle(), plain(go->text())));
        walk->shot("before-the-house-opens", go->window());
        QTest::mouseClick(go, Qt::LeftButton);
    }
    dialogs->paused = false;
    QTRY_COMPARE(app->doc()->mode(), Doc::Operate);
    QCoreApplication::processEvents();
}

/** Back to a quiet Design and no show, for the next walk. */
void tidy(App *app)
{
    app->doc()->masterTimer()->stopAllFunctions();
    if (app->doc()->inputOutputMap()->blackout())
        app->doc()->inputOutputMap()->setBlackout(false);
    app->slotModeDesign();
    QTest::qWait(200);
    app->clearDocument();
}

/** A real key, as the system hands it to the window: press (with
 *  @a repeat, an auto-repeat) or release. */
void key(App *app, bool press, Qt::Key code, Qt::KeyboardModifiers mods, const QString &text, bool repeat = false)
{
    QTest::simulateEvent(app->windowHandle(), press, int(code), mods, text, repeat, 1);
}

/** The key held @a ms: one press, the system's auto-repeat every 33 ms
 *  (macOS's fastest), one release. */
void holdKey(App *app, Qt::Key code, Qt::KeyboardModifiers mods, const QString &text, int ms)
{
    key(app, true, code, mods, text);
    QElapsedTimer t;
    t.start();
    QTest::qWait(qMin(ms, 500));        // the system's delay before it repeats
    while (t.elapsed() < ms)
    {
        key(app, true, code, mods, text, true);
        QTest::qWait(33);
    }
    key(app, false, code, mods, text);
    QCoreApplication::processEvents();
}

bool activate(App *app)
{
    app->activateWindow();
    app->raise();
    return QTest::qWaitForWindowActive(app, 2000);
}

QString focusName()
{
    QWidget *f = QApplication::focusWidget();
    if (f == nullptr)
        return QStringLiteral("nothing");
    QString name = f->objectName().isEmpty() ? QString(f->metaObject()->className()) : f->objectName();
    for (QWidget *p = f->parentWidget(); p != nullptr; p = p->parentWidget())
        if (p->objectName() == QLatin1String("runTab"))
            return name + " (in the Run tab)";
    return name;
}

/** The Run tab's rows: state, cue, name, and which is picked. */
QString runRows(CueRunner *run)
{
    QStringList rows;
    QTreeWidget *t = run->cueTree();
    for (QTreeWidgetItemIterator it(t); *it; ++it)
        rows << QString("[%1|%2|%3%4]").arg((*it)->text(0), (*it)->text(1), (*it)->text(2),
                                           (*it)->isSelected() ? QString("|picked") : QString());
    return rows.join(' ');
}

QTreeWidgetItem *runRow(CueRunner *run, const QString &cue)
{
    for (QTreeWidgetItemIterator it(run->cueTree()); *it; ++it)
        if ((*it)->text(1) == cue)
            return *it;
    return nullptr;
}

QString labelText(QWidget *in, const char *name)
{
    QLabel *l = in->findChild<QLabel *>(QLatin1String(name));
    if (l == nullptr)
        return QString("(no %1)").arg(QLatin1String(name));
    return l->isVisible() ? l->text() : QString("(%1 hidden)").arg(QLatin1String(name));
}

/** Every visible line of text in @a w: labels, fields, buttons, checkboxes. */
QStringList visibleTexts(QWidget *w)
{
    QStringList out;
    for (QWidget *c : w->findChildren<QWidget *>())
    {
        if (!c->isVisible())
            continue;
        QString t;
        if (QLabel *l = qobject_cast<QLabel *>(c))
            t = l->text();
        else if (QLineEdit *e = qobject_cast<QLineEdit *>(c))
            t = "[field] " + e->text();
        else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(c))
            t = "[button] " + plain(b->text());
        else if (QComboBox *cb = qobject_cast<QComboBox *>(c))
            t = "[list] " + cb->currentText();
        t = t.simplified();
        if (!t.isEmpty() && t != "[button]" && t != "[field]")
            out << t;
    }
    return out;
}

/** A tree's rows as a person reads them: each column's text, with the
 *  colours that are not the theme's (background, then text). */
QStringList treeRows(QTreeWidget *t)
{
    QStringList out;
    for (QTreeWidgetItemIterator it(t); *it; ++it)
    {
        QTreeWidgetItem *i = *it;
        bool hidden = false;
        for (QTreeWidgetItem *p = i; p != nullptr && !hidden; p = p->parent())
            hidden = p->isHidden();
        if (hidden)
            continue;
        int depth = 0;
        for (QTreeWidgetItem *p = i->parent(); p != nullptr; p = p->parent())
            ++depth;
        QStringList cols;
        for (int c = 0; c < t->columnCount(); ++c)
        {
            if (t->isColumnHidden(c))
                continue;
            QString cell = i->text(c);
            const QBrush bg = i->background(c);
            const QBrush fg = i->foreground(c);
            if (bg.style() != Qt::NoBrush)
                cell += QString(" {bg %1 a%2}").arg(bg.color().name()).arg(bg.color().alpha());
            if (fg.style() != Qt::NoBrush)
                cell += QString(" {text %1}").arg(fg.color().name());
            cols << cell;
        }
        out << QString(depth * 2, QLatin1Char(' ')) + cols.join(" | ");
    }
    return out;
}

/** What goes out on universe 1 after GM and Blackout, as the last frame
 *  the output thread built had it. */
struct LastFrame
{
    std::shared_ptr<QByteArray> frame = std::make_shared<QByteArray>();
    std::shared_ptr<QMutex> lock = std::make_shared<QMutex>();
    QMetaObject::Connection conn;
    explicit LastFrame(Universe *u)
    {
        auto f = frame;
        auto l = lock;
        conn = QObject::connect(u, &Universe::universeWritten, u, [f, l](quint32, const QByteArray &data) {
            QMutexLocker g(l.get());
            *f = data.left(32);
        }, Qt::DirectConnection);
    }
    ~LastFrame() { QObject::disconnect(conn); }
    QList<int> at(int from, int n)
    {
        QMutexLocker g(lock.get());
        QList<int> out;
        for (int i = from; i < from + n; ++i)
            out << (i < frame->size() ? int(uchar(frame->at(i))) : -1);
        return out;
    }
};

QString fountainsSaid(const QList<int> &v)
{
    QStringList out;
    for (int i = 0; i < kFountains.size() && i < v.size(); ++i)
        out << QString("%1 (DMX %2) = %3").arg(kFountains.at(i)).arg(kFountainAt + i + 1).arg(v.at(i));
    return out.join(", ");
}

}

void BenchWalk_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
    // The keyboard: shortcuts need the window active, as on the bench.
    if (!activate(m_app))
        qWarning() << "the window did not become active: key shortcuts may not fire";
}

void BenchWalk_Test::cleanup()
{
    // A walk that stopped half way leaves no mode, show or board to the next.
    tidy(m_app);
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
    SEE(4, front() == "Show Tree", "the Show Tree stays in front", QString("%1 is in front").arg(front()));
    SEE(4, view->currentCueId() == announcer, "(Announcer still selected)",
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
        pointTo(menu, menu->actionGeometry(open).center());
        QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(open).center());
        chosen = true;
    });
    driver.start();
    QWidget *vp = lib->viewport();
    const QPoint rc = lib->visualItemRect(row).center();
    pointTo(vp, rc);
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

    /* ---- 7. Play Live: Take Off Stage, the wash on ---- */
    QToolButton *play = bench->findChild<QToolButton *>("workbenchPlay");
    QVERIFY(play != nullptr);
    SEE(7, play->isVisible() && play->isEnabled() && play->text() == "Play Live", "Press Play Live",
             QString("\"%1\"%2").arg(play->text(), play->isEnabled() ? "" : " (greyed)"));
    SEE(7, !washOn(doc), "(before: the wash is not on)", "stage " + numbers(stage(doc)));
    FrameWatch frames(doc->inputOutputMap()->universes().first());
    QTest::mouseClick(play, Qt::LeftButton);
    QTRY_VERIFY(washOn(doc));
    SEE(7, play->text() == "Take Off Stage" && bench->playsLive(), "it changes to Take Off Stage, and the wash comes on",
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
    // 0.7 asks once before a cue is changed in Operate: said yes to here.
    st->allowOperateEdits();
    QTest::mouseClick(record, Qt::LeftButton);
    QTest::qWait(1000);         // the stage, well after the click
    walk.shot("recorded");

    /* ---- 9. Pass: no dip, still Take Off Stage, Wash-Red after Announcer ---- */
    int seen = 0;
    const QString dip = frames.dips(kWash, &seen);
    SEE(9, dip.isEmpty() && washOn(doc), "the wash stays on with no dip",
             dip.isEmpty() ? QString("%1 frames from Play Live to 1 s after Record, none under %2 once on; stage %3")
                                 .arg(seen).arg(kWash).arg(numbers(stage(doc)))
                           : "a dip: " + dip);
    SEE(9, play->text() == "Take Off Stage" && bench->playsLive(), "the button still says Take Off Stage",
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

/* ---- Bench step 1: Art-Net output to the FART bars' nodes, on the Connections page ---- */
void BenchWalk_Test::s1ArtNetOnTheConnectionsPage()
{
    Walk walk(m_app, "s1");
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    m_app->clearDocument();
    Doc *doc = m_app->doc();
    QLCIOPlugin *artnet = doc->ioPluginCache()->plugin("ArtNet");
    if (artnet == nullptr)
        QSKIP("no Art-Net plugin in this build");
    BenchShow show;
    buildBenchShow(doc, &show);
    if (QTest::currentTestFailed())
        return;
    /* Two universes to the bars' two nodes, at documentation addresses
       (TEST-NET-1, RFC 5737) on the loopback line; the show's rig network
       is loopback only, so nothing is sent from a real interface. */
    const QStringList lines = artnet->outputs();
    const int line = int(lines.indexOf("127.0.0.1"));
    NOTE(1, line >= 0, "(the Art-Net lines of this computer)", lines.join(", "));
    QVERIFY(line >= 0);
    InputOutputMap *iom = doc->inputOutputMap();
    while (iom->universesCount() < 2)
        QVERIFY(iom->addUniverse());
    const QStringList ips = { "192.0.2.20", "192.0.2.21" };
    for (int u = 0; u < ips.size(); ++u)
    {
        QVERIFY(iom->setOutputPatch(quint32(u), "ArtNet", QString(), quint32(line)));
        OutputPatch *op = iom->universe(quint32(u))->outputPatch(0);
        QVERIFY(op != nullptr);
        op->setPluginParameter("outputIP", ips.at(u));
        op->setPluginParameter("outputUni", 0);
    }
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-artnet.qxw"), show.list);
    doc = m_app->doc();
    NOTE(1, true, "Start: the show just opened", where(m_app));
    {
        InputOutputMap *map = doc->inputOutputMap();
        QStringList legs;
        bool safe = map->rigNetworks() == QStringList({ QStringLiteral("127.0.0.0/8") });
        for (quint32 u = 0; u < 2; ++u)
        {
            OutputPatch *op = map->universe(u)->outputPatch(0);
            const bool loop = op != nullptr && op->outputName().startsWith(QLatin1String("127."));
            safe = safe && op != nullptr && (loop || op->isHeld());
            legs << QString("Universe %1: %2%3").arg(u + 1).arg(op != nullptr ? op->outputName() : QString("none"),
                                                          op != nullptr && op->isHeld() ? " (held)" : "");
        }
        SEE(1, safe, "(the walk's Art-Net only on loopback, or held)",
            QString("rig networks %1; %2").arg(map->rigNetworks().join(", "), legs.join("; ")));
    }

    QVERIFY(clickTab(tabs, "Connections"));
    QTest::qWait(3000);         // a send that fails is said after a second
    QWidget *page = tabPage(tabs, "Connections");
    QVERIFY(page != nullptr);
    auto mainTree = [page]() {
        QTreeWidget *best = nullptr;
        for (QTreeWidget *t : page->findChildren<QTreeWidget *>())
            if (t->isVisible() && (best == nullptr || t->topLevelItemCount() > best->topLevelItemCount()))
                best = t;
        return best;
    };
    QTreeWidget *tree = mainTree();
    QVERIFY(tree != nullptr);
    tree->expandAll();
    QCoreApplication::processEvents();
    NOTE(1, true, "Connections, Devices (the wiring)", "rows: " + treeRows(tree).join("  //  "));
    NOTE(1, true, "(the footer)", visibleTexts(m_app->statusBar()).join(" | "));
    walk.shot("connections-devices");

    QAbstractButton *byUniverse = nullptr;
    for (QAbstractButton *b : page->findChildren<QAbstractButton *>())
        if (b->isVisible() && plain(b->text()).contains("By universe"))
            byUniverse = b;
    NOTE(1, byUniverse != nullptr, "the By universe box", byUniverse != nullptr ? plain(byUniverse->text()) : "none");
    if (byUniverse != nullptr)
    {
        QTest::mouseClick(byUniverse, Qt::LeftButton);
        QTest::qWait(300);
        tree = mainTree();
        tree->expandAll();
        QCoreApplication::processEvents();
        QStringList heads;
        for (int c = 0; c < tree->columnCount(); ++c)
            if (!tree->isColumnHidden(c))
                heads << tree->headerItem()->text(c);
        NOTE(1, true, "Connections, By universe", "columns: " + heads.join(" | ") + "  rows: " + treeRows(tree).join("  //  "));
        walk.shot("connections-by-universe");
    }
    // Universe 1 clicked: its settings on the right.
    QTreeWidgetItem *u1 = nullptr;
    for (QTreeWidgetItemIterator it(tree); *it && u1 == nullptr; ++it)
        if ((*it)->text(0) == "1: Universe 1" || (*it)->text(0).startsWith("Universe 1"))
            u1 = *it;
    NOTE(1, u1 != nullptr, "(the row of Universe 1)", u1 != nullptr ? u1->text(0) : "none");
    if (u1 != nullptr)
    {
        tree->scrollToItem(u1);
        QCoreApplication::processEvents();
        QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(u1).center());
        QTest::qWait(500);
        NOTE(1, true, "Universe 1's settings", visibleTexts(page).join(" | "));
        if (!u1->toolTip(1).isEmpty())
            NOTE(1, true, "(its Output tooltip)", u1->toolTip(1).simplified());
        walk.shot("universe-1-settings");
    }
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
    // No Art-Net patch left for the walks after this one.
    for (quint32 u = 0; u < 2; ++u)
        m_app->doc()->inputOutputMap()->setOutputPatch(u, QString(), QString(), QLCIOPlugin::invalidLine());
}

/* ---- Bench step 2: GO held down fires once ---- */
void BenchWalk_Test::s2GoHeldDownFiresOnce()
{
    Walk walk(m_app, "s2");
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-go.qxw"), show.list);
    Doc *doc = m_app->doc();
    NOTE(2, true, "Start: the show just opened", where(m_app));
    walk.shot("opened");
    enterOperate(m_app, &walk, &dialogs, 2);
    if (QTest::currentTestFailed())
        return;
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    NOTE(2, clickTab(tabs, "Run"), "(the Run tab clicked: Operate leaves the tab in front)", where(m_app));
    Chaser *ch = run->chaser();
    QVERIFY(ch != nullptr);
    NOTE(2, true, "(the guard against a double GO)", QString("%1 ms").arg(doc->showControl()->goGuardMs()));
    NOTE(2, true, "(the Run tab before)", runRows(run) + " ; " + labelText(run, "crNext"));
    walk.shot("operate-run-tab");

    QStringList said;
    /* The context dies with this step (declared after said, so first): a
       QVERIFY that leaves early disconnects it, and the next step's GO
       doesn't write into a list that's gone (S3 crashed so on train/next-p). */
    QObject sayCtx;
    const QMetaObject::Connection c = connect(doc->showControl(), &ShowControl::commandHandled, &sayCtx,
        [&said](const QString &what, bool done) { said << (done ? what : what + " (not carried out)"); });
    NOTE(2, activate(m_app), "(the window has the keyboard)", focusName());

    // ⌘↩ (GO, Main Cue List) held for two seconds, from wherever the keyboard is.
    const QString focusBefore = focusName();
    holdKey(m_app, Qt::Key_Return, Qt::ControlModifier, "\r", 2000);
    QTest::qWait(400);
    SEE(2, said.size() == 1 && ch->isRunning() && ch->currentStepIndex() == 0,
        "⌘↩ held down 2 s: one GO, the list goes to its first cue",
        QString("keyboard on %1; commands: %2; step %3; rows %4; %5")
            .arg(focusBefore, said.join(" / ")).arg(ch->currentStepIndex()).arg(runRows(run), labelText(run, "crNow")));
    walk.shot("cmd-return-held");

    // Space: the Run tab's own GO key. First where the keyboard is after Operate.
    said.clear();
    const QString focusSpace = focusName();
    key(m_app, true, Qt::Key_Space, Qt::NoModifier, " ");
    key(m_app, false, Qt::Key_Space, Qt::NoModifier, " ");
    QTest::qWait(400);
    /* 0.6.0: after Operate the keyboard is on the tab bar, where Space is no
       GO (pinned on main). The next line GOes from there, as the page says. */
    SEE(2, !said.isEmpty(), "Space pressed once, nothing clicked in the Run tab: GO",
         QString("keyboard on %1; commands: %2; step %3").arg(focusSpace, said.isEmpty() ? QString("none") : said.join(" / "))
             .arg(ch->currentStepIndex()));
    walk.shot("space-before-a-click");
    if (!said.isEmpty())
        QTest::qWait(1200);     // past the guard
    QTreeWidget *list = run->cueTree();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(12, list->viewport()->height() - 6));
    QCoreApplication::processEvents();
    const int stepBefore = ch->currentStepIndex();
    NOTE(2, true, "(the cue list's empty space below the last row clicked)",
         QString("keyboard on %1; rows %2").arg(focusName(), runRows(run)));
    said.clear();
    holdKey(m_app, Qt::Key_Space, Qt::NoModifier, " ", 2000);
    QTest::qWait(400);
    SEE(2, said.size() == 1, "Space held down 2 s in the Run tab: one GO, the next cue",
        QString("commands: %1; step %2; rows %3; %4")
            .arg(said.join(" / ")).arg(ch->currentStepIndex()).arg(runRows(run), labelText(run, "crNow")));
    SEE(2, ch->currentStepIndex() == stepBefore + 1, "(the list one cue on)",
        QString("step %1 before, %2 after").arg(stepBefore).arg(ch->currentStepIndex()));
    walk.shot("space-held");
    disconnect(c);
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* ---- Bench step 2b: Space in the Run tab's Cue # box is never a GO ----
   The owner, 2026-12-22 ("space: yes"): a stray GO is worse than a missed
   one. Until then the box sent Space to GO (ed9a6b929, 12-05). */
void BenchWalk_Test::s2bSpaceInTheCueBoxIsNoGo()
{
    Walk walk(m_app, "s2b");
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-cueno.qxw"), show.list);
    Doc *doc = m_app->doc();
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    Chaser *ch = run->chaser();
    QVERIFY(ch != nullptr);
    QStringList said;
    QObject sayCtx;     // as S2: gone with this step, early return or not
    connect(doc->showControl(), &ShowControl::commandHandled, &sayCtx,
        [&said](const QString &what, bool done) { said << (done ? what : what + " (not carried out)"); });
    NOTE(2, activate(m_app), "Start: the show just opened", where(m_app));

    // In the Cue # box (clicked): 3, then Space. No GO; the box reads "3".
    auto typeThreeAndSpace = [&](const QString &mode) {
        QLineEdit *cueNo = run->findChild<QLineEdit *>("crLoadCue");
        QVERIFY(cueNo != nullptr && cueNo->isVisible());
        cueNo->clear();
        QTest::mouseClick(cueNo, Qt::LeftButton);
        QCoreApplication::processEvents();
        const QString on = focusName();
        key(m_app, true, Qt::Key_3, Qt::NoModifier, "3");
        key(m_app, false, Qt::Key_3, Qt::NoModifier, "3");
        QCoreApplication::processEvents();
        said.clear();
        key(m_app, true, Qt::Key_Space, Qt::NoModifier, " ");
        key(m_app, false, Qt::Key_Space, Qt::NoModifier, " ");
        QTest::qWait(400);
        SEE(2, said.isEmpty() && !ch->isRunning() && cueNo->text() == QLatin1String("3"),
            QString("%1, the Cue # box clicked: 3 then Space: no GO, the box reads \"3\"").arg(mode),
            QString("keyboard on %1; commands: %2; list %3; the box reads \"%4\"; tooltip \"%5\"")
                .arg(on, said.isEmpty() ? QString("none") : said.join(" / "),
                     ch->isRunning() ? QString("playing") : QString("stopped"), cueNo->text(), cueNo->toolTip()));
        walk.shot(mode.toLower() + "-cue-number-space", m_app);
        if (ch->isRunning())
        {
            doc->masterTimer()->stopAllFunctions();
            QTRY_VERIFY(!ch->isRunning());
            QTest::qWait(1200);     // past the double-GO guard
        }
        cueNo->clear();
    };

    // Design, the Run tab.
    QVERIFY(clickTab(tabs, "Run"));
    QVERIFY(activate(m_app));
    typeThreeAndSpace(QStringLiteral("Design"));
    if (QTest::currentTestFailed())
        return;

    // Operate (the mode button, Before the House Opens, Go to Operate): the Run tab.
    enterOperate(m_app, &walk, &dialogs, 2);
    if (QTest::currentTestFailed())
        return;
    QTRY_VERIFY(tabLabel(tabs, tabs->currentIndex()) == "Run");
    QVERIFY(activate(m_app));
    typeThreeAndSpace(QStringLiteral("Operate"));
    if (QTest::currentTestFailed())
        return;

    // The cue list clicked, Space: one GO (GO is still a key away).
    QTreeWidget *list = run->cueTree();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(12, list->viewport()->height() - 6));
    QCoreApplication::processEvents();
    said.clear();
    key(m_app, true, Qt::Key_Space, Qt::NoModifier, " ");
    key(m_app, false, Qt::Key_Space, Qt::NoModifier, " ");
    QTest::qWait(400);
    SEE(2, said.size() == 1 && ch->isRunning(), "Operate, the cue list clicked, Space: one GO",
        QString("keyboard on %1; commands: %2").arg(focusName(), said.isEmpty() ? QString("none") : said.join(" / ")));
    walk.shot("operate-list-space", m_app);
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* ---- On 0.7, Space is GO anywhere in the window in Operate (ad3f8a297,
   the Dec 15 Run tab review). That is show-safe only if a text field keeps
   its own spaces and Before the House Opens passes none through to GO.
   Each Space goes where the system sends a key: the window with the
   keyboard. The last one, in the cue list, must GO: the walk can see one. */
void BenchWalk_Test::s2cSpaceNeverGoesFromAFieldOrTheCheck()
{
    Walk walk(m_app, "s2c");
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-space.qxw"), show.list);
    Doc *doc = m_app->doc();
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    Chaser *ch = run->chaser();
    QVERIFY(ch != nullptr);
    QStringList said;
    QObject sayCtx;     // gone with this step, early return or not
    connect(doc->showControl(), &ShowControl::commandHandled, &sayCtx,
        [&said](const QString &what, bool done) { said << (done ? what : what + " (not carried out)"); });
    NOTE(2, activate(m_app), "Start: the show just opened", where(m_app));
    auto space = [&]() -> QString {
        QWindow *w = QGuiApplication::focusWindow();
        const QString to = QString("keyboard on %1 in \"%2\"")
                               .arg(focusName(), w != nullptr ? w->title() : QString("no window"));
        said.clear();
        if (w != nullptr)
        {
            QTest::simulateEvent(w, true, Qt::Key_Space, Qt::NoModifier, " ", false, 1);
            QTest::simulateEvent(w, false, Qt::Key_Space, Qt::NoModifier, " ", false, 1);
        }
        QTest::qWait(400);
        return to;
    };
    auto quiet = [&]() { return said.isEmpty() && !ch->isRunning(); };
    auto result = [&](const QString &to) {
        return QString("%1; commands: %2; list %3").arg(to, said.isEmpty() ? QString("none") : said.join(" / "),
                                                       ch->isRunning() ? QString("playing") : QString("stopped"));
    };

    // 1. Design: the mode button; Before the House Opens comes up. Space on it.
    QToolButton *mode = m_app->findChild<QToolButton *>("modeToggle");
    QVERIFY(mode != nullptr && mode->isVisible());
    dialogs.paused = true;
    QTest::mouseClick(mode, Qt::LeftButton);
    QPushButton *go = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT((go = visibleButton("preshowGoOperate")) != nullptr, 3000);
    QTest::qWait(200);
    walk.shot("before-the-house-opens", go->window());
    QString to = space();
    SEE(2, quiet(), "Space on Before the House Opens (from Design): no GO", result(to) + "; then " + where(m_app));
    /* Space pressed the button with the keyboard: Go to Operate, or Stay in
       Design while a line is Not ready (the owner's pick, 2026-12-30), which
       closes the page. Then the mode button again, and Go to Operate. */
    if (doc->mode() != Doc::Operate)
    {
        if (visibleButton("preshowGoOperate") == nullptr)
        {
            QVERIFY(activate(m_app));
            QTest::mouseClick(mode, Qt::LeftButton);
        }
        QTRY_VERIFY_WITH_TIMEOUT((go = visibleButton("preshowGoOperate")) != nullptr, 3000);
        QTest::mouseClick(go, Qt::LeftButton);
    }
    dialogs.paused = false;
    QTRY_COMPARE(doc->mode(), Doc::Operate);
    QVERIFY(clickTab(tabs, "Run"));             // Operate leaves the tab in front
    QVERIFY(activate(m_app));
    walk.shot("operate");

    // 2. Operate, the Run tab: the Cue # box clicked, Space.
    QLineEdit *cueNo = run->findChild<QLineEdit *>("crLoadCue");
    QVERIFY(cueNo != nullptr && cueNo->isVisible());
    QTest::mouseClick(cueNo, Qt::LeftButton);
    QCoreApplication::processEvents();
    if (QWindow *w = QGuiApplication::focusWindow())
    {
        QTest::simulateEvent(w, true, Qt::Key_3, Qt::NoModifier, "3", false, 1);
        QTest::simulateEvent(w, false, Qt::Key_3, Qt::NoModifier, "3", false, 1);
    }
    QCoreApplication::processEvents();
    to = space();
    /* The owner, 2026-12-22 ("space: yes"): Space while typing a cue number
       is no GO (it was, by design, since ed9a6b929): the box swallows it,
       and the window's Space GO in Operate doesn't take it either. */
    SEE(2, quiet() && cueNo->text() == QLatin1String("3"),
        "Space in the Run tab's Cue # box, after typing 3: no GO, the box reads \"3\"",
        result(to) + QString("; the box reads \"%1\"; tooltip \"%2\"").arg(cueNo->text(), cueNo->toolTip()));
    walk.shot("space-in-cue-number", m_app);
    cueNo->clear();
    if (ch->isRunning())
    {
        doc->masterTimer()->stopAllFunctions();
        QTRY_VERIFY(!ch->isRunning());
    }
    QTest::qWait(1200);         // past the double-GO guard

    // 3. Operate, the Show Tree tab: Filter the Library, then the command line.
    QVERIFY(clickTab(tabs, "Show Tree"));
    QLineEdit *filter = nullptr;
    QTRY_VERIFY((filter = m_app->findChild<QLineEdit *>("stLibraryFilter")) != nullptr && filter->isVisible());
    QTest::mouseClick(filter, Qt::LeftButton);
    QCoreApplication::processEvents();
    to = space();
    SEE(2, quiet() && filter->text().contains(QLatin1Char(' ')), "Space in Filter the Library (Operate): a space typed, no GO",
        result(to) + QString("; the box reads \"%1\"").arg(filter->text()));
    walk.shot("space-in-library-filter", m_app);
    filter->clear();
    QLineEdit *command = m_app->findChild<QLineEdit *>("stCommand");
    if (command != nullptr && command->isVisible() && command->isEnabled())
    {
        QTest::mouseClick(command, Qt::LeftButton);
        QCoreApplication::processEvents();
        to = space();
        SEE(2, quiet() && command->text().contains(QLatin1Char(' ')), "Space in the command line (Operate): a space typed, no GO",
            result(to) + QString("; the line reads \"%1\"").arg(command->text()));
        walk.shot("space-in-command-line", m_app);
        command->clear();
    }
    else
        NOTE(2, true, "(the command line in Operate)", command == nullptr ? QString("none") : QString("not on the screen"));

    // 4. Back to Run; Before the House Opens from the ready light; Space on it.
    QVERIFY(clickTab(tabs, "Run"));
    QLabel *ready = run->findChild<QLabel *>("crReady");
    if (ready != nullptr && ready->isVisible())
    {
        dialogs.paused = true;
        QTest::mouseClick(ready, Qt::LeftButton);
        QWidget *chk = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((chk = QApplication::activeWindow()) != nullptr && chk != m_app, 3000);
        QTest::qWait(200);
        walk.shot("check-in-operate", chk);
        to = space();
        SEE(2, quiet(), "Space on Before the House Opens (opened from the Run tab's ready light): no GO",
            result(to) + "; " + where(m_app));
        if (chk->isVisible())
            chk->close();
        dialogs.paused = false;
        QVERIFY(activate(m_app));
    }
    else
        NOTE(2, true, "(the Run tab's ready light)", "not on the screen");

    // 5. The cue list clicked: Space GOes (the walk can see a GO).
    QTreeWidget *list = run->cueTree();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(12, list->viewport()->height() - 6));
    QCoreApplication::processEvents();
    to = space();
    SEE(2, said.size() == 1 && ch->isRunning(), "Space in the cue list: one GO", result(to));
    walk.shot("space-in-cue-list", m_app);
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* ---- Bench step 3: the Run tab's Stop needs two presses in Operate ---- */
void BenchWalk_Test::s3RunTabStopNeedsTwoPresses()
{
    Walk walk(m_app, "s3");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-stop.qxw"), show.list);
    enterOperate(m_app, &walk, &dialogs, 3);
    if (QTest::currentTestFailed())
        return;
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    Chaser *ch = run->chaser();
    QToolButton *go = run->goButton();
    QToolButton *stop = run->findChild<QToolButton *>("crStop");
    QVERIFY(ch != nullptr && go != nullptr && stop != nullptr);
    NOTE(3, !stop->isEnabled(), "(before any GO: the Stop button)", stop->isEnabled() ? "enabled" : "greyed");
    QTest::mouseClick(go, Qt::LeftButton);
    QTRY_VERIFY(ch->isRunning());
    QTRY_VERIFY(stop->isEnabled());
    QStringList said;
    QObject sayCtx;     // as S2: gone with this step, early return or not
    const QMetaObject::Connection c = connect(m_app->doc()->showControl(), &ShowControl::commandHandled, &sayCtx,
        [&said](const QString &what, bool done) { said << (done ? what : what + " (not carried out)"); });
    QTest::qWait(1500);         // past the double-GO guard after the GO (a Stop inside it is held)
    NOTE(3, true, "Start: Operate, the Run tab, the list playing (GO clicked once)",
         where(m_app) + "; rows " + runRows(run));
    /* 0.7 names the Run tab's Stop "Stop List" (ad3f8a297, buttons in order
       of risk); 0.6.0's reads "Stop". */
    const QString stopWord = QStringLiteral("Stop List");
    NOTE(3, stop->isVisible() && plain(stop->text()) == stopWord, "the Stop List button",
         QString("\"%1\", tooltip \"%2\"").arg(plain(stop->text()), stop->toolTip()));
    walk.shot("playing");

    QTest::mouseClick(stop, Qt::LeftButton);
    QTest::qWait(300);
    SEE(3, ch->isRunning() && plain(stop->text()) == "Press Again", "first press: it arms, the list still plays",
        QString("\"%1\", tooltip \"%2\", style \"%3\"; list %4")
            .arg(plain(stop->text()), stop->toolTip(), stop->styleSheet(), ch->isRunning() ? "playing" : "stopped"));
    walk.shot("stop-armed");
    QTest::mouseClick(stop, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(!ch->isRunning(), 5000);
    QCoreApplication::processEvents();
    SEE(3, !ch->isRunning() && plain(stop->text()) == stopWord, "second press within 3 s: the list stops",
        QString("\"%1\"; rows %2; %3").arg(plain(stop->text()), runRows(run), labelText(run, "crNow")));
    walk.shot("stopped");

    // One press and nothing more: it goes back to Stop by itself.
    QTest::qWait(1300);         // the guard after a Stop
    QTest::mouseClick(go, Qt::LeftButton);
    QTRY_VERIFY(ch->isRunning());
    QTRY_VERIFY(stop->isEnabled());
    QTest::mouseClick(stop, Qt::LeftButton);
    QTest::qWait(300);
    NOTE(3, plain(stop->text()) == "Press Again", "(armed again)", plain(stop->text()));
    QTest::qWait(3100);
    SEE(3, ch->isRunning() && plain(stop->text()) == stopWord, "one press, then nothing for 3 s: back to Stop List, the list plays on",
        QString("\"%1\"; list %2").arg(plain(stop->text()), ch->isRunning() ? "playing" : "stopped"));
    walk.shot("disarmed-after-3s");

    // Both presses inside a second of a GO: the double-GO guard holds the Stop.
    said.clear();
    QTest::mouseClick(go, Qt::LeftButton);
    QTRY_VERIFY(stop->isEnabled());
    QTest::mouseClick(stop, Qt::LeftButton);
    QTest::qWait(150);
    QTest::mouseClick(stop, Qt::LeftButton);
    QTest::qWait(400);
    NOTE(3, ch->isRunning(), "(GO, then Stop twice within a second)",
         QString("list %1; commands: %2; \"%3\"; messages: %4").arg(ch->isRunning() ? "plays on" : "stopped",
             said.join(" / "), plain(stop->text()), visibleTexts(run->findChild<QWidget *>("crMessages")).join(" | ")));
    walk.shot("stop-inside-the-guard");
    disconnect(c);
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* ---- Bench step 4: in Operate a click on a Run tab row only picks it ---- */
void BenchWalk_Test::s4AClickInOperateOnlyPicks()
{
    Walk walk(m_app, "s4");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-pick.qxw"), show.list);
    enterOperate(m_app, &walk, &dialogs, 4);
    if (QTest::currentTestFailed())
        return;
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    Chaser *ch = run->chaser();
    QVERIFY(ch != nullptr);
    QTreeWidget *list = run->cueTree();
    QPushButton *load = run->loadButton();
    QVERIFY(load != nullptr);
    auto screen = [&]() {
        return QString("rows %1; next line \"%2\"; Load button \"%3\"").arg(runRows(run), labelText(run, "crNext"),
                                                                          plain(load->text()));
    };
    NOTE(4, true, "Start: Operate, the Run tab, nothing played yet", where(m_app) + "; " + screen());
    walk.shot("start");

    QTreeWidgetItem *announcer = runRow(run, "0.0.3");
    QVERIFY(announcer != nullptr);
    list->scrollToItem(announcer);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(announcer).center());
    QTest::qWait(300);
    SEE(4, announcer->isSelected() && !announcer->text(0).contains("STANDBY"),
        "a click on 0.0.3 Announcer: picked (highlighted), not on standby", screen());
    walk.shot("clicked-picked");

    NOTE(4, activate(m_app), "(the window has the keyboard)", focusName());
    key(m_app, true, Qt::Key_Return, Qt::NoModifier, "\r");
    key(m_app, false, Qt::Key_Return, Qt::NoModifier, "\r");
    QTest::qWait(300);
    SEE(4, announcer->text(0).contains("STANDBY"), "Enter: 0.0.3 Announcer goes on standby", screen());
    walk.shot("enter-standby");

    QTreeWidgetItem *bows = runRow(run, "0.0.5");
    QVERIFY(bows != nullptr);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(bows).center());
    QTest::qWait(300);
    NOTE(4, bows->isSelected() && !bows->text(0).contains("STANDBY"), "a click on 0.0.5 Bows: picked", screen());
    walk.shot("bows-picked");
    QTest::mouseClick(load, Qt::LeftButton);
    QTest::qWait(300);
    SEE(4, bows->text(0).contains("STANDBY") && !announcer->text(0).contains("STANDBY"),
        "the Load button: 0.0.5 Bows goes on standby", screen());
    walk.shot("load-standby");
    QTest::mouseClick(run->goButton(), Qt::LeftButton);
    QTRY_VERIFY(ch->isRunning());
    QTest::qWait(300);
    SEE(4, ch->currentStepIndex() == 4, "GO plays the cue on standby: 0.0.5 Bows", screen());
    walk.shot("go-plays-standby");
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* ---- Bench step 5a: a Blackout key is held for a second in Operate ---- */
void BenchWalk_Test::s5aBlackoutKeyNeedsAHold()
{
    Walk walk(m_app, "s5a");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    BenchShow show;
    Doc *doc = m_app->doc();
    buildBenchShow(doc, &show);
    if (QTest::currentTestFailed())
        return;
    // The show's Control Map: Blackout on the computer's B key (any board key goes the same way).
    const quint32 b = ControlMap::keyChannel(Qt::Key_B, Qt::NoModifier);
    doc->controlMap()->setBinding(ControlMap::Binding(ControlMap::KeyboardUniverse, b,
                                                      ControlMap::job(ControlMap::BlackoutTarget)));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-blackout.qxw"), show.list);
    doc = m_app->doc();
    QVERIFY2(doc->controlMap()->isBound(ControlMap::KeyboardUniverse, b), "the B key's Blackout did not load");
    BlackoutKeyGuard *guard = doc->controlMap()->blackoutGuard();
    InputOutputMap *iom = doc->inputOutputMap();
    NOTE(5, true, "(this computer's setting)", BlackoutKeyGuard::modeName(guard->mode()));
    enterOperate(m_app, &walk, &dialogs, 5);
    if (QTest::currentTestFailed())
        return;
    QToolButton *bo = m_app->m_showControls != nullptr ? m_app->m_showControls->blackoutButton() : nullptr;
    auto screen = [&]() {
        return QString("Blackout %1; footer \"%2\"; Blackout button %3")
            .arg(iom->blackout() ? "ON" : "off", m_app->statusBar()->currentMessage(),
                 bo == nullptr ? QString("none") : QString("\"%1\"%2").arg(plain(bo->text()), bo->isChecked() ? " (lit)" : ""));
    };
    NOTE(5, activate(m_app), "Start: Operate, the Run tab, Blackout off", where(m_app) + "; keyboard on " + focusName()
         + "; " + screen());
    walk.shot("start");

    // A short press (0.3 s).
    key(m_app, true, Qt::Key_B, Qt::NoModifier, "b");
    QTest::qWait(150);
    const QString arming = m_app->statusBar()->currentMessage();
    walk.shot("short-press-arming");
    QTest::qWait(150);
    key(m_app, false, Qt::Key_B, Qt::NoModifier, "b");
    QTest::qWait(200);
    SEE(5, !iom->blackout(), "a short press does nothing", QString("while held: \"%1\"; let go: %2").arg(arming, screen()));
    walk.shot("short-press-let-go");

    // Held 1.3 s, the system repeating the key.
    holdKey(m_app, Qt::Key_B, Qt::NoModifier, "b", 1300);
    QTest::qWait(200);
    SEE(5, iom->blackout(), "held for a second: Blackout on", screen());
    walk.shot("held-blackout-on");
    holdKey(m_app, Qt::Key_B, Qt::NoModifier, "b", 1300);
    QTest::qWait(200);
    SEE(5, !iom->blackout(), "held again: Blackout off", screen());
    walk.shot("held-again-off");

    // The toolbar's Blackout button: on the screen, not a key -- at once.
    if (bo != nullptr && bo->isVisible())
    {
        QTest::mouseClick(bo, Qt::LeftButton);
        QTest::qWait(200);
        NOTE(5, iom->blackout(), "(the toolbar's Blackout button clicked in Operate)", screen());
        walk.shot("toolbar-blackout");
        QTest::mouseClick(bo, Qt::LeftButton);
        QTest::qWait(200);
    }
    // Design: a press toggles it at once.
    m_app->slotModeDesign();
    QTest::qWait(200);
    key(m_app, true, Qt::Key_B, Qt::NoModifier, "b");
    key(m_app, false, Qt::Key_B, Qt::NoModifier, "b");
    QTest::qWait(200);
    NOTE(5, iom->blackout(), "(Design: a short press)", screen());
    walk.shot("design-short-press");
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* ---- Bench step 5b: the Grand Master fader picks up after a show loads ---- */
void BenchWalk_Test::s5bGrandMasterPicksUpAfterALoad()
{
    Walk walk(m_app, "s5b");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    Doc *doc = m_app->doc();
    IOPluginStub *stub = static_cast<IOPluginStub *>(doc->ioPluginCache()->plugin(QStringLiteral("I/O Plugin Stub")));
    if (stub == nullptr)
        QSKIP("no I/O plugin stub");
    BenchShow show;
    buildBenchShow(doc, &show);
    if (QTest::currentTestFailed())
        return;
    // A PMJ Black 1 (its Master is the Grand Master), patched in the show on universe 4.
    const QString kPmj = QStringLiteral("PMJ Black 1");
    std::unique_ptr<SimMidiDevice> pmj(new SimMidiDevice(doc, stub, kPmj, 3, kPmj,
        QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/PMJ-Black-1.qxi")));
    QVERIFY2(pmj->profile() != nullptr, "the PMJ Black 1 profile did not load");
    QVERIFY2(pmj->plug(), qPrintable(pmj->lastError()));
    InputOutputMap *iom = doc->inputOutputMap();
    iom->setGrandMasterValue(255);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-gm.qxw"), show.list);
    doc = m_app->doc();
    iom = doc->inputOutputMap();
    QTest::qWait(800);          // a board's own dump after a load is not a hand
    DeskRecord *desk = doc->deskRecord();
    QToolButton *chip = m_app->m_statusDeskChip;
    auto screen = [&]() {
        return QString("Grand Master %1 (%2 percent); the footer's GM: %3 slider %4, label \"%5\"; Desk chip %6 \"%7\" (%8)%9")
            .arg(int(iom->grandMasterValue())).arg(qRound(iom->grandMasterValue() * 100.0 / 255.0))
            .arg(m_app->m_statusGrandMasterBox != nullptr && m_app->m_statusGrandMasterBox->isVisible() ? "shown" : "hidden")
            .arg(m_app->m_statusGrandMasterSlider != nullptr ? m_app->m_statusGrandMasterSlider->value() : -1)
            .arg(m_app->m_statusGrandMasterValueLabel != nullptr ? m_app->m_statusGrandMasterValueLabel->text() : QString())
            .arg(chip != nullptr && chip->isVisible() ? "shown" : "hidden",
                 chip != nullptr ? plain(chip->text()) : QString(),
                 chip != nullptr ? chip->property("deskState").toString() : QString(),
                 desk->grandMasterWaiting() ? "; waiting to pick up" : "");
    };
    SEE(5, !desk->isSet(DeskRecord::GrandMaster),
        "Start: the show just opened, a PMJ patched, this computer's desk has no Grand Master set",
         where(m_app) + "; desk GM: " + desk->stateText(DeskRecord::GrandMaster)
             + QString(" (set %1, live %2)").arg(desk->isSet(DeskRecord::GrandMaster)).arg(desk->isLive(DeskRecord::GrandMaster))
             + "; " + screen());
    walk.shot("opened");

    // The fader where a hand left it, low: brushed.
    QVERIFY(pmj->set(QStringLiteral("Master"), 30));
    QTest::qWait(300);
    SEE(5, iom->grandMasterValue() == 60 && !desk->grandMasterWaiting(),
        "no desk Grand Master: the PMJ's Master low and moved takes the Grand Master at once (no pick-up)", screen());
    walk.shot("fader-low-waiting");
    if (chip != nullptr && chip->isVisible())
        walk.shot("desk-chip", chip);
    // Brought up past where the master is: picked up, and it follows.
    QVERIFY(pmj->ramp(QStringLiteral("Master"), 30, 127, 300));
    QTest::qWait(300);
    NOTE(5, !desk->grandMasterWaiting(), "brought up to the top: picked up", screen());
    walk.shot("picked-up");
    QVERIFY(pmj->ramp(QStringLiteral("Master"), 127, 64, 200));
    QTest::qWait(300);
    NOTE(5, qAbs(int(iom->grandMasterValue()) - 128) <= 3, "then it follows the fader (half way: 50 %)", screen());
    walk.shot("follows");
    iom->setGrandMasterValue(255);

    /* This computer's desk: Control ▸ Control Surfaces… ▸ All Surfaces, the
       Grand Master row given the PMJ's Master (as its Learn sets it). */
    QString why;
    const bool assigned = desk->assignRole(DeskRecord::GrandMaster, 3, 32768, &why);
    NOTE(5, assigned && desk->isLive(DeskRecord::GrandMaster), "(the desk's Grand Master set to the PMJ's Master)",
         QString("%1; desk GM: %2").arg(why, desk->stateText(DeskRecord::GrandMaster)));
    if (ControlSurfacesWindow *w = ControlSurfacesWindow::open(doc, m_app, ControlSurfacesWindow::DeskRolesTab))
    {
        QTest::qWait(300);
        walk.shot("desk-roles", w);
        NOTE(5, true, "Control ▸ Control Surfaces… ▸ All Surfaces", visibleTexts(w).join(" | "));
        w->close();
    }
    QVERIFY(pmj->set(QStringLiteral("Master"), 127));
    QTest::qWait(200);
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-gm2.qxw"), show.list);
    doc = m_app->doc();
    iom = doc->inputOutputMap();
    desk = doc->deskRecord();
    QTest::qWait(800);
    NOTE(5, desk->isLive(DeskRecord::GrandMaster), "Start (again): the show opened again, the desk's Grand Master set",
         "desk GM: " + desk->stateText(DeskRecord::GrandMaster) + "; " + screen());
    walk.shot("desk-gm-opened");
    QVERIFY(pmj->set(QStringLiteral("Master"), 30));
    QTest::qWait(300);
    NOTE(5, iom->grandMasterValue() == 255 && desk->grandMasterWaiting(),
         "desk GM: the fader low and moved: the Grand Master stays at 100 %, waiting to pick up", screen());
    walk.shot("desk-gm-fader-low");
    if (chip != nullptr && chip->isVisible())
        walk.shot("desk-gm-chip", chip);
    QVERIFY(pmj->ramp(QStringLiteral("Master"), 30, 127, 300));
    QTest::qWait(300);
    NOTE(5, !desk->grandMasterWaiting() && iom->grandMasterValue() == 255, "desk GM: brought up to the top: picked up", screen());
    walk.shot("desk-gm-picked-up");
    QVERIFY(pmj->ramp(QStringLiteral("Master"), 127, 64, 200));
    QTest::qWait(300);
    NOTE(5, qAbs(int(iom->grandMasterValue()) - 128) <= 3, "desk GM: then it follows (half way: 50 %)", screen());
    walk.shot("desk-gm-follows");
    iom->setGrandMasterValue(255);
    desk->clear(DeskRecord::GrandMaster);
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    pmj->unplug();
    pmj.reset();
    stub->m_lineNames.clear();
    stub->m_linesAreHardware = false;
    tidy(m_app);
}

/* ---- Bench step 7: ALL OFF / STOP and the fountain relays ---- */
void BenchWalk_Test::s7AllOffAndTheFountainRelays()
{
    Walk walk(m_app, "s7");
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("CoupDeGras-fountains.qxw"), show.list);
    Doc *doc = m_app->doc();
    auto behaves = [doc, &show]() {
        QStringList out;
        for (int i = 0; i < show.fountains.size(); ++i)
        {
            const Fixture *fx = doc->fixture(show.fountains.at(i));
            out << QString("%1: %2%3").arg(kFountains.at(i), Fixture::behaviourName(FixtureRest::behaviour(fx)),
                                           fx->behaviourOverridden() ? "" : " (Auto)");
        }
        return out.join(", ");
    };
    NOTE(7, true, "Start: the show just opened", where(m_app) + "; " + behaves());

    // Fixtures tab: SR Fountain Relay, Fixture Properties…, Behaves as: Switch.
    QVERIFY(clickTab(tabs, "Fixtures"));
    FixtureManager *fm = FixtureManager::instance();
    QVERIFY(fm != nullptr);
    QTreeWidget *ft = fm->m_fixtures_tree;
    QTreeWidgetItem *relay = nullptr;
    for (QTreeWidgetItemIterator it(ft); *it && relay == nullptr; ++it)
        if ((*it)->text(0) == "SR Fountain Relay")
            relay = *it;
    QVERIFY2(relay != nullptr, "no SR Fountain Relay row in the Fixtures tab");
    for (QTreeWidgetItem *p = relay->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    ft->scrollToItem(relay);
    QCoreApplication::processEvents();
    QTest::mouseClick(ft->viewport(), Qt::LeftButton, Qt::NoModifier, ft->visualItemRect(relay).center());
    QTest::qWait(200);
    QStringList heads;
    for (int c = 0; c < ft->columnCount(); ++c)
        if (!ft->isColumnHidden(c))
            heads << ft->headerItem()->text(c);
    NOTE(7, relay->isSelected(), "the Fixtures tab, SR Fountain Relay clicked",
         "columns: " + heads.join(" | ") + "; rows: " + treeRows(ft).join("  //  "));
    walk.shot("fixtures-relay");

    /* Right-click the row: Fixture Properties… from its menu. The editor
       is not modal (the rig views stay open): found by its title. */
    QStringList offered;
    QString dialogSaid;
    bool chosen = false, done = false;
    QTimer driver;
    driver.setInterval(50);
    connect(&driver, &QTimer::timeout, this, [&]() {
        if (!chosen)
        {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr)
                return;
            QAction *pick = nullptr;
            for (QAction *a : menu->actions())
            {
                if (a->isSeparator())
                    continue;
                offered << plain(a->text());
                if (plain(a->text()) == "Fixture Properties…")
                    pick = a;
            }
            walk.shot("fixture-menu", menu);
            chosen = true;
            if (pick == nullptr || !pick->isEnabled())
            {
                menu->close();
                done = true;
                driver.stop();
                return;
            }
            // Queued: the editor's own loop must not run inside this timer's callback.
            const QPoint p = menu->actionGeometry(pick).center();
            QTimer::singleShot(0, menu, [menu, p]() {
                pointTo(menu, p);
                QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, p);
            });
            return;
        }
        QWidget *dlg = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible() && w != m_app && w->windowTitle().startsWith("Fixture Properties"))
                dlg = w;
        if (dlg == nullptr || done)
            return;
        done = true;
        driver.stop();
        QComboBox *combo = dlg->findChild<QComboBox *>("fixtureBehavesAs");
        if (combo == nullptr)
        {
            dialogSaid = "no Behaves as in \"" + dlg->windowTitle() + "\"";
            dlg->close();
            return;
        }
        QString tabWas;
        if (!combo->isVisible())
            for (QTabBar *bar : dlg->findChildren<QTabBar *>())
                for (int i = 0; i < bar->count(); ++i)
                    if (plain(bar->tabText(i)) == "Fixture")
                    {
                        tabWas = plain(bar->tabText(bar->currentIndex()));
                        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(i).center());
                    }
        QCoreApplication::processEvents();
        QStringList items, tabsShown;
        for (int i = 0; i < combo->count(); ++i)
            items << combo->itemText(i);
        for (QTabBar *bar : dlg->findChildren<QTabBar *>())
            for (int i = 0; i < bar->count(); ++i)
                tabsShown << plain(bar->tabText(i)) + (i == bar->currentIndex() ? "*" : "");
        dialogSaid = QString("\"%1\", tabs %2%3: Behaves as: shows \"%4\"; its list: %5")
                         .arg(dlg->windowTitle(), tabsShown.join(" "),
                              tabWas.isEmpty() ? QString() : QString(" (opened on %1; Fixture clicked)").arg(tabWas),
                              combo->currentText(), items.join(" / "));
        walk.shot("fixture-properties", dlg);
        combo->showPopup();
        QCoreApplication::processEvents();
        QAbstractItemView *view = combo->view();
        const int sw = combo->findText("Switch");
        if (view != nullptr && sw >= 0 && view->isVisible())
        {
            walk.shot("behaves-as-list", view->window());
            const QPoint item = view->visualRect(view->model()->index(sw, 0)).center();
            pointTo(view->viewport(), item);
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, item);
            QCoreApplication::processEvents();
        }
        if (combo->currentText() != "Switch")
        {
            combo->hidePopup();
            combo->setCurrentIndex(sw);
            dialogSaid += " (Switch set directly: the list's click did not take)";
        }
        dialogSaid += QString("; now \"%1\"").arg(combo->currentText());
        walk.shot("behaves-as-switch", dlg);
        QDialogButtonBox *box = dlg->findChild<QDialogButtonBox *>();
        QPushButton *ok = box != nullptr ? box->button(QDialogButtonBox::Ok) : nullptr;
        if (ok != nullptr)
            QTest::mouseClick(ok, Qt::LeftButton);
        else
            dlg->close();
    });
    driver.start();
    {
        QWidget *vp = ft->viewport();
        const QPoint rc = ft->visualItemRect(relay).center();
        pointTo(vp, rc);
        QTest::mousePress(vp, Qt::RightButton, Qt::NoModifier, rc);
        QContextMenuEvent ev(QContextMenuEvent::Mouse, rc, vp->mapToGlobal(rc));
        QApplication::sendEvent(vp, &ev);
        QTest::mouseRelease(vp, Qt::RightButton, Qt::NoModifier, rc);
    }
    QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
    driver.stop();
    NOTE(7, offered.contains("Fixture Properties…"), "right-click ▸ Fixture Properties…", "the menu: " + offered.join(" | "));
    QVERIFY2(done, "Fixture Properties did not open");
    NOTE(7, true, "Fixture Properties", dialogSaid);
    SEE(7, FixtureRest::behaviour(doc->fixture(show.fountains.at(3))) == Fixture::SwitchBehaviour,
        "SR Fountain Relay set to Behaves as: Switch", behaves());
    NOTE(7, true, "(the Fixtures tab after)", treeRows(ft).join("  //  "));
    walk.shot("fixtures-after");

    // Operate: 0.0.4 Fountains on standby, GO.
    enterOperate(m_app, &walk, &dialogs, 7);
    if (QTest::currentTestFailed())
        return;
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    LastFrame out(doc->inputOutputMap()->universes().first());
    QTreeWidget *list = run->cueTree();
    QTreeWidgetItem *fountains = runRow(run, "0.0.4");
    QVERIFY(fountains != nullptr);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(fountains).center());
    QTest::mouseClick(run->loadButton(), Qt::LeftButton);
    QTest::mouseClick(run->goButton(), Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(out.at(kFountainAt, 4).value(0) == 255 && out.at(kFountainAt, 4).value(3) == 255, 15000);
    QTest::qWait(300);
    NOTE(7, true, "0.0.4 Fountains played (Load, GO): the fountains' DMX", fountainsSaid(out.at(kFountainAt, 4)));
    walk.shot("fountains-on");

    QToolButton *stopAll = m_app->m_showControls != nullptr ? m_app->m_showControls->stopAllButton() : nullptr;
    QVERIFY(stopAll != nullptr);
    NOTE(7, stopAll->isVisible(), "the Stop All button (ALL OFF: the desk's STOP, the pad, the phone take the same path)",
         QString("\"%1\", tooltip \"%2\"").arg(plain(stopAll->text()), stopAll->toolTip()));
    QTest::mouseClick(stopAll, Qt::LeftButton);
    QTest::qWait(1500);
    const QList<int> after = out.at(kFountainAt, 4);
    SEE(7, after.value(0) == 0 && after.value(1) == 0 && after.value(3) == 255,
        "ALL OFF: the Light fountains to 0, the Switch relay held where it was", fountainsSaid(after));
    walk.shot("after-all-off");
    QTest::qWait(1500);
    NOTE(7, true, "(3 s after ALL OFF)", fountainsSaid(out.at(kFountainAt, 4)) + "; " + where(m_app));
    NOTE(0, dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
    walk.dir.clear();
    tidy(m_app);
}

/* Operate leaves the tab in front (2026-12-22): Space on each of them. */
void BenchWalk_Test::spaceInOperateIsGoOnTheRunTabOnly()
{
    Walk walk(m_app, "spacetabs");
    DialogWatch dialogs(&walk);
    QTabWidget *tabs = m_app->m_tab;
    m_app->clearDocument();
    BenchShow show;
    buildBenchShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    saveAndOpen(m_app, &dialogs, tmp.filePath("SpaceTabs.qxw"), show.list);
    Doc *doc = m_app->doc();
    CueRunner *run = m_app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    Chaser *ch = run->chaser();
    QVERIFY(ch != nullptr);
    QStringList said;
    QObject sayCtx;     // gone with this step, early return or not
    connect(doc->showControl(), &ShowControl::commandHandled, &sayCtx,
        [&said](const QString &what, bool) { said << what; });
    QVERIFY(clickTab(tabs, "Show Tree"));
    enterOperate(m_app, &walk, &dialogs, 1);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(tabLabel(tabs, tabs->currentIndex()), QString("Show Tree"));
    QVERIFY(activate(m_app));

    auto space = [&]() {
        said.clear();
        key(m_app, true, Qt::Key_Space, Qt::NoModifier, " ");
        key(m_app, false, Qt::Key_Space, Qt::NoModifier, " ");
        QTest::qWait(400);
    };
    // Where Operate leaves you, the keyboard on the cues: no GO.
    QTreeWidget *tree = m_app->findChild<QTreeWidget *>("stTree");
    QVERIFY(tree != nullptr && tree->isVisible());
    tree->setFocus();
    space();
    QVERIFY2(said.isEmpty() && !ch->isRunning(), qPrintable("the Show Tree: " + said.join(" / ")));
    for (int i = 0; i < tabs->count(); ++i)
    {
        const QString label = tabLabel(tabs, i);
        if (label == "Run")
            continue;
        QVERIFY(clickTab(tabs, label));
        tabs->tabBar()->setFocus();
        space();
        QVERIFY2(said.isEmpty() && !ch->isRunning(), qPrintable(label + ": " + said.join(" / ")));
        QCOMPARE(tabs->currentIndex(), i);
    }
    // The Run tab, the same key and the same place for the keyboard: one GO.
    QVERIFY(clickTab(tabs, "Run"));
    tabs->tabBar()->setFocus();
    space();
    QCOMPARE(said.size(), 1);
    QVERIFY(ch->isRunning());
    walk.dir.clear();
    tidy(m_app);
}

int main(int argc, char **argv)
{
    // A home of its own (this computer's settings, its desk): nothing touches the host's.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    if (qEnvironmentVariableIsEmpty("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "240000");
    /* The I/O plugins: the real Art-Net output and the stub (a simulated
       board), and none of the host's own (its MIDI ports, its nodes). */
    QTemporaryDir plugins;
    // A link on Windows is a .lnk, which no plugin loader opens: copy them there.
    const auto place = [&plugins](const QString &file) {
        const QString to = QDir(plugins.path()).filePath(QFileInfo(file).fileName());
#ifdef Q_OS_WIN
        QFile::copy(file, to);
#else
        QFile::link(file, to);
#endif
    };
#ifdef BENCHWALK_ARTNET
    place(QStringLiteral(BENCHWALK_ARTNET));
#endif
    place(QStringLiteral(BENCHWALK_STUB));
    qputenv("QLC_IOPLUGIN_DIR", plugins.path().toLocal8Bit());
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    BenchWalk_Test test;
    return QTest::qExec(&test, argc, argv);
}
