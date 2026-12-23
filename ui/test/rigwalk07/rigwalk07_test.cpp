/*
  Q Light Controller Plus - Test Unit
  rigwalk07_test.cpp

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
#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QApplication>
#include <QListWidget>
#include <QToolButton>
#include <QPushButton>
#include <QTreeWidget>
#include <QTabWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QTabBar>
#include <QLabel>
#include <QTimer>
#include <QMenu>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QVector3D>
#include <QRegularExpression>
#include <QtTest>
#include <QWindow>
#include <algorithm>
#include <cmath>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "showtreeview.h"
#include "workbench.h"
#include "effectdesigner.h"
#include "effectbrowser.h"
#undef protected
#undef private

#include "cuerunner.h"
#include "mastertimer.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "effectscriptcache.h"
#include "monitorproperties.h"
#include "inputoutputmap.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "grouphead.h"
#include "qlcpoint.h"
#include "showcontrol.h"
#include "qlcpalette.h"
#include "righeads.h"
#include "universe.h"
#include "fixture.h"
#include "doc.h"

#include "rigwalk07_test.h"

using namespace ShowTree;

namespace
{

QString plain(QString text)
{
    return text.remove(QLatin1Char('&'));
}

/* The walk's pictures and notes: <tag>-NN-what.png after each step into
   QLC_SHOT_DIR, and <tag>-notes.txt -- each thing the step says, and what
   the screen and the DMX showed. Nothing is saved without QLC_SHOT_DIR. */
struct Walk
{
    App *app;
    QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    int n = 0;
    QStringList notes;
    QString tag;
    QString lastShot;

    Walk(App *a, const QString &prefix) : app(a), tag(prefix)
    {
        if (!dir.isEmpty())
            QDir().mkpath(dir);
    }
    void shot(const QString &what, QWidget *w = nullptr)
    {
        QCoreApplication::processEvents();
        ++n;
        lastShot = QString("%1-%2-%3.png").arg(tag).arg(n, 2, 10, QLatin1Char('0')).arg(what);
        notes << QString("        [shot %1]").arg(lastShot);
        if (dir.isEmpty())
            return;
        QWidget *of = w == nullptr ? static_cast<QWidget *>(app) : w;
        of->grab().save(QDir(dir).filePath(lastShot));
    }
    /** Step @a step: what the step says, and whether the screen agreed. */
    bool see(const QString &step, bool same, const QString &page, const QString &screen, bool expected = true)
    {
        const QString line = QString("%1 %2 | step: %3 | app: %4")
                                 .arg(step, same ? "same  " : "DIFFER", page, screen);
        notes << line;
        qInfo().noquote() << line;
        return same == expected;
    }
    void say(const QString &text)
    {
        notes << QStringLiteral("    ") + text;
        qInfo().noquote() << text;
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

#define SEE(...) QVERIFY2(walk.see(__VA_ARGS__), qPrintable(walk.notes.last()))
#define NOTE(...) walk.see(__VA_ARGS__)

QString tabLabel(QTabWidget *tabs, int i)
{
    return i < 0 ? QString() : tabs->tabBar()->tabData(i).toString();
}

/* A dialog nobody on the walk was told about: said, pictured, closed. */
struct DialogWatch
{
    QTimer timer;
    QStringList seen;
    bool paused = false;
    bool opening = false;
    Walk *walk;

    explicit DialogWatch(Walk *w) : walk(w)
    {
        timer.setInterval(100);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m == nullptr || paused || opening)
                return;
            QStringList text;
            for (QLabel *l : m->findChildren<QLabel *>())
                if (!l->text().isEmpty())
                    text << l->text();
            seen << QString("%1: %2").arg(m->windowTitle(), text.join(" / "));
            walk->shot("unexpected-dialog", m);
            m->close();
        });
        timer.start();
    }
};

/* The pointer, moved onto a point of a widget through the window system,
   as a hand's mouse moves (the bench walk's pointTo). With no cursor place
   ever set, QMenu on the Linux gate (gcc, x86_64) took the item click for
   "not moved" and closed without running Effect Palette…, so no designer
   opened; the Macs (clang, arm64) ran it. The walk moves the pointer
   before each click on a menu's button and on its item. */
void pointTo(QWidget *w, const QPoint &pos)
{
    QWindow *win = w->window()->windowHandle();
    if (win != nullptr)
        QTest::mouseMove(win, win->mapFromGlobal(w->mapToGlobal(pos)));
}

/* A menu opened by a click: pictured, its items said, and the item
   labelled @a want clicked where it is drawn. */
struct MenuDriver
{
    QTimer timer;
    QString want;
    QStringList offered;
    bool clicked = false;
    Walk *walk;
    QString shotName;

    MenuDriver(Walk *w, const QString &item, const QString &picture) : want(item), walk(w), shotName(picture)
    {
        timer.setInterval(30);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (menu == nullptr || clicked)
                return;
            offered.clear();
            QAction *hit = nullptr;
            for (QAction *a : menu->actions())
            {
                if (a->isSeparator())
                    continue;
                offered << plain(a->text()) + (a->isEnabled() ? QString() : QStringLiteral(" (greyed)"));
                if (plain(a->text()) == want)
                    hit = a;
            }
            walk->shot(shotName, menu);
            clicked = true;
            if (hit == nullptr)
            {
                menu->close();
                return;
            }
            pointTo(menu, menu->actionGeometry(hit).center());
            QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(hit).center());
        });
        timer.start();
    }
};

QString modeName(Doc *doc)
{
    return doc->mode() == Doc::Operate ? QStringLiteral("Operate") : QStringLiteral("Design");
}

QString where(App *app)
{
    QWidget *m = QApplication::activeModalWidget();
    QToolButton *mode = app->findChild<QToolButton *>("modeToggle");
    return QString("mode %1 (the mode button reads \"%2\"), the %3 tab in front, %4")
        .arg(modeName(app->doc()), mode != nullptr ? plain(mode->text()) : QString("?"),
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

/** Every visible line of text in @a w: labels, fields, numbers, buttons, lists. */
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
        {
            if (qobject_cast<QAbstractSpinBox *>(c->parentWidget()) == nullptr)
                t = "[field] " + e->text();
        }
        else if (QAbstractSpinBox *s = qobject_cast<QAbstractSpinBox *>(c))
            t = "[number] " + s->text();
        else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(c))
            t = "[button] " + plain(b->text()) + (b->isCheckable() && b->isChecked() ? " (on)" : "");
        else if (QComboBox *cb = qobject_cast<QComboBox *>(c))
            t = "[list] " + cb->currentText();
        t.remove(QRegularExpression("<[^>]*>"));
        t = t.simplified();
        if (!t.isEmpty() && t != "[button]" && t != "[field]")
            out << t;
    }
    return out;
}

