/*
  Q Light Controller Plus
  monitorinventorypanel.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <QAbstractItemDelegate>
#include <QDataStream>
#include <QDrag>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QMap>
#include <QSet>

#include "monitorinventorypanel.h"
#include "scenery.h"
#include "monitorgraphicsview.h"
#include "monitorlayerspanel.h"
#include "monitorproperties.h"
#include "fixturegroup.h"
#include "contextmenus.h"
#include "groupedits.h"
#include "qlceventpos.h"
#include "qlcfixturedef.h"
#include "fixture.h"
#include "rigowner.h"
#include "doc.h"
#include "itemicons.h"
#include "treefold.h"

#define ROLE_FID   (Qt::UserRole)        // a fixture leaf
#define ROLE_MODEL (Qt::UserRole + 1)    // a model node
#define ROLE_PLACED (Qt::UserRole + 2)   // a light under a fixture group: on the plot already
#define ROLE_GROUP (Qt::UserRole + 3)    // a fixture group

// The Fixture Groups section's key among the folders that can be closed.
static const QLatin1String kGroupsKey("\x1fgroups");

InventoryTree::InventoryTree(QWidget *parent)
    : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::CopyAction);
    setDropIndicatorShown(true);
    setRootIsDecorated(true);
}

quint32 InventoryTree::groupUnder(QDropEvent *e) const
{
    if (!m_takesDrops || (e->source() != this && qobject_cast<LayersTreeWidget *>(e->source()) == nullptr))
        return FixtureGroup::invalidId();
    for (QTreeWidgetItem *it = itemAt(qlcEventPos(e)); it != nullptr; it = it->parent())
        if (it->data(0, ROLE_GROUP).isValid())
            return it->data(0, ROLE_GROUP).toUInt();
    return FixtureGroup::invalidId();
}

void InventoryTree::dragEnterEvent(QDragEnterEvent *e)
{
    // Taken in, then only over a group's row (dragMoveEvent).
    QTreeWidget::dragEnterEvent(e);
    e->setDropAction(Qt::CopyAction);
    e->accept();
}

void InventoryTree::dragMoveEvent(QDragMoveEvent *e)
{
    QTreeWidget::dragMoveEvent(e);      // scrolls at the edges, draws the line
    if (groupUnder(e) == FixtureGroup::invalidId())
    {
        e->ignore();
        return;
    }
    e->setDropAction(Qt::CopyAction);
    e->accept();
}

void InventoryTree::dropEvent(QDropEvent *e)
{
    // Never the base: it would move the rows about by itself.
    const quint32 gid = groupUnder(e);
    if (gid == FixtureGroup::invalidId())
    {
        e->ignore();
        return;
    }
    e->setDropAction(Qt::CopyAction);
    e->accept();
    emit droppedOnGroup(gid, e->source() == this);
}

static void collectFixtureIds(QTreeWidgetItem *node, QList<quint32> &ids)
{
    const int role = node->data(0, ROLE_FID).isValid() ? int(ROLE_FID) : int(ROLE_PLACED);
    if (node->data(0, role).isValid())
    {
        const quint32 fid = node->data(0, role).toUInt();
        if (!node->isHidden() && !ids.contains(fid))
            ids << fid;
        return;
    }
    for (int c = 0; c < node->childCount(); c++)
        collectFixtureIds(node->child(c), ids);
}

QList<quint32> InventoryTree::selectedFixtureIds() const
{
    // A manufacturer, model or group row stands for every fixture beneath it.
    QList<quint32> ids;
    foreach (QTreeWidgetItem *it, selectedItems())
        collectFixtureIds(it, ids);
    return ids;
}

QMimeData *InventoryTree::fixtureMime(const QList<quint32> &ids)
{
    QByteArray data;
    QDataStream s(&data, QIODevice::WriteOnly);
    foreach (quint32 fid, ids)
        s << fid;

    QMimeData *mime = new QMimeData;
    mime->setData(QStringLiteral("application/x-qlc-fid"), data);
    return mime;
}

void InventoryTree::startDrag(Qt::DropActions supportedActions)
{
    const QList<quint32> ids = selectedFixtureIds();
    if (ids.isEmpty())
        return;

    QDrag *drag = new QDrag(this);
    drag->setMimeData(fixtureMime(ids));
    drag->exec(supportedActions, Qt::CopyAction);
}

MonitorInventoryPanel::MonitorInventoryPanel(Doc *doc, MonitorGraphicsView *view, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_view(view)
{
    if (m_view != nullptr)
        m_view->addUndoKeys(this);      // the keys stay here after a drag from it
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);

    QHBoxLayout *head = new QHBoxLayout;
    QLabel *title = new QLabel(tr("<b>Inventory</b>"), this);
    head->addWidget(title);
    head->addStretch();
    QToolButton *close = new QToolButton(this);
    close->setText(QString::fromUtf8("\xC3\x97"));
    close->setAutoRaise(true);
    close->setToolTip(tr("Hide the inventory"));
    head->addWidget(close);
    root->addLayout(head);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Filter"));
    m_filter->setClearButtonEnabled(true);
    root->addWidget(m_filter);

    m_tree = new InventoryTree(this);
    root->addWidget(m_tree, 1);
    head->insertWidget(1, new TreeFoldButtons(m_tree, this));     // as on Plot layers

    m_count = new QLabel(this);
    m_count->setWordWrap(true);
    root->addWidget(m_count);

    QPushButton *add = new QPushButton(tr("Add to Inventory…"), this);
    root->addWidget(add);

    connect(close, &QToolButton::clicked, this, &MonitorInventoryPanel::closeRequested);
    connect(add, &QPushButton::clicked, this, &MonitorInventoryPanel::addRequested);
    connect(m_filter, &QLineEdit::textChanged, this, [this]() { reload(); });
    connect(m_tree->itemDelegate(), &QAbstractItemDelegate::closeEditor, this, [this]() {
        if (m_reloadAfterEdit)
        {
            m_reloadAfterEdit = false;
            queueReload();
        }
    });
    connect(m_tree, &InventoryTree::droppedOnGroup, this, &MonitorInventoryPanel::dropOnGroup);
    /* A fixture group, or a light of one, picked here is picked on the plot. A
       fixture that waits is not there: it only lets go of what this picked. */
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this]() {
        if (m_reloading || m_view == NULL)
            return;
        QList<QPair<QString, quint32> > lights;
        foreach (QTreeWidgetItem *it, m_tree->selectedItems())
        {
            QList<quint32> ids;
            if (it->data(0, ROLE_PLACED).isValid())
                ids << it->data(0, ROLE_PLACED).toUInt();
            else if (it->data(0, ROLE_GROUP).isValid())
                for (int c = 0; c < it->childCount(); c++)
                    ids << it->child(c)->data(0, ROLE_PLACED).toUInt();
            foreach (quint32 fid, ids)
                if (!lights.contains(qMakePair(QStringLiteral("fixture"), fid)))
                    lights << qMakePair(QStringLiteral("fixture"), fid);
        }
        if (lights.isEmpty() && !m_pickedOnPlot)
            return;
        m_pickedOnPlot = !lights.isEmpty();
        m_picking = true;
        m_view->selectMapItems(lights);
        m_picking = false;
    });
    // Something else picked on the plot: these rows are not what is picked now.
    if (m_view != NULL)
        connect(m_view, &MonitorGraphicsView::mapSelectionChanged, this, [this]() {
            if (m_picking || !m_pickedOnPlot)
                return;
            m_pickedOnPlot = false;
            m_reloading = true;
            foreach (QTreeWidgetItem *it, m_tree->selectedItems())
                if (it->data(0, ROLE_PLACED).isValid() || it->data(0, ROLE_GROUP).isValid())
                    it->setSelected(false);
            m_reloading = false;
        });
    // Double-click, as in Plot layers: a group's head layout, a light's properties.
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *it, int) {
        if (it->data(0, ROLE_GROUP).isValid())
            emit editFixtureGroupRequested(it->data(0, ROLE_GROUP).toUInt());
        else if (it->data(0, ROLE_PLACED).isValid() && m_view != NULL)
            m_view->requestEditItem(QStringLiteral("fixture"), it->data(0, ROLE_PLACED).toUInt());
    });
    // A group's name typed over in place.
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *it, int) {
        if (m_reloading || !it->data(0, ROLE_GROUP).isValid())
            return;
        FixtureGroup *fg = m_doc->fixtureGroup(it->data(0, ROLE_GROUP).toUInt());
        const QString name = it->text(0).trimmed();
        if (fg != NULL && !name.isEmpty() && fg->name() != name)
        {
            fg->setName(name);
            m_doc->setModified();
        }
        queueReload();      // not now: the edited row is still in use
    });
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu(this);
        buildContextMenu(&menu, m_tree->itemAt(pos));
        if (!menu.isEmpty())
            menu.exec(m_tree->viewport()->mapToGlobal(pos));
    });

    /* Keep the panel true to the show: fixtures come and go, get patched,
       land on the plot from elsewhere, change their look or output rules;
       Auto fixtures shown as their closest look, or not: their icons. */
    if (m_doc != NULL)
    {
        connect(m_doc, &Doc::fixtureAdded, this, [this](quint32) { showChanged(); });
        connect(m_doc, &Doc::fixtureRemoved, this, [this](quint32) { showChanged(); });
        connect(m_doc, &Doc::fixtureChanged, this, [this](quint32) { showChanged(); });
        connect(m_doc, &Doc::stageLooksChanged, this, [this]() { reload(); });
        connect(m_doc, &Doc::fixtureGroupAdded, this, [this](quint32) { queueReload(); });
        connect(m_doc, &Doc::fixtureGroupRemoved, this, [this](quint32) { queueReload(); });
        connect(m_doc, &Doc::fixtureGroupChanged, this, [this](quint32) { queueReload(); });
        connect(m_doc, &Doc::modeChanged, this, &MonitorInventoryPanel::updateEditable);
        // Once a show is read: reload() skips while it is (see there).
        connect(m_doc, &Doc::loaded, this, [this]() { reload(); });
    }
    /* And to the plot, whoever put a light on it or took one off. Opening a
       show and undo empty the plot and fill it again: a list made in between
       named every placed light as waiting, and stayed that way. */
    if (m_view != NULL)
        connect(m_view, &MonitorGraphicsView::plottedFixturesChanged, this, &MonitorInventoryPanel::queueReload);

    updateEditable();       // and builds the list
}

