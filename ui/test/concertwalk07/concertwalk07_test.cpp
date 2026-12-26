/*
  Q Light Controller Plus - Test Unit
  concertwalk07_test.cpp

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
#include <QDoubleSpinBox>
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
#include "lookeditor.h"
#undef protected
#undef private

#include "cuerunner.h"
#include "mastertimer.h"
#include "showtreecontroller.h"
#include "showtreemodel.h"
#include "effectscriptcache.h"
#include "effectinstance.h"
#include "effectscriptrunner.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "monitorproperties.h"
#include "inputoutputmap.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "qlcphysical.h"
#include "fixturegroup.h"
#include "grouphead.h"
#include "qlcpoint.h"
#include "showcontrol.h"
#include "qlcpalette.h"
#include "righeads.h"
#include "universe.h"
#include "fixture.h"
#include "doc.h"

#include "concertwalk07_test.h"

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
            // The one under All ▸ Fixture Groups (a group may also be in Recent):
            // that folder's path is "Groups" whatever its heading reads.
            for (QTreeWidgetItem *p = (*it)->parent(); p != nullptr; p = p->parent())
                if (p->data(0, ShowTreeView::PathRole).toString() == QLatin1String("Groups"))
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


struct ConcertShow
{
    quint32 list = 0;
    QList<quint32> cues;
};

void numberCues(ShowTreeController *st, ConcertShow *show, const QStringList &names)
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

void startShow(Doc *doc, ConcertShow *show, const QStringList &cueNames)
{
    while (doc->inputOutputMap()->universesCount() < 8)
        QVERIFY(doc->inputOutputMap()->addUniverse());
    ShowTreeController *st = doc->showTree();
    const quint32 prod = st->addProduction("Dance Hysteria", Numbering::ShowPartIteration);
    show->list = st->addCueList(prod, "Production Show", ListMode::Tracking);
    numberCues(st, show, cueNames);
    st->clearUndo();
    doc->showControl()->setMainCueList(st->cueList(show->list)->chaser);
    /* Nothing leaves this computer: the show's rig network is loopback and
       no output is patched (the app loads no I/O plugin here). */
    doc->inputOutputMap()->setRigNetworks({ QStringLiteral("127.0.0.0/8") });
}

/* A group laid out as a matrix: @a members side by side, @a perColumn bars
   stacked in each column (the first at the bottom), each bar's first pixel
   at its bottom. */
FixtureGroup *matrixGroup(Doc *doc, const QString &name, const QList<Fixture *> &members, int perColumn)
{
    FixtureGroup *g = new FixtureGroup(doc);
    g->setName(name);
    doc->addFixtureGroup(g);
    const int heads = members.isEmpty() ? 0 : members.first()->heads();
    const int cols = (members.size() + perColumn - 1) / perColumn;
    const int rows = heads * perColumn;
    g->setSize(QSize(cols, rows));
    for (int i = 0; i < members.size(); ++i)
    {
        const int col = i / perColumn, stack = i % perColumn;
        for (int h = 0; h < heads; ++h)
            g->assignHead(QLCPoint(col, rows - 1 - (stack * heads + h)), GroupHead(members.at(i)->id(), h));
    }
    return g;
}

/* The DanceHysteria-0.1 names for what each effect runs on.
   - TrussInt: T1-B1/B2 .. T4-B1/B2 (YeeSite 60W RGB Pixel Light Bar 90ch,
     30 px), the B1 bar under the B2 on each truss, 4 trusses across: a
     matrix 4 wide and 60 high (as the show's TrussInt is).
   - Steps: the step rows US1t-US4t, CS1t-CS4t, DS1t-DS4t (PHS Chorus Step
     Row 64 Heads, 2.13 m), each row of four end to end across the stage;
     US highest and furthest upstage (1.2 m up, 1.5 m from the back), CS
     0.8 m up at 2.5 m, DS 0.4 m up at 3.5 m. A matrix 256 wide, 3 high.
   - UST: UST-1..UST-8 (Junman Two Arm LED Beam, 15 Channel: two heads
     each), in a line 1 m apart across the upstage truss, 4 m up.
   - Lasers: AT1-LZ, AT2-LZ (Starry Laser Sky Light, 7 Channel) and AT1-PLZ
     (Branson Laser Moving Head, 16CH), the show's own definitions; and
     a stand-in with a pattern channel, "Pattern Laser" (Chauvet Scorpion
     Dual, 10-Channel), as a laser the effect is made for. */
struct Rig
{
    QList<Fixture *> truss, steps, beams, lasers, patternLaser;
};

