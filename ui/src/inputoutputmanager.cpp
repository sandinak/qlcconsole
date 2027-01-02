/*
  Q Light Controller
  inputoutputmanager.cpp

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

#include "showlevel.h"
#include "editkeys.h"
#include <QListWidgetItem>
#include <QListWidget>
#include <QMenu>
#include <QHeaderView>
#include <QStringList>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QTabWidget>
#include <QSignalBlocker>
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QToolBar>
#include "patchlock.h"
#include "showsettingsdialog.h"
#include <QToolButton>
#include <QAction>
#include <QTimer>
#include <QDebug>
#include <QLabel>
#include <QIcon>

#include "inputoutputpatcheditor.h"
#include "showcontrolsyncpage.h"
#include "controlsurfacespanel.h"
#include "universeitemwidget.h"
#include "connectionstree.h"
#include "inputoutputmanager.h"
#include "editkeys.h"
#include "rigowner.h"
#include "universe.h"
#include "apputil.h"
#include "inputoutputmap.h"
#include "patchundo.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "doc.h"

#define KColumnUniverse     0
#define KColumnInput        1
#define KColumnOutput       2
#define KColumnFeedback     3
#define KColumnProfile      4
#define KColumnInputNum     5
#define KColumnOutputNum    6

#define SETTINGS_SPLITTER "inputmanager/splitter"

InputOutputManager* InputOutputManager::s_instance = NULL;

InputOutputManager::InputOutputManager(QWidget* parent, Doc* doc)
    : QWidget(parent)
    , m_doc(doc)
    , m_ioTabs(NULL)
    , m_undoPatchAction(NULL)
    , m_showControlPage(NULL)
    , m_toolbar(NULL)
    , m_addUniverseAction(NULL)
    , m_deleteUniverseAction(NULL)
    , m_uniNameEdit(NULL)
    , m_uniPassthroughCheck(NULL)
    , m_rescanAction(NULL)
    , m_editor(NULL)
    , m_editorUniverse(UINT_MAX)
{
    Q_ASSERT(s_instance == NULL);
    s_instance = this;

    Q_ASSERT(doc != NULL);

    m_ioMap = doc->inputOutputMap();

    /* Create a new layout for this widget */
    new QVBoxLayout(this);
    layout()->setContentsMargins(0, 0, 0, 0);
    layout()->setSpacing(0);

    // Two pages: Devices (the wiring, or By universe with the patch as
    // columns; edited through the connection window), and the classic
    // per-universe "Universes" editor (list + patch editor, QLC+'s own
    // Inputs/Outputs page; was "Detailed"). The Overview grid that sat
    // between them was folded into By universe (board Q153).
    m_ioTabs = new QTabWidget(this);
    layout()->addWidget(m_ioTabs);

    /* Devices first: it answers "what is out there and is it reachable", which
       is what you want before patching anything. Also a full editing surface
       in its own right -- double-click a universe for its connection, or
       right-click a row to
       rename/patch/unpatch/retarget/delete that universe, or right-click
       empty space to add a new one (ConnectionsTree::slotContextMenu()). */
    m_devicesTree = new ConnectionsTree(m_doc, this);
    m_ioTabs->addTab(m_devicesTree, tr("Devices"));

    QWidget *detailed = new QWidget(this);
    QVBoxLayout *detailedLay = new QVBoxLayout(detailed);
    detailedLay->setContentsMargins(0, 0, 0, 0);
    m_splitter = new QSplitter(Qt::Horizontal, detailed);
    detailedLay->addWidget(m_splitter);
    detailed->setObjectName(QStringLiteral("ioUniversesPage"));
    m_ioTabs->addTab(detailed, tr("Universes"));

    /* Everything outside that controls or clocks the show -- OSC and MSC
       cue commands, MIDI timecode -- as rows in Devices, next to the inputs
       they arrive on; picking one shows its settings on the right (Q84:
       one place, no tab of its own). Patch a MIDI input goes back to the
       wiring, where inputs are patched. */
    m_showControlPage = new ShowControlSyncPage(m_doc, this);
    m_devicesTree->setShowControlPanel(m_showControlPage);
    m_devicesTree->setShowControlRows(m_showControlPage->summary());
    connect(m_showControlPage, &ShowControlSyncPage::summaryChanged, this, [this]() {
        m_devicesTree->setShowControlRows(m_showControlPage->summary());
    });
    connect(m_devicesTree, &ConnectionsTree::showControlRowSelected,
            m_showControlPage, &ShowControlSyncPage::showSection);
    connect(m_showControlPage, &ShowControlSyncPage::sectionRequested, this, [this](const QString &key) {
        m_ioTabs->setCurrentWidget(m_devicesTree);
        m_devicesTree->selectShowControlRow(key);
    });
    connect(m_showControlPage, &ShowControlSyncPage::virtualConsoleRequested,
            this, &InputOutputManager::virtualConsoleRequested);
    connect(m_showControlPage, &ShowControlSyncPage::settingsRequested,
            this, &InputOutputManager::settingsRequested);
    connect(m_showControlPage, &ShowControlSyncPage::patchFeedbackRequested, this, [this](quint32 universe) {
        m_ioTabs->setCurrentWidget(m_devicesTree);
        m_devicesTree->clearShowControlSelection();
        m_devicesTree->showFeedbackNeeded(universe);
    });
    connect(m_devicesTree, &ConnectionsTree::surfaceBoardPicked, this, [this](quint32 universe) {
        m_showControlPage->surfaces()->setBoard(universe);
    });
    connect(m_showControlPage, &ShowControlSyncPage::patchMidiInputRequested, this, [this]() {
        m_ioTabs->setCurrentWidget(m_devicesTree);
        m_devicesTree->clearShowControlSelection();
    });

    /* Parented to the Detailed page, not to the manager. Both actions live on
       the Detailed toolbar, but as children of InputOutputManager with the
       default WindowShortcut context they fired while ANY of the three tabs
       was on screen -- so Ctrl+D on the Devices tab deleted the last universe
       with no visible control having been touched, and no undo. Scoping them
       to the widget that owns the buttons makes the shortcut mean what the
       toolbar it belongs to says it means. */
    m_addUniverseAction = new QAction(QIcon(":/edit_add.png"),
                                   tr("Add U&niverse"), detailed);
    m_addUniverseAction->setObjectName(QStringLiteral("uniAddUniverse"));
    // Shown beside it; the key itself is the app's ⌘N (App::newThing()),
    // which adds a universe anywhere in Connections.
    m_addUniverseAction->setShortcut(QKeySequence("CTRL+N"));
    m_addUniverseAction->setShortcutContext(Qt::WidgetShortcut);
    m_addUniverseAction->setToolTip(tr("Add a universe (%1)")
        .arg(m_addUniverseAction->shortcut().toString(QKeySequence::NativeText)));
    detailed->addAction(m_addUniverseAction);
    connect(m_addUniverseAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddUniverse()));

    m_deleteUniverseAction = new QAction(QIcon(":/edit_remove.png"),
                                   tr("&Delete Universe"), detailed);
    m_deleteUniverseAction->setObjectName(QStringLiteral("uniDeleteUniverse"));
    /* No shortcut of its own: Delete / Backspace in the universe list (the
       same key as every other list's remove, EditKeys below). Cmd/Ctrl+D is
       Duplicate everywhere, and a universe is not duplicated (decided: a
       copy would need the same plugin lines, which only one universe can
       hold -- so the key does nothing here; can change). */
    m_deleteUniverseAction->setToolTip(tr("Delete Universe (Delete)"));
    detailed->addAction(m_deleteUniverseAction);
    connect(m_deleteUniverseAction, SIGNAL(triggered(bool)),
            this, SLOT(slotDeleteUniverse()));

    /* Ctrl+Z, scoped to the Connections area rather than the window.
       A global Ctrl+Z would promise general undo and deliver patch undo, which
       is the objection to offering it at all. Scoped here it promises exactly
       what it does: inside these pages there is nothing to undo BUT
       patches, so within this context the shortcut means the whole of undo.
       Same reasoning that moved Ctrl+N/Ctrl+D onto the Detailed page -- a
       shortcut should mean what the surface it fires on says it means.

       One action, shared: the Devices button routes through this
       too, so the confirmation text and what gets refreshed afterwards cannot
       drift apart between tabs. */
    m_undoPatchAction = new QAction(QIcon(":/back.png"),
                                    tr("&Undo Patch Change"), this);
    m_undoPatchAction->setObjectName(QStringLiteral("uniUndoPatch"));
    m_undoPatchAction->setShortcut(QKeySequence::Undo);
    m_undoPatchAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    m_undoPatchAction->setEnabled(false);
    addAction(m_undoPatchAction);
    connect(m_undoPatchAction, SIGNAL(triggered(bool)), this, SLOT(slotUndoPatch()));

    if (m_ioMap != NULL && m_ioMap->patchUndo() != NULL)
    {
        connect(m_ioMap->patchUndo(), SIGNAL(changed()),
                this, SLOT(slotUndoAvailabilityChanged()));
    }

    QWidget* ucontainer = new QWidget(this);
    m_splitter->addWidget(ucontainer);
    ucontainer->setLayout(new QVBoxLayout);
    ucontainer->layout()->setContentsMargins(0, 0, 0, 0);

    // Add a toolbar to the dock area
    m_toolbar = new QToolBar("Input Output Manager", this);
    m_toolbar->setFloatable(false);
    m_toolbar->setMovable(false);
    // Matches the app-wide 20x20 toolbar convention (was the outlier at
    // 32x32 — see fixturemanager.cpp's initToolBar for the full reasoning).
    m_toolbar->setIconSize(QSize(20, 20));
    m_toolbar->addAction(m_addUniverseAction);
    m_toolbar->addAction(m_deleteUniverseAction);
    m_toolbar->addSeparator();
    /* Detailed can change patches too, and had no visible undo at all. */
    m_toolbar->addAction(m_undoPatchAction);
    m_toolbar->addSeparator();

    QLabel *uniLabel = new QLabel(tr("Universe name:"));
    m_uniNameEdit = new QLineEdit(this);
    m_uniNameEdit->setObjectName(QStringLiteral("uniName"));
    QFont font = QApplication::font();
    //font.setBold(true);
    font.setPixelSize(18);
    uniLabel->setFont(font);
    m_uniNameEdit->setFont(font);
    m_toolbar->addWidget(uniLabel);
    m_toolbar->addWidget(m_uniNameEdit);

    m_uniPassthroughCheck = new QCheckBox(tr("Passthrough"), this);
    m_uniPassthroughCheck->setObjectName(QStringLiteral("uniPassthrough"));
    m_uniPassthroughCheck->setLayoutDirection(Qt::RightToLeft);
    m_uniPassthroughCheck->setFont(font);
    m_toolbar->addWidget(m_uniPassthroughCheck);

    /* The universe's slot in the show (board Q138, docs/design/VENUES.md): Tour, or
       House -- a venue fills it with its house rig. */
    QLabel *slotLabel = new QLabel(tr("  Slot:"));
    slotLabel->setFont(font);
    m_toolbar->addWidget(slotLabel);
    m_uniSlotCombo = new QComboBox(this);
    m_uniSlotCombo->setObjectName(QStringLiteral("uniSlotOwner"));
    m_uniSlotCombo->addItem(RigOwner::displayName(RigOwner::Tour), int(RigOwner::Tour));
    m_uniSlotCombo->addItem(RigOwner::displayName(RigOwner::House), int(RigOwner::House));
    m_uniSlotCombo->setToolTip(tr("Which kind of fixture the show means to put in this universe: the tour "
                                  "package, or a venue's house rig. The clash check lists a fixture in the "
                                  "other kind's slot. With a venue applied, an output changed here is "
                                  "that venue's (its file), and the show keeps its own."));
    m_toolbar->addWidget(m_uniSlotCombo);
    connect(m_uniSlotCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        const quint32 uniIdx = currentUniverse();
        if (uniIdx == InputOutputMap::invalidUniverse())
            return;
        const RigOwner::Owner o = RigOwner::Owner(m_uniSlotCombo->currentData().toInt());
        if (m_ioMap->universeSlotOwner(uniIdx) == o)
            return;
        m_ioMap->setUniverseSlotOwner(uniIdx, o);
        m_doc->setModified();
    });

    m_splitter->widget(0)->layout()->addWidget(m_toolbar);

    /* The Slot is also set in Devices' universe pane: back here, show what it set. */
    connect(m_ioTabs, &QTabWidget::currentChanged, this, [this](int) {
        const quint32 uniIdx = currentUniverse();
        if (uniIdx == InputOutputMap::invalidUniverse() || m_ioMap == NULL)
            return;
        const QSignalBlocker block(m_uniSlotCombo);
        m_uniSlotCombo->setCurrentIndex(
            qMax(0, m_uniSlotCombo->findData(int(m_ioMap->universeSlotOwner(int(uniIdx))))));
    });

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();

    connect(m_uniNameEdit, SIGNAL(textChanged(QString)),
            this, SLOT(slotUniverseNameChanged(QString)));

    connect(m_uniPassthroughCheck, SIGNAL(toggled(bool)),
            this, SLOT(slotPassthroughChanged(bool)));

    // Onboarding hint — this is the first tab a brand-new workspace opens
    // on (Connections comes before Fixtures in the tab order, since it's
    // the precondition for everything after it), but unlike Fixture
    // Manager and the Show timeline, it had no empty-state hint of its own.
    // A fresh Doc always has 4 default universes (Doc::Doc's default arg),
    // so "universe count == 0" never happens here — the real "brand new"
    // signal is that none of them are patched to anything yet.
    m_onboardingHint = new QLabel(this);
    m_onboardingHint->setWordWrap(true);
    m_onboardingHint->setText(tr(
        "<P>Nothing patched yet. Select a universe below, then pick an "
        "input/output plugin for it in the panel on the right (ArtNet, "
        "sACN, USB DMX, MIDI, …) — that's the first step before fixtures "
        "or looks can do anything.</P>"));
    m_onboardingHint->hide();
    m_splitter->widget(0)->layout()->addWidget(m_onboardingHint);

    /* Universes list */
    m_list = new QListWidget(this);
    m_list->setItemDelegate(new UniverseItemWidget(m_list));
    // Right-click Add/Delete Universe — this list previously only offered
    // them via the toolbar + Ctrl+N/Ctrl+D, unlike every other manager tab
    // in the app (Fixture Manager, Devices tab here too) which all support
    // right-click CRUD. Reuses the existing toolbar actions directly rather
    // than duplicating their logic.
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QListWidget::customContextMenuRequested,
            this, &InputOutputManager::slotUniverseListContextMenu);
    m_splitter->widget(0)->layout()->addWidget(m_list);
    {
        EditKeys::Verbs keys;
        keys.hasSelection = [this]() { return m_deleteUniverseAction->isEnabled(); };
        keys.remove = [this]() { slotDeleteUniverse(); };
        EditKeys::install(m_list, keys);
    }

    /* Rescan button — below the universe list so it's always visible */
    {
        QPushButton *rescanBtn = new QPushButton(
            QIcon(":/refresh.png"), tr("Rescan Connections"), this);
        rescanBtn->setToolTip(tr("Re-enumerate input/output devices "
                                 "(use after plugging in a controller)"));
        rescanBtn->setObjectName(QStringLiteral("uniRescan"));
        rescanBtn->setProperty("patchLockKeepDesign", true);
        connect(rescanBtn, SIGNAL(clicked()), this, SLOT(slotRescanPlugins()));
        m_splitter->widget(0)->layout()->addWidget(rescanBtn);
    }

    /* Live input-activity readout — shows the most recent input event
       (universe, channel, value) so incoming traffic can be verified per
       channel when troubleshooting a controller that isn't auto-detecting. */
    m_inputActivityLabel = new QLabel(tr("Input monitor: waiting for input…"), this);
    m_inputActivityLabel->setToolTip(
        tr("The last input value received on any patched input universe. "
           "For MIDI, 'channel' is the QLC input channel "
           "(Notes 128-255, Control Changes 0-127)."));
    m_inputActivityLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    {
        QFont mfont = m_inputActivityLabel->font();
        mfont.setStyleHint(QFont::Monospace);
        m_inputActivityLabel->setFont(mfont);
    }
    m_inputActivityLabel->setStyleSheet("color: gray;");
    m_splitter->widget(0)->layout()->addWidget(m_inputActivityLabel);

    QWidget* gcontainer = new QWidget(this);
    m_splitter->addWidget(gcontainer);
    gcontainer->setLayout(new QVBoxLayout);
    gcontainer->layout()->setContentsMargins(0, 0, 0, 0);

    connect(m_list, SIGNAL(currentItemChanged(QListWidgetItem*,QListWidgetItem*)),
            this, SLOT(slotCurrentItemChanged()));

    /* Timer that clears the input data icon after a while */
    m_icon = QIcon(":/input.png");
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, SIGNAL(timeout()), this, SLOT(slotTimerTimeout()));

    /* Listen to input map's input data signals */
    connect(m_ioMap, SIGNAL(inputValueChanged(quint32,quint32,uchar)),
            this, SLOT(slotInputValueChanged(quint32,quint32,uchar)));

    /* Listen to plugin configuration changes */
    connect(m_ioMap, SIGNAL(pluginConfigurationChanged(const QString&, bool)),
            this, SLOT(updateList()));
    connect(m_ioMap, SIGNAL(offlinePatchesChanged()), this, SLOT(updateList()));
    connect(m_ioMap, SIGNAL(transmitGateChanged()), this, SLOT(updateList()));

    connect(m_ioMap, SIGNAL(universeAdded(quint32)),
            this, SLOT(slotUniverseAdded(quint32)));
    connect(m_ioMap, SIGNAL(universeRemoved(quint32)), this, SLOT(syncRows()));
    connect(m_doc, SIGNAL(cleared()), this, SLOT(syncRows()));
    connect(m_doc, SIGNAL(loaded()), this, SLOT(slotDocLoaded()));

    updateList();
    m_list->setCurrentItem(m_list->item(0));

    QSettings settings;
    QVariant var = settings.value(SETTINGS_SPLITTER);
    if (var.isValid() == true)
        m_splitter->restoreState(var.toByteArray());

    // Operate: the patch is locked (bar, greyed controls); gone in Design.
    PatchLock *lock = PatchLock::attach(this, m_doc);
    // Lock, beside the page's own tabs: it holds for all of them.
    QToolButton *lockButton = new QToolButton(m_ioTabs);
    lockButton->setObjectName(QStringLiteral("connLock"));
    lockButton->setDefaultAction(lock->lockAction());
    lockButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    lockButton->setAutoRaise(true);
    m_ioTabs->setCornerWidget(lockButton);
    lockButton->setVisible(lock->lockAction()->isVisible());
    connect(lock->lockAction(), &QAction::changed, lockButton, [lockButton]() {
        lockButton->setVisible(lockButton->defaultAction()->isVisible());
    });
    connect(lock, &PatchLock::showLockChanged, this, [this, lock]() {
        if (lock->isLocked())
            return;
        // Unlocked: what may have changed meanwhile (a board patched itself).
        slotUndoAvailabilityChanged();
        const int row = m_list->currentRow();
        m_deleteUniverseAction->setEnabled(row >= 0 && quint32(row + 1) == m_ioMap->universesCount());
    });

    connect(ShowLevel::instance(), &ShowLevel::changed, this, &InputOutputManager::syncUniversesPage);
    syncUniversesPage();
}

