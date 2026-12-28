/*
  Q Light Controller Plus
  rigmenus.cpp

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

#include <QInputDialog>
#include <QMessageBox>
#include <QPointer>
#include <QAction>
#include <QMap>
#include <QMenu>
#include <QSet>
#include <algorithm>
#include <memory>

#include "rigmenus.h"
#include "contextmenus.h"
#include "groupedits.h"
#include "itemicons.h"
#include "focusmenu.h"
#include "showlevel.h"
#include "apputil.h"
#include "fixturemanager.h"
#include "headtypesdialog.h"
#include "creategroupsdialog.h"
#include "createfixturegroup.h"
#include "gobowheelsdialog.h"
#include "ledlayouteditor.h"
#include "channelsselection.h"
#include "showsettingsdialog.h"
#include "stagegroupdialog.h"
#include "selectionmenu.h"
#include "structurestudioview.h"
#include "patchinventorydialog.h"
#include "programmercontroller.h"
#include "monitorgraphicsview.h"
#include "monitorproperties.h"
#include "rigeditsession.h"
#include "monitor.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "fixture.h"
#include "doc.h"

#include <QApplication>

/****************************************************************************
 * Group ▸
 ****************************************************************************/

QString GroupMenu::title()                { return tr("Group"); }
QString GroupMenu::newFixtureGroupText()  { return tr("New Fixture Group (Light Together)…"); }
QString GroupMenu::newStageGroupText()    { return tr("New Stage Group (Move Together)"); }

/* The show's fixture groups, in their folders as the Fixtures tab has them:
   a show has fifty, and one flat list ran off the screen. */
static void fillFixtureGroups(QMenu *menu, Doc *doc, const QList<quint32> &leaveOut,
                              const std::function<void(QAction *, FixtureGroup *)> &each)
{
    QList<FixtureGroup *> groups;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g != nullptr && !leaveOut.contains(g->id()))
            groups << g;
    // Folders first, then names, as people count: DS2 before DS10.
    std::sort(groups.begin(), groups.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        if (a->path() != b->path())
        {
            if (a->path().isEmpty() != b->path().isEmpty())
                return b->path().isEmpty();
            return QString::localeAwareCompare(a->path(), b->path()) < 0;
        }
        return QString::localeAwareCompare(a->name(), b->name()) < 0;
    });
    QMap<QString, QMenu *> folders;
    std::function<QMenu *(const QString &)> folderMenu = [&](const QString &path) -> QMenu * {
        if (path.isEmpty())
            return menu;
        if (QMenu *there = folders.value(path, nullptr))
            return there;
        QMenu *in = folderMenu(path.contains(QLatin1Char('/')) ? path.section(QLatin1Char('/'), 0, -2) : QString());
        QMenu *sub = in->addMenu(QIcon(":/folder.png"), path.section(QLatin1Char('/'), -1));
        sub->setObjectName(QStringLiteral("ctxGroupFolder"));
        sub->setToolTipsVisible(true);
        folders.insert(path, sub);
        return sub;
    };
    for (FixtureGroup *g : groups)
    {
        QAction *a = folderMenu(g->path())->addAction(g->name());
        a->setData(g->id());
        each(a, g);
    }
}

/** No line first or last, and never two together. */
static void tidySeparators(QMenu *menu)
{
    bool wanted = false;                        // an item since the last line
    QAction *last = nullptr;
    for (QAction *a : menu->actions())
    {
        if (a->isSeparator() && !wanted)
            menu->removeAction(a);
        else
        {
            wanted = !a->isSeparator();
            last = a;
        }
    }
    if (last != nullptr && last->isSeparator())
        menu->removeAction(last);
}

/* The lights of @p pick: those picked, and those of its groups. */
static QList<quint32> lightsOf(const Doc *doc, const GroupMenu::Pick &pick)
{
    QList<quint32> lights = pick.fixtures;
    for (quint32 gid : pick.groups)
        if (const FixtureGroup *g = doc->fixtureGroup(gid))
            for (quint32 fid : g->fixtureList())
                if (!lights.contains(fid))
                    lights << fid;
    return lights;
}

/* What a Stage Group would take: things on the plot. */
static QList<GroupMenu::Object> objectsOf(const Doc *doc, const GroupMenu::Pick &pick)
{
    QList<GroupMenu::Object> objects = pick.objects;
    if (objects.isEmpty())
        for (quint32 fid : lightsOf(doc, pick))
            objects << qMakePair(QStringLiteral("fixture"), fid);
    return objects;
}

QString GroupMenu::operateBlocked(const Doc *doc)
{
    // A running cue may be on the group: its lights would change under it.
    return doc->mode() == Doc::Design ? QString() : tr("Groups don't change in Operate: switch to Design");
}

void GroupMenu::fillNew(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                        MonitorGraphicsView *plot)
{
    if (menu == nullptr || doc == nullptr)
        return;
    menu->setToolTipsVisible(true);
    const std::function<void()> changed = hooks.changed;
    const QList<quint32> groups = pick.groups, fixtures = pick.fixtures;
    const QList<Object> objects = objectsOf(doc, pick);

    QAction *lit = nullptr;
    if (!fixtures.isEmpty() || !groups.isEmpty())
    {
        const std::function<void()> create = hooks.createGroup;
        lit = menu->addAction(ItemIcons::targetsIcon(doc, groups, fixtures), newFixtureGroupText());
        lit->setObjectName(QStringLiteral("ctxCreateGroupFromSelection"));
        QObject::connect(lit, &QAction::triggered, menu, [doc, groups, fixtures, create, changed, parent]() {
            if (create)
                create();
            else if (!CreateGroupsDialog::createFrom(doc, fixtures, groups, QString(), parent).isEmpty() && changed)
                changed();
        });
        FocusMenu::setAvailable(lit, operateBlocked(doc),
                                tr("One name to light these by in any cue. Nothing moves, and each stays where it "
                                   "is on the plot"));
        ShowLevel::instance()->bind(lit, QStringLiteral("fixtures.groups"));
    }
    QAction *made = nullptr;
    QString apart;
    if (plot != nullptr)
    {
        const QString blocked = pick.stage != 0 && objects.isEmpty() ? tr("There is nothing in it yet")
                                                                      : stageBlocked(plot, objects);
        apart = plot->placesDiffer(objects);
        const bool onPlot = hooks.onPlot;
        const int count = int(objects.size());
        const quint32 around = pick.stage;
        QPointer<MonitorGraphicsView> view(plot);
        made = menu->addAction(ItemIcons::stageGroupIcon(), newStageGroupText());
        made->setObjectName(QStringLiteral("plotNewGroup"));
        QObject::connect(made, &QAction::triggered, plot, [view, doc, objects, onPlot, count, around, changed]() {
            const quint32 gid = view.isNull() ? 0 : around != 0 ? view->newGroupAround(around)
                                                                : view->newGroupNow(objects);
            if (gid == 0)
                return;
            // Away from the plot nothing would show that it was made.
            if (!onPlot)
                GroupEdits::tell(tr("Made “%1” from %n light(s): they select and move together in the Lighting Studio",
                                    "", count).arg(doc->monitorProperties()->group(gid).name),
                                 [view]() { if (!view.isNull()) view->undoLastMove(); });
            if (changed)
                changed();
        });
        FocusMenu::setAvailable(made, blocked.isEmpty() ? apart : blocked,
                                around != 0 ? tr("A Stage Group around this one, for more to go in beside it")
                                            : tr("Put these in a Stage Group of their own: they select, move and lock together"));
    }
    // Ctrl+G groups what is selected: around a group is this menu's alone.
    if (hooks.onPlot && pick.stage == 0 && (lit != nullptr || made != nullptr))
        (lit != nullptr && (made == nullptr || !apart.isEmpty()) ? lit : made)
            ->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
}

