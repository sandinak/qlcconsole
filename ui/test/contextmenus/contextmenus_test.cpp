/*
  Q Light Controller Plus
  contextmenus_test.cpp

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

#include <QPainter>
#include <QToolTip>
#include <QLabel>
#include <QSplitter>
#include <QDir>
#include <QToolButton>
#include "../common/fixtureeditor.h"
#include <QtMath>
#include <QApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QPointer>
#include <QScopeGuard>
#include <QTimer>
#include <QMenu>
#include <QTableWidget>
#include <QComboBox>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "fixturemanager.h"
#include "fixturegroupsource.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "programmingoutline.h"
#include "programmingmanager.h"
#include "functionmanager.h"
#include "monitor.h"
#include "monitorlayerspanel.h"
#include "showtreeview.h"
#include "functionstreewidget.h"
#include "treecuestack.h"
#include "workbench.h"
#include "monitorgraphicsview.h"
#include "creategroupsdialog.h"
#include "fixturegroupeditor.h"
#include "collectioneditor.h"
#include "chasereditor.h"
#include "patchlistdialog.h"
#include "fixturecard.h"
#include "consolechannel.h"
#include "linespreadpreview.h"
#include "lineplanview.h"
#undef private
#undef protected

#include "virtualconsole/virtualconsole.h"
#include "virtualconsole/vcbutton.h"
#include "virtualconsole/vcframe.h"
#include "contextmenus_test.h"
#include "contextmenus.h"
#include "rigmenus.h"
#include "statecolours.h"
#include "qlcfixturedefcache.h"
#include "../../../engine/test/common/resource_paths.h"
#include "measurementunits.h"
#include "structurestudioview.h"
#include "inputoutputmap.h"
#include "truss.h"
#include "apputil.h"
#include "stageplatform.h"
#include "menusections.h"
#include "programmercontroller.h"
#include "controllearndialog.h"
#include "createfixturegroup.h"
#include "groupedits.h"
#include "fixturetreewidget.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "paletteops.h"
#include "fixture.h"
#include "monitorproperties.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "stagetarget.h"
#include "collection.h"
#include "chaser.h"
#include "chaserstep.h"
#include "scene.h"
#include "efx.h"
#include "doc.h"

/* The canon's own items, by object name: the ones a kind must show the same
   way in every place (ContextMenus::rig). */
static const QStringList kCanonItems = {
    "ctxFixtureProperties", "ctxGroupItself", "ctxFixtures", "ctxGroup", "useInCueMenu", "ctxLocate",
    "whyOnAction", "ctxPatch", "outputRulesAction", "ctxParkHere", "ctxUnpark", "ctxSelect", "ctxRename",
    "ctxDeleteStageGroup", "ctxDeleteGroup"
};

static QString nameOf(const QAction *a)
{
    return a->menu() != nullptr ? a->menu()->objectName() : a->objectName();
}

/* The canon's items in @p menu, top level, in order */
static QStringList canonItems(const QMenu *menu)
{
    QStringList out;
    for (QAction *a : menu->actions())
        if (kCanonItems.contains(nameOf(a)))
            out << nameOf(a);
    return out;
}

static QString texts(const QMenu *menu)
{
    QStringList t;
    for (QAction *a : menu->actions())
        t << (a->isSeparator() ? QStringLiteral("---") : a->text());
    return t.join(" | ");
}

/* The ordering and length laws (CONTEXT_MENUS.md section 4). Every menu the
   tests build is checked as it is built; the last test reports the lot. */
static QStringList g_lawProblems;
static QStringList g_inventory;

static bool isDeleteType(const QAction *a)
{
    const QString n = nameOf(a);
    return a->menu() == nullptr
           && (a->text().remove('&').startsWith(QLatin1String("Delete")) || n.contains(QLatin1String("Delete")));
}

static int realItems(const QMenu *m)
{
    int n = 0;
    for (QAction *a : m->actions())         // what a light is, over its menu, is no item
        if (!a->isSeparator() && a->objectName() != FixtureCard::objectNameOf())
            ++n;
    return n;
}

static const int kMaxTopLevel = 16;

/* A picker lists the show's own things (folders, layers, uses, circuits):
   its length is the show's, and a one-choice picker keeps its place so the
   menu does not change shape. */
static bool isPicker(const QMenu *m)
{
    static const QStringList names = { "ctxMoveToFolder", "ctxUsedBy", "useInCueMenu", "useInCueRecent",
                                       "ctxSelect", "ctxAddToFixtureGroup", "plotAddToStageGroup", "ctxGroupFolder",
                                       "ctxRemoveFromFixtureGroup" };
    static const QStringList texts_ = { "Add Child Layer", "Deck", "Truss", "Boom", "Tower", "Set to", "Set in This Cue", "Add to Circuit", "Move to Plot Layer",
                                        "Used By", "Move to Folder", "Remove from Layer" };
    for (const QString &t : texts_)
        if (m->title().startsWith(t))
            return true;
    return names.contains(m->objectName());
}

static QStringList lawProblems(const QMenu *menu, int ceiling, const QString &path = QString())
{
    QStringList out;
    const QList<QAction *> acts = menu->actions();
    int lastDelete = -1;
    for (int i = 0; i < acts.size(); ++i)
        if (!acts.at(i)->isSeparator() && isDeleteType(acts.at(i)))
            lastDelete = i;
    if (lastDelete >= 0)
        for (int i = lastDelete + 1; i < acts.size(); ++i)
            if (!acts.at(i)->isSeparator())
                out << QStringLiteral("\"%1\" comes after \"%2\": a delete is last")
                           .arg(acts.at(i)->text(), acts.at(lastDelete)->text());
    if (path.isEmpty() && realItems(menu) > ceiling)
        out << QStringLiteral("%1 top-level items (at most %2): group by area").arg(realItems(menu)).arg(ceiling);
    // Wherever something can go into a group there is, it can go into a new one.
    auto has = [&acts](const char *name) {
        return std::any_of(acts.begin(), acts.end(), [name](const QAction *a) { return nameOf(a) == name; });
    };
    if (has("ctxAddToFixtureGroup") && !has("ctxCreateGroupFromSelection"))
        out << QStringLiteral("\"%1\" adds to a Fixture Group with no new one beside it").arg(path);
    if (has("plotAddToStageGroup") && !has("plotNewGroup"))
        out << QStringLiteral("\"%1\" adds to a Stage Group with no new one beside it").arg(path);
    QSet<QString> said;
    for (QAction *a : acts)
    {
        if (path.isEmpty() && !a->isSeparator() && said.contains(a->text()))
            out << QStringLiteral("\"%1\" is there twice").arg(a->text());
        said << a->text();
    }
    for (QAction *a : acts)
        if (a->menu() != nullptr)
        {
            if (realItems(a->menu()) == 1 && !isPicker(a->menu()))
                out << QStringLiteral("submenu \"%1\" has one item: put it in its parent").arg(a->text());
            out << lawProblems(a->menu(), ceiling, path + a->text() + "/");
        }
    return out;
}

static void recordMenu(const QMenu *menu, const char *where)
{
    QStringList t;
    for (QAction *a : menu->actions())
        t << (a->isSeparator() ? QStringLiteral("---") : (a->menu() ? a->text() + " >" : a->text()));
    const QString line = QStringLiteral("%1 | %2 | %3").arg(QLatin1String(where)).arg(realItems(menu)).arg(t.join(" ; "));
    g_inventory << line;
    for (const QString &p : lawProblems(menu, kMaxTopLevel))
        g_lawProblems << (p + "\n    in: " + line);
}

#define VERIFY_CANON(menu) \
    do { \
        const QStringList problems_ = ContextMenu::checkCanon(menu); \
        QVERIFY2(problems_.isEmpty(), qPrintable(problems_.join("; ") + "\n  in: " + texts(menu))); \
        recordMenu(menu, __func__); \
    } while (0)

/* A menu a widget opens with exec(): read when it pops up, then closed */
static QStringList popupCheck(const std::function<void()> &open, QStringList *canon = nullptr,
                              QStringList *kind = nullptr, const std::function<void(QMenu *)> &look = {})
{
    QStringList problems;
    bool seen = false;
    QTimer poll;
    poll.setInterval(10);
    QObject::connect(&poll, &QTimer::timeout, [&]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == nullptr)
            return;
        poll.stop();
        seen = true;
        problems = ContextMenu::checkCanon(m);
        if (!problems.isEmpty())
            problems << ("in: " + texts(m));
        recordMenu(m, "popup");
        if (canon != nullptr)
            *canon = canonItems(m);
        if (kind != nullptr)
            *kind = ContextMenu::kindBlock(m);
        if (look)
            look(m);
        m->close();
    });
    poll.start();
    open();
    if (!seen)
        problems << QStringLiteral("no menu opened");
    return problems;
}

void ContextMenus_Test::init()
{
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
        // On the plot, so Plot Layers lists the groups.
        m_doc->monitorProperties()->setFixturePosition(fxi->id(), 0, 0, QVector3D(1000.0f * (i + 1), 2000, 0));
        m_fixtures << fxi->id();
    }
    auto group = [this](const QString &name, int from) {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        g->setSize(QSize(3, 1));
        m_doc->addFixtureGroup(g);
        for (int i = 0; i < 3; ++i)
            g->assignFixture(m_fixtures.at(from + i), QLCPoint(i, 0));
        return g->id();
    };
    m_groupA = group("Front", 0);
    m_groupB = group("Back", 3);
}

void ContextMenus_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

/****************************************************************************
 * The builder
 ****************************************************************************/

void ContextMenus_Test::sectionsLayOutInOrderWithOneSeparatorBetween()
{
    QMenu menu;
    {
        ContextMenu cm(&menu);
        // Added out of order, on purpose: the sections put them right.
        cm.add(ContextMenu::Remove, "Delete Thing…");
        cm.add(ContextMenu::Open, "Thing Properties…");
        cm.add(ContextMenu::Edit, "Rename");
        cm.add(ContextMenu::Kind, "Locate");
        cm.add(ContextMenu::Edit, "Duplicate");
        cm.add(ContextMenu::Place, "Remove from Truss");
        QVERIFY(cm.has(ContextMenu::Edit));
        QVERIFY(!cm.has(ContextMenu::View));
    }   // finished as it goes
    // Decided 2026-11-03 (user): what only this place offers on top, then
    // the thing's own menu in the canon's order.
    QCOMPARE(texts(&menu), QString("Remove from Truss | --- | Thing Properties… | --- | Locate | --- | Rename | "
                                   "Duplicate | --- | Delete Thing…"));
    QCOMPARE(ContextMenu::contextItems(&menu), QStringList({ "Remove from Truss" }));
    QCOMPARE(ContextMenu::kindBlock(&menu).size(), 5);

    // A place's own items built straight into the QMenu: filed as Place,
    // their separators dropped, the kind block under them.
    QMenu raw;
    raw.addAction("Set to");
    raw.addSeparator();
    raw.addAction("None (off here)");
    ContextMenu::fileAsPlace(&raw);
    {
        ContextMenu cm(&raw);
        cm.add(ContextMenu::Open, "Edit Palette");
    }
    QCOMPARE(texts(&raw), QString("Set to | None (off here) | --- | Edit Palette"));
    VERIFY_CANON(&raw);
    VERIFY_CANON(&menu);

    // An empty builder leaves the menu empty; finishing twice adds nothing.
    QMenu empty;
    ContextMenu e(&empty);
    QVERIFY(e.isEmpty());
    e.finish();
    e.finish();
    QVERIFY(empty.actions().isEmpty());

    // A submenu is a section's item like any other.
    QMenu withSub;
    ContextMenu s(&withSub);
    QMenu *sub = s.addMenu(ContextMenu::Organise, "Move to Folder", "subMenu");
    sub->addAction("Somewhere");
    s.add(ContextMenu::Open, "Edit Thing…");
    s.finish();
    QCOMPARE(withSub.actions().size(), 3);
    QCOMPARE(withSub.actions().last()->menu(), sub);
    VERIFY_CANON(&withSub);
}

void ContextMenus_Test::theCanonCatchesDrift()
{
    // An item added past the builder has no section.
    QMenu loose;
    {
        ContextMenu cm(&loose);
        cm.add(ContextMenu::Open, "Edit Thing…");
    }
    loose.addAction("Stray Item");
    QVERIFY(!ContextMenu::checkCanon(&loose).isEmpty());

    // Sections backwards: delete before the editor.
    QMenu backwards;
    QAction *del = backwards.addAction("Delete Thing…");
    del->setProperty(ContextMenu::sectionProperty(), int(ContextMenu::Remove));
    backwards.addSeparator();
    QAction *ed = backwards.addAction("Edit Thing…");
    ed->setProperty(ContextMenu::sectionProperty(), int(ContextMenu::Open));
    QVERIFY(!ContextMenu::checkCanon(&backwards).isEmpty());

    // Two sections with no separator; a separator inside one section.
    QMenu noSep;
    noSep.addAction("Edit Thing…")->setProperty(ContextMenu::sectionProperty(), int(ContextMenu::Open));
    noSep.addAction("Locate")->setProperty(ContextMenu::sectionProperty(), int(ContextMenu::Kind));
    QVERIFY(!ContextMenu::checkCanon(&noSep).isEmpty());
    QMenu inside;
    inside.addAction("Rename")->setProperty(ContextMenu::sectionProperty(), int(ContextMenu::Edit));
    inside.addSeparator();
    inside.addAction("Duplicate")->setProperty(ContextMenu::sectionProperty(), int(ContextMenu::Edit));
    QVERIFY(!ContextMenu::checkCanon(&inside).isEmpty());

    // Words: "...", a shortcut typed in, sentence case.
    for (const char *bad : { "Edit Thing...", "Group Selected (Ctrl+G)", "Delete group" })
    {
        QMenu words;
        ContextMenu cm(&words);
        cm.add(ContextMenu::Open, QString::fromUtf8(bad));
        cm.finish();
        QVERIFY2(!ContextMenu::checkCanon(&words).isEmpty(), bad);
    }
}

void ContextMenus_Test::titleCase()
{
    for (const char *ok : { "Select All Similar", "Move to Folder", "New Fixture Group from Selection…",
                            "Remove from “my truss”", "Delete 3 Fixture Groups…", "Why is this on?",
                            "+ Cue", "Lay Out from the Stage…", "Same Y (straight row)", "Rename" })
    {
        // "Why is this on?" is the panel's name, a question kept as asked:
        // the one exception, and it is the panel's own text.
        if (QString::fromUtf8(ok) == "Why is this on?")
            continue;
        QVERIFY2(ContextMenu::checkTitleCase(QString::fromUtf8(ok)).isEmpty(), ok);
    }
    for (const char *bad : { "Select all similar", "Move to folder", "New scene", "Delete folder" })
        QVERIFY2(!ContextMenu::checkTitleCase(QString::fromUtf8(bad)).isEmpty(), bad);
}

/****************************************************************************
 * A fixture group, a fixture: one menu everywhere
 ****************************************************************************/

static QTreeWidgetItem *findRow(QTreeWidget *tree, const std::function<bool(QTreeWidgetItem *)> &match)
{
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if (match(*it))
            return *it;
    return nullptr;
}

static void selectOnly(QTreeWidget *tree, QTreeWidgetItem *row)
{
    tree->clearSelection();
    for (QTreeWidgetItem *p = row->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);
    tree->setCurrentItem(row);
    row->setSelected(true);
    tree->scrollToItem(row);
}

/* ---- The same selection, the same menu ----

   The owner's rule (2026-12-23): the same selection offers the same things
   in the same manner in every tab; a tab may add its own on top and at the
   bottom. This compares the whole of the shared part -- the submenus, the
   words and what is greyed -- between the places, and stops a new item that
   is added in one of them. */

/** The shared part of @p menu, one line an item, submenus indented. */
static void sharedTree(const QMenu *menu, QStringList *out, const QString &indent = QString())
{
    for (QAction *a : menu->actions())
    {
        if (a->isSeparator())
            continue;
        if (indent.isEmpty())
        {
            const QVariant sec = a->property(ContextMenu::sectionProperty());
            // What the lights are, over the menu: said the same everywhere too.
            if (sec.isValid() && sec.toInt() == ContextMenu::Header)
                *out << QStringLiteral("  (over it) ") + a->text();
            if (!sec.isValid() || sec.toInt() < ContextMenu::Open || a->property(ContextMenu::placeOwnProperty()).toBool())
                continue;                       // the place's own
        }
        const QString name = nameOf(a);
        // Only where there is a plot order, or a tree of Stage Groups.
        if (name == QLatin1String("ctxNumber") || name == QLatin1String("layersNewSubFolder"))
            continue;
        QString text = a->text();
        if (name == QLatin1String("ctxRename"))
            text.remove(QChar(0x2026));         // edited in its row, or in a window
        *out << indent + text + (a->isEnabled() ? QString() : QStringLiteral("  (off: %1)").arg(a->toolTip()));
        if (a->menu() != nullptr)
            sharedTree(a->menu(), out, indent + QStringLiteral("    "));
    }
}

void ContextMenus_Test::theSameSelectionHasTheSameMenuEverywhere_data()
{
    QTest::addColumn<QList<int> >("lights");        // places in the rig below
    QTest::addColumn<QStringList>("groups");        // F fixture group, S stage group
    QTest::addColumn<QStringList>("top");           // the shared items, in order

    auto light = [](const QString &props, const QString &them, const QString &patch, bool why) {
        QStringList t = { props, them, "Group", "Use in Cue", "Locate" };
        if (why)
            t << "Why is this on?";
        t << patch << "Output Rules…" << "Park Here" << "Select" << "Rename";
        return t;
    };
    auto group = [](const QString &itself, const QString &them, const QString &last) {
        return QStringList({ itself, them, "Use in Cue", "Locate", "Output Rules…", "Park Here", "Select", "Rename",
                             last });
    };
    QTest::newRow("one light") << QList<int>({ 0 }) << QStringList()
                               << light("Fixture Properties…", "Fixture", "Patch…", true);
    QTest::newRow("two of a type") << QList<int>({ 0, 1 }) << QStringList()
                                   << light("Properties of 2 Fixtures…", "2 Fixtures", "Patch 2 Fixtures…", false);
    QTest::newRow("two types") << QList<int>({ 0, 1, 4 }) << QStringList()
                               << light("Properties of 3 Fixtures…", "3 Fixtures", "Patch 3 Fixtures…", false);
    QTest::newRow("a fixture group") << QList<int>() << QStringList({ "F:Front" })
                                     << group("Fixture Group “Front”", "Its 3 Fixtures", "Delete Fixture Group…");
    QTest::newRow("a stage group") << QList<int>() << QStringList({ "S:Band" })
                                   << group("Stage Group “Band”", "Its 2 Fixtures", "Delete Stage Group (Keep What's in It)");
    QTest::newRow("two fixture groups") << QList<int>() << QStringList({ "F:Front", "F:Back" })
                                        << group("2 Groups", "Their 6 Fixtures", "Delete 2 Fixture Groups…");
    QTest::newRow("two stage groups") << QList<int>() << QStringList({ "S:Band", "S:Wings" })
                                      << group("2 Groups", "Their 4 Fixtures", "Delete 2 Stage Groups (Keep What's in Them)");
    QTest::newRow("both kinds of group") << QList<int>() << QStringList({ "F:Front", "S:Wings" })
        << (group("2 Groups", "Their 5 Fixtures", "Delete Stage Group (Keep What's in It)") << "Delete Fixture Group…");
    QTest::newRow("a group and a light") << QList<int>({ 4 }) << QStringList({ "F:Front" })
        << QStringList({ "4 Fixtures", "Group", "Use in Cue", "Locate", "Output Rules…", "Park Here", "Select",
                         "Rename" });
}