void InputOutputManager::syncUniversesPage()
{
    /* QLC+'s universe editor: at Advanced, and in Classic QLC+. Everything on
       it is in Devices too, in this app's own words (the owner's pick,
       2026-12-30; WORKSPACE_LEVELS.md §2, Connections). */
    QWidget *page = m_ioTabs->findChild<QWidget *>(QStringLiteral("ioUniversesPage"));
    const int at = m_ioTabs->indexOf(page);
    if (at < 0)
        return;
    const QString key = QStringLiteral("connections.universes");
    const bool show = ShowLevel::shown(key);
    if (!show && m_ioTabs->currentWidget() == page)
        m_ioTabs->setCurrentWidget(m_devicesTree);
    m_ioTabs->setTabVisible(at, show);
    m_ioTabs->setTabToolTip(m_ioTabs->indexOf(m_devicesTree), show ? QString() : ShowLevel::whyHidden(key));
}

InputOutputManager::~InputOutputManager()
{
    QSettings settings;
    settings.setValue(SETTINGS_SPLITTER, m_splitter->saveState());

    s_instance = NULL;
}

InputOutputManager* InputOutputManager::instance()
{
    return s_instance;
}

void InputOutputManager::showShowControlPage()
{
    m_ioTabs->setCurrentWidget(m_devicesTree);
    m_devicesTree->selectShowControlRow(QString());
}