void MonitorInventoryPanel::updateEditable()
{
    m_editable = m_doc == NULL || m_doc->mode() == Doc::Design;
    m_tree->setTakesDrops(m_editable);
    m_tree->setEditTriggers(m_editable ? QAbstractItemView::EditKeyPressed
                                       : QAbstractItemView::NoEditTriggers);
    reload();
}

void MonitorInventoryPanel::setLayersPanel(MonitorLayersPanel *layers)
{
    m_layers = layers;
    /* It rebuilds on every small thing; this only when the groups it lists
       are others, so when one goes across layers or comes back onto one. */
    connect(layers, &MonitorLayersPanel::reloaded, this, [this]() {
        if (m_layers != NULL && m_layers->listedFixtureGroups() != m_layersListed)
            queueReload();
    });
    connect(layers, &MonitorLayersPanel::searchChanged, this, &MonitorInventoryPanel::answerSearch);
    connect(layers, &MonitorLayersPanel::inventoryGroupsPicked, this, &MonitorInventoryPanel::selectGroups);
    reload();
}

void MonitorInventoryPanel::answerSearch()
{
    if (m_layers != NULL)
        m_layers->setInventoryMatches(matches(m_layers->searchText()));
}

void MonitorInventoryPanel::setFilter(const QString &text)
{
    m_filter->setText(text);
}