void ContextMenus_Test::theSameSelectionHasTheSameMenuEverywhere()
{
    QFETCH(QList<int>, lights);
    QFETCH(QStringList, groups);
    QFETCH(QStringList, top);

    /* Front is lights 0-2, Back 3-5; 4 and 5 become another type. 6-9 are in
       no fixture group: Band and Wings stand them on the plot, two each. */
    m_doc->setMode(Doc::Design);
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Bar");
    def->setType(QLCFixtureDef::ColorChanger);
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Std");
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    for (int i : { 4, 5 })
        m_doc->fixture(m_fixtures.at(i))->setFixtureDefinition(def, mode);
    MonitorProperties *props = m_doc->monitorProperties();
    for (int i = 6; i < 10; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("Dim %1").arg(i + 1));
        f->setUniverse(0);
        f->setAddress(quint32(20 + i));
        f->setChannels(1);
        QVERIFY(m_doc->addFixture(f));
        props->setFixturePosition(f->id(), 0, 0, QVector3D(1000.0f * i, 4000, 0));
        m_fixtures << f->id();
    }
    QHash<QString, quint32> ids { { "F:Front", m_groupA }, { "F:Back", m_groupB } };
    ids["S:Band"] = 901;
    ids["S:Wings"] = 902;
    props->createGroup(901, "Band", MonitorProperties::defaultLayerId);
    props->createGroup(902, "Wings", MonitorProperties::defaultLayerId);
    for (int i : { 6, 7 })
        props->setFixtureGroup(m_fixtures.at(i), ids["S:Band"]);
    for (int i : { 8, 9 })
        props->setFixtureGroup(m_fixtures.at(i), ids["S:Wings"]);
    // Something for Use in Cue ▸ to offer.
    ShowTreeController *st = m_doc->showTree();
    st->addCue(st->addCueList(st->addProduction("P"), "L"), -1, "One");

    QList<quint32> fids, fgs, sgs;
    for (int i : lights)
        fids << m_fixtures.at(i);
    for (const QString &g : groups)
        (g.startsWith('F') ? fgs : sgs) << ids.value(g);

    QWidget host;
    Monitor mon(&host, m_doc);
    QList<QPair<QString, QStringList> > seen;       // place, the shared part
    auto note = [&seen](const QString &place, QMenu *menu) {
        QStringList tree;
        sharedTree(menu, &tree);
        seen << qMakePair(place, tree);
    };
    /* The rows of @p tree that stand for the selection, all selected. */
    auto pick = [&](QTreeWidget *tree, const std::function<bool(QTreeWidgetItem *, const QString &, quint32)> &is) {
        QList<QTreeWidgetItem *> rows;
        auto find = [&](const QString &kind, quint32 id) {
            rows << findRow(tree, [&](QTreeWidgetItem *it) { return is(it, kind, id); });
        };
        for (quint32 g : std::as_const(fgs)) find("F", g);
        for (quint32 g : std::as_const(sgs)) find("S", g);
        for (quint32 f : std::as_const(fids)) find("L", f);
        if (rows.contains(nullptr))
            return (QTreeWidgetItem *) nullptr;
        selectOnly(tree, rows.first());
        for (QTreeWidgetItem *r : std::as_const(rows))
            r->setSelected(true);
        return rows.first();
    };

    // The Fixtures tab and Build have no rows for Stage Groups.
    if (sgs.isEmpty())
    {
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(900, 600);
        mgr.show();
        QTreeWidgetItem *row = pick(mgr.m_fixtures_tree, [](QTreeWidgetItem *it, const QString &kind, quint32 id) {
            if (kind == "F")
                return it->data(0, PROP_GROUP).isValid() && it->data(0, PROP_GROUP).toUInt() == id;
            return it->data(0, PROP_ID).isValid() && it->data(0, PROP_ID).toUInt() == id
                   && !it->data(0, PROP_GROUP).isValid() && !it->data(0, PROP_HEAD).isValid();
        });
        QVERIFY(row != nullptr);
        const QStringList problems = popupCheck([&]() {
            mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(row).center());
        }, nullptr, nullptr, [&](QMenu *m) { note("Fixtures", m); });
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));

        FixtureGroupSource src(m_doc);
        src.reload();
        row = pick(&src, [](QTreeWidgetItem *it, const QString &kind, quint32 id) {
            return it->data(0, FixtureGroupSource::KindRole).toInt()
                       == (kind == "F" ? FixtureGroupSource::GroupNode : FixtureGroupSource::FixtureNode)
                   && it->data(0, FixtureGroupSource::IdRole).toUInt() == id;
        });
        QVERIFY(row != nullptr);
        QMenu menu;
        src.fillContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        note("Build, Groups & fixtures", &menu);
    }
    // Plot Layers.
    {
        MonitorLayersPanel *panel = mon.m_layersPanel;
        panel->reload();
        QTreeWidgetItem *row = pick(panel->m_tree, [](QTreeWidgetItem *it, const QString &kind, quint32 id) {
            const int type = it->data(0, Qt::UserRole).toInt();
            if (it->data(0, Qt::UserRole + 1).toUInt() != id)
                return false;
            if (kind == "L")
                return type == MonitorLayersPanel::NodeItem && it->data(0, Qt::UserRole + 2).toString() == "fixture";
            return type == (kind == "F" ? MonitorLayersPanel::NodeFixtureGroup : MonitorLayersPanel::NodeGroup);
        });
        QVERIFY(row != nullptr);
        QMenu menu;
        panel->buildContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        note("Lighting Studio, Plot Layers", &menu);
    }
    // The plot itself: lights.
    if (groups.isEmpty())
    {
        MonitorGraphicsView::MenuPlace place;
        for (quint32 f : std::as_const(fids))
            place.selection << qMakePair(QStringLiteral("fixture"), f);
        QMenu menu;
        mon.plotView()->buildItemMenu(&menu, QStringLiteral("fixture"), fids.first(), place);
        VERIFY_CANON(&menu);
        note("Lighting Studio, the plot", &menu);
    }
    // The Show Tree's Library.
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTreeWidgetItem *row = pick(view.library(), [](QTreeWidgetItem *it, const QString &kind, quint32 id) {
            return it->data(0, ShowTreeView::KindRole).toInt()
                       == (kind == "F" ? ShowTreeView::LibGroup : kind == "S" ? ShowTreeView::LibStage
                                                                              : ShowTreeView::LibFixture)
                   && it->data(0, ShowTreeView::IdRole).toUInt() == id;
        });
        // It lists on their own only the lights that are in no group.
        QVERIFY(row != nullptr || !fids.isEmpty());
        if (row != nullptr)
        {
            QMenu menu;
            view.fillLibraryMenu(&menu, row);
            VERIFY_CANON(&menu);
            note("Show Tree, Library", &menu);
        }
    }

    if (groups.isEmpty())
    {
        PatchListDialog list(m_doc);
        list.selectFixtures(fids);
        QScopedPointer<QMenu> menu(list.contextMenu());
        VERIFY_CANON(menu.data());
        note("Patch List", menu.data());
    }
    if (groups.isEmpty() && lights.size() < 3)      // all of them in Front
    {
        FixtureGroup *front = m_doc->fixtureGroup(m_groupA);
        FixtureGroupEditor grid(front, m_doc, nullptr);
        QLCPoint clicked;
        grid.m_table->clearSelection();
        const QMap<QLCPoint, GroupHead> heads = front->headsMap();
        for (auto it = heads.constBegin(); it != heads.constEnd(); ++it)
            if (fids.contains(it.value().fxi))
            {
                grid.m_table->item(it.key().y(), it.key().x())->setSelected(true);
                if (it.value().fxi == fids.first())
                    clicked = it.key();
            }
        QMenu menu;
        grid.fillCellMenu(&menu, clicked);
        VERIFY_CANON(&menu);
        note("Head Layout", &menu);
        // It picks among its own group's lights only.
        seen.last().second.replaceInStrings("All Similar (3)", "All Similar (8)");
    }

    QVERIFY(seen.size() >= 2);
    if (qEnvironmentVariableIsSet("CONTEXTMENUS_DUMP"))
        qWarning().noquote() << QTest::currentDataTag() << "\n" + seen.first().second.join("\n");
    QStringList shape;
    for (const QString &line : seen.first().second)
        if (!line.startsWith(' '))
            shape << line.section(QStringLiteral("  (off:"), 0, 0);
    QCOMPARE(shape, top);
    // Plain dimmers are one type, though each has a definition of its own.
    if (groups.isEmpty())
    {
        const QString what = lights.size() < 3 ? "    Dimmer, 1 channel" : "    2 types: 2 Dimmer, 1 Bar";
        QVERIFY2(!seen.first().second.filter(what + "  (off:").isEmpty(), qPrintable(seen.first().second.join("\n")));
    }
    for (int i = 1; i < seen.size(); ++i)
    {
        const QStringList &a = seen.first().second, &b = seen.at(i).second;
        QStringList differs;
        for (const QString &l : a)
            if (!b.contains(l))
                differs << QStringLiteral("only in %1: %2").arg(seen.first().first, l);
        for (const QString &l : b)
            if (!a.contains(l))
                differs << QStringLiteral("only in %1: %2").arg(seen.at(i).first, l);
        if (differs.isEmpty() && a != b)
            differs << QStringLiteral("another order in %1").arg(seen.at(i).first);
        QVERIFY2(differs.isEmpty(), qPrintable(differs.join("\n")));
    }
}

/* What takes something away is in the menu's last part, whatever added it,
   and written in red; with Colour Menu Sections on, the shared part stands
   on a dim shade of the selection's own colour and the removals on a dim
   red. Read off the drawn menu. */
void ContextMenus_Test::removalsAreAtTheBottomInRed()
{
    QMenu menu;
    {
        ContextMenu cm(&menu);
        cm.addRemoval("Remove from Scene");     // the place's own, added first
        cm.add(ContextMenu::Place, "Pin");
        cm.add(ContextMenu::Open, "Edit Thing…");
        cm.add(ContextMenu::Remove, "Delete Thing…");
    }
    QCOMPARE(texts(&menu), QString("Pin | --- | Edit Thing… | --- | Remove from Scene | Delete Thing…"));
    QCOMPARE(ContextMenu::kindBlock(&menu).size(), 2);      // the place's removal is not the kind's
    QCOMPARE(ContextMenu::contextItems(&menu), QStringList({ "Pin", "Remove from Scene" }));

    const bool was = MenuSections::coloured();
    auto back = qScopeGuard([was]() { MenuSections::setColoured(was); });
    auto item = [&menu](const char *text) -> QAction * {
        for (QAction *a : menu.actions())
            if (a->text() == QString::fromUtf8(text))
                return a;
        return nullptr;
    };
    /* Of an item's row: its page, and how red its ink gets. */
    struct Row { QColor page; int red = 0; };
    auto read = [&](const char *text) {
        menu.ensurePolished();
        menu.adjustSize();
        const QPixmap pm = menu.grab();
        const QImage img = pm.toImage();
        const qreal dpr = pm.devicePixelRatio();
        const QRect r = menu.actionGeometry(item(text));
        Row out;
        out.page = img.pixelColor(qRound((r.right() - 6) * dpr), qRound(r.center().y() * dpr));
        for (int y = r.top(); y <= r.bottom(); ++y)
            for (int x = r.left(); x < r.right(); ++x)
            {
                const QColor c = img.pixelColor(qRound(x * dpr), qRound(y * dpr));
                out.red = qMax(out.red, c.red() - qMax(c.green(), c.blue()));
            }
        return out;
    };

    MenuSections::setColoured(false);
    QVERIFY(read("Delete Thing…").red > 60);
    QVERIFY(read("Remove from Scene").red > 60);
    QVERIFY(read("Edit Thing…").red < 40);
    QCOMPARE(read("Edit Thing…").page, read("Pin").page);

    MenuSections::setColoured(true);
    const QPalette pal = menu.palette();
    auto alike = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) < 6 && qAbs(a.green() - b.green()) < 6 && qAbs(a.blue() - b.blue()) < 6;
    };
    QVERIFY(alike(read("Edit Thing…").page, MenuSections::background(MenuSections::Shared, pal)));
    QVERIFY(alike(read("Pin").page, MenuSections::background(MenuSections::Own, pal)));
    QVERIFY(alike(read("Delete Thing…").page, MenuSections::background(MenuSections::Removal, pal)));
    // The shared part follows the selection's colour, whatever the theme's is.
    QPalette green = pal;
    green.setColor(QPalette::Highlight, QColor(0, 160, 60));
    const QColor g = MenuSections::background(MenuSections::Shared, green);
    QVERIFY(g.green() > g.red() && g.green() > g.blue());
}

void ContextMenus_Test::aFixtureGroupHasOneMenuEverywhere()
{
    QWidget host;
    Monitor mon(&host, m_doc);           // the Plot: Locate is offered with it
    QVERIFY(Monitor::instance() != nullptr);

    /* The canon's order for one fixture group. Each place leaves out only
       what it says it does (and why): */
    const QStringList canon = { "ctxGroupItself", "ctxFixtures", "useInCueMenu", "ctxLocate", "outputRulesAction",
                                "ctxParkHere", "ctxSelect", "ctxRename", "ctxDeleteGroup" };
    auto without = [&canon](const QStringList &omit) {
        QStringList out = canon;
        for (const QString &o : omit)
            out.removeAll(o);
        return out;
    };

    // Build ▸ Groups & fixtures.
    {
        FixtureGroupSource src(m_doc);
        src.reload();
        QTreeWidgetItem *row = findRow(&src, [this](QTreeWidgetItem *it) {
            return it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::GroupNode
                   && it->data(0, FixtureGroupSource::IdRole).toUInt() == m_groupA;
        });
        QVERIFY(row != nullptr);
        selectOnly(&src, row);
        QMenu menu;
        src.fillContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(canonItems(&menu), canon);
    }

    // The Show Tree's Library: the same, beside its Pin.
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTreeWidget *lib = view.library();
        QTreeWidgetItem *row = findRow(lib, [this](QTreeWidgetItem *it) {
            return it->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup
                   && it->data(0, ShowTreeView::IdRole).toUInt() == m_groupA;
        });
        QVERIFY(row != nullptr);
        selectOnly(lib, row);
        QMenu menu;
        view.fillLibraryMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(canonItems(&menu), canon);
        QVERIFY(menu.findChild<QAction *>("stMakeSet") == nullptr);
    }

    // The Fixtures tab.
    {
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(900, 600);
        mgr.show();
        QTreeWidgetItem *row = findRow(mgr.m_fixtures_tree, [this](QTreeWidgetItem *it) {
            return it->data(0, PROP_GROUP).isValid() && it->data(0, PROP_GROUP).toUInt() == m_groupA;
        });
        QVERIFY(row != nullptr);
        selectOnly(mgr.m_fixtures_tree, row);
        QStringList items;
        const QStringList problems = popupCheck([&]() {
            mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(row).center());
        }, &items);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
        QCOMPARE(items, canon);
    }

    // Plot Layers.
    {
        MonitorLayersPanel *panel = mon.m_layersPanel;
        QVERIFY(panel != nullptr);
        panel->reload();
        QTreeWidgetItem *row = findRow(panel->m_tree, [this](QTreeWidgetItem *it) {
            return it->data(0, Qt::UserRole).toInt() == MonitorLayersPanel::NodeFixtureGroup
                   && it->data(0, Qt::UserRole + 1).toUInt() == m_groupA;
        });
        QVERIFY(row != nullptr);
        selectOnly(panel->m_tree, row);
        QMenu menu;
        panel->buildContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(canonItems(&menu), canon);
    }

    // Build ▸ Scenes: a group row is the group in that scene -- taken out
    // of it (Remove from Scene), not deleted or filed from here.
    {
        Scene *s = new Scene(m_doc);
        s->setName("Warm");
        m_doc->addFunction(s);
        s->addFixtureGroup(m_groupA);
        ProgrammingOutline outline(m_doc);
        outline.resize(400, 400);
        outline.show();
        outline.rebuild();
        outline.expandAll();
        QTreeWidgetItem *row = findRow(&outline, [this](QTreeWidgetItem *it) {
            return it->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::GroupRow
                   && it->data(0, ProgrammingOutline::IdRole).toUInt() == m_groupA;
        });
        QVERIFY(row != nullptr);
        selectOnly(&outline, row);
        QMenu menu;
        outline.fillContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(canonItems(&menu), without({ "ctxDeleteGroup" }));
        QCOMPARE(menu.actions().last()->objectName(), QString("outlineRemoveFromScene"));
    }
}

/* "hmm.. right click on an existing group doesn't let me add to a new one?"
   (his show, 2026-12-23: US1f, a Fixture Group listed under the riser US-1,
   on a locked layer). One group of either kind makes a new one of either kind,
   beside Add to Another. The plot's lock stops the Stage Group only, and the
   menu says why. */
void ContextMenus_Test::oneGroupMakesANewGroup()
{
    m_doc->setMode(Doc::Design);
    MonitorProperties *props = m_doc->monitorProperties();
    const quint32 steps = props->addLayer("Steps");
    StagePlatform *riser = props->addPlatform();
    riser->setName("US-1");
    riser->setLayerId(steps);
    for (quint32 fid : m_doc->fixtureGroup(m_groupA)->fixtureList())
    {
        props->setFixturePosition(fid, 0, 0, QVector3D(1000.0f * fid, 4000, 0));
        props->setFixtureLayer(fid, steps);
        FixtureRigProps rp = props->fixtureRigProps(fid);
        rp.riserPlatformId = riser->id();
        props->setFixtureRigProps(fid, rp);
    }
    props->createGroup(901, "Band", steps);
    props->createGroup(902, "Drums", steps, 901);
    for (int i : { 3, 4 })
    {
        const quint32 fid = m_fixtures.at(i);
        props->setFixturePosition(fid, 0, 0, QVector3D(1000.0f * i, 6000, 0));
        props->setFixtureLayer(fid, steps);
        props->setFixtureGroup(fid, 902);
    }

    QWidget host;
    Monitor mon(&host, m_doc);
    MonitorLayersPanel *panel = mon.m_layersPanel;
    auto open = [&](QMenu *menu, int type, quint32 id) {
        panel->reload();
        QTreeWidgetItem *row = findRow(panel->m_tree, [=](QTreeWidgetItem *it) {
            return it->data(0, Qt::UserRole).toInt() == type && it->data(0, Qt::UserRole + 1).toUInt() == id;
        });
        if (row == nullptr)
            return (QMenu *) nullptr;
        selectOnly(panel->m_tree, row);
        panel->buildContextMenu(menu, row);
        return menu->findChild<QMenu *>("ctxGroupItself");
    };
    auto notes = [](const QMenu *own) {
        QStringList out;
        for (const QAction *a : own->actions())
            if (a->objectName() == QLatin1String("whyGreyed"))
                out << a->text().trimmed();
        return out;
    };

    // His row, unlocked: both kinds, first.
    {
        QMenu menu;
        QMenu *own = open(&menu, MonitorLayersPanel::NodeFixtureGroup, m_groupA);
        QVERIFY(own != nullptr);
        QCOMPARE(own->title(), QString("Fixture Group “Front”"));
        QCOMPARE(own->actions().at(0)->text(), GroupMenu::newFixtureGroupText());
        QCOMPARE(own->actions().at(1)->text(), GroupMenu::newStageGroupText());
        QVERIFY(own->actions().at(0)->isEnabled());
        QVERIFY2(own->actions().at(1)->isEnabled(), qPrintable(own->actions().at(1)->toolTip()));
    }
    // Locked: the Fixture Group still, and why not the Stage Group.
    props->setLayerLocked(steps, true);
    {
        QMenu menu;
        QMenu *own = open(&menu, MonitorLayersPanel::NodeFixtureGroup, m_groupA);
        QVERIFY(own != nullptr);
        QVERIFY(own->actions().at(0)->isEnabled());
        QVERIFY(!own->actions().at(1)->isEnabled());
        QCOMPARE(own->actions().at(2)->text().trimmed(), QString("Plot layer “Steps” is locked: unlock it in Plot Layers"));
        const QStringList why = notes(own);
        QCOMPARE(QSet<QString>(why.cbegin(), why.cend()).size(), why.size());   // each said once
        const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
        if (!shots.isEmpty())
        {
            // The row, its menu, and the submenu open beside it.
            panel->resize(360, 420);
            QTreeWidget *tree = panel->m_tree;
            for (QMenu *m : { &menu, own })
            {
                m->ensurePolished();
                m->resize(m->sizeHint());
            }
            const QPoint at = tree->mapTo(panel, tree->visualItemRect(tree->currentItem()).center()) + QPoint(-20, 8);
            const QPoint beside = at + QPoint(menu.width() - 4, menu.actionGeometry(own->menuAction()).top());
            menu.setActiveAction(own->menuAction());
            own->hide();
            const QSize size(beside.x() + own->width() + 16, qMax(at.y() + menu.height(), beside.y() + own->height()) + 16);
            QPixmap shot(size * panel->devicePixelRatio());
            shot.setDevicePixelRatio(panel->devicePixelRatio());
            shot.fill(panel->palette().color(QPalette::Window));
            QPainter p(&shot);
            p.drawPixmap(0, 0, panel->grab());
            p.drawPixmap(at, menu.grab());
            p.drawPixmap(beside, own->grab());
            p.end();
            QVERIFY(shot.save(shots + "/one-group-new-group.png"));
        }
        // It opens on the group, as a block.
        QList<quint32> given;
        QTimer::singleShot(0, [&given]() {
            if (CreateGroupsDialog *dlg = qobject_cast<CreateGroupsDialog *>(modalOrFixtureEditor()))
            {
                given = dlg->m_groupIds;
                dlg->accept();
            }
        });
        const int before = m_doc->fixtureGroups().size();
        own->actions().at(0)->trigger();
        QCOMPARE(given, QList<quint32>({ m_groupA }));
        QCOMPARE(m_doc->fixtureGroups().size(), before + 1);
    }
    props->setLayerLocked(steps, false);
    // A Stage Group inside another: the new one goes around it, where it is.
    {
        QMenu menu;
        QMenu *own = open(&menu, MonitorLayersPanel::NodeGroup, 902);
        QVERIFY(own != nullptr);
        QCOMPARE(own->actions().at(0)->text(), GroupMenu::newFixtureGroupText());
        QCOMPARE(own->actions().at(1)->text(), GroupMenu::newStageGroupText());
        QVERIFY2(own->actions().at(1)->isEnabled(), qPrintable(own->actions().at(1)->toolTip()));
        own->actions().at(1)->trigger();
        const quint32 outer = props->group(902).parentGroupId;
        QVERIFY(outer != 0 && outer != 901);
        QCOMPARE(props->group(outer).parentGroupId, 901u);
        QCOMPARE(props->fixtureGroup(m_fixtures.at(3)), 902u);
    }
}

/* "Should be an unlock there.." (2026-12-23): three lights on a locked plot
   layer, right-clicked, had no Unlock at all; six mounted on a fountain said
   nothing of what holds them. Each lock that holds what is picked is there by
   its name, in every tab with a row for it; a mount is said, and leads to its
   editor; what is not locked offers no Unlock. */
