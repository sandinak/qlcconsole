/*
  Q Light Controller
  fixturemanager.cpp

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

#include <QHBoxLayout>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QTreeWidgetItem>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QLabel>
#include <QFont>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QScrollArea>
#include <QMessageBox>
#include <QToolButton>
#include <QFileDialog>
#include <QTabWidget>
#include <QSplitter>
#include <QToolBar>
#include <QAction>
#include <QString>
#include <QSet>
#include <QSettings>
#include <QRegularExpression>
#include <QDebug>
#include <QIcon>
#include <QMenu>
#include <QInputDialog>
#include <QLineEdit>
#include <QTimer>
#include <QtGui>
#include <climits>

#include "showfeatures.h"
#include "mainbar.h"
#include "patchlistdialog.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "qlcfile.h"

#include "createfixturegroup.h"
#include "creategroupsdialog.h"
#include "powerdistributionwidget.h"
#include "powerdistribution.h"
#include "treefold.h"
#include "universeusagewidget.h"
#include "fixturegroupeditor.h"
#include "fixturetreewidget.h"
#include "channelsselection.h"
#include "addchannelsgroup.h"
#include <functional>
#include "fixturemanager.h"
#include "showlevel.h"
#include "wledfixture.h"
#include "contextmenus.h"
#include "groupedits.h"
#include "selectionmenu.h"
#include "selectionhintchip.h"
#include "whyonpanel.h"
#include "venuecorrections.h"
#include "ledlayouteditor.h"
#include "measurementunits.h"
#include <QShortcut>
#include <QPointer>
#include <QSharedPointer>
#include "fixtureremap.h"
#include "monitor/rigeditsession.h"
#include <QActionGroup>
#include "addrgbpanel.h"
#include "addfixture.h"
#include "patchinventorydialog.h"
#include "wleddiscovery.h"
#include "wledconfigcheck.h"
#include <QShowEvent>
#include "fixturecreator.h"
#include "firststeps.h"
#include "patchplanner.h"
#include "rdmmanager.h"
#include "universe.h"
#include "patchundo.h"
#include "patchlock.h"
#include "fixture.h"
#include "apputil.h"
#include "showsettingsdialog.h"
#include "doc.h"
#include "programmercontroller.h"
#include "monitor/monitor.h"
#include "outputrulesdialog.h"
#include "universepatcher.h"
#include "connectioneditor.h"
#include "outputpatch.h"
#include "qlcioplugin.h"
#include "patchundo.h"
#include "showstatus.h"
#include "itemicons.h"
#include "scenery.h"
#include "editkeys.h"
#include "fixturegroupusage.h"
#include "virtualconsole.h"
#include "vcslider.h"
#include "vcframe.h"
#include <QDialog>
#include <QDialogButtonBox>

// Bumped when the power pane was added as a third section: an older 2-section
// saved state would collapse the new pane to zero width and hide it.
#define SETTINGS_SPLITTER "fixturemanager/splitterstate_pwr"

// List view column numbers
#define KColumnName     0
#define KColumnChannels 1
#define KColumnAddress  2

FixtureManager* FixtureManager::s_instance = NULL;

/*****************************************************************************
 * Initialization
 *****************************************************************************/

FixtureManager::FixtureManager(QWidget* parent, Doc* doc)
    : QWidget(parent)
    , m_toolbar(NULL)
    , m_doc(doc)
    , m_ctxUniverse(InputOutputMap::invalidUniverse())
    , m_splitter(NULL)
    , m_fixtures_tree(NULL)
    , m_fixturesSearch(NULL)
    , m_channel_groups_tree(NULL)
    , m_rdmManager(NULL)
    , m_info(NULL)
    , m_groupEditor(NULL)
    , m_groupEditorId(FixtureGroup::invalidId())
    , m_currentTabIndex(0)
    , m_power(NULL)
    , m_universeUsage(NULL)
    , m_addAction(NULL)
    , m_addInventoryAction(NULL)
    , m_patchInventoryAction(NULL)
    , m_addRGBAction(NULL)
    , m_addFixtureButtonAction(NULL)
    , m_addChannelsGroupAction(NULL)
    , m_removeAction(NULL)
    , m_propertiesAction(NULL)
    , m_testAction(NULL)
    , m_locateAction(NULL)
    , m_resetAction(NULL)
    , m_fadeConfigAction(NULL)
    , m_remapAction(NULL)
    , m_patchListAction(NULL)
    , m_groupAction(NULL)
    , m_unGroupAction(NULL)
    , m_newGroupAction(NULL)
    , m_moveUpAction(NULL)
    , m_moveDownAction(NULL)
    , m_importAction(NULL)
    , m_exportAction(NULL)
    , m_expandAllAction(NULL)
    , m_collapseAllAction(NULL)
    , m_groupMenu(NULL)
{
    Q_ASSERT(s_instance == NULL);
    s_instance = this;

    Q_ASSERT(doc != NULL);

    /* ⌘Z here undoes the rig's last change -- a patch included (the Patch
       dialog records one undo step for what it applied), a duplicate, a new
       group, a group renamed. ⇧⌘Z does those last three again. */
    QShortcut *undo = new QShortcut(QKeySequence::Undo, this);
    undo->setContext(Qt::WidgetWithChildrenShortcut);
    connect(undo, &QShortcut::activated, this, []() {
        if (Monitor *mon = Monitor::instance())
            mon->undo();
    });
    QShortcut *redo = new QShortcut(QKeySequence::Redo, this);
    redo->setObjectName(QStringLiteral("fmRedo"));
    redo->setContext(Qt::WidgetWithChildrenShortcut);
    connect(redo, &QShortcut::activated, this, []() {
        if (Monitor *mon = Monitor::instance())
            mon->redo();
    });
    /* ⇧⌘N: a new group beside the group (or in the folder) selected. */
    QShortcut *newHereSc = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), this);
    newHereSc->setObjectName(QStringLiteral("fmNewHere"));
    newHereSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(newHereSc, &QShortcut::activated, this, [this]() { newHere(); });

    new QVBoxLayout(this);
    layout()->setContentsMargins(0, 0, 0, 0);
    layout()->setSpacing(0);

    initActions();
    initToolBar();
    initDataView();
    updateView();
    updateChannelsGroupView();

    QTreeWidgetItem* grpItem = m_fixtures_tree->topLevelItem(0);
    if (grpItem != NULL)
        grpItem->setExpanded(true);

    /* Connect fixture list change signals from the new document object */
    // A fixture renamed elsewhere (the Studio, Layers) shows here too: the
    // tree follows Doc::fixtureChanged itself (refreshFixtureName()).
    connect(m_doc, SIGNAL(fixtureRemoved(quint32)),
            this, SLOT(slotFixtureRemoved(quint32)));

    /* Patching a universe row's output (its context menu) asks what the
       Connections tab asks, through the same code. A patch changed -- here,
       or put back by Undo Patch Change in Connections -- relabels the
       universe rows in place: a rebuild would drop the selection. PatchUndo
       says "changed" before a change as well as after an undo, hence the
       zero-delay hop to read the patch once it has landed. */
    m_patcher = new UniversePatcher(m_doc, this);
    connect(m_patcher, &UniversePatcher::patchChanged, this, [this]() {
        if (m_fixtures_tree != NULL)
            m_fixtures_tree->updateUniverseLabels();
    });
    if (m_doc->inputOutputMap() != NULL && m_doc->inputOutputMap()->patchUndo() != NULL)
        connect(m_doc->inputOutputMap()->patchUndo(), &PatchUndo::changed, this, [this]() {
            QTimer::singleShot(0, this, [this]() {
                if (m_fixtures_tree != NULL)
                    m_fixtures_tree->updateUniverseLabels();
            });
        });
    connect(m_fixtures_tree, &QTreeWidget::itemSelectionChanged,
            this, &FixtureManager::syncUniversePickOrder);
    // ⌘I ("Why is this on?") opens on the fixture picked here.
    connect(m_fixtures_tree, &QTreeWidget::itemSelectionChanged, this, [this]() {
        QList<quint32> ids;
        for (QTreeWidgetItem *item : m_fixtures_tree->selectedItems())
        {
            const QVariant fv = item->data(KColumnName, PROP_ID);
            if (fv.isValid() && !item->data(KColumnName, PROP_GROUP).isValid())
                ids << fv.toUInt();
        }
        WhyOnPanel::noteSelection(ids);
        /* One selection (Q201): fixtures picked here are the programmer's
           target -- the Workbench, the plot and the Studio follow. Only
           while the tree shows, and never a deselect: a rebuild of the tree
           clears its selection, and that is no pick. */
        if (m_fixtures_tree->isVisible())
        {
            const QList<quint32> pick = pickedFixtures();
            if (!pick.isEmpty())
            {
                m_doc->setProgrammerSelection(pick);
                // A group but for one or two (or one stray): offered.
                if (m_selectionHint == NULL)
                    m_selectionHint = new SelectionHintChip(m_doc, m_fixtures_tree);
                m_selectionHint->offer(SelectionShape::hint(m_doc, pick));
            }
        }
    });

    connect(m_doc, SIGNAL(channelsGroupRemoved(quint32)),
            this, SLOT(slotChannelsGroupRemoved(quint32)));

    connect(m_doc, SIGNAL(modeChanged(Doc::Mode)),
            this, SLOT(slotModeChanged(Doc::Mode)));

    connect(m_doc, SIGNAL(fixtureGroupRemoved(quint32)),
            this, SLOT(slotFixtureGroupRemoved(quint32)));

    connect(m_doc, SIGNAL(fixtureGroupChanged(quint32)),
            this, SLOT(slotFixtureGroupChanged(quint32)));

    // A group ADDED elsewhere (e.g. created in the Lighting Studio) must appear
    // here too — the tree previously only refreshed on remove/change.
    connect(m_doc, &Doc::fixtureGroupAdded, this, [this](quint32) {
        // ...but not once per group while a workspace is loading. Each rebuild
        // walks every group and fixture, so doing one per added group is
        // O(groups x tree) and dominated the parse (1213 of 1801 samples).
        // slotDocLoaded() does the single rebuild they all collapse into.
        if (m_doc->loadStatus() == Doc::Loading)
            return;
        m_fixtures_tree->updateTree();
        updateGroupMenu();
    });

    connect(m_doc, SIGNAL(loaded()),
            this, SLOT(slotDocLoaded()));

    // Another venue's house rig came in, or went (docs/design/VENUES.md): the tree follows.
    if (m_doc->programmer() != NULL)
        connect(m_doc->programmer()->venueCorrections(), &VenueCorrections::activeVenueChanged, this,
                [this]() { updateView(); });
    // Parked or not: its P and its Behaves as column (board Q351).
    if (m_doc->programmer() != NULL)
        connect(m_doc->programmer(), &ProgrammerController::parkChanged, this, [this]() {
            if (m_fixtures_tree != NULL)
                m_fixtures_tree->refreshStageLookIcons();
        });

    slotModeChanged(m_doc->mode());

    /* The Used column: what the Virtual Console adds to the engine's index,
       and a refresh of the counts once an edit settles -- only while this
       is shown, else the next time it is. */
    if (m_doc->programmer() != nullptr)
    {
        FixtureGroupUsage *usage = m_doc->programmer()->groupUsage();
        usage->addSource(this, [](QList<QPair<quint32, FixtureGroupUsage::Use>> &out) {
            VirtualConsole *vc = VirtualConsole::instance();
            if (vc == nullptr || vc->contents() == nullptr)
                return;
            for (VCSlider *sl : vc->contents()->findChildren<VCSlider *>())
            {
                quint32 group = FixtureGroup::invalidId();
                if (sl->sliderMode() == VCSlider::GroupMaster)
                    group = sl->groupMasterGroup();
                else if (sl->sliderMode() == VCSlider::EffectControl
                         && sl->effectControl().target == VCEffectControl::TargetGroup)
                    group = sl->effectControl().group;
                if (group == FixtureGroup::invalidId() || group == 0xFFFFFFFF)
                    continue;
                FixtureGroupUsage::Use u;
                u.kind = FixtureGroupUsage::VirtualConsoleUse;
                u.name = sl->caption();
                out.append({ group, u });
            }
        });
        m_usesTimer = new QTimer(this);
        m_usesTimer->setSingleShot(true);
        m_usesTimer->setInterval(150);
        connect(m_usesTimer, &QTimer::timeout, this, [this]() {
            if (isVisible())
                m_fixtures_tree->refreshGroupUses();
            else
                m_usesStale = true;
        });
        connect(usage, &FixtureGroupUsage::changed, m_usesTimer, qOverload<>(&QTimer::start));
        /* addSource() left the index stale with nobody told: read it, so the
           next edit says so (changed() comes once per read). */
        m_fixtures_tree->refreshGroupUses();
    }

    QSettings settings;
    QVariant var = settings.value(SETTINGS_SPLITTER);
    if (var.isValid() == true)
        m_splitter->restoreState(var.toByteArray());
    else
        m_splitter->setSizes(QList <int> () << int(this->width() / 2) << int(this->width() / 2));

    // Operate: the patch is locked (bar, greyed controls); gone in Design.
    if (m_locateAction != NULL)
        m_locateAction->setProperty("patchLockKeep", true);   // flashes a light; edits nothing
    // Looking and checking stay while the show's own lock is on (not in Operate).
    for (QAction *a : { m_propertiesAction, m_testAction, m_resetAction, m_exportAction })
        if (a != NULL)
            a->setProperty("patchLockKeepDesign", true);
    PatchLock *lock = PatchLock::attach(this, m_doc);
    if (m_toolbar != NULL)
    {
        QToolButton *lockButton = new QToolButton(m_toolbar);
        lockButton->setObjectName(QStringLiteral("fixturesLock"));
        lockButton->setDefaultAction(lock->lockAction());
        lockButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);   // as Add beside it
        QAction *w = m_toolbar->addWidget(lockButton);
        auto follow = [lock, w]() { w->setVisible(lock->lockAction()->isVisible()); };
        connect(lock->lockAction(), &QAction::changed, w, follow);
        follow();
    }
    connect(lock, &PatchLock::showLockChanged, this, [this]() { slotModeChanged(m_doc->mode()); });
}

FixtureManager::~FixtureManager()
{
    QSettings settings;
    settings.setValue(SETTINGS_SPLITTER, m_splitter->saveState());
    FixtureManager::s_instance = NULL;

    s_instance = NULL;
}

FixtureManager* FixtureManager::instance()
{
    return s_instance;
}

/*****************************************************************************
 * Doc signal handlers
 *****************************************************************************/

void FixtureManager::slotFixtureRemoved(quint32 id)
{
    /* Find and drop the fixture's own row wherever it actually lives. It
       used to be a direct child of a top-level folder -- true for a
       fixture group, still -- but a universe's fixtures now sit one level
       further down (Universes -> Universe N -> fixture, see updateTree()'s
       "always present" universesRoot), and this only ever looked at direct
       children. Doc::deleteFixture() had already succeeded by the time this
       runs; the row was simply never found, so it sat there looking exactly
       like the delete had silently done nothing. QTreeWidgetItemIterator
       finds it regardless of how deep the tree's own grouping goes. */
    /* Every row, not just the first: a fixture can be listed in more than one
       place (a fixture group AND the Inventory, say). Collected first --
       deleting while iterating would pull the tree out from under the
       iterator. */
    QList<QTreeWidgetItem *> rows;
    for (QTreeWidgetItemIterator treeIt(m_fixtures_tree); *treeIt != NULL; ++treeIt)
    {
        QVariant fxiVar = (*treeIt)->data(KColumnName, PROP_ID);
        if (fxiVar.isValid() == true && fxiVar.toUInt() == id
            && !(*treeIt)->data(KColumnName, PROP_HEAD).isValid())
            rows << *treeIt;
    }
    qDeleteAll(rows);

    // The Inventory's folders carry fixture counts and vanish when emptied.
    m_fixtures_tree->refreshInventoryCounts();

    /* A top-level folder that just lost its last child: a fixture group
       with nothing left in it. A universe folder is pre-seeded for every
       universe regardless of fixture count (see updateTree()), so this is
       naturally a no-op for those -- its own children are per-universe
       folders, not fixtures, and removing one fixture two levels down
       never empties it. */
    QList<QTreeWidgetItem*> groupsToDelete;
    for (int i = 0; i < m_fixtures_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* grpItem = m_fixtures_tree->topLevelItem(i);
        Q_ASSERT(grpItem != NULL);
        // The Inventory and Power roots stay even when empty: they are where
        // their Add actions live.
        if (grpItem->data(KColumnName, PROP_INVENTORY).isValid()
            || grpItem->data(KColumnName, PROP_SOURCE).isValid())
            continue;
        if (grpItem->childCount() == 0)
            groupsToDelete << grpItem;
    }
    foreach (QTreeWidgetItem* groupToDelete, groupsToDelete)
    {
        QVariant var = groupToDelete->data(KColumnName, PROP_GROUP);
        // If the group is a fixture group, delete it from doc.
        // If not, it is a universe, just "hide" it from the ui.
        if (var.isValid() == true)
            m_doc->deleteFixtureGroup(groupToDelete->data(KColumnName, PROP_GROUP).toUInt());
        else
            delete groupToDelete;
    }
}

void FixtureManager::slotChannelsGroupRemoved(quint32 id)
{
    qDebug() << "Channel group removed: " << id;
    for (int i = 0; i < m_channel_groups_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* grpItem = m_channel_groups_tree->topLevelItem(i);
        Q_ASSERT(grpItem != NULL);
        QVariant var = grpItem->data(KColumnName, PROP_ID);
        if (var.isValid() == true && var.toUInt() == id)
            delete grpItem;
    }
}

void FixtureManager::slotModeChanged(Doc::Mode mode)
{
    // Split out from m_addAction (see its declaration); mirrors the same
    // Design-only gating m_addAction gets below, unconditionally in every
    // Design sub-branch and unconditionally false in the Operate branch.
    m_addChannelsGroupAction->setEnabled(mode == Doc::Design);

    if (mode == Doc::Design)
    {
        int selected = m_fixtures_tree->selectedItems().size();

        QTreeWidgetItem* item = m_fixtures_tree->currentItem();
        if (item == NULL)
        {
            m_addAction->setEnabled(true);
            m_addRGBAction->setEnabled(true);
            m_removeAction->setEnabled(false);
            m_propertiesAction->setEnabled(false);
            m_groupAction->setEnabled(false);
            m_unGroupAction->setEnabled(false);
            m_importAction->setEnabled(true);
        }
        else if (item->data(KColumnName, PROP_ID).isValid() == true)
        {
            // Fixture selected
            m_addAction->setEnabled(true);
            m_addRGBAction->setEnabled(true);
            m_removeAction->setEnabled(true);
            if (selected == 1)
            {
                m_propertiesAction->setEnabled(true);
                m_testAction->setEnabled(true);
                // Reset never drives a Show-only fixture; says why.
                const QString why = Monitor::maintenanceRefusal(
                    m_doc->fixture(item->data(KColumnName, PROP_ID).toUInt()));
                m_resetAction->setEnabled(why.isEmpty());
                m_resetAction->setToolTip(why.isEmpty()
                    ? tr("Send this fixture's reset command (only shown when its definition has one).")
                    : why);
            }
            else
            {
                /* Several fixtures: Fixture Properties edits them together
                   (the rows they share, "mixed" where they differ). */
                m_propertiesAction->setEnabled(Monitor::instance() != NULL);
                m_testAction->setEnabled(false);
                m_resetAction->setEnabled(false);
            }
            /* Locate is not single-selection like the others. Properties and
               Reset act on one fixture because they have nowhere to put a
               second answer; Locate just flashes, and "which of these twelve
               are the front truss" is the question it exists to answer. Works
               on a multi-selection and on a whole group. */
            m_locateAction->setEnabled(true);
            m_groupAction->setEnabled(true);

            // Don't allow ungrouping from the "All fixtures" group
            if (item->parent()->data(KColumnName, PROP_GROUP).isValid() == true)
                m_unGroupAction->setEnabled(true);
            else
                m_unGroupAction->setEnabled(false);
        }
        else if (item->data(KColumnName, PROP_GROUP).isValid() == true)
        {
            // Fixture group selected: it can go into another, as a block,
            // or into a new group with whatever else is picked.
            m_addAction->setEnabled(true);
            m_addRGBAction->setEnabled(true);
            m_removeAction->setEnabled(true);
            m_propertiesAction->setEnabled(false);
            m_groupAction->setEnabled(true);
            m_unGroupAction->setEnabled(false);
        }
        else
        {
            // All fixtures selected
            m_addAction->setEnabled(true);
            m_addRGBAction->setEnabled(true);
            m_removeAction->setEnabled(false);
            m_propertiesAction->setEnabled(false);
            m_groupAction->setEnabled(false);
            m_unGroupAction->setEnabled(false);
        }
        if (m_doc->fixtures().count() > 0)
            m_fadeConfigAction->setEnabled(true);
        else
            m_fadeConfigAction->setEnabled(false);

        // m_groupAction ("Add fixture to group...") is left at whichever
        // per-branch state was set above -- true only when an actual fixture
        // is selected. It used to be force-enabled unconditionally here
        // because its dropdown's "New Group..." entry needed to work even
        // with nothing selected; that's now a right-click on the Fixture
        // Groups root/a group folder instead (slotContextMenuRequested()),
        // so this action's only remaining job -- assigning a selection to an
        // existing group -- genuinely needs a fixture selected.
    }
    else
    {
        m_addAction->setEnabled(false);
        m_addRGBAction->setEnabled(false);
        m_removeAction->setEnabled(false);
        m_propertiesAction->setEnabled(false);
        m_fadeConfigAction->setEnabled(false);
        m_groupAction->setEnabled(false);
        m_unGroupAction->setEnabled(false);
        // Allow testing a fixture in Operate mode too
        QTreeWidgetItem* item = m_fixtures_tree->currentItem();
        bool singleFixture = (item && item->data(KColumnName, PROP_ID).isValid() &&
                              m_fixtures_tree->selectedItems().size() == 1);
        m_testAction->setEnabled(singleFixture);
        const QString resetWhy = singleFixture
            ? Monitor::maintenanceRefusal(m_doc->fixture(item->data(KColumnName, PROP_ID).toUInt()))
            : QString();
        m_resetAction->setEnabled(singleFixture && resetWhy.isEmpty());
        if (!resetWhy.isEmpty())
            m_resetAction->setToolTip(resetWhy);
        // Locate works on any selection, including in Operate mode.
        m_locateAction->setEnabled(m_fixtures_tree->selectedItems().isEmpty() == false);
    }
    // After the page's own states: the Operate lock (and its removal in Design).
    if (PatchLock *lock = PatchLock::of(this))
        lock->refresh();
}

void FixtureManager::slotFixtureGroupRemoved(quint32 id)
{
    // If the open group editor was editing the removed group, close it — its
    // FixtureGroup* is now dangling and any further interaction (Ctrl+Z, drag,
    // context menu, spin) would dereference freed memory.
    if (m_groupEditor != NULL && m_groupEditorId == id)
    {
        delete m_groupEditor;
        m_groupEditor = NULL;
        m_groupEditorId = FixtureGroup::invalidId();
    }

    for (int i = 0; i < m_fixtures_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem* item = m_fixtures_tree->topLevelItem(i);
        Q_ASSERT(item != NULL);
        QVariant var = item->data(KColumnName, PROP_GROUP);
        if (var.isValid() && var.toUInt() == id)
        {
            delete item;
            break;
        }
    }

    updateGroupMenu();
}

void FixtureManager::slotFixtureGroupChanged(quint32 id)
{
    QTreeWidgetItem* item = m_fixtures_tree->groupItem(id);
    if (item == NULL)
        return;

    FixtureGroup* grp = m_doc->fixtureGroup(id);
    Q_ASSERT(grp != NULL);
    m_fixtures_tree->updateGroupItem(item, grp);
    updateGroupMenu();
}

void FixtureManager::slotDocLoaded()
{
    // The per-group rebuilds suppressed during the load (see the
    // fixtureGroupAdded connection above) collapse into this one.
    m_fixtures_tree->updateTree();
    updateGroupMenu();

    slotTabChanged(m_currentTabIndex);
}

/*****************************************************************************
 * Data view
 *****************************************************************************/

