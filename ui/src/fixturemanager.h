/*
  Q Light Controller
  fixturemanager.h

  Copyright (c) Heikki Junnila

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

#ifndef FIXTUREMANAGER_H
#define FIXTUREMANAGER_H

#include <QWidget>

#include "function.h"
#include "fixture.h"
#include "doc.h"

class QLCFixtureDefCache;
class FixtureGroupEditor;
class FixtureTreeWidget;
class QTreeWidgetItem;
class QTimer;
class QLineEdit;
class QLabel;
class QTextBrowser;
class QTreeWidget;
class QTabWidget;
class OutputMap;
class QSplitter;
class FirstSteps;
class QAction;
class QMenu;
class QToolBar;
class PowerDistributionWidget;
class UniverseUsageWidget;

/** @addtogroup ui_fixtures
 * @{
 */

#define KXMLQLCFixtureManager             QStringLiteral("FixtureManager")
#define KXMLQLCFixtureManagerSplitterSize QStringLiteral("SplitterSize")

class FixtureManager final : public QWidget
{
    Q_OBJECT
    friend class HelpShots;     // opens a group for the help's pictures
    Q_DISABLE_COPY(FixtureManager)

    /********************************************************************
     * Initialization
     ********************************************************************/
public:
    FixtureManager(QWidget* parent, Doc* doc);
    ~FixtureManager();

    /** Get the singleton instance */
    static FixtureManager* instance();

    /** The fixtures the tree's selection picks (Q201): fixture and head
     *  rows their fixture, a group row its members. */
    QList<quint32> pickedFixtures() const;
    /** Q201's near-miss chip over the tree (null until a pick needs it). */
    class SelectionHintChip *selectionHint() const { return m_selectionHint; }
private:
    class SelectionHintChip *m_selectionHint = nullptr;
public:

    /** Match the main window's icon/text display preference
     *  (workspace/tabLabelMode) — mirrors Monitor::applyToolbarLabelMode(). */
    void applyToolbarLabelMode();
    /** Classic QLC+ view (Q78): the stock QLC+ toolbar -- Add, Add RGB
     *  panel, Remove, Properties, Fade configuration | Group, Ungroup |
     *  Up, Down | Import, Export, Remap -- instead of the Add dropdown. */
    void setClassicToolbar(bool classic);

    /** Append the document-wide fixture actions (Import/Export/Remap/Fade
     *  Configuration) to @p menu — used by App to build its "Fixtures" menu
     *  bar entry. These aren't tied to any tree row, so they live in the
     *  menu bar rather than a right-click context menu or the toolbar. */
    void populateFixturesMenu(QMenu *menu);

    /*********************************************************************
     * Group tools -- shared with Build's Groups & fixtures list
     *********************************************************************/
public:
    /** What makes two fixtures "similar": the same definition (maker and
     *  model), mode and channel count. */
    static QString fixtureKind(const Fixture *fxi);

    /** Of @p pool, every fixture of the same kind (fixtureKind()) as one of
     *  @p like -- in @p pool's order. */
    static QList<quint32> similarFixtures(Doc *doc, const QList<quint32> &like,
                                          const QList<quint32> &pool);

    /** Every group similar to one of @p like: in the same folder, made of
     *  the same fixtures -- as many of each kind -- and as many heads (a
     *  truss's "DS1t", "DS2t"... tops alike; "DS1t RGB", the same fixtures'
     *  RGB heads only, not). The grid shape is not compared. */
    static QList<quint32> similarGroups(Doc *doc, const QList<quint32> &like);

    /** Every group folder in use, parents included, sorted. */
    static QStringList groupFolders(Doc *doc);

    /** The folder all of @p groupIds are in; empty when none or they differ. */
    static QString commonGroupFolder(Doc *doc, const QList<quint32> &groupIds);

    /** "Movers / Front /" typed loosely as a clean "Movers/Front". */
    static QString cleanFolderPath(const QString &path);

    /** File @p groupIds in folder @p path ("" = no folder). Returns how many
     *  moved; sets the Doc modified when any did. */
    static int moveGroupsToFolder(Doc *doc, const QList<quint32> &groupIds,
                                  const QString &path);

    /** Fill @p sub with Move to Folder's choices for @p groupIds: no folder,
     *  each folder in use (the one they are all in already disabled), and
     *  New Folder… (objectName "newGroupFolder"). */
    static void fillMoveToFolderMenu(QMenu *sub, Doc *doc, const QList<quint32> &groupIds);

