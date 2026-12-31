/*
  Q Light Controller Plus
  virtualconsole.cpp

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#include <QXmlStreamReader>
#include <QAbstractSpinBox>
#include <QKeySequenceEdit>
#include <QPlainTextEdit>
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QApplication>
#include <QInputDialog>
#include <QColorDialog>
#include <QActionGroup>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QFileDialog>
#include <QFontDialog>
#include <QScrollArea>
#include <QSettings>
#include <QKeyEvent>
#include <QShortcut>
#include <QPainter>
#include <QTimer>
#include <QMenuBar>
#include <QComboBox>
#include <QLineEdit>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QString>
#include <QDebug>
#include <QMenu>
#include <QList>

#include "contextmenus.h"
#include "mainbar.h"
#include "vcpropertieseditor.h"
#include "addvcbuttonmatrix.h"
#include "addvcslidermatrix.h"
#include "vcaudiotriggers.h"
#include "virtualconsole.h"
#include "vcproperties.h"
#include "vcspeeddial.h"
#include "vcsoloframe.h"
#include "vcdockarea.h"
#include "vccuelist.h"
#include "vcbutton.h"
#include "vcslider.h"
#include "vcmatrix.h"
#include "vcframe.h"
#include "vclabel.h"
#include "vcxypad.h"
#include "vcclock.h"
#include "vcshowcontrol.h"
#include "vccuerunner.h"
#include "vchazards.h"
#include "chaser.h"
#include "vccuelist.h"
#include "showtreecontroller.h"
#include "showreview.h"
#include "functionwizard.h"
#include "doc.h"
#include "deskrecord.h"
#include "keytriggers.h"
#include "controlmap.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "showlevel.h"
#include "controlsearch.h"
#include "jumpsearch.h"

#define SETTINGS_VC_SIZE "virtualconsole/size"

VirtualConsole* VirtualConsole::s_instance = NULL;

/****************************************************************************
 * Initialization
 ****************************************************************************/

VirtualConsole::VirtualConsole(QWidget* parent, Doc* doc)
    : QWidget(parent)
    , m_doc(doc)
    , m_latestWidgetId(0)
    , m_editAction(EditNone)
    , m_toolbar(NULL)
    , m_addButton(NULL)
    , m_editButton(NULL)
    , m_addActionGroup(NULL)
    , m_editActionGroup(NULL)
    , m_bgActionGroup(NULL)
    , m_fgActionGroup(NULL)
    , m_fontActionGroup(NULL)
    , m_frameActionGroup(NULL)
    , m_stackingActionGroup(NULL)
    , m_addButtonAction(NULL)
    , m_addButtonMatrixAction(NULL)
    , m_addSliderAction(NULL)
    , m_addSliderMatrixAction(NULL)
    , m_addKnobAction(NULL)
    , m_addSpeedDialAction(NULL)
    , m_addXYPadAction(NULL)
    , m_addCueListAction(NULL)
    , m_addFrameAction(NULL)
    , m_addSoloFrameAction(NULL)
    , m_addLabelAction(NULL)
    , m_addAudioTriggersAction(NULL)
    , m_addClockAction(NULL)
    , m_addAnimationAction(NULL)
    , m_toolsSettingsAction(NULL)
    , m_functionWizardAction(NULL)
    , m_editCutAction(NULL)
    , m_editCopyAction(NULL)
    , m_editPasteAction(NULL)
    , m_editDeleteAction(NULL)
    , m_editPropertiesAction(NULL)
    , m_editRenameAction(NULL)
    , m_bgColorAction(NULL)
    , m_bgImageAction(NULL)
    , m_bgDefaultAction(NULL)
    , m_fgColorAction(NULL)
    , m_fgDefaultAction(NULL)
    , m_fontAction(NULL)
    , m_resetFontAction(NULL)
    , m_frameSunkenAction(NULL)
    , m_frameRaisedAction(NULL)
    , m_frameNoneAction(NULL)
    , m_stackingRaiseAction(NULL)
    , m_stackingLowerAction(NULL)
    , m_addMenu(NULL)
    , m_bgMenu(NULL)
    , m_fgMenu(NULL)
    , m_fontMenu(NULL)
    , m_dockArea(NULL)
    , m_contentsLayout(NULL)
    , m_scrollArea(NULL)
    , m_contents(NULL)
    , m_liveEdit(false)
{
    Q_ASSERT(s_instance == NULL);
    s_instance = this;

    Q_ASSERT(doc != NULL);

    /* Main layout */
    new QHBoxLayout(this);
    layout()->setContentsMargins(1, 1, 1, 1);
    layout()->setSpacing(1);

    initActions();
    initDockArea();
    m_contentsLayout = new QVBoxLayout;
    layout()->addItem(m_contentsLayout);
    initMenuBar();
    initContents();

    // Propagate mode changes to all widgets
    connect(m_doc, SIGNAL(modeChanged(Doc::Mode)),
            this, SLOT(slotModeChanged(Doc::Mode)));

    // Use the initial mode
    slotModeChanged(m_doc->mode());

    /* The keyboard, wherever it is inside the console: its widgets' keys come
       here first (eventFilter()). Gone from the console, or from the app, the
       releases of the keys held go elsewhere: they are let go of now. */
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (m_keyChild != nullptr)
            m_keyChild->removeEventFilter(this);
        const bool inside = now != nullptr && (now == this || isAncestorOf(now));
        m_keyChild = inside && now != this ? now : nullptr;
        if (m_keyChild != nullptr)
            m_keyChild->installEventFilter(this);
        if (!inside)
            releaseKeys();
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive)
            releaseKeys();
    });

    // Nothing is selected
    updateActions();

    /* At Student the console is pressed, not built (WORKSPACE_LEVELS.md
       §2, Virtual Console): Make VC Page builds a class's pages. Every add,
       edit, look and stacking action and the Settings are greyed, saying
       the level; a click on a widget in Design says it too (VCWidget). */
    {
        ShowLevel *level = ShowLevel::instance();
        QList<QAction *> design;
        for (QActionGroup *g : { m_addActionGroup, m_editActionGroup, m_bgActionGroup, m_fgActionGroup,
                                 m_fontActionGroup, m_frameActionGroup, m_stackingActionGroup })
            design << g->actions();
        design << m_functionWizardAction << m_editSwapAction;
        for (QAction *a : design)
            level->bind(a, QStringLiteral("vc.design"));
        level->bind(m_toolsSettingsAction, QStringLiteral("vc.settings"));
    }

    // Show Review and AI Assist read what this console holds through the
    // VcIndex, without the widgets: save into memory, read back
    // (docs/design/SHOW_REVIEW.md section 5.3).
    m_reviewDoc = m_doc;
    if (m_doc->showReview() != NULL)
        m_doc->showReview()->setVcSource([this]() {
            QByteArray xml;
            QBuffer buffer(&xml);
            buffer.open(QIODevice::WriteOnly);
            QXmlStreamWriter writer(&buffer);
            saveXML(&writer);
            return xml;
        });
}

VirtualConsole::~VirtualConsole()
{
    // The keyboard leaves its widgets as they go, after this console's own
    // members have: not heard any more.
    disconnect(qApp, nullptr, this, nullptr);
    if (m_reviewDoc != NULL && m_reviewDoc->showReview() != NULL)
        m_reviewDoc->showReview()->setVcSource(std::function<QByteArray()>());
    s_instance = NULL;
}

VirtualConsole* VirtualConsole::instance()
{
    return s_instance;
}

void VirtualConsole::applyToolbarLabelMode()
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
    if (m_editButton)
        m_editButton->setToolButtonStyle(style);
}

Doc *VirtualConsole::getDoc()
{
    return m_doc;
}

quint32 VirtualConsole::newWidgetId()
{
    /* This results in an endless loop if there are UINT_MAX-1 widgets. That,
       however, seems a bit unlikely. */
    while (m_widgetsMap.contains(m_latestWidgetId) ||
           m_latestWidgetId == VCWidget::invalidId())
    {
        m_latestWidgetId++;
    }

    return m_latestWidgetId;
}

/*****************************************************************************
 * Properties
 *****************************************************************************/

VCProperties VirtualConsole::properties() const
{
    return m_properties;
}

void VirtualConsole::syncGrandMasterInput()
{
    /* The engine keeps the show's Grand Master input free of this
       computer's console keys (Surfaces S3): it is told where it is. */
    if (m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return;
    const quint32 universe = m_properties.grandMasterInputUniverse();
    const quint32 channel = m_properties.grandMasterInputChannel();
    m_doc->inputOutputMap()->setShowGrandMasterInput(
        universe, universe == InputOutputMap::invalidUniverse() || channel == QLCChannel::invalid()
                      ? QLCChannel::invalid() : (channel & 0xFFFF));
}

void VirtualConsole::clearGrandMasterInput()
{
    if (m_properties.grandMasterInputUniverse() == InputOutputMap::invalidUniverse())
        return;
    m_properties.setGrandMasterInputSource(InputOutputMap::invalidUniverse(), QLCChannel::invalid());
    syncGrandMasterInput();
    m_doc->setModified();
}

void VirtualConsole::dropGrandMasterOnAButton()
{
    /* The show's Grand Master input on a button (board Q368: a slider or a
       knob only): a press would jump the stage to full, its release to
       black. A show saved with one loads without it, and the Board Log and
       the footer say why. */
    const quint32 universe = m_properties.grandMasterInputUniverse();
    if (universe == InputOutputMap::invalidUniverse() || m_doc->deskRecord() == nullptr)
        return;
    const quint32 channel = m_properties.grandMasterInputChannel() & 0xFFFF;
    const QString refusal = m_doc->deskRecord()->grandMasterRefusal(universe, channel);
    if (refusal.isEmpty())
        return;
    ControlMap *cm = m_doc->controlMap();
    const QString name = cm != nullptr ? cm->controlName(universe, channel)
                                       : tr("channel %1").arg(channel + 1);
    m_properties.setGrandMasterInputSource(InputOutputMap::invalidUniverse(), QLCChannel::invalid());
    syncGrandMasterInput();
    m_doc->setModified();
    const QString why = tr("The show's Grand Master on %1 dropped: %2 Give it a fader in File "
                           "\u25b8 Control Surfaces\u2026 \u25b8 All Surfaces \u25b8 Options.").arg(name, refusal);
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, why);
    emit grandMasterDropped(why);
}

void VirtualConsole::restoreGrandMasterInput(quint32 universe, quint32 channel)
{
    m_properties.setGrandMasterInputSource(universe, channel);
    syncGrandMasterInput();
    m_doc->setModified();
}

/*****************************************************************************
 * Selected widget
 *****************************************************************************/

void VirtualConsole::setEditAction(VirtualConsole::EditAction action)
{
    m_editAction = action;
}

VirtualConsole::EditAction VirtualConsole::editAction() const
{
    return m_editAction;
}

const QList <VCWidget*> VirtualConsole::selectedWidgets() const
{
    return m_selectedWidgets;
}