void enterOperate(App *app, Walk *walk, DialogWatch *dialogs, const QString &step)
{
    QToolButton *mode = app->findChild<QToolButton *>("modeToggle");
    QVERIFY(mode != nullptr && mode->isVisible());
    const QString said = plain(mode->text());
    dialogs->paused = true;
    QTest::mouseClick(mode, Qt::LeftButton);
    QCoreApplication::processEvents();
    QPushButton *go = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(app->doc()->mode() == Doc::Operate || (go = visibleButton("preshowGoOperate")) != nullptr,
                             5000);
    if (go != nullptr)
    {
        walk->see(step, true, QString("click the mode button \"%1\"").arg(said),
                  QString("Before the House Opens came up (\"%1\"); its \"%2\" clicked")
                      .arg(go->window()->windowTitle(), plain(go->text())));
        walk->shot("before-the-house-opens", go->window());
        QTest::mouseClick(go, Qt::LeftButton);
    }
    dialogs->paused = false;
    QTRY_COMPARE(app->doc()->mode(), Doc::Operate);
    QCoreApplication::processEvents();
}

void tidy(App *app)
{
    app->doc()->masterTimer()->stopAllFunctions();
    app->slotModeDesign();
    QTest::qWait(200);
    app->clearDocument();
}

bool activate(App *app)
{
    app->activateWindow();
    app->raise();
    return QTest::qWaitForWindowActive(app, 2000);
}

QTreeWidgetItem *runRow(CueRunner *run, const QString &cue)
{
    for (QTreeWidgetItemIterator it(run->cueTree()); *it; ++it)
        if ((*it)->text(1) == cue)
            return *it;
    return nullptr;
}

/* ---- The show: the rig's names, a small one ---- */

QLCFixtureDef *loadDef(Doc *doc, const QString &path)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    if (def->loadXML(path) != QFile::NoError)
    {
        delete def;
        return nullptr;
    }
    QLCFixtureDef *known = doc->fixtureDefCache()->fixtureDef(def->manufacturer(), def->model());
    if (known != nullptr)
    {
        delete def;
        return known;
    }
    doc->fixtureDefCache()->addFixtureDef(def);
    return def;
}

/** A fixture of @a def in @a mode, standing in the 2D plan at @a xMm, @a yMm
 *  (millimetres; +X stage left, +Y downstage) and @a zM metres up. */
Fixture *place(Doc *doc, QLCFixtureDef *def, const QString &mode, const QString &name,
               quint32 universe, quint32 address, float xMm, float yMm, float zM)
{
    if (def == nullptr || def->mode(mode) == nullptr)
        return nullptr;
    Fixture *f = new Fixture(doc);
    f->setFixtureDefinition(def, def->mode(mode));
    f->setName(name);
    f->setUniverse(universe);
    f->setAddress(address);
    if (!doc->addFixture(f))
        return nullptr;
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(xMm, yMm, zM));
    return f;
}

FixtureGroup *group(Doc *doc, const QString &name, const QList<Fixture *> &members)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    doc->addFixtureGroup(g);
    for (Fixture *f : members)
        g->assignFixture(f->id());
    return g;
}

struct RigShow
{
    quint32 list = 0;
    QList<quint32> cues;
    QList<Fixture *> steps, farts, towers, matrix;
    FixtureGroup *stepBars = nullptr, *fences = nullptr, *towerBars = nullptr, *pixelMatrix = nullptr;
};

void numberCues(ShowTreeController *st, RigShow *show, const QStringList &names)
{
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
}

void startShow(Doc *doc, RigShow *show, const QStringList &cueNames)
{
    while (doc->inputOutputMap()->universesCount() < 4)
        QVERIFY(doc->inputOutputMap()->addUniverse());
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("Rig Day", Numbering::ShowPartIteration);
    show->list = st->addCueList(prod, "Production Show", ListMode::Tracking);
    numberCues(st, show, cueNames);
    st->clearUndo();
    doc->showControl()->setMainCueList(st->cueList(show->list)->chaser);
    /* Nothing leaves this computer: the show's rig network is loopback and
       no output is patched (the app loads no I/O plugin here). */
    doc->inputOutputMap()->setRigNetworks({ QStringLiteral("127.0.0.0/8") });
}

/* The set: one step row of four step bars end to end (CS1 #1-#4, 64 pixels
   each, 2.13 m long) across the stage 3.4 m from the back, 0.3 m up; the
   FART fences FART-SL-1/2 and FART-SR-1/2 (40 pixels, 1.5 m) at the sides
   downstage, 1 m up; the tower bars T1-B1/B2 and T4-B1/B2 (30 pixels,
   1.06 m) upstage at the sides, 2 m and 3.5 m up. Groups Step Bars, FART
   Fences, Tower Bars. Universes 1-2 the steps, 3 the fences, 4 the towers. */
void buildSetShow(Doc *doc, RigShow *show)
{
    QLCFixtureDef *step = loadDef(doc, QStringLiteral(RIGWALK_STEP_DEF));
    QLCFixtureDef *fart = loadDef(doc, QStringLiteral(RIGWALK_FART_DEF));
    QLCFixtureDef *bar = loadDef(doc, QStringLiteral(RIGWALK_BAR_DEF));
    QVERIFY(step != nullptr && fart != nullptr && bar != nullptr);
    for (int i = 0; i < 4; ++i)
    {
        Fixture *f = place(doc, step, "ALL", QString("CS1 #%1").arg(i + 1), quint32(i / 2), quint32((i % 2) * 192),
                           -3201.0f + 2134.0f * i, 3400.0f, 0.3f);
        QVERIFY(f != nullptr);
        show->steps << f;
    }
    const QStringList fartNames = { "FART-SL-1", "FART-SL-2", "FART-SR-1", "FART-SR-2" };
    const float fartX[] = { 5200.0f, 6800.0f, -5200.0f, -6800.0f };
    for (int i = 0; i < 4; ++i)
    {
        Fixture *f = place(doc, fart, "1 Bar", fartNames.at(i), 2, quint32(i * 120), fartX[i], 5500.0f, 1.0f);
        QVERIFY(f != nullptr);
        show->farts << f;
    }
    const QStringList towerNames = { "T1-B1", "T1-B2", "T4-B1", "T4-B2" };
    const float towerX[] = { -6000.0f, -6000.0f, 6000.0f, 6000.0f };
    const float towerZ[] = { 2.0f, 3.5f, 2.0f, 3.5f };
    for (int i = 0; i < 4; ++i)
    {
        Fixture *f = place(doc, bar, "90ch", towerNames.at(i), 3, quint32(i * 90), towerX[i], 500.0f, towerZ[i]);
        QVERIFY(f != nullptr);
        show->towers << f;
    }
    show->stepBars = group(doc, "Step Bars", show->steps);
    show->fences = group(doc, "FART Fences", show->farts);
    show->towerBars = group(doc, "Tower Bars", show->towers);
    startShow(doc, show, { "Setup", "Mirror Ball", "Bows" });
}

