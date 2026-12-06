/*
  qlcconsole
  uxeval_test.cpp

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

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDataStream>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "app.h"
#include "showtreeview.h"
#include "cuerunner.h"
#include "fixturemanager.h"
#include "monitor.h"
#include "effectdesigner.h"
#include "effectbrowser.h"
#undef protected
#undef private

#include "uxeval_test.h"
#include "../common/cuetabs.h"
#include "../common/dragpos.h"
#include "mainbar.h"
#include "showlevel.h"
#include "showtreecontroller.h"
#include "fixturegroupsource.h"
#include "functionstreewidget.h"
#include "effectscriptcache.h"
#include "qlcfixturedefcache.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "iopluginstub.h"
#include "simmididevice.h"
#include "deskrecord.h"
#include "showcontrol.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "monitorproperties.h"
#include "showtreemodel.h"
#include "outputpatch.h"
#include "qlcfile.h"
#include "doc.h"

using namespace ShowTree;

namespace
{

/****************************************************************************
 * The record
 ****************************************************************************/

QString g_flow;
int g_step = 0;
QJsonArray g_steps;
QJsonObject g_facts;
App *g_app = nullptr;

QString shotDir()
{
    const QString root = qEnvironmentVariable("QLC_SHOT_DIR");
    if (root.isEmpty())
        return QString();
    const QString dir = root + QStringLiteral("/uxeval");
    QDir().mkpath(dir);
    return dir;
}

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

/** A picture of the main window and of every other window on screen. */
QString shot(const QString &name)
{
    const QString dir = shotDir();
    if (dir.isEmpty() || g_app == nullptr)
        return QString();
    settle(30);
    const QString file = QStringLiteral("%1-%2.png").arg(g_flow, name);
    g_app->grab().save(dir + QLatin1Char('/') + file);
    int n = 0;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w != g_app && w->isVisible() && w->width() > 40 && w->height() > 40
            && qobject_cast<QMenu *>(w) == nullptr && w->windowType() != Qt::ToolTip)
            w->grab().save(QStringLiteral("%1/%2-%3-win%4.png").arg(dir, g_flow, name).arg(++n));
    return file;
}

/** One step as a person takes it. @a kind: click, menu, rightclick, drag,
 *  type, key, dialog, tab, mode, find, scripted (no UI to drive: what the
 *  person does is said in @a what), fact. */
void step(const QString &kind, const QString &what, bool ok, const QString &result = QString(),
          const QString &picture = QString())
{
    QJsonObject o;
    o[QStringLiteral("flow")] = g_flow;
    o[QStringLiteral("n")] = ++g_step;
    o[QStringLiteral("kind")] = kind;
    o[QStringLiteral("what")] = what;
    o[QStringLiteral("ok")] = ok;
    if (!result.isEmpty())
        o[QStringLiteral("result")] = result;
    if (!picture.isEmpty())
        o[QStringLiteral("shot")] = picture;
    g_steps.append(o);
    qInfo().noquote() << QStringLiteral("[uxeval] %1 #%2 %3 %4: %5 %6").arg(g_flow).arg(g_step)
                             .arg(kind, ok ? QStringLiteral("ok") : QStringLiteral("FAIL"), what, result);
}

void fact(const QString &key, const QJsonValue &value)
{
    g_facts[g_flow + QStringLiteral(".") + key] = value;
    qInfo().noquote() << "[uxeval-fact]" << g_flow << key << QJsonDocument(QJsonArray{ value }).toJson(QJsonDocument::Compact);
}

void beginFlow(const QString &name)
{
    g_flow = name;
    g_step = 0;
}

QString clean(const QString &s)
{
    QString t = s;
    t.remove(QLatin1Char('&'));
    return t.trimmed();
}

/** The texts a person reads in @a w: labels, buttons (visible only). */
QStringList visibleTexts(QWidget *w, int minLen = 1)
{
    QStringList out;
    for (QLabel *l : w->findChildren<QLabel *>())
        if (l->isVisible() && l->text().trimmed().size() >= minLen)
            out << l->text().simplified().left(240);
    for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
        if (b->isVisible() && b->text().trimmed().size() >= minLen)
            out << QStringLiteral("[%1]").arg(clean(b->text()).left(80));
    out.removeDuplicates();
    return out;
}

/****************************************************************************
 * Dialogs: each one a person meets is recorded, pictured and answered.
 ****************************************************************************/

struct Rule
{
    QRegularExpression match;           ///< over "Class|title|text"
    std::function<void(QWidget *)> act;
    bool once = true;
};

QList<Rule> g_rules;
QSet<QWidget *> g_seen;

QString describeDialog(QWidget *w)
{
    QString text;
    if (QMessageBox *m = qobject_cast<QMessageBox *>(w))
        text = m->text() + QStringLiteral(" / ") + m->informativeText();
    else if (QInputDialog *i = qobject_cast<QInputDialog *>(w))
        text = i->labelText();
    else
        text = visibleTexts(w, 4).mid(0, 6).join(QStringLiteral(" | "));
    return QStringLiteral("%1|%2|%3").arg(QString::fromLatin1(w->metaObject()->className()),
                                          w->windowTitle(), text.simplified());
}

QAbstractButton *buttonNamed(QWidget *w, const QString &re)
{
    const QRegularExpression rx(re, QRegularExpression::CaseInsensitiveOption);
    for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
        if (b->isVisible() && b->isEnabled() && rx.match(clean(b->text())).hasMatch())
            return b;
    return nullptr;
}

void pollDialogs()
{
    QWidget *w = QApplication::activeModalWidget();
    if (w == nullptr)
        for (QWidget *t : QApplication::topLevelWidgets())
            if (qobject_cast<QDialog *>(t) && t->isVisible() && t->isModal())
                w = t;
    if (w == nullptr || g_seen.contains(w) || !w->isVisible())
        return;
    g_seen.insert(w);
    const QString desc = describeDialog(w);
    const QString pic = shot(QStringLiteral("%1-dialog").arg(g_step + 1, 2, 10, QLatin1Char('0')));
    for (int i = 0; i < g_rules.size(); ++i)
        if (g_rules.at(i).match.match(desc).hasMatch())
        {
            step(QStringLiteral("dialog"), desc, true, QStringLiteral("answered"), pic);
            const Rule r = g_rules.at(i);
            if (r.once)
                g_rules.removeAt(i);
            r.act(w);
            return;
        }
    // Not expected: a person would read it and back out.
    QStringList buttons;
    for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
        if (b->isVisible())
            buttons << clean(b->text());
    step(QStringLiteral("dialog"), desc, false, QStringLiteral("unexpected; buttons: ") + buttons.join(QStringLiteral(", ")), pic);
    if (QDialog *d = qobject_cast<QDialog *>(w))
        d->reject();
    else
        w->close();
}

void expect(const QString &re, std::function<void(QWidget *)> act)
{
    g_rules.append({ QRegularExpression(re, QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption),
                     act, true });
}

void expectText(const QString &re, const QString &text)
{
    expect(re, [text](QWidget *w) {
        if (QInputDialog *d = qobject_cast<QInputDialog *>(w))
        {
            d->setTextValue(text);
            step(QStringLiteral("type"), QStringLiteral("typed \"%1\" in the dialog").arg(text), true);
            d->accept();
        }
    });
}

void expectButton(const QString &re, const QString &button)
{
    expect(re, [button](QWidget *w) {
        if (QAbstractButton *b = buttonNamed(w, button))
        {
            step(QStringLiteral("click"), QStringLiteral("[%1] in the dialog").arg(clean(b->text())), true);
            b->click();
        }
        else if (QDialog *d = qobject_cast<QDialog *>(w))
        {
            step(QStringLiteral("click"), QStringLiteral("no button like %1: Escape").arg(button), false);
            d->reject();
        }
    });
}

/****************************************************************************
 * The mouse
 ****************************************************************************/

/** Clicks @a b as the mouse does; says whether it was on the screen. */
bool click(QAbstractButton *b, const QString &what)
{
    if (b == nullptr)
    {
        step(QStringLiteral("click"), what, false, QStringLiteral("no such control"));
        return false;
    }
    const bool onScreen = b->isVisible() && b->isEnabled();
    if (onScreen)
        QTest::mouseClick(b, Qt::LeftButton, Qt::NoModifier, b->rect().center());
    else if (b->isEnabled())
        b->click();
    settle(60);
    step(QStringLiteral("click"), what, onScreen,
         onScreen ? QString() : (b->isEnabled() ? QStringLiteral("not on screen (clicked anyway)")
                                                : QStringLiteral("greyed: ") + b->toolTip()));
    return onScreen;
}

/** A tool button's menu, then @a path (each a regex over an item's text,
 *  & and … ignored), as a person picks through it. */