void buildConcertShow(Doc *doc, ConcertShow *show, Rig *rig)
{
    QLCFixtureDef *bar = loadDef(doc, QStringLiteral(CONCERT_BAR_DEF));
    QLCFixtureDef *step = loadDef(doc, QStringLiteral(CONCERT_STEP_DEF));
    QLCFixtureDef *beam = loadDef(doc, QStringLiteral(CONCERT_BEAM_DEF));
    QLCFixtureDef *sky = loadDef(doc, QStringLiteral(CONCERT_SKY_DEF));
    QLCFixtureDef *plz = loadDef(doc, QStringLiteral(CONCERT_PLZ_DEF));
    QLCFixtureDef *scorpion = loadDef(doc, QStringLiteral(CONCERT_SCORPION_DEF));
    QVERIFY(bar && step && beam && sky && plz && scorpion);

    // Universe 1: the trusses' bars (8 x 90 = 720: 5 in 1, 3 in 2).
    for (int t = 0; t < 4; ++t)
        for (int b = 0; b < 2; ++b)
        {
            const int i = t * 2 + b;
            Fixture *f = place(doc, bar, "90ch", QString("T%1-B%2").arg(t + 1).arg(b + 1), quint32(i / 5),
                               quint32((i % 5) * 90), -4500.0f + 3000.0f * t, 500.0f, 1.0f + 1.06f * b);
            QVERIFY(f != nullptr);
            rig->truss << f;
        }
    // Universes 3-8: the step rows, two bars (192 channels each) a universe.
    const QStringList rows = { "US", "CS", "DS" };
    const float rowY[] = { 1500.0f, 2500.0f, 3500.0f };
    const float rowZ[] = { 1.2f, 0.8f, 0.4f };
    for (int r = 0; r < 3; ++r)
        for (int i = 0; i < 4; ++i)
        {
            const int n = r * 4 + i;
            Fixture *f = place(doc, step, "ALL", QString("%1%2t").arg(rows.at(r)).arg(i + 1), quint32(2 + n / 2),
                               quint32((n % 2) * 192), -4268.0f + 2134.0f * i, rowY[r], rowZ[r]);
            QVERIFY(f != nullptr);
            rig->steps << f;
        }
    // Universe 2 (after the trusses' 270): the two-arm beams, 15 channels each.
    for (int i = 0; i < 8; ++i)
    {
        Fixture *f = place(doc, beam, "15 Channel", QString("UST-%1").arg(i + 1), 1, quint32(300 + i * 15),
                           -3500.0f + 1000.0f * i, 300.0f, 4.0f);
        QVERIFY(f != nullptr);
        rig->beams << f;
    }
    // Universe 2 again: the lasers.
    {
        Fixture *a = place(doc, sky, "7 Channel", "AT1-LZ", 1, 440, -5000.0f, 500.0f, 3.0f);
        Fixture *b = place(doc, sky, "7 Channel", "AT2-LZ", 1, 450, 5000.0f, 500.0f, 3.0f);
        Fixture *c = place(doc, plz, "16CH", "AT1-PLZ", 1, 460, 0.0f, 500.0f, 3.0f);
        Fixture *d = place(doc, scorpion, "10-Channel", "Pattern Laser", 1, 480, 0.0f, 400.0f, 3.5f);
        QVERIFY(a && b && c && d);
        // A class 2 for the stand-in: with none given it is a hazard, which
        // takes only its cue's own levels, never an effect's.
        QLCPhysical ph = d->fixtureDef()->physical();
        ph.setLaserClass(QLCPhysical::LaserClass2);
        d->fixtureDef()->setPhysical(ph);
        rig->lasers << a << b << c;
        rig->patternLaser << d;
    }
    matrixGroup(doc, "TrussInt", rig->truss, 2);
    {
        FixtureGroup *g = new FixtureGroup(doc);
        g->setName("Steps");
        doc->addFixtureGroup(g);
        g->setSize(QSize(256, 3));
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < 4; ++i)
                for (int h = 0; h < 64; ++h)
                    g->assignHead(QLCPoint(i * 64 + h, r), GroupHead(rig->steps.at(r * 4 + i)->id(), h));
    }
    group(doc, "UST", rig->beams);
    group(doc, "Lasers", rig->lasers);
    group(doc, "Pattern Laser", rig->patternLaser);
    startShow(doc, show, { "Walk In", "Zips", "Climb", "Shapes", "Lasers", "Pattern Laser", "Bows" });
}


int valueAt(const QList<QByteArray> &f, quint32 universe, quint32 channel)
{
    if (int(universe) >= f.size() || int(channel) >= f.at(int(universe)).size())
        return -1;
    return int(uchar(f.at(int(universe)).at(int(channel))));
}

/* ---- The designer's settings, set the way a hand sets them ---- */

/** A list setting: click its list, then the item in the list that opens. */
bool setChoice(Walk &walk, QWidget *root, const QString &param, const QString &value, const QString &step)
{
    QComboBox *cb = nullptr;
    for (QComboBox *c : root->findChildren<QComboBox *>(QStringLiteral("effectParam_") + param))
        if (c->isVisible())
            cb = c;
    if (cb == nullptr)
    {
        walk.see(step, false, QString("set %1 to \"%2\"").arg(param, value), "no such list on the screen");
        return false;
    }
    const int idx = cb->findText(value);
    if (idx < 0)
    {
        QStringList items;
        for (int i = 0; i < cb->count(); ++i)
            items << cb->itemText(i);
        walk.see(step, false, QString("set %1 to \"%2\"").arg(param, value),
                 QString("the list has: %1").arg(items.join(" | ")));
        return false;
    }
    pointTo(cb, cb->rect().center());
    QTest::mouseClick(cb, Qt::LeftButton);
    QElapsedTimer t;
    t.start();
    while (!cb->view()->isVisible() && t.elapsed() < 2000)
        QTest::qWait(20);
    QString how;
    if (cb->view()->isVisible())
    {
        QAbstractItemView *v = cb->view();
        const QModelIndex mi = cb->model()->index(idx, cb->modelColumn(), cb->rootModelIndex());
        v->scrollTo(mi);
        QCoreApplication::processEvents();
        const QPoint at = v->visualRect(mi).center();
        pointTo(v->viewport(), at);
        QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        how = "its list opened; the item clicked";
    }
    else
    {
        cb->setCurrentIndex(idx);
        how = "its list did not open: set directly";
    }
    t.restart();
    while (cb->currentIndex() != idx && t.elapsed() < 1000)
        QTest::qWait(20);
    if (cb->view()->isVisible())
        cb->hidePopup();
    QCoreApplication::processEvents();
    return walk.see(step, cb->currentText() == value, QString("set %1 to \"%2\"").arg(param, value),
                    QString("%1; it reads \"%2\"").arg(how, cb->currentText()));
}