/* The pixel matrix: eight tower bars PM-1..PM-8 (30 pixels each) stood
   side by side as group Pixel Matrix, 8 wide and 30 high in its head
   layout, each bar's first pixel at the bottom. Universes 1-2. */
void buildMatrixShow(Doc *doc, RigShow *show)
{
    QLCFixtureDef *bar = loadDef(doc, QStringLiteral(RIGWALK_BAR_DEF));
    QVERIFY(bar != nullptr);
    for (int i = 0; i < 8; ++i)
    {
        Fixture *f = place(doc, bar, "90ch", QString("PM-%1").arg(i + 1), quint32(i / 5), quint32((i % 5) * 90),
                           -1750.0f + 500.0f * i, 1000.0f, 2.0f);
        QVERIFY(f != nullptr);
        show->matrix << f;
    }
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName("Pixel Matrix");
    doc->addFixtureGroup(g);
    g->setSize(QSize(8, 30));
    for (int b = 0; b < 8; ++b)
        for (int h = 0; h < 30; ++h)
            QVERIFY(g->assignHead(QLCPoint(b, 29 - h), GroupHead(show->matrix.at(b)->id(), h)));
    show->pixelMatrix = g;
    startShow(doc, show, { "Setup", "Veins", "Bows" });
}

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

/* ---- The DMX: each pixel's RGB as the last frame left it ---- */

struct Pixel
{
    quint32 universe = 0;
    quint32 r = 0, g = 0, b = 0;        //!< absolute channels in the universe
    QVector3D at;                       //!< metres
    QString fixture;
    int head = 0;
};

QList<Pixel> pixelsOf(Doc *doc, const QList<Fixture *> &fixtures)
{
    QList<Pixel> out;
    for (Fixture *f : fixtures)
    {
        const QVector<QVector3D> where = RigHeads::headPositions(doc, f->id());
        for (int h = 0; h < f->heads(); ++h)
        {
            const QVector<quint32> rgb = f->rgbChannels(h);
            if (rgb.size() < 3)
                continue;
            Pixel p;
            p.universe = f->universe();
            p.r = f->address() + rgb.at(0);
            p.g = f->address() + rgb.at(1);
            p.b = f->address() + rgb.at(2);
            p.at = h < where.size() ? where.at(h) : QVector3D();
            p.fixture = f->name();
            p.head = h;
            out << p;
        }
    }
    return out;
}

/** One frame: every universe's values after the functions, before GM. */
QList<QByteArray> frame(Doc *doc)
{
    QList<QByteArray> out;
    for (Universe *u : doc->inputOutputMap()->universes())
        out << u->preGMValues();
    return out;
}

QColor colourOf(const QList<QByteArray> &f, const Pixel &p)
{
    if (int(p.universe) >= f.size())
        return QColor(0, 0, 0);
    const QByteArray &u = f.at(int(p.universe));
    auto at = [&u](quint32 c) { return int(c) < u.size() ? int(uchar(u.at(int(c)))) : 0; };
    return QColor(at(p.r), at(p.g), at(p.b));
}

int levelOf(const QColor &c)
{
    return qMax(c.red(), qMax(c.green(), c.blue()));
}

struct Sample
{
    qint64 ms = 0;
    QList<QByteArray> f;
};

/** @a count frames @a everyMs apart, timed as they were taken. */
QList<Sample> sample(Doc *doc, int count, int everyMs)
{
    QList<Sample> out;
    QElapsedTimer t;
    t.start();
    for (int i = 0; i < count; ++i)
    {
        if (i > 0)
            QTest::qWait(everyMs);
        Sample s;
        s.ms = t.elapsed();
        s.f = frame(doc);
        out << s;
    }
    return out;
}

QString colourName(const QColor &c)
{
    return QString("(%1,%2,%3)").arg(c.red()).arg(c.green()).arg(c.blue());
}

/** The commonest colour of @a pixels in a frame, and the brightest. */
QString colourSummary(const QList<QByteArray> &f, const QList<Pixel> &pixels)
{
    QHash<QRgb, int> count;
    QColor brightest(0, 0, 0);
    for (const Pixel &p : pixels)
    {
        const QColor c = colourOf(f, p);
        count[c.rgb()] += 1;
        if (levelOf(c) > levelOf(brightest))
            brightest = c;
    }
    QList<QPair<int, QRgb>> by;
    for (auto it = count.constBegin(); it != count.constEnd(); ++it)
        by << qMakePair(it.value(), it.key());
    std::sort(by.begin(), by.end(), [](const QPair<int, QRgb> &a, const QPair<int, QRgb> &b) { return a.first > b.first; });
    QStringList common;
    for (int i = 0; i < by.size() && i < 3; ++i)
        common << QString("%1 x%2").arg(colourName(QColor(by.at(i).second))).arg(by.at(i).first);
    return QString("commonest %1; brightest %2").arg(common.join(", "), colourName(brightest));
}

/** A row of pixels as a person sees it: . dark, : background, o part lit, O lit. */
QString strip(const QList<QByteArray> &f, const QList<Pixel> &pixels)
{
    QString s;
    for (const Pixel &p : pixels)
    {
        const int l = levelOf(colourOf(f, p));
        s += l >= 200 ? QLatin1Char('O') : l >= 100 ? QLatin1Char('o') : l >= 8 ? QLatin1Char(':') : QLatin1Char('.');
    }
    return s;
}

/* ---- The common steps: cue, Library, + Layer, ✎ Workbench, + Effect ---- */