void VirtualConsole::setWidgetSelected(VCWidget* widget, bool select)
{
    Q_ASSERT(widget != NULL);

    if (select == false)
    {
        m_selectedWidgets.removeAll(widget);
        widget->update();
    }
    else if (select == true && m_selectedWidgets.indexOf(widget) == -1)
    {
        m_selectedWidgets.append(widget);
        widget->update();
    }

    /* Enable or disable actions */
    updateActions();
}

bool VirtualConsole::isWidgetSelected(VCWidget* widget) const
{
    if (widget == NULL || m_selectedWidgets.indexOf(widget) == -1)
        return false;
    else
        return true;
}

void VirtualConsole::clearWidgetSelection()
{
    /* Get a copy of selected widget list */
    QList <VCWidget*> widgets(m_selectedWidgets);

    /* Clear the list so isWidgetSelected() returns false for all widgets */
    m_selectedWidgets.clear();

    /* Update all widgets to clear the selection frame around them */
    QListIterator <VCWidget*> it(widgets);
    while (it.hasNext() == true)
        it.next()->update();

    /* Enable or disable actions */
    updateActions();
}

void VirtualConsole::reselectWidgets()
{
    QList <VCWidget*> widgets(m_selectedWidgets);
    clearWidgetSelection();
    foreach (VCWidget* w, widgets)
        setWidgetSelected(w, true);
}

/*****************************************************************************
 * Actions, menu- and toolbar
 *****************************************************************************/

QMenu* VirtualConsole::addMenu() const
{
    return m_addMenu;
}

QMenu* VirtualConsole::buildEmptyCanvasMenu()
{
    QMenu* menu = new QMenu();
    ContextMenu cm(menu);
    // The bottom frame's own: Add ▸ (a copy of m_addMenu, owned by this
    // menu, so it goes with it).
    Q_ASSERT(contents() != NULL);
    if (QMenu* add = contents()->customMenu(menu))
    {
        add->setObjectName(QStringLiteral("vcWidgetOwnMenu"));
        cm.add(ContextMenu::Place, add->menuAction());
    }
    cm.add(ContextMenu::Kind, m_bgMenu->menuAction());
    cm.add(ContextMenu::Kind, m_fgMenu->menuAction());
    cm.add(ContextMenu::Kind, m_fontMenu->menuAction());
    cm.add(ContextMenu::Edit, m_editPasteAction);
    cm.finish();
    return menu;
}

QMenu* VirtualConsole::buildWidgetMenu()
{
    QMenu* menu = new QMenu();
    if (m_selectedWidgets.isEmpty())
        return menu;
    ContextMenu cm(menu);
    /* The widget's own on top: a frame's Add ▸, a button's Icon ▸. Made
       for this menu and owned by it, so it goes with it. */
    if (QMenu* own = m_selectedWidgets.last()->customMenu(menu))
    {
        own->setObjectName(QStringLiteral("vcWidgetOwnMenu"));
        cm.add(ContextMenu::Place, own->menuAction());
    }
    /* Its editor: the default (a double-click does the same) */
    cm.add(ContextMenu::Open, m_editPropertiesAction);
    menu->setDefaultAction(m_editPropertiesAction);
    /* What a widget does: P7's swap, where it can; its looks; its place in
       the stack */
    if (m_editSwapAction->isEnabled())
        cm.add(ContextMenu::Kind, m_editSwapAction);
    cm.add(ContextMenu::Kind, m_bgMenu->menuAction());
    cm.add(ContextMenu::Kind, m_fgMenu->menuAction());
    cm.add(ContextMenu::Kind, m_fontMenu->menuAction());
    cm.add(ContextMenu::Kind, m_frameMenu->menuAction());
    cm.add(ContextMenu::Kind, m_stackMenu->menuAction());
    /* The clipboard and its name */
    cm.add(ContextMenu::Edit, m_editCutAction);
    cm.add(ContextMenu::Edit, m_editCopyAction);
    cm.add(ContextMenu::Edit, m_editPasteAction);
    cm.add(ContextMenu::Edit, m_editRenameAction);
    /* Delete, last: it asks first */
    cm.add(ContextMenu::Remove, m_editDeleteAction);
    cm.finish();
    return menu;
}