/** A number setting: click its field, select what is there, type, Return. */
bool setNumber(Walk &walk, QWidget *root, const QString &param, double value, const QString &step)
{
    QDoubleSpinBox *sb = nullptr;
    for (QDoubleSpinBox *s : root->findChildren<QDoubleSpinBox *>(QStringLiteral("effectParam_") + param))
        if (s->isVisible())
            sb = s;
    if (sb == nullptr)
    {
        walk.see(step, false, QString("set %1 to %2").arg(param).arg(value), "no such field on the screen");
        return false;
    }
    QLineEdit *e = sb->findChild<QLineEdit *>();
    QWidget *to = e != nullptr ? static_cast<QWidget *>(e) : static_cast<QWidget *>(sb);
    pointTo(to, to->rect().center());
    QTest::mouseClick(to, Qt::LeftButton);
    if (e != nullptr)
        e->selectAll();
    QTest::keyClicks(to, QString::number(value));
    QTest::keyClick(to, Qt::Key_Return);
    QCoreApplication::processEvents();
    return walk.see(step, qAbs(sb->value() - value) < 1e-6, QString("set %1 to %2").arg(param).arg(value),
                    QString("the field reads \"%1\"").arg(sb->text()));
}

/** What the browser's row preview shows of @a script over a second. */
QString previewSays(EffectBrowser *browser, const QString &scriptPath)
{
    QStringList out;
    QSet<QString> seen;
    int lit = 0;
    QString kind;
    for (int i = 0; i < 6; ++i)
    {
        if (i > 0)
            QTest::qWait(200);
        const EffectBrowser::Preview p = browser->previewFrame(scriptPath);
        kind = p.kind == EffectBrowser::Preview::Matrix ? QString("a %1 x %2 box").arg(p.cols).arg(p.rows)
               : p.kind == EffectBrowser::Preview::Position ? QString("%1 heads' aim").arg(p.spots.size())
               : p.kind == EffectBrowser::Preview::Beam ? QString("%1 beams").arg(p.beams.size())
               : p.kind == EffectBrowser::Preview::Gobo ? QString("gobo slots")
               : QString("a strip of %1 lights").arg(p.lights.size());
        QString sig;
        int on = 0;
        for (const QColor &c : p.lights)
        {
            if (levelOf(c) >= 32)
                ++on;
            sig += levelOf(c) >= 200 ? 'O' : levelOf(c) >= 32 ? 'o' : '.';
        }
        for (const QPointF &s : p.spots)
            sig += QString("(%1,%2)").arg(s.x(), 0, 'f', 2).arg(s.y(), 0, 'f', 2);
        for (double b : p.beams)
            sig += QString("[%1]").arg(b, 0, 'f', 2);
        lit = qMax(lit, on);
        seen.insert(sig);
    }
    return QString("%1; %2 of the frames different over 1 s; at most %3 lights lit")
        .arg(kind).arg(seen.size()).arg(lit);
}

struct EffectWalk
{
    quint32 cue = 0;
    quint32 layer = 0;
    EffectDesigner *designer = nullptr;
    QString kept;           //!< the palette name the layer got
    QString preview;        //!< what the row's preview showed
    QString tab;            //!< the tab the effect was found on
    bool showAll = false;   //!< Show All Effects was needed to reach it
};

struct Setting
{
    QString param;
    QString choice;         //!< a list's item, or empty for a number
    double number = 0;
};

/** The steps for any effect: the cue clicked, @a groups picked in the
 *  Library, + Layer, the layer, ✎ Workbench, + Effect ▾ ▸ Effect Palette…,
 *  the tab @a tab, the effect's row, its settings, Keep on This Layer,
 *  ↩ Show Tree. */