    /** Carry out @p chosen if it is one of fillMoveToFolderMenu()'s actions
     *  (New Folder… asks for the name). True when it was. */
    static bool applyMoveToFolder(QWidget *parent, Doc *doc, const QList<quint32> &groupIds,
                                  QAction *chosen);

    /** Select every row similar to what is selected: fixtures of the same
     *  kind (inside a group, that group's; elsewhere, the rig's) and groups
     *  similar by similarGroups(). Returns how many rows are selected. */
    int selectAllSimilar();

    /** ⌘N here (and Edit ▸ New …): a fixture, as Add Fixture… does. */
    void newHere();
    /** What newHere() makes (empty: not now, in Operate). */
    QString newHereLabel() const;

    /** One step on the rig's history (⌘Z here or in the Lighting Studio,
     *  ⇧⌘Z does it again): @p fixtures and @p groups were just made -- a
     *  duplicate, a paste, a new group. The undo takes them away, the redo
     *  puts them back as they were, with the same ids. No Studio: none. */
    static void recordMade(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups,
                           const QList<quint32> &srcFixtures = QList<quint32>(),
                           const QList<quint32> &srcGroups = QList<quint32>());
    /** Draw the list again: fixtures or groups came or went in one go. */
    void refreshList();
    /** Select these rows (the first current) and scroll it into view only as
     *  far as needed; folders above them open, nothing else moves. */
    void revealRows(const QList<quint32> &fixtures, const QList<quint32> &groups);
    /** One step on the same history: group @p gid was just renamed from
     *  @p before. Nothing when its name is still @p before. */
    static void recordGroupRename(Doc *doc, quint32 gid, const QString &before);

private:
    /** The singleton FixtureManager instance */
    static FixtureManager* s_instance;

    /** The manager's own toolbar (add/remove/group/move/import/export/...) */
    QToolBar* m_toolbar;

private:
    /** The right-click on a WLED found on the network: Patch it. */
    void foundContextMenu(class QTreeWidgetItem *clicked);

protected:
    /** Looks for WLEDs on the network again as the tab opens. */
    void showEvent(QShowEvent *event) override;

public:
    /** A small list of where group @a groupId is used (a double-click on
     *  its Used count). Reading only: the places live in other tabs. */
    void showGroupUses(quint32 groupId);

    /********************************************************************
     * Doc signal handlers
     ********************************************************************/
public slots:
    /** Callback for Doc::fixtureRemoved() signals */
    void slotFixtureRemoved(quint32 id);

    /** Callback for Doc::channelsGroupRemoved() signals */
    void slotChannelsGroupRemoved(quint32 id);

    /** Callback that listens to mode change signals */
    void slotModeChanged(Doc::Mode mode);

    /** Callback that listens to fixture group removals */
    void slotFixtureGroupRemoved(quint32 id);

    /** Callback that listens to fixture group modifications */
    void slotFixtureGroupChanged(quint32 id);

    /** Callback that listens to workspace loading */
    void slotDocLoaded();

private:
    Doc* m_doc;

    /********************************************************************
     * Data view
     ********************************************************************/
public:
    /** Update the list of fixtures */
    void updateView();

    /** Update the list of channels group */
    void updateChannelsGroupView();

    /** Update icons on RDM view activation */
    void updateRDMView();

private:
    /** Open a fixture selector to add new fixtures */
    void addFixture();

    /** The right pane of an empty show: its first steps as buttons. */
    void showFirstSteps();
    /** The right pane of several rows, or of a folder: what is picked, and
     *  the steps the right-click menu has for it as buttons (Patch 8
     *  Fixtures…, Place on the Plot). */
    void showPicked();
    /** The fixtures and fixture groups @p rows stand for: the rows
     *  themselves, and what is in a folder. @p universes: how many universe
     *  rows are among them. */
    void pickedUnder(const QList<QTreeWidgetItem *> &rows, QList<quint32> *fixtureIds,
                     QList<quint32> *groupIds, int *universes) const;

    /** Stage a fixture in the inventory: no universe, no address. */
    void addToInventory();
    void addFixtureImpl(bool inventory, quint32 likeFixture = UINT_MAX,
                        const QString &manufacturer = QString());

    /** Release these fixtures' universe/address, sending them back to the inventory. */
    void returnToInventory(const QList<quint32> &fixtureIds);

    /** Open the Patch view for @p fixtureIds (empty = every staged fixture). */
    void patchInventory(const QList<quint32> &fixtureIds = QList<quint32>());
    /** Patch / re-address @p fixtureIds -- patched or not -- in the Patch
     *  dialog. With a valid @p universe they start packed into it, first free
     *  channels first (a drop onto that universe's row). */
    void patchOrReaddress(const QList<quint32> &fixtureIds,
                          quint32 universe = UINT_MAX);