QTreeWidgetItem *treeItem(ShowTreeView *view, int kind, quint32 id, quint32 cueId)
{
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == kind
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id
            && (kind != ShowTreeView::LayerNode || (*it)->data(0, ShowTreeView::CueRole).toUInt() == cueId))
            return *it;
    return nullptr;
}

void clickRow(QTreeWidget *t, QTreeWidgetItem *item, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    for (QTreeWidgetItem *p = item->parent(); p != nullptr; p = p->parent())
        if (!p->isExpanded())
            t->expandItem(p);
    t->scrollToItem(item);
    QCoreApplication::processEvents();
    QTest::mouseClick(t->viewport(), Qt::LeftButton, mods, t->visualItemRect(item).center());
    QCoreApplication::processEvents();
}

QTreeWidgetItem *libraryGroup(ShowTreeView *view, quint32 gid)
{
    for (QTreeWidgetItemIterator it(view->library()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == gid)
        {
            // The one under All ▸ Fixture Groups (a group may also be in Recent).
            QStringList path;
            for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                path.prepend(p->text(0));
            if (path.contains(QStringLiteral("Fixture Groups")))
                return *it;
        }
    return nullptr;
}

QString libraryPath(QTreeWidgetItem *item)
{
    QStringList path;
    for (QTreeWidgetItem *p = item; p != nullptr; p = p->parent())
        path.prepend(p->text(0));
    return path.join(" ▸ ");
}

struct EffectWalk
{
    quint32 cue = 0;
    quint32 layer = 0;
    EffectDesigner *designer = nullptr;
    QString kept;           //!< the palette name the layer got
};

/** Steps 1-9 for either effect: the cue clicked, @a groups picked in the
 *  Library, + Layer, the layer, ✎ Workbench, + Effect ▾ ▸ Effect Palette…,
 *  the search, the row, Keep on This Layer, ↩ Show Tree. */
void addEffectToCue(App *app, Walk &walk, DialogWatch &dialogs, const RigShow &show, int cueIndex,
                    const QList<FixtureGroup *> &groups, const QString &effect, const QString &script,
                    EffectWalk *out)
{
    Q_UNUSED(dialogs)
    Doc *doc = app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);
    const quint32 cueId = show.cues.at(cueIndex);
    out->cue = cueId;
    const Cue cue = *st->cue(cueId);
    const QString cueText = QString("%1 %2").arg(cue.number, cue.name);

    // Start: the Show Tree tab clicked.
    QTabWidget *tabs = app->m_tab;
    const int stTab = tabs->indexOf(view);
    QVERIFY2(stTab >= 0, "the Show Tree is not a tab");
    QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(stTab).center());
    QTRY_COMPARE(tabs->currentIndex(), stTab);
    NOTE("start", true, "the show open (File ▸ Open Recent), qlcconsole view, Design, the Show Tree tab clicked",
         where(app));
    walk.shot("start");

    // 1: the cue.
    QTreeWidgetItem *cueRow = treeItem(view, ShowTreeView::CueNode, cueId, cueId);
    QVERIFY2(cueRow != nullptr, "the cue is not in the tree");
    clickRow(view->tree(), cueRow);
    SEE("1", view->currentCueId() == cueId, QString("click cue %1 in the tree").arg(cueText),
        QString("row \"%1\" selected; the cue has %2 layers").arg(cueRow->text(0)).arg(st->cue(cueId)->layers.size()));
    walk.shot("cue-clicked");

    // 2: the groups in the Library.
    QStringList picked;
    for (int i = 0; i < groups.size(); ++i)
    {
        QTreeWidgetItem *g = libraryGroup(view, groups.at(i)->id());
        QVERIFY2(g != nullptr, qPrintable(QString("group %1 is not under the Library's Fixture Groups").arg(groups.at(i)->name())));
        clickRow(view->library(), g, i == 0 ? Qt::NoModifier : Qt::ControlModifier);
        picked << libraryPath(g);
    }
    QStringList selected;
    for (QTreeWidgetItem *s : view->library()->selectedItems())
        selected << s->text(0);
    SEE("2", selected.size() == groups.size(),
        QString("in the Library open All ▸ Fixture Groups and click %1").arg(groups.size() == 1 ? QString("the group")
                                                                     : QString("the first group, ⌘-click the others")),
        QString("clicked %1; selected: %2").arg(picked.join(", "), selected.join(", ")));
    walk.shot("library-groups");

    // 3: + Layer.
    QToolButton *addLayer = view->m_addLayer;     // on the window's top bar, not inside the view
    QVERIFY(addLayer != nullptr);
    NOTE("3", addLayer->isVisible(), "click + Layer", QString("\"%1\" %2").arg(plain(addLayer->text()),
                                                                            addLayer->isVisible() ? "on the bar" : "hidden"));
    const int before = st->cue(cueId)->layers.size();
    QTest::mouseClick(addLayer, Qt::LeftButton, Qt::NoModifier, QPoint(addLayer->width() / 3, addLayer->height() / 2));
    QTRY_COMPARE(st->cue(cueId)->layers.size(), before + 1);
    const Layer layer = st->cue(cueId)->layers.last();
    out->layer = layer.id;
    QStringList onLayer;
    for (quint32 g : layer.target.groups)
        onLayer << doc->fixtureGroup(g)->name();
    SEE("3", layer.target.groups.size() == groups.size(), "one layer on the selected groups",
        QString("layer \"%1\" on %2").arg(st->targetLabel(layer.target), onLayer.join(", ")));
    walk.shot("layer-added");

    // 4: the layer's row, then ✎ Workbench.
    QTreeWidgetItem *layerRow = treeItem(view, ShowTreeView::LayerNode, layer.id, cueId);
    QVERIFY2(layerRow != nullptr, "the new layer has no row");
    clickRow(view->tree(), layerRow);
    QToolButton *wb = nullptr;
    for (QToolButton *b : app->findChildren<QToolButton *>(QStringLiteral("stOpenWorkbench")))
        if (wb == nullptr || b->isVisible())
            wb = b;
    QVERIFY(wb != nullptr);
    QTest::mouseClick(wb, Qt::LeftButton);
    QTRY_VERIFY(view->isWorkbenchDocked());
    Workbench *bench = view->dockedWorkbench();
    QVERIFY(bench != nullptr);
    SEE("4", bench->selectedLayer() >= 0,
        QString("click the layer row \"%1\" under the cue, then ✎ Workbench").arg(layerRow->text(0)),
        QString("the Workbench docked; its selected layer row: %1")
            .arg(bench->selectedLayer() >= 0 && bench->rows()->layerItem(bench->selectedLayer()) != nullptr
                     ? bench->rows()->layerItem(bench->selectedLayer())->text(0) : QString("none")));
    walk.shot("workbench");

    // 5: + Effect ▾ ▸ Effect Palette….
    QToolButton *addEffect = bench->findChild<QToolButton *>("workbenchAddEffect");
    QVERIFY(addEffect != nullptr && addEffect->isVisible());
    {
        MenuDriver menu(&walk, QStringLiteral("Effect Palette…"), QStringLiteral("add-effect-menu"));
        pointTo(addEffect, addEffect->rect().center());
        QTest::mouseClick(addEffect, Qt::LeftButton);
        QTRY_VERIFY(menu.clicked);
        NOTE("5", menu.offered.contains("Effect Palette…"), "click + Effect, then Effect Palette…",
             QString("\"%1\" opened: %2").arg(plain(addEffect->text()), menu.offered.join(" | ")));
    }
    QTRY_VERIFY(qobject_cast<EffectDesigner *>(bench->effectPane()) != nullptr);
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    out->designer = ed;
    QStringList targets;
    for (quint32 g : ed->targetGroups())
        targets << doc->fixtureGroup(g)->name();
    SEE("5", !ed->isBench() && ed->targetGroups().size() == groups.size(),
        "the effect designer opens in the Workbench on the layer's groups",
        QString("designer title \"%1\", on %2").arg(ed->m_title->text(), targets.join(", ")));
    walk.shot("designer-open");

    // 6: the search, then the row.
    EffectBrowser *browser = ed->m_browser;
    QVERIFY(browser != nullptr);
    QTest::mouseClick(browser->search(), Qt::LeftButton);
    QTest::keyClicks(browser->search(), effect);
    QCoreApplication::processEvents();
    QStringList rows;
    QListWidgetItem *row = nullptr;
    for (int i = 0; i < browser->list()->count(); ++i)
    {
        QListWidgetItem *it = browser->list()->item(i);
        if (it->isHidden())
            continue;
        rows << it->text();
        if (it->text() == effect && row == nullptr)
            row = it;
    }
    SEE("6", row != nullptr, QString("type \"%1\" in Search effects…").arg(effect),
        QString("the list: %1 (tab \"%2\")").arg(rows.join(" | "),
                                                 browser->tabs()->tabText(browser->tabs()->currentIndex())));
    walk.shot("search");
    browser->list()->scrollToItem(row);
    QTest::mouseClick(browser->list()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      browser->list()->visualItemRect(row).center());
    QTRY_COMPARE(ed->effectName(), effect);
    SEE("6", ed->effectName() == effect, QString("click the row \"%1\"").arg(effect),
        QString("picked: \"%1\"; the Keep on This Layer button %2").arg(ed->effectName(),
            ed->findChild<QPushButton *>("edKeep")->isEnabled() ? "enabled" : "greyed"));
    QTest::qWait(600);
    walk.shot("effect-picked");
    walk.say("the designer's settings as shown: " + visibleTexts(ed).join(" / "));

    // 7: Keep on This Layer.
    QPushButton *keep = ed->findChild<QPushButton *>("edKeep");
    QVERIFY(keep != nullptr && keep->isVisible());
    QTest::mouseClick(keep, Qt::LeftButton);
    QCoreApplication::processEvents();
    bool landed = false;
    for (const Look &l : st->cue(cueId)->layer(layer.id)->looks)
        if (isEffectKey(l.key) && !l.palettes.isEmpty())
            if (const QLCPalette *p = doc->palette(l.palettes.first()))
                if (p->scriptPath().endsWith(script))
                {
                    landed = true;
                    out->kept = p->name();
                }
    SEE("7", landed, QString("click %1").arg(plain(keep->text())),
        QString("the layer's effect: \"%1\"").arg(out->kept));
    walk.shot("kept");
    walk.say("the designer after Keep: " + visibleTexts(ed).join(" / "));

    // 8: back to the Show Tree: a ↩ button where there is one on the
    // screen, else Esc (the designer's back, as the docs say), each said.
    auto backButton = [app]() -> QAbstractButton * {
        for (QAbstractButton *b : app->findChildren<QAbstractButton *>())
            if (b->isVisible() && plain(b->text()).startsWith(QStringLiteral("↩")))
                return b;
        return nullptr;
    };
    QStringList how;
    for (int i = 0; i < 4 && view->isWorkbenchDocked(); ++i)
    {
        if (QAbstractButton *back = backButton())
        {
            how << QString("clicked \"%1\"").arg(plain(back->text()));
            QTest::mouseClick(back, Qt::LeftButton);
        }
        else
        {
            QWidget *f = QApplication::focusWidget();
            how << QString("no ↩ on the screen: Esc (focus on %1)")
                       .arg(f == nullptr ? QString("nothing")
                                         : f->objectName().isEmpty() ? QString(f->metaObject()->className())
                                                                     : f->objectName());
            // Esc where the hand is: the focused widget if it is in the
            // Workbench, else the Workbench (a click there gives it focus;
            // offscreen the window may have none).
            QWidget *to = f != nullptr && bench->isAncestorOf(f) ? f : static_cast<QWidget *>(bench);
            how.last() += QString(", sent to %1").arg(to == bench ? QString("the Workbench") : QString("that"));
            QTest::keyClick(to, Qt::Key_Escape);
        }
        QTest::qWait(300);
        how.last() += view->isWorkbenchDocked()
                          ? QString(" -> still in the Workbench (%1)")
                                .arg(qobject_cast<EffectDesigner *>(bench->effectPane()) != nullptr ? "the designer"
                                                                                                     : "its layers")
                          : QString(" -> the Show Tree's page");
        walk.shot(QString("back-%1").arg(i + 1));
    }
    QTreeWidgetItem *after = treeItem(view, ShowTreeView::LayerNode, layer.id, cueId);
    NOTE("8", !view->isWorkbenchDocked(), "back to the Show Tree (↩ Show Tree, or Esc)",
         QString("%1; the layer row reads \"%2\"").arg(how.join("; "), after != nullptr ? after->text(0) : QString("?")));
    QVERIFY2(!view->isWorkbenchDocked(), "could not leave the Workbench");
    // The layer's page, as the tree now shows it.
    if (after != nullptr)
        clickRow(view->tree(), after);
    walk.shot("layer-page");
}