void VirtualConsole::initActions()
{
    /* Add menu actions */
    m_addButtonAction = new QAction(QIcon(":/button.png"), tr("New Button"), this);
    m_addButtonAction->setObjectName(QStringLiteral("vcAddButton"));   // App's ⌘N too
    connect(m_addButtonAction, SIGNAL(triggered(bool)), this, SLOT(slotAddButton()), Qt::QueuedConnection);

    m_addButtonMatrixAction = new QAction(QIcon(":/buttonmatrix.png"), tr("New Button Matrix"), this);
    connect(m_addButtonMatrixAction, SIGNAL(triggered(bool)), this, SLOT(slotAddButtonMatrix()), Qt::QueuedConnection);

    m_addSliderAction = new QAction(QIcon(":/slider.png"), tr("New Slider"), this);
    connect(m_addSliderAction, SIGNAL(triggered(bool)), this, SLOT(slotAddSlider()), Qt::QueuedConnection);

    m_addSliderMatrixAction = new QAction(QIcon(":/slidermatrix.png"), tr("New Slider Matrix"), this);
    connect(m_addSliderMatrixAction, SIGNAL(triggered(bool)), this, SLOT(slotAddSliderMatrix()), Qt::QueuedConnection);

    m_addKnobAction = new QAction(QIcon(":/knob.png"), tr("New Knob"), this);
    connect(m_addKnobAction, SIGNAL(triggered(bool)), this, SLOT(slotAddKnob()), Qt::QueuedConnection);

    m_addSpeedDialAction = new QAction(QIcon(":/speed.png"), tr("New Speed Dial"), this);
    connect(m_addSpeedDialAction, SIGNAL(triggered(bool)), this, SLOT(slotAddSpeedDial()), Qt::QueuedConnection);

    m_addXYPadAction = new QAction(QIcon(":/xypad.png"), tr("New XY Pad"), this);
    connect(m_addXYPadAction, SIGNAL(triggered(bool)), this, SLOT(slotAddXYPad()), Qt::QueuedConnection);

    m_addCueListAction = new QAction(QIcon(":/cuelist.png"), tr("New Cue List"), this);
    connect(m_addCueListAction, SIGNAL(triggered(bool)), this, SLOT(slotAddCueList()), Qt::QueuedConnection);

    m_addFrameAction = new QAction(QIcon(":/frame.png"), tr("New Frame"), this);
    connect(m_addFrameAction, SIGNAL(triggered(bool)), this, SLOT(slotAddFrame()), Qt::QueuedConnection);

    m_addSoloFrameAction = new QAction(QIcon(":/soloframe.png"), tr("New Solo Frame"), this);
    connect(m_addSoloFrameAction, SIGNAL(triggered(bool)), this, SLOT(slotAddSoloFrame()), Qt::QueuedConnection);

    m_addLabelAction = new QAction(QIcon(":/label.png"), tr("New Label"), this);
    connect(m_addLabelAction, SIGNAL(triggered(bool)), this, SLOT(slotAddLabel()), Qt::QueuedConnection);

    m_addAudioTriggersAction = new QAction(QIcon(":/audioinput.png"), tr("New Audio Triggers"), this);
    connect(m_addAudioTriggersAction, SIGNAL(triggered(bool)), this, SLOT(slotAddAudioTriggers()), Qt::QueuedConnection);

    m_addClockAction = new QAction(QIcon(":/clock.png"), tr("New Clock"), this);
    connect(m_addClockAction, SIGNAL(triggered(bool)), this, SLOT(slotAddClock()), Qt::QueuedConnection);

    m_addAnimationAction = new QAction(QIcon(":/animation.png"), tr("New Animation"), this);
    connect(m_addAnimationAction, SIGNAL(triggered(bool)), this, SLOT(slotAddAnimation()), Qt::QueuedConnection);

    m_addShowControlAction = new QAction(QIcon(":/show.png"), tr("New Show Control"), this);
    connect(m_addShowControlAction, SIGNAL(triggered(bool)), this, SLOT(slotAddShowControl()), Qt::QueuedConnection);

    m_addCueRunnerAction = new QAction(QIcon(":/chaser.png"), tr("New Cue Runner"), this);
    m_addCueRunnerAction->setObjectName(QStringLiteral("vcAddCueRunner"));
    m_addCueRunnerAction->setToolTip(tr("A Cue Runner: the Show Tree's GO, Sub GO and what changes, for the current "
                                        "production or one cue list"));
    connect(m_addCueRunnerAction, SIGNAL(triggered(bool)), this, SLOT(slotAddCueRunner()), Qt::QueuedConnection);

    m_addHazardsAction = new QAction(QIcon(":/laser.svg"), tr("New Hazards"), this);
    m_addHazardsAction->setObjectName(QStringLiteral("vcAddHazards"));
    m_addHazardsAction->setToolTip(tr("The show's hazards and their spotters, as on the Run tab, and Lock Out Hazards. "
                                      "It never arms, fires or unlocks one."));
    connect(m_addHazardsAction, SIGNAL(triggered(bool)), this, SLOT(slotAddHazards()), Qt::QueuedConnection);

    /* Put add actions under the same group */
    m_addActionGroup = new QActionGroup(this);
    m_addActionGroup->setExclusive(false);
    m_addActionGroup->addAction(m_addButtonAction);
    m_addActionGroup->addAction(m_addButtonMatrixAction);
    m_addActionGroup->addAction(m_addSliderAction);
    m_addActionGroup->addAction(m_addSliderMatrixAction);
    m_addActionGroup->addAction(m_addKnobAction);
    m_addActionGroup->addAction(m_addSpeedDialAction);
    m_addActionGroup->addAction(m_addXYPadAction);
    m_addActionGroup->addAction(m_addCueListAction);
    m_addActionGroup->addAction(m_addFrameAction);
    m_addActionGroup->addAction(m_addSoloFrameAction);
    m_addActionGroup->addAction(m_addLabelAction);
    m_addActionGroup->addAction(m_addAudioTriggersAction);
    m_addActionGroup->addAction(m_addClockAction);
    m_addActionGroup->addAction(m_addAnimationAction);
    m_addActionGroup->addAction(m_addShowControlAction);
    m_addActionGroup->addAction(m_addCueRunnerAction);
    m_addActionGroup->addAction(m_addHazardsAction);

    /* Tools menu actions */
    m_toolsSettingsAction = new QAction(QIcon(":/configure.png"), tr("Virtual Console Settings"), this);
    connect(m_toolsSettingsAction, SIGNAL(triggered(bool)), this, SLOT(slotToolsSettings()));
    // Prevent this action from ending up to the application menu on OSX
    // and crashing the app after VC window is closed.
    m_toolsSettingsAction->setMenuRole(QAction::NoRole);

    m_functionWizardAction = new QAction(QIcon(":/wizard.png"), tr("VC Fixture Widget Wizard"), this);
    connect(m_functionWizardAction, SIGNAL(triggered(bool)), this, SLOT(slotWizard()));

    /* Edit menu actions */
    m_editCutAction = new QAction(QIcon(":/editcut.png"), tr("Cut"), this);
    m_editCutAction->setObjectName(QStringLiteral("vcCut"));
    connect(m_editCutAction, SIGNAL(triggered(bool)), this, SLOT(slotEditCut()));

    m_editCopyAction = new QAction(QIcon(":/editcopy.png"), tr("Copy"), this);
    m_editCopyAction->setObjectName(QStringLiteral("vcCopy"));
    connect(m_editCopyAction, SIGNAL(triggered(bool)), this, SLOT(slotEditCopy()));

    m_editPasteAction = new QAction(QIcon(":/editpaste.png"), tr("Paste"), this);
    m_editPasteAction->setObjectName(QStringLiteral("vcPaste"));
    m_editPasteAction->setEnabled(false);
    connect(m_editPasteAction, SIGNAL(triggered(bool)), this, SLOT(slotEditPaste()));

    // It asks first: "Delete Widget…" (updateActions() counts them).
    m_editDeleteAction = new QAction(QIcon(":/editdelete.png"), ContextMenus::deleteWidgetsText(1), this);
    m_editDeleteAction->setObjectName(QStringLiteral("vcDelete"));
    connect(m_editDeleteAction, SIGNAL(triggered(bool)), this, SLOT(slotEditDelete()));

    /* P7: a VC Cue List of a Show Tree list <-> a Cue Runner, in place. */
    m_editSwapAction = new QAction(QIcon(":/chaser.png"), tr("Swap Widget (Cue List ⇄ Cue Runner)"), this);
    m_editSwapAction->setObjectName(QStringLiteral("vcSwapWidget"));
    m_editSwapAction->setToolTip(tr("Replace the selected Cue List with a Cue Runner playing the same cue list "
                                    "(or the other way round), where it is"));
    m_editSwapAction->setEnabled(false);
    connect(m_editSwapAction, &QAction::triggered, this, [this]() {
        if (m_selectedWidgets.count() == 1)
            swapWidget(m_selectedWidgets.first());
    });

    m_editPropertiesAction = new QAction(QIcon(":/edit.png"), tr("Widget Properties…"), this);
    m_editPropertiesAction->setObjectName(QStringLiteral("vcWidgetProperties"));
    connect(m_editPropertiesAction, SIGNAL(triggered(bool)), this, SLOT(slotEditProperties()));

    // A dialog: "Rename…", the canon's one name for it (ContextMenus).
    m_editRenameAction = new QAction(QIcon(":/editclear.png"), ContextMenus::renameText(true), this);
    m_editRenameAction->setObjectName(QStringLiteral("vcRename"));
    connect(m_editRenameAction, SIGNAL(triggered(bool)), this, SLOT(slotEditRename()));

    /* Put edit actions under the same group */
    m_editActionGroup = new QActionGroup(this);
    m_editActionGroup->setExclusive(false);
    m_editActionGroup->addAction(m_editCutAction);
    m_editActionGroup->addAction(m_editCopyAction);
    m_editActionGroup->addAction(m_editPasteAction);
    m_editActionGroup->addAction(m_editDeleteAction);
    m_editActionGroup->addAction(m_editPropertiesAction);
    m_editActionGroup->addAction(m_editRenameAction);

    /* Background menu actions */
    m_bgColorAction = new QAction(QIcon(":/color.png"), tr("Background Colour"), this);
    connect(m_bgColorAction, SIGNAL(triggered(bool)), this, SLOT(slotBackgroundColor()));

    m_bgImageAction = new QAction(QIcon(":/image.png"), tr("Background Image"), this);
    connect(m_bgImageAction, SIGNAL(triggered(bool)), this, SLOT(slotBackgroundImage()));

    m_bgDefaultAction = new QAction(QIcon(":/undo.png"), tr("Default"), this);
    connect(m_bgDefaultAction, SIGNAL(triggered(bool)), this, SLOT(slotBackgroundNone()));

    /* Put BG actions under the same group */
    m_bgActionGroup = new QActionGroup(this);
    m_bgActionGroup->setExclusive(false);
    m_bgActionGroup->addAction(m_bgColorAction);
    m_bgActionGroup->addAction(m_bgImageAction);
    m_bgActionGroup->addAction(m_bgDefaultAction);

    /* Foreground menu actions */
    m_fgColorAction = new QAction(QIcon(":/fontcolor.png"), tr("Font Colour"), this);
    connect(m_fgColorAction, SIGNAL(triggered(bool)), this, SLOT(slotForegroundColor()));

    m_fgDefaultAction = new QAction(QIcon(":/undo.png"), tr("Default"), this);
    connect(m_fgDefaultAction, SIGNAL(triggered(bool)), this, SLOT(slotForegroundNone()));

    /* Put FG actions under the same group */
    m_fgActionGroup = new QActionGroup(this);
    m_fgActionGroup->setExclusive(false);
    m_fgActionGroup->addAction(m_fgColorAction);
    m_fgActionGroup->addAction(m_fgDefaultAction);

    /* Font menu actions */
    m_fontAction = new QAction(QIcon(":/fonts.png"), tr("Font"), this);
    connect(m_fontAction, SIGNAL(triggered(bool)), this, SLOT(slotFont()));

    m_resetFontAction = new QAction(QIcon(":/undo.png"), tr("Default"), this);
    connect(m_resetFontAction, SIGNAL(triggered(bool)), this, SLOT(slotResetFont()));

    /* Put font actions under the same group */
    m_fontActionGroup = new QActionGroup(this);
    m_fontActionGroup->setExclusive(false);
    m_fontActionGroup->addAction(m_fontAction);
    m_fontActionGroup->addAction(m_resetFontAction);

    /* Frame menu actions */
    m_frameSunkenAction = new QAction(QIcon(":/framesunken.png"), tr("Sunken"), this);
    connect(m_frameSunkenAction, SIGNAL(triggered(bool)), this, SLOT(slotFrameSunken()));

    m_frameRaisedAction = new QAction(QIcon(":/frameraised.png"), tr("Raised"), this);
    connect(m_frameRaisedAction, SIGNAL(triggered(bool)), this, SLOT(slotFrameRaised()));

    m_frameNoneAction = new QAction(QIcon(":/framenone.png"), tr("None"), this);
    connect(m_frameNoneAction, SIGNAL(triggered(bool)), this, SLOT(slotFrameNone()));

    /* Put frame actions under the same group */
    m_frameActionGroup = new QActionGroup(this);
    m_frameActionGroup->setExclusive(false);
    m_frameActionGroup->addAction(m_frameRaisedAction);
    m_frameActionGroup->addAction(m_frameSunkenAction);
    m_frameActionGroup->addAction(m_frameNoneAction);

    /* Stacking menu actions */
    m_stackingRaiseAction = new QAction(QIcon(":/up.png"), tr("Bring to Front"), this);
    connect(m_stackingRaiseAction, SIGNAL(triggered(bool)), this, SLOT(slotStackingRaise()));

    m_stackingLowerAction = new QAction(QIcon(":/down.png"), tr("Send to Back"), this);
    connect(m_stackingLowerAction, SIGNAL(triggered(bool)), this, SLOT(slotStackingLower()));

    /* Put stacking actions under the same group */
    m_stackingActionGroup = new QActionGroup(this);
    m_stackingActionGroup->setExclusive(false);
    m_stackingActionGroup->addAction(m_stackingRaiseAction);
    m_stackingActionGroup->addAction(m_stackingLowerAction);
}

void VirtualConsole::initMenuBar()
{
    /* Add menu */
    m_addMenu = new QMenu(this);
    m_addMenu->setTitle(tr("&Add"));
    m_addMenu->addAction(m_addButtonAction);
    m_addMenu->addAction(m_addButtonMatrixAction);
    m_addMenu->addSeparator();
    m_addMenu->addAction(m_addSliderAction);
    m_addMenu->addAction(m_addSliderMatrixAction);
    m_addMenu->addAction(m_addKnobAction);
    m_addMenu->addAction(m_addSpeedDialAction);
    m_addMenu->addSeparator();
    m_addMenu->addAction(m_addXYPadAction);
    m_addMenu->addAction(m_addCueListAction);
    m_addMenu->addAction(m_addCueRunnerAction);
    m_addMenu->addAction(m_addHazardsAction);
    m_addMenu->addAction(m_addAnimationAction);
    m_addMenu->addAction(m_addAudioTriggersAction);
    m_addMenu->addSeparator();
    m_addMenu->addAction(m_addFrameAction);
    m_addMenu->addAction(m_addSoloFrameAction);
    m_addMenu->addAction(m_addLabelAction);
    m_addMenu->addAction(m_addClockAction);
    m_addMenu->addAction(m_addShowControlAction);

    /* The right-click menus' submenus (buildWidgetMenu() lays them out by
       the canon, the widget's own on top and Delete last: UX-79) */
    m_bgMenu = new QMenu(this);
    m_bgMenu->setTitle(tr("&Background"));
    m_bgMenu->setObjectName(QStringLiteral("vcBackgroundMenu"));
    m_bgMenu->addAction(m_bgColorAction);
    m_bgMenu->addAction(m_bgImageAction);
    m_bgMenu->addAction(m_bgDefaultAction);

    m_fgMenu = new QMenu(this);
    m_fgMenu->setTitle(tr("&Foreground"));
    m_fgMenu->setObjectName(QStringLiteral("vcForegroundMenu"));
    m_fgMenu->addAction(m_fgColorAction);
    m_fgMenu->addAction(m_fgDefaultAction);

    m_fontMenu = new QMenu(this);
    m_fontMenu->setTitle(tr("F&ont"));
    m_fontMenu->setObjectName(QStringLiteral("vcFontMenu"));
    m_fontMenu->addAction(m_fontAction);
    m_fontMenu->addAction(m_resetFontAction);

    m_frameMenu = new QMenu(this);
    m_frameMenu->setTitle(tr("F&rame"));
    m_frameMenu->setObjectName(QStringLiteral("vcFrameMenu"));
    m_frameMenu->addAction(m_frameSunkenAction);
    m_frameMenu->addAction(m_frameRaisedAction);
    m_frameMenu->addAction(m_frameNoneAction);

    m_stackMenu = new QMenu(this);
    m_stackMenu->setTitle(tr("Stacking &Order"));
    m_stackMenu->setObjectName(QStringLiteral("vcStackingMenu"));
    m_stackMenu->addAction(m_stackingRaiseAction);
    m_stackMenu->addAction(m_stackingLowerAction);

    /* Toolbar */
    m_toolbar = new QToolBar(this);
    // Matches the app-wide 20x20 toolbar convention (was the outlier at
    // 26x26 — see fixturemanager.cpp's initToolBar for the full reasoning).
    m_toolbar->setIconSize(QSize(20, 20));
    m_contentsLayout->addWidget(m_toolbar);
    // On show in the main window's top bar while this is the current tab
    // (hidden there in Operate, as here).
    MainBar::registerTabTools(this, m_toolbar);

    // "Add" consolidates the New Button/Slider/…/Frame actions that used to
    // be spelled out as fourteen separate toolbar buttons — reuses m_addMenu
    // as-is (same QActions/order/separators already built above for the
    // menu bar's own "&Add" entry and for VCFrame::customMenu()'s
    // right-click submenu), so this also newly exposes Programmer Frame and
    // Show control from the toolbar (previously menu-only). Placed first —
    // leftmost/primary action on the toolbar.
    m_addButton = new QToolButton(m_toolbar);
    m_addButton->setText(tr("Add"));
    m_addButton->setIcon(QIcon(":/edit_add.png"));
    m_addButton->setPopupMode(QToolButton::InstantPopup);
    m_addButton->setMenu(m_addMenu);
    m_toolbar->addWidget(m_addButton);
    m_toolbar->addSeparator();

    // "Edit" consolidates the per-widget Cut/Copy/Paste/Delete/Properties/
    // Rename/stacking/background/font actions that used to be twelve
    // separate toolbar buttons. Same QActions (same keyboard shortcuts —
    // Ctrl+X/C/V, Delete, Ctrl+E — still fire regardless of which menu the
    // action is parked in), just reachable from one dropdown. Entries stay
    // individually enabled/disabled by the existing selection logic
    // (updateActions()) exactly as before, so with nothing selected the
    // menu still opens — Paste/Background/Font remain usable against the
    // canvas itself — but Cut/Copy/Delete/Properties/Rename/stacking show
    // up grayed out rather than as always-present toolbar clutter.
    m_editButton = new QToolButton(m_toolbar);
    m_editButton->setText(tr("Edit"));
    m_editButton->setIcon(QIcon(":/edit.png"));
    m_editButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *editButtonMenu = new QMenu(m_editButton);
    editButtonMenu->addAction(m_editCutAction);
    editButtonMenu->addAction(m_editCopyAction);
    editButtonMenu->addAction(m_editPasteAction);
    editButtonMenu->addSeparator();
    editButtonMenu->addAction(m_editDeleteAction);
    editButtonMenu->addSeparator();
    editButtonMenu->addAction(m_editPropertiesAction);
    editButtonMenu->addAction(m_editRenameAction);
    editButtonMenu->addSeparator();
    editButtonMenu->addAction(m_stackingRaiseAction);
    editButtonMenu->addAction(m_stackingLowerAction);
    editButtonMenu->addSeparator();
    editButtonMenu->addAction(m_bgColorAction);
    editButtonMenu->addAction(m_bgImageAction);
    editButtonMenu->addAction(m_fgColorAction);
    editButtonMenu->addAction(m_fontAction);
    m_editButton->setMenu(editButtonMenu);
    m_toolbar->addWidget(m_editButton);

    m_toolbar->addSeparator();
    m_toolbar->addAction(m_functionWizardAction);
    m_toolbar->addAction(m_toolsSettingsAction);

    m_designTools = m_toolbar->actions();
    initSearch();

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();

    // No local Run/Stop toggle here — App::m_modeToggleAction (the global
    // "Operate"/"Design" button, always visible on App's own top bar in
    // every tab and every mode) already covers this; a second VC-local
    // toggle driving the exact same Doc::mode() was redundant.
}