void FixtureManager::initDataView()
{
    // Create a splitter to divide list view and text view
    m_splitter = new QSplitter(Qt::Horizontal, this);
    layout()->addWidget(m_splitter);
    m_splitter->setSizePolicy(QSizePolicy::Expanding,
                              QSizePolicy::Expanding);

    QTabWidget *tabs = new QTabWidget(this);
    m_splitter->addWidget(tabs);

    /* Create a tree widget to the left part of the splitter */
    quint32 treeFlags = FixtureTreeWidget::UniverseNumber |
                        FixtureTreeWidget::AddressRange |
                        FixtureTreeWidget::ShowGroups |
                        FixtureTreeWidget::ShowPower |
                        FixtureTreeWidget::BehavesAs |
                        FixtureTreeWidget::GroupUses;

    m_fixtures_tree = new FixtureTreeWidget(m_doc, treeFlags, this);
    /* WLEDs found on the network and not in the show: in the Inventory,
       patched with a right-click. Looked for again as the tab opens. */
    m_fixtures_tree->setShowFound(true);
    if (WledDiscovery *found = WledDiscovery::instance())
        connect(found, &WledDiscovery::changed, this, &FixtureManager::updateView, Qt::UniqueConnection);
    /* ⌫ / Delete on the list: the toolbar's Delete… (it asks first), as in
       the Show Tree, Build and the Library. On the tree only, so a rename's
       editor keeps its keys. */
    for (const QKeySequence &key : { QKeySequence(Qt::Key_Delete), QKeySequence(Qt::Key_Backspace) })
    {
        QShortcut *del = new QShortcut(key, m_fixtures_tree);
        del->setObjectName(QStringLiteral("fmDeleteKey"));
        del->setContext(Qt::WidgetShortcut);
        // Queued: the question opens after the key is done, not inside the
        // shortcut's dispatch (a modal there loses its answer).
        connect(del, &QShortcut::activated, this, [this]() {
            if (m_removeAction != NULL && m_removeAction->isEnabled())
                QMetaObject::invokeMethod(this, &FixtureManager::slotRemove, Qt::QueuedConnection);
        });
    }
    /* The edit keys every list has (EditKeys): ⌘D duplicates -- a fixture
       as a new one in the Inventory, a group as a copy beside it -- ⌘C ⌘V
       the same from what was copied, Esc clears the selection. ⌘D is the
       tree's whenever it has the focus and a selection (Control ▸ Dump DMX is
       ⌥⌘D). */
    {
        EditKeys::Verbs keys;
        keys.duplicate = [this]() { duplicateSelection(); };
        keys.copy = [this]() { copySelection(); };
        keys.paste = [this]() { pasteCopied(); };
        EditKeys::install(m_fixtures_tree, keys);
    }
    m_fixtures_tree->setIconSize(QSize(32, 32));
    m_fixtures_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fixtures_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_fixtures_tree->sortByColumn(KColumnAddress, Qt::AscendingOrder);
    // Allow dragging fixtures out onto the group editor's layout grid, and
    // dragging fixture groups onto folders within the tree.
    m_fixtures_tree->setDragEnabled(true);
    m_fixtures_tree->setDragDropMode(QAbstractItemView::DragDrop);
    m_fixtures_tree->setDropIndicatorShown(true);
    // CopyAction (not Move): the view must not auto-remove the dragged source
    // rows — we handle the "move" ourselves (group path change / fixture add).
    m_fixtures_tree->setDefaultDropAction(Qt::CopyAction);

    connect(m_fixtures_tree, SIGNAL(groupsDroppedOnFolder(QList<quint32>,QString)),
            this, SLOT(slotGroupsDroppedOnFolder(QList<quint32>,QString)));
    connect(m_fixtures_tree, SIGNAL(groupFolderRenamed(QString,QString)),
            this, SLOT(slotGroupFolderRenamed(QString,QString)));
    connect(m_fixtures_tree, SIGNAL(fixturesDroppedOnCircuit(QList<quint32>,int,int)),
            this, SLOT(slotFixturesDroppedOnCircuit(QList<quint32>,int,int)));
    connect(m_fixtures_tree, SIGNAL(fixturesDroppedOnUniverse(QList<quint32>,quint32)),
            this, SLOT(slotFixturesDroppedOnUniverse(QList<quint32>,quint32)));

    connect(m_fixtures_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotSelectionChanged()));

    /* A double-click on a group's Used count lists where it is used; on
       anything else it is what it always was (the editor, the properties). */
    connect(m_fixtures_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *item, int column) {
        if (item != nullptr && column == m_fixtures_tree->usesColumn() && column > 0
            && item->data(KColumnName, PROP_GROUP).isValid() && !item->data(KColumnName, PROP_ID).isValid())
            showGroupUses(item->data(KColumnName, PROP_GROUP).toUInt());
        else
            slotDoubleClicked(item);
    });

    connect(m_fixtures_tree, SIGNAL(customContextMenuRequested(const QPoint&)),
            this, SLOT(slotContextMenuRequested(const QPoint&)));

    connect(m_fixtures_tree, SIGNAL(expanded(QModelIndex)),
            this, SLOT(slotFixtureItemExpanded()));

    connect(m_fixtures_tree, SIGNAL(collapsed(QModelIndex)),
            this, SLOT(slotFixtureItemExpanded()));

    // Search box above the tree — filters by row name as you type, hiding
    // everything else (but keeping a folder/group visible whenever something
    // inside it still matches).
    QWidget *fixturesPane = new QWidget(this);
    QVBoxLayout *fixturesPaneLayout = new QVBoxLayout(fixturesPane);
    fixturesPaneLayout->setContentsMargins(0, 0, 0, 0);
    fixturesPaneLayout->setSpacing(0);
    m_fixturesSearch = new QLineEdit(fixturesPane);
    m_fixturesSearch->setProperty("patchLockKeep", true);   // filters the list; edits nothing
    m_fixturesSearch->setPlaceholderText(tr("Search fixtures…"));
    m_fixturesSearch->setClearButtonEnabled(true);
    connect(m_fixturesSearch, &QLineEdit::textChanged,
            this, &FixtureManager::slotFixturesSearchChanged);
    QHBoxLayout *fixturesTop = new QHBoxLayout;
    fixturesTop->setContentsMargins(0, 0, 0, 0);
    fixturesTop->addWidget(m_fixturesSearch, 1);
    // The columns fit again, as when a row is opened by hand.
    fixturesTop->addWidget(new TreeFoldButtons(m_fixtures_tree, fixturesPane,
        [this]() { m_fixtures_tree->expandAll(); slotFixtureItemExpanded(); },
        [this]() { m_fixtures_tree->collapseAll(); slotFixtureItemExpanded(); }));
    fixturesPaneLayout->addLayout(fixturesTop);
    fixturesPaneLayout->addWidget(m_fixtures_tree, 1);
    // Says why a drop was refused (hidden until then).
    m_fixturesNote = new QLabel(fixturesPane);
    m_fixturesNote->setObjectName(QStringLiteral("fixturesNote"));
    m_fixturesNote->setWordWrap(true);
    m_fixturesNote->setStyleSheet(QStringLiteral("QLabel { font-weight: bold; }"));
    m_fixturesNote->setVisible(false);
    fixturesPaneLayout->addWidget(m_fixturesNote);

    // Labeled "Fixtures" (not "Fixture Groups") -- this tree holds the whole
    // patch (fixtures, spatial groups, Power, Universes), not just groups;
    // the old label undersold what's actually in it.
    // ⌘F: to the search, as ⌘F finds in Build and the Show Tree.
    QShortcut *findSc = new QShortcut(QKeySequence::Find, this);
    findSc->setObjectName(QStringLiteral("fixturesFind"));
    findSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findSc, &QShortcut::activated, this, [this, tabs, fixturesPane]() {
        tabs->setCurrentWidget(fixturesPane);
        m_fixturesSearch->setFocus(Qt::ShortcutFocusReason);
        m_fixturesSearch->selectAll();
    });
    tabs->setTabToolTip(tabs->addTab(fixturesPane, tr("Fixtures")), tr(
        "The full patch: fixtures, universes, power circuits, and spatial "
        "groups (fixtures arranged on a head-layout grid, used for XY-pad / "
        "per-head effects and as drag-drop dynamic targets in the "
        "Show Tree and the Workbench). Not the same as Channel Groups (next tab)."));

    m_channel_groups_tree = new QTreeWidget(this);
    QStringList chan_labels;
    chan_labels << tr("Name") << tr("Channels");
    m_channel_groups_tree->setHeaderLabels(chan_labels);
    m_channel_groups_tree->setRootIsDecorated(false);
    m_channel_groups_tree->setAllColumnsShowFocus(true);
    m_channel_groups_tree->setIconSize(QSize(32, 32));
    m_channel_groups_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_channel_groups_tree->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(m_channel_groups_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotChannelsGroupSelectionChanged()));
    connect(m_channel_groups_tree, SIGNAL(itemDoubleClicked(QTreeWidgetItem*,int)),
            this, SLOT(slotChannelsGroupDoubleClicked(QTreeWidgetItem*)));
    connect(m_channel_groups_tree, SIGNAL(customContextMenuRequested(const QPoint&)),
            this, SLOT(slotChannelGroupContextMenuRequested(const QPoint&)));

    tabs->setTabToolTip(tabs->addTab(m_channel_groups_tree, tr("Channel Groups")), tr(
        "DMX-channel groups for Simple Desk (e.g. all the Gobo channels across "
        "several fixtures, grouped for quick access). Not the same as Fixture "
        "Groups (previous tab), which group whole fixtures spatially."));
/*
    m_rdmManager = new RDMManager(this, m_doc);
    tabs->addTab(m_rdmManager, "RDM");
    connect(m_rdmManager, SIGNAL(fixtureInfoReady(QString&)),
            this, SLOT(slotDisplayFixtureInfo(QString&)));
*/
    connect(tabs, SIGNAL(currentChanged(int)), this, SLOT(slotTabChanged(int)));

    /* Create the initial right-hand pane. slotSelectionChanged() then swaps this
     * slot between the info browser, a fixture-group's layout editor, and the
     * power-distribution view depending on what's selected. */
    createInfo();

    slotSelectionChanged();
}

void FixtureManager::showGroupUses(quint32 groupId)
{
    FixtureGroup *grp = m_doc->fixtureGroup(groupId);
    if (grp == nullptr || m_doc->programmer() == nullptr)
        return;
    const QList<FixtureGroupUsage::Use> uses = m_doc->programmer()->groupUsage()->uses(groupId);
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("groupUsesDialog"));
    dlg.setWindowTitle(tr("Where %1 is used").arg(grp->name()));
    QVBoxLayout *lay = new QVBoxLayout(&dlg);
    QLabel *head = new QLabel(uses.isEmpty() ? tr("Not used anywhere in the show.")
                                             : tr("Used in %n place(s):", nullptr, uses.size()), &dlg);
    lay->addWidget(head);
    QTreeWidget *list = new QTreeWidget(&dlg);
    list->setObjectName(QStringLiteral("groupUsesList"));
    list->setHeaderHidden(true);
    list->setRootIsDecorated(true);
    QTreeWidgetItem *kindItem = nullptr;
    int kind = -1;
    for (const FixtureGroupUsage::Use &u : uses)
    {
        if (int(u.kind) != kind || kindItem == nullptr)
        {
            kind = int(u.kind);
            kindItem = new QTreeWidgetItem(list, QStringList(FixtureGroupUsage::kindName(u.kind)));
            QFont f = kindItem->font(0);
            f.setBold(true);
            kindItem->setFont(0, f);
            kindItem->setExpanded(true);
        }
        new QTreeWidgetItem(kindItem, QStringList(u.name));
    }
    lay->addWidget(list, 1);
    TreeFoldButtons::above(list);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(box);
    dlg.resize(420, 360);
    dlg.exec();
}

void FixtureManager::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_usesStale && m_fixtures_tree != nullptr)
    {
        m_usesStale = false;
        m_fixtures_tree->refreshGroupUses();
    }
    if (WledDiscovery *found = WledDiscovery::instance())
    {
        connect(found, &WledDiscovery::changed, this, &FixtureManager::updateView, Qt::UniqueConnection);
        found->browseSoon();
    }
}

void FixtureManager::updateView()
{
    if (m_doc->fixtures().count() > 0)
    {
        m_exportAction->setEnabled(true);
        m_remapAction->setEnabled(true);
        m_fadeConfigAction->setEnabled(true);
    }
    else
    {
        m_exportAction->setEnabled(false);
        m_fadeConfigAction->setEnabled(false);
        m_remapAction->setEnabled(false);
    }
    m_addRGBAction->setEnabled(true);
    m_importAction->setEnabled(true);
    m_moveUpAction->setEnabled(false);
    m_moveDownAction->setEnabled(false);

    m_fixtures_tree->updateTree();

    // updateTree() keeps what was open (and the scroll position).
    updateGroupMenu();
    slotModeChanged(m_doc->mode());

    m_fixtures_tree->header()->resizeSections(QHeaderView::ResizeToContents);

    // The first steps of an empty show give way to the usual page with the
    // first fixture, and come back with the last one gone.
    const bool wantSteps = m_doc->fixtures().isEmpty() && m_fixtures_tree->selectedItems().isEmpty();
    if ((m_firstSteps != NULL) != wantSteps && (m_firstSteps != NULL || m_info != NULL))
        slotSelectionChanged();
}

void FixtureManager::updateChannelsGroupView()
{
    quint32 selGroupID = ChannelsGroup::invalidId();

    if (m_channel_groups_tree->selectedItems().size() > 0)
    {
        QTreeWidgetItem *item = m_channel_groups_tree->selectedItems().first();
        selGroupID = item->data(KColumnName, PROP_ID).toUInt();
    }

    if (m_channel_groups_tree->topLevelItemCount() > 0)
        for (int i = m_channel_groups_tree->topLevelItemCount() - 1; i >= 0; i--)
            m_channel_groups_tree->takeTopLevelItem(i);

    foreach (ChannelsGroup *grp, m_doc->channelsGroups())
    {
        QTreeWidgetItem *grpItem = new QTreeWidgetItem(m_channel_groups_tree);
        grpItem->setText(KColumnName, grp->name());
        grpItem->setData(KColumnName, PROP_ID, grp->id());
        grpItem->setText(KColumnChannels, QString("%1").arg(grp->getChannels().count()));
        if (grp->getChannels().count() > 0)
        {
            SceneValue scv = grp->getChannels().at(0);
            Fixture *fxi = m_doc->fixture(scv.fxi);
            if (fxi == NULL)
                continue;

            const QLCChannel *ch = fxi->channel(scv.channel);
            if (ch != NULL)
                grpItem->setIcon(KColumnName, ch->getIcon());
        }
        if (selGroupID == grp->id())
            grpItem->setSelected(true);
    }
    m_addRGBAction->setEnabled(false);
    m_propertiesAction->setEnabled(false);
    m_groupAction->setEnabled(false);
    m_unGroupAction->setEnabled(false);
    m_fadeConfigAction->setEnabled(false);
    m_exportAction->setEnabled(false);
    m_importAction->setEnabled(false);
    m_remapAction->setEnabled(false);

    m_channel_groups_tree->header()->resizeSections(QHeaderView::ResizeToContents);
}

void FixtureManager::updateRDMView()
{
    m_addRGBAction->setEnabled(false);
    m_propertiesAction->setEnabled(false);
    m_groupAction->setEnabled(false);
    m_unGroupAction->setEnabled(false);
    m_fadeConfigAction->setEnabled(false);
    m_exportAction->setEnabled(false);
    m_importAction->setEnabled(false);
    m_remapAction->setEnabled(false);
}

void FixtureManager::fixtureSelected(quint32 id)
{
    Fixture* fxi = m_doc->fixture(id);
    if (fxi == NULL)
        return;

    if (m_info == NULL)
        createInfo();

    m_info->setText(QString("%1<BODY>%2</BODY></HTML>")
                    .arg(fixtureInfoStyleSheetHeader())
                    .arg(fixtureInfo(fxi)));

    // Enable/disable actions
    slotModeChanged(m_doc->mode());
}

void FixtureManager::clearRightPane()
{
    // The right pane (splitter index 1) hosts exactly one of these at a time;
    // delete whichever is present so a new occupant can take the slot.
    if (m_info != NULL)
    {
        delete m_info;
        m_info = NULL;
    }
    if (m_firstSteps != NULL)
    {
        delete m_firstSteps;
        m_firstSteps = NULL;
    }
    if (m_groupEditor != NULL)
    {
        delete m_groupEditor;
        m_groupEditor = NULL;
        m_groupEditorId = FixtureGroup::invalidId();
        // Only relevant while a grid that can consume per-head drops is open
        // — see FixtureTreeWidget::setShowHeads()'s own comment for why this
        // isn't just always on.
        m_fixtures_tree->setShowHeads(false);
    }
    if (m_power != NULL)
    {
        delete m_power;
        m_power = NULL;
    }
    if (m_universeUsage != NULL)
    {
        delete m_universeUsage;
        m_universeUsage = NULL;
    }
}