    /** Open a channels selector to add new channels group */
    void addChannelsGroup();

    /** Remove a previously created fixture */
    void removeFixture();

    /** Delete a universe outright (only the last one can go -- see the
     *  implementation). Reached from the Universe row's context menu;
     *  renaming that same row is inline (Enter/F2/double-click) instead. */
    void deleteUniverse(quint32 universe);

    /** Universe rows selected in the fixtures list, in the order they were
     *  PICKED (a ctrl-click appends; a shift-click range appends in list
     *  order) -- the order "Patch N selected universes to…" puts them on a
     *  node's ports, as in the Connections tab. */
    QList<quint32> orderedSelectedUniverses();
    /** Bring m_universePickOrder in line with what is selected now. */
    void syncUniversePickOrder();

    /** Remove a previously created channels group */
    void removeChannelsGroup();

    /** Construct the list view and data view */
    void initDataView();

    /** Handle single fixture selection */
    void fixtureSelected(quint32 id);

    /** Handle fixture group selection */
    void fixtureGroupSelected(FixtureGroup* grp);

    /** Never leave the right pane collapsed after swapping its contents --
     *  an editor restored to 0 px wide looks like nothing happened. */
    void ensureRightPaneVisible();

    /** Copy the given fixtures (whole, all heads) and whole fixture groups
     *  (as sub-group blocks, preserving their relative layout) into $target,
     *  appending below whatever it already contains and growing the grid. */
    void copySelectionIntoGroup(FixtureGroup* target,
                                const QList<quint32>& fixtureIds,
                                const QList<quint32>& groupIds);

    /** Group ▸ Create Group(s) from Selection…: the fixtures and groups as
     *  one group (each group a block), or their heads as a group per head
     *  type, or a group per head type for each fixture, through
     *  CreateGroupsDialog. Returns the groups made (none when cancelled). */
    QList<FixtureGroup *> createGroupsFromSelection(const QList<quint32>& fixtureIds,
                                                    const QList<quint32>& groupIds,
                                                    const QString& folder = QString());

    /** The tree's selection: fixture rows (not head rows) and group rows,
     *  each once, in the order picked */
    void selectedFixturesAndGroups(QList<quint32> *fixtureIds, QList<quint32> *groupIds) const;
    /** createGroupsFromSelection() on the tree's selection, filed where it
     *  was made (the toolbar's group menu) */
    QList<FixtureGroup *> createGroupFromTreeSelection();

    /** Create the text browser for displaying information */
    void createInfo();

    /** Delete whichever widget currently occupies the right pane (info / group
     *  layout editor / power view) so a new one can take splitter index 1. */
    void clearRightPane();

    /** Show the power-distribution view in the right pane (creating it if the
     *  slot currently holds the info browser or a group editor). */
    void showPower();

    /** Show the given universe's address-usage grid in the right pane. */
    void showUniverseUsage(quint32 universe);

private slots:
    /** Callback for fixture list selection changes */
    void slotSelectionChanged();

    /** Callback for channels group selection changes */
    void slotChannelsGroupSelectionChanged();

    /** Callback for mouse double clicks */
    void slotDoubleClicked(QTreeWidgetItem* item);

    /** Callback for channels group mouse double clicks */
    void slotChannelsGroupDoubleClicked(QTreeWidgetItem*);

    /** Callback for tab selection changes */
    void slotTabChanged(int index = 0);

    /** Callback for fixture tree item expand/collapse */
    void slotFixtureItemExpanded();

    void slotDisplayFixtureInfo(QString &info);

    /** Filter the fixtures tree as the search box's text changes
     *  (FixtureTreeWidget::setTextFilter): a folder stays visible whenever
     *  something inside it matches. */
    void slotFixturesSearchChanged(const QString &text);

public:
    /** Select fixture @a id in the tree (the unsaved-changes list's jump). */
    bool selectFixture(quint32 id);

    /** ⌘D: a new fixture like each of @a fixtures, unpatched in the
     *  Inventory, and a copy of each of @a groups beside it. The new
     *  fixtures' IDs (selected in the tree). Design only. */
    QList<quint32> duplicate(const QList<quint32> &fixtures, const QList<quint32> &groups);
    void duplicateSelection();
    /** ⌘C / ⌘V: remember the selection, then duplicate it. */
    void copySelection();
    void pasteCopied();

private:
    /** The selected fixture rows and group rows. */
    void selectedRows(QList<quint32> &fixtures, QList<quint32> &groups) const;
    QList<quint32> m_copiedFixtures;
    QList<quint32> m_copiedGroups;

public:
    /** Select fixture group @a id in the tree, in whichever folder it is
     *  (a role's Edit..., the venue page). */
    void selectGroup(quint32 id);
private:

