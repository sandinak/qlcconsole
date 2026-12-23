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

void GroupMenu::fill(QMenu *menu, Doc *doc, const Pick &pick, const Hooks &hooks, QWidget *parent,
                     MonitorGraphicsView *plot)
{
    if (menu == nullptr || doc == nullptr)
        return;
    menu->setToolTipsVisible(true);
    const std::function<void()> changed = hooks.changed;
    const QList<quint32> groups = pick.groups, fixtures = pick.fixtures;
    QList<quint32> lights = fixtures;
    for (quint32 gid : groups)
        if (const FixtureGroup *g = doc->fixtureGroup(gid))
            for (quint32 fid : g->fixtureList())
                if (!lights.contains(fid))
                    lights << fid;
    QList<Object> objects = pick.objects;
    if (objects.isEmpty())
        for (quint32 fid : lights)
            objects << qMakePair(QStringLiteral("fixture"), fid);
    // A running cue may be on the group: its lights would change under it.
    const QString operate = doc->mode() == Doc::Design ? QString()
                          : tr("Groups don't change in Operate: switch to Design");

    /* ---- A new one: to light together, to move together ---- */
    QAction *lit = nullptr;
    if (!fixtures.isEmpty() || groups.size() > 1)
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
        FocusMenu::setAvailable(lit, operate, tr("One name to light these by in any cue. Nothing moves, and each "
                                                 "stays where it is on the plot"));
    }
    QAction *made = nullptr;
    QString apart;
    QString blocked;
    if (plot != nullptr)
    {
        blocked = objects.isEmpty() ? tr("Select what to group first") : plot->groupingBlocked(objects);
        // A light in the inventory, or never placed: nothing to move yet.
        int placed = 0;
        for (const Object &o : objects)
        {
            bool found = false;
            plot->objectLayerId(o.first, o.second, &found);
            placed += found ? 1 : 0;
        }
        if (blocked.isEmpty() && placed < objects.size())
            blocked = placed > 0 ? tr("Only some of these are on the plot: place the rest in the Lighting Studio first")
                                 : tr("Not on the plot yet: place it in the Lighting Studio first");
        apart = plot->placesDiffer(objects);
        const bool onPlot = hooks.onPlot;
        const int count = int(objects.size());
        QPointer<MonitorGraphicsView> view(plot);
        made = menu->addAction(ItemIcons::stageGroupIcon(), newStageGroupText());
        made->setObjectName(QStringLiteral("plotNewGroup"));
        QObject::connect(made, &QAction::triggered, plot, [view, doc, objects, onPlot, count, changed]() {
            const quint32 gid = view.isNull() ? 0 : view->newGroupNow(objects);
            if (gid == 0)
                return;
            // Away from the plot nothing would show that it was made.
            if (!onPlot)
                GroupEdits::tell(tr("Made “%1” from %2 lights: they select and move together in the Lighting Studio")
                                     .arg(doc->monitorProperties()->group(gid).name).arg(count),
                                 [view]() { if (!view.isNull()) view->undoLastMove(); });
            if (changed)
                changed();
        });
        FocusMenu::setAvailable(made, blocked.isEmpty() ? apart : blocked,
                                tr("Put these in a Stage Group of their own: they select, move and lock together"));
    }
    if (hooks.onPlot && (lit != nullptr || made != nullptr))
        (lit != nullptr && (made == nullptr || !apart.isEmpty()) ? lit : made)
            ->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));

    /* ---- Into one there is ---- */
    menu->addSeparator();
    if (!lights.isEmpty())
    {
        QMenu *into = menu->addMenu(tr("Add to Fixture Group"));
        into->setObjectName(QStringLiteral("ctxAddToFixtureGroup"));
        into->setToolTipsVisible(true);
        fillFixtureGroups(into, doc, groups, [&](QAction *a, FixtureGroup *g) {
            a->setObjectName(QStringLiteral("ctxAddToGroup"));
            const quint32 gid = g->id();
            const QList<quint32> has = g->fixtureList();
            const bool allIn = std::all_of(lights.begin(), lights.end(),
                                           [&has](quint32 f) { return has.contains(f); });
            a->setCheckable(true);
            a->setChecked(allIn);
            // A group picked still goes in as a block; lights all there have nothing to add.
            FocusMenu::setAvailable(a, !operate.isEmpty() ? operate
                                       : allIn && groups.isEmpty() ? tr("Already in “%1”").arg(g->name()) : QString(),
                                    groups.isEmpty() ? tr("Add these to “%1”").arg(g->name())
                                                     : tr("Add these to “%1”, each group as a block").arg(g->name()));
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
    }
    if (plot != nullptr)
        fillStageAdd(menu, doc, plot, objects, blocked, changed);

    /* ---- Out of the one they are in ---- */
    QList<FixtureGroup *> holding;
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g != nullptr && !groups.contains(g->id())
            && std::any_of(fixtures.begin(), fixtures.end(), [g](quint32 f) { return g->fixtureList().contains(f); }))
            holding << g;
    menu->addSeparator();
    if (!holding.isEmpty())
    {
        auto takeOut = [doc, fixtures, changed, parent](quint32 gid) {
            if (!ContextMenus::removeFromFixtureGroup(doc, doc->fixtureGroup(gid), fixtures, parent))
                return;
            doc->setModified();
            if (changed)
                changed();
        };
        auto wire = [&](QAction *a, const FixtureGroup *g) {
            const quint32 gid = g->id();
            a->setData(gid);
            QObject::connect(a, &QAction::triggered, menu, [takeOut, gid]() { takeOut(gid); });
            FocusMenu::setAvailable(a, operate, tr("They stay in the show, and where they are on the plot"));
        };
        if (holding.size() == 1)
        {
            QAction *a = menu->addAction(tr("Remove from Fixture Group “%1”").arg(holding.first()->name()));
            a->setObjectName(QStringLiteral("ctxRemoveFromFixtureGroup"));
            wire(a, holding.first());
        }
        else
        {
            QMenu *from = menu->addMenu(tr("Remove from Fixture Group"));
            from->setObjectName(QStringLiteral("ctxRemoveFromFixtureGroup"));
            from->setToolTipsVisible(true);
            std::sort(holding.begin(), holding.end(), [](const FixtureGroup *a, const FixtureGroup *b) {
                return QString::localeAwareCompare(a->name(), b->name()) < 0;
            });
            for (const FixtureGroup *g : holding)
                wire(from->addAction(g->name()), g);
        }
    }
    if (plot != nullptr)
        fillStageOut(menu, doc, plot, objects, changed);

    /* ---- What a group made of others does ---- */
    if (groups.size() == 1 && fixtures.isEmpty())
        fillMadeOfGroups(menu, doc, groups.first(), operate, changed);

    /* ---- Lights with more than one kind of head: a group for each kind ---- */
    if (!lights.isEmpty() && (groups.isEmpty() || (groups.size() == 1 && fixtures.isEmpty()))
        && HeadTypesDialog::anyMixed(doc, lights))
    {
        menu->addSeparator();
        QAction *split = menu->addAction(ContextMenus::splitByHeadTypeText());
        split->setObjectName(QStringLiteral("ctxSplitByHeadType"));
        const quint32 gid = groups.isEmpty() ? FixtureGroup::invalidId() : groups.first();
        QObject::connect(split, &QAction::triggered, menu, [doc, gid, lights, parent, changed]() {
            const FixtureGroup *g = doc->fixtureGroup(gid);
            HeadTypesDialog dlg(doc, lights, g != nullptr ? g->name() : HeadTypesDialog::suggestName(doc, lights),
                                parent);
            if (dlg.exec() == QDialog::Accepted && changed)
                changed();
        });
        FocusMenu::setAvailable(split, operate, tr("A Fixture Group for each kind of head, such as the colour "
                                                   "row and the white row"));
    }
    // A section with nothing in it leaves no line behind.
    tidySeparators(menu);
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
                             const QString &blocked, const std::function<void()> &changed)
{
    const MonitorProperties *props = doc->monitorProperties();
    QMenu *into = menu->addMenu(tr("Add to Stage Group"));
    into->setObjectName(QStringLiteral("plotAddToStageGroup"));
    into->setToolTipsVisible(true);
    QPointer<MonitorGraphicsView> view(plot);
    const QList<quint32> stage = objects.isEmpty() ? QList<quint32>() : plot->groupsToAddTo(objects);
    for (quint32 gid : stage)
    {
        // Its place in Plot layers: "Band / Risers".
        QString label = props->group(gid).name;
        for (quint32 p = props->group(gid).parentGroupId, guard = 0; p != 0 && props->hasGroup(p) && guard < 64;
             p = props->group(p).parentGroupId, ++guard)
            label = props->group(p).name + QStringLiteral(" / ") + label;
        QAction *a = into->addAction(label);
        QObject::connect(a, &QAction::triggered, plot, [view, objects, gid, changed]() {
            if (!view.isNull() && view->addToGroup(objects, gid) > 0 && changed)
                changed();
        });
        a->setObjectName(QStringLiteral("plotAddToGroup"));
        a->setData(gid);
        const bool allIn = std::all_of(objects.begin(), objects.end(), [plot, gid](const Object &o) {
            return plot->filedGroupOf(o.first, o.second) == gid;
        });
        a->setCheckable(true);
        a->setChecked(allIn);
        const QString why = !blocked.isEmpty() ? blocked
                          : allIn ? tr("Already in “%1”").arg(props->group(gid).name)
                                  : plot->groupTargetBlocked(gid);
        FocusMenu::setAvailable(a, why, tr("Add these to “%1”").arg(props->group(gid).name));
    }
    if (stage.isEmpty())
        FocusMenu::setAvailable(into->menuAction(), !blocked.isEmpty() ? blocked
                                                    : tr("No Stage Groups on this layer yet"), QString());
}

