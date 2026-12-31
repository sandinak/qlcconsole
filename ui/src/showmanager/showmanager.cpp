/*
  Q Light Controller
  showmanager.cpp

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

#include <QInputDialog>
#include <QColorDialog>
#include <QElapsedTimer>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QToolButton>
#include <QLineEdit>
#include <QMenu>
#include <QColorDialog>
#include <QMessageBox>
#include <QFileDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QScrollBar>
#include <QComboBox>
#include <QSplitter>
#include <QSettings>
#include <QToolBar>
#include <QWidgetAction>
#include <QShortcut>
#include <QScopedPointer>
#include <QSpinBox>
#include <QLabel>
#include <QTimer>
#include <QDebug>
#include <QPointer>
#include <QFileInfo>
#include <QTreeWidget>
#include <QUrl>
#include <QPainter>
#include <QPainterPath>
#include <QKeyEvent>
#include <QKeySequence>
#include <QApplication>

#include <cmath>

#include "mainbar.h"
#include "transportclick.h"
#include "songtempodialog.h"
#include "audioitem.h"
#include "qlcfile.h"
#include "functioneditorguard.h"
#include "functionselection.h"
#include "audioplugincache.h"
#include "rgbmatrixeditor.h"
#include "multitrackview.h"
#include "editkeys.h"
#include "timelinefiledrop.h"
#include "chasereditor.h"
#include "showtreecontroller.h"
#include "cuelistclip.h"
#include "cuelistitem.h"
#include "contextmenus.h"
#include "focusmenu.h"
#include <algorithm>
#include <climits>
#include "paletteops.h"
#include "showtreeview.h"
#include "audioeditor.h"
#include "efxeditor.h"
#include "treefold.h"
#include "videoeditor.h"
#include "showmanager.h"
#include "steadyclock.h"
#include "showcontrol.h"
#include "timelinecues.h"
#include "controlmap.h"
#include "outputrulekeeper.h"
#include "genericfader.h"
#include "sceneeditor.h"
#include "timingstool.h"
#include "qlcmacros.h"
#include "sequence.h"
#include "chaser.h"
#include "collection.h"
#include "rgbmatrix.h"
#include "efx.h"
#include "scene.h"
#include "programmingmanager.h"
#include "menubutton.h"
#include "functionstreewidget.h"
#include "timecodesource.h"
#include "mastertimer.h"
#include "inputoutputmap.h"
#include "videoprovider.h"
#include "operatorvoice.h"
#include "rehearsebar.h"
#include "rehearsal.h"
#include "videoviewer.h"
#include "viewerdock.h"
#include "stagepane.h"
#include "structurestudioview.h"
#include "monitor.h"
#include "operatelock.h"
#include "video.h"
#include <QXmlStreamWriter>
#include <QXmlStreamAttributes>

#define SETTINGS_HSPLITTER "showmanager/hsplitter"
#define SETTINGS_VSPLITTER "showmanager/vsplitter"

ShowManager* ShowManager::s_instance = NULL;

namespace
{
/* The panel behind the position display and the transport buttons: a
   rounded field of the palette's Base (the colour a text field's inside
   has) edged with Mid, so the transport reads as one control on the
   toolbar's Window colour in light and dark alike. Painted, not a style
   sheet: the position display flashes with the click through its own. */
class TransportPanel : public QWidget
{
public:
    explicit TransportPanel(QWidget *parent = nullptr) : QWidget(parent) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().color(QPalette::Mid), 1));
        p.setBrush(palette().color(QPalette::Base));
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    }
};
}

ShowManager::ShowManager(QWidget* parent, Doc* doc)
    : QWidget(parent)
    , m_doc(doc)
    , m_show(NULL)
    , m_currentTrack(NULL)
    , m_currentScene(NULL)
    , m_sceneEditor(NULL)
    , m_currentEditor(NULL)
    , m_editorFunctionID(Function::invalidId())
    , m_selectedShowIndex(-1)
    , cursorMovedDuringPause(false)
    , m_splitter(NULL)
    , m_vsplitter(NULL)
    , m_showview(NULL)
    , m_funcTree(NULL)
    , m_toolbar(NULL)
    , m_bottomToolbar(NULL)
    , m_showButton(NULL)
    , m_editButton(NULL)
    , m_lengthButton(NULL)
    , m_playStopButton(NULL)
    , m_transportManualWidget(NULL)
    , m_transportMtcWidget(NULL)
    , m_transportManualAction(NULL)
    , m_transportMtcAction(NULL)
    , m_followMtcButton(NULL)
    , m_showsCombo(NULL)
    , m_addShowAction(NULL)
    , m_renameShowAction(NULL)
    , m_deleteShowAction(NULL)
    , m_addTrackAction(NULL)
    , m_addSequenceAction(NULL)
    , m_addAudioAction(NULL)
    , m_addVideoAction(NULL)
    , m_copyAction(NULL)
    , m_pasteAction(NULL)
    , m_deleteAction(NULL)
    , m_colorAction(NULL)
    , m_lockAction(NULL)
    , m_timingsAction(NULL)
    , m_snapGridAction(NULL)
    , m_stopAction(NULL)
    , m_playAction(NULL)
    , m_followMtcAction(NULL)
    , m_undoAction(NULL)
{
    Q_ASSERT(s_instance == NULL);
    s_instance = this;

    Q_ASSERT(doc != NULL);

    new QVBoxLayout(this);
    layout()->setContentsMargins(0, 0, 0, 0);
    layout()->setSpacing(0);

    initActions();
    // Stable names: the right-click menus reuse these very actions.
    m_addTrackAction->setObjectName("addFunction");
    m_addAudioAction->setObjectName("addAudio");
    m_addVideoAction->setObjectName("addVideo");
    m_deleteAction->setObjectName("delete");
    m_snapGridAction->setObjectName("snapToGrid");
    initToolbar();

    m_splitter = new QSplitter(Qt::Vertical, this);
    layout()->addWidget(m_splitter);
    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName("timelineStatus");
    m_statusLabel->setContentsMargins(8, 2, 8, 2);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->hide();
    layout()->addWidget(m_statusLabel);
    //initMultiTrackView();
    m_showview = new MultiTrackView();
    // add container for multitrack & function editors view
    QWidget* gcontainer = new QWidget(this);
    m_splitter->addWidget(gcontainer);
    gcontainer->setLayout(new QVBoxLayout);
    gcontainer->layout()->setContentsMargins(0, 0, 0, 0);

    m_showview->setRenderHint(QPainter::Antialiasing);
    m_showview->setAcceptDrops(true);
    m_showview->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_showview->setBackgroundBrush(QBrush(QColor(88, 88, 88, 255), Qt::SolidPattern));
    connect(m_showview, SIGNAL(viewClicked(QMouseEvent *)),
            this, SLOT(slotViewClicked(QMouseEvent *)));

    connect(m_showview, SIGNAL(showItemMoved(ShowItem*,quint32,bool)),
            this, SLOT(slotShowItemMoved(ShowItem*,quint32,bool)));
    connect(m_showview, SIGNAL(timeChanged(quint32)),
            this, SLOT(slotUpdateTime(quint32)));
    connect(m_showview, SIGNAL(trackClicked(Track*)),
            this, SLOT(slotTrackClicked(Track*)));
    connect(m_showview, SIGNAL(trackDoubleClicked(Track*)),
            this, SLOT(slotTrackDoubleClicked(Track*)));
    connect(m_showview, SIGNAL(trackMoved(Track*,int)),
            this, SLOT(slotTrackMoved(Track*,int)));
    connect(m_showview, SIGNAL(trackDelete(Track*)),
            this, SLOT(slotTrackDelete(Track*)));
    connect(m_showview, &MultiTrackView::trackModified,
            m_doc, &Doc::setModified);
    // A track disabled or enabled: the viewer shows what plays now.
    connect(m_showview, &MultiTrackView::trackModified, this,
            [this]() { QTimer::singleShot(0, this, [this]() { updateViewer(); }); });
    connect(m_showview, &MultiTrackView::trackRenamed, this, [this](Track *t) {
        if (m_show != NULL)
            m_show->trackRenamed(t);
    });
    connect(m_showview, SIGNAL(trackColorChangeRequested(Track*)),
            this, SLOT(slotTrackColorChangeRequested(Track*)));
    connect(m_showview, &MultiTrackView::trackIntensityChanged,
            this, [this](Track *t, qreal v) {
                if (m_show != NULL && t != NULL)
                    m_show->setTrackIntensity(t->id(), v);
            });

    // split the multitrack view into two (left: tracks, right: function editors)
    m_vsplitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->widget(0)->layout()->addWidget(m_vsplitter);
    QWidget* mcontainer = new QWidget(this);
    mcontainer->setLayout(new QHBoxLayout);
    mcontainer->layout()->setContentsMargins(0, 0, 0, 0);
    m_vsplitter->addWidget(mcontainer);

    // Drag source: a function tree on the left of the timeline. Drag any
    // function onto a track row / time position to insert it there.
    QSplitter *timelineSplit = new QSplitter(Qt::Horizontal, this);
    m_funcTree = new FunctionsTreeWidget(m_doc, this);
    m_funcTree->setDisplayFilter(FunctionsTreeWidget::FunctionsOnly);
    m_funcTree->setExternalDragMode(true);
    m_funcTree->setHeaderLabel(tr("Functions — drag onto a track"));
    // The Show Tree's cue lists above the functions: one dragged onto a
    // track is a cue-list clip (TIMELINE_SHOWTREE.md P1).
    m_funcTree->setShowTreeLists(true);
    m_funcTree->updateTree();
    // Right-click: add at the playhead, open, or make a new one (Branson,
    // build 4910: "no add, nothing on right click" in this sidebar).
    m_funcTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_funcTree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu(m_funcTree);
        fillFunctionTreeMenu(&menu, m_funcTree->itemAt(pos));
        if (menu.isEmpty() == false)
            menu.exec(m_funcTree->viewport()->mapToGlobal(pos));
    });
    m_funcTree->setMaximumWidth(280);
    // Hidden from View ▸ Functions List: kept per computer.
    m_funcTree->setVisible(QSettings().value(QStringLiteral("showmanager/functionsList"), true).toBool());
    timelineSplit->addWidget(m_funcTree);
    TreeFoldButtons::above(m_funcTree);
    /* The viewer above the tracks (Q442): the frame under the playhead,
       playing or not. Hidden until a show has a video on its timeline. */
    m_viewerSplit = new QSplitter(Qt::Vertical, this);
    m_viewerSplit->setObjectName(QStringLiteral("viewerSplit"));
    m_viewerSplit->setChildrenCollapsible(false);
    /* The strip above the tracks: the viewer, and the rig beside it (0.7,
       "can we show both the video and the rig view?"). Hidden while
       neither is on show. */
    m_viewerRow = new QSplitter(Qt::Horizontal, m_viewerSplit);
    m_viewerRow->setObjectName(QStringLiteral("viewerRow"));
    m_viewerRow->setChildrenCollapsible(false);
    m_viewerDock = new ViewerDock(tr("Viewer"), m_viewerRow);
    m_viewerDock->viewer()->setMessage(tr("No video under the playhead"));
    m_viewerRow->addWidget(m_viewerDock);
    m_rigButton = new QToolButton();
    m_rigButton->setObjectName(QStringLiteral("viewerRig"));
    m_rigButton->setAutoRaise(true);
    m_rigButton->setCheckable(true);
    m_rigButton->setText(tr("Rig"));
    m_rigButton->setToolTip(tr("The rig beside the video: what the lights do at this moment"));
    connect(m_rigButton, &QToolButton::toggled, this, [this](bool on) { setRigShown(on); });
    m_viewerDock->addBarWidget(m_rigButton);
    m_viewerSplit->addWidget(m_viewerRow);
    m_viewerSplit->addWidget(m_showview);
    m_viewerSplit->setStretchFactor(0, 0);
    m_viewerSplit->setStretchFactor(1, 1);
    m_viewerDock->hide();
    m_viewerRow->hide();
    connect(m_viewerDock, &ViewerDock::hideRequested, this, [this]() { setViewerShown(false); });
    connect(m_viewerDock, &ViewerDock::brokenOutChanged, this, [this](bool out)
    {
        // Back from its window: in its place again, if it is on show.
        if (!out)
            m_viewerDock->setVisible(m_viewerShown);
        else
            m_viewerShown = true;
        // Put back by hand: here to be seen, video or none.
        if (!out && m_viewerShown && m_show != NULL)
            m_viewerAskedOn = m_show->id();
        syncViewerRow();
        updateViewer();
    });
    connect(m_viewerSplit, &QSplitter::splitterMoved, this, [this]()
    {
        if (m_viewerRow->isVisible())
            m_viewerHeight = m_viewerSplit->sizes().value(0);
    });
    connect(m_viewerRow, &QSplitter::splitterMoved, this, [this]()
    {
        if (m_rigPane != nullptr && m_rigPane->isVisible() && m_viewerDock->isVisible())
            m_rigWidth = m_viewerRow->sizes().value(1);
    });
    timelineSplit->addWidget(m_viewerSplit);
    timelineSplit->setStretchFactor(0, 0);
    timelineSplit->setStretchFactor(1, 1);
    m_vsplitter->widget(0)->layout()->addWidget(timelineSplit);

    connect(m_showview, SIGNAL(functionDropped(quint32,quint32,Track*)),
            this, SLOT(slotFunctionDropped(quint32,quint32,Track*)));
    connect(m_showview, &MultiTrackView::itemSaid, this, &ShowManager::setStatus);
    // A tree step made on a cue-list clip: the tab's Undo takes it back.
    connect(m_doc->showTree(), &ShowTreeController::changed, this, [this]() {
        if (m_undoAction != NULL && treeStepIsNewer())
            m_undoAction->setEnabled(true);
    });
    m_showview->setAcceptFileDrops(true);
    connect(m_showview, &MultiTrackView::filesDropped,
            this, &ShowManager::slotFilesDropped);
    // ⌫ / Delete on the selected clips: Edit ▸ Delete
    connect(m_showview, &MultiTrackView::deleteSelectedRequested,
            this, &ShowManager::slotDelete);
    connect(m_showview, &MultiTrackView::filesDragEntered,
            this, &ShowManager::slotFilesDragEntered);
    m_showview->setContextMenuHook([this](QMenu *m, Track *t, ShowItem *i)
                                   { fillContextMenu(m, t, i); });
    // The edit keys every list has (EditKeys): Cmd+D duplicates the selected
    // item, else the current track (Edit ▸ Duplicate's key on the rest of the
    // page); F2 renames; Esc clears the selection.
    {
        EditKeys::Verbs keys;
        keys.hasSelection = [this]() { return canDuplicate(); };
        keys.duplicate = [this]() { slotDuplicate(); };
        keys.rename = [this]() {
            ShowItem *it = m_showview->getSelectedItem();
            if (it != NULL)
                renameItem(it);
            else if (TrackItem *ti = m_showview->trackItemFor(m_currentTrack))
                ti->startInlineRename();
        };
        keys.clearSelection = [this]() { m_showview->scene()->clearSelection(); };
        EditKeys::install(m_showview, keys);
    }
    // The transport's keys on the timeline: Return to the start, C cycle.
    m_showview->installEventFilter(this);
    // An edit the Operate lock refused (a drag, a drop, a marker, a menu)
    connect(m_showview, &MultiTrackView::editRefused, this, [this]() { refuseWhileLocked(); });
    // A click on the ruler or a track while it plays: seek, and play on (Design)
    connect(m_showview, &MultiTrackView::playheadSought, this, &ShowManager::clickSeek);
    connect(m_showview, &MultiTrackView::cycleRangeDragged,
            this, &ShowManager::slotCycleDragged);
    // A song's own tempo (Q400): its dialog, and the position follows it.
    connect(m_showview, &MultiTrackView::songTempoRequested, this, &ShowManager::editSongTempo);
    connect(m_showview, &MultiTrackView::silentLeadInFound, this, &ShowManager::skipSilentLeadIn);
    connect(m_showview, &MultiTrackView::songTemposChanged, this, [this]()
    {
        if (countingIn() == false)
            slotUpdateTime(m_showview->getTimeFromCursor());
        // A playing show's speed masters on its timeline follow at once.
        if (m_show != NULL)
            m_show->songTemposChanged();
    });
    connect(m_showview, SIGNAL(addAtRequested(quint32,Track*)),
            this, SLOT(slotAddAtRequested(quint32,Track*)));
    connect(m_showview, SIGNAL(newTrackRequested()),
            this, SLOT(slotNewTrackRequested()));
    connect(m_showview, SIGNAL(markerAddRequested(quint32)),
            this, SLOT(slotMarkerAddRequested(quint32)));
    connect(m_showview, SIGNAL(markerEditRequested(quint32)),
            this, SLOT(slotMarkerEditRequested(quint32)));
    connect(m_showview, SIGNAL(markerDeleteRequested(quint32)),
            this, SLOT(slotMarkerDeleteRequested(quint32)));
    connect(m_showview, SIGNAL(markerColorRequested(quint32)),
            this, SLOT(slotMarkerColorRequested(quint32)));
    connect(m_showview, SIGNAL(markerSetCueListRequested(quint32)),
            this, SLOT(slotMarkerSetCueList(quint32)));
    connect(m_showview, SIGNAL(markerRelabelRequested(quint32,QString)),
            this, SLOT(slotMarkerRelabel(quint32,QString)));
    connect(m_showview, &MultiTrackView::markerStopHereRequested, this, &ShowManager::slotMarkerStopHere);
    connect(m_showview, &MultiTrackView::markerJumpRequested, this, &ShowManager::boardSeek);
    m_showview->setMarkerFollowEnabled(true);
    connect(m_showview, &MultiTrackView::markerFollowRequested, this, &ShowManager::slotMarkerFollow);
    connect(m_showview, &MultiTrackView::markerUnfollowRequested, this, &ShowManager::slotMarkerUnfollow);
    connect(m_showview, &MultiTrackView::markerStepRequested, this, [this](int dir) { jumpToMarker(dir); });
    connect(m_showview, SIGNAL(markerMovedRequested(quint32,quint32,quint32,QString,QColor)),
            this, SLOT(slotMarkerMoved(quint32,quint32,quint32,QString,QColor)));
    connect(m_showview, SIGNAL(showLengthChangeRequested(quint32)),
            this, SLOT(slotShowLengthChangeRequested(quint32)));
    connect(m_showview, SIGNAL(showEndAtSmpteRequested(quint32)),
            this, SLOT(slotShowEndAtSmpteRequested(quint32)));
    connect(m_showview, SIGNAL(itemDroppedBelowTracks(ShowItem*)),
            this, SLOT(slotItemDroppedBelowTracks(ShowItem*)));

    // add container for function editors
    QWidget* ccontainer = new QWidget(this);
    m_vsplitter->addWidget(ccontainer);
    ccontainer->setLayout(new QVBoxLayout);
    ccontainer->layout()->setContentsMargins(0, 0, 0, 0);
    m_vsplitter->widget(1)->hide();

    // add container for scene editor
    QWidget* container = new QWidget(this);
    m_splitter->addWidget(container);
    container->setLayout(new QVBoxLayout);
    container->layout()->setContentsMargins(0, 0, 0, 0);
    m_splitter->widget(1)->hide();

    // Follow incoming timecode: drive the running show + cursor. (The MTC and
    // engine-load chips are app-wide and live in the main status-bar footer.)
    TimecodeSource *tc = m_doc->timecodeSource();
    connect(tc, SIGNAL(timeChanged(quint32)), this, SLOT(slotTimecodePosition(quint32)));
    connect(tc, SIGNAL(runningChanged(bool)), this, SLOT(slotTimecodeRunningChanged(bool)));

    connect(m_doc, SIGNAL(clearing()), this, SLOT(slotDocClearing()));
    /* ALL OFF during a count-in: the timeline is not running yet, so nothing
       else stops it -- and it rolled onto the stage just stopped. */
    connect(m_doc->outputRuleKeeper(), &OutputRuleKeeper::emergencyStopStruck, this, [this](quint32) {
        if (countingIn())
            cancelCountIn();
    });
    // Fade and stop, the same.
    connect(m_doc->showControl(), &ShowControl::cueListStopped, this, [this](quint32 chaserId) {
        if (chaserId == UINT_MAX && countingIn())
            cancelCountIn();
    });
    // The hand's go-ahead a held back start was waiting for.
    connect(m_doc->showControl(), &ShowControl::timecodeWaitsChanged, this, [this]() {
        if (m_followHeldBack && !m_doc->showControl()->timecodeWaits() && m_doc->timecodeSource()->isRunning())
            slotTimecodeRunningChanged(true);
    }, Qt::QueuedConnection);
    // Operate is the show for real: a change of mode ends a rehearsal.
    connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode) {
        if (m_rehearsal.isNull())
            return;
        endRehearsal(false);
        const QString text = tr("Rehearsal ended: the console changed mode.");
        setStatus(text);
        emit said(text);
    });
    connect(m_doc, SIGNAL(functionRemoved(quint32)), this, SLOT(slotFunctionRemoved(quint32)));
    connect(m_doc, SIGNAL(loaded()), this, SLOT(slotDocLoaded()));
    // Master show lock makes the whole timeline read-only.
    connect(m_doc, SIGNAL(showLockedChanged(bool)), this, SLOT(slotShowLockedChanged(bool)));
    m_showview->setEditable(m_doc->isShowLocked() == false);

    QSettings settings;
    QVariant var = settings.value(SETTINGS_HSPLITTER);
    if (var.isValid() == true)
        m_splitter->restoreState(var.toByteArray());
    else
        m_splitter->setSizes(QList <int> () << int(this->width() / 2) << int(this->width() / 2));

    QVariant var2 = settings.value(SETTINGS_VSPLITTER);
    if (var2.isValid() == true)
        m_vsplitter->restoreState(var2.toByteArray());
    else
        m_vsplitter->setSizes(QList <int> () << int(this->width() / 2) << int(this->width() / 2));

    registerBoardTransport();
    // A Show Tree cue that plays or stops the timeline plays it as Play here.
    if (TimelineCues *tl = m_doc->timelineCues())
    {
        QPointer<ShowManager> self(this);
        tl->setPlayer([self](Show *show, qint64 ms) {
            return !self.isNull() && self->playForCue(show, ms);
        });
    }
}

ShowManager::~ShowManager()
{
    // A rehearsal left running gives the output and the GOs back.
    if (!m_rehearsal.isNull())
    {
        m_rehearsal->end();
        VideoProvider::setInline(false);
    }
    if (!m_boardTransport.isNull() && s_instance == this)
        m_boardTransport->clearTimeline();
    QSettings settings;
    settings.setValue(SETTINGS_HSPLITTER, m_splitter->saveState());
    settings.setValue(SETTINGS_VSPLITTER, m_vsplitter->saveState());

    ShowManager::s_instance = NULL;
}

ShowManager* ShowManager::instance()
{
    return s_instance;
}

void ShowManager::clearContents()
{
    // A board in this Timeline's mode goes back to Cues (said), not on to the next show's.
    if (!m_boardTransport.isNull() && s_instance == this)
        m_boardTransport->clearTimeline();
    hideRightEditor();
    showSceneEditor(NULL);
    m_showview->resetView();
    m_showsCombo->clear();
    m_show = NULL;
    m_currentScene = NULL;
    m_currentTrack = NULL;
}

void ShowManager::initActions()
{
    /* Manage actions */
    m_addShowAction = new QAction(QIcon(":/show.png"),
                                   tr("New s&how"), this);
    m_addShowAction->setShortcut(QKeySequence("CTRL+H"));
    connect(m_addShowAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddShow()));

    m_renameShowAction = new QAction(QIcon(":/editclear.png"),
                                     tr("&Rename show…"), this);
    m_renameShowAction->setToolTip(tr("Rename the current show"));
    connect(m_renameShowAction, SIGNAL(triggered(bool)),
            this, SLOT(slotRenameShow()));

    m_deleteShowAction = new QAction(QIcon(":/editdelete.png"),
                                     tr("&Delete show…"), this);
    m_deleteShowAction->setToolTip(tr("Delete the current show"));
    connect(m_deleteShowAction, SIGNAL(triggered(bool)),
            this, SLOT(slotDeleteShow()));

    m_undoAction = new QAction(QIcon(":/back.png"), tr("&Undo"), this);
    m_undoAction->setShortcut(QKeySequence::Undo);   // Ctrl/Cmd+Z
    m_undoAction->setToolTip(tr("Undo the last timeline edit"));
    m_undoAction->setEnabled(false);
    connect(m_undoAction, SIGNAL(triggered(bool)), this, SLOT(slotUndo()));

    m_addTrackAction = new QAction(QIcon(":/edit_add.png"),
                                   tr("Add a &track or an existing function"), this);
    // Shown beside it; the key itself is the app's ⌘N (App::newThing()).
    m_addTrackAction->setShortcut(QKeySequence("CTRL+N"));
    m_addTrackAction->setShortcutContext(Qt::WidgetShortcut);
    connect(m_addTrackAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddItem()));

    m_addSequenceAction = new QAction(QIcon(":/sequence.png"),
                                    tr("New s&equence"), this);
    m_addSequenceAction->setShortcut(QKeySequence("CTRL+E"));
    connect(m_addSequenceAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddSequence()));

    m_addAudioAction = new QAction(QIcon(":/audio.png"),
                                    tr("New &audio"), this);
    // No key: Cmd/Ctrl+A is Select All.
    connect(m_addAudioAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddAudio()));

    m_addVideoAction = new QAction(QIcon(":/video.png"),
                                    tr("New vi&deo"), this);
    // No key: Cmd/Ctrl+D is Duplicate (below), as in every list.
    connect(m_addVideoAction, SIGNAL(triggered(bool)),
            this, SLOT(slotAddVideo()));

    /* Edit actions */
    // Cmd/Ctrl+D: the selected clip again, else the current track
    // (slotDuplicate(), as the timeline's own EditKeys do).
    m_duplicateAction = new QAction(QIcon(":/editcopy.png"), tr("D&uplicate"), this);
    m_duplicateAction->setObjectName(QStringLiteral("editDuplicate"));
    m_duplicateAction->setShortcut(QKeySequence("CTRL+D"));
    m_duplicateAction->setToolTip(tr("The selected clip again right after itself, "
                                     "else the selected track again as a new track"));
    m_duplicateAction->setEnabled(false);
    connect(m_duplicateAction, SIGNAL(triggered(bool)),
            this, SLOT(slotDuplicate()));

    // Cmd/Ctrl+A: every clip on the timeline. Not one of event()'s page
    // keys: the key goes to the action only when the focused widget leaves
    // it (a text field keeps its own Select All), and the Functions list
    // beside the timeline, which selects one row at a time, has none.
    m_selectAllAction = new QAction(tr("Select &All"), this);
    m_selectAllAction->setObjectName(QStringLiteral("editSelectAll"));
    m_selectAllAction->setShortcut(QKeySequence("CTRL+A"));
    m_selectAllAction->setToolTip(tr("Every clip on the timeline"));
    connect(m_selectAllAction, SIGNAL(triggered(bool)),
            this, SLOT(slotSelectAll()));

    m_copyAction = new QAction(QIcon(":/editcopy.png"),
                                tr("&Copy"), this);
    m_copyAction->setShortcut(QKeySequence("CTRL+C"));
    connect(m_copyAction, SIGNAL(triggered(bool)),
            this, SLOT(slotCopy()));
    m_copyAction->setEnabled(false);

    m_pasteAction = new QAction(QIcon(":/editpaste.png"),
                               tr("&Paste"), this);
    m_pasteAction->setShortcut(QKeySequence("CTRL+V"));
    connect(m_pasteAction, SIGNAL(triggered(bool)),
            this, SLOT(slotPaste()));
    m_pasteAction->setEnabled(false);

    m_deleteAction = new QAction(QIcon(":/editdelete.png"),
                                 tr("&Delete"), this);
    m_deleteAction->setShortcut(QKeySequence("Delete"));
    connect(m_deleteAction, SIGNAL(triggered(bool)),
            this, SLOT(slotDelete()));
    m_deleteAction->setEnabled(false);

    m_colorAction = new QAction(QIcon(":/color.png"),
                                tr("Change Co&lour…"), this);
    m_colorAction->setShortcut(QKeySequence("CTRL+L"));
    connect(m_colorAction, SIGNAL(triggered(bool)),
           this, SLOT(slotChangeColor()));
    m_colorAction->setEnabled(false);

    m_lockAction = new QAction(QIcon(":/lock.png"),
                               tr("Lock item"), this);
    m_lockAction->setShortcut(QKeySequence("CTRL+K"));
    connect(m_lockAction, SIGNAL(triggered()),
            this, SLOT(slotChangeLock()));
    m_lockAction->setEnabled(false);

    m_timingsAction = new QAction(QIcon(":/speed.png"),
                                  tr("Start Time and Duration…"), this);
    m_timingsAction->setShortcut(QKeySequence("CTRL+T"));
    connect(m_timingsAction, SIGNAL(triggered()),
            this, SLOT(slotShowTimingsTool()));
    m_timingsAction->setEnabled(false);

    m_snapGridAction = new QAction(QIcon(":/grid.png"),
                                   tr("Snap to &Grid"), this);
    m_snapGridAction->setShortcut(QKeySequence("CTRL+G"));
    m_snapGridAction->setCheckable(true);
    connect(m_snapGridAction, SIGNAL(triggered(bool)),
           this, SLOT(slotToggleSnapToGrid(bool)));

    m_stopAction = new QAction(QIcon(":/player_stop.png"),
                                 tr("St&op"), this);
    m_stopAction->setShortcut(QKeySequence("CTRL+SPACE"));
    connect(m_stopAction, SIGNAL(triggered(bool)),
            this, SLOT(slotStopInPlace()));

    // The play chip: Play when stopped, Stop while it plays (Space too).
    // updatePlayStopChip() keeps its word and icon on the real state.
    m_playAction = new QAction(QIcon(":/player_play.png"),
                                 tr("&Play"), this);
    m_playAction->setShortcut(QKeySequence("SPACE"));
    m_playAction->setAutoRepeat(false);     // held down: once, not play and stop in turn
    connect(m_playAction, SIGNAL(triggered(bool)),
            this, SLOT(slotPlayStop()));
    // On the page itself too: Space works while the tab is up even where
    // the chip is out of sight (a narrow window, timecode follow).
    addAction(m_playAction);
    addAction(m_stopAction);
    /* The add actions' keys on the page too (bench 060b R2.1: they lived
       only in menus, so ⌘D did nothing while no menu was open). Only with
       the focus on the page, so the Show Tree's and the Studio's ⌘D stay
       theirs; event() claims them before the window's own. Add a track is
       the app's ⌘N. */
    for (QAction *a : { m_addSequenceAction, m_addAudioAction, m_addVideoAction, m_duplicateAction,
                        m_selectAllAction })
    {
        a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        addAction(a);
    }
    // Following timecode the chip is greyed (its Space with it): Space then
    // says why instead of doing nothing silently (updateTransportEnabled()).
    // Zoom the timeline with Logic's keys (no menu item: the count stays).
    for (int dir : { 1, -1 })
    {
        QAction *z = new QAction(dir > 0 ? tr("Zoom Timeline In") : tr("Zoom Timeline Out"), this);
        z->setShortcut(QKeySequence(dir > 0 ? QStringLiteral("CTRL+RIGHT") : QStringLiteral("CTRL+LEFT")));
        z->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(z, &QAction::triggered, this, [this, dir]() { m_showview->zoomKey(dir); });
        addAction(z);
    }
    m_followSpaceShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    m_followSpaceShortcut->setEnabled(false);
    connect(m_followSpaceShortcut, &QShortcut::activated, this, &ShowManager::sayFollowingTimecode);

    /* Rehearse (board Q445): in the play chip's menu, beside Stop. While a
       rehearsal runs Space and Return are the student's GO on this page. */
    m_rehearseAction = new QAction(tr("Rehearse\u2026"), this);
    m_rehearseAction->setObjectName(QStringLiteral("rehearse"));
    connect(m_rehearseAction, &QAction::triggered, this, &ShowManager::slotRehearse);
    for (const QKeySequence &key : { QKeySequence(Qt::Key_Space), QKeySequence(Qt::Key_Return),
                                     QKeySequence(Qt::Key_Enter) })
    {
        QShortcut *sc = new QShortcut(key, this);
        sc->setEnabled(false);
        sc->setAutoRepeat(false);       // a held key is one GO, as the Run tab's
        connect(sc, &QShortcut::activated, this, &ShowManager::rehearseGo);
        m_rehearseGoKeys << sc;
    }

    {
        // On, the clock sits on the accent (the checked look reads on its own,
        // icon only on a narrow window).
        const QPixmap clock = QIcon(QStringLiteral(":/clock.png")).pixmap(32, 32);
        QPixmap on(clock.size());
        on.fill(Qt::transparent);
        {
            QPainter p(&on);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(QApplication::palette().color(QPalette::Highlight));
            p.drawRoundedRect(QRectF(on.rect()), 6, 6);
            p.drawPixmap(QRect(3, 3, on.width() - 6, on.height() - 6), clock);
        }
        QIcon followIcon;
        followIcon.addPixmap(clock, QIcon::Normal, QIcon::Off);
        followIcon.addPixmap(on, QIcon::Normal, QIcon::On);
        followIcon.addPixmap(on, QIcon::Active, QIcon::On);
        m_followMtcAction = new QAction(followIcon, tr("Follow &MIDI Time Code"), this);
    }
    m_followMtcAction->setCheckable(true);
    m_followMtcAction->setToolTip(tr("Follow incoming MIDI Time Code (e.g. from Logic). "
                                     "The timeline chases the timecode; when it stops, the "
                                     "show holds for manual GO."));
    connect(m_followMtcAction, SIGNAL(toggled(bool)),
            this, SLOT(slotFollowMtcToggled(bool)));
}