    /** Get a CSS style sheet & HTML header for fixture info */
    QString fixtureInfoStyleSheetHeader();

    /**
     * Get the fixture instance's status info for Fixture Manager
     *
     * @return A sort-of HTML-RTF-gibberish for Fixture Manager
     */
    QString fixtureInfo(const Fixture *fixture) const;

    /** Get a CSS style sheet & HTML header for channels group info */
    QString channelsGroupInfoStyleSheetHeader();

    /**
     * Get the channels group instance's status info for Fixture Manager
     *
     * @return A sort-of HTML-RTF-gibberish for Fixture Manager
     */
    QString channelsGroupInfo(const ChannelsGroup *channelsGroup) const;

private:
    /** Universe the fixture-list context menu was opened in, so "Add fixture"
     *  defaults to it. invalidUniverse() = no context (toolbar / empty space). */
    quint32 m_ctxUniverse;

    /** Patching a universe row's output: the Connections tab's questions
     *  and rules (shared, not copied). */
    class UniversePatcher *m_patcher = nullptr;
    /** Selected universe rows in the order they were clicked. */
    QList<quint32> m_universePickOrder;

    QSplitter* m_splitter;
    FixtureTreeWidget* m_fixtures_tree;
    QLineEdit* m_fixturesSearch;
    QTimer *m_usesTimer = nullptr;    //!< settles the Used counts after an edit
    bool m_usesStale = false;         //!< an edit came while hidden
    QLabel* m_fixturesNote = NULL;   //!< why a drop was refused, for a few seconds
    void sayFixturesNote(const QString &text);
    QTreeWidget* m_channel_groups_tree;
    QWidget* m_rdmManager;

    QTextBrowser* m_info;
    FixtureGroupEditor* m_groupEditor;
    quint32 m_groupEditorId; //!< id of the group m_groupEditor is editing
    int m_currentTabIndex;
    FirstSteps* m_firstSteps = nullptr; //!< rightmost pane: an empty show's first steps
    FirstSteps* m_picked = nullptr; //!< rightmost pane: several rows, or a folder: what they are, and the next steps
    PowerDistributionWidget* m_power; //!< rightmost pane: circuits + live load
    UniverseUsageWidget* m_universeUsage; //!< rightmost pane: per-universe address grid

    /********************************************************************
     * Menu & Toolbar & Actions
     ********************************************************************/
private:
    /** Construct actions for toolbar & context menu */
    void initActions();

    /** Update the contents of the group menu */
    void updateGroupMenu();

    /** Construct the toolbar */
    void initToolBar();

    /** Edit properties for the selected fixture */
    void editFixtureProperties();

public:
    /** A fixture's definition and mode (and name, connection, address) in the
     *  stock dialog -- reached from Fixture Properties' "Definition & Mode…"
     *  and the Fixture Manager's menu. True when something changed. */
    static bool editDefinitionAndMode(QWidget *parent, Doc *doc, quint32 fid);

    /** Definitions that can stand in for the one @p fids share (same
     *  manufacturer, another model): every mode they use is there by name,
     *  with the same channels in the same order -- only the heads or the
     *  details may differ ("LED Movinghead+Circle (2 heads)" for "LED
     *  Movinghead+Circle"). Empty when the fixtures' definitions differ. */
    static QList<QLCFixtureDef *> dropInDefinitions(Doc *doc, const QList<quint32> &fids);
    /** Put @p fids on @p def, each in its mode of the same name, keeping
     *  address, name and groups. Returns how many changed. */
    static int changeDefinition(Doc *doc, const QList<quint32> &fids, QLCFixtureDef *def);

    /** The .qxf every fixture of @p fids is defined by, when they all share
     *  one definition that has a file; empty otherwise. @p definitions, when
     *  given, gets how many distinct definitions they have. */
    static QString sharedDefinitionSourceFile(Doc *doc, const QList<quint32> &fids,
                                              int *definitions = NULL);

    /** Give @p fids the stage look @p look (Fixture::StageLook). Returns how
     *  many changed; marks the show modified when any did. */
    static int setStageLook(Doc *doc, const QList<quint32> &fids, int look);
    /** Add the "Stage look" choices for @p fids to @p menu: Auto (named for
     *  the first one's type), then the looks in their sections, the one they
     *  all share checked. Choosing one sets it on all of them (one Ctrl+Z
     *  step on the plot when the Monitor is open). */
    static void fillStageLookMenu(QMenu *menu, Doc *doc, const QList<quint32> &fids);