void ContextMenus_Test::whatHoldsItHasItsUnlockEverywhere()
{
    m_doc->setMode(Doc::Design);
    MonitorProperties *props = m_doc->monitorProperties();
    const quint32 stage = props->addLayer("Stage");
    StagePlatform *base = props->addPlatform();
    base->setName("Fountain 26 base");
    base->setLayerId(stage);
    const QList<quint32> front = m_doc->fixtureGroup(m_groupA)->fixtureList();
    for (quint32 fid : front)
    {
        props->setFixturePosition(fid, 0, 0, QVector3D(1000.0f * fid, 4000, 0));
        props->setFixtureLayer(fid, stage);
        FixtureRigProps rp = props->fixtureRigProps(fid);
        rp.deckPlatformId = base->id();
        props->setFixtureRigProps(fid, rp);
    }
    props->createGroup(901, "Band", MonitorProperties::defaultLayerId);
    const QList<quint32> band { m_fixtures.at(3), m_fixtures.at(4) };
    for (quint32 fid : band)
    {
        props->setFixturePosition(fid, 0, 0, QVector3D(1000.0f * fid, 6000, 0));
        props->setFixtureGroup(fid, 901);
    }

    QWidget host;
    Monitor mon(&host, m_doc);
    MonitorGraphicsView *plot = mon.plotView();
    MonitorLayersPanel *panel = mon.m_layersPanel;

    /* The Unlocks of @p menu, top level or in Unlock ▸ */
    auto unlocks = [](const QMenu *menu) {
        QStringList out;
        for (const QAction *a : menu->actions())
        {
            if (a->menu() == nullptr && a->text().startsWith("Unlock"))
                out << a->text();
            if (nameOf(a) == QLatin1String("ctxUnlock"))
                for (const QAction *b : a->menu()->actions())
                    if (b->text().startsWith("Unlock"))
                        out << b->text();
        }
        return out;
    };
    auto fire = [](const QMenu *menu, const QString &text) {
        for (QAction *a : menu->findChildren<QAction *>())
            if (a->text() == text)
            {
                a->trigger();
                return true;
            }
        return false;
    };
    auto select = [](QTreeWidget *tree, const QList<QTreeWidgetItem *> &rows) {
        if (rows.isEmpty() || rows.contains(nullptr))
            return false;
        selectOnly(tree, rows.first());
        for (QTreeWidgetItem *r : rows)
            r->setSelected(true);
        return true;
    };
    /* Every place that lists @p fids, right-clicked with all of them picked. */
    auto everywhere = [&](const QList<quint32> &fids, const std::function<void(const QString &, QMenu *)> &look) {
        {
            FixtureManager mgr(nullptr, m_doc);
            mgr.resize(900, 600);
            mgr.show();
            QList<QTreeWidgetItem *> rows;
            for (quint32 fid : fids)
                rows << findRow(mgr.m_fixtures_tree, [fid](QTreeWidgetItem *it) {
                    return it->data(0, PROP_ID).isValid() && it->data(0, PROP_ID).toUInt() == fid
                           && !it->data(0, PROP_GROUP).isValid() && !it->data(0, PROP_HEAD).isValid();
                });
            QVERIFY(select(mgr.m_fixtures_tree, rows));
            const QStringList problems = popupCheck([&]() {
                mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(rows.first()).center());
            }, nullptr, nullptr, [&](QMenu *m) { look("Fixtures", m); });
            QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
        }
        {
            FixtureGroupSource src(m_doc);
            src.reload();
            QList<QTreeWidgetItem *> rows;
            for (quint32 fid : fids)
                rows << findRow(&src, [fid](QTreeWidgetItem *it) {
                    return it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::FixtureNode
                           && it->data(0, FixtureGroupSource::IdRole).toUInt() == fid;
                });
            QVERIFY(select(&src, rows));
            QMenu menu;
            src.fillContextMenu(&menu, rows.first());
            VERIFY_CANON(&menu);
            look("Build", &menu);
        }
        {
            panel->reload();
            QList<QTreeWidgetItem *> rows;
            for (quint32 fid : fids)
                rows << findRow(panel->m_tree, [fid](QTreeWidgetItem *it) {
                    return it->data(0, Qt::UserRole).toInt() == MonitorLayersPanel::NodeItem
                           && it->data(0, Qt::UserRole + 1).toUInt() == fid
                           && it->data(0, Qt::UserRole + 2).toString() == "fixture";
                });
            QVERIFY(select(panel->m_tree, rows));
            QMenu menu;
            panel->buildContextMenu(&menu, rows.first());
            VERIFY_CANON(&menu);
            look("Plot Layers", &menu);
        }
        MonitorGraphicsView::MenuPlace place;
        for (quint32 fid : fids)
            place.selection << qMakePair(QStringLiteral("fixture"), fid);
        QMenu menu;
        plot->buildItemMenu(&menu, QStringLiteral("fixture"), fids.first(), place);
        VERIFY_CANON(&menu);
        look("the plot", &menu);
    };
    /* A group's row: Plot Layers, and the Show Tree's Library. */
    auto groupRows = [&](bool stageGroup, quint32 id, const std::function<void(const QString &, QMenu *)> &look) {
        {
            panel->reload();
            const int type = stageGroup ? MonitorLayersPanel::NodeGroup : MonitorLayersPanel::NodeFixtureGroup;
            QTreeWidgetItem *row = findRow(panel->m_tree, [=](QTreeWidgetItem *it) {
                return it->data(0, Qt::UserRole).toInt() == type && it->data(0, Qt::UserRole + 1).toUInt() == id;
            });
            QVERIFY(row != nullptr);
            selectOnly(panel->m_tree, row);
            QMenu menu;
            panel->buildContextMenu(&menu, row);
            VERIFY_CANON(&menu);
            look("Plot Layers", &menu);
        }
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTreeWidgetItem *row = findRow(view.library(), [=](QTreeWidgetItem *it) {
            return it->data(0, ShowTreeView::KindRole).toInt()
                       == (stageGroup ? ShowTreeView::LibStage : ShowTreeView::LibGroup)
                   && it->data(0, ShowTreeView::IdRole).toUInt() == id;
        });
        QVERIFY(row != nullptr);
        selectOnly(view.library(), row);
        QMenu menu;
        view.fillLibraryMenu(&menu, row);
        VERIFY_CANON(&menu);
        look("Show Tree", &menu);
    };
    QStringList want;
    int places = 0;
    auto same = [&](const QString &where, QMenu *menu) {
        ++places;
        QVERIFY2(unlocks(menu) == want, qPrintable(where + ": " + unlocks(menu).join(" | ") + "\n  in: " + texts(menu)));
    };

    // Nothing locked: no Unlock anywhere, and the mount is said on the plot.
    everywhere(front, same);
    everywhere(band, same);
    groupRows(false, m_groupA, same);
    groupRows(true, 901, same);
    QCOMPARE(places, 12);
    auto mountSaid = [&](const QString &where, QMenu *menu) {
        QAction *a = menu->findChild<QAction *>("editMount");
        const bool studio = where == "Plot Layers" || where == "the plot";
        QVERIFY2((a != nullptr) == studio, qPrintable(where));
        if (a != nullptr)
            QCOMPARE(a->text(), QString("Mounted on “Fountain 26 base”: Edit…"));
    };
    everywhere(front, mountSaid);
    groupRows(false, m_groupA, mountSaid);

    // The layer locked: one item, by its name.
    props->setLayerLocked(stage, true);
    plot->refreshItemLayerState();
    want = { "Unlock Plot Layer “Stage”" };
    everywhere(front, same);
    groupRows(false, m_groupA, same);

    // What they are on locked as well: both, each by its name.
    plot->setItemLocked("platform", base->id(), true);
    want << "Unlock “Fountain 26 base”";
    everywhere(front, same);
    groupRows(false, m_groupA, same);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        panel->reload();
        panel->resize(360, 520);
        QList<QTreeWidgetItem *> rows;
        for (quint32 fid : front)
            rows << findRow(panel->m_tree, [fid](QTreeWidgetItem *it) {
                return it->data(0, Qt::UserRole).toInt() == MonitorLayersPanel::NodeItem
                       && it->data(0, Qt::UserRole + 1).toUInt() == fid
                       && it->data(0, Qt::UserRole + 2).toString() == "fixture";
            });
        QVERIFY(select(panel->m_tree, rows));
        QMenu menu;
        panel->buildContextMenu(&menu, rows.first());
        QMenu *own = menu.findChild<QMenu *>("ctxUnlock");
        QVERIFY(own != nullptr);
        for (QMenu *m : { &menu, own })
        {
            m->ensurePolished();
            m->resize(m->sizeHint());
        }
        const QPoint at = panel->m_tree->mapTo(panel, panel->m_tree->visualItemRect(rows.last()).center()) + QPoint(-20, 8);
        const QPoint beside = at + QPoint(menu.width() - 4, menu.actionGeometry(own->menuAction()).top());
        menu.setActiveAction(own->menuAction());
        own->hide();
        QPixmap shot(QSize(beside.x() + own->width() + 16, at.y() + menu.height() + 16) * panel->devicePixelRatio());
        shot.setDevicePixelRatio(panel->devicePixelRatio());
        shot.fill(panel->palette().color(QPalette::Window));
        QPainter p(&shot);
        p.drawPixmap(0, 0, panel->grab());
        p.drawPixmap(at, menu.grab());
        p.drawPixmap(beside, own->grab());
        p.end();
        QVERIFY(shot.save(shots + "/unlock.png"));
    }

    // Each one lifts its own lock and nothing else, from a tab without the plot.
    auto lift = [&](const QString &from, const QString &text) {
        return [&fire, from, text](const QString &where, QMenu *menu) {
            if (where == from)
                QVERIFY2(fire(menu, text), qPrintable(texts(menu)));
        };
    };
    everywhere(front, lift("Fixtures", "Unlock “Fountain 26 base”"));
    QVERIFY(!base->locked());
    QVERIFY(props->layer(stage).locked);
    everywhere(front, lift("the plot", "Unlock Plot Layer “Stage”"));
    QVERIFY(!props->layer(stage).locked);

    // A locked Stage Group: named on its lights, and alone on its own row.
    plot->setGroupLocked(901, true);
    want = { "Unlock Stage Group “Band”", "Unlock 2 Items" };
    everywhere(band, same);
    want = { "Unlock Stage Group “Band”" };
    groupRows(true, 901, same);
    groupRows(true, 901, lift("Show Tree", "Unlock Stage Group “Band”"));
    QVERIFY(!plot->groupLocks(901).some());

    // One light's own lock.
    props->setFixtureLocked(m_fixtures.at(5), true);
    props->setFixturePosition(m_fixtures.at(5), 0, 0, QVector3D(9000, 6000, 0));
    want = { "Unlock Position" };
    everywhere({ m_fixtures.at(5) }, same);
}

/* "when we select a fixture.. is there a way to see which groups it's in?"
   (2026-12-23). First in Group ▸: the groups they are in, of both kinds, how
   many of them each holds, and choosing one goes to it. The same words on
   every tab are theSameSelectionHasTheSameMenuEverywhere's. */
void ContextMenus_Test::whichGroupsTheLightsAreIn()
{
    m_doc->setMode(Doc::Design);
    MonitorProperties *props = m_doc->monitorProperties();
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("All");
    QVERIFY(m_doc->addFixtureGroup(all));
    for (quint32 fid : std::as_const(m_fixtures))
        all->assignFixture(fid);
    props->createGroup(901, "Band", MonitorProperties::defaultLayerId);
    props->createGroup(902, "Drums", MonitorProperties::defaultLayerId, 901);
    props->setFixtureGroup(m_fixtures.at(0), 902);
    Fixture *spare = new Fixture(m_doc);
    spare->setName("Spare");
    spare->setChannels(1);
    spare->setAddress(100);
    QVERIFY(m_doc->addFixture(spare));

    QWidget host;
    Monitor mon(&host, m_doc);
    QList<quint32> shown;                           // the group rows chosen
    auto group = [&](QMenu *menu, const QList<quint32> &fids) {
        ContextMenu cm(menu);
        ContextMenus::RigPlace place;
        place.selectGroups = [&shown](const QList<quint32> &ids) { shown = ids; };
        ContextMenus::fixture(cm, m_doc, fids, place);
        cm.finish();
        return menu->findChild<QMenu *>("ctxGroup");
    };
    auto words = [](const QMenu *m) {
        QStringList out;
        for (const QAction *a : m->actions())
            out << (a->isSeparator() ? QStringLiteral("---") : a->text());
        return out;
    };
    // In three: a list, each kind under its heading.
    {
        QMenu menu;
        QMenu *g = group(&menu, { m_fixtures.at(0) });
        QVERIFY(g != nullptr);
        QMenu *in = g->actions().first()->menu();
        QVERIFY(in != nullptr);
        QCOMPARE(in->title(), QString("In 3 Groups"));
        QCOMPARE(words(in), QStringList({ "Fixture Groups", "All", "Front", "---", "Stage Groups", "Band / Drums" }));
        QVERIFY(!in->actions().at(0)->isEnabled());
        in->actions().at(2)->trigger();
        QCOMPARE(shown, QList<quint32>({ m_groupA }));
        // A Stage Group has no row here: what is in it is selected.
        in->actions().at(5)->trigger();
        QCOMPARE(m_doc->programmerSelection(), QList<quint32>({ m_fixtures.at(0) }));
    }
    if (const QString shots = qEnvironmentVariable("QLC_SHOT_DIR"); !shots.isEmpty())
    {
        // The Fixtures tab with its Groups column, the hover list and the menu beside it.
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(1000, 460);
        mgr.show();
        QTreeWidget *tree = mgr.m_fixtures_tree;
        QTreeWidgetItem *row = findRow(tree, [this](QTreeWidgetItem *it) {
            return it->data(0, PROP_ID).isValid() && it->data(0, PROP_ID).toUInt() == m_fixtures.at(0)
                   && !it->data(0, PROP_HEAD).isValid();
        });
        QVERIFY(row != nullptr);
        for (QTreeWidgetItem *up = row->parent(); up != nullptr; up = up->parent())
            up->setExpanded(true);
        selectOnly(tree, row);
        mgr.m_splitter->setSizes({ 560, 440 });
        QApplication::processEvents();
        QMenu menu;
        QMenu *g = group(&menu, { m_fixtures.at(0) });
        QMenu *in = g->actions().first()->menu();
        for (QMenu *m : { g, in })
        {
            m->ensurePolished();
            m->resize(m->sizeHint());
        }
        g->setActiveAction(in->menuAction());
        in->hide();
        QWidget *list = mgr.m_splitter->widget(0);
        QLabel tip(row->toolTip(mgr.m_fixtures_tree->groupsColumn()));
        tip.setPalette(QToolTip::palette());
        tip.setAutoFillBackground(true);
        tip.setFrameStyle(QFrame::Box);
        tip.setMargin(4);
        tip.resize(tip.sizeHint());
        const QRect cell = tree->visualItemRect(row);
        const QPoint hover = tree->viewport()->mapTo(list, QPoint(
            tree->columnViewportPosition(mgr.m_fixtures_tree->groupsColumn()) + 24, cell.bottom()));
        const QPoint at(list->width() + 12, 40), beside = at + QPoint(g->width() - 4, 0);
        const QSize size(beside.x() + in->width() + 12, list->height());
        QPixmap shot(size * mgr.devicePixelRatio());
        shot.setDevicePixelRatio(mgr.devicePixelRatio());
        shot.fill(mgr.palette().color(QPalette::Window));
        QPainter p(&shot);
        p.drawPixmap(0, 0, list->grab());
        p.drawPixmap(hover, tip.grab());
        p.drawPixmap(at, g->grab());
        p.drawPixmap(beside, in->grab());
        p.end();
        QVERIFY(shot.save(shots + "/in-which-groups.png"));
    }
    // Several lights: how many of them each holds, there and in Add to.
    {
        QMenu menu;
        QMenu *g = group(&menu, { m_fixtures.at(1), m_fixtures.at(2), m_fixtures.at(3) });
        QMenu *in = g->actions().first()->menu();
        QVERIFY(in != nullptr);
        QCOMPARE(in->title(), QString("In 3 Fixture Groups"));
        QCOMPARE(words(in), QStringList({ "All", "Back (1 of 3)", "Front (2 of 3)" }));
        const QMenu *add = g->findChild<QMenu *>("ctxAddToFixtureGroup");
        QVERIFY(add != nullptr);
        QStringList ticked;
        for (const QAction *a : add->actions())
            if (a->isChecked())
                ticked << a->text();
        QCOMPARE(ticked, QStringList("All"));
        QVERIFY2(words(add).contains("Front (2 of 3)"), qPrintable(words(add).join(" | ")));
    }
    // In one: named, with no submenu. In none: said.
    m_doc->deleteFixtureGroup(all->id());
    {
        QMenu menu;
        QCOMPARE(group(&menu, { m_fixtures.at(4) })->actions().first()->text(), QString("In Fixture Group “Back”"));
    }
    {
        QMenu menu;
        const QAction *none = group(&menu, { spare->id() })->actions().first();
        QCOMPARE(none->text(), QString("In No Group"));
        QVERIFY(!none->isEnabled());
    }
    // The hover text of every list of lights.
    const GroupMembership of(m_doc);
    QCOMPARE(of.countText(m_fixtures.at(0)), QString("2"));
    QCOMPARE(of.names(m_fixtures.at(0)), QString("In 2 groups:\n  Front\n  Band / Drums (Stage Group)"));
    QCOMPARE(of.names(spare->id()), QString("Not in a group"));
}

/* "There's no way to select multiple fixtures and groups -> New Group" and
   "should be consistent look/behavior in both Fixtures and Studio tab" (his
   show, 2026-12-13). A group picked beside a fixture from another group
   makes one new group of both -- the group as a block, the fixture whole --
   through the one dialog (CreateGroupsDialog) from the Fixtures tab's
   toolbar, Plot Layers (right-click the fixture or the group) and Build.
   Plot Layers took the group as its members from a fixture's row and
   dropped the fixtures from a group's; the plot and Build had another
   dialog for fixtures alone. */
void ContextMenus_Test::fixturesAndGroupsMakeANewGroupEverywhere()
{
    QWidget host;
    Monitor mon(&host, m_doc);
    const quint32 loose = m_fixtures.at(3);         // in Back, picked alone
    struct Seen { bool shown = false; QList<quint32> fixtures, groups; };
    /* The dialog that opens: what it was given; cancelled, nothing made. */
    auto watch = [](Seen *seen) {
        QTimer::singleShot(0, [seen]() {
            QWidget *w = modalOrFixtureEditor();
            if (CreateGroupsDialog *dlg = qobject_cast<CreateGroupsDialog *>(w))
            {
                seen->shown = true;
                seen->fixtures = dlg->m_loose;
                seen->groups = dlg->m_groupIds;
                dlg->reject();
            }
            else if (w != nullptr)
                w->close();
        });
    };
    const int groupsBefore = m_doc->fixtureGroups().size();
    auto check = [&](const Seen &seen, const char *where) {
        QVERIFY2(seen.shown, where);
        QVERIFY2(seen.groups == QList<quint32>({ m_groupA }), where);
        QVERIFY2(seen.fixtures == QList<quint32>({ loose }), where);
        QCOMPARE(m_doc->fixtureGroups().size(), groupsBefore);
    };

    // The Fixtures tab: the toolbar's group menu ends with it.
    {
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(900, 600);
        mgr.show();
        QTreeWidgetItem *grow = findRow(mgr.m_fixtures_tree, [this](QTreeWidgetItem *it) {
            return it->data(0, PROP_GROUP).isValid() && it->data(0, PROP_GROUP).toUInt() == m_groupA;
        });
        QTreeWidgetItem *frow = findRow(mgr.m_fixtures_tree, [loose](QTreeWidgetItem *it) {
            return it->data(0, PROP_ID).isValid() && it->data(0, PROP_ID).toUInt() == loose
                   && !it->data(0, PROP_HEAD).isValid();
        });
        QVERIFY(grow != nullptr && frow != nullptr);
        selectOnly(mgr.m_fixtures_tree, grow);
        frow->setSelected(true);
        mgr.slotSelectionChanged();
        QVERIFY(mgr.m_groupAction->isEnabled());
        mgr.updateGroupMenu();
        QAction *make = nullptr;
        for (QAction *a : mgr.m_groupMenu->actions())
            if (a->objectName() == QLatin1String("groupMenuCreateFromSelection"))
                make = a;
        QVERIFY(make != nullptr);
        QCOMPARE(make->text(), ContextMenus::createGroupFromSelectionText());
        Seen seen;
        watch(&seen);
        mgr.slotGroupSelected(make);
        check(seen, "Fixtures tab toolbar");

        // Picking an existing group: the group picked goes in as a block too.
        FixtureGroup *back = m_doc->fixtureGroup(m_groupB);
        QAction *intoBack = nullptr;
        for (QAction *a : mgr.m_groupMenu->actions())
            if (a->data().isValid() && a->data().toULongLong() == qulonglong(back))
                intoBack = a;
        QVERIFY(intoBack != nullptr);
        mgr.slotGroupSelected(intoBack);
        back = m_doc->fixtureGroup(m_groupB);
        QVERIFY(back != nullptr);
        QVERIFY(back->headSubGroupMap().values().contains(FixtureGroup::subGroupTagFor(m_groupA)));
    }

    // Plot Layers: right-click the fixture, then the group.
    {
        MonitorLayersPanel *panel = mon.m_layersPanel;
        QVERIFY(panel != nullptr);
        panel->reload();
        panel->m_tree->expandAll();
        QTreeWidgetItem *grow = findRow(panel->m_tree, [this](QTreeWidgetItem *it) {
            return it->data(0, Qt::UserRole).toInt() == MonitorLayersPanel::NodeFixtureGroup
                   && it->data(0, Qt::UserRole + 1).toUInt() == m_groupA;
        });
        QTreeWidgetItem *frow = nullptr;
        for (QTreeWidgetItemIterator it(panel->m_tree); *it && frow == nullptr; ++it)
            if ((*it)->data(0, Qt::UserRole).toInt() == MonitorLayersPanel::NodeItem
                && (*it)->data(0, Qt::UserRole + 2).toString() == QLatin1String("fixture")
                && (*it)->data(0, Qt::UserRole + 1).toUInt() == loose)
                frow = *it;
        QVERIFY(grow != nullptr);
        QVERIFY2(frow != nullptr, "Plot Layers lists no row for the fixture");
        for (QTreeWidgetItem *clicked : { frow, grow })
        {
            selectOnly(panel->m_tree, grow);
            frow->setSelected(true);
            QMenu menu;
            panel->buildContextMenu(&menu, clicked);
            QAction *make = menu.findChild<QAction *>("ctxCreateGroupFromSelection");
            QVERIFY(make != nullptr);
            Seen seen;
            watch(&seen);
            make->trigger();
            check(seen, clicked == frow ? "Plot Layers, the fixture's row" : "Plot Layers, the group's row");
        }
    }

    // Build ▸ Groups & fixtures.
    {
        FixtureGroupSource src(m_doc);
        src.reload();
        src.expandAll();
        QTreeWidgetItem *grow = findRow(&src, [this](QTreeWidgetItem *it) {
            return it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::GroupNode
                   && it->data(0, FixtureGroupSource::IdRole).toUInt() == m_groupA;
        });
        QTreeWidgetItem *frow = findRow(&src, [loose](QTreeWidgetItem *it) {
            return it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::FixtureNode
                   && it->data(0, FixtureGroupSource::IdRole).toUInt() == loose;
        });
        QVERIFY(grow != nullptr && frow != nullptr);
        selectOnly(&src, grow);
        frow->setSelected(true);
        QMenu menu;
        src.fillContextMenu(&menu, frow);
        QAction *make = menu.findChild<QAction *>("ctxCreateGroupFromSelection");
        QVERIFY(make != nullptr);
        Seen seen;
        watch(&seen);
        make->trigger();
        check(seen, "Build");
    }
}

/* Pictures for the record (CONTEXTMENUS_SHOTS=dir): the menu as drawn,
   with its tooltip under it. */