void ShowManager::initToolbar()
{
    // Add a toolbar to the dock area
    m_toolbar = new QToolBar("Show Manager", this);
    m_toolbar->setFloatable(false);
    m_toolbar->setMovable(false);
    // Matches the app-wide 20x20 toolbar convention (was unset — see
    // fixturemanager.cpp's initToolBar for the full reasoning).
    m_toolbar->setIconSize(QSize(20, 20));
    layout()->addWidget(m_toolbar);
    // On show in the main window's top bar while this is the current tab.
    MainBar::registerTabTools(this, m_toolbar);

    // "Show" — which show container to work on: New/Rename/Delete. Distinct
    // from "Edit" below: this is about WHICH show, not what's in it.
    m_showButton = new QToolButton(m_toolbar);
    m_showButton->setText(tr("Show"));
    m_showButton->setIcon(QIcon(":/show.png"));
    m_showButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *showButtonMenu = new QMenu(m_showButton);
    showButtonMenu->addAction(m_addShowAction);
    showButtonMenu->addSeparator();
    showButtonMenu->addAction(m_renameShowAction);
    showButtonMenu->addAction(m_deleteShowAction);
    m_showButton->setMenu(showButtonMenu);
    m_toolbar->addWidget(m_showButton);

    /* Which show: a menu button reading the show's name, the shows ticked
       in its menu (MenuButton's style, as the Rig Overview's footer). The
       combo stays as the list's model, hidden. */
    m_showsCombo = new QComboBox(this);
    m_showsCombo->setObjectName(QStringLiteral("showsModel"));
    m_showsCombo->setPlaceholderText(tr("No show"));
    m_showsCombo->setToolTip(tr("The show on the timeline: pick another from the list"));
    connect(m_showsCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotShowsComboChanged(int)));
    m_showsButton = new ComboMenuButton(m_showsCombo, QString(), this);
    m_showsButton->setObjectName(QStringLiteral("showsMenu"));
    m_showsButton->setMaxValueWidth(220);
    m_toolbar->addWidget(m_showsButton);
    m_toolbar->addSeparator();

    // "Edit" — everything that touches the open show's contents: adding a
    // track/sequence/audio/video item, and editing whatever is selected.
    // Entries stay individually enabled/disabled by the existing selection
    // logic (updateActionsAvailability(), unchanged), so with nothing
    // selected the add-item actions remain usable while Copy/Delete/etc.
    // show up grayed rather than as always-present toolbar clutter.
    m_editButton = new QToolButton(m_toolbar);
    m_editButton->setText(tr("Edit"));
    m_editButton->setIcon(QIcon(":/edit.png"));
    m_editButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *editButtonMenu = new QMenu(m_editButton);
    addEditAddActions(editButtonMenu);
    editButtonMenu->addSeparator();
    editButtonMenu->addAction(m_undoAction);
    editButtonMenu->addAction(m_copyAction);
    editButtonMenu->addAction(m_pasteAction);
    editButtonMenu->addAction(m_duplicateAction);
    editButtonMenu->addAction(m_selectAllAction);
    editButtonMenu->addAction(m_deleteAction);
    editButtonMenu->addSeparator();
    editButtonMenu->addAction(m_colorAction);
    editButtonMenu->addAction(m_lockAction);
    editButtonMenu->addAction(m_timingsAction);
    connect(editButtonMenu, &QMenu::aboutToShow, this, &ShowManager::updateDuplicateAction);
    m_editButton->setMenu(editButtonMenu);
    m_editAction = m_toolbar->addWidget(m_editButton);

    /* "View" — what the page shows, each part on or off: the video, the
       rig beside it, the functions list (his ask 2026-12-22: the Rig on
       the viewer's far right went unseen on a wide window). */
    m_viewButton = new QToolButton(m_toolbar);
    m_viewButton->setObjectName(QStringLiteral("timelineViewMenu"));
    m_viewButton->setText(tr("View"));
    m_viewButton->setIcon(QIcon(":/tabview.png"));
    m_viewButton->setToolTip(tr("What the Timeline shows: the video, the rig, the functions list"));
    m_viewButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *viewButtonMenu = new QMenu(m_viewButton);
    m_viewVideoAction = viewButtonMenu->addAction(tr("Video"));
    m_viewVideoAction->setObjectName(QStringLiteral("viewVideo"));
    m_viewVideoAction->setCheckable(true);
    m_viewVideoAction->setToolTip(tr("The viewer above the tracks: the frame under the playhead"));
    connect(m_viewVideoAction, &QAction::triggered, this, [this](bool on) {
        m_viewerAskedOn = on && m_show != NULL ? m_show->id() : Function::invalidId();
        setViewerShown(on);
    });
    m_viewRigAction = viewButtonMenu->addAction(tr("Rig"));
    m_viewRigAction->setObjectName(QStringLiteral("viewRig"));
    m_viewRigAction->setCheckable(true);
    m_viewRigAction->setToolTip(tr("The Rig Overview's live picture above the tracks, beside the video"));
    connect(m_viewRigAction, &QAction::triggered, this, [this](bool on) { setRigShown(on); });
    viewButtonMenu->addSeparator();
    m_viewFunctionsAction = viewButtonMenu->addAction(tr("Functions List"));
    m_viewFunctionsAction->setObjectName(QStringLiteral("viewFunctions"));
    m_viewFunctionsAction->setCheckable(true);
    m_viewFunctionsAction->setToolTip(tr("The functions to drag onto a track, left of the tracks"));
    connect(m_viewFunctionsAction, &QAction::triggered, this, [this](bool on) { setFunctionsListShown(on); });
    connect(viewButtonMenu, &QMenu::aboutToShow, this, &ShowManager::updateViewMenu);
    m_viewButton->setMenu(viewButtonMenu);
    m_toolbar->addWidget(m_viewButton);
    updateViewMenu();

    // Flanking stretches center the transport cluster below, the way a DAW
    // (e.g. Logic) centers its transport regardless of what's docked left/right.
    QWidget *leftStretch = new QWidget(this);
    leftStretch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolbar->addWidget(leftStretch);

    // --- Center cluster: position readout + length (always shown), then
    // exactly one of the manual-transport or MTC-follow widgets below,
    // toggled by slotFollowMtcToggled() as the only thing that changes which
    // is relevant. ---
    m_timeLabel = new QLabel("00:00:00.00");
    m_timeLabel->setFixedWidth(150);
    m_timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont timeFont = QApplication::font();
    timeFont.setBold(true);
    timeFont.setPixelSize(20);
    m_timeLabel->setFont(timeFont);
    // The clock goes first in the transport's panel (below), on this row.

    // Show LENGTH: not superfluous even with the timeline's own draggable end
    // handle — that handle can sit off-screen when the content runs long, so
    // this stays as an always-reachable way to set/inspect it regardless of
    // transport source.
    m_lengthButton = new QToolButton();
    m_lengthButton->setText(tr("Length…"));
    m_lengthButton->setToolTip(tr("Set the show's length — where the timeline ends and the "
                          "playhead parks. Content past it is not played."));
    m_lengthButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *lenMenu = new QMenu(m_lengthButton);
    QAction *lenSet = lenMenu->addAction(tr("Set Length…"));
    QAction *lenFit = lenMenu->addAction(tr("Fit to Content (auto)"));
    QAction *lenCur = lenMenu->addAction(tr("End at Current Playhead"));
    connect(lenSet, &QAction::triggered, this, [this]() {
        if (m_show == NULL)
            return;
        bool ok = false;
        const double cur = m_show->totalDuration() / 1000.0;
        // units-ok: seconds, not a length
        const double v = QInputDialog::getDouble(this, tr("Show length"),
                    tr("Length (seconds):"), cur, 0.25, 86400.0, 2, &ok);
        if (ok)
            slotShowLengthChangeRequested(quint32(v * 1000.0));
    });
    connect(lenFit, &QAction::triggered, this, [this]() {
        slotShowLengthChangeRequested(0);
    });
    connect(lenCur, &QAction::triggered, this, [this]() {
        if (m_show != NULL)
            slotShowLengthChangeRequested(m_showview->getTimeFromCursor());
    });
    m_lengthButton->setMenu(lenMenu);
    m_lengthAction = m_toolbar->addWidget(m_lengthButton);

    // Follow-MTC toggle: the authoritative place to switch between manual
    // (Timer) and MTC-driven timing for THIS show — reuses m_followMtcAction
    // as-is, the same action already wired to the Control menu and the
    // footer MTC chip's right-click menu (App), so all three stay in sync.
    // Always visible (not part of the manual/mtc split below) since you need
    // it reachable in both states: to arm follow from manual mode, and to
    // drop back out of it once following. Its own text already flips
    // between "Follow MTC (off)" and "● FOLLOWING MTC" (slotFollowMtcToggled),
    // so it doubles as the indicator — no separate read-only label needed.
    m_followMtcButton = new QToolButton(m_toolbar);
    m_followMtcButton->setDefaultAction(m_followMtcAction);
    m_toolbar->addWidget(m_followMtcButton);
    m_toolbar->addSeparator();

    // --- The transport: Play/Stop, to start, cycle, count-in, click, time
    // division, BPM. Always on the bar (bench 9.16: hidden while following
    // MTC, it was gone for a show that follows); greyed out while following,
    // each control saying why (updateTransportEnabled()). ---
    m_transportManualWidget = new TransportPanel(this);
    m_transportManualWidget->setObjectName(QStringLiteral("transportPanel"));
    QHBoxLayout *manualLay = new QHBoxLayout(m_transportManualWidget);
    manualLay->setContentsMargins(6, 2, 6, 2);

    // Play/Stop is the primary (single-click) action and says what a press
    // does; To Start beside it is the way back to 0.
    m_playStopButton = new QToolButton(m_transportManualWidget);
    m_playStopButton->setObjectName(QStringLiteral("transportPlay"));
    m_playStopButton->setDefaultAction(m_playAction);
    m_playStopButton->setPopupMode(QToolButton::MenuButtonPopup);
    QMenu *playStopMenu = new QMenu(m_playStopButton);
    playStopMenu->addAction(m_stopAction);
    playStopMenu->addAction(m_rehearseAction);
    m_playStopButton->setMenu(playStopMenu);
    manualLay->addWidget(m_playStopButton);

    // Go to start before the chip; cycle, A / B, count-in and click after it.
    initTransportBar(manualLay);
    // The clock first, in the same panel (bench 9: one row, the clock and
    // its buttons together, as a DAW's control bar).
    manualLay->insertWidget(0, m_timeLabel);
    manualLay->insertSpacing(1, 4);

    m_timeDivisionCombo = new QComboBox(m_transportManualWidget);
    m_timeDivisionCombo->setObjectName(QStringLiteral("transportTimeDivisionModel"));
    m_timeDivisionCombo->addItem(tr("Time"), Show::Time);
    m_timeDivisionCombo->addItem("BPM 4/4", Show::BPM_4_4);
    m_timeDivisionCombo->addItem("BPM 3/4", Show::BPM_3_4);
    m_timeDivisionCombo->addItem("BPM 2/4", Show::BPM_2_4);
    m_timeDivisionCombo->setToolTip(tr("Time division: the ruler in time, or in bars of 4/4, 3/4 or 2/4"));
    connect(m_timeDivisionCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotTimeDivisionTypeChanged(int)));
    m_timeDivisionButton = new ComboMenuButton(m_timeDivisionCombo, tr("Time division"), m_transportManualWidget);
    m_timeDivisionButton->setObjectName(QStringLiteral("transportTimeDivision"));
    manualLay->addWidget(m_timeDivisionButton);

    m_bpmField = new QSpinBox(m_transportManualWidget);
    m_bpmField->setFixedWidth(70);
    m_bpmField->setMinimum(10);
    m_bpmField->setMaximum(240);
    m_bpmField->setValue(120);
    // The tempo: the ruler's bars (a BPM time division), the count-in and
    // the click. Editable at Time too, for the count-in and click.
    m_bpmField->setToolTip(tr("Tempo (BPM): the ruler's bars, the count-in and the click"));
    connect(m_bpmField, SIGNAL(valueChanged(int)),
            this, SLOT(slotBPMValueChanged(int)));
    manualLay->addWidget(m_bpmField);

    /* The lower-use controls fold into this ⋯ menu as the row narrows, in
       steps (applyTransportOverflow(): Time division and tempo, Count-in,
       Click and Snap, A / B, Cycle, To Start); Play / Stop and the clock
       never do. Nothing is dropped: the panel in the menu holds
       the very same widgets. */
    m_transportLay = manualLay;
    m_moreButton = new QToolButton(m_transportManualWidget);
    m_moreButton->setObjectName(QStringLiteral("transportMore"));
    m_moreButton->setText(QStringLiteral("\u22EF"));
    m_moreButton->setToolTip(tr("More transport controls: time division and tempo, count-in, Click, Snap, A / B, Cycle and To Start"));
    m_moreButton->setPopupMode(QToolButton::InstantPopup);
    m_moreButton->setAutoRaise(true);
    m_moreButton->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; width: 0px; }"));
    QMenu *moreMenu = new QMenu(m_moreButton);
    m_morePanel = new QWidget(moreMenu);
    m_morePanel->setObjectName(QStringLiteral("transportMorePanel"));
    m_moreLay = new QVBoxLayout(m_morePanel);
    m_moreLay->setContentsMargins(8, 6, 8, 6);
    QWidgetAction *morePanelAction = new QWidgetAction(moreMenu);
    morePanelAction->setDefaultWidget(m_morePanel);
    moreMenu->addAction(morePanelAction);
    m_moreButton->setMenu(moreMenu);
    m_moreButton->hide();
    manualLay->addWidget(m_moreButton);
    // On this row, before Length.

    // --- MTC-follow setup: the timecode offset, beside the (greyed) transport
    // while following (m_followMtcButton above already shows the
    // "● FOLLOWING MTC" state, so no separate indicator here). ---
    m_transportMtcWidget = new QWidget(this);
    QHBoxLayout *mtcLay = new QHBoxLayout(m_transportMtcWidget);
    mtcLay->setContentsMargins(0, 0, 0, 0);

    // Timecode offset: which incoming SMPTE time maps to timeline 0. Logic
    // usually rolls from 01:00:00:00, so offer that as a one-click default.
    QToolButton *tcOffBtn = new QToolButton(m_transportMtcWidget);
    tcOffBtn->setObjectName(QStringLiteral("timecodeOffset"));
    m_tcOffsetButton = tcOffBtn;
    tcOffBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *tcMenu = new QMenu(tcOffBtn);
    QAction *tcHour = tcMenu->addAction(tr("Timeline 0 = 01:00:00:00 (Logic default)"));
    QAction *tcNow  = tcMenu->addAction(tr("Timeline 0 = Current Timecode"));
    QAction *tcZero = tcMenu->addAction(tr("No Offset (timeline 0 = 00:00:00:00)"));
    connect(tcHour, &QAction::triggered, this, [this]() {
        if (m_show) { m_show->setTimecodeOffset(3600000); m_doc->setModified(); }
        updateTcOffsetText(); });
    connect(tcNow, &QAction::triggered, this, [this]() {
        if (m_show) { m_show->setTimecodeOffset(m_doc->timecodeSource()->positionMs());
                      m_doc->setModified(); }
        updateTcOffsetText(); });
    connect(tcZero, &QAction::triggered, this, [this]() {
        if (m_show) { m_show->setTimecodeOffset(0); m_doc->setModified(); }
        updateTcOffsetText(); });
    // Ticked as the other menus' choices are: the offset it is set to.
    tcHour->setCheckable(true);
    tcZero->setCheckable(true);
    connect(tcMenu, &QMenu::aboutToShow, this, [this, tcHour, tcZero]() {
        const quint32 off = m_show != NULL ? m_show->timecodeOffset() : 0;
        tcHour->setChecked(off == 3600000);
        tcZero->setChecked(off == 0);
    });
    tcOffBtn->setMenu(tcMenu);
    mtcLay->addWidget(tcOffBtn);

    m_transportMtcAction = m_toolbar->addWidget(m_transportMtcWidget);

    QWidget *rightStretch = new QWidget(this);
    rightStretch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolbar->addWidget(rightStretch);

    // Snap to grid: the transport's Snap menu (Bar / Beat / 1/2 / 1/4 /
    // Off) took its button; Cmd+G still turns it on and off.
    addAction(m_snapGridAction);

    // The transport (docs/design/TIMELINE_TRANSPORT.md): the clock, to start,
    // the play chip, cycle, A / B, count-in, click, time division and tempo,
    // on the clock's row before Length, centred as a DAW's. One QWidgetAction
    // so it can move to a row of its own below when this one can't hold it
    // even compacted: the lower-use controls fold into its ⋯ (updateTransportFit()).
    QWidgetAction *transportAction = new QWidgetAction(this);
    transportAction->setDefaultWidget(m_transportManualWidget);
    m_transportManualAction = transportAction;
    m_toolbar->insertAction(m_lengthAction, m_transportManualAction);

    // Kept for the grid/snap row's old place; the transport never goes here.
    m_bottomToolbar = new QToolBar(this);
    m_bottomToolbar->setIconSize(QSize(20, 20));
    layout()->addWidget(m_bottomToolbar);
    m_bottomToolbar->hide();
    m_toolbar->installEventFilter(this);

    // The transport enabled or greyed, and the offset setup shown, by the
    // show's actual follow state (also handles later toggles, e.g. from a VC
    // Show Control widget or the global footer chip).
    slotFollowMtcToggled(m_followMtcAction->isChecked());

    // Match the main window's icon/text display preference.
    applyToolbarLabelMode();
}

void ShowManager::applyToolbarLabelMode()
{
    // Mirror App::TabLabelMode: 0 = Icon+Text (-> text under icon),
    // 1 = Icons only, 2 = Text only. Same "workspace/tabLabelMode" setting.
    Qt::ToolButtonStyle style = Qt::ToolButtonTextUnderIcon;
    const int mode = QSettings().value(QStringLiteral("workspace/tabLabelMode"), 0).toInt();
    if (mode == 1)
        style = Qt::ToolButtonIconOnly;
    else if (mode == 2)
        style = Qt::ToolButtonTextOnly;

    m_baseToolStyle = style;
    // In the top bar, words beside the icons (styleWhereShown()).
    const Qt::ToolButtonStyle shown = styleWhereShown(style);
    if (m_toolbar)
        m_toolbar->setToolButtonStyle(shown);
    if (m_bottomToolbar)
        m_bottomToolbar->setToolButtonStyle(style);
    // QToolBar::setToolButtonStyle only auto-applies to buttons it creates
    // from addAction(); a QToolButton added via addWidget() needs it set
    // directly.
    if (m_showButton)
        m_showButton->setToolButtonStyle(shown);
    if (m_editButton)
        m_editButton->setToolButtonStyle(shown);
    if (m_viewButton)
        m_viewButton->setToolButtonStyle(shown);
    if (m_lengthButton)
        m_lengthButton->setToolButtonStyle(shown);
    if (m_playStopButton)
        m_playStopButton->setToolButtonStyle(shown);
    for (QToolButton *b : { m_goStartButton, m_cycleButton, m_clickButton })
        if (b != nullptr)
            b->setToolButtonStyle(style == Qt::ToolButtonTextOnly ? style : Qt::ToolButtonIconOnly);
    if (m_followMtcButton)
        m_followMtcButton->setToolButtonStyle(shown);
    m_transportFitWidth = -1;
    updateTransportFit();
}

Qt::ToolButtonStyle ShowManager::styleWhereShown(Qt::ToolButtonStyle style) const
{
    /* MainBar takes the toolbar into the top bar (out from under this
       page) and puts the words beside the icons once; a compaction or
       label-mode pass after that must not put them back under (Windows CI,
       2026-12-11: the row fitted at level 0 there and "Show" sat under its
       icon in the top bar). */
    if (style == Qt::ToolButtonTextUnderIcon && m_toolbar != nullptr && !isAncestorOf(m_toolbar))
        return Qt::ToolButtonTextBesideIcon;
    return style;
}

void ShowManager::applyTransportCompaction(int level)
{
    /* Each step makes the row narrower, the controls all staying: 1 the
       "Time division:" words go (its button's tip says it) and the show's
       name narrows, 2 the row's buttons show their icons only, 3 the
       count-in's words shorten, the clock and the show's name narrow again,
       4 the timecode offset's "Timeline 0 = 01:00:00" becomes "TC 0…". */
    const bool iconsOnly = level >= 2 && m_baseToolStyle != Qt::ToolButtonTextOnly;
    const Qt::ToolButtonStyle style = iconsOnly ? Qt::ToolButtonIconOnly : styleWhereShown(m_baseToolStyle);
    if (m_timeDivisionButton != nullptr)
        m_timeDivisionButton->setLabel(level < 1 || m_overflowStage >= 1 ? tr("Time division") : QString());
    if (m_showsButton != nullptr)
        m_showsButton->setMaxValueWidth(level >= 3 ? 110 : level >= 1 ? 150 : 220);
    for (QToolButton *b : { m_showButton, m_editButton, m_viewButton, m_playStopButton, m_followMtcButton })
        if (b != nullptr)
            b->setToolButtonStyle(style);
    if (m_toolbar != nullptr)
        m_toolbar->setToolButtonStyle(style);
    if (m_lengthButton != nullptr)
        m_lengthButton->setText(level >= 3 ? tr("Len…") : tr("Length…"));
    m_tcOffsetShort = level >= 4;     // the offset's words go last
    updateTcOffsetText();
    // The menu buttons' own words: the value always shows.
    if (m_countInButton != nullptr)
        m_countInButton->setLabel(level >= 3 ? tr("Count") : tr("Count-in"));
    if (m_timeLabel != nullptr)
    {
        /* Never narrower than the clock itself in its own font: Linux's
           bold 20 px digits need 135, more than the 118 a Mac does. */
        const int clock = m_timeLabel->fontMetrics().horizontalAdvance(QStringLiteral("00:00:00.00")) + 6;
        m_timeLabel->setFixedWidth(qMax(level >= 3 ? 118 : 150, clock));
    }
}

void ShowManager::applyTransportOverflow(int stage)
{
    /* The fold priority, least used first; each stage folds one more group
       into the ⋯ menu:
         1 Time division and tempo
         2 Count-in
         3 Click and Snap
         4 the cycle's A and B
         5 Cycle
         6 To Start
       Play / Stop (and the clock) are never folded: they are the last thing
       standing, at every width the window allows. Rebuilt whole in the
       canonical order so the row reads the same whichever are out. */
    if (stage == m_overflowStage || m_transportLay == nullptr)
        return;
    m_overflowStage = stage;
    auto clear = [](QLayout *l) {
        while (l->count() > 0)
            delete l->takeAt(0);
    };
    clear(m_transportLay);
    clear(m_moreLay);
    QHBoxLayout *lay = m_transportLay;
    QList<QWidget *> shown;
    auto bar = [&](QWidget *w) { if (w != nullptr) { lay->addWidget(w); shown << w; } };
    lay->addWidget(m_timeLabel);
    lay->addSpacing(4);
    if (stage < 6)
        bar(m_goStartButton);
    bar(m_playStopButton);
    if (stage < 5)
        bar(m_cycleButton);
    if (stage < 4)
    {
        bar(m_cycleAButton);
        bar(m_cycleBButton);
    }
    if (stage < 2)
        bar(m_countInButton);
    if (stage < 3)
    {
        bar(m_clickButton);
        bar(m_snapButton);
    }
    if (stage < 1)
    {
        bar(m_timeDivisionButton);
        bar(m_bpmField);
    }
    lay->addWidget(m_moreButton);
    m_moreButton->setVisible(stage > 0);
    auto row = [&](const QList<QWidget *> &ws) {
        QHBoxLayout *r = new QHBoxLayout();
        r->setContentsMargins(0, 0, 0, 0);
        for (QWidget *w : ws)
            r->addWidget(w);
        r->addStretch(1);
        m_moreLay->addLayout(r);
        for (QWidget *w : ws)
            w->show();
    };
    if (stage >= 6)
        row({ m_goStartButton });
    if (stage >= 5)
        row({ m_cycleButton });
    if (stage >= 4)
        row({ m_cycleAButton, m_cycleBButton });
    if (stage >= 3)
        row({ m_clickButton, m_snapButton });
    if (stage >= 2)
        row({ m_countInButton });
    if (stage >= 1)
        row({ m_timeDivisionButton, m_bpmField });
    for (QWidget *w : shown)
        w->show();
    m_transportLay->activate();
}

void ShowManager::updateTransportFit()
{
    if (m_toolbar == nullptr || m_transportManualAction == nullptr || m_fittingTransport)
        return;
    const int width = m_toolbar->width();
    if (width <= 0 || width == m_transportFitWidth)
        return;
    m_fittingTransport = true;
    m_transportFitWidth = width;
    auto needed = [this]() {
        m_transportLay->invalidate();
        m_toolbar->layout()->invalidate();
        return m_toolbar->sizeHint().width();
    };
    /* On the one row, as whole as it fits: first the words shorten (the
       compaction levels, the offset's words staying), then controls fold
       into the ⋯ one step at a time, the words shortening again at each. A
       second row is never made. */
    int level = 0;
    bool fits = false;
    for (int stage = 0; stage <= 6 && !fits; ++stage)
    {
        applyTransportOverflow(stage);
        for (level = 0; level <= 3 && !fits; ++level)
        {
            applyTransportCompaction(level);
            fits = needed() <= width;
            if (fits)
                break;
        }
    }
    if (!fits)
    {
        level = 4;
        applyTransportCompaction(level);
    }
    m_transportManualAction->setVisible(true);
    m_transportManualWidget->show();
    m_bottomToolbar->setVisible(false);
    m_transportFitLevel = level;
    m_fittingTransport = false;
}