/* The Stage Group they are in: arranged in the Studio, and out of it. */
void GroupMenu::fillStageOut(QMenu *menu, Doc *doc, MonitorGraphicsView *plot, const QList<Object> &objects,
                             const std::function<void()> &changed)
{
    const MonitorProperties *props = doc->monitorProperties();
    QList<Object> inGroup;
    QSet<quint32> from;
    for (const Object &o : objects)
        if (const quint32 g = plot->filedGroupOf(o.first, o.second))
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
    FocusMenu::setAvailable(rem, plot->groupingBlocked(inGroup),
                            tr("Take them out of the group they are in; they stay where they are"));
    if (one == 0)
        return;
    menu->addSeparator();
    QAction *edit = menu->addAction(tr("Edit “%1” in Studio…").arg(props->group(one).name));
    QObject::connect(edit, &QAction::triggered, plot, [view, one]() {
        if (!view.isNull())
            view->openStudioGroupForGroup(one);
    });
    edit->setObjectName(QStringLiteral("plotEditInStudio"));
    FocusMenu::setAvailable(edit, plot->groupTargetBlocked(one),
                            tr("Arrange its lights in the Top, Front and Side views, and turn it as one"));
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
        menu->addSeparator();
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
        menu->addSeparator();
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
 * Fixture Type ▸
 ****************************************************************************/

QString FixtureTypeMenu::title()       { return tr("Fixture Type"); }
QString FixtureTypeMenu::changeText()  { return tr("Change Type or Mode…"); }
QString FixtureTypeMenu::editText()    { return tr("Edit This Type for All Shows…"); }

/* The definitions @p fixtures have; a fixture with none counts as null. */
static QSet<QLCFixtureDef *> typesOf(const Doc *doc, const QList<quint32> &fixtures)
{
    QSet<QLCFixtureDef *> defs;
    for (quint32 fid : fixtures)
        if (const Fixture *f = doc->fixture(fid))
            defs << f->fixtureDef();
    return defs;
}

static bool isGenericType(const QLCFixtureDef *def)
{
    return def == nullptr || def->manufacturer() == KXMLFixtureGeneric;
}

void FixtureTypeMenu::fill(QMenu *menu, Doc *doc, const QList<quint32> &fixtures, const QString &blocked,
                           const std::function<void()> &changed, QWidget *parent)
{
    if (menu == nullptr || doc == nullptr || fixtures.isEmpty())
        return;
    menu->setToolTipsVisible(true);
    Fixture *first = doc->fixture(fixtures.first());
    if (first == nullptr)
        return;
    const QSet<QLCFixtureDef *> types = typesOf(doc, fixtures);
    const bool oneType = types.size() == 1;
    const QLCFixtureDef *def = oneType ? *types.constBegin() : nullptr;

    // What they are, first: the words below are about this.
    QString what = tr("%1 types selected").arg(types.size());
    if (oneType)
    {
        QSet<quint32> channels;
        for (quint32 fid : fixtures)
            if (const Fixture *f = doc->fixture(fid))
                channels << f->channels();
        const QString name = isGenericType(def) ? first->typeString()
                                                : def->manufacturer() + QLatin1Char(' ') + def->model();
        what = channels.size() == 1 ? tr("%1, %2 channels").arg(name).arg(first->channels())
                                    : tr("%1, in several modes").arg(name);
    }
    QAction *head = menu->addAction(what);
    head->setObjectName(QStringLiteral("fixtureTypeName"));
    head->setEnabled(false);
    menu->addSeparator();

    const QString mixed = oneType ? QString() : tr("These are %1 different types: select lights of one type")
                                                    .arg(types.size());
    {
        QString why = !blocked.isEmpty() ? blocked : mixed;
        if (why.isEmpty() && fixtures.size() > 1 && isGenericType(def))
            why = tr("Select one dimmer to change it");
        QAction *a = menu->addAction(changeText());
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
        QAction *a = menu->addAction(editText());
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
}

bool FixtureTypeMenu::change(Doc *doc, const QList<quint32> &fixtures, QWidget *parent)
{
    if (doc == nullptr || fixtures.isEmpty())
        return false;
    if (fixtures.size() == 1)
        return FixtureManager::editDefinitionAndMode(parent, doc, fixtures.first());
    const QSet<QLCFixtureDef *> types = typesOf(doc, fixtures);
    if (types.size() != 1 || isGenericType(*types.constBegin()))
        return false;
    QLCFixtureDef *def = *types.constBegin();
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
        QMessageBox::information(parent, tr("Change Type or Mode"),
                                 refused.isEmpty() ? tr("%1 has one mode, and no other type here has the same channels.")
                                                         .arg(def->model())
                                                   : tr("These can't change together. %1").arg(refused));
        return false;
    }
    QStringList texts;
    for (const Choice &c : std::as_const(choices))
        texts << c.text;
    bool ok = false;
    const QString picked = QInputDialog::getItem(parent, tr("Change Type or Mode"),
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
