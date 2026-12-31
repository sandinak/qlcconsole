/*
  Q Light Controller
  functionmanager.cpp

  Copyright (C) Heikki Junnila
  Copyright (C) Massimo Callegari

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

#include <QTreeWidgetItemIterator>
#include <QTreeWidgetItem>
#include <QInputDialog>
#include <QTreeWidget>
#include <QHeaderView>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QCheckBox>
#include <QSplitter>
#include <QtMath>
#include <QSettings>
#include <QToolBar>
#include <QToolButton>
#include <QMenuBar>
#include <QPixmap>
#include <QDebug>
#include <QMenu>
#include <QList>
#include <QIcon>
#include <QTimer>
#include <QApplication>

#include "mainbar.h"
#include "app.h"
#include "functionstreewidget.h"
#include "showtreecontroller.h"
#include "showtreeview.h"
#include "functionselection.h"
#include "collectioneditor.h"
#include "audioplugincache.h"
#include "sortmemory.h"
#include "functionmanager.h"
#include "paletteops.h"
#include "usedby.h"
#include "contextmenus.h"
#include "rgbmatrixeditor.h"
#include "functionwizard.h"
#include "palettemanager.h"
#include "paletteeditdialog.h"
#include "qlcpalette.h"
#include "chasereditor.h"
#include "scripteditor.h"
#include "sceneeditor.h"
#include "audioeditor.h"
#include "treefold.h"
#include "videoeditor.h"
#include "showeditor.h"
#include "collection.h"
#include "efxeditor.h"
#include "rgbmatrix.h"
#include "function.h"
#include "sequence.h"
#include "chaser.h"
#include "script.h"
#include "scene.h"
#include "audio.h"
#include "video.h"
#include "show.h"
#include "doc.h"
#include "efx.h"

#define COL_NAME 0
#define COL_PATH 1

#define SETTINGS_SPLITTER "functionmanager/splitter"
#define SETTINGS_SHOWTREE_FUNCTIONS "functionmanager/showShowTreeFunctions"

FunctionManager* FunctionManager::s_instance = NULL;

/*****************************************************************************
 * Initialization
 *****************************************************************************/

FunctionManager::FunctionManager(QWidget* parent, Doc* doc)
    : QWidget(parent)
    , m_doc(doc)
    , m_hsplitter(NULL)
    , m_vsplitter(NULL)
    , m_tree(NULL)
    , m_toolbar(NULL)
    , m_addButton(NULL)
    , m_addSceneAction(NULL)
    , m_addChaserAction(NULL)
    , m_addCollectionAction(NULL)
    , m_addEFXAction(NULL)
    , m_addRGBMatrixAction(NULL)
    , m_addScriptAction(NULL)
    , m_addAudioAction(NULL)
    , m_addVideoAction(NULL)
    , m_autostartAction(NULL)
    , m_wizardAction(NULL)
    , m_addFolderAction(NULL)
    , m_cloneAction(NULL)
    , m_deleteAction(NULL)
    , m_selectAllAction(NULL)
    , m_editor(NULL)
    , m_scene_editor(NULL)
    , m_lockedBanner(NULL)
    , m_editedFunctionId(Function::invalidId())
    , m_openOnSelect(false)
{
    Q_ASSERT(s_instance == NULL);
    s_instance = this;

    Q_ASSERT(doc != NULL);

    new QVBoxLayout(this);
    layout()->setContentsMargins(0, 0, 0, 0);
    layout()->setSpacing(0);

    initActions();
    initToolbar();
    initSplitterView();
    updateActionStatus();

    connect(m_doc, SIGNAL(modeChanged(Doc::Mode)), this, SLOT(slotModeChanged()));
    applyShowTreeFilter();
    m_tree->updateTree();

    // What the Show Tree makes is marked its own only after Doc has added
    // it: a bake lists it, or not, again (once per burst of edits).
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(0);
    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        if (isVisible())
            refreshTree();
    });
    connect(m_doc->showTree(), &ShowTreeController::changed, this, [this]() {
        if (m_tree->showTreeFunctions() != FunctionsTreeWidget::ShowTreeStock)
            m_refreshTimer->start();
    });

    connect(m_doc, SIGNAL(clearing()), this, SLOT(slotDocClearing()));
    /* The function in the editor deleted from anywhere (Build, the Show
       Tree, an undo): the editor goes with it. Doc says so before it
       deletes the function; the editor, cut off by its guard, is deleted
       later (it may be what asked for the deletion). */
    connect(m_doc, &Doc::functionRemoved, this, [this](quint32 id) {
        if (id != Function::invalidId() && id == m_editedFunctionId)
            deleteCurrentEditor();
    });
    connect(m_doc, SIGNAL(loading()), this, SLOT(slotDocLoading()));
    connect(m_doc, SIGNAL(loaded()), this, SLOT(slotDocLoaded()));
    connect(m_doc, SIGNAL(functionNameChanged(quint32)), this, SLOT(slotFunctionNameChanged(quint32)));
    connect(m_doc, SIGNAL(functionAdded(quint32)), this, SLOT(slotFunctionAdded(quint32)));
    connect(m_doc, SIGNAL(paletteAdded(quint32)), this, SLOT(slotPaletteAdded(quint32)));
    connect(m_doc, SIGNAL(paletteRemoved(quint32)), this, SLOT(slotPaletteRemoved(quint32)));

    /* A saved state that collapses a pane is put right when the editor
       opens (showEditorPane()); one that doesn't read, half and half. */
    QSettings settings;
    QVariant var = settings.value(SETTINGS_SPLITTER);
    if (var.isValid() == false || m_hsplitter->restoreState(var.toByteArray()) == false
        || m_hsplitter->orientation() != Qt::Horizontal)
    {
        m_hsplitter->setOrientation(Qt::Horizontal);
        m_hsplitter->setSizes(QList <int> () << int(this->width() / 2) << int(this->width() / 2));
    }
}

FunctionManager::~FunctionManager()
{
    QSettings settings;
    settings.setValue(SETTINGS_SPLITTER, m_hsplitter->saveState());

    FunctionManager::s_instance = NULL;
}

FunctionManager* FunctionManager::instance()
{
    return s_instance;
}

void FunctionManager::slotModeChanged()
{
    updateActionStatus();
}

void FunctionManager::slotDocClearing()
{
    deleteCurrentEditor(false); // Synchronous delete
    m_tree->clearTree();
}

void FunctionManager::slotDocLoading()
{
    disconnect(m_doc, SIGNAL(functionAdded(quint32)), this, SLOT(slotFunctionAdded(quint32)));
    disconnect(m_doc, SIGNAL(paletteAdded(quint32)), this, SLOT(slotPaletteAdded(quint32)));
}

void FunctionManager::slotDocLoaded()
{
    connect(m_doc, SIGNAL(functionAdded(quint32)), this, SLOT(slotFunctionAdded(quint32)));
    connect(m_doc, SIGNAL(paletteAdded(quint32)), this, SLOT(slotPaletteAdded(quint32)));

    m_tree->updateTree();
}

void FunctionManager::slotFunctionNameChanged(quint32 id)
{
    m_tree->functionNameChanged(id);
}

void FunctionManager::slotFunctionAdded(quint32 id)
{
    m_tree->addFunction(id);
}

void FunctionManager::slotPaletteAdded(quint32 id)
{
    m_tree->addPalette(id);
}

void FunctionManager::slotPaletteRemoved(quint32 id)
{
    Q_UNUSED(id)
    // Palette IDs and item lookups are cheap; a full refresh keeps folder
    // bookkeeping (m_foldersMap) consistent without special-casing.
    m_tree->updateTree();
}