static void saveMenuShot(QMenu *menu, const QString &name)
{
    const QString dir = qEnvironmentVariable("CONTEXTMENUS_SHOTS");
    if (dir.isEmpty())
        return;
    menu->ensurePolished();
    menu->adjustSize();
    const QPixmap pm = menu->grab();
    QAction *locate = menu->findChild<QAction *>("ctxLocate");
    const QString tip = locate != nullptr ? QStringLiteral("Locate tip: ") + locate->toolTip() : QString();
    QFont f = menu->font();
    const QFontMetrics fm(f);
    const QSize logical = pm.deviceIndependentSize().toSize();
    const int w = qMax(logical.width(), fm.horizontalAdvance(tip) + 16);
    const qreal dpr = pm.devicePixelRatio();
    QPixmap out(qCeil(w * dpr), qCeil((logical.height() + fm.height() + 12) * dpr));
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::white);
    QPainter p(&out);
    p.drawPixmap(0, 0, pm);
    p.setFont(f);
    p.setPen(Qt::black);
    p.drawText(QRect(8, logical.height() + 4, w - 16, fm.height() + 4), Qt::AlignLeft, tip);
    p.end();
    QDir().mkpath(dir);
    const QString scale = qEnvironmentVariable("QT_SCALE_FACTOR", "1");
    out.save(QDir(dir).filePath(name + "-x" + scale + ".png"));
}

/* Build ▸ Groups & fixtures, right-click a hazer: Locate is there, greyed,
   and its tip says why -- flashing a hazer fires its output. With a light
   beside it, Locate flashes the light and says the hazer is left alone. */
void ContextMenus_Test::locateIsGreyedOnAHazerAndSaysWhy()
{
    QWidget host;
    Monitor mon(&host, m_doc);
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Hazer");
    def->setType(QLCFixtureDef::Hazer);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Std");
    QLCChannel *out = new QLCChannel();
    out->setName("Output Volume");
    out->setGroup(QLCChannel::Intensity);
    def->addChannel(out);
    mode->insertChannel(out, 0);
    def->addMode(mode);
    Fixture *hazer = new Fixture(m_doc);
    hazer->setFixtureDefinition(def, mode);
    hazer->setName("Hazer");
    hazer->setAddress(300);
    QVERIFY(m_doc->addFixture(hazer));
    const quint32 hid = hazer->id();
    auto drop = qScopeGuard([this, hid]() { m_doc->deleteFixture(hid); });

    FixtureGroupSource src(m_doc);
    src.reload();
    auto rowOf = [&src](quint32 fid) {
        return findRow(&src, [fid](QTreeWidgetItem *it) {
            return it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::FixtureNode
                   && it->data(0, FixtureGroupSource::IdRole).toUInt() == fid;
        });
    };
    QTreeWidgetItem *row = rowOf(hid);
    QVERIFY(row != nullptr);
    selectOnly(&src, row);
    {
        QMenu menu;
        src.fillContextMenu(&menu, row);
        QAction *locate = menu.findChild<QAction *>("ctxLocate");
        QVERIFY(locate != nullptr);
        QVERIFY(!locate->isEnabled());
        QVERIFY2(locate->toolTip().contains("hazer"), qPrintable(locate->toolTip()));
        saveMenuShot(&menu, "locate-hazer");
    }

    // With a dimmer too: Locate works, and says the hazer is left alone.
    QTreeWidgetItem *dimRow = rowOf(m_fixtures.first());
    QVERIFY(dimRow != nullptr);
    src.clearSelection();
    row->setSelected(true);
    dimRow->setSelected(true);
    {
        QMenu menu;
        src.fillContextMenu(&menu, row);
        QAction *locate = menu.findChild<QAction *>("ctxLocate");
        QVERIFY(locate != nullptr);
        QVERIFY(locate->isEnabled());
        QVERIFY2(locate->toolTip().contains("left alone"), qPrintable(locate->toolTip()));
        saveMenuShot(&menu, "locate-hazer-and-dimmer");
    }
}

void ContextMenus_Test::aFixtureHasOneMenuEverywhere()
{
    QWidget host;
    Monitor mon(&host, m_doc);
    const quint32 fid = m_fixtures.first();
    const QStringList canon = { "ctxFixtureProperties", "ctxFixtures", "ctxGroup", "useInCueMenu", "ctxLocate",
                                "whyOnAction", "ctxPatch", "outputRulesAction", "ctxParkHere", "ctxSelect",
                                "ctxRename" };

    // Build ▸ Groups & fixtures.
    {
        FixtureGroupSource src(m_doc);
        src.reload();
        QTreeWidgetItem *row = findRow(&src, [fid](QTreeWidgetItem *it) {
            return it->data(0, FixtureGroupSource::KindRole).toInt() == FixtureGroupSource::FixtureNode
                   && it->data(0, FixtureGroupSource::IdRole).toUInt() == fid;
        });
        QVERIFY(row != nullptr);
        selectOnly(&src, row);
        QMenu menu;
        src.fillContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(canonItems(&menu), canon);
        QMenu *group = menu.findChild<QMenu *>("ctxGroup");
        QVERIFY(group != nullptr);
        QVERIFY(group->actions().contains(menu.findChild<QAction *>("ctxCreateGroupFromSelection")));
    }

    // The Fixtures tab: its own Patch (it also places staged fixtures) has
    // the canon's name and place.
    {
        FixtureManager mgr(nullptr, m_doc);
        mgr.resize(900, 600);
        mgr.show();
        QTreeWidgetItem *row = findRow(mgr.m_fixtures_tree, [fid](QTreeWidgetItem *it) {
            return it->data(0, PROP_ID).isValid() && it->data(0, PROP_ID).toUInt() == fid
                   && !it->data(0, PROP_GROUP).isValid() && !it->data(0, PROP_HEAD).isValid();
        });
        QVERIFY(row != nullptr);
        selectOnly(mgr.m_fixtures_tree, row);
        QStringList items;
        const QStringList problems = popupCheck([&]() {
            mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(row).center());
        }, &items);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
        QCOMPARE(items, canon);
    }

    // The Library.
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTreeWidget *lib = view.library();
        QTreeWidgetItem *row = findRow(lib, [fid](QTreeWidgetItem *it) {
            return it->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibFixture
                   && it->data(0, ShowTreeView::IdRole).toUInt() == fid;
        });
        if (row != nullptr)   // the Library lists loose fixtures only when there are some
        {
            selectOnly(lib, row);
            QMenu menu;
            view.fillLibraryMenu(&menu, row);
            VERIFY_CANON(&menu);
            QCOMPARE(canonItems(&menu), canon);
        }
    }

    // Build ▸ Scenes: a fixed fixture of a scene.
    {
        Scene *s = new Scene(m_doc);
        s->setName("Cold");
        m_doc->addFunction(s);
        s->addFixture(fid);
        ProgrammingOutline outline(m_doc);
        outline.resize(400, 400);
        outline.show();
        outline.rebuild();
        outline.expandAll();
        QTreeWidgetItem *row = findRow(&outline, [fid](QTreeWidgetItem *it) {
            return it->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::FixtureRow
                   && it->data(0, ProgrammingOutline::IdRole).toUInt() == fid;
        });
        QVERIFY(row != nullptr);
        selectOnly(&outline, row);
        QMenu menu;
        outline.fillContextMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(canonItems(&menu), canon);
    }
}

/* "can we put the name/universe/dmx channels/tour vs house.. etc. anything
   else useful in the top of the right click menu .. RN we get a small font
   name somewhat adjacent but not very readable even when zoomed" (his ask,
   2026-12-28, of the rig view). Read in the rig view itself, as it opens. */
void ContextMenus_Test::aLightsMenuStartsWithWhatItIs()
{
    m_doc->setMode(Doc::Design);
    QLCFixtureDef *def = new QLCFixtureDef();
    QCOMPARE(def->loadXML(QStringLiteral(INTERNAL_FIXTUREDIR) + "/Chauvet/Chauvet-Rogue-R2-Spot.qxf"), QFile::NoError);
    m_doc->fixtureDefCache()->addFixtureDef(def);
    QLCFixtureMode *mode = def->modes().first();
    while (m_doc->inputOutputMap()->universesCount() < 2)
        m_doc->inputOutputMap()->addUniverse();
    m_doc->inputOutputMap()->setUniverseName(1, "Stage Left");
    MonitorProperties *props = m_doc->monitorProperties();
    Truss *truss = props->addTruss();
    truss->setName("FOH");
    truss->setType(Truss::Horizontal);
    truss->setOrigin(QVector3D(1.0f, 4.0f, 6.0f));
    truss->setDirection(QPointF(1.0, 0.0));
    truss->setLength(9.0f);
    QList<quint32> movers;
    for (int i = 0; i < 4; ++i)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(QString("MOV-%1").arg(i + 1));
        f->setFixtureDefinition(def, mode);
        f->setUniverse(1);
        f->setAddress(quint32(100 + i * mode->channels().size()));
        QVERIFY(m_doc->addFixture(f));
        props->setFixturePosition(f->id(), 0, 0, QVector3D(2000.0f * (i + 1), 4000, 6000));
        FixtureRigProps rp;
        rp.trussId = truss->id();
        rp.trussOffset = 1.0f + 2.0f * float(i);
        props->setFixtureRigProps(f->id(), rp);
        movers << f->id();
    }
    FixtureGroup *group = new FixtureGroup(m_doc);
    group->setName("Movers");
    group->setSize(QSize(4, 1));
    QVERIFY(m_doc->addFixtureGroup(group));
    for (int i = 0; i < movers.size(); ++i)
        group->assignFixture(movers.at(i), QLCPoint(i, 0));
    group->setOwner(RigOwner::House);

    QWidget host;
    Monitor mon(&host, m_doc);
    mon.showStageOverview();
    StructureStudioView *view = mon.stageOverviewView();
    QVERIFY(view != nullptr);
    const quint32 fid = movers.at(1);

    /* Right-click @p fid in the rig view; @p look gets the menu as it is open. */
    auto open = [&](const std::function<void(QMenu *)> &look) {
        /* The pointer is where a right-click leaves it, at the menu's corner:
           Qt closes any menu clicked within a few pixels of where the pointer
           was as it opened, and an earlier test may have left it anywhere. */
        const QPoint at(view->mapToGlobal(QPoint(60, 40)));
        QTest::mouseMove(view->window()->windowHandle(), view->window()->mapFromGlobal(at));
        QCoreApplication::processEvents();
        return popupCheck([&]() { emit view->canvasContextMenu(at, fid); },
                          nullptr, nullptr, look);
    };
    auto facts = [&]() { return FixtureCard::facts(m_doc, { fid }); };

    QStringList problems = open([&](QMenu *menu) {
        QAction *first = menu->actions().value(0);
        QCOMPARE(first->objectName(), FixtureCard::objectNameOf());
        QVERIFY(menu->actions().value(1)->isSeparator());
        FixtureCard *card = menu->findChild<FixtureCard *>();
        QVERIFY(card != nullptr && card->isVisible());
        QVERIFY2(menu->rect().contains(card->geometry()),
                 qPrintable(QStringLiteral("card %1,%2 %3x%4 (hint %5x%6) in a menu %7x%8")
                                .arg(card->x()).arg(card->y()).arg(card->width()).arg(card->height())
                                .arg(card->sizeHint().width()).arg(card->sizeHint().height())
                                .arg(menu->width()).arg(menu->height())));
        QCOMPARE(first->text(), facts().plainText());

        // Nothing to choose: a click on it leaves the menu open, the arrows pass it by.
        QTest::mouseClick(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
        QVERIFY(menu->isVisible());
        QTest::keyClick(menu, Qt::Key_Down);
        QVERIFY(menu->activeAction() != nullptr && menu->activeAction() != first);

        /* To be read: the name larger than the menu's own words, and all of
           it in full ink, though the item is greyed. */
        const QFontMetrics fm(menu->font());
        QVERIFY(card->m_titleRect.height() > fm.height());
        const QImage img = card->grab().toImage();
        const QColor ink = menu->palette().color(QPalette::Active, QPalette::WindowText);
        const QColor page = img.pixelColor(img.width() - 2, 1);
        const qreal dpr = img.devicePixelRatio();
        auto reads = [&](const QRect &r) {
            double best = 0;
            for (int y = int(r.top() * dpr); y < int(r.bottom() * dpr); ++y)
                for (int x = int(r.left() * dpr); x < int(r.right() * dpr); ++x)
                    best = qMax(best, StateColours::contrast(img.pixelColor(x, y), page));
            return best;
        };
        const double full = StateColours::contrast(ink, page);
        QVERIFY2(reads(card->m_titleRect) > full * 0.9, qPrintable(QString::number(reads(card->m_titleRect))));
        for (const auto &l : std::as_const(card->m_lineRects))
        {
            QVERIFY(reads(l.first) >= 4.5);
            QVERIFY(reads(l.second) >= 4.5);
        }
    });
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));

    const int from = 101 + int(mode->channels().size());
    const int to = from + int(mode->channels().size()) - 1;
    FixtureCard::Facts f = facts();
    QCOMPARE(f.title, QString("MOV-2"));
    QVERIFY2(f.kind.startsWith("Moving Head · Chauvet Rogue R2 Spot · " + mode->name()), qPrintable(f.kind));
    QCOMPARE(f.text("DMX"), QString("Universe 2 (Stage Left), channels %1–%2").arg(from).arg(to));
    QCOMPARE(f.text("Output"), QString("This universe goes nowhere yet"));
    QCOMPARE(f.text("Owner"), QString("House (set on “Movers”)"));
    QCOMPARE(f.text("Mounted on"), QString("Truss FOH · %1 along, %2 above the deck")
                 .arg(MeasurementUnits::formatMetres(3.0),
                      MeasurementUnits::formatMetres(double(props->fixtureRigPosition(fid).z()))));
    QCOMPARE(f.text("Groups"), QString("Movers"));
    QCOMPARE(f.text("On the plot"), QString());         // nothing to say: no line
    QCOMPARE(f.text("Behaves as"), QString());

    // What needs doing is amber on a dark theme too, a Mac's see-through rows and all.
    {
        QVERIFY(f.lines.at(1).name == "Output" && f.lines.at(1).warning && !f.lines.at(0).warning);
        QPalette dark;
        dark.setColor(QPalette::Window, QColor(45, 45, 48));
        dark.setColor(QPalette::Base, QColor(30, 30, 32));
        dark.setColor(QPalette::AlternateBase, QColor(255, 255, 255, 13));
        dark.setColor(QPalette::WindowText, QColor(230, 230, 230));
        FixtureCard card(f);
        card.setPalette(dark);
        card.setAutoFillBackground(true);
        card.resize(card.sizeHint());
        const QImage img = card.grab().toImage();
        const qreal dpr = img.devicePixelRatio();
        auto colourful = [&](const QRect &r) {
            int most = 0;
            for (int y = int(r.top() * dpr); y < int(r.bottom() * dpr); ++y)
                for (int x = int(r.left() * dpr); x < int(r.right() * dpr); ++x)
                    most = qMax(most, img.pixelColor(x, y).red() - img.pixelColor(x, y).blue());
            return most;
        };
        QVERIFY(colourful(card.m_lineRects.at(0).second) < 40);
        QVERIFY(colourful(card.m_lineRects.at(1).second) > 100);
    }

    // Each follows the show.
    m_doc->fixture(fid)->setOwner(RigOwner::Rental);
    QCOMPARE(facts().text("Owner"), QString("Rental"));
    props->setFixtureUnit(fid, 4);
    props->setFixtureChannel(fid, 12);
    props->setFixturePurpose(fid, "Front wash");
    QCOMPARE(facts().text("On the plot"), QString("Unit # 4, Channel 12"));
    QCOMPARE(facts().text("Purpose"), QString("Front wash"));
    m_doc->fixture(fid)->setPatched(false);
    f = facts();
    QCOMPARE(f.text("DMX"), QString("Not patched"));
    QVERIFY(f.lines.first().warning);
    QCOMPARE(f.text("Output"), QString());

    // Read only, in Operate too.
    m_doc->setMode(Doc::Operate);
    problems = open([&](QMenu *menu) {
        QCOMPARE(menu->actions().value(0)->text(), facts().plainText());
    });
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
    m_doc->setMode(Doc::Design);

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shots.isEmpty())
        return;
    m_doc->fixture(fid)->setPatched(true);
    m_doc->fixture(fid)->setOwner(RigOwner::Unset);
    QDir().mkpath(shots);
    const QPalette was = qApp->palette();
    const QString sheet = qApp->styleSheet();
    auto back = qScopeGuard([&]() { qApp->setPalette(was); qApp->setStyleSheet(sheet); });
    for (bool dark : { true, false })
    {
        QPalette pal = was;
        const QColor window = dark ? QColor(45, 45, 48) : QColor(240, 240, 240);
        const QColor text = dark ? QColor(230, 230, 230) : QColor(20, 20, 20);
        for (QPalette::ColorRole r : { QPalette::Window, QPalette::Button })
            pal.setColor(r, window);
        for (QPalette::ColorRole r : { QPalette::Base, QPalette::AlternateBase })
            pal.setColor(r, dark ? QColor(30, 30, 32) : QColor(255, 255, 255));
        for (QPalette::ColorRole r : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
            pal.setColor(r, text);
        qApp->setPalette(pal);
        qApp->setStyleSheet(AppUtil::getStyleSheet("APPLICATION"));
        view->window()->resize(1100, 760);
        QCoreApplication::processEvents();
        for (const QList<quint32> &picked : { QList<quint32>({ fid }), movers + m_fixtures.mid(0, 2) })
        {
            view->setHighlight(picked);
            problems = popupCheck([&]() {
                emit view->canvasContextMenu(view->mapToGlobal(view->rect().center()), fid);
            }, nullptr, nullptr, [&](QMenu *menu) {
                const QPixmap top = menu->grab();
                QPixmap shot = view->window()->grab();
                QPainter p(&shot);
                p.drawPixmap(view->mapTo(view->window(), view->rect().center()) - QPoint(0, 160), top);
                p.end();
                const QString name = QStringLiteral("rig-menu-%1-%2").arg(picked.size() == 1 ? "one" : "several",
                                                                          dark ? "dark" : "light");
                QVERIFY(shot.save(QDir(shots).filePath(name + ".png")));
                QVERIFY(top.save(QDir(shots).filePath(name + "-menu.png")));
            });
            QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
        }
    }
}

void ContextMenus_Test::severalLightsAreAddedUpOverTheirMenu()
{
    m_doc->setMode(Doc::Design);
    QWidget host;
    Monitor mon(&host, m_doc);
    auto menuOn = [&](const QList<quint32> &fids, QMenu *menu) {
        MonitorGraphicsView::MenuPlace place;
        for (quint32 f : fids)
            place.selection << qMakePair(QStringLiteral("fixture"), f);
        mon.plotView()->buildItemMenu(menu, QStringLiteral("fixture"), fids.first(), place);
    };
    // Six dimmers in a row: one span, one owner, no line for what none has.
    {
        QMenu menu;
        menuOn(m_fixtures, &menu);
        VERIFY_CANON(&menu);
        QCOMPARE(menu.actions().value(0)->text(),
                 QString("6 Fixtures\nDimmer, 1 channel\nNames: Dim 1, Dim 2, Dim 3, Dim 4, Dim 5, Dim 6\n"
                         "DMX: Universe 1, channels 1–6\nOwner: Tour"));
    }
    // A gap in the addresses, one not patched, one the house's, a second universe.
    while (m_doc->inputOutputMap()->universesCount() < 2)
        m_doc->inputOutputMap()->addUniverse();
    m_doc->fixture(m_fixtures.at(2))->setPatched(false);
    m_doc->fixture(m_fixtures.at(4))->setOwner(RigOwner::House);
    m_doc->fixture(m_fixtures.at(5))->setUniverse(1);
    const FixtureCard::Facts f = FixtureCard::facts(m_doc, m_fixtures);
    QCOMPARE(f.text("DMX"), QString("Universe 1, channels 1–2, 4–5\nUniverse 2, channel 6"));
    QCOMPARE(f.text("Not patched"), QString("1 of them"));
    QCOMPARE(f.text("Owner"), QString("5 Tour, 1 House"));
    // Every one is counted; the names stop at six.
    QList<quint32> many = m_fixtures;
    for (int i = 0; i < 4; ++i)
    {
        Fixture *fx = new Fixture(m_doc);
        fx->setName(QString("Dim %1").arg(i + 7));
        fx->setUniverse(0);
        fx->setAddress(quint32(40 + i));
        fx->setChannels(1);
        QVERIFY(m_doc->addFixture(fx));
        many << fx->id();
    }
    const FixtureCard::Facts all = FixtureCard::facts(m_doc, many);
    QCOMPARE(all.title, QString("10 Fixtures"));
    QVERIFY2(all.text("Names").endsWith("and 4 more"), qPrintable(all.text("Names")));

    // A group has its own name on its first item: no card.
    MonitorLayersPanel *panel = mon.m_layersPanel;
    panel->reload();
    QTreeWidgetItem *row = findRow(panel->m_tree, [this](QTreeWidgetItem *it) {
        return it->data(0, Qt::UserRole).toInt() == MonitorLayersPanel::NodeFixtureGroup
               && it->data(0, Qt::UserRole + 1).toUInt() == m_groupA;
    });
    QVERIFY(row != nullptr);
    selectOnly(panel->m_tree, row);
    QMenu menu;
    panel->buildContextMenu(&menu, row);
    QVERIFY(menu.findChild<QAction *>(FixtureCard::objectNameOf()) == nullptr);
}