void VirtualConsole::updateActions()
{
    /* Delete names what it deletes, and asks first */
    m_editDeleteAction->setText(ContextMenus::deleteWidgetsText(qMax(1, int(m_selectedWidgets.count()))));

    /* When selected widgets is empty, all actions go to main draw area. */
    if (m_selectedWidgets.isEmpty() == true)
    {
        /* Enable widget additions to draw area */
        m_addActionGroup->setEnabled(true);

        /* Disable edit actions that can't be allowed for draw area */
        m_editCutAction->setEnabled(false);
        m_editCopyAction->setEnabled(false);
        m_editDeleteAction->setEnabled(false);
        m_editRenameAction->setEnabled(false);
        m_editPropertiesAction->setEnabled(false);
        m_editSwapAction->setEnabled(false);

        /* All the rest are disabled for draw area, except BG & font */
        m_frameActionGroup->setEnabled(false);
        m_stackingActionGroup->setEnabled(false);

        /* Enable paste to draw area if there's something to paste */
        if (m_clipboard.isEmpty() == true)
            m_editPasteAction->setEnabled(false);
        else
            m_editPasteAction->setEnabled(true);
    }
    else
    {
        /* Enable edit actions for other widgets */
        m_editCutAction->setEnabled(true);
        m_editCopyAction->setEnabled(true);
        m_editDeleteAction->setEnabled(true);
        m_editRenameAction->setEnabled(true);
        m_editPropertiesAction->setEnabled(true);
        m_editSwapAction->setEnabled(m_selectedWidgets.count() == 1
                                     && (m_selectedWidgets.first()->type() == VCWidget::CueRunnerWidget
                                         || (m_selectedWidgets.first()->type() == VCWidget::CueListWidget
                                             && m_doc->showTree()->productionOfChaser(
                                                    qobject_cast<VCCueList *>(m_selectedWidgets.first())->chaserID())
                                                != ShowTree::invalidId())));

        /* Enable all common properties */
        m_bgActionGroup->setEnabled(true);
        m_fgActionGroup->setEnabled(true);
        m_fontActionGroup->setEnabled(true);
        m_frameActionGroup->setEnabled(true);
        m_stackingActionGroup->setEnabled(true);

        /* Check, whether the last selected widget can hold children */
        if (m_selectedWidgets.last()->allowChildren() == true)
        {
            /* Enable paste for widgets that can hold children */
            if (m_clipboard.isEmpty() == true)
                m_editPasteAction->setEnabled(false);
            else
                m_editPasteAction->setEnabled(true);

            /* Enable also new additions */
            m_addActionGroup->setEnabled(true);
        }
        else
        {
            /* No pasted children possible */
            m_editPasteAction->setEnabled(false);
        }
    }

    if (contents()->children().count() == 0)
        m_latestWidgetId = 0;
}

/*****************************************************************************
 * Add menu callbacks
 *****************************************************************************/

VCWidget* VirtualConsole::closestParent() const
{
    /* If nothing is selected, return the bottom-most contents frame */
    if (m_selectedWidgets.isEmpty() == true)
        return contents();

    /* Find the next VCWidget in the hierarchy that accepts children */
    VCWidget* widget = m_selectedWidgets.last();
    while (widget != NULL)
    {
        if (widget->allowChildren() == true)
            return widget;
        else
            widget = qobject_cast<VCWidget*> (widget->parentWidget());
    }

    return NULL;
}

void VirtualConsole::connectWidgetToParent(VCWidget *widget, VCWidget *parent)
{
    if (parent->type() == VCWidget::FrameWidget
            || parent->type() == VCWidget::SoloFrameWidget)
    {
        VCFrame *frame = qobject_cast<VCFrame *>(parent);
        if (frame != NULL)
        {
            widget->setPage(frame->currentPage());
            frame->addWidgetToPageMap(widget);
        }
    }
    else
        widget->setPage(0);

    if (widget->type() == VCWidget::SliderWidget)
    {
        VCSlider *slider = qobject_cast<VCSlider *>(widget);
        if (slider != NULL)
        {
            connect(slider, SIGNAL(submasterValueChanged(qreal)),
                    parent, SLOT(slotSubmasterValueChanged(qreal)));
        }
    }
}

void VirtualConsole::disconnectWidgetFromParent(VCWidget *widget, VCWidget *parent)
{
    if (parent->type() == VCWidget::FrameWidget
            || parent->type() == VCWidget::SoloFrameWidget)
    {
        VCFrame *frame = qobject_cast<VCFrame *>(parent);
        if (frame != NULL)
            frame->removeWidgetFromPageMap(widget);
    }

    if (widget->type() == VCWidget::SliderWidget)
    {
        VCSlider *slider = qobject_cast<VCSlider *>(widget);
        if (slider != NULL)
        {
            disconnect(slider, SIGNAL(submasterValueChanged(qreal)),
                       parent, SLOT(slotSubmasterValueChanged(qreal)));
        }
    }
}

void VirtualConsole::slotAddButton()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCButton* button = new VCButton(parent, m_doc);
    setupWidget(button, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddButtonMatrix()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    AddVCButtonMatrix abm(this, m_doc);
    if (abm.exec() == QDialog::Rejected)
        return;

    int h = abm.horizontalCount();
    int v = abm.verticalCount();
    int sz = abm.buttonSize();

    VCFrame* frame = NULL;
    if (abm.frameStyle() == AddVCButtonMatrix::NormalFrame)
        frame = new VCFrame(parent, m_doc);
    else
        frame = new VCSoloFrame(parent, m_doc);
    Q_ASSERT(frame != NULL);
    addWidgetInMap(frame);
    frame->setHeaderVisible(false);
    connectWidgetToParent(frame, parent);

    // Resize the parent frame to fit the buttons nicely and toggle resizing off
    frame->resize(QSize((h * sz) + 20, (v * sz) + 20));
    frame->setAllowResize(false);

    for (int y = 0; y < v; y++)
    {
        for (int x = 0; x < h; x++)
        {
            VCButton* button = new VCButton(frame, m_doc);
            Q_ASSERT(button != NULL);
            addWidgetInMap(button);
            connectWidgetToParent(button, frame);
            button->move(QPoint(10 + (x * sz), 10 + (y * sz)));
            button->resize(QSize(sz, sz));
            button->show();

            int index = (y * h) + x;
            if (index < abm.functions().size())
            {
                quint32 fid = abm.functions().at(index);
                Function* function = m_doc->function(fid);
                if (function != NULL)
                {
                    button->setFunction(fid);
                    button->setCaption(function->name());
                }
            }
        }
    }

    // Show the frame after adding buttons to prevent flickering
    frame->show();
    frame->move(parent->lastClickPoint());
    frame->setAllowChildren(false); // Don't allow more children
    clearWidgetSelection();
    setWidgetSelected(frame, true);
    m_doc->setModified();
}

void VirtualConsole::slotAddSlider()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCSlider* slider = new VCSlider(parent, m_doc);
    slider->setCatchValues(true);   // pick-up on for a new fader (Q299); loaded ones keep theirs
    setupWidget(slider, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddSliderMatrix()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    AddVCSliderMatrix avsm(this);
    if (avsm.exec() == QDialog::Rejected)
        return;

    int width = avsm.width();
    int height = avsm.height();
    int count = avsm.amount();

    VCFrame* frame = new VCFrame(parent, m_doc);
    Q_ASSERT(frame != NULL);
    addWidgetInMap(frame);
    frame->setHeaderVisible(false);
    connectWidgetToParent(frame, parent);

    // Resize the parent frame to fit the sliders nicely
    frame->resize(QSize((count * width) + 20, height + 20));
    frame->setAllowResize(false);

    for (int i = 0; i < count; i++)
    {
        VCSlider* slider = new VCSlider(frame, m_doc);
        slider->setCatchValues(true);
        Q_ASSERT(slider != NULL);
        addWidgetInMap(slider);
        connectWidgetToParent(slider, frame);
        slider->move(QPoint(10 + (width * i), 10));
        slider->resize(QSize(width, height));
        slider->show();
    }

    // Show the frame after adding buttons to prevent flickering
    frame->show();
    frame->move(parent->lastClickPoint());
    frame->setAllowChildren(false); // Don't allow more children
    clearWidgetSelection();
    setWidgetSelected(frame, true);
    m_doc->setModified();
}