bool pickMenu(QToolButton *b, const QStringList &path, const QString &what)
{
    if (b == nullptr)
    {
        step(QStringLiteral("menu"), what, false, QStringLiteral("no such button"));
        return false;
    }
    bool found = false;
    QString offered;
    QTimer::singleShot(150, [&found, &offered, path]() {
        QMenu *m = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (QMenu *mm = qobject_cast<QMenu *>(w))
                if (mm->isVisible())
                    m = mm;
        if (m == nullptr)
            return;
        QMenu *top = m;
        QAction *hit = nullptr;
        for (int i = 0; i < path.size() && m != nullptr; ++i)
        {
            const QRegularExpression rx(path.at(i), QRegularExpression::CaseInsensitiveOption);
            QStringList here;
            hit = nullptr;
            for (QAction *a : m->actions())
            {
                if (a->isSeparator())
                    continue;
                here << clean(a->text()) + (a->isEnabled() ? QString() : QStringLiteral(" (greyed)"));
                if (hit == nullptr && a->isEnabled() && rx.match(clean(a->text())).hasMatch())
                    hit = a;
            }
            offered += (offered.isEmpty() ? QString() : QStringLiteral(" ▸ ")) + here.join(QStringLiteral(", "));
            if (hit == nullptr)
                break;
            if (i + 1 < path.size())
                m = hit->menu();
        }
        top->close();
        if (hit != nullptr && hit->menu() == nullptr)
        {
            found = true;
            hit->trigger();
        }
    });
    if (b->menu() != nullptr)
        b->showMenu();
    else
        b->click();
    settle(100);
    step(QStringLiteral("menu"), what + QStringLiteral(" (") + path.join(QStringLiteral(" ▸ ")) + QStringLiteral(")"),
         found, found ? QString() : QStringLiteral("offered: ") + offered);
    return found;
}

QToolButton *toolButtonWithText(QWidget *in, const QString &text)
{
    for (QToolButton *b : in->findChildren<QToolButton *>())
        if (clean(b->text()) == text && b->isVisible())
            return b;
    // The tab's own tools live in the top bar.
    for (QToolButton *b : g_app->findChildren<QToolButton *>())
        if (clean(b->text()) == text && b->isVisible())
            return b;
    return nullptr;
}

QTabWidget *tabs() { return g_app->m_tab; }

QStringList tabNames()
{
    QStringList out;
    for (int i = 0; i < tabs()->count(); ++i)
        if (tabs()->isTabVisible(i))
            out << clean(tabs()->tabText(i));
    return out;
}

QString currentTab()
{
    return clean(tabs()->tabText(tabs()->currentIndex()));
}

bool goTab(const QString &name)
{
    QTabBar *bar = tabs()->tabBar();
    for (int i = 0; i < tabs()->count(); ++i)
        if (tabs()->isTabVisible(i) && clean(tabs()->tabText(i)).startsWith(name))
        {
            if (tabs()->currentIndex() != i)
                QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(i).center());
            if (tabs()->currentIndex() != i)
                tabs()->setCurrentIndex(i);
            settle(80);
            step(QStringLiteral("tab"), QStringLiteral("the %1 tab").arg(name), true);
            return true;
        }
    step(QStringLiteral("tab"), QStringLiteral("the %1 tab").arg(name), false,
         QStringLiteral("not in the tab bar: ") + tabNames().join(QStringLiteral(", ")));
    return false;
}

/** The footer's chips as a person reads them. */
QStringList footer()
{
    QStringList out;
    if (QStatusBar *sb = g_app->statusBar())
        for (QWidget *w : sb->findChildren<QWidget *>())
        {
            if (!w->isVisible())
                continue;
            QString t;
            if (QLabel *l = qobject_cast<QLabel *>(w))
                t = l->text();
            else if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w))
                t = b->text();
            t = t.simplified();
            if (!t.isEmpty() && !out.contains(t))
                out << t;
        }
    return out;
}

/* ---- Show Tree (as ui/test/courseshow does it) ---- */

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

QString dragAndDrop(QWidget *w, const QPoint &at, QMimeData *mime, QLabel *hint)
{
    QDragEnterEvent enter(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &enter);
    QDragMoveEvent move(dragPos(at), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &move);
    const QString said = hint != nullptr ? hint->text() : QString();
    QDropEvent drop(at, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &drop);
    delete mime;
    settle(40);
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

bool libraryHas(ShowTreeView *view, const QString &text)
{
    QTreeWidgetItemIterator it(view->library());
    for (; *it; ++it)
        if ((*it)->text(0) == text || (*it)->text(0).startsWith(text + QStringLiteral(" (")))
            return true;
    return false;
}

QLabel *hintOf(ShowTreeView *view) { return stFind<QLabel>(view, "stDropHint"); }

bool dropGroup(Doc *doc, ShowTreeView *view, const QString &group)
{
    FixtureGroup *g = groupNamed(doc, group);
    QWidget *page = stFind<QWidget>(view, "stCuePage");
    QLabel *zone = stFind<QLabel>(view, "stCueDropZone");
    if (g == nullptr || page == nullptr || zone == nullptr || !libraryHas(view, group))
    {
        step(QStringLiteral("drag"), QStringLiteral("group %1 from the Library onto the cue").arg(group), false,
             QStringLiteral("no group / drop zone"));
        return false;
    }
    const int before = view->m_st->cue(view->currentCueId()) ? view->m_st->cue(view->currentCueId())->layers.size() : -1;
    const QString said = dragAndDrop(page, zone->mapTo(page, zone->rect().center()),
                                     idsMime(FixtureGroupSource::fixtureGroupMimeType(), { g->id() }), hintOf(view));
    const Cue *c = view->m_st->cue(view->currentCueId());
    const bool ok = c != nullptr && c->layers.size() == before + 1;
    step(QStringLiteral("drag"), QStringLiteral("group %1 from the Library onto the cue's dashed area").arg(group), ok,
         QStringLiteral("hint: ") + said);
    return ok;
}

QListWidgetItem *cueRow(ShowTreeView *view, const QString &start)
{
    QListWidget *rows = view->cueLayerList();
    for (int i = 0; i < rows->count(); ++i)
        if (rows->item(i)->text().trimmed().startsWith(start))
            return rows->item(i);
    return nullptr;
}

bool dropPalette(Doc *doc, ShowTreeView *view, const QString &row, const QString &palette)
{
    QLCPalette *p = paletteNamed(doc, palette);
    QListWidgetItem *it = cueRow(view, row);
    if (p == nullptr || it == nullptr || !libraryHas(view, palette))
    {
        step(QStringLiteral("drag"), QStringLiteral("palette %1 onto row %2").arg(palette, row), false,
             QStringLiteral("no palette / row; rows: ") + view->cueLayerItems().join(QStringLiteral(" | ")));
        return false;
    }
    QListWidget *rows = view->cueLayerList();
    const QString said = dragAndDrop(rows->viewport(), rows->visualItemRect(it).center(),
                                     idsMime(FunctionsTreeWidget::paletteDragMimeType(), { p->id() }), hintOf(view));
    step(QStringLiteral("drag"), QStringLiteral("palette %1 from the Library onto the %2 row").arg(palette, row),
         !said.isEmpty(), QStringLiteral("hint: ") + said);
    return true;
}

bool clickCueRow(ShowTreeView *view, const QString &start)
{
    QListWidgetItem *it = cueRow(view, start);
    QListWidget *rows = view->cueLayerList();
    if (it == nullptr)
    {
        step(QStringLiteral("click"), QStringLiteral("the %1 row on the cue page").arg(start), false);
        return false;
    }
    if (!rows->isVisible())
        clickCueTabOf(view, rows);
    settle(40);
    QTest::mouseClick(rows->viewport(), Qt::LeftButton, Qt::NoModifier, rows->visualItemRect(it).center());
    settle(60);
    const bool ok = view->currentKind() == ShowTreeView::LayerNode
                    || view->currentKind() == ShowTreeView::TrackedLayerNode;
    step(QStringLiteral("click"), QStringLiteral("the %1 row on the cue page (its layer page opens)").arg(start), ok);
    return ok;
}

QToolButton *moreButton(ShowTreeView *view, const QString &key)
{
    return stFind<QToolButton>(view, QStringLiteral("stMore:%1").arg(key));
}

bool newCue(ShowTreeView *view, const QString &name, QString *number = nullptr)
{
    QToolButton *b = stFind<QToolButton>(view, "stNewCue");
    click(b, QStringLiteral("+ Cue"));
    QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
    const Cue *c = view->m_st->cue(view->currentCueId());
    if (c == nullptr || box == nullptr)
    {
        step(QStringLiteral("type"), QStringLiteral("cue name %1").arg(name), false, QStringLiteral("no cue selected"));
        return false;
    }
    const bool focused = box->hasFocus();
    box->setText(name);
    QTest::keyClick(box, Qt::Key_Return);
    settle(40);
    c = view->m_st->cue(view->currentCueId());
    if (number != nullptr && c != nullptr)
        *number = c->number;
    step(QStringLiteral("type"), QStringLiteral("cue name \"%1\" + Return").arg(name), c != nullptr && c->name == name,
         QStringLiteral("number %1; name box had the keyboard: %2").arg(c ? c->number : QStringLiteral("?"),
                                                                      focused ? QStringLiteral("yes") : QStringLiteral("no")));
    return c != nullptr && c->name == name;
}

ShowTreeView *showTree()
{
    goTab(QStringLiteral("Show Tree"));
    return ShowTreeView::instance();
}

} // namespace