void FixtureManager::fixtureGroupSelected(FixtureGroup* grp)
{
    if (m_groupEditor != NULL && m_groupEditorId == grp->id())
    {
        /* Already editing it -- but make sure it can be SEEN. Returning early
           with a collapsed right pane means clicking the group again does
           nothing at all, forever: the editor exists, so this path is taken,
           and nothing ever widens the pane back. */
        ensureRightPaneVisible();
        return;
    }

    QByteArray state = m_splitter->saveState();
    clearRightPane();

    m_groupEditor = new FixtureGroupEditor(grp, m_doc, this);
    m_groupEditorId = grp->id();
    // The head-layout grid, the name and the owner: read at Student, greyed
    // with the level's words. Group master stays: a Student lesson (3.8)
    // ticks it, and it changes no layout.
    for (QWidget *w : m_groupEditor->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
    {
        if (!w->isWindow() && w->objectName() != QLatin1String("fgMaster"))
            ShowLevel::instance()->bind(w, QStringLiteral("fixtures.groups"));
    }
    m_splitter->insertWidget(1, m_groupEditor);
    // The editor's grid accepts per-head drops (see FixtureGroupEditor::
    // eventFilter()) — show each fixture's heads as draggable children in
    // the source tree while it's open, so a specific head (not just a whole
    // fixture) can actually be dragged onto a cell.
    m_fixtures_tree->setShowHeads(true);

    m_splitter->restoreState(state);
    ensureRightPaneVisible();
}

/* A right pane restored to zero width is the same thing as no right pane.
 *
   fixtureGroupSelected() (and the other pane-swappers) save the splitter state
   BEFORE the new widget exists and restore it after inserting, so the sizes
   being restored describe a different set of widgets. Where the pane was
   collapsed -- by a drag, or by a state persisted from an earlier session --
   the editor comes back 0 px wide: built, correct, and invisible, which reads
   exactly like clicking the group doing nothing at all.
 *
   Only ever widens, and only from collapsed, so a pane the operator has
   deliberately made narrow is left alone. */
void FixtureManager::ensureRightPaneVisible()
{
    if (m_splitter == NULL || m_splitter->count() < 2)
        return;

    QList<int> sizes = m_splitter->sizes();
    if (sizes.size() < 2)
        return;

    const int total = sizes.at(0) + sizes.at(1);
    if (total <= 0)
        return;                       // not laid out yet; nothing to fix
    if (sizes.at(1) > 24)
        return;                       // already visible

    /* Leave the tree something, but scale that reserve to what there IS: a
       fixed 120 px floor goes NEGATIVE on a narrow splitter, and the guard then
       rejected its own result and silently did nothing -- which is how this
       first looked like the guard not running at all. */
    const int minTree = qMin(120, total / 2);
    int right = qMax(240, total / 3);
    right = qMin(right, total - minTree);
    if (right <= 0)
        return;

    sizes[1] = right;
    sizes[0] = total - right;
    m_splitter->setSizes(sizes);
}

void FixtureManager::showPower()
{
    if (m_power != NULL)
    {
        m_power->refresh();
        return; // already showing the power view
    }

    QByteArray state = m_splitter->saveState();
    clearRightPane();

    // Embedded next to the fixture tree, so no built-in fixtures list: assignment
    // is driven from the tree's right-click menu (or dragging onto a circuit).
    m_power = new PowerDistributionWidget(m_doc, false, this);
    m_splitter->insertWidget(1, m_power);

    m_splitter->restoreState(state);
}

void FixtureManager::showUniverseUsage(quint32 universe)
{
    QByteArray state = m_splitter->saveState();
    clearRightPane();

    m_universeUsage = new UniverseUsageWidget(m_doc, universe, this);
    m_splitter->insertWidget(1, m_universeUsage);

    m_splitter->restoreState(state);
}

void FixtureManager::createInfo()
{
    QByteArray state = m_splitter->saveState();
    clearRightPane();

    m_info = new QTextBrowser(this);
    m_splitter->insertWidget(1, m_info);

    m_splitter->restoreState(state);
}

void FixtureManager::showFirstSteps()
{
    if (m_firstSteps != NULL)
        return;
    QByteArray state = m_splitter->saveState();
    clearRightPane();

    m_firstSteps = new FirstSteps(tr("This show has no fixtures yet"),
                                  tr("Start by listing the lights you have. They wait in the Inventory "
                                     "until you place them on the plot and patch them."), this);
    QPushButton *inv = m_firstSteps->addStep(QStringLiteral("firstStepAddInventory"),
                                             tr("Add to Inventory…"),
                                             tr("Pick a fixture and how many. No address or universe yet."));
    connect(inv, &QPushButton::clicked, this, &FixtureManager::addToInventory);
    QPushButton *patched = m_firstSteps->addStep(QStringLiteral("firstStepAddPatched"),
                                                 tr("Add and Patch a Fixture…"),
                                                 tr("Pick a fixture and give it a universe and address at once."));
    connect(patched, &QPushButton::clicked, this, &FixtureManager::addFixture);
    m_firstSteps->addTemplateStep(QStringLiteral("firstStepTemplate"));
    m_splitter->insertWidget(1, m_firstSteps);

    m_splitter->restoreState(state);
}

QList<quint32> FixtureManager::pickedFixtures() const
{
    QList<quint32> ids;
    for (QTreeWidgetItem *item : m_fixtures_tree->selectedItems())
    {
        const QVariant gv = item->data(KColumnName, PROP_GROUP);
        if (gv.isValid())
        {
            // A group row picks its fixtures (decided Q201; can change).
            if (FixtureGroup *g = m_doc->fixtureGroup(gv.toUInt()))
                for (quint32 fid : g->fixtureList())
                    if (!ids.contains(fid))
                        ids << fid;
            continue;
        }
        // A fixture row, or one of its heads: the fixture.
        const QVariant fv = item->data(KColumnName, PROP_ID);
        if (fv.isValid() && m_doc->fixture(fv.toUInt()) != NULL && !ids.contains(fv.toUInt()))
            ids << fv.toUInt();
    }
    return ids;
}

void FixtureManager::slotSelectionChanged()
{
    const QList<QTreeWidgetItem*> items = m_fixtures_tree->selectedItems();
    const int selectedCount = items.size();

    // A single fixture group → its layout editor.
    if (selectedCount == 1)
    {
        const QVariant grpvar = items.first()->data(KColumnName, PROP_GROUP);
        if (grpvar.isValid() == true)
        {
            FixtureGroup *grp = m_doc->fixtureGroup(grpvar.toUInt());
            if (grp != NULL)
                fixtureGroupSelected(grp);
            slotModeChanged(m_doc->mode());
            return;
        }
    }

    // While a group's layout editor is open, keep it as long as the selection is
    // only fixtures — so a fixture can be dragged from the tree onto the layout
    // grid without the editor being torn down mid-drag. A universe row or empty
    // selection still switches away (below).
    if (m_groupEditor != NULL && selectedCount >= 1)
    {
        bool onlyFixtures = true;
        foreach (QTreeWidgetItem *it, items)
        {
            const bool isFixture = it->data(KColumnName, PROP_ID).isValid()
                    && it->data(KColumnName, PROP_HEAD).isValid() == false;
            if (isFixture == false) { onlyFixtures = false; break; }
        }
        if (onlyFixtures)
        {
            slotModeChanged(m_doc->mode());
            return;
        }
    }

    // Empty rig → onboarding hint in the info browser.
    if (selectedCount == 0 && m_fixtures_tree->topLevelItemCount() <= 0)
    {
        if (m_info == NULL)
            createInfo();
        m_info->setText(tr("<HTML><BODY><H1>No fixtures</H1>"
                           "<P>Click <IMG SRC=\"" ":/edit_add.png\">"
                           " to add fixtures.</P></BODY></HTML>"));
        slotModeChanged(m_doc->mode());
        return;
    }

    // A single universe → its address-usage grid.
    if (selectedCount == 1)
    {
        const QVariant univar = items.first()->data(KColumnName, PROP_UNIVERSE);
        if (univar.isValid() == true)
        {
            showUniverseUsage(univar.toUInt());
            slotModeChanged(m_doc->mode());
            return;
        }
    }

    // A power-tree node selected (the Power folder itself, a source, or a
    // circuit) → the power-distribution view. A plain fixture/group selection
    // never lands here — only an explicit selection under Power.
    bool anyPower = false;
    foreach (QTreeWidgetItem *it, items)
    {
        if (it->data(KColumnName, PROP_SOURCE).isValid() ||
            it->data(KColumnName, PROP_CIRCUIT).isValid())
        {
            anyPower = true;
            break;
        }
    }
    if (anyPower)
    {
        showPower();
        slotModeChanged(m_doc->mode());
        return;
    }

    // A WLED found on the network → what it said, and how to patch it.
    if (selectedCount == 1 && items.first()->data(KColumnName, PROP_FOUND).isValid()
        && WledDiscovery::instance() != NULL)
    {
        if (m_info == NULL)
            createInfo();
        const QString key = items.first()->data(KColumnName, PROP_FOUND).toString();
        const WledDiscovery::Device d = WledDiscovery::instance()->device(key);
        QString html = QStringLiteral("<HTML><BODY>");
        if (key.isEmpty() || WledDiscovery::keyOf(d).isEmpty())
            html += tr("<H1>Found on the network</H1><P>WLEDs answering on the network that this "
                       "show does not have yet. Right-click one ▸ <B>Patch</B> to add it.</P>");
        else
        {
            html += QStringLiteral("<H1>%1</H1>").arg((d.name.isEmpty() ? WledDiscovery::describe(d) : d.name).toHtmlEscaped());
            html += tr("<P>On the network, not in this show. Right-click ▸ <B>Patch</B> makes it a "
                       "WLED fixture (WLED Effect Mode) with a universe of its own, sent to it.</P>");
            html += QStringLiteral("<TABLE>");
            auto row = [&html](const QString &k, const QString &v) {
                if (!v.isEmpty())
                    html += QStringLiteral("<TR><TD><B>%1</B></TD><TD>%2</TD></TR>").arg(k.toHtmlEscaped(), v.toHtmlEscaped());
            };
            row(tr("Address"), d.ip);
            row(tr("Network name"), d.host.isEmpty() ? QString() : d.host + QStringLiteral(".local"));
            row(tr("LEDs"), d.leds > 0 ? QString::number(d.leds) : QString());
            row(tr("Hardware address"), d.mac);
            row(tr("WLED version"), d.version);
            html += QStringLiteral("</TABLE>");
        }
        m_info->setText(html + QStringLiteral("</BODY></HTML>"));
        slotModeChanged(m_doc->mode());
        return;
    }

    // A single fixture → its info.
    if (selectedCount == 1)
    {
        const QVariant fxivar = items.first()->data(KColumnName, PROP_ID);
        if (fxivar.isValid() == true && items.first()->data(KColumnName, PROP_HEAD).isValid() == false)
        {
            fixtureSelected(fxivar.toUInt());
            slotModeChanged(m_doc->mode());
            return;
        }
    }

    // An empty show with nothing selected: the first steps, as buttons.
    if (selectedCount == 0 && m_doc->fixtures().isEmpty())
    {
        showFirstSteps();
        slotModeChanged(m_doc->mode());
        return;
    }

    // Nothing selected, or a multi/mixed selection with no single clear
    // target (e.g. several fixtures) → a generic info browser.
    if (m_info == NULL)
        createInfo();
    m_info->setText(selectedCount == 0
        ? tr("<HTML><BODY><H1>Nothing selected</H1>"
             "<P>Select a fixture, group, universe, or power source "
             "from the list.</P></BODY></HTML>")
        : tr("<HTML><BODY><H1>%1 items selected</H1></BODY></HTML>").arg(selectedCount));

    // Enable/disable actions
    slotModeChanged(m_doc->mode());
}

void FixtureManager::slotChannelsGroupSelectionChanged()
{
    if (m_info == NULL)
        createInfo();

    int selectedCount = m_channel_groups_tree->selectedItems().size();

    if (selectedCount == 1)
    {
        QTreeWidgetItem* item = m_channel_groups_tree->selectedItems().first();
        Q_ASSERT(item != NULL);

        // Set the text view's contents
        QVariant grpvar = item->data(KColumnName, PROP_ID);
        if (grpvar.isValid() == true)
        {
            ChannelsGroup *chGroup = m_doc->channelsGroup(grpvar.toUInt());
            if (chGroup != NULL)
                m_info->setText(QString("%1<BODY>%2</BODY></HTML>")
                                .arg(channelsGroupInfoStyleSheetHeader())
                                .arg(channelsGroupInfo(chGroup)));
        }
        m_removeAction->setEnabled(true);
        m_propertiesAction->setEnabled(true);
        int selIdx = m_channel_groups_tree->currentIndex().row();
        if (selIdx == 0)
            m_moveUpAction->setEnabled(false);
        else
            m_moveUpAction->setEnabled(true);
        if (selIdx == m_channel_groups_tree->topLevelItemCount() - 1)
            m_moveDownAction->setEnabled(false);
        else
            m_moveDownAction->setEnabled(true);
    }
    else if (selectedCount > 1)
    {
        m_info->setText(tr("<HTML><BODY><H1>Multiple groups selected</H1>" \
                  "<P>Click <IMG SRC=\"" ":/edit_remove.png\">" \
                  " to remove the selected groups.</P></BODY></HTML>"));
        m_removeAction->setEnabled(true);
        m_propertiesAction->setEnabled(false);
    }
    else
    {
        m_info->setText(tr("<HTML><BODY><H1>Nothing selected</H1>" \
                  "<P>Select a channel group from the list or " \
                  "click <IMG SRC=\"" ":/edit_add.png\">" \
                  " to add a new channels group.</P></BODY></HTML>"));
        m_removeAction->setEnabled(false);
        m_propertiesAction->setEnabled(false);
    }
}

void FixtureManager::slotDoubleClicked(QTreeWidgetItem* item)
{
    if (item == NULL)
        return;

    const QVariant fxivar = item->data(KColumnName, PROP_ID);
    const QVariant grpvar = item->data(KColumnName, PROP_GROUP);

    if (fxivar.isValid() == true)
    {
        /* Double-click a fixture -> Fixture Properties, the same dialog as
           everywhere else (CONSOLIDATION_REVIEW #3); its definition and mode
           are a button in it, and "Definition & Mode..." in the menu. */
        if (m_doc->mode() != Doc::Operate)
        {
            if (Monitor *mon = Monitor::instance())
                mon->editFixtureProperties(fxivar.toUInt());
            else
                slotProperties();
        }
    }
    else if (grpvar.isValid() == true)
    {
        // Double-click a group -> open its editor
        FixtureGroup* grp = m_doc->fixtureGroup(grpvar.toUInt());
        if (grp != NULL)
            fixtureGroupSelected(grp);
    }
    // A universe or a power node just selects (slotSelectionChanged already
    // swaps the right pane to its view) — no extra double-click behaviour.
}

void FixtureManager::slotChannelsGroupDoubleClicked(QTreeWidgetItem*)
{
    slotChannelsGroupSelectionChanged();
    editChannelGroupProperties();
}

void FixtureManager::slotTabChanged(int index)
{
    // Toolbar composition is per-tab: the "Add" dropdown (fixture/RGB panel)
    // only makes sense on the fixtures tab; the Channel Groups tab gets its
    // own single "Add Channel Group..." button.
    const bool onChannelGroupsTab = (index == 1);
    m_addFixtureButtonAction->setVisible(onChannelGroupsTab == false);
    m_addChannelsGroupAction->setVisible(onChannelGroupsTab);

    if (index == 1)
    {
        updateChannelsGroupView();
        slotChannelsGroupSelectionChanged();
    }
    else if (index == 2)
    {
        updateRDMView();
    }
    else
    {
        updateView();
        slotSelectionChanged();
    }

    m_currentTabIndex = index;
}

void FixtureManager::slotFixtureItemExpanded()
{
    m_fixtures_tree->header()->resizeSections(QHeaderView::ResizeToContents);
}

void FixtureManager::slotDisplayFixtureInfo(QString &info)
{
    m_info->setText(info);
}

bool FixtureManager::selectFixture(quint32 id)
{
    QTreeWidgetItem *item = m_fixtures_tree->fixtureItem(id);
    if (item == NULL)
        return false;
    for (QTreeWidgetItem *p = item->parent(); p != NULL; p = p->parent())
        p->setExpanded(true);
    m_fixtures_tree->clearSelection();
    m_fixtures_tree->setCurrentItem(item);
    m_fixtures_tree->scrollToItem(item);
    return true;
}

void FixtureManager::selectedRows(QList<quint32> &fixtures, QList<quint32> &groups) const
{
    fixtures.clear();
    groups.clear();
    for (QTreeWidgetItem *item : m_fixtures_tree->selectedItems())
    {
        const QVariant gv = item->data(KColumnName, PROP_GROUP);
        if (gv.isValid())
        {
            if (m_doc->fixtureGroup(gv.toUInt()) != NULL && !groups.contains(gv.toUInt()))
                groups << gv.toUInt();
            continue;
        }
        // A fixture row (a head row is its fixture's).
        const QVariant fv = item->data(KColumnName, PROP_ID);
        if (fv.isValid() && m_doc->fixture(fv.toUInt()) != NULL && !fixtures.contains(fv.toUInt()))
            fixtures << fv.toUInt();
    }
}

QList<quint32> FixtureManager::duplicate(const QList<quint32> &fixtures, const QList<quint32> &groups)
{
    /* N2 (outputpatch.h, review 16 F2): one marking scope for duplicate and paste of several --
       all Show only before a non-network output is held. */
    InputOutputMap::ShowOnlyMarks showOnlyMarks(m_doc->inputOutputMap());
    if (m_doc->mode() != Doc::Design)
        return QList<quint32>();
    if (!fixtures.isEmpty() && !ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Duplicate fixtures")))
        return QList<quint32>();
    QList<quint32> made;
    QList<quint32> madeGroups;
    /* A fixture: a new one like it -- definition, mode, power, rules --
       unpatched, in the Inventory, named on ("Spot #2"). Patch it from
       there. */
    for (quint32 fid : fixtures)
    {
        Fixture *src = m_doc->fixture(fid);
        if (src == NULL)
            continue;
        QByteArray xml;
        {
            QXmlStreamWriter w(&xml);
            w.writeStartDocument();
            src->saveXML(&w);
            w.writeEndDocument();
        }
        QXmlStreamReader r(xml);
        while (!r.atEnd() && !r.isStartElement())
            r.readNext();
        Fixture *fx = new Fixture(m_doc);
        if (!r.isStartElement() || !fx->loadXML(r, m_doc, m_doc->fixtureDefCache()))
        {
            delete fx;
            continue;
        }
        fx->setPatched(false);
        fx->setAddressClash(false);
        fx->setUniverse(0);
        fx->setAddress(0);
        fx->setName(m_doc->uniqueFixtureName(src->name()));
        if (!m_doc->addFixture(fx))
        {
            delete fx;
            continue;
        }
        made << fx->id();
    }
    // A group: the same fixtures, laid out the same, in the same folder.
    for (quint32 gid : groups)
    {
        FixtureGroup *src = m_doc->fixtureGroup(gid);
        if (src == NULL)
            continue;
        FixtureGroup *grp = new FixtureGroup(m_doc);
        grp->copyFrom(src);
        grp->setPath(src->path());
        grp->setName(Doc::nextUniqueName(src->name(), [this](const QString &n) {
            foreach (FixtureGroup *g, m_doc->fixtureGroups())
                if (g->name() == n)
                    return true;
            return false;
        }));
        if (!m_doc->addFixtureGroup(grp))
        {
            delete grp;
            continue;
        }
        madeGroups << grp->id();
    }
    if (!made.isEmpty() || !madeGroups.isEmpty())
    {
        m_fixtures_tree->updateTree();
        m_doc->setModified();
        // All of it one ⌘Z: the copies go, with whatever patched them since.
        recordMade(m_doc, made, madeGroups, fixtures, groups);
    }
    // The new fixtures selected, to patch or rename next.
    if (!made.isEmpty())
    {
        m_fixtures_tree->clearSelection();
        for (quint32 id : made)
            if (QTreeWidgetItem *item = m_fixtures_tree->fixtureItem(id))
            {
                for (QTreeWidgetItem *p = item->parent(); p != NULL; p = p->parent())
                    p->setExpanded(true);
                item->setSelected(true);
                m_fixtures_tree->setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
            }
        // Only as far as needed: the view stays where it was.
        m_fixtures_tree->scrollToRow(m_fixtures_tree->currentItem());
    }
    else if (!madeGroups.isEmpty())
        revealRows(QList<quint32>(), madeGroups);
    return made;
}

void FixtureManager::duplicateSelection()
{
    QList<quint32> fixtures, groups;
    selectedRows(fixtures, groups);
    duplicate(fixtures, groups);
}

void FixtureManager::copySelection()
{
    selectedRows(m_copiedFixtures, m_copiedGroups);
}

void FixtureManager::pasteCopied()
{
    duplicate(m_copiedFixtures, m_copiedGroups);
}

void FixtureManager::slotFixturesSearchChanged(const QString &text)
{
    m_fixtures_tree->setTextFilter(text);
}

void FixtureManager::selectGroup(quint32 id)
{
    // Groups may sit in folders: look through the whole tree.
    QList<QTreeWidgetItem *> todo;
    for (int i = 0; i < m_fixtures_tree->topLevelItemCount(); i++)
        todo << m_fixtures_tree->topLevelItem(i);
    while (!todo.isEmpty())
    {
        QTreeWidgetItem *item = todo.takeFirst();
        QVariant var = item->data(KColumnName, PROP_GROUP);
        if (var.isValid() && var.toUInt() == id)
        {
            for (QTreeWidgetItem *p = item->parent(); p != NULL; p = p->parent())
                p->setExpanded(true);
            m_fixtures_tree->setCurrentItem(item);
            m_fixtures_tree->scrollToItem(item);
            slotSelectionChanged();
            return;
        }
        for (int c = 0; c < item->childCount(); c++)
            todo << item->child(c);
    }
}

QString FixtureManager::fixtureInfoStyleSheetHeader()
{
    QString info;

    QPalette pal;
    QColor hlBack(pal.color(QPalette::Highlight));
    QColor hlText(pal.color(QPalette::HighlightedText));

    info += "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.01 Transitional//EN\">";
    info += "<HTML><HEAD></HEAD><STYLE>";
    info += QString(".hilite {" \
                    "	background-color: %1;" \
                    "	color: %2;" \
                    "	font-size: x-large;" \
                    "}").arg(hlBack.name()).arg(hlText.name());
    info += QString(".subhi {" \
                    "	background-color: %1;" \
                    "	color: %2;" \
                    "	font-weight: bold;" \
                    "}").arg(hlBack.name()).arg(hlText.name());
    info += QString(".emphasis {" \
                    "	font-weight: bold;" \
                    "}");
    info += QString(".tiny {"\
                    "   font-size: small;" \
                    "}");
    info += QString(".author {" \
                    "	font-weight: light;" \
                    "	font-style: italic;" \
                    "   text-align: right;" \
                    "   font-size: small;"  \
                    "}");
    info += "</STYLE>";
    return info;
}

QString FixtureManager::fixtureInfo(const Fixture *fixture) const
{
    QString info;

    QString title("<TR><TD CLASS='hilite' COLSPAN='3'>%1</TD></TR>");
    QString subTitle("<TR><TD CLASS='subhi' COLSPAN='3'>%1</TD></TR>");
    QString genInfo("<TR><TD CLASS='emphasis'>%1</TD><TD COLSPAN='2'>%2</TD></TR>");

    /********************************************************************
     * General info
     ********************************************************************/

    info += "<TABLE COLS='3' WIDTH='100%'>";

    if (fixture == NULL)
    {
        info += "</TABLE>";
        return info;
    }

    // Fixture title
    info += title.arg(fixture->name());

    const QLCFixtureDef* fixtureDef = fixture->fixtureDef();
    const QLCFixtureMode* fixtureMode = fixture->fixtureMode();

    if (fixtureDef != NULL && fixtureMode != NULL)
    {
        // Manufacturer
        info += genInfo.arg(tr("Manufacturer")).arg(fixtureDef->manufacturer());
        info += genInfo.arg(tr("Model")).arg(fixtureDef->model());
        info += genInfo.arg(tr("Mode")).arg(fixtureMode->name());
        info += genInfo.arg(tr("Type")).arg(fixtureDef->typeToString(fixtureDef->type()));
        info += genInfo.arg(tr("Definition")).arg(fixtureDef->sourceDescription());
    }

    // Connection (only worth stating when it isn't plain DMX)
    if (fixture->connection() == Fixture::Network)
        info += genInfo.arg(tr("Connection")).arg(fixture->ipAddress().isEmpty()
                                ? tr("Network (no IP set)")
                                : tr("Network, unicast to %1").arg(fixture->ipAddress()));

    if (fixture->isPatched())
    {
        // Universe
        info += genInfo.arg(tr("Universe")).arg(fixture->universe() + 1);

        // Address
        QString range = QString("%1 - %2").arg(fixture->address() + 1).arg(fixture->address() + fixture->channels());
        info += genInfo.arg(tr("Address Range")).arg(range);
    }
    else
    {
        info += genInfo.arg(tr("Patch")).arg(tr("Unpatched -- in the inventory"));
    }

    // Channels
    info += genInfo.arg(tr("Channels")).arg(fixture->channels());

    if (fixture->isPatched())
    {
        // Binary address
        QString binaryStr = QString("%1").arg(fixture->address() + 1, 10, 2, QChar('0'));
        QString dipTable("<TABLE COLS='33' cellspacing='0'><TR><TD COLSPAN='33'><IMG SRC=\"" ":/ds_top.png\"></TD></TR>");
        dipTable += "<TR><TD><IMG SRC=\"" ":/ds_border.png\"></TD><TD><IMG SRC=\"" ":/ds_border.png\"></TD>";
        for (int i = 9; i >= 0; i--)
        {
            if (binaryStr.at(i) == '0')
                dipTable += "<TD COLSPAN='3'><IMG SRC=\"" ":/ds_off.png\"></TD>";
            else
                dipTable += "<TD COLSPAN='3'><IMG SRC=\"" ":/ds_on.png\"></TD>";
        }
        dipTable += "<TD><IMG SRC=\"" ":/ds_border.png\"></TD></TR>";
        dipTable += "<TR><TD COLSPAN='33'><IMG SRC=\"" ":/ds_bottom.png\"></TD></TR>";
        dipTable += "</TABLE>";

        info += genInfo.arg(tr("Binary Address (DIP)"))
                .arg(QString("%1").arg(dipTable));
    }

    /********************************************************************
     * Channels
     ********************************************************************/

    // Title row
    info += QString("<TR><TD CLASS='subhi'>%1</TD>").arg(tr("Channel"));
    info += QString("<TD CLASS='subhi'>%1</TD>").arg(tr("DMX"));
    info += QString("<TD CLASS='subhi'>%1</TD></TR>").arg(tr("Name"));

    // Fill table with the fixture's channels
    for (quint32 ch = 0; ch < fixture->channels(); ch++)
    {
        QString chInfo("<TR><TD>%1</TD><TD>%2</TD><TD>%3</TD></TR>");
        info += chInfo.arg(ch + 1)
                .arg(fixture->isPatched() ? QString::number(fixture->address() + ch + 1)
                                          : QString::fromUtf8("\xE2\x80\x94"))
                .arg(fixture->channel(ch)->name());
    }

    /********************************************************************
     * Extended device information
     ********************************************************************/

    if (fixtureMode != NULL)
    {
        const QLCPhysical physical = fixtureMode->physical();
        info += title.arg(tr("Physical"));

        // In the person's unit (Settings -> Units), what the file holds after.
        typedef MeasurementUnits MU;
        const MU::LengthUnit unit = MU::preferredLength();
        const MU::WeightUnit wunit = MU::weightUnitFor(unit);
        auto len = [unit](int mm) {
            return unit == MU::Millimetres ? MU::formatLength(mm, unit)
                   // units-ok: the whole millimetres the file keeps, beside the preferred unit
                   : QStringLiteral("%1 (%2 mm)").arg(MU::formatLength(mm, unit)).arg(mm);
        };
        QString W("%1W");
        info += genInfo.arg(tr("Width")).arg(len(physical.width()));
        info += genInfo.arg(tr("Height")).arg(len(physical.height()));
        info += genInfo.arg(tr("Depth")).arg(len(physical.depth()));
        info += genInfo.arg(tr("Weight")).arg(wunit == MU::Kilograms
                ? MU::formatWeight(physical.weight(), wunit)
                : QStringLiteral("%1 (%2)").arg(MU::formatWeight(physical.weight(), wunit),
                                                MU::formatWeight(physical.weight(), MU::Kilograms)));
        info += genInfo.arg(tr("Power consumption")).arg(W.arg(physical.powerConsumption()));
        info += genInfo.arg(tr("DMX Connector")).arg(physical.dmxConnector());

        // Bulb
        QString K("%1K");
        QString lm("%1lm");
        info += subTitle.arg(tr("Bulb"));
        info += genInfo.arg(tr("Type")).arg(physical.bulbType());
        info += genInfo.arg(tr("Luminous Flux")).arg(lm.arg(physical.bulbLumens()));
        info += genInfo.arg(tr("Colour Temperature")).arg(K.arg(physical.bulbColourTemperature()));

        // Lens
        QString angle1("%1&deg;");
        QString angle2("%1&deg; &ndash; %2&deg;");

        info += subTitle.arg(tr("Lens"));
        info += genInfo.arg(tr("Name")).arg(physical.lensName());

        const Fixture::EffectiveBeam eb = fixture->effectiveBeam();
        if (eb.lensAssumed)
        {
            info += genInfo.arg(tr("Beam Angle")).arg(Fixture::assumedText(eb.lensMax, true));
        }
        else if (physical.lensDegreesMin() == physical.lensDegreesMax())
        {
            info += genInfo.arg(tr("Beam Angle"))
                .arg(angle1.arg(physical.lensDegreesMin()));
        }
        else
        {
            info += genInfo.arg(tr("Beam Angle"))
                .arg(angle2.arg(physical.lensDegreesMin())
                .arg(physical.lensDegreesMax()));
        }
        if (physical.lensBeamsPerHead() > 1)
            info += genInfo.arg(tr("Beams per Head"))
                .arg(physical.lensBeamsPerHead());

        // Focus
        QString frange("%1&deg;");
        info += subTitle.arg(tr("Head(s)"));
        info += genInfo.arg(tr("Type")).arg(physical.focusType());
        info += genInfo.arg(tr("Pan Range")).arg(eb.panAssumed ? Fixture::assumedText(eb.panMax, true)
                                                               : frange.arg(physical.focusPanMax()));
        info += genInfo.arg(tr("Tilt Range")).arg(eb.tiltAssumed ? Fixture::assumedText(eb.tiltMax, true)
                                                                 : frange.arg(physical.focusTiltMax()));
        if (physical.layoutSize() != QSize(1, 1))
        {
            info += genInfo.arg(tr("Layout"))
                           .arg(QString("%1 x %2").arg(physical.layoutSize().width()).arg(physical.layoutSize().height()));
        }
    }

    // HTML document & table closure
    info += "</TABLE>";

    if (fixtureDef != NULL)
    {
        info += "<HR>";
        info += "<DIV CLASS='author' ALIGN='right'>";
        info += tr("Fixture definition author: ") + fixtureDef->author();
        info += "</DIV>";
    }

    return info;
}

QString FixtureManager::channelsGroupInfoStyleSheetHeader()
{
    QString info;

    QPalette pal;
    QColor hlBack(pal.color(QPalette::Highlight));
    QColor hlBackSmall(pal.color(QPalette::Shadow));
    QColor hlText(pal.color(QPalette::HighlightedText));

    info += "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.01 Transitional//EN\">";
    info += "<HTML><HEAD></HEAD><STYLE>";
    info += QString(".hilite {" \
                    "	background-color: %1;" \
                    "	color: %2;" \
                    "	font-size: x-large;" \
                    "}").arg(hlBack.name()).arg(hlText.name());
    info += QString(".subhi {" \
                    "	background-color: %1;" \
                    "	color: %2;" \
                    "	font-weight: bold;" \
                    "}").arg(hlBackSmall.name()).arg(hlText.name());
    info += QString(".emphasis {" \
                    "	font-weight: bold;" \
                    "}");
    info += QString(".tiny {"\
                    "   font-size: small;" \
                    "}");
    info += "</STYLE>";
    return info;
}

QString FixtureManager::channelsGroupInfo(const ChannelsGroup *channelsGroup) const
{
    QString info;

    info += "<TABLE COLS='3' WIDTH='100%'>";

    if (channelsGroup != NULL)
    {
        // Fixture title
        const QString title("<TR><TD CLASS='hilite' COLSPAN='3'><CENTER>%1</CENTER></TD></TR>");
        info += title.arg(channelsGroup->name());

        /********************************************************************
         * Channels
         ********************************************************************/

        // Title row
        info += QString("<TR><TD CLASS='subhi'>%1</TD>").arg(tr("Fixture"));
        info += QString("<TD CLASS='subhi'>%1</TD>").arg(tr("Channel"));
        info += QString("<TD CLASS='subhi'>%1</TD></TR>").arg(tr("Description"));

        foreach (const SceneValue value, channelsGroup->getChannels())
        {
            const Fixture *fixture = m_doc->fixture(value.fxi);
            if (fixture == NULL)
                continue;

            const QLCFixtureMode *mode = fixture->fixtureMode();
            const QString chInfo("<TR><TD>%1</TD><TD>%2</TD><TD>%3</TD></TR>");
            if (mode != NULL)
            {
                info += chInfo.arg(fixture->name()).arg(value.channel + 1)
                    .arg(mode->channels().at(value.channel)->name());
            }
            else
            {
                info += chInfo.arg(fixture->name()).arg(value.channel + 1)
                    .arg(QString(tr("Channel %1")).arg(value.channel));
            }
        }
    }

    // HTML document & table closure
    info += "</TABLE>";

    return info;
}

/*****************************************************************************
 * Menu, toolbar and actions
 *****************************************************************************/

void FixtureManager::initActions()
{
    // Fixture actions
    m_addAction = new QAction(QIcon(":/edit_add.png"),
                              tr("Add Fixture…"), this);
    connect(m_addAction, &QAction::triggered, this, &FixtureManager::addFixture);

    m_addInventoryAction = new QAction(QIcon(":/edit_add.png"),
                              tr("Add to Inventory…"), this);
    m_addInventoryAction->setToolTip(tr("Stage a fixture in the inventory: it can be placed and "
                                        "grouped in the Studio now and given a universe and "
                                        "address later"));
    connect(m_addInventoryAction, &QAction::triggered, this, &FixtureManager::addToInventory);
    // Same Design-only gating as "Add fixture...": mirror it rather than
    // threading a second action through every branch of slotModeChanged().
    connect(m_addAction, &QAction::changed, this, [this]() {
        m_addInventoryAction->setEnabled(m_addAction->isEnabled());
        m_patchInventoryAction->setEnabled(m_addAction->isEnabled());
    });
    m_patchInventoryAction = new QAction(tr("Patch Inventory…"), this);
    m_patchInventoryAction->setToolTip(tr("Give the staged fixtures a real universe and address"));
    connect(m_patchInventoryAction, &QAction::triggered, this, [this]() { patchInventory(); });

    m_addRGBAction = new QAction(QIcon(":/rgbpanel.png"),
                              tr("Add RGB Panel…"), this);
    connect(m_addRGBAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddRGBPanel()));

    // Channel Groups tab's own creation action — split out from m_addAction
    // (see m_addChannelsGroupAction's declaration) so the toolbar never
    // shows the wrong label for the active tab.
    m_addChannelsGroupAction = new QAction(QIcon(":/edit_add.png"),
                              tr("Add Channel Group…"), this);
    connect(m_addChannelsGroupAction, &QAction::triggered, this, &FixtureManager::addChannelsGroup);

    m_removeAction = new QAction(QIcon(":/edit_remove.png"),
                                 tr("Delete…"), this);
    connect(m_removeAction, SIGNAL(triggered(bool)),
            this, SLOT(slotRemove()));

    m_propertiesAction = new QAction(QIcon(":/configure.png"),
                                     tr("Fixture Properties…"), this);
    connect(m_propertiesAction, SIGNAL(triggered(bool)),
            this, SLOT(slotProperties()));

    m_testAction = new QAction(QIcon(":/fixture.png"),
                               tr("Test Fixture…"), this);
    m_testAction->setEnabled(false);
    connect(m_testAction, SIGNAL(triggered(bool)),
            this, SLOT(slotTestFixture()));

    m_locateAction = new QAction(QIcon(":/fixture.png"), tr("Locate"), this);
    m_locateAction->setToolTip(tr("Flash this fixture at full intensity 3 times "
                                  "to identify it on the rig."));
    m_locateAction->setEnabled(false);
    connect(m_locateAction, &QAction::triggered, this, &FixtureManager::slotLocateFixture);

    m_resetAction = new QAction(QIcon(":/fixture.png"), tr("Reset"), this);
    m_resetAction->setToolTip(tr("Send this fixture's reset command (only shown "
                                 "when its definition has one)."));
    m_resetAction->setEnabled(false);
    connect(m_resetAction, &QAction::triggered, this, &FixtureManager::slotResetFixture);

    /* Named "Channels Fade Configuration" it read as fade-only, so the channel
       MODIFIER column -- the tool that remaps a channel's DMX values on the way
       out, e.g. an LM70 whose 0-127 is intensity and 128-255 is strobe -- was
       effectively unfindable. Same dialog, honest name. */
    m_fadeConfigAction = new QAction(QIcon(":/fade.png"),
                                     tr("Channel Behaviour && Modifiers…"), this);
    m_fadeConfigAction->setToolTip(
        tr("Per-channel fade behaviour (HTP/LTP, can-fade) and value modifier "
           "curves, which remap a channel's DMX values as they are sent."));
    connect(m_fadeConfigAction, SIGNAL(triggered(bool)),
            this, SLOT(slotFadeConfig()));

    // Group actions
    m_groupAction = new QAction(QIcon(":/group.png"),
                                tr("Add Fixture to Group…"), this);
    m_groupAction->setToolTip(tr(
        "Add the selected fixtures and groups to an existing group (a group "
        "comes in as a block), or make a new group of them: click the "
        "dropdown arrow and pick \"New Fixture Group from Selection…\" at "
        "the top of the list."));

    m_unGroupAction = new QAction(QIcon(":/ungroup.png"),
                                tr("Remove from Group"), this);
    connect(m_unGroupAction, SIGNAL(triggered(bool)),
            this, SLOT(slotUnGroup()));

    m_newGroupAction = new QAction(tr("New Group…"), this);

    m_moveUpAction = new QAction(QIcon(":/up.png"),
                                 tr("Move Channel Group Up…"), this);
    m_moveUpAction->setEnabled(false);
    connect(m_moveUpAction, SIGNAL(triggered(bool)),
            this, SLOT(slotMoveGroupUp()));

    m_moveDownAction = new QAction(QIcon(":/down.png"),
                                 tr("Move Channel Group Down…"), this);
    m_moveDownAction->setEnabled(false);
    connect(m_moveDownAction, SIGNAL(triggered(bool)),
            this, SLOT(slotMoveGroupDown()));

    m_importAction = new QAction(QIcon(":/fileimport.png"),
                                 tr("Import Fixtures…"), this);
    connect(m_importAction, SIGNAL(triggered(bool)),
            this, SLOT(slotImport()));

    m_exportAction = new QAction(QIcon(":/fileexport.png"),
                                 tr("Export Fixtures…"), this);

    connect(m_exportAction, SIGNAL(triggered(bool)),
            this, SLOT(slotExport()));

    m_remapAction = new QAction(QIcon(":/remap.png"),
                               tr("Remap Fixtures…"), this);
    connect(m_remapAction, SIGNAL(triggered(bool)),
            this, SLOT(slotRemap()));

    m_patchListAction = new QAction(QIcon(":/fileexport.png"), tr("Patch List…"), this);
    m_patchListAction->setToolTip(tr("Every fixture's patch, output and mount: copy it, save it as CSV, XLSX or PDF, or print fixture labels"));
    connect(m_patchListAction, &QAction::triggered, this, &FixtureManager::slotPatchList);

    // Icon-less, matching ConnectionsTree::appendUniversalMenuActions()'s
    // "Collapse/Expand everything below" -- expand/collapse-all is a tree-
    // state toggle, not an add/remove of anything, so it shouldn't borrow
    // edit_add/edit_remove's create/delete iconography.
    m_expandAllAction = new QAction(tr("Expand All"), this);
    connect(m_expandAllAction, &QAction::triggered, this,
            [this]() { if (m_fixtures_tree) m_fixtures_tree->expandAll(); });

    m_collapseAllAction = new QAction(tr("Collapse All"), this);
    connect(m_collapseAllAction, &QAction::triggered, this,
            [this]() { if (m_fixtures_tree) m_fixtures_tree->collapseAll(); });

    /* Workspace levels (WORKSPACE_LEVELS.md §2): at Student the tab shows the
       rig and selects from it (course 1.1 to 2.3); patching and the rig's
       paperwork are Standard's, greyed with the level's words. */
    ShowLevel *lv = ShowLevel::instance();
    for (QAction *a : { m_addAction, m_addInventoryAction, m_patchInventoryAction, m_addRGBAction,
                        m_removeAction })
        lv->bind(a, QStringLiteral("fixtures.inventory"));
    // Making and editing groups (the head-layout grid's too) is Standard's:
    // a class works with the groups its show has (L3).
    for (QAction *a : { m_groupAction, m_unGroupAction, m_newGroupAction })
        lv->bind(a, QStringLiteral("fixtures.groups"));
    // The patch list and Channel Behaviour… are in the Fixtures menu, which
    // folds them to its More line at Student (fixtures.tools).
}

void FixtureManager::updateGroupMenu()
{
    if (m_groupMenu == NULL)
    {
        m_groupMenu = new QMenu(this);
        connect(m_groupMenu, SIGNAL(triggered(QAction*)),
                this, SLOT(slotGroupSelected(QAction*)));
    }

    /* The menu's own actions go: removeAction() only took them off, so
       each refresh left a set behind (1,323 per show open). Later, not
       now: picking a group in this menu changes the group, which refreshes
       the menu from inside the action's own trigger. */
    foreach (QAction* a, m_groupMenu->actions())
    {
        m_groupMenu->removeAction(a);
        if (a->parent() == m_groupMenu)
            a->deleteLater();
    }

    /* First, a new group of what is picked -- fixtures and groups together,
       each group a block -- the one entry with no data (slotGroupSelected()).
       At the end it was below the screen in a show with many groups. */
    QAction *made = m_groupMenu->addAction(ContextMenus::createGroupFromSelectionText());
    made->setObjectName(QStringLiteral("groupMenuCreateFromSelection"));
    if (m_doc->fixtureGroups().isEmpty() == false)
        m_groupMenu->addSeparator();

    // Then every fixture group, with valid data().
    foreach (FixtureGroup* grp, m_doc->fixtureGroups())
    {
        QAction* a = m_groupMenu->addAction(grp->name());
        a->setData((qulonglong) grp);
    }

    // Put the group menu to the group action
    m_groupAction->setMenu(m_groupMenu);
}

void FixtureManager::initToolBar()
{
    QToolBar* toolbar = new QToolBar(tr("Fixture manager"), this);
    m_toolbar = toolbar;
    toolbar->setFloatable(false);
    toolbar->setMovable(false);
    // Was falling back to the platform default (unset here) — with the
    // default TextUnderIcon label mode and several long action labels
    // ("Channels Fade Configuration"), that made the whole toolbar
    // untenably wide. Matches showtimelineeditor.cpp's existing 20x20,
    // extended here to the other manager toolbars that never set one.
    toolbar->setIconSize(QSize(20, 20));
    layout()->setMenuBar(toolbar);
    // On show in the main window's top bar while this is the current tab.
    MainBar::registerTabTools(this, toolbar);

    // Trimmed to creation-only actions (2026-09-03 modernization pass):
    // Properties/Test/Remove/Ungroup/Move Up/Down are all selection- or
    // row-dependent, so they now live only in the tree context menus
    // (slotContextMenuRequested() / slotChannelGroupContextMenuRequested()),
    // matching Connections/Devices' toolbar-free convention. Import/Export/
    // Remap/Fade Configuration are document-wide, not row-dependent either —
    // those moved to App's "Fixtures" menu bar entry (populateFixturesMenu()).
    // Expand/Collapse-all moved into the fixture tree's context menu.
    // "Add fixture to group..." (m_groupAction) is also selection-dependent
    // (it assigns THIS selection to an existing group) -- dropped from the
    // toolbar too, staying only in the fixture context menu. Group CREATION
    // moved off this toolbar entirely, onto the Fixture Groups root/a group
    // folder's own right-click ("New Group...", see
    // slotContextMenuRequested()) instead of a menu-bar/toolbar action.

    // "Add" dropdown (Add Fixture.../Add RGB panel...) — consolidates what
    // used to be two separate always-visible buttons. Fixtures-tab only;
    // hidden on the Channel Groups tab in favor of m_addChannelsGroupAction.
    QToolButton* addBtn = new QToolButton(toolbar);
    addBtn->setText(tr("Add"));
    addBtn->setIcon(QIcon(":/edit_add.png"));
    addBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    addBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu* addMenu = new QMenu(addBtn);
    addMenu->addAction(m_addAction);
    addMenu->addAction(m_addInventoryAction);
    addMenu->addAction(m_patchInventoryAction);
    addMenu->addAction(m_addRGBAction);
    addBtn->setMenu(addMenu);
    m_addFixtureButtonAction = toolbar->addWidget(addBtn);

    // addBtn is a plain QToolButton, not an action-backed toolbar button, so
    // it doesn't automatically gray out when its menu's actions do (e.g.
    // Operate mode, via slotModeChanged()) -- mirror m_addAction's enabled
    // state onto it explicitly. m_addAction and m_addRGBAction are always
    // enabled/disabled together in slotModeChanged(), so tracking either is
    // equivalent.
    connect(m_addAction, &QAction::changed, addBtn, [addBtn, this]() {
        addBtn->setEnabled(m_addAction->isEnabled());
    });
    addBtn->setEnabled(m_addAction->isEnabled());

    toolbar->addAction(m_addChannelsGroupAction);

    // The stock QLC+ toolbar (Q78), for the Classic QLC+ view: each button
    // a QToolButton on the shared action, so hiding the button never hides
    // the action in the menus that also hold it.
    {
        auto button = [this, toolbar](QAction *a) {
            if (a == nullptr)
                return;
            QToolButton *b = new QToolButton(toolbar);
            b->setDefaultAction(a);
            b->setToolButtonStyle(Qt::ToolButtonIconOnly);   // QLC+'s toolbar: icons, names in tooltips
            QAction *w = toolbar->addWidget(b);
            w->setVisible(false);
            m_classicToolbarActions << w;
        };
        auto separator = [this, toolbar]() {
            QAction *s = toolbar->addSeparator();
            s->setVisible(false);
            m_classicToolbarActions << s;
        };
        button(m_addAction);
        button(m_addRGBAction);
        button(m_removeAction);
        button(m_propertiesAction);
        button(m_fadeConfigAction);
        separator();
        button(m_groupAction);
        button(m_unGroupAction);
        separator();
        button(m_moveUpAction);
        button(m_moveDownAction);
        separator();
        button(m_importAction);
        button(m_exportAction);
        button(m_remapAction);
    }

    // Initial per-tab visibility: the fixtures tab (index 0) is active at
    // startup, and slotTabChanged() isn't guaranteed to fire before this
    // (its QTabWidget::currentChanged connection is only made once both
    // tabs already exist in initDataView(), called after this).
    m_addChannelsGroupAction->setVisible(false);

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();
}

void FixtureManager::setClassicToolbar(bool classic)
{
    for (QAction *a : m_classicToolbarActions)
        a->setVisible(classic);
    if (m_addFixtureButtonAction != nullptr)
        m_addFixtureButtonAction->setVisible(!classic);
}

void FixtureManager::applyToolbarLabelMode()
{
    // Mirror App::TabLabelMode: 0 = Icon+Text (-> text under icon),
    // 1 = Icons only, 2 = Text only. Same "workspace/tabLabelMode" setting.
    Qt::ToolButtonStyle style = Qt::ToolButtonTextUnderIcon;
    const int mode = QSettings().value(QStringLiteral("workspace/tabLabelMode"), 0).toInt();
    if (mode == 1)
        style = Qt::ToolButtonIconOnly;
    else if (mode == 2)
        style = Qt::ToolButtonTextOnly;

    if (m_toolbar)
        m_toolbar->setToolButtonStyle(style);
}

void FixtureManager::populateFixturesMenu(QMenu *menu)
{
    menu->addAction(m_importAction);
    menu->addAction(m_exportAction);
    menu->addAction(m_remapAction);
    menu->addAction(m_patchListAction);
    menu->addSeparator();
    menu->addAction(m_fadeConfigAction);
}

void FixtureManager::slotPatchList()
{
    PatchListDialog dlg(m_doc, this);
    dlg.exec();
}

void FixtureManager::addFixture()
{
    // With the Inventory root selected, "Add fixture" means add to the inventory:
    // asking for a universe and address there is exactly what you are avoiding.
    QTreeWidgetItem *current = m_fixtures_tree->currentItem();
    const bool inInventory = current != NULL
                          && current->data(KColumnName, PROP_INVENTORY).isValid();
    addFixtureImpl(inInventory);
}

void FixtureManager::addToInventory()
{
    addFixtureImpl(true);
}

void FixtureManager::returnToInventory(const QList<quint32> &fixtureIds)
{
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Release the address of %n fixture(s)", "", fixtureIds.size())))
        return;
    if (QMessageBox::question(this, tr("Return to inventory"),
            tr("Release the universe and address of %n fixture(s)?\n\n"
               "They stay in the show -- placement, groups and looks are kept -- but stop "
               "sending DMX until they are patched again.", "", fixtureIds.size()),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    int done = 0;
    foreach (quint32 fid, fixtureIds)
        if (m_doc->unpatchFixture(fid))
            done++;
    if (done > 0)
        updateView();
}

void FixtureManager::patchInventory(const QList<quint32> &fixtureIds)
{
    patchOrReaddress(fixtureIds);
}

void FixtureManager::patchOrReaddress(const QList<quint32> &fixtureIds, quint32 universe)
{
    PatchInventoryDialog dlg(m_doc, fixtureIds, this);
    if (universe != UINT_MAX)
        dlg.placeRows(universe, 0, false);
    if (dlg.exec() == QDialog::Accepted)
        updateView();
}

void FixtureManager::slotFixturesDroppedOnUniverse(const QList<quint32> &fixtureIds, quint32 universe)
{
    /* "clean ways to assign fixtures into universes": dragged onto a universe,
       they are proposed packed into its first free channels -- reviewed and
       applied in the Patch dialog, not moved behind the LD's back. */
    patchOrReaddress(fixtureIds, universe);
}

void FixtureManager::addFixtureImpl(bool inventory, quint32 likeFixture, const QString &manufacturer)
{
    // The group the new fixtures join: the selected fixture's group, or the
    // selected group itself.
    FixtureGroup* addToGroup = NULL;
    QTreeWidgetItem* current = m_fixtures_tree->currentItem();
    if (current != NULL)
    {
        if (current->parent() != NULL)
        {
            // Fixture selected
            QVariant var = current->parent()->data(KColumnName, PROP_GROUP);
            if (var.isValid() == true)
                addToGroup = m_doc->fixtureGroup(var.toUInt());
        }
        else
        {
            // Group selected
            QVariant var = current->data(KColumnName, PROP_GROUP);
            if (var.isValid() == true)
                addToGroup = m_doc->fixtureGroup(var.toUInt());
        }
    }

    if (inventory ? !ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Add fixtures to the Inventory"))
                  : !ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Add fixtures to the patch")))
        return;
    const QList<quint32> created =
        FixtureCreator::addFromDialog(this, m_doc, inventory, m_ctxUniverse, addToGroup,
                                      m_doc->fixture(likeFixture), manufacturer);
    if (created.isEmpty())
        return;

    updateView();
    QTreeWidgetItem* selectItem = m_fixtures_tree->fixtureItem(created.last());
    if (selectItem != NULL)
        m_fixtures_tree->setCurrentItem(selectItem);
}

void FixtureManager::addChannelsGroup()
{
    ChannelsGroup *group = new ChannelsGroup(m_doc);

    AddChannelsGroup cs(this, m_doc, group);
    if (cs.exec() == QDialog::Accepted)
    {
        qDebug() << "Channels group added. Count: " << group->getChannels().count();
        m_doc->addChannelsGroup(group, group->id());
        updateChannelsGroupView();
    }
    else
        delete group;
}

void FixtureManager::slotAddRGBPanel()
{
    /* N2 (outputpatch.h, review 16 F2): one marking scope for an RGB panel's fixtures --
       all Show only before a non-network output is held. */
    InputOutputMap::ShowOnlyMarks showOnlyMarks(m_doc->inputOutputMap());
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Add an RGB panel to the patch")))
        return;
    AddRGBPanel rgb(this, m_doc);
    if (rgb.exec() == QDialog::Accepted)
    {
        int rows = rgb.rows();
        int columns = rgb.columns();
        Fixture::Components components = rgb.components();

        FixtureGroup *grp = new FixtureGroup(m_doc);
        Q_ASSERT(grp != NULL);
        grp->setName(rgb.name());
        QSize panelSize(columns, rows);
        grp->setSize(panelSize);
        m_doc->addFixtureGroup(grp);
        updateGroupMenu();

        int transpose = 0;
        if (rgb.direction() == AddRGBPanel::Vertical)
        {
        	int tmp = columns;
        	columns = rows;
        	rows = tmp;
        	transpose = 1;
        }

        QLCFixtureDef *rowDef = NULL;
        QLCFixtureMode *rowMode = NULL;
        quint32 address = (quint32)rgb.address();
        int uniIndex = rgb.universeIndex();
        int currRow = 0;
        int rowInc = 1;
        int xPosStart = 0;
        int xPosEnd = columns - 1;
        int xPosInc = 1;

        quint32 phyWidth = rgb.physicalWidth();
        quint32 phyHeight = rgb.physicalHeight() / rows;

        if (transpose)
        {
			if (rgb.orientation() == AddRGBPanel::TopRight ||
				rgb.orientation() == AddRGBPanel::BottomRight)
			{
				currRow = rows -1;
				rowInc = -1;
			}
			if (rgb.orientation() == AddRGBPanel::BottomRight ||
				rgb.orientation() == AddRGBPanel::BottomLeft)
			{
				xPosStart = columns - 1;
				xPosEnd = 0;
				xPosInc = -1;
			}
        }
        else
        {
			if (rgb.orientation() == AddRGBPanel::BottomLeft ||
				rgb.orientation() == AddRGBPanel::BottomRight)
			{
				currRow = rows -1;
				rowInc = -1;
			}
			if (rgb.orientation() == AddRGBPanel::TopRight ||
				rgb.orientation() == AddRGBPanel::BottomRight)
			{
				xPosStart = columns - 1;
				xPosEnd = 0;
				xPosInc = -1;
			}
        }

        for (int i = 0; i < rows; i++)
        {
            Fixture *fxi = new Fixture(m_doc);
            Q_ASSERT(fxi != NULL);
            fxi->setName(m_doc->uniqueFixtureName(tr("%1 - Row %2").arg(rgb.name()).arg(i + 1)));
            if (rowDef == NULL)
                rowDef = fxi->genericRGBPanelDef(columns, components, rgb.is16Bit());
            if (rowMode == NULL)
                rowMode = fxi->genericRGBPanelMode(rowDef, components, rgb.is16Bit(), phyWidth, phyHeight);
            fxi->setFixtureDefinition(rowDef, rowMode);

            // Check universe span
            if (address + fxi->channels() > 512)
            {
                if (!rgb.crossUniverse())
                {
                    uniIndex++;
                    address = 0;
                }
            }
            if (m_doc->inputOutputMap()->getUniverseID(uniIndex) == m_doc->inputOutputMap()->invalidUniverse())
            {
                m_doc->inputOutputMap()->addUniverse();
                m_doc->inputOutputMap()->startUniverses();
            }

            fxi->setUniverse(m_doc->inputOutputMap()->getUniverseID(uniIndex));
            if (address + fxi->channels() > 512)
                fxi->setCrossUniverse(rgb.crossUniverse());
            fxi->setAddress(address);
            if (!m_doc->addFixture(fxi, Fixture::invalidId(), rgb.crossUniverse()))
            {
                /* Refused there (another fixture, or channels the venue
                   keeps): the row goes in unpatched, keeping the address it
                   wanted, as a clashing fixture does on load. */
                fxi->setPatched(false);
                fxi->setAddressClash(true);
                if (!m_doc->addFixture(fxi))
                {
                    delete fxi;
                    currRow += rowInc;
                    continue;
                }
            }

            address += fxi->channels();
            if (address >= 512 && rgb.crossUniverse())
            {
                address -= 512;
                uniIndex++;
            }

            if (rgb.type() == AddRGBPanel::ZigZag)
            {
                int xPos = xPosStart;
                for (int h = 0; h < fxi->heads(); h++)
                {
                	if (transpose)
                		grp->assignHead(QLCPoint(currRow, xPos), GroupHead(fxi->id(), h));
                	else
                		grp->assignHead(QLCPoint(xPos, currRow), GroupHead(fxi->id(), h));
                    xPos += xPosInc;
                }
            }
            else if (rgb.type() == AddRGBPanel::Snake)
            {
                if (i%2 == 0)
                {
                    int xPos = xPosStart;
                    for (int h = 0; h < fxi->heads(); h++)
                    {
                    	if (transpose)
                    		grp->assignHead(QLCPoint(currRow, xPos), GroupHead(fxi->id(), h));
                    	else
                    		grp->assignHead(QLCPoint(xPos, currRow), GroupHead(fxi->id(), h));
                        xPos += xPosInc;
                    }
                }
                else
                {
                    int xPos = xPosEnd;
                    for (int h = 0; h < fxi->heads(); h++)
                    {
                    	if (transpose)
                    		grp->assignHead(QLCPoint(currRow, xPos), GroupHead(fxi->id(), h));
                    	else
                    		grp->assignHead(QLCPoint(xPos, currRow), GroupHead(fxi->id(), h));
                        xPos += (-xPosInc);
                    }
                }
            }
            currRow += rowInc;
        }

        updateView();
        m_doc->setModified();
    }
}

void FixtureManager::removeFixture()
{
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Remove the selected fixtures from the patch")))
        return;
    // Ask before deletion
    if (QMessageBox::question(this, tr("Delete Fixtures"),
                              tr("Do you want to delete the selected items?"),
                              QMessageBox::Yes, QMessageBox::No) == QMessageBox::No)
    {
        return;
    }

    QListIterator <QTreeWidgetItem*> it(m_fixtures_tree->selectedItems());

    // We put items to delete in sets,
    // so no segfault happens when the same fixture is selected twice
    QSet <quint32> groupsToDelete;
    QSet <quint32> fixturesToDelete;
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item(it.next());
        Q_ASSERT(item != NULL);

        // Is the item a fixture ?
        QVariant var = item->data(KColumnName, PROP_ID);
        if (var.isValid() == true)
            fixturesToDelete << var.toUInt();
        else
        {
            // Is the item a fixture group ?
            var = item->data(KColumnName, PROP_GROUP);
            if (var.isValid() == true)
                groupsToDelete << var.toUInt();
        }
    }

    // delete fixture groups
    foreach (quint32 id, groupsToDelete)
        m_doc->deleteFixtureGroup(id);

    // delete fixtures
    foreach (quint32 id, fixturesToDelete)
    {
        /** @todo This is REALLY bogus here, since Fixture or Doc should do
            this. However, FixtureManager is the only place to destroy fixtures,
            so it's rather safe to reset the fixture's address space here. */
        Fixture* fxi = m_doc->fixture(id);
        if (fxi == NULL)
        {
            /* A selected row's id no longer matching a live fixture means
               something else removed it (or the selection went stale)
               between building this set and getting here -- there is
               nothing left to reset or delete for it, so this used to be a
               hard Q_ASSERT that took the whole app down over one already-
               gone fixture. Skip it and keep going; the others in this same
               batch are still real. */
            qWarning() << Q_FUNC_INFO << "Selected fixture" << id
                       << "no longer exists; skipping its deletion";
            continue;
        }
        QList<Universe*> ua = m_doc->inputOutputMap()->claimUniverses();
        int universe = fxi->universe();
        if (universe < ua.count())
            ua[universe]->reset(fxi->address(), fxi->channels());
        m_doc->inputOutputMap()->releaseUniverses();

        m_doc->deleteFixture(id);
    }
}

void FixtureManager::removeChannelsGroup()
{
    // Ask before deletion
    if (QMessageBox::question(this, tr("Delete Channels Group"),
                              tr("Do you want to delete the selected groups?"),
                              QMessageBox::Yes, QMessageBox::No) == QMessageBox::No)
    {
        return;
    }

    disconnect(m_channel_groups_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotChannelsGroupSelectionChanged()));

    QListIterator <QTreeWidgetItem*> it(m_channel_groups_tree->selectedItems());
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item(it.next());
        Q_ASSERT(item != NULL);

        QVariant var = item->data(KColumnName, PROP_ID);
        if (var.isValid() == true)
            m_doc->deleteChannelsGroup(var.toUInt());
    }
    updateChannelsGroupView();

    connect(m_channel_groups_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotChannelsGroupSelectionChanged()));
}