void VirtualConsole::slotAddKnob()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCSlider* knob = new VCSlider(parent, m_doc);
    knob->setCatchValues(true);     // an absolute knob is picked up too (Q299)
    setupWidget(knob, parent);
    knob->resize(QSize(60, 90));
    knob->setWidgetStyle(VCSlider::WKnob);
    knob->setCaption(tr("Knob %1").arg(knob->id()));
    m_doc->setModified();
}

void VirtualConsole::slotAddSpeedDial()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCSpeedDial* dial = new VCSpeedDial(parent, m_doc);
    setupWidget(dial, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddXYPad()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCXYPad* xypad = new VCXYPad(parent, m_doc);
    setupWidget(xypad, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddCueList()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCCueList* cuelist = new VCCueList(parent, m_doc);
    setupWidget(cuelist, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddFrame()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCFrame* frame = new VCFrame(parent, m_doc, true);
    setupWidget(frame, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddSoloFrame()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCSoloFrame* soloframe = new VCSoloFrame(parent, m_doc, true);
    setupWidget(soloframe, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddLabel()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCLabel* label = new VCLabel(parent, m_doc);
    setupWidget(label, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddAudioTriggers()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCAudioTriggers* triggers = new VCAudioTriggers(parent, m_doc);
    setupWidget(triggers, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddClock()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCClock* clock = new VCClock(parent, m_doc);
    setupWidget(clock, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddAnimation()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCMatrix* matrix = new VCMatrix(parent, m_doc);
    setupWidget(matrix, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddShowControl()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCShowControl* sc = new VCShowControl(parent, m_doc);
    setupWidget(sc, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddCueRunner()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCCueRunner* cr = new VCCueRunner(parent, m_doc);
    setupWidget(cr, parent);
    m_doc->setModified();
}

void VirtualConsole::slotAddHazards()
{
    VCWidget* parent(closestParent());
    if (parent == NULL)
        return;

    VCHazards* hz = new VCHazards(parent, m_doc);
    setupWidget(hz, parent);
    m_doc->setModified();
}

bool VirtualConsole::usesShowTree() const
{
    if (m_contents == NULL || m_doc == NULL)
        return false;
    const ShowTreeController *st = m_doc->showTree();
    auto madeByTree = [st](quint32 fid) {
        return st != nullptr && fid != Function::invalidId() && st->isLocked(fid);
    };
    foreach (VCWidget *w, m_contents->findChildren<VCWidget *>())
    {
        if (w->type() == VCWidget::CueRunnerWidget)
            return true;
        if (VCButton *b = qobject_cast<VCButton *>(w))
        {
            if (madeByTree(b->function()))
                return true;
        }
        else if (VCCueList *cl = qobject_cast<VCCueList *>(w))
        {
            if (madeByTree(cl->chaserID()))
                return true;
        }
        else if (VCSlider *sl = qobject_cast<VCSlider *>(w))
        {
            if (sl->sliderMode() == VCSlider::Playback && madeByTree(sl->playbackFunction()))
                return true;
        }
    }
    return false;
}

VCWidget *VirtualConsole::swapWidget(VCWidget *widget)
{
    if (widget == NULL)
        return NULL;
    VCWidget *parent = qobject_cast<VCWidget *>(widget->parentWidget());
    if (parent == NULL)
        return NULL;
    ShowTreeController *st = m_doc->showTree();
    VCWidget *made = NULL;
    if (VCCueList *cl = qobject_cast<VCCueList *>(widget))
    {
        // A Cue List of a Show Tree list: a Cue Runner on that list -- or on
        // the current production when that is what it plays.
        quint32 listId = ShowTree::invalidId();
        const quint32 pid = st->productionOfChaser(cl->chaserID(), &listId);
        if (pid == ShowTree::invalidId())
            return NULL;                // a plain chaser: the Cue List is its widget
        VCCueRunner *cr = new VCCueRunner(parent, m_doc);
        cr->setRunnerSize(CueRunner::List);
        cr->setFollow(pid == st->currentProduction() && st->mainList(pid) == listId
                      ? ShowTree::invalidId() : listId);
        made = cr;
    }
    else if (VCCueRunner *cr = qobject_cast<VCCueRunner *>(widget))
    {
        Chaser *ch = cr->runner()->chaser();
        if (ch == NULL)
            return NULL;
        VCCueList *cl = new VCCueList(parent, m_doc);
        cl->setChaser(ch->id());
        made = cl;
    }
    if (made == NULL)
        return NULL;
    placeWidget(made, parent);
    made->setGeometry(widget->geometry());
    if (!widget->caption().isEmpty())
        made->setCaption(widget->caption());
    made->setPage(widget->page());
    if (VCFrame *frame = qobject_cast<VCFrame *>(parent))
        frame->addWidgetToPageMap(made);
    clearWidgetSelection();
    removeWidget(widget);
    setWidgetSelected(made, true);
    m_doc->setModified();
    return made;
}

/*****************************************************************************
 * Tools menu callbacks
 *****************************************************************************/

void VirtualConsole::slotToolsSettings()
{
    editSettings(this, QString());
}

void VirtualConsole::editSettings(QWidget *parent, const QString &page)
{
    // The hub's Grand Master Set Up… and the like land here: said, not opened.
    if (!ShowLevel::shown(QStringLiteral("vc.settings")))
    {
        ShowLevel::instance()->offer(QStringLiteral("vc.settings"));
        return;
    }
    VCPropertiesEditor vcpe(parent != nullptr ? parent : this, m_properties, m_doc->inputOutputMap());
    if (!page.isEmpty())
        if (QWidget *w = vcpe.m_tab->findChild<QWidget *>(page))
            vcpe.m_tab->setCurrentWidget(w);
    if (vcpe.exec() == QDialog::Accepted)
    {
        m_properties = vcpe.properties();
        syncGrandMasterInput();
        contents()->resize(m_properties.size());
        m_doc->inputOutputMap()->setGrandMasterChannelMode(m_properties.grandMasterChannelMode());
        m_doc->inputOutputMap()->setGrandMasterValueMode(m_properties.grandMasterValueMode());
        if (m_dockArea != NULL)
        {
            m_dockArea->setGrandMasterVisible(m_properties.grandMasterVisible());
            m_dockArea->setGrandMasterInvertedAppearance(m_properties.grandMasterSliderMode());
        }

        QSettings settings;
        settings.setValue(SETTINGS_BUTTON_SIZE, vcpe.buttonSize());
        settings.setValue(SETTINGS_BUTTON_STATUSLED, vcpe.buttonStatusLED());
        settings.setValue(SETTINGS_SLIDER_SIZE, vcpe.sliderSize());
        settings.setValue(SETTINGS_SPEEDDIAL_SIZE, vcpe.speedDialSize());
        settings.setValue(SETTINGS_SPEEDDIAL_VALUE, vcpe.speedDialValue());
        settings.setValue(SETTINGS_XYPAD_SIZE, vcpe.xypadSize());
        settings.setValue(SETTINGS_CUELIST_SIZE, vcpe.cuelistSize());
        settings.setValue(SETTINGS_FRAME_SIZE, vcpe.frameSize());
        settings.setValue(SETTINGS_SOLOFRAME_SIZE, vcpe.soloFrameSize());
        settings.setValue(SETTINGS_AUDIOTRIGGERS_SIZE, vcpe.audioTriggersSize());
        settings.setValue(SETTINGS_RGBMATRIX_SIZE, vcpe.rgbMatrixSize());

        m_doc->setModified();
    }
}

void VirtualConsole::slotWizard()
{
    FunctionWizard fw(this, m_doc);
    if (fw.exec() == QDialog::Accepted){
        m_doc->setModified();
    }
}

/*****************************************************************************
 * Edit menu callbacks
 *****************************************************************************/

void VirtualConsole::slotEditCut()
{
    /* No need to delete widgets in clipboard because they are actually just
       MOVED to another parent during Paste when m_editAction == EditCut.
       Cutting the widgets does nothing to them unless Paste is invoked. */

    /* Make the edit action valid only if there's something to cut */
    if (m_selectedWidgets.size() == 0)
    {
        m_editAction = EditNone;
        m_clipboard.clear();
        m_editPasteAction->setEnabled(false);
    }
    else
    {
        m_editAction = EditCut;
        m_clipboard = m_selectedWidgets;
        m_editPasteAction->setEnabled(true);
    }

    updateActions();
}

void VirtualConsole::slotEditCopy()
{
    /* Make the edit action valid only if there's something to copy */
    if (m_selectedWidgets.size() == 0)
    {
        m_editAction = EditNone;
        m_clipboard.clear();
        m_editPasteAction->setEnabled(false);
    }
    else
    {
        m_editAction = EditCopy;
        m_clipboard = m_selectedWidgets;
        m_editPasteAction->setEnabled(true);
    }
}

void VirtualConsole::slotEditPaste()
{
    if (m_clipboard.size() == 0)
    {
        /* Invalidate the edit action if there's nothing to paste */
        m_editAction = EditNone;
        m_editPasteAction->setEnabled(false);
        return;
    }

    VCWidget* parent;
    VCWidget* widget;
    QRect bounds;

    Q_ASSERT(contents() != NULL);

    /* Select the parent that gets the cut clipboard contents */
    parent = closestParent();

    /* Get the bounding rect for all selected widgets */
    QListIterator <VCWidget*> it(m_clipboard);
    while (it.hasNext() == true)
    {
        widget = it.next();
        Q_ASSERT(widget != NULL);
        bounds = bounds.united(widget->geometry());
    }

    /* Get the upcoming parent's last mouse click point */
    QPoint cp(parent->lastClickPoint());

    if (m_editAction == EditCut)
    {
        it.toFront();
        while (it.hasNext() == true)
        {
            widget = it.next();
            Q_ASSERT(widget != NULL);
            if (widget == parent)
                continue;

            VCWidget* prevParent = qobject_cast<VCWidget*> (widget->parentWidget());
            if (prevParent != NULL)
                disconnectWidgetFromParent(widget, prevParent);

            /* Get widget's relative pos to the bounding rect */
            QPoint p(widget->x() - bounds.x() + cp.x(),
                     widget->y() - bounds.y() + cp.y());

            /* Reparent and move to the correct place */
            widget->setParent(parent);
            connectWidgetToParent(widget, parent);
            widget->move(p);
            widget->show();
        }

        /* Clear clipboard after pasting stuff that was CUT */
        m_clipboard.clear();
        m_editPasteAction->setEnabled(false);
    }
    else if (m_editAction == EditCopy)
    {
        it.toFront();
        while (it.hasNext() == true)
        {
            widget = it.next();
            Q_ASSERT(widget != NULL);
            if (widget == parent)
                continue;

            /* Get widget's relative pos to the bounding rect */
            QPoint p(widget->x() - bounds.x() + cp.x(),
                     widget->y() - bounds.y() + cp.y());

            /* Create a copy and move to correct place */
            VCWidget* copy = widget->createCopy(parent);
            Q_ASSERT(copy != NULL);
            addWidgetInMap(copy);
            connectWidgetToParent(copy, parent);
            copy->move(p);
            copy->show();
        }
    }

    updateActions();
}

void VirtualConsole::slotEditDelete()
{
    QString msg(tr("Do you wish to delete the selected widgets?"));
    QString title(tr("Delete widgets"));
    int result = QMessageBox::question(this, title, msg,
                                       QMessageBox::Yes,
                                       QMessageBox::No);
    if (result == QMessageBox::Yes)
    {
        while (m_selectedWidgets.isEmpty() == false)
        {
            /* Consume the selected list until it is empty and
               delete each widget. */
            VCWidget* widget = m_selectedWidgets.takeFirst();
            m_widgetsMap.remove(widget->id());
            foreach (VCWidget* child, getChildren(widget))
                m_widgetsMap.remove(child->id());
            VCWidget* parent = qobject_cast<VCWidget*> (widget->parentWidget());
            widget->deleteLater();

            if (parent != NULL)
                disconnectWidgetFromParent(widget, parent);

            /* Remove the widget from clipboard as well so that
               deleted widgets won't be pasted anymore anywhere */
            m_clipboard.removeAll(widget);
            m_editPasteAction->setEnabled(false);
        }

        updateActions();
    }
    m_doc->setModified();
}

void VirtualConsole::removeWidget(VCWidget *widget)
{
    if (widget == NULL)
        return;
    m_selectedWidgets.removeAll(widget);
    m_widgetsMap.remove(widget->id());
    foreach (VCWidget* child, getChildren(widget))
        m_widgetsMap.remove(child->id());
    VCWidget* parent = qobject_cast<VCWidget*> (widget->parentWidget());
    widget->deleteLater();
    if (parent != NULL)
        disconnectWidgetFromParent(widget, parent);
    m_clipboard.removeAll(widget);
    updateActions();
    m_doc->setModified();
}

void VirtualConsole::slotEditProperties()
{
    VCWidget* widget;

    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        widget = contents();
    else
        widget = m_selectedWidgets.last();

    if (widget != NULL)
        widget->editProperties();
}

void VirtualConsole::slotEditRename()
{
    if (m_selectedWidgets.isEmpty() == true)
        return;

    bool ok = false;
    QString text(m_selectedWidgets.last()->caption());
    text = QInputDialog::getText(this, tr("Rename widgets"), tr("Caption:"),
                                 QLineEdit::Normal, text, &ok);
    if (ok == true)
    {
        VCWidget* widget;
        foreach (widget, m_selectedWidgets)
            widget->setCaption(text);
    }
}

/*****************************************************************************
 * Background menu callbacks
 *****************************************************************************/

void VirtualConsole::slotBackgroundColor()
{
    QColor color;

    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        color = contents()->backgroundColor();
    else
        color = m_selectedWidgets.last()->backgroundColor();

    color = QColorDialog::getColor(color);
    if (color.isValid() == true)
    {
        if (m_selectedWidgets.isEmpty() == true)
        {
            contents()->setBackgroundColor(color);
        }
        else
        {
            VCWidget* widget;
            foreach (widget, m_selectedWidgets)
                widget->setBackgroundColor(color);
        }
    }
}

void VirtualConsole::slotBackgroundImage()
{
    QString path;

    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        path = contents()->backgroundImage();
    else
        path = m_selectedWidgets.last()->backgroundImage();

    path = QFileDialog::getOpenFileName(this,
                                        tr("Select background image"),
                                        path,
                                        QString("%1 (*.png *.bmp *.jpg *.jpeg *.gif)").arg(tr("Images")));
    if (path.isEmpty() == false)
    {
        if (m_selectedWidgets.isEmpty() == true)
        {
            contents()->setBackgroundImage(path);
        }
        else
        {
            VCWidget* widget;
            foreach (widget, m_selectedWidgets)
                widget->setBackgroundImage(path);
        }
    }
}

void VirtualConsole::slotBackgroundNone()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
    {
        contents()->resetBackgroundColor();
    }
    else
    {
        VCWidget* widget;
        foreach (widget, m_selectedWidgets)
            widget->resetBackgroundColor();
    }
}

/*****************************************************************************
 * Foreground menu callbacks
 *****************************************************************************/

void VirtualConsole::slotForegroundColor()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    QColor color(m_selectedWidgets.last()->foregroundColor());
    color = QColorDialog::getColor(color);
    if (color.isValid() == true)
    {
        VCWidget* widget;
        foreach (widget, m_selectedWidgets)
            widget->setForegroundColor(color);
    }
}

void VirtualConsole::slotForegroundNone()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    VCWidget* widget;
    foreach (widget, m_selectedWidgets)
        widget->resetForegroundColor();
}

/*****************************************************************************
 * Font menu callbacks
 *****************************************************************************/

void VirtualConsole::slotFont()
{
    bool ok = false;
    QFont font;

    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        font = contents()->font();
    else
        font = m_selectedWidgets.last()->font();

    /* This crashes with Qt 4.6.x on OSX. Upgrade to 4.7.x. */
    font = QFontDialog::getFont(&ok, font);
    if (ok == true)
    {
        if (m_selectedWidgets.isEmpty() == true)
        {
            contents()->setFont(font);
        }
        else
        {
            VCWidget* widget;
            foreach (widget, m_selectedWidgets)
                widget->setFont(font);
        }
    }
}

void VirtualConsole::slotResetFont()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
    {
        contents()->resetFont();
    }
    else
    {
        VCWidget* widget;
        foreach (widget, m_selectedWidgets)
            widget->resetFont();
    }
}

/*****************************************************************************
 * Stacking menu callbacks
 *****************************************************************************/

void VirtualConsole::slotStackingRaise()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    VCWidget* widget;
    foreach (widget, m_selectedWidgets)
        widget->raise();

    m_doc->setModified();
}

void VirtualConsole::slotStackingLower()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    VCWidget* widget;
    foreach (widget, m_selectedWidgets)
        widget->lower();

    m_doc->setModified();
}

/*****************************************************************************
 * Frame menu callbacks
 *****************************************************************************/

void VirtualConsole::slotFrameSunken()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    VCWidget* widget;
    foreach (widget, m_selectedWidgets)
        widget->setFrameStyle(KVCFrameStyleSunken);
}

void VirtualConsole::slotFrameRaised()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    VCWidget* widget;
    foreach (widget, m_selectedWidgets)
        widget->setFrameStyle(KVCFrameStyleRaised);
}

void VirtualConsole::slotFrameNone()
{
    Q_ASSERT(contents() != NULL);

    if (m_selectedWidgets.isEmpty() == true)
        return;

    VCWidget* widget;
    foreach (widget, m_selectedWidgets)
        widget->setFrameStyle(KVCFrameStyleNone);
}

/*****************************************************************************
 * Dock area
 *****************************************************************************/

VCDockArea* VirtualConsole::dockArea() const
{
    return m_dockArea;
}

void VirtualConsole::initDockArea()
{
    if (m_dockArea != NULL)
        delete m_dockArea;

    m_dockArea = new VCDockArea(this, m_doc->inputOutputMap());
    m_dockArea->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Expanding);

    // Add the dock area into the master horizontal layout
    layout()->addWidget(m_dockArea);

    /* Show the dock area by default */
    m_dockArea->show();
}