void InputOutputManager::showShowControlSection(const QString &key)
{
    m_ioTabs->setCurrentWidget(m_devicesTree);
    m_devicesTree->selectShowControlRow(key);
}

void InputOutputManager::setUpSurface(const QString &key, ControlSurfacesPanel *from)
{
    static const QStringList here = { QStringLiteral("web"), QStringLiteral("pmj"), QStringLiteral("pads"),
                                      QStringLiteral("devices") };
    if (here.contains(key))
        emit connectionsRequested();
    m_showControlPage->setUpSurface(key, from);
}

void InputOutputManager::patchFeedback(quint32 universe)
{
    emit connectionsRequested();
    m_ioTabs->setCurrentWidget(m_devicesTree);
    m_devicesTree->clearShowControlSelection();
    m_devicesTree->showFeedbackNeeded(universe);
}

void InputOutputManager::patchInput(quint32 universe)
{
    emit connectionsRequested();
    m_ioTabs->setCurrentWidget(m_devicesTree);
    m_devicesTree->clearShowControlSelection();
    m_devicesTree->showInputNeeded(universe);
}

void InputOutputManager::setShowControlListener(ShowControlListener *listener)
{
    m_showControlPage->setListener(listener);
}

void InputOutputManager::setLiveInputListener(LiveInputListener *listener)
{
    m_showControlPage->setLiveInputListener(listener);
}