void FixtureManager::slotRemove()
{
    if (m_currentTabIndex == 1)
        removeChannelsGroup();
    else
        removeFixture();
}

void FixtureManager::editFixtureProperties()
{
    QTreeWidgetItem* item = m_fixtures_tree->currentItem();
    if (item == NULL)
        return;

    QVariant var = item->data(KColumnName, PROP_ID);
    if (var.isValid() == false)
        return;
    editDefinitionAndMode(this, m_doc, var.toUInt());
}

QList<QLCFixtureDef *> FixtureManager::dropInDefinitions(Doc *doc, const QList<quint32> &fids)
{
    QList<QLCFixtureDef *> out;
    if (doc == NULL || fids.isEmpty())
        return out;
    QLCFixtureDef *current = NULL;
    QSet<QString> modes;
    for (quint32 fid : fids)
    {
        Fixture *fxi = doc->fixture(fid);
        if (fxi == NULL || fxi->fixtureDef() == NULL || fxi->fixtureMode() == NULL)
            return out;
        if (current != NULL && fxi->fixtureDef() != current)
            return out;                         // one definition at a time
        current = fxi->fixtureDef();
        modes.insert(fxi->fixtureMode()->name());
    }
    if (current->manufacturer() == KXMLFixtureGeneric)
        return out;

    QLCFixtureDefCache *cache = doc->fixtureDefCache();
    for (const QString &model : cache->models(current->manufacturer()))
    {
        if (model == current->model())
            continue;
        QLCFixtureDef *def = cache->fixtureDef(current->manufacturer(), model);
        if (def == NULL)
            continue;
        bool fits = true;
        for (const QString &m : modes)
        {
            const QLCFixtureMode *was = current->mode(m), *now = def->mode(m);
            if (was == NULL || now == NULL || was->channels().size() != now->channels().size())
            {
                fits = false;
                break;
            }
            for (int c = 0; fits && c < was->channels().size(); ++c)
            {
                const QLCChannel *a = was->channels().at(c), *b = now->channels().at(c);
                if (a->name() != b->name() || a->group() != b->group() || a->controlByte() != b->controlByte())
                    fits = false;
            }
            if (!fits)
                break;
        }
        if (fits)
            out << def;
    }
    return out;
}