void ContextMenus_Test::theFixtureGroupItemsWork()
{
    QWidget parent;
    int changed = 0;
    ContextMenus::RigPlace place;
    place.parent = &parent;
    place.changed = [&changed]() { ++changed; };

    // Rename… (a dialog where the list cannot edit in place).
    {
        QMenu menu;
        ContextMenu cm(&menu);
        ContextMenus::fixtureGroup(cm, m_doc, { m_groupA }, place);
        cm.finish();
        QAction *rename = menu.findChild<QAction *>("ctxRename");
        QVERIFY(rename != nullptr);
        QCOMPARE(rename->text(), QString("Rename…"));
        QTimer::singleShot(0, []() {
            if (QInputDialog *d = qobject_cast<QInputDialog *>(modalOrFixtureEditor()))
            {
                d->setTextValue("Front Wash");
                d->accept();
            }
        });
        rename->trigger();
        QCOMPARE(m_doc->fixtureGroup(m_groupA)->name(), QString("Front Wash"));
        QCOMPARE(changed, 1);
    }

    // Inline where the list can: "Rename", no dialog.
    {
        quint32 renamed = 0;
        ContextMenus::RigPlace inPlace = place;
        inPlace.renameInPlace = [&renamed](quint32 gid) { renamed = gid; };
        QMenu menu;
        ContextMenu cm(&menu);
        ContextMenus::fixtureGroup(cm, m_doc, { m_groupA }, inPlace);
        cm.finish();
        QAction *rename = menu.findChild<QAction *>("ctxRename");
        QCOMPARE(rename->text(), QString("Rename"));
        rename->trigger();
        QCOMPARE(renamed, m_groupA);
    }

    // Two groups: one New Fixture Group from them, Delete both (asked), no
    // Edit Head Layout for two, and Rename greyed with the reason.
    {
        QMenu menu;
        ContextMenu cm(&menu);
        ContextMenus::fixtureGroup(cm, m_doc, { m_groupA, m_groupB }, place);
        cm.finish();
        QVERIFY(menu.findChild<QAction *>("ctxEditHeadLayout") == nullptr);
        QAction *rename = menu.findChild<QAction *>("ctxRename");
        QVERIFY(rename != nullptr && !rename->isEnabled());
        QCOMPARE(rename->toolTip(), QString("Select one group"));
        QVERIFY(menu.findChild<QAction *>("ctxCreateGroupFromSelection") != nullptr);
        QAction *del = menu.findChild<QAction *>("ctxDeleteGroup");
        QVERIFY(del != nullptr);
        QCOMPARE(del->text(), QString("Delete 2 Fixture Groups…"));
        QTimer::singleShot(0, []() {
            if (QMessageBox *mb = qobject_cast<QMessageBox *>(modalOrFixtureEditor()))
                mb->findChild<QPushButton *>("rigDeleteYes")->click();
        });
        del->trigger();
        QVERIFY(m_doc->fixtureGroup(m_groupA) == nullptr);
        QVERIFY(m_doc->fixtureGroup(m_groupB) == nullptr);
        for (quint32 fid : m_fixtures)
            QVERIFY(m_doc->fixture(fid) != nullptr);    // the fixtures stay
    }

    // A view that only looks (Rig Overview): nothing that changes the show,
    // only what finds and asks.
    {
        Fixture *f = m_doc->fixture(m_fixtures.first());
        QVERIFY(f != nullptr);
        ContextMenus::RigPlace locked = place;
        locked.editable = false;
        QMenu menu;
        ContextMenu cm(&menu);
        ContextMenus::fixture(cm, m_doc, { f->id() }, locked);
        cm.finish();
        QVERIFY(menu.findChild<QAction *>("ctxCreateGroupFromSelection") == nullptr);
        QVERIFY(menu.findChild<QAction *>("ctxPatch") == nullptr);
        QCOMPARE(ContextMenu::kindBlock(&menu), QStringList({ "whyOnAction", "ctxSelect" }));
        VERIFY_CANON(&menu);
    }
}

/****************************************************************************
 * The other migrated menus: they follow the canon
 ****************************************************************************/

void ContextMenus_Test::buildMenusFollowTheCanon()
{
    Scene *s = new Scene(m_doc);
    s->setName("Warm");
    s->setPath("Act 1");
    m_doc->addFunction(s);
    EFX *efx = new EFX(m_doc);
    efx->setName("Circle");
    m_doc->addFunction(efx);

    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));

    // Build ▸ Scenes: a scene, a folder, empty space.
    ProgrammingOutline *outline = pm.m_outline;
    outline->rebuild();
    outline->expandAll();
    QTreeWidgetItem *scene = outline->sceneItem(s->id());
    QVERIFY(scene != nullptr);
    selectOnly(outline, scene);
    {
        QMenu menu;
        outline->fillContextMenu(&menu, scene);
        VERIFY_CANON(&menu);
        QVERIFY2(!texts(&menu).contains("New Scene"), qPrintable(texts(&menu)));   // New… is the folder's
    }
    QTreeWidgetItem *folder = findRow(outline, [](QTreeWidgetItem *it) {
        return it->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::FolderRow
               && !it->data(0, ProgrammingOutline::PathRole).toString().isEmpty();
    });
    QVERIFY(folder != nullptr);
    selectOnly(outline, folder);
    {
        QMenu menu;
        outline->fillContextMenu(&menu, folder);
        VERIFY_CANON(&menu);
        const QString t = texts(&menu);
        QVERIFY2(t.contains("New Scene in Act 1") && t.contains("New Function")
                 && t.contains("Rename Folder") && t.endsWith("Delete Folder"), qPrintable(t));
    }
    outline->clearSelection();
    {
        QMenu menu;
        outline->fillContextMenu(&menu, nullptr);
        VERIFY_CANON(&menu);
    }

    // Build ▸ Effects: an EFX row (Open in Editor first, Delete… last), and
    // empty space (the New… items).
    pm.setSection(ProgrammingManager::EffectsSection);
    QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
    QVERIFY(list != nullptr);
    QTreeWidgetItem *circle = nullptr;
    QTRY_VERIFY((circle = findRow(list, [](QTreeWidgetItem *it) { return it->text(0) == "Circle"; })) != nullptr);
    {
        QMenu *menu = pm.effectsContextMenu(circle, &pm);
        VERIFY_CANON(menu);
        QCOMPARE(menu->actions().first()->objectName(), QString("ctxOpenFunction"));
        QCOMPARE(menu->actions().last()->objectName(), QString("ctxDeleteFunction"));
        QVERIFY(menu->findChild<QAction *>("effectsNewEfx") == nullptr);
        delete menu;
    }
    {
        QMenu *menu = pm.effectsContextMenu(nullptr, &pm);
        VERIFY_CANON(menu);
        QVERIFY(menu->findChild<QAction *>("effectsNewEfx") != nullptr);
        delete menu;
    }

    // Build ▸ Palettes: a palette row and empty space, opened as the user does.
    QLCPalette *pal = new QLCPalette(QLCPalette::Dimmer);
    pal->setName("Half");
    pal->setValue(128);
    m_doc->addPalette(pal);
    pm.setSection(ProgrammingManager::PalettesSection);
    pm.m_paletteTree->updateTree();
    QTreeWidgetItem *palRow = nullptr;
    QTRY_VERIFY((palRow = findRow(pm.m_paletteTree, [&pm, pal](QTreeWidgetItem *it) {
        return pm.m_paletteTree->itemPaletteId(it) == pal->id();
    })) != nullptr);
    selectOnly(pm.m_paletteTree, palRow);
    QStringList problems = popupCheck([&]() {
        pm.slotPaletteTreeMenu(pm.m_paletteTree->visualItemRect(palRow).center());
    });
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
    pm.m_paletteTree->clearSelection();
    problems = popupCheck([&]() {
        pm.slotPaletteTreeMenu(QPoint(5, pm.m_paletteTree->viewport()->height() - 5));
    });
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
}

void ContextMenus_Test::theLibraryMenusFollowTheCanon()
{
    QLCPalette *pal = new QLCPalette(QLCPalette::Dimmer);
    pal->setName("Half");
    pal->setValue(128);
    m_doc->addPalette(pal);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    int checked = 0;
    for (QTreeWidgetItemIterator it(lib); *it; ++it)
    {
        QMenu menu;
        selectOnly(lib, *it);
        view.fillLibraryMenu(&menu, *it);
        if (menu.isEmpty())
            continue;
        const QStringList p = ContextMenu::checkCanon(&menu);
        QVERIFY2(p.isEmpty(), qPrintable((*it)->text(0) + ": " + p.join("; ") + "\n  in: " + texts(&menu)));
        ++checked;
    }
    QVERIFY(checked >= 3);     // groups, fixtures or palettes, the palette heading
}

void ContextMenus_Test::thePlotMenusFollowTheCanon()
{
    QWidget host;
    Monitor mon(&host, m_doc);
    QMenu menu;
    mon.fillCanvasMenu(&menu, QPointF(10, 10));
    VERIFY_CANON(&menu);
    const QString t = texts(&menu);
    QVERIFY2(t.startsWith("Add Here"), qPrintable(t));
    QVERIFY2(!t.contains("(Ctrl"), qPrintable(t));
}

void ContextMenus_Test::theFunctionsTabFollowsTheCanon()
{
    FunctionManager fm(nullptr, m_doc);
    fm.resize(800, 600);
    fm.show();
    const QStringList problems = popupCheck([&]() { fm.slotTreeContextMenuRequested(); });
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
    // Delete last.
    QVERIFY(fm.m_deleteAction->property(ContextMenu::sectionProperty()).toInt() == ContextMenu::Remove);
}

/* vc-context-menu: a function right-clicked in the Functions tab has the
   menu it has in Build, the Library and the Workbench (ContextMenus::
   function), under the tab's own New ▸ … items on top. Only its editor's
   name says it opens here, in the tab's own pane. (It was the tab's own
   Duplicate and Delete, with no Used By ▸, Move to Folder ▸ or Rename.) */
void ContextMenus_Test::theFunctionsTabUsesTheFunctionMenu()
{
    m_doc->setMode(Doc::Design);
    Scene *s = new Scene(m_doc);
    s->setName("Warm");
    m_doc->addFunction(s);

    // The kind block anywhere: the builder, with no place of its own.
    QStringList canon;
    {
        QMenu menu;
        {
            ContextMenu cm(&menu);
            ContextMenus::function(cm, m_doc, { s->id() }, ContextMenus::FunctionPlace());
        }
        canon = ContextMenu::kindBlock(&menu);
    }
    QCOMPARE(canon.first(), QString("ctxOpenFunction"));
    QCOMPARE(canon.last(), QString("ctxDeleteFunction"));

    FunctionManager fm(nullptr, m_doc);
    fm.resize(800, 600);
    fm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&fm));
    fm.refreshTree();
    QTreeWidgetItem *row = fm.m_tree->functionItem(s);
    QVERIFY(row != nullptr);
    selectOnly(fm.m_tree, row);
    QMenu menu;
    fm.fillContextMenu(&menu);
    VERIFY_CANON(&menu);
    QCOMPARE(ContextMenu::kindBlock(&menu), canon);
    QStringList own = ContextMenu::contextItems(&menu);
    own.replaceInStrings("&", "");
    QCOMPARE(own, QStringList({ "New", "New Folder", "Palettes…", "Select All",
                                "Show the Show Tree's Own Functions" }));
    // Not the tab's own Duplicate and Delete as well.
    QVERIFY(!menu.actions().contains(fm.m_cloneAction));
    QVERIFY(!menu.actions().contains(fm.m_deleteAction));
    QCOMPARE(menu.actions().last()->text(), QString("Delete…"));

    // Edit Function, the default: in this tab's own editor, not the Workbench.
    QAction *open = menu.findChild<QAction *>("ctxOpenFunction");
    QVERIFY(open != nullptr);
    QCOMPARE(open->text(), QString("Edit Function"));
    QCOMPARE(menu.defaultAction(), open);
    QVERIFY(fm.m_editedFunctionId != s->id());
    open->trigger();
    QCOMPARE(fm.m_editedFunctionId, s->id());

    // A folder or a palette: the tab's own Duplicate and Delete, Delete last.
    fm.m_tree->clearSelection();
    QMenu none;
    fm.fillContextMenu(&none);
    VERIFY_CANON(&none);
    QVERIFY(!ContextMenu::kindBlock(&none).contains("ctxOpenFunction"));
    QCOMPARE(none.actions().last(), fm.m_deleteAction);
}

/* vc-context-menu: the Virtual Console's right-click menus by the canon.
   Its menu was the menu bar's Edit menu: Widget Properties (no "…" for a
   dialog), Rename Widget, Swap Widget greyed on every widget, the looks,
   the clipboard, the widget's own ▸ just above Delete. Now the widget's own
   is on top, then its properties, what it does, the clipboard and its
   name, and Delete Widget… (it asks) last. */
void ContextMenus_Test::theVirtualConsoleMenusFollowTheCanon()
{
    m_doc->setMode(Doc::Design);
    VirtualConsole vc(nullptr, m_doc);
    VCFrame *canvas = vc.contents();
    QVERIFY(canvas != nullptr);
    const QStringList kind = { "vcWidgetProperties", "vcBackgroundMenu", "vcForegroundMenu", "vcFontMenu",
                               "vcFrameMenu", "vcStackingMenu", "vcCut", "vcCopy", "vcPaste", "vcRename",
                               "vcDelete" };

    // A button: its Icon ▸ on top.
    VCButton *button = new VCButton(canvas, m_doc);
    vc.clearWidgetSelection();
    vc.setWidgetSelected(button, true);
    QMenu *menu = vc.buildWidgetMenu();
    VERIFY_CANON(menu);
    QCOMPARE(ContextMenu::contextItems(menu), QStringList({ "Icon" }));
    QCOMPARE(ContextMenu::kindBlock(menu), kind);
    QVERIFY(menu->defaultAction() != nullptr);
    QCOMPARE(menu->defaultAction()->text(), QString("Widget Properties…"));
    QCOMPARE(menu->actions().last()->text(), QString("Delete Widget…"));
    QAction *rename = nullptr;
    for (QAction *a : menu->actions())
    {
        // Swap Widget only where it can act: a cue list or a cue runner.
        QVERIFY(a->objectName() != QLatin1String("vcSwapWidget"));
        if (a->objectName() == QLatin1String("vcRename"))
            rename = a;
    }
    QVERIFY(rename != nullptr);
    QCOMPARE(rename->text(), ContextMenus::renameText(true));
    delete menu;

    // A frame picked after it: Add ▸ on top, and Delete names both.
    VCFrame *frame = new VCFrame(canvas, m_doc);
    vc.setWidgetSelected(frame, true);
    menu = vc.buildWidgetMenu();
    VERIFY_CANON(menu);
    QCOMPARE(ContextMenu::contextItems(menu), QStringList({ "Add" }));
    QCOMPARE(ContextMenu::kindBlock(menu), kind);
    QCOMPARE(menu->actions().last()->text(), QString("Delete 2 Widgets…"));
    delete menu;

    // The empty canvas: Add ▸, then the canvas's looks and Paste.
    vc.clearWidgetSelection();
    menu = vc.buildEmptyCanvasMenu();
    VERIFY_CANON(menu);
    QCOMPARE(ContextMenu::contextItems(menu), QStringList({ "Add" }));
    QCOMPARE(ContextMenu::kindBlock(menu),
             QStringList({ "vcBackgroundMenu", "vcForegroundMenu", "vcFontMenu", "vcPaste" }));
    delete menu;
}

/****************************************************************************
 * Place items on top, then the kind's own menu -- the same everywhere
 ****************************************************************************/

/* A small show: production P, list L, cue One with a layer on group Front
   set to palette @p pid (Dimmer). */
struct TreeShow
{
    quint32 list = 0, cue = 0, layer = 0, cue2 = 0;
    ShowTree::Target target;
};

static TreeShow makeTreeShow(Doc *doc, quint32 groupId, quint32 pid)
{
    TreeShow t;
    ShowTreeController *st = doc->showTree();
    t.list = st->addCueList(st->addProduction("P"), "L", ShowTree::ListMode::Tracking);
    t.cue = st->addCue(t.list, -1, "One");
    t.cue2 = st->addCue(t.list, 0, "Two");
    t.target.groups << groupId;
    t.layer = st->addLayer(t.cue, t.target);
    st->setLayerLook(t.cue, t.layer, st->lookForPalette(pid));
    st->clearUndo();
    return t;
}

static quint32 halfPalette(Doc *doc)
{
    QLCPalette *pal = new QLCPalette(QLCPalette::Dimmer);
    pal->setName("Half");
    pal->setValue(128);
    doc->addPalette(pal);
    return pal->id();
}

/* wfaudit 2026-11-03: Duplicate is there with several palettes selected,
   as Move and Delete are; it copies each, one undo step. */
void ContextMenus_Test::severalPalettesDuplicateInOneStep()
{
    m_doc->setMode(Doc::Design);
    const quint32 a = halfPalette(m_doc);
    const quint32 b = halfPalette(m_doc);
    const int before = m_doc->palettes().count();
    QMenu out;
    {
        ContextMenu menu(&out);
        ContextMenus::PalettePlace place;
        ContextMenus::palette(menu, m_doc, { a, b }, place);
    }
    QAction *dup = out.findChild<QAction *>("ctxDuplicate");
    QVERIFY(dup != nullptr);
    QCOMPARE(dup->text(), QString("Duplicate 2 Palettes"));
    QVERIFY(ContextMenu::checkCanon(&out).isEmpty());
    dup->trigger();
    QCOMPARE(m_doc->palettes().count(), before + 2);
    QVERIFY(m_doc->paletteOps()->undo());
    QCOMPARE(m_doc->palettes().count(), before);
}

void ContextMenus_Test::aPaletteHasOneMenuEverywhere()
{
    m_doc->setMode(Doc::Design);
    const quint32 pid = halfPalette(m_doc);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, pid);
    ProgrammingManager pm(nullptr, m_doc);      // Build (Save as Bundle…)
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));

    /* Everything Build offers for a palette, in the canon's order, wherever
       it is right-clicked (ContextMenus::palette). */
    const QStringList canon = { "ctxEditPalette", "ctxUsedBy", "ctxPaletteMoveToFolder", "ctxSaveBundle",
                                "ctxDuplicate", "ctxRename", "ctxDeletePalette" };

    // Build ▸ Palettes, opened as the user does.
    pm.setSection(ProgrammingManager::PalettesSection);
    pm.m_paletteTree->updateTree();
    QTreeWidgetItem *palRow = nullptr;
    QTRY_VERIFY((palRow = findRow(pm.m_paletteTree, [&pm, pid](QTreeWidgetItem *it) {
        return pm.m_paletteTree->itemPaletteId(it) == pid;
    })) != nullptr);
    selectOnly(pm.m_paletteTree, palRow);
    QStringList kind;
    QStringList problems = popupCheck([&]() {
        pm.slotPaletteTreeMenu(pm.m_paletteTree->visualItemRect(palRow).center());
    }, nullptr, &kind);
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("; ")));
    QCOMPARE(kind, canon);

    // The Show Tree: the Library, and a cue's look row (the same menu the
    // Workbench's layer rows open, TreeCueStack::showMenu).
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTreeWidget *lib = view.library();
    QTreeWidgetItem *row = findRow(lib, [pid](QTreeWidgetItem *it) {
        return it->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibPalette
               && it->data(0, ShowTreeView::IdRole).toUInt() == pid;
    });
    QVERIFY(row != nullptr);
    selectOnly(lib, row);
    {
        QMenu menu;
        view.fillLibraryMenu(&menu, row);
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::kindBlock(&menu), canon);
        QVERIFY(ContextMenu::contextItems(&menu).contains("Pin"));     // the Library's own, on top
    }
    {
        QMenu menu;
        view.fillAttributeMenu(&menu, show.cue, show.layer, ShowTree::Target(), show.target,
                               QStringLiteral("Dimmer"));
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::kindBlock(&menu), canon);
        // Used By ▸ names the cue it is in.
        QMenu *used = menu.findChild<QMenu *>("ctxUsedBy");
        QVERIFY(used != nullptr && !used->actions().isEmpty());
        QVERIFY2(used->actions().first()->isEnabled(), qPrintable(used->actions().first()->text()));
    }

    // Build ▸ Scenes: the palette row of a scene that holds it.
    {
        Scene *sc = new Scene(m_doc);
        sc->setName("Warm");
        m_doc->addFunction(sc);
        sc->addFixtureGroup(m_groupA);
        sc->addPalette(pid);
        ProgrammingOutline outline(m_doc);
        outline.resize(400, 400);
        outline.show();
        outline.rebuild();
        outline.expandAll();
        QTreeWidgetItem *prow = findRow(&outline, [pid](QTreeWidgetItem *it) {
            return it->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::PaletteRow
                   && it->data(0, ProgrammingOutline::IdRole).toUInt() == pid;
        });
        if (prow != nullptr)        // listed when the outline shows a scene's looks
        {
            selectOnly(&outline, prow);
            QMenu menu;
            outline.fillContextMenu(&menu, prow);
            VERIFY_CANON(&menu);
            QCOMPARE(ContextMenu::kindBlock(&menu), canon);
            QCOMPARE(menu.actions().first()->text(), QString("Show in Palettes"));
        }
    }

    // The items work: Rename… (a dialog where there is no row to edit).
    {
        QMenu menu;
        view.fillAttributeMenu(&menu, show.cue, show.layer, ShowTree::Target(), show.target,
                               QStringLiteral("Dimmer"));
        QAction *rename = menu.findChild<QAction *>("ctxRename");
        QVERIFY(rename != nullptr);
        QCOMPARE(rename->text(), QString("Rename…"));
        QTimer::singleShot(0, []() {
            if (QInputDialog *d = qobject_cast<QInputDialog *>(modalOrFixtureEditor()))
            {
                d->setTextValue("Halfway");
                d->accept();
            }
        });
        rename->trigger();
        QCOMPARE(m_doc->palette(pid)->name(), QString("Halfway"));
    }
}

void ContextMenus_Test::aLookRowPutsItsOwnItemsOnTop()
{
    m_doc->setMode(Doc::Design);
    const quint32 pid = halfPalette(m_doc);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, pid);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QMenu menu;
    view.fillAttributeMenu(&menu, show.cue, show.layer, ShowTree::Target(), show.target, QStringLiteral("Dimmer"));
    VERIFY_CANON(&menu);
    // The row's own (screenshot 133: Set to ▸, None (off here), Clear
    // (inherit)) first, one separator, then Edit Palette and the rest.
    const QStringList own = ContextMenu::contextItems(&menu);
    QVERIFY2(own.first().startsWith("Set "), qPrintable(own.join(" | ")));
    QVERIFY2(own.contains("None (off here)") && own.contains("Clear (inherit)"), qPrintable(own.join(" | ")));
    const QList<QAction *> acts = menu.actions();
    int sep = -1;
    for (int i = 0; i < acts.size(); ++i)
        if (acts.at(i)->isSeparator())
        {
            sep = i;
            break;
        }
    QCOMPARE(sep, own.size() - 2);          // its Copy is with the edits, its Delete at the bottom
    QCOMPARE(own.at(sep), QString("Copy Dimmer to Cues…"));
    QCOMPARE(own.last(), QString("Delete Dimmer from This Layer"));
    QCOMPARE(acts.at(sep + 1)->objectName(), QString("ctxEditPalette"));
    QCOMPARE(acts.at(sep + 1)->text(), QString("Edit Palette"));
    QCOMPARE(acts.last()->text(), QString("Delete Palette…"));
}