void InputOutputManager::showSyncSection(const QString &key)
{
    m_ioTabs->setCurrentWidget(m_devicesTree);
    m_devicesTree->selectShowControlRow(key);
}

void InputOutputManager::applyToolbarLabelMode()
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

/*****************************************************************************
 * Tree widget
 *****************************************************************************/

void InputOutputManager::updateList()
{
    m_list->blockSignals(true);
    m_list->clear();
    bool anyPatched = false;
    for (quint32 uni = 0; uni < m_ioMap->universesCount(); uni++)
    {
        updateItem(new QListWidgetItem(m_list), uni);
        if (m_ioMap->inputPatch(uni) != NULL || m_ioMap->outputPatch(uni) != NULL)
            anyPatched = true;
    }
    m_list->blockSignals(false);
    m_onboardingHint->setVisible(!anyPatched);

    if (m_ioMap->universesCount() == 0)
    {
        if (m_editor != NULL)
        {
            m_splitter->widget(1)->layout()->removeWidget(m_editor);
            m_editor->deleteLater();
            m_editor = NULL;
        }
        m_deleteUniverseAction->setEnabled(false);
        m_uniNameEdit->setText("");
        m_uniNameEdit->setEnabled(false);
    }
    else
    {
        m_list->setCurrentItem(m_list->item(0));
        m_uniNameEdit->setEnabled(true);
        m_uniNameEdit->setText(m_ioMap->getUniverseNameByIndex(0));
        m_uniPassthroughCheck->setChecked(m_ioMap->getUniversePassthrough(0));
        m_uniSlotCombo->setCurrentIndex(qMax(0, m_uniSlotCombo->findData(int(m_ioMap->universeSlotOwner(0)))));
    }
}

