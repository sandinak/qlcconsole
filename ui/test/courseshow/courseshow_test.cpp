/*
  Q Light Controller Plus
  courseshow_test.cpp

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

#include <QDockWidget>
#include "../common/fixtureeditor.h"
#include "../common/leaveoperate.h"
#include <QMenuBar>
#include <QtMath>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextBrowser>
#include <QToolTip>
#include <QPainter>
#include <QTreeWidgetItemIterator>
#include <QApplication>
#include <QScreen>
#include <QTemporaryDir>
#include <QMessageBox>
#include <QInputDialog>
#include <QDataStream>
#include <QListWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QSplitter>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QMimeData>
#include <QTabBar>
#include <QStackedWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QMenu>
#include <QAction>
#include <QDialog>
#include <QColorDialog>
#include <QComboBox>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QMetaMethod>
#include <QSignalSpy>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QCheckBox>
#include <QRegularExpression>
#include <QFile>
#include <QDir>
#include <QtTest>
#include <atomic>
#include <memory>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "monitor.h"
#include "fixturemanager.h"
#include "mainbar.h"
#include "showtreeview.h"
#include "addfixture.h"
#include "patchlistdialog.h"
#include "patchinventorydialog.h"
#include "patchlabelsdialog.h"
#include "showdifferencesdialog.h"
#include "universecombo.h"
#undef protected
#undef private
#include "structurestudioview.h"
#include "monitorlayerspanel.h"
#include "fixturegroupsource.h"
#include "functionstreewidget.h"
#include "showtreecontroller.h"
#include "shutterautoopen.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "showembedding.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "fixturegroup.h"
#include "stagetarget.h"
#include "qlcpalette.h"
#include "cuerunner.h"
#include "preshowcheck.h"
#include "groupmasterstrip.h"
#include "outputrulesdialog.h"
#include "focuscallsdialog.h"
#include "monitorgraphicsview.h"
#include "focusmodepanel.h"
#include "venuecorrections.h"
#include "programmercontroller.h"
#include "focussession.h"
#include "focuscalls.h"
#include "refinepanel.h"
#include "refinesession.h"
#include "eosimportwizard.h"
#include "eosimporter.h"
#include "qxwimporter.h"
#include "virtualconsole.h"
#include "vcframe.h"
#include "vcslider.h"
#include "vcbutton.h"
#include "helpshots.h"
#include "showstatus.h"
#include "chaser.h"
#include "universe.h"
#include "fixture.h"
#include "qlcchannel.h"
#include "paletteops.h"
#include "effectbrowser.h"
#include "effectdesigner.h"
#include "workbench.h"
#include "effectpresetcache.h"
#include "effectscriptcache.h"
#include "effectscriptrunner.h"
#include "speedmasters.h"
#include "showclock.h"
#include "doc.h"
#include "teachingsettings.h"
#include "showoperate.h"
#include "fixturegroupeditor.h"
#include "cuesheet.h"
#include "cuesheetdialog.h"
#include "showreviewpanel.h"
#include "whyonpanel.h"
#include "showreview.h"
#include "whyon.h"
#include "lineplanview.h"
#include "timecodesource.h"
#include "showcontrol.h"
#include "universeusagewidget.h"
#include "righeads.h"
#include "monitorfixtureitem.h"
#include "scenery.h"
#include "pipe.h"
#include "fixturetreewidget.h"
#include "patchlabels.h"

#include "courseshow_test.h"
#include "../common/cuetabs.h"
#include "../common/dragpos.h"

using namespace ShowTree;

namespace
{
const QString kCourse = QStringLiteral(COURSE_DIR);
const QString kShows = kCourse + QStringLiteral("/shows");
const QString kClassroom = kShows + QStringLiteral("/ShowChoir-Classroom.qlcc");
const QString kL1Start = kShows + QStringLiteral("/lesson-1-1-start.qlcc");
const QString kL1Finish = kShows + QStringLiteral("/lesson-1-1-finish.qlcc");
// The Chromebook path's: the start with steps 5 and 6 done (the web editor
// can't make the first production or cue list).
const QString kL1WebStart = kShows + QStringLiteral("/lesson-1-1-web-start.qlcc");
const QString kL2Start = kShows + QStringLiteral("/lesson-1-2-start.qlcc");
const QString kL2Finish = kShows + QStringLiteral("/lesson-1-2-finish.qlcc");
const QString kL36Start = kShows + QStringLiteral("/lesson-3-6-start.qlcc");
const QString kL3Start = kShows + QStringLiteral("/lesson-1-3-start.qlcc");
const QString kL3Finish = kShows + QStringLiteral("/lesson-1-3-finish.qlcc");
const QString kL4Start = kShows + QStringLiteral("/lesson-1-4-start.qlcc");
const QString kL4Finish = kShows + QStringLiteral("/lesson-1-4-finish.qlcc");
const QString kL5Start = kShows + QStringLiteral("/lesson-1-5-start.qlcc");

/* Level 2's show files: lesson-2-N-start / -finish, each lesson starting
   from the one before's finish (2.1 from Lesson 1.4's). */
/* How many of Level 2's lessons are written (and have show files). */
const int kLevelTwoLessons = 7;

QString levelTwoStart(int n)
{
    return kShows + QStringLiteral("/lesson-2-%1-start.qlcc").arg(n);
}
QString levelTwoFinish(int n)
{
    return kShows + QStringLiteral("/lesson-2-%1-finish.qlcc").arg(n);
}

/* Level 3's show files: lesson-3-N-start / -finish (3.5, 3.8, 3.9). */
QString levelThreeFile(int lesson, const char *kind)
{
    return kShows + QStringLiteral("/lesson-3-%1-%2.qlcc").arg(lesson).arg(QLatin1String(kind));
}

/* A course show file at its lesson's level (WORKSPACE_LEVELS.md §5): Level
   on <Workspace>, as App::saveXML() writes it -- "student", or nothing at
   Standard. Levels 0-2 and 3.8, 3.9 are Student's; 3.5 and 3.6 are Standard's
   (Connections editing, Focus This Cue and the Venues), and so is the
   classroom show, which 3.1-3.4 and 3.7 patch, rig and give output rules. */
bool stampLevel(const QString &path, const QString &level)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    static const QRegularExpression tag(QStringLiteral("<Workspace [^>]*>"));
    const QRegularExpressionMatch m = tag.match(xml);
    if (!m.hasMatch())
        return false;
    QString t = m.captured(0);
    t.remove(QRegularExpression(QStringLiteral(" Level=\"[^\"]*\"")));
    if (level != QLatin1String("standard"))
        t = t.contains(QLatin1String(" View=\""))
            ? t.replace(QRegularExpression(QStringLiteral("( View=\"[^\"]*\")")),
                        QStringLiteral("\\1 Level=\"%1\"").arg(level))
            : t.replace(QLatin1String(">"), QStringLiteral(" Level=\"%1\">").arg(level));
    xml.replace(m.captured(0), t);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(xml.toUtf8()) > 0;
}

/* A lesson's file as it ships: it says no double-GO guard, so a student's
   GO has the usual one. The tests' own is off (init()). */
QFile::FileError saveLessonFile(App *app, const QString &path)
{
    ShowControl *sc = app->doc()->showControl();
    const bool before = sc->goGuardFromComputer();
    sc->setGoGuardFromComputer(true);
    const QFile::FileError error = app->saveXML(path);
    sc->setGoGuardFromComputer(before);
    return error;
}

/* The level a lesson's files are saved at: lesson "1.3", "3.5"... */
QString lessonLevel(const QString &lesson)
{
    return lesson == QLatin1String("3.5") || lesson == QLatin1String("3.6") ? QStringLiteral("standard")
                                                                                 : QStringLiteral("student");
}

/* The base palettes every lesson uses -- typed, as the course teaches. */
const QStringList kPaletteCommands = {
    "palette colour \"White\" #ffffff",
    "palette colour \"Warm White\" #ffc982",
    "palette colour \"Red\" #ff0000",
    "palette colour \"Amber\" #ffb000",
    "palette colour \"Yellow\" #ffff00",
    "palette colour \"Green\" #00ff00",
    "palette colour \"Cyan\" #00ffff",
    "palette colour \"Blue\" #0000ff",
    "palette colour \"Lavender\" #b48cff",
    "palette colour \"Magenta\" #ff00ff",
    "palette dimmer \"Full\" 100",
    "palette dimmer \"75%\" 75",
    "palette dimmer \"Half\" 50",
    "palette dimmer \"25%\" 25",
    "palette dimmer \"10%\" 10",
    "palette dimmer \"Out\" 0",
    // A spot's shutter (the AT-Spots' is closed until a look opens it).
    "palette shutter \"Open\"",
};

/* In the classroom template (File > New from Template) after the aims, and
   not in the lessons' contract: Flesh, the stock skin tone. */
const QString kFleshCommand = QStringLiteral("palette colour \"Flesh\" #ffcdaa");

/* What the lessons name: if one of these changes, a handout is wrong. */
const QStringList kGroups = { "Steps", "US", "CS", "DS", "StepTops",
                              "Trusses", "Trusses SR", "Trusses SL", "Truss-Spots",
                              "TrussW-RGB", "TrussW-W", "TrussC-RGB", "TrussC-W", "USTs",
                              "AT-Spots", "AT-W-ALL", "Lanterns" };
const QStringList kTargets = { "Soloist DS", "Center", "Riser Line" };

/* Lesson 1, as the handout's "type it" box has it. */
const QStringList kLessonOneTyped = {
    "production \"Spring Show\"",
    "list \"01-Everybody Scream\"",
    "cue + \"Pose\"",
    "TrussC-RGB colour Blue dimmer Full",
    "cue + \"Verse\"",
    "StepTops colour \"Warm White\" dimmer 75",
    "cue + \"Chorus\"",
    "Steps colour Magenta dimmer Full",
};

/* What Lesson 1 ends with: each cue's own layers and their looks. */
const QStringList kLessonOneResult = {
    "Spring Show (current) / 01-Everybody Scream (Tracking)",
    "1.0.0 Pose: TrussC-RGB [Colour Blue, Dimmer Full]",
    "1.0.1 Verse: StepTops [Colour Warm White, Dimmer 75%]",
    "1.0.2 Chorus: Steps [Colour Magenta, Dimmer Full]",
};

void settle(int ms = 0)
{
    for (int i = 0; i < 3; ++i)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
    if (ms > 0)
        QTest::qWait(ms);
}

/* How long a check waits for the rig to show a change. The engine writes
   the universes on its own timer thread, a frame or more after the UI
   asks -- and much later when the machine is busy (parallel gates). So a
   check of what the rig sends polls until it's there (waitUntil, QTRY_*
   with kRigWait); it never reads once after a fixed sleep. */
const int kRigWait = 15000;   // 5 s timed out on the Linux leg under load (2026-11-02)

/* Waits (up to @a ms) until @a ok holds, as the rig shows a change a
   frame or two (or, on a loaded machine, many) after it's made. */
template <typename F>
bool waitUntil(F ok, int ms = kRigWait)
{
    QElapsedTimer t;
    t.start();
    while (!ok())
    {
        if (t.elapsed() > ms)
            return false;
        QTest::qWait(20);
    }
    return true;
}

/* A Show Tree widget by its object name, wherever it is now: on the view,
   or in its header (+ Production, Undo, the hint at the top right), which
   the main window's top bar (MainBar) borrows while the Show Tree is the
   tab on show. */
template <typename T>
T *stFind(ShowTreeView *view, const QString &name)
{
    if (T *w = view->findChild<T *>(name))
        return w;
    QWidget *tools = MainBar::tabTools(view);
    if (tools == nullptr)
        return nullptr;
    if (tools->objectName() == name)
        return qobject_cast<T *>(tools);
    return tools->findChild<T *>(name);
}

/* Answers the next QInputDialog with @a text (OK), as a student types it. */
void answerNextInputDialog(const QString &text)
{
    QTimer *t = new QTimer();
    t->setInterval(20);
    QObject::connect(t, &QTimer::timeout, [t, text]() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QInputDialog *d = qobject_cast<QInputDialog *>(w))
                if (d->isVisible())
                {
                    d->setTextValue(text);
                    d->accept();
                    t->stop();
                    t->deleteLater();
                    return;
                }
    });
    t->start();
}

QMimeData *idsMime(const QString &type, const QList<quint32> &ids)
{
    QMimeData *mime = new QMimeData();
    QByteArray data;
    QDataStream ds(&data, QIODevice::WriteOnly);
    for (quint32 id : ids)
        ds << id;
    mime->setData(type, data);
    return mime;
}

/* Drag over @a w at @a at and let go, as the mouse does: returns what the
   hint at the top right said while over it. */
QString dragAndDrop(QWidget *w, const QPoint &at, QMimeData *mime, QLabel *hint,
                    Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    QDragEnterEvent enter(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, keys);
    QCoreApplication::sendEvent(w, &enter);
    QDragMoveEvent move(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, keys);
    QCoreApplication::sendEvent(w, &move);
    const QString said = hint != nullptr ? hint->text() : QString();
    QDropEvent drop(at, Qt::CopyAction, mime, Qt::LeftButton, keys);
    QCoreApplication::sendEvent(w, &drop);
    delete mime;
    settle();
    return said;
}

FixtureGroup *groupNamed(Doc *doc, const QString &name)
{
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == name)
            return g;
    return nullptr;
}

QLCPalette *paletteNamed(Doc *doc, const QString &name)
{
    for (QLCPalette *p : doc->palettes())
        if (p->name() == name)
            return p;
    return nullptr;
}

/* The Library row named @a text under All (a group in its folder, a
   palette under its type): what a student finds and drags. */
QTreeWidgetItem *libraryRow(QTreeWidget *lib, const QString &text)
{
    QTreeWidgetItem *all = nullptr;
    for (int i = 0; i < lib->topLevelItemCount(); ++i)
        if (lib->topLevelItem(i)->text(0).startsWith(QLatin1String("All")))
            all = lib->topLevelItem(i);
    if (all == nullptr)
        return nullptr;
    QList<QTreeWidgetItem *> todo = { all };
    while (!todo.isEmpty())
    {
        QTreeWidgetItem *it = todo.takeFirst();
        // A group shows how many fixtures it holds: "Steps (12)".
        if (it != all && (it->text(0) == text || it->text(0).startsWith(text + QStringLiteral(" ("))))
            return it;
        for (int i = 0; i < it->childCount(); ++i)
            todo << it->child(i);
    }
    return nullptr;
}

/* Each cue's own layers and looks, one line per cue, for comparing. */
QStringList describe(Doc *doc)
{
    QStringList out;
    const ShowTreeController *st = doc->showTree();
    auto paletteName = [doc](quint32 id) {
        const QLCPalette *p = doc->palette(id);
        return p != nullptr ? p->name() : QStringLiteral("?");
    };
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            if (l.looks || l.isSubCues())
                continue;
            out << QStringLiteral("%1%2 / %3 (%4)").arg(p.name,
                                                         st->currentProduction() == p.id ? " (current)" : "",
                                                         l.name,
                                                       l.mode == ListMode::Tracking ? "Tracking" : "Non-tracking");
            for (const Cue &c : l.cues)
            {
                QStringList layers;
                for (const Layer &ly : c.layers)
                {
                    QStringList groups;
                    for (quint32 g : ly.target.groups)
                        groups << (doc->fixtureGroup(g) ? doc->fixtureGroup(g)->name() : QStringLiteral("?"));
                    if (!ly.target.sets.isEmpty())     // a group set (Level 2)
                        groups << st->targetLabel(ly.target);
                    QStringList looks;
                    for (const Look &lk : ly.looks)
                    {
                        QStringList names;
                        for (quint32 pid : lk.palettes)
                            names << paletteName(pid);
                        looks << QStringLiteral("%1 %2").arg(keyLabel(lk.key), names.join(" + "));
                    }
                    layers << QStringLiteral("%1 [%2]").arg(groups.join(" + "), looks.join(", "));
                }
                out << QStringLiteral("%1 %2: %3").arg(c.number, c.name, layers.join("; "));
            }
        }
    return out;
}

/* What @a fixture sends now (its first @a n channels; -1: all), as the rig shows it. */
QByteArray sends(Doc *doc, const QString &fixture, int n = 3)
{
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == fixture)
        {
            if (n < 0)
                n = int(fx->channels());        // all of it
            QList<Universe *> us = doc->inputOutputMap()->claimUniverses();
            const QByteArray v = us.at(int(fx->universe()))->preGMValues().mid(int(fx->address()), n);
            doc->inputOutputMap()->releaseUniverses(false);
            return v;
        }
    return QByteArray();
}

/* Until the show's timer has ticked twice from now -- once whole -- and what
   it started and stopped by then has been told here. */
bool ticked(Doc *doc)
{
    int ticks = 0;
    QObject here;
    QObject::connect(doc->masterTimer(), &MasterTimer::tickReady, &here, [&ticks]() { ++ticks; });
    return QTest::qWaitFor([&ticks]() { return ticks >= 2; }, kRigWait);
}

/* The effects' time by hand while the app itself runs on: GitHub's coverage
   run left so long between two looks that a wave dimming as it should had
   fallen as far as one cut off (2026-12-25). */
class HeldShowClock final
{
public:
    explicit HeldShowClock(Doc *doc)
        : m_doc(doc)
        , m_now(ShowClock::nowMs())
    {
        ShowClock::setTestMs(m_now);
    }
    ~HeldShowClock()
    {
        // The real one again, once it is past what the show has seen.
        ShowClock::setTestMs(-1);
        while (ShowClock::nowMs() < m_now)
            QTest::qWait(20);
    }
    /** One frame of the effects on. */
    void step()
    {
        m_now += int(MasterTimer::tick());
        ShowClock::setTestMs(m_now);
        settle();
        QMetaObject::invokeMethod(m_doc->effectScriptRunner(), "slotTick", Qt::DirectConnection);
    }
    /** Until what the effects show now has gone out: a whole tick of the
     *  timer takes it, and each universe then has the frames it is behind. */
    bool sent()
    {
        if (!ticked(m_doc))
            return false;
        QHash<const Universe *, quint32> due;
        for (const Universe *u : m_doc->inputOutputMap()->universes())
            due.insert(u, u->m_frame + quint32(u->m_semaphore.available()) + 1);
        return QTest::qWaitFor([&due]() {
            for (auto it = due.constBegin(); it != due.constEnd(); ++it)
                if (qint32(it.key()->m_frame - it.value()) < 0)
                    return false;
            return true;
        }, kRigWait);
    }

private:
    Doc *m_doc;
    qint64 m_now;
};

/* ---- Helpers for Lessons 1.2-1.5: each is what a student does with the
   mouse, and returns what the top right said while (or after) doing it. */

/* The docked picker (Q61): ⋯ → Level… opened it in the Show Tree; type
   @a value and Apply, as a student does. */
bool pickDockedLevel(ShowTreeView *view, int value)
{
    QSpinBox *spin = view->findChild<QSpinBox *>(QStringLiteral("stPickerLevel"));
    QPushButton *apply = view->findChild<QPushButton *>(QStringLiteral("stPickerApply"));
    if (spin == nullptr || apply == nullptr || !view->dockedPickerOpen())
        return false;
    spin->setValue(value);
    apply->click();
    return !view->dockedPickerOpen();
}

/* The docked picker's colour (⋯ → Colour…): pick @a c and Apply. */
bool pickDockedColour(ShowTreeView *view, const QColor &c)
{
    QColorDialog *picker = view->findChild<QColorDialog *>(QStringLiteral("stPickerColour"));
    QPushButton *apply = view->findChild<QPushButton *>(QStringLiteral("stPickerApply"));
    if (picker == nullptr || apply == nullptr || !view->dockedPickerOpen())
        return false;
    picker->setCurrentColor(c);
    apply->click();
    return !view->dockedPickerOpen();
}

/* The row over the command line, without its link: "Also changed 2 other
   cues. Or type: ..." -- and the cues it means, on its mouseover. */
QLabel *answerOf(ShowTreeView *view)
{
    return stFind<QLabel>(view, "stCommandMessage");
}

bool alsoChanged(ShowTreeView *view, const QString &what, const QStringList &names)
{
    return waitUntil([view, what, names]() {
        QTextDocument said;
        said.setHtml(answerOf(view)->text());
        return said.toPlainText().section(QStringLiteral(". Or type"), 0, 0) == what
               && answerOf(view)->toolTip().contains(names.join(QLatin1Char('\n')) + QStringLiteral("\n\n"));
    });
}

QLabel *hintOf(ShowTreeView *view)
{
    return stFind<QLabel>(view, "stDropHint");
}

/* + Cue, then its name typed in the Name box and Return. */
bool newCueNamed(ShowTreeView *view, const QString &name)
{
    stFind<QToolButton>(view, "stNewCue")->click();
    settle();
    QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
    if (view->currentKind() != ShowTreeView::CueNode || box == nullptr)
        return false;
    box->setText(name);
    QTest::keyClick(box, Qt::Key_Return);
    settle();
    return view->m_st->cue(view->currentCueId()) != nullptr
           && view->m_st->cue(view->currentCueId())->name == name;
}

/* The cue's page, off every row and field: its left margin, at the bottom. */
QPoint barePage(const QWidget *page)
{
    return QPoint(3, page->height() - 3);
}

/* The selected cue's page: a drop on the page itself, not on a layer's row. */
QString dropOnPage(ShowTreeView *view, QMimeData *mime)
{
    QWidget *page = stFind<QWidget>(view, "stCuePage");
    if (page->childAt(barePage(page)) != nullptr)
        return QStringLiteral("no bare spot on the cue's page");
    return dragAndDrop(page, barePage(page), mime, hintOf(view));
}

QString dropGroupOnPage(Doc *doc, ShowTreeView *view, const QString &group)
{
    if (libraryRow(view->library(), group) == nullptr)
        return QStringLiteral("no Library row ") + group;
    return dropOnPage(view, idsMime(FixtureGroupSource::fixtureGroupMimeType(), { groupNamed(doc, group)->id() }));
}

QString dropPaletteOnZone(Doc *doc, ShowTreeView *view, const QString &palette)
{
    if (libraryRow(view->library(), palette) == nullptr)
        return QStringLiteral("no Library row ") + palette;
    return dropOnPage(view, idsMime(FunctionsTreeWidget::paletteDragMimeType(), { paletteNamed(doc, palette)->id() }));
}

/* The cue page's list of layers, on show: past Student it is behind the one
   line that counts them ("4 layers here, 4 tracked in"), opened as a person
   would. */
QListWidget *cueRows(ShowTreeView *view)
{
    QListWidget *rows = view->cueLayerList();
    if (!rows->isVisible() && rows->count() > 0 && view->currentKind() == ShowTreeView::CueNode
        && clickCueTabOf(view, rows))
        settle(50);
    return rows;
}

/* The cue page's row that starts with @a start (a layer, or "⤳ …" grey). */
QListWidgetItem *cueRow(ShowTreeView *view, const QString &start)
{
    QListWidget *rows = cueRows(view);
    for (int i = 0; i < rows->count(); ++i)
        if (rows->item(i)->text().startsWith(start))
            return rows->item(i);
    // A child layer's row: "   ↳ US", indented under its parent.
    for (int i = 0; i < rows->count(); ++i)
    {
        QString t = rows->item(i)->text().trimmed();
        if (t.startsWith(QStringLiteral("↳ ")))
            t = t.mid(2);
        if (t.startsWith(start))
            return rows->item(i);
    }
    return nullptr;
}

QString dropOnRow(ShowTreeView *view, const QString &start, QMimeData *mime)
{
    QListWidgetItem *it = cueRow(view, start);
    if (it == nullptr)
    {
        delete mime;
        return QStringLiteral("no row ") + start + QStringLiteral(" in ") + view->cueLayerItems().join(" | ");
    }
    QListWidget *rows = cueRows(view);
    return dragAndDrop(rows->viewport(), rows->visualItemRect(it).center(), mime, hintOf(view));
}

QString dropPaletteOnRow(Doc *doc, ShowTreeView *view, const QString &start, const QString &palette)
{
    if (libraryRow(view->library(), palette) == nullptr)
        return QStringLiteral("no Library row ") + palette;
    return dropOnRow(view, start, idsMime(FunctionsTreeWidget::paletteDragMimeType(),
                                          { paletteNamed(doc, palette)->id() }));
}

StageTarget *targetNamed(Doc *doc, const QString &name)
{
    for (StageTarget *t : doc->monitorProperties()->stageTargets())
        if (t->name() == name)
            return t;
    return nullptr;
}

QString dropTargetOnRow(Doc *doc, ShowTreeView *view, const QString &start, const QString &target)
{
    StageTarget *t = targetNamed(doc, target);
    if (t == nullptr || libraryRow(view->library(), target) == nullptr)
        return QStringLiteral("no target ") + target;
    return dropOnRow(view, start, idsMime(ShowTreeView::targetMimeType(), { t->id() }));
}

/* Click a row on the cue page: its layer's page opens. */
bool clickCueRow(ShowTreeView *view, const QString &start)
{
    QListWidgetItem *it = cueRow(view, start);
    if (it == nullptr)
        return false;
    QListWidget *rows = cueRows(view);
    if (!rows->isVisible())
    {
        if (!clickCueTabOf(view, rows))
            return false;
        settle(50);
    }
    QTest::mouseClick(rows->viewport(), Qt::LeftButton, Qt::NoModifier, rows->visualItemRect(it).center());
    settle(50);
    return view->currentKind() == ShowTreeView::LayerNode
           || view->currentKind() == ShowTreeView::TrackedLayerNode;
}

/* On a layer's page, the text of its @a key row (Colour, Dimmer…). */
QString rowText(ShowTreeView *view, const QString &key)
{
    QLabel *l = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(key));
    return l == nullptr ? QString() : l->text();
}

/* On a layer's page: the ⋯ button of the @a key row. */
QToolButton *moreButton(ShowTreeView *view, const QString &key)
{
    QLabel *row = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(key));
    if (row == nullptr)
        return nullptr;
    const int y = row->mapToGlobal(row->rect().center()).y();
    QWidget *host = row->parentWidget();
    while (host != nullptr && host->findChildren<QToolButton *>().isEmpty())
        host = host->parentWidget();
    if (host == nullptr)
        return nullptr;
    for (QToolButton *b : host->findChildren<QToolButton *>())
        if (b->text() == QStringLiteral("⋯") && b->isVisible()
            && qAbs(b->mapToGlobal(b->rect().center()).y() - y) < b->height())
            return b;
    return nullptr;
}

/* On a layer's page: the ⋯ of the @a key row, then the menu entry @a menu
   (and in its submenu @a item, when given). Returns whether it was found. */
bool rowMenu(ShowTreeView *view, const QString &key, const QString &menu, const QString &item = QString())
{
    QToolButton *more = moreButton(view, key);
    if (more == nullptr)
        return false;
    bool chose = false;
    QTimer::singleShot(100, [&chose, menu, item]() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *m = qobject_cast<QMenu *>(w))
                if (m->isVisible())
                    for (QAction *a : m->actions())
                    {
                        if (a->text() != menu)
                            continue;
                        if (item.isEmpty())
                        {
                            chose = true;
                            m->close();
                            a->trigger();
                            return;
                        }
                        if (a->menu() != nullptr)
                            for (QAction *p : a->menu()->actions())
                                if (p->text() == item)
                                {
                                    chose = true;
                                    m->close();
                                    p->trigger();
                                    return;
                                }
                    }
        // Not there: close it, or the menu waits for ever.
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *m = qobject_cast<QMenu *>(w))
                if (m->isVisible())
                    m->close();
    });
    more->click();
    settle(100);
    return chose;
}

/* Each cue's looks of its own (cue looks), one line per cue that has any. */
QStringList cueLooks(Doc *doc)
{
    QStringList out;
    const ShowTreeController *st = doc->showTree();
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
            {
                if (c.looks.isEmpty())
                    continue;
                QStringList looks;
                for (const Look &lk : c.looks)
                {
                    QStringList names;
                    for (quint32 pid : lk.palettes)
                        names << (doc->palette(pid) ? doc->palette(pid)->name() : QStringLiteral("?"));
                    looks << QStringLiteral("%1 %2").arg(keyLabel(lk.key), names.join(" + "));
                }
                out << QStringLiteral("%1 cue looks [%2]").arg(c.number, looks.join(", "));
            }
    return out;
}

/* The cue numbered @a number in the first list. */
quint32 cueNumbered(Doc *doc, const QString &number)
{
    const ShowTreeController *st = doc->showTree();
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.number == number)
                    return c.id;
    return ShowTree::invalidId();
}

/* The pan and tilt (coarse) @a fixture sends now. */
QPair<int, int> panTilt(Doc *doc, const QString &fixture)
{
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == fixture)
        {
            const QByteArray v = sends(doc, fixture, int(fx->channels()));
            int pan = -1, tilt = -1;
            for (quint32 c = 0; c < fx->channels(); ++c)
            {
                const QString n = fx->channel(c)->name();
                if (pan < 0 && n.startsWith(QLatin1String("Pan")) && !n.contains(QLatin1String("fine"), Qt::CaseInsensitive))
                    pan = uchar(v.at(int(c)));
                if (tilt < 0 && n.startsWith(QLatin1String("Tilt")) && !n.contains(QLatin1String("fine"), Qt::CaseInsensitive))
                    tilt = uchar(v.at(int(c)));
            }
            return qMakePair(pan, tilt);
        }
    return qMakePair(-1, -1);
}

/* The channel named @a name of @a fixture, as sent now (-1: none). */
int channelValue(Doc *doc, const QString &fixture, const QString &name)
{
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == fixture)
        {
            const QByteArray v = sends(doc, fixture, int(fx->channels()));
            for (quint32 c = 0; c < fx->channels(); ++c)
                if (fx->channel(c)->name() == name)
                    return uchar(v.at(int(c)));
        }
    return -1;
}

/* What @a fixture's channel @a name sends after the universe's own steps
   (auto-open shutters among them), not what the looks put in. */
int outputValue(Doc *doc, const QString &fixture, const QString &name)
{
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == fixture)
            for (quint32 c = 0; c < fx->channels(); ++c)
                if (fx->channel(c)->name() == name)
                {
                    QList<Universe *> us = doc->inputOutputMap()->claimUniverses();
                    // Through the frame lock (channelSnapshot), not the raw array: the
                    // engine zeroes the intensity channels and writes them again inside
                    // one frame, and a read between the two sees a 0 that never went out.
                    const int a = int(fx->address() + c);
                    const int v = int(us.at(int(fx->universe()))->channelSnapshot(a).postGM);
                    doc->inputOutputMap()->releaseUniverses(false);
                    return v;
                }
    return -1;
}

}

void CourseShow_Test::initTestCase()
{
    // The effect scripts that ship with the app, as a student's install
    // has them (Lesson 2.4 picks effects from them).
    EffectScriptCache::setSystemDirectoriesOverride(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts",
                                                    QString(QLC_TEST_RESOURCE_ROOT) + "rgbscripts");
    m_app = new App();
    m_app->init();
    // Operate here goes at once; the Before the House Opens offer (Q441)
    // has its own tests, which turn it on.
    App::setPreshowOfferEnabled(false);
    // GOs here come back to back on purpose: the double-GO guard (its own
    // tests, engine/test/goguard and ui/test/goguardui) is off for them.
    m_app->doc()->showControl()->setGoGuardMs(0);
    // The definitions that ship with the app, as a student's install has
    // them (a test program isn't inside an app bundle to find them).
    QVERIFY(m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    m_app->showNormal();
    m_app->resize(1280, 800);
}

void CourseShow_Test::cleanupTestCase()
{
    if (Monitor *mon = Monitor::instance())
        if (mon->m_overviewDlg != nullptr)
            mon->m_overviewDlg->close();
    settle();
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;
}

bool CourseShow_Test::open(const QString &path)
{
    // As File -> Open does: the show before goes first.
    m_app->doc()->resetModified();
    m_app->clearDocument();
    // Each lesson's show opens on the cue page's Edit tab, as its handout
    // assumes: a tab an earlier lesson's picture clicked isn't carried in.
    ShowTreeView::forgetCueTab();
    const bool ok = m_app->loadXML(path) == QFile::NoError;
    m_app->doc()->resetModified();
    if (Monitor::instance() != nullptr)
        Monitor::instance()->updateView();
    settle(50);
    return ok;
}

ShowTreeView *CourseShow_Test::showTree() const
{
    // Brought forward, as a student clicks its tab: the preview runs only
    // while it is the tab on show.
    ShowTreeView *view = ShowTreeView::instance();
    QWidget *w = view;
    while (w != nullptr && m_app->m_tab->indexOf(w) < 0)
        w = w->parentWidget();
    if (w != nullptr)
        m_app->m_tab->setCurrentWidget(w);
    settle();
    return view;
}

/* Lesson 1, done with the mouse as the handout says: the buttons, the
   dialogs, the Name box, the drags from the Library onto the cue page. Each
   step checks what the handout's "you should see" line says. */
static bool lessonOneSong(Doc *doc, ShowTreeView *view)
{
    ShowTreeController *st = doc->showTree();
    // Step 5: + Production, "Spring Show".
    answerNextInputDialog(QStringLiteral("Spring Show"));
    stFind<QToolButton>(view, "stNewProduction")->click();
    settle();
    if (st->productions().count() != 1 || st->productions().first().name != "Spring Show"
        || view->currentKind() != ShowTreeView::ProductionNode)
        { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }

    // Step 6: + Cue List, "01-Everybody Scream" -- Tracking.
    answerNextInputDialog(QStringLiteral("01-Everybody Scream"));
    stFind<QToolButton>(view, "stNewList")->click();
    settle();
    if (view->currentKind() != ShowTreeView::ListNode
        || st->productions().first().lists.count() != 1
        || st->productions().first().lists.first().mode != ListMode::Tracking)
        { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }
    return true;
}

static bool lessonOneByMouse(Doc *doc, ShowTreeView *view)
{
    ShowTreeController *st = doc->showTree();
    QLabel *hint = stFind<QLabel>(view, "stDropHint");
    QWidget *page = stFind<QWidget>(view, "stCuePage");
    QLineEdit *name = stFind<QLineEdit>(view, "stCueName");
    if (hint == nullptr || page == nullptr || name == nullptr)
        { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }

    if (!lessonOneSong(doc, view))
        return false;

    // Steps 7-13: three cues, each a group dropped on the cue's page and a
    // colour and a level dropped on its row.
    struct Step { QString cue, number, group, colour, level; };
    const QList<Step> steps = {
        { "Pose", "1.0.0", "TrussC-RGB", "Blue", "Full" },
        { "Verse", "1.0.1", "StepTops", "Warm White", "75%" },
        { "Chorus", "1.0.2", "Steps", "Magenta", "Full" },
    };
    for (const Step &s : steps)
    {
        stFind<QToolButton>(view, "stNewCue")->click();
        settle();
        const Cue *cue = st->cue(view->currentCueId());
        if (view->currentKind() != ShowTreeView::CueNode || cue == nullptr || cue->number != s.number)
        {
            qWarning() << "new cue" << (cue ? cue->number : QString("none"));
            { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }
        }
        // The Name box has the keyboard: type, then Return.
        name->setText(s.cue);
        QTest::keyClick(name, Qt::Key_Return);
        settle();
        if (st->cue(view->currentCueId())->name != s.cue)
            { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }

        // The group from the Library onto the cue's page: a new layer.
        if (libraryRow(view->library(), s.group) == nullptr)
        {
            qWarning() << "no Library row" << s.group;
            { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }
        }
        const QPoint onPage = barePage(page);
        const QString said = dragAndDrop(page, onPage,
                                         idsMime(FixtureGroupSource::fixtureGroupMimeType(),
                                                 { groupNamed(doc, s.group)->id() }), hint);
        // The handout quotes the hint the top right shows while dragging.
        if (said != QStringLiteral("a new layer on %1 in %2 %3").arg(s.group, s.number, s.cue))
        {
            qWarning() << "drop hint:" << said;
            return false;
        }
        const Cue *c = st->cue(view->currentCueId());
        if (c->layers.count() != 1)
            { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }

        // The colour, then the level, onto that layer's row.
        QListWidget *rows = cueRows(view);
        auto rowAt = [rows](const QString &start) {
            for (int i = 0; i < rows->count(); ++i)
                if (rows->item(i)->text().startsWith(start))
                    return rows->visualItemRect(rows->item(i)).center();
            return QPoint(-1, -1);
        };
        for (const QString &pal : { s.colour, s.level })
        {
            if (libraryRow(view->library(), pal) == nullptr)
            {
                qWarning() << "no Library row" << pal;
                { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }
            }
            const QPoint at = rowAt(s.group);
            if (at.x() < 0)
            {
                qWarning() << "no row" << s.group << view->cueLayerItems();
                { qWarning() << "lesson 1 by mouse: step failed at line" << __LINE__ << describe(doc); return false; }
            }
            const QString hinted = dragAndDrop(rows->viewport(), at,
                                               idsMime(FunctionsTreeWidget::paletteDragMimeType(),
                                                       { paletteNamed(doc, pal)->id() }), hint);
            if (!hinted.startsWith(QStringLiteral("%1 → layer %2 in %3 %4").arg(pal, s.group, s.number, s.cue)))
            {
                qWarning() << "palette hint:" << hinted;
                return false;
            }
        }
    }
    // No step to make it the show GO plays: the first production in a show
    // is current by itself (and clicking its Current button would unset it,
    // so the handout doesn't send students there).
    if (st->currentProduction() != st->productions().first().id)
        { qWarning() << "the new production isn't current"; return false; }

    if (describe(doc) != kLessonOneResult)
        qWarning() << describe(doc);
    return describe(doc) == kLessonOneResult;
}

void CourseShow_Test::buildTheShows()
{
    const QString rig = qEnvironmentVariable("COURSE_RIG");
    if (rig.isEmpty())
        QSKIP("set COURSE_RIG to the rig derive-classroom-rig.py wrote");
    QVERIFY(open(rig));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view != nullptr);

    for (const QString &cmd : kPaletteCommands)
        QVERIFY2(view->runCommand(cmd), qPrintable(cmd + ": " + view->commandMessage()));
    // Aim palettes for the stage targets, as a drop of the target makes them.
    for (StageTarget *t : doc->monitorProperties()->stageTargets())
    {
        QLCPalette *p = new QLCPalette(QLCPalette::Aim, doc);
        p->setName(QStringLiteral("Aim %1").arg(t->name()));
        p->setStageTargetId(t->id());
        QVERIFY(doc->addPalette(p));
    }
    QVERIFY2(view->runCommand(kFleshCommand), qPrintable(view->commandMessage()));
    QCOMPARE(saveLessonFile(m_app, kClassroom), QFile::NoError);
    QVERIFY(stampLevel(kClassroom, QStringLiteral("standard")));
    // Lesson 3.6 is the one lesson that expects Teaching mode (decided, can
    // change): its start file is the classroom show with it on.
    doc->teachingSettings()->setLesson(QStringLiteral("3.6"), QString());
    doc->teachingSettings()->setEnabled(true);
    QCOMPARE(saveLessonFile(m_app, kL36Start), QFile::NoError);
    QVERIFY(stampLevel(kL36Start, lessonLevel(QStringLiteral("3.6"))));
    doc->teachingSettings()->setEnabled(false);
    doc->teachingSettings()->setLesson(QString(), QString());
    QCOMPARE(saveLessonFile(m_app, kL1Start), QFile::NoError);
    QVERIFY(stampLevel(kL1Start, lessonLevel(QStringLiteral("1.1"))));

    buildTheWebStart();
    QVERIFY(open(kL1Start));
    QVERIFY(lessonOneByMouse(m_app->doc(), showTree()));
    QCOMPARE(saveLessonFile(m_app, kL1Finish), QFile::NoError);
    m_app->doc()->resetModified();
}

void CourseShow_Test::buildTheWebStart()
{
    if (qEnvironmentVariable("COURSE_BUILD").isEmpty() && qEnvironmentVariable("COURSE_RIG").isEmpty())
        QSKIP("set COURSE_BUILD to write lesson-1-1-web-start.qlcc");
    QVERIFY(open(kL1Start));
    QVERIFY(lessonOneSong(m_app->doc(), showTree()));
    QCOMPARE(saveLessonFile(m_app, kL1WebStart), QFile::NoError);
    QVERIFY(stampLevel(kL1WebStart, lessonLevel(QStringLiteral("1.1"))));
    m_app->doc()->resetModified();
}

void CourseShow_Test::lessonOneFromTheWebStart()
{
    // The file is the start file with steps 5 and 6 done and nothing else.
    QVERIFY(open(kL1WebStart));
    QCOMPARE(describe(m_app->doc()), kLessonOneResult.mid(0, 1));
    // Its first cue is the page's and the lesson's 1.0.0.
    ShowTreeView *view = showTree();
    const quint32 list = m_app->doc()->showTree()->productions().first().lists.first().id;
    QVERIFY(view->selectNode(list));
    stFind<QToolButton>(view, "stNewCue")->click();
    settle();
    const Cue *cue = m_app->doc()->showTree()->cue(view->currentCueId());
    QVERIFY(cue != nullptr);
    QCOMPARE(cue->number, QStringLiteral("1.0.0"));
    m_app->doc()->resetModified();
}

void CourseShow_Test::theTeachingShowIsSafeAndComplete()
{
    // Only Lesson 3.6's start has Teaching mode on; every other show ships
    // with it off, as the lessons before it do not mention it.
    QVERIFY(open(kL36Start));
    QVERIFY(m_app->doc()->teachingSettings()->enabled());
    QCOMPARE(m_app->doc()->teachingSettings()->lesson(), QString("3.6"));
    QVERIFY(m_app->doc()->teachingSettings()->holdsOutput());
    QVERIFY(open(kClassroom));
    QVERIFY(!m_app->doc()->teachingSettings()->enabled());

    QStringList shows = { kClassroom, kL36Start, kL1Start, kL1WebStart, kL1Finish, kL2Start, kL2Finish, kL3Start, kL3Finish,
                          kL4Start, kL4Finish, kL5Start };
    // Level 2's, as many as are written.
    for (int n = 1; n <= kLevelTwoLessons; ++n)
        shows << levelTwoStart(n) << levelTwoFinish(n);
    // Level 3's (3.5, 3.8, 3.9).
    for (int n : { 5, 8, 9 })
        shows << levelThreeFile(n, "start") << levelThreeFile(n, "finish");
    for (const QString &path : shows)
    {
        QVERIFY2(QFile::exists(path), qPrintable(path));
        QVERIFY2(open(path), qPrintable(path));
        Doc *doc = m_app->doc();

        // It can't send DMX: no universe has an output (or an input).
        InputOutputMap *io = doc->inputOutputMap();
        for (quint32 u = 0; u < io->universesCount(); ++u)
        {
            QVERIFY2(io->outputPatchesCount(u) == 0, qPrintable(QString("%1: universe %2").arg(path).arg(u + 1)));
            QVERIFY(io->inputPatch(u) == nullptr);
        }

        // Every fixture has its own definition -- none stands in as a
        // generic dimmer -- though this computer has only the app's own:
        // the rest came out of the show file.
        QVERIFY(doc->fixtures().count() >= 60);
        for (Fixture *fx : doc->fixtures())
        {
            QVERIFY2(!fx->definitionUnavailable(), qPrintable(fx->name()));
            QVERIFY2(fx->fixtureDef() != nullptr
                     && fx->fixtureDef()->manufacturer() != KXMLFixtureGeneric, qPrintable(fx->name()));
            QVERIFY2(!fx->name().contains('#'), qPrintable(fx->name()));     // plain names
            // Nor does any fixture talk to the network by itself (a WLED
            // lantern at its own address would).
            QVERIFY2(fx->connection() == Fixture::Dmx && fx->ipAddress().isEmpty(), qPrintable(fx->name()));
        }

        for (const QString &g : kGroups)
            QVERIFY2(groupNamed(doc, g) != nullptr, qPrintable(g));
        for (const QString &cmd : kPaletteCommands)
        {
            const QString pal = cmd.section('"', 1, 1);
            QVERIFY2(paletteNamed(doc, pal) != nullptr, qPrintable(pal));
        }
        QStringList targets;
        for (StageTarget *t : doc->monitorProperties()->stageTargets())
            targets << t->name();
        for (const QString &t : kTargets)
        {
            QVERIFY2(targets.contains(t), qPrintable(t));
            QVERIFY(paletteNamed(doc, "Aim " + t) != nullptr);
        }
    }
    // What the footer's Not ready list says about it (the handout explains).
    settle(300);
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
        qInfo().noquote() << "[READINESS]" << e.summary << "|" << e.items.join("; ").left(200);
    // The classroom show and Lesson 1's start have no show in them yet.
    QVERIFY(open(kClassroom));
    QVERIFY(m_app->doc()->showTree()->productions().isEmpty());
    QVERIFY(open(kL1Start));
    QVERIFY(m_app->doc()->showTree()->productions().isEmpty());
}

void CourseShow_Test::lessonOneWithTheMouse()
{
    QVERIFY(open(kL1Start));
    QVERIFY(lessonOneByMouse(m_app->doc(), showTree()));
    const QStringList built = describe(m_app->doc());
    QCOMPARE(built, kLessonOneResult);
    // The finish file is what the lesson makes.
    QVERIFY(open(kL1Finish));
    QCOMPARE(describe(m_app->doc()), built);
}

void CourseShow_Test::lessonOneSetInThisCue()
{
    QVERIFY(open(kL1Finish));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = showTree();
    const CueList &list = st->productions().first().lists.first();
    const quint32 chorus = list.cues.at(2).id;
    QVERIFY(view->selectNode(chorus));
    settle(100);

    // Click the grey TrussC-RGB row on the chorus's page: its page opens.
    QListWidget *rows = cueRows(view);
    QListWidgetItem *grey = nullptr;
    for (int i = 0; i < rows->count(); ++i)
        if (rows->item(i)->text().startsWith(QStringLiteral("⤳ TrussC-RGB")))
            grey = rows->item(i);
    QVERIFY2(grey != nullptr, qPrintable(view->cueLayerItems().join(" | ")));
    QTest::mouseClick(rows->viewport(), Qt::LeftButton, Qt::NoModifier, rows->visualItemRect(grey).center());
    settle(100);
    QCOMPARE(view->currentKind(), ShowTreeView::TrackedLayerNode);

    // Its Colour row: Blue, grey, from 1.0.0. ⋯ → Set in this cue → Magenta.
    QLabel *colour = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(KeyColour));
    QVERIFY(colour != nullptr);
    QVERIFY2(colour->text().contains("Blue"), qPrintable(colour->text()));
    QToolButton *more = nullptr;
    const int y = colour->mapToGlobal(colour->rect().center()).y();
    for (QToolButton *b : colour->parentWidget()->findChildren<QToolButton *>())
        if (b->text() == QStringLiteral("⋯") && b->isVisible()
            && qAbs(b->mapToGlobal(b->rect().center()).y() - y) < b->height())
            more = b;
    QVERIFY(more != nullptr);
    bool chose = false;
    QTimer::singleShot(100, [&chose]() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *m = qobject_cast<QMenu *>(w))
                if (m->isVisible())
                    for (QAction *a : m->actions())
                        if (a->menu() != nullptr && a->text() == QStringLiteral("Set in This Cue"))
                            for (QAction *p : a->menu()->actions())
                                if (p->text() == QStringLiteral("Magenta"))
                                {
                                    p->trigger();
                                    chose = true;
                                    m->close();
                                    return;
                                }
    });
    more->click();
    settle(100);
    QVERIFY(chose);
    // The chorus now has TrussC-RGB as its own layer, magenta; its level
    // still comes from the Pose (Full), so the cyc is magenta at full.
    const QStringList d = describe(doc);
    QCOMPARE(d.last(), QStringLiteral("1.0.2 Chorus: Steps [Colour Magenta, Dimmer Full]; "
                                      "TrussC-RGB [Colour Magenta]"));
    QVERIFY(view->selectNode(chorus));
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\xff\x00\xff", 3), kRigWait);
    doc->resetModified();
}

void CourseShow_Test::lessonOneTyped()
{
    QVERIFY(open(kL1Start));
    ShowTreeView *view = showTree();
    for (const QString &cmd : kLessonOneTyped)
        QVERIFY2(view->runCommand(cmd), qPrintable(cmd + ": " + view->commandMessage()));
    QCOMPARE(describe(m_app->doc()), kLessonOneResult);
    // Why every layer gets a level too (the teacher's demo): the lesson's
    // groups are LED fixtures with no dimmer channel, so a colour alone
    // already shows at full -- but a light with a dimmer (the AT-W-ALL front washes,
    // Lesson 1.3) stays dark with a colour alone.
    for (const QString &g : { QStringLiteral("TrussC-RGB"), QStringLiteral("StepTops"),
                              QStringLiteral("Steps"), QStringLiteral("AT-W-ALL") })
    {
        QVERIFY(view->runCommand(QStringLiteral("cue + \"Probe %1\" block").arg(g)));
        QVERIFY(view->runCommand(QStringLiteral("\"%1\" colour Blue").arg(g)));
        QVERIFY(view->selectNode(view->currentCueId()));
        const QString name = g == "TrussC-RGB" ? "SR Truss Cyc 1" : g == "StepTops" ? "US Step 1 Top SR"
                             : g == "Steps" ? "US Step 1" : "SR AT Wash 1";
        Fixture *fx = nullptr;
        for (Fixture *f : m_app->doc()->fixtures())
            if (f->name() == name)
                fx = f;
        QVERIFY(fx != nullptr);
        // Wait for the probe's blue to reach the rig, then read it all.
        Doc *doc = m_app->doc();
        const bool blue = waitUntil([doc, fx, name]() {
            /* All of blue: its Blue at full AND its Red and Green out. Blue
               alone at 255 was true already mid-fade from the magenta
               before, and the read below then caught red still up. */
            const QByteArray now = sends(doc, name, int(fx->channels()));
            bool sawBlue = false, others = true;
            for (quint32 c = 0; c < fx->channels(); ++c)
            {
                const QString n = fx->channel(c)->name();
                if (n.contains(QLatin1String("Blue")))
                    sawBlue = sawBlue || uchar(now.at(int(c))) == 255;
                else if (n.contains(QLatin1String("Red")) || n.contains(QLatin1String("Green")))
                    others = others && uchar(now.at(int(c))) == 0;
            }
            if (sawBlue)
                return others;
            return now.left(3) == QByteArray("\x00\x00\xff", 3);
        });
        const QByteArray v = sends(doc, name, int(fx->channels()));
        QVERIFY2(blue, qPrintable(name + " " + v.toHex(' ')));
        const quint32 dim = fx->masterIntensityChannel();
        if (g == "AT-W-ALL")
        {
            // The definition's defaults (fixed 2026-10-19): facing forward,
            // a little below horizontal -- at the stage, not the floor.
            int pan = -1, tilt = -1;
            for (quint32 c = 0; c < fx->channels(); ++c)
            {
                if (fx->channel(c)->name() == QLatin1String("Pan"))
                    pan = uchar(v.at(int(c)));
                if (fx->channel(c)->name() == QLatin1String("Tilt"))
                    tilt = uchar(v.at(int(c)));
            }
            QCOMPARE(pan, 128);
            QCOMPARE(tilt, 32);
            const QString probe = qEnvironmentVariable("COURSE_PROBE");
            if (!probe.isEmpty())
            {
                // White and full, and a look at it on the Rig Overview.
                QVERIFY(view->runCommand("AT-W-ALL colour White dimmer Full"));
                QVERIFY(view->selectNode(view->currentCueId()));
                settle(400);
                Monitor *mon = Monitor::instance();
                mon->toggleStageOverview();
                settle(400);
                mon->m_overviewDlg->resize(1100, 700);
                settle(300);
                mon->m_overviewView->repaint();
                mon->m_overviewDlg->grab().save(probe);
                // And aimed at Center, as Lesson 1.3 will.
                showTree();
                QVERIFY(view->runCommand("AT-W-ALL aim Center"));
                QVERIFY(view->selectNode(view->currentCueId()));
                settle(600);
                mon->m_overviewView->repaint();
                QString aimed = probe;
                aimed.insert(aimed.lastIndexOf('.'), QStringLiteral("-aimed"));
                mon->m_overviewDlg->grab().save(aimed);
                mon->m_overviewDlg->close();
                settle();
                showTree();
            }
            // Its own Dimmer channel stays at 0: blue, but dark.
            Q_UNUSED(dim)
            bool dark = false;
            for (quint32 c = 0; c < fx->channels(); ++c)
                if (fx->channel(c)->name() == QLatin1String("Dimmer"))
                    dark = uchar(v.at(int(c))) == 0;
            QVERIFY(dark);
        }
        else
        {
            QCOMPARE(dim, QLCChannel::invalid());
            QCOMPARE(v.left(3), QByteArray("\x00\x00\xff", 3));
        }
    }
    // A typed level (75) reused the palette that plays it: nothing new.
    QVERIFY(paletteNamed(m_app->doc(), "Dimmer 75%") == nullptr);
    // One that isn't there is named as the show's levels are: "30%".
    QVERIFY(view->runCommand("Steps dimmer 30"));
    QVERIFY(paletteNamed(m_app->doc(), "30%") != nullptr);
    m_app->doc()->resetModified();
}

void CourseShow_Test::lessonOnePlaysInTheRunTab()
{
    QVERIFY(open(kL1Finish));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    // The production made in class is the one GO plays.
    QCOMPARE(st->productions().count(), 1);
    QCOMPARE(st->currentProduction(), st->productions().first().id);

    CueRunner *run = m_app->findChild<CueRunner *>();
    QVERIFY(run != nullptr);
    m_app->m_tab->setCurrentWidget(run);
    settle(100);
    QVERIFY2(run->nextText().contains("1.0.0"), qPrintable(run->nextText()));

    // GO, three times: Pose, Verse, Chorus -- what each cue lights.
    struct Expect { QString cue, fixture; QByteArray rgb; };
    const QList<Expect> expect = {
        { "1.0.0", "SR Truss Cyc 1", QByteArray("\x00\x00\xff", 3) },
        { "1.0.1", "US Step 1 Top SR", QByteArray() },     // lit (warm white, 75 %)
        { "1.0.2", "US Step 1", QByteArray("\xff\x00\xff", 3) },
    };
    for (const Expect &e : expect)
    {
        run->findChild<QToolButton *>("crGo")->click();
        QTRY_VERIFY2_WITH_TIMEOUT(run->nowText().contains(e.cue), qPrintable(run->nowText()), kRigWait);
        const auto lit = [doc, &e]() {
            const QByteArray v = sends(doc, e.fixture);
            return e.rgb.isEmpty() ? v.count(char(0)) < v.size() : v == e.rgb;
        };
        QVERIFY2(waitUntil(lit), qPrintable(e.fixture + " " + sends(doc, e.fixture).toHex(' ')));
    }
    // Tracking: in the chorus the cyc is still blue (from 1.0.0).
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), kRigWait);
    {
        QToolButton *stop = run->findChild<QToolButton *>("crStop");
        stop->click();
        if (stop->text() == QLatin1String("Press Again"))     // Operate: two presses (UX review M2)
            stop->click();
    }
    settle(100);
}

/* The Rig Overview of cue @a cueId (selected in the tree, as Design shows
   it), saved to @a path. Leaves the Rig Overview open. */
static bool rigShot(ShowTreeView *view, quint32 cueId, const QString &path, int plane = -1, int room = -1)
{
    Monitor *mon = Monitor::instance();
    if (mon == nullptr)
        return false;
    if (mon->m_overviewDlg == nullptr || !mon->m_overviewDlg->isVisible())
    {
        mon->toggleStageOverview();
        settle(300);
    }
    if (mon->m_overviewDlg == nullptr)
        return false;
    mon->m_overviewDlg->resize(1100, 700);
    QList<QComboBox *> combos = mon->m_overviewDlg->findChildren<QComboBox *>();
    // View (Top, Front, Back, Side, 45°) is the first; Room the second.
    // The default is 45° by its name: a view added to the list (Back) once
    // moved it, and the pictures came out from the side.
    if (combos.count() >= 2)
    {
        combos.at(0)->setCurrentIndex(plane >= 0 ? plane : combos.at(0)->findText(QStringLiteral("45°")));
        combos.at(1)->setCurrentIndex(room >= 0 ? room : 1);
    }
    if (cueId != ShowTree::invalidId())
        view->selectNode(cueId);
    settle(600);
    mon->m_overviewView->repaint();
    QDir().mkpath(QFileInfo(path).absolutePath());
    const bool ok = mon->m_overviewDlg->grab().save(path);
    qInfo().noquote() << "[COURSESHOT]" << path << (ok ? "" : "CAN'T WRITE");
    return ok;
}

static void closeRig()
{
    if (Monitor *mon = Monitor::instance())
        if (mon->m_overviewDlg != nullptr)
        {
            QList<QComboBox *> combos = mon->m_overviewDlg->findChildren<QComboBox *>();
            if (combos.count() >= 2)
            {
                combos.at(0)->setCurrentIndex(combos.at(0)->findText(QStringLiteral("45°")));
                combos.at(1)->setCurrentIndex(1);
            }
            mon->m_overviewDlg->close();
        }
    settle();
}

/* Why the last lesson step failed. qWarning() alone is not enough: a long
   run hits QtTest's warning cap ("Maximum amount of warnings exceeded") and
   CI shows only the bare FALSE, so the reason also rides on the QVERIFY2. */
static QString s_lessonWhy;
/* Why the last shoot() failed (empty: it didn't), for the FAIL line. */
static QString s_shotWhy;
#define LESSON_STEP(cond, what) \
    do { if (!(cond)) { s_lessonWhy = QStringLiteral("line %1: %2").arg(__LINE__).arg(QString(what)) \
                            + (s_shotWhy.isEmpty() ? QString() : QStringLiteral(" -- ") + s_shotWhy); \
                        qWarning().noquote() << "lesson step failed:" << (what) << "line" << __LINE__ \
                                             << describe(doc).join(" || "); return false; } } while (0)

/* Lesson 1.2 with the mouse, as its handout says: the verse made cooler and
   dimmer in place (⋯ → Set to, ⋯ → Level…), the picked level kept (Make
   reusable), and a new cue whose colour and level are cue looks. */
static bool lessonTwoByMouse(Doc *doc, ShowTreeView *view)
{
    ShowTreeController *st = doc->showTree();
    QLabel *hint = hintOf(view);

    // Steps 1-2: the verse, its StepTops row: the layer's page.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.1")), "select 1.0.1");
    settle(50);
    LESSON_STEP(clickCueRow(view, "StepTops"), "click StepTops");
    LESSON_STEP(rowText(view, KeyColour).startsWith("Warm White"), rowText(view, KeyColour));

    // Step 3: Colour ⋯ → Set to → Lavender. The chorus changes too (it tracks).
    LESSON_STEP(rowMenu(view, KeyColour, "Set to", "Lavender"), "Set to Lavender");
    LESSON_STEP(alsoChanged(view, "Also changed 1.0.2 Chorus", { "1.0.2 Chorus" }), answerOf(view)->text());
    LESSON_STEP(rowText(view, KeyColour).startsWith("Lavender"), rowText(view, KeyColour));

    // Step 4: Dimmer ⋯ → Level… 40.
    LESSON_STEP(rowMenu(view, KeyDimmer, "Level…"), "Level…");
    // It opens docked in the window, never behind it (Q61).
    LESSON_STEP(view->dockedPickerOpen(), "the Level picker, docked");
    LESSON_STEP(pickDockedLevel(view, 40), "Level 40, Apply");
    settle(50);
    qInfo().noquote() << "[L2] after Level:" << hint->text() << "|" << rowText(view, KeyDimmer);
    LESSON_STEP(rowText(view, KeyDimmer).startsWith("40%"), rowText(view, KeyDimmer));

    // Step 5: Make reusable: 40% joins the palettes.
    QLabel *reuse = stFind<QLabel>(view, QStringLiteral("stReuse:%1").arg(KeyDimmer));
    LESSON_STEP(reuse != nullptr && reuse->isVisible(), "Make reusable link");
    emit reuse->linkActivated(QStringLiteral("reuse"));
    settle(50);
    qInfo().noquote() << "[L2] after Make reusable:" << hint->text() << "|" << rowText(view, KeyDimmer);
    LESSON_STEP(paletteNamed(doc, "40%") != nullptr && !st->isInlinePalette(paletteNamed(doc, "40%")->id()),
                "40% is a palette");
    {
        // In the Library with the levels: Palettes → Dimmer → 40%.
        QTreeWidgetItem *row = libraryRow(view->library(), "40%");
        QStringList path;
        for (QTreeWidgetItem *p = row; p != nullptr; p = p->parent())
            path.prepend(p->text(0));
        qInfo().noquote() << "[L2] 40% in the Library:" << path.join(" → ") << "| path" << paletteNamed(doc, "40%")->path();
        LESSON_STEP(row != nullptr, "no 40% in the Library");
    }
    LESSON_STEP(rowText(view, KeyDimmer) == QStringLiteral("40%"), rowText(view, KeyDimmer));

    // Undo three times: the warm verse is back; Redo three times: the cool one.
    for (int i = 0; i < 3; ++i)
    {
        stFind<QToolButton>(view, "stUndo")->click();
        settle(50);
    }
    {
        const QStringList d = describe(doc);
        LESSON_STEP(d.value(2) == QStringLiteral("1.0.1 Verse: StepTops [Colour Warm White, Dimmer 75%]"), d.value(2));
    }
    for (int i = 0; i < 3; ++i)
    {
        stFind<QToolButton>(view, "stRedo")->click();
        settle(50);
    }
    {
        const QStringList d = describe(doc);
        LESSON_STEP(d.value(2) == QStringLiteral("1.0.1 Verse: StepTops [Colour Lavender, Dimmer 40%]"), d.value(2));
        LESSON_STEP(!st->isInlinePalette(paletteNamed(doc, "40%")->id()), "40% a one-off again after Redo");
    }

    // Steps 6-8: the chorus, then + Cue "Scream": TrussW-RGB and Lanterns,
    // then Red and Full dropped on the page: cue looks.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.2")), "select 1.0.2");
    settle(50);
    LESSON_STEP(newCueNamed(view, "Scream"), "new cue Scream");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.3", st->cue(view->currentCueId())->number);
    for (const QString &g : { QStringLiteral("TrussW-RGB"), QStringLiteral("Lanterns") })
    {
        const QString said = dropGroupOnPage(doc, view, g);
        qInfo().noquote() << "[L2] drop" << g << ":" << said;
        LESSON_STEP(said == QStringLiteral("a new layer on %1 in 1.0.3 Scream").arg(g), said);
    }
    for (const QString &pal : { QStringLiteral("Red"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnZone(doc, view, pal);
        qInfo().noquote() << "[L2] drop" << pal << ":" << said << "| after:" << hint->text();
        LESSON_STEP(said == QStringLiteral("%1 → cue look on 1.0.3 Scream: reaches 2 of 2 layers").arg(pal), said);
    }
    qInfo().noquote() << "[L2] rows:" << view->cueLayerItems().join(" | ");
    QLabel *looks = stFind<QLabel>(view, "stCueLooks");
    qInfo().noquote() << "[L2] cue looks:" << (looks ? looks->text() : QString());
    return true;
}

/* Lesson 1.3 with the mouse: front light on the verse (AT-W-ALL Warm White
   Full), aimed at Center; a solo cue with the AT-Spots aimed at Soloist DS. */
static bool lessonThreeByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    QLabel *hint = hintOf(view);
    // With COURSE_SHOTS: the Rig Overview at each "you should see".
    auto shot = [view, &shots](const QString &name) {
        if (shots.isEmpty())
            return;
        const quint32 cue = view->currentCueId();
        rigShot(view, cue, shots + QLatin1Char('/') + name + QStringLiteral(".png"));
        closeRig();
        view->selectNode(cue);
        settle();
    };

    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.1")), "select 1.0.1");
    settle(50);
    {
        const QString said = dropGroupOnPage(doc, view, "AT-W-ALL");
        LESSON_STEP(said == QStringLiteral("a new layer on AT-W-ALL in 1.0.1 Verse"), said);
    }
    for (const QString &pal : { QStringLiteral("Warm White"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnRow(doc, view, "AT-W-ALL", pal);
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer AT-W-ALL in 1.0.1 Verse").arg(pal)), said);
    }
    settle(300);
    qInfo() << "[L3] bare AT wash pan/tilt" << panTilt(doc, "SR AT Wash 1") << panTilt(doc, "SL AT Wash 1")
            << "dimmer" << channelValue(doc, "SR AT Wash 1", "Dimmer");
    LESSON_STEP(waitUntil([doc]() { return panTilt(doc, "SR AT Wash 1") == qMakePair(128, 32); }), "bare wash pan/tilt");
    shot(QStringLiteral("rig-verse-front"));
    {
        const QString said = dropTargetOnRow(doc, view, "AT-W-ALL", "Center");
        qInfo().noquote() << "[L3] drop Center:" << said << "| after:" << hint->text();
        LESSON_STEP(said.startsWith(QStringLiteral("Aim at Center → layer AT-W-ALL in 1.0.1 Verse")), said);
        LESSON_STEP(alsoChanged(view, "Also changed 2 other cues", { "1.0.2 Chorus", "1.0.3 Scream" }), answerOf(view)->text());
    }
    settle(300);
    qInfo() << "[L3] aimed AT wash pan/tilt" << panTilt(doc, "SR AT Wash 1") << panTilt(doc, "SL AT Wash 1");
    LESSON_STEP(waitUntil([doc]() { return panTilt(doc, "SR AT Wash 1") != qMakePair(128, 32); }), "the wash didn't move");
    shot(QStringLiteral("rig-verse-center"));

    // The solo: after the scream.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.3")), "select 1.0.3");
    settle(50);
    LESSON_STEP(newCueNamed(view, "Solo"), "new cue Solo");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.4", st->cue(view->currentCueId())->number);
    // Mode: Block -- the solo starts from a dark stage.
    {
        QComboBox *mode = stFind<QComboBox>(view, "stCueMode");
        LESSON_STEP(mode != nullptr, "Mode box");
        const int block = mode->findText(QStringLiteral("Block"), Qt::MatchStartsWith);
        LESSON_STEP(block >= 0, "no Block in Mode");
        mode->setCurrentIndex(block);
        emit mode->activated(block);
        settle(50);
        qInfo().noquote() << "[L3] mode items" << mode->itemText(0) << mode->itemText(1) << mode->itemText(2)
                          << "| after Block:" << hint->text() << "| rows:" << view->cueLayerItems().join(" | ");
        LESSON_STEP(st->cue(view->currentCueId())->mode == CueMode::Block, "not Block");
        // The tree says so (⊘ block) and the stage is dark until the spots come.
        bool badged = false;
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            for (int col = 0; col < (*it)->columnCount(); ++col)
                if ((*it)->text(0).contains(QStringLiteral("Solo"))
                    && (*it)->text(col) == QStringLiteral("B"))
                    badged = true;
        LESSON_STEP(badged, "no ⊘ block badge on the Solo");
        const auto dark = [doc]() {
            for (const char *name : { "SR Truss Wash 1", "SR Truss Cyc 1" })
                if (sends(doc, name).count(char(0)) != sends(doc, name).size())
                    return false;
            return true;
        };
        LESSON_STEP(waitUntil(dark), "the Block cue's stage is not dark: wash "
                    + QString::fromLatin1(sends(doc, "SR Truss Wash 1").toHex(' ')));
        LESSON_STEP(view->cueLayerItems().isEmpty(), view->cueLayerItems().join(" | "));
    }
    {
        const QString said = dropGroupOnPage(doc, view, "AT-Spots");
        LESSON_STEP(said == QStringLiteral("a new layer on AT-Spots in 1.0.4 Solo"), said);
    }
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnRow(doc, view, "AT-Spots", pal);
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer AT-Spots in 1.0.4 Solo").arg(pal)), said);
    }
    settle(300);
    // White at Full lights the floor: the spots' shutter rests closed, and
    // auto-open (the show's setting, on by default) opens it for a level.
    LESSON_STEP(waitUntil([doc]() { return channelValue(doc, "SR AT Spot", "Master Dimmer") == 255; }), "spot dimmer");
    qInfo() << "[L3] AT spot pan/tilt" << panTilt(doc, "SR AT Spot") << panTilt(doc, "SL AT Spot")
            << "shutter" << outputValue(doc, "SR AT Spot", "Strobe/Shutter");
    LESSON_STEP(doc->shutterAutoOpen()->isEnabled(), "auto-open is off in the lesson show");
    LESSON_STEP(waitUntil([doc]() { return outputValue(doc, "SR AT Spot", "Strobe/Shutter") >= 8; }), "spot shutter still closed");
    // It's auto-open that lights them: off, the shutter stays closed (the
    // handout's Stuck? row); on again, open.
    doc->shutterAutoOpen()->setEnabled(false);
    LESSON_STEP(waitUntil([doc]() { return outputValue(doc, "SR AT Spot", "Strobe/Shutter") < 8; }), "auto-open off, shutter still open");
    doc->shutterAutoOpen()->setEnabled(true);
    LESSON_STEP(waitUntil([doc]() { return outputValue(doc, "SR AT Spot", "Strobe/Shutter") >= 8; }), "auto-open on again, shutter closed");
    LESSON_STEP(waitUntil([doc]() { return panTilt(doc, "SR AT Spot") == qMakePair(0, 0); }),
                "the spot has a position already");
    shot(QStringLiteral("rig-solo-floor"));
    {
        const QString said = dropTargetOnRow(doc, view, "AT-Spots", "Soloist DS");
        qInfo().noquote() << "[L3] drop Soloist DS:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("Aim at Soloist DS → layer AT-Spots in 1.0.4 Solo")), said);
    }
    settle(300);
    qInfo() << "[L3] aimed AT spot pan/tilt" << panTilt(doc, "SR AT Spot") << panTilt(doc, "SL AT Spot");
    LESSON_STEP(waitUntil([doc]() { return panTilt(doc, "SR AT Spot") != qMakePair(0, 0); }), "the spot didn't move");
    shot(QStringLiteral("rig-solo"));
    // The preset: the spots turn to the soloist in the dark, in the Pose, so
    // the audience never sees them swing in lit (Show Review's MOV-08).
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.0")), "select 1.0.0");
    settle(50);
    {
        const QString said = dropGroupOnPage(doc, view, "AT-Spots");
        LESSON_STEP(said == QStringLiteral("a new layer on AT-Spots in 1.0.0 Pose"), said);
    }
    {
        const QString said = dropPaletteOnRow(doc, view, "AT-Spots", "Out");
        LESSON_STEP(said.startsWith(QStringLiteral("Out → layer AT-Spots in 1.0.0 Pose")), said);
    }
    {
        const QString said = dropTargetOnRow(doc, view, "AT-Spots", "Soloist DS");
        LESSON_STEP(said.startsWith(QStringLiteral("Aim at Soloist DS → layer AT-Spots in 1.0.0 Pose")), said);
    }
    settle(300);
    qInfo().noquote() << "[L3] solo rows:" << view->cueLayerItems().join(" | ");
    return true;
}

/* Types @a seconds into a time box on the cue page, as a student does:
   select what's there, type, Return. */
/* Types @a seconds into @a box as a student would. False when the box isn't
   on show: a lesson that types into a hidden box (one the page no longer
   shows, or on another tab) would pass while the handout's step can't be
   done. */
static bool typeSeconds(QDoubleSpinBox *box, const QString &seconds)
{
    if (box == nullptr || !box->isVisible())
    {
        s_shotWhy = QStringLiteral("typeSeconds: (%1) is not on show")
                        .arg(box == nullptr ? QStringLiteral("no box") : box->objectName());
        return false;
    }
    box->setFocus();
    box->selectAll();
    QTest::keyClicks(box, seconds);
    QTest::keyClick(box, Qt::Key_Return);
    settle();
    return true;
}

/* Lesson 1.4 with the mouse: fades and a hold, typed on each cue's page. */
static bool lessonFourByMouse(Doc *doc, ShowTreeView *view)
{
    ShowTreeController *st = doc->showTree();
    struct Timing { QString cue; QString fadeIn, fadeOut, hold; };
    const QList<Timing> timings = {
        { "1.0.0", "3", QString(), QString() },     // Pose: the cyc breathes in
        { "1.0.1", "2", QString(), QString() },     // Verse
        // Chorus 1.0.2 stays a snap (0).
        { "1.0.3", QString(), "3", "2" },           // Scream: snap in, holds 2 s, melts away
        { "1.0.4", "3", QString(), QString() },     // Solo: fades up as the scream goes
    };
    for (const Timing &t : timings)
    {
        LESSON_STEP(view->selectNode(cueNumbered(doc, t.cue)), "select " + t.cue);
        settle(50);
        if (!t.fadeIn.isEmpty())
            LESSON_STEP(typeSeconds(view->m_cueFadeIn, t.fadeIn), "type the fade in of " + t.cue);
        if (!t.fadeOut.isEmpty())
            LESSON_STEP(typeSeconds(view->m_cueFadeOut, t.fadeOut), "type the fade out of " + t.cue);
        if (!t.hold.isEmpty())
        {
            // The hold is the Edit tab's "Next cue plays on" row: Auto-follow
            // after N s (the Hold box itself is never shown).
            QComboBox *mode = view->m_cueFollowMode;
            LESSON_STEP(mode->isVisibleTo(view), "the Next cue plays on row is on show for " + t.cue);
            mode->setCurrentIndex(mode->findData(1));
            emit mode->activated(mode->currentIndex());
            LESSON_STEP(typeSeconds(view->m_cueFollowSecs, t.hold), "type the auto-follow of " + t.cue);
        }
        const Cue *c = st->cue(cueNumbered(doc, t.cue));
        qInfo().noquote() << "[L4]" << t.cue << c->fadeIn << c->fadeOut << c->hold << "|" << hintOf(view)->text();
        LESSON_STEP(t.fadeIn.isEmpty() || c->fadeIn == uint(t.fadeIn.toInt() * 1000), "fade in " + t.cue);
        LESSON_STEP(t.fadeOut.isEmpty() || c->fadeOut == uint(t.fadeOut.toInt() * 1000), "fade out " + t.cue);
        LESSON_STEP(t.hold.isEmpty() || c->hold == uint(t.hold.toInt() * 1000), "hold " + t.cue);
    }
    // The tree says each cue's timing.
    QStringList rows;
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->text(0).startsWith(QLatin1String("1.0.")))
            rows << (*it)->text(0) + " / " + (*it)->text(1);
    qInfo().noquote() << "[L4] tree:" << rows.join(" | ");
    return true;
}

static const CueList *listNamed(Doc *doc, const QString &name)
{
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
            if (l.name == name)
                return &l;
    return nullptr;
}

void CourseShow_Test::buildLessonShows()
{
    if (qEnvironmentVariableIsEmpty("COURSE_BUILD"))
        QSKIP("set COURSE_BUILD=1 to make Lessons 1.2-1.5's show files");
    QVERIFY(QFile::exists(kL1Finish));
    QVERIFY(QFile::remove(kL2Start) || !QFile::exists(kL2Start));
    QVERIFY(QFile::copy(kL1Finish, kL2Start));
    QVERIFY(stampLevel(kL2Start, lessonLevel(QStringLiteral("1.2"))));

    QVERIFY(open(kL2Start));
    QVERIFY(lessonTwoByMouse(m_app->doc(), showTree()));
    QCOMPARE(saveLessonFile(m_app, kL2Finish), QFile::NoError);
    m_app->doc()->resetModified();

    QVERIFY(QFile::remove(kL3Start) || !QFile::exists(kL3Start));
    QVERIFY(QFile::copy(kL2Finish, kL3Start));
    QVERIFY(stampLevel(kL3Start, lessonLevel(QStringLiteral("1.2"))));
    QVERIFY(open(kL3Start));
    QVERIFY(lessonThreeByMouse(m_app->doc(), showTree()));
    QCOMPARE(saveLessonFile(m_app, kL3Finish), QFile::NoError);
    m_app->doc()->resetModified();

    QVERIFY(QFile::remove(kL4Start) || !QFile::exists(kL4Start));
    QVERIFY(QFile::copy(kL3Finish, kL4Start));
    QVERIFY(stampLevel(kL4Start, lessonLevel(QStringLiteral("1.2"))));
    QVERIFY(open(kL4Start));
    QVERIFY(lessonFourByMouse(m_app->doc(), showTree()));
    QCOMPARE(saveLessonFile(m_app, kL4Finish), QFile::NoError);
    m_app->doc()->resetModified();

    // Lesson 1.5 runs the show: it starts from 1.4's finish and saves nothing.
    QVERIFY(QFile::remove(kL5Start) || !QFile::exists(kL5Start));
    QVERIFY(QFile::copy(kL4Finish, kL5Start));
    QVERIFY(stampLevel(kL5Start, lessonLevel(QStringLiteral("1.2"))));
}

/* The Run tab, brought forward as a student clicks its tab. */
static CueRunner *runTab(App *app)
{
    CueRunner *run = app->findChild<CueRunner *>(QStringLiteral("cueRunner"));
    if (run == nullptr)
        run = app->findChild<CueRunner *>();
    if (run != nullptr)
        app->m_tab->setCurrentWidget(run);
    settle(100);
    return run;
}

/* The Run tab's row for cue @a number. */
static QTreeWidgetItem *runRow(CueRunner *run, const QString &number)
{
    for (QTreeWidgetItemIterator it(run->cueTree()); *it; ++it)
        if ((*it)->text(1) == number)
            return *it;
    return nullptr;
}

static void press(CueRunner *run, const char *button)
{
    QToolButton *b = run->findChild<QToolButton *>(QLatin1String(button));
    b->click();
    // In Operate the Run tab's Stop takes two presses (UX review M2).
    if (qstrcmp(button, "crStop") == 0 && b->text() == QLatin1String("Press Again"))
        b->click();
}

void CourseShow_Test::lessonFourPlaysTheFades()
{
    QVERIFY(open(kL4Finish));
    Doc *doc = m_app->doc();
    {
        // In the Show Tree, a click on a cue shows it at once: fades are
        // for GO (the handout says so).
        ShowTreeView *view = showTree();
        QVERIFY(view->selectNode(cueNumbered(doc, "1.0.0")));
        QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), kRigWait);
        QVERIFY(view->selectNode(doc->showTree()->productions().first().id));
        settle(300);
    }
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    QStringList timing;
    for (QTreeWidgetItemIterator it(run->cueTree()); *it; ++it)
        timing << (*it)->text(1) + " " + (*it)->text(3);
    qInfo().noquote() << "[L4] Run tab timing:" << timing.join(" | ");

    // GO: the Pose fades in over 3 s -- seen part way (not a snap), then
    // all there. Polled: on a busy machine the fade's frames come late.
    press(run, "crGo");
    const auto partWay = [doc]() {
        const uchar b = uchar(sends(doc, "SR Truss Cyc 1").at(2));
        return b > 20 && b < 235;
    };
    QVERIFY2(waitUntil(partWay), qPrintable(sends(doc, "SR Truss Cyc 1").toHex(' ')));
    qInfo() << "[L4] cyc blue part way" << uchar(sends(doc, "SR Truss Cyc 1").at(2));
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), kRigWait);

    // GO, GO: Verse (2 s), Chorus (a snap).
    press(run, "crGo");
    QTest::qWait(2600);
    press(run, "crGo");
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "US Step 1"), QByteArray("\xff\x00\xff", 3), kRigWait);

    /* GO: the Scream snaps in, holds 2 s, then the Solo comes by itself.
       The Scream is only there for those 2 s, and a busy machine (the
       coverage run) can leave this thread that long between two looks: so
       what came up is written down as it happens -- the list's steps, the
       wash's highest level sent -- not looked for in the act. */
    Chaser *list = run->chaser();
    QVERIFY(list != nullptr);
    QObject watch;
    QStringList came;
    connect(list, &Chaser::currentStepChanged, &watch, [&came, list](int step) { came << list->stepCue(step); });
    auto washPeak = std::make_shared<std::atomic<int>>(0);
    for (const Fixture *fx : doc->fixtures())
        if (fx->name() == QLatin1String("SR Truss Wash 1"))
        {
            const int address = int(fx->address());
            connect(doc->inputOutputMap()->universes().at(int(fx->universe())), &Universe::universeWritten, &watch,
                    [washPeak, address](quint32, const QByteArray &data) {
                        if (address < data.size() && uchar(data.at(address)) > washPeak->load())
                            washPeak->store(uchar(data.at(address)));
                    }, Qt::DirectConnection);
        }
    press(run, "crGo");
    QTRY_VERIFY2_WITH_TIMEOUT(came.contains(QStringLiteral("1.0.3")), qPrintable(came.join(' ')), kRigWait);
    qInfo().noquote() << "[L4] scream now:" << run->nowText() << "| next:" << run->nextText();
    QTRY_VERIFY2_WITH_TIMEOUT(washPeak->load() > 200, qPrintable(QString::number(washPeak->load())), kRigWait);
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.4"), kRigWait);
    qInfo().noquote() << "[L4] after the hold:" << run->nowText() << "| wash" << sends(doc, "SR Truss Wash 1").toHex(' ')
                      << "| spot dimmer" << channelValue(doc, "SR AT Spot", "Master Dimmer");
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Wash 1", 3), QByteArray("\x00\x00\x00", 3), 6000);
    QTRY_COMPARE_WITH_TIMEOUT(channelValue(doc, "SR AT Spot", "Master Dimmer"), 255, 6000);
    press(run, "crStop");
    settle(200);
    doc->resetModified();
}

void CourseShow_Test::lessonFiveRunsTheShow()
{
    QVERIFY(open(kL5Start));
    Doc *doc = m_app->doc();
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    // Show time: Operate first, as the handout says.
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    QTRY_COMPARE_WITH_TIMEOUT(run->modeText(), QStringLiteral("LIVE"), kRigWait);
    qInfo().noquote() << "[L5] mode:" << run->modeText() << "| header:" << run->headerText()
                      << "| next:" << run->nextText();
    QVERIFY2(run->nextText().contains("1.0.0"), qPrintable(run->nextText()));

    // "GO" twice: Pose, Verse.
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.0"), kRigWait);
    QTest::qWait(3300);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.1"), kRigWait);
    QTest::qWait(2300);
    // Back: the Pose again.
    press(run, "crBack");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.0"), kRigWait);
    QTest::qWait(500);
    qInfo().noquote() << "[L5] after Back:" << run->nowText() << "| next:" << run->nextText();
    QVERIFY2(run->nowText().contains("1.0.0"), qPrintable(run->nowText()));

    // "Standby cue 1.0.2": click its row -- in Operate that only picks it
    // (Q441) -- then Load.
    QTreeWidgetItem *chorus = runRow(run, "1.0.2");
    QVERIFY(chorus != nullptr);
    QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      run->cueTree()->visualItemRect(chorus).center());
    settle(100);
    QVERIFY2(!chorus->text(0).contains("STANDBY"), qPrintable(chorus->text(0)));
    QVERIFY2(!run->nextText().contains("1.0.2"), qPrintable(run->nextText()));
    QVERIFY(run->loadButton() != nullptr);
    QCOMPARE(run->loadButton()->text(), QStringLiteral("Load 1.0.2"));
    run->loadButton()->click();
    settle(100);
    qInfo().noquote() << "[L5] after LOAD:" << run->nextText() << "| state:" << chorus->text(0);
    QVERIFY2(run->nextText().contains("1.0.2"), qPrintable(run->nextText()));
    QVERIFY2(chorus->text(0).contains("STANDBY"), qPrintable(chorus->text(0)));
    // "GO": the chorus, though the verse was next.
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.2"), kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "US Step 1"), QByteArray("\xff\x00\xff", 3), kRigWait);

    // Double-click the Solo: in Operate it goes on STANDBY (UX review M1:
    // a stray double-click must not play a cue mid-show), then GO plays it.
    QTreeWidgetItem *solo = runRow(run, "1.0.4");
    QVERIFY(solo != nullptr);
    // A double-click, as the mouse sends it: a click, then the second press.
    const QPoint at = run->cueTree()->visualItemRect(solo).center();
    QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QTest::mouseDClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    settle(50);
    QTRY_VERIFY_WITH_TIMEOUT(run->nextText().contains("1.0.4"), kRigWait);
    QVERIFY2(run->nowText().contains("1.0.2"), qPrintable(run->nowText()));
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.4"), kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(channelValue(doc, "SR AT Spot", "Master Dimmer"), 255, 6000);
    qInfo().noquote() << "[L5] after the jump:" << run->nowText() << "| next:" << run->nextText();

    // Stop: the stage goes dark -- within kRigWait, and it takes two ticks
    // (~45 ms), also at a load of 80. It once stayed at full under a loaded
    // gate: the universes then got their frames through this (GUI) thread,
    // so the engine stopped the cue but the rig held its last frame for as
    // long as this thread was away (MasterTimer_Test::
    // aStopReachesTheUniversesWithTheGuiThreadBusy). If it ever comes back,
    // say what still plays, what Stop said and whether the engine ticked.
    QStringList said;
    const QMetaObject::Connection sc = connect(doc->showControl(), &ShowControl::commandHandled, this,
                                               [&said](const QString &w, bool done) {
                                                   said << QStringLiteral("%1 (%2)").arg(w, done ? QStringLiteral("done") : QStringLiteral("refused"));
                                               });
    static QAtomicInt ticks;
    ticks.storeRelaxed(0);
    const QMetaObject::Connection tc = connect(doc->masterTimer(), &MasterTimer::tickReady, doc->masterTimer(),
                                               []() { ticks.ref(); }, Qt::DirectConnection);
    press(run, "crStop");
    QElapsedTimer sinceStop;
    sinceStop.start();
    while (sinceStop.elapsed() < kRigWait && channelValue(doc, "SR AT Spot", "Master Dimmer") != 0)
        QTest::qWait(20);
    disconnect(sc);
    disconnect(tc);
    QStringList running;
    for (Function *f : doc->functions())
        if (f != nullptr && f->isRunning())
            running << f->name();
    QVERIFY2(channelValue(doc, "SR AT Spot", "Master Dimmer") == 0,
             qPrintable(QStringLiteral("spot dimmer %1, %2 ms and %3 ticks after Stop; Stop said: %4; still running: %5")
                            .arg(channelValue(doc, "SR AT Spot", "Master Dimmer"))
                            .arg(sinceStop.elapsed()).arg(ticks.loadRelaxed())
                            .arg(said.isEmpty() ? QStringLiteral("nothing") : said.join(QStringLiteral("; ")))
                            .arg(running.isEmpty() ? QStringLiteral("nothing") : running.join(QStringLiteral(", ")))));
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "US Step 1"), QByteArray("\x00\x00\x00", 3), kRigWait);
    // Stop stops in place: GO brings the same cue back.
    QTRY_VERIFY_WITH_TIMEOUT(run->nextText().contains("1.0.4"), kRigWait);
    qInfo().noquote() << "[L5] after Stop:" << run->nowText() << "| next:" << run->nextText();
    // Back to Design: nothing runs, and it still asks (bench XT25, 0.7).
    settle(300);
    answerLeaveOperate();   // leaving Operate always asks (bench XT25)
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Design);
    doc->resetModified();
}

/* Each cue's layers and cue looks, with timing: what a lesson makes. */
static QStringList describeAll(Doc *doc)
{
    QStringList out = describe(doc) + cueLooks(doc);
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
        {
            if (l.baseCue != ShowTree::invalidId())
                out << QStringLiteral("%1 base %2").arg(l.name, doc->showTree()->cue(l.baseCue)
                                                                 ? doc->showTree()->cue(l.baseCue)->number : "?");
            for (const Cue &c : l.cues)
            {
                out << QStringLiteral("%1 mode %2 in %3 out %4 hold %5").arg(c.number).arg(int(c.mode))
                       .arg(c.fadeIn).arg(c.fadeOut).arg(c.hold);
                // Level 2: a cue's sub-cues, each with its layers and how it advances.
                for (const CueList &sl : p.lists)
                    if (sl.isSubCues() && sl.subOf == c.id)
                        for (const Cue &sc : sl.cues)
                        {
                            QStringList layers;
                            for (const Layer &ly : sc.layers)
                            {
                                QStringList looks;
                                for (const Look &lk : ly.looks)
                                    for (quint32 pid : lk.palettes)
                                        looks << (doc->palette(pid) ? doc->palette(pid)->name() : QStringLiteral("?"));
                                layers << QStringLiteral("%1 [%2]").arg(doc->showTree()->targetLabel(ly.target), looks.join(", "));
                            }
                            out << QStringLiteral("%1 sub %2 %3: %4 %5").arg(c.number, sc.number, sc.name, layers.join("; "),
                                                                         sc.follow ? QStringLiteral("auto %1").arg(sc.wait)
                                                                                   : QStringLiteral("Sub GO"));
                        }
                // Level 2: what a layer lets go of (Release).
                for (const Layer &ly : c.layers)
                    if (ly.release)
                        out << QStringLiteral("%1 releases %2").arg(c.number, ly.name.isEmpty()
                                                                    ? doc->showTree()->targetLabel(ly.target) : ly.name);
            }
        }
    return out;
}

void CourseShow_Test::aMouseBuiltShowSavesOpensAndPlays()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString saved = dir.filePath(QStringLiteral("my-show.qlcc"));

    QVERIFY(open(kL1Start));
    QVERIFY(lessonOneByMouse(m_app->doc(), showTree()));
    QVERIFY(lessonTwoByMouse(m_app->doc(), showTree()));
    QVERIFY(lessonThreeByMouse(m_app->doc(), showTree()));
    QVERIFY(lessonFourByMouse(m_app->doc(), showTree()));
    const QStringList built = describeAll(m_app->doc());
    QVERIFY(!built.isEmpty());

    QCOMPARE(m_app->saveXML(saved), QFile::NoError);
    QVERIFY(QFileInfo(saved).size() > 0);
    QVERIFY(open(saved));
    QCOMPARE(describeAll(m_app->doc()), built);
    // And it is the course's own Lesson 1.4 finish.
    QVERIFY(open(kL4Finish));
    QCOMPARE(describeAll(m_app->doc()), built);

    // The reopened show plays: GO, and the Pose lights the cyc blue.
    QVERIFY(open(saved));
    Doc *doc = m_app->doc();
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    QVERIFY2(run->nextText().contains("1.0.0"), qPrintable(run->nextText()));
    press(run, "crGo");
    QTRY_VERIFY2_WITH_TIMEOUT(run->nowText().contains("1.0.0"), qPrintable(run->nowText()), kRigWait);
    QVERIFY2(waitUntil([doc]() { return sends(doc, "SR Truss Cyc 1") == QByteArray("\x00\x00\xff", 3); }),
             qPrintable(sends(doc, "SR Truss Cyc 1").toHex(' ')));
    press(run, "crStop");
    settle(200);
    doc->resetModified();
}

void CourseShow_Test::lessonsOneTwoToOneFourWithTheMouse()
{
    struct L { QString start, finish; bool (*byMouse)(Doc *, ShowTreeView *); };
    const QList<L> lessons = {
        { kL2Start, kL2Finish, [](Doc *d, ShowTreeView *v) { return lessonTwoByMouse(d, v); } },
        { kL3Start, kL3Finish, [](Doc *d, ShowTreeView *v) { return lessonThreeByMouse(d, v); } },
        { kL4Start, kL4Finish, [](Doc *d, ShowTreeView *v) { return lessonFourByMouse(d, v); } },
    };
    QStringList before;
    for (const L &l : lessons)
    {
        QVERIFY2(open(l.start), qPrintable(l.start));
        // Each lesson starts where the one before finished.
        if (!before.isEmpty())
            QCOMPARE(describeAll(m_app->doc()), before);
        s_lessonWhy.clear();
        QVERIFY2(l.byMouse(m_app->doc(), showTree()), qPrintable(l.start + QStringLiteral(": ") + s_lessonWhy));
        const QStringList built = describeAll(m_app->doc());
        m_app->doc()->resetModified();
        QVERIFY(open(l.finish));
        QCOMPARE(describeAll(m_app->doc()), built);
        before = built;
    }
    QVERIFY(open(kL5Start));
    QCOMPARE(describeAll(m_app->doc()), before);
    // Lesson 1.2's start is Lesson 1.1's finish.
    QVERIFY(open(kL1Finish));
    const QStringList l1 = describeAll(m_app->doc());
    QVERIFY(open(kL2Start));
    QCOMPARE(describeAll(m_app->doc()), l1);
}

void CourseShow_Test::lessonZeroEightTheVirtualStage()
{
    // Lesson 0.8: the finished Lesson 1.1, the Rig Overview, its views and
    // room light, and GO three times.
    QVERIFY(open(kL1Finish));
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr);
    mon->toggleStageOverview();
    settle(300);
    QVERIFY(mon->m_overviewDlg != nullptr && mon->m_overviewDlg->isVisible());
    QCOMPARE(mon->m_overviewDlg->windowTitle(), QStringLiteral("Rig Overview"));
    QList<QComboBox *> combos = mon->m_overviewDlg->findChildren<QComboBox *>();
    QVERIFY(combos.count() >= 2);
    QStringList views, rooms;
    for (int i = 0; i < combos.at(0)->count(); ++i)
        views << combos.at(0)->itemText(i);
    for (int i = 0; i < combos.at(1)->count(); ++i)
        rooms << combos.at(1)->itemText(i);
    // No follow spot in this show: the Operator views join the list only once
    // the show has one (Q293).
    QCOMPARE(views, QStringList({ "Top", "Front", "Back", "Side", "45°" }));
    QCOMPARE(rooms, QStringList({ "Work light", "House", "Dim", "Blackout" }));
    QCOMPARE(combos.at(0)->currentText(), QStringLiteral("45°"));
    QCOMPARE(combos.at(1)->currentText(), QStringLiteral("House"));
    QStringList buttons;
    for (QToolButton *b : mon->m_overviewDlg->findChildren<QToolButton *>())
        if (b->isCheckable())
            buttons << QStringLiteral("%1=%2").arg(b->text()).arg(b->isChecked());
    qInfo().noquote() << "[L0] Rig Overview toggles:" << buttons.join(", ");
    QVERIFY(buttons.contains("Live=1"));
    closeRig();

    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    for (const QString cue : { "1.0.0", "1.0.1", "1.0.2" })
    {
        press(run, "crGo");
        QTRY_VERIFY2_WITH_TIMEOUT(run->nowText().contains(cue), qPrintable(run->nowText()), kRigWait);
    }
    press(run, "crStop");
    settle(200);
    m_app->doc()->resetModified();
}

void CourseShow_Test::lessonTwoColourPicker()
{
    // Lesson 1.2's extension: ⋯ → Colour… on the verse's StepTops, a colour
    // picked in the colour window and OK.
    QVERIFY(open(kL2Finish));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.1")));
    settle(50);
    QVERIFY(clickCueRow(view, "StepTops"));
    QVERIFY(rowMenu(view, KeyColour, "Colour…"));
    QVERIFY(view->dockedPickerOpen());          // in the window (Q61)
    QVERIFY(pickDockedColour(view, QColor(0x6a, 0x0d, 0xad)));
    settle(100);
    qInfo().noquote() << "[L2] picked colour row:" << rowText(view, KeyColour);
    QVERIFY2(rowText(view, KeyColour).startsWith("Dark Purple-ish"), qPrintable(rowText(view, KeyColour)));
    QVERIFY(stFind<QLabel>(view, QStringLiteral("stReuse:%1").arg(KeyColour)) != nullptr);

    // The puzzle: a cue look on the Pose reaches none of its layers (its
    // one layer sets its own colour).
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.0")));
    settle(50);
    const QString said = dropPaletteOnZone(doc, view, "Green");
    qInfo().noquote() << "[L2] Green on the Pose:" << said;
    QCOMPARE(said, QStringLiteral("Green → cue look on 1.0.0 Pose: reaches 0 of 1 layers"));
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), kRigWait);
    doc->resetModified();
}

void CourseShow_Test::lessonThreeExtension()
{
    // Lesson 1.3's extension: the spots aimed elsewhere with ⋯ → Set to on
    // the Position row; a back light behind the soloist.
    QVERIFY(open(kL3Finish));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.4")));
    settle(50);
    QVERIFY(clickCueRow(view, "AT-Spots"));
    const QPair<int, int> soloist = panTilt(doc, "SR AT Spot");
    QVERIFY(rowMenu(view, KeyPosition, "Set to", "Aim Center"));
    settle(300);
    QVERIFY2(rowText(view, KeyPosition).startsWith("Aim Center"), qPrintable(rowText(view, KeyPosition)));
    QTRY_VERIFY_WITH_TIMEOUT(panTilt(doc, "SR AT Spot") != soloist, kRigWait);
    stFind<QToolButton>(view, "stUndo")->click();
    settle(300);
    QTRY_COMPARE_WITH_TIMEOUT(panTilt(doc, "SR AT Spot"), soloist, kRigWait);

    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.4")));
    settle(50);
    QCOMPARE(dropGroupOnPage(doc, view, "TrussW-RGB"), QStringLiteral("a new layer on TrussW-RGB in 1.0.4 Solo"));
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("25%") })
        QVERIFY(dropPaletteOnRow(doc, view, "TrussW-RGB", pal).startsWith(pal + " → layer TrussW-RGB in 1.0.4 Solo"));
    settle(300);
    QVERIFY2(cueRow(view, "TrussW-RGB") != nullptr && cueRow(view, "TrussW-RGB")->text().contains("Blue, 25%"),
             qPrintable(view->cueLayerItems().join(" | ")));
    const auto blue25 = [doc]() {
        const QByteArray wash = sends(doc, "SR Truss Wash 1");
        return uchar(wash.at(0)) == 0 && uchar(wash.at(2)) > 40 && uchar(wash.at(2)) < 90;
    };
    QVERIFY2(waitUntil(blue25), qPrintable(sends(doc, "SR Truss Wash 1").toHex(' ')));
    doc->resetModified();
}

void CourseShow_Test::lessonFiveOperate()
{
    // Lesson 1.5's show time: the Operate button (top right) makes it LIVE;
    // then a click on a cue in the Show Tree doesn't touch the stage; Stop,
    // and Design again.
    QVERIFY(open(kL5Start));
    Doc *doc = m_app->doc();
    QCOMPARE(m_app->m_modeToggleAction->text().remove(QLatin1Char('&')), QStringLiteral("Operate"));
    // Before the House Opens comes up first (Q441); Go to Operate goes on.
    App::setPreshowOfferEnabled(true);
    auto offerOff = qScopeGuard([]() { App::setPreshowOfferEnabled(false); });
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Design);
    PreshowCheck *preshow = PreshowCheck::shared();
    QVERIFY(preshow != nullptr && preshow->isOfferingOperate());
    preshow->goOperateButton()->click();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    QCOMPARE(m_app->m_modeToggleAction->text(), QStringLiteral("Design"));
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(run->modeText(), QStringLiteral("LIVE"), kRigWait);
    QVERIFY(!m_app->m_fileOpenAction->isEnabled());

    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.0"), kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), 5000);
    // In LIVE, the Show Tree shows nothing new on stage: the Scream clicked
    // there doesn't turn the stage red.
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.3")));
    QTest::qWait(600);
    QCOMPARE(sends(doc, "SR Truss Wash 1"), QByteArray("\x00\x00\x00", 3));
    QCOMPARE(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3));
    qInfo().noquote() << "[L5] Show Tree in LIVE says:" << hintOf(view)->text();

    run = runTab(m_app);
    press(run, "crStop");
    /* Dark within the same kRigWait (it takes ~20-45 ms, also at a load of
       100). Once, under a gate at a load of ~187, it stayed 00 00 FF; that
       never came back in 56 runs. If it does, say what still plays: a stop
       that was lost (1.0.0 or its list still running) or a starved engine
       (nothing running, the output not yet written). */
    QElapsedTimer sinceStop;
    sinceStop.start();
    while (sinceStop.elapsed() < kRigWait && sends(doc, "SR Truss Cyc 1") != QByteArray("\x00\x00\x00", 3))
        QTest::qWait(20);
    QStringList running;
    for (Function *f : doc->functions())
        if (f != nullptr && f->isRunning())
            running << f->name();
    QVERIFY2(sends(doc, "SR Truss Cyc 1") == QByteArray("\x00\x00\x00", 3),
             qPrintable(QStringLiteral("cyc %1 %2 ms after Stop; still running: %3")
                            .arg(QString::fromLatin1(sends(doc, "SR Truss Cyc 1").toHex(' ')))
                            .arg(sinceStop.elapsed())
                            .arg(running.isEmpty() ? QStringLiteral("nothing") : running.join(QStringLiteral(", ")))));
    settle(300);
    answerLeaveOperate();   // leaving Operate always asks (bench XT25)
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Design);
    QTRY_COMPARE_WITH_TIMEOUT(run->modeText(), QStringLiteral("DESIGN"), kRigWait);
    doc->resetModified();
}

void CourseShow_Test::lessonFiveLateCue()
{
    // Lesson 1.5's extension 3, in Design: a point cue after the Chorus,
    // dragged after the Solo (renumbered for its place), and Undo.
    QVERIFY(open(kL5Start));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = showTree();
    QCOMPARE(doc->mode(), Doc::Design);
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.2")));
    settle(50);
    QVERIFY(newCueNamed(view, "Fill"));
    const quint32 hit = view->currentCueId();
    QCOMPARE(st->cue(hit)->number, QStringLiteral("1.0.2.5"));
    const CueList *list = st->listOfCue(hit);
    QVERIFY(list != nullptr);
    QCOMPARE(list->indexOf(hit), list->indexOf(cueNumbered(doc, "1.0.2")) + 1);
    QCOMPARE(cueNumbered(doc, "1.0.3"), list->cues.at(list->indexOf(hit) + 1).id);

    QCOMPARE(dropGroupOnPage(doc, view, "Lanterns"), QStringLiteral("a new layer on Lanterns in 1.0.2.5 Fill"));
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
        QVERIFY(dropPaletteOnRow(doc, view, "Lanterns", pal).startsWith(pal + " → layer Lanterns in 1.0.2.5 Fill"));
    settle(100);
    QVERIFY2(cueRow(view, "Lanterns") != nullptr && cueRow(view, "Lanterns")->text().contains("White, Full"),
             qPrintable(view->cueLayerItems().join(" | ")));

    // The drag onto the lower half of 1.0.4 Solo: the note first, then the drop.
    const quint32 solo = cueNumbered(doc, "1.0.4");
    bool refused = true;
    const QString note = view->cuesDropHint({ hit }, solo, true, &refused);
    QVERIFY2(!refused && note.contains("1.0.5"), qPrintable(note));
    QVERIFY(view->dropCues({ hit }, solo, true));
    settle(100);
    QCOMPARE(st->cue(hit)->number, QStringLiteral("1.0.5"));
    list = st->listOfCue(hit);
    QCOMPARE(list->indexOf(hit), int(list->cues.count()) - 1);
    QCOMPARE(st->cue(solo)->number, QStringLiteral("1.0.4"));
    QVERIFY(cueNumbered(doc, "1.0.3") != ShowTree::invalidId());

    stFind<QToolButton>(view, "stUndo")->click();
    settle(100);
    QCOMPARE(st->cue(hit)->number, QStringLiteral("1.0.2.5"));
    list = st->listOfCue(hit);
    QCOMPARE(list->indexOf(hit), list->indexOf(cueNumbered(doc, "1.0.2")) + 1);
    doc->resetModified();
}

static QList<quint32> fixturesOf(Doc *doc, const QString &group)
{
    FixtureGroup *g = groupNamed(doc, group);
    return g == nullptr ? QList<quint32>() : g->fixtureList();
}

void CourseShow_Test::lessonStageLooks()
{
    // Lesson 3.3: what each kind of light is drawn as, on Auto; the plot's
    // Show menu; Plot Symbol ▸ Lantern for the Lanterns.
    QVERIFY(open(kClassroom));
    Doc *doc = m_app->doc();
    QStringList seen;
    for (Fixture *f : doc->fixtures())
    {
        const QString line = QStringLiteral("%1 (%2) -> %3")
            .arg(QString(f->name()).remove(QRegularExpression(" ?[0-9]+$| Top S[RL]$")),
                 f->fixtureDef() != nullptr ? f->fixtureDef()->model() : QStringLiteral("generic"),
                 Fixture::stageLookName(f->autoStageLook()));
        if (!seen.contains(line))
            seen << line;
    }
    qInfo().noquote() << "[3.3] Auto looks:" << seen.join(" | ");
    QVERIFY(!doc->monitorProperties()->autoStageLooks());

    QAction *autoLooks = nullptr;
    for (QAction *a : Monitor::instance()->findChildren<QAction *>())
        if (a->text() == QLatin1String("Show Auto Fixtures as Their Closest Plot Symbol"))
            autoLooks = a;
    QVERIFY(autoLooks != nullptr);
    autoLooks->trigger();
    settle(50);
    QVERIFY(doc->monitorProperties()->autoStageLooks());

    // Fixtures tab: right-click the Lanterns → Plot Symbol ▸.
    const QList<quint32> lanterns = fixturesOf(doc, "Lanterns");
    QCOMPARE(lanterns.count(), 6);
    QMenu menu;
    FixtureManager::fillStageLookMenu(&menu, doc, lanterns);
    QStringList sections, items;
    for (QAction *a : menu.actions())
        (a->isSeparator() ? sections : items) << a->text();
    QCOMPARE(sections, QStringList({ "Moving", "Fixed conventional", "Fixed LED", "Effects",
                                     "Practicals", "Scenery" }));
    qInfo().noquote() << "[3.3] Lanterns' Plot Symbol menu:" << items.join(" | ");
    QVERIFY(items.first().startsWith("Auto"));
    QAction *lantern = menu.findChild<QAction *>(
        QStringLiteral("stageLook_%1").arg(Fixture::stageLookToString(Fixture::LanternLook)));
    QVERIFY(lantern != nullptr);
    QCOMPARE(lantern->text(), QStringLiteral("Lantern"));
    lantern->trigger();
    settle(50);
    for (quint32 id : lanterns)
        QCOMPARE(doc->fixture(id)->stageLook(), Fixture::LanternLook);
    QCOMPARE(Fixture::stageLookSection(Fixture::LanternLook), int(Fixture::PracticalSection));

    // The front washes: Auto guesses a spot; they are round washes.
    const QList<quint32> washes = fixturesOf(doc, "AT-W-ALL");
    QCOMPARE(washes.count(), 4);
    QMenu washMenu;
    FixtureManager::fillStageLookMenu(&washMenu, doc, washes);
    QCOMPARE(washMenu.actions().first()->text(), QStringLiteral("Auto (Moving head spot)"));
    QAction *round = washMenu.findChild<QAction *>(
        QStringLiteral("stageLook_%1").arg(Fixture::stageLookToString(Fixture::MovingRoundWashLook)));
    QVERIFY(round != nullptr);
    QCOMPARE(round->text(), QStringLiteral("Moving head round wash"));
    round->trigger();
    settle(50);
    for (quint32 id : washes)
        QCOMPARE(doc->fixture(id)->stageLook(), Fixture::MovingRoundWashLook);
    doc->resetModified();
}

void CourseShow_Test::lessonHouseLights()
{
    // Lesson 3.7, in the classroom show: House Lights, Work Lights and
    // Stage Power, each a one-channel generic dimmer as Add fixture makes.
    QVERIFY(open(kClassroom));
    Doc *doc = m_app->doc();
    QMap<QString, quint32> ids;
    for (const QString &name : { QStringLiteral("House Lights"), QStringLiteral("Work Lights"),
                                 QStringLiteral("Stage Power") })
    {
        const quint32 at = AddFixture::findAddress(1, doc->fixtures(), doc->inputOutputMap()->universesCount());
        QVERIFY(at != QLCChannel::invalid());
        Fixture *f = new Fixture(doc);
        f->setName(name);
        f->setUniverse(at >> 9);
        f->setAddress(at & 0x01FF);
        f->setChannels(1);
        QVERIFY(doc->addFixture(f));
        ids[name] = f->id();
    }
    // Output Rules…: the boxes as the handout ticks them.
    auto rules = [doc](quint32 id, QList<Fixture::OutputRule> on) {
        OutputRulesDialog dlg(doc, { id });
        for (Fixture::OutputRule r : on)
            dlg.box(r)->setChecked(true);
        return dlg.apply();
    };
    QVERIFY(rules(ids["House Lights"], { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster }));
    QVERIFY(rules(ids["Work Lights"], { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster }));
    QVERIFY(rules(ids["Stage Power"], { Fixture::Switch, Fixture::ExemptBlackout, Fixture::ExemptGrandMaster,
                                        Fixture::OnAtOpen }));
    settle(100);
    const auto out = [doc](const QString &name) {
        for (Fixture *f : doc->fixtures())
            if (f->name() == name)
                return outputValue(doc, name, f->channel(0)->name());
        return -1;
    };
    // The relay waits for Operate (the default), then is on by itself.
    QTest::qWait(200);
    QCOMPARE(out("Stage Power"), 0);
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    QTRY_COMPARE_WITH_TIMEOUT(out("Stage Power"), 255, kRigWait);
    answerLeaveOperate();   // leaving Operate always asks (bench XT25)
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Design);
    QTRY_COMPARE_WITH_TIMEOUT(out("Stage Power"), 255, kRigWait);

    // The preshow list, typed.
    ShowTreeView *view = showTree();
    for (const QString &cmd : { QStringLiteral("production \"Spring Show\""), QStringLiteral("list \"00-Preshow\""),
                                QStringLiteral("cue + \"House up\""),
                                QStringLiteral("\"House Lights\" dimmer Full"),
                                QStringLiteral("TrussC-RGB colour Blue dimmer Full"),
                                QStringLiteral("cue + \"House to half\""),
                                QStringLiteral("\"House Lights\" dimmer Half"),
                                QStringLiteral("cue + \"House out\""),
                                QStringLiteral("\"House Lights\" dimmer Out") })
        QVERIFY2(view->runCommand(cmd), qPrintable(cmd + ": " + view->commandMessage()));
    qInfo().noquote() << "[3.7]" << describe(doc).join(" | ");
    QVERIFY(view->selectNode(cueNumbered(doc, "0.0.0")));
    settle(50);
    QTRY_COMPARE_WITH_TIMEOUT(out("House Lights"), 255, kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), kRigWait);

    // Blackout: the cyc goes dark, the house lights and the relay don't.
    // (The classroom show has no outputs, so read the frame Blackout sends.)
    const auto cycOut = [doc]() {
        for (Fixture *f : doc->fixtures())
            if (f->name() == QLatin1String("SR Truss Cyc 1"))
                return outputValue(doc, f->name(), f->channel(2)->name());
        return -1;
    };
    const auto blackoutOut = [doc](const QString &name, quint32 ch) {
        for (Fixture *f : doc->fixtures())
            if (f->name() == name)
            {
                QList<Universe *> us = doc->inputOutputMap()->claimUniverses();
                Universe *u = us.at(int(f->universe()));
                QByteArray live(512, char(0));   // the live values, each read under the frame lock
                for (int i = 0; i < live.size(); ++i)
                    live[i] = char(u->channelSnapshot(i).postGM);
                const QByteArray frame = u->blackoutFrame(live);
                doc->inputOutputMap()->releaseUniverses(false);
                return int(uchar(frame.at(int(f->address() + ch))));
            }
        return -1;
    };
    // The reads above are of the pre-GM values (sends); cycOut and out read
    // the post-GM ones, which the engine fills a frame later -- wait for
    // them before Blackout, or a loaded machine reads the cyc still at 0.
    QTRY_COMPARE_WITH_TIMEOUT(cycOut(), 255, kRigWait);
    m_app->m_controlBlackoutAction->trigger();
    QVERIFY(doc->inputOutputMap()->blackout());
    QCOMPARE(cycOut(), 255);
    QCOMPARE(blackoutOut("SR Truss Cyc 1", 2), 0);
    QCOMPARE(blackoutOut("House Lights", 0), 255);
    QCOMPARE(blackoutOut("Stage Power", 0), 255);
    m_app->m_controlBlackoutAction->trigger();
    QVERIFY(!doc->inputOutputMap()->blackout());

    // The Grand Master at 0: the same.
    doc->inputOutputMap()->setGrandMasterValue(0);
    QTRY_COMPARE_WITH_TIMEOUT(cycOut(), 0, kRigWait);
    QCOMPARE(out("House Lights"), 255);
    // The relay ("On when not in use", set by nothing) never drops: a Grand
    // Master move keeps it up straight away, with no frame in between.
    QCOMPARE(out("Stage Power"), 255);
    doc->inputOutputMap()->setGrandMasterValue(255);
    QTRY_COMPARE_WITH_TIMEOUT(cycOut(), 255, kRigWait);

    // House to half, then out: the cues still move them. The Show Tree
    // brought forward again first (the preview runs only while it is the
    // tab on show), and the value said if it doesn't come (CI Windows once
    // read another value here after the Blackout and Grand Master moves).
    view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "0.0.1")));
    QVERIFY2(waitUntil([&out]() { return qAbs(out("House Lights") - 127) <= 1; }, 2 * kRigWait),
             qPrintable(QStringLiteral("House Lights %1 in 0.0.1, GM %2, blackout %3")
                            .arg(out("House Lights")).arg(doc->inputOutputMap()->grandMasterValue())
                            .arg(doc->inputOutputMap()->blackout())));
    QVERIFY(view->selectNode(cueNumbered(doc, "0.0.2")));
    QVERIFY2(waitUntil([&out]() { return out("House Lights") == 0; }, 2 * kRigWait),
             qPrintable(QStringLiteral("House Lights %1 in 0.0.2").arg(out("House Lights"))));
    doc->resetModified();
}

void CourseShow_Test::lessonDmxAndPatching()
{
    // Lesson 3.1, on the classroom show: Universe 1's usage, one light's
    // address and DIP pattern, Add fixture's proposed address and the clash
    // message, the Patch dialog moving the Lanterns, the patch list and
    // its labels.
    QVERIFY(open(kClassroom));
    Doc *doc = m_app->doc();
    QCOMPARE(doc->inputOutputMap()->universesCount(), 13u);
    Fixture *spot1 = nullptr, *spot2 = nullptr;
    int used = 0;
    for (Fixture *f : doc->fixtures())
    {
        if (f->name() == QLatin1String("SR Truss Spot 1")) spot1 = f;
        if (f->name() == QLatin1String("SR Truss Spot 2")) spot2 = f;
        if (f->universe() == 0) used += int(f->channels());
    }
    QVERIFY(spot1 != nullptr && spot2 != nullptr);
    QCOMPARE(used, 357);
    QCOMPARE(int(spot1->address()) + 1, 214);
    QCOMPARE(int(spot1->channels()), 12);
    QCOMPARE(int(spot2->address()) + 1, 226);

    // The Fixtures tab: Universe 1's usage widget, and the fixture's info.
    {
        UniverseUsageWidget w(doc, 0);
        QStringList text;
        for (QLabel *l : w.findChildren<QLabel *>())
            text << l->text();
        qInfo().noquote() << "[3.1] usage:" << text.join(" | ").left(300);
        QVERIFY2(text.join("\n").contains("357 / 512 addresses used (69%)"), qPrintable(text.join("|")));
    }
    {
        FixtureManager *fm = FixtureManager::instance();
        QVERIFY(fm != nullptr);
        const QString info = fm->fixtureInfo(spot1);
        QVERIFY(info.contains("12 Channel"));
        QVERIFY(info.contains("Address Range"));
        QVERIFY(info.contains("214 - 225"));
        QVERIFY(info.contains("Binary Address (DIP)"));
        // The tree names a universe the way the handout says.
        QStringList universes;
        for (QTreeWidgetItemIterator it(fm->m_fixtures_tree); *it; ++it)
            if ((*it)->text(0).startsWith(QLatin1String("Universe")) || (*it)->text(0).contains(QLatin1String("Spots, washes")))
                universes << (*it)->text(0);
        qInfo().noquote() << "[3.1] tree universe rows:" << universes.join(" | ");
        { QStringList t; for (QTreeWidgetItemIterator it(fm->m_fixtures_tree); *it; ++it) { QStringList c; for (int k = 0; k < (*it)->columnCount(); ++k) c << (*it)->text(k); t << QString(qMin(4, int(0)), QChar(32)) + c.join("/"); if (t.size() > 140) break; } qInfo().noquote() << "[3.1] tree:" << t.join(" | "); }
        QVERIFY(!universes.isEmpty());
    }
    // Universe 2 is full of three boxes; a 165-channel box goes to Universe 4, address 331.
    {
        int u2 = 0;
        for (Fixture *f : doc->fixtures())
            if (f->universe() == 1)
                u2 += int(f->channels());
        QCOMPARE(u2, 495);
        const quint32 at = AddFixture::findAddress(165, doc->fixtures(), doc->inputOutputMap()->universesCount());
        QCOMPARE(int(at >> 9) + 1, 4);
        QCOMPARE(int(at & 0x1FF) + 1, 331);
    }

    // Add fixture: WLED > Lantern, Effect (15ch): Universe 1, address 358.
    {
        AddFixture dlg(nullptr, doc);
        QTreeWidgetItem *lantern = nullptr;
        for (int i = 0; i < dlg.m_tree->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *man = dlg.m_tree->topLevelItem(i);
            if (man->text(0) != QLatin1String("WLED"))
                continue;
            for (int j = 0; j < man->childCount(); ++j)
                if (man->child(j)->text(0) == QLatin1String("Lantern"))
                    lantern = man->child(j);
        }
        QVERIFY2(lantern != nullptr, "WLED > Lantern is in the Add fixture list");
        dlg.m_tree->setCurrentItem(lantern);
        const int mode = dlg.m_modeCombo->findText(QStringLiteral("Effect (15ch)"));
        QVERIFY(mode >= 0);
        dlg.m_modeCombo->setCurrentIndex(mode);
        dlg.slotModeActivated(mode);
        settle(50);
        qInfo().noquote() << "[3.1] Add fixture proposes: universe" << dlg.m_universeCombo->currentIndex() + 1
                          << "address" << dlg.m_addressSpin->value();
        QCOMPARE(dlg.m_universeCombo->currentIndex(), 0);
        QCOMPARE(dlg.m_addressSpin->value(), 358);
        QVERIFY(dlg.m_addrErrorLabel->isHidden());
        // Lantern 7 goes in (as OK does), then 365 clashes with it.
        Fixture *seven = new Fixture(doc);
        seven->setName(QStringLiteral("Lantern 7"));
        seven->setUniverse(0);
        seven->setAddress(357);
        seven->setChannels(15);
        QVERIFY(doc->addFixture(seven));
    }
    // A second dialog, with Lantern 7 in the show: the clash on 365.
    {
        AddFixture dlg(nullptr, doc);
        QTreeWidgetItem *lantern = nullptr;
        for (int i = 0; i < dlg.m_tree->topLevelItemCount(); ++i)
            if (dlg.m_tree->topLevelItem(i)->text(0) == QLatin1String("WLED"))
                for (int j = 0; j < dlg.m_tree->topLevelItem(i)->childCount(); ++j)
                    if (dlg.m_tree->topLevelItem(i)->child(j)->text(0) == QLatin1String("Lantern"))
                        lantern = dlg.m_tree->topLevelItem(i)->child(j);
        QVERIFY(lantern != nullptr);
        dlg.m_tree->setCurrentItem(lantern);
        const int mode = dlg.m_modeCombo->findText(QStringLiteral("Effect (15ch)"));
        dlg.m_modeCombo->setCurrentIndex(mode);
        dlg.slotModeActivated(mode);
        QCOMPARE(dlg.m_addressSpin->value(), 373);       // Lantern 7 now takes 358 to 372
        dlg.m_addressSpin->setValue(365);
        settle(50);
        QVERIFY(!dlg.m_addrErrorLabel->isHidden());
        QVERIFY(dlg.m_addrErrorLabel->text().contains("Address already used"));
    }
    // Lantern 7 was only for that; take it back out.
    for (Fixture *f : doc->fixtures())
        if (f->name() == QLatin1String("Lantern 7"))
        {
            doc->deleteFixture(f->id());
            break;
        }

    // The Patch dialog: Lanterns 1 to 6 to Universe 5 from 385.
    QList<quint32> lanterns;
    for (int n = 1; n <= 6; ++n)
        for (Fixture *f : doc->fixtures())
            if (f->name() == QStringLiteral("Lantern %1").arg(n))
                lanterns << f->id();
    QCOMPARE(lanterns.count(), 6);
    {
        PatchInventoryDialog dlg(doc, lanterns);
        QCOMPARE(dlg.windowTitle(), QStringLiteral("Patch / Re-address"));
        { QStringList names; for (int i = 0; i < dlg.m_placeUni->count(); ++i) names << dlg.m_placeUni->itemText(i); qInfo().noquote() << "[3.1] place combo:" << names.join(" | "); }
        dlg.m_placeUni->setUniverse(4);
        dlg.m_placeAddr->setValue(385);
        dlg.slotPlace();
        QStringList rows;
        for (int r = 0; r < dlg.m_table->rowCount(); ++r)
        {
            QStringList cells;
            for (int c = 0; c < dlg.m_table->columnCount(); ++c)
                cells << (dlg.m_table->item(r, c) != nullptr ? dlg.m_table->item(r, c)->text()
                          : dlg.m_table->cellWidget(r, c) != nullptr
                                && qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(r, c)) != nullptr
                              ? QString::number(qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(r, c))->value())
                              : QStringLiteral("?"));
            rows << cells.join(",");
        }
        qInfo().noquote() << "[3.1] patch table:" << rows.join(" | ");
        qInfo().noquote() << "[3.1] patch summary:" << dlg.m_summary->text();
        QVERIFY(dlg.m_summary->text().contains("0 conflict(s)"));
        QVERIFY(dlg.m_apply->isEnabled());
        dlg.accept();
    }
    settle(100);
    QStringList where;
    for (quint32 id : lanterns)
        where << QStringLiteral("%1.%2").arg(doc->fixture(id)->universe() + 1).arg(doc->fixture(id)->address() + 1);
    qInfo().noquote() << "[3.1] lanterns now:" << where.join(" ");
    QCOMPARE(where, QStringList({ "5.385", "5.400", "5.415", "5.430", "5.445", "5.460" }));
    // Undo, as ⌘Z on the Fixtures tab does.
    QVERIFY(Monitor::instance()->m_undoAction->isEnabled());
    Monitor::instance()->m_undoAction->trigger();
    settle(100);
    where.clear();
    for (quint32 id : lanterns)
        where << QStringLiteral("%1.%2").arg(doc->fixture(id)->universe() + 1).arg(doc->fixture(id)->address() + 1);
    QCOMPARE(where, QStringList({ "1.1", "1.16", "1.31", "1.46", "1.61", "1.76" }));

    // The patch list: three groupings, the XLSX, the labels.
    {
        PatchListDialog dlg(doc);
        QStringList heads;
        for (PatchList::GroupBy by : { PatchList::ByLocation, PatchList::ByUniverse, PatchList::ByType })
        {
            dlg.setGroupBy(by);
            QStringList top;
            for (int i = 0; i < dlg.tree()->topLevelItemCount(); ++i)
                top << dlg.tree()->topLevelItem(i)->text(0);
            heads << PatchList::groupByName(by) + ": " + top.mid(0, 4).join("; ");
            QVERIFY(!top.isEmpty());
        }
        qInfo().noquote() << "[3.1] patch list groups:" << heads.join(" || ");
        QTemporaryDir out;
        const QString path = out.filePath(QStringLiteral("patch.xlsx"));
        QString err;
        QVERIFY2(dlg.saveXlsx(path, &err), qPrintable(err));
        QVERIFY(QFileInfo(path).size() > 1000);
        const PatchList pl = PatchList::build(doc);
        QString label;
        for (const PatchList::Row &r : pl.rows())
            if (r.name == QLatin1String("SR Truss Spot 1"))
                label = PatchLabels::render(PatchLabels::defaultTemplate(), r, pl.multiUniverse());
        qInfo().noquote() << "[3.1] label:" << label;
        QCOMPARE(label, QStringLiteral("SR Truss Spot 1 U1.214"));
    }
    doc->resetModified();
}

void CourseShow_Test::lessonFixturesAndDefinitions()
{
    // Lesson 3.2, on the classroom show: a pixel box's definition, its three
    // modes, the heads the groups are made of, the definitions the show
    // carries, and where the Fixture Editor is opened from.
    QVERIFY(open(kClassroom));
    Doc *doc = m_app->doc();
    Fixture *cyc = nullptr, *spot = nullptr;
    for (Fixture *f : doc->fixtures())
    {
        if (f->name() == QLatin1String("SR Truss Cyc 1")) cyc = f;
        if (f->name() == QLatin1String("SR Truss Spot 1")) spot = f;
    }
    QVERIFY(cyc != nullptr && spot != nullptr);
    FixtureManager *fm = FixtureManager::instance();
    QVERIFY(fm != nullptr);
    const QString cycInfo = fm->fixtureInfo(cyc);
    qInfo().noquote() << "[3.2] cyc definition source:" << cyc->fixtureDef()->sourceDescription();
    for (const char *want : { "Warmdance", "XL-450", "165ch", "LED Bar (Pixels)", "Definition", "Red 1", "Green 1", "Blue 1" })
        QVERIFY2(cycInfo.contains(QLatin1String(want)), want);
    QCOMPARE(int(cyc->channels()), 165);
    const QString spotInfo = fm->fixtureInfo(spot);
    for (const char *want : { "LED Movinghead+Circle", "12 Channel", "Moving Head", ">Pan<", ">Tilt<", ">Dimmer<" })
        QVERIFY2(spotInfo.contains(QLatin1String(want)), want);

    // The modes: name, channels, heads (the Fixture Editor's Modes tab).
    QStringList modes;
    for (QLCFixtureMode *m : cyc->fixtureDef()->modes())
        modes << QStringLiteral("%1/%2/%3").arg(m->name()).arg(m->channels().size()).arg(m->heads().size());
    qInfo().noquote() << "[3.2] XL-450 modes:" << modes.join(" | ");
    QCOMPARE(modes, QStringList({ "165ch/165/75", "135ch RGB/135/45", "30ch White/30/30" }));

    // Definition & Mode…: the mode list and its channel count.
    {
        AddFixture dlg(nullptr, doc, cyc);
        QStringList shown;
        for (int i = 0; i < dlg.m_modeCombo->count(); ++i)
        {
            dlg.m_modeCombo->setCurrentIndex(i);
            dlg.slotModeActivated(i);
            shown << QStringLiteral("%1=%2").arg(dlg.m_modeCombo->itemText(i)).arg(dlg.m_channelsSpin->value());
        }
        qInfo().noquote() << "[3.2] Definition & Mode:" << shown.join(" | ");
        QCOMPARE(shown, QStringList({ "165ch=165", "135ch RGB=135", "30ch White=30" }));
    }

    // Edit Fixture Definition… is offered for a light whose definition has a file here.
    {
        int count = 0;
        const QString path = FixtureManager::sharedDefinitionSourceFile(doc, { cyc->id() }, &count);
        qInfo().noquote() << "[3.2] XL-450 definition file:" << path << count;
        QVERIFY2(!path.isEmpty(), "Edit Fixture Definition… is offered on the XL-450");
        QVERIFY(!FixtureManager::sharedDefinitionSourceFile(doc, { spot->id() }, &count).isEmpty());
    }

    // The groups are made of heads: the colour pixels and the white pixels.
    QMap<QString, QPair<int, int>> heads;
    for (const char *g : { "TrussC-RGB", "TrussC-W", "TrussW-RGB", "TrussW-W", "Truss-Spots" })
        if (FixtureGroup *grp = groupNamed(doc, QString::fromLatin1(g)))
            heads[QString::fromLatin1(g)] = qMakePair(grp->fixtureList().count(), grp->headList().count());
    qInfo().noquote() << "[3.2] group fixtures/heads:" << [&heads]() {
        QStringList l; for (auto it = heads.begin(); it != heads.end(); ++it) l << QStringLiteral("%1=%2/%3").arg(it.key()).arg(it.value().first).arg(it.value().second); return l.join(" "); }();
    QCOMPARE(heads["TrussC-RGB"], qMakePair(4, 180));
    QCOMPARE(heads["TrussC-W"], qMakePair(4, 120));
    QCOMPARE(heads["TrussW-RGB"], qMakePair(4, 180));
    QCOMPARE(heads["Truss-Spots"].first, 4);

    // The group's grid: a cell's tooltip names the box, head, address, universe and kind of head.
    {
        QStringList tips;
        for (const char *g : { "TrussC-RGB", "TrussC-W" })
        {
            QTreeWidgetItem *grp = nullptr;
            for (QTreeWidgetItemIterator it(fm->m_fixtures_tree); *it; ++it)
                if ((*it)->data(0, PROP_GROUP).isValid() && (*it)->text(0) == QLatin1String(g))
                    grp = *it;
            QVERIFY(grp != nullptr);
            for (QTreeWidgetItem *up = grp->parent(); up != nullptr; up = up->parent())
                up->setExpanded(true);
            fm->m_fixtures_tree->setCurrentItem(grp);
            fm->slotSelectionChanged();
            settle(100);
            FixtureGroupEditor *ed = fm->findChild<FixtureGroupEditor *>();
            QVERIFY(ed != nullptr);
            QString tip;
            for (int r = 0; r < ed->m_table->rowCount() && tip.isEmpty(); ++r)
                for (int c = 0; c < ed->m_table->columnCount() && tip.isEmpty(); ++c)
                    if (ed->m_table->item(r, c) != nullptr)
                        tip = ed->m_table->item(r, c)->toolTip();
            tips << tip.replace('\n', ' ');
        }
        qInfo().noquote() << "[3.2] cell tooltips:" << tips.join(" | ");
        QVERIFY(tips.at(0).contains("[RGB]") && tips.at(0).contains("H:1") && tips.at(0).contains("A:") && tips.at(0).contains("U:"));
        QVERIFY(tips.at(1).contains("[W]"));
    }

    // The show carries its own definitions: Fixtures ▸ Fixture Definitions….
    {
        QAction *showDefs = m_app->findChild<QAction *>(QStringLiteral("fileShowDefinitions"));
        QVERIFY(showDefs != nullptr);
        QCOMPARE(showDefs->text().remove('&'), QStringLiteral("Fixture Definitions…"));
        ShowDifferencesDialog dlg(doc, nullptr, true);
        QStringList rows;
        for (QTreeWidgetItemIterator it(dlg.m_tree); *it; ++it)
            rows << (*it)->text(0);
        qInfo().noquote() << "[3.2] Fixture Definitions:" << rows.join(" | ");
        QVERIFY(rows.count() >= 5);
        QCOMPARE(dlg.windowTitle(), QStringLiteral("Fixture Definitions"));
    }
    // Fixtures ▸ Fixture Editor…
    {
        QStringList items;
        for (QAction *a : m_app->menuBar()->actions())
            if (a->text().remove('&') == QLatin1String("Fixtures") && a->menu() != nullptr)
                for (QAction *m : a->menu()->actions())
                    items << m->text();
        qInfo().noquote() << "[3.2] Fixtures menu:" << items.join(" | ");
        QVERIFY(items.contains(QStringLiteral("Fixture Editor…")));
        QVERIFY(items.contains(QStringLiteral("Patch List…")));
    }
    doc->resetModified();
}

void CourseShow_Test::lessonBuildingTheRig()
{
    // Lesson 3.4, in the classroom show on the Lighting Studio: a boom, a
    // wall with a door, a par mounted on the boom and faced across the
    // stage, what the Plot layers list says hangs on what, a lock.
    QVERIFY(open(kClassroom));
    Doc *doc = m_app->doc();
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr && mon->m_props != nullptr && mon->m_graphicsView != nullptr);
    MonitorProperties *props = mon->m_props;
    MonitorGraphicsView *gv = mon->m_graphicsView;

    // The menus the handout names: the toolbar's Add and Plot Layers, the right-click Add Here.
    QStringList toolbar;
    for (QToolButton *b : mon->findChildren<QToolButton *>())
        toolbar << b->text();
    qInfo().noquote() << "[3.4] toolbar buttons:" << toolbar.join(" | ");
    QVERIFY(toolbar.contains(QStringLiteral("Add")));
    QVERIFY(mon->m_layersAction != nullptr);
    QCOMPARE(mon->m_layersAction->text(), QStringLiteral("Plot Layers"));
    QCOMPARE(mon->m_lockAction->text(), QStringLiteral("Edit Plot"));
    QStringList sceneryKinds;
    for (int kind : Scenery::kinds())
        sceneryKinds << Scenery::kindName(kind);
    QVERIFY(sceneryKinds.contains(QStringLiteral("Wall")));

    // A boom, stage right (+X is stage left).
    const int pipesBefore = props->pipes().count();
    Pipe *boom = props->addPipe();
    boom->setName(QStringLiteral("SR Boom"));
    boom->setOriginX(-1.0f);
    boom->setOriginY(2.0f);
    {
        QStringList state;
        for (const MonitorProperties::MonitorLayer &l : props->layers())
            state << QStringLiteral("%1%2%3").arg(l.name, l.locked ? " (locked)" : "", l.id == props->activeLayerId() ? " (active)" : "");
        qInfo().noquote() << "[3.4] layers at the start:" << state.join(" | ") << "plot locked:" << props->layoutLocked();
        QVERIFY(props->layer(props->activeLayerId()).locked);       // so a new object asks where it goes
        quint32 towers = props->activeLayerId();
        for (const MonitorProperties::MonitorLayer &l : props->layers())
            if (l.name == QLatin1String("Towers"))
                towers = l.id;
        QVERIFY(!props->layer(towers).locked);
        boom->setLayerId(towers);
    }
    gv->updatePlatforms();
    QCOMPARE(props->pipes().count(), pipesBefore + 1);

    // A wall with a door: 3' wide, 7' high (1 ft = 0.3048 m).
    Scenery *wall = props->addScenery();
    wall->setKind(Scenery::Wall);
    wall->setName(QStringLiteral("Door Wall"));
    wall->setDoorWidth(0.9144f);
    wall->setDoorHeight(2.1336f);
    QVERIFY(wall->doorWidth() > 0.0f);

    // A par on the boom.
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef(QStringLiteral("Chauvet"), QStringLiteral("COREpar 40 USB"));
    QVERIFY2(def != nullptr, "the COREpar 40 USB is in the app's definitions");
    QStringList modeNames;
    for (QLCFixtureMode *m : def->modes())
        modeNames << QStringLiteral("%1 (%2 ch)").arg(m->name()).arg(m->channels().size());
    qInfo().noquote() << "[3.4] COREpar modes:" << modeNames.join(" | ");
    QLCFixtureMode *mode = def->modes().first();
    const quint32 at = AddFixture::findAddress(mode->channels().size(), doc->fixtures(), doc->inputOutputMap()->universesCount());
    Fixture *par = new Fixture(doc);
    par->setName(QStringLiteral("SR Boom Par"));
    par->setUniverse(at >> 9);
    par->setAddress(at & 0x01FF);
    par->setFixtureDefinition(def, mode);
    QVERIFY(doc->addFixture(par));
    const quint32 fid = par->id();
    QVERIFY(RigHeads::isFixedUnit(par));
    props->setFixturePosition(fid, 0, 0, QVector3D(-1.0f, 2.0f, 0.0f));
    gv->addFixture(fid, QPointF(0, 0));
    gv->attachFixtureToPipe(fid, boom->id());
    FixtureRigProps rp = props->fixtureRigProps(fid);
    QCOMPARE(rp.pipeId, boom->id());

    // Face: Stage left, as the Face row does; Points and Tilt in yoke follow.
    props->setFixtureFace(rp, FixtureRigProps::FaceStageLeft);
    props->setFixtureRigProps(fid, rp);
    rp = props->fixtureRigProps(fid);
    RigHeads::aimAtFace(rp);
    qInfo().noquote() << "[3.4] after Face Stage left: Points" << rp.panZeroDir << "Tilt in yoke (down)" << rp.aimDown;
    QVERIFY(qAbs(rp.panZeroDir - 270.0f) < 1.0f || qAbs(rp.panZeroDir - 90.0f) < 1.0f);
    rp.aimDown = 20.0f;
    props->setFixtureRigProps(fid, rp);
    QCOMPARE(props->fixtureRigProps(fid).aimDown, 20.0f);

    // Plot layers: the par hangs under the boom.
    mon->m_layersPanel->reload();
    QStringList rows;
    QString parentOfPar;
    for (QTreeWidgetItemIterator it(mon->m_layersPanel->findChild<QTreeWidget *>()); *it; ++it)
    {
        rows << (*it)->text(0);
        if ((*it)->text(0).startsWith(QLatin1String("SR Boom Par")) && (*it)->parent() != nullptr)
            parentOfPar = (*it)->parent()->text(0);
    }
    qInfo().noquote() << "[3.4] layers tree (first rows):" << rows.mid(0, 24).join(" | ");
    qInfo().noquote() << "[3.4] SR Boom Par hangs under:" << parentOfPar;
    QVERIFY2(parentOfPar.startsWith(QLatin1String("SR Boom")), qPrintable(parentOfPar));
    QStringList layerNames;
    for (const MonitorProperties::MonitorLayer &l : props->layers())
        layerNames << l.name;
    qInfo().noquote() << "[3.4] layers:" << layerNames.join(" | ");

    // A layer's lock holds what is on it.
    const quint32 layer = boom->layerId();
    props->setLayerLocked(layer, true);
    QVERIFY(props->layer(layer).locked);
    props->setLayerLocked(layer, false);
    QVERIFY(!props->layer(layer).locked);

    doc->resetModified();
}

void CourseShow_Test::lessonFromEos()
{
    // Lesson 3.10: File ▸ New, then File ▸ Import ▸ ETC Eos Show with the
    // course's sample; the wizard's guesses, one fixed; then what lands.
    const QString asc = kShows + QStringLiteral("/classroom-eos.asc");
    QVERIFY(QFileInfo::exists(asc));
    m_app->doc()->resetModified();
    m_app->clearDocument();
    settle(50);
    Doc *doc = m_app->doc();

    EosImportWizard w(nullptr, doc, asc);
    w.setRemember(false);
    QVERIFY(w.readAscii());
    QStringList roles;
    for (int ch : w.circuitChannels())
        roles << QStringLiteral("%1=%2").arg(ch).arg(EosCircuit::roleName(EosCircuit::Role(w.circuitRole(ch))));
    qInfo().noquote() << "[3.10] circuits:" << roles.join(" ");
    QCOMPARE(w.circuitRole(11), int(EosCircuit::House));
    QCOMPARE(w.circuitRole(12), int(EosCircuit::Work));
    QCOMPARE(w.circuitRole(13), int(EosCircuit::Relay));
    QCOMPARE(w.circuitRole(14), int(EosCircuit::Backstage));
    // The cyc's blue is a stage light, not a backstage blue: set it back.
    QCOMPARE(w.circuitRole(5), int(EosCircuit::Backstage));
    w.setCircuitRoles({ 5 }, EosCircuit::Normal);
    QVERIFY(w.toShowTree());

    EosImportResult eos;
    Doc *scratch = new Doc(this);
    scratch->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures"));
    QCOMPARE(EosImporter::load(w.bundle(), eos, w.mapper(), scratch), scratch);
    QList<quint32> fixtures, groups, functions, palettes;
    for (Fixture *f : scratch->fixtures())
        fixtures << f->id();
    for (FixtureGroup *g : scratch->fixtureGroups())
        groups << g->id();
    for (Function *f : scratch->functions())
        functions << f->id();
    for (QLCPalette *pl : scratch->palettes())
        palettes << pl->id();
    const QxwImportResult m = QxwImporter::import(scratch, doc, fixtures, groups, functions, palettes);
    delete scratch;
    QList<quint32> chasers;
    for (quint32 id : eos.chasers)
        if (m.functionMap.contains(id))
            chasers << m.functionMap.value(id);
    QStringList lines;
    EosImporter::toShowTree(doc, chasers, &lines);
    QList<EosImportedSub> subs;
    for (EosImportedSub s : eos.subs)
        if (m.functionMap.contains(s.function))
        {
            s.function = m.functionMap.value(s.function);
            subs << s;
        }
    VCFrame *frame = EosImportWizard::addSubFaders(doc, subs, &lines);
    settle(100);
    qInfo().noquote() << "[3.10] report:" << eos.warnings.join(" | ") << "||" << lines.join(" | ");

    QCOMPARE(doc->fixtures().count(), 10);
    QStringList groupNames;
    for (FixtureGroup *g : doc->fixtureGroups())
        groupNames << QStringLiteral("%1/%2 (%3)").arg(g->path(), g->name()).arg(g->fixtureList().count());
    groupNames.sort();
    qInfo().noquote() << "[3.10] groups:" << groupNames.join(", ");
    QMap<QString, Fixture::OutputRules> rulesByName;
    for (Fixture *f : doc->fixtures())
        rulesByName[f->name()] = f->outputRules();
    QStringList names = rulesByName.keys();
    qInfo().noquote() << "[3.10] fixtures:" << names.join(", ");
    for (Fixture *f : doc->fixtures())
    {
        const Fixture::OutputRules r = f->outputRules();
        if (f->name().contains("House") || f->name().contains("Work") || f->name().contains("Backstage"))
            QCOMPARE(r, Fixture::OutputRules(Fixture::ExemptBlackout | Fixture::ExemptGrandMaster));
        else if (f->name().contains("Relay"))
            QCOMPARE(r, Fixture::OutputRules(Fixture::Switch | Fixture::ExemptBlackout
                                             | Fixture::ExemptGrandMaster | Fixture::OnAtOpen));
        else
            QCOMPARE(int(r), 0);
    }
    QVERIFY(frame != nullptr);
    QCOMPARE(frame->caption(), QStringLiteral("Eos subs"));
    const QList<VCSlider *> sliders = frame->findChildren<VCSlider *>(QString(), Qt::FindDirectChildrenOnly);
    QCOMPARE(sliders.count(), 1);
    qInfo().noquote() << "[3.10] sub fader:" << sliders.first()->caption();
    QStringList tree;
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
        {
            QStringList cues;
            for (const Cue &c : l.cues)
                cues << c.number + " " + c.name;
            tree << p.name + " / " + l.name + ": " + cues.join(", ");
        }
    qInfo().noquote() << "[3.10] Show Tree:" << tree.join(" | ");
    QCOMPARE(tree.count(), 1);
    QVERIFY2(tree.first().contains("Preshow") && tree.first().contains("Opening"), qPrintable(tree.first()));
    doc->resetModified();
}

/* Answers the next modal box by the button named @a button (a box with its
   own buttons, not standard ones), and keeps its text. A missing button
   fails the check that follows rather than crashing. */
static void answerNextBox(const QString &button, QString *text)
{
    QTimer::singleShot(0, [button, text]() {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 5000)
        {
            if (QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor()))
            {
                if (text != nullptr)
                    *text = box->text();
                if (QAbstractButton *b = box->findChild<QAbstractButton *>(button))
                    b->click();
                else
                    box->reject();
                return;
            }
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
    });
}

void CourseShow_Test::lessonFiveDesignWhileRunningAsksFirst()
{
    QVERIFY(open(kL5Start));
    Doc *doc = m_app->doc();
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.0"), kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3), kRigWait);
    QVERIFY(doc->masterTimer()->runningFunctions() > 0);

    // Keep Running: still LIVE, the cue still on stage.
    QString asked;
    answerNextBox(QStringLiteral("keepRunning"), &asked);
    m_app->m_modeToggleAction->trigger();
    settle(200);
    QVERIFY2(asked.contains(QStringLiteral("stage goes dark")), qPrintable(asked));
    QCOMPARE(doc->mode(), Doc::Operate);
    QCOMPARE(run->modeText(), QStringLiteral("LIVE"));
    QCOMPARE(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\xff", 3));

    // Stop the Show and Edit: everything stops, Design, a dark stage.
    asked.clear();
    answerNextBox(QStringLiteral("stopTheShowAndEdit"), &asked);
    m_app->m_modeToggleAction->trigger();
    settle(200);
    QVERIFY2(asked.contains(QStringLiteral("stage goes dark")), qPrintable(asked));
    QCOMPARE(doc->mode(), Doc::Design);
    QTRY_COMPARE_WITH_TIMEOUT(run->modeText(), QStringLiteral("DESIGN"), kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(doc->masterTimer()->runningFunctions(), 0, kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\x00", 3), kRigWait);
    doc->resetModified();
}

namespace
{
HelpShots::Callout mark(QWidget *w, int n, HelpShots::Place place = HelpShots::Auto)
{
    HelpShots::Callout c;
    c.widget = w;
    c.number = n;
    c.place = place;
    return c;
}

/* A row of a tree (or list) as a callout in @a grab's coordinates. */
HelpShots::Callout markRect(QWidget *viewport, QRect r, QWidget *grab, int n,
                            HelpShots::Place place = HelpShots::Auto)
{
    HelpShots::Callout c;
    c.number = n;
    c.place = place;
    r.setLeft(0);
    r.setRight(viewport->width() - 1);
    // Only what is on show of the row: a half-scrolled one isn't boxed past its list.
    r = r.intersected(viewport->rect());
    c.rect = QRect(viewport->mapTo(grab, r.topLeft()), r.size());
    return c;
}

/* A label's words only (from its left, as wide as they are laid out), for
   a callout beside another on the same row: lesson 1.2's Make reusable link
   to the right of the Dimmer value, under the Colour value. */
HelpShots::Callout markWords(QLabel *l, QWidget *grab, int n,
                             HelpShots::Place place = HelpShots::Auto)
{
    HelpShots::Callout c;
    c.number = n;
    c.place = place;
    if (l == nullptr || grab == nullptr)
        return c;
    QTextDocument doc;
    doc.setDefaultFont(l->font());
    doc.setDocumentMargin(0);
    if (l->textFormat() == Qt::RichText || (l->textFormat() == Qt::AutoText && Qt::mightBeRichText(l->text())))
        doc.setHtml(l->text());
    else
        doc.setPlainText(l->text());
    const QRect in = l->contentsRect();
    const QRect r(in.topLeft(), QSize(qMin(in.width(), qCeil(doc.idealWidth()) + 6), in.height()));
    c.rect = QRect(l->mapTo(grab, r.topLeft()), r.size());
    return c;
}

/* Shows the Library row @a text (opening its folders) and selects it. */
QTreeWidgetItem *showLibraryRow(QTreeWidget *lib, const QString &text)
{
    QTreeWidgetItem *it = libraryRow(lib, text);
    if (it == nullptr)
        return nullptr;
    for (QTreeWidgetItem *p = it->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    lib->clearSelection();
    lib->scrollToItem(it, QAbstractItemView::PositionAtCenter);
    it->setSelected(true);
    settle();
    return it;
}

bool save(const QImage &img, const QString &dir, const QString &name)
{
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + name + QStringLiteral(".png");
    const bool ok = img.save(path);
    qInfo().noquote() << "[COURSESHOT]" << path << (ok ? "" : "CAN'T WRITE");
    return ok;
}

/* What keeps callout @a c off the picture of @a grab, in words (the widget,
   by class and objectName, and why); empty: it's on show. A field of the cue
   page on a tab that isn't the current one says which tab to click. */
QString calloutTrouble(const HelpShots::Callout &c, QWidget *grab)
{
    if (c.widget.isNull())
        return c.rect.isEmpty() ? QStringLiteral("has no widget (not found?) and an empty rect (a row not found?)")
                                : QString();
    QWidget *w = c.widget.data();
    const QString who = QStringLiteral("(%1 \"%2\")").arg(QString::fromLatin1(w->metaObject()->className()),
                                                           w->objectName());
    if (!grab->isAncestorOf(w))
        return who + QStringLiteral(" is outside the grab");
    if (!w->isVisible())
    {
        if (ShowTreeView *v = ShowTreeView::instance())
        {
            const int tab = v->cueTabOf(w);
            if (tab >= 0 && v->cueTabsShown() && tab != int(v->cueTab()))
                return who + QStringLiteral(" is on the cue page's %1 tab, and %2 is on show: clickCueTabOf() first")
                                 .arg(ShowTreeView::cueTabName(ShowTreeView::CueTab(tab)),
                                      ShowTreeView::cueTabName(v->cueTab()));
        }
        for (QWidget *p = w; p != nullptr && p != grab; p = p->parentWidget())
            if (p->isHidden())
                return who + (p == w ? QStringLiteral(" is hidden")
                                     : QStringLiteral(" is inside a hidden %1 \"%2\"")
                                           .arg(QString::fromLatin1(p->metaObject()->className()), p->objectName()));
        return who + QStringLiteral(" is not visible");
    }
    if (w->width() <= 0 || w->height() <= 0)
        return who + QStringLiteral(" has no size");
    return QString();
}

/* Room for the cue names in the tree, as a student would drag it: the name,
   then room for where a grey row comes from (1.0.0) beside the S T R M F
   columns. */
void layOutColumns(ShowTreeView *v)
{
    if (QSplitter *split = stFind<QSplitter>(v, "stSplitter"))
        split->setSizes(QList<int>() << 260 << 520 << split->width() - 780);
    v->tree()->setColumnWidth(0, 260);
    v->tree()->setColumnWidth(ShowTreeView::InfoCol, 90);
}

bool shoot(const HelpShots::Frame &f, const QString &dir, const QString &name)
{
    if (ShowTreeView *v = ShowTreeView::instance())
        layOutColumns(v);
    settle();
    // A widget outside the grab would be left out without a word: the
    // Show Tree's header, say, which the top bar holds while it's on show.
    // Each callout with nothing on show is named, with why.
    s_shotWhy.clear();
    if (f.grab.isNull())
    {
        s_shotWhy = "shoot(" + name + "): nothing to grab";
        qWarning().noquote() << s_shotWhy;
        return false;
    }
    QStringList missing;
    for (const HelpShots::Callout &c : f.callouts)
    {
        const QString why = calloutTrouble(c, f.grab);
        if (!why.isEmpty())
            missing << QStringLiteral("callout %1 %2").arg(c.number).arg(why);
    }
    if (!missing.isEmpty())
    {
        s_shotWhy = "shoot(" + name + "): " + missing.join(QStringLiteral("; "));
        qWarning().noquote() << s_shotWhy;
        return false;
    }
    // A callout's number never hides words on show (lesson 1.4's badge 3
    // sat on "Next cue plays on").
    QStringList covers;
    if (!save(HelpShots::annotate(f.grab->grab().toImage(), f, &covers), dir, name))
    {
        s_shotWhy = "shoot(" + name + "): can't write it in " + dir;
        return false;
    }
    if (!covers.isEmpty())
    {
        s_shotWhy = "shoot(" + name + "): " + covers.join(QStringLiteral("; "));
        qWarning().noquote() << s_shotWhy;
        return false;
    }
    return true;
}
/* A picture of the Show Tree as a student sees it: the tab and, above it,
   the window's top bar, which holds the tab's header (+ Production, + Cue,
   Undo, the hint) while the Show Tree is the tab on show. The grab is the
   whole window, cropped to those two. */
/* The page has the editor column's whole height, as a student's window
   gives it when the notes pane is shut: a saved splitter state of this
   machine's (notes pane open) must not decide what a picture shows. The
   Look Editor under the page, when it's open, keeps its share (2 of 5, the
   splitter's stretch; the notes pane stays shut): squeezed to nothing it
   was on show with no size, and the 2.2 pictures that point at it showed
   the layer page alone. */
void fullPage(ShowTreeView *v)
{
    if (QSplitter *vs = v->findChild<QSplitter *>(QStringLiteral("stVSplitter")))
    {
        auto lookEditor = [vs](int i) {
            return vs->widget(i)->objectName() == QLatin1String("stLookEditor") && !vs->widget(i)->isHidden();
        };
        bool open = false;
        for (int i = 1; i < vs->count(); ++i)
            open = open || lookEditor(i);
        const int h = vs->height();
        QList<int> sizes;
        for (int i = 0; i < vs->count(); ++i)
            sizes << (i == 0 ? (open ? h * 3 / 5 : h) : (lookEditor(i) ? h * 2 / 5 : 0));
        vs->setSizes(sizes);
        settle(50);
    }
}
HelpShots::Frame showTreeFrame(App *app, ShowTreeView *v)
{
    HelpShots::Frame f;
    /* The widths first: a row of the page wraps by them, and shoot() laying
       the columns out after the callouts were placed left them round the row
       above (2.1's box took in the Steps row). */
    layOutColumns(v);
    settle(50);
    fullPage(v);
    /* A tab title that changed while the bar was off screen keeps its old
       width (1.1 read "racking"); a title set again lays the bar out. */
    if (v->m_cueTabBar != nullptr)
        v->m_cueTabBar->setTabText(0, v->m_cueTabBar->tabText(0));
    settle(50);
    f.grab = app;
    QRect r(v->mapTo(app, QPoint(0, 0)), v->size());
    if (app->m_toolbar != nullptr && app->m_toolbar->isVisible())
        r |= QRect(app->m_toolbar->mapTo(app, QPoint(0, 0)), app->m_toolbar->size());
    f.crop = r;
    /* A cue's page is taller than the window: scroll it so its Layers (the
       list, or the line that says there are none) are on show,
       as a student scrolls to them. The callouts are placed after this. */
    if (QScrollArea *page = qobject_cast<QScrollArea *>(v->m_cuePage))
        if (page->isVisible())
        {
            if (v->m_cueLayers != nullptr && v->m_cueLayers->isVisible())
                page->ensureWidgetVisible(v->m_cueLayers, 0, 8);
            if (QWidget *none = v->findChild<QWidget *>(QStringLiteral("stCueNoLayers")))
                if (none->isVisible())
                    page->ensureWidgetVisible(none, 0, 8);
            // Never scrolled sideways: the label column stays on show.
            page->horizontalScrollBar()->setValue(0);
        }
    return f;
}
}

void CourseShow_Test::lessonFocusAndCalibration()
{
    // Get ready: the classroom show, saved as the student's own (a venue
    // lives in a file beside the show, never beside the course's).
    QTemporaryDir home;
    QVERIFY(home.isValid());
    const QString mine = home.filePath(QStringLiteral("Lesson3-6-Sam.qlcc"));
    QVERIFY(open(kClassroom));
    QCOMPARE(m_app->saveXML(mine), QFile::NoError);
    Doc *doc = m_app->doc();
    MonitorProperties *props = doc->monitorProperties();
    VenueCorrections *venues = doc->programmer()->venueCorrections();
    QCOMPARE(QFileInfo(venues->filePath()).absolutePath(), QFileInfo(mine).absolutePath());
    const QString shots = qEnvironmentVariable("COURSE_SHOTS");
    const QString dir = shots.isEmpty() ? QString() : shots + QStringLiteral("/lesson-3-6");
    if (!dir.isEmpty())
    {
        m_app->setTheme(App::ThemeBlue);
        m_app->resize(1280, 800);
    }

    /* Part A: the stage marks, by the names the handout uses -- ticks in
       Show ▸ Stage Lines -- and Show ▸ Target positions, on already. */
    Monitor *studio = Monitor::instance();
    QVERIFY(studio != nullptr);
    QVERIFY(studio->m_layersPanel != nullptr);
    studio->m_layersPanel->setVisible(true);
    studio->m_layersPanel->reload();
    QAction *positions = studio->findChild<QAction *>(QStringLiteral("showTargetPositions"));
    QVERIFY(positions != nullptr);
    QCOMPARE(positions->text(), QStringLiteral("Target Positions"));
    QVERIFY(positions->isChecked());       // on already
    QCOMPARE(MonitorProperties::stagePieceName(MonitorProperties::CentrePiece), QStringLiteral("Centre line / DSC mark"));
    QCOMPARE(MonitorProperties::stagePieceName(MonitorProperties::CurtainPiece), QStringLiteral("Curtain line"));
    QCOMPARE(MonitorProperties::stagePieceName(MonitorProperties::NumberPiece), QStringLiteral("Number line"));
    QMenu *lines = studio->findChild<QMenu *>(QStringLiteral("stageLinesMenu"));
    QVERIFY(lines != nullptr);
    emit lines->aboutToShow();
    for (const char *name : { "Centre Line / DSC Mark", "Curtain Line", "Number Line" })
    {
        QAction *line = nullptr;
        for (QAction *a : lines->actions())
            if (a->text() == QLatin1String(name))
                line = a;
        QVERIFY2(line != nullptr, name);
        if (!line->isChecked())
            line->trigger();
        settle(50);
    }
    settle(50);
    QVERIFY(props->stageMarkVisible(MonitorProperties::CurtainLineFlag));
    QVERIFY(props->stageMarkVisible(MonitorProperties::NumberLineFlag));
    QMap<QString, quint32> target;
    for (const StageTarget *t : props->stageTargets())
    {
        target[t->name()] = t->id();
        qInfo().noquote() << "[3.6]" << t->name() << "reads" << props->stagePositionText(t->position())
                          << "/ said" << props->stagePositionText(t->position(), MonitorProperties::SpokenOffset);
    }
    QVERIFY(target.contains("Center") && target.contains("Soloist DS"));
    // As the handout reads them off the plot, and as a call says them.
    QCOMPARE(props->stagePositionText(props->stageTarget(target["Soloist DS"])->position()),
             QString::fromUtf8("SL 1' \302\267 US 3' 3\""));
    QCOMPARE(props->stagePositionText(props->stageTarget(target["Center"])->position()),
             QString::fromUtf8("SL 1' \302\267 US 10' 4\" \302\267 \342\206\221 1' 4\""));
    QCOMPARE(props->stagePositionText(props->stageTarget(target["Soloist DS"])->position(),
                                      MonitorProperties::SpokenOffset), QStringLiteral("SL 1, US 3"));
    qInfo().noquote() << "[3.6] apron" << props->apronDepth() << "m";
    if (!dir.isEmpty())
    {
        // The plot as the student sees it, with the marks and the readouts.
        QWidget *w = studio;
        while (w != nullptr && m_app->m_tab->indexOf(w) < 0)
            w = w->parentWidget();
        if (w != nullptr)
            m_app->m_tab->setCurrentWidget(w);
        settle(400);
        studio->updateView();
        settle(400);
        QVERIFY(save(studio->m_graphicsView->grab().toImage(), dir, "stage-marks"));
    }

    // Part B: three focus calls and a venue, in the Focus calls dialog.
    QMap<QString, quint32> group;
    for (const FixtureGroup *g : doc->fixtureGroups())
        group[g->name()] = g->id();
    {
        FocusCallsDialog d(doc, m_app);
        QPushButton *add = d.findChild<QPushButton *>("fcAdd");
        QListWidget *groups = d.findChild<QListWidget *>("fcGroups");
        QComboBox *to = d.findChild<QComboBox *>("fcTarget");
        QLineEdit *note = d.findChild<QLineEdit *>("fcNote");
        QVERIFY(add != nullptr && groups != nullptr && to != nullptr);
        const struct { const char *group; const char *target; const char *note; } calls[] = {
            { "Truss-Spots", "Center", "" },
            { "AT-Spots", "Soloist DS", "Off the proscenium" },
            { "AT-W-ALL", "Center", "" },
        };
        int row = 0;
        for (const auto &c : calls)
        {
            add->click();
            for (int i = 0; i < groups->count(); ++i)
                groups->item(i)->setCheckState(groups->item(i)->text() == QLatin1String(c.group)
                                               ? Qt::Checked : Qt::Unchecked);
            QVERIFY2(to->findText(c.target) >= 0, c.target);
            to->setCurrentIndex(to->findText(c.target));
            if (note != nullptr && *c.note)
            {
                note->clear();
                QTest::keyClicks(note, QString::fromUtf8(c.note));
            }
            QCOMPARE(d.callList()->item(row)->text(),
                     QString::fromUtf8("%1. %2 \342\206\222 %3").arg(row + 1).arg(c.group, c.target));
            ++row;
        }
        d.setVenueChoice(QStringLiteral("Classroom"));
        QLineEdit *by = d.findChild<QLineEdit *>("fcCheckedBy");
        QVERIFY(by != nullptr);
        by->clear();
        QTest::keyClicks(by, "Sam");
        if (!dir.isEmpty())
        {
            d.resize(980, 560);
            d.show();
            settle(100);
            HelpShots::Frame f;
            f.grab = &d;
            f.callouts << mark(d.findChild<QWidget *>("fcCalls"), 1) << mark(groups, 2)
                       << mark(to, 3, HelpShots::Above)
                       << mark(d.findChild<QWidget *>("fcVenue"), 4, HelpShots::Above)
                       << mark(by, 5, HelpShots::Above)
                       << mark(d.findChild<QWidget *>("fcStart"), 6);
            QVERIFY(save(HelpShots::annotate(d.grab().toImage(), f), dir, "focus-calls"));
        }
        QVERIFY(d.apply());
        QCOMPARE(doc->programmer()->focusCalls()->count(), 3);
        QCOMPARE(venues->activeVenue(), QStringLiteral("Classroom"));
        QVERIFY(QFile::exists(home.filePath(QStringLiteral("Lesson3-6-Sam.venues.xml"))));
    }

    // Part C: run them on the keys.
    FocusSession *fs = doc->programmer()->focusSession();
    fs->setFlashEnabled(false);
    {
        FocusSession::Options o;
        o.calls = doc->programmer()->focusCalls()->sessionCalls();
        o.others = FocusSession::OthersDim;
        QString why;
        FocusModePanel *panel = FocusModePanel::startWith(doc, m_app, o, &why, int(FocusSession::KeyboardInput));
        QVERIFY2(panel != nullptr, qPrintable(why));
        QCOMPARE(fs->count(), 4);                               // the four truss spots
        const quint32 first = fs->currentFixture();
        QTest::keyClick(panel, Qt::Key_BracketRight);           // the next spot
        QVERIFY(fs->currentFixture() != first);
        const quint32 spot = fs->currentFixture();
        QTest::keyClick(panel, Qt::Key_Right, Qt::ShiftModifier);   // 1° of pan
        QTest::keyClick(panel, Qt::Key_Return);                 // kept for Classroom
        QVERIFY(venues->hasCorrection(spot));
        QVERIFY(qAbs(venues->correction(spot).panOffsetDeg - 1.0f) < 0.01f);
        QTest::keyClick(panel, Qt::Key_G);                      // the whole call
        QCOMPARE(fs->scope(), FocusSession::GroupScope);
        QTest::keyClick(panel, Qt::Key_PageDown);               // call 2: the AT spots
        QCOMPARE(fs->count(), 2);
        QTest::keyClick(panel, Qt::Key_Comma);                  // spot down
        QTest::keyClick(panel, Qt::Key_Apostrophe);             // sharper
        fs->stop();
        settle(50);
        if (FocusModePanel *p = FocusModePanel::instance())
            delete p;
    }

    // Part D: the scramble, easy, focused back, scored, and the report.
    {
        FocusCallsDialog d(doc, m_app);
        QString why;
        doc->teachingSettings()->setEnabled(true);
        QVERIFY2(d.startPractice(1.0f, 3.0f, 36, &why), qPrintable(why));
        QVERIFY(venues->isPracticeActive());
        const VenueCorrections::Venue pv = venues->venue(venues->activeVenue());
        QCOMPARE(pv.practice.truth.size(), 10);                 // 4 truss spots, 2 AT spots, 4 AT washes
        FocusSession::Options o;
        o.calls = doc->programmer()->focusCalls()->sessionCalls();
        FocusModePanel *panel = FocusModePanel::startWith(doc, m_app, o, &why, int(FocusSession::KeyboardInput));
        QVERIFY2(panel != nullptr, qPrintable(why));
        // Each light back on its mark (but the last, a little off), call by call.
        for (int call = 0; call < 3; ++call)
        {
            for (int i = 0; i < fs->count(); ++i)
            {
                const quint32 fid = fs->currentFixture();
                const RigCalibration truth = pv.practice.truth.value(fid);
                const FixtureRigProps rp = props->fixtureRigProps(fid);
                const float miss = (call == 2 && i == fs->count() - 1) ? 1.8f : 0.2f;
                fs->nudge(truth.panOffsetDeg - rp.panOffsetDeg + miss, truth.tiltOffsetDeg - rp.tiltOffsetDeg);
                QTest::keyClick(panel, Qt::Key_Return);
                QTest::keyClick(panel, Qt::Key_BracketRight);
            }
            QTest::keyClick(panel, Qt::Key_PageDown);
        }
        fs->stop();
        settle(50);
        if (FocusModePanel *p = FocusModePanel::instance())
            delete p;
        const QString practice = venues->activeVenue();
        const VenueCorrections::Score sc = venues->practiceScore(practice);
        qInfo().noquote() << "[3.6] practice:" << sc.withinOne << "of" << sc.lights << "within 1°, mean"
                          << sc.meanError << "worst" << sc.worstError << "saves" << sc.saves;
        QCOMPARE(sc.lights, 10);
        QCOMPARE(sc.withinOne, 9);
        QCOMPARE(sc.checked, 10);
        const QString pdf = home.filePath(QStringLiteral("Classroom practice focus report.pdf"));
        QVERIFY2(FocusCallsDialog::writeReport(doc, practice, pdf, &why), qPrintable(why));
        QVERIFY(QFileInfo(pdf).size() > 1000);
        QDialog *result = FocusCallsDialog::showPracticeResult(doc, m_app);
        QVERIFY(result != nullptr);
        QLabel *text = result->findChild<QLabel *>("practiceResultText");
        QVERIFY2(text->text().contains("9 of 10 lights within 1"), qPrintable(text->text()));
        QVERIFY2(text->text().contains("Classroom is back on the rig"), qPrintable(text->text()));
        QCOMPARE(venues->activeVenue(), QStringLiteral("Classroom"));
        if (!dir.isEmpty())
        {
            result->resize(620, result->sizeHint().height());
            result->show();
            settle(100);
            HelpShots::Frame f;
            f.grab = result;
            f.callouts << mark(text, 1) << mark(result->findChild<QWidget *>("practiceResultReport"), 2);
            QVERIFY(save(HelpShots::annotate(result->grab().toImage(), f), dir, "practice-score"));
        }
        delete result;
    }

    // Part E: Refine on a typed solo cue.
    ShowTreeView *view = showTree();
    for (const QString &cmd : { QStringLiteral("production \"Spring Show\""), QStringLiteral("list \"Solo\""),
                                QStringLiteral("cue + \"Solo\""),
                                QStringLiteral("AT-Spots colour White dimmer Full aim \"Soloist DS\"") })
        QVERIFY2(view->runCommand(cmd), qPrintable(cmd + ": " + view->commandMessage()));
    qInfo().noquote() << "[3.6]" << describe(doc).join(" | ");
    // A typed production is Show.Part.Iteration: its first cue is 0.0.1, not "1".
    const quint32 solo = cueNumbered(doc, "0.0.1");
    QVERIFY(view->selectNode(solo));
    settle(50);
    {
        RefinePanel *panel = RefinePanel::open(doc, m_app, solo, 0xFFFFFFFF);
        QVERIFY(panel != nullptr);
        RefineSession *r = doc->programmer()->refineSession();
        r->setFlashEnabled(false);
        QCOMPARE(r->scope(), RefineSession::LayerScope);
        QVERIFY(r->nudgeZoom(-3.0f));                           // spot down, the whole layer
        QString why;
        QVERIFY2(r->keep(&why), qPrintable(why));
        // An aimed layer can't be moved as a whole; one spot can.
        QVERIFY(!r->nudgePosition(2.0f, 0.0f));
        r->setScope(RefineSession::FixtureScope);
        QVERIFY(r->nudgePosition(2.0f, 0.0f));
        QVERIFY2(r->keep(&why), qPrintable(why));
        qInfo().noquote() << "[3.6] after Refine:" << describe(doc).join(" | ");
        r->stop();
        settle(50);
        if (RefinePanel *p = RefinePanel::instance())
            delete p;
    }
    doc->resetModified();
}

void CourseShow_Test::lessonPictures()
{
    // COURSE_SHOTS is docs/course/images: each lesson's pictures go in a
    // folder of its own there (lesson-1-1, lesson-0-8, ...).
    const QString root = qEnvironmentVariable("COURSE_SHOTS");
    if (root.isEmpty())
        QSKIP("set COURSE_SHOTS to the course's images folder");
    const QString dir = root + QStringLiteral("/lesson-1-1");
    // As the help's pictures are: the Blue theme reads best printed small.
    m_app->setTheme(App::ThemeBlue);
    m_app->resize(1280, 800);

    // --- The tab, with the finished lesson in it.
    QVERIFY(open(kL1Finish));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = showTree();
    QTreeWidget *tree = view->tree();
    const CueList &list = st->productions().first().lists.first();
    const quint32 pose = list.cues.at(0).id, verse = list.cues.at(1).id, chorus = list.cues.at(2).id;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        (*it)->setExpanded(true);
    QVERIFY(view->selectNode(pose));
    settle(200);
    {
        HelpShots::Frame f;
        f.grab = m_app;
        QRect buttons;
        for (QWidget *b : { (QWidget *)view->m_newProduction, (QWidget *)view->m_newList, (QWidget *)view->m_newCue })
            buttons |= QRect(b->mapTo(m_app, QPoint(0, 0)), b->size());
        HelpShots::Callout bar;
        bar.rect = buttons;
        bar.number = 1;
        /* Its number in a margin left of the buttons: under them is the
           Highlight row and the Library, over them the menus, every place
           round them holds words. */
        bar.place = HelpShots::Left;
        f.pad = QMargins(36, 0, 0, 0);
        f.callouts << bar << mark(view->library(), 2) << mark(tree, 3) << mark(view->m_pages, 4)
                   << mark(view->commandLine(), 5)
                   << mark(m_app->m_tab->tabBar(), 6);
        QVERIFY2(shoot(f, dir, "showtree-tab"), qPrintable(s_shotWhy));
    }

    // --- The steps, from the start file: + Production, + Cue list, + Cue.
    QVERIFY(open(kL1Start));
    doc = m_app->doc();
    st = doc->showTree();
    view = showTree();
    tree = view->tree();
    answerNextInputDialog(QStringLiteral("Spring Show"));
    view->m_newProduction->click();
    settle();
    answerNextInputDialog(QStringLiteral("01-Everybody Scream"));
    view->m_newList->click();
    settle();
    view->m_newCue->click();
    settle();
    QLineEdit *name = stFind<QLineEdit>(view, "stCueName");
    name->setText(QStringLiteral("Pose"));
    QTest::keyClick(name, Qt::Key_Return);
    settle(100);
    {
        /* + Cue's number above it, in a margin over the top bar: beside it
           are + Cue List and + Layer, under it the Highlight row and the
           Library. The menus (cropped off anyway) are hidden so the top bar
           is the picture's top edge. */
        m_app->menuBar()->hide();
        settle(50);
        HelpShots::Frame f = showTreeFrame(m_app, view);
        f.pad = QMargins(0, 36, 0, 0);
        f.crop.setTop(f.crop.top() - f.pad.top());
        f.callouts << mark(view->m_newCue, 1, HelpShots::Above) << mark(name, 2)
                   << mark(stFind<QLabel>(view, "stCueNoLayers"), 3);
        QTreeWidgetItem *cueRow = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->text(0).contains(QLatin1String("Pose")))
                cueRow = *it;
        const bool shot = cueRow != nullptr;
        if (shot)
            f.callouts << markRect(tree->viewport(), tree->visualItemRect(cueRow), m_app, 4);
        const bool ok = shot && shoot(f, dir, "new-cue");
        m_app->menuBar()->show();
        settle(50);
        QVERIFY(cueRow != nullptr);
        QVERIFY2(ok, qPrintable(s_shotWhy));
    }

    // Drag TrussC-RGB onto the cue's page.
    QLabel *hint = stFind<QLabel>(view, "stDropHint");
    QWidget *page = stFind<QWidget>(view, "stCuePage");
    QTreeWidgetItem *cyc = showLibraryRow(view->library(), "TrussC-RGB");
    QVERIFY(cyc != nullptr);
    dragAndDrop(page, barePage(page),
                idsMime(FixtureGroupSource::fixtureGroupMimeType(), { groupNamed(doc, "TrussC-RGB")->id() }), hint);
    settle(100);
    QListWidget *rows = cueRows(view);
    auto rowRect = [rows](const QString &start) {
        for (int i = 0; i < rows->count(); ++i)
            if (rows->item(i)->text().contains(start))
                return rows->visualItemRect(rows->item(i));
        return QRect();
    };
    {
        HelpShots::Frame f = showTreeFrame(m_app, view);
        cyc = showLibraryRow(view->library(), "TrussC-RGB");
        f.callouts << markRect(view->library()->viewport(), view->library()->visualItemRect(cyc), m_app, 1)
                   << markRect(rows->viewport(), rowRect("TrussC-RGB"), m_app, 2);
        QVERIFY2(shoot(f, dir, "drop-group"), qPrintable(s_shotWhy));
    }
    // Blue and Full onto the row.
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("Full") })
        dragAndDrop(rows->viewport(), rowRect("TrussC-RGB").center(),
                    idsMime(FunctionsTreeWidget::paletteDragMimeType(), { paletteNamed(doc, pal)->id() }), hint);
    settle(100);
    {
        HelpShots::Frame f = showTreeFrame(m_app, view);
        QTreeWidgetItem *blue = showLibraryRow(view->library(), "Blue");
        QRect r = view->library()->visualItemRect(blue);
        f.callouts << markRect(view->library()->viewport(), r, m_app, 1)
                   << markRect(rows->viewport(), rowRect("TrussC-RGB"), m_app, 2);
        QVERIFY2(shoot(f, dir, "drop-palettes"), qPrintable(s_shotWhy));
    }

    // --- The finished lesson again: the tracked row, the rig, Run.
    QVERIFY(open(kL1Finish));
    doc = m_app->doc();
    st = doc->showTree();
    view = showTree();
    tree = view->tree();
    rows = cueRows(view);
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        (*it)->setExpanded(true);
    QVERIFY(view->selectNode(verse));
    settle(200);
    // Both layer rows whole: the list kept the scroll of the cue before.
    rows->scrollToTop();
    settle(50);
    {
        HelpShots::Frame f = showTreeFrame(m_app, view);
        f.callouts << markRect(rows->viewport(), rowRect("⤳ TrussC-RGB"), m_app, 1)
                   << markRect(rows->viewport(), rowRect("StepTops"), m_app, 2);
        QTreeWidgetItem *grey = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            if ((*it)->text(0).contains(QStringLiteral("⤳")) && (*it)->parent()
                && (*it)->parent()->text(0).contains(QLatin1String("1.0.1")))
                grey = *it;
        if (grey != nullptr)
            f.callouts << markRect(tree->viewport(), tree->visualItemRect(grey), m_app, 3);
        QVERIFY2(shoot(f, dir, "tracked-row"), qPrintable(s_shotWhy));
    }
    // The Rig Overview of each cue, as Design shows it while it's selected.
    Monitor *mon = Monitor::instance();
    QVERIFY(mon != nullptr);
    view = showTree();
    QVERIFY(view->selectNode(st->productions().first().id));     // nothing on the rig
    settle(300);
    mon->toggleStageOverview();
    settle(300);
    QVERIFY(mon->m_overviewDlg != nullptr);
    mon->m_overviewDlg->resize(1100, 700);
    settle(200);
    mon->m_overviewView->repaint();
    QVERIFY(save(mon->m_overviewDlg->grab().toImage(), dir, "rig-dark"));
    const QList<QPair<quint32, QString>> cues = { { pose, "rig-pose" }, { verse, "rig-verse" },
                                                  { chorus, "rig-chorus" } };
    for (const auto &c : cues)
    {
        QVERIFY(view->selectNode(c.first));
        settle(600);
        mon->m_overviewView->repaint();
        QVERIFY(save(mon->m_overviewDlg->grab().toImage(), dir, c.second));
    }
    mon->m_overviewDlg->close();
    settle();

    // The Run tab, ready to GO the first cue.
    CueRunner *run = m_app->findChild<CueRunner *>();
    QVERIFY(run != nullptr);
    m_app->m_tab->setCurrentWidget(run);
    settle(300);
    {
        HelpShots::Frame f;
        f.grab = m_app;
        f.callouts << mark(run->findChild<QToolButton *>("crGo"), 1)
                   << mark(run->cueTree(), 2)
                   << mark(run->findChild<QWidget *>("crNext"), 3);
        QVERIFY2(shoot(f, dir, "run-tab"), qPrintable(s_shotWhy));
    }
    doc->resetModified();

    // ================= Level 0 and Lessons 1.2-1.5 =================
    closeRig();

    // --- 0.8: the stage from the top, the front and at 45°, work light on;
    //     and the Rig Overview's own controls.
    {
        const QString d = root + QStringLiteral("/lesson-0-8");
        QVERIFY(open(kL1Finish));
        ShowTreeView *v = showTree();
        const quint32 prod = m_app->doc()->showTree()->productions().first().id;
        QVERIFY(rigShot(v, prod, d + "/stage-top.png", 0, 0));
        QVERIFY(rigShot(v, prod, d + "/stage-front.png", 1, 0));
        QVERIFY(rigShot(v, prod, d + "/stage-45.png", -1, 0));
        QVERIFY(rigShot(v, cueNumbered(m_app->doc(), "1.0.2"), d + "/stage-chorus.png", -1, 1));
        Monitor *mon = Monitor::instance();
        // View and Room are menu buttons in the footer now (their combos stay
        // hidden as the buttons' models), so the callouts mark the buttons.
        QToolButton *viewBtn = mon->m_overviewDlg->findChild<QToolButton *>(QStringLiteral("rigViewMenu"));
        QToolButton *roomBtn = mon->m_overviewDlg->findChild<QToolButton *>(QStringLiteral("rigRoomMenu"));
        QToolButton *live = nullptr;
        for (QToolButton *b : mon->m_overviewDlg->findChildren<QToolButton *>())
            if (b->text() == QStringLiteral("Live"))
                live = b;
        QVERIFY(live != nullptr && viewBtn != nullptr && roomBtn != nullptr);
        HelpShots::Frame f;
        f.grab = mon->m_overviewDlg;
        f.callouts << mark(viewBtn, 1) << mark(live, 2) << mark(roomBtn, 3);
        QVERIFY2(shoot(f, d, "rig-overview"), qPrintable(s_shotWhy));
        closeRig();
        m_app->doc()->resetModified();
    }

    // --- 1.2: the verse before and after; the layer page and its ⋯; the
    //     picked level and Make reusable; the Scream's cue looks.
    {
        const QString d = root + QStringLiteral("/lesson-1-2");
        QVERIFY(open(kL2Start));
        Doc *dc = m_app->doc();
        ShowTreeView *v = showTree();
        QVERIFY(rigShot(v, cueNumbered(dc, "1.0.1"), d + "/rig-verse-warm.png"));
        closeRig();
        v = showTree();
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.1")));
        settle(100);
        QVERIFY(clickCueRow(v, "StepTops"));
        settle(100);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << markWords(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyColour)), m_app, 1, HelpShots::Right)
                       << mark(moreButton(v, KeyColour), 2)
                       << markWords(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyDimmer)), m_app, 3, HelpShots::Right)
                       << mark(moreButton(v, KeyDimmer), 4);
            /* 2 and 4 mark the ⋯ of two rows at the page's right edge, a
               ✎ to their left and each other's rows above and below:
               their numbers go in a strip beside the page. */
            f.pad = QMargins(0, 0, 36, 0);
            f.crop.setRight(f.crop.right() + f.pad.right());
            QVERIFY2(shoot(f, d, "layer-page"), qPrintable(s_shotWhy));
        }
        QVERIFY(rowMenu(v, KeyColour, "Set to", "Lavender"));
        QVERIFY(rowMenu(v, KeyDimmer, "Level…"));
        QVERIFY(pickDockedLevel(v, 40));
        settle(100);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            /* 1 and 2 round the values' words, not their whole rows: 3, the
               link at the end of the Dimmer row, has its own box, and its
               number room above it (the Colour row is short). Each number
               on its own row: 1 to the right, 2 to the left. */
            f.callouts << markWords(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyColour)), m_app, 1, HelpShots::Right)
                       << markWords(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyDimmer)), m_app, 2, HelpShots::Left)
                       << mark(stFind<QLabel>(v, QStringLiteral("stReuse:%1").arg(KeyDimmer)), 3, HelpShots::Above)
                       << markWords(answerOf(v), m_app, 4, HelpShots::Right);
            QVERIFY2(shoot(f, d, "make-reusable"), qPrintable(s_shotWhy));
        }
        dc->resetModified();

        QVERIFY(open(kL2Finish));
        dc = m_app->doc();
        v = showTree();
        QVERIFY(rigShot(v, cueNumbered(dc, "1.0.1"), d + "/rig-verse-lavender.png"));
        QVERIFY(rigShot(v, cueNumbered(dc, "1.0.3"), d + "/rig-scream.png"));
        closeRig();
        v = showTree();
        for (QTreeWidgetItemIterator it(v->tree()); *it; ++it)
            (*it)->setExpanded(true);
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.3")));
        settle(200);
        {
            QListWidget *rows = cueRows(v);
            QRect own = rows->visualItemRect(cueRow(v, "TrussW-RGB")) | rows->visualItemRect(cueRow(v, "Lanterns"));
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(stFind<QLabel>(v, "stCueLooks"), 1)
                       << markRect(rows->viewport(), own, m_app, 2);
            QVERIFY2(shoot(f, d, "cue-looks"), qPrintable(s_shotWhy));
        }
        dc->resetModified();
    }

    // --- 1.3: done with the mouse, a picture at each "you should see";
    //     then the aim row, the Solo's page and the spots' layer.
    {
        const QString d = root + QStringLiteral("/lesson-1-3");
        QVERIFY(open(kL3Start));
        s_lessonWhy.clear();
        QVERIFY2(lessonThreeByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();

        QVERIFY(open(kL3Finish));
        Doc *dc = m_app->doc();
        ShowTreeView *v = showTree();
        // These three pictures come before step 12 (the mark): the Pose has
        // no AT-Spots layer yet, as the student's own show doesn't.
        {
            const quint32 pose = cueNumbered(dc, "1.0.0");
            quint32 mark = 0xFFFFFFFF;
            for (const Layer &ly : dc->showTree()->cue(pose)->layers)
                if (dc->showTree()->targetLabel(ly.target) == QLatin1String("AT-Spots"))
                    mark = ly.id;
            QVERIFY(mark != 0xFFFFFFFF);
            QVERIFY(dc->showTree()->removeLayer(pose, mark));
            settle(100);
        }
        for (QTreeWidgetItemIterator it(v->tree()); *it; ++it)
            (*it)->setExpanded(true);
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.1")));
        settle(100);
        QVERIFY(clickCueRow(v, "AT-W-ALL"));
        settle(100);
        {
            QTreeWidgetItem *center = showLibraryRow(v->library(), "Center");
            QVERIFY(center != nullptr);
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << markRect(v->library()->viewport(), v->library()->visualItemRect(center), m_app, 1)
                       << mark(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyPosition)), 2);
            QVERIFY2(shoot(f, d, "aim-row"), qPrintable(s_shotWhy));
        }
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.4")));
        settle(200);
        {
            QTreeWidgetItem *solo = nullptr;
            for (QTreeWidgetItemIterator it(v->tree()); *it; ++it)
                if ((*it)->text(0).contains(QLatin1String("1.0.4")))
                    solo = *it;
            QVERIFY(solo != nullptr);
            // Mode is on the page's Tracking tab (step 8 clicks it), the
            // layer list on Edit: the spots' layer (2) is its row in the
            // tree, under the Solo.
            QTreeWidgetItem *spots = nullptr;
            for (int i = 0; i < solo->childCount(); ++i)
                if (solo->child(i)->text(ShowTreeView::NameCol) == QLatin1String("AT-Spots"))
                    spots = solo->child(i);
            QVERIFY(spots != nullptr);
            QComboBox *mode = stFind<QComboBox>(v, "stCueMode");
            QVERIFY(clickCueTabOf(v, mode));
            settle(100);
            HelpShots::Frame f = showTreeFrame(m_app, v);
            if (QScrollArea *page = qobject_cast<QScrollArea *>(v->m_cuePage))
            {
                page->ensureWidgetVisible(mode, 0, 8);
                page->horizontalScrollBar()->setValue(0);
            }
            settle(100);
            f.callouts << mark(mode, 1)
                       // on its right: its row is under the Solo's, whose number is on the left
                       << markRect(v->tree()->viewport(), v->tree()->visualItemRect(spots), m_app, 2, HelpShots::Right)
                       << markRect(v->tree()->viewport(), v->tree()->visualItemRect(solo), m_app, 3);
            QVERIFY2(shoot(f, d, "solo-cue"), qPrintable(s_shotWhy));
            QVERIFY(clickCueTabOf(v, v->cueLayerList()));     // back to Edit, as the lesson goes on there
            settle(100);
        }
        QVERIFY(clickCueRow(v, "AT-Spots"));
        settle(100);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << markWords(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyDimmer)), m_app, 1, HelpShots::Right)
                       << markWords(stFind<QLabel>(v, QStringLiteral("stRow:%1").arg(KeyPosition)), m_app, 2, HelpShots::Right);
            QVERIFY2(shoot(f, d, "spot-layer"), qPrintable(s_shotWhy));
        }
        dc->resetModified();
    }

    // --- 1.4: the Scream's timing, and the Run tab mid-fade.
    {
        const QString d = root + QStringLiteral("/lesson-1-4");
        QVERIFY(open(kL4Finish));
        Doc *dc = m_app->doc();
        ShowTreeView *v = showTree();
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.3")));
        settle(200);
        {
            QVERIFY(clickCueTabOf(v, v->m_cueFadeIn));
            settle(100);
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(v->m_cueFadeIn, 1) << mark(v->m_cueFadeOut, 2) << mark(v->m_cueFollowRow, 3);
            QVERIFY2(shoot(f, d, "cue-timing"), qPrintable(s_shotWhy));
        }
        CueRunner *run = runTab(m_app);
        QVERIFY(run != nullptr);
        press(run, "crGo");
        QTest::qWait(1300);
        {
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << mark(run->findChild<QWidget *>("crNow"), 1) << mark(run->cueTree(), 2);
            QVERIFY2(shoot(f, d, "run-fading"), qPrintable(s_shotWhy));
        }
        press(run, "crStop");
        settle(300);
        dc->resetModified();
    }

    // --- 1.5: the Run tab with a cue loaded (STANDBY).
    {
        const QString d = root + QStringLiteral("/lesson-1-5");
        QVERIFY(open(kL5Start));
        Doc *dc = m_app->doc();
        CueRunner *run = runTab(m_app);
        QVERIFY(run != nullptr);
        m_app->m_modeToggleAction->trigger();      // show time: LIVE
        settle(300);
        press(run, "crGo");
        QTest::qWait(3300);
        QTreeWidgetItem *chorus = runRow(run, "1.0.2");
        QVERIFY(chorus != nullptr);
        QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier,
                          run->cueTree()->visualItemRect(chorus).center());
        run->loadButton()->click();                // Operate: the click picks, Load loads
        settle(200);
        {
            QTreeWidget *t = run->cueTree();
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << markRect(t->viewport(), t->visualItemRect(chorus), m_app, 1)
                       << mark(run->findChild<QWidget *>("crNext"), 2)
                       << mark(run->findChild<QToolButton *>("crGo"), 3)
                       << mark(run->findChild<QToolButton *>("crBack"), 4)
                       << mark(run->findChild<QToolButton *>("crStop"), 5)
                       << mark(run->findChild<QWidget *>("crMode"), 6);
            QVERIFY2(shoot(f, d, "run-standby"), qPrintable(s_shotWhy));
        }
        press(run, "crStop");
        QTest::qWait(800);
        answerLeaveOperate();   // leaving Operate always asks (bench XT25)
        m_app->m_modeToggleAction->trigger();      // Design again
        settle(300);
        QCOMPARE(dc->mode(), Doc::Design);
        dc->resetModified();
    }

    // Last: it types a production of its own, which nothing after it
    // should see.
    // --- 0.2: the four qualities of light, typed on the classroom show
    //     (not saved): each a Block cue, so it shows only itself.
    {
        const QString d = root + QStringLiteral("/lesson-0-2");
        QVERIFY(open(kClassroom));
        ShowTreeView *v = showTree();
        const QList<QPair<QString, QStringList>> looks = {
            { "intensity-full", { "Steps colour Magenta dimmer Full" } },
            { "intensity-low", { "Steps colour Magenta dimmer 25" } },
            { "colour-warm", { "TrussW-RGB colour Amber dimmer Full", "StepTops colour Amber dimmer Full" } },
            { "colour-cool", { "TrussW-RGB colour Blue dimmer Full", "StepTops colour Blue dimmer Full" } },
            { "direction-front", { "AT-W-ALL colour White dimmer Full" } },
            { "direction-below", { "StepTops colour White dimmer Full" } },
            { "direction-back", { "TrussW-RGB colour White dimmer Full" } },
        };
        QVERIFY(v->runCommand("production \"Qualities\""));
        QVERIFY(v->runCommand("list \"01-Qualities\""));
        for (const auto &l : looks)
        {
            QVERIFY(v->runCommand(QStringLiteral("cue + \"%1\" block").arg(l.first)));
            for (const QString &c : l.second)
                QVERIFY2(v->runCommand(c), qPrintable(c + ": " + v->commandMessage()));
            QVERIFY(rigShot(v, v->currentCueId(), d + QLatin1Char('/') + l.first + QStringLiteral(".png")));
            closeRig();
            v = showTree();
        }
        m_app->doc()->resetModified();
    }

}


/* ===================== Level 2 =====================
   Each lesson with the mouse, from its start file; with @a shots (the
   lesson's images folder) the pictures at its "you should see" lines. */

namespace
{
/* The tree's row for the cue numbered @a number (its text starts so). */
QTreeWidgetItem *treeCue(ShowTreeView *view, const QString &number)
{
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->text(ShowTreeView::NameCol).startsWith(number + QLatin1Char(' ')))
            return *it;
    return nullptr;
}

/* A cue row's letter columns, as the tree shows them: "S1 T3 R0 M-". */
QString cueCounts(ShowTreeView *view, const QString &number)
{
    QTreeWidgetItem *it = treeCue(view, number);
    if (it == nullptr)
        return QStringLiteral("no row ") + number;
    auto col = [it](int c) { return it->text(c).isEmpty() ? QStringLiteral("0") : it->text(c); };
    return QStringLiteral("S%1 T%2 R%3 M%4").arg(col(ShowTreeView::SetsCol), col(ShowTreeView::TracksCol),
                                                 col(ShowTreeView::ReleasesCol),
                                                 it->text(ShowTreeView::ModeCol).isEmpty()
                                                     ? QStringLiteral("-") : it->text(ShowTreeView::ModeCol));
}

/* Whether every channel of @a fixture is at 0. */
bool dark(Doc *doc, const QString &fixture)
{
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == fixture)
        {
            const QByteArray v = sends(doc, fixture, int(fx->channels()));
            return v.count(char(0)) == v.size();
        }
    return false;
}

/* Picks @a mode ("Block", "Cue-only"…) in the cue page's Mode box. */
bool setCueMode(ShowTreeView *view, const QString &mode)
{
    QComboBox *box = stFind<QComboBox>(view, "stCueMode");
    if (box == nullptr)
        return false;
    const int i = box->findText(mode);
    if (i < 0)
        return false;
    box->setCurrentIndex(i);
    emit box->activated(i);
    settle(50);
    return true;
}

/* The Show Tree laid out and scrolled as showTreeFrame() has it, so a
   callout's place worked out before the shot is where it will be in it. */
void layOutForShot(ShowTreeView *v)
{
    if (App *app = qobject_cast<App *>(v->window()))
        showTreeFrame(app, v);
    settle();
}

/* The tree's S, T, R and M cells of a cue's row, as a callout. */
HelpShots::Callout countsOf(ShowTreeView *v, QTreeWidgetItem *row, QWidget *grab, int n)
{
    QTreeWidget *t = v->tree();
    const QRect r = t->visualItemRect(row);
    const int x0 = t->columnViewportPosition(ShowTreeView::SetsCol);
    const int x1 = t->columnViewportPosition(ShowTreeView::ModeCol) + t->columnWidth(ShowTreeView::ModeCol);
    HelpShots::Callout c;
    c.number = n;
    c.rect = QRect(t->viewport()->mapTo(grab, QPoint(x0, r.top())), QSize(qMax(1, x1 - x0), r.height()));
    return c;
}

/* Right-click the Library row @a row and choose @a path (a menu, then its
   submenus' entries). Returns whether every step was found. */
bool libraryMenu(ShowTreeView *view, const QString &row, const QStringList &path)
{
    QTreeWidget *lib = view->library();
    QTreeWidgetItem *it = showLibraryRow(lib, row);
    if (it == nullptr)
        return false;
    bool chose = false;
    QTimer::singleShot(100, [&chose, path]() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *m = qobject_cast<QMenu *>(w))
                if (m->isVisible())
                {
                    QMenu *at = m;
                    for (int i = 0; i < path.count() && at != nullptr; ++i)
                    {
                        QAction *found = nullptr;
                        for (QAction *a : at->actions())
                            if (a->text() == path.at(i))
                                found = a;
                        if (found == nullptr)
                            break;
                        if (i == path.count() - 1)
                        {
                            chose = true;
                            m->close();
                            found->trigger();
                            return;
                        }
                        at = found->menu();
                    }
                    m->close();
                    return;
                }
    });
    emit lib->customContextMenuRequested(lib->visualItemRect(it).center());
    settle(100);
    return chose;
}

/* On a layer's page: the ✎ of the @a key row (the Look Editor). */
QToolButton *editButton(ShowTreeView *view, const QString &key)
{
    QLabel *row = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(key));
    if (row == nullptr)
        return nullptr;
    const int y = row->mapToGlobal(row->rect().center()).y();
    QWidget *host = row->parentWidget();
    while (host != nullptr && host->findChildren<QToolButton *>().isEmpty())
        host = host->parentWidget();
    if (host == nullptr)
        return nullptr;
    for (QToolButton *b : host->findChildren<QToolButton *>())
        if (b->text() == QStringLiteral("✎") && b->isVisible()
            && qAbs(b->mapToGlobal(b->rect().center()).y() - y) < b->height())
            return b;
    return nullptr;
}

/* The tree's row of layer @a name under cue @a number (its own, not grey). */
QTreeWidgetItem *treeLayer(ShowTreeView *view, const QString &number, const QString &name)
{
    QTreeWidgetItem *cue = treeCue(view, number);
    if (cue == nullptr)
        return nullptr;
    QList<QTreeWidgetItem *> todo;
    for (int i = 0; i < cue->childCount(); ++i)
        todo << cue->child(i);
    while (!todo.isEmpty())
    {
        QTreeWidgetItem *it = todo.takeFirst();
        if (it->text(ShowTreeView::NameCol) == name)
            return it;
        for (int i = 0; i < it->childCount(); ++i)
            todo << it->child(i);
    }
    return nullptr;
}

/* Right-click the tree's row @a item and choose @a path. */
bool treeMenu(ShowTreeView *view, QTreeWidgetItem *item, const QStringList &path)
{
    if (item == nullptr)
        return false;
    QTreeWidget *t = view->tree();
    t->scrollToItem(item);
    t->setCurrentItem(item);
    settle(50);
    bool chose = false;
    QStringList seen;
    QTimer::singleShot(100, [&chose, &seen, path0 = path]() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *m = qobject_cast<QMenu *>(w))
                if (m->isVisible())
                {
                    /* An item the menu keeps in an area submenu (New, Structure,
                       Clipboard) is named by its own text: go through it. */
                    QStringList path = path0;
                    bool top = false;
                    for (QAction *a : m->actions())
                        top = top || a->text() == path.first();
                    if (!top)
                        for (QAction *a : m->actions())
                            if (a->menu() != nullptr)
                                for (QAction *b : a->menu()->actions())
                                    if (b->text() == path.first())
                                    {
                                        path.prepend(a->text());
                                        break;
                                    }
                    QMenu *at = m;
                    for (int i = 0; i < path.count() && at != nullptr; ++i)
                    {
                        QAction *found = nullptr;
                        for (QAction *a : at->actions())
                        {
                            if (i == 0)
                                seen << a->text();
                            if (a->text() == path.at(i))
                                found = a;
                        }
                        if (found == nullptr || !found->isEnabled())
                            break;
                        if (i == path.count() - 1)
                        {
                            chose = true;
                            m->close();
                            found->trigger();
                            return;
                        }
                        at = found->menu();
                    }
                    m->close();
                    return;
                }
    });
    emit t->customContextMenuRequested(t->visualItemRect(item).center());
    settle(100);
    if (!chose)
        qWarning().noquote() << "tree menu" << path << "not found in" << seen;
    return chose;
}

/* + Palette → Effect, with the folder @a folder selected in the Library
   (the new palette is filed there); in the picker that opens by itself,
   @a effect searched for and clicked, then Done; then @a name typed in the
   Look Editor's Name. Returns the new palette, or null. */
/* Lesson 2.4 steps 5-7, as a person does them (board Q264): the Library's
   + Palette ▸ Effect opens the EFFECT DESIGNER on the bench, docked in
   place of the page. Try on ▾ picks the lights, the browser picks the
   effect -- which plays at once -- and Save in This Show… files it in the
   folder the Library has selected and opens its name to type there. */
/* Why the last newEffectPalette() gave up: the gate shows the FAIL line
   and the log's last 80 lines, so the reason has to ride on the line. */
QString s_effectWhy;

QLCPalette *newEffectPalette(Doc *doc, ShowTreeView *view, const QString &folder, const QString &effect,
                             const QString &name, const QString &shotDir = QString(),
                             const QString &shotName = QString(),
                             const QStringList &tryOn = QStringList())
{
    QTreeWidget *lib = view->library();
    QTreeWidgetItem *f = showLibraryRow(lib, folder);
    if (f == nullptr)
    {
        s_effectWhy = QStringLiteral("no Library row %1").arg(folder);
        qWarning() << s_effectWhy;
        return nullptr;
    }
    lib->setCurrentItem(f);
    QList<quint32> before;
    for (QLCPalette *p : doc->palettes())
        before << p->id();
    QAction *make = view->findChild<QAction *>(QStringLiteral("stNewPaletteEffect"));
    if (make == nullptr)
    {
        // + Palette's menu: made when it opens.
        QToolButton *plus = view->findChild<QToolButton *>(QStringLiteral("stNewPalette"));
        qWarning() << "no stNewPaletteEffect; + Palette" << (plus != nullptr) << (plus && plus->menu());
        if (plus != nullptr && plus->menu() != nullptr)
        {
            emit plus->menu()->aboutToShow();
            settle();
            for (QAction *a : plus->menu()->actions())
                if (a->objectName() == QLatin1String("stNewPaletteEffect"))
                    make = a;
        }
        if (make == nullptr)
        {
            s_effectWhy = QStringLiteral("no + Palette > Effect item");
            return nullptr;
        }
    }
    make->trigger();
    settle(200);
    Workbench *bench = view->dockedWorkbench();
    EffectDesigner *ed = bench == nullptr ? nullptr
                                          : qobject_cast<EffectDesigner *>(bench->effectPane());
    if (ed == nullptr)
    {
        s_effectWhy = QStringLiteral("no designer: docked %1, cue %2, pane %3, hint \"%4\"")
                          .arg(view->isWorkbenchDocked() ? 1 : 0).arg(view->currentCueId())
                          .arg(bench == nullptr ? QStringLiteral("(no workbench)")
                               : bench->effectPane() == nullptr
                                     ? QStringLiteral("(empty)")
                                     : QString::fromLatin1(bench->effectPane()->metaObject()->className()),
                               hintOf(view)->text());
        qWarning().noquote() << s_effectWhy;
        return nullptr;
    }
    // Nothing the show keeps is made until it is kept (the draft the
    // designer works on is a one-off, in no list).
    for (QLCPalette *p : doc->palettes())
        if (!before.contains(p->id()) && doc->showTree()->isInlinePalette(p->id()) == false)
            qWarning() << "a palette was made before the effect was kept:" << p->name();
    // Try on ▾: the lights the lesson plays it on.
    QList<quint32> groups;
    for (const QString &want : tryOn)
        for (FixtureGroup *g : doc->fixtureGroups())
            if (g->name() == want)
                groups << g->id();
    if (!groups.isEmpty())
        ed->setTryOnGroups(groups);
    // As a person does: type the name in the browser, click the row. The
    // browser loads itself a moment after the pane opens, so wait for it.
    EffectBrowser *browser = ed->browser();
    if (browser == nullptr)
    {
        s_effectWhy = QStringLiteral("the designer has no effect browser");
        return nullptr;
    }
    for (int i = 0; i < 60 && browser->list()->count() == 0; ++i)
        settle(50);
    browser->search()->setFocus();
    browser->search()->selectAll();         // what was searched for last time goes
    QTest::keyClicks(browser->search(), effect);
    QListWidgetItem *hit = nullptr;
    QStringList shown;
    for (int tries = 0; tries < 60 && hit == nullptr; ++tries)
    {
        shown.clear();
        for (int i = 0; i < browser->list()->count(); ++i)
        {
            shown << browser->list()->item(i)->text();
            if (browser->list()->item(i)->text() == effect && hit == nullptr)
                hit = browser->list()->item(i);
        }
        if (hit == nullptr)
            settle(50);
    }
    qInfo().noquote() << "[L2] the designer's browser shows for" << effect << ":" << shown.join(" | ");
    if (hit == nullptr)
    {
        s_effectWhy = QStringLiteral("the browser has no \"%1\" (it shows: %2)")
                          .arg(effect, shown.isEmpty() ? QStringLiteral("nothing") : shown.join(QStringLiteral(", ")));
        return nullptr;
    }
    QListWidget *list = browser->list();
    list->scrollToItem(hit);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(hit).center());
    settle(200);
    qInfo().noquote() << "[L2] the designer plays" << ed->effectName() << "on" << ed->previewText();
    if (!shotDir.isEmpty())
    {
        // The designer as the student sees it: the search, the effect,
        // Try on ▾ and Save in This Show….
        HelpShots::Frame fr;
        fr.grab = ed;
        // The browser fills its list again after the click: the row by its
        // name, not the item that was clicked.
        hit = nullptr;
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->text() == effect)
                hit = list->item(i);
        if (hit == nullptr)
        {
            s_effectWhy = QStringLiteral("the browser lost \"%1\" after the click").arg(effect);
            return nullptr;
        }
        list->scrollToItem(hit);
        settle(50);
        fr.callouts << mark(browser->search(), 1)
                    << markRect(list->viewport(), list->visualItemRect(hit), ed, 2)
                    << mark(ed->findChild<QToolButton *>(QStringLiteral("edTryOn")), 3)
                    << mark(ed->findChild<QPushButton *>(QStringLiteral("edSavePalette")), 4);
        save(HelpShots::annotate(ed->grab().toImage(), fr), shotDir, shotName);
    }
    // Save in This Show…: filed where the Library stands, named after the
    // effect, and its name open to type there.
    QPushButton *keep = ed->findChild<QPushButton *>(QStringLiteral("edSavePalette"));
    if (keep == nullptr || !keep->isEnabled())
    {
        s_effectWhy = QStringLiteral("Save in This Show is %1")
                          .arg(keep == nullptr ? QStringLiteral("not there") : QStringLiteral("greyed"));
        return nullptr;
    }
    keep->click();
    settle(200);
    // The Library lists it and opens its name a turn later (the designer
    // lets go of its preview scene first).
    for (int i = 0; i < 40 && !view->m_libRenaming; ++i)
        settle(50);
    QLCPalette *made = nullptr;
    for (QLCPalette *p : doc->palettes())
        if (!before.contains(p->id()))
            made = p;
    if (made == nullptr)
    {
        s_effectWhy = QStringLiteral("nothing was saved in the show");
        return nullptr;
    }
    qInfo().noquote() << "[L2] saved in this show as" << made->name() << "| folder" << made->path()
                      << "| renaming in the Library" << view->m_libRenaming;
    if (!view->m_libRenaming)
    {
        QStringList seen;
        for (QTreeWidgetItemIterator it(lib); *it; ++it)
            if ((*it)->data(0, ShowTreeView::IdRole).toUInt() == made->id())
            {
                QTreeWidgetItem *top = *it;
                while (top->parent() != nullptr)
                    top = top->parent();
                seen << QStringLiteral("kind %1 under %2").arg((*it)->data(0, ShowTreeView::KindRole).toInt()).arg(top->text(0));
            }
        s_effectWhy = QStringLiteral("the name was not opened to type in the Library (row \"%1\"; palette %2 \"%3\" in the Library: %4)")
                          .arg(lib->currentItem() == nullptr ? QStringLiteral("(none)")
                                                            : lib->currentItem()->text(0))
                          .arg(made->id()).arg(made->name(), seen.isEmpty() ? QStringLiteral("nowhere") : seen.join(QStringLiteral("; ")));
        qWarning().noquote() << s_effectWhy;
        return nullptr;
    }
    /* The name is open to type (checked above, as the lesson says). Typing
       it: the row's editor, then Return. Offscreen the editor does not
       always commit, so the name is then set the way its commit does -- the
       in-place editor's own keystrokes are the Library's test
       (ShowTreeView_Test), not this lesson's. */
    QLineEdit *edit = lib->findChild<QLineEdit *>();
    if (edit != nullptr)
    {
        edit->setFocus();
        edit->selectAll();
        QTest::keyClicks(edit, name);
        QTest::keyClick(edit, Qt::Key_Return);
        settle(100);
    }
    for (int i = 0; i < 20 && made->name() != name; ++i)
        settle(50);
    if (made->name() != name)
    {
        // Nothing may rename it back when that editor closes.
        if (edit != nullptr)
        {
            QTest::keyClick(edit, Qt::Key_Escape);
            settle(50);
        }
        view->m_libRenaming = false;
        view->m_libRenameItem = nullptr;
        doc->paletteOps()->rename(made->id(), name);
        for (int i = 0; i < 20 && made->name() != name; ++i)
            settle(50);
    }
    qInfo().noquote() << "[L2] named" << made->name() << "| editor" << (edit != nullptr);
    // ↩ Show Tree: out of the designer, then out of the Workbench, so the
    // cue's page is back (the lesson goes on there).
    if (bench->backOut())
        settle(100);
    if (view->isWorkbenchDocked())
        view->closeWorkbench();
    settle(100);
    if (made->name() != name)
    {
        s_effectWhy = QStringLiteral("named \"%1\", not \"%2\"").arg(made->name(), name);
        return nullptr;
    }
    s_effectWhy.clear();
    return made;
}

QString nextReceives(ShowTreeView *view)
{
    return view->m_cueNext != nullptr ? view->m_cueNext->text() : QString();
}
}

/* Lesson 2.1, tracking and Block: what tracks into the chorus (the grey
   rows, S/T/R, Tracked in, Next cue receives); the verse's step tops
   released; a cue-only flash before the scream. */
static bool lessonTwoOneByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    auto rig = [view, &shots](const QString &name) {
        if (shots.isEmpty())
            return;
        const quint32 cue = view->currentCueId();
        rigShot(view, cue, shots + QLatin1Char('/') + name + QStringLiteral(".png"));
        closeRig();
        view->selectNode(cue);
        settle();
    };

    // Part A: read the chorus.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.2")), "select 1.0.2");
    settle(100);
    qInfo().noquote() << "[2.1] chorus counts" << cueCounts(view, "1.0.2") << "| rows" << view->cueLayerItems().join(" | ");
    qInfo().noquote() << "[2.1] chorus tracked in:" << view->m_cueTracked->text();
    qInfo().noquote() << "[2.1] chorus next receives:" << nextReceives(view);
    for (const char *n : { "1.0.0", "1.0.1", "1.0.2", "1.0.3", "1.0.4" })
        qInfo().noquote() << "[2.1] counts" << n << cueCounts(view, n);
    LESSON_STEP(cueCounts(view, "1.0.2") == QStringLiteral("S1 T4 R0 M-"), cueCounts(view, "1.0.2"));
    LESSON_STEP(cueRow(view, "⤳ StepTops") != nullptr && cueRow(view, "⤳ AT-W-ALL") != nullptr
                && cueRow(view, "⤳ TrussC-RGB") != nullptr, view->cueLayerItems().join(" | "));
    LESSON_STEP(waitUntil([doc]() { return !dark(doc, "US Step 1 Top SR"); }), "step tops dark in the chorus");
    rig(QStringLiteral("rig-chorus-tracked"));
    // The Solo: Block, nothing tracks in.
    LESSON_STEP(cueCounts(view, "1.0.4") == QStringLiteral("S1 T0 R0 MB"), cueCounts(view, "1.0.4"));

    // Part B: the verse's step tops, released.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.1")), "select 1.0.1");
    settle(50);
    LESSON_STEP(clickCueRow(view, "StepTops"), "click StepTops");
    QCheckBox *release = stFind<QCheckBox>(view, "stLayerRelease");
    LESSON_STEP(release != nullptr && release->isVisible() && !release->isChecked(), "the Release box");
    qInfo().noquote() << "[2.1] release box:" << release->text();
    release->click();
    settle(100);
    qInfo().noquote() << "[2.1] after Release: verse" << cueCounts(view, "1.0.1") << "| chorus" << cueCounts(view, "1.0.2");
    LESSON_STEP(alsoChanged(view, "Also changed 2 other cues", { "1.0.2 Chorus", "1.0.3 Scream" }), answerOf(view)->text());
    LESSON_STEP(cueCounts(view, "1.0.1") == QStringLiteral("S1 T2 R1 M-"), cueCounts(view, "1.0.1"));
    LESSON_STEP(cueCounts(view, "1.0.2") == QStringLiteral("S1 T3 R0 M-"), cueCounts(view, "1.0.2"));
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.1")), "select 1.0.1");
    settle(50);
    qInfo().noquote() << "[2.1] verse next receives:" << nextReceives(view);
    LESSON_STEP(nextReceives(view).contains(QStringLiteral("StepTops — released, dark")), nextReceives(view));
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.2")), "select 1.0.2");
    settle(50);
    LESSON_STEP(cueRow(view, "⤳ StepTops") == nullptr, view->cueLayerItems().join(" | "));
    LESSON_STEP(waitUntil([doc]() { return dark(doc, "US Step 1 Top SR"); }), "step tops still lit in the chorus");
    rig(QStringLiteral("rig-chorus-released"));

    // Part C: a flash between the chorus and the scream, cue-only.
    LESSON_STEP(newCueNamed(view, "Flash"), "new cue Flash");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.2.5", st->cue(view->currentCueId())->number);
    {
        const QString said = dropGroupOnPage(doc, view, "StepTops");
        LESSON_STEP(said == QStringLiteral("a new layer on StepTops in 1.0.2.5 Flash"), said);
    }
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnRow(doc, view, "StepTops", pal);
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer StepTops in 1.0.2.5 Flash").arg(pal)), said);
    }
    // The step tops lit (white: their white LEDs at full).
    LESSON_STEP(waitUntil([doc]() { return !dark(doc, "US Step 1 Top SR"); }), "the step tops are dark");
    qInfo().noquote() << "[2.1] flash step top" << sends(doc, "US Step 1 Top SR", 8).toHex(' ');
    LESSON_STEP(setCueMode(view, "Cue-only"), "Mode Cue-only");
    LESSON_STEP(st->cue(view->currentCueId())->mode == CueMode::CueOnly, "not cue-only");
    LESSON_STEP(cueCounts(view, "1.0.2.5").endsWith(QStringLiteral("MC")), cueCounts(view, "1.0.2.5"));
    qInfo().noquote() << "[2.1] flash next receives:" << nextReceives(view);
    LESSON_STEP(alsoChanged(view, "Also changed 1.0.3 Scream", { "1.0.3 Scream" }), answerOf(view)->text());
    LESSON_STEP(nextReceives(view).startsWith(QStringLiteral("what this cue started from (it is cue-only)")),
                nextReceives(view));
    rig(QStringLiteral("rig-flash"));
    // The scream doesn't get the white: it starts from the chorus.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.3")), "select 1.0.3");
    settle(100);
    qInfo().noquote() << "[2.1] scream rows" << view->cueLayerItems().join(" | ") << "| counts" << cueCounts(view, "1.0.3");
    LESSON_STEP(cueRow(view, "⤳ StepTops") == nullptr, view->cueLayerItems().join(" | "));
    LESSON_STEP(cueCounts(view, "1.0.3") == QStringLiteral("S2 T4 R0 M-"), cueCounts(view, "1.0.3"));
    LESSON_STEP(waitUntil([doc]() { return dark(doc, "US Step 1 Top SR")
                                           && uchar(sends(doc, "SR Truss Wash 1").at(0)) == 255; }),
                QString::fromLatin1(sends(doc, "US Step 1 Top SR", 6).toHex(' ')));
    return true;
}

/* Lesson 2.2, palettes: the song's own colour. Magenta duplicated and
   named "Chorus Pink" in the Look Editor, filed in a folder for the song,
   dropped on the chorus's steps and its cyc; then the director's "less
   pink": the palette changed once, in the Look Editor, and every cue that
   shows it follows. */
static bool lessonTwoTwoByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    auto rig = [view, &shots](const QString &name) {
        if (shots.isEmpty())
            return;
        const quint32 cue = view->currentCueId();
        rigShot(view, cue, shots + QLatin1Char('/') + name + QStringLiteral(".png"));
        closeRig();
        view->selectNode(cue);
        settle();
    };
    PaletteOps *ops = doc->paletteOps();
    // The Show Tree as a student sees it, with numbered callouts.
    App *app = qobject_cast<App *>(view->window());
    auto ui = [view, app, &shots](const QString &name, const QList<HelpShots::Callout> &marks) {
        if (shots.isEmpty() || app == nullptr)
            return true;
        HelpShots::Frame f = showTreeFrame(app, view);
        f.callouts = marks;
        return shoot(f, shots, name);
    };

    // Part A: who uses Magenta (Library → right-click → Used by).
    QLCPalette *magenta = paletteNamed(doc, "Magenta");
    LESSON_STEP(magenta != nullptr, "no Magenta");
    {
        QStringList uses;
        for (const PaletteOps::Use &u : ops->usage(magenta->id()))
            uses << u.label;
        qInfo().noquote() << "[2.2] Magenta used by:" << uses.join(" | ");
        LESSON_STEP(uses.count() == 1 && uses.first().contains(QStringLiteral("1.0.2")), uses.join(" | "));
        // The menu has it (the click on a use goes there).
        LESSON_STEP(libraryMenu(view, "Magenta", { QStringLiteral("Used By"), uses.first() }), "Used by menu");
        qInfo().noquote() << "[2.2] after Used by click: kind" << int(view->currentKind()) << "cue"
                          << (doc->showTree()->cue(view->currentCueId()) ? doc->showTree()->cue(view->currentCueId())->number : "-");
    }

    // Part B: the song's own colour. Duplicate Magenta: the copy opens in
    // the Look Editor; its name typed there.
    const QList<quint32> before = [doc]() { QList<quint32> l; for (QLCPalette *p : doc->palettes()) l << p->id(); return l; }();
    LESSON_STEP(libraryMenu(view, "Magenta", { QStringLiteral("Duplicate") }), "Duplicate");
    settle(100);
    QLCPalette *copy = nullptr;
    for (QLCPalette *p : doc->palettes())
        if (!before.contains(p->id()))
            copy = p;
    LESSON_STEP(copy != nullptr, "no copy");
    qInfo().noquote() << "[2.2] the copy:" << copy->name() << "| path" << copy->path();
    QLineEdit *name = view->findChild<QLineEdit *>(QStringLiteral("lookName"));
    LESSON_STEP(name != nullptr && name->isVisible(), "the Look Editor's Name");
    qInfo().noquote() << "[2.2] Look Editor name:" << name->text()
                      << "| used by:" << view->findChild<QLabel *>(QStringLiteral("lookEditorUsedBy"))->text();
    LESSON_STEP(ui(QStringLiteral("duplicate"), { mark(name, 1),
                   mark(view->findChild<QLabel *>(QStringLiteral("lookEditorUsedBy")), 2) }), "duplicate shot");
    name->setFocus();
    name->selectAll();
    QTest::keyClicks(name, QStringLiteral("Chorus Colour"));
    QTest::keyClick(name, Qt::Key_Return);
    settle(100);
    LESSON_STEP(copy->name() == QStringLiteral("Chorus Colour"), copy->name());
    // Into a folder of the song's own: Move to folder → New folder….
    answerNextInputDialog(QStringLiteral("01-Everybody Scream"));
    LESSON_STEP(libraryMenu(view, "Chorus Colour", { QStringLiteral("Move to Folder"), QStringLiteral("New Folder…") }),
                "Move to folder");
    settle(100);
    qInfo().noquote() << "[2.2] Chorus Colour path:" << copy->path();
    LESSON_STEP(copy->path().contains(QStringLiteral("01-Everybody Scream")), copy->path());
    {
        QTreeWidgetItem *row = libraryRow(view->library(), "Chorus Colour");
        QStringList where;
        for (QTreeWidgetItem *p = row; p != nullptr; p = p->parent())
            where.prepend(p->text(0));
        qInfo().noquote() << "[2.2] in the Library:" << where.join(" → ");
        LESSON_STEP(where.contains(QStringLiteral("01-Everybody Scream")), where.join(" → "));
        if (!shots.isEmpty())
        {
            QTreeWidget *lib = view->library();
            QTreeWidgetItem *shown = showLibraryRow(lib, "Chorus Colour");
            LESSON_STEP(ui(QStringLiteral("song-folder"),
                           { markRect(lib->viewport(), lib->visualItemRect(shown->parent()) | lib->visualItemRect(shown),
                                      app, 1) }), "folder shot");
        }
    }

    // Part C: on the chorus: the steps, and the cyc (a grey row: it
    // becomes the chorus's own).
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.2")), "select 1.0.2");
    settle(100);
    {
        const QString said = dropPaletteOnRow(doc, view, "Steps", "Chorus Colour");
        qInfo().noquote() << "[2.2] Chorus Colour on Steps:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("Chorus Colour → layer Steps in 1.0.2 Chorus")), said);
    }
    {
        const QString said = dropPaletteOnRow(doc, view, "⤳ TrussC-RGB", "Chorus Colour");
        qInfo().noquote() << "[2.2] Chorus Colour on the grey cyc:" << said << "| rows" << view->cueLayerItems().join(" | ");
        LESSON_STEP(said.startsWith(QStringLiteral("Chorus Colour → ")), said);
    }
    settle(200);
    LESSON_STEP(cueRow(view, "TrussC-RGB") != nullptr, view->cueLayerItems().join(" | "));
    LESSON_STEP(waitUntil([doc]() { return sends(doc, "SR Truss Cyc 1") == QByteArray("\xff\x00\xff", 3)
                                           && sends(doc, "US Step 1") == QByteArray("\xff\x00\xff", 3); }),
                QString::fromLatin1(sends(doc, "SR Truss Cyc 1").toHex(' ')));
    {
        QStringList uses;
        for (const PaletteOps::Use &u : ops->usage(copy->id()))
            uses << u.label;
        qInfo().noquote() << "[2.2] Chorus Colour used by:" << uses.join(" | ");
    }
    if (!shots.isEmpty())
    {
        layOutForShot(view);
        QListWidget *rows = cueRows(view);
        LESSON_STEP(ui(QStringLiteral("chorus-colour"),
                       { markRect(rows->viewport(), rows->visualItemRect(cueRow(view, "Steps"))
                                                    | rows->visualItemRect(cueRow(view, "TrussC-RGB")), app, 1) }),
                    "chorus shot");
    }
    rig(QStringLiteral("rig-chorus-pink"));

    // Part D: "less pink". The Steps' ✎ opens Chorus Colour in the Look
    // Editor; a colour picked there changes it everywhere.
    LESSON_STEP(clickCueRow(view, "Steps"), "click Steps");
    QToolButton *edit = editButton(view, KeyColour);
    LESSON_STEP(edit != nullptr, "no ✎ on Colour");
    edit->click();
    settle(100);
    QLabel *used = view->findChild<QLabel *>(QStringLiteral("lookEditorUsedBy"));
    LESSON_STEP(used != nullptr && used->isVisible(), "no Used by line");
    qInfo().noquote() << "[2.2] Look Editor:" << view->findChild<QLineEdit *>(QStringLiteral("lookName"))->text()
                      << "| used by:" << used->text();
    QColorDialog *colour = view->findChild<QColorDialog *>(QStringLiteral("lookColor"));
    LESSON_STEP(colour != nullptr && colour->isVisible(), "no colour picker");
    {
        // Basic colors: the violet, third row, second column -- a click on
        // the swatch grid (Qt's QColorWell, 8 columns of 6).
        QWidget *well = nullptr;
        for (QWidget *w : colour->findChildren<QWidget *>())
        {
            // Qt 6.12 names it QColorWell; Qt 6.9 shows only its base,
            // QtPrivate::QWellArray. The basic colours are the tall one
            // (6 rows; the custom colours are 2).
            const QLatin1String kind(w->metaObject()->className());
            if ((kind.endsWith(QLatin1String("QColorWell")) || kind.endsWith(QLatin1String("QWellArray")))
                && (well == nullptr || w->height() > well->height()))
                well = w;
        }
        if (well == nullptr && colour->screen() != nullptr && colour->screen()->geometry().height() < 480)
        {
            /* Qt's QColorDialog leaves the swatch grids out on a screen under
               480 px high: offscreen at QT_SCALE_FACTOR=2 (400x400). The
               swatch's colour, set as its click would. */
            colour->setCurrentColor(QColor(0xaa, 0x00, 0xff));
            settle(200);
        }
        else
        {
            if (well == nullptr)
            {
                QStringList kinds;
                for (QWidget *w : colour->findChildren<QWidget *>())
                    kinds << QStringLiteral("%1/%2 %3x%4").arg(QLatin1String(w->metaObject()->className()), w->objectName())
                                 .arg(w->width()).arg(w->height());
                qWarning().noquote() << "[2.2] colour dialog children:" << kinds.join(", ");
            }
            LESSON_STEP(well != nullptr, "no Basic colors grid");
            const QPoint cell(well->width() * 3 / 16, well->height() * 5 / 12);     // column 2, row 3
            QTest::mouseClick(well, Qt::LeftButton, Qt::NoModifier, cell);
            settle(200);
        }
        qInfo().noquote() << "[2.2] swatch picked:" << colour->currentColor().name();
        LESSON_STEP(colour->currentColor() == QColor(0xaa, 0x00, 0xff), colour->currentColor().name());
    }
    qInfo().noquote() << "[2.2] after the pick: name" << copy->name() << "| value" << copy->values()
                      << "| Look Editor name" << view->findChild<QLineEdit *>(QStringLiteral("lookName"))->text();
    LESSON_STEP(waitUntil([doc]() { return sends(doc, "US Step 1") == QByteArray("\xaa\x00\xff", 3)
                                           && sends(doc, "SR Truss Cyc 1") == QByteArray("\xaa\x00\xff", 3); }),
                QString::fromLatin1(sends(doc, "US Step 1").toHex(' ')));
    LESSON_STEP(alsoChanged(view, "Also changed 2 other cues", { "1.0.2.5 Flash", "1.0.3 Scream" }), answerOf(view)->text());
    LESSON_STEP(ui(QStringLiteral("look-editor"), { mark(used, 1), mark(colour, 2),
                                                    markWords(answerOf(view), app, 3, HelpShots::Right) }),
                "Look Editor shot");
    // Magenta itself is as it was.
    LESSON_STEP(magenta->name() == QStringLiteral("Magenta"), magenta->name());
    rig(QStringLiteral("rig-chorus-violet"));
    // The scream, tracking the cyc from the chorus, shows it too.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.3")), "select 1.0.3");
    LESSON_STEP(waitUntil([doc]() { return sends(doc, "SR Truss Cyc 1") == QByteArray("\xaa\x00\xff", 3); }),
                QString::fromLatin1(sends(doc, "SR Truss Cyc 1").toHex(' ')));
    // ↩ Back closes the Look Editor.
    if (QToolButton *back = view->findChild<QToolButton *>(QStringLiteral("lookBack")))
        back->click();
    else if (QPushButton *back = view->findChild<QPushButton *>(QStringLiteral("lookBack")))
        back->click();
    settle(100);
    qInfo().noquote() << "[2.2] describe:" << describe(doc).join(" || ");
    return true;
}

/* Lesson 2.3, parts of a group: the bridge, call and response. A Block
   cue 1.0.5 Bridge; a group set "Truss Sides" (Trusses SR + Trusses SL),
   one layer, Blue; split, SR in Amber; the Steps dim with a child layer
   "US in Steps" picked out in White. */
static bool lessonTwoThreeByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    App *app = qobject_cast<App *>(view->window());
    auto ui = [view, app, &shots](const QString &name, const QList<HelpShots::Callout> &marks) {
        if (shots.isEmpty() || app == nullptr)
            return true;
        HelpShots::Frame f = showTreeFrame(app, view);
        f.callouts = marks;
        return shoot(f, shots, name);
    };
    auto rig = [view, &shots](const QString &name) {
        if (shots.isEmpty())
            return;
        const quint32 cue = view->currentCueId();
        rigShot(view, cue, shots + QLatin1Char('/') + name + QStringLiteral(".png"));
        closeRig();
        view->selectNode(cue);
        settle();
    };

    // The bridge: after the Solo, a Block cue.
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.4")), "select 1.0.4");
    settle(50);
    LESSON_STEP(newCueNamed(view, "Bridge"), "new cue Bridge");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.5", st->cue(view->currentCueId())->number);
    // A new cue now takes the fades of the one before; this lesson's shipped file
    // was made before that, with the Bridge at no fade (regenerate with COURSE_BUILD=1).
    {
        Cue bridgeCue = *st->cue(view->currentCueId());
        bridgeCue.fadeIn = bridgeCue.fadeOut = 0;
        LESSON_STEP(st->setCue(bridgeCue), "Bridge at no fade");
    }
    LESSON_STEP(setCueMode(view, "Block"), "Mode Block");
    const quint32 bridge = view->currentCueId();

    // Part A: a group set, Truss Sides = Trusses SR + Trusses SL.
    {
        QTreeWidget *lib = view->library();
        QTreeWidgetItem *sr = showLibraryRow(lib, "Trusses SR");
        QTreeWidgetItem *sl = libraryRow(lib, "Trusses SL");
        LESSON_STEP(sr != nullptr && sl != nullptr, "no Trusses SR / SL");
        sr->setSelected(true);
        sl->setSelected(true);
        /* The lesson, and its show files, are for 0.6, where this is Make Set…;
           0.7 plays such a set and makes no new ones by hand. The lesson moves
           to a fixture group with the 0.7 release. */
        LESSON_STEP(st->addGroupSet(QStringLiteral("Truss Sides"),
                                    { sr->data(0, ShowTreeView::IdRole).toUInt(),
                                      sl->data(0, ShowTreeView::IdRole).toUInt() }) != ShowTree::invalidId(),
                    "make the set");
        settle(200);
        QTreeWidgetItem *set = libraryRow(lib, "Truss Sides");
        qInfo().noquote() << "[2.3] the set in the Library:" << (set ? set->text(0) : QString("none"));
        LESSON_STEP(set != nullptr, "no Truss Sides in the Library");
        if (!shots.isEmpty())
        {
            QTreeWidgetItem *shown = showLibraryRow(lib, "Truss Sides");
            LESSON_STEP(ui(QStringLiteral("group-set"),
                           { markRect(lib->viewport(), lib->visualItemRect(shown), app, 1) }), "set shot");
        }
    }
    quint32 setId = ShowTree::invalidId();
    for (const ShowTree::GroupSet &gs : st->groupSets())
        if (gs.name == QStringLiteral("Truss Sides"))
            setId = gs.id;
    LESSON_STEP(setId != ShowTree::invalidId(), "no set");
    LESSON_STEP(view->selectNode(bridge), "select the bridge");
    settle(50);
    {
        const QString said = dropOnPage(view, idsMime(ShowTreeView::setMimeType(), { setId }));
        qInfo().noquote() << "[2.3] drop the set:" << said << "| rows" << view->cueLayerItems().join(" | ");
        LESSON_STEP(said.startsWith(QStringLiteral("one layer on Truss Sides in 1.0.5 Bridge")), said);
    }
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnRow(doc, view, "Truss Sides", pal);
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer Truss Sides in 1.0.5 Bridge").arg(pal)), said);
    }
    LESSON_STEP(waitUntil([doc]() { return sends(doc, "SR Truss Wash 1") == QByteArray("\x00\x00\xff", 3)
                                           && sends(doc, "SL Truss Wash 1") == QByteArray("\x00\x00\xff", 3); }),
                QString::fromLatin1(sends(doc, "SR Truss Wash 1").toHex(' ') + " / " + sends(doc, "SL Truss Wash 1").toHex(' ')));
    rig(QStringLiteral("rig-bridge-sides"));

    // Part B: call and response -- the SR side apart. A set stays one
    // layer (it can't be split: the set is what the layer is), so SR gets
    // a child layer of its own: right-click → Add child layer → Trusses SR.
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    // Split is there, greyed: the set is one layer.
    LESSON_STEP(!treeMenu(view, treeLayer(view, "1.0.5", "Truss Sides"), { QStringLiteral("Split Layer (One per Group)") }),
                "Split isn't greyed on a set's layer");
    LESSON_STEP(treeMenu(view, treeLayer(view, "1.0.5", "Truss Sides"),
                         { QStringLiteral("Add Child Layer"), QStringLiteral("Trusses SR") }), "Add child layer → Trusses SR");
    settle(100);
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    LESSON_STEP(view->selectNode(bridge), "select the bridge");
    settle(50);
    qInfo().noquote() << "[2.3] after the SR child:" << view->cueLayerItems().join(" | ") << "| hint" << hintOf(view)->text();
    {
        QTreeWidgetItem *child = treeLayer(view, "1.0.5", "Trusses SR");
        LESSON_STEP(child != nullptr && child->parent() == treeLayer(view, "1.0.5", "Truss Sides"),
                    "Trusses SR isn't under Truss Sides");
    }
    {
        const QString said = dropPaletteOnRow(doc, view, "Trusses SR", "Amber");
        qInfo().noquote() << "[2.3] Amber on the child:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("Amber → layer Trusses SR in 1.0.5 Bridge")), said);
    }
    LESSON_STEP(waitUntil([doc]() { return sends(doc, "SR Truss Wash 1") == QByteArray("\xff\xb0\x00", 3)
                                           && sends(doc, "SL Truss Wash 1") == QByteArray("\x00\x00\xff", 3); }),
                QString::fromLatin1(sends(doc, "SR Truss Wash 1").toHex(' ') + " / " + sends(doc, "SL Truss Wash 1").toHex(' ')));
    rig(QStringLiteral("rig-bridge-split"));

    // Part C: the steps dim, the top row picked out -- a child layer.
    {
        const QString said = dropGroupOnPage(doc, view, "Steps");
        LESSON_STEP(said == QStringLiteral("a new layer on Steps in 1.0.5 Bridge"), said);
    }
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("25%") })
    {
        const QString said = dropPaletteOnRow(doc, view, "Steps", pal);
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer Steps in 1.0.5 Bridge").arg(pal)), said);
    }
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    {
        // ⇧ held as US is dropped on the Steps row: a child layer.
        QListWidgetItem *row = cueRow(view, "Steps");
        LESSON_STEP(row != nullptr, view->cueLayerItems().join(" | "));
        QListWidget *rows = cueRows(view);
        const QString said = dragAndDrop(rows->viewport(), rows->visualItemRect(row).center(),
                                         idsMime(FixtureGroupSource::fixtureGroupMimeType(), { groupNamed(doc, "US")->id() }),
                                         hintOf(view), Qt::ShiftModifier);
        qInfo().noquote() << "[2.3] ⇧-drop US on Steps:" << said;
        LESSON_STEP(said == QStringLiteral("a child layer on US under Steps in 1.0.5 Bridge: it sets only what it sets"), said);
    }
    settle(100);
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    LESSON_STEP(view->selectNode(bridge), "select the bridge");
    settle(50);
    qInfo().noquote() << "[2.3] after the child:" << view->cueLayerItems().join(" | ");
    {
        QTreeWidgetItem *child = treeLayer(view, "1.0.5", "US");
        QTreeWidgetItem *parent = treeLayer(view, "1.0.5", "Steps");
        qInfo().noquote() << "[2.3] child row:" << (child ? child->text(0) : QString("none"))
                          << "| under" << (child && child->parent() ? child->parent()->text(0) : QString());
        LESSON_STEP(child != nullptr && child->parent() == parent, "the child isn't under Steps");
    }
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnRow(doc, view, "US", pal);
        qInfo().noquote() << "[2.3] on the child:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer US in 1.0.5 Bridge").arg(pal)), said);
    }
    LESSON_STEP(waitUntil([doc]() { return sends(doc, "US Step 1") == QByteArray("\xff\xff\xff", 3)
                                           && uchar(sends(doc, "CS Step 1").at(2)) > 40
                                           && uchar(sends(doc, "CS Step 1").at(2)) < 90
                                           && uchar(sends(doc, "CS Step 1").at(0)) == 0; }),
                QString::fromLatin1(sends(doc, "US Step 1").toHex(' ') + " / " + sends(doc, "CS Step 1").toHex(' ')));
    rig(QStringLiteral("rig-bridge"));
    qInfo().noquote() << "[2.3] describe:" << describe(doc).join(" || ");
    if (!shots.isEmpty())
    {
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            (*it)->setExpanded(true);
        LESSON_STEP(view->selectNode(bridge), "select the bridge");
        settle(100);
        layOutForShot(view);
        QTreeWidget *t = view->tree();
        t->scrollToItem(treeLayer(view, "1.0.5", "US"));
        settle(50);
        LESSON_STEP(ui(QStringLiteral("bridge-layers"),
                       { markRect(t->viewport(), t->visualItemRect(treeLayer(view, "1.0.5", "Truss Sides")), app, 1),
                         markRect(t->viewport(), t->visualItemRect(treeLayer(view, "1.0.5", "Trusses SR")), app, 2),
                         markRect(t->viewport(), t->visualItemRect(treeLayer(view, "1.0.5", "US")), app, 3) }),
                    "bridge shot");
    }
    return true;
}

/* Lesson 2.4, effects: the dance break. A Block cue 1.0.6 Dance Break:
   the steps in Chorus Colour with a sparkle of their own in white; the
   step tops dim blue and the truss washes blue; then one colour chase
   dropped on the cue, across the stage. */
static bool lessonTwoFourByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    App *app = qobject_cast<App *>(view->window());
    auto ui = [view, app, &shots](const QString &name, const QList<HelpShots::Callout> &marks) {
        if (shots.isEmpty() || app == nullptr)
            return true;
        HelpShots::Frame f = showTreeFrame(app, view);
        f.callouts = marks;
        return shoot(f, shots, name);
    };
    auto rig = [view, &shots](const QString &name) {
        if (shots.isEmpty())
            return;
        const quint32 cue = view->currentCueId();
        rigShot(view, cue, shots + QLatin1Char('/') + name + QStringLiteral(".png"));
        closeRig();
        view->selectNode(cue);
        settle();
    };
    // How many different frames @a fx sends over 1.5 s (it moves: more than one).
    auto frames = [doc](const QString &fx) {
        QSet<QByteArray> seen;
        for (int i = 0; i < 30; ++i)
        {
            seen.insert(sends(doc, fx, 48));
            QTest::qWait(50);
        }
        return int(seen.count());
    };
    // A moving effect shows more than two different frames. It comes up with
    // its cue (effect fades), and a loaded runner delivers the first frames
    // late, so wait for the movement (up to 10 s) rather than count a fixed
    // 1.5 s; the still checks above keep the fixed window. All of @a fixtures,
    // whole: with no output and no live view an effect rests at 5 ticks a
    // second (EffectScriptRunner::idleNow()), and at that rate a Sparkle can
    // leave any 16 of its 768 pixels alone for over 10 s (measured: 13 s), but
    // not all of them. @a said: what was seen, for the FAIL line.
    auto moves = [doc](const QStringList &fixtures, QString &said) {
        QSet<QByteArray> seen;
        QByteArray last;
        QElapsedTimer t;
        t.start();
        while (seen.count() <= 2 && t.elapsed() < 10000)
        {
            last.clear();
            for (const QString &fx : fixtures)
                last += sends(doc, fx, -1);
            seen.insert(last);
            QTest::qWait(50);
        }
        said = QStringLiteral("%1 different frames of %2 bytes in %3 ms, the last starting %4")
               .arg(seen.count()).arg(last.size()).arg(t.elapsed()).arg(QString::fromLatin1(last.left(48).toHex(' ')));
        return seen.count() > 2;
    };
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.5")), "select 1.0.5");
    settle(50);
    LESSON_STEP(newCueNamed(view, "Dance Break"), "new cue Dance Break");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.6", st->cue(view->currentCueId())->number);
    LESSON_STEP(setCueMode(view, "Block"), "Mode Block");
    const quint32 cue = view->currentCueId();
    for (const QStringList &l : { QStringList{ "Steps", "Chorus Colour", "Full" }, QStringList{ "StepTops", "Blue", "25%" },
                                  QStringList{ "TrussW-RGB", "Blue", "Full" } })
    {
        const QString said = dropGroupOnPage(doc, view, l.at(0));
        LESSON_STEP(said == QStringLiteral("a new layer on %1 in 1.0.6 Dance Break").arg(l.at(0)), said);
        for (int i = 1; i < 3; ++i)
        {
            const QString s2 = dropPaletteOnRow(doc, view, l.at(0), l.at(i));
            LESSON_STEP(s2.startsWith(QStringLiteral("%1 → layer %2 in 1.0.6 Dance Break").arg(l.at(i), l.at(0))), s2);
        }
    }
    LESSON_STEP(frames("US Step 1") == 1, "the steps move before any effect");
    rig(QStringLiteral("rig-dance-still"));

    // Part A: the steps sparkle -- an effect palette of the song's own.
    QLCPalette *sparkle = newEffectPalette(doc, view, "01-Everybody Scream", "Sparkle", "Step Sparkle",
                                           shots, QStringLiteral("effect-picker"), { "Steps" });
    LESSON_STEP(sparkle != nullptr, QStringLiteral("the sparkle palette -- %1").arg(s_effectWhy));
    LESSON_STEP(view->selectNode(cue), "select the dance break");
    settle(50);
    {
        const QString said = dropPaletteOnRow(doc, view, "Steps", "Step Sparkle");
        qInfo().noquote() << "[2.4] sparkle on the steps:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("Step Sparkle → layer Steps in 1.0.6 Dance Break")), said);
    }
    {
        QStringList steps;
        for (const char *where : { "US", "CS", "DS" })
            for (int i = 1; i <= 4; ++i)
                steps << QStringLiteral("%1 Step %2").arg(QLatin1String(where)).arg(i);
        QString said;
        const bool moving = moves(steps, said);
        qInfo().noquote() << "[2.4] the steps with the sparkle:" << said;
        LESSON_STEP(moving, QStringLiteral("the sparkle doesn't move: ") + said);
    }
    // Its own colour: white glints in the chorus colour. (↩ Back first: the
    // Look Editor closes, and the layer's rows have the room.)
    if (QToolButton *back = view->findChild<QToolButton *>(QStringLiteral("lookBack")))
        back->click();
    else if (QPushButton *back = view->findChild<QPushButton *>(QStringLiteral("lookBack")))
        back->click();
    settle(100);
    LESSON_STEP(clickCueRow(view, "Steps"), "click Steps");
    const QString key = st->keyForPalette(sparkle->id());
    qInfo().noquote() << "[2.4] sparkle key" << key << "| row" << rowText(view, key);
    LESSON_STEP(rowMenu(view, key, "Its Own Colour / Dimmer", "White"), "Its own colour → White");
    settle(100);
    qInfo().noquote() << "[2.4] after own colour:" << rowText(view, key);
    LESSON_STEP(rowText(view, key).startsWith(QStringLiteral("Step Sparkle in White")), rowText(view, key));
    {
        QLabel *row = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(key));
        for (QWidget *w = row; w != nullptr; w = w->parentWidget())
            if (QScrollArea *area = qobject_cast<QScrollArea *>(w))
            {
                area->ensureWidgetVisible(row, 0, 30);
                break;
            }
        settle(50);
    }
    LESSON_STEP(ui(QStringLiteral("sparkle-row"), { mark(stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(key)), 1),
                                                   mark(moreButton(view, key), 2) }), "sparkle shot");
    {
        // Somewhere along the steps, a white pixel now and then.
        bool white = false;
        // Up to 10 s: the glints come with the effect's fade-in, and a loaded
        // machine starts it late. Stops at the first one.
        for (int i = 0; i < 200 && !white; ++i)
        {
            for (const char *fx : { "US Step 1", "CS Step 2", "DS Step 3" })
            {
                const QByteArray v = sends(doc, fx, 192);
                for (int px = 0; px + 2 < v.size(); px += 3)
                    if (uchar(v.at(px)) > 200 && uchar(v.at(px + 1)) > 200 && uchar(v.at(px + 2)) > 200)
                        white = true;
            }
            QTest::qWait(50);
        }
        qInfo() << "[2.4] a white glint seen:" << white << sends(doc, "US Step 1", 12).toHex(' ');
        LESSON_STEP(white, "no white glint on the steps");
    }
    LESSON_STEP(view->selectNode(cue), "select the dance break");
    rig(QStringLiteral("rig-dance-sparkle"));

    // Part B: the truss washes, a wave of their blue (Rainbow: with one
    // colour in the look it sweeps that colour across the heads).
    QLCPalette *wave = newEffectPalette(doc, view, "01-Everybody Scream", "Rainbow", "Truss Wave",
                                        QString(), QString(), { "TrussW-RGB" });
    LESSON_STEP(wave != nullptr, QStringLiteral("the wave palette -- %1").arg(s_effectWhy));
    LESSON_STEP(view->selectNode(cue), "select the dance break");
    settle(50);
    {
        const QString said = dropPaletteOnRow(doc, view, "TrussW-RGB", "Truss Wave");
        qInfo().noquote() << "[2.4] wave on the washes:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("Truss Wave → layer TrussW-RGB in 1.0.6 Dance Break")), said);
    }
    {
        QString said;
        const bool moving = moves({ QStringLiteral("SR Truss Wash 1") }, said);
        qInfo().noquote() << "[2.4] the wash with the wave:" << said;
        LESSON_STEP(moving, QStringLiteral("the wave doesn't move the washes: ") + said);
    }
    // Eye candy, not faces: the step tops stay dim and still.
    LESSON_STEP(frames("US Step 1 Top SR") == 1, "the step tops move");
    LESSON_STEP(view->selectNode(cue), "select the dance break");
    rig(QStringLiteral("rig-dance-break"));
    qInfo().noquote() << "[2.4] describe:" << describe(doc).join(" || ") << "|| looks" << cueLooks(doc).join(" || ");
    return true;
}

/* Lesson 2.5, moving lights and lines: the button. 1.0.7 Fan (Block): the
   truss spots and the upstage beams, one layer, White, Full, aimed at the
   Riser Line -- a fan along it; 1.0.8 Button: the same beams crossed
   (Spread -5) and Red, with a 1 s fade, so they sweep. */
static bool lessonTwoFiveByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    App *app = qobject_cast<App *>(view->window());
    auto ui = [view, app, &shots](const QString &name, const QList<HelpShots::Callout> &marks) {
        if (shots.isEmpty() || app == nullptr)
            return true;
        HelpShots::Frame f = showTreeFrame(app, view);
        f.callouts = marks;
        return shoot(f, shots, name);
    };
    auto rig = [view, &shots](const QString &name) {
        if (shots.isEmpty())
            return;
        const quint32 cue = view->currentCueId();
        rigShot(view, cue, shots + QLatin1Char('/') + name + QStringLiteral(".png"));
        closeRig();
        view->selectNode(cue);
        settle();
    };
    auto pans = [doc]() {
        QStringList out;
        for (const char *fx : { "SR Truss Spot 1", "SR Truss Spot 2", "SL Truss Spot 2", "SL Truss Spot 1" })
        {
            const QPair<int, int> pt = panTilt(doc, fx);
            out << QStringLiteral("%1=%2/%3").arg(fx).arg(pt.first).arg(pt.second);
        }
        return out.join(" ");
    };
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == QLatin1String("SR Truss Spot 1") || fx->name() == QLatin1String("UST 1"))
        {
            QStringList n;
            for (quint32 c = 0; c < fx->channels(); ++c)
                n << fx->channel(c)->name();
            qInfo().noquote() << "[2.5]" << fx->name() << "heads" << fx->heads() << "channels:" << n.join(", ");
        }

    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.6")), "select 1.0.6");
    settle(50);
    LESSON_STEP(newCueNamed(view, "Fan"), "new cue Fan");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.7", st->cue(view->currentCueId())->number);
    LESSON_STEP(setCueMode(view, "Block"), "Mode Block");
    const quint32 fan = view->currentCueId();
    {
        const QString said = dropGroupOnPage(doc, view, "Truss-Spots");
        LESSON_STEP(said == QStringLiteral("a new layer on Truss-Spots in 1.0.7 Fan"), said);
    }
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
    {
        const QString said = dropPaletteOnRow(doc, view, "Truss-Spots", pal);
        LESSON_STEP(said.startsWith(QStringLiteral("%1 → layer Truss-Spots in 1.0.7 Fan").arg(pal)), said);
    }
    settle(300);
    qInfo().noquote() << "[2.5] before the aim:" << pans();
    rig(QStringLiteral("rig-fan-unaimed"));
    {
        const QString said = dropTargetOnRow(doc, view, "Truss-Spots", "Riser Line");
        qInfo().noquote() << "[2.5] Riser Line:" << said;
        LESSON_STEP(said.startsWith(QStringLiteral("Aim at Riser Line → layer Truss-Spots in 1.0.7 Fan")), said);
    }
    settle(400);
    const QString fanPans = pans();
    qInfo().noquote() << "[2.5] fanned:" << fanPans;
    // A Look Editor left open by the drop would hide the layer's own page.
    if (QToolButton *back = view->findChild<QToolButton *>(QStringLiteral("lookBack")))
        if (back->isVisible())
            back->click();
    LESSON_STEP(clickCueRow(view, "Truss-Spots"), "click the layer");
    qInfo().noquote() << "[2.5] rows: Position" << rowText(view, KeyPosition) << "| Spread" << rowText(view, KeySpread)
                      << "| Grouping" << rowText(view, KeyGrouping) << "| Cross" << rowText(view, KeyCross)
                      << "| strip" << (view->findChild<QWidget *>("stLineStrip") != nullptr)
                      << "| plan" << (view->findChild<QWidget *>("stLinePlan") != nullptr);
    if (!shots.isEmpty())
    {
        fullPage(view);
        QWidget *strip = view->findChild<QWidget *>(QStringLiteral("stLineStrip"));
        QWidget *plan = view->findChild<QWidget *>(QStringLiteral("stLinePlan"));
        QLabel *spread = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(KeySpread));
        // The page at its top-left: Position and Spread's rows, the strip and
        // the plan all on show, with the label column.
        for (QWidget *w = spread; w != nullptr; w = w->parentWidget())
            if (QScrollArea *area = qobject_cast<QScrollArea *>(w))
            {
                area->verticalScrollBar()->setValue(0);
                area->horizontalScrollBar()->setValue(0);
                break;
            }
        settle(100);
        QList<HelpShots::Callout> marks;
        marks << mark(stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(KeyPosition)), 1) << mark(spread, 2);
        if (strip != nullptr && strip->isVisible())
            marks << mark(strip, 3);
        if (plan != nullptr && plan->isVisible())
            marks << mark(plan, 4, HelpShots::Above);
        LESSON_STEP(ui(QStringLiteral("line-layer"), marks), "line shot");
    }
    const int ringWhite = channelValue(doc, "SR Truss Spot 1", "Circle Color");
    const int wheelWhite = channelValue(doc, "SR Truss Spot 1", "Color wheel");
    LESSON_STEP(view->selectNode(fan), "select the fan");
    rig(QStringLiteral("rig-fan"));

    // The preset: the spots turn to the line in the dark, in the cue before
    // the Fan (a Block cue starts from nothing, so the Pose can't carry it).
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.6")), "select 1.0.6");
    settle(50);
    {
        const QString said = dropGroupOnPage(doc, view, "Truss-Spots");
        LESSON_STEP(said == QStringLiteral("a new layer on Truss-Spots in 1.0.6 Dance Break"), said);
    }
    {
        const QString said = dropPaletteOnRow(doc, view, "Truss-Spots", "Out");
        LESSON_STEP(said.startsWith(QStringLiteral("Out → layer Truss-Spots in 1.0.6 Dance Break")), said);
    }
    {
        const QString said = dropTargetOnRow(doc, view, "Truss-Spots", "Riser Line");
        LESSON_STEP(said.startsWith(QStringLiteral("Aim at Riser Line → layer Truss-Spots in 1.0.6 Dance Break")), said);
    }
    settle(300);
    if (QToolButton *back = view->findChild<QToolButton *>(QStringLiteral("lookBack")))
        if (back->isVisible())
            back->click();
    LESSON_STEP(view->selectNode(fan), "select the fan again");
    settle(50);

    // 1.0.8 Button: crossed and red, a 1 s fade.
    LESSON_STEP(newCueNamed(view, "Button"), "new cue Button");
    LESSON_STEP(st->cue(view->currentCueId())->number == "1.0.8", st->cue(view->currentCueId())->number);
    const quint32 button = view->currentCueId();
    qInfo().noquote() << "[2.5] button rows:" << view->cueLayerItems().join(" | ");
    LESSON_STEP(clickCueRow(view, "⤳ Truss-Spots"), "click the grey layer");
    qInfo().noquote() << "[2.5] grey Spread:" << rowText(view, KeySpread);
    LESSON_STEP(rowMenu(view, KeySpread, "-5"), "Spread -5");
    settle(200);
    qInfo().noquote() << "[2.5] after -5: kind" << int(view->currentKind()) << "| Spread" << rowText(view, KeySpread);
    LESSON_STEP(!answerOf(view)->text().contains("Also changed"), answerOf(view)->text());
    if (!shots.isEmpty())
    {
        // The plan at Spread -5: each beam's line to its point, crossing.
        QWidget *plan = view->findChild<QWidget *>(QStringLiteral("stLinePlan"));
        QLabel *spread = stFind<QLabel>(view, QStringLiteral("stRow:%1").arg(KeySpread));
        for (QWidget *w = spread; w != nullptr; w = w->parentWidget())
            if (QScrollArea *area = qobject_cast<QScrollArea *>(w))
            {
                area->ensureWidgetVisible(plan != nullptr ? plan : spread, 0, 10);
                break;
            }
        settle(100);
        QList<HelpShots::Callout> marks;
        if (plan != nullptr && plan->isVisible())
            marks << mark(plan, 1, HelpShots::Above);
        LESSON_STEP(ui(QStringLiteral("line-cross"), marks), "cross shot");
    }
    LESSON_STEP(view->selectNode(button), "select the button");
    settle(50);
    {
        const QString said = dropPaletteOnRow(doc, view, "Truss-Spots", "Red");
        qInfo().noquote() << "[2.5] Red:" << said << "| rows" << view->cueLayerItems().join(" | ");
        LESSON_STEP(said.startsWith(QStringLiteral("Red → layer Truss-Spots in 1.0.8 Button")), said);
    }
    // The new fade time replays the cue by itself once it settles: back to the
    // Fan, then in again. Read the beams when that is over, not during it.
    QSignalSpy replayed(st, &ShowTreeController::replayed);
    LESSON_STEP(typeSeconds(view->m_cueFadeIn, "1"), "type the button's fade in");
    LESSON_STEP(waitUntil([&replayed, st]() { return !replayed.isEmpty() && !st->isReplaying(); }),
                "the new fade time didn't replay the cue");
    LESSON_STEP(waitUntil([&pans, &fanPans]() { return pans() != fanPans; }), "the beams didn't move");
    const QString crossPans = pans();
    qInfo().noquote() << "[2.5] crossed:" << crossPans << "| fade" << st->cue(button)->fadeIn;
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == QLatin1String("SR Truss Spot 1") || fx->name() == QLatin1String("UST 1"))
            qInfo().noquote() << "[2.5]" << fx->name() << "sends" << sends(doc, fx->name(), int(fx->channels())).toHex(' ');
    // Red on the spots: their colour wheel and ring each take the slot
    // nearest; the beams mix it.
    LESSON_STEP(waitUntil([doc, ringWhite, wheelWhite]() {
                    return channelValue(doc, "SR Truss Spot 1", "Circle Color") != ringWhite
                           && channelValue(doc, "SR Truss Spot 1", "Color wheel") != wheelWhite; }),
                QStringLiteral("ring %1 wheel %2").arg(channelValue(doc, "SR Truss Spot 1", "Circle Color"))
                    .arg(channelValue(doc, "SR Truss Spot 1", "Color wheel")));
    qInfo() << "[2.5] ring white" << ringWhite << "red" << channelValue(doc, "SR Truss Spot 1", "Circle Color")
            << "| wheel white" << wheelWhite << "red" << channelValue(doc, "SR Truss Spot 1", "Color wheel");
    rig(QStringLiteral("rig-button"));
    qInfo().noquote() << "[2.5] describe:" << describe(doc).join(" || ");
    return true;
}

/* Lesson 2.6, busking with Hits: three hits ready for a vamp -- Red Stab
   (TrussW-RGB Red, Full), Glow (Lanterns Amber, Full), Faces (AT-W-ALL
   White, Full, aimed at Center); Make VC page; then, live, one fired from
   its button over the running verse and let go again. */
static bool lessonTwoSixByMouse(App *app, Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    auto ui = [view, app, &shots](const QString &name, const QList<HelpShots::Callout> &marks) {
        if (shots.isEmpty() || app == nullptr)
            return true;
        HelpShots::Frame f = showTreeFrame(app, view);
        f.callouts = marks;
        return shoot(f, shots, name);
    };

    struct Hit { QString name; QStringList layer; };
    const QList<Hit> hits = {
        { "Red Stab", { "TrussW-RGB", "Red", "Full" } },
        { "Glow", { "Lanterns", "Amber", "Full" } },
        { "Faces", { "AT-W-ALL", "White", "Full" } },
    };
    for (const Hit &h : hits)
    {
        // Right-click the production (or a hit) → + Hit.
        QTreeWidgetItem *at = treeCue(view, "1.0.0");
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            if ((*it)->text(0) == QStringLiteral("Spring Show"))
                at = *it;
        LESSON_STEP(treeMenu(view, at, { QStringLiteral("+ Hit") }), "+ Hit");
        settle(100);
        const Cue *c = st->cue(view->currentCueId());
        qInfo().noquote() << "[2.6] new hit:" << (c ? c->name : QString("none")) << "| kind" << int(view->currentKind())
                          << "| hint" << hintOf(view)->text();
        QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
        LESSON_STEP(box != nullptr && box->isVisible(), "no Name box on the hit");
        box->setText(h.name);
        QTest::keyClick(box, Qt::Key_Return);
        settle(100);
        LESSON_STEP(st->cue(view->currentCueId())->name == h.name, st->cue(view->currentCueId())->name);
        const QString said = dropGroupOnPage(doc, view, h.layer.at(0));
        qInfo().noquote() << "[2.6]" << h.name << said;
        LESSON_STEP(said == QStringLiteral("a new layer on %1 in %2").arg(h.layer.at(0), h.name), said);
        for (int i = 1; i < 3; ++i)
        {
            const QString s2 = dropPaletteOnRow(doc, view, h.layer.at(0), h.layer.at(i));
            LESSON_STEP(s2.startsWith(QStringLiteral("%1 → layer %2 in %3").arg(h.layer.at(i), h.layer.at(0), h.name)), s2);
        }
        if (h.name == QStringLiteral("Faces"))
        {
            const QString s3 = dropTargetOnRow(doc, view, "AT-W-ALL", "Center");
            LESSON_STEP(s3.startsWith(QStringLiteral("Aim at Center → layer AT-W-ALL in Faces")), s3);
        }
    }
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    {
        QStringList rows;
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            rows << (*it)->text(0);
        qInfo().noquote() << "[2.6] tree:" << rows.join(" | ");
    }
    // Make VC page: right-click Hits.
    QTreeWidgetItem *hitsRow = nullptr;
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->text(0).startsWith(QStringLiteral("Hits")))
            hitsRow = *it;
    LESSON_STEP(hitsRow != nullptr, "no Hits row");
    LESSON_STEP(treeMenu(view, hitsRow, { QStringLiteral("Make VC Page") }), "Make VC Page");
    settle(200);
    qInfo().noquote() << "[2.6] after Make VC page:" << hintOf(view)->text();
    VCFrame *frame = nullptr;
    for (VCFrame *f : VirtualConsole::instance()->contents()->findChildren<VCFrame *>())
        frame = f->caption().startsWith(QStringLiteral("Hits")) ? f : frame;
    LESSON_STEP(frame != nullptr, "no Hits frame");
    QMap<QString, VCButton *> buttons;
    for (VCButton *b : frame->findChildren<VCButton *>())
        buttons.insert(b->caption(), b);
    qInfo().noquote() << "[2.6] frame" << frame->caption() << "buttons" << buttons.keys();
    LESSON_STEP(buttons.keys() == QStringList({ "Faces", "Glow", "Red Stab" }), buttons.keys().join(", "));
    // The hit's page says who fires it.
    quint32 stab = ShowTree::invalidId();
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.name == QStringLiteral("Red Stab"))
                    stab = c.id;
    LESSON_STEP(view->selectNode(stab), "select Red Stab");
    settle(100);
    QLabel *fired = stFind<QLabel>(view, "stLookFiredBy");
    qInfo().noquote() << "[2.6] Fired by:" << (fired ? fired->text() : QString("none"));
    LESSON_STEP(fired != nullptr && fired->text().contains(QStringLiteral("Red Stab")), fired ? fired->text() : QString("none"));
    if (!shots.isEmpty())
    {
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            (*it)->setExpanded(true);
        layOutForShot(view);
        QTreeWidget *t = view->tree();
        // The song's list folded away, so the Hits section is on show.
        for (QTreeWidgetItemIterator it(t); *it; ++it)
            if ((*it)->text(0) == QStringLiteral("01-Everybody Scream"))
                (*it)->setExpanded(false);
        settle(50);
        LESSON_STEP(clickCueTabOf(view, fired), "no Edit tab (Fired by)");
        settle(50);
        if (QScrollArea *page = qobject_cast<QScrollArea *>(view->m_cuePage))
            page->ensureWidgetVisible(fired, 0, 40);
        settle(50);
        QTreeWidgetItem *stabRow = nullptr;
        hitsRow = nullptr;      // the tree was made again since
        for (QTreeWidgetItemIterator it(t); *it; ++it)
        {
            if ((*it)->text(0).startsWith(QStringLiteral("Red Stab")))
                stabRow = *it;
            if ((*it)->text(0).startsWith(QStringLiteral("Hits")))
                hitsRow = *it;
        }
        LESSON_STEP(stabRow != nullptr && hitsRow != nullptr, "no Hits rows");
        LESSON_STEP(ui(QStringLiteral("hits"), { markRect(t->viewport(), t->visualItemRect(hitsRow), app, 1),
                                                 markRect(t->viewport(), t->visualItemRect(stabRow), app, 2),
                                                 mark(fired, 3) }), "hits shot");
    }
    return true;
}

/* Lesson 2.7, sub-cues: stomps inside the chorus. 1.0.2 Chorus (GO plays
   it as it is, 0.7) gets sub-cues: 1.0.2.S1 Stomp (Lanterns White, Full;
   Sub GO), 1.0.2.S2 Stomp Out (Lanterns Out; auto-follow after 0.5 s). */
static bool lessonTwoSevenByMouse(Doc *doc, ShowTreeView *view, const QString &shots = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    App *app = qobject_cast<App *>(view->window());
    auto ui = [view, app, &shots](const QString &name, const QList<HelpShots::Callout> &marks) {
        if (shots.isEmpty() || app == nullptr)
            return true;
        HelpShots::Frame f = showTreeFrame(app, view);
        f.callouts = marks;
        return shoot(f, shots, name);
    };
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.2")), "select 1.0.2");
    settle(50);
    QLabel *subs = stFind<QLabel>(view, "stCueSubCues");
    LESSON_STEP(clickCueTabOf(view, subs), QStringLiteral("no Timing tab: ") + cueTabWhy());
    LESSON_STEP(subs != nullptr && subs->isVisible(), "no Sub-cues row");
    qInfo().noquote() << "[2.7] Sub-cues row:" << subs->text();
    emit subs->linkActivated(QStringLiteral("new"));
    settle(100);
    struct Sub { QString name; QString group, colour, level; bool follow; QString wait; };
    const QList<Sub> plan = {
        { "Stomp", "Lanterns", "White", "Full", false, QString() },
        { "Stomp Out", "Lanterns", QString(), "Out", true, "0.5" },
    };
    for (int i = 0; i < plan.count(); ++i)
    {
        const Sub &sb = plan.at(i);
        if (i > 0)
        {
            view->m_newSubCue->click();       // More ▾ → + Sub-cue
            settle(100);
        }
        const quint32 id = view->currentCueId();
        const CueList *sl = st->listOfCue(id);
        const QString shown = sl == nullptr ? QString() : st->cueLabel(*sl, sl->indexOf(id));
        qInfo().noquote() << "[2.7] new sub-cue" << shown << "| hint" << hintOf(view)->text();
        LESSON_STEP(shown.startsWith(QStringLiteral("1.0.2.S%1").arg(i + 1)), shown);
        QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
        box->setText(sb.name);
        QTest::keyClick(box, Qt::Key_Return);
        settle(50);
        const QString label = QStringLiteral("1.0.2.S%1 %2").arg(i + 1).arg(sb.name);
        if (!sb.group.isEmpty())
        {
            const QString said = dropGroupOnPage(doc, view, sb.group);
            LESSON_STEP(said == QStringLiteral("a new layer on %1 in %2").arg(sb.group, label), said);
            for (const QString &pal : { sb.colour, sb.level })
                if (!pal.isEmpty())
                {
                    const QString s2 = dropPaletteOnRow(doc, view, sb.group, pal);
                    LESSON_STEP(s2.startsWith(QStringLiteral("%1 → layer %2 in %3").arg(pal, sb.group, label)), s2);
                }
        }
        QComboBox *adv = stFind<QComboBox>(view, "stSubCueAdvance");
        LESSON_STEP(adv != nullptr && adv->isVisible(), "no Advance");
        qInfo().noquote() << "[2.7]" << label << "advance" << adv->currentText();
        if (sb.follow)
        {
            adv->setCurrentIndex(1);
            emit adv->activated(1);
            settle(50);
            LESSON_STEP(typeSeconds(view->m_cueWait, sb.wait), "type the sub-cue's wait");
            LESSON_STEP(st->cue(view->currentCueId())->follow && st->cue(view->currentCueId())->wait == 500,
                        "auto-follow 0.5");
        }
    }
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    {
        QStringList rows;
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            if ((*it)->text(0).startsWith(QStringLiteral("1.0.2")))
                rows << (*it)->text(0) + " / " + (*it)->text(ShowTreeView::InfoCol);
        qInfo().noquote() << "[2.7] tree:" << rows.join(" | ");
    }
    if (!shots.isEmpty())
    {
        // Stomp Out's page: Advance, auto-follow after 0.5 s.
        layOutForShot(view);
        LESSON_STEP(clickCueTabOf(view, stFind<QComboBox>(view, "stSubCueAdvance")), "no Timing tab (Advance)");
        settle(50);
        if (QScrollArea *page = qobject_cast<QScrollArea *>(view->m_cuePage))
            page->ensureWidgetVisible(stFind<QComboBox>(view, "stSubCueAdvance"), 0, 80);
        settle(50);
        QTreeWidgetItem *row = nullptr;
        for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
            if ((*it)->text(0).contains(QStringLiteral("Stomp Out")))
                row = *it;
        QList<HelpShots::Callout> marks;
        marks << mark(stFind<QComboBox>(view, "stSubCueAdvance"), 1) << mark(view->m_cueWait, 2);
        if (row != nullptr)
            marks << markRect(view->tree()->viewport(), view->tree()->visualItemRect(row), app, 3);
        LESSON_STEP(ui(QStringLiteral("stomp-out"), marks), "stomp shot");
    }
    LESSON_STEP(view->selectNode(cueNumbered(doc, "1.0.2")), "select 1.0.2");
    settle(50);
    qInfo().noquote() << "[2.7] chorus Sub-cues:" << stFind<QLabel>(view, "stCueSubCues")->text();
    if (!shots.isEmpty())
    {
        LESSON_STEP(clickCueTabOf(view, stFind<QLabel>(view, "stCueSubCues")), "no Timing tab (Sub-cues)");
        settle(50);
        if (QScrollArea *page = qobject_cast<QScrollArea *>(view->m_cuePage))
            page->ensureWidgetVisible(stFind<QLabel>(view, "stCueSubCues"), 0, 80);
        settle(50);
        LESSON_STEP(ui(QStringLiteral("chorus-subcues"), { mark(stFind<QLabel>(view, "stCueSubCues"), 1) }), "subs shot");
    }
    return true;
}

void CourseShow_Test::lessonTwoOneExtension()
{
    // Lesson 2.1's extension: a base cue. The Pose gets the step tops at a
    // dim blue and is ticked as the list's base cue: in the chorus the
    // released step tops go back to that blue, not dark.
    QVERIFY(open(levelTwoFinish(1)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.0")));
    settle(50);
    QCOMPARE(dropGroupOnPage(doc, view, "StepTops"), QStringLiteral("a new layer on StepTops in 1.0.0 Pose"));
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("10%") })
        QVERIFY(dropPaletteOnRow(doc, view, "StepTops", pal).startsWith(pal + " → layer StepTops in 1.0.0 Pose"));
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.0")));
    settle(50);
    QCheckBox *base = stFind<QCheckBox>(view, "stCueBase");
    QVERIFY(clickCueTabOf(view, base));
    QVERIFY(base != nullptr && base->isVisible() && !base->isChecked());
    qInfo().noquote() << "[2.1x] base box:" << base->text();
    base->click();
    settle(100);
    QVERIFY(doc->showTree()->productions().first().lists.first().baseCue == cueNumbered(doc, "1.0.0"));
    QTreeWidgetItem *pose = treeCue(view, "1.0.0");
    QVERIFY(pose != nullptr);
    QVERIFY2(pose->text(ShowTreeView::FlagsCol).contains(QStringLiteral("base")), qPrintable(pose->text(ShowTreeView::FlagsCol)));
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.1")));
    settle(50);
    qInfo().noquote() << "[2.1x] verse next receives:" << nextReceives(view);
    QVERIFY2(nextReceives(view).contains(QStringLiteral("StepTops (Blue, 10%) — back to the base")), qPrintable(nextReceives(view)));
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.2")));
    settle(50);
    qInfo().noquote() << "[2.1x] chorus rows:" << view->cueLayerItems().join(" | ");
    const auto dimBlue = [doc]() {
        const QByteArray v = sends(doc, "US Step 1 Top SR", 3);
        return uchar(v.at(0)) == 0 && uchar(v.at(2)) > 10 && uchar(v.at(2)) < 40;
    };
    QVERIFY2(waitUntil(dimBlue), qPrintable(sends(doc, "US Step 1 Top SR", 4).toHex(' ')));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoTwoExtension()
{
    if (kLevelTwoLessons < 2)
        QSKIP("not written yet");
    // Lesson 2.2's extension: the Palettes heading's Group by type off --
    // the song's folder first, with its palettes of every type in it --
    // and on again.
    QVERIFY(open(levelTwoFinish(2)));
    ShowTreeView *view = showTree();
    auto where = [view](const QString &name) {
        QStringList w;
        for (QTreeWidgetItem *p = libraryRow(view->library(), name); p != nullptr; p = p->parent())
            w.prepend(p->text(0));
        return w.join(QStringLiteral(" → "));
    };
    qInfo().noquote() << "[2.2x] by type:" << where("Chorus Colour");
    QCOMPARE(where("Chorus Colour"), QStringLiteral("All → Palettes → Colour → 01-Everybody Scream → Chorus Colour"));
    QVERIFY(libraryMenu(view, "Palettes", { QStringLiteral("Group by Type") }));
    settle(100);
    qInfo().noquote() << "[2.2x] folders first:" << where("Chorus Colour") << "| Magenta:" << where("Magenta");
    QCOMPARE(where("Chorus Colour"), QStringLiteral("All → Palettes → 01-Everybody Scream → Chorus Colour"));
    QVERIFY(libraryMenu(view, "Palettes", { QStringLiteral("Group by Type") }));
    settle(100);
    QCOMPARE(where("Chorus Colour"), QStringLiteral("All → Palettes → Colour → 01-Everybody Scream → Chorus Colour"));

    // At home: Verse Colour, the same way, into the folder that's there.
    Doc *doc = m_app->doc();
    qInfo().noquote() << "[2.2x] folders:" << doc->paletteOps()->folders();
    QVERIFY(libraryMenu(view, "Lavender", { QStringLiteral("Duplicate") }));
    QLineEdit *name = view->findChild<QLineEdit *>(QStringLiteral("lookName"));
    QVERIFY(name != nullptr && name->isVisible());
    name->setFocus();
    name->selectAll();
    QTest::keyClicks(name, QStringLiteral("Verse Colour"));
    QTest::keyClick(name, Qt::Key_Return);
    settle(100);
    QVERIFY(paletteNamed(doc, "Verse Colour") != nullptr);
    QVERIFY(libraryMenu(view, "Verse Colour", { QStringLiteral("Move to Folder"), QStringLiteral("01-Everybody Scream") }));
    QCOMPARE(where("Verse Colour"), QStringLiteral("All → Palettes → Colour → 01-Everybody Scream → Verse Colour"));
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.1")));
    settle(50);
    QVERIFY(dropPaletteOnRow(doc, view, "StepTops", "Verse Colour").startsWith("Verse Colour → layer StepTops in 1.0.1 Verse"));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoThreeExtension()
{
    if (kLevelTwoLessons < 3)
        QSKIP("not written yet");
    // Lesson 2.3's extension: two groups dropped together are one layer;
    // Split makes a layer each (nothing on stage changes); More ▾ → Merge
    // puts them back.
    QVERIFY(open(levelTwoFinish(3)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    const quint32 bridge = cueNumbered(doc, "1.0.5");
    QVERIFY(view->selectNode(bridge));
    settle(50);
    const QString said = dropOnPage(view, idsMime(FixtureGroupSource::fixtureGroupMimeType(),
                                                  { groupNamed(doc, "CS")->id(), groupNamed(doc, "DS")->id() }));
    qInfo().noquote() << "[2.3x] CS + DS:" << said << "|" << view->cueLayerItems().join(" | ");
    QVERIFY2(said.startsWith(QStringLiteral("one layer on CS + DS in 1.0.5 Bridge")), qPrintable(said));
    QVERIFY(dropPaletteOnRow(doc, view, "CS + DS", "Red").startsWith(QStringLiteral("Red → layer CS + DS in 1.0.5 Bridge")));
    QTRY_VERIFY_WITH_TIMEOUT(uchar(sends(doc, "DS Step 1").at(0)) > 0 && uchar(sends(doc, "DS Step 1").at(2)) == 0, kRigWait);
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    QVERIFY(treeMenu(view, treeLayer(view, "1.0.5", "CS + DS"), { QStringLiteral("Split Layer (One per Group)") }));
    QVERIFY(view->selectNode(bridge));
    settle(50);
    qInfo().noquote() << "[2.3x] after Split:" << view->cueLayerItems().join(" | ");
    QVERIFY(cueRow(view, "CS ") != nullptr && cueRow(view, "DS ") != nullptr);
    QVERIFY(uchar(sends(doc, "DS Step 1").at(0)) > 0);
    // Both selected in the tree (⌘-click), More ▾ → Merge.
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    QTreeWidgetItem *cs = treeLayer(view, "1.0.5", "CS");
    QTreeWidgetItem *ds = treeLayer(view, "1.0.5", "DS");
    QVERIFY(cs != nullptr && ds != nullptr);
    QTreeWidget *t = view->tree();
    // As a hand would: scroll each row into view first (the tree is a search
    // field's height shorter, so the second layer can sit below the fold).
    t->scrollToItem(cs);
    QTest::mouseClick(t->viewport(), Qt::LeftButton, Qt::NoModifier, t->visualItemRect(cs).center());
    t->scrollToItem(ds);
    QTest::mouseClick(t->viewport(), Qt::LeftButton, Qt::ControlModifier, t->visualItemRect(ds).center());
    settle(100);
    QVERIFY(view->m_merge->isEnabled());
    view->m_merge->click();
    settle(100);
    QVERIFY(view->selectNode(bridge));
    settle(50);
    qInfo().noquote() << "[2.3x] after Merge:" << view->cueLayerItems().join(" | ");
    QVERIFY(cueRow(view, "CS + DS") != nullptr || cueRow(view, "DS + CS") != nullptr);

    // At home: 1.0.6 Response, the mirror: Truss Sides with SL in Amber,
    // the Steps dim with DS picked out.
    QVERIFY(view->selectNode(bridge));
    settle(50);
    QVERIFY(newCueNamed(view, "Response"));
    QCOMPARE(doc->showTree()->cue(view->currentCueId())->number, QStringLiteral("1.0.6"));
    QVERIFY(setCueMode(view, "Block"));
    quint32 setId = ShowTree::invalidId();
    for (const ShowTree::GroupSet &gs : doc->showTree()->groupSets())
        if (gs.name == QStringLiteral("Truss Sides"))
            setId = gs.id;
    QVERIFY(dropOnPage(view, idsMime(ShowTreeView::setMimeType(), { setId })).startsWith("one layer on Truss Sides in 1.0.6"));
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("Full") })
        QVERIFY(dropPaletteOnRow(doc, view, "Truss Sides", pal).startsWith(pal + " → layer Truss Sides in 1.0.6"));
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    QVERIFY(treeMenu(view, treeLayer(view, "1.0.6", "Truss Sides"), { QStringLiteral("Add Child Layer"), QStringLiteral("Trusses SL") }));
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.6")));
    settle(50);
    QVERIFY(dropPaletteOnRow(doc, view, "Trusses SL", "Amber").startsWith("Amber → layer Trusses SL in 1.0.6"));
    QVERIFY(dropGroupOnPage(doc, view, "Steps") == QStringLiteral("a new layer on Steps in 1.0.6 Response"));
    for (const QString &pal : { QStringLiteral("Blue"), QStringLiteral("25%") })
        QVERIFY(dropPaletteOnRow(doc, view, "Steps", pal).startsWith(pal + " → layer Steps in 1.0.6"));
    {
        QListWidget *rows = cueRows(view);
        const QString said = dragAndDrop(rows->viewport(), rows->visualItemRect(cueRow(view, "Steps")).center(),
                                         idsMime(FixtureGroupSource::fixtureGroupMimeType(), { groupNamed(doc, "DS")->id() }),
                                         hintOf(view), Qt::ShiftModifier);
        QCOMPARE(said, QStringLiteral("a child layer on DS under Steps in 1.0.6 Response: it sets only what it sets"));
    }
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
        QVERIFY(dropPaletteOnRow(doc, view, "DS", pal).startsWith(pal + " → layer DS in 1.0.6"));
    QTRY_VERIFY_WITH_TIMEOUT(sends(doc, "SL Truss Wash 1") == QByteArray("\xff\xb0\x00", 3)
                             && sends(doc, "SR Truss Wash 1") == QByteArray("\x00\x00\xff", 3)
                             && sends(doc, "DS Step 1") == QByteArray("\xff\xff\xff", 3), kRigWait);
    doc->resetModified();
}

void CourseShow_Test::lessonTwoFourExtension()
{
    if (kLevelTwoLessons < 4)
        QSKIP("not written yet");
    // Lesson 2.4's extension: the truss wave on a speed master. In the
    // Look Editor, Speed: Main Speed; the footer shows the master.
    QVERIFY(open(levelTwoFinish(4)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    /* Board Q264: Edit Effect opens the effect designer (docked), which
       works on a copy -- so the extension sets Speed there and keeps it
       with Update "Truss Wave", as the handout now says. */
    QVERIFY(libraryMenu(view, "Truss Wave", { QStringLiteral("Edit Effect") }));   // an effect palette
    settle(200);
    // Speed is on the effect panel's Timing tab.
    for (QTabWidget *t : view->findChildren<QTabWidget *>(QStringLiteral("effectTabs")))
        t->setCurrentIndex(1);
    settle(100);
    QComboBox *speed = nullptr;
    for (QComboBox *c : view->findChildren<QComboBox *>(QStringLiteral("effectSpeedMaster")))
        if (c->isVisible())
            speed = c;
    QVERIFY2(speed != nullptr, "no Speed master in the designer");
    const int main = speed->findText(QStringLiteral("Main Speed"));
    QVERIFY(main >= 0);
    speed->setCurrentIndex(main);
    settle(200);
    QPushButton *update = nullptr;
    for (QPushButton *b : view->findChildren<QPushButton *>(QStringLiteral("edUpdate")))
        if (b->isVisible())
            update = b;
    QVERIFY2(update != nullptr && update->isEnabled(),
             qPrintable(QStringLiteral("no Update to keep it: %1").arg(update == nullptr ? "(none)" : "disabled")));
    QVERIFY2(update->text().contains(QStringLiteral("Truss Wave")), qPrintable(update->text()));
    update->click();
    settle(200);
    QCOMPARE(int(paletteNamed(doc, "Truss Wave")->effectParamValues().value(QStringLiteral("__speedMaster"))),
             int(SpeedMasters::Master1));
    QWidget *footer = m_app->findChild<QWidget *>(QStringLiteral("speedMastersFooter"));
    QVERIFY(footer != nullptr);
    QStringList shown;
    waitUntil([footer, &shown]() {
        shown.clear();
        for (QToolButton *b : footer->findChildren<QToolButton *>())
            if (b->isVisible())
                shown << b->text();
        return !shown.isEmpty();
    }, 3000);
    qInfo().noquote() << "[2.4x] footer:" << footer->isVisible() << shown.join(" | ")
                      << "| used" << doc->speedMasters()->usedMask();
    QVERIFY2(!shown.isEmpty() && shown.first().startsWith(QStringLiteral("Main Speed")), qPrintable(shown.join(" | ")));

    // ↩ out of the designer and the dock, back to the tree's page.
    if (Workbench *bench = view->dockedWorkbench())
    {
        bench->backOut();
        settle(100);
        if (view->isWorkbenchDocked())
            view->closeWorkbench();
        settle(100);
    }

    // At home: the sparkle's own colour Amber, then none of its own.
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.6")));
    settle(50);
    QVERIFY(clickCueRow(view, "Steps"));
    const QString key = doc->showTree()->keyForPalette(paletteNamed(doc, "Step Sparkle")->id());
    QVERIFY(rowMenu(view, key, "Its Own Colour / Dimmer", "Amber"));
    QVERIFY2(rowText(view, key).startsWith(QStringLiteral("Step Sparkle in Amber")), qPrintable(rowText(view, key)));
    QVERIFY(rowMenu(view, key, "Its Own Colour / Dimmer", "None of Its Own"));
    QCOMPARE(rowText(view, key), QStringLiteral("Step Sparkle"));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoFourEarlyGo()
{
    if (kLevelTwoLessons < 4)
        QSKIP("not written yet");
    // Lesson 2.4's extension, "GO comes early": Step Wave (a Breathe, Once,
    // 6 s, stage left to right) in two cues, the second GO four seconds in. The first
    // wave runs out while the second starts; on Start over it is cut off.
    QVERIFY(open(levelTwoFinish(4)));
    Doc *doc = m_app->doc();
    // The presets that ship with the app (Breathe is one), as an install has them.
    doc->effectScriptRunner()->presetCache()->addDirectory(
        QDir(QString(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("effectpresets")));
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.6")));
    settle(50);
    QLCPalette *wave = newEffectPalette(doc, view, "01-Everybody Scream", "Breathe", "Step Wave",
                                        QString(), QString(), { "Steps" });
    QVERIFY2(wave != nullptr, qPrintable(s_effectWhy));

    // The wave's own settings, in the designer: Edit Effect, change, Update.
    auto shown = [view](const char *name) -> QWidget * {
        for (QWidget *w : view->findChildren<QWidget *>(QLatin1String(name)))
            if (w->isVisible())
                return w;
        return nullptr;
    };
    auto tab = [view](int i) {
        for (QTabWidget *t : view->findChildren<QTabWidget *>(QStringLiteral("effectTabs")))
            t->setCurrentIndex(i);
        settle(100);
    };
    auto update = [&shown]() {
        QPushButton *b = qobject_cast<QPushButton *>(shown("edUpdate"));
        if (b == nullptr || !b->isEnabled() || !b->text().contains(QStringLiteral("Step Wave")))
            return false;
        b->click();
        settle(200);
        return true;
    };
    auto leave = [view]() {
        if (Workbench *bench = view->dockedWorkbench())
        {
            bench->backOut();
            settle(100);
            if (view->isWorkbenchDocked())
                view->closeWorkbench();
            settle(100);
        }
    };
    QVERIFY(libraryMenu(view, "Step Wave", { QStringLiteral("Edit Effect") }));
    settle(200);
    tab(0);
    QDoubleSpinBox *amount = qobject_cast<QDoubleSpinBox *>(shown("spreadAmount"));
    QVERIFY(amount != nullptr);
    amount->setValue(1.0);
    settle(200);            // the panel is made again with the spread on
    QComboBox *axis = qobject_cast<QComboBox *>(shown("spreadAxis"));
    QVERIFY(axis != nullptr && axis->isEnabled());
    const int across = axis->findText(QStringLiteral("Stage left to right"));
    QVERIFY(across >= 0);
    axis->setCurrentIndex(across);
    tab(1);
    QComboBox *runs = qobject_cast<QComboBox *>(shown("effectRuns"));
    QVERIFY(runs != nullptr);
    runs->setCurrentIndex(runs->findText(QStringLiteral("Once")));
    settle(100);
    QDoubleSpinBox *length = qobject_cast<QDoubleSpinBox *>(shown("effectRunLength"));
    QVERIFY(length != nullptr);
    length->setValue(6.0);
    settle(100);
    QComboBox *early = qobject_cast<QComboBox *>(shown("effectEarlyGo"));
    QVERIFY(early != nullptr);
    QCOMPARE(early->currentText(), QStringLiteral("Finish the wave"));      // as it comes
    QVERIFY(update());
    leave();

    // Wave 1 and its copy, Wave 2.
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.6")));
    settle(50);
    QVERIFY(newCueNamed(view, "Wave 1"));
    QVERIFY(setCueMode(view, "Block"));
    const QString one = doc->showTree()->cue(view->currentCueId())->number;
    dropGroupOnPage(doc, view, "Steps");
    for (const char *look : { "Blue", "Full", "Step Wave" })
    {
        const QString said = dropPaletteOnRow(doc, view, "Steps", QLatin1String(look));
        QVERIFY2(said.startsWith(QStringLiteral("%1 → layer Steps in %2").arg(QLatin1String(look), one)), qPrintable(said));
    }
    const int cues = listNamed(doc, "01-Everybody Scream")->cues.count();
    // It asks (a tracking list): Duplicate, so the copy starts the wave too.
    bool asked = false;
    QTimer answer;
    connect(&answer, &QTimer::timeout, this, [&asked]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (box == nullptr || box->objectName() != QLatin1String("stDuplicateAsk"))
            return;
        for (QAbstractButton *b : box->buttons())
            if (b->text() == QLatin1String("Duplicate"))
            {
                asked = true;
                b->click();
                return;
            }
    });
    answer.start(50);
    QVERIFY(treeMenu(view, treeCue(view, one), { QStringLiteral("Duplicate") }));
    settle(200);
    answer.stop();
    QVERIFY(asked);
    QCOMPARE(int(listNamed(doc, "01-Everybody Scream")->cues.count()), cues + 1);

    // Played: the biggest drop of any step's light from one frame of the
    // effect to the next, 20 ms on, in the 0.4 s after an early GO (a wave
    // that finishes dims little by little; one that is cut goes out at once).
    // Returns what went wrong before that, or nothing.
    QStringList steps;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("Steps"))
            for (const GroupHead &h : g->headList())
                if (Fixture *fx = doc->fixture(h.fxi))
                    if (!steps.contains(fx->name()))
                        steps << fx->name();
    QVERIFY(steps.count() > 2);
    auto levels = [doc, &steps]() {
        QByteArray all;
        for (const QString &name : steps)
            all += sends(doc, name, int(48));
        return all;
    };
    QString two;            // the copy's number: the cue after Wave 1
    {
        const auto &list = listNamed(doc, "01-Everybody Scream")->cues;
        for (int i = 0; i + 1 < list.count(); ++i)
            if (list.at(i).number == one)
                two = list.at(i + 1).number;
    }
    QVERIFY(!two.isEmpty() && two != one);
    const quint32 waveId = paletteNamed(doc, "Step Wave")->id();
    auto play = [this, doc, waveId, &levels, &one, &two](int *fall) -> QString {
        CueRunner *run = runTab(m_app);
        QTreeWidgetItem *row = run == nullptr ? nullptr : runRow(run, one);
        if (row == nullptr)
            return QStringLiteral("no row for Wave 1 in the Run tab");
        run->cueTree()->scrollToItem(row);
        QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier,
                          run->cueTree()->visualItemRect(row).center());
        settle(100);
        // In Design the click shows the cue, its wave with it.
        if (!ticked(doc)
            || !QTest::qWaitFor([doc, waveId]() { return doc->effectScriptRunner()->isPlaying(waveId); }, kRigWait))
            return QStringLiteral("the click didn't show Wave 1's wave");
        HeldShowClock clock(doc);
        /* GO, until the wave it starts has begun. A fast release build was
           done with the 3 s below before that: they went to the wave the click
           showed, and the next GO came before this one's cue (2026-12-27). */
        auto go = [doc, waveId, run, &clock](const QString &number) {
            bool begun = false;
            QObject here;
            auto started = [doc, waveId, &begun](quint32 id) {
                const Scene *scene = qobject_cast<const Scene *>(doc->function(id));
                begun = begun || (scene != nullptr && scene->palettes().contains(waveId));
            };
            connect(doc->masterTimer(), &MasterTimer::functionStarted, &here, started);
            connect(doc->masterTimer(), &MasterTimer::functionStartedAgain, &here, started);
            press(run, "crGo");
            return QTest::qWaitFor([&begun, run, &number]() { return begun && run->nowText().contains(number); },
                                   kRigWait)
                   && clock.sent();
        };
        if (!go(one))
            return QStringLiteral("Wave 1 didn't begin on its GO: %1").arg(run->nowText());
        for (int ms = 0; ms < 3000; ms += 20)
            clock.step();
        if (!clock.sent())
            return QStringLiteral("no DMX went out");
        QByteArray last = levels();
        int top = 0;
        for (char level : std::as_const(last))
            top = qMax(top, int(uchar(level)));
        if (!go(two))
            return QStringLiteral("the early GO didn't start the next cue: %1").arg(run->nowText());
        *fall = 0;
        for (int ms = 0; ms < 400; ms += 20)
        {
            clock.step();
            if (!clock.sent())
                return QStringLiteral("no DMX went out after the early GO");
            const QByteArray now = levels();
            for (int i = 0; i < now.size(); ++i)
                *fall = qMax(*fall, int(uchar(last.at(i))) - int(uchar(now.at(i))));
            last = now;
        }
        qInfo().noquote() << "[2.4g] at the early GO: brightest" << top << "| biggest drop at once" << *fall
                          << "| now" << run->nowText();
        press(run, "crStop");
        QTest::qWait(500);
        return top > 150 ? QString() : QStringLiteral("the wave only reached %1 in 3 s").arg(top);
    };
    QString wrong;
    int finished = 0, cut = 0;
    wrong = play(&finished);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));

    // Start over: the other setting, kept with Update.
    m_app->m_tab->setCurrentWidget(view);
    settle(100);
    QVERIFY(libraryMenu(view, "Step Wave", { QStringLiteral("Edit Effect") }));
    settle(200);
    tab(1);
    early = qobject_cast<QComboBox *>(shown("effectEarlyGo"));
    QVERIFY(early != nullptr);
    early->setCurrentIndex(early->findText(QStringLiteral("Start over")));
    QVERIFY(update());
    leave();
    wrong = play(&cut);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
    QVERIFY2(finished < 90, qPrintable(QStringLiteral("the first wave fell by %1").arg(finished)));
    QVERIFY2(cut > 150, qPrintable(QStringLiteral("Start over only fell by %1").arg(cut)));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoFourStageChase()
{
    if (kLevelTwoLessons < 4)
        QSKIP("not written yet");
    // Lesson 2.4's extension, "one effect over the whole stage": a Color
    // Chase (Stage Chase) dropped on a cue itself, in the tree, reaches
    // every layer of it that has no colour effect of its own (so 1.0.2
    // Chorus, not the Dance Break, whose washes keep the Truss Wave); each
    // layer keeps its own level and the chase runs box by box. Then the
    // white pixels of a truss box (TrussC-W) light from a white look.
    QVERIFY(open(levelTwoFinish(4)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    const quint32 cue = cueNumbered(doc, "1.0.2");
    QVERIFY(view->selectNode(cue));
    settle(50);
    QLCPalette *chase = newEffectPalette(doc, view, "01-Everybody Scream", "Color Chase", "Stage Chase");
    QVERIFY2(chase != nullptr, qPrintable(s_effectWhy));
    QVERIFY(view->selectNode(cue));
    settle(50);
    QTreeWidgetItem *row = treeCue(view, "1.0.2");
    QVERIFY(row != nullptr);
    QTreeWidget *t = view->tree();
    const QString said = dragAndDrop(t->viewport(), t->visualItemRect(row).center(),
                                     idsMime(FunctionsTreeWidget::paletteDragMimeType(), { chase->id() }), hintOf(view));
    qInfo().noquote() << "[2.4s] chase on the cue:" << said << "| layers" << view->cueLayerItems().join(" | ");
    QVERIFY2(said.startsWith(QStringLiteral("Stage Chase → cue look on 1.0.2 Chorus: reaches 2 of 2 layers")), qPrintable(said));
    QVERIFY(cueRow(view, "Steps")->text().contains(QStringLiteral("Stage Chase")));
    QVERIFY(cueRow(view, "TrussC-RGB")->text().contains(QStringLiteral("Stage Chase")));

    // Every layer moves, each at its own level (the chorus colour, Full),
    // and the boxes go one after another: while one box is lit another is
    // dark or lower.
    const char *boxes[] = { "SR Truss Cyc 1", "SR Truss Cyc 2" };
    QSet<QByteArray> stepFrames, cycFrames;
    bool boxByBox = false;
    int stepMax = 0;
    for (int i = 0; i < 60; ++i)
    {
        const QByteArray st = sends(doc, "US Step 1", 48);
        stepFrames.insert(st);
        for (uchar c : st)
            stepMax = qMax(stepMax, int(c));
        cycFrames.insert(sends(doc, boxes[0], 48));
        if (sends(doc, boxes[0], 3) != sends(doc, boxes[1], 3))
            boxByBox = true;
        QTest::qWait(50);
    }
    qInfo() << "[2.4s] frames: steps" << stepFrames.count() << "box" << cycFrames.count() << "box by box" << boxByBox
            << "step max" << stepMax;
    QVERIFY2(stepFrames.count() > 2, "the steps don't move with the chase");
    QVERIFY2(cycFrames.count() > 2, "the truss box doesn't move with the chase");
    QVERIFY2(boxByBox, "the boxes move together, not one after another");
    QVERIFY2(stepMax <= 0xff && stepMax > 0, "the steps send nothing");

    // White pixels: a white look on the box's white heads lights them.
    QCOMPARE(dropGroupOnPage(doc, view, "TrussC-W"), QStringLiteral("a new layer on TrussC-W in 1.0.2 Chorus"));
    QVERIFY(dropPaletteOnRow(doc, view, "TrussC-W", "White").startsWith(QStringLiteral("White → layer TrussC-W in 1.0.2 Chorus")));
    auto whites = [doc]() {
        int top = 0;
        for (Fixture *fx : doc->fixtures())
            if (fx->name() == QLatin1String("SR Truss Cyc 1"))
            {
                const QByteArray v = sends(doc, fx->name(), int(fx->channels()));
                for (quint32 c = 0; c < fx->channels(); ++c)
                    if (fx->channel(c)->name().startsWith(QLatin1String("White ")))
                        top = qMax(top, int(uchar(v.at(int(c)))));
            }
        return top;
    };
    QVERIFY2(waitUntil([&whites]() { return whites() > 100; }, kRigWait), qPrintable(QString::number(whites())));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoFiveExtension()
{
    if (kLevelTwoLessons < 5)
        QSKIP("not written yet");
    // Lesson 2.5's extension: the fan's Spread 0 (every beam on the line's
    // centre), then Grouping: Pairs.
    QVERIFY(open(levelTwoFinish(5)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.7")));
    settle(50);
    QVERIFY(clickCueRow(view, "Truss-Spots"));
    const QPair<int, int> sr = panTilt(doc, "SR Truss Spot 1");
    QVERIFY(rowMenu(view, KeySpread, "0"));
    settle(300);
    qInfo().noquote() << "[2.5x] Spread" << rowText(view, KeySpread) << "| SR" << panTilt(doc, "SR Truss Spot 1")
                      << "SL" << panTilt(doc, "SL Truss Spot 1");
    QVERIFY2(rowText(view, KeySpread).startsWith(QStringLiteral("0")), qPrintable(rowText(view, KeySpread)));
    QTRY_VERIFY_WITH_TIMEOUT(panTilt(doc, "SR Truss Spot 1") != sr, kRigWait);
    QVERIFY(rowMenu(view, KeyGrouping, "Pairs"));
    settle(200);
    qInfo().noquote() << "[2.5x] Grouping" << rowText(view, KeyGrouping);
    QVERIFY2(rowText(view, KeyGrouping).startsWith(QStringLiteral("Pairs")), qPrintable(rowText(view, KeyGrouping)));

    // Step 4: fan the upstage beams too: the USTs get a layer of their
    // own, White, Full, aimed at the Riser Line, each beam to a place on it.
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.7")));
    settle(50);
    QStringList usts;
    for (Fixture *fx : doc->fixtures())
        if (fx->name().startsWith(QLatin1String("UST ")))
            usts << fx->name();
    qInfo().noquote() << "[2.5x] USTs:" << usts.join(", ");
    QCOMPARE(usts.count(), 8);
    QCOMPARE(dropGroupOnPage(doc, view, "USTs"), QStringLiteral("a new layer on USTs in 1.0.7 Fan"));
    for (const QString &pal : { QStringLiteral("White"), QStringLiteral("Full") })
        QVERIFY(dropPaletteOnRow(doc, view, "USTs", pal).startsWith(pal + " → layer USTs in 1.0.7 Fan"));
    const QString said = dropTargetOnRow(doc, view, "USTs", "Riser Line");
    qInfo().noquote() << "[2.5x] Riser Line on the USTs:" << said;
    QVERIFY2(said.startsWith(QStringLiteral("Aim at Riser Line → layer USTs in 1.0.7 Fan")), qPrintable(said));
    for (Fixture *fx : doc->fixtures())
        if (fx->name() == QLatin1String("UST 1"))
        {
            QStringList n;
            for (quint32 c = 0; c < fx->channels(); ++c)
                n << fx->channel(c)->name();
            qInfo().noquote() << "[2.5x] UST channels:" << n.join(", ");
        }
    QTest::qWait(800);
    QSet<QPair<int, int>> aims;
    int lo = 255, hi = 0;
    for (const QString &n : usts)
    {
        const QPair<int, int> pt = panTilt(doc, n);
        qInfo().noquote() << "[2.5x]" << n << pt;
        aims.insert(pt);
        lo = qMin(lo, pt.first);
        hi = qMax(hi, pt.first);
    }
    qInfo().noquote() << "[2.5x] rows" << view->cueLayerItems().join(" | ");
    // White and Full: the beams are lit.
    QVERIFY2(waitUntil([doc, &usts]() { return channelValue(doc, usts.first(), "Intensity") > 200
                                               && channelValue(doc, usts.first(), "Red 1") > 200
                                               && channelValue(doc, usts.first(), "Green 1") > 200
                                               && channelValue(doc, usts.first(), "Blue 1") > 200; }),
             "the USTs aren't lit white");
    // The beams take places along the line, not one point: several aims,
    // a pan spread across them.
    QVERIFY2(aims.count() >= 6 && hi - lo >= 5, qPrintable(QStringLiteral("%1 aims, pan %2..%3").arg(aims.count()).arg(lo).arg(hi)));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoSixFiresAHit()
{
    if (kLevelTwoLessons < 6)
        QSKIP("not written yet");
    // Lesson 2.6, live: Operate, GO to the verse in the Run tab, then the
    // Virtual Console: Red Stab on over the running verse, and off again.
    QVERIFY(open(levelTwoFinish(6)));
    Doc *doc = m_app->doc();
    const QString shots = qEnvironmentVariable("COURSE_SHOTS");
    const QString dir = shots.isEmpty() ? QString() : shots + QStringLiteral("/lesson-2-6");
    if (!dir.isEmpty())
    {
        m_app->setTheme(App::ThemeBlue);
        m_app->resize(1280, 800);
    }
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.0"), kRigWait);
    QTest::qWait(3300);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.1"), kRigWait);
    QTest::qWait(2300);
    QCOMPARE(sends(doc, "SR Truss Wash 1"), QByteArray("\x00\x00\x00", 3));     // the verse has no washes
    // The Virtual Console: the Hits frame.
    VirtualConsole *vc = VirtualConsole::instance();
    QWidget *w = vc;
    while (w != nullptr && m_app->m_tab->indexOf(w) < 0)
        w = w->parentWidget();
    QVERIFY(w != nullptr);
    m_app->m_tab->setCurrentWidget(w);
    settle(200);
    VCButton *stab = nullptr;
    for (VCButton *b : vc->contents()->findChildren<VCButton *>())
        if (b->caption() == QStringLiteral("Red Stab"))
            stab = b;
    QVERIFY(stab != nullptr);
    QTest::mouseClick(stab, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Wash 1"), QByteArray("\xff\x00\x00", 3), kRigWait);
    qInfo().noquote() << "[2.6] Red Stab on; the run says" << run->nowText() << "| step tops"
                      << sends(doc, "US Step 1 Top SR").toHex(' ');
    // The verse goes on under it: its step tops still lit.
    QVERIFY(sends(doc, "US Step 1 Top SR").count(char(0)) < 3);
    if (!dir.isEmpty())
    {
        HelpShots::Frame f;
        f.grab = m_app;
        f.callouts << mark(stab, 1);
        QVERIFY(save(HelpShots::annotate(m_app->grab().toImage(), f), dir, "vc-hits"));
        rigShot(showTree(), ShowTree::invalidId(), dir + QStringLiteral("/rig-verse-stab.png"));
        closeRig();
        m_app->m_tab->setCurrentWidget(w);
        settle(100);
    }
    QTest::mouseClick(stab, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Wash 1"), QByteArray("\x00\x00\x00", 3), kRigWait);
    run = runTab(m_app);
    press(run, "crStop");
    QTest::qWait(500);
    answerLeaveOperate();   // leaving Operate always asks (bench XT25)
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Design);

    // At home: a fourth hit from the Hits row's menu, and Make VC page
    // again: a button for it, the three still there.
    ShowTreeView *view = showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    QTreeWidgetItem *hits = nullptr;
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->text(0).startsWith(QStringLiteral("Hits")))
            hits = *it;
    QVERIFY(treeMenu(view, hits, { QStringLiteral("+ Hit") }));
    QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
    QVERIFY(box != nullptr && box->isVisible());
    box->setText(QStringLiteral("Encore"));
    QTest::keyClick(box, Qt::Key_Return);
    settle(100);
    QCOMPARE(dropGroupOnPage(doc, view, "Steps"), QStringLiteral("a new layer on Steps in Encore"));
    hits = nullptr;
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->text(0).startsWith(QStringLiteral("Hits")))
            hits = *it;
    QVERIFY(treeMenu(view, hits, { QStringLiteral("Make VC Page") }));
    QStringList captions;
    for (VCButton *b : vc->contents()->findChildren<VCButton *>())
        captions << b->caption();
    captions.sort();
    QCOMPARE(captions, QStringList({ "Encore", "Faces", "Glow", "Red Stab" }));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoSevenPlaysTheStomps()
{
    if (kLevelTwoLessons < 7)
        QSKIP("not written yet");
    // Lesson 2.7, played: the chorus loaded and GO (the chorus itself, 0.7);
    // Sub GO: the stomp (1.0.2.S1); half a second later Stomp Out by itself; GO: the
    // flash, which doesn't get the lanterns (sub-cues are cue-only).
    QVERIFY(open(levelTwoFinish(7)));
    Doc *doc = m_app->doc();
    const QString shots = qEnvironmentVariable("COURSE_SHOTS");
    const QString dir = shots.isEmpty() ? QString() : shots + QStringLiteral("/lesson-2-7");
    if (!dir.isEmpty())
    {
        m_app->setTheme(App::ThemeBlue);
        m_app->resize(1280, 800);
    }
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    QTreeWidgetItem *chorus = runRow(run, "1.0.2");
    QVERIFY(chorus != nullptr);
    QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      run->cueTree()->visualItemRect(chorus).center());
    settle(100);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.2"), kRigWait);
    QTest::qWait(500);
    qInfo().noquote() << "[2.7] after GO:" << run->nowText() << "| sub next" << run->findChild<QWidget *>("crSubNext")
                      << "| lantern" << channelValue(doc, "Lantern 1", "Master Dimmer");
    QCOMPARE(channelValue(doc, "Lantern 1", "Master Dimmer"), 0);
    /* The stomp is only up for half a second, and a busy machine (the
       coverage run) can leave this thread that long between two looks: the
       lantern's highest level sent is written down as it goes out. */
    QObject watch;
    auto peak = std::make_shared<std::atomic<int>>(-1);
    for (const Fixture *fx : doc->fixtures())
        if (fx->name() == QLatin1String("Lantern 1"))
            for (quint32 c = 0; c < fx->channels(); ++c)
                if (fx->channel(c)->name() == QLatin1String("Master Dimmer"))
                {
                    const int address = int(fx->address() + c);
                    connect(doc->inputOutputMap()->universes().at(int(fx->universe())), &Universe::universeWritten, &watch,
                            [peak, address](quint32, const QByteArray &data) {
                                if (address < data.size() && uchar(data.at(address)) > peak->load())
                                    peak->store(uchar(data.at(address)));
                            }, Qt::DirectConnection);
                }
    press(run, "crSubGo");
    QTRY_COMPARE_WITH_TIMEOUT(peak->load(), 255, kRigWait);
    waitUntil([run]() { return run->nowText().contains(QStringLiteral("Stomp")); }, 400);
    qInfo().noquote() << "[2.7] after Sub GO:" << run->nowText();
    if (!dir.isEmpty())
    {
        HelpShots::Frame f;
        f.grab = m_app;
        f.callouts << mark(run->findChild<QToolButton *>("crSubGo"), 1) << mark(run->findChild<QWidget *>("crNow"), 2)
                   << mark(run->cueTree(), 3);
        QVERIFY(save(HelpShots::annotate(m_app->grab().toImage(), f), dir, "run-subgo"));
    }
    // Stomp Out follows by itself.
    QTRY_COMPARE_WITH_TIMEOUT(channelValue(doc, "Lantern 1", "Master Dimmer"), 0, kRigWait);
    qInfo().noquote() << "[2.7] after the auto-follow:" << run->nowText();
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.2.5"), kRigWait);
    QTest::qWait(300);
    QCOMPARE(channelValue(doc, "Lantern 1", "Master Dimmer"), 0);
    press(run, "crStop");
    settle(300);
    doc->resetModified();
}

void CourseShow_Test::lessonTwoSevenExtension()
{
    if (kLevelTwoLessons < 7)
        QSKIP("not written yet");
    // Lesson 2.7's extension: a third sub-cue after Stomp Out, Red, Full
    // on Sub GO -- and the number it gets beside the main cue 1.0.2.5;
    // then At the end: Loop to S1 on the chorus.
    QVERIFY(open(levelTwoFinish(7)));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = showTree();
    quint32 out = ShowTree::invalidId();
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.name == QStringLiteral("Stomp Out"))
                    out = c.id;
    QVERIFY(view->selectNode(out));
    settle(50);
    view->m_newSubCue->click();
    settle(100);
    const quint32 id = view->currentCueId();
    const CueList *sl = st->listOfCue(id);
    QVERIFY(sl != nullptr && sl->isSubCues());
    const QString label = st->cueLabel(*sl, sl->indexOf(id));
    qInfo().noquote() << "[2.7x] the third sub-cue:" << label;
    QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
    box->setText(QStringLiteral("Stomp 2"));
    QTest::keyClick(box, Qt::Key_Return);
    settle(50);
    QVERIFY(dropPaletteOnRow(doc, view, "⤳ Lanterns", "Red").startsWith(QStringLiteral("Red → layer Lanterns")));
    QVERIFY(dropPaletteOnRow(doc, view, "Lanterns", "Full").startsWith(QStringLiteral("Full → layer Lanterns")));
    QCOMPARE(stFind<QComboBox>(view, "stSubCueAdvance")->currentIndex(), 0);     // Sub GO
    QVERIFY(label.startsWith(QStringLiteral("1.0.2.S3")));
    // At the end: Loop to S1, on the chorus's page (or any sub-cue's).
    QComboBox *end = stFind<QComboBox>(view, "stSubCueEnd");
    QVERIFY(end != nullptr);
    QVERIFY(clickCueTabOf(view, end));                                        // the Timing tab
    settle(50);
    QVERIFY(end->isVisibleTo(view));
    QCOMPARE(end->currentIndex(), 0);                                         // Stop
    end->setCurrentIndex(1);
    emit end->activated(1);
    settle(50);
    QVERIFY(st->subCueLoop(id));
    doc->resetModified();
}

void CourseShow_Test::levelTwoWithTheMouse()
{
    struct L { int n; bool (*byMouse)(Doc *, ShowTreeView *, const QString &); };
    const QList<L> lessons = {
        { 1, lessonTwoOneByMouse },
        { 2, lessonTwoTwoByMouse },
        { 3, lessonTwoThreeByMouse },
        { 4, lessonTwoFourByMouse },
        { 5, lessonTwoFiveByMouse },
        { 6, [](Doc *d, ShowTreeView *v, const QString &sh) { return lessonTwoSixByMouse(qobject_cast<App *>(v->window()), d, v, sh); } },
        { 7, lessonTwoSevenByMouse },
    };
    // Lesson 2.1 starts where Level 1 finished.
    QVERIFY(open(kL4Finish));
    QStringList before = describeAll(m_app->doc());
    for (const L &l : lessons)
    {
        if (l.n > kLevelTwoLessons)
            break;
        QVERIFY2(open(levelTwoStart(l.n)), qPrintable(levelTwoStart(l.n)));
        QCOMPARE(describeAll(m_app->doc()), before);
        s_lessonWhy.clear();
        QVERIFY2(l.byMouse(m_app->doc(), showTree(), QString()), qPrintable(levelTwoStart(l.n) + QStringLiteral(": ") + s_lessonWhy));
        const QStringList built = describeAll(m_app->doc());
        qInfo().noquote() << "[2." + QString::number(l.n) + "] built:" << built.join(" || ");
        m_app->doc()->resetModified();
        QVERIFY(open(levelTwoFinish(l.n)));
        QCOMPARE(describeAll(m_app->doc()), built);
        before = built;
    }
}

void CourseShow_Test::buildLevelTwoShows()
{
    if (qEnvironmentVariableIsEmpty("COURSE_BUILD"))
        QSKIP("set COURSE_BUILD=1 (and COURSE_LESSON=2.N for one lesson) to make Level 2's show files");
    struct L { int n; bool (*byMouse)(Doc *, ShowTreeView *, const QString &); };
    const QList<L> lessons = {
        { 1, lessonTwoOneByMouse },
        { 2, lessonTwoTwoByMouse },
        { 3, lessonTwoThreeByMouse },
        { 4, lessonTwoFourByMouse },
        { 5, lessonTwoFiveByMouse },
        { 6, [](Doc *d, ShowTreeView *v, const QString &sh) { return lessonTwoSixByMouse(qobject_cast<App *>(v->window()), d, v, sh); } },
        { 7, lessonTwoSevenByMouse },
    };
    const QString only = qEnvironmentVariable("COURSE_LESSON");
    for (const L &l : lessons)
    {
        if (!only.isEmpty() && only != QStringLiteral("2.%1").arg(l.n))
            continue;
        if (only.isEmpty() && l.n > kLevelTwoLessons)
            break;
        const QString from = l.n == 1 ? kL4Finish : levelTwoFinish(l.n - 1);
        QVERIFY2(QFile::exists(from), qPrintable(from));
        QVERIFY(QFile::remove(levelTwoStart(l.n)) || !QFile::exists(levelTwoStart(l.n)));
        QVERIFY(QFile::copy(from, levelTwoStart(l.n)));
        QVERIFY(stampLevel(levelTwoStart(l.n), lessonLevel(QStringLiteral("2.%1").arg(l.n))));
        QVERIFY(open(levelTwoStart(l.n)));
        QVERIFY(l.byMouse(m_app->doc(), showTree(), QString()));
        QCOMPARE(saveLessonFile(m_app, levelTwoFinish(l.n)), QFile::NoError);
        m_app->doc()->resetModified();
    }
}

/* ---- Level 3: 3.5 show control, 3.8 running a real show, 3.9 troubleshooting ----
   Show files lesson-3-N-start / -finish: 3.5 starts from Lesson 2.7's finish,
   3.8 from 3.5's finish, 3.9 from 3.8's finish with three faults put in. */


/* What Level 3's lessons set: timecode, numbering, sections, masters, override hits. */
static QStringList describeControl(Doc *doc)
{
    QStringList out;
    ShowTreeController *st = doc->showTree();
    for (const Production &p : st->productions())
    {
        out << QStringLiteral("%1 numbering %2").arg(p.name).arg(int(p.numbering));
        for (const CueList &l : p.lists)
        {
            if (l.isSubCues())
                continue;
            out << QStringLiteral("%1 follows timecode %2").arg(l.name).arg(l.followTimecode ? 1 : 0);
            for (const ShowTree::Section &s : st->sections(l.id))
                out << QStringLiteral("%1 section %2 \"%3\" block %4")
                           .arg(l.name, s.key, s.name).arg(st->sectionBlocks(l.id, s) ? 1 : 0);
            for (const Cue &c : l.cues)
            {
                if (c.timecode >= 0)
                    out << QStringLiteral("%1 at %2 ms").arg(c.number).arg(c.timecode);
                if (c.override)
                    out << QStringLiteral("hit %1 is an override").arg(c.name);
            }
        }
    }
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->hasMaster())
            out << QStringLiteral("%1 has a master at %2").arg(g->name()).arg(g->masterLevel());
    out << QStringLiteral("phone GO %1").arg(doc->operateSettings()->remoteGo() ? 1 : 0);
    return out;
}

static QTreeWidgetItem *sectionRow(ShowTreeView *view, const QString &key)
{
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::SectionNode
            && (*it)->data(0, ShowTreeView::SectionRole).toString() == key)
            return *it;
    return nullptr;
}

/* 3.5: the song's times (the clock the sound op's QLab runs). 1.0.2.5 Flash gets none. */
struct TimecodeRow { const char *cue; const char *text; int ms; };
static const TimecodeRow kLevelThreeTimes[] = {
    { "1.0.0", "00:00:02:00", 2000 },    { "1.0.1", "00:00:10:00", 10000 },
    { "1.0.2", "00:00:40:00", 40000 },   { "1.0.3", "00:00:55:00", 55000 },
    { "1.0.4", "00:01:05:00", 65000 },   { "1.0.5", "00:01:30:00", 90000 },
    { "1.0.6", "00:01:50:00", 110000 },  { "1.0.7", "00:02:10:00", 130000 },
    { "1.0.8", "00:02:20:00", 140000 },
};

/* Lesson 3.5 with the mouse: Follow timecode on the list, a time on each cue. */
static bool lessonThreeFiveByMouse(Doc *doc, ShowTreeView *view, const QString & = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    const CueList *list = listNamed(doc, QStringLiteral("01-Everybody Scream"));
    LESSON_STEP(list != nullptr, "no list 01-Everybody Scream");
    const quint32 listId = list->id;
    LESSON_STEP(view->selectNode(listId), "select the list");
    settle(50);
    LESSON_STEP(view->m_listFollowTc != nullptr && view->m_listFollowTc->isVisible(), "no Follow timecode box");
    LESSON_STEP(!view->m_listFollowTc->isChecked(), "the list already follows timecode");
    view->m_listFollowTc->click();
    settle(50);
    LESSON_STEP(st->cueList(listId)->followTimecode, "Follow timecode didn't stick");
    for (const TimecodeRow &t : kLevelThreeTimes)
    {
        const quint32 id = cueNumbered(doc, QLatin1String(t.cue));
        LESSON_STEP(view->selectNode(id), t.cue);
        settle(50);
        LESSON_STEP(clickCueTabOf(view, view->m_cueTc), "no Timing tab");
        LESSON_STEP(view->m_cueTc != nullptr && view->m_cueTc->isVisible(), "no At timecode box");
        view->m_cueTc->setText(QLatin1String(t.text));
        QTest::keyClick(view->m_cueTc, Qt::Key_Return);
        settle(50);
        LESSON_STEP(st->cue(id)->timecode == t.ms, QStringLiteral("%1 at %2").arg(t.cue).arg(st->cue(id)->timecode));
        LESSON_STEP(view->m_cueTc->text() == QLatin1String(t.text), view->m_cueTc->text());
    }
    LESSON_STEP(st->cue(cueNumbered(doc, "1.0.2.5"))->timecode < 0, "the flash has a time");
    return true;
}

/* Lesson 3.8 with the mouse: Show.Part.Iteration numbering, two named
   songs, the second Block at its start, a group master on Lanterns, and an
   override hit on a Virtual Console page. */
static bool lessonThreeEightByMouse(Doc *doc, ShowTreeView *view, const QString & = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    const quint32 prod = st->productions().first().id;
    LESSON_STEP(view->selectNode(prod), "select the production");
    settle(50);
    QComboBox *num = stFind<QComboBox>(view, "stProdNumbering");
    LESSON_STEP(num != nullptr && num->isVisible(), "no Numbering box");
    const int at = num->findData(int(ShowTree::Numbering::ShowPartIteration));
    LESSON_STEP(at >= 0, "no Show.Part.Iteration");
    num->setCurrentIndex(at);
    emit num->activated(at);
    settle(100);
    const quint32 listId = listNamed(doc, QStringLiteral("01-Everybody Scream"))->id;
    LESSON_STEP(st->sections(listId).count() == 1, "one song after numbering");
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);

    // Name the first song on its header's page.
    QTreeWidgetItem *head = sectionRow(view, QStringLiteral("1"));
    LESSON_STEP(head != nullptr, "no header for song 1");
    view->tree()->setCurrentItem(head);
    settle(50);
    QLineEdit *name = stFind<QLineEdit>(view, "stSectionName");
    LESSON_STEP(name != nullptr && name->isVisible(), "no section Name box");
    name->setText(QStringLiteral("Everybody Scream"));
    QTest::keyClick(name, Qt::Key_Return);
    settle(50);

    // + Section: song 2, its first cue numbered 2.0.1.
    LESSON_STEP(view->selectNode(listId), "select the list");
    settle(50);
    LESSON_STEP(view->m_listAddSection != nullptr && view->m_listAddSection->isVisible(), "no + Section");
    const quint32 first = view->newSection(QStringLiteral("Slow Dance"), false);
    LESSON_STEP(first != ShowTree::invalidId() && st->cue(first)->number == QLatin1String("2.0.1"), "song 2's first cue");
    for (const QString &cmd : { QStringLiteral("name \"Slow Dance\""),
                                QStringLiteral("TrussC-RGB colour Blue dimmer Half"),
                                QStringLiteral("Lanterns colour Amber dimmer Full"),
                                QStringLiteral("cue + \"Slow Dance Out\""),
                                QStringLiteral("TrussC-RGB dimmer Out"),
                                QStringLiteral("Lanterns dimmer Out") })
        LESSON_STEP(view->runCommand(cmd), cmd + QStringLiteral(": ") + view->commandMessage());
    LESSON_STEP(st->cue(first)->name == QLatin1String("Slow Dance"), "named");

    // Block at section start.
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    head = sectionRow(view, QStringLiteral("2"));
    LESSON_STEP(head != nullptr, "no header for song 2");
    view->tree()->setCurrentItem(head);
    settle(50);
    LESSON_STEP(view->m_sectionBlock != nullptr && view->m_sectionBlock->isVisible(), "no Block at section start");
    if (!view->m_sectionBlock->isChecked())
        view->m_sectionBlock->click();
    settle(50);
    LESSON_STEP(st->cue(first)->mode == ShowTree::CueMode::Block, "the first cue of song 2 is not Block");

    // A group master on Lanterns, ticked in the group's editor.
    FixtureGroup *lanterns = nullptr;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("Lanterns"))
            lanterns = g;
    LESSON_STEP(lanterns != nullptr, "no Lanterns group");
    {
        FixtureGroupEditor ed(lanterns, doc, nullptr);
        QCheckBox *box = ed.findChild<QCheckBox *>(QStringLiteral("fgMaster"));
        LESSON_STEP(box != nullptr, "no Group master box");
        box->setChecked(true);
    }
    LESSON_STEP(lanterns->hasMaster() && lanterns->masterLevel() == 255, "Lanterns' master");

    // An override hit: Hush pulls the lanterns to a quarter whatever a cue says.
    for (const QString &cmd : { QStringLiteral("production \"Spring Show\""), QStringLiteral("hit \"Hush\""),
                                QStringLiteral("Lanterns dimmer 25%"), QStringLiteral("override"),
                                QStringLiteral("vcpage") })
        LESSON_STEP(view->runCommand(cmd), cmd + QStringLiteral(": ") + view->commandMessage());
    return true;
}

/* Lesson 3.9's start is 3.8's finish with three faults: the second song
   doesn't Block, the Lanterns master was left at 0, a hit has no button. */
static bool lessonThreeNinePutInFaults(Doc *doc, ShowTreeView *view, const QString & = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    QTreeWidgetItem *head = sectionRow(view, QStringLiteral("2"));
    LESSON_STEP(head != nullptr, "no header for song 2");
    view->tree()->setCurrentItem(head);
    settle(50);
    if (view->m_sectionBlock->isChecked())
        view->m_sectionBlock->click();
    settle(50);
    LESSON_STEP(st->cue(cueNumbered(doc, "2.0.1"))->mode != ShowTree::CueMode::Block, "still Block");
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("Lanterns"))
            g->setMasterLevel(0);
    for (const QString &cmd : { QStringLiteral("production \"Spring Show\""), QStringLiteral("hit \"Spare\""),
                                QStringLiteral("AT-W-ALL colour White dimmer Full") })
        LESSON_STEP(view->runCommand(cmd), cmd + QStringLiteral(": ") + view->commandMessage());
    return true;
}

/* 3.9's repairs, as its handout has them: Block, the master back to full, the spare hit accepted. */
static bool lessonThreeNineByMouse(Doc *doc, ShowTreeView *view, const QString & = QString())
{
    ShowTreeController *st = doc->showTree();
    for (QTreeWidgetItemIterator it(view->tree()); *it; ++it)
        (*it)->setExpanded(true);
    ShowReview::Result r = doc->showReview()->run();
    QStringList ids;
    for (const ReviewFinding &f : r.findings)
        if (f.isOpen())
            ids << f.check;
    qInfo().noquote() << "[3.9] Show Review finds:" << ids.join(", ");
    LESSON_STEP(ids.contains(QStringLiteral("CUE-02")), "Show Review didn't find CUE-02");
    LESSON_STEP(ids.contains(QStringLiteral("VC-03")), "Show Review didn't find VC-03");
    // CUE-02: Fix goes to the second song's header; Block at section start.
    QTreeWidgetItem *head = sectionRow(view, QStringLiteral("2"));
    LESSON_STEP(head != nullptr, "no header for song 2");
    view->tree()->setCurrentItem(head);
    settle(50);
    view->m_sectionBlock->click();
    settle(50);
    LESSON_STEP(st->cue(cueNumbered(doc, "2.0.1"))->mode == ShowTree::CueMode::Block, "Block didn't stick");
    // The Lanterns master back to full (the Run tab's fader: double-click its name).
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("Lanterns"))
            g->setMasterLevel(255);
    // VC-03: accept the spare hit, with a note.
    r = doc->showReview()->run();
    bool accepted = false;
    for (const ReviewFinding &f : r.findings)
        if (f.check == QLatin1String("VC-03") && f.isOpen())
            accepted = doc->showReview()->accept(f, QStringLiteral("Kept for the encore"), QStringLiteral("Crew"));
    LESSON_STEP(accepted, "VC-03 was not accepted");
    r = doc->showReview()->run();
    for (const ReviewFinding &f : r.findings)
        LESSON_STEP(!(f.isOpen() && (f.check == QLatin1String("CUE-02") || f.check == QLatin1String("VC-03"))), f.check);
    return true;
}

void CourseShow_Test::levelThreeWithTheMouse()
{
    struct L { int n; bool (*byMouse)(Doc *, ShowTreeView *, const QString &); };
    const QList<L> lessons = {
        { 5, lessonThreeFiveByMouse },
        { 8, lessonThreeEightByMouse },
        { 9, lessonThreeNineByMouse },
    };
    QVERIFY(open(levelTwoFinish(7)));
    QStringList before = describeAll(m_app->doc()) + describeControl(m_app->doc());
    for (const L &l : lessons)
    {
        QVERIFY2(open(levelThreeFile(l.n, "start")), qPrintable(levelThreeFile(l.n, "start")));
        if (l.n != 9)
            QCOMPARE(describeAll(m_app->doc()) + describeControl(m_app->doc()), before);
        s_lessonWhy.clear();
        QVERIFY2(l.byMouse(m_app->doc(), showTree(), QString()), qPrintable(levelThreeFile(l.n, "start") + QStringLiteral(": ") + s_lessonWhy));
        const QStringList built = describeAll(m_app->doc()) + describeControl(m_app->doc());
        qInfo().noquote() << "[3." + QString::number(l.n) + "] built:" << built.join(" || ");
        m_app->doc()->resetModified();
        QVERIFY(open(levelThreeFile(l.n, "finish")));
        QCOMPARE(describeAll(m_app->doc()) + describeControl(m_app->doc()), built);
        before = built;
    }
}

void CourseShow_Test::buildLevelThreeShows()
{
    if (qEnvironmentVariableIsEmpty("COURSE_BUILD"))
        QSKIP("set COURSE_BUILD=1 (and COURSE_LESSON=3.N for one lesson) to make Level 3's show files");
    struct L { int n; bool (*byMouse)(Doc *, ShowTreeView *, const QString &); };
    const QList<L> lessons = {
        { 5, lessonThreeFiveByMouse },
        { 8, lessonThreeEightByMouse },
        { 9, lessonThreeNineByMouse },
    };
    const QString only = qEnvironmentVariable("COURSE_LESSON");
    for (const L &l : lessons)
    {
        if (!only.isEmpty() && only != QStringLiteral("3.%1").arg(l.n))
            continue;
        const QString from = l.n == 5 ? levelTwoFinish(7) : levelThreeFile(l.n == 8 ? 5 : 8, "finish");
        QVERIFY2(QFile::exists(from), qPrintable(from));
        QVERIFY(QFile::remove(levelThreeFile(l.n, "start")) || !QFile::exists(levelThreeFile(l.n, "start")));
        QVERIFY(QFile::copy(from, levelThreeFile(l.n, "start")));
        QVERIFY(stampLevel(levelThreeFile(l.n, "start"), lessonLevel(QStringLiteral("3.%1").arg(l.n))));
        QVERIFY(open(levelThreeFile(l.n, "start")));
        if (l.n == 9)
        {
            QVERIFY2(lessonThreeNinePutInFaults(m_app->doc(), showTree()), qPrintable(s_lessonWhy));
            QCOMPARE(saveLessonFile(m_app, levelThreeFile(9, "start")), QFile::NoError);
            m_app->doc()->resetModified();
            QVERIFY(open(levelThreeFile(9, "start")));
        }
        s_lessonWhy.clear();
        QVERIFY2(l.byMouse(m_app->doc(), showTree(), QString()), qPrintable(s_lessonWhy));
        QCOMPARE(saveLessonFile(m_app, levelThreeFile(l.n, "finish")), QFile::NoError);
        m_app->doc()->resetModified();
    }
}

void CourseShow_Test::lessonThreeFiveFollowsTheTimecode()
{
    // Lesson 3.5, played: Operate; timecode comes in and the list goes to
    // each cue at its time (the flash, with no time, is left alone); a GO
    // from the phone Run page is refused until the show allows it.
    QVERIFY(open(levelThreeFile(5, "finish")));
    Doc *doc = m_app->doc();
    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    QTreeWidgetItem *verse = runRow(run, "1.0.1");
    QVERIFY(verse != nullptr);
    auto rowText = [](QTreeWidgetItem *it) {
        QStringList t;
        for (int c = 0; c < it->columnCount(); ++c)
            t << it->text(c);
        return t.join(QStringLiteral(" | "));
    };
    QVERIFY2(rowText(verse).contains(QStringLiteral("at 00:00:10:00")), qPrintable(rowText(verse)));
    QVERIFY2(!rowText(runRow(run, "1.0.2.5")).contains(QStringLiteral(" at 00:")), qPrintable(rowText(runRow(run, "1.0.2.5"))));
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    TimecodeSource *tc = doc->timecodeSource();
    QVERIFY(tc != nullptr);
    tc->updateTimeCode(0, 0, 30);
    settle(100);
    QVERIFY(!run->nowText().contains(QStringLiteral("1.0.")));
    tc->updateTimeCode(0, 10000, 30);
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains(QStringLiteral("1.0.1")), kRigWait);
    tc->updateTimeCode(0, 40000, 30);
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains(QStringLiteral("1.0.2")), kRigWait);
    tc->updateTimeCode(0, 55000, 30);
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains(QStringLiteral("1.0.3")), kRigWait);
    tc->updateTimeCode(0, 56000, 30);
    settle(100);
    QVERIFY(run->nowText().contains(QStringLiteral("1.0.3")));

    // The phone Run page is off in every show: its GO is refused, until the
    // show's setting allows it. The same GO as every other route.
    ShowControl::Request go;
    go.command = ShowControl::Go;
    const QString before = run->nowText();
    doc->showControl()->run(go, ShowControl::RouteWeb);
    settle(200);
    QCOMPARE(run->nowText(), before);
    doc->operateSettings()->setRemoteGo(true);
    doc->showControl()->run(go, ShowControl::RouteWeb);
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText() != before, kRigWait);
    doc->operateSettings()->setRemoteGo(false);
    press(run, "crStop");
    settle(300);
    answerLeaveOperate();   // leaving Operate always asks (bench XT25)
    m_app->m_modeToggleAction->trigger();
    settle(100);
    doc->resetModified();
}

void CourseShow_Test::lessonThreeEightRunsTheShow()
{
    // Lesson 3.8, run: GO through song 1 into song 2 (Block: the button's
    // red doesn't carry in), the Lanterns master at half, and the Hush
    // override hit pulling the lanterns down whatever the cue says, then
    // let go. The cue sheet and the tracking sheet name the songs.
    QVERIFY(open(levelThreeFile(8, "finish")));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    const quint32 listId = listNamed(doc, QStringLiteral("01-Everybody Scream"))->id;
    QCOMPARE(st->sections(listId).count(), 2);
    QCOMPARE(st->sections(listId).at(0).name, QStringLiteral("Everybody Scream"));
    QCOMPARE(st->sections(listId).at(1).name, QStringLiteral("Slow Dance"));

    const CueSheet sheet = CueSheet::build(doc, st->productions().first().id);
    QVERIFY(!sheet.isEmpty());
    QStringList sections;
    for (const CueSheet::ListBlock &b : sheet.lists())
        for (const CueSheet::Row &r : b.rows)
            if (r.kind == CueSheet::Row::Section)
                sections << r.name;
    qInfo().noquote() << "[3.8] cue sheet sections:" << sections.join(" | ");
    QCOMPARE(sections.count(), 2);
    QVERIFY(sheet.trackingCsv().contains(QStringLiteral("2.0.1")));
    QVERIFY(!sheet.trackingTable().isEmpty());

    CueRunner *run = runTab(m_app);
    QVERIFY(run != nullptr);
    m_app->m_modeToggleAction->trigger();
    settle(100);
    QCOMPARE(doc->mode(), Doc::Operate);
    // Double-click the button: it goes on STANDBY (Operate, UX review M1),
    // GO plays it, then GO again: into the second song.
    QTreeWidgetItem *button = runRow(run, "1.0.8");
    QVERIFY(button != nullptr);
    run->cueTree()->scrollToItem(button);       // the list may be shorter than the show
    QCoreApplication::processEvents();
    const QPoint at = run->cueTree()->visualItemRect(button).center();
    QTest::mouseClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QTest::mouseDClick(run->cueTree()->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    settle(50);
    QTRY_VERIFY_WITH_TIMEOUT(run->nextText().contains("1.0.8"), kRigWait);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("1.0.8"), kRigWait);
    QTest::qWait(1500);
    press(run, "crGo");
    QTRY_VERIFY_WITH_TIMEOUT(run->nowText().contains("2.0.1"), kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(channelValue(doc, "Lantern 1", "Master Dimmer"), 255, 2 * kRigWait);
    // Block: nothing of the button's red or the fan carries in.
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Wash 1"), QByteArray("\x00\x00\x00", 3), kRigWait);

    // The Lanterns master: the command line, at half.
    ShowTreeView *view = showTree();
    QVERIFY2(view->runCommand(QStringLiteral("master Lanterns 50")), qPrintable(view->commandMessage()));
    QTRY_VERIFY_WITH_TIMEOUT(qAbs(outputValue(doc, "Lantern 1", "Master Dimmer") - 128) <= 2, kRigWait);
    QVERIFY2(view->runCommand(QStringLiteral("master Lanterns full")), qPrintable(view->commandMessage()));
    QTRY_COMPARE_WITH_TIMEOUT(outputValue(doc, "Lantern 1", "Master Dimmer"), 255, kRigWait);

    // The override hit from its Virtual Console button.
    VirtualConsole *vc = VirtualConsole::instance();
    QWidget *w = vc;
    while (w != nullptr && m_app->m_tab->indexOf(w) < 0)
        w = w->parentWidget();
    QVERIFY(w != nullptr);
    m_app->m_tab->setCurrentWidget(w);
    settle(200);
    VCButton *hush = nullptr;
    for (VCButton *b : vc->contents()->findChildren<VCButton *>())
        if (b->caption() == QStringLiteral("Hush"))
            hush = b;
    QVERIFY(hush != nullptr);
    QTest::mouseClick(hush, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(qAbs(channelValue(doc, "Lantern 1", "Master Dimmer") - 64) <= 2, kRigWait);
    QTest::mouseClick(hush, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(channelValue(doc, "Lantern 1", "Master Dimmer"), 255, kRigWait);
    run = runTab(m_app);
    press(run, "crStop");
    QTest::qWait(300);
    answerLeaveOperate();   // leaving Operate always asks (bench XT25)
    m_app->m_modeToggleAction->trigger();
    settle(100);
    doc->resetModified();
}

void CourseShow_Test::lessonThreeNineFindsTheFaults()
{
    // Lesson 3.9: its start file, reviewed and asked why: Show Review finds
    // the song that doesn't Block and the hit nobody fires, and "Why isn't
    // it on?" names the Lanterns master at 0; the finish has them mended.
    QVERIFY(open(levelThreeFile(9, "start")));
    Doc *doc = m_app->doc();
    ShowReview::Result r = doc->showReview()->run();
    QMap<QString, ReviewFinding> found;
    for (const ReviewFinding &f : r.findings)
        if (f.isOpen())
            found.insert(f.check, f);
    qInfo().noquote() << "[3.9] open findings:" << QStringList(found.keys()).join(", ");
    for (const ReviewFinding &f : r.findings)
        if (f.isOpen())
            qInfo().noquote() << "[3.9]  " << f.check << ReviewFinding::Note + int(f.severity) - 0 << f.message;
    QVERIFY(found.contains(QStringLiteral("CUE-02")));
    QVERIFY(found.contains(QStringLiteral("VC-03")));

    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "2.0.1")));
    settle(200);
    quint32 id = Fixture::invalidId();
    for (Fixture *f : doc->fixtures())
        if (f->name() == QLatin1String("Lantern 1"))
            id = f->id();
    QVERIFY(id != Fixture::invalidId());
    QTRY_COMPARE_WITH_TIMEOUT(outputValue(doc, "Lantern 1", "Master Dimmer"), 0, kRigWait);
    const WhyOn::Answer a = WhyOn::explain(doc, id);
    const QStringList why = a.whyNotTexts();
    qInfo().noquote() << "[3.9] why isn't it on:" << why.join(" | ");
    bool master = false;
    for (const QString &t : why)
        master = master || t.contains(QStringLiteral("master"), Qt::CaseInsensitive);
    QVERIFY(master);

    QVERIFY(open(levelThreeFile(9, "finish")));
    r = doc->showReview()->run();
    for (const ReviewFinding &f : r.findings)
        if (f.isOpen())
            qInfo().noquote() << "[3.9] finish:" << f.check << int(f.severity) << f.message;
    for (const ReviewFinding &f : r.findings)
        QVERIFY2(!(f.isOpen() && (f.check == QLatin1String("CUE-02") || f.check == QLatin1String("VC-03"))),
                 qPrintable(f.check));
    QVERIFY(view->selectNode(cueNumbered(doc, "2.0.1")));
    QTRY_COMPARE_WITH_TIMEOUT(outputValue(doc, "Lantern 1", "Master Dimmer"), 255, kRigWait);

    // A cue that looks wrong: Solo on one layer, then Play for the whole cue.
    const quint32 cue = cueNumbered(doc, "2.0.1");
    quint32 cycLayer = ShowTree::invalidId();
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.id == cue)
                    for (const Layer &ly : c.layers)
                        if (doc->showTree()->targetLabel(ly.target) == QLatin1String("TrussC-RGB"))
                            cycLayer = ly.id;
    QVERIFY(cycLayer != ShowTree::invalidId());
    QVERIFY(view->selectNode(cycLayer, cue));
    settle(100);
    QToolButton *solo = stFind<QToolButton>(view, "stLayerSolo");
    QToolButton *play = stFind<QToolButton>(view, "stLayerPlay");
    QVERIFY(solo != nullptr && solo->isVisible() && play != nullptr);
    solo->click();
    QVERIFY(solo->isChecked());
    QTRY_COMPARE_WITH_TIMEOUT(outputValue(doc, "Lantern 1", "Master Dimmer"), 0, kRigWait);
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "SR Truss Cyc 1"), QByteArray("\x00\x00\x80", 3), kRigWait);
    solo->click();
    QVERIFY(!solo->isChecked());
    QTRY_COMPARE_WITH_TIMEOUT(outputValue(doc, "Lantern 1", "Master Dimmer"), 255, kRigWait);
    doc->resetModified();
}

void CourseShow_Test::lessonTwoOneWhyIsItOn()
{
    // Lesson 2.1's extension: in the chorus the wash on the faces carries on
    // from the verse. "Why is this on?" on one of its lights says where it
    // was tracked in from.
    QVERIFY(open(levelTwoFinish(1)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.2")));
    settle(300);
    quint32 id = Fixture::invalidId();
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == QLatin1String("AT-W-ALL") && !g->headList().isEmpty())
            id = g->headList().first().fxi;
    QVERIFY(id != Fixture::invalidId());
    QTRY_VERIFY_WITH_TIMEOUT(WhyOn::explain(doc, id).out > 0, kRigWait);
    const WhyOn::Answer a = WhyOn::explain(doc, id);
    qInfo().noquote() << "[2.1x] why:" << a.headline << "|" << a.texts().join(" | ");
    // The chorus is only selected here (Design previews it, not a GO), and a
    // show just opened knows which scene each layer plays, so the preview owns
    // the wash and the line leads with it -- "Preview of cue 1.0.2 Chorus ...
    // (not a GO) sets 100 %, tracked from cue 1.0.1 Verse". The lesson's
    // answer is the same: the Verse is named as where the level tracked in from.
    QVERIFY2(a.headline.contains(QStringLiteral("tracked from cue 1.0.1 Verse"))
                 && a.headline.contains(QStringLiteral("AT-W-ALL")),
             qPrintable(a.toText()));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoThreeSolo()
{
    // Lesson 2.3's extension: Solo on the Truss Sides layer of the bridge
    // plays only that layer (the steps go dark); Solo off puts the cue back.
    QVERIFY(open(levelTwoFinish(3)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    const quint32 cue = cueNumbered(doc, "1.0.5");
    QVERIFY(view->selectNode(cue));
    settle(300);
    QTRY_VERIFY_WITH_TIMEOUT(sends(doc, "US Step 1").count(char(0)) < 3, kRigWait);
    quint32 layer = ShowTree::invalidId();
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.id == cue)
                    for (const Layer &ly : c.layers)
                        if (doc->showTree()->targetLabel(ly.target) == QLatin1String("Truss Sides"))
                            layer = ly.id;
    QVERIFY(layer != ShowTree::invalidId());
    QVERIFY(view->selectNode(layer, cue));
    settle(100);
    QToolButton *solo = stFind<QToolButton>(view, "stLayerSolo");
    QVERIFY(solo != nullptr && solo->isVisible());
    solo->click();
    QVERIFY(solo->isChecked());
    QTRY_COMPARE_WITH_TIMEOUT(sends(doc, "US Step 1"), QByteArray("\x00\x00\x00", 3), kRigWait);
    solo->click();
    QVERIFY(!solo->isChecked());
    QTRY_VERIFY_WITH_TIMEOUT(sends(doc, "US Step 1").count(char(0)) < 3, kRigWait);
    doc->resetModified();
}

void CourseShow_Test::lessonTwoFourEffectFade()
{
    // Lesson 2.4's extension: an effect fades with its cue (the default for
    // one made now), or at once, or on times of its own -- from the command line.
    QVERIFY(open(levelTwoFinish(4)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    const quint32 cue = cueNumbered(doc, "1.0.6");
    QVERIFY(view->selectNode(cue));
    settle(50);
    auto fades = [doc, cue]() {
        QList<int> out;
        for (const Production &p : doc->showTree()->productions())
            for (const CueList &l : p.lists)
                for (const Cue &c : l.cues)
                    if (c.id == cue)
                        for (const Layer &ly : c.layers)
                            if (doc->showTree()->targetLabel(ly.target) == QLatin1String("Steps"))
                                for (const Look &lk : ly.looks)
                                    if (isEffectKey(lk.key))
                                        out << lk.fadeIn << lk.fadeOut;
        return out;
    };
    for (const QString &cmd : { QStringLiteral("Steps effect Step Sparkle fade cue") })
        QVERIFY2(view->runCommand(cmd), qPrintable(cmd + QStringLiteral(": ") + view->commandMessage()));
    QCOMPARE(fades(), QList<int>({ Look::FadeFollowCue, Look::FadeFollowCue }));
    QVERIFY2(view->runCommand(QStringLiteral("Steps effect Step Sparkle fade atonce")), qPrintable(view->commandMessage()));
    QCOMPARE(fades(), QList<int>({ Look::FadeSnap, Look::FadeSnap }));
    QVERIFY2(view->runCommand(QStringLiteral("Steps effect Step Sparkle fade in 2 out 0.5")), qPrintable(view->commandMessage()));
    QCOMPARE(fades(), QList<int>({ 2000, 500 }));
    QVERIFY2(view->runCommand(QStringLiteral("Steps effect Step Sparkle fade cue")), qPrintable(view->commandMessage()));
    QCOMPARE(fades(), QList<int>({ Look::FadeFollowCue, Look::FadeFollowCue }));
    doc->resetModified();
}

void CourseShow_Test::lessonTwoFiveFormation()
{
    // Lesson 2.5's extension: the fan's shape kept as a Formation palette,
    // typed, dropped on the Truss-Spots row, and the plan opened in a window.
    QVERIFY(open(levelTwoFinish(5)));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.7")));
    settle(50);
    QVERIFY2(view->runCommand(QStringLiteral("palette formation \"Pairs crossed\" spread 0 group pairs cross mirror")),
             qPrintable(view->commandMessage()));
    QLCPalette *form = paletteNamed(doc, "Pairs crossed");
    QVERIFY(form != nullptr && form->type() == QLCPalette::Formation);
    // Back to the cue; the palette on the Truss-Spots layer, typed.
    QVERIFY(view->selectNode(cueNumbered(doc, "1.0.7")));
    settle(100);
    QVERIFY2(view->runCommand(QStringLiteral("Truss-Spots formation \"Pairs crossed\"")), qPrintable(view->commandMessage()));
    bool used = false;
    for (const Production &p : doc->showTree()->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.number == QLatin1String("1.0.7"))
                    for (const Layer &ly : c.layers)
                        for (const Look &lk : ly.looks)
                            used = used || (lk.key == ShowTree::KeyFormation && lk.palettes.contains(form->id()));
    QVERIFY(used);
    // The plan view opens in a window of its own.
    QVERIFY(clickCueRow(view, "Truss-Spots"));
    view->openLinePlanWindow();
    settle(100);
    QVERIFY(view->linePlanWindow() != nullptr);
    QVERIFY(view->linePlanWindow()->isVisible());
    view->linePlanWindow()->close();
    doc->resetModified();
}

void CourseShow_Test::levelTwoPictures()
{
    const QString root = qEnvironmentVariable("COURSE_SHOTS");
    if (root.isEmpty())
        QSKIP("set COURSE_SHOTS to the course's images folder");
    m_app->setTheme(App::ThemeBlue);
    m_app->resize(1280, 800);
    const QString only = qEnvironmentVariable("COURSE_LESSON");
    auto wanted = [&only](int n) { return only.isEmpty() ? n <= kLevelTwoLessons : only == QStringLiteral("2.%1").arg(n); };

    // --- 2.1: done with the mouse (the Rig Overview at each step), then the
    //     chorus's tracking, the Release box and the flash's page.
    if (wanted(1))
    {
        const QString d = root + QStringLiteral("/lesson-2-1");
        QVERIFY(open(levelTwoStart(1)));
        ShowTreeView *v = showTree();
        {
            // Before: what tracks into the chorus.
            Doc *dc = m_app->doc();
            for (QTreeWidgetItemIterator it(v->tree()); *it; ++it)
                (*it)->setExpanded(true);
            QVERIFY(v->selectNode(cueNumbered(dc, "1.0.2")));
            settle(200);
            layOutForShot(v);
            QListWidget *rows = cueRows(v);
            QRect grey;
            for (int i = 0; i < rows->count(); ++i)
                if (rows->item(i)->text().startsWith(QStringLiteral("⤳")))
                    grey |= rows->visualItemRect(rows->item(i));
            QTreeWidgetItem *chorus = treeCue(v, "1.0.2");
            QVERIFY(chorus != nullptr);
            HelpShots::Frame f = showTreeFrame(m_app, v);
            const HelpShots::Callout c = countsOf(v, chorus, m_app, 1);
            f.callouts << c << markRect(rows->viewport(), grey, m_app, 2);
            QVERIFY2(shoot(f, d, "chorus-tracking"), qPrintable(s_shotWhy));
            // Scrolled down: Tracked in and Next cue receives.
            // A wider window, so the page holds the whole value.
            const QSize was = m_app->size();
            m_app->resize(was.width() + 260, was.height());
            layOutForShot(v);
            settle(200);
            QVERIFY(clickCueTabOf(v, v->m_cueTracked));
            settle(100);
            if (QScrollArea *page = qobject_cast<QScrollArea *>(v->m_cuePage))
            {
                page->ensureWidgetVisible(v->m_cueNext, 0, 8);
                page->horizontalScrollBar()->setValue(0);
            }
            settle(100);
            HelpShots::Frame g;
            g.grab = m_app;
            QRect r(v->mapTo(m_app, QPoint(0, 0)), v->size());
            g.crop = r;
            g.callouts << mark(v->m_cueTracked, 1, HelpShots::Above) << mark(v->m_cueNext, 2, HelpShots::Above);
            QVERIFY2(shoot(g, d, "chorus-receives"), qPrintable(s_shotWhy));
            QVERIFY(clickCueTabOf(v, v->cueLayerList()));
            m_app->resize(was);
            settle(200);
            dc->resetModified();
        }
        QVERIFY(open(levelTwoStart(1)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoOneByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();

        QVERIFY(open(levelTwoFinish(1)));
        Doc *dc = m_app->doc();
        v = showTree();
        for (QTreeWidgetItemIterator it(v->tree()); *it; ++it)
            (*it)->setExpanded(true);
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.1")));
        settle(100);
        QVERIFY(clickCueRow(v, "StepTops"));
        settle(100);
        layOutForShot(v);
        {
            QTreeWidgetItem *verse = treeCue(v, "1.0.1");
            QVERIFY(verse != nullptr);
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(stFind<QCheckBox>(v, "stLayerRelease"), 1) << countsOf(v, verse, m_app, 2);
            QVERIFY2(shoot(f, d, "release"), qPrintable(s_shotWhy));
        }
        QVERIFY(v->selectNode(cueNumbered(dc, "1.0.2.5")));
        settle(200);
        layOutForShot(v);
        {
            QTreeWidgetItem *flash = treeCue(v, "1.0.2.5");
            QVERIFY(flash != nullptr);
            QVERIFY(clickCueTabOf(v, stFind<QComboBox>(v, "stCueMode")));
            settle(100);
            HelpShots::Frame f = showTreeFrame(m_app, v);
            // The Mode box is near the top of the page: scrolled back to it.
            if (QScrollArea *page = qobject_cast<QScrollArea *>(v->m_cuePage))
            {
                page->ensureWidgetVisible(stFind<QComboBox>(v, "stCueMode"), 0, 60);
                page->horizontalScrollBar()->setValue(0);
            }
            settle(100);
            f.callouts << mark(stFind<QComboBox>(v, "stCueMode"), 1) << countsOf(v, flash, m_app, 2);
            QVERIFY2(shoot(f, d, "flash-cue"), qPrintable(s_shotWhy));
        }
        dc->resetModified();
    }

    // --- 2.2: done with the mouse, the pictures at its steps.
    if (wanted(2))
    {
        const QString d = root + QStringLiteral("/lesson-2-2");
        QVERIFY(open(levelTwoStart(2)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoTwoByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();
    }

    // --- 2.3
    if (wanted(3))
    {
        const QString d = root + QStringLiteral("/lesson-2-3");
        QVERIFY(open(levelTwoStart(3)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoThreeByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();
    }

    // --- 2.4
    if (wanted(4))
    {
        const QString d = root + QStringLiteral("/lesson-2-4");
        QVERIFY(open(levelTwoStart(4)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoFourByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();
    }

    // --- 2.5
    if (wanted(5))
    {
        const QString d = root + QStringLiteral("/lesson-2-5");
        QVERIFY(open(levelTwoStart(5)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoFiveByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();
    }

    // --- 2.6 (the live part, the VC page and the stab on stage, is taken
    //     by lessonTwoSixFiresAHit with the same COURSE_SHOTS)
    if (wanted(6))
    {
        const QString d = root + QStringLiteral("/lesson-2-6");
        QVERIFY(open(levelTwoStart(6)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoSixByMouse(m_app, m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();
    }

    // --- 2.7 (the Run tab's Sub GO is taken by lessonTwoSevenPlaysTheStomps)
    if (wanted(7))
    {
        const QString d = root + QStringLiteral("/lesson-2-7");
        QVERIFY(open(levelTwoStart(7)));
        s_lessonWhy.clear();
        QVERIFY2(lessonTwoSevenByMouse(m_app->doc(), showTree(), d), qPrintable(s_lessonWhy));
        m_app->doc()->resetModified();
    }
}

void CourseShow_Test::levelThreeMorePictures()
{
    // Lessons 3.1, 3.2, 3.3, 3.4, 3.7 and 3.10's pictures, taken at the steps
    // their pages number; set COURSE_SHOTS to docs/course/images. On the gate
    // pool (which cannot name a folder here), COURSE_SHOTS=shots with --shots
    // puts them in QLC_SHOT_DIR/course, copied back with the shots.
    QString root = qEnvironmentVariable("COURSE_SHOTS");
    if (root == QLatin1String("shots") && !qEnvironmentVariable("QLC_SHOT_DIR").isEmpty())
        root = qEnvironmentVariable("QLC_SHOT_DIR") + QStringLiteral("/course");
    else if (root == QLatin1String("shots"))
        root.clear();
    if (root.isEmpty())
        QSKIP("set COURSE_SHOTS to the course's images folder");
    m_app->setTheme(App::ThemeBlue);
    m_app->resize(1280, 800);
    auto toTab = [this](QWidget *w) {
        m_app->m_tab->setCurrentWidget(w);
        settle(300);
    };
    auto fixtureNamed = [](Doc *doc, const QString &name) -> Fixture * {
        for (Fixture *f : doc->fixtures())
            if (f->name() == name)
                return f;
        return nullptr;
    };
    auto shootDialog = [&](QWidget *dlg, const QList<HelpShots::Callout> &marks, const QString &dir, const QString &name) {
        dlg->show();
        settle(300);
        HelpShots::Frame f;
        f.grab = dlg;
        f.callouts = marks;
        for (const HelpShots::Callout &c : marks)
            if (c.widget.isNull() || !c.widget->isVisible())
                qWarning() << name << "callout" << c.number << "has nothing on show";
        return save(HelpShots::annotate(dlg->grab().toImage(), f), dir, name);
    };

    // --- 3.1: Universe 1's usage, the Patch dialog, the patch list.
    {
        const QString d = root + QStringLiteral("/lesson-3-1");
        QVERIFY(open(kClassroom));
        Doc *doc = m_app->doc();
        FixtureManager *fm = FixtureManager::instance();
        toTab(fm);
        QTreeWidgetItem *uni = nullptr;
        for (QTreeWidgetItemIterator it(fm->m_fixtures_tree); *it; ++it)
            if ((*it)->text(0) == QLatin1String("Spots, washes, beams, lanterns") && (*it)->parent() != nullptr
                    && (*it)->parent()->text(0) == QLatin1String("Universes"))
                uni = *it;
        QVERIFY(uni != nullptr);
        for (QTreeWidgetItem *up = uni->parent(); up != nullptr; up = up->parent())
            up->setExpanded(true);
        fm->m_fixtures_tree->setCurrentItem(uni);
        fm->slotSelectionChanged();
        settle(300);
        QVERIFY(fm->m_universeUsage != nullptr);
        {
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << mark(fm->m_universeUsage, 1);
            QVERIFY2(shoot(f, d, "universe-usage"), qPrintable(s_shotWhy));
        }
        QList<quint32> lanterns;
        for (int n = 1; n <= 6; ++n)
            lanterns << fixtureNamed(doc, QStringLiteral("Lantern %1").arg(n))->id();
        {
            PatchInventoryDialog dlg(doc, lanterns, m_app);
            // A minimum, not resize(): the offscreen screen is 800 wide and
            // a dialog opens no wider, its last columns cut off.
            dlg.setMinimumSize(1100, 520);
            dlg.m_placeUni->setUniverse(4);
            dlg.m_placeAddr->setValue(385);
            dlg.slotPlace();
            HelpShots::Callout c1 = mark(dlg.m_placeUni, 1, HelpShots::Above);
            HelpShots::Callout c2 = mark(dlg.m_placeAddr, 2, HelpShots::Above);
            HelpShots::Callout c5 = mark(dlg.m_apply, 5, HelpShots::Above);
            QVERIFY(shootDialog(&dlg, { c1, c2, mark(dlg.m_table, 3), mark(dlg.m_summary, 4, HelpShots::Right), c5 }, d, "patch-dialog"));
        }
        {
            PatchListDialog dlg(doc, m_app);
            dlg.setGroupBy(PatchList::ByUniverse);
            dlg.setMinimumSize(1240, 560);
            HelpShots::Callout g = mark(dlg.findChild<QComboBox *>("patchListGroupBy"), 1);
            g.place = HelpShots::Corner;
            HelpShots::Callout x = mark(dlg.findChild<QPushButton *>("patchListXlsx"), 3);
            x.place = HelpShots::Corner;
            HelpShots::Callout l = mark(dlg.findChild<QPushButton *>("patchListLabels"), 4);
            l.place = HelpShots::Corner;
            dlg.show();
            settle(300);
            QTreeWidgetItem *head = dlg.tree()->topLevelItem(0);
            HelpShots::Callout rows = markRect(dlg.tree()->viewport(), dlg.tree()->visualItemRect(head), &dlg, 2, HelpShots::Right);
            QVERIFY(shootDialog(&dlg, { g, rows, x, l }, d, "patch-list"));
        }
        doc->resetModified();
    }

    // --- 3.2: a definition, its modes, the heads of a group.
    {
        const QString d = root + QStringLiteral("/lesson-3-2");
        QVERIFY(open(kClassroom));
        Doc *doc = m_app->doc();
        FixtureManager *fm = FixtureManager::instance();
        toTab(fm);
        Fixture *cyc = fixtureNamed(doc, QStringLiteral("SR Truss Cyc 1"));
        QVERIFY(cyc != nullptr);
        QTreeWidgetItem *row = nullptr;
        for (QTreeWidgetItemIterator it(fm->m_fixtures_tree); *it; ++it)
            if ((*it)->data(0, PROP_ID).isValid() && (*it)->data(0, PROP_ID).toUInt() == cyc->id()
                    && !(*it)->data(0, PROP_HEAD).isValid() && (*it)->parent() != nullptr && (*it)->parent()->text(0) == QLatin1String("Trusses"))
                row = *it;
        QVERIFY(row != nullptr);
        for (QTreeWidgetItem *up = row->parent(); up != nullptr; up = up->parent())
            up->setExpanded(true);
        fm->m_fixtures_tree->setCurrentItem(row);
        fm->slotSelectionChanged();
        settle(300);
        QVERIFY(fm->m_info != nullptr);
        {
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << mark(fm->findChild<QTextBrowser *>(), 1);
            QVERIFY2(shoot(f, d, "definition-info"), qPrintable(s_shotWhy));
        }
        {
            AddFixture dlg(m_app, doc, cyc);
            dlg.setWindowTitle(QStringLiteral("Change fixture properties"));
            dlg.m_modeCombo->setCurrentIndex(1);
            dlg.slotModeActivated(1);
            dlg.resize(900, 600);
            QVERIFY(shootDialog(&dlg, { mark(dlg.m_modeCombo, 1, HelpShots::Above), mark(dlg.m_channelsSpin, 2, HelpShots::Above) },
                                d, "definition-modes"));
        }
        {
            QTreeWidgetItem *grp = nullptr;
            for (QTreeWidgetItemIterator it(fm->m_fixtures_tree); *it; ++it)
                if ((*it)->data(0, PROP_GROUP).isValid() && (*it)->text(0) == QLatin1String("TrussC-RGB"))
                    grp = *it;
            QVERIFY(grp != nullptr);
            for (QTreeWidgetItem *up = grp->parent(); up != nullptr; up = up->parent())
                up->setExpanded(true);
            fm->m_fixtures_tree->setCurrentItem(grp);
            fm->slotSelectionChanged();
            settle(300);
            FixtureGroupEditor *ed = fm->findChild<FixtureGroupEditor *>();
            QVERIFY(ed != nullptr && ed->isVisible());
            // The top-left of the grid, with the tooltip of a head showing.
            QTableWidgetItem *cell = nullptr;
            for (int r = 0; r < ed->m_table->rowCount() && cell == nullptr; ++r)
                for (int c = 0; c < ed->m_table->columnCount() && cell == nullptr; ++c)
                    if (ed->m_table->item(r, c) != nullptr)
                        cell = ed->m_table->item(r, c);
            QVERIFY(cell != nullptr);
            const QRect cr = ed->m_table->visualItemRect(cell);
            const QPoint at = ed->m_table->viewport()->mapToGlobal(cr.center());
            QToolTip::showText(at, cell->toolTip(), ed->m_table->viewport(), cr);
            settle(300);
            QWidget *tip = nullptr;
            for (QWidget *w : QApplication::topLevelWidgets())
                if (w->isVisible() && QLatin1String(w->metaObject()->className()) == QLatin1String("QTipLabel"))
                    tip = w;
            QVERIFY2(tip != nullptr, "the head's tooltip is on show");
            QImage img = m_app->grab().toImage();
            {
                QPainter pt(&img);
                pt.drawImage(m_app->mapFromGlobal(tip->mapToGlobal(QPoint(0, 0))), tip->grab().toImage());
            }
            const QPoint top = ed->mapTo(m_app, QPoint(0, 0));
            QVERIFY(save(img.copy(QRect(top.x(), top.y(), 760, 300)), d, "group-heads"));
            QToolTip::hideText();
        }
        doc->resetModified();
    }

    // --- 3.3: the plot with Auto symbols on, the lanterns as lanterns, the washes round.
    {
        const QString d = root + QStringLiteral("/lesson-3-3");
        QVERIFY(open(kClassroom));
        Doc *doc = m_app->doc();
        Monitor *mon = Monitor::instance();
        QVERIFY(mon != nullptr);
        toTab(mon);
        QAction *autoLooks = nullptr;
        for (QAction *a : mon->findChildren<QAction *>())
            if (a->text() == QLatin1String("Show Auto Fixtures as Their Closest Plot Symbol"))
                autoLooks = a;
        QVERIFY(autoLooks != nullptr);
        autoLooks->trigger();
        settle(100);
        QList<quint32> lanterns, washes;
        for (Fixture *f : doc->fixtures())
        {
            if (f->name().startsWith(QLatin1String("Lantern ")))
                lanterns << f->id();
            if (f->name().contains(QLatin1String(" AT Wash ")))
                washes << f->id();
        }
        FixtureManager::setStageLook(doc, lanterns, Fixture::LanternLook);
        FixtureManager::setStageLook(doc, washes, Fixture::MovingRoundWashLook);
        settle(400);
        // The Fixtures tab: the AT-W-ALL washes and the Lanterns with their new icons.
        FixtureManager *fm = FixtureManager::instance();
        toTab(fm);
        QTreeWidget *tree = fm->m_fixtures_tree;
        QTreeWidgetItem *firstLantern = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
        {
            QTreeWidgetItem *n = *it;
            const QString name = n->text(0);
            if (n->data(0, PROP_GROUP).isValid() && (name == QLatin1String("AT-W-ALL") || name == QLatin1String("Lanterns")))
            {
                for (QTreeWidgetItem *up = n->parent(); up != nullptr; up = up->parent())
                    up->setExpanded(true);
                n->setExpanded(true);
                if (name == QLatin1String("Lanterns"))
                    firstLantern = n;
            }
            else if (n->parent() != nullptr && n->parent()->text(0) == QLatin1String("Fixture Groups"))
                n->setExpanded(n->text(0) == QLatin1String("AT") || n->text(0) == QLatin1String("Lanterns"));
        }
        QVERIFY(firstLantern != nullptr);
        tree->scrollToItem(tree->topLevelItem(0));
        settle(300);
        QVERIFY(save(tree->grab().toImage(), d, "symbols-fixtures"));
        doc->resetModified();
    }

    // --- 3.4: the boom, the par on it, Plot layers; the par's Aim & Beam.
    {
        const QString d = root + QStringLiteral("/lesson-3-4");
        QVERIFY(open(kClassroom));
        Doc *doc = m_app->doc();
        Monitor *mon = Monitor::instance();
        MonitorProperties *props = mon->m_props;
        MonitorGraphicsView *gv = mon->m_graphicsView;
        toTab(mon);
        if (mon->m_layersAction != nullptr)
            mon->m_layersAction->setChecked(true);
        quint32 towers = props->activeLayerId();
        for (const MonitorProperties::MonitorLayer &l : props->layers())
            if (l.name == QLatin1String("Towers"))
                towers = l.id;
        // The boom off the stage-right edge (the left of the plot), a par on it.
        Pipe *boom = props->addPipe();
        boom->setName(QStringLiteral("SR Boom"));
        boom->setOriginX(0.9f);
        boom->setOriginY(5.5f);
        boom->setHeight(4.2672f);       // 14'
        boom->setLayerId(towers);
        gv->updatePlatforms();
        QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef(QStringLiteral("Chauvet"), QStringLiteral("COREpar 40 USB"));
        QVERIFY(def != nullptr);
        QLCFixtureMode *mode = def->modes().first();
        const quint32 at = AddFixture::findAddress(mode->channels().size(), doc->fixtures(), doc->inputOutputMap()->universesCount());
        Fixture *par = new Fixture(doc);
        par->setName(QStringLiteral("SR Boom Par"));
        par->setUniverse(at >> 9);
        par->setAddress(at & 0x01FF);
        par->setFixtureDefinition(def, mode);
        QVERIFY(doc->addFixture(par));
        props->setFixturePosition(par->id(), 0, 0, QVector3D(0.9f, 5.5f, 0.0f));
        gv->addFixture(par->id(), QPointF(0, 0));
        gv->attachFixtureToPipe(par->id(), boom->id());
        FixtureRigProps rp = props->fixtureRigProps(par->id());
        props->setFixtureFace(rp, FixtureRigProps::FaceStageLeft);
        RigHeads::aimAtFace(rp);
        rp.aimDown = 20.0f;
        props->setFixtureRigProps(par->id(), rp);
        gv->updateFixture(par->id());
        gv->selectMapItem(QStringLiteral("fixture"), par->id());
        mon->m_layersPanel->reload();
        for (QToolButton *b : mon->m_layersPanel->findChildren<QToolButton *>())
            if (b->toolTip().startsWith(QLatin1String("Selected only")) && b->isCheckable() && !b->isChecked())
                b->click();
        settle(500);
        {
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << mark(mon->m_layersPanel, 1);
            QVERIFY2(shoot(f, d, "plot-boom"), qPrintable(s_shotWhy));
        }
        /* Fixture Properties, as the student uses it: Face on the Place tab,
           then Points (the dial's line under it) and Tilt in yoke on the
           Aim & Beam tab. */
        QString err;
        QTimer::singleShot(400, [this, &err, d]() {
            for (QWidget *w : QApplication::topLevelWidgets())
            {
                QDialog *dlg = qobject_cast<QDialog *>(w);
                if (dlg == nullptr || !dlg->isVisible() || !dlg->windowTitle().startsWith(QLatin1String("Fixture Properties")))
                    continue;
                settle(200);
                QTabWidget *tabs = dlg->findChild<QTabWidget *>(QStringLiteral("fixturePropertiesTabs"));
                if (tabs == nullptr)
                {
                    err = QStringLiteral(" no tabs");
                    dlg->reject();
                    return;
                }
                const QList<std::pair<const char *, QStringList>> pictures = {
                    { "place-face", { "fixtureFace" } },
                    { "aim-beam", { "fixtureAim", "fixtureAimReadout", "fixtureAimDown" } } };
                for (const auto &pic : pictures)
                {
                    HelpShots::Frame f;
                    f.grab = dlg;
                    QList<QWidget *> rows;
                    for (const QString &name : pic.second)
                    {
                        QWidget *c = dlg->findChild<QWidget *>(name);
                        if (c == nullptr || !fixtureRowShown(dlg, c))
                            err += QLatin1Char(' ') + name;
                        else
                            rows << c;
                    }
                    settle(200);
                    // 1 its tab, then its rows.
                    QTabBar *bar = tabs->tabBar();
                    const QRect tab = bar->tabRect(tabs->currentIndex());
                    HelpShots::Callout t;
                    t.number = 1;
                    t.place = HelpShots::Above;
                    t.rect = QRect(bar->mapTo(dlg, tab.topLeft()), tab.size());
                    f.callouts << t;
                    for (QWidget *c : rows)
                        f.callouts << mark(c, f.callouts.size() + 1, HelpShots::Right);
                    f.pad = QMargins(0, 0, 36, 0);
                    save(HelpShots::annotate(dlg->grab().toImage(), f), d, QLatin1String(pic.first));
                }
                dlg->accept();
                return;
            }
            err = QStringLiteral(" no dialog");
        });
        mon->editFixturesProperties({ par->id() });
        QVERIFY2(err.isEmpty(), qPrintable(err));
        doc->resetModified();
    }

    // --- 3.7: Stage Power's Output Rules, and the badges on the three fixtures.
    {
        const QString d = root + QStringLiteral("/lesson-3-7");
        QVERIFY(open(kClassroom));
        Doc *doc = m_app->doc();
        QMap<QString, quint32> ids;
        for (const QString &name : { QStringLiteral("House Lights"), QStringLiteral("Work Lights"),
                                     QStringLiteral("Stage Power") })
        {
            const quint32 at = AddFixture::findAddress(1, doc->fixtures(), doc->inputOutputMap()->universesCount());
            Fixture *f = new Fixture(doc);
            f->setName(name);
            f->setUniverse(at >> 9);
            f->setAddress(at & 0x01FF);
            f->setChannels(1);
            QVERIFY(doc->addFixture(f));
            ids[name] = f->id();
        }
        auto rules = [doc](quint32 id, QList<Fixture::OutputRule> on) {
            OutputRulesDialog dlg(doc, { id });
            for (Fixture::OutputRule r : on)
                dlg.box(r)->setChecked(true);
            return dlg.apply();
        };
        QVERIFY(rules(ids["House Lights"], { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster }));
        QVERIFY(rules(ids["Work Lights"], { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster }));
        {
            OutputRulesDialog dlg(doc, { ids["House Lights"] }, m_app);
            for (Fixture::OutputRule r : { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster })
                dlg.box(r)->setChecked(true);
            QList<HelpShots::Callout> marks;
            int n = 0;
            for (Fixture::OutputRule r : { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster })
                marks << mark(dlg.box(r), ++n, HelpShots::Right);
            dlg.resize(560, dlg.sizeHint().height());
            QVERIFY(shootDialog(&dlg, marks, d, "output-rules-house"));
        }
        {
            OutputRulesDialog dlg(doc, { ids["Stage Power"] }, m_app);
            for (Fixture::OutputRule r : { Fixture::Switch, Fixture::ExemptBlackout, Fixture::ExemptGrandMaster, Fixture::OnAtOpen })
                dlg.box(r)->setChecked(true);
            QList<HelpShots::Callout> marks;
            int n = 0;
            for (Fixture::OutputRule r : { Fixture::ExemptBlackout, Fixture::ExemptGrandMaster, Fixture::Switch, Fixture::OnAtOpen })
                marks << mark(dlg.box(r), ++n, HelpShots::Right);
            dlg.resize(560, dlg.sizeHint().height());
            QVERIFY(shootDialog(&dlg, marks, d, "output-rules"));
            QVERIFY(dlg.apply());
        }
        FixtureManager *fm = FixtureManager::instance();
        toTab(fm);
        fm->updateView();
        settle(200);
        QTreeWidgetItem *row = fm->m_fixtures_tree->fixtureItem(ids["Stage Power"]);
        QVERIFY(row != nullptr);
        for (QTreeWidgetItem *up = row->parent(); up != nullptr; up = up->parent())
            up->setExpanded(true);
        fm->m_fixtures_tree->setCurrentItem(row);
        fm->m_fixtures_tree->scrollToItem(row);
        fm->slotSelectionChanged();
        settle(300);
        HelpShots::Frame f;
        f.grab = m_app;
        f.callouts << markRect(fm->m_fixtures_tree->viewport(), fm->m_fixtures_tree->visualItemRect(row), m_app, 1);
        QVERIFY2(shoot(f, d, "fixtures-badges"), qPrintable(s_shotWhy));
        doc->resetModified();
    }

    // --- 3.10: the wizard's Special circuits page, Cyc Blue set back to Normal.
    {
        const QString d = root + QStringLiteral("/lesson-3-10");
        m_app->doc()->resetModified();
        m_app->clearDocument();
        settle(50);
        Doc *doc = m_app->doc();
        EosImportWizard w(m_app, doc, kShows + QStringLiteral("/classroom-eos.asc"));
        w.setRemember(false);
        w.resize(900, 620);
        w.show();
        settle(200);
        w.next();
        w.next();
        settle(300);
        QVERIFY(w.currentPage() != nullptr);
        qInfo().noquote() << "[3.10] wizard page:" << w.currentPage()->title();
        QCOMPARE(w.currentPage()->title(), QStringLiteral("Special circuits"));
        // As step 4 has it (Cyc Blue read as Backstage / hall), then as step 5 leaves it.
        QVERIFY(shootDialog(&w, { mark(w.currentPage()->findChild<QTableWidget *>(), 1, HelpShots::Right) }, d, "special-circuits"));
        w.setCircuitRoles({ 5 }, EosCircuit::Normal);
        settle(300);
        QVERIFY(shootDialog(&w, { mark(w.currentPage()->findChild<QTableWidget *>(), 1, HelpShots::Right), mark(w.currentPage()->findChild<QComboBox *>(), 2, HelpShots::Above) }, d, "special-circuits-normal"));
        doc->resetModified();
    }
}

void CourseShow_Test::levelThreePictures()
{
    // Lessons 3.5, 3.8 and 3.9's pictures, taken at the steps their pages
    // number; set COURSE_SHOTS to docs/course/images (3.6's are taken by
    // lessonFocusAndCalibration).
    const QString root = qEnvironmentVariable("COURSE_SHOTS");
    if (root.isEmpty())
        QSKIP("set COURSE_SHOTS to the course's images folder");
    m_app->setTheme(App::ThemeBlue);
    m_app->resize(1280, 800);
    auto expandAll = [](ShowTreeView *v) {
        for (QTreeWidgetItemIterator it(v->tree()); *it; ++it)
            (*it)->setExpanded(true);
    };
    auto toRun = [this]() {
        CueRunner *run = runTab(m_app);
        m_app->m_tab->setCurrentWidget(run);
        settle(300);
        return run;
    };

    // --- 3.5: Follow timecode on the list, a time on a cue, the times on the Run tab.
    {
        const QString d = root + QStringLiteral("/lesson-3-5");
        QVERIFY(open(levelThreeFile(5, "start")));
        Doc *doc = m_app->doc();
        ShowTreeView *v = showTree();
        expandAll(v);
        QVERIFY(v->selectNode(listNamed(doc, QStringLiteral("01-Everybody Scream"))->id));
        settle(100);
        layOutForShot(v);
        QVERIFY(v->m_listFollowTc != nullptr && v->m_listFollowTc->isVisible());
        v->m_listFollowTc->click();
        settle(100);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(v->m_listFollowTc, 1);
            QVERIFY2(shoot(f, d, "follow-timecode"), qPrintable(s_shotWhy));
        }
        QVERIFY(v->selectNode(cueNumbered(doc, "1.0.1")));
        settle(100);
        layOutForShot(v);
        QVERIFY(clickCueTabOf(v, v->m_cueTc));
        QVERIFY(v->m_cueTc != nullptr && v->m_cueTc->isVisible());
        v->m_cueTc->setText(QStringLiteral("00:00:10:00"));
        QTest::keyClick(v->m_cueTc, Qt::Key_Return);
        settle(100);
        if (QScrollArea *page = qobject_cast<QScrollArea *>(v->m_cuePage))
            page->ensureWidgetVisible(v->m_cueTc, 0, 120);
        settle(100);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(v->m_cueTc, 1);
            QVERIFY2(shoot(f, d, "cue-time"), qPrintable(s_shotWhy));
        }
        doc->resetModified();
        QVERIFY(open(levelThreeFile(5, "finish")));
        CueRunner *run = toRun();
        // The Timing column wide enough for "fade 2s · at 00:00:10:00".
        run->cueTree()->setColumnWidth(3, 400);
        settle(100);
        {
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << mark(run->cueTree(), 1);
            QVERIFY2(shoot(f, d, "run-times"), qPrintable(s_shotWhy));
        }
    }

    // --- 3.8: Numbering, a song's header with Block, the Lanterns fader, the cue sheet.
    {
        const QString d = root + QStringLiteral("/lesson-3-8");
        QVERIFY(open(levelThreeFile(8, "start")));
        Doc *doc = m_app->doc();
        ShowTreeView *v = showTree();
        expandAll(v);
        QVERIFY(v->selectNode(doc->showTree()->productions().first().id));
        settle(100);
        layOutForShot(v);
        QComboBox *num = stFind<QComboBox>(v, "stProdNumbering");
        QVERIFY(num != nullptr && num->isVisible());
        const int at = num->findData(int(ShowTree::Numbering::ShowPartIteration));
        QVERIFY(at >= 0);
        num->setCurrentIndex(at);
        emit num->activated(at);
        settle(100);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(num, 1, HelpShots::Above);
            QVERIFY2(shoot(f, d, "numbering"), qPrintable(s_shotWhy));
        }
        doc->resetModified();

        QVERIFY(open(levelThreeFile(8, "finish")));
        doc = m_app->doc();
        v = showTree();
        expandAll(v);
        QTreeWidgetItem *head = sectionRow(v, QStringLiteral("2"));
        QVERIFY(head != nullptr);
        v->tree()->setCurrentItem(head);
        settle(100);
        layOutForShot(v);
        QVERIFY(v->m_sectionBlock != nullptr && v->m_sectionBlock->isVisible());
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << markRect(v->tree()->viewport(), v->tree()->visualItemRect(head), m_app, 1)
                       << mark(v->m_sectionBlock, 2);
            QVERIFY2(shoot(f, d, "section-block"), qPrintable(s_shotWhy));
        }
        CueRunner *run = toRun();
        run->cueTree()->setColumnWidth(3, 400);
        settle(100);
        GroupMasterStrip *strip = run->findChild<GroupMasterStrip *>();
        QVERIFY(strip != nullptr && strip->isVisible());
        {
            HelpShots::Frame f;
            f.grab = m_app;
            f.callouts << mark(strip, 1) << mark(run->cueTree(), 2);
            QVERIFY2(shoot(f, d, "group-master"), qPrintable(s_shotWhy));
        }
        {
            m_app->m_tab->setCurrentWidget(v);
            settle(100);
            CueSheetDialog dlg(doc, doc->showTree()->productions().first().id, m_app);
            dlg.resize(900, 600);
            dlg.show();
            settle(200);
            HelpShots::Frame f;
            f.grab = &dlg;
            /* The buttons' numbers under them, in a margin: over them is the
               sheet, whose last row they hid. */
            f.pad = QMargins(0, 0, 0, 26);
            f.callouts << mark(dlg.findChild<QWidget *>("cueSheetPage"), 1, HelpShots::Above)
                       << mark(dlg.findChild<QWidget *>("cueSheetView"), 2)
                       << mark(dlg.findChild<QWidget *>("cueSheetPdf"), 3, HelpShots::Below)
                       << mark(dlg.findChild<QWidget *>("cueSheetCallingScript"), 4, HelpShots::Below);
            QVERIFY2(shoot(f, d, "cue-sheet"), qPrintable(s_shotWhy));
            dlg.setPage(CueSheetDialog::TrackingPage);
            settle(200);
            QVERIFY2(shoot(f, d, "tracking-sheet"), qPrintable(s_shotWhy));
            dlg.close();
        }
        doc->resetModified();
    }

    // --- 3.9: Show Review on the faulty show, why a light is dark, Solo on a layer.
    {
        const QString d = root + QStringLiteral("/lesson-3-9");
        QVERIFY(open(levelThreeFile(9, "start")));
        Doc *doc = m_app->doc();
        ShowTreeView *v = showTree();
        QVERIFY(ShowReviewPanel::canOpenShared());
        ShowReviewPanel *panel = ShowReviewPanel::openShared();
        QVERIFY(panel != nullptr);
        panel->recheck();
        panel->resize(900, 520);
        settle(300);
        QVERIFY(panel->selectCheck(QStringLiteral("CUE-02")));
        settle(100);
        {
            HelpShots::Frame f;
            f.grab = panel;
            // The buttons' numbers under them, in a margin: over them is the list's last row.
            f.pad = QMargins(0, 0, 0, 26);
            f.callouts << mark(panel->tree(), 1) << mark(panel->fixButton(), 2, HelpShots::Below)
                       << mark(panel->acceptButton(), 3, HelpShots::Below);
            QVERIFY2(shoot(f, d, "show-review"), qPrintable(s_shotWhy));
        }
        panel->close();

        expandAll(v);
        QVERIFY(v->selectNode(cueNumbered(doc, "2.0.1")));
        settle(200);
        quint32 id = Fixture::invalidId();
        for (Fixture *fx : doc->fixtures())
            if (fx->name() == QLatin1String("Lantern 1"))
                id = fx->id();
        QVERIFY(id != Fixture::invalidId());
        QTRY_COMPARE_WITH_TIMEOUT(outputValue(doc, "Lantern 1", "Master Dimmer"), 0, kRigWait);
        WhyOnPanel *why = WhyOnPanel::showFor(doc, id, 0xFFFFFFFF, m_app, QPoint(200, 200));
        QVERIFY(why != nullptr);
        why->resize(560, 360);
        settle(300);
        {
            HelpShots::Frame f;
            f.grab = why;
            QVERIFY(save(HelpShots::annotate(why->grab().toImage(), f), d, "why-not-on"));
        }
        why->close();
        doc->resetModified();

        QVERIFY(open(levelThreeFile(9, "finish")));
        doc = m_app->doc();
        v = showTree();
        expandAll(v);
        const quint32 cue = cueNumbered(doc, "2.0.1");
        quint32 cycLayer = ShowTree::invalidId();
        for (const Production &p : doc->showTree()->productions())
            for (const CueList &l : p.lists)
                for (const Cue &c : l.cues)
                    if (c.id == cue)
                        for (const Layer &ly : c.layers)
                            if (doc->showTree()->targetLabel(ly.target) == QLatin1String("TrussC-RGB"))
                                cycLayer = ly.id;
        QVERIFY(cycLayer != ShowTree::invalidId());
        QVERIFY(v->selectNode(cycLayer, cue));
        settle(200);
        layOutForShot(v);
        QToolButton *solo = stFind<QToolButton>(v, "stLayerSolo");
        QToolButton *play = stFind<QToolButton>(v, "stLayerPlay");
        QVERIFY(solo != nullptr && solo->isVisible() && play != nullptr);
        solo->click();
        settle(200);
        {
            HelpShots::Frame f = showTreeFrame(m_app, v);
            f.callouts << mark(solo, 1, HelpShots::Right) << mark(play, 2, HelpShots::Left);
            QVERIFY2(shoot(f, d, "solo-layer"), qPrintable(s_shotWhy));
        }
        solo->click();
        doc->resetModified();
    }
}

/* Lesson 2.8 (optional), typing the show: the lines the student page has
   the class type, part by part. The page shows these exact lines; a change
   to one is a change to both. */
const QList<QPair<QString, QStringList>> kTypingParts = {
    { "2 Lesson 1.1, typed", {
        "production \"Spring Show\"",
        "list \"01-Everybody Scream\"",
        "cue + \"Pose\"",
        "TrussC-RGB colour Blue dimmer Full",
        "cue + \"Verse\"",
        "StepTops colour \"Warm White\" dimmer 75",
        "cue + \"Chorus\"",
        "Steps colour Magenta dimmer Full" } },
    { "4 Tracking", {
        "cue + \"Scream\"",
        "TrussC-RGB colour Red",
        "release Steps",
        "cue + \"Bridge\" block",
        "Lanterns colour Amber dimmer Half" } },
    { "5 Timing", {
        "cue 1.0.0",
        "fade 3",
        "cue 1.0.2",
        "fade in 0 out 2",
        "cue 1.0.3",
        "hold 4" } },
    { "6 Your own values", {
        "cue 1.0.4",
        "cue + \"Dance Break\" block",
        "Steps, StepTops colour #ff6600 dimmer 30",
        "TrussW-RGB TrussC-RGB colour Cyan dimmer Full" } },
    { "7 Aim, and a hit", {
        "cue + \"Solo\" block",
        "AT-Spots colour White dimmer Full aim \"Soloist DS\"",
        "TrussC-RGB colour Blue dimmer 25",
        "target Soloist DS to DSC",
        "hit \"Red Stab\"",
        "Lanterns colour Red dimmer Full",
        "vcpage" } },
};

/* What the class's lines make: Lesson 1.1's three cues, then the Scream,
   Bridge, Dance Break and Solo. */
const QStringList kTypingResult = {
    "Spring Show (current) / 01-Everybody Scream (Tracking)",
    "1.0.0 Pose: TrussC-RGB [Colour Blue, Dimmer Full]",
    "1.0.1 Verse: StepTops [Colour Warm White, Dimmer 75%]",
    "1.0.2 Chorus: Steps [Colour Magenta, Dimmer Full]",
    "1.0.3 Scream: TrussC-RGB [Colour Red]; Steps []",
    "1.0.4 Bridge: Lanterns [Colour Amber, Dimmer Half]",
    "1.0.5 Dance Break: Steps [Colour Orange Red #ff6600, Dimmer 30%]; "
        "StepTops [Colour Orange Red #ff6600, Dimmer 30%]; TrussW-RGB + TrussC-RGB [Colour Cyan, Dimmer Full]",
    "1.0.6 Solo: AT-Spots [Colour White, Dimmer Full, Position Aim Soloist DS]; TrussC-RGB [Colour Blue, Dimmer 25%]",
};

void CourseShow_Test::lessonTypingTheShow()
{
    const QString shots = qEnvironmentVariable("COURSE_SHOTS");
    const QString dir = shots + QStringLiteral("/lesson-2-8");
    if (!shots.isEmpty())
    {
        m_app->setTheme(App::ThemeBlue);
        m_app->resize(1280, 800);
    }
    QVERIFY(open(kL1Start));
    Doc *doc = m_app->doc();
    ShowTreeController *st = doc->showTree();
    ShowTreeView *view = showTree();
    QLineEdit *line = view->commandLine();
    QVERIFY(line != nullptr);
    auto say = [view, line](const QString &what) {
        qInfo().noquote() << "[2.8]" << what << "| line:" << line->text() << "| says:" << view->commandMessage();
    };
    auto picture = [&](const QString &name) {
        if (shots.isEmpty())
            return true;
        HelpShots::Frame f = showTreeFrame(m_app, view);
        f.callouts << mark(line, 1);
        return shoot(f, dir, name);
    };
    auto type = [line](const QString &text, Qt::Key key) {
        line->setText(text);
        QTest::keyClick(line, key);
        settle(30);
    };
    auto run = [&](const QString &cmd) {
        const bool ok = view->runCommand(cmd);
        settle(20);
        say(QStringLiteral("%1 %2").arg(ok ? "ran" : "REFUSED", cmd));
        return ok;
    };

    // --- Part 1: the line, help, help cue, Esc.
    view->focusCommandLine();
    QVERIFY(run(QStringLiteral("help")));
    QVERIFY(view->isHelpShown());
    const QString help = QTextDocumentFragment::fromHtml(view->helpOutput()).toPlainText();
    for (const char *w : { "production", "list", "section", "cue", "colour", "dimmer", "fade", "hold",
                           "release", "aim", "hit", "vcpage", "undo" })
        QVERIFY2(help.contains(QLatin1String(w)), w);
    QVERIFY2(picture(QStringLiteral("help")), qPrintable(s_shotWhy));
    QVERIFY(run(QStringLiteral("help cue")));
    QVERIFY(QTextDocumentFragment::fromHtml(view->helpOutput()).toPlainText().contains("cue + \"Chorus\""));
    QTest::keyClick(line, Qt::Key_Escape);
    settle(20);
    QVERIFY(!view->isHelpShown());

    for (const auto &part : kTypingParts)
    {
        for (const QString &cmd : part.second)
            QVERIFY2(run(cmd), qPrintable(part.first + ": " + cmd + " -> " + view->commandMessage()));
        if (!part.first.startsWith(QLatin1Char('2')))
            continue;

        // --- After Part 2: Lesson 1.1's three cues.
        QCOMPARE(describe(doc), kTypingResult.mid(0, 4));
        QVERIFY2(picture(QStringLiteral("typed-cues")), qPrintable(s_shotWhy));

        // --- Where you are: the prompt, up to the song and down again.
        const QLabel *prompt = view->findChild<QLabel *>(QStringLiteral("stCommandPrompt"));
        QVERIFY(prompt != nullptr);
        auto at = [prompt](const char *path) { return prompt->toolTip().contains(QLatin1String(path) + QLatin1Char('\n')); };
        QVERIFY2(at("/Spring Show/01-Everybody Scream/1/1.0.2/Steps"), qPrintable(prompt->toolTip()));
        QVERIFY(view->selectNode(cueNumbered(doc, "1.0.1")));
        QVERIFY2(at("/01-Everybody Scream/1/1.0.1"), qPrintable(prompt->toolTip()));
        QVERIFY(run(QStringLiteral("cd ../2/Steps")));
        QVERIFY2(at("/01-Everybody Scream/1/1.0.2/Steps"), qPrintable(prompt->toolTip()));
        QVERIFY(run(QStringLiteral("cd ..")));
        QVERIFY2(at("/01-Everybody Scream/1/1.0.2"), qPrintable(prompt->toolTip()));
        QVERIFY(run(QStringLiteral("cd ..")));
        QVERIFY2(at("/01-Everybody Scream/1"), qPrintable(prompt->toolTip()));
        QVERIFY(run(QStringLiteral("cue 2")));
        QCOMPARE(view->currentId(), cueNumbered(doc, "1.0.2"));
        QCOMPARE(describe(doc), kTypingResult.mid(0, 4));

        // --- Part 3: Tab, a typo put right, ↑, undo and redo.
        view->focusCommandLine();
        type(QStringLiteral("Tru"), Qt::Key_Tab);
        say(QStringLiteral("Tru + Tab"));
        QCOMPARE(line->text(), QStringLiteral("Truss"));
        const QTreeWidget *choices = m_app->findChild<QTreeWidget *>(QStringLiteral("commandListRows"));
        QVERIFY(choices != nullptr && choices->isVisible());
        QStringList named;
        for (int i = 0; i < choices->topLevelItemCount(); ++i)
            named << choices->topLevelItem(i)->text(0);
        qInfo().noquote() << "[2.8] the list:" << named.join(QStringLiteral(", "));
        QVERIFY2(named.contains(QLatin1String("TrussC-RGB")), qPrintable(named.join(QStringLiteral(", "))));
        QVERIFY2(picture(QStringLiteral("tab")), qPrintable(s_shotWhy));
        QTest::keyClick(line, Qt::Key_Tab);
        settle(20);
        QCOMPARE(line->text(), named.first());
        type(QStringLiteral("Steps colour Mag"), Qt::Key_Tab);
        QCOMPARE(line->text(), QStringLiteral("Steps colour Magenta "));
        type(QStringLiteral("stepz dimer haf"), Qt::Key_Return);
        say(QStringLiteral("typo + Return"));
        QCOMPARE(line->text(), QStringLiteral("Steps dimmer Half"));
        QVERIFY(view->commandMessage().contains(QLatin1String("Did you mean")));
        QCOMPARE(describe(doc).last(), kTypingResult.at(3));         // nothing ran
        QVERIFY2(picture(QStringLiteral("typo")), qPrintable(s_shotWhy));
        QTest::keyClick(line, Qt::Key_Return);
        settle(50);
        QCOMPARE(describe(doc).last(), QStringLiteral("1.0.2 Chorus: Steps [Colour Magenta, Dimmer Half]"));
        line->clear();
        QTest::keyClick(line, Qt::Key_Up, Qt::AltModifier);
        settle(20);
        QCOMPARE(line->text(), QStringLiteral("Steps dimmer Half"));
        line->clear();
        QVERIFY(run(QStringLiteral("undo")));
        QCOMPARE(describe(doc).last(), kTypingResult.at(3));
        QVERIFY(run(QStringLiteral("redo")));
        QCOMPARE(describe(doc).last(), QStringLiteral("1.0.2 Chorus: Steps [Colour Magenta, Dimmer Half]"));
        QVERIFY(run(QStringLiteral("undo")));
        QCOMPARE(describe(doc).last(), kTypingResult.at(3));
    }

    // --- Parts 4 to 7: the cues, their modes and timing, the hit.
    QCOMPARE(describe(doc), kTypingResult);
    QVERIFY(picture(QStringLiteral("finished")));
    auto cue = [doc, st](const char *number) { return st->cue(cueNumbered(doc, number)); };
    QCOMPARE(cue("1.0.0")->fadeIn, 3000u);
    QCOMPARE(cue("1.0.0")->fadeOut, 3000u);
    QCOMPARE(cue("1.0.2")->fadeIn, 0u);
    QCOMPARE(cue("1.0.2")->fadeOut, 2000u);
    QCOMPARE(cue("1.0.3")->hold, 4000u);
    for (const char *n : { "1.0.4", "1.0.5", "1.0.6" })
        QVERIFY2(cue(n)->mode == ShowTree::CueMode::Block, n);
    QVERIFY(describeAll(doc).contains(QStringLiteral("1.0.3 releases Steps")));
    // One palette for each typed value, though two layers took it.
    int orange = 0, thirty = 0;
    for (QLCPalette *p : doc->palettes())
    {
        orange += p->name() == QLatin1String("Orange Red #ff6600");
        thirty += p->name() == QLatin1String("30%");
    }
    QCOMPARE(orange, 1);
    QCOMPARE(thirty, 1);
    // The hit, with its Virtual Console button.
    bool hit = false;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            if (l.looks)
                for (const Cue &c : l.cues)
                    hit = hit || c.name == QLatin1String("Red Stab");
    QVERIFY(hit);
    doc->resetModified();
}

/* Two programs from this one source, each a half of the course (it had
   grown to 210-280 s in one, and Windows CI gives a program 300 s:
   main's 2026-12-07 run timed out). COURSESHOW_PART 1, courseshow_test:
   Level 1 and the lessons beside it; 2, courseshowlevels_test: Level 2
   and Level 3, from levelTwoWithTheMouse on, in the order the header
   declares them. Run with no arguments, a program runs its half; with
   test functions named (test.sh's pictures), it runs those, from either. */
#ifndef COURSESHOW_PART
#define COURSESHOW_PART 1
#endif
static QStringList partFunctions(const QMetaObject *mo, int part)
{
    static const QStringList kSetUp = { "initTestCase", "cleanupTestCase", "init", "cleanup" };
    QStringList first, second;
    bool levels = false;
    for (int i = mo->methodOffset(); i < mo->methodCount(); ++i)
    {
        const QMetaMethod m = mo->method(i);
        const QString name = QString::fromLatin1(m.name());
        if (m.methodType() != QMetaMethod::Slot || m.access() != QMetaMethod::Private
            || m.parameterCount() != 0 || kSetUp.contains(name))
            continue;
        levels = levels || name == QLatin1String("levelTwoWithTheMouse");
        (levels ? second : first) << name;
    }
    return part == 2 ? second : first;
}

int main(int argc, char **argv)
{
    // A home of its own: the definitions a student's computer doesn't have
    // must come from the show itself, and nothing here touches yours.
    QTemporaryDir home;
    qputenv("HOME", home.path().toUtf8());
#ifdef Q_OS_WIN
    qputenv("USERPROFILE", home.path().toUtf8());
#endif
    qputenv("QLC_NO_RECOVERY_PROMPT", "1");
    QApplication app(argc, argv);
    CourseShow_Test test;
    QStringList args;
    for (int i = 0; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    if (args.size() == 1)
        args << partFunctions(test.metaObject(), COURSESHOW_PART);
    return QTest::qExec(&test, args);
}