void GroupMenu::sayWhyGreyed(QMenu *menu)
{
    QSet<QString> said;
    const QList<QAction *> actions = menu->actions();
    for (int i = 0; i < actions.size(); ++i)
    {
        const QAction *a = actions.at(i);
        const QString why = a->toolTip();
        // Its own words, when nobody gave it a reason.
        if (a->isSeparator() || a->isEnabled() || !a->isVisible() || why.isEmpty() || said.contains(why)
            || why == QString(a->text()).remove(QLatin1Char('&')).remove(QStringLiteral("…")))
            continue;
        said << why;
        QAction *note = new QAction(QStringLiteral("      ") + why, menu);
        note->setObjectName(QStringLiteral("whyGreyed"));
        note->setEnabled(false);
        menu->insertAction(actions.value(i + 1, nullptr), note);
    }
}

QString GroupMenu::stageBlocked(MonitorGraphicsView *plot, const QList<Object> &objects)
{
    if (objects.isEmpty())
        return tr("Select what to group first");
    const QString blocked = plot->groupingBlocked(objects);
    if (!blocked.isEmpty())
        return blocked;
    // A light in the inventory, or never placed: nothing to move yet.
    int placed = 0;
    for (const Object &o : objects)
    {
        bool found = false;
        if (o.first == QLatin1String("fixture"))
            found = plot->fixtureItemForId(o.second) != nullptr;
        else
            plot->objectLayerId(o.first, o.second, &found);
        placed += found ? 1 : 0;
    }
    if (placed == objects.size())
        return QString();
    if (placed > 0)
        return tr("Only some of these are on the plot: place the rest in the Lighting Studio first");
    return objects.size() == 1 ? tr("Not on the plot yet: place it in the Lighting Studio first")
                               : tr("Not on the plot yet: place them in the Lighting Studio first");
}

/* "DS1 (2 of 6)": it holds some of them. Nothing said when it is all. */
static QString withShare(const QString &name, int in, int of)
{
    return in > 0 && in < of ? GroupMenu::tr("%1 (%2 of %3)").arg(name).arg(in).arg(of) : name;
}

quint32 GroupMenu::stageGroupOf(Doc *doc, quint32 fixture)
{
    // A structure's own parts are the structure: the group is the one around it.
    const MonitorProperties *props = doc->monitorProperties();
    quint32 gid = props->stageGroupOf(fixture);
    for (int guard = 0; gid != 0 && props->hasGroup(gid) && guard < 64; ++guard)
    {
        if (props->group(gid).anchorKind.isEmpty())
            return gid;
        gid = props->group(gid).parentGroupId;
    }
    return 0;
}

QString GroupMenu::stageGroupPath(Doc *doc, quint32 stageId)
{
    const MonitorProperties *props = doc->monitorProperties();
    QString path = props->group(stageId).name;
    for (quint32 p = props->group(stageId).parentGroupId, guard = 0; p != 0 && props->hasGroup(p) && guard < 64;
         p = props->group(p).parentGroupId, ++guard)
        path = props->group(p).name + QStringLiteral(" / ") + path;
    return path;
}

QList<GroupMenu::Held> GroupMenu::groupsHolding(Doc *doc, const Pick &pick, const MonitorGraphicsView *plot)
{
    QList<Held> held;
    const QList<quint32> lights = lightsOf(doc, pick);
    for (const FixtureGroup *g : doc->fixtureGroupsByName())
    {
        if (g == nullptr || pick.groups.contains(g->id()))
            continue;
        const QList<quint32> has = g->fixtureList();
        const int in = int(std::count_if(lights.begin(), lights.end(), [&has](quint32 f) { return has.contains(f); }));
        if (in > 0)
            held << Held { false, g->id(), g->name(), in, int(lights.size()) };
    }
    const QList<Object> objects = objectsOf(doc, pick);
    QMap<quint32, int> stages;
    for (const Object &o : objects)
    {
        const quint32 gid = o.first == QLatin1String("fixture") ? stageGroupOf(doc, o.second)
                            : plot != nullptr ? plot->filedGroupOf(o.first, o.second) : 0;
        if (gid != 0)
            ++stages[gid];
    }
    for (auto it = stages.constBegin(); it != stages.constEnd(); ++it)
        held << Held { true, it.key(), stageGroupPath(doc, it.key()), it.value(), int(objects.size()) };
    std::sort(held.begin(), held.end(), [](const Held &a, const Held &b) {
        return a.stage != b.stage ? b.stage : QString::localeAwareCompare(a.name, b.name) < 0;
    });
    return held;
}

/* Which groups they are in, first: a show has fifty, and finding the ticks in
   Add to Fixture Group ▸ meant reading them all. Choosing one goes to it. */
void GroupMenu::fillHolding(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, MonitorGraphicsView *plot)
{
    const QList<Held> held = groupsHolding(doc, pick, plot);
    if (held.isEmpty())
    {
        QAction *none = menu->addAction(tr("In No Group"));
        none->setObjectName(QStringLiteral("ctxInGroups"));
        none->setEnabled(false);
        return;
    }
    QPointer<MonitorGraphicsView> view(plot);
    auto wire = [&](QAction *a, const Held &h) {
        a->setData(h.id);
        a->setIcon(h.stage ? ItemIcons::stageGroupIcon() : ItemIcons::groupIcon(doc, doc->fixtureGroup(h.id)));
        // Where the place has a row for it, that row; else the lights in it.
        const bool row = !h.stage && hooks.selectGroups;
        QString tip = row ? tr("Go to “%1”").arg(h.name) : tr("Select what is in “%1”").arg(h.name);
        if (h.in < h.of)
            tip += QLatin1Char('\n') + tr("%1 of the %2 selected are in it").arg(h.in).arg(h.of);
        a->setToolTip(tip);
        QObject::connect(a, &QAction::triggered, menu, [doc, h, hooks, view]() {
            if (!h.stage && hooks.selectGroups)
            {
                hooks.selectGroups({ h.id });
                return;
            }
            if (h.stage && hooks.onPlot && !view.isNull())
            {
                view->selectStageGroup(h.id);
                return;
            }
            const FixtureGroup *g = h.stage ? nullptr : doc->fixtureGroup(h.id);
            const QList<quint32> lights = h.stage ? doc->monitorProperties()->fixturesUnder(h.id)
                                          : g != nullptr ? g->fixtureList() : QList<quint32>();
            if (hooks.selectFixtures)
                hooks.selectFixtures(lights);
            else
                doc->setProgrammerSelection(lights);
        });
    };
    if (held.size() == 1)
    {
        const Held &h = held.first();
        QAction *a = menu->addAction(withShare((h.stage ? tr("In Stage Group “%1”") : tr("In Fixture Group “%1”"))
                                                   .arg(h.name), h.in, h.of));
        a->setObjectName(QStringLiteral("ctxInGroups"));
        wire(a, h);
        return;
    }
    const int stages = int(std::count_if(held.begin(), held.end(), [](const Held &h) { return h.stage; }));
    const bool both = stages > 0 && stages < held.size();
    QMenu *in = menu->addMenu((both ? tr("In %1 Groups") : stages > 0 ? tr("In %1 Stage Groups")
                                                                      : tr("In %1 Fixture Groups")).arg(held.size()));
    in->setObjectName(QStringLiteral("ctxInGroups"));
    in->setToolTipsVisible(true);
    for (int i = 0; i < held.size(); ++i)
    {
        const Held &h = held.at(i);
        if (both && (i == 0 || held.at(i - 1).stage != h.stage))
        {
            if (i > 0)
                in->addSeparator();
            in->addAction(h.stage ? tr("Stage Groups") : tr("Fixture Groups"))->setEnabled(false);
        }
        QAction *a = in->addAction(withShare(h.name, h.in, h.of));
        a->setObjectName(QStringLiteral("ctxInGroup"));
        wire(a, h);
    }
}