void InputOutputManager::updateItem(QListWidgetItem* item, quint32 universe)
{
    Q_ASSERT(item != NULL);

    InputPatch* ip = m_ioMap->inputPatch(universe);
    OutputPatch* op = m_ioMap->outputPatch(universe);
    OutputPatch* fp = m_ioMap->feedbackPatch(universe);

    QString uniName = m_ioMap->getUniverseNameByIndex(universe);
    if (uniName.isEmpty())
    {
        QString defUniName = tr("Universe %1").arg(universe + 1);
        m_ioMap->setUniverseName(universe, defUniName);
        item->setData(Qt::DisplayRole, defUniName);
    }
    else
        item->setData(Qt::DisplayRole, uniName);
    item->setSizeHint(QSize(m_list->width(), 50));
    item->setData(Qt::UserRole, universe);
    /* A patch kept offline (its interface/network is not present here) is
       shown as such, never as unpatched: it reconnects by itself. */
    QString offlineIn, offlineFb;
    const QList<Universe *> unis = m_ioMap->universes();
    if (Universe *uni = (universe < quint32(unis.count())) ? unis.at(universe) : NULL)
    {
        foreach (const Universe::OfflinePatch &p, uni->offlinePatches())
        {
            const QString what = tr("%1 — not present").arg(p.uid.isEmpty() ? p.plugin : p.uid);
            if (p.tag == Universe::InputPatchTag)
                offlineIn = what;
            else if (p.tag == Universe::FeedbackPatchTag)
                offlineFb = what;
        }
    }

    if (ip != NULL)
    {
        item->setData(Qt::UserRole + 1, ip->inputName());
        item->setData(Qt::UserRole + 2, ip->profileName());
    }
    else
    {
        item->setData(Qt::UserRole + 1, offlineIn.isEmpty() ? KInputNone : offlineIn);
        item->setData(Qt::UserRole + 2, KInputNone);
    }
    if (op != NULL)
        item->setData(Qt::UserRole + 3, op->isPending()
                      ? tr("%1 — not present").arg(op->outputName()) : op->outputName());
    else
        item->setData(Qt::UserRole + 3, KOutputNone);
    if (fp != NULL)
        item->setData(Qt::UserRole + 4, fp->outputName());
    else
        item->setData(Qt::UserRole + 4, offlineFb.isEmpty() ? KOutputNone : offlineFb);
}