bool MonitorInventoryPanel::isWaiting(const Fixture *fx, const QSet<quint32> &onPlot) const
{
    // A curtain is on the plot as its drape, not as a fixture to place.
    return fx != NULL && !onPlot.contains(fx->id()) && !Scenery::isCurtainFixture(fx);
}

QStringList MonitorInventoryPanel::matches(const QString &text) const
{
    QStringList names;
    if (text.isEmpty() || m_view == NULL)
        return names;
    const QList<quint32> drawn = m_view->fixturesID();
    const QSet<quint32> onPlot(drawn.begin(), drawn.end());
    foreach (Fixture *fx, m_doc->fixtures())
        if (isWaiting(fx, onPlot) && fx->name().contains(text, Qt::CaseInsensitive))
            names << fx->name();
    names.sort(Qt::CaseInsensitive);
    foreach (FixtureGroup *fg, groupsAcrossLayers())
        if (fg->name().contains(text, Qt::CaseInsensitive))
            names << fg->name();
    return names;
}

QList<FixtureGroup *> MonitorInventoryPanel::groupsAcrossLayers() const
{
    QList<FixtureGroup *> out;
    if (m_layers == NULL)
        return out;
    const QSet<quint32> listed = m_layers->listedFixtureGroups();
    const QList<quint32> ids = m_doc->monitorProperties()->fixtureItemsID();
    const QSet<quint32> placed(ids.begin(), ids.end());
    foreach (FixtureGroup *fg, m_doc->fixtureGroups())
    {
        if (fg == NULL || listed.contains(fg->id()))
            continue;
        foreach (quint32 fid, fg->fixtureList())
            if (placed.contains(fid))
            {
                out << fg;
                break;
            }
    }
    std::sort(out.begin(), out.end(), [](FixtureGroup *a, FixtureGroup *b) {
        return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
    });
    return out;
}