void GroupMenu::fillFixtureAdd(QMenu *menu, Doc *doc, const Pick &pick, const QString &title, const Hooks &hooks)
{
    const std::function<void()> changed = hooks.changed;
    const QList<quint32> groups = pick.groups, fixtures = pick.fixtures;
    const QList<quint32> lights = lightsOf(doc, pick);
    const QString operate = operateBlocked(doc);
    QMenu *into = menu->addMenu(title);
    into->setObjectName(QStringLiteral("ctxAddToFixtureGroup"));
    into->setToolTipsVisible(true);
    fillFixtureGroups(into, doc, groups, [&](QAction *a, FixtureGroup *g) {
        a->setObjectName(QStringLiteral("ctxAddToGroup"));
        const quint32 gid = g->id();
        const QList<quint32> has = g->fixtureList();
        const int in = int(std::count_if(lights.begin(), lights.end(), [&has](quint32 f) { return has.contains(f); }));
        const bool allIn = !lights.isEmpty() && in == lights.size();
        a->setText(withShare(g->name(), in, int(lights.size())));
        a->setCheckable(true);
        a->setChecked(allIn);
        // A group picked still goes in as a block; lights all there have nothing to add.
        FocusMenu::setAvailable(a, !operate.isEmpty() ? operate
                                   : allIn && groups.isEmpty() ? tr("Already in “%1”").arg(g->name()) : QString(),
                                groups.isEmpty() ? tr("Add to “%1”").arg(g->name())
                                                 : tr("Add to “%1”, each group as a block").arg(g->name()));
        QObject::connect(a, &QAction::triggered, menu, [doc, gid, groups, fixtures, changed]() {
            addToFixtureGroup(doc, gid, fixtures, groups);
            if (changed)
                changed();
        });
    });
    if (into->isEmpty())
        FocusMenu::setAvailable(into->menuAction(), tr("No other Fixture Groups yet"), QString());
    else if (!operate.isEmpty())
        FocusMenu::setAvailable(into->menuAction(), operate, QString());
    ShowLevel::instance()->bind(into->menuAction(), QStringLiteral("fixtures.groups"));
}

/* Out of the Fixture Groups they are in: one is named, several are a list. */
void GroupMenu::fillFixtureOut(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups,
                               const Hooks &hooks, QWidget *parent)
{
    QList<FixtureGroup *> holding;
    for (FixtureGroup *g : doc->fixtureGroupsByName())
        if (g != nullptr && !groups.contains(g->id())
            && std::any_of(fixtures.begin(), fixtures.end(), [g](quint32 f) { return g->fixtureList().contains(f); }))
            holding << g;
    if (holding.isEmpty())
        return;
    const std::function<void()> changed = hooks.changed;
    const QString operate = operateBlocked(doc);
    auto wire = [&](QAction *a, const FixtureGroup *g) {
        const quint32 gid = g->id();
        a->setData(gid);
        QObject::connect(a, &QAction::triggered, menu, [doc, fixtures, changed, parent, gid]() {
            if (!ContextMenus::removeFromFixtureGroup(doc, doc->fixtureGroup(gid), fixtures, parent))
                return;
            doc->setModified();
            if (changed)
                changed();
        });
        ContextMenu::markTakesAway(a);
        FocusMenu::setAvailable(a, operate, tr("They stay in the show, and where they are on the plot"));
        ShowLevel::instance()->bind(a, QStringLiteral("fixtures.groups"));
    };
    if (holding.size() == 1)
    {
        QAction *a = menu->addAction(tr("Remove from Fixture Group “%1”").arg(holding.first()->name()));
        a->setObjectName(QStringLiteral("ctxRemoveFromFixtureGroup"));
        wire(a, holding.first());
        return;
    }
    QMenu *from = menu->addMenu(tr("Remove from Fixture Group"));
    from->setObjectName(QStringLiteral("ctxRemoveFromFixtureGroup"));
    from->setToolTipsVisible(true);
    ContextMenu::markTakesAway(from->menuAction());
    std::sort(holding.begin(), holding.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
        return QString::localeAwareCompare(a->name(), b->name()) < 0;
    });
    for (const FixtureGroup *g : holding)
        wire(from->addAction(g->name()), g);
}

/* Lights with more than one kind of head (RGB and white rows): a group for
   each kind. */
void GroupMenu::fillSplit(QMenu *menu, Doc *doc, const QList<quint32> &lights, const QString &name,
                          const Hooks &hooks, QWidget *parent)
{
    if (lights.isEmpty() || !HeadTypesDialog::anyMixed(doc, lights))
        return;
    const std::function<void()> changed = hooks.changed;
    QAction *split = menu->addAction(ContextMenus::splitByHeadTypeText());
    split->setObjectName(QStringLiteral("ctxSplitByHeadType"));
    QObject::connect(split, &QAction::triggered, menu, [doc, lights, name, parent, changed]() {
        HeadTypesDialog dlg(doc, lights, name.isEmpty() ? HeadTypesDialog::suggestName(doc, lights) : name, parent);
        if (dlg.exec() == QDialog::Accepted && changed)
            changed();
    });
    FocusMenu::setAvailable(split, operateBlocked(doc), tr("A Fixture Group for each kind of head, such as the "
                                                           "colour row and the white row"));
    ShowLevel::instance()->bind(split, QStringLiteral("fixtures.groups"));
}

void GroupMenu::fill(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                     MonitorGraphicsView *plot)
{
    if (menu == nullptr || doc == nullptr)
        return;
    const QList<quint32> lights = lightsOf(doc, pick);
    const QList<Object> objects = objectsOf(doc, pick);

    // The ones they are in; a new one, to light together or to move together; then one there is.
    fillHolding(menu, doc, pick, hooks, plot);
    menu->addSeparator();
    fillNew(menu, doc, pick, hooks, parent, plot);
    menu->addSeparator();
    if (!lights.isEmpty())
        fillFixtureAdd(menu, doc, pick, tr("Add to Fixture Group"), hooks);
    if (plot != nullptr)
        fillStageAdd(menu, doc, plot, objects, stageBlocked(plot, objects), tr("Add to Stage Group"), hooks.changed);
    menu->addSeparator();
    if (pick.groups.isEmpty())
        fillSplit(menu, doc, lights, QString(), hooks, parent);
    if (plot != nullptr)
        fillStageEdit(menu, doc, plot, objects);
    // Taking them out is last.
    menu->addSeparator();
    fillFixtureOut(menu, doc, pick.fixtures, pick.groups, hooks, parent);
    if (plot != nullptr)
        fillStageOut(menu, doc, plot, objects, hooks.changed);
    // A section with nothing in it leaves no line behind.
    tidySeparators(menu);
    sayWhyGreyed(menu);
}