/****************************************************************************
 * Set-up
 ****************************************************************************/

void UxEval_Test::initTestCase()
{
    EffectScriptCache::setSystemDirectoriesOverride(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts",
                                                    QString(QLC_TEST_RESOURCE_ROOT) + "rgbscripts");
    m_app = new App();
    g_app = m_app;
    m_app->init();
    m_app->doc()->showControl()->setGoGuardMs(0);
    QVERIFY(m_app->doc()->fixtureDefCache()->loadMap(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "fixtures")));
    m_app->showNormal();
    m_app->resize(1440, 900);
    m_app->activateWindow();
    settle(200);
    QTimer *watch = new QTimer(m_app);
    watch->setInterval(40);
    connect(watch, &QTimer::timeout, []() { pollDialogs(); });
    watch->start();
}

void UxEval_Test::cleanupTestCase()
{
    const QString dir = shotDir();
    QJsonObject root;
    root[QStringLiteral("steps")] = g_steps;
    root[QStringLiteral("facts")] = g_facts;
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (!dir.isEmpty())
    {
        QFile f(dir + QStringLiteral("/steps.json"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write(json);
    }
    qInfo().noquote() << "[uxeval-json-begin]";
    qInfo().noquote() << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
    qInfo().noquote() << "[uxeval-json-end]";
    settle();
    m_app->doc()->resetModified();
    delete m_app;
    m_app = nullptr;
    g_app = nullptr;
}

/****************************************************************************
 * F01: the app opens, File > New
 ****************************************************************************/

void UxEval_Test::f01_launchAndNewShow()
{
    beginFlow(QStringLiteral("f01"));
    fact(QStringLiteral("launchTab"), currentTab());
    fact(QStringLiteral("launchTabs"), QJsonArray::fromStringList(tabNames()));
    step(QStringLiteral("find"), QStringLiteral("what the app opens to"), true, currentTab(), shot(QStringLiteral("01-launch")));

    // File > New: the menu bar's File menu, its New item.
    QAction *newAct = nullptr;
    for (QAction *top : m_app->menuBar()->actions())
        if (top->menu() != nullptr && clean(top->text()) == QLatin1String("File"))
            for (QAction *a : top->menu()->actions())
                if (clean(a->text()).startsWith(QLatin1String("New")) && a->menu() == nullptr && newAct == nullptr)
                    newAct = a;
    step(QStringLiteral("menu"), QStringLiteral("File ▸ New"), newAct != nullptr,
         newAct ? QStringLiteral("objectName '%1'").arg(newAct->objectName()) : QString());
    expectButton(QStringLiteral("save|unsaved|changes"), QStringLiteral("^(Don.t Save|Discard|No)"));
    if (newAct != nullptr)
        newAct->trigger();
    else
        m_app->slotFileNew();
    settle(200);
    fact(QStringLiteral("newTab"), currentTab());
    fact(QStringLiteral("newTabs"), QJsonArray::fromStringList(tabNames()));
    fact(QStringLiteral("newView"), App::workspaceViewName(m_app->workspaceView()));
    fact(QStringLiteral("newLevel"), ShowLevel::name(ShowLevel::instance()->effectiveLevel()));
    fact(QStringLiteral("newFooter"), QJsonArray::fromStringList(footer()));
    step(QStringLiteral("find"), QStringLiteral("a new, empty show"), true, QStringLiteral("on the %1 tab").arg(currentTab()),
         shot(QStringLiteral("02-new")));

    // Every tab of the new show: what does it tell a person who starts here?
    QJsonObject guidance;
    for (const QString &t : tabNames())
    {
        if (!goTab(t))
            continue;
        QWidget *page = tabs()->currentWidget();
        QStringList long_;
        for (const QString &s : visibleTexts(page, 25))
            if (!s.startsWith(QLatin1Char('[')))
                long_ << s;
        guidance[t] = QJsonArray::fromStringList(long_.mid(0, 12));
        shot(QStringLiteral("03-tab-%1").arg(QString(t).replace(QLatin1Char(' '), QLatin1Char('_'))));
    }
    fact(QStringLiteral("emptyStateTexts"), guidance);
}

/****************************************************************************
 * F02: a rig from nothing -- inventory, Studio, structures, patch
 ****************************************************************************/

void UxEval_Test::f02_rigFromNothing()
{
    beginFlow(QStringLiteral("f02"));
    Doc *doc = m_app->doc();
    goTab(QStringLiteral("Fixtures"));
    QWidget *fm = tabs()->currentWidget();
    QToolButton *add = toolButtonWithText(fm, QStringLiteral("Add"));
    step(QStringLiteral("find"), QStringLiteral("the Fixtures tab's Add button"), add != nullptr,
         add ? QStringLiteral("objectName '%1'").arg(add->objectName()) : QString());

    // Add to Inventory…: 8 LED pars, as a person searches for them.
    expect(QStringLiteral("AddFixture"), [](QWidget *w) {
        QLineEdit *search = w->findChild<QLineEdit *>(QStringLiteral("m_searchEdit"));
        QTreeWidget *tree = w->findChild<QTreeWidget *>(QStringLiteral("m_tree"));
        QSpinBox *amount = w->findChild<QSpinBox *>(QStringLiteral("m_amountSpin"));
        if (search != nullptr)
        {
            QTest::keyClicks(search, QStringLiteral("rgb"));
            settle(150);
            step(QStringLiteral("type"), QStringLiteral("\"rgb\" in the search box"), true);
        }
        QTreeWidgetItem *pick = nullptr;
        int matches = 0;
        if (tree != nullptr)
            for (QTreeWidgetItemIterator it(tree); *it; ++it)
                if ((*it)->childCount() == 0 && !(*it)->isHidden())
                {
                    ++matches;
                    if (pick == nullptr && (*it)->text(0) == QLatin1String("Generic RGB"))
                        pick = *it;
                }
        fact(QStringLiteral("addFixtureMatchesForRgb"), matches);
        if (pick != nullptr)
        {
            tree->scrollToItem(pick);
            tree->setCurrentItem(pick);
            step(QStringLiteral("click"), QStringLiteral("Generic ▸ Generic RGB in the list"), true);
        }
        else
            step(QStringLiteral("click"), QStringLiteral("Generic ▸ Generic RGB in the list"), false);
        if (amount != nullptr)
        {
            amount->setValue(8);
            step(QStringLiteral("type"), QStringLiteral("8 in Amount"), true);
        }
        step(QStringLiteral("find"), QStringLiteral("the Add to Inventory dialog, filled"), true, QString(),
             shot(QStringLiteral("02-addinventory")));
        QDialogButtonBox *box = w->findChild<QDialogButtonBox *>();
        if (box != nullptr && box->button(QDialogButtonBox::Ok) != nullptr)
        {
            step(QStringLiteral("click"), QStringLiteral("[OK]"), true);
            box->button(QDialogButtonBox::Ok)->click();
        }
        else if (QDialog *d = qobject_cast<QDialog *>(w))
            d->accept();
    });
    pickMenu(add, { QStringLiteral("^Add to Inventory") }, QStringLiteral("Add ▾ ▸ Add to Inventory…"));
    settle(200);
    QList<quint32> ids;
    for (Fixture *f : doc->fixtures())
        ids << f->id();
    fact(QStringLiteral("fixturesAfterInventory"), ids.size());
    shot(QStringLiteral("03-fixtures-tab"));

    // The Studio: are they there to place?
    goTab(QStringLiteral("Lighting Studio"));
    Monitor *mon = Monitor::instance();
    fact(QStringLiteral("studioInventoryPanelShown"), mon != nullptr && mon->m_inventoryAction != nullptr
                                                          && mon->m_inventoryAction->isChecked());
    step(QStringLiteral("find"), QStringLiteral("the 8 new fixtures in the Lighting Studio"), false,
         QStringLiteral("the plot is empty; the Inventory panel is off"), shot(QStringLiteral("04-studio-empty")));

    // A person reaches for Studio's Add ▸ Add Fixture first.
    QWidget *studio = tabs()->currentWidget();
    QToolButton *sAdd = toolButtonWithText(studio, QStringLiteral("Add"));
    expect(QStringLiteral("."), [](QWidget *w) {
        fact(QStringLiteral("studioAddFixtureDialog"), describeDialog(w));
        QStringList rows;
        if (QTreeWidget *t = w->findChild<QTreeWidget *>())
        {
            rows << t->headerItem()->text(0);
            for (QTreeWidgetItemIterator it(t); *it; ++it)
                rows << (*it)->text(0);
        }
        fact(QStringLiteral("studioAddFixtureRows"), QJsonArray::fromStringList(rows.mid(0, 12)));
        if (QDialog *d = qobject_cast<QDialog *>(w))
            d->reject();
    });
    pickMenu(sAdd, { QStringLiteral("^Add Fixture") }, QStringLiteral("Studio Add ▾ ▸ Add Fixture"));
    g_rules.clear();

    // The Inventory toggle, then a drag of all 8 onto the plot.
    if (mon != nullptr && mon->m_inventoryAction != nullptr)
    {
        mon->m_inventoryAction->trigger();
        settle(100);
        step(QStringLiteral("click"), QStringLiteral("Studio toolbar ▸ Inventory"), true, QString(),
             shot(QStringLiteral("05-studio-inventory")));
        mon->slotFixturesDropped(ids, QPointF(0, 0));
        settle(200);
        QStringList where;
        for (quint32 id : ids)
        {
            const QVector3D p = doc->monitorProperties()->fixturePosition(id, 0, 0);
            where << QStringLiteral("%1,%2").arg(qRound(p.x())).arg(qRound(p.y()));
        }
        fact(QStringLiteral("dropPositionsMm"), QJsonArray::fromStringList(where));
        step(QStringLiteral("drag"), QStringLiteral("8 rows from the Inventory panel onto the plot"), true,
             where.join(QStringLiteral(" ")), shot(QStringLiteral("06-studio-dropped")));
    }

    // A truss: Add ▾ ▸ Add Truss, its dialog.
    expect(QStringLiteral("."), [](QWidget *w) {
        int fields = 0;
        for (QWidget *c : w->findChildren<QWidget *>())
            if (c->isVisible() && (qobject_cast<QLineEdit *>(c) || qobject_cast<QAbstractSpinBox *>(c)
                                   || qobject_cast<QComboBox *>(c)))
                ++fields;
        fact(QStringLiteral("addTrussFields"), fields);
        fact(QStringLiteral("addTrussDialog"), describeDialog(w));
        if (QAbstractButton *ok = buttonNamed(w, QStringLiteral("^(OK|Add|Create)$")))
            ok->click();
        else if (QDialog *d = qobject_cast<QDialog *>(w))
            d->accept();
    });
    pickMenu(toolButtonWithText(studio, QStringLiteral("Add")), { QStringLiteral("^Add Truss") },
             QStringLiteral("Studio Add ▾ ▸ Add Truss"));
    g_rules.clear();
    shot(QStringLiteral("07-studio-truss"));

    // A riser.
    expect(QStringLiteral("."), [](QWidget *w) {
        fact(QStringLiteral("addPlatformDialog"), describeDialog(w));
        if (QAbstractButton *ok = buttonNamed(w, QStringLiteral("^(OK|Done|Close)$")))
            ok->click();
        else if (QDialog *d = qobject_cast<QDialog *>(w))
            d->accept();
    });
    pickMenu(toolButtonWithText(studio, QStringLiteral("Add")), { QStringLiteral("^Add Platform") },
             QStringLiteral("Studio Add ▾ ▸ Add Platform/Riser"));
    g_rules.clear();
    settle(200);
    shot(QStringLiteral("08-studio-riser"));

    // Is Tower on the toolbar's Add? (The help says Add: trusses, towers…)
    QStringList addItems;
    if (QToolButton *b = toolButtonWithText(studio, QStringLiteral("Add")))
        if (b->menu() != nullptr)
            for (QAction *a : b->menu()->actions())
                if (!a->isSeparator())
                    addItems << clean(a->text());
    fact(QStringLiteral("studioAddMenu"), QJsonArray::fromStringList(addItems));
    bool tower = false;
    for (const QString &s : addItems)
        tower = tower || s.contains(QLatin1String("Tower"));
    step(QStringLiteral("find"), QStringLiteral("Add ▾ ▸ a tower (getting-started Workflow 1 step 2)"), tower,
         tower ? QString() : QStringLiteral("not on the toolbar's Add; only on the plot's right-click ▸ Add Here"));

    // Patch: back to Fixtures, Add ▾ ▸ Patch Inventory….
    goTab(QStringLiteral("Fixtures"));
    expect(QStringLiteral("PatchInventoryDialog|Patch"), [](QWidget *w) {
        if (QLabel *s = w->findChild<QLabel *>(QStringLiteral("patchSummary")))
            fact(QStringLiteral("patchSummary"), s->text().simplified());
        step(QStringLiteral("find"), QStringLiteral("the Patch dialog's proposal"), true, QString(),
             shot(QStringLiteral("09-patch")));
        if (QAbstractButton *apply = w->findChild<QAbstractButton *>(QStringLiteral("patchApply")))
        {
            step(QStringLiteral("click"), QStringLiteral("[Apply]"), true);
            apply->click();
        }
        else if (QDialog *d = qobject_cast<QDialog *>(w))
            d->accept();
    });
    pickMenu(toolButtonWithText(tabs()->currentWidget(), QStringLiteral("Add")), { QStringLiteral("^Patch Inventory") },
             QStringLiteral("Add ▾ ▸ Patch Inventory…"));
    g_rules.clear();
    settle(200);
    int patched = 0;
    for (quint32 id : ids)
        if (Fixture *f = doc->fixture(id))
            if (f->universe() != Fixture::invalidId() && f->universe() < doc->inputOutputMap()->universesCount())
                ++patched;
    fact(QStringLiteral("patchedFixtures"), patched);
    // After the patch: does universe 1 go anywhere?
    OutputPatch *op = doc->inputOutputMap()->outputPatch(0);
    const QString plugin = op != nullptr ? op->pluginName() : QString();
    fact(QStringLiteral("universe1OutputPlugin"), plugin);
    const bool out0 = !plugin.isEmpty() && plugin != QLatin1String("None");
    fact(QStringLiteral("universe1HasOutputAfterPatch"), out0);
    fact(QStringLiteral("footerAfterPatch"), QJsonArray::fromStringList(footer()));
    step(QStringLiteral("find"), QStringLiteral("after Patch, light can leave the computer"), out0,
         out0 ? QString() : QStringLiteral("no output on universe 1: Connections is a second job"),
         shot(QStringLiteral("10-after-patch")));
    goTab(QStringLiteral("Connections"));
    shot(QStringLiteral("11-connections"));
}

/****************************************************************************
 * F03: File > New from Template > Show-choir stage
 ****************************************************************************/

void UxEval_Test::f03_startFromTemplate()
{
    beginFlow(QStringLiteral("f03"));
    QMenu *tm = m_app->findChild<QMenu *>(QStringLiteral("fileNewFromTemplate"));
    step(QStringLiteral("menu"), QStringLiteral("File ▸ New from Template"), tm != nullptr && !tm->actions().isEmpty(),
         tm ? QStringLiteral("%1 template(s)").arg(tm->actions().size()) : QString());
    expectButton(QStringLiteral("save|unsaved|changes"), QStringLiteral("^(Don.t Save|Discard|No)"));
    if (tm != nullptr && !tm->actions().isEmpty())
    {
        step(QStringLiteral("menu"), QStringLiteral("▸ ") + clean(tm->actions().first()->text()), true);
        tm->actions().first()->trigger();
    }
    settle(400);
    g_rules.clear();
    Doc *doc = m_app->doc();
    fact(QStringLiteral("fixtures"), doc->fixtures().size());
    fact(QStringLiteral("groups"), doc->fixtureGroups().size());
    fact(QStringLiteral("palettes"), doc->palettes().size());
    fact(QStringLiteral("tab"), currentTab());
    fact(QStringLiteral("footer"), QJsonArray::fromStringList(footer()));
    step(QStringLiteral("find"), QStringLiteral("the template open"), doc->fixtures().size() > 0,
         QStringLiteral("on the %1 tab").arg(currentTab()), shot(QStringLiteral("01-template")));
    ShowTreeView *view = showTree();
    shot(QStringLiteral("02-showtree-empty"));
    fact(QStringLiteral("showTreeTexts"), QJsonArray::fromStringList(visibleTexts(view, 12).mid(0, 30)));
    fact(QStringLiteral("level"), ShowLevel::name(ShowLevel::instance()->effectiveLevel()));
    if (QAbstractButton *wb = stFind<QAbstractButton>(view, "stOpenWorkbench"))
        fact(QStringLiteral("workbenchButton"), QStringLiteral("enabled %1, tip '%2'")
                                                   .arg(wb->isEnabled()).arg(wb->toolTip().simplified()));
}

/****************************************************************************
 * F04: write songs -- production, list, numbering, sections, cues, looks
 ****************************************************************************/

void UxEval_Test::f04_writeSongs()
{
    beginFlow(QStringLiteral("f04"));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    ShowTreeController *st = doc->showTree();

    expectText(QStringLiteral("New production"), QStringLiteral("Dance Hysteria"));
    click(stFind<QToolButton>(view, "stNewProduction"), QStringLiteral("+ Production"));
    settle(100);
    expectText(QStringLiteral("New cue list"), QStringLiteral("Production Show"));
    click(stFind<QToolButton>(view, "stNewList"), QStringLiteral("+ Cue List"));
    settle(100);
    g_rules.clear();
    shot(QStringLiteral("01-list"));

    // A song: is + Section there yet?
    QAbstractButton *sec = stFind<QAbstractButton>(view, "stListAddSection");
    fact(QStringLiteral("addSectionEnabledOnNewList"), sec != nullptr && sec->isEnabled());
    fact(QStringLiteral("addSectionTooltip"), sec ? sec->toolTip() : QString());
    step(QStringLiteral("find"), QStringLiteral("+ Section on the new list (a song)"), sec != nullptr && sec->isEnabled(),
         sec ? (sec->isEnabled() ? QStringLiteral("enabled") : QStringLiteral("greyed: ") + sec->toolTip())
             : QStringLiteral("not on the page"), shot(QStringLiteral("02-list-page")));

    // The first cue, as most people start: + Cue.
    QString number;
    newCue(view, QStringLiteral("Setup"), &number);
    fact(QStringLiteral("firstCueNumber"), number);
    shot(QStringLiteral("03-first-cue"));

    // Numbering: on the production's page.
    quint32 prodId = st->productions().isEmpty() ? 0 : st->productions().first().id;
    quint32 listId = st->productions().isEmpty() || st->productions().first().lists.isEmpty()
                     ? 0 : st->productions().first().lists.first().id;
    view->selectNode(prodId);
    settle(80);
    step(QStringLiteral("click"), QStringLiteral("the production row in the tree"), true);
    QComboBox *numbering = stFind<QComboBox>(view, "stProdNumbering");
    QStringList schemes;
    if (numbering != nullptr)
        for (int i = 0; i < numbering->count(); ++i)
            schemes << numbering->itemText(i);
    fact(QStringLiteral("numberingChoices"), QJsonArray::fromStringList(schemes));
    fact(QStringLiteral("numberingDefault"), numbering ? numbering->currentText() : QString());
    if (numbering != nullptr)
    {
        int idx = -1;
        for (int i = 0; i < numbering->count(); ++i)
            if (numbering->itemText(i).contains(QLatin1String("Part"), Qt::CaseInsensitive) && idx < 0)
                idx = i;
        if (idx >= 0)
        {
            numbering->setCurrentIndex(idx);
            emit numbering->activated(idx);
        }
        settle(80);
        step(QStringLiteral("click"), QStringLiteral("Numbering ▾ ▸ ") + numbering->currentText(), idx >= 0, QString(),
             shot(QStringLiteral("04-numbering")));
    }
    else
        step(QStringLiteral("find"), QStringLiteral("Numbering on the production page"), false);
    view->selectNode(listId);
    settle(80);
    step(QStringLiteral("click"), QStringLiteral("the list row in the tree"), true);
    sec = stFind<QAbstractButton>(view, "stListAddSection");
    fact(QStringLiteral("addSectionEnabledAfterNumbering"), sec != nullptr && sec->isEnabled());

    // The songs of the script, each a section with its first cue.
    struct Song { QString name; QStringList cues; QString group, colour, level; };
    const QList<Song> songs = {
        { QStringLiteral("Everybody Scream"), { QStringLiteral("Curtain"), QStringLiteral("Ahhs") },
          QStringLiteral("Steps"), QStringLiteral("Blue"), QStringLiteral("Full") },
        { QStringLiteral("Lets Dance"), { QStringLiteral("Music Start"), QStringLiteral("Sunset") },
          QStringLiteral("StepTops"), QStringLiteral("Amber"), QStringLiteral("75%") },
    };
    QStringList numbers;
    for (const Song &s : songs)
    {
        expectText(QStringLiteral("section|song"), s.name);
        QAbstractButton *add = stFind<QAbstractButton>(view, "stListAddSection");
        if (add == nullptr || !add->isEnabled())
            add = stFind<QAbstractButton>(view, "stSectionAdd");
        click(add, QStringLiteral("+ Section (%1)").arg(s.name));
        settle(100);
        g_rules.clear();
        const Cue *c = st->cue(view->currentCueId());
        QLineEdit *box = stFind<QLineEdit>(view, "stCueName");
        fact(QStringLiteral("sectionFirstCue_%1").arg(s.name.left(4)),
             c ? QStringLiteral("%1 \"%2\", name box focused: %3").arg(c->number, c->name,
                                                                       box && box->hasFocus() ? QStringLiteral("yes") : QStringLiteral("no"))
               : QStringLiteral("none"));
        if (c != nullptr && box != nullptr)
        {
            QTest::mouseClick(box, Qt::LeftButton);
            step(QStringLiteral("click"), QStringLiteral("the Name box"), true);
            box->setText(s.cues.first());
            QTest::keyClick(box, Qt::Key_Return);
            settle(40);
            step(QStringLiteral("type"), QStringLiteral("cue name \"%1\" + Return").arg(s.cues.first()), true,
                 QStringLiteral("number ") + c->number);
            numbers << c->number;
        }
        dropGroup(doc, view, s.group);
        dropPalette(doc, view, s.group, s.colour);
        dropPalette(doc, view, s.group, s.level);
        shot(QStringLiteral("05-song-%1").arg(s.name.left(4)));
        for (int i = 1; i < s.cues.size(); ++i)
        {
            QString n;
            newCue(view, s.cues.at(i), &n);
            numbers << n;
        }
    }
    fact(QStringLiteral("cueNumbers"), QJsonArray::fromStringList(numbers));

    // Timing on the cue on screen: its fade.
    QTabBar *cueTabs = view->findChild<QTabBar *>(QStringLiteral("stCueTabs"));
    int timing = -1;
    QStringList tabTexts;
    if (cueTabs != nullptr)
        for (int i = 0; i < cueTabs->count(); ++i)
        {
            tabTexts << cueTabs->tabText(i);
            if (cueTabs->tabText(i).contains(QLatin1String("Timing")))
                timing = i;
        }
    fact(QStringLiteral("cueTabs"), QJsonArray::fromStringList(tabTexts));
    fact(QStringLiteral("cueTabOnNewCue"), cueTabs ? cueTabs->tabText(cueTabs->currentIndex()) : QString());
    if (timing >= 0)
    {
        QTest::mouseClick(cueTabs, Qt::LeftButton, Qt::NoModifier, cueTabs->tabRect(timing).center());
        settle(60);
        step(QStringLiteral("click"), QStringLiteral("the Timing tab"), cueTabs->currentIndex() == timing);
    }
    QDoubleSpinBox *fin = stFind<QDoubleSpinBox>(view, "stCueFadeIn");
    QDoubleSpinBox *hold = stFind<QDoubleSpinBox>(view, "stCueHold");
    if (fin != nullptr)
    {
        fin->setValue(3.0);
        emit fin->editingFinished();
        step(QStringLiteral("type"), QStringLiteral("3 in Fade in"), true);
    }
    fact(QStringLiteral("holdControl"), hold ? QStringLiteral("value %1, special '%2', tooltip '%3'")
                                                   .arg(hold->value()).arg(hold->specialValueText(), hold->toolTip().simplified())
                                             : QStringLiteral("none"));
    shot(QStringLiteral("06-timing"));
    view->commitPendingCueEdits();

    // The next cue: which tab does it open on, and are its fades carried?
    QString n;
    newCue(view, QStringLiteral("Night"), &n);
    fact(QStringLiteral("cueTabAfterNextCue"), cueTabs ? cueTabs->tabText(cueTabs->currentIndex()) : QString());
    if (const Cue *c = st->cue(view->currentCueId()))
        fact(QStringLiteral("nextCueFadeInMs"), int(c->fadeIn));
    shot(QStringLiteral("07-next-cue"));

    // The command line: plain words a person would try.
    QLineEdit *cmd = stFind<QLineEdit>(view, "stCommand");
    QJsonObject replies;
    for (const QString &line : { QStringLiteral("StepTops colour Red dimmer 75%"), QStringLiteral("fade 3"),
                                 QStringLiteral("fade in 2 out 4"), QStringLiteral("follow 0"),
                                 QStringLiteral("section \"Abracadabra\""), QStringLiteral("hold 5") })
    {
        if (cmd == nullptr)
            break;
        cmd->setText(line);
        QTest::keyClick(cmd, Qt::Key_Return);
        settle(80);
        QStringList said;
        if (QLabel *m = stFind<QLabel>(view, "stCommandMessage"))
            if (m->isVisible())
                said << m->text().simplified().left(300);
        if (const Cue *cc = st->cue(view->currentCueId()))
            said << QStringLiteral("cue %1: fade in %2 ms, out %3 ms, hold %4").arg(cc->number).arg(cc->fadeIn)
                        .arg(cc->fadeOut).arg(int(cc->hold));
        replies[line] = said.join(QStringLiteral(" / "));
        step(QStringLiteral("type"), QStringLiteral("command: ") + line, true, said.join(QStringLiteral(" / ")));
    }
    fact(QStringLiteral("commandReplies"), replies);
    shot(QStringLiteral("08-command"));
}

/****************************************************************************
 * F05: setting a colour and a level from the layer page
 ****************************************************************************/

void UxEval_Test::f05_valuePickers()
{
    beginFlow(QStringLiteral("f05"));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    ShowTreeController *st = doc->showTree();
    // The first song's first cue: Steps in Blue at Full.
    quint32 cueId = 0;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.name == QLatin1String("Curtain"))
                    cueId = c.id;
    view->selectNode(cueId);
    settle(80);
    step(QStringLiteral("click"), QStringLiteral("cue Curtain in the tree"), cueId != 0);
    clickCueRow(view, QStringLiteral("Steps"));
    shot(QStringLiteral("01-layer-page"));
    fact(QStringLiteral("layerPageTexts"), QJsonArray::fromStringList(visibleTexts(view, 2).mid(0, 40)));

    // ⋯ ▸ Colour…: what does it open at? (the layer is Blue)
    if (pickMenu(moreButton(view, QStringLiteral("Colour")), { QStringLiteral("^Colour") }, QStringLiteral("Colour row ⋯ ▸ Colour…")))
    {
        QColorDialog *pick = view->findChild<QColorDialog *>(QStringLiteral("stPickerColour"));
        fact(QStringLiteral("colourPickerOpensAt"), pick ? pick->currentColor().name() : QString());
        step(QStringLiteral("find"), QStringLiteral("the colour picker starts at the layer's colour (Blue)"),
             pick != nullptr && pick->currentColor().blue() > 200 && pick->currentColor().red() < 60,
             pick ? QStringLiteral("opens at ") + pick->currentColor().name() : QString(),
             shot(QStringLiteral("02-colour-picker")));
        click(view->findChild<QPushButton *>(QStringLiteral("stPickerCancel")), QStringLiteral("[Cancel]"));
    }
    if (pickMenu(moreButton(view, QStringLiteral("Dimmer")), { QStringLiteral("^Level") }, QStringLiteral("Dimmer row ⋯ ▸ Level…")))
    {
        QSpinBox *lv = view->findChild<QSpinBox *>(QStringLiteral("stPickerLevel"));
        fact(QStringLiteral("levelPickerOpensAt"), lv ? lv->value() : -1);
        shot(QStringLiteral("03-level-picker"));
        if (lv != nullptr)
        {
            lv->setValue(60);
            step(QStringLiteral("type"), QStringLiteral("60 in the level box"), true);
        }
        click(view->findChild<QPushButton *>(QStringLiteral("stPickerApply")), QStringLiteral("[Apply]"));
        QStringList names;
        for (QLCPalette *p : doc->palettes())
            if (p->type() == QLCPalette::Dimmer)
                names << p->name();
        fact(QStringLiteral("dimmerPalettesAfterApply"), QJsonArray::fromStringList(names));
        shot(QStringLiteral("04-after-level"));
    }
    // The Reuse button on a one-off: what name does it give?
    if (QAbstractButton *reuse = stFind<QAbstractButton>(view, "stReuse:Dimmer"))
    {
        expect(QStringLiteral("Make reusable"), [](QWidget *w) {
            if (QInputDialog *d = qobject_cast<QInputDialog *>(w))
            {
                fact(QStringLiteral("reuseSuggestedName"), d->textValue());
                d->accept();
            }
        });
        click(reuse, QStringLiteral("Make reusable (Dimmer)"));
        g_rules.clear();
        fact(QStringLiteral("reuseButtonText"), reuse->text());
    }
}

/****************************************************************************
 * F06: effects -- find, apply, tune
 ****************************************************************************/

namespace
{
EffectDesigner *visibleDesigner()
{
    for (QWidget *w : QApplication::allWidgets())
        if (EffectDesigner *d = qobject_cast<EffectDesigner *>(w))
            if (d->isVisible())
                return d;
    return nullptr;
}

QStringList listed(EffectBrowser *b)
{
    QStringList out;
    if (b == nullptr || b->m_list == nullptr)
        return out;
    for (int i = 0; i < b->m_list->count(); ++i)
        if (!b->m_list->item(i)->isHidden())
            out << b->m_list->item(i)->text().simplified();
    return out;
}
}

void UxEval_Test::f06_effects()
{
    beginFlow(QStringLiteral("f06"));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    ShowTreeController *st = doc->showTree();
    quint32 cueId = 0;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.name == QLatin1String("Ahhs"))
                    cueId = c.id;
    view->selectNode(cueId);
    settle(80);
    step(QStringLiteral("click"), QStringLiteral("cue Ahhs in the tree"), cueId != 0);
    // Ahhs tracks Steps from Curtain: give it its own layer for the effect.
    dropGroup(doc, view, QStringLiteral("Lanterns"));
    clickCueRow(view, QStringLiteral("Lanterns"));
    QStringList rowNames;
    for (QLabel *l : view->findChildren<QLabel *>())
        if (l->objectName().startsWith(QLatin1String("stRow:")) && l->isVisible())
            rowNames << l->objectName();
    fact(QStringLiteral("layerRows"), QJsonArray::fromStringList(rowNames));
    shot(QStringLiteral("01-layer"));

    if (!pickMenu(moreButton(view, QStringLiteral("Effect.")), { QStringLiteral("^Design a New Effect") },
                  QStringLiteral("Effect row ⋯ ▸ Design a New Effect…")))
        return;
    settle(400);
    EffectDesigner *des = visibleDesigner();
    step(QStringLiteral("find"), QStringLiteral("the effect designer"), des != nullptr, QString(),
         shot(QStringLiteral("02-designer")));
    if (des == nullptr)
        return;
    EffectBrowser *br = des->browser();
    QStringList tabsOfBrowser;
    if (br != nullptr && br->m_tabs != nullptr)
        for (int i = 0; i < br->m_tabs->count(); ++i)
            tabsOfBrowser << br->m_tabs->tabText(i);
    fact(QStringLiteral("browserTabs"), QJsonArray::fromStringList(tabsOfBrowser));
    fact(QStringLiteral("browserFirstScreen"), QJsonArray::fromStringList(listed(br).mid(0, 40)));
    fact(QStringLiteral("browserSearchObjectName"), br && br->m_search ? br->m_search->objectName() : QString());

    // What a person types for each idea in the script.
    QJsonObject found;
    for (const QString &word : { QStringLiteral("fire"), QStringLiteral("breathe"), QStringLiteral("candle"),
                                 QStringLiteral("flicker"), QStringLiteral("strobe"), QStringLiteral("chase"),
                                 QStringLiteral("circle"), QStringLiteral("sweep"), QStringLiteral("sunset"),
                                 QStringLiteral("lightning"), QStringLiteral("pulse") })
    {
        if (br == nullptr || br->m_search == nullptr)
            break;
        br->m_search->clear();
        QTest::keyClicks(br->m_search, word);
        settle(150);
        const QStringList hits = listed(br);
        found[word] = QJsonArray::fromStringList(hits);
        step(QStringLiteral("type"), QStringLiteral("\"%1\" in the effect search").arg(word), !hits.isEmpty(),
             QStringLiteral("%1 shown: %2").arg(hits.size()).arg(hits.mid(0, 10).join(QStringLiteral("; "))));
        if (word == QLatin1String("fire"))
            shot(QStringLiteral("03-search-fire"));
    }
    fact(QStringLiteral("searchResults"), found);

    // Fire Spread, then its settings as a person reads them.
    if (br != nullptr && br->m_search != nullptr)
    {
        br->m_search->clear();
        QTest::keyClicks(br->m_search, QStringLiteral("fire spread"));
        settle(150);
        QListWidgetItem *pick = nullptr;
        for (int i = 0; i < br->m_list->count(); ++i)
            if (!br->m_list->item(i)->isHidden() && br->m_list->item(i)->text().contains(QLatin1String("Fire Spread")))
                pick = br->m_list->item(i);
        if (pick != nullptr)
        {
            br->m_list->scrollToItem(pick);
            QTest::mouseClick(br->m_list->viewport(), Qt::LeftButton, Qt::NoModifier,
                              br->m_list->visualItemRect(pick).center());
            settle(300);
            step(QStringLiteral("click"), QStringLiteral("Fire Spread in the list"), true);
        }
        else
            step(QStringLiteral("click"), QStringLiteral("Fire Spread in the list"), false);
        des = visibleDesigner();
        if (des != nullptr)
        {
            fact(QStringLiteral("fireSpreadSettings"), QJsonArray::fromStringList(visibleTexts(des, 2).mid(0, 80)));
            QStringList named;
            for (QWidget *w : des->findChildren<QWidget *>())
                if (w->isVisible() && w->objectName().startsWith(QLatin1String("effect")))
                    named << w->objectName();
            named.removeDuplicates();
            fact(QStringLiteral("fireSpreadControls"), QJsonArray::fromStringList(named));
            QAbstractButton *front = des->findChild<QAbstractButton *>(QStringLiteral("effectColourFront"));
            step(QStringLiteral("find"), QStringLiteral("a front-colour control on screen"), front != nullptr && front->isVisible(),
                 front == nullptr ? QStringLiteral("none until Colours = Front and Behind") : QString(),
                 shot(QStringLiteral("04-fire-spread")));
            // The Shape tab, if the colours live there.
            if (QTabWidget *t = des->findChild<QTabWidget *>(QStringLiteral("effectTabs")))
            {
                QStringList tt;
                for (int i = 0; i < t->count(); ++i)
                    tt << t->tabText(i);
                fact(QStringLiteral("designerTabs"), QJsonArray::fromStringList(tt));
                for (int i = 0; i < t->count(); ++i)
                {
                    t->setCurrentIndex(i);
                    settle(80);
                    shot(QStringLiteral("05-fire-tab%1").arg(i));
                    fact(QStringLiteral("fireTab_%1").arg(t->tabText(i)),
                         QJsonArray::fromStringList(visibleTexts(t->currentWidget(), 2).mid(0, 40)));
                }
                t->setCurrentIndex(0);
            }
            QComboBox *cols = des->findChild<QComboBox *>(QStringLiteral("effectParam_colours"));
            if (cols != nullptr)
            {
                QStringList items;
                for (int i = 0; i < cols->count(); ++i)
                    items << cols->itemText(i);
                fact(QStringLiteral("fireColoursChoices"), QJsonArray::fromStringList(items));
            }
        }
    }

    // Breathe: its settings' words.
    if (br != nullptr && br->m_search != nullptr)
    {
        br->m_search->clear();
        QTest::keyClicks(br->m_search, QStringLiteral("breathe"));
        settle(150);
        for (int i = 0; i < br->m_list->count(); ++i)
            if (!br->m_list->item(i)->isHidden())
            {
                QListWidgetItem *it = br->m_list->item(i);
                QTest::mouseClick(br->m_list->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  br->m_list->visualItemRect(it).center());
                settle(300);
                step(QStringLiteral("click"), it->text().simplified() + QStringLiteral(" in the list"), true);
                break;
            }
        if (EffectDesigner *d = visibleDesigner())
            fact(QStringLiteral("breatheSettings"), QJsonArray::fromStringList(visibleTexts(d, 2).mid(0, 60)));
        shot(QStringLiteral("06-breathe"));
        // Orbit / circle for the movers.
        br->m_search->clear();
        QTest::keyClicks(br->m_search, QStringLiteral("orbit"));
        settle(150);
        fact(QStringLiteral("orbitListedOnLanterns"), QJsonArray::fromStringList(listed(br)));
    }
    // Keep on this layer.
    if (QAbstractButton *keep = des ? des->findChild<QAbstractButton *>(QStringLiteral("edKeep")) : nullptr)
        click(keep, QStringLiteral("[%1]").arg(clean(keep->text())));
    settle(200);
    QStringList effectPalettes;
    for (QLCPalette *p : doc->palettes())
        if (p->type() == QLCPalette::Effect)
            effectPalettes << p->name();
    fact(QStringLiteral("effectPalettesAfterKeep"), QJsonArray::fromStringList(effectPalettes));
    shot(QStringLiteral("07-after-keep"));
}