/* "no delete effect" (his show 2026-12-24, on a one-off effect in a hit):
   every look row of a layer has a Delete at the bottom, named for what it
   takes and from where. It takes it, in one undo step, and nothing else;
   where nothing is set here it is greyed with the reason. */
void ContextMenus_Test::aLookRowHasADelete()
{
    m_doc->setMode(Doc::Design);
    ShowTreeController *st = m_doc->showTree();
    const quint32 pid = halfPalette(m_doc);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, pid);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, show.cue, "Hit 4");
    QVERIFY(hit != ShowTree::invalidId());
    const quint32 layer = st->addLayer(hit, show.target);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    const quint32 effect = st->createInlinePalette(QLCPalette::Effect, QVariantList(), "Breathe · Hit 4 StepTops");
    QVERIFY(view.dropPalettes(hit, layer, { effect }));
    const QString effectKey = st->keyForPalette(effect);
    QVERIFY(ShowTree::isEffectKey(effectKey));
    auto paletteOf = [this](QLCPalette::PaletteType type, const QString &name, const QVariantList &values) {
        QLCPalette *p = new QLCPalette(type);
        p->setName(name);
        p->setValues(values);
        m_doc->addPalette(p);
        return p->id();
    };
    const quint32 colour = paletteOf(QLCPalette::Color, "Red", { "#ff0000" });
    const quint32 position = paletteOf(QLCPalette::PanTilt, "Out", { 10, 20 });
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(pid)));
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(colour)));
    QVERIFY(st->setLayerLook(hit, layer, st->lookForPalette(position)));
    QVERIFY(st->setLayerLook(hit, layer, ShowTreeController::lineParamLook(ShowTree::KeyGrouping, "pairs")));

    auto fill = [&](QMenu *menu, quint32 cue, quint32 l, const QString &key) {
        if (ShowTree::isLineParamKey(key))
            view.lineParamMenu(menu, cue, l, ShowTree::Target(), key);
        else
            view.fillAttributeMenu(menu, cue, l, l == ShowTree::invalidId() ? show.target : ShowTree::Target(),
                                   show.target, key);
    };
    const QList<QPair<QString, QString>> rows = {
        { effectKey, "Delete " + QString(effectKey == "Effect.Other" ? "Effect" : ShowTree::keyLabel(effectKey))
                     .replace(" effect", " Effect") + " from This Layer" },
        { ShowTree::KeyColour, "Delete Colour from This Layer" },
        { ShowTree::KeyDimmer, "Delete Dimmer from This Layer" },
        { ShowTree::KeyPosition, "Delete Position from This Layer" },
        { ShowTree::KeyGrouping, "Delete Grouping from This Layer" } };
    if (const QString shots = qEnvironmentVariable("QLC_SHOT_DIR"); !shots.isEmpty())
    {
        QMenu menu;
        fill(&menu, hit, layer, effectKey);
        menu.ensurePolished();
        menu.resize(menu.sizeHint());
        QVERIFY(menu.grab().save(shots + "/real-10-delete-effect.png"));
    }
    for (const auto &row : rows)
    {
        QMenu menu;
        fill(&menu, hit, layer, row.first);
        VERIFY_CANON(&menu);
        QAction *del = menu.findChild<QAction *>("stDeleteLook");
        QVERIFY2(del != nullptr, qPrintable(row.first));
        QCOMPARE(del->text(), row.second);
        QVERIFY(del->isEnabled());
        QVERIFY(ContextMenu::takesAway(del));
        // At the bottom: only the palette's own Delete Palette… is below it.
        const QList<QAction *> acts = menu.actions();
        for (int i = acts.indexOf(del) + 1; i < acts.size(); ++i)
            QCOMPARE(acts.at(i)->objectName(), QString("ctxDeletePalette"));
        const int looks = st->cue(hit)->layer(layer)->looks.size();
        const int steps = st->undoDepth();
        del->trigger();
        QVERIFY2(st->cue(hit)->layer(layer)->look(row.first) == nullptr, qPrintable(row.first));
        QCOMPARE(st->cue(hit)->layer(layer)->looks.size(), looks - 1);
        QCOMPARE(st->undoDepth(), steps + 1);
        QMenu after;
        fill(&after, hit, layer, row.first);
        QVERIFY(!after.findChild<QAction *>("stDeleteLook")->isEnabled());
        QVERIFY(st->undo());
        QVERIFY(st->cue(hit)->layer(layer)->look(row.first) != nullptr);
    }
    // A named palette stays in the show.
    QVERIFY(m_doc->palette(colour) != nullptr);

    // Carried in from cue One: nothing here to delete, and it says where from.
    {
        QMenu menu;
        fill(&menu, show.cue2, ShowTree::invalidId(), ShowTree::KeyDimmer);
        VERIFY_CANON(&menu);
        QAction *del = menu.findChild<QAction *>("stDeleteLook");
        QVERIFY(del != nullptr && !del->isEnabled());
        QVERIFY2(del->toolTip().startsWith("It is set in cue "), qPrintable(del->toolTip()));
    }
    // Off here is not something set: Clear (inherit) is what lifts it.
    QVERIFY(view.setAttributeNone(hit, layer, ShowTree::KeyColour));
    {
        QMenu menu;
        fill(&menu, hit, layer, ShowTree::KeyColour);
        QAction *del = menu.findChild<QAction *>("stDeleteLook");
        QVERIFY(del != nullptr && !del->isEnabled());
        QVERIFY2(del->toolTip().contains("Clear (inherit)"), qPrintable(del->toolTip()));
    }
    // Several layers: from all of them, counted, one step.
    view.showMultiLayerPage({ qMakePair(show.cue, show.layer), qMakePair(hit, layer) });
    {
        QMenu menu;
        fill(&menu, hit, layer, ShowTree::KeyDimmer);
        QAction *del = menu.findChild<QAction *>("stDeleteLook");
        QVERIFY(del != nullptr && del->isEnabled());
        QCOMPARE(del->text(), QString("Delete Dimmer from 2 Layers"));
        const int steps = st->undoDepth();
        del->trigger();
        QVERIFY(st->cue(hit)->layer(layer)->look(ShowTree::KeyDimmer) == nullptr);
        QVERIFY(st->cue(show.cue)->layer(show.layer)->look(ShowTree::KeyDimmer) == nullptr);
        QCOMPARE(st->undoDepth(), steps + 1);
    }
}

/* vc-context-menu: a line row's ⋯ (Spread / Grouping / Cross) by the
   canon -- all of it the row's own, filed on top, each value in Title Case
   ("Each light" reads "Each Light"), Clear (inherit) and Save as
   Formation… with them; the cue's Line ⋯ the same; and the Formation row,
   a look row, has Save as Formation… on top too, then its palette's menu. */
void ContextMenus_Test::aLineRowFollowsTheCanon()
{
    m_doc->setMode(Doc::Design);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L");
    const quint32 cue = st->addCue(list, -1, "One");
    ShowTree::Target t;
    t.groups << m_groupA;
    const quint32 layer = st->addLayer(cue, t);
    QVERIFY(st->setLayerLook(cue, layer, ShowTreeController::lineParamLook(ShowTree::KeyGrouping, "pairs")));
    const quint32 form = m_doc->paletteOps()->create(QLCPalette::Formation, QString(), "Pairs crossed",
                                                     QVariantList(), [](QLCPalette *p) {
                                                         p->setFormationValue(QLCPalette::FormationGroup, 2);
                                                     });
    QVERIFY(m_doc->palette(form) != nullptr);
    ShowTreeView view(nullptr, m_doc);

    for (const QString &key : { ShowTree::KeySpread, ShowTree::KeyGrouping, ShowTree::KeyCross })
    {
        QMenu menu;
        view.lineParamMenu(&menu, cue, layer, ShowTree::Target(), key);
        VERIFY_CANON(&menu);
        QVERIFY(ContextMenu::kindBlock(&menu).isEmpty());
        const QStringList own = ContextMenu::contextItems(&menu);
        QVERIFY2(own.contains("Clear (inherit)") && own.contains("Save as Formation…")
                     && own.last().startsWith("Delete "),
                 qPrintable(own.join(" | ")));
    }
    {
        QMenu menu;
        view.lineParamMenu(&menu, cue, layer, ShowTree::Target(), ShowTree::KeyGrouping);
        QCOMPARE(ContextMenu::contextItems(&menu),
                 QStringList({ "Each Light", "Pairs", "Threes", "Fours", "Halves", "Clear (inherit)",
                               "Save as Formation…", "Copy Grouping to Cues…",
                               "Delete Grouping from This Layer" }));
    }
    {
        QMenu menu;
        view.lineParamMenu(&menu, cue, layer, ShowTree::Target(), ShowTree::KeyCross);
        QCOMPARE(ContextMenu::contextItems(&menu).mid(0, 2),
                 QStringList({ "Groups Swap Sides", "Each Group Flips (mirror)" }));
    }
    // The cue's Line ⋯: a submenu a setting, all the cue's own.
    {
        QMenu menu;
        view.lineParamMenu(&menu, cue, ShowTree::invalidId(), ShowTree::Target());
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::contextItems(&menu), QStringList({ "Formation", "Spread", "Grouping", "Cross" }));
    }
    // The Formation row (a look row): Save as Formation… with Set to ▸ on
    // top, then the Formation palette's own menu.
    QVERIFY(st->setLayerLook(cue, layer, st->lookForPalette(form)));
    {
        QMenu menu;
        view.fillAttributeMenu(&menu, cue, layer, ShowTree::Target(), t, ShowTree::KeyFormation);
        VERIFY_CANON(&menu);
        const QStringList own = ContextMenu::contextItems(&menu);
        QVERIFY2(own.contains("Save as Formation…"), qPrintable(own.join(" | ")));
        QVERIFY(!ContextMenu::kindBlock(&menu).isEmpty());
        QCOMPARE(ContextMenu::kindBlock(&menu).first(), QString("ctxEditPalette"));
    }
}

void ContextMenus_Test::aFunctionHasOneMenuEverywhere()
{
    m_doc->setMode(Doc::Design);
    Scene *s = new Scene(m_doc);
    s->setName("Warm");
    m_doc->addFunction(s);
    EFX *efx = new EFX(m_doc);
    efx->setName("Circle");
    m_doc->addFunction(efx);
    Collection *col = new Collection(m_doc);
    col->setName("Both");
    m_doc->addFunction(col);
    col->addFunction(s->id());
    col->addFunction(efx->id());

    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));

    // Build ▸ Scenes: the scene's row.
    ProgrammingOutline *outline = pm.m_outline;
    outline->rebuild();
    outline->expandAll();
    QTreeWidgetItem *scene = outline->sceneItem(s->id());
    QVERIFY(scene != nullptr);
    selectOnly(outline, scene);
    QStringList canon;
    {
        QMenu menu;
        outline->fillContextMenu(&menu, scene);
        VERIFY_CANON(&menu);
        canon = ContextMenu::kindBlock(&menu);
        QCOMPARE(canon.first(), QString("ctxOpenFunction"));
        QCOMPARE(canon.last(), QString("ctxDeleteFunction"));
        for (const char *n : { "ctxUsedBy", "ctxFunctionMoveToFolder", "ctxDuplicate", "ctxRename" })
            QVERIFY2(canon.contains(n), n);
        QVERIFY(ContextMenu::contextItems(&menu).contains("Chaser from Selection"));
        // Used By ▸ names the collection it is in.
        QMenu *used = menu.findChild<QMenu *>("ctxUsedBy");
        QVERIFY(used != nullptr);
        QCOMPARE(used->actions().first()->text(), QString("Both"));
    }

    // The Library's function row.
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(1200, 800);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTreeWidgetItem *row = findRow(view.library(), [s](QTreeWidgetItem *it) {
            return it->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibFunction
                   && it->data(0, ShowTreeView::IdRole).toUInt() == s->id();
        });
        if (row != nullptr)
        {
            selectOnly(view.library(), row);
            QMenu menu;
            view.fillLibraryMenu(&menu, row);
            VERIFY_CANON(&menu);
            QCOMPARE(ContextMenu::kindBlock(&menu), canon);
        }
    }

    // The Workbench: the scene as a layer of the collection loaded there.
    {
        Workbench *bench = pm.m_workbench;
        bench->load(col->id());
        ProgrammingOutline *rows = bench->m_rows;
        rows->rebuild();
        QTreeWidgetItem *layer = findRow(rows, [rows, s](QTreeWidgetItem *it) {
            return it->parent() == nullptr && rows->layerOf(it) >= 0 && rows->rowOf(it).id == s->id();
        });
        QVERIFY(layer != nullptr);
        selectOnly(rows, layer);
        QMenu menu;
        rows->fillContextMenu(&menu, layer);
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::kindBlock(&menu), canon);
        // Its own on top: taking it out of what is loaded.
        QVERIFY(menu.findChild<QAction *>("outlineRemoveLayer") != nullptr);
    }

    // An EFX: the same items, with how it runs.
    pm.setSection(ProgrammingManager::EffectsSection);
    QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
    QVERIFY(list != nullptr);
    QTreeWidgetItem *circle = nullptr;
    QTRY_VERIFY((circle = findRow(list, [](QTreeWidgetItem *it) { return it->text(0) == "Circle"; })) != nullptr);
    QMenu *menu = pm.effectsContextMenu(circle, &pm);
    VERIFY_CANON(menu);
    QStringList efxKind = ContextMenu::kindBlock(menu);
    efxKind.removeAll("effectRunsMenu");
    canon.removeAll("ctxRecordAsCue");        // a scene's only
    QCOMPARE(efxKind, canon);
    delete menu;
}

/* Bench D8: Record as a Cue on a scene's menu, in Build ▸
   Scenes, the Functions tab and the Library; greyed with the reason on an
   empty scene; not on several, nor on another kind; there in Operate. */
void ContextMenus_Test::aSceneMenuHasRecordAsACue()
{
    m_doc->setMode(Doc::Design);
    auto scene = [this](const QString &name, uchar level) {
        Scene *s = new Scene(m_doc);
        s->setName(name);
        m_doc->addFunction(s);
        if (level > 0)
            s->setValue(0, 0, level);
        return s;
    };
    Scene *warm = scene("Warm", 200);
    Scene *cold = scene("Cold", 100);
    Scene *empty = scene("Empty", 0);
    Collection *col = new Collection(m_doc);
    col->setName("Both");
    m_doc->addFunction(col);
    col->addFunction(warm->id());

    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    ProgrammingOutline *outline = pm.m_outline;
    outline->rebuild();
    outline->expandAll();
    auto fill = [outline](QMenu *menu, QTreeWidgetItem *item) {
        selectOnly(outline, item);
        outline->fillContextMenu(menu, item);
    };
    {
        QMenu menu;
        fill(&menu, outline->sceneItem(warm->id()));
        VERIFY_CANON(&menu);
        QAction *go = menu.findChild<QAction *>("ctxRecordAsCue");
        QVERIFY2(go != nullptr, "no Record as a Cue on a scene in Build");
        QCOMPARE(go->text(), QString("Record as a Cue"));
        QVERIFY(go->isEnabled());
        QVERIFY(ContextMenu::kindBlock(&menu).contains("ctxRecordAsCue"));
    }
    {
        QMenu menu;
        fill(&menu, outline->sceneItem(empty->id()));
        QAction *go = menu.findChild<QAction *>("ctxRecordAsCue");
        QVERIFY(go != nullptr);
        QVERIFY(!go->isEnabled());
        QVERIFY2(go->toolTip().contains("empty"), qPrintable(go->toolTip()));
    }
    {
        // Several: one scene at a time, as Used By and Rename.
        QMenu menu;
        QTreeWidgetItem *item = outline->sceneItem(warm->id());
        selectOnly(outline, item);
        outline->sceneItem(cold->id())->setSelected(true);
        outline->fillContextMenu(&menu, item);
        VERIFY_CANON(&menu);
        QVERIFY(menu.findChild<QAction *>("ctxRecordAsCue") == nullptr);
    }
    {
        QMenu menu;
        QTreeWidgetItem *item = findRow(outline, [col](QTreeWidgetItem *it) {
            return it->data(0, ProgrammingOutline::KindRole).toInt() == ProgrammingOutline::FunctionRow
                   && it->text(0).contains(col->name());
        });
        QVERIFY(item != nullptr);
        fill(&menu, item);
        QVERIFY(menu.findChild<QAction *>("ctxOpenFunction") != nullptr);
        QVERIFY(menu.findChild<QAction *>("ctxRecordAsCue") == nullptr);
    }
    {
        FunctionManager fm(nullptr, m_doc);
        fm.resize(800, 600);
        fm.show();
        QVERIFY(QTest::qWaitForWindowExposed(&fm));
        fm.refreshTree();
        QTreeWidgetItem *row = fm.m_tree->functionItem(warm);
        QVERIFY(row != nullptr);
        selectOnly(fm.m_tree, row);
        QMenu menu;
        fm.fillContextMenu(&menu);
        VERIFY_CANON(&menu);
        QAction *go = menu.findChild<QAction *>("ctxRecordAsCue");
        QVERIFY2(go != nullptr && go->isEnabled(), "no Record as a Cue on a scene in the Functions tab");
    }
    // Operate: cues are made there too (+ Cue), and the Workbench's button is there.
    m_doc->setMode(Doc::Operate);
    {
        QMenu menu;
        fill(&menu, outline->sceneItem(warm->id()));
        QAction *go = menu.findChild<QAction *>("ctxRecordAsCue");
        QVERIFY(go != nullptr && go->isEnabled());
        QVERIFY(menu.findChild<QAction *>("ctxDeleteFunction") == nullptr);
    }
    m_doc->setMode(Doc::Design);
}

void ContextMenus_Test::aLayerHasOneMenuEverywhere()
{
    m_doc->setMode(Doc::Design);
    const quint32 pid = halfPalette(m_doc);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, pid);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    // The tree's layer row.
    QVERIFY(view.selectNode(show.layer, show.cue));
    QTreeWidgetItem *item = view.m_tree->currentItem();
    QVERIFY(item != nullptr);
    QStringList canon;
    {
        QMenu menu;
        view.fillTreeMenu(&menu, item);
        VERIFY_CANON(&menu);
        canon = ContextMenu::kindBlock(&menu);
        QCOMPARE(canon.first(), QString("ctxOpenLayer"));
        QCOMPARE(canon.last(), QString("stDeleteLayer"));
        // The tree's own, on top, in the New submenu (UX-80).
        QMenu *made = menu.findChild<QMenu *>("stNewMenu");
        QVERIFY(made != nullptr);
        QStringList madeTexts;
        for (QAction *a : made->actions())
            madeTexts << a->text();
        QVERIFY2(madeTexts.contains("+ Cue"), qPrintable(madeTexts.join(" | ")));
    }

    // The same layer's row in the Workbench (docked in the Show Tree).
    QVERIFY(view.openInWorkbench(show.cue));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    TreeCueStack *stack = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(stack != nullptr);
    int at = -1;
    const QList<WorkbenchStack::Layer> ls = stack->layers();
    for (int i = 0; i < ls.size(); ++i)
        if (ls.at(i).layerId == show.layer)
            at = i;
    QVERIFY(at >= 0);
    QMenu menu;
    stack->fillLayerMenu(&menu, at);
    VERIFY_CANON(&menu);
    QCOMPARE(ContextMenu::kindBlock(&menu), canon);
    QVERIFY(ContextMenu::contextItems(&menu).contains("Solo This Layer"));
    // Delete Layer takes it out, one step.
    QAction *del = menu.findChild<QAction *>("stDeleteLayer");
    QVERIFY(del != nullptr);
    del->trigger();
    QVERIFY(m_doc->showTree()->cue(show.cue)->layer(show.layer) == nullptr);
    view.closeWorkbench();
}

/* A cue's New ▸ had no layer, and the toolbar's More a sub-cue but no hit:
   each now has both. + Layer goes on what is picked in the Library, and is
   greyed with the reason while nothing is. */
void ContextMenus_Test::whatTheTreeMakesIsInBothMenus()
{
    m_doc->setMode(Doc::Design);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, halfPalette(m_doc));
    ShowTreeController *st = m_doc->showTree();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(show.cue2));
    view.library()->clearSelection();
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.m_tree->currentItem());
        VERIFY_CANON(&menu);
        QAction *add = menu.findChild<QAction *>("stNewLayerMenu");
        QVERIFY(add != nullptr && !add->isEnabled());
        QVERIFY2(add->toolTip().contains("Library"), qPrintable(add->toolTip()));
    }
    QTreeWidgetItem *group = findRow(view.library(), [this](QTreeWidgetItem *it) {
        return it->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LibGroup
               && it->data(0, ShowTreeView::IdRole).toUInt() == m_groupA;
    });
    QVERIFY(group != nullptr);
    group->setSelected(true);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.m_tree->currentItem());
        QAction *add = menu.findChild<QAction *>("stNewLayerMenu");
        QVERIFY(add != nullptr && add->isEnabled());
        QCOMPARE(add->text(), QString("+ Layer"));
        const int steps = st->undoDepth();
        add->trigger();
        QCOMPARE(st->cue(show.cue2)->layers.size(), 1);
        QCOMPARE(st->cue(show.cue2)->layers.first().target.groups, QList<quint32>({ m_groupA }));
        QCOMPARE(st->undoDepth(), steps + 1);
    }
    // The toolbar's More: a hit for the cue selected.
    QVERIFY(view.selectNode(show.cue2));
    QMenu *more = view.findChild<QToolButton *>("stMore")->menu();
    emit more->aboutToShow();
    QAction *hit = more->findChild<QAction *>("stNewHitAction");
    QVERIFY(hit != nullptr && hit->isEnabled());
    QCOMPARE(hit->text(), QString("+ Hit"));
    hit->trigger();
    const quint32 made = view.currentCueId();
    QVERIFY(made != show.cue2);
    QVERIFY(st->isLook(made));
}

/* A cue's own menu had 19 items at the top level. How it plays (Skip, Move in
   Black, Blocking, Mode) and moving it up or down are a submenu each, named
   for what is in them: on one cue, several, a sub-cue, a cue on a list that
   follows timecode (one item more) and a hit. */