void MonitorInventoryPanel::addGroups(const QString &needle, const QSet<QString> &open)
{
    const MonitorProperties *props = m_doc->monitorProperties();
    const QList<quint32> ids = props->fixtureItemsID();
    const QSet<quint32> placed(ids.begin(), ids.end());
    QTreeWidgetItem *section = NULL;
    foreach (FixtureGroup *fg, groupsAcrossLayers())
    {
        QList<Fixture *> lights;
        QStringList layers;
        if (!needle.isEmpty() && !fg->name().contains(needle, Qt::CaseInsensitive))
            continue;
        foreach (quint32 fid, fg->fixtureList())
        {
            Fixture *fx = m_doc->fixture(fid);
            if (fx == NULL || !placed.contains(fid))
                continue;
            lights << fx;
            const QString layer = props->layer(props->fixtureLayer(fid)).name;
            if (!layers.contains(layer))
                layers << layer;
        }
        if (section == NULL)
        {
            section = new QTreeWidgetItem(m_tree);
            section->setData(0, ROLE_MODEL, QString(kGroupsKey));
            section->setFlags(Qt::ItemIsEnabled);
            section->setToolTip(0, tr("Fixture groups with lights on more than one layer. "
                                      "The others are in Plot layers, under what holds their lights."));
        }
        QTreeWidgetItem *row = new QTreeWidgetItem(section);
        row->setText(0, fg->name());
        row->setIcon(0, ItemIcons::groupIcon(m_doc, fg));
        row->setData(0, ROLE_GROUP, fg->id());
        row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled
                      | (m_editable ? Qt::ItemIsDragEnabled | Qt::ItemIsEditable : Qt::NoItemFlags));
        row->setToolTip(0, tr("%n light(s) on the plot, on %1", "", int(lights.size()))
                               .arg(layers.join(QStringLiteral(", "))));
        foreach (Fixture *fx, lights)
        {
            QTreeWidgetItem *leaf = new QTreeWidgetItem(row);
            leaf->setText(0, fx->name());
            leaf->setIcon(0, ItemIcons::fixtureIcon(fx));
            leaf->setData(0, ROLE_PLACED, fx->id());
            leaf->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable
                           | (m_editable ? Qt::ItemIsDragEnabled : Qt::NoItemFlags));
        }
        row->setExpanded(open.contains(QString::number(fg->id())));
    }
    if (section != NULL)
        section->setText(0, tr("Fixture Groups (%1)").arg(section->childCount()));
}

void MonitorInventoryPanel::selectGroups(const QList<quint32> &ids)
{
    m_reloading = true;     // the plot is told by whoever asked
    m_tree->clearSelection();
    for (QTreeWidgetItemIterator it(m_tree); *it != NULL; ++it)
        if ((*it)->data(0, ROLE_GROUP).isValid() && ids.contains((*it)->data(0, ROLE_GROUP).toUInt()))
        {
            (*it)->parent()->setExpanded(true);
            (*it)->setSelected(true);
        }
    m_reloading = false;
    m_pickedOnPlot = !ids.isEmpty();
}

void MonitorInventoryPanel::dropOnGroup(quint32 groupId, bool fromHere)
{
    const QList<quint32> fids = fromHere ? m_tree->selectedFixtureIds()
                                         : (m_layers != NULL ? m_layers->selectedFixtureIds() : QList<quint32>());
    // Not now: the rows are rebuilt, and the drag still holds them.
    QTimer::singleShot(0, this, [this, groupId, fids]() {
        FixtureGroup *fg = m_doc->fixtureGroup(groupId);
        if (fg == NULL || fids.isEmpty())
            return;
        const GroupEdits::Adding adding(m_doc, groupId);
        foreach (quint32 fid, fids)
            fg->assignFixture(fid);
        m_doc->setModified();
        if (m_layers != NULL)
            m_layers->reload();
        reload();
        adding.said();
    });
}