void addEffectToCue(App *app, Walk &walk, DialogWatch &dialogs, const ConcertShow &show, int cueIndex,
                    const QList<FixtureGroup *> &groups, const QString &tab, const QString &effect,
                    const QString &script, const QList<Setting> &settings, EffectWalk *out)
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
        QVERIFY2(g != nullptr, qPrintable(QString("group %1 is not under the Library's Groups").arg(groups.at(i)->name())));
        clickRow(view->library(), g, i == 0 ? Qt::NoModifier : Qt::ControlModifier);
        picked << libraryPath(g);
    }
    QStringList selected;
    for (QTreeWidgetItem *s : view->library()->selectedItems())
        selected << s->text(0);
    SEE("2", selected.size() == groups.size(), "in the Library open All ▸ Groups and click the group",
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
    SEE("3", layer.target.groups.size() == groups.size(), "one layer on the selected group",
        QString("layer \"%1\"").arg(st->targetLabel(layer.target)));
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
        "the Workbench docked, the layer selected");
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
    SEE("5", !ed->isBench() && ed->targetGroups().size() == groups.size(),
        "the effect designer opens in the Workbench on the layer's group",
        QString("designer title \"%1\"").arg(ed->m_title->text()));
    walk.shot("designer-open");

    // 6: the tab, then the row.
    EffectBrowser *browser = ed->m_browser;
    QVERIFY(browser != nullptr);
    QTabBar *bar = browser->tabs();
    int ti = -1;
    for (int i = 0; i < bar->count(); ++i)
        if (bar->tabText(i) == tab)
            ti = i;
    if (ti < 0 && browser->showAllButton() != nullptr && browser->showAllButton()->isVisible())
    {
        /* The list holds only the effects that fit the layer's lights: no
           tab of that name means none of its effects fit them. Said, then
           Show All Effects, as someone would to reach it anyway. */
        NOTE("6", false, QString("click the %1 tab").arg(tab),
             QString("no %1 tab for these lights; the tabs: %2").arg(tab, browser->tabNames().join(" | ")));
        walk.shot("no-tab");
        QToolButton *all = browser->showAllButton();
        pointTo(all, all->rect().center());
        QTest::mouseClick(all, Qt::LeftButton);
        QCoreApplication::processEvents();
        for (int i = 0; i < bar->count(); ++i)
            if (bar->tabText(i) == tab)
                ti = i;
        out->showAll = true;
    }
    SEE("6", ti >= 0, QString("click the %1 tab").arg(tab), QString("the tabs: %1").arg(browser->tabNames().join(" | ")));
    pointTo(bar, bar->tabRect(ti).center());
    QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(ti).center());
    QTRY_COMPARE(bar->currentIndex(), ti);
    out->tab = tab;
    QStringList rows;
    QListWidgetItem *row = nullptr;
    for (int i = 0; i < browser->list()->count(); ++i)
    {
        QListWidgetItem *it = browser->list()->item(i);
        if (it->isHidden())
            continue;
        rows << it->text().section('\n', 0, 0);
        if (it->text().section('\n', 0, 0) == effect && row == nullptr)
            row = it;
    }
    SEE("6", row != nullptr, QString("%1 is on the %2 tab").arg(effect, tab),
        QString("the %1 tab lists: %2").arg(tab, rows.join(" | ")));
    walk.shot("tab");
    browser->list()->scrollToItem(row);
    QCoreApplication::processEvents();
    const QPoint rowAt = browser->list()->visualItemRect(row).center();
    pointTo(browser->list()->viewport(), rowAt);
    QTest::mouseClick(browser->list()->viewport(), Qt::LeftButton, Qt::NoModifier, rowAt);
    QTRY_COMPARE(ed->effectName(), effect);
    SEE("6", ed->effectName() == effect, QString("click the row \"%1\"").arg(effect),
        QString("picked: \"%1\"").arg(ed->effectName()));
    QTest::qWait(400);
    walk.shot("effect-picked");
    out->preview = previewSays(browser, doc->effectScriptRunner()->cache()->scriptPath(effect));
    walk.say("the row's preview: " + out->preview);
    walk.say("the designer's settings as shown: " + visibleTexts(ed->m_look).join(" / "));

    // 7: the settings.
    for (const Setting &s : settings)
    {
        if (!s.choice.isEmpty())
            setChoice(walk, ed, s.param, s.choice, "7");
        else
            setNumber(walk, ed, s.param, s.number, "7");
        QTest::qWait(150);
    }
    walk.shot("settings");
    walk.say("the settings after: " + visibleTexts(ed->m_look).join(" / "));

    // 8: Keep on This Layer.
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
    SEE("8", landed, QString("click %1").arg(plain(keep->text())), QString("the layer's effect: \"%1\"").arg(out->kept));
    walk.shot("kept");

    // 9: back to the Show Tree: ↩ where there is one, else Esc.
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
            QWidget *to = f != nullptr && bench->isAncestorOf(f) ? f : static_cast<QWidget *>(bench);
            how << "Esc";
            QTest::keyClick(to, Qt::Key_Escape);
        }
        QTest::qWait(300);
    }
    NOTE("9", !view->isWorkbenchDocked(), "back to the Show Tree (↩ Show Tree, or Esc)", how.join("; "));
    QVERIFY2(!view->isWorkbenchDocked(), "could not leave the Workbench");
    walk.shot("back");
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


void ConcertWalk07_Test::initTestCase()
{
    m_app = new App();
    m_app->init();
    m_app->resize(1440, 900);
    m_app->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_app));
    if (!activate(m_app))
        qWarning() << "the window did not become active";
}

void ConcertWalk07_Test::cleanup()
{
    tidy(m_app);
}

void ConcertWalk07_Test::cleanupTestCase()
{
    delete m_app;
    m_app = nullptr;
}

namespace
{

/** The show built, saved, opened by File ▸ Open Recent; the opened show's
 *  fixtures by name. */
bool openConcertShow(App *app, Walk &walk, DialogWatch &dialogs, QTemporaryDir &dir, ConcertShow *show,
                     const QString &file)
{
    app->clearDocument();
    Rig rig;
    buildConcertShow(app->doc(), show, &rig);
    if (QTest::currentTestFailed())
        return false;
    saveAndOpen(app, &dialogs, dir.filePath(file), show->list);
    if (QTest::currentTestFailed())
        return false;
    walk.say("the show (DanceHysteria-0.1's names): TrussInt = T1-B1/B2..T4-B1/B2 (YeeSite 60W RGB Pixel Light "
             "Bar 90ch, 30 px), B1 under B2 on each of 4 trusses, a matrix 4 wide x 60 high; Steps = US1t-US4t "
             "(1.2 m up, 1.5 m from the back), CS1t-CS4t (0.8 m, 2.5 m), DS1t-DS4t (0.4 m, 3.5 m) (PHS Chorus "
             "Step Row 64 Heads), a matrix 256 x 3; UST = UST-1..8 (Junman Two Arm LED Beam, 15 Channel, two "
             "heads each) 1 m apart, 4 m up; Lasers = AT1-LZ, AT2-LZ (Starry Laser Sky Light, 7 Channel) and "
             "AT1-PLZ (Branson Laser Moving Head, 16CH), the show's own definitions; Pattern Laser (Chauvet "
             "Scorpion Dual, 10-Channel: a laser with a Pattern Selection channel). Production Show: 0.0.1 Walk "
             "In, 0.0.2 Zips, 0.0.3 Climb, 0.0.4 Shapes, 0.0.5 Lasers, 0.0.6 Pattern Laser, 0.0.7 Bows; all "
             "empty. No colour looks. No output patched: nothing is sent anywhere.");
    return true;
}

FixtureGroup *groupNamed(Doc *doc, const QString &name)
{
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == name)
            return g;
    return nullptr;
}

QList<Fixture *> fixturesNamed(Doc *doc, const QStringList &names)
{
    QList<Fixture *> out;
    for (const QString &n : names)
        for (Fixture *f : doc->fixtures())
            if (f->name() == n)
                out << f;
    return out;
}