void InputOutputManager::slotInputValueChanged(quint32 universe, quint32 channel, uchar value)
{
    // If the manager is not visible, don't even waste CPU
    if (isVisible() == false)
        return;

    QListWidgetItem *item = m_list->item(universe);
    if (item == NULL)
        return;

    /* Show an icon on a universe row that received input data */
    item->setData(Qt::DecorationRole, m_icon);

    /* Live readout: which universe/channel/value just arrived. This confirms
       traffic reaches QLC per channel (e.g. a MIDI controller on channel 9). */
    const QString uniName = item->data(Qt::DisplayRole).toString();
    m_inputActivityLabel->setStyleSheet("color: palette(text);");
    m_inputActivityLabel->setText(tr("Input monitor — %1: channel %2 = %3")
                                  .arg(uniName)
                                  .arg(channel)
                                  .arg(value));

    /* Restart the timer */
    m_timer->start(300);
}

void InputOutputManager::slotTimerTimeout()
{
    for (int i = 0; i < m_list->count(); i++)
    {
        QListWidgetItem *item = m_list->item(i);
        item->setData(Qt::DecorationRole, QIcon());
    }

    /* Grey the readout to show input has gone idle, but keep the last value
       visible — it's the most useful thing when a controller stops sending. */
    m_inputActivityLabel->setStyleSheet("color: gray;");
}

void InputOutputManager::slotUniverseListContextMenu(const QPoint &pos)
{
    // Right-clicking a specific row selects it first, so Delete Universe's
    // enabled state (only the LAST universe can be deleted — the universe
    // id == array index invariant) reflects whatever was actually
    // right-clicked, not whatever happened to be selected before.
    QListWidgetItem *item = m_list->itemAt(pos);
    if (item != NULL)
        m_list->setCurrentItem(item);

    QMenu menu(this);
    menu.addAction(m_addUniverseAction);
    menu.addAction(m_deleteUniverseAction);
    menu.exec(m_list->mapToGlobal(pos));
}