/****************************************************************************
 * F07: a hit for the spell
 ****************************************************************************/

void UxEval_Test::f07_hit()
{
    beginFlow(QStringLiteral("f07"));
    Doc *doc = m_app->doc();
    ShowTreeView *view = showTree();
    ShowTreeController *st = doc->showTree();
    quint32 cueId = 0;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                if (c.name == QLatin1String("Music Start"))
                    cueId = c.id;
    view->selectNode(cueId);
    settle(80);
    step(QStringLiteral("click"), QStringLiteral("cue Music Start in the tree"), cueId != 0);
    // Is "+ Hit" on the page or the top bar now? (It is a right-click item.)
    bool onBar = false;
    for (QAbstractButton *b : g_app->findChildren<QAbstractButton *>())
        if (b->isVisible() && clean(b->text()).contains(QLatin1String("Hit")))
            onBar = true;
    step(QStringLiteral("find"), QStringLiteral("a + Hit button on screen with a cue selected"), onBar,
         onBar ? QString() : QStringLiteral("only right-click ▸ New ▸ + Hit for This Cue"));
    expectText(QStringLiteral("hit|name"), QStringLiteral("Spell"));
    step(QStringLiteral("rightclick"), QStringLiteral("cue ▸ New ▸ + Hit for This Cue (driven as newHit())"), true);
    const quint32 hit = view->newHit();
    settle(150);
    g_rules.clear();
    fact(QStringLiteral("hitMade"), hit != ShowTree::invalidId());
    shot(QStringLiteral("01-hit-page"));
    dropGroup(doc, view, QStringLiteral("Steps"));
    dropPalette(doc, view, QStringLiteral("Steps"), QStringLiteral("Red"));
    dropPalette(doc, view, QStringLiteral("Steps"), QStringLiteral("Full"));
    if (const Cue *h = st->cue(view->currentCueId()))
        fact(QStringLiteral("hitScope"), QStringLiteral("%1 '%2' scope=%3").arg(h->number, h->name).arg(int(h->scope)));
    fact(QStringLiteral("hitPageTexts"), QJsonArray::fromStringList(visibleTexts(view, 6).mid(0, 30)));
    shot(QStringLiteral("02-hit-built"));
}