void MonitorInventoryPanel::buildContextMenu(QMenu *menu, QTreeWidgetItem *item)
{
    if (item == NULL || m_view == NULL || m_layers == NULL)
        return;
    QList<quint32> groups, lights;
    foreach (QTreeWidgetItem *it, m_tree->selectedItems())
    {
        if (it->data(0, ROLE_GROUP).isValid())
            groups << it->data(0, ROLE_GROUP).toUInt();
        else if (it->data(0, ROLE_PLACED).isValid() && !lights.contains(it->data(0, ROLE_PLACED).toUInt()))
            lights << it->data(0, ROLE_PLACED).toUInt();
    }
    if (item->data(0, ROLE_GROUP).isValid())
    {
        const quint32 gid = item->data(0, ROLE_GROUP).toUInt();
        QList<QPair<QString, quint32> > objects;
        for (int c = 0; c < item->childCount(); c++)
            objects << qMakePair(QStringLiteral("fixture"), item->child(c)->data(0, ROLE_PLACED).toUInt());
        // Right-clicked outside the selection: that row alone.
        if (!groups.contains(gid))
        {
            groups = { gid };
            lights.clear();
        }
        ContextMenus::RigPlace place = m_layers->listPlace(lights);
        place.renameInPlace = [this, item](quint32) { m_tree->editItem(item, 0); };
        m_layers->fillFixtureGroupMenu(menu, gid, groups, lights,
                                       item->isSelected() ? m_view->selectedMapObjects() : objects, place);
    }
    else if (item->data(0, ROLE_PLACED).isValid())
    {
        MonitorGraphicsView::MenuPlace place;
        place.inList = true;
        place.selection = m_view->selectedMapObjects();
        place.fixtureGroups = groups;
        place.looseFixtures = lights;
        m_view->buildItemMenu(menu, QStringLiteral("fixture"), item->data(0, ROLE_PLACED).toUInt(), place);
    }
}

void MonitorInventoryPanel::showChanged()
{
    /* Many at once (999 lights added): the list is made for the first and
       once more for all the rest. */
    if (m_justReloaded)
    {
        queueReload();
        return;
    }
    reload();
    m_justReloaded = true;
    QTimer::singleShot(0, this, [this]() { m_justReloaded = false; });
}

void MonitorInventoryPanel::queueReload()
{
    if (m_reloadQueued)
        return;
    m_reloadQueued = true;
    QTimer::singleShot(0, this, [this]() {
        m_reloadQueued = false;
        reload();
    });
}

