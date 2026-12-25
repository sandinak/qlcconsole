/*
  Q Light Controller Plus
  fixturetreewidget.h

  Copyright (c) Massimo Callegari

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

#ifndef FIXTURETREEWIDGET_H
#define FIXTURETREEWIDGET_H

#include <QHash>

#include <QTreeWidget>
#include <QPersistentModelIndex>

#include "grouphead.h"
#include "fixturegroupusage.h"

class FixtureGroup;
class Fixture;
class Doc;

#define PROP_ID       Qt::UserRole
#define PROP_UNIVERSE Qt::UserRole + 1
#define PROP_GROUP    Qt::UserRole + 2
#define PROP_HEAD     Qt::UserRole + 3
#define PROP_CHANNEL  Qt::UserRole + 4
#define PROP_FOLDER   Qt::UserRole + 5  //!< group-folder path (string)
#define PROP_SOURCE   Qt::UserRole + 6  //!< power source index (int, into PowerDistribution::sources())
#define PROP_CIRCUIT  Qt::UserRole + 7  //!< power circuit index (int, within its source's circuits())
#define PROP_INVENTORY Qt::UserRole + 8 //!< marks the Inventory root (1) or one of its manufacturer/model folders (2)
#define PROP_INVENTORY_NAME Qt::UserRole + 9 //!< an Inventory folder's bare name, before its "(N)" count
#define PROP_CLASHES  Qt::UserRole + 10 //!< marks the "Address clashes" root
#define PROP_DUPLICATES Qt::UserRole + 11 //!< marks the "Duplicate names" root and its rows
#define PROP_LOOK     Qt::UserRole + 12 //!< a fixture row's stage look when its icon was set (int)
#define PROP_FOUND    Qt::UserRole + 13 //!< a WLED found on the network, not in the show: its key (WledDiscovery::keyOf()); the folder holds ""

class FixtureTreeWidget final : public QTreeWidget
{
    Q_OBJECT
public:

    FixtureTreeWidget(Doc* doc, quint32 flags, QWidget *parent = 0);

    /** A selection expressed in terms that survive a rebuild. */
    struct Selection
    {
        enum Kind { None, Group, Universe, Fixture };
        Kind   kind = None;
        quint32 id = 0;
    };
    Selection currentSelection() const;
    /** Re-select after a rebuild, without emitting -- callers own the state
     *  change that prompted the rebuild. */
    void restoreSelection(const Selection &sel);

    void updateTree();

    /** Scrolls @p item into view only as far as needed -- and all of its row,
     *  not the half Qt counts as shown at the bottom edge. */
    void scrollToRow(QTreeWidgetItem *item);

    /** Relabel the Inventory root and its folders with their fixture counts,
     *  dropping folders left empty. updateTree() does this after a rebuild; a
     *  caller that removes fixture rows in place calls it to catch up. */
    void refreshInventoryCounts();

    /** Rewrite every universe row's label -- its name and where it goes --
     *  in place, after its output patch changed, without a rebuild (which
     *  would lose the selection the patch was made from). */
    void updateUniverseLabels();

    /** Toggle whether each fixture row expands to show its individual heads
     *  as draggable children (see headDragMimeType()) -- off by default even
     *  when constructed without the ShowHeads flag baked in, and meant to be
     *  switched on/off at runtime (e.g. only while a Fixture Group editor
     *  that can consume per-head drops is actually open), since permanently
     *  expanding every fixture's heads would bury the tree for anything with
     *  a large head count (a 96-head pixel bar, say). Rebuilds the tree. */
    void setShowHeads(bool on);

    /** List the WLEDs found on the network and not in the show
     *  (WledDiscovery::notInShow()) in the Inventory, greyed, under "Found
     *  on the network": the Fixture Manager's tree, where they are patched.
     *  Rebuilds the tree. */
    void setShowFound(bool on);

    /** Get a QTreeWidgetItem whose fixture ID is $id */
    QTreeWidgetItem* fixtureItem(quint32 id) const;

    /** Show fixture @p id's current name, icon and DMX address on every row that stands
     *  for it (a fixture can be listed under its universe and in groups),
     *  and the icons of the groups it is in; the tree is built again, once
     *  and a moment later, when it belongs in another place in it. On
     *  Doc::fixtureChanged(). */
    void refreshFixtureName(quint32 id);

    /** The Used column of every group row again, from FixtureGroupUsage
     *  (GroupUses): in place, no rebuild, no loss of selection. */
    void refreshGroupUses();
    /** The Used column's index; -1 without GroupUses */
    int usesColumn() const { return m_usesColumn; }

    /** The Groups column (GroupCount), or -1; and its counts done again */
    int groupsColumn() const { return m_groupsColumn; }
    void refreshGroupCounts();
    /** Group row @a groupId's uses as a tooltip: by kind, the first ten
     *  names, then "and N more"; "Not used anywhere in the show" for none. */
    static QString usesToolTip(const QList<FixtureGroupUsage::Use> &uses);

    /** Every fixture and group row's icon again: what Auto fixtures are
     *  shown as changed (Doc::stageLooksChanged()). */
    void refreshStageLookIcons();

    /** Show only rows whose text (any column: name, manufacturer, model...)
     *  contains @p text, ignoring case; a folder stays shown -- and opens --
     *  while anything inside it matches. Empty shows everything. Returns how
     *  many fixture rows match. */
    int setTextFilter(const QString &text);

    /** Get a QTreeWidgetItem whose group ID is $id */
    QTreeWidgetItem* groupItem(quint32 id) const;

    /** Update a single fixture's data into a QTreeWidgetItem */
    void updateFixtureItem(QTreeWidgetItem* item, Fixture* fixture);

    /** Update a group's data to and under $item */
    void updateGroupItem(QTreeWidgetItem* item, const FixtureGroup* grp);

    /** Return the number of universes added to the tree during the last
     *  updateTree call */
    int universeCount();

    /** Return the number of fixtures added to the tree during the last
     *  updateTree call */
    int fixturesCount();

    /** Return the number of channels added to the tree during the last
     *  updateTree call */
    int channelsCount();

    /** MIME type used when dragging fixtures out of the tree (payload is a
     *  stream of fixture IDs). Matches the Programming tab's fixture MIME so
     *  drop targets can be shared. */
    static const char* fixtureDragMimeType();

    /** MIME type used when dragging fixture GROUPS within the tree (payload is
     *  a stream of group IDs). Used to drop groups onto folders. */
    static const char* groupDragMimeType();

    /** MIME type used when dragging individual fixture HEADS out of the tree
     *  (ShowHeads mode only) -- payload is a stream of (fixtureId, headIndex)
     *  quint32 pairs. Lets a drop target (the Fixture Group editor's grid)
     *  place just the dragged heads instead of a whole fixture's worth. */
    static const char* headDragMimeType();