void GroupMenu::fillFixtureGroup(QMenu *menu, Doc *doc, quint32 groupId, const Hooks &hooks, QWidget *parent,
                                 MonitorGraphicsView *plot)
{
    FixtureGroup *g = doc != nullptr ? doc->fixtureGroup(groupId) : nullptr;
    if (menu == nullptr || g == nullptr)
        return;
    menu->setToolTipsVisible(true);
    const std::function<void()> changed = hooks.changed;
    const QList<quint32> lights = g->fixtureList();
    // A new one, one there is, a folder: as on several groups. Then its own.
    Pick pick;
    pick.groups << groupId;
    fillNew(menu, doc, pick, hooks, parent, plot);
    menu->addSeparator();
    fillFixtureAdd(menu, doc, pick, tr("Add to Another Fixture Group"), hooks);
    fillFolders(menu, doc, { groupId }, hooks, parent);
    menu->addSeparator();
    {
        const std::function<void(quint32)> edit = hooks.editLayout;
        QAction *a = menu->addAction(ContextMenus::editHeadLayoutText());
        a->setObjectName(QStringLiteral("ctxEditHeadLayout"));
        QObject::connect(a, &QAction::triggered, menu, [doc, groupId, edit, parent]() {
            if (edit)
                edit(groupId);
            else
                ContextMenus::editGroupLayout(doc, groupId, parent);
        });
    }
    if (StageGroupDialog::anyOnStage(doc, lights))
    {
        QAction *a = menu->addAction(ContextMenus::layOutFromStageText());
        a->setObjectName(QStringLiteral("ctxLayOutFromStage"));
        QObject::connect(a, &QAction::triggered, menu, [doc, groupId, parent, changed]() {
            FixtureGroup *grp = doc->fixtureGroup(groupId);
            if (grp == nullptr)
                return;
            StageGroupDialog dlg(doc, grp->fixtureList(), grp->name(), parent);
            dlg.setEditing(grp);
            if (dlg.exec() == QDialog::Accepted && changed)
                changed();
        });
        FocusMenu::setAvailable(a, operateBlocked(doc), tr("Its heads in rows and columns as they stand on the plot"));
    }
    fillSplit(menu, doc, lights, g->name(), hooks, parent);
    fillMadeOfGroups(menu, doc, groupId, operateBlocked(doc), changed);
    tidySeparators(menu);
    sayWhyGreyed(menu);
}

/* Move to Folder ▸, in the Fixtures tab's folders. */
void GroupMenu::fillFolders(QMenu *menu, Doc *doc, const QList<quint32> &groups, const Hooks &hooks, QWidget *parent)
{
    const std::function<void()> changed = hooks.changed;
    QMenu *sub = menu->addMenu(QIcon(":/folder.png"), ContextMenus::moveToFolderText());
    sub->setObjectName(QStringLiteral("ctxMoveToFolder"));
    FixtureManager::fillMoveToFolderMenu(sub, doc, groups);
    QObject::connect(sub, &QMenu::triggered, sub, [doc, groups, parent, changed](QAction *a) {
        if (FixtureManager::applyMoveToFolder(parent, doc, groups, a) && changed)
            changed();
    });
}

void GroupMenu::fillStageGroup(QMenu *menu, Doc *doc, quint32 stageId, const Hooks &hooks, QWidget *parent,
                               MonitorGraphicsView *plot)
{
    if (menu == nullptr || doc == nullptr || plot == nullptr)
        return;
    menu->setToolTipsVisible(true);
    QPointer<MonitorGraphicsView> view(plot);
    const MonitorProperties *props = doc->monitorProperties();
    const QList<Object> objects = plot->objectsInGroup(stageId);
    // A new one, then one there is, as on several groups. Then its own.
    Pick pick;
    pick.fixtures = props->fixturesUnder(stageId);
    pick.objects = objects;
    pick.stage = stageId;
    fillNew(menu, doc, pick, hooks, parent, plot);
    if (hooks.newInside)
    {
        QAction *sub = menu->addAction(tr("New Stage Group Inside"));
        sub->setObjectName(QStringLiteral("layersNewSubFolder"));
        QObject::connect(sub, &QAction::triggered, menu, hooks.newInside);
        FocusMenu::setAvailable(sub, plot->groupTargetBlocked(stageId), tr("An empty one, to file part of it in"));
    }
    menu->addSeparator();
    fillStageAdd(menu, doc, plot, objects, objects.isEmpty() ? tr("There is nothing in it yet")
                                                             : plot->groupingBlocked(objects),
                 tr("Add to Another Stage Group"), hooks.changed, stageId);
    menu->addSeparator();
    QAction *edit = menu->addAction(tr("Edit in Studio…"));
    edit->setObjectName(QStringLiteral("layersEditInStudio"));
    QObject::connect(edit, &QAction::triggered, plot, [view, stageId]() {
        if (!view.isNull())
            view->openStudioGroupForGroup(stageId);
    });
    FocusMenu::setAvailable(edit, plot->groupTargetBlocked(stageId),
                            tr("Arrange its lights in the Top, Front and Side views, and turn it as one"));
    menu->addSeparator();
    if (const quint32 outer = props->group(stageId).parentGroupId)
    {
        QAction *out = menu->addAction(tr("Remove from Stage Group “%1”").arg(props->group(outer).name));
        out->setObjectName(QStringLiteral("plotRemoveFromGroup"));
        ContextMenu::markTakesAway(out);
        QObject::connect(out, &QAction::triggered, plot, [view, stageId, changed = hooks.changed]() {
            if (!view.isNull() && view->moveGroupOut(stageId) && changed)
                changed();
        });
        FocusMenu::setAvailable(out, plot->groupTargetBlocked(stageId),
                                tr("It moves one level out, whole; nothing in it moves on the stage"));
    }
    tidySeparators(menu);
    sayWhyGreyed(menu);
}

void GroupMenu::fillSeveral(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                            MonitorGraphicsView *plot)
{
    if (menu == nullptr || doc == nullptr)
        return;
    fillNew(menu, doc, pick, hooks, parent, plot);
    if (!pick.groups.isEmpty())
    {
        menu->addSeparator();
        fillFixtureAdd(menu, doc, pick, tr("Add to Another Fixture Group"), hooks);
        fillFolders(menu, doc, pick.groups, hooks, parent);
    }
    tidySeparators(menu);
    sayWhyGreyed(menu);
}

void GroupMenu::addToFixtureGroup(Doc *doc, quint32 groupId, const QList<quint32> &fixtures,
                                  const QList<quint32> &groups)
{
    FixtureGroup *target = doc != nullptr ? doc->fixtureGroup(groupId) : nullptr;
    if (target == nullptr)
        return;
    QList<quint32> blocks = groups;
    blocks.removeAll(groupId);                  // never into itself
    const GroupEdits::Adding adding(doc, groupId);
    // Silence the per-head changed() storm; one refresh happens at the end.
    target->blockSignals(true);
    CreateFixtureGroup::appendSelection(doc, target, fixtures, blocks);
    target->blockSignals(false);
    target->notifyChanged();
    doc->setModified();
    adding.said();
}