void FunctionManager::showEvent(QShowEvent* ev)
{
    qDebug() << Q_FUNC_INFO;
    // Pick up folder moves made elsewhere (the Programming tab files functions
    // into folders by drag).
    refreshTree();
    emit functionManagerActive(true);
    QWidget::showEvent(ev);
}

void FunctionManager::refreshTree()
{
    // Rebuild quietly and keep the selection, so the open editor isn't torn
    // down.
    if (m_tree != NULL)
    {
        QList<quint32> selected;
        foreach (QTreeWidgetItem *item, m_tree->selectedItems())
            selected << m_tree->itemFunctionId(item);
        m_tree->updateTree();
        const bool wasBlocked = m_tree->blockSignals(true);
        foreach (quint32 fid, selected)
        {
            Function *f = m_doc->function(fid);
            QTreeWidgetItem *item = (f != NULL) ? m_tree->functionItem(f) : NULL;
            if (item != NULL)
            {
                item->setSelected(true);
                m_tree->scrollToItem(item);
            }
        }
        m_tree->blockSignals(wasBlocked);
    }
}

void FunctionManager::hideEvent(QHideEvent* ev)
{
    qDebug() << Q_FUNC_INFO;
    emit functionManagerActive(false);
    QWidget::hideEvent(ev);
}

/*****************************************************************************
 * Menu, toolbar and actions
 *****************************************************************************/

void FunctionManager::initActions()
{
    /* Manage actions */
    m_addSceneAction = new QAction(QIcon(":/scene.png"),
                                   tr("New &Scene"), this);
    m_addSceneAction->setObjectName(QStringLiteral("functionNewScene"));   // App's ⌘N too
    m_addSceneAction->setShortcut(QKeySequence("CTRL+1"));
    m_addSceneAction->setToolTip(tr(
        "Creates a new scene — rename it to follow this show's naming "
        "convention, e.g. SS-PP.II-Description (\"01-01.01-Warm Wash\")."));
    connect(m_addSceneAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddScene()));

    m_addChaserAction = new QAction(QIcon(":/chaser.png"),
                                    tr("New C&haser"), this);
    m_addChaserAction->setShortcut(QKeySequence("CTRL+2"));
    m_addChaserAction->setToolTip(tr(
        "Creates a new chaser — rename it to follow this show's naming "
        "convention, e.g. SS-PP.II-Description (\"01-01.01-Warm Wash\")."));
    connect(m_addChaserAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddChaser()));

    m_addSequenceAction = new QAction(QIcon(":/sequence.png"),
                                    tr("New Se&quence"), this);
    m_addSequenceAction->setShortcut(QKeySequence("CTRL+3"));
    connect(m_addSequenceAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddSequence()));

    m_addEFXAction = new QAction(QIcon(":/efx.png"),
                                 tr("New E&FX"), this);
    m_addEFXAction->setShortcut(QKeySequence("CTRL+4"));
    connect(m_addEFXAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddEFX()));

    m_addCollectionAction = new QAction(QIcon(":/collection.png"),
                                        tr("New C&ollection"), this);
    m_addCollectionAction->setShortcut(QKeySequence("CTRL+5"));
    connect(m_addCollectionAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddCollection()));

    m_addRGBMatrixAction = new QAction(QIcon(":/rgbmatrix.png"),
                                 tr("New &RGB Matrix"), this);
    m_addRGBMatrixAction->setShortcut(QKeySequence("CTRL+6"));
    connect(m_addRGBMatrixAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddRGBMatrix()));

    m_addScriptAction = new QAction(QIcon(":/script.png"),
                                 tr("New Scrip&t"), this);
    m_addScriptAction->setShortcut(QKeySequence("CTRL+7"));
    connect(m_addScriptAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddScript()));

    m_addAudioAction = new QAction(QIcon(":/audio.png"),
                                   tr("New Au&dio"), this);
    m_addAudioAction->setShortcut(QKeySequence("CTRL+8"));
    connect(m_addAudioAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddAudio()));

    m_addVideoAction = new QAction(QIcon(":/video.png"),
                                   tr("New Vid&eo"), this);
    m_addVideoAction->setShortcut(QKeySequence("CTRL+9"));
    connect(m_addVideoAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddVideo()));

    m_addFolderAction = new QAction(QIcon(":/folder.png"),
                                   tr("New Fo&lder"), this);
    m_addFolderAction->setShortcut(QKeySequence("CTRL+L"));
    connect(m_addFolderAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddFolder()));

    m_autostartAction = new QAction(QIcon(":/autostart.png"),
                                    tr("Select Startup Function"), this);
    connect(m_autostartAction, SIGNAL(triggered(bool)),
            this, SLOT(slotSelectAutostartFunction()));

    m_wizardAction = new QAction(QIcon(":/wizard.png"),
                                 tr("Function &Wizard…"), this);
    m_wizardAction->setShortcut(QKeySequence("CTRL+W"));
    connect(m_wizardAction, SIGNAL(triggered(bool)),
            this, SLOT(slotWizard()));

    // Palettes are not Functions (they don't live in the tree), so this
    // opens the standalone palette library rather than creating a tree
    // item — hence a distinct action, not a "New …" entry.
    m_paletteManagerAction = new QAction(QIcon(":/color.png"),
                                         tr("&Palettes…"), this);
    m_paletteManagerAction->setToolTip(tr(
        "Manage reusable palettes (color, dimmer, position, gobo, "
        "shutter) for dynamic group scenes"));
    connect(m_paletteManagerAction, SIGNAL(triggered(bool)),
            this, SLOT(slotPaletteManager()));

    m_showTreeFunctionsAction = new QAction(tr("Show the Show Tree's Own Functions"), this);
    m_showTreeFunctionsAction->setObjectName(QStringLiteral("fmShowTreeFunctions"));
    m_showTreeFunctionsAction->setCheckable(true);
    m_showTreeFunctionsAction->setChecked(showTreeFunctionsShown());
    m_showTreeFunctionsAction->setToolTip(tr(
        "List the scenes, collections and chasers the Show Tree makes for its "
        "cues (and the originals an import keeps). They are edited in the Show "
        "Tree; Classic QLC+ leaves them out unless this is on."));
    connect(m_showTreeFunctionsAction, &QAction::toggled,
            this, &FunctionManager::setShowTreeFunctionsShown);

    // Create a new palette directly in the tree (under the "Palettes"
    // category / currently-selected palette folder).
    m_addPaletteAction = new QAction(QIcon(":/color.png"),
                                     tr("New P&alette…"), this);
    m_addPaletteAction->setToolTip(tr("Create a new palette in the tree"));
    connect(m_addPaletteAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddPalette()));

    /* Edit actions */
    m_cloneAction = new QAction(QIcon(":/editcopy.png"),
                                tr("D&uplicate"), this);
    m_cloneAction->setShortcut(QKeySequence("CTRL+C"));
    connect(m_cloneAction, SIGNAL(triggered(bool)),
            this, SLOT(slotClone()));

    m_deleteAction = new QAction(QIcon(":/editdelete.png"),
                                 tr("&Delete"), this);
    m_deleteAction->setShortcut(QKeySequence("Delete"));
    connect(m_deleteAction, SIGNAL(triggered(bool)),
            this, SLOT(slotDelete()));

    m_selectAllAction = new QAction(QIcon(":/selectall.png"),
                                    tr("Select &All"), this);
    m_selectAllAction->setShortcut(QKeySequence("CTRL+A"));
    connect(m_selectAllAction, SIGNAL(triggered(bool)),
            this, SLOT(slotSelectAll()));
}