void ContextMenus_Test::aCuesMenuFoldsHowItPlays()
{
    m_doc->setMode(Doc::Design);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, halfPalette(m_doc));
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue3 = st->addCue(show.list, 1, "Three");
    const quint32 sub = st->addSubCue(show.cue, "Inside");
    const quint32 sub2 = st->addSubCue(show.cue, "Inside too", sub);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, show.cue2, "Bang");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 1000);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        QVERIFY(view.selectNode(show.cue2));
        QMenu menu;
        view.fillTreeMenu(&menu, view.m_tree->currentItem());
        for (const char *name : { "", "stCuePlaysMenu", "stMoveCueMenu" })
        {
            QMenu *own = *name == '\0' ? nullptr : menu.findChild<QMenu *>(name);
            if (own == nullptr && *name != '\0')
                continue;
            for (QMenu *m : { &menu, own })
                if (m != nullptr)
                {
                    m->ensurePolished();
                    m->resize(m->sizeHint());
                }
            const QPoint beside(menu.width() - 4, own == nullptr ? 0 : menu.actionGeometry(own->menuAction()).top());
            menu.setActiveAction(own == nullptr ? nullptr : own->menuAction());
            if (own != nullptr)
                own->hide();
            QPixmap shot(QSize(menu.width() + (own == nullptr ? 0 : own->width()),
                               qMax(menu.height(), own == nullptr ? 0 : beside.y() + own->height()))
                         * menu.devicePixelRatio());
            shot.setDevicePixelRatio(menu.devicePixelRatio());
            shot.fill(Qt::transparent);
            QPainter p(&shot);
            p.drawPixmap(0, 0, menu.grab());
            if (own != nullptr)
                p.drawPixmap(beside, own->grab());
            p.end();
            QVERIFY(shot.save(QStringLiteral("%1/cue-menu%2.png").arg(shots, QLatin1String(name))));
        }
    }

    auto check = [&](const QList<quint32> &ids, const QString &plays, const QStringList &inPlays,
                     const QString &move, const QStringList &inMove) {
        view.m_tree->clearSelection();
        QList<QTreeWidgetItem *> rows;
        for (quint32 id : ids)
        {
            QVERIFY(view.selectNode(id));
            rows << view.m_tree->currentItem();
        }
        for (QTreeWidgetItem *row : rows)
            row->setSelected(true);
        QMenu menu;
        view.fillTreeMenu(&menu, rows.first());
        VERIFY_CANON(&menu);
        QVERIFY2(realItems(&menu) <= kMaxTopLevel, qPrintable(texts(&menu)));
        QMenu *p = menu.findChild<QMenu *>("stCuePlaysMenu");
        QCOMPARE(p == nullptr ? QString() : p->title(), plays);
        QStringList seen;
        if (p != nullptr)
            for (QAction *a : p->actions())
                seen << a->text();
        QCOMPARE(seen, inPlays);
        QMenu *m = menu.findChild<QMenu *>("stMoveCueMenu");
        QVERIFY(m != nullptr);
        QCOMPARE(m->title(), move);
        seen.clear();
        for (QAction *a : m->actions())
            seen << a->text();
        QCOMPARE(seen, inMove);
    };
    const QString mib = QStringLiteral("Don't Move in Black into This Cue");
    const QStringList upDown = { "Move Up", "Move Down" };
    auto numbers = [&](const char *name) {
        view.selectNode(show.cue2);
        QMenu menu;
        view.fillTreeMenu(&menu, view.m_tree->currentItem());
        QStringList out;
        for (QAction *a : *name == '\0' ? menu.actions() : menu.findChild<QMenu *>(name)->actions())
            if (a->text().startsWith("Re") || a->text().startsWith("Ripple"))
                out << a->text();
        return out;
    };
    // Renumber is in the menu itself; with timecode it shares a submenu with Ripple.
    for (const bool timecode : { false, true })
    {
        if (timecode)
            QVERIFY(st->setListFollowTimecode(show.list, true));
        QCOMPARE(numbers(""), QStringList({ "Replay", "Record as New Cue",
                                            timecode ? "Renumber or Ripple Timecode" : "Renumber This Level…" }));
        check({ show.cue2 }, "Skip, Blocking && Mode", { "Skip Cue", mib, "Blocking", "Mode" }, "Move Up or Down", upDown);
    }
    QCOMPARE(numbers("stRenumberMenu"), QStringList({ "Renumber This Level…", "Ripple Timecode…" }));
    check({ show.cue2, cue3 }, "Skip, Blocking && Mode (2 Cues)",
          { "Skip Cue (2 Cues)", mib + " (2 Cues)", "Blocking (2 Cues)", "Mode (2 Cues)" },
          "Move 2 Cues Up or Down", { "Move 2 Cues Up", "Move 2 Cues Down" });
    check({ sub }, "Skip && Blocking", { "Skip Cue", mib, "Blocking" }, "Move Up or Down", upDown);
    check({ hit }, QString(), {}, "Move Up or Down", upDown);

    // They act from in there: the last sub-cue goes up; the way that is
    // blocked is greyed and says why.
    QVERIFY(view.selectNode(sub2));
    QMenu menu;
    view.fillTreeMenu(&menu, view.m_tree->currentItem());
    QAction *down = menu.findChild<QAction *>("stMoveCueDown");
    QVERIFY(down != nullptr && !down->isEnabled());
    QCOMPARE(down->toolTip(), QString("Already last in its list"));
    menu.findChild<QAction *>("stMoveCueUp")->trigger();
    QCOMPARE(st->listOfCue(sub)->cues.first().id, sub2);
}

/* ⌘↑ / ⌘↓ in the tree are the menu's Move Up / Move Down ("move up and down
   should be also shortcut keys", 2026-12-25): one cue, two as a block, a
   sub-cue, a hit; each press one undo step. Nothing at the ends, across
   lists or in Operate, with the reason in the hint. */
void ContextMenus_Test::keysMoveACueUpOrDown()
{
    m_doc->setMode(Doc::Design);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, halfPalette(m_doc));
    ShowTreeController *st = m_doc->showTree();
    const quint32 cue3 = st->addCue(show.list, 1, "Three");
    const quint32 sub = st->addSubCue(show.cue, "Inside");
    const quint32 sub2 = st->addSubCue(show.cue, "Inside too", sub);
    const quint32 hit = st->addHit(ShowTree::HitScope::Cue, show.cue2, "Bang");
    const quint32 hit2 = st->addHit(ShowTree::HitScope::Cue, show.cue2, "Boom");
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 1000);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));

    auto order = [st](quint32 anyCue) {
        QList<quint32> out;
        for (const ShowTree::Cue &c : st->listOfCue(anyCue)->cues)
            out << c.id;
        return out;
    };
    auto press = [&view](Qt::Key key) {
        view.m_tree->setFocus();
        QTest::keyClick(view.m_tree, key, Qt::ControlModifier);
    };
    using Ids = QList<quint32>;

    // The menu names the keys.
    QVERIFY(view.selectNode(show.cue2));
    {
        QMenu menu;
        view.fillTreeMenu(&menu, view.m_tree->currentItem());
        QCOMPARE(menu.findChild<QAction *>("stMoveCueUp")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Up));
        QCOMPARE(menu.findChild<QAction *>("stMoveCueDown")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Down));
    }
    // One cue: up, then down twice; it stays selected.
    const int steps = st->undoDepth();
    press(Qt::Key_Up);
    QCOMPARE(order(show.cue), Ids({ show.cue2, show.cue, cue3 }));
    QCOMPARE(st->undoDepth(), steps + 1);
    QCOMPARE(view.currentCueId(), show.cue2);
    press(Qt::Key_Up);
    QCOMPARE(st->undoDepth(), steps + 1);
    QCOMPARE(view.m_hint->text(), QString("Already first in its list"));
    press(Qt::Key_Down);
    press(Qt::Key_Down);
    QCOMPARE(order(show.cue), Ids({ show.cue, cue3, show.cue2 }));
    press(Qt::Key_Down);
    QCOMPARE(st->undoDepth(), steps + 3);
    while (st->undoDepth() > steps)
        QVERIFY(st->undo());
    QCOMPARE(order(show.cue), Ids({ show.cue, show.cue2, cue3 }));

    // Two as a block.
    auto pick = [&view](const Ids &ids) {
        QList<QTreeWidgetItem *> rows;
        view.m_tree->clearSelection();
        for (quint32 id : ids)
        {
            view.selectNode(id);
            rows << view.m_tree->currentItem();
        }
        for (QTreeWidgetItem *row : rows)
            row->setSelected(true);
    };
    pick({ show.cue, show.cue2 });
    press(Qt::Key_Down);
    QCOMPARE(order(show.cue), Ids({ cue3, show.cue, show.cue2 }));
    QCOMPARE(view.selectedCues(), Ids({ show.cue, show.cue2 }));
    press(Qt::Key_Up);
    QCOMPARE(order(show.cue), Ids({ show.cue, show.cue2, cue3 }));

    // A sub-cue inside its cue, a hit among its cue's hits.
    pick({ sub2 });
    press(Qt::Key_Up);
    QCOMPARE(order(sub), Ids({ sub2, sub }));
    const Ids hits = order(hit);
    pick({ hit2 });
    press(Qt::Key_Up);
    QVERIFY(order(hit).indexOf(hit2) < order(hit).indexOf(hit));
    QVERIFY(order(hit) != hits);

    // Cues of two lists: nothing moves.
    const int before = st->undoDepth();
    pick({ sub, show.cue2 });
    press(Qt::Key_Up);
    QVERIFY2(view.m_hint->text().contains("different lists"), qPrintable(view.m_hint->text()));
    // Operate: the keys ask as the menu and a drag do; no moves nothing.
    m_doc->setMode(Doc::Operate);
    int asked = 0;
    bool yes = false;
    view.setConfirm([&](const QString &, const QString &, const QString &) { ++asked; return yes; });
    pick({ show.cue2 });
    press(Qt::Key_Up);
    QCOMPARE(asked, 1);
    QCOMPARE(st->undoDepth(), before);
    QCoreApplication::processEvents();
    yes = true;
    press(Qt::Key_Up);
    QCOMPARE(asked, 2);
    QCOMPARE(st->undoDepth(), before + 1);
    m_doc->setMode(Doc::Design);
}

/* A grey (carried-in) layer: Bring Into This Cue and Start Here Instead are
   the place's own, on top, on the tree's row and the Workbench's alike; the
   layer's own row has neither. */
void ContextMenus_Test::aCarriedInLayerOffersTheTrackOps()
{
    m_doc->setMode(Doc::Design);
    const quint32 pid = halfPalette(m_doc);
    const TreeShow show = makeTreeShow(m_doc, m_groupA, pid);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.m_tree->expandAll();

    auto place = [](QMenu *menu) {
        const QStringList own = ContextMenu::contextItems(menu);
        return own;
    };
    // The tree: the grey row in cue 2.
    QTreeWidgetItem *grey = nullptr;
    for (QTreeWidgetItemIterator it(view.m_tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::TrackedLayerNode
            && (*it)->data(0, ShowTreeView::CueRole).toUInt() == show.cue2)
            grey = *it;
    QVERIFY(grey != nullptr);
    {
        QMenu menu;
        view.fillTreeMenu(&menu, grey);
        VERIFY_CANON(&menu);
        const QStringList own = place(&menu);
        QVERIFY2(own.contains("Bring Into This Cue") && own.contains("Start Here Instead"),
                 qPrintable(own.join(" | ")));
        QVERIFY(menu.actions().first()->text() == own.first());       // the place's own, on top
        QAction *bring = menu.findChild<QAction *>("stBringIntoCue");
        QAction *start = menu.findChild<QAction *>("stStartHere");
        QVERIFY(bring != nullptr && start != nullptr);
        QVERIFY(bring->isEnabled() && start->isEnabled());
        QVERIFY2(start->toolTip().contains("will no longer have"), qPrintable(start->toolTip()));
    }
    // The Workbench's row.
    QVERIFY(view.openInWorkbench(show.cue2));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    TreeCueStack *stack = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(stack != nullptr);
    int at = -1;
    const QList<WorkbenchStack::Layer> ls = stack->layers();
    for (int i = 0; i < ls.size(); ++i)
        if (ls.at(i).layerId == ShowTree::invalidId())
            at = i;
    QVERIFY(at >= 0);
    {
        QMenu menu;
        stack->fillLayerMenu(&menu, at);
        VERIFY_CANON(&menu);
        const QStringList own = place(&menu);
        QVERIFY2(own.contains("Bring Into This Cue") && own.contains("Start Here Instead")
                     && own.contains("Solo This Layer"),
                 qPrintable(own.join(" | ")));
    }
    view.closeWorkbench();
    // The layer's own row has neither.
    view.m_tree->expandAll();
    QTreeWidgetItem *own = nullptr;
    for (QTreeWidgetItemIterator it(view.m_tree); *it; ++it)
        if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::LayerNode
            && (*it)->data(0, ShowTreeView::IdRole).toUInt() == show.layer)
            own = *it;
    QVERIFY(own != nullptr);
    QMenu menu;
    view.fillTreeMenu(&menu, own);
    QVERIFY(menu.findChild<QAction *>("stBringIntoCue") == nullptr);
    QVERIFY(menu.findChild<QAction *>("stStartHere") == nullptr);
}