/*****************************************************************************
 * Contents
 *****************************************************************************/

VCFrame* VirtualConsole::contents() const
{
    return m_contents;
}

void VirtualConsole::resetContents()
{
    if (m_contents != NULL)
        delete m_contents;

    Q_ASSERT(m_scrollArea != NULL);
    m_contents = new VCFrame(m_scrollArea, m_doc);
    m_contents->setFrameStyle(0);

    // Get virtual console size from properties
    QSize size(m_properties.size());
    contents()->resize(size);
    contents()->setSizePolicy(QSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed));
    m_scrollArea->setWidget(contents());

    /* Disconnect old key handlers to prevent duplicates */
    disconnect(this, SIGNAL(keyPressed(const QKeySequence&)),
               contents(), SLOT(slotKeyPressed(const QKeySequence&)));
    disconnect(this, SIGNAL(keyReleased(const QKeySequence&)),
               contents(), SLOT(slotKeyReleased(const QKeySequence&)));

    /* Connect new key handlers */
    connect(this, SIGNAL(keyPressed(const QKeySequence&)),
            contents(), SLOT(slotKeyPressed(const QKeySequence&)));
    connect(this, SIGNAL(keyReleased(const QKeySequence&)),
            contents(), SLOT(slotKeyReleased(const QKeySequence&)));

    /* Make the contents area take up all available space */
    contents()->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_clipboard.clear();
    m_selectedWidgets.clear();
    m_latestWidgetId = 0;
    m_widgetsMap.clear();

    /* Update actions' enabled status */
    updateActions();

    /* Reset all properties but size */
    m_properties.setGrandMasterVisible(true);
    m_properties.setGrandMasterSliderMode(GrandMaster::Normal);
    m_properties.setGrandMasterChannelMode(GrandMaster::Intensity);
    m_properties.setGrandMasterValueMode(GrandMaster::Reduce);
    m_properties.setGrandMasterInputSource(InputOutputMap::invalidUniverse(), QLCChannel::invalid());
    syncGrandMasterInput();

    m_dockArea->setGrandMasterVisible(m_properties.grandMasterVisible());
    m_dockArea->setGrandMasterInvertedAppearance(m_properties.grandMasterSliderMode());
}

void VirtualConsole::addWidgetInMap(VCWidget* widget)
{
    // Valid ID ?
    if (widget->id() != VCWidget::invalidId())
    {
        // Maybe we don't know this widget yet
        if (!m_widgetsMap.contains(widget->id()))
        {
            m_widgetsMap.insert(widget->id(), widget);
            return;
        }

        // Maybe we already know this widget
        if (m_widgetsMap[widget->id()] == widget)
        {
            qDebug() << Q_FUNC_INFO << "widget" << widget->id() << "already in map";
            return;
        }

        // This widget id conflicts with another one we have to change it.
        qDebug() << Q_FUNC_INFO << "widget id" << widget->id() << "conflicts, creating a new ID";
    }

    quint32 wid = newWidgetId();
    Q_ASSERT(!m_widgetsMap.contains(wid));
    qDebug() << Q_FUNC_INFO << "id=" << wid;
    widget->setID(wid);
    m_widgetsMap.insert(wid, widget);
}