void FunctionManager::initToolbar()
{
    // Add a toolbar to the dock area
    m_toolbar = new QToolBar("Function Manager", this);
    m_toolbar->setFloatable(false);
    m_toolbar->setMovable(false);
    // Matches the app-wide 20x20 toolbar convention (was unset — see
    // fixturemanager.cpp's initToolBar for the full reasoning).
    m_toolbar->setIconSize(QSize(20, 20));
    layout()->addWidget(m_toolbar);
    // On show in the main window's top bar while this is the current tab.
    MainBar::registerTabTools(this, m_toolbar);

    // "Add" consolidates the New Scene/Chaser/…/Folder actions that used to
    // be spelled out as ten separate toolbar buttons — same QActions (same
    // shortcuts, same slots, still reused as-is by the tree's right-click
    // menu), just reachable from one dropdown instead of a wall of icons.
    // Placed first so it's the leftmost/primary action on the toolbar.
    m_addButton = new QToolButton(m_toolbar);
    m_addButton->setText(tr("Add"));
    m_addButton->setIcon(QIcon(":/edit_add.png"));
    m_addButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *addMenu = new QMenu(m_addButton);
    addMenu->addAction(m_addSceneAction);
    addMenu->addAction(m_addChaserAction);
    addMenu->addAction(m_addSequenceAction);
    addMenu->addAction(m_addEFXAction);
    addMenu->addAction(m_addCollectionAction);
    addMenu->addAction(m_addRGBMatrixAction);
    addMenu->addAction(m_addScriptAction);
    addMenu->addAction(m_addAudioAction);
    addMenu->addAction(m_addVideoAction);
    addMenu->addSeparator();
    addMenu->addAction(m_addFolderAction);
    m_addButton->setMenu(addMenu);
    m_addButtonAction = m_toolbar->addWidget(m_addButton);

    // The stock QLC+ toolbar (Q78), for the Classic QLC+ view: a button per
    // type, each a QToolButton on the shared action (hiding the button never
    // hides the action in the Add menu or the tree's right-click).
    for (QAction *a : { m_addSceneAction, m_addChaserAction, m_addSequenceAction, m_addEFXAction,
                        m_addCollectionAction, m_addRGBMatrixAction, m_addScriptAction,
                        m_addAudioAction, m_addVideoAction, static_cast<QAction *>(nullptr),
                        m_addFolderAction })
    {
        if (a == nullptr)
        {
            QAction *s = m_toolbar->addSeparator();
            s->setVisible(false);
            m_classicToolbarActions << s;
            continue;
        }
        QToolButton *b = new QToolButton(m_toolbar);
        b->setDefaultAction(a);
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);   // QLC+'s toolbar: icons, names in tooltips
        QAction *w = m_toolbar->addWidget(b);
        w->setVisible(false);
        m_classicToolbarActions << w;
    }

    m_toolbar->addSeparator();
    m_toolbar->addAction(m_autostartAction);
    m_toolbar->addAction(m_wizardAction);
    m_toolbar->addSeparator();
    m_toolbar->addAction(m_paletteManagerAction);
    m_toolbar->addSeparator();
    m_toolbar->addAction(m_cloneAction);
    m_toolbar->addSeparator();
    m_toolbar->addAction(m_deleteAction);

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();
}

void FunctionManager::setClassicToolbar(bool classic)
{
    setOpenOnSelect(classic);
    if (m_classic != classic)
    {
        m_classic = classic;
        applyShowTreeFilter();
        refreshTree();
    }
    for (QAction *a : m_classicToolbarActions)
        a->setVisible(classic);
    if (m_addButtonAction != nullptr)
        m_addButtonAction->setVisible(!classic);
}

void FunctionManager::applyToolbarLabelMode()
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
    // QToolBar::setToolButtonStyle only auto-applies to buttons it creates
    // from addAction(); a QToolButton added via addWidget() (m_addButton)
    // needs it set directly.
    if (m_addButton)
        m_addButton->setToolButtonStyle(style);
}

QString FunctionManager::getSelectedFolderPath(bool forPalette)
{
    // Determine the folder path based on current selection
    QString folderPath;
    QList<QTreeWidgetItem*> selected = m_tree->selectedItems();
    if (!selected.isEmpty())
    {
        QTreeWidgetItem* item = selected.first();
        QString itemPath = item->text(1); // COL_PATH

        if (!itemPath.isEmpty())
        {
            /* A folder, by its place inside its kind, as a function in it
               gives below: "Chaser/Songs" is "Songs" and the heading
               "Chaser/" is no folder. Taken whole, a new collection with a
               chaser heading selected had a path the tree has no place for,
               and crashed it. A palettes folder is only for a palette,
               which takes the path whole. */
            const bool palettes = FunctionsTreeWidget::itemNodeKind(item) == FunctionsTreeWidget::PaletteNode;
            if (palettes == forPalette)
                folderPath = forPalette ? itemPath : itemPath.section(QLatin1Char('/'), 1);
        }
        else
        {
            // Selected item is a leaf — only follow function leaves.
            // Palette leaves must NOT seed the path for a new function:
            // palette paths live under a separate tree subtree and placing
            // a function there makes functionItem() return NULL (→ Q_ASSERT).
            const quint32 pid = m_tree->itemPaletteId(item);
            if (pid == QLCPalette::invalidId())
            {
                quint32 fid = item->data(0, Qt::UserRole).toUInt(); // COL_NAME
                Function* func = m_doc->function(fid);
                if (func != NULL)
                    folderPath = func->path(true);
            }
        }
    }
    return folderPath;
}