/** The group's pixels as its layout has them: grid[y][x], y 0 the top. */
QVector<QVector<Pixel>> gridOf(Doc *doc, FixtureGroup *g)
{
    const int cols = g->size().width(), rows = g->size().height();
    QVector<QVector<Pixel>> grid(rows, QVector<Pixel>(cols));
    QHash<quint32, QList<Pixel>> byFixture;
    for (Fixture *f : doc->fixtures())
        byFixture.insert(f->id(), pixelsOf(doc, { f }));
    const QMap<QLCPoint, GroupHead> heads = g->headsMap();
    for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
    {
        const QList<Pixel> px = byFixture.value(it.value().fxi);
        if (it.value().head >= 0 && it.value().head < px.size() && it.key().x() < cols && it.key().y() < rows)
            grid[it.key().y()][it.key().x()] = px.at(it.value().head);
    }
    return grid;
}

}

void ConcertWalk07_Test::matrixZipsOnTrussInt()
{
    Walk walk(m_app, "zips");
    DialogWatch dialogs(&walk);
    QTemporaryDir dir;
    ConcertShow show;
    if (!openConcertShow(m_app, walk, dialogs, dir, &show, "DanceHysteria-Zips.qxw"))
        return;
    Doc *doc = m_app->doc();
    FixtureGroup *truss = groupNamed(doc, "TrussInt");
    QVERIFY(truss != nullptr);

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, show, 1, { truss }, QStringLiteral("Pixels"), QStringLiteral("Matrix Zips"),
                   QStringLiteral("matrix-zips.js"),
                   { { "pattern", "Back and forth" }, { "direction", "Upward" } }, &ew);
    if (QTest::currentTestFailed())
        return;
    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.2"));
    if (QTest::currentTestFailed())
        return;

    const QVector<QVector<Pixel>> grid = gridOf(doc, truss);
    const int rows = grid.size(), cols = rows > 0 ? grid.first().size() : 0;
    const QList<Sample> s = sample(doc, 40, 100);
    walk.shot("running");
    // Each frame: the height of the brightest row (0 = the bottom), and how many pixels are lit.
    QStringList heights;
    QList<int> hs;
    int white = 0, lit = 0, framesLit = 0;
    for (const Sample &x : s)
    {
        int best = -1, bestLevel = 0, on = 0;
        for (int y = 0; y < rows; ++y)
        {
            int rowLevel = 0;
            for (int c = 0; c < cols; ++c)
            {
                const QColor col = colourOf(x.f, grid[y][c]);
                rowLevel = qMax(rowLevel, levelOf(col));
                if (levelOf(col) >= 100)
                    ++on;
                if (col.red() >= 200 && col.green() >= 200 && col.blue() >= 200)
                    ++white;
            }
            if (rowLevel > bestLevel)
            {
                bestLevel = rowLevel;
                best = rows - 1 - y;
            }
        }
        lit = qMax(lit, on);
        if (bestLevel >= 100)
            ++framesLit;
        hs << (bestLevel >= 100 ? best : -1);
        heights << (bestLevel >= 100 ? QString::number(best) : QString("-"));
    }
    int ups = 0, downs = 0;
    for (int i = 1; i < hs.size(); ++i)
        if (hs.at(i) >= 0 && hs.at(i - 1) >= 0)
        {
            if (hs.at(i) > hs.at(i - 1))
                ++ups;
            else if (hs.at(i) < hs.at(i - 1))
                ++downs;
        }
    walk.say(QString("the brightest row's height (0 = the bottom of 60), every 100 ms for 4 s: %1")
                 .arg(heights.join(" ")));
    walk.say(QString("frames with a lit row: %1 of %2; steps up %3, steps down %4; at most %5 of %6 pixels lit; "
                     "near-white pixel-frames %7; mid-run colours: %8")
                 .arg(framesLit).arg(s.size()).arg(ups).arg(downs).arg(lit).arg(rows * cols).arg(white)
                 .arg(colourSummary(s.at(s.size() / 2).f, pixelsOf(doc, fixturesNamed(doc, {
                     "T1-B1", "T1-B2", "T2-B1", "T2-B2", "T3-B1", "T3-B2", "T4-B1", "T4-B2" })))));
    NOTE("10", framesLit > 0 && ups > 0 && downs > 0, "On stage: white flashes zip up the trusses and back",
         QString("%1 frames lit, %2 steps up, %3 down").arg(framesLit).arg(ups).arg(downs));
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    QVERIFY2(framesLit > 0, "Matrix Zips lit nothing on TrussInt");
    walk.write();
}