void ContextMenus_Test::theShowTreeMenusFollowTheCanon()
{
    m_doc->setMode(Doc::Design);
    const quint32 pid = halfPalette(m_doc);
    makeTreeShow(m_doc, m_groupA, pid);
    ShowTreeView view(nullptr, m_doc);
    view.resize(1400, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.m_tree->expandAll();
    int checked = 0;
    QSet<int> kinds;
    for (QTreeWidgetItemIterator it(view.m_tree); *it; ++it)
    {
        QMenu menu;
        view.fillTreeMenu(&menu, *it);
        if (menu.isEmpty())
            continue;
        const QStringList p = ContextMenu::checkCanon(&menu);
        QVERIFY2(p.isEmpty(), qPrintable((*it)->text(0) + ": " + p.join("; ") + "\n  in: " + texts(&menu)));
        // + Cue, + Hit, ...: this place's own, always on top.
        const QStringList own = ContextMenu::contextItems(&menu);
        QVERIFY2(!own.isEmpty() && menu.actions().first()->text() == own.first(), qPrintable(texts(&menu)));
        kinds.insert((*it)->data(0, ShowTreeView::KindRole).toInt());
        ++checked;
    }
    QVERIFY(kinds.contains(ShowTreeView::ProductionNode));
    QVERIFY(kinds.contains(ShowTreeView::ListNode));
    QVERIFY(kinds.contains(ShowTreeView::CueNode));
    QVERIFY(kinds.contains(ShowTreeView::LayerNode));
    QVERIFY(checked >= 4);
    // Empty space: + Production… and + Hit for Everywhere.
    QMenu empty;
    view.fillTreeMenu(&empty, nullptr);
    VERIFY_CANON(&empty);
    QVERIFY(texts(&empty).startsWith("+ Production…"));
}

/* Q310: Learn Trigger… became Assign to Control…, one item per thing, the
   menus no longer for it. Q325: in the qlcconsole and Everything views it is
   on cue lists, cues and hits; a raw scene has it only in Classic QLC+. */
void ContextMenus_Test::oneAssignItemPerThing()
{
    m_doc->setMode(Doc::Design);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Act 1");
    const quint32 cue = st->addCue(list, -1, "Top");
    const quint32 hit = st->addLook(prod, "Stab");
    QVERIFY(!ControlLearnDialog::classicView());

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.m_tree->expandAll();
    QSet<quint32> offered;
    for (QTreeWidgetItemIterator it(view.m_tree); *it; ++it)
    {
        QMenu menu;
        view.fillTreeMenu(&menu, *it);
        int assign = 0;
        for (QAction *a : menu.findChildren<QAction *>())
        {
            QVERIFY2(!a->text().startsWith("Learn Trigger"), qPrintable(texts(&menu)));
            if (a->objectName() == QLatin1String("assignToControl") && !a->text().isEmpty())
                ++assign;
        }
        QVERIFY2(assign <= 1, qPrintable((*it)->text(0) + ": " + texts(&menu)));
        if (assign == 1)
        {
            offered.insert((*it)->data(0, ShowTreeView::IdRole).toUInt());
            const QList<QAction *> top = menu.actions();
            bool named = false;
            for (QAction *a : top)
                named |= a->objectName() == QLatin1String("assignToControl") && a->text() == "Assign to Control…";
            QVERIFY2(named, qPrintable(texts(&menu)));
        }
    }
    for (quint32 id : { list, cue, hit })
        QVERIFY2(offered.contains(id), qPrintable(QString::number(id)));

    // A raw scene in Build: none in the qlcconsole view, the one in Classic.
    Scene *s = new Scene(m_doc);
    s->setName("Warm");
    m_doc->addFunction(s);
    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    ProgrammingOutline *outline = pm.m_outline;
    outline->rebuild();
    outline->expandAll();
    QTreeWidgetItem *scene = outline->sceneItem(s->id());
    QVERIFY(scene != nullptr);
    selectOnly(outline, scene);
    QStringList console;
    {
        QMenu menu;
        outline->fillContextMenu(&menu, scene);
        console = ContextMenu::kindBlock(&menu);
    }
    QVERIFY2(!console.contains("assignToControl"), qPrintable(console.join(", ")));
    ControlLearnDialog::setClassicView(true);
    auto back = qScopeGuard([]() { ControlLearnDialog::setClassicView(false); });
    QStringList classic;
    {
        QMenu menu;
        outline->fillContextMenu(&menu, scene);
        VERIFY_CANON(&menu);
        classic = ContextMenu::kindBlock(&menu);
    }
    QCOMPARE(classic.count("assignToControl"), 1);
    QCOMPARE(classic.count(), console.count() + 1);
}

void ContextMenus_Test::theRigViewFollowsTheCanon()
{
    m_doc->setMode(Doc::Design);
    QWidget host;
    Monitor mon(&host, m_doc);
    MonitorGraphicsView *gv = mon.findChild<MonitorGraphicsView *>();
    QVERIFY(gv != nullptr);

    // A line target, with an Aim palette pointing at it.
    StageTarget *line = m_doc->monitorProperties()->addStageTarget();
    QVERIFY(line != nullptr);
    line->setName("Line 1");
    QLCPalette *aim = new QLCPalette(QLCPalette::Aim);
    aim->setName("At the Line");
    aim->setStageTargetId(line->id());
    m_doc->addPalette(aim);
    gv->updateTargets();

    QStringList kind;
    for (bool inList : { false, true })
    {
        MonitorGraphicsView::MenuPlace place;
        place.inList = inList;
        QMenu menu;
        gv->buildItemMenu(&menu, QStringLiteral("target"), line->id(), place);
        VERIFY_CANON(&menu);
        // The plot's own on top (where it is, its lock); its own menu below:
        // its editor, Used By ▸, Rename…, Delete Target… last.
        QVERIFY2(ContextMenu::contextItems(&menu).contains(inList ? "Show on Map" : "Show in Plot Layers"),
                 qPrintable(texts(&menu)));
        const QStringList k = ContextMenu::kindBlock(&menu);
        QCOMPARE(k.first(), QString("plotEditItem"));
        QVERIFY(k.contains("ctxUsedBy"));
        QCOMPARE(k.last(), QString("plotDeleteItem"));
        QMenu *used = menu.findChild<QMenu *>("ctxUsedBy");
        QVERIFY(used != nullptr);
        QCOMPARE(used->actions().first()->text(), QString("At the Line"));
        if (inList)
            QCOMPARE(k, kind);      // the same from the Layers list
        kind = k;
    }

    // A fixture on the plot: the canon's fixture menu under the plot's own.
    const quint32 fid = m_fixtures.first();
    MonitorGraphicsView::MenuPlace place;
    QMenu menu;
    gv->buildItemMenu(&menu, QStringLiteral("fixture"), fid, place);
    VERIFY_CANON(&menu);
    QCOMPARE(canonItems(&menu), QStringList({ "ctxFixtureProperties", "ctxFixtures", "ctxGroup", "useInCueMenu",
                                              "ctxLocate", "whyOnAction", "ctxPatch", "outputRulesAction",
                                              "ctxParkHere", "ctxSelect", "ctxRename" }));
    QCOMPARE(menu.actions().last()->text(), QString("Remove from Plot"));
    // Park Here (board Q351); Unpark once parked.
    {
        QAction *park = menu.findChild<QAction *>(QStringLiteral("ctxParkHere"));
        QVERIFY(park != nullptr);
        park->trigger();
        QVERIFY(m_doc->programmer()->isFixtureParked(fid));
        QMenu again;
        gv->buildItemMenu(&again, QStringLiteral("fixture"), fid, place);
        QVERIFY(again.findChild<QAction *>(QStringLiteral("ctxUnpark")) != nullptr);
        QVERIFY(again.findChild<QAction *>(QStringLiteral("ctxParkHere")) == nullptr);
        m_doc->programmer()->unparkFixtures({ fid });
    }

    // A stage piece: the plot's own (shown, locked) on top, its editor below.
    QMenu piece;
    gv->buildItemMenu(&piece, QStringLiteral("stage"), MonitorProperties::CurtainPiece, place);
    VERIFY_CANON(&piece);
    QCOMPARE(ContextMenu::kindBlock(&piece), QStringList({ "stagePieceProperties" }));
}

/* "right click a fixture, Test Fixture, it didn't do anything": the action
   kept the last fixture's enabled state on a group row, and its slot gave up
   without a word. Now it is greyed with its reason, or it opens something. */
void ContextMenus_Test::testFixtureNeverDoesNothing()
{
    QWidget host;
    Monitor mon(&host, m_doc);
    FixtureManager mgr(nullptr, m_doc);
    mgr.resize(900, 600);
    mgr.show();
    const quint32 fid = m_fixtures.first();
    // Rows are found again for each pass: the tree rebuilds itself on a change.
    auto fixRowNow = [&]() {
        return findRow(mgr.m_fixtures_tree, [fid](QTreeWidgetItem *it) {
            return it->data(0, PROP_ID).isValid() && it->data(0, PROP_ID).toUInt() == fid
                   && !it->data(0, PROP_GROUP).isValid() && !it->data(0, PROP_HEAD).isValid();
        });
    };
    auto grpRowNow = [&]() {
        return findRow(mgr.m_fixtures_tree, [this](QTreeWidgetItem *it) {
            return it->data(0, PROP_GROUP).isValid() && it->data(0, PROP_GROUP).toUInt() == m_groupA;
        });
    };
    QVERIFY(fixRowNow() != nullptr && grpRowNow() != nullptr);

    int pass = 0;
    for (bool onGroup : { true, false })
    {
        selectOnly(mgr.m_fixtures_tree, fixRowNow());     // the last fixture's state is what went stale
        QTreeWidgetItem *row = onGroup ? grpRowNow() : fixRowNow();
        QVERIFY(row != nullptr);
        selectOnly(mgr.m_fixtures_tree, row);
        bool found = false, enabled = false;
        QString tip, all = QStringLiteral("no popup");
        QTimer poll;
        poll.setInterval(10);
        QObject::connect(&poll, &QTimer::timeout, [&]() {
            QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (m == nullptr)
                return;
            poll.stop();
            all = texts(m);
            for (QAction *a : m->findChild<QMenu *>("fixtureTestMenu")->actions())
                if (a->text() == QStringLiteral("Test Fixture…"))
                {
                    found = true;
                    enabled = a->isEnabled();
                    tip = (a->toolTip() == a->text().remove('&')) ? QString() : a->toolTip();   // Qt's default tip is the text
                }
            m->close();
        });
        poll.start();
        mgr.slotContextMenuRequested(mgr.m_fixtures_tree->visualItemRect(row).center());
        ++pass;
        QVERIFY2(found, qPrintable(QStringLiteral("no Test Fixture… in the menu, pass %1: %2").arg(pass).arg(all)));
        if (!enabled)
        {
            QVERIFY2(!tip.isEmpty(), "a greyed Test Fixture says why");
            continue;
        }
        // Enabled: something must open (the fixture's editor).
        bool opened = false;
        QTimer::singleShot(200, []() {});
        QTimer watch;
        watch.setInterval(10);
        QObject::connect(&watch, &QTimer::timeout, [&]() {
            if (QWidget *w = modalOrFixtureEditor())
            {
                opened = true;
                watch.stop();
                w->close();
            }
        });
        watch.start();
        QTimer::singleShot(1500, &watch, &QTimer::stop);
        mgr.slotTestFixture();
        QVERIFY2(opened, "an enabled Test Fixture opens something");
    }
}

/* The last test: every menu built above obeyed the laws. */
/* With QLC_SHOT_DIR (vc-context-menu's UX review): each migrated menu
   drawn over the place it opens on, at 1024x640, 1440x900 and 1920x1080.
   QLC_SHOT_PREFIX names them ("after" by default). */
void ContextMenus_Test::migratedMenuShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    const QList<QSize> sizes { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    m_doc->setMode(Doc::Design);

    /* @p menu over @p host, its top left at what @p at gives at each size
       (kept inside the shot) */
    auto shoot = [&](QWidget *host, QMenu *menu, const std::function<QPoint()> &at, const QString &name) {
        for (const QSize &z : sizes)
        {
            host->resize(z);
            for (int i = 0; i < 5; ++i)
                QApplication::processEvents();
            menu->ensurePolished();
            menu->adjustSize();
            const QPixmap pm = menu->grab();
            QImage shot = host->grab().toImage();
            QPoint where = at();
            where.setX(qMax(0, qMin(where.x(), host->width() - menu->width())));
            where.setY(qMax(0, qMin(where.y(), host->height() - menu->height())));
            QPainter p(&shot);
            p.drawPixmap(where, pm);
            p.end();
            QVERIFY(shot.save(QDir(dir).filePath(QStringLiteral("%1-%2-%3x%4.png")
                                                     .arg(prefix, name).arg(z.width()).arg(z.height()))));
        }
    };

    // The Virtual Console: a button and a frame, then the empty canvas.
    {
        VirtualConsole vc(nullptr, m_doc);
        VCFrame *canvas = vc.contents();
        QVERIFY(canvas != nullptr);
        VCButton *button = new VCButton(canvas, m_doc);
        button->setCaption(QStringLiteral("Warm Wash"));
        button->move(QPoint(40, 40));
        button->show();
        VCFrame *frame = new VCFrame(canvas, m_doc);
        frame->move(QPoint(260, 40));
        frame->resize(QSize(300, 200));
        frame->show();
        vc.show();
        QVERIFY(QTest::qWaitForWindowExposed(&vc));
        vc.clearWidgetSelection();
        vc.setWidgetSelected(button, true);
        QMenu *menu = vc.buildWidgetMenu();
        shoot(&vc, menu, [&]() { return button->mapTo(&vc, QPoint(button->width() / 2, button->height() / 2)); },
              QStringLiteral("vc-widget-menu"));
        delete menu;
        vc.clearWidgetSelection();
        vc.setWidgetSelected(frame, true);
        menu = vc.buildWidgetMenu();
        shoot(&vc, menu, [&]() { return frame->mapTo(&vc, QPoint(frame->width() / 2, frame->height() / 2)); },
              QStringLiteral("vc-frame-menu"));
        delete menu;
        vc.clearWidgetSelection();
        menu = vc.buildEmptyCanvasMenu();
        shoot(&vc, menu, [&]() { return QPoint(vc.width() / 2, vc.height() / 2); },
              QStringLiteral("vc-canvas-menu"));
        delete menu;
    }

    // A line row's ⋯ (Grouping, set on the layer) on the layer's page.
    {
        ShowTreeController *st = m_doc->showTree();
        const quint32 list = st->addCueList(st->addProduction("P"), "L");
        const quint32 cue = st->addCue(list, -1, "One");
        ShowTree::Target t;
        t.groups << m_groupA;
        const quint32 layer = st->addLayer(cue, t);
        QVERIFY(st->setLayerLook(cue, layer, ShowTreeController::lineParamLook(ShowTree::KeyGrouping, "pairs")));
        ShowTreeView view(nullptr, m_doc);
        view.resize(sizes.first());
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(view.selectNode(layer, cue));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QMenu menu;
        view.lineParamMenu(&menu, cue, layer, ShowTree::Target(), ShowTree::KeyGrouping);
        shoot(&view, &menu, [&]() {
            QToolButton *more = view.findChild<QToolButton *>(QStringLiteral("stMore:%1").arg(ShowTree::KeyGrouping));
            return more != nullptr && more->isVisible() ? more->mapTo(&view, QPoint(0, more->height()))
                                                        : QPoint(view.width() / 2, view.height() / 3);
        }, QStringLiteral("line-row-menu"));
    }

    // The Functions tab: a scene right-clicked.
    {
        Scene *s = new Scene(m_doc);
        s->setName("Warm");
        m_doc->addFunction(s);
        EFX *efx = new EFX(m_doc);
        efx->setName("Circle");
        m_doc->addFunction(efx);
        FunctionManager fm(nullptr, m_doc);
        fm.resize(sizes.first());
        fm.show();
        QVERIFY(QTest::qWaitForWindowExposed(&fm));
        fm.refreshTree();
        QTreeWidgetItem *row = fm.m_tree->functionItem(s);
        QVERIFY(row != nullptr);
        selectOnly(fm.m_tree, row);
        QMenu menu;
        fm.fillContextMenu(&menu);
        shoot(&fm, &menu, [&]() {
            const QRect r = fm.m_tree->visualItemRect(row);
            return fm.m_tree->viewport()->mapTo(&fm, r.center());
        }, QStringLiteral("functions-tab-menu"));
    }
}

/* A member of a collection and a step of a chaser is a function: its menu
   is the function's, under what its list does with it, and taking it out of
   the list is at the bottom. Everything picked is acted on. */
void ContextMenus_Test::stepsAndMembersHaveTheFunctionMenu()
{
    m_doc->setMode(Doc::Design);
    QList<quint32> ids;
    for (const char *name : { "Warm", "Cold", "Dark" })
    {
        Scene *s = new Scene(m_doc);
        s->setName(name);
        QVERIFY(m_doc->addFunction(s));
        ids << s->id();
    }
    Collection *c = new Collection(m_doc);
    Chaser *ch = new Chaser(m_doc);
    for (quint32 id : ids)
    {
        c->addFunction(id);
        ch->addStep(ChaserStep(id));
    }
    QVERIFY(m_doc->addFunction(c));
    QVERIFY(m_doc->addFunction(ch));

    auto canon = [this](const QList<quint32> &fids) {
        QMenu menu;
        {
            ContextMenu cm(&menu);
            ContextMenus::function(cm, m_doc, fids, ContextMenus::FunctionPlace());
        }
        return ContextMenu::kindBlock(&menu);
    };

    CollectionEditor members(nullptr, c, m_doc);
    QTreeWidget *mt = members.m_tree;
    selectOnly(mt, mt->topLevelItem(0));
    {
        QMenu menu;
        members.fillMemberMenu(&menu);
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::kindBlock(&menu), canon({ ids.at(0) }));
        QCOMPARE(ContextMenu::contextItems(&menu), QStringList({ "Remove from Collection" }));
    }
    mt->topLevelItem(2)->setSelected(true);
    {
        QMenu menu;
        members.fillMemberMenu(&menu);
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::kindBlock(&menu), canon({ ids.at(0), ids.at(2) }));
        QAction *out = menu.findChild<QAction *>("collectionRemove");
        QVERIFY(out != nullptr);
        QCOMPARE(out->text(), QString("Remove 2 Functions from Collection"));
        out->trigger();
        QCOMPARE(c->functions(), QList<quint32>({ ids.at(1) }));
    }

    ChaserEditor steps(nullptr, ch, m_doc);
    QTreeWidget *st = steps.m_tree;
    selectOnly(st, st->topLevelItem(1));
    st->topLevelItem(2)->setSelected(true);
    {
        QMenu menu;
        steps.fillStepMenu(&menu, st->topLevelItem(2));
        VERIFY_CANON(&menu);
        QCOMPARE(ContextMenu::kindBlock(&menu), canon({ ids.at(2), ids.at(1) }));
        QCOMPARE(ContextMenu::contextItems(&menu),
                 QStringList({ "Skip 2 Steps", "Use 2 Steps", "Remove 2 Steps" }));
        menu.findChild<QAction *>("chaserSkipSteps")->trigger();
        QVERIFY(!ch->isStepSkipped(0) && ch->isStepSkipped(1) && ch->isStepSkipped(2));
    }
    // Deleting a step's function from here: its row goes with it.
    m_doc->deleteFunction(ids.at(0));
    QCOMPARE(ch->stepsCount(), 2);
    {
        steps.updateTree(true);
        selectOnly(st, st->topLevelItem(0));
        st->topLevelItem(1)->setSelected(true);
        QMenu menu;
        steps.fillStepMenu(&menu, st->topLevelItem(0));
        menu.findChild<QAction *>("chaserRemoveSteps")->trigger();
        QCOMPARE(ch->stepsCount(), 0);
    }
}

/* The Head Layout grid: the lights picked move as one block; a way that is
   blocked is greyed with the reason. */
void ContextMenus_Test::theHeadLayoutMovesWhatIsPicked()
{
    m_doc->setMode(Doc::Design);
    FixtureGroup *g = m_doc->fixtureGroup(m_groupA);
    QMap<QLCPoint, GroupHead> before = g->headsMap();
    QVERIFY(before.size() >= 2);
    FixtureGroupEditor grid(g, m_doc, nullptr);
    grid.m_table->clearSelection();
    for (auto it = before.constBegin(); it != before.constEnd(); ++it)
        grid.m_table->item(it.key().y(), it.key().x())->setSelected(true);
    QMenu menu;
    grid.fillCellMenu(&menu, before.firstKey());
    QMenu *move = menu.findChild<QMenu *>("headLayoutMove");
    QVERIFY(move != nullptr);
    QCOMPARE(move->title(), QString("Move %1 Fixtures").arg(g->fixtureList().size()));
    QAction *up = move->actions().at(0), *down = move->actions().at(1);
    QVERIFY(!up->isEnabled());                      // already on the top row
    QCOMPARE(up->toolTip(), QString("Another head, or the edge, is in the way"));
    QVERIFY(down->isEnabled());
    down->trigger();
    for (auto it = before.constBegin(); it != before.constEnd(); ++it)
        QCOMPARE(g->head(QLCPoint(it.key().x(), it.key().y() + 1)).fxi, it.value().fxi);
    QVERIFY(menu.findChild<QAction *>("headLayoutRemove") != nullptr);
    QMenu none;
    grid.fillCellMenu(&none, before.firstKey());    // that cell is empty now
    QVERIFY(none.isEmpty());
}

void ContextMenus_Test::everyMenuKeepsTheLaws()
{
    qWarning().noquote() << "MENU INVENTORY (place | top-level items | order)\n" + g_inventory.join("\n");
    QVERIFY2(!g_inventory.isEmpty(), "the earlier tests built no menus");
    QVERIFY2(g_lawProblems.isEmpty(), qPrintable(g_lawProblems.join("\n")));
}

/* A light that a followed group brings would come straight back: taking it
   out asks whether to take it out there or stop keeping up. */
void ContextMenus_Test::removingAFollowedLightAsksWhere()
{
    FixtureGroup *sl = m_doc->fixtureGroup(m_groupA);
    QVERIFY(sl != nullptr && sl->fixtureList().count() > 1);
    const quint32 fid = sl->fixtureList().first();
    FixtureGroup *all = new FixtureGroup(m_doc);
    all->setName("Towers");
    QVERIFY(m_doc->addFixtureGroup(all));
    all->setFollows({ sl->id() });
    const int whole = all->fixtureList().count();
    auto press = [](const char *name) {
        QTimer::singleShot(0, [name]() {
            if (QWidget *w = QApplication::activeModalWidget())
            {
                if (QPushButton *b = w->findChild<QPushButton *>(name))
                    b->click();
                else
                    w->close();
            }
        });
    };
    press("nothing");
    QVERIFY(!ContextMenus::removeFromFixtureGroup(m_doc, all, { fid }, nullptr));
    QCOMPARE(all->fixtureList().count(), whole);
    press("stopFollowing");
    QVERIFY(ContextMenus::removeFromFixtureGroup(m_doc, all, { fid }, nullptr));
    QVERIFY(all->follows().isEmpty());
    QCOMPARE(all->fixtureList().count(), whole - 1);
    QVERIFY(sl->fixtureList().contains(fid));

    all->setFollows({ sl->id() });
    QVERIFY(all->fixtureList().contains(fid));
    press("removeThere");
    QVERIFY(ContextMenus::removeFromFixtureGroup(m_doc, all, { fid }, nullptr));
    QVERIFY(!sl->fixtureList().contains(fid) && !all->fixtureList().contains(fid));
    QCOMPARE(all->follows(), QList<quint32>({ sl->id() }));
}

void ContextMenus_Test::editingAGroupSaysWhichCuesChange()
{
    FixtureGroup *front = m_doc->fixtureGroup(m_groupA);
    FixtureGroup *back = m_doc->fixtureGroup(m_groupB);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    for (const QString &name : { QString("Opener"), QString("Blues") })
    {
        ShowTree::Target t;
        t.groups = { front->id() };
        QVERIFY(st->addLayer(st->addCue(list, -1, name), t, "Wash") != ShowTree::invalidId());
    }

    int asked = 0;
    QString text;
    bool yes = false;
    auto answer = [&]() {
        QTimer::singleShot(0, this, [&]() {
            QMessageBox *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (b == nullptr)
                return;
            ++asked;
            text = b->informativeText();
            QPushButton *take = b->findChild<QPushButton *>("groupTakeOutYes");
            QVERIFY(take != nullptr && b->defaultButton() != take);
            const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
            if (!shots.isEmpty())
                b->grab().save(shots + "/fixture-group-take-out.png");
            if (yes)
                take->click();
            else
                b->reject();
        });
    };

    // The Fixture Manager's Remove: cancelled, then meant.
    const quint32 fid = front->fixtureList().first();
    answer();
    QVERIFY(!ContextMenus::removeFromFixtureGroup(m_doc, front, { fid }, nullptr));
    QCOMPARE(asked, 1);
    QVERIFY2(text.contains("2 cues") && text.contains("Opener") && text.contains("Blues"), qPrintable(text));
    QVERIFY(front->fixtureList().contains(fid));
    // The grid's Remove button.
    FixtureGroupEditor editor(front, m_doc, nullptr);
    editor.m_table->setCurrentCell(0, 0);
    answer();
    editor.slotRemoveFixtureClicked();
    QCOMPARE(asked, 2);
    QCOMPARE(front->fixtureList().count(), 3);
    yes = true;
    answer();
    editor.slotRemoveFixtureClicked();
    QCOMPARE(asked, 3);
    QCOMPARE(front->fixtureList().count(), 2);
    // One no cue uses: not a word.
    answer();
    QVERIFY(ContextMenus::removeFromFixtureGroup(m_doc, back, { back->fixtureList().first() }, nullptr));
    QCoreApplication::processEvents();
    QCOMPARE(asked, 3);

    // Adding: said after, and taken back with Undo.
    QStringList said;
    std::function<void()> undo;
    GroupEdits::setNotice([&](const QString &t, const std::function<void()> &u, const QString &,
                              const std::function<void()> &) { said << t; undo = u; });
    auto off = qScopeGuard([]() { GroupEdits::setNotice({}); });
    const quint32 more = m_fixtures.at(5);
    {
        const GroupEdits::Adding adding(m_doc, front->id());
        front->assignFixture(more);
        adding.said();
    }
    QCOMPARE(said, QStringList({ "“Dim 6” added to “Front”. It is in 2 cues, they change too" }));
    QVERIFY(front->fixtureList().contains(more));
    undo();
    QVERIFY(!front->fixtureList().contains(more));
    QCOMPARE(front->fixtureList().count(), 2);
    undo();                                     // nothing left of it to take back
    QCOMPARE(front->fixtureList().count(), 2);
    {
        const GroupEdits::Adding adding(m_doc, back->id());
        back->assignFixture(m_fixtures.at(0));
        adding.said();                          // in no cue
    }
    QCOMPARE(said.count(), 1);
}

void ContextMenus_Test::effectsRunAcrossTheStageOrItsGrid()
{
    FixtureGroup *front = m_doc->fixtureGroup(m_groupA);
    FixtureGroupEditor editor(front, m_doc, nullptr);
    QComboBox *across = editor.findChild<QComboBox *>("fgEffectsAcross");
    QVERIFY(across != nullptr);
    auto rows = [across]() {
        QStringList out;
        for (int i = 0; i < across->count(); ++i)
            out << across->itemText(i);
        return out;
    };
    const QStringList three { "The stage, from the front", "The stage, from above", "This group's own grid" };
    QCOMPARE(rows(), three);
    // A group as QLC+ has them runs by its grid, as ever.
    QCOMPARE(across->currentText(), three.at(2));
    across->setCurrentIndex(1);
    emit across->activated(1);
    QCOMPARE(front->plotView(), FixtureGroup::PlotAbove);
    const QString shots = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shots.isEmpty())
    {
        editor.resize(900, 480);
        editor.show();
        QApplication::processEvents();
        editor.grab().save(shots + "/effects-run-across.png");
    }

    // One made from a set or a layer of groups says so, until it is changed.
    front->setPlotView(FixtureGroup::PlotAuto);
    QCOMPARE(rows(), QStringList("The stage, as they ran before") + three);
    QCOMPARE(across->currentIndex(), 0);
    across->setCurrentIndex(1);
    emit across->activated(1);
    QCOMPARE(front->plotView(), FixtureGroup::PlotFront);
    QCOMPARE(rows(), three);

    // The same choice when one is made, kept on what it makes.
    CreateGroupsDialog dlg(m_doc, m_fixtures);
    QComboBox *made = dlg.findChild<QComboBox *>("effectsAcross");
    QVERIFY(made != nullptr);
    QCOMPARE(made->count(), 3);
    made->setCurrentIndex(made->findText(three.at(1)));
    dlg.accept();
    QCOMPARE(dlg.createdGroups().count(), 1);
    QCOMPARE(dlg.createdGroups().first()->plotView(), FixtureGroup::PlotAbove);

    CreateGroupsDialog layer(m_doc, m_fixtures);
    layer.keepEffectsAsTheyRan();
    QCOMPARE(layer.plotView(), FixtureGroup::PlotAuto);
}

void ContextMenus_Test::aMenuShutsWhenWhatItIsForGoes_data()
{
    QTest::addColumn<int>("which");
    QTest::newRow("a channel") << 0;
    QTest::newRow("a line's strip") << 1;
    QTest::newRow("a line's plan") << 2;
}

void ContextMenus_Test::aMenuShutsWhenWhatItIsForGoes()
{
    /* A menu is an event loop of its own. The next page of the Simple Desk
       took the channel away under its open menu, and a GO on a board the
       pictures of a cue: the menu, no longer there, was freed a second time. */
    QFETCH(int, which);
    QWidget host;
    QPointer<QWidget> thing;
    if (which == 0)
        thing = new ConsoleChannel(&host, m_doc, m_fixtures.first(), 0, false);
    else if (which == 1)
        thing = new LineSpreadPreview(m_doc, &host);
    else
        thing = new LinePlanView(m_doc, &host);
    host.show();
    bool open = false;
    int asked = 0;
    if (which == 1)
        connect(static_cast<LineSpreadPreview *>(thing.data()), &LineSpreadPreview::popOutRequested, this, [&asked]() { ++asked; });
    else if (which == 2)
        connect(static_cast<LinePlanView *>(thing.data()), &LinePlanView::popOutRequested, this, [&asked]() { ++asked; });

    // Picked, as ever.
    QTimer::singleShot(0, this, [&open, which]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        open = menu != nullptr;
        if (menu != nullptr && !menu->actions().isEmpty())
        {
            menu->setActiveAction(menu->actions().first());
            QTest::keyClick(menu, which == 0 ? Qt::Key_Escape : Qt::Key_Return);
        }
    });
    QContextMenuEvent first(QContextMenuEvent::Mouse, QPoint(2, 2), QPoint(20, 20));
    QApplication::sendEvent(thing, &first);
    QVERIFY(open);
    QCOMPARE(asked, which == 0 ? 0 : 1);

    // Gone while its menu is open: the menu shuts, and nothing is done.
    open = false;
    QTimer::singleShot(0, this, [&open, &thing]() {
        open = qobject_cast<QMenu *>(QApplication::activePopupWidget()) != nullptr;
        delete thing;
    });
    QContextMenuEvent second(QContextMenuEvent::Mouse, QPoint(2, 2), QPoint(20, 20));
    QApplication::sendEvent(thing, &second);
    QVERIFY(open);
    QVERIFY(thing.isNull());
    QVERIFY(QApplication::activePopupWidget() == nullptr);
    QCOMPARE(asked, which == 0 ? 0 : 1);
}

QTEST_MAIN(ContextMenus_Test)