/** Step 9: Operate, the cue clicked in the Run tab, Load, GO. */
void goTheCue(App *app, Walk &walk, DialogWatch &dialogs, const QString &number)
{
    enterOperate(app, &walk, &dialogs, "9");
    if (QTest::currentTestFailed())
        return;
    CueRunner *run = app->findChild<CueRunner *>("runTab");
    QVERIFY(run != nullptr);
    QTabWidget *tabs = app->m_tab;
    if (tabs->currentWidget() != run)
    {
        const int i = tabs->indexOf(run);
        if (i >= 0)
            QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(i).center());
    }
    QTreeWidgetItem *row = runRow(run, number);
    QVERIFY2(row != nullptr, "the cue is not in the Run tab");
    QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      run->cueTree()->visualItemRect(row).center());
    QTest::mouseClick(run->loadButton(), Qt::LeftButton);
    QTest::mouseClick(run->goButton(), Qt::LeftButton);
    QTest::qWait(1500);
    NOTE("9", true, QString("the mode button to Operate; in the Run tab click %1, Load, GO").arg(number), where(app));
    walk.shot("go");
}

}

void RigWalk07_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
    if (!activate(m_app))
        qWarning() << "the window did not become active";
}

void RigWalk07_Test::cleanup()
{
    tidy(m_app);
}