void InputOutputManager::slotCurrentItemChanged()
{
    QListWidgetItem* item = m_list->currentItem();
    if (item == NULL)
    {
        if (m_ioMap->universesCount() == 0)
            return;

        m_list->setCurrentItem(m_list->item(0));
        item = m_list->currentItem();
    }
    if (item == NULL)
        return;

    quint32 universe = item->data(Qt::UserRole).toInt();
    if (m_editorUniverse == universe)
        return;
    // Another show being opened: a row of the last one, on its way out
    if (universe >= m_ioMap->universesCount())
        return;

    if ((universe + 1) != m_ioMap->universesCount())
        m_deleteUniverseAction->setEnabled(false);
    else
        m_deleteUniverseAction->setEnabled(true);

    if (m_editor != NULL)
    {
        m_splitter->widget(1)->layout()->removeWidget(m_editor);
        m_editor->deleteLater();
        m_editor = NULL;
    }


    m_editor = new InputOutputPatchEditor(this, universe, m_ioMap, m_doc);
    m_editorUniverse = universe;
    m_splitter->widget(1)->layout()->addWidget(m_editor);
    connect(m_editor, SIGNAL(mappingChanged()), this, SLOT(slotMappingChanged()));
    connect(m_editor, SIGNAL(audioInputDeviceChanged()), this, SLOT(slotAudioInputChanged()));
    m_editor->show();
    const int uniIdx = int(universe);
    m_uniNameEdit->setText(m_ioMap->getUniverseNameByIndex(uniIdx));
    m_uniPassthroughCheck->setChecked(m_ioMap->getUniversePassthrough(uniIdx));
    m_uniSlotCombo->setCurrentIndex(qMax(0, m_uniSlotCombo->findData(int(m_ioMap->universeSlotOwner(uniIdx)))));
}

void InputOutputManager::slotMappingChanged()
{
    QListWidgetItem* item = m_list->currentItem();
    if (item != NULL)
    {
        uint universe = item->data(Qt::UserRole).toInt();
        updateItem(item, universe);
        m_doc->inputOutputMap()->saveDefaults();
    }
    // A universe given an output (or losing one) changes the footer.
    AppUtil::updateFixtureReadiness(m_doc);
}

void InputOutputManager::showStartPage(bool classic)
{
    syncUniversesPage();
    if (classic)
    {
        if (QWidget *w = m_ioTabs->findChild<QWidget *>(QStringLiteral("ioUniversesPage")))
            m_ioTabs->setCurrentWidget(w);
    }
    else
        m_ioTabs->setCurrentWidget(m_devicesTree);
}

void InputOutputManager::selectUniverse(quint32 universe)
{
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toUInt() == universe)
        {
            m_list->setCurrentRow(i);
            m_list->scrollToItem(m_list->item(i));
            return;
        }
}

void InputOutputManager::slotAudioInputChanged()
{
    m_doc->restartAudioCapture();
}

void InputOutputManager::slotUndoAvailabilityChanged()
{
    if (m_undoPatchAction == NULL || m_ioMap == NULL
            || m_ioMap->patchUndo() == NULL)
        return;

    PatchUndo *pu = m_ioMap->patchUndo();
    m_undoPatchAction->setEnabled(pu->canUndo());
    m_undoPatchAction->setToolTip(pu->canUndo()
        ? tr("Put back: %1").arg(pu->summary())
        : tr("Nothing to undo. Covers patch and universe changes in these "
             "tabs — not fixtures or functions."));
}