/*********************************************************************
 * Shows combo
 *********************************************************************/
void ShowManager::updateShowsCombo()
{
    int oldIndex = m_showsCombo->currentIndex();

    // protect poor Show Manager from drawing all the shows
    disconnect(m_showsCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotShowsComboChanged(int)));

    m_showsCombo->clear();
    foreach (Function* f, m_doc->functionsByType(Function::ShowType))
    {
        // Insert in ascii order
        int insertPosition = 0;
        while (insertPosition < m_showsCombo->count() &&
               QString::localeAwareCompare(m_showsCombo->itemText(insertPosition), f->name()) <= 0)
                    ++insertPosition;
        m_showsCombo->insertItem(insertPosition, f->name(), QVariant(f->id()));
    }
    if (m_showsCombo->count() > 0)
    {
        m_addTrackAction->setEnabled(true);
    }
    else
    {
        m_addTrackAction->setEnabled(false);
        m_addSequenceAction->setEnabled(false);
        m_addAudioAction->setEnabled(false);
        m_addVideoAction->setEnabled(false);
    }

    if (m_show == NULL || m_show->getTracksCount() == 0)
    {
        m_deleteAction->setEnabled(false);
        m_pasteAction->setEnabled(false);
    }
    else
    {
        if (m_doc->clipboard()->hasFunction())
            m_pasteAction->setEnabled(true);
        m_deleteAction->setEnabled(true);
    }

    connect(m_showsCombo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(slotShowsComboChanged(int)));

    if (m_showsCombo->count() == 0)
    {
        m_showview->resetView();
        // Named as on screen: the Show button's menu (there is no "New Show" button).
        m_showview->setEmptyMessage(tr("No show yet.\n\nChoose %1 ▸ %2 (top-left) to create one, "
            "then drop scenes, chasers or collections onto its tracks -- or drop a song "
            "here to start a show with it.")
            .arg(m_showButton != NULL ? m_showButton->text() : tr("Show"),
                 m_addShowAction != NULL ? m_addShowAction->text().remove(QLatin1Char('&')) : tr("New show")));
        m_show = NULL;
        m_currentScene = NULL;
        m_currentTrack = NULL;
        updateShowControls();
        return;
    }

    if (m_selectedShowIndex < 0 || m_selectedShowIndex >= m_showsCombo->count())
        m_selectedShowIndex = 0;

    m_showsCombo->setCurrentIndex(m_selectedShowIndex);

    if (oldIndex != m_selectedShowIndex)
        updateMultiTrackView();

    updateShowControls();
}

void ShowManager::slotShowsComboChanged(int idx)
{
    qDebug() << Q_FUNC_INFO << "Idx: " << idx;
    if (m_selectedShowIndex != idx)
    {
        // Another show: a rehearsal of this one ends, with its report.
        endRehearsal(true);
        m_selectedShowIndex = idx;
        // Undo history is per-show; switching shows starts fresh.
        clearUndo();
        hideRightEditor();
        updateMultiTrackView();
    }
}

void ShowManager::showSceneEditor(Scene *scene)
{
    if (m_sceneEditor != NULL)
    {
        emit functionManagerActive(false);       
        m_splitter->widget(1)->layout()->removeWidget(m_sceneEditor);
        m_splitter->widget(1)->hide();
        delete m_sceneEditor;
        m_sceneEditor = NULL;
    }

    if (scene == NULL)
        return;

    if (this->isVisible())
    {
        m_sceneEditor = new SceneEditor(m_splitter->widget(1), scene, m_doc, false);
        if (m_sceneEditor != NULL)
        {
            m_splitter->widget(1)->layout()->addWidget(m_sceneEditor);
            m_splitter->widget(1)->show();

            connect(this, SIGNAL(functionManagerActive(bool)),
                    m_sceneEditor, SLOT(slotFunctionManagerActive(bool)));
        }
    }
}

void ShowManager::hideRightEditor()
{
    if (m_currentEditor != NULL)
    {
        m_vsplitter->widget(1)->layout()->removeWidget(m_currentEditor);
        m_vsplitter->widget(1)->hide();
        delete m_currentEditor;
        m_currentEditor = NULL;
        m_editorFunctionID = Function::invalidId();
    }
}

void ShowManager::showRightEditor(Function *function)
{
    if (function != NULL && m_editorFunctionID == function->id())
        return;

    hideRightEditor();

    if (function == NULL || this->isVisible() == false)
        return;

    if (function->type() == Function::ChaserType)
    {
        Chaser *chaser = qobject_cast<Chaser*> (function);
        ChaserEditor *ed = new ChaserEditor(m_vsplitter->widget(1), chaser, m_doc);
        // A cue list's chaser (D13): its steps and name are the Show Tree's.
        if (m_doc->showTree()->isGenerated(chaser->id()))
            ed->setLocked(ShowTreeView::lockedBanner(ed, m_doc, chaser->id()));
        m_currentEditor = ed;
        if (m_currentEditor != NULL)
        {
            connect(m_currentEditor, SIGNAL(stepSelectionChanged(int)),
                    this, SLOT(slotStepSelectionChanged(int)));
        }
    }
    else if (function->type() == Function::SequenceType)
    {
        Sequence *sequence = qobject_cast<Sequence*> (function);
        m_currentEditor = new ChaserEditor(m_vsplitter->widget(1), sequence, m_doc);
        if (m_currentEditor != NULL)
        {
            ChaserEditor *editor = qobject_cast<ChaserEditor*>(m_currentEditor);

            editor->showOrderAndDirection(false);

            /** Signal from chaser editor to scene editor.
             *  When a step is clicked apply values immediately */
            connect(m_currentEditor, SIGNAL(applyValues(QList<SceneValue>&)),
                    m_sceneEditor, SLOT(slotSetSceneValues(QList <SceneValue>&)));

            /** Signal from scene editor to chaser editor.
             *  When a fixture value is changed, update the selected chaser step */
            connect(m_sceneEditor, SIGNAL(fixtureValueChanged(SceneValue,bool)),
                    m_currentEditor, SLOT(slotUpdateCurrentStep(SceneValue,bool)));

            connect(m_currentEditor, SIGNAL(stepSelectionChanged(int)),
                    this, SLOT(slotStepSelectionChanged(int)));
        }
    }
    else if (function->type() == Function::AudioType)
    {
        m_currentEditor = new AudioEditor(m_vsplitter->widget(1), qobject_cast<Audio*> (function), m_doc);
    }
    else if (function->type() == Function::RGBMatrixType)
    {
        m_currentEditor = new RGBMatrixEditor(m_vsplitter->widget(1), qobject_cast<RGBMatrix*> (function), m_doc);
    }
    else if (function->type() == Function::EFXType)
    {
        m_currentEditor = new EFXEditor(m_vsplitter->widget(1), qobject_cast<EFX*> (function), m_doc);
    }
    else if (function->type() == Function::VideoType)
    {
        m_currentEditor = new VideoEditor(m_vsplitter->widget(1), qobject_cast<Video*> (function), m_doc);
    }
    else
        return;

    if (m_currentEditor != NULL)
    {
        m_vsplitter->widget(1)->layout()->addWidget(m_currentEditor);
        m_vsplitter->widget(1)->show();
        m_currentEditor->show();
        m_editorFunctionID = function->id();
    }

}

bool ShowManager::askShowName(const QString &suggested, QString *name)
{
    bool ok = false;
    const QString typed = QInputDialog::getText(this, tr("Show name setup"), tr("Show name:"),
                                                QLineEdit::Normal, suggested, &ok);
    if (ok == false)
        return false;
    *name = typed.isEmpty() ? suggested : typed;
    return true;
}

Show *ShowManager::createShow(const QString &name)
{
    Show *show = new Show(m_doc);
    show->setName(name);
    if (m_doc->addFunction(show) == false)
    {
        delete show;
        return NULL;
    }
    m_show = show;
    // modify the new selected Show index
    int insertPosition = 0;
    while (insertPosition < m_showsCombo->count() &&
            QString::localeAwareCompare(m_showsCombo->itemText(insertPosition), m_show->name()) <= 0)
        ++insertPosition;
    m_selectedShowIndex = insertPosition;
    updateShowsCombo();
    /* The new show at the list place of the one shown (it sorts just
       before it) leaves the combo's index as it was, and updateShowsCombo()
       redraws only on a change: the timeline kept the old show's tracks
       while every edit went to the new one (bench R2.10, build 6432). */
    if (m_undoShowId != show->id())
        updateMultiTrackView();
    m_copyAction->setEnabled(false);
    if (m_doc->clipboard()->hasFunction())
        m_pasteAction->setEnabled(true);
    showSceneEditor(NULL);
    hideRightEditor();
    m_currentScene = NULL;
    m_currentTrack = NULL;
    return m_show;
}

void ShowManager::slotAddShow()
{
    const QString defaultName = QString("%1 %2").arg(tr("New Show")).arg(m_doc->nextFunctionID());
    QString showName;
    if (askShowName(defaultName, &showName))
        createShow(showName);
}

void ShowManager::slotRenameShow()
{
    if (m_show == NULL || refuseWhileLocked())
        return;

    bool ok = false;
    QString name = QInputDialog::getText(this, tr("Rename show"),
                                         tr("Show name:"), QLineEdit::Normal,
                                         m_show->name(), &ok);
    if (ok == false || name.trimmed().isEmpty())
        return;

    m_show->setName(name.trimmed());
    m_doc->setModified();
    // Rebuild the combo (keeps it alphabetically sorted + reselects this show).
    m_selectedShowIndex = -1;
    for (int i = 0; i < m_showsCombo->count(); i++)
        if (m_showsCombo->itemData(i).toUInt() == m_show->id())
            m_selectedShowIndex = i;
    updateShowsCombo();
}