void RigWalk07_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

void RigWalk07_Test::mirrorBallOnTheSet()
{
    Walk walk(m_app, "mb");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    RigShow show;
    buildSetShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir dir;
    saveAndOpen(m_app, &dialogs, dir.filePath("RigDay-MirrorBall.qxw"), show.list);
    if (QTest::currentTestFailed())
        return;
    Doc *doc = m_app->doc();
    // The fixtures as the opened show has them.
    auto fixtures = [doc](const QStringList &names) {
        QList<Fixture *> out;
        for (const QString &n : names)
            for (Fixture *f : doc->fixtures())
                if (f->name() == n)
                    out << f;
        return out;
    };
    RigShow open = show;
    open.steps = fixtures({ "CS1 #1", "CS1 #2", "CS1 #3", "CS1 #4" });
    open.farts = fixtures({ "FART-SL-1", "FART-SL-2", "FART-SR-1", "FART-SR-2" });
    open.towers = fixtures({ "T1-B1", "T1-B2", "T4-B1", "T4-B2" });
    QList<FixtureGroup *> groups;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == "Step Bars" || g->name() == "FART Fences" || g->name() == "Tower Bars")
            groups << g;
    std::sort(groups.begin(), groups.end(), [](FixtureGroup *a, FixtureGroup *b) {
        const QStringList order = { "Step Bars", "FART Fences", "Tower Bars" };
        return order.indexOf(a->name()) < order.indexOf(b->name());
    });
    QCOMPARE(groups.size(), 3);
    walk.say("the show: CS1 #1-#4 (PHS Chorus Step Row 64, 64 px, 2.13 m) end to end across the stage, "
             "placed at X -3.2, -1.07, +1.07, +3.2 m (each bar's pixels run 2.13 m stage left of that), 3.4 m from the back, 0.3 m up (universes 1-2); FART-SL-1/2 at X +5.2/+6.8 m and "
             "FART-SR-1/2 at X -5.2/-6.8 m, 5.5 m downstage, 1 m up (V-Show PL-4003, 40 px, 1.5 m; universe 3); "
             "T1-B1/B2 at X -6 m and T4-B1/B2 at X +6 m, 0.5 m from the back, 2 m and 3.5 m up (YeeSite 60W bar "
             "90ch, 30 px; universe 4). +X is stage left. Groups Step Bars, FART Fences, Tower Bars. "
             "Production Show: 0.0.1 Setup, 0.0.2 Mirror Ball (empty), 0.0.3 Bows. No colour looks.");

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, open, 1, groups, QStringLiteral("Mirror Ball"),
                   QStringLiteral("mirror-ball.js"), &ew);
    if (QTest::currentTestFailed())
        return;

    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.2"));
    if (QTest::currentTestFailed())
        return;

    // The DMX: 60 frames 100 ms apart.
    QList<Pixel> steps = pixelsOf(doc, open.steps);
    std::sort(steps.begin(), steps.end(), [](const Pixel &a, const Pixel &b) { return a.at.x() < b.at.x(); });
    const QList<Pixel> farts = pixelsOf(doc, open.farts);
    const QList<Pixel> towers = pixelsOf(doc, open.towers);
    QList<Pixel> all = steps + farts + towers;
    walk.say(QString("pixels: %1 on the steps (X %2..%3 m), %4 on the fences, %5 on the tower bars")
                 .arg(steps.size()).arg(steps.isEmpty() ? 0.0 : steps.first().at.x(), 0, 'f', 2)
                 .arg(steps.isEmpty() ? 0.0 : steps.last().at.x(), 0, 'f', 2).arg(farts.size()).arg(towers.size()));
    const QList<Sample> s = sample(doc, 60, 100);
    walk.shot("running");
    QVERIFY(!steps.isEmpty());
    const double pitch = steps.size() > 1 ? (steps.last().at.x() - steps.first().at.x()) / (steps.size() - 1) : 0.0;

    // Moving at all.
    int changed = 0;
    for (int i = 1; i < s.size(); ++i)
        changed += s.at(i).f != s.at(i - 1).f ? 1 : 0;
    SEE("10", changed > s.size() / 2, "the set shows moving spots",
        QString("%1 of %2 frames 100 ms apart differ").arg(changed).arg(s.size() - 1));

    /* Which way and how fast along the step row (sorted by X, +X stage
       left): each lit spot (a run of pixels at 100 or more) followed from
       one frame to the next, 100 ms later, to the nearest spot within
       0.6 m. A spot that comes or goes (Spots, Twinkle) is not followed. */
    auto spots = [&steps, pitch](const QList<QByteArray> &f) {
        QList<double> centres;
        int from = -1;
        for (int i = 0; i <= steps.size(); ++i)
        {
            const bool on = i < steps.size() && levelOf(colourOf(f, steps.at(i))) >= 100
                            && (from < 0 || steps.at(i).at.x() - steps.at(i - 1).at.x() < 2.5 * pitch);
            if (on && from < 0)
                from = i;
            if (!on && from >= 0)
            {
                centres << (steps.at(from).at.x() + steps.at(i - 1).at.x()) / 2.0;
                from = i < steps.size() && levelOf(colourOf(f, steps.at(i))) >= 100 ? i : -1;
            }
        }
        return centres;
    };
    QList<double> speeds;
    int toLeft = 0, toRight = 0, still = 0, spotsSeen = 0;
    for (int i = 0; i + 1 < s.size(); ++i)
    {
        const QList<double> a = spots(s.at(i).f), b = spots(s.at(i + 1).f);
        spotsSeen += a.size();
        const double dt = (s.at(i + 1).ms - s.at(i).ms) / 1000.0;
        for (double x : a)
        {
            double best = 1e9;
            for (double y : b)
                if (qAbs(y - x) < qAbs(best))
                    best = y - x;
            if (qAbs(best) > 0.6 || dt <= 0)
                continue;
            speeds << best / dt;
            (best > 0.01 ? toLeft : best < -0.01 ? toRight : still) += 1;
        }
    }
    std::sort(speeds.begin(), speeds.end());
    const double median = speeds.isEmpty() ? 0.0 : speeds.at(speeds.size() / 2);
    QStringList some;
    for (int i = 0; i < speeds.size(); i += qMax(1, int(speeds.size()) / 12))
        some << QString::number(speeds.at(i), 'f', 2);
    NOTE("10", toLeft > 2 * toRight, "the spots all move the same way, toward Stage Left (+X)",
         QString("%1 spot sightings on the step row in 6 s; followed 100 ms on: %2 toward stage left, %3 toward "
                 "stage right, %4 still; speed (m/s, + = toward stage left) from slowest to fastest: %5; median "
                 "%6 m/s: a spot crosses one 2.13 m step bar in %7 s and the 8.5 m row in %8 s")
             .arg(spotsSeen).arg(toLeft).arg(toRight).arg(still).arg(some.join(' ')).arg(median, 0, 'f', 2)
             .arg(median != 0 ? 2.134 / qAbs(median) : 0.0, 0, 'f', 1)
             .arg(median != 0 ? 8.536 / qAbs(median) : 0.0, 0, 'f', 1));

    // What it looks like: the step row as text, every 500 ms.
    walk.say("the step row CS1 #1..#4 left (stage right) to right (stage left), . dark  : background  o half  O full:");
    for (int i = 0; i < s.size(); i += 5)
        walk.say(QString("  t=%1s %2").arg(s.at(i).ms / 1000.0, 4, 'f', 1).arg(strip(s.at(i).f, steps)));
    walk.say("the fences FART-SL-1 | FART-SL-2 | FART-SR-1 | FART-SR-2 (head 1 first), every 500 ms:");
    for (int i = 0; i < s.size(); i += 5)
    {
        QStringList bars;
        for (int b = 0; b < 4; ++b)
            bars << strip(s.at(i).f, farts.mid(b * 40, 40));
        walk.say(QString("  t=%1s %2").arg(s.at(i).ms / 1000.0, 4, 'f', 1).arg(bars.join(" | ")));
    }
    walk.say("the tower bars T1-B1 | T1-B2 | T4-B1 | T4-B2, every 500 ms:");
    for (int i = 0; i < s.size(); i += 5)
    {
        QStringList bars;
        for (int b = 0; b < 4; ++b)
            bars << strip(s.at(i).f, towers.mid(b * 30, 30));
        walk.say(QString("  t=%1s %2").arg(s.at(i).ms / 1000.0, 4, 'f', 1).arg(bars.join(" | ")));
    }

    // Colours: deep blue between the spots, white spots.
    const QList<QByteArray> &mid = s.at(s.size() / 2).f;
    int lit = 0, dim = 0, dark = 0;
    for (const Pixel &p : all)
    {
        const int l = levelOf(colourOf(mid, p));
        (l >= 100 ? lit : l >= 8 ? dim : dark) += 1;
    }
    const QString colours = colourSummary(mid, all);
    NOTE("10", true, "a deep blue background on every fixture, white spots",
         QString("at t=%1 s: %2 of %3 pixels lit (>= 100), %4 background (8-99), %5 dark; %6")
             .arg(s.at(s.size() / 2).ms / 1000.0, 0, 'f', 1).arg(lit).arg(all.size()).arg(dim).arg(dark).arg(colours));
    // A short bright band on a fence or tower bar: the longest lit run.
    int longest = 0;
    for (const Sample &sm : s)
        for (int b = 0; b < 8; ++b)
        {
            const QList<Pixel> bar = b < 4 ? farts.mid(b * 40, 40) : towers.mid((b - 4) * 30, 30);
            int run = 0;
            for (const Pixel &p : bar)
            {
                run = levelOf(colourOf(sm.f, p)) >= 100 ? run + 1 : 0;
                longest = qMax(longest, run);
            }
        }
    NOTE("10", longest > 0, "a fence or tower bar shows a spot as a short bright band",
         QString("the longest lit run on a fence or tower bar in 6 s: %1 pixels").arg(longest));
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
}