void MonitorInventoryPanel::reload()
{
    /* A show being read adds its fixtures one by one: rebuilding the list
       for each was O(n^2) (2,800 fixtures: minutes, never finished on
       Windows). Doc::loaded rebuilds it once. */
    if (m_doc != NULL && m_doc->loadStatus() == Doc::Loading)
        return;

    // Nor while a name is typed in: the row would go from under the editor.
    if (m_tree->isEditing())
    {
        m_reloadAfterEdit = true;
        return;
    }

    const QString needle = m_filter->text().trimmed();
    const QList<quint32> drawn = m_view != NULL ? m_view->fixturesID() : QList<quint32>();
    const QSet<quint32> onPlot(drawn.begin(), drawn.end());
    m_layersListed = m_layers != NULL ? m_layers->listedFixtureGroups() : QSet<quint32>();

    // Remember which folders were collapsed so a reload does not re-open them.
    QSet<QString> collapsed;
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *m = m_tree->topLevelItem(i);
        if (!m->isExpanded())
            collapsed.insert(m->data(0, ROLE_MODEL).toString());
        for (int d = 0; d < m->childCount(); d++)
            if (!m->child(d)->isExpanded())
                collapsed.insert(m->child(d)->data(0, ROLE_MODEL).toString());
    }

    // And the groups that were open, and what was picked.
    QSet<QString> openGroups, picked;
    auto rowKey = [](const QTreeWidgetItem *row) -> QString {
        for (int role : { int(ROLE_FID), int(ROLE_PLACED), int(ROLE_GROUP) })
            if (row->data(0, role).isValid())
                return QStringLiteral("%1:%2:%3").arg(role).arg(row->data(0, role).toUInt())
                    .arg(role == int(ROLE_PLACED) ? row->parent()->data(0, ROLE_GROUP).toUInt() : 0);
        return QString();
    };
    for (QTreeWidgetItemIterator it(m_tree); *it != NULL; ++it)
    {
        if ((*it)->data(0, ROLE_GROUP).isValid() && (*it)->isExpanded())
            openGroups.insert(QString::number((*it)->data(0, ROLE_GROUP).toUInt()));
        if ((*it)->isSelected() && !rowKey(*it).isEmpty())
            picked.insert(rowKey(*it));
    }

    m_reloading = true;
    m_tree->clear();

    // manufacturer -> model -> fixtures, all sorted.
    QMap<QString, QMap<QString, QList<Fixture *> > > byManuf;
    int total = 0, network = 0;
    foreach (Fixture *fx, m_doc->fixtures())
    {
        if (!isWaiting(fx, onPlot))
            continue;
        total++;
        if (fx->connection() == Fixture::Network)
            network++;
        const QString manuf = fx->groupingManufacturer();
        const QString model = fx->groupingModel();
        if (!needle.isEmpty()
            && !fx->name().contains(needle, Qt::CaseInsensitive)
            && !manuf.contains(needle, Qt::CaseInsensitive)
            && !model.contains(needle, Qt::CaseInsensitive))
            continue;
        byManuf[manuf][model].append(fx);
    }

    QMapIterator<QString, QMap<QString, QList<Fixture *> > > mit(byManuf);
    while (mit.hasNext())
    {
        mit.next();
        int manufCount = 0;
        foreach (const QList<Fixture *> &l, mit.value())
            manufCount += l.size();

        QTreeWidgetItem *mNode = new QTreeWidgetItem(m_tree);
        mNode->setText(0, QStringLiteral("%1 (%2)").arg(mit.key()).arg(manufCount));
        mNode->setData(0, ROLE_MODEL, mit.key());
        mNode->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);

        QMapIterator<QString, QList<Fixture *> > dit(mit.value());
        while (dit.hasNext())
        {
            dit.next();
            QList<Fixture *> fxs = dit.value();
            std::sort(fxs.begin(), fxs.end(), [](Fixture *a, Fixture *b) {
                return a->name().compare(b->name(), Qt::CaseInsensitive) < 0;
            });

            const QString key = mit.key() + QLatin1Char('\x1f') + dit.key();
            QTreeWidgetItem *dNode = new QTreeWidgetItem(mNode);
            dNode->setText(0, QStringLiteral("%1 (%2)").arg(dit.key()).arg(fxs.size()));
            dNode->setData(0, ROLE_MODEL, key);
            dNode->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);

            foreach (Fixture *fx, fxs)
            {
                QTreeWidgetItem *leaf = new QTreeWidgetItem(dNode);
                QString label = fx->connection() == Fixture::Network
                                ? tr("%1  [network]").arg(fx->name()) : fx->name();
                // Its owner when it is not the tour's (docs/design/VENUES.md): "[House]".
                const RigOwner::Owner owner = RigOwner::effective(m_doc, fx->id());
                if (owner != RigOwner::Tour)
                    label += QStringLiteral("  [%1]").arg(RigOwner::displayName(owner));
                leaf->setText(0, label);
                leaf->setIcon(0, ItemIcons::fixtureIcon(fx));
                leaf->setData(0, ROLE_FID, fx->id());
                leaf->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
                leaf->setToolTip(0, tr("Drag onto the plot -- onto a truss, riser or tower to mount it"));
            }
            dNode->setExpanded(!collapsed.contains(key));
        }
        mNode->setExpanded(!collapsed.contains(mit.key()));
    }

    addGroups(needle, openGroups);
    for (int i = 0; i < m_tree->topLevelItemCount(); i++)
        if (m_tree->topLevelItem(i)->data(0, ROLE_MODEL).toString() == kGroupsKey)
            m_tree->topLevelItem(i)->setExpanded(!collapsed.contains(QString(kGroupsKey)));
    if (!picked.isEmpty())
        for (QTreeWidgetItemIterator it(m_tree); *it != NULL; ++it)
            if (picked.contains(rowKey(*it)))
                (*it)->setSelected(true);
    m_reloading = false;
    answerSearch();

    if (total == 0)
        m_count->setText(tr("Nothing waiting. Fixtures that are not on the plot yet, staged or patched, "
                            "appear here until they are placed."));
    else
        m_count->setText(tr("%1 waiting to be placed (%2 network).").arg(total).arg(network));
    emit waitingChanged(total);
}