int FixtureManager::changeDefinition(Doc *doc, const QList<quint32> &fids, QLCFixtureDef *def)
{
    if (doc == NULL || def == NULL || !dropInDefinitions(doc, fids).contains(def))
        return 0;
    int n = 0;
    for (quint32 fid : fids)
    {
        Fixture *fxi = doc->fixture(fid);
        QLCFixtureMode *mode = fxi != NULL ? def->mode(fxi->fixtureMode()->name()) : NULL;
        if (mode == NULL)
            continue;
        fxi->setFixtureDefinition(def, mode);
        fxi->setID(fxi->id());                  // tell everyone it changed
        ++n;
    }
    if (n > 0)
        doc->setModified();
    return n;
}

QString FixtureManager::sharedDefinitionSourceFile(Doc *doc, const QList<quint32> &fids,
                                                  int *definitions)
{
    QSet<QLCFixtureDef *> defs;
    bool allHaveFile = true;
    if (doc != NULL)
    {
        foreach (quint32 fid, fids)
        {
            Fixture *fxi = doc->fixture(fid);
            if (fxi == NULL)
                continue;
            QLCFixtureDef *def = fxi->fixtureDef();
            if (def == NULL || def->definitionSourceFile().isEmpty())
                allHaveFile = false;
            if (def != NULL)
                defs.insert(def);
        }
    }
    if (definitions != NULL)
        *definitions = defs.size();
    if (defs.size() != 1 || !allHaveFile)
        return QString();
    return (*defs.begin())->definitionSourceFile();
}

int FixtureManager::setStageLook(Doc *doc, const QList<quint32> &fids, int look)
{
    if (doc == NULL)
        return 0;
    int n = 0;
    foreach (quint32 fid, fids)
    {
        Fixture *fxi = doc->fixture(fid);
        if (fxi == NULL || int(fxi->stageLook()) == look)
            continue;
        fxi->setStageLook(Fixture::StageLook(look));    // changed(): plot, lists
        ++n;
    }
    if (n > 0)
        doc->setModified();
    return n;
}

void FixtureManager::fillStageLookMenu(QMenu *menu, Doc *doc, const QList<quint32> &fids)
{
    if (menu == NULL || doc == NULL || fids.isEmpty())
        return;
    const Fixture *first = doc->fixture(fids.first());
    int shared = first != NULL ? int(first->stageLook()) : -1;
    foreach (quint32 fid, fids)
    {
        const Fixture *fxi = doc->fixture(fid);
        if (fxi == NULL || int(fxi->stageLook()) != shared)
            shared = -1;                        // mixed: nothing checked
    }
    QActionGroup *group = new QActionGroup(menu);
    group->setExclusive(true);
    auto addLook = [menu, doc, fids, group, shared](const QIcon &icon, const QString &text, int look) {
        QAction *a = menu->addAction(icon, text);
        a->setCheckable(true);
        a->setChecked(look == shared);
        a->setData(look);
        a->setObjectName(QStringLiteral("stageLook_%1")
                             .arg(Fixture::stageLookToString(Fixture::StageLook(look))));
        group->addAction(a);
        QObject::connect(a, &QAction::triggered, menu, [doc, fids, look]() {
            Monitor *mon = Monitor::instance();
            if (mon == NULL)
            {
                setStageLook(doc, fids, look);
                return;
            }
            RigEditSession edit(mon);           // one Ctrl+Z step on the plot
            setStageLook(doc, fids, look);
        });
    };
    const Fixture::StageLook autoLook = first != NULL ? first->autoStageLook() : Fixture::AutoLook;
    // A curtain on Auto is shown as a curtain (ItemIcons::autoLookIcon()).
    addLook(ItemIcons::autoLookIcon(first),
            Scenery::isCurtainByDefinition(first) ? tr("Auto (Curtain)")
            : autoLook != Fixture::AutoLook
                ? tr("Auto (%1)").arg(Fixture::stageLookName(autoLook)) : tr("Auto"),
            int(Fixture::AutoLook));
    int section = -1;
    foreach (Fixture::StageLook look, Fixture::stageLooks())
    {
        if (look == Fixture::AutoLook)
            continue;
        const int sec = Fixture::stageLookSection(look);
        if (sec != section)
        {
            section = sec;
            menu->addSection(Fixture::stageLookSectionName(Fixture::StageLookSection(sec)));
        }
        addLook(QIcon(Fixture::stageLookIconResource(look)), Fixture::stageLookName(look), int(look));
    }
}

bool FixtureManager::editDefinitionAndMode(QWidget *parent, Doc *doc, quint32 fid)
{
    Fixture* fxi = (doc != NULL) ? doc->fixture(fid) : NULL;
    if (fxi == NULL)
        return false;
    if (!ShowSettingsDialog::confirmPatchUnlock(doc, parent, tr("Change %1").arg(fxi->name())))
        return false;

    QString manuf;
    QString model;
    QString mode;

    if (fxi->fixtureDef() != NULL)
    {
        manuf = fxi->fixtureDef()->manufacturer();
        model = fxi->fixtureDef()->model();
        mode = fxi->fixtureMode()->name();
    }

    AddFixture af(parent, doc, fxi);
    af.setInventoryMode(!fxi->isPatched());
    af.setWindowTitle(fxi->isPatched() ? tr("Change fixture properties")
                                       : tr("Change inventory fixture"));
    if (af.exec() == QDialog::Accepted)
    {
        if (af.invalidAddress() == false)
        {
            bool changed = false;

            fxi->blockSignals(true);
            if (fxi->name() != af.name())
            {
                fxi->setName(af.name());
                changed = true;
            }
            // An inventory fixture's universe/address are placeholders: the
            // dialog hides them, and they must not be "changed" into a claim.
            if (fxi->isPatched() && fxi->universe() != af.universe())
            {
                fxi->setUniverse(af.universe());
                changed = true;
            }
            if (fxi->isPatched() && fxi->address() != af.address())
            {
                fxi->setAddress(af.address());
                changed = true;
            }
            if (fxi->connection() != af.connection())
            {
                fxi->setConnection(af.connection());
                changed = true;
            }
            if (fxi->ipAddress() != af.ipAddress())
            {
                fxi->setIPAddress(af.ipAddress());
                fxi->setMacAddress(QString());     // another device: found again by its IP
                changed = true;
            }
            if (fxi->transport() != af.transport())
            {
                fxi->setTransport(af.transport());
                changed = true;
            }
            fxi->blockSignals(false);

            if (af.fixtureDef() != NULL && af.mode() != NULL)
            {
                if (af.fixtureDef()->manufacturer() == KXMLFixtureGeneric &&
                    af.fixtureDef()->model() == KXMLFixtureGeneric)
                {
                    if (fxi->channels() != af.channels())
                    {
                        QLCFixtureDef* fixtureDef = fxi->genericDimmerDef(af.channels());
                        QLCFixtureMode* fixtureMode = fxi->genericDimmerMode(fixtureDef, af.channels());
                        fxi->setFixtureDefinition(fixtureDef, fixtureMode);
                    }
                }
                else if (af.pixelLeds() > 0)
                {
                    // A WLED as its LEDs: made again when its count, white
                    // channel or model changed.
                    if (!WledFixture::isPixelMode(fxi) || fxi->heads() != af.pixelLeds()
                        || WledFixture::isRgbw(fxi) != af.pixelRgbw()
                        || fxi->fixtureDef()->model() != af.fixtureDef()->model())
                        WledFixture::applyPixels(fxi, af.fixtureDef(), af.pixelLeds(), af.pixelRgbw());
                    else
                        WledFixture::refitPixels(fxi);          // its address moved
                }
                else
                {
                    if (WledFixture::isPixelDefinition(fxi->fixtureDef()))
                        fxi->setCrossUniverse(false);
                    fxi->setFixtureDefinition(af.fixtureDef(), af.mode());
                }
            }
            else
            {
                /* Generic dimmer */
                fxi->setFixtureDefinition(NULL, NULL);
                fxi->setChannels(af.channels());
            }

            // Emit changed signal
            if (changed)
                fxi->setID(fxi->id());

            /* Made a WLED driven by its own API (or its IP, mode or address
               changed): it is heard only on a universe sent to its IP through
               the WLED output, so it goes to one of its own -- one undo. */
            if (fxi->isPatched()
                && PatchPlanner::wledRoute(doc, fxi) != PatchPlanner::WledRouted)
                FixtureCreator::routeWled(parent, doc, { fid }, false);
            /* The same for an Art-Net/sACN network fixture its universe no
               longer reaches (the dialog said it goes elsewhere): onto the
               universe sent to its IP, or one of its own, same address. */
            else if (fxi->isPatched()
                     && PatchPlanner::networkRoute(doc, fxi) != PatchPlanner::NetRouted)
                FixtureCreator::routeNetwork(parent, doc, { fid }, false);

            if (FixtureManager *fm = FixtureManager::instance())
            {
                fm->updateView();
                fm->slotSelectionChanged();
            }
            return true;
        }
        else
        {
            QMessageBox msg(QMessageBox::Critical, tr("Error"),
                    tr("Please enter a valid address"), QMessageBox::Ok);
            msg.exec();
        }
    }
    return false;
}

void FixtureManager::editChannelGroupProperties()
{
    int selectedCount = m_channel_groups_tree->selectedItems().size();

    if (selectedCount > 0)
    {
        QTreeWidgetItem* current = m_channel_groups_tree->selectedItems().first();
        QVariant var = current->data(KColumnName, PROP_ID);
        if (var.isValid() == true)
        {
            ChannelsGroup *group = m_doc->channelsGroup(var.toUInt());

            AddChannelsGroup cs(this, m_doc, group);
            if (cs.exec() == QDialog::Accepted)
            {
                qDebug() << "CHANNEL GROUP MODIFIED. Count: " << group->getChannels().count();
                m_doc->addChannelsGroup(group, group->id());
                updateChannelsGroupView();
            }
        }
    }
}

void FixtureManager::slotProperties()
{
    if (m_currentTabIndex == 1)
    {
        editChannelGroupProperties();
        return;
    }
    // Several fixtures selected: Fixture Properties for all of them at once.
    QList<quint32> fids;
    foreach (QTreeWidgetItem *sel, m_fixtures_tree->selectedItems())
    {
        const QVariant fv = sel->data(KColumnName, PROP_ID);
        if (fv.isValid() && sel->data(KColumnName, PROP_HEAD).isValid() == false
            && fids.contains(fv.toUInt()) == false)
            fids << fv.toUInt();
    }
    if (fids.size() > 1 && Monitor::instance() != NULL)
    {
        Monitor::instance()->editFixturesProperties(fids);
        return;
    }
    // A fixture: Fixture Properties, the one dialog for a fixture everywhere.
    QTreeWidgetItem *item = m_fixtures_tree->currentItem();
    const QVariant var = item != NULL ? item->data(KColumnName, PROP_ID) : QVariant();
    if (var.isValid() && Monitor::instance() != NULL)
        Monitor::instance()->editFixtureProperties(var.toUInt());
    else
        editFixtureProperties();
}

void FixtureManager::refreshTestAction()
{
    QTreeWidgetItem *item = m_fixtures_tree->currentItem();
    const bool oneFixture = item != NULL && item->data(KColumnName, PROP_ID).isValid()
                            && item->data(KColumnName, PROP_HEAD).isValid() == false
                            && m_fixtures_tree->selectedItems().size() == 1;
    m_testAction->setEnabled(oneFixture);
    if (oneFixture)
        m_testAction->setToolTip(tr("Open this fixture's test: identify it, reset it, set its channels."));
    else if (item != NULL && item->data(KColumnName, PROP_GROUP).isValid())
        m_testAction->setToolTip(tr("Test works on one fixture. Pick a fixture in the group, or use Locate to flash them all."));
    else
        m_testAction->setToolTip(tr("Test works on one fixture. Select a single fixture."));
    if (!oneFixture)
    {
        m_resetAction->setEnabled(false);
        m_resetAction->setToolTip(tr("Reset works on one fixture. Select a single fixture."));
    }
}

void FixtureManager::slotTestFixture()
{
    QTreeWidgetItem* item = m_fixtures_tree->currentItem();
    if (!item)
        return;
    QVariant var = item->data(KColumnName, PROP_ID);
    if (!var.isValid())
        return;
    Monitor::createAndShow(this, m_doc);
    if (Monitor::instance())
        Monitor::instance()->showFixturePropertiesById(var.toUInt());
}

void FixtureManager::slotLocateFixture()
{
    /* Every fixture in the selection, expanding any selected GROUP to its
       members -- selecting a group and asking "where is it" should light the
       group, not nothing. Deduplicated, because a group and one of its own
       fixtures can both be selected and flashing one fixture twice would
       cancel it (locateFixture toggles). */
    QList<quint32> ids;
    QSet<quint32> seen;
    foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
    {
        const QVariant fxVar = item->data(KColumnName, PROP_ID);
        if (fxVar.isValid())
        {
            const quint32 fid = fxVar.toUInt();
            if (!seen.contains(fid)) { seen.insert(fid); ids << fid; }
            continue;
        }

        const QVariant grpVar = item->data(KColumnName, PROP_GROUP);
        if (grpVar.isValid())
        {
            FixtureGroup *grp = m_doc->fixtureGroup(grpVar.toUInt());
            if (grp == NULL)
                continue;
            foreach (quint32 fid, grp->fixtureList())
                if (!seen.contains(fid)) { seen.insert(fid); ids << fid; }
        }
    }

    if (ids.isEmpty())
        return;

    Monitor::createAndShow(this, m_doc);
    if (Monitor::instance())
        Monitor::instance()->locateFixtures(ids);
}

void FixtureManager::slotResetFixture()
{
    QTreeWidgetItem* item = m_fixtures_tree->currentItem();
    if (!item)
        return;
    QVariant var = item->data(KColumnName, PROP_ID);
    if (!var.isValid())
        return;
    Monitor::createAndShow(this, m_doc);
    if (Monitor::instance())
        Monitor::instance()->resetFixture(var.toUInt());
}

void FixtureManager::slotFadeConfig()
{
    ChannelsSelection cfg(m_doc, this, ChannelsSelection::ConfigurationMode);
    /* Arriving from a fixture's own context menu, open on that fixture rather
       than on the whole rig collapsed. The dialog still lists everything --
       the same modifier usually wants setting on several fixtures at once. */
    QTreeWidgetItem *item = m_fixtures_tree->currentItem();
    if (item != NULL)
    {
        const QVariant var = item->data(KColumnName, PROP_ID);
        if (var.isValid())
            cfg.expandFixture(var.toUInt());
    }
    if (cfg.exec() == QDialog::Rejected)
        return; // User pressed cancel
    m_doc->setModified();
}

void FixtureManager::slotRemap()
{
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Remap fixtures")))
        return;
    FixtureRemap fxr(m_doc, this);
    if (fxr.exec() == QDialog::Rejected)
        return; // User pressed cancel

    updateView();
}

void FixtureManager::slotUnGroup()
{
    if (QMessageBox::question(this, tr("Ungroup fixtures?"),
                              tr("Do you want to ungroup the selected fixtures?"),
                              QMessageBox::Yes, QMessageBox::No) == QMessageBox::No)
    {
        return;
    }

    // Because FixtureGroup::resignFixture() emits changed(), which makes the tree
    // update its contents in the middle, invalidating m_tree->selectedItems(),
    // we must pick the list of fixtures and groups first and then resign them in
    // one big bunch.
    QList <QPair<quint32,quint32> > resignList;

    foreach (QTreeWidgetItem* item, m_fixtures_tree->selectedItems())
    {
        if (item->parent() == NULL)
            continue;

        QVariant var = item->parent()->data(KColumnName, PROP_GROUP);
        if (var.isValid() == false)
            continue;
        quint32 grp = var.toUInt();

        var = item->data(KColumnName, PROP_ID);
        if (var.isValid() == false)
            continue;
        quint32 fxi = var.toUInt();

        resignList << QPair <quint32,quint32> (grp, fxi);
    }

    // Group by group: one question for what a followed group brings back.
    QMap<quint32, QList<quint32> > byGroup;
    for (const auto &pair : std::as_const(resignList))
        byGroup[pair.first] << pair.second;
    for (auto it = byGroup.constBegin(); it != byGroup.constEnd(); ++it)
        if (!ContextMenus::removeFromFixtureGroup(m_doc, m_doc->fixtureGroup(it.key()), it.value(), this))
            return;
}