signals:
    /** Emitted when one or more fixture groups are dropped onto a folder (or
     *  the root). $destPath is the target folder path ("" = root). */
    void groupsDroppedOnFolder(const QList<quint32>& groupIds, const QString& destPath);

    /** Emitted when the user commits an in-place rename of a group folder.
     *  @p oldPath  full old path ("Stage/Left")
     *  @p newName  new leaf name the user typed ("Right") */
    void groupFolderRenamed(const QString& oldPath, const QString& newName);

    /** Emitted when one or more fixtures are dropped onto a Power circuit (or a
     *  direct/wall-socket source) node. $sourceIdx/$circuitIdx index into
     *  Doc::powerDistribution()->sources(). Only emitted with ShowPower set. */
    void fixturesDroppedOnCircuit(const QList<quint32>& fixtureIds, int sourceIdx, int circuitIdx);

    /** Emitted when fixtures -- or fixture groups, standing for their
     *  fixtures -- are dropped onto a universe row (or onto a fixture listed
     *  under one). @p universe is zero-based. Only emitted with ShowGroups
     *  set, where the universe rows are. */
    void fixturesDroppedOnUniverse(const QList<quint32>& fixtureIds, quint32 universe);

protected:
    /** Provide fixture/group IDs for dragging onto drop targets (the group
     *  editor grid for fixtures, folders for groups). */
    QMimeData* mimeData(const QList<QTreeWidgetItem*> &items) const override
        { return buildMimeData(items); }
    QMimeData* mimeData(const QList<QTreeWidgetItem*> items) const
        { return buildMimeData(items); }
private:
    /** The universe a drop on @p target means: a universe row's own, or the
     *  one of the universe row a fixture is listed under. Invalid otherwise. */
    QVariant dropUniverse(QTreeWidgetItem *target) const;
    /** Fixture ids carried by a fixture or group drag. */
    QList<quint32> droppedFixtures(const QMimeData *mime) const;