/****************************************************************************
 * F08: run it with the mouse
 ****************************************************************************/

void UxEval_Test::f08_runWithMouse()
{
    beginFlow(QStringLiteral("f08"));
    showTree();
    // Before the house opens: what a person does to go live.
    expectButton(QStringLiteral("."), QStringLiteral("^(Operate|Yes|Switch|Run|OK|Continue)"));
    step(QStringLiteral("click"), QStringLiteral("Design | Operate ▸ Operate (top right)"), true);
    m_app->slotModeOperate();
    settle(300);
    fact(QStringLiteral("tabAfterOperate"), currentTab());
    fact(QStringLiteral("footerInOperate"), QJsonArray::fromStringList(footer()));
    QStringList notices;
    for (QLabel *l : m_app->findChildren<QLabel *>())
        if (l->isVisible() && (l->text().contains(QLatin1String("House")) || l->text().contains(QLatin1String("Check"))))
            notices << l->text().simplified();
    fact(QStringLiteral("noticesInOperate"), QJsonArray::fromStringList(notices));
    step(QStringLiteral("find"), QStringLiteral("the cue list to run, after going to Operate"),
         currentTab().startsWith(QLatin1String("Run")), QStringLiteral("on the %1 tab").arg(currentTab()),
         shot(QStringLiteral("01-operate")));
    g_rules.clear();
    goTab(QStringLiteral("Run"));
    CueRunner *cr = qobject_cast<CueRunner *>(m_app->findChild<QWidget *>(QStringLiteral("runTab")));
    step(QStringLiteral("find"), QStringLiteral("the Run tab's cue runner"), cr != nullptr, QString(),
         shot(QStringLiteral("02-run")));
    if (cr == nullptr)
        return;
    QTreeWidget *cues = cr->findChild<QTreeWidget *>(QStringLiteral("crCues"));
    auto rows = [cues]() {
        QStringList out;
        if (cues != nullptr)
            for (QTreeWidgetItemIterator it(cues); *it; ++it)
            {
                QStringList cols;
                for (int c = 0; c < (*it)->columnCount(); ++c)
                    if (!(*it)->text(c).isEmpty())
                        cols << (*it)->text(c);
                out << cols.join(QStringLiteral(" | "));
            }
        return out;
    };
    fact(QStringLiteral("runRowsBefore"), QJsonArray::fromStringList(rows()));
    click(cr->findChild<QAbstractButton *>(QStringLiteral("crGo")), QStringLiteral("GO"));
    settle(400);
    fact(QStringLiteral("runRowsAfterGo"), QJsonArray::fromStringList(rows()));
    shot(QStringLiteral("03-after-go"));
    click(cr->findChild<QAbstractButton *>(QStringLiteral("crGo")), QStringLiteral("GO"));
    settle(400);
    QStringList hitButtons;
    for (QToolButton *b : cr->findChildren<QToolButton *>(QStringLiteral("crHit")))
        if (b->isVisible())
            hitButtons << clean(b->text());
    fact(QStringLiteral("hitButtonsOnRun"), QJsonArray::fromStringList(hitButtons));
    shot(QStringLiteral("04-second-go"));
    // A stray single click on the last row.
    if (cues != nullptr && cues->topLevelItemCount() > 0)
    {
        QTreeWidgetItem *last = cues->topLevelItem(cues->topLevelItemCount() - 1);
        while (last->childCount() > 0)
            last = last->child(last->childCount() - 1);
        const QStringList before = rows();
        cues->scrollToItem(last);
        QTest::mouseClick(cues->viewport(), Qt::LeftButton, Qt::NoModifier, cues->visualItemRect(last).center());
        settle(200);
        const QStringList after = rows();
        step(QStringLiteral("click"), QStringLiteral("one click on the last cue's row (to read it)"), before == after,
             before == after ? QStringLiteral("nothing changed") : QStringLiteral("the standby changed: GO now plays that cue"),
             shot(QStringLiteral("05-stray-click")));
        fact(QStringLiteral("runRowsAfterStrayClick"), QJsonArray::fromStringList(after));
    }
    click(cr->findChild<QAbstractButton *>(QStringLiteral("crBack")), QStringLiteral("Back"));
    settle(300);
    shot(QStringLiteral("06-back"));
    QAbstractButton *stop = cr->findChild<QAbstractButton *>(QStringLiteral("crStop"));
    fact(QStringLiteral("stopTooltip"), stop ? stop->toolTip() : QString());
    click(stop, QStringLiteral("Stop"));
    // Phone GO: can it be allowed now?
    QAction *showSettings = nullptr;
    for (QAction *top : m_app->menuBar()->actions())
        if (top->menu() != nullptr && clean(top->text()) == QLatin1String("File"))
            for (QAction *a : top->menu()->actions())
                if (clean(a->text()).startsWith(QLatin1String("Show Settings")))
                    showSettings = a;
    fact(QStringLiteral("showSettingsEnabledInOperate"), showSettings != nullptr && showSettings->isEnabled());
    step(QStringLiteral("find"), QStringLiteral("File ▸ Show Settings… (Allow GO from the phone) in Operate"),
         showSettings != nullptr && showSettings->isEnabled(),
         showSettings && !showSettings->isEnabled() ? QStringLiteral("greyed in Operate") : QString());
}