/* The Stage Groups on their layer to add them to. */
void GroupMenu::fillStageAdd(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const QString &blocked, const QString &title, const std::function<void()> &changed,
                             quint32 leaveOut)
{
    const MonitorProperties *props = doc->monitorProperties();
    QMenu *into = menu->addMenu(title);
    into->setObjectName(QStringLiteral("plotAddToStageGroup"));
    into->setToolTipsVisible(true);
    QPointer<MonitorGraphicsView> view(plot);
    QList<quint32> stage = objects.isEmpty() ? QList<quint32>() : plot->groupsToAddTo(objects);
    stage.removeAll(leaveOut);
    for (quint32 gid : stage)
    {
        const int in = int(std::count_if(objects.begin(), objects.end(), [plot, gid](const Object &o) {
            return plot->filedGroupOf(o.first, o.second) == gid;
        }));
        const bool allIn = in == objects.size();
        // Its place in Plot layers: "Band / Risers".
        QAction *a = into->addAction(withShare(stageGroupPath(doc, gid), in, int(objects.size())));
        QObject::connect(a, &QAction::triggered, plot, [view, objects, gid, changed]() {
            if (!view.isNull() && view->addToGroup(objects, gid) > 0 && changed)
                changed();
        });
        a->setObjectName(QStringLiteral("plotAddToGroup"));
        a->setData(gid);
        a->setCheckable(true);
        a->setChecked(allIn);
        const QString why = !blocked.isEmpty() ? blocked
                          : allIn ? tr("Already in “%1”").arg(props->group(gid).name)
                                  : plot->groupTargetBlocked(gid);
        FocusMenu::setAvailable(a, why, tr("Add these to “%1”").arg(props->group(gid).name));
    }
    if (stage.isEmpty())
        FocusMenu::setAvailable(into->menuAction(), !blocked.isEmpty() ? blocked
                                                    : leaveOut != 0 ? tr("No other Stage Groups on this layer")
                                                                    : tr("No Stage Groups on this layer yet"), QString());
}

/* The one Stage Group they are in, arranged in the Studio. */
void GroupMenu::fillStageEdit(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects)
{
    QSet<quint32> from;
    for (const Object &o : objects)
        if (const quint32 g = plot->filedGroupOf(o.first, o.second))
            from << g;
    if (from.size() != 1)
        return;
    const quint32 one = *from.constBegin();
    QPointer<MonitorGraphicsView> view(plot);
    QAction *edit = menu->addAction(tr("Edit “%1” in Studio…").arg(doc->monitorProperties()->group(one).name));
    QObject::connect(edit, &QAction::triggered, plot, [view, one]() {
        if (!view.isNull())
            view->openStudioGroupForGroup(one);
    });
    edit->setObjectName(QStringLiteral("plotEditInStudio"));
    FocusMenu::setAvailable(edit, plot->groupTargetBlocked(one),
                            tr("Arrange its lights in the Top, Front and Side views, and turn it as one"));
}

/* Out of the Stage Group they are in. A light on a truss or a riser is in no
   group by that: Unmount takes it off. */
void GroupMenu::fillStageOut(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const std::function<void()> &changed)
{
    const MonitorProperties *props = doc->monitorProperties();
    QList<Object> inGroup;
    QSet<quint32> from;
    for (const Object &o : objects)
        if (const quint32 g = plot->filedGroupOf(o.first, o.second);
            g != 0 && (o.first != QLatin1String("fixture") || props->group(g).anchorKind.isEmpty()))
        {
            inGroup << o;
            from << g;
        }
    if (inGroup.isEmpty())
        return;
    QPointer<MonitorGraphicsView> view(plot);
    const quint32 one = from.size() == 1 ? *from.constBegin() : 0;
    QAction *rem = menu->addAction(one == 0 ? tr("Remove %1 from Their Stage Groups").arg(inGroup.size())
                                            : tr("Remove from Stage Group “%1”").arg(props->group(one).name));
    QObject::connect(rem, &QAction::triggered, plot, [view, inGroup, changed]() {
        if (!view.isNull() && view->removeFromGroup(inGroup) > 0 && changed)
            changed();
    });
    rem->setObjectName(QStringLiteral("plotRemoveFromGroup"));
    ContextMenu::markTakesAway(rem);
    FocusMenu::setAvailable(rem, plot->groupingBlocked(inGroup),
                            tr("Take them out of the group they are in; they stay where they are"));
}

/* A Fixture Group made of others: it follows them until told not to; an
   older one is built again from them by hand. */
void GroupMenu::fillMadeOfGroups(QMenu *menu, Doc *doc, quint32 groupId, const QString &blocked,
                                 const std::function<void()> &changed)
{
    const FixtureGroup *g = doc->fixtureGroup(groupId);
    if (g == nullptr)
        return;
    if (!g->follows().isEmpty())
    {
        QStringList names;
        for (quint32 gid : g->follows())
            if (const FixtureGroup *of = doc->fixtureGroup(gid))
                names << of->name();
        QAction *keep = menu->addAction(tr("Keep Up with %1").arg(QStringLiteral("“%1”").arg(names.join(QStringLiteral(", ")))));
        keep->setObjectName(QStringLiteral("groupFollows"));
        keep->setCheckable(true);
        keep->setChecked(true);
        FocusMenu::setAvailable(keep, blocked, tr("A light added to them, or taken out, is added or taken out here "
                                                  "too. Off: this group keeps the lights it has now"));
        QObject::connect(keep, &QAction::triggered, menu, [doc, groupId, changed]() {
            if (FixtureGroup *grp = doc->fixtureGroup(groupId))
                grp->setFollows(QList<quint32>());
            if (changed)
                changed();
        });
    }
    else if (!g->headSubGroupMap().isEmpty())
    {
        QAction *again = menu->addAction(tr("Rebuild Composite from Members"));
        again->setObjectName(QStringLiteral("ctxRebuildComposite"));
        FocusMenu::setAvailable(again, blocked, tr("Lay it out again from the groups it was made of, as they are now"));
        QObject::connect(again, &QAction::triggered, menu, [doc, groupId, changed]() {
            if (doc->programmer()->rebuildCompositeGroup(groupId) > 0 && changed)
                changed();
        });
    }
}

/****************************************************************************
 * The groups lights are in
 ****************************************************************************/

GroupMembership::GroupMembership(Doc *doc)
{
    if (doc == nullptr)
        return;
    for (const FixtureGroup *g : doc->fixtureGroups())
        if (g != nullptr)
            for (quint32 fid : g->fixtureList())
                m_in[fid].fixtureGroups << g->name();
    for (In &in : m_in)
        std::sort(in.fixtureGroups.begin(), in.fixtureGroups.end(), [](const QString &a, const QString &b) {
            return QString::localeAwareCompare(a, b) < 0;
        });
    for (const Fixture *f : doc->fixtures())
        if (const quint32 stage = GroupMenu::stageGroupOf(doc, f->id()))
            m_in[f->id()].stageGroup = GroupMenu::stageGroupPath(doc, stage);
}

int GroupMembership::count(quint32 fixture) const
{
    const In in = m_in.value(fixture);
    return int(in.fixtureGroups.size()) + (in.stageGroup.isEmpty() ? 0 : 1);
}

QString GroupMembership::countText(quint32 fixture) const
{
    const int n = count(fixture);
    return n == 0 ? QString::fromUtf8("\xe2\x80\x94") : QString::number(n);
}