QList<FixtureGroup *> FixtureManager::createGroupsFromSelection(const QList<quint32> &fixtureIds,
                                                                const QList<quint32> &groupIds,
                                                                const QString &folder)
{
    const QList<FixtureGroup *> made =
        CreateGroupsDialog::createFrom(m_doc, fixtureIds, groupIds, folder, this);
    if (made.isEmpty())
        return made;
    updateGroupMenu();
    updateView();
    return made;
}

void FixtureManager::slotGroupSelected(QAction* action)
{
    // m_groupMenu (this action's origin): New Fixture Group from Selection…
    // (no data), then the existing groups.
    if (action->data().isValid() == false)
    {
        createGroupFromTreeSelection();
        return;
    }
    FixtureGroup* grp = (FixtureGroup*) (action->data().toULongLong());
    if (m_doc->fixtureGroups().contains(grp) == false)
        return;

    /* The selection joins it as the right-click's Add to Group does:
       fixtures whole, a group picked as a block. It assigned the fixtures
       only, so a group in the selection was dropped. */
    QList<quint32> fixtureIds, groupIds;
    selectedFixturesAndGroups(&fixtureIds, &groupIds);
    groupIds.removeAll(grp->id());          // never into itself
    if (fixtureIds.isEmpty() && groupIds.isEmpty())
        return;
    copySelectionIntoGroup(grp, fixtureIds, groupIds);

    updateView();
}

void FixtureManager::selectedFixturesAndGroups(QList<quint32> *fixtureIds,
                                               QList<quint32> *groupIds) const
{
    foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
    {
        const QVariant gv = item->data(KColumnName, PROP_GROUP);
        if (gv.isValid())
        {
            if (groupIds != NULL && groupIds->contains(gv.toUInt()) == false)
                groupIds->append(gv.toUInt());
            continue;
        }
        // A fixture row (not a head row, which carries PROP_HEAD).
        const QVariant fv = item->data(KColumnName, PROP_ID);
        if (fv.isValid() && item->data(KColumnName, PROP_HEAD).isValid() == false
            && fixtureIds != NULL && fixtureIds->contains(fv.toUInt()) == false)
            fixtureIds->append(fv.toUInt());
    }
}

QList<FixtureGroup *> FixtureManager::createGroupFromTreeSelection()
{
    QList<quint32> fixtureIds, groupIds;
    selectedFixturesAndGroups(&fixtureIds, &groupIds);
    /* Filed where the selection was made: the folder of the groups picked,
       or of the group the fixtures were picked in. */
    QList<quint32> where = groupIds;
    foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
    {
        const QVariant pg = item->parent() != NULL
                                ? item->parent()->data(KColumnName, PROP_GROUP) : QVariant();
        if (pg.isValid() && item->data(KColumnName, PROP_GROUP).isValid() == false)
            where << pg.toUInt();
    }
    return createGroupsFromSelection(fixtureIds, groupIds, commonGroupFolder(m_doc, where));
}

void FixtureManager::slotMoveGroupUp()
{
    if (m_channel_groups_tree->selectedItems().size() > 0)
    {
        QTreeWidgetItem* item = m_channel_groups_tree->selectedItems().first();
        quint32 grpID = item->data(KColumnName, PROP_ID).toUInt();
        m_doc->moveChannelGroup(grpID, -1);
        updateChannelsGroupView();
    }
}

void FixtureManager::slotMoveGroupDown()
{
    if (m_channel_groups_tree->selectedItems().size() > 0)
    {
        QTreeWidgetItem* item = m_channel_groups_tree->selectedItems().first();
        quint32 grpID = item->data(KColumnName, PROP_ID).toUInt();
        m_doc->moveChannelGroup(grpID, 1);
        updateChannelsGroupView();
    }
}

QString FixtureManager::createDialog(bool import)
{
    QString fileName;

    /* Create a file save dialog */
    QFileDialog dialog(this);
    if (import == true)
    {
        dialog.setWindowTitle(tr("Import Fixtures List"));
        dialog.setAcceptMode(QFileDialog::AcceptOpen);
    }
    else
    {
        dialog.setWindowTitle(tr("Export Fixtures List As"));
        dialog.setAcceptMode(QFileDialog::AcceptSave);
    }

    /* Append file filters to the dialog */
    QStringList filters;
    filters << tr("Fixtures List (*%1)").arg(KExtFixtureList);
#if defined(WIN32) || defined(Q_OS_WIN)
    filters << tr("All Files (*.*)");
#else
    filters << tr("All Files (*)");
#endif
    dialog.setNameFilters(filters);

    /* Append useful URLs to the dialog */
    QList <QUrl> sidebar;
    sidebar.append(QUrl::fromLocalFile(QDir::homePath()));
    sidebar.append(QUrl::fromLocalFile(QDir::rootPath()));
    dialog.setSidebarUrls(sidebar);

    /* Get file name */
    if (dialog.exec() != QDialog::Accepted)
        return "";

    fileName = dialog.selectedFiles().first();
    if (fileName.isEmpty() == true)
        return "";

    /* Always use the fixture definition suffix */
    if (import == false && fileName.right(5) != KExtFixtureList)
        fileName += KExtFixtureList;

    return fileName;
}

void FixtureManager::slotImport()
{
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Import fixtures into the patch")))
        return;
    QString fileName = createDialog(true);
    if (fileName.isEmpty())
        return;
    importFixtureList(m_doc, fileName);
    updateView();
}

int FixtureManager::importFixtureList(Doc *doc, const QString &fileName)
{
    /* N2 (outputpatch.h, review 16 F2): one marking scope for an imported fixture list --
       all Show only before a non-network output is held. */
    InputOutputMap::ShowOnlyMarks showOnlyMarks(doc != nullptr ? doc->inputOutputMap() : nullptr);
    QXmlStreamReader *reader = QLCFile::getXMLReader(fileName);
    if (reader == NULL || reader->device() == NULL || reader->hasError())
    {
        qWarning() << Q_FUNC_INFO << "Unable to read from" << fileName;
        QLCFile::releaseXMLReader(reader);
        return -1;
    }

    while (!reader->atEnd())
    {
        if (reader->readNext() == QXmlStreamReader::DTD)
            break;
    }
    if (reader->hasError() || reader->dtdName() != KXMLQLCFixturesList)
    {
        QLCFile::releaseXMLReader(reader);
        return -1;
    }

    reader->readNextStartElement();
    if (reader->name() != KXMLQLCFixturesList)
    {
        qWarning() << Q_FUNC_INFO << "Fixture Definition node not found";
        QLCFile::releaseXMLReader(reader);
        return -1;
    }

    int added = 0;
    while (reader->readNextStartElement())
    {
        if (reader->name() == KXMLFixture)
        {
            Fixture* fxi = new Fixture(doc);
            Q_ASSERT(fxi != NULL);

            if (fxi->loadXML(*reader, doc, doc->fixtureDefCache()) == true)
            {
                if (doc->addFixture(fxi /*, fxi->id()*/) == true)
                {
                    /* Success */
                    qDebug() << Q_FUNC_INFO << "Fixture" << fxi->name() << "successfully created.";
                    ++added;
                }
                else
                {
                    /* Doc is full */
                    qWarning() << Q_FUNC_INFO << "Fixture" << fxi->name() << "cannot be created.";
                    delete fxi;
                }
            }
            else
            {
                qWarning() << Q_FUNC_INFO << "Fixture" << fxi->name() << "cannot be loaded.";
                delete fxi;
            }
        }
        else if (reader->name() == KXMLQLCFixtureGroup)
        {
            FixtureGroup* grp = new FixtureGroup(doc);
            Q_ASSERT(grp != NULL);

            if (grp->loadXML(*reader) == true)
            {
                doc->addFixtureGroup(grp, grp->id());
                ++added;
            }
            else
            {
                qWarning() << Q_FUNC_INFO << "FixtureGroup" << grp->name() << "cannot be loaded.";
                delete grp;
            }
        }
        else if (reader->name() == KXMLQLCCreator)
        {
            // The header every export writes: who made it, nothing to load.
            reader->skipCurrentElement();
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown label tag:" << reader->name().toString();
            reader->skipCurrentElement();
        }
    }
    QLCFile::releaseXMLReader(reader);
    return added;
}

void FixtureManager::slotExport()
{
    QString fileName = createDialog(false);

    QFile file(fileName);
    if (file.open(QIODevice::WriteOnly) == false)
        return;

    QXmlStreamWriter doc(&file);
    doc.setAutoFormatting(true);
    doc.setAutoFormattingIndent(1);
    QLCFile::writeXMLHeader(&doc, KXMLQLCFixturesList);

    QListIterator <Fixture*> fxit(m_doc->fixtures());
    while (fxit.hasNext() == true)
    {
        Fixture* fxi(fxit.next());
        Q_ASSERT(fxi != NULL);
        fxi->saveXML(&doc);
    }

    QListIterator <FixtureGroup*>grpit(m_doc->fixtureGroups());
    while (grpit.hasNext() == true)
    {
        FixtureGroup *fxgrp(grpit.next());
        Q_ASSERT(fxgrp != NULL);
        fxgrp->saveXML(&doc);
    }

    doc.writeEndDocument();
    file.close();
}

void FixtureManager::copySelectionIntoGroup(FixtureGroup* target,
                                            const QList<quint32>& fixtureIds,
                                            const QList<quint32>& groupIds)
{
    if (target == NULL)
        return;

    const GroupEdits::Adding adding(m_doc, target->id());
    // Silence the per-head changed() storm; one refresh happens at the end.
    target->blockSignals(true);
    CreateFixtureGroup::appendSelection(m_doc, target, fixtureIds, groupIds);
    target->blockSignals(false);
    target->notifyChanged(); // single refresh
    m_doc->setModified();
    adding.said();
}

void FixtureManager::foundContextMenu(QTreeWidgetItem *clicked)
{
    WledDiscovery *found = WledDiscovery::instance();
    if (found == NULL)
        return;
    // The rows picked out (the folder stands for all of them).
    QStringList keys;
    auto take = [&keys](QTreeWidgetItem *item) {
        const QString key = item->data(KColumnName, PROP_FOUND).toString();
        if (!key.isEmpty() && !keys.contains(key))
            keys << key;
        for (int i = 0; i < item->childCount(); i++)
            if (!item->child(i)->data(KColumnName, PROP_FOUND).toString().isEmpty()
                && !keys.contains(item->child(i)->data(KColumnName, PROP_FOUND).toString()))
                keys << item->child(i)->data(KColumnName, PROP_FOUND).toString();
    };
    if (clicked->isSelected())
    {
        foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
            if (item->data(KColumnName, PROP_FOUND).isValid())
                take(item);
    }
    if (keys.isEmpty())
        take(clicked);

    QMenu menu(this);
    ContextMenu cm(&menu);
    QAction *patch = NULL;
    if (!keys.isEmpty())
        patch = cm.add(ContextMenu::Kind, keys.size() == 1 ? tr("Patch") : tr("Patch %1 WLEDs").arg(keys.size()),
                       std::function<void()>(), QStringLiteral("fmPatchFound"));
    QAction *again = cm.add(ContextMenu::View, tr("Look for WLEDs Again"), std::function<void()>(),
                            QStringLiteral("fmLookAgain"));
    cm.finish();
    QAction *chosen = menu.exec(QCursor::pos());
    if (chosen == again)
    {
        found->browseNow();
        return;
    }
    if (chosen == NULL || chosen != patch)
        return;
    if (!ShowSettingsDialog::confirmPatchChange(m_doc, this, tr("Patch WLEDs found on the network")))
        return;
    quint32 last = Fixture::invalidId();
    QList<quint32> made;
    foreach (const QString &key, keys)
    {
        const quint32 fid = found->patch(this, key, false);
        if (fid != Fixture::invalidId())
            made << (last = fid);
    }
    // Set up as they are patched: said in the footer, not asked.
    if (WledConfigCheck *check = WledConfigCheck::instance())
        if (!made.isEmpty())
            check->setUpNow(made);
    updateView();
    if (QTreeWidgetItem *row = m_fixtures_tree->fixtureItem(last))
        m_fixtures_tree->setCurrentItem(row);
}