/****************************************************************************
 * F09: the same with a board -- an iCON P1-M plugged in
 ****************************************************************************/

void UxEval_Test::f09_runWithBoard()
{
    beginFlow(QStringLiteral("f09"));
    Doc *doc = m_app->doc();
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QStringLiteral("*%1").arg(KExtPlugin));
    doc->ioPluginCache()->load(dir);
    IOPluginStub *stub = nullptr;
    for (QLCIOPlugin *p : doc->ioPluginCache()->plugins())
        if (IOPluginStub *s = qobject_cast<IOPluginStub *>(p))
            stub = s;
    step(QStringLiteral("find"), QStringLiteral("the simulated MIDI port"), stub != nullptr);
    if (stub == nullptr)
        return;
    stub->m_nameOverride = QStringLiteral("MIDI");
    const quint32 uni = doc->inputOutputMap()->universesCount();
    SimMidiDevice p1m(doc, stub, QStringLiteral("iCON P1-M Port 1"), uni, QStringLiteral("iCON P1-M"),
                      QString(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("inputprofiles/iCON-P1-M.qxi"));
    const bool plugged = p1m.plug();
    settle(400);
    step(QStringLiteral("key"), QStringLiteral("plug the iCON P1-M in"), plugged, p1m.lastError());
    doc->deskRecord()->rebind();
    settle(200);
    fact(QStringLiteral("deskGoSet"), doc->deskRecord()->isSet(DeskRecord::Go));
    fact(QStringLiteral("deskBackSet"), doc->deskRecord()->isSet(DeskRecord::Back));
    fact(QStringLiteral("deskStopSet"), doc->deskRecord()->isSet(DeskRecord::Stop));
    fact(QStringLiteral("footerWithBoard"), QJsonArray::fromStringList(footer()));
    QStringList notices;
    for (QLabel *l : m_app->findChildren<QLabel *>())
        if (l->isVisible() && l->text().contains(QLatin1String("P1-M")))
            notices << l->text().simplified();
    fact(QStringLiteral("boardNotices"), QJsonArray::fromStringList(notices));
    shot(QStringLiteral("01-board-plugged"));

    CueRunner *cr = qobject_cast<CueRunner *>(m_app->findChild<QWidget *>(QStringLiteral("runTab")));
    QTreeWidget *cues = cr ? cr->findChild<QTreeWidget *>(QStringLiteral("crCues")) : nullptr;
    auto snapshot = [cues]() {
        QStringList out;
        if (cues != nullptr)
            for (QTreeWidgetItemIterator it(cues); *it; ++it)
                out << (*it)->text(0) + QLatin1Char(' ') + (*it)->text(1);
        for (const QString &f : footer())
            if (f.contains(QLatin1String("Next")))
                out << f;
        return out.join(QStringLiteral(" / "));
    };
    goTab(QStringLiteral("Run"));
    const QString before = snapshot();
    const bool tapped = p1m.tap(QStringLiteral("Play"));
    settle(400);
    const QString after = snapshot();
    step(QStringLiteral("key"), QStringLiteral("P1-M PLAY (GO)"), tapped && before != after,
         before == after ? QStringLiteral("the Run tab did not change") : QString(), shot(QStringLiteral("02-board-go")));
    p1m.tap(QStringLiteral("Rewind"));
    settle(300);
    step(QStringLiteral("key"), QStringLiteral("P1-M REW (Back)"), true, snapshot());
    // Building from the board needs Design: back there, SEL 1 and a V-Pot.
    expectButton(QStringLiteral("."), QStringLiteral("^(Yes|Design|Stop|OK|Continue)"));
    m_app->slotModeDesign();
    settle(300);
    g_rules.clear();
    step(QStringLiteral("mode"), QStringLiteral("back to Design (mouse: boards have no Design key)"), true);
    showTree();
    p1m.tap(QStringLiteral("Sel 1"));
    settle(200);
    p1m.set(QStringLiteral("Encoder 1"), 65);
    settle(200);
    fact(QStringLiteral("footerAfterSelAndVpot"), QJsonArray::fromStringList(footer()));
    step(QStringLiteral("key"), QStringLiteral("P1-M SEL 1, V-Pot 1 turned"), true, QString(),
         shot(QStringLiteral("03-board-build")));
    // RECORD alone: does it do anything? (It is half of the stop chord.)
    const quint32 cuesBefore = doc->showTree()->productions().isEmpty() ? 0
        : quint32(doc->showTree()->productions().first().lists.isEmpty() ? 0
                  : doc->showTree()->productions().first().lists.first().cues.size());
    p1m.tap(QStringLiteral("Record"));
    settle(300);
    const quint32 cuesAfter = doc->showTree()->productions().isEmpty() ? 0
        : quint32(doc->showTree()->productions().first().lists.isEmpty() ? 0
                  : doc->showTree()->productions().first().lists.first().cues.size());
    step(QStringLiteral("key"), QStringLiteral("P1-M RECORD (record a cue)"), cuesAfter > cuesBefore,
         QStringLiteral("cues %1 -> %2").arg(cuesBefore).arg(cuesAfter), shot(QStringLiteral("04-board-record")));
    stub->m_nameOverride.clear();
}

QTEST_MAIN(UxEval_Test)