void InputOutputManager::slotUndoPatch()
{
    if (m_ioMap == NULL || m_ioMap->patchUndo() == NULL)
        return;

    PatchUndo *pu = m_ioMap->patchUndo();
    if (pu->canUndo() == false)
        return;
    // Edit ▸ Undo comes straight here, past the page's greyed controls.
    if (!ShowSettingsDialog::confirmPatchUnlock(m_doc, this, tr("Undo patch change")))
        return;

    /* Confirmed even though the shortcut is reflexive -- BECAUSE it is.
       Re-patching closes and reopens plugin lines, so output stops briefly on
       the universes involved: nothing at the bench, something during a show,
       and a stray Ctrl+Z should not be able to cause it silently. */
    if (QMessageBox::question(this, tr("Undo patch change"),
            tr("Put back: %1?\n\nRe-patching briefly interrupts output on the "
               "universes involved.").arg(pu->summary()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
            != QMessageBox::Yes)
        return;

    pu->undo();
    m_doc->setModified();

    /* Every surface, not just the visible one: the others are still holding
       rows describing the patch as it was a moment ago. */
    if (m_devicesTree != NULL)
        m_devicesTree->refresh();
    updateList();
}

void InputOutputManager::slotAddUniverse()
{
    if (m_ioMap != NULL && m_ioMap->patchUndo() != NULL)
        m_ioMap->patchUndo()->captureUniverses(tr("add a universe"));

    m_ioMap->addUniverse();
    m_ioMap->startUniverses();
    m_doc->setModified();
}

void InputOutputManager::slotDeleteUniverse()
{
    if (m_ioMap != NULL && m_ioMap->patchUndo() != NULL)
        m_ioMap->patchUndo()->captureUniverses(tr("delete a universe"));

    const quint32 current = currentUniverse();
    if (current == InputOutputMap::invalidUniverse() || current + 1 != m_ioMap->universesCount())
        return;
    const int uniIdx = int(current);

    // Delete always asks first, as the other lists do; undo brings it back.
    if (QMessageBox::question(
                this, tr("Delete Universe"),
                tr("Delete %1? Undo Patch Change brings it back.").arg(m_ioMap->getUniverseNameByIndex(uniIdx)),
                QMessageBox::Yes, QMessageBox::No) == QMessageBox::No)
    {
        return;
    }

    // Check if the universe is patched
    if (m_ioMap->isUniversePatched(uniIdx) == true)
    {
        // Ask for user's confirmation
        if (QMessageBox::question(
                    this, tr("Delete Universe"),
                    tr("The universe you are trying to delete is patched. Are you sure you want to delete it?"),
                    QMessageBox::Yes, QMessageBox::No) == QMessageBox::No)
        {
            return;
        }
    }

    // Check if there are fixtures using this universe
    quint32 uniID = m_ioMap->getUniverseID(uniIdx);
    if (uniID == m_ioMap->invalidUniverse())
        return;

    foreach (Fixture *fx, m_doc->fixtures())
    {
        // Deleting a universe must not sweep up inventory fixtures: their
        // universe is a placeholder, they were never in it.
        if (fx->isPatched() && fx->universe() == uniID)
        {
            // Ask for user's confirmation
            if (QMessageBox::question(
                        this, tr("Delete Universe"),
                        tr("There are some fixtures using the universe you are trying to delete. Are you sure you want to delete it?"),
                        QMessageBox::Yes, QMessageBox::No) == QMessageBox::No)
            {
                return;
            }
            break;
        }
    }

    m_ioMap->removeUniverse(uniIdx);
    m_doc->setModified();
    updateList();
}

void InputOutputManager::slotRescanPlugins()
{
    for (QLCIOPlugin *plugin : m_doc->ioPluginCache()->plugins())
        plugin->rescan();
    updateList();
}

void InputOutputManager::slotUniverseNameChanged(QString name)
{
    QListWidgetItem *currItem = m_list->currentItem();
    const quint32 universe = currentUniverse();
    if (currItem == NULL || universe == InputOutputMap::invalidUniverse())
        return;

    const int uniIdx = int(universe);
    if (name.isEmpty())
        name = tr("Universe %1").arg(uniIdx + 1);
    m_ioMap->setUniverseName(uniIdx, name);
    currItem->setData(Qt::DisplayRole, name);
}

void InputOutputManager::slotUniverseAdded(quint32 universe)
{
    /* Its row, and any the map added before it to fill a gap (it says
       only the last). */
    syncRows();
    if (QListWidgetItem *item = m_list->item(int(universe)))
        updateItem(item, universe);
}

void InputOutputManager::syncRows()
{
    const int count = int(m_ioMap->universesCount());
    while (m_list->count() > count)
        delete m_list->takeItem(m_list->count() - 1);
    while (m_list->count() < count)
    {
        // Counted before the row is made: a compiler may do either first.
        const quint32 universe = quint32(m_list->count());
        updateItem(new QListWidgetItem(m_list), universe);
    }
}

void InputOutputManager::slotDocLoaded()
{
    // Rebuilt for the show just opened, editor included.
    m_editorUniverse = UINT_MAX;
    updateList();
}

quint32 InputOutputManager::currentUniverse() const
{
    const QListWidgetItem *item = m_list->currentItem();
    if (item == NULL)
        return InputOutputMap::invalidUniverse();
    bool ok = false;
    const quint32 universe = item->data(Qt::UserRole).toUInt(&ok);
    if (!ok || universe >= m_ioMap->universesCount())
        return InputOutputMap::invalidUniverse();
    return universe;
}

void InputOutputManager::slotPassthroughChanged(bool checked)
{
    const quint32 universe = currentUniverse();
    if (universe == InputOutputMap::invalidUniverse())
        return;

    m_ioMap->setUniversePassthrough(int(universe), checked);
    m_doc->inputOutputMap()->saveDefaults();
}

void InputOutputManager::showEvent(QShowEvent *ev)
{
    Q_UNUSED(ev);
    // force the recreation of the selected universe editor
    m_editorUniverse = UINT_MAX;
    updateList();
}