QString GroupMembership::names(quint32 fixture) const
{
    const In in = m_in.value(fixture);
    const int n = count(fixture);
    QStringList lines(n == 0 ? tr("Not in a group") : n == 1 ? tr("In 1 group:") : tr("In %1 groups:").arg(n));
    for (const QString &name : in.fixtureGroups)
        lines << QStringLiteral("  ") + name;
    if (!in.stageGroup.isEmpty())
        lines << QStringLiteral("  ") + tr("%1 (Stage Group)").arg(in.stageGroup);
    return lines.join(QLatin1Char('\n'));
}

/****************************************************************************
 * Fixture ▸
 ****************************************************************************/

QString FixtureMenu::title(int count, Whose whose)
{
    if (whose == OneGroups)
        return count == 1 ? tr("Its Fixture") : tr("Its %1 Fixtures").arg(count);
    if (whose == SeveralGroups)
        return count == 1 ? tr("Their Fixture") : tr("Their %1 Fixtures").arg(count);
    return count == 1 ? tr("Fixture") : tr("%1 Fixtures").arg(count);
}

QString FixtureMenu::propertiesText(int count)
{
    return count == 1 ? ContextMenus::fixturePropertiesText() : tr("Properties of %1 Fixtures…").arg(count);
}

QString FixtureMenu::modeText()        { return tr("Model && Mode in This Show…"); }
QString FixtureMenu::definitionText()  { return tr("Definition for All Shows…"); }

/* No definition from the library: a dimmer (or panel) named for what it is. */
static bool isGenericType(const QLCFixtureDef *def)
{
    return def == nullptr || (def->manufacturer() == KXMLFixtureGeneric && def->model() == KXMLFixtureGeneric);
}

static QString typeName(Fixture *f)
{
    const QLCFixtureDef *def = f->fixtureDef();
    return isGenericType(def) ? f->typeString() : def->manufacturer() + QLatin1Char(' ') + def->model();
}

/* The types @p fixtures are, by name: a plain dimmer's definition is its own
   copy, and twelve dimmers are still one type. */
static QSet<QString> typesOf(const Doc *doc, const QList<quint32> &fixtures)
{
    QSet<QString> types;
    for (quint32 fid : fixtures)
        if (Fixture *f = doc->fixture(fid))
            types << typeName(f);
    return types;
}

/* The one definition they all use, or null: each has its own (plain dimmers,
   WLED pixels), so there is none to change them all by. */
static QLCFixtureDef *sharedDef(const Doc *doc, const QList<quint32> &fixtures)
{
    QSet<QLCFixtureDef *> defs;
    for (quint32 fid : fixtures)
        if (const Fixture *f = doc->fixture(fid))
            defs << f->fixtureDef();
    return defs.size() == 1 ? *defs.constBegin() : nullptr;
}

QString FixtureMenu::whatText(const Doc *doc, const QList<quint32> &fixtures)
{
    Fixture *first = doc != nullptr && !fixtures.isEmpty() ? doc->fixture(fixtures.first()) : nullptr;
    if (first == nullptr)
        return QString();
    const QSet<QString> types = typesOf(doc, fixtures);
    if (types.size() > 1)
    {
        // The most of first: "2 types: 4 LM70, 2 PAR".
        QMap<QString, int> counts;
        for (quint32 fid : fixtures)
            if (Fixture *f = doc->fixture(fid))
                ++counts[isGenericType(f->fixtureDef()) ? f->typeString() : f->fixtureDef()->model()];
        QStringList names = counts.keys();
        std::stable_sort(names.begin(), names.end(), [&counts](const QString &a, const QString &b) {
            return counts.value(a) > counts.value(b);
        });
        QStringList parts;
        for (const QString &n : names.mid(0, 3))
            parts << QStringLiteral("%1 %2").arg(counts.value(n)).arg(n);
        if (names.size() > 3)
            parts << tr("and more");
        return tr("%1 types: %2").arg(types.size()).arg(parts.join(QStringLiteral(", ")));
    }
    QSet<quint32> channels;
    for (quint32 fid : fixtures)
        if (const Fixture *f = doc->fixture(fid))
            channels << f->channels();
    const QString name = typeName(first);
    return channels.size() > 1 ? tr("%1, in several modes").arg(name)
         : first->channels() == 1 ? tr("%1, 1 channel").arg(name)
                                  : tr("%1, %2 channels").arg(name).arg(first->channels());
}

void FixtureMenu::fill(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QString &blocked,
                           const std::function<void()> &changed, QWidget *parent, bool number)
{
    if (menu == nullptr || doc == nullptr || fixtures.isEmpty())
        return;
    menu->setToolTipsVisible(true);
    Fixture *first = doc->fixture(fixtures.first());
    if (first == nullptr)
        return;
    const QSet<QString> types = typesOf(doc, fixtures);
    const bool oneType = types.size() == 1;

    // What they are, first: the words below are about this.
    QAction *head = menu->addAction(whatText(doc, fixtures));
    head->setObjectName(QStringLiteral("fixtureTypeName"));
    head->setEnabled(false);
    menu->addSeparator();

    const QString mixed = oneType ? QString() : tr("Select fixtures of one type: these are %1 types")
                                                    .arg(types.size());
    {
        QString why = !blocked.isEmpty() ? blocked : mixed;
        if (why.isEmpty() && fixtures.size() > 1 && sharedDef(doc, fixtures) == nullptr)
            why = tr("Select one light to change it: each of these has settings of its own");
        QAction *a = menu->addAction(modeText());
        a->setObjectName(QStringLiteral("ctxChangeType"));
        QObject::connect(a, &QAction::triggered, menu, [doc, fixtures, parent, changed]() {
            if (change(doc, fixtures, parent) && changed)
                changed();
        });
        FocusMenu::setAvailable(a, why, fixtures.size() == 1 ? tr("Which model and mode this light is, in this show")
                                                             : tr("Which model and mode these lights are, in this show"));
        ShowLevel::instance()->bind(a, QStringLiteral("fixtures.rules"));
    }
    {
        const QString path = FixtureManager::sharedDefinitionSourceFile(doc, fixtures);
        QAction *a = menu->addAction(definitionText());
        a->setObjectName(QStringLiteral("editFixtureDefinitionAction"));
        QObject::connect(a, &QAction::triggered, menu, [path, parent]() { AppUtil::launchFixtureEditor(path, parent); });
        FocusMenu::setAvailable(a, !blocked.isEmpty() ? blocked : !mixed.isEmpty() ? mixed
                                   : path.isEmpty() ? tr("This type has no file of its own to edit") : QString(),
                                tr("Opens the type's own file in the Fixture Editor: its channels, modes and heads, "
                                   "for every show on this computer that uses it"));
        ShowLevel::instance()->bind(a, QStringLiteral("fixtures.rules"));
    }

    /* ---- How it looks and is loaded: any mix ---- */
    menu->addSeparator();
    {
        // No DMX changes, so it is offered in Operate too.
        QMenu *look = menu->addMenu(tr("Plot Symbol"));
        look->setObjectName(QStringLiteral("stageLookMenu"));
        ShowLevel::instance()->bind(look->menuAction(), QStringLiteral("fixtures.rules"));
        FixtureManager::fillStageLookMenu(look, doc, fixtures);
    }
    // One fixture: where each of its heads is.
    if (fixtures.size() == 1 && LedLayoutDialog::canEdit(doc, fixtures.first()))
    {
        const quint32 fid = fixtures.first();
        QAction *a = menu->addAction(tr("LED Layout…"));
        a->setObjectName(QStringLiteral("ledLayoutAction"));
        QObject::connect(a, &QAction::triggered, menu, [doc, fid, parent]() { LedLayoutDialog::edit(doc, fid, parent); });
    }
    // Their own glass, as long as their gobo wheels are the same.
    const QList<quint32> gobos = GoboWheelsDialog::withGoboWheels(doc, fixtures);
    if (!gobos.isEmpty())
    {
        QAction *a = menu->addAction(tr("Gobo Wheels…"));
        a->setObjectName(QStringLiteral("ctxGoboWheels"));
        QObject::connect(a, &QAction::triggered, menu, [doc, gobos, parent, changed]() {
            GoboWheelsDialog dlg(doc, gobos, parent);
            if (dlg.exec() != QDialog::Accepted)
                return;
            // Every open rig view draws the new glass.
            for (QWidget *w : QApplication::allWidgets())
                if (StructureStudioView *sv = qobject_cast<StructureStudioView *>(w))
                    sv->update();
            if (changed)
                changed();
        });
        FocusMenu::setAvailable(a, GoboWheelsDialog::whyNot(doc, gobos),
                                tr("See and name the glass loaded in each gobo slot, or fit your own picture"));
    }
    {
        const quint32 fid = fixtures.first();
        QAction *a = menu->addAction(QIcon(":/fade.png"), tr("Channel Behaviour && Modifiers…"));
        a->setObjectName(QStringLiteral("ctxChannelBehaviour"));
        QObject::connect(a, &QAction::triggered, menu, [doc, fid, parent]() {
            ChannelsSelection cfg(doc, parent, ChannelsSelection::ConfigurationMode);
            cfg.expandFixture(fid);
            if (cfg.exec() == QDialog::Accepted)
                doc->setModified();
        });
        FocusMenu::setAvailable(a, blocked, tr("How each channel fades, and curves that remap a channel's values "
                                               "as they are sent"));
    }
    // Unit and channel numbers in plot order, and the patch.
    if (number && fixtures.size() > 1 && Monitor::instance() != nullptr)
    {
        QAction *a = menu->addAction(tr("Number…"));
        a->setObjectName(QStringLiteral("ctxNumber"));
        QObject::connect(a, &QAction::triggered, menu, [fixtures, parent, changed]() {
            if (Monitor *mon = Monitor::instance())
                if (mon->numberInPlotOrder(fixtures, parent) && changed)
                    changed();
        });
        FocusMenu::setAvailable(a, blocked, tr("Give them Unit # and Channel numbers in plot order -- stage right to "
                                               "left, upstage to down, or along a truss -- and patch them in that "
                                               "order if you like"));
    }
}