void VirtualConsole::setupWidget(VCWidget *widget, VCWidget *parent)
{
    Q_ASSERT(widget != NULL);
    Q_ASSERT(parent != NULL);

    addWidgetInMap(widget);
    connectWidgetToParent(widget, parent);
    widget->show();
    widget->move(parent->lastClickPoint());
    clearWidgetSelection();
    setWidgetSelected(widget, true);
}

void VirtualConsole::placeWidget(VCWidget *widget, VCWidget *parent)
{
    Q_ASSERT(widget != NULL);
    Q_ASSERT(parent != NULL);

    addWidgetInMap(widget);
    connectWidgetToParent(widget, parent);
    widget->show();
}

VCWidget *VirtualConsole::widget(quint32 id)
{
    if (id == VCWidget::invalidId())
        return NULL;

    return m_widgetsMap.value(id, NULL);
}

void VirtualConsole::initContents()
{
    Q_ASSERT(layout() != NULL);

    m_scrollArea = new QScrollArea(this);
    m_contentsLayout->addWidget(m_scrollArea);
    m_scrollArea->setAlignment(Qt::AlignCenter);
    m_scrollArea->setWidgetResizable(false);

    resetContents();
}

/*****************************************************************************
 * Search
 *****************************************************************************/

namespace
{
/** A ring round what the search found, over everything and in nobody's way. */
class FoundRing final : public QWidget
{
public:
    explicit FoundRing(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("vcFoundRing"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_DeleteOnClose);
        setFocusPolicy(Qt::NoFocus);
        QTimer::singleShot(kShownMs, this, &QWidget::close);
    }

    static constexpr int kShownMs = 4000;
    static constexpr int kWidth = 5;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // Dark under yellow: seen on a pale widget and on a dark one.
        const QRectF r = QRectF(rect()).adjusted(kWidth / 2.0, kWidth / 2.0, -kWidth / 2.0, -kWidth / 2.0);
        p.setPen(QPen(QColor(0x20, 0x20, 0x20), kWidth));
        p.drawRoundedRect(r, 6, 6);
        p.setPen(QPen(QColor(0xff, 0xd3, 0x4d), kWidth - 2));
        p.drawRoundedRect(r, 6, 6);
    }
};
}

void VirtualConsole::initSearch()
{
    m_search = new JumpSearch(m_toolbar);
    m_search->setObjectName(QStringLiteral("vcSearch"));
    m_search->setPlaceholderText(tr("Search this console…"));
    m_search->setAccessibleName(tr("Search the Virtual Console"));
    m_search->setToolTip(tr("Find a control by its name, what it plays, its key or board control, or the fixture or "
                            "DMX address it moves (3.45). ↑ ↓ move through the matches, Return goes to one, Esc "
                            "clears it. It only looks: nothing is pressed or played."));
    m_search->setMinimumWidth(140);
    m_search->setMaximumWidth(260);
    m_searchAction = m_toolbar->addWidget(m_search);

    m_search->setFinder([this](const QString &text) {
        QList<JumpSearch::Row> rows;
        QList<QPair<quint32, int> > ids;
        ControlSearch search(m_doc, text);
        for (const ControlSearch::WidgetMatch &m : search.widgets(this))
        {
            rows << JumpSearch::Row{ m.name, m.what, m.where };
            ids << qMakePair(m.widget, m.page);
        }
        m_found = ids;
        return rows;
    });
    connect(m_search, &JumpSearch::picked, this, [this](int row) {
        if (row >= 0 && row < m_found.size())
            goToWidget(m_found.at(row).first, m_found.at(row).second);
    });
    // The console's keys work again at once.
    connect(m_search, &JumpSearch::finished, this, [this]() { m_contents->setFocus(Qt::OtherFocusReason); });
    connect(m_search, &JumpSearch::strayRelease, this, [this](QKeyEvent *event) { keyReleaseEvent(event); });

    // ⌘F: to the search, as in the other tabs.
    QShortcut *find = new QShortcut(QKeySequence::Find, this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, this, [this]() {
        if (m_search->isVisible() == false)     // full screen with no bar, folded into »
            return;
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
}

bool VirtualConsole::goToWidget(quint32 id, int page)
{
    VCWidget *widget = this->widget(id);
    if (widget == NULL || m_contents->isAncestorOf(widget) == false)
        return false;

    const bool wasModified = m_doc->isModified();
    // The frames round it, outermost first: each one's page has to be on show for the next.
    QList<QPair<VCFrame *, int> > frames;
    VCWidget *inside = widget;
    for (QWidget *w = widget->parentWidget(); w != NULL && w != m_scrollArea; w = w->parentWidget())
        if (VCFrame *frame = qobject_cast<VCFrame *>(w))
        {
            frames.prepend(qMakePair(frame, inside->page()));
            inside = frame;
        }
    for (const QPair<VCFrame *, int> &f : std::as_const(frames))
        f.first->revealPage(f.second);
    if (page >= 0)
        if (VCFrame *frame = qobject_cast<VCFrame *>(widget))
            frame->revealPage(page);
    // Turning a page marks the show changed; looking for something doesn't.
    if (wasModified == false && m_doc->isModified())
        m_doc->resetModified();

    // All of it in view where it fits, else its top left corner.
    const QRect at(widget->mapTo(m_contents, QPoint(0, 0)), widget->size());
    const QSize view = m_scrollArea->viewport()->size();
    const QSize part = at.size().boundedTo(view - QSize(40, 40)).expandedTo(QSize(1, 1));
    const QPoint middle = at.topLeft() + QPoint(part.width() / 2, part.height() / 2);
    m_scrollArea->ensureVisible(middle.x(), middle.y(), part.width() / 2 + 20, part.height() / 2 + 20);

    if (m_doc->mode() == Doc::Design)
    {
        clearWidgetSelection();
        setWidgetSelected(widget, true);
    }
    markFound(widget);
    return true;
}

void VirtualConsole::markFound(QWidget *widget)
{
    delete m_foundRing;
    // On the console, not on the widget: a frame's page or a small button clips nothing off it.
    m_foundRing = new FoundRing(m_contents);
    const int out = FoundRing::kWidth + 1;
    m_foundRing->setGeometry(QRect(widget->mapTo(m_contents, QPoint(0, 0)), widget->size())
                                 .adjusted(-out, -out, out, out));
    m_foundRing->show();
    m_foundRing->raise();
}

/*****************************************************************************
 * Key press handler
 *****************************************************************************/

void VirtualConsole::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // The console's keys work as soon as it shows, with no click first.
    if (focusWidget() == nullptr)
        m_contents->setFocus(Qt::OtherFocusReason);
}

void VirtualConsole::keyPressEvent(QKeyEvent* event)
{
    if (event->isAutoRepeat() == true || event->key() == 0)
    {
        event->ignore();
        return;
    }

    const QKeySequence seq = KeyTriggers::vcSequence(event->key(), event->modifiers());
    if (seq.isEmpty())
    {
        event->ignore();                // ⌘ or Ctrl with a key is the app's
        return;
    }
    const quint32 physical = KeyTriggers::physicalKey(event);
    if (m_keysDown.contains(physical))
        emit keyReleased(m_keysDown.take(physical));    // its release never came
    m_keysDown.insert(physical, seq);
    emit keyPressed(seq);

    event->accept();
}

void VirtualConsole::keyReleaseEvent(QKeyEvent* event)
{
    if (event->isAutoRepeat() == true || event->key() == 0)
    {
        event->ignore();
        return;
    }

    /* What its press sent: with Shift let go first the release says another
       sequence, and a Flash stayed lit. A key not down here says nothing: it
       was pressed elsewhere, or let go of already (releaseKeys()) -- the
       search box in the main bar passes on the release of a key held as it
       took the keyboard, and each release went out twice. */
    const quint32 physical = KeyTriggers::physicalKey(event);
    if (m_keysDown.contains(physical))
        emit keyReleased(m_keysDown.take(physical));

    event->accept();
}

void VirtualConsole::hideEvent(QHideEvent *event)
{
    releaseKeys();
    QWidget::hideEvent(event);
}

void VirtualConsole::releaseKeys()
{
    const QHash<quint32, QKeySequence> down = m_keysDown;
    m_keysDown.clear();
    for (const QKeySequence &seq : down)
        emit keyReleased(seq);
}

bool VirtualConsole::usesKey(const QKeySequence &sequence) const
{
    for (VCWidget *widget : m_widgetsMap)
        if (KeyTriggers::vcKeys(widget).contains(sequence))
            return true;
    return false;
}

bool VirtualConsole::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_keyChild || (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease))
        return QWidget::eventFilter(watched, event);
    QKeyEvent *key = static_cast<QKeyEvent *>(event);
    const bool down = m_keysDown.contains(KeyTriggers::physicalKey(key));
    if (event->type() == QEvent::KeyRelease || key->isAutoRepeat())
    {
        if (!down)
            return QWidget::eventFilter(watched, event);
        if (!key->isAutoRepeat())
            keyReleaseEvent(key);
        return true;
    }
    // Building, the keys edit; a text field takes every key it is given.
    const QComboBox *box = qobject_cast<QComboBox *>(m_keyChild);
    if (m_doc->mode() == Doc::Design || m_liveEdit || qobject_cast<QLineEdit *>(m_keyChild) != nullptr
        || qobject_cast<QAbstractSpinBox *>(m_keyChild) != nullptr
        || qobject_cast<QTextEdit *>(m_keyChild) != nullptr
        || qobject_cast<QPlainTextEdit *>(m_keyChild) != nullptr
        || qobject_cast<QKeySequenceEdit *>(m_keyChild) != nullptr || (box != nullptr && box->isEditable()))
        return QWidget::eventFilter(watched, event);
    const QKeySequence seq = KeyTriggers::vcSequence(key->key(), key->modifiers());
    if (key->key() == 0 || seq.isEmpty() || !usesKey(seq))
        return QWidget::eventFilter(watched, event);
    keyPressEvent(key);
    return true;
}

/*****************************************************************************
 * Main application mode
 *****************************************************************************/

void VirtualConsole::toggleLiveEdit()
{
    // No live edit in Design Mode
    Q_ASSERT(m_doc->mode() == Doc::Operate);

    if (m_liveEdit)
    { // live edit was on, disable live edit
        m_liveEdit = false;
        disableEdit();
    }
    else
    { // live edit was off, enable live edit
        m_liveEdit = true;
        enableEdit();
    }

    // inform the widgets of the live edit status
    QHash<quint32, VCWidget*>::iterator widgetIt = m_widgetsMap.begin();
    while (widgetIt != m_widgetsMap.end())
    {
        VCWidget* widget = widgetIt.value();
        widget->setLiveEdit(m_liveEdit);
        ++widgetIt;
    }
    m_contents->setLiveEdit(m_liveEdit);
}

bool VirtualConsole::liveEdit() const
{
    return m_liveEdit;
}