void FunctionManager::slotAddScene()
{
    Function* f = new Scene(m_doc);

    // Set the folder path based on current selection
    QString folderPath = getSelectedFolderPath();
    if (!folderPath.isEmpty())
        f->setPath(folderPath);

    if (m_doc->addFunction(f) == true)
    {
        QTreeWidgetItem* item = m_tree->functionItem(f);
        Q_ASSERT(item != NULL);
        f->setName(QString("%1 %2").arg(tr("New Scene")).arg(f->id()));
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotAddChaser()
{
    Function* f = new Chaser(m_doc);

    // Set the folder path based on current selection
    QString folderPath = getSelectedFolderPath();
    if (!folderPath.isEmpty())
        f->setPath(folderPath);

    if (m_doc->addFunction(f) == true)
    {
        QTreeWidgetItem* item = m_tree->functionItem(f);
        Q_ASSERT(item != NULL);
        f->setName(QString("%1 %2").arg(tr("New Chaser")).arg(f->id()));
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotAddSequence()
{
    // a Sequence depends on a Scene, so let's create
    // a new hidden Scene first
    Function *scene = new Scene(m_doc);
    scene->setVisible(false);

    if (m_doc->addFunction(scene) == true)
    {
        Function* f = new Sequence(m_doc);
        Sequence *sequence = qobject_cast<Sequence *>(f);
        sequence->setBoundSceneID(scene->id());

        // Set the folder path based on current selection
        QString folderPath = getSelectedFolderPath();
        if (!folderPath.isEmpty())
            f->setPath(folderPath);

        if (m_doc->addFunction(sequence) == true)
        {
            QTreeWidgetItem* item = m_tree->functionItem(f);
            Q_ASSERT(item != NULL);
            f->setName(QString("%1 %2").arg(tr("New Sequence")).arg(f->id()));
            m_tree->scrollToItem(item);
            m_tree->setCurrentItem(item);
        }
    }
}

void FunctionManager::slotAddCollection()
{
    Function* f = new Collection(m_doc);

    // Set the folder path based on current selection
    QString folderPath = getSelectedFolderPath();
    if (!folderPath.isEmpty())
        f->setPath(folderPath);

    if (m_doc->addFunction(f) == true)
    {
        QTreeWidgetItem* item = m_tree->functionItem(f);
        Q_ASSERT(item != NULL);
        f->setName(QString("%1 %2").arg(tr("New Collection")).arg(f->id()));
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotAddEFX()
{
    Function* f = new EFX(m_doc);

    // Set the folder path based on current selection
    QString folderPath = getSelectedFolderPath();
    if (!folderPath.isEmpty())
        f->setPath(folderPath);

    if (m_doc->addFunction(f) == true)
    {
        QTreeWidgetItem* item = m_tree->functionItem(f);
        Q_ASSERT(item != NULL);
        f->setName(QString("%1 %2").arg(tr("New EFX")).arg(f->id()));
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotAddRGBMatrix()
{
    Function* f = new RGBMatrix(m_doc);

    // Set the folder path based on current selection
    QString folderPath = getSelectedFolderPath();
    if (!folderPath.isEmpty())
        f->setPath(folderPath);

    if (m_doc->addFunction(f) == true)
    {
        QTreeWidgetItem* item = m_tree->functionItem(f);
        Q_ASSERT(item != NULL);
        f->setName(QString("%1 %2").arg(tr("New RGB Matrix")).arg(f->id()));
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotAddScript()
{
    Function* f = new Script(m_doc);

    // Set the folder path based on current selection
    QString folderPath = getSelectedFolderPath();
    if (!folderPath.isEmpty())
        f->setPath(folderPath);

    if (m_doc->addFunction(f) == true)
    {
        QTreeWidgetItem* item = m_tree->functionItem(f);
        Q_ASSERT(item != NULL);
        f->setName(QString("%1 %2").arg(tr("New Script")).arg(f->id()));
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotAddAudio()
{
    /* Create a file open dialog */
    QFileDialog dialog(this);
    dialog.setWindowTitle(tr("Open Audio File"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFiles);

    /* Append file filters to the dialog */
    QStringList extList = m_doc->audioPluginCache()->getSupportedFormats();

    QStringList filters;
    qDebug() << Q_FUNC_INFO << "Extensions: " << extList.join(" ");
    filters << tr("Audio Files (%1)").arg(extList.join(" "));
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
        return;

    // Get the folder path once before the loop
    QString folderPath = getSelectedFolderPath();

    foreach (QString fn, dialog.selectedFiles())
    {
        Function* f = new Audio(m_doc);
        Audio *audio = qobject_cast<Audio*> (f);
        if (audio->setSourceFileName(fn) == false)
        {
            QMessageBox::warning(this, tr("Unsupported audio file"), m_doc->audioPluginCache()->cantPlayMessage(fn));
            return;
        }

        // Set the folder path based on current selection
        if (!folderPath.isEmpty())
            f->setPath(folderPath);

        if (m_doc->addFunction(f) == true)
        {
            QTreeWidgetItem* item = m_tree->functionItem(f);
            Q_ASSERT(item != NULL);
            if (fn == dialog.selectedFiles().last())
            {
                m_tree->scrollToItem(item);
                m_tree->setCurrentItem(item);
            }
        }
    }
}

void FunctionManager::slotAddVideo()
{
    /* Create a file open dialog */
    QFileDialog dialog(this);
    dialog.setWindowTitle(tr("Open Video File"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFiles);

    /* Append file filters to the dialog */
    QStringList extList = Video::getVideoCapabilities();

    QStringList filters;
    qDebug() << Q_FUNC_INFO << "Extensions: " << extList.join(" ");
    filters << tr("Video Files (%1)").arg(extList.join(" "));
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
        return;

    // Get the folder path once before the loop
    QString folderPath = getSelectedFolderPath();

    foreach (QString fn, dialog.selectedFiles())
    {
        Function* f = new Video(m_doc);
        Video *video = qobject_cast<Video*> (f);
        if (video->setSourceUrl(fn) == false)
        {
            QMessageBox::warning(this, tr("Unsupported video file"), tr("This video file can't be played here. Convert it to MP4 (H.264), then add it again."));
            return;
        }

        // Set the folder path based on current selection
        if (!folderPath.isEmpty())
            f->setPath(folderPath);

        if (m_doc->addFunction(f) == true)
        {
            QTreeWidgetItem* item = m_tree->functionItem(f);
            Q_ASSERT(item != NULL);
            if (fn == dialog.selectedFiles().last())
            {
                m_tree->scrollToItem(item);
                m_tree->setCurrentItem(item);
            }
        }
    }
}

void FunctionManager::slotAddFolder()
{
    m_tree->addFolder();
    m_doc->setModified();
}

void FunctionManager::slotSelectAutostartFunction()
{
    FunctionSelection fs(this, m_doc);
    fs.setMultiSelection(false);
    fs.showNone(true);
    QList<quint32> currentStartupSelection;
    currentStartupSelection.append(m_doc->startupFunction());
    fs.setSelection(currentStartupSelection);

    if (fs.exec() == QDialog::Accepted && fs.selection().size() > 0)
    {
        quint32 startID = fs.selection().first();
        m_doc->setStartupFunction(startID);
        m_doc->setModified();
    }
}

void FunctionManager::slotWizard()
{
    FunctionWizard fw(this, m_doc);
    if (fw.exec() == QDialog::Accepted)
        m_tree->updateTree();
}

void FunctionManager::slotPaletteManager()
{
    PaletteManager pm(m_doc, this);
    pm.exec();
}

void FunctionManager::slotAddPalette()
{
    PaletteEditDialog dlg(this, m_doc);
    if (dlg.exec() != QDialog::Accepted || dlg.result() == NULL)
        return;

    QLCPalette* palette = dlg.result();

    // Drop it into the selected palette folder, if any. getSelectedFolderPath()
    // returns a path only when a Palettes-category folder/leaf is selected.
    const QString folderPath = getSelectedFolderPath(true);
    if (folderPath.isEmpty() == false && folderPath.startsWith(QStringLiteral("Palettes")))
        palette->setPath(folderPath);

    if (m_doc->addPalette(palette) == false)
    {
        delete palette;
        return;
    }
    m_doc->setModified();

    QTreeWidgetItem* item = m_tree->paletteItem(palette);
    if (item != NULL)
    {
        m_tree->scrollToItem(item);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::slotClone()
{
    QListIterator <QTreeWidgetItem*> it(m_tree->selectedItems());
    while (it.hasNext() == true)
    {
        QTreeWidgetItem* item = it.next();

        const quint32 pid = m_tree->itemPaletteId(item);
        if (pid != QLCPalette::invalidId())
        {
            copyPalette(pid);
            continue;
        }

        // itemFunctionId() reports folders and palettes as invalid, so a
        // single guard covers both.
        const quint32 fid = m_tree->itemFunctionId(item);
        if (fid == Function::invalidId())
            continue;
        copyFunction(fid);
    }
}

void FunctionManager::slotDelete()
{
    if (m_tree->selectedItems().isEmpty())
        return;

    // What the Show Tree made is deleted there (D13): with its cue list.
    {
        QList<quint32> fids;
        QList<QTreeWidgetItem *> items = m_tree->selectedItems();
        while (!items.isEmpty())
        {
            QTreeWidgetItem *item = items.takeFirst();
            const quint32 fid = m_tree->itemFunctionId(item);
            if (fid != Function::invalidId())
                fids << fid;
            for (int i = 0; i < item->childCount(); ++i)
                items << item->child(i);
        }
        if (ShowTreeView::refuseGenerated(this, m_doc, fids, tr("Delete Functions")))
            return;
    }

    // What is asked is what goes: the functions picked by themselves, the
    // folders picked with everything in them, and the palettes of both.
    QStringList names, folders;
    QList<quint32> palettes;
    const QList<QTreeWidgetItem*> selected = m_tree->selectedItems();
    for (QTreeWidgetItem *item : selected)
    {
        if (m_tree->indexOfTopLevelItem(item) >= 0)
            continue;       // a type's heading is no folder
        if (m_tree->itemFunctionId(item) != Function::invalidId())
        {
            names << item->text(COL_NAME);
            continue;
        }
        const quint32 pid = m_tree->itemPaletteId(item);
        const QList<quint32> in = pid != QLCPalette::invalidId() ? QList<quint32>{ pid } : m_tree->palettesInFolder(item);
        for (quint32 id : in)
            if (!palettes.contains(id))
                palettes << id;
        if (!in.isEmpty())
            continue;
        QString folder = item->text(COL_NAME);
        QStringList inside;
        QList<QTreeWidgetItem*> rows{ item };
        while (!rows.isEmpty())
        {
            QTreeWidgetItem *row = rows.takeFirst();
            if (m_tree->itemFunctionId(row) != Function::invalidId())
                inside << row->text(COL_NAME);
            for (int i = 0; i < row->childCount(); ++i)
                rows << row->child(i);
        }
        if (!inside.isEmpty())
            folder += QStringLiteral("\n") + tr("(This will also DELETE: ") + inside.join(QStringLiteral(", ")) + QLatin1Char(')');
        folders << folder;
    }
    QStringList ask;
    if (!names.isEmpty())
        ask << tr("Do you want to DELETE functions:") + QLatin1Char('\n') + names.join(QStringLiteral(", "));
    if (!folders.isEmpty())
        ask << tr("Do you want to DELETE folder:") + QLatin1Char('\n') + folders.join(QLatin1Char('\n'));
    // This tab has no undo of its own.
    if (!ask.isEmpty())
        ask << tr("This can't be undone.");
    // As Build and the Library ask: every cue, look and scene that uses it.
    if (!palettes.isEmpty())
        ask << UsedBy::deletePalettesQuestion(m_doc, palettes) + QLatin1Char(' ')
               + tr("(Undo is in Build and the Show Tree, not on this tab.)");
    if (ask.isEmpty())
        return;

    // Ask for user's confirmation
    if (QMessageBox::question(this, tr("Delete Functions"), ask.join(QStringLiteral("\n\n")),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            == QMessageBox::Yes)
    {
        deleteSelectedFunctions();
        updateActionStatus();
        deleteCurrentEditor();
    }
}

void FunctionManager::slotSelectAll()
{
    /* This has to be done thru an intermediary slot because the tree
       widget hasn't been created when actions are being created and
       so a direct slot collection to m_tree is not possible. */
    m_tree->selectAll();
}

void FunctionManager::updateActionStatus()
{
    bool validSelection = false;
    m_cloneAction->setEnabled(false);

    if (m_tree->selectedItems().isEmpty() == false)
    {
        QTreeWidgetItem *firstItem = m_tree->selectedItems().first();
        quint32 fid = m_tree->itemFunctionId(firstItem);
        if (fid != Function::invalidId())
        {
            m_cloneAction->setEnabled(true);
            validSelection = true;
        }
        else if (m_tree->itemPaletteId(firstItem) != QLCPalette::invalidId())
        {
            // Palette leaf: clonable and deletable like a function leaf.
            m_cloneAction->setEnabled(true);
            validSelection = true;
        }

        // check if this is a folder
        if (m_tree->selectedItems().count() == 1 && m_tree->indexOfTopLevelItem(firstItem) < 0)
            validSelection = true;

        m_addFolderAction->setEnabled(true);
    }
    else
        m_addFolderAction->setEnabled(false);

    if (validSelection == true)
    {
        /* At least one function has been selected, so
           editing is possible. */
        m_selectAllAction->setEnabled(true);
        if (m_doc->mode() == Doc::Operate)
            m_deleteAction->setEnabled(false);
        else
            m_deleteAction->setEnabled(true);
    }
    else
    {
        /* No functions selected */
        m_selectAllAction->setEnabled(false);
        m_deleteAction->setEnabled(false);
    }
}

/****************************************************************************
 * Function tree
 ****************************************************************************/

void FunctionManager::initSplitterView()
{
    m_vsplitter = new QSplitter(Qt::Vertical, this);
    layout()->addWidget(m_vsplitter);
    // add container for tree view + right editor
    QWidget* gcontainer = new QWidget(this);
    m_vsplitter->addWidget(gcontainer);
    gcontainer->setLayout(new QVBoxLayout);
    gcontainer->layout()->setContentsMargins(0, 0, 0, 0);

    // add container for scene editor
    QWidget* scontainer = new QWidget(this);
    m_vsplitter->addWidget(scontainer);
    scontainer->setLayout(new QVBoxLayout);
    scontainer->layout()->setContentsMargins(0, 0, 0, 0);
    scontainer->hide();

    m_hsplitter = new QSplitter(Qt::Horizontal, this);
    //layout()->addWidget(m_hsplitter);
    m_vsplitter->widget(0)->layout()->addWidget(m_hsplitter);
    initTree();

    QWidget* container = new QWidget(this);
    m_hsplitter->addWidget(container);
    container->setLayout(new QVBoxLayout);
    container->layout()->setContentsMargins(0, 0, 0, 0);
    container->hide();
}

void FunctionManager::initTree()
{
    m_tree = new FunctionsTreeWidget(m_doc, this);
    Q_ASSERT(m_hsplitter != NULL);
    m_hsplitter->addWidget(m_tree);
    TreeFoldButtons::above(m_tree);

    QStringList labels;
    labels << tr("Function"); // << "Path";
    m_tree->setHeaderLabels(labels);
    m_tree->setRootIsDecorated(true);
    m_tree->setAllColumnsShowFocus(true);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setSortingEnabled(true);
    SortMemory::remember(m_tree, QStringLiteral("functions"), COL_NAME);
    m_tree->setDragEnabled(true);
    m_tree->setAcceptDrops(true);
    m_tree->setDragDropMode(QAbstractItemView::InternalMove);
    // Rename in place via F2 or click-on-already-selected. NOT
    // double-click — double-click is reserved for opening the function
    // editor (slotTreeItemDoubleClicked below).
    m_tree->setEditTriggers(QAbstractItemView::SelectedClicked
                            | QAbstractItemView::EditKeyPressed);

    // Catch double-clicks to edit functions (single-click allows selection for drag-and-drop)
    connect(m_tree, SIGNAL(itemDoubleClicked(QTreeWidgetItem*,int)),
            this, SLOT(slotTreeItemDoubleClicked(QTreeWidgetItem*)));

    // Catch selection changes to update action status (and, in the
    // Classic QLC+ view, to open the picked function as QLC+ does)
    connect(m_tree, SIGNAL(itemSelectionChanged()),
            this, SLOT(slotTreeSelectionChanged()));

    // Catch right-mouse clicks
    connect(m_tree, SIGNAL(customContextMenuRequested(const QPoint&)),
            this, SLOT(slotTreeContextMenuRequested()));
}

void FunctionManager::selectFunction(quint32 id)
{
    Function* function = m_doc->function(id);
    if (function == NULL)
        return;
    QTreeWidgetItem* item = m_tree->functionItem(function);
    if (item != NULL)
        m_tree->setCurrentItem(item);
}

void FunctionManager::deleteSelectedFunctions()
{
    // Doc::deletePalette() emits paletteRemoved, which rebuilds the whole tree
    // and destroys every QTreeWidgetItem in it — including the ones this
    // selection snapshot still points at. So palettes are collected by ID here
    // and deleted last, after the last item pointer has been used.
    // (Deleting a Function does NOT rebuild the tree, so those still own their
    // items and delete them by hand, as upstream does.)
    QList<quint32> paletteIds;
    QList<QTreeWidgetItem*> functionRows, folderRows;

    // Sorted out before anything goes: a row's parent may be picked too. A
    // type's heading is no folder: it goes when its last function does.
    const QList<QTreeWidgetItem*> selected = m_tree->selectedItems();
    for (QTreeWidgetItem *item : selected)
    {
        if (m_tree->indexOfTopLevelItem(item) >= 0)
            continue;
        const quint32 pid = m_tree->itemPaletteId(item);
        if (pid != QLCPalette::invalidId())
            paletteIds.append(pid);
        else if (m_tree->itemFunctionId(item) != Function::invalidId())
            functionRows.append(item);
        else
        {
            paletteIds.append(m_tree->palettesInFolder(item));
            bool inside = false;
            for (QTreeWidgetItem *up = item->parent(); up != NULL; up = up->parent())
                inside |= up->isSelected() && m_tree->indexOfTopLevelItem(up) < 0;
            if (!inside)
                folderRows.append(item);
        }
    }

    for (QTreeWidgetItem *item : std::as_const(functionRows))
    {
        quint32 fid = m_tree->itemFunctionId(item);
        Function *func = m_doc->function(fid);
        if (func == NULL)
            continue;

        // Stop running tests before deleting function
        // (Checked casts: the function deleted need not be the one in the
        // editor, and a static_cast by its type called into the wrong
        // editor class.)
        if (func->type() == Function::RGBMatrixType)
        {
            if (RGBMatrixEditor *ed = qobject_cast<RGBMatrixEditor *>(m_editor))
                ed->stopTest();
        }
        else if (func->type() == Function::EFXType)
        {
            if (EFXEditor *ed = qobject_cast<EFXEditor *>(m_editor))
                ed->stopTest();
        }
        else if (func->type() == Function::ChaserType || func->type() == Function::SequenceType)
        {
            if (ChaserEditor *ed = qobject_cast<ChaserEditor *>(m_editor))
                ed->stopTest();
        }

        /* When deleting a Sequence, check if the bound Scene ID is still used
         * in the Doc. If not, get rid of it cause otherwise it would stay in the project
         * forever since bound Scenes are hidden and users cannot delete them */
        if (func->type() == Function::SequenceType)
        {
            Sequence *seq = qobject_cast<Sequence *>(func);
            quint32 boundSceneID = seq->boundSceneID();
            m_doc->deleteFunction(fid);

            if (m_doc->getUsage(boundSceneID).count() == 0)
                m_doc->deleteFunction(boundSceneID);
        }
        else
        {
            m_doc->deleteFunction(fid);
        }

        QTreeWidgetItem* parent = item->parent();
        delete item;
        if (parent != NULL && parent->childCount() == 0)
        {
            if (m_tree->indexOfTopLevelItem(parent) >= 0)
                m_tree->deleteFolder(parent);
        }
    }

    // A folder of palettes goes when they do: it is drawn from their paths.
    for (QTreeWidgetItem *folder : std::as_const(folderRows))
        if (m_tree->palettesInFolder(folder).isEmpty())
            m_tree->deleteFolder(folder);

    // Every palette removed rebuilds the tree from scratch, so no item pointer
    // may be touched from here on. The same delete as Build's and the
    // Library's: out of every cue and look that uses it, and one step their
    // Undo brings back.
    if (!paletteIds.isEmpty())
        m_doc->paletteOps()->remove(paletteIds);
}

void FunctionManager::setOpenOnSelect(bool open)
{
    m_openOnSelect = open;
}

bool FunctionManager::showTreeFunctionsShown() const
{
    return QSettings().value(SETTINGS_SHOWTREE_FUNCTIONS, false).toBool();
}

void FunctionManager::setShowTreeFunctionsShown(bool shown)
{
    QSettings().setValue(SETTINGS_SHOWTREE_FUNCTIONS, shown);
    if (m_showTreeFunctionsAction != nullptr && m_showTreeFunctionsAction->isChecked() != shown)
        m_showTreeFunctionsAction->setChecked(shown);
    applyShowTreeFilter();
    refreshTree();
}

void FunctionManager::applyShowTreeFilter()
{
    // The Show Tree's layer scenes, cue Collections and cue-list chasers are
    // made and named by it, and edited there: in Classic QLC+ they would only
    // fill the tree with functions nobody made here.
    if (showTreeFunctionsShown())
        m_tree->setShowTreeFunctions(FunctionsTreeWidget::ShowTreeAll);
    else if (m_classic)
        m_tree->setShowTreeFunctions(FunctionsTreeWidget::ShowTreeHidden);
    else
        m_tree->setShowTreeFunctions(FunctionsTreeWidget::ShowTreeStock);
}

void FunctionManager::slotTreeSelectionChanged()
{
    updateActionStatus();
    if (m_openOnSelect == false)
        return;

    // As QLC+: one function picked opens it, anything else closes the pane.
    // A palette opens its own dialog on a double-click, as before.
    const QList <QTreeWidgetItem*> selection(m_tree->selectedItems());
    Function *function = NULL;
    if (selection.size() == 1)
        function = m_doc->function(m_tree->itemFunctionId(selection.first()));
    if (function != NULL && function->id() == m_editedFunctionId)
        return;     // already open: keep the editor (and what it was doing)
    editFunction(function);
}

void FunctionManager::slotTreeItemDoubleClicked(QTreeWidgetItem* item)
{
    if (item == NULL)
        return;

    // Palette leaf: open the shared palette editor in place of a
    // function editor.
    const quint32 pid = m_tree->itemPaletteId(item);
    if (pid != QLCPalette::invalidId())
    {
        QLCPalette* palette = m_doc->palette(pid);
        if (palette != NULL)
        {
            PaletteEditDialog dlg(palette, this, m_doc);
            if (dlg.exec() == QDialog::Accepted)
            {
                m_doc->setModified();
                QTreeWidgetItem* it = m_tree->paletteItem(palette);
                if (it != NULL)
                    it->setText(0, palette->name());
            }
        }
        return;
    }

    // Edit the double-clicked function (already open from the click in
    // Classic QLC+: keep it)
    Function* function = m_doc->function(m_tree->itemFunctionId(item));
    if (function != NULL && function->id() == m_editedFunctionId)
        return;
    editFunction(function);
}

void FunctionManager::slotTreeContextMenuRequested()
{
    QMenu menu(this);
    fillContextMenu(&menu);
    menu.exec(QCursor::pos());
}

void FunctionManager::fillContextMenu(QMenu *menu)
{
    /* Laid out by the canon (ContextMenu, docs/design/CONTEXT_MENUS.md):
       this tab's own on top -- making one, the list's view -- then, on
       functions, a function's own menu, the same as in Build, the Library
       and the Workbench (ContextMenus::function), with Delete last. */
    updateActionStatus();
    ContextMenu cm(menu);
    // Making one: a New submenu (UX-80: twelve creators were the menu).
    QMenu *newMenu = cm.addMenu(ContextMenu::Place, tr("New"), QStringLiteral("functionNewMenu"));
    for (QAction *a : { m_addSceneAction, m_addChaserAction, m_addSequenceAction, m_addEFXAction,
                        m_addCollectionAction, m_addRGBMatrixAction, m_addScriptAction,
                        m_addAudioAction, m_addVideoAction, m_addPaletteAction, m_wizardAction })
        newMenu->addAction(a);
    cm.add(ContextMenu::Place, m_addFolderAction);
    cm.add(ContextMenu::Place, m_paletteManagerAction);
    cm.add(ContextMenu::View, m_selectAllAction);
    cm.add(ContextMenu::View, m_showTreeFunctionsAction);

    // Only palettes picked: a palette's own menu, as in Build and the Library.
    QList<quint32> pids;
    foreach (QTreeWidgetItem *item, m_tree->selectedItems())
        if (m_doc->palette(m_tree->itemPaletteId(item)) != NULL)
            pids << m_tree->itemPaletteId(item);
    if (!pids.isEmpty() && pids.count() == m_tree->selectedItems().count())
    {
        ContextMenus::PalettePlace place;
        place.parent = this;
        place.changed = [this]() { refreshTree(); };
        ContextMenus::palette(cm, m_doc, pids, place);
        cm.finish();
        return;
    }

    // Only functions picked (no folder, no palette): a function's own menu.
    QList<quint32> fids;
    bool functionsOnly = !m_tree->selectedItems().isEmpty();
    foreach (QTreeWidgetItem *item, m_tree->selectedItems())
    {
        const quint32 fid = m_tree->itemFunctionId(item);
        if (fid == Function::invalidId() || m_doc->function(fid) == NULL)
        {
            functionsOnly = false;
            break;
        }
        fids << fid;
    }
    if (functionsOnly)
    {
        ContextMenus::FunctionPlace place;
        place.parent = this;
        // Made by the Show Tree (D13): edited there. Its menu opens it (the
        // editor says why it is locked) and lists its uses; no rename,
        // filing, copy or delete here.
        foreach (quint32 fid, fids)
            if (m_doc->showTree() != NULL && m_doc->showTree()->isGenerated(fid))
                place.editable = false;
        // Edited here, in this tab's own editor pane, as a click does.
        place.opensHere = true;
        place.open = [this](quint32 id) {
            selectFunction(id);
            Function *f = m_doc->function(id);
            if (f != NULL && f->id() != m_editedFunctionId)
                editFunction(f);
        };
        // This tab's own: a copy each, picked; its delete asks, names
        // what goes with them, and stops a running test first.
        place.duplicate = [this](const QList<quint32> &ids) {
            foreach (quint32 id, ids)
                copyFunction(id);
        };
        place.remove = [this](const QList<quint32> &) { slotDelete(); };
        place.changed = [this]() { refreshTree(); };
        ContextMenus::function(cm, m_doc, fids, place);
    }
    else
    {
        // A folder, or a mix: this tab's own Duplicate and Delete.
        cm.add(ContextMenu::Edit, m_cloneAction);
        cm.add(ContextMenu::Remove, m_deleteAction);
    }
    cm.finish();
}

/*****************************************************************************
 * Helpers
 *****************************************************************************/

void FunctionManager::copyFunction(quint32 fid)
{
    // Smart-incremented name ("Verse 1" -> "Verse 2"), and all its own: a
    // Sequence's bound scene, the one-offs it plays and what the Show Tree
    // made inside it are copied too (UX-69: a copy is a copy).
    Function *copy = m_doc->duplicateFunction(fid);
    if (copy != NULL)
    {
        QTreeWidgetItem* item = m_tree->functionItem(copy);
        m_tree->setCurrentItem(item);
    }
}

void FunctionManager::copyPalette(quint32 pid)
{
    QLCPalette* src = m_doc->palette(pid);
    if (src == NULL)
        return;

    QLCPalette* copy = src->createCopy(); // copies name, value and path
    if (copy == NULL)
        return;

    copy->setName(tr("%1 (Copy)").arg(src->name()));
    if (m_doc->addPalette(copy) == false)
    {
        delete copy;
        return;
    }
    m_doc->setModified();

    QTreeWidgetItem* item = m_tree->paletteItem(copy);
    if (item != NULL)
        m_tree->setCurrentItem(item);
}

void FunctionManager::editFunction(Function* function)
{
    deleteCurrentEditor();

    if (function == NULL)
        return;

    // Made by the Show Tree (D13): edited there. Its chaser opens with the
    // steps and name locked (its playback settings stay the user's); a
    // cue's collection or a layer's scene opens in its editor to look at,
    // greyed, under a banner saying why, with Show in Show Tree and, for a
    // scene, Detach to plain scene. (The banner alone, at the foot of an
    // empty pane, read as "clicking a scene opens nothing".) An original
    // Import in place kept for Restore original opens the same way, view
    // only (Q141): what plays is the list, so the banner names its cue.
    const bool generated = m_doc->showTree()->isGenerated(function->id());
    const bool original = !generated && m_doc->showTree()->originalFor(function->id()) != Function::invalidId();
    const bool locked = generated || original;
    if (original)
        m_lockedBanner = ShowTreeView::lockedBanner(m_hsplitter->widget(1), m_doc, function->id());
    if (generated)
    {
        const quint32 fid = function->id();
        if (Chaser *chaser = qobject_cast<Chaser *>(function))
        {
            ChaserEditor *ed = new ChaserEditor(m_hsplitter->widget(1), chaser, m_doc);
            ed->setLocked(ShowTreeView::lockedBanner(ed, m_doc, fid));
            connect(this, SIGNAL(functionManagerActive(bool)),
                    ed, SLOT(slotFunctionManagerActive(bool)));
            m_editor = ed;
            showEditorPane(m_hsplitter->widget(1));
            m_hsplitter->widget(1)->layout()->addWidget(m_editor);
            m_editor->show();
            highlightEditedFunction(fid);
            return;
        }
        m_lockedBanner = ShowTreeView::lockedBanner(m_hsplitter->widget(1), m_doc, fid, [this](quint32 sid) {
            // The detached copy is an ordinary scene: edit it.
            QTimer::singleShot(0, this, [this, sid]() {
                selectFunction(sid);
                editFunction(m_doc->function(sid));
            });
        });
    }

    // Choose the editor by the selected function's type
    if (function->type() == Function::SceneType)
    {
        // Standalone scene opens in the right pane, like the chaser editor
        // (a sequence's bound scene still uses the bottom pane below, since
        // the right pane is taken by its chaser editor).
        m_scene_editor = new SceneEditor(m_hsplitter->widget(1), qobject_cast<Scene*> (function), m_doc, true);
        connect(this, SIGNAL(functionManagerActive(bool)),
                m_scene_editor, SLOT(slotFunctionManagerActive(bool)));
        // Group-look authoring (palettes/targets) lives in the Programming
        // tab now; the classic scene editor stays focused on fixtures/values.
    }
    else if (function->type() == Function::ChaserType)
    {
        Chaser *chaser = qobject_cast<Chaser*> (function);
        m_editor = new ChaserEditor(m_hsplitter->widget(1), chaser, m_doc);
        connect(this, SIGNAL(functionManagerActive(bool)),
                m_editor, SLOT(slotFunctionManagerActive(bool)));
        // Allow drag-from-tree → drop-into-chaser-step-list, including
        // collections/scenes/etc.
        m_tree->setExternalDragMode(true);
    }
    else if (function->type() == Function::SequenceType)
    {
        Sequence *sequence = qobject_cast<Sequence*> (function);
        Function *sfunc = m_doc->function(sequence->boundSceneID());

        if (sfunc == NULL)
        {
            // The bound Scene no longer exists. Invalidate the Sequence
            sequence->setBoundSceneID(Function::invalidId());
        }
        else
        {
            m_editor = new ChaserEditor(m_hsplitter->widget(1), sequence, m_doc);
            connect(this, SIGNAL(functionManagerActive(bool)),
                    m_editor, SLOT(slotFunctionManagerActive(bool)));
            m_tree->setExternalDragMode(true);

            if (sfunc->type() == Function::SceneType)
            {
                m_scene_editor = new SceneEditor(m_vsplitter->widget(1), qobject_cast<Scene*> (sfunc), m_doc, false);
                connect(this, SIGNAL(functionManagerActive(bool)),
                        m_scene_editor, SLOT(slotFunctionManagerActive(bool)));
                /** Signal from chaser editor to scene editor. When a step is clicked apply values immediately */
                connect(m_editor, SIGNAL(applyValues(QList<SceneValue>&)),
                        m_scene_editor, SLOT(slotSetSceneValues(QList <SceneValue>&)));
                /** Signal from scene editor to chaser editor. When a fixture value is changed, update the selected chaser step */
                connect(m_scene_editor, SIGNAL(fixtureValueChanged(SceneValue, bool)),
                        m_editor, SLOT(slotUpdateCurrentStep(SceneValue, bool)));
            }
        }
    }
    else if (function->type() == Function::CollectionType)
    {
        m_editor = new CollectionEditor(m_hsplitter->widget(1), qobject_cast<Collection*> (function), m_doc);
        // Enable external drag mode so functions can be dragged from tree to collection
        m_tree->setExternalDragMode(true);
    }
    else if (function->type() == Function::EFXType)
    {
        m_editor = new EFXEditor(m_hsplitter->widget(1), qobject_cast<EFX*> (function), m_doc);
        connect(this, SIGNAL(functionManagerActive(bool)),
                m_editor, SLOT(slotFunctionManagerActive(bool)));
    }
    else if (function->type() == Function::RGBMatrixType)
    {
        m_editor = new RGBMatrixEditor(m_hsplitter->widget(1), qobject_cast<RGBMatrix*> (function), m_doc);
        connect(this, SIGNAL(functionManagerActive(bool)),
                m_editor, SLOT(slotFunctionManagerActive(bool)));
    }
    else if (function->type() == Function::ScriptType)
    {
        m_editor = new ScriptEditor(m_hsplitter->widget(1), qobject_cast<Script*> (function), m_doc);
    }
    else if (function->type() == Function::ShowType)
    {
        m_editor = new ShowEditor(m_hsplitter->widget(1), qobject_cast<Show*> (function), m_doc);
    }
    else if (function->type() == Function::AudioType)
    {
        m_editor = new AudioEditor(m_hsplitter->widget(1), qobject_cast<Audio*> (function), m_doc);
    }
    else if (function->type() == Function::VideoType)
    {
        m_editor = new VideoEditor(m_hsplitter->widget(1), qobject_cast<Video*> (function), m_doc);
    }
    else
    {
        m_editor = NULL;
        m_scene_editor = NULL;
    }

    // Show the editor (under the banner, greyed, for the Show Tree's own)
    if (m_lockedBanner != NULL)
    {
        showEditorPane(m_hsplitter->widget(1));
        m_hsplitter->widget(1)->layout()->addWidget(m_lockedBanner);
        m_lockedBanner->show();
    }
    if (m_editor != NULL)
    {
        showEditorPane(m_hsplitter->widget(1));
        m_hsplitter->widget(1)->layout()->addWidget(m_editor);
        m_editor->setEnabled(!locked);
        m_editor->show();
    }
    if (m_scene_editor != NULL)
    {
        // Standalone scene → right pane (no separate m_editor). A sequence's
        // bound scene shares the screen with its chaser editor, so it goes
        // in the bottom pane instead.
        QWidget *sceneContainer = (m_editor == NULL) ? m_hsplitter->widget(1)
                                                     : m_vsplitter->widget(1);
        showEditorPane(sceneContainer);
        sceneContainer->layout()->addWidget(m_scene_editor);
        m_scene_editor->setEnabled(!locked);
        m_scene_editor->show();
    }

    // Highlight the edited function in the tree
    highlightEditedFunction(function->id());
}

void FunctionManager::deleteCurrentEditor(bool async)
{
    // Clear the highlight from the previously edited function
    clearEditedFunctionHighlight();

    // Disable external drag mode when switching away from collection editor
    m_tree->setExternalDragMode(false);

    if (async)
    {
        if (m_editor) m_editor->deleteLater();
        if (m_scene_editor) m_scene_editor->deleteLater();
        if (m_lockedBanner) m_lockedBanner->deleteLater();
    }
    else
    {
        delete m_editor;
        delete m_scene_editor;
        delete m_lockedBanner;
    }
    m_lockedBanner = NULL;

    m_editor = NULL;
    m_scene_editor = NULL;

    m_hsplitter->widget(1)->hide();
    m_vsplitter->widget(1)->hide();
}

void FunctionManager::highlightEditedFunction(quint32 fid)
{
    Function* function = m_doc->function(fid);
    if (function == NULL)
        return;

    QTreeWidgetItem* item = m_tree->functionItem(function);
    if (item != NULL)
    {
        /* A tint of the selection colour over the list's own, and the text
           in whichever of the theme's two text colours reads on it: the
           selection colour lightened, under the row's own colour (orange,
           grey, blue for a scene's kind), was unreadable on dark themes. */
        const QPalette pal = m_tree->palette();
        const QColor base = pal.color(QPalette::Base);
        const QColor hl = pal.color(QPalette::Highlight);
        const qreal k = 0.35;
        const QColor tint = QColor::fromRgbF(base.redF() + (hl.redF() - base.redF()) * k,
                                             base.greenF() + (hl.greenF() - base.greenF()) * k,
                                             base.blueF() + (hl.blueF() - base.blueF()) * k);
        auto lum = [](const QColor &c) {
            auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
        };
        auto contrast = [&lum](const QColor &a, const QColor &b) {
            const qreal la = lum(a), lb = lum(b);
            return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
        };
        QColor text = pal.color(QPalette::Text);
        const QColor alt = pal.color(QPalette::HighlightedText);
        if (contrast(alt, tint) > contrast(text, tint))
            text = alt;
        m_editedForeground = item->data(0, Qt::ForegroundRole);
        item->setBackground(0, QBrush(tint));
        item->setForeground(0, QBrush(text));

        // Make the text bold
        QFont font = item->font(0);
        font.setBold(true);
        item->setFont(0, font);
    }

    m_editedFunctionId = fid;
}

void FunctionManager::clearEditedFunctionHighlight()
{
    if (m_editedFunctionId == Function::invalidId())
        return;

    Function* function = m_doc->function(m_editedFunctionId);
    if (function != NULL)
    {
        QTreeWidgetItem* item = m_tree->functionItem(function);
        if (item != NULL)
        {
            // Clear the background color, and give the text its own back
            item->setBackground(0, QBrush());
            item->setData(0, Qt::ForegroundRole, m_editedForeground);

            // Remove bold font
            QFont font = item->font(0);
            font.setBold(false);
            item->setFont(0, font);
        }
    }

    m_editedFunctionId = Function::invalidId();
    m_editedForeground = QVariant();
}

void FunctionManager::showEditorPane(QWidget *pane)
{
    pane->show();
    if (pane != m_hsplitter->widget(1))
        return;

    /* Each pane at least a usable width: a saved state that collapsed (or
       all but collapsed) the editor or the tree, from an earlier session or
       a smaller window, would show the editor as a dead strip. Half and half
       instead, as a first run has it. */
    m_hsplitter->refresh();
    const QList<int> sizes = m_hsplitter->sizes();
    const int total = sizes.value(0) + sizes.value(1);
    const int least = qMin(200, total / 5);
    if (sizes.count() != 2 || total <= 0 || sizes.at(0) < least || sizes.at(1) < least)
    {
        const int w = total > 0 ? total : width();
        m_hsplitter->setSizes(QList<int>() << w / 2 << w - w / 2);
    }
}