void ConcertWalk07_Test::stepClimbOnTheSteps()
{
    Walk walk(m_app, "climb");
    DialogWatch dialogs(&walk);
    QTemporaryDir dir;
    ConcertShow show;
    if (!openConcertShow(m_app, walk, dialogs, dir, &show, "DanceHysteria-Climb.qxw"))
        return;
    Doc *doc = m_app->doc();
    FixtureGroup *steps = groupNamed(doc, "Steps");
    QVERIFY(steps != nullptr);

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, show, 2, { steps }, QStringLiteral("Pixels"), QStringLiteral("Step Climb"),
                   QStringLiteral("step-climb.js"), { { "climb", "1 beat" } }, &ew);
    if (QTest::currentTestFailed())
        return;
    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.3"));
    if (QTest::currentTestFailed())
        return;

    const QStringList names = { "DS", "CS", "US" };       // low to high
    QList<QList<Pixel>> row;
    for (const QString &r : names)
        row << pixelsOf(doc, fixturesNamed(doc, { r + "1t", r + "2t", r + "3t", r + "4t" }));
    const QList<Sample> s = sample(doc, 40, 100);
    walk.shot("running");
    QStringList seq;
    QStringList levels;
    QString last;
    int changes = 0, upward = 0;
    for (const Sample &x : s)
    {
        int best = -1, bestLevel = 0;
        QStringList lv;
        for (int r = 0; r < 3; ++r)
        {
            int sum = 0;
            for (const Pixel &p : row.at(r))
                sum += levelOf(colourOf(x.f, p));
            const int avg = row.at(r).isEmpty() ? 0 : sum / row.at(r).size();
            lv << QString::number(avg);
            if (avg > bestLevel)
            {
                bestLevel = avg;
                best = r;
            }
        }
        levels << lv.join("/");
        const QString now = bestLevel >= 32 ? names.at(best) : QString("-");
        if (!seq.isEmpty() && now != last)
        {
            ++changes;
            const int a = names.indexOf(last), b = names.indexOf(now);
            if (a >= 0 && b == a + 1)
                ++upward;
        }
        seq << now;
        last = now;
    }
    walk.say(QString("the brightest step row, every 100 ms for 4 s (DS lowest, US highest): %1").arg(seq.join(" ")));
    walk.say(QString("each row's average level DS/CS/US, every 100 ms: %1").arg(levels.join("  ")));
    walk.say(QString("mid-run colours on the steps: %1")
                 .arg(colourSummary(s.at(s.size() / 2).f, row.at(0) + row.at(1) + row.at(2))));
    NOTE("10", upward >= 2, "On stage: light climbs DS, CS, US a row at a time and drops back",
         QString("%1 changes of row, %2 of them one row up").arg(changes).arg(upward));
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    QVERIFY2(changes > 0, "Step Climb did not move between the step rows");
    walk.write();
}

void ConcertWalk07_Test::beamShapesOnTheUpstageBeams()
{
    Walk walk(m_app, "shapes");
    DialogWatch dialogs(&walk);
    QTemporaryDir dir;
    ConcertShow show;
    if (!openConcertShow(m_app, walk, dialogs, dir, &show, "DanceHysteria-Shapes.qxw"))
        return;
    Doc *doc = m_app->doc();
    FixtureGroup *ust = groupNamed(doc, "UST");
    QVERIFY(ust != nullptr);

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, show, 3, { ust }, QStringLiteral("Movement"), QStringLiteral("Beam Shapes"),
                   QStringLiteral("beam-shapes.js"),
                   { { "shape", "Fan" }, { "then", "Curtain" }, { "division", "Every beat" } }, &ew);
    if (QTest::currentTestFailed())
        return;
    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.4"));
    if (QTest::currentTestFailed())
        return;

    struct Head { Fixture *f; int head; quint32 pan, tilt; };
    QList<Head> heads;
    for (Fixture *f : fixturesNamed(doc, { "UST-1", "UST-2", "UST-3", "UST-4", "UST-5", "UST-6", "UST-7", "UST-8" }))
        for (int h = 0; h < f->heads(); ++h)
            heads << Head{ f, h, f->channelNumber(QLCChannel::Pan, QLCChannel::MSB, h),
                           f->channelNumber(QLCChannel::Tilt, QLCChannel::MSB, h) };
    const QList<Sample> s = sample(doc, 40, 100);
    walk.shot("running");
    QStringList spreads;
    QSet<QString> distinct;
    int minSpread = 256, maxSpread = -1;
    for (const Sample &x : s)
    {
        int lo = 256, hi = -1;
        QStringList pans;
        for (const Head &h : heads)
        {
            if (h.pan == QLCChannel::invalid())
                continue;
            const int v = valueAt(x.f, h.f->universe(), h.f->address() + h.pan);
            lo = qMin(lo, v);
            hi = qMax(hi, v);
            pans << QString::number(v);
        }
        distinct.insert(pans.join(","));
        const int spread = hi >= 0 ? hi - lo : -1;
        minSpread = qMin(minSpread, spread);
        maxSpread = qMax(maxSpread, spread);
        spreads << QString::number(spread);
    }
    walk.say(QString("%1 heads (two a light). The pans' spread (highest - lowest), every 100 ms for 4 s: %2")
                 .arg(heads.size()).arg(spreads.join(" ")));
    {
        QStringList first, mid;
        for (const Head &h : heads)
        {
            first << QString("%1/%2").arg(valueAt(s.first().f, h.f->universe(), h.f->address() + h.pan))
                                     .arg(valueAt(s.first().f, h.f->universe(), h.f->address() + h.tilt));
            mid << QString("%1/%2").arg(valueAt(s.at(20).f, h.f->universe(), h.f->address() + h.pan))
                                   .arg(valueAt(s.at(20).f, h.f->universe(), h.f->address() + h.tilt));
        }
        walk.say(QString("pan/tilt per head, UST-1 arm 1 .. UST-8 arm 2, at t=0: %1").arg(first.join(" ")));
        walk.say(QString("pan/tilt per head at t=%1 s: %2").arg(s.at(20).ms / 1000.0, 0, 'f', 1).arg(mid.join(" ")));
    }
    NOTE("10", maxSpread > minSpread + 10 && distinct.size() > 2,
         "On stage: the beams open in a fan, snap to a curtain (all parallel) and back, each beat",
         QString("the pans' spread went from %1 to %2; %3 different sets of pans").arg(minSpread).arg(maxSpread)
             .arg(distinct.size()));
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    QVERIFY2(distinct.size() > 1, "Beam Shapes did not move the beams");
    walk.write();
}