private:
    QMimeData* buildMimeData(const QList<QTreeWidgetItem*> &items) const;

    /** Accept group drops onto folders/root; ignore everything else. */
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

protected slots:
    /** Disarm a row Return/F2 made editable once its editor closes, however
     *  it closed (Esc included), and restore its normal label. */
    void closeEditor(QWidget *editor, QAbstractItemDelegate::EndEditHint hint) override;

    void slotItemExpanded();
    void slotItemChanged(QTreeWidgetItem* item, int column);

private:
    /** Get/create the folder item for a "/"-separated fixture-group path
     *  (empty = root). Rebuilt each updateTree(). */
    QTreeWidgetItem* groupFolderItem(const QString& path);

private:
    Doc *m_doc;

    QHash<QString, QTreeWidgetItem*> m_groupFolders; //!< group folder nodes

    /** The row Return/F2 armed for an in-place rename (see closeEditor()). */
    QPersistentModelIndex m_armedIndex;

    // counters
    int m_universesCount;
    int m_fixturesCount;
    int m_channelsCount;

    /************************************************************************
     * Tree visualization flags
     ************************************************************************/
public:

    enum TreeFlags
    {
        UniverseNumber   = 1 << 0,
        AddressRange     = 1 << 1,
        ChannelType      = 1 << 2,
        HeadsNumber      = 1 << 3,
        Manufacturer     = 1 << 4,
        Model            = 1 << 5,
        ShowGroups       = 1 << 6,
        ShowHeads        = 1 << 7,
        ChannelSelection = 1 << 8,
        ShowPower        = 1 << 9,
        /** A "Behaves as" column (Fixture::Behaviour, board Q351) */
        BehavesAs        = 1 << 10,
        /** A "Used" column on each fixture group's row: how many places in
         *  the show use it (FixtureGroupUsage), the places in its tooltip */
        GroupUses        = 1 << 11,
        /** A "Groups" column on each fixture's row: how many groups it is in,
         *  of both kinds, their names in its tooltip */
        GroupCount       = 1 << 12
    };

    void setFlags(quint32 flags);

    quint32 flags();

private:
    int m_uniColumn;
    int m_addressColumn;
    int m_typeColumn;
    int m_headsColumn;
    int m_manufColumn;
    int m_modelColumn;
    int m_behavesColumn = -1;
    int m_usesColumn = -1;
    int m_groupsColumn = -1;
    /** The Behaves as column of fixture @p fixture's row (BehavesAs) */
    void updateBehavesColumn(QTreeWidgetItem *item, const Fixture *fixture);
    /** Universe and address as text: "025 - 030", "unpatched", a clash. */
    void updateAddressColumns(QTreeWidgetItem *item, const Fixture *fixture);
    bool m_rebuildQueued = false;
    /** The Used column of group row @a item (GroupUses) */
    void updateUsesColumn(QTreeWidgetItem *item, quint32 groupId);
    /** The column hidden while every fixture is a light, unparked (UX-23) */
    void updateBehavesColumnShown();
    bool m_showGroups;
    bool m_showFound = false;
    bool m_showHeads;
    bool m_channelSelection;
    bool m_showPower;

    /****************************************************************************
     * Disabled items
     ****************************************************************************/
public:
    /** Disable (==prevent selection of) a list of fixtures */
    void setDisabledFixtures(const QList <quint32>& disabled);

    /** Disable (==prevent selection of) a list of heads */
    void setDisabledHeads(const QList <GroupHead>& disabled);

private:
    QList <quint32> m_disabledFixtures;
    QList <GroupHead> m_disabledHeads;

    /************************************************************************
     * Selected items
     ************************************************************************/
public:
    /** List of selected fixtures */
    QList <quint32> selectedFixtures();

    /** Get a list of selected fixture heads (valid only with ShowHeads flag) */
    QList <GroupHead> selectedHeads();

protected:
    void updateSelections();

private:
    QList <quint32> m_selectedFixtures;
    QList <GroupHead> m_selectedHeads;

    /****************************************************************************
     * Channels selection
     ****************************************************************************/
public:
    /** Set the channels that need to be selected in the tree.
     *  $channels is an array of 0/1 values where 0 means deselected
     *  and 1 means selected.
     *  The array indices represent absolute channel addresses
     *  across universes
     */
    void setChannelsMask(QByteArray channels);

private:
    QByteArray m_channelsMask;
};

#endif // FIXTURETREEWIDGET_H