void VirtualConsole::enableEdit()
{
    // Allow editing and adding in design mode
    m_toolsSettingsAction->setEnabled(true);
    m_editActionGroup->setEnabled(true);
    m_addActionGroup->setEnabled(true);
    m_bgActionGroup->setEnabled(true);
    m_fgActionGroup->setEnabled(true);
    m_fontActionGroup->setEnabled(true);
    m_frameActionGroup->setEnabled(true);
    m_stackingActionGroup->setEnabled(true);
    m_functionWizardAction->setEnabled(true);

    // Set action shortcuts for design mode. Button matrix and animation are
    // not on M and R: those are the app's Lighting Studio and Rig Overview,
    // and two shortcuts on one key fire neither.
    m_addButtonAction->setShortcut(QKeySequence("CTRL+SHIFT+B"));
    m_addButtonMatrixAction->setShortcut(QKeySequence("CTRL+SHIFT+G"));
    // Not ⇧⌘S: that is Save As, app-wide (two shortcuts on one key fire neither).
    m_addSliderAction->setShortcut(QKeySequence("CTRL+SHIFT+U"));
    m_addSliderMatrixAction->setShortcut(QKeySequence("CTRL+SHIFT+I"));
    m_addKnobAction->setShortcut(QKeySequence("CTRL+SHIFT+K"));
    m_addSpeedDialAction->setShortcut(QKeySequence("CTRL+SHIFT+D"));
    m_addXYPadAction->setShortcut(QKeySequence("CTRL+SHIFT+X"));
    m_addCueListAction->setShortcut(QKeySequence("CTRL+SHIFT+C"));
    m_addFrameAction->setShortcut(QKeySequence("CTRL+SHIFT+F"));
    m_addSoloFrameAction->setShortcut(QKeySequence("CTRL+SHIFT+O"));
    m_addLabelAction->setShortcut(QKeySequence("CTRL+SHIFT+L"));
    m_addAudioTriggersAction->setShortcut(QKeySequence("CTRL+SHIFT+A"));
    m_addClockAction->setShortcut(QKeySequence("CTRL+SHIFT+T"));
    // Not ⇧⌘N: that is New Show, app-wide.
    m_addAnimationAction->setShortcut(QKeySequence("CTRL+SHIFT+E"));

    m_editCutAction->setShortcut(QKeySequence("CTRL+X"));
    m_editCopyAction->setShortcut(QKeySequence("CTRL+C"));
    m_editPasteAction->setShortcut(QKeySequence("CTRL+V"));
    m_editDeleteAction->setShortcut(QKeySequence("Delete"));
    m_editPropertiesAction->setShortcut(QKeySequence("CTRL+E"));

    m_bgColorAction->setShortcut(QKeySequence("SHIFT+B"));
    m_bgImageAction->setShortcut(QKeySequence("SHIFT+I"));
    m_bgDefaultAction->setShortcut(QKeySequence("SHIFT+ALT+B"));
    m_fgColorAction->setShortcut(QKeySequence("SHIFT+F"));
    m_fgDefaultAction->setShortcut(QKeySequence("SHIFT+ALT+F"));
    m_fontAction->setShortcut(QKeySequence("SHIFT+O"));
    m_resetFontAction->setShortcut(QKeySequence("SHIFT+ALT+O"));
    m_frameSunkenAction->setShortcut(QKeySequence("SHIFT+S"));
    m_frameRaisedAction->setShortcut(QKeySequence("SHIFT+R"));
    m_frameNoneAction->setShortcut(QKeySequence("SHIFT+ALT+S"));

    m_stackingRaiseAction->setShortcut(QKeySequence("SHIFT+UP"));
    m_stackingLowerAction->setShortcut(QKeySequence("SHIFT+DOWN"));

    // The Design tools, before the search
    for (QAction *tool : std::as_const(m_designTools))
        if (!m_toolbar->actions().contains(tool))
            m_toolbar->insertAction(m_searchAction, tool);
}

void VirtualConsole::disableEdit()
{
    // Don't allow editing or adding in operate mode
    m_toolsSettingsAction->setEnabled(false);
    m_editActionGroup->setEnabled(false);
    m_addActionGroup->setEnabled(false);
    m_bgActionGroup->setEnabled(false);
    m_fgActionGroup->setEnabled(false);
    m_fontActionGroup->setEnabled(false);
    m_frameActionGroup->setEnabled(false);
    m_stackingActionGroup->setEnabled(false);
    m_functionWizardAction->setEnabled(false);

    // Disable action shortcuts in operate mode
    m_addButtonAction->setShortcut(QKeySequence());
    m_addButtonMatrixAction->setShortcut(QKeySequence());
    m_addSliderAction->setShortcut(QKeySequence());
    m_addSliderMatrixAction->setShortcut(QKeySequence());
    m_addKnobAction->setShortcut(QKeySequence());
    m_addSpeedDialAction->setShortcut(QKeySequence());
    m_addXYPadAction->setShortcut(QKeySequence());
    m_addCueListAction->setShortcut(QKeySequence());
    m_addFrameAction->setShortcut(QKeySequence());
    m_addSoloFrameAction->setShortcut(QKeySequence());
    m_addLabelAction->setShortcut(QKeySequence());
    m_addAudioTriggersAction->setShortcut(QKeySequence());
    m_addClockAction->setShortcut(QKeySequence());
    m_addAnimationAction->setShortcut(QKeySequence());

    m_editCutAction->setShortcut(QKeySequence());
    m_editCopyAction->setShortcut(QKeySequence());
    m_editPasteAction->setShortcut(QKeySequence());
    m_editDeleteAction->setShortcut(QKeySequence());
    m_editPropertiesAction->setShortcut(QKeySequence());

    m_bgColorAction->setShortcut(QKeySequence());
    m_bgImageAction->setShortcut(QKeySequence());
    m_bgDefaultAction->setShortcut(QKeySequence());
    m_fgColorAction->setShortcut(QKeySequence());
    m_fgDefaultAction->setShortcut(QKeySequence());
    m_fontAction->setShortcut(QKeySequence());
    m_resetFontAction->setShortcut(QKeySequence());
    m_frameSunkenAction->setShortcut(QKeySequence());
    m_frameRaisedAction->setShortcut(QKeySequence());
    m_frameNoneAction->setShortcut(QKeySequence());

    m_stackingRaiseAction->setShortcut(QKeySequence());
    m_stackingLowerAction->setShortcut(QKeySequence());

    // Only the search is of use in operate mode
    for (QAction *tool : std::as_const(m_designTools))
        m_toolbar->removeAction(tool);

    // Make sure the virtual console contents has the focus.
    // Without this, key combinations don't work unless
    // the user clicks on some VC area. Only while it shows: another tab in
    // front keeps the keyboard (showEvent() has it when the console comes).
    if (isVisible())
        m_contents->setFocus();
}

void VirtualConsole::slotModeChanged(Doc::Mode mode)
{
    releaseKeys();
    if (mode == Doc::Operate)
    { // Switch from Design mode to Operate mode
        // Hide edit tools
        disableEdit();
    }
    else
    { // Switch from Operate mode to Design mode
        if (m_liveEdit)
        {
            // Edit tools already shown,
            // inform the widgets that we are out of live edit mode
            m_liveEdit = false;
            QHash<quint32, VCWidget*>::iterator widgetIt = m_widgetsMap.begin();
            while (widgetIt != m_widgetsMap.end())
            {
                VCWidget* widget = widgetIt.value();
                widget->cancelLiveEdit();
                ++widgetIt;
            }
            m_contents->cancelLiveEdit();
        }
        else
        {
            // Show edit tools
            enableEdit();
        }
    }
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool VirtualConsole::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCVirtualConsole)
    {
        qWarning() << Q_FUNC_INFO << "Virtual Console node not found";
        return false;
    }

    while (root.readNextStartElement())
    {
        //qDebug() << "VC tag:" << root.name();
        if (root.name() == KXMLQLCVCProperties)
        {
            /* Properties */
            m_properties.loadXML(root);
            syncGrandMasterInput();
            QSize size(m_properties.size());
            contents()->resize(size);
            contents()->setSizePolicy(QSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed));
        }
        else if (root.name() == KXMLQLCVCFrame)
        {
            /* Contents */
            Q_ASSERT(m_contents != NULL);
            m_contents->loadXML(root);
        }
        else
        {
            qWarning() << Q_FUNC_INFO << "Unknown Virtual Console tag"
                       << root.name().toString();
            root.skipCurrentElement();
        }
    }

    return true;
}

bool VirtualConsole::saveXML(QXmlStreamWriter *doc)
{
    Q_ASSERT(doc != NULL);

    /* Virtual Console entry */
    doc->writeStartElement(KXMLQLCVirtualConsole);

    /* Contents */
    Q_ASSERT(m_contents != NULL);
    m_contents->saveXML(doc);

    /* Properties */
    m_properties.saveXML(doc);

    /* End the <VirtualConsole> tag */
    doc->writeEndElement();

    return true;
}

QList<VCWidget *> VirtualConsole::getChildren(VCWidget *obj)
{
    QList<VCWidget *> list;
    if (obj == NULL)
        return list;
    QListIterator <VCWidget*> it(obj->findChildren<VCWidget*>());
    while (it.hasNext() == true)
    {
        VCWidget* child = it.next();
        list.append(child);
        list.append(getChildren(child));
    }
    return list;
}

void VirtualConsole::postLoad()
{
    m_contents->postLoad();

    /* apply GM values
      this should probably be placed in another place, but at the moment m_properties
      is just loaded in VirtualConsole */
    m_doc->inputOutputMap()->setGrandMasterValue(255);
    m_doc->inputOutputMap()->setGrandMasterValueMode(m_properties.grandMasterValueMode());
    m_doc->inputOutputMap()->setGrandMasterChannelMode(m_properties.grandMasterChannelMode());
    dropGrandMasterOnAButton();

    /* Go through widgets, check IDs and register */
    /* widgets to the map */
    /* This code is the same as the one in addWidgetInMap() */
    /* We have to repeat it to limit conflicts if */
    /* one widget was not saved with a valid ID, */
    /* as addWidgetInMap ensures the widget WILL be added */
    QList<VCWidget *> widgetsList = getChildren(m_contents);
    QList<VCWidget *> invalidWidgetsList;
    foreach (VCWidget *widget, widgetsList)
    {
        quint32 wid = widget->id();
        if (wid != VCWidget::invalidId())
        {
            if (!m_widgetsMap.contains(wid))
                m_widgetsMap.insert(wid, widget);
            else if (m_widgetsMap[wid] != widget)
                invalidWidgetsList.append(widget);
        }
        else
            invalidWidgetsList.append(widget);
    }
    foreach (VCWidget *widget, invalidWidgetsList)
        addWidgetInMap(widget);

    m_dockArea->setGrandMasterVisible(m_properties.grandMasterVisible());
    m_dockArea->setGrandMasterInvertedAppearance(m_properties.grandMasterSliderMode());

    if (isVisible())
        m_contents->setFocus();

    emit loaded();
}