    /** Add the fixtures and groups of the Fixtures List @p fileName (a
     *  .qxfl, as Export fixtures writes) to @p doc. Returns how many came
     *  in, or -1 when the file isn't a readable Fixtures List, a damaged one
     *  too: nothing of it is taken. @p said gets why, or what was left out,
     *  in words; empty when all of it came in. Used by the Fixtures menu's
     *  Import fixtures and File ▸ Import. */
    static int importFixtureList(Doc *doc, const QString &fileName, QString *said = nullptr);

private:

    /** Edit properties for the selected channels group */
    void editChannelGroupProperties();

    QString createDialog(bool import);

private slots:
    void slotAddRGBPanel();
    void slotRemove();
    void slotProperties();
    void slotTestFixture();
    /** Test Fixture follows the selection each time: enabled for exactly one
     *  fixture row, else greyed with the reason (it used to keep the last
     *  fixture's state on a group row and do nothing when clicked). */
    void refreshTestAction();
    void slotLocateFixture();
    void slotResetFixture();
    void slotFadeConfig();
    void slotRemap();

public:
    /** Why Remap Fixtures… must not run on @p doc: it renumbers every light,
     *  and cues, focus calls and hazard spotters name lights by number.
     *  Empty: it may. */
    static QString remapRefusal(const Doc *doc);

private slots:
    void slotPatchList();
    void slotUnGroup();
    void slotGroupSelected(QAction* action);
    void slotMoveGroupUp();
    void slotMoveGroupDown();
    void slotImport();
    void slotExport();

    /** Callback for right mouse button clicks over a fixture item */
    void slotContextMenuRequested(const QPoint& pos);

    /** Callback for right mouse button clicks over a channel group item */
    void slotChannelGroupContextMenuRequested(const QPoint& pos);

    /** Move the dropped fixture groups into folder $destPath ("" = root). */
    void slotGroupsDroppedOnFolder(const QList<quint32>& groupIds, const QString& destPath);

    /** Rename a fixture-group folder and update all groups whose path starts
     *  with @p oldPath. */
    void slotGroupFolderRenamed(const QString& oldPath, const QString& newLeaf);

    /** Assign the dropped fixtures to a power circuit (dragged onto it in the
     *  Power section of the tree). */
    void slotFixturesDroppedOnCircuit(const QList<quint32>& fixtureIds, int sourceIdx, int circuitIdx);
    void slotFixturesDroppedOnUniverse(const QList<quint32>& fixtureIds, quint32 universe);

private:
    QAction* m_addAction;
    QAction* m_addInventoryAction;
    QAction* m_patchInventoryAction;
    QAction* m_addRGBAction;
    /** Toolbar-only container action for the "Add" dropdown button (Add
     *  Fixture.../Add RGB Panel...) — toggled visible/hidden per active tab
     *  in slotTabChanged(), separately from m_addAction/m_addRGBAction
     *  themselves, which stay usable from the fixture context menu on
     *  either state. */
    QAction* m_addFixtureButtonAction;
    /** The stock toolbar's buttons (Q78), shown only in Classic QLC+. */
    QList<QAction *> m_classicToolbarActions;
    /** "Add Channel Group..." — the Channel Groups tab's own creation
     *  action, split out from m_addAction so its toolbar label is never
     *  wrong (previously m_addAction did double duty, dispatching by tab in
     *  slotAdd() with only a tooltip hinting at the swap). */
    QAction* m_addChannelsGroupAction;
    QAction* m_removeAction;
    QAction* m_propertiesAction;
    QAction* m_testAction;
    /** Flash-to-identify and send-reset, reachable directly from the context
     *  menu instead of only via the "Test Fixture..." dialog's own buttons —
     *  same single-fixture gating as m_testAction (see slotModeChanged()). */
    QAction* m_locateAction;
    QAction* m_resetAction;
    QAction* m_fadeConfigAction;
    QAction* m_remapAction;
    QAction* m_patchListAction;
    QAction* m_groupAction;
    QAction* m_unGroupAction;
    QAction* m_newGroupAction;

    QAction* m_moveUpAction;
    QAction* m_moveDownAction;

    QAction* m_importAction;
    QAction* m_exportAction;
    QAction* m_expandAllAction;
    QAction* m_collapseAllAction;
    QMenu* m_groupMenu;
};

/** @} */

#endif