void RigWalk07_Test::matrixVeinsOnThePixelMatrix()
{
    Walk walk(m_app, "mv");
    DialogWatch dialogs(&walk);
    m_app->clearDocument();
    RigShow show;
    buildMatrixShow(m_app->doc(), &show);
    if (QTest::currentTestFailed())
        return;
    QTemporaryDir dir;
    saveAndOpen(m_app, &dialogs, dir.filePath("RigDay-Veins.qxw"), show.list);
    if (QTest::currentTestFailed())
        return;
    Doc *doc = m_app->doc();
    FixtureGroup *matrix = nullptr;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == "Pixel Matrix")
            matrix = g;
    QVERIFY(matrix != nullptr);
    walk.say(QString("the show: PM-1..PM-8 (YeeSite 60W RGB Pixel Light Bar 90ch, 30 px each; PM-1..5 universe 1, "
                     "PM-6..8 universe 2) stood side by side as group Pixel Matrix, %1 wide x %2 high in its head "
                     "layout, each bar's pixel 1 at the bottom row. Production Show: 0.0.1 Setup, 0.0.2 Veins "
                     "(empty), 0.0.3 Bows. No colour looks.").arg(matrix->size().width()).arg(matrix->size().height()));

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, show, 1, { matrix }, QStringLiteral("Matrix Veins"),
                   QStringLiteral("matrix-veins.js"), &ew);
    if (QTest::currentTestFailed())
        return;
    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.2"));
    if (QTest::currentTestFailed())
        return;

    // The grid as the group lays it out: row 0 the top.
    const int cols = matrix->size().width(), rows = matrix->size().height();
    QVector<Pixel> grid(cols * rows);
    QHash<quint32, QList<Pixel>> byFixture;
    for (Fixture *f : doc->fixtures())
        byFixture.insert(f->id(), pixelsOf(doc, { f }));
    const QMap<QLCPoint, GroupHead> heads = matrix->headsMap();
    for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
    {
        const QLCPoint pt = it.key();
        const GroupHead gh = it.value();
        const QList<Pixel> px = byFixture.value(gh.fxi);
        if (gh.head >= 0 && gh.head < px.size() && pt.x() < cols && pt.y() < rows)
            grid[pt.y() * cols + pt.x()] = px.at(gh.head);
    }
    // 31 frames 500 ms apart: 15 s.
    const QList<Sample> s = sample(doc, 31, 500);
    walk.shot("running");
    auto levels = [&](const QList<QByteArray> &f) {
        QVector<double> v;
        for (const Pixel &p : grid)
            v << levelOf(colourOf(f, p));
        return v;
    };
    int changed = 0;
    for (int i = 1; i < s.size(); ++i)
        changed += s.at(i).f != s.at(i - 1).f ? 1 : 0;
    SEE("10", changed > s.size() / 2, "the veins move", QString("%1 of %2 frames 500 ms apart differ").arg(changed).arg(s.size() - 1));

    // Which way: the vertical shift (rows) that best lays a frame over one
    // 3 s and 6 s later; + = the picture moved up (toward row 0).
    auto vshift = [&](const QVector<double> &a, const QVector<double> &b) {
        int best = 0;
        double bestErr = 1e300;
        for (int sh = -4; sh <= 4; ++sh)
        {
            double err = 0;
            int n = 0;
            for (int y = 4; y < rows - 4; ++y)
                for (int x = 0; x < cols; ++x)
                {
                    const double d = b.at(y * cols + x) - a.at((y + sh) * cols + x);
                    err += d * d;
                    ++n;
                }
            err /= qMax(1, n);
            if (err < bestErr)
            {
                bestErr = err;
                best = sh;
            }
        }
        return best;
    };
    QStringList sh6, sh12;
    int up = 0, down = 0;
    double rowsMoved = 0;
    int pairs = 0;
    for (int i = 0; i + 2 < s.size(); ++i)
    {
        const int a = vshift(levels(s.at(i).f), levels(s.at(i + 2).f));
        sh6 << QString::number(a);
        up += a > 0 ? 1 : 0;
        down += a < 0 ? 1 : 0;
        rowsMoved += a;
        ++pairs;
    }
    for (int i = 0; i + 4 < s.size(); i += 2)
        sh12 << QString::number(vshift(levels(s.at(i).f), levels(s.at(i + 4).f)));
    NOTE("10", up > down, "the veins rise slowly",
         QString("best vertical fit of each frame onto the one 1 s later, in pixels (+ = up): %1 -- up %2, "
                 "down %3, mean %4 pixels a second (a 30-pixel column in %5 s); 2 s later: %6")
             .arg(sh6.join(' ')).arg(up).arg(down).arg(pairs > 0 ? rowsMoved / pairs : 0.0, 0, 'f', 2)
             .arg(pairs > 0 && rowsMoved != 0 ? 30.0 / qAbs(rowsMoved / pairs) : 0.0, 0, 'f', 0)
             .arg(sh12.join(' ')));
    // The whole matrix's brightness, frame by frame: no flash.
    QStringList means;
    double maxJump = 0, last = -1;
    for (const Sample &sm : s)
    {
        const QVector<double> v = levels(sm.f);
        double m = 0;
        for (double d : v)
            m += d;
        m /= qMax(1, int(v.size()));
        means << QString::number(m, 'f', 0);
        if (last >= 0)
            maxJump = qMax(maxJump, qAbs(m - last));
        last = m;
    }
    NOTE("10", maxJump < 40, "nothing flashes or strobes",
         QString("the matrix's mean level every 500 ms: %1 (largest step %2)").arg(means.join(' ')).arg(maxJump, 0, 'f', 1));
    // Colours: the haze, the veins, white-hot cores.
    QList<Pixel> list;
    for (const Pixel &p : grid)
        list << p;
    const QList<QByteArray> &mid = s.at(s.size() / 2).f;
    int white = 0, bright = 0;
    for (const Pixel &p : list)
    {
        const QColor c = colourOf(mid, p);
        white += c.red() > 200 && c.green() > 200 && c.blue() > 200 ? 1 : 0;
        bright += levelOf(c) >= 150 ? 1 : 0;
    }
    QList<QColor> byLevel;
    for (const Pixel &p : list)
        byLevel << colourOf(mid, p);
    std::sort(byLevel.begin(), byLevel.end(), [](const QColor &a, const QColor &b) { return levelOf(a) + a.blue() > levelOf(b) + b.blue(); });
    QStringList top;
    for (int i = 0; i < byLevel.size() && top.size() < 8; ++i)
        if (!top.contains(colourName(byLevel.at(i))))
            top << colourName(byLevel.at(i));
    walk.say("the matrix's brightest colours at that moment: " + top.join(" "));
    NOTE("10", true, "dark red haze, hot pink veins, white-hot cores, a dimmer far layer",
         QString("at t=%1 s: %2; %3 of %4 pixels at 150 or more, %5 near white")
             .arg(s.at(s.size() / 2).ms / 1000.0, 0, 'f', 1).arg(colourSummary(mid, list)).arg(bright)
             .arg(list.size()).arg(white));
    // The picture as text: columns PM-1..PM-8, the top row first, at 0, 5, 10, 15 s.
    for (int i = 0; i < s.size(); i += 10)
    {
        walk.say(QString("t=%1 s, top row first, PM-1..PM-8 left to right (. dark  : haze  o half  O full):")
                     .arg(s.at(i).ms / 1000.0, 0, 'f', 1));
        for (int y = 0; y < rows; ++y)
            walk.say("  " + strip(s.at(i).f, list.mid(y * cols, cols)));
    }
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
}

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    if (qEnvironmentVariableIsEmpty("QTEST_FUNCTION_TIMEOUT"))
        qputenv("QTEST_FUNCTION_TIMEOUT", "240000");
    // No I/O plugin at all: nothing is sent anywhere.
    QTemporaryDir plugins;
    qputenv("QLC_IOPLUGIN_DIR", plugins.path().toLocal8Bit());
    EffectScriptCache::setSystemDirectoriesOverride(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts",
                                                    QString(QLC_TEST_RESOURCE_ROOT) + "rgbscripts");
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    RigWalk07_Test test;
    return QTest::qExec(&test, argc, argv);
}