namespace
{

/** Each laser's pattern channel, as the effect finds it, over 4 s. */
QString patternsOf(Walk &walk, Doc *doc, const QList<Fixture *> &lasers, int *moved, int *withChannel)
{
    *moved = 0;
    *withChannel = 0;
    const QList<Sample> s = sample(doc, 40, 100);
    QStringList out;
    for (Fixture *f : lasers)
    {
        quint32 pc = QLCChannel::invalid();
        const QList<uchar> patterns = EffectInstance::patternSlots(f->fixtureMode(), pc);
        // Every channel of the laser: did any change?
        QSet<int> changedChannels;
        for (quint32 c = 0; c < f->channels(); ++c)
        {
            QSet<int> vals;
            for (const Sample &x : s)
                vals.insert(valueAt(x.f, f->universe(), f->address() + c));
            if (vals.size() > 1)
                changedChannels.insert(int(c));
        }
        if (patterns.isEmpty())
        {
            QStringList names;
            for (QLCChannel *ch : f->fixtureMode()->channels())
                names << ch->name();
            out << QString("%1 (%2): no pattern channel (none named pattern/graphic/figure/shape, no gobo wheel); "
                           "its channels: %3; channels that changed: %4")
                       .arg(f->name(), f->fixtureDef()->model(), names.join(", "))
                       .arg(changedChannels.size());
            continue;
        }
        ++*withChannel;
        QStringList seq;
        QSet<int> vals;
        for (const Sample &x : s)
        {
            const int v = valueAt(x.f, f->universe(), f->address() + pc);
            vals.insert(v);
            seq << QString::number(v);
        }
        if (vals.size() > 1)
            ++*moved;
        out << QString("%1 (%2): pattern channel %3 \"%4\" (%5 patterns); every 100 ms: %6; %7 values")
                   .arg(f->name(), f->fixtureDef()->model()).arg(pc + 1)
                   .arg(f->fixtureMode()->channel(pc)->name()).arg(patterns.size()).arg(seq.join(" ")).arg(vals.size());
    }
    for (const QString &line : out)
        walk.say(line);
    return out.join(" || ");
}

}

void ConcertWalk07_Test::laserPatternChaseOnTheShowsLasers()
{
    Walk walk(m_app, "lasers");
    DialogWatch dialogs(&walk);
    QTemporaryDir dir;
    ConcertShow show;
    if (!openConcertShow(m_app, walk, dialogs, dir, &show, "DanceHysteria-Lasers.qxw"))
        return;
    Doc *doc = m_app->doc();
    FixtureGroup *lasers = groupNamed(doc, "Lasers");
    QVERIFY(lasers != nullptr);

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, show, 4, { lasers }, QStringLiteral("Lasers"),
                   QStringLiteral("Laser Pattern Chase"), QStringLiteral("laser-pattern-chase.js"),
                   { { "division", "Every beat" } }, &ew);
    if (QTest::currentTestFailed())
        return;
    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.5"));
    if (QTest::currentTestFailed())
        return;
    int moved = 0, withChannel = 0;
    const QString said = patternsOf(walk, doc, fixturesNamed(doc, { "AT1-LZ", "AT2-LZ", "AT1-PLZ" }), &moved,
                                    &withChannel);
    walk.shot("running");
    NOTE("10", moved > 0, "On stage: the show's lasers step through their patterns on the beat",
         QString("%1 of 3 have a pattern channel the effect finds; %2 changed pattern").arg(withChannel).arg(moved));
    walk.say(ew.showAll ? QStringLiteral("finding: the designer has no Lasers tab for the show's lasers (Laser Pattern "
                                         "Chase does not fit them); it was reached only with Show All Effects")
                        : QStringLiteral("the Lasers tab was there for the show's lasers"));
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    walk.write();
}

void ConcertWalk07_Test::laserPatternChaseOnAPatternLaser()
{
    Walk walk(m_app, "patternlaser");
    DialogWatch dialogs(&walk);
    QTemporaryDir dir;
    ConcertShow show;
    if (!openConcertShow(m_app, walk, dialogs, dir, &show, "DanceHysteria-PatternLaser.qxw"))
        return;
    Doc *doc = m_app->doc();
    FixtureGroup *pl = groupNamed(doc, "Pattern Laser");
    QVERIFY(pl != nullptr);

    EffectWalk ew;
    addEffectToCue(m_app, walk, dialogs, show, 5, { pl }, QStringLiteral("Lasers"),
                   QStringLiteral("Laser Pattern Chase"), QStringLiteral("laser-pattern-chase.js"),
                   { { "division", "Every beat" }, { "count", QString(), 4 } }, &ew);
    if (QTest::currentTestFailed())
        return;
    goTheCue(m_app, walk, dialogs, QStringLiteral("0.0.6"));
    if (QTest::currentTestFailed())
        return;
    int moved = 0, withChannel = 0;
    patternsOf(walk, doc, fixturesNamed(doc, { "Pattern Laser" }), &moved, &withChannel);
    walk.shot("running");
    NOTE("10", moved > 0, "On stage: the laser steps through 4 of its patterns on the beat",
         QString("%1 changed pattern").arg(moved));
    NOTE("0", dialogs.seen.isEmpty(), "(no dialog the step does not mention)", dialogs.seen.join(" | "));
    QVERIFY2(withChannel == 1 && moved == 1, "Laser Pattern Chase did not step a laser that has a pattern channel");
    walk.write();
}