void ShowManager::slotDeleteShow()
{
    if (m_show == NULL || refuseWhileLocked())
        return;

    if (QMessageBox::question(this, tr("Delete show"),
            tr("Delete the show \"%1\"? This removes its timeline (tracks and "
               "their timing); the scenes/chasers it references are NOT deleted. "
               "(Undo brings it back.)")
                .arg(m_show->name()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    if (m_show->isRunning())
        m_show->stopAndWait();

    const quint32 id = m_show->id();
    const QString name = m_show->name();
    hideRightEditor();
    showSceneEditor(NULL);
    m_currentScene = NULL;
    m_currentTrack = NULL;
    /* The step Build's Delete makes. slotFunctionRemoved() draws a timeline
       that is left while this one goes: it knows it by m_selectedShowIndex,
       so that is not touched here (set to 0 first, the page kept the deleted
       one's tracks, dead, and the picker could not get off it). */
    ProgrammingManager::deleteFunctionsUndoably(m_doc, { id });
    updateShowsCombo();
    // The picker already stood where the one left is: draw it all the same.
    if (m_show == NULL && m_showsCombo->count() > 0)
        updateMultiTrackView();
    if (m_doc->function(id) != NULL)
        return;
    m_deletedShow = id;
    m_deletedShowStamp = m_doc->paletteOps()->undoStamp();
    if (m_undoAction != NULL)
        m_undoAction->setEnabled(true);
    setStatus(tr("Deleted the show \"%1\". Undo brings it back.").arg(name));
}

bool ShowManager::deletedShowIsNewer() const
{
    if (m_deletedShow == Function::invalidId() || m_doc->paletteOps()->undoStamp() != m_deletedShowStamp
        || (!m_undoStack.isEmpty() && m_undoStack.last().stamp > m_deletedShowStamp))
        return false;
    return !treeStepIsNewer() || m_doc->showTree()->undoStamp() < m_deletedShowStamp;
}

void ShowManager::updateShowControls()
{
    const bool hasShow = (m_showsCombo != NULL && m_showsCombo->count() > 0);
    if (m_renameShowAction != NULL)
        m_renameShowAction->setEnabled(hasShow);
    if (m_deleteShowAction != NULL)
        m_deleteShowAction->setEnabled(hasShow);
    if (m_addTrackAction != NULL)
        m_addTrackAction->setEnabled(hasShow);
}

/*********************************************************************
 * Undo (coarse whole-timeline snapshots)
 *********************************************************************/

ShowManager::TimelineSnapshot ShowManager::captureSnapshot() const
{
    TimelineSnapshot snap;
    if (m_show == NULL)
        return snap;

    foreach (Track *track, m_show->tracks())
    {
        TrackSnapshot ts;
        ts.name = track->name();
        ts.mute = track->isMute();
        ts.color = track->color();
        ts.sceneID = track->getSceneID();
        ts.locked = track->isLocked();
        ts.solo = track->isSolo();
        ts.soloSafe = track->isSoloSafe();
        ts.holdLast = track->isHoldLast();
        ts.playMode = int(track->playMode());
        ts.priority = int(track->priority());
        ts.intensity = track->intensity();
        foreach (ShowFunction *sf, track->showFunctions())
        {
            SFSnapshot fs;
            fs.functionID = sf->functionID();
            fs.startTime = sf->startTime();
            fs.duration = sf->duration();
            fs.sourceOffset = sf->sourceOffset();
            fs.color = sf->color();
            fs.locked = sf->isLocked();
            fs.tempoBpm = sf->tempoBpm();
            fs.downbeatMs = sf->downbeatMs();
            fs.tempoSource = int(sf->tempoSource());
            fs.tempoPoints = sf->tempoPoints();
            fs.tempoSteadyFrom = sf->tempoSteadyFromMs();
            fs.beatsPerBar = sf->beatsPerBar();
            fs.cueTimes = sf->cueTimes();
            ts.funcs.append(fs);
        }
        snap.tracks.append(ts);
    }
    snap.markers = m_show->markers();
    snap.stamp = PaletteOps::nextUndoStamp();
    return snap;
}

void ShowManager::pushUndoSnapshot()
{
    if (m_show == NULL)
        return;

    m_undoStack.append(captureSnapshot());
    // Keep only the last handful of changes.
    const int kMaxUndo = 25;
    while (m_undoStack.count() > kMaxUndo)
        m_undoStack.removeFirst();

    if (m_undoAction != NULL)
        m_undoAction->setEnabled(true);
}

void ShowManager::restoreSnapshot(const TimelineSnapshot &snap)
{
    if (m_show == NULL)
        return;

    // The current selection/editor point into objects we're about to delete.
    hideRightEditor();
    showSceneEditor(NULL);
    m_currentTrack = NULL;
    m_currentScene = NULL;

    // Tear down the current tracks (removeTrack deletes the Track + its
    // ShowFunctions). Iterate over a copied id list — tracks() is live.
    QList<quint32> ids;
    foreach (Track *t, m_show->tracks())
        ids.append(t->id());
    foreach (quint32 id, ids)
        m_show->removeTrack(id);

    // Rebuild tracks + their placed functions.
    foreach (const TrackSnapshot &ts, snap.tracks)
    {
        Track *track = new Track(ts.sceneID);
        track->setName(ts.name);
        track->setMute(ts.mute);
        track->setColor(ts.color);
        track->setSolo(ts.solo);
        track->setSoloSafe(ts.soloSafe);
        track->setHoldLast(ts.holdLast);
        track->setPlayMode(Track::PlayMode(ts.playMode));
        track->setPriority(Track::Priority(ts.priority));
        track->setIntensity(ts.intensity);
        m_show->addTrack(track);
        foreach (const SFSnapshot &fs, ts.funcs)
        {
            ShowFunction *sf = track->createShowFunction(fs.functionID);
            sf->setStartTime(fs.startTime);
            sf->setDuration(fs.duration);
            sf->setSourceOffset(fs.sourceOffset);
            sf->setColor(fs.color);
            sf->setLocked(fs.locked);
            sf->setTempo(fs.tempoBpm, fs.downbeatMs, ShowFunction::TempoSource(fs.tempoSource));
            sf->setTempoMap(fs.tempoPoints, fs.tempoSteadyFrom);
            sf->setBeatsPerBar(fs.beatsPerBar);
            sf->setCueTimes(fs.cueTimes);
        }
        // Last: a locked track takes no more items.
        track->setLocked(ts.locked);
    }

    // Replace markers.
    const QList<quint32> curKeys = m_show->markers().keys();
    foreach (quint32 k, curKeys)
        m_show->removeMarker(k);
    QMapIterator<quint32, ShowMarker> mit(snap.markers);
    while (mit.hasNext())
    {
        mit.next();
        // Whole: the cue-list link, Stop Here and the follow binding too.
        m_show->setMarkerData(mit.key(), mit.value());
    }

    m_doc->setModified();
    updateMultiTrackView();
}

bool ShowManager::treeStepIsNewer() const
{
    const ShowTreeController *st = m_doc->showTree();
    if (st == NULL || !st->canUndo() || !CueListItem::isTimelineStep(st->undoStamp()))
        return false;
    return m_undoStack.isEmpty() || st->undoStamp() > m_undoStack.last().stamp;
}

void ShowManager::slotUndo()
{
    // A timeline deleted since the last edit here: back, and the one shown.
    if (deletedShowIsNewer())
    {
        const quint32 id = m_deletedShow;
        m_deletedShow = Function::invalidId();
        m_doc->paletteOps()->undo();
        updateShowsCombo();
        const int row = m_showsCombo->findData(id);
        if (row >= 0 && (m_show == NULL || m_show->id() != id))
        {
            endRehearsal(true);
            m_selectedShowIndex = row;
            m_showsCombo->blockSignals(true);
            m_showsCombo->setCurrentIndex(row);
            m_showsCombo->blockSignals(false);
            hideRightEditor();
            updateMultiTrackView();
        }
        if (m_undoAction != NULL)
            m_undoAction->setEnabled(m_undoStack.isEmpty() == false || treeStepIsNewer());
        return;
    }
    /* A Show Tree step made on a cue-list clip after the last timeline
       change: that first (the clip re-reads the tree). */
    if (m_show != NULL && treeStepIsNewer())
    {
        m_doc->showTree()->undo();
        if (m_undoAction != NULL)
            m_undoAction->setEnabled(m_undoStack.isEmpty() == false || treeStepIsNewer());
        return;
    }
    if (m_undoStack.isEmpty() || m_show == NULL)
        return;

    // Don't disturb a live playback with a structural rebuild.
    if (m_show->isRunning())
        m_show->stopAndWait();

    TimelineSnapshot snap = m_undoStack.takeLast();
    restoreSnapshot(snap);

    if (m_undoAction != NULL)
        m_undoAction->setEnabled(m_undoStack.isEmpty() == false || treeStepIsNewer());
}

void ShowManager::slotAddItem()
{
    if (m_show == NULL || refuseWhileLocked())
        return;

    FunctionSelection fs(this, m_doc);
    // Forbid self-containment
    QList<quint32> disabledList;
    foreach (Function* function, m_doc->functions())
    {
        if (function->contains(m_show->id()))
            disabledList << function->id();
    }
    fs.setDisabledFunctions(disabledList);

    fs.setMultiSelection(false);
    fs.setFilter(Function::SceneType | Function::ChaserType | Function::SequenceType | Function::AudioType | Function::RGBMatrixType | Function::EFXType | Function::CollectionType);
    fs.disableFilters(Function::ShowType | Function::ScriptType);
    fs.showNewTrack(true);

    if (fs.exec() == QDialog::Accepted)
    {
        QList <quint32> ids = fs.selection();
        if (ids.count() == 0)
            return;
        quint32 selectedID = ids.first();

        /**
         * Here there are 8 cases:
         * 1) a new empty track
         * 2) an existing scene: create a new track with a 10 seconds Sequence
         * 3) an existing sequence
         *    3.1) append to an existing track
         *    3.2) create a new track bound to the Sequence's Scene ID
         * 4) an existing chaser
         *    4.1) append to the selected track
         *    4.3) create a new track
         * 5) an existing audio:
         *    5.1) append to the selected track
         *    5.2) create a new track
         * 6) an existing RGB Matrix:
         *    6.1) append to the selected track
         *    6.2) create a new track
         * 7) an existing EFX:
         *    7.1) append to the selected track
         *    7.2) create a new track
         * 8) an existing video:
         *    8.1) append to the selected track
         *    8.2) create a new track
         **/

        bool createTrack = false;
        quint32 newTrackBoundID = Function::invalidId();

        if (selectedID == Function::invalidId())
        {
            createTrack = true;
        }
        else
        {
            Function *selectedFunc = m_doc->function(selectedID);
            if (selectedFunc == NULL) // maybe a popup here ?
                return;

            /** 2) an existing scene */
            if (selectedFunc->type() == Function::SceneType)
            {
                m_currentScene = qobject_cast<Scene*>(selectedFunc);
                newTrackBoundID = selectedFunc->id();
                createTrack = true;
            }
            else if (selectedFunc->type() == Function::ChaserType)
            {
                /** 4.1) add chaser to the currently selected track */
                if (m_currentTrack != NULL)
                {
                    m_showview->addSequence(qobject_cast<Chaser*>(selectedFunc), m_currentTrack);
                    m_doc->setModified();
                    return;
                }
                /** 4.2) It is necessary to create a new track (below) */
                createTrack = true;
            }
            else if (selectedFunc->type() == Function::SequenceType)
            {
                Sequence *sequence = qobject_cast<Sequence*>(selectedFunc);
                quint32 chsSceneID = sequence->boundSceneID();
                foreach (Track *track, m_show->tracks())
                {
                    /** 3.1) append to an existing track */
                    if (track->getSceneID() == chsSceneID)
                    {
                        Sequence *newSequence = qobject_cast<Sequence*>(sequence->createCopy(m_doc, true));
                        newSequence->setName(sequence->name() + tr(" (Copy)"));
                        newSequence->setDirection(Function::Forward);
                        newSequence->setRunOrder(Function::SingleShot);
                        m_showview->addSequence(newSequence, track);
                        m_doc->setModified();
                        return;
                    }
                }
                /** 3.2) It is necessary to create a new track (below) */
                createTrack = true;
                newTrackBoundID = sequence->boundSceneID();
                m_currentScene = qobject_cast<Scene*>(m_doc->function(newTrackBoundID));
            }
            else if (selectedFunc->type() == Function::AudioType)
            {
                /** 5.1) add audio to the currently selected track */
                if (m_currentTrack != NULL)
                {
                    placeAudio(qobject_cast<Audio*>(selectedFunc), m_currentTrack);
                    m_doc->setModified();
                    return;
                }
                /** 5.2) It is necessary to create a new track (below) */
                createTrack = true;
            }
            else if (selectedFunc->type() == Function::RGBMatrixType)
            {
                /** 6.1) add RGB Matrix to the currently selected track */
                if (m_currentTrack != NULL)
                {
                    m_showview->addRGBMatrix(qobject_cast<RGBMatrix*>(selectedFunc), m_currentTrack);
                    m_doc->setModified();
                    return;
                }
                /** 6.2) It is necessary to create a new track (below) */
                createTrack = true;
            }
            else if (selectedFunc->type() == Function::EFXType)
            {
                /** 7.1) add EFX to the currently selected track */
                if (m_currentTrack != NULL)
                {
                    m_showview->addEFX(qobject_cast<EFX*>(selectedFunc), m_currentTrack);
                    m_doc->setModified();
                    return;
                }
                /** 7.2) It is necessary to create a new track (below) */
                createTrack = true;
            }
            else if (selectedFunc->type() == Function::VideoType)
            {
                /** 8.1) add video to the currently selected track */
                if (m_currentTrack != NULL)
                {
                    addVideoItem(qobject_cast<Video*>(selectedFunc), m_currentTrack);
                    m_doc->setModified();
                    return;
                }
                /** 8.2) It is necessary to create a new track (below) */
                createTrack = true;
            }
            else if (selectedFunc->type() == Function::CollectionType)
            {
                /** 9.1) add collection to the currently selected track */
                if (m_currentTrack != NULL)
                {
                    m_showview->addCollection(qobject_cast<Collection*>(selectedFunc), m_currentTrack);
                    m_doc->setModified();
                    return;
                }
                /** 9.2) It is necessary to create a new track (below) */
                createTrack = true;
            }
        }

        if (createTrack == true)
        {
            Track* newTrack = new Track(newTrackBoundID);
            if (newTrackBoundID != Function::invalidId() && m_currentScene != NULL)
                newTrack->setName(m_currentScene->name());
            else
                newTrack->setName(tr("Track %1").arg(m_show->tracks().count() + 1));

            m_show->addTrack(newTrack);
            m_showview->addTrack(newTrack);
            m_currentTrack = newTrack;
            if (newTrackBoundID == Function::invalidId())
                m_currentScene = NULL;
            else
                m_currentScene = qobject_cast<Scene*>(m_doc->function(newTrackBoundID));
        }

        if (selectedID != Function::invalidId())
        {
            Function *selectedFunc = m_doc->function(selectedID);
            if (selectedFunc == NULL) // maybe a popup here ?
                return;

            /** 2) create a 10 seconds Sequence on the current track */
            if (selectedFunc->type() == Function::SceneType)
            {
                Function* f = new Sequence(m_doc);
                Sequence *sequence = qobject_cast<Sequence*> (f);
                sequence->setBoundSceneID(m_currentScene->id());
                if (m_doc->addFunction(f) == true)
                {
                    sequence->setDirection(Function::Forward);
                    sequence->setRunOrder(Function::SingleShot);
                    sequence->setDurationMode(Chaser::PerStep);
                    m_currentScene->setVisible(false);
                    f->setName(QString("%1 %2").arg(tr("New Sequence")).arg(f->id()));
                    m_showview->addSequence(sequence, m_currentTrack);
                    ChaserStep step(m_currentScene->id(), m_currentScene->fadeInSpeed(), 10000, m_currentScene->fadeOutSpeed());
                    step.note = QString();
                    step.values.append(m_currentScene->values());
                    sequence->addStep(step);
                }
            }
            else if (selectedFunc->type() == Function::ChaserType)
            {
                /** 4.2) add chaser to the new track */
                m_showview->addSequence(qobject_cast<Chaser*>(selectedFunc), m_currentTrack);
            }
            else if (selectedFunc->type() == Function::SequenceType)
            {
                /** 3.2) create a new Scene and bind a Sequence clone to it */
                Sequence *sequence = qobject_cast<Sequence*>(selectedFunc);
                Sequence *newSequence = qobject_cast<Sequence*>(sequence->createCopy(m_doc, true));
                newSequence->setName(sequence->name() + tr(" (Copy)"));
                newSequence->setDirection(Function::Forward);
                newSequence->setRunOrder(Function::SingleShot);
                m_showview->addSequence(newSequence, m_currentTrack);
            }
            else if (selectedFunc->type() == Function::AudioType)
            {
                /** 5.2) add audio to the new track */
                Audio *audio = qobject_cast<Audio*> (selectedFunc);
                m_showview->addAudio(audio, m_currentTrack);
            }
            else if (selectedFunc->type() == Function::RGBMatrixType)
            {
                /** 6.2) add RGBMatrix to the new track */
                RGBMatrix *rgbm = qobject_cast<RGBMatrix*> (selectedFunc);
                m_showview->addRGBMatrix(rgbm, m_currentTrack);
            }
            else if (selectedFunc->type() == Function::EFXType)
            {
                /** 7.2) add EFX to the new track */
                EFX *efx = qobject_cast<EFX*> (selectedFunc);
                m_showview->addEFX(efx, m_currentTrack);
            }
            else if (selectedFunc->type() == Function::VideoType)
            {
                /** 8.2) add video to the new track */
                Video *video = qobject_cast<Video*> (selectedFunc);
                addVideoItem(video, m_currentTrack);
            }
            else if (selectedFunc->type() == Function::CollectionType)
            {
                /** 9.2) add collection to the new track */
                Collection *collection = qobject_cast<Collection*> (selectedFunc);
                m_showview->addCollection(collection, m_currentTrack);
            }
        }
        m_doc->setModified();

        m_addSequenceAction->setEnabled(true);
        m_addAudioAction->setEnabled(true);
        m_addVideoAction->setEnabled(true);
        m_showview->activateTrack(m_currentTrack);
        m_deleteAction->setEnabled(true);
        m_showview->updateViewSize();
    }
}

void ShowManager::slotAddSequence()
{
    // Overlapping check
    if (checkOverlapping(m_showview->getTimeFromCursor(), 1000) == true)
    {
        sayNoRoom(1000);
        return;
    }

    if (m_currentTrack->getSceneID() == Function::invalidId())
    {
        m_currentScene = new Scene(m_doc);
        m_currentScene->setVisible(false);

        if (m_doc->addFunction(m_currentScene))
            m_currentScene->setName(tr("Scene for %1 - Track %2").arg(m_show->name()).arg(m_currentTrack->id() + 1));
        m_currentTrack->setSceneID(m_currentScene->id());
    }

    Function* f = new Sequence(m_doc);
    Sequence *sequence = qobject_cast<Sequence*> (f);
    sequence->setBoundSceneID(m_currentScene->id());

    if (m_doc->addFunction(f) == true)
    {
        sequence->setRunOrder(Function::SingleShot);
        m_currentScene->setVisible(false);
        f->setName(QString("%1 %2").arg(tr("New Sequence")).arg(f->id()));
        // No editor-to-the-right in this view (see slotShowItemMoved); the
        // sequence's steps are edited in the Functions/Programming tabs.
        m_showview->addSequence(sequence, m_currentTrack);
    }
}

void ShowManager::slotAddAudio()
{
    QString fn;

    /* Create a file open dialog */
    QFileDialog dialog(this);
    dialog.setWindowTitle(tr("Open Audio File"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    //dialog.selectFile(fileName());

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

    fn = dialog.selectedFiles().first();
    if (fn.isEmpty() == true)
        return;

    Function* f = new Audio(m_doc);
    Audio *audio = qobject_cast<Audio*> (f);
    if (audio->setSourceFileName(fn) == false)
    {
        QMessageBox::warning(this, tr("Unsupported audio file"), m_doc->audioPluginCache()->cantPlayMessage(fn));
        delete f;
        return;
    }
    pushUndoSnapshot();
    if (m_doc->addFunction(f) == true)
    {
        // Songs sit one after another on a track: a second one lands at
        // the cursor, or after whatever is there, never over it.
        placeAudio(audio, m_currentTrack);
        detectSongTempos(QList<quint32>() << audio->id());
    }
}

quint32 ShowManager::firstFreeStart(Track *track, quint32 start, quint32 duration) const
{
    if (track == NULL)
        return start;
    if (duration == 0)
        duration = 1;
    QList<ShowFunction *> items = track->showFunctions();
    std::sort(items.begin(), items.end(), [](ShowFunction *a, ShowFunction *b)
              { return a->startTime() < b->startTime(); });
    foreach (ShowFunction *sf, items)
    {
        if (sf->startTime() == UINT_MAX)
            continue;
        const quint32 end = sf->startTime() + sf->duration(m_doc);
        if (sf->startTime() < start + duration && end > start)
            start = end;
    }
    return start;
}

ShowFunction *ShowManager::placeAudio(Audio *audio, Track *track, quint32 duration, qint64 at)
{
    if (audio == NULL || track == NULL)
        return NULL;
    if (duration == 0)
        duration = audio->totalDuration();
    const quint32 want = at >= 0 ? quint32(at) : m_showview->getTimeFromCursor();
    const quint32 start = firstFreeStart(track, want, duration);
    ShowFunction *sf = track->createShowFunction(audio->id());
    sf->setStartTime(start);
    if (duration > 0)
        sf->setDuration(duration);
    m_showview->addAudio(audio, track, sf);
    if (start != want)
        setStatus(tr("\"%1\" went after the clip already on \"%2\" (clips on a track can't overlap).")
                  .arg(audio->name(), track->name()));
    return sf;
}

void ShowManager::slotAddVideo()
{
    QString fn;

    /* Create a file open dialog */
    QFileDialog dialog(this);
    dialog.setWindowTitle(tr("Open Video File"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    //dialog.selectFile(fileName());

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

    fn = dialog.selectedFiles().first();
    if (fn.isEmpty() == true)
        return;

    Function* f = new Video(m_doc);
    Video *video = qobject_cast<Video*> (f);
    if (video->setSourceUrl(fn) == false)
    {
        QMessageBox::warning(this, tr("Unsupported video file"), tr("This video file can't be played here. Convert it to MP4 (H.264), then add it again."));
        delete f;
        return;
    }
    // Overlapping check
    if (checkOverlapping(m_showview->getTimeFromCursor(), video->totalDuration()) == true)
    {
        sayNoRoom(video->totalDuration());
        delete f;
        return;
    }
    pushUndoSnapshot();
    if (m_doc->addFunction(f) == true)
    {
        addVideoItem(video, m_currentTrack);
    }
}

/*****************************************************************************
 * Files dropped from the desktop
 *****************************************************************************/

bool ShowManager::refuseWhileLocked()
{
    if (m_doc->isShowLocked() == false)
        return false;
    const QString text = OperateLock::refusedText();
    setStatus(text);
    emit refused(text);
    emit said(text);
    return true;
}

void ShowManager::setStatus(const QString &text)
{
    if (m_statusLabel == NULL)
        return;
    m_statusLabel->setText(text);
    m_statusLabel->setVisible(text.isEmpty() == false);
    if (text.isEmpty())
        return;
    QPointer<ShowManager> guard(this);
    QTimer::singleShot(12000, this, [guard, text]()
    {
        if (guard && guard->m_statusLabel->text() == text)
        {
            guard->m_statusLabel->clear();
            guard->m_statusLabel->hide();
        }
    });
}

void ShowManager::slotFilesDragEntered(const QStringList &paths)
{
    m_showview->setDropGhostLengths(TimelineFileDrop::probeLengths(m_doc, paths));
}

void ShowManager::slotFilesDropped(const QStringList &paths, quint32 startTime, Track *track)
{
    if (refuseWhileLocked())
        return;
    if (track != NULL && track->isLocked())
    {
        setStatus(tr("Can't add files: track \"%1\" is locked.").arg(track->name()));
        return;
    }
    stopForStructuralEdit();

    const TimelineFileDrop::Result prepared = TimelineFileDrop::prepare(m_doc, paths);
    const QList<Function *> made = prepared.made;
    const QStringList errors = prepared.errors;

    if (made.isEmpty())
    {
        setStatus(errors.join(QStringLiteral("  ")));
        return;
    }

    // No show yet (bench 1.1a): a song dropped on the empty timeline starts
    // one, named after the song; cancelled, nothing is made.
    if (m_show == NULL)
    {
        QString name;
        if (askShowName(QFileInfo(paths.first()).completeBaseName(), &name) == false
            || createShow(name) == NULL)
        {
            qDeleteAll(made);
            return;
        }
        track = NULL;
    }

    pushUndoSnapshot();   // the whole drop is one step
    if (track == NULL)
    {
        track = new Track();
        track->setName(tr("Track %1").arg(m_show->tracks().count() + 1));
        m_show->addTrack(track);
        m_showview->addTrack(track);
    }
    m_currentTrack = track;
    m_showview->activateTrack(track);

    quint32 t = startTime;
    QList<quint32> songs;
    foreach (Function *f, made)
    {
        if (m_doc->addFunction(f) == false)
        {
            delete f;
            continue;
        }
        ShowFunction *sf = addFunctionToTrack(f, track, t);
        if (sf == NULL)
            continue;
        m_showview->resolveCollisions(track, sf);
        t += (sf->duration() > 0) ? sf->duration() : 10000;
        if (f->type() == Function::AudioType)
            songs.append(f->id());
    }
    detectSongTempos(songs);

    m_doc->setModified();
    m_addSequenceAction->setEnabled(true);
    m_addAudioAction->setEnabled(true);
    m_addVideoAction->setEnabled(true);
    m_deleteAction->setEnabled(true);
    m_showview->setEmptyMessage(QString());
    m_showview->updateViewSize();

    const QString msg = TimelineFileDrop::summary(prepared);
    setStatus(msg);
}

/*****************************************************************************
 * Right-click menus (track sidebar and items)
 *****************************************************************************/

void ShowManager::addEditAddActions(QMenu *menu)
{
    // The Edit menu's add entries: one list for it and every right-click.
    menu->addAction(m_addTrackAction);
    menu->addAction(m_addSequenceAction);
    menu->addAction(m_addAudioAction);
    menu->addAction(m_addVideoAction);
}

void ShowManager::fillContextMenu(QMenu *menu, Track *track, ShowItem *item)
{
    const bool editable = (m_show != NULL && m_doc->isShowLocked() == false);
    // Its edits are greyed while Operate locks the show: say why
    if (m_show != NULL)
        refuseWhileLocked();
    auto mk = [menu](const QString &text, const char *name) {
        QAction *a = menu->addAction(text);
        a->setObjectName(name);
        return a;
    };

    if (item != NULL)
    {
        const QList<ShowItem *> items = item->pickedWith();
        const int n = int(items.size());
        const QString locked = editable ? QString() : tr("The show is locked: switch to Design");
        const QString one = n > 1 ? tr("Select one clip") : QString();
        const auto why = [&locked](const QString &other) { return locked.isEmpty() ? other : locked; };
        // What the clip put in the menu first is its own; then every clip's.
        ContextMenu cm(menu);
        ContextMenu::fileAsPlace(menu);

        QMenu *mv = cm.addMenu(ContextMenu::Place, n > 1 ? tr("Move %1 Clips to Track").arg(n) : tr("Move to Track"),
                               QStringLiteral("moveToTrack"));
        mv->menuAction()->setObjectName("moveToTrack");
        mv->menuAction()->setEnabled(editable);
        if (m_show != NULL)
        {
            foreach (Track *t, m_show->tracks())
            {
                const bool there = std::all_of(items.begin(), items.end(), [t](ShowItem *it) {
                    return t->showFunctions().contains(it->showFunction());
                });
                QAction *a = mv->addAction(t->name());
                a->setObjectName("moveTo");
                a->setEnabled(!there && t->isLocked() == false);
                connect(a, &QAction::triggered, this, [this, items, t]() { moveItemsToTrack(items, t); });
            }
        }
        cm.add(ContextMenu::Place, m_snapGridAction);
        cm.add(ContextMenu::Place, m_colorAction);
        /* The Edit menu's own QAction, unless several are picked: it is for
           one, and greying it would grey it (and its key) everywhere. */
        if (n == 1)
            cm.add(ContextMenu::Place, m_timingsAction);
        else
            FocusMenu::setAvailable(cm.add(ContextMenu::Place, m_timingsAction->text(), std::function<void()>(),
                                           QStringLiteral("clipTimings")), one, QString());

        FocusMenu::setAvailable(cm.add(ContextMenu::Kind, tr("Show in Functions"), [this, item]()
        {
            Function *f = m_doc->function(item->functionID());
            QTreeWidgetItem *ti = (f != NULL) ? m_funcTree->functionItem(f) : NULL;
            if (ti != NULL)
            {
                m_funcTree->setCurrentItem(ti);
                m_funcTree->scrollToItem(ti);
            }
        }, QStringLiteral("showInFunctions")), one, QString());
        Function *fn = m_doc->function(item->functionID());
        // A video clip: its picture in the viewer, at the playhead or its start.
        if (fn != NULL && fn->type() == Function::VideoType)
        {
            ShowFunction *vsf = item->showFunction();
            FocusMenu::setAvailable(cm.add(ContextMenu::Kind, tr("Show in Viewer"), [this, vsf]() { showInViewer(vsf); },
                                           QStringLiteral("showInViewer")),
                                    one, tr("The clip's picture in the viewer above the tracks"));
        }

        // Copy, Paste and Undo: the Edit menu's, the same QActions.
        cm.add(ContextMenu::Edit, m_undoAction);
        cm.add(ContextMenu::Edit, m_copyAction);
        cm.add(ContextMenu::Edit, m_pasteAction);
        cm.add(ContextMenu::Edit, n > 1 ? tr("Duplicate %1 Clips").arg(n) : ContextMenus::duplicateText(),
               [this, items]() { duplicateItems(items); }, QStringLiteral("duplicate"))->setEnabled(editable);
        FocusMenu::setAvailable(cm.add(ContextMenu::Edit, ContextMenus::renameText(true),
                                       [this, item]() { renameItem(item); }, QStringLiteral("rename")),
                                why(one), QString());

        if (QAction *own = item->ownRemoval(menu))
            cm.add(ContextMenu::Remove, own);
        // A song or a video is a clip (bench 1.1b): Delete Clip, as ⌫ does
        if (n > 1 || (fn != NULL && (fn->type() == Function::AudioType || fn->type() == Function::VideoType)))
        {
            QAction *del = cm.add(ContextMenu::Remove, n > 1 ? tr("Delete %1 Clips…").arg(n) : tr("Delete Clip"),
                                  [this]() { slotDelete(); }, QStringLiteral("deleteClip"));
            del->setToolTip(n > 1 ? tr("Take them off the timeline; the functions themselves stay")
                                  : tr("Take the clip off the timeline (the song's file and function stay); "
                                       "Undo puts it back. ⌫ does the same."));
            del->setEnabled(editable);
        }
        else
            cm.add(ContextMenu::Remove, m_deleteAction);
        cm.finish();
        return;
    }

    if (track == NULL)
    {
        // Blank sidebar space.
        QAction *add = mk(tr("Add Track"), "addTrack");
        add->setEnabled(editable);
        connect(add, &QAction::triggered, this, &ShowManager::slotNewTrackRequested);
    }
    else
    {
        // The add entries below act on the track that was clicked.
        m_currentTrack = track;
        m_showview->activateTrack(track);
    }
    addEditAddActions(menu);

    if (track != NULL)
    {
        menu->addSeparator();
        QAction *dup = mk(tr("Duplicate"), "duplicate");
        dup->setEnabled(editable);
        connect(dup, &QAction::triggered, this, [this, track]() { duplicateTrack(track); });

        if (TrackItem *ti = m_showview->trackItemFor(track))
        {
            QAction *mute = mk(tr("Mute"), "mute");
            mute->setCheckable(true);
            mute->setChecked(ti->isMute());
            connect(mute, &QAction::triggered, this, [ti]() { ti->toggleMute(); });
            QAction *solo = mk(tr("Solo"), "solo");
            solo->setCheckable(true);
            solo->setChecked(ti->isSolo());
            connect(solo, &QAction::triggered, this, [ti]() { ti->toggleSolo(); });
            QAction *lock = mk(tr("Lock"), "lock");
            lock->setCheckable(true);
            lock->setChecked(track->isLocked());
            connect(lock, &QAction::triggered, this, [ti]() { ti->toggleLock(); });
        }
        menu->addSeparator();
    }
    else
        menu->addSeparator();
    // The rig above the tracks, beside the viewer: a show with no video too.
    QAction *rig = mk(tr("Show Rig Above the Tracks"), "showRig");
    rig->setCheckable(true);
    rig->setChecked(m_rigShown);
    rig->setToolTip(tr("The Rig Overview's live picture above the tracks, beside the video"));
    connect(rig, &QAction::triggered, this, [this](bool on) { setRigShown(on); });
}

void ShowManager::fillFunctionTreeMenu(QMenu *menu, QTreeWidgetItem *item)
{
    const bool editable = (m_show != NULL && m_doc->isShowLocked() == false);
    if (m_show != NULL)
        refuseWhileLocked();
    auto mk = [menu](const QString &text, const char *name) {
        QAction *a = menu->addAction(text);
        a->setObjectName(name);
        return a;
    };

    const quint32 fid = m_funcTree->itemFunctionId(item);
    Function *f = m_doc->function(fid);
    if (f != NULL)
    {
        m_funcTree->setCurrentItem(item);
        // Not the show into itself, directly or through another.
        const bool fits = editable && m_show != NULL && f->id() != m_show->id()
                          && f->contains(m_show->id()) == false;
        const bool trackFree = m_currentTrack == NULL || m_currentTrack->isLocked() == false;
        // The timeline's own on top, then the function's menu, as everywhere.
        ContextMenu cm(menu);
        QAction *here = cm.add(ContextMenu::Place,
                               m_currentTrack != NULL
                                   ? tr("Add to Timeline at Playhead (%1)").arg(m_currentTrack->name())
                                   : tr("Add to Timeline at Playhead"),
                               std::function<void()>(), QStringLiteral("addAtPlayhead"));
        here->setEnabled(fits && trackFree);
        connect(here, &QAction::triggered, this, [this, fid]() {
            slotFunctionDropped(fid, m_showview->getTimeFromCursor(), m_currentTrack);
        });
        QAction *fresh = cm.add(ContextMenu::Place, tr("Add on a New Track"), std::function<void()>(),
                                QStringLiteral("addOnNewTrack"));
        fresh->setEnabled(fits);
        connect(fresh, &QAction::triggered, this, [this, fid]() {
            slotFunctionDropped(fid, m_showview->getTimeFromCursor(), NULL);
        });
        ContextMenus::FunctionPlace place;
        place.parent = this;
        // What the Show Tree made is changed there; a locked show, nowhere.
        place.editable = m_doc->isShowLocked() == false
                         && (m_doc->showTree() == NULL || m_doc->showTree()->isGenerated(fid) == false);
        place.open = [this](quint32 id) { openFunctionEditor(id); };
        ContextMenus::function(cm, m_doc, { fid }, place);
        cm.finish();
        return;
    }

    // A category (or a folder in one): new ones of its kind; empty space: all.
    QList<int> types = { Function::SceneType, Function::ChaserType, Function::CollectionType,
                         Function::RGBMatrixType, Function::EFXType };
    if (item != NULL)
    {
        // A folder inside a category is of the category's kind.
        QTreeWidgetItem *top = item;
        while (top->parent() != NULL)
            top = top->parent();
        const int kind = top->data(0, Qt::UserRole + 1).toInt();
        types = types.contains(kind) ? QList<int>{ kind } : QList<int>();
    }
    for (int type : types)
    {
        QAction *a = mk(newFunctionLabel(type),
                        type == Function::SceneType ? "newScene"
                        : type == Function::ChaserType ? "newChaser"
                        : type == Function::CollectionType ? "newCollection"
                        : type == Function::RGBMatrixType ? "newRGBMatrix" : "newEFX");
        connect(a, &QAction::triggered, this, [this, type]() { newFunctionFromSidebar(type); });
    }
    // Empty space: the Edit menu's add actions too (audio, video, sequence, track).
    if (item == NULL)
    {
        menu->addSeparator();
        addEditAddActions(menu);
    }
}

QString ShowManager::newFunctionLabel(int type)
{
    switch (type)
    {
    case Function::SceneType: return tr("New Scene");
    case Function::ChaserType: return tr("New Chaser");
    case Function::CollectionType: return tr("New Collection");
    case Function::RGBMatrixType: return tr("New RGB Matrix");
    case Function::EFXType: return tr("New EFX");
    default: break;
    }
    return QString();
}

quint32 ShowManager::newFunctionFromSidebar(int type)
{
    Function *f = NULL;
    switch (type)
    {
    case Function::SceneType: f = new Scene(m_doc); break;
    case Function::ChaserType: f = new Chaser(m_doc); break;
    case Function::CollectionType: f = new Collection(m_doc); break;
    case Function::RGBMatrixType: f = new RGBMatrix(m_doc); break;
    case Function::EFXType: f = new EFX(m_doc); break;
    default: return Function::invalidId();
    }
    if (m_doc->addFunction(f) == false)
    {
        delete f;
        return Function::invalidId();
    }
    f->setName(QString("%1 %2").arg(newFunctionLabel(type)).arg(f->id()));
    m_funcTree->updateTree();
    if (QTreeWidgetItem *ti = m_funcTree->functionItem(f))
    {
        m_funcTree->setCurrentItem(ti);
        m_funcTree->scrollToItem(ti);
    }
    setStatus(tr("Made \"%1\": drag it onto a track, or right-click it to add it at the playhead.")
                  .arg(f->name()));
    return f->id();
}

void ShowManager::openFunctionEditor(quint32 fid)
{
    if (ProgrammingManager::openFunction(fid))
        return;
    Function *f = m_doc->function(fid);
    if (Scene *scene = qobject_cast<Scene *>(f))
        showSceneEditor(scene);
    else
        showRightEditor(f);
}

bool ShowManager::canDuplicate() const
{
    if (m_show == NULL)
        return false;
    return m_showview->selectedItems().isEmpty() == false
           || (m_currentTrack != NULL && m_show->tracks().contains(m_currentTrack));
}

void ShowManager::updateDuplicateAction()
{
    if (m_duplicateAction != nullptr)
        m_duplicateAction->setEnabled(canDuplicate());
}

void ShowManager::slotDuplicate()
{
    if (m_show == NULL || refuseWhileLocked())
        return;
    ShowItem *item = m_showview->getSelectedItem();
    if (item != NULL)
        duplicateItems(m_showview->selectedItems());
    else if (m_currentTrack != NULL)
        duplicateTrack(m_currentTrack);
}

void ShowManager::duplicateTrack(Track *track)
{
    if (track == NULL || m_show == NULL || refuseWhileLocked())
        return;
    stopForStructuralEdit();
    pushUndoSnapshot();

    Track *copy = new Track();
    copy->setName(tr("%1 copy").arg(track->name()));
    copy->setColor(track->color());
    copy->setHoldLast(track->isHoldLast());
    copy->setPlayMode(track->playMode());
    copy->setSoloSafe(track->isSoloSafe());
    copy->setPriority(track->priority());
    copy->setIntensity(track->intensity());
    m_show->addTrack(copy);
    foreach (ShowFunction *sf, track->showFunctions())
    {
        if (sf->cueTimes())
            continue;       // a cue list sits on the timeline once
        ShowFunction *n = copy->createShowFunction(sf->functionID());
        n->setStartTime(sf->startTime());
        n->setDuration(sf->duration());
        n->setColor(sf->color());
        n->copyTempoFrom(sf);
    }
    m_currentTrack = copy;
    m_doc->setModified();
    updateMultiTrackView();
    setStatus(tr("Duplicated track \"%1\".").arg(track->name()));
}

Track *ShowManager::trackOf(ShowFunction *sf) const
{
    if (m_show == NULL || sf == NULL)
        return NULL;
    foreach (Track *t, m_show->tracks())
    {
        if (t->showFunctions().contains(sf))
            return t;
    }
    return NULL;
}

void ShowManager::duplicateItems(const QList<ShowItem *> &items)
{
    if (items.isEmpty() || m_show == NULL || refuseWhileLocked())
        return;
    QList<QPair<ShowFunction *, Track *> > clips;
    quint32 from = UINT_MAX, to = 0;
    foreach (ShowItem *item, items)
    {
        ShowFunction *sf = item->showFunction();
        Track *owner = trackOf(sf);
        if (owner == NULL)
            continue;
        if (sf->cueTimes())
        {
            setStatus(tr("A cue list sits on the timeline once, at its cue times: it isn't duplicated."));
            return;
        }
        clips << qMakePair(sf, owner);
        from = qMin(from, sf->startTime());
        to = qMax(to, sf->startTime() + sf->duration());
    }
    if (clips.isEmpty())
        return;

    // The copies go right after the originals, spaced as they are, if every
    // track has the room.
    const quint32 later = to - from;
    foreach (const auto &c, clips)
    {
        const quint32 start = c.first->startTime() + later;
        foreach (ShowFunction *o, c.second->showFunctions())
        {
            if (o->startTime() < start + c.first->duration() && o->startTime() + o->duration() > start)
            {
                Function *f = m_doc->function(c.first->functionID());
                setStatus(tr("Can't duplicate %1: no room after it on its track.")
                              .arg(f != NULL ? f->name() : QString()));
                return;
            }
        }
    }
    stopForStructuralEdit();
    pushUndoSnapshot();
    foreach (const auto &c, clips)
    {
        ShowFunction *n = c.second->createShowFunction(c.first->functionID());
        n->setStartTime(c.first->startTime() + later);
        n->setDuration(c.first->duration());
        n->setColor(c.first->color());
        n->copyTempoFrom(c.first);
    }
    m_doc->setModified();
    // An earlier copy is the cue's first clip now: its markers go with it.
    syncFollowedMarkers();
    updateMultiTrackView();
}

void ShowManager::renameItem(ShowItem *item)
{
    if (item == NULL || m_show == NULL || refuseWhileLocked())
        return;
    Function *f = m_doc->function(item->functionID());
    if (f == NULL)
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename"), tr("Name:"),
                                               QLineEdit::Normal, f->name(), &ok).trimmed();
    if (ok && name.isEmpty() == false && name != f->name())
    {
        // The name belongs to the function (every show that uses it shows the
        // new name), so this is not a timeline undo step.
        f->setName(name);
        m_doc->setModified();
        updateMultiTrackView();
    }
}

void ShowManager::moveItemsToTrack(const QList<ShowItem *> &items, Track *dest)
{
    if (dest == NULL || m_show == NULL || refuseWhileLocked())
        return;
    QList<ShowItem *> moving;
    QList<ShowFunction *> taken = dest->showFunctions();
    foreach (ShowItem *item, items)
    {
        ShowFunction *sf = item->showFunction();
        Track *owner = trackOf(sf);
        if (sf == NULL || owner == dest)
            continue;
        if (owner != NULL && owner->isLocked())
        {
            setStatus(tr("Can't move %1: its track is locked.").arg(item->functionName()));
            return;
        }
        foreach (ShowFunction *o, taken)
        {
            if (o->startTime() < sf->startTime() + sf->duration()
                && o->startTime() + o->duration() > sf->startTime())
            {
                setStatus(tr("Can't move %1 to %2: it would overlap.")
                          .arg(item->functionName(), dest->name()));
                return;
            }
        }
        taken << sf;
        moving << item;
    }
    if (moving.isEmpty())
        return;
    stopForStructuralEdit();
    pushUndoSnapshot();
    foreach (ShowItem *item, moving)
        m_showview->moveItemToTrack(item, dest);
    m_doc->setModified();
    updateMultiTrackView();
}

void ShowManager::slotSelectAll()
{
    if (m_show == NULL)
        return;
    const QList<ShowItem *> items = m_showview->getItems();
    for (ShowItem *item : items)
        item->setSelected(true);
    if (items.isEmpty() == false)
    {
        m_copyAction->setEnabled(true);
        m_deleteAction->setEnabled(true);
    }
}

void ShowManager::slotCopy()
{
    /* The clipboard holds one function, and Paste makes one clip of it:
       with several clips selected Copy copies none and says so, rather
       than the first one only. */
    const int selected = m_showview->selectedItems().count();
    if (selected > 1)
    {
        setStatus(tr("Copy takes one clip: %1 clips are selected. Select one to copy it.")
                      .arg(selected));
        return;
    }
    ShowItem *item = m_showview->getSelectedItem();
    if (item != NULL)
    {
        Function* function = m_doc->function(item->functionID());
        Q_ASSERT(function != NULL);

        m_doc->clipboard()->copyContent(m_show->id(), function);
        m_pasteAction->setEnabled(true);
    }
}

void ShowManager::slotPaste()
{
    if (m_doc->clipboard()->hasFunction() == false)
        return;

    // Get the Function copy and add it to Doc
    Function* clipboardCopy = m_doc->clipboard()->getFunction();
    quint32 copyDuration = clipboardCopy->totalDuration();

    // Overlapping check
    if (checkOverlapping(m_showview->getTimeFromCursor(), copyDuration) == true)
    {
        sayNoRoom(copyDuration);
        return;
    }
    //qDebug() << "Check overlap... cursor time:" << cursorTime << "msec";

    if (clipboardCopy != NULL)
    {
        // copy the function again, to allow multiple copies of the same function
        Function* newCopy = clipboardCopy->createCopy(m_doc, false);
        if (newCopy == NULL)
            return;

        if (clipboardCopy->type() == Function::ChaserType)
        {
            Chaser *chaser = qobject_cast<Chaser*>(newCopy);

            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            m_showview->addSequence(chaser, m_currentTrack);
        }
        else if (clipboardCopy->type() == Function::SequenceType)
        {
            Sequence *sequence = qobject_cast<Sequence*>(newCopy);

            if (m_currentScene == NULL)
            {
                // No scene on the current track -> copy it from source sequence
                Scene* clipboardCopyScene = qobject_cast<Scene*>(m_doc->function(sequence->boundSceneID()));
                if (clipboardCopyScene == NULL)
                {
                    delete newCopy;
                    return;
                }
                Scene* newScene = static_cast<Scene*>(clipboardCopyScene->createCopy(m_doc, true));
                if (newScene == NULL)
                {
                    delete newCopy;
                    return;
                }
                m_currentScene = newScene;
                m_currentTrack->setSceneID(m_currentScene->id());
            }
            else
            {
                // Verify the Chaser copy steps against the current Scene
                foreach (ChaserStep cs, sequence->steps())
                {
                    foreach (SceneValue scv, cs.values)
                    {
                        if (m_currentScene->checkValue(scv) == false)
                        {
                            QMessageBox::warning(this, tr("Can't paste here"),
                                tr("This sequence sets channels that this track's scene doesn't have. "
                                   "Paste it on an empty track: it brings its own scene there."));
                            delete newCopy;
                            return;
                        }
                    }
                }
            }

            // Bind the sequence to the track Scene ID
            sequence->setBoundSceneID(m_currentScene->id());

            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            Track *track = m_currentTrack;
            track = m_show->getTrackFromSceneID(m_currentScene->id());
            m_showview->addSequence(sequence, track);
        }
        else if (clipboardCopy->type() == Function::AudioType)
        {
            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            Audio *audio = qobject_cast<Audio*>(newCopy);
            placeAudio(audio, m_currentTrack);
        }
        else if (clipboardCopy->type() == Function::RGBMatrixType)
        {
            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            RGBMatrix *rgbm = qobject_cast<RGBMatrix*>(newCopy);
            m_showview->addRGBMatrix(rgbm, m_currentTrack);
        }
        else if (clipboardCopy->type() == Function::EFXType)
        {
            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            EFX *efx = qobject_cast<EFX*>(newCopy);
            m_showview->addEFX(efx, m_currentTrack);
        }
        else if (clipboardCopy->type() == Function::VideoType)
        {
            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            Video *video = qobject_cast<Video*>(newCopy);
            addVideoItem(video, m_currentTrack);
        }
        else if (clipboardCopy->type() == Function::SceneType)
        {
            if (m_doc->addFunction(newCopy) == false)
            {
                delete newCopy;
                return;
            }
            m_currentScene = qobject_cast<Scene*>(newCopy);
            Track* newTrack = new Track(m_currentScene->id());
            newTrack->setName(m_currentScene->name());
            m_show->addTrack(newTrack);
            //showSceneEditor(m_currentScene);
            m_showview->addTrack(newTrack);
            m_addSequenceAction->setEnabled(true);
            m_addAudioAction->setEnabled(true);
            m_addVideoAction->setEnabled(true);
            m_showview->activateTrack(newTrack);
            m_deleteAction->setEnabled(true);
            m_showview->updateViewSize();
        }
    }
}

void ShowManager::stopForStructuralEdit()
{
    // Editing the show's STRUCTURE (add/delete/move a track or clip) mutates the
    // track/ShowFunction lists the runner walks every frame on the timer thread.
    // Stop + WAIT so there's no concurrent access / freed object mid-frame.
    if (m_show != NULL && m_show->isRunning())
    {
        m_show->stop(functionParent());
        m_show->stopAndWait();
        updatePlayStopChip();
    }
}

void ShowManager::slotDelete()
{
    if (m_show == NULL || refuseWhileLocked())
        return;
    stopForStructuralEdit();

    // Delete removes the SELECTED timeline item(s). It no longer nukes a track
    // by surprise when nothing is selected — tracks are deleted via the track
    // header's right-click menu (which confirms). Nothing selected => no-op.
    QList<ShowItem *> items = m_showview->selectedItems();
    if (items.isEmpty())
        return;

    // Gut-check when deleting more than one item.
    if (items.count() > 1)
    {
        QString msg = tr("Delete %1 clips from the timeline?").arg(items.count())
                      + QString("\n");
        foreach (ShowItem *it, items)
            msg += QString("\n • ") + it->functionName();
        msg += QString("\n\n") + tr("(The functions themselves are kept.)");
        if (QMessageBox::question(this, tr("Delete clips"), msg,
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
    }

    pushUndoSnapshot();
    hideRightEditor();
    showSceneEditor(NULL);

    // Remove each item's ShowFunction from its owning track. Find the owner by
    // membership (robust vs. track-index drift).
    foreach (ShowItem *it, items)
    {
        ShowFunction *sf = it->showFunction();
        if (sf == NULL)
            continue;
        foreach (Track *track, m_show->tracks())
        {
            if (track->showFunctions().contains(sf))
            {
                track->removeShowFunction(sf);
                break;
            }
        }
    }

    m_currentScene = NULL;
    m_doc->setModified();
    syncFollowedMarkers();    // a cue's first clip may be another now
    updateMultiTrackView();   // rebuild cleanly (keeps view/model in sync)
}

void ShowManager::slotStopPlayback()
{
    m_lastBeat = -1;
    if (countingIn())
    {
        cancelCountIn();
        return;
    }
    if (m_show != NULL && m_show->isRunning())
    {
        m_show->stop(functionParent());
        updatePlayStopChip();
        return;
    }
    updatePlayStopChip();
    m_showview->rewindCursor();
    m_timeLabel->setText("00:00:00.00");
}

/* Stop only stops, a board's (bench X13) and the screen's: the playhead
   stays where it stopped, and a second Stop does nothing more. To Start, or
   the board's REW, goes to the start. */
void ShowManager::slotStopInPlace()
{
    m_lastBeat = -1;
    if (countingIn())
    {
        cancelCountIn();
        return;
    }
    if (m_show != NULL && m_show->isRunning())
    {
        m_show->stop(functionParent());
        updatePlayStopChip();
    }
}

void ShowManager::boardPause()
{
    if (m_show == NULL || !m_show->isRunning() || m_show->isPaused())
        return;
    m_show->setPause(true);
    updatePlayStopChip();
}

void ShowManager::slotStartPlayback()
{
    if (m_showsCombo->count() == 0 || m_show == NULL)
        return;

    // Following timecode with none arriving: nothing to play to (a board's
    // play would start the songs with the playhead waiting for the code).
    if (m_show->timecodeFollow() && m_show->isRunning() == false
        && (m_doc->timecodeSource() == NULL || m_doc->timecodeSource()->isRunning() == false))
    {
        sayFollowingTimecode();
        return;
    }

    if (qEnvironmentVariableIntValue("QLC_SHOW_DEBUG") != 0)
    {
        QFile f(QLCFile::showDebugLogPath());
        if (f.open(QIODevice::Append | QIODevice::Text))
            QTextStream(&f) << "[PLAY] show=" << m_show->id()
                << " running=" << m_show->isRunning()
                << " paused=" << m_show->isPaused()
                << " suspended=" << m_show->isTimelineSuspended()
                << " mode=" << (m_doc->mode() == Doc::Operate ? "OP" : "DES")
                << " mayOutput=" << showMayOutput() << "\n";
    }

    if (m_show->isRunning() == false)
    {
        cursorMovedDuringPause = false;
        // the count-in's bar, to the ms; else the playhead
        const quint32 from = m_rollFromCountIn ? m_countInFrom : m_showview->cursorTime();
        m_rollFromCountIn = false;
        m_show->start(m_doc->masterTimer(), functionParent(), from);
        m_followHeldBack = false;
        m_doc->timelineCues()->playedByHand();
        updatePlayStopChip();
        claimForShow();
    }
    else if (m_doc->mode() == Doc::Operate && m_show->isPaused() == false
             && m_show->previewGate()->load())
    {
        /* Play in Operate on a show left running from Design (or played by
           an editor's Test): an explicit run -- it is the show now, not a
           pause. */
        claimForShow();
        updatePlayStopChip();
    }
    else
    {
        // Under LIVE timecode follow the timeline is slaved to the incoming code
        // (Logic is the master), so the local Play button must NOT pause the
        // show. Pausing freezes the playhead, the timecode readout and every
        // chaser on the timeline (they stop tracking the code) — which reads as
        // "Play does nothing / everything froze". Treat Play as "make sure we're
        // rolling": resume if a stale pause left it held, otherwise no-op.
        const bool followingLive = m_show->timecodeFollow()
                && m_doc->timecodeSource() != NULL
                && m_doc->timecodeSource()->isRunning();
        if (followingLive)
        {
            if (m_show->isPaused())
                m_show->setPause(false);
            claimForShow();
            updatePlayStopChip();
            return;
        }

        if (m_show->isPaused())
        {
            if (cursorMovedDuringPause)
            {
                m_show->stop(functionParent());
                m_show->stopAndWait();
                cursorMovedDuringPause = false;
                m_show->start(m_doc->masterTimer(), functionParent(), m_showview->getTimeFromCursor());
            }
            else
            {
                m_show->setPause(false);
            }
            claimForShow();
            updatePlayStopChip();
        }
        else
        {
            m_show->setPause(true);
            updatePlayStopChip();
        }
    }
}

bool ShowManager::transportPlaying() const
{
    // stopped(), not isRunning(): a start or stop is carried out on the next
    // tick, and the chip follows the press at once.
    if (m_show == NULL || m_show->stopped() || m_show->isPaused())
        return false;
    // Left running from Design and held in Operate: Play claims it.
    if (m_doc->mode() == Doc::Operate && m_show->previewGate()->load())
        return false;
    return true;
}

void ShowManager::updatePlayStopChip()
{
    // Played, paused or stopped: the viewer follows the clip's output or not.
    updateViewer();
    if (m_playAction == NULL)
        return;
    // Counting in is playing as far as the chip goes: a press stops it.
    const bool playing = transportPlaying() || countingIn();
    const QString text = playing ? tr("St&op") : tr("&Play");
    if (m_playAction->text() != text)
    {
        m_playAction->setText(text);
        m_playAction->setIcon(QIcon(playing ? ":/player_stop.png" : ":/player_play.png"));
    }
    // Tooltips, and To Start (only when stopped), follow the state.
    updateTransportEnabled();
}

void ShowManager::slotPlayStop()
{
    // Following timecode the code is the transport: Space (and the chip, which
    // is greyed) do nothing to the show, and say so (bench 9.13: Space started
    // the song while the playhead waited for timecode that never came).
    if (followingTimecode())
    {
        sayFollowingTimecode();
        return;
    }
    // Under live timecode the timeline follows the code: Play only makes
    // sure it rolls (slotStartPlayback), it is never stopped from here.
    const bool followingLive = m_show != NULL && m_show->timecodeFollow()
            && m_doc->timecodeSource() != NULL
            && m_doc->timecodeSource()->isRunning();
    if (countingIn())
        slotStopPlayback();             // a Stop during the count-in cancels it
    else if (transportPlaying() && followingLive == false)
        slotStopPlayback();
    else if (followingLive == false && countInBars() > 0 && m_show != NULL
             && m_show->isRunning() == false)
    {
        // The count-in: bars of clicks at the tempo, then Play.
        // On a beat (bench A9): the playhead between beats goes to the next
        // beat (one on a beat stays), and the count-in meets it there.
        // (kept to the ms: the cursor's own place is a whole pixel)
        {
            const quint32 here = m_showview->getTimeFromCursor();
            m_countInFrom = nextBeatAt(here);
            if (m_countInFrom != here)
            {
                m_showview->moveCursor(m_countInFrom);
                slotUpdateTime(m_countInFrom);
            }
        }
        m_countInTotal = countInBars() * beatsPerBarAt(m_countInFrom);
        m_countInLeft = m_countInTotal;
        m_countInRolledAt = -1;
        // at the tempo where Play rolls from: a song's own inside it
        m_countInBeatMs = beatMsAt(m_countInFrom);
        m_countInClock.start();
        m_countInTimer->start(qMax(1, int(m_countInBeatMs + 0.5)));
        slotCountInBeat();
        // the songs that play from here: open and read ahead while it counts
        // and heard while it counts: from the count's length before the beat
        primeSongsAt(m_countInFrom, quint32(double(m_countInTotal) * m_countInBeatMs + 0.5));
        updatePlayStopChip();
    }
    else if (m_show != NULL && m_show->isRunning() && m_show->stopped())
    {
        // A stop the next tick carries out: let it land, then play (else
        // Play would find it "running" and pause it).
        m_show->stopAndWait();
        slotStartPlayback();
    }
    else
        slotStartPlayback();
}

void ShowManager::slotShowStopped()
{
    // A rehearsal ends with its show, however it stopped (not a stop
    // from before it began, arriving late).
    if (!m_rehearsal.isNull() && m_rehearsal->active() && m_rehearsal->show() != nullptr
        && m_rehearsal->show()->stopped())
        endRehearsal(true);
    updatePlayStopChip();
    slotUpdateTime(m_showview->getTimeFromCursor());
    emit timelineControlChanged();
    if (!m_boardTransport.isNull())
        m_boardTransport->refreshAll();
}

void ShowManager::slotShowRunningChanged()
{
    updatePlayStopChip();
    emit timelineControlChanged();
    if (!m_boardTransport.isNull())
        m_boardTransport->refreshAll();
}

/*********************************************************************
 * Transport bar (docs/design/TIMELINE_TRANSPORT.md)
 *********************************************************************/

namespace
{
/* The bar's own icons, drawn in the palette's text colour so they read in
   light and dark: go to start, click (metronome); the cycle's is cycleIcon(). */
QIcon transportIcon(const QString &kind)
{
    const int px = 40;
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor ink = QApplication::palette().color(QPalette::ButtonText);
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    if (kind == QLatin1String("start"))
    {
        p.drawRect(QRectF(8, 9, 5, 22));
        QPainterPath tri;
        tri.moveTo(32, 9);
        tri.lineTo(14, 20);
        tri.lineTo(32, 31);
        tri.closeSubpath();
        p.drawPath(tri);
    }
    else // click: a metronome
    {
        QPainterPath body;
        body.moveTo(14, 6);
        body.lineTo(26, 6);
        body.lineTo(33, 34);
        body.lineTo(7, 34);
        body.closeSubpath();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ink, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(body);
        p.drawLine(QPointF(20, 28), QPointF(29, 9));
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(QPointF(25, 17), 3.5, 3.5);
    }
    p.end();
    QIcon icon(pm);
    if (kind != QLatin1String("start"))
    {
        // The click's face on: in the accent, as the Cycle's, so on and off
        // read at a glance (bench A5: "the metronome was on" -- it was off)
        QPixmap on(px, px);
        on.fill(Qt::transparent);
        QPainter q(&on);
        q.setRenderHint(QPainter::Antialiasing);
        const QColor accent = QApplication::palette().color(QPalette::Highlight);
        QPainterPath body;
        body.moveTo(14, 6);
        body.lineTo(26, 6);
        body.lineTo(33, 34);
        body.lineTo(7, 34);
        body.closeSubpath();
        q.setPen(QPen(accent, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        q.setBrush(Qt::NoBrush);
        q.drawPath(body);
        q.drawLine(QPointF(20, 28), QPointF(29, 9));
        q.setPen(Qt::NoPen);
        q.setBrush(accent);
        q.drawEllipse(QPointF(25, 17), 3.5, 3.5);
        q.end();
        icon.addPixmap(on, QIcon::Normal, QIcon::On);
    }
    return icon;
}
}

/* The Cycle button's face: the hourglass dim when the cycle is off and in the
   accent (the palette's Highlight) when it is on, so the bar shows the mode
   at a glance in light and dark alike. */
namespace
{
QIcon cycleIcon()
{
    auto face = [](const QColor &ink) {
        const int px = 40;
        QPixmap pm(px, px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath bow;
        bow.moveTo(6, 9);
        bow.lineTo(20, 20);
        bow.lineTo(6, 31);
        bow.closeSubpath();
        bow.moveTo(34, 9);
        bow.lineTo(20, 20);
        bow.lineTo(34, 31);
        bow.closeSubpath();
        QColor fill = ink;
        fill.setAlphaF(ink.alphaF() * 0.35);
        p.setBrush(fill);
        p.setPen(QPen(ink, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(bow);
        return pm;
    };
    const QPalette pal = QApplication::palette();
    QColor dim = pal.color(QPalette::ButtonText);
    dim.setAlphaF(0.55);
    QColor accent = pal.color(QPalette::Highlight);
    QIcon icon;
    icon.addPixmap(face(dim), QIcon::Normal, QIcon::Off);
    icon.addPixmap(face(accent), QIcon::Normal, QIcon::On);
    icon.addPixmap(face(accent), QIcon::Active, QIcon::On);
    return icon;
}
}

void ShowManager::initTransportBar(QHBoxLayout *lay)
{
    QWidget *host = m_transportManualWidget;

    m_goStartAction = new QAction(transportIcon(QStringLiteral("start")), tr("To Start"), this);
    m_goStartAction->setToolTip(tr("The playhead to the start (Return in the timeline), "
                                   "when the show is stopped."));
    connect(m_goStartAction, &QAction::triggered, this, &ShowManager::slotGoToStart);
    m_goStartButton = new QToolButton(host);
    m_goStartButton->setObjectName(QStringLiteral("transportStart"));
    m_goStartButton->setDefaultAction(m_goStartAction);
    m_goStartButton->setAutoRaise(true);
    lay->insertWidget(0, m_goStartButton);

    m_cycleAction = new QAction(cycleIcon(), tr("Cycle"), this);
    m_cycleAction->setCheckable(true);
    m_cycleAction->setToolTip(tr("Cycle A-B (C)"));
    connect(m_cycleAction, &QAction::toggled, this, &ShowManager::slotCycleToggled);
    m_cycleButton = new QToolButton(host);
    m_cycleButton->setObjectName(QStringLiteral("transportCycle"));
    m_cycleButton->setDefaultAction(m_cycleAction);
    m_cycleButton->setAutoRaise(true);
    lay->addWidget(m_cycleButton);

    m_cycleAButton = new QToolButton(host);
    m_cycleAButton->setObjectName(QStringLiteral("transportCycleA"));
    m_cycleAButton->setText(QStringLiteral("A"));
    m_cycleAButton->setToolTip(tr("The cycle starts at the playhead"));
    m_cycleAButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(m_cycleAButton, &QToolButton::clicked, this, &ShowManager::slotSetCycleA);
    lay->addWidget(m_cycleAButton);

    m_cycleBButton = new QToolButton(host);
    m_cycleBButton->setObjectName(QStringLiteral("transportCycleB"));
    m_cycleBButton->setText(QStringLiteral("B"));
    m_cycleBButton->setToolTip(tr("The cycle ends at the playhead"));
    m_cycleBButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(m_cycleBButton, &QToolButton::clicked, this, &ShowManager::slotSetCycleB);
    lay->addWidget(m_cycleBButton);

    /* The choices are menu buttons reading "Count-in: 1 bar", "Snap: Beat"
       (MenuButton's style, as the Rig Overview's footer): a combo cost its
       widest item and a label. Each combo stays as the hidden model; the
       button follows its value, its enabled state and its tip. */
    m_countInCombo = new QComboBox(host);
    m_countInCombo->setObjectName(QStringLiteral("transportCountInModel"));
    m_countInCombo->addItem(tr("Off"), 0);
    m_countInCombo->addItem(tr("1 bar"), 1);
    m_countInCombo->addItem(tr("2 bars"), 2);
    m_countInCombo->addItem(tr("4 bars"), 4);
    m_countInCombo->setToolTip(tr("Count-in: bars of clicks at the tempo before Play rolls"));
    m_countInButton = new ComboMenuButton(m_countInCombo, tr("Count-in"), host);
    m_countInButton->setObjectName(QStringLiteral("transportCountIn"));
    lay->addWidget(m_countInButton);

    m_clickAction = new QAction(transportIcon(QStringLiteral("click")), tr("Click"), this);
    m_clickAction->setCheckable(true);
    m_clickAction->setChecked(false);       // off until asked for
    m_clickAction->setToolTip(tr("Click: a metronome on every beat while the show plays (off until "
                                 "you turn it on; in the accent colour while on)"));
    connect(m_clickAction, &QAction::toggled, this, [this](bool) { m_lastBeat = -1; });
    m_clickButton = new QToolButton(host);
    m_clickButton->setObjectName(QStringLiteral("transportClick"));
    m_clickButton->setDefaultAction(m_clickAction);
    m_clickButton->setAutoRaise(true);
    lay->addWidget(m_clickButton);

    // Snap: what a dragged or dropped item lands on, at the tempo where it
    // lands (a song's own beats inside it). Shift-drag places it freely.
    m_snapCombo = new QComboBox(host);
    m_snapCombo->setObjectName(QStringLiteral("transportSnapModel"));
    m_snapCombo->addItem(tr("Bar"), int(MultiTrackView::SnapBar));
    m_snapCombo->addItem(tr("Beat"), int(MultiTrackView::SnapBeat));
    m_snapCombo->addItem(tr("1/2"), int(MultiTrackView::SnapHalf));
    m_snapCombo->addItem(tr("1/4"), int(MultiTrackView::SnapQuarter));
    m_snapCombo->addItem(tr("Off"), -1);
    m_snapCombo->setCurrentIndex(4);
    m_snapCombo->setToolTip(tr("Snap: dragged and dropped items land on a bar, a beat, or half or a "
                               "quarter of one, at the song's own tempo inside a song "
                               "(Cmd+G on and off). Hold Shift to place one freely."));
    connect(m_snapCombo, &QComboBox::activated, this, &ShowManager::slotSnapChosen);
    m_snapButton = new ComboMenuButton(m_snapCombo, tr("Snap"), host);
    m_snapButton->setObjectName(QStringLiteral("transportSnap"));
    lay->addWidget(m_snapButton);

    m_click = new TransportClick(this);
    // Each click flashes the position display.
    connect(m_click, &TransportClick::clicked, this, [this](bool accent) {
        if (m_timeLabel == NULL)
            return;
        m_timeLabel->setStyleSheet(accent ? QStringLiteral("color: #e8a317;")
                                          : QStringLiteral("color: #4a90d9;"));
        QTimer::singleShot(90, m_timeLabel, [this]() { m_timeLabel->setStyleSheet(QString()); });
    });

    for (QObject *o : QList<QObject *>{ m_goStartAction, m_cycleAction, m_cycleAButton,
                                        m_cycleBButton, m_countInCombo, m_clickAction,
                                        m_snapCombo, m_stopAction })
    {
        if (QAction *a = qobject_cast<QAction *>(o))
            m_transportTips.insert(o, a->toolTip());
        else if (QWidget *w = qobject_cast<QWidget *>(o))
            m_transportTips.insert(o, w->toolTip());
    }

    m_countInTimer = new QTimer(this);
    m_countInTimer->setTimerType(Qt::PreciseTimer);
    connect(m_countInTimer, &QTimer::timeout, this, &ShowManager::slotCountInBeat);
}

int ShowManager::transportBpm() const
{
    if (m_show != NULL && m_show->timeDivisionBPM() > 0)
        return m_show->timeDivisionBPM();
    return m_bpmField != NULL ? m_bpmField->value() : 120;
}

int ShowManager::beatsPerBar() const
{
    if (m_show == NULL)
        return 4;
    switch (m_show->timeDivisionType())
    {
        case Show::BPM_3_4: return 3;
        case Show::BPM_2_4: return 2;
        default: return 4;
    }
}

const ShowSongTempo *ShowManager::songAt(quint32 ms) const
{
    if (m_show == NULL || m_showview == NULL)
        return NULL;
    return Show::songTempoAt(m_showview->songTempos(), ms);
}

double ShowManager::beatMsAt(quint32 ms) const
{
    if (const ShowSongTempo *t = songAt(ms))
        return t->beatMsAt(double(ms));
    return beatMs();
}

qint64 ShowManager::beatIndexAt(quint32 ms) const
{
    if (const ShowSongTempo *t = songAt(ms))
        return qint64(std::floor(t->beatAt(double(ms)) + 1e-9));
    return qint64(double(ms) / beatMs());
}

QString ShowManager::positionText(quint32 ms) const
{
    if (m_show == NULL || m_show->timeDivisionType() == Show::Time)
        return QString();
    const qint64 beat = beatIndexAt(ms);
    const qint64 bpb = beatsPerBarAt(ms);
    // the lead-in before a song's first downbeat counts bar 0, -1 ...
    const qint64 bar = (beat >= 0) ? beat / bpb : -((-beat + bpb - 1) / bpb);
    return QStringLiteral("%1.%2").arg(bar + 1).arg(beat - bar * bpb + 1);
}

void ShowManager::editSongTempo(AudioItem *item)
{
    if (item == NULL || item->showFunction() == NULL || m_show == NULL)
        return;
    if (refuseWhileLocked())
        return;
    if (SongTempoDialog::editItem(item, beatsPerBar(), transportBpm(), m_showview->getTimeFromCursor(),
                                  this, [this]() { pushUndoSnapshot(); }) == false)
        return;
    ShowFunction *sf = item->showFunction();
    setStatus(sf->hasTempo()
              ? tr("%1: %2 BPM inside the song.").arg(item->functionName())
                .arg(QString::number(sf->tempoBpm(), 'f', 2))
              : tr("%1: the show's tempo inside the song.").arg(item->functionName()));
}

void ShowManager::skipSilentLeadIn(AudioItem *item, qint32 ms)
{
    if (item == NULL || ms <= 0 || m_show == NULL || m_doc->isShowLocked())
        return;
    ShowFunction *sf = item->showFunction();
    if (sf == NULL || sf->sourceOffset() != 0 || quint32(ms) >= sf->duration())
        return;
    foreach (Track *track, m_show->tracks())
        if (track->showFunctions().contains(sf) && track->isLocked())
            return;
    pushUndoSnapshot();
    const quint32 dur = sf->duration();
    sf->setSourceOffset(quint32(ms));
    item->setDuration(dur - quint32(ms), false);
    m_showview->refreshSongTempos();
    m_doc->setModified();
    setStatus(tr("%1: its %2 s of silence before bar 1 skipped, so the song starts on its first "
                 "beat (⌘Z puts it back).")
              .arg(item->functionName()).arg(QString::number(double(ms) / 1000.0, 'f', 3)));
}

int ShowManager::beatsPerBarAt(quint32 ms) const
{
    if (const ShowSongTempo *t = songAt(ms))
        if (t->beatsPerBar > 0)
            return t->beatsPerBar;
    return beatsPerBar();
}

quint32 ShowManager::nextBarAt(quint32 ms) const
{
    // within a few ms of a bar line is on it
    const double slack = 15.0;
    const qint64 bpb = beatsPerBarAt(ms);
    if (const ShowSongTempo *t = songAt(ms))
    {
        const double beat = t->beatAt(double(ms) - slack);
        const double bar = std::ceil(beat / double(bpb)) * double(bpb);
        const double at = t->msAtBeat(bar);
        return at <= double(ms) ? ms : quint32(qMax(0.0, at));
    }
    const double barMs = beatMs() * double(bpb);
    if (barMs <= 0)
        return ms;
    const double at = std::ceil((double(ms) - slack) / barMs) * barMs;
    return at <= double(ms) ? ms : quint32(at);
}

quint32 ShowManager::nextBeatAt(quint32 ms) const
{
    // within a few ms of a beat is on it
    const double slack = 15.0;
    if (const ShowSongTempo *t = songAt(ms))
    {
        const double beat = std::ceil(t->beatAt(double(ms) - slack));
        const double at = t->msAtBeat(beat);
        return at <= double(ms) ? ms : quint32(qMax(0.0, at));
    }
    const double bMs = beatMs();
    if (bMs <= 0)
        return ms;
    const double at = std::ceil((double(ms) - slack) / bMs) * bMs;
    return at <= double(ms) ? ms : quint32(at);
}

void ShowManager::detectSongTempos(const QList<quint32> &functions)
{
    if (functions.isEmpty() || m_showview == NULL)
        return;
    foreach (ShowItem *item, m_showview->getItems())
    {
        AudioItem *au = qobject_cast<AudioItem *>(item);
        if (au != NULL && functions.contains(au->functionID())
            && au->showFunction() != NULL
            && au->showFunction()->tempoSource() == ShowFunction::TempoUnknown)
            au->detectTempo(beatsPerBar());
    }
}

int ShowManager::countInBars() const
{
    return m_countInCombo != NULL ? m_countInCombo->currentData().toInt() : 0;
}

bool ShowManager::countingIn() const
{
    return m_countInTimer != NULL && m_countInTimer->isActive();
}

void ShowManager::primeSongsAt(quint32 ms, quint32 preRollMs)
{
    releasePrimedSongs();
    if (m_show == NULL)
        return;
    foreach (Track *track, m_show->tracks())
    {
        if (track->isMute())
            continue;
        foreach (ShowFunction *sf, track->showFunctions())
        {
            Audio *audio = qobject_cast<Audio *>(m_doc->function(sf->functionID()));
            if (audio == NULL || ms < sf->startTime() || ms >= sf->startTime() + sf->duration())
                continue;
            // where the runner starts it: the time into it, past a left trim
            if (audio->primeOutput(ms - sf->startTime() + sf->sourceOffset(), preRollMs))
                m_primedSongs.append(audio->id());
        }
    }
}

void ShowManager::releasePrimedSongs()
{
    foreach (quint32 id, m_primedSongs)
        if (Audio *audio = qobject_cast<Audio *>(m_doc->function(id)))
            audio->releasePrimedOutput();     // not one the roll started
    m_primedSongs.clear();
}

void ShowManager::cancelCountIn()
{
    if (m_countInTimer != NULL)
        m_countInTimer->stop();
    releasePrimedSongs();
    m_countInLeft = 0;
    updatePlayStopChip();
    slotUpdateTime(m_showview->getTimeFromCursor());
}

void ShowManager::slotCountInBeat()
{
    if (m_countInLeft <= 0)
    {
        // Counted in: roll. The primed songs start on their first sample
        // (Audio::preRun takes the output); one that did not start is let go.
        m_countInTimer->stop();
        m_countInRolledAt = m_countInClock.isValid() ? m_countInClock.elapsed() : -1;
        m_lastBeat = -1;
        m_rollFromCountIn = true;
        slotStartPlayback();
        m_rollFromCountIn = false;
        updatePlayStopChip();
        QPointer<ShowManager> self(this);
        const QList<quint32> primed = m_primedSongs;
        m_primedSongs.clear();
        QTimer::singleShot(2000, this, [self, primed]()
        {
            if (self.isNull())
                return;
            foreach (quint32 id, primed)
                if (Audio *audio = qobject_cast<Audio *>(self->m_doc->function(id)))
                    audio->releasePrimedOutput();
        });
        return;
    }
    const int done = m_countInTotal - m_countInLeft;     // beats counted so far
    const int bpb = beatsPerBarAt(m_countInFrom);
    const int barsLeft = (m_countInLeft + bpb - 1) / bpb;
    m_timeLabel->setText(QStringLiteral("-%1.%2").arg(barsLeft).arg(done % bpb + 1));
    m_click->click(done % bpb == 0);
    m_countInLeft--;
    // The next beat at its own time on the count-in's clock (a timer's
    // lateness is not carried on to the beats after it, nor the roll)
    if (done > 0 && m_countInClock.isValid() && m_countInBeatMs > 0)
    {
        const double next = double(done + 1) * m_countInBeatMs;
        m_countInTimer->start(qMax(0, int(next - double(m_countInClock.elapsed()) + 0.5)));
    }
}

void ShowManager::clickOnBeat(quint32 ms)
{
    // The Click button, or CLICK lit on a board (it flashes its lamp; the
    // Timeline sounds the beat for it).
    const bool boardClick = !m_boardTransport.isNull() && m_boardTransport->anyClickOn();
    if (m_clickAction == nullptr || (m_clickAction->isChecked() == false && boardClick == false)
        || transportPlaying() == false)
        return;
    const ShowSongTempo *song = songAt(ms);
    const qint64 songKey = song != NULL ? qint64(song->start) : -1;
    const qint64 beat = beatIndexAt(ms);
    if (beat == m_lastBeat && songKey == m_lastBeatSong)
        return;
    m_lastBeat = beat;
    m_lastBeatSong = songKey;
    const qint64 bpb = beatsPerBarAt(ms);
    m_click->click(((beat % bpb) + bpb) % bpb == 0);
}

void ShowManager::slotGoToStart()
{
    if (m_show == NULL)
        return;
    if (followingTimecode())
    {
        sayFollowingTimecode();
        return;
    }
    // Only when stopped (bench 9.14, as Logic): a playing show is never
    // jumped back; stop it first.
    if (transportPlaying() || countingIn())
        return;
    m_lastBeat = -1;
    if (m_show->isPaused())
    {
        cursorMovedDuringPause = true;   // Play restarts it there
    }
    m_showview->resumeFollow();
    m_showview->moveCursor(0);
    slotUpdateTime(0);
}

void ShowManager::defaultCycleRange()
{
    const quint32 at = m_showview->getTimeFromCursor();
    if (m_show != NULL)
    {
        // The section the playhead is in.
        const QMap<quint32, ShowMarker> markers = m_show->markers();
        for (auto it = markers.constBegin(); it != markers.constEnd(); ++it)
            if (it.key() <= at && it.value().end > at)
            {
                m_cycleStart = it.key();
                m_cycleEnd = it.value().end;
                return;
            }
    }
    m_cycleStart = at;
    m_cycleEnd = at + quint32(4 * beatsPerBarAt(at) * beatMsAt(at));
}

void ShowManager::applyCycle()
{
    const bool on = m_cycleAction != nullptr && m_cycleAction->isChecked();
    if (!m_cycleShow.isNull() && m_cycleShow != m_show)
        m_cycleShow->setCycle(false, 0, 0);
    m_cycleShow = m_show;
    if (m_show != NULL)
        m_show->setCycle(on, m_cycleStart, m_cycleEnd);
    m_showview->setCycleRange(on, m_cycleStart, m_cycleEnd);
}

void ShowManager::slotCycleToggled(bool on)
{
    if (on && m_cycleEnd <= m_cycleStart)
        defaultCycleRange();
    applyCycle();
    // A board's CYCLE lamp and a Cycle (Timeline) key's light follow it.
    if (!m_boardTransport.isNull())
        m_boardTransport->refreshAll();
    if (m_doc->controlMap() != nullptr)
        m_doc->controlMap()->refreshLamps();
}

void ShowManager::slotSetCycleA()
{
    m_cycleStart = m_showview->getTimeFromCursor();
    if (m_cycleEnd <= m_cycleStart)
        m_cycleEnd = m_cycleStart + quint32(4 * beatsPerBarAt(m_cycleStart) * beatMsAt(m_cycleStart));
    applyCycle();
}

void ShowManager::slotSetCycleB()
{
    const quint32 at = m_showview->getTimeFromCursor();
    const quint32 fourBars = quint32(4 * beatsPerBarAt(at) * beatMsAt(at));
    if (at == 0)
        return;                          // nothing before 0 to cycle
    m_cycleEnd = at;
    if (m_cycleStart >= m_cycleEnd)
        m_cycleStart = m_cycleEnd > fourBars ? m_cycleEnd - fourBars : 0;
    applyCycle();
}

void ShowManager::slotCycleDragged(quint32 startMs, quint32 endMs)
{
    if (endMs <= startMs)
        return;
    if (followingTimecode())
    {
        sayFollowingTimecode();     // the cycle is the transport's: greyed
        return;
    }
    m_cycleStart = startMs;
    m_cycleEnd = endMs;
    if (m_cycleAction->isChecked())
        applyCycle();
    else
        m_cycleAction->setChecked(true);  // toggled() applies it
}

QAction *ShowManager::pageKeyAction(const QKeyEvent *ke) const
{
    const QKeySequence key(QKeyCombination(ke->modifiers() & ~Qt::KeypadModifier, Qt::Key(ke->key())));
    for (QAction *a : { m_addSequenceAction, m_addAudioAction, m_addVideoAction, m_duplicateAction })
        if (a != nullptr && a->isEnabled() && a->shortcut() == key)
            return a;
    return nullptr;
}

bool ShowManager::event(QEvent *ev)
{
    /* A page key comes here only when nothing on the page took it first: a
       name being typed keeps ⌘A for Select All, the sidebar's list keeps
       it for its own. Claimed on the override, so the window's action on
       the same key is not asked: two actions in reach on
       one key are ambiguous to Qt, and then neither runs. The press that
       follows then triggers it. */
    if (ev->type() == QEvent::ShortcutOverride || ev->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        updateDuplicateAction();    // the selection now, not at the last menu
        if (QAction *a = pageKeyAction(ke))
        {
            ke->accept();
            if (ev->type() == QEvent::KeyPress)
                a->trigger();
            return true;
        }
    }
    return QWidget::event(ev);
}

bool ShowManager::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_toolbar && ev->type() == QEvent::Resize)
        QTimer::singleShot(0, this, [this]() { updateTransportFit(); });
    // Into the top bar or home again: the words' place changes
    // (styleWhereShown()), so the row is fitted again whatever its width.
    if (obj == m_toolbar && ev->type() == QEvent::ParentChange)
        QTimer::singleShot(0, this, [this]() {
            m_transportFitWidth = -1;
            updateTransportFit();
        });
    if (obj == m_showview && ev->type() == QEvent::KeyPress)
    {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        // Only when nothing in the timeline takes keys (a marker's or a
        // track's name being typed is a focus item in the scene).
        const bool free = m_showview->scene() == NULL || m_showview->scene()->focusItem() == NULL;
        const Qt::KeyboardModifiers mods = ke->modifiers() & ~Qt::KeypadModifier;
        const bool transportKey = ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter
                                  || ke->key() == Qt::Key_C;
        if (free && mods == Qt::NoModifier && transportKey && followingTimecode())
        {
            // The transport is greyed while following (bench 9.15): say why.
            sayFollowingTimecode();
            return true;
        }
        if (free && mods == Qt::NoModifier)
        {
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter)
            {
                slotGoToStart();
                return true;
            }
            if (ke->key() == Qt::Key_C)
            {
                m_cycleAction->toggle();
                return true;
            }
        }
    }
    return QWidget::eventFilter(obj, ev);
}

void ShowManager::registerBoardTransport()
{
    if (s_instance != this || m_doc->controlMap() == nullptr)
        return;
    m_boardTransport = m_doc->controlMap()->transport();
    BoardTransport::TimelineHandler h;
    h.show = [this]() { return m_show; };
    h.isPlaying = [this]() { return m_show != NULL && m_show->isRunning() && !m_show->isPaused(); };
    h.isPaused = [this]() { return m_show != NULL && m_show->isRunning() && m_show->isPaused(); };
    h.playPause = [this]() { slotStartPlayback(); };
    h.pause = [this]() { boardPause(); };
    h.countingIn = [this]() { return countingIn(); };
    h.stop = [this]() { slotStopInPlace(); };
    h.jumpMarker = [this](int dir) { jumpToMarker(dir, true); };
    h.addMarker = [this]() {
        if (m_show == NULL)
            return;
        const quint32 time = m_showview->getTimeFromCursor();
        quint32 end = time + 15000;
        for (quint32 t : m_show->markers().keys())
            if (t > time && t < end)
                end = t;
        pushUndoSnapshot();
        m_show->setMarker(time, end, tr("Mark %1").arg(m_show->markers().count() + 1));
        m_showview->setMarkers(m_show->markers());
        m_doc->setModified();
    };
    h.scrub = [this](int steps) {
        // A running show plays on; a stopped or paused one has its playhead moved (a tenth of a second a step).
        if (m_show == NULL || (m_show->isRunning() && !m_show->isPaused()))
            return;
        const qint64 t = qMax(qint64(0), qint64(m_showview->getTimeFromCursor()) + qint64(steps) * 100);
        boardSeek(quint32(t));
    };
    h.zoom = [this](int steps) { m_showview->stepZoom(steps); };
    h.selectTrack = [this](Track *t) {
        if (t == NULL)
            return;
        m_showview->activateTrack(t);
        slotTrackClicked(t);
        if (!m_boardTransport.isNull())
            m_boardTransport->refreshAll();
    };
    h.selectedTrack = [this]() { return m_currentTrack; };
    h.followsTimecode = [this]() {
        return m_show != NULL && m_show->timecodeFollow() && m_doc->timecodeSource() != NULL
               && m_doc->timecodeSource()->isRunning();
    };
    h.position = [this]() { return m_show != NULL ? m_showview->cursorTime() : 0u; };
    h.seek = [this](quint32 ms) { boardSeek(ms); };
    h.cycleOn = [this]() { return m_cycleAction != nullptr && m_cycleAction->isChecked(); };
    // A board's CYCLE key and the map's Cycle (Timeline) job: as C.
    h.toggleCycle = [this]() {
        if (followingTimecode())
            sayFollowingTimecode();
        else if (m_cycleAction != nullptr)
            m_cycleAction->toggle();
    };
    m_boardTransport->setTimeline(h);
}

void ShowManager::jumpToMarker(int dir, bool toEnd)
{
    constexpr quint32 kMarkerSlackMs = 100;     // as BoardTransport::seekWouldAct()
    if (m_show == NULL)
        return;
    const quint32 now = m_showview->getTimeFromCursor();
    quint32 to = 0;
    bool found = dir < 0;   // back past the first marker: the start
    const QList<quint32> starts = m_show->markers().keys();
    if (dir < 0)
    {
        // A press just after a marker goes to the one before it, as a DAW's.
        for (quint32 t : starts)
            if (t + 500 < now)
                to = t;
    }
    else
    {
        // A press just before a marker (the playhead put a frame short of it) goes on past it.
        for (quint32 t : starts)
            if (t > now + kMarkerSlackMs)
            {
                to = t;
                found = true;
                break;
            }
        /* No marker ahead: to the end of the show, as REW goes to the start
           (FF is lit while it would move: BoardTransport::seekWouldAct()). */
        if (toEnd && !found && m_show->totalDuration() > now + kMarkerSlackMs)
        {
            to = m_show->totalDuration();
            found = true;
        }
    }
    if (found)
        boardSeek(to);
}

void ShowManager::syncFollowedMarkers()
{
    if (m_show != NULL && m_show->syncFollowedMarkers() > 0)
    {
        m_showview->setMarkers(m_show->markers());
        m_doc->setModified();
    }
}

void ShowManager::clickSeek(quint32 ms, Qt::KeyboardModifiers mods)
{
    if (m_show == NULL || !m_show->isRunning() || m_show->isPaused())
        return;
    /* A stray click must not jump a live show: in Operate (or with the show
       locked) it takes ⌥ and the click, as the board's REW / FF take SHIFT. */
    const bool guarded = m_doc->mode() == Doc::Operate || m_doc->isShowLocked();
    if (guarded && (mods & Qt::AltModifier) == 0)
    {
        // The playhead back where the show plays; the next tick keeps it there.
        m_showview->locatePlayhead(m_show->runningTime());
        const QString alt = QKeySequence(Qt::Key_Alt).toString(QKeySequence::NativeText);
        setStatus(m_doc->mode() == Doc::Operate
                      ? tr("In Operate a click does not move the running show: hold %1 and click to jump.").arg(alt)
                      : tr("The show is locked: a click does not move the running show. Hold %1 and click to jump.").arg(alt));
        return;
    }
    boardSeek(ms);
}

void ShowManager::boardSeek(quint32 ms)
{
    if (m_show == NULL)
        return;
    if (m_show->isRunning() && !m_show->isPaused())
    {
        // Never under live timecode: the show is slaved to it.
        if (m_show->timecodeFollow() && m_doc->timecodeSource() != NULL && m_doc->timecodeSource()->isRunning())
            return;
        m_show->stop(functionParent());
        m_show->stopAndWait();
        m_show->start(m_doc->masterTimer(), functionParent(), ms);
        claimForShow();
        m_boardSeekTo = ms;
        m_boardSeekAtMs = SteadyClock::ms();
    }
    m_showview->resumeFollow();
    // The eased playhead too: its next frame must not ease it back to where the show was.
    m_showview->locatePlayhead(ms);
    slotUpdateTime(ms);
}

/*********************************************************************
 * Timeline control (global coordination — Operate mode)
 *********************************************************************/

bool ShowManager::timelineControlActive() const
{
    // The timeline drives the rig only in Operate, while a show is running and
    // not suspended. In Design the active-tab ownership model applies instead.
    return m_doc->mode() == Doc::Operate &&
           m_show != NULL && m_show->isRunning() &&
           m_show->isTimelineSuspended() == false;
}

bool ShowManager::timelineSuspended() const
{
    return m_show != NULL && m_show->isRunning() && m_show->isTimelineSuspended();
}

void ShowManager::setTimelineSuspended(bool enable)
{
    if (m_show == NULL || m_show->isRunning() == false)
        return;
    if (m_show->isTimelineSuspended() == enable)
        return;

    m_show->setTimelineSuspended(enable);
    emit timelineControlChanged();
}

void ShowManager::toggleTimelineSuspended()
{
    if (m_show == NULL || m_show->isRunning() == false)
        return;
    setTimelineSuspended(m_show->isTimelineSuspended() == false);
}

quint32 ShowManager::currentShowId() const
{
    return m_show != NULL ? m_show->id() : Function::invalidId();
}

void ShowManager::setFollowTimecode(bool enable)
{
    if (m_followMtcAction != NULL && m_followMtcAction->isChecked() != enable)
    {
        // The toolbar action's toggled() slot does the real work + persistence.
        m_followMtcAction->setChecked(enable);
    }
    else
    {
        slotFollowMtcToggled(enable);
    }
    // slotFollowMtcToggled emits followTimecodeChanged for us (either via the
    // action's toggled() or the direct call above).
}

bool ShowManager::followTimecode() const
{
    return m_show != NULL && m_show->timecodeFollow();
}

void ShowManager::toggleFollowTimecode()
{
    setFollowTimecode(followTimecode() == false);
}

ShowFunction *ShowManager::addFunctionToTrack(Function *f, Track *track, quint32 startTime)
{
    if (f == NULL || track == NULL)
        return NULL;

    Function::Type t = f->type();

    // A bare Scene is placed directly as a simple timed clip (SceneItem). The
    // ShowRunner runs the Scene for the clip's duration — no hidden Sequence /
    // chase wrapper (which used to clutter the Functions list and confuse the
    // "a scene became a chase?" mental model).
    if (t == Function::SceneType)
    {
        Scene *scene = qobject_cast<Scene*>(f);
        ShowFunction *sf = track->createShowFunction(scene->id());
        sf->setStartTime(startTime);
        sf->setDuration(SceneItem::defaultDuration());
        m_showview->addScene(scene, track, sf);
        return sf;
    }

    ShowFunction *sf = track->createShowFunction(f->id());
    sf->setStartTime(startTime);

    switch (t)
    {
        case Function::ChaserType:
        case Function::SequenceType:
        {
            /* A Show Tree cue list's chaser: a cue-list clip of its cue
               times (TIMELINE_SHOWTREE.md P1), which follows the
               timeline's clock (P2). Its own drop point only counts when
               no cue has a time yet. */
            const quint32 listId = CueListClip::listOfChaser(m_doc, f->id());
            if (listId != Function::invalidId())
            {
                sf->setCueTimes(true);
                QString said;
                ShowTreeController *st = m_doc->showTree();
                const quint64 before = st->undoStamp();
                CueListClip::place(m_doc, listId, m_show, startTime, &said);
                m_showview->addSequence(qobject_cast<Chaser*>(f), track, sf);
                if (st->undoStamp() != before)
                    CueListItem::noteTimelineStep(st->undoStamp());
                setStatus(said);
                break;
            }
            m_showview->addSequence(qobject_cast<Chaser*>(f), track, sf);
        }
        break;
        case Function::AudioType:
            m_showview->addAudio(qobject_cast<Audio*>(f), track, sf);
        break;
        case Function::RGBMatrixType:
            m_showview->addRGBMatrix(qobject_cast<RGBMatrix*>(f), track, sf);
        break;
        case Function::EFXType:
            m_showview->addEFX(qobject_cast<EFX*>(f), track, sf);
        break;
        case Function::VideoType:
            addVideoItem(qobject_cast<Video*>(f), track, sf);
        break;
        case Function::CollectionType:
        {
            Collection *c = qobject_cast<Collection*>(f);
            if (sf->duration() == 0 && c != NULL && c->totalDuration() == 0)
                sf->setDuration(10000);
            m_showview->addCollection(c, track, sf);
        }
        break;
        default:
            track->removeShowFunction(sf); // unsupported on a timeline
            return NULL;
        break;
    }
    return sf;
}

void ShowManager::slotFunctionDropped(quint32 funcID, quint32 startTime, Track *track)
{
    if (m_show == NULL || refuseWhileLocked())
        return;
    stopForStructuralEdit();

    // Don't drop onto a locked track.
    if (track != NULL && track->isLocked())
        return;

    Function *f = m_doc->function(funcID);
    if (f == NULL)
        return;

    // Forbid dropping the show into itself (directly or transitively).
    if (f->id() == m_show->id() || f->contains(m_show->id()))
    {
        setStatus(tr("\"%1\" can't go on its own timeline.").arg(f->name()));
        return;
    }

    // What a timeline holds: say so when it cannot hold this (a show was
    // refused with no word, and a new track made for it stayed empty).
    switch (f->type())
    {
        case Function::SceneType: case Function::ChaserType: case Function::SequenceType:
        case Function::AudioType: case Function::VideoType: case Function::RGBMatrixType:
        case Function::EFXType: case Function::CollectionType:
            break;
        default:
            setStatus(tr("\"%1\" is a %2: a timeline holds scenes, cue lists, effects, collections, "
                         "songs and videos, not another %2. Add what is in it instead.")
                          .arg(f->name(), Function::typeToString(f->type()).toLower()));
            return;
    }

    // One clip per cue list in a show: its times are the list's own.
    Track *clipTrack = NULL;
    if (CueListClip::listOfChaser(m_doc, f->id()) != Function::invalidId()
        && CueListClip::clipOf(m_show, f->id(), &clipTrack) != NULL)
    {
        setStatus(tr("%1 is already on track \"%2\": a cue list sits on the timeline once, at its cue times.")
                      .arg(f->name(), clipTrack != NULL ? clipTrack->name() : QString()));
        return;
    }

    pushUndoSnapshot();

    // No track under the drop => create a fresh track for it.
    if (track == NULL)
    {
        track = new Track();
        track->setName(tr("Track %1").arg(m_show->tracks().count() + 1));
        m_show->addTrack(track);
        m_showview->addTrack(track);
    }

    m_currentTrack = track;
    m_showview->activateTrack(track);
    ShowFunction *sf = addFunctionToTrack(f, track, startTime);
    if (sf != NULL && sf->cueTimes() == false)
        m_showview->resolveCollisions(track, sf); // DAW-style push

    m_showview->setEmptyMessage(QString());
    m_doc->setModified();
    // A new first clip of a cue, or clips pushed along: their markers follow.
    syncFollowedMarkers();
    m_addSequenceAction->setEnabled(true);
    m_addAudioAction->setEnabled(true);
    m_addVideoAction->setEnabled(true);
    m_deleteAction->setEnabled(true);
    m_showview->updateViewSize();
}

void ShowManager::slotAddAtRequested(quint32 startTime, Track *track)
{
    if (m_show == NULL || refuseWhileLocked())
        return;
    stopForStructuralEdit();

    FunctionSelection fs(this, m_doc);
    QList<quint32> disabledList;
    foreach (Function *function, m_doc->functions())
    {
        if (function->contains(m_show->id()))
            disabledList << function->id();
    }
    fs.setDisabledFunctions(disabledList);
    fs.setMultiSelection(false);
    fs.setFilter(Function::SceneType | Function::ChaserType | Function::SequenceType |
                 Function::AudioType | Function::RGBMatrixType | Function::EFXType |
                 Function::CollectionType);
    fs.disableFilters(Function::ShowType | Function::ScriptType);

    if (fs.exec() != QDialog::Accepted)
        return;

    QList<quint32> ids = fs.selection();
    if (ids.isEmpty())
        return;

    slotFunctionDropped(ids.first(), startTime, track);
}

void ShowManager::slotShowLockedChanged(bool locked)
{
    m_showview->setEditable(locked == false);
}

void ShowManager::slotTrackColorChangeRequested(Track *track)
{
    if (track == NULL)
        return;
    QColor c = QColorDialog::getColor(track->color().isValid() ? track->color()
                                      : QColor(76, 98, 115), this, tr("Track Colour"));
    if (c.isValid() == false)
        return;
    track->setColor(c);
    m_doc->setModified();
    // Track::changed() -> TrackItem repaints; nothing else needed.
}

void ShowManager::slotMarkerAddRequested(quint32 time)
{
    if (m_show == NULL)
        return;
    bool ok = false;
    QString label = QInputDialog::getText(this, tr("Add Section Marker"),
                        tr("Label for this section of the show:"),
                        QLineEdit::Normal, QString(), &ok);
    if (ok == false || label.trimmed().isEmpty())
        return;

    // Default the section to run until the next marker, else 15 s.
    quint32 end = time + 15000;
    QMapIterator<quint32, ShowMarker> it(m_show->markers());
    while (it.hasNext())
    {
        it.next();
        if (it.key() > time && it.key() < end)
            end = it.key();
    }

    // Give new markers a colour cycled from a small palette.
    static const char *palette[] = { "#e0a820", "#4a90d9", "#5aa469", "#c0504d",
                                     "#8e6fb0", "#3fa8a0", "#d07030" };
    int idx = m_show->markers().count() % 7;
    pushUndoSnapshot();
    m_show->setMarker(time, end, label.trimmed(), QColor(palette[idx]));
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotMarkerEditRequested(quint32 time)
{
    if (m_show == NULL || time == UINT_MAX)
        return;
    ShowMarker m = m_show->markers().value(time);
    bool ok = false;
    QString label = QInputDialog::getText(this, tr("Rename Marker"),
                        tr("Marker label:"), QLineEdit::Normal, m.label, &ok);
    if (ok == false)
        return;
    pushUndoSnapshot();
    m_show->setMarker(time, m.end, label.trimmed(), m.color); // empty label removes it
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotMarkerRelabel(quint32 time, QString label)
{
    if (m_show == NULL || time == UINT_MAX)
        return;
    ShowMarker m = m_show->markers().value(time);
    pushUndoSnapshot();
    // Empty label removes the marker (consistent with setMarker semantics).
    m_show->setMarker(time, m.end, label, m.color);
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotMarkerColorRequested(quint32 time)
{
    if (m_show == NULL || time == UINT_MAX)
        return;
    ShowMarker m = m_show->markers().value(time);
    QColor c = QColorDialog::getColor(m.color.isValid() ? m.color : QColor("#e0a820"),
                                      this, tr("Marker Colour"));
    if (c.isValid() == false)
        return;
    pushUndoSnapshot();
    m_show->setMarker(time, m.end, m.label, c);
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotMarkerStopHere(quint32 time, bool on)
{
    if (m_show == NULL || time == UINT_MAX || m_show->markers().contains(time) == false
        || m_show->markerStopHere(time) == on)
        return;
    pushUndoSnapshot();
    m_show->setMarkerStopHere(time, on);
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotStoppedHere(quint32 ms)
{
    // The runner stopped the show on the marker: a normal stop (the songs,
    // cue lists following the timeline), the playhead left on the marker
    // so Play carries on from it.
    if (m_show == NULL)
        return;
    m_lastBeat = -1;
    if (m_show->isRunning())
        m_show->stop(functionParent());
    updatePlayStopChip();
    // The eased playhead still chasing an earlier tick must not pull the
    // cursor back off the marker.
    m_showview->stopPlayhead();
    m_showview->moveCursor(ms);
    slotUpdateTime(ms);
    const QString label = m_show->markers().value(ms).label;
    setStatus(tr("Stopped at \"%1\" (Stop Here). Play carries on from it.").arg(label));
}

void ShowManager::slotMarkerDeleteRequested(quint32 time)
{
    if (m_show == NULL || time == UINT_MAX)
        return;
    pushUndoSnapshot();
    m_show->removeMarker(time);
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotMarkerMoved(quint32 oldStart, quint32 newStart, quint32 newEnd,
                                  QString label, QColor color)
{
    if (m_show == NULL || oldStart == UINT_MAX || label.isEmpty())
        return;
    pushUndoSnapshot();
    // Carry the manual-cue-list link and Stop Here across the move (new start = new key).
    ShowMarker m = m_show->markers().value(oldStart);
    m_show->removeMarker(oldStart);
    m.end = newEnd;
    m.label = label;
    m.color = color;
    m_show->setMarkerData(newStart, m);
    // A bound marker keeps following, from its new offset.
    if (m.followFunction != Function::invalidId()
        && m_show->setMarkerFollow(newStart, m.followFunction) == false)
        m_show->clearMarkerFollow(newStart);
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotShowLengthChangeRequested(quint32 ms)
{
    if (m_show == NULL)
        return;
    m_show->setConfiguredDuration(ms);   // 0 = auto (fit content)
    m_doc->setModified();
    m_showview->setConfiguredLength(ms);
}

void ShowManager::slotShowEndAtSmpteRequested(quint32 smpteMs)
{
    if (m_show == NULL)
        return;
    // The show's timecode start (offset) maps to timeline position 0, so the
    // timeline length that ends at this SMPTE = smpte − offset.
    const quint32 offset = m_show->timecodeOffset();
    const quint32 ms = (smpteMs > offset) ? (smpteMs - offset) : 0;
    slotShowLengthChangeRequested(ms);
}

void ShowManager::slotMarkerFollow(quint32 time, quint32 functionId)
{
    if (m_show == NULL || time == UINT_MAX || m_show->markers().contains(time) == false)
        return;
    pushUndoSnapshot();
    if (m_show->setMarkerFollow(time, functionId) == false)
    {
        // Nothing changed: take the step back.
        m_undoStack.removeLast();
        return;
    }
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
    const Function *f = m_doc->function(functionId);
    setStatus(tr("\"%1\" now follows %2.").arg(m_show->markers().value(time).label,
                                              f != NULL ? f->name() : QString()));
}

void ShowManager::slotMarkerUnfollow(quint32 time)
{
    if (m_show == NULL || time == UINT_MAX || m_show->markers().contains(time) == false
        || m_show->markers().value(time).followFunction == Function::invalidId())
        return;
    pushUndoSnapshot();
    m_show->clearMarkerFollow(time);
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotMarkerSetCueList(quint32 time)
{
    if (m_show == NULL || time == UINT_MAX)
        return;

    // Link a Chaser (manual GO cue list) covering this off-clock section.
    FunctionSelection fs(this, m_doc);
    fs.setMultiSelection(false);
    fs.setFilter(Function::ChaserType);
    fs.disableFilters(Function::SceneType | Function::CollectionType | Function::EFXType |
                      Function::RGBMatrixType | Function::AudioType | Function::VideoType |
                      Function::ShowType | Function::ScriptType | Function::SequenceType);
    if (fs.exec() != QDialog::Accepted || fs.selection().isEmpty())
        return;
    pushUndoSnapshot();
    m_show->setMarkerCueList(time, fs.selection().first());
    m_showview->setMarkers(m_show->markers());
    m_doc->setModified();
}

void ShowManager::slotNewTrackRequested()
{
    if (m_show == NULL || refuseWhileLocked())
        return;
    stopForStructuralEdit();

    pushUndoSnapshot();
    Track *track = new Track();
    track->setName(tr("Track %1").arg(m_show->tracks().count() + 1));
    m_show->addTrack(track);
    m_showview->addTrack(track);
    m_currentTrack = track;
    m_showview->activateTrack(track);
    m_doc->setModified();
    m_showview->setEmptyMessage(QString());
    m_showview->updateViewSize();
}

void ShowManager::slotItemDroppedBelowTracks(ShowItem *item)
{
    if (item == NULL || m_show == NULL || refuseWhileLocked())
        return;

    if (QMessageBox::question(this, tr("New Track"),
            tr("Create a new track for \"%1\"?").arg(item->functionName()),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
    {
        // Declined: rebuild so the item snaps back to its original track.
        updateMultiTrackView();
        return;
    }

    Track *track = new Track();
    track->setName(tr("Track %1").arg(m_show->tracks().count() + 1));
    m_show->addTrack(track);
    m_showview->addTrack(track);
    m_showview->moveItemToTrack(item, track);
    m_currentTrack = track;
    m_showview->activateTrack(track);
    m_doc->setModified();
    m_showview->updateViewSize();
}

/*********************************************************************
 * MIDI Time Code follow
 *********************************************************************/

void ShowManager::slotFollowMtcToggled(bool enable)
{
    if (m_show != NULL)
    {
        m_show->setTimecodeFollow(enable);

        // Turning follow OFF ends the follow session: otherwise the runner
        // reverts to normal playback and free-runs the cursor forward. Stop it
        // and park the playhead.
        if (enable == false && m_show->isRunning())
        {
            m_show->stop(functionParent());
            m_showview->stopPlayhead();
            updatePlayStopChip();
        }
    }
    updateTransportVisibility(enable);

    // Keep global indicators (main-toolbar toggle, MIDI-mappable VC buttons) in
    // sync however the follow arming was changed.
    emit followTimecodeChanged(enable);
}

void ShowManager::updateTransportVisibility(bool followingMtc)
{
    // Manual transport controls have nothing to control while MTC drives the
    // timeline; swap them for a read-only indicator, and back. Also updates
    // m_followMtcButton's label (it doubles as the indicator — no separate
    // read-only label). Factored out of slotFollowMtcToggled() because
    // updateMultiTrackView() also needs to call this directly: it syncs
    // m_followMtcAction's checked state via blockSignals() (switching shows
    // must not re-arm/disarm anything), which means slotFollowMtcToggled() —
    // wired to the action's toggled() — never runs for that path. Without
    // this being called from both places, the button's checked state (which
    // Qt does sync automatically via setDefaultAction) would say one thing
    // while its stale text and the transport widgets said another.
    if (m_followMtcAction != NULL)
    {
        m_followMtcAction->setText(followingMtc ? tr("● FOLLOWING MTC")
                                                 : tr("Follow MTC (off)"));
        // Said in full on the tip: on a narrow window the chip is its icon only.
        m_followMtcAction->setToolTip(followingMtc
            ? tr("Following MTC (on): the incoming timecode drives the show and the transport "
                 "is greyed. Click to turn it off and play from here.")
            : tr("Follow MTC is off: the show plays on its own clock. Click to follow incoming "
                 "MIDI Time Code (e.g. from Logic)."));
    }
    updateTcOffsetText();
    // The transport bar stays: greyed while following, never hidden.
    if (m_transportManualAction != NULL)
        m_transportManualAction->setVisible(true);
    if (m_transportMtcAction != NULL)
        m_transportMtcAction->setVisible(followingMtc);
    updateTransportEnabled();
    // The row's chips changed width (the offset setup, the follow words).
    m_transportFitWidth = -1;
    updateTransportFit();
}

void ShowManager::updateTcOffsetText()
{
    if (m_tcOffsetButton == nullptr)
        return;
    if (!m_fittingTransport)
        m_transportFitWidth = -1;       // its width changes: fit the row again
    const quint32 off = m_show != NULL ? m_show->timecodeOffset() : 0;
    const QString at = QStringLiteral("%1:%2:%3").arg(off / 3600000, 2, 10, QLatin1Char('0'))
                           .arg((off / 60000) % 60, 2, 10, QLatin1Char('0'))
                           .arg((off / 1000) % 60, 2, 10, QLatin1Char('0'));
    const QString full = tr("Timeline 0 = %1").arg(at);
    // The whole words on a wide row; "TC 0…" only at the narrowest step.
    m_tcOffsetButton->setText(m_tcOffsetShort ? tr("TC 0…") : full);
    m_tcOffsetButton->setToolTip(tr("%1: the incoming timecode that lines up with the start of "
                                    "this show's timeline. Click to change it.").arg(full));
}

bool ShowManager::followingTimecode() const
{
    return m_show != NULL && m_show->timecodeFollow();
}

QString ShowManager::followingTimecodeWhy()
{
    return tr("Following MTC: the timecode drives the show. "
              "Turn off Follow MTC to play from here.");
}

void ShowManager::sayFollowingTimecode()
{
    const QString why = followingTimecodeWhy();
    setStatus(why);
    emit refused(why);
    emit said(why);
}

void ShowManager::updateTransportEnabled()
{
    if (m_playAction == NULL || m_goStartAction == nullptr)
        return;
    const bool following = followingTimecode();
    const bool playing = transportPlaying() || countingIn();
    const QString why = followingTimecodeWhy();

    auto apply = [following, &why](QObject *o, bool enabled, const QString &ownTip) {
        if (o == nullptr)
            return;
        const QString tip = following ? why : ownTip;
        if (QAction *a = qobject_cast<QAction *>(o))
        {
            a->setEnabled(enabled);
            if (a->toolTip() != tip)
                a->setToolTip(tip);
        }
        else if (QWidget *w = qobject_cast<QWidget *>(o))
        {
            w->setEnabled(enabled);
            if (w->toolTip() != tip)
                w->setToolTip(tip);
        }
    };
    auto own = [this](QObject *o) { return m_transportTips.value(o); };

    if (m_followSpaceShortcut != nullptr)
        m_followSpaceShortcut->setEnabled(following);
    apply(m_playAction, !following, playing ? tr("Stop the show and its songs (Space)")
                                            : tr("Play from the playhead (Space)"));
    apply(m_stopAction, !following, own(m_stopAction));
    // To Start only when stopped: a playing show is never jumped.
    apply(m_goStartAction, !following && !playing,
          playing ? tr("To Start moves the playhead when the show is stopped: stop it first")
                  : own(m_goStartAction));
    apply(m_cycleAction, !following, own(m_cycleAction));
    apply(m_cycleAButton, !following, own(m_cycleAButton));
    apply(m_cycleBButton, !following, own(m_cycleBButton));
    apply(m_countInCombo, !following, own(m_countInCombo));
    apply(m_clickAction, !following, own(m_clickAction));
    // The chip follows its action, but say why on the button itself too.
    if (m_playStopButton != NULL)
        m_playStopButton->setToolTip(m_playAction->toolTip());
}

void ShowManager::slotTimecodePosition(quint32 msPosition)
{
    if (m_show == NULL)
        return;

    // Map the absolute timecode onto the (0-based) timeline via the offset.
    quint32 offset = m_show->timecodeOffset();
    // Auto-align to the SMPTE hour: Logic rolls from 01:00:00:00 by default, so
    // if no offset is set yet and timecode arrives hours-based, snap timeline 0
    // to that hour boundary. The user can still override via the TC 0… menu.
    if (offset == 0 && msPosition >= 3600000)
    {
        offset = (msPosition / 3600000) * 3600000;
        m_show->setTimecodeOffset(offset);
        updateTcOffsetText();
    }
    quint32 pos = (msPosition > offset) ? msPosition - offset : 0;

    if (m_show->isRunning())
    {
        // The runner emits timeChanged() every tick (50 Hz) and that already
        // drives the cursor via slotUpdateTimeAndCursor — feeding it here as
        // well would move the cursor twice per update (the "choppy" second
        // run). So only feed the runner; let it drive the (smooth) cursor.
        // Gate on the show's own follow flag (the source of truth), so arming
        // Follow from ANY surface — the toolbar toggle OR a VC Show Control
        // widget (which sets show->setTimecodeFollow directly) — routes the TC.
        if (m_show->timecodeFollow() && m_show->isPaused() == false)
            m_show->setExternalTime(pos);
    }
    else if (m_show->timecodeFollow())
    {
        // Not playing but follow ARMED — chase the cursor so the playhead tracks.
        // When not armed the playhead must NOT drift with stray timecode; it moves
        // only under Play.
        m_showview->setPlayheadTarget(pos);
        slotUpdateTime(pos);
    }
}

void ShowManager::slotTimecodeRunningChanged(bool running)
{
    // When timecode starts rolling and we are set to follow, run the show from
    // the current position so cues fire and the cursor chases Logic. When it
    // stops the runner simply holds its position (manual GO), so we don't stop.
    m_followHeldBack = false;
    if (running && m_show != NULL && m_show->timecodeFollow() &&
        m_show->isRunning() == false && showMayOutput())
    {
        /* Everything was stopped by hand: nothing timecode plays comes back
           by itself (ShowControl::timecodeWaits()). It starts, where the
           timecode is by then, with the next GO. */
        if (m_doc->showControl()->timecodeWaits())
        {
            m_followHeldBack = true;
            const QString text = tr("Everything was stopped: the timeline waits for a GO before it follows "
                                    "timecode again");
            setStatus(text);
            emit said(text);
            return;
        }
        quint32 offset = m_show->timecodeOffset();
        quint32 tc = m_doc->timecodeSource()->positionMs();
        quint32 pos = (tc > offset) ? tc - offset : 0;
        cursorMovedDuringPause = false;
        // Show only (R6-8): started by timecode, not a hand -- the show
        // only if the operator armed the link in Operate this session.
        GenericFader::StampScope byTimecode(m_show->timecodeArmEpoch());
        m_show->start(m_doc->masterTimer(), functionParent(), pos);
        updatePlayStopChip();
    }
    else if (running == false && m_show != NULL && m_show->timecodeFollow()
             && m_show->isRunning())
    {
        // FREEZE (timecode stopped mid-show): if the section we're holding in has
        // a linked manual cue list, ARM it — start it so its first cue is live and
        // it becomes the current chaser (a mapped GO / APC step drives it). This
        // turns the song→spoken handoff from "hunt for the right list" into "it's
        // already up and ready". Fires once on the freeze edge; skips if the list
        // is already running.
        const quint32 offset = m_show->timecodeOffset();
        const quint32 tc = m_doc->timecodeSource()->positionMs();
        const quint32 posMs = (tc > offset) ? tc - offset : 0;
        QMapIterator<quint32, ShowMarker> it(m_show->markers());
        while (it.hasNext())
        {
            it.next();
            if (posMs >= it.key() && posMs < it.value().end)
            {
                Chaser *mc = qobject_cast<Chaser*>(m_doc->function(it.value().cueListId));
                // One stopped by hand waits for a GO by hand.
                if (mc != NULL && mc->isRunning() == false && showMayOutput()
                    && !m_doc->showControl()->timecodeWaits(mc->id()))
                {
                    // Show only (R6-8): as the timecode link was armed.
                    GenericFader::StampScope byTimecode(m_show->timecodeArmEpoch());
                    mc->start(m_doc->masterTimer(), functionParent());
                }
                break;
            }
        }
    }
}

void ShowManager::slotTimeDivisionTypeChanged(int idx)
{
    QVariant var = m_timeDivisionCombo->itemData(idx);
    if (var.isValid())
    {
        m_showview->setHeaderType((Show::TimeDivision)var.toInt());
        if (m_show != NULL)
            m_show->setTimeDivision((Show::TimeDivision)var.toInt(), m_bpmField->value());
    }
}

void ShowManager::slotBPMValueChanged(int value)
{
    m_showview->setBPMValue(value);
    QVariant var = m_timeDivisionCombo->itemData(m_timeDivisionCombo->currentIndex());
    if (var.isValid() && m_show != NULL)
        m_show->setTimeDivision((Show::TimeDivision)var.toInt(), m_bpmField->value());
}

void ShowManager::slotViewClicked(QMouseEvent *event)
{
    Q_UNUSED(event)
    //qDebug() << Q_FUNC_INFO << "View clicked at pos: " << event->pos().x() << event->pos().y();
    showSceneEditor(NULL);
    hideRightEditor();
    m_colorAction->setEnabled(false);
    m_lockAction->setIcon(QIcon(":/lock.png"));
    m_lockAction->setEnabled(false);
    m_timingsAction->setEnabled(false);
    if (m_show != NULL && m_show->getTracksCount() == 0)
        m_deleteAction->setEnabled(false);
}

void ShowManager::slotShowItemMoved(ShowItem *item, quint32 time, bool moved)
{
    if (item == NULL)
        return;
    // The clip under the playhead may be another now.
    QTimer::singleShot(0, this, [this]() { updateViewer(); });

    // Snapshot before a real reposition so Ctrl-Z can put it back. A
    // cue-list clip's move is a Show Tree step of its own (it moved the
    // list's cue times), undone in order with these.
    if (moved && (item->showFunction() == NULL || item->showFunction()->cueTimes() == false))
        pushUndoSnapshot();

    Q_UNUSED(time)

    // Markers that follow this clip move with it.
    if (moved)
        syncFollowedMarkers();

    quint32 fid = item->functionID();
    Function *f = m_doc->function(fid);
    if (f == NULL)
        return;

    // NOTE: clicking a timeline item no longer opens a Scene/Chaser editor on
    // the right. Building a full SceneEditor console (every fixture/channel) on
    // each click was slow enough to beachball on larger rigs, and content is
    // edited in the Programming tab / Functions window anyway — the timeline is for
    // arranging and timing. We just select the item + activate its track here.
    Sequence *sequence = qobject_cast<Sequence*>(f);
    if (sequence != NULL)
    {
        quint32 sceneID = sequence->boundSceneID();
        m_currentScene = qobject_cast<Scene*>(m_doc->function(sceneID));
        m_currentTrack = m_show->getTrackFromSceneID(sceneID);
        if (m_currentTrack == NULL)
            m_currentTrack = m_show->tracks().value(item->getTrackIndex(), NULL);
    }
    else
    {
        m_currentScene = NULL;
        m_currentTrack = m_show->tracks().value(item->getTrackIndex(), NULL);
    }
    if (m_currentTrack != NULL)
        m_showview->activateTrack(m_currentTrack);

    m_copyAction->setEnabled(true);
    m_deleteAction->setEnabled(true);
    m_colorAction->setEnabled(true);
    m_lockAction->setEnabled(true);
    if (item->isLocked() == false)
        m_lockAction->setIcon(QIcon(":/lock.png"));
    else
        m_lockAction->setIcon(QIcon(":/unlock.png"));
    m_timingsAction->setEnabled(true);

    if (moved == true)
        m_doc->setModified();
}

void ShowManager::slotUpdateTimeAndCursor(quint32 msec_time)
{
    // --- TEMP diagnostics: measure the real UI update interval + jitter. ---
    // Enable with env QLC_CURSOR_DEBUG=1. Logs every 50 updates: how often the
    // cursor is actually driven (expect ~20ms mean if the 50Hz engine updates
    // reach the UI cleanly; a high max = batching; ~80ms mean = 12Hz path).
    static const bool dbg = qEnvironmentVariableIntValue("QLC_CURSOR_DEBUG") != 0;
    if (dbg)
    {
        static QElapsedTimer et;
        static int n = 0;
        static qint64 sum = 0, mx = 0, prevMs = 0;
        static quint32 prevVal = 0;
        if (et.isValid())
        {
            qint64 e = et.nsecsElapsed() / 1000000;
            sum += e; if (e > mx) mx = e;
            if (++n % 50 == 0)
            {
                qWarning("[CURSOR] running=%d %d upd: interval mean %.1fms max %lldms; "
                         "value step ~%dms", m_show && m_show->isRunning(), n,
                         double(sum) / n, mx, int(msec_time) - int(prevVal));
                sum = 0; mx = 0; n = 0;
            }
        }
        prevVal = msec_time;
        prevMs = 0; (void)prevMs;
        et.restart();
    }

    /* Just after a board's seek restarted the show, a time far from where
       it went is the stopped show's, queued before the stop: not where the
       show is now (it would put the playhead back, and a jog spin's next
       click would count from there). */
    if (m_boardSeekAtMs > 0)
    {
        const qint64 since = SteadyClock::ms() - m_boardSeekAtMs;
        if (since >= 0 && since < 1000 && qAbs(qint64(msec_time) - qint64(m_boardSeekTo)) > 1000)
            return;
    }
    slotUpdateTime(msec_time);
    m_showview->setPlayheadTarget(msec_time);
    clickOnBeat(msec_time);
}

void ShowManager::slotUpdateTime(quint32 msec_time)
{
    updateViewer(msec_time);
    if (countingIn())
        return;                 // the display counts the bars in
    const quint32 at = msec_time;
    uint h, m, s;

    h = msec_time / MS_PER_HOUR;
    msec_time -= (h * MS_PER_HOUR);

    m = msec_time / MS_PER_MINUTE;
    msec_time -= (m * MS_PER_MINUTE);

    s = msec_time / MS_PER_SECOND;
    msec_time -= (s * MS_PER_SECOND);

    QString str;
    if (m_show && m_show->isRunning())
    {
        str = QString("%1:%2:%3.%4").arg(h, 2, 10, QChar('0')).arg(m, 2, 10, QChar('0'))
              .arg(s, 2, 10, QChar('0')).arg(msec_time / 100, 1, 10, QChar('0'));
    }
    else
        str = QString("%1:%2:%3.%4").arg(h, 2, 10, QChar('0')).arg(m, 2, 10, QChar('0'))
              .arg(s, 2, 10, QChar('0')).arg(msec_time / 10, 2, 10, QChar('0'));

    // A show with a tempo reads in bars and beats (the time in the tip).
    const QString bars = positionText(at);
    m_timeLabel->setText(bars.isEmpty() ? str : bars);
    m_timeLabel->setToolTip(bars.isEmpty() ? QString() : str);

    if (m_show != NULL && m_show->isPaused())
        cursorMovedDuringPause = true;
}

void ShowManager::slotTrackClicked(Track *track)
{
    m_currentTrack = track;
    if (!m_boardTransport.isNull())
        m_boardTransport->refreshAll();
    if (track->getSceneID() == Function::invalidId())
        m_currentScene = NULL;
    else
    {
        Function *f = m_doc->function(track->getSceneID());
        if (f != NULL)
            m_currentScene = qobject_cast<Scene*>(f);
    }
    m_deleteAction->setEnabled(true);
    m_copyAction->setEnabled(true);
}

void ShowManager::slotTrackDoubleClicked(Track *track)
{
    bool ok;
    QString currentName = track->name();
    QString newTrackName = QInputDialog::getText(this, tr("Track name setup"),
                                         tr("Track name:"), QLineEdit::Normal,
                                         currentName, &ok);

    if (ok == true && newTrackName.isEmpty() == false)
    {
        track->setName(newTrackName);
        m_show->trackRenamed(track);
        m_doc->setModified();
    }
}

void ShowManager::slotTrackMoved(Track *track, int direction)
{
    if (m_show != NULL && direction != 0)
    {
        stopForStructuralEdit();
        pushUndoSnapshot();
        // direction is a signed row delta (±1 from the context menu, or several
        // rows from a header drag-reorder). moveTrack() swaps one row at a time.
        const int step = direction > 0 ? 1 : -1;
        for (int i = 0; i < qAbs(direction); i++)
            m_show->moveTrack(track, step);
    }
    updateMultiTrackView();
    m_doc->setModified();
}

void ShowManager::slotTrackDelete(Track *track)
{
    if (track == NULL || m_show == NULL || refuseWhileLocked())
        return;
    stopForStructuralEdit();

    // Gut check — and if the track carries items, list them.
    QList<ShowFunction *> sfs = track->showFunctions();
    QString msg = tr("Delete track \"%1\"?").arg(track->name());
    if (sfs.isEmpty() == false)
    {
        msg += QString("\n\n") + tr("This will remove %n item(s) from the timeline:", "",
                                    int(sfs.count())) + QString("\n");
        foreach (ShowFunction *sf, sfs)
        {
            Function *f = m_doc->function(sf->functionID());
            if (f != NULL)
                msg += QString("\n • ") + f->name();
        }
        msg += QString("\n\n") + tr("(The functions themselves are kept.)");
    }

    if (QMessageBox::question(this, tr("Delete Track"), msg,
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    pushUndoSnapshot();
    if (m_currentTrack == track)
        m_currentTrack = NULL;
    m_show->removeTrack(track->id());
    m_doc->setModified();
    syncFollowedMarkers();
    updateMultiTrackView();
}

void ShowManager::slotChangeColor()
{
    ShowItem *item = m_showview->getSelectedItem();
    if (item != NULL)
    {
        QColor color = item->getColor();

        color = QColorDialog::getColor(color);
        if (!color.isValid())
            return;
        foreach (ShowItem *it, m_showview->selectedItems())
            it->setColor(color);
        return;
    }
}

void ShowManager::slotChangeLock()
{
    ShowItem *item = m_showview->getSelectedItem();
    if (item != NULL)
    {
        if (item->isLocked() == false)
            m_lockAction->setIcon(QIcon(":/unlock.png"));
        else
            m_lockAction->setIcon(QIcon(":/lock.png"));
        item->setLocked(!item->isLocked());
    }
}

void ShowManager::slotShowTimingsTool()
{
    ShowItem *item = m_showview->getSelectedItem();

    if (item == NULL)
        return;

    TimingsTool *tt = new TimingsTool(item, this);

    Function *func = m_doc->function(item->functionID());
    if (func != NULL)
    {
        if (func->type() == Function::AudioType)
            tt->showDurationControls(false);
        if (func->type() == Function::RGBMatrixType || func->type() == Function::EFXType)
            tt->showDurationOptions(true);
    }

    connect(tt, SIGNAL(startTimeChanged(ShowItem*,int)),
            this, SLOT(slotShowItemStartTimeChanged(ShowItem*,int)));
    connect(tt, SIGNAL(durationChanged(ShowItem*,int,bool)),
            this, SLOT(slotShowItemDurationChanged(ShowItem*,int,bool)));
    tt->show();
}

void ShowManager::slotShowItemStartTimeChanged(ShowItem *item, int msec)
{
    if (item == NULL)
        return;

    if (item->isLocked() == false)
    {
        pushUndoSnapshot();
        item->setStartTime(msec);
        item->setPos(m_showview->getPositionFromTime(msec), item->y());
        m_doc->setModified();
        // Markers that follow this clip move with it, in the same undo step.
        syncFollowedMarkers();
    }
}

void ShowManager::slotShowItemDurationChanged(ShowItem *item, int msec, bool stretch)
{
    if (item == NULL)
        return;

    pushUndoSnapshot();
    item->setDuration(msec, stretch);
    m_doc->setModified();
}

void ShowManager::slotToggleSnapToGrid(bool enable)
{
    m_showview->setSnapToGrid(enable);
    if (m_snapCombo != nullptr)
    {
        const QSignalBlocker block(m_snapCombo);
        m_snapCombo->setCurrentIndex(enable ? m_snapCombo->findData(int(m_showview->snapDivision()))
                                            : m_snapCombo->findData(-1));
    }
    if (m_snapButton != nullptr)
        m_snapButton->sync();       // the combo said nothing (blocked)
}

void ShowManager::slotSnapChosen(int index)
{
    const int division = m_snapCombo->itemData(index).toInt();
    if (division >= 0)
        m_showview->setSnapDivision(MultiTrackView::SnapDivision(division));
    m_snapGridAction->setChecked(division >= 0);
    m_showview->setSnapToGrid(division >= 0);
}

void ShowManager::slotChangeSize(int width, int height)
{
    if (m_showview != NULL)
        m_showview->setViewSize(width, height);
}

void ShowManager::slotStepSelectionChanged(int index)
{
    SequenceItem *seqItem = qobject_cast<SequenceItem*>(m_showview->getSelectedItem());
    if (seqItem != NULL)
        seqItem->setSelectedStep(index);
}

void ShowManager::clearUndo()
{
    m_undoStack.clear();
    if (m_undoAction != NULL)
        m_undoAction->setEnabled(deletedShowIsNewer());
}

void ShowManager::slotDocClearing()
{
    endRehearsal(false);
    if (!m_boardTransport.isNull() && s_instance == this)
        m_boardTransport->clearTimeline();
    m_showsCombo->clear();
    m_deletedShow = Function::invalidId();
    clearUndo();
    m_undoShowId = UINT_MAX;

    if (m_showview != NULL)
        m_showview->resetView();

    if (m_currentEditor != NULL)
    {
        m_vsplitter->widget(1)->layout()->removeWidget(m_currentEditor);
        delete m_currentEditor;
        m_currentEditor = NULL;
    }
    // Ids are reused by the next show: its function of this id gets an editor.
    m_editorFunctionID = Function::invalidId();
    m_vsplitter->widget(1)->hide();

    if (m_sceneEditor != NULL)
    {
        emit functionManagerActive(false);
        m_splitter->widget(1)->layout()->removeWidget(m_sceneEditor);
        delete m_sceneEditor;
        m_sceneEditor = NULL;
    }
    m_splitter->widget(1)->hide();

    m_addTrackAction->setEnabled(false);
    m_addSequenceAction->setEnabled(false);
    m_addAudioAction->setEnabled(false);
    m_addVideoAction->setEnabled(false);
    m_copyAction->setEnabled(false);
    m_deleteAction->setEnabled(false);
    m_colorAction->setEnabled(false);
    m_timeLabel->setText("00:00:00.00");

    // The next show says how its viewer is, or has none until it has a video.
    m_viewerStateFromShow = false;
    m_viewerPreferred.clear();
    m_viewerAskedOn = Function::invalidId();
    m_viewerHeight = 0;
    m_rigWidth = 0;
    setRigShown(false);
    setViewerShown(false);
}

void ShowManager::slotDocLoaded()
{
    m_show = NULL;
    m_currentScene = NULL;
    m_currentTrack = NULL;
    updateShowsCombo();
    /* On show when a timeline has a video on it. A show that says how its
       viewer was (<Viewer> in its AppState, read after the Engine that
       sends loaded()) has the last word: loadViewerState(). */
    if (!m_viewerStateFromShow)
        setViewerShown(docHasVideoClips());
    foldViewer();
}

void ShowManager::slotFunctionRemoved(quint32 id)
{
    /* The function in the item editor deleted (from Build, the Show Tree,
       an undo): the editor goes with it. Doc says so before it deletes
       the function; the editor, cut off by its guard, is deleted later. */
    if (m_currentEditor != NULL && id == m_editorFunctionID)
    {
        m_vsplitter->widget(1)->layout()->removeWidget(m_currentEditor);
        m_vsplitter->widget(1)->hide();
        FunctionEditorGuard::retire(m_currentEditor, m_doc);
        m_currentEditor = NULL;
        m_editorFunctionID = Function::invalidId();
    }

    /* The combo is empty until the Shows tab is first shown, but the Doc's
       shows are there all the same: a deleted function's items still come
       off their tracks below (Build Delete before the tab was opened left
       a dead item pointing at the id). */

    // check if ID is a Show
    for (int i = 0; i < m_showsCombo->count(); i++)
    {
        quint32 showID = m_showsCombo->itemData(i).toUInt();
        if (showID == id)
        {
            m_showsCombo->blockSignals(true);
            m_showsCombo->removeItem(i);

            if (i == m_selectedShowIndex)
            {
                m_show = NULL;
                m_selectedShowIndex = -1;
                updateMultiTrackView();
            }
            m_showsCombo->blockSignals(false);
            return;
        }
    }

    foreach (Function *function, m_doc->functionsByType(Function::ShowType))
    {
        Show *show = qobject_cast<Show*>(function);
        foreach (Track *track, show->tracks())
        {
            foreach (ShowFunction *sf, track->showFunctions())
            {
                if (sf->functionID() == id)
                    m_showview->deleteShowItem(track, sf);
            }

            // check if the Function being removed is a Scene bound to a Track
            if (track->getSceneID() == id)
                track->setSceneID(Function::invalidId());
        }
    }

    if (m_currentScene != NULL && m_currentScene->id() == id)
        m_currentScene = NULL;

    //if (isVisible())
    //    updateMultiTrackView();
}

void ShowManager::updateMultiTrackView()
{
    qDebug() << "[ShowManager] updateMultiTrackView...";
    m_showview->resetView();

    /* first of all get the ID of the selected Show */
    int idx = m_showsCombo->currentIndex();
    if (idx == -1)
        return;
    quint32 showID = m_showsCombo->itemData(idx).toUInt();

    m_show = qobject_cast<Show *>(m_doc->function(showID));
    if (m_show == NULL)
    {
        qDebug() << Q_FUNC_INFO << "Invalid show!";
        return;
    }
    if (m_show->id() != m_undoShowId)
    {
        clearUndo();
        m_undoShowId = m_show->id();
    }

    // Reflect this show's timecode-follow state in the (now internal) action and
    // push it to the global main-toolbar toggle + any MIDI-mapped VC buttons.
    if (m_followMtcAction != NULL)
    {
        m_followMtcAction->blockSignals(true);
        m_followMtcAction->setChecked(m_show->timecodeFollow());
        m_followMtcAction->blockSignals(false);
    }
    updateTransportVisibility(m_show->timecodeFollow());
    emit followTimecodeChanged(m_show->timecodeFollow());
    // The active show changed — its running state defines timeline control.
    emit timelineControlChanged();
    // A cue a marker followed may be gone (deleted, undone away): the marker
    // stays at its last time, free.
    // Every edit that moves a clip syncs its markers itself (in its undo
    // step), so rebuilding the view never marks the show modified.
    QStringList unbound;
    if (m_show->syncFollowedMarkers(&unbound) > 0 && unbound.isEmpty() == false)
        setStatus(tr("Marker %1 no longer follows a cue (it was removed); it stays where it was.")
                      .arg(unbound.join(QStringLiteral(", "))));
    m_showview->setMarkers(m_show->markers());
    m_showview->setConfiguredLength(m_show->configuredDuration());

    // disconnect BPM field and update the view manually, to
    // prevent m_show time division override
    disconnect(m_bpmField, SIGNAL(valueChanged(int)), this, SLOT(slotBPMValueChanged(int)));

    m_bpmField->setValue(m_show->timeDivisionBPM());
    m_showview->setBPMValue(m_show->timeDivisionBPM());
    int tIdx = m_timeDivisionCombo->findData(QVariant(m_show->timeDivisionType()));
    m_timeDivisionCombo->setCurrentIndex(tIdx);

    connect(m_bpmField, SIGNAL(valueChanged(int)), this, SLOT(slotBPMValueChanged(int)));
    // UniqueConnection so re-selecting the same show doesn't stack duplicate
    // connections (which would move the cursor N times per tick — choppy).
    connect(m_show, SIGNAL(timeChanged(quint32)), this, SLOT(slotUpdateTimeAndCursor(quint32)), Qt::UniqueConnection);
    connect(m_show, SIGNAL(showFinished()), this, SLOT(slotStopPlayback()), Qt::UniqueConnection);
    connect(m_show, SIGNAL(stoppedHere(quint32)), this, SLOT(slotStoppedHere(quint32)), Qt::UniqueConnection);
    connect(m_show, SIGNAL(stopped(quint32)), this, SLOT(slotShowStopped()), Qt::UniqueConnection);
    // Refresh the global timeline-control indicator when the show starts (e.g.
    // via MTC auto-start, not just the Play button).
    connect(m_show, SIGNAL(running(quint32)), this, SLOT(slotShowRunningChanged()), Qt::UniqueConnection);
    updatePlayStopChip();   // another show: its own state
    applyCycle();           // the cycle goes with the timeline, to this show

    Track *firstTrack = NULL;

    foreach (Track *track, m_show->tracks())
    {
        if (firstTrack == NULL)
            firstTrack = track;

        quint32 boundSceneID = track->getSceneID();
        if (boundSceneID != Function::invalidId())
        {
            Function *f = m_doc->function(boundSceneID);
            if (f == NULL || f->type() != Function::SceneType)
                track->setSceneID(Function::invalidId());
        }

        m_showview->addTrack(track);

        foreach (ShowFunction *sf, track->showFunctions())
        {
            Function *fn = m_doc->function(sf->functionID());
            if (fn != NULL)
            {
                if (fn->type() == Function::SceneType)
                {
                    Scene *scene = qobject_cast<Scene*>(fn);
                    m_showview->addScene(scene, track, sf);
                }
                else if (fn->type() == Function::ChaserType)
                {
                    Chaser *chaser = qobject_cast<Chaser*>(fn);
                    m_showview->addSequence(chaser, track, sf);
                }
                else if (fn->type() == Function::SequenceType)
                {
                    Sequence *sequence = qobject_cast<Sequence*>(fn);
                    m_showview->addSequence(sequence, track, sf);
                }
                else if (fn->type() == Function::AudioType)
                {
                    Audio *audio = qobject_cast<Audio*>(fn);
                    m_showview->addAudio(audio, track, sf);
                }
                else if (fn->type() == Function::RGBMatrixType)
                {
                    RGBMatrix *rgbm = qobject_cast<RGBMatrix*>(fn);
                    m_showview->addRGBMatrix(rgbm, track, sf);
                }
                else if (fn->type() == Function::EFXType)
                {
                    EFX *efx = qobject_cast<EFX*>(fn);
                    m_showview->addEFX(efx, track, sf);
                }
                else if (fn->type() == Function::VideoType)
                {
                    Video *video = qobject_cast<Video*>(fn);
                    m_showview->addVideo(video, track, sf);
                }
                else if (fn->type() == Function::CollectionType)
                {
                    Collection *collection = qobject_cast<Collection*>(fn);
                    m_showview->addCollection(collection, track, sf);
                }
            }
        }
    }
    foldViewer();
    updateViewer();

    /** Set first track active */
    if (firstTrack != NULL)
    {
        m_currentTrack = firstTrack;
        if (m_currentTrack->getSceneID() != Function::invalidId())
            m_currentScene = qobject_cast<Scene*>(m_doc->function(m_currentTrack->getSceneID()));
        m_showview->activateTrack(m_currentTrack);
        m_copyAction->setEnabled(true);
        m_addSequenceAction->setEnabled(true);
        m_addAudioAction->setEnabled(true);
        m_addVideoAction->setEnabled(true);
    }
    else
    {
        m_addSequenceAction->setEnabled(false);
        m_addAudioAction->setEnabled(false);
        m_addVideoAction->setEnabled(false);
        m_currentScene = NULL;
        showSceneEditor(NULL);
    }
    if (m_doc->clipboard()->hasFunction())
        m_pasteAction->setEnabled(true);

    // Empty-canvas hint: an existing show with no tracks yet.
    if (firstTrack == NULL)
        m_showview->setEmptyMessage(tr("No tracks: drop audio here or right-click ▸ Add Track"));
    else
        m_showview->setEmptyMessage(QString());

    m_showview->updateViewSize();

    // A board in Timeline mode follows this show's tracks.
    if (!m_boardTransport.isNull() && s_instance == this)
        registerBoardTransport();
}

void ShowManager::sayNoRoom(quint32 duration)
{
    // A scene has no length of its own: any gap will do.
    QMessageBox::warning(this, tr("No room here"), duration == 0
        ? tr("Another item on this track is in the way at the playhead. Move the playhead to a gap, "
             "or pick another track, and try again.")
        : tr("Another item on this track is in the way at the playhead. Move the playhead to a gap of "
             "at least %1, or pick another track, and try again.").arg(Function::speedToString(duration)));
}

bool ShowManager::checkOverlapping(quint32 startTime, quint32 duration)
{
    if (m_currentTrack == NULL)
        return false;

    foreach (ShowFunction *sf, m_currentTrack->showFunctions())
    {
        Function *func = m_doc->function(sf->functionID());
        if (func != NULL)
        {
            // The clip's own (trimmed) span; touching is not overlapping.
            quint32 fst = sf->startTime();
            const quint32 fend = fst + sf->duration(m_doc);
            if (startTime < fend && fst < startTime + duration)
            {
                return true;
            }
        }
    }

    return false;
}

void ShowManager::showEvent(QShowEvent* ev)
{
    qDebug() << Q_FUNC_INFO;
    emit functionManagerActive(true);
    QWidget::showEvent(ev);
    m_showview->show();
    if (m_funcTree != NULL)
        m_funcTree->updateTree();
    // Back on a playing show: the timeline where it plays, not rebuilt to 0
    const bool playing = m_show != NULL && m_show->isRunning();
    if (playing == false)
    {
        m_showview->horizontalScrollBar()->setSliderPosition(0);
        m_showview->verticalScrollBar()->setSliderPosition(0);
        updateShowsCombo();
    }
}

void ShowManager::hideEvent(QHideEvent* ev)
{
    qDebug() << Q_FUNC_INFO;
    emit functionManagerActive(false);
    QWidget::hideEvent(ev);

    // A playing show keeps playing whatever tab shows (bench A4): leaving
    // the tab used to stop it in Design, the song and the timeline with it.

    if (m_currentEditor != NULL)
    {
        m_vsplitter->widget(1)->layout()->removeWidget(m_currentEditor);
        m_vsplitter->widget(1)->hide();
        delete m_currentEditor;
        m_currentEditor = NULL;
        m_editorFunctionID = Function::invalidId();
    }

    if (m_sceneEditor != NULL)
    {
        m_splitter->widget(1)->layout()->removeWidget(m_sceneEditor);
        m_splitter->widget(1)->hide();
        delete m_sceneEditor;
        m_sceneEditor = NULL;
    }

    ShowItem *item = m_showview->getSelectedItem();
    if (item != NULL)
        item->setSelected(false);
}

void ShowManager::claimForShow()
{
    /* The Show tab's Play in Operate is an explicit run, as a GO: the show
       is the show from now on for Show-only fixtures (started again by
       this tab, which restarts nothing). In Design it stays held, as
       everything there is. */
    if (m_show == NULL || m_doc->mode() != Doc::Operate)
        return;
    if (m_show->isRunning())
        m_show->start(m_doc->masterTimer(), functionParent());
    if (OutputRuleKeeper *rules = m_doc->outputRuleKeeper())
        rules->noteGo();
}

FunctionParent ShowManager::functionParent() const
{
    return FunctionParent::master();
}

bool ShowManager::showMayOutput() const
{
    // Operate mode: the show runs globally (VC-vs-timeline priority is handled
    // separately). Design mode: only the active tab owns the rig, so the show
    // may output only while the Show tab itself is visible.
    return m_doc->mode() == Doc::Operate || isVisible();
}

bool ShowManager::playForCue(Show *show, qint64 ms)
{
    if (show == NULL)
        return false;
    if (ms < 0)
    {
        // Stop: the count-in too.
        if (show != m_show || (!countingIn() && !show->isRunning()))
            return false;
        slotStopPlayback();
        return true;
    }
    if (show->isRunning() || show->timecodeFollow())
        return false;
    const int idx = m_showsCombo != NULL ? m_showsCombo->findData(QVariant(show->id())) : -1;
    if (idx < 0)
        return false;
    if (m_showsCombo->currentIndex() != idx)
        m_showsCombo->setCurrentIndex(idx);
    if (m_show != show)
        return false;
    if (countingIn())
        cancelCountIn();
    m_showview->moveCursor(quint32(ms));
    slotUpdateTime(quint32(ms));
    slotPlayStop();         // the count-in when one is set
    return true;
}

/*********************************************************************
 * The viewer (docs/features/shows.md, "The viewer")
 *********************************************************************/

#define KXMLViewer QStringLiteral("Viewer")

void ShowManager::setViewerShown(bool shown)
{
    if (m_viewerDock == nullptr)
        return;
    m_viewerShown = shown;
    m_viewerFolded = false;
    if (!shown)
    {
        m_viewerDock->putBack();
        m_viewerDock->hide();
        // Nothing decoded or copied while nobody sees it.
        m_viewerDock->viewer()->follow(nullptr);
        m_viewerDock->viewer()->setSource(QString());
        syncViewerRow();
        return;
    }
    if (m_viewerDock->isBrokenOut())
        m_viewerDock->floatingWindow()->show();
    else if (m_viewerDock->isHidden())
        m_viewerDock->show();
    syncViewerRow();
    updateViewer();
}

void ShowManager::foldViewer()
{
    if (m_viewerDock == nullptr)
        return;
    const quint32 here = m_show != NULL ? m_show->id() : Function::invalidId();
    if (m_viewerAskedOn != here)
        m_viewerAskedOn = Function::invalidId();
    const bool video = videoClipCount() > 0;
    if (m_viewerShown && !video && m_viewerAskedOn == Function::invalidId() && !m_viewerDock->isBrokenOut())
    {
        setViewerShown(false);
        m_viewerFolded = true;
    }
    else if (m_viewerFolded && video)
        setViewerShown(true);
}

void ShowManager::syncViewerRow(bool reapply)
{
    if (m_viewerRow == nullptr)
        return;
    const bool viewerIn = m_viewerShown && !m_viewerDock->isBrokenOut();
    const bool rigIn = m_rigShown && m_rigPane != nullptr;
    if (!viewerIn && !rigIn)
    {
        m_viewerRow->hide();
        return;
    }
    if (m_viewerRow->isHidden() || reapply)
    {
        m_viewerRow->show();
        // Its height as it was; first time, a third of the timeline.
        const int total = qMax(1, m_viewerSplit->height());
        const int h = m_viewerHeight > 0 ? m_viewerHeight : qMax(120, total / 3);
        m_viewerSplit->setSizes(QList<int>() << h << qMax(1, total - h));
    }
    if (viewerIn && rigIn)
    {
        // Side by side: the rig at its width; first time, half the strip.
        // (Not laid out yet: the page's width, which it will have.)
        const int total = qMax(2, qMax(m_viewerRow->width(), m_viewerSplit->width()));
        const int w = m_rigWidth > 0 ? qMin(m_rigWidth, total - 160) : total / 2;
        m_viewerRow->setSizes(QList<int>() << qMax(1, total - w) << qMax(1, w));
    }
}

void ShowManager::setRigShown(bool shown)
{
    if (m_viewerRow == nullptr)
        return;
    if (shown && m_rigPane == nullptr)
    {
        m_rigPane = new StagePane(m_doc, m_viewerRow);
        m_rigPane->setObjectName(QStringLiteral("timelineRig"));
        m_rigPane->setCloseable(true);
        m_rigPane->hide();
        m_viewerRow->addWidget(m_rigPane);
        m_viewerRow->setStretchFactor(0, 1);
        m_viewerRow->setStretchFactor(1, 1);
        connect(m_rigPane, &StagePane::closeRequested, this, [this]() { setRigShown(false); });
        connect(m_rigPane, &StagePane::popOutRequested, this, []() {
            if (Monitor *mon = Monitor::instance())
                mon->showStageOverview();
        });
    }
    if (m_rigShown != shown && !shown && m_rigPane != nullptr && m_rigPane->isVisible()
        && m_viewerDock->isVisible())
        m_rigWidth = m_viewerRow->sizes().value(1);
    m_rigShown = shown;
    if (m_rigButton != nullptr && m_rigButton->isChecked() != shown)
    {
        const QSignalBlocker block(m_rigButton);
        m_rigButton->setChecked(shown);
    }
    if (m_rigPane != nullptr)
        m_rigPane->setVisible(shown);
    syncViewerRow();
    if (shown && m_rigPane != nullptr)
        QTimer::singleShot(0, m_rigPane, [this]() {
            if (m_rigPane != nullptr && m_rigPane->isVisible())
                m_rigPane->view()->fitToRig();
        });
}

bool ShowManager::functionsListShown() const
{
    return m_funcTree != nullptr && !m_funcTree->isHidden();
}

void ShowManager::setFunctionsListShown(bool shown)
{
    if (m_funcTree == nullptr)
        return;
    m_funcTree->setVisible(shown);
    QSettings().setValue(QStringLiteral("showmanager/functionsList"), shown);
    updateViewMenu();
}

void ShowManager::updateViewMenu()
{
    if (m_viewVideoAction != nullptr)
        m_viewVideoAction->setChecked(m_viewerShown);
    if (m_viewRigAction != nullptr)
        m_viewRigAction->setChecked(m_rigShown);
    if (m_viewFunctionsAction != nullptr)
        m_viewFunctionsAction->setChecked(functionsListShown());
}

int ShowManager::rigWidth() const
{
    if (m_rigPane != nullptr && m_rigPane->isVisible() && m_viewerDock->isVisible())
        return m_viewerRow->sizes().value(1);
    return m_rigWidth;
}

int ShowManager::viewerHeight() const
{
    if (m_viewerRow != nullptr && m_viewerRow->isVisible())
        return m_viewerSplit->sizes().value(0);
    return m_viewerHeight;
}

bool ShowManager::docHasVideoClips() const
{
    foreach (Function *f, m_doc->functionsByType(Function::ShowType))
    {
        Show *show = qobject_cast<Show *>(f);
        if (show == NULL)
            continue;
        foreach (Track *t, show->tracks())
        {
            foreach (ShowFunction *sf, t->showFunctions())
            {
                Function *fn = m_doc->function(sf->functionID());
                if (fn != NULL && fn->type() == Function::VideoType)
                    return true;
            }
        }
    }
    return false;
}

void ShowManager::saveViewerState(QXmlStreamWriter *doc) const
{
    if (doc == nullptr || m_viewerDock == nullptr)
        return;
    // A show that never had a viewer: nothing, so its file does not change.
    if (!m_viewerShown && !m_viewerFolded && !m_rigShown && !m_viewerStateFromShow && !docHasVideoClips())
        return;
    doc->writeStartElement(KXMLViewer);
    doc->writeAttribute(QStringLiteral("Visible"), m_viewerShown || m_viewerFolded ? QStringLiteral("1")
                                                                                   : QStringLiteral("0"));
    const int h = viewerHeight();
    if (h > 0)
        doc->writeAttribute(QStringLiteral("Height"), QString::number(h));
    if (m_viewerDock->isBrokenOut())
        doc->writeAttribute(QStringLiteral("Window"), QStringLiteral("1"));
    const QByteArray geometry = m_viewerDock->windowGeometry();
    if (!geometry.isEmpty())
        doc->writeAttribute(QStringLiteral("Geometry"), QString::fromLatin1(geometry.toBase64()));
    // The rig beside it: only once it has been on show.
    if (m_rigShown)
        doc->writeAttribute(QStringLiteral("Rig"), QStringLiteral("1"));
    const int rw = rigWidth();
    if (rw > 0)
        doc->writeAttribute(QStringLiteral("RigWidth"), QString::number(rw));
    doc->writeEndElement();
}

void ShowManager::loadViewerState(const QXmlStreamAttributes &attrs)
{
    if (m_viewerDock == nullptr)
        return;
    m_viewerStateFromShow = true;
    const int h = attrs.value(QStringLiteral("Height")).toInt();
    if (h > 0)
        m_viewerHeight = h;
    const QByteArray geometry = QByteArray::fromBase64(attrs.value(QStringLiteral("Geometry")).toLatin1());
    if (!geometry.isEmpty())
        m_viewerDock->setWindowGeometry(geometry);
    const bool shown = attrs.value(QStringLiteral("Visible")).toInt() != 0;
    const bool out = attrs.value(QStringLiteral("Window")).toInt() != 0;
    if (!shown || !out)
        m_viewerDock->putBack();
    const int rw = attrs.value(QStringLiteral("RigWidth")).toInt();
    if (rw > 0)
        m_rigWidth = rw;
    // Shown again at its saved height (syncViewerRow() reads it).
    m_viewerDock->hide();
    m_viewerRow->hide();
    setRigShown(attrs.value(QStringLiteral("Rig")).toInt() != 0);
    setViewerShown(shown);
    syncViewerRow(true);
    if (shown && out)
        m_viewerDock->breakOut();
    foldViewer();
}

QList<QPair<Track *, ShowFunction *> > ShowManager::videosAt(quint32 ms) const
{
    QList<QPair<Track *, ShowFunction *> > out;
    if (m_show == NULL)
        return out;
    // Top track first, as the timeline draws them.
    foreach (Track *t, m_show->tracks())
    {
        // A disabled track plays nothing: nothing of it is under the playhead.
        if (t->isDisabled())
            continue;
        foreach (ShowFunction *sf, t->showFunctions())
        {
            Function *fn = m_doc->function(sf->functionID());
            if (fn == NULL || fn->type() != Function::VideoType)
                continue;
            const quint32 len = sf->duration(m_doc);
            if (ms >= sf->startTime() && ms < sf->startTime() + qMax<quint32>(1, len))
                out << qMakePair(t, sf);
        }
    }
    return out;
}

int ShowManager::videoClipCount() const
{
    int n = 0;
    if (m_show == NULL)
        return n;
    foreach (Track *t, m_show->tracks())
    {
        foreach (ShowFunction *sf, t->showFunctions())
        {
            Function *fn = m_doc->function(sf->functionID());
            if (fn != NULL && fn->type() == Function::VideoType)
                ++n;
        }
    }
    return n;
}

void ShowManager::addVideoItem(Video *video, Track *track, ShowFunction *sf)
{
    m_showview->addVideo(video, track, sf);
    noteVideoPlaced();
}

void ShowManager::noteVideoPlaced()
{
    // The first video on this timeline opens the viewer; later ones leave
    // it as the operator has it.
    if (!m_viewerShown && (m_viewerFolded || videoClipCount() == 1))
        setViewerShown(true);
    else
        updateViewer();
}

void ShowManager::showInViewer(ShowFunction *sf)
{
    if (sf == NULL)
        return;
    m_viewerPreferred = sf;
    setViewerShown(true);
    const quint32 at = m_showview->getTimeFromCursor();
    const bool playing = m_show != NULL && !m_show->stopped() && !m_show->isPaused();
    const quint32 len = qMax<quint32>(1, sf->duration(m_doc));
    if (!playing && (at < sf->startTime() || at >= sf->startTime() + len))
    {
        // On the clip: the cursor sits on whole pixels, so not before it.
        m_showview->moveCursor(sf->startTime());
        const quint32 got = m_showview->getTimeFromCursor();
        if (got < sf->startTime())
            m_showview->moveCursor(sf->startTime() + (sf->startTime() - got));
        slotUpdateTime(m_showview->getTimeFromCursor());
    }
    else
        updateViewer();
    if (m_viewerDock->isBrokenOut())
        m_viewerDock->floatingWindow()->raise();
}

void ShowManager::linkVideoProvider()
{
    VideoProvider *vp = VideoProvider::instance();
    if (vp == nullptr || m_linkedVideoProvider.data() == vp)
        return;
    m_linkedVideoProvider = vp;
    connect(vp, &VideoProvider::outputChanged, this, [this](quint32) { updateViewer(); });
}

void ShowManager::updateViewer(qint64 ms)
{
    linkVideoProvider();
    if (m_viewerDock == nullptr || !m_viewerShown)
        return;
    VideoViewer *viewer = m_viewerDock->viewer();
    const quint32 at = ms >= 0 ? quint32(ms) : m_showview->getTimeFromCursor();

    /* The show stopped and a clip of it playing on its own (a Test play in
       Design, which never opens a window): the viewer shows that. */
    const bool showPlaying = m_show != NULL && !m_show->stopped() && !m_show->isPaused();
    if (!showPlaying && m_show != NULL && VideoProvider::instance() != nullptr)
    {
        for (quint32 id : VideoProvider::instance()->playingIds())
        {
            Video *v = qobject_cast<Video *>(m_doc->function(id));
            QVideoSink *output = VideoProvider::outputSink(id);
            if (v == NULL || output == nullptr || !v->isRunning())
                continue;
            bool onShow = false;
            for (Track *t : m_show->tracks())
                for (ShowFunction *sf : t->showFunctions())
                    if (sf->functionID() == id)
                        onShow = true;
            if (!onShow)
                continue;
            m_viewerDock->setTitle(tr("Viewer: %1 (Test)").arg(v->name()));
            viewer->setMessage(tr("No video under the playhead"));
            viewer->follow(output);
            return;
        }
    }

    QList<QPair<Track *, ShowFunction *> > here = videosAt(at);
    if (here.isEmpty())
    {
        m_viewerPreferred.clear();
        viewer->follow(nullptr);
        viewer->setSource(QString());
        viewer->setMessage(m_show == NULL ? tr("No show") : tr("No video under the playhead"));
        m_viewerDock->setTitle(tr("Viewer"));
        return;
    }

    // Show in Viewer's clip while it is under the playhead, else the top track's.
    int pick = -1;
    for (int i = 0; i < here.count(); ++i)
        if (!m_viewerPreferred.isNull() && here.at(i).second == m_viewerPreferred.data())
            pick = i;
    if (pick < 0)
    {
        // Off the playhead now: the top track's again.
        m_viewerPreferred.clear();
        pick = 0;
    }
    Track *track = here.at(pick).first;
    ShowFunction *sf = here.at(pick).second;
    Video *video = qobject_cast<Video *>(m_doc->function(sf->functionID()));
    if (video == NULL)
        return;

    if (here.count() == 1)
        m_viewerDock->setTitle(tr("Viewer: %1").arg(video->name()));
    else if (pick == 0)
        m_viewerDock->setTitle(tr("Viewer: %1, on %2, the top track's of %3 videos here")
                                   .arg(video->name(), track->name()).arg(here.count()));
    else
        m_viewerDock->setTitle(tr("Viewer: %1, on %2, one of %3 videos here")
                                   .arg(video->name(), track->name()).arg(here.count()));

    qint64 pos = qint64(at) - qint64(sf->startTime());
    const qint64 length = qint64(video->totalDuration());
    if (video->runOrder() == Function::Loop && length > 0)
        pos %= length;

    viewer->setMessage(tr("No video under the playhead"));
    /* Playing: only the frames the clip's own output already decodes,
       copied -- never a second decode, not even while the output is still
       opening (the last picture stays till its first frame). Stopped,
       paused or dragged: its frame here, decoded by the viewer. */
    // stopped(), not isRunning(): started counts, before its first tick.
    if (showPlaying)
    {
        QVideoSink *output = video->isRunning() ? VideoProvider::outputSink(video->id()) : nullptr;
        if (output != nullptr)
        {
            viewer->follow(output);
            /* Should its frames not reach the screen, the viewer decodes the
               time under the playhead itself rather than stand still. */
            viewer->setFallback(video->sourceUrl(), pos);
        }
        else
            viewer->hold();
        return;
    }
    viewer->follow(nullptr);
    if (VideoProvider::isWaiting(video->sourceUrl()))
    {
        viewer->setSource(QString());
        viewer->setMessage(tr("From the network: shown here once it has played"));
        return;
    }
    viewer->setSource(video->sourceUrl());
    viewer->showFrameAt(pos);
}

/*********************************************************************
 * Rehearse (board Q445; docs/features/shows.md, "Rehearse")
 *********************************************************************/

Rehearsal::TrackFilter ShowManager::rehearsalFilter(const Show *show)
{
    /* Q444 B: a Show with Train tracks calls those ("Train: plays here
       and calls the cues"); a Show with none calls every track's clips. */
    bool anyTrain = false;
    if (show != NULL)
        for (const Track *t : show->tracks())
            anyTrain = anyTrain || (t != NULL && t->isTrain());
    if (!anyTrain)
        return Rehearsal::TrackFilter();
    return [](const Track *t) { return t != NULL && t->isTrain(); };
}

QString ShowManager::rehearseBlockedReason() const
{
    if (m_show == NULL)
        return tr("Rehearse: there is no show to play. Make one with Show ▸ New Show.");
    if (m_doc->mode() == Doc::Operate)
        return tr("Rehearse is for Design: in Operate the show is live. Go back to Design to rehearse.");
    if (m_show->timecodeFollow())
        return tr("Rehearse plays on the timeline's own clock, and %1 follows timecode. "
                  "Turn Follow MIDI Time Code off to rehearse it.").arg(m_show->name());
    if (Rehearsal::callsOf(m_doc, m_show, rehearsalFilter(m_show)).isEmpty())
        return tr("Rehearse has nothing to call in %1: drag a cue list with timed cues from the "
                  "Show Tree group onto a track first.").arg(m_show->name());
    return QString();
}

void ShowManager::slotRehearse()
{
    if (!m_rehearsal.isNull())
    {
        endRehearsal(true);
        return;
    }
    const QString why = rehearseBlockedReason();
    if (!why.isEmpty())
    {
        setStatus(why);
        emit refused(why);
        emit said(why);
        return;
    }
    const QList<Rehearsal::Call> calls = Rehearsal::callsOf(m_doc, m_show, rehearsalFilter(m_show));
    const quint32 from = m_showview->getTimeFromCursor();
    int reached = 0;
    QStringList lists;
    for (const Rehearsal::Call &c : calls)
    {
        if (c.ms >= qint64(from))
            ++reached;
        if (!lists.contains(c.listName))
            lists << c.listName;
    }
    const QString what = tr("%n cue(s) of %1, from %2", "", reached)
                             .arg(lists.join(QStringLiteral(", ")), CueListClip::formatTime(from));
    QScopedPointer<OperatorVoice> probe(OperatorVoice::create());
    RehearseStartDialog dlg(what, m_doc->teachingSettings()->rehearse(), probe->isAvailable(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    RehearseStartDialog::setLastStudent(dlg.student());
    startRehearsal(dlg.student(), dlg.settings());
}

bool ShowManager::startRehearsal(const QString &student, const TeachingSettings::Rehearse &settings)
{
    if (!m_rehearsal.isNull())
        return true;
    const QString why = rehearseBlockedReason();
    if (!why.isEmpty())
    {
        setStatus(why);
        emit refused(why);
        emit said(why);
        return false;
    }

    // From a standstill: the show and any count-in stopped first.
    if (countingIn())
        cancelCountIn();
    if (m_show->isRunning() || !m_show->stopped())
    {
        m_show->stop(functionParent());
        m_show->stopAndWait();
    }

    // The scoring is the show's (saved with it, as Teaching's settings are).
    m_doc->teachingSettings()->setRehearse(settings);

    const quint32 from = m_showview->getTimeFromCursor();
    Rehearsal *r = new Rehearsal(m_doc, m_show, student, this);
    r->setSettings(settings);
    r->setTrackFilter(rehearsalFilter(m_show));
    if (!r->begin(from) || r->next() < 0)
    {
        r->end();
        delete r;
        const QString text = tr("Rehearse: no cue to call after the playhead. Move it back to the start.");
        setStatus(text);
        emit said(text);
        return false;
    }
    m_rehearsal = r;

    // Video plays inline in the viewer, never to the audience screen.
    VideoProvider::setInline(true);
    m_viewerBeforeRehearse = m_viewerShown;
    if (videoClipCount() > 0)
        setViewerShown(true);

    if (settings.speak && m_rehearseVoice == nullptr)
        m_rehearseVoice = OperatorVoice::create(this);
    if (m_rehearseBar == nullptr)
    {
        m_rehearseBar = new RehearseBar(this);
        QVBoxLayout *lay = qobject_cast<QVBoxLayout *>(layout());
        lay->insertWidget(lay->indexOf(m_splitter), m_rehearseBar);
        connect(m_rehearseBar, &RehearseBar::goPressed, this, &ShowManager::rehearseGo);
        connect(m_rehearseBar, &RehearseBar::endPressed, this, [this]() { endRehearsal(true); });
    }
    m_rehearseBar->setRehearsal(r, m_rehearseVoice);
    m_rehearseBar->show();

    // Space and Return are the student's GO here now, not Play / Stop.
    m_playKeyBeforeRehearse = m_playAction->shortcut();
    m_playAction->setShortcut(QKeySequence());
    for (QShortcut *sc : m_rehearseGoKeys)
        sc->setEnabled(true);

    // The playhead, as this tab gets it (queued from the runner).
    connect(m_show, &Show::timeChanged, r, &Rehearsal::position, Qt::QueuedConnection);
    updateRehearseAction();

    if (m_show->isRunning() == false)
    {
        cursorMovedDuringPause = false;
        m_rollFromCountIn = false;
        m_show->start(m_doc->masterTimer(), functionParent(), from);
        updatePlayStopChip();
    }
    const QString text = tr("Rehearsing %1: output held, GOs scored, not sent. End Rehearse or Stop ends it.")
                             .arg(m_show->name());
    setStatus(text);
    emit said(text);
    return true;
}

void ShowManager::endRehearsal(bool report)
{
    if (m_rehearsal.isNull())
        return;
    Rehearsal *r = m_rehearsal.data();
    m_rehearsal.clear();
    if (r->show() != nullptr)
        disconnect(r->show(), &Show::timeChanged, r, &Rehearsal::position);
    /* The show stopped first, behind the hold; then output, show control
       and the GOs back as they were (Rehearsal::end() lets output go last). */
    if (m_show != NULL && (m_show->isRunning() || !m_show->stopped()))
    {
        m_show->stop(functionParent());
        m_show->stopAndWait();
    }
    r->end();
    VideoProvider::setInline(false);
    if (!m_viewerBeforeRehearse && m_viewerShown)
        setViewerShown(false);

    for (QShortcut *sc : m_rehearseGoKeys)
        sc->setEnabled(false);
    m_playAction->setShortcut(m_playKeyBeforeRehearse);
    if (m_rehearseVoice != nullptr)
        m_rehearseVoice->stop();
    if (m_rehearseBar != nullptr)
    {
        m_rehearseBar->setRehearsal(nullptr, nullptr);
        m_rehearseBar->hide();
    }
    updateRehearseAction();
    updatePlayStopChip();

    if (report)
    {
        RehearseReportDialog *dlg = new RehearseReportDialog(r, this);
        m_rehearseReport = dlg;
        dlg->show();
        setStatus(tr("Rehearsal over: %1").arg(r->summary()));
    }
    r->deleteLater();
}

void ShowManager::rehearseGo()
{
    if (m_rehearsal.isNull())
        return;
    // The one GO path: run() hands it to the rehearsal, which scores it.
    m_doc->showControl()->run({ ShowControl::Go, QString(), QString() }, ShowControl::RouteKey);
}

void ShowManager::updateRehearseAction()
{
    if (m_rehearseAction == nullptr)
        return;
    const bool on = !m_rehearsal.isNull();
    m_rehearseAction->setText(on ? tr("End Rehearse") : tr("Rehearse…"));
    m_rehearseAction->setToolTip(on ? tr("Stop the show, let output through again and show the report")
                                    : tr("Play the show and call its cues: press GO on each, scored early, "
                                         "on time, late or missed. Real output is held."));
}