void FixtureManager::slotContextMenuRequested(const QPoint &pos)
{
    // Which universe was the click in? A universe row carries PROP_UNIVERSE; a
    // fixture row inherits its fixture's universe. "Add fixture" (fired from the
    // menu below) reads m_ctxUniverse to default the dialog to that universe.
    // ctxIsUniverseRow distinguishes the direct hit (offer "Delete universe…")
    // from a fixture merely living in that universe (don't).
    /* A WLED found on the network (or their folder): Patch it. */
    if (QTreeWidgetItem *clicked = m_fixtures_tree->itemAt(pos))
        if (clicked->data(KColumnName, PROP_FOUND).isValid())
        {
            foundContextMenu(clicked);
            return;
        }

    m_ctxUniverse = InputOutputMap::invalidUniverse();
    bool ctxIsUniverseRow = false;
    // A right-click on the Inventory root is a request to work on the inventory:
    // the generic "Add fixture..." (which patches) would be the wrong offer there.
    bool ctxIsInventoryRoot = false;
    if (QTreeWidgetItem *clicked = m_fixtures_tree->itemAt(pos))
    {
        ctxIsInventoryRoot = clicked->data(KColumnName, PROP_INVENTORY).isValid();
        const QVariant uniVar = clicked->data(KColumnName, PROP_UNIVERSE);
        if (uniVar.isValid())
        {
            m_ctxUniverse = uniVar.toUInt();
            ctxIsUniverseRow = true;
        }
        else
        {
            const QVariant fv = clicked->data(KColumnName, PROP_ID);
            if (fv.isValid() && clicked->data(KColumnName, PROP_HEAD).isValid() == false)
            {
                Fixture *fxi = m_doc->fixture(fv.toUInt());
                if (fxi != NULL && fxi->isPatched())
                    m_ctxUniverse = fxi->universe();
            }
        }
    }

    // Was the click anywhere in the Power section? -2 = no; -1 = the "Power"
    // root itself (only "Add power source…" applies); >= 0 = a specific
    // source's index (a direct-source node, a multi-circuit source folder, or
    // one of its circuits — "Add circuit…" adds to that source either way).
    int ctxPowerSource = -2;
    if (QTreeWidgetItem *clicked = m_fixtures_tree->itemAt(pos))
    {
        const QVariant srcVar = clicked->data(KColumnName, PROP_SOURCE);
        if (srcVar.isValid())
            ctxPowerSource = srcVar.toInt();
    }

    QMenu menu(this);
    /* Laid out by the canon (ContextMenu, docs/design/CONTEXT_MENUS.md); a
       fixture or fixture group gets the same items here as in Build, the
       Plot and the Show Tree (ContextMenus::rig), and this tab's own --
       definition, address, power, the roots' -- in their sections. */
    ContextMenu cm(&menu);

    // Collect the selection so we can offer to move groups to a folder, and to
    // copy whole fixtures and/or whole fixture groups into a new/existing group.
    QList<quint32> selFixtures;
    QList<quint32> selGroups;
    foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
    {
        const QVariant gv = item->data(KColumnName, PROP_GROUP);
        if (gv.isValid())
        {
            const quint32 gid = gv.toUInt();
            if (selGroups.contains(gid) == false)
                selGroups.append(gid);
            continue;
        }
        // A fixture row (not a head row, which carries PROP_HEAD).
        const QVariant fv = item->data(KColumnName, PROP_ID);
        if (fv.isValid() && item->data(KColumnName, PROP_HEAD).isValid() == false)
        {
            const quint32 fid = fv.toUInt();
            if (selFixtures.contains(fid) == false)
                selFixtures.append(fid);
        }
    }

    /* Laid out by what it is about, the same order whatever is selected:
       the fixture itself, its address, finding it on the rig, organising it,
       deleting it -- then what the clicked row offers (a root, a folder, the
       inventory), then the view. Grouping and power are submenus: each is a
       handful of related moves, and flat they were half the menu. */
    const bool haveFixtureOrGroupSelection = selFixtures.isEmpty() == false
                                           || selGroups.isEmpty() == false;

    /* Properties-band items (definition, plot symbol, power, fade) live in one
       "Fixture Setup" submenu so the menu stays short (UX-80); it is filed
       into the menu below, after Group. */
    QMenu *setupMenu = new QMenu(tr("Fixture Setup"), &menu);
    setupMenu->setObjectName(QStringLiteral("fixtureSetupMenu"));

    // ---- The fixture itself ----
    QAction *editDefinition = NULL;
    QString editDefinitionPath;
    if (haveFixtureOrGroupSelection)
    {
        // ---- The canon's fixture / group items ----
        ContextMenus::RigPlace place;
        place.parent = this;
        place.properties = [this](const QList<quint32> &) { m_propertiesAction->trigger(); };
        place.editLayout = [this](quint32) { m_propertiesAction->trigger(); };
        place.selectSimilar = [this]() { selectAllSimilar(); };
        place.createGroup = [this, selFixtures, selGroups]() {
            /* Filed where the selection was made: the folder of the groups
               picked, or of the group the fixtures were picked in. */
            QList<quint32> where = selGroups;
            foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
            {
                const QVariant pg = item->parent() != NULL
                                        ? item->parent()->data(KColumnName, PROP_GROUP) : QVariant();
                if (pg.isValid() && item->data(KColumnName, PROP_GROUP).isValid() == false)
                    where << pg.toUInt();
            }
            createGroupsFromSelection(selFixtures, selGroups, commonGroupFolder(m_doc, where));
        };
        place.changed = [this]() { updateView(); slotSelectionChanged(); };
        place.patch = [this](const QList<quint32> &ids) { patchOrReaddress(ids); };
        ContextMenus::rig(cm, m_doc, selGroups, selFixtures, place);
        // A mix of groups and fixtures: Fixture Properties for the fixtures.
        if (!selGroups.isEmpty() && !selFixtures.isEmpty())
            cm.add(ContextMenu::Place, m_propertiesAction);

        // Its definition and mode: the stock dialog, kept for what Fixture
        // Properties does not change.
        if (selFixtures.size() == 1 && m_doc->mode() != Doc::Operate)
        {
            const quint32 fid = selFixtures.first();
            QAction *defMode = setupMenu->addAction(tr("Definition && Mode…"));
            connect(defMode, &QAction::triggered, this, [this, fid]() {
                editDefinitionAndMode(this, m_doc, fid);
            });
            ShowLevel::instance()->bind(defMode, QStringLiteral("fixtures.rules"));
        }
        /* Another version of their definition, the same channels with
           other heads (a mover's colour ring as a head of its own): every
           fixture selected moves to it, each keeping its mode. */
        if (!selFixtures.isEmpty() && selGroups.isEmpty() && m_doc->mode() != Doc::Operate)
        {
            const QList<QLCFixtureDef *> dropIns = dropInDefinitions(m_doc, selFixtures);
            if (!dropIns.isEmpty())
            {
                const QList<quint32> fids = selFixtures;
                cm.add(ContextMenu::Place, tr("Change Definition…"), [this, fids, dropIns]() {
                    QStringList names;
                    for (QLCFixtureDef *d : dropIns)
                        names << d->model();
                    bool ok = false;
                    const QString pick = QInputDialog::getItem(this, tr("Change Definition"),
                        tr("%n fixture(s) to the definition (same channels, same addresses):", "",
                           int(fids.count())), names, 0, false, &ok);
                    if (!ok || names.indexOf(pick) < 0)
                        return;
                    changeDefinition(m_doc, fids, dropIns.at(names.indexOf(pick)));
                    updateView();
                    slotSelectionChanged();
                });
            }
        }
        /* The definition file itself, in the Fixture Editor -- for one real
           fixture with a .qxf (a generic dimmer has none), or for several
           fixtures, or one group, that all share one: fixing the icons of
           twelve movers is one file. Several definitions: said, not offered. */
        if (selGroups.size() <= 1 && (selGroups.isEmpty() || selFixtures.isEmpty()))
        {
            QList<quint32> defFids = selFixtures;
            if (selGroups.size() == 1)
            {
                if (FixtureGroup *grp = m_doc->fixtureGroup(selGroups.first()))
                    defFids = grp->fixtureList();
            }
            int defCount = 0;
            editDefinitionPath = sharedDefinitionSourceFile(m_doc, defFids, &defCount);
            if (editDefinitionPath.isEmpty() == false)
            {
                editDefinition = setupMenu->addAction(tr("Edit Fixture Definition…"));
                editDefinition->setObjectName(QStringLiteral("editFixtureDefinitionAction"));
                ShowLevel::instance()->bind(editDefinition, QStringLiteral("fixtures.rules"));
            }
            else if (defCount > 1)
            {
                QAction *several = setupMenu->addAction(tr("Edit Fixture Definition… (several definitions)"));
                several->setEnabled(false);
                several->setToolTip(tr("The selection uses more than one definition; pick fixtures of one kind to edit it."));
            }
        }
        /* What they look like on stage -- icon, plot and studio shape -- for
           every fixture selected and every fixture of a selected group. No
           DMX changes, so it is offered in Operate too. */
        {
            QList<quint32> lookFids = selFixtures;
            foreach (quint32 gid, selGroups)
            {
                FixtureGroup *grp = m_doc->fixtureGroup(gid);
                if (grp == NULL)
                    continue;
                foreach (quint32 fid, grp->fixtureList())
                {
                    if (!lookFids.contains(fid))
                        lookFids << fid;
                }
            }
            if (!lookFids.isEmpty())
            {
                QMenu *lookMenu = setupMenu->addMenu(tr("Plot Symbol"));
                lookMenu->setObjectName(QStringLiteral("stageLookMenu"));
                ShowLevel::instance()->bind(lookMenu->menuAction(), QStringLiteral("fixtures.rules"));
                fillStageLookMenu(lookMenu, m_doc, lookFids);
            }
        }
        // LED Layout… is the canon's (ContextMenus::rig), as everywhere.
    }

    // Inventory: staged fixtures (no universe/address yet). The root offers
    // adding one and patching them all; a selection of staged fixtures offers
    // patching just those.
    QAction *addToInv = NULL;
    QAction *patchAll = NULL;
    QList<quint32> stagedSel;
    foreach (quint32 fid, selFixtures)
    {
        Fixture *sf = m_doc->fixture(fid);
        if (sf != NULL && !sf->isPatched())
            stagedSel << fid;
    }
    // A selected manufacturer/model folder stands for every staged fixture in it.
    std::function<void(QTreeWidgetItem *)> collectStaged = [&](QTreeWidgetItem *node) {
        for (int c = 0; c < node->childCount(); c++)
        {
            QTreeWidgetItem *ch = node->child(c);
            const QVariant idv = ch->data(KColumnName, PROP_ID);
            if (idv.isValid() && !ch->data(KColumnName, PROP_HEAD).isValid())
            {
                const quint32 fid = idv.toString().toUInt();
                Fixture *sf = m_doc->fixture(fid);
                if (sf != NULL && !sf->isPatched() && !stagedSel.contains(fid))
                    stagedSel << fid;
            }
            else
                collectStaged(ch);
        }
    };
    foreach (QTreeWidgetItem *sel, m_fixtures_tree->selectedItems())
        if (sel->data(KColumnName, PROP_INVENTORY).toInt() == 2)
            collectStaged(sel);
    // The other direction: patched fixtures can go back to the inventory.
    QAction *returnToInv = NULL;
    QList<quint32> patchedSel;
    foreach (quint32 fid, selFixtures)
    {
        Fixture *pf = m_doc->fixture(fid);
        if (pf != NULL && pf->isPatched())
            patchedSel << fid;
    }

    // ---- Its address ----
    /* Patch: one action, one name, one rule (AppUtil::patchActionText(),
       patchAllowed()) -- ContextMenus::rig's, giving staged fixtures an
       address and moving patched ones in the same dialog. */
    QAction *readdress = NULL;
    QList<quint32> readdressIds;
    /* An Inventory model or manufacturer folder stands for the staged
       fixtures in it: no fixture row is picked, so Patch is offered here. */
    if (selFixtures.isEmpty() && !stagedSel.isEmpty())
    {
        readdressIds = stagedSel;
        readdress = cm.add(ContextMenu::Kind, AppUtil::patchActionText(readdressIds.size()));
        readdress->setObjectName(QStringLiteral("ctxPatch"));
        readdress->setEnabled(AppUtil::patchAllowed(m_doc, readdressIds));
    }
    if (!patchedSel.isEmpty())
    {
        returnToInv = cm.add(ContextMenu::Kind, patchedSel.size() > 1
                                         ? tr("Return %1 Fixtures to Inventory…").arg(patchedSel.size())
                                         : tr("Return to Inventory…"));
        returnToInv->setEnabled(m_doc->mode() == Doc::Design);
        returnToInv->setToolTip(tr("Release its universe and address but keep the fixture, its "
                                   "placement and its groups"));
    }

    // ---- Finding it on the rig ----
    if (haveFixtureOrGroupSelection)
    {
        refreshTestAction();
        cm.add(ContextMenu::Place, m_testAction);
        // Reset acts on one fixture: greyed, with the reason, on a group or several.
        cm.add(ContextMenu::Place, m_resetAction);
    }
    QAction *whyOn = NULL;     // ContextMenus::rig offers it

    // ---- Organising it ----
    QAction *selectSimilar = NULL;
    QMenu *moveToFolder = NULL;
    QAction *ungroupOnly = NULL;
    QAction *createGroups = NULL;
    QMenu *copyIntoMenu = NULL;
    QAction *rebuildComposite = NULL;
    QMenu *circuitMenu = NULL;
    QAction *removeFromCircuit = NULL;
    if (haveFixtureOrGroupSelection)
    {
        QMenu *groupMenu = NULL;
        auto groups_ = [&]() -> QMenu * {
            if (groupMenu == NULL)
            {
                groupMenu = cm.addMenu(ContextMenu::Place, tr("Group"));
                groupMenu->setIcon(QIcon(":/group.png"));
                groupMenu->setObjectName(QStringLiteral("fixtureGroupMenu"));
            }
            return groupMenu;
        };
        const QList<FixtureGroup*> groups = m_doc->fixtureGroups();
        bool canRebuild = false;
        if (selGroups.size() == 1)
        {
            FixtureGroup *rg = m_doc->fixtureGroup(selGroups.first());
            canRebuild = rg != NULL && rg->headSubGroupMap().isEmpty() == false;
        }
        // Group ▸ with a single entry is that entry, at the top (UX-80).
        const bool groupAlone = groups.isEmpty() == false && selFixtures.isEmpty()
                                && selGroups.size() == 1 && !canRebuild;
        /* A new group of what is picked comes first, whether or not the show
           has groups yet: this is where people look for it (his bug,
           2026-12-23). Selection ▸ keeps it too, as everywhere else. */
        if (selFixtures.isEmpty() == false || selGroups.size() > 1)
        {
            createGroups = groups_()->addAction(ContextMenus::createGroupFromSelectionText());
            createGroups->setObjectName(QStringLiteral("ctxCreateGroupFromSelection"));
            groupMenu->addSeparator();
        }
        if (groups.isEmpty() == false)
        {
            // Fixtures join it; a group selected comes in as a block.
            copyIntoMenu = groupAlone ? cm.addMenu(ContextMenu::Place, tr("Add to Group"))
                                      : groups_()->addMenu(tr("Add to Group"));
            foreach (FixtureGroup *g, groups)
            {
                if (g == NULL)
                    continue;
                QAction *a = copyIntoMenu->addAction(g->name());
                a->setData(g->id());
            }
        }
        if (selFixtures.isEmpty() == false)
            groups_()->addAction(m_unGroupAction);
        if (selGroups.isEmpty() == false)
        {
            /* Move to Folder ▸ and Delete Fixture Group… (the grouping only:
               the fixtures stay) come from ContextMenus::rig. */
            // A composite group rebuilt from the source groups its heads recorded.
            if (selGroups.size() == 1)
            {
                FixtureGroup *g = m_doc->fixtureGroup(selGroups.first());
                if (g != NULL && g->headSubGroupMap().isEmpty() == false && g->follows().isEmpty())
                    rebuildComposite = groups_()->addAction(tr("Rebuild Composite from Members"));
                // Made of other groups: it follows them, until told not to.
                if (g != NULL && !g->follows().isEmpty())
                {
                    QStringList names;
                    for (quint32 gid : g->follows())
                        if (const FixtureGroup *of = m_doc->fixtureGroup(gid))
                            names << of->name();
                    QAction *keep = groups_()->addAction(tr("Keep Up with %1").arg(names.join(QStringLiteral(", "))));
                    keep->setObjectName(QStringLiteral("groupFollows"));
                    keep->setCheckable(true);
                    keep->setChecked(true);
                    keep->setToolTip(tr("A light added to them, or taken out, is added or taken out here too. "
                                        "Off: this group keeps the lights it has now"));
                    const quint32 own = g->id();
                    connect(keep, &QAction::triggered, this, [this, own]() {
                        if (FixtureGroup *grp = m_doc->fixtureGroup(own))
                            grp->setFollows(QList<quint32>());
                    });
                }
            }
        }

        // Power circuits live in the power-distribution pane on the right
        // (put away with the Power estimate off for the show, Q293).
        if (selFixtures.isEmpty() == false && ShowFeatures::isOn(ShowFeatures::Power))
        {
            QMenu *powerMenu = setupMenu->addMenu(tr("Power"));
            ShowLevel::instance()->bind(powerMenu->menuAction(), QStringLiteral("fixtures.rules"));
            PowerDistribution *pd = m_doc->powerDistribution();
            circuitMenu = powerMenu->addMenu(selFixtures.size() > 1
                ? tr("Add %1 Fixtures to Circuit").arg(selFixtures.size())
                : tr("Add to Circuit"));
            bool haveCircuit = false;
            for (int s = 0; s < pd->sources().size(); s++)
            {
                const PowerSource &src = pd->sources().at(s);
                if (src.circuits.size() <= 1)
                {
                    // A wall socket, single-outlet UPS, or fresh source takes
                    // fixtures directly (its single/implicit circuit).
                    haveCircuit = true;
                    QAction *a = circuitMenu->addAction(tr("%1 (direct)").arg(src.name));
                    a->setData(QPoint(s, 0));
                    continue;
                }
                for (int c = 0; c < src.circuits.size(); c++)
                {
                    haveCircuit = true;
                    QAction *a = circuitMenu->addAction(tr("%1 / %2")
                            .arg(src.name).arg(src.circuits.at(c).name));
                    a->setData(QPoint(s, c));   // (source, circuit) indices
                }
            }
            if (haveCircuit == false)
            {
                QAction *none = circuitMenu->addAction(
                    tr("(no circuits yet — add one in the Power pane)"));
                none->setEnabled(false);
            }
            removeFromCircuit = powerMenu->addAction(tr("Remove from Circuit"));
        }
        setupMenu->addAction(m_fadeConfigAction);
        cm.add(ContextMenu::Place, setupMenu->menuAction());

        // ---- Deleting it: fixtures (a group alone: Delete Fixture Group…) ----
        if (selFixtures.isEmpty() == false)
            cm.add(ContextMenu::Remove, m_removeAction);
    }

    // ---- What the clicked row offers ----
    /* Creating something new is a root-ish click's (empty space, a universe,
       the Power or Fixture Groups roots, a folder), never a fixture's. */
    if (!haveFixtureOrGroupSelection && !ctxIsInventoryRoot)
    {
        cm.add(ContextMenu::Kind, m_addAction);
        cm.add(ContextMenu::Kind, m_addRGBAction);
    }

    // A universe row itself: where it goes (patching or changing it opens
    // the Connections tab's connection window; unpatching and the plural
    // actions go through UniversePatcher), and deleting it. Renaming is
    // inline.
    QAction *deleteUni = NULL;
    QAction *patchOut = NULL;
    QAction *unpatchOut = NULL;
    QAction *pluralPatch = NULL;
    QAction *pluralUnpatch = NULL;
    QAction *showInConnections = NULL;
    const quint32 ctxUni = m_ctxUniverse;
    QString ctxPlugin;
    quint32 ctxLine = 0;
    QList<quint32> pickedUnis;
    QList<UniversePatcher::UnpatchLeg> pickedLegs;
    if (ctxIsUniverseRow && m_patcher != NULL)
    {

        /* Several universe rows selected: the plural actions, named with
           their count, first -- the same two the Connections tab offers,
           in the order the universes were picked. */
        pickedUnis = orderedSelectedUniverses();
        if (pickedUnis.count() > 1 && pickedUnis.contains(ctxUni))
        {
            pluralPatch = cm.add(ContextMenu::Kind, UniversePatcher::patchSelectionText(pickedUnis.count()));
            pickedLegs = m_patcher->outputLegs(pickedUnis);
            QSet<quint32> withPatch;
            foreach (const UniversePatcher::UnpatchLeg &l, pickedLegs)
                withPatch.insert(l.universe);
            if (withPatch.isEmpty() == false)
                pluralUnpatch = cm.add(ContextMenu::Kind,
                    UniversePatcher::unpatchSelectionText(withPatch.count()));
        }

        /* This one universe: where it goes now, said in the menu itself,
           then what can be done about it. */
        InputOutputMap *iomap = m_doc->inputOutputMap();
        Universe *u = iomap != NULL ? iomap->universe(ctxUni) : NULL;
        for (int i = 0; u != NULL && i < u->outputPatchesCount() && ctxPlugin.isEmpty(); i++)
        {
            OutputPatch *op = u->outputPatch(i);
            if (op != NULL && op->plugin() != NULL && op->isPending() == false)
            {
                ctxPlugin = op->plugin()->name();
                ctxLine = op->output();
            }
        }
        const QStringList legs = m_patcher->outputText(ctxUni);
        /* Patching and changing it are the connection window (board Q153),
           the same one Connections opens, filled in with this universe. */
        if (legs.isEmpty())
        {
            patchOut = cm.add(ContextMenu::Open, tr("Patch Output…"));
            patchOut->setToolTip(tr("Choose the protocol, interface and node port this "
                                    "universe goes out on"));
        }
        else
        {
            QAction *where = cm.add(ContextMenu::Open, tr("Output: %1").arg(legs.join(QStringLiteral(" · "))));
            where->setEnabled(false);
            patchOut = cm.add(ContextMenu::Open, tr("Edit Connection…"));
            patchOut->setToolTip(tr("Where this universe goes, its input and feedback, "
                                    "in one window"));
            unpatchOut = cm.add(ContextMenu::Kind, tr("Unpatch Output"));
        }
        if (ShowStatus::instance()->actionLabel(QStringLiteral("connections.universe")).isEmpty() == false)
            showInConnections = cm.add(ContextMenu::Place, tr("Show in Connections"));

        deleteUni = cm.add(ContextMenu::Remove, tr("Delete Universe…"));
    }

    // The Power section: a new source from its root, a circuit on a source.
    QAction *addPowerSource = NULL;
    QAction *addCircuit = NULL;
    if (ctxPowerSource != -2)
    {
        addPowerSource = cm.add(ContextMenu::Kind, tr("Add Power Source…"));
        if (ctxPowerSource >= 0)
            addCircuit = cm.add(ContextMenu::Kind, tr("Add Circuit…"));
    }

    // "New Group..." on the Fixture Groups root or one of its folders.
    QString newGroupPath;
    bool offerNewGroup = false;
    if (QTreeWidgetItem *clickedItem = m_fixtures_tree->itemAt(pos))
    {
        const QVariant folderVar = clickedItem->data(KColumnName, PROP_FOLDER);
        if (folderVar.isValid())
        {
            offerNewGroup = true;
            newGroupPath = folderVar.toString();
        }
    }
    if (offerNewGroup)
    {
        cm.add(ContextMenu::Kind, m_newGroupAction);
    }

    // The Duplicate names root: number them apart.
    QAction *fixDuplicates = NULL;
    if (QTreeWidgetItem *clicked = m_fixtures_tree->itemAt(pos))
    {
        if (clicked->data(KColumnName, PROP_DUPLICATES).isValid()
            && !m_doc->duplicateFixtureNames().isEmpty())
        {
            fixDuplicates = cm.add(ContextMenu::Kind, tr("Number the Duplicates"));
            fixDuplicates->setToolTip(tr("Of each name, the patched fixture keeps it; the others "
                                         "become “name #2”, “name #3”…"));
        }
    }

    // The Address clashes root: give every one of them a home.
    QAction *fixClashes = NULL;
    if (QTreeWidgetItem *clicked = m_fixtures_tree->itemAt(pos))
    {
        if (clicked->data(KColumnName, PROP_CLASHES).isValid() && !m_doc->addressClashes().isEmpty())
        {
            fixClashes = cm.add(ContextMenu::Kind, tr("Patch the Clashing Fixtures…"));
            fixClashes->setToolTip(tr("Propose free channels for each one, to review and apply"));
        }
    }

    /* Right-clicked a model's folder (or one of its fixtures) in the
       Inventory: adding starts on that model and mode ("when I right click
       on a model .. it should auto select that model from the list for
       adding"); a manufacturer's folder, on that manufacturer. */
    quint32 likeFixture = Fixture::invalidId();
    QString likeManufacturer;
    QTreeWidgetItem *invHit = m_fixtures_tree->itemAt(pos);
    if (invHit != NULL && invHit->data(KColumnName, PROP_INVENTORY).toInt() == 2)
    {
        // A model folder holds fixtures; a manufacturer folder holds models.
        std::function<quint32(QTreeWidgetItem *)> firstFixture = [&](QTreeWidgetItem *n) -> quint32 {
            for (int c = 0; c < n->childCount(); ++c)
            {
                QTreeWidgetItem *ch = n->child(c);
                if (ch->data(KColumnName, PROP_ID).isValid() && !ch->data(KColumnName, PROP_HEAD).isValid())
                    return ch->data(KColumnName, PROP_ID).toString().toUInt();
                const quint32 deeper = firstFixture(ch);
                if (deeper != Fixture::invalidId())
                    return deeper;
            }
            return Fixture::invalidId();
        };
        bool modelFolder = false;
        for (int c = 0; c < invHit->childCount() && !modelFolder; ++c)
            modelFolder = invHit->child(c)->data(KColumnName, PROP_ID).isValid();
        const quint32 any = firstFixture(invHit);
        Fixture *af = m_doc->fixture(any);
        if (modelFolder)
            likeFixture = any;
        else if (af != NULL && af->fixtureDef() != NULL)
            likeManufacturer = af->fixtureDef()->manufacturer();
    }
    else if (invHit != NULL && stagedSel.size() == 1 && selFixtures.size() == 1)
    {
        likeFixture = stagedSel.first();   // a staged fixture: more like it
    }
    Fixture *likeFx = m_doc->fixture(likeFixture);
    QString addLabel = tr("Add to Inventory…");
    if (likeFx != NULL)
        addLabel = tr("Add More %1 to Inventory…").arg(likeFx->groupingModel());   // as its folder reads
    else if (!likeManufacturer.isEmpty())
        addLabel = tr("Add %1 Fixtures to Inventory…").arg(likeManufacturer);

    if (ctxIsInventoryRoot || likeFx != NULL)
    {
        addToInv = cm.add(ContextMenu::Kind, addLabel);
        if (ctxIsInventoryRoot)
            patchAll = cm.add(ContextMenu::Kind, tr("Patch Inventory…"));
    }

    // ---- The view ----
    /* The list's view: on a fixture or group row the menu is full, and the
       toolbar and the roots carry it (UX-80). */
    if (!haveFixtureOrGroupSelection)
    {
        QMenu *viewMenu = cm.addMenu(ContextMenu::View, tr("View"));
        viewMenu->addAction(m_expandAllAction);
        viewMenu->addAction(m_collapseAllAction);
    }
    cm.finish();

    QAction *chosen = menu.exec(QCursor::pos());

    // addFixture() (fired from m_addAction during exec above) has already
    // consumed the context; clear it so a later toolbar Add starts from the
    // global default.
    m_ctxUniverse = InputOutputMap::invalidUniverse();

    if (chosen == NULL)
        return;

    if (whyOn != NULL && chosen == whyOn)
    {
        WhyOnPanel::showFor(m_doc, selFixtures.first(), 0xFFFFFFFF, this, QCursor::pos());
        return;
    }
    if (patchOut != NULL && chosen == patchOut)
    {
        if (ConnectionEditor::edit(m_doc, ctxUni, ctxPlugin, ctxLine, this)
                && m_fixtures_tree != NULL)
            m_fixtures_tree->updateUniverseLabels();
        return;
    }
    if (unpatchOut != NULL && chosen == unpatchOut)
    {
        m_patcher->unpatchLegs(m_patcher->outputLegs(QList<quint32>() << ctxUni));
        return;
    }
    if (pluralPatch != NULL && chosen == pluralPatch)
    {
        m_patcher->patchSelectionTo(pickedUnis);
        return;
    }
    if (pluralUnpatch != NULL && chosen == pluralUnpatch)
    {
        m_patcher->unpatchLegs(pickedLegs);
        return;
    }
    if (showInConnections != NULL && chosen == showInConnections)
    {
        ShowStatus::instance()->runAction(QStringLiteral("connections.universe"), this,
                                          QVariantList() << ctxUni);
        return;
    }
    if (readdress != NULL && chosen == readdress)
    {
        patchOrReaddress(readdressIds);
        return;
    }
    if (fixDuplicates != NULL && chosen == fixDuplicates)
    {
        m_doc->makeFixtureNamesUnique();
        updateView();
        return;
    }
    if (fixClashes != NULL && chosen == fixClashes)
    {
        patchOrReaddress(m_doc->addressClashes());
        return;
    }
    if (returnToInv != NULL && chosen == returnToInv)
    {
        returnToInventory(patchedSel);
        return;
    }
    if (addToInv != NULL && chosen == addToInv)
    {
        addFixtureImpl(true, likeFixture, likeManufacturer);
        return;
    }
    if (patchAll != NULL && chosen == patchAll)
    {
        patchInventory(QList<quint32>());
        return;
    }

    if (offerNewGroup && chosen == m_newGroupAction)
    {
        // Suggest an equilateral grid, same heuristic slotGroupSelected() used
        // for a selection-driven "New Group..." -- no selection is implied
        // here (this is a root/folder click, not a fixture one), so this
        // always takes the empty-group default (a small grid to drop into).
        CreateFixtureGroup cfg(this);
        cfg.setSize(QSize(4, 4));
        if (cfg.exec() == QDialog::Accepted)
        {
            FixtureGroup *grp = new FixtureGroup(m_doc);
            grp->setName(cfg.name());
            grp->setSize(cfg.size());
            grp->setPath(newGroupPath);
            if (m_doc->addFixtureGroup(grp))
                recordMade(m_doc, QList<quint32>(), { grp->id() });
            else
                delete grp;
            updateGroupMenu();
            updateView();
        }
        return;
    }

    if (editDefinition != NULL && chosen == editDefinition)
    {
        AppUtil::launchFixtureEditor(editDefinitionPath, this);
        return;
    }

    if (rebuildComposite != NULL && chosen == rebuildComposite)
    {
        const int blocks = m_doc->programmer()->rebuildCompositeGroup(selGroups.first());
        if (blocks > 0)
            updateView();
        return;
    }

    if (chosen == ungroupOnly && selGroups.isEmpty() == false)
    {
        /* Name them: "Remove 3 groups" is not enough to check against when the
           tree selection is not entirely obvious. */
        QStringList gnames;
        foreach (quint32 gid, selGroups)
            if (FixtureGroup *g = m_doc->fixtureGroup(gid))
                gnames << g->name();
        if (QMessageBox::question(this, tr("Remove Group"),
                (tr("Remove %n group(s) — %1 — keeping every fixture in them?",
                    "", selGroups.size()).arg(gnames.join(", "))
                 + QStringLiteral("\n\n") + GroupEdits::cuesText(m_doc, selGroups)).trimmed(),
                QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
            return;

        foreach (quint32 gid, selGroups)
            m_doc->deleteFixtureGroup(gid);
        updateView();
        return;
    }

    if (selectSimilar != NULL && chosen == selectSimilar)
    {
        selectAllSimilar();
        return;
    }

    if (moveToFolder != NULL && moveToFolder->actions().contains(chosen))
    {
        if (applyMoveToFolder(this, m_doc, selGroups, chosen))
            updateView();
    }
    else if (createGroups != NULL && chosen == createGroups)
    {
        /* Filed where the selection was made: the folder of the groups
           picked, or of the group the fixtures were picked in. */
        QList<quint32> where = selGroups;
        foreach (QTreeWidgetItem *item, m_fixtures_tree->selectedItems())
        {
            const QVariant pg = item->parent() != NULL
                                    ? item->parent()->data(KColumnName, PROP_GROUP) : QVariant();
            if (pg.isValid() && item->data(KColumnName, PROP_GROUP).isValid() == false)
                where << pg.toUInt();
        }
        createGroupsFromSelection(selFixtures, selGroups, commonGroupFolder(m_doc, where));
    }
    else if (copyIntoMenu != NULL && copyIntoMenu->actions().contains(chosen))
    {
        FixtureGroup *target = m_doc->fixtureGroup(chosen->data().toUInt());
        if (target != NULL)
        {
            copySelectionIntoGroup(target, selFixtures, selGroups);
            updateView();
        }
    }
    else if (circuitMenu != NULL && circuitMenu->actions().contains(chosen))
    {
        const QPoint sc = chosen->data().toPoint();
        PowerDistribution *pd = m_doc->powerDistribution();
        foreach (quint32 fid, selFixtures)
            pd->assignFixture(fid, sc.x(), sc.y());
        m_doc->setModified();
        if (m_power != NULL)
            m_power->refresh();
    }
    else if (chosen == removeFromCircuit)
    {
        PowerDistribution *pd = m_doc->powerDistribution();
        foreach (quint32 fid, selFixtures)
            pd->unassignFixture(fid);
        m_doc->setModified();
        if (m_power != NULL)
            m_power->refresh();
    }
    else if (chosen == deleteUni)
    {
        // m_ctxUniverse is cleared as soon as the menu closes (above).
        deleteUniverse(ctxUni);
    }
    else if (chosen == addPowerSource)
    {
        // Same defaults slotAddSource() uses in the Power pane itself.
        QSettings settings;
        PowerDistribution *pd = m_doc->powerDistribution();
        PowerSource src;
        src.name = tr("Source %1").arg(pd->sources().size() + 1);
        src.voltage = settings.value(QStringLiteral("power/defaultVoltage"), 120.0).toDouble();
        pd->sources().append(src);
        m_doc->setModified();
        updateView();
        if (m_power != NULL)
            m_power->refresh();
    }
    else if (chosen == addCircuit && ctxPowerSource >= 0)
    {
        QSettings settings;
        PowerDistribution *pd = m_doc->powerDistribution();
        if (ctxPowerSource < pd->sources().size())
        {
            PowerCircuit cir;
            PowerSource &src = pd->sources()[ctxPowerSource];
            cir.name = tr("Circuit %1").arg(src.circuits.size() + 1);
            cir.ratedAmps = settings.value(QStringLiteral("power/defaultBreakerAmps"), 20.0).toDouble();
            cir.deratePercent = settings.value(QStringLiteral("power/deratePercent"), 80).toInt();
            src.circuits.append(cir);
            m_doc->setModified();
            updateView();
            if (m_power != NULL)
                m_power->refresh();
        }
    }
}

/** Mirrors ConnectionsTree::deleteUniverse() -- same rule, same messages,
 *  since this is the same operation reached from a second tree. Not shared
 *  code because the two classes don't share a base to hang it off of; keep
 *  them in sync by hand if the rule ever changes. */
void FixtureManager::deleteUniverse(quint32 universe)
{
    InputOutputMap *iomap = m_doc->inputOutputMap();
    Universe *uni = iomap ? iomap->universe(universe) : NULL;
    if (uni == NULL)
        return;

    // Only the LAST universe can go: removeUniverse() refuses anything else
    // rather than leave a gap in the numbering, which the whole patch API
    // depends on. Say so BEFORE asking, rather than asking a question that
    // cannot be honoured.
    if (universe + 1 != iomap->universesCount())
    {
        QMessageBox::information(this, tr("Delete universe"),
            tr("Only the last universe can be deleted — removing one from the "
               "middle would renumber the others and repoint every patch after "
               "it.\n\nDelete universe %1 first, and work back.")
                .arg(iomap->universesCount()));
        return;
    }

    // Deleting a universe orphans every fixture patched into it -- they keep
    // their universe id and simply lose output -- so this IS undoable, and
    // the warning says which part is recoverable.
    if (QMessageBox::question(
            this, tr("Delete universe"),
            tr("Delete \"%1\" completely?\n\nAny fixtures patched into it will "
               "lose their output until it is restored.").arg(uni->name()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (iomap->patchUndo() != NULL)
        iomap->patchUndo()->captureUniverses(tr("delete universe \"%1\"")
                                                 .arg(uni->name()));

    if (iomap->removeUniverse(int(universe)) == false)
    {
        // Guarded above, so reaching here means the rule changed underneath
        // us. Do not leave a spent undo step and a modified flag behind for
        // a deletion that did not happen.
        if (iomap->patchUndo() != NULL)
            iomap->patchUndo()->clear();
        QMessageBox::warning(this, tr("Delete universe"),
                             tr("\"%1\" could not be deleted.").arg(uni->name()));
        return;
    }

    m_doc->setModified();
    updateView();
}

void FixtureManager::syncUniversePickOrder()
{
    if (m_fixtures_tree == NULL)
        return;
    /* What is selected now, in list order; then the picking order of what is
       still selected, with what is new appended -- one ctrl-click adds one, a
       shift-click range several in list order, a plain click starts again. */
    QList<quint32> now;
    for (QTreeWidgetItemIterator it(m_fixtures_tree, QTreeWidgetItemIterator::Selected); *it; ++it)
    {
        const QVariant uv = (*it)->data(KColumnName, PROP_UNIVERSE);
        if (uv.isValid() && now.contains(uv.toUInt()) == false)
            now << uv.toUInt();
    }
    QList<quint32> order;
    foreach (quint32 u, m_universePickOrder)
        if (now.contains(u))
            order << u;
    foreach (quint32 u, now)
        if (order.contains(u) == false)
            order << u;
    m_universePickOrder = order;
}

QList<quint32> FixtureManager::orderedSelectedUniverses()
{
    syncUniversePickOrder();
    return m_universePickOrder;
}

void FixtureManager::slotChannelGroupContextMenuRequested(const QPoint &pos)
{
    Q_UNUSED(pos);                  // the menu opens at the cursor
    QMenu menu(this);

    // Creation is always offered, same as the fixtures tree's Add actions.
    menu.addAction(m_addChannelsGroupAction);

    // Properties/Move Up/Move Down only make sense for a single selected
    // group; Remove works for one or several. Mirrors the enable-state
    // logic slotChannelsGroupSelectionChanged() already maintains for these
    // same actions' toolbar-button days — read fresh here since a menu
    // should omit what doesn't apply, not just gray it out (matching the
    // fixtures tree context menu's convention).
    const int selectedCount = m_channel_groups_tree->selectedItems().size();
    if (selectedCount > 0)
    {
        menu.addSeparator();
        if (selectedCount == 1)
        {
            menu.addAction(m_propertiesAction);
            menu.addAction(m_moveUpAction);
            menu.addAction(m_moveDownAction);
        }
        menu.addAction(m_removeAction);
    }

    menu.exec(QCursor::pos());
}

void FixtureManager::slotGroupFolderRenamed(const QString& oldPath,
                                            const QString& newLeaf)
{
    // Compute new path: keep all parent segments, replace the last one.
    const int slash = oldPath.lastIndexOf('/');
    const QString parentPrefix = (slash < 0) ? QString() : oldPath.left(slash + 1);
    const QString newPath = parentPrefix + newLeaf;

    bool changed = false;
    foreach (FixtureGroup *g, m_doc->fixtureGroups())
    {
        if (g == NULL)
            continue;
        const QString gp = g->path();
        // Match exact folder or any descendant (e.g. "Stage/Left/Sub").
        if (gp == oldPath || gp.startsWith(oldPath + "/"))
        {
            g->setPath(newPath + gp.mid(oldPath.length()));
            changed = true;
        }
    }
    if (changed)
    {
        m_doc->setModified();
        updateView();
    }
}

void FixtureManager::slotGroupsDroppedOnFolder(const QList<quint32>& groupIds,
                                               const QString& destPath)
{
    // Defer: this runs from the tree's dropEvent; setPath()+updateView() would
    // rebuild (delete) the tree items while Qt's drag machinery still uses the
    // dragged item -> use-after-free. Apply once the drop has fully returned.
    QTimer::singleShot(0, this, [this, groupIds, destPath]() {
        bool changed = false;
        foreach (quint32 id, groupIds)
        {
            FixtureGroup *g = m_doc->fixtureGroup(id);
            if (g != NULL && g->path() != destPath)
            {
                g->setPath(destPath);
                changed = true;
            }
        }
        if (changed)
        {
            m_doc->setModified();
            updateView();
        }
    });
}

/*****************************************************************************
 * Group tools: select all similar, move to folder (shared with Build)
 *****************************************************************************/

QString FixtureManager::fixtureKind(const Fixture *fxi)
{
    if (fxi == NULL)
        return QString();
    const QLCFixtureDef *def = fxi->fixtureDef();
    const QLCFixtureMode *mode = fxi->fixtureMode();
    return QStringList({ def != NULL ? def->manufacturer() : QString(),
                         def != NULL ? def->model() : QString::number(int(fxi->type())),
                         mode != NULL ? mode->name() : QString(),
                         QString::number(fxi->channels()) }).join(QChar(0x1f));
}

QList<quint32> FixtureManager::similarFixtures(Doc *doc, const QList<quint32> &like,
                                               const QList<quint32> &pool)
{
    QSet<QString> kinds;
    foreach (quint32 fid, like)
        if (Fixture *f = doc->fixture(fid))
            kinds.insert(fixtureKind(f));
    QList<quint32> out;
    foreach (quint32 fid, pool)
    {
        Fixture *f = doc->fixture(fid);
        if (f != NULL && kinds.contains(fixtureKind(f)) && !out.contains(fid))
            out << fid;
    }
    return out;
}

namespace
{
/* A group's make-up: how many fixtures of each kind it holds, and how many
   of their heads (a "DS1t RGB" split of DS1t holds the same fixtures). */
QMap<QString, int> groupMakeUp(Doc *doc, const FixtureGroup *g)
{
    QMap<QString, int> m;
    foreach (quint32 fid, g->fixtureList())
        if (Fixture *f = doc->fixture(fid))
            m[FixtureManager::fixtureKind(f)]++;
    m.insert(QStringLiteral("\x1fheads"), int(g->headList().size()));
    return m;
}
}

QList<quint32> FixtureManager::similarGroups(Doc *doc, const QList<quint32> &like)
{
    QList<QPair<QString, QMap<QString, int> > > keys;
    foreach (quint32 gid, like)
        if (FixtureGroup *g = doc->fixtureGroup(gid))
            keys << qMakePair(g->path(), groupMakeUp(doc, g));
    QList<quint32> out;
    foreach (FixtureGroup *g, doc->fixtureGroups())
    {
        if (g == NULL)
            continue;
        if (keys.contains(qMakePair(g->path(), groupMakeUp(doc, g))))
            out << g->id();
    }
    return out;
}

QStringList FixtureManager::groupFolders(Doc *doc)
{
    QSet<QString> paths;
    foreach (FixtureGroup *g, doc->fixtureGroups())
    {
        if (g == NULL)
            continue;
        QString p = g->path();
        while (!p.isEmpty())
        {
            paths.insert(p);
            const int slash = p.lastIndexOf('/');
            p = slash < 0 ? QString() : p.left(slash);
        }
    }
    QStringList out(paths.begin(), paths.end());
    std::sort(out.begin(), out.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    return out;
}

QString FixtureManager::commonGroupFolder(Doc *doc, const QList<quint32> &groupIds)
{
    QString common;
    bool first = true;
    foreach (quint32 gid, groupIds)
    {
        FixtureGroup *g = doc->fixtureGroup(gid);
        if (g == NULL)
            continue;
        if (first)
            common = g->path();
        else if (g->path() != common)
            return QString();
        first = false;
    }
    return common;
}

QString FixtureManager::cleanFolderPath(const QString &path)
{
    QStringList parts;
    foreach (const QString &seg, path.split('/'))
        if (!seg.trimmed().isEmpty())
            parts << seg.trimmed();
    return parts.join('/');
}

int FixtureManager::moveGroupsToFolder(Doc *doc, const QList<quint32> &groupIds,
                                       const QString &path)
{
    const QString p = cleanFolderPath(path);
    int moved = 0;
    foreach (quint32 gid, groupIds)
    {
        FixtureGroup *g = doc->fixtureGroup(gid);
        if (g != NULL && g->path() != p)
        {
            g->setPath(p);   // changed() -> the trees reload
            moved++;
        }
    }
    if (moved > 0)
        doc->setModified();
    return moved;
}

void FixtureManager::fillMoveToFolderMenu(QMenu *sub, Doc *doc, const QList<quint32> &groupIds)
{
    // Where they all are already is not somewhere to move them.
    bool allSame = true;
    const QString common = commonGroupFolder(doc, groupIds);
    foreach (quint32 gid, groupIds)
        if (FixtureGroup *g = doc->fixtureGroup(gid))
            allSame = allSame && g->path() == common;

    QAction *root = sub->addAction(tr("Fixture Groups (no folder)"));
    root->setData(QString(""));
    root->setEnabled(!(allSame && common.isEmpty()));
    foreach (const QString &f, groupFolders(doc))
    {
        // Nested folders read as a path, indented under their parent.
        const int depth = f.count('/');
        QAction *a = sub->addAction(QIcon(":/folder.png"),
                                    QString(depth * 4, QChar(' ')) + f.section('/', -1));
        a->setData(f);
        a->setToolTip(f);
        a->setEnabled(!(allSame && common == f));
    }
    sub->addSeparator();
    QAction *nf = sub->addAction(tr("New Folder…"));
    nf->setObjectName(QStringLiteral("newGroupFolder"));
    ShowLevel::instance()->bind(nf, QStringLiteral("fixtures.groups"));
    nf->setToolTip(tr("Make a folder and move them into it -- inside the one they are in"));
}

bool FixtureManager::applyMoveToFolder(QWidget *parent, Doc *doc, const QList<quint32> &groupIds,
                                       QAction *chosen)
{
    if (chosen == NULL)
        return false;
    if (chosen->objectName() == QLatin1String("newGroupFolder"))
    {
        const QString inside = commonGroupFolder(doc, groupIds);
        bool ok = false;
        const QString name = QInputDialog::getText(parent, tr("Move to New Folder"),
            inside.isEmpty()
                ? tr("Folder name (a “/” nests it: “Movers/Front”):")
                : tr("Folder name, inside “%1” (a “/” nests it):").arg(inside),
            QLineEdit::Normal, QString(), &ok);
        const QString leaf = cleanFolderPath(name);
        if (!ok || leaf.isEmpty())
            return true;
        moveGroupsToFolder(doc, groupIds, inside.isEmpty() ? leaf : inside + '/' + leaf);
        return true;
    }
    const QVariant v = chosen->data();
    if (v.typeId() != QMetaType::QString)
        return false;
    moveGroupsToFolder(doc, groupIds, v.toString());
    return true;
}

bool FixtureManager::newGroupFolder(QString *path) const
{
    QTreeWidgetItem *item = m_fixtures_tree->currentItem();
    // A fixture (or a head) inside a group: that group.
    while (item != NULL && !item->data(KColumnName, PROP_GROUP).isValid()
           && !item->data(KColumnName, PROP_FOLDER).isValid()
           && item->parent() != NULL)
        item = item->parent();
    if (item == NULL)
        return false;
    const QVariant folder = item->data(KColumnName, PROP_FOLDER);
    if (folder.isValid())
    {
        *path = folder.toString();
        return true;
    }
    const QVariant gv = item->data(KColumnName, PROP_GROUP);
    FixtureGroup *grp = gv.isValid() ? m_doc->fixtureGroup(gv.toUInt()) : NULL;
    if (grp == NULL)
        return false;
    *path = grp->path();
    return true;
}

QString FixtureManager::newHereLabel() const
{
    QString path;
    if (!newGroupFolder(&path))
        return QString();
    return path.isEmpty() ? tr("New Group") : tr("New Group in %1").arg(path);
}

quint32 FixtureManager::newHere()
{
    QString path;
    if (!newGroupFolder(&path))
        return FixtureGroup::invalidId();
    QStringList taken;
    foreach (FixtureGroup *g, m_doc->fixtureGroups())
        taken << g->name();
    QString name = tr("New Group");
    for (int n = 2; taken.contains(name); ++n)
        name = tr("New Group %1").arg(n);
    // As New Group… makes one on a folder: an empty 4×4 grid to drop into.
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName(name);
    grp->setSize(QSize(4, 4));
    grp->setPath(path);
    if (!m_doc->addFixtureGroup(grp))
    {
        delete grp;
        return FixtureGroup::invalidId();
    }
    recordMade(m_doc, QList<quint32>(), { grp->id() });
    updateGroupMenu();
    updateView();
    QTreeWidgetItem *item = m_fixtures_tree->groupItem(grp->id());
    if (item != NULL)
    {
        for (QTreeWidgetItem *p = item->parent(); p != NULL; p = p->parent())
            p->setExpanded(true);
        m_fixtures_tree->clearSelection();
        m_fixtures_tree->setCurrentItem(item);
        m_fixtures_tree->scrollToItem(item);
        slotSelectionChanged();
    }
    // Its name, in the editor, ready to type.
    if (m_groupEditor != NULL)
        if (QLineEdit *edit = m_groupEditor->findChild<QLineEdit *>(QStringLiteral("m_nameEdit")))
        {
            edit->setFocus(Qt::ShortcutFocusReason);
            edit->selectAll();
        }
    return grp->id();
}

void FixtureManager::revealRows(const QList<quint32> &fixtures, const QList<quint32> &groups)
{
    QList<QTreeWidgetItem *> rows;
    for (quint32 id : fixtures)
        if (QTreeWidgetItem *it = m_fixtures_tree->fixtureItem(id))
            rows << it;
    for (quint32 id : groups)
        if (QTreeWidgetItem *it = m_fixtures_tree->groupItem(id))
            rows << it;
    if (rows.isEmpty())
        return;
    m_fixtures_tree->clearSelection();
    for (QTreeWidgetItem *it : rows)
    {
        for (QTreeWidgetItem *p = it->parent(); p != NULL; p = p->parent())
            if (!p->isExpanded())
                p->setExpanded(true);
        it->setSelected(true);
    }
    m_fixtures_tree->setCurrentItem(rows.first(), 0, QItemSelectionModel::NoUpdate);
    m_fixtures_tree->scrollToRow(rows.first());
}

void FixtureManager::recordMade(Doc *doc, const QList<quint32> &fixtures, const QList<quint32> &groups,
                                const QList<quint32> &srcFixtures, const QList<quint32> &srcGroups)
{
    Monitor *mon = Monitor::instance();
    if (doc == NULL || mon == NULL || (fixtures.isEmpty() && groups.isEmpty()))
        return;
    /* What the undo took away, as XML, for the redo to put back -- the
       state at the undo, so a rename or a patch made since comes back too. */
    struct Taken
    {
        QList<QByteArray> fixtures;
        QList<QByteArray> groups;
    };
    QSharedPointer<Taken> taken(new Taken);
    QPointer<Doc> d(doc);
    /* What the step restored or changed ends up selected and in view: the
       originals after an undo, the copies after a redo. */
    auto refresh = [](const QList<quint32> &selFixtures, const QList<quint32> &selGroups) {
        if (FixtureManager *fm = FixtureManager::instance())
        {
            fm->updateGroupMenu();
            fm->updateView();
            fm->revealRows(selFixtures, selGroups);
        }
    };
    // Fixtures come and go only in Design, as everywhere else on this tab.
    auto undo = [d, fixtures, groups, srcFixtures, srcGroups, taken, refresh]() {
        if (d.isNull() || d->mode() != Doc::Design)
            return;
        taken->fixtures.clear();
        taken->groups.clear();
        for (quint32 gid : groups)
            if (FixtureGroup *grp = d->fixtureGroup(gid))
            {
                QByteArray xml;
                QXmlStreamWriter w(&xml);
                w.writeStartDocument();
                grp->saveXML(&w);
                w.writeEndDocument();
                taken->groups << xml;
                d->deleteFixtureGroup(gid);
            }
        for (quint32 fid : fixtures)
            if (Fixture *fx = d->fixture(fid))
            {
                QByteArray xml;
                QXmlStreamWriter w(&xml);
                w.writeStartDocument();
                fx->saveXML(&w);
                w.writeEndDocument();
                taken->fixtures << xml;
                d->deleteFixture(fid);
            }
        d->setModified();
        refresh(srcFixtures, srcGroups);
    };
    auto redo = [d, fixtures, groups, taken, refresh]() {
        if (d.isNull() || d->mode() != Doc::Design)
            return;
        for (const QByteArray &xml : taken->fixtures)
        {
            QXmlStreamReader r(xml);
            while (!r.atEnd() && !r.isStartElement())
                r.readNext();
            Fixture *fx = new Fixture(d);
            if (!r.isStartElement() || !fx->loadXML(r, d, d->fixtureDefCache())
                || !d->addFixture(fx, fx->id()))
                delete fx;
        }
        for (const QByteArray &xml : taken->groups)
        {
            QXmlStreamReader r(xml);
            while (!r.atEnd() && !r.isStartElement())
                r.readNext();
            FixtureGroup *grp = new FixtureGroup(d);
            if (!r.isStartElement() || !grp->loadXML(r) || !d->addFixtureGroup(grp, grp->id()))
                delete grp;
        }
        d->setModified();
        refresh(fixtures, groups);
    };
    mon->pushUndoCallback(undo, redo);
}

void FixtureManager::recordGroupRename(Doc *doc, quint32 gid, const QString &before)
{
    Monitor *mon = Monitor::instance();
    FixtureGroup *grp = doc != NULL ? doc->fixtureGroup(gid) : NULL;
    if (mon == NULL || grp == NULL || grp->name() == before)
        return;
    const QString after = grp->name();
    QPointer<Doc> d(doc);
    auto name = [d, gid](const QString &n) {
        FixtureGroup *g = d.isNull() ? NULL : d->fixtureGroup(gid);
        if (g == NULL)
            return;
        g->setName(n);
        d->setModified();
        if (FixtureManager *fm = FixtureManager::instance())
            fm->revealRows(QList<quint32>(), { gid });
    };
    mon->pushUndoCallback([name, before]() { name(before); }, [name, after]() { name(after); });
}

int FixtureManager::selectAllSimilar()
{
    /* What is selected, in ids: rows die with the tree. A fixture picked
       inside a group looks for its like in that group; picked anywhere
       else, across the rig. */
    QList<quint32> groups;
    QMap<quint32, QList<quint32> > inGroup;     // group id -> fixtures picked there
    QList<quint32> loose;
    foreach (QTreeWidgetItem *it, m_fixtures_tree->selectedItems())
    {
        const QVariant gv = it->data(KColumnName, PROP_GROUP);
        if (gv.isValid())
        {
            groups << gv.toUInt();
            continue;
        }
        const QVariant fv = it->data(KColumnName, PROP_ID);
        if (!fv.isValid() || it->data(KColumnName, PROP_HEAD).isValid())
            continue;
        const QVariant pg = it->parent() != NULL ? it->parent()->data(KColumnName, PROP_GROUP)
                                                 : QVariant();
        if (pg.isValid())
            inGroup[pg.toUInt()] << fv.toUInt();
        else
            loose << fv.toUInt();
    }

    const QList<quint32> grpSel = similarGroups(m_doc, groups);
    QMap<quint32, QList<quint32> > inGroupSel;
    for (auto it = inGroup.constBegin(); it != inGroup.constEnd(); ++it)
        if (FixtureGroup *g = m_doc->fixtureGroup(it.key()))
            inGroupSel[it.key()] = similarFixtures(m_doc, it.value(), g->fixtureList());
    QList<quint32> allIds;
    foreach (Fixture *f, m_doc->fixtures())
        allIds << f->id();
    const QList<quint32> looseSel = similarFixtures(m_doc, loose, allIds);

    QList<QTreeWidgetItem *> rows;
    for (QTreeWidgetItemIterator it(m_fixtures_tree); *it != NULL; ++it)
    {
        QTreeWidgetItem *row = *it;
        const QVariant gv = row->data(KColumnName, PROP_GROUP);
        if (gv.isValid())
        {
            if (grpSel.contains(gv.toUInt()))
                rows << row;
            continue;
        }
        const QVariant fv = row->data(KColumnName, PROP_ID);
        if (!fv.isValid() || row->data(KColumnName, PROP_HEAD).isValid() || row->parent() == NULL)
            continue;
        const quint32 fid = fv.toString().toUInt();
        QTreeWidgetItem *par = row->parent();
        const QVariant pg = par->data(KColumnName, PROP_GROUP);
        if (pg.isValid())
        {
            if (inGroupSel.value(pg.toUInt()).contains(fid))
                rows << row;
        }
        // The rig's own row of it: under its universe, or the Inventory.
        else if ((par->data(KColumnName, PROP_UNIVERSE).isValid()
                  || par->data(KColumnName, PROP_INVENTORY).toInt() == 2)
                 && looseSel.contains(fid))
            rows << row;
    }
    if (rows.isEmpty())
        return 0;

    // One selection change, not one per row.
    const bool was = m_fixtures_tree->blockSignals(true);
    m_fixtures_tree->clearSelection();
    foreach (QTreeWidgetItem *row, rows)
    {
        row->setSelected(true);
        for (QTreeWidgetItem *p = row->parent(); p != NULL; p = p->parent())
            p->setExpanded(true);
    }
    m_fixtures_tree->setCurrentItem(rows.first(), KColumnName, QItemSelectionModel::NoUpdate);
    m_fixtures_tree->blockSignals(was);
    m_fixtures_tree->scrollToItem(rows.first());
    const int n = rows.size();
    slotSelectionChanged();
    return n;
}

void FixtureManager::slotFixturesDroppedOnCircuit(const QList<quint32>& fixtureIds,
                                                  int sourceIdx, int circuitIdx)
{
    // Deferred for the same reason as slotGroupsDroppedOnFolder(): this runs
    // from the tree's dropEvent, and updateView() rebuilds (deletes) the tree
    // items while Qt's drag machinery still references the dragged item.
    QTimer::singleShot(0, this, [this, fixtureIds, sourceIdx, circuitIdx]() {
        PowerDistribution *pd = m_doc->powerDistribution();
        int gone = 0, assigned = 0;
        foreach (quint32 fid, fixtureIds)
        {
            // A refused assignment never changes anything: say so (below).
            if (m_doc->fixture(fid) != NULL && pd->assignFixture(fid, sourceIdx, circuitIdx))
                assigned++;
            else
                gone++;
        }
        if (gone > 0)
        {
            const bool circuitMissing = sourceIdx < 0 || sourceIdx >= pd->sources().size()
                || (circuitIdx > 0 && circuitIdx >= pd->sources().at(sourceIdx).circuits.size());
            if (circuitMissing)
                sayFixturesNote(tr("That circuit is gone (the Power list changed), so %n fixture(s) "
                                   "stayed where they were. Drop them on a circuit that is listed.",
                                   "", int(fixtureIds.size())));
            else
                sayFixturesNote(tr("%n fixture(s) could not be put on that circuit: no longer in the "
                                   "patch.", "", gone));
        }
        if (assigned > 0)
            m_doc->setModified();
        if (m_power != NULL)
            m_power->refresh();
        updateView();
    });
}

void FixtureManager::sayFixturesNote(const QString &text)
{
    // A line under the tree for a few seconds: the drop was refused, here is why.
    if (m_fixturesNote == NULL)
        return;
    m_fixturesNote->setText(text);
    m_fixturesNote->setVisible(true);
    QTimer::singleShot(8000, m_fixturesNote, [this, text]() {
        if (m_fixturesNote != NULL && m_fixturesNote->text() == text)
            m_fixturesNote->setVisible(false);
    });
}