bool FixtureMenu::change(Doc *doc, const QList<quint32> &fixtures, QWidget *parent)
{
    if (doc == nullptr || fixtures.isEmpty())
        return false;
    if (fixtures.size() == 1)
        return FixtureManager::editDefinitionAndMode(parent, doc, fixtures.first());
    QLCFixtureDef *def = sharedDef(doc, fixtures);
    if (def == nullptr)
        return false;
    if (!ShowSettingsDialog::confirmPatchUnlock(doc, parent, tr("Change %n fixture(s)", "", int(fixtures.size()))))
        return false;

    /* Another mode of the same model, or another model with the same
       channels (dropInDefinitions()), which keeps each one's mode. */
    struct Choice { QString text; QLCFixtureMode *mode; QLCFixtureDef *def; };
    QList<Choice> choices;
    QSet<QString> now;
    for (quint32 fid : fixtures)
        if (const Fixture *f = doc->fixture(fid); f != nullptr && f->fixtureMode() != nullptr)
            now << f->fixtureMode()->name();
    int current = 0;
    QString refused;                            // why a mode is left out
    for (QLCFixtureMode *m : def->modes())
    {
        if (now.size() == 1 && now.contains(m->name()))
            current = int(choices.size());      // itself, never left out
        // Scenes keep channel numbers: a light one sets directly keeps its mode.
        if (std::any_of(fixtures.begin(), fixtures.end(), [doc, m, &refused](quint32 fid) {
                return doc->fixture(fid)->fixtureMode() != m && !doc->canChangeFixtureMode(fid, m, &refused); }))
            continue;
        choices << Choice { tr("Mode %1 (%n channel(s))", "", int(m->channels().size())).arg(m->name()), m, nullptr };
    }
    for (QLCFixtureDef *d : FixtureManager::dropInDefinitions(doc, fixtures))
        choices << Choice { tr("Type %1 (same channels)").arg(d->model()), nullptr, d };
    if (choices.isEmpty() || (choices.size() == 1 && now.size() == 1))
    {
        QMessageBox::information(parent, tr("Model and Mode"),
                                 refused.isEmpty() ? tr("%1 has one mode, and no other type here has the same channels.")
                                                         .arg(def->model())
                                                   : tr("These can't change together. %1").arg(refused));
        return false;
    }
    QStringList texts;
    for (const Choice &c : std::as_const(choices))
        texts << c.text;
    bool ok = false;
    const QString picked = QInputDialog::getItem(parent, tr("Model and Mode"),
                                                 tr("%n light(s), now %1:", "", int(fixtures.size())).arg(def->model())
                                                     + (refused.isEmpty() ? QString() : QStringLiteral("\n\n")
                                                        + tr("Some modes are left out. %1").arg(refused)),
                                                 texts, current, false, &ok);
    const int at = int(texts.indexOf(picked));
    if (!ok || at < 0)
        return false;
    const Choice choice = choices.at(at);
    if (choice.def != nullptr)
        return FixtureManager::changeDefinition(doc, fixtures, choice.def) > 0;

    QList<quint32> moved;
    QMap<quint32, QLCFixtureMode *> was;
    for (quint32 fid : fixtures)
        if (Fixture *f = doc->fixture(fid); f != nullptr && f->fixtureMode() != choice.mode)
        {
            was.insert(fid, f->fixtureMode());
            moved << fid;
        }
    if (moved.isEmpty())
        return false;
    /* More channels than before can land on the next light. Then they are
       addressed again in the Patch window, or nothing changes. */
    QList<Doc::FixturePatch> places;
    QHash<quint32, quint32> channels;
    for (quint32 fid : std::as_const(moved))
    {
        const Fixture *f = doc->fixture(fid);
        channels.insert(fid, quint32(choice.mode->channels().size()));
        if (f->isPatched())
            places << Doc::FixturePatch { fid, f->universe(), f->address() };
    }
    const bool fits = places.isEmpty() || doc->canPatchFixtures(places, nullptr, channels);
    // One undo step, their new addresses too.
    std::unique_ptr<RigEditSession> step;
    if (Monitor *mon = Monitor::instance())
        step.reset(new RigEditSession(mon));
    auto put = [doc, def](quint32 fid, QLCFixtureMode *mode) {
        Fixture *f = doc->fixture(fid);
        f->setFixtureDefinition(def, mode);
        f->setID(f->id());                      // tell everyone it changed
    };
    if (!fits)
        for (const Doc::FixturePatch &p : std::as_const(places))
            doc->unpatchFixture(p.fixtureId);
    for (quint32 fid : std::as_const(moved))
        put(fid, choice.mode);
    if (!fits)
    {
        QList<quint32> homeless;
        for (const Doc::FixturePatch &p : std::as_const(places))
            homeless << p.fixtureId;
        PatchInventoryDialog dlg(doc, homeless, parent);
        if (dlg.exec() != QDialog::Accepted)
        {
            for (auto it = was.constBegin(); it != was.constEnd(); ++it)
                put(it.key(), it.value());
            doc->patchFixtures(places);
            if (step)
                step->cancel();
            return false;
        }
    }
    doc->setModified();
    return true;
}