void ConcertWalk07_Test::theTabsHoldEveryEffectOnce()
{
    Walk walk(m_app, "tabs");
    DialogWatch dialogs(&walk);
    QTemporaryDir dir;
    ConcertShow show;
    if (!openConcertShow(m_app, walk, dialogs, dir, &show, "DanceHysteria-Tabs.qxw"))
        return;
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = ShowTreeView::instance();
    QVERIFY(view != nullptr);

    // The designer, the way the walks open it: on TrussInt, cue 0.0.1.
    QTabWidget *tabs = m_app->m_tab;
    QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(tabs->indexOf(view)).center());
    const quint32 cueId = show.cues.at(0);
    clickRow(view->tree(), treeItem(view, ShowTreeView::CueNode, cueId, cueId));
    clickRow(view->library(), libraryGroup(view, groupNamed(doc, "TrussInt")->id()));
    QToolButton *addLayer = view->m_addLayer;
    QTest::mouseClick(addLayer, Qt::LeftButton, Qt::NoModifier, QPoint(addLayer->width() / 3, addLayer->height() / 2));
    QTRY_COMPARE(st->cue(cueId)->layers.size(), 1);
    clickRow(view->tree(), treeItem(view, ShowTreeView::LayerNode, st->cue(cueId)->layers.last().id, cueId));
    QToolButton *wb = nullptr;
    for (QToolButton *b : m_app->findChildren<QToolButton *>(QStringLiteral("stOpenWorkbench")))
        if (wb == nullptr || b->isVisible())
            wb = b;
    QTest::mouseClick(wb, Qt::LeftButton);
    QTRY_VERIFY(view->isWorkbenchDocked());
    Workbench *bench = view->dockedWorkbench();
    QToolButton *addEffect = bench->findChild<QToolButton *>("workbenchAddEffect");
    {
        MenuDriver menu(&walk, QStringLiteral("Effect Palette…"), QStringLiteral("add-effect-menu"));
        pointTo(addEffect, addEffect->rect().center());
        QTest::mouseClick(addEffect, Qt::LeftButton);
        QTRY_VERIFY(menu.clicked);
    }
    QTRY_VERIFY(qobject_cast<EffectDesigner *>(bench->effectPane()) != nullptr);
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    EffectBrowser *browser = ed->m_browser;
    walk.say("the designer opened on TrussInt (cue 0.0.1, a layer on TrussInt, ✎ Workbench, + Effect ▸ Effect "
             "Palette…). The tabs as it opens: " + browser->tabNames().join(" | "));
    walk.shot("designer");

    // Show All Effects: every effect, not only those that fit TrussInt.
    QToolButton *all = browser->showAllButton();
    if (all != nullptr && all->isVisible() && !all->isChecked())
        QTest::mouseClick(all, Qt::LeftButton);
    QCoreApplication::processEvents();
    walk.say("after Show All Effects: " + browser->tabNames().join(" | "));

    QMap<QString, QStringList> tabsOf;          // a row's name -> the tabs it is on
    QMap<QString, QStringList> rowsOn;          // a tab -> its rows
    QTabBar *bar = browser->tabs();
    for (int i = 0; i < bar->count(); ++i)
    {
        const QString t = browser->tabNames().at(i);    // tabText() has && for an &
        pointTo(bar, bar->tabRect(i).center());
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(i).center());
        QTRY_COMPARE(bar->currentIndex(), i);
        QStringList here;
        for (int r = 0; r < browser->list()->count(); ++r)
        {
            QListWidgetItem *it = browser->list()->item(r);
            if (it->isHidden() || !(it->flags() & Qt::ItemIsSelectable))
                continue;
            const QString name = it->text().section('\n', 0, 0);
            here << name;
            if (t != QStringLiteral("Recent"))
                tabsOf[name] << t;
        }
        rowsOn.insert(t, here);
        walk.say(QString("tab %1 (%2 rows): %3").arg(t).arg(here.size()).arg(here.join(" | ")));
        walk.shot("tab-" + QString(t).replace(QRegularExpression("[^A-Za-z0-9]+"), "-").toLower());
    }

    EffectScriptCache *cache = doc->effectScriptRunner()->cache();
    QStringList missing, twice, wrongTab;
    for (const QString &n : cache->scriptNames())
    {
        const EffectScriptCache::ScriptMeta m = cache->scriptMeta(n);
        const QStringList on = tabsOf.value(n);
        const QString want = EffectScriptCache::browserTab(m);
        if (on.isEmpty())
            missing << QString("%1 (filed under %2)").arg(n, want);
        else if (on.size() > 1)
            twice << QString("%1 on %2").arg(n, on.join(" and "));
        else if (on.first() != want)
            wrongTab << QString("%1 on %2, filed under %3").arg(n, on.first(), want);
    }
    QStringList notAScript;
    for (auto it = tabsOf.constBegin(); it != tabsOf.constEnd(); ++it)
        if (!cache->scriptNames().contains(it.key()))
            notAScript << QString("%1 (%2)").arg(it.key(), it.value().join(", "));
    walk.say(QString("%1 scripts; %2 rows named").arg(cache->scriptNames().size()).arg(tabsOf.size()));
    SEE("tabs", twice.isEmpty(), "every effect appears once", twice.isEmpty() ? QString("none twice") : twice.join("; "));
    NOTE("tabs", missing.isEmpty(), "every effect is on a tab (Show All Effects on)",
         missing.isEmpty() ? QString("none missing") : missing.join("; "));
    SEE("tabs", wrongTab.isEmpty(), "each on the tab its script is filed under",
        wrongTab.isEmpty() ? QString("all on theirs") : wrongTab.join("; "));
    walk.say("rows that are not a script's name (presets, WLED, this show's): " + notAScript.join("; "));
    const QList<QPair<QString, QString>> concert = { { "Matrix Zips", "Pixels" }, { "Beam Shapes", "Movement" },
                                                     { "Laser Pattern Chase", "Lasers" }, { "Step Climb", "Pixels" } };
    for (const auto &c : concert)
        SEE("tabs", tabsOf.value(c.first) == QStringList{ c.second }, QString("%1 is on %2").arg(c.first, c.second),
            QString("on: %1").arg(tabsOf.value(c.first).join(", ")));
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
    ConcertWalk07_Test test;
    return QTest::qExec(&test, argc, argv);
}