/****************************************************************************
 * Select ▸
 ****************************************************************************/

QString SelectMenu::title() { return tr("Select"); }

void SelectMenu::fillGroups(QMenu *menu, Doc *doc, const QList<quint32> &groups, const Select &select)
{
    menu->setToolTipsVisible(true);
    auto add = [menu, select](const QString &name, const QString &text, const QList<quint32> &ids, const QString &tip) {
        QAction *a = menu->addAction(QStringLiteral("%1 (%2)").arg(text).arg(ids.size()));
        a->setObjectName(name);
        QObject::connect(a, &QAction::triggered, menu, [select, ids]() { select(ids); });
        return qMakePair(a, tip);
    };
    const QList<quint32> similar = FixtureManager::similarGroups(doc, groups);
    const QPair<QAction *, QString> like = add(QStringLiteral("selectAllSimilar"), tr("All Similar Groups"), similar,
                                               tr("The groups in the same folder made of the same fixtures"));
    FocusMenu::setAvailable(like.first, similar.size() <= groups.size() ? tr("There is no other group like it") : QString(),
                            like.second);
    // The same lights in any folder and any layout, when that is more.
    QList<quint32> same;
    for (quint32 gid : groups)
        for (const FixtureGroup *g : CreateFixtureGroup::similarGroups(doc, doc->fixtureGroup(gid), false))
            if (!same.contains(g->id()))
                same << g->id();
    if (same.size() > similar.size())
    {
        const QPair<QAction *, QString> any = add(QStringLiteral("selectSameFixtures"), tr("All with the Same Fixtures"),
                                                  same, tr("In any folder, however they are laid out"));
        any.first->setToolTip(any.second);
    }
}

void SelectMenu::fill(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups,
                      const QList<quint32> &stages, const QList<quint32> &here, const Select &select,
                      MonitorGraphicsView *plot)
{
    if (menu == nullptr || doc == nullptr)
        return;
    menu->setToolTipsVisible(true);
    const MonitorProperties *props = doc->monitorProperties();
    QPointer<Doc> d(doc);
    auto choose = [d, select](const QList<quint32> &ids) {
        if (select)
            select(ids);
        else if (!d.isNull())
            d->setProgrammerSelection(ids);
    };
    auto add = [&](QMenu *in, const QString &name, const QString &text, QList<quint32> ids) {
        if (!here.isEmpty())
            ids.removeIf([&here](quint32 f) { return !here.contains(f); });
        QAction *a = in->addAction(QStringLiteral("%1 (%2)").arg(text).arg(ids.size()));
        a->setObjectName(name);
        QObject::connect(a, &QAction::triggered, menu, [choose, ids]() { choose(ids); });
        // Those are the ones selected: nothing to add.
        const bool same = QSet<quint32>(ids.begin(), ids.end()) == QSet<quint32>(fixtures.begin(), fixtures.end());
        FocusMenu::setAvailable(a, ids.isEmpty() ? tr("None of them can be selected here")
                                   : same ? (fixtures.size() == 1 ? tr("There is only this one")
                                                                  : tr("They are all selected")) : QString(),
                                QString());
    };

    // A group picked: the lights in it.
    if (!groups.isEmpty() || !stages.isEmpty())
    {
        QList<quint32> lights;
        for (quint32 gid : groups)
            if (const FixtureGroup *g = doc->fixtureGroup(gid))
                lights << g->fixtureList();
        for (quint32 gid : stages)
            lights << props->fixturesUnder(gid);
        const QSet<quint32> once(lights.begin(), lights.end());
        lights = once.values();
        std::sort(lights.begin(), lights.end());
        add(menu, QStringLiteral("selectItsFixtures"),
            groups.size() + stages.size() == 1 ? tr("All Its Fixtures") : tr("All Their Fixtures"), lights);
        return;
    }

    QList<quint32> all;
    for (const Fixture *f : doc->fixtures())
        all << f->id();
    add(menu, QStringLiteral("selectAllSimilar"), tr("All Similar"),
        FixtureManager::similarFixtures(doc, fixtures, all));
    menu->actions().last()->setToolTip(menu->actions().last()->isEnabled()
        ? tr("Every light of the same model and mode") : menu->actions().last()->toolTip());

    // All on what they are on, when that is one thing.
    if (plot != nullptr)
    {
        QString kind;
        quint32 on = 0;
        bool one = true;
        for (int i = 0; i < fixtures.size() && one; ++i)
        {
            QString k;
            quint32 id = 0;
            one = plot->featureOf(fixtures.at(i), &k, &id) && (i == 0 || (k == kind && id == on));
            kind = k;
            on = id;
        }
        if (one && !kind.isEmpty())
        {
            QList<quint32> there;
            for (quint32 f : std::as_const(all))
            {
                QString k;
                quint32 id = 0;
                if (plot->featureOf(f, &k, &id) && k == kind && id == on)
                    there << f;
            }
            add(menu, QStringLiteral("selectSameFeature"), tr("All on “%1”").arg(plot->featureName(fixtures.first())),
                there);
        }
    }

    // All in the groups every one of them is in.
    QList<FixtureGroup *> shared;
    for (FixtureGroup *g : doc->fixtureGroups())
    {
        const QList<quint32> has = g->fixtureList();
        if (std::all_of(fixtures.begin(), fixtures.end(), [&has](quint32 f) { return has.contains(f); }))
            shared << g;
    }
    if (shared.size() == 1)
    {
        const QList<quint32> in = shared.first()->fixtureList();
        add(menu, QStringLiteral("selectSameFixtureGroup"),
            tr("All in Fixture Group “%1”").arg(shared.first()->name()), in);
        // Its RGB bars and not its movers.
        const QList<quint32> like = FixtureManager::similarFixtures(doc, fixtures, in);
        if (like.size() < in.size())
            add(menu, QStringLiteral("selectSimilarInGroup"),
                tr("All Similar in “%1”").arg(shared.first()->name()), like);
    }
    else if (shared.size() > 1)
    {
        std::sort(shared.begin(), shared.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
            return QString::localeAwareCompare(a->name(), b->name()) < 0;
        });
        QMenu *in = menu->addMenu(tr("All in Fixture Group"));
        in->setObjectName(QStringLiteral("selectSameFixtureGroup"));
        in->setToolTipsVisible(true);
        for (const FixtureGroup *g : std::as_const(shared))
            add(in, QString(), g->name(), g->fixtureList());
    }
    quint32 stage = props->stageGroupOf(fixtures.value(0, Fixture::invalidId()));
    for (quint32 f : fixtures)
        if (props->stageGroupOf(f) != stage)
            stage = 0;
    // A truss's own is the truss, above.
    if (stage != 0 && props->hasGroup(stage) && props->group(stage).anchorKind.isEmpty())
        add(menu, QStringLiteral("selectSameStageGroup"), tr("All in Stage Group “%1”").arg(props->group(stage).name),
            props->fixturesUnder(stage));
}
